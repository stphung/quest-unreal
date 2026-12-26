// All views use a right-handed world with Y up. The bow points along local X.
// The renderer exports the same frame to the movie and the staging tools.
#include "vectors.hpp"
#include <chrono>
#include <array>
#include <cassert>
#include <fstream>
#include <stdexcept>
#include <algorithm>
#include <vector>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <random>
using namespace std;
using V=simd_float3;
using Q=simd_float4;
const float PI=3.14159265358979323846, tau=2*3.14159265358979323846;
const V X={1,0,0},Y={0,1,0},Z={0,0,1},O={};
using simd::cross; using simd::dot; using simd::normalize; using simd::length;
inline V unit(V a){return a*(1.f/sqrtf(max(1.e-20f,dot(a,a))));}
float sat(float x){ return min(1.f,max(0.f,x));}
float ease(float t){t=sat(t);return t*t*(3-2*t);}
float S(float a,float b,float t){return ease((t-a)/(b-a));}
template<typename T> T mixv(T a,T b,float t){return a+(b-a)*t;}
V rgb(int i){return V{float(i>>16&255),float(i>>8&255),float(i&255)}/255.f;}
V rot(V p,float a){return {p.x*cosf(a)-p.y*sinf(a),p.y*cosf(a)+p.x*sinf(a),p.z};}
V yaw(V p,float a){return {p.x*cosf(a)+p.z*sinf(a),p.y,p.z*cosf(a)-p.x*sinf(a)};}
V polar(float a){return V{cosf(a),sinf(a),0};}
uint32_t seed;
float rnd(){seed=seed*1664525u+1013904223u;return float(seed>>8)/16777216.f;}
float rnd(float a,float b){return a+(b-a)*rnd();}
V jitter(){return V{rnd(-1,1),rnd(-1,1),rnd(-1,1)};}
struct Uniform {
 V eye,r,u,f;
 Q time,sun,planet,engine,fx;
 V key, sx, sy, centre;
 Q shadow, lens, source, flash;
 V hub,ax;
};
float filmTime;
Uniform h;
float T,launchTime=-1; int W,H;
void camera(V eye,V target,float lens=1.45f,float roll=0){
 V f=unit(target-eye),r=unit(cross(f,Y)),u=cross(r,f);
 h.eye=eye;h.r=r*cosf(roll)+u*sinf(roll);h.u=u*cosf(roll)-r*sinf(roll);h.f=f;h.time.y=lens;
}
Q screen(V p,float intensity){V d=p-h.eye;float w=h.time.y/max(.01f,dot(h.f,d));return {dot(h.r,d)*w,dot(h.u,d)*w,intensity,w};}
// Material is carried with the untransformed surface position. Grain, tooling
// and weave move with the object, including when it is crossing the sky.
enum class Surface { Auto, Wood, Gold, Steel, Enamel, Leather, Cloth, Skin, Hair, Eye, Stone, Bark, Leaf, Grass, Glass, Thread, Cloud, Sky, Ember, Feather };
Surface material=Surface::Auto;
struct SurfaceScope {
 Surface prior;
 explicit SurfaceScope(Surface s): prior(material) {material=s;}
 ~SurfaceScope(){material=prior;}
};
struct Pt { V p,n,c; Q surface; };
static_assert(sizeof(Pt)==64);
static_assert(sizeof(Uniform)==18*16 || sizeof(Uniform)==19*16);
vector<Pt> model;
struct Transform {V o=O,x=X,y=Y,z=Z; V vec(V a)const{return a.x*x+a.y*y+a.z*z;}V at(V a)const{return o+vec(a);}};
Transform tr;
inline void vtx(V p,V n,V c,V local){model.push_back({tr.at(p),tr.vec(n),c,{local.x,local.y,local.z,float(material)}});}
inline void vtx(V p,V n,V c){vtx(p,n,c,p);}
inline void tri(V a,V b,V c,V col){V n=unit(cross(b-a,c-a));vtx(a,n,col);vtx(b,n,col);vtx(c,n,col);}
inline void quad(V a,V b,V c,V d,V col){tri(a,b,c,col);tri(c,d,a,col);}
void box(V p,V a,V b,V c,V col){
 for(int i=0;i<3;i++){for(int j:{1,-1}){
  V k=p+a*float(j);quad(k-b-c,k+b-c,k+b+c,k-b+c,col);}
 V tmp=a;a=b;b=c;c=tmp;}
}
void block(V p,V radii,V col){box(p,X*radii.x,Y*radii.y,Z*radii.z,col);}
void beam(V a,V b,float w,float d,V col){V x=(b-a)*.5f,y=unit(cross(abs(unit(x).z)>.96f?Y:Z,x)),z=unit(cross(x,y));box(a+x,x,y*w,z*d,col);}
void tube(const vector<V>&p, const vector<float>&r,V c,int sides=8,float flute=0,const vector<V>* colors=nullptr){
 if(p.size()<2||sides>128)return;
 assert(!colors || colors->size()==p.size());
 V prev[128],nprev[128];V tang=unit(p[1]-p[0]);V x=unit(cross(abs(tang.z)<.95f?Z:X,tang));
 for(int j=0;j<p.size();j++){
  V dir=unit(p[min(j+1,int(p.size()-1))]-p[max(0,j-1)]),y=unit(cross(dir,x));x=cross(y,dir);
  V cur[128],nc[128];
  for(int i=0;i<sides;i++){float a=i*tau/sides+.07f*j*flute;nc[i]=x*cosf(a)+y*sinf(a);cur[i]=p[j]+r[j%r.size()]*(1+flute*sinf(i*2.05f+j*.2f))*nc[i];}
  if(j)for(int i=0;i<sides;i++){int k=(i+1)%sides;
   V a=colors?(*colors)[j-1]:c,b=colors?(*colors)[j]:c;
   vtx(prev[i],nprev[i],a);vtx(prev[k],nprev[k],a);vtx(cur[k],nc[k],b);
   vtx(prev[i],nprev[i],a);vtx(cur[k],nc[k],b);vtx(cur[i],nc[i],b);}
  memcpy(prev,cur,sides*sizeof(V));memcpy(nprev,nc,sides*sizeof(V));
 }
}
void line(V a,V b,float r,V c,int sides=6){tube({a,b},{r},c,sides);}
void ring(V p,V a,V b,float r,float w,V c,int n=64){
 if(launchTime>=55 && launchTime<78.13f){
  V nrm=unit(cross(a,b));
  for(int i=0;i<n;i++){
   V u=a*cosf(i*tau/n)+b*sinf(i*tau/n),v=a*cosf((i+1)*tau/n)+b*sinf((i+1)*tau/n);
   V s=unit(cross(-a*sinf(i*tau/n)+b*cosf(i*tau/n),nrm));
   V t=unit(cross(-a*sinf((i+1)*tau/n)+b*cosf((i+1)*tau/n),nrm));
   auto pt=[&](V d,V g,int j){V norm=g*cosf(j*tau/10)+nrm*sinf(j*tau/10);vtx(p+d*r+w*norm,norm,c);};
   for(int j=0;j<10;j++){
    pt(u,s,j);pt(v,t,j);pt(u,s,j+1);pt(u,s,j+1);pt(v,t,j);pt(v,t,j+1);
   }
  }
  return;
 }
 vector<V> path;for(int i=0;i<=n;i++){float u=i*tau/n;path.push_back(p+r*(a*cosf(u)+b*sinf(u)));}tube(path,{w},c,8);}
void ball(V p,V s,V col,int n=12){
 for(int i=0;i<n;i++){float a=tau*i/n,b=a+tau/n;auto pt=[&](int k,float t){float e=k*tau/n-PI*.5f;return V{cosf(t)*cosf(e),sinf(e),sinf(t)*cosf(e)};};
 for(int j=0;j<n/2;j++)for(auto v:{pt(j,a),pt(j,b),pt(j+1,a),pt(j+1,a),pt(j,b),pt(j+1,b)})vtx(p+s*v,unit(v/simd::max(s,V{1.e-8f,1.e-8f,1.e-8f})),col);}
}
V light(V c){return -c;}
V amber={1,.471,.105},brass=rgb(0xbe7234),gold=rgb(0xf2b24f),oak=rgb(0x6c3625),slate=rgb(0x29446a),iron=rgb(0x242237);
void scene(float);

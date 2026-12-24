// The Deep, Haven, the Forge
V keel(float u,float v,int side,float extra=0){
 float x=u*12-5.6;
 float beam=powf(max(0.f,sinf(u*PI)),.68f);
 float bottom=-1.73+1.5*powf(1-u,3.f)+3.73*powf(u,5.f);
 float waist=.26+.87*powf(1-u,3.f)+2.07*powf(u,5.f);
 return {x,mixv(bottom,waist,v),float(side)*(1.65f*beam*powf(max(.0f,v),.54f)+extra)};
}
#include "hull.hpp"
#include "haven_hall.hpp"
#include "figurehead.hpp"
// Actual centre and opposed filaments are sampled by the flight test.
V jetCentre,jetPair[2];
void vessel(){
 float t=T, fire=S(30.85,33.12,t),burn=S(47.98,48.52,t);
 const float windup=S(43.15f,44.46f,t)*S(48.7f,47.98f,t);
 const float charge=windup*(.15f+.84f*S(46.3f,47.92f,t));
 for(int side:{-1,1}){
 shipyard::strakes(side,t);
 shipyard::roots(side,t);
 shipyard::ballast(side,t);
 shipyard::backbone(side,t);
 shipyard::bow(side,t);
 shipyard::stern(side,t);
 }
 shipyard::hall(t);
 if(t>=29.f)shipyard::foredeck(t);
 float wheel=S(28.56,30.20,t);
 if(wheel>0){
 V e={-5.22f,.35f,0};
 const V mouth=e-X*.865f;
 h.engine=screen(tr.at(mouth),fire*(.09f+.42f*charge+burn*(1.21f-.83f*S(57,62,t)))*S(64,63.5,t));
 forge::animate(filmTime,wheel);
 if(burn>.01){
  // Straight core. Wrap it with mirrored pairs of threads so even
  // the illuminated wake points back down the line of travel.
  // Keep the side-on burn at full length until the cut to the rear camera.
  float span=(4+27*burn)*burn;
  if(t>=64.f)span*=1-.69f+.18f*S(64,66,t);
  float strength=burn*(1-.37f*S(55,62,t))*(1+.64f*S(64,66,t));
  const float clear=t<64.f ? S(54.70f,56.95f,t) : 0;
  V mid=mouth-X*span*.25f;
  jetCentre=tr.at(mid);
  tube({mouth, mouth-X*span*.049f,mid,mouth-X*span*.52f,mouth-X*span},
       {.21f*strength,.135f*strength,.068f*strength*(1-.27f*clear),.031f*strength*(1-.82f*clear),.001f},
       light(V{4.5f,2.88f,.93f}),10);
  for(int j=0;j<14;j++)for(int side:{1,-1}){
   vector<V> path;vector<float> w;
   for(int i=0;i<=96;i++){
    float v=i/96.f,dist=v*span*(.88f+.115f*cosf(j*2.3f));
    float a=j*2.4f+dist*.34f-(T-48)*1.28f;
    float r=.12f+.34f*powf(sinf(14*j),2)+dist*(.009f+.012f*cosf(j*1.6f));
    r*=.92f+.088f*sinf(.74*dist-(T-48)*6+j);
    path.push_back(mouth-X*dist+side*r*(cosf(a)*Y+sinf(a)*Z));
    w.push_back((.006f+.012f*fabsf(sinf(j*2)))*strength*(1-v)*(1-.91f*clear*S(2.8f,15.f,dist))*(.85f+.15f*cosf(dist*1.3f-6*t+j)));
   }
   if(j==0)jetPair[side>0]=tr.at(path[24]);
   tube(path,w,light(amber*(1.82f+.88f*sinf(T*3+j))),6);
  }
  // A few sparks skim past the keel. Let the parallax outlast the
  // horizon so that the cloud break never removes all motion cues.
  if(t<57.f){
   seed=34913;
   float glow=S(48.15f,49.55f,t)*S(57.f,54.9f,t);
   for(int i=0;i<68;i++){
    float u=fmodf(rnd(0,1)+(t-48)*rnd(.75f,1.2f),1);
    V a=V{2.4f-20*u,rnd(-2.94,-1.49),rnd(.43,2.86)};
    float r=rnd(.006f,.024f)*glow*S(0,.24,u)*S(.99,.62,u);
    float trail=rnd(.12,.58);
    if(r>.001f)tube({a,a-X*trail*.74f,a-X*trail},{.001f,r,.002f},light(amber*rnd(1.5,4)),5);
    else rnd();
   }
  }
 }
 }
}

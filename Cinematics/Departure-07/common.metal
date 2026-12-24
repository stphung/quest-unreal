#include <metal_stdlib>
using namespace metal;
typedef float3 V;
typedef float2 P;
typedef float4 Q;
struct U {
 V eye,r,u,f;
 Q time,sun,planet,engine,fx;
 V key,sx,sy,centre;
 Q shadow,lens,source,flash;
 V hub,ax;
};
struct Pt {V p,n,c; Q surface;};
struct Out{ Q pos [[position]]; V p,n,c; Q surface; };
enum Material { Auto, Wood, Gold, Steel, Enamel, Leather, Cloth, Skin, Hair, Eye, Stone, Bark, Leaf, Grass, Glass, Thread, Cloud, Sky, Ember, Feather };
constexpr sampler linearS(coord::normalized,address::clamp_to_edge,filter::linear);
float sq(float a){return a*a;}
float fall(float x){return exp(-abs(x));}
V lin(V c){return pow(max(V(0.),c),V(2.05));}
float luma(V c){return dot(c,V(.2126,.7152,.0722));}
P coords(P pix,constant U &h){return ((pix-h.shadow.zw)/h.time.z-P(.5,.25))*P(2,-2);}
V sunProjection(V p,constant U &h){
 V q=p-h.centre;
 return V(dot(q,h.sx)/h.shadow.x,dot(q,h.sy)/h.shadow.x,.5-dot(q,h.key)/h.shadow.y);
}
vertex Q occlude(uint id [[vertex_id]],constant U &h [[buffer(1)]],device const Pt *v [[buffer(0)]]){
 if(v[id].c.x<0.)return Q(0.,0.,-1.,1.);
 return Q(sunProjection(v[id].p,h),1.);
}
vertex Q flat(uint id [[vertex_id]]){return Q(id==1?3.:-1.,id==2?3.:-1.,1,1);}
vertex Out vert(uint id [[vertex_id]],constant U &h [[buffer(1)]],device const Pt *v [[buffer(0)]]){
 Pt a=v[id];V d=a.p-h.eye;float z=dot(d,h.f);
 return {Q(h.time.y*dot(d,h.r),2*h.time.y*dot(d,h.u),z-.022,z)+Q(h.shadow.zw*P(2,-4)*z/h.time.z,0,0),a.p,a.n,a.c,a.surface};
}
// Seamless value noise, evaluated in object space on moving surfaces.
float H(P p){
 float3 p3=fract(p.xyx*.1031);p3+=dot(p3,p3.yzx+33.33);
 return fract((p3.x+p3.y)*p3.z);
}
float noise(P p){
 P i=floor(p),f=fract(p);f=f*f*(3.-2.*f);
 return mix(mix(H(i),H(i+P(1,0)),f.x),mix(H(i+P(0,1)),H(i+1),f.x),f.y);
}
float fb(P p,int n=6){
 float a=.52,s=0; for(int i=0;i<n;i++){
  s+=a*noise(p);p=P(1.63*p.x+1.19*p.y,1.63*p.y-1.19*p.x)+17.31;a*=.49;
 }
 return s;
}
V glitter(P delta,V col,float power){
 float l=length(delta);
 return col*power*(.09*fall(l*8.)+.63*fall(l*56.)+7.*fall(l*540.)+
   .71*fall(delta.x*14.)*fall(delta.y*1070.)+.33*fall(delta.y*38.)*fall(delta.x*920.));
}
float weaveFade(float t,P p){return smoothstep(21.78,24.6,t-.29*p.x+.14*p.y-.25);}
float cloudBlend(float t){return smoothstep(49.34,52.,t)*(1.-smoothstep(54.7,55.74,t));}
float blurSize(float depth,constant U &h){
 return saturate((abs(1.-h.lens.y/max(.004,depth))-.044)*h.lens.z);
}

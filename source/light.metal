#include <metal_stdlib>
using namespace metal;
typedef float3 V;
typedef float2 P;
typedef float4 Q;
struct U {V eye,r,u,f;Q time,sun,planet,engine,fx;};
struct Pt {V p,n,c;};
struct Out{Q pos [[position]];V p,n,c;};
vertex Q flat(uint id [[vertex_id]]){return Q(id==1?3.:-1.,id==2?3.:-1.,1,1);}
vertex Out vert(uint id [[vertex_id]],constant U &h [[buffer(1)]],device const Pt *v [[buffer(0)]]){
 Pt a=v[id]; V d=a.p-h.eye;float z=dot(d,h.f);return {Q(h.time.y*dot(d,h.r),2*h.time.y*dot(d,h.u),z-.055,z),a.p,a.n,a.c};
}
float H(P p){V p3=fract(p.xyx*.1031);p3+=dot(p3,p3.yzx+33.33);return fract((p3.x+p3.y)*p3.z);}
float noise(P p){P i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(H(i),H(i+P(1,0)),f.x),mix(H(i+P(0,1)),H(i+1),f.x),f.y);}
float fb(P p,int n=6){float a=.52,s=0;for(int i=0;i<n;i++){s+=a*noise(p);p=P(1.63*p.x+1.19*p.y,1.63*p.y-1.19*p.x)+17.31;a*=.49;}return s;}
float sq(float a){return a*a;}
float fall(float x){return exp(-abs(x));}
V starfield(P p,float t){
 V col=0;for(int i=0;i<3;i++){
 float k=44.+53.*float(i);P v=p*k;P id=floor(v);float a=H(id+7);if(a<.87)continue;
 P q=fract(v)-.15-.7*P(H(id),H(id+31));float d=length(q);
 float b=H(id+103);float r=.012+k*.00037+.045*pow(b,10.);
 float l=(exp(-sq(d/r))+pow(b,12.)*.6*exp(-d*8.))*(.68+.3*sin(t*1.5+345.*a));
 col+=mix(V(.55,.75,1),V(1,.83,.6),H(id-53))*l*(.3+1.9*b*b);}
 return col;
}
V space(P p,float t){
 float a=fb(p*2.8+3.2), b=fb(p*P(4,12)+a*2.9,7);
 float band=exp(-sq((p.y-.35*p.x+.55*a-.4)*3.1));
 V gas=mix(V(.23,.09,.22),V(.06,.29,.44),smoothstep(.24,.73,a))*band*pow(b*1.45,3.);
 return V(.012,.022,.06)+gas+starfield(p,t);
}
V glitter(P delta,V col,float power){
 float l=length(delta);return col*power*(.18*fall(l*10.)+.65*fall(l*60.)+4.*fall(l*360.)+.82*fall(delta.x*14.)*fall(delta.y*970.)+.5*fall(delta.y*38.)*fall(delta.x*920.));}
V fabric(P p,float t){
 P at=(p+P(t*.009,-t*.002))*.73+P(.4,-.13);
 float k=fb(at*P(3,4)+.9,6);
 return space(at,t)+V(.3,.125,.31)*sq(k)*exp(-sq((p.y+sin(t*.4+p.x*2.)*.11)*3.1));
}
float weaveFade(float t,P p){return smoothstep(21.78,24.6,t-.29*p.x+.14*p.y-.25);}
// Wind layers flow aft along the projected engine line. Blend the same
// cloud field over the distant ground and sky, leaving the vessel separate.
float cloudBlend(float t){
 return smoothstep(49.34,52.,t)*(1.-smoothstep(54.7,55.74,t));
}
V cloudSea(P p,float t){
 float d=t-51.;
 float a=smoothstep(51.48,54.94,t);
 P moving=p+P(1.,tan(.292))*.385*d;
 P v=moving*P(1.5,2.6);
 float n=fb(v*1.52+fb(v*2.)*.76,8);
 float field=n-moving.y*.34;
 V base=mix(V(.17,.146,.267),V(1.34,.75,.39),smoothstep(.22,.79,n));
 V night=space(p+P(.49,.115)+(t-54.7)*P(.012,.0036),t);
 V dusk=mix(V(.72,.43,.36),V(.124,.138,.255),smoothstep(-.25,.64,moving.y));
 V c=mix(mix(dusk,night,a),base,smoothstep(.33,.57,field));
 // Keep some cool shadow in the lower cloud deck behind the gold wake.
 c*=mix(V(.54,.50,.72),V(1.),smoothstep(-.43,.03,p.y-.30*p.x));
 return c+V(1,.56,.19)*fall((field-.47)*14.)*(1.-a);
}
fragment Q sky(Q pos [[position]],constant U &h [[buffer(1)]]){
 float t=h.time.x;P p=(pos.xy/h.time.z-P(.5,.25))*P(2,-2);
 V ray=normalize(h.f+(p.x*h.r+p.y*h.u)/h.time.y);
 V c;P s=h.sun.xy;
 if((t>=12.&&t<21.75)||t>=54.7){
 P at=p+P(t*.009,-t*.002);
 if(t>=54.7)at=p+P(.49,.115)+(min(t,64.)-54.7)*P(.012,.0036);
 if(t>=64.)at=p*.84+P(.31,-.075);
 if(t<23.)at=at*.73+P(.4,-.13);
 c=space(at,t)*(t>=64.?.48:(1.-.17*smoothstep(61.,64.,t)));
 if(t<23.){
 float k=fb(at*P(3,4)+.9,6);
 c+=V(.3,.125,.31)*sq(k)*exp(-sq((p.y+sin(t*.4+p.x*2.)*.11)*3.1));
 }else{
 P limb=(p-h.planet.xy)/max(.24,h.planet.z);
 float mist=fb(limb*P(3,8)+t*.018,5);
 float halo=exp(-sq(limb.y*2.9-.4)-sq(limb.x*1.51));
 c+=V(.79,.33,.14)*halo*(.24+mist*.64)*(1.-smoothstep(61.,68.,t));
 c+=V(.33,.21,.38)*fall(length((limb-P(-.26,.08))*P(1.4,2.7))*1.35);
 if(t>=64.){
  float dust=fb(P(p.x*3.,p.y*7.)+2.33,6);
  float veil=p.y-.34*p.x+.17+.18*(dust-.5);
  c+=V(.08,.19,.22)*dust*dust*exp(-sq(veil*3.9));
  c+=V(.052,.33,.24)*fall(length(p-s)*11.)*h.sun.w;
 }


 }
 }else{
 P a=P(ray.x*1.6-ray.z*.8+.006*t,ray.y);
 float k=fb(a*P(2.7,6.1)+3.2,7);float u=fb(a*P(5.,13.)+k*1.88,6);
 float f=smoothstep(0.,.63,ray.y+.23+.44*k-.23);
 c=mix(V(.69,.53,.47),V(.105,.128,.24),f);
 float dist=length(p-s);
 c+=V(.99,.52,.21)*fall(dist*3.4)*h.sun.z;
 c=mix(c,mix(V(.165,.15,.25),V(.58,.53,.62),u)+V(1,.54,.24)*fall(dist*3.)*1.4*h.sun.z,smoothstep(.36,.68,k+.25*u-.13));
 c+=V(.88,.53,.2)*fall(dist*2.8)*h.sun.z*fall((k+.25*u-.58)*24.);
 c+=V(1,.69,.38)*h.sun.z*(.63*fall(dist*12.)+2.4*(1.-smoothstep(.039,.043,dist)));
 c+=starfield(p+P(.003*t,0),t)*smoothstep(.1,.48,ray.y)*.47;
 if(t>=49.34)c=mix(c,cloudSea(p,t),cloudBlend(t));
 }
 if(t>=54.7&&t<55.74)c=mix(c,cloudSea(p,t),cloudBlend(t));
 if(t>=21.75&&t<25.3)c=mix(fabric(p,t),c,weaveFade(t,p));
 c+=glitter(p-s,V(.78,1,.87),h.sun.w);
 return Q(c,1);
}
fragment Q paint(Out v [[stage_in]],constant U &h [[buffer(1)]]){
 V p=v.p;float t=h.time.x;
 V d=h.eye-p;float dist=length(d);V view=d/dist;V n=normalize(v.n);if(dot(view,n)<0.)n=-n;
 V l=normalize(V(.65,1.,-.66));
 V base=v.c;
 V body=p;
 if(t>=44.46 && t<64. && abs(p.z)<4.){
  body.xy-=h.fx.zw;
  float pitch=.292*smoothstep(46.17,47.76,t);
  body.xy=P(dot(body.xy,P(cos(pitch),sin(pitch))),dot(body.xy,P(-sin(pitch),cos(pitch))));
 }
 float a=noise(P(body.x+body.z*.42,body.y+body.z*.3)*P(4.,27.))-.5;
 float b=noise(P(body.x+.7*body.z,body.y)*3)-.5;
 float k=dot(n,l);
 float rim=pow(saturate(1.-abs(dot(n,view))),3.);
 float glint=pow(saturate(dot(n,normalize(view+l))),22.);
 V tone=V(.28,.33,.5)+V(.23,.29,.42)*n.y*.68+V(1.18,.85,.58)*max(.0,k);
 V c=base*tone*(1.+.21*a+.29*b);
 c+=V(.42,.48,.72)*rim*.16+V(1,.66,.29)*(.72*rim*max(0.,k)+glint*(.15+.63*base.x));
 if(t>21.75){
 float flare=h.engine.z;
 c+=V(1.,.47,.14)*flare*fall(length(body-(t>=43.?V(-5.55,.35,0.):V(-4.8,0.,0.)))*.55)*(.2+base.r);
 c+=V(.045,.1,.2)*smoothstep(51.,55.,t)*max(.0,-n.y);
 }
 if(t>=38.&&t<43.&&p.y<1.4){float distToBoot=length((p.xz-P(3.58,-.07))*P(1.16,2.)); c*=1.-.74*exp(-sq(distToBoot*2.1))*smoothstep(.56,.8,n.y);}
 if(t>=54.7 && dist>h.eye.z+44.){
 float a=fb(P(p.x+p.z*.7,p.y*3.)*1.27,4);
 c+=V(.056,.054,.088)*(.53+a);
 c+=base*V(.45,.43,.61)*(.67+a);
 c+=V(.196,.105,.16)*max(0.,n.y)*a;
 c*=V(.79,.76,.74);
 float rock=smoothstep(.34,.72,base.b)*smoothstep(.18,.45,base.g);
 c=mix(c,V(.31,.35,.51)+c*V(.14,.19,.21),rock*.87);
 P q=(v.pos.xy/h.time.z-P(.5,.25))*P(2,-2);
 float mist=exp(-sq(((q.y-h.planet.y)/h.planet.z-.078)*11.));
 c+=V(.17,.128,.176)*mist*(.19+a*.85);

 }
 if(base.x<0.)c=-base;
 if(t>=54.7 && dist>h.eye.z+44.&&base.x<0.&&base.g<base.x*.45)c*=.78;
 float fog=0;
 if(t<12.|| (t>21.75&&t<52.)){
 float factor=t<12.?.012:.008;
 fog=1.-exp(-max(0.,dist-(t<12.?6.:22.))*factor);
 if(p.y< -2.&&t<52.)fog=max(fog,.99*smoothstep(2.,14.,-p.y));
 if(dist>16.)fog=max(fog,.34*smoothstep(16.,48.,dist));
 V mist=mix(V(.29,.31,.44),V(.72,.57,.57),smoothstep(-.55,.09,dot(-view,h.u)));
 mist+=V(.39,.19,.08)*fall(length((v.pos.xy/h.time.z-P(.5,.25))*P(2,-2)-h.sun.xy)*2.4);
 if(t>49.34&&length(v.n)<1.7)fog*=1.-cloudBlend(t);
 c=mix(c,mist,min(.97,fog)*(base.x<0.?.66:1.));}
 if((t>49.34&&t<52.&&length(v.n)>1.7)||(t>=54.7&&t<55.74&&dist>h.eye.z+44.)){
 P px=(v.pos.xy/h.time.z-P(.5,.25))*P(2,-2);
 c=mix(c,cloudSea(px,t),cloudBlend(t));}
 if(t>=21.75&&t<25.3&&length(v.n)>1.7){
 P px=(v.pos.xy/h.time.z-P(.5,.25))*P(2,-2);
 c=mix(fabric(px,t),c,weaveFade(t,px));}
 if(h.planet.w<0.){
  float depth=dot(-d,h.f);
  float blur=smoothstep(.12,.79,abs(1.-h.planet.x/max(.018,depth))*h.planet.y);
  float nearby=1.-smoothstep(1.6,4.,depth/h.planet.x);
  if(base.x>=0.){
   V key=normalize(h.r*.71+h.u*.39-h.f*.4);
   float bevel=pow(max(0.,dot(n,normalize(key+view))),18.);
   c*=.76+.13*max(k,0.);
   c+=nearby*(V(.13,.34,.55)*(.16+1.8*rim)*(.17+max(0.,-dot(n,h.r)))+
             V(1.,.62,.27)*(.27*bevel+base.x*max(0.,dot(n,key))*.12));
   c+=V(.99,.37,.061)*h.planet.z*(base.r+.32)*(.12+max(0.,dot(n,-h.u))+.3*rim)*nearby;
  }
  return Q(c,blur);
 }
 return Q(c,1);
}
kernel void shine(texture2d<float,access::read> im [[texture(0)]], texture2d<float,access::write> target [[texture(1)]],uint2 id [[thread_position_in_grid]]){
 V c=0.;for(uint i=0;i<4;i++)for(uint j=0;j<4;j++){V a=im.read(id*4+uint2(i,j)).rgb;c+=min(V(6.),max(V(0.),a-.74));}target.write(Q(c/16.,1.),id);}
kernel void finish(texture2d<float,access::read> im [[texture(0)]], texture2d<float> bright [[texture(1)]],texture2d<float,access::write> result [[texture(2)]],texture2d<float> subtitle [[texture(3)]],constant U &h [[buffer(1)]],uint2 id [[thread_position_in_grid]]){
 float t=h.time.x;
 P uv=(P(id)+.5)*P(1,2)/h.time.z,p=(uv-.5)*P(2,-1);
 constexpr sampler samp(coord::normalized,address::clamp_to_edge,filter::linear);
 V b=0;P dir=P(.7,.7);
 for(int i=0;i<28;i++){float f=(i+.5)/28.;b+=bright.sample(samp,uv+dir*P(.096,.192)*f*f).rgb;dir=P(-.73737*dir.x-.67549*dir.y,.67549*dir.x-.73737*dir.y);}
 V c=im.read(id).rgb+.91*b/28.;
 if(h.planet.w<0.){
  Q src=im.read(id);
  float radius=src.w*.0052*h.time.z;
  if(radius>.45){
   V soft=src.rgb;
   P offset=P(1.,0.);
   for(int j=1;j<=30;j++){
    offset=P(-.73737*offset.x-.67549*offset.y,.67549*offset.x-.73737*offset.y);
    P pixel=clamp(P(id)+.5+offset*radius*sqrt(float(j)/30.),P(0),P(h.time.z-1,h.time.z*.5-1));
    soft+=im.read(uint2(pixel)).rgb;
   }
   c+=soft/31.-src.rgb;
  }
  c*=1.-.21*smoothstep(.41,1.,length(p*P(1.,1.53)));
 }
 P e=p-h.engine.xy;
 float d=length(e);
 if(t>=44.46&&t<64.){
  float pitch=.292*smoothstep(46.17,47.76,t);
  e=P(dot(e,P(cos(pitch),sin(pitch))),dot(e,P(-sin(pitch),cos(pitch))));
 }
 c+=V(1,.46,.115)*h.engine.z*(.46*fall(d*8.)+.38*fall(e.y*280.)*fall(e.x*4.)+1.42*fall(d*72.));
 if(t>=49.34&&t<55.74){
 P m=(p+P(1.,tan(.292))*.76*(t-52.8))*1.77;
 float a=fb(m+fb(m*2.4)*.72);
 float f=smoothstep(.46,.74,a)*(.47*fall((t-52.8)*1.6)+.25*fall((t-54.7)*1.7)+.18*fall((t-51.)*1.8));
 c=mix(c,V(1.36,.93,.73),f);
 }
 if(t<12.||(t>=21.75&&t<52.)){
 float k=fb(p*P(3.,13.)+P(-.044*t,5),5);
 float mist=(1.-cloudBlend(t))*smoothstep(-.07,.42,-p.y+.32*(k-.5))*.38*(t<12.?1.:weaveFade(t,p));
 c=mix(c,V(.45,.45,.62)*(.7+k*.58),mist);
 c+=(1.-cloudBlend(t))*V(.28,.15,.08)*fall(length(p-h.sun.xy)*3.9)*h.sun.z*(t<12.?1.:weaveFade(t,p));
 }
 if(t>=64.){
   c+=glitter((p-h.sun.xy)*1.55,V(.34,1.,.65),h.sun.w*.78);
   c*=1.-.14*smoothstep(66.,71.,t);
 }
 c+=V(1.,.77,.47)*h.fx.y;
 c*=1.-.30*dot(p,p*P(1.,1.6));
 c=mix(c,V(1.)-.33*exp((.67-c)*3.),smoothstep(.67,.99,c));
 c=pow(max(V(0.),c),V(1.07,1.055,1.015));
 c+=.023*(H(P(id)+fract(t*3.45)*145.)-.5);
 c*=1.-.75*smoothstep(.73,1.,uv.y)*h.fx.x;
 if(uv.y>.75&&h.fx.x>0.){P tx=P(uv.x,(uv.y-.75)*4.);float a=subtitle.sample(samp,tx).r;float sh=subtitle.sample(samp,tx-P(.0007,.008)).r;c*=1.-.9*sh*h.fx.x;c=mix(c,V(1.,.93,.795),a*h.fx.x);}
 c*=h.time.w;result.write(Q(c,1.),id);
}

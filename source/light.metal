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
V home(P q,float t,float r){
 float z=sqrt(max(0.,1.-dot(q,q))); V n=V(q,z);V light=normalize(V(.78,.74,-.24));
 float lit=dot(n,light);
 P m=P(atan2(n.x,n.z)*.75+3.4+t*.003,asin(n.y)*.86);
 P w=P(fb(m*3.),fb(m*4.+7.));
 float rock=fb(m*8.+w*2.,8);
 float ridge=fb(m*37.+w,6);
 float seas=smoothstep(.482,.525,rock);
 V albedo=mix(V(.045,.15,.26),mix(V(.15,.25,.26),V(.59,.47,.34),ridge),seas);
 float cloud=fb(m*P(8.,18.)+w*5.6+rock*.28+t*.002,8);
 float sh=fb(m*P(8.,18.)+w*5.6+rock*.28+t*.002+.12,6);
 albedo*=1.-.65*smoothstep(.44,.62,sh);
 albedo=mix(albedo,V(.94,.93,.96),smoothstep(.36,.78,cloud));
 float dusk=exp(-sq((lit-.01)*4));
 V c=albedo*(V(.022,.046,.12)+smoothstep(-.09,.52,lit)*mix(V(1.45,.79,.4),V(1.1,1.14,1.23),smoothstep(.05,.64,lit)));
 c+=V(.019,.032,.076)+V(.4,.16,.07)*dusk*.44;
 float windows=smoothstep(.66,.82,fb(m*66.+w*2.,4))*smoothstep(.72,.97,noise(m*410.));
 c+=V(1.6,.79,.23)*windows*(1.-smoothstep(-.12,.19,lit))*seas*(1.-smoothstep(.51,.66,cloud));
 V limb=mix(V(.18,.6,1),V(1.6,.75,.3),dusk*.85);
 c+=limb*(.22+max(.0,lit))*exp(-z*3.6)*1.9;
 c+=V(.45,.72,1)*(.36+max(.0,lit))*exp(-z*16.);
 return c;
}
V glitter(P delta,V col,float power){
 float l=length(delta);return col*power*(.18*fall(l*10.)+.65*fall(l*60.)+4.*fall(l*360.)+.82*fall(delta.x*14.)*fall(delta.y*970.)+.5*fall(delta.y*38.)*fall(delta.x*920.));}
fragment Q sky(Q pos [[position]],constant U &h [[buffer(1)]]){
 float t=h.time.x;P p=(pos.xy/h.time.z-P(.5,.25))*P(2,-2);
 V ray=normalize(h.f+(p.x*h.r+p.y*h.u)/h.time.y);
 V c;P s=h.sun.xy;
 if((t>=12.&&t<23.)||t>=54.7){
 P at=p+P(t*.009,-t*.002);
 if(t<23.)at=at*.73+P(.4,-.13);
 c=space(at,t)*(1.-.58*smoothstep(63.,69.,t));
 if(t<23.){
 float k=fb(at*P(3,4)+.9,6);
 c+=V(.3,.125,.31)*sq(k)*exp(-sq((p.y+sin(t*.4+p.x*2.)*.11)*3.1));
 }else{
 float R=h.planet.z;P q=(p-h.planet.xy)/R;float d=length(q);
 if(d<1.)c=home(q,t,R);
 else {float edge=(d-1.)*min(1.,R*3.);
 float b=saturate(dot(normalize(q),P(.68,.73)));
 c+=V(.15,.54,1)*(.23+.8*b)*(fall(edge*92.)+.28*fall(edge*14.));
 c+=V(1,.54,.21)*pow(b,12.)*.6*fall(edge*6.);}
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
 if(t>=51.){
 float d=t-51.;float a=smoothstep(51.25,54.65,t);
 c=mix(c,space(p+P(.006*t,0),t),a);
 P v=p*P(1.5,2.6)+P(.46*d,d*.48);
 float n=fb(v*1.52+fb(v*2.)*.76,8);
 float field=n-p.y*.34-d*.06;
 V base=mix(V(.21,.16,.31),V(1.5,.86,.41),smoothstep(.22,.79,n));
 c=mix(c,base,smoothstep(.35,.57,field));
 c+=V(1,.56,.19)*fall((field-.47)*14.)*(1.-a);
 }
 }
 c+=glitter(p-s,V(.78,1,.87),h.sun.w);
 return Q(c,1);
}
fragment Q paint(Out v [[stage_in]],constant U &h [[buffer(1)]]){
 V p=v.p;float t=h.time.x;
 V d=h.eye-p;float dist=length(d);V view=d/dist;V n=normalize(v.n);if(dot(view,n)<0.)n=-n;
 V l=normalize(V(.65,1.,-.66));
 V base=v.c;
 float a=noise(P(p.x+p.z*.42,p.y+p.z*.3)*P(4.,27.))-.5;
 float b=noise(P(p.x+.7*p.z,p.y)*3)-.5;
 float k=dot(n,l);
 float rim=pow(saturate(1.-abs(dot(n,view))),3.);
 float glint=pow(saturate(dot(n,normalize(view+l))),22.);
 V tone=V(.28,.33,.5)+V(.23,.29,.42)*n.y*.68+V(1.18,.85,.58)*max(.0,k);
 V c=base*tone*(1.+.21*a+.29*b);
 c+=V(.42,.48,.72)*rim*.16+V(1,.66,.29)*(.72*rim*max(0.,k)+glint*(.15+.63*base.x));
 if(t>23.){
 float flare=h.engine.z;
 c+=V(1.,.47,.14)*flare*fall(length(p-V(-4.8,0.,0.))*.55)*(.2+base.r);
 c+=V(.045,.1,.2)*smoothstep(51.,55.,t)*max(.0,-n.y);
 }
 if(t>=38.&&t<43.&&p.y<1.4){float distToBoot=length((p.xz-P(3.58,-.07))*P(1.16,2.)); c*=1.-.74*exp(-sq(distToBoot*2.1))*smoothstep(.56,.8,n.y);}
 if(base.x<0.)c=-base;
 float fog=0;
 if(t<12.|| (t>23.&&t<51.)){
 float factor=t<12.?.012:.008;
 fog=1.-exp(-max(0.,dist-(t<12.?6.:22.))*factor);
 if(p.y< -2.&&t<51.)fog=max(fog,.99*smoothstep(2.,14.,-p.y));
 if(dist>16.)fog=max(fog,.34*smoothstep(16.,48.,dist));
 V mist=mix(V(.29,.31,.44),V(.72,.57,.57),smoothstep(-.55,.09,dot(-view,h.u)));
 mist+=V(.39,.19,.08)*fall(length((v.pos.xy/h.time.z-P(.5,.25))*P(2,-2)-h.sun.xy)*2.4);
 c=mix(c,mist,min(.97,fog)*(base.x<0.?.66:1.));}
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
 P e=p-h.engine.xy;
 float d=length(e);
 c+=V(1,.46,.115)*h.engine.z*(.46*fall(d*8.)+.38*fall(e.y*280.)*fall(e.x*4.)+1.42*fall(d*72.));
 if(t>=51.&&t<54.7){
 P m=p*1.77+P(t*.71,t*.54);
 float a=fb(m+fb(m*2.4)*.72);
 float f=smoothstep(.47,.74,a)*.85*fall((t-52.8)*1.6);
 c=mix(c,V(1.36,.93,.73),f);
 }
 if(t<12.||(t>=23.&&t<51.)){
 float k=fb(p*P(3.,13.)+P(-.044*t,5),5);
 float mist=smoothstep(-.07,.42,-p.y+.32*(k-.5))*.38;
 c=mix(c,V(.45,.45,.62)*(.7+k*.58),mist);
 c+=V(.28,.15,.08)*fall(length(p-h.sun.xy)*3.9)*h.sun.z;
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

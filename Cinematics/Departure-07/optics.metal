kernel void shine(texture2d<float,access::read> im [[texture(0)]],texture2d<float,access::write> target [[texture(1)]],uint2 id [[thread_position_in_grid]]){
 V c=0.;for(uint i=0;i<4;i++)for(uint j=0;j<4;j++){
  V color=im.read(id*4+uint2(i,j)).rgb;
  c+=min(V(6.),color*smoothstep(.32,1.52,luma(color)));
 }
 target.write(Q(c/16.,1.),id);
}
// Symmetric depth pairs reject planar gradients. Do this before blooming
// so that a bright filament never picks up a false dark rim.
float ao(depth2d<float,access::read> z,uint2 id,float w){
 float center=1.-z.read(id);
 if(center<.00023)return 1.;
 P offset=P(.573,.819);
 float occlusion=0.;
 for(int j=0;j<10;j++){
  P q=offset*w*(.00125+.000137*float(j*j));
  offset=P(-.73737*offset.x-.67549*offset.y,.67549*offset.x-.73737*offset.y);
  float a=(1.-z.read(uint2(clamp(P(id)+.5+q,P(0),P(w-1,w*.5-1))))-center)/center;
  float b=(1.-z.read(uint2(clamp(P(id)+.5-q,P(0),P(w-1,w*.5-1))))-center)/center;
  P d=P(a,b);
  P horizon=clamp((d-.002)*42.,-1.,1.)*(1.-smoothstep(.06,.16,abs(d)));
  occlusion+=max(0.,horizon.x+horizon.y);
 }
 return exp(-occlusion*.074);
}
// Luminous vapour inside the 28 helical trails. Work in projected nozzle
// radii. The pressure cells taper and advect only down the exhaust line.
V plume(P p,constant U &h){
  P d=h.flash.zw;
  float z=max(.0001,h.engine.w);
  float a=-dot(d,p),b=dot(P(-d.y,d.x),p);
  float u=a/h.flash.y, k=a/z, r=b/z;
  if(k<-.66||u>=1.07||abs(r)>3.25)return V(0);
  float t=h.lens.x, far=t>=94.?1.:0.;
  P air=P(k*.96-9.7*t,r*4.72);
  float curl=fb(air,4)-.52;
  float tooth=fb(air*1.53+P(k*.44,2.2),3);
  float jet=mix(1.,.61,smoothstep(84.7,90.,t))+.5*far;
  float jetStart=smoothstep(-.66,.22,k);
  float taper=1.-smoothstep(.038,1.07,u);
  float cell=cos(4.3*k-2.81*log(1.+max(k,0.))-.47*sin(13.39*t));
  float width=max(.05,.30+.124*cell+.195*curl+.145*tooth);
  width*=mix(1.25,.52,smoothstep(0.,.82,u));
  float center=exp(-sq(r/width));
  float sheath=exp(-sq(r/(.66+.38*curl+.13*tooth+.56*u)));
  float light=exp(-sq(r/(1.96+.33*tooth)));
  float shock=.44+.56*pow(.5-.5*cell,3.);
  V c=V(3.3,2.37,1.28)*center*shock*(1.08-.48*u);
  c+=V(1.65,.69,.14)*sheath*(.18+.69*tooth+.55*curl);
  c+=V(1.04,.33,.079)*light*fall(k*.2)*(.41+.4*curl);
  c+=V(2.27,1.29,.44)*exp(-sq(r*1.42)-sq(k*1.07));
  return jet*jetStart*taper*max(V(0),c);
}
kernel void finish(texture2d<float> im [[texture(0)]], texture2d<float> bright [[texture(1)]],texture2d<float,access::write> result [[texture(2)]],depth2d<float,access::read> z [[texture(3)]],constant U &h [[buffer(1)]],uint2 id [[thread_position_in_grid]]){
 float t=h.time.x;P uv=(P(id)+.5)*P(1,2)/h.time.z,p=(uv-.5)*P(2,-1);
 Q src=im.read(id);V c=src.rgb;
 float radius=src.w*.0068*h.time.z;
 if(radius>.55){
   V soft=src.rgb;P offset=P(.98,.152);float weight=1.;
   for(int j=1;j<=36;j++){
    offset=P(-.73737*offset.x-.67549*offset.y,.67549*offset.x-.73737*offset.y);
    P delta=offset*(radius*sqrt(float(j)/36.))*P(1,2)/h.time.z;
    Q tap=im.sample(linearS,uv+delta);
    float wt=saturate(.19+1.75*tap.w);
    soft+=tap.rgb*wt;weight+=wt;
   }
   c=soft/weight;
 }
 float contact=ao(z,id,h.time.z);
 c*=mix(contact,1.,smoothstep(.21,.75,src.a));
 V b=0.;P dir=P(.62,.78);
 for(int i=0;i<46;i++){
    float f=(i+.5)/46.;
    b+=bright.sample(linearS,uv+dir*P(.072,.144)*f*f*f).rgb;
    dir=P(-.73737*dir.x-.67549*dir.y,.67549*dir.x-.73737*dir.y);
 }
 c+=b*(.32/46.);
 P e=p-h.engine.xy;
 float d=length(e);
 if(h.flash.y>0.){
   c+=plume(e,h);
   P axis=h.flash.zw;e=P(dot(e,axis),dot(e,P(-axis.y,axis.x)));
 }else if(t>=44.46&&t<64.){
   float pitch=.292*smoothstep(46.17,47.76,t);
   e=P(dot(e,P(cos(pitch),sin(pitch))),dot(e,P(-sin(pitch),cos(pitch))));
 }
 c+=V(1,.31,.031)*h.engine.z*(.18*fall(d*10.)+.29*fall(e.y*300.)*fall(e.x*5.)+1.32*fall(d*81.));
 if(t>=49.34&&t<55.74){
    P m=(p+P(1.,tan(.292))*.76*(t-52.8))*1.77;
    float a=fb(m+fb(m*2.4)*.72);
    float f=smoothstep(.46,.74,a)*(.47*fall((t-52.8)*1.6)+.25*fall((t-54.7)*1.7)+.18*fall((t-51.)*1.8));
    f*=smoothstep(49.34,49.76,t)*(1.-smoothstep(55.12,55.74,t));
    c=mix(c,V(1.36,.61,.31),f);
 }
 if(t<12.||(t>=21.75&&t<52.)){
    float k=fb(p*P(3.,13.)+P(-.023*t,5),5);
    float mist=(1.-cloudBlend(t))*smoothstep(-.07,.42,-p.y+.32*(k-.5))*.23*(t<12.?1.:weaveFade(t,p));
    c=mix(c,V(.073,.081,.168)*(.7+k*.58),mist);
    c+=(1.-cloudBlend(t))*V(.092,.024,.004)*fall(length(p-h.sun.xy)*4.13)*h.sun.z*(t<12.?1.:weaveFade(t,p));
 }
 if(h.lens.x>=50.&&h.lens.x<55.){
    P v=p-h.sun.xy;
    float r=length(v);
    float f=smoothstep(51.9,53.9,h.lens.x);
    float echo=exp(-sq((r-.119*f)*232.))*(1.-f)*f;
    c+=glitter(v,V(.237,1.,.71),h.sun.w*.98);
    c+=V(.13,.85,.61)*(echo*.39+h.sun.w*fall(r*11.)*.087);
 }
 if(t>=64.){
    c+=glitter((p-h.sun.xy)*1.55,V(.19,1.,.53),h.sun.w*.88);
    c*=1.-.14*smoothstep(66.,71.,t);
 }
 c+=V(.73,.26,.052)*h.fx.y+V(1.44,.88,.41)*h.flash.x;
 c*=1.-.33*dot(p,p*P(1.,1.6));
 result.write(Q(max(V(0.),c*h.source.x),1.),id);
}
kernel void accumulate(texture2d<float,access::read> linear [[texture(2)]],texture2d<float,access::read_write> output [[texture(4)]],constant U &h [[buffer(1)]],uint2 id [[thread_position_in_grid]]){
 Q c=linear.read(id);if(h.lens.w<1.)c=mix(output.read(id),c,h.lens.w);
 output.write(c,id);
}
V display(V c){
 V x=c*.90;
 V film=(x*(2.51*x+.03))/(x*(2.43*x+.59)+.14);
 film=pow(clamp(film,0.,1.),V(.475));
 return film*V(.988,.978,.978)+V(.012,.014,.022);
}
kernel void grade(texture2d<float,access::read> im [[texture(4)]],texture2d<float,access::write> result [[texture(5)]],texture2d<float> subtitle [[texture(6)]],constant U &h [[buffer(1)]],uint2 id [[thread_position_in_grid]]){
 P uv=(P(id)+.5)*P(1,2)/h.time.z;
 V c=display(im.read(id).rgb);
 c+=.016*(H(P(id)+fract(h.lens.x*3.45)*145.)-.5);
 c*=1.-.81*smoothstep(.717,1.,uv.y)*h.fx.x;
 if(uv.y>.75&&h.fx.x>0.){
    P tx=P(uv.x,(uv.y-.75)*4.);
    float a=subtitle.sample(linearS,tx).r;
    float sh=subtitle.sample(linearS,tx-P(.0007,.009)).r;
    c*=1.-.86*sh*h.fx.x;c=mix(c,V(1.,.94,.816),a*h.fx.x);
 }
 c*=h.time.w;result.write(Q(c,1.),id);
}

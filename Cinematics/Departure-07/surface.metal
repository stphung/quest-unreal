// Physical shadow in the world, broad painted highlights and reflected sky.
// A stable penumbra matters more than tiny changes in specular response.
float sunShadow(depth2d<float> shadow,V p,V n,constant U &h){
 constexpr sampler cmp(coord::normalized,address::clamp_to_edge,filter::linear,compare_func::less_equal);
 V q=sunProjection(p+.00058*h.shadow.x*n,h);
 float m=max(max(abs(q.x),abs(q.y)),abs(q.z-.5)*2.);
 if(m>=1.)return 1.;
 P uv=q.xy*P(.5,-.5)+.5;
 P offset=P(.54,-.72);
 float f=0.,depth=q.z-.00020;
 for(int j=1;j<=12;j++){
  offset=P(-.73737*offset.x-.67549*offset.y,.67549*offset.x-.73737*offset.y);
  f+=shadow.sample_compare(cmp,uv+offset*.00033*sqrt(float(j)),depth);
 }
 return mix(f/12.,1.,smoothstep(.75,1.,m));
}
int infer(V a){
 if(a.r>a.b*1.62 && a.r>.54&&a.g>a.b*1.10)return Gold;
 if(a.r>a.b*1.29&&a.g<a.r*.5)return Cloth;
 if(a.r>a.b*1.23)return Wood;
 if(a.b>a.r*1.18&&a.g>a.r*.78)return Enamel;
 return Stone;
}
float pattern(V p,int type,float size){
 P uv=P(p.x+.712*p.z,p.y-.526*p.z);
 float mask=1.-smoothstep(.005,.075,size);
 float brush=fb(uv*P(6.,9.)+p.y*.076,4)-.47;
 if(type==Wood||type==Bark){
   P z=type==Wood?P(uv.x,p.y+.12*p.z):uv.yx;
   float knot=fb(z*P(2.45,9.),4);
   float grain=noise(z*P(9.,197.)+knot*9.);
   return .58*brush+.36*(knot-.45)+mask*.23*(grain-.53);
 }
 if(type==Cloth||type==Feather){
    float twill=sin(uv.x*853.)*sin(uv.y*777.);
    return .24*brush+.09*twill*(1.-smoothstep(.001,.005,size));
 }
 float g=noise(uv*111.+p.x*35.)-.5;
 float m=type==Skin||type==Eye?.125:1.;
 return m*(.37*brush+mask*(.15*g+.115*(noise(uv*P(78.,240.))-.5)));
}
V lacquer(V surf,V base,int type,V n,V view,V L,float shade,V p,constant U &h){
 float t=h.lens.x;
 float isMetal=type==Gold||type==Steel?1.:0.;
 bool warm=type==Gold;
 bool face=type==Skin,cloth=type==Cloth||type==Hair||type==Feather;
 bool leaf=type==Leaf||type==Grass;
 bool eye=type==Eye||type==Glass;
 float gloss=isMetal>.5?.76:type==Enamel?.48:eye?.89:cloth?.15:.22;
 float ndv=saturate(dot(view,n)),ndl=dot(n,L);
 float edge=pow(1.-ndv,3.);
 float size=max(length(dfdx(surf)),length(dfdy(surf)));
 float brush=pattern(surf,type,size);
 base=lin(base)*clamp(1.+brush, .45,1.47);
 float lambert=pow(saturate((ndl+.13)/1.13),1.45);
 float direct=mix(.09,1.,shade)*lambert;
 V halfDir=normalize(view+L);
 float spec=saturate(dot(n,halfDir)+brush*.016*(.25+.75*isMetal));
 V R=reflect(-view,n);
 float up=n.y*.5+.5;
 float mist=smoothstep(81.,86.,t);
 V sky=mix(V(.175,.204,.37),V(.123,.225,.439),mist);
 V bounce=mix(V(.145,.055,.041),V(.027,.026,.072),mist);
 V key=mix(V(1.63,1.06,.608),V(1.14,1.27,1.69),mist);
 V col=base*(mix(bounce,sky,up)+key*direct);
 // Warm light through the scarf, skin and edges of leaves
 if(face||cloth||leaf)col+=base*V(.92,.312,.136)*saturate(.38-ndl)*(.16+.64*edge);
 V shineColor=mix(V(1.),base*1.1+.13,isMetal);
 float reflectance=gloss*.069+isMetal*.39+edge*(.09+.21*gloss);
 float soft=pow(spec,16.+gloss*48.);
 float hot=pow(spec,92.+gloss*181.);
 col+=key*shineColor*shade*(soft*.41+hot*(1.1+1.7*isMetal))*reflectance;
 // Large studio bounce across curved metal and hand-worked enamel.
 V wrap=normalize(h.r*.67+h.u*.39-h.f*.36);
 float skyband=smoothstep(.05,.43,R.y);
 float fireband=exp(-sq((R.y-.047)*8.1));
 V environment=mix(V(.099,.038,.051),V(.264,.438,.73),skyband)+
   V(.98,.462,.126)*fireband*(.19+.83*max(R.x,0.));
 float stroke=pow(saturate(dot(R,wrap)),14.);
 col+=environment*shineColor*reflectance*(.52+.84*edge);
 col+=shineColor*V(.91,.85,.64)*stroke*gloss*.58;
 V rim=mix(V(.096,.38,.76),V(1.3,.596,.144),smoothstep(-.57,.28,dot(n,h.r)));
 col+=rim*(.117+.68*abs(dot(n,L)))*edge*(.32+.64*gloss);
 if(t>=35.){
  V engine=h.hub-p;
  float heat=length(engine);
  float power=saturate(h.engine.z)*.46+h.source.z*.21;
  float flicker=.94+.06*noise(P(surf.y*3.,t*20.));
  float energy=power*exp(-heat*1.12)*flicker;
  V I=normalize(engine-.45*h.ax);
  float facing=saturate(dot(n,I));
  col+=V(1.,.265,.043)*energy*((base+.07)*(.38+3.1*facing)+
       (1.+5.2*gloss)*pow(max(dot(R,I),.0),12.)+.71*edge);
 }
 if(t>=50.&&t<55.){
    V guide=normalize(h.f*h.time.y+h.r*h.sun.x+h.u*h.sun.y);
    float ref=pow(saturate(dot(guide,R)),45.);
    col+=V(.10,.65,.55)*h.sun.w*(ref*(gloss*.84+.063)+.029*base+.28*edge);
 }
 if(h.planet.w<0.){
  float fill=h.planet.z;
  col+=V(.054,.17,.36)*(.039+1.49*edge)*(.09+max(0.,-dot(n,h.r)))*(.47+.77*gloss);
  col+=V(.63,.18,.033)*fill*(base.r+.059)*(.084+max(0.,dot(n,-h.u))+.53*edge);
  if(face||eye)col+=base*(.33+.39*ndv);
 }
 return col;
}
fragment Q paint(Out v [[stage_in]],depth2d<float> shadow [[texture(0)]],constant U &h [[buffer(1)]]){
 V p=v.p;float t=h.time.x;
 V d=h.eye-p;float dist=length(d);V view=d/max(.001,dist);
 V n=v.n*rsqrt(max(1e-14,dot(v.n,v.n)));if(dot(view,n)<0.)n=-n;
 V base=v.c;bool emitter=base.x<0.;int type=int(v.surface.w+.5);
 if(type==Auto)type=infer(base);
 P q=coords(v.pos.xy,h);
 float depth=dot(-d,h.f);float blur=blurSize(depth,h);
 float shade=sunShadow(shadow,p,n,h);
 V c=emitter?(-base)*(.37+.49*max(-base.r,max(-base.g,-base.b))):
    lacquer(v.surface.xyz,base,type,n,view,h.key,shade,p,h);
 if(type==Eye&&!emitter)c=mix(c,lin(base)*.87,.43);
 if(type==Ember){
    P uv=v.surface.yz;
    float r=length(uv),f=h.lens.x;
    float lag=atan2(uv.y,uv.x)+r*4.8-f*1.25;
    P radial=P(cos(lag),sin(lag));
    float smoke=fb(radial*(3.*r)+f*.27+fb(uv*8.+f*.13),5);
    float disk=exp(-sq((r-.32-.16*(smoke-.5))*14.));
    float shell=pow(saturate(.47+.6*sin(lag*7.+r*11.+smoke*4.)),3.);
    float heat=.48*disk+.25*shell+.47*smoke;
    heat=(heat+.11+1.8*fall(r*3.9))*(.19+.81*base.g+1.84*base.b);
    c=V(1.,.187,.013)*heat*heat*4.1+V(1.42,.92,.36)*(.98*disk+pow(heat,5.)*.53);
    c+=V(.96,1.,1.31)*exp(-sq(r*(6.12-4.11*base.b)))*(.1+base.g*2.71);
 }
 bool distant=t>=54.7&&dist>h.eye.z+44.;
 if(distant){
    float a=fb(P(p.x+p.z*.7,p.y*3.)*1.27,4);
    if(!emitter){
       c+=V(.018,.014,.039)*(.53+a);
       c+=lin(base)*V(.25,.32,.52)*(.76+a);
       c+=V(.137,.049,.065)*max(0.,n.y)*a;
    }
    float mist=exp(-sq(((q.y-h.planet.y)/h.planet.z-.078)*11.));
    c+=V(.076,.084,.17)*mist*(.14+a*.85);
 }
 if(t<12.||(t>=21.75&&t<52.)){
    float fog=1.-exp(-max(0.,dist-(t<12.?5.:11.))*(t<12.?.009:.0095));
    if(p.y< -2.)fog=max(fog,.98*smoothstep(2.,14.,-p.y));
    bool landscape=length(v.n)>1.7;
    V haze=mix(V(.034,.050,.125),V(.215,.112,.117),smoothstep(-.41,.19,dot(-view,h.u)));
    haze+=V(.29,.106,.026)*fall(length(q-h.sun.xy)*4.5)*h.sun.z;
    if(t>49.34&&!landscape)fog*=1.-cloudBlend(t);
    c=mix(c,haze,min(.96,fog)*(emitter?.56:1.));
    if(t>=21.75&&t<25.3&&landscape)c=mix(fabric(q,t),c,weaveFade(t,q));
 }
 if((t>49.34&&t<52.&&length(v.n)>1.7)||(t>=54.7&&t<55.74&&distant))
    c=mix(c,cloudSea(q,t),cloudBlend(t));
 return Q(max(V(0.),c),blur);
}

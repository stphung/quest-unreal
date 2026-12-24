// Kept in the same physical view through the cloud break. No scale keys.
V starfield(P p,float t){
 V col=0;for(int i=0;i<4;i++){
  float k=33.+42.*float(i);P v=p*k;P id=floor(v);float a=H(id+7);if(a<.84)continue;
  P q=fract(v)-.16-.68*P(H(id),H(id+31));float d=length(q);
  float b=H(id+103);float r=.012+k*.00038+.044*pow(b,14.);
  float l=(exp(-sq(d/r))+pow(b,12.)*.48*exp(-d*8.))*(.81+.16*sin(t*1.5+345.*a));
  if(i==0&&b>.93)l+=.55*exp(-abs(q.x*q.y)*1150.-d*8.);
  col+=mix(V(.54,.77,1),V(1,.71,.39),H(id-53))*l*(.18+2.1*b*b);
 }
 return col;
}
V space(P p,float t){
 // Coloured dust lanes, partially obscured by a closer web of dark clouds.
 P uv=P(p.x,p.y-.38*p.x);
 float a=fb(uv*P(1.95,3.5)+3.2,7),b=fb(uv*P(3.2,9.6)+a*2.91,7);
 float w=uv.y+.57*a-.41+.16*(b-.5);
 float dust=fb(uv*P(7.,26.)+b*3.6,6);
 float cloud=.34*exp(-sq(w*4.73))+.66*exp(-sq(w*11.+b*3.4-1.7));
 V gas=mix(V(.17,.024,.096),V(.019,.177,.336),smoothstep(.25,.64,a));
 gas+=V(.17,.066,.14)*smoothstep(.55,.8,dust);
 gas*=pow(max(.02,b)*1.36,3.2)*cloud*(.21+1.72*dust);
 gas+=V(.019,.017,.082)*exp(-sq((w-.112)*4.2))*(.12+1.7*a);
 float absorption=.77*smoothstep(.46,.81,dust+.07*b)*exp(-sq(w*11.4-.52));
 return (V(.0012,.0032,.012)+gas+starfield(p,t)*(.42+.62*cloud))*(1.-absorption);
}
V fabric(P p,float t){
 P at=(p+P(t*.009,-t*.002))*.73+P(.4,-.13);
 float k=fb(at*P(3,4)+.9,6);
 return space(at,t)+V(.16,.035,.176)*sq(k)*exp(-sq((p.y+sin(t*.4+p.x*2.)*.11)*3.1));
}
V cloudSea(P p,float t){
 float d=t-51.;
 float a=smoothstep(51.48,54.94,t);
 P along=P(1.,tan(.292)),moving=p+along*.385*d;
 P v=moving*P(1.5,2.6);
 float n=fb(v*1.52+fb(v*2.)*.76,8);
 float field=n-moving.y*.34;
 float edge=field-.51;
 V base=mix(V(.032,.028,.083),V(1.45,.53,.105),smoothstep(.13,.78,n));
 V night=space(p+P(.49,.115)+.012*(t-54.7)*along,t);
 V dusk=mix(V(.81,.24,.093),V(.031,.019,.094),smoothstep(-.25,.64,moving.y));
 V c=mix(mix(dusk,night,a),base,smoothstep(.39,.59,field));
 c*=mix(V(.27,.24,.53),V(1.),smoothstep(-.43,.03,p.y-.30*p.x));
 return c+(V(1.7,.59,.099)*fall(edge*17.)+V(.89,.3,.092)*fall(edge*5.))*(1.-a);
}
V daylight(P p,V ray,constant U &h){
 float t=h.time.x;P s=h.sun.xy;
 P a=P(ray.x*1.42-ray.z*.82+.004*t,ray.y);
 float k=fb(a*P(2.57,5.7)+3.2,7);float u=fb(a*P(5.,13.)+k*1.88,6);
 float f=smoothstep(-.13,.48,ray.y+.39*k-.21);
 V c=mix(V(.61,.224,.131),V(.009,.029,.080),f);
 float dist=length(p-s);float power=h.sun.z;
 c+=V(.95,.365,.068)*fall(dist*4.)*power;
 float v=k+.26*u-.13;
 V cloud=mix(V(.062,.043,.114),V(.373,.219,.265),u)
        +V(1.01,.29,.048)*fall(dist*4.13)*1.18*power;
 c=mix(c,cloud,smoothstep(.36,.68,v));
 c+=V(1.,.467,.156)*fall(dist*2.96)*power*fall((v-.55)*28.);
 c+=V(1,.61,.27)*power*(1.35*fall(dist*11.)+6.*(1.-smoothstep(.039,.043,dist)));
 c+=starfield(p+P(.002*t,0),t)*smoothstep(.11,.48,ray.y)*.34;
 return c;
}
fragment Q sky(Q pos [[position]],constant U &h [[buffer(1)]]){
 float t=h.time.x;P p=coords(pos.xy,h);
 V ray=normalize(h.f+(p.x*h.r+p.y*h.u)/h.time.y);
 V c;P s=h.sun.xy;
 if(t>=12.&&t<21.75)c=fabric(p,t);
 else if(t>=54.7){
  P at=p+P(.49,.115)+(min(t,64.)-54.7)*P(1.,tan(.292))*.012;
  if(t>=64.)at=p*.84+P(.31,-.075);
  c=space(at,t)*(t>=64.?.65:(1.-.17*smoothstep(61.,64.,t)));
  P limb=(p-h.planet.xy)/max(.24,h.planet.z);
  float mist=fb(limb*P(3,8)+t*.013,5);
  float halo=exp(-sq(limb.y*2.9-.4)-sq(limb.x*1.51));
  c+=V(.66,.147,.054)*halo*(.115+mist*.67)*(1.-smoothstep(61.,68.,t));
  c+=V(.068,.084,.199)*fall(length((limb-P(-.26,.08))*P(1.4,2.7))*1.35);
  if(t>=64.){
    float dust=fb(P(p.x*3.,p.y*7.)+2.33,6);
    float veil=p.y-.34*p.x+.17+.18*(dust-.5);
    c+=V(.011,.058,.09)*dust*dust*exp(-sq(veil*3.9));
    c+=V(.005,.25,.139)*fall(length(p-s)*11.)*h.sun.w;
  }
 }else c=daylight(p,ray,h);
 if(t>=49.34&&t<55.74)c=mix(c,cloudSea(p,t),cloudBlend(t));
 if(t>=21.75&&t<25.3)c=mix(fabric(p,t),c,weaveFade(t,p));
 c+=glitter(p-s,V(.45,1,.72),h.sun.w);
 return Q(c,min(1.,h.lens.z));
}

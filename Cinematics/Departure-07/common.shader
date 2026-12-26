// Shared by both computers. metal.shader and direct3d.shader each define the words
// in capitals, fill2 and fill3, then join these files to the graphics system.
CONSTANT int Auto=0, Wood=1, Gold=2, Steel=3, Enamel=4, Leather=5, Cloth=6, Skin=7, Hair=8, Eye=9, Stone=10, Bark=11, Leaf=12, Grass=13, Glass=14, Thread=15, Cloud=16, Sky=17, Ember=18, Feather=19;
float sq(float a){return a*a;}
float fall(float x){return exp(-abs(x));}
V lin(V c){return pow(max(fill3(0.),c),fill3(2.05));}
float luma(V c){return dot(c,V(.2126,.7152,.0722));}
P coords(P pix,FRAME){return ((pix-h.shadow.zw)/h.time.z-P(.5,.25))*P(2,-2);}
V sunProjection(V p,FRAME){
 V q=p-h.centre;
 return V(dot(q,h.sx)/h.shadow.x,dot(q,h.sy)/h.shadow.x,.5-dot(q,h.key)/h.shadow.y);
}
// Where a point falls in the light's view and in the camera's.
Q shadowPoint(Pt a,FRAME){
 if(a.c.x<0.)return Q(0.,0.,-1.,1.);
 return Q(sunProjection(a.p,h),1.);
}
Q screenPoint(Pt a,FRAME){
 V d=a.p-h.eye;float z=dot(d,h.f);
 return Q(h.time.y*dot(d,h.r),2*h.time.y*dot(d,h.u),z-.022,z)+Q(h.shadow.zw*P(2,-4)*z/h.time.z,0,0);
}
// One triangle that covers the picture.
Q corner(uint id){return Q(id==1?3.:-1.,id==2?3.:-1.,1,1);}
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
float blurSize(float depth,FRAME){
 return saturate((abs(1.-h.lens.y/max(.004,depth))-.044)*h.lens.z);
}

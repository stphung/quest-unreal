// Cutaway beneath the lever. Two small pinions mesh with the big
// wheel and retract the locking dogs before the threads can run.
V flame(float f){return light(amber*f);}
void wheelAt(V center,int teeth,float phase,float charged){
 const float radius=.026f*teeth;
 auto spoke=[&](int i){return polar(tau*i/teeth+phase);};
 V rim=rgb(0x84472b);
 for(int j=0;j<teeth;j++){
  V radial=spoke(j),across=cross(Z,radial);
  V tip=center+radial*radius;
  box(tip,radial*.054f,across*.037f,Z*.081f,brass);
  box(tip+Z*.081f,radial*.051f,across*.031f,Z*.006f,gold*.89f);
  if(j%3==0){
   box(center+radial*radius*.568f,radial*radius*.365f,across*.048f,Z*.063f,rim);
   line(center+Z*.067f+radial*radius*.25f,tip+Z*.067f-radial*.088f,.011f,gold);
   ball(tip+Z*.09f-radial*.107f,V{.028,.028,.02},gold,9);
  }
 }
 for(int side:{-1,1}){
  ring(center+Z*.057f*side,X,Y,radius-.093f,.051f,rim,48);
  ring(center+Z*.093f*side,X,Y,radius-.143f,.013f,gold,48);
  ring(center+Z*.089f*side,X,Y,radius-.179f,.008f,flame(.32f+2.7f*charged));
 }
 line(center-Z*.52f,center+Z*.14f,radius*.38,iron,36);
 ring(center+Z*.145f,X,Y,radius*.345f,.021,brass);
 ring(center+Z*.155f,X,Y,radius*.27f,.009f,flame(.4f+2.25f*charged));
 auto jewel=[&](float scale,float depth,V color){
  V a=polar(phase+PI*.25f)*scale*radius,b=cross(Z,a);
  box(center+Z*depth,a,b,Z*.02f,color);
 };
 jewel(.163,.17,brass);jewel(.122,.192,flame(.61f+3.1f*charged));
}
void lockworks(float t){
 float f=S(60.48f,63.34f,t),pulse=S(61.33f,61.69f,t),open=S(62.04f,63.07f,t);
 V eye={-.03f-1.69f*f,.38f+.47f*f,1.35f+2.31f*f};
 camera(eye,V{0,-.09f*f,0},1.43f,-.173f+.257f*f);
 h.planet={length(eye)-.08f,1.6f,.042f+.28f*open,-1};
 block(-Z*.89f,V{9,7,.22},rgb(0x191529));
 for(int i=-8;i<=8;i++){
  V d=V{i*.41f,0,-.539f};
  block(d,V{.194f,4,.026f},i%2?slate*.25f:oak*.31f);
  for(float j:{-1.f,1.f})ball(d+Y*j*1.35f+Z*.031f,V{.04,.04,.03},brass,10);
 }
 for(int j=0;j<6;j++){
   float r=.43f+.13f*j;
   ring(-Z*.259f,X,Y,r,j%2?.021f:.043f,j%2?flame(.34f+pulse*.81f):brass);
 }
 float spin=.22f+.64f*S(60.55f,61.66f,t)+1.23f*S(61.67f,63.012f,t);
 wheelAt(O,36,spin,pulse);
 for(float s:{-1.f,1.f}){
  V pivot=X*(1.404f*s);
  wheelAt(pivot,18,-2*spin+PI/18,open);
  for(float j:{-1.f,1.f}){
   V hub=X*1.404f*s+Y*.713f*j;
   wheelAt(hub-Z*.244f,12,spin*3,.75f*pulse);
   line(hub-X*2.3f-Z*.31f,hub+X*2.3f-Z*.31f,.035f,brass);
   V a=Y*s*(1.27f+.44f*open)+X*j*.68f;
   block(a,V{.117,.47,.081},brass);
   block(a+Z*.083f,V{.088,.46,.01},iron);
   block(a+Z*.099f,V{.011,.39,.012},flame(.67f+2.84f*open));
  }
  V latch=X*s*(1.77f+.56f*open)+Z*.19f;
  block(latch,V{.73f,.152f,.077f},slate);
  for(int j=0;j<7;j++)block(latch+X*s*(-.59f+j*.19f),V{.04f,.173f,.088f},j%2?brass:oak);
  box(latch-X*s*.74f,(X+Y)*.141f,(X-Y)*.141f,Z*.091f,brass);
  box(latch-X*s*.74f+Z*.098f,(X+Y)*.088f,(X-Y)*.088f,Z*.01f,flame(.1f+3*pulse));
 }
 motes(t,.22,110,amber*1.61f,.004f);
 h.engine=screen(Z*.21f,.24f+.63f*expf(-abs(t-61.65f)*9)+.59f*S(63.03f,63.32f,t));
}
V strand(float u,int i){
 float a=17.6f*u+tau*i/6.f;
 return keel(u,.352f+.163f*sinf(a),1,.228f+.039f*cosf(a))+.018f*Y;
}
void conduit(float t){
 const float head=.825f-.84f*S(63.28,66.91,t);
 for(int i=0;i<6;i++){
  vector<V> path;vector<float>w;
  for(int j=0;j<=94;j++){
   float u=mixv(max(.012f,head),.84f,j/94.f);
   path.push_back(strand(u,i));
   w.push_back(.008f+.016f*expf(-abs(head-u)*15.f));
  }
  tube(path,w,i%3?flame(1.82f):light(V{1.81f,1.34f,.59f}),7);
  V fire=strand(max(.012f,head),i);
  ball(fire,V{.124,.035,.032},flame(4.8f),10);
 }
 for(int j=0;j<9;j++){
  float u=.116f+j*.082f;
  float k=S(u+.012f,u-.05f,head);
  V p=keel(u,.604,1,.26f);
  box(p,(X+Y)*.076f,(X-Y)*.076f,Z*.023f,brass);
  box(p+Z*.028f,(X+Y)*.048f,(X-Y)*.048f,Z*.017f,flame(.13f+2.84f*k));
 }
 seed=413;
 for(int i=0;i<95;i++){
  float u=head+rnd(0,.23);
  if(u>.85f)continue;
  float a=rnd(0,tau)+t*5;
  V p=strand(u,i%6)+V{0,cosf(a),1+sinf(a)}*(u-head)*2.7f;
  line(p,p+X*.067f,rnd(.003,.012),flame(rnd(1,3)),5);
 }
 h.engine=screen(strand(max(.012f,head),2),.91f);
}
// Outer vanes are driven by two counter-rotating races. Seen from the
// stern, the leaves open to reveal a white core and twist the gold threads.
void races(float t){
 const V origin={-5.22f,.35f,0};
 float load=S(66.67f,70.3f,t),flare=S(77.78f,78.14f,t);
 float charge=.21f+load*.82f+2.f*flare;
 float progress=max(0.f,t-66.65f);
 float spin=.42f*progress+.4f*progress*min(3.3f,progress);
 for(int j=0;j<3;j++){
  float r=1.016f-.212f*j;
  V o=origin-X*(.565f+.082f*j);
  ring(o,Y,Z,r,.059f,j==1?slate:brass,80);
  ring(o-X*.055f,Y,Z,r,.012f,flame(1.88f*charge),80);
  ring(o-X*.06f,Y,Z,r-.037f,.007f,gold,80);
  for(int i=0;i<24;i++){
   float a=tau*i/24+spin*(j==1?1.f:-.69f);
   V d=Y*cosf(a)+Z*sinf(a),b=cross(d,X);
   V tip=o+d*r;
   box(tip,d*.072f,b*.018f,X*.072f,i%3?brass:gold);
   if(i%3==0){
    V p=tip-X*.083f;
    box(p,(b+d)*.046f,(b-d)*.046f,X*.018f,iron);
    box(p-X*.023f,(b+d)*.03f,(b-d)*.03f,X*.009f,flame(.32f+charge*2.37f));
   }
  }
 }
 // The hot throat sits immediately behind the iris leaves.
 if(t<74.46f || t>=77.25f){
  V throat=origin-X*.747f;
  ball(throat,V{.031f,.547f,.547f},light(amber*1.46f*charge),48);
  for(int k=1;k<=5;k++)ring(throat-X*.032f,Y,Z,.077f*k,.009f,flame(2.13f*charge),52);
  ball(throat-X*.041f,V{.012,.185,.185},light(V{3.4f,2.27f,1.02f}*charge),24);
 }
 for(int i=0;i<12;i++){
  float a=tau*i/12+.39f*spin;
  V d=Y*cosf(a)+Z*sinf(a),b=cross(d,X),o=origin-X*.79f;
  float open=.076f+.374f*S(67.48f,70.25f,t)+.192f*flare;
  V p=o+d*.647f,q=o+open*(d*.765f+b*.659f);
  V r=p+b*.136f,s=q+X*.072f-b*(.32f*open);
  quad(p-b*.2f,r,q+b*.26f*open,s,i%2?slate:rgb(0x47323a));
  line(r-X*.018f,q+b*.26f*open,.016f,brass);
  line(s,q+b*.26f*open,.014f,flame(2.7f*charge));
  ball(p-X*.019f,V{.022,.022,.022},gold,10);
 }
 seed=345;
 for(int j=0;j<148;j++){
  float f=fmodf(t*rnd(.18f,.56f)+rnd(),1);
  float a=j*2.4f+spin*.28f+f;
  V d=Y*cosf(a)+Z*sinf(a),b=cross(d,X);
  float r=(1.03f+f*f*rnd(.44f,1.9f));
  V p=origin+d*r-X*(.66f+.61f*f);
  float w=.013f*load*S(1,.1,f);
  if(w>.0004f)line(p,p-(b*.65f+d*f)*.082f,w,flame(3.3f),5);
 }
 if(t>=77.25f){
  float ignition=S(77.83,78.22,t);
  if(ignition>.001f){
   ball(origin-X*.85f,V{.18f+ignition*1.81f,.58f,.58f}*ignition,light(V{8,4.3,1.38}),24);
   for(int i=0;i<45;i++){
    float a=i*tau/45.f;
    V d=Y*cosf(a)+Z*sinf(a),p=origin-X*.78f+d*.38f;
    tube({p,p-X*ignition*1.48f+d*.121f,p-X*ignition*5.8f+d*.38f},{.028f,.036f,.004f},flame(3.3f),6);
   }
   ring(origin-X*(.92f+ignition*.89f),Y,Z,.54f+2.62f*ignition,.029f,flame(3.7f),96);
  }
 }
 h.engine=screen(origin-X*.78f,.245f+.58f*load+2.36f*flare);
}

// Cutaway beneath the lever. Two small pinions mesh with the big
// wheel and retract the locking dogs before the threads can run.
V flame(float f){return light(amber*f);}
void bearing(V center,float phase,float r,float charge){
 using namespace craft;
 V a=polar(phase),b=cross(Z,a);
 V p=center+Z*.155f;
 V jewel=light(mixv(V{.064f,.59f,.72f},amber*2.92f,charge));
 line(p-Z*.065f,p+Z*.027f,r*.246f,night,52);
 ring(p+Z*.024f,X,Y,r*.231f,r*.025f,gold,80);
 for(int k=0;k<8;k++){
   float t=phase+tau*k/8;
   V d=polar(t),s=cross(Z,d),seat=center+Z*.134f+d*(r*.305f);
   slab(seat,d*(.042f*r),s*(.053f*r),Z*.018f,.007f,k%2?brass:bronze);
   ball(seat+Z*.019f,V{.016,.016,.013}*(1.12f*r),pale,12);
   if(k%2)continue;
   V base=p+d*(r*.208f);
   tube({base-s*(.108f*r),base+Z*.01f,base+s*(.108f*r)},{.013f,.008f,.013f},brass,8);
 }
 lozenge(p+Z*.036f,a*(.209f*r),b*(.209f*r),Z*.031f,brass,jewel);
}
void pawl(V p,float sign,float pulse){
 using namespace craft;
 V axis=X*sign,z=p+Z*.097f;
 slab(p,X*.744f,Y*.162f,Z*.086f,.028f,night);
 for(float k:{-1.f,1.f}){
   V edge=p+Y*(.139f*k);
   slab(edge,axis*.736f,Y*.029f,Z*.103f,.011f,brass);
   line(z-axis*.44f+Y*k*.089f,z+axis*.61f+Y*k*.089f,.012f,gold);
 }
 for(int j=0;j<7;j++){
   V pin=p+axis*(-.48f+j*.187f);
   slab(pin,axis*.047f,Y*.181f,Z*.113f,.015f,bronze);
   slab(pin+Z*.113f,axis*.03f,Y*.114f,Z*.011f,.007f,brass);
   for(float s:{-1.f,1.f})ball(pin+Z*.115f+Y*.139f*s,V{.02,.02,.014},pale,12);
 }
 V tip=p-axis*.725f;
 slab(tip,(X+Y)*.133f,(X-Y)*.133f,Z*.122f,.019f,gold);
 slab(tip+Z*.126f,(X+Y)*.106f,(X-Y)*.106f,Z*.016f,.008f,night);
 for(float k:{-1.f,1.f}){
   V v=tip+Y*.105f*k+Z*.144f;
   tube({v+axis*.084f,v-axis*.02f,v-axis*.124f-Y*.092f*k},{.006f,.012f,.007f},brass,8);
 }
 lozenge(tip+Z*.148f,X*.086f,Y*.098f,Z*.027f,bronze,light(mixv(turquoise*.54f,amber*1.79f,pulse)));
}
void wheelAt(V center,int teeth,float phase,float charged){
 const float radius=.026f*teeth;
 auto spoke=[&](int i){return polar(tau*i/teeth+phase);};
 V rim=rgb(0x77321c);
 using namespace craft;
 for(int j=0;j<teeth;j++){
  V radial=spoke(j),across=cross(Z,radial);
  V tip=center+radial*radius;
  slab(tip,radial*.054f,across*.037f,Z*.081f,.010f,brass);
  slab(tip+Z*.081f,radial*.046f,across*.024f,Z*.009f,.004f,gold*.81f);
  slab(tip+Z*.09f-radial*.009f,radial*.022f,across*.011f,Z*.004f,.002f,bronze*.66f);
  if(teeth==36){
    V mount=tip-radial*.099f;
    V boss=mount+Z*.108f;
    slab(mount,radial*.051f,across*.064f,Z*.075f,.014f,night);
    ring(boss,X,Y,.029f,.007f,gold,18);
    line(boss-Z*.049f,boss+Z*.006f,.022f,brass,8);
    line(boss-across*.014f+Z*.008f,boss+across*.014f+Z*.008f,.004f,black);
  }
  if(j%3==0){
   V spoke=center+radial*radius*.568f;
   slab(spoke,radial*radius*.365f,across*.051f,Z*.063f,.013f,rim);
   slab(spoke+Z*.061f,radial*radius*.32f,across*.032f,Z*.011f,.006f,night);
   if(teeth==36){
      for(float k:{-1.f,1.f}){
        V joint=center+Z*.053f+radial*radius*.39f;
        tube({joint,joint+radial*.09f+across*.062f*k,tip-radial*.227f+across*.171f*k+Z*.06f},
              {.014f,.024f,.011f},bronze,8);
      }
      lozenge(spoke+Z*.088f,radial*.073f,across*.045f,Z*.015f,brass,light(mixv(turquoise*.57f,amber*2.35f,charged)));
   }
   line(center+Z*.074f+radial*radius*.25f,tip+Z*.074f-radial*.088f,.0078f,gold);
   ball(tip+Z*.09f-radial*.107f,V{.028,.028,.02},gold,9);
  }
 }
 for(int side:{-1,1}){
  ring(center+Z*.057f*side,X,Y,radius-.093f,.051f,night,128);
  ring(center+Z*.093f*side,X,Y,radius-.143f,.013f,gold,48);
  ring(center+Z*.089f*side,X,Y,radius-.179f,.008f,flame(.32f+2.7f*charged));
 }
 line(center-Z*.52f,center+Z*.14f,radius*.38,iron,36);
 ring(center+Z*.145f,X,Y,radius*.345f,.021,brass);
 ring(center+Z*.155f,X,Y,radius*.27f,.009f,flame(.4f+2.25f*charged));
 bearing(center,phase,radius,charged);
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
   V anchor=X*2.46f*s+Y*.713f*j;
   line(hub-Z*.326f,anchor-Z*.326f,.038f,brass,10);
   craft::slab(anchor-Z*.418f,X*.086f,Y*.169f,Z*.161f,.027f,craft::night);
   craft::lozenge(anchor-Z*.252f,X*.083f,Y*.104f,Z*.028f,brass,craft::bronze);
   craft::slab(hub-Z*.383f,Y*.082f,X*.42f,Z*.115f,.018f,craft::bronze);
   V a=Y*s*(1.27f+.44f*open)+X*j*.68f;
   block(a,V{.117,.47,.081},brass);
   block(a+Z*.083f,V{.088,.46,.01},iron);
   block(a+Z*.099f,V{.011,.39,.012},flame(.67f+2.84f*open));
  }
  // The latch rides in front of the axle caps. A shorter pin slides
  // out of the clutch before the rack withdraws.
  V latch=X*s*(1.77f+.56f*open)+Z*(.381f+.064f*open);
  V stud=latch-X*s*.723f;
  line(stud,stud-Z*(.248f-.088f*open),.075f,craft::bronze,24);
  V bracket=X*s*2.39f;
  for(float k:{-1.f,1.f}){
    V cleat=bracket+Y*.248f*k;
    craft::slab(cleat-Z*.015f,X*.134f,Y*.061f,Z*.498f,.021f,craft::night);
    craft::slab(cleat+Z*.49f,X*.146f,Y*.064f,Z*.017f,.009f,brass);
    for(float d:{-1.f,1.f})ball(cleat+Z*.51f+X*d*.089f,V{.027,.027,.018},craft::pale,10);
  }
  pawl(latch,s,pulse);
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
  craft::lozenge(p,X*.13f,Y*.13f,Z*.041f,brass,flame(.13f+2.84f*k));
 }
 seed=413;
 for(int i=0;i<95;i++){
  float u=head+rnd(0,.23);
  if(u>.85f)continue;
  float a=rnd(0,tau)+t*5;
  V p=strand(u,i%6)+V{0,cosf(a),1+sinf(a)}*(u-head)*2.7f;
  const float r=rnd(.003,.012),glow=rnd(1,3);
  line(p,p+X*.067f,r,flame(glow),5);
 }
 h.engine=screen(strand(max(.012f,head),2),.91f);
}

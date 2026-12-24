// 28 binding stones in two alternating collars. The outer rim idles, the
// inner race catches the pulse from the keel and drives the iris open.
namespace forge {
using namespace craft;
void iris(V origin,float t,float load,float kick){
 V p=origin-X*.837f;
 const float angle=.29f*(t-66.66f)*load, open=.057f+.359f*S(67.44f,70.37f,t)+.163f*kick;
 for(int j=0;j<14;j++){
    float a=tau*j/14+angle;
    V d=radial(a),b=cross(X,d),hinge=p+d*.622f;
    // Each leaf lies just above the bevel of the preceding leaf.
    V tip=p+radial(a+.85f)*open-X*.008f;
    V mid=mixv(hinge,tip,.42f)+b*.12f-X*.054f;
    V inner=tip+radial(a+.85f+PI*.5f)*open*.46f;
    V rear=hinge+b*.19f;
    V lower=hinge-b*.155f+X*.043f;
    V edge=tip-b*.014f+X*.026f;
    V col=(j%2?slate:night)*.81f;
    {
      SurfaceScope metal(Surface::Steel);
      tri(lower,mid,edge,col*.91f);tri(hinge,lower,mid,col*.75f);
      tri(mid,hinge,rear,col*1.32f);tri(mid,rear,inner,col*1.35f);
      tri(mid,inner,tip,col);tri(mid,tip,edge,col*.71f);
    }
    tube({hinge-X*.011f,mid-X*.008f,tip-X*.006f},{.013f,.011f,.005f},brass,7);
    line(hinge-X*.016f,mid-X*.016f,.004f,pale);
    line(tip-X*.011f,inner-X*.011f,.012f,light(amber*(.37f+3.98f*load)));
    V cap=hinge-X*.024f;
    ball(cap,V{.023,.039,.039},brass,10);
    ball(cap-X*.019f,V{.009,.018,.018},black,8);
 }
}
void firebox(V p,float load,float pressure){
 // A convex screen of rippling flame at the back of the throat. The lens
 // moves around it and the blades uncover the flame instead of fading up.
 SurfaceScope mat(Surface::Ember);
 for(int j=0;j<120;j++){
    V d=radial(tau*j/120),e=radial(tau*(j+1)/120);
    for(V a:{O,d,e})vtx(p+.566f*a,-X,V{.71f,load,pressure},a);
 }
}
void sparks(V origin,float t,float load,float kick,float spin){
 seed=345;
 for(int j=0;j<254;j++){
    float f=fmodf(t*rnd(.165f,.49f)+rnd(),1.f);
    float a=j*2.4f+spin*.27f+f;
    V d=radial(a),b=cross(d,X);
    float r=1.034f+f*f*rnd(.46f,1.72f);
    V p=origin+d*r-X*(.67f+.74f*f);
    float w=rnd(.003f,.017f)*load*S(1,.28f,f)*S(0,.14f,f);
    float streak=rnd(.035f,.23f)*(1+kick);
    if(w>.0004f){
     V v=unit(b*.44f+d*f-X*.33f)*streak;
     tube({p-v,p-v*.4f,p},{.0004f,w*.66f,w},light(V{3.7f,1.51f,.29f}*(.62f+.48f*sinf(f*20.f+j))),5);
    }
 }
}
void animate(float t,float wheel){
 Transform save=tr;
 V origin=V{-5.22f,.35f,0};
 tr={save.at(origin),save.x*wheel,save.y*wheel,save.z*wheel};
 const float load=S(66.67f,70.3f,t),kick=S(77.60f,78.13f,t);
 const float drive=S(66.23f,67.85f,t);
 const float progress=max(0.f,t-66.64f);
 float spin=.32f*progress*drive+.39f*progress*min(3.3f,progress)+.41f*kick;
 const float power=.04f+.12f*S(42.34f,45.3f,t)+drive*.59f+load*.41f+1.19f*kick;
 const bool close=(t>=66.66f&&t<70.54f)||(t>=77.25f&&t<78.13f);
 // Concentric housings extend into the wooden stern. Their side is visible
 // both during construction and during departure.
 {
  SurfaceScope metal(Surface::Steel);
  tube({O+X*.27f,-X*.11f,-X*.35f,-X*.48f,-X*.85f},
        {.53f,.73f,.91f,1.02f,.99f},night,64);
  for(int k=0;k<5;k++){
    float u=k/4.f;
    band(-X*(.064f+.58f*u),.736f+.299f*sqrtf(u),.046f,k%2?.031f:.052f,k%2?bronze:brass);
  }
 }
 for(int i=0;i<14;i++){
   float a=tau*(i+.5f)/14.f;
   V d=radial(a),b=cross(X,d);
   V a0=d*.78f+X*.173f,b0=d*1.14f-X*.54f;
   V joint=d*1.148f-X*.244f;
   tube({a0,joint,b0},{.052,.077,.043},bronze,8);
   tube({a0+d*.025f,joint+d*.066f,b0+d*.032f},{.011f},light(amber*power*1.78f));
   line(b0-b*.046f,b0+b*.046f,.031f,gold,9);
 }
 // The casting stays full size on a splined mandrel. Feed the Forge
 // along the shaft before twisting the last eighth turn to lock it.
 const float feed=S(42.05f,43.99f,t),turn=S(43.48f,44.49f,t);
 const float seat=S(43.71f,43.99f,t)*S(44.27f,44.f,t);
 const float gap=2.48f*(1-feed)+.052f*sinf(PI*turn);
 if(t<44.49f){
   tube({-X*.75f,-X*(gap+.51f),-X*(gap+.68f)},{.476f,.48f,.61f},night,52);
   for(int j=0;j<14;j++){
     float angle=tau*j/14;
     V n=radial(angle),a=-X*.43f+n*.671f,b=a-X*(gap+.221f);
     line(a,b,.036f,bronze,10);line(a+n*.03f,b+n*.03f,.012f,light(amber*.82f));
     tube({n-X*.653f,n*.918f-X*(.68f+.385f*gap),n*.97f-X*(.68f+gap)},
          {.043f,.073f,.037f},j%2?brass:gold,8);
   }
   for(int k=0;k<4;k++)
     band(-X*(.65f+gap*(.16f+.227f*k)),.53f,.068f,.041f,k%2?bronze:gold);
 }
 if(t>=43.9f&&t<44.94f){
    seed=3236;
    for(int j=0;j<144;j++){
      float a=rnd()*tau, age=t-43.91f-rnd()*.203f,v=rnd(1.14f,3.3f),wind=rnd(-1.12f,1.12f);
      float life=rnd(.25f,.77f);
      if(age<=0||age>=life)continue;
      V n=radial(a),d=n*v+X*wind;
      V p=-X*.74f+n*1.05f+d*age-Y*(age*age*.98f);
      float hot=S(life,life*.32f,age);
      tube({p-(d-Y*age*1.96f)*.053f,p,p+d*.005f},{.001f,.011f*hot,.001f},light(amber*(1.1f+hot*3.36f)),5);
    }
 }
 if(seat>.01f){
   ring(-X*.66f,Y,Z,1.07f,.048f*seat,light(amber*4.21f*seat),96);
   h.fx.y=.09f*seat;
 }
 const float lock=.72f*(turn-1)+.031f*sinf(turn*PI*2.f);
 Transform carriage=tr;
 tr={carriage.at(-X*gap),carriage.x,carriage.vec(radial(lock)),carriage.vec(radial(lock+PI*.5f))};
 V flange=-X*.70f;
 band(flange,1.032f,.109f,.131f,brass);
 band(flange-X*.122f,1.025f,.067f,.029f,night);
 band(-X*.709f,.641f,.24f,.062f,black);
 for(int i=0;i<2;i++){
   // Two different rotational periods make the engagement legible.
   float theta=(i?1.f:-.64f)*spin;
   float r=i?.695f:.916f;
   V p=-X*(.858f+.083f*i);
   band(p,r,.093f,.054f,night);
   for(float sign:{-1.f,1.f}){
     band(p-X*.046f,r+sign*.08f,.019f,.026f,sign>0?gold:brass);
     ring(p-X*.067f,Y,Z,r+sign*.054f,.007f,light(amber*(power*1.86f+.04f)),96);
   }
   float step=tau/14;
   for(int j=0;j<14;j++){
    float a=step*j+theta;
    V n=radial(a),b=cross(X,n),stud=p+r*n-X*.069f;
    arc(p-X*.044f,r-.059f,r+.059f,a+.068f,step-.136f,.025f,.014f,(j+i)%2?brass:bronze,10);
    arc(p-X*.071f,r-.032f,r+.032f,a+.088f,step-.176f,.006f,.003f,night,10);
    if(close)whirl(p-X*.083f,r,a+.135f,step-.27f,.009f,light(amber*(.10f+power*1.7f)),8);
    V glowing=mixv(turquoise*.32f,amber*2.55f,S(66.51f+.036f*j,67.43f+.092f*j,t));
    lozenge(stud,n*.076f,b*.057f,-X*.027f,gold,light(glowing*(1.f+kick*1.63f)));
    if(close)for(float s:{-1.f,1.f}){
      float a1=a+s*.101f;
      ball(p+radial(a1)*r-X*.084f,V{.010,.014,.014},pale,10);
    }
   }
 }
 // Fourteen curved golden spurs frame the iris like the wings of the crest.
 for(int j=0;j<14;j++){
  float a=tau*j/14+.036f-.041f*spin;
  V d=radial(a),b=cross(X,d);
  V root=d*1.061f-X*.81f,elbow=d*1.22f-X*.56f-b*.047f;
  V tip=d*1.39f+X*.09f+b*.26f;
  thorn(root,elbow,tip,unit(d-X*.14f),.092f,j%2?gold:brass,pale);
  slab(root,d*.089f,b*.081f,X*.051f,.018f,night);
  lozenge(root-X*.057f,d*.07f,b*.048f,-X*.023f,brass,light(amber*(.31f+power*1.31f)));
 }
 firebox(-X*.798f,load,kick);
 iris(O,t,load,kick);
 if(t>=66.66f&&t<79.5f)sparks(O,t,load,kick,spin);
 if(close){
   h.engine=screen(tr.at(-X*.867f),.04f+.093f*load+.35f*kick);
   if(kick>0){
      float f=S(77.93f,78.2f,t);
      // A pressure wave opens outward and golden threads corkscrew aft.
      ball(-X*(.918f+f*.76f),V{.22f+f*2.33f,.51f,.51f}*(.01f+f),light(V{7.f,4.8f,2.33f}),40);
      float jet=S(77.71f,78.06f,t);
      if(jet>.001f)for(int j=0;j<54;j++){
        V d=radial(j*tau/54),p=d*(.25f+.098f*cosf(j*5.f))-X*.919f;
        float speed=3.87f+1.35f*cosf(5*j);
        tube({p,p-X*f*1.8f+d*(.078f*jet),p-X*f*speed+d*(.38f*jet)},
            {.018f*jet,.025f*jet,.002f*jet},light(V{4,2.2,.83}*(.54f+.46f*kick)),6);
      }
      if(jet>.001f)ring(-X*(.86f+f*1.5f),Y,Z,.25f+f*2.7f,.018f*jet,light(V{4,1.57,.57}),128);
   }
 }
 tr=save;
}
}

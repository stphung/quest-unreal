// Retain each strand's identity all the way from a Loom petal into a strake.
// The palette comes from QuestLandscapeLoom.cpp, including jade Woven Reality.
V dye(int id){
 const int thread[]={0xffb43c,0xb464f0,0x64dcc8,0xffdc64,0x64b4ff,0xff8c00,0xb48cdc};
 return rgb(thread[(id/2)%7]);
}
void loomCamera(float t){
 float q=S(12,16,t),f=S(16.45,21.96,t),g=S(21.8,30.6,t);
 float glide=sin(PI*f);
 camera(V{2.65f-4.67f*q+6.73f*f-5.13f*g-1.45f*glide,.79f-.84f*q+1.35f*glide-.38f*f+2.17f*g,
 4.15f+5.41f*q+2.85f*f+2.37f*g-2.69f*glide},
 V{.15f-1.5f*glide-.15f*f,.1f-.26f*f+.94f*g,0},1.58f+.082f*f,.12f-.23f*q+.143f*f-.033f*g);
 h.time.w*=S(12,12.58,t);
 h.sun={.56,.24,.44,0};
}
void weave(){
 float t=T;
 float f=S(16.4,21.6,t),s=1-.43f*f,turn=t*.034f;
 Transform loom={V{-8.91f*f,.63f*f,-.6f*f},rot(X,turn)*s,rot(Y,turn)*s,Z*s};
 tr=loom;
 V violet=rgb(0x694577);
 for(int i=0;i<9;i++){
 float a=2.18f+.065f*i;
 float k=S(21.64-i*.122,17.95-i*.102,T);if(k<=.006)continue;
 vector<V> p;vector<float> w;
 for(int j=0;j<=132;j++){
 float u=j/132.f;
 V pt=polar(u*tau+PI*.9-T*.215)*a+Z*.02f*cosf(u*tau*14);
 V exit=V{14.f*u,1.2f*sinf(4*u+T+i)*u,-.12f*i};
 p.push_back(mixv(pt,exit,S(0,1,(1-k)*u*1.7f)));w.push_back((i%4?.028f:.059f)*k);}
 tube(p,w,i%4==0?gold:i%4==1?brass:violet);
 }
 tr={};
 for(int j=0;j<28;j++){
 int side=(j%2==0)?1:-1;
 int tier=j/2;
 float a=tau*j/28+t*.071;V r=polar(a),up=polar(a+PI*.5f);
 float k=S(14.55+j*.115,18.33+j*.101,t);
 float unspool=S(17.3f+j*.053f,20.68f+j*.043f,t);
 float seat=S(20.55f+tier*.092f,22.25f+tier*.095f,t);
 float hard=S(23.15f+tier*.195f,26.23f+tier*.205f,t);
 V o=loom.at(r*2.42f);float yaw=.5f+.5f*cosf(4*T+j*3);
 if(k<.98){
 V e=o+X*powf(k,3.f)*5.1f;
 box(e,loom.vec(r*.141f+up*.095f)*(1-k),loom.vec(r*.141f-up*.095f)*(1-k),Z*.096f*s,gold);
 box(e+Z*.105f*s,loom.vec(r*.09f+up*.059f)*(1-k),loom.vec(r*.09f-up*.059f)*(1-k),Z*.025f*s,light(amber*(1+1.5f*yaw+2*k)));}
 vector<V> p;vector<float> w;
 // A luminous travelling knot draws each length taut before it hardens.
 for(int i=0;i<=124;i++){
 float u=i/124.f,b=tau*u;
 V petal=r*(1.45f+.93f*cosf(b))+up*(.89f*sinf(b)+.17f*sinf(b*2));
 petal+=Z*(.145f*cosf(5*b+PI*(j%2))+.07f*sinf(j));
 float out=S(.02f,.91f,k*(.45f+1.22f*u)+.56f*S(18,20.4,t));
 float twist=1.8f*T-6.4f*u+j*2.4f;
 V flight=V{mixv(loom.o.x,6.4f,u),.68f*cosf(twist)+.61f*sinf(6*u-T)+.32f*u,.69f*sinf(twist)};
 float v=(tier+.45f)/14;
 float curl=sinf(PI*u);
 V destination=keel(u,v,side,.043f+.022f*cosf(30*u+j*PI));
 float lock=S(20.12f+.067f*tier+u*.5f,21.96f+.081f*tier+u*.54f,t);
 V guide=destination+V{0,1.06f*sinf(7*u+j*.71f+t*2),side*(1.5f*curl+.23f*sinf(j+u*6))}*(1-lock);
 V route=mixv(flight,guide,unspool);
 p.push_back(mixv(loom.at(petal),route,out));
 w.push_back(mixv(.014f+.021f*(j%3==0),.013f+.005f*seat,out)*(1-.61f*hard)*S(31,28.6,t));
 }
 V ink=mixv(dye(j),rgb(0xffb447),hard);
 V c=light(ink*(.84f+.64f*k+.17f*yaw-.34f*seat)*(1-.82f*hard));
 tube(p,w,k<.03f&&j%3==0?violet*1.9f:c,7);
 if(t<24.96f+tier*.155f){
 float dest=t<19?fmodf(t*.74f+j*.185f,1.f):sat((t-19.f-tier*.145f)*.17f);
 float size=(.026+.024f*seat)*(1-S(24.35f+tier*.155f,24.95f+tier*.155f,t));
 ball(p[int(124*dest)],V{size,size,size},light(ink*3.11f),8);}
 }
 // A shuttle passes over and under the longitudinal fibres.
 for(int j=0;j<14;j++){
 float a=S(21.21+j*.143,22.88+j*.175,t);
 if(a==0)continue;
 float hard=S(24.1f+j*.15f,26.7f+j*.17f,t);
 vector<V> path;
 for(int k=0;k<=64;k++){
 float u=k/64.f*a;
 float x=.012f+j*.074f+.012f*sinf(u*14*PI);
 float v=fabsf(1-2*u);
 path.push_back(keel(x,v,u>.5f?1:-1,.066f+.017f*sinf(PI*13*v)));}
 tube(path,{.015f*(1-hard*.7f)*S(31,28.6,t)},light(rgb(0xffdc64)*(1.47f-1.21f*hard)),6);
 }
 if(t<22.9)motes(t,.38,265,amber,.009f*S(22.9,20.2,t));
}

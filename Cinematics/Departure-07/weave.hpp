// Retain each strand's identity all the way from a Loom petal into a strake.
// The palette comes from QuestLandscapeLoom.cpp, including jade Woven Reality.
V dye(int id){
 const int thread[]={0xffb43c,0xb464f0,0x64dcc8,0xffdc64,0x64b4ff,0xff8c00,0xb48cdc};
 // Only the thread itself is luminous. Use linear intensities so the seven
 // dyes stay distinct after the highlight roll-off.
 V color=rgb(thread[(id/2)%7]);
 return color*color*V{1,.93,.92};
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
 V violet=rgb(0x593265);
 // Engraved outer frame comes apart with the threads. It holds the same
 // 28 settings that later reappear on the opposite sides of the Forge.
 {
   using namespace craft;
   for(int j=0;j<28;j++){
     float a=j*tau/28+t*.037f;
     V d=polar(a),b=cross(Z,d);
     float f=S(18.1f+j*.07f,15.52f+j*.033f,t);
     if(f<=.001f)continue;
     V pivot=d*(2.529f+.57f*(1-f));
     slab(pivot,d*.276f*f,b*.226f*f,Z*.071f*f,.034f*f,night);
     V tip=d*(2.992f+.42f*(1-f));
     for(float side:{-1.f,1.f}){
       vector<V> inlay;
       for(int k=0;k<=16;k++){
          float u=k/16.f;
          inlay.push_back(mixv(pivot,tip,f*u)+Z*.074f+side*b*(.163f*f*sinf(u*PI)));
       }
       tube(inlay,{.023f*f},gold,8);
       line(pivot+Z*.068f+b*side*.22f*f,pivot+Z*.064f+b*side*.12f*f+d*.265f*f,.018f*f,brass);
     }
     lozenge(pivot+Z*.093f,d*.239f*f,b*.178f*f,Z*.052f*f,brass,light(dye(j)*(.94f+.5f*sinf(t*4+j))));
     ball(tip+Z*.075f,V{.036,.036,.036}*f,light(amber*1.83f),8);
   }
   for(int i=0;i<7;i++){
     float angle=i*tau/7+.087f*t;
     float f=S(17.92f+i*.1f,15.47f,t);
     if(f<=.005f)continue;
     V n=polar(angle),o=n*.246f*f+Z*.291f;
     thorn(o,o+n*.254f*f+polar(angle-.9f)*f*.18f,n*.784f*f+Z*.158f,Z,.089f*f,night,brass);
     ball(o,V{.049f,.049f,.056f}*f,light(dye(i*2)*1.49f),12);
   }
   float core=S(18.10f,15.63f,t);
   if(core>.001f){
     ring(Z*.3f,X,Y,.242f*core,.027f*core,gold,48);
     ring(Z*.3f,X,Y,.167f*core,.013f*core,light(V{.37,.94,1.32}),48);
     V axis=polar(t*.13f);
     lozenge(Z*.32f,axis*.144f*core,cross(axis,Z)*.129f*core,Z*.06f*core,gold,light(V{.17,2.13,1.89}));
   }
 }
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
 float front=shipyard::plankFront(t,tier);
 vector<V> color;V ink=dye(j);
 V o=loom.at(r*2.42f);float yaw=.5f+.5f*cosf(4*T+j*3);
 if(k<.98){
 V e=o+X*powf(k,3.f)*5.1f;
 craft::lozenge(e+Z*.181f*s,loom.vec(r*.156f)*(1-k),loom.vec(up*.101f)*(1-k),Z*.053f*s*(1-k),gold,light(amber*(1+.7f*yaw+2*k)));}
 vector<V> p;vector<float> w;
 // A luminous travelling knot draws each length taut before it hardens.
 for(int i=0;i<=124;i++){
 float u=i/124.f,b=tau*u;
 V petal=r*(1.45f+.93f*cosf(b))+up*(.89f*sinf(b)+.17f*sinf(b*2));
 petal+=Z*(.145f*cosf(5*b+PI*(j%2))+.07f*sinf(j));
 float out=S(.02f,.91f,k*(.45f+1.22f*u)+.56f*S(18,20.4,t));
 float twist=1.8f*T-6.4f*u+j*2.4f;
 V flight=V{mixv(loom.o.x,6.4f,u),.68f*cosf(twist)+.61f*sinf(6*u-T)+.32f*u,.69f*sinf(twist)};

 float curl=sinf(PI*u);
 V destination=shipyard::threadBed(u,tier,side);
 float lock=S(20.12f+.067f*tier+u*.5f,21.96f+.081f*tier+u*.54f,t);
 V guide=destination+V{0,1.06f*sinf(7*u+j*.71f+t*2),side*(1.5f*curl+.23f*sinf(j+u*6))}*(1-lock);
 V route=mixv(flight,guide,unspool);
 p.push_back(mixv(loom.at(petal),route,out));
 float cool=shipyard::hardened(u,front);
 float tip=S(0,.04f,front)*S(1,.96f,front)*expf(-fabsf(front-u)*56.f);
 w.push_back(mixv(.014f+.021f*(j%3==0),.013f+.005f*seat,out)*(1-.75f*cool)*S(31,28.6,t));
 V warm=mixv(ink,rgb(0xffb447),max(cool,tip));
 color.push_back(light(warm*(.83f+.53f*k+.17f*yaw-.44f*seat+tip*1.39f)*(1-.80f*cool)));
 }
 tube(p,w,ink,8,0,&color);
 if(t<23.87f){
    // A second tightly wrapped filament gives each strand a fine gold edge.
    vector<V> twist,twist2;vector<float> radius;
    for(int i=0;i<=124;i++){
       V d=unit(p[min(124,i+1)]-p[max(0,i-1)]);
       V x=unit(cross(d,abs(d.z)<.95f?Z:Y)),y=cross(x,d);
       float a=tau*i/15.f+T*2.4f+j;
       V filament=(x*cosf(a)+y*sinf(a))*w[i]*(1.27f+.68f*k);
       twist.push_back(p[i]+filament);twist2.push_back(p[i]-filament);
       radius.push_back(.193f*w[i]*S(23.87f,22.2f,t));
    }
    tube(twist,radius,light(ink*1.53f),5);
    tube(twist2,radius,light(amber*.98f),5);
    for(int m=0;m<7;m++){
       float u=fmodf(.382f*T+.136f*m+.228f*j,1.f);
       V g=mixv(p[int(124*u)],p[min(124,int(124*u)+1)],124*u-int(124*u));
       float size=.015f*(.75f+.52f*cosf(T*6+2.f*m))*S(23.87f,21.77f,t);
       V offset=V{sinf(13*j+7*u),cosf(8*j+3*u),cosf(j+9*u)};
       if(size>.0004f)ball(g+offset*(.1f+.16f*u)*sinf(u*PI),V{size,size,size},light(ink*1.97f),6);
    }
 }
 if(t<22.17f+tier*.093f){
 float dest=t<19?fmodf(t*.74f+j*.185f,1.f):sat((t-19.f-tier*.145f)*.17f);
 float size=(.037+.014f*seat)*(1-S(21.56f+tier*.093f,22.16f+tier*.093f,t));
 float cursor=124*dest;
 V knot=mixv(p[int(cursor)],p[min(124,int(cursor)+1)],cursor-int(cursor));
 ball(knot,V{size,size,size},light(ink*3.11f),12);}
 }
 // A shuttle passes over and under the longitudinal fibres.
 for(int j=0;j<14;j++){
 float a=S(21.21+j*.143,22.88+j*.175,t);
 if(a==0)continue;
 vector<V> path,threads;vector<float>width;
 for(int k=0;k<=252;k++){
 float u=k/252.f*a;
 float x=.012f+j*.074f+.012f*sinf(u*14*PI);
 float v=fabsf(1-2*u);
 float cool=shipyard::hardened(x,shipyard::plankFront(t,v*13));
 float offset=(.066f+.017f*sinf(PI*13*v))*S(0,.026f,v);
 path.push_back(keel(x,v,u>.5f?1:-1,offset));
 threads.push_back(light(rgb(0xffdc64)*(1.22f-1.01f*cool)));
 width.push_back(.013f*(1-.71f*cool)*S(31,28.6,t));}
 tube(path,width,amber,8,0,&threads);
 }
 if(t<22.9)motes(t,.38,265,amber,.009f*S(22.9,20.2,t));
}

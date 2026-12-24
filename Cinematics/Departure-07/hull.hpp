namespace shipyard {
using namespace craft;
constexpr int courses=14;
// The 28 courses meet the hull at the same position as the live Loom path.
// Each core has gold wire around it. As it cools it widens into one plank.
V threadBed(float u,int i,int side) {
 return keel(u,(i+.45f)/courses,side,.043f+.022f*cosf(30*u+(i*2+(side<0))*PI));
}
// Single moving front shared by the shuttle, each binding knot, cooling
// yarn, cedar, and the camera riding with the middle course.
float plankFront(float t,float i){
 return S(22.16f+.093f*i,26.41f+.133f*i,t);
}
float hardened(float u,float front){
 return S(0,.108f,front-u+.12f*S(.87f,1.f,front));
}
void strakes(int side,float t){
 SurfaceScope wood(Surface::Wood);
 float s=side;
 for(int i=0;i<courses;i++){
   float filled=plankFront(t,i);
   if(filled<.001f) continue;
   float v=i/float(courses);
   V col=mixv(oak,rgb(0x833b21),.5f+.453f*cosf(31.2f*i));
   if(i==0 || i==7|| i==13)col=night;
   float lip=(i==7||i==13)?.035f:.014f;
   vector<V> edge,path;
   const int quality=104;
   for(int j=0;j<=quality;j++){
     float u=filled*j/quality;
     float close=hardened(u,filled);
     float start=v+.032f*(1-close),end=v+.032f+(.03985f)*close;
     V a=keel(u,start,side,lip),b=keel(u,end,side,lip),d=keel(u,end,side,.006f);
     if(j){
       quad(path.back(),a,b,edge.back(),col);
       quad(edge.back(),b,d,edge.back()-Z*(s*(lip-.006f)),col*.54f);
       if(i==courses-1)quad(edge.back(),b,b*V{1,1,0},edge.back()*V{1,1,0},rgb(0x663025));
     }
     path.push_back(a);edge.push_back(b);
   }
   tube(edge,{i==0||i==7||i==13?.018f:.009f},i==0||i==7||i==13?brass:oak*.53f,6);
   if(filled<1.f){
     float a=filled;
     V p=threadBed(a,i,side);
     float f=.061f*S(0,.08f,filled)*S(1,.96f,filled);
     if(f>.0001f){
       ball(p,V{f*1.5f,f,f},light(V{2.9,1.58,.69}),16);
       for(int k=0;k<7;k++){
          float a=fmodf(filmTime*2.04f+.618f*k+i*.117f,1.f);
          V d=V{-.041f-k*.046f,sinf(k*4.f)*.16f,float(side)*(.098f+.063f*cosf(7*k))};
          float w=.011f*S(.95f,.24f,a)*S(0,.033f,f);
          if(w>.0006f)line(p+d*a,p+d*(a+.155f),w,light(V{3.12f,1.46f,.44f}));
       }
     }
     for(int j=0;j<8;j++){
        float r=fmodf(t*.971f+i*.454f+j*.125f,1.f);
        V point=p+V{.27f*r,sinf(i+32*j)*.17f*r,side*.13f*r};
        line(point,point-X*.044f,max(.00001f,f*.095f*(1-r)),light(amber*2.4f),4);
     }
   }
 }
}
void roots(int side,float t){
 float s=side;
 for(int i=0;i<7;i++){
   float run=S(22.7f+i*.154f,26.2f+i*.243f,t);if(run<.001f)continue;
   vector<V> p,wires[2];vector<float>w,thin;
   for(int j=0;j<=96;j++){
     float a=j/96.f,u=run*a,phi=u*20+i*1.7f;
     float v=.058f+.054f*i+.073f*sinf(phi)+.46f*powf(u,4.f);
     float f=S(.69f,1.f,a)*S(1,.67f,run);
     V q=keel(u,v,side,.077f)+V{.023f*sinf(a*34),.032f*cosf(u*29+i),s*.047f*cosf(u*30+i*3)};
     q+=f*V{0,.74f*sinf(i*1.5f+run*8),s*.92f};
     float r=(.066f+.017f*cosf(u*15+i))*S(1.03f,.81f,u)*S(1,.91f,a)+.005f;
     p.push_back(q);w.push_back(r);thin.push_back(.13f*r);
     for(int k=0;k<2;k++){
       float b=phi*1.56f+k*PI;
       wires[k].push_back(q+r*(Y*cosf(b)+Z*sinf(b)));
     }
   }
   {
     SurfaceScope tag(i==3?Surface::Gold:Surface::Bark);
     tube(p,w,i==3?brass:oak*(.59f+.086f*i),12,.084f);
     for(auto &points:wires)tube(points,thin,i==3?gold:bronze,5);
   }
   if(run<1.f)ball(p.back(),V{.053,.053,.053}*S(1,.92f,run),light(amber*3),10);
 }
 // Bent laminations rise from below, close on the gunwales and get
 // individually capped. They never extend through the open deck.
 for(int i=0;i<14;i++){
   float u=(i+.27f)/13.63f;
   float k=S(23.82f+i*.146f,27.3f+i*.13f,t);
   if(k<.02f)continue;
   vector<V> p;vector<float> r;
   for(int j=0;j<=24;j++){
      float v=j/24.f*k;
      V a=keel(u-.029f*sinf(v*PI),v,side,.115f+.083f*sinf(PI*v));
      float curve=(1-k)*v*v;
      a+=V{-.44f*curve,-.63f*curve,s*2.03f*curve};
      p.push_back(a);r.push_back(.075f-.012f*cosf(v*6.28f));
   }
   tube(p,r,i%4==1?brass:rgb(0x492128),12);
   for(auto &a:p)a.z+=.077f*s;
   tube(p,{.016f},i%4==1?pale:gold,6);
   if(k>.04f){
      V cap=p.back();
      slab(cap,X*.092f,Y*(.146f*k),Z*.071f,min(.024f,.047f*k),brass);
      lozenge(cap+Z*.082f*s,X*.046f,Y*.084f,Z*.024f*s,gold,night);
   }
 }
}
void ballast(int side,float t){
 // Two staggered courses of the same cool-cut stone used on the keep.
 float s=side;
 for(int j=0;j<2;j++)for(int i=0;i<13;i++){
   float u=(i+.6f+.39f*j)/13.67f;
   float a=u-.034f,b=u+.034f,v=.56f+.172f*j;
   V l=keel(a,v,side,.106f),r=keel(b,v,side,.106f),p=keel(a,v+.164f,side,.106f),q=keel(b,v+.164f,side,.106f);
   float k=S(27.32f+i*.107f+j*.4f,29.65f+i*.119f+j*.46f,t);
   if(k<=.002f)continue;
   V lifted=V{.73f*sinf(i*1.7f)+1.06f,2.37f+.51f*cosf(i*6.7f),s*(1.73f+.47f*sinf(i))}*(1-k);
   V d=(p+q+l+r)*.25f+lifted;
   V axis=rot((r-l+q-p)*.244f,(1-k)*.54f*sinf(i));
   V up=rot((p+q-r-l)*.227f,(1-k)*.54f*sinf(i));
   float solid=S(0,.34f,k);V normal=unit(cross(axis,up))*s;
   V blockColor=mixv(night,sea,(.45f+.22f*cosf(i*2.85f+j)+.21f*j));
   {
    SurfaceScope layer(Surface::Stone);
    slab(d,axis*solid,up*solid,normal*.073f*solid,.021f*solid,blockColor*1.38f);
   }
   if(solid>.41f){
     V face=d+normal*(.074f*solid);
     V stem=up*.73f*solid,wing=unit(axis)*.089f*solid;
     lozenge(face,wing,stem,normal*.018f*solid,brass,mixv(silver*.81f,sea,S(.84f,1.f,k)));
     for(float sign:{-1.f,1.f}){
        V button=face+axis*sign*.72f*solid;
        ball(button,V{.022,.026,.026}*solid,gold,8);
        line(face+wing*sign,button,.007f,brass);
     }
   }
   if(k<1.f){
     V target=(l+r+p+q)*.25f;
     float fade=S(0,.5,k)*S(1,.84,k);
     for(int m=0;m<4;m++){
       V off=(m%2?axis:-axis)+(m<2?up:-up);
       V end=d+off*solid;
       V start=target+off;
       if(fade>.002f)tube({start,mixv(start,end,.6f)+lifted*.04f,end},{.001f,.005f*fade,.009f*fade},light(amber*1.68f),5);
     }
   }
 }
}
void backbone(int side,float t){
 for(int i=0;i<6;i++){
   float k=S(27.18f+i*.51f,31.1f+i*.45f,t);if(k<.01f)continue;
   vector<V> p;
   for(int j=0;j<=80;j++){
     float u=j/80.f*k;
     V a=keel(u,i==0?.52f:i==1?.934f:i==5?.466f:1.f,side,i<2||i==5?.212f:.044f);
     if(i==2||i==3)a.y+=(i==2?.35f:.17f)+.11f*cosf(u*4*PI);
     p.push_back(a);
   }
   float rad[]={.047f,.073f,.034f,.013f,.077f,.023f};
   tube(p,{rad[i]},i==3?bronze:i==4?oak:i==1?brass:gold,10);
   if(i==2){
     for(int j=0;j<=80;j+=4){
      V a=keel(j/80.f*k,1,side);
      line(a,p[j],.027f,brass,9);
      ball(p[j],V{.047,.047,.047},gold,10);
     }
   }
 }
}
}

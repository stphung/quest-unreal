// Haven folds down into the aft gallery. Built earthbound first, the
// same three amber lozenges are visible at the far end of the launch.
namespace shipyard {
using namespace craft;
V opal=rgb(0x66eeed);
void window(V p,V normal,float t,int number){
 V x=X*.49f,y=Y*.529f,trim=normal*.043f;
 float f=.65f+.105f*cosf(t*3.f+number*2.44f)+.75f*S(31.96f+number*.24f,32.65f+number*.24f,t);
 V color=light(V{1.78f,.744f,.136f}*f);
 slab(p,(x+y)*.57f,(x-y)*.57f,trim,.017f,brass);
 p+=normal*.043f;
 slab(p,(x+y)*.50f,(x-y)*.50f,trim*.69f,.016f,night);
 p+=normal*.032f;
 // Coloured leaded glass shares one outline with the Loom.
 for(int j=0;j<4;j++){
   auto spoke=[&](int k){return (k%2?y:x)*(k%4<2?.89f:-.89f);};
   V a=spoke(j),b=spoke(j+1);
   tri(p,p+a,p+b,color*(j==1||j==3?.83f:1.16f));
   line(p+a,p+b,.024f,gold,8);line(p,p+a,.015f,bronze,6);
   line(p+a*.62f,p+b*.62f,.009f,oak,6);
   ball(p+a+trim*.47f,V{.035,.035,.035},pale,10);
 }
 lozenge(p+trim,x*.278f,y*.313f,trim*.51f,gold,light(V{2.7f,1.76f,.66f}*f));
}
void banner(V top,float t,float reach){
 if(reach<.002f)return;
 float breeze=filmTime;
 auto point=[&](float u,float v){
    float a=u*(1.f-.28f*(1.f-abs(2*v-1)));
    float pitch=S(77,82,breeze);
    return top+V{-a*2.07f*reach,u*.12f*sinf(7.f*u-breeze*4.71f+v*1.31f)+pitch*.15f*u-.48f*v,
                     u*(.17f*sinf(u*8.2f-breeze*5.8f)+.08f*sinf(u*23-breeze*5.1f+v))};
 };
 SurfaceScope silk(Surface::Cloth);
 for(int i=0;i<64;i++)for(int j=0;j<14;j++){
    auto pos=[&](int k,int l){return point(k/64.f,l/14.f);};
    bool slash=(i-4>=0 && (abs(j-7)+i-4)%13==0 && i<22);
    bool hem=j==0||j==13||i==63;
    V col=hem||slash?gold:rgb(0xcc1c33);
    quad(pos(i,j),pos(i+1,j),pos(i+1,j+1),pos(i,j+1),col);
 }
}
void lantern(V p,float size,float strength){
 auto save=tr;
 tr={save.at(p),save.x*size,save.y*size,save.z*size};
 ball(O,V{.6,.81,.60},light(amber*strength),16);
 for(int k=0;k<6;k++){
  V a=yaw(X,k*tau/6);
  line(.6f*a-Y*.5f,.6f*a+.47f*Y,.051f,brass);
  line(.6f*a+.47f*Y,.88f*Y,.06f,brass);
 }
 ring(-Y*.54f,X,Z,.59f,.086f,gold,20);
 ring(Y*.53f,X,Z,.58f,.085f,gold,20);
 tube({Y*.39f,Y*.64f,Y*.98f},{.79,.58,.083},night,12);
 tr=save;
}
float arcHeight(float u,float v){
 return 1.823f+1.012f*v*v+.175f*v+.212f*powf(abs(u),3.f)+.28f*powf(v,3.f)*expf(-u*u*18.f);
}
void hall(float t){
 float foot=S(29.45f,30.62f,t);
 if(foot<.005f)return;
 V o={-2.26f,0,0};
 V frame=rgb(0x301d2d);
 float walls=S(29.96f,31.884f,t),roof=S(31.3f,33.56f,t);
 float height=1.32f*walls;
 slab(o+Y*(.297f+.21f*foot),X*2.08f*foot,Y*.21f*foot,Z*1.077f*foot,.034f*foot,frame);
 slab(o+Y*(.289f+.415f*foot),X*2.17f*foot,Y*.076f*foot,Z*1.122f*foot,.033f*foot,brass);
 if(walls<.009f)return;
 // Close the hall bay by bay. Uprights can be seen rising before the eaves.
 for(int k=-3;k<=3;k++){
   float w=S(29.88f+abs(k)*.21f,31.14f+abs(k)*.22f,t);
   if(w<.01f)continue;
   V p=o+X*.558f*k+Y*(.68f+w*.62f);
   slab(p,X*.279f,Y*.621f*w,Z*1.01f,min(.014f,w*.14f),k%2?oak:frame);
 }
 for(float side:{-1.f,1.f}){
   V normal=Z*side;
   for(int i=-3;i<=3;i++){
     V p=o+X*.604f*i+normal*1.027f+Y*.648f;
     float w=S(29.6f+abs(i)*.14f,31.41f+abs(i)*.11f,t);
     if(w>.01f){
        slab(p+Y*.61f*w,X*.09f,Y*.617f*w,Z*.097f,.024f*w,night);
        for(float y:{0.f,.14f,.87f,1.12f})slab(p+Y*(y*w),X*.116f,Y*.043f*w,Z*.109f,.012f*w,gold);
     }
   }
   for(int k=-1;k<=1;k++){
     float enter=S(30.84f+.18f*(k+1),31.73f+.18f*(k+1),t);
     if(enter<.01f)continue;
     Transform save=tr;
     V pivot=o+X*(k*1.193f)+Y*1.283f+normal*1.086f;
     tr={save.at(pivot+normal*(1-enter)*.578f),save.x*enter,save.y*enter,save.z*enter};
     window(O,normal,t,k+1);tr=save;
   }
   if(roof<.004f)continue;
   // Sweep reveals overlapping rows of blue shingles and bright hip tiles.
   auto pos=[&](float u,float f){
     return o+V{u*(2.27f-.18f*f),arcHeight(u,f),side*(1.334f*(1-f)-.013f)};
   };
   for(int j=0;j<8;j++){
     float show=S(j/11.f,j/11.f+.349f,roof);
     if(show<.001f)continue;
     float lower=j/8.f,upper=(j+show)/8.f;
     for(int i=-12;i<12;i++){
       float a=(i+.012f)/12.f,b=(i+.998f)/12.f;
       V col=mixv(night,sea,.45f+.155f*sinf(i*6.98f+j*23.f)+j*.04f);
       V p=pos(a,lower)+Y*.019f,q=pos(b,lower)+Y*.019f,r=pos(b,upper),s=pos(a,upper);
       quad(p,q,r,s,col*1.07f);
       quad(p,q,q-Y*.04f,p-Y*.04f,col*.62f);
       if(i%6==0)line(p+Y*.022f,s+Y*.03f,.031f,brass,8);
     }
     float trim=lower;
     vector<V> rim;
     for(int i=0;i<=48;i++)rim.push_back(pos((i-24)/24.f,trim)+Y*.026f);
     tube(rim,{j==0?.065f:j==1?.023f:.012f},j<2?gold:night,8);
   }
   for(float edge:{-1.f,1.f}){
      vector<V> bow;
      for(int i=0;i<=26;i++){
       float f=i/26.f*roof;
       V p=pos(edge,f);
       V foot=o+X*edge*1.94f+Y*1.739f;
       if(i)tri(foot,bow.back(),p,frame);
       bow.push_back(p);
      }
      tube(bow,{.068f},gold,12);
      V p=pos(edge,0);
      if(roof>.80f){
        V start=o+X*edge*1.93f+Y*1.739f;
        V end=o+X*edge*2.09f+Y*(arcHeight(edge,1)-.056f);
        V tip=mixv(start,end,S(.8f,1,roof));
        tube({start,tip},{.071f,.055f},brass,9);
        V prop=o+X*edge*1.984f;
        for(int l=0;l<4;l++){
           float off=l*.213f,level=1.689f+.05f*l;
           line(prop+Z*side*off+Y*.632f,prop+Z*side*off+Y*level,l?.022f:.056f,brass,8);
        }
      }
      if(roof>.71f)lantern(p-Y*.256f,.13f*S(.71f,1,roof),2.21f);
   }
   // Paired side finials, like the wings of Rowan's sallet.
   if(roof>.32f){
     float k=S(.32,1,roof);
     V e=pos(-1,0),tip=e+V{-.49f,.39f,side*.086f}*k;
     thorn(e,e+X*(-.41f*k),tip,normal,.108f*k,gold,pale);
   }
 }
 if(roof>.889f){
   vector<V> p;
   for(int j=0;j<=56;j++){
     float u=(j/28.f-1)*max(.004f,S(.889f,1.f,roof));
     p.push_back(o+X*2.124f*u+Y*(arcHeight(u,1)+.029f));
   }
   tube(p,{.089f},brass,12);
   for(auto &v:p)v.y+=.064f;
   tube(p,{.033f},pale,8);
 }
 // Ridge lantern with a peaked metal cap. The foredeck remains open.
 float fin=S(32.18f,34.54f,t);
 if(fin<=.001f)return;
 V mast=o+V{0,2.88f,0},c=mast+Y*fin*.52f;
 line(mast-.4f*Y,c+Y*.47f*fin,.059f,brass,10);
 lantern(c,.247f*fin,2.81f);
 ball(c+Y*.435f*fin,V{.049,.077,.049}*fin,gold,10);
 V staff=o+V{-2.f,2.92f,0};
 V end=staff+V{-.57f,.812f,0}*fin;
 tube({staff-Y*.35f,staff,staff-X*.526f*fin+Y*.149f*fin,end},
      {.085f,.117f,.081f,.044f},brass,16);
 ball(end,V{.077,.121,.077}*fin,gold,16);
 banner(end-Y*.052f,t,fin);
}
}

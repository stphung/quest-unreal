// The Deep, Haven, the Forge
V keel(float u,float v,int side,float extra=0){
 float x=u*12-5.6;
 float beam=powf(max(0.f,sinf(u*PI)),.68f);
 float bottom=-1.73+1.5*powf(1-u,3.f)+3.73*powf(u,5.f);
 float waist=.26+.87*powf(1-u,3.f)+2.07*powf(u,5.f);
 return {x,mixv(bottom,waist,v),float(side)*(1.65f*beam*powf(max(.0f,v),.54f)+extra)};
}
// Actual centre and opposed filaments are sampled by the flight test.
V jetCentre,jetPair[2];
void vessel(){
 float t=T, formed=S(22.8,29,t),stones=S(27,32.3,t),roof=S(30,34,t),fire=S(30.85,33.12,t),burn=S(47.98,48.52,t);
 const float windup=S(43.15f,44.46f,t)*S(48.7f,47.98f,t);
 const float charge=windup*(.15f+.84f*S(46.3f,47.92f,t));
 for(int side:{-1,1}){
 float s=side;
 for(int j=0;j<9;j++){
 float v=j/9.f;
 int n=56;
 float fil=S(21.82+j*.158,24.18+j*.21,t);
 for(int k=0;k<n;k++){
 float a=k/float(n),b=min(fil,(k+1)/float(n));if(a>=b)break;
 float lift=0;
 V off=Y*lift;
 V p=keel(a,v,side,0)+off,q=keel(b,v,side,0)+off,r=keel(b,v+.113,side,0)+off,l=keel(a,v+.113,side,0)+off;
 quad(p,q,r,l,oak*(.72f+.19f*sinf(12.3f*j)+v*.47f));
 if(j==8)quad(l,r,r*V{1,1,0},l*V{1,1,0},rgb(0x5d3731));
 }
 }
 // Interwoven root bundles.
 for(int i=0;i<10;i++){
 vector<V> p;vector<float>w;
 float end=S(22.35+i*.19,26.7+i*.3,t);if(end<.008)continue;
 for(int j=0;j<=61;j++){
 float u=end*j/61.f;
 float v=.08+.045*i+.061*sinf(19*u+i*1.7)+.46*powf(u,4.f);
 float f=S(end-.16,end,u)*(1-S(.8,1,end));
 V a=keel(u,v,side,.07)+V{.03f*sinf(j*.8f),.042f*cosf(u*29+i),s*.06f*cosf(u*30+i*3)};
 p.push_back(a+f*V{0,.73f*sinf(i*1.5f+end*8),s*1.08f});
 w.push_back((.085+.047*cosf(u*15+i))*S(1.03,.78,u)*S(1,.9,j/61.f)+.008);}
 tube(p,w,i%4==0?brass:oak*(.65f+.08f*i),9,.09);
 if(t<28.7)ball(p.back(),V{.064,.064,.064}*S(28.7,27,t),light(amber*3),8);
 }
 // Flights of stone with bevelled trim.
 for(int j=0;j<2;j++)for(int i=0;i<13;i++){
 float u=(i+.5f+.46f*j)/13.7f;
 float a=u-.035,b=u+.035,v=.575+.168*j;
 V l=keel(a,v,side,.092),r=keel(b,v,side,.092),p=keel(a,v+.168,side,.092),q=keel(b,v+.168,side,.092);
 float k=S(27.05+i*.175+j*.49,28.84+i*.175+j*.49,t);if(!k)continue;
 V d=(p+q+l+r)*.25f+V{.73f*sinf(i*1.7f),4.f+.77f*cosf(i*6.7f),s*(2.1f+.5f*sinf(i))}*(1-k);
 V axis=rot((r-l+q-p)*.25f,(1-k)*.42*sinf(i)),up=rot((p+q-r-l)*.235f,(1-k)*.42*sinf(i));
 box(d,axis*k,up*k,Z*.085f*k,rgb(0x717182)*(.83f+.2f*sinf(i*2.85+j)));
 if(k<1){line(d,d+Y*4, .008,light(amber*1.7));beam(d+up,d-up,.014,.11,brass);}
 }
 for(int i=0;i<14;i++){
 float u=(i+.1f)/13.3f;
 float k=S(23.9+i*.18,27.7+i*.23,t);
 if(k<.02)continue;
 vector<V> p;
 float a=(1-S(26+i*.2,30.4+i*.19,t))*3.7;
 for(int j=0;j<=18;j++){
 float v=j/18.f*k;
 V q=keel(u-.031*sinf(v*PI),v,side,.18f*sinf(PI*.68f*v));
 q.y+=a*powf(v,2.f);q.z+=s*a*.16f*sinf(v*PI);
 p.push_back(q);}
 tube(p,{.092f},i%3==0?brass:oak*1.7f,9);
 if(k>.14)ball(p.back(),V{.075,.126,.091},gold,8);
 if(stones==1)ball(p[14],V{.05,.048,.077},gold,8);
 }
 for(int i=0;i<5;i++){
 vector<V> p;float k=S(27+i*.6,31.4+i*.55,t);if(k<.01)continue;
 for(int j=0;j<=64;j++){
 float u=j/64.f*k;
 V a=keel(u,i==0?.555f:i==1?.94f:1.f,side,i<=1?.184f:.02f);
 if(i==2||i==3)a.y+=(i==2?.35:.17)+.11*cosf(u*4*PI);
 p.push_back(a);}
 tube(p,{i==2?.033f:i==3?.017f:.063f},i==4?oak*1.3f:gold,7);
 if(i==2)for(int j=0;j<=64;j+=4)line(keel(j/64.f*k,1,side),p[j],.031,brass);
 }
 // Upturned gold beak and carved fan.
 for(int i=0;i<5;i++){
 float f=S(29.6+i*.31,32.2+i*.35,t);if(f<=0)continue;
 vector<V> p; vector<float>w;
 for(int j=0;j<=24;j++){
 float v=j/24.f*f;
 V b=keel(.69f+v*.31f,.34f+.07f*i+.38f*v,side,.1f);
 b+=V{v*v*(.69f-.23f*i),(.4f+.05f*i)*v*v,s*.012f*v};
 p.push_back(b);w.push_back(.118f*(1-v)+.012f);}
 tube(p,w,i%2?brass:gold,8);}
 // Flying buttresses, decorative diamonds and wingtips.
 for(int i=0;i<6;i++){
 float f=S(30.1+i*.29,32.4+i*.3,t);if(!f)continue;
 V a=keel(.21f+.061f*i,.48f,side,.21f);
 V b=a+V{-1.37f,.23f,.18f*s}*f,c=a+V{-2.63f,.71f,.36f*s}*f,d=a+V{-3.7f,1.32f+.08f*i,.61f*s}*f;
 tube({a,b,c,d},{.12,.19,.117,.008},i%2?rgb(0x8b3f26):brass,10);tube({a,b+Y*.17f,c+Y*.112f,d},{.022},gold,6);
 }
 }
 if(roof>0){
 float dh=1.95*(1-roof);Transform prev=tr;tr.o+=tr.vec(Y*9*(1-roof)*(1-roof));
 // Main hall and dormer over the stern
 V o={-2.26f,1.115f+dh,0};block(o,V{1.88f*roof,.61f*roof,1.04f*roof},rgb(0x412330));
 for(int s:{1,-1}){
 V a=o+V{0,.61f,s*1.06f},b=o+V{0,1.52f,0};
 box((a+b)*.5,X*2.12f*roof,(b-a)*.52f*roof,Y*.061f,slate);
 for(int j=0;j<=6;j++){V e=mixv(a,b,j/6.f);beam(e-X*2.14f*roof,e+X*2.14f*roof,j%6?.022f:.062f,.04,j%6?rgb(0x635166):gold);}
 for(int i=-1;i<=1;i++){
 V d=o+V{i*.97f,.026f,s*1.055f};
 box(d,V{.285,.325,0}*roof,V{-.285,.325,0}*roof,Z*.053f,gold);
 box(d,V{.237,.27,0}*roof,V{-.237,.27,0}*roof,Z*.064f,iron);
 box(d,V{.185,.206,0}*roof,V{-.185,.206,0}*roof,Z*.082f,light(amber*(.51f+fire*1.29f)));
 line(d+Z*.087f*s-Y*.37f,d+Z*.087f*s+Y*.37f,.019,brass);
 }
 V edge=o+X*1.88f*s;tri(edge+Y*.55f+Z,edge+Y*.55f-Z,edge+Y*1.53f,oak);
 for(int j:{1,-1}){beam(edge+Y*.5f+Z*j*1.2f,edge+Y*1.63f,.057,.058,brass);line(edge+Z*j-Y*.67f,edge+Z*j+Y*.67f,.109,brass);}
 }
 for(int s:{1,-1}){
 V a=o+V{-1.99f,1.43f,0},b=o+V{-2.55f,2.16f,0},c=o+V{-2.49f,2.9f,0};
 tube({a,b,c},{.115,.123,.005},gold);
 for(int i=0;i<3;i++){
 if(i>0||s==1)continue;
 vector<V> p;for(int j=0;j<=24;j++){
 float v=j/24.f;
 p.push_back(mixv(b,keel(.9f-.11f*i,1,s,.08)+Y*.4f,v)-Y*sinf(v*PI)*(1.68+.22*i));}
 tube(p,{.012f},brass,5);}
 // swallowtail
 auto flag=[&](float u,float v){return b+Y*.36f+V{-2.26f*u*(1-.21f*sinf(v*PI)),.17f*sinf(u*6-T*4)*u-.48f*v,.16f*sinf(u*8-T*6.f)*u};};
 for(int i=0;i<26;i++)for(int j=0;j<5;j++){float u=i/26.f,v=j/5.f;
 quad(flag(u,v),flag(u+.039,v),flag(u+.039,v+.2),flag(u,v+.2),j==0?gold:rgb(0xab2239));}
 }
 tr=prev;}
 // Deck joinery
 if(t>=33.3){
 auto at=[](float u,float z){V p=keel(u,1,1);p.z*=z;return p+Y*.007f;};
 for(int j=-7;j<=7;j++){
 vector<V> path;for(int i=0;i<=56;i++)path.push_back(at(i/56.f,j/8.f));
 tube(path,{.008},iron,4);}
 for(int i=0;i<56;i+=3)for(int j=-4;j<4;j++){
 float u=(i+(j+4)%3)/56.f;
 if(u<.34||u>.99)continue;
 V a=at(u,j/4.f),b=at(u,(j+1)/4.f);
 line(a,b,.0055,iron,4); ball(mixv(a,b,.32f)+X*.039f,V{.012,.012,.012},brass,6);}
 }
 float crest=S(30.6,33,T);
 if(crest>0){
 V p=V{6.36f,2.38f,0};
 tube({p-Y*.52f,p,p+Y*.35f+X*.077f,p+Y*.57f+X*.23f,p+Y*.57f+X*.69f},{.057f*crest,.125f*crest,.169f*crest,.09f*crest,.013f*crest},brass,12);
 ball(p+Y*.48f+X*.18f,V{.21,.119,.125}*crest,gold,16);
 for(int s:{-1,1}){V e=p+Y*.49f+X*.16f+Z*.119f*s; ball(e,V{.033,.039,.022}*crest,light(amber*2.7),10);}
 }
 float wheel=S(29.6,32.1,t);
 if(wheel>0){
 V e={-5.22f,.35f+2.8f*(1-wheel),0};
 for(int j=0;j<5;j++){ring(e-X*j*.107f,Y,Z,(.9-j*.11)*wheel,.095,j%2?iron:brass,48);}
 ball(e-X*.32f,V{.31,.55,.55}*wheel,light(amber*(.08f+fire*2.5f+4*burn)),24);
 for(int j=0;j<12;j++){float a=j*PI/6+T*.55+1.25f*double(S(43.2,44.56,t))+2.5f*double(S(46.2,48.42,t));V ax=Y*cosf(a)+Z*sinf(a);beam(e-X*.39f+ax*.62f*wheel,e-X*.54f+ax*1.12f*wheel,.064,.078,gold);}
 const V mouth=e-X*.61f;
 h.engine=screen(tr.at(mouth),fire*(.32f+.72f*charge+burn*(1.72f-.96f*S(57,62,t)))*S(64,63.5,t));
 if(windup>0){
  ring(mouth+X*.025f,Y,Z,.53f,.043f*windup,light(amber*(1.f+3.f*charge)));
  ring(mouth+X*.04f,Y,Z,.75f,.025f*windup,light(amber*(1.f+2.f*charge)));
 }
 if(burn>.01){
  // Straight core. Wrap it with mirrored pairs of threads so even
  // the illuminated wake points back down the line of travel.
  // Keep the side-on burn at full length until the cut to the rear camera.
  float span=(4+27*burn)*burn;
  if(t>=64.f)span*=1-.69f+.18f*S(64,66,t);
  float strength=burn*(1-.37f*S(55,62,t))*(1+.64f*S(64,66,t));
  const float clear=t<64.f ? S(54.70f,56.95f,t) : 0;
  V mid=mouth-X*span*.25f;
  jetCentre=tr.at(mid);
  tube({mouth, mouth-X*span*.049f,mid,mouth-X*span*.52f,mouth-X*span},
       {.21f*strength,.135f*strength,.068f*strength*(1-.27f*clear),.031f*strength*(1-.82f*clear),.001f},
       light(V{4.5f,2.88f,.93f}),10);
  for(int j=0;j<14;j++)for(int side:{1,-1}){
   vector<V> path;vector<float> w;
   for(int i=0;i<=96;i++){
    float v=i/96.f,dist=v*span*(.88f+.115f*cosf(j*2.3f));
    float a=j*2.4f+dist*.34f-(T-48)*1.28f;
    float r=.12f+.34f*powf(sinf(14*j),2)+dist*(.009f+.012f*cosf(j*1.6f));
    r*=.92f+.088f*sinf(.74*dist-(T-48)*6+j);
    path.push_back(mouth-X*dist+side*r*(cosf(a)*Y+sinf(a)*Z));
    w.push_back((.011f+.025f*fabsf(sinf(j*2)))*strength*(1-v)*(1-.91f*clear*S(2.8f,15.f,dist))*(.85f+.15f*cosf(dist*1.3f-6*t+j)));
   }
   if(j==0)jetPair[side>0]=tr.at(path[24]);
   tube(path,w,light(amber*(2.28f+1.28f*sinf(T*3+j))),6);
  }
  // A few sparks skim past the keel. Let the parallax outlast the
  // horizon so that the cloud break never removes all motion cues.
  if(t<57.f){
   seed=34913;
   float glow=S(48.15f,49.55f,t)*S(57.f,54.9f,t);
   for(int i=0;i<68;i++){
    float u=fmodf(rnd(0,1)+(t-48)*rnd(.75f,1.2f),1);
    V a=V{2.4f-20*u,rnd(-2.94,-1.49),rnd(.43,2.86)};
    float r=rnd(.006f,.024f)*glow*S(0,.24,u)*S(.99,.62,u);
    float trail=rnd(.12,.58);
    if(r>.001f)tube({a,a-X*trail*.74f,a-X*trail},{.001f,r,.002f},light(amber*rnd(1.5,4)),5);
    else rnd();
   }
  }
 }
 }
}

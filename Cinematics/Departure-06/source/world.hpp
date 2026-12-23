void pine(V p,float s){
 for(int j=0;j<6;j++){
 V o=p+Y*(s*.136f*j);
 V top=o+Y*(s*(.44f-.016f*j));
 V col=rgb(0x162437)*(.68f+.11f*j);
 for(int k=0;k<7;k++){
 float a=tau*k/7,b=a+tau/7;
 float w=s*(.177-.022*j);
 tri(o+V{cosf(a)*w,rnd(-.093,.088)*s,sinf(a)*w},o+V{cosf(b)*w,rnd(-.093,.088)*s,sinf(b)*w},top,col);
 }}
}
void limb(V o,V dir,float len,float w,int lvl){
 vector<V> p{o};vector<float> widths{w};
 for(int i=0;i<8;i++){
 dir=unit(dir+jitter()*.25f+Y*.026f);o+=dir*(len/8);
 p.push_back(o);widths.push_back(w*(1-.74*i/7));}
 tube(p,widths,rgb(0x3b2530)*rnd(.66,1.26),lvl>2?13:5,.104);
 if(lvl>2)for(int j=0;j<5;j++){
 float a=tau*j/5;vector<V> ps;
 for(int i=0;i<=8;i++)ps.push_back(p[i]+widths[i]*(Z*cosf(a+i*.35f)+Y*sinf(a+i*.35f))*.96f);
 tube(ps,{w*.091f},rgb(0x513443),6);}
 if(lvl>0){
 for(int j=0;j<3;j++){
 int idx=4+2*j;V d=unit(p[idx]-p[idx-1]+V{rnd(-.36,.36),rnd(.39,1.15)*(j==1?-1.f:1.f),rnd(-.58,.58)});
 limb(p[idx],d,len*rnd(.38,.72),widths[idx]*.8f,lvl-1);}}
}
void tower(V o,float w,float s){
 V stone=rgb(0x544352);
 block(o+Y*(s*.36f),V{w,s*.64f,w},stone);
 for(int k=0;k<3;k++)block(o+Y*(s-(.17f*k)*s),V{w*1.13f,.11f,w*1.13f},brass);
 for(int side:{-1,1}){
 V d=o+Y*s;
 tri(d+Z*w*side*1.4+X*w*1.4,d+Z*w*side*1.4-X*w*1.4,d+Y*3*w,slate);
 tri(d+X*w*side*1.4+Z*w*1.4,d+X*w*side*1.4-Z*w*1.4,d+Y*3*w,slate);
 for(int j=0;j<2;j++)for(int k=0;k<4;k++){
 V a=o+Y*((.19f*j+.62f)*s)+Z*side*w+X*w*(k*.44f-.67f);
 block(a,V{.066f*w,.12f*w,.088f},light(amber*(.24f+1.9f*S(11,5,T+rnd(-1,6)))));}
 }
}
void world(){
 seed=338;
 // tree line and sky castle
 for(int j=0;j<4;j++){
 V prev=O;
 for(int i=0;i<=128;i++){
 float x=i*2.25f-146;
 float y=-12-3*j+3*sinf(x*.15f+j*2.7f)+(.5f+.5f*cosf(x*.091f+j*1.55f))*4+rnd(-.5,.61);
 y+=j*5+abs(x)*.086f;
 V p={x,y,-26.f-j*23.f+rnd(-1,1)};
 if(i)quad(prev,p,p-Y*56,prev-Y*56,rgb(0x3b3851));
 prev=p;for(int k=0;k<3;k++){V a=p+X*rnd(-1.5,1.5)-Y*rnd(.1,2.3);
 pine(a,rnd(1.72,5.45));}
 }}
 // Haven at the foot of the bough
 for(int i=0;i<14;i++){
 V o={rnd(-21,30),rnd(-10,-6),rnd(-42,-26)};
 tower(o,rnd(.59,1.2),rnd(1.7,5.9));}
 // Clear the flight path in the side view.
 bool launchView=T>=44.46f;
 V keep=launchView?V{29,-9,-52}:V{12,-7,-52};
 for(int i=0;i<11;i++){float a=tau*i/11;
 tower(keep+V{cosf(a)*5.71f,0,sinf(a)*4.9f},rnd(.82,1.59),rnd(6.05,10.41));}
 tower(keep,2.05,14);
 for(int j=0;j<43;j++){
 V a={j*4.f-86,-11.85,-24};
 block(a-Y*5,V{.54,11.4,.52},slate);block(a+Y*6,V{2,.43,.61},iron);
 vector<V> p;
 for(int i=0;i<=18;i++){float u=PI*i/18;p.push_back(a+V{2-2*cosf(u),3.6f+2.04f*sinf(u),0});}
 tube(p,{.46},slate,8);}
 seed=1234;
 limb(V{-27,-16,-38},unit(V{.11,1,.1}),26,5.95,3);
 limb(launchView?V{-32,11,-37}:V{-25,5,-37},unit(V{1,.35,0}),34,3.36,4);
 limb(V{-22,-4,-37},unit(V{-.32,1,0}),34,3.65,4);
 if(T>=21.75 && !(launchTime>=66.66f&&launchTime<74.46f)){
 seed=35;
 for(int s:{-1,1}){
 limb(V{(launchView?23.f:19.f)*s,-18,-12},V{-.4f*s,.76f,0},20,2.4,3);
 limb(V{(launchView?(s>0?29.f:24.f):20.f)*s,-17,-8},V{-.78f*s,.55f,0},18,1.42,2);}
 for(int j=0;j<12;j++){
 float a=tau*j/12;
 V o={cosf(a)*6,-14,sinf(a)*2-2};
 vector<V> p;vector<float> w;
 for(int k=0;k<=14;k++){
 float u=k/14.f;
 p.push_back(o+V{1.18f*sinf(8*u+a),u*11.f-5.f*S(36,50,T)*u*u*u,.68f*cosf(a+u*7)});
 w.push_back(1.16f*(1-u)+.03f);}
 tube(p,w,oak,9,.12);}
 }
}
// Traveler.cpp, Vane and Mantlet. Give both shoulders full reverse faces.
void vane(V root,V tip,V outward,float width,V metal,V edge){
 V run=tip-root,lift=unit(cross(run,outward))*width;
 V ridge=root+.43f*run+outward*width*.8f,bend=root+.69f*run;
 for(int j:{-1,1}){
 V a=root+.24f*run+lift*j,b=bend+lift*(.68f*j-.24f);
 V c=j>0?metal:metal*.62f;
 tri(root,ridge,a,c);tri(a,ridge,b,c);tri(b,ridge,tip,c*1.18f);
 quad(root,a,b,tip,metal*.47f);
 tube({root,a,b,tip},{.006f,.009f,.006f,.001f},edge,5);}
 tube({ridge,tip},{width*.16f,.001f},edge,6);
}
void knight(){
 // Backplate, layered harness, horned helm, sword and scarf.
 V mail=rgb(0x1b2947),cloth=rgb(0x9d1728),pale=rgb(0xd1e3ec),gilt=rgb(0xe2a046),storm=rgb(0x48deee);
 float breath=.021f*sinf(2.3f*T);
 const bool active=launchTime>=55;
 const float look=S(55.1f,56.37f,launchTime)*S(58.43f,57.21f,launchTime);
 const float lean=grasp()*(1.f-throwLever())+.36f*S(70.5f,71.12f,launchTime)*S(72.25f,71.28f,launchTime);
 V chest=Y*(1.48f+breath)+V{.036f*look,-.054f*lean,.04f*look-.108f*lean};
 const auto body=tr;
 float turn=active?-.50f*look+.092f*lean:0;
 auto swivel=[&](V pivot,float angle){
  tr={body.at(pivot-yaw(pivot,angle)),body.vec(yaw(X,angle)),body.y,body.vec(yaw(Z,angle))};
 };
 for(int s:{1,-1}){
 V hip={s*.185f,.91,0},foot={s*.29f,.19,s*.14f};
 tube({hip+Y*.18f,hip,(foot+hip)*.5f,foot,foot-Y*.145f},{.21,.195,.14,.114,.137},mail,12);
 ball(foot-Y*.114f-Z*.08f,V{.157,.12,.255},iron);
 for(int j=0;j<5;j++)ball(hip+V{s*.05f,.28f-.09f*j,0},V{.21f+j*.008f,.17,.32},j==4?brass:mail);
 }
 if(active)swivel(chest,turn);
 ball(chest,V{.436,.488,.304},mail,24);
 for(int j=0;j<5;j++)ring(Y*(1.043f+.049f*j),X,Z*.77f,.386,.048f,j%4?oak:brass);
 V helm=chest+Y*.546f-Z*.048f;
 auto face=[&](){
  swivel(helm,-1.63f*look-.18f*lean+.24f*S(70.54,72.1,launchTime));
  V center=tr.at(helm);
  float tilt=-.128f*S(57.06,58,launchTime)+.262f*S(70.64,72.06,launchTime);
  V y=tr.y*cosf(tilt)+tr.z*sinf(tilt);
  tr.z=tr.z*cosf(tilt)-tr.y*sinf(tilt);tr.y=y;
  tr.o=center-tr.vec(helm);
 };
 if(active){
  helm-=Y*(.056f*lean+.037f*S(57.1f,57.9f,launchTime)*S(59.5f,58.5f,launchTime));
  face();
  visor(helm);
 }
 ball(helm,V{.247,.306,.256},mail,24);
 ring(helm-Y*.045,X,Z,.255,.031,brass);
 ring(helm-Y*.002,X,Z,.251,.011,gold);
 ring(helm,Y*1.19,Z,.259,.016,brass);
 for(int j=0;j<32;j++){
 V a=yaw(Z,j*PI/16);
 ball(helm+a*.284f-Y*.045f,V{.008,.009,.008},pale,8);}
 V clasp=helm+Z*.263f-Y*.027f;
 box(clasp,(X+Y)*.041f,(X-Y)*.041f,Z*.013f,gilt);
 box(clasp+Z*.017f,(X+Y)*.026f,(X-Y)*.026f,Z*.007f,light(storm));
 for(int s:{-1,1}){
 V v=X*s;
 if(active)face();
 tube({helm+v*.199f,helm+v*.292f+Y*.039,helm+v*.343f+Y*.12,helm+v*.332f+Y*.236,helm+v*.255f+Y*.427f-Z*.045f},{.089,.098,.081,.051,.003},gold,10);
 if(active)swivel(chest,turn);
 V shoulder=chest+v*.43f+Y*.144f;
 V elbow=shoulder+V{.082f*s,-.353f,.038f};
 V hand=elbow+V{.062f*s,-.29f,-.21f};
 if(active&&s==1){
  float hold=S(58.13f,58.88f,launchTime);
  V center=mixv(hand,leverTop(),grasp())+Y*.182f*sinf(PI*grasp())+Z*.082f*(1-grasp());
  center=chest+yaw(center-chest,-turn);
  hand=center+V{0,.036f,.124f};
  V axis=unit(hand-shoulder),out=V{.62f,-1,.33f};
  elbow=(hand+shoulder)*.5f+unit(out-axis*dot(axis,out))*sqrtf(max(.012f,.155f-dot(hand-shoulder,hand-shoulder)*.25f));
  grip(center,hand,hold);
 }else ball(hand,V{.128,.147,.124},brass);
 tube({shoulder,elbow,hand},{.175,.154,.099},oak,12);
 for(int j=0;j<4;j++){
 V cap=shoulder+v*j*.022f-Y*j*.077f;
 ball(cap,V{.248f-j*.009f,.193,.286},mail*(1.15f-.11f*j),16);
 ring(cap-Y*.038f,X,Z*1.17,.237f-j*.009f,.02,brass,24);
 line(mixv(elbow,hand,.24f*j),mixv(elbow,hand,.24f*j+.13f),.151-j*.012,j%3?mail:brass,12);}
 V outer=unit(v*.74f+Z*.68f),crest=shoulder+outer*.264f-Y*.057f;
 for(int i=0;i<3;i++){
 V root=crest+Y*(.04f+.03f*i);
 V tip=crest+Z*(.357f-.079f*i)+Y*(.214f+.113f*i)+v*(.156f-.009f*i);
 vane(root,tip,outer,.077f,i==1?pale:gilt,i==1?gilt:pale);}
 V side=cross(outer,Y);
 ball(crest,V{.117,.127,.117},mail,16);
 ring(crest+outer*.035f,side,Y,.114f,.014f,gilt,32);
 V mount=crest+outer*.122f;
 box(mount,side*.067f+Y*.088f,side*.067f-Y*.088f,outer*.012f,brass);
 for(int k=0;k<4;k++){
 V a=(k%2?Y*.078f:side*.058f)*(k>=2?-1:1);
 V b=(k%2?-side*.058f:Y*.078f)*(k>=2?-1:1);
 tri(mount+a+outer*.014f,mount+b+outer*.014f,mount+outer*.066f,light(storm*(.61f+.21f*k)));}
 if(active&&s>0){
 V dir=unit(hand-elbow),side=unit(cross(dir,Y)),upper=unit(cross(dir,side));
 for(int i=0;i<6;i++){
  V p=mixv(elbow,hand,.10f+i*.15f);
  ring(p,side,upper,.146f-.008f*i,.013f,i%2?brass:gold,16);
 }
 }
 if(!active&&s>0){
 V blade=unit(V{.42f,-.43f,-.75f}+Y*.31f*S(8,1,T));
 V g=unit(cross(blade,Z)),k=cross(g,blade);V p=hand+blade*.23f;
 line(hand-blade*.32f,p,.047,iron);
 ball(hand-blade*.32f,V{.082,.082,.082},gold);line(p-g*.27,p+g*.27,.043,brass);
 for(int i:{1,-1}){
 V r=g*.102f*i;
 quad(p+r,p+blade*1.15f+r*.7f,p+blade*1.15f+k*.035f,p+k*.041f,rgb(0xbfcddd));
 tri(p+blade*1.15f+r*.7f,p+blade*1.48f,p+blade*1.15f+k*.035f,gold);}
 }}
 if(active)tr=body;
 for(int j=0;j<4;j++)ring(chest+Y*(.286f+j*.038f),X,Z*.91f,.363f-j*.022f,.072,cloth*(1-.11f*j),32);
 const float wind=active?launchTime:T;
 auto cape=[&](float u,float v){
 float T=wind;
 float w=1+.4f*u;
 return chest+V{.342f*v*w-.72f*u*u+.09f*u*sinf(u*5+3*T),.344f-u*(1.4f-.132f*sin(6*v))-u*.104f*sinf(7*u-3*T+v),.35f+u*(.72f+.19f*sinf(6*u-3.37f*T+v))+.055f*cosf(11*v+u*4+T*2)};
 };
 for(int i=0;i<36;i++)for(int j=0;j<26;j++){float u=i/36.f,v=(j-13)/13.f;
 quad(cape(u,v),cape(u+1/36.f,v),cape(u+1/36.f,v+1/13.f),cape(u,v+1/13.f),i==33||j==1||j==24?brass:cloth*(.95f+.19f*sinf(v*11+u*4+T*2)));}
 // Adapt the double edge and woven runes of the Asprika mantle.
 auto stitch=[&](float a,float b,float c,float d,float radius,V col){
 vector<V> p;
 for(int j=0;j<=16;j++)p.push_back(cape(mixv(a,c,j/16.f),mixv(b,d,j/16.f))+Z*.009f);
 tube(p,{radius},col,5);};
 for(int j=0;j<24;j++){
 float v=(j-12)/13.f,next=(j-11)/13.f;
 stitch(.837f,v,.837f,next,.006f,pale);
 stitch(j%2?.837f:.92f,v,j%2?.92f:.837f,next,.0055f,gilt);}
 stitch(.14,0,.587,0,.012,gilt);
 for(int side:{1,-1}){
 for(int j=0;j<3;j++){
 float a=.277f+.092f*j;
 stitch(a,0,a-.066f,side*.322f,.008,gilt);
 stitch(a-.066f,side*.322f,a-.161f,side*.32f,.0075f,gilt);
 stitch(a-.066f,side*.322f,a-.081f,side*.55f,.0075f,gilt);}
 stitch(.54,0,.64,side*.42f,.008,gilt);
 stitch(.57,0,.7,side*.17f,.008,gilt);}
 tr=body;

}
void motes(float t,float speed,int count,V col,float size){
 seed=77;
 for(int i=0;i<count;i++){
 V d=h.eye+h.f*rnd(2.7,16);
 float phase=rnd(0,30)+t*speed;
 V p=d+h.r*(fmodf(phase,25)-12.5f)+h.u*(rnd(-6,6)+.46f*sinf(phase*1.52f));
 float r=rnd(.13,1)*size;V a=h.r*r,b=h.u*r;
 quad(p-a,p-b,p+a,p+b,light(col*rnd(.49,1.67)));
 }}
void prologue(){
 float u=T/12,q=S(0,12,T);
 camera(V{1.11f-1.33f*q,1.93f+1.21f*q,2.87f+4.32f*u},V{.89f+2.14f*u,1.74f+.78f*u,-.88f},1.41f-.19f*u);
 h.sun={.485f-.072f*q,.171f+.082f*q,.92f-.68f*q,0};
 world();seed=30;
 for(int j=0;j<50;j++){
 V p={rnd(-6,2),rnd(-1.5,-.78),rnd(-2,.7)};
 ball(p,V{rnd(.75,1.69),.77f,rnd(.7,1.43)},slate*rnd(.56,.97),8);}
 for(int i=0;i<650;i++){
 V o={rnd(-4,2),-.16f,rnd(-1.66,.74)};
 V tip=o+V{rnd(-.34,.11),rnd(.16,.48),rnd(-.1,.1)};
 tri(o-X*.033f,tip,o+X*.035f,i%4?rgb(0x755336):gold);}
 knight();motes(T,.44,302,amber*.84f,.009f);
 h.time.w*=S(12,11.46,T);
}

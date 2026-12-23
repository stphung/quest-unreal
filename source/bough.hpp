// World beyond the cloud line. Coordinates are local to the bare bough.
V twigColor=rgb(0x503041);
V frost=rgb(0xd1e3ec), dusk=rgb(0x342337), emberglow=V{1,.248f,.066f};
void fir(V o,float height,bool snow){
 // Adapted from Realm::Pine, QuestLandscape.cpp. The view is Y up.
 tube({o-Y*.065f*height,o+Y*(.89f*height)},{.037f*height,.012f*height},rgb(0x3e3844),4);
 for(int j=0;j<8;j++){
 float t=j/8.f;
 V b=o+Y*height*(.12f+t*.83f);
 for(int k=0;k<6;k++){
 float a=k*tau/6+j*2.19f;
 V d={cosf(a),0,sinf(a)},side=cross(Y,d);
 float w=height*(1-.66f*t)*rnd(.135,.29);
 V tip=b+(d-Y*.36f)*w,peak=b+Y*height*.20f;
 V leaf=mixv(rgb(0x152d3c),rgb(snow?0x52858a:0x42634e),.22f+t*.63f);
 tri(b+side*w*.81f,tip,peak,leaf);tri(tip,b-side*w*.73f,peak,leaf*.73f);
 if(snow)tri(tip+Y*w*.24f,peak+d*.008f*height,b+side*w*.65f+Y*w*.17f,rgb(0xa7c9d5)*(.74f+t*.41f));
 }}
}
// A branch grows in sweeps, its forks following the tangent of the parent.
void branch(V a,V dir,float len,float width,int depth,V wood,bool live=false){
 vector<V> p{a};vector<float> w{width};
 float swing=rnd(-.52,.52),b=rnd(-.13,.13);dir=unit(dir);
 for(int j=1;j<=11;j++){
 float u=j/11.f;
 dir=unit(rot(dir,.102f*swing+.129f*sinf(6*u+b*14))+jitter()*.079f);
 a+=dir*(len/11);p.push_back(a);w.push_back(width*(1-u*.95f)*rnd(.96f,1.08f));
 }
 tube(p,w,wood,depth>1?11:5,.12);
 if(depth>1){
 for(int i=0;i<5;i++){
 vector<V> g;vector<float> h;
 for(int j=0;j<=11;j++){
 float phase=i*1.23f+j*.21f;
 g.push_back(p[j]+(Z*cosf(phase)+unit(cross(Z,p[min(11,j+1)]-p[max(0,j-1)]))*sinf(phase))*w[j]*.94f);
 h.push_back(w[j]*.126f);}
 tube(g,h,i==1?wood*1.7f:wood*.81f,5);}
 }
 if(depth>0){
 for(int j=0;j<3;j++){
 int k=j*3+4;
 float sign=j%2?-1:1;
 V d=rot(unit(p[k]-p[k-1]),rnd(.43f,1.14f)*sign)+Z*rnd(-.3,.3);
 branch(p[k],d,len*rnd(.31f,.594f),w[k]*.71f,depth-1,wood*rnd(.91,1.12),live);
 }}
 if(live&&depth<=1){
 for(int i=0;i<21;i++){
 V stem=p[4+i%8];float r=len*rnd(.14,.31);
 V a=rot(Y,rnd(-1.43,1.43))*r,b=cross(a,Z)*.41f;
 V color=V{.28,.9,.63}*rnd(.51f,1.97f);
 tri(stem,stem+a+b,stem+a*2,light(color));tri(stem,stem+a-b,stem+a*2,light(color*.72f));}
 }}
float top(float x){return .018f*sinf(x*10)+.034f*x+.047f;}
float radius(float x){return .106f+.056f*S(.57,-.45,x)+.008f*cosf(x*17);}
V rootAt(float x,float a,float w=1.f){
 float r=radius(x)*(1-.89f*S(.27,.66,x));
 float f=1+.052f*sinf(19*a+x*9)+.046f*sinf(11*a-x*8);
 return V{x,top(x)-r-.032f+.244f*S(.46,.77,x),0}+V{0,r*sinf(a),r*1.17f*cosf(a)}*(f*w);}
float mountain(float x,float z){
 float y=.013f*sinf(32*x+14*z)+.02f*sinf(20*x-22*z);
 for(V p: {V{-.51,.206,-.04},V{-.326,.284,-.09},V{-.21,.173,-.082},V{.132,.158,-.092},V{.21,.233,-.075},V{.315,.121,-.089}}){
 float d=length((V{x,0,z}-p)*V{1,0,1.37});
 y+=max(0.f,p.y-1.38f*d)*(.79f+.12f*sinf(89*x+20*z)+.11f*cosf(91*z-24*x));}
 return top(x)+max(.0f,y)+.011f;
}
void crag(){
 // Twin interlocking mountain ridges and a boreal shelf.
 constexpr int nx=152,nz=32;V row[nz+1],next[nz+1];float scale=.01;
 for(int i=0;i<=nx;i++){
 float x0=-.72f+i*1.15f/nx;
 for(int j=0;j<=nz;j++){
 float x=x0+rnd(-.003,.003);
 float z=mixv(-.155f,.136f,j/float(nz))*(1-.55*S(.23,.46,x))+rnd(-.003,.003);
 float y=mountain(x,z)+rnd(-.003,.003)-.112f*(1-S(0,4,j)*S(nz,nz-4,j)*S(.43,.36,x));
 next[j]={x,y,z};
 if(i&&j){
 V a=row[j-1],b=row[j],c=next[j],d=next[j-1];
 for(int k:{0,1}){
 V first=k?c:a,second=k?d:b,third=k?a:c;
 V n=unit(cross(second-first,third-first));
 float alt=(first.y+second.y+third.y)/3-top(x);
 V stone=alt<.032?rgb(0x31554e):mixv(rgb(0x36324f),rgb(0x838ab3),rnd(.21,.68));
 if(alt>.099f+.041f*sinf(66*x)+.027f*abs(n.y)&&n.y>.16)stone=frost*rnd(.79,1.09);
 tri(first,second,third,stone);}
 }}
 memcpy(row,next,sizeof(row));}
 for(int j=0;j<460;j++){
 float x=rnd(-.67,.38),z=rnd(-.056,.078),y=mountain(x,z);
 if(y-top(x)>.096f||abs(x)<.078)continue;
 fir(V{x,y-.011f,z},rnd(.021,.058),y>.106);}
 // The lit keep in the valley and its long arched crossing.
 Transform save=tr;
 V center=V{.007f,top(0)+.012f,.032f};
 float scaleKeep=.007;
 tr={save.at(center),save.x*scaleKeep,save.y*scaleKeep,save.z*scaleKeep};
 for(int j=0;j<13;j++){
 float a=tau*j/13;
 tower(V{cosf(a)*5.71f,0,sinf(a)*4.9f},rnd(.82,1.59),rnd(6.05,10.41));}
 tower(O,2.05,14);
 tr=save;
 for(int i=-7;i<=7;i++){
 V o=V{i*.023f,.071f,.093f};
 block(o-Y*.018f,V{.0017,.023,.003},iron);
 block(o+Y*.005,V{.012,.002,.003},rgb(0xb8977e));
 vector<V> pts;for(int k=0;k<=8;k++){float a=k*PI/8;pts.push_back(o+V{.0115f*(1-cosf(a)),.011f*sinf(a)-.007f,0});}
 tube(pts,{.0014},slate,4);ball(o+Y*.009f,V{.001,.0014,.001},light(amber*3),6);
 }
 for(int i=0;i<106;i++){
 float x=rnd(-.46,.34),z=rnd(.03,.112);
 V o={x,mountain(x,z),z};
 if(o.y-top(x)<.049f)block(o,V{.0015,.001,.001},light(amber*rnd(.94,3.6)));}
}
void hangingWater(float x,float spread,float drop){
 float now=T-54;
 for(int i=0;i<38;i++){
 float dx=rnd(-spread,spread),len=drop*rnd(.84f,1.31f),f=rnd(0,1),k=rnd(.34,1.14);
 float width=rnd(.0007,.0028);
 V prev=O;
 for(int j=0;j<=22;j++){
 float u=j/22.f;
 V a={x+dx+.022f*u*u*sinf(u*8+now*1.71f+f)-.039f*u*u,top(x)+.015f-u*u*len,.058f+radius(x)*(.93f*(1-expf(-u*9.f)))+.045f*u+.01f*f};
 V d=X*(width*(1-u));
 if(j){
 float v=k*(.8+.17*sinf(28*u-now*6.5+f*6))*S(1,.47,u);
 quad(prev-d,prev+d,a+d,a-d,light(V{ .58,.81,1.13}*(.12f+v*.8f)));}
 prev=a;}
 }
}
void departingLimb(){
 seed=5481;
 // The branch has a living surface, a visible underside, and hanging roots.
 for(int i=0;i<44;i++){
 float a=i*tau/44.f;
 for(int j=0;j<122;j++){
 float x=-.91f+j*.0129f,b=x+.01292f;
 quad(rootAt(x,a),rootAt(x,a+.144f),rootAt(b,a+.144f),rootAt(b,a),twigColor*(.76f+.12f*sinf(i*17.f)));}}
 for(int i=0;i<24;i++){
 vector<V>p;vector<float>w;
 for(int j=0;j<=92;j++){
 float u=j/92.f,x=-.92f+1.59f*u;
 float a=i*tau/24.f+.37f*sinf(x*7+i)+x*.8f;
 p.push_back(rootAt(x,a,1.02));
 w.push_back((.013f+.007f*sinf(x*13+i))*(1-S(.3,.67,x))+.00017f);}
 tube(p,w,twigColor*(1.15f+.33f*cosf(i*3)),7,.14);}
 // Fracture seams follow the grain, bright at a break and charcoal at the edges.
 for(int i=0;i<27;i++){
 float x=rnd(-.77,.39),a=rnd(-1.29f,.39f);
 vector<V> p;vector<float>w;
 for(int j=0;j<=18;j++){
 float k=j/18.f;
 x+=rnd(.005,.016);a+=rnd(-.13,.13);
 p.push_back(rootAt(x,a,1.117f));
 w.push_back(.00032f+.0016f*sinf(PI*k));}
 tube(p,w,light(emberglow*rnd(1.42,3.25)),5);}
 // Trunk continues outside the frame on both sides of the vista.
 tube({V{-1.62f,-3.4f,-.53f},V{-1.34f,-1.93f,-.33f},V{-1.26f,-1.19f,-.18f},V{-.99f,-.8f,-.12f},V{-.94f,-.59f,-.12f}},
 {.66,.57,.44,.32,.21},twigColor,19,.132);
 // trunk behind the mountains
 branch(V{-.97f,-.78f,-.12f},V{.28f,1,0},1.98,.33,4,twigColor);
 branch(V{-.81f,-.085f,-.01f},V{.03f,.89f,-.21f},.86,.112,4,twigColor);
 branch(V{-.65f,-.04f,-.06f},V{.82f,.75f,-.42f},.54,.048,3,twigColor);
 branch(V{.37f,-.037f,-.014f},V{.73f,.36f,-.15f},.37,.041,3,twigColor);
 branch(V{.56f,.013f,-.005f},V{.64f,.92f,0},.35,.031,3,twigColor);
 for(int j=0;j<14;j++){
 float x=rnd(-.68,.51);
 branch(rootAt(x,-1.25,.85),V{rnd(-.85,.85),-.84f,rnd(-.2,.2)},rnd(.12,.36),rnd(.01,.033),2,twigColor);}
 crag();hangingWater(-.157f,.018f,.36);hangingWater(.291f,.023f,.42);hangingWater(.33f,.007f,.273f);hangingWater(-.488,.031,.48);
}
// Seen side-on, home has a fixed location, attitude and size in 3D.
// All the parallax comes from the traveling camera. Only the atmosphere
// needs the projected centre of the branch.
constexpr V homeOrigin={47.2f,-7.1f,-103.8f};
constexpr float homeSize=54.8f,homeTilt=.092f;
void homeInProfile(){
 Transform save=tr;
 const float c=cosf(homeTilt),s=sinf(homeTilt);
 const float rise=.133f;
 tr={homeOrigin,rot(X,rise)*homeSize,rot(Y*c+Z*s,rise)*homeSize,rot(Z*c-Y*s,rise)*homeSize};
 const Q p=screen(homeOrigin,1);
 h.planet={p.x,p.y,homeSize*p.w,homeTilt};
 departingLimb();tr=save;
}

void canopy(float t,float x,float y,float span,float tilt){
 Transform save=tr;
 float d=(h.eye.z+90.f)*1.26f,scale=d/h.time.y;
 V base=h.eye+h.f*d+(h.r*x+h.u*y)*scale;
 V r=h.r,u=h.u*cosf(tilt)-h.f*sinf(tilt),z=-h.f*cosf(tilt)-h.u*sinf(tilt);
 tr={base,r*(span*scale),u*(span*scale),z*(span*scale)};
 h.planet={x,y,span,tilt};
 departingLimb();tr=save;
}

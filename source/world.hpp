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
 V keep={12,-7,-52};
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
 limb(V{-25,5,-37},unit(V{1,.35,0}),34,3.36,4);
 limb(V{-22,-4,-37},unit(V{-.32,1,0}),34,3.65,4);
 if(T>=23){
 seed=35;
 for(int s:{-1,1}){
 limb(V{19.f*s,-18,-12},V{-.4f*s,.76f,0},20,2.4,3);
 limb(V{20.f*s,-17,-8},V{-.78f*s,.55f,0},18,1.42,2);}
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
void knight(){
 // Backplate, layered harness, horned helm, sword and scarf.
 V mail=rgb(0x29405b),cloth=rgb(0x911d34);
 float breath=.021f*sinf(2.3f*T);
 V chest=Y*(1.48f+breath);
 for(int s:{1,-1}){
 V hip={s*.185f,.91,0},foot={s*.29f,.19,s*.14f};
 tube({hip+Y*.18f,hip,(foot+hip)*.5f,foot,foot-Y*.145f},{.21,.195,.14,.114,.137},mail,12);
 ball(foot-Y*.114f-Z*.08f,V{.157,.12,.255},iron);
 for(int j=0;j<5;j++)ball(hip+V{s*.05f,.28f-.09f*j,0},V{.21f+j*.008f,.17,.32},j==4?brass:mail);
 }
 ball(chest,V{.436,.488,.304},mail,24);
 for(int j=0;j<5;j++)ring(Y*(1.043f+.049f*j),X,Z*.77f,.386,.048f,j%4?oak:brass);
 V helm=chest+Y*.546f-Z*.048f;
 ball(helm,V{.247,.306,.256},mail,24);
 ring(helm-Y*.045,X,Z,.255,.031,brass);
 ring(helm-Y*.002,X,Z,.251,.011,gold);
 ring(helm,Y*1.19,Z,.259,.016,brass);
 for(int s:{-1,1}){
 V v=X*s;
 tube({helm+v*.199f,helm+v*.292f+Y*.039,helm+v*.343f+Y*.12,helm+v*.332f+Y*.236,helm+v*.255f+Y*.427f-Z*.045f},{.089,.098,.081,.051,.003},gold,10);
 V shoulder=chest+v*.43f+Y*.144f;
 V elbow=shoulder+V{.082f*s,-.353f,.038f};
 V hand=elbow+V{.062f*s,-.29f,-.21f};
 tube({shoulder,elbow,hand},{.175,.154,.103},oak,12);
 ball(hand,V{.128,.147,.124},brass);
 for(int j=0;j<4;j++){
 V cap=shoulder+v*j*.022f-Y*j*.077f;
 ball(cap,V{.248f-j*.009f,.193,.286},mail*(1.15f-.11f*j),16);
 ring(cap-Y*.038f,X,Z*1.17,.237f-j*.009f,.02,brass,24);
 line(mixv(elbow,hand,.24f*j),mixv(elbow,hand,.24f*j+.13f),.151-j*.012,j%3?mail:brass,12);}
 if(s>0){
 V blade=unit(V{.42f,-.43f,-.75f}+Y*.31f*S(8,1,T));
 V g=unit(cross(blade,Z)),k=cross(g,blade);V p=hand+blade*.23f;
 line(hand-blade*.32f,p,.047,iron);
 ball(hand-blade*.32f,V{.082,.082,.082},gold);line(p-g*.27,p+g*.27,.043,brass);
 for(int i:{1,-1}){
 V r=g*.102f*i;
 quad(p+r,p+blade*1.15f+r*.7f,p+blade*1.15f+k*.035f,p+k*.041f,rgb(0xbfcddd));
 tri(p+blade*1.15f+r*.7f,p+blade*1.48f,p+blade*1.15f+k*.035f,gold);}
 }}
 for(int j=0;j<4;j++)ring(chest+Y*(.286f+j*.038f),X,Z*.91f,.363f-j*.022f,.072,cloth*(1-.11f*j),32);
 auto cape=[&](float u,float v){
 float w=1+.4f*u;
 return chest+V{.342f*v*w-.72f*u*u+.09f*u*sinf(u*5+3*T),.344f-u*(1.4f-.132f*sin(6*v))-u*.104f*sinf(7*u-3*T+v),.35f+u*(.72f+.19f*sinf(6*u-3.37f*T+v))+.055f*cosf(11*v+u*4+T*2)};
 };
 for(int i=0;i<36;i++)for(int j=0;j<26;j++){float u=i/36.f,v=(j-13)/13.f;
 quad(cape(u,v),cape(u+1/36.f,v),cape(u+1/36.f,v+1/13.f),cape(u,v+1/13.f),i==33||j==1||j==24?brass:cloth*.95f);}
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
 camera(V{1.16f-1.38f*q,1.93f+1.21f*q,2.54f+4.65f*u},V{.89f+2.14f*u,1.74f+.78f*u,-.88f},1.41f-.19f*u);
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

void loom(){
 float v=(T-12)/11,q=S(12,16,T),f=S(17,23,T);
 camera(V{2.65f-4.67f*q+1.f*f,.79f-.84f*q,4.15f+5.41f*q-6.74f*f},V{.15f+1.1f*f,.1f,0},1.58,.12-.23*q);
 h.time.w*=S(12,12.58,T);
 float s=S(23,18,T)*.27f+.73f;
 tr={V{2.1f*f,0,0},rot(X,T*.034f)*s,rot(Y,T*.034f)*s,Z*s};
 V violet=rgb(0x694577);
 for(int i=0;i<9;i++){
 float a=2.18f+.065f*i;
 float k=S(22.6-i*.31,17.7-i*.15,T);if(k==0)continue;
 vector<V> p;vector<float> w;
 for(int j=0;j<=132;j++){
 float u=j/132.f;V pt=polar(u*tau+PI*.9-T*.215)*a+Z*.02f*cosf(u*tau*14);
 p.push_back(pt-X*(1-k)*(1-k)*18*u*u);w.push_back((i%4?.028f:.059f)*k);}
 tube(p,w,i%4==0?gold:i%4==1?brass:violet);
 }
 for(int j=0;j<28;j++){
 float a=tau*j/28+T*.071;V r=polar(a),up=polar(a+PI*.5f);
 float k=S(14.2+j*.161,18.43+j*.162,T);
 V o=r*2.42f;float yaw=.5f+.5f*cosf(4*T+j*3);
 if(k<.98){
 V e=o-X*powf(k,3.f)*15;
 box(e,r*.141f*(1-k)+up*.095f*(1-k),r*.141f*(1-k)-up*.095f*(1-k),Z*.096f,gold);
 box(e+Z*.105,r*.09f*(1-k)+up*.059f*(1-k),r*.09f*(1-k)-up*.059f*(1-k),Z*.025f,light(amber*(1+1.5f*yaw+2*k)));}
 vector<V> p;vector<float> w;
 for(int i=0;i<=120;i++){
 float u=i/120.f,b=tau*u;
 float phase=PI*(j%2);
 V petal=r*(1.45f+.93f*cosf(b))+up*(.89f*sinf(b)+.17f*sinf(b*2));
 petal+=Z*(.145f*cosf(5*b+phase)+.07f*sinf(j));
 float y=(j-13.5f)*.079f+.32f*sinf(u*8+T*3+j)+.072f*sinf(u*17+T*4);
 V thread=V{2.9f-18*u,y,.634f*cosf(u*7+T+j)};
 V a=mixv(petal,thread,S(.02f,.86f,k*(1+.65f*u)));
 a.x-=S(19.8+j*.073,22.83+j*.05,T)*5;
 p.push_back(a);w.push_back((.014f+.024f*(j%3==0))*(1-.76f*k));}
 V color=j%4==0?V{.11,.75,.84}:j%3==0?V{.67,.31,.97}:amber;
 V c=light(color*(.91f+1.32f*k+.31f*yaw));
 tube(p,w,k<.03f&&j%3==0?violet*1.9f:c,7);
 ball(p[int(fmodf(T*21+j*14,120))],V{.026,.026,.026},light(color*4),8);
 }
 tr={};motes(T,.32,303,amber,.009);h.fx.y=.92*expf(-fabsf(T-22.94f)*6);
}

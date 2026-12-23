// The lever and gauntlet share a grip point in the traveler's local frame.
// The lever pulls aft. Body weight follows the motion through the shoulders.
float grasp(){return S(57.94f,58.78f,launchTime);}
float throwLever(){return S(59.08f,60.0f,launchTime)+.025f*sinf((launchTime-60)*38.f)*S(60.35f,60.f,launchTime)*S(59.98f,60.f,launchTime);}
constexpr V spindle={.53f,.81f,-.56f};
float rake(){return -.46f+.98f*throwLever();}
V leverTop(){return spindle+.625f*(Y*cosf(rake())+Z*sinf(rake()));}
void consoleStand(){
 const V blue=rgb(0x203456),burnish=rgb(0xd99542);
 auto rim=[](V o,float r,float w,V c){ring(o,Y,Z,r,w,c,48);};
 float latch=S(59.85f,60.12f,launchTime);
 V bar=leverTop(),ax=unit(bar-spindle),n=cross(X,ax);
 for(int i=0;i<5;i++)block(V{spindle.x,.032f+i*.052f,spindle.z},V{.31f-.018f*i,.028f,.41f-.02f*i},i%2?oak:brass);
 tube({spindle-Y*.57f,spindle-Y*.46f,spindle-Y*.19f,spindle},{.289,.25,.18,.223},blue,12);
 for(int i=0;i<8;i++){
  V d=yaw(Z,i*PI/4);
  tube({spindle+d*.28f-Y*.58f,spindle+d*.245f-Y*.45f,spindle+d*.19f-Y*.21f,spindle+d*.215f},{.024f},brass,7);
 }
 for(float side:{-1.f,1.f}){
  V o=spindle+X*side*.173f;
  line(o-.052f*X,o+.052f*X,.243f,iron,40);
  for(int j=0;j<4;j++)rim(o+X*side*.049f,.24f-.036f*j,.013f,j%2?burnish:gold);
  for(int j=-9;j<=9;j++){
   V d=Y*cosf(j*.096f)+Z*sinf(j*.096f);
   V pin=o+d*.275f;
   line(pin-d*.03f,pin,.012f,j%3?brass:gold);
   if(j%3==0)ball(pin,V{.019,.018,.018},light(amber*(.34f+2.73f*S(j*.096f-.12f,j*.096f,rake()))),8);
  }
  V jewel=o+X*side*.079f;
  box(jewel,(ax+n)*.069f,(ax-n)*.069f,X*.013f,brass);
  box(jewel+X*side*.015f,(ax+n)*.052f,(ax-n)*.052f,X*.01f,light(mixv(V{.05,.47,.63},amber*3.2f,latch)));
  V p=bar+X*side*.228f;
  tube({o,o+ax*.236f,p-ax*.136f,p},{.071,.056,.046,.07},brass,12);
  line(o+ax*.21f+X*side*.05f,p-ax*.044f+X*side*.054f,.011f,light(amber*(.22f+2.1f*latch)));
  for(int i=0;i<3;i++)rim(p+X*side*(.016f*i),.061f-i*.006f,.018f,i%2?gold:brass);
  ball(p+X*side*.05f,V{.039,.053,.053},light(amber*(.47f+2.7f*latch)),12);
 }
 line(bar-X*.226f,bar+X*.226f,.055f,oak,22);
 for(int i=-10;i<=10;i++)rim(bar+X*(.019f*i),.055f,.006f,i%5?oak*.62f:gold);
}
void grip(V gripPoint,V wrist,float close){
 V metal=rgb(0x344561),leather=rgb(0x562d24);
 V d=unit(gripPoint-wrist);
 tube({wrist-.018f*d,wrist+d*.08f,gripPoint+Z*.046f+Y*.065f},{.093,.115,.097},leather,14);
 ball(gripPoint+Z*.076f+Y*.052f,V{.137,.082,.068},metal,16);
 // Four knuckles, with independent overlapping finger plates.
 for(int i=0;i<4;i++){
  V p=gripPoint+X*((i-1.5f)*.060f);
  vector<V> chain;
  for(int k=0;k<=5;k++){
   float a=-.81f+k*(.369f+.245f*close);
   chain.push_back(p+.091f*(Y*cosf(a)-Z*sinf(a))-Z*(1-close)*.025f*k);
  }
  tube(chain,{.031f},leather,10);
  for(int k=0;k<5;k++){
   V n=unit(chain[k]-p);
   tube({chain[k]+n*.009f,mixv(chain[k],chain[k+1],.88f)+n*.009f},{.032f,.029f},k%2?metal:brass,9);
  }
  ball(chain[1]+Y*.019f,V{.032,.029,.031},gold,10);
 }
 tube({gripPoint+X*.10f+Z*.105f,gripPoint+X*.143f+Z*.049f-Y*.022f,gripPoint+X*.137f-Y*.075f,gripPoint+X*.094f-Z*.05f-Y*.082f},{.051,.047,.046,.031},brass,12);
 V gem=gripPoint+Z*.11f+Y*.115f;
 box(gem,(X+Y)*.04f,(X-Y)*.04f,Z*.026f,brass);
 ball(gem+X*.02f+Y*.02f+Z*.02f,V{.023,.033,.016},light(V{.16,1.25,1.55}),10);
}
void visor(V helm){
 // The face is behind the dark opening of a sallet.
 for(float s:{1.f,-1.f}){
  vector<V> edge,slit;
  for(int i=0;i<=20;i++){
   float a=i*.059f;
   V pt=helm+yaw(-Z,a*s)*.283f+Y*(.006f+.046f*sinf(a));
   edge.push_back(pt+Y*.033f);slit.push_back(pt);
   if(i){
    V prev=slit[i-1],down=Y*.14f;
    quad(prev+Y*.028f,pt+Y*.028f,pt-down,prev-down,rgb(0x080d19));
   }
  }
  tube(edge,{.021f},brass,10);
  tube(slit,{.008f},light(V{.18,1.05,1.52}),8);
  V p=helm-Z*.31f;
  tri(p+Y*.165f,p-Y*.162f,p+X*s*.054f+Y*.048f,gold);
  tube({p+X*s*.043f-Y*.165f,p+X*s*.173f-Y*.118f+Z*.066f,p+X*s*.26f+Z*.178f-Y*.051f},{.021,.018,.01},brass,7);
 }
}

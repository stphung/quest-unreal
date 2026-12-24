// The lever and gauntlet share a grip point in the traveler's local frame.
// The lever pulls aft. Body weight follows the motion through the shoulders.
float grasp(){return S(57.94f,58.78f,filmTime);}
float throwLever(){return S(59.08f,60.0f,filmTime)+.025f*sinf((filmTime-60)*38.f)*S(60.35f,60.f,filmTime)*S(59.98f,60.f,filmTime);}
constexpr V spindle={.53f,.81f,-.56f};
float rake(){return -.46f+.98f*throwLever();}
V leverTop(){return spindle+.625f*(Y*cosf(rake())+Z*sinf(rake()));}
void consoleStand(){
 const V blue=rgb(0x203456),burnish=rgb(0xd99542);
 auto rim=[](V o,float r,float w,V c){ring(o,Y,Z,r,w,c,48);};
 float latch=S(59.85f,60.12f,filmTime);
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
  ball(o+X*side*.043f,V{.018,.242,.242},craft::night,40);
  for(int j=0;j<28;j++){
    V n=craft::radial(j*tau/28),r=cross(X,n);
    V f=o+X*side*.069f+n*.205f;
    box(f,n*.016f,r*.004f,X*.004f,j%7?brass:gold);
  }
  for(int j=0;j<4;j++)rim(o+X*side*.049f,.24f-.036f*j,.013f,j%2?burnish:gold);
  for(int j=-9;j<=9;j++){
   V d=Y*cosf(j*.096f)+Z*sinf(j*.096f);
   V pin=o+d*.275f;
   line(pin-d*.03f,pin,.012f,j%3?brass:gold);
   if(j%3==0)ball(pin,V{.019,.018,.018},light(amber*(.34f+2.73f*S(j*.096f-.12f,j*.096f,rake()))),8);
  }
  V jewel=o+X*side*.079f;
  craft::lozenge(jewel,ax*.123f,n*.089f,X*side*.018f,brass,light(mixv(V{.044,.37,.52},amber*3.f,latch)));

  V p=bar+X*side*.228f;
  tube({o,o+ax*.236f,p-ax*.136f,p},{.071,.056,.046,.07},brass,12);
  line(o+ax*.21f+X*side*.05f,p-ax*.044f+X*side*.054f,.011f,light(amber*(.22f+2.1f*latch)));
  for(int i=0;i<3;i++)rim(p+X*side*(.016f*i),.061f-i*.006f,.018f,i%2?gold:brass);
  ball(p+X*side*.047f,V{.035f,.058f,.058f},burnish,22);
  ball(p+X*side*.079f,V{.021,.036,.036},light(amber*(.47f+2.7f*latch)),12);
 }
 line(bar-X*.226f,bar+X*.226f,.055f,oak,36);
 for(int i=-10;i<=10;i++)rim(bar+X*(.019f*i),.055f,.006f,i%5?oak*.62f:gold);
}

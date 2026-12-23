// A living slipway. The roots of the Deep lift the keel, then the
// forward yoke extends while the after yoke serves as a trunnion.
// Keep all the contacts in the same frame until the Vessel is released.
constexpr float launchAngle=.292f,release=48.f,sideCut=44.46f;
constexpr float pivotX=-3.22f, bed=-1.83f;
Transform cradlePose(float t){
 const float lift=1.59f*S(44.82f,46.55f,t);
 const float angle=launchAngle*S(46.17f,47.76f,t);
 const V pin={pivotX,bed,0};
 return {pin+Y*lift-rot(pin,angle),rot(X,angle),rot(Y,angle),Z};
}
void slipway(float t){
 if(t<25.f||t>50.5f)return;
 Transform arm=cradlePose(t);
 // The roots rise to meet the woven keel during construction.
 float gather=S(25.1f,29.52f,t),unload=S(47.94f,48.24f,t);
 arm.o-=Y*(6.2f*(1-gather)+10.8f*S(48.32f,50.48f,t));
 float charge=S(43.03f,44.8f,t),go=S(46.2f,47.93f,t);
 float ebb=1.f-S(48.05f,48.98f,t);
 V sap=light(amber*((.17f+1.06f*charge+1.51f*go)*ebb+.24f));
 for(float s:{-1.f,1.f}){
  // Three stands with curled wooden knees and interwoven veins.
  for(int j=0;j<3;j++){
   const float x=pivotX+3.24f*j;
   const V end=arm.at(V{x,bed-.27f,.65f*s});
   const V foot=V{-6.9f+2.42f*j,-11.f,1.3f*s};
   const V knee=V{x+1.55f,-3.6f+.48f*j,1.26f*s};
   const V bend=end-X*(1.84f-.25f*j)-Y*(.82f+.64f*j);
   vector<V> spine;vector<float> thick;
   for(int k=0;k<=36;k++){
    const float u=k/36.f,v=1-u;
    spine.push_back(foot*v*v*v+3*knee*v*v*u+3*bend*v*u*u+end*u*u*u);
    thick.push_back(.26f+.61f*v*v+.11f*powf(u,9));
   }
   tube(spine,thick,rgb(0x4e2831),16,.135f);
   for(int i=0;i<6;i++){
    vector<V> root;vector<float> widths;
    for(int k=0;k<=36;k++){
     float u=k/36.f,phase=u*6.4f+tau*i/6.f+j;
     V dir=unit(spine[min(36,k+1)]-spine[max(0,k-1)]);
     V normal=Z*s*cosf(phase)+unit(cross(dir,Z))*sinf(phase);
     root.push_back(spine[k]+normal*thick[k]);
     widths.push_back(i%2?.034f:.076f+.055f*(1-u));
    }
    tube(root,widths,i%2?sap:oak*1.17f,8,.09f);
   }
   // Gilded hinge through both halves of the saddle.
   tr=arm;
   V hub={x,bed-.235f,.68f*s};
   ball(hub,V{.385f,.385f,.38f},brass,16);
   ring(hub+Z*s*.28f,X,Y,.238f,.039f,gold,24);
   ball(hub+Z*s*.34f,V{.14,.14,.075},sap,12);
   // The fingers curl around the hull, then open outwards on release.
   float u=(x+5.6f)/12;
   vector<V> saddle;vector<float> widths;
   for(int k=0;k<=22;k++){
    float a=k/22.f;
    V p=keel(u,.63f*a*a,int(s),.18f);
    p.y-=.045f;
    V q=mixv(hub,p,S(0,.56f,a));
    q.z=s*max(abs(q.z),.65f+.46f*a);
    q+=V{-.29f*a*a,0,0};
    q+=V{-.21f,-2.16f,1.45f*s}*unload*a;
    saddle.push_back(q);
    widths.push_back(.18f*(1-a)+.029f);
   }
   tube(saddle,widths,brass,10);
   for(auto &p:saddle)p.z+=s*.082f;
   tube(saddle,{.032f},sap,6);
   tr={};
  }
  tr=arm;
  // Laminated rails and the last thread of the Loom.
  for(int j=0;j<4;j++){
   vector<V> rail;vector<float> w;
   for(int k=0;k<=64;k++){
    float u=k/64.f;
    rail.push_back(V{-4.9f+10.61f*u,bed-.085f*j-.04f-.48f*powf(1.f-u,9)
       -.23f*powf(u,10),s*(.62f+.088f*sinf(u*16.f+j*1.74f))});
    w.push_back((j==0?.042f:.095f)*(.17f+.83f*S(0,.14,u)*S(1,.81,u)));
   }
   tube(rail,w,j==0?sap:j==3?brass:oak,9);
  }
  tr={};
 }
 // Sparks freed at the joints retain their launch point as the forks fall.
 seed=8644;
 for(int i=0;i<153;i++){
  const float age=t-rnd(47.99,48.23);
  V p=cradlePose(release).at(V{pivotX+3.24f*(i%3)+rnd(-.33f,.33f),bed+.31f,rnd(.8,1.54)});
  V speed=V{rnd(-4.9,1.6),rnd(.34,3.2),rnd(.1,2.5)};
  float size=rnd(.009,.036)*S(1.48,.19,age);
  if(age>0&&size>.001){
   p+=speed*age-Y*5.8f*age*age;
   line(p,p-(speed-Y*11.6f*age)*.029f,size,light(amber*3.9f),5);
  }
 }
}

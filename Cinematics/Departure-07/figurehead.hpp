namespace shipyard {
void foredeck(float t){
 // Scarf-jointed planks conform to the sheer, capped with two inset
 // brass guides ending at the figurehead. Leave the pilot station level.
 const auto at=[](float u,float z){
   V p=keel(u,1,1);p.z*=z;return p+Y*.011f;
 };
 const int n=16,steps=112;
 {
  SurfaceScope tag(Surface::Wood);
  for(int j=0;j<n;j++){
   float lo=-1+(j+.012f)*2/n,hi=-1+(j+.988f)*2/n;
   for(int i=0;i<steps;i++){
     int section=(i+(j*5)%12)/12;
     float x=i/float(steps),y=(i+1)/float(steps);
     if((i+(j*5)%12)%12==0)x+=.00086f;
     V a=at(x,lo),b=at(x,hi),c=at(y,hi),d=at(y,lo);
     V col=rgb(j==0||j==n-1?0x4a2824:0x884526)*(.88f+.153f*sinf(71*j+section*3.15f));
     quad(a,b,c,d,col);
     quad(a,a-Y*.007f,d-Y*.007f,d,col*.53f);
     quad(a,a-Y*.007f,b-Y*.007f,b,col*.44f);
     if((i+j*5)%12!=0||x>.956f||x<.32f)continue;
     for(float k:{.18f,.82f})
       ball(mixv(a,b,k)+X*.016f+Y*.004f,V{.008,.007,.008},brass,6);
   }
  }
 }
 for(float side:{-1.f,1.f}){
   vector<V> border,trim,inside;
   for(int i=0;i<=68;i++){
      float u=.405f+.574f*i/68.f;
      border.push_back(at(u,side*.886f)+Y*.003f);
      trim.push_back(at(u,side*.213f)+Y*.005f);
      inside.push_back(at(u,side*.181f)+Y*.004f);
   }
   tube(border,{.011},brass,8);
   tube(trim,{.009},gold,8);
   tube(inside,{.005},brass,6);
 }
 if(t<34.27f)return;
 // A curved inlay carries the same branching emblem as the pennon.
 for(int j=0;j<3;j++){
   float u=.844f+.042f*j;
   V center=at(u,0)+Y*.009f;
   V fore=unit(at(u+.005f,0)-at(u-.005f,0));
   V norm=cross(Z,fore);
   float a=.118f-.018f*j;
   lozenge(center,fore*a*1.57f,Z*a,norm*.009f,brass,j==1?turquoise:night);
   for(float side:{-1.f,1.f}){
     vector<V> p;
     for(int k=0;k<26;k++){
       float z=k/25.f;
       p.push_back(at(u+.007f-.022f*z*z,side*(.116f+.39f*z))+Y*.006f);
     }
     tube(p,{.007f},gold,6);
   }
 }
}

// The crest on the prow shares the outward sweep of Rowan's pauldrons.
void bow(int side,float t){
 V normal=Z*side;
 for(int i=0;i<5;i++){
   float f=S(29.6f+i*.17f,32.1f+i*.29f,t);
   if(f<=0)continue;
   vector<V> p;vector<float>w;
   for(int j=0;j<=40;j++){
      float v=j/40.f*f;
      V b=keel(.69f+v*.309f,.34f+.07f*i+.38f*v,side,.11f);
      b+=V{v*v*(.62f-.218f*i),(.4f+.05f*i)*v*v,side*.012f*v};
      p.push_back(b);w.push_back((.079f*(1-v)+.009f)*S(0,.22f,f));
   }
   tube(p,w,i%2?gold:brass,12);
 }
 float crest=S(31.8f,34.27f,t);
 if(crest<.01f)return;
 auto original=tr;
 V base=V{6.25f,2.108f,0};
 tr={original.at(base),original.x*crest,original.y*crest,original.z*crest};
 if(side==1){
   tube({O-Y*.264f,O,Y*.22f+X*.129f,Y*.358f+X*.284f,Y*.49f+X*.322f,Y*.551f+X*.292f,Y*.632f+X*.35f},
   {.094,.169,.187,.203,.182,.173,.173},night,20);
   for(int k=0;k<4;k++){
      float u=k/3.f;
      V base=Y*(.126f+u*.275f)+X*(.067f+.21f*u);
      V d=unit(Y*.73f+X*.67f);
      ring(base,cross(Z,d),Z,.194f,.014f,k%2?brass:gold,42);
   }
   lozenge(V{-.042f,.337f,0},unit(Y+.68f*X)*.165f,Z*.113f,unit(-X+Y*.68f)*.044f,brass,light(turquoise*1.12f));
   V head=Y*.639f+X*.37f;
   ball(head,V{.262,.172,.181},brass,28);
   tube({head+X*.062f,head+X*.215f+Y*.048f,head+X*.375f+Y*.031f,head+X*.509f-Y*.057f,head+X*.529f-Y*.148f},
        {.143,.123,.080,.043,.004},gold,18);
   tube({head+X*.139f-Y*.071f,head+X*.238f-Y*.086f,head+X*.391f-Y*.084f},{.075,.052,.002},brass,14);
 }
 for(int k=0;k<5;k++){
   float a=k*.096f;
   V start=V{.434f-a*.73f,.706f-a,side*.138f};
   V mid=V{-.006f-a*.46f,.629f-a*.51f,side*.269f};
   V end=V{-.382f-.147f*k,1.018f-.188f*k,side*(.44f+.093f*k)};
   thorn(start,mid,end,normal,.091f,k%2?sea:silver,brass);
 }
 V sight=V{.404f,.66f,side*.178f};
 thorn(sight+X*.129f,sight-X*.094f+Y*.079f,sight-X*.41f+Y*.13f,normal,.061f,gold,pale);
 ball(sight,V{.067,.044,.027},night,16);
 ball(sight+normal*.021f,V{.045,.023,.021},light(V{.34f,2.64f,2.12f}),12);
 tube({normal*.048f+V{.49f,.5f,0},V{.49f,.31f,.058f*side},V{.315f,.159f,.088f*side},V{.103f,-.212f,.109f*side}},
      {.051,.061,.021,.009},gold,10);
 tr=original;
}
void stern(int side,float t){
 // Folded flight feathers bind the engine nacelle into the ribs.
 V front=Z*side;
 V root=keel(.307f,.407f,side,.235f);
 float power=S(63.87f,66.91f,filmTime);
 for(int i=0;i<6;i++){
   float f=S(30.1f+i*.24f,32.45f+i*.223f,t);if(f<.002f)continue;
   V a=root+V{-.032f*i,.071f*i,-side*.017f*i};
   V b=a+V{-1.12f,.68f-.146f*i,.71f*side}*f;
   V c=a+V{-2.97f-.25f*i,1.686f-.26f*i,(.39f+.068f*i)*side}*f;
   thorn(a,b,c,front,.152f*f,i%2?night:sea,gold);
   V o=a+front*.092f;
   vector<V> seam;
   for(int j=0;j<=32;j++){
     float u=j/32.f;
     V v=mixv(mixv(o,b+front*.13f,u),mixv(b+front*.13f,c,u),u);
     seam.push_back(v);
   }
   tube(seam,{.011f},power<.01f?brass:light(amber*power*1.54f),5);
 }
 float k=S(30.8f,32.76f,t);
 if(k<.01f)return;
 V boss=root+front*.195f+Y*.14f;
 ball(boss,V{.431,.382,.139}*k,night,20);
 ring(boss+front*.086f,X,Y,.354f*k,.031f*k,brass,52);
 ring(boss+front*.107f,X,Y,.291f*k,.019f*k,gold,52);
 lozenge(boss+front*.135f,X*.231f*k,Y*.267f*k,front*.063f*k,gold,light(mixv(V{.039,.482,.55},amber*2.1f,power)));
}
}

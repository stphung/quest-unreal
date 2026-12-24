// Brass binding, chiseled bevels and radial enamel panels for the Vessel.
// The three lobes recur on the Forge, armor, goldwork and house windows.
namespace craft {
const V night=rgb(0x12243c), sea=rgb(0x234970), oxblood=rgb(0x891f2c),
        silver=rgb(0xabc9e3), bronze=rgb(0x8c4525), pale=rgb(0xffcf7a),
        turquoise=rgb(0x20bcba),black=rgb(0x161725);
V radial(float a){return Y*cosf(a)+Z*sinf(a);}
void slab(V p,V a,V b,V z,float bevel,V col){
 const V x=unit(a)*bevel,y=unit(b)*bevel,w=unit(z)*bevel;
 for(float s:{-1.f,1.f}){
   auto face=[&](V offset,V side,V deep){quad(offset-side-deep,offset+side-deep,offset+side+deep,offset-side+deep,col);};
   face(p+z*s,a-x,b-y);face(p+a*s,b-y,z-w);face(p+b*s,a-x,z-w);
   for(float u:{-1.f,1.f}){
     auto edge=[&](V l,V m,V e){quad(p+l-e,p+m-e,p+m+e,p+l+e,col*1.08f);};
     edge(z*s+(a-x)*u,(z-w)*s+a*u,b-y);
     edge(z*s+(b-y)*u,(z-w)*s+b*u,a-x);
     edge(a*s+(b-y)*u,(a-x)*s+b*u,z-w);
     for(float v:{-1.f,1.f}){
       V k=p+a*s+b*u+z*v;
       tri(k-x*s-y*u,k-y*u-w*v,k-x*s-w*v,col*1.17f);
     }
   }
 }
}
void lozenge(V p,V a,V b,V z,V body,V jewel){
 V x=a*.54f,y=b*.54f;
 slab(p,x+y,x-y,z*.75f,min(length(z)*.38f,length(x)*.12f),body);
 for(int j=0;j<4;j++){
   auto v=[&](int k){return (k%2?b:a)*(k%4>=2?-.78f:.78f);};
   tri(p+v(j)+z,p+v(j+1)+z,p+z*1.7f,jewel*(.74f+j*.139f));
 }
}
// Arced section with chamfered inner and outer rims. The axial bevels
// catch the highlight as successive vanes roll past the key.
void arc(V p,float lo,float hi,float start,float span,float halfDepth,float bevel,V color,int n=24){
 float r[8]={lo,lo,lo+bevel,hi-bevel,hi,hi,hi-bevel,lo+bevel};
 float z[8]={halfDepth-bevel,bevel-halfDepth,-halfDepth,-halfDepth,bevel-halfDepth,halfDepth-bevel,halfDepth,halfDepth};
 V u=radial(start);
 for(int i=1;i<=n;i++){
   V v=radial(start+span*i/n);
   for(int j=0;j<8;j++){
     int k=(j+1)%8;
     V a=p+u*r[j]+X*z[j],b=p+v*r[j]+X*z[j],c=p+v*r[k]+X*z[k],d=p+u*r[k]+X*z[k];
     quad(a,b,c,d,color*(j==0?.39f:j==4?.82f:j%2?1.09f:1.f));
   }
   if((i==1||i==n)&&span<tau-.001f){
     V f=i==1?u:v;
     for(int j=0;j<8;j++){
       int k=(j+1)%8;
       tri(p+f*(lo+hi)*.5f,p+f*r[j]+X*z[j],p+f*r[k]+X*z[k],color*.55f);
     }
   }
   u=v;
 }
}
void band(V p,float r,float w,float z,V color){
 arc(p,r-w,r+w,0,tau,z,min(z,w)*.38f,color,112);
}
void whirl(V p,float r,float angle,float span,float w,V color,int n=40){
 vector<V> path;path.reserve(n+1);
 for(int j=0;j<=n;j++)path.push_back(p+radial(angle+span*j/n)*r);
 tube(path,{w},color,7);
}
void thorn(V a,V b,V c,V out,float width,V fill,V spine){
 auto at=[&](float f){return a*((1-f)*(1-f))+b*(2*f*(1-f))+c*(f*f);};
 vector<V> edge[2],back;
 for(int j=0;j<=20;j++){
   float f=j/20.f;
   V center=at(f),crossbar=unit(cross(out,unit((b-a)*(1-f)+(c-b)*f)));
   float w=width*powf(max(.001f,sinf(PI*f)),.69f)*(1.23f-f*.54f);
   back.push_back(center+out*(w*.49f));
   for(int side:{0,1}){
     edge[side].push_back(center+crossbar*(side?w:-w));
     if(j)quad(back[j-1],edge[side][j-1],edge[side][j],back[j],fill*(side?1.f:.68f));
   }
 }
 tube(back,{width*.078f},spine,7);
 for(auto &p:edge)tube(p,{width*.067f},spine,7);
}
}

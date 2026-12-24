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
void motes(float t,float speed,int count,V col,float size){
 seed=77;
 for(int i=0;i<count;i++){
 V d=h.eye+h.f*rnd(2.7,16);
 float phase=rnd(0,30)+t*speed;
 V p=d+h.r*(fmodf(phase,25)-12.5f)+h.u*(rnd(-6,6)+.46f*sinf(phase*1.52f));
 float r=rnd(.13,1)*size;V a=h.r*r,b=h.u*r;
 quad(p-a,p-b,p+a,p+b,light(col*rnd(.49,1.67)));
 }}

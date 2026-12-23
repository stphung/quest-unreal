void scene(float t){
 T=t;seed=218;model.clear();tr={};h={};h.time={t,1.45f,float(W),S(0,1.3,t)*S(71.95,69.7,t)};h.sun=Q{.38,.24,.76,0};h.engine={0,0,0,0};
 if(t<12){prologue();return;}
 if(t<28){loomCamera(t);weave();if(t<21.75)return;}
 if(t<38){

 if(t>=28){
 float q=S(28,38,t);
 camera(V{mixv(.65f,-6.f,q),mixv(1.27f,3.75f,q),mixv(14.28f,16.f,q)},V{0,.59f+.29f*q,0},1.662,.004f*(1-q));}
 h.sun={.56,.24,.44,0};
 }else if(t<43){
 float f=(t-38)/5;
 camera(V{1.36f+.62f*f,1.24f+.27f*f,1.37f-.58f*f},V{4.49f,1.64f+.39f*f,-.17f},1.27);
 h.sun={.4,.325,0,1.45f*S(38,39.25,t)};
 }else if(t<48){
 float u=S(43,48,t);
 camera(V{-10.61f+2.74f*u,1.54f-1.6f*u,3.31f-u*2},V{-5,.54f,0},1.52,.07*u);
 }else if(t<51){
 float u=(t-48)/3;
 // Climb along the engine axis, with the camera accelerating behind.
 float pitch=.43f;
 tr.x=rot(X,pitch);tr.y=rot(Y,pitch);
 tr.o=tr.x*(u*u*19.7f);
 camera(tr.o+V{-7+7*u,-1+3*u,17+4*u}-tr.x*1.05f*u,tr.o+Y*(1.21f-.7f*u)+tr.x*(1.35f-u*u*2.18f),1.56);
 h.sun={.4f-1.38f*u*u,.28f-.54f*u*u,1.21f,0};
 }else if(t<54.7){
 float u=(t-51)/3.7;
 tr.x=rot(X,.43);tr.y=rot(Y,.43);
 camera(V{-7+13*u,-3.f-2*u,13+3*u},V{.65f-.85f*u,.61f,0},1.42,.025f);
 h.sun={.51f,-.14f,.83f,0};
 }else{
 // Project a single flight vector onto both shots. With the hull parallel
 // to the image plane its centre, exhaust and heading share the same line.
 const float slope=.238f,angle=atanf(slope);

 // One continuous pullback after the cloud break. The wake, ship and beacon
 // stay on this projected course even as depth increases.
 float dt=t-54.7f, pull=S(61.83,67.13,t), end=S(64,72,t);
 float x=-.175f+.038f*dt+.015f*log1pf(expf(2*(dt-9.3f)));
 float z=16.3f+14.5f*S(54.7,63.9,t)+56.f*pull+81.f*end;
 float offset=.014f;
 camera(Z*z,O,1.48f);
 float oldX=-.41f-.034f*dt+.039f*S(54.7,60,t);
 float span=2.07f*powf(1-sat(dt/9.3f),2.71f)+.63f-.355f*pull-.119f*end;
 canopy(t,oldX,offset+oldX*slope-.138f*span,span,.27f-.184f*S(54.7,64,t),false);
 float reach=.02f+.52f*S(60.45,71.2,t);
 if(t>58)canopy(t,.854f,offset+slope*.854f,reach,.105f,true);
 h.sun={.854f,offset+slope*.854f,0,(1.f+.21f*sinf((t-64)*PI*.25f))*S(57,62,t)};
 tr.o=V{x,offset+slope*x,0}*(z/h.time.y);
 tr.x=rot(X,angle);tr.y=rot(Y,angle);
 }
 h.fx.y=.76*expf(-fabsf(t-48)*5)+1.14f*expf(-fabsf(t-54.7f)*4);
 Transform ship=tr;tr={};if(t<51){
 size_t begin=model.size();
 world();
 if(t<25.3) for(size_t i=begin;i<model.size();i++) model[i].n*=3;
 }
 tr=ship;vessel();if(t>=28&&t<31)weave();
 if(t>=38){
 V start=keel(.763f,1,1);start.z=-.07f;
 float scale=.423f;
 tr={ship.at(start),ship.vec(Z)*scale,ship.vec(Y)*scale,-ship.vec(X)*scale};knight();
 }

}

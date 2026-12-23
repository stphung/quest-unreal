void scene(float t){
 T=t;seed=218;model.clear();tr={};h={};h.time={t,1.45f,float(W),S(0,1.3,t)*S(71.95,69.7,t)};h.sun=Q{.38,.24,.76,0};h.engine={0,0,0,0};
 if(t<12){prologue();return;}
 if(t<23){loom();return;}
 if(t<38){
 float a=S(23,38,t);
 camera(V{mixv(5.f,-6.f,a),mixv(-2.3f,3.75f,a),mixv(8.4f,16.f,a)},V{0,.18f+.6f*a,0},1.7,.075*(1-a));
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
 tr.o=V{4*u*u,9*u*u,0};float a=.12+.31*u;tr.x=rot(X,a);tr.y=rot(Y,a);
 camera(V{-7+7*u,-1+4*u,15+3*u},tr.o+Y*(1.33f-1.95f*u)+X*(.54f-u*u*2),1.57,.03);
 h.sun={.33,.28f-.59f*u,1.21f,0};
 }else if(t<54.7){
 float u=(t-51)/3.7;
 tr.x=rot(X,.48);tr.y=rot(Y,.48);
 camera(V{-8+16*u,-3.f-2*u,10+3*u},V{.85f-.85f*u,.5f,0},1.4,.076f);
 h.sun={.51f,-.14f,.83f,0};
 }else if(t<64){
 float f=(t-54.7f)/9.3f,u=S(0,1,f);
 float a=.35f-.26f*u;
 tr.x=rot(X,a);tr.y=rot(Y,a);
 V target={-1.f-3.42f*u,.82f-.74f*u,0};
 camera(target+V{1.f+12.f*u,-4.f+9.f*u,12.7f+9.f*u},target,1.48f,.08f*(1-u));
 float r=1.36f*expf(-f*2.14f);
 h.planet={-.54f+.21f*r,-.97f*r+.235f*u,r,0};
 h.sun={.86f,.31f,0,.54f*S(55,60,t)};
 }else{
 float f=(t-64)/8;
 tr.x=rot(X,.12f);tr.y=rot(Y,.12f);
 float z=57+143*f;
 V target={z*(.103f-.411f*f),z*(.029f-.07f*f),0};
 camera(target+V{-.6f*z,.26f*z,z},target,1.42);
 h.planet={-.75f-.056f*f,-.045f,.082f-.053f*f,0};h.sun={.69,.121,0,.93};
 }
 h.fx.y=.89*expf(-fabsf(t-23)*5)+.76*expf(-fabsf(t-48)*5)+1.14f*expf(-fabsf(t-54.7f)*4);
 Transform ship=tr;tr={};if(t<51)world();tr=ship;vessel();
 if(t>=38){
 float u=S(38,42.5,t);
 V start=keel(.763f,1,1);start.z=-.07f;
 float scale=.423f;
 tr={ship.at(start),ship.vec(Z)*scale,ship.vec(Y)*scale,-ship.vec(X)*scale};knight();
 }
 
}

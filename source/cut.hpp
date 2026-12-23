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
 }else if(t<64){
 // The camera tracks along one axis, never panning across the ship.
 // The engine, rail, and beak advance together at constant scale.
 constexpr float pitch=.292f,lens=1.48f,z=22.6f;
 const float sec=t-48.f;
 const V ahead=rot(X,pitch),up=rot(Y,pitch);
 const float q=sec<2.f ? sec*sec*.25f : sec-1.f;
 const float travelled=5.66f*q;
 const float frameX=-.465f+.058f*q+.058f*(S(50,55,t)-S(55,62,t));
 const float frameY=-.057f+tanf(pitch)*frameX;
 tr={ahead*travelled,ahead,up,Z};
 V focus=tr.o-V{frameX,frameY,0}*(z/lens);
 camera(focus+Z*z,focus,lens);
 if(t<51){
 h.sun={.56f-focus.x*.058f,.24f-focus.y*.058f,1.16f,0};
 }else if(t<54.7){
 h.sun={.56f-focus.x*.058f,.24f-focus.y*.058f,.8f,0};
 }else{
 float flight=t-54.7f;
 float span=.632f+1.86f*powf(1.f-flight/9.3f,2.44f);
 float left=-.286f-.039f*flight;
 canopy(t,left,-.052f+tanf(pitch)*left-.115f*span,span,.235f-.133f*S(54.7,64,t));
 h.sun={.84f,.24f,0,0};
 }
 }else{
 // The music drops out. From far behind, the branch and camera stay
 // still. The ship recedes on one 3D course toward a vanishing point.
 constexpr float z=136.f,lens=1.48f,beaconX=.813f,slope=.292f;
 constexpr float bias=.009f;
 float dt=t-64.f;
 camera(Z*z,O,lens);
 V axis=unit(V{beaconX,beaconX*slope+bias,-lens});
 V right=unit(cross(axis,Y)),up=cross(right,axis);
 const float start=-.469f;
 V center=V{start,bias+slope*start,0}*(z/lens);
 tr={center+axis*(dt*6.4f)-up*.35f,axis,up,right};
 canopy(t,-.808f,-.232f,.305f,.096f);
 float beat=S(65.02f,66.4f,t)*S(69.07f,66.42f,t);
 h.sun={beaconX,bias+beaconX*slope,0,.105f+.69f*beat};
 }
 h.fx.y=.76*expf(-fabsf(t-48)*5)+.14f*expf(-fabsf(t-54.7f)*3);
 h.fx.z=tr.o.x;h.fx.w=tr.o.y;
 Transform ship=tr;tr={};if(t<51){
 size_t begin=model.size();
 world();
 if(t<25.3||t>=50.1) for(size_t i=begin;i<model.size();i++) model[i].n*=3;
 }
 tr=ship;vessel();if(t>=28&&t<31)weave();
 if(t>=38){
 V start=keel(.763f,1,1);start.z=-.07f;
 float scale=.423f;
 tr={ship.at(start),ship.vec(Z)*scale,ship.vec(Y)*scale,-ship.vec(X)*scale};knight();
 }

}

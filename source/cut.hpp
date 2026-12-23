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
 }else if(t<sideCut){
 float u=S(43,sideCut,t);
 camera(V{-10.61f+.83f*u,1.54f-.94f*u,3.31f-u*.47f},V{-5,.37f-.48f*u,0},1.52);
 }else if(t<64){
 constexpr float pitch=launchAngle,lens=1.48f,z=23.2f;
 const float sec=max(0.f,t-release);
 // Witness the lift from a stationary camera. From ignition onward
 // the Vessel and tracking camera both advance along the rails.
 const float q=sec<.96f ? sec*sec/1.92f : sec-.48f;
 // Let the ship pull ahead on the slipway before the dolly catches up.
 const float advance=.031f*q+.092f*S(0,1.22f,sec);
 const Transform ready=cradlePose(release);
 tr=cradlePose(t);
 tr.o+=ready.x*(7.28f*q);
 V focus=ready.o-V{-.23f,-.049f,0}*(z/lens);
 focus+=ready.x*(7.28f*q-advance*z/(lens*ready.x.x));
 camera(focus+Z*z,focus,lens);
 if(t<54.7){
 h.sun={.63f-focus.x*.023f,.343f-focus.y*.023f,1.09f,0};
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
 h.fx.y=.41*expf(-fabsf(t-48.15f)*5)+.14f*expf(-fabsf(t-54.7f)*3);
 h.fx.z=tr.o.x;h.fx.w=tr.o.y;
 Transform ship=tr;tr={};if(t<52){
 size_t begin=model.size();
 world();
 if(t<25.3||t>=49.34) for(size_t i=begin;i<model.size();i++) model[i].n*=3;
 }
 slipway(t);
 tr=ship;vessel();if(t>=28&&t<31)weave();
 if(t>=38){
 V start=keel(.763f,1,1);start.z=-.07f;
 float scale=.423f;
 tr={ship.at(start),ship.vec(Z)*scale,ship.vec(Y)*scale,-ship.vec(X)*scale};knight();
 }

}

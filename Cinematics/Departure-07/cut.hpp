void scene(float t){
 T=t;seed=218;model.clear();tr={};h={};h.time={t,1.45f,float(W),S(0,1.3,t)*S(71.95,69.7,t)};h.sun=Q{.38,.24,.76,0};h.engine={0,0,0,0};
 if(t<12){prologue();return;}
 if(t<28){
   loomCamera(t);
   if(t>=21.75&&filmTime>=35.125f){
      // The ferrying knot is travelling alongside the turn of the hull as
      // each coloured course widens to meet the next. Move with its front.
      float q=S(35.125f,39.85f,filmTime);
      float u=.128f+.729f*shipyard::plankFront(t,6);
      V target=keel(u,.43f,1,.027f);
      V eye=target+V{1.65f-2.73f*q,.89f-2.06f*q,3.196f+1.41f*q};
      camera(eye,target,1.274f+.142f*q,.046f-.093f*q);
      h.planet={length(eye-target),1.32f,.034f,-1};
   }
   weave();if(t<21.75)return;
 }
 if(t<38){
   if(filmTime>=39.85f&&filmTime<42.21f){
      // We see the stone courses for the first time at human scale.
      float q=S(39.85f,42.21f,filmTime);
      V focus=keel(.285f+.163f*q,.763f,1,.35f)+Y*.39f*(1-q);
      V eye=focus+V{-2.85f+2.47f*q,1.35f-.92f*q,4.7f-.91f*q};
      camera(eye,focus,1.44f,.14f-.17f*q);
      h.planet={length(eye-focus),1.4f,0,-1};
   }else if(filmTime>=42.21f&&filmTime<45.72f){
      // The Forge slides into the stern and seals against the rim.
      float q=S(42.21f,45.72f,filmTime);
      V focus=V{-5.84f-1.42f*(1-S(42.09f,44.10f,filmTime)),.34f+q*.19f,0};
      V eye=focus+V{-1.27f-3.11f*q,-.56f+2.03f*q,4.84f-.964f*q};
      camera(eye,focus,1.37f+.35f*q,-.088f+.125f*q);
      h.planet={length(eye-focus)-.58f,1.33f,.092f*q,-1};
   }else if(filmTime>=45.72f){
      float q=S(45.72f,50.f,filmTime);
      camera(V{mixv(-3.08f,-7.64f,q),mixv(2.46f,4.85f,q),mixv(15.63f,15.11f,q)},V{0,.68f+.31f*q,0},1.567f,.026f*(1-q));
   }
   h.sun={.56,.24,.58,0};
 }else if(t<43){
   float f=S(38.f,43.f,t);
   camera(V{1.57f+.436f*f,1.75f+.289f*f,1.62f-.397f*f},V{4.62f,1.999f+.249f*f,-.02f},1.28f);
   h.sun=screen(h.eye+V{1.37f,.441f,-.115f},0);
   h.sun.w=S(38.f,39.25f,t)*(.92f+.68f*S(39.64f,40.31f,t)*S(41.62f,40.31f,t));
 }else if(t<sideCut){
 float u=S(43,sideCut,t);
 camera(V{-10.61f+.83f*u,1.54f-.94f*u,3.31f-u*.47f},V{-5,.37f-.48f*u,0},1.52);
 }else if(t<64){
 constexpr float lens=1.48f,z=23.2f;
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
 homeInProfile();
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
 h.fx.y+=.41*expf(-fabsf(t-48.15f)*5)+.14f*expf(-fabsf(t-54.7f)*3);
 h.fx.z=tr.o.x;h.fx.w=tr.o.y;
 Transform ship=tr;tr={};if(t<52){
 size_t begin=model.size();
 world();
 if(t<25.3||t>=49.34) for(size_t i=begin;i<model.size();i++) model[i].n*=3;
 }
 slipway(t);
 tr=ship;vessel();if(t>=28&&t<31)weave();
 if(filmTime>=46.f){
 V start=keel(.763f,1,1)+Y*.165f;start.z=-.07f;
 float scale=.423f;
 // An answering thread resolves at the station as the camera rounds the bow.
 float board=S(46.f,47.45f,filmTime);
 if(board<1){
   seed=505;
   for(int j=0;j<59;j++){
     float phase=tau*j/59+3.4f*board;
     V rim=V{cosf(phase),0,sinf(phase)};
     float f=fmodf(rnd()+filmTime*.91f,1.f);
     V glow=start+rim*(.29f+rnd()*.36f)*(1.f-.74f*f)+Y*1.75f*f;
     float r=.015f*sinf(f*PI)*sinf(board*PI);
     if(r>.0004f)line(glow,glow+Y*.079f,r,light(V{.89f,2.43f,1.92f}));
   }
 }
 if(board<.024f)return;

 tr={ship.at(start),ship.vec(Z)*scale,ship.vec(Y)*scale,-ship.vec(X)*scale};
 size_t first=model.size();
 consoleStand();knight();
 if(board<1){
   // Resolve from bottom to top along a band of light, so the boots and
   // the helm do not change proportion in the materialisation.
   float lineY=start.y-.3f+board*1.69f;
   size_t keep=first;
   for(size_t i=first;i<model.size();i+=3){
     float height=(model[i].p.y+model[i+1].p.y+model[i+2].p.y)/3;
     if(height>lineY)continue;
     for(int k=0;k<3;k++){
       Pt p=model[i+k];if(lineY-height<.057f)p.c=light(V{1.6,3.31,2.04});
       model[keep++]=p;
     }
   }
   model.resize(keep);
 }
 }

}

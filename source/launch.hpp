#include "engine.hpp"
// 55 to 81 seconds. Set up each camera in the same coordinate frame
// as the object it photographs.
void localCamera(Transform frame,V eye,V at,float f,float roll=0){
 camera(frame.at(eye),frame.at(at),f,roll);
}
Transform deckHero(){
 V p=keel(.763f,1,1);p.z=-.07f;
 return {p,Z*.423f,Y*.423f,-X*.423f};
}
void launchSequence(float t){
 launchTime=t;
 if(t>=78.13f){
  // Match the exterior to the white flash. Preserve the approved path.
  launchTime=-1;scene(t-30.f);
  float burst=S(78.58f,78.13f,t);
  h.fx.y+=burst*.34f;
  h.engine.z+=1.68f*burst;
  return;
 }
 if(t>=74.46f && t<77.25f){
  scene(t-30.f);
  consoleStand();
  tr=cradlePose(t-30.f);races(t);
  return;
 }
 T=41.5f+.072f*(t-55.f);seed=218;model.clear();tr={};h={};
 h.time={T,1.45f,float(W),1};
 h.sun={.53f,.21f,.78f,0};
 Transform hero=deckHero();
 if(t<58.f){
  float f=S(55,58,t);
  localCamera(hero,V{2.71f-.46f*f,2.26f,1.98f-1.87f*f},V{.03f,1.93f,.42f},1.53f);
  h.sun={.59,.228,1.1f,0};
  h.planet={dot(h.f,hero.at(V{0,2,0})-h.eye),1.31f,0,-1};
 }else if(t<60.54f){
  float f=S(58.03,60,t);
  localCamera(hero,V{2.12f-.12f*f,1.65f,-1.12f-.19f*f},V{.52f,1.19f-.096f*f,-.66f+.202f*f},1.465f,.030f);
  h.planet={dot(h.f,hero.at(leverTop())-h.eye)-.03f,2.03f,.1f+.6f*S(59.85,60.22,t),-1};
 }else if(t<63.33f){
  lockworks(t);return;
 }else if(t<66.66f){
  float f=S(63.33f,66.79f,t),u=.791f-.71f*f;
  V guide=keel(u,.413f,1,.18f);
  V eye=guide+V{1.06f+.93f*f,-.48f-1.32f*f,2.45f+1.51f*f};
  camera(eye,guide-X*.67f,1.44f,-.12f+.16f*f);
  h.planet={length(eye-guide),1.58f,.18f,-1};
 }else if(t<70.54f){
  float f=S(66.66f,70.73f,t);
  V eye=V{-10.1f+.82f*f,1.58f-1.62f*f,4.98f-4.38f*f};
  V target=V{-5.86f,.35f,.05f};
  camera(eye,target,1.69f+.24f*f,.18f-.28f*f);
  h.planet={length(eye-target),1.8f,.25f*f,-1};
  h.sun={.65f,.251f,.89f,0};
 }else if(t<72.21f){
  float f=S(70.54,72.66,t);
  localCamera(hero,V{1.41f-.62f*f,2.21f-.18f*f,-2.17f+.52f*f},V{.02f,1.98f,0},2.18f,-.044f);
  h.sun={-.64,.19,.73,0};
  h.planet={1.f-.30f*f,1.6f,.18f+.56f*f,-1};
 }else if(t<74.46f){
  float f=S(72.12,74.72,t);
  V eye=V{-9.18f-1.96f*f,-4.24f+2.86f*f,7.29f+3.15f*f};
  camera(eye,V{-1.33f,-.53f+.41f*f,0},1.34f,.078f-.064f*f);
  h.planet={length(eye),1.2f,.1f,-1};h.sun={.57f,.17f,1.12f,0};
 }else{
  float f=S(77.24,78.36,t),burst=S(77.93,78.17,t);
  V hub={-6.f,.35f,0};
  V eye=hub+V{-2.76f-.44f*f,.24f+burst*.041f*cosf(t*112),1.86f-1.22f*f};
  camera(eye,hub,1.68f+.37f*f,-.23f+.221f*f);
  h.planet={length(eye-hub),1.76f,.1f+1.35f*burst,-1};
  h.fx.y=.034f+.43f*burst;
 }
 world();slipway(t>=72.21f?t-30.f:T);
 vessel();
 if(t>=63.33f&&t<74.46f)conduit(t);
 if(t>=66.66f)races(t);
 tr=hero;consoleStand();knight();tr={};
 motes(t,.27f,82,amber*1.9f,.004f);
}

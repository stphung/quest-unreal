// The clock, beam, cradle and course remain in the same frame as cut 06.
#include "geometry.hpp"
#include "workshop.hpp"
#include "controls.hpp"
#include "effects.hpp"
#include "hero.hpp"
#include "haven.hpp"
#include "forge.hpp"
#include "ship.hpp"
#include "bough.hpp"
#include "weave.hpp"
#include "../Departure-06/source/lift.hpp"
#include "cut.hpp"
#include "launch.hpp"
#include "timeline.hpp"

struct LightSet {
 V origin, incident;
 float span;
};
LightSet lighting(float t){
 if(t<18) return {Y*1.42f, V{.86f,.89f,-.82f},4.8f};
 if(t<35) return {O,V{.6f,.9f,.36f},10.f};
 if(t>=42.21f && t<45.72f)return {V{-6.54f,.65f,0},V{-1,.7f,.34f},3.77f};
 if(t<50) return {O,V{.51f,1.f,.39f},10.7f};
 if(t<60.54f || (t>=70.54f && t<72.21f)){
   auto deck=deckHero();
   V viewSide=t<55?-X:X;
   return {deck.at(Y*1.49f),deck.vec(viewSide*.65f+Y*.84f-Z*.69f),1.47f};
 }
 if(t<63.33f)return {O,V{-.6f,.9f,.54f},3.48f};
 if(t<66.66f)return {h.eye+h.f*h.planet.x,V{-.6f,.45f,.73f},4.f};
 if(t<70.54f || (t>=77.25f && t<78.14f))
     return {V{-5.62f,.32f,0},V{-1,.7f,-.63f},2.5f};
 return {h.hub+h.ax*5.8f,t<84.7f?V{.75f,.83f,-.29f}:V{.48f,.70f,.52f},10.4f};
}
void stage(float t,float jitterX=0,float jitterY=0){
 filmFrame(t);
 h.hub=V{-6.02f,.35f,0};h.ax=X;
 if(t>=74.46f && t<77.25f){
  auto p=cradlePose(t-30);h.hub=p.at(h.hub);h.ax=p.x;
 }else if(t>=78.13f){
  h.ax=-unit(tr.z);
  h.hub=h.eye+(h.f*h.time.y+h.r*h.engine.x+h.u*h.engine.y)/h.engine.w;
 }
 LightSet k=lighting(t); h.key=unit(k.incident);h.centre=k.origin;
 h.sx=unit(cross(Y,h.key));h.sy=cross(h.key,h.sx);
 // radius, depth range, spatial sample offsets
 h.shadow={k.span,4*k.span,jitterX,jitterY};
 float focus=0,iris=0;
 if(h.planet.w<0){focus=h.planet.x;iris=h.planet.y;}
 else if(t<18){focus=dot(Y*1.69f-h.eye,h.f);iris=.24f;}
 else if(t>=35 && t<50){focus=length(h.eye);iris=.36f;}
 else if(t>=50 && t<55){focus=dot(deckHero().at(Y*2)-h.eye,h.f);iris=.65f;}
 else if(t>=74.46 && t<81){focus=h.engine.w>0?h.time.y/h.engine.w:23;iris=.37f;}
 h.lens={t,focus,iris,0};
 // Exposure at each lighting setup, secondary bounce from the Forge
 h.source={t<18?1.05f:1.f,t>=50 && t<60.54f?1.f:0.f, S(66.67,70.4,t)+3.6f*S(77.81,78.19,t),0};
 h.flash={S(77.83f,78.14f,t)*S(78.74f,78.14f,t),0,0,0};
 if(t>=78.13f){
   // Project two points on the actual flight path. Unlike a guessed angle,
   // this also follows the vanishing point in the wide shot.
   Q end=screen(jetCentre,1);
   simd_float2 ray=simd_float2{h.engine.x-end.x,h.engine.y-end.y};
   h.flash.y=length(ray)*4;
   h.flash.zw=normalize(ray);
 }
}

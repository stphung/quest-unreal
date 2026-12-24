// Exercise the live stage rather than a second approximation to the path.
// Preserve the cut 06 release and home-travel regression checks.
#include "stage.hpp"
#include <cassert>
#include "hero_check.hpp"
using P=simd_float2;
P xy(Q v){ return P{v.x,v.y}; }
int main(){
 W=1920;H=960;
 static_assert(shipyard::courses*2==28);
 if(!checkRowan())return 2;
 // The after pin stops rising before the bow tips. The ship is still
 // level after the initial rise, then locked to the rails at ignition.
 V pin=V{pivotX,bed,0};
 Transform level=cradlePose(46.12f), locked=cradlePose(47.78f);
 assert(length(level.x-X)<1e-6f && level.o.y>1.2f);
 assert(length(locked.at(pin)-cradlePose(46.55f).at(pin))<1e-5f);
 assert(length(locked.x-rot(X,launchAngle))<1e-5f);
 assert(length(locked.o-cradlePose(release).o)<1e-5f);
 // The first four frames of ignition are looking into the nozzle.
 // Check the side camera starting at the flash cut, then the wide shot.
 for(auto range:{pair<int,int>{78,94},pair<int,int>{94,102}}){
 const int startFrame=range.first*24+(range.first==78?4:0);
 P prev{},first{},end{};
 float worst=0, speed=1e6, bowSpeed=1e6, lastBowX=0, miss=0, wakeError=0;
 int samples=0;
 Q firstHome{};
 V firstEye{};
 P previousHome{};
 float depth=0,homeTravel=0,maxSideSlip=0;
 int profiles=0;
 for(int i=startFrame;i<range.second*24;i++){
 stage(i/24.f);
 // The hero is local to the deck. Its forward direction is the ship axis.
 V axis=-unit(tr.z);
 P engine=xy(h.engine);
 V nozzle=h.eye+(h.f*h.time.y+h.u*engine.y+h.r*engine.x)/h.engine.w;
 P bow=xy(screen(nozzle+axis*12.f,1)),fore=simd::normalize(bow-engine);
 assert(dot(fore,simd_float2{h.flash.z,h.flash.w})>.99999f && h.flash.y>0);
 if(i>=2033&&i<2256){
   // Home and the Vessel live at different, fixed depths in profile.
   // Test camera travel and the actual projected centre vs the wake.
   if(!profiles){
     firstHome=h.planet; firstEye=h.eye; depth=h.engine.w;
   }else{
     assert(abs(h.engine.w-depth)<1.e-6f);
     assert(abs(h.planet.z-firstHome.z)<1.e-6f && h.planet.w==firstHome.w);
     assert(abs(h.eye.z-firstEye.z)<1.e-6f && abs(axis.z)<1.e-6f);
     assert(simd::dot(previousHome-xy(h.planet),fore)>0);
     P back=xy(firstHome)-xy(h.planet);
     maxSideSlip=max(maxSideSlip,abs(back.x*fore.y-back.y*fore.x)*960.f);
     homeTravel=simd::dot(back,fore)*960.f;
   }
   previousHome=xy(h.planet);
   ++profiles;
 }
 if(i>=startFrame){
   // Derive the plume direction from points on the rendered core and
   // the first opposed pair, separately from the projected ship heading.
   for(V point:{jetCentre,(jetPair[0]+jetPair[1])*.5f}){
     P jet=engine-xy(screen(point,1));
     assert(simd::length(jet)>0);
     float deviation=abs(atan2f(jet.y*fore.x-jet.x*fore.y,simd::dot(jet,fore)))*180.f/PI;
     wakeError=max(wakeError,deviation);
     samples++;
   }
 }
 if(range.first==94)miss=max(miss,simd::length(fore-simd::normalize(xy(h.sun)-engine)));
 if(i!=startFrame){
 P dp=engine-prev;P move=simd::normalize(dp);
 speed=min(speed,simd::dot(dp,fore)*960.f);
 bowSpeed=min(bowSpeed,(bow.x-lastBowX)*960.f);
 worst=max(worst,abs(atan2f(move.y*fore.x-move.x*fore.y,simd::dot(move,fore)))*180.f/PI);
 }else first=engine;
 if(i>=80*24 && i<=85*24 && i%24==0)
 printf("At %ds engine (%.2f, %.2f) in output pixels\n",i/24,960*(1+engine.x),480-960*engine.y);
 end=prev=engine;lastBowX=bow.x;
 }
 printf("%d-%ds: min engine advance %.3f, min bow advance %.3f px/frame; worst deviation %.3f degrees; heading residual %.6f\n",range.first,range.second,speed,bowSpeed,worst,miss);
 printf("Core and ribbon direction: %d samples, worst deviation %.4f degrees\n",samples,wakeError);
 if(range.first==78){
   printf("%d profile frames: %.1f px of home travel, %.4f px cross-track drift\n",profiles,homeTravel,maxSideSlip);
   assert(profiles==223 && homeTravel>0 && maxSideSlip<.02f);
 }
 fflush(stdout);
 if(wakeError>.05||speed<=0||bowSpeed<=0||worst>.15||miss>.0001)return 1;
 }
 return 0;
}

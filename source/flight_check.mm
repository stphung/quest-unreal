// CPU projection test for the revised flight. Uses the same geometry as the render.
#define main applicationMain
#include "film.mm"
#undef main
#include <cassert>
using P=simd_float2;
P xy(Q v){ return P{v.x,v.y}; }
int main(){
 W=2880;H=1440;
 for(auto range:{pair<int,int>{63,76},pair<int,int>{76,84}}){
 P prev{},first{},end{};
 float worst=0, speed=1e6, bowSpeed=1e6, lastBowX=0, miss=0;
 for(int i=range.first*24;i<range.second*24;i++){
 scene(i/24.f-12);
 // The hero is local to the deck. Its forward direction is the ship axis.
 V axis=-unit(tr.z);
 P engine=xy(h.engine);
 V nozzle=h.eye+(h.f*h.time.y+h.u*engine.y+h.r*engine.x)/h.engine.w;
 P bow=xy(screen(nozzle+axis*12.f,1)),fore=simd::normalize(bow-engine);
 if(range.first==76)miss=max(miss,simd::length(fore-simd::normalize(xy(h.sun)-engine)));
 if(i!=range.first*24){
 P dp=engine-prev;P move=simd::normalize(dp);
 speed=min(speed,simd::dot(dp,fore)*960.f);
 bowSpeed=min(bowSpeed,(bow.x-lastBowX)*960.f);
 worst=max(worst,abs(atan2f(move.y*fore.x-move.x*fore.y,simd::dot(move,fore)))*180.f/PI);
 }else first=engine;
 if(i==65*24||i==66*24||i==67*24)
 printf("At %ds engine (%.2f, %.2f) in output pixels\n",i/24,960*(1+engine.x),480-960*engine.y);
 end=prev=engine;lastBowX=bow.x;
 }
 printf("%d-%ds: min engine advance %.3f, min bow advance %.3f px/frame; worst deviation %.3f degrees; heading residual %.6f\n",range.first,range.second,speed,bowSpeed,worst,miss);
 fflush(stdout);
 if(speed<=0||bowSpeed<=0||worst>.15||miss>.0001)return 1;
 }
 return 0;
}

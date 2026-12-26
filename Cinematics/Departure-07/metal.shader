// Metal's names for the shared shaders, and the programs that metal.mm runs.
#include <metal_stdlib>
using namespace metal;
typedef float3 V;
typedef float2 P;
typedef float4 Q;
struct U {
 V eye,r,u,f;
 Q time,sun,planet,engine,fx;
 V key,sx,sy,centre;
 Q shadow,lens,source,flash;
 V hub,ax;
};
struct Pt {V p,n,c; Q surface;};
struct Out{ Q pos [[position]]; V p,n,c; Q surface; };
constexpr sampler linearS(coord::normalized,address::clamp_to_edge,filter::linear);
constexpr sampler shadowS(coord::normalized,address::clamp_to_edge,filter::linear,compare_func::less_equal);
#define CONSTANT constant
#define FRAME constant U &h
#define fill2(a) P(a)
#define fill3(a) V(a)
#define PICTURE texture2d<float>
#define PIXELS texture2d<float,access::read>
#define CANVAS texture2d<float,access::write>
#define LAYERS texture2d<float,access::read_write>
#define SCREEN CANVAS
#define DEPTH depth2d<float,access::read>
#define SHADOW_MAP depth2d<float>
#define READ(from,at) from.read(at)
#define WRITE(to,value,at) to.write(value,at)
#define TAP(from,at) from.sample(linearS,at)
#define SHADED(from,at,depth) from.sample_compare(shadowS,at,depth)
#include "common.shader"
#include "sky.shader"
#include "surface.shader"
#include "optics.shader"
#define SCENE FRAME [[buffer(1)]]
#define POINTS device const Pt *points [[buffer(0)]]
#define PIXEL uint2 id [[thread_position_in_grid]]
vertex Q occlude(uint id [[vertex_id]],SCENE,POINTS){return shadowPoint(points[id],h);}
vertex Q flat(uint id [[vertex_id]]){return corner(id);}
vertex Out vert(uint id [[vertex_id]],SCENE,POINTS){Pt a=points[id];return {screenPoint(a,h),a.p,a.n,a.c,a.surface};}
fragment Q sky(Q pos [[position]],SCENE){return skyAt(pos,h);}
fragment Q paint(Out v [[stage_in]],SHADOW_MAP shadow [[texture(0)]],SCENE){return paintAt(v,shadow,h);}
kernel void shine(PIXELS im [[texture(0)]],CANVAS target [[texture(1)]],PIXEL){shineAt(im,target,id);}
kernel void finish(PICTURE im [[texture(0)]],PICTURE bright [[texture(1)]],CANVAS result [[texture(2)]],DEPTH z [[texture(3)]],SCENE,PIXEL){finishAt(im,bright,result,z,h,id);}
kernel void accumulate(PIXELS lit [[texture(2)]],LAYERS output [[texture(4)]],SCENE,PIXEL){accumulateAt(lit,output,h,id);}
kernel void grade(PIXELS im [[texture(4)]],SCREEN result [[texture(5)]],PICTURE subtitle [[texture(6)]],SCENE,PIXEL){gradeAt(im,result,subtitle,h,id);}

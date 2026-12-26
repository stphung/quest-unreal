// Direct3D's names for the shared shaders, and the programs that direct3d.cpp runs.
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
struct Pt {V p;float p4;V n;float n4;V c;float c4;Q surface;};
struct Out{ Q pos:SV_Position; V p:P; V n:N; V c:C; Q surface:SURFACE; };
#define fract frac
#define mix lerp
#define dfdx ddx
#define dfdy ddy
#define noise value_noise
#define CONSTANT static const
#define FRAME U h
P fill2(float a){return P(a,a);}
V fill3(float a){return V(a,a,a);}
#define PICTURE Texture2D<float4>
#define PIXELS PICTURE
#define CANVAS RWTexture2D<float4>
#define LAYERS CANVAS
#define SCREEN RWTexture2D<unorm float4>
#define DEPTH Texture2D<float>
#define SHADOW_MAP DEPTH
#define READ(from,at) from[at]
#define WRITE(to,value,at) to[at]=value
#define TAP(from,at) from.SampleLevel(linearS,at,0)
#define SHADED(from,at,depth) from.SampleCmpLevelZero(shadowS,at,depth)
SamplerState linearS:register(s0);
SamplerComparisonState shadowS:register(s1);
#include "common.shader"
#include "sky.shader"
#include "surface.shader"
#include "optics.shader"
cbuffer Scene:register(b0){U scene;}
StructuredBuffer<Pt> points:register(t0);
DEPTH depths:register(t1);
PICTURE first:register(t2);
PICTURE second:register(t3);
CANVAS canvas:register(u0);
SCREEN picture:register(u1);
#define PIXEL uint3 id:SV_DispatchThreadID
Q occlude(uint id:SV_VertexID):SV_Position{return shadowPoint(points[id],scene);}
Q flat(uint id:SV_VertexID):SV_Position{return corner(id);}
Out vert(uint id:SV_VertexID){Pt a=points[id];Out v;v.pos=screenPoint(a,scene);v.p=a.p;v.n=a.n;v.c=a.c;v.surface=a.surface;return v;}
Q sky(Q pos:SV_Position):SV_Target{return skyAt(pos,scene);}
Q paint(Out v):SV_Target{return paintAt(v,depths,scene);}
[numthreads(16,16,1)] void shine(PIXEL){shineAt(first,canvas,id.xy);}
[numthreads(16,16,1)] void finish(PIXEL){finishAt(first,second,canvas,depths,scene,id.xy);}
[numthreads(16,16,1)] void accumulate(PIXEL){accumulateAt(first,canvas,scene,id.xy);}
[numthreads(16,16,1)] void grade(PIXEL){gradeAt(first,picture,second,scene,id.xy);}

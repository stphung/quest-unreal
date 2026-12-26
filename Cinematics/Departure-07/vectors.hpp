// Vectors of two, three and four floats, for Clang on any computer. The names,
// sizes and arithmetic are those of Apple's simd library, which the film began with.
#pragma once
#include <cmath>
using simd_float2=float __attribute__((ext_vector_type(2)));
using simd_float3=float __attribute__((ext_vector_type(3)));
using simd_float4=float __attribute__((ext_vector_type(4)));
static_assert(sizeof(simd_float2)==8 && sizeof(simd_float3)==16 && sizeof(simd_float4)==16);
namespace simd {
inline float sum(simd_float2 a){return a.x+a.y;}
inline float sum(simd_float3 a){return a.x+a.y+a.z;}
template<typename T> float dot(T a,T b){return sum(a*b);}
template<typename T> float length(T a){return sqrtf(dot(a,a));}
template<typename T> T normalize(T a){return a*(1.f/sqrtf(dot(a,a)));}
inline simd_float3 cross(simd_float3 a,simd_float3 b){return (a.zxy*b-a*b.zxy).zxy;}
inline simd_float3 max(simd_float3 a,simd_float3 b){return __builtin_elementwise_max(a,b);}
}

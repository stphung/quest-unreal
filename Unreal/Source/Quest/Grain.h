#pragma once

// Pairs of consecutive slices in T_Grain. Keep the order stable for other
// material graphs. The old Finish(RGB, ...) stays valid for film branches.
namespace Meadow
{
enum class Grain : unsigned char
{
    Steel, Gold, Leather, Linen, Wood, Stone, Fur, Mail, Skin,
    Count, Painted = 255
};

struct SurfaceProfile
{
    float RepeatCm, Roughness, Metal;
};
constexpr SurfaceProfile Profile(Grain Kind)
{
    switch (Kind)
    {
    case Grain::Steel:   return {38, .235f, .97f};
    case Grain::Gold:    return {18, .20f, .99f};
    case Grain::Leather: return {19, .51f, 0};
    case Grain::Linen:   return {14, .82f, 0};
    case Grain::Wood:    return {86, .64f, 0};
    case Grain::Stone:   return {96, .76f, 0};
    case Grain::Fur:     return {30, .84f, 0};
    case Grain::Mail:    return {14, .36f, .93f};
    case Grain::Skin:    return {12, .54f, 0};
    default:             return {0, .82f, 0};
    }
}
}

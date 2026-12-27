#pragma once

// Pairs of consecutive slices in T_Grain. Keep the order stable for other
// material graphs. The old Finish(RGB, ...) stays valid for film branches.
namespace Meadow
{
enum class Grain : unsigned char
{
    Steel, Gold, Leather, Linen, Wood, Stone, Fur, Mail, Skin,
    WornSteel, Iron, Bronze, Rawhide, Wool, Velvet, Bark,
    Brick, Rock, Ice, Crystal, Bone, Horn, Rune, Soil,
    Grass, Leaf, Needles, Snow, Water, Scales, Chitin, Feather,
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
    case Grain::Steel:      return {38, .287f, .95f};
    case Grain::Gold:       return {18, .20f, .99f};
    case Grain::Leather:    return {19, .51f, 0};
    case Grain::Linen:      return {14, .82f, 0};
    case Grain::Wood:       return {86, .64f, 0};
    case Grain::Stone:      return {46, .76f, 0};
    case Grain::Fur:        return {30, .84f, 0};
    case Grain::Mail:       return {14, .36f, .93f};
    case Grain::Skin:       return {12, .54f, 0};
    case Grain::WornSteel:  return {44, .39f, .94f};
    case Grain::Iron:       return {35, .48f, .88f};
    case Grain::Bronze:     return {25, .34f, .95f};
    case Grain::Rawhide:    return {27, .71f, 0};
    case Grain::Wool:       return {19, .87f, 0};
    case Grain::Velvet:     return {21, .76f, 0};
    case Grain::Bark:       return {118, .83f, 0};
    case Grain::Brick:      return {120, .82f, 0};
    case Grain::Rock:       return {178, .8f, 0};
    case Grain::Ice:        return {130, .23f, 0};
    case Grain::Crystal:    return {64, .16f, 0};
    case Grain::Bone:       return {18, .43f, 0};
    case Grain::Horn:       return {32, .33f, 0};
    case Grain::Rune:       return {42, .31f, 0};
    case Grain::Soil:       return {130, .87f, 0};
    case Grain::Grass:      return {68, .83f, 0};
    case Grain::Leaf:       return {13, .47f, 0};
    case Grain::Needles:    return {25, .62f, 0};
    case Grain::Snow:       return {75, .71f, 0};
    case Grain::Water:      return {129, .17f, 0};
    case Grain::Scales:     return {31, .31f, 0};
    case Grain::Chitin:     return {22, .29f, 0};
    case Grain::Feather:    return {24, .63f, 0};
    default:                return {0, .82f, 0};
    }
}
}

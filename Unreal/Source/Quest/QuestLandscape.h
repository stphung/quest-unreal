#pragma once

#include "MeadowMesh.h"

namespace Meadow::Country
{
// In a procession, the figure can turn its head independently of its robes.
struct Watcher
{
    Mesh Hood{false};
    V Neck, Wick;
    double Scale;
};

// These parts normally share the same mesh as the masonry. Keep them
// separate only if a scene wants to move them.
struct MovingParts
{
    TArray<Watcher> Row;
    TArray<Mesh> Stones;
    Mesh Glow{false};
    V Source = V::ZeroVector;
};

struct Oscillation
{
    static constexpr int Count = 43;
    static constexpr double Step = 31., Across = 637.;
    static double Height(double Y) { return 189. - 71. * cos(UE_DOUBLE_PI * Y / (Count * Step)); }
};

// A painted landscape is built once per visit and moves in the existing
// near, far, floating and additive light passes during travel.
bool Build(Mesh &Ground, Mesh &Vista, Mesh &Dust, Mesh &Mist, int Zone, int Subzone, MovingParts *Moving = nullptr);
} // namespace Meadow::Country

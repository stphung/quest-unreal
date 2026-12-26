#pragma once

#include "MeadowMesh.h"

// What Zones 15 to 17 are made of: cut crystal, slabs of mirror, earth that
// floats over its own image, and stairs that fold back on themselves. The road
// and the scene that opens this land build with the same pieces. They look best
// with the material M_Mirror, which gives back the sky of this land.
namespace Meadow::Terra
{
// One crystal with flat, uneven sides that ends in a point.
void Quartz(Mesh &M, V Foot, V Tip, double Wide, Finish Dye, int Seed);
// Crystals that grow out of one place, the tallest near the middle.
void Druse(Mesh &M, V Foot, double Size, Finish Dye, int Count, int Seed);
// A pointed slab of mirror that stands on the ground at zero. It is as wide as
// Half to each side along Y, and both faces look along X. Without its glass
// there is only the broken rim, for a scene that shows something in it.
void Slab(Mesh &M, double Half, double Tall, Finish Dye, int Seed, bool Glass = true);
inline double SlabHalf(double High) { return FMath::Min(1., (1. - High) * 3.4); }
// A piece of land that has come loose, with its broken root below and crystals
// on top. Its image hangs over it, upside down.
void Islet(Mesh &Earth, Mesh &Gems, V Middle, double Size, Finish Soil, Finish Dye, int Seed);
// One of two flights of stairs that wind through each other around the middle.
void FoldedStair(Mesh &Stone, Mesh &Gems, V Middle, double Size, int Side, Finish Soil, Finish Dye);
} // namespace Meadow::Terra

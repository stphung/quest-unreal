#pragma once

#include "Cinema.h"

// The Expanse of Zone 11 as a set: dusk without a sun of its own, the slow
// wheel of light in the sky and crystals that grow out of the ground.
namespace Cinema
{
// Sun is where the last light comes from, in degrees around the set. Wheel is
// how large the wheel of light is.
void ExpanseSky(Mesh &Dome, Mesh &Far, double Sun, double Wheel, int Seed);
// A group of crystals and the broken ground that they came through.
void Crystals(Mesh &Gems, Mesh &Stones, V Foot, double Size, FRandomStream &Pick);
} // namespace Cinema

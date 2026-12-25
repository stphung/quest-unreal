#pragma once
#include "Challenges.h"
#include "MeadowMesh.h"

namespace Hearth
{
// Orthographic pins in the same coordinate space as the engraved nameplates.
inline constexpr double Angle = 52.;
inline const Trials::P Plot[] = {{128, 450}, {291, 322}, {449, 227}, {449, 380}, {627, 227},
                                 {627, 380}, {794, 317}, {291, 594}, {449, 545}, {449, 697},
                                 {627, 545}, {627, 697}, {794, 604}, {957, 454}};
inline constexpr int Count = UE_ARRAY_COUNT(Plot);
// One room at the scale of the map, from its id, tier and index. The front
// faces -X. At seven and a half times this size, a door fits the hero.
void Structure(Meadow::Mesh &M, const Trials::View &Data);
} // namespace Hearth

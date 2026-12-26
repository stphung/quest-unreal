#pragma once

#include "MeadowMesh.h"

// The parts of the Soulforge. The page where gear is enhanced and the scene of
// its discovery show the same hall. The floor lies at Bottom, and the top of the
// anvil is at zero.
namespace Temper
{
inline constexpr double Bottom = -230.;
inline const FVector Pivot(0., 216., 97.); // The hammer turns on this axle.
void Hall(Meadow::Mesh &M, bool Burning = true);
// What burns behind the bars of one of the three arches.
FVector Arch(int I, double &Radius);
void Fire(Meadow::Mesh &M, int I);
void Anvil(Meadow::Mesh &M, bool Hot = true);
void Hammer(Meadow::Mesh &M);
void Axle(Meadow::Mesh &M);
// Where the hammer is when its handle is raised by so many degrees.
FTransform Raised(double Degrees);
} // namespace Temper

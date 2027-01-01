#pragma once

#include "MeadowMesh.h"

// The clinker-built boat that everyone fishes from at sea. It points to +X,
// floats with its waterline at zero and has a floor to stand on.
namespace Cinema
{
namespace Skiff
{
using Meadow::Finish;
using Meadow::Mesh;
using Meadow::V;

// How much larger than a rowing boat for two it is.
inline constexpr double Big = 1.26;
// Half its length, and where the soles stand.
inline constexpr double Long = 330. * Big, Floor = 9.;
double Beam(double X);
double Rail(double X);
// Half the room between the planks at a height.
double Breadth(double X, double Z);
// How far inside the hull a place is, in cm. Below zero is outside.
double Inside(V Local);
inline constexpr double ForeSeat = 172. * Big;
inline const V RodRest(ForeSeat, 44., 52.);
inline const V Lantern(296., -62., 192.);
void Build(Mesh &Wood, Mesh &Glow);
// The live storm decisions keep lamp and boat on one component.
void BuildEncounter(Mesh &Boat);
// The water that has come in. Level is its height over the floor in the middle,
// and Ahead and Over how much higher it stands per meter to the bow and to the left.
void Bilge(Mesh &M, double Level, double Ahead, double Over, double Clock);
} // namespace Skiff
} // namespace Cinema

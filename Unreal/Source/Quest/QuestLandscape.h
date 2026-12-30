#pragma once

#include "MeadowMesh.h"

namespace Meadow::Country
{
// A painted landscape is built once per visit and moves in the existing
// near, far, floating and additive light passes during travel.
bool Build(Mesh &Ground, Mesh &Vista, Mesh &Dust, Mesh &Mist, int Zone, int Subzone, DriftCue *Weather = nullptr);
// The same for a scene that looks every way. A land of the Loom gets its whole
// sky and what only its scene shows.
void BuildAround(Mesh &Ground, Mesh &Vista, Mesh &Dust, Mesh &Mist, int Zone, int Subzone);

// Positions of the luminous landmarks relative to the battle path.
inline const V FateKnot(1419., -26., 332.), NorthStar(2191., -59., 297.), OriginHalo(1375., -27., 334.);
inline const V NorthDial(72., 0., 0.);

// The same moving parts, centred on their pivots for a scene at the Loom.
void LoomShuttle(Mesh &Part, uint32 Thread);
void LoomWheel(Mesh &Part, uint32 Thread);
uint32 LoomSpindle(Mesh &Part, int Extractor);
} // namespace Meadow::Country

#pragma once

#include "MeadowMesh.h"

namespace Meadow::Country
{
// A painted landscape is built once per visit and moves in the existing
// near, far, floating and additive light passes during travel.
bool Build(Mesh &Ground, Mesh &Vista, Mesh &Dust, Mesh &Mist, int Zone, int Subzone);

// The same moving parts, centred on their pivots for a scene at the Loom.
void LoomShuttle(Mesh &Part, uint32 Thread);
void LoomWheel(Mesh &Part, uint32 Thread);
uint32 LoomSpindle(Mesh &Part, int Extractor);
} // namespace Meadow::Country

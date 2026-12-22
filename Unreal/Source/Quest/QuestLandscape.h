#pragma once

#include "MeadowMesh.h"

namespace Meadow::Country
{
// A painted landscape is built once per visit and moves in the existing
// near, far, floating and additive light passes during travel.
bool Build(Mesh &Ground, Mesh &Vista, Mesh &Dust, Mesh &Mist, int Zone, int Subzone);
} // namespace Meadow::Country

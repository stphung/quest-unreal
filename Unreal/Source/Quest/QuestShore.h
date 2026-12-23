#pragma once

#include "MeadowMesh.h"

namespace Meadow::Country
{
void FishingShore(Mesh &Ground, Mesh &Vista, Mesh &Dust, Mesh &Mist, int Zone, int Sub,
                  const FString &Destination);
void FishingSurface(Mesh &Water, const FString &Destination, double Time);
} // namespace Meadow::Country

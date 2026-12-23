#pragma once

#include "MeadowMesh.h"

namespace Meadow::Country
{
void FishingShore(Mesh &Ground, Mesh &Vista, Mesh &Dust, Mesh &Mist, int Zone, int Sub,
                  const FString &Destination);
void CrossShore(UProceduralMeshComponent *Part, const TArray<FProcMeshVertex> &Lights,
                double Shift, double Boundary, double Side);
void FishingSurface(Mesh &Water, const FString &Destination, double Time);
} // namespace Meadow::Country

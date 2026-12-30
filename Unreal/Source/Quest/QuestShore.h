#pragma once

#include "MeadowMesh.h"

namespace Meadow::Country
{
struct FishingGrid
{
    static constexpr int Foreground = 5, Columns = 109 + Foreground, Rows = 117;
    static V Point(int I, int J);
    static void Install(UProceduralMeshComponent *Ground, const FString &Spot);
};

void FishingShore(Mesh &Ground, Mesh &Vista, Mesh &Dust, Mesh &Mist, int Zone, int Sub,
                  const FString &Destination);
void TrailLanding(Mesh &Ground, Mesh &Mist, const FString &Spot);
void FishingSurface(Mesh &Water, const FString &Destination, double Time);
} // namespace Meadow::Country

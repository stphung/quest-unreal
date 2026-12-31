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

TArray<FVector4> CascadeSources();
DriftCue FishingShore(Mesh &Ground, Mesh &Vista, Mesh &Dust, Mesh &Mist, int Zone, int Sub,
                      const FString &Destination);
#if WITH_EDITOR
bool CheckCascade(int32 Slot, double Time, V Center, V Scale, FQuat Turn, FVector4 Lean);
#endif
void TrailLanding(Mesh &Ground, Mesh &Mist, const FString &Spot);
void FishingSurface(Mesh &Water, const FString &Destination, double Time);
} // namespace Meadow::Country

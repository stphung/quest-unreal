#pragma once

#include "Cinema.h"

class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class USkyLightComponent;
struct FPostProcessSettings;

// The lamps, paints and picture that a scene is seen by. The game and the preview
// in the editor use the same ones, so that both show the same place.
namespace Cinema
{
// Sun and sky, and the lights that fall on the hero alone.
struct Lights
{
    UDirectionalLightComponent *Key = nullptr, *Fill = nullptr, *Face = nullptr, *Rim = nullptr, *Bounce = nullptr;
    USkyLightComponent *Sky = nullptr;
    UExponentialHeightFogComponent *Air = nullptr;
};
Lights Hang(AActor &Stage);
// The hero's own lights keep these angles to the lens.
struct Angles
{
    FRotator Fill, Face, Rim, Bounce;
};
void Shine(const Mood &Mood, double Yaw, const Lights &Rig, const Angles &Home);
void Picture(FPostProcessSettings &Out);

UProceduralMeshComponent *Part(AActor &Stage, bool Shadow);
struct Props
{
    TArray<TObjectPtr<UProceduralMeshComponent>> &Parts;
    TArray<TObjectPtr<UPointLightComponent>> &Lamps;
    TArray<TObjectPtr<UMaterialInstanceDynamic>> &Coats;
    // Only the game has these two in play already.
    UMaterialInterface *Living = nullptr;
    UMaterialInstanceDynamic *Fire = nullptr;
};
// Everything stands around this place. Props must outlive the set.
Set Stock(AActor &Stage, const V &Middle, Props Kept);
} // namespace Cinema

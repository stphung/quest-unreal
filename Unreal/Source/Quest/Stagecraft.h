#pragma once

#include "Cinema.h"
#include "Breeze.h"

class UDirectionalLightComponent;
class USkeletalMesh;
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
// A figure that code poses, and the mesh of a creature with its material.
UPoseableMeshComponent *Rig(AActor &Stage);
FSoftObjectPath BodyPath(const Bestiary::Form &Form);
const TCHAR *Coating(const Bestiary::Form &Form);
bool Painted(const Bestiary::Form &Form); // Whether it wears the material that most creatures share.
struct Props
{
    TArray<TObjectPtr<UMeshComponent>> &Parts;
    TArray<TObjectPtr<UPointLightComponent>> &Lamps;
    TArray<TObjectPtr<UMaterialInstanceDynamic>> &Coats;
    // Only the game has these two in play already.
    UMaterialInterface *Living = nullptr;
    UMaterialInstanceDynamic *Fire = nullptr;
    Meadow::FSceneWind *Wind = nullptr;
};
// Everything stands around this place. Props must outlive the set.
Set Stock(AActor &Stage, const V &Middle, Props Kept);
} // namespace Cinema

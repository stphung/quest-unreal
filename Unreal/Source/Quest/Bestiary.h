#pragma once
#include "CoreMinimal.h"

class UPoseableMeshComponent;

namespace Bestiary
{
// Presentation distances in centimeters. Combat is resolved entirely in Quest.
enum class Casting : uint8
{
    Beam,
    Cinder,
    Wind,
    Prism,
    Lightning,
    Void,
    Thread,
    Origin
};
struct Form
{
    const TCHAR *Mesh = nullptr;
    double Front = 100;
    double Span = 127;
    double Lift = 0;
    Casting Cast = Casting::Beam;
};
Form Identify(const FString &Name, const FString &Family, bool Boss, int Zone);

#if !UE_BUILD_SHIPPING
bool Audit(UPoseableMeshComponent *Rig);
#endif
struct Cue
{
    double Clock, HurtTime, HitTime, Approach, Stride, Phase, Mark, Size;
    double Fall = -1.;
};
TArray<FVector> Feet(UPoseableMeshComponent *Rig);
double GuardHeight(UPoseableMeshComponent *Rig, const Form &Shape, double Scale);
// Return the actual point on the striking limb for the impact light.
FVector Animate(UPoseableMeshComponent *Rig, const Form &Shape, const Cue &Action);
} // namespace Bestiary

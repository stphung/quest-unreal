#pragma once
#include "CoreMinimal.h"

class UPoseableMeshComponent;

namespace Bestiary
{
// Presentation distances in centimeters. Combat is resolved entirely in Quest.
struct Form
{
    const TCHAR *Mesh = nullptr;
    double Front = 100;
    double Span = 127;
    double Lift = 0;
};
Form Identify(const FString &Name, const FString &Family, bool Boss, int Zone);

#if !UE_BUILD_SHIPPING
bool Audit(UPoseableMeshComponent *Rig);
#endif
struct Cue
{
    double Clock, HurtTime, HitTime, Approach, Stride, Phase, Mark, Size;
};
double GuardHeight(UPoseableMeshComponent *Rig, const Form &Shape, double Scale);
// Return the actual point on the striking limb for the impact light.
FVector Animate(UPoseableMeshComponent *Rig, const Form &Shape, const Cue &Action);
}

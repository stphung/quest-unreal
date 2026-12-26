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
// Lay a long swimmer along a curve. Path gives a place and a frame for each
// distance from the middle of the body, in the units of the world: X across, Y
// toward the tail and Z up through the crest. The head is at the negative end.
struct Swim
{
    double Size = 1., Clock = 0.;
    double Jaw = 0., Crest = 0., Gills = 0.; // Open, from zero to one.
    double Spread = 0., Beat = 1.;           // Fins held out or back, and their stroke.
    double Hang = 0.;                        // Barbs straight down instead of out to the sides.
    double Lids = 0.;                        // One with the eyes closed.
};
void Lay(UPoseableMeshComponent *Rig, TFunctionRef<FTransform(double)> Path, const Swim &How);
} // namespace Bestiary

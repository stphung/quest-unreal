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
// A spirit on a whirlwind, at any size, outside the ordinary fight. The first of
// each pair is its right side. Everything is in the units of its own body.
struct Whirl
{
    double Size = 1., Clock = 0.;
    FVector Foot = FVector::ZeroVector; // Where the wind it stands on ends.
    double Heading = 0.;                // Degrees. Zero faces +X.
    double Bow = 0., Turn = 0., Bank = 0.; // The chest forward, to the left and over, in degrees.
    double Nod = 0., Look = 0.;         // The head down and to the left.
    double Heave = 0.;                  // The chest lifted, in centimeters.
    double Spin = 1., Wide = 0.;        // How fast the wind turns, and how far the plumes stand out.
    FVector Hands[2] = {FVector::ZeroVector, FVector::ZeroVector}; // From where they rest: to its left, ahead and up.
    double Wrists[2] = {0., 0.};        // The palms up.
    double Claws[2] = {0., 0.};         // Closed at one, and open wide below zero.
};
void Loom(UPoseableMeshComponent *Rig, const Whirl &How);
} // namespace Bestiary

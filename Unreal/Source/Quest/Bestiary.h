#pragma once
#include "CoreMinimal.h"

class UPoseableMeshComponent;
class USkeletalMeshComponent;
class AActor;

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
bool Audit(USkeletalMeshComponent *Rig);
#endif
// What a mercenary of the Deep does with the hands. Strike and Toil take their beat from HurtTime.
enum class Deed : uint8
{
    Strike,
    Toil,
    Cheer,
    Haul,
    Weary
};
// What somebody feels, over whatever the hands do.
struct Feeling
{
    double Struck = -1; // Seconds since a blast reached them. It throws them back, and they brace against it.
    double Force = 1;   // Of that blast.
    double Shade = 0;   // 0 to 1: the free arm, or the shield, before the face.
    double Gaze = 0;    // -1 looks down, 1 looks far up.
    double Aside = 0;   // Degrees that the head turns.
    double Gust = 0;    // 0 to 1: wind in the face.
    double Jar = 0;     // Centimeters that the knees give.
    double Shuffle = 0; // 0 to 1: small steps, to turn on the spot.
    double Ready = 0;   // 0 to 1: on guard, in a fight and between two blows.
    int Kin = 0;        // How many of the same kind stand there already. The next one has a stance of their own.
};
// How far a blast has pushed them back by now. Whoever places them moves them by as much.
double Thrown(double Struck, double Force);
struct Cue
{
    double Clock, HurtTime, HitTime, Approach, Stride, Phase, Mark, Size;
    double Fall = -1.;
    Deed Hands = Deed::Strike;
    double Kneel = 0; // With Weary: 1 is down on one knee, for somebody who is hurt.
    double Worn = 1;  // With Weary: how much of it shows.
    double Idle = 0; // 0 to 1: nothing to do. Everybody finds something.
    Feeling Feels;
};
TArray<FVector> Feet(USkeletalMeshComponent *Rig);
double GuardHeight(USkeletalMeshComponent *Rig, const Form &Shape, double Scale);
// Sample the exposed guard at the hero's cue when a charge can cross the blade.
FVector GuardPoint(USkeletalMeshComponent *Rig, const Form &Shape, Cue Action, double UntilHit, bool Live, bool Short = false);
// Final world-space joint on the current mesh, after graph evaluation.
FTransform Joint(USkeletalMeshComponent *Rig, FName Name);
// The same for a thing in that hand that is not part of the model. It stands upright at `Grip` while the model rests.
FTransform Held(USkeletalMeshComponent *Rig, FName Hand, FName Grip);
USkeletalMeshComponent *CreateRig(AActor &Stage);
void ReleaseRig(USkeletalMeshComponent *Rig);
// Return the actual point on the striking limb for the impact light.
FVector Animate(USkeletalMeshComponent *Rig, const Form &Shape, const Cue &Action);
// The Origin film layers its own shot-specific controls on top of this pose.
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
    double Jaw = 0.;                    // Closed, and wide open at one.
    double Heave = 0.;                  // The chest lifted, in centimeters.
    double Spin = 1., Wide = 0.;        // How fast the wind turns, and how far the plumes stand out.
    FVector Hands[2] = {FVector::ZeroVector, FVector::ZeroVector}; // From where they rest: to its left, ahead and up.
    double Wrists[2] = {0., 0.};        // The palms up.
    double Claws[2] = {0., 0.};         // Closed at one, and open wide below zero.
};
void Loom(UPoseableMeshComponent *Rig, const Whirl &How);
} // namespace Bestiary

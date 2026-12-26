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
TArray<FVector> Feet(UPoseableMeshComponent *Rig);
double GuardHeight(UPoseableMeshComponent *Rig, const Form &Shape, double Scale);
// Where a bone is in the world after Animate. The component's own lookup keeps the skeleton of the mesh that it
// wore first. Once that mesh is unloaded, everybody who was promoted would have the head at the origin.
FTransform Joint(UPoseableMeshComponent *Rig, FName Name);
// The same for a thing in that hand that is not part of the model. It stands upright at `Grip` while the model rests.
FTransform Held(UPoseableMeshComponent *Rig, FName Hand, FName Grip);
// Return the actual point on the striking limb for the impact light.
FVector Animate(UPoseableMeshComponent *Rig, const Form &Shape, const Cue &Action);
} // namespace Bestiary

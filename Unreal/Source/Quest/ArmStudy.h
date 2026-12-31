#pragma once

#include "CoreMinimal.h"

namespace Meadow
{
struct Physique;

// Where a study puts both hands, about the foot of the rig like every target
// in Pose. Armed weights the weapon grip. The loadout decides if it needs two hands.
struct Reaching
{
    FVector Right = FVector::ZeroVector, Left = FVector::ZeroVector;
    FQuat RightWrist = FQuat::Identity, LeftWrist = FQuat::Identity;
    double Armed = 0.;
};

#if !UE_BUILD_SHIPPING
namespace ArmStudy
{
inline constexpr int Rate = 30, Frames = 345;
// The hands at one second of the exercise, for any body.
Reaching At(double Seconds, const Physique &Body, bool Spear);
} // namespace ArmStudy
#endif
} // namespace Meadow

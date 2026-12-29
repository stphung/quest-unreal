#pragma once
#include "TwoBoneIK.h"

namespace Meadow
{
struct LegPlacement
{
    FVector Knee, Ankle;
};

// The walk blends the two bind lengths toward a matched pair. Supply those
// lengths explicitly and keep a little bend so the knee tracks the pole at
// full extension. A loaded boot must stay on its mark even beyond reach.
inline LegPlacement PlaceLeg(const FVector &Hip, const FVector &Knee, const FVector &Ankle,
                             double Thigh, double Calf, const FVector &Forward, const FVector &Target, bool Plant)
{
    const FVector Delta = Target - Hip;
    const double Reach = FMath::Clamp(Delta.Size(), FMath::Abs(Thigh - Calf) + .01, Thigh + Calf - .01);
    const FVector Goal = Hip + Delta.GetSafeNormal(UE_DOUBLE_SMALL_NUMBER, FVector(0, 0, -1)) * Reach;
    LegPlacement Placed;
    AnimationCore::SolveTwoBoneIK(Hip, Knee, Ankle, Hip + Forward, Goal, Placed.Knee, Placed.Ankle,
                                  Thigh, Calf, false, 1., 1.);
    if (Plant)
        Placed.Ankle = Target;
    return Placed;
}
}

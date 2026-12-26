#pragma once

#include "CoreMinimal.h"

// What is heard at the end of the storm, in seconds of the scene.
namespace Cinema
{
struct StormsEndCues
{
    TArray<double> Bolts, Steps;
    double Rise, Slam, Beam, Thrown, Knee, Run, Parry, Fist, Heave, Leap, Hold, Cut, Stab, Break, Quiet, Beyond;
};
void StormsEndScore(TArray<int16> &Out, double Seconds, const StormsEndCues &Cue);
} // namespace Cinema

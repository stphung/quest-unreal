#pragma once

#include "CoreMinimal.h"

namespace Cinema
{
// Shared with the throw and the camera. Each pass ends with a beat of the reed.
struct LoomCues
{
    int Patterns;
    double Pull, Beat, Part, Land, End;
    int Passes;
    TArray<double> Feet;
    double Cross(double N) const { return Pull + (Beat - Pull) * N / Passes; }
};
void LoomScore(TArray<int16> &Out, const LoomCues &Cues);
} // namespace Cinema

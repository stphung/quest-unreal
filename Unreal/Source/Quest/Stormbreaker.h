#pragma once

#include "CoreMinimal.h"

// What is heard while Stormbreaker is made, in seconds of the film.
namespace Cinema
{
struct StormbreakerCues
{
    TArray<double> Steps, Bolts, Blows;
    double Touch, Wake, Strike, Seize, Laid, Lift, Raise, Rest;
};
void StormbreakerScore(TArray<int16> &Out, double Seconds, const StormbreakerCues &Cue);
} // namespace Cinema

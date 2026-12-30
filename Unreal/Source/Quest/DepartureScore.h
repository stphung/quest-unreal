#pragma once

#include "CoreMinimal.h"

// What is heard while the Vessel leaves. The times are those of its script.
namespace Cinema
{
struct Script;
struct DepartureCues
{
    TArray<double> Steps, Stones;
    double Unweave, Threads, Hull, Root, Seat, Signal, FirstPull, LastPull, Claws, Light, Iris, Lift, Launch, Answer, End;
};
// Comes in pieces. See Score::Stream.
void DepartureScore(const Script &Lines, double Seconds, const DepartureCues &Cue, TFunctionRef<bool(TArray<int16> &&)> Take);
} // namespace Cinema

#pragma once

#include "CoreMinimal.h"

// What is heard in the scenes of a prestige, in seconds of each scene.
namespace Cinema
{
struct PrestigeCues
{
    TArray<double> Steps;
    double Kneel, Lay, Pile, Night, Wake, Break, Take, Face, Dawn;
};
void FirstPrestigeScore(TArray<int16> &Out, double Seconds, const PrestigeCues &Cue);
// The few seconds of every later one. Each rank begins on another chord.
void NextPrestigeScore(TArray<int16> &Out, double Seconds, double Take, double Dawn, int Rank);
} // namespace Cinema

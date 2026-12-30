#pragma once

#include "Cinema.h"

// When each view of the Storm Leviathan's last fight begins, as it was written.
namespace Cinema::StormCues
{
// Yield is when the fight goes out of it, and Touch when the hand comes to rest.
constexpr double Close = 4.8, Below = 8.4, Listen = 11.55, Breach = 14.25, Under = 16.5, Fall = 18.5;
constexpr double Haul = 21., Yield = 24.3, Morning = 27.5, Touch = 30.3, Wide = 33.55, Rest = 38.4;
struct Tooth
{
    double At, Speed; // One tooth of the drum passing the pawl, and how fast.
};
void ScoreStorm(TArray<int16> &Out, const Script &Lines, TConstArrayView<double> Bolts, TConstArrayView<Tooth> Ratchet);
} // namespace Cinema::StormCues

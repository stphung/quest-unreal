#pragma once

#include "Cinema.h"

namespace Cinema::OriginCues
{
constexpr double Dodge = 5.8, Parry = 6.8, Duck = 7.8, Block = 9.5;
constexpr double Catch[] = {11.37, 11.75, 12.07, 12.83, 13.22, 13.84};
constexpr double Knee = 14.17, Pull = 19.38, Haul = 20.4, Stone = 20.7;
constexpr double Leap = 24.2, Blow = 25.2, Release = 26.66, Mask = 27.89, Rim = 29.5;
constexpr double Loose = 33.4, Rest = 36.;
// Boots are the seconds at which one lands in the sequence.
void ScoreFight(TArray<int16> &Out, const Script &Lines, TConstArrayView<double> Boots);
} // namespace Cinema::OriginCues

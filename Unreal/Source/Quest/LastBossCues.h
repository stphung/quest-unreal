#pragma once

#include "CoreMinimal.h"

namespace Cinema::OriginCues
{
constexpr double Parry = 2.9, Bind = 5.18, Skid = 5.97, BreakFree = 8.08;
constexpr double Blow = 11.4, Release = 13.25, Rim = 15.05, Stone = 15.65, Knee = 16.25, Split = 16.88;
constexpr double Rest = 26.5;
constexpr double Snap(int I) { return Blow + .17 + .29 * I; }
void ScoreFight(TArray<int16> &Out);
} // namespace Cinema::OriginCues

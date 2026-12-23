#pragma once
#include "Challenges.h"

namespace Expedition
{
FIntPoint Position(const Trials::View &Dungeon);
void Map(Trials::Board &B, const Trials::View &Dungeon, const FString &Xp, double TimeSinceEntry);
void Angler(Trials::Board &B);
void Ticker(Trials::Board &B);
void Landed(Trials::Board &B, const FString &Notice, double Age);
} // namespace Expedition

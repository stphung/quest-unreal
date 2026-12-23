#pragma once
#include "Challenges.h"

namespace Expedition
{
FIntPoint Position(const Trials::View &Dungeon);
void Map(Trials::Board &B, const Trials::View &Dungeon, const FString &Xp, double TimeSinceEntry);
void Angler(Trials::Board &B);
struct Scroll
{
    struct Entry
    {
        FString Text;
        double Origin;
    };
    TArray<Entry> Active;
    double Last = -1, From = 0, When = 0;
};
void Ticker(Trials::Board &B, Scroll &State);
void RoomNotice(Trials::Board &B, const FString &Message, double Age);
void Landed(Trials::Board &B, const FString &Notice, double Age);
} // namespace Expedition

#pragma once

#include "CoreMinimal.h"

namespace Meadow::Armory
{
// Occupied equipment slots use the same base names as the Rust snapshot.
// The coordinates also define the studio layout of the miniature sheet.
inline constexpr int Grid = 8;
inline constexpr const TCHAR *Models[][Grid] = {
    {TEXT("Sword"), TEXT("Axe"), TEXT("Mace"), TEXT("Dagger"), TEXT("Greatsword"), TEXT("Spear")},
    {TEXT("Leather Armor"), TEXT("Chain Mail"), TEXT("Plate Mail"), TEXT("Scale Mail"), TEXT("Asprika")},
    {TEXT("Cap"), TEXT("Helm"), TEXT("Crown"), TEXT("Coif")},
    {TEXT("Gloves"), TEXT("Gauntlets"), TEXT("Mitts"), TEXT("Handwraps")},
    {TEXT("Boots"), TEXT("Greaves"), TEXT("Shoes"), TEXT("Sabatons"), TEXT("Sleipnir")},
    {TEXT("Amulet"), TEXT("Pendant"), TEXT("Necklace"), TEXT("Talisman")},
    {TEXT("Ring"), TEXT("Band"), TEXT("Circle"), TEXT("Loop"), TEXT("Megingjord")}
};

inline int Column(int Slot, const FString &Model)
{
    if (Slot >= 0 && Slot < int(UE_ARRAY_COUNT(Models)))
        for (int I = 0; I < Grid && Models[Slot][I]; ++I)
            if (Model == Models[Slot][I])
                return I;
    return INDEX_NONE;
}

#if !UE_BUILD_SHIPPING
bool Export();
bool ExportDepartureParts();
#endif
} // namespace Meadow::Armory

#include "DeepReel.h"
#include "Reel.h"

namespace Descent
{
const TCHAR *FReel::Path(EScene Kind)
{
    switch (Kind)
    {
    case EScene::Core:
        return TEXT("/Game/Scenes/S_DeepCore.S_DeepCore"); // All five regions share it.
    case EScene::Origin:
        return TEXT("/Game/Scenes/S_DeepOrigin.S_DeepOrigin");
    case EScene::Gate:
        return TEXT("/Game/Scenes/S_DeepGate.S_DeepGate");
    case EScene::Rank:
        return TEXT("/Game/Scenes/S_DeepRank.S_DeepRank");
    default:
        return nullptr;
    }
}

Cinema::Script FReel::Written(EScene Kind)
{
    using namespace Beats;
    switch (Kind)
    {
    case EScene::Core:
        return Cinema::Script({{TEXT("Felled"), Felled}, {TEXT("Burst"), Burst}, {TEXT("Rise"), Rise(false)}, {TEXT("Top"), Top(false)}, {TEXT("Down"), Homebound}, {TEXT("Rest"), Rested}});
    case EScene::Origin:
        return Cinema::Script({{TEXT("Felled"), Felled}, {TEXT("Burst"), Burst}, {TEXT("Rise"), Rise(true)}, {TEXT("Top"), Top(true)}, {TEXT("Rest"), Finale}});
    case EScene::Gate:
        // How long it takes from here on depends on how many go through.
        return Cinema::Script({{TEXT("Line"), 3.2}, {TEXT("Open"), 6.4}});
    case EScene::Rank:
        return Cinema::Script({{TEXT("Cheer"), Praise}, {TEXT("Rest"), Settled}});
    default:
        return Cinema::Script({});
    }
}

void FReel::Follow(UWorld *World, EScene Kind, const FVector &Shaft)
{
    if (Kind == Shown)
        return;
    Shown = Kind;
    Reel.Reset();
    Lines = Written(Kind);
    const TCHAR *Where = Path(Kind);
    if (!Where)
        return;
    Reel = Cinema::Reel::Open(Where);
    if (Reel && Lines.Read(Reel->Marks) && Reel->Lead(World, FTransform(Shaft)))
        return;
    UE_LOG(LogTemp, Error, TEXT("Quest: %s is missing or lacks a mark or a camera. The scene plays without it"), Where);
    Reel.Reset();
    Lines = Written(Kind);
}

double FReel::Story(double Now) const
{
    return Lines.Story(Now);
}

bool FReel::See(double Now, Cinema::Lens &Out) const
{
    return Reel && Reel->Look(Now, Out);
}
} // namespace Descent

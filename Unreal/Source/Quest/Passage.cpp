#include "Meadow.h"

namespace
{
using namespace Trials;

// A physical location can have many menus. Keep the same lens through
// decisions at the forge, every room in Haven, and moves within one board.
FName Venue(const View &Frame, bool &Live)
{
    const View *Panel = nullptr, *State = nullptr;
    if (!Frame || !Frame->TryGetObjectField(TEXT("panel"), Panel))
        return NAME_None;
    if ((*Panel)->HasField(TEXT("lobby")) || (*Panel)->HasField(TEXT("accounts")))
        return TEXT("Roster");
    for (const TCHAR *Key : {TEXT("haven"), TEXT("forge"), TEXT("loom"), TEXT("deep")})
        if ((*Panel)->TryGetObjectField(Key, State))
            return FName(Key);
    if ((*Panel)->TryGetObjectField(TEXT("decision"), State))
    {
        const FString Mode = (*State)->GetStringField(TEXT("mode"));
        if (Mode.StartsWith(TEXT("Leviathan")))
            return TEXT("Storm");
    }
    if ((*Panel)->TryGetObjectField(TEXT("board"), State))
    {
        const FString Kind = (*State)->GetStringField(TEXT("kind"));
        bool Waiting = false, Realtime = false;
        (*State)->TryGetBoolField(TEXT("waiting"), Waiting);
        Frame->TryGetBoolField(TEXT("realtime"), Realtime);
        Live = Realtime && !Waiting;
        if (Kind != TEXT("Menu"))
            return FName(*Kind);
    }
    return NAME_None;
}

C Waylight(FName Place)
{
    if (Place == TEXT("forge"))
        return Dye(0xff8a43);
    if (Place == TEXT("haven"))
        return Dye(0xffc667);
    if (Place == TEXT("loom"))
        return Dye(0xc798ff);
    if (Place == TEXT("deep"))
        return Dye(0xa6a2f5);
    if (Place == TEXT("Storm"))
        return Dye(0x70dff9);
    if (Place == TEXT("FlappyBird"))
        return Dye(0x97ebfb);
    return Sea;
}
} // namespace

void AMeadowHUD::PassagePose()
{
    bool Live = false;
    const FName Where = Venue(ShownFrame, Live);
    const bool Still = Studying || (Reviewing && !AnimatedReview);
    if (!ShownFrame || !LensFrame || Still || Live || HiddenUI)
    {
        PassageAt = -10;
    }
    else if (Where != Doorway)
    {
        // Pause only the image, never Quest. A second command can dismiss
        // the cover immediately, even when the first shot is still closing.
        if (Clock - PassageAt > .36)
        {
            PassageAt = Clock;
            PassageHue = Waylight(Where.IsNone() ? Doorway : Where);
        }
        else
            PassageAt = -10;
    }
    Doorway = Where;
    if (Clock - PassageAt < .14 && LensFrame)
        ShownFrame = LensFrame;
    else
        LensFrame = ShownFrame;
}

// A short dip through the same shadow as the road scenes. It covers
// only an actual camera change. A buffered command can always interrupt
// the transition. Nothing obscures a moving arcade board.
void AMeadowHUD::DrawPassage()
{
    const double Age = Clock - PassageAt;
    if (Age < 0 || Age >= .36 || !ShownFrame || !Ready || HiddenUI)
        return;
    const float Shade = FMath::SmoothStep(0., .109, Age) * (1 - FMath::SmoothStep(.171, .36, Age));
    auto Ink = FMath::Lerp(FLinearColor(.0024f, .0045f, .009f), PassageHue, .006f);
    Ink.A = Shade;
    DrawRect(Ink, 0, 0, Canvas->SizeX, Canvas->SizeY);
}

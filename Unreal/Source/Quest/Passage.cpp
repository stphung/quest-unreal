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
            FRandomStream Variance(++Passages * 2179u + GetTypeHash(Where));
            IrisSpin = Variance.FRandRange(.055f, .128f) * (Variance.RandRange(0, 1) ? 1 : -1);
            IrisAngle = Variance.FRandRange(-.32f, .32f);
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

// Twelve overlapping leaves close across the old stage and part on the
// first lit frame of the new one. Their radius includes the screen corners
// on ultrawide windows and the tips feather into shadow at the rim.
void AMeadowHUD::DrawPassage()
{
    using namespace Trials;
    const double Age = Clock - PassageAt;
    if (Age < 0 || Age >= .36 || !ShownFrame || !Ready || HiddenUI)
        return;
    const double Phase = Age < .14 ? 1. - Smooth(Age / .14) : Smooth((Age - .164) / .196);
    const double Unit = FMath::Min(Canvas->SizeX / 1600., Canvas->SizeY / 900.);
    const double Edge =
        .5 * FMath::Sqrt(double(Canvas->SizeX) * Canvas->SizeX + double(Canvas->SizeY) * Canvas->SizeY) /
        FMath::Max(Unit, .001);
    const double Size = (Edge + 181) * Phase;
    constexpr int Leaves = 12;
    constexpr double Step = Tau / Leaves;
    const P Eye(800, 450);
    Memory Still;
    Board B(Canvas, Typeface, ShownFrame, Still, Clock, .1, TEXT("passage"));
    const C TintLight = PassageHue, DarkAlloy = Dye(0x0b141e), BlueSteel = Dye(0x243444),
            Bronze = Dye(0xa37041);
    const double Theta = IrisAngle + IrisSpin * (1 - Phase);
    const double Spark = 1. - Smooth(Size / 224.);
    for (int I = 0; I < Leaves; ++I)
    {
        const double Start = Theta + I * Step;
        auto Rib = [&](double R, double Offset) {
            const double Curl = .34 * FMath::Min(1., R / FMath::Max(400., Edge));
            return Eye + Ray(Start + Step * Offset + Curl) * R;
        };
        // Shared arc samples make adjacent pieces meet, including at the
        // centre on the cut. The steel has an illuminated inner bevel.
        for (int J = 0; J < 5; ++J)
        {
            const double T = J * .2, U = T + .2;
            const double R[] = {Size,       Size + 5,   Size + 14,         Size + 23,
                                Size + 136, Size + 390, Size + Edge * 1.57};
            const C Palette[] = {Mix(Bronze, TintLight, .24 + Spark * .55),
                                 Bronze,
                                 DarkAlloy,
                                 Mix(BlueSteel, TintLight, .04),
                                 DarkAlloy,
                                 Dye(0x070c13),
                                 Coal};
            auto Shade = [&](int N, double F) {
                return Mix(Palette[N], Coal, (.18 + .53 * F) * (N < 2 ? .47 : 1.));
            };
            for (int N = 0; N < 6; ++N)
            {
                const P A0 = Rib(R[N], T), A1 = Rib(R[N], U), B0 = Rib(R[N + 1], T), B1 = Rib(R[N + 1], U);
                B.Tri(A0, A1, B1, Shade(N, T), Shade(N, U), Shade(N + 1, U));
                B.Tri(A0, B1, B0, Shade(N, T), Shade(N + 1, U), Shade(N + 1, T));
                if (J == 0 && N >= 2)
                    B.Stroke(A0, B0, A(Sun, .12), 1.4);
            }
            const double Inner = FMath::Max(0., Size - 94);
            const P L = Rib(Size, T), Rim = Rib(Size, U), Lo = Rib(Inner, T), Hi = Rib(Inner, U);
            B.Tri(L, Rim, Lo, A(Night, .71), A(Night, .71), A(Night, 0));
            B.Tri(Rim, Hi, Lo, A(Night, .71), A(Night, 0), A(Night, 0));
        }
        const P Front = Rib(Size + 29, .5), Back = Rib(Size + 205, .5), Mid = Rib(Size + 79, .5);
        const P R = Rib(Size + 84, .63), L = Rib(Size + 84, .37);
        B.Tri(Front, R, Mid, Mix(Bronze, DarkAlloy, .37));
        B.Tri(Front, Mid, L, Mix(Bronze, DarkAlloy, .76));
        B.Tri(L, Mid, Back, Mix(BlueSteel, DarkAlloy, .3));
        B.Tri(R, Back, Mid, A(Brass, .22));
        const P Q = Rib(Size + 45, .5);
        B.Light(Q, 28, 28, A(TintLight, .28));
        B.Disc(Q, 5.7, Coal);
        B.Disc(Q, 3.5, TintLight);
    }
    if (Spark > 0)
    {
        B.Light(Eye, 188, 188, A(TintLight, .4 * Spark));
        B.Light(Eye, 452, 19, A(TintLight, .19 * Spark));
        B.Star(Eye, 45 * Spark, A(TintLight, Spark));
        B.Star(Eye, 25 * Spark, A(Ivory, Spark));
    }
    B.Flush();
}

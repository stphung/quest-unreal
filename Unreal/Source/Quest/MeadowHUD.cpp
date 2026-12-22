#include "Meadow.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Fonts/SlateFontInfo.h"

namespace
{
using Tint = FLinearColor;
const Tint Paper(1, .96, .81), Gold(1, .68, .22), Mist(.71, .81, .85), Ink(.006, .012, .022, .94);
const Tint Jade(.12, .86, .58), Coral(1, .20, .12), Blue(.18, .65, 1);
FString Ratio(int N, int Total)
{
    return FString::Printf(TEXT("%d / %d"), N, Total);
}
}

void AMeadowHUD::DrawHUD()
{
    if (!Canvas || HiddenUI)
        return;
    const double Scale = FMath::Min(Canvas->SizeX / 1600., Canvas->SizeY / 900.);
    const double X0 = (Canvas->SizeX - 1600 * Scale) * .5;
    const double Y0 = (Canvas->SizeY - 900 * Scale) * .5;
    auto Label = [&](const FString &Value, double X, double Y, float Size, Tint Color, bool Center = false,
                     bool Bold = true, int Tracking = 0) {
        FSlateFontInfo Font(Typeface, Size * Scale * .75, Bold ? TEXT("Bold") : TEXT("Regular"));
        Font.LetterSpacing = Tracking;
        FCanvasTextItem Text(FVector2D(X0 + X * Scale, Y0 + Y * Scale), FText::FromString(Value), Font,
                             Color);
        Text.bCentreX = Center;
        Text.bCentreY = true;
        Text.EnableShadow({.002, .006, .015, .89}, {0, Scale * 2});
        Canvas->DrawItem(Text);
    };
    auto Box = [&](double X, double Y, double W, double H, Tint Color) {
        DrawRect(Color, X0 + X * Scale, Y0 + Y * Scale, W * Scale, H * Scale);
    };
    auto Line = [&](double X, double Y, double X2, double Y2, Tint Color, float Width = 1.5) {
        DrawLine(X0 + X * Scale, Y0 + Y * Scale, X0 + X2 * Scale, Y0 + Y2 * Scale, Color, Width * Scale);
    };
    auto Diamond = [&](double X, double Y, double Radius, Tint Color, float Weight = 2) {
        for (int S : {-1, 1})
            for (int T : {-1, 1})
                Line(X + S * Radius, Y, X, Y + T * Radius, Color, Weight);
    };
    auto Meter = [&](double X, double Y, double W, double H, int N, int Max, Tint Color) {
        const double Fill = Max > 0 ? W * FMath::Clamp(double(N) / Max, 0., 1.) : 0.;
        Box(X - 2, Y - 2, W + 4, H + 4, {.32, .26, .16, .86});
        Box(X - 1, Y - 1, W + 2, H + 2, Ink);
        Box(X, Y, Fill, H, Color);
        Box(X, Y, Fill, 2, {1, 1, .88, .43});
        Box(X, Y + H - 3, Fill, 3, {0, 0, .02, .26});
    };
    if (!Ready)
    {
        Box(0, 375, 1600, 150, Ink);
        Label(TEXT("Quest could not load the Rust game. Start with Unreal/play.sh."), 800, 450, 26, Paper,
              true);
        return;
    }
    auto Num = [&](const TCHAR *K) { return Run.Number(K); };
    const bool Done = Run.Flag(TEXT("cleared")), Boss = Run.Flag(TEXT("boss"));
    const int Target = Num(TEXT("target")), Kills = Boss || Done ? Target : Num(TEXT("kills"));

    // Feathered edges leave the full combat lane clear.
    for (int I = 0; I < 72; I++)
    {
        float Alpha = 1 - I / 72.f;
        Box(0, I * 3, 1600, 3, {.003, .009, .019, .81f * Alpha * Alpha});
        Box(0, 896 - I * 4, 1600, 4, {.002, .007, .017, FMath::Min(1.f, Alpha * 1.37f)});
    }

    // Sunrise crest and location.
    for (int I = 0; I < 13; I++)
    {
        double A = I * UE_PI / 12., R = I % 2 ? 26 : 35;
        Line(84 + 20 * cos(A), 81 - 20 * sin(A), 84 + R * cos(A), 81 - R * sin(A), Gold, 2.7);
        if (I > 0)
            Line(84 + 15 * cos(A), 81 - 15 * sin(A), 84 + 15 * cos(A - UE_PI / 12),
                 81 - 15 * sin(A - UE_PI / 12), Gold, 3);
    }
    Line(51, 86, 117, 86, Gold, 3);
    Line(62, 93, 106, 93, Gold, 2);
    Diamond(84, 101, 3, Gold);
    Label(FString::Printf(TEXT("ZONE  01     /     %s     /     1 OF 3"), *Run.Text(TEXT("zone")).ToUpper()),
          140, 49, 16, Gold, false, true, 110);
    Label(Run.Text(TEXT("place")), 138, 87, 39, Paper);

    Label(Boss   ? TEXT("BOSS ENCOUNTER")
          : Done ? TEXT("BOSS DEFEATED")
                 : TEXT("BOSS PROGRESS"),
          1232, 47, 16, Gold, false, true, 135);
    Label(Run.Text(TEXT("guardian")), 1231, 78, 25, Paper);
    Label(Ratio(Kills, Target), 1501, 78, 20, Paper, true);
    for (int I = 0; I < Target; I++)
    {
        const double X = 1241 + I * 33;
        Diamond(X, 111, 8, Ink, 6);
        Diamond(X, 111, 8, Gold, 1.8);
        if (I < Kills)
            Diamond(X, 111, 4, Gold, 6);
    }

    // Lower rail. Health flanks the controls, XP sits under the hero.
    Box(55, 840, 1490, 1, {.99, .75, .39, .39});
    Diamond(800, 840, 5, Gold);
    Diamond(101, 766, 46, Gold);
    Diamond(101, 766, 40, {.96, .71, .34, .48}, 1);
    Label(TEXT("LV"), 101, 751, 14, Gold, true, true, 120);
    Label(FString::FromInt(Num(TEXT("level"))), 101, 777, 30, Paper, true);
    Label(Run.Text(TEXT("hero")), 174, 738, 30, Paper);
    Label(Ratio(Num(TEXT("hp")), Num(TEXT("maxHP"))) + TEXT("  HP"), 526, 741, 19, Paper, true);
    Meter(175, 766, 407, 13, Num(TEXT("hp")), Num(TEXT("maxHP")), Jade);
    Meter(175, 798, 246, 6, Num(TEXT("xp")), Num(TEXT("goal")), Blue);
    Label(Ratio(Num(TEXT("xp")), Num(TEXT("goal"))) + TEXT("  XP"), 503, 801, 17, Mist, true);
    const FString Foe = Done ? TEXT("Field cleared") : Model.IsEmpty() ? Run.Text(TEXT("activity")) : Model;
    Label(Foe, 1050, 738, 30, Paper);
    if (Done)
    {
        Label(FString::Printf(TEXT("+%d XP"), Award), 1480, 741, 20, Gold, true);
        Label(Run.Text(TEXT("next")) + TEXT(" unlocked"), 1051, 780, 20, Mist, false, false);
    }
    else if (!Model.IsEmpty())
    {
        Label(Ratio(Num(TEXT("life")), Num(TEXT("maxLife"))) + TEXT("  HP"), 1480, 741, 19, Paper, true);
        Meter(1051, 766, 490, 13, Num(TEXT("life")), Num(TEXT("maxLife")), Coral);
        const int Remaining = Target - Kills;
        Label(Boss ? TEXT("SUBZONE BOSS")
                   : FString::Printf(TEXT("%d %s TO BOSS"), Remaining,
                                     Remaining == 1 ? TEXT("KILL") : TEXT("KILLS")),
              1050, 807, 15, Gold, false, true, 125);
    }
    else
    {
        Label(TEXT("Waiting for the next encounter"), 1051, 779, 19, Mist, false, false);
    }

    Label(Paused ? TEXT("PAUSED")
          : Done ? TEXT("VICTORY")
                 : TEXT("AUTO BATTLE"),
          800, 767, 17, Gold, true, true, 175);
    Line(665, 767, 696, 767, Gold);
    Line(904, 767, 935, 767, Gold);
    Label(TEXT("[ C ]   Character"), 57, 869, 18, Mist);
    Label(Done     ? TEXT("[ R ]   Play again")
          : Paused ? TEXT("[ SPACE ]   Resume")
                   : TEXT("[ SPACE ]   Pause"),
          800, 869, 18, Mist, true);
    if (!Done)
        Label(TEXT("[ H ]   Hide HUD"), 1470, 869, 18, Mist, true);
    if (HitTime < .78 && !Done)
        Label(FString::FromInt(Strike) + (Critical ? TEXT("!") : TEXT("")), 1010, 336 - HitTime * 94,
              Critical ? 48 : 38, Critical ? Gold : Paper, true);
    if (HurtTime < .78 && !Done)
        Label(TEXT("-") + FString::FromInt(Hurt), 559, 270 - HurtTime * 94, 34, {1, .39, .24}, true);
    if (RewardTime < 1.6 && !Done)
        Label(FString::Printf(TEXT("+%d XP"), Award), 1017, 400 - RewardTime * 58, 28, Gold, true);
    if (NoticeTime < 4 && !Done && !Sheet)
    {
        Box(475, 155, 650, 52, Ink);
        Label(Notice, 800, 181, 22, Gold, true);
    }
    if (Done)
    {
        Box(824, 333, 635, 160, Ink);
        Box(824, 333, 635, 2, Gold);
        Label(Run.Text(TEXT("guardian")) + TEXT(" defeated"), 1141, 391, 34, Gold, true);
        Label(TEXT("Sunny Fields complete"), 1141, 447, 23, Paper, true, false);
    }
    if (Sheet)
    {
        Box(35, 145, 486, 544, Ink);
        Box(35, 145, 486, 2, Gold);
        Label(Run.Text(TEXT("hero")) + TEXT("    /    ") + Run.Text(TEXT("rank")), 68, 188, 25, Paper);
        Label(FString::Printf(TEXT("Prestige %d     /     %s at level %d"), Num(TEXT("prestige")),
                              *Run.Text(TEXT("tier")), Num(TEXT("required"))),
              68, 226, 19, Gold, false, false);
        const auto &Stats = Run.Frame->GetArrayField(TEXT("stats"));
        for (int I = 0; I < Stats.Num(); ++I)
            Label(Stats[I]->AsString(), 68 + I % 3 * 149, 276 + I / 3 * 33, 19, Paper);
        Box(68, 344, 419, 1, {.53, .4, .15, .8});
        Label(TEXT("EQUIPMENT"), 68, 375, 16, Gold, false, true, 175);
        const auto &Slots = Run.Frame->GetArrayField(TEXT("equipment"));
        for (int I = 0; I < Slots.Num(); ++I)
        {
            const auto &Pair = Slots[I]->AsArray();
            FString Value = Pair[1]->AsString();
            Label(Pair[0]->AsString(), 68, 416 + I * 38, 18, Mist);
            Label(Value, 178, 416 + I * 38, Value.Len() > 27 ? 15 : 18,
                  Value == TEXT("Empty") ? Tint(.36, .46, .55) : Paper, false, false);
        }
    }
}

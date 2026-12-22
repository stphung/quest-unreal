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
FString Count(double N)
{
    if (N < 100000)
        return FString::Printf(TEXT("%.0f"), N);
    for (const TCHAR *Unit : {TEXT("k"), TEXT("M"), TEXT("B"), TEXT("T"), TEXT("Qa"), TEXT("Qi")})
    {
        N /= 1000;
        if (N < 1000)
            return FString::Printf(TEXT("%.1f%s"), N, Unit);
    }
    return FString::Printf(TEXT("%.1e"), N * 1e18);
}
FString Ratio(double N, double Total)
{
    return Count(N) + TEXT(" / ") + Count(Total);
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
    auto Meter = [&](double X, double Y, double W, double H, double N, double Max, Tint Color) {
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
    auto Amount = [&](const TCHAR *K) { return Run.Frame->GetNumberField(K); };
    const auto Fish = Run.Object(TEXT("fish"));
    const auto Dungeon = Run.Object(TEXT("dungeon"));
    const bool Boss = Run.Flag(TEXT("boss"));
    const int Target = Num(TEXT("target")), Kills = Boss ? Target : Num(TEXT("kills"));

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
    // Let the road and the final blow lead the location card.
    const bool Arrived = Travel >= .42f;
    const float Visibility =
        Arrived ? FMath::SmoothStep(.42f, .57f, Travel) : 1 - FMath::SmoothStep(.27f, .42f, Travel);
    Tint Title = Paper, Subtitle = Gold;
    Title.A = Subtitle.A = Visibility;
    Label(Arrived ? RegionLabel : DepartedLabel, 140, 49, 16, Subtitle, false, true, 110);
    Label(Arrived ? Destination : Departed, 138, 87, 39, Title);
    if (Dungeon && Arrived)
    {
        const int N = Dungeon->GetIntegerField(TEXT("size"));
        const double Cell = 157. / N;
        const double X = 1362., Y = 39.;
        Box(1085, 19, 461, 198, Ink);
        Label(TEXT("ROOMS CLEARED"), 1111, 52, 15, Gold, false, true, 120);
        Label(Ratio(Dungeon->GetIntegerField(TEXT("cleared")), Dungeon->GetIntegerField(TEXT("count"))), 1111,
              85, 27, Paper);
        Label(Dungeon->GetBoolField(TEXT("key")) ? TEXT("Key found") : TEXT("Searching for key"), 1111, 135,
              19, Gold);
        Label(Count(Dungeon->GetNumberField(TEXT("xp"))) + TEXT(" XP earned"), 1111, 168, 18, Mist);
        auto Known = [&](int A, int B) {
            for (const auto &Entry : Dungeon->GetArrayField(TEXT("rooms")))
            {
                const auto &Row = Entry->AsArray();
                if (Row[0]->AsNumber() == A && Row[1]->AsNumber() == B)
                    return true;
            }
            return false;
        };
        for (int Pass = 0; Pass < 2; Pass++)
            for (const auto &Entry : Dungeon->GetArrayField(TEXT("rooms")))
            {
                const auto &Row = Entry->AsArray();
                const int A = Row[0]->AsNumber(), B = Row[1]->AsNumber();
                const double U = X + (A + .5) * Cell, V = Y + (B + .5) * Cell;
                const bool Here = Row[2]->AsString() == TEXT("Current");
                if (!Pass)
                {
                    const auto &Paths = Row[4]->AsArray();
                    if (Paths[1]->AsBool() && Known(A + 1, B))
                        Line(U, V, U + Cell, V, Mist, 2.5);
                    if (Paths[2]->AsBool() && Known(A, B + 1))
                        Line(U, V, U, V + Cell, Mist, 2.5);
                }
                else
                {
                    const auto Color = Here                                    ? Gold
                                       : Row[2]->AsString() == TEXT("Cleared") ? Jade
                                       : Row[3]->AsString() == TEXT("Boss")    ? Coral
                                                                               : Tint(.25, .38, .52);
                    Box(U - Cell * .29, V - Cell * .29, Cell * .58, Cell * .58, Color);
                    if (Here)
                        Diamond(U, V, Cell * .51, Paper);
                }
            }
    }
    else if (Fish && Arrived)
    {
        Label(TEXT("FISHING    /    RANK  ") + FString::FromInt(Fish->GetIntegerField(TEXT("rank"))), 1231,
              47, 16, Gold, false, true, 135);
        Label(Fish->GetStringField(TEXT("tier")), 1231, 78, 25, Paper);
    }
    else
    {
        Label(Boss ? TEXT("BOSS ENCOUNTER") : TEXT("BOSS PROGRESS"), 1158, 47, 16, Gold, false, true, 135);
        const FString Guardian = Run.Text(TEXT("guardian"));
        Label(Guardian, 1157, 78, Guardian.Len() > 24 ? 18 : 24, Paper);
        Label(Ratio(Kills, Target), 1501, 78, 20, Paper, true);
        for (int I = 0; I < Target; I++)
        {
            const double X = 1166 + I * 367. / FMath::Max(1, Target - 1);
            Diamond(X, 111, 8, Ink, 6);
            Diamond(X, 111, 8, Gold, 1.8);
            if (I < Kills)
                Diamond(X, 111, 4, Gold, 6);
        }
    }

    // Lower rail. Health flanks the controls, XP sits under the hero.
    Box(55, 840, 1490, 1, {.99, .75, .39, .39});
    Diamond(800, 840, 5, Gold);
    Diamond(101, 766, 46, Gold);
    Diamond(101, 766, 40, {.96, .71, .34, .48}, 1);
    Label(TEXT("LV"), 101, 751, 14, Gold, true, true, 120);
    Label(FString::FromInt(Num(TEXT("level"))), 101, 777, 30, Paper, true);
    Label(Run.Text(TEXT("hero")), 174, 738, 30, Paper);
    Label(Ratio(Amount(TEXT("hp")), Amount(TEXT("maxHP"))) + TEXT("  HP"), 526, 741, 19, Paper, true);
    Meter(175, 766, 407, 13, Amount(TEXT("hp")), Amount(TEXT("maxHP")), Jade);
    Meter(175, 798, 246, 6, Amount(TEXT("xp")), Amount(TEXT("goal")), Blue);
    Label(Ratio(Amount(TEXT("xp")), Amount(TEXT("goal"))) + TEXT("  XP"), 503, 801, 17, Mist, true);
    const bool OnRoad = Travel < (Fish ? .995f : .68f);
    const FString Foe =
        OnRoad            ? (Fish               ? (Travel > .69 ? TEXT("Casting") : TEXT("Approaching the water"))
                             : Dungeon          ? TEXT("Entering the dungeon")
                             : FromScene.Z == 2 ? (Retreat ? TEXT("Dungeon retreat") : TEXT("Leaving the dungeon"))
                                                : TEXT("On the trail"))
        : Fish            ? Fish->GetStringField(TEXT("phase"))
        : Model.IsEmpty() ? Run.Text(TEXT("activity"))
                          : Model;
    Label(Foe, 1050, 738, Foe.Len() > 23 ? 19 : Foe.Len() > 16 ? 24 : 30, Paper);
    if (OnRoad)
    {
        Label(Destination, 1051, 779, 20, Mist, false, false);
    }
    else if (Fish)
    {
        const int Caught = Fish->GetIntegerField(TEXT("caught")),
                  Total = Fish->GetIntegerField(TEXT("total"));
        Label(Ratio(Caught, Total) + TEXT(" caught"), 1480, 741, 19, Paper, true);
        Meter(1051, 766, 490, 13, Caught, Total, Blue);
        const auto Last = Fish->GetStringField(TEXT("last"));
        Label(Last.IsEmpty() ? TEXT("Watching the float") : TEXT("Last catch     /     ") + Last, 1051, 805,
              19, Mist);
    }
    else if (!Model.IsEmpty())
    {
        Label(Ratio(Amount(TEXT("life")), Amount(TEXT("maxLife"))) + TEXT("  HP"), 1480, 741, 19, Paper,
              true);
        Meter(1051, 766, 490, 13, Amount(TEXT("life")), Amount(TEXT("maxLife")), Coral);
        const int Remaining = Target - Kills;
        Label(Dungeon ? Dungeon->GetStringField(TEXT("room")).ToUpper() + TEXT(" ROOM")
              : Boss  ? TEXT("SUBZONE BOSS")
                      : FString::Printf(TEXT("%d %s TO BOSS"), Remaining,
                                       Remaining == 1 ? TEXT("KILL") : TEXT("KILLS")),
              1050, 807, 15, Gold, false, true, 125);
    }
    else
    {
        Label(Dungeon ? TEXT("Exploring the dungeon") : TEXT("Waiting for the next encounter"), 1051, 779, 19,
              Mist, false, false);
    }

    Label(Paused    ? TEXT("PAUSED")
          : OnRoad  ? TEXT("TRAVELLING")
          : Fish    ? TEXT("FISHING")
          : Dungeon ? TEXT("DUNGEON")
                    : TEXT("AUTO BATTLE"),
          800, 767, 17, Gold, true, true, 175);
    Line(665, 767, 696, 767, Gold);
    Line(904, 767, 935, 767, Gold);
    Label(TEXT("[C] Character"), 57, 869, 18, Mist);
    const FString Actions = Run.Text(TEXT("actions"));
    Label(Actions, 748, 869, Actions.Len() > 125 ? 13 : Actions.Len() > 98 ? 15 : 18, Mist, true);
    Label(Paused ? TEXT("[Space] Resume    [F2] HUD") : TEXT("[Space] Pause    [F2] HUD"), 1427, 869, 17,
          Mist, true);
    if (HitTime >= ContactTime && HitTime < .85 && (!Fish || !Arrived))
        Label(Count(Strike) + (Critical ? TEXT("!") : TEXT("")), 1010, 336 - HitTime * 94, Critical ? 48 : 38,
              Critical ? Gold : Paper, true);
    if (HurtTime >= ContactTime && HurtTime < .85 && !Fish)
        Label(TEXT("-") + Count(Hurt), 559, 270 - HurtTime * 94, 34, {1, .39, .24}, true);
    if (RewardTime >= ContactTime && RewardTime < 1.6 && (!Fish || !Arrived))
        Label(TEXT("+") + Count(Award) + TEXT(" XP"), 1017, 400 - RewardTime * 58, 28, Gold, true);
    if (NoticeTime < 4 && Travel >= 1 && !Fish && !Sheet)
    {
        Box(475, 155, 650, 52, Ink);
        Label(Notice, 800, 181, 22, Gold, true);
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

    if (auto Panel = Run.Object(TEXT("panel")))
    {
        const auto &Bounds = Panel->GetArrayField(TEXT("bounds"));
        const double W = 12, H = 20;
        const double L = Bounds[0]->AsNumber(), T = Bounds[1]->AsNumber();
        const double R = Bounds[2]->AsNumber(), B = Bounds[3]->AsNumber();
        const double DX = 800 - (L + R) * W * .5, DY = 450 - (T + B) * H * .5;
        Box(0, 0, 1600, 900, {.001, .004, .012, .52});
        Box(DX + L * W - 22, DY + T * H - 22, (R - L) * W + 44, (B - T) * H + 44, {.006, .012, .022, 1});
        Box(DX + L * W - 22, DY + T * H - 22, (R - L) * W + 44, 2, Gold);
        auto RGB = [](uint32 P) { return Tint::FromSRGBColor(FColor(P >> 16, P >> 8, P, 255)); };
        FSlateFontInfo Font(Mono.Get(), 15.f * Scale);
        for (const auto &Entry : Panel->GetArrayField(TEXT("runs")))
        {
            const auto &RunData = Entry->AsArray();
            const double X = DX + W * RunData[0]->AsNumber(), Y = DY + H * RunData[1]->AsNumber();
            if (RunData[4]->AsNumber())
                Box(X, Y, W * RunData[2]->AsNumber(), H, RGB(RunData[4]->AsNumber()));
            const FString Content = RunData[5]->AsString();
            FCanvasTextItem Item(FVector2D(X0 + X * Scale, Y0 + (Y + H * .5) * Scale),
                                 FText::FromString(Content), Font, RGB(RunData[3]->AsNumber()));
            Item.bCentreY = true;
            Canvas->DrawItem(Item);
        }
    }
}

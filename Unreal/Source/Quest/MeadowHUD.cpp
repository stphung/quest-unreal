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
    if (!Canvas)
        return;
    DrawInterface();
    FString Warning;
    if (!Ready || !Run.Frame || !Run.Frame->TryGetStringField(TEXT("saveWarning"), Warning) || Warning.IsEmpty())
        return;
    // The roster has room for the full warning in context. Elsewhere,
    // keep a rejected write visible through panels and HUD hiding.
    if (const auto Page = Run.Object(TEXT("panel")); Page && !HiddenUI)
    {
        const Trials::View *Lobby = nullptr;
        FString InlineNotice;
        if ((Page->TryGetObjectField(TEXT("lobby"), Lobby) || Page->TryGetObjectField(TEXT("accounts"), Lobby)) &&
            (*Lobby)->TryGetStringField(TEXT("warning"), InlineNotice) && InlineNotice == Warning)
            return;
    }
    const double Scale = FMath::Min(Canvas->SizeX / 1600., Canvas->SizeY / 900.);
    const double Center = Canvas->SizeX * .5;
    const double Roof = (Canvas->SizeY - 900 * Scale) * .5;
    const double Width = FMath::Clamp(11. * Warning.Len() + 55., 575., 1500.) * Scale;
    DrawRect({.117,.024,.014,.98}, Center-Width*.5, Roof, Width, 32*Scale);
    DrawRect(Coral, Center-Width*.5, Roof+31*Scale, Width, Scale);
    FSlateFontInfo Font(Typeface, Scale * FMath::Min(12.8, 1430. / Warning.Len()), TEXT("Bold"));
    FCanvasTextItem Line(FVector2D(Center,Roof + 16*Scale),FText::FromString(Warning),Font,Paper);
    Line.bCentreX = Line.bCentreY = true;
    Canvas->DrawItem(Line);
}

void AMeadowHUD::DrawInterface()
{
    TGuardValue<Trials::View> Presentation(Run.Frame, ShownFrame.IsValid() ? ShownFrame : Run.Frame);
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
    if (Studying)
    {
        for (int I = 0; I < 54; I++)
            Box(0, 896 - I * 4, 1600, 4, {.002, .007, .017, 1.f - I / 54.f});
        Label(RegionLabel, 66, 775, 17, Gold, false, true, 120);
        FString Subject = Model;
        if (Forms)
        {
            const auto &Steel=Run.Frame->GetArrayField(TEXT("equipment"))[0]->AsArray();
            const auto Name=Steel[2]->AsString();
            Subject=Name.IsEmpty()?TEXT("Starter blade"):Name;
        }
        Label(Subject, 64, 826, 38, Paper);
        Label(Forms?TEXT("ROWAN     /     MOTION STUDY"):TEXT("BESTIARY     /     MOTION STUDY"), 1330, 827, 17, Mist, true, true, 115);
        return;
    }
    if (!Run.Object(TEXT("panel"))) Challenge = {};
    if (auto Overlay = Run.Object(TEXT("panel")))
    {
        const TSharedPtr<FJsonObject> *Board = nullptr;
        if (Overlay->TryGetObjectField(TEXT("board"), Board))
        {
            Trials::Board StageBoard(Canvas, Typeface, *Board, Challenge, Clock, Run.Number(TEXT("tickMs")) * .001);
            if (StageBoard.Paint()) return;
        }
        else
        {
            for (const TCHAR *Page : {TEXT("loom"), TEXT("achievements"), TEXT("exchange"), TEXT("deep"), TEXT("haven"), TEXT("accounts"), TEXT("forge"), TEXT("decision")})
                if (Overlay->TryGetObjectField(Page, Board))
                {
                    Trials::Board Window(Canvas, Typeface, *Board, Challenge, Clock, Run.Number(TEXT("tickMs")) * .001, Page);
                    if (Window.Paint()) return;
                }
            Challenge = {};
        }
        const TSharedPtr<FJsonObject> *Menu = nullptr;
        if (Overlay->TryGetObjectField(TEXT("lobby"), Menu))
        {
            // Keep the field visible on the left, with a consistent right-hand
            // page for the roster, entry and confirmation states.
            const auto &Lobby = **Menu;
            const auto &Heroes = Lobby.GetArrayField(TEXT("heroes"));
            const FString Page = Lobby.GetStringField(TEXT("page"));
            const int Cursor = Lobby.GetIntegerField(TEXT("cursor"));
            const bool Deleting = Page == TEXT("delete");
            const bool Creating = Page == TEXT("create");
            const bool Selecting = Page == TEXT("heroes");
            const auto Accent = Deleting ? Coral : Gold;
            Box(0,0,1600,900,{.003,.007,.018,.15});
            for (int I=0;I<100;I++)
            {
                Box(672+I*1.6,0,1.6,900,{.006,.012,.022,.91f*I/100});
                Box(0,900-I*2,832,2,{.001,.006,.012,.91f*(1-I/100.f)});
            }
            Box(832,0,768,900,{.006,.012,.022,.95});
            Box(832,0,2,900,{.42,.30,.14,.85});
            Label(TEXT("Q U E S T"),66,784,67,Paper,false,true,105);
            Label(TEXT("ACT I      /      THE ASCENT"),71,851,18,Gold,false,true,220);
            Trials::Board Folio(Canvas, Typeface, *Menu, Challenge, Clock, Run.Number(TEXT("tickMs")) * .001,
                                TEXT("lobby"));
            const FString Account = Folio.S(TEXT("account")), Warning = Folio.S(TEXT("warning"));
            const bool ReadOnly = Folio.B(TEXT("readOnly"));
            const bool Switch = Folio.B(TEXT("canSwitch"));
            Folio.Text(Account.IsEmpty() ? TEXT("QUEST     /     LOCAL PROFILES")
                                         : TEXT("QUEST     /     ") + Account.ToUpper(),
                       896, 94, 16, Gold, false, true, 637, 108);
            if (Switch)
            {
                Line(70, 688, 526, 688, {.64, .44, .14, .91});
                Label(TEXT("[Tab]   Import CLI save or switch accounts"), 70, 720, 21, Gold);
            }
            Folio.Text(ReadOnly ? TEXT("Account protected") : Selecting ? TEXT("Choose a hero")
                       : Creating ? TEXT("Create a hero") : Deleting ? TEXT("Delete hero") : TEXT("Rename hero"),
                       894, 148, 44, Paper, false, true, 637);
            Folio.Rule(898, 200, 635);
            if (ReadOnly)
            {
                // The protected roster has no selectable rows. Tab and Esc are
                // the only actions the Rust account recovery path accepts.
                Folio.Fade(897, 247, 636, 263, Trials::Dye(0x37262d), Trials::Dye(0x1c1e2a));
                Folio.Frame(897, 247, 636, 263, Trials::Brass);
                Folio.Medal({969, 320}, 41, Coral);
                Folio.Arc({969, 314}, 12, -3.14, 0, Gold, 5);
                for (int Side : {-1, 1})
                    Folio.Line(969 + Side * 12, 314, 969 + Side * 12, 322, Gold, 5);
                Folio.Fade(950, 318, 38, 23, Gold, Trials::Brass);
                Folio.Disc({969, 326}, 4, Ink);
                Folio.Box(967, 326, 4, 10, Ink);
                Folio.Text(TEXT("READ ONLY"), 1040, 299, 18, Gold, false, true, 452, 155);
                Folio.Text(TEXT("Saving is paused"), 1040, 338, 29, Paper);
                Folio.Wrap(Warning, 929, 404, 22, Paper, 565, 31);
                if (Switch)
                {
                    Folio.Wrap(TEXT("You can open a different account or make a separate copy of a terminal save."),
                               898, 578, 21, Mist, 615, 29);
                    Folio.Text(TEXT("[Tab]   Accounts"), 898, 716, 22, Gold);
                }
                Folio.Text(TEXT("[Esc]   Quit"), 1387, 716, 22, Mist);
            }
            else if (Selecting)
            {
                const bool CanCreate = Folio.B(TEXT("canCreate"));
                const int Rows = Heroes.Num() + CanCreate;
                const int Start = FMath::Clamp(Cursor - 1, 0, FMath::Max(0, Rows - 3));
                if (Rows > 3)
                    Folio.Text(FString::Printf(TEXT("%d of %d"), Cursor + 1, Rows), 1460, 154, 18, Mist, true);
                for (int I = Start; I < FMath::Min(Rows, Start + 3); ++I)
                {
                    const double Y = 226. + (I - Start) * 128.;
                    const bool Focus = Cursor == I;
                    const bool NewHero = I >= Heroes.Num();
                    const bool Damaged = !NewHero && Heroes[I]->AsObject()->GetBoolField(TEXT("damaged"));
                    const Tint Edge = Damaged ? Coral : Focus ? Gold : Mist;
                    Folio.Fade(897, Y, 636, 112, Trials::Dye(Focus ? 0x344958 : 0x213241),
                               Trials::Dye(Focus ? 0x202d40 : 0x121c2b));
                    if (Focus)
                        Folio.Focus({1215, Y + 56}, 638, 114, Edge);
                    const Trials::P Mark(938, Y + 56);
                    Folio.Light(Mark, 43, 45, Trials::A(Edge, Focus ? .20 : .07));
                    Folio.Gem(Mark, 17, 21, Trials::Brass);
                    Folio.Gem(Mark, 14, 18, Ink);
                    if (NewHero)
                    {
                        Folio.Line(931, Y + 56, 945, Y + 56, Edge, 3);
                        Folio.Line(938, Y + 49, 938, Y + 63, Edge, 3);
                        Folio.Text(TEXT("Create a new hero"), 977, Y + 56, 25, Focus ? Paper : Mist);
                        Folio.Text(TEXT("[N]"), 1460, Y + 56, 19, Gold);
                        continue;
                    }
                    if (Damaged)
                    {
                        Folio.Box(936, Y + 45, 4, 13, Edge);
                        Folio.Disc({938, Y + 63}, 2.5, Edge);
                    }
                    else
                        Folio.Gem(Mark, 9, 12, Edge);
                    const auto H = Heroes[I]->AsObject();
                    Folio.Text(H->GetStringField(TEXT("name")), 977, Y + 26, 26, Focus ? Paper : Mist, false,
                               true, 355);
                    if (Damaged)
                    {
                        FString File;
                        H->TryGetStringField(TEXT("file"), File);
                        Folio.Text(TEXT("Save unreadable"), 977, Y + 58, 19, Coral);
                        Folio.Text(File, 977, Y + 87, 17, Mist, false, false, 530);
                        continue;
                    }
                    const int64 Minutes = int64(H->GetNumberField(TEXT("time")) / 60.);
                    Folio.Text(FString::Printf(TEXT("%lldh %02lldm"), static_cast<long long>(Minutes / 60),
                                               static_cast<long long>(Minutes % 60)),
                               1434, Y + 26, 18, Gold, true, true, 151);
                    FString Info = FString::Printf(TEXT("Level %d   ·   %s"), H->GetIntegerField(TEXT("level")),
                                                   *H->GetStringField(TEXT("class")));
                    if (const int Rank = H->GetIntegerField(TEXT("rank")))
                        Info += FString::Printf(TEXT("   ·   Prestige %d"), Rank);
                    if (const int Asc = H->GetIntegerField(TEXT("ascension")))
                        Info += FString::Printf(TEXT("   ·   Ascension %d"), Asc);
                    FString Saved;
                    H->TryGetStringField(TEXT("saved"), Saved);
                    TArray<FString> Details;
                    if (!Saved.IsEmpty())
                        Details.Add(TEXT("Saved ") + Saved);
                    int Equipped = 0, Sigils = 0;
                    if (H->TryGetNumberField(TEXT("equipped"), Equipped) && Equipped)
                        Details.Add(FString::Printf(TEXT("%d equipped"), Equipped));
                    if (H->TryGetNumberField(TEXT("sigils"), Sigils) && Sigils)
                        Details.Add(FString::Printf(TEXT("%d %s"), Sigils, Sigils == 1 ? TEXT("sigil") : TEXT("sigils")));
                    Folio.Text(Info, 977, Y + (Details.IsEmpty() ? 71 : 58), 19, Paper, false, false, 534);
                    Folio.Text(FString::Join(Details, TEXT("   ·   ")), 977, Y + 87, 17, Mist, false, false, 534);
                }
                const double NoticeY = Folio.Wrap(Warning, 897, 621, 19, Coral, 635, 24);
                Folio.Wrap(Folio.S(TEXT("notice")), 897, NoticeY, 19, Jade, 635, 24);
                FString Actions;
                if (Rows > 1)
                    Actions = TEXT("[↑ ↓]  Choose      ");
                if (!Heroes.IsValidIndex(Cursor))
                    Actions += TEXT("[Enter]  Create hero");
                else
                {
                    if (!Heroes[Cursor]->AsObject()->GetBoolField(TEXT("damaged")))
                        Actions += TEXT("[Enter]  Play      [R]  Rename      ");
                    Actions += TEXT("[D]  Delete");
                    if (CanCreate)
                        Actions += TEXT("      [N]  New");
                }
                Folio.Text(Actions, 897, 695, 19, Paper, false, true, 635);
                Folio.Rule(898, 735, 635);
                Folio.Text(FString::Printf(TEXT("[A]  Achievements    %d"), Lobby.GetIntegerField(TEXT("achievements"))),
                           897, 779, 20, Gold);
                Folio.Text(TEXT("[Esc]  Quit"), 1417, 779, 20, Mist);
                TArray<FString> Progress;
                if (Folio.N(TEXT("totalRooms")) > 0)
                    Progress.Add(FString::Printf(TEXT("Haven   %d / %d rooms"), int(Folio.N(TEXT("rooms"))),
                                                 int(Folio.N(TEXT("totalRooms")))));
                if (Folio.N(TEXT("deepest"), -1) >= 0)
                    Progress.Add(FString::Printf(TEXT("Deepest layer   %d"), int(Folio.N(TEXT("deepest")))));
                Folio.Text(FString::Join(Progress, TEXT("      ·      ")), 897, 819, 17, Mist, false, false, 635);
                Folio.Text(TEXT("[W]  Wiki         [!]  Report an issue"), 897, 861, 17, Mist);
            }
            else
            {
                const FString Name = Folio.S(TEXT("name"));
                if (!Creating && Heroes.IsValidIndex(Cursor))
                {
                    const auto Hero = Heroes[Cursor]->AsObject();
                    Folio.Text(Hero->GetStringField(TEXT("name")), 898, 270, 32, Paper, false, true, 635);
                    if (Deleting && Hero->GetBoolField(TEXT("damaged")))
                    {
                        FString File;
                        Hero->TryGetStringField(TEXT("file"), File);
                        Folio.Text(File, 898, 311, 19, Coral, false, false, 635);
                    }
                }
                Folio.Text(Deleting ? TEXT("Type the name exactly as shown to delete this hero.")
                           : Creating ? TEXT("Give your hero a name.") : TEXT("Enter the new name."),
                           898, 353, 24, Accent, false, true, 635);
                Folio.Fade(897, 396, 636, 92, Trials::Dye(0x324353), Trials::Dye(0x1e2b3d));
                Folio.Box(897, 486, 636, 2, Accent);
                Folio.Text(Name + TEXT("▏"), 924, 443, 30, Paper, false, true, 585);
                Folio.Wrap(Warning, 898, 520, 19, Coral, 635, 24);
                if (Folio.B(TEXT("renameOffline")) || Deleting)
                {
                    Folio.Fade(897, 577, 636, 115, Trials::Dye(Deleting ? 0x3b2429 : 0x382f24), Trials::Dye(0x1a1b24));
                    Folio.Box(897, 577, 4, 115, Accent);
                    Folio.Text(Deleting ? TEXT("Permanent deletion") : TEXT("Offline progress at risk"),
                               923, 604, 21, Accent);
                    Folio.Wrap(Deleting ? TEXT("Only this hero’s save will be deleted. The account’s shared progress stays intact.")
                               : TEXT("Renaming resets the save time. Cancel and play this hero first to collect offline progress."),
                               923, 640, 18.5, Paper, 585, 24);
                }
                const bool Enabled = !Lobby.HasField(TEXT("canSubmit")) || Folio.B(TEXT("canSubmit"));
                Folio.Text(Deleting ? TEXT("[Enter]  Delete hero") : Creating ? TEXT("[Enter]  Create hero")
                                     : TEXT("[Enter]  Rename hero"),
                           898, 747, 22, Enabled ? Accent : Trials::A(Mist, .62));
                Folio.Text(Folio.B(TEXT("firstLaunch")) ? TEXT("[Esc]  Quit") : TEXT("[Esc]  Cancel"), 1265, 747, 22, Mist);
            }
            return;
        }
    }
    const auto Book = Run.Object(TEXT("journal"));
    auto Fit = [](const FString &S, float Max, float W) {
        return FMath::Min(Max, W / (.54f * FMath::Max(1, S.Len())));
    };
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
    const FString Place = Arrived ? Destination : Departed;
    Label(Place, 138, 87, Fit(Place,39,800), Title);
    if (Book && Arrived && !Fish && !Dungeon && !Sheet)
    {
        FString Hint = Book->GetStringField(TEXT("hint"));
        if (!Hint.IsEmpty())
        {
            const double Width = FMath::Min(684.,Hint.Len()*11.+60);
            Box(139,123,Width,37,Ink);
            Box(139,123,3,37,Book->GetBoolField(TEXT("ready")) ? Jade : Gold);
            Label(Hint,159,141,Fit(Hint,18,Width-39),Paper);
        }
    }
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
        Label(Guardian, 1157, 78, Fit(Guardian,24,292), Paper);
        double Remaining = 0;
        if (Boss && Book && Book->TryGetNumberField(TEXT("enrage"), Remaining))
        {
            Label(FString::Printf(TEXT("%.1fs"),Remaining),1501,78,20,Remaining<10 ? Coral : Gold,true);
            Label(TEXT("ENRAGE"),1501,46,13,Mist,true,true,95);
        }
        else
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
    const FString Level = FString::FromInt(Num(TEXT("level")));
    Label(Level,101,776,Fit(Level,30,57),Paper,true);
    const FString HeroName = Run.Text(TEXT("hero"));
    Label(HeroName,174,738,Fit(HeroName,30,244),Paper);
    if (Book)
    {
        FString Desc = Book->GetStringField(TEXT("title"));
        if (!Desc.IsEmpty()) Label(Desc,174,707,Fit(Desc,16,358),Gold);
        const int P = Num(TEXT("prestige"));
        const int A = Book->GetIntegerField(TEXT("ascension"));
        const int Unread = Book->GetIntegerField(TEXT("pending"));
        const int Waiting = Book->GetIntegerField(TEXT("challenges"));
        double Shards = 0;
        FString Wallet = P ? FString::Printf(TEXT("P%d"),P) : TEXT("");
        if (A) Wallet += FString::Printf(TEXT("     A%d"),A);
        if (Book->TryGetNumberField(TEXT("sg"),Shards)) Wallet += TEXT("     ") + Count(Shards) + TEXT(" SG");
        Label(Wallet.TrimStartAndEnd(),800,731,17,Paper,true);
        FString Pending;
        if (Waiting) Pending += FString::Printf(TEXT("%d challenges"),Waiting);
        if (Unread) Pending += (Waiting?TEXT("    /    "):FString()) + FString::Printf(TEXT("%d new awards"),Unread);
        if (Pending.IsEmpty() && Book->GetBoolField(TEXT("canPrestige"))) Pending=TEXT("Prestige available");
        Label(Pending,800,800,16,Jade,true);
        if (!Sheet && !Run.Object(TEXT("panel")))
        {
            for(const auto &V: Book->GetArrayField(TEXT("ticker")))
            {
                const auto &Fields=V->AsArray();
                const int X=Fields[1]->AsNumber();
                FString S=Fields[0]->AsString();
                if (X<0) S.RightChopInline(-X);
                const int At=FMath::Max(0,X);
                if (At>=120) continue;
                S.LeftInline(120-At);
                const uint32 Dye=Fields[2]->AsNumber();
                const Tint Hue=Tint::FromSRGBColor(FColor(Dye >> 16,Dye >> 8,Dye,255));
                FCanvasTextItem Message(FVector2D(X0+(80+12*At)*Scale,Y0+825*Scale),
                    FText::FromString(S),FSlateFontInfo(Mono.Get(),15.f*Scale),Dye?Hue:Mist);
                Message.bCentreY=true;
                Canvas->DrawItem(Message);
            }
        }
    }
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

    Label(OnRoad  ? TEXT("TRAVELLING")
          : Fish    ? TEXT("FISHING")
          : Dungeon ? TEXT("DUNGEON")
                    : TEXT("AUTO BATTLE"),
          800, 767, 17, Gold, true, true, 175);
    Line(665, 767, 696, 767, Gold);
    Line(904, 767, 935, 767, Gold);
    Label(TEXT("[C] Hero    [J] Journey"), 57, 869, 16, Mist);
    const FString Actions = Run.Text(TEXT("actions"));
    Label(Actions, 782, 869, Fit(Actions,18,1042), Mist, true);
    Label(TEXT("[Esc] Heroes    [F2] HUD"),1425,869,17,Mist,true);
    if (Reviewing && !AnimatedReview)
    {
        if (HitTime >= ContactTime && HitTime < .85 && (!Fish || !Arrived))
            Label(Count(Strike) + (Critical ? TEXT("!") : TEXT("")), 1010, 336 - HitTime * 94, Critical ? 48 : 38,
                  Critical ? Gold : Paper, true);
        if (HurtTime >= ContactTime && HurtTime < .85 && !Fish)
            Label(TEXT("-") + Count(Hurt), 559, 270 - HurtTime * 94, 34, {1, .39, .24}, true);
    }
    else if (!Fish || !Arrived)
    {
        using QuestCombat::EKind;
        for (const auto &Mark : Numbers)
        {
            const double Age = PresentTime - Mark.At;
            const bool Win = Mark.Kind == EKind::Award;
            const double Life = Win ? 1.1 : .69;
            if (Age < 0 || Age >= Life)
                continue;
            const bool Taken = Mark.Kind == EKind::Hurt;
            const bool Heal = Mark.Kind == EKind::Heal;
            const bool Deflect = Mark.Kind == EKind::Return;
            const bool Guard = Mark.Kind == EKind::Blocked;
            const bool Big = Mark.Kind == EKind::Critical;
            const bool Left = Taken || Heal;
            const double P = Age / Life;
            const double Jump = FMath::SmoothStep(.0,.065,Age) * (1 - FMath::SmoothStep(.065,.16,Age));
            const auto N = Count(Mark.Amount);
            FString Caption = Guard ? TEXT("BLOCKED") : Win ? TEXT("+") + N + TEXT(" XP")
                          : Heal ? TEXT("+") + N : Taken ? TEXT("-") + N
                          : Deflect ? N + TEXT("  RETURN") : Big ? N + TEXT("!") : N;
            Tint Dye = Win || Big ? Gold : Guard || Deflect ? Blue : Heal ? Jade : Taken ? Tint(1,.35,.19) : Paper;
            Dye.A = 1 - FMath::SmoothStep(.63,1.,P);
            const double X = (Left ? 545 : 1010) + (Left ? -1 : 1) * (P * 92 + 117 * Mark.Stack);
            const double Y = (Win ? 370 : Heal ? 327 : Taken ? 249 : 308) - 95 * P - Mark.Stack * 36;
            const double Size = Win || Guard || Deflect ? 26 : Big ? 43 : 34;
            Label(Caption, X, Y, Fit(Caption, Size * (1 + .157 * Jump),Win ? 290 : 168),Dye,true);
        }
    }
    if (NoticeTime >= 0 && NoticeTime < 4 && Travel >= 1 && (!Fish || LegendaryNotice) && !Sheet)
    {
        const double Width=FMath::Clamp(Notice.Len()*12.+65,400.,1060.);
        const double Y = Dungeon ? 243. : 190.;
        Box(800-Width*.5,Y-23,Width,46,Ink);
        Label(Notice,800,Y,Fit(Notice,21,Width-45),Gold,true);
    }
    if (Sheet && Book)
    {
        const double Left=66;
        Box(0,0,1600,900,{.001,.006,.01,.30});
        Box(Left,70,823,761,{.004,.011,.022,.978});
        Box(Left,70,823,3,Gold);
        const TCHAR *Tabs[]={TEXT("CHARACTER"),TEXT("EQUIPMENT"),TEXT("JOURNEY"),TEXT("BATTLE LOG")};
        for(int I=0; I<4; ++I)
        {
            const double X=Left+114+I*197;
            Label(Tabs[I],X,119,17,SheetPage==I?Gold:Mist,true,true,115);
            if(SheetPage==I)
            {
                Box(X-77,149,154,2,Gold);
                Diamond(X,150,5,Gold);
            }
        }
        Line(98,153,855,153,{.54,.39,.16,.64});
        auto TitleLine = [&](const FString &Value) {Label(Value,103,205,Fit(Value,31,720),Paper);};
        auto Pair = [&](const FString &Name,const FString &Value,double X,double Y) {
            Label(Name,X,Y,18,Mist,false,false);
            Label(Value,X+175,Y,Fit(Value,20,188),Paper);
        };
        if (SheetPage==0)
        {
            TitleLine(HeroName+TEXT("   /   ")+Run.Text(TEXT("rank")));
            Label(FString::Printf(TEXT("P%d  %s      /      %s at level %d"),Num(TEXT("prestige")),
                    *Book->GetStringField(TEXT("prestigeTier")), *Run.Text(TEXT("tier")),Num(TEXT("required"))),
                    103,248,19,Gold);
            const auto &Attrs=Book->GetArrayField(TEXT("attributes"));
            for (int I=0;I<Attrs.Num();I++)
            {
                const auto &Attr=Attrs[I]->AsArray();
                const double X=103+I%3*253,Y=300+I/3*56;
                Box(X,Y-23,239,46,{.021,.041,.062,1});
                Label(Attr[0]->AsString(),X+16,Y,17,Gold);
                Label(Attr[1]->AsString(),X+92,Y,21,Paper);
            }
            Label(TEXT("BASE STATS WITH EQUIPMENT"),103,425,16,Gold,false,true,115);
            const auto &Rows=Book->GetArrayField(TEXT("derived"));
            for(int I=0;I<Rows.Num();I++)
            {
                const auto &Row=Rows[I]->AsArray();
                Pair(Row[0]->AsString(),Row[1]->AsString(),103+I%2*384,470+I/2*43);
            }
            Label(TEXT("PRESTIGE BONUS"),103,655,16,Gold,false,true,115);
            Label(Book->GetStringField(TEXT("prestigeBonus")),103,694,19,Paper);
            Label(FString::Printf(TEXT("Level %d    /    %.0f of %.0f XP"),Num(TEXT("level")),Amount(TEXT("xp")),Amount(TEXT("goal"))),
                103,735,18,Mist);
        }
        else if (SheetPage==1)
        {
            const auto &Slots=Run.Frame->GetArrayField(TEXT("equipment"));
            const auto &Enhance=Book->GetArrayField(TEXT("enhancements"));
            for(int I=0; I<Slots.Num();I++)
            {
                const auto &Row=Slots[I]->AsArray();
                const double Y=206+82*I;
                const FString Rarity=Row[3]->AsString(), Name=Row[1]->AsString();
                const Tint Dye=Rarity==TEXT("Legendary")?Gold:Rarity==TEXT("Epic")?Tint(.77,.44,1):
                        Rarity==TEXT("Rare")?Blue:Rarity==TEXT("Magic")?Jade:Paper;
                FString Slot=Row[0]->AsString();
                const int Enhanced=Enhance[I]->AsNumber();
                if(Enhanced) Slot+=FString::Printf(TEXT(" +%d"),Enhanced);
                Label(Slot,102,Y,17,Gold);
                Label(Name,259,Y,Fit(Name,22,458),Name==TEXT("Empty")?Mist:Dye);
                Label(Rarity,790,Y,15,Dye,true,true,65);
                if (Row.Num()>=6 && !Rarity.IsEmpty())
                {
                    const FString Detail=Row[4]->AsString()+TEXT("     ")+Row[5]->AsString();
                    Label(Detail,103,Y+32,Fit(Detail,17,726),Mist,false,false);
                }
                if (I+1<Slots.Num()) Line(102,Y+55,849,Y+55,{.092,.13,.165,1});
            }
        }
        else if (SheetPage==2)
        {
            TitleLine(Run.Text(TEXT("zone"))+TEXT("     /     ")+Run.Text(TEXT("place")));
            FString Goal=Book->GetStringField(TEXT("hint"));
            if(Goal.IsEmpty()) Goal=TEXT("Next boss     /     ")+Run.Text(TEXT("guardian"));
            Label(Goal,103,249,Fit(Goal,21,729),Book->GetBoolField(TEXT("ready"))?Jade:Gold);
            const auto &Rows=Book->GetArrayField(TEXT("path"));
            const double Space=FMath::Min(45.,392./Rows.Num());
            for(int I=0;I<Rows.Num();I++)
            {
                const auto &Row=Rows[I]->AsArray();
                const double Y=302+I*Space;
                Diamond(109,Y,4,Gold);
                Label(Row[0]->AsString(),132,Y,18,Mist,false,false);
                Label(Row[1]->AsString(),323,Y,19,Paper);
            }
            const FString Note=Book->GetStringField(TEXT("advice"));
            if(!Note.IsEmpty()) Label(Note,103,699,Fit(Note,17,727),Gold);
            Label(FString::Printf(TEXT("%d achievements      /      %d dungeons      /      %d challenge wins"),
                Book->GetIntegerField(TEXT("unlocked")), Book->GetIntegerField(TEXT("dungeons")),
                Book->GetIntegerField(TEXT("wins"))),103,735,18,Mist);
        }
        else
        {
            TitleLine(TEXT("Latest encounters"));
            const auto &Rows=Book->GetArrayField(TEXT("log"));
            if(Rows.IsEmpty()) Label(TEXT("Waiting for the first encounter"),103,260,19,Mist);
            for(int I=0;I<Rows.Num();I++)
            {
                const auto &Row=Rows[I]->AsArray();
                FString S=Row[0]->AsString();
                while(!S.IsEmpty() && S[0]>0x2600) S.RightChopInline(1);
                const double Y=263+I*51;
                const auto Color=Row[1]->AsBool()?Gold:Row[2]->AsBool()?Jade:Coral;
                Box(103,Y-10,3,20,Color);
                Label(S.TrimStartAndEnd(),125,Y,Fit(S,19,716),Paper,false,false);
            }
        }
        Line(100,765,850,765,{.51,.36,.13,.6});
        Label(TEXT("[← →]    Change page        [Esc]    Close"),103,797,17,Mist);
        Label(TEXT("Play continues"),777,797,16,Jade,true);
    }

    if (auto Panel = Run.Object(TEXT("panel")))
    {
        const Trials::List *Area = nullptr, *Rows = nullptr;
        if (!Panel->TryGetArrayField(TEXT("bounds"), Area) || Area->Num() != 4 ||
            !Panel->TryGetArrayField(TEXT("runs"), Rows))
        {
            Box(425,379,750,142,Ink);
            Label(TEXT("This screen could not be displayed."),800,421,25,Paper,true);
            Label(TEXT("[Esc]   Back"),800,472,19,Gold,true);
            return;
        }
        const auto &Bounds = *Area;
        const double L = Bounds[0]->AsNumber(), T = Bounds[1]->AsNumber();
        const double R = Bounds[2]->AsNumber(), B = Bounds[3]->AsNumber();
        if (R<=L || B<=T) return;
        const double Zoom=FMath::Clamp(FMath::Min(120./(R-L),40./(B-T)),1.,1.33);
        const double W=12*Zoom, H=20*Zoom;
        const double DX = 800 - (L + R) * W * .5, DY = 450 - (T + B) * H * .5;
        Box(0, 0, 1600, 900, {.001, .004, .012, .52});
        Box(DX + L * W - 22, DY + T * H - 22, (R - L) * W + 44, (B - T) * H + 44, {.006, .012, .022, 1});
        Box(DX + L * W - 22, DY + T * H - 22, (R - L) * W + 44, 2, Gold);
        auto RGB = [](uint32 P) { return Tint::FromSRGBColor(FColor(P >> 16, P >> 8, P, 255)); };
        FSlateFontInfo Font(Mono.Get(), 15.f * Scale * Zoom);
        // The graph uses Unicode braille, and arcade challenges encode two
        // vertical pixels per cell. Draw their geometry directly in the grid.
        auto Symbol = [&](TCHAR Ch,double X,double Y,Tint Dye) {
            auto Fill = [&](double U, double V, double S, double T) {
                Box(X+U*W,Y+V*H,S*W,T*H,Dye);
            };
            if(Ch>=0x2800 && Ch<=0x28ff)
            {
                const int Dots=Ch-0x2800;
                for(int I=0;I<8;I++)
                    if(Dots & (1<<I))
                    {
                        const int U=I>=6?I-6:I/3, V=I>=6?3:I%3;
                        Fill(.145+.50*U,.06+.25*V,.235,.151);
                    }
                return true;
            }
            if(Ch>=0x2580 && Ch<=0x259f)
            {
                if(Ch==0x2580) Fill(0,0,1,.5);
                else if(Ch<=0x2588) Fill(0,(0x2588-Ch)/8.,1,(Ch-0x2580)/8.);
                else if(Ch<=0x258f) Fill(0,0,(0x2590-Ch)/8.,1);
                else if(Ch==0x2590) Fill(.5,0,.5,1);
                else if(Ch<=0x2593) {Dye.A=(Ch-0x2590)*.25; Fill(0,0,1,1);}
                else if(Ch==0x2594) Fill(0,0,1,.125);
                else if(Ch==0x2595) Fill(.875,0,.125,1);
                else
                {
                    const int Masks[]={4,8,1,13,9,7,11,2,6,14};
                    for(int J=0;J<4;J++)
                        if(Masks[Ch-0x2596] & (1<<J)) Fill(.5*(J%2),.5*(J/2),.5,.5);
                }
                return true;
            }
            if(Ch==0x25b0 || Ch==0x25b1)
            {
                if(Ch==0x25b0) Fill(.06,.24,.88,.52);
                else {Fill(.06,.24,.88,.07); Fill(.06,.695,.88,.07); Fill(.06,.24,.11,.52); Fill(.83,.24,.11,.52);}
                return true;
            }
            if (Ch==0x231b || Ch==0x2684 || Ch==0x2727 || Ch==0x21af || Ch==0x25c6 || Ch==0x25c7)
            {
                Diamond(X+W*.5,Y+H*.5,4.9*Zoom,Dye,1.6*Zoom);
                if(Ch!=0x25c7) Diamond(X+W*.5,Y+H*.5,1.6*Zoom,Dye,2.5*Zoom);
                return true;
            }
            return false;
        };
        for (const auto &Entry : *Rows)
        {
            const auto &RunData = Entry->AsArray();
            if (RunData.Num() < 6) continue;
            const double X = DX + W * RunData[0]->AsNumber(), Y = DY + H * RunData[1]->AsNumber();
            if (RunData[4]->AsNumber())
                Box(X, Y, W * RunData[2]->AsNumber(), H, RGB(RunData[4]->AsNumber()));
            const FString Content = RunData[5]->AsString();
            const Tint Dye=RGB(RunData[3]->AsNumber());
            int Start=0;
            for(int I=0;I<=Content.Len();++I)
            {
                if(I<Content.Len() && !Symbol(Content[I],X+I*W,Y,Dye)) continue;
                if (I>Start)
                {
                    const FString Section=Content.Mid(Start,I-Start);
                    if (!Section.TrimStartAndEnd().IsEmpty())
                    {
                        FCanvasTextItem Item(FVector2D(X0+(X+Start*W)*Scale,Y0+(Y+H*.5)*Scale),
                                             FText::FromString(Section),Font,Dye);
                        Item.bCentreY=true;
                        Canvas->DrawItem(Item);
                    }
                }
                Start=I+1;
            }
        }
    }
}

#include "Meadow.h"
#include "Enamel.h"
#include "Waypoints.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Fonts/SlateFontInfo.h"

namespace
{
using Tint = FLinearColor;
const Tint Paper(1, .96, .81), Gold(1, .68, .22), Mist(.71, .81, .85), Ink(.006, .012, .022, .94);
const Tint Jade(.12, .86, .58), Coral(1, .20, .12), Blue(.18, .65, 1);

// Send the same single characters as a physical keyboard. Quest still owns
// validation, case-sensitive deletion and the decision to enable submission.
void NameKeys(Trials::Board &B, QuestControls::FScreen &Screen, bool Creating, bool Import, bool Enabled, const TCHAR *Submit)
{
    static constexpr TCHAR Letters[] = TEXT("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_ ");
    Screen.Repeat(true, true);
    if (Creating)
        Screen.Turn();
    if (Enabled)
        Screen.Offer(TEXT("Enter"), EKeys::Gamepad_FaceButton_Top);
    B.Fade(42, 345, 750, 324, Trials::A(Trials::Night, .91), Trials::Night);
    for (int I = 0; Letters[I]; ++I)
    {
        const double X = 66 + 54 * (I % 13), Y = 365 + 48 * (I / 13);
        const FString Letter = FString::Chr(Letters[I]);
        QuestControls::FTarget Key;
        Key.Area = FBox2D({X, Y}, {X + 49, Y + 43});
        Key.Press = TEXT("Text:") + Letter;
        Key.Ring = true;
        const bool Here = Screen.Focused(Key.Press);
        B.Box(X, Y, 49, 43, Here ? Trials::Dye(0x674429) : Trials::Dye(0x243449));
        B.Touch(Key);
        B.Text(Letters[I] == ' ' ? FString(TEXT("Space")) : Letter, X + 24.5, Y + 21,
               Letters[I] == ' ' ? 16 : 26, Here ? Gold : Paper, true, true, 45);
    }
    double X = 66;
    auto Add = [&](const TCHAR *Label, const TCHAR *Press, double W, FKey Button, bool On = true) {
        QuestControls::FTarget Key;
        Key.Area = FBox2D({X, 610}, {X + W, 654});
        Key.Press = Press;
        Key.Ring = true;
        const bool Here = On && Screen.Focused(Press);
        B.Box(X, 610, W, 44, Here ? Trials::Dye(0x674429) : Trials::Dye(0x243449));
        if (On)
        {
            B.Touch(Key);
            QuestEnamel::Glyph(B, Here ? Screen.Confirm() : Button, {X + 23, 632}, 13);
        }
        B.Text(Label, X + 46, 632, 19, On ? Paper : Trials::A(Mist, .5), false, true, W - 50);
        X += W + 6;
    };
    Add(TEXT("Erase"), TEXT("BackSpace"), 142, EKeys::Gamepad_FaceButton_Left);
    Screen.Offer(TEXT("BackSpace"), EKeys::Gamepad_FaceButton_Left);
    if (Creating)
        Add(TEXT("Change hero"), TEXT("Right"), 185, EKeys::Gamepad_RightShoulder);
    if (Import)
        Add(TEXT("Import"), TEXT("Tab"), 144, EKeys::Gamepad_Special_Left);
    Add(Submit, TEXT("Enter"), 762 - X, EKeys::Gamepad_FaceButton_Top, Enabled);
    QuestEnamel::Glyph(B, Screen.Confirm(), {91, 699}, 15);
    B.Text(TEXT("Type or choose"), 118, 699, 21, Paper);
}

void DrawActions(Trials::Board &B, const QuestControls::FScreen &Screen)
{
    const auto &Actions = Screen.Actions();
    const int At = Screen.Selection();
    if (!Actions.IsValidIndex(At))
    {
        if (!Screen.HintShown)
        {
            B.Box(12, 849, 155, 45, Ink);
            QuestEnamel::Glyph(B, Screen.Confirm(), {36, 871}, 15);
            B.Text(TEXT("Actions"), 63, 871, 21, Gold);
        }
        return;
    }
    const int Count = FMath::Min(10, Actions.Num());
    const int First = FMath::Clamp(At - Count / 2, 0, Actions.Num() - Count);
    const double H = 152 + 55 * Count, Top = 450 - H * .5;
    B.Box(0, 0, 1600, 900, Trials::A(Trials::Coal, .67));
    B.Fade(492, Top, 616, H, Trials::Dye(0x253348), Trials::Night);
    B.Frame(492, Top, 616, H, Trials::Brass);
    B.Text(TEXT("Actions"), 530, Top + 41, 32, Paper);
    B.Text(FString::Printf(TEXT("%d / %d"), At + 1, Actions.Num()), 1025, Top + 41, 20, Gold, true);
    for (int I = First; I < First + Count; ++I)
    {
        const double Y = Top + 101 + 55 * (I - First);
        const bool Here = At == I;
        const auto &Action = Actions[I];
        QuestEnamel::Ribbon(B, 522, Y - 24, 556, 48, Here ? Gold : Mist, Here);
        if (Here)
            B.Gem({544, Y}, 7, 10, Gold);
        B.Text(Action.Label, 568, Y, 22, Here ? Paper : Mist, false, true, 445);
        if (Here)
            QuestEnamel::Glyph(B, Screen.Confirm(), {1045, Y}, 16);
    }
    QuestEnamel::Glyph(B, EKeys::Gamepad_DPad_Up, {555, Top + H - 39}, 15);
    B.Text(TEXT("Move"), 580, Top + H - 39, 20, Mist);
    QuestEnamel::Glyph(B, Screen.Confirm(), {747, Top + H - 39}, 15);
    B.Text(TEXT("Choose"), 772, Top + H - 39, 20, Paper);
    QuestEnamel::Glyph(B, Screen.Back(), {946, Top + H - 39}, 15);
    B.Text(TEXT("Back"), 971, Top + H - 39, 20, Mist);
}

FString Count(double N)
{
    return Trials::CompactCount(N);
}
FString Ratio(double N, double Total)
{
    return Count(N) + TEXT(" / ") + Count(Total);
}
}

bool AMeadowHUD::ShowNotice() const
{
    using QuestCombat::ENoticeExit;
    if (NoticeTime < 0 || NoticeTime >= 4 || Sheet || !ShownFrame || NamesLand())
        return false;
    const Trials::View *Fishing = nullptr;
    if (ShownFrame->TryGetObjectField(TEXT("fish"), Fishing))
        return false; // The active fishing card shows the last catch.
    if (NoticeExit == ENoticeExit::None)
        return Travel >= 1;
    return !OnLocation && WorldFade < .995f && FromScene.Z == (NoticeExit == ENoticeExit::Shore ? 1 : 2);
}

void AMeadowHUD::DrawHUD()
{
    // A failed game session stops ticking the movie. Release its decoder
    // before drawing, so a frozen frame cannot cover the session error.
    if (!PreviewDeparture && !Ready && DeparturePlayer)
        CloseDeparture();
    if (!Canvas)
        return;
    auto *Keys = Cast<UQuestViewport>(GetWorld()->GetGameViewport());
    QuestControls::FPainting Painting(Keys ? &Keys->Screen : nullptr, FVector2D(Canvas->SizeX, Canvas->SizeY));
    if (DepartureVisible || PreviewDeparture)
    {
        DrawDeparture();
        if (PreviewDeparture)
            return;
        // Autosaves continue during an in-game screening. Preserve the
        // shared save-warning strip above the picture.
    }
    else
    {
        // Let the physical exit and arrival dissolve through shadow. Keep
        // the HUD and any interactive menu readable throughout the fade. A
        // scene has a place of its own, whatever happens on the road.
        if (WorldFade > 0 && Ready && Doorway.IsNone() && Screening < EScreening::Waiting)
            DrawRect({.0024f,.0045f,.009f,WorldFade}, 0,0, Canvas->SizeX,Canvas->SizeY);
        if (FilmCovers())
        {
            DrawFilmShade();
            DrawFilm();
        }
        else
        {
            // The news waits for its scene, so the road looks as it did.
            const bool Early = Film ? Screening != EScreening::Held : Shore.Quiet;
            auto Quiet = [Early](const Trials::View &Frame) {
                if (!Early || !Frame)
                    return Frame;
                const Trials::View Copy = MakeShared<FJsonObject>(*Frame);
                Copy->RemoveField(TEXT("panel"));
                return Copy;
            };
            TGuardValue<Trials::View> Live(Run.Frame, Quiet(Run.Frame)), Shown(ShownFrame, Quiet(ShownFrame));
            if (Film && Screening == EScreening::Held)
                DrawFilm();
            DrawInterface();
            DrawGuardian();
            DrawPassage();
            DrawFilmShade();
        }
        DrawMenu();
        if (Keys && Keys->Screen.Controller() && !Keys->Screen.Actions().IsEmpty())
        {
            Trials::Memory Still;
            Trials::Board Panel(Canvas, Typeface, Run.Frame, Still, Clock, .1, TEXT("actions"));
            DrawActions(Panel, Keys->Screen);
            Panel.Flush();
        }
        DrawDepartureFade();
    }
    FString Warning;
    if (!Ready || !Run.Frame || !Run.Frame->TryGetStringField(TEXT("saveWarning"), Warning) || Warning.IsEmpty())
        return;
    // The roster has room for the full warning in context. Elsewhere,
    // keep a rejected write visible through panels and HUD hiding.
    if (const auto Page = Run.Object(TEXT("panel")); Page && !HiddenUI && !DepartureVisible)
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
    // The journal always reads the current account, even when the scene
    // is still showing the previous blow or a fish on the line.
    const auto LiveBook = Run.Frame ? Run.Object(TEXT("journal")) : nullptr;
    const Trials::View *Objective = nullptr;
    bool Automatic = false, PlayerStep = false;
    FString LiveHero;
    if (LiveBook && LiveBook->TryGetObjectField(TEXT("objective"), Objective))
    {
        Run.Frame->TryGetStringField(TEXT("hero"), LiveHero);
        (*Objective)->TryGetBoolField(TEXT("automatic"), Automatic);
        (*Objective)->TryGetBoolField(TEXT("playerStep"), PlayerStep);
    }
    if (!Reviewing && QuestCue.Observe(LiveHero, Automatic, PlayerStep, Clock) && !Film)
        QuestPreferences::PlayQuestUpdate(GetWorld());
    const auto LivePanel = Run.Frame ? Run.Object(TEXT("panel")) : nullptr;
    // The payout belongs to the just-closed board. A queued blow or reel
    // can show an older pose for several frames, even through a new rank.
    const auto LiveReceipt = Run.Frame ? Run.Object(TEXT("receipt")) : nullptr;
    const Trials::View *Displayed = nullptr;
    const bool LiveMenu = LivePanel ? ShownFrame && ShownFrame->TryGetObjectField(TEXT("panel"), Displayed) &&
                                         *Displayed == LivePanel
                                    : Sheet;
    auto *Screen = QuestControls::FScreen::Painting();
    if (Screen)
    {
        // A queued blow can keep an earlier picture up for a moment. Its
        // buttons no longer belong to what Quest would do with them.
        const bool Current = LiveMenu || (!LivePanel && !(ShownFrame && ShownFrame->TryGetObjectField(TEXT("panel"), Displayed)));
        Screen->Mute(!Current);
    }
    TGuardValue<Trials::View> Presentation(Run.Frame, LiveMenu || !ShownFrame ? Run.Frame : ShownFrame);
    if (Canvas && HiddenUI && Screen && Ready)
    {
        // Anything brings the interface back.
        Screen->Rest();
        Screen->Add({FBox2D(FVector2D(-4000, -4000), FVector2D(6000, 6000)), TEXT("Escape")});
        Screen->Offer(TEXT("Escape"));
        Screen->Offer(TEXT("Enter"));
    }
    if (!Canvas || (HiddenUI && !FilmCovers()))
        return;
    const double Scale = FMath::Min(Canvas->SizeX / 1600., Canvas->SizeY / 900.);
    const double X0 = (Canvas->SizeX - 1600 * Scale) * .5;
    const double Y0 = (Canvas->SizeY - 900 * Scale) * .5;
    float Layer = 1;
    auto Label = [&](const FString &Value, double X, double Y, float Size, Tint Color, bool Center = false,
                     bool Bold = true, int Tracking = 0, bool Contour = false) {
        Color.A *= Layer;
        auto Font = QuestEnamel::Typeface(Typeface, Value, Size * Scale * .75, Bold, Size >= 26);
        Font.LetterSpacing = Tracking;
        FCanvasTextItem Text(FVector2D(X0 + X * Scale, Y0 + Y * Scale), FText::FromString(Value), Font,
                             Color);
        Text.bCentreX = Center;
        Text.bCentreY = true;
        Text.EnableShadow({.002, .006, .015, .89f * Color.A}, {0, Scale * 2});
        if (Contour)
        {
            Text.bOutlined = true;
            Text.OutlineColor = {.006f, .009f, .021f, .92f * Color.A};
        }
        Canvas->DrawItem(Text);
    };
    auto Box = [&](double X, double Y, double W, double H, Tint Color) {
        Color.A *= Layer;
        DrawRect(Color, X0 + X * Scale, Y0 + Y * Scale, W * Scale, H * Scale);
    };
    auto Line = [&](double X, double Y, double X2, double Y2, Tint Color, float Width = 1.5) {
        Color.A *= Layer;
        if (Layer >= 1.f)
        {
            DrawLine(X0 + X * Scale, Y0 + Y * Scale, X0 + X2 * Scale, Y0 + Y2 * Scale, Color, Width * Scale);
            return;
        }
        if (Color.A <= .002f)
            return;
        // FCanvasLineItem ignores translucency. Use a rotated white
        // tile during the fade so the line art follows its caption.
        const FVector2D Delta(X2 - X, Y2 - Y);
        const FVector2D Size((Delta.Size() + .5) * Scale, Width * Scale);
        const FVector2D Mid(X0 + (X + X2) * .5 * Scale, Y0 + (Y + Y2) * .5 * Scale);
        FCanvasTileItem Stroke(Mid - Size * .5, Size, Color);
        Stroke.BlendMode = SE_BLEND_Translucent;
        Stroke.PivotPoint = FVector2D(.5, .5);
        Stroke.Rotation.Yaw = FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X));
        Canvas->DrawItem(Stroke);
    };
    auto Diamond = [&](double X, double Y, double Radius, Tint Color, float Weight = 2) {
        for (int S : {-1, 1})
            for (int T : {-1, 1})
                Line(X + S * Radius, Y, X, Y + T * Radius, Color, Weight);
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
                    Window.Sight = DeepSight();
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
            Trials::Board Folio(Canvas, Typeface, *Menu, Challenge, Clock, Run.Number(TEXT("tickMs")) * .001,
                                TEXT("lobby"));
            Folio.Fade(0, 684, 832, 216, Trials::A(Trials::Night, 0), Trials::A(Trials::Night, .93));
            QuestEnamel::Page(Folio, 832, 200, 734);
            const FString Account = Folio.S(TEXT("account")), Warning = Folio.S(TEXT("warning"));
            const bool ReadOnly = Folio.B(TEXT("readOnly"));
            const bool Switch = Folio.B(TEXT("canSwitch"));
            Folio.Text(Account.IsEmpty() ? TEXT("QUEST     /     LOCAL PROFILES")
                                         : TEXT("QUEST     /     ") + Account.ToUpper(),
                       896, 94, 16, Gold, false, true, 637, 108);
            if (Switch)
            {
                Folio.OtherAccounts();
                Folio.Fade(0, 651, 832, 88, Trials::Dye(0x07101c, 0.), Trials::Dye(0x07101c, .87));
                Folio.Fade(0, 739, 832, 161, Trials::Dye(0x07101c, .87), Trials::Dye(0x07101c, .20));
                Folio.Rule(70, 688, 588);
                const bool HaveOthers = !Folio.L(TEXT("otherAccounts")).IsEmpty();
                const bool ShowLocal = HaveOthers && Selecting && !Folio.B(TEXT("local"));
                // A first launch offers the import beside the hero's name instead.
                if (HaveOthers || !Folio.B(TEXT("firstLaunch")))
                    QuestEnamel::Prompts(Folio, ShowLocal ? TEXT("[L]   Local heroes          [Tab]   Accounts & imports")
                           : HaveOthers ? TEXT("[Tab]   Accounts & imports") : TEXT("[Tab]   Import a CLI save"),
                           70, 720, 21, Gold, false, 666);
            }
            QuestEnamel::Wordmark(Folio);
            Label(TEXT("ACT I      /      THE ASCENT"),71,851,18,Gold,false,true,220);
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
                    QuestEnamel::Prompts(Folio, TEXT("[Tab]   Accounts"), 898, 716, 22, Gold);
                }
                QuestEnamel::Prompts(Folio, TEXT("[Esc]   Menu"), 1367, 716, 22, Mist);
            }
            else if (Selecting)
            {
                const bool CanCreate = Folio.B(TEXT("canCreate"));
                const int Rows = Heroes.Num() + CanCreate;
                const int Start = FMath::Clamp(Cursor - 1, 0, FMath::Max(0, Rows - 3));
                Folio.Scrolling();
                if (Rows > 3)
                    Folio.Text(FString::Printf(TEXT("%d of %d"), Cursor + 1, Rows), 1460, 154, 18, Mist, true);
                for (int I = Start; I < FMath::Min(Rows, Start + 3); ++I)
                {
                    const double Y = 226. + (I - Start) * 128.;
                    const bool Focus = Cursor == I;
                    const bool NewHero = I >= Heroes.Num();
                    const bool Damaged = !NewHero && Heroes[I]->AsObject()->GetBoolField(TEXT("damaged"));
                    const Tint Edge = Damaged ? Coral : Focus ? Gold : Mist;
                    QuestEnamel::Ribbon(Folio, 897, Y, 636, 112, Edge, Focus);
                    const Trials::P Mark(938, Y + 56);
                    QuestEnamel::Socket(Folio, Mark, Edge, Focus || Damaged);
                    if (NewHero)
                        Folio.Touch(897, Y, 636, 112, TEXT("Text:n"));
                    else
                        Folio.Pick(TEXT("heroes"), I, 0, 897, Y, 636, 112, {}, {}, Damaged ? TEXT("") : TEXT("Enter"));
                    if (NewHero)
                    {
                        Folio.Line(931, Y + 56, 945, Y + 56, Edge, 3);
                        Folio.Line(938, Y + 49, 938, Y + 63, Edge, 3);
                        Folio.Text(TEXT("Create a new hero"), 977, Y + 56, 25, Focus ? Paper : Mist);
                        QuestEnamel::Prompts(Folio, TEXT("[N]"), 1460, Y + 56, 19, Gold);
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
                    if (const double Rank = H->GetNumberField(TEXT("rank")))
                        Info += FString::Printf(TEXT("   ·   Prestige %.0f"), Rank);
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
                        Actions += TEXT("[←  →]  Look      [Enter]  Play      [R]  Rename      ");
                    Actions += TEXT("[D]  Delete");
                    if (CanCreate)
                        Actions += TEXT("      [N]  New");
                }
                QuestEnamel::Prompts(Folio, Actions, 897, 695, 19, Paper, false, 635);
                Folio.Rule(898, 735, 635);
                QuestEnamel::Prompts(Folio, FString::Printf(TEXT("[A]  Achievements    %d"), Lobby.GetIntegerField(TEXT("achievements"))),
                           897, 779, 20, Gold);
                QuestEnamel::Prompts(Folio, TEXT("[Esc]  Menu"), 1397, 779, 20, Mist);
                TArray<FString> Progress;
                if (Folio.N(TEXT("totalRooms")) > 0)
                    Progress.Add(FString::Printf(TEXT("Haven   %d / %d rooms"), int(Folio.N(TEXT("rooms"))),
                                                 int(Folio.N(TEXT("totalRooms")))));
                if (Folio.N(TEXT("deepest"), -1) >= 0)
                    Progress.Add(FString::Printf(TEXT("Deepest layer   %d"), int(Folio.N(TEXT("deepest")))));
                Folio.Text(FString::Join(Progress, TEXT("      ·      ")), 897, 819, 17, Mist, false, false, 635);
                QuestEnamel::Prompts(Folio, TEXT("[W]  Wiki         [!]  Report an issue"), 897, 861, 17, Mist);
            }
            else
            {
                const FString Name = Folio.S(TEXT("name"));
                const bool Enabled = !Lobby.HasField(TEXT("canSubmit")) || Folio.B(TEXT("canSubmit"));
                if (Screen)
                {
                    Screen->Type();
                    if (Screen->Controller())
                        NameKeys(Folio, *Screen, Creating, Creating && Switch && Folio.B(TEXT("firstLaunch")),
                                 Enabled, Creating ? TEXT("Create") : Deleting ? TEXT("Delete") : TEXT("Rename"));
                }
                if (Creating && Folio.B(TEXT("firstLaunch")))
                    Folio.Wrap(Folio.S(TEXT("notice")), 898, 267, 21, Jade, 635, 28);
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
                QuestEnamel::Ribbon(Folio, 897, 396, 636, 92, Accent, true);
                Folio.Box(897, 486, 636, 2, Accent);
                Folio.Text(Name + TEXT("▏"), 924, 443, 30, Paper, false, true, 585);
                Folio.Wrap(Warning, 898, 520, 19, Coral, 635, 24);
                if (Creating)
                {
                    // The hero on the road changes with the choice.
                    QuestEnamel::Prompts(Folio, TEXT("[←  →]   Choose your hero"), 898, 586, 21, Gold, false, 635);
                    const FString Figure = Folio.S(TEXT("figure"));
                    int Column = 0;
                    for (const TCHAR *Choice : {TEXT("male"), TEXT("female")})
                    {
                        const double X = 897. + 323. * Column++;
                        const bool Focus = Figure == Choice;
                        const Tint Edge = Focus ? Gold : Mist;
                        QuestEnamel::Ribbon(Folio, X, 613, 313, 76, Edge, Focus);
                        Folio.Pick(TEXT("figures"), 0, Column - 1, X, 613, 313, 76);
                        QuestEnamel::Socket(Folio, {X + 41, 651}, Edge, Focus);
                        if (Focus)
                            Folio.Gem({X + 41, 651}, 9, 12, Edge);
                        Folio.Text(FCString::Strcmp(Choice, TEXT("female")) ? TEXT("Male") : TEXT("Female"), X + 80, 651, 25,
                                   Focus ? Paper : Mist);
                    }
                }
                if (Deleting)
                {
                    Folio.Fade(897, 577, 636, 115, Trials::Dye(0x3b2429), Trials::Dye(0x1a1b24));
                    Folio.Box(897, 577, 4, 115, Accent);
                    Folio.Text(TEXT("Permanent deletion"),
                               923, 604, 21, Accent);
                    Folio.Wrap(TEXT("Only this hero’s save will be deleted. The account’s shared progress stays intact."),
                               923, 640, 18.5, Paper, 585, 24);
                }
                if (Creating && Switch && Folio.B(TEXT("firstLaunch")))
                {
                    // Below the choice of hero, which fills the page above.
                    Folio.Rule(898, 785, 635);
                    Folio.Text(TEXT("Already played Quest in a terminal?"), 898, 820, 21, Mist, false, false, 635);
                    QuestEnamel::Prompts(Folio, TEXT("[Tab]   Bring your heroes"), 898, 859, 22, Gold);
                }
                QuestEnamel::Prompts(Folio, Deleting ? TEXT("[Enter]  Delete hero") : Creating ? TEXT("[Enter]  Create hero")
                                     : TEXT("[Enter]  Rename hero"),
                           898, 747, 22, Enabled ? Accent : Trials::A(Mist, .62));
                QuestEnamel::Prompts(Folio, Folio.B(TEXT("firstLaunch")) ? TEXT("[Esc]  Menu") : TEXT("[Esc]  Cancel"), 1265, 747, 22, Mist);
            }
            return;
        }
    }
    const auto Book = Run.Object(TEXT("journal"));
    if (Sheet && Book && !Run.Object(TEXT("panel")))
    {
        CharacterSheet(Book);
        return;
    }
    auto Fit = [](const FString &S, float Max, float W) {
        return FMath::Min(Max, W / (.54f * FMath::Max(1, S.Len())));
    };
    auto Num = [&](const TCHAR *K) { return Run.Number(K); };
    auto Amount = [&](const TCHAR *K) { return Run.Frame->GetNumberField(K); };
    const auto Fish = Run.Object(TEXT("fish"));
    const auto Dungeon = Run.Object(TEXT("dungeon"));
    const bool Boss = Run.Flag(TEXT("boss"));
    const int Target = Num(TEXT("target")), Kills = Boss ? Target : Num(TEXT("kills"));

    Trials::Memory FieldMemory;
    Trials::Board Atlas(Canvas, Typeface, Run.Frame, FieldMemory, Clock, Run.Number(TEXT("tickMs")) * .001,
                        TEXT("field"));
    QuestEnamel::Field(Atlas);
    auto Meter = [&](double X, double Y, double W, double H, double N, double Max, Tint Color) {
        TGuardValue<float> Visibility(Atlas.Coverage, Layer);
        QuestEnamel::Meter(Atlas, X, Y, W, H, Max > 0 ? N / Max : 0., Color, H > 8.);
        Atlas.Flush();
    };

    // Sunrise crest and location.
    const float Visibility = WalkPath.Room ? 1.f : FMath::Square(1.f - WorldFade);
    Layer = Visibility;
    Atlas.Coverage = Visibility;
    QuestEnamel::Dawn(Atlas, {84, 75});
    // Let the road and the final blow lead the location card.
    const bool Arrived = OnLocation;
    Label(Arrived ? RegionLabel : DepartedLabel, 140, 49, 16, Gold, false, true, 110);
    const FString Place = Arrived ? Destination : Departed;
    const bool InChamber = (Arrived ? LastScene : FromScene).Z == 2;
    Atlas.Text(Place, 138, 87, 39, Paper, false, true, InChamber ? 314 : 800);
    Atlas.Coverage = 1.f;
    Layer = 1;
    // The room map, fishing record and guardian belong to a place. Carry
    // the outgoing card just long enough to fade it, then let the new one
    // emerge with the scene title. The health and reward rail stays live.
    const bool Here = Arrived || WalkPath.Room;
    if (Here)
        PlaceCard = Run.Frame;
    const float CardAlpha = Visibility * (Here ? 1.f : 1 - FMath::SmoothStep(0., .32, Clock - TravelStart));
    if (PlaceCard && CardAlpha > .002f)
    {
        TGuardValue<Trials::View> DisplayPlace(Run.Frame, PlaceCard);
        TGuardValue<float> DisplayCard(Layer, CardAlpha);
        if (const auto Maze = Run.Object(TEXT("dungeon")))
        {
            Trials::Memory StaticMenu;
            Trials::Board Map(Canvas, Typeface, Maze, StaticMenu, Clock, Run.Number(TEXT("tickMs")) * .001, TEXT("map"));
            Map.Coverage = CardAlpha;
            Expedition::Map(Map, Maze, Count(Map.N(TEXT("xp"))), Clock - RoomStart);
        }
        else if (const auto Pond = Run.Object(TEXT("fish")))
        {
            Trials::Memory StaticMenu;
            Trials::Board Card(Canvas, Typeface, Pond, StaticMenu, Clock, Run.Number(TEXT("tickMs")) * .001, TEXT("fish"));
            Card.Coverage = CardAlpha;
            Expedition::Angler(Card);
        }
        else
        {
            const auto Journal = Run.Object(TEXT("journal"));
            const bool Encounter = Run.Flag(TEXT("boss"));
            const int Goal = Num(TEXT("target")), Defeated = Encounter ? Goal : Num(TEXT("kills"));
            // The outgoing place card is a frozen snapshot. Once the
            // guardian falls, retire its clock on the impact frame.
            const bool Lost = Encounter && !Arrived && Retreat;
            Label(Encounter ? BossCard() : TEXT("BOSS PROGRESS"),
                  1158, 47, 16, Gold, false, true, 135);
            const FString Guardian = Run.Text(TEXT("guardian"));
            TGuardValue<float> GuardianLayer(Atlas.Coverage, CardAlpha);
            Atlas.Text(Guardian, 1157, 78, 26, Paper, false, true, 292);
            double Remaining = 0;
            if (Encounter && Arrived && Journal && Journal->TryGetNumberField(TEXT("enrage"), Remaining))
            {
                Label(FString::Printf(TEXT("%.1fs"), Remaining), 1501, 78, 20, Remaining < 10 ? Coral : Gold, true);
                Label(TEXT("ENRAGE"), 1501, 46, 13, Mist, true, true, 95);
            }
            else if (!Lost)
                Label(Ratio(Defeated, Goal), 1501, 78, 20, Paper, true);
            if (!Lost)
                QuestEnamel::Progress(Atlas, Goal, Defeated, Encounter);
        }
    }

    // Draw the last completed save above the card that is still fading out.
    FString SavedAt;
    if (Run.Frame->TryGetStringField(TEXT("lastSaved"), SavedAt) && !SavedAt.IsEmpty())
    {
        const bool Fresh = Run.Flag(TEXT("justSaved"));
        const Tint Color = Fresh ? Jade : Tint(.59, .69, .73, .90);
        const bool MapVisible = PlaceCard && CardAlpha > .002f && PlaceCard->HasTypedField<EJson::Object>(TEXT("dungeon"));
        const double X = MapVisible ? 892 : 963;
        Line(X, 49, X + 4, 53, Color, 2);
        Line(X + 4, 53, X + 12, 43, Color, 2);
        const FString LabelText = TEXT("Saved  ") + SavedAt;
        Label(LabelText, X + 21, 48, Fit(LabelText, 16, 145), Color, false, false);
    }

    // The objective belongs to the live hero, including at the pond and
    // inside the dungeon. Do not pin it to the outgoing location snapshot.
    const bool ShowCatch = LegendaryNotice && NoticeTime >= 0 && NoticeTime < 4 && !Sheet;
    double RibbonRight = 0;
    if (LiveBook && !ShowCatch && !LivePanel && !LiveReceipt && !Sheet && !GameMenu.IsOpen())
    {
        FString Goal, Step, Status;
        if (Objective)
        {
            (*Objective)->TryGetStringField(TEXT("goal"), Goal);
            (*Objective)->TryGetStringField(TEXT("step"), Step);
            (*Objective)->TryGetStringField(TEXT("status"), Status);
        }
        const bool Known = !Goal.IsEmpty() && !Step.IsEmpty();
        if (!Known)
        {
            Goal = Run.Text(TEXT("zone"));
            Step = TEXT("Open Journey for your record");
        }
        const bool Still = QuestPreferences::ReducedMotion();
        const double Age = Clock - QuestCue.Since;
        const bool Updated = Known && PlayerStep && Age >= 0 && Age < 2.8;
        const double Glow = Updated && !Still ? FMath::Sin(UE_DOUBLE_PI * Age / 2.8) : 0.;
        const FString Heading = !Known ? TEXT("JOURNEY") : Updated ? TEXT("MAIN QUEST  ·  UPDATED") :
            !Automatic && !PlayerStep ? TEXT("MAIN QUEST  ·  ") + Status.ToUpper() : TEXT("MAIN QUEST");
        const double Width = FMath::Clamp(FMath::Max(Atlas.TextWidth(Goal, 30, true),
                                                     Atlas.TextWidth(Step, 21, true) + 33.) + 101., 432., 820.);
        const double End = 139 + Width;
        RibbonRight = End + 19;
        const auto Navy = Trials::Dye(0x0c1b2b, .96);
        Atlas.Fade(139, 123, Width, 108, Trials::Dye(0x192e43, .97), Navy);
        Atlas.Tri({End, 123}, {End + 19., 177}, {End, 231}, Navy);
        for (double Y : {123., 231.})
        {
            Atlas.Line(139, Y, End, Y, Trials::A(Gold, .62 + .38 * Glow), 1.5);
            Atlas.Line(End, Y, End + 19., 177, Trials::A(Gold, .62), 1.5);
        }
        Atlas.Box(139, 123, 2, 108, Gold);
        if (Glow > 0)
            Atlas.Light({162, 161}, 82, 78, Trials::A(Gold, .5 * Glow));
        // A compass in a shield stays with the quest as its step changes.
        const Trials::P Crest[] = {{162, 121}, {177, 136}, {196, 142}, {190, 172},
                                   {162, 201}, {134, 172}, {128, 142}, {147, 136}};
        const Trials::P Hub(162, 158);
        for (int I = 0; I < UE_ARRAY_COUNT(Crest); ++I)
        {
            const auto U = Crest[I], V = Crest[(I + 1) % UE_ARRAY_COUNT(Crest)];
            Atlas.Tri(Hub, U, V, Trials::Dye(0x152c41));
            Atlas.Stroke(U, V, Gold, 2.5);
            Atlas.Stroke(Hub + .82 * (U - Hub), Hub + .82 * (V - Hub), Trials::A(Gold, .64), 1.5);
        }
        Atlas.Star(Hub, 23, Gold);
        Atlas.Gem(Hub, 6, 9, Trials::Dye(0x73e1dd));
        if (Screen && Screen->Controller())
            QuestEnamel::Glyph(Atlas, EKeys::Gamepad_Special_Left, {162, 211}, 16);
        else
        {
            const auto Caps = QuestControls::Caps(TEXT("J"));
            QuestEnamel::Keycap(Atlas, 147, 211, 30, false, false);
            if (Caps.Num())
                Atlas.Text(QuestControls::Caption(Caps[0]), 162, 211, 19, Paper, true, true, 28);
        }
        Atlas.Text(Heading, 211, 141, 17, Gold, false, true, Width - 84);
        Atlas.Text(Goal, 211, 173, 30, Paper, false, true, Width - 84);
        if (Known && Automatic)
        {
            const auto Aqua = Trials::Dye(0x7ce4dc);
            const double Angle = Still ? -.8 : FMath::Fmod(Clock, 7.) * Trials::Tau / 7.;
            Atlas.Arc({223, 209}, 10, Angle, Angle + 5.25, Aqua, 2.5);
            Atlas.Line(223, 202, 223, 209, Aqua, 2.5);
            Atlas.Line(223, 209, 229, 212, Aqua, 2.5);
        }
        else if (Known && PlayerStep)
        {
            Atlas.Tri({214, 198}, {233, 209}, {220, 209}, Gold);
            Atlas.Tri({214, 220}, {220, 209}, {233, 209}, Gold);
        }
        const double Offset = Known && (Automatic || PlayerStep) ? 33. : 0.;
        Atlas.Text(Step, 211 + Offset, 209, 21, Paper, false, true, Width - 84 - Offset);
        Atlas.Touch(128, 123, Width + 30, 108, TEXT("Text:j"));
        Atlas.Flush();
    }

    // Use Quest's status-strip estimates. Its next-hit gauges differ
    // from the animation interval, especially for haste and divine items.
    const bool OnRoad = Travel < (Fish ? .995f : .864f);
    const auto Timers = OnRoad || Fish ? nullptr : Run.Object(TEXT("combat"));
    const bool InCombat = Timers && Timers->GetBoolField(TEXT("active")) &&
                          !EnemyBar.Defeated && !EnemyBar.Name.IsEmpty();
    auto Tempo = [&](double End, bool Player) {
        if (!Timers || (!Player && !InCombat))
            return;
        double Dps = 0.;
        if (!Timers->TryGetNumberField(Player ? TEXT("playerDps") : TEXT("enemyDps"), Dps))
            return;
        const FString Rate = Count(FMath::RoundHalfToEven(Dps)) + TEXT(" DPS");
        Label(Rate, End - 175, 708, Fit(Rate, 16, 103), Mist, true, true, 0, true);
        if (!InCombat)
            return;
        double Next = 0., Fill = 0.;
        if (!Timers->TryGetNumberField(Player ? TEXT("playerNext") : TEXT("enemyNext"), Next) ||
            !Timers->TryGetNumberField(Player ? TEXT("playerFill") : TEXT("enemyFill"), Fill))
            return;
        const Tint Mark = Player ? Jade : Coral;
        const Tint Color = Next < .30 ? Paper : Mark;
        const double Start = End - 115;
        const double Length = 65 * FMath::Clamp(Fill, 0., 1.);
        Box(Start - 1, 706, 67, 5, Ink);
        Box(Start, 707, 65, 3, {.14,.19,.22,.88});
        Box(Start, 707, Length, 3, Mark);
        Diamond(Start + Length, 708, 3., Color);
        Label(FString::Printf(TEXT("%.1fs"), Next), End - 20, 708, 16, Color, true, true, 0, true);
    };

    // Lower rail. Health flanks the controls, XP sits under the hero.
    QuestEnamel::Rank(Atlas, {101, 766});
    Label(TEXT("LV"), 101, 751, 14, Gold, true, true, 120);
    const FString Level = FString::FromInt(Num(TEXT("level")));
    Atlas.Text(Level, 101, 776, 30, Paper, true, true, 57);
    const FString HeroName = Run.Text(TEXT("hero"));
    Atlas.Text(HeroName, 174, 738, 30, Paper, false, true, 244);
    if (Book)
    {
        FString Desc = Book->GetStringField(TEXT("title"));
        if (!Desc.IsEmpty()) Label(Desc,174,707,Fit(Desc,16,Timers ? 174 : 358),Gold);
        const double P = Run.Frame->GetNumberField(TEXT("prestige"));
        const int A = Book->GetIntegerField(TEXT("ascension"));
        const int Unread = Book->GetIntegerField(TEXT("pending"));
        const int Waiting = Book->GetIntegerField(TEXT("challenges"));
        double Shards = 0;
        FString Wallet = P ? TEXT("P") + Count(P) : TEXT("");
        if (A) Wallet += FString::Printf(TEXT("     A%d"),A);
        if (Book->TryGetNumberField(TEXT("sg"),Shards)) Wallet += TEXT("     ") + Count(Shards) + TEXT(" SG");
        double Power = 0;
        if (Book->TryGetNumberField(TEXT("power"), Power) && Power > 0)
            Wallet += TEXT("     Power ") + Count(Power);
        Wallet.TrimStartAndEndInline();
        Atlas.Text(Wallet, 800, 731, 17, Paper, true, true, 407);
        FString Pending;
        if (Waiting) Pending += Waiting == 1 ? TEXT("1 challenge") : FString::Printf(TEXT("%d challenges"), Waiting);
        if (Unread)
        {
            if (Waiting) Pending += TEXT("    /    ");
            Pending += Unread == 1 ? TEXT("1 new award") : FString::Printf(TEXT("%d new awards"), Unread);
        }
        if (Pending.IsEmpty() && Book->GetBoolField(TEXT("canPrestige"))) Pending=TEXT("Prestige available");
        Atlas.Text(Pending, 800, 800, 16, Jade, true, true, 407);
        if (!Sheet && !Run.Object(TEXT("panel")))
        {
            Trials::Memory StaticMenu;
            Trials::Board Feed(Canvas, Typeface, Book, StaticMenu, Clock, Run.Number(TEXT("tickMs"))*.001, TEXT("feed"));
            Expedition::Ticker(Feed, FeedMotion);
        }
    }
    Atlas.Text(Ratio(Amount(TEXT("hp")), Amount(TEXT("maxHP"))) + TEXT("  HP"), 512, 741, 19, Paper, true, true, 156);
    Meter(175, 766, 407, 13, Amount(TEXT("hp")), Amount(TEXT("maxHP")), Jade);
    Meter(175, 798, 246, 6, Amount(TEXT("xp")), Amount(TEXT("goal")), Blue);
    Atlas.Text(Ratio(Amount(TEXT("xp")), Amount(TEXT("goal"))) + TEXT("  XP"), 507, 801, 17, Mist, true, true, 152);
    Tempo(582, true);
    Layer = OnRoad || Fish || EnemyBar.Name.IsEmpty() ? 1.f : EnemyBar.Opacity;
    Tempo(1541, false);
    const FString Foe =
        OnRoad            ? (Fish               ? (Travel > .83 ? TEXT("Casting")
                                               : Travel >= .695 ? TEXT("Taking the rod")
                                               : Travel >= .52 ? TEXT("Setting down the bucket")
                                                               : TEXT("Approaching the water"))
                             : WalkPath.Room    ? TEXT("Through the halls")
                             : Dungeon          ? TEXT("Entering the dungeon")
                             : Arrived          ? TEXT("Back on the trail")
                             : FromScene.Z == 1 ? (Travel < Meadow::Angling::Rack && !Landings.IsEmpty() ? TEXT("Landing the catch")
                                                    : Travel < Meadow::Angling::SetRod ? TEXT("Stowing the rod")
                                                    : Travel < .475 ? TEXT("Picking up the bucket") : TEXT("Leaving the pier"))
                             : FromScene.Z == 2 ? (Retreat ? TEXT("Dungeon retreat") : TEXT("Leaving the dungeon"))
                             : Retreat          ? TEXT("Retreating")
                                                : TEXT("On the trail"))
        : Fish && !Landings.IsEmpty() && CatchAge() <
             (Landings.Last().Count > 1 ? 1.18 : 1.03) ? TEXT("Landing the catch")
        : Fish            ? Fish->GetStringField(TEXT("phase"))
        : EnemyBar.Name.IsEmpty() ? Run.Text(TEXT("activity"))
                                  : EnemyBar.Name;
    Atlas.Coverage = Layer;
    Atlas.Text(Foe, 1050, 738, 30, Paper, false, true, 329);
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
        const auto Hint = Foe == TEXT("Casting") ? TEXT("Sending out the line")
                        : Foe == TEXT("Reeling") ? TEXT("A bite on the line")
                                                : TEXT("Watching the float");
        Label(Last.IsEmpty() ? Hint : TEXT("Last catch     /     ") + Last, 1051, 805, 19, Mist);
    }
    else if (!EnemyBar.Name.IsEmpty())
    {
        Atlas.Text(Ratio(EnemyBar.Current, EnemyBar.Maximum) + TEXT("  HP"), 1468, 741, 19, Paper, true, true, 154);
        Meter(1051, 766, 490, 13, EnemyBar.Current, EnemyBar.Maximum, Coral);
        const int Remaining = Target - Kills;
        Label(EnemyBar.Defeated ? TEXT("DEFEATED")
              : Dungeon ? Dungeon->GetStringField(TEXT("room")).ToUpper() + TEXT(" ROOM")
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

    Layer = 1.f;
    Label(OnRoad  ? TEXT("TRAVELLING")
          : Fish    ? TEXT("FISHING")
          : Dungeon ? TEXT("DUNGEON")
                    : TEXT("AUTO BATTLE"),
          800, 767, 17, Gold, true, true, 175);
    Atlas.Coverage = 1.f;
    QuestEnamel::LabelWings(Atlas);
    DrawCommands(Atlas, Book);
    if (Reviewing && !AnimatedReview)
    {
        if (HitTime >= ContactTime && HitTime < .85 && (!Fish || !Arrived))
            Label(Count(Strike) + (Critical ? TEXT("!") : TEXT("")), 1010, 336 - HitTime * 94, Critical ? 48 : 38,
                  Critical ? Gold : Paper, true);
        if (HurtTime >= ContactTime && HurtTime < .85 && !Fish)
            Label(TEXT("-") + Count(Hurt), 559, 270 - HurtTime * 94, 34, {1, .39, .24}, true);
    }
    else if ((!Fish || !Arrived) && QuestPreferences::Value(QuestPreferences::Option::Numbers))
    {
        using QuestCombat::EKind;
        for (const auto &Mark : Numbers)
        {
            const double Age = PresentTime - Mark.At;
            const bool Win = Mark.Kind == EKind::Award;
            const double Life = Mark.Lifetime();
            if (Age < 0 || Age >= Life)
                continue;
            const bool Taken = Mark.Kind == EKind::Hurt;
            const bool Heal = Mark.Kind == EKind::Heal;
            const bool Deflect = Mark.Kind == EKind::Return;
            const bool Guard = Mark.Kind == EKind::Blocked;
            const bool Big = Mark.Kind == EKind::Critical;
            if (QuestPreferences::Value(QuestPreferences::Option::Numbers) == 2 && !Big && !Heal && !Guard)
                continue;
            const bool Left = Taken || Heal;
            const double P = Age / Life;
            const double Jump = FMath::SmoothStep(.0,.065,Age) * (1 - FMath::SmoothStep(.065,.16,Age));
            const auto N = Count(Mark.Amount);
            FString Caption = Guard ? TEXT("BLOCKED") : Win ? TEXT("+") + N + TEXT(" XP")
                          : Heal ? TEXT("+") + N : Taken ? TEXT("-") + N
                          : Deflect ? N + TEXT("  RETURN") : Big ? N + TEXT("!") : N;
            Tint Dye = Win || Big ? Gold : Guard || Deflect ? Blue : Heal ? Jade : Taken ? Tint(1,.35,.19) : Paper;
            Dye.A = (1 - FMath::SmoothStep(.63,1.,P)) * (1 - WorldFade);
            const double Traveller = Left ? 1.46 * WalkPath.Offset(Travel).Y : 0.;
            auto Point = Mark.Position(P, Traveller);
            // Keep the floating numbers below the objective, even on stacked hits.
            if (RibbonRight && Point.X - (Win ? 145 : 84) < RibbonRight)
                Point.Y = FMath::Max(Point.Y, 258.);
            // The name of a new land keeps its place in the sky. Numbers that
            // appear with it rise below it, and what was won stays below those.
            if (Shore.Zone == LastScene.X && LastScene.Z == 0 && Shore.Named(Clock - Age))
                Point.Y += Win ? 279. : 160.;
            const double Size = Win || Guard || Deflect ? 26 : Big ? 43 : 34;
            Label(Caption, Point.X, Point.Y, Fit(Caption, Size * (1 + .157 * Jump), Win ? 290 : 168),
                  Dye, true, true, 0, true);
        }
    }
    if (ShowCatch)
    {
        Trials::Memory StaticMenu;
        Trials::Board Card(Canvas, Typeface, Run.Frame, StaticMenu, Clock, Run.Number(TEXT("tickMs"))*.001, TEXT("landed"));
        Expedition::Landed(Card,Notice,NoticeTime);
    }
    else if (ShowNotice())
    {
        if (Dungeon)
        {
            Trials::Memory StaticMenu;
            Trials::Board Card(Canvas, Typeface, Dungeon, StaticMenu, Clock, Run.Number(TEXT("tickMs"))*.001, TEXT("caption"));
            Expedition::RoomNotice(Card, Notice, NoticeTime);
        }
        else
        {
            const double Width=FMath::Clamp(Notice.Len()*12.+65,400.,1060.);
            Tint Ground = Ink, Letter = Gold;
            if (NoticeExit != QuestCombat::ENoticeExit::None)
            {
                Ground.A *= 1 - WorldFade;
                Letter.A *= 1 - WorldFade;
            }
            const double Y = RibbonRight > 800 - Width * .5 ? 264 : 190;
            Box(800 - Width * .5, Y - 23, Width, 46, Ground);
            Label(Notice, 800, Y, Fit(Notice,21,Width-45),Letter,true);
        }
    }
    if (LiveReceipt && !Sheet && !LivePanel)
    {
        Trials::Memory StaticMenu;
        Trials::Board Claim(Canvas, Typeface, LiveReceipt, StaticMenu, Clock, Run.Number(TEXT("tickMs")) * .001,
                            TEXT("receipt"));
        Claim.Receipt();
#if !UE_BUILD_SHIPPING
        if (ProbeMode == TEXT("Victories") && LiveReceipt->GetNumberField(TEXT("remaining")) > 0.)
        {
            ProbeClaim = LiveReceipt;
            ProbeClaimAt = FPlatformTime::Seconds();
        }
#endif
    }
    if (auto Panel = Run.Object(TEXT("panel")))
    {
        const Trials::List *Area = nullptr, *Rows = nullptr;
        if (!Panel->TryGetArrayField(TEXT("bounds"), Area) || Area->Num() != 4 ||
            !Panel->TryGetArrayField(TEXT("runs"), Rows))
        {
            Box(425,379,750,142,Ink);
            Label(TEXT("This screen could not be displayed."),800,421,25,Paper,true);
            QuestEnamel::Prompts(Atlas, TEXT("[Esc]   Back"), 800, 472, 19, Gold, true);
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

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestStepCueTest, "Quest.HUD.MainQuest",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestStepCueTest::RunTest(const FString &Parameters)
{
    FQuestStepCue Cue;
    TestFalse(TEXT("Load silently"), Cue.Observe(TEXT("Aspen"), false, true, 0));
    TestFalse(TEXT("Underway"), Cue.Observe(TEXT("Aspen"), true, false, 1));
    TestTrue(TEXT("New player step"), Cue.Observe(TEXT("Aspen"), false, true, 2));
    TestFalse(TEXT("No repeat"), Cue.Observe(TEXT("Aspen"), false, true, 3));
    TestEqual(TEXT("No extension"), Cue.Since, 2.);
    Cue.Observe(TEXT("Aspen"), true, false, 4);
    TestFalse(TEXT("Hero change"), Cue.Observe(TEXT("Rowan"), false, true, 5));
    Cue.Observe(TEXT("Rowan"), true, false, 6);
    Cue.Observe(TEXT("Rowan"), false, false, 7);
    TestFalse(TEXT("Detour is silent"), Cue.Observe(TEXT("Rowan"), false, true, 8));
    return true;
}
#endif

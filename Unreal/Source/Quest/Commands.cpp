#include "Meadow.h"
#include "Enamel.h"
#include "GameplayAudio.h"
#include "Preferences.h"
#include "QuestUserSettings.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"

extern ENGINE_API float GAverageFPS;
extern ENGINE_API float GAverageMS;

using namespace Trials;
using QuestControls::FScreen;

namespace
{
struct FCommand
{
    FString Label, Key, Press;
    int Waiting = 0;
};

// One small silhouette per place, readable at 34 units.
void Icon(Board &B, const FString &Name, P Q, C Hue)
{
    const C Lit = Mix(Hue, Ivory, .55), Low = Mix(Hue, Coal, .45);
    auto At = [Q](double X, double Y) { return Q + P(X, Y); };
    if (Name == TEXT("Hero"))
    {
        B.Tri(At(-9, -2), At(0, -13), At(0, -2), Lit, Lit, Hue);
        B.Tri(At(9, -2), At(0, -13), At(0, -2), Hue, Lit, Low);
        B.Quad(At(-9, -2), At(-3, -2), At(-3, 11), At(-7, 7), Hue);
        B.Quad(At(9, -2), At(3, -2), At(3, 11), At(7, 7), Low);
        B.Box(Q.X - 9, Q.Y - 3, 18, 3, Lit);
    }
    else if (Name == TEXT("Journey"))
    {
        B.Ring(Q, 11, Low, 2, 28);
        B.Tri(At(-3.5, 0), At(0, -11), At(3.5, 0), Lit, Lit, Hue);
        B.Tri(At(-3.5, 0), At(0, 11), At(3.5, 0), Low);
    }
    else if (Name == TEXT("Achievements"))
    {
        B.Quad(At(-7, -10), At(7, -10), At(4, 2), At(-4, 2), Hue);
        for (double S : {-1., 1.})
            B.Arc(At(S * 8, -6), 4, 0, Tau, Low, 2, 16);
        B.Box(Q.X - 1.5, Q.Y + 1, 3, 6, Lit);
        B.Box(Q.X - 6, Q.Y + 7, 12, 3.5, Hue);
    }
    else if (Name == TEXT("Challenges"))
        for (double S : {-1., 1.})
        {
            B.Stroke(At(-9 * S, 9), At(9 * S, -10), S > 0 ? Lit : Hue, 3.4);
            B.Stroke(At(-9 * S - 1, 2), At(-2 * S, 9), Low, 3);
        }
    else if (Name == TEXT("Prestige"))
    {
        B.Tri(At(-11, 8), At(-10, -7), At(0, 8), Hue);
        B.Tri(At(11, 8), At(10, -7), At(0, 8), Low);
        B.Tri(At(-7, 8), At(0, -12), At(7, 8), Lit, Lit, Hue);
        B.Box(Q.X - 11, Q.Y + 7, 22, 3.4, Lit);
    }
    else if (Name == TEXT("Haven"))
    {
        B.Tri(At(-12, -1), At(0, -12), At(12, -1), Lit, Lit, Hue);
        B.Box(Q.X - 8, Q.Y - 1, 16, 11, Hue);
        B.Box(Q.X - 2.5, Q.Y + 3, 5, 7, Night);
    }
    else if (Name == TEXT("Soulforge"))
    {
        B.Quad(At(-12, -7), At(10, -7), At(5, 0), At(-5, 0), Lit);
        B.Quad(At(-3, 0), At(4, 0), At(7, 9), At(-6, 9), Hue);
        B.Box(Q.X - 8, Q.Y + 8, 17, 3, Low);
    }
    else if (Name == TEXT("Stormglass"))
    {
        B.Tri(At(3, -13), At(-7, 2), At(1, 1), Lit, Hue, Hue);
        B.Tri(At(-3, 13), At(7, -2), At(-1, -1), Low, Hue, Lit);
    }
    else if (Name.StartsWith(TEXT("The Deep")) || Name.StartsWith(TEXT("Deep")))
        for (int I = 0; I < 3; ++I)
            B.Quad(At(-11 + I * 4, -9 + I * 7), At(11 - I * 4, -9 + I * 7), At(8 - I * 4, -4 + I * 7), At(-8 + I * 4, -4 + I * 7),
                   I == 0 ? Lit : I == 1 ? Hue : Low);
    else if (Name == TEXT("Ascension"))
        for (int I = 0; I < 3; ++I)
            for (double S : {-1., 1.})
                B.Stroke(At(0, -9 + I * 7), At(S * 9, -2 + I * 7), I == 0 ? Lit : I == 1 ? Hue : Low, 3.2);
    else if (Name == TEXT("Loom"))
        for (int I = 0; I < 3; ++I)
            B.Ring(Q + Ray(Tau * (I / 3. - .25)) * 5, 7, I ? Hue : Lit, 2, 24);
    else
        for (int I = -1; I <= 1; ++I)
            B.Box(Q.X - 10, Q.Y + I * 6 - 1.3, 20, 2.6, I < 0 ? Lit : Hue);
}
} // namespace

// The bar along the bottom of the road. Places appear in it as Quest
// discovers them, and it takes the pointer, the arrows or a controller.
void AMeadowHUD::DrawCommands(Board &B, const View &Book)
{
    TArray<FCommand> Row = {{TEXT("Hero"), TEXT("C")}, {TEXT("Journey"), TEXT("J")}};
    const FString Actions = Run.Text(TEXT("actions"));
    int At = 0;
    while ((At = Actions.Find(TEXT("["), ESearchCase::CaseSensitive, ESearchDir::FromStart, At)) != INDEX_NONE)
    {
        const int End = Actions.Find(TEXT("]"), ESearchCase::CaseSensitive, ESearchDir::FromStart, At);
        if (End == INDEX_NONE)
            break;
        const int Next = Actions.Find(TEXT("["), ESearchCase::CaseSensitive, ESearchDir::FromStart, End);
        Row.Add({Actions.Mid(End + 1, (Next == INDEX_NONE ? Actions.Len() : Next) - End - 1).TrimStartAndEnd(),
                 Actions.Mid(At + 1, End - At - 1)});
        At = End;
    }
    Row.Add({TEXT("Menu"), TEXT("Esc"), TEXT("Menu:Open")});
    for (FCommand &Command : Row)
    {
        if (Command.Key == TEXT("D"))
        {
            // Quest renames this place after what waits there. Here a place
            // keeps its name, and the badge says that somebody is back.
            const View *Below = nullptr;
            if (Book && Book->TryGetObjectField(TEXT("deep"), Below))
                Command.Waiting = (*Below)->GetIntegerField(TEXT("reports")) + (*Below)->GetIntegerField(TEXT("events"));
            Command.Label = TEXT("The Deep");
        }
        const auto Caps = QuestControls::Caps(Command.Key);
        if (Command.Press.IsEmpty() && Caps.Num())
            Command.Press = Caps[0].Press;
        if (Caps.Num())
            Command.Key = QuestControls::Caption(Caps[0]);
        if (Book && Command.Label == TEXT("Challenges"))
            Command.Waiting = Book->GetIntegerField(TEXT("challenges"));
        if (Book && Command.Label == TEXT("Achievements"))
            Command.Waiting = Book->GetIntegerField(TEXT("pending"));
    }
    auto *Screen = FScreen::Painting();
    const bool Pad = Screen && Screen->Controller();
    if (Pad)
        Screen->Repeat(false, true);
    if (Screen)
    {
        Screen->Offer(TEXT("Text:c"), EKeys::Gamepad_FaceButton_Left);
        Screen->Offer(TEXT("Text:j"), EKeys::Gamepad_Special_Left);
        for (const FCommand &Command : Row)
            if (Command.Label == TEXT("Challenges"))
                Screen->Offer(Command.Press, EKeys::Gamepad_FaceButton_Top);
    }
    const double Pitch = FMath::Min(122., 1500. / Row.Num());
    for (int I = 0; I < Row.Num(); ++I)
    {
        const FCommand &Command = Row[I];
        const double X = 800 + (I - (Row.Num() - 1) * .5) * Pitch;
        QuestControls::FTouch Touch;
        if (Screen)
        {
            QuestControls::FTarget Target;
            Target.Area = FBox2D(P(X - Pitch * .5 + 1, 843), P(X + Pitch * .5 - 1, 899));
            Target.Press = Command.Press;
            Target.Ring = true;
            Touch = Screen->Add(Target);
        }
        const bool Lit = Touch.Over || (Screen && Screen->Focused(Command.Press));
        const P Q(X, 862 + (Touch.Down ? 1.5 : 0.));
        if (Lit)
        {
            B.Light(Q + P(0, 8), Pitch * .62, 40, A(Sun, .3));
            B.Fade(X - Pitch * .5 + 6, 842, Pitch - 12, 3, Sun, Brass);
        }
        B.Disc(Q + P(0, 1), 20, Coal, 32);
        QuestEnamel::Band(B, Q, 19, 2.4, Lit ? QuestEnamel::High : QuestEnamel::Edge, 32);
        B.Disc(Q, 16, Lit ? Dye(0x31495f) : Dye(0x15253a), 32);
        Icon(B, Command.Label, Q, Lit ? Sun : Dye(0xd9ac62));
        if (Command.Label == TEXT("Journey") && (QuestCue.Automatic || !QuestCue.PlayerStep.IsEmpty()))
        {
            const P Mark = Q + P(-20, -7);
            B.Disc(Mark, 12, Coal);
            const double Age = Clock - QuestCue.Since;
            if (!QuestCue.Automatic && Age >= 0. && Age < 2. && !QuestPreferences::ReducedMotion())
                B.Light(Mark, 30, 27, A(Sun, .6 * FMath::Sin(UE_DOUBLE_PI * Age / 2.)));
            QuestEnamel::JourneyMark(B, Mark, QuestCue.Automatic);
        }
        FString Label = Command.Label;
        B.Text(Label, X, 889, 15, Lit ? Ivory : Dye(0xcbd8dc), true, true, Pitch - 6);
        const FKey Button = Pad ? Command.Press == TEXT("Menu:Open") ? EKeys::Gamepad_Special_Right : Screen->Button(Command.Press)
                                : EKeys::Invalid;
        if (Pad && Lit)
            QuestEnamel::Glyph(B, Screen->Confirm(), Q + P(29, -6), 13);
        else if (Button.IsValid())
            QuestEnamel::Glyph(B, Button, Q + P(29, -6), 10);
        else if (!Pad)
        {
            const double W = FMath::Max(19., B.TextWidth(Command.Key, 15, true) + 8);
            B.Fade(X + 21, 846, W, 19, A(Coal, .85), A(Coal, .6));
            B.Text(Command.Key, X + 21 + W * .5, 856, 15, Dye(0xc8a873), true, true, W - 2);
        }
        if (Command.Waiting > 0)
        {
            const P Mark = Q + P(-19, -9);
            B.Disc(Mark, 10, Coal, 20);
            B.Disc(Mark, 8.4, QuestEnamel::Garnet, 20);
            B.Text(FString::FromInt(FMath::Min(Command.Waiting, 99)), Mark.X, Mark.Y, 15, Ivory, true, true, 15);
        }
    }
    B.Flush();
}

FQuestMenu::EPlace AMeadowHUD::MenuPlace() const
{
    using EPlace = FQuestMenu::EPlace;
    const auto Panel = Run.Frame ? Run.Object(TEXT("panel")) : nullptr;
    if (!Panel)
        return EPlace::Field;
    const View *Lobby = nullptr;
    if (!Panel->TryGetObjectField(TEXT("lobby"), Lobby))
        return EPlace::Panel;
    bool Guarded = false, First = false;
    (*Lobby)->TryGetBoolField(TEXT("readOnly"), Guarded);
    (*Lobby)->TryGetBoolField(TEXT("firstLaunch"), First);
    const FString Page = (*Lobby)->GetStringField(TEXT("page"));
    return Guarded || (First && Page == TEXT("create")) ? EPlace::Entry
           : Page == TEXT("heroes")                     ? EPlace::Roster
                                                        : EPlace::Panel;
}

// Freeze a timed board with Quest's own first Escape, when the player has
// gone away from it. A second Escape would give the challenge up.
bool AMeadowHUD::PauseBoard(TArray<FString> &Pending)
{
    const auto Panel = Run.Frame ? Run.Object(TEXT("panel")) : nullptr;
    const View *Game = nullptr;
    if (!Panel || !Panel->TryGetObjectField(TEXT("board"), Game))
        return false;
    bool Waiting = true, Forfeit = false;
    FString Outcome;
    (*Game)->TryGetBoolField(TEXT("waiting"), Waiting);
    (*Game)->TryGetBoolField(TEXT("forfeit"), Forfeit);
    (*Game)->TryGetStringField(TEXT("outcome"), Outcome);
    if (Waiting || Forfeit || !Outcome.IsEmpty() || (*Game)->HasField(TEXT("alert")))
        return false;
    Pending.AddUnique(TEXT("Escape"));
    return true;
}

void AMeadowHUD::UseMenu(UQuestViewport &Keys)
{
    QuestPreferences::Tick();
    Keys.Poll(FPlatformTime::Seconds());
#if QUEST_DEBUG_MENU
    Keys.Playtesting = FQuestDebug::In(Run.Frame).IsValid();
    if (!GameMenu.IsOpen())
        GameMenu.Playtesting = Keys.Playtesting;
    // A scene that is to hold one moment has to stand first. Making it can take most of a minute.
    if (!Film || Cinema::Direction().Hold < 0. || (Screening != EScreening::Building && Screening != EScreening::Dimming))
        Tester.Follow(Keys, *this);
#endif
    TArray<FString> Rest;
    bool Pause = false;
    for (const FString &Command : TArray<FString>(MoveTemp(Keys.Commands)))
    {
        if (QuestPreferences::TrialLeft() > 0.)
        {
            if (Command == TEXT("Enter"))
                QuestPreferences::KeepWindow();
            // The window can regain focus before the next frame polls FApp.
            if (Command == TEXT("Escape") ||
                (PLATFORM_WINDOWS && Command == TEXT("Menu:Away") && UQuestUserSettings::Get().TestingHDR()))
                QuestPreferences::RestoreWindow();
        }
        else if (Command == TEXT("Menu:Away") || Command == TEXT("Menu:Lost"))
        {
            GameMenu.CancelCheck();
            Pause = true;
        }
#if QUEST_DEBUG_MENU
        else if (Command.StartsWith(TEXT("Debug:")))
        {
            GameMenu.Close();
            Rest.Add(Command);
        }
        else if (Command.StartsWith(TEXT("Menu:")) && FQuestDebug::IsOpen(Run.Frame))
            Rest.Add(TEXT("Debug:Close"));
#endif
        else if (GameMenu.IsOpen() && Command != TEXT("Quit"))
            GameMenu.Take(Command, GetWorld(), Rest);
        else if (FilmHasKeys() || !Command.StartsWith(TEXT("Menu:")))
            Rest.Add(Command);
        else if (Command == TEXT("Menu:Start") || Command == TEXT("Menu:Open"))
        {
            // On a running board Menu means pause. Opening the menu as well
            // would let TakeKey consume Quest's Escape as a menu dismissal.
            if (Command == TEXT("Menu:Start") && PauseBoard(Rest))
                continue;
            Pause = true;
            // Keep the rows under the pointer even if an award opens behind them.
            GameMenu.Place = MenuPlace();
            GameMenu.Open();
            QuestAudio::Cue(GetWorld(), TEXT("UiAccept"));
        }
    }
    Keys.Commands = MoveTemp(Rest);
    if (Pause)
        PauseBoard(Keys.Commands);
    GameMenu.CheckAfterDrawing();
    QuestPreferences::FollowPlay(!Pause && !GameMenu.IsOpen() && !Film && !Sheet && !Reviewing && !Studying &&
                                 !Shore.Quiet && Run.Frame && !Run.Object(TEXT("panel")));
    Keys.Listening = GameMenu.IsListening();
}

// True when the key opened or used a menu instead of reaching Quest.
bool AMeadowHUD::TakeKey(FString &KeyName)
{
    // Send a confirmed request through the ordered session queue. Only
    // the resulting quit flag may close the game after the final save.
    if (KeyName == TEXT("Quit"))
        return !GameMenu.ConsumeQuit();
#if QUEST_DEBUG_MENU
    if (TakeDebug(KeyName))
        return true;
#endif
    if (GameMenu.IsOpen())
    {
        TArray<FString> Rest;
        GameMenu.Take(KeyName, GetWorld(), Rest);
        if (auto *Keys = Cast<UQuestViewport>(GetWorld()->GetGameViewport()))
            Keys->Commands.Append(Rest);
        return true;
    }
    if (KeyName.StartsWith(TEXT("Menu:")))
        return true;
    if (TakeHerald(KeyName))
        return true;
    // Any press ends a scene in the Deep. Quest has already settled the mission.
    if (SkipDeepScene())
        return true;
    if (TakeDeepKey(KeyName))
        return true;
    if (KeyName.StartsWith(TEXT("Sheet:")))
    {
        if (Sheet)
            SheetPage = FMath::Clamp(FCString::Atoi(*KeyName + 6), 0, 4);
        return true;
    }
    const auto Place = MenuPlace();
    if (KeyName == TEXT("Leave"))
    {
        // An award may have opened a panel in the meantime. Escape would
        // only close that.
        KeyName = TEXT("Escape");
        return Place != FQuestMenu::EPlace::Field;
    }
    if (KeyName != TEXT("Escape") || Sheet || HiddenUI || Place == FQuestMenu::EPlace::Panel)
        return false;
    GameMenu.Place = Place;
    GameMenu.Open();
    QuestAudio::Cue(GetWorld(), TEXT("UiAccept"));
    return true;
}

void AMeadowHUD::DrawMenu()
{
#if QUEST_DEBUG_MENU
    DrawDebug();
#endif
    auto *Screen = FScreen::Painting();
    const bool Trial = QuestPreferences::TrialLeft() > 0.;
    const bool Counts = QuestPreferences::Value(QuestPreferences::Option::Counter) || GameMenu.ShowsSettings();
    if (!GameMenu.IsOpen() && !Trial && !Counts)
        return;
    static const View Blank = MakeShared<FJsonObject>();
    Memory Still;
    Board B(Canvas, Typeface, Blank, Still, Clock, .1, TEXT("menu"));
    if (Screen && (GameMenu.IsOpen() || Trial))
    {
        Screen->Mute(false);
        Screen->Cover();
    }
    if (GameMenu.IsOpen())
    {
        GameMenu.Warning.Reset();
        if (Run.Frame)
            Run.Frame->TryGetStringField(TEXT("saveWarning"), GameMenu.Warning);
        const View *Game = nullptr;
        FString Outcome;
        const auto Panel = Run.Frame ? Run.Object(TEXT("panel")) : nullptr;
        const auto Journal = Run.Frame ? Run.Object(TEXT("journal")) : nullptr;
        const bool Roster = Panel && (Panel->HasField(TEXT("lobby")) || Panel->HasField(TEXT("accounts")));
        GameMenu.PendingChallenges = Journal && !Roster ? Journal->GetIntegerField(TEXT("challenges")) : 0;
        GameMenu.Contest = Panel && Panel->TryGetObjectField(TEXT("board"), Game) &&
                       (*Game)->TryGetStringField(TEXT("outcome"), Outcome) && Outcome.IsEmpty();
        GameMenu.Draw(B);
    }
    if (Counts && GAverageFPS >= .5f)
    {
        const bool Detail = QuestPreferences::Value(QuestPreferences::Option::Counter) == 2;
        const int Generated = Detail ? QuestPreferences::GeneratedFPS() : 0;
        const FString Measured = Generated ? QuestPreferences::FrameCounts() : FString();
        const double Width = !Measured.IsEmpty() ? 626 : Generated ? 488 : Detail ? 324 : 64;
        FString Stats = FString::Printf(TEXT("%d fps"), FMath::RoundToInt32(GAverageFPS));
        if (!Measured.IsEmpty())
            Stats = Measured;
        else if (Generated)
            Stats = FString::Printf(TEXT("%d rendered/s   ·   %d generated/s"), FMath::RoundToInt32(GAverageFPS), Generated);
        if (Detail)
            Stats += FString::Printf(TEXT("   ·   %.1f ms   ·   World %d%%"), GAverageMS, QuestPreferences::LiveScale());
        B.Box(2, 2, Width, 23, A(Coal, .72));
        B.Text(Stats, 2 + Width * .5, 13, 15, Green, true, true, Width - 4);
    }
    if (Trial)
    {
        if (Screen)
            Screen->Cover();
        FQuestMenu::DrawTrial(B);
    }
    B.Flush();
}

#if !UE_BUILD_SHIPPING
// A still can ask for a menu, a pointer or a controller. These fields exist
// only in review files, never in a frame from Quest.
void AMeadowHUD::ReviewControls()
{
    auto *Keys = Cast<UQuestViewport>(GetWorld()->GetGameViewport());
    if (!Keys)
        return;
    bool Pad = false;
    FString Name;
    const List *Place = nullptr;
    Run.Frame->TryGetBoolField(TEXT("reviewPad"), Pad);
    Run.Frame->TryGetStringField(TEXT("reviewMenu"), Name);
    Keys->TryPoint({-50, -50});
    if (Pad)
        Keys->Screen.WakePad({});
    if (Run.Frame->TryGetArrayField(TEXT("reviewPoint"), Place) && Place->Num() == 2)
        Keys->TryPoint({(*Place)[0]->AsNumber(), (*Place)[1]->AsNumber()});
    GameMenu.Close();
    GameMenu.Place = MenuPlace();
    const TCHAR *Pages[] = {TEXT("Display"), TEXT("Graphics"), TEXT("Audio"), TEXT("Controls"), TEXT("Comfort")};
    for (int I = 0; I < int(UE_ARRAY_COUNT(Pages)); ++I)
        if (Name == Pages[I])
            GameMenu.ShowSettings(QuestPreferences::EPage(I));
    if (Name == TEXT("Game"))
        GameMenu.Open();
    if (Name == TEXT("Keyboard"))
        GameMenu.Open(FQuestMenu::EPage::Keyboard);
    if (Name == TEXT("Quit"))
        GameMenu.Open(FQuestMenu::EPage::Quit);
}
#endif

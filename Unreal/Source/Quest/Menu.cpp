#include "Menu.h"
#include "QuestXeFG.h"
#include "QuestUserSettings.h"
#include "ChartCreation.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Misc/App.h"
#include "Enamel.h"
#include "GameplayAudio.h"
#include "Misc/ScopeExit.h"

using namespace Trials;
using namespace QuestPreferences;
using QuestControls::FScreen;
using QuestControls::FTarget;

namespace
{
constexpr double CompareSeconds = 30.;
constexpr double Left = 897., Width = 636.;

// Native handles can send many snapped values during one drag. Keep
// distinct key and button nudges audible, and never layer over a chime.
bool SliderTick(int Before, int After, bool Absolute, double Now, double &Next)
{
    if (Before == After || (Absolute && Now < Next))
        return false;
    Next = Now + .15;
    return true;
}

struct FShortcut
{
    const TCHAR *Label;
    FKey Key;
};
const TArray<FShortcut> &Shortcuts()
{
    static const TArray<FShortcut> List = {
        {TEXT("Hero"), EKeys::C},          {TEXT("Journey"), EKeys::J},      {TEXT("Achievements"), EKeys::A},
        {TEXT("Challenges"), EKeys::Tab},  {TEXT("Prestige"), EKeys::P},     {TEXT("Haven"), EKeys::H},
        {TEXT("Soulforge"), EKeys::S},     {TEXT("Stormglass"), EKeys::G},   {TEXT("The Deep"), EKeys::D},
        {TEXT("Ascension"), EKeys::U},     {TEXT("Loom"), EKeys::L},         {TEXT("Hide interface"), EKeys::F2},
        {TEXT("Confirm"), EKeys::Enter},   {TEXT("Choose"), EKeys::SpaceBar}, {TEXT("Up"), EKeys::Up},
        {TEXT("Down"), EKeys::Down},       {TEXT("Left"), EKeys::Left},      {TEXT("Right"), EKeys::Right}};
    return List;
}
constexpr int KeyRows = 9;

FTarget Zone(double X, double Y, double W, double H, const FString &Press,
             FTarget::EKind Kind = FTarget::EKind::Button)
{
    FTarget T;
    T.Area = FBox2D(P(X, Y), P(X + W, Y + H));
    T.Press = Press;
    T.Kind = Kind;
    return T;
}

void Heading(Board &B, const TCHAR *Small, const FString &Title)
{
    B.Text(Small, 896, 94, 16, Sun, false, true, 637, 108);
    B.Text(Title, 894, 148, 44, Ivory, false, true, 637);
    B.Rule(898, 200, 635);
}

void Chevron(Board &B, P Q, double Way, C Ink)
{
    B.Stroke(Q + P(-5 * Way, -9), Q + P(5 * Way, 0), Ink, 3.2);
    B.Stroke(Q + P(-5 * Way, 9), Q + P(5 * Way, 0), Ink, 3.2);
}
} // namespace

// Sample the real field with the game clock, enemies and effects running.
// Unreal's true time includes the player's frame cap and any stalls.
class FQuestSceneCheck final : public IPerformanceDataConsumer
{
  public:
    double Warmup = 1., Elapsed = 0.;
    static constexpr double Duration = 10.;
    FIntPoint Size = FIntPoint::ZeroValue;
    uint32 Output = 0;
    int Goal = 0;
    TArray<float> FrameMS;
    bool Interrupted = false;

    bool Matches(FIntPoint CurrentSize, uint32 CurrentOutput, int CurrentGoal) const
    {
        return !Interrupted && CurrentSize == Size && CurrentOutput == Output && CurrentGoal == Goal;
    }

    void StartCharting() override { FrameMS.Reserve(1200); }
    void StopCharting() override {}
    void ProcessFrame(const FFrameData &Frame) override
    {
        const double Delta = Frame.TrueDeltaSeconds;
        if (!FMath::IsFinite(Delta) || Delta <= 0. || Delta > 2.)
        {
            Interrupted = true;
            return;
        }
        if (Warmup > 0.)
        {
            Warmup -= Delta;
            return;
        }
        Elapsed += Delta;
        FrameMS.Add(float(1000. * Delta));
    }
    void Restart()
    {
        Warmup = 1.;
        Elapsed = 0.;
        FrameMS.Reset();
        Interrupted = false;
    }
    double FPS() const { return Elapsed > 0. && !Interrupted ? FrameMS.Num() / Elapsed : 0.; }
    double SlowFrame()
    {
        FrameMS.Sort();
        return FrameMS[FMath::CeilToInt32(.95 * FrameMS.Num()) - 1];
    }
};

FQuestMenu::~FQuestMenu()
{
    StopSample();
}

void FQuestMenu::StartSample()
{
    Sample = MakeShared<FQuestSceneCheck>();
    Sample->Size = GEngine->GameViewport->Viewport->GetSizeXY();
    Sample->Output = UQuestUserSettings::Get().DisplayRevision();
    Sample->Goal = RenderTarget();
    GEngine->AddPerformanceDataConsumer(Sample);
}

void FQuestMenu::StopSample()
{
    if (Sample && GEngine)
        GEngine->RemovePerformanceDataConsumer(Sample);
    Sample.Reset();
}

void FQuestMenu::CancelCheck()
{
    if (Comparing())
    {
        StopSample();
        EndComparison(false);
        Page = EPage::Settings;
    }
    if (Page == EPage::Checking)
    {
        StopSample();
        Page = EPage::Settings;
    }
}

void FQuestMenu::Open(EPage First)
{
    CancelCheck();
    Page = First;
    Quit = EQuit::Hidden;
    Item = Row = Key = 0;
    Listening = false;
    Refused.Reset();
}

void FQuestMenu::Close()
{
    CancelCheck();
    Page = EPage::Closed;
    Listening = false;
}

void FQuestMenu::ShowSettings(QuestPreferences::EPage At, int Selected)
{
    CancelCheck();
    Page = EPage::Settings;
    Section = At;
    Row = Selected;
}

TArray<FQuestMenu::EItem> FQuestMenu::Items() const
{
#if QUEST_DEBUG_MENU
    // A tester needs these more than the wiki.
    if (Playtesting && Place == EPlace::Field)
        return {EItem::Resume, EItem::Settings, EItem::Playtest, EItem::Heroes, EItem::Report, EItem::Quit};
    if (Playtesting)
        return {EItem::Resume, EItem::Settings, EItem::Playtest, EItem::Report, EItem::Quit};
#endif
    if (Place == EPlace::Field)
        return {EItem::Resume, EItem::Settings, EItem::Heroes, EItem::Wiki, EItem::Report, EItem::Quit};
    if (Place == EPlace::Roster)
        return {EItem::Resume, EItem::Settings, EItem::Wiki, EItem::Report, EItem::Quit};
    return {EItem::Resume, EItem::Settings, EItem::Quit};
}

TArray<const FOption *> FQuestMenu::Rows() const
{
    TArray<const FOption *> List;
    for (const FOption &O : Options())
        if (O.Page == Section && (O.Name != Option::Strength || Value(Option::Vision)) &&
            (!PLATFORM_WINDOWS || O.Name != Option::Generation || FQuestXeFG::Find()) &&
            ((O.Name != Option::Peak && O.Name != Option::White && O.Name != Option::Brightness &&
              O.Name != Option::Resolution && O.Name != Option::XeSSMode) || Offered(O.Name)))
            List.Add(&O);
    return List;
}

void FQuestMenu::Turn(int By)
{
    constexpr int Count = int(QuestPreferences::EPage::Count);
    Section = QuestPreferences::EPage((int(Section) + By + Count) % Count);
    Row = 0;
}

void FQuestMenu::Perform(EItem Chosen, TArray<FString> &Out)
{
    if (Chosen == EItem::Settings)
    {
        ShowSettings(QuestPreferences::EPage::Display);
        return;
    }
    if (Chosen == EItem::Quit)
    {
        Page = EPage::Quit;
        Quit = EQuit::Hidden;
        return;
    }
    Close();
#if QUEST_DEBUG_MENU
    if (Chosen == EItem::Playtest)
        Out.Add(TEXT("Debug:Open"));
#endif
    if (Chosen == EItem::Heroes)
        Out.Add(TEXT("Leave"));
    if (Chosen == EItem::Wiki)
        Out.Add(TEXT("Text:w"));
    if (Chosen == EItem::Report)
        Out.Add(TEXT("Text:!"));
}

void FQuestMenu::Bind(const FString &Name)
{
    const FKey Pressed(*Name);
    Listening = false;
    if (Pressed == EKeys::Escape)
        return;
    // The engine and the system keep these for themselves.
    const bool Function = Name.Len() > 1 && Name[0] == 'F' && FChar::IsDigit(Name[1]) && Pressed != EKeys::F2;
    if (!Pressed.IsValid() || Function || Pressed == EKeys::Tilde || Pressed == EKeys::CapsLock)
    {
        Refused = Pressed.GetDisplayName().ToString() + TEXT(" can’t be used as a shortcut.");
        return;
    }
    Swap(Shortcuts()[Key].Key, Pressed);
}

void FQuestMenu::Take(const FString &Command, UWorld *World, TArray<FString> &Out)
{
    // Keyboard, pointer and controller all commit here. Ignore hover, a
    // cancelled click and settings that are already at their limit.
    const auto OldPage = Page;
    const auto OldSection = Section;
    const int OldItem = Item, OldRow = Row, OldKey = Key, OldCount = Out.Num();
    const bool WasListening = Listening;
    bool Preview = false, Changed = false, Moved = false;
    ON_SCOPE_EXIT
    {
        // The speaker test and volume sliders have their own calibrated cue.
        // A command handed to Quest will sound when the new page is drawn.
        if (Preview || Out.Num() != OldCount)
            return;
        if ((WasListening && !Refused.IsEmpty()) || (Page == EPage::Quit && Page != OldPage))
            QuestAudio::Cue(World, TEXT("UiWarn"));
        else if (Page != OldPage || WasListening != Listening || Changed)
            QuestAudio::Cue(World, Page == EPage::Closed || Command.EndsWith(TEXT("Escape")) ? TEXT("UiBack") : TEXT("UiAccept"));
        else if (Moved || Section != OldSection || Row != OldRow || Item != OldItem || Key != OldKey)
            QuestAudio::Cue(World, TEXT("UiMove"));
    };
    if (Listening)
    {
        FString Name;
        if (Command.Split(TEXT("Key:"), nullptr, &Name))
            Bind(Name);
        else
            Listening = false; // Another device did something else.
        return;
    }
    Refused.Reset();
    TArray<FString> Words;
    Command.ParseIntoArray(Words, TEXT(":"));
    const bool Own = Words.Num() > 1 && Words[0] == TEXT("Menu");
    const FString Verb = Own ? Words[1] : Command;
    const int Number = Words.Num() > 2 ? FCString::Atoi(*Words[2]) : 0;
    const bool Back = Verb == TEXT("Escape");
    const int Down = Verb == TEXT("Down") ? 1 : Verb == TEXT("Up") ? -1 : 0;
    const int Across = Verb == TEXT("Right") ? 1 : Verb == TEXT("Left") ? -1 : 0;
    const bool Go = Verb == TEXT("Enter") || Verb == TEXT("SpaceBar") || Command == TEXT("Text: ");
    if (Own && (Verb == TEXT("Start") || Verb == TEXT("Open")))
    {
        Close();
        return;
    }
    if (Page == EPage::Game)
    {
        const auto List = Items();
        if (Back)
            Close();
        if (Down)
            Item = (Item + Down + List.Num()) % List.Num();
        const bool Pick = Own && Verb == TEXT("Row") && List.IsValidIndex(Number);
        if (Pick)
            Item = Number;
        if ((Go || Pick) && List.IsValidIndex(Item))
            Perform(List[Item], Out);
    }
    else if (Page == EPage::Quit)
    {
        if (Back)
            Page = EPage::Game;
        else if (Verb == TEXT("Enter") && Quit == EQuit::Shown)
        {
            Quit = EQuit::Confirmed;
            Out.Add(TEXT("Quit"));
        }
    }
    else if (Page == EPage::Keyboard)
    {
        const int Count = Shortcuts().Num();
        if (Back)
            Page = EPage::Settings;
        if (Down)
            Key = (Key / KeyRows) * KeyRows + (Key % KeyRows + Down + KeyRows) % KeyRows;
        if (Across)
            Key = (Key + KeyRows) % Count;
        if (Own && Verb == TEXT("Row"))
            Key = FMath::Clamp(Number, 0, Count - 1);
        if (Go || (Own && Verb == TEXT("Row")))
            Listening = true;
        if (Command.Equals(TEXT("Text:r"), ESearchCase::IgnoreCase))
            ResetKeys();
    }
    else if (Comparing())
    {
        if (Back || Go)
        {
            StopSample();
            EndComparison(Go && FPlatformTime::Seconds() < CompareUntil);
            Page = EPage::Settings;
        }
        else if (Across || (Own && Verb == TEXT("Choose") && Words.Num() == 4 && Words[2] == TEXT("Quality")))
        {
            const int Was = Value(Option::Quality);
            if (Across)
            {
                const auto Presets = ComparisonChoices();
                const int Index = Presets.Choices.IndexOfByPredicate([Was](const auto &Choice) { return Choice.Key == Was; });
                const int Count = Presets.Choices.Num();
                PreviewPreset(Presets.Choices[(FMath::Max(Index, 0) + Across + Count) % Count].Key);
            }
            else
                PreviewPreset(FCString::Atoi(*Words[3]));
            Changed = Was != Value(Option::Quality);
            if (Changed && Sample)
                Sample->Restart();
            CompareUntil = FPlatformTime::Seconds() + CompareSeconds;
        }
    }
    else if (Page == EPage::Checking)
    {
        if (Back)
            CancelCheck();
    }
    else if (Page == EPage::ConfirmGraphics)
    {
        if (Back || Verb == TEXT("Enter"))
        {
            if (!Back)
                Change(PendingOption, PendingValue == INDEX_NONE ? Find(Option::Quality).Default : PendingValue);
            Page = EPage::Settings;
        }
    }
    else if (Page == EPage::Settings)
    {
        if (Section == QuestPreferences::EPage::Comfort && Command.Equals(TEXT("Text:c"), ESearchCase::IgnoreCase))
        {
            Monochrome = !Monochrome;
            Changed = true;
            return;
        }
        const auto List = Rows();
        if (Back)
            Page = EPage::Game;
        if (Down)
            Row = (Row + Down + List.Num()) % List.Num();
        if (Verb == TEXT("Tab") || Verb == TEXT("BackTab"))
            Turn(Verb == TEXT("Tab") ? 1 : -1);
        if (Own && Verb == TEXT("Page"))
            Turn(Number);
        if (Own && Verb == TEXT("Tab"))
        {
            Section = QuestPreferences::EPage(FMath::Clamp(Number, 0, int(QuestPreferences::EPage::Count) - 1));
            Row = 0;
            return;
        }
        if (Command.Equals(TEXT("Text:r"), ESearchCase::IgnoreCase))
        {
            if (Section == QuestPreferences::EPage::Comfort)
                Monochrome = false;
            Reset(Section);
            Row = FMath::Min(Row, Rows().Num() - 1);
            return;
        }
        if (Own && Verb == TEXT("Row"))
            Row = Number;
        FName Name = List.IsValidIndex(Row) ? List[Row]->Name : NAME_None;
        int By = Across ? Across : Go ? 1 : 0;
        const bool Choose = Own && Verb == TEXT("Choose") && Words.Num() == 4;
        if (Choose || (Own && Words.Num() > 3 && (Verb == TEXT("Nudge") || Verb == TEXT("Set"))))
        {
            Name = *Words[2];
            Row = List.IndexOfByPredicate([Name](const FOption *O) { return O->Name == Name; });
            By = Verb == TEXT("Nudge") ? FCString::Atoi(*Words[3]) : 0;
        }
        if (!List.IsValidIndex(Row))
        {
            Row = 0;
            return;
        }
        const FOption &O = *List[Row];
        const int Was = O.Kind == EKind::Action ? 0 : Value(Name);
        const bool Set = Own && Verb == TEXT("Set") && Words.Num() > 3 && O.Kind == EKind::Level;
        if (Set || Choose || (O.Kind != EKind::Action && By && !(Go && O.Kind == EKind::Level)))
        {
            const int To = (Set || Choose) ? FCString::Atoi(*Words[3]) : NextValue(Name, By);
            if (ReplacesCustom(Name, To))
            {
                PendingOption = Name;
                PendingValue = To;
                Page = EPage::ConfirmGraphics;
            }
            else
                Change(Name, To);
        }
        if (O.Kind == EKind::Action && (Go || (Own && Verb == TEXT("Row"))))
        {
            if (Name == Option::CheckSystem)
            {
                Measurement.Reset();
                if (Place == EPlace::Field && GEngine->GameViewport && GEngine->GameViewport->Viewport)
                    StartSample();
                CheckReady = false;
                Page = EPage::Checking;
            }
            else if (Name == Option::Compare)
            {
                if (GEngine->GameViewport && GEngine->GameViewport->Viewport)
                    StartSample();
                OriginalPreset = PresetName(Value(Option::Quality));
                CompareUntil = FPlatformTime::Seconds() + CompareSeconds;
                Page = EPage::Comparing;
            }
            else if (Name == Option::Chime)
            {
                Preview = true;
                PlayChime(World, Name);
            }
            else
                Page = EPage::Keyboard;
        }
        const bool Loud = Name == Option::Master || Name == Option::Music || Name == Option::Effects || Name == Option::Film;
        if (Loud && (By || (Own && Verb == TEXT("Set"))))
        {
            Preview = true;
            if (Value(Name) != Was)
                PlayChime(World, Name);
        }
        else if (!Loud && O.Kind == EKind::Level)
            Moved = SliderTick(Was, Value(Name), Own && Verb == TEXT("Set"), FPlatformTime::Seconds(), NextSliderTick);
        else if (O.Kind == EKind::Choice)
            Changed = Value(Name) != Was;
    }
}

void FQuestMenu::DrawGame(Board &B)
{
    Heading(B, TEXT("QUEST     /     ACT I"), TEXT("Menu"));
    auto *Screen = FScreen::Painting();
    const auto List = Items();
    if (!List.IsValidIndex(Item))
        Item = 0; // A stale selection must never fall through to Quit.
    for (int I = 0; I < List.Num(); ++I)
    {
        const TCHAR *Name = TEXT("Resume"), *Note = Place == EPlace::Field ? TEXT("Return to the road") : TEXT("Go back");
        if (List[I] == EItem::Settings)
            Name = TEXT("Settings"), Note = TEXT("Display, graphics, audio, controls and comfort");
#if QUEST_DEBUG_MENU
        if (List[I] == EItem::Playtest)
            Name = TEXT("Playtest tools"), Note = TEXT("Jump ahead, change the hero, control time");
#endif
        if (List[I] == EItem::Heroes)
            Name = TEXT("Change hero"), Note = TEXT("Save and choose another hero");
        if (List[I] == EItem::Wiki)
            Name = TEXT("Wiki"), Note = TEXT("Read about Quest in your browser");
        if (List[I] == EItem::Report)
            Name = TEXT("Report an issue"), Note = TEXT("Tell us what went wrong");
        if (List[I] == EItem::Quit)
            Name = TEXT("Quit game"), Note = TEXT("Save and close Quest");
        const double Y = 232. + I * 84.;
        const bool Here = Item == I;
        const C Hue = Here ? Sun : Mute;
        QuestEnamel::Ribbon(B, Left, Y, Width, 70, Hue, Here);
        B.Gem({930, Y + 35}, 8, 11, Hue);
        B.Text(Name, 958, Y + 35, 26, Here ? Ivory : Mute, false, true, 220);
        B.Text(Note, 1190, Y + 36, 17, A(Mute, Here ? 1. : .72), false, false, 325);
        if (B.Touch(Zone(Left, Y, Width, 70, FString::Printf(TEXT("Menu:Row:%d"), I))).Over && Screen->Pointing())
            Item = I;
    }
    if (Place == EPlace::Field)
    {
        B.Disc({904, 772}, 4, Green);
        B.Text(TEXT("Your hero keeps going while this menu is open."), 920, 772, 18, Green, false, false, 600);
    }
    QuestEnamel::Prompts(B, TEXT("[↑ ↓]  Select      [Enter]  Choose      [Esc]  Back"), Left, 842, 20, Ivory, false, Width);
}

void FQuestMenu::CheckAfterDrawing()
{
    if (Comparing() && (FPlatformTime::Seconds() >= CompareUntil || (!FApp::IsUnattended() && !FApp::HasFocus())))
        CancelCheck();
    // The synchronous benchmark needs the game thread. Paint the status first.
    if (Page == EPage::Checking && CheckReady)
    {
        PendingOption = Option::Quality;
        double FPS = 0., Slow = 0.;
        if (Sample)
        {
            const auto *View = GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr;
            if (!View || !Sample->Matches(View->GetSizeXY(), UQuestUserSettings::Get().DisplayRevision(), RenderTarget()) ||
                (!FApp::IsUnattended() && !FApp::HasFocus()))
            {
                StopSample();
                PendingValue = INDEX_NONE;
                Page = EPage::ConfirmGraphics;
                return;
            }
            if (Sample->Elapsed < FQuestSceneCheck::Duration)
                return;
            FPS = Sample->FPS();
            Slow = Sample->SlowFrame();
            Measurement = FString::Printf(TEXT("Field   ·   %s   ·   %d fps target\n%.1f fps average   ·   95%% of frames took %.1f ms or less"),
                                          *PresetName(Value(Option::Quality)), RenderTarget(), FPS, Slow);
            UE_LOG(LogTemp, Display, TEXT("Quest field check %d frames in %.2fs, %.1f fps, p95 %.1f ms"),
                   Sample->FrameMS.Num(), Sample->Elapsed, FPS, Slow);
            StopSample();
        }
        PendingValue = CheckSystem(FPS, Slow);
        Page = EPage::ConfirmGraphics;
    }
}

void FQuestMenu::DrawConfirmation(Board &B)
{
    const bool Recheck = PendingOption == Option::Quality;
    const bool Failed = PendingValue == INDEX_NONE;
    Heading(B, TEXT("SETTINGS     /     GRAPHICS"), Failed ? TEXT("Check unavailable") :
            Recheck ? TEXT("Recommended  ·  ") + PresetName(PendingValue) : FString(TEXT("Replace Custom?")));
    const FString Body = Failed ? TEXT("The check could not finish. Keep your current settings or try Medium as a starting point.") :
        Recheck ? TEXT("Apply this preset now? You can return to your saved Custom settings at any time.") :
        TEXT("Changing ") + Find(PendingOption).Label + TEXT(" here starts a new mix from ") +
        PresetName(Value(Option::Quality)) + TEXT(". Cancel and select Custom to edit your saved mix instead.");
    double Top = 265;
    if (Recheck)
    {
        Top = B.Wrap(ScreenSummary(), Left, Top, 20, Sea, Width, 30) + 14.;
        if (!Measurement.IsEmpty())
            Top = B.Wrap(Measurement, Left, Top, 20, Ivory, Width, 30) + 24.;
    }
    B.Wrap(Body, Left, Top, 24, Ivory, Width, 34);
    QuestEnamel::Prompts(B, Failed ? TEXT("[Enter]  Use Medium      [Esc]  Cancel") : Recheck ? TEXT("[Enter]  Apply preset      [Esc]  Cancel") :
                         TEXT("[Enter]  Replace Custom      [Esc]  Cancel"), Left, 842, 21, Ivory, false, Width);
}

namespace
{
void DrawChoices(Board &B, const FOption &O, double X, double Y, double W, double H, int Index, int &Row)
{
    const bool Preset = O.Name == Option::Quality;
    const int Current = Selected(O);
    const double Step = W / (O.Choices.Num() + (Current == INDEX_NONE));
    if (Current == INDEX_NONE)
    {
        B.Text(TEXT("Custom"), X + Step * .5, Y + H * .5, 18, Sun, true, true, Step - 6);
        X += Step;
    }
    for (const auto &[Level, Label] : O.Choices)
    {
        const bool Active = Current == Level, Available = Supported(O.Name, Level);
        const double Mid = X + Step * .5;
        QuestControls::FTouch Touch;
        if (Available)
        {
            const FString Press = FString::Printf(TEXT("Menu:Choose:%s:%d"), *O.Name.ToString(), Level);
            Touch = B.Touch(Zone(X, Y - 3, Step, H + 6, Press));
            if (Touch.Over && FScreen::Painting()->Pointing())
                Row = Index;
        }
        const C Fill = Preset ? Sun : Dye(0xb1dcd8);
        B.Box(X + 3, Y, Step - 6, H, Touch.Over ? Ivory : Active ? Fill : A(Mute, Available ? .52 : .22));
        B.Box(X + 4.5, Y + 1.5, Step - 9, H - 3, Active ? Fill : Touch.Over ? Dye(0x263e52) : Night);
        B.Text(Label, Mid, Y + H * .5 + Touch.Down, Preset ? 22 : 18, Active ? Night : Available ? Ivory : A(Mute, .6),
               true, Active || Preset, Step - 12);
        if (Active)
        {
            const double Underline = Y + H - (H < 36 ? 3 : 6);
            B.Line(Mid - Step * .23, Underline, Mid + Step * .23, Underline, Night, 2.);
        }
        if (!Available)
            B.Line(X + 10, Y + H - 6, X + Step - 10, Y + 6, Mute, 2.);
        X += Step;
    }
}

void DrawPreset(Board &B, int Index, int &Row, const FOption &O)
{
    if (Index == 0)
    {
        QuestEnamel::Ribbon(B, Left, 176, Width, 151, Sun, Row == 0);
        B.Text(O.Label, 917, 201, 21, Ivory, false, true);
        const auto Badge = CustomBadge();
        B.Text(Badge, 1423, 201, 18, Sea, true, true, 180);
        DrawChoices(B, O, 911, 222, 608, 49, Index, Row);
        return;
    }
    if (Index == 1)
        B.Text(TEXT("Recommended  ·  ") + PresetName(Recommended()), 917, 300, 18, Sea, false, true, 222);
    const double X = Index == 1 ? 1238. : 1430.;
    const auto Touch = B.Touch(Zone(X - 92, 277, 184, 45, FString::Printf(TEXT("Menu:Row:%d"), Index)));
    if (Touch.Over && FScreen::Painting()->Pointing())
        Row = Index;
    if (Row == Index)
        B.Focus({X, 300}, 184, 42, Sun);
    B.Text(O.Label, X, 300, 18, Row == Index ? Ivory : Sun, true, true, 174);
    B.Line(X - 81, 315, X + 81, 315, Sun, 1.);
}

void DrawSample(Board &B, bool Mono)
{
    B.Fade(139, 407, 554, 266, Dye(0x142838), Night);
    B.Frame(139, 407, 554, 266);
    B.Text(TEXT("Sudoku"), 416, 447, 28, Ivory, true, true);
    const TCHAR *Digits[] = {TEXT("4"), TEXT("7"), TEXT("9")};
    const TCHAR *Names[] = {TEXT("Given"), TEXT("Your entry"), TEXT("Repeated")};
    for (int I = 0; I < 3; ++I)
    {
        const double X = 254. + I * 162.;
        const C Ink = Mono ? Dye(0xf2f2f2) : I == 0 ? Ivory : I == 1 ? Sea : Ruby;
        B.Box(X - 33, 481, 66, 66, Mono ? Dye(0x242424) : Dye(0x302b4e));
        B.Text(Digits[I], X, 514, 34, Ink, true, true);
        if (I)
            QuestEnamel::DigitMark(B, {X, 514}, I == 2, Ink);
        B.Text(Names[I], X, 573, 19, Ivory, true, true, 152);
    }
    QuestEnamel::Prompts(B, Mono ? TEXT("[C]  Show sample in color") : TEXT("[C]  Check without color"),
                         416, 630, 20, Ivory, true, 480);
}
} // namespace

void FQuestMenu::DrawSettings(Board &B)
{
    auto *Screen = FScreen::Painting();
    const TCHAR *Tabs[] = {TEXT("DISPLAY"), TEXT("GRAPHICS"), TEXT("AUDIO"), TEXT("CONTROLS"), TEXT("COMFORT")};
    constexpr double Pitch = 146.;
    for (int I = 0; I < int(UE_ARRAY_COUNT(Tabs)); ++I)
    {
        const double X = 924. + I * Pitch;
        const bool On = int(Section) == I;
        if (On)
            QuestEnamel::Tab(B, X, Pitch);
        B.Text(Tabs[I], X, 46, 17, On ? Sun : Mute, true, true, Pitch - 14, 60);
        if (!On)
            B.Touch(Zone(X - Pitch * .49, 6, Pitch * .98, 72, FString::Printf(TEXT("Menu:Tab:%d"), I)));
    }
    if (Screen)
    {
        Screen->Turn(TEXT("Menu:Page:-1"), TEXT("Menu:Page:1"));
        Screen->Repeat(true, false);
    }
    const bool Graphics = Section == QuestPreferences::EPage::Graphics;
    const bool Comfort = Section == QuestPreferences::EPage::Comfort;
    B.Text(Graphics ? TEXT("Graphics") : Comfort ? TEXT("Comfort") : Section == QuestPreferences::EPage::Display ?
           TEXT("Display") : TEXT("Settings"), 894, 137, 42, Ivory, false, true, 430);
    if (Comfort)
        DrawSample(B, Monochrome);
    if (Screen && Screen->Controller())
    {
        QuestEnamel::Glyph(B, EKeys::Gamepad_LeftShoulder, {1421, 150}, 15);
        QuestEnamel::Glyph(B, EKeys::Gamepad_RightShoulder, {1466, 150}, 15);
        B.Text(TEXT("Page"), 1492, 150, 18, Mute);
    }
    else if (Graphics)
    {
        B.Text(TEXT("Color vision & comfort  ›"), 1400, 137, 19, Sun, true, true, 263);
        B.Touch(Zone(1267, 112, 266, 50, TEXT("Menu:Tab:4")));
    }
    const auto List = Rows();
    Row = FMath::Clamp(Row, 0, List.Num() - 1);
    if (Section == QuestPreferences::EPage::Display)
        B.Text(ScreenSummary(), 1215, 174, 18, Sea, true, true, Width);
    const double Spacing = Graphics ? 360. / (List.Num() - 3) : FMath::Min(62., 510. / List.Num());
    const double Height = Spacing - 6.;
    for (int I = 0; I < List.Num(); ++I)
    {
        const FOption &O = *List[I];
        if (Graphics && I < 3)
        {
            DrawPreset(B, I, Row, O);
            continue;
        }
        const double Y = Graphics ? 342. + (I - 3) * Spacing : 195. + I * Spacing, Mid = Y + Height * .5;
        const bool Here = Row == I, On = Offered(O.Name);
        const C Hue = Here ? Sun : Mute;
        QuestEnamel::Ribbon(B, Left, Y, Width, Height, Hue, Here);
        const C Ink = !On ? Mute : Here || Value(Option::Contrast) ? Ivory : Mute;
        const bool Segments = (Graphics || Comfort) && O.Kind == EKind::Choice && O.Name != Option::XeSSMode;
        const FString Label = O.Name == Option::Size && !On ? TEXT("Desktop resolution") : O.Label;
        B.Text(Label, 917, Mid, 21, Ink, false, true, Segments ? 203 : 275);
        if (B.Touch(Zone(Left, Y, Width, Height, FString::Printf(TEXT("Menu:Row:%d"), I))).Over && Screen->Pointing())
            Row = I;
        if (Segments)
        {
            if (On)
            {
                const double Pad = Graphics ? 3. : 6.;
                DrawChoices(B, O, 1126, Y + Pad, Width + Left - 1134, Height - 2 * Pad, I, Row);
            }
            else
                B.Text(TEXT("Off  ·  ") + Unavailable(O.Name), 1324, Mid, 19, Mute, true, false, 380);
            continue;
        }
        const FString Name = O.Name.ToString();
        if (Here && O.Kind == EKind::Level && Screen)
            Screen->Repeat(false, true);
        if (O.Kind == EKind::Action)
        {
            Chevron(B, {1500, Mid}, 1., Hue);
            continue;
        }
        if (O.Kind == EKind::Level)
        {
            constexpr double Start = 1215., Track = 220.;
            if (Screen)
            {
                constexpr double Pad = 12.;
                auto Target = Zone(Start - Pad, Y + 2, Track + 2 * Pad, Height - 4,
                                   TEXT("Menu:Set:") + Name + TEXT(":%"));
                Target.Slider = O.Name;
                Target.SliderSelected = Here;
                B.Touch(Target);
            }
            B.Text(Shown(O), 1486, Mid, 20, Ink, true, true, 74);
            continue;
        }
        B.Text(O.Name == Option::HDR && !On ? TEXT("SDR only") : Shown(O), 1364, Mid, 21, Ink, true, true, 226);
        if (On)
            for (int Side : {-1, 1})
            {
                const double X = 1364 + Side * 138;
                const FString Press = FString::Printf(TEXT("Menu:Nudge:%s:%d"), *Name, Side);
                const auto Touch = Screen ? Screen->Add(Zone(X - 24, Y, 48, Height, Press)) : QuestControls::FTouch();
                if (Touch.Over)
                    B.Light({X, Mid}, 30, 30, A(Sun, .3));
                Chevron(B, {X, Mid + (Touch.Down ? 1.5 : 0.)}, Side, Touch.Over ? Ivory : Hue);
            }
    }
    B.Rule(898, 712, 635);
    B.Wrap(Help(*List[Row]), 899, 735, 19, Ivory, 632, 25);
    if (Graphics)
    {
        QuestEnamel::Prompts(B, Row == 2 ? TEXT("[Enter]  Compare      [R]  Use recommended      [Esc]  Back") :
                             Row == 1 ? TEXT("[Enter]  Check      [R]  Use recommended      [Esc]  Back") :
                             TEXT("[←  →]  Change      [R]  Use recommended      [Esc]  Back"), Left, 842, 20, Ivory, false, Width);
    }
    else
        QuestEnamel::Prompts(B, TEXT("[←  →]  Change      [R]  Restore defaults      [Esc]  Back"), Left, 842, 20, Ivory, false, Width);
    if (Screen && List[Row]->Kind == EKind::Action)
        Screen->Offer(TEXT("Enter"));
}

void FQuestMenu::DrawKeyboard(Board &B)
{
    Heading(B, TEXT("SETTINGS     /     CONTROLS"), TEXT("Keyboard shortcuts"));
    auto *Screen = FScreen::Painting();
    const auto &List = Shortcuts();
    for (int I = 0; I < List.Num(); ++I)
    {
        const double X = Left + (I / KeyRows) * 326., Y = 222. + (I % KeyRows) * 54.;
        const bool Here = Key == I;
        QuestEnamel::Ribbon(B, X, Y, 310, 47, Here ? Sun : Mute, Here);
        B.Text(List[I].Label, X + 20, Y + 24, 20, Here ? Ivory : Mute, false, true, 165);
        const FKey Bound = KeyFor(List[I].Key);
        const FString Name = Here && Listening ? FString(TEXT("Press a key")) : Named(Bound);
        const double W = FMath::Clamp(B.TextWidth(Name, 17, true) + 20., 34., 116.);
        QuestEnamel::Keycap(B, X + 294 - W, Y + 24, W, Here, false, .82);
        B.Text(Name, X + 294 - W * .5, Y + 24, 17, Here ? Sun : Bound == List[I].Key ? Ivory : Sea, true, true, W - 8);
        if (!Listening && B.Touch(Zone(X, Y, 310, 47, FString::Printf(TEXT("Menu:Row:%d"), I))).Over && Screen->Pointing())
            Key = I;
    }
    const FString Note = !Refused.IsEmpty() ? Refused
                         : Listening        ? TEXT("Press the new key, or Esc to keep the present one.")
                                            : TEXT("If the new key is in use, the two actions trade places. Typing a name always uses the keys as printed.");
    B.Wrap(Note, 899, 738, 19, Refused.IsEmpty() ? Ivory : Ruby, 632, 26);
    const TCHAR *Prompts = Listening ? TEXT("[Esc]  Cancel") : TEXT("[Enter]  Change      [R]  Standard keys      [Esc]  Back");
    QuestEnamel::Prompts(B, Prompts, Left, 842, 20, Ivory, false, Width);
}

bool FQuestMenu::ConsumeQuit()
{
    if (Page != EPage::Quit || Quit != EQuit::Confirmed)
        return false;
    Quit = EQuit::Hidden;
    return true;
}

void FQuestMenu::DrawQuit(Board &B)
{
    // Two presses in one poll cannot accept a question we haven't shown yet.
    if (Quit == EQuit::Hidden)
        Quit = EQuit::Shown;
    Heading(B, TEXT("QUEST     /     ACT I"), TEXT("Quit Quest?"));
    double Y = 262;
    if (Warning.IsEmpty())
        Y = B.Wrap(TEXT("Your progress is saved before the game closes."), 899, Y, 23, Ivory, 625, 32);
    else
    {
        Y = B.Wrap(TEXT("Quest stays open if the local save fails."), 899, Y, 23, Ruby, 625, 32);
        Y = B.Wrap(Warning, 899, Y + 16, 19, Mute, 625, 27);
    }
    if (PendingChallenges > 0)
    {
        const TCHAR *Noun = PendingChallenges == 1 ? TEXT("challenge") : TEXT("challenges");
        Y = B.Wrap(FString::Printf(TEXT("%d pending %s will be lost."), PendingChallenges, Noun),
                   899, Y + 16, 21, Sun, 625, 30);
    }
    if (Contest)
        B.Wrap(TEXT("The challenge you are playing ends without a reward."), 899, Y + 16, 21, Sun, 625, 30);
    QuestEnamel::Prompts(B, TEXT("[Enter]  Quit game      [Esc]  Stay"), Left, 842, 22, Ivory, false, Width);
}

void FQuestMenu::Draw(Board &B)
{
    if (Comparing())
    {
        B.Fade(408, 713, 784, 175, Dye(0x20374a), Night);
        B.Frame(408, 713, 784, 175);
        const auto *View = GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr;
        if (Sample && View && (Sample->Interrupted || Sample->Size != View->GetSizeXY()))
        {
            Sample->Restart();
            Sample->Size = View->GetSizeXY();
        }
        const double FPS = Sample && Sample->Elapsed >= .5 ? Sample->FPS() : 0.;
        const FString Timing = FPS > 0. ?
            FString::Printf(TEXT("%.1f fps   ·   %.1f ms   ·   World %d%%"), FPS, 1000. / FPS, LiveScale()) :
            FString(TEXT("Measuring frames…"));
        B.Text(Timing, 438, 742, 20, Ivory, false, true, 372);
        const int Seconds = FMath::Max(0, FMath::CeilToInt32(CompareUntil - FPlatformTime::Seconds()));
        B.Text(FString::Printf(TEXT("Back to %s in %d s"), *OriginalPreset, Seconds), 984, 742, 19, Sea, true, true, 348);
        DrawChoices(B, ComparisonChoices(), 434, 769, 732, 45, Row, Row);
        QuestEnamel::Prompts(B, TEXT("[←  →]  Preview      [Enter]  Keep      [Esc]  Restore"), 800, 851, 20, Ivory, true, 730);
        B.Flush();
        return;
    }
    B.Box(832, 0, 768, 900, Night);
    B.Box(0, 0, 832, 900, A(Night, Page == EPage::Settings ? .0 : .22));
    QuestEnamel::Page(B, 832, Page == EPage::Settings ? 81 : 200, 806);
    if (Page == EPage::Game)
        DrawGame(B);
    else if (Page == EPage::Settings)
        DrawSettings(B);
    else if (Page == EPage::Checking)
    {
        Heading(B, TEXT("SETTINGS     /     GRAPHICS"), Sample ? TEXT("Measuring the field") : TEXT("Checking this system…"));
        B.Wrap(ScreenSummary(), Left, 265, 20, Sea, Width, 30);
        if (Sample)
        {
            const int LeftSeconds = FMath::CeilToInt(FQuestSceneCheck::Duration - Sample->Elapsed);
            B.Text(FString::Printf(TEXT("%d seconds left"), FMath::Max(0, LeftSeconds)), Left, 364, 27, Sun);
            B.Wrap(TEXT("Your hero keeps playing. Keep this window active while Quest measures the current scene, then checks this computer."),
                   Left, 414, 22, Ivory, Width, 32);
            QuestEnamel::Prompts(B, TEXT("[Esc]  Cancel"), Left, 842, 21, Ivory, false, Width);
        }
        else
            B.Wrap(TEXT("Testing the processor and graphics at this window size. Check again in the field to include gameplay."),
                   Left, 338, 24, Ivory, Width, 34);
        CheckReady = true;
    }
    else if (Page == EPage::ConfirmGraphics)
        DrawConfirmation(B);
    else if (Page == EPage::Keyboard)
        DrawKeyboard(B);
    else
        DrawQuit(B);
    B.Flush();
}

void FQuestMenu::DrawTrial(Board &B)
{
    B.Box(0, 0, 1600, 900, A(Coal, .66));
    B.Fade(455, 300, 690, 300, Dye(0x20374a), Dye(0x101624));
    B.Frame(455, 300, 690, 300);
    const auto &Settings = UQuestUserSettings::Get();
    const bool HDR = Settings.TestingHDR();
    const bool Ready = !HDR || Settings.HDRReady();
    B.Text(!HDR ? TEXT("Keep this window?") : Ready ? TEXT("Keep HDR for this session?") : TEXT("Checking HDR…"),
           800, 372, 38, Ivory, true, true, 600);
    B.Text(FString::Printf(TEXT("%s returns in %d seconds."), HDR ? TEXT("SDR") : TEXT("The previous window"),
                           FMath::CeilToInt32(TrialLeft())), 800, 440, 22, Mute, true, false, 610);
    QuestEnamel::Prompts(B, Ready ? TEXT("[Enter]  Keep      [Esc]  Restore") : TEXT("[Esc]  Restore"), 800, 527, 22, Ivory, true, 610);
    B.Flush();
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestGraphicsSample, "Quest.Graphics.Sample",
                                EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestGraphicsSample::RunTest(const FString &Parameters)
{
    FQuestSceneCheck Scene;
    Scene.StartCharting();
    Scene.Size = {1600, 900};
    Scene.Output = 3;
    Scene.Goal = 60;
    TestTrue(TEXT("Same measured display"), Scene.Matches({1600, 900}, 3, 60));
    TestFalse(TEXT("Same-size monitor change"), Scene.Matches({1600, 900}, 4, 60));
    TestFalse(TEXT("New budget during check"), Scene.Matches({1600, 900}, 3, 30));
    TestFalse(TEXT("Resized window"), Scene.Matches({1280, 720}, 3, 60));
    IPerformanceDataConsumer::FFrameData Frame;
    Frame.TrueDeltaSeconds = 1.;
    Scene.ProcessFrame(Frame);
    TestTrue(TEXT("Skip warmup"), Scene.FrameMS.IsEmpty());
    for (int I = 0; I < 100; ++I)
    {
        Frame.TrueDeltaSeconds = I % 10 ? .016 : .032;
        Scene.ProcessFrame(Frame);
    }
    TestEqual(TEXT("Use real frame time including idle"), Scene.FrameMS.Num(), 100);
    TestEqual(TEXT("95th percentile in ms"), Scene.SlowFrame(), 32.);
    TestTrue(TEXT("Include every stall"), FMath::IsNearlyEqual(Scene.Elapsed, 1.76, .0001));
    Frame.TrueDeltaSeconds = 3.;
    Scene.ProcessFrame(Frame);
    TestTrue(TEXT("Do not grade a suspended game"), Scene.Interrupted);
    TestFalse(TEXT("Interrupted sample no longer matches"), Scene.Matches({1600, 900}, 3, 60));
    TestEqual(TEXT("No stale reading"), Scene.FPS(), 0.);
    Scene.Restart();
    Frame.TrueDeltaSeconds = 1.;
    Scene.ProcessFrame(Frame);
    TestEqual(TEXT("New preset has its own warmup"), Scene.FPS(), 0.);
    Frame.TrueDeltaSeconds = .025;
    Scene.ProcessFrame(Frame);
    TestTrue(TEXT("Only count the new preset"), FMath::IsNearlyEqual(Scene.FPS(), 40., .001));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestSliderCueTest, "Quest.Audio.SliderCue",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestSliderCueTest::RunTest(const FString &Parameters)
{
    double Next = 0.;
    TestFalse(TEXT("Focus or clamped input"), SliderTick(60, 60, true, 1., Next));
    TestTrue(TEXT("First changed value"), SliderTick(60, 59, true, 1., Next));
    TestFalse(TEXT("No tick per drag sample"), SliderTick(59, 58, true, 1.02, Next));
    TestTrue(TEXT("Long drag"), SliderTick(58, 51, true, 1.2, Next));
    TestTrue(TEXT("Discrete nudge"), SliderTick(51, 52, false, 1.21, Next));
    return true;
}
#endif

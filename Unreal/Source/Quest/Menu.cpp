#include "Menu.h"
#include "Enamel.h"

using namespace Trials;
using namespace QuestPreferences;
using QuestControls::FScreen;
using QuestControls::FTarget;

namespace
{
constexpr double Left = 897., Width = 636.;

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

void Heading(Board &B, const TCHAR *Small, const TCHAR *Title)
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

void FQuestMenu::Open(EPage First)
{
    Page = First;
    Quit = EQuit::Hidden;
    Item = Row = Key = 0;
    Listening = false;
    Refused.Reset();
}

void FQuestMenu::Close()
{
    Page = EPage::Closed;
    Listening = false;
}

void FQuestMenu::ShowSettings(QuestPreferences::EPage At, int Selected)
{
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
        if (O.Page == Section)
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
    else if (Page == EPage::Settings)
    {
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
            Reset(Section);
        if (Own && Verb == TEXT("Row"))
            Row = Number;
        FName Name = List.IsValidIndex(Row) ? List[Row]->Name : NAME_None;
        int By = Across ? Across : Go ? 1 : 0;
        if (Own && Words.Num() > 3 && (Verb == TEXT("Nudge") || Verb == TEXT("Set")))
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
        if (Own && Verb == TEXT("Set") && Words.Num() > 3)
        {
            const double To = O.Low + FCString::Atoi(*Words[3]) * .01 * (O.High - O.Low);
            Change(Name, FMath::RoundToInt(To / O.Step) * O.Step);
        }
        else if (O.Kind != EKind::Action && By && !(Go && O.Kind == EKind::Level))
            Nudge(Name, By);
        if (O.Kind == EKind::Action && (Go || (Own && Verb == TEXT("Row"))))
        {
            if (Name == Option::Chime)
                PlayChime(World, Name);
            else
                Page = EPage::Keyboard;
        }
        const bool Loud = Name == Option::Master || Name == Option::Music || Name == Option::Effects || Name == Option::Film;
        if (Loud && Value(Name) != Was && (By || (Own && Verb == TEXT("Set"))))
            PlayChime(World, Name);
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
    B.Text(TEXT("Settings"), 894, 148, 44, Ivory, false, true, 430);
    if (Screen && Screen->Controller())
    {
        QuestEnamel::Glyph(B, EKeys::Gamepad_LeftShoulder, {1421, 150}, 15);
        QuestEnamel::Glyph(B, EKeys::Gamepad_RightShoulder, {1466, 150}, 15);
        B.Text(TEXT("Page"), 1492, 150, 18, Mute);
    }
    const auto List = Rows();
    Row = FMath::Clamp(Row, 0, List.Num() - 1);
    const double Spacing = FMath::Min(62., 510. / List.Num());
    const double Height = Spacing - 6.;
    for (int I = 0; I < List.Num(); ++I)
    {
        const FOption &O = *List[I];
        const double Y = 195. + I * Spacing, Mid = Y + Height * .5;
        const bool Here = Row == I, On = Offered(O.Name);
        const C Hue = Here ? Sun : Mute;
        QuestEnamel::Ribbon(B, Left, Y, Width, Height, Hue, Here);
        const C Ink = !On ? A(Mute, .5) : Here ? Ivory : Mute;
        B.Text(O.Label, 921, Mid, 21, Ink, false, true, 275);
        if (B.Touch(Zone(Left, Y, Width, Height, FString::Printf(TEXT("Menu:Row:%d"), I))).Over && Screen->Pointing())
            Row = I;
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
            const double Part = double(Value(O.Name) - O.Low) / (O.High - O.Low);
            QuestEnamel::Meter(B, Start, Mid - 4, Track, 8, Part, Here ? Sun : Sea);
            const P Knob(Start + Track * Part, Mid);
            B.Gem(Knob, 11, 14, Coal);
            B.Gem(Knob, 9, 12, Here ? Sun : QuestEnamel::Edge);
            if (Screen)
            {
                constexpr double Pad = 12.;
                auto Target = Zone(Start - Pad, Y + 2, Track + 2 * Pad, Height - 4,
                                   TEXT("Menu:Set:") + Name + TEXT(":%"), FTarget::EKind::Slide);
                Target.SlidePadding = Pad;
                Screen->Add(Target);
            }
            B.Text(Shown(O), 1486, Mid, 20, Ink, true, true, 74);
            continue;
        }
        B.Text(Shown(O), 1364, Mid, 21, Ink, true, true, 226);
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
    B.Wrap(List[Row]->Help, 899, 741, 19, Ivory, 632, 26);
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
    B.Box(832, 0, 768, 900, Night);
    B.Box(0, 0, 832, 900, A(Night, Page == EPage::Settings ? .0 : .22));
    QuestEnamel::Page(B, 832, Page == EPage::Settings ? 81 : 200, 806);
    if (Page == EPage::Game)
        DrawGame(B);
    else if (Page == EPage::Settings)
        DrawSettings(B);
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
    B.Text(TEXT("Keep this window?"), 800, 372, 38, Ivory, true, true, 600);
    B.Text(FString::Printf(TEXT("The previous one returns in %d seconds."), FMath::CeilToInt32(TrialLeft())), 800, 440, 22,
           Mute, true, false, 610);
    QuestEnamel::Prompts(B, TEXT("[Enter]  Keep      [Esc]  Restore"), 800, 527, 22, Ivory, true, 610);
    B.Flush();
}

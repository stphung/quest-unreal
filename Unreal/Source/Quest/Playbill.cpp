#include "Meadow.h"
#include "Cinema.h"
#include "Enamel.h"
#include "Misc/SecureHash.h"
#include "Preferences.h"

// Which moment of Act I gets its scene now, and the list on the Journey page
// of those that can be watched again. Quest names the moments in moments.rs.
// A moment without a scene of its own keeps the card or the line that it had.
namespace
{
TArray<const Cinema::Billing *> &Bills()
{
    static TArray<const Cinema::Billing *> All;
    return All;
}
Trials::View Moments(const Trials::View &Frame)
{
    const Trials::View *Now = nullptr;
    return Frame && Frame->TryGetObjectField(TEXT("moments"), Now) ? *Now : nullptr;
}
// An account may have the name of a person, so the note does not spell it out.
FString FinaleNote(const Trials::View &Frame)
{
    const auto Now = Moments(Frame);
    return Now ? Cinema::Finale + FString(TEXT("-")) + FMD5::HashAnsiString(*Now->GetStringField(TEXT("account"))).Left(12) : FString();
}
} // namespace

namespace Cinema
{
Billing::Billing(const TCHAR *Name, const TCHAR *Label, const TCHAR *Line, TSharedRef<Film, ESPMode::ThreadSafe> (*Making)())
    : Moment(Name), Again(Label), Invite(Line), Make(Making)
{
    Bills().Add(this);
}
const Billing *Find(const FString &Moment)
{
    const auto *Found = Bills().FindByPredicate([&](const Billing *Bill) { return Moment == Bill->Moment; });
    return Found ? *Found : nullptr;
}
bool Shown(const Trials::View &Frame)
{
    return QuestPreferences::Noted(FinaleNote(Frame));
}
void SetShown(const Trials::View &Frame)
{
    QuestPreferences::Note(FinaleNote(Frame));
}
FString CardOn(const Trials::View &Frame)
{
    FString Name;
    if (const auto Now = Moments(Frame))
        Now->TryGetStringField(TEXT("card"), Name);
    return Name;
}
bool Heard(const Trials::View &Frame, int Number)
{
    const auto Now = Moments(Frame);
    return Now && Now->GetArrayField(TEXT("told")).ContainsByPredicate([Number](const TSharedPtr<FJsonValue> &Row) {
        return int(Row->AsArray()[0]->AsNumber()) >= Number;
    });
}
bool Awaited(const Trials::View &Frame, int Number)
{
    const auto Now = Moments(Frame);
    return Now && Now->GetArrayField(TEXT("told")).ContainsByPredicate([Number](const TSharedPtr<FJsonValue> &Row) {
        const auto &Entry = Row->AsArray();
        return int(Entry[0]->AsNumber()) > Number && Entry[3]->AsBool() && Find(Entry[1]->AsString());
    });
}
} // namespace Cinema

// The next moment that nobody has seen, or nothing while the player is busy.
const Cinema::Billing *AMeadowHUD::FilmDue()
{
    const auto Now = Moments(Run.Frame);
    if (!Now)
        return nullptr;
    const auto &Told = Now->GetArrayField(TEXT("told"));
    if (Told.IsEmpty())
        FilmTold = 0;
    for (const auto &Entry : Told)
    {
        const auto &Row = Entry->AsArray();
        const int Number = int(Row[0]->AsNumber());
        const FString Name = Row[1]->AsString();
        const bool Card = Row[2]->AsBool(), ByHand = Row[3]->AsBool();
        if (Number <= FilmTold || (Name == Cinema::Finale && Cinema::Shown(Run.Frame)))
            continue;
        const auto *Bill = Cinema::Find(Name);
        if (Bill && !Card && !ByHand)
        {
            // It happened on the road. A menu or a game in front of it goes
            // first, but not the honors that came with the moment.
            const auto Page = Run.Object(TEXT("panel"));
            const Trials::View *Open = nullptr;
            const bool Honors = Page && Page->TryGetObjectField(TEXT("decision"), Open) &&
                                (*Open)->GetStringField(TEXT("mode")) == TEXT("AchievementUnlocked");
            if ((Page && !Honors) || Run.Flag(TEXT("realtime")))
                return nullptr;
        }
        FilmTold = Number;
        // A card that is gone was read without its scene.
        if (!Bill || (Card && Cinema::CardOn(Run.Frame) != Name))
            continue;
        FilmCard = Card;
        return Bill;
    }
    return nullptr;
}

// The scenes that this account has earned, in the order of the story.
TArray<const Cinema::Billing *> AMeadowHUD::PastScenes() const
{
    TArray<const Cinema::Billing *> Earned;
    if (!Ready || !Sheet || SheetPage != 2 || HiddenUI || Reviewing || Run.Object(TEXT("panel")) || Film)
        return Earned;
    if (const auto Now = Moments(Run.Frame))
        for (const auto &Name : Now->GetArrayField(TEXT("earned")))
            if (const auto *Bill = Cinema::Find(Name->AsString()))
                Earned.Add(Bill);
    // Rank that was spent since then takes nothing back.
    if (const auto *Last = Cinema::Find(Cinema::Finale); Last && Cinema::Shown(Run.Frame))
        Earned.AddUnique(Last);
    return Earned;
}

// Keys for the list. True when Quest must not see this one.
bool AMeadowHUD::TakeReel(const FString &KeyName)
{
    const auto All = PastScenes();
    if (All.IsEmpty())
    {
        ReelsOpen = false;
        return KeyName.StartsWith(TEXT("Reel:"));
    }
    if (KeyName.Equals(TEXT("Text:v"), ESearchCase::IgnoreCase))
    {
        ReelsOpen = !ReelsOpen;
        ReelPick = FMath::Clamp(ReelPick, 0, All.Num() - 1);
        return true;
    }
    if (!ReelsOpen)
        return KeyName.StartsWith(TEXT("Reel:"));
    int Chosen = INDEX_NONE;
    if (KeyName.StartsWith(TEXT("Reel:")))
        Chosen = FCString::Atoi(*KeyName + 5);
    else if (KeyName == TEXT("Enter"))
        Chosen = ReelPick;
    else if (KeyName == TEXT("Up") || KeyName == TEXT("Down"))
        ReelPick = (ReelPick + (KeyName == TEXT("Up") ? All.Num() - 1 : 1)) % All.Num();
    else
    {
        // Escape closes only the list. Any other key goes on to the game.
        ReelsOpen = false;
        return KeyName == TEXT("Escape");
    }
    if (All.IsValidIndex(Chosen))
    {
        ReelPick = Chosen;
        OpenFilm(All[Chosen]->Moment, true);
    }
    return true;
}

void AMeadowHUD::DrawReels(Trials::Board &B)
{
    using namespace Trials;
    const auto All = PastScenes();
    if (!ReelsOpen || All.IsEmpty())
        return;
    if (auto *Screen = QuestControls::FScreen::Painting())
    {
        Screen->Cover();
        Screen->Repeat(true, false);
    }
    const double W = 720, X = 1142 - W * .5, Pitch = FMath::Min(52., 560. / All.Num());
    const double H = 150 + Pitch * All.Num(), Y = 448 - H * .5;
    B.Box(714, 82, 886, 732, A(Coal, .72));
    B.Fade(X, Y, W, H, Mix(Night, Brass, .06), Dye(0x080f1b, .985));
    B.Frame(X, Y, W, H, Brass);
    B.Text(TEXT("WATCH AGAIN"), X + W * .5, Y + 40, 25, Sun, true, true, W - 80, 110);
    B.Rule(X + 40, Y + 68, W - 80);
    for (int I = 0; I < All.Num(); ++I)
    {
        const double Top = Y + 84 + Pitch * I;
        const FString Press = FString::Printf(TEXT("Reel:%d"), I);
        const bool Over = B.Touch(X + 30, Top, W - 60, Pitch - 4, Press).Over;
        if (Over && QuestControls::FScreen::Painting() && QuestControls::FScreen::Painting()->Pointing())
            ReelPick = I;
        const bool On = ReelPick == I;
        if (On)
            B.Fade(X + 30, Top, W - 60, Pitch - 4, A(Brass, .34), A(Brass, .12));
        B.Gem({X + 56, Top + Pitch * .5 - 2}, 6, 8, On ? Sun : Brass);
        B.Text(All[I]->Again, X + 82, Top + Pitch * .5 - 2, 22, On ? Ivory : Mute, false, On, W - 150);
    }
    QuestEnamel::Prompts(B, TEXT("[↑ ↓]  Choose      [Enter]  Watch      [Esc]  Back"), X + W * .5, Y + H - 32, 18, Mute, true, W - 80);
}

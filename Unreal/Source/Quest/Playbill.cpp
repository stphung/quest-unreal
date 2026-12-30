#include "Meadow.h"
#include "Cinema.h"
#include "Enamel.h"
#include "Preferences.h"
#include "Algo/AnyOf.h"

// Which moment of Act I gets its scene now, and the list on the Journey page
// of those that can be watched again. Quest names the moments in moments.rs.
// A moment without a scene of its own keeps the card or the line that it had.
namespace
{
Trials::View Moments(const Trials::View &Frame)
{
    const Trials::View *Now = nullptr;
    return Frame && Frame->TryGetObjectField(TEXT("moments"), Now) ? *Now : nullptr;
}
// The scenes that this collection of heroes earned here and nobody has seen yet.
FString Owed(const FJsonObject &Now)
{
    return TEXT("Scenes ") + Now.GetStringField(TEXT("account"));
}
bool Earned(const FJsonObject &Now, const FString &Name)
{
    return Now.GetArrayField(TEXT("earned")).ContainsByPredicate([&](const TSharedPtr<FJsonValue> &One) { return One->AsString() == Name; });
}
} // namespace

namespace Cinema
{
namespace
{
TArray<const Billing *> &Known()
{
    static TArray<const Billing *> All;
    return All;
}
} // namespace
TConstArrayView<const Billing *> Bills()
{
    return Known();
}
Billing::Billing(const TCHAR *Name, const TCHAR *Label, const TCHAR *Line, TSharedRef<Film, ESPMode::ThreadSafe> (*Making)())
    : Moment(Name), Again(Label), Invite(Line), Make(Making)
{
    Known().Add(this);
}
EOwner Owner(const FString &Moment)
{
    if (Find(Moment))
        return EOwner::Theater;
    // Descent.cpp shows these below ground, with the squad, Arrivals.cpp the first two on the
    // road, and CorePulse.cpp the third. The first loss is as quiet as any later one: a lamp
    // where they would have stood, and one by the hoist until morning.
    static const TCHAR *const Others[] = {TEXT("NewRegion"), TEXT("ZoneBoss"), TEXT("CorePayout"),
                                        TEXT("RedFault"), TEXT("MirrorScar"), TEXT("BlackMouth"), TEXT("HollowThrone"),
                                        TEXT("WailingReach"), TEXT("Gateway"), TEXT("GuildRank"),
                                        TEXT("FirstLoss")};
    return Algo::AnyOf(Others, [&](const TCHAR *Name) { return Moment == Name; }) ? EOwner::Elsewhere : EOwner::Nobody;
}
const Billing *Find(const FString &Moment)
{
    const auto *Found = Known().FindByPredicate([&](const Billing *Bill) { return Moment == Bill->Moment; });
    return Found ? *Found : nullptr;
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
    // A scene that is owed from an earlier day has no number.
    if (Now && Number <= 0)
        return true;
    return Now && Now->GetArrayField(TEXT("told")).ContainsByPredicate([Number](const TSharedPtr<FJsonValue> &Row) {
        return int(Row->AsArray()[0]->AsNumber()) >= Number;
    });
}
} // namespace Cinema

// A menu or a game in front of the road goes first, but not the honors that
// came with the moment.
bool AMeadowHUD::RoadBusy() const
{
    const auto Page = Run.Object(TEXT("panel"));
    const Trials::View *Open = nullptr;
    const bool Honors = Page && Page->TryGetObjectField(TEXT("decision"), Open) &&
                        (*Open)->GetStringField(TEXT("mode")) == TEXT("AchievementUnlocked");
    return (Page && !Honors) || Run.Flag(TEXT("realtime"));
}

// The next moment that nobody has seen, or nothing while the player is busy.
const Cinema::Billing *AMeadowHUD::FilmDue()
{
    const auto Now = Moments(Run.Frame);
    if (!Now || GameMenu.IsOpen())
        return nullptr;
    const auto &Told = Now->GetArrayField(TEXT("told"));
    if (Told.IsEmpty())
        FilmsDone.Reset();
    const FString Debts = Owed(*Now);
    for (const auto &Entry : Told)
    {
        const auto &Row = Entry->AsArray();
        const int Number = int(Row[0]->AsNumber());
        const FString Name = Row[1]->AsString();
        const bool Card = Row[2]->AsBool(), ByHand = Row[3]->AsBool();
        if (FilmsDone.Contains(Number))
            continue;
        const auto *Bill = Cinema::Find(Name);
        if (!Bill)
        {
            FilmsDone.Add(Number);
            if (Cinema::Owner(Name) == Cinema::EOwner::Nobody)
                UE_LOG(LogTemp, Display, TEXT("Quest moment %s has no scene yet"), *Name);
            continue;
        }
        // The game may close before anybody sees it. What comes again needs no note.
        if (Earned(*Now, Name) && !QuestPreferences::Remembered(Debts).Contains(Name))
            QuestPreferences::Remember(Debts, Name);
        // It happened on the road. News that is on the screen now still goes first.
        if (!Card && !ByHand && RoadBusy())
            continue;
        FilmsDone.Add(Number);
        // A card that is gone was read without its scene.
        if (Card && Cinema::CardOn(Run.Frame) != Name)
        {
            SettleFilm(Name);
            continue;
        }
        FilmTold = Number;
        FilmCard = Card;
        FilmOnRoad = !Card && !ByHand;
        return Bill;
    }
    // What was still waiting when the game closed plays now, without its card.
    if (!RoadBusy() && !Run.Object(TEXT("panel")))
        for (const FString &Name : QuestPreferences::Remembered(Debts))
            if (const auto *Bill = Cinema::Find(Name); Bill && Earned(*Now, Name))
            {
                FilmTold = 0;
                FilmCard = false;
                FilmOnRoad = true;
                return Bill;
            }
    return nullptr;
}

// Did the player press the key for a scene that has not begun?
bool AMeadowHUD::FilmAwaited() const
{
    const auto Now = Moments(Run.Frame);
    return Now && Now->GetArrayField(TEXT("told")).ContainsByPredicate([this](const TSharedPtr<FJsonValue> &Entry) {
        const auto &Row = Entry->AsArray();
        return Row[3]->AsBool() && !FilmsDone.Contains(int(Row[0]->AsNumber())) && Cinema::Find(Row[1]->AsString());
    });
}

// Somebody has seen it, or chose not to.
void AMeadowHUD::SettleFilm(const FString &Name)
{
    const auto Now = Moments(Run.Frame);
    if (!Now)
        return;
    const FString Debts = Owed(*Now);
    auto Left = QuestPreferences::Remembered(Debts);
    if (Left.Remove(Name))
        QuestPreferences::Rewrite(Debts, Left);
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
        Screen->Scroll();
    }
    // As many rows as fit. The list follows the choice when it leaves them.
    const int Shown = FMath::Min(All.Num(), 11);
    ReelTop = FMath::Clamp(FMath::Clamp(ReelTop, ReelPick - Shown + 1, ReelPick), 0, All.Num() - Shown);
    const double W = 720, X = 1142 - W * .5, Pitch = 560. / 11.;
    const double H = 150 + Pitch * Shown, Y = 448 - H * .5;
    B.Box(714, 82, 886, 732, A(Coal, .72));
    B.Fade(X, Y, W, H, Mix(Night, Brass, .06), Dye(0x080f1b, .985));
    B.Frame(X, Y, W, H, Brass);
    B.Text(TEXT("WATCH AGAIN"), X + W * .5, Y + 40, 25, Sun, true, true, W - 80, 110);
    B.Rule(X + 40, Y + 68, W - 80);
    if (Shown < All.Num())
    {
        const double Track = Pitch * Shown - 4;
        B.Line(X + W - 18, Y + 84, X + W - 18, Y + 84 + Track, A(Brass, .41), 2);
        B.Box(X + W - 20, Y + 84 + Track * ReelTop / All.Num(), 4, Track * Shown / All.Num(), Sun);
    }
    for (int I = ReelTop; I < ReelTop + Shown; ++I)
    {
        const double Top = Y + 84 + Pitch * (I - ReelTop);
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

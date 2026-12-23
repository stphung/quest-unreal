#include "Meadow.h"

namespace
{
double Value(const Trials::View &Frame, const TCHAR *Name)
{
    double N = 0;
    Frame->TryGetNumberField(Name, N);
    return N;
}

bool Flag(const Trials::View &Frame, const TCHAR *Name)
{
    bool B = false;
    Frame->TryGetBoolField(Name, B);
    return B;
}

FString String(const Trials::View &Frame, const TCHAR *Name)
{
    FString S;
    Frame->TryGetStringField(Name, S);
    return S;
}
} // namespace

// Keep each Rust snapshot immutable. Commands, saves and timers always use
// Run.Frame. Only the view of an exchange waits for the blade to connect.
void AMeadowHUD::ReceiveStep(int OldLevel)
{
    using namespace QuestCombat;
    const auto &Now = Run.Frame;
    const double Damage = Value(Now, TEXT("strike"));
    const double Taken = Value(Now, TEXT("hurt"));
    const double XP = Value(Now, TEXT("reward"));
    const double Reflected = Value(Now, TEXT("reflected"));
    const double Healed = Value(Now, TEXT("healed"));
    const bool Block = !String(Now, TEXT("blocked")).IsEmpty();
    const TArray<TSharedPtr<FJsonValue>> *Hits = nullptr;
    const bool Multiple = Now->TryGetArrayField(TEXT("hits"), Hits) && !Hits->IsEmpty();
    const bool Attacking = Damage > 0 || Block || Multiple;
    const bool Answering = Taken > 0 || Flag(Now, TEXT("enemySwing")) || Reflected > 0;
    const bool Active = !Run.Object(TEXT("panel")) && !Sheet;
    const bool ImpactDue = Active && (Attacking || Answering) && LastGameFrame.IsValid();
    double When = Clock + (ImpactDue ? ContactTime : 0.f);

    if (ImpactDue)
    {
        // A fixed contact offset preserves the order of overlapping blows.
        // Shorten the HERO's anticipation/recovery for haste. Leave the
        // opponent's movement at its own speed even on simultaneous hits.
        const double Interval = Value(Now, TEXT("swingSeconds"));
        const double Tick = Run.Number(TEXT("tickMs")) * .001;
        const double Period = Interval > 0 && Tick > 0 ? FMath::CeilToDouble(Interval / Tick) * Tick : 1.5;
        const double Tempo = FMath::Max(1., 1.067 / Period);
        // A foe may already have taken a turn in the simulation while
        // Rowan is putting the pole down or fleeing the previous dungeon.
        // Anchor only this presentation to the first planted strike.
        // Preserve the ordering of overlapping blows and their numbers.
        const double RealContact = When;
        if (Travel < 1 && !Run.Object(TEXT("fish")))
            When = FMath::Max(When, TravelStart + TravelDuration + .28);
        // The next strike can arrive after the first was popped from the
        // queue but before its recovery has played. Only reserve recovery
        // for delayed blows. Ordinary combat keeps its native intervals.
        When = FMath::Max(When, NextContact);
        if (Attacking)
            When = FMath::Max(When, BladeFree);
        if (Answering)
            When = FMath::Max(When, ClawsFree);
        if (When > RealContact)
        {
            if (Attacking)
                BladeFree = When + .92 / Tempo;
            if (Answering)
                ClawsFree = When + .91;
            NextContact = When + .21;
        }
        // Pick the gesture once per actual attack. A blocked cut or a
        // multi-hit weapon still has only one grip and a single windup.
        Blows.Add({LastGameFrame, When, Tempo, Attacking, Answering, Run.Flag(TEXT("critical")), NextReply});
        if (Attacking)
            NextReply = !NextReply;
    }

    auto Mark = [&](EKind Kind, double Amount, int Stack = 0) {
        if (Active)
            Numbers.Add({When, Kind, Amount, Stack});
    };
    int Stack = 0;
    if (Multiple)
    {
        for (const auto &Hit : *Hits)
        {
            const auto &Part = Hit->AsObject();
            Mark(Flag(Part, TEXT("critical")) ? EKind::Critical : EKind::Strike, Value(Part, TEXT("damage")),
                 Stack++);
        }
    }
    else if (Damage > 0)
        Mark(Run.Flag(TEXT("critical")) ? EKind::Critical : EKind::Strike, Damage, Stack++);
    if (Block)
        Mark(EKind::Blocked, 0, Stack++);
    if (Reflected)
        Mark(EKind::Return, Reflected, Stack++);
    if (Answering)
        Mark(EKind::Hurt, Taken);
    if (Healed)
        Mark(EKind::Heal, Healed);
    if (XP)
        Mark(EKind::Award, XP);

    const Trials::List *Catches = nullptr;
    if (Active && Now->TryGetArrayField(TEXT("catches"), Catches))
        for (int I = 0; I < Catches->Num(); ++I)
        {
            const auto &Fish = (*Catches)[I]->AsArray();
            Landings.Add({When, Fish[0]->AsString(), Fish[1]->AsString(), I, Catches->Num()});
        }
    const bool Landing = Flag(Now, TEXT("landed"));
    FString Message = String(Now, TEXT("notice"));
    if (OldLevel != Run.Number(TEXT("level")))
    {
        const FString Up = FString::Printf(TEXT("Level %d"), Run.Number(TEXT("level")));
        Message = Message.IsEmpty() ? Up : Up + TEXT("     /     ") + Message;
    }
    if (!Message.IsEmpty())
    {
        // A final catch or a retreat belongs to the place we are leaving.
        // Use presence of the original session, not the English message.
        const Trials::View *Previous = nullptr;
        const bool Departure =
            LastGameFrame &&
            ((LastGameFrame->TryGetObjectField(TEXT("fish"), Previous) && !Run.Object(TEXT("fish"))) ||
             (LastGameFrame->TryGetObjectField(TEXT("dungeon"), Previous) && !Run.Object(TEXT("dungeon"))));
        Messages.Add({When, Message, Landing, Departure});
    }
}

void AMeadowHUD::CombatPose()
{
    PresentTime = Clock;
    ShownFrame = Run.Frame;
    const auto Page = Run.Object(TEXT("panel"));
    const bool Roster = Page && (Page->HasField(TEXT("lobby")) || Page->HasField(TEXT("accounts")));
    if (Roster || (LastGameFrame && LastGameFrame->GetStringField(TEXT("hero")) != Run.Text(TEXT("hero"))))
    {
        NoticeTime = HitTime = HurtTime = 100;
        NextReply = ReplyCut = false;
        BladeFree = ClawsFree = NextContact = 0;
        LegendaryNotice = DepartureNotice = false;
        Messages.Reset();
        Landings.Reset();
        PolePhase.Reset();
        Numbers.Reset();
        Blows.Reset();
    }
    LastGameFrame = Run.Frame;
    if (Reviewing && !AnimatedReview)
        return;

    // An opened menu must immediately reflect any committed Rust action.
    if (Page || Sheet)
    {
        BladeFree = ClawsFree = NextContact = 0;
        Blows.Reset();
        Numbers.Reset();
    }
    while (!Messages.IsEmpty() && Messages[0].At <= PresentTime)
    {
        const auto &Event = Messages[0];
        if (Event.Legendary || !LegendaryNotice || NoticeTime >= 4)
        {
            NoticeTime = PresentTime - Event.At;
            Notice = Event.Label;
            LegendaryNotice = Event.Legendary;
            DepartureNotice = Event.Departure;
        }
        Messages.RemoveAt(0, 1, EAllowShrinking::No);
    }
    Landings.RemoveAll([&](const auto &Fish) { return PresentTime - Fish.At >= .83; });
    Numbers.RemoveAll([&](const auto &N) { return PresentTime - N.At > 1.15; });
    for (const auto &Blow : Blows)
    {
        const double Age = PresentTime - Blow.When;
        if (Blow.Player && Age * Blow.Tempo + .0001 >= -ContactTime)
        {
            SwingRate = Blow.Tempo;
            // Give the edge one sampled frame at contact. Without this,
            // a hasted cut could cross the entire target between frames.
            HitTime = ContactTime + (Age >= 0. && Age * SwingRate < .17 ? 0. : Age * SwingRate);
            Critical = Blow.Critical;
            ReplyCut = Blow.Reply;
        }
        if (Blow.Enemy && Age + .0001 >= -ContactTime)
        {
            HurtTime = ContactTime + Age;
        }
    }
    Blows.RemoveAll([&](const auto &B) { return B.When <= PresentTime; });
    if (!Blows.IsEmpty())
        ShownFrame = Blows[0].Before;
}

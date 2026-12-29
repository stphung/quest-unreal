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
    // Quest can still resolve attacks while a menu is open. Keep the
    // scene moving underneath, including the blow that discovers a pond.
    const auto Page = Run.Object(TEXT("panel"));
    const bool Active = !Page || (!Page->HasField(TEXT("lobby")) && !Page->HasField(TEXT("accounts")));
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
        if (Travel < 1)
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
        Rowan::Phrase Action;
        if (Attacking)
        {
            const auto &Steel = Appearance ? Appearance->Weapon : Meadow::Piece{};
            Action = FootworkSequence.Next(Block, Steel.Is(TEXT("Greatsword")) || Steel.Is(TEXT("Spear")),
                                           !Steel.Worn() || Steel.Is(TEXT("Dagger")), GuardZ, Tempo);
        }
        Blows.Add({LastGameFrame, When, Tempo, Attacking, Answering, Run.Flag(TEXT("critical")), Action});
    }

    // At strong Garden and equipment bonuses, a double catch can precede
    // the arrival on the dock. The originals remain in Run.Frame and are
    // saved immediately. Reserve the hands, not any game time.
    const auto Fishing = Run.Object(TEXT("fish"));
    const Trials::View *Earlier = nullptr;
    const bool WasFishing = LastGameFrame && LastGameFrame->TryGetObjectField(TEXT("fish"), Earlier);
    bool Fast = SwiftAngler;
    if (Fishing || WasFishing)
        (Fishing ? Fishing : *Earlier)->TryGetBoolField(TEXT("swift"), Fast);
    const double Pace = Fast ? Meadow::Angling::SwiftTempo : 1.;
    if (Fishing && !WasFishing && When > Clock + ContactTime + .001)
    {
        // The first kill on the way back can find another pond. Its first
        // bite might arrive before this finishing blow has even played.
        // Allow for the recovery and the full walk onto the *new* pier.
        PoleReady = FMath::Max(PoleReady, When + (Recovery - ContactTime) +
            Meadow::Angling::ApproachSeconds * LongestRoute / Pace + Meadow::Angling::CastLead);
    }
    const Trials::List *Catches = nullptr;
    const bool Caught = Now->TryGetArrayField(TEXT("catches"), Catches) && !Catches->IsEmpty();
    if (Caught)
    {
        const bool FinalReel = !Fishing;
        const double InHand = LastScene.Z == 1 && Travel < 1
                              ? TravelStart + TravelDuration + Meadow::Angling::CastLead : When;
        When = FMath::Max3(When, InHand, PoleReady);
        const double Rate = FinalReel ? Pace : (Fast || When > Clock + .01 ? 1.46 : 1.);
        Reels.Add({LastGameFrame, Now, When, Rate});
        PoleReady = When + Meadow::Angling::FinishTime / Rate;
    }
    auto Mark = [&](EKind Kind, double Amount) {
        if (!Active)
            return;
        Number Caption{When, Kind, Amount};
        Caption.Place(Numbers);
        Numbers.Add(Caption);
    };
    if (Multiple)
    {
        for (const auto &Hit : *Hits)
        {
            const auto &Part = Hit->AsObject();
            Mark(Flag(Part, TEXT("critical")) ? EKind::Critical : EKind::Strike,
                 Value(Part, TEXT("damage")));
        }
    }
    else if (Damage > 0)
        Mark(Run.Flag(TEXT("critical")) ? EKind::Critical : EKind::Strike, Damage);
    if (Block)
        Mark(EKind::Blocked, 0);
    if (Reflected)
        Mark(EKind::Return, Reflected);
    if (Answering)
        Mark(EKind::Hurt, Taken);
    if (Active && Healed)
    {
        // Regeneration following a queued hit belongs to the recovered
        // health bar. Preserve every value, including small final top-ups.
        double At = Blows.IsEmpty() ? When : FMath::Max(When, Blows.Last().When);
        for (const auto &N : Numbers)
            if (N.Kind == EKind::Heal && N.At > Clock)
                At = FMath::Max(At, N.At + .19);
        Numbers.Add({At, EKind::Heal, Healed});
    }
    if (XP)
        Mark(EKind::Award, XP);

    const bool Landing = Flag(Now, TEXT("landed"));
    FString Message = String(Now, TEXT("notice"));
    if (OldLevel < Run.Number(TEXT("level")))
    {
        const FString Up = FString::Printf(TEXT("Level %d"), Run.Number(TEXT("level")));
        Message = Message.IsEmpty() ? Up : Up + TEXT("     /     ") + Message;
    }
    if (!Message.IsEmpty())
    {
        // A command can end fishing after the reward tick but before
        // the fish reaches the bucket. Keep the notice with that reel.
        const Trials::View *Previous = nullptr;
        auto Exit = QuestCombat::ENoticeExit::None;
        if (Caught || (WasFishing && !Fishing))
            Exit = QuestCombat::ENoticeExit::Shore;
        else if (LastGameFrame && LastGameFrame->TryGetObjectField(TEXT("dungeon"), Previous) &&
                 !Run.Object(TEXT("dungeon")))
            Exit = QuestCombat::ENoticeExit::Chamber;
        Messages.Add({When, Message, Landing, Exit});
    }
}

// Another hero has no part in the blows and catches still on their way.
void AMeadowHUD::ForgetExchange()
{
    NoticeTime = HitTime = HurtTime = 100;
    FootworkSequence = {};
    Gesture = {};
    BladeFree = ClawsFree = NextContact = 0;
    LegendaryNotice = false;
    NoticeExit = QuestCombat::ENoticeExit::None;
    Messages.Reset();
    Landings.Reset();
    Reels.Reset();
    InterruptedPier.Reset();
    EnemyBar = {};
    PoleReady = 0.;
    PolePhase.Reset();
    Numbers.Reset();
    Blows.Reset();
}

void AMeadowHUD::CombatPose()
{
    PresentTime = Clock;
    ShownFrame = Run.Frame;
    const auto Page = Run.Object(TEXT("panel"));
    const bool Roster = Page && (Page->HasField(TEXT("lobby")) || Page->HasField(TEXT("accounts")));
    if (Roster || (LastGameFrame && LastGameFrame->GetStringField(TEXT("hero")) != Run.Text(TEXT("hero"))))
        ForgetExchange();
    else if (LastGameFrame && LastGameFrame != Run.Frame)
    {
        // Commands can end a session between ticks. A prestige clears the
        // loadout immediately, but an earned catch still belongs on the pier.
        const Trials::View *Previous = nullptr;
        if (LastGameFrame->TryGetObjectField(TEXT("fish"), Previous) && !Run.Object(TEXT("fish")))
        {
            using namespace Meadow::Angling;
            bool Fast = SwiftAngler;
            (*Previous)->TryGetBoolField(TEXT("swift"), Fast);
            const double Pace = Fast ? SwiftTempo : 1.;
            const double Home = ReturnSeconds * LongestRoute / Pace;
            if (!Reels.IsEmpty())
            {
                Reels.Last().Rate = Pace;
                NextContact = FMath::Max(NextContact, Reels.Last().At + Home + .33);
            }
            else if (LastScene.Z == 1 && OnLocation && Travel < 1)
            {
                // With no catch pending, reverse the set-down at the moment
                // the wood touches the boards if we still have the handle.
                InterruptedPier = LastGameFrame;
                KeepHandle = Travel < PutDown;
                const double ReadyAt = TravelStart + TravelDuration * (KeepHandle ? PutDown : 1.);
                NextContact = FMath::Max(NextContact, ReadyAt + Home * (KeepHandle ? 1. - LiftPail : 1.) + .33);
            }
        }
    }
    LastGameFrame = Run.Frame;
    if (Reviewing && !AnimatedReview)
        return;

    while (!Messages.IsEmpty() && Messages[0].At <= PresentTime)
    {
        const auto &Event = Messages[0];
        if (Event.Legendary || !LegendaryNotice || NoticeTime >= 4)
        {
            NoticeTime = PresentTime - Event.At;
            Notice = Event.Label;
            LegendaryNotice = Event.Legendary;
            NoticeExit = Event.Exit;
        }
        Messages.RemoveAt(0, 1, EAllowShrinking::No);
    }
    if (!Landings.IsEmpty() && CatchAge() >= Meadow::Angling::FinishTime)
        Landings.Reset();
    while (!Reels.IsEmpty() && Reels[0].At <= PresentTime)
    {
        const auto &Reel = Reels[0];
        const auto &Group = Reel.Result->GetArrayField(TEXT("catches"));
        Landings.Reset();
        LandingRate = Reel.Rate;
        for (int I = 0; I < Group.Num(); ++I)
        {
            const auto &Fish = Group[I]->AsArray();
            Landings.Add({Reel.At, Fish[0]->AsString(), Fish[1]->AsString(), I, Group.Num()});
        }
        Reels.RemoveAt(0, 1, EAllowShrinking::No);
    }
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
            Gesture = Blow.Action;
        }
        if (Blow.Enemy && Age + .0001 >= -ContactTime)
        {
            HurtTime = ContactTime + Age;
        }
    }
    Blows.RemoveAll([&](const auto &B) { return B.When <= PresentTime; });
    if (!Blows.IsEmpty())
        ShownFrame = Blows[0].Before;
    if (!Reels.IsEmpty() && Reels[0].Before && (Blows.IsEmpty() || Reels[0].At < Blows[0].When))
    {
        ShownFrame = Reels[0].Before;
    }
    if (InterruptedPier && Travel < (KeepHandle ? Meadow::Angling::PutDown : 1.))
        ShownFrame = InterruptedPier;

    // Input and a regular tick can share one poll. A blow's first frame
    // may still contain a panel closed by that input. Use the timed scene
    // but always route the *current* menu, key hints and challenge clock.
    const Trials::View *Prior = nullptr;
    const bool Reset = ShownFrame != Run.Frame && Value(ShownFrame, TEXT("prestige")) != Run.Number(TEXT("prestige"));
    if (ShownFrame != Run.Frame && (Reset || Page || ShownFrame->TryGetObjectField(TEXT("panel"), Prior)))
    {
        auto Scene = MakeShared<FJsonObject>();
        Scene->Values = ShownFrame->Values;
        // The player sees the new rank as soon as they accept. Keep the
        // old physical scene through the lift, even on a fast double reel.
        if (Reset)
        {
            const auto &Player = !Blows.IsEmpty() && Value(Blows[0].Before, TEXT("prestige")) == Run.Number(TEXT("prestige"))
                                     ? Blows[0].Before : Run.Frame;
            for (const TCHAR *Key : {TEXT("level"), TEXT("prestige"), TEXT("xp"), TEXT("goal"), TEXT("hp"),
                                      TEXT("maxHP"), TEXT("rank"), TEXT("tier"), TEXT("journal"), TEXT("stats")})
                if (auto Field = Player->TryGetField(Key))
                    Scene->SetField(Key, Field);
        }
        for (const TCHAR *Key : {TEXT("panel"), TEXT("realtime"), TEXT("actions")})
        {
            if (auto Field = Run.Frame->TryGetField(Key))
                Scene->SetField(Key, Field);
            else
                Scene->RemoveField(Key);
        }
        ShownFrame = MoveTemp(Scene);
    }
}

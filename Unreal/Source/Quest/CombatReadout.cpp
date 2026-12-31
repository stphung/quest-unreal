#include "Meadow.h"
#include "GameplayAudio.h"
#include "Components/SkeletalMeshComponent.h"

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

// Only the old opponent is still on stage when the exchange comes due.
// Use its rig, including the metal shells of the Loom engines. The leather
// fighters share the same skeleton as the armoured ones (bestiary/vanguard.py).
bool Armoured(const Bestiary::Form &Form, const USkeletalMeshComponent *Rig)
{
    if (!Form.Mesh || !Rig || !Rig->GetSkinnedAsset())
        return false;
    const FName Mesh(Form.Mesh);
    if (Mesh == TEXT("BriarBandit") || Mesh == TEXT("DustOrc") || Mesh == TEXT("StoneTroll") ||
        Mesh == TEXT("BogShambler") || Mesh == TEXT("DrownedGuard"))
        return false;
    return Rig->GetBoneIndex(TEXT("Chest")) != INDEX_NONE || Rig->GetBoneIndex(TEXT("Mantle")) != INDEX_NONE ||
           Rig->GetBoneIndex(TEXT("Axle")) != INDEX_NONE || Mesh == TEXT("IronBeast");
}

// All hits of one multi-hit attack share one gesture. Consume a windup
// even when inaudible so that unmuting cannot play it again.
FName BladeCue(QuestCombat::Impact &Blow, double Age, bool Plate, double &NextAccent)
{
    if (!Blow.Player || Blow.Silent)
        return NAME_None;
    if (Age < 0.)
    {
        if (Blow.Swung || Age * Blow.Tempo < -.16)
            return NAME_None;
        Blow.Swung = true;
        return TEXT("Swing");
    }
    // CombatPose removes the blow on this frame. Never play anticipation
    // on top of the contact if a slow frame crossed both marks.
    if (Blow.Action.Blocked)
        return TEXT("Block");
    if (!Blow.Damaged)
        return NAME_None;
    // Late in Act I every swing may be critical. Let the ring die away
    // between accents while keeping a material contact on each other hit.
    if (Blow.Critical && Blow.When >= NextAccent)
    {
        NextAccent = Blow.When + 3.;
        return TEXT("Critical");
    }
    return Plate ? TEXT("Plate") : TEXT("Hide");
}

bool Exceptional(const FString &Rarity)
{
    return Rarity == TEXT("Epic") || Rarity == TEXT("Legendary") || Rarity == TEXT("God");
}

// Do not infer an item drop from XP or parse player-facing notices. The
// structured equipment rows also cover upgrades of the same weapon model.
FName EquipmentCue(const Trials::View &Before, const Trials::View &Now)
{
    const Trials::List *Old = nullptr, *New = nullptr;
    if (!Before || !Before->TryGetArrayField(TEXT("equipment"), Old) || !Now->TryGetArrayField(TEXT("equipment"), New))
        return NAME_None;
    FName Result;
    for (int I = 0; I < FMath::Min(Old->Num(), New->Num()); ++I)
    {
        const auto &Item = (*New)[I]->AsArray();
        if (Item.Num() < 4 || Item[3]->AsString().IsEmpty() || FJsonValue::CompareEqual(*(*Old)[I], *(*New)[I]))
            continue;
        if (Exceptional(Item[3]->AsString()))
            return TEXT("Rare");
        Result = TEXT("Loot");
    }
    return Result;
}
} // namespace

FName QuestCombat::LineCues::Sample(double Reach, bool InWater)
{
    if (Reach < .3)
        Casting = true;
    if (!InWater || Reach < .95)
        return NAME_None;
    const FName Sound = Bite ? FName(TEXT("Bite")) : Casting ? FName(TEXT("Cast")) : NAME_None;
    *this = {};
    return Sound;
}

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
        const double Period = Interval > 0 ? Interval : 1.5;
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
        const FName Counter = Taken > 0 ? TEXT("Hurt") : Reflected > 0 ? TEXT("Block") : TEXT("Dodge");
        Blows.Add({LastGameFrame, When, Tempo, Attacking, Answering, Run.Flag(TEXT("critical")), Action,
                   Damage > 0, Counter});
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
    FName Reward;
    if (Active && !Message.IsEmpty() && !Caught && QuestAudio::Enabled(GetWorld()))
        Reward = EquipmentCue(LastGameFrame, Now);
    if (OldLevel < Run.Number(TEXT("level")))
    {
        const FString Up = FString::Printf(TEXT("Level %d"), Run.Number(TEXT("level")));
        Message = Message.IsEmpty() ? Up : Up + TEXT("     /     ") + Message;
        if (Reward != TEXT("Rare"))
            Reward = TEXT("Level");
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
        Messages.Add({When, Message, Landing, Exit, Reward});
    }
}

// Another hero has no part in the blows and catches still on their way.
void AMeadowHUD::ForgetExchange()
{
    SpellInFlight = RaisedBoot[0] = RaisedBoot[1] = false;
    LineSounds = {};
    NextCriticalAccent = 0.;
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
    const double PreviousTime = PresentTime;
    PresentTime = Clock;
    ShownFrame = Run.Frame;
    const auto Page = Run.Object(TEXT("panel"));
    const bool Roster = Page && (Page->HasField(TEXT("lobby")) || Page->HasField(TEXT("accounts")));
    const bool Audible = !Reviewing && !Studying && !Film && !Page && !GameMenu.IsOpen() && !Sheet && QuestAudio::Enabled(GetWorld());
    const bool ChangedHero = LastGameFrame && LastGameFrame->GetStringField(TEXT("hero")) != Run.Text(TEXT("hero"));
    // A departing hero's welcome and in-flight effects cannot follow the
    // next one. Browsing the roster itself should keep its phrase playing.
    if (!AtRoster && (Roster || ChangedHero))
        if (auto *Audio = GetWorld()->GetSubsystem<UQuestGameplayAudio>())
            Audio->Silence();
    if (Roster || ChangedHero)
        ForgetExchange();
    else if (LastGameFrame && LastGameFrame != Run.Frame)
    {
        if (Audible && !AtRoster && !Flag(Run.Frame, TEXT("resumed")) && !Run.Object(TEXT("receipt")))
        {
            const Trials::View *Earlier = nullptr;
            const auto Journal = Run.Object(TEXT("journal"));
            if (Journal && LastGameFrame->TryGetObjectField(TEXT("journal"), Earlier))
            {
                double Was = 0., Left = 0.;
                if (FacingBoss && OnLocation && (*Earlier)->TryGetNumberField(TEXT("enrage"), Was) &&
                    Journal->TryGetNumberField(TEXT("enrage"), Left) && Was >= EnrageWarning && Left < EnrageWarning)
                    QuestAudio::Cue(GetWorld(), TEXT("UiWarn"));
                else if (Value(Journal, TEXT("ascension")) > Value(*Earlier, TEXT("ascension")) ||
                         (!Flag(*Earlier, TEXT("ready")) && Flag(Journal, TEXT("ready"))) ||
                         (Value(Run.Frame, TEXT("prestige")) > Value(LastGameFrame, TEXT("prestige")) &&
                          Value(Run.Frame, TEXT("level")) < Value(LastGameFrame, TEXT("level"))))
                    QuestAudio::Cue(GetWorld(), TEXT("Milestone"));
            }
        }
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

    // Quest continues behind a film or board. An exchange can wait for the
    // hero to finish walking, but must not replay its sound after a skip.
    if (!Audible)
    {
        for (auto &Message : Messages)
            Message.Sound = NAME_None;
        for (auto &Reel : Reels)
            Reel.Silent = true;
    }
    while (!Messages.IsEmpty() && Messages[0].At <= PresentTime)
    {
        const auto &Event = Messages[0];
        if (Event.Legendary || !LegendaryNotice || NoticeTime >= 4)
        {
            NoticeTime = PresentTime - Event.At;
            Notice = Event.Label;
            LegendaryNotice = Event.Legendary;
            NoticeExit = Event.Exit;
            if (!Event.Sound.IsNone() && NoticeTime < .25)
                QuestAudio::Cue(GetWorld(), Event.Sound);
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
        bool Rare = false;
        for (int I = 0; I < Group.Num(); ++I)
        {
            const auto &Fish = Group[I]->AsArray();
            Landings.Add({Reel.At, Fish[0]->AsString(), Fish[1]->AsString(), I, Group.Num()});
            Rare |= Exceptional(Landings.Last().Rarity);
        }
        if (!Reel.Silent && PresentTime - Reel.At < .25)
        {
            QuestAudio::Cue(GetWorld(), TEXT("Catch"));
            if (Rare)
                QuestAudio::Cue(GetWorld(), TEXT("Rare"));
        }
        Reels.RemoveAt(0, 1, EAllowShrinking::No);
    }
    Numbers.RemoveAll([&](const auto &N) { return PresentTime - N.At > 1.15; });
    if (Audible && Numbers.ContainsByPredicate([&](const QuestCombat::Number &Caption) {
            return Caption.Kind == QuestCombat::EKind::Heal && PreviousTime < Caption.At && Caption.At <= PresentTime &&
                   PresentTime - Caption.At < .25;
        }))
        QuestAudio::Cue(GetWorld(), TEXT("Heal"));
    for (auto &Blow : Blows)
    {
        const double Age = PresentTime - Blow.When;
        Blow.Silent |= !Audible;
        if (Age < .24 && !Blow.Silent)
        {
            const FName Cut = BladeCue(Blow, Age, Age >= 0. && Blow.Player && Armoured(Shape, BeastRig), NextCriticalAccent);
            if (!Cut.IsNone())
                QuestAudio::Cue(GetWorld(), Cut);
            if (Blow.Enemy && Age >= 0.)
                QuestAudio::Cue(GetWorld(), Blow.Counter);
        }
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
    const bool Reset = ShownFrame != Run.Frame && Value(ShownFrame, TEXT("prestige")) != Run.Frame->GetNumberField(TEXT("prestige"));
    if (ShownFrame != Run.Frame && (Reset || Page || ShownFrame->TryGetObjectField(TEXT("panel"), Prior)))
    {
        auto Scene = MakeShared<FJsonObject>();
        Scene->Values = ShownFrame->Values;
        // The player sees the new rank as soon as they accept. Keep the
        // old physical scene through the lift, even on a fast double reel.
        if (Reset)
        {
            const auto &Player = !Blows.IsEmpty() && Value(Blows[0].Before, TEXT("prestige")) == Run.Frame->GetNumberField(TEXT("prestige"))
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

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestFieldEventsTest, "Quest.Audio.FieldEvents",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestFieldEventsTest::RunTest(const FString &Parameters)
{
    double NextAccent = 0.;
    QuestCombat::Impact Blow{};
    Blow.Player = Blow.Damaged = true;
    Blow.Tempo = 2.;
    TestTrue(TEXT("Haste shortens the windup"), BladeCue(Blow, -.12, false, NextAccent).IsNone());
    TestEqual(TEXT("One windup"), BladeCue(Blow, -.07, false, NextAccent), FName(TEXT("Swing")));
    TestTrue(TEXT("No repeat on the next frame"), BladeCue(Blow, -.04, false, NextAccent).IsNone());
    TestEqual(TEXT("Strike on contact"), BladeCue(Blow, 0., false, NextAccent), FName(TEXT("Hide")));
    Blow.Swung = false;
    TestEqual(TEXT("Slow frame plays contact without a late swing"), BladeCue(Blow, .08, true, NextAccent), FName(TEXT("Plate")));
    Blow.Critical = true;
    TestEqual(TEXT("A critical replaces the ordinary contact"), BladeCue(Blow, 0., true, NextAccent), FName(TEXT("Critical")));
    Blow.When = .6;
    TestEqual(TEXT("A critical streak keeps contact on hide"), BladeCue(Blow, 0., false, NextAccent), FName(TEXT("Hide")));
    Blow.When = 3.;
    TestEqual(TEXT("The accent returns"), BladeCue(Blow, 0., true, NextAccent), FName(TEXT("Critical")));
    Blow.Damaged = false;
    TestTrue(TEXT("No impact for zero damage"), BladeCue(Blow, 0., true, NextAccent).IsNone());
    Blow.Action.Blocked = true;
    TestEqual(TEXT("Blocked attacks have their own feedback"), BladeCue(Blow, 0., true, NextAccent), FName(TEXT("Block")));
    Blow.Silent = true;
    TestTrue(TEXT("Interrupted attack cannot resume after a skip"), BladeCue(Blow, 0., true, NextAccent).IsNone());
    Blow.Silent = false;
    Blow.Player = false;
    TestTrue(TEXT("An enemy attack does not move the player's blade"), BladeCue(Blow, -.05, true, NextAccent).IsNone());

    QuestCombat::LineCues Line;
    TestTrue(TEXT("Existing float on resume"), Line.Sample(1., true).IsNone());
    TestTrue(TEXT("Wind back"), Line.Sample(.1, false).IsNone());
    TestEqual(TEXT("Float drops"), Line.Sample(.98, true), FName(TEXT("Cast")));
    TestTrue(TEXT("Float rests"), Line.Sample(1., true).IsNone());
    Line.Bite = true;
    TestTrue(TEXT("Early bite waits for the hands"), Line.Sample(.1, false).IsNone());
    TestEqual(TEXT("Bite takes precedence over the cast"), Line.Sample(1., true), FName(TEXT("Bite")));
    TestTrue(TEXT("Only one bite for a pair"), Line.Sample(1., true).IsNone());

    auto Gear = [](const TCHAR *Rarity) {
        auto Frame = MakeShared<FJsonObject>();
        Trials::List Row;
        for (const TCHAR *Cell : {TEXT("Weapon"), TEXT("Blade"), TEXT("Sword"), Rarity})
            Row.Add(MakeShared<FJsonValueString>(Cell));
        Frame->SetArrayField(TEXT("equipment"), {MakeShared<FJsonValueArray>(Row)});
        return Frame;
    };
    const auto Empty = Gear(TEXT(""));
    const auto Sword = Gear(TEXT("Common"));
    TestEqual(TEXT("New equipment"), EquipmentCue(Empty, Sword), FName(TEXT("Loot")));
    TestEqual(TEXT("Exceptional upgrade"), EquipmentCue(Sword, Gear(TEXT("Legendary"))), FName(TEXT("Rare")));
    TestTrue(TEXT("Identical snapshot"), EquipmentCue(Sword, Gear(TEXT("Common"))).IsNone());
    TestTrue(TEXT("Reset is not a reward"), EquipmentCue(Sword, Empty).IsNone());
    return true;
}
#endif

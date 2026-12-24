// Exercise all invitations on an isolated Ascent copy. The viewport gets
// actual presses (including repeats and paired character events). No board,
// move, draw, payout or game rule is supplied by this test.
#include "Meadow.h"

#if !UE_BUILD_SHIPPING
#include "Engine/World.h"
#include "UnrealClient.h"
#include "QuestFilm.h"

namespace
{
using Trials::View;

FIntPoint TrialPosition(const View &Board, const TCHAR *Key)
{
    const auto &C = Board->GetArrayField(Key);
    return FIntPoint(C[1]->AsNumber(), C[0]->AsNumber());
}

void Walk(UQuestViewport &Keys, FIntPoint From, FIntPoint To)
{
    const auto D = To - From;
    for (int I = 0; I < FMath::Abs(D.Y); ++I)
        Keys.TryKey(D.Y < 0 ? EKeys::Up : EKeys::Down, 0, true);
    for (int I = 0; I < FMath::Abs(D.X); ++I)
        Keys.TryKey(D.X < 0 ? EKeys::Left : EKeys::Right, 0, true);
}

// Use the same light-chasing strategy as the Rust playthrough. Read only
// the visible cells and the advertised move limit. Each press still goes
// through the puzzle's own handler, including the last, winning toggle.
TArray<FIntPoint> PlanLights(const View &Board)
{
    const auto &Grid = Board->GetArrayField(TEXT("grid"));
    const int Side = Grid.Num();
    if (Side < 1 || Side > 12)
        return {};
    TArray<int> Rows;
    for (const auto &Row : Grid)
    {
        int Bits = 0;
        for (int X = 0; X < Side; ++X)
            if (Row->AsArray()[X]->AsBool())
                Bits |= 1 << X;
        Rows.Add(Bits);
    }
    const int Mask = (1 << Side) - 1;
    for (int Start = 0; Start <= Mask; ++Start)
    {
        int Above = 0, Press = Start;
        TArray<FIntPoint> Plan;
        for (int Y = 0; Y < Side; ++Y)
        {
            for (int X = 0; X < Side; ++X)
                if (Press & (1 << X))
                    Plan.Add({X, Y});
            const int Below = (Rows[Y] ^ Above ^ Press ^ (Press << 1) ^ (Press >> 1)) & Mask;
            Above = Press;
            Press = Below;
        }
        if (Press == 0 && Plan.Num() <= Board->GetIntegerField(TEXT("limit")))
            return Plan;
    }
    return {};
}

bool TryMove(const FString &Kind, UQuestViewport &Keys, const View &Game)
{
    auto Hit = [&](FKey Key, TCHAR Ch = 0) { Keys.TryKey(Key, Ch, true); };
    if (Game->HasField(TEXT("waiting")))
    {
        if (!Game->GetBoolField(TEXT("waiting")))
            return false;
        Hit(EKeys::SpaceBar, ' ');
        if (Kind == TEXT("Snake"))
            Hit(EKeys::Up);
        else if (Kind == TEXT("Jezzball"))
            Hit(EKeys::X, 'x');
        else if (Kind == TEXT("RunicShift"))
            Hit(TrialPosition(Game, TEXT("cursor")).X > 0 ? EKeys::Left : EKeys::Right);
        // Stop on the same poll, so a slow screenshot cannot lose a life.
        Hit(EKeys::Escape);
    }
    else if (Kind == TEXT("Chess"))
    {
        Hit(EKeys::Enter);
        Hit(EKeys::Up);
        Hit(EKeys::Enter);
    }
    else if (Kind == TEXT("Gomoku") || Kind == TEXT("Go") || Kind == TEXT("Morris"))
        Hit(EKeys::Enter);
    else if (Kind == TEXT("Minesweeper"))
        Hit(EKeys::F, 'f');
    else if (Kind == TEXT("Rune"))
    {
        Hit(EKeys::Right);
        Hit(EKeys::Up);
    }
    else if (Kind == TEXT("Sudoku"))
    {
        const auto &Given = Game->GetArrayField(TEXT("given"));
        for (int Y = 0; Y < Given.Num(); ++Y)
            for (int X = 0; X < Given[Y]->AsArray().Num(); ++X)
                if (!Given[Y]->AsArray()[X]->AsBool())
                {
                    Walk(Keys, TrialPosition(Game, TEXT("cursor")), {X, Y});
                    Hit(EKeys::Three, '3');
                    return true;
                }
        return false;
    }
    else if (Kind == TEXT("VaultWarden"))
    {
        const auto P = TrialPosition(Game, TEXT("hero"));
        const auto &Rows = Game->GetArrayField(TEXT("walls"));
        for (auto D : {FIntPoint(0, -1), FIntPoint(0, 1), FIntPoint(-1, 0), FIntPoint(1, 0)})
        {
            const auto At = P + D;
            if (!Rows.IsValidIndex(At.Y) || !Rows[At.Y]->AsArray().IsValidIndex(At.X) ||
                Rows[At.Y]->AsArray()[At.X]->AsBool())
                continue;
            const auto Occupied = [&](const auto &Box) {
                return Box->AsArray()[0]->AsNumber() == At.Y && Box->AsArray()[1]->AsNumber() == At.X;
            };
            if (Game->GetArrayField(TEXT("boxes")).ContainsByPredicate(Occupied))
                continue;
            Walk(Keys, P, At);
            return true;
        }
        return false;
    }
    else if (Kind == TEXT("ShardFusion"))
    {
        for (const auto &Row : Game->GetArrayField(TEXT("grid")))
        {
            const auto &Line = Row->AsArray();
            for (int Col = 1; Col < Line.Num(); ++Col)
                if ((Line[Col - 1]->AsNumber() > 0) != (Line[Col]->AsNumber() > 0))
                {
                    Hit(Line[Col]->AsNumber() > 0 ? EKeys::Left : EKeys::Right);
                    return true;
                }
        }
        return false;
    }
    else
        return false;
    return true;
}

bool Responded(const FString &Kind, const View &Before, const View &After)
{
    if (Before->HasField(TEXT("waiting")) &&
        (After->GetBoolField(TEXT("waiting")) || !After->GetBoolField(TEXT("forfeit"))))
        return false;
    if (Kind == TEXT("FlappyBird"))
        return true;
    if (Kind == TEXT("Snake"))
        return After->GetArrayField(TEXT("nextDirection"))[1]->AsNumber() == -1;
    if (Kind == TEXT("Jezzball"))
        return After->GetBoolField(TEXT("horizontal")) != Before->GetBoolField(TEXT("horizontal"));
    if (Kind == TEXT("RunicShift"))
        return FMath::Abs(TrialPosition(After, TEXT("cursor")).X - TrialPosition(Before, TEXT("cursor")).X) == 1;
    if (Kind == TEXT("Minesweeper"))
        return After->GetIntegerField(TEXT("flags")) == 1;
    if (Kind == TEXT("Rune"))
    {
        // An empty socket is null. The first rune is numeric zero.
        const auto &Rune = After->GetArrayField(TEXT("draft"))[1];
        return Before->GetArrayField(TEXT("draft"))[1]->IsNull() && After->GetIntegerField(TEXT("cur")) == 1 &&
               Rune->Type == EJson::Number && Rune->AsNumber() == 0;
    }
    if (Kind == TEXT("Sudoku"))
    {
        const auto C = TrialPosition(After, TEXT("cursor"));
        return !Before->GetArrayField(TEXT("given"))[C.Y]->AsArray()[C.X]->AsBool() &&
               After->GetArrayField(TEXT("grid"))[C.Y]->AsArray()[C.X]->AsNumber() == 3 &&
               After->GetIntegerField(TEXT("open")) + 1 == Before->GetIntegerField(TEXT("open"));
    }
    if (Kind == TEXT("VaultWarden"))
        return After->GetIntegerField(TEXT("moves")) == 1 && TrialPosition(Before, TEXT("hero")) != TrialPosition(After, TEXT("hero"));
    if (Kind == TEXT("ShardFusion"))
        return After->GetNumberField(TEXT("sliding")) > 0 || After->GetIntegerField(TEXT("score")) > 0 ||
               After->GetIntegerField(TEXT("empty")) < Before->GetIntegerField(TEXT("empty"));
    if (Kind == TEXT("Go"))
        return After->GetArrayField(TEXT("pieces")).ContainsByPredicate(
            [](const auto &Stone) { return Stone->AsNumber() == 1; });
    if (Kind == TEXT("Morris"))
        return After->GetArrayField(TEXT("played"))[0]->AsNumber() == 1;
    if (Kind == TEXT("Chess") || Kind == TEXT("Gomoku"))
        return After->GetIntegerField(TEXT("count")) >= 1;
    return false;
}
// A dedicated copy of the Rust playtest library recommends one key at
// a time. Only the real viewport may deliver it, including the character
// and repeat events that accompany a printable key on macOS.
bool MatchKey(UQuestViewport &Keys, const FString &Name)
{
    if (Name.Len() == 1 && FChar::IsDigit(Name[0]) && Name[0] >= '0' && Name[0] <= '9')
    {
        const FKey Digits[] = {EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four,
                               EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine};
        Keys.TryKey(Digits[Name[0] - '0'], Name[0], true);
        return true;
    }
    for (const auto &Key : {EKeys::Left, EKeys::Right, EKeys::Up, EKeys::Down, EKeys::Enter,
                            EKeys::Escape, EKeys::BackSpace, EKeys::SpaceBar, EKeys::F, EKeys::X,
                            EKeys::P, EKeys::R})
    {
        if (Key.GetFName().ToString().Equals(Name, ESearchCase::IgnoreCase))
        {
            const TCHAR Character = Key == EKeys::SpaceBar ? ' ' : Name.Len() == 1 ? FChar::ToLower(Name[0]) : 0;
            Keys.TryKey(Key, Character, true);
            return true;
        }
    }
    return false;
}

} // namespace

struct FQuestTrialTour
{
    enum class Stage
    {
        Invoke, Confirm, Roll, Offer, Invitations, Discover, Select, Difficulty, Launch, Play, Pause, Result, Collect, Return,
        OpenDetails, AcceptTier
    };
    Stage At = Stage::Invoke;
    FString Kind, Target;
    FQuestFilm Film;
    int Tier = 0, LastCommand = -1, Inputs = 0;
    bool Won = false;
    TSet<FString> Played;
    TArray<FIntPoint> Lights;
    Trials::View Before;
    double ResumeAt = 0;
    int Steps = 0, Wins = 0, Invoked = 0, NextLight = 0;
};

void AMeadowHUD::ProbeTrials(UQuestViewport &Keys, double Time)
{
    const bool Full = ProbeMode == TEXT("Victories");
    if (!TrialTour)
    {
        TrialTour = MakeShared<FQuestTrialTour>();
        if (Full)
        {
            TrialTour->Target = FPlatformMisc::GetEnvironmentVariable(TEXT("QUEST_VIEWPORT_GAME"));
            TrialTour->Tier = FCString::Atoi(*FPlatformMisc::GetEnvironmentVariable(TEXT("QUEST_VIEWPORT_TIER")));
        }
    }
    FQuestTrialTour &Tour = *TrialTour;
    using Stage = FQuestTrialTour::Stage;
    Tour.Film.Sample(Time);
    if (Time < Tour.ResumeAt || Run.Waiting() || Run.Flag(TEXT("opponentThinking")))
        return;
    auto Fail = [&](const TCHAR *Why) {
        UE_LOG(LogTemp, Error, TEXT("Quest probe %s at %d (%s) failed %s"),
               *ProbeMode, int(Tour.At), *Tour.Kind, Why);
        Keys.Discard();
        FPlatformMisc::RequestExitWithStatus(false, 3);
    };
    auto Next = [&](Stage To, double Delay = .045) {
        Tour.At = To;
        Tour.ResumeAt = Time + Delay;
    };
    auto Key = [&](FKey Code, TCHAR C = 0) { Keys.TryKey(Code, C, true); };
    auto Enter = [&]() { Key(EKeys::Enter); };
    auto Back = [&]() { Key(EKeys::Escape); };
    auto Shot = [&](const FString &Name) {
        FScreenshotRequest::RequestScreenshot(TEXT("Probe-Trials-") + Name + TEXT(".png"), false, false);
    };
    auto Panel = Run.Object(TEXT("panel"));
    auto Read = [&](const TCHAR *Field) -> Trials::View {
        const Trials::View *Out = nullptr;
        return Panel && Panel->TryGetObjectField(Field, Out) ? *Out : nullptr;
    };
    auto Game = Read(TEXT("board")), Shop = Read(TEXT("exchange"));
    auto Count = [&]() { return Run.Object(TEXT("journal"))->GetIntegerField(TEXT("challenges")); };
    auto Wins = [&]() { return Run.Object(TEXT("journal"))->GetIntegerField(TEXT("wins")); };
    const bool Menu = Game && Game->GetStringField(TEXT("kind")) == TEXT("Menu");
    const bool Puzzle = !Full && Tour.Kind == TEXT("RunicLights");
    const bool Guided = Full && Tour.At == Stage::Play && Game &&
                        Game->GetStringField(TEXT("outcome")).IsEmpty();
    // Acknowledge genuine wake reports and achievements on the same
    // disposable profile, including any earned on the discovery route.
    if ((Panel && !Game && !Shop) || (!Guided && Game && Game->HasField(TEXT("alert"))))
    {
        Enter();
        // Give a reward time to be read again after an achievement
        // temporarily replaced the field, even on a fast machine.
        Next(Tour.At, Full && Tour.At == Stage::Return ? 1.42 : .12);
        return;
    }
    switch (Tour.At)
    {
    case Stage::Invoke:
        if (Panel || Tour.Invoked >= 13 || (Full && Tour.Target.IsEmpty()))
            return Fail(TEXT("open Stormglass"));
        Key(EKeys::G, 'g');
        Enter();
        Next(Stage::Confirm);
        return;
    case Stage::Confirm:
        if (!Shop)
            return Fail(TEXT("missing Stormglass page"));
        if (Shop->GetStringField(TEXT("phase")) == TEXT("Menu"))
        {
            // The original exchange stops offering a draw when fewer
            // than three eligible types remain. Find the rest on foot.
            const auto &Item = Shop->GetArrayField(TEXT("items"))[0]->AsObject();
            if (Item->GetBoolField(TEXT("enabled")) ||
                Shop->GetNumberField(TEXT("balance")) < Item->GetNumberField(TEXT("cost")))
                return Fail(TEXT("disabled draw with enough Stormglass"));
            UE_LOG(LogTemp, Display, TEXT("Quest trial route %d pending, %s"), Count(),
                   *Item->GetStringField(TEXT("reason")));
            Back();
            Next(Stage::Discover);
            return;
        }
        if (Shop->GetStringField(TEXT("phase")) != TEXT("InvokeTrialConfirm"))
            return Fail(TEXT("draw confirmation"));
        ++Tour.Invoked;
        Key(EKeys::Y, 'y');
        Next(Stage::Roll, .29);
        return;
    case Stage::Roll:
        if (!Shop)
            return Fail(TEXT("invoke trial rolling"));
        if (Shop->GetStringField(TEXT("phase")) == TEXT("InvokeTrialRolling"))
        {
            Enter();
            Next(Stage::Roll, .06);
            return;
        }
        Next(Stage::Offer);
        return;
    case Stage::Offer:
    {
        if (!Shop || Shop->GetStringField(TEXT("phase")) != TEXT("InvokeTrial"))
            return Fail(TEXT("choose invitation"));
        const auto &Options = Shop->GetArrayField(TEXT("items"));
        if (!Options.Num())
            return Fail(TEXT("no paid option"));
        int Pick = Options.Num() - 1;
        if (Full)
            for (int I = 0; I < Options.Num(); ++I)
                if (Options[I]->AsObject()->GetStringField(TEXT("trialKind")) == Tour.Target)
                    Pick = I;
        for (int I = 0; I < Pick; ++I)
            Key(EKeys::Down);
        Tour.Kind = Options[Pick]->AsObject()->GetStringField(TEXT("trialKind"));
        if (Tour.Kind == TEXT("RunicLights"))
            return Fail(TEXT("unexpected discovery-only game in store"));
        Enter();
        Next(Stage::Invitations);
        return;
    }
    case Stage::Invitations:
    {
        if (!Menu)
            return Fail(TEXT("challenge list"));
        TSet<FString> Kinds;
        for (const auto &Offer : Game->GetArrayField(TEXT("offers")))
            Kinds.Add(Offer->AsObject()->GetStringField(TEXT("kind")));
        if (!Kinds.Contains(Tour.Kind) || Kinds.Num() != Count())
            return Fail(TEXT("paid invitation or duplicate"));
        if (Full && Kinds.Contains(Tour.Target))
        {
            Next(Stage::Select);
            return;
        }
        Back();
        Next(Stage::Invoke);
        return;
    }
    case Stage::Discover:
        // Only here, while the challenge list is closed and no match
        // is running, step the normal session faster than wall time.
        // The existing Library bonuses and discoveries do all the work.
        if (Panel || Tour.Steps > 3000000)
            return Fail(TEXT("natural invitation"));
        for (int I = 0; I < 192 && Count() < 14; ++I)
        {
            Run.BeginStep();
            if (Run.Collect(true) != FQuestSession::EResult::Ready)
                return Fail(TEXT("discovery tick"));
            if (++Tour.Steps % 25000 == 0)
                UE_LOG(LogTemp, Display, TEXT("Quest trial route %d adventure ticks, %d pending"), Tour.Steps, Count());
            if (Run.Object(TEXT("panel")))
                return;
        }
        if (Count() == 14)
        {
            UE_LOG(LogTemp, Display, TEXT("Quest probe Trials %d paid draws, all invitations after %d adventure ticks"),
                   Tour.Invoked, Tour.Steps);
            Key(EKeys::Tab);
            Next(Stage::Select, .53);
        }
        return;
    case Stage::Select:
    {
        if (!Menu || Game->GetBoolField(TEXT("detail")))
            return Fail(TEXT("select from pending challenges"));
        const auto &Offers = Game->GetArrayField(TEXT("offers"));
        for (int I = Offers.Num() - 1; I >= 0; --I)
        {
            const auto Id = Offers[I]->AsObject()->GetStringField(TEXT("kind"));
            if (Tour.Played.Contains(Id) || (Full && Tour.Target != Id))
                continue;
            Tour.Kind = Id;
            Tour.Wins = Wins();
            if (Full)
                Tour.Film.Start();
            const int Offset = I - Game->GetIntegerField(TEXT("index"));
            for (int J = 0; J < FMath::Abs(Offset); ++J)
                Key(Offset < 0 ? EKeys::Up : EKeys::Down);
            if (Full)
            {
                Next(Stage::OpenDetails, .82);
                return;
            }
            Enter();
            Next(Stage::Difficulty, .24);
            return;
        }
        return Fail(TEXT("missing board"));
    }
    case Stage::OpenDetails:
        Enter();
        Next(Stage::Difficulty, .31);
        return;
    case Stage::Difficulty:
        if (!Menu || !Game->GetBoolField(TEXT("detail")) ||
            Game->GetArrayField(TEXT("offers"))[Game->GetIntegerField(TEXT("index"))]->AsObject()->
                GetStringField(TEXT("kind")) != Tour.Kind)
            return Fail(TEXT("right invitation opened"));
        if (Full)
        {
            if (Tour.Tier < 0 || Tour.Tier >= Game->GetArrayField(TEXT("tiers")).Num())
                return Fail(TEXT("invalid difficulty"));
            for (int I = 0; I < Tour.Tier; ++I)
                Key(EKeys::Down);
            Next(Stage::AcceptTier, 1.05);
            return;
        }
        if (Puzzle)
            for (int I = 1; I < Game->GetArrayField(TEXT("tiers")).Num(); ++I)
                Key(EKeys::Down);
        [[fallthrough]];
    case Stage::AcceptTier:
        Enter();
        Next(Stage::Launch, .48);
        return;
    case Stage::Launch:
        if (!Game || Game->GetStringField(TEXT("kind")) != Tour.Kind)
            return Fail(TEXT("launched board"));
        if (Full)
        {
            UE_LOG(LogTemp, Display, TEXT("Quest match opened %s on %s after %d draws"),
                   *Tour.Kind, *Game->GetStringField(TEXT("difficulty")), Tour.Invoked);
            Next(Stage::Play, 0.);
            return;
        }
        Tour.Before = Game;
        if (Puzzle)
        {
            Tour.Lights = PlanLights(Game);
            if (Tour.Lights.IsEmpty())
                return Fail(TEXT("no solution in the displayed limit"));
            Shot(TEXT("Discovery"));
        }
        else if (!TryMove(Tour.Kind, Keys, Game))
            return Fail(TEXT("no playable opening"));
        Next(Stage::Play, .1);
        return;
    case Stage::Play:
        if (!Game || Game->GetStringField(TEXT("kind")) != Tour.Kind)
            return Fail(TEXT("current board"));
        if (Full)
        {
            const auto Outcome = Game->GetStringField(TEXT("outcome"));
            if (!Outcome.IsEmpty())
            {
                Tour.Won = Outcome == TEXT("Win");
                Tour.Film.Mark(TEXT("result"), Time);
                UE_LOG(LogTemp, Display, TEXT("Quest match result %s %s %s with %d viewport commands"),
                       *Tour.Kind, *Game->GetStringField(TEXT("difficulty")), *Outcome, Tour.Inputs);
                Next(Stage::Result, 1.2);
                return;
            }
            if (const auto Input = Run.Object(TEXT("testInput")))
            {
                FString Error;
                if (Input->TryGetStringField(TEXT("error"), Error))
                    return Fail(*Error);
                const int Id = Input->GetIntegerField(TEXT("id"));
                if (Id == Tour.LastCommand)
                    return;
                const auto Name = Input->GetStringField(TEXT("key"));
                if (Id < Tour.LastCommand || !MatchKey(Keys, Name))
                    return Fail(TEXT("unknown or reordered test command"));
                Tour.LastCommand = Id;
                if (++Tour.Inputs % 50 == 0)
                {
                    UE_LOG(LogTemp, Display, TEXT("Quest match %s %d inputs"), *Tour.Kind, Tour.Inputs);
                }
            }
            return;
        }
        if (Puzzle)
        {
            if (Game->GetIntegerField(TEXT("moves")) != Tour.NextLight)
                return Fail(TEXT("one toggle per space press"));
            if (Tour.NextLight < Tour.Lights.Num())
            {
                Walk(Keys, TrialPosition(Game, TEXT("cursor")), Tour.Lights[Tour.NextLight++]);
                Key(EKeys::SpaceBar, ' ');
                Next(Stage::Play, .21);
                return;
            }
            if (Game->GetIntegerField(TEXT("lit")) != 0)
                return Fail(TEXT("lights remain"));
            Shot(TEXT("Solved"));
            Next(Stage::Result, .2);
            return;
        }
        if (!Responded(Tour.Kind, Tour.Before, Game))
            return Fail(TEXT("specific move change"));
        if (Game->HasField(TEXT("waiting")))
            Next(Stage::Pause);
        else
        {
            Back();
            Next(Stage::Pause);
        }
        return;
    case Stage::Pause:
        if (!Game || !Game->GetBoolField(TEXT("forfeit")) || !Game->GetStringField(TEXT("outcome")).IsEmpty())
            return Fail(TEXT("repeat held at confirmation"));
        // A second, separate press is required. Winning play is covered
        // by the fourteen full matches in the bridge tests.
        Back();
        Next(Stage::Result, .09);
        return;
    case Stage::Result:
        if (!Game || (!Full && Game->GetStringField(TEXT("outcome")) != (Puzzle ? TEXT("Win") : TEXT("Loss"))) ||
            (Full && (Game->GetStringField(TEXT("outcome")).IsEmpty() || Tour.Inputs == 0)) ||
            Game->GetIntegerField(TEXT("closeInMs")) != -1)
            return Fail(TEXT("match outcome"));
        Enter();
        Next(Stage::Collect);
        return;
    case Stage::Collect:
        if (!Game || Game->GetIntegerField(TEXT("closeInMs")) < 0)
            return Fail(TEXT("result acknowledgement"));
        if (Game->GetIntegerField(TEXT("closeInMs")) > 0)
        {
            Next(Stage::Collect, .03 + Game->GetIntegerField(TEXT("closeInMs")) * .001);
            return;
        }
        if (Full)
        {
            Tour.Before = Game;
            ProbeClaim.Reset();
        }
        Enter();
        Next(Stage::Return, Full ? 1.63 : .23);
        return;
    case Stage::Return:
        if (Game || Wins() != Tour.Wins + int(Puzzle || Tour.Won))
            return Fail(TEXT("settled win count and exit"));
        if (Full)
        {
            if (Tour.Won)
            {
                // Check the exact receipt that the HUD drew, independently
                // of the journal count. Achievement alerts pause its age.
                if (!ProbeClaim)
                    return Fail(TEXT("no reward shown in the field"));
                for (const TCHAR *KeyName : {TEXT("kind"), TEXT("difficulty"), TEXT("outcome"), TEXT("reward")})
                    if (ProbeClaim->GetStringField(KeyName) != Tour.Before->GetStringField(KeyName))
                        return Fail(TEXT("wrong reward label"));
                const auto Expected = Tour.Before->GetObjectField(TEXT("payout"));
                const auto Paid = ProbeClaim->GetObjectField(TEXT("payout"));
                for (const TCHAR *Stat : {TEXT("prestige"), TEXT("fishing"), TEXT("stormglass"), TEXT("xp")})
                    if (Paid->GetNumberField(Stat) != Expected->GetNumberField(Stat))
                        return Fail(TEXT("paid reward differs from the final offer"));
                if (ProbeClaim->GetNumberField(TEXT("age")) < .85 && Run.Object(TEXT("receipt")))
                {
                    Next(Stage::Return, .18);
                    return;
                }
                Tour.Film.Mark(TEXT("receipt"), ProbeClaimAt);
                UE_LOG(LogTemp, Display, TEXT("Quest match displayed reward %s / %s"),
                       *Tour.Kind, *ProbeClaim->GetStringField(TEXT("reward")));
            }
            Tour.Film.Stop();
            if (Tour.Won)
            {
                UE_LOG(LogTemp, Display, TEXT("Quest probe passed Victories %s, claimed win %d"), *Tour.Kind, Wins());
            }
            else
            {
                UE_LOG(LogTemp, Display, TEXT("Quest match settled without a win %s"), *Tour.Kind);
            }
            FPlatformMisc::RequestExitWithStatus(false, Tour.Won ? 0 : 4);
            return;
        }
        Tour.Played.Add(Tour.Kind);
        UE_LOG(LogTemp, Display, TEXT("Quest probe Trials %d of 14, %s, %s"), Tour.Played.Num(),
               *Tour.Kind, Puzzle ? TEXT("won and claimed") : TEXT("input and forfeit"));
        if (Tour.Played.Num() == 14)
        {
            UE_LOG(LogTemp, Display, TEXT("Quest probe passed Trials with all 14 boards"));
            FPlatformMisc::RequestExit(false);
            return;
        }
        Key(EKeys::Tab);
        Next(Stage::Select, .15);
        return;
    }
}
#endif

#include "Meadow.h"
#if !UE_BUILD_SHIPPING
#include "Engine/World.h"
#include "UnrealClient.h"

// These runs go through the actual viewport and the same Rust library as
// play.sh. They can only start on disposable, isolated copies of Ascent runs.
bool AMeadowHUD::StartProbe()
{
    if (!FParse::Value(FCommandLine::Get(), TEXT("QuestProbe="), ProbeMode))
        return true;
    const FString Root = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Playtests"));
    const FString Dir =
        FPaths::ConvertRelativePathToFull(FPlatformMisc::GetEnvironmentVariable(TEXT("QUEST_DIR")));
    if (!FPaths::IsUnderDirectory(Dir, Root) || !Dir.EndsWith(TEXT("/Saved/QuestProfiles")) ||
        FPlatformMisc::GetEnvironmentVariable(TEXT("QUEST_UNREAL_SAVE")) != TEXT("1"))
    {
        UE_LOG(LogTemp, Error, TEXT("Quest probe requires live_check.py and a throwaway profile"));
        FPlatformMisc::RequestExitWithStatus(false, 2);
        return false;
    }
    return true;
}
void AMeadowHUD::Probe()
{
    auto *Keys = Cast<UQuestViewport>(GetWorld()->GetGameViewport());
    auto Panel = Run.Object(TEXT("panel"));
    auto Read = [&](const TCHAR *Field) -> Trials::View {
        const Trials::View *Out = nullptr;
        return Panel && Panel->TryGetObjectField(Field, Out) ? *Out : nullptr;
    };
    auto Game = Read(TEXT("board")), Lobby = Read(TEXT("lobby")), Loom = Read(TEXT("loom"));
    auto Check = [&](bool Good, const TCHAR *What) {
        if (!Good)
        {
            UE_LOG(LogTemp, Error, TEXT("Quest probe %s failed at step %d (%s)"), *ProbeMode, ProbeStep,
                   What);
            Keys->Discard();
            FPlatformMisc::RequestExitWithStatus(false, 3);
        }
        return Good;
    };
    auto Shot = [&](const TCHAR *Label) {
        FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Probe-%s-%s.png"), *ProbeMode, Label),
                                              false, false);
    };
    auto Passed = [&]() {
        UE_LOG(LogTemp, Display, TEXT("Quest probe passed %s after %d frames and %d steps"), *ProbeMode,
               ReviewFrame, ProbeStep);
        FPlatformMisc::RequestExit(false);
    };
    if (!Check(++ReviewFrame < 30000, TEXT("timeout")) || ReviewFrame < 30)
        return;
    const double Time = FPlatformTime::Seconds();
    auto Key = [&](FKey K, TCHAR Ch = 0, bool Hold = false) { Keys->TryKey(K, Ch, Hold); };
    auto Enter = [&]() { Key(EKeys::Enter); };
    auto Back = [&]() { Key(EKeys::Escape, 0, true); };
    auto Next = [&](double Wait = .055) {
        ++ProbeStep;
        ProbeTime = Time + Wait;
    };
    if (Time < ProbeTime)
        return;
    if (ProbeMode == TEXT("New"))
    {
        switch (ProbeStep)
        {
        case 0:
            if (!Check(Lobby && Lobby->GetStringField(TEXT("page")) == TEXT("create"), TEXT("new hero")))
                return;
            Shot(TEXT("Create"));
            break;
        case 1:
            Key(EKeys::N, 'N', true);
            Key(EKeys::I, 'i');
            Key(EKeys::Z, 'z');
            Key(EKeys::BackSpace, 0, true);
            Key(EKeys::A, 'a');
            break;
        case 2:
            if (!Check(Lobby && Lobby->GetStringField(TEXT("name")) == TEXT("Nia"),
                       TEXT("paired text and repeat")))
                return;
            // Creation returns to the roster. Confirm the selected hero.
            Enter();
            Enter();
            break;
        case 3:
            if (!Check(!Panel && Run.Text(TEXT("hero")) == TEXT("Nia"), TEXT("start")))
                return;
            Shot(TEXT("Meadow"));
            break;
        case 4:
            Key(EKeys::C, 'c', true);
            break;
        case 5:
            if (!Check(Sheet && SheetPage == 0, TEXT("open character sheet")))
                return;
            Shot(TEXT("Hero"));
            break;
        case 6:
            Key(EKeys::Right, 0, true);
            break;
        case 7:
            if (!Check(Sheet && SheetPage == 1, TEXT("page once")))
                return;
            Back();
            Key(EKeys::F2, 0, true);
            break;
        case 8:
            if (!Check(HiddenUI && !Sheet, TEXT("clean view")))
                return;
            Back();
            Key(EKeys::A, 'a', true);
            break;
        case 9:
            if (!Check(bool(Panel) && !Lobby && !HiddenUI, TEXT("achievements")))
                return;
            Shot(TEXT("Achievements"));
            break;
        case 10:
            Back();
            Back();
            break;
        case 11:
            if (!Lobby && Panel)
                Enter();
            break;
        case 12:
            if (!Check(Lobby && Lobby->GetStringField(TEXT("page")) == TEXT("heroes") &&
                           Lobby->GetArrayField(TEXT("heroes")).Num() == 1,
                       TEXT("roster")))
                return;
            Shot(TEXT("Roster"));
            break;
        case 13:
            Enter();
            break;
        default:
            if (Check(!Lobby && Run.Text(TEXT("hero")) == TEXT("Nia"), TEXT("reload")))
                Passed();
            return;
        }
        Next(.14);
        return;
    }
    // A restored run may have a welcome message or a discovery to read.
    if (ProbeStep == 0 && Panel)
    {
        if (!Check(++ProbeAttempts < 12, TEXT("opening modal")))
            return;
        Enter();
        ProbeTime = Time + .12;
        return;
    }
    if (ProbeMode == TEXT("Panels"))
    {
        switch (ProbeStep)
        {
        case 0:
            Key(EKeys::L, 'l');
            break;
        case 1:
            if (!Check(bool(Loom), TEXT("open Loom")))
                return;
            ProbeCount = Loom->GetIntegerField(TEXT("shuttles"));
            Shot(TEXT("Network"));
            break;
        case 2:
            Key(EKeys::Right, 0, true);
            Key(EKeys::D, 'd', true);
            break;
        case 3:
            if (!Check(Loom && Loom->GetStringField(TEXT("mode")) == TEXT("demolish") &&
                           ProbeCount == Loom->GetIntegerField(TEXT("shuttles")),
                       TEXT("held D cannot confirm")))
                return;
            Shot(TEXT("Demolish"));
            break;
        case 4:
            Enter();
            break;
        case 5:
            if (!Check(Loom && Loom->GetStringField(TEXT("mode")) == TEXT("shuttle") &&
                           ProbeCount == Loom->GetIntegerField(TEXT("shuttles")),
                       TEXT("cancel demolition")))
                return;
            Back();
            Key(EKeys::A, 'a');
            Key(EKeys::Right);
            break;
        case 6:
            if (!Check(bool(Panel), TEXT("late achievements")))
                return;
            Shot(TEXT("Chronicle"));
            break;
        case 7:
            Back();
            Key(EKeys::J, 'j', true);
            break;
        case 8:
            if (!Check(!Panel && Sheet && SheetPage == 2, TEXT("journey")))
                return;
            Shot(TEXT("Journey"));
            break;
        case 9:
            Back();
            Key(EKeys::V, 'v');
            break;
        default:
            if (Check(!Panel && !Sheet && Run.Text(TEXT("hero")) == TEXT("Rowan"), TEXT("Act I boundary")))
                Passed();
            return;
        }
        Next(.14);
        return;
    }
    if (!Check(ProbeMode == TEXT("Go"), TEXT("unknown test")))
        return;
    switch (ProbeStep)
    {
    case 0:
        if (!Check(++ProbeAttempts < 96, TEXT("find Go via Invoke Challenge")))
            return;
        Key(EKeys::G, 'g');
        Enter();
        Key(EKeys::Y, 'y');
        Next(.27);
        return;
    case 1:
        Enter();
        Enter();
        break;
    case 2:
        if (!Check(Game && Game->GetStringField(TEXT("kind")) == TEXT("Menu") &&
                       !Game->GetArrayField(TEXT("offers")).IsEmpty(),
                   TEXT("invitation")))
            return;
        if (Game->GetArrayField(TEXT("offers"))[0]->AsObject()->GetStringField(TEXT("kind")) != TEXT("Go"))
        {
            Enter();
            Key(EKeys::D, 'd');
            ProbeStep = 0;
            ProbeTime = Time + .04;
            return;
        }
        Enter();
        Enter();
        break;
    case 3:
        if (!Check(Game && Game->GetStringField(TEXT("kind")) == TEXT("Go"), TEXT("Go started")))
            return;
        ProbeCursor = Game->GetArrayField(TEXT("cursor"))[1]->AsNumber();
        Enter();
        ProbeBegin = ProbeLast = Time;
        Next(0);
        return;
    case 4:
        if (!Check(bool(Game), TEXT("Go in progress")))
            return;
        if (Game->GetBoolField(TEXT("ai")))
        {
            ProbeMax = FMath::Max(ProbeMax, Time - ProbeLast);
            ProbeLast = Time;
            ++ProbeCount;
            if (Run.Waiting())
            {
                ++ProbeFrames;
                Key(EKeys::Left);
                Enter();
                Back();
            }
            return;
        }
        {
            int Stones[3] = {};
            for (const auto &Value : Game->GetArrayField(TEXT("pieces")))
                ++Stones[FMath::Clamp(int(Value->AsNumber()), 0, 2)];
            UE_LOG(LogTemp, Display,
                   TEXT("Quest probe Go played after %d rolls, %d frames during %.3fs opponent turn, %d "
                        "during pending work, longest frame %.1fms, stones %d/%d"),
                   ProbeAttempts, ProbeCount, Time - ProbeBegin, ProbeFrames, 1000 * ProbeMax, Stones[1],
                   Stones[2]);
            if (!Check(Stones[1] == 1 && Stones[2] == 1 && ProbeFrames > 0 &&
                           Game->GetArrayField(TEXT("cursor"))[1]->AsNumber() == ProbeCursor &&
                           !Game->GetBoolField(TEXT("forfeit")),
                       TEXT("opponent reply without buffered keys")))
                return;
        }
        Shot(TEXT("Reply"));
        break;
    case 5:
        Back();
        break;
    case 6:
        if (!Check(Game && Game->GetBoolField(TEXT("forfeit")) &&
                       Game->GetStringField(TEXT("outcome")).IsEmpty(),
                   TEXT("held Escape only shows prompt")))
            return;
        Key(EKeys::SpaceBar, ' ');
        break;
    case 7:
        if (!Check(Game && !Game->GetBoolField(TEXT("forfeit")), TEXT("resume")))
            return;
        Back();
        Back();
        break;
    case 8:
        if (!Check(Game && Game->GetStringField(TEXT("outcome")) == TEXT("Loss") &&
                       Game->GetIntegerField(TEXT("closeInMs")) < 0,
                   TEXT("forfeit")))
            return;
        Enter();
        Enter();
        Next(.6);
        return;
    case 9:
        if (!Check(Game && Game->GetIntegerField(TEXT("closeInMs")) > 0, TEXT("cooldown")))
            return;
        Shot(TEXT("Report"));
        Next(2.05);
        return;
    case 10:
        Enter();
        break;
    default:
        if (Check(!Game || Game->GetStringField(TEXT("kind")) != TEXT("Go"), TEXT("result closed")))
            Passed();
        return;
    }
    Next();
}
#endif

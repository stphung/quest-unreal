#include "QuestSession.h"
#include "HAL/Event.h"
#include "HAL/Runnable.h"
#include "HAL/RunnableThread.h"
#include "QuestContract.h"
#include "Serialization/JsonSerializer.h"
#include "Standalone.h"
#if WITH_ACCESSIBILITY
#include "Framework/Application/SlateApplication.h"
#include "Widgets/Accessibility/SlateAccessibleMessageHandler.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogQuest, Log, All);

// Quest is single-threaded. Start, input, step and stop all execute on
// this one thread, including its thread-local RNG and search state.
// Only a *copied* frame crosses back to the game thread. During a long
// strategy search, the last immutable frame can be animated normally.
class FQuestSession::FOwner final : public FRunnable
{
    enum class EAction
    {
        Open,
        Input,
        Step,
        Stop
    };
    EAction Action = EAction::Open;
    FEvent *Wake = FPlatformProcess::GetSynchEventFromPool(false);
    FEvent *Done = FPlatformProcess::GetSynchEventFromPool(false);
    FRunnableThread *Thread = nullptr;
    void *Library = nullptr;
    FQuestStart Start = nullptr;
    FQuestPoll Input = nullptr;
    FQuestStep Step = nullptr;
    FQuestStop StopSession = nullptr;
    FQuestError Error = nullptr;
    FString Name, Result;
    uint64 Milliseconds = 0;
    double Finished = 0;
    bool Pending = false;
    void Submit(EAction Next)
    {
        check(!Pending);
        Action = Next;
        Pending = true;
        Wake->Trigger();
    }

    // Each failure has its own message. Checks and players see only the log.
    template <typename Function> bool Bind(Function &Out, const TCHAR *Export)
    {
        Out = reinterpret_cast<Function>(FPlatformProcess::GetDllExport(Library, Export));
        UE_CLOG(!Out, LogQuest, Error, TEXT("Quest bridge has no %s"), Export);
        return Out != nullptr;
    }

  public:
    // Written by the session thread before it hands over an empty frame.
    FString Failure;
    bool Initialize()
    {
        const bool Release = FParse::Param(FCommandLine::Get(), TEXT("QuestRelease"));
        FString Profile = Release ? TEXT("release") : TEXT("debug");
#if !UE_BUILD_SHIPPING
        // StartProbe has already checked the disposable account. Normal
        // play never loads the library with the test input adviser.
        FString Mode;
        if (FParse::Value(FCommandLine::Get(), TEXT("QuestProbe="), Mode) && Mode == TEXT("Victories"))
            Profile = TEXT("viewport/release");
#if WITH_EDITOR
        // Hours can be skipped in this one. Only Tools/deep_play.py builds it.
        if (Mode == TEXT("Deep"))
            Profile = TEXT("deep/release");
#endif
#endif
#if !WITH_EDITOR
        Failure = QuestStandalone::ChooseSaves();
        if (!Failure.IsEmpty())
            return false;
#endif
        Failure = TEXT("Part of the game is missing or does not match. Reinstall Quest, or verify its files in Steam.");
        const FString Path = QuestStandalone::Library(Profile);
        Library = FPlatformProcess::GetDllHandle(*FPaths::ConvertRelativePathToFull(Path));
        if (!Library)
        {
            UE_LOG(LogQuest, Error, TEXT("Quest bridge did not load from %s"), *Path);
            return false;
        }
        FQuestContract Contract = nullptr;
        if (!Bind(Contract, TEXT("quest_contract")) || !Bind(Error, TEXT("quest_error")) ||
            !Bind(Start, TEXT("quest_start")) || !Bind(Step, TEXT("quest_step")) ||
            !Bind(Input, TEXT("quest_poll")) || !Bind(StopSession, TEXT("quest_stop")))
            return false;
        // Unreal and Rust build separately. Either one can be older than the other.
        if (Contract() != QuestContract)
        {
            UE_LOG(LogQuest, Error,
                   TEXT("Quest bridge at %s uses another frame contract (%016llx, expected %016llx). ")
                       TEXT("Rebuild with ./Unreal/play.sh --build"),
                   *Path, Contract(), QuestContract);
            return false;
        }
        Thread = FRunnableThread::Create(this, TEXT("Quest Session"), 8 * 1024 * 1024, TPri_Normal);
        if (!Thread)
            return false;
        Submit(EAction::Open);
        return true;
    }
    virtual uint32 Run() override
    {
        void *Game = nullptr;
        for (;;)
        {
            Wake->Wait();
            if (Action == EAction::Stop)
            {
                if (Game)
                    StopSession(Game);
                return 0;
            }
            if (Action == EAction::Open)
                Game = Start();
            const char *Data = nullptr;
            if (Game)
                Data = Action == EAction::Input
                           ? Input(Game, Name.IsEmpty() ? nullptr : TCHAR_TO_UTF8(*Name), Milliseconds)
                           : Step(Game);
            Result = Data ? FString(UTF8_TO_TCHAR(Data)) : FString();
            // The reason belongs to this thread and lasts until the next call.
            if (!Data)
                Failure = UTF8_TO_TCHAR(Error());
            UE_CLOG(!Data, LogQuest, Error, TEXT("Quest bridge returned no frame. %s"), *Failure);
            Finished = FPlatformTime::Seconds();
            Done->Trigger();
        }
    }
    void Send(const FString &Key, uint64 Ms)
    {
        check(!Pending);
        Name = Key;
        Milliseconds = Ms;
        Submit(EAction::Input);
    }
    void Begin()
    {
        Submit(EAction::Step);
    }
    bool Waiting() const
    {
        return Pending;
    }
    bool Collect(bool Block, FString &Json, double &At)
    {
        if (!Pending || !Done->Wait(Block ? MAX_uint32 : 0u))
            return false;
        Pending = false;
        At = Finished;
        Json = MoveTemp(Result);
        return true;
    }
    virtual ~FOwner() override
    {
        if (Thread)
        {
            if (Pending)
                Done->Wait();
            Action = EAction::Stop;
            Wake->Trigger();
            Thread->WaitForCompletion();
            delete Thread;
        }
        FPlatformProcess::ReturnSynchEventToPool(Wake);
        FPlatformProcess::ReturnSynchEventToPool(Done);
        if (Library)
            FPlatformProcess::FreeDllHandle(Library);
    }
};

FQuestSession::FQuestSession() = default;
FQuestSession::~FQuestSession() = default;

bool FQuestSession::Open()
{
    Owner = MakeUnique<FOwner>();
    return Owner->Initialize() && Collect(true) == EResult::Ready;
}
bool FQuestSession::Send(const FString &Key, uint64 Ms)
{
    Owner->Send(Key, Ms);
    return Collect(true) == EResult::Ready;
}
FString FQuestSession::Failure() const
{
    return Owner ? Owner->Failure : FString();
}
bool FQuestSession::Waiting() const
{
    return Owner && Owner->Waiting();
}
void FQuestSession::BeginStep()
{
    Owner->Begin();
}
FQuestSession::EResult FQuestSession::Collect(bool Block)
{
    FString Data;
    if (!Owner->Collect(Block, Data, CompletedAt))
        return EResult::Thinking;
    TSharedPtr<FJsonObject> NewFrame;
    if (Data.IsEmpty() || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Data), NewFrame) ||
        !NewFrame)
        return EResult::Failed;
#if WITH_ACCESSIBILITY
    // Only announce transitions, never an entire frame, path or roster.
    if (FSlateApplication::IsInitialized())
    {
        const TSharedRef<FSlateAccessibleMessageHandler> Handler = FSlateApplication::Get().GetAccessibleMessageHandler();
        if (Handler->IsActive())
        {
            auto ImportStatus = [](const TSharedPtr<FJsonObject> &State) -> FString {
                const TSharedPtr<FJsonObject> *Panel = nullptr, *Accounts = nullptr;
                if (!State || !State->TryGetObjectField(TEXT("panel"), Panel) ||
                    !(*Panel)->TryGetObjectField(TEXT("accounts"), Accounts))
                    return {};
                if ((*Accounts)->GetBoolField(TEXT("copyReady")))
                    return TEXT("Your copy is ready.");
                if (!(*Accounts)->GetBoolField(TEXT("import")))
                    return {};
                FString Status = (*Accounts)->GetStringField(TEXT("warning"));
                if ((*Accounts)->GetBoolField(TEXT("confirm")))
                    Status += TEXT(" Confirm a separate copy or go back.");
                else if (Status.IsEmpty() && (*Accounts)->GetBoolField(TEXT("enabled")))
                    Status = TEXT("Preview ready. Review before copying.");
                return Status;
            };
            const FString Status = ImportStatus(NewFrame);
            if (!Status.IsEmpty() && Status != ImportStatus(Frame))
                Handler->MakeAccessibleAnnouncement(Status);
        }
    }
#endif
    Frame = MoveTemp(NewFrame);
    return EResult::Ready;
}

void FQuestSession::Close()
{
    Owner.Reset();
}

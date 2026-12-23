#include "QuestSession.h"
#include "HAL/Event.h"
#include "HAL/Runnable.h"
#include "HAL/RunnableThread.h"
#include "Serialization/JsonSerializer.h"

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
    void *(*Start)() = nullptr;
    const char *(*Input)(void *, const char *, uint64) = nullptr;
    const char *(*Step)(void *) = nullptr;
    void (*StopSession)(void *) = nullptr;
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

  public:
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
#endif
        const FString Path = FPaths::ProjectDir() / TEXT("Bridge/target") / Profile / TEXT("libquest_bridge.dylib");
        Library = FPlatformProcess::GetDllHandle(*FPaths::ConvertRelativePathToFull(Path));
        if (!Library)
            return false;
        Start =
            reinterpret_cast<decltype(Start)>(FPlatformProcess::GetDllExport(Library, TEXT("quest_start")));
        StopSession = reinterpret_cast<decltype(StopSession)>(
            FPlatformProcess::GetDllExport(Library, TEXT("quest_stop")));
        Step = reinterpret_cast<decltype(Step)>(FPlatformProcess::GetDllExport(Library, TEXT("quest_step")));
        Input =
            reinterpret_cast<decltype(Input)>(FPlatformProcess::GetDllExport(Library, TEXT("quest_poll")));
        if (!Start || !StopSession || !Step || !Input)
            return false;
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
    Frame = MoveTemp(NewFrame);
    return EResult::Ready;
}

void FQuestSession::Close()
{
    Owner.Reset();
}

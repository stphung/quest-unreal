#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayAssets.generated.h"

struct FStreamableHandle;

namespace QuestAssets
{
enum class EState : uint8 { Absent, Pending, Ready, Failed };

// The active handle is the only strong owner here. Poll it on the game thread
// so a superseded request has no callback that can mutate its former consumer.
class FRequest
{
  public:
    FRequest() = default;
    FRequest(const FRequest &) = delete;
    FRequest &operator=(const FRequest &) = delete;
    FRequest(FRequest &&) = default;
    FRequest &operator=(FRequest &&Other);
    ~FRequest() { Reset(); }

    EState State() const;
    void Reset();
    void FinishStartup() const;
    UObject *Find(const FSoftObjectPath &Path) const;

  protected:
    void Request(TArray<FSoftObjectPath> Paths, UClass *Type, FName Group);
    UObject *At(int32 Index) const;

  private:
#if WITH_DEV_AUTOMATION_TESTS
    friend class FQuestStreamingTest;
#endif
    TSharedPtr<FStreamableHandle> Handle;
    TArray<FSoftObjectPath> Expected;
    UClass *Required = nullptr;
    mutable TMap<FSoftObjectPath, UObject *> Resolved;
    mutable EState Status = EState::Absent;
};

template <typename T>
class TRequest : public FRequest
{
  public:
    void Start(FSoftObjectPath Path)
    {
        if (Path.IsNull())
            Reset();
        else
            Start(TArray<FSoftObjectPath>{MoveTemp(Path)});
    }
    void Start(TArray<FSoftObjectPath> Paths, FName Group = NAME_None)
    {
        Request(MoveTemp(Paths), T::StaticClass(), Group);
    }
    T *Get(int32 Index = 0) const { return static_cast<T *>(At(Index)); }
};
} // namespace QuestAssets

// Only the HUD's stable dependencies live for the entire world. Entering a
// game primes them once, after the art-export command line has been handled.
UCLASS()
class UQuestGameplayAssets : public UWorldSubsystem
{
    GENERATED_BODY()
  public:
    bool Prime();
    virtual void Deinitialize() override;
    QuestAssets::TRequest<UObject> Shared;
    QuestAssets::TRequest<class ULevelSequence> Guides;
};

namespace QuestAssets
{
UObject *StartupObject(UWorld *World, const TCHAR *Path);

template <typename T>
T *Startup(UWorld *World, const TCHAR *Path)
{
    return Cast<T>(StartupObject(World, Path));
}
} // namespace QuestAssets

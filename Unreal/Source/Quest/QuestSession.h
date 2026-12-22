#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"

// The bridge handle and the live game belong exclusively to FOwner.
// Callers only ever see immutable snapshots on Unreal's game thread.
class FQuestSession
{
    class FOwner;
    TUniquePtr<FOwner> Owner;

  public:
    enum class EResult
    {
        Ready,
        Thinking,
        Failed
    };
    FQuestSession();
    FQuestSession(const FQuestSession &) = delete;
    FQuestSession &operator=(const FQuestSession &) = delete;
    ~FQuestSession();
    bool Open();
    void Close();
    bool Send(const FString &Key, uint64 Ms = 0);
    TSharedPtr<FJsonObject> Object(const TCHAR *Key) const
    {
        const TSharedPtr<FJsonObject> *Out = nullptr;
        return Frame->TryGetObjectField(Key, Out) ? *Out : nullptr;
    }
    void BeginStep();
    bool Waiting() const;
    EResult Collect(bool Block);
    TSharedPtr<FJsonObject> Frame;
    FString Text(const TCHAR *Key) const
    {
        return Frame->GetStringField(Key);
    }
    int Number(const TCHAR *Key) const
    {
        return Frame->GetIntegerField(Key);
    }
    bool Flag(const TCHAR *Key) const
    {
        return Frame->GetBoolField(Key);
    }
};

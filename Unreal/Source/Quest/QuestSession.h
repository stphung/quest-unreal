#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"

// Dynamic for the uncooked Mac preview. Rust owns both the session and the
// serialized snapshot. Unreal copies it on the game thread before stepping again.
class FQuestSession
{
    void *Library = nullptr;
    void *Session = nullptr;
    void *(*Start)() = nullptr;
    const char *(*Input)(void *, const char *, uint64) = nullptr;
    void (*Stop)(void *) = nullptr;
    const char *(*Step)(void *) = nullptr;

  public:
    FQuestSession() = default;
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
    bool Advance();
    TSharedPtr<FJsonObject> Frame;
    FString Text(const TCHAR *Key) const { return Frame->GetStringField(Key); }
    int Number(const TCHAR *Key) const { return Frame->GetIntegerField(Key); }
    bool Flag(const TCHAR *Key) const { return Frame->GetBoolField(Key); }
};

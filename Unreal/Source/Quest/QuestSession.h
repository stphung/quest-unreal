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
    void (*Stop)(void *) = nullptr;
    const char *(*Step)(void *) = nullptr;

  public:
    FQuestSession() = default;
    FQuestSession(const FQuestSession &) = delete;
    FQuestSession &operator=(const FQuestSession &) = delete;
    ~FQuestSession();
    bool Open();
    bool Reset();
    bool Advance();
    TSharedPtr<FJsonObject> Frame;
    FString Text(const TCHAR *Key) const { return Frame->GetStringField(Key); }
    int Number(const TCHAR *Key) const { return Frame->GetIntegerField(Key); }
    bool Flag(const TCHAR *Key) const { return Frame->GetBoolField(Key); }
};

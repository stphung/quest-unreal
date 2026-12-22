#include "QuestSession.h"
#include "Serialization/JsonSerializer.h"

bool FQuestSession::Open()
{
    FString File = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() /
                                                     TEXT("Bridge/target/debug/libquest_bridge.dylib"));
    Library = FPlatformProcess::GetDllHandle(*File);
    if (!Library)
        return false;
    Start = reinterpret_cast<decltype(Start)>(FPlatformProcess::GetDllExport(Library, TEXT("quest_start")));
    Stop = reinterpret_cast<decltype(Stop)>(FPlatformProcess::GetDllExport(Library, TEXT("quest_stop")));
    Step = reinterpret_cast<decltype(Step)>(FPlatformProcess::GetDllExport(Library, TEXT("quest_step")));
    return Start && Step && Stop && Reset();
}

bool FQuestSession::Reset()
{
    if (Session)
        Stop(Session);
    Session = Start();
    return Session && Advance();
}

bool FQuestSession::Advance()
{
    const FString Json(UTF8_TO_TCHAR(Step(Session)));
    return FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Frame) && Frame.IsValid();
}

FQuestSession::~FQuestSession()
{
    if (Session)
        Stop(Session);
    if (Library)
        FPlatformProcess::FreeDllHandle(Library);
}

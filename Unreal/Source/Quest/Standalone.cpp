#include "Standalone.h"
#include "Meadow.h"
#include "Dom/JsonObject.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UnrealClient.h"

FString QuestStandalone::Library(const FString &Profile)
{
    // Cargo's names. Unreal's module prefix is empty on a Mac, so it cannot supply them.
#if PLATFORM_WINDOWS
    const TCHAR *File = TEXT("quest_bridge.dll");
#else
    const TCHAR *File = TEXT("libquest_bridge.dylib");
#endif
#if WITH_EDITOR
    return FPaths::ProjectDir() / TEXT("Bridge/target") / Profile / File;
#else
    return FPaths::ProjectDir() / TEXT("Binaries") / FPlatformProcess::GetBinariesSubdirectory() / File;
#endif
}

#if !WITH_EDITOR
namespace
{
#if QUEST_PLAYTEST
const TCHAR *Edition = TEXT("Quest Playtest");
#else
const TCHAR *Edition = TEXT("Quest");
#endif

// Tools/release.py plays with a throwaway folder. Unreal reads the same option.
FString Throwaway()
{
    FString Folder;
    FParse::Value(FCommandLine::Get(), TEXT("UserDir="), Folder);
    return Folder.IsEmpty() ? Folder : FPaths::ConvertRelativePathToFull(Folder);
}

// The report is the check's only answer. A Mac package exits with 0 even after a refusal.
bool Report(const FJsonObject &Result)
{
    const FString Folder = Throwaway();
    if (Folder.IsEmpty() || !FParse::Param(FCommandLine::Get(), TEXT("QuestPackageCheck")))
        return false;
    FString Text;
    FJsonSerializer::Serialize(MakeShared<FJsonObject>(Result), TJsonWriterFactory<>::Create(&Text));
    FFileHelper::SaveStringToFile(Text, *(Folder / TEXT("Package.json")));
    return true;
}

FString SaveFolder()
{
    const FString Chosen = Throwaway();
    if (!Chosen.IsEmpty())
        return Chosen / TEXT("Saved/QuestProfiles");
    // Unreal's own default would file the heroes under Epic's name.
    FPlatformProcess::ApplicationSettingsContext Personal;
    Personal.Location = FPlatformProcess::ApplicationSettingsContext::Context::LocalUser;
    Personal.bIsEpic = false;
    return FPlatformProcess::GetApplicationSettingsDir(Personal) / Edition / TEXT("Saved/QuestProfiles");
}
} // namespace

void QuestStandalone::ChooseSaves()
{
    // QUEST_DIR belongs to the terminal game. Keep pointing the import there,
    // and the save guard with it, before giving the variable to this one.
    auto Given = [](const TCHAR *Name) { return FPlatformMisc::GetEnvironmentVariable(Name).TrimStartAndEnd(); };
    auto Set = [](const TCHAR *Name, const FString &Value) { FPlatformMisc::SetEnvironmentVar(Name, *Value); };
    const FString Home = FPaths::ConvertRelativePathToFull(FPlatformProcess::UserHomeDir()) / TEXT(".quest");
    const FString Terminal = Given(TEXT("QUEST_DIR")).IsEmpty() ? Home : Given(TEXT("QUEST_DIR"));
    const FString Export = Given(TEXT("QUEST_CLI_DIR"));
    Set(TEXT("QUEST_TERMINAL_ROOT"), Terminal);
    Set(TEXT("QUEST_CLI_DIR"), Export.IsEmpty() ? Terminal : Export);
    for (const TCHAR *Name : {TEXT("QUEST_IMPORT_REVIEW"), TEXT("QUEST_IMPORT_SOURCE"), TEXT("QUEST_ACT2"),
                              TEXT("QUEST_PERSONAL_SAVE")})
        Set(Name, FString());
    Set(TEXT("QUEST_DIR"), SaveFolder());
    Set(TEXT("QUEST_UNREAL_SAVE"), TEXT("1"));
    Set(TEXT("QUEST_UNREAL_ROSTER"), TEXT("1"));
}

void QuestStandalone::ApplyQuality()
{
    // The file is a list for play.sh's -ExecCmds, which a player's build ignores.
    FString List;
    if (!FFileHelper::LoadFileToString(List, *(FPaths::ProjectConfigDir() / TEXT("Smooth.txt"))))
        return;
    TArray<FString> Settings;
    List.TrimStartAndEnd().ParseIntoArray(Settings, TEXT(","));
    for (const FString &Setting : Settings)
    {
        FString Name, Value;
        if (Setting.TrimStartAndEnd().Split(TEXT(" "), &Name, &Value))
            if (auto *Variable = IConsoleManager::Get().FindConsoleVariable(*Name))
                Variable->Set(*Value, ECVF_SetByGameOverride);
    }
}

void QuestStandalone::Refuse(const FString &Reason)
{
    const FString Text = TEXT("Quest has to close. Your last save was left as it is.\n\n") +
                         (Reason.IsEmpty() ? FString(TEXT("The game stopped without giving a reason.")) : Reason);
    FJsonObject Result;
    Result.SetStringField(TEXT("refused"), Reason);
    // Nobody can close a message box in an automatic check.
    if (!Report(Result) && !FApp::IsUnattended())
        FPlatformMisc::MessageBoxExt(EAppMsgType::Ok, *Text, TEXT("Quest"));
    FPlatformMisc::RequestExitWithStatus(false, 1);
}

// Tools/release.py starts the finished package twice with this and a throwaway
// folder. The first run creates a hero and plays. The second must find that hero.
// Every press goes through the player's own viewport, library and save folder.
void AMeadowHUD::CheckPackage(UQuestViewport &Keys)
{
    enum { Arriving, Naming, Listing, Choosing, Playing, Leaving, Done };
    static const bool Isolated = !Throwaway().IsEmpty();
    // One press at a time, so that each meets the screen it was meant for.
    if (!Isolated || ++PackageFrame % 12)
        return;
    const auto Panel = Run.Object(TEXT("panel"));
    const Trials::View *Lobby = nullptr;
    if (Panel)
        Panel->TryGetObjectField(TEXT("lobby"), Lobby);
    auto Shoot = [&](const TCHAR *Name) {
        FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Package-%s.png"), Name), false, false);
    };
    auto Note = [&](const TCHAR *Moment) {
        const auto Seen = MakeShared<FJsonObject>();
        for (const TCHAR *Field : {TEXT("hero"), TEXT("level"), TEXT("xp"), TEXT("zoneId"), TEXT("place")})
            if (const auto Value = Run.Frame->TryGetField(Field))
                Seen->SetField(Field, Value);
        PackageReport->SetObjectField(Moment, Seen);
    };
    if (!PackageReport)
        PackageReport = MakeShared<FJsonObject>();
    const double Now = FPlatformTime::Seconds();
    switch (PackageStep)
    {
    // A screenshot shows the end of its frame. Press the next key after it, not with it.
    case Arriving:
        if (!Lobby)
            return;
        PackageStep = (*Lobby)->GetStringField(TEXT("page")) == TEXT("create") ? Naming : Listing;
        PackageReport->SetBoolField(TEXT("created"), PackageStep == Naming);
        if (PackageStep == Naming)
            Shoot(TEXT("Create"));
        return;
    case Naming:
        for (const TCHAR Letter : FString(TEXT("Rowan")))
            Keys.TryKey(FKey(*FString::Chr(FChar::ToUpper(Letter))), Letter);
        Keys.TryKey(EKeys::Enter, 0);
        PackageStep = Listing;
        return;
    case Listing:
        if (!Lobby || (*Lobby)->GetStringField(TEXT("page")) != TEXT("heroes"))
            return;
        Shoot(TEXT("Heroes"));
        PackageReport->SetNumberField(TEXT("heroes"), (*Lobby)->GetArrayField(TEXT("heroes")).Num());
        PackageStep = Choosing;
        return;
    case Choosing:
        if (Lobby)
        {
            Keys.TryKey(EKeys::Enter, 0);
            return;
        }
        Note(TEXT("start"));
        PackageStep = Playing;
        PackageAt = Now;
        return;
    case Playing:
        // An award can open a panel by itself. Close it, as a player would.
        if (Panel)
            Keys.TryKey(EKeys::Enter, 0);
        else if (Now - PackageAt > 20.)
        {
            Shoot(TEXT("Field"));
            PackageStep = Leaving;
        }
        return;
    case Leaving:
        if (!Lobby)
        {
            // Escape leaves the field. A run in progress asks first.
            Note(TEXT("finish"));
            Keys.TryKey(Panel ? EKeys::Enter : EKeys::Escape, 0);
            return;
        }
        PackageStep = Done;
        Report(*PackageReport);
        PlayerOwner->ConsoleCommand(TEXT("quit"));
        return;
    default:
        return;
    }
}
#endif

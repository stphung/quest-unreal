#include "Preferences.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "GenericPlatform/GenericApplication.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/SoundWaveProcedural.h"
#include "UnrealClient.h"
#include "UnrealEngine.h"

namespace QuestPreferences
{
namespace
{
const TCHAR *Section = TEXT("Quest.Preferences"), *Memory = TEXT("Quest.Memory");
constexpr int Version = 1;
const FName Owner(TEXT("QuestGraphics"));
enum EQuality
{
    Performance,
    Smooth,
    Native,
    Custom
};

struct FStore
{
    TMap<FName, int> Values;
    TMap<FKey, FKey> Keys; // Only the keys that moved, from the one pressed to its meaning.
    TMap<FString, FString> Applied;
    // A launch can ask for a quality without changing the player's choice.
    TOptional<int> ThisLaunch;
    // The window before the trial, and when the trial runs out.
    TMap<FName, int> Before;
    double TrialEnd = 0.;
    bool Saves = false, Front = true;
    TMap<FString, TArray<FString>> Memories;
};
FStore &Store()
{
    static FStore Only;
    return Only;
}

// One number holds a window size, like every other value.
int Pack(int Width, int Height)
{
    return Width * 10000 + Height;
}
FIntPoint Unpack(int Size)
{
    return {Size / 10000, Size % 10000};
}

TArray<TPair<int, FString>> WindowSizes()
{
    FDisplayMetrics Display;
    FDisplayMetrics::RebuildDisplayMetrics(Display);
    TArray<TPair<int, FString>> Fits;
    for (const FIntPoint Size : {FIntPoint(1280, 720), FIntPoint(1280, 800), FIntPoint(1440, 810), FIntPoint(1600, 900),
                                 FIntPoint(1920, 1080), FIntPoint(2560, 1440), FIntPoint(3840, 2160)})
        if (Fits.IsEmpty() || (Size.X <= Display.PrimaryDisplayWidth && Size.Y <= Display.PrimaryDisplayHeight))
            Fits.Add({Pack(Size.X, Size.Y), FString::Printf(TEXT("%d × %d"), Size.X, Size.Y)});
    return Fits;
}

FOption Pick(FName Name, EPage Page, const TCHAR *Label, int Default, TArray<TPair<int, FString>> Choices,
             const TCHAR *Help)
{
    FOption O{Name, Page, EKind::Choice, Label, Help, Default};
    O.Choices = MoveTemp(Choices);
    return O;
}
FOption Slide(FName Name, EPage Page, const TCHAR *Label, int Default, int Low, int High, const TCHAR *Help)
{
    FOption O{Name, Page, EKind::Level, Label, Help, Default};
    O.Low = Low;
    O.High = High;
    return O;
}

using FRecipe = TArray<TPair<FString, FString>>;
// The launcher's own list of console variables, so that the game, the tools
// and the documentation all mean the same thing by one name.
FRecipe Recipe(const TCHAR *File)
{
    FString Text;
    FFileHelper::LoadFileToString(Text, *(FPaths::ProjectConfigDir() / File));
    TArray<FString> Lines;
    Text.TrimStartAndEnd().ParseIntoArray(Lines, TEXT(","));
    FRecipe List;
    for (const FString &Line : Lines)
    {
        FString Name, To;
        if (Line.TrimStartAndEnd().Split(TEXT(" "), &Name, &To))
            List.Add({Name, To});
    }
    return List;
}

// The engine's name for each detail.
namespace Cvar
{
const TCHAR *Resolution = TEXT("r.ScreenPercentage"), *Smoothing = TEXT("r.AntiAliasingMethod"),
            *Probes = TEXT("r.Lumen.ScreenProbeGather.DownsampleFactor"),
            *Rays = TEXT("r.Lumen.ScreenProbeGather.TracingOctahedronResolution"),
            *GI = TEXT("r.DynamicGlobalIlluminationMethod"), *Hardware = TEXT("r.Lumen.HardwareRayTracing"),
            *Lamps = TEXT("r.MegaLights.EnableForProject"), *Virtual = TEXT("r.Shadow.Virtual.Enable"),
            *Shadows = TEXT("r.Shadow.MaxCSMResolution"), *Mirrors = TEXT("r.ReflectionMethod"),
            *Lens = TEXT("r.DepthOfFieldQuality"), *Edges = TEXT("r.Tonemapper.Sharpen");
}

bool IsDetail(FName Name)
{
    return Find(Name).Page == EPage::Graphics && Name != Option::Quality;
}

double Read(const TCHAR *Variable)
{
    const auto *Found = IConsoleManager::Get().FindConsoleVariable(Variable);
    return Found ? Found->GetFloat() : 0.;
}
// Keep the original saved values of Low/High and Off/Screen. Unreal numbers
// the two reflection methods in the opposite order to the menu.
enum { LowGI = 0, HighGI = 1, CinematicGI = 2, NoGI = 3 };
enum { NoMirrors = 0, ScreenMirrors = 1, LumenMirrors = 2 };

int Measure(FName Name)
{
    if (Name == Option::Resolution)
        return Read(Cvar::Resolution) > 0. ? FMath::RoundToInt(Read(Cvar::Resolution)) : 100;
    if (Name == Option::Smoothing)
        return FMath::RoundToInt(Read(Cvar::Smoothing));
    if (Name == Option::Lighting)
        return !Read(Cvar::GI) ? NoGI : Read(Cvar::Probes) <= 8 ? CinematicGI : Read(Cvar::Probes) < 32 ? HighGI : LowGI;
    if (Name == Option::Hardware)
        return Read(Cvar::Hardware) != 0.;
    if (Name == Option::Lamps)
        return Read(Cvar::Lamps) != 0.;
    if (Name == Option::Shadows)
        return Read(Cvar::Virtual) ? 2 : Read(Cvar::Shadows) > 1024.;
    if (Name == Option::Reflections)
    {
        const int Method = FMath::RoundToInt(Read(Cvar::Mirrors));
        return Method == EReflectionMethod::Lumen ? LumenMirrors :
               Method == EReflectionMethod::ScreenSpace ? ScreenMirrors : NoMirrors;
    }
    if (Name == Option::Focus)
        return Read(Cvar::Lens) > 0.;
    return FMath::RoundToInt(Read(Cvar::Edges) * 100.);
}

void ApplyGraphics()
{
    FStore &S = Store();
    const int Quality = Value(Option::Quality);
    TMap<FString, FString> Next;
    auto Follow = [&](const TCHAR *File) {
        for (const auto &Line : Recipe(File))
            Next.Add(Line.Key, Line.Value);
    };
    if (Quality == Smooth || Quality == Performance)
        Follow(Quality == Smooth ? TEXT("Smooth.txt") : TEXT("Performance.txt"));
    else
    {
        // Native and Custom use the same controls. Native gets the menu defaults.
        auto Get = [&](FName Name) { return Quality == Custom ? S.Values[Name] : Find(Name).Default; };
        auto Put = [&](const TCHAR *Name, int To) { Next.Add(Name, FString::FromInt(To)); };
        const int Percent = Get(Option::Resolution);
        if (Percent < 100)
            Follow(TEXT("Smooth.txt"));
        Put(Cvar::Resolution, Percent);
        Put(Cvar::Smoothing, Get(Option::Smoothing));
        const int Light = Get(Option::Lighting);
        Put(Cvar::GI, Light == NoGI ? EDynamicGlobalIlluminationMethod::None : EDynamicGlobalIlluminationMethod::Lumen);
        Put(TEXT("r.Lumen.DiffuseIndirect.Allow"), Light != NoGI);
        Put(Cvar::Probes, Light == CinematicGI ? 8 : Light == HighGI ? 16 : 32);
        Put(Cvar::Rays, Light == CinematicGI ? 16 : Light == HighGI ? 8 : 4);
        Put(Cvar::Hardware, Get(Option::Hardware));
        Put(TEXT("r.MegaLights.HardwareRayTracing"), Get(Option::Hardware));
        Put(Cvar::Lamps, Get(Option::Lamps));
        Put(Cvar::Virtual, Get(Option::Shadows) == 2);
        Put(Cvar::Shadows, Get(Option::Shadows) ? 2048 : 1024);
        const int Mirrors = Get(Option::Reflections);
        Put(TEXT("r.Lumen.Reflections.Allow"), Mirrors == LumenMirrors);
        Put(Cvar::Mirrors, Mirrors == LumenMirrors ? EReflectionMethod::Lumen :
                           Mirrors == ScreenMirrors ? EReflectionMethod::ScreenSpace : EReflectionMethod::None);
        Put(Cvar::Lens, Get(Option::Focus) ? 2 : 0);
        Next.Add(Cvar::Edges, FString::SanitizeFloat(Get(Option::Sharpness) * .01));
    }
    // Changing a ray or shadow method rebuilds render state. Leave unchanged
    // variables alone when dragging a slider or switching into Custom.
    auto &Manager = IConsoleManager::Get();
    for (const auto &[Name, Was] : S.Applied)
        if (!Next.Contains(Name))
            if (auto *Found = Manager.FindConsoleVariable(*Name))
                Found->Unset(ECVF_SetByGameOverride, Owner);
    for (const auto &[Name, To] : Next)
        if (S.Applied.FindRef(Name) != To)
            if (auto *Found = Manager.FindConsoleVariable(*Name))
                Found->Set(*To, ECVF_SetByGameOverride, Owner);
    S.Applied = MoveTemp(Next);
}

void ApplyFrames()
{
    const FStore &S = Store();
    int Limit = S.Values[Option::Frames];
    if (const int Away = S.Values[Option::Away]; !S.Front && Away)
        Limit = Limit ? FMath::Min(Limit, Away) : Away;
    // The engine also reads this when it starts, before any of the game's code.
    GEngine->GetGameUserSettings()->SetFrameRateLimit(S.Values[Option::Frames]);
    GEngine->SetMaxFPS(Limit);
}

void ApplyWindow()
{
    const FStore &S = Store();
    auto *Engine = GEngine->GetGameUserSettings();
    const bool Full = S.Values[Option::Window] != 0;
    Engine->SetFullscreenMode(Full ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed);
    Engine->SetScreenResolution(Full ? Engine->GetDesktopResolution() : Unpack(S.Values[Option::Size]));
    Engine->ApplyResolutionSettings(false);
    Engine->ConfirmVideoMode();
}

void ApplySync()
{
    auto *Engine = GEngine->GetGameUserSettings();
    const bool On = Store().Values[Option::Sync] != 0;
    Engine->SetVSyncEnabled(On);
    if (auto *Variable = IConsoleManager::Get().FindConsoleVariable(TEXT("r.VSync")))
        Variable->Set(On ? 1 : 0, ECVF_SetByGameSetting);
}

void Apply(FName Name)
{
    const FStore &S = Store();
    if (Name == Option::Quality || IsDetail(Name))
        ApplyGraphics();
    else if (Name == Option::Frames || Name == Option::Away)
        ApplyFrames();
    else if (Name == Option::Sync)
        ApplySync();
    else if (Name == Option::Window || Name == Option::Size)
        ApplyWindow();
    else if (Name == Option::Brightness)
        GEngine->DisplayGamma = 2.2f * S.Values[Name] * .01f;
    else if (Name == Option::Hush)
        FApp::SetUnfocusedVolumeMultiplier(S.Values[Name] ? 0.f : 1.f);
}

void Save()
{
    const FStore &S = Store();
    if (!S.Saves)
        return;
    GConfig->SetInt(Section, TEXT("Version"), Version, GGameUserSettingsIni);
    for (const auto &[Name, Kept] : S.Values)
        if (S.TrialEnd == 0. || !S.Before.Contains(Name))
            GConfig->SetInt(Section, *Name.ToString(), Kept, GGameUserSettingsIni);
    TArray<FString> Moved;
    for (const auto &[Pressed, Action] : S.Keys)
        Moved.Add(Pressed.ToString() + TEXT(":") + Action.ToString());
    Moved.Sort();
    GConfig->SetString(Section, *Option::Keys.ToString(), *FString::Join(Moved, TEXT(",")), GGameUserSettingsIni);
    GEngine->GetGameUserSettings()->SaveSettings();
    GConfig->Flush(false, GGameUserSettingsIni);
}

bool Allowed(const FOption &O, int To)
{
    if (O.Kind == EKind::Level)
        return To >= O.Low && To <= O.High;
    return O.Choices.ContainsByPredicate([To](const auto &Choice) { return Choice.Key == To; });
}

void ReadKeys(const FString &Saved)
{
    TMap<FKey, FKey> Keys;
    TSet<FKey> Actions;
    TArray<FString> Pairs;
    Saved.ParseIntoArray(Pairs, TEXT(","));
    for (const FString &Pair : Pairs)
    {
        FString Pressed, Action;
        if (!Pair.Split(TEXT(":"), &Pressed, &Action))
            return;
        const FKey From(*Pressed), To(*Action);
        if (!From.IsValid() || !To.IsValid() || Keys.Contains(From) || Actions.Contains(To))
            return;
        Keys.Add(From, To);
        Actions.Add(To);
    }
    // An edited file must not leave an action without a key.
    for (const auto &[From, To] : Keys)
        if (!Actions.Contains(From))
            return;
    Store().Keys = Keys;
}
} // namespace

const TArray<FOption> &Options()
{
    static const TArray<FOption> List = [] {
        using namespace Option;
        const TArray<TPair<int, FString>> Switch = {{0, TEXT("Off")}, {1, TEXT("On")}};
        TArray<FOption> L;
        auto Page = EPage::Display;
        L.Add(Pick(Window, Page, TEXT("Window"), 0, {{0, TEXT("Windowed")}, {1, TEXT("Full screen")}},
                   TEXT("Full screen fills the display at its own resolution. Other apps stay one shortcut away.")));
        L.Add(Pick(Size, Page, TEXT("Window size"), Pack(1600, 900), WindowSizes(),
                   TEXT("The size of the game window. Full screen always uses the whole display.")));
        L.Add(Pick(Frames, Page, TEXT("Frame rate limit"), 60,
                   {{30, TEXT("30 fps")}, {60, TEXT("60 fps")}, {120, TEXT("120 fps")}, {0, TEXT("Unlimited")}},
                   TEXT("A lower limit uses less power and keeps the computer cooler and quieter. "
                        "The game plays at the same speed at every setting.")));
        L.Add(Pick(Away, Page, TEXT("Limit in the background"), 30, {{30, TEXT("30 fps")}, {0, TEXT("Same limit")}},
                   TEXT("Saves power while another app is in front. Your hero keeps fighting at full speed.")));
        L.Add(Pick(Sync, Page, TEXT("VSync"), 0, Switch,
                   TEXT("Removes torn frames by waiting for the display. This can add a small delay to your input.")));
        L.Add(Slide(Brightness, Page, TEXT("Brightness"), 100, 70, 130,
                    TEXT("Raise this if dark places are hard to make out. Lower it if they look grey.")));
        L.Add(Pick(Counter, Page, TEXT("Show frame rate"), 0, Switch,
                   TEXT("Shows frames per second in the corner, so you can see what a setting costs.")));

        Page = EPage::Graphics;
        L.Add(Pick(Quality, Page, TEXT("Quality"), Smooth,
                   {{Performance, TEXT("Performance")}, {Smooth, TEXT("Smooth")}, {Native, TEXT("Native")},
                    {Custom, TEXT("Custom")}},
                   TEXT("Native gives the most detail in play and live scenes. Try Smooth for more frames or "
                        "Performance to save power. Changing a detail selects Custom.")));
        L.Add(Slide(Resolution, Page, TEXT("Resolution scale"), 100, 50, 100,
                    TEXT("Changes the resolution of the world. Menus and text stay sharp.")));
        L.Add(Pick(Smoothing, Page, TEXT("Anti-aliasing"), 4,
                   {{0, TEXT("Off")}, {1, TEXT("FXAA")}, {2, TEXT("TAA")}, {4, TEXT("TSR")}},
                   TEXT("TSR keeps fine edges steady in motion. TAA and FXAA cost less.")));
        L.Add(Pick(Lighting, Page, TEXT("Global illumination"), CinematicGI,
                   {{NoGI, TEXT("Off")}, {LowGI, TEXT("Low")}, {HighGI, TEXT("High")}, {CinematicGI, TEXT("Cinematic")}},
                   TEXT("Lumen bounces light and color between surfaces. Cinematic traces the most detail. "
                        "Lower this first if the game runs slowly.")));
        L.Add(Pick(Hardware, Page, TEXT("Hardware ray tracing"), 1, {{0, TEXT("Off")}, {1, TEXT("Auto")}},
                   TEXT("Auto uses hardware rays for Lumen and MegaLights where supported. "
                        "Off lets Unreal use software tracing instead.")));
        L.Add(Pick(Lamps, Page, TEXT("MegaLights"), 1, Switch,
                   TEXT("Traces shadows from many lamps together on supported hardware. "
                        "Turn off to use conventional lighting.")));
        L.Add(Pick(Shadows, Page, TEXT("Shadows"), 2,
                   {{0, TEXT("Low")}, {1, TEXT("High")}, {2, TEXT("Virtual")}},
                   TEXT("Virtual shadow maps preserve fine detail where supported. High and Low use standard shadow maps.")));
        L.Add(Pick(Reflections, Page, TEXT("Reflections"), LumenMirrors,
                   {{NoMirrors, TEXT("Off")}, {ScreenMirrors, TEXT("Screen space")}, {LumenMirrors, TEXT("Lumen")}},
                   TEXT("Lumen can reflect objects outside the view. Screen space only reflects what is on screen.")));
        L.Add(Pick(Focus, Page, TEXT("Depth of field"), 1, Switch,
                   TEXT("Softens the distance, like a camera lens. Turn this off for a clear view into the background.")));
        L.Add(Slide(Sharpness, Page, TEXT("Sharpening"), 55, 0, 100,
                    TEXT("Brings back detail that a low resolution scale softens.")));

        Page = EPage::Audio;
        L.Add(Slide(Master, Page, TEXT("Main volume"), 100, 0, 100, TEXT("The level of everything you hear.")));
        L.Add(Slide(Music, Page, TEXT("Music"), 80, 0, 100, TEXT("Quest has no music yet. It will follow this level.")));
        L.Add(Slide(Effects, Page, TEXT("Sound effects"), 100, 0, 100,
                    TEXT("Quest has no sound effects yet. They will follow this level.")));
        L.Add(Slide(Film, Page, TEXT("Films"), 100, 0, 100, TEXT("The level of the departure film at the end of Act I.")));
        L.Add(Pick(Hush, Page, TEXT("Mute in the background"), 0, Switch,
                   TEXT("Silences the game while another app is in front.")));
        L.Add({Chime, Page, EKind::Action, TEXT("Play a test sound"),
               TEXT("A short chime at the main volume, to check your speakers.")});

        Page = EPage::Controls;
        L.Add(Pick(Buttons, Page, TEXT("Controller buttons"), 0,
                   {{0, TEXT("Automatic")}, {1, TEXT("Xbox")}, {2, TEXT("PlayStation")}},
                   TEXT("The symbols that prompts show. Automatic follows the controller you are using.")));
        L.Add(Pick(Confirm, Page, TEXT("Confirm with"), 0, {{0, TEXT("Bottom button")}, {1, TEXT("Right button")}},
                   TEXT("The other of the two buttons goes back.")));
        L.Add(Slide(Stick, Page, TEXT("Stick dead zone"), 35, 15, 60,
                    TEXT("How far the stick travels before the game reacts. Raise this if the selection moves by itself.")));
        L.Add({Keys, Page, EKind::Action, TEXT("Keyboard shortcuts"),
               TEXT("Every action has a button on the screen. The keyboard is there if you prefer it, "
                    "and you can move each shortcut to another key.")});

        Page = EPage::Comfort;
        L.Add(Pick(Text, Page, TEXT("Small text"), 0, {{0, TEXT("Standard")}, {1, TEXT("Large")}},
                   TEXT("Large raises the size of captions, notes and key names on every screen.")));
        L.Add(Pick(Still, Page, TEXT("Reduce motion"), 0, Switch,
                   TEXT("Stops drifting sparks, pulsing highlights and movement behind the menus, and calms "
                        "cloaks. Combat and travel stay animated.")));
        L.Add(Pick(Numbers, Page, TEXT("Combat numbers"), 1, Switch,
                   TEXT("Shows damage, healing and experience over the fight.")));
        return L;
    }();
    return List;
}

const FOption &Find(FName Name)
{
    const FOption *Found = Options().FindByPredicate([Name](const FOption &O) { return O.Name == Name; });
    check(Found);
    return *Found;
}

void Start()
{
    FStore &S = Store();
    IConsoleManager::Get().UnsetAllConsoleVariablesWithTag(Owner, ECVF_SetByGameOverride);
    S = FStore();
    for (const FOption &O : Options())
        if (O.Kind != EKind::Action)
            S.Values.Add(O.Name, O.Default);
    // The launcher marks an ordinary game this way. A packaged game is always
    // one. A test that names a settings file of its own is free to use it.
    FString Named;
    const bool Ordinary = !WITH_EDITOR ||
                          FPlatformMisc::GetEnvironmentVariable(TEXT("QUEST_PERSONAL_SAVE")) == FString(TEXT("1"));
    S.Saves = Ordinary || FParse::Value(FCommandLine::Get(), TEXT("GameUserSettingsINI="), Named);
    FString Preset;
    if (FParse::Value(FCommandLine::Get(), TEXT("QuestQuality="), Preset))
        for (const auto &Choice : Find(Option::Quality).Choices)
            if (Choice.Value.Equals(Preset, ESearchCase::IgnoreCase))
                S.ThisLaunch = Choice.Key;

    if (!S.Saves)
    {
        // Review tools capture at full resolution unless they request a preset.
        if (!S.ThisLaunch && FParse::Param(FCommandLine::Get(), TEXT("QuestReview")))
            S.ThisLaunch = Native;
        ApplyGraphics();
        return;
    }

    int Kept = 0;
    // Earlier versions let the engine write its own defaults to this file.
    // Nobody chose those, so they do not count as the player's settings.
    const bool Chosen = GConfig->GetInt(Section, TEXT("Version"), Kept, GGameUserSettingsIni);
    for (const FOption &O : Options())
        if (int To = 0; O.Kind != EKind::Action &&
                    GConfig->GetInt(Section, *O.Name.ToString(), To, GGameUserSettingsIni) && Allowed(O, To))
            S.Values[O.Name] = To;
    FString Moved;
    if (GConfig->GetString(Section, *Option::Keys.ToString(), Moved, GGameUserSettingsIni))
        ReadKeys(Moved);

    for (const FName Name : {Option::Quality, Option::Frames, Option::Sync, Option::Brightness, Option::Hush})
        Apply(Name);
    // The engine opened its window from its own copy of the last choice.
    if (!Chosen)
    {
        FStore &New = Store();
        if (!Allowed(Find(Option::Size), New.Values[Option::Size]))
            New.Values[Option::Size] = Find(Option::Size).Choices.Last().Key;
        ApplyWindow();
        Save();
    }
}

TArray<FString> Remembered(const FString &Subject)
{
    FStore &S = Store();
    if (const auto *Known = S.Memories.Find(Subject))
        return *Known;
    TArray<FString> Lines;
    FString Kept;
    if (S.Saves && GConfig->GetString(Memory, *Subject, Kept, GGameUserSettingsIni))
        Kept.ParseIntoArray(Lines, TEXT("|"));
    return S.Memories.Add(Subject, Lines);
}
void Remember(const FString &Subject, const FString &Line)
{
    auto Lines = Remembered(Subject);
    Lines.Add(Line.Replace(TEXT("|"), TEXT(" ")));
    Rewrite(Subject, Lines);
}
void Rewrite(const FString &Subject, const TArray<FString> &Lines)
{
    FStore &S = Store();
    S.Memories.Add(Subject, Lines);
    if (!S.Saves)
        return;
    GConfig->SetString(Memory, *Subject, *FString::Join(Lines, TEXT("|")), GGameUserSettingsIni);
    GConfig->Flush(false, GGameUserSettingsIni);
}

int Value(FName Name)
{
    const FStore &S = Store();
    if (Name == Option::Quality && S.ThisLaunch)
        return *S.ThisLaunch;
    if (IsDetail(Name) && Value(Option::Quality) != Custom)
        return Measure(Name);
    const int *Kept = S.Values.Find(Name);
    // Shared artwork also draws before the game starts, and in the editor.
    return Kept ? *Kept : Find(Name).Default;
}

FString Shown(const FOption &O)
{
    if (O.Kind == EKind::Action)
        return {};
    const int Now = Value(O.Name);
    if (O.Kind == EKind::Level)
        return FString::Printf(TEXT("%d%%"), Now);
    if (O.Name == Option::Size && Value(Option::Window))
        return TEXT("Whole display");
    for (const auto &Choice : O.Choices)
        if (Choice.Key == Now)
            return Choice.Value;
    if (O.Name == Option::Size)
        return FString::Printf(TEXT("%d × %d"), Unpack(Now).X, Unpack(Now).Y);
    return FString::FromInt(Now);
}

bool Offered(FName Name)
{
    return Name != Option::Size || !Value(Option::Window);
}

void Change(FName Name, int To)
{
    FStore &S = Store();
    const FOption &O = Find(Name);
    if (O.Kind == EKind::Action || !Allowed(O, To) || !Offered(Name) || Value(Name) == To)
        return;
    if (Name == Option::Quality)
    {
        // Custom begins as an exact copy of what is on the screen.
        if (To == Custom)
            for (const FOption &Detail : Options())
                if (IsDetail(Detail.Name))
                    S.Values[Detail.Name] = Value(Detail.Name);
        S.ThisLaunch.Reset();
    }
    else if (IsDetail(Name) && Value(Option::Quality) != Custom)
        Change(Option::Quality, Custom);
    if (Name == Option::Window || Name == Option::Size)
    {
        if (S.TrialEnd == 0.)
            S.Before = {{Option::Window, S.Values[Option::Window]}, {Option::Size, S.Values[Option::Size]}};
        S.TrialEnd = FPlatformTime::Seconds() + WindowTrial;
    }
    S.Values[Name] = To;
    Apply(Name);
    Save();
}

bool Nudge(FName Name, int By)
{
    const FOption &O = Find(Name);
    if (O.Kind == EKind::Action || !Offered(Name))
        return false;
    const int Was = Value(Name);
    if (O.Kind == EKind::Level)
    {
        // A preset can sit between two steps. The next press lands on one.
        const int Step = By > 0 ? FMath::FloorToInt(double(Was) / O.Step) + 1 : FMath::CeilToInt(double(Was) / O.Step) - 1;
        Change(Name, FMath::Clamp(Step * O.Step, O.Low, O.High));
    }
    else
    {
        const int At = O.Choices.IndexOfByPredicate([Was](const auto &Choice) { return Choice.Key == Was; });
        const int Count = O.Choices.Num();
        Change(Name, O.Choices[At == INDEX_NONE ? 0 : (At + By + Count) % Count].Key);
    }
    return Value(Name) != Was;
}

void Reset(EPage Page)
{
    for (const FOption &O : Options())
        if (O.Page == Page && !IsDetail(O.Name) && O.Kind != EKind::Action)
            Change(O.Name, O.Default);
}

void ResetKeys()
{
    Store().Keys.Reset();
    Save();
}

double TrialLeft()
{
    const double End = Store().TrialEnd;
    return End == 0. ? 0. : FMath::Max(0., End - FPlatformTime::Seconds());
}

void KeepWindow()
{
    FStore &S = Store();
    S.TrialEnd = 0.;
    S.Before.Reset();
    Save();
}

void RestoreWindow()
{
    FStore &S = Store();
    if (S.TrialEnd == 0.)
        return;
    for (const auto &[Name, Was] : S.Before)
        S.Values[Name] = Was;
    S.TrialEnd = 0.;
    S.Before.Reset();
    ApplyWindow();
    Save();
}

void Tick()
{
    FStore &S = Store();
    if (S.TrialEnd > 0. && FPlatformTime::Seconds() >= S.TrialEnd)
        RestoreWindow();
    if (!S.Saves)
        return;
    if (const bool Front = FApp::HasFocus(); Front != S.Front)
    {
        S.Front = Front;
        ApplyFrames();
    }
    // Alt+Enter and F11 belong to the engine. Keep what the player chose there.
    const bool Full = GSystemResolution.WindowMode != EWindowMode::Windowed;
    if (S.TrialEnd == 0. && Full != (S.Values[Option::Window] != 0))
    {
        S.Values[Option::Window] = Full;
        Save();
    }
}

float Volume(ESound Kind)
{
    const FName Name = Kind == ESound::Music ? Option::Music : Kind == ESound::Effects ? Option::Effects : Option::Film;
    // Loudness is heard in ratios, so equal steps of the slider need a curve.
    return FMath::Square(Value(Option::Master) * .01f) * FMath::Square(Value(Name) * .01f);
}

void PlayChime(UWorld *World, FName For)
{
    if (!World || !World->AllowAudioPlayback())
        return;
    const float Level = FMath::Square(Value(Option::Master) * .01f) *
                        (For == Option::Master || For == Option::Chime ? 1.f : FMath::Square(Value(For) * .01f));
    // A struck bell: a few partials that ring on for different times.
    struct FPartial
    {
        double Pitch, Strength, Decay;
    };
    constexpr FPartial Partials[] = {{1., .46, 4.6}, {2.004, .24, 6.5}, {3.01, .12, 9.}, {4.17, .07, 13.}};
    constexpr int Rate = 44100, Count = Rate;
    TArray<int16> Wave;
    Wave.SetNumUninitialized(Count);
    for (int I = 0; I < Count; ++I)
    {
        const double T = double(I) / Rate;
        double Sum = 0.;
        for (const auto &[Pitch, Strength, Decay] : Partials)
            Sum += Strength * FMath::Exp(-Decay * T) * FMath::Sin(UE_DOUBLE_TWO_PI * 587.33 * Pitch * T);
        const double Attack = FMath::Min(1., T / .004), Release = FMath::Min(1., (1. - T) / .05);
        Wave[I] = int16(Sum * Attack * Release * 21000.);
    }
    auto *Sound = NewObject<USoundWaveProcedural>();
    Sound->SetSampleRate(Rate);
    Sound->NumChannels = 1;
    Sound->Duration = double(Count) / Rate;
    Sound->bLooping = false;
    Sound->QueueAudio(reinterpret_cast<const uint8 *>(Wave.GetData()), Wave.Num() * sizeof(int16));
    UGameplayStatics::PlaySound2D(World, Sound, Level);
}

double SmallestText()
{
    return Value(Option::Text) ? 19. : 15.;
}
bool ReducedMotion()
{
    return Value(Option::Still) != 0;
}

FKey Meaning(FKey Pressed)
{
    const FKey *Action = Store().Keys.Find(Pressed);
    return Action ? *Action : Pressed;
}
FKey KeyFor(FKey Action)
{
    const FKey *Pressed = Store().Keys.FindKey(Action);
    return Pressed ? *Pressed : Action;
}
FString Named(FKey Key)
{
    static const TMap<FKey, FString> Short = {
        {EKeys::Escape, TEXT("Esc")}, {EKeys::SpaceBar, TEXT("Space")}, {EKeys::BackSpace, TEXT("Backspace")},
        {EKeys::Left, TEXT("←")},     {EKeys::Right, TEXT("→")},        {EKeys::Up, TEXT("↑")},
        {EKeys::Down, TEXT("↓")}};
    if (const FString *Found = Short.Find(Key))
        return *Found;
    return Key.GetDisplayName(false).ToString();
}
void Swap(FKey Action, FKey Pressed)
{
    auto &Keys = Store().Keys;
    const FKey Was = KeyFor(Action), Other = Meaning(Pressed);
    Keys.Add(Pressed, Action);
    Keys.Add(Was, Other);
    for (auto It = Keys.CreateIterator(); It; ++It)
        if (It->Key == It->Value)
            It.RemoveCurrent();
    Save();
}
bool StandardKeys()
{
    return Store().Keys.IsEmpty();
}
} // namespace QuestPreferences

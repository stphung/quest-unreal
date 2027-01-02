#include "Preferences.h"
#include "Engine/Engine.h"
#include "DynamicResolutionState.h"
#include "Engine/GameEngine.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "RenderUtils.h"
#include "Scalability.h"
#include "GenericPlatform/GenericApplication.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopedCVar.h"
#include "RHIStats.h"
#include "QuestUserSettings.h"
#include "QuestXeSS.h"
#include "QuestXeFG.h"
#include "Sound/SoundWaveProcedural.h"
#include "UnrealEngine.h"

namespace QuestPreferences
{
namespace
{
const TCHAR *Section = TEXT("Quest.Preferences"), *Memory = TEXT("Quest.Memory");
constexpr int Version = 3;
const FName Owner(TEXT("QuestGraphics"));
enum EQuality
{
    Performance,
    Smooth,
    Native, // Preserve the old full-quality capture recipe and saved ID.
    Custom,
    High,
    Ultra
};

struct FStore
{
    // Detail values belong to the remembered mix, even while a named preset is active.
    TMap<FName, int> Values;
    bool HasCustom = false, FirstCheck = false, SpatialActive = false, GenerationPaused = false;
    bool XeSSFailed = false;
    int XeSSActive = INDEX_NONE, XeSSWait = 0;
    uint64 XeSSFrames = 0;
    int Recommendation = Smooth, BudgetFPS = 0;
    TMap<FKey, FKey> Keys; // Only the keys that moved, from the one pressed to its meaning.
    TMap<FString, FString> Applied;
    // A launch can ask for a quality without changing the player's choice.
    TOptional<int> ThisLaunch, Preview;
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

// Unreal's own settings hold these. Quest keeps no second copy.
bool IsUnreals(FName Name)
{
    using namespace Option;
    return Name == Window || Name == Size || Name == Frames || Name == Away || Name == Sync ||
           Name == HDR || Name == Peak || Name == White;
}
int Ask(FName Name)
{
    const auto &Unreal = UQuestUserSettings::Get();
    if (Name == Option::HDR)
        return Unreal.IsHDREnabled();
    if (Name == Option::Peak)
        return Unreal.GetMaximumHDRDisplayNits();
    if (Name == Option::White)
        return FMath::RoundToInt(Unreal.GetHDRPaperWhiteNits());
    if (Name == Option::Window)
        return Unreal.IsFullScreen();
    if (Name == Option::Size)
        return Pack(Unreal.GetWindowSize().X, Unreal.GetWindowSize().Y);
    if (Name == Option::Frames)
        return FMath::RoundToInt(Unreal.GetFrameRateLimit());
    return Name == Option::Away ? Unreal.BackgroundFrameLimit : Unreal.IsVSyncEnabled();
}
void Tell(FName Name, int To)
{
    auto &Unreal = UQuestUserSettings::Get();
    if (Name == Option::HDR)
        Unreal.PreviewHDR(To != 0);
    else if (Name == Option::Peak)
    {
        Unreal.SetHDRCalibrationUsed(true);
        Unreal.SetMaximumHDRDisplayNits(To);
    }
    else if (Name == Option::White)
        Unreal.SetHDRPaperWhiteNits(float(To));
    else if (Name == Option::Window)
        Unreal.Preview(To != 0, Unreal.GetWindowSize());
    else if (Name == Option::Size)
        Unreal.Preview(false, Unpack(To));
    else
    {
        if (Name == Option::Frames)
            Unreal.SetFrameRateLimit(To);
        else if (Name == Option::Away)
            Unreal.BackgroundFrameLimit = To;
        else
            Unreal.SetVSyncEnabled(To != 0);
        Unreal.ApplyNonResolutionSettings();
    }
#if PLATFORM_WINDOWS
    // Changing the stored nits alone doesn't wake the engine's HDR setting
    // sink. Reapply the current selection so the scene and UI follow it.
    if ((Name == Option::White || Name == Option::Peak) && Unreal.IsHDREnabled())
        Unreal.SetHDREnabled(true);
#endif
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
const TCHAR *MetalAvailable = TEXT("Quest.MetalFX.Available"), *MetalEnabled = TEXT("Quest.MetalFX");
const TCHAR *FrameAvailable = TEXT("Quest.MetalFX.FrameAvailable"), *Generate = TEXT("Quest.MetalFX.Generate"),
            *Generated = TEXT("Quest.MetalFX.GeneratedFPS");
const TCHAR *SpatialAvailable = TEXT("Quest.MetalFX.SpatialAvailable");
const TCHAR *XeSSAvailable = TEXT("r.XeSS.Supported"), *XeSSEnabled = TEXT("r.XeSS.Enabled"),
            *XeSSMode = TEXT("r.XeSS.Quality"), *XeSSScale = TEXT("r.XeSS.OptimalScreenPercentage");
const TCHAR *Upscaler = TEXT("r.TemporalAA.Upscaler"), *Dynamic = TEXT("r.DynamicRes.OperationMode");
const TCHAR *Resolution = TEXT("r.ScreenPercentage"), *Smoothing = TEXT("r.AntiAliasingMethod"),
            *Probes = TEXT("r.Lumen.ScreenProbeGather.DownsampleFactor"),
            *Rays = TEXT("r.Lumen.ScreenProbeGather.TracingOctahedronResolution"),
            *GI = TEXT("r.DynamicGlobalIlluminationMethod"), *Hardware = TEXT("r.Lumen.HardwareRayTracing"),
            *LampRays = TEXT("r.MegaLights.HardwareRayTracing"), *Tracing = TEXT("r.RayTracing.Enable"),
            *Lamps = TEXT("r.MegaLights.EnableForProject"), *Virtual = TEXT("r.Shadow.Virtual.Enable"),
            *Shadows = TEXT("r.Shadow.MaxCSMResolution"), *Mirrors = TEXT("r.ReflectionMethod"),
            *Lens = TEXT("r.DepthOfFieldQuality"), *Edges = TEXT("r.Tonemapper.Sharpen");
}

bool IsDetail(FName Name)
{
    return Name == Option::Lamps ||
           (Find(Name).Page == EPage::Graphics && Name != Option::Quality && Find(Name).Kind != EKind::Action);
}

double Read(const TCHAR *Variable)
{
    // Only the static Cvar names above are passed here. Read the live values,
    // but avoid a console registry lookup for every button on every frame.
    static TMap<FName, IConsoleVariable *> Variables;
    auto *&Found = Variables.FindOrAdd(FName(Variable));
    if (!Found)
        Found = IConsoleManager::Get().FindConsoleVariable(Variable);
    return Found ? Found->GetFloat() : 0.;
}
// Keep the original saved values of Low/High and Off/Screen. Unreal numbers
// the two reflection methods in the opposite order to the menu.
enum { LowGI = 0, HighGI = 1, CinematicGI = 2, NoGI = 3 };
enum { NoMirrors = 0, ScreenMirrors = 1, LumenMirrors = 2 };
// Game-view extensions replace TSR while keeping a valid Unreal fallback.
constexpr int MetalFX = 5, MetalSpatial = 6, XeSS = 7;

// The adapter registers only after creating an SDK context, querying
// optimal ratios and installing the game-view extension.
float XeSSPercent(int Mode)
{
    if (!PLATFORM_WINDOWS || Store().XeSSFailed || !GDynamicRHI ||
        RHIGetInterfaceType() != ERHIInterfaceType::D3D12 || !Read(Cvar::XeSSAvailable))
        return 0.f;
    if (const auto *Provider = FQuestXeSS::Find())
        return Provider->ScreenPercentage(Mode);
    return 0.f;
}

int XeSSChoice()
{
    const auto *Choice = Store().Values.Find(Option::XeSSMode);
    if (Choice && XeSSPercent(*Choice))
        return *Choice;
    if (XeSSPercent(3))
        return 3;
    for (int Mode = 0; Mode <= 6; ++Mode)
        if (XeSSPercent(Mode))
            return Mode;
    return INDEX_NONE;
}

int Measure(FName Name)
{
    if (Name == Option::Resolution)
    {
        const double Percent = Read(Cvar::Resolution);
        return Percent > 0. ? FMath::RoundToInt(Percent) : 100;
    }
    if (Name == Option::XeSSMode)
        return 3;
    if (Name == Option::Target || Name == Option::Generation)
        return 0; // Presets use fixed resolution and real frames only.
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
    return FMath::RoundToInt(Read(Cvar::Edges) * 100.);
}

void ApplyGraphics();

// UE 5.9 leaks memory for as long as it traces rays on a Mac (#427, #435), so
// players there can't use them. A development build can. There, Quest.PlayerRays 1
// shows what a player on a Mac gets.
bool RaysBlocked()
{
#if UE_BUILD_SHIPPING
    return PLATFORM_MAC;
#else
    static TAutoConsoleVariable<int32> PlayerRays(
        TEXT("Quest.PlayerRays"), 0, TEXT("1 turns ray tracing off, as it is for players on a Mac."),
        FConsoleVariableDelegate::CreateLambda([](IConsoleVariable *) { ApplyGraphics(); }));
    return PlayerRays.GetValueOnGameThread() != 0;
#endif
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
        auto Get = [&](FName Name) {
            if (Quality == Custom)
                return S.Values[Name];
            if (Name == Option::Lamps)
                return 1;
            if (Name == Option::Reflections && Quality == High)
                return int(ScreenMirrors);
            return Find(Name).Default;
        };
        auto Put = [&](const TCHAR *Name, int To) { Next.Add(Name, FString::FromInt(To)); };
        const int Method = Get(Option::Smoothing);
        const int Mode = Method == XeSS ? XeSSChoice() : INDEX_NONE;
        const float Scale = Method == XeSS ? XeSSPercent(Mode) : 0.f;
        const int Percent = Get(Option::Resolution);
        if ((Scale ? Scale : Percent) < 100)
            Follow(TEXT("Smooth.txt"));
        Put(Cvar::Resolution, Percent);
        if (Scale)
        {
            // The SDK selects the input size. Leave the manual scale and
            // dynamic target in the saved mix for when the player switches back.
            Next.Add(Cvar::Resolution, FString::SanitizeFloat(Scale));
            Put(Cvar::Smoothing, 4);
            Put(Cvar::Upscaler, 1);
            Put(Cvar::XeSSMode, Mode);
            Put(Cvar::XeSSEnabled, 1);
        }
        else if (Method == MetalSpatial && Supported(Option::Smoothing, Method))
        {
            // TAA smooths the small image. Only MetalFX enlarges it.
            Put(Cvar::Smoothing, 2);
            Put(TEXT("r.TemporalAA.Upsampling"), 0);
            Put(Cvar::MetalEnabled, 2);
        }
        else
        {
            Put(Cvar::Smoothing, Method == MetalFX || Method == MetalSpatial || Method == XeSS ? 4 : Method);
            if (Method == MetalFX && Supported(Option::Smoothing, Method))
                Put(Cvar::MetalEnabled, 1);
        }
        const int Light = Get(Option::Lighting);
        Put(Cvar::GI, Light == NoGI ? EDynamicGlobalIlluminationMethod::None : EDynamicGlobalIlluminationMethod::Lumen);
        Put(TEXT("r.Lumen.DiffuseIndirect.Allow"), Light != NoGI);
        Put(Cvar::Probes, Light == CinematicGI ? 8 : Light == HighGI ? 16 : 32);
        Put(Cvar::Rays, Light == CinematicGI ? 16 : Light == HighGI ? 8 : 4);
        const bool Rays = Get(Option::Hardware) && !RaysBlocked() &&
                          (Quality == Native || Supported(Option::Hardware, 1));
        Put(Cvar::Hardware, Rays);
        Put(Cvar::LampRays, Rays);
        Put(Cvar::Lamps, Get(Option::Lamps) && (Quality == Native || Rays));
        Put(Cvar::Virtual, Get(Option::Shadows) == 2 && (Quality == Native || Supported(Option::Shadows, 2)));
        Put(Cvar::Shadows, Get(Option::Shadows) ? 2048 : 1024);
        const int Mirrors = Get(Option::Reflections);
        Put(TEXT("r.Lumen.Reflections.Allow"), Mirrors == LumenMirrors);
        Put(Cvar::Mirrors, Mirrors == LumenMirrors ? EReflectionMethod::Lumen :
                           Mirrors == ScreenMirrors ? EReflectionMethod::ScreenSpace : EReflectionMethod::None);
        if (Mirrors == NoMirrors)
            Put(TEXT("r.SSR.Quality"), 0);
        Next.Add(Cvar::Edges, FString::SanitizeFloat(Get(Option::Sharpness) * .01));
    }
    if (!Next.Contains(Cvar::XeSSEnabled) && FQuestXeSS::Find())
        Next.Add(Cvar::XeSSEnabled, TEXT("0"));
    // Without an effect that uses rays, Unreal would still build their scene
    // every frame. On a Mac, UE 5.9 also leaks a little memory each time (#427).
    const bool Traced = Next.FindRef(Cvar::Hardware).ToBool() || Next.FindRef(Cvar::LampRays).ToBool();
    Next.Add(Cvar::Tracing, Traced ? TEXT("1") : TEXT("0"));
    Next.Add(Cvar::Lens, Value(Option::Focus) ? TEXT("2") : TEXT("0"));
    // Unreal owns GPU timing, frame history and the screen percentage driver.
    // Keep the fixed scale available as the fallback and as the upper bound.
    const int Target = Value(Option::Target);
    S.BudgetFPS = Target ? RenderTarget() : 0;
    Next.Add(Cvar::Dynamic, TEXT("1"));
    if (Target)
    {
        Next.Add(TEXT("r.DynamicRes.FrameTimeBudget"), FString::SanitizeFloat(1000. / S.BudgetFPS));
        Next.Add(TEXT("r.DynamicRes.MinScreenPercentage"), TEXT("50"));
        Next.Add(TEXT("r.DynamicRes.MaxScreenPercentage"), FString::FromInt(Value(Option::Resolution)));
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
    S.SpatialActive = Next.FindRef(Cvar::MetalEnabled) == TEXT("2");
    const int Active = Next.FindRef(Cvar::XeSSEnabled) == TEXT("1") ? XeSSChoice() : INDEX_NONE;
    if (S.XeSSActive != Active)
    {
        S.XeSSActive = Active;
        S.XeSSWait = 0;
        if (auto *Provider = FQuestXeSS::Find())
            S.XeSSFrames = Provider->Read().Completed;
    }
    S.Applied = MoveTemp(Next);
    auto &Unreal = UQuestUserSettings::Get();
    Unreal.SetDynamicResolutionEnabled(Target != 0);
    GEngine->SetDynamicResolutionUserSetting(Unreal.IsDynamicResolutionEnabled());
}

void Apply(FName Name)
{
    const FStore &S = Store();
    if (Name == Option::Quality || IsDetail(Name) || Name == Option::Focus)
        ApplyGraphics();
    else if (Name == Option::Vision || Name == Option::Strength)
    {
        if (FSlateApplication::IsInitialized())
            if (auto *Renderer = FSlateApplication::Get().GetRenderer())
                Renderer->SetColorVisionDeficiencyType(EColorVisionDeficiency(S.Values[Option::Vision]),
                                                       S.Values[Option::Strength], true, false);
    }
    else if (Name == Option::Brightness)
        GEngine->DisplayGamma = Value(Option::HDR) ? 2.2f : 2.2f * S.Values[Name] * .01f;
    else if (Name == Option::Hush)
        FApp::SetUnfocusedVolumeMultiplier(S.Values[Name] ? 0.f : 1.f);
}

void Save()
{
    const FStore &S = Store();
    if (!UQuestUserSettings::Persists())
        return;
    GConfig->SetInt(Section, TEXT("Version"), Version, GGameUserSettingsIni);
    GConfig->SetBool(Section, TEXT("HasCustom"), S.HasCustom, GGameUserSettingsIni);
    GConfig->SetInt(Section, TEXT("Recommendation"), S.Recommendation, GGameUserSettingsIni);
    for (const auto &[Name, Kept] : S.Values)
        GConfig->SetInt(Section, *Name.ToString(), Kept, GGameUserSettingsIni);
    TArray<FString> Moved;
    for (const auto &[Pressed, Action] : S.Keys)
        Moved.Add(Pressed.ToString() + TEXT(":") + Action.ToString());
    Moved.Sort();
    GConfig->SetString(Section, *Option::Keys.ToString(), *FString::Join(Moved, TEXT(",")), GGameUserSettingsIni);
    UQuestUserSettings::Get().SaveSettings();
    GConfig->Flush(false, GGameUserSettingsIni);
}

bool Allowed(const FOption &O, int To)
{
    if (O.Kind == EKind::Level)
        return To >= O.Low && To <= O.High;
    return O.Choices.ContainsByPredicate([To](const auto &Choice) { return Choice.Key == To; });
}

// The first version of these settings kept its own copy of what Unreal holds now.
void HandOver()
{
    auto Take = [](FName Name) {
        int Was = 0;
        const bool Known = GConfig->GetInt(Section, *Name.ToString(), Was, GGameUserSettingsIni);
        GConfig->RemoveKey(Section, *Name.ToString(), GGameUserSettingsIni);
        return Known && Allowed(Find(Name), Was) ? Was : Find(Name).Default;
    };
    for (const FName Name : {Option::Frames, Option::Away, Option::Sync})
        Tell(Name, Take(Name));
    const int Size = Take(Option::Size);
    UQuestUserSettings::Get().Open(Take(Option::Window) != 0, Unpack(Size));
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
        L.Add(Pick(Window, Page, TEXT("Display mode"), 0, {{0, TEXT("Windowed")}, {1, TEXT("Borderless fullscreen")}},
                   TEXT("Full screen fills the display at its own resolution. Other apps stay one shortcut away.")));
        const auto Sizes = WindowSizes();
        const bool Fits = Sizes.ContainsByPredicate([](const auto &Choice) { return Choice.Key == Pack(1600, 900); });
        L.Add(Pick(Size, Page, TEXT("Window size"), Fits ? Pack(1600, 900) : Sizes.Last().Key, Sizes,
                   TEXT("The size of the game window. Full screen always uses the whole display.")));
        L.Add(Pick(Frames, Page, TEXT("Frame rate limit"), 60,
                   {{30, TEXT("30 fps")}, {60, TEXT("60 fps")}, {120, TEXT("120 fps")},
                    {UQuestUserSettings::MatchDisplay, TEXT("Match display")}, {0, TEXT("Unlimited")}},
                   TEXT("A lower limit uses less power and keeps the computer cooler and quieter. "
                        "The game plays at the same speed at every setting.")));
        L.Add(Pick(Away, Page, TEXT("Background limit"), 30, {{30, TEXT("30 fps")}, {0, TEXT("Same limit")}},
                   TEXT("Saves power while another app is in front. Your hero keeps fighting at full speed.")));
        L.Add(Pick(Sync, Page, TEXT("VSync"), 0, Switch,
                   TEXT("Removes torn frames by waiting for the display. This can add a small delay to your input.")));
        L.Add(Slide(Brightness, Page, TEXT("Brightness"), 100, 70, 130,
                    TEXT("Raise this if dark places are hard to make out. Lower it if they look grey.")));
        L.Add(Pick(Counter, Page, TEXT("Performance"), 0,
                   {{0, TEXT("Off")}, {1, TEXT("FPS")}, {2, TEXT("Detailed")}},
                   TEXT("Detailed adds frame time in milliseconds and the approximate world resolution. Lower frame times feel smoother.")));

        L.Add(Pick(HDR, Page, TEXT("HDR output"), 0, Switch,
                   TEXT("Try brighter highlights on this display. Confirm within 15 seconds. Each launch starts in SDR.")));
        L.Add(Pick(Peak, Page, TEXT("Peak brightness"), 1000,
                   {{400, TEXT("400 nits")}, {600, TEXT("600 nits")}, {1000, TEXT("1000 nits")},
                    {1500, TEXT("1500 nits")}, {2000, TEXT("2000 nits")}},
                   TEXT("Match the peak brightness of your HDR display. Lower it if bright areas lose detail.")));
        L.Add(Pick(White, Page, TEXT("Paper white"), 203,
                   {{100, TEXT("100 nits")}, {150, TEXT("150 nits")}, {203, TEXT("203 nits")}, {250, TEXT("250 nits")}},
                   TEXT("Set the brightness of ordinary white surfaces and text. Leave room for highlights.")));

        Page = EPage::Graphics;
        L.Add(Pick(Quality, Page, TEXT("Graphics preset"), Smooth,
                   {{Performance, TEXT("Low")}, {Smooth, TEXT("Medium")}, {High, TEXT("High")},
                    {Ultra, TEXT("Ultra")}, {Custom, TEXT("Custom")}},
                   TEXT("Choose a preset or adjust any row to start a Custom mix.")));
        L.Add({Option::CheckSystem, Page, EKind::Action, TEXT("Check my system"),
               TEXT("In the field, sample 10 seconds of play before the hardware check. Elsewhere, check hardware only. You decide whether to apply it.")});
        L.Add({Option::Compare, Page, EKind::Action, TEXT("Compare presets"),
               TEXT("Try presets in the current scene and watch frame time. Play continues. Keep a choice or go back without saving.")});
        L.Add(Pick(Resolution, Page, TEXT("World resolution"), 100,
                   {{67, TEXT("67%")}, {83, TEXT("83%")}, {100, TEXT("Native")}},
                   TEXT("Changes the resolution of the world. Menus and text stay sharp.")));
        if (Read(Cvar::FrameAvailable))
            L.Last().Choices.Insert(TPair<int, FString>(50, TEXT("50%")), 0);
#if PLATFORM_WINDOWS
        L.Add(Pick(XeSSMode, Page, TEXT("XeSS quality"), 3,
                   {{0, TEXT("Ultra Performance")}, {1, TEXT("Performance")}, {2, TEXT("Balanced")},
                    {3, TEXT("Quality")}, {4, TEXT("Ultra Quality")}, {5, TEXT("Ultra Quality Plus")},
                    {6, TEXT("Native AA")}},
                   TEXT("Intel XeSS selects a fixed world resolution. Higher quality keeps more detail.")));
#endif
        L.Add(Pick(Smoothing, Page, TEXT("Anti-aliasing"), 4,
                   {{0, TEXT("Off")}, {1, TEXT("FXAA")}, {2, TEXT("TAA")}, {4, TEXT("TSR")}},
                   TEXT("Reconstructs fine details from recent frames. Try TAA if the game slows down.")));
        if (Supported(Smoothing, MetalFX))
            L.Last().Choices.Emplace(MetalFX, TEXT("MetalFX"));
        if (Read(Cvar::SpatialAvailable))
            L.Last().Choices.Emplace(MetalSpatial, TEXT("Spatial"));
        if (XeSSChoice() != INDEX_NONE)
            L.Last().Choices.Emplace(XeSS, TEXT("XeSS"));
        L.Add(Pick(Target, Page, TEXT("Dynamic target"), 0,
                   {{0, TEXT("Off")}, {30, TEXT("30 fps")}, {60, TEXT("60 fps")}, {120, TEXT("120 fps")}},
                   TEXT("Let Unreal lower world resolution in busy scenes. It cannot speed up work on the CPU.")));
#if PLATFORM_MAC
        L.Add(Pick(Generation, Page, TEXT("Frame generation"), 0,
                   {{0, TEXT("Off")}, {1, TEXT("MetalFX 2×")}},
                   TEXT("Adds frames in the field. Uses MetalFX and VSync with Dynamic off. May add input delay or trails.")));
#elif PLATFORM_WINDOWS
        L.Add(Pick(Generation, Page, TEXT("Frame generation"), 0,
                   {{0, TEXT("Off")}, {2, TEXT("XeSS 2×")}},
                   TEXT("XeSS adds frames with Xe Low Latency in the field. Fast motion can leave trails.")));
#endif
        L.Add(Slide(Sharpness, Page, TEXT("Sharpening"), 55, 0, 100,
                    TEXT("Bring out fine detail. Lower this if bright outlines appear around edges.")));
        L.Add(Pick(Lighting, Page, TEXT("Lighting"), CinematicGI,
                   {{NoGI, TEXT("Off")}, {LowGI, TEXT("Low")}, {HighGI, TEXT("Medium")}, {CinematicGI, TEXT("High")}},
                   TEXT("Global illumination adds light that bounces off nearby surfaces. Lower this if busy scenes run slowly.")));
        L.Add(Pick(Hardware, Page, TEXT("Ray tracing"), 1, {{0, TEXT("Off")}, {1, TEXT("Auto")}},
                   TEXT("Auto uses compatible hardware for lighting and reflections. Off keeps software tracing available.")));
        L.Add(Pick(Shadows, Page, TEXT("Shadows"), 2, {{0, TEXT("Low")}, {1, TEXT("Medium")}, {2, TEXT("High")}},
                   TEXT("Higher settings keep fine shadows on leaves and armor. High uses virtual shadow maps.")));
        L.Add(Pick(Reflections, Page, TEXT("Reflections"), LumenMirrors,
                   {{NoMirrors, TEXT("Off")}, {ScreenMirrors, TEXT("Standard")}, {LumenMirrors, TEXT("High")}},
                   TEXT("Standard reflects what is visible on screen. High can reflect objects outside the view, at a higher cost.")));

        Page = EPage::Audio;
        L.Add(Slide(Master, Page, TEXT("Main volume"), 100, 0, 100, TEXT("The level of everything you hear.")));
        L.Add(Slide(Music, Page, TEXT("Music"), 80, 0, 100, TEXT("Music during play. Music in story scenes follows Films.")));
        L.Add(Slide(Effects, Page, TEXT("Sound effects"), 100, 0, 100,
                    TEXT("Sounds during play, including the Journey chime and boss entrances.")));
        L.Add(Slide(Film, Page, TEXT("Films"), 100, 0, 100, TEXT("The level of the scenes for big moments, and of the departure at the end of Act I.")));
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
        L.Add(Pick(Vision, Page, TEXT("Color vision"), 0,
                   {{0, TEXT("Off")}, {1, TEXT("Deutan")}, {2, TEXT("Protan")}, {3, TEXT("Tritan")}},
                   TEXT("Try both red–green filters or the blue–yellow filter. Compare the marks in the sample.")));
        L.Add(Slide(Strength, Page, TEXT("Filter strength"), 6, 1, 10,
                    TEXT("Increase the strength until the marks are easy to distinguish. Choose Off to remove the filter.")));
        L.Last().Step = 1;
        L.Add(Pick(Text, Page, TEXT("Small text size"), 0, {{0, TEXT("Standard")}, {1, TEXT("Large")}},
                   TEXT("Large raises the size of captions, notes and key names on every screen.")));
        L.Add(Pick(Contrast, Page, TEXT("Menu contrast"), 0, {{0, TEXT("Standard")}, {1, TEXT("High")}},
                   TEXT("Darkens menus, brightens labels and draws a stronger outline around the selected row.")));
        L.Add(Pick(Pointer, Page, TEXT("Sword pointer"), 0, {{0, TEXT("Standard")}, {1, TEXT("Large")}},
                   TEXT("Makes the sword easier to find. Its tip stays on the spot you click.")));
        L.Add(Pick(Still, Page, TEXT("Reduce motion"), 0, Switch,
                   TEXT("Calms menu effects and cloth. Story scenes wait for replay in Journey. Combat and travel still move.")));
        L.Add(Pick(Focus, Page, TEXT("Background blur"), 1, Switch,
                   TEXT("Turn off to keep distant scenery clear. This stays the same when you change graphics presets.")));
        L.Add(Pick(Numbers, Page, TEXT("Combat numbers"), 1,
                   {{1, TEXT("All")}, {2, TEXT("Key events")}, {0, TEXT("Off")}},
                   TEXT("Key events shows critical hits, blocks and healing. Off hides floating text. Health bars stay visible.")));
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
#if !UE_BUILD_SHIPPING
    // Register Quest.PlayerRays before launch commands even on Low and Medium.
    RaysBlocked();
#endif
    for (const FOption &O : Options())
        if (O.Kind != EKind::Action && !IsUnreals(O.Name))
            S.Values.Add(O.Name, O.Default);
    S.Values.Add(Option::Lamps, 1);
    FString Preset;
    if (FParse::Value(FCommandLine::Get(), TEXT("QuestQuality="), Preset))
    {
        if (Preset.Equals(TEXT("Native"), ESearchCase::IgnoreCase))
            S.ThisLaunch = Native;
        else if (Preset.Equals(TEXT("Smooth"), ESearchCase::IgnoreCase))
            S.ThisLaunch = Smooth;
        else if (Preset.Equals(TEXT("Performance"), ESearchCase::IgnoreCase))
            S.ThisLaunch = Performance;
        else
            for (const auto &Choice : Find(Option::Quality).Choices)
                if (Choice.Value.Equals(Preset, ESearchCase::IgnoreCase))
                    S.ThisLaunch = Choice.Key;
    }
    // A command line can give the first window its size. From here on the menu does.
    UGameEngine::EnableGameWindowSettingsOverride(false);

    if (!UQuestUserSettings::Persists())
    {
        // Review tools capture at full resolution unless they request a preset.
        if (!S.ThisLaunch && FParse::Param(FCommandLine::Get(), TEXT("QuestReview")))
            S.ThisLaunch = Native;
        UQuestUserSettings::Get().ResetToCurrentSettings();
        ApplyGraphics();
        return;
    }

    int Kept = 0;
    GConfig->GetInt(Section, TEXT("Version"), Kept, GGameUserSettingsIni);
    for (auto &[Name, Saved] : S.Values)
    {
        int To;
        if (!GConfig->GetInt(Section, *Name.ToString(), To, GGameUserSettingsIni))
            continue;
        // A Custom image from an earlier version can fall between the new levels.
        if (Name == Option::Resolution ? To >= 50 && To <= 100 :
            Name == Option::Lamps ? To == 0 || To == 1 :
            (Name == Option::Smoothing && (To == MetalFX || To == MetalSpatial || To == XeSS)) ||
            (Name == Option::Quality && To == Native) || Allowed(Find(Name), To))
            Saved = To;
    }
    int Choice;
    if (GConfig->GetInt(Section, TEXT("Recommendation"), Choice, GGameUserSettingsIni) &&
        (Choice == Performance || Choice == Smooth || Choice == High))
        S.Recommendation = Choice;
    if (!GConfig->GetBool(Section, TEXT("HasCustom"), S.HasCustom, GGameUserSettingsIni))
    {
        // Older files kept the last edits even after switching away from Custom.
        S.HasCustom = S.Values[Option::Quality] == Custom || !S.Values[Option::Lamps];
        for (const FOption &O : Options())
            if (IsDetail(O.Name) && S.Values[O.Name] != O.Default)
                S.HasCustom = true;
    }
    FString Moved;
    if (GConfig->GetString(Section, *Option::Keys.ToString(), Moved, GGameUserSettingsIni))
        ReadKeys(Moved);

    // Unreal has already opened the window and applied its own settings. Follow
    // a command line that asked for a different kind of window.
    auto &Unreal = UQuestUserSettings::Get();
    if (Unreal.IsFullScreen() != (GSystemResolution.WindowMode != EWindowMode::Windowed))
        Unreal.ResetToCurrentSettings();
    if (Kept == 1)
        HandOver();
    if (Kept && Kept < Version && S.Values[Option::Quality] != Custom)
        S.Values[Option::Focus] = S.Values[Option::Quality] != Performance;

    // The drawable viewport can still be empty in BeginPlay. Check once on
    // the first game tick, after saving Medium to prevent a driver crash loop.
    S.FirstCheck = !Kept && !S.ThisLaunch && !FApp::IsUnattended() &&
                   !FParse::Param(FCommandLine::Get(), TEXT("RenderOffscreen"));
    for (const FName Name : {Option::Quality, Option::Brightness, Option::Hush, Option::Vision})
        Apply(Name);
    if (Kept < Version && (Kept || !S.ThisLaunch))
        Save();
}

static FIntPoint ViewSize()
{
    const auto *Viewport = GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr;
    return Viewport ? Viewport->GetSizeXY() : FIntPoint::ZeroValue;
}

FString ScreenSummary()
{
    const auto Size = ViewSize();
    const int Hz = UQuestUserSettings::Get().RefreshRate();
    const FString Rate = Hz ? FString::Printf(TEXT("%d Hz"), Hz) : FString(TEXT("Refresh unknown"));
    return FString::Printf(TEXT("%s   ·   %d × %d   ·   %s"), *GRHIAdapterName, Size.X, Size.Y, *Rate);
}

static FDynamicResolutionStateInfos Scaling()
{
    FDynamicResolutionStateInfos Info;
    GEngine->GetDynamicResolutionCurrentStateInfos(Info);
    return Info;
}

int LiveScale()
{
    const auto Info = Scaling();
    if (Info.Status == EDynamicResolutionStatus::Enabled || Info.Status == EDynamicResolutionStatus::DebugForceEnabled)
    {
        const float Fraction = Info.ResolutionFractionApproximations[GDynamicPrimaryResolutionFraction];
        if (Fraction > 0)
            return FMath::RoundToInt(Fraction * 100.f);
    }
    return Measure(Option::Resolution);
}

static int EffectiveTarget(int Goal, int Limit, int SyncHz)
{
    if (Limit > 0)
        Goal = FMath::Min(Goal, Limit);
    // A clean frame at a slower synchronized refresh is not a GPU stall.
    return SyncHz > 0 ? FMath::Min(Goal, SyncHz) : Goal;
}

int RenderTarget()
{
    auto &Settings = UQuestUserSettings::Get();
    const int SelectedTarget = Value(Option::Target);
    return EffectiveTarget(SelectedTarget ? SelectedTarget : 60, Settings.ForegroundLimit(),
                           Settings.IsVSyncEnabled() ? Settings.RefreshRate() : 0);
}

static int AdjustForPlay(int Suggested, int Current, int Goal, double FPS, double SlowMS)
{
    if (FPS <= 0. || (FPS >= Goal * .93 && SlowMS <= 1500. / Goal))
        return Suggested;
    // A slow sample can veto an optimistic synthetic result. A capped one
    // cannot establish spare capacity, especially for a hand-tuned mix.
    if (Current == Performance || Current == Smooth || FPS < Goal * .7)
        return Performance;
    return Suggested == High ? Smooth : Suggested;
}

int CheckSystem(double MeasuredFPS, double SlowFrameMS)
{
    if (GUsingNullRHI || !FApp::CanEverRender())
        return INDEX_NONE;
    FIntPoint Size = ViewSize();
    if (Size.X <= 0 || Size.Y <= 0)
        Size = FIntPoint(GSystemResolution.ResX, GSystemResolution.ResY);
    if (Size.X <= 0 || Size.Y <= 0)
        return INDEX_NONE;
    // RunHardwareBenchmark also writes Unreal's own quality settings. Use its
    // underlying measurement so only Quest's recipes ever change the picture.
    const double StartTime = FPlatformTime::Seconds();
    const float PixelWeight = FMath::Min(1.f, (1920.f * 1080.f) / (float(Size.X) * Size.Y));
    // Each warm-up can take two seconds on Vulkan. Keep one so Unreal can
    // still skip the full GPU test if a warm-up takes too long.
    if (!FModuleManager::Get().LoadModule(TEXT("SynthBenchmark")))
        return INDEX_NONE;
    FScopedCVar<int32> Warmup(TEXT("r.SynthBenchmark.GPUWarmupRounds"), 1);
    const auto Result = Scalability::BenchmarkQualityLevels(3, 1.f, PixelWeight);
    const float CPU = Result.CPUBenchmarkResults, GPU = Result.GPUBenchmarkResults;
    if (!FMath::IsFinite(CPU) || !FMath::IsFinite(GPU) || CPU <= 0 || GPU <= 0)
        return INDEX_NONE;

    // Shadow quality accounts for the slower of CPU and GPU. Reserve the
    // expensive High recipe for Unreal's Epic tier on both measures.
    const int Tier = FMath::Min(Result.ShadowQuality, Result.GlobalIlluminationQuality);
    // The synthetic test measures raster work. High also turns on hardware
    // rays. Leave headroom for them (39 fps on the 8 GiB test card at 900p).
    FTextureMemoryStats MemoryStats;
    RHIGetTextureMemoryStats(MemoryStats);
    const int64 VideoGiB = MemoryStats.DedicatedVideoMemory / (1ll << 30);
    // Judge a Mac by the same rule, though its players go without the rays.
    const bool RoomForHigh = !IsRayTracingAllowed() || VideoGiB >= 10;
    const int Suggested = Tier >= 3 && RoomForHigh ? High : Tier >= 2 ? Smooth : Performance;
    Store().Recommendation = AdjustForPlay(Suggested, Value(Option::Quality), RenderTarget(), MeasuredFPS, SlowFrameMS);
    UE_LOG(LogTemp, Display, TEXT("Quest graphics check %dx%d CPU %.1f adjusted GPU %.1f in %.2fs, suggested %s"),
           Size.X, Size.Y, CPU, GPU, FPlatformTime::Seconds() - StartTime, *PresetName(Recommended()));
    Save();
    return Recommended();
}

int Recommended()
{
    return Store().Recommendation;
}

FString PresetName(int Choice)
{
    for (const auto &Pair : Find(Option::Quality).Choices)
        if (Pair.Key == Choice)
            return Pair.Value;
    return TEXT("Native");
}

// Cap the pair, not just the original frame. Keep fractional limits for
// displays with odd refresh rates and respect an unlimited player setting.
static float InterpolationLimit(int Hz, int Limit)
{
    const int Output = Limit > 0 ? FMath::Min(Hz, Limit) : Hz;
    return Output >= 60 ? Output * .5f : 0.f;
}

static bool FitsGeneration(FIntPoint Size)
{
    return Size.X > 0 && Size.Y > 0 && Size.X <= 3840 && Size.Y <= 2160;
}

#if PLATFORM_WINDOWS
// Measure pairs that the proxy actually submitted. The interval is shared
// by all three rates and ends whenever the window or field changes.
struct FFieldFrames
{
    FQuestXeFG::FCounts Start;
    double Since = 0.;
    uint32 Output = 0;
    FIntPoint Size{};
    int Rendered = 0, Presented = 0, Generated = 0;
    bool Playing = false, Failed = false, Retry = false;

    void Stop(FQuestXeFG *Provider)
    {
        if (Playing || Retry)
        {
            Retry = Provider && !Provider->Enable(false);
            Failed |= Retry;
            Playing = false;
        }
        Rendered = Presented = Generated = 0;
    }

    bool Follow(FQuestXeFG &Provider, FIntPoint View, uint32 Revision)
    {
        const double Now = FPlatformTime::Seconds();
        if (Playing && (Size != View || Revision != Output))
        {
            Stop(&Provider);
            return false;
        }
        if (!Playing)
        {
            Size = View;
            Output = Revision;
            Start = Provider.Read();
            Since = Now;
            Playing = Provider.Enable(true);
            Failed = Retry = !Playing;
            return Playing;
        }
        const auto End = Provider.Read();
        const double Seconds = Now - Since;
        const bool Stalled = Seconds >= 2. && End.Generated == Start.Generated;
        if (!Provider.Active() || End.Failed != Start.Failed || Stalled)
        {
            UE_LOG(LogTemp, Warning, TEXT("XeFG lost latency or presentation feedback. Restoring normal rendering."));
            Stop(&Provider);
            Failed = true;
            return false;
        }
        if (Seconds >= 1. && End.Generated > Start.Generated)
        {
            Rendered = FMath::RoundToInt((End.Submitted - Start.Submitted) / Seconds);
            Presented = FMath::RoundToInt((End.Presented - Start.Presented) / Seconds);
            Generated = FMath::RoundToInt((End.Generated - Start.Generated) / Seconds);
            Since = Now;
            Start = End;
        }
        return true;
    }
};
static FFieldFrames Field;
#endif

static const TCHAR *GenerationBlock()
{
#if PLATFORM_WINDOWS
    auto *Frames = FQuestXeFG::Find();
    auto &Unreal = UQuestUserSettings::Get();
    if (!Frames || !Frames->Ready() || Field.Failed)
        return TEXT("Requires a working Intel XeSS frame generation window and Xe Low Latency. Restart to retry.");
    if (Unreal.RefreshRate() < 120)
        return TEXT("Use a display running at 120 Hz or higher.");
    if (Unreal.ForegroundLimit() > 0 && Unreal.ForegroundLimit() < 120)
        return TEXT("Set the frame rate limit to 120 fps or higher in Display.");
    if (Unreal.IsHDREnabled() || Unreal.TestingHDR() || !FitsGeneration(ViewSize()))
        return TEXT("Use SDR and a window no larger than 3840 × 2160.");
    if (Unreal.GetFullscreenMode() == EWindowMode::Fullscreen)
        return TEXT("Use a window or borderless fullscreen.");
    if (Value(Option::Target) || Read(Cvar::Dynamic) == 2 || Scaling().Status == EDynamicResolutionStatus::DebugForceEnabled)
        return TEXT("Turn off Dynamic target before enabling frame generation.");
#else
    if (!Read(Cvar::FrameAvailable) || !Read(Cvar::MetalAvailable))
        return TEXT("Requires a supported Mac with macOS 26 or later and a live Metal window. If delivery failed, restart to retry.");
    auto &Unreal = UQuestUserSettings::Get();
    if (Unreal.RefreshRate() < 60)
        return TEXT("Choose a refresh rate of at least 60 Hz in macOS.");
    if (!FitsGeneration(ViewSize()))
        return TEXT("Frame generation supports up to 3840 × 2160. Try a smaller window.");
    if (Unreal.IsHDREnabled() && !Unreal.HDRReady())
        return TEXT("Waiting for this display to switch to HDR. Try turning HDR off in Display.");
    const int Limit = Unreal.ForegroundLimit();
    if (Limit > 0 && Limit < 60)
        return TEXT("Choose a frame rate limit of 60 fps or higher in Display.");
#endif
    return nullptr;
}

bool Supported(FName Name, int To)
{
    if (Name == Option::Generation && To)
        return To == (PLATFORM_WINDOWS ? 2 : 1) && !GenerationBlock();
    if (Name == Option::Smoothing && To == MetalFX)
        return Read(Cvar::MetalAvailable) != 0.;
    if (Name == Option::Smoothing && To == MetalSpatial)
        return Read(Cvar::SpatialAvailable) != 0. && !Value(Option::HDR);
    if (Name == Option::Smoothing && To == XeSS)
        return XeSSPercent(XeSSChoice()) > 0.f;
    if (Name == Option::XeSSMode)
        return XeSSPercent(To) > 0.f;
    if (Name == Option::Target && To)
        return Value(Option::Smoothing) != XeSS && Scaling().Status != EDynamicResolutionStatus::Unsupported;
    if (Name == Option::Hardware && To)
        return IsRayTracingAllowed() && !RaysBlocked(); // Rays that are switched off can come back.
    if (Name == Option::Shadows && To == 2)
        return DoesPlatformSupportVirtualShadowMaps(GMaxRHIShaderPlatform) &&
               DoesRuntimeSupportNanite(GMaxRHIShaderPlatform, true, true);
    return true;
}

FString Unavailable(FName Name)
{
    if (Name == Option::Target && Value(Option::Smoothing) == XeSS)
        return TEXT("XeSS uses a fixed resolution");
    if (Name == Option::Generation)
        return TEXT("See requirements below");
    return Name == Option::Hardware && IsRayTracingAllowed() ? TEXT("Disabled due to compatibility issues") :
                                                               TEXT("Unavailable on this device");
}

TArray<FString> Remembered(const FString &Subject)
{
    FStore &S = Store();
    if (const auto *Known = S.Memories.Find(Subject))
        return *Known;
    TArray<FString> Lines;
    FString Kept;
    if (UQuestUserSettings::Persists() && GConfig->GetString(Memory, *Subject, Kept, GGameUserSettingsIni))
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
    if (!UQuestUserSettings::Persists())
        return;
    GConfig->SetString(Memory, *Subject, *FString::Join(Lines, TEXT("|")), GGameUserSettingsIni);
    GConfig->Flush(false, GGameUserSettingsIni);
}

int Value(FName Name)
{
    const FStore &S = Store();
    if (Name == Option::Quality && S.Preview)
        return *S.Preview;
    if (Name == Option::Quality && S.ThisLaunch)
        return *S.ThisLaunch;
    if (IsUnreals(Name))
        return Ask(Name);
    if (IsDetail(Name))
    {
        const int Current = Value(Option::Quality) == Custom ? S.Values[Name] : Measure(Name);
        if (Name == Option::Generation && Current == 1 &&
            (S.Values[Option::Smoothing] != MetalFX || S.Values[Option::Target]))
            return 0;
        if (Name == Option::XeSSMode)
            return Value(Option::Smoothing) == XeSS ? XeSSChoice() : Current;
        if (Name == Option::Smoothing && (Current == MetalFX || Current == MetalSpatial || Current == XeSS) &&
            !Supported(Name, Current))
            return 4;
        return Supported(Name, Current) ? Current : Name == Option::Shadows ? 1 : 0;
    }
    const int *Kept = S.Values.Find(Name);
    // Shared artwork also draws before the game starts, and in the editor.
    return Kept ? *Kept : Find(Name).Default;
}

FString Shown(const FOption &O)
{
    if (O.Kind == EKind::Action)
        return {};
    const int Now = Value(O.Name);
    if (O.Name == Option::Frames && Now == UQuestUserSettings::MatchDisplay)
    {
        const int Hz = UQuestUserSettings::Get().RefreshRate();
        return Hz ? FString::Printf(TEXT("Display · %d fps"), Hz) : FString(TEXT("Auto · 60 fps"));
    }
    if (O.Name == Option::Strength)
        return FString::FromInt(Now);
    if (O.Kind == EKind::Level)
        return FString::Printf(TEXT("%d%%"), Now);
    if (O.Name == Option::Size && Value(Option::Window))
    {
        const FIntPoint Display = UQuestUserSettings::Get().GetDesktopResolution();
        return FString::Printf(TEXT("%d × %d"), Display.X, Display.Y);
    }
    for (const auto &Choice : O.Choices)
        if (Choice.Key == Now)
            return Choice.Value;
    if (O.Name == Option::Size)
        return FString::Printf(TEXT("%d × %d"), Unpack(Now).X, Unpack(Now).Y);
    return FString::FromInt(Now);
}

bool Offered(FName Name)
{
    if (Name == Option::HDR)
        return Value(Name) || UQuestUserSettings::Get().CanUseHDR();
    if (Name == Option::Peak || Name == Option::White)
    {
        // Without per-display RHI metadata Metal fixes paper white at 203 nits.
        if (Name == Option::White && PLATFORM_MAC)
            return false;
        return Value(Option::HDR);
    }
    if (Name == Option::XeSSMode || Name == Option::Resolution)
        return (Value(Option::Smoothing) == XeSS) == (Name == Option::XeSSMode);
    if (Name == Option::Brightness)
        return !Value(Option::HDR);
    if (Name == Option::Generation)
        return (PLATFORM_WINDOWS && Store().Values.FindRef(Name) == 2 && Value(Option::Quality) == Custom) ||
               Supported(Name, PLATFORM_WINDOWS ? 2 : 1);
    if (Name == Option::Hardware || Name == Option::Target)
        return Supported(Name, 1);
    return Name != Option::Size || !Value(Option::Window);
}

int Selected(const FOption &O)
{
    const int Now = Value(O.Name);
    if (O.Name == Option::Resolution && !Allowed(O, Now))
        return INDEX_NONE;
    return Now;
}

// Apply the same dependencies to the replacement preview and the saved mix.
static void MatchGeneration(TMap<FName, int> &Values, FName Edit, int To)
{
    using namespace Option;
    if (Edit == Generation && To == 2)
        return;
    if (Edit == Generation && To)
    {
        Values.Add(Smoothing, MetalFX);
        Values.Add(Target, 0);
    }
    else if ((Edit == Smoothing && To != MetalFX && Values.FindRef(Generation) == 1) || (Edit == Target && To))
        if (int *Setting = Values.Find(Generation))
            *Setting = 0;
}

// Build the proposed mix without touching the renderer or the player's saved copy.
static TMap<FName, int> Mix(FName Edit, int To)
{
    TMap<FName, int> Result;
    for (const FOption &O : Options())
        if (IsDetail(O.Name))
            Result.Add(O.Name, O.Name == Edit ? To : Value(O.Name));
    MatchGeneration(Result, Edit, To);
    const bool UpdateLamps = Edit == Option::Hardware || Edit == Option::Lighting;
    Result.Add(Option::Lamps, UpdateLamps ? Result[Option::Hardware] && Result[Option::Lighting] != NoGI :
                                         Value(Option::Lamps));
    return Result;
}

FString CustomBadge()
{
    if (Value(Option::Quality) == Native)
        return TEXT("Native");
    return Store().HasCustom ? TEXT("Custom saved") : TEXT("");
}

FString Help(const FOption &O)
{
    const FName Name = O.Name;
    if (O.Kind == EKind::Action)
        return O.Help;
    const int Now = Value(Name);
    if (Name == Option::Quality)
    {
        if (Now == Performance)
            return TEXT("Keeps anti-aliasing on at a lower resolution. Simpler shadows and no reflections save power.");
        if (Now == Smooth)
            return TEXT("Keeps lighting costs down while improving detail and shadows. Adjust any row to start a Custom mix.");
        if (Now == High)
            return TEXT("Prioritizes detail, lighting and shadows. Standard reflections leave more time for the rest of the scene.");
        if (Now == Ultra)
            return TEXT("Adds Lumen reflections beyond the screen at native resolution. Watch frame time on water and polished metal.");
        if (Now == Custom)
            return TEXT("Edit any row. Try a preset and choose Custom again to get your edits back.");
    }
    if (Name == Option::Generation)
    {
        if (const auto *Reason = GenerationBlock())
            return Reason;
#if PLATFORM_WINDOWS
        return TEXT("XeSS 2× uses Xe Low Latency and half the display or frame limit for rendering. Menus use real frames. Fast motion can leave trails.");
#else
        if (ViewSize().X > 2560 && Value(Option::Resolution) > 50)
            return TEXT("Try 50% world resolution at 4K. MetalFX adds frames with VSync in the field. Fast motion can leave trails.");
        if (Now)
        {
            auto &Settings = UQuestUserSettings::Get();
            const float Base = InterpolationLimit(Settings.RefreshRate(), Settings.ForegroundLimit());
            return FString::Printf(TEXT("In the field, render up to %g fps and target %g fps with generated frames. VSync applies during play."), Base, Base * 2.f);
        }
#endif
    }
    if (Name == Option::HDR && !Offered(Name))
        return TEXT("HDR needs a compatible screen and output mode. Enable HDR in your display settings if available.");
    if (Name == Option::Peak && PLATFORM_MAC)
        return TEXT("Match the peak to your display. Metal keeps paper white at 203 nits. SDR brightness is saved separately.");
    if (Name == Option::Hardware && !Offered(Name))
        return IsRayTracingAllowed() ?
                   TEXT("Ray tracing is disabled on Mac due to compatibility issues. Lighting still works without it.") :
                   TEXT("Hardware ray tracing is unavailable on this device. Lighting can still use software tracing.");
    if (Name == Option::Shadows && !Supported(Name, 2))
        return TEXT("This device supports shadows up to Medium. High needs virtual shadow maps.");
    if (Name == Option::Frames && Now == UQuestUserSettings::MatchDisplay)
        return UQuestUserSettings::Get().RefreshRate() ?
            TEXT("Follows this screen’s refresh rate as you move the window. VSync is a separate choice.") :
            TEXT("This screen did not report a refresh rate. Using 60 fps until one is available.");
    if (Name == Option::Smoothing && Now == XeSS)
        return TEXT("Intel XeSS uses recent frames to reconstruct detail. Choose a quality level in the row above.");
    if (Name == Option::XeSSMode)
        return FString::Printf(TEXT("Draws the world at %.1f%%. Switch anti-aliasing to restore manual resolution and the dynamic target."), XeSSPercent(Now));
    if (Name == Option::Target && Value(Option::Smoothing) == XeSS)
        return TEXT("XeSS uses a fixed world resolution. Switch anti-aliasing to adjust the dynamic target.");
    if (Name == Option::Target)
    {
        if (!Offered(Name))
            return TEXT("Unreal cannot adjust resolution on this device. Choose a fixed world resolution instead.");
        if (Now)
            return FString::Printf(TEXT("Targets %d fps within the frame limit. World resolution can vary from 50%% to %d%%. Text stays sharp."),
                                   RenderTarget(), Value(Option::Resolution));
    }
    if (Name == Option::Resolution && Value(Option::Target))
        return FString::Printf(TEXT("Caps dynamic resolution at %d%%. Native allows the full window resolution."), Now);
    if (Name == Option::Resolution)
        return FString::Printf(TEXT("Draws the world at %d%% resolution. Text stays sharp. Lower this first if the game slows down."), Now);
    if (Name == Option::Smoothing && Now == MetalSpatial)
        return TEXT("MetalFX Spatial enlarges a single frame after TAA. Use 67% or 83% in SDR. At native resolution only TAA runs.");
    if (Name == Option::Smoothing && Now == MetalFX)
        return TEXT("Apple MetalFX combines recent frames to restore detail. Try 83% world resolution for a sharper image or 67% for more speed.");
    if (Name == Option::Smoothing && Now != 4)
        return Now == 0 ? TEXT("Leaves edges untouched. Fine details can look jagged or flicker in motion.") :
               Now == 1 ? TEXT("FXAA smooths edges using the current frame. It is fast but can soften the picture.") :
                          TEXT("TAA combines recent frames to keep edges steady. Fast movement can leave a faint trail.");
    if (Name == Option::Vision && Now)
        return Now == 1 ? TEXT("Deutan is a red–green option. Try it if greens are hard to tell apart.") :
               Now == 2 ? TEXT("Protan is a red–green option. Try it if reds are hard to tell apart.") :
                          TEXT("Tritan is a blue–yellow option. Compare the marks and adjust the strength.");
    return O.Help;
}

FOption ComparisonChoices()
{
    FOption Presets = Find(Option::Quality);
    if (!Store().HasCustom && Store().Values.FindRef(Option::Quality) != Custom)
        Presets.Choices.RemoveAll([](const auto &Choice) { return Choice.Key == Custom; });
    return Presets;
}

void PreviewPreset(int Choice)
{
    if (Choice == Value(Option::Quality) || !Allowed(ComparisonChoices(), Choice))
        return;
    Store().Preview = Choice;
    ApplyGraphics();
}

void EndComparison(bool Keep)
{
    auto &Preview = Store().Preview;
    if (!Preview)
        return;
    const int Choice = *Preview;
    Preview.Reset();
    if (Keep && Choice != Value(Option::Quality))
        Change(Option::Quality, Choice);
    else
        ApplyGraphics();
}

bool ReplacesCustom(FName Name, int To)
{
    const FStore &S = Store();
    if (!S.HasCustom || !IsDetail(Name) || Value(Option::Quality) == Custom || Selected(Find(Name)) == To)
        return false;
    auto Different = [&](const TMap<FName, int> &Details) {
        for (const auto &[Detail, Level] : Details)
            if (S.Values[Detail] != Level)
                return true;
        return false;
    };
    return Different(Mix(NAME_None, 0)) && Different(Mix(Name, To));
}

void Change(FName Name, int To)
{
    FStore &S = Store();
    const FOption &O = Find(Name);
    const bool ReplaceFallback = Value(Option::Quality) == Custom &&
        ((Name == Option::Smoothing && S.Values[Name] == XeSS && To == 4) ||
         (PLATFORM_WINDOWS && Name == Option::Generation && S.Values[Name] == 2 && !To));
    if (O.Kind == EKind::Action || !Allowed(O, To) || !Offered(Name) || !Supported(Name, To) ||
        (Selected(O) == To && !ReplaceFallback && !(Name == Option::Quality && S.ThisLaunch)))
        return;
    if (Name == Option::Quality)
    {
        if (To == Custom && !S.HasCustom)
            S.Values.Append(Mix(NAME_None, 0));
        S.ThisLaunch.Reset();
    }
    else if (IsDetail(Name))
    {
        if (Value(Option::Quality) != Custom)
            S.Values.Append(Mix(Name, To));
        else if (Name == Option::Hardware || Name == Option::Lighting)
            S.Values[Option::Lamps] = Mix(Name, To)[Option::Lamps];
        else
            MatchGeneration(S.Values, Name, To);
        S.HasCustom = true;
        S.ThisLaunch.Reset();
        S.Values[Option::Quality] = Custom;
    }
    if (IsUnreals(Name))
    {
        Tell(Name, To);
        if (Name == Option::HDR)
            Apply(Option::Brightness);
    }
    else
    {
        S.Values[Name] = To;
        Apply(Name);
    }
    Save();
}

int NextValue(FName Name, int By)
{
    const FOption &O = Find(Name);
    if (O.Kind == EKind::Action || !Offered(Name))
        return Value(Name);
    const int Was = Value(Name);
    if (O.Kind == EKind::Level)
    {
        // A preset can sit between two steps. The next press lands on one.
        const int Step = By > 0 ? FMath::FloorToInt(double(Was) / O.Step) + 1 : FMath::CeilToInt(double(Was) / O.Step) - 1;
        return FMath::Clamp(Step * O.Step, O.Low, O.High);
    }
    else
    {
        // A window that was dragged to its size lies between two choices.
        int At = O.Choices.IndexOfByPredicate([Was](const auto &Choice) { return Choice.Key == Was; });
        const int Count = O.Choices.Num();
        // Match display has value -1. Only a missing index means no choice matched.
        if (At == INDEX_NONE)
        {
            const int Next = O.Choices.IndexOfByPredicate([Was](const auto &Choice) { return Choice.Key > Was; });
            At = (Next == INDEX_NONE ? Count : Next) - (By > 0);
        }
        for (int I = 0; I < Count; ++I)
        {
            At = (At + By + Count) % Count;
            if (Supported(Name, O.Choices[At].Key))
                return O.Choices[At].Key;
        }
    }
    return Was;
}

bool Nudge(FName Name, int By)
{
    const int Was = Value(Name);
    Change(Name, NextValue(Name, By));
    return Value(Name) != Was;
}

void Reset(EPage Page)
{
    if (Page == EPage::Graphics)
    {
        Change(Option::Quality, Recommended());
        return;
    }
    for (const FOption &O : Options())
        if (O.Page == Page && O.Kind != EKind::Action)
            Change(O.Name, O.Name == Option::Focus ? Recommended() != Performance : O.Default);
}

void ResetKeys()
{
    Store().Keys.Reset();
    Save();
}

double TrialLeft()
{
    return UQuestUserSettings::Get().PreviewLeft();
}

void KeepWindow()
{
    UQuestUserSettings::Get().Keep();
    Save();
}

void RestoreWindow()
{
    UQuestUserSettings::Get().Revert();
    Apply(Option::Brightness);
    Save();
}

void Tick()
{
    FStore &S = Store();
    if (S.FirstCheck)
    {
        S.FirstCheck = false;
        if (CheckSystem() != INDEX_NONE)
        {
            S.Values[Option::Quality] = S.Recommendation;
            S.Values[Option::Focus] = S.Recommendation != Performance;
            ApplyGraphics();
            Save();
        }
    }
    auto &Unreal = UQuestUserSettings::Get();
    if (Unreal.IsPreviewing() && Unreal.PreviewLeft() <= 0.)
        RestoreWindow();
    if (Unreal.IsHDREnabled())
    {
        Unreal.FollowHDR();
        if (!Unreal.IsHDREnabled())
            Apply(Option::Brightness);
    }
    if (S.XeSSActive != INDEX_NONE)
    {
        auto *Provider = FQuestXeSS::Find();
        const auto Result = Provider ? Provider->Read() : FQuestXeSS::FExecution{};
        const float Expected = XeSSPercent(S.XeSSActive);
        const bool Forced = Scaling().Status == EDynamicResolutionStatus::DebugForceEnabled ||
                            Read(Cvar::Dynamic) == 2;
        const bool Enabled = !Forced && Expected && !Result.Failed && Read(Cvar::XeSSEnabled) &&
                             Read(Cvar::XeSSMode) == S.XeSSActive && Read(Cvar::Smoothing) == 4 &&
                             Read(Cvar::Upscaler) && FMath::Abs(Read(Cvar::XeSSScale) - Expected) < .01 &&
                             FMath::Abs(Read(Cvar::Resolution) - Expected) < .01;
        // A view extension can stop running without an SDK error. Don't
        // count frames while minimized or without a game viewport.
        if (Result.Mode == S.XeSSActive && Result.Completed != S.XeSSFrames)
        {
            S.XeSSFrames = Result.Completed;
            S.XeSSWait = 0;
        }
        else if (FApp::HasFocus() && ViewSize().GetMin() > 0)
            ++S.XeSSWait;
        if (!Enabled || S.XeSSWait >= 120)
        {
            UE_LOG(LogTemp, Warning, TEXT("XeSS stopped responding or lost support. Restoring Unreal scaling."));
            S.XeSSFailed = true;
            ApplyGraphics();
        }
    }
    // The scaler can fail after a resize, or become unavailable in HDR.
    const bool WantSpatial = Value(Option::Quality) == Custom && S.Values[Option::Smoothing] == MetalSpatial &&
                             Supported(Option::Smoothing, MetalSpatial);
    if (WantSpatial != S.SpatialActive ||
        (S.BudgetFPS && S.BudgetFPS != RenderTarget()) ||
        (!S.BudgetFPS && S.Values[Option::Target] && Value(Option::Target)))
        ApplyGraphics();
}

void FollowPlay(bool InField)
{
    auto &Unreal = UQuestUserSettings::Get();
    float Base = 0.f;
#if PLATFORM_MAC
    static auto *Request = IConsoleManager::Get().FindConsoleVariable(Cvar::Generate);
    const bool Playing = Request && InField && !Unreal.IsPreviewing() && FApp::HasFocus() && Value(Option::Generation);
    bool &Paused = Store().GenerationPaused;
    Paused = Playing && (Paused || Request->GetInt() < 0);
    const int Hz = Playing && !Paused ? Unreal.RefreshRate() : 0;
    if (Request && Request->GetInt() != Hz)
    {
        // Metal turns display sync off in fullscreen unless Slate asks for
        // VSync. A tagged override leaves the player's saved choice intact.
        static const FName Tag(TEXT("QuestInterpolation"));
        auto *Sync = IConsoleManager::Get().FindConsoleVariable(TEXT("r.VSync"));
        if (Hz)
            Sync->Set(1, ECVF_SetByGameOverride, Tag);
        else
            Sync->Unset(ECVF_SetByGameOverride, Tag);
        Request->Set(Hz, ECVF_SetByCode);
    }
    if (Hz)
        Base = InterpolationLimit(Hz, Unreal.ForegroundLimit());
#elif PLATFORM_WINDOWS
    auto *Provider = FQuestXeFG::Find();
    if (Provider && InField && !Unreal.IsPreviewing() && FApp::HasFocus() && Value(Option::Generation) == 2)
    {
        if (Field.Follow(*Provider, ViewSize(), Unreal.DisplayRevision()))
            Base = InterpolationLimit(Unreal.RefreshRate(), Unreal.ForegroundLimit());
    }
    else
        Field.Stop(Provider);
#endif
    Unreal.FollowFocus(Base);
}

FString FrameCounts()
{
#if PLATFORM_WINDOWS
    if (Field.Generated)
        return FString::Printf(TEXT("%d rendered/s   ·   %d generated/s   ·   %d presented/s"),
                               Field.Rendered, Field.Generated, Field.Presented);
#endif
    return {};
}

int GeneratedFPS()
{
#if PLATFORM_WINDOWS
    return Field.Generated;
#else
    return PLATFORM_MAC && Read(Cvar::Generate) > 0 ? FMath::RoundToInt(Read(Cvar::Generated)) : 0;
#endif
}

float Volume(ESound Kind)
{
    const FName Name = Kind == ESound::Music ? Option::Music : Kind == ESound::Effects ? Option::Effects : Option::Film;
    // Loudness is heard in ratios, so equal steps of the slider need a curve.
    return FMath::Square(Value(Option::Master) * .01f) * FMath::Square(Value(Name) * .01f);
}

namespace
{
struct FBellPartial
{
    double Pitch, Strength, Decay;
};

void StrikeBell(UWorld *World, float Level, double Frequency, double Rise, TConstArrayView<FBellPartial> Partials)
{
    if (!World || Level <= 0.f || !World->AllowAudioPlayback())
        return;
    constexpr int Rate = 44100, Count = Rate;
    TArray<int16> Wave;
    Wave.SetNumUninitialized(Count);
    for (int I = 0; I < Count; ++I)
    {
        const double T = double(I) / Rate;
        double Sum = 0.;
        for (const auto &[Pitch, Strength, Decay] : Partials)
            Sum += Strength * FMath::Exp(-Decay * T) * FMath::Sin(UE_DOUBLE_TWO_PI * Frequency * Pitch * T);
        const double Attack = FMath::Min(1., T / Rise), Release = FMath::Min(1., (1. - T) / .05);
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

} // namespace

void PlayQuestUpdate(UWorld *World)
{
    // Glass. The upper partials fade first, leaving a quiet, clear ring.
    constexpr FBellPartial Bell[] = {{1., .42, 4.8}, {2.004, .11, 7.}, {2.41, .056, 9.}, {4.17, .03, 16.}};
    StrikeBell(World, .4f * Volume(ESound::Effects), 740., .009, Bell);
}

void PlayChime(UWorld *World, FName For)
{
    const float Level = FMath::Square(Value(Option::Master) * .01f) *
                        (For == Option::Master || For == Option::Chime ? 1.f : FMath::Square(Value(For) * .01f));
    constexpr FBellPartial Bell[] = {{1., .46, 4.6}, {2.004, .24, 6.5}, {3.01, .12, 9.}, {4.17, .07, 13.}};
    StrikeBell(World, Level, 587.33, .004, Bell);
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

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestGraphicsAdvice, "Quest.Graphics.Recommendation",
                                EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestGraphicsAdvice::RunTest(const FString &Parameters)
{
    using namespace QuestPreferences;
    TestEqual(TEXT("VSync bounds an unlimited sample"), EffectiveTarget(120, 0, 60), 60);
    TestEqual(TEXT("Unknown refresh respects cap"), EffectiveTarget(120, 30, 0), 30);
    TestEqual(TEXT("Do not raise the target"), EffectiveTarget(30, 120, 144), 30);
    TestEqual(TEXT("VSync is not a slow frame"), AdjustForPlay(High, Custom, EffectiveTarget(120, 120, 60), 60., 16.7), High);
    TestTrue(TEXT("Native 16:9 window"), FitsGeneration({1440, 810}));
    TestTrue(TEXT("Letterboxed field"), FitsGeneration({1280, 800}));
    TestTrue(TEXT("Mac fullscreen"), FitsGeneration({1470, 923}));
    TestTrue(TEXT("UHD"), FitsGeneration({3840, 2160}));
    TestEqual(TEXT("60 Hz unlimited"), InterpolationLimit(60, 0), 30.f);
    TestEqual(TEXT("120 Hz matching display"), InterpolationLimit(120, 120), 60.f);
    TestEqual(TEXT("144 Hz unlimited"), InterpolationLimit(144, 0), 72.f);
    TestEqual(TEXT("High refresh respects cap"), InterpolationLimit(240, 120), 60.f);
    TestEqual(TEXT("Odd refresh"), InterpolationLimit(75, 0), 37.5f);
    TestEqual(TEXT("Unknown refresh"), InterpolationLimit(0, 120), 0.f);
    TestEqual(TEXT("Low limit"), InterpolationLimit(120, 30), 0.f);
    TestFalse(TEXT("No usable window"), FitsGeneration({0, 0}));
    TestFalse(TEXT("Outside the tested range"), FitsGeneration({5120, 2880}));
    TMap<FName, int> Details{{Option::Generation, 1}, {Option::Smoothing, MetalSpatial},
                             {Option::Resolution, 83}, {Option::Target, 60}};
    MatchGeneration(Details, Option::Generation, 1);
    TestEqual(TEXT("Generation selects temporal MetalFX"), Details[Option::Smoothing], MetalFX);
    TestEqual(TEXT("Keep the chosen world scale"), Details[Option::Resolution], 83);
    TestEqual(TEXT("Fixed resolution"), Details[Option::Target], 0);
    for (FName Edit : {Option::Smoothing, Option::Target})
    {
        Details[Option::Generation] = 1;
        MatchGeneration(Details, Edit, Edit == Option::Smoothing ? MetalSpatial : 60);
        TestEqual(TEXT("Incompatible changes stop generation"), Details[Option::Generation], 0);
    }
    TestEqual(TEXT("First launch uses hardware only"), AdjustForPlay(High, Smooth, 60, 0, 0), int(High));
    TestEqual(TEXT("Respects a 30 fps limit"), AdjustForPlay(High, High, 30, 29, 38), int(High));
    TestEqual(TEXT("Slow frames temper a fast mean"), AdjustForPlay(High, High, 60, 58, 34), int(Smooth));
    TestEqual(TEXT("Medium is already slow"), AdjustForPlay(High, Smooth, 60, 48, 25), int(Performance));
    TestEqual(TEXT("Do not raise a conservative result"), AdjustForPlay(Performance, High, 60, 55, 22), int(Performance));
    TestEqual(TEXT("Very slow Custom"), AdjustForPlay(High, Custom, 60, 33, 33), int(Performance));
    return true;
}
#endif

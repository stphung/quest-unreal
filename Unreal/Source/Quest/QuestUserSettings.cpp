#include "QuestUserSettings.h"
#include "Engine/Engine.h"
#include "HDRHelper.h"
#include "DynamicRHI.h"
#include "Engine/GameEngine.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "GenericPlatform/GenericApplication.h"
#if PLATFORM_MAC
#include <CoreGraphics/CGDirectDisplay.h>
#include "Mac/CocoaThread.h"
#elif PLATFORM_WINDOWS
#include "GenericPlatform/GenericWindow.h"
#include "Widgets/SWindow.h"
#include "Windows/WindowsHWrapper.h"
#endif
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

UQuestUserSettings &UQuestUserSettings::Get()
{
    // DefaultEngine.ini names this class.
    return *CastChecked<UQuestUserSettings>(GEngine->GetGameUserSettings());
}

bool UQuestUserSettings::Persists()
{
    // The launcher marks an ordinary game this way. A packaged game is always
    // one. A test that names a settings file of its own is free to use it.
    static const bool Kept = [] {
        FString Named;
        return !WITH_EDITOR ||
               FPlatformMisc::GetEnvironmentVariable(TEXT("QUEST_PERSONAL_SAVE")) == FString(TEXT("1")) ||
               FParse::Value(FCommandLine::Get(), TEXT("GameUserSettingsINI="), Named);
    }();
    return Kept;
}

// A display can be smaller than the one a size was chosen on.
FIntPoint UQuestUserSettings::Fit(FIntPoint Size) const
{
    EWindowMode::Type Mode = EWindowMode::Windowed;
    UGameEngine::DetermineGameWindowResolution(Size.X, Size.Y, Mode, false, GetClosestMonitorIndex());
    return Size;
}

void UQuestUserSettings::Preview(bool Full, FIntPoint Size)
{
    PreviewEnds = FPlatformTime::Seconds() + PreviewSeconds;
    Show(Full, Size);
}

void UQuestUserSettings::Open(bool Full, FIntPoint Size)
{
    Show(Full, Size);
    Keep();
}

void UQuestUserSettings::Show(bool Full, FIntPoint Size)
{
    WindowSize = Fit(Size);
    SetFullscreenMode(Full ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed);
    SetScreenResolution(Full ? GetDesktopResolution() : WindowSize);
    ApplyResolutionSettings(false);
}

double UQuestUserSettings::PreviewLeft() const
{
    return IsPreviewing() ? FMath::Max(0., PreviewEnds - FPlatformTime::Seconds()) : 0.;
}

// Metal reports RHI support even on an SDR monitor. Resolve the active
// display through the same viewport Unreal uses for its window mode.
static const FMonitorInfo *CurrentScreen()
{
    const auto *View = GEngine && GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr;
    if (!View || !FSlateApplication::IsInitialized())
        return nullptr;
    const auto &Screens = FSlateApplication::Get().GetCachedDisplayMetricsByRef().MonitorInfo;
    const int Index = View->GetCurrentMonitorIndex();
    return Screens.IsValidIndex(Index) ? &Screens[Index] : nullptr;
}

// EDR potential is enough to start a trial. Require current headroom
// before accepting it, once the window has actually entered HDR.
struct FQuestDisplayRange
{
    bool Potential;
    bool Active;
};

static FQuestDisplayRange DisplayRange(const FMonitorInfo &Screen)
{
#if PLATFORM_MAC
    // UE 5.9 Metal does not implement RHIGetDisplaysInformation. Query the
    // potential headroom before enabling extended range on the Metal layer.
    const auto ID = static_cast<CGDirectDisplayID>(reinterpret_cast<UPTRINT>(Screen.NativeHandle));
    return MainThreadReturn<FQuestDisplayRange>(^{
        for (NSScreen *Candidate in NSScreen.screens)
            if ([Candidate.deviceDescription[@"NSScreenNumber"] unsignedIntValue] == ID)
                return FQuestDisplayRange{Candidate.maximumPotentialExtendedDynamicRangeColorComponentValue > 1.,
                                          Candidate.maximumExtendedDynamicRangeColorComponentValue > 1.};
        return FQuestDisplayRange{};
    });
#else
    FDisplayInformationArray Displays;
    RHIGetDisplaysInformation(Displays);
    const auto &Rect = Screen.DisplayRect;
    for (const auto &Display : Displays)
        if (Display.DesktopCoordinates == FIntRect(Rect.Left, Rect.Top, Rect.Right, Rect.Bottom))
            return {Display.bHDRSupported, Display.bHDRSupported};
    return {};
#endif
}

bool UQuestUserSettings::CanUseHDR()
{
    if (!IsHDRAllowed() || !SupportsHDRDisplayOutput() || !FApp::CanEverRender() ||
        FParse::Param(FCommandLine::Get(), TEXT("RenderOffscreen")))
        return false;
    const auto *Screen = CurrentScreen();
    if (!Screen || !Screen->NativeHandle)
        return false;
    const double Now = FPlatformTime::Seconds();
    if (Screen->NativeHandle != LastScreen || Now >= ProbeAfter)
    {
        LastScreen = Screen->NativeHandle;
        const auto Range = DisplayRange(*Screen);
        HasHeadroom = Range.Potential;
        ActiveHeadroom = Range.Active;
        ProbeAfter = Now + 1.;
    }
    return HasHeadroom;
}

static bool HasHDROutput(bool ActiveHeadroom, bool SceneHDR, bool OutputHDR, EDisplayOutputFormat Format)
{
    if (!ActiveHeadroom || !SceneHDR || !OutputHDR)
        return false;
    return Format == EDisplayOutputFormat::HDR_ACES_1000nit_ST2084 ||
           Format == EDisplayOutputFormat::HDR_ACES_2000nit_ST2084 ||
           Format == EDisplayOutputFormat::HDR_ACES_1000nit_ScRGB ||
           Format == EDisplayOutputFormat::HDR_ACES_2000nit_ScRGB;
}

bool UQuestUserSettings::HDRReady() const
{
    const auto *View = GEngine && GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr;
    return View && HasHDROutput(ActiveHeadroom, View->GetSceneHDREnabled(), ::IsHDREnabled(), View->GetDisplayOutputFormat());
}

void UQuestUserSettings::PreviewHDR(bool Enable)
{
    if (Enable && (IsPreviewing() || !CanUseHDR()))
        return;
    if (HDRTrial)
        PreviewEnds = 0.;
    ProbeAfter = 0.;
    SetHDREnabled(Enable);
    HDRTrial = Enable && IsHDREnabled();
    HDRScreen = HDRTrial ? LastScreen : nullptr;
    if (HDRTrial)
    {
        const double Now = FPlatformTime::Seconds();
        PreviewEnds = Now + PreviewSeconds;
        OutputDeadline = Now + 5.;
    }
}

void UQuestUserSettings::FollowHDR()
{
    if (!IsHDREnabled())
        return;
    if (!CanUseHDR() || LastScreen != HDRScreen || (HDRTrial && !FApp::HasFocus()) ||
        (!HDRReady() && FPlatformTime::Seconds() >= OutputDeadline))
        PreviewHDR(false);
}

void UQuestUserSettings::Keep()
{
    if (HDRTrial)
    {
        if (!CanUseHDR() || HDRScreen != LastScreen || !HDRReady() || PreviewLeft() <= 0.)
            return;
        HDRTrial = false;
        PreviewEnds = 0.;
        return;
    }
    PreviewEnds = 0.;
    ConfirmVideoMode();
}

void UQuestUserSettings::Revert()
{
    if (!IsPreviewing())
        return;
    if (HDRTrial)
    {
        PreviewHDR(false);
        return;
    }
    RevertVideoMode();
    WindowSize = LastConfirmedWindowSize;
    PreviewEnds = 0.;
    ApplyResolutionSettings(false);
}

void UQuestUserSettings::ConfirmVideoMode()
{
    if (!IsFullScreen())
    {
        // Alt+Enter and F11 choose the largest window that fits, and confirm it
        // before they leave full screen. Return to the player's own size.
        if (IsFullscreenModeDirty() && WindowSize.X > 0 && WindowSize.Y > 0)
            SetScreenResolution(Fit(WindowSize));
        WindowSize = GetScreenResolution();
    }
    // F11 keeps the size of the window when Unreal cannot place it on a display,
    // as in an offscreen run on a Mac. Fill the display like the menu does.
    else if (GetFullscreenMode() == EWindowMode::WindowedFullscreen && IsFullscreenModeDirty())
        SetScreenResolution(GetDesktopResolution());
    // The engine also gets here whenever a window has changed size.
    if (IsPreviewing())
        return;
    LastConfirmedWindowSize = WindowSize;
    Super::ConfirmVideoMode();
}

void UQuestUserSettings::SetToDefaults()
{
    Super::SetToDefaults();
    // A new object starts with what the player's file gave its class. A run
    // that may not read the file stops here.
    bUseVSync = false;
    BackgroundFrameLimit = 0;
    WindowSize = LastConfirmedWindowSize = FIntPoint::ZeroValue;
}

void UQuestUserSettings::LoadSettings(bool bForceReload)
{
    if (Persists())
        Super::LoadSettings(bForceReload);
    else
        ScalabilityQuality = Scalability::GetQualityLevels();
}

void UQuestUserSettings::SaveSettings()
{
    if (!Persists())
        return;
    // Unreal reads this switch before it knows the active screen. Keep
    // calibration, but start each session in SDR until the player opts in.
    const TGuardValue<bool> SDR(bUseHDRDisplayOutput, false);
    if (!IsPreviewing() || HDRTrial)
    {
        Super::SaveSettings();
        return;
    }
    // Another setting or an exit saves during a preview. The next start opens
    // whatever this writes as the present window, so write the accepted one.
    const TGuardValue<int32> Mode(FullscreenMode, LastConfirmedFullscreenMode);
    const TGuardValue<uint32> Width(ResolutionSizeX, LastUserConfirmedResolutionSizeX);
    const TGuardValue<uint32> Height(ResolutionSizeY, LastUserConfirmedResolutionSizeY);
    const TGuardValue<FString> Display(DisplayID, LastUserConfirmedDisplayID);
    const TGuardValue<int32> Index(DisplayIndex, LastUserConfirmedDisplayIndex);
    const TGuardValue<FIntPoint> Window(WindowSize, LastConfirmedWindowSize);
    Super::SaveSettings();
}

#if PLATFORM_WINDOWS
// Windows can have an active desktop path without the EDID details Slate
// needs to add a monitor to its cached list. Follow only our own window.
static HMONITOR WindowMonitor()
{
    if (!GEngine || !GEngine->GameViewport || !FApp::CanEverRender() || GUsingNullRHI ||
        FParse::Param(FCommandLine::Get(), TEXT("RenderOffscreen")))
        return nullptr;
    const auto Window = GEngine->GameViewport->GetWindow();
    const auto Native = Window ? Window->GetNativeWindow() : nullptr;
    const auto Handle = Native ? static_cast<HWND>(Native->GetOSWindowHandle()) : nullptr;
    return Handle ? MonitorFromWindow(Handle, MONITOR_DEFAULTTONULL) : nullptr;
}

static int WholeHz(DISPLAYCONFIG_RATIONAL Rate)
{
    return Rate.Denominator && Rate.Numerator > Rate.Denominator ?
        FMath::RoundToInt32(double(Rate.Numerator) / Rate.Denominator) : 0;
}

// The GDI mode truncates 119.999 Hz to 119. Match the source name on
// the active path to get its fractional refresh, including on a move.
static int PathHz(const TCHAR *Device)
{
    UINT32 Count = 0, Modes = 0;
    if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &Count, &Modes) != ERROR_SUCCESS || !Count || !Modes)
        return 0;
    TArray<DISPLAYCONFIG_PATH_INFO> Paths;
    TArray<DISPLAYCONFIG_MODE_INFO> Details;
    Paths.SetNumUninitialized(Count);
    Details.SetNumUninitialized(Modes);
    if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &Count, Paths.GetData(), &Modes, Details.GetData(), nullptr) != ERROR_SUCCESS)
        return 0;
    int Hz = 0;
    for (UINT32 I = 0; I < Count; ++I)
    {
        const auto &Path = Paths[I];
        DISPLAYCONFIG_SOURCE_DEVICE_NAME Source{};
        Source.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
        Source.header.size = sizeof(Source);
        Source.header.adapterId = Path.sourceInfo.adapterId;
        Source.header.id = Path.sourceInfo.id;
        if (DisplayConfigGetDeviceInfo(&Source.header) != ERROR_SUCCESS ||
            FCString::Stricmp(Source.viewGdiDeviceName, Device) != 0)
            continue;
        // A cloned desktop can feed more than one target. Defer to its
        // common desktop mode if their refresh rates disagree.
        const int Rate = WholeHz(Path.targetInfo.refreshRate);
        if (!Rate || (Hz && Rate != Hz))
            return 0;
        Hz = Rate;
    }
    return Hz;
}
#endif

static int CurrentHz(void *Handle)
{
    if (!Handle)
        return 0;
#if PLATFORM_MAC
    const auto ID = static_cast<CGDirectDisplayID>(reinterpret_cast<UPTRINT>(Handle));
    if (CGDisplayModeRef Mode = CGDisplayCopyDisplayMode(ID))
    {
        const int Hz = FMath::RoundToInt(CGDisplayModeGetRefreshRate(Mode));
        CGDisplayModeRelease(Mode);
        if (Hz > 0)
            return Hz;
        // Variable-rate modes can omit a fixed frequency. Use the active
        // screen's ceiling for pacing, never as a measured delivery rate.
        return MainThreadReturn<int>(^{
            for (NSScreen *Candidate in NSScreen.screens)
                if ([Candidate.deviceDescription[@"NSScreenNumber"] unsignedIntValue] == ID)
                    return int(Candidate.maximumFramesPerSecond);
            return 0;
        });
    }
#elif PLATFORM_WINDOWS
    MONITORINFOEXW Monitor{};
    Monitor.cbSize = sizeof(Monitor);
    if (!GetMonitorInfoW(static_cast<HMONITOR>(Handle), &Monitor))
        return 0;
    if (const int Hz = PathHz(Monitor.szDevice))
        return Hz;
    DEVMODEW Mode{};
    Mode.dmSize = sizeof(Mode);
    if (EnumDisplaySettingsW(Monitor.szDevice, ENUM_CURRENT_SETTINGS, &Mode) && Mode.dmDisplayFrequency > 1)
        return int(Mode.dmDisplayFrequency);
#endif
    return 0;
}

int UQuestUserSettings::RefreshRate()
{
    const double Now = FPlatformTime::Seconds();
#if PLATFORM_WINDOWS
    void *Monitor = WindowMonitor();
#else
    const auto *Screen = CurrentScreen();
    void *Monitor = Screen ? Screen->NativeHandle : nullptr;
#endif
    if (Monitor != RateScreen || Now >= RefreshAfter)
    {
        const int Hz = CurrentHz(Monitor);
        if (Monitor != RateScreen || Hz != LastHz)
            ++RateRevision;
        RateScreen = Monitor;
        LastHz = Hz;
        RefreshAfter = Now + 2.;
    }
    return LastHz;
}

uint32 UQuestUserSettings::DisplayRevision()
{
    RefreshRate();
    return RateRevision;
}

int UQuestUserSettings::ForegroundLimit()
{
    if (GetFrameRateLimit() != MatchDisplay)
        return FMath::RoundToInt(Super::GetEffectiveFrameRateLimit());
    const int Hz = RefreshRate();
    return Hz > 0 ? Hz : 60;
}

float UQuestUserSettings::GetEffectiveFrameRateLimit()
{
    const float Limit = ForegroundLimit();
    AppliedHz = LastHz;
    Front = FApp::HasFocus();
    if (Front && InterpolationLimit > 0.f)
        return InterpolationLimit;
    if (Front || BackgroundFrameLimit <= 0)
        return Limit;
    return Limit > 0.f ? FMath::Min(Limit, float(BackgroundFrameLimit)) : BackgroundFrameLimit;
}

void UQuestUserSettings::FollowFocus(float RenderLimit)
{
    const bool Changed = InterpolationLimit != RenderLimit;
    InterpolationLimit = RenderLimit;
    const bool FocusChanged = FApp::HasFocus() != Front;
    if (FocusChanged)
        RefreshAfter = 0.;
    const bool Moved = GetFrameRateLimit() == MatchDisplay && AppliedHz != RefreshRate();
    if (Changed || Moved || FocusChanged)
        SetFrameRateLimitCVar(GetEffectiveFrameRateLimit());
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestGraphicsOutput, "Quest.Graphics.Output",
                                EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestGraphicsOutput::RunTest(const FString &Parameters)
{
#if PLATFORM_WINDOWS
    TestEqual(TEXT("Fractional desktop refresh"), WholeHz({119999, 1000}), 120);
    TestEqual(TEXT("NTSC mode"), WholeHz({60000, 1001}), 60);
    TestEqual(TEXT("Unknown frequency"), WholeHz({0, 0}), 0);
    TestEqual(TEXT("Unavailable denominator"), WholeHz({120, 0}), 0);
    TestEqual(TEXT("Default driver rate"), WholeHz({1, 1}), 0);
#endif
    using Format = EDisplayOutputFormat;
    const auto Extended = Format::HDR_ACES_1000nit_ScRGB;
    TestFalse(TEXT("Potential headroom alone"), HasHDROutput(false, true, true, Extended));
    TestFalse(TEXT("Waiting for the scene"), HasHDROutput(true, false, true, Extended));
    TestFalse(TEXT("Output disabled"), HasHDROutput(true, true, false, Extended));
    TestFalse(TEXT("Still in SDR"), HasHDROutput(true, true, true, Format::SDR_sRGB));
    TestFalse(TEXT("Linear capture"), HasHDROutput(true, true, true, Format::HDR_LinearEXR));
    TestTrue(TEXT("Active scRGB"), HasHDROutput(true, true, true, Extended));
    TestTrue(TEXT("Active PQ"), HasHDROutput(true, true, true, Format::HDR_ACES_2000nit_ST2084));
    return true;
}
#endif

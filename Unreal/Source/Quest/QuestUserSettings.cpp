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
#include "Async/Future.h"
#include "HAL/IConsoleManager.h"
#include "Rendering/SlateRenderer.h"
#include "RHICommandList.h"
#include "Windows/WindowsHWrapper.h"
#include <dxgi1_6.h>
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

#if PLATFORM_WINDOWS
static HMONITOR WindowMonitor();

// Match the window to the current DXGI output list that Unreal refreshes on
// WM_DISPLAYCHANGE. The swap chain can still point to an old DXGI factory.
static bool DesktopHDR(const FDisplayInformationArray &Displays, FIntRect Rect)
{
    const FDisplayInformation *Match = nullptr;
    for (const auto &Display : Displays)
        if (Display.DesktopCoordinates == Rect)
        {
            if (Match) // Ambiguous mirrored outputs.
                return false;
            Match = &Display;
        }
    return Match && Match->bHDRSupported;
}

static bool DesktopHDR(HMONITOR Screen)
{
    MONITORINFO Info{};
    Info.cbSize = sizeof(Info);
    if (!Screen || !GetMonitorInfoW(Screen, &Info))
        return false;
    const auto &R = Info.rcMonitor;
    FDisplayInformationArray Displays;
    RHIGetDisplaysInformation(Displays);
    return DesktopHDR(Displays, FIntRect(R.left, R.top, R.right, R.bottom));
}
#else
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

#endif

#if PLATFORM_WINDOWS
namespace
{
struct FPresented
{
    UPTRINT Chain = 0;
    uint32 Count = 0;
    DXGI_FORMAT Format = DXGI_FORMAT_UNKNOWN;
    bool Linear = false, PQ = false;
    UPTRINT Owner = 0;
    double At = 0.;

    bool Matches(EDisplayOutputFormat Output) const
    {
        using E = EDisplayOutputFormat;
        if (Output == E::HDR_ACES_1000nit_ScRGB || Output == E::HDR_ACES_2000nit_ScRGB)
            return Linear && Format == DXGI_FORMAT_R16G16B16A16_FLOAT;
        if (Output == E::HDR_ACES_1000nit_ST2084 || Output == E::HDR_ACES_2000nit_ST2084)
            return PQ && Format == DXGI_FORMAT_R10G10B10A2_UNORM;
        return false;
    }
};

// Query the chain that Slate actually uses. The engine owns format selection,
// resize, color space and Present. Never request a desktop change.
static FPresented ReadChain(FRHIViewport &Viewport, HWND Expected)
{
    auto *Chain = static_cast<IDXGISwapChain1 *>(Viewport.GetNativeSwapChain());
    TRefCountPtr<IDXGISwapChain4> DXGI;
    DXGI_SWAP_CHAIN_DESC1 Desc{};
    HWND Owner = nullptr;
    FPresented Result;
    if (!Chain || FAILED(Chain->GetHwnd(&Owner)) || !Owner || Owner != Expected ||
        FAILED(Chain->QueryInterface(IID_PPV_ARGS(DXGI.GetInitReference()))) ||
        FAILED(Chain->GetDesc1(&Desc)) || FAILED(Chain->GetLastPresentCount(&Result.Count)))
        return {};
    const auto CanPresent = [&](DXGI_COLOR_SPACE_TYPE Space) {
        UINT Support = 0;
        return SUCCEEDED(DXGI->CheckColorSpaceSupport(Space, &Support)) &&
               (Support & DXGI_SWAP_CHAIN_COLOR_SPACE_SUPPORT_FLAG_PRESENT) != 0;
    };
    Result.Chain = reinterpret_cast<UPTRINT>(Chain);
    Result.Owner = reinterpret_cast<UPTRINT>(Owner);
    Result.At = FPlatformTime::Seconds();
    Result.Format = Desc.Format;
    Result.Linear = CanPresent(DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709);
    Result.PQ = CanPresent(DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020);
    return Result;
}
// Read on the RHI queue, beside Present. Hold the viewport only for the
// duration of that command. Resize and teardown need exclusive ownership.
static TFuture<FPresented> SamplePresentation()
{
    const auto Promise = MakeShared<TPromise<FPresented>>();
    auto Future = Promise->GetFuture();
    if (WindowMonitor() && RHIGetInterfaceType() == ERHIInterfaceType::D3D12 && FSlateApplication::IsInitialized() &&
        FSlateApplication::Get().GetRenderer())
    {
        const auto Window = GEngine->GameViewport->GetWindow();
        const auto Renderer = FSlateApplication::Get().GetRenderer();
        const auto Owner = static_cast<HWND>(Window->GetNativeWindow()->GetOSWindowHandle());
        FViewportRHIRef Viewport = static_cast<FRHIViewport *>(Renderer->GetViewportResource(*Window));
        if (Viewport)
        {
            ENQUEUE_RENDER_COMMAND(QuestPresentation)([Viewport, Owner, Promise](FRHICommandListImmediate &List) {
                List.EnqueueLambda([Viewport, Owner, Promise](FRHICommandListImmediate &) {
                    Promise->SetValue(ReadChain(*Viewport.GetReference(), Owner));
                });
            });
            return Future;
        }
    }
    Promise->SetValue(FPresented{});
    return Future;
}
} // namespace

// Owned by a single HDR session. Replacing the session discards any outstanding
// reading. A compatible chain alone cannot show that it has presented a frame.
struct FQuestWindowsOutput
{
    TFuture<FPresented> Pending;
    FPresented Last;
    double CheckAfter = 0., FreshUntil = 0., RecoverBy = 0.;

    void Observe(FPresented Current)
    {
        const bool Advanced = Current.Chain && Current.Chain == Last.Chain && Current.Owner == Last.Owner &&
                              Current.Format == Last.Format && Current.Count > Last.Count;
        FreshUntil = Advanced ? Current.At + 1. : 0.;
        Last = Current;
    }

    void Poll(double Now)
    {
        if (Pending.IsValid() && Pending.IsReady())
            Observe(Pending.Consume());
        if (!Pending.IsValid() && Now >= CheckAfter)
        {
            Pending = SamplePresentation();
            CheckAfter = Now + .25;
        }
    }

    // A resize can interrupt an accepted session. Give the same screen a
    // chance to resume, but never extend the initial trial or a failed probe.
    bool LostOutput(bool Active, bool InFront, double Now)
    {
        if (Active || !InFront)
            RecoverBy = 0.;
        else if (RecoverBy == 0.)
            RecoverBy = Now + 5.;
        return RecoverBy != 0. && Now >= RecoverBy;
    }

    bool Presenting(UPTRINT Owner, double Now) const
    {
        return Owner && Owner == Last.Owner && Now < FreshUntil;
    }

    bool Ready(EDisplayOutputFormat Output, UPTRINT Owner, double Now) const
    {
        return Presenting(Owner, Now) && Last.Matches(Output);
    }
};
#endif

#if PLATFORM_WINDOWS && WITH_EDITOR
void UQuestUserSettings::LogOutput(const FString &Label)
{
    const auto *View = GEngine->GameViewport->Viewport;
    const auto Window = GEngine->GameViewport->GetWindow();
    const auto *Override = IConsoleManager::Get().FindConsoleVariable(TEXT("r.HDR.Display.OverrideOSMaxLuminance"));
    const auto *White = IConsoleManager::Get().FindConsoleVariable(TEXT("r.HDR.PaperWhite"));
    const auto Screen = WindowMonitor();
    UE_LOG(LogTemp, Display,
           TEXT("Quest output %s dx12 %d allowed %d screen %d desktop %d offered %d trial %d requested %d ")
           TEXT("enabled %d scene %d window %d ready %d gamma %.3f peak %.1f override %d white %.1f view %.1f"),
           *Label, int(RHIGetInterfaceType() == ERHIInterfaceType::D3D12), int(IsHDRAllowed()), int(Screen != nullptr),
           int(DesktopHDR(Screen)), int(CanUseHDR()), int(TestingHDR()), int(IsHDREnabled()), int(::IsHDREnabled()),
           int(View->GetSceneHDREnabled()), int(Window && Window->GetIsHDR()), int(HDRReady()), GEngine->DisplayGamma,
           HDRGetDisplayMaximumLuminance(), Override->GetInt(), White->GetFloat(), View->GetHDRPaperWhiteInNits());
    SamplePresentation().Next([Label](FPresented P) {
        UE_LOG(LogTemp, Display, TEXT("Quest swap %s active %d format %d linear %d pq %d count %u"),
               *Label, int(P.Chain != 0), int(P.Format), int(P.Linear), int(P.PQ), P.Count);
    });
}
#endif

bool UQuestUserSettings::CanUseHDR()
{
    if (!IsHDRAllowed() || !SupportsHDRDisplayOutput() || !FApp::CanEverRender() ||
        FParse::Param(FCommandLine::Get(), TEXT("RenderOffscreen")))
        return false;
    const double Now = FPlatformTime::Seconds();
#if PLATFORM_WINDOWS
    if (RHIGetInterfaceType() != ERHIInterfaceType::D3D12)
        return false;
    const auto Screen = WindowMonitor();
    if (!Screen)
        return false;
    if (Screen != LastScreen || Now >= ProbeAfter)
    {
        if (Screen != LastScreen && !IsHDREnabled())
            WindowsOutput.Reset();
        LastScreen = Screen;
        ActiveHeadroom = DesktopHDR(Screen);
        ProbeAfter = Now + 1.;
    }
    if (!ActiveHeadroom || IsHDREnabled())
        return ActiveHeadroom;
    // A layered or not-yet-presenting window cannot try HDR.
    if (!WindowsOutput)
        WindowsOutput = MakeShared<FQuestWindowsOutput>();
    WindowsOutput->Poll(Now);
    const auto Window = GEngine->GameViewport->GetWindow();
    const auto Owner = reinterpret_cast<UPTRINT>(Window->GetNativeWindow()->GetOSWindowHandle());
    return WindowsOutput->Presenting(Owner, Now);
#else
    const auto *Screen = CurrentScreen();
    if (!Screen || !Screen->NativeHandle)
        return false;
    if (Screen->NativeHandle != LastScreen || Now >= ProbeAfter)
    {
        LastScreen = Screen->NativeHandle;
        const auto Range = DisplayRange(*Screen);
        HasHeadroom = Range.Potential;
        ActiveHeadroom = Range.Active;
        ProbeAfter = Now + 1.;
    }
    return HasHeadroom;
#endif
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
    if (!View || !HasHDROutput(ActiveHeadroom, View->GetSceneHDREnabled(), ::IsHDREnabled(), View->GetDisplayOutputFormat()))
        return false;
#if PLATFORM_WINDOWS
    const auto Window = GEngine->GameViewport->GetWindow();
    if (!Window || !Window->GetIsHDR() || !WindowsOutput || !HDRScreen || HDRScreen != WindowMonitor())
        return false;
    const auto Owner = reinterpret_cast<UPTRINT>(Window->GetNativeWindow()->GetOSWindowHandle());
    return WindowsOutput->Ready(View->GetDisplayOutputFormat(), Owner, FPlatformTime::Seconds());
#else
    return true;
#endif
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
#if PLATFORM_WINDOWS
    WindowsOutput.Reset();
    if (HDRTrial)
        WindowsOutput = MakeShared<FQuestWindowsOutput>();
#endif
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
    if (!CanUseHDR() || LastScreen != HDRScreen || (HDRTrial && !FApp::HasFocus()))
    {
        PreviewHDR(false);
        return;
    }
    const double Now = FPlatformTime::Seconds();
#if PLATFORM_WINDOWS
    if (WindowsOutput)
    {
        WindowsOutput->Poll(Now);
        if (!HDRTrial)
        {
            if (WindowsOutput->LostOutput(HDRReady(), FApp::HasFocus(), Now))
                PreviewHDR(false);
            return;
        }
    }
#endif
    if (!HDRReady() && Now >= OutputDeadline)
        PreviewHDR(false);
}

void UQuestUserSettings::Keep()
{
    if (HDRTrial)
    {
#if PLATFORM_WINDOWS
        // Re-read this monitor before Keep, even during the one-second menu cache.
        ProbeAfter = 0.;
        if (!FApp::HasFocus())
            return;
#endif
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
#if PLATFORM_WINDOWS
    // Unreal can preload an old user's HDR switch before the window exists.
    if (!HDRScreen && IsHDREnabled())
        SetHDREnabled(false);
#endif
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
    const FIntRect Left(0, 0, 1920, 1080), Right(1920, 0, 3840, 1080);
    FDisplayInformationArray Displays;
    TestFalse(TEXT("No connected display"), DesktopHDR(Displays, Left));
    auto &First = Displays.AddDefaulted_GetRef();
    First.DesktopCoordinates = Left;
    First.bHDRSupported = false;
    auto &Second = Displays.AddDefaulted_GetRef();
    Second.DesktopCoordinates = Right;
    Second.bHDRSupported = true;
    TestFalse(TEXT("HDR on a different screen"), DesktopHDR(Displays, Left));
    TestTrue(TEXT("Window moved to HDR"), DesktopHDR(Displays, Right));
    auto &Mirror = Displays.AddDefaulted_GetRef();
    Mirror.DesktopCoordinates = Right;
    Mirror.bHDRSupported = true;
    TestFalse(TEXT("Ambiguous monitor"), DesktopHDR(Displays, Right));

    const auto Linear = EDisplayOutputFormat::HDR_ACES_1000nit_ScRGB;
    const auto PQ = EDisplayOutputFormat::HDR_ACES_2000nit_ST2084;
    FQuestWindowsOutput Output;
    auto Take = [&](FPresented Snapshot, double At) {
        Snapshot.At = At;
        Output.Observe(Snapshot);
    };
    FPresented P{1, 41, DXGI_FORMAT_R16G16B16A16_FLOAT, true, true, 7};
    Take(P, 1.);
    TestFalse(TEXT("No new present"), Output.Ready(Linear, 7, 1.1));
    ++P.Count;
    Take(P, 1.2);
    TestTrue(TEXT("Presented scRGB"), Output.Ready(Linear, 7, 1.3));
    TestFalse(TEXT("New window with same monitor"), Output.Ready(Linear, 8, 1.3));
    TestFalse(TEXT("Wrong buffer for PQ"), Output.Ready(PQ, 7, 1.3));
    TestFalse(TEXT("Stale measurement"), Output.Ready(Linear, 7, 2.4));
    P = {2, 43, DXGI_FORMAT_R10G10B10A2_UNORM, true, true, 7};
    Take(P, 3.);
    TestFalse(TEXT("New chain must present"), Output.Ready(PQ, 7, 3.1));
    P.PQ = false;
    ++P.Count;
    Take(P, 3.2);
    TestFalse(TEXT("Missing PQ present support"), Output.Ready(PQ, 7, 3.3));
    P.PQ = true;
    ++P.Count;
    Take(P, 3.4);
    TestTrue(TEXT("Presented PQ"), Output.Ready(PQ, 7, 3.5));
    Take(P, 3.6);
    TestFalse(TEXT("Stopped presenting"), Output.Ready(PQ, 7, 3.7));
    Take({}, 3.8);
    TestFalse(TEXT("Swap chain unavailable"), Output.Ready(PQ, 7, 3.9));
    TestFalse(TEXT("A resize can resume"), Output.LostOutput(false, true, 5.));
    TestFalse(TEXT("Presentation recovered"), Output.LostOutput(true, true, 6.));
    TestFalse(TEXT("A separate stall gets a new deadline"), Output.LostOutput(false, true, 11.));
    TestTrue(TEXT("A persistent stall must return to SDR"), Output.LostOutput(false, true, 16.));
    TestFalse(TEXT("Paused in the background"), Output.LostOutput(false, false, 40.));
    TestFalse(TEXT("Resuming in front"), Output.LostOutput(false, true, 50.));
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

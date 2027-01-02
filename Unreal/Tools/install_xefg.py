"""Adapt the optional MIT XeFG and XeLL UE wrappers in the pinned Intel package."""
from pathlib import Path

from install_xess import edit


def adapt_frames(root: Path):
    patch_latency(root)
    patch_presents(root)
    patch_frames(root)


def patch_frames(root: Path):
    # DXGI can choose its swap chain provider only at launch. Keep all
    # ordinary sessions (including the editor and checks) on the native path.
    module = root / "Source/XeFG/Private/XeFGModule.cpp"
    start = "check(XeSSCommon::IsNonValidationD3D12RHI());"
    registration = "XeFGViewExtension = FSceneViewExtensions::NewExtension<FXeFGViewExtension>"
    edit(module, [
        (start, start + """
    if (!IsRunningGame() || IsRunningCommandlet() || !FParse::Param(FCommandLine::Get(), TEXT("QuestXeFG")) ||
        FParse::Param(FCommandLine::Get(), TEXT("RenderOffScreen")) || CVarXeFGEnabled->GetInt() != 0)
        return false;"""),
        ("bool FXeFGModule::Init()", """#if XESS_ENGINE_WITH_XEFG_API
#include "RenderingThread.h"
#include "../../../../../Source/Quest/XeFGAdapter.inl"
#endif

bool FXeFGModule::Init()"""),
        (registration, """IModularFeatures::Get().RegisterModularFeature(FQuestXeFG::Name(), &QuestFrames);
    """ + registration),
        ("XeFGBackBufferHandler.Reset();", """if (XeFGViewExtension)
        IModularFeatures::Get().UnregisterModularFeature(FQuestXeFG::Name(), &QuestFrames);
    FlushRenderingCommands();
    XeFGBackBufferHandler.Reset();"""),
    ])
    tag = "XeFGRHIArguments.FrameID = GFrameNumberRenderThread;"
    edit(module.with_name("XeFGViewExtension.cpp"), [
        (tag, tag + "\n\tXeFGRHIArguments.bCameraCut = ViewInfo.bCameraCut;"),
    ])
    rhi = root / "Source/XeFGRHI"
    edit(rhi / "Public/XeFGRHI.h", [
        ("bool IsXeFGEnabled() const;", """bool IsXeFGEnabled() const;
    bool QuestEnabled() const { return bIsXeFGEnabledWithAPI; }
    void RequestQuestFrames(bool Enable)
    {
        bQuestRequested = Enable;
        if (!Enable && bIsXeFGEnabledWithAPI)
            SetXeFGEnabledWithTemporary(false, false);
    }
    bool QuestConfigured() const { return bQuestUI && bQuestPair; }"""),
        ("bool bGameViewportUsesXeFGSwapChain = false;", """bool bGameViewportUsesXeFGSwapChain = false;
    bool bQuestUI = false, bQuestPair = false, bQuestRequested = false;"""),
    ])
    ui = 'TEXT("r.XeFG.UICompositionState"),\n\t0,'
    rate = "xefgSwapChainSetNumInterpolatedFrames(XeFGSwapChainContext, MaxInterpolatedFrames);"
    composite = "xefgSwapChainSetUiCompositionState(XeFGSwapChainContext, State);"
    release = "CVarXeFGEnabled->OnChangedDelegate().RemoveAll(this);"
    skip = '\n\t{\n\t\tUE_LOG(LogXeFGRHI, Log, TEXT("Skip tagging XeFG back buffer'
    edit(rhi / "Private/XeFGRHI.cpp", [
        (ui, ui[:-2] + "1,"),
        # Only a live Quest field can request the proxy. Vendor console
        # overrides may veto it, but must never independently start it.
        ("return XeFGEnabled >= EXeFGEnabled_Min", "return bQuestRequested && XeFGEnabled >= EXeFGEnabled_Min"),
        ("SetXeFGEnabledWithTemporary(Enabled != EXeFGEnabled_Off, false);",
         "SetXeFGEnabledWithTemporary(bQuestRequested && Enabled != EXeFGEnabled_Off, false);"),
        ("if (!CVarXeFGEnabled->GetBool())" + skip, "if (!IsXeFGEnabled())" + skip),
        ("if (!CVarXeFGEnabled->GetBool())", "if (!IsXeFGEnabled())"),
        ("if (CVarXeFGMaxInterpolatedFrames->GetInt() == 0)", """if (Properties.maxSupportedInterpolations < 1)
        return false;
    if (CVarXeFGMaxInterpolatedFrames->GetInt() == 0)"""),
        (rate, rate + "\n\t\tbQuestPair = Result == XEFG_SWAPCHAIN_RESULT_SUCCESS && MaxInterpolatedFrames == 1;"),
        (composite, composite + "\n\tbQuestUI = Result == XEFG_SWAPCHAIN_RESULT_SUCCESS && VarValue == 1;"),
        (release, release + """
    CVarXeFGMaxInterpolatedFrames->OnChangedDelegate().RemoveAll(this);
    CVarXeFGUICompositionState->OnChangedDelegate().RemoveAll(this);"""),
    ])


def patch_latency(root: Path):
    """Adapt the MIT XeLL module in the pinned source tree. Uses install_xess.edit."""
    public = root / "Source/XeLL/Public"
    private = root / "Source/XeLL/Private"
    module = private / "XeLLModule.cpp"
    header = public / "XeLLModule.h"
    markers = private / "XeLLLatencyMarkers.cpp"

    def section(path, first, after, replacement):
        source = path.read_text(encoding="utf-8-sig")
        if source.count(first) != 1 or source.count(after) != 1:
            raise ValueError(f"Unexpected adapter source in {path.name} near {first}")
        start = source.index(first)
        edit(path, [(source[start:source.index(after, start)], replacement)])

    # Quest owns the switch. Never let an unrelated CVar change disable or
    # reconfigure other modular features. The caller drains rendering first.
    section(header, "\tint32 XeLLMode = 0;", "\t// Get the ptr of the XeLL context", """    bool bQuestBound = false;
    bool bQuestNeedsReset = false;
#endif
public:
    XELLCORE_API bool SetQuestLatency(bool bEnable);
    XELLCORE_API bool IsQuestLatencyActive() const;

""")
    edit(header, [
        (", public XeSSUnreal::XTSTickerObjectBase", ""),
        ("bool IsXeLLAvailable();", "bool IsXeLLAvailable() const;"),
        ("\nprivate:\n\t// Set XeLL mode, 0: off, 1: low latency enabled\n\tvoid SetXeLLMode(const uint32 Flags);", ""),
    ])
    edit(module, [
        ('#include "XeSSUnrealD3D12RHI.h"', '''#include "XeSSUnrealD3D12RHI.h"
#include "Windows/IDXGISwapchainProvider.h"
#include "Misc/CoreMisc.h"'''),
        ("\tObservedMaxTickRateHandlers.Empty();\n\tObservedLatencyMarkers.Empty();\n", ""),
        ("bool FXeLLModule::Init()", """// No provider may be installed at startup. After startup only XeFG's
// own proxy and this module's two optional handlers are allowed.
static bool QuestLatencyOwners(bool bStartup, IModularFeature* Limiter, IModularFeature* Marker)
{
    static const auto* Submission = IConsoleManager::Get().FindConsoleVariable(TEXT("r.D3D12.PresentOnSubmissionThread"));
    const auto Reflex = IPluginManager::Get().FindPlugin(TEXT("Reflex"));
    if (!Submission || Submission->GetInt() || (Reflex && Reflex->IsEnabled()) ||
        FModuleManager::Get().IsModuleLoaded(TEXT("Reflex")))
        return false;

    IModularFeatures::FScopedLockModularFeatureList Lock;
    auto& Features = IModularFeatures::Get();
    const auto Owns = [&Features](FName Name, IModularFeature* Expected)
    {
        return Features.GetModularFeatureImplementationCount(Name) == (Expected ? 1 : 0) &&
            (!Expected || Features.GetModularFeatureImplementation(Name, 0) == Expected);
    };
    if (!Owns(IMaxTickRateHandlerModule::GetModularFeatureName(), Limiter) ||
        !Owns(ILatencyMarkerModule::GetModularFeatureName(), Marker))
        return false;
    const FName Swap = IDXGISwapchainProvider::GetModularFeatureName();
    if (bStartup)
        return !Features.IsModularFeatureAvailable(Swap);
    return Features.GetModularFeatureImplementationCount(Swap) == 1 &&
        FCString::Strcmp(Features.GetModularFeature<IDXGISwapchainProvider>(Swap).GetProviderName(),
            TEXT("FXeFGDXGISwapChainProvider")) == 0;
}

bool FXeLLModule::Init()"""),
        ("\t// Check if libxell.dll can be loaded before proceeding", """    const TCHAR* Cmd = FCommandLine::Get();
    if (!IsInGameThread() || !IsRunningGame() || IsRunningCommandlet() ||
        !FParse::Param(Cmd, TEXT("QuestXeFG")) || FParse::Param(Cmd, TEXT("RenderOffScreen")) ||
        FParse::Param(Cmd, TEXT("XeFGDisabled")) || FParse::Param(Cmd, TEXT("XeFGOverrideSwapChainDisabled")) ||
        !QuestLatencyOwners(true, nullptr, nullptr))
        return false;"""),
    ])
    section(module, "void FXeLLModule::Deinit()", "int FXeLLModule::GetSDKVersion", """void FXeLLModule::Deinit()
{
    if (XeLLContext)
    {
        SetQuestLatency(false);
        XeLLLatencyMarker.Reset();
        XeLLMaxTickRateHandler.Reset();
        xellDestroyContext(XeLLContext);
        XeLLContext = nullptr;
    }
}

""")
    section(module, "void FXeLLModule::OnPostEngineInit()", "IMPLEMENT_MODULE(FXeLLModule, XeLLCore)", """void FXeLLModule::OnPostEngineInit()
{
    XeLLMaxTickRateHandler = MakeUnique<FXeLLMaxTickRateHandler>(XeLLContext);
    XeLLLatencyMarker = MakeUnique<FXeLLLatencyMarkers>(XeLLContext);
}

void* FXeLLModule::GetXeLLContext()
{
    return IsFeatureSupported() ? XeLLContext : nullptr;
}

bool FXeLLModule::IsXeLLAvailable() const
{
    return IsInGameThread() && CVarXeLLSupported->GetBool() && XeLLContext && !bQuestNeedsReset &&
        XeLLMaxTickRateHandler && XeLLMaxTickRateHandler->GetAvailable() &&
        XeLLLatencyMarker && XeLLLatencyMarker->GetAvailable() &&
        QuestLatencyOwners(false, bQuestBound ? XeLLMaxTickRateHandler.Get() : nullptr,
            bQuestBound ? XeLLLatencyMarker.Get() : nullptr);
}

bool FXeLLModule::IsQuestLatencyActive() const
{
    return bQuestBound && IsXeLLAvailable() && XeLLMaxTickRateHandler->GetEnabled() &&
        XeLLMaxTickRateHandler->GetFlags() == 1 && XeLLLatencyMarker->GetEnabled();
}

bool FXeLLModule::OnPreSetXeFGEnabled()
{
    return SetQuestLatency(true);
}

bool FXeLLModule::SetQuestLatency(bool bEnable)
{
    if (!IsInGameThread())
        return false;
    if (bEnable && bQuestBound)
        return IsQuestLatencyActive();
    if (!bEnable && !bQuestBound && !bQuestNeedsReset)
        return true;

    auto& Features = IModularFeatures::Get();
    const FName Limiter = IMaxTickRateHandlerModule::GetModularFeatureName();
    const FName Marker = ILatencyMarkerModule::GetModularFeatureName();
    if (bEnable)
    {
        if (!IsXeLLAvailable())
            return false;
        if (!XeLLMaxTickRateHandler->QuestSleepMode(true, 0))
        {
            bQuestNeedsReset = !XeLLMaxTickRateHandler->QuestSleepMode(false, 0);
            return false;
        }
        XeLLLatencyMarker->SetEnabled(true);
        Features.RegisterModularFeature(Limiter, XeLLMaxTickRateHandler.Get());
        Features.RegisterModularFeature(Marker, XeLLLatencyMarker.Get());
        bQuestBound = true;
        XeSSUnreal::SetWithCurrentPriority(*CVarXeLLEnabled, 1);
        if (IsQuestLatencyActive())
            return true;
        // Registration callbacks may have installed a competing provider.
    }
    if (bQuestBound)
    {
        Features.UnregisterModularFeature(Marker, XeLLLatencyMarker.Get());
        Features.UnregisterModularFeature(Limiter, XeLLMaxTickRateHandler.Get());
        XeLLLatencyMarker->SetEnabled(false);
        bQuestBound = false;
    }
    bQuestNeedsReset = !XeLLMaxTickRateHandler->QuestSleepMode(false, 0);
    XeSSUnreal::SetWithCurrentPriority(*CVarXeLLEnabled, 0);
    return !bEnable && !bQuestNeedsReset;
}

""")
    # A limiter that returns true suppresses Unreal's wait. Do so only on
    # a successful XeLL sleep, using Unreal's effective per-frame target.
    edit(public / "XeLLMaxTickRateHandler.h", [
        ("\tbool bWasEnabled = false;\n\tbool bProperDriverVersion = false;\n\tfloat MinimumInterval = -1.0f;",
         "    uint32 MinimumInterval = 0;"),
        ("\tuint32 LastCustomFlags = 0;\n", ""),
        ("bool HandleMaxTickRate(float DesiredMaxTickRate) override;",
         "bool HandleMaxTickRate(float DesiredMaxTickRate) override;\n    bool QuestSleepMode(bool Enable, uint32 Interval);"),
    ])
    limiter = private / "XeLLMaxTickRateHandler.cpp"
    edit(limiter, [
        ("bool FXeLLMaxTickRateHandler::GetAvailable()\n{\n\tif (DisableXeLLTickRateHandler != 0)",
         "bool FXeLLMaxTickRateHandler::GetAvailable()\n{\n\tif (DisableXeLLTickRateHandler != 0 || CVarXeLLMinIntervalUS.GetValueOnGameThread() != -1)"),
    ])
    section(limiter, "bool FXeLLMaxTickRateHandler::HandleMaxTickRate(", "\n\treturn false;\n}\n#endif", """bool FXeLLMaxTickRateHandler::QuestSleepMode(bool Enable, uint32 Interval)
{
    xell_sleep_params_t Requested{}, Actual{};
    Requested.bLowLatencyMode = Enable;
    Requested.minimumIntervalUs = Interval;
    auto Result = xellSetSleepMode(XeLLContext, &Requested);
    if (XESS_SUCCEEDED(Result))
        Result = xellGetSleepMode(XeLLContext, &Actual);
    const bool Applied = XESS_SUCCEEDED(Result) && Actual.bLowLatencyMode == Requested.bLowLatencyMode &&
        !Actual.bLowLatencyBoost && Actual.minimumIntervalUs == Interval;
    SetEnabled(Enable && Applied);
    SetFlags(bEnabled ? 1 : 0);
    MinimumInterval = Interval;
    if (!Applied)
        UE_LOG(LogMaxTickRateHandler, Warning, TEXT("Quest XeLL mode %d interval %u failed (%d)"), int(Enable), Interval, int(Result));
    return Applied;
}

bool FXeLLMaxTickRateHandler::HandleMaxTickRate(float DesiredMaxTickRate)
{
    if (!GetAvailable() || !GetEnabled() || GetFlags() != 1)
        return false;
    const uint32 Interval = DesiredMaxTickRate > 0 ? uint32(FMath::RoundToInt(1000000.f / DesiredMaxTickRate)) : 0;
    if (MinimumInterval != Interval && !QuestSleepMode(true, Interval))
        return false;
    const auto Result = xellSleep(XeLLContext, uint32(GFrameCounter));
    if (XESS_SUCCEEDED(Result))
        return true;
    SetEnabled(false);
    SetFlags(0);
    UE_LOG(LogMaxTickRateHandler, Warning, TEXT("Quest XeLL sleep failed (%d)"), int(Result));""")

    # Keep Intel's six required markers and per-frame ordering. A rejected
    # marker invalidates latency, and cannot produce a presentation receipt.
    edit(public / "XeLLLatencyMarkers.h", [
        ('#include "Tickable.h"', '#include "Tickable.h"\n#include "Misc/ScopeLock.h"\n#include <atomic>'),
        ("TArray<uint64> SentMarkersFrameNumbers;", """FCriticalSection QuestMarkerLock;
    uint64 QuestFirstSimulation = MAX_uint64;
    std::atomic<bool> QuestMarkerFailed{false};
    TArray<uint64> SentMarkersFrameNumbers;"""),
    ])
    section(markers, "\t// clear latency results when switch on and off", "\n}\n\nvoid FXeLLLatencyMarkers::Tick", "")
    edit(markers, [
        ("bool FXeLLLatencyMarkers::GetAvailable()\n{\n\tif (DisableXeLLLatencyMarkers != 0)",
         "bool FXeLLLatencyMarkers::GetAvailable()\n{\n\tif (DisableXeLLLatencyMarkers != 0 || QuestMarkerFailed.load() || AllowRepeatedMarkers)"),
        ("bEnabled = bInEnabled;", """bEnabled = bInEnabled;
    QuestFirstSimulation = MAX_uint64;"""),
        ("return bEnabled;", "return bEnabled && !QuestMarkerFailed.load();"),
        ("if (SentMarkersFrameNumbers[MarkerID] == MAX_uint64", """FScopeLock Guard(&QuestMarkerLock);
    // The player can enable generation mid-frame, after Simulation Start.
    // Ignore the previous frame's queued markers until a complete one begins.
    if (MarkerID == XELL_SIMULATION_START && QuestFirstSimulation == MAX_uint64)
        QuestFirstSimulation = FrameNumber;
    if (MarkerID >= XELL_MARKER_COUNT || (MarkerID != XELL_INPUT_SAMPLE && FrameNumber < QuestFirstSimulation))
        return false;
    if (SentMarkersFrameNumbers[MarkerID] == MAX_uint64"""),
        ("\t}\n\tFXeLLDelegates::OnPresentLatencyMarkerEnd.ExecuteIfBound(FrameNumber);", """        else
            FXeLLDelegates::OnPresentLatencyMarkerEnd.ExecuteIfBound(FrameNumber);
    }"""),
    ])
    for label in ("Sim Start", "Sim End", "Render Submit Start", "Render Submit End", "Present Start", "Present End"):
        warning = f'UE_LOG(LogLatencyMarkers, Warning, TEXT("XeLL Add Latency Markers: [{label}] failed,'
        edit(markers, [(warning, "QuestMarkerFailed.store(true);\n            " + warning)])

def patch_presents(root: Path):
    """Read SDK submissions from the game swap chain. These are not physical scanouts."""
    rhi = root / "Source/XeFGRHI"
    wrapper = "class XEFGRHI_API FXeFGRHI\n"
    callback = "void OnXeLLPresentLatencyMarkerEnd(uint64);"
    target = "uint32 TargetFrameID = 0;"
    edit(rhi / "Public/XeFGRHI.h", [
        (wrapper, """struct FQuestPresentCounts
{
    uint64 Submitted = 0, Presented = 0, Generated = 0, Failed = 0, Missing = 0, Duplicate = 0, Disabled = 0;
};

""" + wrapper),
        (callback, callback + """
    void QuestGamePresent(uint64 Marker, uint32 FrameID);
    FQuestPresentCounts ReadQuestPresents() const;"""),
        (target, """mutable FCriticalSection QuestGuard;
    FQuestPresentCounts QuestCounts;
    // Only the RHI queue accesses the remaining fields.
    TOptional<uint64> QuestPending, QuestLast;
    TOptional<uint32> QuestLastID;
    bool bQuestTagsValid = false, bQuestBackBuffer = false;
    """ + target),
    ])

    # Intel already filters this callback to the exact game window. Slate sends
    # the frame counter to XeLL, while the XeFG tags use the render frame number.
    back_buffer = "const XeSSUnreal::XTextureRHIRef InBackBuffer = XeSSUnreal::GetBackBufferResource(InParam);"
    edit(root / "Source/XeFG/Private/XeFGBackBufferHandler.cpp", [
        (back_buffer, """if (XeFGRHI.IsXeFGEnabled())
        FRHICommandListExecutor::GetImmediateCommandList().EnqueueLambda(
        [RHI = &XeFGRHI, Marker = GFrameCounterRenderThread, ID = GFrameNumberRenderThread](FRHICommandListImmediate&)
        {
            RHI->QuestGamePresent(Marker, ID);
        });
    """ + back_buffer),
    ])

    start = "TagConstants(Arguments);"
    end = "void FXeFGRHI::OnXeLLPresentLatencyMarkerEnd(uint64 FrameNumber)"
    query = "xefg_swapchain_result_t Result = xefgSwapChainGetLastPresentStatus(XeFGSwapChainContext, &PresentStatus);"
    errors = ['UE_LOG(LogXeFGRHI, Warning, TEXT("Failed to ' + what for what in (
        "tag XeFG swap chain frame constants,", "tag XeFG swap chain frame resource,",
        "tag XeFG swap chain back buffer,", "set XeFG swap chain present ID,")]
    edit(rhi / "Private/XeFGRHI.cpp", [
        ('#include "XeFGRHI.h"', '#include "XeFGRHI.h"\n#include "Misc/ScopeLock.h"'),
        ("if (!bIsXeFGEnabledWithAPI && IsXeFGEnabled())", "if (!bIsXeFGEnabledWithAPI && IsXeFGEnabled() && bQuestTagsValid)"),
        (start, "bQuestTagsValid = true;\n    " + start),
        *((line, "bQuestTagsValid = false;\n        " + line) for line in errors),
        ("ResData.type = XEFG_SWAPCHAIN_RES_BACKBUFFER;", """bQuestBackBuffer = FrameID == TargetFrameID && bTargetFrameHandled;
    ResData.type = XEFG_SWAPCHAIN_RES_BACKBUFFER;"""),
        (end, """FQuestPresentCounts FXeFGRHI::ReadQuestPresents() const
{
    FScopeLock Lock(&QuestGuard);
    return QuestCounts;
}

void FXeFGRHI::QuestGamePresent(uint64 Marker, uint32 FrameID)
{
    if (QuestPending.IsSet())
    {
        FScopeLock Lock(&QuestGuard);
        ++QuestCounts.Missing;
    }
    QuestPending = Marker;
    bQuestTagsValid &= FrameID == TargetFrameID;
    bQuestBackBuffer = false;
}

""" + end),
        ("xefg_swapchain_present_status_t PresentStatus;", "xefg_swapchain_present_status_t PresentStatus{};"),
        # Avoid the two upstream single-sample FPS extrapolations. The
        # Quest counter reads submitted frames over a shared wall interval.
        ("SET_FLOAT_STAT(STAT_XeFGAverageFPS, GAverageFPS * FramesPresented);", ""),
        ("GXeFGAverageFPS = GAverageFPS * FramesPresented;", "GXeFGAverageFPS = GAverageFPS;"),
        (query, query + """
    if (QuestPending.IsSet() && QuestPending.GetValue() == FrameNumber)
    {
        QuestPending.Reset();
        FScopeLock Lock(&QuestGuard);
        const auto NoPair = [](xefg_swapchain_result_t Status)
        {
            return Status == XEFG_SWAPCHAIN_RESULT_WARNING_MISSING_PRESENT_STATUS ||
                   Status == XEFG_SWAPCHAIN_RESULT_WARNING_TOO_FEW_FRAMES ||
                   Status == XEFG_SWAPCHAIN_RESULT_WARNING_RESOURCE_SIZES_MISMATCH;
        };
        if (QuestLast.IsSet() && FrameNumber <= QuestLast.GetValue())
            ++QuestCounts.Duplicate;
        else if (NoPair(Result))
            ++QuestCounts.Missing;
        else if (XESS_FAILED(Result))
            ++QuestCounts.Failed;
        else if (!PresentStatus.isFrameGenEnabled)
            ++QuestCounts.Disabled;
        else if (NoPair(PresentStatus.frameGenResult))
            ++QuestCounts.Missing;
        else if (!bQuestTagsValid || !bQuestBackBuffer || XESS_FAILED(PresentStatus.frameGenResult) ||
                 !PresentStatus.framesPresented || PresentStatus.framesPresented > 2)
            ++QuestCounts.Failed;
        else if (QuestLastID.IsSet() && QuestLastID.GetValue() == TargetFrameID)
            ++QuestCounts.Duplicate;
        else
        {
            QuestLastID = TargetFrameID;
            ++QuestCounts.Submitted;
            QuestCounts.Presented += PresentStatus.framesPresented;
            QuestCounts.Generated += PresentStatus.framesPresented - 1;
        }
        QuestLast = FMath::Max(QuestLast.Get(0), FrameNumber);
        bQuestTagsValid = false;
    }"""),
        # The stock assertion also aborts on the SDK's missing-status warning.
        ("check(false);", """if (Result != XEFG_SWAPCHAIN_RESULT_WARNING_MISSING_PRESENT_STATUS)
            UE_LOG(LogXeFGRHI, Warning, TEXT("XeFG present status unavailable: %d"), int(Result));"""),
    ])

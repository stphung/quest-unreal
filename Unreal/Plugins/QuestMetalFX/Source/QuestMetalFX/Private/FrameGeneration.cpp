#include "FrameGeneration.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "IMetalDynamicRHI.h"
#include "Mac/CocoaThread.h"
#include "RenderGraphBuilder.h"
#include "Rendering/SlateRenderer.h"
#include "SceneView.h"
#include "Slate/SlateViewportProvider.h"
#include "Widgets/SWindow.h"
#import <MetalFX/MetalFX.h>
#import <QuartzCore/QuartzCore.h>

namespace QuestMetal::Frames
{
static TAutoConsoleVariable<int32> Available(TEXT("Quest.MetalFX.FrameAvailable"), 0,
    TEXT("MetalFX frame interpolation is supported on this device."), ECVF_ReadOnly);
static TAutoConsoleVariable<int32> Requested(TEXT("Quest.MetalFX.Generate"), 0,
    TEXT("Insert MetalFX frames during foreground play."));
static TAutoConsoleVariable<int32> Rate(TEXT("Quest.MetalFX.GeneratedFPS"), 0,
    TEXT("Generated images confirmed on screen per second."), ECVF_ReadOnly);

// Completion handlers may outlive the window. Only these counters cross back
// to the game thread. A GPU completion alone says nothing about display.
struct FDelivery
{
    std::atomic<int> Shown{0}, Pending{0};
    std::atomic<bool> Failed{false};
};

static bool Fits(id<MTLTexture> A, id<MTLTexture> B)
{
    return A && B && A.width == B.width && A.height == B.height && A.pixelFormat == B.pixelFormat;
}

static id<MTLTexture> Texture(id<MTLTexture> Source)
{
    auto *Spec = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:Source.pixelFormat
                                  width:Source.width height:Source.height mipmapped:NO];
    Spec.storageMode = MTLStorageModePrivate;
    Spec.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite | MTLTextureUsageRenderTarget;
    return [Source.device newTextureWithDescriptor:Spec];
}

struct FGenerator
{
    CAMetalLayer *Layer;
    const SWindow *Window = nullptr;
    TSharedRef<FDelivery> Delivery;
    id Interpolator = nil;
    id<MTLTexture> Depth = nil, Motion = nil, World = nil, Previous = nil, HUD = nil, Middle = nil;
    FCamera Camera{};
    bool InputsReady = false, WorldReady = false, History = false;
    uint32 InputFrame = 0;

    FGenerator(CAMetalLayer *InLayer, TSharedRef<FDelivery> InDelivery) : Layer(InLayer), Delivery(InDelivery) {}
    ~FGenerator()
    {
        [Interpolator release];
        [Depth release];
        [Motion release];
        [World release];
        [Previous release];
        [HUD release];
        [Middle release];
        [Layer release];
    }

    void Capture(id<MTLCommandQueue> Queue, id<MTLTexture> Scene)
    {
        if (!InputsReady || !Scene || Scene.width != Depth.width || Scene.height != Depth.height)
            return;
        if (!World)
        {
            World = Texture(Scene);
            Previous = Texture(Scene);
            HUD = Texture(Scene);
            Middle = Texture(Scene);
            if (!World || !Previous || !HUD || !Middle)
                Delivery->Failed = true;
        }
        if (!Fits(World, Scene) || Delivery->Failed)
            return;
        auto Buffer = [Queue commandBuffer];
        auto Copy = [Buffer blitCommandEncoder];
        [Copy copyFromTexture:Scene toTexture:World];
        [Copy endEncoding];
        [Buffer commit];
        WorldReady = true;
    }

    void Present(id<MTLCommandQueue> Queue, id<MTLTexture> Back, uint32 Frame)
    {
        const bool Ready = InputsReady && WorldReady && Frame == InputFrame && Fits(World, Back) &&
            !Delivery->Failed && Camera.DeltaSeconds > 0 && Camera.NearPlane > 0 &&
            Back.width == Layer.drawableSize.width && Back.height == Layer.drawableSize.height &&
            Back.pixelFormat == Layer.pixelFormat && Layer.displaySyncEnabled && !Back.framebufferOnly;
        InputsReady = WorldReady = false;
        const bool Reset = !History || Camera.Reset || Camera.DeltaSeconds > 1.f / 15.f;
        History = false;
        if (!Ready || Delivery->Pending >= 2)
            return;

        if (@available(macOS 26.0, *))
        {
            if (!Interpolator)
            {
                auto *Desc = [MTLFXFrameInterpolatorDescriptor new];
                Desc.inputWidth = Desc.outputWidth = Back.width;
                Desc.inputHeight = Desc.outputHeight = Back.height;
                Desc.colorTextureFormat = Desc.outputTextureFormat = Desc.uiTextureFormat = Back.pixelFormat;
                Desc.depthTextureFormat = Depth.pixelFormat;
                Desc.motionTextureFormat = Motion.pixelFormat;
                Interpolator = [Desc newFrameInterpolatorWithDevice:Queue.device];
                [Desc release];
                if (!Interpolator)
                {
                    Delivery->Failed = true;
                    return;
                }
            }
            auto Buffer = [Queue commandBuffer];
            auto Blit = [Buffer blitCommandEncoder];
            [Blit copyFromTexture:Back toTexture:HUD];
            if (Reset)
                [Blit copyFromTexture:World toTexture:Previous];
            [Blit endEncoding];

            id<MTLFXFrameInterpolator> FX = Interpolator;
            FX.colorTexture = World;
            FX.prevColorTexture = Previous;
            FX.outputTexture = Middle;
            FX.uiTexture = HUD;
            FX.uiTextureComposited = YES;
            FX.depthTexture = Depth;
            FX.motionTexture = Motion;
            FX.fieldOfView = Camera.VerticalDegrees;
            FX.aspectRatio = float(Back.width) / Back.height;
            FX.nearPlane = Camera.NearPlane;
            FX.farPlane = 1.e6f;
            FX.depthReversed = YES;
            FX.deltaTime = Camera.DeltaSeconds;
            FX.shouldResetHistory = Reset;
            FX.motionVectorScaleX = FX.motionVectorScaleY = 1.f;
            FX.jitterOffsetX = Camera.Jitter.X;
            FX.jitterOffsetY = Camera.Jitter.Y;
            [FX encodeToCommandBuffer:Buffer];

            const auto Counts = Delivery;
            // UE already owns the real drawable. Take only the in-between one,
            // on the same queue, before UE schedules its normal presentation.
            if (!Reset)
            {
                const double Start = CACurrentMediaTime();
                id<CAMetalDrawable> Image = [Layer nextDrawable];
                if (Fits(Image.texture, Middle) && CACurrentMediaTime() - Start < 1. / 60.)
                {
                    auto Copy = [Buffer blitCommandEncoder];
                    [Copy copyFromTexture:Middle toTexture:Image.texture];
                    [Copy endEncoding];
                    ++Counts->Pending;
                    [Image addPresentedHandler:^(id<MTLDrawable> Shown) {
                        if (Shown.presentedTime > 0.)
                            ++Counts->Shown;
                        --Counts->Pending;
                    }];
                    [Buffer presentDrawable:Image];
                }
            }
            [Buffer addCompletedHandler:^(id<MTLCommandBuffer> Done) {
                if (Done.status != MTLCommandBufferStatusCompleted)
                    Counts->Failed = true;
            }];
            [Buffer commit];
            Swap(Previous, World);
            History = true;
        }
    }
};

// Changes to the window and session are ordered with the view family on the
// render thread. RHIRunOnQueue(..., true) waits for submission, never readback.
static TSharedPtr<FGenerator> Active;

void CaptureInputs(id<MTLCommandBuffer> Buffer, id<MTLTexture> Depth, id<MTLTexture> Motion, FCamera Camera)
{
    if (!Active || Active->Delivery->Failed || !Depth || !Motion || Depth.width > 1920 || Depth.height > 1080)
        return;
    auto &G = *Active;
    G.InputsReady = G.WorldReady = false;
    if (!G.Depth)
    {
        G.Depth = Texture(Depth);
        G.Motion = Texture(Motion);
        if (!G.Depth || !G.Motion)
            G.Delivery->Failed = true;
    }
    if (!Fits(G.Depth, Depth) || !Fits(G.Motion, Motion))
        return;
    auto Copy = [Buffer blitCommandEncoder];
    [Copy copyFromTexture:Depth toTexture:G.Depth];
    [Copy copyFromTexture:Motion toTexture:G.Motion];
    [Copy endEncoding];
    // The render thread waits here for submission. Don't present an old
    // scene when the next viewport draw skips the temporal pass.
    G.InputFrame = GFrameNumberRenderThread;
    G.Camera = Camera;
    G.InputsReady = true;
}

BEGIN_SHADER_PARAMETER_STRUCT(FWorldCopy, )
    RDG_TEXTURE_ACCESS(Scene, ERHIAccess::CopySrc)
END_SHADER_PARAMETER_STRUCT()

void CaptureWorld(FRDGBuilder &Graph, FSceneViewFamily &Family)
{
    if (!Active || !Family.bIsMainViewFamily || !Family.RenderTarget)
        return;
    auto *Source = Family.RenderTarget->GetRenderTargetTexture(Graph);
    if (!Source)
        return;
    auto *Params = Graph.AllocParameters<FWorldCopy>();
    Params->Scene = Source;
    Graph.AddPass(RDG_EVENT_NAME("Quest world before HUD"), Params,
        ERDGPassFlags::Copy | ERDGPassFlags::NeverCull | ERDGPassFlags::NeverParallel,
        [Source](FRHICommandListImmediate &List) {
            List.ImmediateFlush(EImmediateFlushType::FlushRHIThread);
            auto Scene = (id<MTLTexture>)Source->GetRHI()->GetNativeResource();
            GetIMetalDynamicRHI()->RHIRunOnQueue([Scene](MTL::CommandQueue *Queue) {
                @autoreleasepool
                {
                    Active->Capture((id<MTLCommandQueue>)Queue, Scene);
                }
            }, true);
        });
}

static void BackBuffer(SWindow &Window, ISlateViewportProvider &Provider)
{
    if (!Active || &Window != Active->Window)
        return;
    auto &List = FRHICommandListImmediate::Get();
    List.ImmediateFlush(EImmediateFlushType::FlushRHIThread);
    auto *Resource = Provider.GetBackBufferResource();
    auto Back = Resource ? (id<MTLTexture>)Resource->GetNativeResource() : nil;
    GetIMetalDynamicRHI()->RHIRunOnQueue([Back, Frame = GFrameNumberRenderThread](MTL::CommandQueue *Queue) {
        @autoreleasepool
        {
            Active->Present((id<MTLCommandQueue>)Queue, Back, Frame);
        }
    }, true);
}

// Game thread only.
static FDelegateHandle Handle;
static TWeakPtr<SWindow> Current;
static FIntPoint Size;
static TSharedPtr<FDelivery> Counts;
static double LastSample, LastDelivery;

static void Reset()
{
    if (!Counts)
        return;
    Counts.Reset();
    Current.Reset();
    Rate.AsVariable()->Set(0, ECVF_SetByCode);
    ENQUEUE_RENDER_COMMAND(StopQuestFrames)([](FRHICommandListImmediate &) { Active.Reset(); });
}

void Update(bool TemporalView)
{
    if (!TemporalView || !Requested.GetValueOnGameThread() || !Available.GetValueOnGameThread() ||
        !GEngine || !GEngine->GameViewport)
        return Reset();
    auto *Viewport = GEngine->GameViewport.Get();
    const auto Window = Viewport->GetWindow();
    if (!Viewport->Viewport || !Window || !Window->GetNativeWindow())
        return Reset();
    const double Now = FPlatformTime::Seconds();
    if (Counts && Current.Pin() == Window && Size == Viewport->Viewport->GetSizeXY())
    {
        if (Now - LastSample >= 1.)
        {
            const int Delivered = Counts->Shown.exchange(0);
            if (Delivered)
                LastDelivery = Now;
            Rate.AsVariable()->Set(FMath::RoundToInt32(Delivered / (Now - LastSample)), ECVF_SetByCode);
            LastSample = Now;
        }
        if (!Counts->Failed && Now - LastDelivery < 4.)
            return;
        UE_LOG(LogTemp, Warning, TEXT("Quest MetalFX interpolation stopped. Failed or no display confirmations."));
        Available.AsVariable()->Set(0, ECVF_SetByCode);
        return Reset();
    }
    Reset();
    auto *Native = (NSWindow *)Window->GetNativeWindow()->GetOSWindowHandle();
    CAMetalLayer *Layer = MainThreadReturn<CAMetalLayer *>(^{
        CALayer *View = Native.contentView.layer;
        return [View isKindOfClass:[CAMetalLayer class]] ? (CAMetalLayer *)[View retain] : (CAMetalLayer *)nil;
    });
    if (!Layer)
    {
        Available.AsVariable()->Set(0, ECVF_SetByCode);
        return;
    }
    Current = Window;
    Size = Viewport->Viewport->GetSizeXY();
    LastSample = LastDelivery = Now;
    Counts = MakeShared<FDelivery>();
    auto Generator = MakeShared<FGenerator>(Layer, Counts.ToSharedRef());
    Generator->Window = Window.Get();
    ENQUEUE_RENDER_COMMAND(StartQuestFrames)([Generator](FRHICommandListImmediate &) { Active = Generator; });
}

void Start(id<MTLDevice> Device)
{
    if (@available(macOS 26.0, *))
    {
        const TCHAR *Args = FCommandLine::Get();
        if (![MTLFXFrameInterpolatorDescriptor supportsDevice:Device] || !FSlateApplication::IsInitialized() ||
            FParse::Param(Args, TEXT("RenderOffscreen")) || FParse::Param(Args, TEXT("MetalOffscreenOnly")) ||
            FParse::Param(Args, TEXT("MetalIntermediateBackBuffer")))
            return;
        auto *Renderer = FSlateApplication::Get().GetRenderer();
        if (Renderer)
        {
            Handle = Renderer->OnBackBufferReadyToPresent().AddStatic(&BackBuffer);
            Available.AsVariable()->Set(1, ECVF_SetByCode);
        }
    }
}

void Stop()
{
    if (Handle.IsValid() && FSlateApplication::IsInitialized())
    {
        if (auto *Renderer = FSlateApplication::Get().GetRenderer())
            Renderer->OnBackBufferReadyToPresent().Remove(Handle);
    }
    Reset();
}
}

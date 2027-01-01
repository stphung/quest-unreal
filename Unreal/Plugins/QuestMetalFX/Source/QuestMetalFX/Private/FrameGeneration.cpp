#include "FrameGeneration.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "IMetalDynamicRHI.h"
#include "Mac/CocoaThread.h"
#include "RenderGraphBuilder.h"
#include "Rendering/SlateRenderer.h"
#include "RenderGraphUtils.h"
#include "ScreenPass.h"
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
    TEXT("Active screen refresh in Hz. 0 stops generation. -1 pauses after lost delivery."));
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

static id<MTLTexture> Texture(id<MTLTexture> Source, FIntPoint Size)
{
    auto *Spec = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:Source.pixelFormat
                                  width:Size.X height:Size.Y mipmapped:NO];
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
    id<MTLTexture> Depth = nil, Motion = nil;
    TRefCountPtr<IPooledRenderTarget> World, Previous;
    FIntRect Region{0, 0, 0, 0};
    int Refresh = 0;
    MTLPixelFormat ColorFormat = MTLPixelFormatInvalid;
    FCamera Camera{};
    bool InputsReady = false, History = false, Show = false;
    uint32 InputFrame = 0;

    FGenerator(CAMetalLayer *InLayer, TSharedRef<FDelivery> InDelivery) : Layer(InLayer), Delivery(InDelivery) {}
    ~FGenerator()
    {
        [Interpolator release];
        [Depth release];
        [Motion release];
        [Layer release];
    }

    void Encode(id<MTLCommandQueue> Queue, id<MTLTexture> Scene, id<MTLTexture> Before,
                id<MTLTexture> HUD, id<MTLTexture> Middle)
    {
        const bool Reset = !History || Camera.Reset || Camera.DeltaSeconds > .1f;
        History = false;
        if (!Fits(Scene, Before) || !Fits(Scene, HUD) || !Fits(Scene, Middle) ||
            Scene.width < Depth.width || Scene.height < Depth.height)
            return;
        if (@available(macOS 26.0, *))
        {
            if (Interpolator && ColorFormat != Scene.pixelFormat)
            {
                [Interpolator release];
                Interpolator = nil;
                return;
            }
            if (!Interpolator)
            {
                ColorFormat = Scene.pixelFormat;
                auto *Desc = [MTLFXFrameInterpolatorDescriptor new];
                Desc.inputWidth = Depth.width;
                Desc.outputWidth = Scene.width;
                Desc.inputHeight = Depth.height;
                Desc.outputHeight = Scene.height;
                Desc.colorTextureFormat = Desc.outputTextureFormat = Desc.uiTextureFormat = Scene.pixelFormat;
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
            id<MTLFXFrameInterpolator> FX = Interpolator;
            FX.colorTexture = Scene;
            FX.prevColorTexture = Reset ? Scene : Before;
            FX.outputTexture = Middle;
            FX.uiTexture = HUD;
            FX.uiTextureComposited = YES;
            FX.depthTexture = Depth;
            FX.motionTexture = Motion;
            FX.fieldOfView = Camera.VerticalDegrees;
            FX.aspectRatio = float(Scene.width) / Scene.height;
            FX.nearPlane = Camera.NearPlane;
            FX.farPlane = 1.e6f;
            FX.depthReversed = YES;
            FX.deltaTime = Camera.DeltaSeconds;
            FX.shouldResetHistory = Reset;
            // Prepare.usf produces motion in input pixels. MetalFX follows it
            // into the previous full-size colour image.
            FX.motionVectorScaleX = float(Scene.width) / Depth.width;
            FX.motionVectorScaleY = float(Scene.height) / Depth.height;
            FX.jitterOffsetX = Camera.Jitter.X;
            FX.jitterOffsetY = Camera.Jitter.Y;
            [FX encodeToCommandBuffer:Buffer];

            const auto Counts = Delivery;
            [Buffer addCompletedHandler:^(id<MTLCommandBuffer> Done) {
                if (Done.status != MTLCommandBufferStatusCompleted)
                    Counts->Failed = true;
            }];
            [Buffer commit];
            FX.colorTexture = nil;
            FX.prevColorTexture = nil;
            FX.uiTexture = nil;
            FX.outputTexture = nil;
            History = true;
            Show = !Reset;
        }
    }

    void Present(id<MTLCommandQueue> Queue, id<MTLTexture> Back, id<MTLTexture> Image)
    {
        if (!Show || !Back || !Image || Back.pixelFormat != Image.pixelFormat ||
            Back.width != Layer.drawableSize.width || Back.height != Layer.drawableSize.height ||
            Back.pixelFormat != Layer.pixelFormat || !Layer.displaySyncEnabled || Back.framebufferOnly ||
            Image.width != Region.Width() || Image.height != Region.Height() ||
            Back.width < Region.Max.X || Back.height < Region.Max.Y)
            return;

        // UE owns the real drawable. Use one more on the same synchronized
        // layer. Outside the camera rect keep all pixels, including the HUD.
        const double Start = CACurrentMediaTime();
        id<CAMetalDrawable> Drawable = [Layer nextDrawable];
        // The original frame follows this work on the same queue. A GPU-bound
        // scene may need more than one refresh to free a drawable. Skip a
        // stale image if acquisition consumed most of a render interval.
        const double Budget = FMath::Clamp(.75 * Camera.DeltaSeconds, 1. / Refresh, .05);
        if (!Fits(Drawable.texture, Back) || CACurrentMediaTime() - Start >= Budget)
            return;
        auto Buffer = [Queue commandBuffer];
        auto Copy = [Buffer blitCommandEncoder];
        if (Image.width != Back.width || Image.height != Back.height)
            [Copy copyFromTexture:Back toTexture:Drawable.texture];
        [Copy copyFromTexture:Image sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0)
                   sourceSize:MTLSizeMake(Image.width, Image.height, 1)
                    toTexture:Drawable.texture destinationSlice:0 destinationLevel:0
            destinationOrigin:MTLOriginMake(Region.Min.X, Region.Min.Y, 0)];
        [Copy endEncoding];
        const auto Counts = Delivery;
        ++Counts->Pending;
        [Drawable addPresentedHandler:^(id<MTLDrawable> Shown) {
            if (Shown.presentedTime > 0.)
                ++Counts->Shown;
            --Counts->Pending;
        }];
        [Buffer presentDrawable:Drawable];
        [Buffer commit];
    }
};

// Changes to the window and session are ordered with the view family on the
// render thread. RHIRunOnQueue(..., true) waits for submission, never readback.
static TSharedPtr<FGenerator> Active;

void CaptureInputs(id<MTLCommandBuffer> Buffer, id<MTLTexture> Depth, id<MTLTexture> Motion, FIntPoint Content, FCamera Camera)
{
    if (!Active || Active->Delivery->Failed || !Depth || !Motion)
        return;
    auto &G = *Active;
    G.InputsReady = false;
    if (Content.X <= 0 || Content.Y <= 0 || Depth.width < Content.X || Depth.height < Content.Y ||
        Motion.width < Content.X || Motion.height < Content.Y)
        return;
    if (!G.Depth || G.Depth.width != Content.X || G.Depth.height != Content.Y)
    {
        [G.Interpolator release];
        G.Interpolator = nil;
        G.History = false;
        [G.Depth release];
        [G.Motion release];
        G.Depth = Texture(Depth, Content);
        G.Motion = Texture(Motion, Content);
        if (!G.Depth || !G.Motion)
        {
            G.Delivery->Failed = true;
            return;
        }
    }
    auto Copy = [Buffer blitCommandEncoder];
    const auto Origin = MTLOriginMake(0, 0, 0);
    const auto Area = MTLSizeMake(Content.X, Content.Y, 1);
    [Copy copyFromTexture:Depth sourceSlice:0 sourceLevel:0 sourceOrigin:Origin sourceSize:Area
                toTexture:G.Depth destinationSlice:0 destinationLevel:0 destinationOrigin:Origin];
    [Copy copyFromTexture:Motion sourceSlice:0 sourceLevel:0 sourceOrigin:Origin sourceSize:Area
                toTexture:G.Motion destinationSlice:0 destinationLevel:0 destinationOrigin:Origin];
    [Copy endEncoding];
    // The render thread waits here for submission. Don't present an old
    // scene when the next viewport draw skips the temporal pass.
    G.InputFrame = GFrameNumberRenderThread;
    G.Camera = Camera;
    G.InputsReady = true;
}

// The Metal swap chain uses BGR10_XR_sRGB for extended range on Apple
// silicon. Let Unreal sample it into linear FP16 and render back into XR.
// Identical formats take the hardware copy path, including cropped SDR.
static FRDGTextureRef Convert(FRDGBuilder &Graph, FRDGTextureRef Source, FIntRect Rect, EPixelFormat Format)
{
    auto *Result = Graph.CreateTexture(FRDGTextureDesc::Create2D(Rect.Size(), Format, FClearValueBinding::None,
        TexCreate_RenderTargetable | TexCreate_ShaderResource), TEXT("Quest.Interpolation.Color"));
    AddDrawTexturePass(Graph, FScreenPassViewInfo(), Source, Result, Rect.Min, FIntPoint::ZeroValue, Rect.Size());
    return Result;
}

void CaptureWorld(FRDGBuilder &Graph, FSceneViewFamily &Family)
{
    if (!Active || !Family.bIsMainViewFamily || !Family.RenderTarget || Family.Views.Num() != 1)
        return;
    const FIntRect Rect = Family.Views[0]->UnscaledViewRect;
    auto *Source = Family.RenderTarget->GetRenderTargetTexture(Graph);
    if (!Source || Rect.IsEmpty() || !FIntRect(FIntPoint::ZeroValue, Source->Desc.Extent).Contains(Rect))
        return;
    if (Active->Region != Rect)
    {
        [Active->Interpolator release];
        Active->Interpolator = nil;
        Active->History = false;
        Active->Previous.SafeRelease();
        Active->Region = Rect;
    }
    const auto Format = Source->Desc.Format == PF_PLATFORM_HDR_0 ? PF_FloatRGBA : Source->Desc.Format;
    Graph.QueueTextureExtraction(Convert(Graph, Source, Rect, Format), &Active->World);
}

BEGIN_SHADER_PARAMETER_STRUCT(FInterpolate, )
    RDG_TEXTURE_ACCESS(Scene, ERHIAccess::SRVCompute)
    RDG_TEXTURE_ACCESS(Before, ERHIAccess::SRVCompute)
    RDG_TEXTURE_ACCESS(HUD, ERHIAccess::SRVCompute)
    RDG_TEXTURE_ACCESS(Middle, ERHIAccess::UAVCompute)
END_SHADER_PARAMETER_STRUCT()

BEGIN_SHADER_PARAMETER_STRUCT(FDisplayCopy, )
    RDG_TEXTURE_ACCESS(Image, ERHIAccess::CopySrc)
    RDG_TEXTURE_ACCESS(Back, ERHIAccess::CopySrc)
END_SHADER_PARAMETER_STRUCT()

static id<MTLTexture> Native(FRDGTextureRef Source)
{
    return (id<MTLTexture>)Source->GetRHI()->GetNativeResource();
}

static void BackBuffer(SWindow &Window, ISlateViewportProvider &Provider)
{
    if (!Active || &Window != Active->Window)
        return;
    auto &G = *Active;
    auto *Resource = Provider.GetBackBufferResource();
    G.Show = false;
    if (!Resource || !G.World || !G.InputsReady || G.InputFrame != GFrameNumberRenderThread ||
        G.Camera.DeltaSeconds <= 0 || G.Camera.NearPlane <= 0 || G.Delivery->Failed || G.Delivery->Pending >= 2 ||
        !FIntRect(FIntPoint::ZeroValue, Resource->GetSizeXY()).Contains(G.Region))
    {
        G.World.SafeRelease();
        G.History = false;
        return;
    }
    G.InputsReady = false;
    auto &List = FRHICommandListImmediate::Get();
    FRDGBuilder Graph(List, RDG_EVENT_NAME("Quest MetalFX interpolation"));
    auto *Back = RegisterExternalTexture(Graph, Resource, TEXT("Quest.Interpolation.Display"));
    Graph.SetTextureAccessFinal(Back, ERHIAccess::Present);
    auto *Scene = Graph.RegisterExternalTexture(G.World);
    auto *Before = G.Previous ? Graph.RegisterExternalTexture(G.Previous) : Scene;
    auto *HUD = Convert(Graph, Back, G.Region, Scene->Desc.Format);
    auto *Middle = Graph.CreateTexture(FRDGTextureDesc::Create2D(G.Region.Size(), Scene->Desc.Format,
        FClearValueBinding::None, TexCreate_ShaderResource | TexCreate_UAV | TexCreate_RenderTargetable),
        TEXT("Quest.Interpolation.Middle"));
    auto *Pass = Graph.AllocParameters<FInterpolate>();
    Pass->Scene = Scene;
    Pass->Before = Before;
    Pass->HUD = HUD;
    Pass->Middle = Middle;
    Graph.AddPass(RDG_EVENT_NAME("Interpolate"), Pass, ERDGPassFlags::Compute | ERDGPassFlags::NeverParallel,
        [Scene, Before, HUD, Middle](FRHICommandListImmediate &Commands) {
            Commands.ImmediateFlush(EImmediateFlushType::FlushRHIThread);
            auto A = Native(Scene), B = Native(Before), UI = Native(HUD), Output = Native(Middle);
            GetIMetalDynamicRHI()->RHIRunOnQueue([=](MTL::CommandQueue *Queue) {
                @autoreleasepool
                {
                    Active->Encode((id<MTLCommandQueue>)Queue, A, B, UI, Output);
                }
            }, true);
        });
    auto *Image = Middle->Desc.Format == Back->Desc.Format ? Middle :
        Convert(Graph, Middle, FIntRect(FIntPoint::ZeroValue, G.Region.Size()), Back->Desc.Format);
    auto *Copy = Graph.AllocParameters<FDisplayCopy>();
    Copy->Back = Back;
    Copy->Image = Image;
    Graph.AddPass(RDG_EVENT_NAME("Present interpolated image"), Copy,
        ERDGPassFlags::Copy | ERDGPassFlags::NeverCull | ERDGPassFlags::NeverParallel,
        [Image, Back](FRHICommandListImmediate &Commands) {
            Commands.ImmediateFlush(EImmediateFlushType::FlushRHIThread);
            auto Output = Native(Image), Display = Native(Back);
            GetIMetalDynamicRHI()->RHIRunOnQueue([=](MTL::CommandQueue *Queue) {
                @autoreleasepool
                {
                    Active->Present((id<MTLCommandQueue>)Queue, Display, Output);
                }
            }, true);
        });
    Graph.Execute();
    G.Previous = MoveTemp(G.World);
}

// Game thread only.
static FDelegateHandle Handle;
static TWeakPtr<SWindow> Current;
static FIntPoint Size;
static int Hz, Monitor;
static bool HDR;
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
    if (!TemporalView || Requested.GetValueOnGameThread() < 60 || !Available.GetValueOnGameThread() ||
        !GEngine || !GEngine->GameViewport)
        return Reset();
    auto *Viewport = GEngine->GameViewport.Get();
    const auto Window = Viewport->GetWindow();
    if (!Viewport->Viewport || !Window || !Window->GetNativeWindow())
        return Reset();
    const double Now = FPlatformTime::Seconds();
    const int Refresh = Requested.GetValueOnGameThread();
    const int Screen = Viewport->Viewport->GetCurrentMonitorIndex();
    const bool Extended = Viewport->Viewport->GetSceneHDREnabled();
    if (Counts && Current.Pin() == Window && Size == Viewport->Viewport->GetSizeXY() &&
        Screen == Monitor && Refresh == Hz && Extended == HDR)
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
        if (Counts->Failed)
        {
            UE_LOG(LogTemp, Warning, TEXT("Quest MetalFX interpolation failed. Reverting to ordinary rendering."));
            Available.AsVariable()->Set(0, ECVF_SetByCode);
        }
        else
        {
            // A slow scene or display transition must not disable a different
            // mode for the rest of this session. Rearm on the next field entry.
            UE_LOG(LogTemp, Warning, TEXT("Quest MetalFX paused after four seconds without display confirmations."));
            Requested.AsVariable()->Set(-1, ECVF_SetByCode);
        }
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
    Generator->Refresh = Hz = Refresh;
    Monitor = Screen;
    HDR = Extended;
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

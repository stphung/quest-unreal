#include "CoreMinimal.h"
#include "Async/Async.h"
#include "Engine/Engine.h"
#include "FrameGeneration.h"
#include "GlobalShader.h"
#include "IMetalDynamicRHI.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/CoreDelegates.h"
#include "Modules/ModuleManager.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "SceneViewExtension.h"
#include "ShaderParameterStruct.h"
#include "TemporalUpscaler.h"
#include "PostProcessUpscale.h"
#import <MetalFX/MetalFX.h>

namespace QuestMetal
{
using UE::Renderer::Private::ITemporalUpscaler;

static TAutoConsoleVariable<int32> Enabled(TEXT("Quest.MetalFX"), 0, TEXT("MetalFX in the game viewport. 0 Unreal, 1 temporal, 2 spatial."));
static TAutoConsoleVariable<int32> Available(TEXT("Quest.MetalFX.Available"), 0, TEXT("MetalFX temporal upscaling is available."), ECVF_ReadOnly);

static TAutoConsoleVariable<int32> SpatialAvailable(TEXT("Quest.MetalFX.SpatialAvailable"), 0,
    TEXT("MetalFX spatial upscaling is available."), ECVF_ReadOnly);

static void DisableSpatial()
{
    AsyncTask(ENamedThreads::GameThread, [] {
        SpatialAvailable.AsVariable()->Set(0, ECVF_SetByCode);
        UE_LOG(LogTemp, Warning, TEXT("Quest MetalFX spatial unavailable. Returning to TSR."));
    });
}

static void Disable()
{
    AsyncTask(ENamedThreads::GameThread, [] {
        Available.AsVariable()->Set(0, ECVF_SetByCode);
        UE_LOG(LogTemp, Warning, TEXT("Quest MetalFX unavailable for this session. Returning to TSR."));
    });
}

class FPrepareCS : public FGlobalShader
{
    DECLARE_GLOBAL_SHADER(FPrepareCS);
    SHADER_USE_PARAMETER_STRUCT(FPrepareCS, FGlobalShader);
  public:
    BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
        SHADER_PARAMETER_STRUCT_REF(FViewUniformShaderParameters, View)
        SHADER_PARAMETER(FIntPoint, Origin)
        SHADER_PARAMETER(FIntPoint, Extent)
        SHADER_PARAMETER_RDG_TEXTURE(Texture2D, Color)
        SHADER_PARAMETER_RDG_TEXTURE(Texture2D, Depth)
        SHADER_PARAMETER_RDG_TEXTURE(Texture2D, Velocity)
        SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>, OutColor)
        SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float>, OutDepth)
        SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float2>, OutMotion)
    END_SHADER_PARAMETER_STRUCT()
};
IMPLEMENT_GLOBAL_SHADER(FPrepareCS, "/QuestMetalFX/Prepare.usf", "PrepareCS", SF_Compute);

static const TCHAR *Name() { return TEXT("QuestMetalFX"); }

class FHistory final : public ITemporalUpscaler::IHistory, public TRefCountingMixin<FHistory>
{
  public:
    id<MTLFXTemporalScaler> Scaler = nil;
    FIntPoint OutputSize;
    explicit FHistory(FIntPoint Size) : OutputSize(Size)
    {
        @autoreleasepool
        {
            MTLFXTemporalScalerDescriptor *D = [MTLFXTemporalScalerDescriptor new];
            D.inputWidth = D.outputWidth = Size.X;
            D.inputHeight = D.outputHeight = Size.Y;
            D.inputContentPropertiesEnabled = YES;
            D.inputContentMinScale = 1.f;
            D.inputContentMaxScale = 2.f;
            D.colorTextureFormat = D.outputTextureFormat = MTLPixelFormatRGBA16Float;
            D.depthTextureFormat = MTLPixelFormatR32Float;
            D.motionTextureFormat = MTLPixelFormatRG16Float;
            D.requiresSynchronousInitialization = YES;
            Scaler = [D newTemporalScalerWithDevice:(id<MTLDevice>)GDynamicRHI->RHIGetNativeDevice()];
            [D release];
            UE_LOG(LogTemp, Display, TEXT("Quest MetalFX temporal scaler %dx%d ready=%d"), Size.X, Size.Y, int(Scaler != nil));
        }
    }
    ~FHistory() override { [Scaler release]; }
    const TCHAR *GetDebugName() const override { return Name(); }
    uint64 GetGPUSizeBytes() const override { return 0; } // Apple's internal history size is opaque.
    void AddRef() const override { TRefCountingMixin<FHistory>::AddRef(); }
    FReturnedRefCountValue Release() const override { return TRefCountingMixin<FHistory>::Release(); }
    FReturnedRefCountValue GetRefCount() const override { return TRefCountingMixin<FHistory>::GetRefCount(); }
};

BEGIN_SHADER_PARAMETER_STRUCT(FEncode, )
    RDG_TEXTURE_ACCESS(Color, ERHIAccess::SRVCompute)
    RDG_TEXTURE_ACCESS(Depth, ERHIAccess::SRVCompute)
    RDG_TEXTURE_ACCESS(Motion, ERHIAccess::SRVCompute)
    RDG_TEXTURE_ACCESS(Output, ERHIAccess::UAVCompute)
END_SHADER_PARAMETER_STRUCT()

// Unreal can drop the previous history at each camera cut, including every
// frame of a held cinematic. Reuse the allocation, never the discarded pixels.
// Only the render thread accesses Last, for the single main viewport.
struct FSession
{
    TRefCountPtr<FHistory> Last;
};

class FUpscaler final : public ITemporalUpscaler
{
    TSharedRef<FSession> Session;
  public:
    explicit FUpscaler(TSharedRef<FSession> InSession) : Session(MoveTemp(InSession)) {}
    const TCHAR *GetDebugName() const override { return Name(); }
    float GetMinUpsampleResolutionFraction() const override { return .5f; }
    float GetMaxUpsampleResolutionFraction() const override { return 1.f; }
    ITemporalUpscaler *Fork_GameThread(const FSceneViewFamily &) const override { return new FUpscaler(Session); }

    FOutputs AddPasses(FRDGBuilder &Graph, const FSceneView &View, const FInputs &In) const override
    {
        const FIntPoint Size = In.OutputViewRect.Size(), Content = In.SceneColor.ViewRect.Size();
        auto Texture = [&](EPixelFormat Format, const TCHAR *Label) {
            return Graph.CreateTexture(FRDGTextureDesc::Create2D(Size, Format, FClearValueBinding::None,
                                       TexCreate_ShaderResource | TexCreate_UAV | TexCreate_RenderTargetable), Label);
        };
        const bool First = !Session->Last || Session->Last->OutputSize != Size;
        if (First)
            Session->Last = MakeRefCount<FHistory>(Size);
        const auto History = Session->Last;
        const bool Reset = First || View.bCameraCut || In.PrevHistory.GetReference() != History.GetReference();
        FOutputs Result;
        Result.FullRes = FScreenPassTexture(Texture(PF_FloatRGBA, TEXT("Quest.MetalFX.Output")), In.OutputViewRect);
        Result.NewHistory = History;
        if (!History->Scaler || !In.SceneVelocity.IsValid() || !In.SceneDepth.IsValid() ||
            Content.X > Size.X || Content.Y > Size.Y || Content.X * 2 < Size.X || Content.Y * 2 < Size.Y)
        {
            Disable();
            AddDrawTexturePass(Graph, View, In.SceneColor, Result.FullRes);
            return Result;
        }
        auto *Pass = Graph.AllocParameters<FEncode>();
        Pass->Color = Texture(PF_FloatRGBA, TEXT("Quest.MetalFX.Color"));
        Pass->Depth = Texture(PF_R32_FLOAT, TEXT("Quest.MetalFX.Depth"));
        Pass->Motion = Texture(PF_G16R16F, TEXT("Quest.MetalFX.Motion"));
        Pass->Output = Result.FullRes.Texture;
        auto *Prepare = Graph.AllocParameters<FPrepareCS::FParameters>();
        Prepare->View = View.ViewUniformBuffer;
        Prepare->Origin = In.SceneColor.ViewRect.Min;
        Prepare->Extent = Content;
        Prepare->Color = In.SceneColor.Texture;
        Prepare->Depth = In.SceneDepth.Texture;
        Prepare->Velocity = In.SceneVelocity.Texture;
        Prepare->OutColor = Graph.CreateUAV(Pass->Color);
        Prepare->OutDepth = Graph.CreateUAV(Pass->Depth);
        Prepare->OutMotion = Graph.CreateUAV(Pass->Motion);
        TShaderMapRef<FPrepareCS> Shader(GetGlobalShaderMap(View.GetFeatureLevel()));
        FComputeShaderUtils::AddPass(Graph, RDG_EVENT_NAME("Quest MetalFX inputs"), Shader, Prepare,
                                     FComputeShaderUtils::GetGroupCount(Content, 8));

        const Frames::FCamera Camera{In.TemporalJitterPixels,
            float(FMath::RadiansToDegrees(2. * FMath::Atan(1. / View.ViewMatrices.GetViewToClip().M[1][1]))),
            float(View.Family->Time.GetDeltaRealTimeSeconds()), float(View.NearClippingDistance), Reset};
        Graph.AddPass(RDG_EVENT_NAME("Quest MetalFX upscale"), Pass, ERDGPassFlags::Compute | ERDGPassFlags::NeverParallel,
            [Pass, History, Content, Reset, First, Camera, Exposure = In.PreExposure](FRHICommandListImmediate &List) {
                // Submit the inputs first. Encode onto Unreal's direct queue before it
                // submits later passes. Wait for submission only, never GPU completion.
                List.ImmediateFlush(EImmediateFlushType::FlushRHIThread);
                auto Native = [](FRDGTextureRef Tex) { return (id<MTLTexture>)Tex->GetRHI()->GetNativeResource(); };
                auto Color = Native(Pass->Color), Depth = Native(Pass->Depth);
                auto Motion = Native(Pass->Motion), Output = Native(Pass->Output);
                GetIMetalDynamicRHI()->RHIRunOnQueue([=](MTL::CommandQueue *Queue) {
                    @autoreleasepool
                    {
                        id<MTLCommandBuffer> Buffer = [(id<MTLCommandQueue>)Queue commandBuffer];
                        id<MTLFXTemporalScaler> S = History->Scaler;
                        S.colorTexture = Color;
                        S.depthTexture = Depth;
                        S.motionTexture = Motion;
                        S.outputTexture = Output;
                        S.inputContentWidth = Content.X;
                        S.inputContentHeight = Content.Y;
                        S.reset = Reset;
                        S.depthReversed = YES;
                        S.jitterOffsetX = Camera.Jitter.X;
                        S.jitterOffsetY = Camera.Jitter.Y;
                        S.motionVectorScaleX = S.motionVectorScaleY = 1.f;
                        S.preExposure = Exposure;
                        [S encodeToCommandBuffer:Buffer];
                        if (Content == History->OutputSize)
                            Frames::CaptureInputs(Buffer, Depth, Motion, Camera);
                        if (First)
                            [Buffer addCompletedHandler:^(id<MTLCommandBuffer> Completed) {
                                if (Completed.status == MTLCommandBufferStatusCompleted)
                                {
                                    UE_LOG(LogTemp, Display, TEXT("Quest MetalFX completed first frame after reset"));
                                }
                                else
                                    Disable();
                            }];
                        [Buffer commit];
                        S.colorTexture = nil;
                        S.depthTexture = nil;
                        S.motionTexture = nil;
                        S.outputTexture = nil;
                    }
                }, true);
            });
        return Result;
    }
};

// Unreal runs the primary spatial pass after anti-aliasing and tone mapping.
// The input is display-encoded SDR. Keep Slate and Canvas at the output size.
BEGIN_SHADER_PARAMETER_STRUCT(FSpatialTextures, )
    RDG_TEXTURE_ACCESS(Source, ERHIAccess::SRVCompute)
    RDG_TEXTURE_ACCESS(Destination, ERHIAccess::UAVCompute)
END_SHADER_PARAMETER_STRUCT()

struct FSpatialSession
{
    id<MTLFXSpatialScaler> Scaler = nil;
    FIntPoint Extent = FIntPoint::ZeroValue;

    ~FSpatialSession() { [Scaler release]; }
    void Resize(FIntPoint Size)
    {
        [Scaler release];
        Extent = Size;
        auto *Desc = [MTLFXSpatialScalerDescriptor new];
        Desc.inputWidth = Desc.outputWidth = Size.X;
        Desc.inputHeight = Desc.outputHeight = Size.Y;
        Desc.colorTextureFormat = Desc.outputTextureFormat = MTLPixelFormatRGBA16Float;
        Desc.colorProcessingMode = MTLFXSpatialScalerColorProcessingModePerceptual;
        Scaler = [Desc newSpatialScalerWithDevice:(id<MTLDevice>)GDynamicRHI->RHIGetNativeDevice()];
        [Desc release];
    }
};

class FSpatial final : public ISpatialUpscaler
{
    TSharedRef<FSpatialSession> Session;
  public:
    explicit FSpatial(TSharedRef<FSpatialSession> InSession) : Session(MoveTemp(InSession)) {}
    const TCHAR *GetDebugName() const override { return TEXT("QuestMetalFXSpatial"); }
    ISpatialUpscaler *Fork_GameThread(const FSceneViewFamily &) const override { return new FSpatial(Session); }

    FScreenPassTexture AddPasses(FRDGBuilder &Graph, const FViewInfo &View, const FInputs &In) const override
    {
        if (In.Stage != EUpscaleStage::PrimaryToOutput || !In.OverrideOutput.IsValid())
            return AddDefaultUpscalePass(Graph, View, In, EUpscaleMethod::CatmullRom);

        const auto Content = In.SceneColor.ViewRect.Size();
        const auto Size = In.OverrideOutput.ViewRect.Size();
        if (Content.X > Size.X || Content.Y > Size.Y || Content == Size)
            return AddDefaultUpscalePass(Graph, View, In, EUpscaleMethod::CatmullRom);

        const bool First = Session->Extent != Size;
        if (First)
            Session->Resize(Size);
        if (!Session->Scaler)
        {
            if (First)
                DisableSpatial();
            return AddDefaultUpscalePass(Graph, View, In, EUpscaleMethod::CatmullRom);
        }

        const auto Desc = FRDGTextureDesc::Create2D(Size, PF_FloatRGBA, FClearValueBinding::None,
            TexCreate_ShaderResource | TexCreate_UAV | TexCreate_RenderTargetable);
        auto *Pass = Graph.AllocParameters<FSpatialTextures>();
        FRDGTextureRef Source = Graph.CreateTexture(Desc, TEXT("Quest.Spatial.Input"));
        FRDGTextureRef Destination = Graph.CreateTexture(Desc, TEXT("Quest.Spatial.Output"));
        Pass->Source = Source;
        Pass->Destination = Destination;
        AddDrawTexturePass(Graph, FScreenPassViewInfo(), In.SceneColor.Texture, Source,
                           In.SceneColor.ViewRect.Min, FIntPoint::ZeroValue, Content);
        Graph.AddPass(RDG_EVENT_NAME("Quest MetalFX spatial"), Pass, ERDGPassFlags::Compute | ERDGPassFlags::NeverParallel,
            [First, Source, Destination, Content, Owner = Session](FRHICommandListImmediate &List) {
                List.ImmediateFlush(EImmediateFlushType::FlushRHIThread);
                auto Input = (id<MTLTexture>)Source->GetRHI()->GetNativeResource();
                auto Output = (id<MTLTexture>)Destination->GetRHI()->GetNativeResource();
                GetIMetalDynamicRHI()->RHIRunOnQueue([=](MTL::CommandQueue *Queue) {
                    @autoreleasepool
                    {
                        auto Buffer = [(id<MTLCommandQueue>)Queue commandBuffer];
                        auto Scaler = Owner->Scaler;
                        Scaler.colorTexture = Input;
                        Scaler.outputTexture = Output;
                        Scaler.inputContentWidth = Content.X;
                        Scaler.inputContentHeight = Content.Y;
                        [Scaler encodeToCommandBuffer:Buffer];
                        [Buffer addCompletedHandler:^(id<MTLCommandBuffer> Completed) {
                            if (Completed.status != MTLCommandBufferStatusCompleted)
                                DisableSpatial();
                            else if (First)
                                UE_LOG(LogTemp, Display, TEXT("Quest MetalFX spatial completed first frame"));
                        }];
                        [Buffer commit];
                        Scaler.colorTexture = nil;
                        Scaler.outputTexture = nil;
                    }
                }, true);
            });
        AddDrawTexturePass(Graph, FScreenPassViewInfo(), Destination, In.OverrideOutput.Texture,
                           FIntPoint::ZeroValue, In.OverrideOutput.ViewRect.Min, Size);
        return In.OverrideOutput;
    }
};

class FExtension final : public FSceneViewExtensionBase
{
    TSharedPtr<FSession> Session;
    TSharedPtr<FSpatialSession> Spatial;
  public:
    explicit FExtension(const FAutoRegister &Auto) : FSceneViewExtensionBase(Auto) {}
    void PostRenderViewFamily_RenderThread(FRDGBuilder &Graph, FSceneViewFamily &Family) override
    {
        Frames::CaptureWorld(Graph, Family);
    }
    void BeginRenderViewFamily(FSceneViewFamily &Family) override
    {
        if (!Family.bIsMainViewFamily)
            return;
        const int Mode = Enabled.GetValueOnGameThread();
        if (Mode != 2 || !SpatialAvailable.GetValueOnGameThread())
            Spatial.Reset();
        if (Mode != 1)
            Session.Reset();
        if (Family.Views.Num() != 1 || Family.GetTemporalUpscalerInterface() ||
            Family.GetPrimarySpatialUpscalerInterface() || Family.Views[0]->bIsSceneCapture)
            return Frames::Update(false);
        Frames::Update(Mode == 1 && Available.GetValueOnGameThread());
        if (Mode == 2 && SpatialAvailable.GetValueOnGameThread())
        {
            if (!Spatial)
                Spatial = MakeShared<FSpatialSession>();
            Family.SetPrimarySpatialUpscalerInterface(new FSpatial(Spatial.ToSharedRef()));
        }
        if (Mode != 1 || !Available.GetValueOnGameThread())
            return;
        if (!Session)
            Session = MakeShared<FSession>();
        Family.SetTemporalUpscalerInterface(new FUpscaler(Session.ToSharedRef()));
    }
};
}

class FQuestMetalFXModule : public IModuleInterface
{
    TSharedPtr<QuestMetal::FExtension, ESPMode::ThreadSafe> Extension;
    void Start()
    {
        if (GIsEditor || !IsRHIMetal() || !FApp::CanEverRender())
            return;
        id<MTLDevice> Device = (id<MTLDevice>)GDynamicRHI->RHIGetNativeDevice();
        const bool Spatial = Device && [MTLFXSpatialScalerDescriptor supportsDevice:Device];
        const bool Temporal = Device && [MTLFXTemporalScalerDescriptor supportsDevice:Device] &&
            [MTLFXTemporalScalerDescriptor supportedInputContentMinScaleForDevice:Device] <= 1.f &&
            [MTLFXTemporalScalerDescriptor supportedInputContentMaxScaleForDevice:Device] >= 2.f;
        if (Temporal)
            QuestMetal::Frames::Start(Device);
        if (Temporal || Spatial)
        {
            Extension = FSceneViewExtensions::NewExtension<QuestMetal::FExtension>();
            QuestMetal::Available.AsVariable()->Set(int(Temporal), ECVF_SetByCode);
            QuestMetal::SpatialAvailable.AsVariable()->Set(int(Spatial), ECVF_SetByCode);
        }
    }
    void StartupModule() override
    {
        auto Plugin = IPluginManager::Get().FindPlugin(TEXT("QuestMetalFX"));
        AddShaderSourceDirectoryMapping(TEXT("/QuestMetalFX"), Plugin->GetBaseDir() / TEXT("Shaders"));
        FCoreDelegates::GetOnPostEngineInit().AddRaw(this, &FQuestMetalFXModule::Start);
    }
    void ShutdownModule() override
    {
        FCoreDelegates::GetOnPostEngineInit().RemoveAll(this);
        QuestMetal::Frames::Stop();
        Extension.Reset();
    }
};

IMPLEMENT_MODULE(FQuestMetalFXModule, QuestMetalFX)

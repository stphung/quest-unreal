#include "Meadow.h"

#if PLATFORM_MAC
#include "ImageUtils.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "ScreenPass.h"
#include "UnrealClient.h"

// UE 5.9's Metal readback cannot convert PF_PLATFORM_HDR_0 to FLinearColor.
// Convert the game viewport (world and Canvas) on the GPU before readback.
// This path runs only for an explicit HDR capture, never to measure FPS.
bool UQuestViewport::ProcessScreenShots(FViewport *Target)
{
    if (!FScreenshotRequest::IsScreenshotRequested() || !Target->GetSceneHDREnabled())
        return Super::ProcessScreenShots(Target);

    const FIntRect Requested = FScreenshotRequest::GetViewRect();
    TArray<FLinearColor> Colors;
    FIntPoint Size = FIntPoint::ZeroValue;
    ENQUEUE_RENDER_COMMAND(QuestHDRScreenshot)([Target, Requested, &Size, &Colors](FRHICommandListImmediate &List) {
        FRDGBuilder Graph(List, RDG_EVENT_NAME("Quest HDR screenshot"));
        if (auto *Source = Target->GetRenderTargetTexture(Graph))
        {
            const FIntRect Full(FIntPoint::ZeroValue, Source->Desc.Extent);
            const auto Rect = Requested.IsEmpty() || !Full.Contains(Requested) ? Full : Requested;
            Size = Rect.Size();
            auto *Linear = Graph.CreateTexture(FRDGTextureDesc::Create2D(Size, PF_FloatRGBA, FClearValueBinding::None,
                TexCreate_RenderTargetable | TexCreate_ShaderResource), TEXT("Quest.Screenshot.Linear"));
            AddDrawTexturePass(Graph, FScreenPassViewInfo(), Source, Linear, Rect.Min, FIntPoint::ZeroValue, Size);
            AddReadbackTexturePass(Graph, RDG_EVENT_NAME("Read HDR screenshot"), Linear,
                [Linear, &Colors, &Size](FRHICommandListImmediate &Commands) {
                    Commands.ReadSurfaceData(Linear->GetRHI(), FIntRect(FIntPoint::ZeroValue, Size),
                                             Colors, FReadSurfaceDataFlags(RCM_MinMax));
                });
        }
        Graph.Execute();
    });
    FlushRenderingCommands();

    bool Saved = false;
    if (Colors.Num() && Colors.Num() == Size.X * Size.Y)
    {
        for (auto &Pixel : Colors)
            Pixel.A = 1.f;
        GScreenshotResolutionX = Size.X;
        GScreenshotResolutionY = Size.Y;
        if (OnHDRScreenshotCaptured().IsBound())
            OnHDRScreenshotCaptured().Broadcast(Size.X, Size.Y, Colors);
        else
            Saved = FImageUtils::SaveImageByExtension(*FScreenshotRequest::GetFilename(),
                                                      FImageView(Colors.GetData(), Size.X, Size.Y));
    }
    FScreenshotRequest::Reset();
    FScreenshotRequest::OnScreenshotRequestProcessed().Broadcast();
    GAreScreenMessagesEnabled = GScreenMessagesRestoreState;
    return Saved;
}
#endif

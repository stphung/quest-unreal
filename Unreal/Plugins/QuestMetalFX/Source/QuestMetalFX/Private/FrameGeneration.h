#pragma once

#include "CoreMinimal.h"
#import <Metal/Metal.h>

class FRDGBuilder;
class FSceneViewFamily;

namespace QuestMetal::Frames
{
void Start(id<MTLDevice> Device);
void Stop();
void Update(bool TemporalView);
void CaptureWorld(FRDGBuilder &Graph, FSceneViewFamily &Family);

struct FCamera
{
    FVector2f Jitter;
    float VerticalDegrees, DeltaSeconds, NearPlane;
    bool Reset;
};
void CaptureInputs(id<MTLCommandBuffer> Buffer, id<MTLTexture> Depth, id<MTLTexture> Motion, FIntPoint Content, FCamera Camera);
}

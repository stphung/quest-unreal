#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Bestiary.h"
#include "BeastMotion.generated.h"

struct FReferenceSkeleton;

// Input and output are in the current mesh's bone order. The contact sample
// is only needed for a planted attack, whose landing must survive a frame skip.
namespace Bestiary
{
FTransform Control(const FReferenceSkeleton &Ref, FName Model, const Form &Shape, const Cue &Action,
                   TArray<FTransform> &Pose, const TArray<FTransform> *Contact);
}

UCLASS(Transient)
class UBeastMotion : public UAnimInstance
{
    GENERATED_BODY()

  public:
    FTransform Preview(const Bestiary::Form &Shape, const Bestiary::Cue &Action, TArray<FTransform> &Local);
    void Advance(const Bestiary::Form &Shape, const Bestiary::Cue &Action);
#if !UE_BUILD_SHIPPING
    bool MatchesGraph();
#endif

  private:
    FAnimInstanceProxy *CreateAnimInstanceProxy() override;
    void DestroyAnimInstanceProxy(FAnimInstanceProxy *Proxy) override;
    TWeakObjectPtr<USkeletalMesh> Bound;
    UPROPERTY() TObjectPtr<UAnimSequence> Clip;
    float Contact = 0.f;
};

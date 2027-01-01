#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "RowanMotion.h"
#include "HeroMotion.generated.h"

struct FHeroStep
{
    FTransform Route;
    float Strides, Weight, Stride;
    double Sole;
    FVector Handoff;
    TOptional<FTransform> RearPivot;
};

// Quest's combat clock can hold, skip, or cancel a frame. The slot follows that clock.
// Only the editor bake knows about source rigs or how their poses were captured.
UCLASS(Transient)
class UHeroMotion : public UAnimInstance
{
    GENERATED_BODY()

  public:
    void Bind(bool Aspen);
    void Advance(const FHeroStep &Step, double Now, float Swing, const Rowan::Phrase &Gesture, double Extension, double Meet);
    void Apply(class UPoseableMeshComponent *Body, const FVector &Origin) const;
    void Settle(UPoseableMeshComponent *Body, double Now) const;
    FVector Point(FName Bone) const;
    FQuat Turn(FName Bone) const;
    FVector GripAxis(Rowan::Stroke Move) const { return Axes[int32(Move)]; }

  private:
    FAnimInstanceProxy *CreateAnimInstanceProxy() override;
    void DestroyAnimInstanceProxy(FAnimInstanceProxy *Proxy) override;
    UPROPERTY() TObjectPtr<UAnimSequence> Walk;
    UPROPERTY() TObjectPtr<UAnimSequence> Idle;
    UPROPERTY() TObjectPtr<UAnimSequence> Guard;
    UPROPERTY() TArray<TObjectPtr<UAnimSequence>> Strikes;
    double LastTime = -1.;
    float StridesPerLoop = 1, LeadPhase = 0;
    TArray<float> Contacts;
    TArray<FVector> Axes;
    TArray<FTransform> Rest;
    TArray<int32> Fitted;
};

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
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
    void Advance(const FHeroStep &Step, double Now, float Swing, bool Drive, double Extension, double Meet);
    void Apply(class UPoseableMeshComponent *Body, const FVector &Origin) const;
    FVector Point(FName Bone) const;
    FQuat Turn(FName Bone) const;
    FVector CutAxis() const { return AtContact; }

  private:
    FAnimInstanceProxy *CreateAnimInstanceProxy() override;
    void DestroyAnimInstanceProxy(FAnimInstanceProxy *Proxy) override;
    UPROPERTY() TObjectPtr<UAnimSequence> Walk;
    UPROPERTY() TObjectPtr<UAnimSequence> Guard;
    UPROPERTY() TObjectPtr<UAnimSequence> Cut;
    UPROPERTY() TObjectPtr<UAnimSequence> Thrust;
    UPROPERTY() TObjectPtr<UAnimMontage> Attack;
    UPROPERTY() TObjectPtr<UAnimSequence> Playing;
    double LastTime = -1.;
    float Previous = -1;
    float StridesPerLoop = 1, LeadPhase = 0, CutContact = 0, ThrustContact = 0;
    FVector AtContact = FVector::RightVector;
    TArray<FTransform> Rest;
    TArray<int32> Fitted;
};

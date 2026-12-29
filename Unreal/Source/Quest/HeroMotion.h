#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "HeroMotion.generated.h"

// Quest's combat clock can hold, skip, or cancel a frame. The slot follows that clock.
// Only the editor bake knows about source rigs or how their poses were captured.
UCLASS(Transient)
class UHeroMotion : public UAnimInstance
{
    GENERATED_BODY()

  public:
    void Bind(bool Aspen);
    void Advance(float Strides, float Weight, float Swing, bool Drive);
    FVector Point(FName Bone) const;
    FQuat Turn(FName Bone) const;

  private:
    FAnimInstanceProxy *CreateAnimInstanceProxy() override;
    void DestroyAnimInstanceProxy(FAnimInstanceProxy *Proxy) override;
    UPROPERTY() TObjectPtr<UAnimSequence> Walk;
    UPROPERTY() TObjectPtr<UAnimSequence> Guard;
    UPROPERTY() TObjectPtr<UAnimSequence> Cut;
    UPROPERTY() TObjectPtr<UAnimSequence> Thrust;
    UPROPERTY() TObjectPtr<UAnimMontage> Attack;
    UPROPERTY() TObjectPtr<UAnimSequence> Playing;
    float Previous = -1;
    TArray<FTransform> Rest;
};

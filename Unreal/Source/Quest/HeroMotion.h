#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "RowanMotion.h"
#include "HeroMotion.generated.h"

struct FHeroStep
{
    FTransform Route;
    float Strides, Weight, Stride;
    FVector Handoff;
    TOptional<FTransform> RearPivot;
    bool Idle = false, Portrait = false, Balance = false;
};

// Component-space grip sampled at the authored Contact marker.
struct FHeroContact
{
    float Time;
    FVector Grip;
    FVector Axis;
};

enum class EHeroGuide : uint8 { None, Forward, Rear };

// Goals are expressed in centimetres about the standing mark, before the
// route transform. A missing goal leaves that chain in the animation.
struct FHeroIK
{
    TOptional<FTransform> Pelvis, Feet[2], Hands[2];
    FQuat Spine = FQuat::Identity, Chest = FQuat::Identity;
    TOptional<FQuat> Look;
    double Hold[2] = {};
    double SwordGrip = 0.;
    EHeroGuide Guide = EHeroGuide::None;
    double Rest = 0.;
};

// Quest's combat clock can hold, skip, or cancel a frame. The slot follows that clock.
// Only the editor bake knows about source rigs or how their poses were captured.
UCLASS(Transient)
class UHeroMotion : public UAnimInstance
{
    GENERATED_BODY()

  public:
    void Bind();
    void Dress(bool Armor, bool Gloves, bool Boots);
    void Constrain(const FHeroIK &Goals);
    static double ScaleFor(bool Aspen) { return Aspen ? 1.194 : 1.245; }
    FTransform Helmet(const FVector &Pivot, double Size, double Scale) const;
    FVector StrikeGrip() const;
    FTransform Palm(bool Right) const;
    FVector Landmark(FName Bone) const;
    void Advance(const FHeroStep &Step, double Now, float Swing, const Rowan::Phrase &Gesture, double Extension, double Meet);
    FVector Point(FName Bone) const;
    FQuat Turn(FName Bone) const;
    const FHeroContact &ContactFor(Rowan::Stroke Move) const { return Contacts[int32(Move)]; }

  private:
    FAnimInstanceProxy *CreateAnimInstanceProxy() override;
    void DestroyAnimInstanceProxy(FAnimInstanceProxy *Proxy) override;
    UPROPERTY() TObjectPtr<UAnimSequence> Walk;
    UPROPERTY() TObjectPtr<UAnimSequence> Idle;
    UPROPERTY() TObjectPtr<UAnimSequence> Guard;
    UPROPERTY() TArray<TObjectPtr<UAnimSequence>> Strikes;
    double LastTime = -1.;
    float StridesPerLoop = 1, LeadPhase = 0;
    TArray<FHeroContact> Contacts;
    TArray<FTransform> Rest;
    FTransform Grips[2];
};

#include "HeroMotion.h"
#include "RowanMotion.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimMontage.h"
#include "AnimNodes/AnimNode_Slot.h"
#include "AnimNodes/AnimNode_SequenceEvaluator.h"
#include "AnimNodes/AnimNode_TwoWayBlend.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"

namespace
{
const FName StrikeSlot(TEXT("DefaultSlot"));

// A native graph keeps the same rebuild path as the generated skeletons.
// Explicit time follows distance travelled, including turns and partial strides.
struct FHeroGraph final : FAnimInstanceProxy
{
    FAnimNode_SequenceEvaluator_Standalone Guard, Walk;
    FAnimNode_TwoWayBlend Locomotion;
    FAnimNode_Slot Strike;

    explicit FHeroGraph(UAnimInstance *Owner) : FAnimInstanceProxy(Owner) {}

    void Initialize(UAnimInstance *Owner) override
    {
        FAnimInstanceProxy::Initialize(Owner);
        Locomotion.A.SetLinkNode(&Guard);
        Locomotion.B.SetLinkNode(&Walk);
        Strike.Source.SetLinkNode(&Locomotion);
        Strike.SlotName = StrikeSlot;
        Strike.bAlwaysUpdateSourcePose = true;
        Strike.Initialize_AnyThread(FAnimationInitializeContext(this));
    }

    void CacheBones() override
    {
        Strike.CacheBones_AnyThread(FAnimationCacheBonesContext(this));
    }

    void UpdateAnimationNode(const FAnimationUpdateContext &Context) override
    {
        UpdateCounter.Increment();
        Strike.Update_AnyThread(Context);
    }

    bool Evaluate(FPoseContext &Output) override
    {
        Strike.Evaluate_AnyThread(Output);
        return true;
    }
};
}

FAnimInstanceProxy *UHeroMotion::CreateAnimInstanceProxy()
{
    return new FHeroGraph(this);
}

void UHeroMotion::DestroyAnimInstanceProxy(FAnimInstanceProxy *Proxy)
{
    delete static_cast<FHeroGraph *>(Proxy);
}

void UHeroMotion::Bind(bool Aspen)
{
    const auto &Bones = GetSkelMeshComponent()->GetSkeletalMeshAsset()->GetRefSkeleton();
    Rest = Bones.GetRefBonePose();
    for (int32 I = 0; I < Rest.Num(); ++I)
    {
        const int32 Parent = Bones.GetParentIndex(I);
        if (Parent != INDEX_NONE)
            Rest[I] *= Rest[Parent];
    }
    const FString Prefix = Aspen ? TEXT("/Game/Motion/Aspen") : TEXT("/Game/Motion/Rowan");
    auto Load = [&](const TCHAR *Action) {
        auto *Sequence = LoadObject<UAnimSequence>(nullptr, *(Prefix + Action));
        if (!Sequence || Sequence->GetSkeleton() != GetSkelMeshComponent()->GetSkeletalMeshAsset()->GetSkeleton())
            UE_LOG(LogTemp, Fatal, TEXT("Rebuild hero motion for %s%s"), *Prefix, Action);
        return Sequence;
    };
    Walk = Load(TEXT("Walk"));
    Guard = Load(TEXT("Guard"));
    Cut = Load(TEXT("Cut"));
    Thrust = Load(TEXT("Thrust"));
}

void UHeroMotion::Advance(float Strides, float Weight, float Swing, bool Drive)
{
    auto &Graph = GetProxyOnGameThread<FHeroGraph>();
    Graph.Guard.SetSequence(Guard);
    Graph.Walk.SetSequence(Walk);
    // The two-stride Quinn loop starts mid-stance. Its lead heel lands at
    // key 16 of 45 intervals, where the route clock starts a new stride.
    const float Cycle = Strides * .5f + 16.f / 45.f;
    Graph.Walk.SetExplicitTime((Cycle - FMath::FloorToFloat(Cycle)) * Walk->GetPlayLength());
    Graph.Locomotion.Alpha = Weight;

    UAnimSequence *Next = Swing >= 0 && Swing < 1.067f ? (Drive ? Thrust.Get() : Cut.Get()) : nullptr;
    if (Next != Playing || (Next && Swing < Previous))
    {
        if (Attack)
            Montage_Stop(.10f, Attack);
        Playing = Next;
        Attack = Next ? PlaySlotAnimationAsDynamicMontage(Next, StrikeSlot, .07f, .10f, 0.f) : nullptr;
    }
    if (Attack)
    {
        // The cut crosses its mark on key 34, the point arrives on 36.
        const float Contact = (Drive ? 36.f : 34.f) / 30.f;
        const float Time = Swing <= Rowan::Contact ? Contact * Swing / Rowan::Contact :
                           FMath::Lerp(Contact, Next->GetPlayLength(), (Swing - Rowan::Contact) / (1.067f - Rowan::Contact));
        Montage_SetPosition(Attack, Time);
    }
    Previous = Swing;
    auto *Component = GetSkelMeshComponent();
    Component->TickAnimation(GetWorld()->GetDeltaSeconds(), false);
    Component->RefreshBoneTransforms();
}

FVector UHeroMotion::Point(FName Bone) const
{
    return GetSkelMeshComponent()->GetSocketTransform(Bone, RTS_Component).GetLocation();
}

FQuat UHeroMotion::Turn(FName Bone) const
{
    const auto *Mesh = GetSkelMeshComponent();
    const FQuat Ref = FRotator(0, 90, 0).Quaternion() * Rest[Mesh->GetBoneIndex(Bone)].GetRotation();
    return Mesh->GetSocketTransform(Bone, RTS_Component).GetRotation() * Ref.Inverse();
}

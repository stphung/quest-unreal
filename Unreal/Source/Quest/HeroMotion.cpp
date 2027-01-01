#include "HeroMotion.h"
#include "GameplayAssets.h"
#include "Engine/World.h"
#include "Misc/PackageName.h"
#include "RowanMotion.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeSpaceConversions.h"
#include "Animation/AnimRootMotionProvider.h"
#include "BoneControllers/AnimNode_FootPlacement.h"
#include "BoneControllers/AnimNode_StrideWarping.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimationPoseData.h"
#include "AnimNodes/AnimNode_Slot.h"
#include "AnimNodes/AnimNode_SequenceEvaluator.h"
#include "AnimNodes/AnimNode_TwoWayBlend.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Components/PoseableMeshComponent.h"
#include "TwoBoneIK.h"

namespace
{
const FName StrikeSlot(TEXT("DefaultSlot"));

// Distance drives the in-place clip. Give Foot Placement the travel removed
// at bake time, in root space, so plant speed includes the moving component.
struct FRoutePose : FAnimNode_ConvertLocalToComponentSpace
{
    FVector Travel = FVector::ZeroVector;
    FBoneReference Pelvis, Feet[2];
    FQuat Flat[2];
    float Weight = 0;
    TOptional<FTransform> RearPivot;

    void CacheBones_AnyThread(const FAnimationCacheBonesContext &Context) override
    {
        FAnimNode_ConvertLocalToComponentSpace::CacheBones_AnyThread(Context);
        Pelvis.BoneName = TEXT("Pelvis");
        const auto &Bones = Context.AnimInstanceProxy->GetRequiredBones();
        Pelvis.Initialize(Bones);
        Feet[0].BoneName = TEXT("RearFoot");
        Feet[1].BoneName = TEXT("LeadFoot");
        for (int Index = 0; Index < 2; ++Index)
        {
            Feet[Index].Initialize(Bones);
            Flat[Index] = FRotator(0, 90, 0).Quaternion() *
                FAnimationRuntime::GetComponentSpaceRefPose(Feet[Index].GetCompactPoseIndex(Bones), Bones).GetRotation();
        }
    }

    void EvaluateComponentSpace_AnyThread(FComponentSpacePoseContext &Output) override
    {
        FAnimNode_ConvertLocalToComponentSpace::EvaluateComponentSpace_AnyThread(Output);
        // The FBX root carries Blender's axis conversion. Keep its child in
        // component space and give placement an upright ground reference.
        const FCompactPoseBoneIndex Root(0);
        const auto Hips = Pelvis.GetCompactPoseIndex(Output.Pose.GetPose().GetBoneContainer());
        const auto Hip = Output.Pose.GetComponentSpaceTransform(Hips);
        Output.Pose.SetComponentSpaceTransform(Root, FTransform::Identity);
        Output.Pose.SetComponentSpaceTransform(Hips, Hip);
        for (int Index = 0; Index < 2; ++Index)
        {
            const auto Bone = Feet[Index].GetCompactPoseIndex(Output.Pose.GetPose().GetBoneContainer());
            auto Foot = Output.Pose.GetComponentSpaceTransform(Bone);
            FVector Point = Foot.GetLocation();
            const double Swing = FMath::SmoothStep(16., 28., Point.Z);
            Point.X += (Index ? 8. : -8.) * Weight;
            Point.Z = FMath::Lerp(13., Point.Z, Swing);
            Foot.SetLocation(Point);
            Foot.SetRotation(FQuat::Slerp(Flat[Index], Foot.GetRotation(), Swing * .55));
            // The retreat turns in two steps. The rear boot finishes the
            // pivot on its first swing, after the lead boot clears its way.
            if (Index == 0 && RearPivot)
            {
                const FTransform Start(RearPivot->GetRotation() * Flat[Index], RearPivot->GetLocation());
                Foot.Blend(Start, Foot, Weight);
                Foot.AddToTranslation({0., 0., 12. * Weight * (1. - Weight)});
            }
            Output.Pose.SetComponentSpaceTransform(Bone, Foot);
        }
        if (const auto *Provider = UE::Anim::IAnimRootMotionProvider::Get())
            Provider->SetRootMotion(FTransform(Travel), Output.CustomAttributes);
    }
};

// The Blender rigs have FK chains, no separate mannequin IK skeleton.
// Resolve the placement node's effectors on those same chains before the
// graph publishes its pose. Equipment reads the result.
struct FHeroPlacement : FAnimNode_FootPlacement
{
    double Extension = 0., Meet = 0.;
    FVector Handoff = FVector::ZeroVector;
    double Sole = 1.;
    FVector Last[2] = {};
    float Dt = 0.f;

    void EvaluateSkeletalControl_AnyThread(FComponentSpacePoseContext &Output, TArray<FBoneTransform> &Pose) override
    {
        FAnimNode_FootPlacement::EvaluateSkeletalControl_AnyThread(Output, Pose);
        if (Pose.Num() != 3)
            return;

        const auto &Bones = Output.Pose.GetPose().GetBoneContainer();
        const FTransform World = Output.AnimInstanceProxy->GetComponentTransform();
        FTransform &Hips = Pose[0].Transform;
        const double Advance = Meet * FMath::Clamp(Extension, 0., FMath::Max(0., 45. - Hips.GetLocation().Y));
        // A strike outside the montage set can already be winding up on the last step.
        // Transfer its weight before solving the legs so the locks hold.
        Hips.AddToTranslation(Handoff + FVector(0., Advance, -.32 * Advance));
        const FVector Shift = Hips.GetLocation() - Output.Pose.GetComponentSpaceTransform(Pose[0].BoneIndex).GetLocation();
        for (int Side = 0; Side < 2; ++Side)
        {
            const auto Foot = Pose[1 + Side].BoneIndex;
            const auto Knee = Bones.GetParentBoneIndex(Foot);
            const auto Hip = Bones.GetParentBoneIndex(Knee);
            FTransform Upper = Output.Pose.GetComponentSpaceTransform(Hip);
            FTransform Lower = Output.Pose.GetComponentSpaceTransform(Knee);
            Upper.AddToTranslation(Shift);
            Lower.AddToTranslation(Shift);
            FTransform End = Bones.GetRefPoseTransform(Foot) * Lower;
            auto &Goal = Pose[1 + Side].Transform;
            const FVector Mark = World.TransformPosition(Goal.GetLocation());
            // The sole of a rigid boot must clear the floor as its lock releases.
            const double Speed = Dt > 0. ? FVector::Dist2D(Mark, Last[Side]) / Dt : 0.;
            Last[Side] = Mark;
            const double Lift = 1.5 * FMath::SmoothStep(1., 120., Speed);
            // The FK ball is inside the boot. When the heel rolls, the
            // end of the rigid toe can still be below the contact plane.
            const FQuat Rest = FRotator(0, 90, 0).Quaternion() *
                FAnimationRuntime::GetComponentSpaceRefPose(Foot, Bones).GetRotation();
            const FQuat Turn = Goal.GetRotation() * Rest.Inverse();
            const double Bottom = FMath::Min(Turn.RotateVector({0., -10. * Sole, -13.}).Z,
                                              Turn.RotateVector({0., 33. * Sole, -13.}).Z);
            Goal.AddToTranslation({0., 0., FMath::Max(0., Lift - Bottom - Goal.GetLocation().Z)});
            const FVector Pole = Upper.GetLocation() + FVector::RightVector * 100.;
            AnimationCore::SolveTwoBoneIK(Upper, Lower, End, Pole, Goal.GetLocation(), false, 1., 1.);
            Pose.Emplace(Hip, Upper);
            Pose.Emplace(Knee, Lower);
        }
        Pose.Sort(FCompareBoneTransformIndex());
    }
};

// A native graph keeps the same rebuild path as the generated skeletons.
// Explicit time follows distance travelled, including turns and partial strides.
struct FHeroGraph final : FAnimInstanceProxy
{
    FAnimNode_SequenceEvaluator_Standalone Guard, Walk;
    FAnimNode_TwoWayBlend Locomotion;
    FAnimNode_Slot Strike;
    FRoutePose Route;
    FAnimNode_StrideWarping StrideWarp;
    FHeroPlacement Placement;
    FAnimNode_ConvertComponentToLocalSpace Result;

    explicit FHeroGraph(UAnimInstance *Owner) : FAnimInstanceProxy(Owner) {}

    void Initialize(UAnimInstance *Owner) override
    {
        FAnimInstanceProxy::Initialize(Owner);
        Locomotion.A.SetLinkNode(&Guard);
        Locomotion.B.SetLinkNode(&Walk);
        Strike.Source.SetLinkNode(&Locomotion);
        Strike.SlotName = StrikeSlot;
        Strike.bAlwaysUpdateSourcePose = true;
        Route.LocalPose.SetLinkNode(&Strike);
        StrideWarp.ComponentPose.SetLinkNode(&Route);
        StrideWarp.StrideDirection = FVector::RightVector;
        StrideWarp.PelvisBone.BoneName = TEXT("Pelvis");
        StrideWarp.IKFootRootBone.BoneName = TEXT("Root");
        StrideWarp.FootDefinitions.Reset();
        StrideWarp.bCompensateIKUsingFKThighRotation = false;
        Placement.ComponentPose.SetLinkNode(&StrideWarp);
        Placement.PlantSpeedMode = EWarpingEvaluationMode::Graph;
        Placement.PlantSettings.DistanceToGround = 16.f;
        Placement.PlantSettings.LockType = EFootPlacementLockType::LockRotation;
        Placement.PelvisBone.BoneName = TEXT("Pelvis");
        Placement.IKFootRootBone.BoneName = TEXT("Root");
        Placement.LegDefinitions.Reset();
        for (const FString &Side : {FString(TEXT("Lead")), FString(TEXT("Rear"))})
        {
            auto &Leg = Placement.LegDefinitions.AddDefaulted_GetRef();
            Leg.FKFootBone.BoneName = Leg.IKFootBone.BoneName = FName(*(Side + TEXT("Foot")));
            Leg.BallBone.BoneName = FName(*(Side + TEXT("Toe")));
            auto &Foot = StrideWarp.FootDefinitions.AddDefaulted_GetRef();
            Foot.FKFootBone = Foot.IKFootBone = Leg.FKFootBone;
            Foot.ThighBone.BoneName = FName(*(Side + TEXT("Thigh")));
        }
        Result.ComponentPose.SetLinkNode(&Placement);
        Result.Initialize_AnyThread(FAnimationInitializeContext(this));
    }

    void CacheBones() override
    {
        Result.CacheBones_AnyThread(FAnimationCacheBonesContext(this));
    }

    void UpdateAnimationNode(const FAnimationUpdateContext &Context) override
    {
        UpdateCounter.Increment();
        Result.Update_AnyThread(Context);
    }

    bool Evaluate(FPoseContext &Output) override
    {
        Result.Evaluate_AnyThread(Output);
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

static void SampleMotion(const UAnimSequence *Clip, const FBoneContainer &Required, double Time, FCompactPose &Pose)
{
    Pose.SetBoneContainer(&Required);
    FBlendedCurve Curves;
    Curves.InitFrom(Required);
    UE::Anim::FStackAttributeContainer Attributes;
    FAnimationPoseData Sample(Pose, Curves, Attributes);
    Clip->GetAnimationPose(Sample, FAnimExtractContext(Time, false));
}

void UHeroMotion::Bind(bool Aspen)
{
    const auto &Bones = GetSkelMeshComponent()->GetSkeletalMeshAsset()->GetRefSkeleton();
    GetSkelMeshComponent()->SetTeleportDistanceThreshold(60.f);
    Rest = Bones.GetRefBonePose();
    Fitted.Reset();
    const int32 Chest = Bones.FindBoneIndex(TEXT("Chest"));
    for (int32 I = 0; I < Rest.Num(); ++I)
    {
        if (Bones.BoneIsChildOf(I, Chest))
            Fitted.Add(I);
        const int32 Parent = Bones.GetParentIndex(I);
        if (Parent != INDEX_NONE)
            Rest[I] *= Rest[Parent];
    }
    const FString Prefix = Aspen ? TEXT("/Game/Motion/Aspen") : TEXT("/Game/Motion/Rowan");
    auto Load = [&](const TCHAR *Action) {
        const FString Name = Prefix + Action;
        const FString Path = Name + TEXT(".") + FPackageName::GetShortName(Name);
        auto *Sequence =
#if WITH_EDITOR
            !GetWorld()->IsGameWorld() ? LoadObject<UAnimSequence>(nullptr, *Path) :
#endif
            QuestAssets::Startup<UAnimSequence>(GetWorld(), *Path);
        // A fatal log line would put this file's folder into a release.
        checkf(Sequence && Sequence->GetSkeleton() == GetSkelMeshComponent()->GetSkeletalMeshAsset()->GetSkeleton(),
               TEXT("Rebuild hero motion for %s%s"), *Prefix, Action);
        return Sequence;
    };
    Walk = Load(TEXT("Walk"));
    Idle = Load(TEXT("Idle"));
    checkf(Idle->IsValidAdditive() && Idle->GetAdditiveAnimType() == AAT_LocalSpaceBase,
           TEXT("Rebuild the roster idle as a local additive clip"));
    Guard = Load(TEXT("Guard"));
    Strikes.SetNum(int32(Rowan::Stroke::Drive) + 1);
    Strikes[int32(Rowan::Stroke::Cleave)] = Load(TEXT("Cut"));
    Strikes[int32(Rowan::Stroke::Rise)] = Load(TEXT("Rise"));
    Strikes[int32(Rowan::Stroke::Cross)] = Load(TEXT("Cross"));
    Strikes[int32(Rowan::Stroke::Drive)] = Load(TEXT("Thrust"));
    // Resolve authored timing once when this figure is bound. The route and the
    // combat clock still own distance, hit time and cancellation.
    auto Cue = [](const UAnimSequence *Clip, FName Name) {
        const auto *Mark = Clip->AuthoredSyncMarkers.FindByPredicate(
            [Name](const FAnimSyncMarker &M) { return M.MarkerName == Name; });
        checkf(Mark, TEXT("Rebuild %s with its %s marker"), *Clip->GetName(), *Name.ToString());
        return Mark ? Mark->Time : 0.f;
    };
    StridesPerLoop = 0;
    for (const auto &Marker : Walk->AuthoredSyncMarkers)
        if (Marker.MarkerName == TEXT("L"))
            ++StridesPerLoop;
    checkf(StridesPerLoop > 0, TEXT("Rebuild walk with source foot markers"));
    LeadPhase = Cue(Walk, TEXT("LeadHeel")) / Walk->GetPlayLength();
    Contacts.Reset();
    Axes.Reset();

    // Sample the retargeted grip line at the marker once. The current pose
    // stays free to swing through that line, including after a held hit.
    for (const UAnimSequence *Clip : Strikes)
    {
        FMemMark Scope(FMemStack::Get());
        const FBoneContainer &Required = GetRequiredBones();
        FCompactPose Pose;
        const float Time = Contacts.Add_GetRef(Cue(Clip, TEXT("Contact")));
        SampleMotion(Clip, Required, Time, Pose);
        FCSPose<FCompactPose> ComponentPose;
        ComponentPose.InitPose(MoveTemp(Pose));
        auto Grip = [&](FName Name) {
            const auto Index = Required.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.FindBoneIndex(Name)));
            return ComponentPose.GetComponentSpaceTransform(Index).GetLocation();
        };
        Axes.Add((Grip(TEXT("Grip")) - Grip(TEXT("GuardGrip"))).GetSafeNormal());
    }
}

void UHeroMotion::Settle(UPoseableMeshComponent *Body, double Now) const
{
    // A single additive sample over the fitted roster stance. Keep the
    // boots, gaze and both hands on their targets, including during swaps.
    FMemMark Scope(FMemStack::Get());
    const auto &Required = GetRequiredBones();
    FCompactPose Pose;
    SampleMotion(Idle, Required, FMath::Fmod(Now, double(Idle->GetPlayLength())), Pose);
    for (const TCHAR *Bone : {TEXT("Pelvis"), TEXT("Spine"), TEXT("Chest")})
    {
        const int32 Index = Body->GetBoneIndex(Bone);
        const auto Compact = Required.MakeCompactPoseIndex(FMeshPoseBoneIndex(Index));
        FTransform &Local = Body->BoneSpaceTransforms[Index];
        FTransform::BlendFromIdentityAndAccumulate(Local, Pose[Compact], ScalarRegister(.35f));
        Local.NormalizeRotation();
    }
    Body->MarkRefreshTransformDirty();
}

void UHeroMotion::Advance(const FHeroStep &Step, double Now, float Swing, const Rowan::Phrase &Gesture, double Extension, double Meet)
{
    const auto &Route = Step.Route;
    auto &Graph = GetProxyOnGameThread<FHeroGraph>();
    Graph.Guard.SetSequence(Guard);
    Graph.Walk.SetSequence(Walk);
    const float Cycle = Step.Strides / StridesPerLoop + LeadPhase;
    Graph.Walk.SetExplicitTime((Cycle - FMath::FloorToFloat(Cycle)) * Walk->GetPlayLength());
    Graph.Locomotion.Alpha = Step.Weight;
    Graph.Route.Weight = Step.Weight;
    Graph.Route.RearPivot = Step.RearPivot;
    // Allow the supporting leg to lock as the turn blends into the loop.
    Graph.Placement.PlantSettings.SpeedThreshold = Step.RearPivot ? 220.f : 60.f;
    Graph.Placement.PlantSettings.UnalignmentSpeedThreshold = Graph.Placement.PlantSettings.SpeedThreshold + 140.f;
    Graph.StrideWarp.StrideScale = FMath::Lerp(1.f, Step.Stride / 282.f, Step.Weight);

    // The slot owns the current clip and position, including after an interruption.
    if (Swing >= 0.f && Swing < 1.067f)
    {
        UAnimSequence *Clip = Strikes[int32(Gesture.Move)].Get();
        const float Contact = Contacts[int32(Gesture.Move)];
        // A deflected blade returns along the incoming take. Keep the same
        // foot locks, impact marker and recovery deadline as a clean hit.
        const float Finish = Gesture.Blocked ? 0.f : Clip->GetPlayLength();
        const float Time = Swing <= Rowan::Contact ? Contact * Swing / Rowan::Contact :
                           FMath::Lerp(Contact, Finish, (Swing - Rowan::Contact) / (1.067f - Rowan::Contact));
        UAnimMontage *Attack = nullptr;
        const bool Recoiling = Gesture.Blocked && Swing > Rowan::Contact;
        if (!IsPlayingSlotAnimation(Clip, StrikeSlot, Attack) || (!Recoiling && Time < Montage_GetPosition(Attack)))
        {
            // If a hitch skipped the entire windup, the first pose is already the hit.
            const bool Late = Swing >= Rowan::Contact;
            StopSlotAnimation(Late ? 0.f : .10f, StrikeSlot);
            Attack = PlaySlotAnimationAsDynamicMontage(Clip, StrikeSlot, Late ? 0.f : .07f, .10f, 0.f);
        }
        if (Attack)
            Montage_SetPosition(Attack, Time);
    }
    else
        StopSlotAnimation(.10f, StrikeSlot);
    auto *Component = GetSkelMeshComponent();
    const double Elapsed = Now - LastTime;
    LastTime = Now;
    const FVector Delta = Route.GetLocation() - Component->GetComponentLocation();
    Graph.Placement.Sole = Step.Sole;
    Graph.Placement.Handoff = Step.Handoff;
    Graph.Placement.Meet = Meet;
    Graph.Placement.Extension = Extension;
    Graph.Placement.Dt = Elapsed > 0 && Elapsed < .2 && Delta.Size() < 60. ? float(Elapsed) : 0.f;
    Graph.Route.Travel = Route.InverseTransformVectorNoScale(Delta);
    Component->SetWorldTransform(Route);
    Component->TickAnimation(Elapsed > 0 && Elapsed < .2 ? float(Elapsed) : 1.f / 30.f, false);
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

void UHeroMotion::Apply(UPoseableMeshComponent *Body, const FVector &Origin) const
{
    Body->SetWorldTransform(FTransform(Origin));
    Body->CopyPoseFromSkeletalComponent(GetSkelMeshComponent());
    // The hand, face and cloth fitting pass needs its rest frames. Leave the
    // graph's pelvis, spine and legs intact.
    const auto &Ref = Body->GetSkinnedAsset()->GetRefSkeleton().GetRefBonePose();
    for (int32 Index : Fitted)
        Body->BoneSpaceTransforms[Index] = Ref[Index];
}

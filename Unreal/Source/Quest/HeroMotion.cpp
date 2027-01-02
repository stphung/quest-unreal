#include "HeroMotion.h"
#include "GameplayAssets.h"
#include "Engine/World.h"
#include "Misc/PackageName.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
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
#include "BoneControllers/AnimNode_LegIK.h"
#include "TwoBoneIK.h"
#include "AnimationCoreLibrary.h"
#include "AnimationRuntime.h"

namespace
{
const FName StrikeSlot(TEXT("DefaultSlot"));

// The motion graph and its IK goals live on the visible SK_Mannequin.
// Feed root travel to Foot Placement even for an in-place source clip.
struct FRoutePose : FAnimNode_ConvertLocalToComponentSpace
{
    FVector Travel = FVector::ZeroVector;
    FVector Shift = FVector::ZeroVector;
    TOptional<FTransform> RearPivot;
    float Weight = 0.f;
    bool Presenting = false;

    void EvaluateComponentSpace_AnyThread(FComponentSpacePoseContext &Output) override
    {
        FAnimNode_ConvertLocalToComponentSpace::EvaluateComponentSpace_AnyThread(Output);
        const auto &Bones = Output.Pose.GetPose().GetBoneContainer();
        const auto Pelvis = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.GetPoseBoneIndexForBoneName(TEXT("pelvis"))));
        auto Hip = Output.Pose.GetComponentSpaceTransform(Pelvis);
        Hip.AddToTranslation(Shift);
        Output.Pose.SetComponentSpaceTransform(Pelvis, Hip);
        if (Presenting)
        {
            // Balance the portrait about the hips. Keep the original gaze and
            // let both shoulders and the weapon follow the same spine control.
            const auto Bone = [&](FName Name) {
                return Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.GetPoseBoneIndexForBoneName(Name)));
            };
            const auto Spine = Bone(TEXT("spine_01")), Head = Bone(TEXT("head"));
            auto Back = Output.Pose.GetComponentSpaceTransform(Spine);
            auto Crown = Output.Pose.GetComponentSpaceTransform(Head);
            const FVector Neck = Output.Pose.GetComponentSpaceTransform(Bone(TEXT("neck_01"))).GetLocation();
            FVector Axis = FMath::Lerp(Neck, Crown.GetLocation(), .68) - Back.GetLocation();
            Axis.X = 0.;
            const auto Upright = FQuat::FindBetweenNormals(Axis.GetSafeNormal(), FVector::UpVector);
            Back.SetRotation((Upright * Back.GetRotation()).GetNormalized());
            const FQuat Gaze = Crown.GetRotation();
            const FBoneTransform Offset(Spine, Back);
            Output.Pose.SafeSetCSBoneTransforms(MakeArrayView(&Offset, 1));
            Crown = Output.Pose.GetComponentSpaceTransform(Head);
            Crown.SetRotation(Gaze);
            Output.Pose.SetComponentSpaceTransform(Head, Crown);
        }
        if (RearPivot)
        {
            const auto Foot = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.GetPoseBoneIndexForBoneName(TEXT("ik_foot_r"))));
            auto Goal = Output.Pose.GetComponentSpaceTransform(Foot);
            FTransform Start = *RearPivot;
            Start.SetRotation(Start.GetRotation() * FAnimationRuntime::GetComponentSpaceRefPose(Foot, Bones).GetRotation());
            // Seed Foot Placement at the supporting heel. Let the body
            // lead the release of that foot into its first swing.
            Goal.Blend(Start, Goal, FMath::Square(Weight));
            Output.Pose.SetComponentSpaceTransform(Foot, Goal);
        }
        if (const auto *Provider = UE::Anim::IAnimRootMotionProvider::Get())
            Provider->SetRootMotion(FTransform(Travel), Output.CustomAttributes);
    }
};

// Calibrate the weapon socket on the native hand at bind time. Its Y axis
// runs to the knuckles and its Z axis points up the handle.
struct FHeroFit
{
    TArray<FTransform> Rest;
    FTransform Grip[2];
    struct FCover
    {
        float Size = 1.f;
        float Curl = 0.f;
        int32 Side = INDEX_NONE;
    };
    TArray<FCover> Cover;
    FQuat PriorGrip = FQuat::Identity;
    float GripDelta = 0.f;
    double Scale = 1.;

    void Apply(FCompactPose &Pose, const FHeroIK &Goals, bool Dress) const
    {
        FCSPose<FCompactPose> CS;
        CS.InitPose(MoveTemp(Pose));
        const auto &Bones = CS.GetPose().GetBoneContainer();
        const auto Index = [&](FName Name) {
            return Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.GetPoseBoneIndexForBoneName(Name)));
        };
        const auto &Ref = [&](FCompactPoseBoneIndex I) -> const FTransform & {
            return Rest[Bones.MakeMeshPoseIndex(I).GetInt()];
        };
        const auto Orient = [&](FName Bone, FQuat Turn, TOptional<FVector> Location = {}) {
            const auto I = Index(Bone);
            auto At = CS.GetComponentSpaceTransform(I);
            At.SetRotation(FQuat::Slerp(Turn * Ref(I).GetRotation(), At.GetRotation(), Goals.Rest).GetNormalized());
            if (Location)
                At.SetLocation(FMath::Lerp(*Location / Scale, At.GetLocation(), Goals.Rest));
            CS.SetComponentSpaceTransform(I, At);
        };
        if (Goals.Pelvis)
        {
            // Staged scenes and interactions supply blocking and gaze. The
            // regular walk, roster and attack graph retain the animated spine.
            const FQuat Hips = Goals.Pelvis->GetRotation();
            Orient(TEXT("pelvis"), Hips, Goals.Pelvis->GetLocation());
            Orient(TEXT("spine_02"), FQuat::Slerp(Hips, Goals.Spine, .7));
            Orient(TEXT("spine_03"), Goals.Spine);
            Orient(TEXT("spine_04"), FQuat::Slerp(Goals.Spine, Goals.Chest, .5));
            Orient(TEXT("spine_05"), Goals.Chest);
        }
        if (Goals.Look)
        {
            const auto Neck = Index(TEXT("neck_01"));
            const FQuat Current = CS.GetComponentSpaceTransform(Neck).GetRotation() * Ref(Neck).GetRotation().Inverse();
            Orient(TEXT("neck_01"), FQuat::Slerp(Current, *Goals.Look, .5));
            Orient(TEXT("head"), *Goals.Look);
        }
        for (bool Right : {false, true})
        {
            for (bool Arm : {false, true})
            {
                const auto &Target = Arm ? Goals.Hands[Right] : Goals.Feet[Right];
                if (!Target)
                    continue;
                const auto Tip = Index(Arm ? (Right ? TEXT("hand_r") : TEXT("hand_l"))
                                           : (Right ? TEXT("foot_r") : TEXT("foot_l")));
                const auto Mid = Bones.GetParentBoneIndex(Tip), Top = Bones.GetParentBoneIndex(Mid);
                auto Upper = CS.GetComponentSpaceTransform(Top);
                auto Lower = CS.GetComponentSpaceTransform(Mid);
                auto End = CS.GetComponentSpaceTransform(Tip);
                FTransform Goal(Target->GetRotation(), Target->GetLocation() / Scale);
                // The guiding palm is free to roll about the shaft. A spear
                // is held ahead of the sword hand, a greatsword behind it.
                const bool Guide = Arm && !Right && Goals.Guide != EHeroGuide::None;
                const bool Rear = Guide && Goals.Guide == EHeroGuide::Rear;
                if (Guide)
                {
                    const FVector Shaft = Goal.GetRotation().GetUpVector();
                    const FVector Reach = (Goal.GetLocation() - Upper.GetLocation()).GetSafeNormal();
                    const FVector Approach = Rear ? Reach + FVector(.75, .5, .05) : -FVector::ForwardVector;
                    FQuat Socket = FRotationMatrix::MakeFromZY(Shaft, Approach).ToQuat();
                    if (Rear && GripDelta > 0.f)
                    {
                        // Follow the shaft immediately. Ease only the twist
                        // around it as the cut passes the support elbow.
                        const FQuat Swing = FQuat::FindBetweenNormals(PriorGrip.GetUpVector(), Shaft);
                        Socket = FMath::QInterpTo(Swing * PriorGrip, Socket, GripDelta, 20.f);
                    }
                    Goal.SetRotation(Socket);
                }
                const FQuat Palm = Goal.GetRotation();
                if (Arm)
                    Goal = Grip[Right].Inverse() * Goal;
                else
                    Goal.SetRotation(Goal.GetRotation() * Ref(Tip).GetRotation());
                // Preserve the elbow plane of the source performance. An
                // outstretched arm can enlist the clavicle before extension.
                if (Arm)
                {
                    const auto Shoulder = Bones.GetParentBoneIndex(Top);
                    auto Clavicle = CS.GetComponentSpaceTransform(Shoulder);
                    const FVector ToGoal = Goal.GetLocation() - Upper.GetLocation();
                    const double Span = FVector::Dist(Upper.GetLocation(), Lower.GetLocation()) +
                                        FVector::Dist(Lower.GetLocation(), End.GetLocation());
                    // Rotate the collar toward a distant grip before the
                    // shoulder glides. Keep its pivot on the rib cage.
                    const FVector Collar = Upper.GetLocation() - Clavicle.GetLocation();
                    const FQuat Aim = FQuat::FindBetweenVectors(Collar, Goal.GetLocation() - Clavicle.GetLocation());
                    // Reserve elbow flexion beside the pommel on a rear grip.
                    const double Extension = Span * (Rear ? .62 : .95);
                    const double Need = FMath::Max(0., ToGoal.Size() - Extension);
                    const double Arc = FMath::Min(Aim.GetAngle(), .55);
                    const FQuat Swing(Aim.GetRotationAxis(), FMath::Min(Arc, Need / FMath::Max(1., Collar.Size())));
                    const FVector ArcTravel = Swing.RotateVector(Collar) - Collar;
                    const FVector Remaining = ToGoal - ArcTravel;
                    const FVector Glide = (Remaining - Remaining.GetClampedToMaxSize(Extension)).GetClampedToMaxSize((Rear ? .4 : .25) * Span);
                    const FVector Reach = ArcTravel + Glide;
                    Clavicle.SetRotation((Swing * Clavicle.GetRotation()).GetNormalized());
                    Clavicle.AddToTranslation(Glide);
                    CS.SetComponentSpaceTransform(Shoulder, Clavicle);
                    Upper.AddToTranslation(Reach);
                    Lower.AddToTranslation(Reach);
                    End.AddToTranslation(Reach);
                }
                const FVector Pole = Guide ? Goal.GetLocation() - Palm.GetAxisY() * 60. :
                                     Arm ? Lower.GetLocation() + FVector(Right ? -12. : 12., -10., -20.) :
                                           Upper.GetLocation() + FVector::RightVector * 100.;
                // Reach the handle at the palm. A bare grip can pivot
                // around that point without bending the wrist to match the blade.
                const double Pivot = Guide ? 1. : Arm && Right ? Goals.SwordGrip : 0.;
                const FVector Center = Target->GetLocation() / Scale;
                if (Pivot > 0.)
                    End.AddToTranslation((End.GetLocation() - Lower.GetLocation()).GetSafeNormal() * Grip[Right].GetTranslation().Size() * Pivot);
                AnimationCore::SolveTwoBoneIK(Upper, Lower, End, Pole, FMath::Lerp(Goal.GetLocation(), Center, Pivot),
                                              true, .99, Arm ? 1.15 : 1.07);
                End.SetRotation(Goal.GetRotation().GetNormalized());
                if (Guide)
                    End.AddToTranslation(Goal.GetLocation() - Center);
                else if (Pivot > 0.)
                {
                    const FVector Along = (End.GetLocation() - Lower.GetLocation()).GetSafeNormal();
                    const FVector Fingers = Palm.GetAxisY();
                    const FQuat Align = FQuat::FindBetweenNormals(Fingers, Along);
                    const FQuat Aim = AnimationCore::SolveAim(End, End.GetLocation() + Fingers, Along, false, FVector::UpVector, 22.f);
                    const FTransform Reached = End;
                    const FTransform Held((Aim * Align * Palm).GetNormalized(), Reached.GetLocation());
                    End.Blend(Reached, Grip[Right].Inverse() * Held, Pivot);
                }
                CS.SetComponentSpaceTransform(Top, Upper);
                CS.SetComponentSpaceTransform(Mid, Lower);
                CS.SetComponentSpaceTransform(Tip, End);
            }
        }
        if (!Dress)
        {
            FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(CS, Pose);
            return;
        }
        // Rigid clothing hides only the covered skin. Compute component
        // transforms first so a sleeve never scales a child hand or the head.
        for (const auto I : CS.GetPose().ForEachBoneIndex())
            CS.GetComponentSpaceTransform(I);
        for (const auto I : CS.GetPose().ForEachBoneIndex())
        {
            const auto &Layer = Cover[Bones.MakeMeshPoseIndex(I).GetInt()];
            auto Joint = CS.GetComponentSpaceTransform(I);
            if (Layer.Size != 1.f)
            {
                Joint.SetScale3D(FVector(Layer.Size));
                if (Layer.Side != INDEX_NONE && Goals.Hands[Layer.Side])
                    Joint.SetLocation(FMath::Lerp(Goals.Hands[Layer.Side]->GetLocation() / Scale,
                                                  Joint.GetLocation(), Layer.Size));
            }
            CS.SetComponentSpaceTransform(I, Joint);
        }
        FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(CS, Pose);
        TRACE_CPUPROFILER_EVENT_SCOPE(QuestHero_Fingers);
        for (const auto I : Pose.ForEachBoneIndex())
        {
            const auto &Layer = Cover[Bones.MakeMeshPoseIndex(I).GetInt()];
            if (Layer.Curl == 0.f || Goals.Hold[Layer.Side] <= 0.)
                continue;
            const auto &Bind = Ref(I);
            const auto Wrist = Index(Layer.Side ? TEXT("hand_r") : TEXT("hand_l"));
            const auto Axis = Bind.InverseTransformVectorNoScale((Grip[Layer.Side] * Ref(Wrist)).GetRotation().GetUpVector());
            const FQuat Curl(Axis, FMath::DegreesToRadians(Layer.Curl * Goals.Hold[Layer.Side]));
            Pose[I].SetRotation((Pose[I].GetRotation() * Curl).GetNormalized());
        }
    }
};

struct FHeroGraph final : FAnimInstanceProxy
{
    FAnimNode_SequenceEvaluator_Standalone Guard, Walk, Balance;
    TArray<float> ArmWeights;
    FVector BackGrip;
    FAnimNode_TwoWayBlend Locomotion;
    FAnimNode_Slot Strike;
    FRoutePose Route;
    FAnimNode_StrideWarping StrideWarp;
    FAnimNode_FootPlacement Placement;
    FAnimNode_LegIK LegIK;
    FHeroFit Fit;
    FHeroIK Contacts;
    FCompactHeapPose Base;
    FTransform Anchors[2];
    bool Planted = false, Balancing = false;
    bool Fitting = false;
    FAnimNode_ConvertComponentToLocalSpace Result;

    explicit FHeroGraph(UAnimInstance *Owner) : FAnimInstanceProxy(Owner) {}

    void Initialize(UAnimInstance *Owner) override
    {
        FAnimInstanceProxy::Initialize(Owner);
        Balance.Initialize_AnyThread(FAnimationInitializeContext(this));
        Locomotion.A.SetLinkNode(&Guard);
        Locomotion.B.SetLinkNode(&Walk);
        Strike.Source.SetLinkNode(&Locomotion);
        Strike.SlotName = StrikeSlot;
        Strike.bAlwaysUpdateSourcePose = true;
        Route.LocalPose.SetLinkNode(&Strike);
        StrideWarp.ComponentPose.SetLinkNode(&Route);
        StrideWarp.StrideDirection = FVector::RightVector;
        StrideWarp.PelvisBone.BoneName = TEXT("Pelvis");
        StrideWarp.IKFootRootBone.BoneName = TEXT("ik_foot_root");
        StrideWarp.FootDefinitions.Reset();
        StrideWarp.bCompensateIKUsingFKThighRotation = false;
        Placement.ComponentPose.SetLinkNode(&StrideWarp);
        Placement.PlantSpeedMode = EWarpingEvaluationMode::Graph;
        Placement.PlantSettings.DistanceToGround = 16.f;
        Placement.PlantSettings.LockType = EFootPlacementLockType::LockRotation;
        Placement.PelvisBone.BoneName = TEXT("Pelvis");
        Placement.IKFootRootBone.BoneName = TEXT("ik_foot_root");
        Placement.LegDefinitions.Reset();
        LegIK.ComponentPose.SetLinkNode(&Placement);
        LegIK.LegsDefinition.Reset();
        for (const FString &Side : {FString(TEXT("_l")), FString(TEXT("_r"))})
        {
            auto &Leg = Placement.LegDefinitions.AddDefaulted_GetRef();
            Leg.FKFootBone.BoneName = FName(*(TEXT("foot") + Side));
            Leg.IKFootBone.BoneName = FName(*(TEXT("ik_foot") + Side));
            Leg.BallBone.BoneName = FName(*(TEXT("ball") + Side));
            auto &Foot = StrideWarp.FootDefinitions.AddDefaulted_GetRef();
            Foot.FKFootBone = Leg.FKFootBone;
            Foot.IKFootBone = Leg.IKFootBone;
            Foot.ThighBone.BoneName = FName(*(TEXT("thigh") + Side));
            auto &Solver = LegIK.LegsDefinition.AddDefaulted_GetRef();
            Solver.FKFootBone = Leg.FKFootBone;
            Solver.IKFootBone = Leg.IKFootBone;
        }
        Result.ComponentPose.SetLinkNode(&LegIK);
        Result.Initialize_AnyThread(FAnimationInitializeContext(this));
    }

    void CacheBones() override
    {
        Result.CacheBones_AnyThread(FAnimationCacheBonesContext(this));
        Balance.CacheBones_AnyThread(FAnimationCacheBonesContext(this));
        ArmWeights.Reset();
    }

    void UpdateAnimationNode(const FAnimationUpdateContext &Context) override
    {
        UpdateCounter.Increment();
        Result.Update_AnyThread(Context);
        if (Balancing)
            Balance.Update_AnyThread(Context);
    }

    bool Evaluate(FPoseContext &Output) override
    {
        // The hilt follows this frame's animation. Reuse the graph sample
        // while solving its prop contacts without advancing placement twice.
        if (!Fitting || Base.GetNumBones() != Output.Pose.GetNumBones())
        {
            TRACE_CPUPROFILER_EVENT_SCOPE(QuestHero_Graph);
            Result.Evaluate_AnyThread(Output);
            // Lock the stance before fittings read the knees and ankles.
            // Both rigid boots and the skinned legs use this solved frame.
            if (Planted)
            {
                FHeroIK Stance;
                for (bool Right : {false, true})
                {
                    Stance.Feet[Right] = Anchors[Right];
                    Stance.Feet[Right]->ScaleTranslation(Fit.Scale);
                }
                Fit.Apply(Output.Pose, Stance, false);
            }
            if (Balancing)
            {
                // Read the two-handed strike line before freeing the off arm.
                // Keep the idle local to the animated shoulder on the visible rig.
                FPoseContext IdlePose(Output);
                Balance.Evaluate_AnyThread(IdlePose);
                if (ArmWeights.Num() != Output.Pose.GetNumBones())
                {
                    const FBoneContainer &Bones = Output.Pose.GetBoneContainer();
                    const auto Root = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.GetPoseBoneIndexForBoneName(TEXT("clavicle_l"))));
                    ArmWeights.SetNum(Output.Pose.GetNumBones());
                    for (auto I : Output.Pose.ForEachBoneIndex())
                        ArmWeights[I.GetInt()] = I == Root || Bones.BoneIsChildOf(I, Root) ? 1.f : 0.f;
                }
                FCompactPose Action;
                Action.SetBoneContainer(&Output.Pose.GetBoneContainer());
                Action.CopyBonesFrom(Output.Pose);
                FAnimationRuntime::BlendTwoPosesTogetherPerBone(Action, IdlePose.Pose, ArmWeights, Output.Pose);
                FCSPose<FCompactPose> Source;
                Source.InitPose(MoveTemp(Action));
                const auto &Bones = Output.Pose.GetBoneContainer();
                const auto Hand = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.GetPoseBoneIndexForBoneName(TEXT("hand_l"))));
                BackGrip = (Fit.Grip[0] * Source.GetComponentSpaceTransform(Hand)).GetLocation();
            }
            Base.CopyBonesFrom(Output.Pose);
        }
        else
            Output.Pose.CopyBonesFrom(Base);
        if (Fitting)
            Fit.Apply(Output.Pose, Contacts, true);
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

void UHeroMotion::Bind()
{
    const auto &Bones = GetSkelMeshComponent()->GetSkeletalMeshAsset()->GetRefSkeleton();
    GetSkelMeshComponent()->SetTeleportDistanceThreshold(60.f);
    Rest = Bones.GetRefBonePose();
    for (int32 I = 0; I < Rest.Num(); ++I)
    {
        const int32 Parent = Bones.GetParentIndex(I);
        if (Parent != INDEX_NONE)
            Rest[I] *= Rest[Parent];
    }
    auto &Fit = GetProxyOnGameThread<FHeroGraph>().Fit;
    Fit.Rest = Rest;
    for (bool Right : {false, true})
    {
        const auto Joint = [&](const TCHAR *Part) -> const FTransform & {
            return Rest[Bones.FindBoneIndex(FName(*(FString(Part) + (Right ? TEXT("_r") : TEXT("_l")))))];
        };
        const FTransform &Wrist = Joint(TEXT("hand"));
        const FVector Palm = Joint(TEXT("middle_01")).GetLocation() - Wrist.GetLocation();
        const FVector Fingers = Joint(TEXT("index_01")).GetLocation() - Joint(TEXT("pinky_01")).GetLocation();
        const FQuat Axis = FRotationMatrix::MakeFromYZ(Palm, Fingers).ToQuat();
        const FVector Center = Wrist.GetLocation() + Axis.RotateVector({Right ? 2.55 : -2.55, 7.2, 0.});
        Fit.Grip[Right] = Grips[Right] = FTransform(Axis, Center).GetRelativeTransform(Wrist);
    }
    const FString Prefix = TEXT("/Game/Motion/Hero");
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
    check(!Idle->IsValidAdditive());
    Guard = Load(TEXT("Guard"));
    {
        // One guard supplies both plant marks for every strike and recovery.
        FMemMark Scope(FMemStack::Get());
        auto &Graph = GetProxyOnGameThread<FHeroGraph>();
        const auto &Required = GetRequiredBones();
        FCompactPose Pose;
        SampleMotion(Guard, Required, 0., Pose);
        FCSPose<FCompactPose> CS;
        CS.InitPose(MoveTemp(Pose));
        for (bool Right : {false, true})
        {
            const auto Foot = Bones.FindBoneIndex(Right ? TEXT("foot_r") : TEXT("foot_l"));
            const auto At = CS.GetComponentSpaceTransform(Required.MakeCompactPoseIndex(FMeshPoseBoneIndex(Foot)));
            Graph.Anchors[Right] = FTransform(At.GetRotation() * Rest[Foot].GetRotation().Inverse(), At.GetLocation());
        }
    }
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

    // Sample the retargeted grip line at the marker once. The current pose
    // stays free to swing through that line, including after a held hit.
    for (const UAnimSequence *Clip : Strikes)
    {
        FMemMark Scope(FMemStack::Get());
        const FBoneContainer &Required = GetRequiredBones();
        FCompactPose Pose;
        const float Time = Cue(Clip, TEXT("Contact"));
        SampleMotion(Clip, Required, Time, Pose);
        FCSPose<FCompactPose> ComponentPose;
        ComponentPose.InitPose(MoveTemp(Pose));
        auto Grip = [&](bool Right) {
            const FName Name(Right ? TEXT("hand_r") : TEXT("hand_l"));
            const auto Index = Required.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.FindBoneIndex(Name)));
            return (Grips[Right] * ComponentPose.GetComponentSpaceTransform(Index)).GetLocation();
        };
        const FVector Front = Grip(true);
        Contacts.Add({Time, Front, (Front - Grip(false)).GetSafeNormal()});
    }
}

void UHeroMotion::Dress(bool Armor, bool Gloves, bool Boots)
{
    const auto &Rig = GetSkelMeshComponent()->GetSkeletalMeshAsset()->GetRefSkeleton();
    auto &Cover = GetProxyOnGameThread<FHeroGraph>().Fit.Cover;
    const int32 Pelvis = Rig.FindBoneIndex(TEXT("pelvis"));
    Cover.Reset();
    for (int32 I = 0; I < Rest.Num(); ++I)
    {
        auto &Layer = Cover.AddDefaulted_GetRef();
        const FString Bone = Rig.GetBoneName(I).ToString();
        if (Armor && (Bone.StartsWith(TEXT("spine")) || I == Pelvis))
            Layer.Size = .71f;
        if (Armor && (Bone.StartsWith(TEXT("clavicle")) || Bone.StartsWith(TEXT("upperarm"))))
            Layer.Size = .8f;
        if (Gloves && Bone.StartsWith(TEXT("lowerarm")))
            Layer.Size = .67f;
        if (Boots && Bone.StartsWith(TEXT("calf")))
            Layer.Size = .62f;
        if (Boots && (Bone.StartsWith(TEXT("foot")) || Bone.StartsWith(TEXT("ball"))))
            Layer.Size = .59f;
        for (bool Right : {false, true})
        {
            const int32 Wrist = Rig.FindBoneIndex(Right ? TEXT("hand_r") : TEXT("hand_l"));
            if (I != Wrist && !Rig.BoneIsChildOf(I, Wrist))
                continue;
            Layer.Side = Right;
            if (Gloves)
                Layer.Size = .15f;
            if (I != Wrist && !Bone.Contains(TEXT("metacarpal")) && !Bone.StartsWith(TEXT("thumb")))
                Layer.Curl = (Right ? -1.f : 1.f) * (Bone.Contains(TEXT("_01_")) ? 54.f : Bone.Contains(TEXT("_02_")) ? 43.f : 24.f);
        }
    }
}

void UHeroMotion::Constrain(const FHeroIK &Goals)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(QuestHero_Contacts);
    auto &Graph = GetProxyOnGameThread<FHeroGraph>();
    Graph.Contacts = Goals;
    Graph.Fitting = true;
    GetSkelMeshComponent()->RefreshBoneTransforms();
}

void UHeroMotion::Advance(const FHeroStep &Step, double Now, float Swing, const Rowan::Phrase &Gesture, double Extension, double Meet)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(QuestHero_Playback);
    const auto &Route = Step.Route;
    auto &Graph = GetProxyOnGameThread<FHeroGraph>();
    // Read the last solved palm on this same visible mesh. Start fresh
    // after a release, a time discontinuity or a change of weapon.
    const double Elapsed = Now - LastTime;
    Graph.Fit.GripDelta = 0.f;
    if (Graph.Fitting && Graph.Contacts.Guide == EHeroGuide::Rear && Elapsed > 0. && Elapsed < .2)
    {
        Graph.Fit.PriorGrip = Palm(false).GetRotation();
        Graph.Fit.GripDelta = float(Elapsed);
    }
    Graph.Fitting = false;
    Graph.Fit.Scale = Route.GetScale3D().X;
    Graph.Balancing = Step.Balance;
    Graph.Balance.SetSequence(Idle);
    Graph.Balance.SetExplicitTime(FMath::Fmod(Now, double(Idle->GetPlayLength())));
    Graph.Guard.SetSequence(Step.Idle ? Idle : Guard);
    Graph.Guard.SetExplicitTime(Step.Idle ? FMath::Fmod(Now, double(Idle->GetPlayLength())) : 0.);
    Graph.Planted = !Step.Idle && Step.Weight == 0.f;
    Graph.Route.Presenting = Step.Portrait;
    Graph.Placement.Alpha = Step.Weight > 0.f ? 1.f : 0.f;
    Graph.StrideWarp.Alpha = Graph.LegIK.Alpha = Graph.Placement.Alpha;
    Graph.Walk.SetSequence(Walk);
    const float Cycle = Step.Strides / StridesPerLoop + LeadPhase;
    Graph.Walk.SetExplicitTime((Cycle - FMath::FloorToFloat(Cycle)) * Walk->GetPlayLength());
    Graph.Locomotion.Alpha = Step.Weight;
    Graph.Route.Weight = Step.Weight;
    Graph.Route.RearPivot = Step.RearPivot;
    if (Graph.Route.RearPivot)
        Graph.Route.RearPivot->ScaleTranslation(1. / Graph.Fit.Scale);
    // Allow the supporting leg to lock as the turn blends into the loop.
    Graph.Placement.PlantSettings.SpeedThreshold = Step.RearPivot ? 220.f : 60.f;
    Graph.Placement.PlantSettings.UnalignmentSpeedThreshold = Graph.Placement.PlantSettings.SpeedThreshold + 140.f;
    Graph.StrideWarp.StrideScale = FMath::Lerp(1.f, Step.Stride / 282.f, Step.Weight);

    // The slot owns the current clip and position, including after an interruption.
    if (Swing >= 0.f && Swing < 1.067f)
    {
        UAnimSequence *Clip = Strikes[int32(Gesture.Move)].Get();
        const float Contact = ContactFor(Gesture.Move).Time;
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
    LastTime = Now;
    const FVector Delta = Route.GetLocation() - Component->GetComponentLocation();
    const double Reach = Meet * FMath::Clamp(Extension, 0., 45.);
    Graph.Route.Shift = (Step.Handoff + FVector(0., Reach, -.32 * Reach)) / Graph.Fit.Scale;
    Graph.Route.Travel = Route.InverseTransformVector(Delta);
    Component->SetWorldTransform(Route);
    Component->TickAnimation(Elapsed > 0 && Elapsed < .2 ? float(Elapsed) : 1.f / 30.f, false);
    Component->RefreshBoneTransforms();
}

FTransform UHeroMotion::Helmet(const FVector &Pivot, double Size, double Scale) const
{
    const auto &Head = Rest[GetSkelMeshComponent()->GetBoneIndex(TEXT("head"))];
    const FTransform Socket(Head.GetRotation(), Pivot, FVector(Scale));
    return FTransform(FQuat::Identity, Pivot * (1. - Size), FVector(Size)).GetRelativeTransform(Socket);
}

FVector UHeroMotion::StrikeGrip() const
{
    const auto &Graph = GetProxyOnGameThread<FHeroGraph>();
    return Graph.Balancing ? Graph.BackGrip : Palm(false).GetLocation();
}

FTransform UHeroMotion::Palm(bool Right) const
{
    return Grips[Right] * GetSkelMeshComponent()->GetSocketTransform(Right ? TEXT("hand_r") : TEXT("hand_l"), RTS_Component);
}

FVector UHeroMotion::Point(FName Bone) const
{
    const auto *Mesh = GetSkelMeshComponent();
    return Mesh->GetSocketTransform(Bone, RTS_Component).GetLocation() * Mesh->GetComponentScale();
}

FQuat UHeroMotion::Turn(FName Bone) const
{
    const auto *Mesh = GetSkelMeshComponent();
    return Mesh->GetSocketTransform(Bone, RTS_Component).GetRotation() * Rest[Mesh->GetBoneIndex(Bone)].GetRotation().Inverse();
}

FVector UHeroMotion::Landmark(FName Name) const
{
    const auto *Mesh = GetSkelMeshComponent();
    static const FName Main(TEXT("Grip")), Support(TEXT("GuardGrip"));
    if (Name == Main || Name == Support)
        return Mesh->GetComponentTransform().TransformPosition(Palm(Name == Main).GetLocation());
    // Film cues and test reports use Quest's role names.
    static const TMap<FName, FName> Roles = {
        {TEXT("Chest"), TEXT("spine_05")}, {TEXT("Neck"), TEXT("neck_01")},
        {TEXT("LeadFoot"), TEXT("foot_l")}, {TEXT("RearFoot"), TEXT("foot_r")},
        {TEXT("GuardForearm"), TEXT("lowerarm_l")}, {TEXT("Forearm"), TEXT("lowerarm_r")},
        {TEXT("GuardArm"), TEXT("upperarm_l")}, {TEXT("SwordArm"), TEXT("upperarm_r")}};
    const auto *Bone = Roles.Find(Name);
    return Mesh->GetBoneLocation(Bone ? *Bone : Name);
}

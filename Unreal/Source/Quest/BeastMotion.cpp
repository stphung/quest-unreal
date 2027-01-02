#include "BeastMotion.h"
#include "GameplayAssets.h"
#include "RowanMotion.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeSpaceConversions.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimNodes/AnimNode_SequenceEvaluator.h"
#include "AnimNodes/AnimNode_TwoWayBlend.h"
#include "BoneControllers/AnimNode_SkeletalControlBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Actor.h"

namespace
{
const FName BoarModel(TEXT("FieldBoar"));
const FName HareModel(TEXT("GrassHare"));
const FName ContactMarker(TEXT("Contact"));

// The controllers know the mesh hierarchy, including unweighted markers.
// Never use the compact pose index as a mesh index after an LOD or rig change.
struct FEncounterControl final : FAnimNode_SkeletalControlBase
{
    FName Model;
    Bestiary::Form Shape;
    Bestiary::Cue Action{};
    TArray<FTransform> Local, ContactPose;
    FTransform Placement = FTransform::Identity;
    uint64 Requested = 0, Evaluated = 0;

    bool IsValidToEvaluate(const USkeleton *, const FBoneContainer &) override
    {
        return Requested != 0;
    }

    void EvaluateSkeletalControl_AnyThread(FComponentSpacePoseContext &Output,
                                          TArray<FBoneTransform> &Transforms) override
    {
        const auto &Pose = Output.Pose.GetPose();
        const auto &Bones = Pose.GetBoneContainer();
        const auto &Ref = Bones.GetReferenceSkeleton();
        Local = Ref.GetRefBonePose();
        for (auto Index : Pose.ForEachBoneIndex())
            Local[Bones.MakeMeshPoseIndex(Index).GetInt()] = Output.Pose.GetLocalSpaceTransform(Index);

        Placement = Bestiary::Control(Ref, Model, Shape, Action, Local, ContactPose.IsEmpty() ? nullptr : &ContactPose);
        // Send parent-first component transforms through the native control
        // blend. Never patch the mesh or its cached transforms after evaluation.
        for (auto Index : Pose.ForEachBoneIndex())
        {
            const auto Parent = Bones.GetParentBoneIndex(Index);
            FTransform Joint = Local[Bones.MakeMeshPoseIndex(Index).GetInt()];
            if (Parent.GetInt() != INDEX_NONE)
                Joint *= Transforms[Parent.GetInt()].Transform;
            Transforms.Emplace(Index, Joint);
        }
        Evaluated = Requested;
    }
};

struct FBeastGraph final : FAnimInstanceProxy
{
    FAnimNode_SequenceEvaluator_Standalone Strike, Contact;
    FAnimNode_TwoWayBlend Blend;
    FAnimNode_ConvertLocalToComponentSpace Component;
    FEncounterControl Control;
    FAnimNode_ConvertComponentToLocalSpace Result;

    explicit FBeastGraph(UAnimInstance *Owner) : FAnimInstanceProxy(Owner) {}

    void Initialize(UAnimInstance *Owner) override
    {
        FAnimInstanceProxy::Initialize(Owner);
        Control.Requested = Control.Evaluated = 0;
        Control.ContactPose.Reset();
        Strike.SetSequence(nullptr);
        Contact.SetSequence(nullptr);
        Strike.SetShouldLoop(false);
        Contact.SetShouldLoop(false);
        Blend.Alpha = 0.f;
        // An unlinked local pose pin supplies the reference pose. RefPose's
        // folded properties require an AnimBlueprint class in cooked builds.
        Blend.B.SetLinkNode(&Strike);
        Component.LocalPose.SetLinkNode(&Blend);
        Control.ComponentPose.SetLinkNode(&Component);
        Result.ComponentPose.SetLinkNode(&Control);
        Result.Initialize_AnyThread(FAnimationInitializeContext(this));
        Contact.Initialize_AnyThread(FAnimationInitializeContext(this));
    }

    void CacheBones() override
    {
        Result.CacheBones_AnyThread(FAnimationCacheBonesContext(this));
        Contact.CacheBones_AnyThread(FAnimationCacheBonesContext(this));
        Control.ContactPose.Reset();
    }

    void UpdateAnimationNode(const FAnimationUpdateContext &Context) override
    {
        UpdateCounter.Increment();
        Result.Update_AnyThread(Context);
        if (Contact.GetSequence() && Control.ContactPose.IsEmpty())
            Contact.Update_AnyThread(Context);
    }

    bool Evaluate(FPoseContext &Output) override
    {
        // Only the clip at its authored contact is invariant. The support
        // plane and aim still depend on this strike's clock, target and scale.
        if (Contact.GetSequence() && Control.ContactPose.IsEmpty())
        {
            FPoseContext Apex(Output);
            Contact.Evaluate_AnyThread(Apex);
            const auto &Bones = Apex.Pose.GetBoneContainer();
            Control.ContactPose = Bones.GetReferenceSkeleton().GetRefBonePose();
            for (auto Index : Apex.Pose.ForEachBoneIndex())
                Control.ContactPose[Bones.MakeMeshPoseIndex(Index).GetInt()] = Apex.Pose[Index];
        }
        Result.Evaluate_AnyThread(Output);
        return true;
    }
};
}

USkeletalMeshComponent *Bestiary::CreateRig(AActor &Stage)
{
    auto *Rig = NewObject<USkeletalMeshComponent>(&Stage);
    Rig->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Rig->SetLightingChannels(true, true, false);
    Rig->SetDisablePostProcessBlueprint(true);
    Rig->SetCastShadow(true);
    Rig->SetCastContactShadow(true);
    Rig->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    Rig->RegisterComponent();
    // The presentation clock owns the one update, including held, cancelled
    // and skipped frames. A later automatic tick would overwrite the handoff.
    Rig->SetComponentTickEnabled(false);
    return Rig;
}

void Bestiary::ReleaseRig(USkeletalMeshComponent *Rig)
{
    // Removing the mesh alone leaves the animation instance holding its skeleton.
    Rig->SetAnimInstanceClass(nullptr);
    Rig->SetSkinnedAssetAndUpdate(nullptr);
    Rig->EmptyOverrideMaterials();
}

FAnimInstanceProxy *UBeastMotion::CreateAnimInstanceProxy()
{
    return new FBeastGraph(this);
}

void UBeastMotion::DestroyAnimInstanceProxy(FAnimInstanceProxy *Proxy)
{
    delete static_cast<FBeastGraph *>(Proxy);
}

static float StrikeSample(const UAnimSequence *Clip, float Contact, const Bestiary::Cue &Action, float &Time)
{
    const float Swing = FMath::Clamp(float(Action.HurtTime), 0.f, 1.f);
    Time = Swing <= Rowan::Contact ? Contact * Swing / Rowan::Contact :
        FMath::Lerp(Contact, Clip->GetPlayLength(), (Swing - Rowan::Contact) / (1.f - Rowan::Contact));
    return FMath::SmoothStep(0.f, .065f, Swing) * (1.f - FMath::SmoothStep(.84f, .96f, Swing));
}

// Sample the same opponent at impact without advancing its graph or moving its mesh.
FTransform UBeastMotion::Preview(const Bestiary::Form &Shape, const Bestiary::Cue &Action, TArray<FTransform> &Local)
{
    const auto &Control = GetProxyOnGameThread<FBeastGraph>().Control;
    const auto &Bones = GetRequiredBones();
    if (Clip)
    {
        float Time;
        const float Weight = StrikeSample(Clip, Contact, Action, Time);
        FMemMark Scope(FMemStack::Get());
        FCompactPose Pose;
        Pose.SetBoneContainer(&Bones);
        FBlendedCurve Curves;
        Curves.InitFrom(Bones);
        UE::Anim::FStackAttributeContainer Attributes;
        FAnimationPoseData Sample(Pose, Curves, Attributes);
        Clip->GetAnimationPose(Sample, FAnimExtractContext(double(Time), false));
        for (auto Index : Pose.ForEachBoneIndex())
            Local[Bones.MakeMeshPoseIndex(Index).GetInt()].BlendWith(Pose[Index], Weight);
    }
    return Bestiary::Control(Bones.GetReferenceSkeleton(), Control.Model, Shape, Action, Local,
                             Clip ? &Control.ContactPose : nullptr);
}

void UBeastMotion::Advance(const Bestiary::Form &Shape, const Bestiary::Cue &Action)
{
    auto *Rig = GetSkelMeshComponent();
    auto *Mesh = Rig->GetSkeletalMeshAsset();
    auto &Graph = GetProxyOnGameThread<FBeastGraph>();
    auto &Control = Graph.Control;
    const FName Model = Mesh->GetFName();
    if (Bound.Get() != Mesh)
    {
        Bound = Mesh;
        Control.ContactPose.Reset();
        Clip = nullptr;
        const TCHAR *Path = Model == BoarModel ? TEXT("/Game/Motion/FieldBoarStrike.FieldBoarStrike")
                          : Model == HareModel ? TEXT("/Game/Motion/GrassHareStrike.GrassHareStrike") : nullptr;
        if (Path)
        {
            Clip = QuestAssets::Startup<UAnimSequence>(GetWorld(), Path);
            const auto *Marker = Clip && Clip->GetSkeleton() == Mesh->GetSkeleton() ?
                Clip->AuthoredSyncMarkers.FindByPredicate([](const FAnimSyncMarker &M) { return M.MarkerName == ContactMarker; }) : nullptr;
            checkf(Marker, TEXT("Rebuild %s and its Contact marker"), Path);
            if (Marker)
                Contact = Marker->Time;
            else
                Clip = nullptr;
        }
    }
    Graph.Strike.SetSequence(Clip);
    Graph.Contact.SetSequence(Clip);
    Graph.Blend.Alpha = 0.f;
    if (Clip)
    {
        float Time;
        Graph.Blend.Alpha = StrikeSample(Clip, Contact, Action, Time);
        Graph.Strike.SetExplicitTime(Time);
        Graph.Contact.SetExplicitTime(Contact);
    }
    Control.Model = Model;
    Control.Shape = Shape;
    Control.Action = Action;
    ++Control.Requested;
    // All nodes sample explicit time. No montage, notify, or timer here can
    // advance a combat event or infer a hit from the visual target.
    Rig->TickAnimation(0.f, false);
    Rig->RefreshBoneTransforms();
    check(Control.Requested == Control.Evaluated);
    Rig->SetWorldTransform(Control.Placement);
}

#if !UE_BUILD_SHIPPING
bool UBeastMotion::MatchesGraph()
{
    const auto &Control = GetProxyOnGameThread<FBeastGraph>().Control;
    auto *Rig = GetSkelMeshComponent();
    const auto Bones = Rig->GetBoneSpaceTransformsView();
    if (!Control.Requested || Control.Evaluated != Control.Requested || Rig->IsComponentTickEnabled() ||
        Bound.Get() != Rig->GetSkeletalMeshAsset() || Bones.Num() != Control.Local.Num() ||
        !Rig->GetComponentTransform().Equals(Control.Placement, .001))
        return false;
    if ((Control.Model == HareModel || Control.Model == BoarModel) && Control.ContactPose.IsEmpty())
        return false;
    for (int32 I = 0; I < Bones.Num(); ++I)
        if (!Bones[I].Equals(Control.Local[I], .001))
            return false;
    return true;
}
#endif

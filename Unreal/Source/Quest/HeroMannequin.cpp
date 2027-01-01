#include "GameplayAssets.h"
#include "Meadow.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Stagecraft.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "TwoBoneIK.h"

namespace
{
using FBindPose = TArray<FTransform>;
FBindPose Bind(const USkinnedMeshComponent &Part)
{
    const auto &Rig = Part.GetSkinnedAsset()->GetRefSkeleton();
    FBindPose Ref = Rig.GetRefBonePose();
    for (int32 I = 1; I < Ref.Num(); ++I)
        Ref[I] *= Ref[Rig.GetParentIndex(I)];
    return Ref;
}
} // namespace

// Quest finishes its procedural grip and foot placement on a poseable mesh after
// the animation graph. Transfer that final pose to the mannequin in world space.
// Quest faces +X. The mannequin reference faces +Y.
struct FQuestMannequinPose
{
    UPoseableMeshComponent &From;
    UPoseableMeshComponent &To;
    const FBindPose Source, Target;
    FBindPose Result;
    FQuat Basis = FRotator(0, 90, 0).Quaternion();
    double Scale;
    bool Plated, Gloves, Boots;
    struct FJoint
    {
        double Underlayer = 1.;
        double Curl = 0.;
        int32 Hand = INDEX_NONE;
    };
    TArray<FJoint> Joints;
    // Resolve clothing coverage and finger chains once per wardrobe change.
    FQuestMannequinPose(UPoseableMeshComponent &Old, UPoseableMeshComponent &Body, const Meadow::Outfit &Gear)
        : From(Old), To(Body), Source(Bind(Old)), Target(Bind(Body)),
          Scale(Gear.Body == Meadow::Figure::Aspen ? 1.194 : 1.245), Plated(Gear.Armor.Worn()),
          Gloves(Gear.Gloves.Worn()), Boots(Gear.Boots.Worn())
    {
        const auto &Rig = To.GetSkinnedAsset()->GetRefSkeleton();
        const int32 Pelvis = Id(TEXT("pelvis"));
        Joints.SetNum(Target.Num());
        for (int32 I = 1; I < Target.Num(); ++I)
        {
            FJoint &Joint = Joints[I];
            const FString Bone = Rig.GetBoneName(I).ToString();

            if (Plated && (Bone.StartsWith(TEXT("spine")) || I == Pelvis))
                Joint.Underlayer = .71;
            if (Plated && Bone.StartsWith(TEXT("clavicle")))
                Joint.Underlayer = .81;
            if (Plated && Bone.StartsWith(TEXT("upperarm")))
                Joint.Underlayer = .80;
            if (Gloves && Bone.StartsWith(TEXT("lowerarm")))
                Joint.Underlayer = .67;
            if (Boots && Bone.StartsWith(TEXT("calf")))
                Joint.Underlayer = .62;
            if (Boots && (Bone.StartsWith(TEXT("foot")) || Bone.StartsWith(TEXT("ball"))))
                Joint.Underlayer = .59;

            for (bool Right : {false, true})
            {
                const int32 Wrist = Id(Right ? TEXT("hand_r") : TEXT("hand_l"));
                if (I != Wrist && !Rig.BoneIsChildOf(I, Wrist))
                    continue;
                Joint.Hand = Right ? 1 : 0;
                if (Gloves)
                    Joint.Underlayer = .15;
                if (I != Wrist && !Bone.Contains(TEXT("metacarpal")) && !Bone.StartsWith(TEXT("thumb")))
                    Joint.Curl = Bone.Contains(TEXT("_01_")) ? 54. : Bone.Contains(TEXT("_02_")) ? 43. : 24.;
            }
        }
    }
    FTransform Live(FName Bone)
    {
        return From.GetBoneTransformByName(Bone, EBoneSpaces::WorldSpace);
    }
    FVector Pos(FName Bone)
    {
        return Live(Bone).GetLocation();
    }
    FQuat Turn(FName Bone)
    {
        return (Live(Bone).GetRotation() * Source[From.GetBoneIndex(Bone)].GetRotation().Inverse() *
                Basis.Inverse())
            .GetNormalized();
    }
    int32 Id(FName Bone)
    {
        return To.GetBoneIndex(Bone);
    }
    FVector Ref(FName Bone)
    {
        return Target[Id(Bone)].GetLocation();
    }
    FVector Point(FName Bone)
    {
        return Result[Id(Bone)].GetLocation();
    }
    FQuat Angle(FName Bone)
    {
        return Result[Id(Bone)].GetRotation() * Target[Id(Bone)].GetRotation().Inverse();
    }
    void Put(FName Bone, const FVector &At, const FQuat &Rotation)
    {
        Result[Id(Bone)] =
            FTransform((Rotation * Target[Id(Bone)].GetRotation()).GetNormalized(), At, FVector(Scale));
    }
    void Child(FName Bone, FName Parent, FQuat Rotation)
    {
        Put(Bone, Point(Parent) + Angle(Parent).RotateVector((Ref(Bone) - Ref(Parent)) * Scale), Rotation);
    }
    static FQuat Aim(FVector Rest, FVector Now, FQuat Base)
    {
        return (FQuat::FindBetweenNormals(Base.RotateVector(Rest.GetSafeNormal()), Now.GetSafeNormal()) * Base)
            .GetNormalized();
    }
    static FQuat Mix(FQuat A, FQuat B, double K)
    {
        return FQuat::Slerp(A, B, K).GetNormalized();
    }
    void Solve(bool Right, bool Arm, FTransform Glove, double Hold)
    {
        const auto Side = [Right](const TCHAR *Prefix) {
            return FName(*(FString(Prefix) + (Right ? TEXT("_r") : TEXT("_l"))));
        };
        const FName Top = Side(Arm ? TEXT("upperarm") : TEXT("thigh")),
                    Mid = Side(Arm ? TEXT("lowerarm") : TEXT("calf")),
                    End = Side(Arm ? TEXT("hand") : TEXT("foot"));
        const FName A =
            Arm ? (Right ? TEXT("SwordArm") : TEXT("GuardArm")) : (Right ? TEXT("RearThigh") : TEXT("LeadThigh"));
        const FName B =
            Arm ? (Right ? TEXT("Forearm") : TEXT("GuardForearm")) : (Right ? TEXT("RearCalf") : TEXT("LeadCalf"));
        const FName C =
            Arm ? (Right ? TEXT("Grip") : TEXT("GuardGrip")) : (Right ? TEXT("RearFoot") : TEXT("LeadFoot"));
        const FQuat Base = Angle(Arm ? FName(TEXT("spine_05")) : FName(TEXT("pelvis")));
        if (Arm)
        {
            const FName Clav = Side(TEXT("clavicle"));
            const FQuat Shrug = Turn(Right ? TEXT("ClavicleR") : TEXT("ClavicleL"));
            Child(Clav, TEXT("spine_05"), Mix(Base, Shrug, .5));
            Child(Top, Clav, Base);
        }
        else
            Child(Top, TEXT("pelvis"), Base);
        const FVector Start = Point(Top), Hint = Pos(B);
        FVector Goal = Pos(C);
        FQuat Tip = Turn(C);
        if (Arm)
        {
            const FVector Palm = Ref(Side(TEXT("middle_01"))) - Ref(End);
            const FVector Fingers = Ref(Side(TEXT("index_01"))) - Ref(Side(TEXT("pinky_01")));
            const FQuat Frame = FRotationMatrix::MakeFromYZ(Palm, Fingers).ToQuat();
            Tip = (Glove.GetRotation() * Frame.Inverse()).GetNormalized();
            const FVector GripOffset = FVector(Right ? 2.55 : -2.55, 7.2, 0.) * Scale;
            Goal = FMath::Lerp(Pos(Right ? TEXT("ForearmTwistR") : TEXT("ForearmTwistL")),
                               Glove.TransformPosition(-GripOffset), Hold);
        }
        else
            Goal.Z += Ref(End).Z * Scale - 13.;
        const FVector R1 = Ref(Mid) - Ref(Top), R2 = Ref(End) - Ref(Mid);
        FVector Elbow, Finish;
        AnimationCore::SolveTwoBoneIK(Start, Hint, Goal, Hint, Goal, Elbow, Finish, R1.Size() * Scale,
                                      R2.Size() * Scale, true, .98, Arm ? 1.16 : 1.065);
        if (Arm ? Gloves : Boots)
        {
            Elbow = Hint;
            Finish = Arm ? Pos(Right ? TEXT("ForearmTwistR") : TEXT("ForearmTwistL")) : Pos(C);
        }
        const FQuat Upper = Aim(R1, Elbow - Start, Turn(A));
        const FQuat Lower = Aim(R2, Finish - Elbow, Turn(B));
        Put(Top, Start, Upper);
        Put(Mid, Elbow, Lower);
        Put(End, Finish, Tip);
        for (int32 J = 0; J < 2; ++J)
        {
            const FName High = Side(Arm ? (J ? TEXT("upperarm_twist_02") : TEXT("upperarm_twist_01"))
                                        : (J ? TEXT("thigh_twist_02") : TEXT("thigh_twist_01")));
            const FName Low = Side(Arm ? (J ? TEXT("lowerarm_twist_02") : TEXT("lowerarm_twist_01"))
                                       : (J ? TEXT("calf_twist_02") : TEXT("calf_twist_01")));
            const double T = (1. + J) / 3.;
            Put(High, FMath::Lerp(Start, Elbow, T), Upper);
            Put(Low, FMath::Lerp(Finish, Elbow, T),
                Arm ? Mix(Lower, Aim(R2, Finish - Elbow, Tip), 1. - T) : Lower);
        }
        if (!Arm)
            Child(Side(TEXT("ball")), End, Turn(Right ? TEXT("RearToe") : TEXT("LeadToe")));
        else
        {
            const auto &Rig = To.GetSkinnedAsset()->GetRefSkeleton();
            const auto &Local = Rig.GetRefBonePose();
            for (int32 I = Id(End) + 1; I < Result.Num(); ++I)
            {
                if (Joints[I].Hand != (Right ? 1 : 0))
                    continue;
                Result[I] = Local[I] * Result[Rig.GetParentIndex(I)];
                const double Deg = Joints[I].Curl;
                if (Deg == 0. || Hold == 0.)
                    continue;
                Result[I].SetRotation((FQuat(Glove.GetRotation().GetUpVector(),
                                             FMath::DegreesToRadians((Right ? -1. : 1.) * Hold * Deg)) *
                                       Result[I].GetRotation())
                                          .GetNormalized());
            }
        }
    }
    void Run(FTransform Right, FTransform Left, double Grip, double Support, bool Female)
    {
        Result = Target;
        const FQuat Hips = Turn(TEXT("Pelvis")), Core = Turn(TEXT("Spine")), Ribs = Turn(TEXT("Chest"));
        const FVector Center = Pos(TEXT("Pelvis"));
        const FTransform Frame(From.GetComponentQuat() * Basis.Inverse(),
                               Center - Hips.RotateVector(Ref(TEXT("pelvis")) * Scale), FVector(Scale));
        To.SetWorldTransform(Frame);
        for (auto &P : Result)
            P *= Frame;
        Put(TEXT("pelvis"), Center, Hips);
        Child(TEXT("spine_01"), TEXT("pelvis"), Mix(Hips, Core, .3));
        Child(TEXT("spine_02"), TEXT("spine_01"), Mix(Hips, Core, .75));
        Child(TEXT("spine_03"), TEXT("spine_02"), Core);
        Child(TEXT("spine_04"), TEXT("spine_03"), Mix(Core, Ribs, .65));
        Child(TEXT("spine_05"), TEXT("spine_04"), Ribs);
        Child(TEXT("neck_01"), TEXT("spine_05"), Turn(TEXT("Neck")));
        Child(TEXT("neck_02"), TEXT("neck_01"), Mix(Turn(TEXT("Neck")), Turn(TEXT("Head")), .5));
        Child(TEXT("head"), TEXT("neck_02"), Turn(TEXT("Head")));
        Solve(true, false, Right, 0.);
        Solve(false, false, Left, 0.);
        Solve(true, true, Right, Grip);
        Solve(false, true, Left, Support);
        const auto &Rig = To.GetSkinnedAsset()->GetRefSkeleton();
        if (Plated)
        {
            const FVector Rise =
                Pos(TEXT("Head")) + Ribs.RotateVector(FVector(0., 0., Female ? 1.0 : 4.2)) - Point(TEXT("head"));
            Result[Id(TEXT("head"))].AddToTranslation(Rise);
            Result[Id(TEXT("neck_02"))].AddToTranslation(Rise * .8);
            Result[Id(TEXT("neck_01"))].AddToTranslation(Rise * .52);
        }
        // Fold the visible undersuit into the equipped rigid shells.
        if (Plated || Gloves || Boots)
        {
            for (int32 I = 1; I < Result.Num(); ++I)
            {
                const FJoint &Joint = Joints[I];
                if (Gloves && Joint.Hand != INDEX_NONE)
                    Result[I].SetLocation(FMath::Lerp((Joint.Hand ? Right : Left).GetLocation(),
                                                      Result[I].GetLocation(), Joint.Underlayer));
                Result[I].SetScale3D(FVector(Scale * Joint.Underlayer));
            }
        }
        for (int32 I = 0; I < Result.Num(); ++I)
        {
            const auto Parent = Rig.GetParentIndex(I);
            To.BoneSpaceTransforms[I] =
                Result[I].GetRelativeTransform(Parent == INDEX_NONE ? Frame : Result[Parent]);
            To.BoneSpaceTransforms[I].NormalizeRotation();
        }
        To.MarkRefreshTransformDirty();
        To.RefreshBoneTransforms();
    }
};

void AMeadowHUD::FitMannequin(const Meadow::Outfit &Gear)
{
    const bool Female = Gear.Body == Meadow::Figure::Aspen;
    if (!Mannequin)
    {
        Mannequin = Cinema::Rig(*Stage);
        HeroHead = NewObject<USkeletalMeshComponent>(Stage);
        HeroHead->SetupAttachment(Mannequin);
        HeroHead->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        HeroHead->SetLightingChannels(true, true, false);
        HeroHead->SetCastShadow(true);
        HeroHead->SetCastContactShadow(true);
        HeroHead->RegisterComponent();
        HeroRig->SetHiddenInGame(true);
    }
    // Keep the original attachment targets active even when no shell is worn.
    for (auto Part : {Legs, Body, Shoulder, GuardShoulder, Scarf})
        Part->SetHiddenInGame(!Gear.Armor.Worn());
    for (auto Part : {LeadBoot, RearBoot, LeadShin, RearShin})
        Part->SetHiddenInGame(!Gear.Boots.Worn());
    for (auto Part : {OffHand, Vambrace, LeftGlove, RightGlove})
        Part->SetHiddenInGame(!Gear.Gloves.Worn());
    Arm->SetHiddenInGame(!Gear.Armor.Worn() && !Gear.Gloves.Worn());
    Headgear->SetHiddenInGame(!Gear.Helmet.Worn() && Gear.Ascension == 0);
    const bool Changed = !Appearance || Appearance->Body != Gear.Body;
    if (Changed)
    {
        const FName Wanted(Female ? TEXT("SKM_Quinn_Simple") : TEXT("SKM_Manny_Simple"));
        USkeletalMesh *Suit = QuestAssets::Startup<USkeletalMesh>(
            GetWorld(), *FString::Printf(TEXT("/Game/Characters/Mannequins/Meshes/%s.%s"), *Wanted.ToString(),
                                         *Wanted.ToString()));
        USkeletalMesh *Face = QuestAssets::Startup<USkeletalMesh>(
            GetWorld(), Female ? TEXT("/Game/Aspen/Heads/SK_AspenMainHead.SK_AspenMainHead")
                               : TEXT("/Game/Rowan/Heads/SK_RowanHead.SK_RowanHead"));
        check(Suit && Face && Suit->GetSkeleton() == Face->GetSkeleton());
        HeroHead->SetLeaderPoseComponent(nullptr, true);
        Mannequin->SetSkinnedAssetAndUpdate(Suit);
        HeroHead->SetSkinnedAssetAndUpdate(Face);
        HeroHead->SetLeaderPoseComponent(Mannequin, true);
    }
    MannequinPose = MakeShared<FQuestMannequinPose>(*HeroRig, *Mannequin, Gear);
    if (Changed || Appearance->Armor.Worn() != Gear.Armor.Worn())
    {
        Mannequin->SetMaterial(
            0, QuestAssets::Startup<UMaterialInterface>(
                   GetWorld(), Female ? TEXT("/Game/Aspen/Heads/MI_Quinn_Collar01.MI_Quinn_Collar01")
                                      : TEXT("/Game/Rowan/Heads/MI_Manny_Collar01.MI_Manny_Collar01")));
        Mannequin->SetMaterial(
            1, Female ? QuestAssets::Startup<UMaterialInterface>(
                            GetWorld(), TEXT("/Game/Aspen/Heads/MI_Quinn_Collar02.MI_Quinn_Collar02"))
                      : nullptr);
        if (Gear.Armor.Worn())
        {
            for (int32 Slot = 0; Slot < Mannequin->GetNumMaterials(); ++Slot)
                if (auto *Underlayer = Mannequin->CreateDynamicMaterialInstance(Slot))
                    Underlayer->SetVectorParameterValue(TEXT("Paint Tint"), FLinearColor(.025f, .052f, .112f));
        }
#if WITH_EDITOR
        // A newly selected hero must have the mask ready on the first drawn frame.
        for (USkinnedMeshComponent *Component : {static_cast<USkinnedMeshComponent *>(Mannequin.Get()),
                                                 static_cast<USkinnedMeshComponent *>(HeroHead.Get())})
        {
            for (int32 Slot = 0; Slot < Component->GetNumMaterials(); ++Slot)
            {
                UMaterialInterface *Material = Component->GetMaterial(Slot);
                if (Material)
                    Material->EnsureIsComplete();
            }
        }
#endif
    }
    const bool Covered = Gear.Helmet.Worn() && !Gear.Helmet.Is(TEXT("Crown"));
    for (FName Slot : {FName(TEXT("Locks")), FName(TEXT("Pins"))})
    {
        const int32 Index = HeroHead->GetMaterialIndex(Slot);
        if (Index != INDEX_NONE)
            for (int32 Level = 0; Level < HeroHead->GetNumLODs(); ++Level)
                HeroHead->ShowMaterialSection(Index, Index, !Covered, Level);
    }
}

void AMeadowHUD::PoseMannequin()
{
    if (!Appearance || !MannequinPose)
        return;
    const FTransform Right = RightGlove->GetComponentTransform(), Left = LeftGlove->GetComponentTransform();
    const auto Held = [this](const FTransform &At) {
        const auto Offset = Sword->GetComponentTransform().InverseTransformPosition(At.GetLocation());
        return Sword->IsVisible() && Offset.Size2D() < 8. && FMath::Abs(Offset.Z) < 38.;
    };
    MannequinPose->Run(Right, Left, Held(Right) ? 1. : 0., Held(Left) ? 1. : 0.,
                       Appearance->Body == Meadow::Figure::Aspen);
    HeroHead->UpdateFollowerComponent();
#if WITH_EDITOR
    // Exercise the final visible components in the same review frames as the grip and helmet checks.
    if (Reviewing)
    {
        const bool Aspen = Appearance->Body == Meadow::Figure::Aspen;
        const FName Suit(Aspen ? TEXT("SKM_Quinn_Simple") : TEXT("SKM_Manny_Simple"));
        const FName Head(Aspen ? TEXT("SK_AspenMainHead") : TEXT("SK_RowanHead"));
        if (Mannequin->GetSkinnedAsset()->GetFName() != Suit || HeroHead->GetSkinnedAsset()->GetFName() != Head ||
            HeroHead->LeaderPoseComponent.Get() != Mannequin.Get() || !HeroRig->bHiddenInGame ||
            !HeroHead->GetBoneLocation(TEXT("head")).Equals(Mannequin->GetBoneLocation(TEXT("head")), .01) ||
            Body->bHiddenInGame == Appearance->Armor.Worn() || LeadBoot->bHiddenInGame == Appearance->Boots.Worn() ||
            RightGlove->bHiddenInGame == Appearance->Gloves.Worn())
            UE_LOG(LogTemp, Error, TEXT("Unexpected visible hero, head pose or equipment for %s"), *Suit.ToString());
    }
#endif
}

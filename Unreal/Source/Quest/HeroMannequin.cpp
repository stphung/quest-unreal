#include "GameplayAssets.h"
#include "Meadow.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Stagecraft.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "HeroMotion.h"

void AMeadowHUD::FitMannequin(const Meadow::Outfit &Gear)
{
    const bool Female = Gear.Body == Meadow::Figure::Aspen;
    if (!Mannequin)
    {
        Mannequin = NewObject<USkeletalMeshComponent>(Stage);
        Mannequin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mannequin->SetLightingChannels(true, true, false);
        Mannequin->SetCastShadow(true);
        Mannequin->SetCastContactShadow(true);
        Mannequin->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
        Mannequin->RegisterComponent();
        // The Quest clock advances the graph once, including in paused reviews.
        Mannequin->SetComponentTickEnabled(false);
        HeroHead = NewObject<USkeletalMeshComponent>(Stage);
        HeroHead->SetupAttachment(Mannequin);
        HeroHead->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        HeroHead->SetLightingChannels(true, true, false);
        HeroHead->SetCastShadow(true);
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
        Mannequin->SetSkeletalMesh(Suit);
        Mannequin->SetAnimInstanceClass(UHeroMotion::StaticClass());
        CastChecked<UHeroMotion>(Mannequin->GetAnimInstance())->Bind();
        HeroHead->SetSkinnedAssetAndUpdate(Face);
        HeroHead->SetLeaderPoseComponent(Mannequin, true);
    }
    CastChecked<UHeroMotion>(Mannequin->GetAnimInstance())->Dress(Gear.Armor.Worn(), Gear.Gloves.Worn(), Gear.Boots.Worn());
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

#if !UE_BUILD_SHIPPING
FTransform AMeadowHUD::VisibleSupportGrip() const
{
    if (!Palms.Bare)
        return LeftGlove->GetComponentTransform();
    const auto *Player = CastChecked<UHeroMotion>(Mannequin->GetAnimInstance());
    return Player->Palm(false) * Mannequin->GetComponentTransform();
}
#endif

void AMeadowHUD::FinishMannequin(const FHeroIK &Goals)
{
    // The locks already cast a direct shadow. Screen-space contacts stipple the face beneath them.
    // A scene can borrow the same outfit without refitting the head.
    HeroHead->SetCastContactShadow(Film.IsValid() || Staged.IsSet() || Appearance->Helmet.Worn());
    CastChecked<UHeroMotion>(Mannequin->GetAnimInstance())->Constrain(Goals);
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(QuestHero_Followers);
        HeroHead->UpdateFollowerComponent();
    }
#if WITH_EDITOR
    // Exercise the final visible components in the same review frames as the grip and helmet checks.
    if (Reviewing)
    {
        const bool Aspen = Appearance->Body == Meadow::Figure::Aspen;
        const FName Suit(Aspen ? TEXT("SKM_Quinn_Simple") : TEXT("SKM_Manny_Simple"));
        const FName Head(Aspen ? TEXT("SK_AspenMainHead") : TEXT("SK_RowanHead"));
        const bool BareOnRoad = !Film && !Staged && !Appearance->Helmet.Worn();
        if (!Mannequin->CastShadow || !Mannequin->bCastContactShadow || !HeroHead->CastShadow ||
            HeroHead->bCastContactShadow == BareOnRoad)
            UE_LOG(LogTemp, Error, TEXT("Unexpected body or head shadows for %s"), *Suit.ToString());
        if (Mannequin->GetSkinnedAsset()->GetFName() != Suit || HeroHead->GetSkinnedAsset()->GetFName() != Head ||
            HeroHead->LeaderPoseComponent.Get() != Mannequin.Get() || !HeroRig->bHiddenInGame ||
            !HeroHead->GetBoneLocation(TEXT("head")).Equals(Mannequin->GetBoneLocation(TEXT("head")), .01) ||
            Body->bHiddenInGame == Appearance->Armor.Worn() || LeadBoot->bHiddenInGame == Appearance->Boots.Worn() ||
            RightGlove->bHiddenInGame == Appearance->Gloves.Worn())
            UE_LOG(LogTemp, Error, TEXT("Unexpected visible hero, head pose or equipment for %s"), *Suit.ToString());
    }
#endif
}

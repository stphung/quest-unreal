#include "Meadow.h"
#include "QuestPlayer.h"
#include "HeroMotion.h"
#include "GameplayAudio.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Stagecraft.h"
#include "LegIK.h"
#if !UE_BUILD_SHIPPING
#include "ClearanceStudy.h"
#endif
#include "Components/SkeletalMeshComponent.h"
#include "Tunic.h"
#include "GreatMid.h"
#include "MeadowMesh.h"
#include "Gloves.h"
#include "Physique.h"
#include "Armory.h"
#include "Preferences.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "Engine/Font.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UnrealClient.h"
#include "Components/SkyLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Serialization/JsonSerializer.h"
#include "Standalone.h"
#include "NiagaraComponent.h"
#if WITH_EDITOR
#include "DesktopPlatformModule.h"
#include "ImageWriteQueue.h"
#include "ImageWriteTask.h"
#include "GameFramework/PlayerInput.h"
#include "IDesktopPlatform.h"
#include "QuestShore.h"
#endif

namespace
{
#if !UE_BUILD_SHIPPING
// Neighbours must cross a shared edge in opposite directions. A rolled
// plate with alternating winding shows up as a row of black squares.
int32 InvalidHandEdges(const FProcMeshSection &Section)
{
    const auto &Indices = Section.ProcIndexBuffer;
    int32 Invalid = 0;
    TMap<uint64, int32> Balance;
    for (int32 I = 0; I + 2 < Indices.Num(); I += 3)
        for (int32 J = 0; J < 3; ++J)
        {
            const uint32 A = Indices[I + J], B = Indices[I + (J + 1) % 3];
            // Vertex alpha selects a material slice. It must be constant across a triangle.
            Invalid += Section.ProcVertexBuffer[A].Color.A != Section.ProcVertexBuffer[B].Color.A;
            const uint64 Key = (uint64(FMath::Min(A, B)) << 32) | FMath::Max(A, B);
            Balance.FindOrAdd(Key) += A < B ? 1 : -1;
        }
    for (const auto &Edge : Balance)
        Invalid += FMath::Abs(Edge.Value) > 1;
    return Invalid;
}
#endif

void ResetPose(UPoseableMeshComponent *Rig, FVector Location, double SkullHeight)
{
    Rig->BoneSpaceTransforms = Rig->GetSkinnedAsset()->GetRefSkeleton().GetRefBonePose();
    // Derive the import basis from an anatomical landmark. FBX axis conversion
    // differs between the native and Interchange importers.
    FVector Ref = Rig->GetBoneLocationByName(TEXT("Head"), EBoneSpaces::ComponentSpace);
    const float Scale = SkullHeight / FMath::Max(1., Ref.Z);
    Rig->SetWorldTransform(FTransform(FRotator(0, 90. - Ref.Rotation().Yaw, 0), Location, FVector(Scale)));
    Rig->MarkRefreshTransformDirty();
}

} // namespace

bool AMeadowHUD::CanWatchDeparture() const
{
    if (!Ready || Film || !Sheet || SheetPage != 2 || HiddenUI || Reviewing || !Run.Frame || Run.Object(TEXT("panel")))
        return false;
    const auto Book = Run.Object(TEXT("journal"));
    bool Eligible = false;
    return Book && Book->TryGetBoolField(TEXT("ready"), Eligible) && Eligible;
}

bool AMeadowHUD::BoardCoversWorld() const
{
    // PassagePose may still be showing the road during a doorway transition.
    const auto &Picture = ShownFrame.IsValid() ? ShownFrame : Run.Frame;
    if (HiddenUI || Studying || !Ready || !Picture)
        return false;
    const Trials::View *Panel = nullptr, *Board = nullptr;
    FString Kind;
    return Picture->TryGetObjectField(TEXT("panel"), Panel) &&
           (*Panel)->TryGetObjectField(TEXT("board"), Board) &&
           (*Board)->TryGetStringField(TEXT("kind"), Kind) && Trials::DrawsBackdrop(Kind);
}

AMeadowGameMode::AMeadowGameMode()
{
    HUDClass = AMeadowHUD::StaticClass();
    PlayerControllerClass = AQuestPlayer::StaticClass();
    DefaultPawnClass = nullptr;
}

UProceduralMeshComponent *AMeadowHUD::MakePart(bool Shadow)
{
    return Cinema::Part(*Stage, Shadow);
}

void AMeadowHUD::BeginPlay()
{
    Super::BeginPlay();
    QuestPreferences::Start();
#if !UE_BUILD_SHIPPING
    // Inventory portraits come from procedural equipment geometry. The first
    // export runs before any project materials or skeletal meshes exist.
    const bool Parts = FParse::Param(FCommandLine::Get(), TEXT("QuestDepartureParts"));
    if (Parts || FParse::Param(FCommandLine::Get(), TEXT("QuestArmory")))
    {
        const bool Saved = Parts ? Meadow::Armory::ExportDepartureParts() : Meadow::Armory::Export();
        FPlatformMisc::RequestExitWithStatus(false, Saved ? 0 : 1);
        return;
    }
#endif
    UWorld *World = GetWorld();
    if (!World->GetSubsystem<UQuestGameplayAssets>()->Prime())
    {
        UE_LOG(LogTemp, Error, TEXT("Quest startup assets are incomplete. Rebuild Quest art."));
        return;
    }
    Stage = World->SpawnActor<AActor>();
    Mono = QuestAssets::Startup<UFont>(GetWorld(), TEXT("/Engine/EngineFonts/DroidSansMono.DroidSansMono"));
    Typeface = QuestAssets::Startup<UFont>(GetWorld(), TEXT("/Engine/EngineFonts/Roboto.Roboto"));
    auto *Camera = World->SpawnActor<ACameraActor>(FVector(-1550, 0, 365), FRotator(-9.0, 0, 0));
    RoadCamera = Camera;
    auto *Lens = Camera->GetCameraComponent();
    Lens->SetFieldOfView(38);
    Lens->bConstrainAspectRatio = true;
    Lens->SetAspectRatio(16.f / 9);
    Cinema::Picture(Lens->PostProcessSettings);
    PlayerOwner->bAutoManageActiveCameraTarget = false;
    PlayerOwner->SetViewTarget(Camera);

    const auto Rig = Cinema::Hang(*Stage);
    KeyLight = Rig.Key;
    FillLight = Rig.Fill;
    FaceLight = Rig.Face;
    RimLight = Rig.Rim;
    BounceLight = Rig.Bounce;
    AirVeil = Rig.Air;
    Sky = Rig.Sky;
    if (auto *SkyPattern = QuestAssets::Startup<UMaterialInterface>(GetWorld(), TEXT("/Game/M_Boughs.M_Boughs")))
    {
        CanopyShadow = UMaterialInstanceDynamic::Create(SkyPattern, this);
        const FVector Rays = KeyLight->GetForwardVector();
        CanopyShadow->SetVectorParameterValue(TEXT("AlongSun"), FLinearColor(Rays.X / Rays.Z, Rays.Y / Rays.Z, 0));
        KeyLight->SetLightFunctionFadeDistance(5900.f);
        KeyLight->SetLightFunctionDisabledBrightness(1.f);
    }
    // A low, warm pool just inside the arch separates the silhouettes of the
    // legs from the ground. The key still casts the long directional shadows.
    auto Bounce = [&](FVector P, float Radius, float Intensity, FLinearColor Tint) {
        auto *Fill = NewObject<UPointLightComponent>(Stage);
        Fill->SetMobility(EComponentMobility::Movable);
        Fill->SetWorldLocation(P);
        Fill->SetIntensity(Intensity);
        Fill->SetCastShadows(false);
        Fill->SetSourceRadius(30);
        Fill->SetAttenuationRadius(Radius);
        Fill->SetLightColor(Tint);
        Fill->RegisterComponent();
        return Fill;
    };
    for (int Sign : {-1, 1})
        Lamps.Add(Bounce({135., Sign * 365., 174.}, 401, 0, {1, .4, .12}));
    LaneLight = Bounce({105, 205, 137}, 315, 4150, {1, .63, .32});
    Bounce({-96, -42, 210}, 230, 1475, {1, .76, .54});
    Bounce({217, 413, 178}, 181, 1900, {1, .48, .12});
    Impact = NewObject<UPointLightComponent>(Stage);
    Impact->SetMobility(EComponentMobility::Movable);
    Impact->SetCastShadows(true);
    Impact->SetIntensity(0);
    Impact->SetAttenuationRadius(250);
    Impact->SetSourceRadius(8);
    Impact->SetLightColor({1, .35, .08});
    Impact->RegisterComponent();
    Surface = QuestAssets::Startup<UMaterialInterface>(GetWorld(), TEXT("/Game/M_Meadow.M_Meadow"));
    auto *Verge = QuestAssets::Startup<UMaterialInterface>(GetWorld(), TEXT("/Game/M_Verge.M_Verge"));
    LandscapeSurface = UMaterialInstanceDynamic::Create(Verge, this);
    Gate = MakePart();
    Meadow::Mesh Bars(false);
    Meadow::Portcullis(Bars);
    Bars.Apply(Gate, Surface);
    GroundPart = MakePart();
    VistaPart = MakePart(false);
    MistPart = MakePart(false);
    SunPart = MakePart(false);
    LinePart = MakePart(false);
    CatchPart = MakePart(false);
    CatchPart->SetVisibility(false);
    RodPart = MakePart();
    WorldFire = UMaterialInstanceDynamic::Create(QuestAssets::Startup<UMaterialInterface>(GetWorld(), TEXT("/Game/M_Flame.M_Flame")), this);
    Haze = QuestAssets::Startup<UMaterialInterface>(GetWorld(), TEXT("/Game/M_Haze.M_Haze"));
    Meadow::Mesh Pole;
    Meadow::Rod(Pole);
    Pole.Apply(RodPart, Surface);
    ContactShade = QuestAssets::Startup<UMaterialInterface>(GetWorld(), TEXT("/Game/M_Contact.M_Contact"));
    PailPart = MakePart();
    BailPart = MakePart();
    PailFish = MakePart(false);
    PailFish->SetVisibility(false);
    PailContact = MakePart(false);
    {
        Meadow::Mesh Pail, Bail, Footprint(false);
        Meadow::Angling::BuildBucket(Pail, Bail);
        Pail.Apply(PailPart, Surface);
        Bail.Apply(BailPart, Surface);
        Footprint.GroundShade(0, 0, 53, 55, .79f);
        Footprint.Apply(PailContact, ContactShade);
        PailPart->SetVisibility(false);
        BailPart->SetVisibility(false);
        PailContact->SetVisibility(false);
    }
    Meadow::Mesh Shade;
    Shade.GroundShade(0, -130, 93, 119, .57);
    LeadContact = MakePart(false);
    RearContact = MakePart(false);
    FootShade = MakePart(false);
    Shade.Apply(FootShade, ContactShade);
    FootShade->SetWorldLocation(FVector(0, 0, -2.3));
    EnemyShade = MakePart(false);
    FishingWater = MakePart(false);
    Legs = MakePart();
    LeadShin = MakePart();
    RearShin = MakePart();
    LeadBoot = MakePart();
    RearBoot = MakePart();
    Arm = MakePart();
    Shoulder = MakePart();
    GuardShoulder = MakePart();
    GuardShoulder->SetWorldScale3D({-1, 1, 1});
    OffHand = MakePart();
    RightGlove = MakePart();
    LeftGlove = MakePart();
    Vambrace = MakePart();
    Body = MakePart();
    Headgear = MakePart();
    Sword = MakePart();
    Scarf = MakePart();
    FallenRig = Bestiary::CreateRig(*Stage);
    FallenShade = MakePart(false);
    auto *Burn = QuestAssets::Startup<UMaterialInterface>(GetWorld(), TEXT("/Game/M_Defeat.M_Defeat"));
    // A live beast wears the same material as its final frame. The cut
    // plane starts below its feet and rises only once the impact lands.
    Ashes = UMaterialInstanceDynamic::Create(Burn, this);
    EnemySkin = UMaterialInstanceDynamic::Create(Burn, this);
    HeroRig = Cinema::Rig(*Stage);
    BeastRig = Bestiary::CreateRig(*Stage);
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("QuestRigAudit")))
    {
        const bool Passed = Bestiary::Audit(BeastRig);
        FPlatformMisc::RequestExitWithStatus(false, Passed ? 0 : 1);
        return;
    }
#endif
    for (const auto Preset : {Meadow::Figure::Rowan, Meadow::Figure::Aspen})
    {
        const TCHAR *Name = Meadow::Build(Preset).Mesh;
        auto *Sculpted = QuestAssets::Startup<USkeletalMesh>(GetWorld(), *FString::Printf(TEXT("/Game/Figures/%s.%s"), Name, Name));
        for (const TCHAR *Bone : {TEXT("Pelvis"), TEXT("Chest"), TEXT("Neck"), TEXT("Head"), TEXT("Blink"), TEXT("GuardGrip")})
            if (!Sculpted || Sculpted->GetRefSkeleton().FindBoneIndex(Bone) == INDEX_NONE)
            {
                UE_LOG(LogTemp, Error, TEXT("Missing %s mesh or rig. Check Content/Figures."), Name);
                return;
            }
        HeroMeshes.Add(Sculpted);
    }
    Sparks = MakePart(false);
    CounterSparks = MakePart(false);
    if (!PrepareImpacts())
        return;
    Sheen = MakePart(false);
    Spell = MakePart(false);
    for (auto Part : {Legs, LeadShin, RearShin, LeadBoot, RearBoot, Arm, Shoulder, GuardShoulder, OffHand, Vambrace, Body,
                      Headgear, Sword, Scarf, LeftGlove, RightGlove})
        Part->SetLightingChannels(true, true, false);
    Reviewing = FParse::Param(FCommandLine::Get(), TEXT("QuestReview"));
    FString TakeName;
    if (Reviewing && FParse::Value(FCommandLine::Get(), TEXT("QuestTake="), TakeName))
    {
        AnimatedReview = FParse::Param(FCommandLine::Get(), TEXT("QuestMotion"));
        Studying = FParse::Param(FCommandLine::Get(), TEXT("QuestStudy"));
        Forms = FParse::Param(FCommandLine::Get(), TEXT("QuestForms"));
        // Use the player's F2 view without suppressing the scene fade.
        HiddenUI = FParse::Param(FCommandLine::Get(), TEXT("QuestClean"));
#if WITH_EDITOR
        if (FParse::Param(FCommandLine::Get(), TEXT("QuestReviewBatch")) && !StartAudit(TakeName))
            return;
#endif
        Sequence = FPaths::MakeValidFileName(TakeName);
        FString Json;
        auto Path = FPaths::ProjectSavedDir() / TEXT("ArtReview") /
                    (FPaths::GetBaseFilename(TakeName) + TEXT(".json"));
        if ((AnimatedReview || Studying) && FParse::Param(FCommandLine::Get(), TEXT("QuestClip")))
        {
            // clip.py owns this temporary take directory. No persistent
            // frames in Screenshots and no reuse of another recording.
            if (!Sequence.StartsWith(TEXT("Render_")) || Sequence != TakeName)
                return;
            const FString Folder = FPaths::ProjectSavedDir() / TEXT("Clips") / Sequence;
            Path = Folder / TEXT("take.json");
            Sequence = FPaths::ConvertRelativePathToFull(Folder / TEXT("frame"));
        }
        if (FFileHelper::LoadFileToString(Json, *Path) &&
            FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Take))
            for (const auto &Frame : Take->Values)
                Shots.Add(FString(Frame.Key));
        if (Shots.IsEmpty())
        {
            UE_LOG(LogTemp, Error, TEXT("Missing review take"));
            return;
        }
        Run.Frame = Take->GetObjectField(Shots[0]);
#if WITH_EDITOR
        if (FParse::Param(FCommandLine::Get(), TEXT("QuestWriteStills")))
            CaptureHandle = UGameViewportClient::OnScreenshotCaptured().AddUObject(this, &AMeadowHUD::SaveStill);
#endif
        Ready = true;
    }
    else if (!Reviewing)
    {
#if !UE_BUILD_SHIPPING
        if (!StartProbe())
            return;
#endif
        Ready = Run.Open();
    }
    if (Ready)
    {
        Pose();
        LastRealtime = LastStep = FPlatformTime::Seconds();
    }
    else
        UE_LOG(LogTemp, Error, TEXT("Quest did not start. An earlier LogQuest line says why."));
}

const Meadow::Physique &AMeadowHUD::Hero() const
{
    return Meadow::Build(Appearance ? Appearance->Body : Meadow::Figure::Rowan);
}

Meadow::Outfit AMeadowHUD::Loadout() const
{
    Meadow::Outfit Gear;
    // CharacterInfo is the same read-only snapshot used by the picker.
    // Changing rows never loads a session or consumes offline progress.
    const Trials::List Empty;
    const Trials::List *Loadout = &Run.Frame->GetArrayField(TEXT("equipment"));
    const auto &Roster = RosterPreview;
    FString Figure;
    Run.Frame->TryGetStringField(TEXT("figure"), Figure);
    if (Roster)
    {
        const auto &Heroes = Roster->GetArrayField(TEXT("heroes"));
        const int Cursor = Roster->GetIntegerField(TEXT("cursor"));
        const Trials::List *Preview = nullptr;
        const bool Creating = Roster->GetStringField(TEXT("page")) == TEXT("create");
        const bool Chosen = !Creating && Heroes.IsValidIndex(Cursor) &&
                            Heroes[Cursor]->AsObject()->TryGetArrayField(TEXT("equipment"), Preview);
        Loadout = Chosen ? Preview : &Empty;
        // The name page shows the figure as it is being chosen.
        if (Creating)
            Roster->TryGetStringField(TEXT("figure"), Figure);
        else if (Chosen)
        {
            Heroes[Cursor]->AsObject()->TryGetStringField(TEXT("figure"), Figure);
            Heroes[Cursor]->AsObject()->TryGetNumberField(TEXT("ascension"), Gear.Ascension);
        }
    }
    else if (const auto Journal = Run.Object(TEXT("journal")))
        Journal->TryGetNumberField(TEXT("ascension"), Gear.Ascension);
    for (const auto &Value : *Loadout)
    {
        const auto &Row = Value->AsArray();
        const FString Slot = Row[0]->AsString();
        const Meadow::Piece Part{Row[2]->AsString(), Row[3]->AsString()};
        if (Slot == TEXT("Weapon"))
            Gear.Weapon = Part;
        if (Slot == TEXT("Armor"))
            Gear.Armor = Part;
        if (Slot == TEXT("Helmet"))
            Gear.Helmet = Part;
        if (Slot == TEXT("Gloves"))
            Gear.Gloves = Part;
        if (Slot == TEXT("Boots"))
            Gear.Boots = Part;
        if (Slot == TEXT("Amulet"))
            Gear.Amulet = Part;
        if (Slot == TEXT("Ring"))
            Gear.Ring = Part;
    }
    Gear.Body = Figure == TEXT("female") ? Meadow::Figure::Aspen : Meadow::Figure::Rowan;
    // At rest a bare head leaves the cowl pooled against the scarf.
    // Only change it under the existing fade at the water's edge. A hood
    // cannot hold long hair, so there it stays down.
    const bool AtWater = OnLocation ? LastScene.Z == 1 : FromScene.Z == 1;
    Gear.HoodDown = !Gear.Helmet.Worn() && (Roster || AtWater || Meadow::Build(Gear.Body).LongHair);
#if !UE_BUILD_SHIPPING
    if (Reviewing && !AnimatedReview && !Gear.Helmet.Worn())
        Run.Frame->TryGetBoolField(TEXT("hoodDown"), Gear.HoodDown);
#endif
    return Gear;
}

void AMeadowHUD::Dress()
{
    if (!KeepsClothes())
        Wear(Loadout());
}

namespace
{
const FName HelmetSocket(TEXT("head"));
}

void AMeadowHUD::Wear(const Meadow::Outfit &Gear)
{
    if (Appearance.IsSet() && Appearance.GetValue() == Gear)
        return;
    TRACE_CPUPROFILER_EVENT_SCOPE(QuestHero_Equip);
    // A different weapon or body has no previous grip to follow.
    if (!Appearance || Appearance->Body != Gear.Body || Appearance->Weapon.Model != Gear.Weapon.Model)
        Palms.SharedGrip = false;
    // A new rig or sole invalidates the support marks. Refitting a helmet
    // during a stop must keep the same planted foot and weight transfer.
    if (!Appearance || Appearance->Body != Gear.Body || Appearance->Boots.Model != Gear.Boots.Model)
    {
        Walker.Forget();
        Bore.Reset();
    }
    if (!Appearance || Appearance->Body != Gear.Body)
    {
        HeroRig->SetSkinnedAssetAndUpdate(HeroMeshes[int(Gear.Body)]);
        for (int32 Slot = 0; Slot < HeroRig->GetNumMaterials(); ++Slot)
            HeroRig->SetMaterial(Slot, Surface);
    }
    FitMannequin(Gear);
    if (!Appearance || !(Appearance->Weapon == Gear.Weapon))
        EdgeHistory.Reset();
    Meadow::Traveler ModelParts(Gear);
    if (Gear.Ascension > 0)
    {
        TGuardValue<bool> RoadCrest(ModelParts.Headgear.FinishCuts, true);
        Cinema::AscensionCrest(ModelParts.Headgear, Gear);
    }
    ModelParts.LeadShin.Apply(LeadShin, Surface);
    ModelParts.RearShin.Apply(RearShin, Surface);
    ModelParts.LeadBoot.Apply(LeadBoot, Surface);
    ModelParts.RearBoot.Apply(RearBoot, Surface);
    ModelParts.Legs.Apply(Legs, Surface);
    ModelParts.Headgear.Apply(Headgear, Surface);
    ModelParts.Chest.Apply(Body, Surface);
    ModelParts.OffHand.Apply(OffHand, Surface);
    RightHand = MakeShared<Meadow::Handwear>(Gear, true);
    LeftHand = MakeShared<Meadow::Handwear>(Gear, false);
    RightHand->Show(RightGlove, Surface);
    LeftHand->Show(LeftGlove, Surface);
    ModelParts.Arm.Apply(Arm, Surface);
    ModelParts.Shoulder.Apply(Shoulder, Surface);
    ModelParts.Shoulder.Apply(GuardShoulder, Surface);
    ModelParts.Vambrace.Apply(Vambrace, Surface);
    // The fitted Rowan rig and Aspen both twist about the elbow-to-wrist line.
    Palms.CommonAxis = Gear.Body == Meadow::Figure::Aspen || HeroRig->GetBoneIndex(TEXT("ForearmRollR7")) != INDEX_NONE;
    Palms.Bare = !Gear.Gloves.Worn();
    SwordSide.Wear(true, Shoulder, Arm, Vambrace, RightGlove, HeroRig, Palms);
    GuardSide.Wear(false, GuardShoulder, nullptr, OffHand, LeftGlove, HeroRig, Palms);
    ModelParts.Cape.Apply(Scarf, Surface);
    {
        const Meadow::Tunic::Allowance Lining(ModelParts.Skirt.Get(), Body, Legs);
        Cape.Tailor(Gear, Scarf, Body, Legs);
    }
    ModelParts.Weapon.Apply(Sword, Surface);
    const bool Spear = Gear.Weapon.Is(TEXT("Spear"));
    const FVector Shaft = Spear ? Meadow::LanceAxis : FVector::UpVector;
    Skirt = MoveTemp(ModelParts.Skirt);
    if (Skirt)
        Skirt->Tailor(Legs, Sword, Shaft);
    RightHaft = Meadow::Handwear::Girth(ModelParts.Weapon, Shaft, 0.);
    LeftHaft = Meadow::Handwear::Girth(ModelParts.Weapon, Shaft, Spear ? 46. : -Meadow::GreatswordSpacing);
    Bodice = {};
    Appearance = Gear;
    ResetPose(HeroRig, FVector::ZeroVector, Hero().Skull.Z);
    const bool Female = Gear.Body == Meadow::Figure::Aspen;
    const auto *Motion = CastChecked<UHeroMotion>(Mannequin->GetAnimInstance());
    verifyf(Headgear->AttachToComponent(Mannequin, FAttachmentTransformRules::KeepRelativeTransform, HelmetSocket),
            TEXT("Head attachment lost its socket"));
    Headgear->SetRelativeTransform(Motion->Helmet(Hero().Skull, Female ? .86 : 1., UHeroMotion::ScaleFor(Female)));
    Measure(Gear);
}

// Rigging, grip constraints and cloth are solved about the same standing
// mark. Carry all of them, down to each contact shadow, along the route.
// The pole stays on its fork. It may be picked up only after planting.
void AMeadowHUD::WalkRig()
{
    const bool Acting = Staged.IsSet();
    const FVector Pivot(0, -131, -3);
    FVector Travelled;
    FQuat Facing;
    Whereabouts(Travelled, Facing);
    if (Acting)
        Facing = Staged->Facing();
    FootShade->SetWorldLocationAndRotation(Acting ? Staged->Feet + Facing.RotateVector(FVector(0, 0, -2.3) - Pivot) : Travelled + FVector(0, 0, -2.3),
                                           Acting ? Facing : FQuat::Identity);
    if (Travel >= 1 && !AtRoster && !Acting)
        return;
    auto Place = [&](USceneComponent *Part) {
        const auto Local = Part->GetComponentTransform();
        Part->SetWorldLocationAndRotation(Pivot + Travelled + Facing.RotateVector(Local.GetLocation() - Pivot),
                                          Facing * Local.GetRotation());
    };
    Place(HeroRig);
    for (auto Part : {Legs, LeadBoot, RearBoot, LeadShin, RearShin, Body, Shoulder, GuardShoulder, Arm, OffHand,
                      Vambrace, LeftGlove, RightGlove, Sword, LeadContact, RearContact})
        Place(Part);
    if (Acting && Staged->Aloft > .5)
    {
        // Nothing touches the ground in the air. The body still casts its own shadow.
        for (auto Patch : {FootShade, LeadContact, RearContact})
            Patch->SetWorldLocation(FVector(0, 0, -2000));
    }
}

// Solve both legs on the stationary road. Use the same transformed knee
// and ankle for the skeleton, rigid greaves and planted soles.
void AMeadowHUD::Footfalls(double Walk, const FQuat &Hips, const Rowan::Weight &Action,
                            const UHeroMotion *Playback, FHeroIK &Goals)
{
    const auto Space = EBoneSpaces::WorldSpace;
    const bool Paced = Pacing();
    FVector Stood[2];
    double Faced[2];
    for (int S : {-1, 1})
    {
        const bool Lead = S == 1;
        const FString Side = Lead ? TEXT("Lead") : TEXT("Rear");
        const FName Thigh(*(Side + TEXT("Thigh"))), Shin(*(Side + TEXT("Calf"))),
            Boot(*(Side + TEXT("Foot")));
        FTransform A = HeroRig->GetBoneTransformByName(Thigh, Space);
        FTransform B = HeroRig->GetBoneTransformByName(Shin, Space);
        FTransform C = HeroRig->GetBoneTransformByName(Boot, Space);
        const FVector Origin = A.GetLocation();
        const FVector &RestKnee = Hero().Knee(Lead), &RestAnkle = Hero().Ankle(Lead);
        const double Sole = Hero().Foot;
        FVector Joint, Ankle, Target;
        FQuat Lower, FootTurn;
        BendBoot(Lead, !Playback && Paced ? Paces.Feet[Lead].Bend : 0.);
        if (Playback)
        {
            const FName Calf(Lead ? TEXT("calf_l") : TEXT("calf_r"));
            const FName Foot(Lead ? TEXT("foot_l") : TEXT("foot_r"));
            Joint = FVector(0, -131, -3) + Playback->Point(Calf);
            Ankle = FVector(0, -131, -3) + Playback->Point(Foot);
            Lower = Playback->Turn(Calf);
            FootTurn = Playback->Turn(Foot);
        }
        else
        {
            const FVector U = Hips.UnrotateVector(B.GetLocation() - Origin);
            const FVector V = Hips.UnrotateVector(C.GetLocation() - B.GetLocation());
            // The legs of the bind pose differ, for a fight. Walk on a matched pair.
            // A close stance also needs the matched pair. Leave the fighting
            // stance and the last part of the weight transfer on the old rig.
            const double Together = Staged && Appearance && Appearance->Body == Meadow::Figure::Aspen ? Staged->Gather : 0.;
            const double Match = FMath::Lerp(Walk, 1., .9 * Together);
            const double LengthA = FMath::Lerp(U.Size(), WalkBuild.Thigh, Match), LengthB = FMath::Lerp(V.Size(), WalkBuild.Calf, Match);

            FQuat KneeTurn = FQuat::Identity;
            if (Paced)
            {
                PlantedBoot(Lead, Target, FootTurn);
                if (Staged.IsSet())
                    Target += Lead ? Staged->Lead : Staged->Rear;
                if (Staged.IsSet() && Staged->Kneel > 0.)
                {
                    // The right knee comes down behind the left foot, on its toes.
                    const double Down = Staged->Kneel;
                    Target += (Lead ? FVector(3, 9, 0) : FVector(-2, -16, 19)) * Down;
                    if (!Lead)
                        FootTurn = FRotator(0, 0, 52. * Down).Quaternion() * FootTurn;
                }
                if (Staged.IsSet())
                    FootTurn = FootTurn * FRotator(0, 0, Lead ? Staged->LeadToe : Staged->RearToe).Quaternion();
            }
            else
            {
                // A stationary pivot or a strike outside the montage set.
                double Lift;
                const FQuat Turn = FRotator(0, WalkPath.FootYaw(Travel, Lead, Lift), 0).Quaternion();
                const FQuat Roll = FRotator(0, Lead ? Action.Step / 6. : -.62 * Action.Heel,
                                              Lead ? Action.Roll : Action.Heel).Quaternion();
                const FVector Pivot(0, (Lead ? -9 : 34) * Sole, -13);
                const FVector Stance(RestAnkle.X, Lead ? 28. + Action.Step : -34.,
                                     RestAnkle.Z + Lift + (Lead ? Action.Raise : 0.));
                FootTurn = Turn * Roll;
                Target = FVector(0, -131, -3) + Turn.RotateVector(Stance + Pivot - Roll.RotateVector(Pivot));
            }
            const FVector Forward = KneeTurn.RotateVector({FMath::Lerp(.23, .08, Walk) * S, 1, 0});
            // A staged boot on measured ground already has a support mark.
            // Clamping it to the leg's reach makes the heel rise as we breathe.
            const bool Plant = (Paced && Staged && Staged->Ground && Paces.Feet[Lead].Down) ||
                               (!Paced && Walk == 0 && (Action.Drive > 0 || Action.Coil > 0 || Action.Step > 0));
            const auto Placed = Meadow::PlaceLeg(Origin, B.GetLocation(), C.GetLocation(),
                                                  LengthA, LengthB, Forward, Target, Plant);
            Joint = Placed.Knee;
            Ankle = Placed.Ankle;
            const FQuat Upper = FQuat::FindBetweenVectors(U, Joint - Origin);
            Lower = FQuat::FindBetweenVectors(V, Ankle - Joint);
            A.SetRotation(Upper * Hips.Inverse() * A.GetRotation());
            B.SetRotation(Lower * Hips.Inverse() * B.GetRotation());
            C.SetRotation(FootTurn * Hips.Inverse() * C.GetRotation());
            // Trousers are cut for the bent knee of a fight. As a walk straightens
            // it, let the shin glide into the boot rather than pinch the cloth.
            const auto Bend = [](const FVector &Upper, const FVector &Lower) {
                return acos(FMath::Clamp(Upper.GetSafeNormal() | Lower.GetSafeNormal(), -1., 1.));
            };
            const double Glide = Walk * FMath::Clamp(6. * (Bend(U, V) - Bend(Joint - Origin, Ankle - Joint)), 0., 4.);
            B.SetLocation(Joint + (Ankle - Joint).GetSafeNormal() * Glide);
            C.SetLocation(Ankle);
            HeroRig->SetBoneTransformByName(Thigh, A, Space);
            HeroRig->SetBoneTransformByName(Shin, B, Space);
            HeroRig->SetBoneTransformByName(Boot, C, Space);
            Goals.Feet[!Lead] = FTransform(FootTurn, Ankle - FVector(0, -131, -3));
        }
        // Sample the fitted heel through the turn as well as the walk.
        // The first graph frame needs the preceding pivot, even late in a session.
        const FVector HeelOffset = FootTurn.RotateVector({0., -10. * Sole, -RestAnkle.Z});
        const FVector ToeOffset = FootTurn.RotateVector({0., 33. * Sole, -RestAnkle.Z});
        const FVector World = Mannequin->GetComponentTransform().TransformPositionNoScale(
            Ankle + HeelOffset - FVector(0, -131, -3));
        if (Playback)
        {
            // The rigid boot is deeper than a mannequin foot.
            const double Speed = Clock > BootAt[Lead] ? FVector::Dist2D(World, BootMark[Lead]) / (Clock - BootAt[Lead]) : 0.;
            const double Lift = Walk > 0. ? 1.5 * FMath::SmoothStep(12., 90., Speed) : 0.;
            Ankle.Z += FMath::Max(0., Lift - 3. - Ankle.Z - FMath::Min(HeelOffset.Z, ToeOffset.Z));
            Target = Ankle;
        }
        BootAt[Lead] = Clock;
        BootMark[Lead] = World;
        Stood[Lead] = Target;
        Faced[Lead] = FootTurn.Rotator().Yaw;
        (Lead ? LeadShin : RearShin)
            ->SetWorldLocationAndRotation(Joint - Lower.RotateVector(RestKnee), Lower);
        (Lead ? LeadBoot : RearBoot)
            ->SetWorldLocationAndRotation(Ankle - FootTurn.RotateVector(RestAnkle), FootTurn);

        // Use the actual heel and toe, including the turn about the ball
        // of the rear foot. Keep the broad body penumbra under the pelvis.
        const FVector Heel = Ankle + HeelOffset;
        const FVector Toe = Ankle + ToeOffset;
        const double Clearance = FMath::Max(0., FMath::Min(Heel.Z, Toe.Z) + 3.);
        // Use the solved sole on both the animation graph and the pier.
        // Require a real lift before a plant so a rocking heel stays quiet.
        bool &Raised = RaisedBoot[Lead];
        if (Staged || Film || AtRoster || Walk <= 0. || Reviewing)
            Raised = false;
        else if (Clearance > 3.)
            Raised = true;
        else if (Raised && Clearance < .9)
        {
            Raised = false;
            const FIntVector Floor = OnLocation ? LastScene : FromScene;
            const bool Soft = Floor.Z == 0 && (Floor.X <= 2 || Floor.X == 6 || Floor.X == 9 || Floor.X == 27);
            QuestAudio::Cue(GetWorld(), Floor.Z == 1 ? TEXT("StepWood") : Soft ? TEXT("StepGrass") : TEXT("StepStone"));
        }
        const double Fade = FMath::SmoothStep(0., 13., Clearance);
        const double Roll = FMath::Clamp((Heel.Z - Toe.Z) / 38., -.42, .42);
        const FVector Center = FMath::Lerp(Heel, Toe, .5 + Roll);
        auto *Shadow = Lead ? LeadContact.Get() : RearContact.Get();
        const int Opacity = FMath::RoundToInt(20. * (1 - .88 * Fade));
        int32 &Painted = SoleOpacity[Lead ? 1 : 0];
        if (Opacity != Painted)
        {
            Painted = Opacity;
            Meadow::Mesh Contact(false);
            Contact.GroundShade(0, 0, 38, 54, Opacity * .046);
            Contact.Apply(Shadow, ContactShade);
        }
        Shadow->SetWorldLocationAndRotation({Center.X, Center.Y, -2.25}, FRotator(0, FootTurn.Rotator().Yaw, 0));
        Shadow->SetWorldScale3D({1 + .17 * Fade, 1 - .8 * FMath::Abs(Roll), 1});
    }
    if (!Playback && !Paced)
        StandStill(Stood, Faced);
}

USkeletalMeshComponent *AMeadowHUD::StrikeTarget() const
{
    // The hit can retire its victim on the very frame held for contact.
    // Follow that body through recoil, even if its successor is already arriving.
    if (Dispersing && PastShape.Mesh && FallenRig->IsVisible() && Clock - FallTime < .22)
        return FallenRig;
    return BeastRig->IsVisible() ? BeastRig.Get() : nullptr;
}

void AMeadowHUD::Pose()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(QuestHero_Pose);
    const bool StillFire = QuestPreferences::ReducedMotion() || (Reviewing && !AnimatedReview && !Studying);
    WorldFire->SetScalarParameterValue(TEXT("BreezeSeconds"), StillFire ? 0.f : Clock);
    CombatPose();
    PassagePose();
    TGuardValue<Trials::View> Presentation(Run.Frame, ShownFrame);
    // Track sideways to frame the hero in the open half of a decision or
    // roster. The perspective change happens entirely in presentation time.
    const auto Page = Shore.Quiet ? nullptr : Run.Object(TEXT("panel"));
    const Trials::View *Story = nullptr;
    const bool Dialogue = Page && Page->TryGetObjectField(TEXT("decision"),Story) && !Film;
    // A roster link replaces the panel, but the world behind it still belongs
    // to the selected row. The top-level hero is the last one who played.
    const Trials::View *Lobby = nullptr, *Book = nullptr;
    if (Page && Page->TryGetObjectField(TEXT("lobby"), Lobby))
        RosterPreview = *Lobby;
    else if (!(Dialogue && (*Story)->GetStringField(TEXT("mode")) == TEXT("BrowserLink")) &&
             !(Page && Page->TryGetObjectField(TEXT("achievements"), Book) && (*Book)->GetBoolField(TEXT("lobby"))))
        RosterPreview.Reset();
    const bool Select = RosterPreview.IsValid();
    const bool Roster = Select || (Page && Page->HasField(TEXT("accounts")));
    if (Sheet && !Page)
        EquipmentIcons.Start(FSoftObjectPath(TEXT("/Game/T_Armory.T_Armory")));
    else
        EquipmentIcons.Reset();
    const float Goal = (Dialogue || Select || (Sheet && !Page)) ? 1.f : 0.f;
    if (Goal != FocusGoal)
    {
        FocusFrom = FocusAmount;
        FocusGoal = Goal;
        FocusAt = Clock;
    }
    FocusAmount = Reviewing && !AnimatedReview
                      ? Goal
                      : FMath::Lerp(FocusFrom,FocusGoal,FMath::SmoothStep(0., .43, Clock - FocusAt));
    RoadCamera->SetActorLocation(FVector(-1550,0,365) + FocusAmount*FVector(183,0,-30));
    RoadCamera->GetCameraComponent()->PostProcessSettings.DepthOfFieldFocalDistance=1576-185*FocusAmount;
    FlightScene();
    VaultScene();
    HavenScene();
    ForgeScene();
    StormScene();
    DeepScene();
    const auto FishingNow = Roster ? nullptr : Run.Object(TEXT("fish"));
    const auto Dungeon = Roster ? nullptr : Run.Object(TEXT("dungeon"));
    // A prestige can remove every item while the hero is on the dock.
    // Change silhouette under the covered cut, never mid-lift.
    const bool Packing = Appearance.IsSet() && !FishingNow &&
                         (LastScene.Z == 1 || (FromScene.Z == 1 && !OnLocation));
    if (!Packing && !FilmCovers())
        Dress();
    SetLocation(Roster, FishingNow, Dungeon);
    FollowRoad();
    ShootFilm();
    if (auto *Audio = GetWorld()->GetSubsystem<UQuestGameplayAudio>())
        Audio->Present(GameplayScore(), Roster || Page || Sheet || GameMenu.IsOpen());
#if !UE_BUILD_SHIPPING
    if (Reviewing && !AnimatedReview && !Studying)
    {
        FString Detail;
        Run.Frame->TryGetStringField(TEXT("fitting"), Detail);
        // Use the film's actual attachment points and carrying pose for
        // the rear view. The ordinary grip view keeps both hands engaged.
        if (Detail == TEXT("back") || Detail == TEXT("crest") || Detail == TEXT("cuirass") ||
            Detail == TEXT("orbit"))
        {
            Staged.Emplace();
            Staged->Feet = FVector(0, -131, -3);
            Staged->Heading = 90.;
            Staged->Stow = Detail == TEXT("back") ? 1. : 0.;
            Cape.Hang();
        }
    }
#endif
    AwaitGuardian();
    // In a scene the hero stands apart from the road, with no blow, walk or
    // catch of the running game in the pose. All of that goes on afterwards.
    const bool Acting = Staged.IsSet();
    TGuardValue<float> NoTravel(Travel, Acting ? 1.f : Travel), NoBlow(HitTime, Acting ? 100.f : HitTime),
        NoWound(HurtTime, Acting ? 100.f : HurtTime), NoCoffer(InspectCoffer, Acting ? 0.f : InspectCoffer);
    TGuardValue<bool> Arrived(OnLocation, Acting || OnLocation), Awake(AtRoster, !Acting && AtRoster), Calm(Retreat, !Acting && Retreat);
    TGuardValue<double> NoAisle(AisleStart, Acting ? -1. : AisleStart);
    TGuardValue<FIntVector> Here(LastScene, Acting ? FIntVector(1, 1, 0) : LastScene), There(FromScene, Acting ? FIntVector(1, 1, 0) : FromScene);
    if (Acting)
        Wear(Staged->Gear ? *Staged->Gear : Loadout());
    else if ((Packing && OnLocation) || (FishingNow && OnLocation && !Appearance->Helmet.Worn() && !Appearance->HoodDown))
        Dress();
    const auto Fish = OnLocation && !Acting ? FishingNow : nullptr;
    const bool Boss =
        Run.Flag(TEXT("boss")) || (Dungeon && Dungeon->GetStringField(TEXT("room")) == TEXT("Boss"));
    // Nobody waits on the road until the scene there hands it over.
    FString Name = Roster || Fish || !OnLocation || WaitingRoom || (Acting && Film && Film->OnRoad()) ? FString() : Run.Text(TEXT("enemy"));
    // Quest has named the last guardian of the zone. It comes while the hero rests.
    if (Name.IsEmpty() && GateGuard.Coming)
        Name = GateGuard.Name;
    USkeletalMesh *Beast = BeastRig->GetSkeletalMeshAsset();
    int32 Encounter = LastEncounter;
    Run.Frame->TryGetNumberField(TEXT("encounter"), Encounter);
    const bool Changing = Name != Model || LastEncounter != Encounter;
    const auto NextShape = Changing ? Bestiary::Identify(Name, Run.Text(TEXT("archetype")), Boss, Run.Number(TEXT("zoneId"))) : Shape;
    if (Changing && !Name.IsEmpty())
        EncounterRequest.Start(Cinema::BodyPath(NextShape));
    else
        EncounterRequest.Reset();
    // Only the current target can retire the previous rig. Reading a mesh
    // never pauses Quest or delays the rest of this frame.
    const bool AwaitingEnemy = EncounterRequest.State() == QuestAssets::EState::Pending;
    if (Changing && !AwaitingEnemy)
    {
        if (!Roster && !Model.IsEmpty() && (!Reviewing || AnimatedReview))
        {
            const bool Down = Encounter != LastEncounter || Run.Frame->GetNumberField(TEXT("reward")) > 0;
            RetireEnemy(Down);
        }
        LastEncounter = Encounter;
        Model = Name;
        Shape = NextShape;
        Beast = EncounterRequest.Get();
        if (!Beast)
            Bestiary::ReleaseRig(BeastRig);
        if (!Model.IsEmpty())
        {
            double Front = Shape.Front;
            GuardZ = 98;
            if (Beast)
            {
                BeastRig->SetSkinnedAssetAndUpdate(Beast);
                EnemySkin->SetScalarParameterValue(TEXT("Height"), -200.f);
                EnemySkin->SetVectorParameterValue(TEXT("Burn"), FLinearColor(4.f, 1.27f, .14f));
                // All the paint is on the vertices. Interchange may retain
                // an unused first slot when the same FBX is reimported.
                UMaterialInstanceDynamic *Skin = EnemySkin;
                if (const FString Paint = Cinema::Coating(Shape); !Cinema::Painted(Shape))
                    Skin = UMaterialInstanceDynamic::Create(QuestAssets::Startup<UMaterialInterface>(GetWorld(), *FString::Printf(TEXT("/Game/%s.%s"), *Paint, *Paint)), this);
                for (int32 Slot = 0; Slot < BeastRig->GetNumMaterials(); ++Slot)
                    BeastRig->SetMaterial(Slot, Skin);
                // Use the solid lens for spacing. The satellites swing
                // past the blade without taking the load of a strike.
                if (BeastRig->GetBoneIndex(TEXT("Lens")) != INDEX_NONE)
                    Front *= .51;
                else if (BeastRig->GetBoneIndex(TEXT("Chest")) != INDEX_NONE &&
                         (BeastRig->GetBoneIndex(TEXT("Maul")) != INDEX_NONE ||
                          BeastRig->GetBoneIndex(TEXT("Channel")) != INDEX_NONE))
                    Front += 25.;
                GuardZ = Bestiary::GuardHeight(BeastRig, Shape, Boss ? 1.13 : 1.);
            }
            else
            {
                UE_LOG(LogTemp, Error, TEXT("Encounter %s in zone %d is missing its skeletal mesh"), *Model,
                       int(Run.Number(TEXT("zoneId"))));
            }
            EnemyFront = Front;
            if (Beast)
            {
                Meadow::Mesh Occlusion;
                if (!Boss && !GateGuard.Coming && Shape.Span >= 150 && BeastRig->GetBoneIndex(TEXT("FrontNearFoot")) != INDEX_NONE)
                    QuestAudio::Cue(GetWorld(), TEXT("Growl"));
                Meadow::ContactPoints(Occlusion, Shape, BeastRig);
                Occlusion.Apply(EnemyShade, ContactShade);
            }
            // Each arrival gets a slightly different cadence and arc, even
            // for consecutive enemies of the same species. No gameplay RNG.
            FRandomStream Approach(GetTypeHash(Model) ^ uint32(Encounter) ^ (uint32(Visit) * 7919u));
            ArrivalDuration = (Boss ? 1.24f : 1.096f) * Approach.FRandRange(.963f, 1.05f);
            // Include the rendered extent, but keep knee travel within the
            // reach of small rigs. The actual gait accounts for boss scale.
            const double Stride = FMath::Clamp(123. + Shape.Span * .43, 169., 205.);
            ApproachStride = Stride * Approach.FRandRange(.964f, 1.044f);
            double Interval = 0;
            if (Run.Frame->TryGetNumberField(TEXT("swingSeconds"), Interval) && Interval > 0)
                ArrivalDuration = FMath::Min(ArrivalDuration, float(Interval + ContactTime));
            BeastPhase = Approach.FRandRange(0.f, 4.f);
            SpawnTime = 0;
        }
    }
    // Re-evaluate reach when a weapon changes, even if the encounter
    // continues with the same enemy.
    if (Appearance && !Model.IsEmpty())
    {
        const auto &Steel = Appearance->Weapon;
        // Keep the same approach to the working end as the starter.
        // A shared stopping mark left the dagger short of a coiling adder.
        const double Edge = Steel.OneHandedBlade()                                ? 12. + Steel.BladeEnd() - Meadow::Piece{}.BladeEnd()
                            : Steel.Is(TEXT("Greatsword")) || Steel.Is(TEXT("Spear")) ? 89.
                            : Steel.Is(TEXT("Axe")) || Steel.Is(TEXT("Mace"))         ? 50.
                                                                                      : 65.;
        const bool Drake = Shape.Mesh && FCString::Strcmp(Shape.Mesh, TEXT("EmberDrake")) == 0;
        // The broad head of a raised maul needs a little more daylight
        // against long blades. Short weapons retain their closer mark.
        const bool Maul = Beast && BeastRig->GetBoneIndex(TEXT("Maul")) != INDEX_NONE;
        const double Limit = Shape.Span > 198 ? 212. : Drake ? 195. : Maul ? 184. : 174.;
        EnemyMark = FMath::Clamp(Edge + EnemyFront * (Boss ? 1.13 : 1.), 39., Limit);
    }
    if (Roster)
        PastShape = {};
    FadeEnemy();
    for (USkeletalMeshComponent *Rig : {BeastRig.Get(), FallenRig.Get()})
        if (auto *Skin = Cast<UMaterialInstanceDynamic>(Rig->GetMaterial(0)); Skin && Skin != EnemySkin && Skin != Ashes)
            Skin->SetScalarParameterValue(TEXT("BreezeSeconds"), Clock);
    auto Pulse = [](float Time, float Duration) {
        return FMath::Square(FMath::Max(0.f, 1 - Time / Duration));
    };
    // Presentation only. The combat events already happened in Rust.
    auto Motion = [](float T, float A, float B) { return FMath::SmoothStep(A, B, T); };
    // Aim at this frame of the opponent, including a duck during a thrust.
    const float Size = Boss ? 1.13 : 1.;
    // Reach cruising speed beyond the frame. Spend the final part of the
    // approach braking so the last footfall settles at the actual guard.
    const double Enter = FMath::Clamp(double(SpawnTime / ArrivalDuration),0.,1.);
    constexpr double Brake = .49;
    double Arrive = Enter < Brake ? 1. - Enter * 2. / (1.+Brake)
                                   : FMath::Square(1.-Enter) / (1.-Brake*Brake);
    // A fast cast may leave less room. Start the closing bound at the
    // event, including any part of a shortened windup that is still queued.
    if (Arrive > 0. && !Blows.IsEmpty())
    {
        const double Until = Blows[0].When - PresentTime;
        if (Until > 0 && Until < ArrivalDuration - SpawnTime)
            Arrive *= FMath::SmoothStep(0., double(ContactTime), Until);
    }
    if (GateGuard.Coming)
        Arrive = GateGuard.Approach();
    const bool BladeInRange = HitTime / SwingRate <= SpawnTime + .0001;
    const bool ClawsInRange = HurtTime <= SpawnTime + .0001;
    if (BladeInRange || ClawsInRange)
    {
        const float PhaseAtRange = FMath::Max(BladeInRange ? HitTime : 0.f, ClawsInRange ? HurtTime : 0.f);
        if (Studying)
            Arrive *= 1 - Motion(PhaseAtRange, 0, ContactTime);
        if (PhaseAtRange >= ContactTime)
        {
            SpawnTime = FMath::Max(SpawnTime, ArrivalDuration);
            Arrive = 0.;
        }
    }
    BeastRig->SetVisibility(Beast != nullptr);
    if (Beast)
    {
        LiveCue = {Clock, HurtTime, HitTime, Arrive, ApproachStride, BeastPhase, EnemyMark, Size};
        if (GateGuard.Coming && HurtTime > 1.)
            LiveCue.HurtTime = GateGuard.Rear();
        const auto Tip = Bestiary::Animate(BeastRig, Shape, LiveCue);
        MonsterTrace.Trace(HurtTime, Tip);
        if (GateGuard.Coming)
        {
            BeastRig->AddWorldOffset(GateGuard.Off());
            if (GateGuard.Who.Manner == Arrival::EManner::Gather)
            {
                EnemySkin->SetVectorParameterValue(TEXT("Burn"), FLinearColor(.5f, 1.7f, 2.9f));
                EnemySkin->SetScalarParameterValue(TEXT("Height"), FMath::Lerp(GateGuard.Who.Tall + 60., -60., FMath::SmoothStep(1.15, 2.5, GateGuard.Beat)));
            }
        }
        else if (GateGuard.Present)
            EnemySkin->SetScalarParameterValue(TEXT("Height"), -200.f);
    }
    GuardianSteps(Beast != nullptr);
    TickCores();
    const auto &Weapon = Appearance->Weapon;
    const bool Great = Weapon.Is(TEXT("Greatsword"));
    const bool Heavy = Weapon.Is(TEXT("Mace")) || Weapon.Is(TEXT("Axe")) || Great;
    const bool Spear = Weapon.Is(TEXT("Spear"));
    const bool Short = Weapon.Is(TEXT("Dagger")) || !Weapon.Worn();
    const bool Axe = Weapon.Is(TEXT("Axe"));
    const Rowan::Weapon Kit{Great, Heavy, Spear, Short, Axe};
    const bool OnRoad = !Acting && !AtRoster && !(OnLocation ? LastScene.Z == 1 : FromScene.Z == 1) && !Fish && !InAisle() && !LedHands;
    const bool LiveBlow = Gesture.Played && HitTime < 1.067;
    const bool Drive = Gesture.Move == Rowan::Stroke::Drive;
    const bool Cross = Gesture.Move == Rowan::Stroke::Cross;
    const bool NativeGuard = OnRoad && (Great || Weapon.OneHandedBlade()) && (Beast || Studying || LiveBlow);
    // Journey holds progress at zero through the last hit and its recovery.
    // Keep the stance and reach until the hero actually starts to leave.
    const double Swing = NativeGuard && LiveBlow && (Travel == 0.f || Travel >= 1.f) ? HitTime : -1.;
    // Uncovered actions still use their original hands, timing and weight shift.
    auto K = NativeGuard || AtRoster ? Rowan::Key{} : Rowan::Strike(HitTime, Kit, Gesture);
    const double Guard = 1 - FMath::SmoothStep(.0, .136, double(HitTime)) +
                         FMath::SmoothStep(Short ? .68 : .74, Short ? .846 : 1., double(HitTime));
    const bool AwayFromCombat = !Studying && (!Reviewing || AnimatedReview) && !AtRoster && !Beast && !GateGuard.Coming &&
                                !FishingNow && !(FromScene.Z == 1 && !OnLocation);
    if (const double Set = NativeGuard ? 0. : GateGuard.Brace(); Set > 0.)
    {
        // Lower and wider, with the weight back. The free arm comes up
        // before the face when the breath of the thing arrives.
        const double Up = GateGuard.Shield(), Dip = GateGuard.Jolt * exp(-6. * (Clock - GateGuard.JoltAt));
        K.Sink -= 8.5 * Set + 1.1 * Dip + 3. * Up;
        K.Shift -= 9. * Set + 7. * Up;
        K.Lean += 5. * Set - 9. * Up;
        K.Twist += 6. * Set + 7. * Up;
        K.Hilt += FVector(0, -5, 4) * Set + FVector(0, -9, 5) * Up;
        K.Free = FMath::Lerp(K.Free, FVector(17, 47, 172), Up);
    }
    // Somebody who sees a new land for the first time fills their chest.
    const double Awe = Acting || AtRoster || Beast ? 0. : Shore.Breath(Clock);
    K.Sink += 2.6 * Awe;
    K.Lean -= 4.5 * Awe;
    if (AtRoster)
        Attention = {};
    const double RestPose = AtRoster ? 0. : Attention.Settle(K, Clock, AwayFromCombat, HitTime, HurtTime, Great, Spear);

    if (InspectCoffer > 0 && !Beast && !AtRoster)
    {
        // Drop the guard and turn the shoulders toward the light at the
        // clasp. Keep the feet on the regular arrival cadence.
        K.Lean += 5.5 * InspectCoffer;
        K.Twist -= 8. * InspectCoffer;
        K.Shift += 5. * InspectCoffer;
        K.Hilt.Z -= 7. * InspectCoffer;
        K.Free.Y += 14. * InspectCoffer;
    }

    // Match the staged gait clock. A replay or a pause must not change the
    // pose just because this performance began later in the session.
    const double PoseTime = Acting ? FilmAt : Clock;
    if (AtRoster || Acting)
    {
        // The fitted stance keeps both hands on the selected weapon.
        // Only films still drive this pose with scripted controls.
        K.Hilt = Spear   ? FVector(-33, 35, 104)
                 : Great ? FVector(-17, 64, 119)
                         : FVector(-43, 41, 109);
        K.Free = FVector(39, 44, 115);
        K.Blade = Spear ? 55. : Great ? 57. : Heavy ? 103. : 112.;
        K.Yaw = Spear ? -5. : Great ? 3. : -11.;
        K.Lean = -.8;
        K.Twist = 14.;
        K.Shift = -4.;
        K.Sink = 0.;
        if (Acting)
        {
            const double Breath = sin(PoseTime * 1.77), Settle = cos(PoseTime * .86);
            K.Hilt += FVector(0, 1.5 * Settle, 1.6 * Breath);
            K.Free += FVector(0, 3 * Settle, 2 * Breath);
            K.Blade += 1.5 * Breath;
            K.Lean += 1.45 * Breath;
            K.Twist -= 2.4 * Settle;
            K.Shift += 2.4 * Settle;
            K.Sink = .93 * Breath;
        }
    }

    const auto &Limbs = Hero();
    const bool TwoHands = Kit.TwoHands();
    const FVector AuthoredHilt = K.Hilt;
    K.Hilt = Limbs.Hand(AuthoredHilt, true);
    K.Free = Limbs.Hand(K.Free, false);
    // Aim through the opponent's guard, independent of its gameplay stats.
    if (!Acting)
        GreatAim.Follow(Great && !AtRoster ? Gesture : Rowan::Phrase{}, GuardZ);
    const bool Fitted = !NativeGuard && Great && !Acting && GreatAim.Last.Played;
    const double StrikeHeight = Fitted ? GreatAim.Height : GuardZ;
    const bool Cut = Fitted && Gesture.Move == Rowan::Stroke::Cleave;
    if (Cut)
    {
        const auto Adjusted = Rowan::Strike(HitTime, Kit, Gesture, true);
        K.Blade = FMath::Lerp(Adjusted.Blade, K.Blade, RestPose);
        K.Yaw = FMath::Lerp(Adjusted.Yaw, K.Yaw, RestPose);
    }
    if (Fitted)
    {
        Rowan::GreatMid::GuardOffset(K, Gesture.From, (1. - RestPose) * (1. - Motion(HitTime, 0., .136)));
        Rowan::GreatMid::GuardOffset(K, Gesture.Finish(), (1. - RestPose) * Motion(HitTime, Gesture.Blocked ? .445 : .64, 1.016));
    }
    // Use the actual bind height, holding the target stable during recoil.
    const double HeightDelta = (Fitted ? 105. : StrikeHeight) - (Short ? 87 : Spear ? 99 : Axe ? 80 : 93);
    const double Elevation = Short ? .35 : Spear || Great ? .20 : .28;
    const double Aim = HeightDelta * Motion(HitTime, .223, .37) *
                       (1 - (Great && !Fitted && StrikeHeight < 93 ? Motion(HitTime, ContactTime, .465)
                                                  : Motion(HitTime, .437, .68)));
    K.Hilt.Z += .5 * Aim;
    K.Blade -= Aim * Elevation;
    K.Lean -= Aim * .057;
    // The short starter weapon has to reach beneath a low guard. Let
    // the chest descend behind that stroke before the elbow opens.
    const double LowTarget = 1. - Motion(GuardZ, 73., 110.);
    if (Short && Gesture.Move == Rowan::Stroke::Rise)
        K.Lean += 9. * LowTarget * Motion(HitTime, .24, .365) * (1. - Motion(HitTime, .419, .55));
    Rowan::Weight Action = NativeGuard || AtRoster ? Rowan::Weight{} : Rowan::Footwork(HitTime, Kit, Gesture);
    // Keep the front foot under the turning hip on the sweep. The
    // descending cut steps farther forward to carry the weight over it.
    if ((Fitted || Short) && Gesture.Move == Rowan::Stroke::Cross)
        Action.Step *= .9;
    if (Fitted && Gesture.Blocked && (Cut || Gesture.Move == Rowan::Stroke::Drive) && HitTime < .493)
    {
        Rowan::Phrase Incoming = Gesture;
        Incoming.Blocked = false;
        const Rowan::Weight FreeStep = Rowan::Footwork(HitTime, Kit, Incoming);
        const double Check = Motion(HitTime, .38, .493);
        for (auto Field : {&Rowan::Weight::Yaw, &Rowan::Weight::Lean, &Rowan::Weight::Bank,
                           &Rowan::Weight::Shift, &Rowan::Weight::Sink, &Rowan::Weight::Cross, &Rowan::Weight::Heel,
                           &Rowan::Weight::Shoulder, &Rowan::Weight::Reach, &Rowan::Weight::RollArm, &Rowan::Weight::Elbow,
                           &Rowan::Weight::Hinge, &Rowan::Weight::Ribs, &Rowan::Weight::Head, &Rowan::Weight::Sweep})
            Action.*Field = FMath::Lerp(FreeStep.*Field, Action.*Field, Check);
    }
    // The authored poses describe different force lines through the same
    // target. Translate a whole arc around its contact key, without pinning
    // the moving blade to a point for several frames. Trace the cutting
    // edge on a slash and the actual point on a straight drive.
    const bool PointFirst = Gesture.Move == Rowan::Stroke::Drive && !Axe && !Kit.Blunt();
    const double EdgeLength = PointFirst ? Weapon.BladeEnd() : Spear ? Meadow::LanceTip - 16 :
                              Great ? 118 : Short ? (Weapon.Worn() ? 68 : 89) : Heavy ? 95 : 96;
    const FVector Edge = Spear ? Meadow::LanceAxis * EdgeLength : FVector(0, Axe ? 34. : 0., EdgeLength);
    const double Bind = Cut && HitTime > .38 && !Gesture.Blocked ? Rowan::GreatMid::CutBind(HitTime)
                        : Motion(HitTime, .213, .36) * (1 - Motion(HitTime, .389, .538));
    // The width of the grind lies along local Y. Project the movement of
    // the cutting third perpendicular to the blade and turn that edge into
    // the cut. Sample the authored path on either side of the contact key,
    // independently of frame rate, hitches or an eventual shield rebound.
    const FVector SteelAxis = Spear ? Meadow::LanceAxis.GetSafeNormal() : FVector::UpVector;
    const double EdgeSet = Motion(HitTime, .069, .313) * (1 - Motion(HitTime, .513, .839));
    double EdgeAngle = 0.;
    if (!NativeGuard && !Fitted && EdgeSet > 0. && !Kit.Blunt() && !PointFirst)
    {
        Rowan::Phrase FreeArc = Gesture;
        FreeArc.Blocked = false;
        const auto Path = [&](double T) {
            const auto PoseKey = Rowan::Strike(T, Kit, FreeArc);
            const auto StepKey = Rowan::Footwork(T, Kit, FreeArc);
            const FRotator AimAt(0, PoseKey.Yaw, PoseKey.Blade - HeightDelta * Elevation);
            return Limbs.Hand(PoseKey.Hilt, true) + FVector(StepKey.Cross, PoseKey.Shift + StepKey.Shift,
                                          PoseKey.Sink + StepKey.Sink) +
                   AimAt.RotateVector(SteelAxis * EdgeLength);
        };
        const auto Key = Rowan::Strike(ContactTime, Kit, FreeArc);
        const auto WithoutRoll = FRotator(0, Key.Yaw, Key.Blade - HeightDelta * Elevation).Quaternion();
        const auto LocalSpeed = WithoutRoll.UnrotateVector(Path(ContactTime + .018) - Path(ContactTime - .018));
        const auto Side = FVector::CrossProduct(SteelAxis, FVector::RightVector);
        // Use the opposite edge of the double-edged spear on the sweep.
        // The rear palm then faces out instead of folding toward the shoulder.
        const FVector CutDirection = Spear && Gesture.Move == Rowan::Stroke::Cross ? LocalSpeed * -1. : LocalSpeed;
        EdgeAngle = FMath::Atan2(CutDirection | Side, CutDirection.Y);
        // A sword has two cutting edges. Use the back edge on the return.
        // The axe has a single bit. Keep that physical bit in front.
        if (!Axe && Gesture.Move != Rowan::Stroke::Cross)
        {
            if (EdgeAngle > UE_DOUBLE_PI * .5)
                EdgeAngle -= UE_DOUBLE_PI;
            if (EdgeAngle < -UE_DOUBLE_PI * .5)
                EdgeAngle += UE_DOUBLE_PI;
        }
    }
    FVector HiltAtHit = FVector::ZeroVector;
    FQuat BladeAtHit = FQuat::Identity;
    if (!NativeGuard && !Fitted && HitTime < 1.)
    {
        const auto Key = Rowan::Strike(ContactTime, Kit, Gesture);
        const auto StepAtHit = Rowan::Footwork(ContactTime, Kit, Gesture);
        const FVector Start(StepAtHit.Cross, -131 + Key.Shift + StepAtHit.Shift,
                            -3 + Key.Sink + StepAtHit.Sink);
        const auto AtHit = FRotator(0, Key.Yaw, Key.Blade - HeightDelta * Elevation).Quaternion() *
                           FQuat(SteelAxis, EdgeAngle);
        const FVector Mark = Start + Limbs.Hand(Key.Hilt, true) + FVector(0, 0, .5 * HeightDelta) + AtHit.RotateVector(Edge);
        // Match the previously fitted edge for each weapon. Depth is
        // intentional here because the lance inclines away from camera.
        const FVector Line = Spear ? FVector(40, 94, 1) : Great ? FVector(7, 95, 8) :
                             Axe ? FVector(-4, 66, 2) : Kit.Blunt() ? FVector(-8, 68, 5) :
                             !Short ? FVector(-2, 79, 10) :
                             Weapon.Worn() ? FVector(-7, 51, 2) : FVector(-6, 68, -4);
        const FVector Onto = Line + FVector(0, 0, StrikeHeight) - Mark;
        HiltAtHit = Limbs.Hand(Key.Hilt, true) + FVector(0, 0, .5 * HeightDelta) + Onto;
        BladeAtHit = AtHit;
        K.Hilt += Onto * Bind;
    }
    // Lower the shaft under the chin while the forward knee takes the
    // weight after a high thrust. The point at contact stays on its mark.
    // A shorter arm holds the shaft nearer the eyes, and has to clear more.
    const double Near = 1. - Limbs.Reach;
    if (Spear)
        K.Hilt.Z -= (15. + 75. * Near) * Motion(GuardZ, 94., 126.) * Motion(HitTime, ContactTime, .44) *
                    (1. - Motion(HitTime, .497 + .5 * Near, .645 + .7 * Near));
    const float Flinch = Motion(HurtTime, ContactTime, .465) * (1 - Motion(HurtTime, .465, .74)) *
                         (1 - Bind);
    const float Idle = AtRoster ? 0.f : sin(PoseTime * 2.6);
    const double Progress = Rowan::Road(WalkPath.Progress(Travel));
    const double Walk = Acting ? Staged->Walk : WalkPath.Weight(Travel);
    const double TurnPhase = WalkPath.Turn(Travel);
    const double PivotWeight = FMath::Sin(UE_DOUBLE_PI * TurnPhase);
    // The losing blow folds the shoulders over the ribs before the feet
    // even turn. Hold that shape through the first stride of the escape.
    const double Wound = Retreat && Travel < 1
                             ? Motion(Clock - TravelStart, -.23, .04) * (1 - Motion(Travel, .62, .965))
                             : 0.;
    const double Glance = Wound * Motion(TurnPhase, .08, .53) * (1 - Motion(Travel, .23, .46));
    const double Stagger = Wound * (1 - Motion(Travel, .02, .24));
    // Unweight the reaching leg and let the hips dip over the support
    // side until the rear boot lifts into the first travelling step.
    const double LoadTurn = WalkPath.Pivot() && !OnLocation
                                ? Motion(TurnPhase, .38, .86) * (1 - Motion(Progress * WalkPath.Strides, 0., .29))
                                : 0.;
    // Keep both arms in travelling posture from the pivot until the
    // last heel strike. Never re-grip the sword between those beats.
    const double Carrying = Acting ? 1. : WalkPath.Pivot() && !OnLocation
                                ? Motion(Travel, WalkPath.Start - .22, WalkPath.Start)
                                : Walk;
    const uint32 Seed = FMath::RoundToInt(WalkBuild.Leg() * 10.);
    const double Bear = Acting ? FMath::Clamp(Staged->Bear, -1., 1.) :
                        RestPose > 0. ? RestPose * Gait::Legs(Clock, Seed) : 0.;
    const double Walking = OnRoad && Pacing() ? Walk : 0.;
    const bool FromGraph = NativeGuard || Walking > 0. || AtRoster;
    const double Strides = Acting ? Staged->Steps : InAisle() ? AisleSteps : Progress * WalkPath.Strides;
    if (FromGraph)
    {
        Paces = {};
        HandsLate = FVector::ZeroVector;
    }
    const double Cycle = 2 * UE_DOUBLE_PI * (FromGraph ? Strides : PaceHero(Strides, Walk, Bear));
    // Arms that hang still do not stay out where the last step left them.
    const double Swinging = Acting ? Walk : 1.;
    const double Step = Swinging * cos(Cycle - .16);
    const auto &Gaited = Paces.Body;
    const bool AtPier = LastScene.Z == 1 && OnLocation;
    const bool Leaving = FromScene.Z == 1 && !OnLocation;
    using namespace Meadow::Angling;
    const bool ShowRod = AtPier || Leaving;
    const Meadow::Angling::Carry Bucket(ShowRod, Leaving, Travel);
    const double Stooping = Bucket.Bend;
    const double Share = Leaving ? Motion(TurnPhase, .29, .88) : 0.;
    const double Single = Bucket.Weight * (1. - Bucket.Rest) * (1. - Share);
    const double TurnLead = Leaving ? PivotWeight : -PivotWeight;
    const bool Retrieving = Leaving && Travel < TakePail;
    const double Grip = Retrieving ? 1 - Motion(Travel, SetRod, TakePail)
                                  : Fish ? Motion(Travel, .706, PoleUp) : 0;
    const double TakeRod = Leaving ? 1 - Motion(Travel, Rack, SetRod) : Motion(Travel, PoleUp, .862);
    const FVector Dock = Meadow::RodSocket;
    const bool LandingNow = ShowRod && !Landings.IsEmpty();
    const double LastCatch = CatchAge();
    const double Drop = Release + (LandingNow && Landings.Last().Count > 1 ? PairLag : 0.);
    const double ReturnLine = LandingNow ? 0. : 1. - Motion(Travel, 0., .10);
    const FString Phase = Fish ? Fish->GetStringField(TEXT("phase")) : FString();
    const bool Reel = Phase == TEXT("Reeling"), Cast = Phase == TEXT("Casting");
    if (Phase != PolePhase && !Acting)
    {
        LineSounds.Bite = Reel && (!PolePhase.IsEmpty() || Travel < 1.);
        // The countdown is read once, on each real change of phase. One cast
        // per Rust cast, even when the garden or gear shortens the action.
        PolePhase = Phase;
        PoleStart = Clock;
        double Ticks = 0;
        PhaseDuration = Fish && Fish->TryGetNumberField(TEXT("ticksLeft"), Ticks)
                            ? FMath::Max(.001, Ticks * Run.Number(TEXT("tickMs")) * .001)
                            : 1.;
    }
    const double Since = Clock - PoleStart;
    const double Turn = FMath::Clamp(Since / PhaseDuration, 0., 1.);
    // Hold the line through the actual landing even if the next Rust cast
    // has already ended. Never delay a tick, a reward or a subsequent bite.
    const bool Recast = !LandingNow && Cast && Fish->GetIntegerField(TEXT("caught")) > 0;
    const double Toss = LandingNow ? Motion(LastCatch, Drop + .055, Drop + .657)
                         : Recast ? Turn : Motion(Travel, .822, 1.);
    const double Wind = Retrieving || LandingNow ? 0. : Motion(Toss, 0., .42) * (1. - Motion(Toss, .42, .79));
    const double Follow = Retrieving ? 0.
                        : LandingNow ? Motion(LastCatch, Drop + .18, Drop + .43) *
                                            (1. - Motion(LastCatch, Drop + .43, Drop + .685))
                        : Motion(Toss, .46, .78) * (1. - Motion(Toss, .78, 1.));
    const double Pull = LandingNow ? 1. - Motion(LastCatch, .05, Drop) : 0.;
    // The lift which landed the fish doubles as the backswing of the
    // following cast. Only lower the wrist once.
    const double Sweep = LandingNow ? Motion(LastCatch, .008, Drop - .1) *
                              (1. - Motion(LastCatch, Drop + (Retrieving ? .02 : .152),
                                                     Drop + (Retrieving ? .244 : .433))) : 0.;
    const double Inspect = LandingNow ? Motion(LastCatch, .4, Drop + .31) * (1. - Motion(LastCatch, Drop + .36, Drop + .7)) : 0.;
    const double ReadyToReel = Motion(Travel, .963, 1.);
    const double Tension = LandingNow ? FMath::Max(Pull, Reel ? Motion(LastCatch, Drop + .72, FinishTime) : 0.)
                             : Retrieving ? ReturnLine
                             : Reel ? ReadyToReel * Motion(Turn, 0., .23)
                             : Recast ? 1 - Motion(Turn, 0., .22) : 0.;
    const double Tug = Reel ? sin(Since * 9.) : 0.;
    const double Lift = FMath::Lerp(Retrieving ? 13 + 4 * Motion(Travel, .072, Rack)
                                               : 19 * Wind - 4.6 * Follow + Tension * (14 + 3 * Tug),
                                    27., Sweep);
    const double Rest = Grip * (1 - Walk);
    const double Breath = AtRoster ? 0. : sin(PoseTime * 1.68);
    Action.Heel += Rest * (6.5 + 2. * Breath + 5 * Follow - 3 * Tension);
    const double Holster = Acting             ? Staged->Stow
                           : LastScene.Z == 1 ? Motion(Travel, .046, WalkPath.Cut)
                           : FromScene.Z == 1 ? 1 - Motion(Travel, WalkPath.Cut, .988)
                                              : 0;
    const double Unarmed = Motion(Holster, .7, 1);
    // Let the shoulders settle over the planted hip as the sword goes
    // away. A directed reach takes the shoulder and hand back together.
    const bool IsAspen = Appearance && Appearance->Body == Meadow::Figure::Aspen;
    const double AtEase = IsAspen ? Unarmed * (1. - Walk) : 0.;
    const double Relax = Acting && !LedHands ? AtEase * (1. - Staged->Reach) : 0.;
    // Keep the weight over the support foot as the stride closes.
    const double Planted = Acting ? Relax * Staged->Gather : 0.;
    K.Twist -= 10. * Relax - 2.1 * Planted;
    K.Lean -= 5. * Relax - 1.6 * Planted;
    // Breathe through the chest. A full centimetre of rise on top
    // of the planted-leg solve can snap a nearly straight knee.
    K.Shift = FMath::Lerp(K.Shift, 6.7 * Bear, Planted);
    // Gait fades the standing rise to the fighting stance when weight
    // is even. With the feet gathered, carry the hips across instead
    // of dropping into a crouch between the two supporting legs.
    const double TallStand = Gait::GatheredRise(WalkBuild, Bear) + (Bear > 0. ? .42 : .25) * Bear;
    K.Sink = FMath::Lerp(K.Sink, TallStand, .94 * Planted);
    // Reach and wrist offsets must describe the same grip, even on the first frame after a gear change.
    const Cinema::Fingers None;
    const double Tool = FMath::Max(Grip, double(Bucket.Weight));
    const double HoldsRight = LedHands ? LedHands->Armed : FMath::Max(1. - Motion(Unarmed, 0., .5), Tool);
    RightHand->Pose(FMath::Lerp(RightHaft, Bucket.Weight > Grip ? 4.8 : 3.5, Tool), HoldsRight, Acting ? Staged->Right : None);
    Palms.Right = RightHand->Wrist();
    Palms.ContinuingGrip = Palms.SharedGrip;
    Palms.SharedGrip = NativeGuard && Great && Carrying == 0.;
    Palms.RightSlant = RightHand->GripSlant();
    const double Shift = 6 * Share + 22 * Stooping + (K.Shift + Action.Shift) * (1 - Walk) - 7 * Flinch - 6 * Stagger +
                         Rest * (-3.8 + 1.2 * Breath - .31 * Lift + 6 * Follow);
    // A shorter arm bends lower to set the bucket down and to lift it.
    const FVector Deeper = FVector(-24, 18, -42) * Near * Stooping;
    // Move the pelvis over the bearing foot before solving the legs.
    FVector Base = Deeper + FVector(Gaited.Sway + 1.45 * Planted * Bear + PivotWeight * 5 * cos(TurnPhase * UE_DOUBLE_PI) + Action.Cross * (1 - Walk) + Rest * (1 - 3 * Wind) - 23 * Stooping - 5.5 * Single, -131 + Shift + Paces.Ahead,
                       -3 + Paces.Rise + (K.Sink + Action.Sink) * (1 - Walk) - 5 * Flinch - 5 * PivotWeight - 10 * LoadTurn - 5 * Wound - 4 * Stagger - 40 * Stooping +
                           Rest * (2.7 + .75 * Breath - 5.4 * Tension - 3.2 * Follow) - (Acting ? 50. * Staged->Kneel : 0.)) +
                   (Acting ? FVector(-Staged->Sway.Y, Staged->Sway.X, Staged->Sway.Z) : FVector::ZeroVector);

    // Keep the eyes on the target as the chest turns through the cut.
    // The loaded side of the ribcage counter-rotates against the leading leg.
    const double Tilt = 16 * Share + 6 * Single + 20 * Stooping + FMath::Lerp(FMath::Lerp(K.Lean + Action.Lean, Gaited.Lean, Walk), 2.8 - Lift * .54 + Follow * 4, Grip) +
                        .65 * Idle - 7 * Flinch + 12. * Wound + 4. * Stagger + Paces.Nod + (Acting ? Staged->Lean - 2.4 * Staged->Breath : 0.);
    const double Twist = -16 * Stooping + 19 * TurnLead * (1 - Share) - 9 * Single + 9 * Glance + FMath::Lerp(
        (K.Twist + 6 * Action.Coil - 10 * Action.Drive) * (1 - Walk) + Gaited.ChestYaw, 7. - 12 * Wind + 8 * Follow - 4 * Tension, Grip) + (Acting ? Staged->Twist : 0.);
    const double ActionWeight = (1 - Walk) * (1 - Grip);
    const FQuat Fold = FRotator(0, 0, Action.Hinge * ActionWeight).Quaternion();
    const double WatchRoad = RestPose * (1 - Walk) * (1 - Grip);
    FQuat Chest = Fold *
        FRotator(-14 * Stooping - 8 * Single - (2.4 * Relax - 1.9 * Planted) * Bear - Action.Bank * 1.4 * ActionWeight + Gaited.ChestRoll + Rest * (3 + .7 * Breath - 4 * Wind) + (Acting ? Staged->Bank : 0.), Twist + Action.Ribs * ActionWeight, Tilt).Quaternion();
    FQuat Hips = FRotator(ActionWeight * Action.Bank + Gaited.HipRoll,
                                -9 * Stooping + ActionWeight * Action.Yaw + Gaited.HipYaw + 6 * Flinch + Rest * (5. - 9. * Wind + 4. * Follow) + (Acting ? .3 * Staged->Twist : 0.),
                                .56 * ActionWeight * Action.Lean - 3 * Flinch)
                           .Quaternion();
    FQuat LowerBack = FQuat::Slerp(Hips, Chest, .47);
    // Where an arm is too short for the blow, even with the glide of the shoulder blade in ArmHarness,
    // the body goes down into it. The feet stay, so the knees bend for it. Work out what the arm
    // will miss at the hit, and sink into that from the start of the blow.
    const auto ShoulderAt = [](const auto &Build, const FQuat &Hip, const FQuat &Back, const FQuat &Rib) {
        return FVector(0, 0, 116) + Hip.RotateVector({0, 0, 18}) + Back.RotateVector(Build.Ribs - FVector(0, 0, 134)) +
               Rib.RotateVector(Build.SwordArm - Build.Ribs);
    };
    const auto Socket = [&](const FQuat &Hip, const FQuat &Back, const FQuat &Rib) {
        return ShoulderAt(Limbs, Hip, Back, Rib);
    };
    // Keep one elbow reserve in hand while fitting the shorter sword arm.
    const bool FitArms = !IsAspen && !Acting && !LedHands;
    const double SwordSpan = (FitArms && (Fitted || !TwoHands) ? 94. - 1.6 : 94.) * Limbs.Reach;
    const auto Missing = [&](const FVector &Hilt, const FQuat &Held, const FQuat &Rib, const FVector &From, const Rowan::Weight &Act) {
        FVector Gone = FVector::ZeroVector;
        for (int32 Round = 0; Round < 6; ++Round)
        {
            const FVector More = SwordSide.Short(Hilt - Gone - From, Held, Rib, 0., Act.Elbow,
                                                 FVector(0, Act.Reach, Act.Shoulder), SwordSpan);
            Gone += More;
            if (More.Size() < .05)
                break;
        }
        return Gone;
    };
    // The graph fits the planted body and both palms from the evaluated grip.
    // Never solve the discarded procedural hilt first.
    const double Sunk = NativeGuard ? 0. : ActionWeight * Motion(HitTime, .06, .35) * (1. - Motion(HitTime, .4, .74));
    if (Fitted)
    {
        // Keep incidental displacement (wounds, travel) out of the strike
        // frame. Convert the world control back to local exactly once.
        const FVector Stance(Action.Cross, -131 + K.Shift + Action.Shift, -3 + K.Sink + Action.Sink);
        Rowan::GreatMid::Path Path{HitTime, FMath::Clamp((1. - Limbs.Reach) / .139, 0., 1.), Bind, Sunk, Idle,
                                   Stance, Gesture.Blocked, Gesture.Blocked && HitTime > .38};
        Rowan::GreatMid::Control TargetKey{Stance + K.Hilt, K.Blade, K.Yaw};
        // The path interpolates between two measured guards. Use the closest
        // endpoint for the whole path, including its relative keys and the
        // socket anchoring a rebound. Mixing frames would jump at the joins.
        const auto &ShortGuard = Meadow::Build(Meadow::Figure::Aspen);
        const auto &Controls = Limbs.Reach < ShortGuard.Reach ? ShortGuard : Limbs;
        const FVector Offset = Limbs.Hand(AuthoredHilt, true) - Controls.Hand(AuthoredHilt, true);
        TargetKey.H -= Offset;
        const auto Lead = [&](const FQuat &Hip, const FQuat &Back, const FQuat &Rib) { return ShoulderAt(Controls, Hip, Back, Rib); };
        switch (Gesture.Move)
        {
        case Rowan::Stroke::Rise: TargetKey = Path.Rise(TargetKey, K, Action, Controls, Lead); break;
        case Rowan::Stroke::Drive:
        {
            const auto FreeStep = Rowan::Footwork(.38, Kit, {Rowan::Stroke::Drive, Rowan::Guard::Low, false, true});
            TargetKey = Path.Drive(TargetKey, Controls, FVector(FreeStep.Cross, -152 + FreeStep.Shift, -13 + FreeStep.Sink));
            break;
        }
        case Rowan::Stroke::Cross: TargetKey = Path.Cross(TargetKey, Action, Gesture, Kit); break;
        case Rowan::Stroke::Cleave: TargetKey = Path.Cleave(TargetKey, Controls); break;
        }
        // Return to the fitted shoulder off the bind. At contact both guards
        // strike the same mark regardless of their different socket heights.
        TargetKey.H += (Limbs.SwordArm - Controls.SwordArm) * (1. - (HitTime < ContactTime ? Sunk : Bind));
        Base += Path.Sink * Sunk;
        // Keep the ordinary transition to rest when the opponent leaves.
        K.Hilt = FMath::Lerp(TargetKey.H - Stance - Path.Sink * Sunk, K.Hilt, RestPose);
        K.Blade = FMath::Lerp(TargetKey.Blade, K.Blade, RestPose);
        K.Yaw = FMath::Lerp(TargetKey.Yaw, K.Yaw, RestPose);
        EdgeAngle = Path.Edge * (UE_DOUBLE_PI / 180.);
    }
    else if (Sunk > 0.)
    {
        const auto Key = Rowan::Strike(ContactTime, Kit, Gesture);
        const auto Act = Rowan::Footwork(ContactTime, Kit, Gesture);
        const double Lean = Key.Lean - .057 * HeightDelta + (Short && Gesture.Move == Rowan::Stroke::Rise ? 9. * LowTarget : 0.);
        const FQuat Rib = FRotator(0, 0, Act.Hinge).Quaternion() *
                          FRotator(-1.4 * Act.Bank, Key.Twist + 6 * Act.Coil - 10 * Act.Drive + Act.Ribs, Lean + Act.Lean).Quaternion();
        const FQuat Hip = FRotator(Act.Bank, Act.Yaw, .56 * Act.Lean).Quaternion();
        const FVector Sink = Missing(HiltAtHit, BladeAtHit, Rib, Socket(Hip, FQuat::Slerp(Hip, Rib, .47), Rib), Act);
        Base += Sink * Sunk;
        // The fist keeps its place in the world while the edge is on its mark.
        K.Hilt -= Sink * Bind;
    }
    // The fitted shoulder can put a fixed palm target beyond the arm.
    // Allow for the collarbone and wrist before moving the body to make
    // up the remaining distance. The leg solve below keeps the feet planted.
    const FVector GuardSocket = Socket(Hips, LowerBack, Chest) + Chest.RotateVector(Limbs.GuardArm - Limbs.SwordArm);
    const auto GuardFit = [&](const FVector &Point, const FQuat &Wrist, double Load, double Out, const FVector &Slide) {
        // The scapula glides as the arm extends. Share that travel gradually
        // with the stance, so the body needn't lurch when it reaches the limit.
        const double Glide = 11. * Load * Limbs.Reach;
        FVector Fit = FVector::ZeroVector;
        for (int32 Round = 0; Round < 6; ++Round)
        {
            const FVector More = GuardSide.Short(Point - GuardSocket - Fit, Wrist, Chest, Load, Out, Slide, 94. * Limbs.Reach - Glide);
            if (More.Size() < (Load > 0. ? .025 : .05))
                break;
            Fit += More;
        }
        if (Glide > 0.)
        {
            const double D = Fit.Size();
            Fit = Fit * (D < Glide ? .5 * D / Glide : 1. - .5 * Glide / D);
        }
        return Fit;
    };
    const bool SpearCross = Spear && !Acting && !LedHands && Gesture.Move == Rowan::Stroke::Cross;
    const double LanceGrip = 46. - 7. * Action.Drive;
    if (Sunk > 0.)
    {
        // Around the hit the same blow can reach a little further still.
        const double Late = Motion(HitTime, .27, .36) * (1. - Motion(HitTime, .389, .538));
        const FQuat Held = FRotator(0, K.Yaw, K.Blade).Quaternion() * FQuat(SteelAxis, EdgeAngle * EdgeSet * ActionWeight);
        const FVector Last = Late > 0. ? Late * Missing(K.Hilt, Held, Chest, Socket(Hips, LowerBack, Chest), Action) : FVector::ZeroVector;
        Base += Last;
        K.Hilt -= Last;
        // Take up excess reach in the arm before the weapon is bound.
        if (!TwoHands && FitArms)
        {
            const FVector Gone = Missing(K.Hilt, Held, Chest, Socket(Hips, LowerBack, Chest), Action);
            K.Hilt -= Gone * (Motion(Sunk, 0., .5) * (1. - Bind));
        }
        // Fit the supporting wrist to this frame's handle, including on a gear change.
        if ((Fitted && FitArms) || SpearCross)
        {
            LeftHand->Pose(LeftHaft, 1., None);
            Palms.Left = LeftHand->Wrist();
        }
        // Fit both fists, including the idle displacement applied below.
        // Move the body under the grip, leaving the world-space blade fixed.
        if (Fitted && FitArms)
        {
            const FVector Slide(0., .5 * Action.Reach * ActionWeight, -2. * Action.Drive * ActionWeight);
            const FVector Handle = K.Hilt + FVector(0, 0, 1.7 * Idle * (1. - Bind));
            const FQuat GripAngle = FRotator(0, K.Yaw, K.Blade + 1.2 * Idle * (1. - Bind)).Quaternion() *
                                    FQuat(SteelAxis, EdgeAngle * EdgeSet * ActionWeight);
            const FVector Guide = Handle - GripAngle.GetUpVector() * Meadow::GreatswordSpacing;
            FVector Fit = GuardFit(Guide, GripAngle, 1., .45 * Action.Coil, Slide);
            const FVector From = Socket(Hips, LowerBack, Chest);
            Fit += Missing(Handle - Fit, GripAngle, Chest, From, Action);
            Base += Fit;
            K.Hilt -= Fit;
        }
        // Fit the stance to the forward grip. The nearest point on the
        // shaft can be behind the main hand as the spear crosses the body.
        if (SpearCross)
        {
            const FVector Shaft = Held.RotateVector(Meadow::LanceAxis).GetSafeNormal();
            const FQuat Wrist = FQuat::FindBetweenNormals(Held.GetUpVector(), Shaft) * Held;
            const FVector PullArm(0., .5 * Action.Reach, -2. * Action.Drive);
            const FVector Draw = GuardFit(K.Hilt + Shaft * LanceGrip, Wrist, 1., .45 * Action.Coil, PullArm) * Sunk;
            Base += Draw;
            K.Hilt -= Draw;
        }
    }
    // Aim the two hands together from the lower spine. Turn the blade, wrists
    // and elbows through the same angle and take up the small change of
    // forward reach in the stance. The feet stay planted on the road.
    FQuat Incline = FQuat::Identity;
    const FVector Waist = FVector(0, 0, 116) + Hips.RotateVector({0, 0, 18});
    if (Fitted && Sunk > 0.)
    {
        const FVector Mark = FVector(7, 95, 113) - Base - Waist;
        const double LiftToGuard = (StrikeHeight - 105.) * Motion(HitTime, .06, .28) * (1. - Motion(HitTime, .43, .74)) * ActionWeight * (1. - RestPose);
        Incline = FQuat(FVector(1, 0, 0), FMath::Atan2(LiftToGuard, Mark.Y));
        Base += Mark + FVector(0, 0, LiftToGuard) - Incline.RotateVector(Mark);
        LowerBack = Incline * LowerBack;
        Chest = Incline * Chest;
    }
    FVector ScenePalm = FVector::ZeroVector;
    if (Acting && Staged->Reach > 0.)
    {
        // A palm laid on something in the scene, in the hero's own space.
        const FQuat Home = Staged->Facing();
        ScenePalm = FVector(0, -131, -3) + Home.UnrotateVector(Staged->Palm - Staged->Feet);
        if (!IsAspen && !LedHands)
        {
            LeftHand->Pose(LeftHaft, 0., Staged->Left);
            Palms.Left = LeftHand->Wrist();
            Base += GuardFit(ScenePalm - Base, Staged->Wrist.Quaternion(), 0., 0., FVector::ZeroVector) * Staged->Reach;
        }
    }
    const auto Space = EBoneSpaces::WorldSpace;
    const FVector HeroOrigin(0, -131, -3);
    auto *Animation = CastChecked<UHeroMotion>(Mannequin->GetAnimInstance());
    FVector Mark = FVector::ZeroVector;
    double Meet = 0.;
    FVector ContactGrip = FVector::ZeroVector;
    FHeroIK Goals;
    FVector Distance;
    FQuat RouteFacing;
    Whereabouts(Distance, RouteFacing);
    if (Acting)
        RouteFacing = Staged->Facing();
    const double SuitScale = UHeroMotion::ScaleFor(IsAspen);
    const FTransform Route(RouteFacing, HeroOrigin + Distance, FVector(SuitScale));
    UHeroMotion *Playback = FromGraph ? Animation : nullptr;
    if (Playback)
    {
        double Extension = 0.;
        if (auto *Opponent = Swing >= 0. ? StrikeTarget() : nullptr)
        {
            // A one-handed sweep turns through a wider arc. Start aiming
            // in the windup so the bevel is already leading into contact.
            Meet = Motion(Swing, !Great && Cross ? .10 : .19, ContactTime) * (1. - Motion(Swing, ContactTime, .59));
            Mark = Bestiary::GuardPoint(Opponent, Shape, LiveCue, (ContactTime - Swing) / SwingRate,
                                        Meet > 0. && Opponent == BeastRig.Get(), !Great);
#if WITH_EDITOR
            // A fitting can move the opponent's guard without altering game data.
            if (Studying && Run.Frame->HasField(TEXT("studyHeight")))
                Mark.Z = GuardZ;
#endif
            // A low guard spends part of the reach below the lead hand.
            // Use the marker pose so the lunge never chases the current wrist.
            const double GripHeight = HeroOrigin.Z + Playback->ContactFor(Gesture.Move).Grip.Z * SuitScale;
            const double GripDrop = GripHeight - Mark.Z;
            const FVector Span(Great ? 0. : Mark.X, Mark.Y - HeroOrigin.Y, Great ? FMath::Max(0., GripDrop) : GripDrop);
            const double Range = 88. * Limbs.Reach + Weapon.BladeEnd() - 4.;
            Extension = Span.Size() - Range;
            if (!Great)
            {
                // All strokes must share a reachable point on the near side
                // of a low guard. Preserve the lunge to the original joint.
                Extension = FMath::Clamp(Extension, 18., 45.);
                ContactGrip = HeroOrigin + Playback->ContactFor(Gesture.Move).Grip * SuitScale + FVector(0., Extension, -.32 * Extension);
                // When the entire blade fits below the ribs the cleave
                // also needs room for the wrist to roll over the guard.
                const double Top = HeroOrigin.Z + Limbs.Ribs.Z - .32 * 45.;
                const double GuardDrop = Top - Mark.Z;
                const double Low = GuardDrop + FMath::Clamp(GuardDrop - Weapon.BladeEnd(), 0., Meadow::PommelRise);
                const double Forward = FMath::Sqrt(FMath::Max(0., FMath::Square(Range) -
                    FMath::Square(Mark.X) - FMath::Square(Low)));
                Mark.Y = FMath::Min(Mark.Y, HeroOrigin.Y + 45. + Forward);
            }
        }
        FHeroStep Path{Route, float(Strides), float(Walking),
                       WalkPath.Far / FMath::Max(1.f, WalkPath.Strides),
                       NativeGuard || AtRoster ? FVector::ZeroVector : (Base - HeroOrigin) * (1. - Walking), {}, AtRoster, AtRoster};
        if (Walking > 0. && Walking < 1. && WalkPath.Pivot() && !OnLocation)
        {
            double HeelRise;
            const FQuat PivotTurn = FRotator(0, WalkPath.FootYaw(Travel, false, HeelRise), 0).Quaternion();
            Path.RearPivot.Emplace(PivotTurn, PivotTurn.RotateVector({Limbs.RearAnkle.X, -34., Limbs.RearAnkle.Z + HeelRise}));
        }
        Path.Balance = NativeGuard && !TwoHands;
        Playback->Advance(Path, Clock, Swing, Gesture, Extension, Meet);
        Base = HeroOrigin + Playback->Point(TEXT("pelvis")) - FVector(0, 0, 116);
        Hips = Playback->Turn(TEXT("pelvis"));
        LowerBack = Playback->Turn(TEXT("spine_03"));
        Chest = Playback->Turn(TEXT("spine_05"));
    }
    else
    {
        Animation->StopAllMontages(0.f);
        Goals.Rest = OnRoad ? WatchRoad : 0.;
        Animation->Advance({Route, 0.f, 0.f, 0.f, FVector::ZeroVector, {}, true, Goals.Rest > 0.},
                           Acting ? FilmAt : Clock, -1.f, {}, 0., 0.);
        Goals.Pelvis = FTransform(Hips, Base - HeroOrigin + FVector(0, 0, 116));
        Goals.Spine = LowerBack;
        Goals.Chest = Chest;
        if (Goals.Rest > 0.)
        {
            Base = FMath::Lerp(Base, HeroOrigin + Animation->Point(TEXT("pelvis")) - FVector(0, 0, 116), Goals.Rest);
            Hips = FQuat::Slerp(Hips, Animation->Turn(TEXT("pelvis")), Goals.Rest);
            LowerBack = FQuat::Slerp(LowerBack, Animation->Turn(TEXT("spine_03")), Goals.Rest);
            Chest = FQuat::Slerp(Chest, Animation->Turn(TEXT("spine_05")), Goals.Rest);
        }
    }
    // The imported garment patterns still supply dimensions and attachment
    // points. They never evaluate animation or provide a pose to the graph.
    ResetPose(HeroRig, Base, Limbs.Skull.Z);
    auto Pelvis = HeroRig->GetBoneTransformByName(TEXT("Pelvis"), Space);
    Pelvis.SetRotation(Hips * Pelvis.GetRotation());
    HeroRig->SetBoneTransformByName(TEXT("Pelvis"), Pelvis, Space);
    auto Spine = HeroRig->GetBoneTransformByName(TEXT("Spine"), Space);
    Spine.SetRotation(LowerBack * Hips.Inverse() * Spine.GetRotation());
    HeroRig->SetBoneTransformByName(TEXT("Spine"), Spine, Space);
    auto RibPose = HeroRig->GetBoneTransformByName(TEXT("Chest"), Space);
    RibPose.SetRotation(Chest * LowerBack.Inverse() * RibPose.GetRotation());
    HeroRig->SetBoneTransformByName(TEXT("Chest"), RibPose, Space);
    const FVector PelvisAt = HeroRig->GetBoneLocationByName(TEXT("Pelvis"), Space);
    Legs->SetWorldLocationAndRotation(PelvisAt - Hips.RotateVector({0, 0, 116}), Hips);
    Footfalls(Walk, Hips, Action, Playback, Goals);
    const auto Ribs = HeroRig->GetBoneTransformByName(TEXT("Chest"), Space);
    const FVector Origin = Ribs.GetLocation() - Chest.RotateVector(Limbs.Ribs);
    Body->SetWorldLocationAndRotation(Origin, Chest);
    // Look down the road as the grip loosens. Let the head tip toward
    // shorter creatures only after they have entered the hero's eyeline.
    const double FollowFoe = Beast ? Motion(SpawnTime, .13, .82) * (1 - Walk) : 0.;
    const double Nod = 18 * Inspect + 17. * Stooping + 12. * InspectCoffer +
                       FollowFoe * FMath::Clamp((151. - GuardZ) * .081, -4., 6.) +
                       WatchRoad * (2.8 + 2.1 * Gait::After([](double T) { return cos(T * 1.51); }, Clock, Gait::Part::Head)) + (Acting ? Staged->Nod : 0.);
    const double Survey = Acting ? Staged->Look - 7. : AtRoster ? 10. + 11. * cos(Clock * .83) + 4. * sin(Clock * 1.56) : OnLocation ? Shore.Look(Clock) : 0.;
    const auto Look = FRotator(-.32 * ActionWeight * Action.Bank + (Acting ? Staged->Tip : 0.), Survey + FMath::Lerp(FMath::Lerp(15., 7., Grip), Acting ? 7. : 3., Walk) + .20 * (Twist - 15 * (1 - Walk)) + Paces.Look + 29 * TurnLead + 48 * Glance +
                                   WatchRoad * 5.7 * sin(.97 * Clock),
                               1 + .35 * Tilt + ActionWeight * (.28 * Action.Hinge + Action.Head) + Grip * (13. + Breath - 4. * Wind - 3. * Tension) + 1.3 * Idle - 5 * Flinch + Nod + 11 * Wound - 10 * Glance)
                          .Quaternion();
    // The remaining 4 cm of forward offset is between Neck and Head.
    // Let the neck ease out through the first step even when the graph
    // has taken over the ribs. The eyes and helmet still follow Look.
    const FQuat NeckAim = FQuat::Slerp(Chest, Look, .56);
    auto Neck = HeroRig->GetBoneTransformByName(TEXT("Neck"), Space);
    Neck.SetRotation(NeckAim * Chest.Inverse() * Neck.GetRotation());
    HeroRig->SetBoneTransformByName(TEXT("Neck"), Neck, Space);
    auto Head = HeroRig->GetBoneTransformByName(TEXT("Head"), Space);
    Head.SetRotation(Look * NeckAim.Inverse() * Head.GetRotation());
    // Scale the head, hair and helmet together at the neck so that the jaw
    // stays close to the collar. ResetPose restores the imported scale.
    const double HeadScale = IsAspen ? .86 : 1.;
    Head.SetScale3D(Head.GetScale3D() * HeadScale);
    HeroRig->SetBoneTransformByName(TEXT("Head"), Head, Space);
    if (!AtRoster)
        Goals.Look = Look;
    if (Acting && Film)
    {
        // A scene can lead a hand to the head before the arms follow it.
        const FQuat Facing = Staged->Facing();
        const FTransform ToSet(Facing, Staged->Feet - Facing.RotateVector(HeroOrigin));
        // This hand target is needed before the final bone refresh updates attached children.
        const FTransform Helmet(Look, Head.GetLocation() - Look.RotateVector(Limbs.Skull * HeadScale), FVector(HeadScale));
        Film->AtHead(Helmet * ToSet, Staged.GetValue());
        if (Staged->Reach > 0.)
            ScenePalm = HeroOrigin + Facing.UnrotateVector(Staged->Palm - Staged->Feet);
    }

    // Carry steel low and let the free arm swing from the shoulder.
    // A long weapon hangs from the back strap, clear of both hands on
    // the rod. Short weapons can stay on the belt.
    // The upper arm travels opposite the lead leg. Let the forearm trail
    // through the bottom of the arc, folding a little on the return.
    const double Pendulum = Swinging * cos(Cycle - .28);
    const double Lag = Swinging * sin(Cycle - .31);
    const bool OnBack = Spear || Heavy;
    constexpr double Seated = .78;
    const double Latched = Motion(Holster, .67, Seated);
    // The butt sweeps the cloth as the grip moves behind the back.
    const float ShaftLoad = Spear ? Motion(Holster, 0., Seated * .5) : 0.f;
    const Cloth::Sling Strap(float(FMath::Abs(Limbs.SwordArm.X) / 29.), OnBack ? float(Latched) : 0.f,
                             Great ? float(Limbs.SwordArm.Z) : 0.f, Spear, ShaftLoad);
    double LooseSlant, CarrySlant, FreeSlant;
    const double Swung = Swinging * FMath::Min(1., Walk * 1.1 + .1), Turns = Cycle / (2 * UE_DOUBLE_PI);
    // Keep the free swing clear of the high hip and the side vents.
    const bool HipArmor = IsAspen && Appearance->Armor.Worn();
    const double Clearance = IsAspen ? 3.5 + .7 * Walk : 0.;
    // The sword-side plate has three layers and a clasp. Swing just
    // outside that edge before aiming back in to take the handle.
    const double SwordRoom = HipArmor ? 3.4 : 0.;
    // As the weight crosses the belt, the forearms trail the hips.
    // Open the free side only while that hip passes under the hand.
    const double OffHip = 2.55 * Planted * (1. - Gait::Ease(Bear, -.68, .86));
    const double OtherRoom = IsAspen ? FMath::Lerp(HipArmor ? 1.4 : 0., 2.8, Walk) + OffHip : 0.;
    // With the sword out, the thumb and the guard pass the high hip
    // together. Swing them from the shoulder, leaving the grip intact.
    const double CarryRoom = .65 * Clearance + (IsAspen ? 2.1 * Walk : 0.) + SwordRoom;
    // With the sword put away, the empty hand rests beside the leg.
    // Recover the full elbow bend as the arm swings into a stride.
    const auto AtBelt = Gait::BesideBelt(Bear);
    const auto EmptyArm = [&](bool Lead) {
        // Give light armour the same room as plate beside the belt.
        const double Bulk = HipArmor ? .45 * Relax : 0.;
        Gait::Limb Bent = Gait::Arm(WalkBuild, Turns, Lead, Swung, 0., Bulk);
        Bent.Swing -= 8. * AtEase - 6.5 * Relax;
        // Trail the empty arm along the blade when the feet have
        // settled. Ease away from the guard as the weight changes sides.
        if (!Lead && !OnBack)
            Bent.Swing -= AtBelt.Trail * Planted;
        Bent.Elbow -= 10. * AtEase + 3. * Relax;
        Bent.Out += 2.4 * AtEase - 2.35 * Relax;
        return Bent;
    };
    const double LiftHand = 2.5 * AtEase - 2.28 * Relax;
    const double GuardRoom = OnBack ? 0. : 3.5 + (HipArmor ? 3.15 : 3.6) * Relax + AtBelt.Out * Planted;
    const FVector Loose = Hanging(false, EmptyArm(false), Chest, LooseSlant, Clearance + SwordRoom + GuardRoom)
                          + FVector::UpVector * LiftHand - Base;
    const FVector Carry = Hanging(false, Gait::Arm(WalkBuild, Turns, false, Swung, OnBack ? 1. : .5), Chest, CarrySlant, CarryRoom) - Base;
    // Let the free shoulder ride up with the hand. Moving only the
    // wrist would fold the elbow when this leg takes the weight.
    const double EaseUp = AtBelt.Lift * Planted;
    const FVector Swept = Hanging(true, EmptyArm(true), Chest, FreeSlant, Clearance + OtherRoom)
                          + FVector::UpVector * (LiftHand + EaseUp) - Base;
    // Fit the two-handed weapons to the chest's sling in either direction.
    const FVector Hook = OnBack ? FVector(-30, -39, 131) : FVector(-42, -6, 114);
    const FVector Belt = Limbs.Hand(Hook, true) + (OnBack || !IsAspen ? FVector::ZeroVector :
                       HipArmor ? FVector(-3.8, .1, 4.) : FVector(-2., 5., 1.));
    const FVector HookPoint =
        OnBack ? Origin + Chest.RotateVector(FVector(Strap.Hook.X, Strap.Hook.Y, Strap.Hook.Z))
               : Base + Belt;
    const FVector Draw = Great || Spear ? HookPoint - Base : Belt;
    const double Transfer = Spear ? FMath::Min(1., Holster / Seated) : Holster;
    const double ArcOut = OnBack ? FMath::Square(sin(Transfer * UE_DOUBLE_PI)) : 0.;
    const FVector AroundBack = Spear ? Chest.RotateVector(FVector(-27, -9, 14)) : FVector(-27, -7, 4);
    const double ReachHook = Spear ? ShaftLoad : Motion(Holster, 0., OnBack ? .54 : .7);
    const FVector TravelHand = FMath::Lerp(FMath::Lerp(Carry, Draw, ReachHook), Loose, Unarmed)
                              + AroundBack * (ArcOut * Limbs.Reach);
    // The hands feel a shift of the weight last.
    K.Hilt += HandsLate;
    K.Free += HandsLate;
    // Everything held out from the body follows the length of the arm. A
    // landed blow, the rod in its socket and the pail stay where they are.
    FVector Target = FMath::Lerp(K.Hilt + FVector(0, -6 * Flinch, 1.7 * Idle * (1 - Bind) + 4 * Flinch), TravelHand + HandsLate, FMath::Max(Carrying, Unarmed));
    Target = FMath::Lerp(Target, Limbs.Hand(FVector(-42, 38 + 8 * Pendulum, 98 + 3 * Step), true), Wound);
    const FVector RodHand(-24 - 5 * Wind - 12 * Sweep, 54 - .87 * Lift + 6 * Follow, 128 + .94 * Lift + 1.7 * Breath);
    Target = FMath::Lerp(Target, FMath::Lerp(Dock - Base, Limbs.Hand(RodHand, true), TakeRod), Grip);
    // Carry the bucket outboard of the leading boot. The palm meets the
    // moving handle before it bears weight in either direction.
    const double Sway = Walk * sin(Cycle - .73);
    // Bring the weight in front of the body on the way home. Both hands
    // meet on the wooden crosspiece as the shoulders come round.
    // Keep the rim outboard of the knee throughout the turn. A straight
    // interpolation here would sweep the full pail through the thigh.
    const double Bearing = FMath::Lerp(.415 + .092 * Walk * Pendulum, UE_DOUBLE_PI * .5, Share);
    // Make room for the deep knee plates as the loaded bail changes hands.
    const double CarryRadius = FMath::Lerp(96., 103. + 1.5 * Walk * Pendulum, Share);
    const double Height = FMath::Lerp(124. + 3 * Sway, 150. + 1.8 * Sway, Share);
    const FVector AtSide(-CarryRadius * cos(Bearing) - 10. * Share, CarryRadius * sin(Bearing),
                         Height + 6 * LoadTurn - Deeper.Z);
    const FVector PailGrip = FMath::Lerp(AtSide, Foot + Bucket.Handle() - Base, Bucket.Rest);
    Target = FMath::Lerp(Target, PailGrip, Bucket.Weight);
    const double Blade = FMath::Lerp(FMath::Lerp(K.Blade + 1.2 * Idle * (1 - Bind), (OnBack ? 104. : 116.) + .25 * (CarrySlant - 30), Carrying),
                                     (Spear ? 109. : Great ? 115. : 122.) + 3 * Step, Wound);
    const double CarryAngle = FMath::Lerp(Blade, 118., Motion(Holster, 0, .7));
    const double Yaw = FMath::Lerp(K.Yaw, 6., Carrying) + (OnBack ? 0 : 174) * Holster;
    const double Pronation = EdgeAngle * EdgeSet * ActionWeight * (1. - Holster);
    FQuat BladeRotation = FRotator(0, Yaw, CarryAngle).Quaternion() * FQuat(SteelAxis, Pronation);
    if (Fitted && Sunk > 0.)
    {
        Target = Waist + Incline.RotateVector(Target - Waist);
        BladeRotation = Incline * BladeRotation;
    }
    // Ease the tip clear of the road before fitting either hand. The narrow
    // transition keeps the wrist moving smoothly as the metal clears the dirt.
    const auto GroundLift = [](double Lowest) {
        const double Need = 3. - Lowest;
        if (Need <= -8.)
            return 0.;
        return Need >= 8. ? Need : FMath::Square(Need + 8.) / 32.;
    };
    if (OnBack && Holster > 0)
    {
        const FVector Axis = Spear ? Meadow::LanceAxis.GetSafeNormal() : FVector::UpVector;
        // Set the flat of the blade against the cloak. A crossguard
        // stowed edge-on would run straight through it.
        const FVector Diagonal(Strap.Axis.X, Strap.Axis.Y, Strap.Axis.Z);
        const FQuat Stowed = Great ? Chest * FRotationMatrix::MakeFromZX(Diagonal, FVector::RightVector).ToQuat()
                           : Chest * FQuat::FindBetweenNormals(FVector::UpVector, Diagonal.GetSafeNormal())
                           * FQuat(FVector::UpVector, UE_DOUBLE_PI * .5)
                           * FQuat::FindBetweenNormals(Axis, FVector::UpVector);
        const FQuat Held = BladeRotation;
        const double Sling = Spear ? Transfer : FMath::Clamp((Holster - .024) / .865, 0., 1.);
        const FVector From = Held.RotateVector(Axis), To = Stowed.RotateVector(Axis);
        FVector Around;
        if (Spear)
        {
            // Turn the low point out past the sword shoulder first. Raise
            // it behind the head, reaching the sling axis at the latch.
            const FVector Outboard = -Chest.GetAxisX();
            Around = Sling < .5 ? FVector::SlerpNormals(From, Outboard, ReachHook)
                                : FVector::SlerpNormals(Outboard, To, Motion(Sling, .5, 1.));
        }
        else
        {
            // A downward blade can cross the +/- pi seam as the chest turns.
            const double Start = atan2(From.Y, From.Z), End = atan2(To.Y, To.Z);
            const double Angle = Great ? Start + FMath::FindDeltaAngleRadians(Start, End) * FMath::SmoothStep(0., .7, Sling)
                                       : FMath::Lerp(Start, End, Sling);
            const double Side = FMath::Lerp(From.X, To.X, Sling) - .39 * sin(UE_DOUBLE_PI * Sling);
            const double Length = sqrt(FMath::Max(0., 1. - Side * Side));
            Around = FVector(Side, Length * sin(Angle), Length * cos(Angle));
        }
        BladeRotation = FQuat::Slerp(Held, Stowed, Sling);
        const FVector Through = BladeRotation.RotateVector(Axis);
        BladeRotation = FQuat::FindBetweenNormals(Through, Around) * BladeRotation;
    }
    if (HitTime < 1.08 && Holster == 0 && !ShowRod && Travel >= 1. && (!NativeGuard || Carrying > 0.))
    {
        // A long tip or flanged head can dig into the road when following
        // through against a low enemy. Ease the whole wrist path upwards
        // before solving either arm. Include the axe beard and mace ribs.
        const double Low = Axe ? BladeRotation.RotateVector({0, 36, 119}).Z
                           : Kit.Blunt() ? FMath::Min(BladeRotation.RotateVector({0, 31, 111}).Z,
                                                       BladeRotation.RotateVector({0, 0, 126}).Z)
                           : Spear ? BladeRotation.RotateVector(Meadow::LanceAxis * Meadow::LanceTip).Z
                                   : BladeRotation.GetUpVector().Z * Weapon.BladeEnd();
        Target.Z += GroundLift(Base.Z + Target.Z + Low);
    }
    const double RodAngle =
        65 - Lift * 1.83 + .75 * Breath - (Retrieving ? 0 : 17 * (1 - Motion(Travel, .82, .95)));
    const auto RodRotation = FQuat::Slerp(Meadow::DockAngle, FRotator(0, -6 + 21 * Sweep, RodAngle).Quaternion(), TakeRod);
    // At rest turn the thumbs partway towards the thighs. Roll about
    // the hand's long axis so the wrist stays in line with the arm.
    const FQuat TurnIn(FVector::RightVector, FMath::DegreesToRadians(-14. * AtEase));
    const FQuat LooseWrist = FRotator(0, 0, 84 - .8 * LooseSlant).Quaternion() * TurnIn.Inverse();
    FQuat RightWrist = FQuat::Slerp(BladeRotation, LooseWrist, Unarmed);
    RightWrist = FQuat::Slerp(RightWrist, RodRotation, Grip);
    // The arm reaches out along the crosspiece, so the thumb is on its outer end.
    RightWrist = FQuat::Slerp(RightWrist, FRotator(0, 90, 90).Quaternion(), Bucket.Weight);
    const double ReachLow = (!Weapon.Worn() && Gesture.Move == Rowan::Stroke::Rise) ? 6. * LowTarget * Bind : 0.;
    if (Acting && Staged->Give > 0.)
    {
        // The weapon goes to its place in the scene, and the hand with it.
        const FQuat ToScene = Staged->Facing();
        const FVector LaidAt = FVector(0, -131, -3) + ToScene.UnrotateVector(Staged->Hilt - Staged->Feet) - Base;
        const FQuat Laid = ToScene.Inverse() * Staged->Steel;
        Target = FMath::Lerp(Target, LaidAt, Staged->Give) + FVector(-6, 8, 12) * sin(UE_DOUBLE_PI * Staged->Give);
        // The hand can work something else while the weapon stays on the back.
        if (Staged->Stow < 1.)
            BladeRotation = FQuat::Slerp(BladeRotation, Laid, Staged->Give);
        RightWrist = FQuat::Slerp(RightWrist, Laid * FQuat(FVector::UpVector, FMath::DegreesToRadians(Staged->Clasp)), Staged->Give);
    }
    const double Shrug = Acting ? Staged->Shrug + 1.5 * Staged->Breath : 0.;
    const FVector ShoulderSlide(0, 1.1 * Walk * Step + Action.Reach * ActionWeight + ReachLow,
                                Action.Shoulder * ActionWeight - .5 * Walk * Lag + Shrug);
    // A hanging elbow points back. Only a loaded or fighting arm holds it out.
    const double Hangs = Walk * (1 - Bucket.Weight) * (1 - Grip) * (1 - Wound);
    if (LedHands)
    {
        Target = LedHands->Right;
        BladeRotation = RightWrist = LedHands->RightWrist;
    }
    // Keep the lead elbow out of the cut plane. A horizontal sweep
    // lets the elbow hang below the hilt.
    const double GripLoad = Swing >= 0. ? EdgeSet : 0.;
    const double ElbowOut = Action.Elbow * ActionWeight + (Cross ? 0. : 4. * GripLoad);
    if (NativeGuard && Carrying < 1.)
    {
        FVector Main = HeroOrigin + Playback->Palm(true).GetLocation() * SuitScale;
        const FVector Back = HeroOrigin + Playback->StrikeGrip() * SuitScale;
        FVector Axis = (Main - Back).GetSafeNormal();
        // A sweep swings across the encounter. The other cuts travel
        // vertically. Keep the bevel and both grips in the same plane.
        const FVector Plane = FVector::ForwardVector;
        const double Align = Motion(Swing, .069, .313) * (1. - Motion(Swing, .84, 1.067));
        if (!Drive && !Cross && Swing >= 0.)
        {
            Main = FMath::Lerp(Main, FVector::PointPlaneProject(Main, HeroOrigin, Plane), Align);
            // Preserve the source arc through windup. A near-sideways
            // blade can reverse abruptly if projected flat too early.
            Axis = FMath::Lerp(Axis, FVector::VectorPlaneProject(Axis, Plane).GetSafeNormal(), Align * Align).GetSafeNormal();
        }
        const FVector Left = HeroRig->GetBoneLocationByName(TEXT("GuardArm"), Space);
        const FVector Right = HeroRig->GetBoneLocationByName(TEXT("SwordArm"), Space);
        const double ArmSpan = 94. * Limbs.Reach;
        double Reach = EdgeLength;
        FQuat CutPlane = FQuat::Identity;
        if (Meet > 0.)
        {
            // Keep the longer sword's tip moving past a diving opponent.
            // Aiming from the moving wrist can reverse the arc at contact.
            const FVector AimOrigin = !Great && Cross ? ContactGrip :
                                      Weapon.Is(TEXT("Sword")) && !Drive ? FVector(0., ContactGrip.Y, ContactGrip.Z) : Main;
            const FVector BladeAim = (Mark - AimOrigin).GetSafeNormal();
            const FVector Cue = Playback->ContactFor(Gesture.Move).Axis;
            const FVector Reference = Cross ? Cue : FVector::VectorPlaneProject(Cue, Plane).GetSafeNormal();
            const FQuat AimLine = FQuat::FindBetweenNormals(Reference, BladeAim);
            if (!Great && !Drive)
                CutPlane = FQuat::Slerp(FQuat::Identity, AimLine, Meet);
            const FVector Aimed = Drive ? BladeAim : AimLine.RotateVector(Axis);
            Axis = FMath::Lerp(Axis, Aimed, Meet).GetSafeNormal();
            // Let a charging foe meet the blade closer to the hilt. Forcing
            // tip contact with a diving head lifts the hands over the helmet.
            const double Length = Weapon.BladeEnd();
            // A diving opponent can engulf the exposed part of a short
            // blade. Pull the hand back far enough to present the bevel.
            const double MinReach = Length - FMath::Max(0., Mark.Z - 8.) / FMath::Max(.01, -BladeAim.Z);
            const double Exposed = !Great && Weapon.Worn() ? 44. : 28.;
            Reach = FMath::Clamp((Mark - AimOrigin).Size(), FMath::Clamp(MinReach, Exposed, Length - 4.), Length - 4.);
            // Translate the authored sweep as a whole. Chasing the moving
            // wrist here turns the flat toward a charging opponent.
            Main += (Mark - Reach * BladeAim - AimOrigin) * Meet;
        }
        const FVector StrikePoint = Main + Axis * FMath::Lerp(EdgeLength, Reach, Meet);
        if (Great && (Meet > 0. || (Cross && GripLoad > 0.)))
        {
            // Pivot about the cutting point. As a sweep passes across
            // the shoulder, leave a wrist's depth above it so the rear
            // glove can pass over the front cuff.
            Main.X = FMath::Lerp(Main.X, Left.X, FMath::Sqrt(Meet) * .7);
            if (Cross)
                Main.Z += GripLoad * FMath::Max(0., Right.Z + Palms.Right.Size() - Main.Z);
            else
                // Follow a low guard down before the rear cuff folds onto the pommel.
                Main.Z -= Meet * FMath::Clamp(Left.Z - .5 * ArmSpan - Mark.Z, 0., Palms.Right.Size());
            Axis = (StrikePoint - Main).GetSafeNormal();
            // Raising the hilt can put the cutting point beyond the tip.
            // Bring both hands along the shaft before fitting the elbows.
            Main = StrikePoint + (Main - StrikePoint).GetClampedToMaxSize(Weapon.BladeEnd());
        }
        // During recovery the blade can run parallel to a blended plane normal.
        // Blend complete grip rotations instead. Both keep the same shaft axis.
        FQuat Held = FRotationMatrix::MakeFromZX(Axis, CutPlane.RotateVector(Plane)).ToQuat();
        if (Cross && Align > 0.)
            Held = FQuat::Slerp(Held, FRotationMatrix::MakeFromZX(Axis, CutPlane.RotateVector(FVector::UpVector)).ToQuat(), Align);
        // Incoming and deflected strokes can point below the target line.
        // Use the evaluated shaft and translate both grip targets together.
        if (Swing >= 0.)
        {
            Main.Z += GroundLift(Main.Z + Axis.Z * Weapon.BladeEnd());
            // A rising cut folds the pommel back across the guard shoulder.
            // Keep the shared hilt ahead of the plate as the arms settle.
            const FVector TipOfGrip = Main + Axis * (Great ? Meadow::GreatswordPommel : Meadow::SwordPommel - Meadow::PommelRise);
            const FVector FreeShoulder = Great ? Left : FMath::ClosestPointOnSegment(TipOfGrip,
                HeroOrigin + Playback->Point(TEXT("upperarm_l")), HeroOrigin + Playback->Point(TEXT("lowerarm_l")));
            const FVector Butt = TipOfGrip - FreeShoulder;
            const double GripClearance = !Great ? -Meadow::SwordPommel + Meadow::PommelRise : !Palms.Bare ? Meadow::GreatswordSpacing :
                                         Drive ? -Meadow::GreatswordPommel : Meadow::GreatswordSpacing + 2. * Meadow::PommelRise;
            const double Room = FMath::Square(GripClearance) - Butt.X * Butt.X - Butt.Z * Butt.Z;
            if (Room > 0.)
                Main.Y += FMath::Max(0., FMath::Sqrt(Room) - Butt.Y);
        }
        // Project the shared hilt into both arms' reach before either hand
        // commits. Sliding just the rear palm leaves it floating in recovery.
        const FVector Slide(0, .5 * Action.Reach * ActionWeight, -2 * Action.Drive * ActionWeight + EaseUp);
        // As a crosscut sweeps over the support side, a straight forearm
        // would lie on the shaft. Leave room for the pommel and both cuffs
        // in the same reach fit on either body.
        const double Across = Cross ? Motion(Axis.X * Weapon.BladeEnd(), 0., ArmSpan) : 0.;
        const double Reserve = FMath::Lerp(8. * Limbs.Reach, -Meadow::GreatswordLip, Across) + .5 * Meadow::PommelRise;
        for (int Round = 0; Round < 4; ++Round)
        {
            Main -= SwordSide.Short(Main - Right, Held, Chest, GripLoad, ElbowOut, ShoulderSlide, ArmSpan - Reserve * GripLoad);
            if (!Great)
            {
                if (Cross && Meet > 0.)
                    Main += (Main - Right).GetSafeNormal() * Meet * FMath::Max(0., .8 * ArmSpan - FVector::Distance(Main, Right));
                break;
            }
            Main -= GuardSide.Short(Main - Axis * Meadow::GreatswordSpacing - Left, Held, Chest, 1.,
                                    .45 * Action.Coil, Slide, ArmSpan);
        }
        if (Meet > 0.)
        {
            // The shoulder and pommel constraints can move the hilt. Keep
            // the blade on the moving cut line through the fitted grip.
            const FQuat StrikeRotation = FQuat::FindBetweenNormals(Axis, (StrikePoint - Main).GetSafeNormal());
            Held = FQuat::Slerp(Held, StrikeRotation * Held, Meet);
        }
        Target = FMath::Lerp(Main - Base, Target, Carrying);
        RightWrist = BladeRotation = FQuat::Slerp(Held, BladeRotation, Carrying);
    }
    else if (Walking > 0. && Unarmed > 0.)
        Target = FMath::Lerp(Target, HeroOrigin + Playback->Palm(true).GetLocation() * SuitScale - Base, Walking * Unarmed);
    const double Relaxed = TwoHands ? 0. : AtRoster ? 1. : Goals.Rest;
    if (Relaxed)
    {
        const FTransform Palm = Animation->Palm(true);
        Target = FMath::Lerp(Target, HeroOrigin + Palm.GetLocation() * SuitScale - Base, Relaxed);
        // Angle the blade away from the resting fingers at the opposite hip.
        // A shared grip adjustment leaves the unarmed arm in the idle.
        const FQuat Low = FQuat(FVector::ForwardVector, FMath::DegreesToRadians(-30.)) * Palm.GetRotation();
        RightWrist = FQuat::Slerp(RightWrist, Low, Relaxed);
        BladeRotation = FQuat::Slerp(BladeRotation, Low, Relaxed);
    }
    const double FollowArm = IsAspen && !LedHands ? .70 * Carrying : 0.;
    const FVector FittedHand = SwordSide.Place(HeroRig, Base + Target, RightWrist, Chest,
                                         Single + Share + GripLoad, ElbowOut - .55 * Hangs, Incline.RotateVector(ShoulderSlide),
                                         HoldsRight, FollowArm * Unarmed, 0., Fitted && FitArms, .9 * Relax);
    const FVector Hand = FMath::Lerp(FittedHand, Base + Target, Relaxed);
    if (HoldsRight > 0. || !Playback)
    {
        // The handle crosses the palm diagonally. Carry the same grip
        // angle the hand fitting measured into the mannequin's IK socket.
        if (Palms.Bare && (OnRoad || AtRoster))
        {
            Goals.SwordGrip = HoldsRight;
            RightWrist *= FQuat(FVector::ForwardVector, Palms.RightSlant * (1. - Relaxed));
        }
        Goals.Hands[1] = FTransform(RightWrist, Hand - HeroOrigin);
    }
    Goals.Hold[1] = HoldsRight;
    RightHand->Bend(SwordSide.ForearmInHand);
    RightHand->Update(RightGlove);
    const FVector Slid = Acting ? BladeRotation.RotateVector(Meadow::LanceAxis.GetSafeNormal()) * Staged->Slide : FVector::ZeroVector;
    Sword->SetWorldLocationAndRotation(FMath::Lerp(Hand - Slid, HookPoint, Latched), BladeRotation);
    Sword->SetVisibility(!Acting || !Staged->Bare);

    FVector Free =
        Base + FMath::Lerp(K.Free + FVector(0, -4 * Flinch, 1.4 * Idle),
                           Swept + HandsLate,
                           Carrying);
    const double Support = !TwoHands ? 0. : LedHands ? LedHands->Armed : 1. - Motion(FMath::Max(Carrying, Unarmed), 0, .78);
    // Uncurl on the moving shaft before the palm starts to leave it.
    // Keep the shaft as the wrist reference until the fingers are clear.
    constexpr double FingersClear = .219;
    const bool ReleaseRod = Leaving && !KeptPail && !Acting && WalkPath.Pivot() && Travel < WalkPath.Start - WalkPath.PivotSpan;
    const double Uncurl = ReleaseRod ? Motion(Travel, Rack, FingersClear) * (1. - Motion(Travel, SetRod, TakePail)) : 0.;
    const double Withdraw = Motion(Travel, FingersClear, TakePail);
    const double LeftSeat = ReleaseRod ? 1. - Withdraw : Grip;
    const double LeftRadius = Share > .01 ? 4.8 : (ReleaseRod ? LeftSeat > 0. : Grip > .01) ? 3.6 : LeftHaft;
    // Short and Swing need the posed wrist before the final hand target is known.
    LeftHand->Pose(LeftRadius, FMath::Max3(Support, LeftSeat, Share), Acting ? Staged->Left : None, Uncurl);
    Palms.Left = LeftHand->Wrist();
    Palms.LeftSlant = LeftHand->GripSlant();
    double GuardOut = Leaving ? PivotWeight * (1. - Share) : .45 * Action.Coil - .55 * Hangs * (1 - FMath::Max(Share, Support));
    const FVector GuardSlide = Incline.RotateVector(FVector(0, -1.1 * Walk * Step + (Support > 0 ? .5 : -.6) * Action.Reach * ActionWeight,
                             .5 * Walk * Lag - 2 * Action.Drive * ActionWeight + EaseUp + Shrug));
    double Below = Meadow::GreatswordSpacing;
    FQuat SupportWrist = BladeRotation;
    if (Great)
    {
        // The rear fist slides up the long grip, to just below the other one, where its arm ends.
        const FVector Down = BladeRotation.GetUpVector() * -1., Left = HeroRig->GetBoneLocationByName(TEXT("GuardArm"), Space);
        for (int32 Round = 0; Round < 6; ++Round)
            Below = FMath::Clamp(Below - (Down | GuardSide.Short(Hand + Down * Below - Left, SupportWrist, Chest, Support, GuardOut, GuardSlide,
                                                                 94. * Limbs.Reach)),
                                 Meadow::MinGreatswordSpacing, Meadow::GreatswordSpacing);
    }
    FVector Guide = Hand - BladeRotation.GetUpVector() * Below;
    if (Spear)
    {
        // Constrain the guide palm to the actual canted pole. Let it glide
        // back to the limit of the arm at full extension, even when aiming
        // up or down at a different opponent's guard.
        const FVector Shaft = BladeRotation.RotateVector(Meadow::LanceAxis);
        const FVector Direction = Shaft.GetSafeNormal();
        const auto Left = HeroRig->GetBoneLocationByName(TEXT("GuardArm"), Space);
        const auto Elbow = HeroRig->GetBoneLocationByName(TEXT("GuardForearm"), Space);
        const auto Fist = HeroRig->GetBoneLocationByName(TEXT("GuardGrip"), Space);
        const double Radius = (Left-Elbow).Size()+(Fist-Elbow).Size()-2.3;
        const auto Delta = Left - Hand;
        const double Projection = Delta | Direction;
        const double Range = FMath::Sqrt(FMath::Max(0., Radius*Radius-Delta.SizeSquared()+Projection*Projection));
        const double SpaceOnPole = LanceGrip + 26 * Motion(HitTime, 0., .17) * (1. - Motion(HitTime, .23, .38))
                                + 12 * Motion(HitTime, .47, .61) * (1. - Motion(HitTime, .68, .87));
        double Offset = FMath::Clamp(SpaceOnPole, Projection-Range, Projection+Range);
        SupportWrist = FQuat::FindBetweenNormals(BladeRotation.GetUpVector(), Direction) * BladeRotation;
        // The same for the wrist behind that palm, which reaches less far than the palm.
        for (int32 Round = 0; Round < 6; ++Round)
            Offset -= Direction | GuardSide.Short(Hand + Direction * Offset - Left, SupportWrist, Chest, Support, GuardOut, GuardSlide,
                                                  (Left-Elbow).Size()+(Fist-Elbow).Size());
        // Let the guide slide back on the sweep, leaving at least half
        // the usual spacing for the two fists.
        if (SpearCross)
            Offset = FMath::Max(.5 * LanceGrip, Offset);
        Guide = Hand + Direction * Offset;
    }
    Free = FMath::Lerp(Free, Origin + Chest.RotateVector(FVector(12, 35, 131)), Wound);
    if (LedHands)
        Free = Base + LedHands->Left;
    Free = FMath::Lerp(Free, Guide, Support);
    const bool Casting = Fish && Travel > PoleUp;
    const bool InHand = (Casting || Retrieving) && TakeRod > 0;
    const FVector RodBase = InHand ? FMath::Lerp(Dock, Hand, Motion(TakeRod, 0, .2)) : Dock;
    if (ReleaseRod)
    {
        // Follow the visible shaft, then pass in front of the belt and
        // out to the flank while the other hand reaches down to the pail.
        const FVector OnRod = RodBase + RodRotation.GetUpVector() * 23.;
        const FVector AheadOfBelt = Base + Limbs.Hand(FVector(82., 86., 144.), false);
        const FVector Flank = Base + FVector(82. * Limbs.Reach, 0., 112.);
        Free = FMath::Lerp(FMath::Lerp(OnRod, AheadOfBelt, Withdraw),
                           FMath::Lerp(AheadOfBelt, Flank, Withdraw), Withdraw);
        // Give the cuff room over the belt as the palm leaves the shaft.
        const double CuffRoom = Motion(Travel, FingersClear, .234) * (1. - Motion(Travel, .234, .262));
        Free += FVector(0., 4., 4.) * (Limbs.Reach * CuffRoom);
    }
    else
    {
        Free = FMath::Lerp(Free, Hand + RodRotation.GetUpVector() * 23, Grip);
        Free = FMath::Lerp(Free, Base + FVector(44, -19, 102), Stooping);
    }
    // Start the free hand outside the hip as the hero straightens.
    // Sweep around the belt instead of reaching straight through the
    // chest to the far side. Finish on the actual moving crosspiece.
    if (Leaving)
    {
        const double Reach = Motion(TurnPhase, 0., .88);
        const FVector Side = Base + FVector(52., -14., 106.);
        const FVector Around = Base + FVector(82., 80., 132.);
        const FVector Assist = Hand + FVector(20., 0, 0);
        auto Path = FMath::Lerp(FMath::Lerp(Side, Around, Reach),
                                FMath::Lerp(Around, Assist, Reach), Reach);
        if (WalkPath.Pivot() && !Acting)
        {
            // Lift the left hand over the docked reel on the way to the pail.
            const double OverReel = Motion(TurnPhase, .18, .41) * (1. - Motion(TurnPhase, .45, .64));
            Path += FVector(0., 8., 18.) * OverReel;
        }
        const auto ToSide = Motion(Travel, LiftPail, WalkPath.Start - WalkPath.PivotSpan);
        Free = FMath::Lerp(Free, Path, ToSide);
        if (WalkPath.Pivot() && !Acting)
        {
            // Lead the loose elbow around the belt as the pail lifts. A narrower
            // shoulder needs more swing to reach the same point beside the hip.
            const double HipRoom = FMath::Clamp((Side.X - Base.X) / FMath::Max(1., Limbs.GuardArm.X) - 1., 0., 2.25);
            const double ElbowLead = ToSide * (1. - Motion(TurnPhase, .08, .29));
            GuardOut = FMath::Lerp(GuardOut, HipRoom, ElbowLead);
        }
    }
    auto LeftWrist = FRotator(0, -9 * (1 - Carrying),
                                FMath::Lerp(-17. * Guard, 84 - .8 * FreeSlant, Carrying))
                         .Quaternion() * TurnIn;
    if (Acting && Staged->Reach > 0.)
    {
        const FVector Over = FMath::Lerp(Free, ScenePalm, Staged->Reach) + FVector(0, 0, 9. * sin(UE_DOUBLE_PI * Staged->Reach));
        const auto Joint = [&](const TCHAR *Name) { return HeroRig->GetBoneLocationByName(Name, Space); };
        const FVector Left = Joint(TEXT("GuardArm")), Elbow = Joint(TEXT("GuardForearm"));
        LeftWrist = GuardSide.Swing(LeftWrist, Staged->Wrist.Quaternion(), Staged->Reach, FMath::Lerp(Free, ScenePalm, .5) - Left, Chest, GuardOut,
                                    GuardSlide, FVector::Distance(Left, Elbow) + FVector::Distance(Elbow, Joint(TEXT("GuardGrip"))));
        Free = Over;
    }
    if (LedHands)
        LeftWrist = LedHands->LeftWrist;
    LeftWrist = FQuat::Slerp(LeftWrist, SupportWrist, Support);
    if (ReleaseRod)
    {
        // Let the wrist turn out with the open palm before it hangs loose.
        const FQuat OutwardPalm = FQuat::Slerp(RodRotation, FRotator(-38., 44., 20.).Quaternion(),
                                              Motion(Travel, FingersClear, .247));
        LeftWrist = FQuat::Slerp(OutwardPalm, LeftWrist, Motion(Travel, .230, .307));
    }
    else
        LeftWrist = FQuat::Slerp(LeftWrist, RodRotation, Grip);
    LeftWrist = FQuat::Slerp(LeftWrist, FRotator(0, 90, 90).Quaternion(), Share);
    // A scene can bring this hand to the weapon as well. There it closes on it.
    const double Together = Acting && Sword->IsVisible() ? (1. - Unarmed) * (1. - FMath::SmoothStep(30., 45., FVector::Distance(Free, Hand))) : 0.;
    const double HoldsLeft = FMath::Max3(FMath::Max(Support, Together), LeftSeat, Share);
    LeftHand->Pose(LeftRadius, HoldsLeft, Acting ? Staged->Left : None, Uncurl);
    Palms.Left = LeftHand->Wrist();
    Palms.LeftSlant = LeftHand->GripSlant();
    if (Walking > 0.)
        Free = FMath::Lerp(Free, HeroOrigin + Playback->Palm(false).GetLocation() * SuitScale, Walking * (1. - Support));
    if (NativeGuard && !TwoHands && HoldsLeft == 0.)
    {
        const FTransform Palm = Animation->Palm(false);
        Free = HeroOrigin + Palm.GetLocation() * SuitScale;
        LeftWrist = Palm.GetRotation();
    }
    else if (Relaxed)
    {
        const FTransform Palm = Animation->Palm(false);
        Free = FMath::Lerp(Free, HeroOrigin + Palm.GetLocation() * SuitScale, Relaxed);
        LeftWrist = FQuat::Slerp(LeftWrist, Palm.GetRotation(), Relaxed);
    }
    const FVector SupportAt = GuardSide.Place(HeroRig, Free, LeftWrist, Chest, FMath::Max(Share, Support), GuardOut, GuardSlide,
                    FMath::Max(HoldsLeft, Acting ? Staged->Reach : 0.), FollowArm, Support,
                    Great && !LedHands && !Acting && Support == 1. && Share == 0. && Grip == 0., .9 * Relax);
    // A free hand has no interaction target. Let the graph carry the
    // whole arm with the animated torso, including its wrist and fingers.
    const bool FreeArm = OnRoad && !TwoHands && Palms.Bare && HoldsLeft == 0.;
    if (OnRoad && TwoHands && Palms.Bare && Support == 1.)
    {
        Goals.Guide = Great ? EHeroGuide::Rear : EHeroGuide::Forward;
        Goals.Hands[0] = FTransform(SupportWrist, Guide - HeroOrigin);
    }
    else if (!FreeArm && Relaxed < 1. && (HoldsLeft > 0. || !Playback))
        Goals.Hands[0] = FTransform(LeftWrist, SupportAt - HeroOrigin);
    Goals.Hold[0] = HoldsLeft;
    LeftHand->Bend(GuardSide.ForearmInHand);
    LeftHand->Update(LeftGlove);
    const int Scene = Acting ? FilmCut : InAisle() ? -3 : Travel >= WalkPath.Cut ? -2 : -1;
    if (IsAspen)
    {
        // Sample the moving ribs before WalkRig places the whole hero on
        // the road. A rigid shell or reduced motion locks this layer.
        const auto &Armor = Appearance->Armor;
        const double Give = QuestPreferences::ReducedMotion() ? 0. : !Armor.Worn() ? 1. : Armor.Is(TEXT("Leather Armor")) ? .3 : 0.;
        auto Panel = HeroRig->GetBoneTransformByName(TEXT("Bodice"), Space);
        const FVector At = Panel.GetLocation();
        const auto Shifted = Bodice.Follow({At.X, At.Y, At.Z}, Acting ? FilmAt : Clock, Scene, Give);
        Panel.AddToTranslation(FVector(Shifted.X, Shifted.Y, Shifted.Z));
        HeroRig->SetBoneTransformByName(TEXT("Bodice"), Panel, Space);
    }
    // The HUD can tick after the component tick. Commit skin and rigid
    // pieces together so a fast downswing cannot expose last frame's palm.
    // DrapeCloak refreshes the driver after sampling the placed body.
    WalkRig();
    if (Skirt)
    {
        // Use the same gusts and shelter as the cape, but hold a filmed
        // pose on its own clock.
        const bool Sheltered = !Acting && (OnLocation ? LastScene : FromScene).Z == 2;
        const Cloth::Air Breeze{Swaying(), Sheltered ? .62f : 1.f, QuestPreferences::ReducedMotion()};
        Skirt->Drape(Legs, Body, Sword, HeroRig, Acting ? FilmAt : Clock, Scene, Breeze);
    }
    DrapeCloak(Strap);
    FinishMannequin(Goals);
#if !UE_BUILD_SHIPPING
    static const bool CheckFit = FParse::Param(FCommandLine::Get(), TEXT("QuestClearance"));
    if (CheckFit && Reviewing && Appearance && ReviewFrame > 0)
    {
        static ClearanceStudy::Study Fitting;
        Fitting.Trace(ReviewFrame, Swaying(), Cape.Threads().Restarts, *Appearance, Strap.Weight, HeroHead, Scarf,
                      LedHands && LedHands->Armed <= .5 ? nullptr : Sword.Get(), Headgear,
                      Vambrace, OffHand, Shoulder, GuardShoulder);
    }
#endif
#if WITH_EDITOR
    if (Reviewing && (Headgear->GetAttachParent() != Mannequin ||
                      Headgear->GetAttachSocketName() != HelmetSocket ||
                      !Headgear->GetComponentTransform().Equals(
                          Headgear->GetRelativeTransform() * Mannequin->GetSocketTransform(TEXT("Head")), .01) ||
                      !Headgear->GetComponentTransform().TransformPosition(Limbs.Skull).Equals(
                          Mannequin->GetBoneLocation(TEXT("Head")), .1) ||
                      !Headgear->GetComponentScale().Equals(FVector(HeadScale), .001)))
        UE_LOG(LogTemp, Error, TEXT("Head attachment lost its pivot or scale on %s"), Limbs.Mesh);
#endif
    if (Acting && Film)
    {
        FTransform Held = Sword->GetComponentTransform();
        Held.AddToTranslation(-Cinema::District);
        Film->Posed([Animation](FName Name) { return Animation->Landmark(Name) - Cinema::District; }, Held);
    }
    if (FocusAmount > 0)
    {
        // Center the traveller in the open part of the sheet. Track the
        // path, not the head bob or sword arm. This also works in the
        // gallery where the camera already follows a diagonal route.
        const FVector Feet = InAisle() ? AislePosition() : FVector(0, -131, -3) + WalkPath.Offset(Travel);
        const FVector Local = RoadCamera->GetActorTransform().InverseTransformPosition(Feet + FVector(0, 0, 111));
        const double Half = Local.X * FMath::Tan(FMath::DegreesToRadians(
            double(RoadCamera->GetCameraComponent()->FieldOfView) * .5));
        const double Pan = Local.Y + .57 * Half;
        RoadCamera->AddActorWorldOffset(RoadCamera->GetActorRightVector() * Pan * FocusAmount);
    }
    PailPart->SetVisibility(ShowRod);
    BailPart->SetVisibility(ShowRod);
    PailContact->SetVisibility(ShowRod);
    if (ShowRod)
    {
        // After WalkRig the glove already includes the approach, turn and
        // departure. Follow its solved position, never the intended target.
        const FQuat Facing = FRotator(0, WalkPath.Angle(Travel), 0).Quaternion();
        const FQuat BucketSwing = FQuat(FVector::ForwardVector, (1 - Bucket.Rest) * (.106 * Sway - .048 * LoadTurn));
        const FQuat Rot = Facing * BucketSwing;
        const FVector Palm = RightGlove->GetComponentLocation();
        const FVector Pin = Palm - Rot.RotateVector(Bucket.Handle() - FVector(10. * Share, 0, 0));
        const FVector Bottom = Bucket.Rest >= 1 ? Foot : Pin;
        PailPart->SetWorldLocationAndRotation(Bottom, Rot);
        BailPart->SetWorldLocationAndRotation(Bottom + Rot.RotateVector(Meadow::Angling::Pivot), Rot * Bucket.Fold);
        PailContact->SetWorldLocation({Bottom.X, Bottom.Y, -2.38});
        const double Shade = 1. - .68 * Motion(Bottom.Z, -3., 27.);
        PailContact->SetWorldScale3D({Shade, Shade, 1});
    }
    // The shared session may resume at a pond halfway through a haul.
    // Keep the previous catch showing until the incoming fish is under.
    FString Contents = PailSpecies;
    if (!ShowRod)
        Contents.Reset();
    else if (LandingNow)
    {
        if (LastCatch >= Drop + .592)
            Contents = Landings.Last().Name;
    }
    else if (Fish)
        Contents = Fish->GetStringField(TEXT("last"));
    if (PailSpecies != Contents)
    {
        PailSpecies = Contents;
        Meadow::Mesh Fin;
        const bool Kept = !Contents.IsEmpty() && InBucket(Fin, Contents);
        if (Kept)
        {
            Fin.Apply(PailFish, Surface);
            SettledAt = Clock;
        }
        PailFish->SetVisibility(Kept);
    }
    if (PailFish->IsVisible())
    {
        const double Age = Clock - SettledAt;
        const double Roll = 2.6 * sin(Clock * 3.) + 3.5 * sin(9.1 * Age) * exp(-Age * 2.);
        const double Wake = -17. * (1 - Motion(Age, 0., .14)) + .94 * sin(Clock * 4.);
        const auto PailTransform = PailPart->GetComponentTransform();
        const auto Swell = FRotator(0, 5 + 5 * sin(Clock * 2.4), Roll + 3 * Sway).Quaternion();
        PailFish->SetWorldLocationAndRotation(PailTransform.TransformPosition({0, 0, Water + Wake}), PailTransform.GetRotation() * Swell);
    }
    RodPart->SetVisibility(ShowRod);
    Hooks LandingHooks;
    Spray Wakes[2]{};
    CatchPart->SetVisibility(LandingNow);
    if (LandingNow)
    {
        Meadow::Mesh Landing;
        for (const auto &Caught : Landings)
        {
            const Spray Wake = Meadow::LandFish(Landing, LandingHooks, Caught.Name, Caught.Rarity,
                                                Caught.At + LastCatch, LastCatch, Caught.Index, Caught.Count);
            if (Caught.Index >= 0 && Caught.Index < 2)
                Wakes[Caught.Index] = Wake;
        }
        Landing.Apply(CatchPart, Surface);
    }
    SampleSpray(Wakes);
    const bool OnHook = LandingHooks.Count && LastCatch < Drop + .234;
    const double Flight = Retrieving ? ReturnLine
                          : LandingNow ? Motion(Toss, .39, .984)
                          : Recast ? 1 - Motion(Turn, 0, .25) + Motion(Turn, .55, 1.)
                                   : Motion(Travel, .87, .995);
    const double LineReach = FMath::Clamp(Flight, 0., 1.);
    // A fast fishing session may already be reeling before the view has
    // reached the pier. Never sound a bite until the line is on the water.
    if (!Fish || Acting || Film || Leaving)
        LineSounds = {};
    else if (const FName Splash = LineSounds.Sample(LineReach, InHand && !OnHook); !Splash.IsNone())
        QuestAudio::Cue(GetWorld(), Splash);
    LinePart->SetVisibility(ShowRod);
    if (ShowRod)
    {
        RodPart->SetWorldLocationAndRotation(RodBase, RodRotation);
        // Keep the visible strand pinned to the flexing blank in every
        // pose. Avoid a stale tip during swings at high refresh rates.
        const double Load = TakeRod * (.15 + Tension * (.76 + .16 * Tug) + .36 * Wind - .63 * Follow);
        Meadow::Mesh Pole;
        const FVector Tip = Meadow::Rod(Pole, Load, Reel ? 9 * Since : 0.);
        Pole.Apply(RodPart, Surface);
        Meadow::Mesh Line(false);
        const FVector Eye = RodPart->GetComponentTransform().TransformPosition(Tip);
        if (OnHook)
            DrawLeader(Line, Eye, LandingHooks, LastCatch, Landings.Last().At + LastCatch);
        else
        {
            const double Trail = (Leaving ? -.54 : .83) * sin(UE_DOUBLE_PI * TakeRod)
                                 + .34 * Wind - .48 * Follow;
            Meadow::CastLine(Line, Eye, Clock, Tension, InHand ? LineReach : 0., Trail);
        }
        Line.Apply(LinePart, Surface);
    }

    // The incoming snapshot already has the next enemy's health. Keep the
    // previous bar and rig together until the same frame can replace both.
    if (!AwaitingEnemy)
        UpdateEnemyBar();
    Spell->SetVisibility(false);
    SpellEffects(Beast != nullptr);
    EnemyShade->SetVisibility(Beast != nullptr);
    EnemyShade->SetWorldLocation(FVector(0, BeastRig->GetComponentLocation().Y, -2.1));
    EnemyShade->SetWorldScale3D(FVector(Size, Size, 1));
    // Each blade and jaw owns its contact, even on the same tick.
    const bool Visible = (Travel > .85 || Travel < .16) && !Fish;
    const float HeroAge = (HitTime - ContactTime) / SwingRate;
    const float FoeAge = HurtTime - ContactTime;
    Sparks->SetVisibility(Visible && HeroAge >= 0 && HeroAge < .24);
    CounterSparks->SetVisibility(Visible && FoeAge >= 0 && FoeAge < .24);
    FVector EdgePoint = Hand + BladeRotation.RotateVector(Edge);
    if (Meet > 0.)
    {
        // Measure on the fitted blade after both arms have limited its
        // reach. A moving target can meet the steel well behind the tip.
        const FVector Axis = BladeRotation.GetUpVector();
        const FVector Nearest = FMath::ClosestPointOnSegment(Mark, Hand + 28. * Axis, Hand + Weapon.BladeEnd() * Axis);
        EdgePoint = FMath::Lerp(EdgePoint, Nearest, Meet);
    }
    BladeTrace.Trace(HitTime, EdgePoint);
    EdgeLight(Visible);
    const auto &MonsterContact = MonsterTrace.Point;
    const FVector Counter(-69, Shape.Mesh ? FMath::Clamp(MonsterContact.Y, -117., -59.) : -90.,
                          Shape.Mesh ? FMath::Clamp(MonsterContact.Z, 62., 201.) : 130.);
    // Project the weapon edge onto a plane in front of the target, keeping
    // it on the camera ray so canting a spear does not lower the spark.
    const FVector Eye = RoadCamera->GetActorLocation();
    const FVector Sight = BladeTrace.Point - Eye;
    const FVector Contact = Sight.X > 1. ? Eye + Sight * ((-69. - Eye.X) / Sight.X) : BladeTrace.Point;
    const float Flash = Sparks->IsVisible() ? Pulse(HeroAge, .21) : 0;
    const float CounterFlash = CounterSparks->IsVisible() ? Pulse(FoeAge, .21) : 0;
    Impact->SetWorldLocation((Flash >= CounterFlash ? Contact : Counter) + FVector(-17, 0, 0));
    Impact->SetIntensity(2900 * FMath::Max(Flash, CounterFlash));
    if (!Sparks->IsVisible() && Chips && Chips->IsActive())
        Chips->DeactivateImmediate();
    if (!CounterSparks->IsVisible() && CounterChips && CounterChips->IsActive())
        CounterChips->DeactivateImmediate();
    if (Sparks->IsVisible())
    {
        Sparks->SetWorldLocation(Contact);
        StrikeSparks(HeroAge, true);
    }
    if (CounterSparks->IsVisible())
    {
        CounterSparks->SetWorldLocation(Counter);
        StrikeSparks(FoeAge, false);
    }
#if WITH_EDITOR
    static const bool AuditMotion = FParse::Param(FCommandLine::Get(), TEXT("QuestMotionAudit"));
    static const bool AuditRoute = FParse::Param(FCommandLine::Get(), TEXT("QuestRouteAudit"));
    if (Playback && (AuditMotion || AuditRoute))
    {
        if (Playback->GetSkelMeshComponent() != Mannequin.Get() || !Mannequin->IsVisible() ||
            Mannequin->bHiddenInGame || !Mannequin->GetComponentTransform().Equals(Route, .01))
            UE_LOG(LogTemp, Error, TEXT("Hero motion graph lost its visible mesh or route"));
    }
    static const bool AuditOffHand = FParse::Param(FCommandLine::Get(), TEXT("QuestOffHandAudit"));
    if (AuditOffHand && !Reviewing && !Studying && OnRoad && Beast && Travel >= 1. && Sword->IsVisible())
        TraceStrike(IsAspen ? TEXT("Aspen") : TEXT("Rowan"), int32(GFrameCounter));
    else if (AuditMotion && !Reviewing && !Studying && Swing >= 0.)
        TraceStrike(FString::Printf(TEXT("%s-%s-%s"), IsAspen ? TEXT("Aspen") : TEXT("Rowan"),
                                   Drive ? TEXT("Thrust") : Gesture.Move == Rowan::Stroke::Rise ? TEXT("Rise") :
                                   Gesture.Move == Rowan::Stroke::Cross ? TEXT("Cross") : TEXT("Cut"),
                                   StrikeTarget() == FallenRig.Get() ? TEXT("Falling") : *Name.Replace(TEXT(" "), TEXT("_"))),
                    int32(GFrameCounter));
#endif
}

#if WITH_EDITOR
void AMeadowHUD::FinishStill()
{
    if (StillPath.IsEmpty())
        return;
    if (WritingStill.IsValid() && WritingStill.Get())
    {
        UE_LOG(LogTemp, Display, TEXT("Quest saved still %s"), *FPaths::GetCleanFilename(StillPath));
    }
    else
    {
        UE_LOG(LogTemp, Error, TEXT("Failed to save Quest still %s"), *StillPath);
    }
    StillPath.Reset();
}

void AMeadowHUD::SaveStill(int32 Width, int32 Height, const TArray<FColor> &Pixels)
{
    // The viewport owns Pixels until this callback returns. Keep at most one
    // copy encoding while the next still builds its temporal history.
    FinishStill();
    StillPath = FScreenshotRequest::GetFilename();
    auto Task = MakeUnique<FImageWriteTask>();
    Task->Filename = StillPath;
    Task->Format = EImageFormat::PNG;
    Task->PixelData = MakeUnique<TImagePixelData<FColor>>(FIntPoint(Width, Height), TArray64<FColor>(Pixels));
    auto &Queue = FModuleManager::LoadModuleChecked<IImageWriteQueueModule>("ImageWriteQueue").GetWriteQueue();
    WritingStill = Queue.Enqueue(MoveTemp(Task));
}
#endif

// Automated screenshots use only real ticks. Hold the pose to let TAA converge.
void AMeadowHUD::Review()
{
#if !UE_BUILD_SHIPPING
    static const bool Measure = FParse::Param(FCommandLine::Get(), TEXT("QuestTiming"));
    if (Measure && Take.IsValid())
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(QuestHero_BenchmarkFrame);
        MeasureFrameTimes();
        return;
    }
#endif
    // A rig study is an animation rehearsal, isolated from both the game
    // and normal recorded gameplay. Warm the scene between camera cuts.
#if !UE_BUILD_SHIPPING
    static const bool ArmsOnly = FParse::Param(FCommandLine::Get(), TEXT("QuestArms"));
    if (Take.IsValid() && Studying && ArmsOnly)
    {
        // Hold an individual pose through warm-up for a still. The numeric sweep
        // always visits the entire exercise, even if a pose was also requested.
        static const bool OnlyNumbers = FParse::Param(FCommandLine::Get(), TEXT("QuestArmAudit"));
        int32 StillFrame = -1;
        if (!OnlyNumbers)
            FParse::Value(FCommandLine::Get(), TEXT("QuestArmPose="), StillFrame);
        const int Count = StillFrame >= 0 ? 1 : Meadow::ArmStudy::Frames;
        const int Warm = OnlyNumbers ? 1 : 24, Block = Warm + Count;
        const int Index = ReviewFrame / Block, F = ReviewFrame % Block - Warm;
        if (Index >= Shots.Num())
        {
            FinishAudit();
            return;
        }
        ++ReviewFrame;
        Run.Frame = Take->GetObjectField(Shots[Index]);
        StudyArms(Shots[Index], StillFrame >= 0 ? FMath::Min(StillFrame, Meadow::ArmStudy::Frames - 1) : F);
        if (F >= 0 && OnlyNumbers)
            TraceArms(Shots[Index], F);
        else if (F >= 0)
            FScreenshotRequest::RequestScreenshot(
                FString::Printf(TEXT("%s-%04d.png"), *Sequence, Index * Count + F), false, false);
        return;
    }
#endif
    if (Take.IsValid() && Studying)
    {
        static const bool Contacts = FParse::Param(FCommandLine::Get(), TEXT("QuestContacts"));
        static const bool SecondCut = FParse::Param(FCommandLine::Get(), TEXT("QuestReply"));
        static const bool Quartet = Forms && !Contacts && FParse::Param(FCommandLine::Get(), TEXT("QuestQuartet"));
        static const int Chosen = [] {
            int Index = 0;
            FParse::Value(FCommandLine::Get(), TEXT("QuestStroke="), Index);
            return FMath::Clamp(Index, 0, 3);
        }();
        int Move = SecondCut ? 1 : Chosen;
#if WITH_EDITOR
        // The four motion passes use the ordinary stroke order and timing.
        if (AuditIndex != INDEX_NONE)
            Move = AuditIndex;
#endif
        Gesture = {static_cast<Rowan::Stroke>(Move), Rowan::Guard::Ready, false, true};
        const int Warm = Contacts ? 4 : 12, Count = Contacts ? 7 : Quartet ? 168 : 90, Block = Warm + Count;
        const int Index = ReviewFrame / Block;
        if (Index >= Shots.Num())
        {
            FinishAudit();
            return;
        }
        const int F = ReviewFrame % Block - Warm;
        if (F == -Warm)
        {
            Run.Frame = Take->GetObjectField(Shots[Index]);
            HitTime = HurtTime = 100;
            Pose();
            if (StreamingReview())
                return;
            // This warm-up only loads the mesh. Latch the height after the
            // fixture below has chosen its bind, even for a repeated stroke.
            GreatAim = {};
            UE_LOG(LogTemp, Display, TEXT("Study %s > %s"), *Model, *GetNameSafe(BeastRig->GetSkinnedAsset()));
        }
        ++ReviewFrame;
        const double Time = FMath::Max(0, F) / 30.;
        Clock = 5 + Time;
        SpawnTime = Forms ? Time + 2 : Time;
        const int EnemyFrame = Forms ? 49 : 32;
        const int HeroFrame = Forms ? 11 : 57;
        HurtTime = F >= EnemyFrame ? Time - EnemyFrame / 30. : 100;
        HitTime = F >= HeroFrame ? Time - HeroFrame / 30. : 100;
        if (Contacts)
        {
            SpawnTime = 4;
            HurtTime = F >= 4 ? ContactTime + (F - 5) / 30. : 100;
            HitTime = F > 0 && F < 4 ? ContactTime + (F - 2) / 30. : 100;
            Clock = 4. + FMath::Max(0, F) / 30.;
        }
#if !UE_BUILD_SHIPPING
        static const bool GestureAudit = FParse::Param(FCommandLine::Get(), TEXT("QuestStrikeAudit"));
        // Rehearse an entire phrase in one static shot. Keep this clock
        // local to the wardrobe so the game never plays a manufactured hit.
        static const bool Solo = Forms && !GestureAudit && !Contacts &&
                                 FParse::Param(FCommandLine::Get(), TEXT("QuestSolo"));
        if (Quartet || Solo)
        {
            const int StrokeIndex = Quartet ? FMath::Clamp((F - 8) / 40, 0, 3) : int(F >= 49);
            const int Start = 8 + (Quartet ? 40 : 41) * StrokeIndex;
            const auto From = StrokeIndex == 0 ? Rowan::Guard::Ready :
                Rowan::Phrase{static_cast<Rowan::Stroke>(StrokeIndex - 1), Rowan::Guard::Ready, false, true}.Finish();
            Gesture = {static_cast<Rowan::Stroke>(StrokeIndex), From, false, F >= Start};
            HitTime = F >= Start ? FMath::Max(0., ContactTime + (F - Start - 12) / 30.) : 100.;
            HurtTime = 100.;
        }
        // Align the audit and its matching films exactly with contact.
        if (GestureAudit)
        {
            // The fixture can exercise additional reach heights without
            // synthesizing any gameplay commands or enemy rewards.
            double Height = 0;
            if (Run.Frame->TryGetNumberField(TEXT("studyHeight"), Height))
                GuardZ = Height;
            else if (F == -Warm && BeastRig->GetSkinnedAsset())
            {
                // Consecutive fits reuse the same Beetle. Its natural height
                // must not inherit the tall opponent of the previous test.
                GuardZ = Bestiary::GuardHeight(BeastRig, Shape, 1.);
            }
            if (F > HeroFrame)
                HitTime = ContactTime + (F - HeroFrame - 12) / 30.;
            // Test a diving target, an interrupted windup, and the absence of
            // an attack cue. These overrides never reach the live event queue.
            static const bool MotionAudit = FParse::Param(FCommandLine::Get(), TEXT("QuestMotionAudit"));
            const auto &Shot = Shots[Index];
            if (MotionAudit && F >= 14 && (Shot.EndsWith(TEXT("Dive")) || Shot.EndsWith(TEXT("Wind"))))
                HurtTime = FMath::Max(0.f, (Shot.EndsWith(TEXT("Dive")) ? .325f : .235f) + (F - HeroFrame - 12) / 30.f);
            double Reply;
            if (MotionAudit && F >= HeroFrame && Run.Frame->TryGetNumberField(TEXT("studyReply"), Reply))
                HurtTime = Reply + (F - HeroFrame) / 30.;
            if (MotionAudit && Shot.EndsWith(TEXT("Block")))
            {
                // A hasted strike is still recovering when the next one is blocked.
                const Rowan::Phrase Prior{Gesture.Move == Rowan::Stroke::Drive ? Rowan::Stroke::Cross : Rowan::Stroke::Drive,
                                          Rowan::Guard::Ready, false, true};
                if (F < HeroFrame)
                {
                    Gesture = Prior;
                    HitTime = F > 0 ? (F - 1) / 15.f : 100.f;
                }
                else
                {
                    Gesture.From = Prior.Finish();
                    Gesture.Blocked = true;
                }
            }
            if (MotionAudit && (Shot.EndsWith(TEXT("Miss")) ||
                                (Shot.EndsWith(TEXT("Skip")) && F < HeroFrame + 12) ||
                                (Shot.EndsWith(TEXT("Cancel")) && F >= HeroFrame + 6)))
            {
                HitTime = 100;
                Gesture = {};
            }
        }
#endif
        Pose();
#if !UE_BUILD_SHIPPING
        if (Solo)
        {
            // Leave enough headroom for the lifted greatsword and keep
            // the ground visible throughout a step and its recovery.
            RoadCamera->SetActorLocation(FVector(-1290, -95, 359));
            RoadCamera->GetCameraComponent()->PostProcessSettings.DepthOfFieldFocalDistance = 1306;
            if (FParse::Param(FCommandLine::Get(), TEXT("QuestHigh")))
            {
                const FVector Centre(0, -68, 132), Above(-474, -68, 1415);
                RoadCamera->SetActorLocationAndRotation(Above, (Centre - Above).Rotation());
                RoadCamera->GetCameraComponent()->PostProcessSettings.DepthOfFieldFocalDistance =
                    FVector::Distance(Above, Centre);
            }
            BeastRig->SetVisibility(false);
            EnemyShade->SetVisibility(false);
            Sparks->SetVisibility(false, true);
            Impact->SetIntensity(0);
        }
        if (GestureAudit)
        {
            if (F >= 0)
                TraceStrike(Shots[Index], F);
            // Explicit hand and clearance films use the numeric audit's
            // exact 30 Hz samples, including the chosen guard height.
            static const bool RecordStudy = FParse::Param(FCommandLine::Get(), TEXT("QuestClip"));
            if (!RecordStudy)
                return;
        }
#endif
        if (F >= 0)
            FScreenshotRequest::RequestScreenshot(
                FString::Printf(TEXT("%s-%04d.png"), *Sequence, Index * Count + F), false, false);
        return;
    }
    if (Take.IsValid() && AnimatedReview)
    {
        // Frames are consecutive, unmodified Rust snapshots. Motion is sampled
        // at a fixed rate independent of the speed of offscreen rendering.
#if !UE_BUILD_SHIPPING
        // Replay the same snapshots late in a session without advancing Quest.
        if (ReviewFrame == 0 && FParse::Param(FCommandLine::Get(), TEXT("QuestLateReview")))
        {
            Clock = 14. * 86400.;
            UE_LOG(LogTemp, Display, TEXT("Quest review clock %.0f"), Clock);
        }
#endif
        const int Frame = ReviewFrame++ - 42;
        if (Frame < 0)
        {
            SpawnTime = 2;
            Pose();
            return;
        }
        constexpr double Rate = 30.;
        static const bool PerFrame = FParse::Param(FCommandLine::Get(), TEXT("QuestFrames"));
        const int Tick =
            PerFrame ? Frame : FMath::FloorToInt((Frame * 1000.) / (Rate * Run.Number(TEXT("tickMs"))));
        if (Tick >= Shots.Num())
        {
            FinishAudit();
            return;
        }
#if !UE_BUILD_SHIPPING
        // Stress both edges of the local book overlay without changing
        // the recorded simulation or any of the fishing timestamps.
        static const bool ReadBook = FParse::Param(FCommandLine::Get(), TEXT("QuestReadBook"));
        if (ReadBook)
        {
            Sheet = Frame % 30 >= 15 || Frame % 30 < 5;
            SheetPage = Frame / 30 % 2 ? 0 : 2;
        }
#endif
        if (Run.Frame != Take->GetObjectField(Shots[Tick]))
        {
            const int OldLevel = Run.Number(TEXT("level"));
            Run.Frame = Take->GetObjectField(Shots[Tick]);
            ReceiveStep(OldLevel);
        }
        Pose();
#if !UE_BUILD_SHIPPING
        static const bool RouteAudit = FParse::Param(FCommandLine::Get(), TEXT("QuestRouteAudit"));
        if (RouteAudit)
            TraceJourney(Frame);
        else
#endif
            FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s-%04d.png"), *Sequence, Frame),
                                                  false, false);
        Clock += 1. / Rate;
        SpawnTime += 1. / Rate;
        NoticeTime += 1. / Rate;
        HitTime += SwingRate / Rate;
        HurtTime += 1. / Rate;
        return;
    }
    if (Take.IsValid())
    {
        int Hold = 48;
#if !UE_BUILD_SHIPPING
        // A continuous camera move carries temporal history between frames.
        {
            FString Detail;
            Take->GetObjectField(Shots[0])->TryGetStringField(TEXT("fitting"), Detail);
            if (Detail == TEXT("orbit"))
                Hold = 2;
        }
#endif
        const int Index = ReviewFrame / Hold;
        if (Index >= Shots.Num())
        {
#if WITH_EDITOR
            FinishStill();
#endif
            FPlatformMisc::RequestExit(false);
            return;
        }
        const FString &Shot = Shots[Index];
        if (ReviewFrame % Hold == 0)
        {
            RoadCamera->SetActorRotation(FRotator(-9., 0., 0.));
            // A still is independent of the preceding shot, which might
            // belong to a different match of the very same game.
            Challenge = {};
            ShrineMotion.Attempts = -1;
            ShrineMotion.Width = 0;
            Run.Frame = Take->GetObjectField(Shot);
            Strike = Run.Frame->GetNumberField(TEXT("strike"));
            Critical = Run.Flag(TEXT("critical"));
            Hurt = Run.Frame->GetNumberField(TEXT("hurt"));
            HitTime = Strike ? ContactTime + .04f : 2;
            HurtTime = Hurt ? ContactTime + .04f : 2;
            LegendaryNotice = false;
            NoticeExit = QuestCombat::ENoticeExit::None;
            Run.Frame->TryGetBoolField(TEXT("landed"), LegendaryNotice);
            Notice = Run.Text(TEXT("notice"));
            NoticeTime = LegendaryNotice ? .39f : 100.f;
            Sheet = Shot.StartsWith(TEXT("Sheet"));
            SheetPage = Shot.Contains(TEXT("Gear"))   ? 1
                        : Shot.Contains(TEXT("Path")) ? 2
                        : Shot.Contains(TEXT("Log"))  ? 3
                        : Shot.Contains(TEXT("Deep")) ? 4
                                                      : 0;
            Pose();
            if (StreamingReview())
                return;
            SpawnTime = 2;
            Pose();
#if !UE_BUILD_SHIPPING
            ReviewControls();
            // Close camera tests are restricted to individual developer
            // stills. No player-facing zoom, inventory edits or stat changes.
            double Angle = 0.;
            static const bool Clean = FParse::Param(FCommandLine::Get(), TEXT("QuestClean"));
            const bool Portrait = Run.Frame->TryGetNumberField(TEXT("portraitDegrees"), Angle);
            FString Detail;
            Run.Frame->TryGetStringField(TEXT("fitting"), Detail);
            HiddenUI = Clean || Portrait || !Detail.IsEmpty();
            // Inspect the sculpt without the starter's straps, hood and boots.
            for (auto Part : {LeadBoot, RearBoot, LeadShin, RearShin, Legs, Headgear, Body, Arm, Shoulder, GuardShoulder, Scarf})
                Part->SetVisibility(Detail != TEXT("body"));
            if (Portrait || !Detail.IsEmpty())
            {
                FVector Centre = HeroRig->GetBoneLocation(TEXT("Head")) + FVector(-1, 8, 2);
                double Range = 311., Raise = 8., FocusOffset = 12.;
                if (Detail == TEXT("orbit"))
                {
                    Centre = Body->GetComponentTransform().TransformPosition({0, 5, 184});
                    Range = 483.;
                    Raise = 28.;
                }
                else if (Detail == TEXT("crest"))
                {
                    Centre += FVector(1, -7, -3);
                    Range = 220.;
                }
                else if (Detail == TEXT("cuirass") || Detail == TEXT("back"))
                {
                    Centre = Body->GetComponentTransform().TransformPosition({0, 3, 159});
                    Range = Detail == TEXT("back") ? 390. : 227.;
                    if (Detail == TEXT("back") && Appearance && Appearance->Weapon.Is(TEXT("Greatsword")))
                    {
                        const FTransform Local = Sword->GetComponentTransform().GetRelativeTransform(Body->GetComponentTransform());
                        const FVector Tip = Local.TransformPosition(FVector::UpVector * Appearance->Weapon.BladeEnd());
                        UE_LOG(LogTemp, Display, TEXT("Quest back blade %s %.2f %.2f"), *Shot, Local.GetLocation().Z, Tip.Z);
                    }
                    FocusOffset = 24.;
                }
                else if (Detail == TEXT("plate"))
                {
                    Centre = Body->GetComponentTransform().TransformPosition({-12, 10, 158});
                    Range = 492.;
                    Raise = 22.;
                    FocusOffset = 26.;
                }
                else if (Detail == TEXT("boots"))
                {
                    Centre = (LeadBoot->Bounds.Origin + RearBoot->Bounds.Origin) * .5 + FVector(0, 0, 39);
                    Range = 356.;
                    Raise = 33.;
                }
                else if (Detail == TEXT("left") || Detail == TEXT("right"))
                {
                    Centre = (Detail == TEXT("left") ? LeftGlove : RightGlove)->GetComponentLocation();
                    Range = 132.;
                    Raise = 11.;
                    FocusOffset = 3.;
                }
                else if (Detail == TEXT("grip"))
                {
                    Centre = RightGlove->GetComponentLocation() + FVector(0, 0, 4);
                    Range = 279.;
                    Raise = 16.;
                }
                else if (Detail == TEXT("blade"))
                {
                    Centre = Sword->Bounds.Origin;
                    Range = FMath::Clamp(6.12 * Sword->Bounds.SphereRadius, 306., 755.);
                    FocusOffset = 0.;
                }
                else if (Detail == TEXT("suit") || Detail == TEXT("body"))
                {
                    Centre = FVector(0, -114, 128);
                    Range = 784.;
                    Raise = 45.;
                    int32 Tris = 0, WeaponTris = 0, Invalid = 0;
                    for (auto Part : {LeadBoot, RearBoot, LeadShin, RearShin, Legs, Headgear, Body, OffHand,
                                      RightGlove, LeftGlove, Arm, Shoulder, GuardShoulder, Vambrace, Scarf, Sword})
                    {
                        for (int32 S = 0; S < Part->GetNumSections(); ++S)
                            if (const auto *Section = Part->GetProcMeshSection(S))
                            {
                                const int32 Count = Section->ProcIndexBuffer.Num() / 3;
                                Tris += Count;
                                if (Part == Sword)
                                    WeaponTris += Count;
                                if (Part == RightGlove || Part == LeftGlove)
                                    Invalid += InvalidHandEdges(*Section);
                                for (const auto &Vertex : Section->ProcVertexBuffer)
                                    if (Vertex.Position.ContainsNaN() || Vertex.Normal.ContainsNaN())
                                        ++Invalid;
                            }
                    }
                    UE_LOG(LogTemp, Display, TEXT("Quest fitting %s %d triangles %d weapon %d invalid"),
                           *Shot, Tris, WeaponTris, Invalid);
                }
                const double A = FMath::DegreesToRadians(Angle);
                const FVector CameraEye = Centre + FVector(-cos(A) * Range, sin(A) * Range, Raise);
                RoadCamera->SetActorLocationAndRotation(CameraEye, (Centre - CameraEye).Rotation());
                RoadCamera->GetCameraComponent()->PostProcessSettings.DepthOfFieldFocalDistance =
                    FVector::Distance(Centre, CameraEye) - FocusOffset;
                BeastRig->SetVisibility(false);
                Sparks->SetVisibility(false, true);
                Sheen->SetVisibility(false);
                CounterSparks->SetVisibility(false, true);
            }
#endif
        }
        if (ReviewFrame % Hold == FMath::Max(1, Hold - 4))
        {
            bool IncludeSlate = false;
#if !UE_BUILD_SHIPPING
            if (const auto *Keys = Cast<UQuestViewport>(GetWorld()->GetGameViewport()))
                IncludeSlate = Keys->HasSliders();
#endif
            FScreenshotRequest::RequestScreenshot(
                TEXT("Melee-") + FPaths::MakeValidFileName(Shot) + TEXT(".png"),
                IncludeSlate, false, false, FIntRect(), true);
        }
        ReviewFrame++;
        return;
    }
    FPlatformMisc::RequestExit(false);
}

void AMeadowHUD::FinishLiveStep(int OldLevel)
{
    ReceiveStep(OldLevel);
    const double Interval = Run.Number(TEXT("tickMs")) * .001;
    const double Due = LastStep + Interval;
    // Carry ordinary sub-frame jitter. Reset after a long task or system
    // suspension, just as Quest resets its clock after a blocking search.
    // Never run a second simulation step to pay back missing frames.
    LastStep = Run.Flag(TEXT("resumed")) || Run.CompletedAt >= Due + Interval
                   ? Run.CompletedAt
                   : Due;
#if !UE_BUILD_SHIPPING
    if (ProbeMode == TEXT("Cadence") && ProbeStep)
        ++ProbeCount;
#endif
}

void AMeadowHUD::Tick(float Dt)
{
    Super::Tick(Dt);
    if (!Ready)
    {
        // Nobody watches these runs. Waiting here would last until their timeout.
        bool Unattended = Reviewing || FParse::Param(FCommandLine::Get(), TEXT("QuestCheck"));
#if !UE_BUILD_SHIPPING
        Unattended |= !ProbeMode.IsEmpty();
#endif
        if (Unattended)
            FPlatformMisc::RequestExit(false);
#if !WITH_EDITOR
        else if (!IsEngineExitRequested())
            QuestStandalone::Refuse(Run.Failure());
#endif
        return;
    }
    if (Reviewing)
    {
        Review();
        return;
    }
#if !UE_BUILD_SHIPPING
    if (!ProbeMode.IsEmpty())
        Probe();
#endif
    const bool Smoke = FParse::Param(FCommandLine::Get(), TEXT("QuestCheck"));
    if (Smoke)
    {
#if WITH_EDITOR
        if (!AdvanceSmoke())
            return;
#endif
        ++ReviewFrame;
        if (ReviewFrame == 115)
        {
            UE_LOG(LogTemp, Display, TEXT("Quest live session reached %s at level %d"),
                   *Run.Text(TEXT("place")), Run.Number(TEXT("level")));
#if !UE_BUILD_SHIPPING
            Cape.Report();
#endif
            FPlatformMisc::RequestExit(false);
            return;
        }
    }
#if QUEST_DEBUG_MENU
    // Saving a picture takes longer than the time between two of them.
    if (Film && Cinema::Direction().Rate > 0)
        Dt = 1.f / Cinema::Direction().Rate;
#endif
    Clock += Dt;
    if (FilmPaused)
        FilmStood += Dt;
    HitTime += Dt * SwingRate;
    HurtTime += Dt;
    SpawnTime += Dt;
    // The name of a new land has the sky to itself.
    if (NoticeTime >= 4. || !NamesLand())
        NoticeTime += Dt;

    auto *Viewport = Cast<UQuestViewport>(GetWorld()->GetGameViewport());
    if (Viewport)
        UseMenu(*Viewport);
    // The terminal cannot poll input while its opponent computes a move.
    // Keep genuine presses ordered in the viewport until the reply arrives.
    if (Run.Waiting())
    {
        const int OldLevel = Run.Number(TEXT("level"));
        const auto Status = Run.Collect(false);
        if (Status == FQuestSession::EResult::Failed)
        {
            Ready = false;
            return;
        }
        if (Status == FQuestSession::EResult::Thinking)
        {
            Pose();
            return;
        }
        FinishLiveStep(OldLevel);
        // Publish the opponent's reply before replaying buffered controls.
        // Cheap thinking-delay ticks can continue without losing a draw.
        bool StillThinking = false;
        Run.Frame->TryGetBoolField(TEXT("opponentThinking"), StillThinking);
        if (!StillThinking || Run.Flag(TEXT("resumed")))
        {
            Pose();
            return;
        }
    }
#if !WITH_EDITOR
    static const bool Packaged = FParse::Param(FCommandLine::Get(), TEXT("QuestPackageCheck"));
    if (Packaged && Viewport)
        CheckPackage(*Viewport);
#endif
    TickFilm(Dt);
    HoldNews();
    TArray<FString> Pending;
    if (Viewport)
    {
#if WITH_EDITOR
        // Check the rendered state after each press, including a held key.
        // A correct HUD command can still run an engine exec binding.
        if (Smoke && ReviewFrame >= 48 && ReviewFrame <= 52)
        {
            const int Presses = ReviewFrame - 48;
            const bool Lit = Viewport->GetEngineShowFlags()->Lighting;
            if (HiddenUI != (Presses % 2 != 0) || Viewport->ViewModeIndex != VMI_Lit || !Lit)
                UE_LOG(LogTemp, Error, TEXT("Quest after %d F2 presses: hidden=%d view=%d lighting=%d"),
                       Presses, int(HiddenUI), Viewport->ViewModeIndex, int(Lit));
            if (Presses < 4)
                Viewport->TryKey(EKeys::F2, 0, true);
        }
        if (Smoke && ReviewFrame == 49)
        {
            // With the HUD hidden, the near edge must clear both bottom corners.
            using Grid = Meadow::Country::FishingGrid;
            int32 Width, Height;
            PlayerOwner->GetViewportSize(Width, Height);
            for (int J : {0, Grid::Rows / 2, Grid::Rows - 1})
            {
                FVector2D Pixel = FVector2D::ZeroVector;
                if (!PlayerOwner->ProjectWorldLocationToScreen(Grid::Point(0, J), Pixel) ||
                    Pixel.Y < Height || (J == 0 && Pixel.X > 0) || (J == Grid::Rows - 1 && Pixel.X < Width))
                    UE_LOG(LogTemp, Error, TEXT("Quest water edge at %.1f, %.1f leaves a gap in %d x %d"),
                           Pixel.X, Pixel.Y, Width, Height);
            }
        }
        if (Smoke && ReviewFrame == 52)
        {
            for (FKey Key : {EKeys::F1, EKeys::F2, EKeys::F3, EKeys::F4, EKeys::F5, EKeys::F9, EKeys::Semicolon})
                if (!PlayerOwner->PlayerInput || !PlayerOwner->PlayerInput->GetBind(Key).IsEmpty())
                    UE_LOG(LogTemp, Error, TEXT("Quest %s still runs an engine command"), *Key.ToString());
        }
#endif
        if (Smoke && ReviewFrame == 60)
        {
            // Drive the viewport, including the paired OS character event.
            Viewport->TryKey(EKeys::A, 'a', true);
            if (Viewport->Commands.Num() != 1 || Viewport->Commands.Last() != TEXT("Text:a"))
                UE_LOG(LogTemp, Error, TEXT("Quest key repeat escaped into commands"));
        }
        if (Smoke && ReviewFrame == 103)
            Viewport->TryKey(EKeys::Escape, 0, true);
        Viewport->Drain(Pending);
    }
    // Quest samples the action-game mode before draining queued input.
    const bool WasRealtime = Run.Flag(TEXT("realtime"));
    // A key through a scene change always takes effect on the new screen.
    if (!Pending.IsEmpty())
    {
        PassageAt = -10;
        GuardianHurry = Clock;
    }
    bool Resumed = false;
    auto CheckWake = [&]() {
        if (!Run.Flag(TEXT("resumed")) && !DeepWoke)
            return;
        DeepWoke = false;
        LastStep = FPlatformTime::Seconds();
        // Only selecting a character starts a new real-time clock. A
        // suspension resets the regular tick, as in the terminal loop.
        if (!WasRealtime)
            LastRealtime = LastStep;
        Resumed = true;
    };
    for (FString &KeyName : Pending)
    {
        if (TakeKey(KeyName))
        {
            if (DeepWoke)
                CheckWake();
            continue;
        }
        const bool Panel = Run.Object(TEXT("panel")).IsValid();
        if (KeyName.Equals(TEXT("Text:f"), ESearchCase::IgnoreCase) && CanWatchDeparture())
        {
            OpenFilm(TEXT("Departure"), true);
            // Never forward a key queued beside this one to a menu.
            Viewport->Discard();
            break;
        }
        if (TakeReel(KeyName))
            continue;
        if (KeyName == TEXT("F2") && !Panel)
        {
            HiddenUI = !HiddenUI;
            Sheet = false;
            continue;
        }
        if (KeyName.StartsWith(TEXT("JourneyNote:")))
        {
            if (Sheet && !Panel && SheetPage == 2)
                JourneyNote = FCString::Atoi(*KeyName + 12);
            continue;
        }
        if (Sheet && !Panel && SheetPage == 2 && (KeyName == TEXT("Up") || KeyName == TEXT("Down")))
        {
            JourneyNote += KeyName == TEXT("Up") ? -1 : 1;
            continue;
        }
        if (Sheet && !Panel && (KeyName == TEXT("Left") || KeyName == TEXT("Right")))
        {
            const auto Journal = Run.Object(TEXT("journal"));
            const int Pages = Journal && Journal->HasTypedField<EJson::Object>(TEXT("deep")) ? 5 : 4;
            SheetPage = (SheetPage + (KeyName == TEXT("Left") ? Pages - 1 : 1)) % Pages;
            continue;
        }
        if (!Panel && KeyName.Equals(TEXT("Text:j"), ESearchCase::IgnoreCase))
        {
            Sheet = !Sheet || SheetPage != 2;
            SheetPage = 2;
            JourneyNote = 0;
            HiddenUI = false;
            continue;
        }
        if (!Panel && KeyName.Equals(TEXT("Text:c"), ESearchCase::IgnoreCase))
        {
            Sheet = !Sheet || SheetPage != 0;
            SheetPage = 0;
            HiddenUI = false;
            continue;
        }
        if (KeyName == TEXT("Escape") && (Sheet || HiddenUI))
        {
            Sheet = HiddenUI = false;
            continue;
        }
        // The player must be on the import row. Pass only an explicitly
        // selected path to the save reader, never a command or a writable path.
        const bool File = WITH_EDITOR && KeyName.Equals(TEXT("Text:f"), ESearchCase::IgnoreCase);
        if (Panel && (File || KeyName.Equals(TEXT("Text:o"), ESearchCase::IgnoreCase)))
        {
            const Trials::View *AccountView = nullptr;
            if (Run.Object(TEXT("panel"))->TryGetObjectField(TEXT("accounts"), AccountView) &&
                (*AccountView)->GetBoolField(TEXT("import")) && !(*AccountView)->GetBoolField(TEXT("confirm")))
            {
                if (FApp::IsUnattended()) continue;
                FString Start = (*AccountView)->GetStringField(TEXT("source"));
                if (!IFileManager::Get().DirectoryExists(*Start)) Start = FPaths::GetPath(Start);
                FString Picked;
#if WITH_EDITOR
                IDesktopPlatform *Browser = FDesktopPlatformModule::Get();
                if (File && Browser)
                {
                    TArray<FString> Files;
                    if (Browser->OpenFileDialog(nullptr, TEXT("Choose a Quest character"), Start, TEXT(""),
                                                TEXT("Quest save (*.json)|*.json"), 0, Files) && !Files.IsEmpty())
                        Picked = Files[0];
                }
#endif
                if (!File)
                    QuestStandalone::ChooseFolder(TEXT("Choose the folder with your Quest saves"), Start, Picked);
                if (!Picked.IsEmpty()) Ready = Run.Send(TEXT("QuestImport:") + FPaths::ConvertRelativePathToFull(Picked));
                if (!Ready) return;
                // Closing the chooser cannot confirm an import on the same frame.
                break;
            }
        }
        Ready = Run.Send(KeyName);
        if (!Ready)
            return;
        CheckWake();
        if (Run.Flag(TEXT("quit")))
        {
            PlayerOwner->ConsoleCommand(TEXT("quit"));
            return;
        }
        if (Run.Object(TEXT("panel")))
            Sheet = HiddenUI = false;
    }
    RunErrands();
    if (!Ready)
        return;
    if (DeepWoke)
        CheckWake();
    const double Current = FPlatformTime::Seconds();
    const uint64 Elapsed = static_cast<uint64>(FMath::Max(0., Current - LastRealtime) * 1000.);
    const bool Physics = WasRealtime && Elapsed >= uint64(Run.Number(TEXT("frameMs")));
    if (!Pending.IsEmpty() || Physics)
    {
        // A null key closes the entire poll in Rust. The terminal samples
        // live mode before draining inputs and leaves its clock untouched
        // between action games, including buffered accept/start presses.
        Ready = Run.Send(TEXT(""), Physics ? Elapsed : 0);
        if (!Ready)
            return;
        if (Physics)
            LastRealtime = Current;
        CheckWake();
    }
    // Exactly one regular tick per interval, including during challenges.
    // Don't burst through simulated turns after sleeping or AI work.
    if (!Resumed && (FPlatformTime::Seconds() - LastStep) * 1000. >= Run.Number(TEXT("tickMs")))
    {
        const int OldLevel = Run.Number(TEXT("level"));
        bool Opponent = false;
        Run.Frame->TryGetBoolField(TEXT("opponentThinking"), Opponent);
        Run.BeginStep();
        if (!Opponent)
        {
            Ready = Run.Collect(true) == FQuestSession::EResult::Ready;
            if (!Ready)
                return;
            FinishLiveStep(OldLevel);
        }
    }
    if (Ready)
    {
        Herald();
        if (Run.Object(TEXT("panel")))
            Sheet = HiddenUI = false;
        Pose();
    }
}

void AMeadowHUD::EndPlay(const EEndPlayReason::Type Reason)
{
#if WITH_EDITOR
    if (CaptureHandle.IsValid())
        UGameViewportClient::OnScreenshotCaptured().Remove(CaptureHandle);
    FinishStill();
#endif
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("QuestCloak")))
        Cape.Report();
#endif
    if (Film)
        StrikeFilm();
    if (FilmsLeft.IsValid())
        FilmsLeft.Wait();
    if (FilmCamera)
        FilmCamera->Destroy();
    if (auto *Audio = GetWorld()->GetSubsystem<UQuestGameplayAudio>())
        Audio->Silence();
    EquipmentIcons.Reset();
    EncounterRequest.Reset();
    GuardianRequest.Reset();
    StormRequest.Reset();
    DeepStage.Reset();
    Run.Close();
    if (FlightCamera)
        FlightCamera->Destroy();
    if (ShrineCamera)
        ShrineCamera->Destroy();
    if (HomeCamera)
        HomeCamera->Destroy();
    if (ForgeCamera)
        ForgeCamera->Destroy();
    if (GaleCamera)
        GaleCamera->Destroy();
    if (DeepCamera)
        DeepCamera->Destroy();
    if (RoadCamera)
        RoadCamera->Destroy();
    if (Stage)
        Stage->Destroy();
    Super::EndPlay(Reason);
}

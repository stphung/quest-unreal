#include "Meadow.h"
#include "MeadowMesh.h"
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
#include "Engine/Font.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UnrealClient.h"
#include "Components/SkyLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Serialization/JsonSerializer.h"
#include "Standalone.h"
#if WITH_EDITOR
#include "DesktopPlatformModule.h"
#include "IDesktopPlatform.h"
#endif

namespace
{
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

// Solve the hand targets in world space. The elbow pole is below and outside
// the ribcage. Compute the rotations from the actual imported reference bones,
// sharing them with the armor so a sleeve and a bracer cannot drift apart.
FVector PlaceArm(UPoseableMeshComponent *Rig, bool Right, FVector Target, FQuat Wrist,
                 UProceduralMeshComponent *Pad, UProceduralMeshComponent *Cuff,
                 UProceduralMeshComponent *Glove, const FQuat &Chest, double Burden,
                 double ElbowOut, FVector ShoulderSlide, double ForearmRoll)
{
    const FName Upper = Right ? TEXT("SwordArm") : TEXT("GuardArm");
    const FName Lower = Right ? TEXT("Forearm") : TEXT("GuardForearm");
    const FName Palm = Right ? TEXT("Grip") : TEXT("GuardGrip");
    const auto Space = EBoneSpaces::WorldSpace;
    auto A = Rig->GetBoneTransformByName(Upper, Space);
    auto B = Rig->GetBoneTransformByName(Lower, Space);
    auto C = Rig->GetBoneTransformByName(Palm, Space);
    const FVector U = B.GetLocation() - A.GetLocation(), V = C.GetLocation() - B.GetLocation();
    // The shoulder blade glides up and forward as the weapon comes
    // overhead. This keeps the crossguard above the brow with bent elbows.
    const double Raise = FMath::SmoothStep(-12., 43., Target.Z - A.GetLocation().Z);
    const FVector Socket = A.GetLocation();
    A.AddToTranslation(FVector(0, 9, 10) * Raise + ShoulderSlide);
    const double L1 = U.Size(), L2 = V.Size();
    // The shoulder blade protracts under load, keeping the elbow loose
    // as the other hand finds the handle. Leave weapon poses untouched.
    if (Burden > 0.)
    {
        const FVector ToGrip = Target - A.GetLocation();
        const double Stretch = FMath::SmoothStep(L1 + L2 - 13., L1 + L2 + 3., ToGrip.Size());
        A.AddToTranslation(ToGrip.GetSafeNormal() * (9. * Burden * Stretch));
    }
    // Roll the clavicle into the reach and preserve the world-space bind
    // basis for hard sleeves. A little scapular glide at full extension
    // keeps the fist on the shaft without hyperextending the elbow.
    const FName Collar = Right ? TEXT("ClavicleR") : TEXT("ClavicleL");
    if (Rig->GetBoneIndex(Collar) != INDEX_NONE)
    {
        const FVector ToGrip = Target - A.GetLocation();
        const double Extra = FMath::Clamp(ToGrip.Size() - (L1 + L2 - 2.), 0., 10.);
        A.AddToTranslation(ToGrip.GetSafeNormal() * Extra);
        auto Clavicle = Rig->GetBoneTransformByName(Collar, Space);
        const FVector Root = Clavicle.GetLocation();
        Clavicle.SetRotation(FQuat::FindBetweenVectors(Socket - Root, A.GetLocation() - Root) *
                             Clavicle.GetRotation());
        Rig->SetBoneTransformByName(Collar, Clavicle, Space);
    }
    const FVector Delta = Target - A.GetLocation();
    const FVector Axis = Delta.GetSafeNormal();
    const double D = FMath::Clamp(Delta.Size(), FMath::Abs(L1 - L2) + 1., L1 + L2 - 1.6);
    const double Along = (L1 * L1 - L2 * L2 + D * D) / (2 * D);
    const double Out = sqrt(FMath::Max(0., L1 * L1 - Along * Along));
    const FVector Pole(Right ? -.84 - .71 * ElbowOut : .84 + .73 * ElbowOut,
                       -.73 - .22 * Raise, -1. + .31 * Raise);
    const FVector BendDir = FVector::VectorPlaneProject(Pole, Axis).GetSafeNormal();
    const FVector Joint = A.GetLocation() + Axis * Along + BendDir * Out;
    const FVector Hand = A.GetLocation() + Axis * D;
    const FQuat UpperTurn = FQuat::FindBetweenVectors(U, Joint - A.GetLocation());
    const FQuat LowerTurn = FQuat::FindBetweenVectors(V, Hand - Joint);
    A.SetRotation(UpperTurn * A.GetRotation());
    B.SetRotation(LowerTurn * B.GetRotation());
    B.SetLocation(Joint);
    C.SetRotation(Wrist * Chest.Inverse() * C.GetRotation());
    C.SetLocation(Hand);
    Rig->SetBoneTransformByName(Upper, A, Space);
    Rig->SetBoneTransformByName(Lower, B, Space);
    Rig->SetBoneTransformByName(Palm, C, Space);
    const FName TwistBone = Right ? TEXT("ForearmTwistR") : TEXT("ForearmTwistL");
    const FQuat Roll((Hand - Joint).GetSafeNormal(), FMath::DegreesToRadians(ForearmRoll));
    if (Rig->GetBoneIndex(TwistBone) != INDEX_NONE)
    {
        auto Radius = Rig->GetBoneTransformByName(TwistBone, Space);
        Radius.SetRotation(Roll * Radius.GetRotation());
        Rig->SetBoneTransformByName(TwistBone, Radius, Space);
    }
    if (Pad)
        Pad->SetWorldLocationAndRotation(A.GetLocation(), UpperTurn * Chest);
    Cuff->SetWorldLocationAndRotation(Joint, Roll * LowerTurn * Chest);
    Glove->SetWorldLocationAndRotation(Hand, Wrist);
    return Hand;
}

} // namespace

bool AMeadowHUD::BoardCoversWorld() const
{
    if (DepartureVisible || PreviewDeparture)
        return true;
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
    DefaultPawnClass = nullptr;
}

UProceduralMeshComponent *AMeadowHUD::MakePart(bool Shadow)
{
    auto *Part = NewObject<UProceduralMeshComponent>(Stage);
    Part->SetCastShadow(Shadow);
    Part->SetCastContactShadow(Shadow);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->RegisterComponent();
    return Part;
}

UPoseableMeshComponent *AMeadowHUD::MakeRig()
{
    auto *Rig = NewObject<UPoseableMeshComponent>(Stage);
    Rig->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Rig->SetLightingChannels(true, true, false);
    Rig->SetCastShadow(true);
    Rig->SetCastContactShadow(true);
    Rig->RegisterComponent();
    return Rig;
}

void AMeadowHUD::BeginPlay()
{
    Super::BeginPlay();
    QuestPreferences::Start();
#if !UE_BUILD_SHIPPING
    // Previewing the film directly never opens an account or the Rust library.
    if (FParse::Param(FCommandLine::Get(), TEXT("QuestDeparture")))
    {
        if (!StartProbe())
            return;
        PreviewDeparture = true;
        OpenDeparture();
        return;
    }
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
    Stage = World->SpawnActor<AActor>();
    Mono = LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/DroidSansMono.DroidSansMono"));
    Typeface = LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/Roboto.Roboto"));
    auto *Camera = World->SpawnActor<ACameraActor>(FVector(-1550, 0, 365), FRotator(-9.0, 0, 0));
    RoadCamera = Camera;
    auto *Lens = Camera->GetCameraComponent();
    Lens->SetFieldOfView(38);
    Lens->bConstrainAspectRatio = true;
    Lens->SetAspectRatio(16.f / 9);
    auto &Settings = Lens->PostProcessSettings;
    Settings.bOverride_AutoExposureMethod = true;
    Settings.AutoExposureMethod = AEM_Manual;
    Settings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    Settings.AutoExposureApplyPhysicalCameraExposure = false;
    Settings.bOverride_AutoExposureBias = true;
    Settings.AutoExposureBias = 0;
    Settings.bOverride_VignetteIntensity = true;
    Settings.VignetteIntensity = .28;
    Settings.bOverride_DepthOfFieldEnabled = true;
    Settings.DepthOfFieldEnabled = true;
    Settings.bOverride_DepthOfFieldFocalDistance = true;
    Settings.DepthOfFieldFocalDistance = 1576;
    Settings.bOverride_DepthOfFieldFstop = true;
    Settings.DepthOfFieldFstop = 3.85;
    Settings.bOverride_DepthOfFieldSensorWidth = true;
    Settings.DepthOfFieldSensorWidth = 85;
    Settings.bOverride_ColorSaturation = true;
    Settings.ColorSaturation = FVector4(1, 1, 1, .98);
    Settings.bOverride_ColorContrast = true;
    Settings.ColorContrast = FVector4(1, 1, 1, 1.014);
    Settings.bOverride_AmbientOcclusionIntensity = true;
    Settings.AmbientOcclusionIntensity = .94f;
    Settings.bOverride_AmbientOcclusionRadius = true;
    Settings.AmbientOcclusionRadius = 68.f;
    Settings.bOverride_BloomIntensity = true;
    Settings.BloomIntensity = .161;
    // How much of its own colour a surface passes on.
    Settings.bOverride_LumenDiffuseColorBoost = true;
    Settings.LumenDiffuseColorBoost = 2;
    PlayerOwner->bAutoManageActiveCameraTarget = false;
    PlayerOwner->SetViewTarget(Camera);

    auto Light = [&](FRotator Angle, float Lux, FLinearColor Tint, bool Shadow, bool FiguresOnly = false) {
        auto *Sun = NewObject<UDirectionalLightComponent>(Stage);
        Sun->SetMobility(EComponentMobility::Movable);
        Sun->SetWorldRotation(Angle);
        Sun->SetIntensity(Lux);
        Sun->SetLightColor(Tint);
        Sun->SetCastShadows(Shadow);
        Sun->SetLightSourceAngle(1.68);
        Sun->SetShadowBias(.245);
        Sun->SetShadowSlopeBias(.38);
        Sun->ContactShadowLengthInWS = true;
        Sun->ContactShadowLength = Shadow ? 12 : 0;
        if (FiguresOnly)
            Sun->SetLightingChannels(false, true, false);
        Sun->SetDynamicShadowDistanceMovableLight(4900);
        Sun->SetDynamicShadowCascades(3);
        Sun->RegisterComponent();
        return Sun;
    };
    KeyLight = Light(FRotator(-31, -143, 0), 6.6, {1, .84, .61}, true);
    FillLight = Light(FRotator(-45, 24, 0), 1.58, {.52, .73, 1}, false);
    if (auto *SkyPattern = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/M_Boughs.M_Boughs")))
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
    FaceLight = Light(FRotator(-24, -39, 0), 2.02, {.81, .87, 1}, false, true);
    FaceLight->SetSpecularScale(.39f);
    RimLight = Light(FRotator(-7, 148, 0), 3.3, {1, .75, .49}, false, true);
    RimLight->SetSpecularScale(.43f);
    KeyLight->SetSpecularScale(.8f);
    BounceLight = Light(FRotator(39, 11, 0), .72, {1, .7, .43}, false, true);
    BounceLight->SetSpecularScale(0.f);
    FillLight->SetSpecularScale(.36f);
    Impact = NewObject<UPointLightComponent>(Stage);
    Impact->SetMobility(EComponentMobility::Movable);
    Impact->SetCastShadows(true);
    Impact->SetIntensity(0);
    Impact->SetAttenuationRadius(250);
    Impact->SetSourceRadius(8);
    Impact->SetLightColor({1, .35, .08});
    Impact->RegisterComponent();
    auto *Fog = World->SpawnActor<AExponentialHeightFog>()->GetComponent();
    AirVeil = Fog;
    Fog->SetMobility(EComponentMobility::Movable);
    Fog->SetFogDensity(.162);
    Fog->SetFogHeightFalloff(.52);
    Fog->SetStartDistance(1690);
    Fog->SetFogMaxOpacity(.47);
    Fog->SetFogCutoffDistance(0);
    Fog->SetFogInscatteringColor({.28, .52, .89});

    Surface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/M_Meadow.M_Meadow"));
    auto *Verge = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/M_Verge.M_Verge"));
    LandscapeSurface = UMaterialInstanceDynamic::Create(Verge, this);
    Gate = MakePart();
    Meadow::Mesh Bars(false);
    Meadow::Portcullis(Bars);
    Bars.Apply(Gate, Surface);
    GroundPart = MakePart();
    VistaPart = MakePart(false);
    MistPart = MakePart(false);
    LinePart = MakePart(false);
    CatchPart = MakePart(false);
    CatchPart->SetVisibility(false);
    RodPart = MakePart();
    Haze = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/M_Haze.M_Haze"));
    Meadow::Mesh Pole;
    Meadow::Rod(Pole);
    Pole.Apply(RodPart, Surface);
    ContactShade = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/M_Contact.M_Contact"));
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
    Motes = MakePart(false);
    Sky = NewObject<USkyLightComponent>(Stage);
    Sky->SetMobility(EComponentMobility::Movable);
    Sky->SkyDistanceThreshold = 1250;
    Sky->SetIntensity(.70);
    Sky->SetLowerHemisphereColor({.12, .083, .047});
    Sky->RegisterComponent();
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
    FallenRig = MakeRig();
    FallenShade = MakePart(false);
    Embers = MakePart(false);
    auto *Burn = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/M_Defeat.M_Defeat"));
    // A live beast wears the same material as its final frame. The cut
    // plane starts below its feet and rises only once the impact lands.
    Ashes = UMaterialInstanceDynamic::Create(Burn, this);
    EnemySkin = UMaterialInstanceDynamic::Create(Burn, this);
    Meadow::Mesh Cinders(false);
    FRandomStream Scatter(762);
    for (int I = 0; I < 74; I++)
    {
        FVector P(Scatter.FRandRange(-41, 41), Scatter.FRandRange(-92, 92), Scatter.FRandRange(-47, 38));
        Cinders.Oval(P, FVector(1, 1, 1.64) * Scatter.FRandRange(.5, 2.15),
                     Meadow::Finish(I % 3 ? 0xff9817 : 0xffea72, .93, 0, 3.4), 6);
    }
    Cinders.Apply(Embers, Surface);
    HeroRig = MakeRig();
    BeastRig = MakeRig();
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
        auto *Sculpted = LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/Figures/%s.%s"), Name, Name));
        for (const TCHAR *Bone : {TEXT("Pelvis"), TEXT("Chest"), TEXT("Neck"), TEXT("Blink"), TEXT("GuardGrip")})
            if (!Sculpted || Sculpted->GetRefSkeleton().FindBoneIndex(Bone) == INDEX_NONE)
            {
                UE_LOG(LogTemp, Error, TEXT("Missing %s mesh or rig. Check Content/Figures."), Name);
                return;
            }
        HeroMeshes.Add(Sculpted);
    }
    Sparks = MakePart(false);
    CounterSparks = MakePart(false);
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
            // Use the player's F2 view without suppressing the scene fade.
            HiddenUI = FParse::Param(FCommandLine::Get(), TEXT("QuestClean"));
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
    const Trials::View *Roster = nullptr;
    const auto Overlay = Run.Object(TEXT("panel"));
    FString Figure;
    Run.Frame->TryGetStringField(TEXT("figure"), Figure);
    if (Overlay && Overlay->TryGetObjectField(TEXT("lobby"), Roster))
    {
        const auto &Heroes = (*Roster)->GetArrayField(TEXT("heroes"));
        const int Cursor = (*Roster)->GetIntegerField(TEXT("cursor"));
        const Trials::List *Preview = nullptr;
        const bool Creating = (*Roster)->GetStringField(TEXT("page")) == TEXT("create");
        const bool Chosen = !Creating && Heroes.IsValidIndex(Cursor) &&
                            Heroes[Cursor]->AsObject()->TryGetArrayField(TEXT("equipment"), Preview);
        Loadout = Chosen ? Preview : &Empty;
        // The name page shows the figure as it is being chosen.
        if (Creating)
            (*Roster)->TryGetStringField(TEXT("figure"), Figure);
        else if (Chosen)
            Heroes[Cursor]->AsObject()->TryGetStringField(TEXT("figure"), Figure);
    }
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

// Every part of the hero that is not the skin.
TArray<TObjectPtr<UProceduralMeshComponent> *> AMeadowHUD::Suit()
{
    return {&Legs, &LeadBoot, &RearBoot, &LeadShin, &RearShin, &Body, &Headgear, &Shoulder, &GuardShoulder, &Arm, &OffHand,
            &Vambrace, &LeftGlove, &RightGlove, &Sword, &Scarf, &LeadContact, &RearContact, &FootShade};
}

void AMeadowHUD::ChangePlaces()
{
    const auto Mine = Suit();
    for (int I = 0; I < Mine.Num(); ++I)
    {
        UProceduralMeshComponent *Other = Image->Parts[I];
        Image->Parts[I] = *Mine[I];
        *Mine[I] = Other;
    }
    UPoseableMeshComponent *Other = Image->Rig;
    Image->Rig = HeroRig;
    HeroRig = Other;
    UMaterialInterface *Coat = Image->Coat;
    Image->Coat = Surface;
    Surface = Coat;
    Swap(Image->Clothes, Appearance);
    Swap(Image->Cape, Cape);
    Swap(Image->Soles, SoleOpacity);
}

// The image goes first, so that all of the hero is in its place afterwards.
void AMeadowHUD::PoseImage()
{
    const bool Seen = Imaged.IsSet();
    ChangePlaces();
    HeroRig->SetVisibility(Seen);
    for (auto *Part : Suit())
        (*Part)->SetVisibility(Seen);
    if (Seen)
    {
        const TOptional<Cinema::Actor> Hero = Staged;
        const Cinema::Actor Now = *Imaged;
        Staged = Now;
        const FVector Ahead = FRotator(0, Now.Heading, 0).Vector(), Side(-Ahead.Y, Ahead.X, 0);
        auto Over = [&](FVector &P, const FVector &From) { P -= Side * (2. * ((P - From) | Side)); };
        // Pose it as if it were right-handed. What it touches is turned over first.
        for (FVector *P : {&Staged->Palm, &Staged->Hilt, &Staged->LeftFoot.At, &Staged->RightFoot.At})
            Over(*P, Now.Feet);
        Over(Staged->Gust, FVector::ZeroVector);
        for (auto *Part : Suit())
            (*Part)->SetWorldScale3D(FVector::OneVector);
        Stand(true);
        auto TurnOver = [&](USceneComponent *Part) {
            FTransform At = Part->GetComponentTransform();
            FVector Place = At.GetLocation(), X = At.GetUnitAxis(EAxis::X), Y = At.GetUnitAxis(EAxis::Y), Z = At.GetUnitAxis(EAxis::Z);
            Over(Place, Now.Feet);
            for (FVector *Axis : {&X, &Y, &Z})
            {
                Over(*Axis, FVector::ZeroVector);
                if (Now.Below)
                    *Axis = Axis->RotateAngleAxis(180., Ahead);
            }
            if (Now.Below)
                Place = Now.Feet + (Place - Now.Feet).RotateAngleAxis(180., Ahead);
            const FVector Size = At.GetScale3D();
            Part->SetWorldTransform(FTransform(FMatrix(X, Y, -Z, FVector::ZeroVector).ToQuat(), Place, FVector(Size.X, Size.Y, -FMath::Abs(Size.Z))));
        };
        TurnOver(HeroRig);
        for (auto *Part : Suit())
            TurnOver(*Part);
        for (auto &Part : {LeadContact, RearContact, FootShade})
            Part->SetVisibility(Now.Shaded && !Now.Below);
        Staged = Hero;
    }
    ChangePlaces();
}

void AMeadowHUD::Dress()
{
    if (!KeepsClothes())
        Wear(Loadout());
}

void AMeadowHUD::Wear(const Meadow::Outfit &Gear)
{
    if (Appearance.IsSet() && Appearance.GetValue() == Gear)
        return;
    if (!Appearance || Appearance->Body != Gear.Body)
    {
        HeroRig->SetSkinnedAssetAndUpdate(HeroMeshes[int(Gear.Body)]);
        for (int32 Slot = 0; Slot < HeroRig->GetNumMaterials(); ++Slot)
            HeroRig->SetMaterial(Slot, Surface);
    }
    if (!Appearance || !(Appearance->Weapon == Gear.Weapon))
        EdgeHistory.Reset();
    Meadow::Traveler ModelParts(Gear);
    ModelParts.LeadShin.Apply(LeadShin, Surface);
    ModelParts.RearShin.Apply(RearShin, Surface);
    ModelParts.LeadBoot.Apply(LeadBoot, Surface);
    ModelParts.RearBoot.Apply(RearBoot, Surface);
    ModelParts.Legs.Apply(Legs, Surface);
    ModelParts.Headgear.Apply(Headgear, Surface);
    ModelParts.Chest.Apply(Body, Surface);
    ModelParts.OffHand.Apply(OffHand, Surface);
    ModelParts.RightGlove.Apply(RightGlove, Surface);
    ModelParts.LeftGlove.Apply(LeftGlove, Surface);
    ModelParts.Arm.Apply(Arm, Surface);
    ModelParts.Shoulder.Apply(Shoulder, Surface);
    ModelParts.Shoulder.Apply(GuardShoulder, Surface);
    ModelParts.Vambrace.Apply(Vambrace, Surface);
    ModelParts.Cape.Apply(Scarf, Surface);
    Cape.Tailor(Gear, Scarf, Body, Legs);
    ModelParts.Weapon.Apply(Sword, Surface);
    Appearance = Gear;
}

// Rigging, grip constraints and cloth are solved about the same standing
// mark. Carry all of them, down to each contact shadow, along the route.
// The pole stays on its fork. It may be picked up only after planting.
void AMeadowHUD::WalkRig()
{
    const bool Acting = Staged.IsSet();
    const FVector Pivot(0, -131, -3);
    const FVector Travelled = Acting ? Staged->Feet - Pivot : InAisle() ? AislePosition() - Pivot : WalkPath.Offset(Travel);
    // Open the silhouette toward the player while choosing an adventurer.
    // The transition back to the road is covered by the roster fade.
    const double Heading = AtRoster ? 26. : WalkPath.Angle(Travel);
    const auto Facing = Acting ? FRotator(0, Staged->Heading - 90., 0).Quaternion() : InAisle() ? FQuat::Identity : FRotator(0, Heading, 0).Quaternion();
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
    for (auto Part : {Legs, LeadBoot, RearBoot, LeadShin, RearShin, Body, Headgear, Shoulder, GuardShoulder, Arm, OffHand,
                      Vambrace, LeftGlove, RightGlove, Sword, LeadContact, RearContact})
        Place(Part);
}

// Solve both legs on the stationary road. Use the same transformed knee
// and ankle for the skeleton, rigid greaves and planted soles.
void AMeadowHUD::Footfalls(double Phase, double Walk, const FQuat &Hips, const Rowan::Weight &Action)
{
    const auto Space = EBoneSpaces::WorldSpace;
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
        const FVector U = Hips.UnrotateVector(B.GetLocation() - Origin);
        const FVector V = Hips.UnrotateVector(C.GetLocation() - B.GetLocation());
        const double LengthA = U.Size(), LengthB = V.Size();
        const FVector &RestKnee = Hero().Knee(Lead), &RestAnkle = Hero().Ankle(Lead);

        // Aim the ankle around the ball of the foot. During the push the
        // heel can come off the ground without the rear boot sliding.
        const double T = FMath::Fmod(Phase / (2 * UE_DOUBLE_PI) + (Lead ? 0. : .5), 1.);
        const double SwingT = FMath::Max(0., 2 * T - 1);
        const double Arc = sin(UE_DOUBLE_PI * SwingT);
        const double Drawn = Staged.IsSet() ? 1. - .62 * Staged->Gather : 1.;
        const double FootPhase = Drawn * (T < .5 ? 1 - 4 * T : -1 + 2 * FMath::SmoothStep(0., 1., SwingT));
        double TurningLift;
        const FQuat PivotTurn = FRotator(0, WalkPath.FootYaw(Travel, Lead, TurningLift), 0).Quaternion();
        const double StepPhase = Action.Step / (Lead ? 6. : 12.);
        const FQuat FootRoll = FRotator(0, (Lead ? StepPhase : -.62 * Action.Heel) * (1 - Walk),
                                        FMath::Lerp(Lead ? Action.Roll : Action.Heel,
                                                    Arc * (7 + 20 * cos(UE_DOUBLE_PI * SwingT)), Walk))
                                   .Quaternion();
        const double Sole = Hero().Foot;
        const FVector Pivot(0, (Lead ? -9 : 34) * Sole, -13);
        const FVector Offset = (Pivot - FootRoll.RotateVector(Pivot)) * (1 - Walk);
        FQuat FootTurn = PivotTurn * FootRoll;
        // Heel strike, roll and toe-off advance in the same centimeters
        // as the moving pelvis. A planted foot holds its world position.
        const FVector Stride(0, (Lead ? Action.Step * (1 - Walk) : 0.) - 3 + 31 * FootPhase - RestAnkle.Y,
                             TurningLift + FMath::Lerp(Lead ? Action.Raise : 0.,
                                 Arc * (15 + 3 * cos(UE_DOUBLE_PI * SwingT)), Walk));
        FVector Local = PivotTurn.RotateVector(RestAnkle + Offset + Stride);
        FQuat KneeTurn = FQuat::Identity;
        if (Poised)
        {
            // Turn the free foot out and bring the other under the hips.
            KneeTurn = FRotator(0, Lead ? -14 : 8, 0).Quaternion();
            FootTurn = KneeTurn * FootTurn;
            Local += Lead ? FVector(0, -9, 0) : FVector(3, 17, 0);
        }
        if (Staged.IsSet() && Staged->Kneel > 0.)
        {
            // The right knee comes down behind the left foot, on its toes.
            const double Down = Staged->Kneel;
            Local += Lead ? FVector(3, 9, 0) * Down : FVector(-2, -16, 19) * Down;
            if (!Lead)
                FootTurn = FRotator(0, 0, 52. * Down).Quaternion() * FootTurn;
        }
        const bool Reorient = !InAisle() && (OnLocation || !WalkPath.Pivot());
        const double Heading = OnLocation ? WalkPath.In : WalkPath.Out;
        if (Reorient && Travel > 0 && Travel < 1 && FMath::Abs(Heading) > .01)
        {
            // The hips turn as the first boot is still bearing weight.
            // Keep that ankle on its original stone until it lifts. Land
            // the last step in the combat stance, facing down the lane.
            const double Laps = Phase / (2 * UE_DOUBLE_PI);
            const double Release = OnLocation ? WalkPath.Strides - (Lead ? .5 : 1.) : (Lead ? .5 : 0.);
            const double Swing = FMath::SmoothStep(Release, Release + .5, Laps);
            const double Anchor = OnLocation ? Swing : 1 - Swing;
            const FQuat ToLocal = FRotator(0, -WalkPath.Angle(Travel), 0).Quaternion();
            const FQuat PathHeading = FRotator(0, Heading, 0).Quaternion();
            Local = ToLocal.RotateVector(PathHeading.RotateVector(Local) +
                                          (RestAnkle - PathHeading.RotateVector(RestAnkle)) * Anchor);
            FootTurn = ToLocal * FRotator(0, Heading * (1 - Anchor), 0).Quaternion() * FootRoll;
        }
        FVector Target = FVector(0, -131, -3) + Local;
        if (const auto *Down = !Staged ? nullptr : Lead ? &Staged->LeftFoot : &Staged->RightFoot; Down && Down->On > 0.)
        {
            // The scene has put this foot down. It rolls about the ball.
            const FQuat Aside = FRotator(0, Down->Turn, 0).Quaternion(), Placed = Aside * FRotator(0, 0, Down->Heel).Quaternion();
            const FVector Ball(0, 24. * Sole, -RestAnkle.Z);
            const FVector Ground = FRotator(0, Staged->Heading - 90., 0).Quaternion().UnrotateVector(Down->At - Staged->Feet);
            Target = FMath::Lerp(Target, FVector(0, -131, -3 + RestAnkle.Z) + Ground + Aside.RotateVector(Ball) - Placed.RotateVector(Ball), Down->On);
            FootTurn = FQuat::Slerp(FootTurn, Placed, Down->On);
            KneeTurn = FQuat::Slerp(KneeTurn, Aside, Down->On);
        }

        // Solve in three dimensions. The hips change yaw, lean and depth
        // while the leading knee tracks over the toe.
        const FVector Delta = Target - Origin, Axis = Delta.GetSafeNormal();
        const double D =
            FMath::Clamp(Delta.Size(), FMath::Abs(LengthA - LengthB) + .01, LengthA + LengthB - .01);
        const double Along = (LengthA * LengthA + D * D - LengthB * LengthB) / (2 * D);
        const FVector Pole = FVector::VectorPlaneProject(KneeTurn.RotateVector({.23 * S, 1, 0}), Axis).GetSafeNormal();
        const FVector Joint =
            Origin + Axis * Along + Pole * sqrt(FMath::Max(0., LengthA * LengthA - Along * Along));
        // Keep the loaded boot on its pivot through the entire drive. At
        // the limit of a straight leg, preserve ankle placement rather
        // than pulling a planted sole toward the bending knee.
        const bool Plant = Walk == 0 && (Action.Drive > 0 || Action.Coil > 0 || Action.Step > 0);
        const FVector Ankle = Plant ? Target : Origin + Axis * D;
        const FQuat Upper = FQuat::FindBetweenVectors(U, Joint - Origin);
        const FQuat Lower = FQuat::FindBetweenVectors(V, Ankle - Joint);
        A.SetRotation(Upper * Hips.Inverse() * A.GetRotation());
        B.SetRotation(Lower * Hips.Inverse() * B.GetRotation());
        C.SetRotation(FootTurn * Hips.Inverse() * C.GetRotation());
        B.SetLocation(Joint);
        C.SetLocation(Ankle);
        HeroRig->SetBoneTransformByName(Thigh, A, Space);
        HeroRig->SetBoneTransformByName(Shin, B, Space);
        HeroRig->SetBoneTransformByName(Boot, C, Space);
        (Lead ? LeadShin : RearShin)
            ->SetWorldLocationAndRotation(Joint - Lower.RotateVector(RestKnee), Lower);
        (Lead ? LeadBoot : RearBoot)
            ->SetWorldLocationAndRotation(Ankle - FootTurn.RotateVector(RestAnkle), FootTurn);

        // Use the actual heel and toe, including the turn about the ball
        // of the rear foot. Keep the broad body penumbra under the pelvis.
        const FVector Heel = Ankle + FootTurn.RotateVector({0, -10 * Sole, -13});
        const FVector Toe = Ankle + FootTurn.RotateVector({0, 33 * Sole, -13});
        const double Clearance = FMath::Max(0., FMath::Min(Heel.Z, Toe.Z) + 3.);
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
}

void AMeadowHUD::Pose()
{
    CombatPose();
    PassagePose();
    TGuardValue<Trials::View> Presentation(Run.Frame, ShownFrame);
    // Track sideways to frame the hero in the open half of a decision or
    // roster. The perspective change happens entirely in presentation time.
    const auto Page = Run.Object(TEXT("panel"));
    const Trials::View *Story = nullptr;
    const bool Dialogue = Page && Page->TryGetObjectField(TEXT("decision"),Story) && !Film;
    const bool Select = Page && Page->HasField(TEXT("lobby"));
    const float Goal = (Dialogue || Select || (Sheet && !Page)) ? 1.f : 0.f;
    if (Goal != FocusGoal)
    {
        FocusFrom = FocusAmount;
        FocusGoal = Goal;
        FocusAt = Clock;
    }
    FocusAmount = Reviewing && !AnimatedReview
                      ? Goal
                      : FMath::Lerp(FocusFrom,FocusGoal,FMath::SmoothStep(0.f,.43f,Clock-FocusAt));
    RoadCamera->SetActorLocation(FVector(-1550,0,365) + FocusAmount*FVector(183,0,-30));
    RoadCamera->GetCameraComponent()->PostProcessSettings.DepthOfFieldFocalDistance=1576-185*FocusAmount;
    FlightScene();
    VaultScene();
    HavenScene();
    ForgeScene();
    StormScene();
    const auto FishingNow = Run.Object(TEXT("fish"));
    const auto Dungeon = Run.Object(TEXT("dungeon"));
    // A prestige can remove every item while the hero is on the dock.
    // Change silhouette under the covered cut, never mid-lift.
    const bool Packing = Appearance.IsSet() && !FishingNow &&
                         (LastScene.Z == 1 || (FromScene.Z == 1 && !OnLocation));
    if (!Packing && !FilmCovers())
        Dress();
    SetLocation(FishingNow.IsValid(), Dungeon.IsValid());
    FollowRoad();
    ShootFilm();
    if (Image)
        PoseImage();
    Stand(false);
    TickCores();
}

// Pose the hero, and what they meet on the road. The image of the hero in a
// scene goes through the same, up to the point where the road begins.
void AMeadowHUD::Stand(bool Double)
{
    const auto FishingNow = Run.Object(TEXT("fish"));
    const auto Dungeon = Run.Object(TEXT("dungeon"));
    const bool Packing = Appearance.IsSet() && !FishingNow && (LastScene.Z == 1 || (FromScene.Z == 1 && !OnLocation));
    // In a scene the hero stands apart from the road, with no blow, walk or
    // catch of the running game in the pose. All of that goes on afterwards.
    const bool Acting = Staged.IsSet();
    TGuardValue<float> NoTravel(Travel, Acting ? 1.f : Travel), NoBlow(HitTime, Acting ? float(Staged->Blow) : HitTime),
        NoWound(HurtTime, Acting ? float(Staged->Hurt) : HurtTime), NoCoffer(InspectCoffer, Acting ? 0.f : InspectCoffer);
    TGuardValue<bool> Arrived(OnLocation, Acting || OnLocation), Awake(AtRoster, !Acting && AtRoster), Calm(Retreat, !Acting && Retreat);
    TGuardValue<double> NoAisle(AisleStart, Acting ? -1. : AisleStart);
    TGuardValue<FIntVector> Here(LastScene, Acting ? FIntVector(1, 1, 0) : LastScene), There(FromScene, Acting ? FIntVector(1, 1, 0) : FromScene);
    if (Acting)
        Wear(Staged->Gear ? *Staged->Gear : FilmClothes);
    else if ((Packing && OnLocation) || (FishingNow && OnLocation && !Appearance->Helmet.Worn() && !Appearance->HoodDown))
        Dress();
    const auto Fish = OnLocation && !Acting ? FishingNow : nullptr;
    const bool Boss =
        Run.Flag(TEXT("boss")) || (Dungeon && Dungeon->GetStringField(TEXT("room")) == TEXT("Boss"));
    const FString Name = Fish || !OnLocation || WaitingRoom ? FString() : Run.Text(TEXT("enemy"));
    USkeletalMesh *Beast = OpponentMesh;
    int32 Encounter = LastEncounter;
    Run.Frame->TryGetNumberField(TEXT("encounter"), Encounter);
    if (Name != Model || LastEncounter != Encounter)
    {
        if (!Model.IsEmpty() && (!Reviewing || AnimatedReview))
        {
            const bool Down = Encounter != LastEncounter || Run.Frame->GetNumberField(TEXT("reward")) > 0;
            Retreat = !Down && FromScene.Z == 2 && LastScene.Z != 2 && Travel < 1;
            RetireEnemy(Down);
        }
        LastEncounter = Encounter;
        Model = Name;
        Shape = Bestiary::Identify(Name, Run.Text(TEXT("archetype")), Boss, Run.Number(TEXT("zoneId")));
        if (Shape.Mesh)
        {
            const FString Asset = FString::Printf(TEXT("/Game/Figures/%s.%s"), Shape.Mesh, Shape.Mesh);
            Beast = LoadObject<USkeletalMesh>(nullptr, *Asset);
        }
        else
            Beast = nullptr;
        OpponentMesh = Beast;
        if (!Model.IsEmpty())
        {
            double Front = Shape.Front;
            GuardZ = 98;
            if (Beast)
            {
                BeastRig->SetSkinnedAssetAndUpdate(Beast);
                EnemySkin->SetScalarParameterValue(TEXT("Height"), -200.f);
                // All the paint is on the vertices. Interchange may retain
                // an unused first slot when the same FBX is reimported.
                for (int32 Slot = 0; Slot < BeastRig->GetNumMaterials(); ++Slot)
                    BeastRig->SetMaterial(Slot, EnemySkin);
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
        const double Edge = Steel.Is(TEXT("Dagger"))                                  ? 12.
                            : !Steel.Worn()                                           ? 31.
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
    if (!Double)
        FadeEnemy();
    TGuardValue<double> Level(GuardZ, Acting ? Staged->Aim : GuardZ);
    TGuardValue<Rowan::Phrase> Move(Gesture, Acting ? Rowan::Phrase{Rowan::Stroke(Staged->Move), Rowan::Guard::Ready} : Gesture);
    // The blow of a scene leaves the state of the road alone.
    Rowan::Watch Calmly;
    auto Pulse = [](float Time, float Duration) {
        return FMath::Square(FMath::Max(0.f, 1 - Time / Duration));
    };
    // Presentation only. The combat events already happened in Rust.
    auto Motion = [](float T, float A, float B) { return FMath::SmoothStep(A, B, T); };
    const auto &Weapon = Appearance->Weapon;
    const bool Great = Weapon.Is(TEXT("Greatsword"));
    const bool Heavy = Weapon.Is(TEXT("Mace")) || Weapon.Is(TEXT("Axe")) || Great;
    const bool Spear = Weapon.Is(TEXT("Spear"));
    const bool Short = Weapon.Is(TEXT("Dagger")) || !Weapon.Worn();
    const bool Axe = Weapon.Is(TEXT("Axe"));
    const Rowan::Weapon Kit{Great, Heavy, Spear, Short, Axe};
    auto K = Rowan::Strike(HitTime, Kit, Gesture);
    const double Guard = 1 - FMath::SmoothStep(.0, .136, double(HitTime)) +
                         FMath::SmoothStep(Short ? .68 : .74, Short ? .846 : 1., double(HitTime));
    const bool AwayFromCombat = !Studying && (!Reviewing || AnimatedReview) && !AtRoster && !Beast &&
                                !FishingNow && !(FromScene.Z == 1 && !OnLocation);
    const double RestPose =
        Acting ? 0. : Attention.Settle(K, Clock, AwayFromCombat, HitTime, HurtTime, Great, Spear);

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

    const double Fight = Acting ? Staged->Fight : 0.;
    if (AtRoster || Acting)
    {
        const Rowan::Key Raised = K;
        // A relaxed grip and a slow transfer of weight on the planted feet.
        // Keep the back hand on a two-handed weapon. The same arm solver
        // used in the field keeps the fingers closed over the actual haft.
        const double Breath = sin(Clock * 1.77);
        const double Settle = cos(Clock * .86);
        K.Hilt = Spear   ? FVector(-33, 35, 104)
                 : Great ? FVector(-17, 64, 119)
                         : FVector(-43, 41, 109);
        K.Hilt += FVector(0, 1.5 * Settle, 1.6 * Breath);
        K.Free = FVector(39, 44 + 3 * Settle, 115 + 2 * Breath);
        K.Blade = (Spear ? 55. : Great ? 57. : Heavy ? 103. : 112.) + 1.5 * Breath;
        K.Yaw = Spear ? -5. : Great ? 3. : -11.;
        K.Lean = -.8 + 1.45 * Breath;
        K.Twist = 14. - 2.4 * Settle;
        K.Shift = -4. + 2.4 * Settle;
        K.Sink = .93 * Breath;
        if (Fight > 0.)
        {
            K.Hilt = FMath::Lerp(K.Hilt, Raised.Hilt, Fight);
            K.Free = FMath::Lerp(K.Free, Raised.Free, Fight);
            for (auto Part : {&Rowan::Key::Blade, &Rowan::Key::Yaw, &Rowan::Key::Lean, &Rowan::Key::Twist, &Rowan::Key::Shift, &Rowan::Key::Sink})
                K.*Part = FMath::Lerp(K.*Part, Raised.*Part, Fight);
        }
    }

    const auto &Limbs = Hero();
    const bool TwoHands = Kit.TwoHands();
    K.Hilt = Limbs.Hand(K.Hilt, true);
    K.Free = Limbs.Hand(K.Free, false);
    Poised = AtRoster && Limbs.Contrapposto;
    if (Poised)
    {
        // Settle the weight on the near leg, with the free fist on the hip
        // and the point of a one-handed weapon low beside the boot.
        const double Breath = sin(Clock * 1.77), Settle = cos(Clock * .86);
        if (!TwoHands)
        {
            K.Hilt = FVector(-29, 13 + .9 * Settle, 113 + .9 * Breath);
            K.Free = FVector(24, 3, 139 + .5 * Breath);
            K.Blade = 128. + 1.2 * Breath;
            K.Yaw = -8.;
        }
        K.Lean = -2.2 + .9 * Breath;
        K.Twist = 9. - 1.4 * Settle;
        K.Shift = 1. + .7 * Settle;
        K.Sink = 6. + .4 * Breath;
    }
    // Aim through the opponent's guard, independent of its gameplay stats.
    // Use the actual bind height, holding the target stable during recoil.
    const double HeightDelta = GuardZ - (Short ? 87 : Spear ? 99 : Axe ? 80 : 93);
    const double Elevation = Short ? .35 : Spear || Great ? .20 : .28;
    const double Aim = HeightDelta * Motion(HitTime, .223, .37) *
                       (1 - (Great && GuardZ < 93 ? Motion(HitTime, ContactTime, .465)
                                                  : Motion(HitTime, .437, .68)));
    K.Hilt.Z += .5 * Aim;
    K.Blade -= Aim * Elevation;
    K.Lean -= Aim * .057;
    // The short starter weapon has to reach beneath a low guard. Let
    // the chest descend behind that stroke before the elbow opens.
    const double LowTarget = 1. - Motion(GuardZ, 73., 110.);
    if (Short && Gesture.Move == Rowan::Stroke::Rise)
        K.Lean += 9. * LowTarget * Motion(HitTime, .24, .365) * (1. - Motion(HitTime, .419, .55));
    Rowan::Weight Action = Rowan::Footwork(HitTime, Kit, Gesture);
    if (Poised)
    {
        // One hip rides up over the standing leg. The ribs lean back over it.
        Action = {};
        Action.Cross = -2.2;
        Action.Yaw = 6.;
        Action.Bank = -4.2 + .3 * cos(Clock * .86);
    }

    // The authored poses describe different force lines through the same
    // target. Translate a whole arc around its contact key, without pinning
    // the moving blade to a point for several frames. Trace the cutting
    // edge on a slash and the actual point on a straight drive.
    const bool PointFirst = Gesture.Move == Rowan::Stroke::Drive && !Axe && !Kit.Blunt();
    const double EdgeLength = PointFirst ? Weapon.BladeEnd() : Spear ? Meadow::LanceTip - 16 :
                              Great ? 118 : Short ? (Weapon.Worn() ? 68 : 89) : Heavy ? 95 : 96;
    const FVector Edge = Spear ? Meadow::LanceAxis * EdgeLength : FVector(0, Axe ? 34. : 0., EdgeLength);
    const double Bind = Motion(HitTime, .213, .36) * (1 - Motion(HitTime, .389, .538));
    // The width of the grind lies along local Y. Project the movement of
    // the cutting third perpendicular to the blade and turn that edge into
    // the cut. Sample the authored path on either side of the contact key,
    // independently of frame rate, hitches or an eventual shield rebound.
    const FVector SteelAxis = Spear ? Meadow::LanceAxis.GetSafeNormal() : FVector::UpVector;
    const double EdgeSet = Motion(HitTime, .069, .313) * (1 - Motion(HitTime, .513, .839));
    double EdgeAngle = 0.;
    if (EdgeSet > 0. && !Kit.Blunt() && !PointFirst)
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
        EdgeAngle = FMath::Atan2(LocalSpeed | Side, LocalSpeed.Y);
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
    if (Bind > 0)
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
        K.Hilt += (Line + FVector(0, 0, GuardZ) - Mark) * Bind;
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
    const float Idle = sin(Clock * 2.6);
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
    const double Carrying = Acting ? 1. - Fight : WalkPath.Pivot() && !OnLocation
                                ? Motion(Travel, WalkPath.Start - .22, WalkPath.Start)
                                : Walk;
    const double Cycle = (Acting ? Staged->Steps : InAisle() ? AisleSteps : Progress * WalkPath.Strides) * 2 * UE_DOUBLE_PI;
    // Arms that hang still do not stay out where the last step left them.
    const double Swinging = Acting ? Walk : 1.;
    const double Step = Swinging * cos(Cycle - .16);
    const double BounceZ = 2.6 * cos(2 * Cycle - .47);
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
    const double Breath = sin(Clock * 1.68);
    Action.Heel += Rest * (6.5 + 2. * Breath + 5 * Follow - 3 * Tension);
    const double Shift = 6 * Share + 22 * Stooping + (K.Shift + Action.Shift) * (1 - Walk) - 7 * Flinch - 6 * Stagger +
                         Rest * (-3.8 + 1.2 * Breath - .31 * Lift + 6 * Follow);
    // A shorter arm bends lower to set the bucket down and to lift it.
    const FVector Deeper = FVector(-24, 18, -42) * Near * Stooping;
    const FVector Base = Deeper + FVector(2.6 * Walk * sin(Cycle) + PivotWeight * 5 * cos(TurnPhase * UE_DOUBLE_PI) + Action.Cross * (1 - Walk) + Rest * (1 - 3 * Wind) - 23 * Stooping - 5.5 * Single, -131 + Shift,
                       -3 + (K.Sink + Action.Sink) * (1 - Walk) - Walk * (1.8 + BounceZ) - 5 * Flinch - 5 * PivotWeight - 10 * LoadTurn - 5 * Wound - 4 * Stagger - 40 * Stooping +
                           Rest * (2.7 + .75 * Breath - 5.4 * Tension - 3.2 * Follow) - (Acting ? 50. * Staged->Kneel + Staged->Crouch : 0.)) +
                         (Acting ? FVector(-Staged->Sway.Y, Staged->Sway.X, Staged->Sway.Z) : FVector::ZeroVector);

    // Keep the eyes on the target as the chest turns through the cut.
    // The loaded side of the ribcage counter-rotates against the leading leg.
    const double Tilt = 16 * Share + 6 * Single + 20 * Stooping + FMath::Lerp(FMath::Lerp(K.Lean + Action.Lean, 3.2, Walk), 2.8 - Lift * .54 + Follow * 4, Grip) +
                        .65 * Idle - 7 * Flinch + 12. * Wound + 4. * Stagger + (Acting ? Staged->Lean - 2.4 * Staged->Breath : 0.);
    const double Twist = -16 * Stooping + 19 * TurnLead * (1 - Share) - 9 * Single + 9 * Glance + FMath::Lerp(
        FMath::Lerp(K.Twist + 6 * Action.Coil - 10 * Action.Drive, 7. - 10 * Step, Walk), 7. - 12 * Wind + 8 * Follow - 4 * Tension, Grip) + (Acting ? Staged->Twist : 0.);
    const double ActionWeight = (1 - Walk) * (1 - Grip);
    const FQuat Fold = FRotator(0, 0, Action.Hinge * ActionWeight).Quaternion();
    const FQuat Chest = Fold *
        FRotator(-14 * Stooping - 8 * Single - Action.Bank * (Poised ? .76 : 1.4) * ActionWeight + 3 * Walk * sin(Cycle) + Rest * (3 + .7 * Breath - 4 * Wind) + (Acting ? Staged->Bank : 0.), Twist + Action.Ribs * ActionWeight, Tilt).Quaternion();
    const FQuat Hips = FRotator(ActionWeight * Action.Bank + 2 * Walk * sin(Cycle),
                                -9 * Stooping + ActionWeight * Action.Yaw + 6 * Walk * Step + 6 * Flinch + Rest * (5. - 9. * Wind + 4. * Follow) + (Acting ? .3 * Staged->Twist : 0.),
                                .56 * ActionWeight * Action.Lean - 3 * Flinch)
                           .Quaternion();
    const auto Space = EBoneSpaces::WorldSpace;
    ResetPose(HeroRig, Base, Limbs.Skull.Z);
    auto Pelvis = HeroRig->GetBoneTransformByName(TEXT("Pelvis"), Space);
    Pelvis.SetRotation(Hips * Pelvis.GetRotation());
    HeroRig->SetBoneTransformByName(TEXT("Pelvis"), Pelvis, Space);
    Legs->SetWorldLocationAndRotation(Pelvis.GetLocation() - Hips.RotateVector({0, 0, 116}), Hips);
    Footfalls(Cycle, Walk, Hips, Action);
    auto Spine = HeroRig->GetBoneTransformByName(TEXT("Spine"), Space);
    const FQuat LowerBack = FQuat::Slerp(Hips, Chest, .47);
    Spine.SetRotation(LowerBack * Hips.Inverse() * Spine.GetRotation());
    HeroRig->SetBoneTransformByName(TEXT("Spine"), Spine, Space);
    auto Ribs = HeroRig->GetBoneTransformByName(TEXT("Chest"), Space);
    Ribs.SetRotation(Chest * LowerBack.Inverse() * Ribs.GetRotation());
    HeroRig->SetBoneTransformByName(TEXT("Chest"), Ribs, Space);
    const FVector Origin = Ribs.GetLocation() - Chest.RotateVector(Limbs.Ribs);
    Body->SetWorldLocationAndRotation(Origin, Chest);
    // Look down the road as the grip loosens. Let the head tip toward
    // shorter creatures only after they have entered the hero's eyeline.
    const double WatchRoad = RestPose * (1 - Walk) * (1 - Grip);
    const double FollowFoe = Acting ? Fight : Beast ? Motion(SpawnTime, .13, .82) * (1 - Walk) : 0.;
    const double Nod = 18 * Inspect + 17. * Stooping + 12. * InspectCoffer +
                       FollowFoe * FMath::Clamp((151. - GuardZ) * .081, -4., 6.) +
                       WatchRoad * (2.8 + 2.1 * cos(Clock * 1.51)) + (Acting ? Staged->Nod : 0.);
    const double Survey = Acting ? Staged->Look - 7. : AtRoster ? 10. + 11. * cos(Clock * .83) + 4. * sin(Clock * 1.56) : 0.;
    const auto Look = FRotator(-.32 * ActionWeight * Action.Bank + (Acting ? Staged->Tip : 0.), Survey + FMath::Lerp(15., 7., Grip) + .20 * (Twist - 15) + 29 * TurnLead + 48 * Glance +
                                   WatchRoad * 5.7 * sin(.97 * Clock),
                               1 + .35 * Tilt + ActionWeight * (.28 * Action.Hinge + Action.Head) + Grip * (13. + Breath - 4. * Wind - 3. * Tension) + 1.3 * Idle - 5 * Flinch + Nod + 11 * Wound - 10 * Glance)
                          .Quaternion();
    const FQuat NeckAim = FQuat::Slerp(Chest, Look, .56);
    auto Neck = HeroRig->GetBoneTransformByName(TEXT("Neck"), Space);
    Neck.SetRotation(NeckAim * Chest.Inverse() * Neck.GetRotation());
    HeroRig->SetBoneTransformByName(TEXT("Neck"), Neck, Space);
    auto Head = HeroRig->GetBoneTransformByName(TEXT("Head"), Space);
    Head.SetRotation(Look * NeckAim.Inverse() * Head.GetRotation());
    HeroRig->SetBoneTransformByName(TEXT("Head"), Head, Space);
    {
        // ResetPose restores the reference pose every frame. A short lid
        // stroke, eye saccades and breath ride the solved neck, including
        // in a travelling or stationary fishing pose. Never sample game RNG.
        const auto Face = [&](FName Bone, FVector ShiftInHead) {
            auto Control = HeroRig->GetBoneTransformByName(Bone, Space);
            Control.AddToTranslation(Look.RotateVector(ShiftInHead));
            HeroRig->SetBoneTransformByName(Bone, Control, Space);
        };
        const double BlinkPhase = FMath::Fmod(double(Clock), 12.87);
        auto Lid = [&](double At) {
            return Motion(BlinkPhase, At, At + .052) * (1. - Motion(BlinkPhase, At + .089, At + .188));
        };
        const double Closing = FMath::Max3(Lid(1.36), Lid(6.08), Lid(9.39));
        const double Blink = FMath::Max3(Closing * (1. - Bind), .92 * Flinch, Acting ? Staged->Lids : 0.);
        const FVector2D Eyes = Acting ? Staged->Eyes : FVector2D::ZeroVector;
        const double Gaze = .35 * sin(Clock * 1.69) * (1. - FollowFoe) * (1. - .8 * FMath::Min(1., Eyes.Size())) - .16 * FollowFoe - .5 * Eyes.X;
        const double Down = FMath::Clamp(-.016 * Nod - .18 * Grip - .06 * Tension + .21 * Eyes.Y, -.21, .21);
        const double Exhale = FMath::Clamp(.16 + .14 * Breath + .62 * Bind + .77 * Flinch + (Acting ? .4 * FMath::Abs(Staged->Breath) : 0.), 0., 1.);
        Face(TEXT("Blink"), FVector(0, .16, -Limbs.Lid) * Blink);
        Face(TEXT("Focus"), FVector(Gaze, 0, Down) * (1. - Blink));
        Face(TEXT("Jaw"), FVector(0, -.17, -.51) * Exhale);
    }
    Headgear->SetWorldLocationAndRotation(Head.GetLocation() - Look.RotateVector(Limbs.Skull), Look);

    // Carry steel low and let the free arm swing from the shoulder.
    // A long weapon hangs from the back strap, clear of both hands on
    // the rod. Short weapons can stay on the belt.
    const double Holster = Acting             ? Staged->Stow
                           : LastScene.Z == 1 ? Motion(Travel, .046, WalkPath.Cut)
                           : FromScene.Z == 1 ? 1 - Motion(Travel, WalkPath.Cut, .988)
                                              : 0;
    // The upper arm travels opposite the lead leg. Let the forearm trail
    // through the bottom of the arc, folding a little on the return.
    const double Pendulum = Swinging * cos(Cycle - .28);
    const double ArmPhase = Swinging * cos(Cycle - .44);
    const double Lag = Swinging * sin(Cycle - .31);
    const FVector Loose(-42 - 4 * Lag, 11 + 34 * ArmPhase, 97 + 8 * ArmPhase * ArmPhase + 5 * ArmPhase);
    const FVector Carry(-43 - 3 * Lag, 31 + (Heavy ? 8 : 15) * ArmPhase, 107 + 3 * ArmPhase + 4 * ArmPhase * ArmPhase);
    const bool OnBack = Spear || Heavy;
    const FVector Hook = OnBack ? FVector(-30, -39, 131) : FVector(-42, -6, 114);
    const double Unarmed = Motion(Holster, .7, 1);
    const double ArcOut = OnBack ? FMath::Square(sin(Holster * UE_DOUBLE_PI)) : 0.;
    const FVector TravelHand = FMath::Lerp(FMath::Lerp(Carry, Hook, Motion(Holster, 0, OnBack ? .54 : .7)), Loose, Unarmed)
                              + FVector(-27, Spear ? -15. : -7., Spear ? -17. : 4.) * ArcOut;
    // Everything held out from the body follows the length of the arm. A
    // landed blow, the rod in its socket and the pail stay where they are.
    FVector Target = FMath::Lerp(K.Hilt + FVector(0, -6 * Flinch, 1.7 * Idle * (1 - Bind) + 4 * Flinch), Limbs.Hand(TravelHand, true), FMath::Max(Carrying, Unarmed));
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
    // The arm on the light side goes up when the hips give way to the other.
    const double Spread = Acting ? Staged->Spread : 0., Balance = Acting ? -1.6 * Staged->Sway.Y : 0.;
    Target = FMath::Lerp(Target, Limbs.Hand(FVector(-80, 20, 119 + Balance), true), Spread);
    const double Blade = FMath::Lerp(FMath::Lerp(K.Blade + 1.2 * Idle * (1 - Bind), 105 + 4 * ArmPhase, Carrying),
                                     (Spear ? 109. : Great ? 115. : 122.) + 3 * Step, Wound);
    const double CarryAngle = FMath::Lerp(Blade, 118., Motion(Holster, 0, .7));
    const double Yaw = FMath::Lerp(K.Yaw, 6., Carrying) + (OnBack ? 0 : 174) * Holster;
    const double Pronation = EdgeAngle * EdgeSet * ActionWeight * (1. - Holster);
    FQuat BladeRotation = FRotator(0, Yaw, CarryAngle).Quaternion() * FQuat(SteelAxis, Pronation);
    if (OnBack && Holster > 0)
    {
        const FVector Axis = Spear ? Meadow::LanceAxis.GetSafeNormal() : FVector::UpVector;
        const FQuat Stowed = Chest * FQuat::FindBetweenNormals(Axis, FVector(.205, -.40, .92).GetSafeNormal());
        const FQuat Held = BladeRotation;
        // Holster already eases in and out. Sweep in elevation so the
        // shaft keeps its projected length through the shoulder turn. A
        // straight blend between opposing directions snaps past vertical.
        const double Sling = FMath::Clamp((Holster - .024) / .865, 0., 1.);
        const FVector From = Held.RotateVector(Axis), To = Stowed.RotateVector(Axis);
        const double Angle = FMath::Lerp(atan2(From.Y, From.Z), atan2(To.Y, To.Z), Sling);
        // The long spear clears the shoulder on the camera side. Stowing
        // it while striding forward needs a wider arc to clear the visor.
        const double Cross = FMath::Lerp(From.X, To.X, Sling);
        const double Out = sin(UE_DOUBLE_PI * Sling);
        const double Stow = Motion(Sling, .10 - .5 * Near, .53 - 1.2 * Near) * (1. - Motion(Sling, .683, 1.));
        const double Side = !Spear ? Cross - .39 * Out
                          : LastScene.Z == 1 ? FMath::Lerp(Cross, -.855 - Near, Stow)
                                              : FMath::Lerp(Cross, -.52 - 1.9 * Near, Out * Out);
        const double Length = sqrt(FMath::Max(0., 1. - Side * Side));
        const FVector Around(Side, Length * sin(Angle), Length * cos(Angle));
        BladeRotation = FQuat::Slerp(Held, Stowed, Sling);
        const FVector Through = BladeRotation.RotateVector(Axis);
        BladeRotation = FQuat::FindBetweenNormals(Through, Around) * BladeRotation;
    }
    if (HitTime < 1.08 && Holster == 0 && !ShowRod && Travel >= 1.)
    {
        // A long tip or flanged head can dig into the road when following
        // through against a low enemy. Ease the whole wrist path upwards
        // before solving either arm. Include the axe beard and mace ribs.
        const double Low = Axe ? BladeRotation.RotateVector({0, 36, 119}).Z
                           : Kit.Blunt() ? FMath::Min(BladeRotation.RotateVector({0, 31, 111}).Z,
                                                       BladeRotation.RotateVector({0, 0, 126}).Z)
                           : Spear ? BladeRotation.RotateVector(Meadow::LanceAxis * Meadow::LanceTip).Z
                                   : BladeRotation.GetUpVector().Z * Weapon.BladeEnd();
        const double Need = 3. - (Base.Z + Target.Z + Low);
        // Soft maximum. Zero adjustment outside a short band over the dirt.
        if (Need > -8.)
            Target.Z += Need >= 8. ? Need : FMath::Square(Need + 8.) / 32.;
    }
    const double RodAngle =
        65 - Lift * 1.83 + .75 * Breath - (Retrieving ? 0 : 17 * (1 - Motion(Travel, .82, .95)));
    const auto RodRotation = FQuat::Slerp(Meadow::DockAngle, FRotator(0, -6 + 21 * Sweep, RodAngle).Quaternion(), TakeRod);
    FQuat RightWrist = FQuat::Slerp(BladeRotation, FRotator(0, 0, 78 - 22 * Step).Quaternion(), Unarmed);
    RightWrist = FQuat::Slerp(RightWrist, RodRotation, Grip);
    RightWrist = FQuat::Slerp(RightWrist, FRotator(0, -90, 90).Quaternion(), Bucket.Weight);
    const double ReachLow = (!Weapon.Worn() && Gesture.Move == Rowan::Stroke::Rise) ? 6. * LowTarget * Bind : 0.;
    if (Acting && Staged->Give > 0.)
    {
        // The weapon goes to its place in the scene, and the hand with it.
        const FQuat ToScene = FRotator(0, Staged->Heading - 90., 0).Quaternion();
        const FVector LaidAt = FVector(0, -131, -3) + ToScene.UnrotateVector(Staged->Hilt - Staged->Feet) - Base;
        Target = FMath::Lerp(Target, LaidAt, Staged->Give) + FVector(-6, 8, 12) * sin(UE_DOUBLE_PI * Staged->Give);
        BladeRotation = FQuat::Slerp(BladeRotation, ToScene.Inverse() * Staged->Steel, Staged->Give);
        RightWrist = FQuat::Slerp(RightWrist, ToScene.Inverse() * Staged->Steel, Staged->Give);
    }
    const double Shrug = Acting ? Staged->Shrug + 1.5 * Staged->Breath : 0.;
    const FVector ShoulderSlide(0, 4 * Walk * Step + Action.Reach * ActionWeight + ReachLow,
                                Action.Shoulder * ActionWeight - 1.7 * Walk * Lag + Shrug);
    const FVector Hand = PlaceArm(HeroRig, true, Base + Target, RightWrist, Arm, Vambrace, RightGlove, Chest,
                                  Single + Share, Action.Elbow * ActionWeight, ShoulderSlide,
                                  Action.RollArm * ActionWeight + 8 * Lag * Walk + .39 * FMath::RadiansToDegrees(Pronation));
    // Let each sleeve rotate freely under its own straps. The opposite
    // shoulder stays visible when the hero turns back down the pier.
    auto FitPlate = [&](UProceduralMeshComponent *Pauldron, const USceneComponent *Sleeve,
                        const FVector &Palm, double Side) {
        const auto OriginAtArm = Sleeve->GetComponentLocation();
        const double High = FMath::SmoothStep(-18., 32., Palm.Z - OriginAtArm.Z);
        const FQuat Plate = FQuat::Slerp(Chest, Sleeve->GetComponentQuat(), .36 - .13 * High);
        const FVector StrapOffset(Side, -4 - 7 * High, -3 - 7 * High);
        Pauldron->SetWorldLocationAndRotation(OriginAtArm + StrapOffset, Plate);
    };
    FitPlate(Shoulder, Arm, Hand, -1);
    const FVector HookPoint =
        OnBack ? Origin + Chest.RotateVector(FVector(-7, Limbs.Contrapposto ? -44 : -50, 135)) : Base + Limbs.Hand(Hook, true);
    const double Latched = Motion(Holster, .67, .78);
    Sword->SetWorldLocationAndRotation(FMath::Lerp(Hand, HookPoint, Latched), BladeRotation);
    Sword->SetVisibility(!Acting || !Staged->Bare);

    FVector Free =
        Base + FMath::Lerp(K.Free + FVector(0, -4 * Flinch, 1.4 * Idle),
                           Limbs.Hand(FVector(39 + 4 * Lag, 13 - 34 * ArmPhase, 98 + 11 * ArmPhase * ArmPhase - 8 * ArmPhase), false),
                           Carrying);
    const double Support = (Spear || Great) ? 1 - Motion(FMath::Max(Carrying, Unarmed), 0, .78) : 0;
    FVector Guide = Hand - BladeRotation.GetUpVector() * 28;
    FQuat SupportWrist = BladeRotation;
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
        const double SpaceOnPole = 46 + (26 * Motion(HitTime,0,.17) * (1-Motion(HitTime,.23,.38)))
                                - 7 * Action.Drive + 12 * Motion(HitTime,.47,.61)*(1-Motion(HitTime,.68,.87));
        const double Offset = FMath::Clamp(SpaceOnPole, Projection-Range, Projection+Range);
        Guide = Hand + Direction * Offset;
        SupportWrist = FQuat::FindBetweenNormals(BladeRotation.GetUpVector(), Direction) * BladeRotation;
    }
    Free = FMath::Lerp(Free, Origin + Chest.RotateVector(FVector(12, 35, 131)), Wound);
    Free = FMath::Lerp(Free, Guide, Support);
    Free = FMath::Lerp(Free, Hand + RodRotation.GetUpVector() * 23, Grip);
    Free = FMath::Lerp(Free, Base + FVector(44, -19, 102), Stooping);
    // Start the free hand outside the hip as the hero straightens.
    // Sweep around the belt instead of reaching straight through the
    // chest to the far side. Finish on the actual moving crosspiece.
    if (Leaving)
    {
        const double Reach = Motion(TurnPhase, 0., .88);
        const FVector Side = Base + FVector(52., -14., 106.);
        const FVector Around = Base + FVector(82., 80., 132.);
        const FVector Assist = Hand + FVector(20., 0, 0);
        const auto Path = FMath::Lerp(FMath::Lerp(Side, Around, Reach),
                                      FMath::Lerp(Around, Assist, Reach), Reach);
        Free = FMath::Lerp(Free, Path, Motion(Travel, LiftPail, WalkPath.Start - WalkPath.PivotSpan));
    }
    auto LeftWrist = FRotator(0, -9 * (1 - Carrying),
                                FMath::Lerp(AtRoster ? 57. : -17. * Guard, 68 + 15 * Step, Carrying))
                         .Quaternion();
    if (Poised)
        LeftWrist = FRotator(-30, 70, -80).Quaternion();
    Free = FMath::Lerp(Free, Base + Limbs.Hand(FVector(80, 24, 122 - Balance), false), Spread);
    if (Acting && Staged->Reach > 0.)
    {
        // A palm laid on something in the scene, in the hero's own space.
        const FQuat Home = FRotator(0, Staged->Heading - 90., 0).Quaternion();
        const FVector Palm = FVector(0, -131, -3) + Home.UnrotateVector(Staged->Palm - Staged->Feet);
        const FVector Over = FMath::Lerp(Free, Palm, Staged->Reach) + FVector(0, 0, 9. * sin(UE_DOUBLE_PI * Staged->Reach));
        Free = Over;
        LeftWrist = FQuat::Slerp(LeftWrist, Staged->Wrist.Quaternion(), Staged->Reach);
    }
    LeftWrist = FQuat::Slerp(LeftWrist, SupportWrist, Support);
    LeftWrist = FQuat::Slerp(LeftWrist, RodRotation, Grip);
    LeftWrist = FQuat::Slerp(LeftWrist, FRotator(0, 90, 90).Quaternion(), Share);
    const FVector GuardPalm =
        PlaceArm(HeroRig, false, Free, LeftWrist, GuardShoulder, OffHand, LeftGlove, Chest, FMath::Max(Share, Support),
                 Leaving ? PivotWeight * (1. - Share) : Poised && !TwoHands ? .9 : .45 * Action.Coil,
                 FVector(0, -4 * Walk * Step + (Support > 0 ? .5 : -.6) * Action.Reach * ActionWeight,
                         1.7 * Walk * Lag - 2 * Action.Drive * ActionWeight + Shrug),
                 -.5 * Action.RollArm * ActionWeight - 10 * Lag * Walk);
    FitPlate(GuardShoulder, GuardShoulder, GuardPalm, 1);
    const auto Delayed = Rowan::Strike(HitTime - .09, Kit, Gesture);
    if (Limbs.LongHair)
    {
        // The head carries the roots. Each length further down gives up more
        // of that turn and hangs, swings behind the stride and trails a cut.
        const double Trail = (Delayed.Lean - Tilt) * .3 + (13 * Action.Drive + 14 * Action.Sweep) * ActionWeight +
                             Walk * (11 + 4 * cos(Cycle * 2 - 1.1)) + 6 * Flinch;
        const FQuat Hang = FRotator(1.1 * sin(Clock * 1.3), Twist * .4 + Delayed.Twist * .3 * (1 - Walk) + (Poised ? .3 * Twist : 0.),
                                    (Poised ? 17. : 6.) + 1.6 * sin(Clock * 2.1) + Trail).Quaternion();
        FQuat Carried = Look;
        const TCHAR *Lengths[] = {TEXT("Hair1"), TEXT("Hair2"), TEXT("Hair3")};
        const double Slack[] = {.45, .8, 1.};
        for (int I = 0; I < 3; ++I)
        {
            auto Lock = HeroRig->GetBoneTransformByName(Lengths[I], Space);
            const FQuat Swing = FQuat::Slerp(Look, Hang, Slack[I]);
            Lock.SetRotation(Swing * Carried.Inverse() * Lock.GetRotation());
            HeroRig->SetBoneTransformByName(Lengths[I], Lock, Space);
            Carried = Swing;
        }
    }
    // The HUD can tick after the component tick. Commit skin and rigid
    // pieces together so a fast downswing cannot expose last frame's palm.
    // DrapeCloak does so once the cape and the hair hang on the placed body.
    WalkRig();
    DrapeCloak();
    if (Double)
        return;
    if (Acting)
        HitTime = HurtTime = 100.f; // No sparks on the road for it.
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
        const FQuat Swing = FQuat(FVector::ForwardVector, (1 - Bucket.Rest) * (.106 * Sway - .048 * LoadTurn));
        const FQuat Rot = Facing * Swing;
        const FVector Palm = RightGlove->GetComponentLocation();
        const FVector Pin = Palm - Rot.RotateVector(Bucket.Handle() - FVector(10. * Share, 0, 0));
        const FVector Bottom = Bucket.Rest >= 1 ? Foot : Pin;
        PailPart->SetWorldLocationAndRotation(Bottom, Rot);
        BailPart->SetWorldLocationAndRotation(Bottom + Rot.RotateVector(Pivot), Rot * Bucket.Fold);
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
    const bool Casting = Fish && Travel > PoleUp;
    const bool InHand = (Casting || Retrieving) && TakeRod > 0;
    RodPart->SetVisibility(ShowRod);
    Hooks LandingHooks;
    CatchPart->SetVisibility(LandingNow);
    if (LandingNow)
    {
        Meadow::Mesh Landing;
        for (const auto &Caught : Landings)
            Meadow::LandFish(Landing, LandingHooks, Caught.Name, Caught.Rarity, Caught.At + LastCatch,
                             LastCatch, Caught.Index, Caught.Count);
        Landing.Apply(CatchPart, Surface);
    }
    const bool OnHook = LandingHooks.Count && LastCatch < Drop + .234;
    const double Flight = Retrieving ? ReturnLine
                          : LandingNow ? Motion(Toss, .39, .984)
                          : Recast ? 1 - Motion(Turn, 0, .25) + Motion(Turn, .55, 1.)
                                   : Motion(Travel, .87, .995);
    const double LineReach = FMath::Clamp(Flight, 0., 1.);
    LinePart->SetVisibility(ShowRod);
    if (ShowRod)
    {
        const auto Hold = Motion(TakeRod, 0, .2);
        RodPart->SetWorldLocationAndRotation(InHand ? FMath::Lerp(Dock, Hand, Hold) : Dock, RodRotation);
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
        const auto Tip = Bestiary::Animate(BeastRig, Shape, LiveCue);
        MonsterTrace.Trace(HurtTime, Tip);
    }
    UpdateEnemyBar();
    Spell->SetVisibility(false);
    if (Beast && BeastRig->GetBoneIndex(TEXT("Gem")) != INDEX_NONE &&
        BeastRig->GetBoneIndex(TEXT("Channel")) != INDEX_NONE && HurtTime > .13 && HurtTime < .57)
    {
        CastSpell(BeastRig->GetBoneLocation(TEXT("Gem")));
    }
    EnemyShade->SetVisibility(Beast != nullptr);
    EnemyShade->SetWorldLocation(FVector(0, BeastRig->GetComponentLocation().Y, -2.1));
    EnemyShade->SetWorldScale3D(FVector(Size, Size, 1));
    // Each blade and jaw owns its contact, even on the same tick.
    const bool Visible = (Travel > .85 || Travel < .16) && !Fish;
    const float HeroAge = (HitTime - ContactTime) / SwingRate;
    const float FoeAge = HurtTime - ContactTime;
    Sparks->SetVisibility(Visible && HeroAge >= 0 && HeroAge < .24);
    CounterSparks->SetVisibility(Visible && FoeAge >= 0 && FoeAge < .24);
    BladeTrace.Trace(HitTime, Hand + BladeRotation.RotateVector(Edge));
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
}

// Automated screenshots use only real ticks. Hold the pose to let TAA converge.
void AMeadowHUD::Review()
{
#if !UE_BUILD_SHIPPING
    static const bool Measure = FParse::Param(FCommandLine::Get(), TEXT("QuestTiming"));
    if (Measure && Take.IsValid())
    {
        MeasureFrameTimes();
        return;
    }
#endif
    // A rig study is an animation rehearsal, isolated from both the game
    // and normal recorded gameplay. Warm the scene between camera cuts.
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
        Gesture = {static_cast<Rowan::Stroke>(SecondCut ? 1 : Chosen), Rowan::Guard::Ready, false, true};
        const int Warm = Contacts ? 4 : 12, Count = Contacts ? 7 : Quartet ? 168 : 90, Block = Warm + Count;
        const int Index = ReviewFrame / Block;
        if (Index >= Shots.Num())
        {
            FPlatformMisc::RequestExit(false);
            return;
        }
        const int F = ReviewFrame++ % Block - Warm;
        if (F == -Warm)
        {
            Run.Frame = Take->GetObjectField(Shots[Index]);
            HitTime = HurtTime = 100;
            Pose();
            UE_LOG(LogTemp, Display, TEXT("Study %s > %s"), *Model, *GetNameSafe(OpponentMesh));
        }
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
        // Only the numeric audit aligns a sample exactly with contact.
        if (GestureAudit)
        {
            // The fixture can exercise additional reach heights without
            // synthesizing any gameplay commands or enemy rewards.
            double Height = 0;
            if (Run.Frame->TryGetNumberField(TEXT("studyHeight"), Height))
                GuardZ = Height;
            else if (F == -Warm && OpponentMesh)
            {
                // Consecutive fits reuse the same Beetle. Its natural height
                // must not inherit the tall opponent of the previous test.
                GuardZ = Bestiary::GuardHeight(BeastRig, Shape, 1.);
            }
            if (F > HeroFrame)
                HitTime = ContactTime + (F - HeroFrame - 12) / 30.;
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
            Sparks->SetVisibility(false);
            Impact->SetIntensity(0);
        }
        if (GestureAudit)
        {
            if (F >= 0)
                TraceStrike(Shots[Index], F);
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
            FPlatformMisc::RequestExit(false);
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
        const int Index = ReviewFrame / 48;
        if (Index >= Shots.Num())
        {
            FPlatformMisc::RequestExit(false);
            return;
        }
        const FString &Shot = Shots[Index];
        if (ReviewFrame % 48 == 0)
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
            if (Portrait || !Detail.IsEmpty())
            {
                FVector Centre = HeroRig->GetBoneLocation(TEXT("Head")) + FVector(-1, 8, 2);
                double Range = 311., Raise = 8., FocusOffset = 12.;
                if (Detail == TEXT("plate"))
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
                else if (Detail == TEXT("suit"))
                {
                    Centre = FVector(0, -114, 128);
                    Range = 784.;
                    Raise = 45.;
                    int32 Tris = 0, WeaponTris = 0, Invalid = 0;
                    for (auto Part : {LeadBoot, RearBoot, LeadShin, RearShin, Legs, Headgear, Body, OffHand,
                                      RightGlove, LeftGlove, Arm, Shoulder, GuardShoulder, Vambrace, Scarf, Sword})
                    {
                        if (const auto *Section = Part->GetProcMeshSection(0))
                        {
                            const int32 Count = Section->ProcIndexBuffer.Num() / 3;
                            Tris += Count;
                            if (Part == Sword)
                                WeaponTris = Count;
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
                Sparks->SetVisibility(false);
                Sheen->SetVisibility(false);
                CounterSparks->SetVisibility(false);
            }
#endif
        }
        if (ReviewFrame % 48 == 44)
            FScreenshotRequest::RequestScreenshot(
                TEXT("Melee-") + FPaths::MakeValidFileName(Shot) + TEXT(".png"), false, false);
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
    if (PreviewDeparture)
    {
        TickDeparture();
        return;
    }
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
        ++ReviewFrame;
        if (ReviewFrame == 45 || ReviewFrame == 97)
            FScreenshotRequest::RequestScreenshot(
                ReviewFrame == 45 ? TEXT("Live-Field.png") : TEXT("Live-Panel.png"), false, false);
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
    HitTime += Dt * SwingRate;
    HurtTime += Dt;
    SpawnTime += Dt;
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
    TickFilm(Dt);
    TArray<FString> Pending;
    // Consume controls during the film, keeping the same simulation clock.
    if (DeparturePlayer)
        TickDeparture();
    else if (Viewport)
    {
        if (Smoke && ReviewFrame == 60)
        {
            // Drive the viewport, including the paired OS character event.
            Viewport->TryKey(EKeys::A, 'a', true);
            if (Viewport->Commands.Num() != 1 || Viewport->Commands.Last() != TEXT("Text:a"))
                UE_LOG(LogTemp, Error, TEXT("Quest key repeat escaped into commands"));
        }
        if (Smoke && ReviewFrame == 103)
            Viewport->TryKey(EKeys::Escape, 0, true);
#if !WITH_EDITOR
        static const bool Packaged = FParse::Param(FCommandLine::Get(), TEXT("QuestPackageCheck"));
        if (Packaged)
            CheckPackage(*Viewport);
#endif
        Viewport->Drain(Pending);
    }
    // Quest samples the action-game mode before draining queued input.
    const bool WasRealtime = Run.Flag(TEXT("realtime"));
    // A key through a scene change always takes effect on the new screen.
    if (!Pending.IsEmpty())
        PassageAt = -10;
    bool Resumed = false;
    auto CheckWake = [&]() {
        if (!Run.Flag(TEXT("resumed")))
            return;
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
            continue;
        const bool Panel = Run.Object(TEXT("panel")).IsValid();
        if (KeyName.Equals(TEXT("Text:f"), ESearchCase::IgnoreCase) && CanWatchDeparture())
        {
            WatchDeparture();
            // Never forward a key queued beside the film shortcut to a menu.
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
        if (Run.Object(TEXT("panel")))
            Sheet = HiddenUI = false;
        Pose();
    }
}

void AMeadowHUD::EndPlay(const EEndPlayReason::Type Reason)
{
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("QuestCloak")))
        Cape.Report();
#endif
    PreviewDeparture = false;
    CloseDeparture();
    if (Film)
        StrikeFilm();
    if (FilmCamera)
        FilmCamera->Destroy();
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
    if (RoadCamera)
        RoadCamera->Destroy();
    if (Stage)
        Stage->Destroy();
    Super::EndPlay(Reason);
}

#include "Stagecraft.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/Scene.h"
#include "Engine/SkeletalMesh.h"
#include "Halls.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace Cinema
{
Lights Hang(AActor &Stage)
{
    auto Light = [&](FRotator Angle, float Lux, FLinearColor Tint, float Shine, bool Shadow, bool FiguresOnly) {
        auto *Sun = NewObject<UDirectionalLightComponent>(&Stage);
        Sun->SetMobility(EComponentMobility::Movable);
        Sun->SetWorldRotation(Angle);
        Sun->SetIntensity(Lux);
        Sun->SetLightColor(Tint);
        Sun->SetSpecularScale(Shine);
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
    Lights Rig;
    Rig.Key = Light(FRotator(-31, -143, 0), 6.6, {1, .84, .61}, .8f, true, false);
    // On returning from the shaft, the road sun lights the fog and translucent surfaces.
    Rig.Key->SetForwardShadingPriority(1);
    Rig.Fill = Light(FRotator(-45, 24, 0), 1.58, {.52, .73, 1}, .36f, false, false);
    Rig.Face = Light(FRotator(-24, -39, 0), 2.02, {.81, .87, 1}, .39f, false, true);
    Rig.Rim = Light(FRotator(-7, 148, 0), 3.3, {1, .75, .49}, .43f, false, true);
    Rig.Bounce = Light(FRotator(39, 11, 0), .72, {1, .7, .43}, 0.f, false, true);
    auto *Fog = NewObject<UExponentialHeightFogComponent>(&Stage);
    Fog->SetMobility(EComponentMobility::Movable);
    Fog->SetFogDensity(.162);
    Fog->SetFogHeightFalloff(.52);
    Fog->SetStartDistance(1690);
    Fog->SetFogMaxOpacity(.47);
    Fog->SetFogCutoffDistance(0);
    Fog->SetFogInscatteringColor({.28, .52, .89});
    Fog->RegisterComponent();
    Rig.Air = Fog;
    auto *Sky = NewObject<USkyLightComponent>(&Stage);
    Sky->SetMobility(EComponentMobility::Movable);
    Sky->SkyDistanceThreshold = 1250;
    Sky->SetIntensity(.70);
    Sky->SetLowerHemisphereColor({.12, .083, .047});
    Sky->RegisterComponent();
    Rig.Sky = Sky;
    return Rig;
}

void Shine(const Mood &Mood, double Yaw, const Lights &Rig, const Angles &Home)
{
    Rig.Key->SetWorldRotation(FRotator(Mood.SunPitch, Mood.SunYaw, 0));
    Rig.Key->SetIntensity(Mood.Sun);
    Rig.Key->SetLightColor(Mood.SunTint);
    Rig.Key->SetDynamicShadowDistanceMovableLight(Mood.Shadows);
    // The hero's own lights keep their angle to the lens, as on the road.
    auto Follow = [Yaw](UDirectionalLightComponent *Light, const FRotator &At, double Power) {
        Light->SetWorldRotation(FRotator(At.Pitch, At.Yaw + Yaw, 0));
        Light->SetIntensity(Power);
    };
    Follow(Rig.Face, Home.Face, Mood.Face);
    Follow(Rig.Rim, Home.Rim, Mood.Rim);
    Follow(Rig.Fill, Home.Fill, Mood.Fill);
    Follow(Rig.Bounce, Home.Bounce, Mood.Bounce);
    Rig.Rim->SetLightColor(Mood.RimTint);
    Rig.Bounce->SetLightColor(Mood.BounceTint);
    Rig.Sky->SetIntensity(Mood.Sky);
    Rig.Air->SetFogInscatteringColor(Mood.Air);
    Rig.Air->SetStartDistance(Mood.Veil);
    Rig.Air->SetFogDensity(Mood.Density);
    Rig.Air->SetFogMaxOpacity(Mood.Haze);
    Rig.Air->SetFogCutoffDistance(Mood.Horizon);
}

void Picture(FPostProcessSettings &Out)
{
    Out.bOverride_AutoExposureMethod = true;
    Out.AutoExposureMethod = AEM_Manual;
    Out.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    Out.AutoExposureApplyPhysicalCameraExposure = false;
    Out.bOverride_AutoExposureBias = true;
    Out.AutoExposureBias = 0;
    Out.bOverride_VignetteIntensity = true;
    Out.VignetteIntensity = .28;
    Out.bOverride_DepthOfFieldEnabled = true;
    Out.DepthOfFieldEnabled = true;
    Out.bOverride_DepthOfFieldFocalDistance = true;
    Out.DepthOfFieldFocalDistance = 1576;
    Out.bOverride_DepthOfFieldFstop = true;
    Out.DepthOfFieldFstop = 3.85;
    Out.bOverride_DepthOfFieldSensorWidth = true;
    Out.DepthOfFieldSensorWidth = 85;
    Out.bOverride_ColorSaturation = true;
    Out.ColorSaturation = FVector4(1, 1, 1, .98);
    Out.bOverride_ColorContrast = true;
    Out.ColorContrast = FVector4(1, 1, 1, 1.014);
    Out.bOverride_AmbientOcclusionIntensity = true;
    Out.AmbientOcclusionIntensity = .94f;
    Out.bOverride_AmbientOcclusionRadius = true;
    Out.AmbientOcclusionRadius = 68.f;
    Out.bOverride_BloomIntensity = true;
    Out.BloomIntensity = .161;
    // How much of its own colour a surface passes on.
    Out.bOverride_LumenDiffuseColorBoost = true;
    Out.LumenDiffuseColorBoost = 2;
}

UProceduralMeshComponent *Part(AActor &Stage, bool Shadow)
{
    auto *Made = NewObject<UProceduralMeshComponent>(&Stage);
    Made->SetCastShadow(Shadow);
    Made->SetCastContactShadow(Shadow);
    Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Made->RegisterComponent();
    return Made;
}

UPoseableMeshComponent *Rig(AActor &Stage)
{
    auto *Made = NewObject<UPoseableMeshComponent>(&Stage);
    Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Made->SetLightingChannels(true, true, false);
    Made->SetCastShadow(true);
    Made->SetCastContactShadow(true);
    Made->RegisterComponent();
    return Made;
}
// The Leviathan of the ten encounters has a hide of its own, wet and lit from within.
static bool Wet(const Bestiary::Form &Form)
{
    return Form.Mesh && FCString::Strcmp(Form.Mesh, TEXT("StormLeviathan")) == 0;
}
// The body of the Undying Storm is cloud.
static bool Cloud(const Bestiary::Form &Form)
{
    return Form.Mesh && FCString::Strcmp(Form.Mesh, TEXT("UndyingStorm")) == 0;
}
bool Painted(const Bestiary::Form &Form)
{
    return !Wet(Form) && !Cloud(Form);
}
const TCHAR *Coating(const Bestiary::Form &Form)
{
    return Wet(Form) ? TEXT("M_Hide") : Cloud(Form) ? TEXT("M_Squall") : TEXT("M_Defeat");
}
FSoftObjectPath BodyPath(const Bestiary::Form &Form)
{
    return Form.Mesh ? FSoftObjectPath(FString::Printf(TEXT("/Game/%s/%s.%s"), Wet(Form) ? TEXT("Legends") : TEXT("Figures"), Form.Mesh, Form.Mesh)) : FSoftObjectPath();
}

Set Stock(AActor &Stage, const V &Middle, Props Kept)
{
    auto Load = [](const TCHAR *Name) { return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/%s.%s"), Name, Name)); };
    TMap<Set::EPaint, UMaterialInterface *> Paints = {
        {Set::EPaint::Solid, Load(TEXT("M_Meadow"))}, {Set::EPaint::Living, Kept.Living ? Kept.Living : Load(TEXT("M_Verge"))},
        {Set::EPaint::Glow, Load(TEXT("M_Haze"))},    {Set::EPaint::Shade, Load(TEXT("M_Contact"))},
        {Set::EPaint::Smoke, Load(TEXT("M_Smoke"))},  {Set::EPaint::Flame, Load(TEXT("M_Flame"))},
        {Set::EPaint::Vision, Load(TEXT("M_Vision"))}, {Set::EPaint::Trail, Load(TEXT("M_Trail"))},
        {Set::EPaint::Water, Load(TEXT("M_Sea"))},    {Set::EPaint::Spume, Load(TEXT("M_Spume"))},
        {Set::EPaint::Heaven, Load(TEXT("M_Tempest"))}};
    if (!Kept.Fire)
        Kept.Coats.Add(Kept.Fire = UMaterialInstanceDynamic::Create(Paints[Set::EPaint::Flame], &Stage));
    Set Made;
    Made.Put = [&Stage, Middle, Kept, Paints](Mesh &Shape, Set::EPaint Paint, bool Shadow, FTransform Place) {
        auto *Piece = Part(Stage, Shadow);
        UMaterialInterface *Coat = Paints[Paint];
        Place.AddToTranslation(Middle);
        // Rays that look for bounced light have no use for these, and a sea that
        // moves would be sorted for them again in every picture.
        if (Paint >= Set::EPaint::Water)
            Piece->SetVisibleInRayTracing(false);
        if (Paint == Set::EPaint::Flame || Paint >= Set::EPaint::Vision)
        {
            auto *Own = UMaterialInstanceDynamic::Create(Coat, &Stage);
            Own->SetVectorParameterValue(TEXT("Origin"), FLinearColor(Place.GetLocation()));
            Coat = Own;
            Kept.Coats.Add(Own);
            if (Paint == Set::EPaint::Vision && Kept.Wind)
                Kept.Wind->Samples.Add(Meadow::FSceneWind::FSample{Own, {}});
        }
        Shape.Apply(Piece, Coat, Kept.Fire);
        Piece->SetWorldTransform(Place);
        Kept.Parts.Add(Piece);
        return Piece;
    };
    Made.Creature = [&Stage, Kept, Load](const Bestiary::Form &Form) -> UPoseableMeshComponent * {
        auto *Shape = Form.Mesh ? LoadObject<USkeletalMesh>(nullptr, *BodyPath(Form).ToString()) : nullptr;
        if (!Shape)
            return nullptr;
        auto *Figure = Rig(Stage);
        if (Stage.GetRootComponent())
            Figure->AttachToComponent(Stage.GetRootComponent(), FAttachmentTransformRules::KeepRelativeTransform);
        Figure->SetSkinnedAssetAndUpdate(Shape);
        // It wears what it does on the road. The cut that burns a beast away waits far below.
        const FString Paint = Coating(Form);
        auto *Coat = UMaterialInstanceDynamic::Create(Load(*Paint), &Stage);
        if (Wet(Form))
            // It is laid along a path, and then lies far outside the box it rests in.
            Figure->SetBoundsScale(3.f);
        else if (Painted(Form))
            Coat->SetScalarParameterValue(TEXT("Height"), -100000.f);
        for (int Slot = 0; Slot < Figure->GetNumMaterials(); ++Slot)
            Figure->SetMaterial(Slot, Coat);
        Kept.Coats.Add(Coat);
        Kept.Parts.Add(Figure);
        return Figure;
    };
    Made.Carving = [&Stage, Middle, Kept, Load](const TCHAR *Name, FTransform Place) {
        TArray<TObjectPtr<UActorComponent>> Own;
        Carved::FProp Model;
        Model.Build(&Stage, Own, Load(TEXT("M_Deep")));
        Model.Body->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Deep/%s.%s"), Name, Name)));
        Place.AddToTranslation(Middle);
        Model.Body->SetWorldTransform(Place);
        Model.Body->SetVisibility(true);
        Kept.Coats.Add(Model.Skin());
        Kept.Parts.Add(Model.Body);
        return Model.Body;
    };
    Made.Skin = [](UMeshComponent *Piece) { return Cast<UMaterialInstanceDynamic>(Piece->GetMaterial(0)); };
    Made.Lamp = [&Stage, Kept](V Place, double Radius, FLinearColor Tint, bool Shadow) {
        auto *Lamp = NewObject<UPointLightComponent>(&Stage);
        Lamp->SetMobility(EComponentMobility::Movable);
        Lamp->SetCastShadows(Shadow);
        Lamp->SetSourceRadius(14);
        Lamp->SetAttenuationRadius(Radius);
        Lamp->SetLightColor(Tint);
        Lamp->SetIntensity(0);
        // Scenes move their lamps from the district. A stage somewhere else has its
        // root as far away from there.
        Lamp->SetupAttachment(Stage.GetRootComponent());
        Lamp->SetRelativeLocation(District + Place);
        Lamp->RegisterComponent();
        Kept.Lamps.Add(Lamp);
        return Lamp;
    };
    return Made;
}
} // namespace Cinema

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestWindTest, "Quest.Environment.WindHistory",
                                EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestWindTest::RunTest(const FString &Parameters)
{
    Meadow::FBreezeClock Clock;
    TestEqual(TEXT("First sample"), Clock.Previous(11.f, false, 1), 11.f);
    TestEqual(TEXT("Moving"), Clock.Previous(11.1f, false, 2), 11.f);
    TestEqual(TEXT("Same frame gust"), Clock.Previous(11.2f, false, 2), 11.f);
    TestEqual(TEXT("Held"), Clock.Previous(11.2f, false, 3), 11.2f);
    TestEqual(TEXT("Skipped frame"), Clock.Previous(11.3f, false, 5), 11.3f);
    TestEqual(TEXT("Seek"), Clock.Previous(17.f, false, 6), 17.f);
    TestEqual(TEXT("Rewind"), Clock.Previous(16.9f, false, 7), 16.9f);
    TestEqual(TEXT("Cut"), Clock.Previous(17.f, true, 8), 17.f);
    TestEqual(TEXT("Resume"), Clock.Previous(17.1f, false, 9), 17.f);
    return true;
}
#endif

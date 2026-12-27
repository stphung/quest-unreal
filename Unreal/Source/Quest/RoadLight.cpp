#include "Meadow.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "RenderUtils.h"

namespace
{
// Strength per projected light layer, from trees through passing clouds
// to refracted water. All are fractions of the key, never of the HUD.
// Closed rooms and the archive's self-lit chambers keep their own lights.
FLinearColor Transmission(FIntVector Place, const FString &Name)
{
    if (Place.Z == 2)
        return FLinearColor::Black;
    if (Place.Z == 1)
    {
        if (Name == TEXT("Abyssal Rift"))
            return {.0f, .19f, .47f};
        if (Name == TEXT("Misty Pond") || Name == TEXT("Rushing Creek"))
            return {.49f, .17f, .0f};
        if (Name == TEXT("Moonlit Bay") || Name == TEXT("Storm Reef"))
            return {.0f, .26f, .0f};
        return {.18f, .16f, .0f};
    }
    switch (Place.X)
    {
    case 1:
        return {.52f, .18f, .0f};
    case 2:
        return {.71f, .17f, .0f};
    case 8:
    case 24:
        return {.0f, .19f, .94f};
    case 3:
    case 6:
    case 9:
    case 10:
    case 17:
    case 22:
        return {.0f, .27f, .0f};
    case 27:
        return {.41f, .14f, .0f};
    default:
        return FLinearColor::Black;
    }
}
}

void AMeadowHUD::BreakLight(float Blend)
{
    if (!CanopyShadow)
        return;
    const FLinearColor Weights = FMath::Lerp(Transmission(FromScene, Departed),
                                              Transmission(LastScene, Destination), Blend);
    const bool Open = !Weights.IsAlmostBlack();
    if (Open != bProjectedSun)
    {
        bProjectedSun = Open;
        KeyLight->SetLightFunctionMaterial(Open ? CanopyShadow.Get() : nullptr);
    }
    if (Open)
    {
        CanopyShadow->SetScalarParameterValue(TEXT("BreezeSeconds"), Clock);
        CanopyShadow->SetVectorParameterValue(TEXT("BranchCloudWater"), Weights);
    }
}

void AMeadowHUD::SwitchSetCamera(ACameraActor *NextCamera)
{
    // UE 5.9 procedural sections can report IsValid() after their ray tracing
    // geometry was evicted. Refresh live proxies at the cut. Even a direct
    // cut between sets (Deep to flight) can bring road meshes back into range.
    if (IsRayTracingEnabled() && PlayerOwner->GetViewTarget() != NextCamera)
    {
        TInlineComponentArray<UProceduralMeshComponent *> Parts(Stage);
        for (auto *Part : Parts)
            if (Part->IsRenderStateCreated() && Part->IsVisible() && !Part->bHiddenInGame &&
                Part->bVisibleInRayTracing && Part->GetNumSections() > 0)
                Part->MarkRenderStateDirty();
    }
    PlayerOwner->SetViewTarget(NextCamera);
}

void AMeadowHUD::FollowRoad()
{
    // The gallery already tracks the party. On a road, pan with the
    // traveler's stride using real foreground/background parallax, then
    // hold a rock-steady frame for the fight. The jump between the two
    // offsets is covered by the same fully dark frame as the set change.
    if (InAisle() || Travel >= 1.f || Travel <= 0.f || WalkPath.Room)
        return;
    const FVector Offset = WalkPath.Offset(Travel);
    const double Follow = 1. - FocusAmount;
    const double Pan = FMath::Clamp(Offset.Y * .159, -46., 46.) * Follow;
    const double Dolly = FMath::Clamp(Offset.X * .133, -34., 34.) * Follow;
    RoadCamera->AddActorWorldOffset(FVector(Dolly, Pan, -.137 * Dolly));
    auto &Focus = RoadCamera->GetCameraComponent()->PostProcessSettings.DepthOfFieldFocalDistance;
    Focus += float(FMath::Clamp(Offset.X * .61, -112., 178.) * Follow - Dolly);
}

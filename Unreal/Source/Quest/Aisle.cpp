#include "Meadow.h"
#include "Preferences.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"

namespace
{
// Place the connected gallery well away from the chamber and menu sets.
// Fixed in world space. Only recycle a bay far outside the camera frustum.
const FVector Origin(0, -50000, -3);
constexpr int BayCount = 8;
constexpr double BayLength = 560;
} // namespace

FVector AMeadowHUD::AislePosition() const
{
    return Origin + FVector(0, WalkPath.Far / WalkPath.Strides * (AisleSteps - WalkPath.Strides * .5), 0);
}

void AMeadowHUD::AisleView(bool Active)
{
    if (!Active)
    {
        for (auto &Piece : AisleStone)
            Piece->SetVisibility(false);
        for (auto &Piece : AisleMist)
            Piece->SetVisibility(false);
        for (auto &Light : AisleLights)
            Light->SetVisibility(false);
        RoadCamera->SetActorRotation(FRotator(-9, 0, 0));
        return;
    }
    const FVector Feet = AislePosition();
    const double Distance = Feet.Y - Origin.Y;
    const int Nearest = FMath::RoundToInt(Distance / BayLength);
    if (AisleStone.IsEmpty())
    {
        for (int I = 0; I < BayCount; ++I)
        {
            Meadow::Mesh Wall(false), Fog(false);
            Meadow::Cloister(Wall, Fog, I);
            Wall.Apply(AisleStone.Add_GetRef(MakePart()), Surface);
            Fog.Apply(AisleMist.Add_GetRef(MakePart(false)), Haze, WorldFire);
            auto *Lamp = NewObject<UPointLightComponent>(Stage);
            Lamp->SetMobility(EComponentMobility::Movable);
            Lamp->SetLightColor({1.f, .37f, .089f});
            Lamp->SetSourceRadius(41);
            Lamp->SetAttenuationRadius(506);
            Lamp->SetSpecularScale(.28f);
            Lamp->SetCastShadows(false);
            Lamp->RegisterComponent();
            AisleLights.Add(Lamp);
        }
    }
    for (int I = Nearest - 2; I < Nearest + BayCount - 2; ++I)
    {
        const int Index = (I + BayCount) % BayCount;
        const FVector Base(Origin.X, Origin.Y + BayLength * I, 0);
        for (auto *Piece : {AisleStone[Index].Get(), AisleMist[Index].Get()})
        {
            Piece->SetWorldLocation(Base);
            Piece->SetVisibility(true);
        }
        auto &Light = AisleLights[Index];
        Light->SetWorldLocation(Base + FVector(211, -156, 224));
        Light->SetIntensity(10700 + (QuestPreferences::ReducedMotion() ? 0. : 680 * sin(5.7 * Clock + Index * .7)));
        Light->SetVisibility(true);
    }
    // Let the traveller cross the first stretch of floor in frame
    // before the tracking camera settles into the same pace.
    const double Lead = 236. - 210. * FMath::SmoothStep(-64., 475., Distance);
    const auto Eye = Feet + FVector(-1200, -865 + Lead, 390);
    RoadCamera->SetActorLocationAndRotation(Eye, FRotator(-11.67, 36., 0));
    RoadCamera->GetCameraComponent()->PostProcessSettings.DepthOfFieldFocalDistance = (Eye - Feet).Size();
}

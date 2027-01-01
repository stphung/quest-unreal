#include "Meadow.h"
#include "NiagaraComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace Meadow
{
void ContactPoints(Mesh &M, const Bestiary::Form &Shape, USkeletalMeshComponent *Rig)
{
    // Feet in the reference pose have the correct spacing for their species.
    // Feather the larger contact disk into the shadow from the actual rig.
    const double Span = FMath::Clamp(Shape.Span, 84., 224.);
    M.GroundShade(0, 4, Span * .76, Span * 1.14, Shape.Lift > 0 ? .51 : .72);
    if (Shape.Lift > 0 || Rig->GetBoneIndex(TEXT("Vortex")) != INDEX_NONE ||
        Rig->GetBoneIndex(TEXT("Mantle")) != INDEX_NONE)
        return;
    for (const auto &P : Bestiary::Feet(Rig))
        M.GroundShade(P.X, P.Y, 32, 36, .78);
}
} // namespace Meadow

// Retain the outgoing skeleton even if the next encounter has the same name.
// Its clock belongs to this actor, so a new arrival cannot restart its pose.
void AMeadowHUD::RetireEnemy(bool Defeated)
{
    if (!BeastRig->IsVisible() || !BeastRig->GetSkinnedAsset())
        return;
    Dispersing = Defeated;
    if (Defeated && !EnemyBar.Name.IsEmpty() && EnemyBar.Name == Model)
    {
        // A defeated opponent can be followed immediately by another
        // with the same name. The event, not a name change, ends its bar.
        EnemyBar.Current = 0.;
        EnemyBar.Defeated = true;
    }
    Swap(FallenRig, BeastRig);
    Swap(FallenShade, EnemyShade);
    FallShade = FallenShade->GetComponentScale();
    FallBase = FallenRig->GetComponentTransform();
    PastShape = Shape;
    PastCue = LiveCue;
    FallTime = Clock;
    if (Defeated && FallenRig->GetMaterial(0) == EnemySkin)
        Swap(EnemySkin, Ashes);
}

void AMeadowHUD::UpdateEnemyBar()
{
    // A rapid kill can put the next opponent in the snapshot while the
    // previous one is still falling. Wait for the new torso to cross
    // the edge of this camera. A quicker approach needs a shorter handoff.
    float Entrance = 1.f;
    if (BeastRig->IsVisible() && LiveCue.Approach > 0.)
    {
        const FVector Chest = BeastRig->GetComponentLocation() + FVector(0, 0, 96 * LiveCue.Size);
        const FVector P = RoadCamera->GetActorTransform().InverseTransformPosition(Chest);
        const double Half = P.X * FMath::Tan(FMath::DegreesToRadians(
            double(RoadCamera->GetCameraComponent()->FieldOfView) * .5));
        const double Span = .54 * Shape.Span * LiveCue.Size;
        Entrance = FMath::SmoothStep(-Span, Span, Half - P.Y);
    }
    float Opacity = Entrance;
    if (Dispersing && PastShape.Mesh && !AtRoster && Travel >= 1 && !Run.Object(TEXT("fish")))
    {
        const float Change = BeastRig->IsVisible() ? Entrance
                            : FMath::SmoothStep(.24f, .52f, float(Clock - FallTime));
        if (EnemyBar.Defeated && Change < .5f)
        {
            EnemyBar.Opacity = 1.f - 1.4f * Change;
            return;
        }
        Opacity = .30f + .70f * FMath::Max(0.f, 2.f * Change - 1.f);
    }
    // Its health is Quest's to tell. A guardian on its way has none yet.
    if (Model.IsEmpty() || Run.Text(TEXT("enemy")).IsEmpty())
    {
        EnemyBar = {};
        return;
    }
    EnemyBar = {Model, Run.Frame->GetNumberField(TEXT("life")),
                Run.Frame->GetNumberField(TEXT("maxLife")), Opacity, false};
}

void AMeadowHUD::FadeEnemy()
{
    const float Elapsed = Clock - FallTime;
    const bool Leaving = !Dispersing && Travel < 1;
    const bool Showing = PastShape.Mesh && (Dispersing ? Elapsed < Dispersal
                                            : Leaving  ? !OnLocation
                                                       : Elapsed < .59f);
    FallenRig->SetVisibility(Showing);
    FallenShade->SetVisibility(Showing);
    SampleEmbers(Dispersing && Showing, Elapsed);
    if (!Showing)
    {
        if (FallenRig->GetSkinnedAsset())
            Bestiary::ReleaseRig(FallenRig);
        PastShape = {};
        return;
    }
    Bestiary::Cue Next = PastCue;
    Next.Clock = Clock;
    Next.HurtTime += Clock - PastCue.Clock;
    Next.HitTime = Dispersing ? ContactTime + Elapsed : PastCue.HitTime + Clock - PastCue.Clock;
    Next.Approach *= 1. - FMath::SmoothStep(0., .28, Clock - PastCue.Clock);
    if (!Dispersing)
    {
        // The guardian keeps its ground. Let its last attack and feet
        // settle in the original light until that room goes out of view.
        const double T = Leaving ? 0 : FMath::SmoothStep(0.f,.57f,Elapsed);
        Next.Approach += T;
        Bestiary::Animate(FallenRig, PastShape, Next);
        const FVector Position = FallenRig->GetComponentLocation() + FVector(0, 35 * T, 0.);
        FallenRig->SetWorldLocation(Position);
        FallenShade->SetWorldLocation({Position.X, Position.Y, -2.1});
        FallenShade->SetWorldScale3D(FallShade * (1 - T));
        return;
    }
    const float T = FMath::SmoothStep(0.f, Dispersal, Elapsed);
    const float Recoil = FMath::SmoothStep(0.f, .22f, Elapsed);
    const float Height = -65 + 405 * T;
    if (auto *Burning = Cast<UMaterialInstanceDynamic>(FallenRig->GetMaterial(0)))
        Burning->SetScalarParameterValue(TEXT("Height"), Height);
    Next.Fall = Elapsed;
    Bestiary::Animate(FallenRig, PastShape, Next);
    const FVector Position =
        FallenRig->GetComponentLocation() + FVector(0, 27 * Recoil + 19 * T, 11 * Recoil - 34 * T);
    const auto Roll = FRotator(0, 0, 5 * Recoil + 15 * T).Quaternion() * FallBase.GetRotation();
    FallenRig->SetWorldLocationAndRotation(Position, Roll);
    FallenShade->SetWorldLocation({0, Position.Y, -2.1});
    FallenShade->SetWorldScale3D(FallShade * FVector(1 - T, 1 - T, 1));
    Embers->SetWorldLocation({-39, Position.Y, 0});
}

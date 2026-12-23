#include "Meadow.h"
#include "Components/PoseableMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace Meadow
{
void ContactPoints(Mesh &M, const Bestiary::Form &Shape, UPoseableMeshComponent *Rig)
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
    Swap(FallenRig, BeastRig);
    Swap(FallenShade, EnemyShade);
    FallShade = FallenShade->GetComponentScale();
    FallBase = FallenRig->GetComponentTransform();
    PastShape = Shape;
    PastCue = LiveCue;
    FallTime = Clock;
    if (Defeated)
        Swap(EnemySkin, Ashes);
}

void AMeadowHUD::FadeEnemy()
{
    const float Elapsed = Clock - FallTime;
    const bool Leaving = !Dispersing && Travel < 1;
    const bool Showing = PastShape.Mesh && (Dispersing ? Elapsed < .65f
                                            : Leaving  ? !OnLocation
                                                       : Elapsed < .59f);
    FallenRig->SetVisibility(Showing);
    FallenShade->SetVisibility(Showing);
    Embers->SetVisibility(Dispersing && Showing && Elapsed > 0);
    if (!Showing)
    {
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
    const float T = FMath::SmoothStep(0.f, .65f, Elapsed);
    const float Recoil = FMath::SmoothStep(0.f, .22f, Elapsed);
    const float Height = -65 + 405 * T;
    Ashes->SetScalarParameterValue(TEXT("Height"), Height);
    Next.Fall = Elapsed;
    Bestiary::Animate(FallenRig, PastShape, Next);
    const FVector Position =
        FallenRig->GetComponentLocation() + FVector(0, 27 * Recoil + 19 * T, 11 * Recoil - 34 * T);
    const auto Roll = FRotator(0, 0, 5 * Recoil + 15 * T).Quaternion() * FallBase.GetRotation();
    FallenRig->SetWorldLocationAndRotation(Position, Roll);
    FallenShade->SetWorldLocation({0, Position.Y, -2.1});
    FallenShade->SetWorldScale3D(FallShade * FVector(1 - T, 1 - T, 1));
    Embers->SetWorldLocation({-39, Position.Y + 45 * T, Height * .7 + 27});
    Embers->SetWorldScale3D(FVector((1 - T) * Recoil));
}

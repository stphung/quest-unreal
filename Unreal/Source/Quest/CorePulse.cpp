#include "Meadow.h"
#include "NiagaraComponent.h"
#include "Preferences.h"
#include "Taproot.h"
#include "Camera/CameraActor.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

// A Power Core has paid. Far below the road it beats once, and a ring of its
// light runs through the ground around the hero. That is all: the camera, the
// fight and the keys never notice, and what was paid is in the log as always.
static constexpr double PulseLasts = 2.1, PulsePatience = 120.;

// It waits for a quiet moment, and several that came meanwhile are still one.
void AMeadowHUD::TickCores()
{
    const auto Paid = Arrival::Told(Run.Frame, TEXT("CorePayout"));
    if (Paid.Number != CoreSeen)
    {
        // What was paid while nobody stood on the road is no news.
        if (Paid.Number && !AtRoster && !Reviewing)
        {
            CoreDue = Clock;
            const auto *Core = Taproot::CoreAt(Paid.Zone);
            CoreTint = Trials::Dye(Core ? Core->Color : 0xffb259);
        }
        CoreSeen = Paid.Number;
    }
    const bool Hidden = Film || DeparturePlayer || AtRoster || AtDeep || BoardCoversWorld();
    const bool Quiet = !Hidden && !Sheet && !Run.Object(TEXT("panel")) && !Run.Flag(TEXT("realtime")) && Run.Text(TEXT("enemy")).IsEmpty() && !GateGuard.Coming && OnLocation && Travel >= 1.f && WorldFade < .05f;
    if (CoreDue >= 0. && (Quiet || Clock - CoreDue > PulsePatience))
    {
        CoreBeat = Quiet ? double(Clock) : CoreBeat;
        CoreDue = -1.;
    }
    const double Age = Clock - CoreBeat;
    const bool Lit = Age >= 0. && Age < PulseLasts && !Hidden;
    if (!CorePart)
    {
        if (!Lit)
            return;
        CorePart = MakePart(false);
        CoreCoat = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/M_Trail.M_Trail")), this);
        CoreCoat->SetScalarParameterValue(TEXT("Reach"), 1000.f);
        CoreLamp = NewObject<UPointLightComponent>(Stage);
        CoreLamp->SetMobility(EComponentMobility::Movable);
        CoreLamp->SetCastShadows(false);
        CoreLamp->SetSourceRadius(30);
        CoreLamp->SetAttenuationRadius(620);
        CoreLamp->RegisterComponent();
    }
    CorePart->SetVisibility(Lit);
    CoreLamp->SetVisibility(Lit);
    using Meadow::V;
    const V Feet = V(FVector2D(FootShade->GetComponentLocation()), 0.);
    const bool Calm = QuestPreferences::ReducedMotion();
    // Light that seeps up out of the ground around the boots.
    if (Lit && !Calm)
    {
        Arrival::Stir Seep;
        Seep.At = CoreBeat;
        Seep.Place = Feet;
        Seep.Kind = Arrival::EStir::Seep;
        Seep.Dust = 26;
        Seep.Seed = 7;
        Seep.Body = 1.;
        Seep.Dye = CoreTint;
        CoreSmoke->SetVectorParameterValue(TEXT("Lit"), FLinearColor(9.f, 9.f, 9.f));
        SampleStir(CoreMotes, Seep);
    }
    else if (CoreMotes->IsActive())
        CoreMotes->DeactivateImmediate();
    if (!Lit)
        return;
    Meadow::Mesh M(false);
    const double U = Age / PulseLasts, Glow = FMath::SmoothStep(0., .16, U) * FMath::Square(1. - U);
    Meadow::Finish Paint(0xffffff, 1., 0., 0.);
    Paint.Color = CoreTint;
    auto Ring = [&](double Radius, double Half, double Power, double Lift) {
        constexpr int Steps = 72;
        Paint.Glow = float(Power);
        for (int I = 0; I < Steps; ++I)
        {
            const double A = I * UE_DOUBLE_TWO_PI / Steps, B = (I + 1) * UE_DOUBLE_TWO_PI / Steps;
            const V P(cos(A), sin(A), 0.), Q(cos(B), sin(B), 0.);
            // Not a perfect circle. The ground takes it a little farther here than there.
            const double From = Radius * (1. + .035 * sin(5. * A + 1.)), To = Radius * (1. + .035 * sin(5. * B + 1.));
            M.Ribbon(Feet + P * From + V(0., 0., Lift), Feet + Q * To + V(0., 0., Lift), P * Half, Q * Half, 0., 0., Paint);
        }
    };
    const double Out = Calm ? .5 : 1. - FMath::Square(1. - U), Late = Calm ? .3 : FMath::Max(0., 1. - FMath::Square(1.12 - U));
    Ring(34. + 235. * Out, 9. + 16. * Out, Glow, 3.);
    Ring(34. + 235. * Out, 46. + 40. * Out, .3 * Glow, 2.);
    Ring(20. + 120. * Late, 7. + 9. * Late, .5 * Glow, 4.);
    M.Apply(CorePart, CoreCoat);
    CoreCoat->SetScalarParameterValue(TEXT("BreezeSeconds"), Calm ? 0.f : float(Clock));
    // Its bounce off the grass and the hero comes from the light itself.
    CoreLamp->SetWorldLocation(Feet + V(-46., 10., 34.));
    CoreLamp->SetLightColor(CoreTint);
    CoreLamp->SetIntensity(4600. * Glow);
}

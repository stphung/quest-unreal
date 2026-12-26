#include "Meadow.h"
#include "MeadowMesh.h"
#include "Preferences.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

// A Power Core has paid. Far below the road it beats once, and a ring of its
// light runs through the ground around the hero. That is all: the camera, the
// fight and the keys never notice, and what was paid is in the log as always.
namespace
{
constexpr double Beat = 2.1, Patience = 120.;

// The colour that each Core has in the scene of its region.
FLinearColor CoreGlow(const FString &Name)
{
    static const TMap<FString, FLinearColor> Known = {{TEXT("Red Fault"), {1.f, .33f, .08f}},     {TEXT("Mirror Scar"), {.34f, .62f, 1.f}},
                                                      {TEXT("Black Mouth"), {.50f, .20f, 1.f}},   {TEXT("Hollow Throne"), {1.f, .66f, .26f}},
                                                      {TEXT("Wailing Reach"), {.36f, 1.f, .74f}}, {TEXT("Origin Wound"), {1.f, .70f, .34f}}};
    const auto *Found = Known.Find(Name);
    return Found ? *Found : FLinearColor(1.f, .7f, .35f);
}
} // namespace

// It waits for a quiet moment, and several that came meanwhile are still one.
void AMeadowHUD::TickCores()
{
    const Trials::View *Now = nullptr;
    if (Run.Frame && Run.Frame->TryGetObjectField(TEXT("moments"), Now))
    {
        const auto &Paid = (*Now)->GetArrayField(TEXT("core"));
        const int Times = int(Paid[0]->AsNumber());
        // What was paid before this hero stepped onto the road is no news.
        if (CoresSeen >= 0 && Times != CoresSeen && !AtRoster)
        {
            CoreDue = Clock;
            CoreTint = CoreGlow(Paid[1]->AsString());
        }
        CoresSeen = Times;
    }
    const bool Quiet = !Film && !DeparturePlayer && !Sheet && !AtRoster && !Run.Object(TEXT("panel")) && !Run.Flag(TEXT("realtime")) &&
                       Run.Text(TEXT("enemy")).IsEmpty() && WorldFade < .05f;
    if (CoreDue >= 0. && (Quiet || Clock - CoreDue > Patience))
    {
        CoreAt = Quiet ? double(Clock) : CoreAt;
        CoreDue = -1.;
    }
    const double Age = Clock - CoreAt;
    const bool Lit = Age >= 0. && Age < Beat && !Film && !DeparturePlayer;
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
    if (!Lit)
        return;
    using Meadow::V;
    Meadow::Mesh M(false);
    const V Feet = FootShade->GetComponentLocation() + V(0., -131., 0.);
    const bool Still = QuestPreferences::ReducedMotion();
    const double U = Age / Beat, Glow = FMath::SmoothStep(0., .16, U) * FMath::Square(1. - U);
    Meadow::Finish Dye(0xffffff, 1., 0., 0.);
    Dye.Color = CoreTint;
    auto Ring = [&](double Radius, double Half, double Power, double Lift) {
        constexpr int Steps = 72;
        Dye.Glow = float(Power);
        for (int I = 0; I < Steps; ++I)
        {
            const double A = I * UE_DOUBLE_TWO_PI / Steps, B = (I + 1) * UE_DOUBLE_TWO_PI / Steps;
            const V P(cos(A), sin(A), 0.), Q(cos(B), sin(B), 0.);
            // Not a perfect circle. The ground takes it a little farther here than there.
            const double Ra = Radius * (1. + .035 * sin(5. * A + 1.)), Rb = Radius * (1. + .035 * sin(5. * B + 1.));
            M.Ribbon(Feet + P * Ra + V(0., 0., Lift), Feet + Q * Rb + V(0., 0., Lift), P * Half, Q * Half, 0., 0., Dye);
        }
    };
    const double Run1 = Still ? .5 : 1. - FMath::Square(1. - U), Run2 = Still ? .3 : FMath::Max(0., 1. - FMath::Square(1.12 - U));
    Ring(34. + 235. * Run1, 9. + 16. * Run1, 1. * Glow, 3.);
    Ring(34. + 235. * Run1, 46. + 40. * Run1, .3 * Glow, 2.);
    Ring(20. + 120. * Run2, 7. + 9. * Run2, .5 * Glow, 4.);
    // Light that seeps up out of the ground around the boots.
    if (!Still)
        for (int I = 0; I < 26; ++I)
        {
            const double A = I * 2.4, R = 26. + 7. * (I % 9) + 40. * U, Start = .02 * (I % 11), Life = .5 + .03 * (I % 7), W = (U - Start) / Life;
            if (W <= 0. || W >= 1.)
                continue;
            const V P = Feet + V(cos(A) * R, sin(A) * R, 6. + 105. * W * (.6 + .05 * (I % 9)));
            Dye.Glow = float(2.2 * sin(UE_DOUBLE_PI * W));
            M.Ribbon(P, P + V(0., 0., 7. + 8. * (1. - W)), V(0., 1.1, 0.), V(0., .5, 0.), 0., 0., Dye);
        }
    M.Apply(CorePart, CoreCoat);
    CoreCoat->SetScalarParameterValue(TEXT("BreezeSeconds"), Clock);
    // Its bounce off the grass and the hero comes from the light itself.
    CoreLamp->SetWorldLocation(Feet + V(-46., 10., 34.));
    CoreLamp->SetLightColor(CoreTint);
    CoreLamp->SetIntensity(4600. * Glow);
}

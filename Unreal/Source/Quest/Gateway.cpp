#include "Depths.h"
#include "Async/ParallelFor.h"
#include "Components/PointLightComponent.h"
#include "LoomWorks.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "QuestLandscape.h"

namespace Cinema
{
void GatewayScore(TArray<int16> &Samples, double End, double Touch, const TArray<double> &Steps);

namespace
{
constexpr double Gate = 3.15, Hall = 6.6, TouchAt = 17.1, End = 41.2;
constexpr double Cycle = UE_DOUBLE_PI * 2.;
const V East(1., 0., 0.), AcrossHall(0., 1., 0.), High(0., 0., 1.);
using Paint = Set::EPaint;

// All the underground scenery lives here. Nothing on the other side
// needs to know more than the instant the camera leaves the shaft.
struct LastCore
{
    Mesh Cage{false}, Coal{false}, Shaft{false}, Chains{false}, GateStone[2]{Mesh(false), Mesh(false)};
    Mesh Ground{false}, Vista{false}, Dust{false}, Mist{false};
    UProceduralMeshComponent *Ribs{}, *Fire{}, *Door[2]{};
    UMaterialInstanceDynamic *Heart{}, *Crust{}, *Skin[2]{};
    TArray<UProceduralMeshComponent *> Well, Opening;
    UPointLightComponent *Flare{}, *Seam{};
    const V Down = V(0., 0., -11000.);
    const V Wound = V(0., 0., -18500.);

    void Draft()
    {
        CoreCage(Cage);
        const Finish Iron(0x49404a, .46, .78, 0.), Black(0x211723, .64, .22, 0.);
        for (int I = 0; I < 5; ++I)
        {
            double A = I * Cycle / 5. + .39;
            const V Radial(cos(A), sin(A), 0.);
            Chain(Chains, Radial * 110. + High * 403., Radial * 2170. + High * 1800., 152., 41., Iron);
        }
        // A broken shell of basalt, the pulse showing through the long cracks.
        Coal.Patch(99, 51, [&](int I, int J) -> Mesh::PatchSample {
            double A = Cycle * I / 98., B = .5 * Cycle * (J / 50. - .5);
            V N(cos(A) * cos(B), sin(A) * cos(B), sin(B));
            double Groove = FMath::Square(sin(A * 6. + .8 * sin(5. * B)));
            double R = 201. + 12. * Fractal(N * 3., 3) + 26. * Groove;
            return {N * R + High * (66. * N.Z + 55.), N, Heated(Black, .77 + .23 * (1. - Groove), .16 + .4 * Groove)};
        });
        for (int K = 0; K < 37; ++K)
        {
            double A = K * 2.399, B = -.97 + .056 * K;
            V N(cos(A) * cos(B), sin(A) * cos(B), sin(B));
            Rubble(Cage, N * 241. + High * (68. * N.Z + 55.), V(32., 32., 62.), Black, K + 451, 0., 7);
        }
        Rockface Rock;
        Rock.Heat = [](const V &P, double Crack) { return FVector2D(.72 * Crack, 1.46 + P.Z * .00045); };
        Cliff(Shaft, 172, 84, [](double U, double W) {
            return V(2280. * cos(Cycle * U), 2280. * sin(Cycle * U), -1480. + W * 3600.);
        }, Rock, V::ZeroVector);
        for (int I = 0; I < 2; ++I)
        {
            int S = I * 2 - 1;
            Mesh &Leaf = GateStone[I];
            Rock.Seed = 341 + I;
            Rock.Depth = 24.;
            Rock.Heat = [](const V &P, double Crack) {
                return FVector2D(.74 * Crack * (1. - Ease(FMath::Abs(P.Y), 50., 520.)), Gate + .001 * FMath::Abs(P.Y));
            };
            Cliff(Leaf, 75, 87, [S](double U, double W) { return V(0., S * U * 1020., W * 1880. - 650.); }, Rock, -East * 500.);
            for (int J = 0; J < 8; ++J)
                Ashlar(Leaf, V(-31., S * 63., J * 191. - 362.), East * 51., AcrossHall * 61., High * 95.,
                       Heated(Iron, .16, Gate + .05 * J), 38 + J);
            for (double Z : {-24., 514.})
                Chain(Leaf, V(-107., S * 55., Z), V(-95., S * 790., Z + 264.), 90., 33., Iron);
        }
        Meadow::Country::Build(Ground, Vista, Dust, Mist, 30, 1);
    }

    void Raise(Set &Stage)
    {
        auto Lower = [&](Mesh &M, Paint Coat, bool Shade) {
            return Well.Add_GetRef(Stage.Put(M, Coat, Shade, FTransform(Down)));
        };
        Ribs = Lower(Cage, Paint::Solid, true);
        Fire = Lower(Coal, Paint::Magma, false);
        Heart = Stage.Skin(Fire);
        Crust = Stage.Skin(Lower(Shaft, Paint::Magma, false));
        Lower(Chains, Paint::Solid, true);
        for (int I = 0; I < 2; ++I)
        {
            Door[I] = Stage.Put(GateStone[I], Paint::Magma, true, FTransform(Wound));
            Skin[I] = Stage.Skin(Door[I]);
            Opening.Add(Door[I]);
        }
        FTransform Land(Wound + East * 440.);
        Opening.Add(Stage.Put(Ground, Paint::Living, true, Land));
        Opening.Add(Stage.Put(Vista, Paint::Solid, false, Land));
        Opening.Add(Stage.Put(Dust, Paint::Living, false, Land));
        Opening.Add(Stage.Put(Mist, Paint::Glow, false, Land));
        Flare = Stage.Lamp(Down, 3300., Finish(0xff562c).Color, true);
        Flare->SetSourceRadius(138.f);
        Seam = Stage.Lamp(Wound + V(-169., 0., 220.), 1240., Finish(0xff4435).Color, true);
        Seam->SetSourceRadius(67.f);
    }

    void Play(double T, Shot &Out)
    {
        const bool Core = T < Gate;
        for (auto *Part : Well) Part->SetVisibility(Core);
        for (auto *Part : Opening) Part->SetVisibility(!Core && T < Hall);
        Flare->SetVisibility(Core);
        Seam->SetVisibility(!Core && T < Hall);
        if (T >= Hall) return;
        Out.Hero.Feet = V(-10000., 0., 0.);
        Out.Light.SunTint = Finish(0xff947a).Color;
        Out.Light.Sun = 1.85;
        Out.Light.Air = Finish(Core ? 0x702436 : 0x3d233b).Color;
        Out.Light.Veil = 490.;
        Out.Light.Density = Core ? .055 : .028;
        if (Core)
        {
            const double U = Ease(T, 0., Gate);
            const double Pulse = .09 + .61 * Swell(T, .13, .64, .79, 1.39) + Ease(T, 1.4, 1.78);
            Out.Cut = 1;
            Out.Camera = {Down + V(-1380. - 459. * U, -430. + 969. * U, 98. + 571. * U), Down + High * 62., 54., 0., 6., -7. + 9. * U};
            Heart->SetScalarParameterValue(TEXT("Reach"), T);
            Heart->SetScalarParameterValue(TEXT("Heat"), .51 + .62 * Pulse);
            Heart->SetScalarParameterValue(TEXT("Power"), .39 + 1.38 * Pulse);
            Heart->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
            Crust->SetScalarParameterValue(TEXT("Reach"), T);
            Crust->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
            Ribs->SetRelativeRotation(FRotator(0., -7. * T, 0.));
            Fire->SetRelativeRotation(FRotator(0., 14. * T + 19. * U, 0.));
            Flare->SetIntensity(2.4e6 * Pulse);
            return;
        }
        Out.Cut = 2;
        const double Open = Ease(T, 3.62, 5.93), Pass = Ease(T, Gate, Hall + .41);
        Out.Camera = {Wound + V(-1110. + Pass * 1410., 35. - 48. * Pass, 156. + 59. * Pass), Wound + V(1930., -36., 298.), 62. - 8. * Pass, 0., 8.};
        for (int I = 0; I < 2; ++I)
        {
            Skin[I]->SetScalarParameterValue(TEXT("Reach"), T);
            Skin[I]->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
            Door[I]->SetWorldLocation(District + Wound + AcrossHall * ((2 * I - 1) * 592. * Open));
        }
        Seam->SetIntensity(172000. * Swell(T, Gate, 3.69, 3.98, 5.02));
    }
};

struct Discovery final : Film
{
    LastCore Below;
    LoomWorks Machine;
    Measure Fit{Meadow::Outfit().Body};
    Mesh Roof{false}, Chains{false};
    UProceduralMeshComponent *Vault{}, *Links{}, *Dust{};
    double Length() const override { return End; }
    const TCHAR *Title() const override { return TEXT("The Loom of Worlds"); }
    double TitleAt() const override { return 34.62; }
    TConstArrayView<Caption> Captions() const override { return {}; }
    void Cast(const Role &Who) override { Fit = Measure(Who.Now.Body); }

    // Up the left aisle to Ember. There is room to pass between the
    // foundations of the empty spindles and the first inlaid line.
    static double Left(double T)
    {
        const double Remain = FMath::Max(0., 14.6 - T);
        return 117. * (Remain > 1.2 ? Remain - .6 : Remain * Remain / 2.4);
    }
    void Draft() override
    {
        ParallelFor(4, [&](int I) {
            if (I == 0) Below.Draft();
            else if (I == 1) Machine.Draft(0, 0xff8c16);
            else if (I == 2)
            {
                TArray<double> Steps;
                for (double D = 22.; D < Left(Hall); D += Actor::StepLength * .5)
                    Steps.Add(14.6 - (D < 70.2 ? sqrt(D * 2.4 / 117.) : D / 117. + .6));
                Steps.Append({18.18, 18.86, 19.62, 22.63, 23.21, 23.5, 24.16, 24.76, 25.36, 25.96, 26.56, 27.16, 27.76});
                GatewayScore(Sound, End, TouchAt, Steps);
            }
            else
            {
                Rockface Rock;
                Rock.Depth = 244.;
                Rock.Pale = Finish(0x525564);
                Rock.Dark = Finish(0x1b1925);
                Rock.Block = 384.;
                Cliff(Roof, 220, 79, [](double U, double W) {
                    double A = Cycle * U;
                    return V(2400. * cos(A), 2260. * sin(A), -1170. + 4350. * W);
                }, Rock, V::ZeroVector);
                const Finish Iron(0x474251, .47, .72, 0.);
                for (int S : {-1, 1})
                    for (int J = 0; J < 4; ++J)
                    {
                        V Pin(530. - J * 514., S * 1210., 1200. - J * 45.);
                        Chain(Chains, Pin, V(1380., S * 882., 2061.), 368. + 41. * J, 32., Iron);
                        Chain(Chains, Pin, Pin + V(346., S * 435., -1830.), 36., 33., Iron);
                    }
            }
        });
    }

    void Raise(Set &Stage) override
    {
        Below.Raise(Stage);
        Machine.Raise(Stage);
        Vault = Stage.Put(Roof, Paint::Magma, false, FTransform::Identity);
        Links = Stage.Put(Chains, Paint::Solid, false, FTransform::Identity);
        Mesh Empty(false);
        Dust = Stage.Put(Empty, Paint::Glow, false, FTransform::Identity);
    }

    V Contact() const { return V(127., -708., 190. + Fit.Taller); }
    V Mark() const { return V(127. - 68. * Fit.Reach, -677. + 7. * Fit.Broad, 0.); }

    void Approach(double T, Actor &A) const
    {
        const double U = T - TouchAt, Breath = sin(T * 2.74);
        const double Reach = Swell(T, 15.02, 17.07, 17.43, 18.7);
        const double Shy = Swell(T, 15.41, 16.22, 16.34, 17.);
        const double Brush = Swell(T, 16.19, 17.1, 17.22, 17.88);
        const double Blow = Swell(U, .44, .91, 1.08, 2.29);
        const double Stoop = Swell(U, .85, 1.53, 1.71, 2.92);
        const double Back = Track(T, {{17.46, 0.}, {18.24, 42.}, {18.91, 94.}, {19.68, 119.}});
        const double Turn = Ease(T, 22.19, 24.);
        const double Away = Ease(T, 27.58, 29.67);
        const double Walk = FMath::Clamp((T - 23.26) / 4.8, 0., 1.);
        const double Distance = 4. * Actor::StepLength * Walk;
        V Here = Mark() - East * (Left(T) + Back);
        A.Feet = Here + V(-.23, .9732, 0.) * Distance;
        A.Heading = 103.3 * Turn - 96. * Away;
        A.Stow = 1.;
        A.Walk = Ease(14.6 - T, 0., 1.) + Swell(T, 23.2, 23.74, 27.55, 28.19);
        A.Steps = 100. - Left(T) / Actor::StepLength + 4. * Walk;
        const double Beat = sin(A.Steps * Cycle) * A.Walk;
        A.Left.On = A.Right.On = Swell(T, 14., 14.91, 22.89, 23.32);
        A.Left.At = Mark() + V(8., -19., 0.);
        A.Right.At = Mark() + V(-9., 19., 0.);
        Stride(A.Right, T, 17.6, 18.18, Mark() + V(-68., 37., 0.), 22., -6.);
        Stride(A.Left, T, 18.27, 18.86, Mark() + V(-113., -21., 0.), 16., -7.);
        Stride(A.Right, T, 19., 19.62, Mark() + V(-142., 22., 0.), 10., -8.);
        // The right heel breaks away first, then the left crosses toward the reed.
        Stride(A.Right, T, 22.12, 22.63, Here + V(-22., 21., 0.), 12., -3.);
        Stride(A.Left, T, 22.68, 23.21, Here + V(21., 3., 0.), 13., -4.);
        A.Left.Turn = -74. * Swell(T, 22.19, 22.7, 22.77, 23.21);
        A.Right.Turn = 28. * Swell(T, 22.21, 22.56, 22.69, 23.18);
        A.Sway = V(8. * Brush - 11. * Blow + 8. * Stoop + Breath,
                   4. * Beat - 8. * Brush + 10. * Blow - 11. * Stoop, -1.9 * Beat * Beat);
        A.Crouch = 8. * Brush + 21. * Stoop + 4. * Blow;
        A.Lean = 6. * A.Walk + 8. * Reach - 4. * Shy - 19. * Blow + 26. * Stoop;
        A.Twist = 7. * Beat + 14. * Reach - 23. * Blow + 12. * Stoop + 16. * Swell(T, 21., 22.3, 22.36, 23.);
        A.Bank = -5. * Reach + 14. * Blow - 11. * Stoop + 3. * Beat;
        A.Shrug = 2. * Reach + 6. * Blow - 5. * Stoop + Breath;
        A.Breath = .73 * Breath + Shy - Brush - Blow + sin(T * 6.) * Stoop;
        A.Spread = .73 * Blow + .46 * Stoop + .21 * Swell(T, 27., 28., 29., 30.4);
        A.Gust = V(-229., 49., 76.) * (Blow + .31 * Swell(T, 19.46, 20.71, 27.41, 30.42));
        A.Look = Track(T, {{6.6, 17.}, {9., 36.}, {12., -2.}, {15., -17.}, {17.2, -25.}, {19., 8.}, {20.1, -3.},
                           {21.58, 44.}, {23., 14.}, {25., -39.}, {27.53, -42.}, {29.7, 25.}, {31., -12.}, {32.9, 29.}, {36., 4.}});
        A.Nod = Track(T, {{6.6, -8.}, {9.8, -25.}, {11.7, 9.}, {14.5, -4.}, {17., 11.}, {18.1, -9.}, {18.7, 13.},
                          {20.68, -26.}, {22.2, -18.}, {25.2, -23.}, {28.1, -10.}, {31.26, -26.}, {32.7, -13.}, {36., -26.}});
        // The eye returns from the far wheel to the first spindle. Let
        // the breath out as the camera comes to rest over the aisle.
        const double Rest = Swell(T, 35.2, 37.28, 37.48, 40.16);
        A.Look -= 19. * Rest;
        A.Nod += 12. * Rest;
        A.Shrug -= 2.8 * Ease(T, 36.34, 39.1);
        A.Sway.Y += 5. * Ease(T, 35.57, 38.98);
        A.Breath += .79 * Rest;
        A.Tip = 4. * sin(T * 1.7) + 9. * Shy - 6. * Blow;
        A.Eyes = FVector2D(A.Look * .021, -.029 * A.Nod);
        for (double Blink : {10.5, 14.16, 17.75, 18.63, 24.14, 31.58, 35.07, 38.46})
            A.Lids += Swell(T, Blink, Blink + .084, Blink + .121, Blink + .23);
        A.Reach = Reach;
        A.Palm = Contact() + V(-2. - 14. * Shy - 33. * Blow, 4. + 7. * Shy, 1. - 10. * Shy + 12. * Blow);
        A.Wrist = FRotator(-9., -18., 43. + 29. * Brush);
        Alive(A, T, 1. - .8 * Brush);
        Tremble(A, T, .73 * Stoop + .32 * Swell(T, 20., 20.45, 21.4, 22.7));
    }

    void View(double T, Shot &Out) const
    {
        const V Feet = Out.Hero.Feet;
        const V Face = Feet + High * (211. + Fit.Face);
        if (T < 10.8)
        {
            Out.Cut = 3;
            double A = Ease(T, Hall, 11.5);
            Out.Camera = {V(-1810. + 412. * A, -225. + 602. * A, 173. + 507. * A), V(229., -417. + A * 368., 314.), 67., 0., 9.};
        }
        else if (T < 15.1)
        {
            Out.Cut = 4;
            double A = Ease(T, 11., 14.91);
            Out.Camera = {Feet + V(86. - 31. * A, 331. - 104. * A, 22. + 164. * A), Feet + V(29., -9., 48. + A * (141. + Fit.Face)), 44., 0., 4.};
        }
        else if (T < 17.79)
        {
            Out.Cut = 5;
            double A = Ease(T, 15.1, 18.64);
            Out.Camera = {Contact() + V(26. + A * 13., -216. + A * 22., 101. - 34. * A),
                          FMath::Lerp(Face, Contact(), .46 + A * .19), 39., 0., 6.1};
        }
        else if (T < 20.71)
        {
            Out.Cut = 6;
            double A = Ease(T, 17.79, 21.37);
            Out.Camera = {V(-307. - 218. * A, -91. + A * 88., 87. + 37. * A), Feet + V(121., -26., 122. + 39. * A),
                          58., 0., 5.6, -5. + 6. * A};
        }
        else if (T < 23.46)
        {
            Out.Cut = 7;
            double A = Ease(T, 20.66, 23.52);
            Out.Camera = {V(38. - 309. * A, -790. + 1101. * A, 337. + 228. * A), V(381., -540. + A * 918., 605. - 107. * A),
                          67., 0., 7., 7. - 11. * A};
        }
        else if (T < 27.56)
        {
            Out.Cut = 8;
            double A = Ease(T, 23.39, 27.93);
            Out.Camera = {Feet + V(-323. - A * 108., -46. + A * 293., 57. + 44. * A), Feet + V(352., 98., 191. + 133. * A), 58., 0., 6.3};
        }
        else if (T < 30.14)
        {
            Out.Cut = 9;
            double A = Ease(T, 27.31, 30.64);
            Out.Camera = {V(-41., 207., 66. + 369. * A), V(466., 428., 228. + 369. * A), 57., 0., 4.6, -4.};
        }
        else if (T < 33.08)
        {
            Out.Cut = 10;
            double A = Ease(T, 30.14, 33.08);
            Out.Camera = {Face + V(182. + 41. * A, 141. - 219. * A, -65. + 33. * A), Face + V(0., 0., -6.), 36., 0., 3.5};
        }
        else
        {
            Out.Cut = 11;
            double A = Ease(T, 32.04, 39.28);
            Out.Camera = {V(-998. - 791. * A, -234. + 534. * A, 72. + 323. * A + 9. * sin(T * .31)),
                          V(451., 141., 363.), 67., 0., 8.};
        }
    }

    void Fall(double T, const Lens &Camera)
    {
        Mesh Air(false);
        const V Aim = (Camera.Target - Camera.Eye).GetSafeNormal();
        const V Side = (High ^ Aim).GetSafeNormal(), Vertical = Aim ^ Side;
        const double Limit = tan(FMath::DegreesToRadians(Camera.View * .5)) * 1.09;
        FRandomStream R(413);
        for (int I = 0; I < 1390; ++I)
        {
            const double U = R.FRand();
            const double Delay = I < 330 ? 0. : 4.6 + 4.8 * U;
            const double Age = FMath::Max(0., T - TouchAt - Delay);
            V P;
            if (I < 330)
                P = Contact() + R.VRand() * R.FRandRange(6., 317.);
            else
                P = V(428. - 15. * sin(I), 1134. * U - 567., R.FRandRange(36., 697.));
            const double Release = 1. - exp(-Age * .72);
            P += V(-158. + 53. * sin(I * 5.), 105. * cos(I), 61. * cos(I * 4.)) * Release;
            P.Z -= Age * (12. + 9. * cos(52. * I));
            P += V(2.4 * sin(T + I), 1.4 * cos(.7 * T + I), 4. * sin(T * .46 + I));
            double D = (P - Camera.Eye) | Aim;
            if (D < 24. || P.Z < 2.) continue;
            const V Delta = P - Camera.Eye;
            if (FMath::Abs(Delta | Side) > Limit * D || FMath::Abs(Delta | Vertical) > Limit * D * .57) continue;
            double Size = .47 + .77 * FMath::Square(sin(473. * I));
            double Bright = (.17 + .68 * Swell(Age, .04, .49, 1.1, 7.)) * Ease(D, 24., 93.);
            Air.Glow(P, Side * Size, Vertical * Size, Finish(Age > 0. ? 0xffcc7c : 0xbbdafa, 1., 0., Bright));
        }
        Air.Apply(Dust, Dust->GetMaterial(0));
    }

    void Play(double T, Shot &Out) override
    {
        const bool Waiting = T < 0.;
        Mood &L = Out.Light;
        L.SunYaw = 152.;
        L.SunPitch = -44.;
        L.SunTint = Finish(0x90d3ff).Color;
        L.Sun = 3.67;
        L.Sky = .78;
        L.Face = 1.55;
        L.Rim = 4.7;
        L.RimTint = FMath::Lerp(Finish(0x9dc4fc).Color, Finish(0xffba6d).Color, float(Ease(T, 22., 27.)));
        L.Bounce = L.Fill = 0.;
        L.Bloom = .21;
        L.Air = Finish(0x48779f).Color;
        L.Veil = 183.;
        L.Density = .132;
        L.Haze = .56;
        L.Shadows = 2900.;
        Out.Dark = Waiting ? 0. : 1. - Ease(T, 0., .61) + .91 * Swell(T, 6., 6.56, 6.61, 7.37);
        Out.Sky = T < Gate ? 1 : T < Hall ? 2 : 3;
        Machine.Show(T >= Hall);
        for (auto *Part : {Vault, Links, Dust}) Part->SetVisibility(T >= Hall);
        Below.Play(Waiting ? .2 : T, Out);
        if (Waiting)
        {
            Out.Camera.Eye += AcrossHall * (93. * sin(T * .29));
            return;
        }
        if (T < Hall) return;
        Approach(T, Out.Hero);
        View(T, Out);
        Machine.Awaken(T - TouchAt, Contact(), Out.Camera);
        Fall(T, Out.Camera);
    }
};
} // namespace

static const Billing GatewayBilling(TEXT("Gateway"), TEXT("The Gateway"), TEXT("The last Power Core stirs."),
                                    []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<Discovery, ESPMode::ThreadSafe>(); });
} // namespace Cinema

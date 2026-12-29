#include "Meadow.h"
#include "Preferences.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"

namespace Temper
{
using Meadow::Finish;
using Meadow::Mesh;
using Meadow::V;
const V Up(0, 0, 1), Right(0, 1, 0), Face(-1, 0, 0), Center(0, 52400, 0);
const Finish Shadow(0x151427, .76, .25), Coal(0x211b2e, .85), Ash(0x534258), Granite(0x493546),
    Iron(0x37334a, .52, .45), Edge(0x7e7786, .48, .49), Steel(0x4b6891, .54, .46), Velvet(0x771a27, .71),
    Copper(0xb6572b, .5, .66), Gilt(0xe3943b, .45, .58, .11), Gold(0xffc451, .38, .45, .28),
    Ice(0x69ede6, .4, .13, .78), Blue(0x1c5674, .54, .24), Flame(0xfc4821, .81, 0, 1.23),
    Core(0xffac34, .73, .1, 1.78), White(0xffde83, .66, 0, 2.51);
void Inlay(Mesh &M, V O, double Side, Finish F)
{
    for (int I = 0; I < 4; I++)
    {
        double A = I * Trials::Tau / 4;
        const V E = Right * cos(A) + Up * sin(A), N = Right * (-sin(A)) + Up * cos(A);
        M.Tri(O, O + E * Side, O + N * Side, F.Shade(.65 + .22 * I), Face);
        M.Stem(O + E * Side, O + N * Side, Side * .071, Side * .071, Gilt, 9);
    }
}
void Chain(Mesh &M, V O, double W, int Links)
{
    for (int K = 0; K < Links; ++K)
    {
        const V Mid = O + Up * K * 1.35 * W;
        const V Across = (K % 2 ? Face * .89 + Right * .45 : Right * .91 - Face * .39);
        V Prev = Mid + Across * (W * .5);
        for (int I = 1; I <= 12; I++)
        {
            double A = Trials::Tau * I / 12.;
            V P = Mid + Across * (W * .5 * cos(A)) + Up * (W * sin(A));
            M.Stem(Prev, P, W * .177, W * .177, I == 9 ? Edge : Iron, 7);
            Prev = P;
        }
    }
}

void Hall(Mesh &M)
{
    // A coal-fired horseshoe arch and two chained chimneys. Everything
    // behind the work surface is lit separately from the cold steel.
    const Finish Throat(0x6c2019, .87, 0, .42);
    FRandomStream Dice(9547);
    M.Block({0, 0, -275}, {1240, 1260, 40}, Shadow);
    for (int J = -9; J < 8; J++)
        for (int I = -11; I < 10; I++)
            M.Block({J * 94., I * 96. + (J % 2) * 48, -249}, {46, 47, 19},
                    Granite.Shade(Dice.FRandRange(.56, 1.14)));
    M.Block({722, 0, 94}, {64, 1190, 716}, Coal);
    for (int J = 0; J < 13; ++J)
        for (int I = -6; I <= 6; ++I)
        {
            double Row = -208 + J * 72;
            double Y = I * 149. + (J % 2) * 72;
            M.Block({603, Y, Row}, {53, 72, 35}, Granite.Shade(Dice.FRandRange(.41, 1.04)));
        }
    for (int I = 0; I < 3; I++)
    {
        const V O(431, -462. + I * 462, 7);
        const double R = I == 1 ? 193 : 153;
        M.Block(O + V(23, 0, -96), {18, R, 144}, Throat);
        M.Stem(O - Face * 30, O + Face * 4, R, R, Throat, 32);
        for (int K = 0; K < 18; ++K)
        {
            double A = Trials::Tau * (K + .5) / 36;
            V Q = Right * cos(A) + Up * sin(A);
            M.Block(O + Q * (R + 21), {64, 30, (R + 12) * .083}, (K % 2 ? Granite : Ash).Shade(.74),
                    FRotator(0, 0, -FMath::RadiansToDegrees(A)));
        }
        // Inside the recess, between the brick throat and the iron bars.
        for (int K = -2; K <= 2; ++K)
        {
            const double H = 356. - 35. * FMath::Abs(K) + 28. * sin(I * 2.6 + K * 4.1);
            M.Burn(O + Face * 7 + Right * (R * .34 * K) - Up * 119, Right * (R * .54), Up * H,
                   Mesh::Fuel::Wood, I * 4.7 + K * 2.3, .89);
        }
        for (int B = -5; B <= 5; ++B)
        {
            const double Y = R * .175 * B;
            V Base = O + Face * 18 + Right * Y - Up * 224;
            const V End = O + Face * 18 + Right * Y + Up * sqrt(R * R - Y * Y);
            M.Stem(Base, End, 9, 9, Iron, 12);
            M.Stem(End - Up * 29, End, 12, 11, Copper, 12);
            for (double H : {.25, .47, .7})
                M.Oval(FMath::Lerp(Base, End, H) + Face * 7, {4, 7, 7}, Copper, 8);
        }
        for (int J = 0; J < 4; ++J)
            M.Block(O + V(-26, 0, -199 + 65. * J), {10, R, 8}, Iron);
        for (int J = 0; J < 48; ++J)
        {
            const V P = O + Face * 89 + Right * Dice.FRandRange(-R, R) - Up * 208;
            M.Oval(P, {Dice.FRandRange(15., 40.), Dice.FRandRange(17., 36.), Dice.FRandRange(12., 34.)},
                   J % 3 ? Iron : Core, 10);
        }
    }
    for (int S : {-1, 1})
    {
        const V Foot(244, 249. * S, -233);
        M.Stem(Foot, Foot + Up * 940, 76, 47, Shadow, 12);
        for (int K = 0; K < 10; K++)
        {
            V Base = Foot + Up * 87 * K;
            double R = 78 - 2.3 * K;
            M.Stem(Base, Base + Up * 81, R, R - 4, Granite.Shade(.81 + .16 * sin(K * 1.2)), 10);
            if (K % 3 == 1)
            {
                M.Stem(Base - Up * 4, Base + Up * 10, R + 4, R + 5, Copper, 10);
                M.Stem(Base + Up * 4, Base + Up * 9, R + 6, R + 6, Gilt, 10);
            }
        }
        Inlay(M, Foot + Face * 81 + Up * 292, 31, Flame);
        Chain(M, Foot + V(-104, -30. * S, 53), 22, 25);
        V Pillar(-99, S * 504., -231);
        M.Stem(Pillar, Pillar + Up * 810, 127, 91, Shadow, 16);
        for (int K : {0, 2, 5, 7})
            M.Stem(Pillar + Up * 97 * K, Pillar + Up * (97 * K + 15), 134 - K * 4, 131 - K * 4, Copper, 16);
    }
    for (int J = 0; J < 4; ++J)
    {
        M.Stem({0, 0, -232. + J * 12}, {0, 0, -221. + J * 12}, 306 - J * 19, 304 - J * 19,
               J % 2 ? Iron : Coal, 64);
    }
    for (int K = 0; K < 36; K++)
    {
        double A = K * Trials::Tau / 36.;
        V Dir(cos(A), sin(A), 0);
        M.Block(Dir * 199 - Up * 182, {16, 13, 5}, K % 3 ? Gilt : Core,
                FRotator(0, FMath::RadiansToDegrees(A), 0));
        M.Oval(Dir * 279 - Up * 216, {9, 9, 8}, K % 2 ? Steel : Gold, 10);
    }
}

void Anvil(Mesh &M)
{
    M.Stem({0, 0, -187}, {0, 0, -147}, 179, 151, Shadow, 32);
    M.Stem({0, 0, -176}, {0, 0, -163}, 171, 169, Gilt, 32);
    M.Stem({0, 0, -159}, {0, 0, -154}, 168, 167, Copper, 32);
    for (int S : {-1, 1})
    {
        const V Mid = Right * S * 103;
        M.Block(Mid - Up * 143, {66, 35, 14}, Iron);
        M.Stem(Mid - Up * 155, Mid - Up * 126, 17, 15, Edge, 10);
        M.Stem(Mid - Up * 135, Mid - Up * 120, 14, 13, Copper, 8);
    }
    M.Loft({{{0, 0, -151}, 100, 129},
            {{0, 0, -131}, 81, 113},
            {{0, 0, -105}, 64, 79},
            {{0, 0, -78}, 58, 69},
            {{0, 0, -54}, 61, 84},
            {{0, 0, -39}, 68, 111}},
           Iron, 12);
    M.Loft({{{0, 0, -125}, 82, 114}, {{0, 0, -116}, 78, 105}, {{0, 0, -109}, 70, 96}}, Gilt, 12);
    M.Block({0, 0, -28}, {67, 127, 20}, Steel);
    M.Block({0, 0, -44}, {65, 129, 7}, Shadow);
    M.Block({0, 0, -9}, {68, 130, 8}, Edge);
    M.Block({0, 0, -2}, {65, 128, 3}, Iron);
    M.Stem({0, -115, -24}, {0, -168, -24}, 43, 37, Steel, 14);
    M.Stem({0, -151, -24}, {0, -165, -24}, 40, 39, Gilt, 14);
    M.Stem({0, -165, -24}, {0, -223, -7}, 35, 4, Edge, 14);
    M.Block({0, 145, -15}, {42, 24, 15}, Steel);
    for (int S : {-1, 1})
    {
        V Q(-72, 33. * S, -32);
        M.Stem(Q, Q + Right * S * 84, 4, 4, Gilt, 9);
        for (int J = 0; J < 3; ++J)
        {
            V Way = Q + Right * S * (27 + J * 19);
            M.Stem(Way - Up * 2, Way + V(0, 12. * S, 12), 4, 4, Copper, 8);
        }
        M.Stem(Q, Q - Up * 54 - Right * S * 17, 7, 5, Copper, 9);
    }
    Inlay(M, {-78, 0, -52}, 43, Gilt);
    Inlay(M, {-82, 0, -52}, 34, Shadow);
    Inlay(M, {-85, 0, -52}, 24, Ice);
    M.Stem({-86, 0, -66}, {-86, 0, -38}, 3, 3, White);
    // The incandescent billet symbolizes the permanent slot.
    M.Block({-3, -6, 7}, {34, 99, 6}, Copper);
    M.Block({-3, -6, 12}, {33, 99, 6}, Core);
    M.Block({-37, -6, 13}, {2, 84, 2}, White);
    for (int S : {-1, 1})
        M.Block({-3, 84. * S - 6, 10}, {36, 6, 9}, Gilt);
}

// A counterweighted hammer with a cold, rune-cut face. Its handle
// pivots on the axle outside the work surface.
void Hammer(Mesh &M)
{
    M.Stem({0, 18, 79}, {0, 227, 79}, 17, 13, Shadow, 20);
    M.Stem({0, 53, 79}, {0, 146, 79}, 19, 16, Velvet.Woven(Meadow::Grain::Braid, 1.2f, .8f), 16);
    for (int I = 0; I < 7; I++)
    {
        const V O(0, 54. + I * 16., 79);
        M.Stem(O, O + Right * 5, 19 - I * .45, 19 - I * .45, Copper, 16);
    }
    M.Stem({0, 152, 79}, {0, 217, 79}, 19, 13, Steel, 16);
    M.Stem({0, 162, 79}, {0, 173, 79}, 22, 21, Gilt, 16);
    M.Stem({-48, 216, 79}, {48, 216, 79}, 29, 29, Iron, 20);
    M.Stem({-55, 216, 79}, {-43, 216, 79}, 23, 26, Gilt, 16);
    M.Stem({-62, 216, 79}, {-55, 216, 79}, 12, 15, Copper, 8);

    for (int S : {-1, 1})
    {
        V O = Up * 79;
        const V D = Up * S;
        M.Stem(O, O + D * 58, 67, 62, Iron, 8);
        M.Stem(O + D * 32, O + D * 48, 69, 70, Steel, 8);
        M.Stem(O + D * 46, O + D * 52, 68, 69, Copper, 8);
        M.Stem(O + D * 51, O + D * 57, 69, 69, Gilt, 8);
        M.Stem(O + D * 57, O + D * 69, 66, 63, Iron, 8);
        M.Stem(O + D * 69, O + D * 76, 64, 60, Edge, 8);
        M.Stem(O + D * 76, O + D * 79, 60, 56, S < 0 ? Gold : Steel, 8);
        for (int J = 0; J < 8; J++)
        {
            double A = (J + .5) * Trials::Tau / 8;
            V N(cos(A), sin(A), 0);
            M.Oval(O + D * 39 + N * 64, {4, 4, 5}, Gilt, 9);
        }
    }
    for (int S : {-1, 1})
    {
        V A = Right * S * 45 + Face * 49;
        M.Stem(A + Up * 27, A + Up * 131, 5.8, 5.8, Gilt, 10);
        M.Stem(A + Up * 51, A + Up * 107, 6, 6, Copper, 10);
        M.HornCurve(A + Up * 101, A + Up * 130 + Right * S * 45, A + Up * 170 + Right * S * 27, 11, Gilt);
    }
    M.Stem({-55, 0, 79}, {-72, 0, 79}, 44, 38, Gilt, 8);
    M.Stem({-70, 0, 79}, {-76, 0, 79}, 38, 34, Shadow, 8);
    Inlay(M, {-78, 0, 79}, 30, Blue);
    Inlay(M, {-79, 0, 79}, 18, Ice);
    M.Oval({-80, 0, 79}, {5, 6, 8}, White, 14);
    M.Stem({0, 0, 158}, {0, 0, 170}, 24, 17, Gilt, 12);
    M.Stem({0, 0, 170}, {0, 0, 191}, 17, 1, Ice, 6);
}
void Axle(Mesh &M)
{
    const V P(0, 216, 96);
    M.Block({86, 216, -62}, {48, 31, 154}, Iron);
    M.Stem(P - Face * 119, P + Face * 31, 27, 25, Copper, 24);
    M.Stem(P - Face * 95, P - Face * 80, 57, 57, Iron, 24);
    M.Stem(P - Face * 87, P - Face * 77, 44, 44, Copper, 20);
    for (int K = 0; K < 14; K++)
    {
        double A = K * Trials::Tau / 14.;
        V Q = P - Face * 89 + (Right * cos(A) + Up * sin(A)) * 59;
        M.Block(Q, {13, 11, 9}, Iron, FRotator(0, 0, -FMath::RadiansToDegrees(A)));
    }
    for (int I = 0; I < 4; I++)
    {
        M.Block({86, 216, -202. + I * 66.}, {55, 39, 10}, Copper);
        Inlay(M, {27, 216, -174. + I * 66.}, 12, Gilt);
    }
}
} // namespace Temper

void AMeadowHUD::ForgeScene()
{
    using namespace Temper;
    auto Panel = Run.Object(TEXT("panel"));
    const Trials::View *Data = nullptr;
    if (!Panel || !Panel->TryGetObjectField(TEXT("forge"), Data))
    {
        if (AtForge)
        {
            for (auto &Part : ForgeParts)
                Part->SetVisibility(false);
            for (auto &Lamp : ForgeLights)
                Lamp->SetVisibility(false);
            if (!InFlight && !ShrineMotion.Open && !AtHome && !AtDeep)
                SwitchSetCamera(RoadCamera);
            AtForge = false;
            ForgeBeat = -1;
        }
        return;
    }
    if (!ForgeCamera)
    {
        const FRotator Pitch(-13.2, 0, 0);
        ForgeCamera = GetWorld()->SpawnActor<ACameraActor>(Center + Up * 59 - Pitch.Vector() * 1290., Pitch);
        auto *Lens = ForgeCamera->GetCameraComponent();
        Lens->SetProjectionMode(ECameraProjectionMode::Orthographic);
        Lens->bConstrainAspectRatio = true;
        Lens->SetAspectRatio(16.f / 9.f);
        Lens->SetOrthoWidth(1600.f);
        Lens->SetAutoCalculateOrthoPlanes(false);
        Lens->SetOrthoNearClipPlane(8);
        Lens->SetOrthoFarClipPlane(2570);
        Lens->PostProcessSettings = RoadCamera->GetCameraComponent()->PostProcessSettings;
        Lens->PostProcessSettings.DepthOfFieldFocalDistance = 0;
        Lens->PostProcessSettings.BloomIntensity = .39;
        for (int I = 0; I < 3; I++)
        {
            Mesh Craft(I != 0);
            if (I == 0)
            {
                Hall(Craft);
                Axle(Craft);
            }
            if (I == 1)
                Anvil(Craft);
            if (I == 2)
                Hammer(Craft);
            auto *Piece = MakePart();
            Piece->SetLightingChannels(true, I > 0, false);
            Craft.Apply(Piece, Surface, WorldFire);
            Piece->SetWorldLocation(Center);
            ForgeParts.Add(Piece);
        }
        for (int I = 0; I < 3; I++)
        {
            auto *Lamp = NewObject<UPointLightComponent>(Stage);
            Lamp->SetMobility(EComponentMobility::Movable);
            Lamp->SetCastShadows(false);
            Lamp->SetSourceRadius(I == 0 ? 27 : 75);
            Lamp->SetAttenuationRadius(I == 0 ? 322 : 676);
            Lamp->SetWorldLocation(Center + (I == 0   ? V(-104, -19, 64)
                                             : I == 1 ? V(307, -29, 53)
                                                      : V(-248, 201, 299)));
            Lamp->SetLightColor(I == 1 ? FLinearColor(1, .152, .043) : FLinearColor(.26, .51, 1));
            Lamp->SetIntensity(I == 1 ? 29150 : 16300);
            Lamp->RegisterComponent();
            ForgeLights.Add(Lamp);
        }
    }
    if (!AtForge)
    {
        for (auto &Part : ForgeParts)
            Part->SetVisibility(true);
        for (auto &Lamp : ForgeLights)
            Lamp->SetVisibility(true);
        SwitchSetCamera(ForgeCamera);
        AtForge = true;
    }
    const FString Phase = (*Data)->GetStringField(TEXT("phase"));
    const Trials::View *Motion = nullptr;
    const bool Moving = (*Data)->TryGetObjectField(TEXT("animation"), Motion);
    const bool Hammering = Phase == TEXT("Hammering");
    const bool Good = Phase == TEXT("ResultSuccess");
    const int Beat = Moving ? (*Motion)->GetIntegerField(TEXT("tick")) : -1;
    if (Beat != ForgeBeat || Phase != ForgePhase)
    {
        ForgeTime = Clock;
        ForgeBeat = Beat;
        ForgePhase = Phase;
    }
    const double Fraction =
        Moving ? FMath::Clamp((Clock - ForgeTime) * 1000. / (*Motion)->GetNumberField(TEXT("tickMs")), 0., 1.)
               : 0.;
    double Lift = 30. + 2. * sin(Clock * 2.1), Glow = .08;
    if (Moving && Hammering)
    {
        double Last = -1., Next = -1.;
        for (auto &ImpactTick : (*Motion)->GetArrayField(TEXT("strikes")))
        {
            if (ImpactTick->AsNumber() <= Beat)
                Last = ImpactTick->AsNumber();
            else if (Next < 0)
                Next = ImpactTick->AsNumber();
        }
        const double Age = Beat + Fraction - Last;
        const double Remaining = Next - Beat - Fraction;
        // The backstroke exposes the rune, then accelerates into the
        // precise collision tick supplied by Quest. No result is known yet.
        if (Last < 0)
            Lift = 30. + 12. * Trials::Smooth((Beat + Fraction) / 6.);
        else
            Lift = 42. * Trials::Smooth((Age - 1.) / 6.) +
                   4.7 * sin(UE_DOUBLE_PI * FMath::Clamp(Age / 1.45, 0., 1.));
        if (Next >= 0 && Remaining < 3.7)
            Lift *= 1. - FMath::Square(1. - Remaining / 3.7);
        Glow = (*Motion)->GetNumberField(TEXT("glow"));
        if (Last >= 0)
            Glow *= 1. - .08 * Fraction;
    }
    else if (Moving)
    {
        Lift = 11. + 19. * Trials::Smooth((Beat + Fraction) / 4.);
        Glow = Good ? .67 + .32 * sin(Clock * 4.) : .12;
    }
    const double Angle = FMath::DegreesToRadians(Lift);
    const V Pivot(0, 216, 97);
    const FQuat Turn(V(1, 0, 0), -Angle);
    ForgeParts[2]->SetWorldTransform(FTransform(Turn, Center + Pivot - Turn.RotateVector(V(0, 216, 79))));
    ForgeLights[0]->SetLightColor(Good ? FLinearColor(.24, 1, .73) : FLinearColor(1, .39, .123));
    ForgeLights[0]->SetIntensity(2110 + Glow * 16923);
    ForgeLights[1]->SetIntensity(21104 + (QuestPreferences::ReducedMotion() ? 0. : 1545 * sin(Clock * 4.6) + 928 * cos(Clock * 6.91)));
}

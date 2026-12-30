#include "Smithy.h"
#include "Meadow.h"
#include "Forging.h"
#include "CarvedArch.h"
#include "Preferences.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"

namespace Temper
{
using Meadow::Finish;
using Meadow::Grain;
using Meadow::Mesh;
using Meadow::V;
const V Up(0, 0, 1), Right(0, 1, 0), Face(-1, 0, 0), Center(0, 52400, 0);
using Meadow::Forging::BlueSteel;
using Meadow::Forging::Brass;
using Meadow::Forging::Flat;
using Meadow::Forging::Gilt;
using Meadow::Forging::Oxide;
using Meadow::Forging::Polish;
using Meadow::Forging::Steel;
using Meadow::Forging::Turn;
const Finish &Edge = Meadow::Forging::Temper;
const Finish Coal(Grain::Rock, 0x211b2e), Ash(Grain::Stone, 0x534258), Granite(Grain::Stone, 0x493546),
    Iron(Grain::Iron, 0x51596a), Velvet(0x771a27, .71), Gold(Grain::Gold, 0xffc451),
    Ice(Grain::Crystal, 0x69ede6, .28, 0, .78), Ember(Grain::Crystal, 0xff6928, .22, 0, .87),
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
    // Orthogonal links share an oval section. Sweep each one continuously
    // so the specular streak follows the bend without crossing end caps.
    const V Broad = (Right * .91 - Face * .39).GetSafeNormal();
    for (int K = 0; K < Links; ++K)
    {
        const V Mid = O + Up * K * 1.35 * W;
        const V Across = K % 2 ? Up ^ Broad : Broad;
        const V Side = Across ^ Up;
        M.Patch(29, 11, [&](int I, int J) {
            const double A = Trials::Tau * I / 28., B = Trials::Tau * J / 10.;
            const V P = Mid + Across * (.5 * W * cos(A)) + Up * (W * sin(A));
            const V Out = (Across * cos(A) + Up * (.5 * sin(A))).GetSafeNormal();
            const V N = Out * cos(B) + Side * sin(B);
            return Mesh::PatchSample{P + N * (.155 * W), N, K % 2 ? Edge : Steel};
        });
    }
}

// A raised collet with a recessed bed. The cut crystal has its own crown
// and table so the hot centre sits inside the lip of the gold frame.
void Mount(Mesh &M, V O, double Radius, Finish Stone)
{
    const V Corners[] = {Right, Up, -Right, -Up};
    for (int I = 0; I < 4; ++I)
    {
        const V A = Corners[I], B = Corners[(I + 1) % 4];
        auto Step = [&](double R0, double Z0, double R1, double Z1, Finish Dye) {
            const V P = O + Face * (Radius * Z0), Q = O + Face * (Radius * Z1);
            M.Quad(P + A * (Radius * R0), P + B * (Radius * R0),
                   Q + B * (Radius * R1), Q + A * (Radius * R1), Dye,
                   Face * (R0 - R1) + (A + B) * (Z1 - Z0));
        };
        Step(1., -.49, 1., .03, Oxide);
        Step(1., .03, .88, .14, Steel);
        Step(.88, .14, .79, .14, BlueSteel);
        Step(.79, .14, .72, .22, Brass);
        Step(.72, .22, .65, .22, Gilt);
        Step(.65, .22, .57, .11, Brass);
        Step(.57, .11, .5, .11, Oxide);
        Step(.5, .11, .28, .27, Stone.Shade(.52 + .18 * I));
        const V P = O + Face * (Radius * .27);
        M.Tri(P, P + A * (Radius * .28), P + B * (Radius * .28), Stone, Face);
    }
}

void Grate(Mesh &M, V O, double Radius)
{
    for (int B = -5; B <= 5; ++B)
    {
        const double Y = Radius * .175 * B;
        const V Bar = O + Face * 18 + Right * Y;
        const double H = sqrt(Radius * Radius - Y * Y);
        Turn(M, Up, {{-224., 8., .72, Iron}, {H - 47., 8., .92, Iron},
            {H - 43., 10., 1.03, Edge}, {H - 40., 10., 1.15, Steel},
            {H - 38., 8., .61, Oxide}, {H - 31., 8., .91, Edge},
            {H - 28., 11., 1.14, Brass}, {H - 24., 11., 1.2, Gilt},
            {H - 21., 10., .72, Brass}, {H, 10., .64, Iron}}, Bar);
    }
    for (int J = 0; J < 4; ++J)
    {
        const V Rail = O + Face * 30 + Up * (-199. + 65. * J);
        M.Block(Rail, {6, Radius, 7}, BlueSteel);
        for (int S : {-1, 1})
        {
            const V Lip = Rail + Face * 5 + Up * (6. * S);
            M.Stem(Lip - Right * Radius, Lip + Right * Radius, 2., 2., Steel, 12);
        }
        for (int B = -5; B <= 5; ++B)
        {
            const V Stud = Rail + Right * (Radius * .175 * B) + Face * 6;
            M.Stem(Stud, Stud + Face * 2., 6., 5., Oxide, 14);
            M.Oval(Stud + Face * 2., {3., 4., 4.}, Brass, 10, true);
        }
    }
}

void Collar(Mesh &M, V O, double R)
{
    Turn(M, Up, {{-15., R, .64, Oxide}, {-12., R + 5., 1., Edge}, {-10., R + 6., 1.25, Steel},
        {-8., R + 5., .8, Oxide}, {-6., R + 7., 1.12, Gilt}, {-4., R + 7., .94, Brass},
        {-3., R + 6., .69, Brass}, {4., R + 6., .89, Brass}, {6., R + 7., 1.18, Gilt},
        {8., R + 7., .98, Brass}, {9., R + 5., .68, Oxide}, {11., R + 6., 1.34, Steel},
        {13., R + 5., 1., Edge}, {16., R, .66, Oxide}}, O);
    for (int I = -3; I <= 3; ++I)
    {
        const double A = I * Trials::Tau / 16.;
        M.Oval(O + (Face * cos(A) + Right * sin(A)) * (R + 6.), {3., 3., 3.}, Gilt, 10, true);
    }
}

V Arch(int I, double &Radius)
{
    Radius = I == 1 ? 193 : 153;
    return V(431, -462. + I * 462, 7);
}

// The glow of the brick behind the bars, and the coals before them.
void Embers(Mesh &M, int I, bool Hot)
{
    const Finish Throat(Grain::Brick, Hot ? 0x6c2019 : 0x3a201d, .87, 0, Hot ? .42 : 0.);
    double R;
    const V O = Arch(I, R);
    M.Block(O + V(23, 0, -96), {18, R, 144}, Throat);
    M.Stem(O - Face * 30, O + Face * 4, R, R, Throat, 32);
    FRandomStream Dice(9548 + I);
    for (int J = 0; J < 48; ++J)
    {
        const V P = O + Face * 89 + Right * Dice.FRandRange(-R, R) - Up * 208;
        M.Oval(P, {Dice.FRandRange(15., 40.), Dice.FRandRange(17., 36.), Dice.FRandRange(12., 34.)},
               J % 3 || !Hot ? Coal : Core, 10);
    }
}
// Inside the recess, between the brick throat and the iron bars.
void Flames(Mesh &M, int I)
{
    double R;
    const V O = Arch(I, R);
    for (int K = -2; K <= 2; ++K)
    {
        const double H = 356. - 35. * FMath::Abs(K) + 28. * sin(I * 2.6 + K * 4.1);
        M.Burn(O + Face * 7 + Right * (R * .34 * K) - Up * 119, Right * (R * .54), Up * H,
               Mesh::Fuel::Wood, I * 4.7 + K * 2.3, .89);
    }
}

void Hall(Mesh &M, bool Burning)
{
    // A coal-fired horseshoe arch and two chained chimneys. Everything
    // behind the work surface is lit separately from the cold steel.
    FRandomStream Dice(9547);
    M.Block({0, 0, -275}, {1240, 1260, 40}, Oxide);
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
        double R;
        const V O = Arch(I, R);
        Embers(M, I, Burning);
        // Leave the bars behind the stone face and keep the coals inside the reveal.
        const Meadow::CarvedArch Arch{Ash.Shade(1.12), Granite, Oxide, Iron, Brass, Gilt};
        Arch.Build(M, O + Face * 18., R + 25.);
        if (Burning)
            Flames(M, I);
        Grate(M, O, R);
    }
    for (int S : {-1, 1})
    {
        const V Foot(244, 249. * S, -233);
        M.Stem(Foot, Foot + Up * 940, 69, 44, Oxide);
        for (int K = 0; K < 10; K++)
        {
            const V Base = Foot + Up * 87 * K;
            const double R = 78 - 2.3 * K;
            const Finish Cut = Granite.Shade(1.12 + .16 * sin(K * 1.2));
            Turn(M, Up, {{0., R - 4., .62, Cut}, {4., R, 1.25, Cut}, {8., R, 1., Cut},
                {11., R - 2., .69, Cut}, {15., R - 2., .91, Cut}, {69., R - 3., 1.03, Cut},
                {73., R - 2., 1.22, Cut}, {79., R - 2., 1.06, Cut}, {84., R - 6., .68, Cut}},
                Base, .049);
            if (K % 3 == 0)
                Collar(M, Base + Up * 31, R);
        }
        Mount(M, Foot + Face * 79 + Up * 292, 37., Ember);
        Chain(M, Foot + V(-104, -30. * S, 53), 22, 25);
        const V Pillar(-99, S * 504., -231);
        Turn(M, Up, {{0., 127., .8, Oxide}, {32., 127., .94, BlueSteel},
            {38., 122., .9, Oxide}, {777., 93., 1.14, Oxide}, {786., 96., 1.1, Edge},
            {810., 91., .9, Oxide}}, Pillar, .041);
        for (int K : {0, 2, 5, 7})
            Collar(M, Pillar + Up * (97 * K + 8), 127. - K * 4.);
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
        M.Block(Dir * 199 - Up * 182, {16, 13, 5}, K % 3 || !Burning ? Gilt : Core,
                FRotator(0, FMath::RadiansToDegrees(A), 0));
        M.Oval(Dir * 279 - Up * 216, {9, 9, 8}, K % 2 ? Steel : Gold, 10);
    }
}

// The hammer and anvil are ground more finely where the two meet.
Finish GroundSteel(float Roughness)
{
    Finish Surface = Flat;
    Surface.Roughness = Roughness;
    Surface.RepeatScale = .32f;
    return Surface;
}

void AnvilFace(Mesh &M)
{
    struct Lip
    {
        double Z, X, Y, Light;
        Finish Dye;
    };
    const Lip Rim[] = {{-51., 62., 125., .48, Oxide}, {-47., 66., 129., .85, Edge},
        {-44., 67., 129., 1.15, Steel}, {-42., 65., 127., .54, Oxide},
        {-39., 65., 126., .58, Oxide}, {-36., 67., 127., .84, Edge},
        {-23., 68., 128., .98, Edge}, {-16., 67., 128., .79, BlueSteel},
        {-14., 66., 127., .45, Oxide}, {-12., 69., 130., 1.04, Flat},
        {-9., 70., 131., 1.21, Polish}, {-4., 70., 131., .99, Steel},
        {-1., 68., 129., 1.24, Polish}, {1., 65., 126., .93, Flat}};
    constexpr int Count = UE_ARRAY_COUNT(Rim);
    // All six patches share the same outline. Bow the long sides slightly
    // and extend the heel beyond the foot, opposite the tapered horn.
    auto Point = [&](double Across, double Along, int Row) {
        const Lip &L = Rim[FMath::Clamp(Row, 0, Count - 1)];
        return V(Across * (L.X - 3. * Along * Along), Along * L.Y + FMath::Max(0., Along - .81) * 190., L.Z);
    };
    for (int S : {-1, 1})
    {
        auto Side = [&](int Columns, auto Sample) {
            M.Patch(Columns, Count, [&](int I, int J) {
                const double T = I * 2. / (Columns - 1) - 1.;
                const V A = Sample(T + .01, J) - Sample(T - .01, J);
                const V B = Sample(T, J + 1) - Sample(T, J - 1);
                const Lip &L = Rim[J];
                return Mesh::PatchSample{Sample(T, J), (A ^ B).GetSafeNormal(), L.Dye.Shade(L.Light)};
            });
        };
        Side(33, [&](double T, int J) { return Point(S, S * T, J); });
        Side(3, [&](double T, int J) { return Point(-S * T, S, J); });
    }
    const Finish Deck = GroundSteel(.4f);
    for (int K : {0, Count - 1})
    {
        M.Patch(3, 33, [&](int I, int J) {
            const double T = (J / 16. - 1.) * (K ? 1. : -1.);
            return Mesh::PatchSample{Point(I - 1, T, K), K ? Up : -Up, K ? Deck : Oxide};
        });
    }
    Turn(M, -Right + Up * .09, {{0., 35., .68, Oxide}, {8., 39., .97, Edge},
        {14., 40., 1.19, Polish}, {22., 39., .91, Steel}, {31., 37., .8, Edge},
        {34., 36., .54, Oxide}, {37., 38., 1.21, Brass}, {41., 37., 1.03, Brass},
        {43., 35., .64, BlueSteel}, {47., 34., .95, Flat}, {76., 23., 1.15, Steel},
        {99., 9., 1.29, Polish}, {108., 3., 1.14, Polish}}, V(0, -115, -24));
}

void Anvil(Mesh &M, bool Hot)
{
    M.Stem({0, 0, -187}, {0, 0, -147}, 179, 151, Oxide, 32);
    M.Stem({0, 0, -176}, {0, 0, -163}, 171, 169, Edge, 32);
    M.Stem({0, 0, -159}, {0, 0, -154}, 168, 167, Steel, 32);
    for (int S : {-1, 1})
    {
        const V Mid = Right * S * 103;
        M.Block(Mid - Up * 143, {66, 35, 14}, Iron);
        M.Stem(Mid - Up * 155, Mid - Up * 126, 17, 15, Edge, 10);
        M.Stem(Mid - Up * 135, Mid - Up * 120, 14, 13, Brass, 8);
    }
    M.Loft({{{0, 0, -151}, 100, 129},
            {{0, 0, -131}, 81, 113},
            {{0, 0, -105}, 64, 79},
            {{0, 0, -78}, 58, 69},
            {{0, 0, -54}, 61, 84},
            {{0, 0, -39}, 68, 111}},
           Edge, 12);
    M.Loft({{{0, 0, -125}, 82, 114}, {{0, 0, -116}, 78, 105}, {{0, 0, -109}, 70, 96}}, Gilt, 12);
    AnvilFace(M);
    for (int S : {-1, 1})
    {
        V Q(-72, 33. * S, -32);
        M.Stem(Q, Q + Right * S * 84, 4, 4, Gilt, 9);
        for (int J = 0; J < 3; ++J)
        {
            V Way = Q + Right * S * (27 + J * 19);
            M.Stem(Way - Up * 2, Way + V(0, 12. * S, 12), 4, 4, Brass, 8);
        }
        M.Stem(Q, Q - Up * 54 - Right * S * 17, 7, 5, Brass, 9);
    }

    M.Stem({-49, 0, -52}, {-77, 0, -52}, 38, 29, Oxide, 20);
    Inlay(M, {-78, 0, -52}, 43, Gilt);
    Inlay(M, {-82, 0, -52}, 34, Oxide);
    Inlay(M, {-85, 0, -52}, 24, Ice);
    M.Stem({-86, 0, -66}, {-86, 0, -38}, 3, 3, White);
    // The incandescent billet symbolizes the permanent slot.
    if (!Hot)
        return;
    M.Block({-3, -6, 7}, {34, 99, 6}, Brass);
    M.Block({-3, -6, 12}, {33, 99, 6}, Core);
    M.Block({-37, -6, 13}, {2, 84, 2}, White);
    for (int S : {-1, 1})
        M.Block({-3, 84. * S - 6, 10}, {36, 6, 9}, Gilt);
}

// Use the same rolled courses as the axe and mace. Keep the striking face
// 79 cm below the hub so the animation still meets the billet on its tick.
void HammerHead(Mesh &M)
{
    const V Hub = Up * 79;
    const Finish Die = GroundSteel(.37f);
    Turn(M, Face, {{-48., 29., .7, Oxide}, {38., 29., .94, Edge}, {44., 30., 1.23, Polish},
        {47., 28., .65, Edge}, {49., 25., .61, Oxide}, {50., 24., 1.05, Brass},
        {54., 23., 1.3, Gilt}, {56., 19., .64, Oxide}, {58., 14., .94, Steel},
        {61., 13., 1.23, Polish}, {63., 10., 1., Edge}}, Hub + Right * 216);
    for (int S : {-1, 1})
    {
        const V D = Up * S;
        Turn(M, D, {{0., 66., .78, Edge}, {20., 65.5, .99, Edge},
             {27., 65., 1.08, Flat}, {30., 63., .55, Oxide}, {31., 64., .6, Oxide},
             {33., 68., 1.19, Polish}, {36., 69., .97, Flat}, {44., 69., .9, Flat},
             {46., 68., 1.31, Polish}, {47., 66., .52, Oxide}, {49., 65., .57, Oxide},
             {50., 67., .98, Brass}, {52., 67., 1.2, Gilt}, {54., 64., .51, Oxide},
             {56., 64., .82, Edge}, {60., 66., 1.02, Flat}, {69., 66., 1.34, Polish},
             {72., 65., 1.38, Polish}, {77., 61., 1.17, Polish}, {79., 57., 1., Die}}, Hub, .042);
        for (int J = 0; J < 8; ++J)
        {
            double A = (J + .5) * UE_DOUBLE_PI / 4.;
            V N(cos(A), sin(A), 0);
            M.Oval(Hub + D * 39 + N * 67, {3., 3., 3.}, Brass, 8);
        }
    }
    Turn(M, Face, {{55., 43., .7, Oxide}, {64., 44., .92, Edge}, {67., 43., 1.12, Polish},
        {69., 41., .64, BlueSteel}, {70., 39., .91, Brass}, {72., 38., 1.22, Gilt},
        {73., 36., .66, Oxide}, {76., 34., .75, Edge}}, Hub);
}

// A counterweighted hammer with a cold, rune-cut face. Its handle
// pivots on the axle outside the work surface.
void Hammer(Mesh &M)
{
    M.Stem({0, 18, 79}, {0, 227, 79}, 17, 13, Oxide, 20);
    M.Stem({0, 53, 79}, {0, 146, 79}, 19, 16, Velvet.Woven(Grain::Braid, 1.2f, .8f), 16);
    for (int I = 0; I < 7; I++)
    {
        const V O(0, 54. + I * 16., 79);
        M.Stem(O, O + Right * 5, 19 - I * .45, 19 - I * .45, Brass, 16);
    }
    M.Stem({0, 152, 79}, {0, 217, 79}, 19, 13, Steel, 16);
    M.Stem({0, 162, 79}, {0, 173, 79}, 22, 21, Gilt, 16);
    HammerHead(M);
    for (int S : {-1, 1})
    {
        V A = Right * S * 45 + Face * 49;
        M.Stem(A + Up * 27, A + Up * 131, 5.8, 5.8, Steel, 10);
        M.Stem(A + Up * 51, A + Up * 107, 6, 6, Brass, 10);
        M.HornCurve(A + Up * 101, A + Up * 130 + Right * S * 45, A + Up * 170 + Right * S * 27, 9, Edge);
    }

    Inlay(M, {-78, 0, 79}, 30, Finish(Grain::Rune, 0x1c5674));
    Inlay(M, {-79, 0, 79}, 18, Ice);
    M.Oval({-80, 0, 79}, {5, 6, 8}, White, 14);
    M.Stem({0, 0, 158}, {0, 0, 170}, 24, 17, Gilt, 12);
    M.Stem({0, 0, 170}, {0, 0, 191}, 17, 1, Ice, 6);
}
void Axle(Mesh &M)
{
    const V Foot = Pivot - Face * 98 - Up * 310;
    Turn(M, Up, {{0., 47., .72, Iron}, {19., 47., .95, Edge}, {23., 45., 1.23, Steel},
        {29., 39., .73, Oxide}, {38., 34., 1., Edge}, {255., 31., .88, BlueSteel},
        {268., 35., 1., Edge}, {310., 35., .84, Iron}}, Foot);
    for (int I = 0; I < 4; ++I)
    {
        const V Seat = Foot + Up * (35. + I * 65.);
        Collar(M, Seat, 35. - I);
        Mount(M, Seat + Face * (42. - I), 16., Gilt);
    }

    // The wheel sits just behind the rotating haft. Turn its web down
    // between the bearing and the tooth roots to expose the bolt circle.
    const V Wheel = Pivot - Face * 69;
    Turn(M, Face, {{-46., 26., .75, Iron}, {-21., 26., .86, Edge}, {-18., 52., .66, Oxide},
        {-14., 57., .81, Edge}, {8., 57., .92, Edge}, {11., 55., 1.26, Polish},
        {11., 53., .95, Steel}, {10., 51., .61, Oxide}, {13., 49., 1.15, Gilt},
        {13., 47., .98, Brass}, {9., 45., .8, Brass}, {8., 44., .66, BlueSteel},
        {8., 36., .98, BlueSteel}, {11., 34., 1.12, Steel}, {13., 33., .69, Oxide},
        {16., 31., 1.18, Gilt}, {19., 31., .94, Brass}, {22., 28., .98, Edge}}, Wheel);
    constexpr int Teeth = 14;
    for (int K = 0; K < Teeth; ++K)
    {
        const double A = K * Trials::Tau / Teeth;
        const V Out = Right * cos(A) + Up * sin(A), Across = Up * cos(A) - Right * sin(A);
        const V Stud = Wheel + Out * 40 + Face * 8;
        M.Stem(Stud, Stud + Face * 2., 4.7, 4., Oxide, 14);
        M.Oval(Stud + Face * 2., {3., 3.4, 3.4}, Gilt, 10, true);

        // Taper each tooth toward the tip and chamfer the working face.
        auto Corner = [&](int I, double Depth, double Inset) {
            const bool Tip = I == 1 || I == 2;
            return Wheel + Face * Depth + Out * (Tip ? 71. - Inset : 53.) +
                   Across * (((Tip ? 6. : 9.) - Inset) * (I < 2 ? -1. : 1.));
        };
        for (int I = 0; I < 4; ++I)
        {
            const int J = (I + 1) % 4;
            const V Side = Corner(I, 0., 0.) + Corner(J, 0., 0.) - (Wheel + Out * 62) * 2.;
            M.Quad(Corner(I, -13., 0.), Corner(J, -13., 0.), Corner(J, 5., 0.), Corner(I, 5., 0.), Iron, Side);
            M.Quad(Corner(I, 5., 0.), Corner(J, 5., 0.), Corner(J, 8., 2.), Corner(I, 8., 2.), Polish, Face);
        }
        M.Quad(Corner(0, 8., 2.), Corner(1, 8., 2.), Corner(2, 8., 2.), Corner(3, 8., 2.), Edge, Face);
    }
}
FTransform Raised(double Degrees)
{
    const FQuat Turned(V(1, 0, 0), -FMath::DegreesToRadians(Degrees));
    return FTransform(Turned, Pivot - Turned.RotateVector(V(0, 216, 79)));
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
    ForgeParts[2]->SetWorldTransform(Raised(Lift) * FTransform(Center));
    ForgeLights[0]->SetLightColor(Good ? FLinearColor(.24, 1, .73) : FLinearColor(1, .39, .123));
    ForgeLights[0]->SetIntensity(2110 + Glow * 16923);
    ForgeLights[1]->SetIntensity(21104 + (QuestPreferences::ReducedMotion() ? 0. : 1545 * sin(Clock * 4.6) + 928 * cos(Clock * 6.91)));
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestSoulforgeTest, "Quest.Environment.Soulforge",
                                EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestSoulforgeTest::RunTest(const FString &Parameters)
{
    using namespace Meadow;
    // Read the section after construction. Checking the palette alone misses
    // later overrides, especially on the grip and the incandescent billet.
    auto Check = [&](const TCHAR *Name, bool Detailed, auto Build, std::initializer_list<Grain> Required) {
        Mesh Craft(Detailed);
        Build(Craft);
        auto *Piece = NewObject<UProceduralMeshComponent>();
        Craft.Apply(Piece, nullptr);
        const auto *Section = Piece->GetProcMeshSection(0);
        if (!TestNotNull(Name, Section))
            return;
        TSet<Grain> Found;
        int32 Plain = 0, Wrong = 0;
        for (const auto &P : Section->ProcVertexBuffer)
        {
            const Grain Role = Grain(P.Color.A);
            if (Role == Grain::Painted)
            {
                // Only the flame, glowing billet and luminous rune cores use plain color.
                Plain += P.UV1.X <= .3;
                continue;
            }
            Found.Add(Role);
            const bool Metal = Profile(Role).Metal > .5f;
            if (Role >= Grain::Count || P.UV1.Y >= 0. || Metal != (P.UV0.Y > .5))
                ++Wrong;
        }
        TestEqual(FString::Printf(TEXT("%s non-emissive paint on a physical surface"), Name), Plain, 0);
        TestEqual(FString::Printf(TEXT("%s invalid finish or metallic channel"), Name), Wrong, 0);
        for (Grain Role : Required)
            TestTrue(FString::Printf(TEXT("%s carries finish %d"), Name, int32(Role)), Found.Contains(Role));
    };
    Check(TEXT("Hall"), false, [](Mesh &M) { Temper::Hall(M); },
          {Grain::Stone, Grain::Brick, Grain::Rock, Grain::Iron, Grain::Bronze, Grain::Gold, Grain::Crystal});
    Check(TEXT("Axle"), false, Temper::Axle,
          {Grain::Steel, Grain::WornSteel, Grain::Iron, Grain::Bronze, Grain::Gold});
    Check(TEXT("Anvil"), true, [](Mesh &M) { Temper::Anvil(M); }, {Grain::Steel, Grain::WornSteel, Grain::Iron, Grain::Gold, Grain::Crystal});
    Check(TEXT("Hammer"), true, Temper::Hammer,
          {Grain::Steel, Grain::WornSteel, Grain::Iron, Grain::Bronze, Grain::Gold, Grain::Braid, Grain::Rune, Grain::Crystal});
    return true;
}
#endif

#include "RegionOpens.h"
#include "Async/ParallelFor.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "QuestTerrainArt.h"

// The half of the film that is the same for every region: three hired hands
// before a wall of fused stone, what is behind it, and the light on its way up.
namespace Cinema
{
namespace
{
using Meadow::Terra::Blend;
using V2D = FVector2D;
constexpr double Tau = UE_DOUBLE_PI * 2.;
const V Up(0., 0., 1.);
double Drift3(const V &P) { return FMath::PerlinNoise3D(P); }
// The hall runs along +X to the wall. Behind the wall the ground is gone.
constexpr double WallAt = 430., Brink = 655., DoorWide = 225., DoorSide = 250.;
const V Middle(2300., 0., 0.); // Of the shaft.
constexpr double ShaftWide = 1690., CoreAt = -1560., PoolAt = -2650., ShaftTop = 5600.;
constexpr double CoreSize = 2.55;

// Up one side of the door, around the arch and down the other.
V Door(double U, double Grow = 1.)
{
    const double Side = DoorSide, Round = UE_DOUBLE_PI * DoorWide, Whole = 2. * Side + Round;
    const double S = FMath::Clamp(U, 0., 1.) * Whole;
    V P;
    if (S < Side)
        P = V(0., -DoorWide, S);
    else if (S < Side + Round)
    {
        const double A = UE_DOUBLE_PI - (S - Side) / DoorWide;
        P = V(0., DoorWide * cos(A), Side + DoorWide * sin(A));
    }
    else
        P = V(0., DoorWide, Whole - S);
    P.Y *= Grow;
    P.Z = P.Z * FMath::Lerp(1., Grow, .72);
    return P;
}
double DoorHalf(double Z)
{
    return Z < DoorSide ? DoorWide : FMath::Sqrt(FMath::Max(0., DoorWide * DoorWide - FMath::Square(Z - DoorSide)));
}
} // namespace

const V RegionOpens::Down(-90000., 0., 0.);
const V RegionOpens::Hung = Middle + Up * CoreAt;

RegionOpens::Air::Air(const Lens &Camera) : Eye(Camera.Eye), Sight((Camera.Target - Camera.Eye).GetSafeNormal())
{
    Wide = (Up ^ Sight).GetSafeNormal(1.e-6, V(0., 1., 0.));
    Tall = Sight ^ Wide;
}
void RegionOpens::Air::Mote(V P, double Size, FLinearColor Tint, double Glow)
{
    const double Far = (P - Eye) | Sight;
    if (Glow < .01 || Far < 30.)
        return;
    Finish Dye(0xffffff, 1., 0., float(Glow * FMath::SmoothStep(30., 90., Far)));
    Dye.Color = Tint;
    Light.Glow(P, Wide * Size, Tall * Size, Dye);
}
void RegionOpens::Air::Puff(V P, double Size, FLinearColor Tint, double Body, double Key, double Turn)
{
    const double Far = (P - Eye) | Sight;
    // A cloud that the camera is inside of would be a flat card.
    Body *= FMath::SmoothStep(.35 * Size, 1.5 * Size, Far);
    if (Body > .006)
        Dust.Puff(P, (Wide * cos(Turn) + Tall * sin(Turn)) * Size, (Tall * cos(Turn) - Wide * sin(Turn)) * Size, Tint, Body, Key);
}
void RegionOpens::Shake(Lens &Camera, double T, double Power)
{
    const V Off(.4 * sin(T * 53.), sin(T * 61.) + .5 * sin(T * 97. + 1.), sin(T * 71. + 2.) + .5 * sin(T * 113.));
    Camera.Eye += Off * Power;
    Camera.Target += Off * (Power * .4);
    Camera.Roll += .08 * Power * sin(T * 47.);
}

void RegionOpens::BuildHall()
{
    const Finish Stone(0x8d8373, .9, 0., 0.), Old(0x5d5750, .93, 0., 0.);
    FRandomStream Pick(4101);
    int Seed = 0;
    auto Put = [&](V P, V Half, double Age) {
        Ashlar(Hall, P + V(Pick.FRandRange(-1.6, 1.6), Pick.FRandRange(-1.6, 1.6), Pick.FRandRange(-1., 1.)), V(Half.X - 1.3, 0., 0.), V(0., Half.Y - 1.3, 0.), V(0., 0., Half.Z - 1.1),
               Blend(Stone, Old, Age), ++Seed, Half.GetMax() > 60. ? 7 : 6);
    };
    // The floor, worn in the middle, runs on through the door to the brink.
    for (int I = 0; I < 19; ++I)
        for (int J = -4; J <= 4; ++J)
        {
            const double X = Brink - 62. - 118. * I, Y = J * 112. + (I % 2 ? 28. : -28.);
            if (X > WallAt && FMath::Abs(Y) > 250.)
                continue;
            // The last row has broken away unevenly.
            const double Cut = I ? 0. : 16. + 14. * sin(J * 2.3);
            Put(V(X - Cut, Y, -16. - 2. * Pick.FRand()), V(59. - Cut, 56., 16.), .3 + .35 * Pick.FRand());
        }
    for (double S : {-1., 1.})
    {
        // Courses of cut stone, and round pillars that carry the vault.
        for (int K = 0; K < 6; ++K)
            for (int I = 0; I < 13; ++I)
                Put(V(WallAt - 40. - 156. * I - (K % 2 ? 78. : 0.), S * (508. + 6. * Pick.FRand()), 31. + 62. * K), V(77., 38., 31.), .25 + .45 * Pick.FRand() + .2 * (K == 0));
        for (int I = 0; I < 5; ++I)
        {
            const double X = WallAt - 150. - 400. * I;
            for (int K = 0; K < 6; ++K)
            {
                const double Girth = K == 0 ? 62. : K == 5 ? 60. : 47., Half = K == 0 || K == 5 ? 22. : 38.;
                const double Z = K == 0 ? 22. : K == 5 ? 370. : 44. + 38. + 76. * (K - 1);
                Put(V(X, S * 430., Z), V(Girth, Girth, Half), .2 + .3 * Pick.FRand());
            }
            // A rib of the vault.
            for (int K = 0; K < 8; ++K)
            {
                const double A = (K + .5) / 8. * UE_DOUBLE_PI * .5;
                const V P(X, S * 436. * cos(A), 388. + 268. * sin(A)), Way = V(0., -S * 436. * sin(A), 268. * cos(A)).GetSafeNormal(), Out = V(0., S * 268. * cos(A), 436. * sin(A)).GetSafeNormal();
                Ashlar(Hall, P, V(34., 0., 0.), Way * 38., Out * 27., Blend(Stone, Old, .2 + .3 * Pick.FRand()), ++Seed, 6);
            }
        }
    }
    Rockface Vault;
    Vault.Depth = 15.;
    Vault.Block = 120.;
    Vault.Pale = Old.Shade(1.2);
    Vault.Dark = Old.Shade(.5);
    Cliff(Hall, 150, 90, [](double U, double W) {
        const double A = UE_DOUBLE_PI * W;
        return V(FMath::Lerp(WallAt + 20., -1750., U), 545. * cos(A), 372. + 322. * sin(A));
    }, Vault, V(-600., 0., 100.));
    // Left behind by the garrison: a rack, crates, a fallen drum of a pillar.
    for (int I = 0; I < 7; ++I)
        Rubble(Hall, V(WallAt - 60. - 50. * I * Pick.FRand(), (I % 2 ? 1. : -1.) * Pick.FRandRange(290., 400.), 13.), V(30., 34., 24.) * Pick.FRandRange(.5, 1.2), Stone, 900 + I);
    for (int I = 0; I < 60; ++I)
        Rubble(Hall, V(Pick.FRandRange(-500., WallAt - 20.), Pick.FRandRange(-380., 380.), 2.), V(1.) * Pick.FRandRange(2., 8.), Stone.Shade(.8), 1000 + I, 0., 4);
    const Finish Wood(0x4a3423, .9, 0., 0.);
    for (const auto &[X, Y, S] : {TTuple<double, double, double>{120., -372., 46.}, {30., -384., 38.}, {92., -368., 34.}})
    {
        const double Z = X < 100. && X > 50. ? 126. : S;
        for (int K = 0; K < 5; ++K)
            Ashlar(Hall, V(X, Y, Z - S + S * .4 * K + S * .2), V(S, 0., 0.), V(0., S, 0.), V(0., 0., S * .19), Wood, ++Seed, 5);
        for (double A : {-1., 1.})
            for (double B : {-1., 1.})
                Iron.Block(V(X + A * S * .95, Y + B * S * .95, Z), V(4., 4., S * 1.03), Finish(0x2e2a28, .55, .75, 0.));
    }
}

void RegionOpens::BuildSeal()
{
    const Region &R = About();
    Rockface Frame;
    Frame.Depth = 26.;
    Frame.Block = 105.;
    Frame.Pale = Finish(0x857b6d, .9, 0., 0.);
    Frame.Dark = Finish(0x3b3733, .94, 0., 0.);
    const auto Grown = [](double U, double W, double X) {
        V P = Door(U, FMath::Lerp(1., 2.75, W));
        P.X = X;
        return P;
    };
    Cliff(Portal, 170, 60, [&](double U, double W) { return Grown(U, W, WallAt); }, Frame, V(-600., 0., 200.));
    Cliff(Portal, 90, 30, [&](double U, double W) { return Grown(U, W, WallAt + 105.); }, Frame, V(3000., 0., 200.));
    Frame.Depth = 13.;
    Cliff(Portal, 170, 20, [&](double U, double W) { return Grown(U, 0., WallAt + 105. * W); }, Frame, V(WallAt + 50., 0., 200.));

    // Stone that once ran like wax over whatever stood here. It breaks along
    // lines that are already in it.
    constexpr int Across = 6, High = 7;
    FRandomStream Pick(4102);
    V2D Grid[High + 1][Across + 1];
    for (int J = 0; J <= High; ++J)
        for (int I = 0; I <= Across; ++I)
        {
            const bool Rim = !I || !J || I == Across || J == High;
            // Every other row is shifted, so that nothing looks laid by hand.
            Grid[J][I] = V2D((I + (Rim ? 0. : (J % 2 ? .27 : -.27) + Pick.FRandRange(-.24, .24))) / Across, (J + (Rim ? 0. : Pick.FRandRange(-.36, .36))) / High);
        }
    constexpr double Top = DoorSide + DoorWide;
    auto Front = [](double S, double H) {
        const double Z = H * Top, Y = (2. * S - 1.) * (DoorHalf(FMath::Min(Z, Top - 6.)) + 64.);
        // Long drips and sagging folds.
        const double Run = FMath::PerlinNoise3D(V(Y * .021, Z * .0035, 3.)), Fold = FMath::PerlinNoise3D(V(Y * .055, Z * .011, 8.)), Fine = Fractal(V(Y, Z, 0.) * .05, 3);
        const double Belly = 34. * (1. - FMath::Square(2. * S - 1.)) + 22. * (1. - H);
        return V(WallAt + 42. - Belly - 34. * Run - 13. * Fold - 4. * Fine, Y, Z);
    };
    for (int J = 0; J < High; ++J)
        for (int I = 0; I < Across; ++I)
        {
            auto Piece = MakeUnique<Chunk>();
            const V2D A = Grid[J][I], B = Grid[J][I + 1], C = Grid[J + 1][I], D = Grid[J + 1][I + 1];
            auto Flat = [&](double U, double W) {
                // No crack is straight. Both sides of one bend the same way.
                const V2D Q = FMath::Lerp(FMath::Lerp(A, B, U), FMath::Lerp(C, D, U), W);
                return Q + V2D(FMath::PerlinNoise2D(Q * 7.3) + .6 * FMath::PerlinNoise2D(Q * 19.), FMath::PerlinNoise2D(Q * 8.1 + V2D(5., 9.)) + .6 * FMath::PerlinNoise2D(Q * 21. + V2D(3., 1.))) * .045;
            };
            const V2D Mid = Flat(.5, .5);
            Piece->Home = Front(Mid.X, Mid.Y) + V(30., 0., 0.);
            const V Home = Piece->Home;
            const double Near = FMath::Sqrt(FMath::Square((Mid.X - .5) * 2.) + FMath::Square((Mid.Y - .42) * 2.));
            const double First = Warm + 1.7 * Near + .2 * Pick.FRand();
            constexpr int Fine = 31;
            // A little smaller than its place, so that the light shows between.
            auto Skin = [&](double U, double W) {
                const V2D Q = Flat(U, W);
                const V P = Front(Q.X, Q.Y);
                const Shard S = Cinema::Split(P / 38.);
                const double Rim = FMath::Min(FMath::Min(U, 1. - U), FMath::Min(W, 1. - W));
                return P + V(6. * exp(-Rim * 26.) - 3.4 * S.Step - 3. * S.Slant + 3. * exp(-S.Edge * 10.), 0., 0.) - Home;
            };
            Piece->Shape.Patch(Fine, Fine, [&](int K, int L) -> Mesh::PatchSample {
                const double U = 1. - K / (Fine - 1.), W = L / (Fine - 1.);
                const V P = Skin(U, W);
                const V N = ((Skin(U, W + .02) - Skin(U, W - .02)) ^ (Skin(U + .02, W) - Skin(U - .02, W))).GetSafeNormal();
                const double Rim = FMath::Min(FMath::Min(U, 1. - U), FMath::Min(W, 1. - W));
                const double Heat = (.62 + .30 * FMath::PerlinNoise3D((P + Home) * .021)) * exp(-Rim * 13.) + .30 * exp(-Near * 1.4);
                return {P, N | V(-1., 0., 0.) ? N : -N, Heated(R.Seal.Shade(.75 + .5 * Pick.FRand() * .3 + .25 * FMath::PerlinNoise3D((P + Home) * .03)), Heat, First + 1.5 * Rim)};
            });
            Cinema::Breaks(Piece->Shape, Fine, 11, Skin, Home, V(62., 0., 0.), .18, 26., R.Seal.Shade(.6), [First](double Deep) { return First + .3 * Deep; });
            Piece->Shape.Patch(5, 5, [&](int K, int L) -> Mesh::PatchSample {
                const V P = Skin(K / 4., L / 4.);
                return {P * V(1., .82, .82) + V(62., 0., 0.), V(1., 0., 0.), Heated(R.Seal.Shade(.5), .45, First)};
            });
            // It falls away from the crew. The middle goes first.
            Piece->Late = .34 * Near + .16 * Pick.FRand() + .20 * Mid.Y;
            Piece->Push = V(Pick.FRandRange(250., 520.) * (1.25 - .4 * Near), (Mid.X - .5) * Pick.FRandRange(60., 260.), Pick.FRandRange(-30., 170.));
            Piece->Spin = V(Pick.FRandRange(-90., 90.), Pick.FRandRange(-190., -30.), Pick.FRandRange(-80., 80.));
            Wall.Add(MoveTemp(Piece));
        }
}

void RegionOpens::BuildAbyss()
{
    const Region &R = About();
    Rockface Rock;
    Rock.Depth = 185.;
    Rock.Block = 420.;
    Rock.Bed = 330.;
    Rock.Pale = R.Pale;
    Rock.Dark = R.Dark;
    Rock.Seed = 5;
    Rock.Rough = [](const V &P) {
        // Plain behind the portal, so that the two fit.
        const double Side = FMath::Max(FMath::Abs(P.Y) - 420., FMath::Max(-P.Z - 60., P.Z - 640.));
        return P.X < 1200. ? FMath::SmoothStep(-40., 420., Side) : 1.;
    };
    Rock.Heat = [](const V &P, double Crack) {
        // The heat climbs, and each crack takes its own time.
        const double Rise = P.Z - CoreAt;
        const double When = P.Z < 0. ? Ignite + .5 + FMath::Abs(Rise) / 1050. : Climb - .25 + (Rise + CoreAt) / 1950.;
        const double Vein = FMath::SmoothStep(-.05, .34, Drift3(P * V(.0016, .0016, .0007) + V(3., 9., 1.)));
        const double Low = 1. - FMath::SmoothStep(PoolAt, PoolAt + 620., P.Z);
        return V2D(FMath::Clamp(Crack * (.34 + .60 * Vein) + .42 * Low, 0., .82), When + .5 * FMath::PerlinNoise3D(P * .004));
    };
    auto Side = [](double A, double Z) {
        const double Deep = FMath::SmoothStep(-400., PoolAt, Z), Wide = ShaftWide * (1. + .22 * Deep + .10 * FMath::SmoothStep(900., 4000., Z));
        return Middle + V(cos(A) * Wide, sin(A) * Wide, Z);
    };
    // All around but for the side with the hall, and then that side above and
    // below the door.
    constexpr double Gap = .27;
    const V Axis = Middle + V(0., 0., 400.);
    Cliff(Abyss, 250, 320, [&](double U, double W) { return Side(FMath::Lerp(-UE_DOUBLE_PI + Gap, UE_DOUBLE_PI - Gap, U), FMath::Lerp(PoolAt - 60., ShaftTop, W)); }, Rock, Axis);
    Cliff(Abyss, 26, 90, [&](double U, double W) { return Side(UE_DOUBLE_PI - Gap + 2. * Gap * U, FMath::Lerp(PoolAt - 60., -24., W)); }, Rock, Axis);
    Cliff(Abyss, 26, 130, [&](double U, double W) { return Side(UE_DOUBLE_PI - Gap + 2. * Gap * U, FMath::Lerp(570., ShaftTop, W)); }, Rock, Axis);
    // A lip of rock under the last stones of the hall.
    Rockface Lip = Rock;
    Lip.Depth = 34.;
    Lip.Block = 130.;
    Lip.Bed = 0.;
    Lip.Rough = nullptr;
    Cliff(Abyss, 90, 40, [](double U, double W) {
        const double A = FMath::Lerp(-1.35, 1.35, U), Out = FMath::Lerp(1., .15, W * W);
        return V(WallAt + 60. + (Brink - WallAt - 74.) * Out * cos(A), 300. * sin(A) * (.35 + .65 * Out), -30. - 420. * W);
    }, Lip, V(3000., 0., 200.));

    // What rushes past on the way up, at different distances: broken ledges,
    // beams and chains. At the top is a round hole with the evening in it.
    FRandomStream Pick(41);
    int Seed = 700;
    const Finish Cut = Blend(R.Pale, R.Dark, .35), Wood(0x3a2a22, .9, 0., 0.), Iron2(0x2c2827, .5, .85, 0.);
    for (int K = 0; K < 13; ++K)
    {
        const double Z = -820. + 480. * K, A = 2.4 * K + .4, Out2 = 1560. - 210. * Pick.FRand();
        for (int I = 0; I < 9; ++I)
            if (const double B = A + (I - 4) * .105; I % 8 || K % 2)
                Ashlar(Rungs, Middle + V(cos(B) * Out2, sin(B) * Out2, Z + Pick.FRandRange(-9., 9.)), V(cos(B), sin(B), 0.) * Pick.FRandRange(190., 260.), V(-sin(B), cos(B), 0.) * 80., Up * 52., Blend(Cut, R.Dark, .5 * Pick.FRand()), ++Seed, 4);
        if (K % 2)
        {
            // Beams cross the far side, away from the camera.
            const double B = .35 + .75 * Pick.FRand() + .5 * (K % 4), Off = Pick.FRandRange(520., 980.);
            const V N2(cos(B), sin(B), 0.);
            Ashlar(Rungs, Middle + N2 * Off + Up * (Z + 220.), V(-N2.Y, N2.X, .05) * 1700., N2 * 34., Up * 42., Wood, ++Seed, 5);
        }
    }
    for (const auto &[Angle, Off] : {TPair<double, double>{-1.25, 700.}, {-2.75, 760.}, {.5, 380.}, {1.6, 1150.}, {3.0, 1250.}})
        Chain(Rungs, Middle + V(cos(Angle) * Off, sin(Angle) * Off, ShaftTop), Middle + V(cos(Angle) * Off, sin(Angle) * Off, 1250. - Off), 1., 62., Iron2);
    Rockface Rim = Rock;
    Rim.Depth = 22.;
    Rim.Rough = nullptr;
    auto Hole = [](double A) { return 800. + 58. * sin(A * 2. + 1.) + 34. * sin(A * 3. + 2.3) + 20. * sin(A * 5. + .6) + 9. * sin(A * 11. + 4.); };
    Cliff(Rungs, 150, 26, [Hole](double U, double W) {
        const double A = Tau * U, In = Hole(A);
        return Middle + V(cos(A), sin(A), 0.) * FMath::Lerp(2900., In, W) + Up * (ShaftTop - 620. + 790. * FMath::Sqrt(W));
    }, Rim, Middle + Up * 2500.);
    // A worn lip, so that the edge against the sky is stone and not splinters.
    Rungs.Patch(181, 13, [&](int I, int J) -> Mesh::PatchSample {
        const double A = I * Tau / 180., B = J * Tau / 12.;
        const V Out(cos(A), sin(A), 0.), N = Out * cos(B) + Up * sin(B);
        const V Along(cos(A) * 6., sin(A) * 6., 2. * sin(B));
        const double Thick = 120. + 34. * Fractal(Along, 3);
        return {Middle + Out * (Hole(A) + 50.) + Up * (ShaftTop + 150.) + N * Thick, N, Blend(R.Pale, R.Dark, .75 + .2 * FMath::PerlinNoise3D(Along * 2.))};
    });
    Opening.Patch(49, 7, [&](int I, int J) -> Mesh::PatchSample {
        const double A = I * Tau / 48., Off = 5200. * J / 6.;
        return {Middle + V(cos(A) * Off, sin(A) * Off, ShaftTop + 900.), -Up, Finish(0xdf8184, 1., 0., .8)};
    });

    Pool.Patch(120, 120, [&](int I, int J) -> Mesh::PatchSample {
        const double X = (I / 119. - .5) * 4900., Y = (J / 119. - .5) * 4900.;
        const V P = Middle + V(X, Y, PoolAt + 14. * Fractal(V(X, Y, 0.) * .004, 2));
        return {P, Up, Heated(R.Dark.Shade(.7), .86 + .28 * FMath::PerlinNoise3D(V(X, Y, 0.) * .0021), 0.)};
    });
}

void RegionOpens::BuildCore()
{
    const Region &R = About();
    const V Here = Middle + V(0., 0., CoreAt);
    const Finish Black(0x241f20, .7, .1, 0.), Brass(0xb08a45, .34, .9, 0.), Iron2(0x2c2827, .5, .85, 0.);
    // Four arms of rock reach in from the walls and hold a socket.
    Rockface Arm;
    Arm.Depth = 46.;
    Arm.Block = 150.;
    Arm.Pale = R.Pale;
    Arm.Dark = R.Dark;
    Arm.Heat = [Here](const V &P, double Crack) { return V2D(Crack * .8, Ignite + .25 + (P - Here).Size() / 1500.); };
    for (int K = 0; K < 4; ++K)
    {
        const double A = (K + .5) * Tau / 4. + .2;
        const V Out(cos(A), sin(A), 0.), Side(-sin(A), cos(A), 0.);
        for (int S : {0, 1})
            Cliff(Socket, 80, 26, [&](double U, double W) {
                const double T = FMath::Lerp(1.03, .0, U), B = UE_DOUBLE_PI * (W + S);
                const double Thick = FMath::Lerp(88., 330., T * T);
                return Here + Out * FMath::Lerp(395., 2150., T) + Up * (-150. - 330. * T * T + Thick * .8 * sin(B)) + Side * (Thick * cos(B));
            }, Arm, Here + (S ? -Up : Up) * 3000. + Out * 1200.);
    }
    auto Hoop = [&](Mesh &M, double Radius, double Z, double Thick, double Tall, Finish Dye, int Sides) {
        M.Patch(Sides + 1, 13, [&](int I, int J) -> Mesh::PatchSample {
            const double A = I * Tau / Sides, B = J * Tau / 12.;
            const V Out(cos(A), sin(A), 0.), N = (Out * (cos(B) / Thick) + Up * (sin(B) / Tall)).GetSafeNormal();
            const double Square = FMath::Pow(FMath::Pow(FMath::Abs(cos(B)), 5.) + FMath::Pow(FMath::Abs(sin(B)), 5.), -.2);
            return {Out * (Radius + Thick * cos(B) * Square) + Up * (Z + Tall * sin(B) * Square), N, Dye.Shade(.86 + .2 * FMath::PerlinNoise3D(V(A * 9., B, Radius)))};
        });
    };
    // The cage and its socket turn against the core inside.
    Hoop(Cage, 400., -152., 46., 34., Black, 90);
    Hoop(Cage, 352., -112., 9., 8., Brass, 90);
    Hoop(Cage, 446., -116., 7., 7., Brass, 90);
    for (int K = 0; K < 24; ++K)
    {
        const double A = K * Tau / 24.;
        Cage.Oval(V(cos(A) * 400., sin(A) * 400., -116.), V(11., 11., 8.), Brass, 10, true);
    }
    for (int K = 0; K < 10; ++K)
    {
        // Curved ribs like the setting of a jewel.
        const double A = K * Tau / 10.;
        const V Out(cos(A), sin(A), 0.), Side(-sin(A), cos(A), 0.);
        constexpr int Steps = 26, Round = 8;
        auto Path = [&](double T) {
            const double B = FMath::Lerp(-.36, 1.30, T) + .0;
            return Out * (384. * cos(B) * (1. - .12 * T)) + Up * (430. * sin(B)) + Side * (46. * sin(T * 4.2));
        };
        Cage.Patch(Steps + 1, Round + 1, [&](int I, int J) -> Mesh::PatchSample {
            const double T = I / double(Steps), B = J * Tau / Round;
            const V Way = (Path(T + .01) - Path(T - .01)).GetSafeNormal(), Face = V::VectorPlaneProject(Path(T), Way).GetSafeNormal(), Over = Way ^ Face;
            const V N = Face * cos(B) + Over * sin(B);
            const double Thick = FMath::Lerp(19., 8., T);
            return {Path(T) + Face * (cos(B) * Thick * 1.3) + Over * (sin(B) * Thick * .8), N, (I % 13 == 6 ? Brass : Iron2)};
        });
    }
    Hoop(Cage, 116., 402., 13., 10., Brass, 48);
    Hoop(Cage, 344., 176., 7., 13., Iron2, 90);
    for (int K = 0; K < 3; ++K)
    {
        const double A = K * Tau / 3. + .7;
        Chain(Iron, Here + V(cos(A) * 108., sin(A) * 108., 408.), Middle + V(cos(A) * 1500., sin(A) * 1500., 1450.), 120., 44., Iron2);
    }
    Heart(Gem, Fire);
}

void RegionOpens::Draft()
{
    Lines = Spoken();
    const TFunction<void()> Work[] = {[this] { DraftLand(); }, [this] { BuildAbyss(); }, [this] { BuildHall(); }, [this] { BuildSeal(); },
                                      [this] {
                                          BuildCore();
                                          Lantern(LampIron, LampGlass);
                                      },
                                      [this] { Compose(Sound); }};
    ParallelFor(UE_ARRAY_COUNT(Work), [&](int I) { Work[I](); }, EParallelForFlags::Unbalanced);
    Shaft = Abyss.Tiles(1800.);
}

void RegionOpens::Raise(Set &Whole)
{
    using EPaint = Set::EPaint;
    // Write down what belongs to which of the two places.
    auto Half = [&Whole](TArray<UProceduralMeshComponent *> &Parts) {
        Set Stage = Whole;
        Stage.Put = [&Whole, &Parts](Mesh &M, EPaint Paint, bool Shadow, FTransform Place) {
            auto *Part = Whole.Put(M, Paint, Shadow, Place);
            Parts.Add(Part);
            return Part;
        };
        return Stage;
    };
    Set Stage = Half(Underground);
    const FTransform There(Down);
    for (Mesh *M : {&Hall, &Portal})
        Rocks.Add(Stage.Skin(Stage.Put(*M, EPaint::Magma, true, There)));
    const int Near = Underground.Num();
    Rocks.Add(Stage.Skin(Stage.Put(Socket, EPaint::Magma, true, There)));
    // The core is in the middle of the shaft, so its walls throw no shadow that
    // anybody could see.
    for (Mesh &M : Shaft)
        Rocks.Add(Stage.Skin(Stage.Put(M, EPaint::Magma, false, There)));
    Rocks.Add(Stage.Skin(Stage.Put(Rungs, EPaint::Magma, false, There)));
    Stage.Put(Opening, EPaint::Solid, false, There);
    Stage.Put(Iron, EPaint::Solid, true, There);
    // None of this ever moves, so the lamps draw its shadows once.
    for (auto *Part : Underground)
        Part->SetMobility(EComponentMobility::Stationary);
    PoolSkin = Stage.Skin(Stage.Put(Pool, EPaint::Magma, false, There));
    PoolSkin->SetVectorParameterValue(TEXT("Flow"), FLinearColor(26.f, 11.f, 0.f));
    const V Here = Down + Middle + V(0., 0., CoreAt);
    Setting = Stage.Put(Cage, EPaint::Solid, true, FTransform(Here));
    Jewel = Stage.Put(Gem, EPaint::Solid, false, FTransform(FRotator::ZeroRotator, Here, V(CoreSize)));
    auto *Burning = Stage.Put(Fire, EPaint::Magma, false, FTransform(FRotator::ZeroRotator, Here, V(CoreSize)));
    FireSkin = Stage.Skin(Burning);
    FireSkin->SetVectorParameterValue(TEXT("Flow"), FLinearColor(0.f, 0.f, 34.f));
    FireSkin->SetVectorParameterValue(TEXT("Tint"), About().Heat);
    FireSkin->SetScalarParameterValue(TEXT("Tinted"), About().Heat.A);
    for (int I = Near; I < Underground.Num(); ++I)
        Beyond.Add(Underground[I]);
    for (auto &Piece : Wall)
    {
        Piece->Part = Stage.Put(Piece->Shape, EPaint::Magma, true, FTransform(Down + Piece->Home));
        Piece->Skin = Stage.Skin(Piece->Part);
    }
    for (int I = 0; I < 3; ++I)
    {
        Crew[I].Cast(Stage.Figure(I ? TEXT("Mercenary") : TEXT("Captain")));
        Stance Still;
        Still.Feet = Down;
        Crew[I].Pose(Still);
        Mesh A = LampIron, B = LampGlass;
        Lamps[I][0] = Stage.Put(A, EPaint::Solid, false, There);
        Lamps[I][1] = Stage.Put(B, EPaint::Solid, false, There);
        LanternLamp[I] = Stage.Lamp(Down, 1500., FLinearColor(1.f, .56f, .22f), I == 0);
        // It is close to what it lights, and soft.
        LanternLamp[I]->ShadowResolutionScale = .5f;
    }
    Mesh Blank(false);
    Flames = Stage.Put(Blank, EPaint::Flame, false, There);
    FlameSkin = Stage.Skin(Flames);
    Motes = Whole.Put(Blank, EPaint::Glow, false, FTransform::Identity);
    Billows = Whole.Put(Blank, EPaint::Smoke, false, FTransform::Identity);
    CoreLamp = Stage.Lamp(Here, 7600., About().Light, true);
    CoreLamp->SetSourceRadius(110.f);
    PoolLamp = Stage.Lamp(Down + Middle + V(0., 0., PoolAt + 420.), 4200., FLinearColor(1.f, .30f, .06f), false);
    SealLamp = Stage.Lamp(Down + V(WallAt + 170., 0., 190.), 1900., FLinearColor(1.f, .36f, .09f), true);
    Racing = Stage.Lamp(Down + Middle, 3400., About().Light, false);
    Set Land2 = Half(Outdoors);
    RaiseLand(Land2);
}

void RegionOpens::Leave(UProceduralMeshComponent *Part, TFunctionRef<double(double X, double Y)> Goes, double Lasts)
{
    const FBox Box = Part->CalcBounds(FTransform::Identity).GetBox();
    double Last = 0.;
    for (const double X : {Box.Min.X, Box.Max.X})
        for (const double Y : {Box.Min.Y, Box.Max.Y})
            Last = FMath::Max(Last, Goes(X, Y));
    Leaving.Add({Part, Last + Lasts});
}
void RegionOpens::Clear(double T) const
{
    for (const auto &[Part, Gone] : Leaving)
        Part->SetVisibility(T < Gone);
}

// How far the core has woken. It catches, falters and then burns.
double RegionOpens::Woken(double T) const
{
    const double Age = T - Ignite;
    return Age < 0. ? 0. : .55 * exp(-FMath::Square((Age - .10) / .09)) + Ease(Age, .32, 1.5) + .35 * exp(-FMath::Square((Age - .62) / .16));
}

void RegionOpens::PlayDeep(double T, Shot &Out)
{
    Lens &Cam = Out.Camera;
    Mood &Light = Out.Light;
    // No sun has ever been here. Lanterns and the heat are the only light.
    Light.Sun = 0.;
    Light.Sky = 0.;
    Light.Face = Light.Rim = Light.Bounce = Light.Fill = 0.;
    Light.Air = FLinearColor(.050f, .026f, .020f);
    Light.Veil = 500.;
    Light.Density = .10;
    Light.Haze = .75;
    Light.Bloom = .62;
    Light.Vignette = .5;
    const double Awake = Woken(T), Burst = Ease(T, Break, Break + .5);
    const double Sway = sin(T * .9) + .5 * sin(T * 1.7);
    const double Flicker = 1. + .07 * sin(T * 11.) + .05 * sin(T * 17.3) + .04 * sin(T * 29.);

    // The crew. The captain goes up to the wall and lays a hand near it.
    Stance Who[3];
    Stance &Captain = Who[0];
    {
        constexpr double Pace = 96., Stop = WallAt - 118., Arrive = 2.3, Brake = .9;
        const double Yet = FMath::Max(0., Arrive - T), Gone = Yet >= Brake ? Pace * (Yet - Brake * .5) : Pace * Yet * Yet / Brake * .5;
        Captain.Feet = V(Stop - Gone, -52., 0.);
        Captain.Steps = 40. - Gone / Actor::StepLength;
        Captain.Walk = Ease(Yet, 0., Brake * .8);
        const double Back = Ease(T, Break - .75, Break + .15) * (1. - .85 * Ease(T, Break + 1.0, Break + 2.1));
        // A step back when it moves, with an arm before the face.
        Captain.Feet.X -= 74. * Back;
        Captain.Steps -= .5 * Back;
        Captain.Walk = FMath::Max(Captain.Walk, .8 * sin(UE_DOUBLE_PI * FMath::Clamp((T - Break + .75) / .9, 0., 1.)));
        Captain.Heading = -4. - 26. * Back;
        Captain.Look = 6. - 10. * Back;
        Captain.Nod = 3. + 10. * Back;
        Captain.Lean = 3. - 13. * Back;
        Captain.Crouch = 11. * Back;
        Captain.Twist = -14. * Back;
        Captain.Right.On = Back;
        Captain.Right.At = V(Stop - 24., -34., 218.);
        Captain.Right.Bend = 20.;
        Captain.Right.Roll = 40.;
        Captain.Left.On = 1.;
        // The lantern goes up to look at the stone.
        const double Raise = Ease(T, 1.9, 2.9) * (1. - Back);
        Captain.Left.At = Captain.Feet + FMath::Lerp(V(46., -30., 152. + 2. * Sway - 14. * Back), V(44., -58., 226. + Sway), Raise);
        Captain.Look -= 7. * Raise;
        Captain.Nod -= 9. * Raise;
        Captain.Left.Roll = 80.;
        Captain.Left.Bend = 0.;
    }
    const double Flinch = Ease(T, Break - .1, Break + .35);
    for (int I : {1, 2})
    {
        Stance &One = Who[I];
        One.Feet = I == 1 ? V(128., 148., 0.) : V(66., -196., 0.);
        if (I == 1 && T >= Break - .35)
            One.Feet = V(20., 60., 0.); // Out of the way of the second camera.
        One.Heading = I == 1 ? -14. : 17.;
        One.Look = (I == 1 ? -7. : 5.) + 3. * sin(T * .7 + I);
        One.Nod = 2. - 8. * Flinch;
        One.Lean = 4. - 13. * Flinch;
        One.Crouch = 13. * Flinch;
        One.Twist = (I == 1 ? -12. : 12.) * Flinch;
        One.Right.On = Flinch;
        One.Right.At = One.Feet + V(34., I == 1 ? -8. : 12., 214.);
        One.Right.Roll = 50.;
        One.Left.On = 1.;
        One.Left.At = One.Feet + (I == 1 ? V(20., -56., 116.) : V(30., -44., 178.)).RotateAngleAxis(One.Heading, Up) + V(0., 0., Sway);
        One.Left.Roll = 80.;
    }
    if (T >= Gaze)
    {
        // They come out onto the last stones and look down.
        Captain.Feet = V(Brink - 58., -44., 0.);
        Captain.Walk = 0.;
        Captain.Steps = 10.;
        Captain.Heading = 4.;
        Captain.Look = T < Face ? 0. : 5. * sin(T * .8);
        // The eyes go along when the light starts on its way up.
        Captain.Nod = T < Face ? 17. : 14. - 22. * Ease(T, Climb - 1.1, Climb + .1);
        Captain.Tilt = T < Face ? 0. : -4. * Ease(T, Face + .2, Climb);
        Captain.Breath = T < Face ? 1.2 : 2.2;
        Captain.Lean = 6. - 5. * Ease(T, Ignite, Ignite + .5);
        Captain.Eyes = .22 + .30 * Swell(T, Ignite, Ignite + .12, Ignite + .5, Ignite + 1.3) + (T > Face ? .08 : 0.);
        Captain.Jaw = .25 * Ease(T, Face, Face + 1.);
        Captain.Right.On = 0.;
        Captain.Left.At = Captain.Feet + V(40., -46., 150. + Sway);
        Who[1].Feet = V(Brink - 170., 150., 0.);
        Who[1].Heading = -8.;
        Who[2].Feet = V(Brink - 300., -170., 0.);
        Who[2].Heading = 10.;
        for (int I : {1, 2})
        {
            Who[I].Right.On = 0.;
            Who[I].Crouch = 0.;
            Who[I].Lean = 6.;
            Who[I].Nod = 12.;
            Who[I].Left.At = Who[I].Feet + V(38., -44., 146. + Sway);
        }
    }

    if (T < Break - .35)
    {
        Out.Cut = 1;
        const double S = Ease(T, -.6, Break + 1.);
        Cam.Eye = FMath::Lerp(V(-318., 96., 118.), V(-196., 62., 132.), S) + V(0., 0., Sway);
        Cam.Target = FMath::Lerp(V(420., -26., 206.), V(430., -16., 208.), S);
        Cam.View = 52.;
        Cam.Focus = 620.;
        Cam.Stop = 5.;
        Shake(Cam, T, .5 * Ease(T, 3.3, 4.4));
    }
    else if (T < Gaze)
    {
        Out.Cut = 2;
        const double S = Ease(T, Break - .35, Gaze);
        Cam.Eye = FMath::Lerp(V(150., 322., 118.), V(96., 300., 134.), S);
        Cam.Target = FMath::Lerp(V(360., -40., 186.), V(372., -30., 188.), S);
        Cam.View = 60.;
        Cam.Focus = 470.;
        Cam.Stop = 5.;
        Shake(Cam, T, 1. + 7. * exp(-FMath::Max(0., T - Break) * 1.9) * Burst);
    }
    else if (T < Face)
    {
        Out.Cut = 3;
        const double S = Ease(T, Gaze - .8, Face + .5);
        Cam.Eye = FMath::Lerp(V(424., 40., 352.), V(462., 52., 330.), S) + V(0., 0., Sway);
        Cam.Target = Cam.Eye + FMath::Lerp(V(1., -.06, -.72), V(1., -.03, -.86), S) * 400.;
        Cam.View = 66.;
        Cam.Focus = FMath::Lerp(330., 2000., Ease(T, Ignite - .7, Ignite + .5));
        Cam.Stop = 5.;
        Shake(Cam, T, 3.4 * Swell(T, Ignite + .2, Ignite + .5, Ignite + .6, Ignite + 2.));
    }
    else if (T < Climb)
    {
        Out.Cut = 4;
        const double S = Ease(T, Face - .4, Climb + .4);
        const V Head = Captain.Feet + V(24., 0., 212.);
        Cam.Eye = Head + FMath::Lerp(V(166., 70., -34.), V(140., 58., -26.), S) + V(0., 0., .4 * Sway);
        Cam.Target = Head + V(-6., 7., -4.);
        Cam.View = 37.;
        Cam.Stop = 3.2;
    }
    else
    {
        // Past the core and up, after the light.
        Out.Cut = 5;
        const double S = (T - Climb) / (Land - Climb), Rise = S * S * (1.7 - .7 * S);
        const double A = -2.5 + .95 * S;
        const V Axis = Middle + V(0., 0., FMath::Lerp(CoreAt + 330., ShaftTop + 420., Rise));
        Cam.Eye = Axis + V(cos(A), sin(A), 0.) * FMath::Lerp(1180., 430., Ease(S, 0., .6));
        const V Core = Middle + V(0., 0., CoreAt + 60.), Hole = Middle + Up * (ShaftTop + 900.);
        // From the core up to the light at the end, and out through it.
        V Way = Hole - Cam.Eye;
        Way.Z = FMath::Max(Way.Z, 2.6 * Way.Size2D());
        Cam.Target = Cam.Eye + FMath::Lerp((Core - Cam.Eye).GetSafeNormal(), Way.GetSafeNormal(), Ease(S, .02, .36)) * 1000.;
        Cam.View = 74.;
        Cam.Focus = 1500.;
        Cam.Stop = 9.;
        Cam.Roll = 9. * sin(S * 2.6);
        Light.Veil = 900.;
        Shake(Cam, T, 1. + 3.5 * S);
    }
    Light.Air = FMath::Lerp(Light.Air, About().Light * .20f, float(FMath::Min(1., Awake) * .8));
    See(T, Out);

    Cam.Eye += Down;
    Cam.Target += Down;

    // Move the wall, the people and what they carry.
    for (auto &Piece : Wall)
    {
        const double Age = T - Break - Piece->Late;
        if (Age > 4.)
        {
            Piece->Part->SetVisibility(false);
            continue;
        }
        const double Loose = Ease(T, Warm + 1.6, Break);
        V P = Piece->Home + V(1.4 * Loose * sin(T * 63. + Piece->Late * 90.), 0., .8 * Loose * sin(T * 71. + Piece->Late * 50.));
        FRotator Turned = FRotator::ZeroRotator;
        if (Age > 0.)
        {
            P += Piece->Push * Age - Up * (490. * Age * Age);
            const V Spin = Piece->Spin * Age;
            Turned = FRotator(Spin.Y, Spin.Z, Spin.X);
        }
        Piece->Part->SetRelativeTransform(FTransform(Turned, District + Down + P, V(FMath::Lerp(1., .985, Loose))));
        Piece->Part->SetVisibility(Age < 4.);
        Piece->Skin->SetScalarParameterValue(TEXT("Reach"), T);
        Piece->Skin->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
        Piece->Skin->SetScalarParameterValue(TEXT("Heat"), 1. + .25 * Ease(T, 3., Break));
    }
    Air Sky(Cam);
    Mesh Fires(false);
    const double Hungry = Hunger(T);
    for (int I = 0; I < 3; ++I)
    {
        Who[I].Clock = T + I * 1.7;
        Alive(Who[I], T + I * 2.3, .7 * (1. - Who[I].Walk) * (T < Face ? 1. : .55));
        Tremble(Who[I], T + I * 1.3, .5 * Ease(T, 3.2, Break) * (1. - Ease(T, Break + .8, Gaze)) + .8 * Swell(T, Ignite + .2, Ignite + .5, Ignite + 1., Face));
        Who[I].Wind = .12 + .9 * Swell(T, Break, Break + .3, Break + 1., Break + 2.2) + 1.1 * Swell(T, Ignite + .3, Ignite + .8, Climb - .6, Climb + .6);
        Who[I].Feet += Down;
        Who[I].Left.At += Down;
        Who[I].Right.At += Down;
        Crew[I].Pose(Who[I]);
        const V Hold = Crew[I].Grip(false) - Down;
        const double Swing = 5. * sin(T * 2.7 + I * 2.) * (1. + Who[I].Walk) + 16. * Who[I].Wind * sin(T * 5.3 + I);
        const FQuat Hang = FRotator(Swing * .6, Who[I].Heading + 8. * I, Swing).Quaternion();
        for (auto *Part : Lamps[I])
            Part->SetRelativeTransform(FTransform(Hang, District + Down + Hold));
        const V Burning = Hold + Hang.RotateVector(V(0., 0., -LanternDrop));
        LanternLamp[I]->SetRelativeLocation(District + Down + Burning + V(0., 0., 2.));
        const double Lit = this->Lit(I, T);
        LanternLamp[I]->SetIntensity((I ? 15000. : 19000.) * Flicker * Lit * (T < Climb));
        Finish Dye(0xffffff, 1., 0., 1.);
        const V Rises = FMath::Lerp(Up, (Middle + Up * CoreAt - Burning).GetSafeNormal() * 2.4, .9 * Hungry);
        Fires.Puff(Burning + V(0., 0., 2.) + Rises * (4. * Hungry), Sky.Wide * 5.4, Rises * (9.5 * FMath::Min(1., Lit * 2.)), Dye.Color, Lit, I * .37);
        Sky.Mote(Burning, 44., FLinearColor(1.f, .5f, .16f), .34 * Flicker * Lit);
    }
    Fires.Apply(Flames, Flames->GetMaterial(0));
    FlameSkin->SetScalarParameterValue(TEXT("BreezeSeconds"), T);

    for (auto *Skin : Rocks)
    {
        Skin->SetScalarParameterValue(TEXT("Heat"), 1. + .42 * Ease(T, Climb, Climb + .4));
        Skin->SetScalarParameterValue(TEXT("Reach"), T);
        Skin->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
    }
    PoolSkin->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
    PoolSkin->SetScalarParameterValue(TEXT("Heat"), (.50 + .5 * FMath::Min(1., Awake)) * (1. - .7 * Hungry));
    PoolSkin->SetScalarParameterValue(TEXT("Power"), (1.3 + 2.2 * FMath::Min(1., Awake)) * (1. - .8 * Hungry));
    FireSkin->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
    FireSkin->SetScalarParameterValue(TEXT("Heat"), .12 + 1.38 * FMath::Min(1., Awake));
    FireSkin->SetScalarParameterValue(TEXT("Power"), .3 + 5. * Awake);
    const double Spin = 9. * T + 26. * FMath::Max(0., T - Ignite);
    Setting->SetRelativeRotation(FRotator(0., -.35 * Spin, 0.));
    Jewel->SetRelativeRotation(FRotator(0., Spin, 0.));
    const double Pulse = 1. + .10 * sin(T * 5.1) + .05 * sin(T * 9.7);
    // Close to a face, the same fire asks for a shorter exposure.
    CoreLamp->SetIntensity((T >= Face && T < Climb ? 6.5e5 : 3.8e6) * Awake * Pulse * (1. - .6 * Ease(T, Climb + .2, Climb + 1.2)));
    // It has nothing to shine on until the wall breaks.
    PoolLamp->SetIntensity((T >= Break - .4) * (7.e5 + 1.6e6 * FMath::Min(1., Awake)) * (T >= Face && T < Climb ? .35 : 1.) * (1. - .93 * Hungry));
    // Through the cracks first, and through the hole when the wall is gone.
    SealLamp->SetIntensity(2600. * Ease(T, Warm + 1., Break) + 46000. * Burst * (1. - .75 * Ease(T, Break + 1.2, Gaze)) * (T < Gaze) + 5000. * (T >= Gaze));
    // Before that it only has to reach the cracks. Whatever it reaches costs.
    SealLamp->SetAttenuationRadius(T < Break ? 800. : 1900.);
    // Once the wall is behind them, a shadow from it would only cost.
    SealLamp->SetCastShadows(T < Gaze);
    SealLamp->SetRelativeLocation(District + Down + V(T < Break ? WallAt - 95. : WallAt + 250., 0., T < Break ? 180. : 60.));
    const double Front = (T - Climb + .25) * 1950.;
    Racing->SetRelativeLocation(District + Down + Middle + V(0., 0., T > Climb ? FMath::Max(Front, -900.) : -350.));
    Racing->SetIntensity(T > Climb ? 2.2e6 : 4.5e5 * Burst * (T < Gaze));

    // Dust from the wall, sparks from the deep, and haze that shows the depth.
    const FLinearColor Hot = FLinearColor(1.f, .38f, .10f), Core = About().Light;
    FRandomStream Pick(77);
    for (int I = 0; I < 120; ++I)
    {
        const double Start = Break + Pick.FRandRange(0., 1.), Life = Pick.FRandRange(1.6, 3.8), A = Pick.FRandRange(0., Tau), Key = Pick.FRand();
        const V Home(WallAt + Pick.FRandRange(-20., 60.), Pick.FRandRange(-210., 210.), Pick.FRandRange(10., 420.));
        const double Age = T - Start, U = Age / Life;
        if (U <= 0. || U >= 1. || T >= Gaze + 1.)
            continue;
        const V Way(-Pick.FRandRange(30., 260.), Pick.FRandRange(-60., 60.), Pick.FRandRange(-40., 60.));
        const V P = Home + Way * (1.1 * (1. - exp(-Age * 1.5))) - Up * (26. * Age);
        Sky.Puff(Down + P, 30. + 120. * FMath::Sqrt(U), FMath::Lerp(FLinearColor(1.1f, .42f, .14f), FLinearColor(.24f, .095f, .05f), float(FMath::Min(1., U * 2.2))), .30 * FMath::SmoothStep(0., .08, U) * FMath::Square(1. - U), Key * 9., A + U * (Key - .5));
    }
    for (int I = 0; I < 170; ++I)
    {
        // Grains that shake loose from the vault while it trembles.
        const double Life = Pick.FRandRange(.8, 1.5), Age = FMath::Fmod(T + Pick.FRandRange(0., 9.), Life);
        const V P(Pick.FRandRange(-120., WallAt), Pick.FRandRange(-330., 330.), 560. - 480. * Age * Age);
        Sky.Mote(Down + P, Pick.FRandRange(.6, 1.7), FLinearColor(1.f, .62f, .3f), .5 * Swell(T, 2.6, 4.2, Break + 1.5, Gaze));
        const double B = Pick.FRandRange(0., Tau), Fast = Pick.FRandRange(150., 640.), Late = Pick.FRandRange(0., .5), Old = T - Break - Late, Span = Pick.FRandRange(.6, 1.7);
        if (Old > 0. && Old < Span)
            Sky.Mote(Down + V(WallAt - 10., Pick.FRandRange(-190., 190.), Pick.FRandRange(30., 380.)) + V(-Fast * (.5 + .5 * cos(B)) * Old, Fast * .5 * sin(B) * Old, 150. * Old - 420. * Old * Old), Pick.FRandRange(1.2, 3.4), Hot, 3.4 * (1. - Old / Span));
    }
    const double Heat = FMath::Min(1., Awake);
    for (int I = 0; I < 420; ++I)
    {
        const double A = Pick.FRandRange(0., Tau), D = FMath::Sqrt(Pick.FRand()) * 1500., Life = Pick.FRandRange(2.5, 6.), Fast = Pick.FRandRange(120., 420.) * (1. + 2.6 * Ease(T, Climb, Climb + 1.));
        const double Age = FMath::Fmod(T + Pick.FRandRange(0., 20.), Life), U = Age / Life, Base = Pick.FRandRange(PoolAt + 100., T > Climb ? 4000. : 300.);
        const V P = Middle + V(cos(A + .2 * Age) * D, sin(A + .2 * Age) * D, Base + Fast * Age);
        Sky.Mote(Down + P, Pick.FRandRange(2., 7.), FMath::Lerp(Hot, Core, .4f), 2.6 * (.12 + .88 * Heat) * sin(UE_DOUBLE_PI * U));
    }
    if (T >= Climb)
    {
        // The last light of the day falls in, and then it is everywhere.
        const V Hole = Middle + Up * (ShaftTop + 300.);
        Sky.Mote(Down + Hole, 1900., Daylight2, .5);
        Sky.Mote(Cam.Eye + Sky.Sight * 160., 420., Daylight2, 1.3 * FMath::Square(Ease(T, Land - .22, Land)));
        for (int K = 0; K < 13; ++K)
        {
            // Somebody has hung a lantern at every ledge.
            const double A = 2.4 * K + .4 + (K % 2 ? .2 : -.2);
            const V P = Down + Middle + V(cos(A) * 1230., sin(A) * 1230., -640. + 480. * K);
            Sky.Mote(P, 46., FLinearColor(1.f, .72f, .34f), 3.);
            Sky.Mote(P, 330., FLinearColor(1.f, .5f, .16f), .34 * Flicker);
        }
    }
    if (T >= Gaze)
    {
        const V Heart = Middle + V(0., 0., CoreAt);
        for (const auto &[Size, Glow] : {TPair<double, double>{560., 1.0}, {1300., .42}, {2900., .16}})
            Sky.Mote(Down + Heart, Size, Core, Glow * Awake * Pulse);
        for (int I = 0; I < 26; ++I)
        {
            const double A = Pick.FRandRange(0., Tau), D = Pick.FRandRange(300., 1500.), Z = Pick.FRandRange(PoolAt + 200., T > Climb ? 4600. : -300.);
            Sky.Puff(Down + Middle + V(cos(A + T * .05) * D, sin(A + T * .05) * D, Z + 60. * sin(T * .3 + I)), Pick.FRandRange(420., 900.), FMath::Lerp(FLinearColor(.03f, .016f, .014f), Core * .34f, float(Heat * FMath::Clamp(1.2 - FMath::Abs(Z - CoreAt) / 3200., .15, 1.))),
                     .11, Pick.FRand() * 9., A);
        }
    }
    Stir(T, Sky);
    Sky.Light.Apply(Motes, Motes->GetMaterial(0));
    Sky.Dust.Apply(Billows, Billows->GetMaterial(0));
}

void RegionOpens::Play(double T, Shot &Out)
{
    const bool Away = T < 0.;
    const double Then = Away ? -1. : Below(T);
    if (const int Up2 = Then < 0.; Up2 != Shown)
    {
        Shown = Up2;
        for (auto *Part : Underground)
            Part->SetVisibility(!Up2);
        for (auto *Part : Outdoors)
            Part->SetVisibility(Up2 != 0);
    }
    // Nobody sees what is behind the wall before the wall breaks.
    for (auto *Part : Beyond)
        Part->SetVisibility(!Shown && Then >= Break - .4);
    if (Shown)
    {
        // The deep is dark while the land is on the screen.
        for (auto *Lamp : {CoreLamp, PoolLamp, SealLamp, Racing, LanternLamp[0], LanternLamp[1], LanternLamp[2]})
            Lamp->SetIntensity(0.);
        PlayLand(T, Out, Away);
        return;
    }
    // The hero is not down there.
    Out.Hero.Feet = V(0., 0., 0.);
    PlayDeep(Then, Out);
    Out.Dark = 1. - Ease(T, 0., 1.2);
}
} // namespace Cinema

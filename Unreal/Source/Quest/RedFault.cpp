#include "RegionOpens.h"
#include "Expanse.h"
#include "Async/ParallelFor.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "QuestTerrainArt.h"
#include "Scenery.h"

// The Red Fault. The first Power Core wakes, and the plain at the edge of the
// Expanse splits open in front of the hero. What opens is the land of Zones 12
// to 14: the splintered rim, the glowing ravine and the river in the middle.
namespace Cinema
{
namespace
{
using Meadow::Terra::Blend;
using V2D = FVector2D;
constexpr double Tau = UE_DOUBLE_PI * 2.;
const V Up(0., 0., 1.);
double Drift3(const V &P) { return FMath::PerlinNoise3D(P); }
constexpr double Split = RegionOpens::Split, Along = RegionOpens::Along, Wide = RegionOpens::Wide, Land = RegionOpens::Land, Rest = RegionOpens::Rest;
constexpr double FaultFrom = 210., FaultTo = 15500.;

// Where the fault runs, and how far it is from there to its edge.
double Course(double X)
{
    return 330. * sin(X / 1500.) * FMath::SmoothStep(300., 2600., X) + 900. * sin(X / 4100. + .4) * FMath::SmoothStep(2000., 7000., X) + 70. * FMath::SmoothStep(200., 900., X);
}
double Half(double X)
{
    const double Open = FMath::SmoothStep(FaultFrom, 1500., X);
    const double Torn = FMath::PerlinNoise1D(X / 260.) * 70. + FMath::PerlinNoise1D(X / 95.) * 26.;
    return FMath::Max(0., Open * (300. + 210. * FMath::SmoothStep(1500., 5200., X) + Torn));
}
double RiverAt(double X) { return FMath::Lerp(-330., -560., FMath::SmoothStep(400., 3600., X)); }
constexpr double Turn2 = Split + 1.45; // Until then the hero is seen from the front.
double Plain(double X, double Y)
{
    const double Near = FMath::SmoothStep(160., 620., FMath::Sqrt(X * X + Y * Y)), Off = FMath::Abs(Y - Course(FMath::Max(0., X)));
    const double Hills = FMath::SmoothStep(1500., 5200., Off) * (.35 + .65 * FMath::SmoothStep(-2500., 1500., X));
    const double Lip = 46. * exp(-FMath::Square((Off - Half(X) - 60.) / 190.)) * FMath::SmoothStep(500., 1500., X);
    return Near * (17. * Fractal(V(X, Y, 0.) / 640., 4) + Lip) + Hills * (260. + 420. * FMath::Max(-.45, Fractal(V(X, Y, 40.) / 2700., 4)));
}
// When the ground breaks at this distance from the hero.
double Breaks(double X) { return Split + .25 + FMath::Max(0., X - FaultFrom) / 2300. + 1.15 * FMath::SmoothStep(900., 200., X); }

struct Fault final : RegionOpens
{
    const Region &About() const override
    {
        static const Region Mine{TEXT("THE RED FAULT"),
                                 TEXT("The deeper rooms are hotter."),
                                 TEXT("Deep within, a core of power ignites."),
                                 TEXT("The surface has split, and the wound is burning."),
                                 FLinearColor(1.f, .33f, .08f), FLinearColor(1.f, 1.f, 1.f, 0.f),
                                 Finish(0x8a5a4a, .9, 0., 0.), Finish(0x33211f, .95, 0., 0.), Finish(0x4a3a36, .52, 0., 0.), 33.};
        return Mine;
    }
    // A cut crystal of fire, held by splinters of the rock that it came from.
    void Heart(Mesh &Stone, Mesh &Light) override
    {
        constexpr int Sides = 9;
        const double Wide2[] = {0., 40., 62., 50., 0.}, High[] = {-104., -52., 8., 58., 112.};
        for (int J = 0; J < 4; ++J)
            for (int I = 0; I < Sides; ++I)
            {
                auto At = [&](int A, int K) {
                    const double B = (A + (K % 2) * .5) * Tau / Sides;
                    return V(cos(B) * Wide2[K] * (1. + .1 * sin(A * 2.7)), sin(B) * Wide2[K], High[K]);
                };
                const V Mid = (At(I, J) + At(I + 1, J + 1)) * .5;
                Light.Quad(At(I, J), At(I + 1, J), At(I + 1, J + 1), At(I, J + 1), Heated(Finish(0x5a1a10, .3, 0., 0.), .96 + .04 * sin(I * 2.3 + J), 0.), Mid);
            }
        for (int I = 0; I < 13; ++I)
        {
            const double A = I * 2.399, Z = -88. + 14.6 * I, D = 82. + 13. * sin(I * 1.7) - FMath::Abs(Z) * .22;
            Rubble(Stone, V(cos(A) * D, sin(A) * D, Z), V(10., 11., 19.) * (.7 + .5 * FMath::Frac(I * .61)), Finish(0x2a1b1a, .6, .1, 0.), 60 + I, 0., 7);
        }
    }

    Mesh Ground{false}, Far{false}, River{false}, Falls{false}, Dome{false}, Gems{false}, Ruin{false}, Loose{false}, Buttes{false};
    struct Slab
    {
        Mesh Shape{false};
        V Home, Spin;
        double Start, Drift;
        UProceduralMeshComponent *Part = nullptr;
        UMaterialInstanceDynamic *Skin = nullptr;
    };
    TArray<Mesh> Land2, Walls;
    UProceduralMeshComponent *Pouring = nullptr;
    TArray<TUniquePtr<Slab>> Lids;
    TArray<UMaterialInstanceDynamic *> Skins;
    UMaterialInstanceDynamic *RiverSkin = nullptr, *FallSkin = nullptr;
    UPointLightComponent *Glow[6] = {}, *Near = nullptr;
    TArray<V> Pours;

    void BuildGround()
    {
        // One sheet for each side: up out of the river, over the edge and away.
        Rockface Rock;
        Rock.Depth = 62.;
        Rock.Block = 170.;
        Rock.Bed = 105.;
        Rock.Pale = Finish(0x8b5548, .92, 0., 0.);
        Rock.Dark = Finish(0x3a2327, .95, 0., 0.);
        Rock.Seed = 4;
        Rock.Rough = [](const V &P) {
            // Level where the hero stands. High ground is as wild as the walls.
            const double Stand = FMath::SmoothStep(150., 700., FMath::Sqrt(P.X * P.X + P.Y * P.Y));
            const double Wall = FMath::SmoothStep(-14., -110., P.Z - Plain(P.X, P.Y)), High = FMath::SmoothStep(160., 900., P.Z);
            return FMath::Max(.10 + .10 * Stand, FMath::Max(1.05 * Wall, 2.1 * High)) * (P.X < FaultFrom + 60. ? FMath::Lerp(.12, 1., Stand) : 1.);
        };
        Rock.Heat = [](const V &P, double Crack) {
            const double Off = FMath::Abs(P.Y - Course(FMath::Max(0., P.X))) - Half(P.X), Deep = Plain(P.X, P.Y) - P.Z;
            const double Vein = FMath::SmoothStep(-.12, .30, Drift3(P * V(.0021, .0021, .0010) + V(7., 1., 2.)));
            // Down in the fault the rock itself is hot. On top only cracks are.
            const double Inside = FMath::SmoothStep(20., 160., Deep) * (.10 + .52 * Crack * Vein + .45 * FMath::SmoothStep(130., 0., P.Z - RiverAt(P.X)));
            const double Top = Crack * Vein * .72 * exp(-FMath::Max(0., Off) / 520.) * FMath::SmoothStep(110., 260., FMath::Sqrt(P.X * P.X + P.Y * P.Y));
            return V2D(FMath::Clamp(FMath::Max(Inside, Top), 0., .8), Breaks(P.X) - .5 + FMath::Max(0., Off) / 700.);
        };
        constexpr double From = -2600.;
        auto Row = [](double U) { return From + 2600. * FMath::Min(1., U / .17) + (U > .17 ? FMath::Pow((U - .17) / .83, 1.75) * FaultTo : 0.); };
        for (double S : {-1., 1.})
            Cliff(Ground, 400, 180, [&](double U, double W) {
                const double X = Row(U), Edge = Half(X), Mid = Course(FMath::Max(0., X));
                constexpr double Brow = .30;
                if (W < Brow)
                {
                    const double T = W / Brow, Lean = 1. - .20 * (1. - T);
                    const double Z = FMath::Lerp(RiverAt(X) - 60., Plain(X, Mid + S * Edge), T);
                    // Where nothing is open yet, the wall has no height.
                    const double Open = FMath::SmoothStep(0., 40., Edge);
                    return V(X, Mid + S * Edge * Lean, FMath::Lerp(Plain(X, Mid + S * Edge) - 8. * (1. - T), Z, Open));
                }
                const double T = (W - Brow) / (1. - Brow), Y = Mid + S * (Edge + 1100. * T + 7600. * T * T * T);
                return V(X, Y, Plain(X, Y));
            }, Rock, V(1500., S * -400., 9000.));
        // Loose stones, more of them along the edge.
        FRandomStream Pick(5201);
        for (int I = 0; I < 520; ++I)
        {
            const double X = Pick.FRandRange(-700., 3600.), S = Pick.FRand() < .5 ? -1. : 1., Off = 30. + 900. * FMath::Square(Pick.FRand());
            const double Y = Course(FMath::Max(0., X)) + S * (Half(X) + Off);
            if (FMath::Sqrt(X * X + Y * Y) < 95.)
                continue;
            const double Size = FMath::Pow(Pick.FRand(), 3.) * 44. + 3.;
            // Nothing in front of the foot that slides when the blast comes.
            if (Size > 7. && FMath::PointDistToSegment(V(X, Y, 0.), V(-140., 10., 0.), V(640., 292., 0.)) < 130.)
                continue;
            Rubble(Loose, V(X, Y, Plain(X, Y) + Size * .2), V(1., 1.2, .8) * Size, Blend(Rock.Pale, Rock.Dark, Pick.FRand()), 300 + I, 0., Size > 16. ? 9 : 5);
        }
    }

    // The ground that is still whole when the scene starts.
    void BuildLids()
    {
        constexpr int Rows = 27, Across = 4;
        FRandomStream Pick(5202);
        const Finish Pale(0x8b5548, .92, 0., 0.), Dark(0x3a2327, .95, 0., 0.);
        V2D Grid[Rows + 1][Across + 1];
        double Line[Rows + 1];
        for (int J = 0; J <= Rows; ++J)
            Line[J] = FaultFrom - 20. + 95. * J + 7.4 * J * J * (J > 0) + (J && J < Rows ? Pick.FRandRange(-22., 22.) : 0.);
        for (int J = 0; J <= Rows; ++J)
            for (int I = 0; I <= Across; ++I)
            {
                const double S = 2. * (I + (I && I < Across ? Pick.FRandRange(-.26, .26) : 0.)) / Across - 1.;
                const double X = Line[J] + (I && I < Across ? Pick.FRandRange(-34., 34.) : 0.);
                Grid[J][I] = V2D(X, S);
            }
        auto Top = [](const V2D &Q) {
            const double Y = Course(FMath::Max(0., Q.X)) + Q.Y * (Half(Q.X) + 16.);
            return V(Q.X, Y, Plain(Q.X, Y) + 2.);
        };
        for (int J = 0; J < Rows; ++J)
            for (int I = 0; I < Across; ++I)
            {
                auto Piece = MakeUnique<Slab>();
                const V2D A = Grid[J][I], B = Grid[J][I + 1], C = Grid[J + 1][I], D = Grid[J + 1][I + 1];
                auto Flat = [&](double U, double W) {
                    // No crack is straight. Both sides of one bend the same way.
                    const V2D Q = FMath::Lerp(FMath::Lerp(A, B, U), FMath::Lerp(C, D, U), W), R(Q.X / 210., Q.Y * 1.7);
                    const double Free = FMath::SmoothStep(FaultFrom, FaultFrom + 200., Q.X);
                    return Q + V2D(58. * (FMath::PerlinNoise2D(R) + .5 * FMath::PerlinNoise2D(R * 3.1)), .30 * (1. - Q.Y * Q.Y) * (FMath::PerlinNoise2D(R + V2D(7., 3.)) + .5 * FMath::PerlinNoise2D(R * 3.3))) * Free;
                };
                const V Home = Top(Flat(.5, .5));
                Piece->Home = Home;
                const double Across2 = FMath::Abs(Flat(.5, .5).Y), When = Breaks(Home.X);
                const int Fine = J < 12 ? 25 : 15;
                auto Skin = [&](double U, double W) {
                    const V P = Top(Flat(U, W));
                    const double Rough = FMath::SmoothStep(120., 700., P.X);
                    const Shard S = Split_(P);
                    return P + Up * (Rough * (7. * S.Step + 8. * S.Slant - 7. * exp(-S.Edge * 11.) + 4. * Fractal(P / 45., 3))) - Home;
                };
                Piece->Shape.Patch(Fine, Fine, [&](int K, int L) -> Mesh::PatchSample {
                    const double U = 1. - K / (Fine - 1.), W = L / (Fine - 1.);
                    const V P = Skin(U, W);
                    V N = ((Skin(U + .01, W) - Skin(U - .01, W)) ^ (Skin(U, W + .01) - Skin(U, W - .01))).GetSafeNormal();
                    N = N.Z < 0. ? -N : N;
                    const double Rim = FMath::Min(FMath::Min(U, 1. - U), FMath::Min(W, 1. - W));
                    const Shard S = Split_(P + Home);
                    const double Tone = .5 + .25 * S.Step + .4 * FMath::PerlinNoise3D((P + Home) / 160.);
                    return {P - Up * (9. * exp(-Rim * 24.)), N, Heated(Blend(Dark, Pale, Tone).Shade(.95 - .45 * exp(-S.Edge * 12.)), .74 * exp(-Rim * 13.) + .36 * exp(-S.Edge * 12.) * exp(-Rim * 3.), When - .85 + 1.3 * Rim)};
                });
                const double Thick = 74. + 40. * Pick.FRand();
                Cinema::Breaks(Piece->Shape, Fine, J < 12 ? 11 : 7, [&](double U, double W) { return Skin(U, W) - Up * 9.; }, Home, Up * -Thick, .2, J < 12 ? 44. : 80., Dark, [When](double Deep) { return When - .9 + .3 * (1. - Deep); });
                Piece->Start = When + .22 * Across2 + Pick.FRandRange(0., .22);
                Piece->Drift = Pick.FRandRange(-40., 40.);
                Piece->Spin = V(Pick.FRandRange(-26., 26.) - 30. * Flat(.5, .5).Y, Pick.FRandRange(-34., 34.), Pick.FRandRange(-14., 14.));
                Lids.Add(MoveTemp(Piece));
            }
    }
    static Shard Split_(const V &P) { return Cinema::Split(P / V(130., 130., 400.) + V(3., 8., 1.)); }

    void BuildRiver()
    {
        constexpr int Columns = 260, Lines = 34;
        River.Patch(Columns, Lines, [&](int I, int J) -> Mesh::PatchSample {
            const double T = I / (Columns - 1.), X = FaultFrom - 60. + FMath::Pow(T, 1.6) * (FaultTo - FaultFrom), S = 2. * J / (Lines - 1.) - 1.;
            const double Y = Course(X) + S * (Half(X) + 90.);
            const V P(X, Y, RiverAt(X) + 9. * Fractal(V(X, Y, 0.) / 210., 2));
            // Cooler along the banks.
            return {P, Up, Heated(Finish(0x2b1613, .7, 0., 0.), FMath::Clamp(.97 - .30 * S * S + .22 * FMath::PerlinNoise3D(P / 330.), .58, 1.), Breaks(X) - .9)};
        });
        // It comes in over the walls as well.
        FRandomStream Pick(5203);
        for (const auto &[X, S, Broad] : {TTuple<double, double, double>{1750., 1., 70.}, {2700., -1., 105.}, {3900., 1., 130.}, {5200., -1., 180.}, {7400., 1., 240.}})
        {
            const double Mid = Course(X), Edge = Half(X);
            const V Lip(X, Mid + S * (Edge + 26.), Plain(X, Mid + S * Edge) + 16.);
            Pours.Add(V(X, Mid + S * (Edge - 60.), RiverAt(X)));
            Falls.Patch(17, 60, [&, X2 = X, S2 = S, Wide2 = Broad](int I, int J) -> Mesh::PatchSample {
                const double U = 2. * I / 16. - 1., T = J / 59.;
                // First along the ground to the edge, then down.
                const double Run = FMath::Max(0., .30 - T) / .30, Drop = FMath::Max(0., T - .30) / .70;
                const double Tall = Lip.Z - RiverAt(X2) + 20.;
                const double Wander = 60. * Run * sin(3. * Run + X2) + 18. * FMath::PerlinNoise1D(T * 6. + X2);
                const double Spread = Wide2 * (1. - .25 * Drop + .12 * FMath::PerlinNoise1D(T * 9. + U + X2));
                const V P = Lip + V(U * Spread + Wander, S2 * (620. * Run - 92. * FMath::Pow(Drop, .5) - 20. * (1. - U * U)), -Tall * Drop + 12. * (1. - U * U) + (Run > 0. ? Plain(X2, Lip.Y + S2 * 620. * Run) - Lip.Z + 18. : 0.));
                const V N = FMath::Lerp(V(U * .6, 0., 1.), V(U * .6, -S2, .15), FMath::Min(1., Drop * 5.)).GetSafeNormal();
                return {P, N, Heated(Finish(0x2b1613, .7, 0., 0.), 1. - .42 * FMath::Pow(FMath::Abs(U), 3.), Breaks(X2) + .3 + 1.1 * T)};
            });
        }
    }

    // Crystals of the Expanse beside the hero, and the road that ends here.
    void BuildRim()
    {
        FRandomStream Pick(5204);
        for (const V &C : {V(-140., -330., 1.5), V(210., -470., 1.1), V(-420., 420., 1.3), V(470., 620., 1.7), V(860., -720., 2.2), V(1700., 1050., 2.8), V(-60., -620., 2.4), V(2600., -1250., 3.2)})
        {
            Crystals(Gems, Loose, V(C.X, C.Y, Plain(C.X, C.Y) - 12.), C.Z, Pick);
        }
        // The bridge of Rimwatch, as it stands in Zone 12: two piers, and what is
        // left of the way across.
        const Finish Cut(0x4b2f2d, .92, 0., 0.), Beam(0x35201c, .9, 0., 0.);
        int Seed = 0;
        for (int S : {-1, 1})
        {
            const double X = 3000., Mid = Course(X), Y = Mid + S * (Half(X) + 150.), Foot = Plain(X, Y) - 60.;
            for (int K = 0; K < 7; ++K)
            {
                const double Girth = (K == 6 ? 124. : 104. - 3. * K);
                for (int I : {-1, 1})
                    for (int J : {-1, 1})
                        Ashlar(Ruin, V(X + I * Girth * .5, Y + J * Girth * .5, Foot + 34. + 68. * K), V(Girth * .5, 0., 0.), V(0., Girth * .5, 0.), V(0., 0., 34.), Cut.Shade(.72 + .4 * Pick.FRand()), ++Seed, 8);
            }
            const double Deck = Foot + 68. * 7.;
            // Beams, and the planks that still lie on them, sag over the edge.
            const double Reach = S > 0 ? 350. : 240.;
            for (int I : {-1, 1})
                Ashlar(Ruin, V(X + I * 78., Y - S * (Reach * .5 - 90.), Deck + 18. - .02 * Reach), V(17., 0., 0.), V(0., Reach * .5 + 90., -S * .03 * Reach), V(0., 0., 20.), Beam, ++Seed, 10);
            for (int K = 0; K < int(Reach / 27.) + 6; ++K)
            {
                const double Off = Reach - 27. * K, Loose2 = Off > Reach - 90. ? 1. : .15;
                if (Pick.FRand() < .12)
                    continue;
                Ashlar(Ruin, V(X + Loose2 * Pick.FRandRange(-22., 22.), Y - S * Off, Deck + 42. - .055 * FMath::Max(0., Off)), V(108. - Loose2 * 40. * Pick.FRand(), 8. * Loose2 * Pick.FRandRange(-1., 1.), 0.), V(0., 12.4, 0.), V(0., 0., 5.),
                       Beam.Shade(.8 + .7 * Pick.FRand()), ++Seed, 6);
            }
            // Masts, and the ropes that came down with the rest.
            for (int I : {-1, 1})
            {
                const V Mast(X + I * 88., Y, Deck);
                Ruin.Stem(Mast, Mast + V(I * 7., S * 9., 330.), 13., 9., Beam, 10);
                V Last = Mast + V(I * 6., S * 8., 296.);
                for (int K = 1; K <= 26; ++K)
                {
                    const double U = K / 26.;
                    const V Next = Mast + V(I * 6., S * 8. - S * (Reach + 40.) * FMath::Min(1., 1.35 * U), 296. - 470. * U * U - 120. * U);
                    Ruin.Stem(Last, Next, 2.6, 2.6, Finish(0x6a4a34, .95, 0., 0.), 6);
                    Last = Next;
                }
            }
        }
    }

    // The red walls of the land. Zones 12 to 14 lie at their feet.
    void BuildButtes()
    {
        struct Rise
        {
            double X, Y, Wide, Tall;
        };
        int Seed = 40;
        for (const Rise &B : {Rise{4100., 3100., 900., 760.}, {6400., 4600., 1400., 1500.}, {9800., 3300., 1100., 1250.}, {3300., -2700., 800., 820.}, {5600., -3600., 1200., 1400.}, {9300., -3500., 1500., 1800.},
                              {13500., 4300., 1900., 2300.}, {14500., -2700., 1700., 1700.}, {-1700., 2300., 650., 620.}, {-3100., -1500., 800., 760.}, {-3900., 900., 700., 560.}})
        {
            ++Seed;
            const V Foot(B.X, B.Y, Plain(B.X, B.Y) - 120.);
            Rockface Rock;
            Rock.Depth = 70. + B.Wide * .07;
            Rock.Block = 190. + B.Wide * .13;
            Rock.Bed = 240.;
            Rock.Pale = Finish(0x9a4c3c, .92, 0., 0.);
            Rock.Dark = Finish(0x451f22, .95, 0., 0.);
            Rock.Seed = Seed;
            Rock.Heat = [Foot, B](const V &P, double Crack) {
                const double High = (P.Z - Foot.Z) / B.Tall, Vein = FMath::SmoothStep(.05, .4, Drift3(P * V(.0011, .0011, .0004) + V(3., 1., 2.)));
                return V2D(FMath::Clamp(Crack * Vein * .78 * (1. - .6 * High), 0., .7), Breaks(FMath::Max(0., B.X)) + .4 + 1.2 * High);
            };
            Cliff(Buttes, B.X < 0. ? 80 : 120, B.X < 0. ? 46 : 70, [&](double U, double W) {
                const double A = U * Tau, Side = FMath::Min(1., W / .82), Top = FMath::Max(0., (W - .82) / .18);
                const double Plan = 1. + .22 * sin(A * 2. + Seed) + .13 * sin(A * 5. + Seed * 2.) + .10 * FMath::PerlinNoise1D(A * 4. + Seed);
                const double Flare = 1. + .75 * FMath::Pow(1. - Side, 3.) - .14 * Side;
                const double R = B.Wide * Plan * Flare * (1. - Top);
                return Foot + V(cos(A) * R, sin(A) * R, B.Tall * Side + 60. * Top);
            }, Rock, Foot + V(-90000., 0., B.Tall * .5));
        }
    }

    void DraftLand() override
    {
        DraftParts();
        Land2 = Ground.Tiles(1500.);
        Land2.Append(Loose.Tiles(1500.));
        Land2.Add(MoveTemp(Ruin));
        Walls = Buttes.Tiles(5000.);
    }
    void DraftParts()
    {
        const TFunction<void()> Work[] = {[this] {
                                              BuildGround();
                                              BuildRim(); // Adds to the same pile of stones.
                                          },
                                          [this] { BuildLids(); }, [this] { BuildRiver(); }, [this] { BuildButtes(); }, [this] { ExpanseSky(Dome, Far, -19., 1., 5205); }};
        ParallelFor(UE_ARRAY_COUNT(Work), [&](int I) { Work[I](); }, EParallelForFlags::Unbalanced);
    }

    void RaiseLand(Set &Stage) override
    {
        using EPaint = Set::EPaint;
        const auto Here = FTransform::Identity;
        for (Mesh &M : Land2)
            Skins.Add(Stage.Skin(Stage.Put(M, EPaint::Magma, true, Here)));
        for (Mesh &M : Walls)
            Skins.Add(Stage.Skin(Stage.Put(M, EPaint::Magma, false, Here)));
        RiverSkin = Stage.Skin(Stage.Put(River, EPaint::Magma, false, Here));
        RiverSkin->SetVectorParameterValue(TEXT("Flow"), FLinearColor(-150.f, 14.f, 0.f));
        Pouring = Stage.Put(Falls, EPaint::Magma, false, Here);
        FallSkin = Stage.Skin(Pouring);
        FallSkin->SetVectorParameterValue(TEXT("Flow"), FLinearColor(0.f, 0.f, -260.f));
        Stage.Put(Gems, EPaint::Solid, true, Here);
        Stage.Put(Dome, EPaint::Solid, false, Here);
        Stage.Put(Far, EPaint::Solid, false, Here);
        for (auto &Piece : Lids)
        {
            Piece->Part = Stage.Put(Piece->Shape, EPaint::Magma, true, FTransform(Piece->Home));
            Piece->Skin = Stage.Skin(Piece->Part);
        }
        for (int I = 0; I < 6; ++I)
        {
            const double X = 700. + 850. * I + 160. * I * I;
            Glow[I] = Stage.Lamp(V(X, Course(X), RiverAt(X) + 190.), 1900. + 420. * I, FLinearColor(1.f, .32f, .07f), false);
            Glow[I]->SetSourceRadius(150.f);
        }
        Near = Stage.Lamp(V(330., Course(330.), -70.), 1100., FLinearColor(1.f, .36f, .09f), true);
    }

    // The blast drives the hero back over the ground with one foot sliding, and
    // nearly down on a knee. Then they push back against the heat.
    void Blast(double Age, Actor &Hero) const
    {
        const double Broad = 14. + 7. * Fit.Broad;
        const V Ahead = FRotator(0., Hero.Heading, 0.).Vector(), Aside(-Ahead.Y, Ahead.X, 0.), Home(-10., -14., 0.);
        auto Spot = [&](double X, double Y) { return Home + Ahead * X + Aside * Y; };
        const double Hit = Ease(Age, -.02, .10);
        Hero.Walk = 0.;
        Hero.Steps = 0.;
        Hero.Feet = Spot(-74. * (Age > 0. ? 1. - exp(-Age * 5.2) : 0.) + Track(Age, {{.82, 0.}, {1.45, 30.}}), 0.);
        Actor::Foot &L = Hero.LeftFoot, &R = Hero.RightFoot;
        L.On = R.On = 1.;
        L.At = Spot(27., -Broad - 5.);
        R.At = Spot(-33. - 88. * (Age > .04 ? 1. - exp(-(Age - .04) * 5.6) : 0.), Broad + 8.);
        L.Turn = -8.;
        R.Turn = 22.;
        // Back on the heel in front, and then down on the toes behind.
        L.Heel = -21. * Swell(Age, .02, .12, .2, .32);
        R.Heel = 50. * Swell(Age, .38, .62, .95, 1.3);
        Stride(L, Age, .22, .50, Spot(-34., -Broad - 7.), 6., 12.);
        Stride(L, Age, 1.0, 1.32, Spot(2., -Broad - 7.), 9., -9.);
        const double Was = 1. - Hit;
        Hero.Sway = V(0., Track(Age, {{0., 0.}, {.3, 8.}, {.65, -6.}, {1.3, 2.}}), 0.);
        Hero.Crouch = Hero.Crouch * Was + Track(Age, {{0., 0.}, {.14, 14.}, {.34, 24.}, {.66, 53.}, {.86, 47.}, {1.45, 20.}});
        Hero.Lean = Hero.Lean * Was + Track(Age, {{0., 0.}, {.13, -27.}, {.34, -19.}, {.66, 24.}, {.9, 31.}, {1.45, 23.}});
        Hero.Bank = Track(Age, {{0., 0.}, {.2, 9.}, {.62, -8.}, {1.3, 0.}});
        Hero.Twist = Hero.Twist * Was + Track(Age, {{0., 0.}, {.14, -21.}, {.5, 14.}, {1.0, 24.}, {1.45, 19.}});
        Hero.Nod = Hero.Nod * Was + Track(Age, {{0., 0.}, {.12, -17.}, {.4, 4.}, {.7, 19.}, {1.45, 8.}});
        Hero.Look = Hero.Look * Was + Track(Age, {{0., 0.}, {.15, 14.}, {.6, 5.}, {1.2, 13.}});
        Hero.Shrug = Track(Age, {{0., 0.}, {.15, 7.}, {1.1, 5.}, {1.45, 2.}});
        Hero.Spread = Hero.Spread * Was + Track(Age, {{0., 0.}, {.14, 1.}, {.5, .8}, {.9, .45}, {1.45, .3}});
        Hero.Reach = Track(Age, {{.10, 0.}, {.40, 1.}});
        Hero.Lids = .75 * Hero.Reach;
        Hero.Palm = Hero.Feet + FRotator(0., Hero.Heading, 0.).RotateVector(V(28. + 22. * Fit.Reach + .55 * Hero.Lean, 20., 200. + Fit.Taller - Hero.Crouch - .22 * FMath::Abs(Hero.Lean)));
        Hero.Gust = V(-1., -.15, .28) * (45. + 980. * Swell(Age, -.02, .08, .45, 1.1) + 380. * Ease(Age, .2, .9));
    }

    // The hero feels it in the feet first. The blow throws them back with an arm
    // before the face, and then the heat has to be pushed aside to see.
    void Act(double T, Actor &Hero) const
    {
        const double Fear = Ease(T, Land + .1, Land + .7), Guard = Swell(T, Split + .10, Split + .40, Along + .8, Along + 1.7), Blow = Swell(T, Split, Split + .22, Split + .5, Split + 1.2);
        const double Again = Swell(T, Wide + 1.8, Wide + 2.15, Wide + 2.9, Wide + 3.9), Arm = FMath::Max(Guard, .92 * Again), Seen = Ease(T, Along + 1.2, Along + 2.4);
        const double Down = Swell(T, Wide + .5, Wide + 1.2, Wide + 1.8, Wide + 2.1), Proud = Ease(T, Wide + 3.3, Wide + 4.4);
        Hero.Feet = V(-10., -14., 0.);
        Hero.Heading = T < Turn2 ? -24. : -6.; // Never square to whoever watches.
        Hero.Stow = 1.;
        Hero.Gather = .1;
        HalfStep(Hero, T, Split + .04, Split + .44, -1.);
        HalfStep(Hero, T, Along + 1.15, Along + 1.95);
        HalfStep(Hero, T, Wide + .35, Wide + 1.15);
        const double Unsure = Fear * (1. - Ease(T, Split - .05, Split + .15));
        Hero.Crouch = 7. * Fear * (1. - .6 * Ease(T, Along, Wide)) + 13. * Blow + 9. * Arm + 5. * Down - 1.5 * Proud;
        Hero.Lean = 9. * Unsure - 17. * Blow + 9. * Arm * (1. - Blow) + 9. * Down - 3. * Proud;
        Hero.Twist = -15. * sin((T - Land) * 4.6 - .7) * Unsure + 20. * Arm + 8. * Seen * sin(.8 * (T - Along)) * (1. - Again);
        Hero.Nod = 17. * Fear * (1. - Ease(T, Split - .1, Split + .1)) + 9. * Arm + 13. * Down - 6. * Proud;
        Hero.Look = (10. - 26. * sin((T - Land) * 4.6)) * Unsure + 17. * Arm + 15. * Seen * sin(.9 * (T - Along) - .6) * (1. - Again);
        Hero.Spread = .72 * Fear * (1. - Ease(T, Split + .5, Split + 1.3)) + .5 * Blow + .16 * Down;
        Hero.Lids = .55 * Arm;
        Hero.Reach = Arm;
        // The back of the hand comes before the eyes, whoever the hero is.
        Hero.Palm = Hero.Feet + FRotator(0., Hero.Heading, 0.).RotateVector(V(28. + 22. * Fit.Reach, 20., 200. + Fit.Taller - Hero.Crouch));
        Hero.Wrist = FRotator(0., -90., 90.);
        Hero.Gust = V(-1., -.15, .22) * (45. + 520. * Blow + 170. * Ease(T, Split, Split + .5) + 330. * Again);
        if (T < Turn2)
        {
            Blast(T - Split, Hero);
            Tremble(Hero, T, 1.35 * Fear * (1. - Ease(T, Split - .1, Split)));
            return;
        }
        // Still leaning into the heat that they have just stood up against.
        const double Against = 1. - Ease(T, Along + .5, Along + 1.6);
        Hero.Lean += 11. * Against;
        Hero.Crouch += 9. * Against;
        Hero.Gust += V(-1., -.15, .22) * (260. * Against);
        Tremble(Hero, T, 1.35 * Fear * (1. - .75 * Ease(T, Along + .4, Along + 2.)) * (1. - Ease(T, Wide, Wide + 1.6)) + .35 * Again);
        Alive(Hero, T, .35 + .65 * Ease(T, Wide, Wide + 3.));
    }

    void PlayLand(double T, Shot &Out, bool Away) override
    {
        const double Held = -T;
        if (Away)
            T = Land + .2;
        Actor &Hero = Out.Hero;
        Lens &Cam = Out.Camera;
        Mood &Light = Out.Light;
        const double Sway = .8 * sin(T * .9) + .5 * sin(T * 1.7), Open = Ease(T, Split + .8, Along + 1.8), Quake = Swell(T, Land, Split + .2, Along + 2., Wide + 1.8);
        Act(T, Hero);
        Light.SunYaw = 161.;
        Light.SunPitch = -13.;
        Light.Sun = 3.1;
        Light.SunTint = FLinearColor(1.f, .66f, .52f);
        Light.Sky = .95;
        Light.Air = FMath::Lerp(FLinearColor(.30f, .15f, .24f), FLinearColor(.56f, .145f, .07f), float(Open));
        Light.Veil = 900.;
        Light.Density = .10;
        Light.Haze = .46;
        Light.Bloom = .42 + .2 * Open;
        Light.Shadows = 4200.;
        Light.Face = 1.3;
        Light.Rim = 3.6;
        Light.Fill = .7;
        Light.RimTint = FLinearColor(1.f, .62f, .5f);
        Light.Bounce = .4;
        Light.BounceTint = FLinearColor(1.f, .4f, .15f);
        if (Away)
        {
            // The quiet plain, and nobody on it.
            Out.Cut = 20;
            Hero.Feet = V(-20000., 0., 0.);
            const double On = 1. - exp(-Held / 40.);
            Cam.Eye = V(-760. + 200. * On, 230., 210. + .8 * sin(Held * .9));
            Cam.Target = V(2600., 60., 60.);
            Cam.View = 48.;
            Cam.Stop = 8.;
        }
        else if (T < Turn2)
        {
            Out.Cut = 11;
            const double S = Ease(T, Land - .5, Split + 1.4);
            Cam.Eye = FMath::Lerp(V(640., 292., 96.), V(560., 262., 112.), S);
            Cam.Target = FMath::Lerp(V(-6., -8., 110. + .5 * Fit.Taller), V(-62., 6., 88. + .5 * Fit.Taller), Ease(T, Split, Split + .8));
            Cam.View = 46.;
            Cam.Focus = (Cam.Eye - Hero.Feet - Up * (150. + .75 * Fit.Taller)).Size();
            Cam.Stop = 3.4;
        }
        else if (T < Wide)
        {
            Out.Cut = 12;
            const double S = Ease(T, Split + 1., Wide + .4);
            Cam.Eye = FMath::Lerp(V(-370., 120., 232. + Fit.Taller), V(-440., 190., 318. + Fit.Taller), S) + V(0., 0., Sway);
            Cam.Target = FMath::Lerp(V(1500., -40., -70.), V(2100., 60., -120.), S);
            Cam.View = 58.;
            Cam.Focus = 900.;
            Cam.Stop = 7.;
        }
        else
        {
            Out.Cut = 13;
            const double S = 1. - exp(-(T - Wide) * .42);
            Cam.Eye = FMath::Lerp(V(-560., 140., 214. + Fit.Taller), V(-770., 215., 330. + Fit.Taller), S) + V(0., 0., Sway);
            Cam.Target = FMath::Lerp(V(2600., 420., -190.), V(2600., 480., -230.), S);
            Cam.View = 54.;
            Cam.Focus = 1300.;
            Cam.Stop = 7.;
        }
        Shake(Cam, T, 3.2 * Quake + 6. * exp(-FMath::Abs(T - Split - .3) * 3.));

        for (auto *Skin : Skins)
        {
            Skin->SetScalarParameterValue(TEXT("Reach"), T);
            Skin->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
        }
        for (auto *Skin : {RiverSkin, FallSkin})
        {
            Skin->SetScalarParameterValue(TEXT("Reach"), T);
            Skin->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
        }
        // Nothing pours before the ground has opened.
        Pouring->SetVisibility(!Away && T > Split);
        Air Sky(Cam);
        const FLinearColor Hot(1.f, .36f, .08f);
        FRandomStream Pick(88);
        for (auto &Piece : Lids)
        {
            if (T > Piece->Start + 2.8)
            {
                Piece->Part->SetVisibility(false);
                continue;
            }
            const double Age = T - Piece->Start, Shaken = Ease(T, Piece->Start - .8, Piece->Start), Fall = FMath::Max(0., Age);
            V P = Piece->Home - Up * (13. * Shaken + 460. * Fall * Fall) + V(0., Piece->Drift * Fall, 1.6 * Shaken * sin(T * 57. + Piece->Drift));
            const double Bed2 = RiverAt(Piece->Home.X) - 170.;
            const V Spin = Piece->Spin * (.10 * Shaken + 1.6 * Fall);
            // It floats for a moment before the river takes it.
            const double Depth = P.Z - (Bed2 + 150.);
            if (Depth < 0.)
                P.Z = Bed2 + 150. + 150. * (exp(Depth / 260.) - 1.);
            Piece->Part->SetRelativeTransform(FTransform(FRotator(Spin.Y, Spin.Z, Spin.X), District + P));
            Piece->Part->SetVisibility(Fall < 2.6);
            Piece->Skin->SetScalarParameterValue(TEXT("Reach"), T);
            Piece->Skin->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
            FRandomStream Own(int(Piece->Home.X * 7. + Piece->Home.Y));
            // Where it lands, the river leaps.
            const double Hit = Piece->Start + FMath::Sqrt(FMath::Max(1., Piece->Home.Z - RiverAt(Piece->Home.X)) / 460.), Since = T - Hit;
            const double Big = 1. + Piece->Home.X / 3600.;
            for (int K = 0; K < 10; ++K)
            {
                const double A = Own.FRand() * Tau, Fast = Own.FRandRange(90., 330.), Rise = Own.FRandRange(420., 980.) * FMath::Sqrt(Big), Life = Own.FRandRange(.9, 1.7);
                if (Since > 0. && Since < Life)
                    Sky.Mote(V(Piece->Home.X, Piece->Home.Y, RiverAt(Piece->Home.X)) + V(cos(A) * Fast * Since, sin(A) * Fast * Since, Rise * Since - 480. * Since * Since), Own.FRandRange(2., 6.5) * Big * (1. - .6 * Since / Life), Hot, 4.2 * (1. - Since / Life));
            }
            const double Smoke = T - Piece->Start + .1, Life2 = 2.6;
            // Not in the face of whoever looks back at the hero.
            if (Smoke > 0. && Smoke < Life2 && (Out.Cut != 11 || V::Dist2D(Piece->Home, Cam.Eye) > 560.))
                for (int K = 0; K < 4; ++K)
                {
                    const double U = Smoke / Life2, Key = FMath::Frac(Piece->Drift * .37 + K * .41);
                    Sky.Puff(Piece->Home + V(260. * (FMath::Frac(Key * 7.3) - .5), 90. * (K - 1.5), 10. + (110. + 300. * Key) * U), (34. + (90. + 110. * FMath::Frac(Key * 3.7)) * FMath::Sqrt(U)) * FMath::Sqrt(Big), FMath::Lerp(FLinearColor(1.2f, .40f, .13f), FLinearColor(.20f, .10f, .10f), float(FMath::Min(1., U * 1.7))),
                             (Out.Cut == 11 ? .10 : .19) * FMath::SmoothStep(0., .08, U) * FMath::Square(1. - U), Key * 9., Key * 6. + U);
                }
        }
        // Out of the shaft into the open. The eye needs a moment.
        if (!Away && T < Land + .4)
            Sky.Mote(Cam.Eye + Sky.Sight * 160., 420., Daylight2, 1.5 * FMath::Square(1. - Ease(T, Land - .1, Land + .4)));
        if (Out.Cut == 11)
            for (int I = 0; I < 80; ++I)
            {
                // Dust along the way of the foot that slides.
                const double Start = Split + Pick.FRandRange(.06, .5), Life = Pick.FRandRange(.5, 1.2), Age = T - Start, U = Age / Life, A = Pick.FRand() * Tau, Key = Pick.FRand();
                if (U <= 0. || U >= 1.)
                    continue;
                Actor Then;
                Act(Start, Then);
                const V P = Then.RightFoot.At + V(-28. * Age, 0., 3.) + V(cos(A), sin(A), .3 + .4 * Key) * (52. * (1. - exp(-Age * 4.)));
                Sky.Puff(P, 9. + 34. * FMath::Sqrt(U), FLinearColor(.95f, .46f, .28f), .26 * FMath::SmoothStep(0., .06, U) * FMath::Square(1. - U), Key * 9., A + U);
            }
        // Embers over the open fault, and the light in its air.
        for (int I = 0; I < 520; ++I)
        {
            const double X = FaultFrom + FMath::Square(Pick.FRand()) * 6000., S = Pick.FRandRange(-1., 1.), Life = Pick.FRandRange(2.2, 5.), A = Pick.FRand() * Tau;
            const double Age = FMath::Fmod(T + Pick.FRandRange(0., 20.), Life), U = Age / Life, On = Ease(T, Breaks(X) + .3, Breaks(X) + 1.4);
            const V P(X - 30. * Age, Course(X) + S * Half(X) * .8 + 40. * sin(Age * 1.4 + A), RiverAt(X) + Pick.FRandRange(150., 330.) * Age);
            Sky.Mote(P, Pick.FRandRange(1., 2.8) * (1. + X / 5000.), Hot, 2.8 * On * sin(UE_DOUBLE_PI * U) * (.7 + .3 * sin(T * 9. + A)));
        }
        for (int I = 0; I < 16; ++I)
        {
            const double X = 500. + 480. * I, On = Ease(T, Breaks(X), Breaks(X) + 1.6);
            Sky.Mote(V(X, Course(X), RiverAt(X) + 260.), 420. + 60. * I, Hot, .075 * On * (1. + .1 * sin(T * 2.1 + I)));
            Sky.Puff(V(X, Course(X) + 90. * sin(I * 2.), RiverAt(X) + 520. + 46. * FMath::Fmod(T + I * 1.7, 9.)), 330. + 26. * I, FLinearColor(.36f, .13f, .09f), .15 * On, I * 1.3, I + .06 * T);
        }
        for (const V &P : Pours)
        {
            const double On = Ease(T, Breaks(P.X) + 1.2, Breaks(P.X) + 2.);
            Sky.Mote(P + Up * 60., 210. + P.X * .03, Hot, .55 * On);
            for (int K = 0; K < 14; ++K)
            {
                const double Life = Pick.FRandRange(.6, 1.2), Age = FMath::Fmod(T + Pick.FRand() * 5., Life), A = Pick.FRand() * Tau;
                Sky.Mote(P + V(cos(A) * 120. * Age, sin(A) * 120. * Age, Pick.FRandRange(200., 430.) * Age - 380. * Age * Age), 7. + P.X * .0016, Hot, 3. * On * (1. - Age / Life));
            }
        }
        // Dust that jumps from the plain while it shakes.
        for (int I = 0; I < 200; ++I)
        {
            const double X = Pick.FRandRange(-300., 1500.), Y = Pick.FRandRange(-420., 420.), Life = Pick.FRandRange(.35, .7), Age = FMath::Fmod(T + Pick.FRand() * 3., Life);
            Sky.Mote(V(X, Y, Plain(X, Y) + 110. * Age - 170. * Age * Age), Pick.FRandRange(.7, 1.8), FLinearColor(1.f, .56f, .42f), .5 * Quake);
        }
        Sky.Light.Apply(Motes, Motes->GetMaterial(0));
        Sky.Dust.Apply(Billows, Billows->GetMaterial(0));
        const double Flicker = 1. + .07 * sin(T * 6.1) + .05 * sin(T * 10.3);
        for (int I = 0; I < 6; ++I)
        {
            const double X = 700. + 850. * I + 160. * I * I;
            Glow[I]->SetIntensity((1.3e5 + 1.1e5 * I) * Ease(T, Breaks(X) - .1, Breaks(X) + 1.) * Flicker);
        }
        Near->SetIntensity(Away ? 0. : 12000. * Ease(T, Split - .1, Split + .9) * Flicker + 26000. * Ease(T, Breaks(330.), Breaks(330.) + .8) * Flicker);
    }
};
} // namespace

static const Billing RedFaultBilling(TEXT("RedFault"), TEXT("The Red Fault opens"), TEXT("The ground is warm underfoot."),
                                     []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<Fault, ESPMode::ThreadSafe>(); });
} // namespace Cinema

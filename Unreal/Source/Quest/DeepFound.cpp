#include "Depths.h"
#include "Async/ParallelFor.h"
#include "Components/PointLightComponent.h"
#include "Expanse.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "QuestTerrainArt.h"

// The Deep is found. The last boss of the Expanse is gone, and nothing is left
// but the hero and the sky. Then the ground gives way over a stair, and
// somebody comes up it: the captain of the hired hands, with maps of what is
// below. A torch dropped into the shaft shows how far down it goes.
namespace Cinema
{
namespace
{
using Meadow::Terra::Blend;
using V2D = FVector2D;
constexpr double Tau = UE_DOUBLE_PI * 2.;
const V Up(0., 0., 1.);
constexpr double Give = 3.3, Under = 6.1, Meet = 8.7, Talk = 12.4, Drop = 17.3, Edge = 24.3, Rest = 29.1;

// The stair goes down along +X, under the plain.
constexpr double Mouth = 250., Roof = 950., HalfWide = 178., Run = 34., Rise = 19.;
constexpr int Steps = 46;
double StairAt(double X) { return -Rise / Run * FMath::Max(0., X - Mouth); }

// The shaft, far from the plain. The landing ends at X = 0.
const V Down(-90000., 0., 0.);
constexpr double Radius = 1240., Floor = 560.;
constexpr int Floors = 17, Bays = 20;
const V Axis(Radius - 40., 0., 0.), Ledge(-26., -250., 174.);
double Fallen(double Age)
{
    // Air holds the torch back after the first floors.
    constexpr double Fast = 1500., Pull = 620.;
    return Age <= 0. ? 0. : Fast * Fast / Pull * FMath::Loge(cosh(Pull * Age / Fast));
}

struct Found final : Film
{
    Measure Fit{Meadow::Outfit().Body}; // Of the hero.
    void Cast(const Role &Who) override { Fit = Measure(Who.Now.Body); }
    // How far the captain looks down to meet the eye of the hero.
    static constexpr double CaptainEyes = 217.;
    double Level(double Away) const { return Dip(CaptainEyes, 214. + Fit.Face, Away); }

    Mesh Plain{false}, Dome{false}, Far{false}, Gems{false}, Stones{false}, Stair{false}, Rock{false};
    Mesh Ring[4] = {Mesh(false), Mesh(false), Mesh(false), Mesh(false)};
    Mesh Shell{false}, Landing{false}, Iron{false}, LampIron{false}, LampGlass{false}, Stick{false}, Chart{false}, Roll{false};
    struct Slab
    {
        Mesh Shape{false};
        V Home, Spin;
        double Start;
        UProceduralMeshComponent *Part = nullptr;
    };
    TArray<Mesh> Around;
    // Only one of the two places is there at a time.
    TArray<UProceduralMeshComponent *> Outdoors, Shafted;
    TArray<TUniquePtr<Slab>> Lids;
    UProceduralMeshComponent *Lantern2[2] = {}, *Torch = nullptr, *Sheet = nullptr, *Rolled = nullptr, *Flames = nullptr, *Motes = nullptr, *Billows = nullptr, *Hoist = nullptr;
    TArray<UProceduralMeshComponent *> Hung;
    UMaterialInstanceDynamic *FlameSkin = nullptr;
    static constexpr int Hung2 = 7;
    UPointLightComponent *Lamp = nullptr, *TorchLamp = nullptr, *HungLamp[Hung2] = {}, *Rising = nullptr, *LedgeLamp = nullptr;
    Player Captain;
    static constexpr double HungAt[Hung2][2] = {{-.63, 0.}, {.94, -1.}, {0., -1.}, {-.32, -2.}, {0., -3.}, {.32, -4.}, {0., -5.}};

    double Length() const override { return Rest; }
    const TCHAR *Title() const override { return TEXT("THE DEEP"); }
    double TitleAt() const override { return Edge + 1.3; }
    TConstArrayView<Caption> Captions() const override
    {
        static constexpr Caption Lines[] = {{.8, 3.1, TEXT("There is nothing here but you and the infinite.")},
                                            {6.6, 8.6, TEXT("Something is coming up.")},
                                            {13.2, 16.9, TEXT("“The Deep goes further than you know.”")}};
        return Lines;
    }

    void BuildPlain()
    {
        // Black glass from edge to edge, with the sky in it. Fine cracks run
        // through it near the place that is about to give way.
        const Finish Glass(0x3a2b45, .46, 0., 0.), Dust(0x7b5a6c, .78, 0., 0.);
        auto Shape = [&](double X, double Y) {
            const double D = FMath::Sqrt(X * X + Y * Y);
            const Shard S = Split(V(X, Y, 0.) / 210. + V(1., 2., .5));
            // Quite flat wherever the hero puts a foot down.
            const double Near = FMath::SmoothStep(75., 420., V2D(X - FMath::Clamp(X, -90., 270.), Y).Size());
            return (1.8 * S.Step + 1.3 * S.Slant) * Near - 2.4 * exp(-S.Edge * 24.) * (.35 + .65 * Near) + 26. * FMath::SmoothStep(1200., 7000., D) * Fractal(V(X, Y, 0.) / 1500., 3);
        };
        // Four sheets around the opening.
        auto Sheet2 = [&](double X0, double X1, double Y0, double Y1, int Nx, int Ny) {
            Plain.Patch(Nx, Ny, [&](int I, int J) -> Mesh::PatchSample {
                // Every sheet has to look up, whichever way it runs.
                const bool Turned = (X1 - X0) * (Y1 - Y0) < 0.;
                const double U = Turned ? 1. - I / (Nx - 1.) : I / (Nx - 1.), W = J / (Ny - 1.);
                auto Bend = [](double A, double B, double T) {
                    // Points crowd at the end that is closer to the hero.
                    const double Span = B - A;
                    if (FMath::Abs(Span) < 1500.)
                        return FMath::Lerp(A, B, T);
                    return FMath::Abs(A) < FMath::Abs(B) ? A + Span * FMath::Pow(T, 2.6) : B - Span * FMath::Pow(1. - T, 2.6);
                };
                const double X = Bend(X0, X1, U), Y = Bend(Y0, Y1, W);
                const double Z = Shape(X, Y), E = 5.;
                const V Nn = V(Shape(X - E, Y) - Shape(X + E, Y), Shape(X, Y - E) - Shape(X, Y + E), 2. * E).GetSafeNormal();
                const Shard S = Split(V(X, Y, 0.) / 210. + V(1., 2., .5));
                const double Worn = FMath::Clamp(.30 + .55 * Fractal(V(X, Y, 0.) / 380., 4) + .8 * exp(-S.Edge * 16.), 0., 1.);
                const double Trodden = 1. - FMath::SmoothStep(40., 330., V2D(X - FMath::Clamp(X, -90., 270.), Y).Size());
                Finish Dye = Blend(Glass, Dust, FMath::Min(1., Worn * .75 + .5 * Trodden));
                // Feet and falling stone took the shine off the ground around here.
                Dye.Roughness = FMath::Lerp(.86f, Dye.Roughness, float(FMath::SmoothStep(300., 900., FMath::Sqrt(X * X + Y * Y))));
                return {V(X, Y, Z), Nn, Dye.Shade(.85 + .3 * S.Step * .5)};
            });
        };
        Sheet2(Mouth, -34000., -34000., 0., 190, 150);
        Sheet2(Mouth, -34000., 0., 34000., 190, 150);
        Sheet2(Mouth, Roof, HalfWide, 34000., 60, 160);
        Sheet2(Mouth, Roof, -HalfWide, -34000., 60, 160);
        Sheet2(Roof, 34000., 0., 34000., 150, 150);
        Sheet2(Roof, 34000., 0., -34000., 150, 150);
        // The slabs that lie over the stair until it opens.
        FRandomStream Pick(6101);
        constexpr int Nx = 6, Ny = 4;
        V2D Grid[Nx + 1][Ny + 1];
        for (int I = 0; I <= Nx; ++I)
            for (int J = 0; J <= Ny; ++J)
                Grid[I][J] = V2D(FMath::Lerp(Mouth, Roof, I / double(Nx)) + (I && I < Nx ? Pick.FRandRange(-26., 26.) : 0.), FMath::Lerp(-HalfWide, HalfWide, J / double(Ny)) + (J && J < Ny ? Pick.FRandRange(-20., 20.) : 0.));
        for (int I = 0; I < Nx; ++I)
            for (int J = 0; J < Ny; ++J)
            {
                auto Piece = MakeUnique<Slab>();
                auto Flat = [&](double U, double W) { return FMath::Lerp(FMath::Lerp(Grid[I][J], Grid[I + 1][J], U), FMath::Lerp(Grid[I][J + 1], Grid[I + 1][J + 1], U), W); };
                const V2D C = Flat(.5, .5);
                Piece->Home = V(C.X, C.Y, 0.);
                auto Skin = [&](double U, double W, double Deep) {
                    const V2D Q = Flat(U, W);
                    return V((Q.X - C.X) * (1. - .16 * Deep), (Q.Y - C.Y) * (1. - .16 * Deep), Shape(Q.X, Q.Y) - 24. * Deep * (1. + .3 * FMath::PerlinNoise3D(V(Q.X, Q.Y, 40. * Deep) / 30.)));
                };
                Piece->Shape.Patch(15, 15, [&](int K, int L) -> Mesh::PatchSample {
                    const double U = K / 14., W = L / 14., Rim = FMath::Min(FMath::Min(U, 1. - U), FMath::Min(W, 1. - W));
                    const V N2 = ((Skin(U + .02, W, 0.) - Skin(U - .02, W, 0.)) ^ (Skin(U, W + .02, 0.) - Skin(U, W - .02, 0.))).GetSafeNormal();
                    return {Skin(U, W, 0.) - Up * (2.2 * exp(-Rim * 40.)), N2.Z < 0. ? -N2 : N2, Blend(Glass, Dust, .25 + .5 * exp(-Rim * 14.))};
                });
                for (int K = 0; K < 4; ++K)
                    Piece->Shape.Patch(13, 5, [&](int A, int L) -> Mesh::PatchSample {
                        const double T = A / 12.;
                        const V2D E = K == 0 ? V2D(T, 0.) : K == 1 ? V2D(1., T) : K == 2 ? V2D(1. - T, 1.) : V2D(0., 1. - T);
                        const V P = Skin(E.X, E.Y, L / 4.);
                        return {P - Up * (L ? 0. : 2.2), V(P.X, P.Y, 0.).GetSafeNormal(), Dust.Shade(.8 - .1 * L)};
                    });
                Piece->Start = Give + .10 * FMath::Abs(I - 2.) + .16 * FMath::Abs(J - 1.5) * .7 + Pick.FRandRange(0., .16);
                if (!I && J == 1)
                    Piece->Start = Give; // The one that the hero has a foot on.
                Piece->Spin = V(Pick.FRandRange(-60., 60.), Pick.FRandRange(-90., 30.), Pick.FRandRange(-24., 24.));
                Lids.Add(MoveTemp(Piece));
            }
        for (const V &C : {V(-330., 560., 1.3), V(760., 640., 1.9), V(1500., -900., 3.4), V(-900., -760., 1.7), V(2900., 1500., 5.), V(420., -720., 1.2), V(3600., -300., 3.), V(-1500., 900., 3.2)})
            Crystals(Gems, Stones, V(C.X, C.Y, -8.), C.Z, Pick);
        for (int I = 0; I < 70; ++I)
        {
            const double A = Pick.FRand() * Tau, D = Pick.FRandRange(20., 240.);
            const V P(Mouth + 350. + cos(A) * (370. + D), sin(A) * (HalfWide + 14. + D), 0.);
            Rubble(Stones, P, V(1., 1.2, .7) * Pick.FRandRange(2., 11.), Dust, 700 + I, 0., 5);
        }
        ExpanseSky(Dome, Far, 14., 1.35, 6105);
    }

    void BuildStair()
    {
        const Finish Lime(0x9b907f, .9, 0., 0.), Old(0x625a50, .93, 0., 0.);
        FRandomStream Pick(6102);
        int Seed = 5000;
        for (int I = 0; I < Steps; ++I)
        {
            // Feet have worn a hollow into every step.
            const double X = Mouth + Run * (I + .5), Z = -Rise * (I + 1.);
            for (int J = 0; J < 3; ++J)
                Ashlar(Stair, V(X + 5., (J - 1) * 119., Z - 15. - (J == 1 ? 1.6 : 0.)), V(Run * .5 + 8., 0., 0.), V(0., 58.5, 0.), V(0., 0., 15.), Blend(Lime, Old, .2 + .5 * Pick.FRand()), ++Seed, 7);
        }
        const double End = Mouth + Run * Steps;
        for (double S : {-1., 1.})
            for (int K = 0; K < 17; ++K)
                for (int I = 0; I < 14; ++I)
                {
                    // Courses run level, and the stair cuts through them.
                    const double X = Mouth - 40. + 122. * I + (K % 2) * 61., Z = -24. - 52. * K, Low = StairAt(X - 60.), Head = X > Roof - 40. ? StairAt(X) + 150. : 0.;
                    if (X > End || Z < StairAt(X + 61.) - 70. || Z > Head + 80. || Low > Z + 120.)
                        continue;
                    Ashlar(Stair, V(X, S * (HalfWide + 34. + 4. * Pick.FRand()), Z), V(59.6, 0., 0.), V(0., 34., 0.), V(0., 0., 25.), Blend(Lime, Old, .2 + .6 * Pick.FRand()), ++Seed, 7);
                }
        // A barrel vault follows the stair down.
        for (int I = 0; I < 22; ++I)
            for (int K = 0; K < 7; ++K)
            {
                const double A = (K + .5) / 7. * UE_DOUBLE_PI, X = Roof + 20. + 44. * I;
                const V P(X, HalfWide * cos(A), StairAt(X) + 185. + 130. * sin(A)), Out(0., cos(A), sin(A)), Way(0., -sin(A), cos(A));
                Ashlar(Stair, P + Out * 22., V(21.5, 0., -12.), Way * 38., Out * 22., Blend(Lime, Old, .3 + .5 * Pick.FRand()), ++Seed, 6);
            }
        // The face of the arch under the plain, and rock beside everything.
        Rockface Raw;
        Raw.Depth = 22.;
        Raw.Block = 110.;
        Raw.Pale = Finish(0x4d3f4a, .93, 0., 0.);
        Raw.Dark = Finish(0x231c26, .95, 0., 0.);
        Cliff(Rock, 60, 26, [](double U, double W) { return V(Roof + 8., FMath::Lerp(-HalfWide - 40., HalfWide + 40., U), FMath::Lerp(-6., StairAt(Roof) + 300., W)); }, Raw, V(0., 0., -100.));
        Cliff(Rock, 60, 20, [](double U, double W) { return V(Mouth - 6., FMath::Lerp(-HalfWide - 40., HalfWide + 40., U), FMath::Lerp(-4., -40., W)); }, Raw, V(900., 0., 0.));
        // Its broken edge leaves a gap under the plain, with the sky in it.
        Rock.Quad(V(Mouth - 70., -HalfWide - 60., -11.), V(Mouth + 3., -HalfWide - 60., -11.), V(Mouth + 3., HalfWide + 60., -11.), V(Mouth - 70., HalfWide + 60., -11.), Raw.Dark, Up);
        Cliff(Rock, 30, 30, [End](double U, double W) { return V(End + 40., FMath::Lerp(-240., 240., U), StairAt(End) + FMath::Lerp(-60., 360., W)); }, Raw, V(0., 0., StairAt(End)));
        for (int I = 0; I < 46; ++I)
        {
            const double X = Pick.FRandRange(Mouth + 40., Mouth + 900.);
            Rubble(Rock, V(X, (Pick.FRand() < .5 ? -1. : 1.) * Pick.FRandRange(96., 165.), StairAt(X) + 1.), V(1., 1.2, .8) * Pick.FRandRange(4., 17.), Finish(0x3d2f3b, .8, 0., 0.), 1200 + I, 0., 6);
        }
    }

    // One floor of the old garrison, all around the shaft: a gallery behind
    // piers and arches. Worse shows how much of it has fallen. The last kind is
    // whole and open where the landing is.
    void BuildRing(int Kind)
    {
        Mesh &M = Ring[Kind];
        FRandomStream Pick(6200 + Kind);
        const Finish Lime(0x968b7b, .9, 0., 0.), Old(0x544d46, .94, 0., 0.);
        const bool Open = Kind == 3;
        const double Worse = Open ? .06 : .06 + .15 * Kind;
        const int Fine = Kind % 3 ? 3 : 5; // Of the stones. Far down they need less.
        int Seed = 9000 + 1000 * Kind;
        auto Put = [&](V P, V Out, V Half, double Tilt = 0.) {
            const V Side(-Out.Y, Out.X, 0.);
            Ashlar(M, P, Out * Half.X, Side * Half.Y, Up * Half.Z + Side * (Tilt * Half.Z), Blend(Lime, Old, .15 + .6 * Pick.FRand()), ++Seed, Fine);
        };
        const double Wide = Radius * Tau / Bays;
        for (int B = 0; B < Bays; ++B)
        {
            const double A = (B + .5) * Tau / Bays;
            if (Open && (B == 9 || B == 10))
                continue;
            const V Out(cos(A), sin(A), 0.), Side(-sin(A), cos(A), 0.), Foot = Out * (Radius + 40.);
            // The ledge that the next floor stands on.
            for (int I = 0; I < 3; ++I)
            {
                const double A2 = A + (I - 1) * Tau / Bays / 3.;
                if (Pick.FRand() > Worse * .7)
                    Put(V(cos(A2), sin(A2), 0.) * (Radius + 34.) - Up * 24., V(cos(A2), sin(A2), 0.), V(62., Wide / 6. - 1., 23.));
            }
            // A pier with a foot and a head.
            const bool Lost = Pick.FRand() < Worse;
            const int Tall = Lost ? Pick.RandRange(1, 3) : 5;
            for (int K = 0; K < Tall; ++K)
                Put(Foot + Up * (K == 0 ? 20. : K == 4 ? 272. : 40. + 36. + 73. * (K - 1)), Out, K == 0 || K == 4 ? V(50., 52., 20.) : V(40., 41., 36.));
            // Half an arch leans on each side of it.
            for (double S : {-1., 1.})
                for (int K = 0; K < 5; ++K)
                {
                    if (Lost || Pick.FRand() < Worse * .22 * K)
                        break;
                    const double B2 = (K + .5) / 5. * UE_DOUBLE_PI * .5, R = Wide * .5 - 34.;
                    const V P = Foot + Side * (S * (Wide * .5 - R * cos(B2))) + Up * (294. + R * .93 * sin(B2));
                    const V In = (Side * (S * cos(B2)) - Up * sin(B2)), Way = Side * (S * sin(B2)) + Up * cos(B2);
                    Ashlar(M, P - In * 20., Out * 36., Way * (R * UE_DOUBLE_PI / 20. + .5), In * 21., Blend(Lime, Old, .1 + .5 * Pick.FRand()), ++Seed, Fine);
                }
            // Wall above the arch, up to the next ledge.
            if (!Lost)
                for (int I = 0; I < 2; ++I)
                    Put(Foot + Side * ((I - .5) * Wide * .5) + Up * 488., Out, V(30., Wide * .25 - 1., 24.));
            // A low wall between the piers.
            const double Half = A + .5 * Tau / Bays;
            const V Out2(cos(Half), sin(Half), 0.);
            // It is gone beside the landing, where it would hide the drop.
            if (Open && B == 8)
                continue;
            if (Pick.FRand() > Worse * 2.2)
                for (int K = 0; K < 2; ++K)
                    Put(Out2 * (Radius + 26.) + Up * (22. + 42. * K), Out2, V(17., Wide * .5 - 46., 20.5));
            else
                for (int K = 0; K < 5; ++K)
                    Rubble(M, Out2 * (Radius + 60. + 60. * Pick.FRand()) + V(-Out2.Y, Out2.X, 0.) * Pick.FRandRange(-110., 110.) + Up * 10., V(1., 1.2, .8) * Pick.FRandRange(9., 30.), Old, 2000 + B * 7 + K, 0., 6);
            // Things that the garrison left on the gallery: racks and bunks.
            if (Pick.FRand() < .42)
            {
                const Finish Wood(0x4d3625, .92, 0., 0.);
                const V P = Out2 * (Radius + 235.);
                const V Side2(-Out2.Y, Out2.X, 0.);
                for (double X : {-70., 70.})
                    Ashlar(M, P + Side2 * X + Up * 84., Out2 * 6., Side2 * 6., Up * 84., Wood, ++Seed, 4);
                for (double Z : {40., 96., 150.})
                    Ashlar(M, P + Up * Z, Out2 * 24., Side2 * 74., Up * 5., Wood.Shade(.8 + .4 * Pick.FRand()), ++Seed, 4);
            }
        }
        // The back of the gallery and its floor.
        Rockface Back;
        Back.Depth = 26.;
        Back.Block = 130.;
        Back.Pale = Old;
        Back.Dark = Old.Shade(.42);
        Back.Seed = 20 + Kind;
        const double Gap = Open ? .37 : 0.;
        Cliff(M, Kind % 3 ? 130 : 220, Kind % 3 ? 12 : 22, [Gap](double U, double W) { const double A = UE_DOUBLE_PI + Gap + U * (Tau - 2. * Gap); return V(cos(A), sin(A), 0.) * (Radius + 330.) + Up * FMath::Lerp(-10., Floor - 20., W); }, Back, V(0., 0., 280.));
        Back.Depth = 5.;
        Cliff(M, 100, 5, [Gap](double U, double W) { const double A = UE_DOUBLE_PI + Gap + U * (Tau - 2. * Gap); return V(cos(A), sin(A), 0.) * (Radius + FMath::Lerp(20., 340., W)) + Up * 1.; }, Back, V(0., 0., 3000.));
        Cliff(M, 100, 5, [](double U, double W) { const double A = U * Tau; return V(cos(A), sin(A), 0.) * (Radius + FMath::Lerp(20., 340., W)) + Up * (Floor - 48.); }, Back, V(0., 0., -3000.));
    }

    void BuildLanding()
    {
        const Finish Lime(0x9b907f, .9, 0., 0.), Old(0x625a50, .93, 0., 0.), Black(0x2d2928, .5, .8, 0.);
        FRandomStream Pick(6300);
        int Seed = 20000;
        // Broken flags that reach out over the drop.
        for (int I = 0; I < 9; ++I)
            for (int J = -4; J <= 4; ++J)
            {
                const double X = -52. - 104. * I, Y = J * 104. + (I % 2 ? 26. : -26.), Cut = I ? 0. : 10. + 18. * FMath::Abs(sin(J * 2.1));
                Ashlar(Landing, V(X - Cut, Y, -15. - 1.5 * Pick.FRand()), V(51. - Cut, 0., 0.), V(0., 51.4, 0.), V(0., 0., 15.), Blend(Lime, Old, .2 + .5 * Pick.FRand()), ++Seed, 7);
            }
        // What is left of the wall at the edge. The right side of the picture
        // stays open for the card.
        for (int I = 0; I < 4; ++I)
            for (int K = 0; K < 3 - (I > 1); ++K)
                Ashlar(Landing, V(-26., -210. - 84. * I + 20. * (K % 2), 20. + 40. * K), V(23., 0., 0.), V(0., 41., 0.), V(0., 0., 19.4), Blend(Lime, Old, .2 + .5 * Pick.FRand()), ++Seed, 7);
        for (double S : {-1., 1.})
            for (int K = 0; K < 8; ++K)
                Ashlar(Landing, V(-120., S * 470., 38. + 76. * K), V(62. - 14. * (K && K < 7), 0., 0.), V(0., 62. - 14. * (K && K < 7), 0.), V(0., 0., 37.4), Blend(Lime, Old, .2 + .4 * Pick.FRand()), ++Seed, 7);
        for (int I = 0; I < 26; ++I)
            Rubble(Landing, V(Pick.FRandRange(-330., -12.), Pick.FRandRange(-420., 420.), 2.), V(1., 1.2, .7) * Pick.FRandRange(2., 12.), Old, 3000 + I, 0., 5);
        // The hoist that once served every floor.
        Chain(Iron, V(0., 0., 1500.), V(0., 0., -Floor * Floors), 0., 46., Black);
        for (int K = 0; K < 3; ++K)
            Chain(Iron, V(cos(K * 2.1 + .4) * (Radius + 30.), sin(K * 2.1 + .4) * (Radius + 30.), 120. - 900. * K), V(cos(K * 2.1 + 2.7) * (Radius + 30.), sin(K * 2.1 + 2.7) * (Radius + 30.), -330. - 1050. * K), 220., 30., Black);
        // Solid rock above, and nothing below that a torch could show.
        Rockface Raw;
        Raw.Depth = 120.;
        Raw.Block = 330.;
        Raw.Pale = Finish(0x5a524b, .94, 0., 0.);
        Raw.Dark = Finish(0x24201f, .96, 0., 0.);
        Cliff(Shell, 150, 60, [](double U, double W) { const double A = U * Tau, B = W * UE_DOUBLE_PI * .5; return V(cos(A) * cos(B) * (Radius + 380.), sin(A) * cos(B) * (Radius + 380.), 1080. + 900. * sin(B)); }, Raw, V(0., 0., 500.));
        Cliff(Shell, 60, 40, [](double U, double W) { return V(-Axis.X - 940., FMath::Lerp(-560., 560., U), FMath::Lerp(-40., 720., W)); }, Raw, V(0., 0., 200.));
        for (double S : {-1., 1.})
            Cliff(Shell, 60, 40, [S](double U, double W) { return V(-Axis.X + FMath::Lerp(-960., 40., U), S * 520., FMath::Lerp(-40., 720., W)); }, Raw, V(-Axis.X - 400., 0., 200.));
        Cliff(Shell, 60, 40, [](double U, double W) { return V(-Axis.X + FMath::Lerp(-960., 40., U), FMath::Lerp(-560., 560., W), 640.); }, Raw, V(-Axis.X - 400., 0., 100.));
    }

    void BuildThings()
    {
        Lantern(LampIron, LampGlass);
        const Finish Wood(0x4b321f, .9, 0., 0.), Rag(0x231713, .95, 0., 0.);
        Stick.Stem(V(0., 0., -46.), V(0., 0., 12.), 2.1, 2.7, Wood, 12);
        Stick.Oval(V(0., 0., 16.), V(5.2, 5.2, 9.), Rag, 14, true);
        // A long map that hangs from its roll. It shows the stair at the top,
        // and floor under floor, and goes on past its lower edge.
        const Finish Paper(0xcdb183, .88, 0., 0.), Ink(0x3a2417, .92, 0., 0.);
        auto Sheet2 = [](double U, double W) {
            const double Curl = 5. * exp(-(1. - W) * 9.);
            return V(-1.5 - 2.6 * sin(W * 3.) - Curl - 1.2 * cos(U * UE_DOUBLE_PI), 27. * (2. * U - 1.), -86. * W + 2. * Curl * W);
        };
        Chart.Patch(33, 65, [&](int I, int J) -> Mesh::PatchSample {
            const double U = I / 32., W = J / 64.;
            const V N = ((Sheet2(U, W + .01) - Sheet2(U, W - .01)) ^ (Sheet2(U + .01, W) - Sheet2(U - .01, W))).GetSafeNormal();
            const double Rim = FMath::Min(FMath::Min(U, 1. - U), 1. - W), Stain = FMath::PerlinNoise3D(V(U * 3., W * 8., 2.)) + .5 * FMath::PerlinNoise3D(V(U * 11., W * 30., 5.));
            return {Sheet2(U, W), N.X > 0. ? -N : N, Paper.Shade(.86 + .24 * Stain - .42 * exp(-Rim * 26.))};
        });
        auto Line = [&](V2D A, V2D B, double Thick) {
            constexpr int Bits = 6;
            const V2D Side = V2D(-(B - A).Y * 86. / 54., (B - A).X * 54. / 86.).GetSafeNormal() * Thick;
            for (int I = 0; I < Bits; ++I)
            {
                const V2D P = FMath::Lerp(A, B, I / double(Bits)), Q = FMath::Lerp(A, B, (I + 1.) / Bits), S(Side.X / 54., Side.Y / 86.);
                auto On = [&](V2D K) { return Sheet2(FMath::Clamp(K.X, 0., 1.), FMath::Clamp(K.Y, 0., 1.)) + V(-.35, 0., 0.); };
                Chart.Quad(On(P - S), On(P + S), On(Q + S), On(Q - S), Ink, V(-1., 0., 0.));
            }
        };
        for (int I = 0; I < 11; ++I)
        {
            const double W = .12 + .086 * I, Half = .17 + .035 * sin(I * 2.1);
            Line({.5 - Half, W}, {.5 + Half, W}, .42);
            Line({.5 - Half, W}, {.5 - Half * .96, FMath::Min(1., W + .086)}, .36);
            Line({.5 + Half, W}, {.5 + Half * .96, FMath::Min(1., W + .086)}, .36);
            for (int K = 0; K < 4; ++K)
                Line({.5 - Half + Half * .5 * (K + .5), W + .02}, {.5 - Half + Half * .5 * (K + .5), W + .06}, .18);
            if (I % 2)
                Line({.5 + Half, W + .03}, {.93, W + .02 * sin(I)}, .26);
            else
                Line({.5 - Half, W + .04}, {.08, W + .05}, .26);
        }
        Line({.5, .02}, {.42, .06}, .4);
        Line({.42, .06}, {.52, .12}, .4);
        Roll.Stem(V(0., -30., 0.), V(0., 30., 0.), 3.1, 3.1, Paper.Shade(.8), 14);
        for (double S : {-1., 1.})
            Roll.Oval(V(0., S * 32., 0.), V(3.8, 2.2, 3.8), Wood, 12, true);
    }

    void Draft() override;

    // The land above and the shaft below know nothing of each other. Each of them
    // is built, raised and played by itself, so either can get other scenery.
    // What goes from one to the other is the captain, the lantern and the torch.
    void RaisePlain(Set &Stage)
    {
        using EPaint = Set::EPaint;
        const auto Here = FTransform::Identity;
        // The plain is level, so only what stands on it casts a shadow.
        for (Mesh &M : Around)
            Outdoors.Add(Stage.Put(M, EPaint::Magma, false, Here));
        Outdoors.Add(Stage.Put(Stones, EPaint::Magma, true, Here));
        for (Mesh *M : {&Stair, &Rock})
            Outdoors.Add(Stage.Put(*M, EPaint::Magma, true, Here));
        Outdoors.Add(Stage.Put(Gems, EPaint::Solid, true, Here));
        Outdoors.Add(Stage.Put(Dome, EPaint::Solid, false, Here));
        Outdoors.Add(Stage.Put(Far, EPaint::Solid, false, Here));
        for (auto &Piece : Lids)
            Piece->Part = Stage.Put(Piece->Shape, EPaint::Magma, true, FTransform(Piece->Home));
    }

    void RaiseShaft(Set &Stage)
    {
        using EPaint = Set::EPaint;
        const FTransform Shaft(Down + Axis);
        for (int I = -1; I < Floors; ++I)
        {
            // Floors are alike and yet never the same: turned, and worse
            // the farther down they are.
            const int Kind = !I ? 3 : I < 3 ? 0 : I < 8 ? (I % 3 == 0 ? 0 : 1) : 1 + I % 2;
            Mesh Copy = Ring[Kind];
            const double Turned = I == 0 ? 0. : (I * 7) % Bays * 360. / Bays;
            Shafted.Add(Stage.Put(Copy, EPaint::Magma, I < 7, FTransform(FRotator(0., Turned, 0.), Down + Axis - Up * (Floor * I))));
        }
        Shafted.Add(Stage.Put(Shell, EPaint::Magma, true, Shaft));
        Shafted.Add(Stage.Put(Landing, EPaint::Magma, true, FTransform(Down)));
        Hoist = Stage.Put(Iron, EPaint::Solid, true, Shaft);
        for (int K = 0; K < Hung2; ++K)
        {
            // In the middle of an arch.
            const double A = (FMath::RoundToDouble(HungAt[K][0] / Tau * Bays - .0)) * Tau / Bays;
            const V P = Down + Axis + V(cos(A) * (Radius + 34.), sin(A) * (Radius + 34.), HungAt[K][1] * Floor + 330.);
            for (Mesh *M : {&LampIron, &LampGlass})
            {
                Mesh Copy = *M;
                Stage.Put(Copy, EPaint::Solid, false, FTransform(FRotator::ZeroRotator, P, V(1.5)));
            }
            Mesh Hook(false);
            Chain(Hook, V(0., 0., 118.), V(0., 0., -4.), 0., 9., Finish(0x2d2928, .5, .8, 0.));
            Stage.Put(Hook, EPaint::Solid, false, FTransform(P));
            HungLamp[K] = Stage.Lamp(P - Up * (LanternDrop * 1.5), 950., FLinearColor(1.f, .47f, .15f), false);
        }
        // One stands on what is left of the wall, beside the two.
        for (Mesh *M : {&LampIron, &LampGlass})
        {
            Mesh Copy = *M;
            Stage.Put(Copy, EPaint::Solid, false, FTransform(Down + Ledge));
        }
        LedgeLamp = Stage.Lamp(Down + Ledge - Up * LanternDrop, 1300., FLinearColor(1.f, .56f, .22f), true);
    }

    void Raise(Set &Stage) override
    {
        using EPaint = Set::EPaint;
        const auto Here = FTransform::Identity;
        RaisePlain(Stage);
        RaiseShaft(Stage);
        for (int I = 0; I < 2; ++I)
        {
            Mesh Copy = I ? LampGlass : LampIron;
            Lantern2[I] = Stage.Put(Copy, EPaint::Solid, false, Here);
        }
        Torch = Stage.Put(Stick, EPaint::Solid, false, Here);
        Sheet = Stage.Put(Chart, EPaint::Solid, true, Here);
        Rolled = Stage.Put(Roll, EPaint::Solid, true, Here);
        Captain.Cast(Stage.Figure(TEXT("Captain")));
        Mesh Blank(false);
        Flames = Stage.Put(Blank, EPaint::Flame, false, Here);
        FlameSkin = Stage.Skin(Flames);
        Motes = Stage.Put(Blank, EPaint::Glow, false, Here);
        Billows = Stage.Put(Blank, EPaint::Smoke, false, Here);
        Lamp = Stage.Lamp(V::ZeroVector, 1700., FLinearColor(1.f, .58f, .24f), true);
        Rising = Stage.Lamp(V::ZeroVector, 1500., FLinearColor(1.f, .56f, .22f), false);
        Lamp->SetSourceRadius(15.f);
        TorchLamp = Stage.Lamp(V::ZeroVector, 2600., FLinearColor(1.f, .50f, .17f), true);
        TorchLamp->SetSourceRadius(26.f);
    }

    static constexpr double Tread0 = 228.; // One foot is on the slabs over the stair.
    static void Tread(double T, Actor &Hero)
    {
        constexpr double Pace = 118., Stop = Tread0, Arrive = 2.7, Brake = 1.;
        const double Yet = FMath::Max(0., Arrive - T), Gone = Yet >= Brake ? Pace * (Yet - Brake * .5) : Pace * Yet * Yet / Brake * .5;
        Hero.Feet = V(Stop - Gone, 0., 0.);
        Hero.Steps = 60. - Gone / Actor::StepLength;
        Hero.Walk = Ease(Yet, 0., Brake * .8);
        if (T >= Under)
            Hero.Feet.X = 62.; // After the leap.
    }
    // The moments at which a foot comes down in it.
    static constexpr double Lands[] = {.58, .64, 1.04, 1.30, 2.12, 2.72};
    // The ground goes from under the front foot. A push off the one behind, a
    // low leap back, a landing on bent knees and one more step to catch the
    // fall. Then closer again, testing the ground before any weight goes on it.
    void Leap(double Age, Actor &Hero) const
    {
        const double Broad = 14. + 7. * Fit.Broad;
        Hero.Walk = 0.;
        Hero.Steps = 60.;
        Hero.Gather = 0.;
        Hero.Feet = V(Track(Age, {{0., Tread0}, {.13, Tread0 + 9.}, {.22, Tread0 - 4.}}), 0., 0.);
        // In the air nothing slows it down.
        Hero.Feet.X -= 134. * FMath::Clamp((Age - .19) / .43, 0., 1.) + 48. * (1. - exp(-FMath::Max(0., Age - .62) * 3.4));
        Hero.Feet.X += Track(Age, {{1.75, 0.}, {2.45, 38.}, {2.8, 46.}});
        Actor::Foot &L = Hero.LeftFoot, &R = Hero.RightFoot;
        L.On = R.On = 1.;
        L.At = V(Tread0 + 25., -Broad, 0.);
        R.At = V(Tread0 - 31., Broad, 0.);
        // It sinks with the slab until it finds nothing to stand on.
        L.At.Z -= 490. * FMath::Square(FMath::Clamp(Age, 0., .17)) * (1. - Ease(Age, .17, .4));
        L.Turn = -8.;
        R.Turn = 16.;
        R.Heel = 34. * Swell(Age, .08, .22, .28, .5);
        Stride(L, Age, .17, Lands[1], V(116., -Broad - 7., 0.), 27., 16.);
        Stride(R, Age, .23, Lands[0], V(38., Broad + 9., 0.), 20., 24.);
        Stride(R, Age, .78, Lands[2], V(-22., Broad + 15., 0.), 9., 20.);
        Stride(L, Age, 1.0, Lands[3], V(78., -Broad - 5., 0.), 5., 10.);
        Stride(L, Age, 1.68, Lands[4], V(120., -Broad - 2., 0.), 8., -9.);
        Stride(R, Age, 2.26, Lands[5], V(50., Broad + 6., 0.), 7., 8.);
        const double Air = Age > .19 && Age < .62 ? sin(UE_DOUBLE_PI * (Age - .19) / .43) : 0.;
        Hero.Sway = V(0., Track(Age, {{.6, 0.}, {.85, 9.}, {1.2, -7.}, {1.7, 3.}, {2.2, -8.}, {2.7, -3.}}), 15. * Air);
        Hero.Crouch = Track(Age, {{-.1, 7.}, {.1, 20.}, {.22, 4.}, {.42, 13.}, {.60, 17.}, {.77, 50.}, {1.02, 24.}, {1.24, 30.}, {1.65, 13.}, {2.2, 21.}, {2.8, 15.}});
        Hero.Lean = Track(Age, {{-.1, 7.}, {.13, 15.}, {.34, -27.}, {.56, -14.}, {.76, 34.}, {1.04, -13.}, {1.38, 12.}, {1.7, 3.}, {2.4, 20.}, {2.8, 24.}});
        Hero.Twist = Track(Age, {{0., 0.}, {.3, 17.}, {.7, -8.}, {1.0, 19.}, {1.5, 4.}, {2.1, -10.}, {2.6, 6.}});
        Hero.Bank = Track(Age, {{.5, 0.}, {.95, -11.}, {1.35, 5.}, {1.8, 0.}});
        Hero.Nod = Track(Age, {{-.1, 14.}, {.1, 24.}, {.32, 2.}, {.76, 4.}, {1.1, 15.}, {1.7, 9.}, {2.5, 22.}});
        Hero.Look = Track(Age, {{1.2, 0.}, {1.6, 9.}, {2.1, -10.}, {2.6, -4.}});
        Hero.Shrug = Track(Age, {{0., 0.}, {.25, 6.}, {.8, 4.}, {1.7, 1.}});
        Hero.Spread = Track(Age, {{-.1, .25}, {.12, .5}, {.30, 1.}, {.62, .9}, {.80, .55}, {1.02, 1.}, {1.35, .7}, {1.9, .35}, {2.8, .28}});
        // One arm is flung up in the air, comes down behind to catch the fall,
        // and swings to the front again for balance.
        Hero.Reach = Track(Age, {{.06, 0.}, {.26, 1.}, {1.12, 1.}, {1.6, 0.}});
        Hero.Palm = V(Hero.Feet.X + Fit.Reach * Track(Age, {{.06, 30.}, {.34, 58.}, {.56, 26.}, {.78, -42.}, {1.12, 46.}}),
                      -Broad - Fit.Reach * Track(Age, {{.06, 22.}, {.34, 34.}, {.78, 46.}, {1.12, 58.}}),
                      Track(Age, {{.06, 108.}, {.34, 186. + Fit.Taller}, {.56, 150.}, {.78, 88.}, {1.12, 134.}}));
        Hero.Wrist = FRotator(20., 0., 0.);
    }
    static void Climb(double T, Stance &Who)
    {
        // Up out of the dark, slower at the end. The feet meet every step.
        constexpr double Pace = 86., Stop = Mouth + 34., Arrive = Talk - .5, Brake = 1.1;
        const double Yet = FMath::Max(0., Arrive - T), Gone = Yet >= Brake ? Pace * (Yet - Brake * .5) : Pace * Yet * Yet / Brake * .5;
        const double X = Stop + Gone;
        // To one side at first, so that the hero is seen past the lantern.
        Who.Feet = V(X, T < Meet ? -46. : 14., FMath::Min(0., StairAt(X) - 6.));
        Who.Heading = 180.;
        Who.Steps = 60. - Gone / Actor::StepLength;
        Who.Walk = Ease(Yet, 0., Brake * .8);
        // Nobody of that age and with that much on the shoulders just glides up
        // a stair. Every step lifts the whole weight on one bent knee.
        const double Work = Who.Walk * Ease(Yet, .1, 1.6), Push = .5 + .5 * cos(2. * Who.Steps * Tau - .6);
        Who.Lean = 12. * Work + 3. * Work * Push;
        Who.Crouch = Work * (3. + 6. * Push);
        Who.Sway.Y = -4.5 * Work * sin(Who.Steps * Tau);
        Who.Twist = 9. * Work * cos(Who.Steps * Tau);
        Who.Nod = 9. * Work;
        Who.Breath = 1. + 1.8 * Ease(T, Under, Meet) * (1. - Ease(T, Talk + .8, Talk + 3.5));
    }

    // Nobody holds a camera or a lantern quite still.
    static double Wander(double T) { return .8 * sin(T * .9) + .5 * sin(T * 1.7); }
    // A place in front of the captain, to the right and up from the feet.
    static V Before(const Stance &Who, double Ahead, double Aside, double High) { return Who.Feet + FRotator(0., Who.Heading, 0.).RotateVector(V(Ahead, Aside, High)); }

    void PlayPlain(double T, double Held, bool Away, Shot &Out, Stance &Who)
    {
        Actor &Hero = Out.Hero;
        Lens &Cam = Out.Camera;
        Mood &Light = Out.Light;
        const double Sway = Wander(T);
        Hero.Stow = 1.;
        Hero.Gather = .15;
        Tread(T, Hero);
        const double Shock = Swell(T, Give, Give + .2, Give + .7, Give + 1.5), Quake = Swell(T, Give - .5, Give, Give + 1.1, Under);
        Hero.Gust = V(-1., .1, .45) * (30. + 420. * Swell(T, Give + .05, Give + .3, Give + .8, Give + 2.2) + 120. * Swell(T, Under - .3, Under + .3, Meet, Meet + 1.5));
        Light.SunYaw = 194.;
        Light.SunPitch = -13.;
        Light.Sun = 3.;
        Light.SunTint = FLinearColor(1.f, .60f, .56f);
        Light.Sky = .85;
        Light.Air = FLinearColor(.24f, .13f, .27f);
        Light.Veil = 1400.;
        Light.Density = .09;
        Light.Haze = .42;
        Light.Face = 1.1;
        Light.Rim = 3.4;
        Light.Fill = .8;
        Light.Bounce = .25;
        Light.RimTint = FLinearColor(1.f, .64f, .66f);
        Light.BounceTint = FLinearColor(.8f, .5f, .8f);
        Light.Bloom = .45;
        Light.Shadows = 3600.;
        Climb(T, Who);
        Who.Look = -4.;
        if (Away)
        {
            Out.Cut = 9;
            Hero = {};
            Hero.Feet = V(-20000., 0., 0.);
            const double On = 1. - exp(-Held / 40.);
            Cam.Eye = V(-760. + 300. * On, -300., 96. + .8 * sin(Held * .9));
            Cam.Target = V(2000., 300., 420.);
            Cam.View = 58.;
            Cam.Stop = 9.;
        }
        else if (T < Give - .1)
        {
            Out.Cut = 1;
            // Is it really gone? The hero looks around, until the ground speaks.
            Hero.Nod = -8. * Swell(T, .3, 1.4, 2.4, 2.9) + 14. * Ease(T, Give - .55, Give - .15);
            Hero.Look = 24. * sin(1.7 * T - 1.2) * (1. - Ease(T, Give - .6, Give - .2));
            Hero.Twist = .35 * Hero.Look;
            Hero.Spread = .35 * Ease(T, Give - .5, Give - .1);
            Tremble(Hero, T, .8 * Quake);
            Alive(Hero, T, .8 * (1. - Hero.Walk));
            const double S = Ease(T, -.5, Give + .6);
            Cam.Eye = FMath::Lerp(V(-428., -330., 58.), V(-318., -300., 66.), S) + V(0., 0., Sway * .5);
            Cam.Target = FMath::Lerp(V(552., 330., 236.), V(652., 330., 222.), S);
            Cam.View = 62.;
            Cam.Focus = 560.;
            Cam.Stop = 7.;
        }
        else if (T < Under)
        {
            Out.Cut = 2;
            Leap(T - Give, Hero);
            Alive(Hero, T, .5 * Ease(T, Give + 1.4, Give + 2.));
            // From the side, so that the leap crosses the picture, and then up,
            // to look down the stair with the hero.
            const double S = Ease(T, Give + .1, Give + .9), Rise2 = Ease(T, Give + 1.2, Under + .2);
            Cam.Eye = FMath::Lerp(FMath::Lerp(V(322., -640., 74.), V(262., -610., 80.), S), V(520., -560., 236.), Rise2);
            Cam.Target = FMath::Lerp(FMath::Lerp(V(224., 0., 112. + .5 * Fit.Taller), V(184., 0., 104. + .5 * Fit.Taller), S), V(212., 0., 80.), Rise2);
            Cam.View = 55.;
            Cam.Focus = (Cam.Eye - Hero.Feet - Up * 100.).Size();
            Cam.Stop = 5.;
            const double Jolt = 6. * exp(-FMath::Max(0., T - Give) * 1.7) * Ease(T, Give - .1, Give + .1);
            Cam.Eye += V(.5 * sin(T * 53.), sin(T * 61.), sin(T * 73.)) * Jolt;
        }
        else if (T < Meet)
        {
            // From inside the stair. The hero is a shape against the sky.
            Out.Cut = 3;
            // Bent over the edge, from one side to the other, to see who it is.
            const double Peer = Ease(T, Under + .5, Under + 1.5);
            Hero.Nod = 22.;
            Hero.Lean = 14. + 5. * Peer;
            Hero.Crouch = 9. + 6. * Peer;
            Hero.Sway.Y = -8. * sin(1.7 * (T - Under));
            Hero.Look = -14. * cos(1.6 * (T - Under));
            Hero.Twist = 8. - 14. * Peer;
            Hero.Spread = .28;
            Alive(Hero, T, .8);
            const double S = Ease(T, Under - .4, Meet + .3);
            Cam.Eye = FMath::Lerp(V(1016., 66., -300.), V(985., 58., -282.), S) + V(0., 0., Sway * .5);
            Cam.Target = V(90., 0., 160. + Fit.Taller);
            Cam.View = 56.;
            Cam.Focus = 760.;
            Cam.Stop = 5.;
            Light.Face = .4;
            Light.Fill = .3;
        }
        else if (T < Talk)
        {
            Out.Cut = 4;
            // Up again, as the light comes up.
            const double Tall = Ease(T, Meet + .2, Meet + 2.2);
            Hero.Nod = 15. - 13. * Tall;
            Hero.Lean = 15. * (1. - Tall) - 2. * Tall;
            Hero.Crouch = 10. * (1. - Tall);
            Hero.Twist = 11. * Swell(T, Meet + .8, Meet + 1.8, Meet + 2.6, Talk);
            Hero.Spread = .22 * (1. - Tall);
            Alive(Hero, T, 1.);
            // Whoever comes up into the light looks where that is, and then at who
            // stands there.
            const double There = Ease(T, Talk - 1.5, Talk - .5);
            Who.Look = -4. - 24. * Swell(T, Meet + 1.6, Meet + 2.1, Meet + 2.4, Talk - .9) + 13. * There;
            Who.Nod += (Level(V::Dist2D(Who.Feet, Hero.Feet)) - 8.) * There;
            Who.Twist += -8. * Swell(T, Meet + 1.6, Meet + 2.2, Meet + 2.5, Talk - .7);
            Alive(Who, T, .8 * (1. - Who.Walk));
            const double S = Ease(T, Meet - .4, Talk + .2);
            Cam.Eye = FMath::Lerp(V(-262., 190. + 10. * Fit.Broad, 262. + Fit.Taller), V(-240., 176. + 10. * Fit.Broad, 246. + Fit.Taller), S) + V(0., 0., Sway * .5);
            Cam.Target = FMath::Lerp(V(520., 6., -22.), V(300., 12., 140.), S);
            Cam.View = 52.;
            Cam.Focus = FMath::Lerp(560., 390., S);
            Cam.Stop = 4.;
        }
        else if (T < Drop)
        {
            Out.Cut = 5;
            Hero.Nod = 4.;
            const double Eye = Level(V::Dist2D(Who.Feet, Hero.Feet));
            Hero.Feet += V(-90., -110., 0.); // Out of the picture.
            const double S = Ease(T, Talk - .3, Drop + .3);
            const V Head = Who.Feet + V(-24., 0., 208.);
            const double In = Ease(T, Talk + 1.7, Drop + .2);
            Cam.Eye = FMath::Lerp(Head + V(-250., 112., -8.), Head + V(-166., 72., 2.), In) + V(0., 0., Sway * .4);
            Cam.Target = Head + FMath::Lerp(V(0., 8., -20.), V(0., 6., -1.), In) - V(0., 0., 1.5 * S);
            Cam.View = FMath::Lerp(48., 40., In);
            Cam.Stop = 3.4;
            Who.Nod = Eye - 5. + 15. * Swell(T, Talk + .5, Talk + 1.1, Talk + 1.8, Talk + 2.4) + 6. * Swell(T, 14.0, 14.25, 14.3, 14.6) + 5. * Swell(T, 15.3, 15.5, 15.6, 16.);
            Who.Look = 7. * sin((T - Talk) * .9) - 9. * Swell(T, 14.6, 15., 15.6, 16.1);
            Who.Tilt = 5. * sin((T - Talk) * .8);
            // It is said with the shoulders as well.
            Who.Lean = 7. * Swell(T, 13.7, 14.2, 15.8, 16.6) - 4. * Ease(T, 16.3, 17.);
            Who.Twist = 9. * Swell(T, Talk + .1, Talk + .9, 13.6, 14.4) - 8. * Swell(T, 14.6, 15.1, 15.9, 16.5);
            Alive(Who, T, .9);
            const double Speak = Ease(T, 13.4, 13.6) * (1. - Ease(T, 16.1, 16.3));
            Who.Jaw = Speak * FMath::Max(0., .42 * sin(T * 13.) + .30 * sin(T * 21. + 1.) + .1);
            Who.Eyes = .2;
        }
        Who.Left.At = Before(Who, 40. + 14. * Ease(T, Talk, Talk + .1), -44. - 16. * (T > Talk), 156. + Sway - .8 * Who.Crouch + .6 * Who.Lean) - V(0., Who.Sway.Y, 0.);
        // The free hand with the chart moves along with the words.
        const double Word = Swell(T, 14., 14.4, 14.7, 15.2) - .7 * Swell(T, 15.2, 15.6, 15.9, 16.5);
        Who.Right.On = Ease(T, Talk - .1, Talk + .7);
        Who.Right.At = Before(Who, 41. + 5. * Word + .7 * Who.Lean, 20. + 4. * Word, 171. + 7. * Word + .6 * Sway + .3 * Who.Lean) + V(0., Who.Sway.Y, 0.);
        Who.Right.Roll = -75.;
        Who.Right.Elbow = 20.;
        if (Away)
            Who.Feet = V(-20000., 0., 0.);
    }

    void PlayShaft(double T, Shot &Out, Stance &Who)
    {
        Actor &Hero = Out.Hero;
        Lens &Cam = Out.Camera;
        Mood &Light = Out.Light;
        const double Sway = Wander(T);
        double Shows = 0.; // The captain shows the way down.
        Hero.Stow = 1.;
        Hero.Gather = .15;
        Light.RimTint = FLinearColor(1.f, .64f, .66f);
        Light.Shadows = 3600.;
        Light.Sun = Light.Sky = Light.Fill = 0.;
        Light.Air = FLinearColor(.030f, .021f, .018f);
        Light.Veil = 700.;
        Light.Density = .09;
        Light.Haze = .8;
        Light.Bloom = .55;
        Light.Face = Light.Rim = Light.Bounce = 0.;
        Hero.Feet = Down + V(-139., -158., 0.);
        Hero.Heading = 6.;
        Hero.Walk = 0.;
        Hero.Steps = 60.;
        Hero.Nod = 13.;
        Hero.Lean = 4.;
        Hero.Gust = V(-1., 0., .5) * 60.; // Warm air comes up from below.
        HalfStep(Hero, T, Edge + .25, Edge + .95);
        Who.Feet = Down + V(-62., -28., 0.);
        Who.Heading = -4.;
        Who.Nod = 14.;
        // The arm throws, and the body goes with it.
        const double Throw = Swell(T, Drop + .1, Drop + .55, Drop + .8, Drop + 1.8);
        Who.Lean = 9. * Throw;
        Who.Twist = -14. * Throw;
        Who.Crouch = 5. * Throw;
        const double Fell = Fallen(T - Drop - .55);
        if (T < Edge)
        {
            Out.Cut = 6;
            // With the torch at first, and then it is too fast.
            const double Age = T - Drop, Depth = Fallen(FMath::Max(0., Age - .95)) * (1. - .30 * Ease(Age, 3.4, 7.8));
            const double A = 2.62 + .24 * Age;
            const V Center = Down + Axis + V(cos(A), sin(A), 0.) * FMath::Lerp(980., 560., Ease(Age, .2, 3.)) + Up * (250. - Depth);
            Cam.Eye = Center;
            const V Fire = Down + FMath::Lerp(V(0., 6., 186.), V(640., -30., 60.), 1. - exp(-2.2 * FMath::Max(0., Age - .55))) - Up * Fell;
            Cam.Target = Fire + V::VectorPlaneProject(Down + Axis - Fire, Up) * (.35 * Ease(Age, 1., 4.));
            Cam.View = FMath::Lerp(56., 66., Ease(Age, .4, 2.4));
            Cam.Focus = 1400.;
            Cam.Stop = 9.;
            Cam.Roll = 5. * sin(Age * .5);
        }
        else
        {
            Out.Cut = 7;
            const double S = 1. - exp(-(T - Edge) * .5);
            // Up and back, until the floors under the edge come into sight.
            Cam.Eye = Down + FMath::Lerp(V(-410., 80., 405.), V(-500., 125., 555.), S) + V(0., 0., Sway * .5);
            Cam.Target = Cam.Eye + FRotator(FMath::Lerp(-29., -38., S), FMath::Lerp(-9., -6., S), 0.).Vector() * 1000.;
            Cam.View = 58.;
            Cam.Focus = 760.;
            Cam.Stop = 7.;
            // The hero steps up and bends over the edge, then meets the eye of
            // the captain, who holds the light out and shows the way down.
            const double Over = Swell(T, Edge + .3, Edge + 1.1, Edge + 1.7, Edge + 2.5), Meets = Swell(T, Edge + 1.7, Edge + 2.4, Edge + 3.3, Edge + 4.);
            Shows = Swell(T, Edge + 2.9, Edge + 3.7, Edge + 6., Edge + 7.4);
            const double Eye = Level(V::Dist2D(Who.Feet, Hero.Feet));
            Hero.Nod = 9. + 14. * Over - (8. + Eye) * Meets + 9. * Shows;
            Hero.Lean = 3. + 13. * Over + 5. * Shows;
            Hero.Crouch = 8. * Over + 2. * Shows;
            Hero.Spread = .30 * Over;
            Hero.Look = 40. * Meets + 12. * Shows;
            Hero.Twist = -6. * Over + 13. * Meets + 5. * Shows;
            Who.Look = -40. * Swell(T, Edge + 1.1, Edge + 1.8, Edge + 3., Edge + 3.7) + 6. * Shows;
            Who.Nod = 14. - (14. - Eye) * Swell(T, Edge + 1., Edge + 1.7, Edge + 3., Edge + 3.7) + 7. * Swell(T, Edge + 2.2, Edge + 2.45, Edge + 2.5, Edge + 2.8);
            Who.Twist = -13. * Swell(T, Edge + 1.1, Edge + 1.9, Edge + 2.8, Edge + 3.5) + 10. * Shows;
            Who.Lean = 5. + 6. * Shows;
            Light.Rim = .7;
            // Cold air fills the shaft, darker with every floor. Only the
            // lanterns lead the eye down.
            Light.Air = FLinearColor(.015f, .034f, .056f);
            Light.Veil = 700.;
            Light.Density = .24;
            Light.Haze = .85;
        }
        Alive(Hero, T, .9);
        Alive(Who, T + 4., .9);
        Who.Left.At = Before(Who, 40., -44., 156. + Sway - .8 * Who.Crouch) - V(0., Who.Sway.Y, 0.);
        Who.Right.On = FMath::Max(Shows, Swell(T, Drop - 1., Drop - .5, Drop + .7, Drop + 1.8));
        Who.Right.At = Shows > 0. ? Before(Who, 66., 46., 104. + 2. * Sway) : Before(Who, 62., 34., 168.);
        Who.Right.Roll = -60.;
    }

    void Play(double T, Shot &Out) override
    {
        const bool Away = T < 0., Below = T >= Drop; // The picture is of the shaft.
        const double Held = -T;
        T = FMath::Max(T, 0.);
        const double Flicker = 1. + .07 * sin(T * 11.) + .05 * sin(T * 17.3) + .04 * sin(T * 29.), Unroll = Ease(T, Talk + .5, Talk + 1.6);
        Stance Who;
        Who.Clock = T;
        Who.Left.On = 1.;
        Who.Left.Roll = 80.;
        if (Below)
            PlayShaft(T, Out, Who);
        else
            PlayPlain(T, Held, Away, Out, Who);
        Who.Wind = .25 + .8 * Swell(T, Under, Under + .5, Meet, Meet + 1.) + .15 * sin(T * .7);
        Captain.Pose(Who);
        const V Hold = Captain.Grip(false);
        const double Swing = 5. * sin(T * 2.7) * (1. + Who.Walk);
        const FQuat Hang = FRotator(Swing * .6, Who.Heading, Swing).Quaternion();
        for (auto *Part : Lantern2)
            Part->SetRelativeTransform(FTransform(Hang, District + Hold));
        const V Burning = Hold + Hang.RotateVector(V(0., 0., -LanternDrop));
        // Out of the shadow of the hand and the bars that hold it.
        Lamp->SetRelativeLocation(District + Burning + Up * 2. + FRotator(0., Who.Heading, 0.).Vector() * 15.);
        Lamp->SetIntensity((Below ? 22000. : FMath::Lerp(17000., 7500., Ease(T, Talk - .3, Talk + .1))) * Flicker * (T > Under - .5 && !Away));
        // Light runs ahead of whoever is coming.
        Rising->SetRelativeLocation(District + Burning + V(-60., 0., 40.));
        Rising->SetIntensity(!Below && T > Under - .5 && !Away ? 9000. * (1. - Ease(T, Meet + 1., Talk)) * Flicker : 0.);

        const bool Charted = T > Talk - .2 && !Below;
        const V Paper = Captain.Grip(true);
        for (auto *Part : {Sheet, Rolled})
            Part->SetVisibility(Charted);
        const FQuat Flat = FRotator(4. * sin(T * 1.3), Who.Heading + 180. + 14., 2. * sin(T * 1.7)).Quaternion();
        Rolled->SetRelativeTransform(FTransform(Flat, District + Paper));
        Sheet->SetRelativeTransform(FTransform(Flat, District + Paper, V(1., 1., FMath::Max(.04, Unroll + .05 * sin((T - Talk) * 9.) * Swell(T, Talk + .8, Talk + 1.4, Talk + 1.5, Talk + 2.6)))));

        // The torch.
        const double Loose = T - Drop - .55;
        V Fire = Loose < 0. ? Captain.Grip(true) + V(0., 0., 26.) : Down + FMath::Lerp(V(0., 6., 186.), V(640., -30., 60.), 1. - exp(-2.2 * FMath::Max(0., Loose))) - Up * Fallen(Loose);
        const FQuat Tumble = Loose < 0. ? FRotator(18., 0., 0.).Quaternion() : FRotator(18. - 250. * Loose, 40. * Loose, 90. * Loose).Quaternion();
        Torch->SetVisibility(Below && T < Edge + 1.);
        Torch->SetRelativeTransform(FTransform(Tumble, District + Fire));
        const double Alight = Below ? 1. - Ease(T, Edge + .3, Edge + 1.7) : 0.;
        TorchLamp->SetRelativeLocation(District + Fire + Up * 12.);
        TorchLamp->SetIntensity(5.2e5 * Alight * Flicker * Ease(T, Drop + .65, Drop + 1.7) + 9000. * Alight);

        for (auto &Piece : Lids)
        {
            const double Fall = FMath::Max(0., T - Piece->Start), Loose2 = Ease(T, Piece->Start - .5, Piece->Start);
            const V Spin = Piece->Spin * Fall * 1.7;
            V P = Piece->Home - Up * (4. * Loose2 + 490. * Fall * Fall) + V(120. * Fall * Fall, 0., .8 * Loose2 * sin(T * 67. + Piece->Spin.X));
            Piece->Part->SetRelativeTransform(FTransform(FRotator(Spin.Y, Spin.Z, Spin.X), District + P));
            Piece->Part->SetVisibility(Fall < 1.);
        }
        Effects(T, Out, Fire, Burning, Alight, Flicker, Below, Away);
        for (auto *Part : Outdoors)
            Part->SetVisibility(!Below);
        for (auto *Part : Shafted)
            Part->SetVisibility(Below);
        for (int K = 0; K < Hung2; ++K)
            HungLamp[K]->SetIntensity(Below ? (K == 1 ? .4e5 : 1.5e5) * (1. + .06 * sin(T * 9. + K * 2.)) : 0.);
        LedgeLamp->SetIntensity(Below ? 5200. * (1. + .05 * sin(T * 8.3)) : 0.);
        FlameSkin->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
        Out.Dark = Away ? 0. : FMath::Max(1. - Ease(T, 0., 1.3), Swell(T, Drop - .32, Drop - .02, Drop + .02, Drop + .4));
    }

    void Effects(double T, const Shot &Out, V Fire, V Burning, double Alight, double Flicker, bool Below, bool Away)
    {
        Mesh M(false), D(false), F(false);
        const V Eye = Out.Camera.Eye, Sight = (Out.Camera.Target - Eye).GetSafeNormal(), Wide = (Up ^ Sight).GetSafeNormal(1.e-6, V(0., 1., 0.)), Tall = Sight ^ Wide;
        auto Mote = [&](V P, double Size, FLinearColor Tint, double Glow) {
            const double Off = (P - Eye) | Sight;
            if (Glow < .01 || Off < 30.)
                return;
            Finish Dye(0xffffff, 1., 0., float(Glow * FMath::SmoothStep(30., 90., Off)));
            Dye.Color = Tint;
            M.Glow(P, Wide * Size, Tall * Size, Dye);
        };
        auto Puff = [&](V P, double Size, FLinearColor Tint, double Body, double Key, double Turn) {
            Body *= FMath::SmoothStep(.35 * Size, 1.5 * Size, (P - Eye) | Sight);
            if (Body > .006)
                D.Puff(P, (Wide * cos(Turn) + Tall * sin(Turn)) * Size, (Tall * cos(Turn) - Wide * sin(Turn)) * Size, Tint, Body, Key);
        };
        const FLinearColor Warm(1.f, .5f, .16f), Violet(.72f, .45f, 1.f), Dust(.34f, .24f, .30f);
        FRandomStream Pick(66);
        if (T > Under - .5 && !Away)
        {
            F.Puff(Burning + Up * 2., Wide * 5.4, Up * 9.5, FLinearColor::White, 1., .37);
            Mote(Burning, 46., Warm, .34 * Flicker);
        }
        if (Alight > 0. && Below)
        {
            const V Way = T > Drop + .55 ? Up : V(0., 0., 1.);
            const double Fast = FMath::Clamp((T - Drop - .55) / 2., 0., 1.);
            for (int K = 0; K < 3; ++K)
                F.Puff(Fire + Way * (20. + 16. * K * (1. + Fast)), Wide * (13. - 2. * K), Up * ((24. + 40. * Fast)), FLinearColor::White, Alight, 1. + K * .7);
            const double Free = .25 + .75 * Ease(T, Drop + .5, Drop + 1.3);
            Mote(Fire + Up * 16., 120., Warm, .7 * Free * Alight * Flicker);
            Mote(Fire + Up * 16., 480., Warm, .13 * Free * Alight * Flicker);
            // Sparks hang in the air after it has passed.
            for (int I = 0; I < 170; ++I)
            {
                const double Born = Drop + .5 + 6.6 * Pick.FRand(), Life = Pick.FRandRange(.7, 1.9), Age = T - Born, A = Pick.FRand() * Tau;
                const V Side(cos(A) * 46. * Age, sin(A) * 46. * Age, 0.);
                if (Age > 0. && Age < Life)
                    Mote(Down + V(640., -30., 76. - Fallen(Born - Drop - .55) - 190. * Age) + Side, Pick.FRandRange(.8, 2.1), Warm, 5. * (1. - Age / Life));
            }
        }
        // What is left of the last boss goes up into the sky.
        if (!Below)
            for (int I = 0; I < 120; ++I)
            {
                const double Life = Pick.FRandRange(3., 6.), Age = FMath::Fmod(T + Pick.FRand() * 9., Life), A = Pick.FRand() * Tau, R = 330. * FMath::Sqrt(Pick.FRand());
                const V P(620. + cos(A + .3 * Age) * R, 90. + sin(A + .3 * Age) * R, 6. + (60. + 50. * Pick.FRand()) * Age);
                Mote(P, Pick.FRandRange(.8, 2.4), I % 3 ? Violet : FLinearColor(1.f, .7f, .8f), 2.4 * sin(UE_DOUBLE_PI * Age / Life) * (1. - .75 * Ease(T, Give, Give + 1.6)));
            }
        // Old air and dust burst out of the stair, and then a slow breath.
        for (int I = 0; I < 60 && !Below && !Away; ++I)
        {
            const double Start = Give + Pick.FRandRange(0., .9), Life = Pick.FRandRange(1.6, 4.2), Age = T - Start, U = Age / Life, A = Pick.FRand() * Tau, Key = Pick.FRand();
            const V Home(Pick.FRandRange(Mouth, Roof), Pick.FRandRange(-HalfWide, HalfWide), -20.);
            if (U <= 0. || U >= 1.)
                continue;
            const V P = Home + V(cos(A) * 90. * Age, sin(A) * 90. * Age, 170. * (1. - exp(-Age * 1.4)) * (.4 + Key));
            // It must not hide the leap.
            Puff(P, 30. + 110. * FMath::Sqrt(U), Dust * 1.5f, (Out.Cut == 2 ? .20 * FMath::SmoothStep(300., 620., P.X) : .20) * FMath::SmoothStep(0., .1, U) * FMath::Square(1. - U), Key * 9., A + U * (Key - .5));
        }
        if (Out.Cut == 2)
            for (int I = 0; I < 78; ++I)
            {
                // Feet that land throw up dust, low over the ground.
                const int Which = I % 6;
                const double Age = T - Give - Lands[Which], Hard = Which < 2 ? 1. : Which < 4 ? .6 : .22, Life = Pick.FRandRange(.5, 1.3), U = Age / Life, A = Pick.FRand() * Tau, Fast = Pick.FRandRange(40., 210.) * Hard, Key = Pick.FRand();
                static constexpr double Spots[][2] = {{58., 24.}, {136., -26.}, {-2., 30.}, {98., -24.}, {140., -20.}, {70., 22.}};
                if (U <= 0. || U >= 1.)
                    continue;
                const V P = V(Spots[Which][0], Spots[Which][1], 3.) + V(cos(A), sin(A), .18 + .25 * Key) * (Fast * .4 * (1. - exp(-Age * 5.)));
                Puff(P, 9. + 30. * Hard * FMath::Sqrt(U), Dust * 1.2f, .26 * Hard * FMath::SmoothStep(0., .06, U) * FMath::Square(1. - U), Key * 9., A + U);
            }
        for (int I = 0; I < 120; ++I)
        {
            // Dust in the light of the lantern.
            const V Middle = Below ? Down + V(-40., 0., 170.) : V(420., 0., 40.);
            const V P = Middle + V(Pick.FRandRange(-330., 330.), Pick.FRandRange(-190., 190.), Pick.FRandRange(-190., 170.));
            const double A = Pick.FRand() * Tau, Near = exp(-(P - Burning).Size() / 190.);
            Mote(P + V(16. * sin(.5 * T + A), 13. * cos(.4 * T + A), 11. * sin(.7 * T + A)), Pick.FRandRange(.6, 1.5), Warm, 2.2 * Near * (T > Under && !Away));
        }
        if (Below)
            for (int I = 0; I < 34; ++I)
            {
                const double A = Pick.FRand() * Tau, R = Pick.FRandRange(200., 1000.), Z = -Pick.FRandRange(300., Floor * 14.);
                const V P = Down + Axis + V(cos(A + .03 * T) * R, sin(A + .03 * T) * R, Z);
                const double Lit = Alight * exp(-(P - Fire).Size() / 900.);
                Puff(P, Pick.FRandRange(260., 620.), (T < Edge ? FLinearColor(.018f, .013f, .012f) : FLinearColor(.004f, .010f, .018f)) + Warm * float(.30 * Lit), .16, Pick.FRand() * 9., A);
            }
        if (Below)
            for (int K = 0; K < Hung2; ++K)
            {
                // The air glows around every lantern that is still burning.
                const V P = HungLamp[K]->GetRelativeLocation() - District;
                const double Deeper = 2. - .7 * HungAt[K][1]; // It has more air to shine through.
                Mote(P, 90., Warm, .5 * Deeper);
                Mote(P, 380., Warm, .10 * Deeper);
            }
        F.Apply(Flames, Flames->GetMaterial(0));
        M.Apply(Motes, Motes->GetMaterial(0));
        D.Apply(Billows, Billows->GetMaterial(0));
    }
};
} // namespace

namespace
{
void Found::Draft()
{
    const TFunction<void()> Work[] = {[this] { BuildPlain(); }, [this] { BuildStair(); }, [this] { BuildRing(0); }, [this] { BuildRing(1); }, [this] { BuildRing(2); }, [this] { BuildRing(3); },
                                      [this] {
                                          BuildLanding();
                                          BuildThings();
                                      },
                                      [this] {
                                          DeepCues Cue{{}, {}, Give, Under, Meet, Talk, Drop, Edge};
                                          Actor Was, Now;
                                          Stance Before, Then;
                                          for (double T = 0.; T < Talk; T += .005)
                                          {
                                              Tread(T, Now);
                                              Climb(T, Then);
                                              if (T > 0. && Now.Walk > .05 && FMath::FloorToInt(Now.Steps * 2.) != FMath::FloorToInt(Was.Steps * 2.))
                                                  Cue.Steps.Add(T);
                                              if (T > Under && Then.Walk > .02 && FMath::FloorToInt(Then.Steps * 2.) > FMath::FloorToInt(Before.Steps * 2.))
                                                  Cue.Climb.Add(T);
                                              Was = Now;
                                              Before = Then;
                                          }
                                          for (const double At : Lands)
                                              Cue.Steps.Add(Give + At);
                                          DeepScore(Sound, Rest + 3.2, Cue);
                                      }};
    ParallelFor(UE_ARRAY_COUNT(Work), [&](int I) { Work[I](); }, EParallelForFlags::Unbalanced);
    Around = Plain.Tiles(9000.);
}
} // namespace

static const Billing DeepBilling(TEXT("Deep"), TEXT("The Deep is found"), TEXT("The ground sounds hollow here."),
                                 []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<Found, ESPMode::ThreadSafe>(); });
} // namespace Cinema

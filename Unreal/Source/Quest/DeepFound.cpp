#include "Depths.h"
#include "Async/ParallelFor.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Expanse.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "QuestTerrainArt.h"
#include "Taproot.h"

// The Deep is found. The last boss of the Expanse is gone, and nothing is left
// but the hero and the sky. Then the ground gives way over a stair, and
// somebody comes up it: the captain of the hired hands, with maps of what is
// below. A torch dropped into the shaft shows how far down it goes.
namespace Cinema
{
namespace
{
using Meadow::Grain;
using Meadow::Terra::Blend;
using V2D = FVector2D;
constexpr double Tau = UE_DOUBLE_PI * 2.;
const V Up(0., 0., 1.);
constexpr double Give = 3.3, Under = 6.1, Meet = 8.7, Talk = 12.4, Drop = 17.3, Edge = 24.3, Rest = 29.1;

// The stair goes down along +X, under the plain.
constexpr double Mouth = 250., Roof = 950., HalfWide = 178., Run = 34., Rise = 19.;
constexpr int Steps = 46;
double StairAt(double X) { return -Rise / Run * FMath::Max(0., X - Mouth); }

// The shaft of the Deep, far from the plain. The pieces are those that the hoist
// passes in play, once more turned around to close it, with one ledge at the top.
const V Down(0., -20000., 0.);
constexpr int Storeys = 13;
constexpr double Halfway = -70.; // Where the two halves meet.
FTransform Storey(int I, bool Behind)
{
    // Every other one is a mirror image, so that nobody sees the same rock twice.
    return FTransform(FRotator(0., Behind ? 180. : 0., 0.), Down + V(Behind ? 2. * Halfway : 0., 0., -Taproot::Step * I), V(1., (I + Behind) % 2 ? -1. : 1., 1.));
}
// The two lanterns of a storey, as CHIMNEY in Tools/deepset/works.py has them.
const V Wicks[] = {V(40., -318., 236.), V(40., 322., 616.)};
double Fallen(double Age)
{
    // Air holds the torch back after the first floors.
    constexpr double Fast = 1500., Pull = 620.;
    return Age <= 0. ? 0. : Fast * Fast / Pull * FMath::Loge(cosh(Pull * Age / Fast));
}
constexpr double Free = Drop + .55; // The torch leaves the hand.
V Falling(double T) { return Down + FMath::Lerp(V(-2., 6., 186.), V(150., -96., 60.), 1. - exp(-2.2 * FMath::Max(0., T - Free))) - Up * Fallen(T - Free); }
// The moments of the leap at which a boot comes down, and where.
constexpr double Lands[] = {.58, .64, 1.04, 1.30, 2.12, 2.72};

struct Found final : Film
{
    Measure Fit{Meadow::Outfit().Body}; // Of the hero.
    const Meadow::Physique *Build = &Meadow::Build(Meadow::Outfit().Body);
    void Cast(const Role &Who) override
    {
        Fit = Measure(Who.Now.Body);
        Build = &Meadow::Build(Who.Now.Body);
    }
    Script Lines{{{TEXT("Give"), Give}, {TEXT("Under"), Under}, {TEXT("Meet"), Meet}, {TEXT("Talk"), Talk}, {TEXT("Drop"), Drop}, {TEXT("Edge"), Edge}, {TEXT("Rest"), Rest}}};
    Trek Trail;

    Mesh Plain{false}, Dome{false}, Far{false}, Gems{false}, Stones{false}, Stair{false}, Rock{false};
    Mesh Landing{false}, LampIron{false}, LampGlass{false}, Stick{false}, Chart{false}, Roll{false};
    struct Slab
    {
        Mesh Shape{false};
        V Home, Spin;
        double Start;
        UProceduralMeshComponent *Part = nullptr;
    };
    // Only one of the two places is there at a time.
    TArray<UMeshComponent *> Outdoors, Shafted;
    TArray<TUniquePtr<Slab>> Lids;
    UProceduralMeshComponent *Lantern2[2] = {}, *Torch = nullptr, *Sheet = nullptr, *Rolled = nullptr, *Flames = nullptr, *Motes = nullptr, *Billows = nullptr;
    UMaterialInstanceDynamic *FlameSkin = nullptr;
    static constexpr int Lit = 12;
    UPointLightComponent *Lamp = nullptr, *TorchLamp = nullptr, *Hung[Lit] = {}, *Rising = nullptr;
    UPoseableMeshComponent *Body = nullptr;
    Player Captain;

    const TCHAR *Sequence() const override { return TEXT("/Game/Scenes/S_DeepFound.S_DeepFound"); }
    bool Cue(const TMap<FName, double> &Written, const Trek &Walked) override
    {
        Trail = Walked;
        if (!Lines.Read(Written))
            return false;
        Said[0] = {Lines.Now(.8), Lines.Now(3.1), TEXT("There is nothing here but you and the infinite.")};
        Said[1] = {Lines.Now(6.6), Lines.Now(8.6), TEXT("Something is coming up.")};
        Said[2] = {Lines.Now(13.2), Lines.Now(16.9), TEXT("The Deep goes further than you know.")};
        return true;
    }
    double Length() const override { return Lines.Now(Rest); }
    const TCHAR *Title() const override { return TEXT("THE DEEP"); }
    double TitleAt() const override { return Lines.Now(Edge + 1.3); }
    Caption Said[3] = {};
    TConstArrayView<Caption> Captions() const override { return Said; }

    void BuildPlain()
    {
        // Black glass from edge to edge, with the sky in it. Fine cracks run
        // through it near the place that is about to give way.
        const Finish Glass = Finish(Grain::Rock, 0x3a2b45, .46f), Dust = Finish(Grain::Rock, 0x7b5a6c, .78f);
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
            Rubble(Stones, P, V(1., 1.2, .7) * Pick.FRandRange(2., 11.), Dust, 700 + I, 5);
        }
        ExpanseSky(Dome, Far, 14., 1.35, 6105);
    }

    void BuildStair()
    {
        const Finish Lime = Finish(Grain::Stone, 0x9b907f, .9f), Old = Finish(Grain::Stone, 0x625a50, .93f);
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
        Raw.Pale = Finish(Grain::Rock, 0x4d3f4a, .93f);
        Raw.Dark = Finish(Grain::Rock, 0x231c26, .95f);
        Cliff(Rock, 60, 26, [](double U, double W) { return V(Roof + 8., FMath::Lerp(-HalfWide - 40., HalfWide + 40., U), FMath::Lerp(-6., StairAt(Roof) + 300., W)); }, Raw, V(0., 0., -100.));
        Cliff(Rock, 60, 20, [](double U, double W) { return V(Mouth - 6., FMath::Lerp(-HalfWide - 40., HalfWide + 40., U), FMath::Lerp(-4., -40., W)); }, Raw, V(900., 0., 0.));
        // Its broken edge leaves a gap under the plain, with the sky in it.
        Rock.Quad(V(Mouth - 70., -HalfWide - 60., -11.), V(Mouth + 3., -HalfWide - 60., -11.), V(Mouth + 3., HalfWide + 60., -11.), V(Mouth - 70., HalfWide + 60., -11.), Raw.Dark, Up);
        Cliff(Rock, 30, 30, [End](double U, double W) { return V(End + 40., FMath::Lerp(-240., 240., U), StairAt(End) + FMath::Lerp(-60., 360., W)); }, Raw, V(0., 0., StairAt(End)));
        for (int I = 0; I < 46; ++I)
        {
            const double X = Pick.FRandRange(Mouth + 40., Mouth + 900.);
            Rubble(Rock, V(X, (Pick.FRand() < .5 ? -1. : 1.) * Pick.FRandRange(96., 165.), StairAt(X) + 1.), V(1., 1.2, .8) * Pick.FRandRange(4., 17.), Finish(Grain::Rock, 0x3d2f3b, .8f), 1200 + I, 6);
        }
    }

    // A ledge of old flags at the top of the shaft, with raw rock under it.
    void BuildLanding()
    {
        const Finish Lime = Finish(Grain::Stone, 0x857868, .9f), Old = Finish(Grain::Stone, 0x5b554f, .93f), Raw = Finish(Grain::Rock, 0x4a4752, .94f);
        FRandomStream Pick(6300);
        int Seed = 20000;
        for (int I = 0; I < 7; ++I)
            for (int J = -4; J <= 4; ++J)
            {
                const double X = -52. - 104. * I, Y = J * 104. + (I % 2 ? 26. : -26.), Cut = I ? 0. : 5. + 21. * FMath::Abs(sin(J * 2.1 + .9));
                Ashlar(Landing, V(X - Cut, Y, -15. - 1.5 * Pick.FRand()), V(51. - Cut, 0., 0.), V(0., 51.4, 0.), V(0., 0., 15.), Blend(Lime, Old, .2 + .6 * Pick.FRand()), ++Seed, 7);
            }
        for (int I = 0; I < 40; ++I)
            Rubble(Landing, V(Pick.FRandRange(-620., -36.), Pick.FRandRange(-410., 410.), -95. - 30. * Pick.FRand()), V(1.2, 1.3, .8) * Pick.FRandRange(58., 96.), Raw.Shade(Pick.FRandRange(.7f, 1.f)), 3100 + I, 8);
        for (int I = 0; I < 34; ++I)
        {
            // What has come down lies along the walls, not under anybody's feet.
            const double Side = Pick.FRand() < .5 ? -1. : 1.;
            Rubble(Landing, V(Pick.FRandRange(-560., -40.), Side * Pick.FRandRange(235., 370.), 2.), V(1., 1.2, .7) * Pick.FRandRange(3., 21.), Old, 3000 + I, 6);
        }
    }

    void BuildThings()
    {
        Lantern(LampIron, LampGlass);
        const Finish Wood(Grain::Wood, 0x4b321f), Rag(Grain::Canvas, 0x231713);
        Stick.Stem(V(0., 0., -46.), V(0., 0., 12.), 2.1, 2.7, Wood, 12);
        Stick.Oval(V(0., 0., 16.), V(5.2, 5.2, 9.), Rag, 14, true);
        // A long map that hangs from its roll. It shows the stair at the top,
        // and floor under floor, and goes on past its lower edge.
        const Finish Paper(Grain::Linen, 0xcdb183), Ink(0x3a2417, .92, 0., 0.);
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

    void RaisePlain(Set &Stage)
    {
        using EPaint = Set::EPaint;
        const auto Here = FTransform::Identity;
        // The plain is level, so only what stands on it casts a shadow.
        for (Mesh *M : {&Stones, &Stair, &Rock, &Gems})
            Outdoors.Add(Stage.Put(*M, EPaint::Solid, true, Here));
        for (Mesh *M : {&Plain, &Dome, &Far})
            Outdoors.Add(Stage.Put(*M, EPaint::Solid, false, Here));
        for (auto &Piece : Lids)
            Piece->Part = Stage.Put(Piece->Shape, EPaint::Solid, true, FTransform(Piece->Home));
    }

    void RaiseShaft(Set &Stage)
    {
        for (int I = -2; I < Storeys; ++I)
        {
            for (bool Behind : {false, true})
                Shafted.Add(Stage.Carving(TEXT("DeepChimney"), Storey(I, Behind)));
            Shafted.Add(Stage.Carving(TEXT("DeepRoot"), FTransform(Down - Up * (Taproot::Step * I))));
        }
        Shafted.Add(Stage.Put(Landing, Set::EPaint::Solid, true, FTransform(Down)));
        // One light for each storey on either side. Farther down only the flames show.
        for (int K = 0; K < Lit; ++K)
            Hung[K] = Stage.Lamp(Wick(K / 2, K % 2, (K / 2 + K) % 2), 820., FLinearColor(1.f, .47f, .15f), false);
    }
    static V Wick(int I, bool Behind, int Which) { return Storey(I, Behind).TransformPosition(Wicks[Which]); }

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
        Body = Stage.Creature(Bestiary::Form{TEXT("Captain")});
        Captain.Cast(Body);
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

    // How far out the arms are for balance, for the first body.
    static double Spread(double T)
    {
        const double Age = T - Give;
        if (T < Give - .1)
            return .35 * Ease(T, Give - .5, Give - .1);
        if (T < Under)
            return Track(Age, {{-.1, .25}, {.12, .5}, {.30, 1.}, {.62, .9}, {.80, .55}, {1.02, 1.}, {1.35, .7}, {1.9, .35}, {2.8, .28}});
        return T < Meet ? .28 : T < Talk ? .22 * (1. - Ease(T, Meet + .2, Meet + 2.2)) : T < Edge ? 0. : .30 * Swell(T, Edge + .3, Edge + 1.1, Edge + 1.7, Edge + 2.5);
    }
    // Both hands of the hero are empty and keep the balance.
    void Arms(double T, Actor &H) const
    {
        const double Out = Spread(T), Age = T - Give;
        const V Hips(-H.Sway.Y, H.Sway.X - 4., H.Sway.Z);
        const auto Place = [&](const V &At, bool Right) { return H.Feet + H.Facing().RotateVector(Hips + Build->Hand(At, Right)); };
        H.Stow = 1.;
        H.Give = H.Reach = Ease(Out, 0., .3);
        // Not both alike.
        H.Hilt = Place(FMath::Lerp(V(-36., 8., 98.), V(-72., 6. + 9. * sin(T * 5.1), 132. + 10. * sin(T * 4.3)), Out), true);
        H.Steel = H.Facing() * FRotator(0., 0., 20. * Out).Quaternion();
        H.Palm = Place(FMath::Lerp(V(36., 8., 98.), V(74., 10. + 9. * sin(T * 4.7 + 2.), 128. + 10. * sin(T * 5.3 + 1.)), Out), false);
        H.Left.Open = H.Right.Open = .7 * Out;
        H.Left.Spread = H.Right.Spread = .8 * Out;
        if (T >= Give - .1 && T < Under)
        {
            // The left one is flung up, comes down behind to catch the fall and
            // swings to the front again.
            const double Flung = Track(Age, {{.06, 0.}, {.26, 1.}, {1.12, 1.}, {1.6, 0.}});
            const V Fling(28. + Track(Age, {{.06, 22.}, {.34, 34.}, {.78, 46.}, {1.12, 50.}}), Track(Age, {{.06, 30.}, {.34, 54.}, {.56, 26.}, {.78, -30.}, {1.12, 42.}}), Track(Age, {{.06, 108.}, {.34, 186.}, {.56, 150.}, {.78, 96.}, {1.12, 134.}}));
            H.Palm = FMath::Lerp(H.Palm, Place(Fling, false), Flung);
            H.Reach = FMath::Max(H.Reach, Flung);
        }
    }

    // Nobody holds a lantern quite still.
    static double Wander(double T) { return .8 * sin(T * .9) + .5 * sin(T * 1.7); }
    // A place in front of the captain, to the right and up from the feet.
    static V Before(const Actor &Who, double Ahead, double Aside, double High) { return Who.Feet + FRotator(0., Who.Heading, 0.).RotateVector(V(Ahead, Aside, High)); }
    // The lantern is in the left hand. The right one has the map, then the torch,
    // and shows the way down.
    static void Holds(double T, const Actor &Who, Player::Hand &Left, Player::Hand &Right)
    {
        const double Sway = Wander(T);
        const V Weight = FRotator(0., Who.Heading, 0.).RotateVector(V(0., Who.Sway.Y, 0.));
        Left = {1., Before(Who, 40. + 14. * (T >= Talk && T < Drop), -44. - 16. * (T >= Talk && T < Drop), 156. + Sway + .8 * Who.Sway.Z + .6 * Who.Lean) + Weight, 80.};
        if (T < Drop)
        {
            // The map moves along with the words.
            const double Word = Swell(T, 14., 14.4, 14.7, 15.2) - .7 * Swell(T, 15.2, 15.6, 15.9, 16.5);
            Right = {Ease(T, Talk - .1, Talk + .7), Before(Who, 41. + 5. * Word + .7 * Who.Lean, 20. + 4. * Word, 171. + 7. * Word + .6 * Sway + .3 * Who.Lean) + Weight, -75., 0., 20.};
            return;
        }
        const double Shows = Swell(T, Edge + 2.9, Edge + 3.7, Edge + 6., Edge + 7.4);
        Right = {FMath::Max(Shows, Swell(T, Drop - 1., Drop - .5, Drop + .7, Drop + 1.8)), T >= Edge ? Before(Who, 66., 46., 104. + 2. * Sway) : Before(Who, 62., 34., 168.), -60.};
    }

    void Dress(double Now, Shot &Out) override
    {
        const bool Away = Now < 0.;
        const double T = Away ? 0. : Lines.Story(Now);
        const bool Below = T >= Drop; // The picture is of the shaft.
        const double Flicker = 1. + .07 * sin(T * 11.) + .05 * sin(T * 17.3) + .04 * sin(T * 29.), Unroll = Ease(T, Talk + .5, Talk + 1.6);
        Out.Sky = Below;
        Arms(T, Out.Hero);
        const Actor &Who = Out.Guest;
        const bool Here = !Away && T > Under - .5;
        Player::Hand Left, Right;
        Holds(T, Who, Left, Right);
        Captain.Pose(Who, Left, Right, .25 + .8 * Swell(T, Under, Under + .5, Meet, Meet + 1.) + .15 * sin(T * .7), T);
        if (Body)
            Body->SetVisibility(Here);
        const V Hold = Captain.Grip(false);
        const double Swing = 5. * sin(T * 2.7) * (1. + Who.Walk);
        const FQuat Hang = FRotator(Swing * .6, Who.Heading, Swing).Quaternion();
        for (auto *Part : Lantern2)
        {
            Part->SetRelativeTransform(FTransform(Hang, District + Hold));
            Part->SetVisibility(Here);
        }
        const V Burning = Hold + Hang.RotateVector(V(0., 0., -LanternDrop));
        // Out of the shadow of the hand and the bars that hold it.
        Lamp->SetRelativeLocation(District + Burning + Up * 2. + FRotator(0., Who.Heading, 0.).Vector() * 15.);
        Lamp->SetIntensity((Below ? 9500. : FMath::Lerp(9500., 6500., Ease(T, Talk - .3, Talk + .1))) * Flicker * Here);
        // Light runs ahead of whoever is coming.
        Rising->SetRelativeLocation(District + Burning + V(-60., 0., 40.));
        Rising->SetIntensity(!Below && Here ? 9000. * (1. - Ease(T, Meet + 1., Talk)) * Flicker : 0.);

        const bool Charted = T > Talk - .2 && !Below;
        const V Paper = Captain.Grip(true);
        for (auto *Part : {Sheet, Rolled})
            Part->SetVisibility(Charted);
        const FQuat Flat = FRotator(4. * sin(T * 1.3), Who.Heading + 180. + 14., 2. * sin(T * 1.7)).Quaternion();
        Rolled->SetRelativeTransform(FTransform(Flat, District + Paper));
        Sheet->SetRelativeTransform(FTransform(Flat, District + Paper, V(1., 1., FMath::Max(.04, Unroll + .05 * sin((T - Talk) * 9.) * Swell(T, Talk + .8, Talk + 1.4, Talk + 1.5, Talk + 2.6)))));

        // The torch.
        const double Loose = T - Free;
        const V Fire = Loose < 0. ? Paper + V(0., 0., 26.) : Falling(T);
        const FQuat Tumble = Loose < 0. ? FRotator(18., 0., 0.).Quaternion() : FRotator(18. - 250. * Loose, 40. * Loose, 90. * Loose).Quaternion();
        Torch->SetVisibility(Below && T < Edge + 1.);
        Torch->SetRelativeTransform(FTransform(Tumble, District + Fire));
        const double Alight = Below ? 1. - Ease(T, Edge + .3, Edge + 1.7) : 0.;
        TorchLamp->SetRelativeLocation(District + Fire + Up * 12.);
        TorchLamp->SetIntensity(1.0e5 * Alight * Flicker * Ease(Fallen(Loose), 300., 1300.) + 9000. * Alight);

        for (auto &Piece : Lids)
        {
            const double Fall = FMath::Max(0., T - Piece->Start), Ready = Ease(T, Piece->Start - .5, Piece->Start);
            const V Spin = Piece->Spin * Fall * 1.7, P = Piece->Home - Up * (4. * Ready + 490. * Fall * Fall) + V(120. * Fall * Fall, 0., .8 * Ready * sin(T * 67. + Piece->Spin.X));
            Piece->Part->SetRelativeTransform(FTransform(FRotator(Spin.Y, Spin.Z, Spin.X), District + P));
            Piece->Part->SetVisibility(Fall < 1. && !Below);
        }
        Effects(T, Out, Fire, Burning, Alight, Flicker, Below, Here);
        for (auto *Part : Outdoors)
            Part->SetVisibility(!Below);
        for (auto *Part : Shafted)
            Part->SetVisibility(Below);
        for (int K = 0; K < Lit; ++K)
            Hung[K]->SetIntensity(Below ? (K > 1 && T >= Edge ? 20000. : 9000.) * (1. + .06 * sin(T * 9. + K * 2.)) : 0.);
        FlameSkin->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
    }

    void Effects(double T, const Shot &Out, V Fire, V Burning, double Alight, double Flicker, bool Below, bool Here)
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
        if (Here)
        {
            F.Puff(Burning + Up * 2., Wide * 5.4, Up * 9.5, FLinearColor::White, 1., .37);
            Mote(Burning, 46., Warm, .34 * Flicker);
        }
        if (Alight > 0. && Below)
        {
            const double Fast = FMath::Clamp((T - Free) / 2., 0., 1.);
            for (int K = 0; K < 3; ++K)
                F.Puff(Fire + Up * (20. + 16. * K * (1. + Fast)), Wide * (13. - 2. * K), Up * ((24. + 40. * Fast)), FLinearColor::White, Alight, 1. + K * .7);
            const double Open = .25 + .75 * Ease(T, Drop + .5, Drop + 1.3);
            Mote(Fire + Up * 16., 120., Warm, .7 * Open * Alight * Flicker);
            Mote(Fire + Up * 16., 480., Warm, .13 * Open * Alight * Flicker);
            // Sparks hang in the air after it has passed.
            for (int I = 0; I < 170; ++I)
            {
                const double Born = Drop + .5 + 6.6 * Pick.FRand(), Life = Pick.FRandRange(.7, 1.9), Age = T - Born, A = Pick.FRand() * Tau;
                const V Side(cos(A) * 46. * Age, sin(A) * 46. * Age, 0.);
                if (Age > 0. && Age < Life)
                    Mote(Falling(Born) + Up * (16. - 190. * Age) + Side, Pick.FRandRange(.8, 2.1), Warm, 5. * (1. - Age / Life));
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
        for (int I = 0; I < 60 && !Below; ++I)
        {
            const double Start = Give + Pick.FRandRange(0., .9), Life = Pick.FRandRange(1.6, 4.2), Age = T - Start, U = Age / Life, A = Pick.FRand() * Tau, Key = Pick.FRand();
            const V Home(Pick.FRandRange(Mouth, Roof), Pick.FRandRange(-HalfWide, HalfWide), -20.);
            if (U <= 0. || U >= 1.)
                continue;
            const V P = Home + V(cos(A) * 90. * Age, sin(A) * 90. * Age, 170. * (1. - exp(-Age * 1.4)) * (.4 + Key));
            // It must not hide the leap.
            Puff(P, 30. + 110. * FMath::Sqrt(U), Dust * 1.5f, (T < Under ? .20 * FMath::SmoothStep(300., 620., P.X) : .20) * FMath::SmoothStep(0., .1, U) * FMath::Square(1. - U), Key * 9., A + U * (Key - .5));
        }
        if (T >= Give && T < Under)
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
            Mote(P + V(16. * sin(.5 * T + A), 13. * cos(.4 * T + A), 11. * sin(.7 * T + A)), Pick.FRandRange(.6, 1.5), Warm, 2.2 * Near * Here);
        }
        if (Below)
        {
            for (int I = 0; I < 26; ++I)
            {
                // Old air hangs in the shaft, darker with every storey.
                const double A = Pick.FRand() * Tau, R = Pick.FRandRange(40., 330.), Z = -Pick.FRandRange(900., Taproot::Step * 11.);
                const V P = Down + V(Halfway + 1.4 * R * cos(A + .03 * T), R * sin(A + .03 * T), Z);
                const double Near = Alight * exp(-(P - Fire).Size() / 900.);
                Puff(P, Pick.FRandRange(200., 420.), FLinearColor(.008f, .012f, .018f) + Warm * float(.22 * Near), .13, Pick.FRand() * 9., A);
            }
            for (int I = -1; I < Storeys; ++I)
                for (int K = 0; K < 4; ++K)
                {
                    // Every lantern that still burns down there.
                    const V P = Wick(I, K > 1, K % 2);
                    const double Flame = (1. + .08 * sin(T * 9. + K * 2. + I)) * (P.Z > Eye.Z - 40. ? 0. : 1.);
                    Mote(P, 24., Warm, .9 * Flame);
                    Mote(P, 150. + 12. * I, Warm, .11 * Flame);
                }
        }
        F.Apply(Flames, Flames->GetMaterial(0));
        M.Apply(Motes, Motes->GetMaterial(0));
        D.Apply(Billows, Billows->GetMaterial(0));
    }
};
void Found::Draft()
{
    const TFunction<void()> Work[] = {[this] { BuildPlain(); }, [this] { BuildStair(); },
                                      [this] {
                                          BuildLanding();
                                          BuildThings();
                                      },
                                      [this] {
                                          const auto Said_ = [this](double T) { return Lines.Now(T); };
                                          DeepCues Cue{Trail.Footfalls().FilterByPredicate([&](double T) { return T < Said_(Give); }), {}, {}, Said_(Give), Said_(Under), Said_(Meet), Said_(Talk), Said_(Drop), Said_(Edge)};
                                          if (Trail.Guest)
                                              Cue.Climb = Trail.Guest->Footfalls().FilterByPredicate([&](double T) { return T > Cue.Under && T < Cue.Drop; });
                                          for (const double At : Lands)
                                              Cue.Steps.Add(Said_(Give + At));
                                          for (double T = Free; T < Edge; T += .004)
                                              if (Fallen(T - Free) > Taproot::Step * (Cue.Floors.Num() + 1))
                                                  Cue.Floors.Add(Said_(T));
                                          DeepScore(Sound, Said_(Rest) + 3.2, Cue);
                                      }};
    ParallelFor(UE_ARRAY_COUNT(Work), [&](int I) { Work[I](); }, EParallelForFlags::Unbalanced);
}
} // namespace

static const Billing DeepBilling(TEXT("Deep"), TEXT("The Deep is found"), TEXT("The ground sounds hollow here."),
                                 []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<Found, ESPMode::ThreadSafe>(); });
} // namespace Cinema

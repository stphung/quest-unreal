#include "RegionOpens.h"
#include "Async/ParallelFor.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "QuestTerrainArt.h"
#include "Score.h"
#include "ShardFields.h"

// The Mirror Scar. The hero finds a slab of glass in the dust of a quiet plain,
// and their own image in it does not do as they do. When the second core wakes,
// the sky cracks like a pane, the ground turns to glass, and the image climbs
// out with a weapon of its own. What is left behind is the land of Zones 15 to
// 17: fields of shards, stairs that fold back on themselves, and two suns.
namespace Cinema
{
namespace
{
using Meadow::Terra::Blend;
constexpr double Tau = UE_DOUBLE_PI * 2.;
const V Up(0., 0., 1.);
double Part(int A, int B) { return FMath::Frac(sin(A * 12.9898 + B * 78.233) * 43758.5453); }

// When it happens.
constexpr double Knees = 3.2, Wipe = 4.3, Image = 6.1, Leaves = 8.2, Deep = 10.1, Back = 15.3, Cracks = 16.5, Under = 18.5, Ring = 20.5, Fight = 22., Wide2 = 26.5, End = 32.4;
constexpr double Clash = Fight + 1.15, Miss = Clash + 1.02, Strike = Miss + .56, Burst = Strike + .52;
constexpr double DeepShift = 1.7; // The way below is this much ahead of the film.

// Where the slab stands that the hero finds, and which way it looks.
const V Find(76., 74., 0.);
constexpr double FindTurn = 194., FindHalf = 68., FindTall = 286.;
const V FindFace(cos(FindTurn * Tau / 360.), sin(FindTurn * Tau / 360.), 0.);
const V Knelt = Find + FindFace * 97.;
// Where the hero meets the image, and the slab that it comes out of.
const V Stand(-310., -40., 0.), Door(-296., 452., 0.);
constexpr double DoorHalf = 78., DoorTall = 292.;

double Plain(double X, double Y)
{
    const double Near = FMath::SmoothStep(150., 700., FMath::Sqrt(X * X + Y * Y));
    return Near * 13. * Fractal(V(X, Y, 0.) / 700., 3) - 2.;
}
// When the glass gets to this place. It comes from the horizon in front of the
// hero, slowly at last, and goes on behind them.
double Arrives(double X, double Y)
{
    const double Ahead = X - Stand.X - 40.;
    const double When = Ahead > 0. ? Under + .62 - 2.4 * (1. - exp(-Ahead / 2600.)) : Under + .62 - Ahead / 1500.;
    return When + FMath::Abs(Y) / 9000.;
}

struct Scar final : RegionOpens
{
    const Region &About() const override
    {
        static const Region Mine{TEXT("THE MIRROR SCAR"),
                                 TEXT("Something shines in the dust."),
                                 TEXT("A second core awakens in the Mirror Scar."),
                                 TEXT("The horizon has cracked. Reflection now bleeds into the world."),
                                 FLinearColor(.30f, .50f, 1.f), FLinearColor(.17f, .36f, .78f, 1.f),
                                 Finish(0x6d7a90, .9, 0., 0.), Finish(0x232838, .95, 0., 0.), Finish(0x3a4256, .5, 0., 0.), 38.};
        return Mine;
    }
    // The lanterns go down when the core is awake, so that its light is what we see.
    double Lit(int, double T) const override { return 1. - .8 * Ease(T, Ignite + .3, Face - .4); }
    double Below(double T) const override { return T >= Deep && T < Back ? T - DeepShift : -1.; }
    double Ends() const override { return End; }
    double Named() const override { return Wide2 + 1.5; }
    TArray<Caption> Spoken() const override { return {{1.3, 4.6, About().Below}, {Deep + 1.2, Back - .4, About().Wakes}, {Cracks + .2, Under + 1.6, About().Above}}; }

    // A ball of mirrors, each a little askew, in splinters that hold it.
    void Heart(Mesh &Stone, Mesh &Light) override
    {
        const double G = (1. + FMath::Sqrt(5.)) * .5;
        const V Corner[] = {{-1, G, 0}, {1, G, 0}, {-1, -G, 0}, {1, -G, 0}, {0, -1, G}, {0, 1, G}, {0, -1, -G}, {0, 1, -G}, {G, 0, -1}, {G, 0, 1}, {-G, 0, -1}, {-G, 0, 1}};
        constexpr int Side[20][3] = {{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8}, {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}};
        int Key = 0;
        auto Shard3 = [&](const V &A, const V &B, const V &C) {
            ++Key;
            const V Mid = ((A + B + C) / 3.).GetSafeNormal(), Skew = V(Part(Key, 1) - .5, Part(Key, 2) - .5, Part(Key, 3) - .5) * .34;
            const double Out = 72. + 15. * FMath::Square(Part(Key, 4));
            auto Put = [&](const V &P) { return Mid * Out + (P.GetSafeNormal() - Mid) * 78. + Mid * (((P.GetSafeNormal() - Mid) | Skew) * 78.); };
            const V P[] = {Put(A), Put(B), Put(C)};
            const Meadow::Finish Dye = Finish(0xb4c4e4, .16, .95, 0.).Shade(.45f + .9f * float(Part(Key, 5)));
            Stone.Tri(P[0], P[1], P[2], Dye, Mid);
            for (int I = 0; I < 3; ++I)
                Stone.Quad(P[I], P[(I + 1) % 3], P[(I + 1) % 3] - Mid * 7., P[I] - Mid * 7., Dye.Shade(1.5f), P[I] + P[(I + 1) % 3] - Mid * (2. * Out));
        };
        for (const auto &F : Side)
        {
            // Every side of it is broken into four, and not in the middle.
            const V A = Corner[F[0]], B = Corner[F[1]], C = Corner[F[2]];
            auto Half = [&](int I, int J) { return FMath::Lerp(Corner[FMath::Min(I, J)], Corner[FMath::Max(I, J)], .34 + .32 * Part(FMath::Min(I, J) * 13 + FMath::Max(I, J), 9)); };
            const V D = Half(F[0], F[1]), E = Half(F[1], F[2]), H = Half(F[2], F[0]);
            Shard3(A, D, H);
            Shard3(D, B, E);
            Shard3(H, E, C);
            Shard3(D, E, H);
        }
        Light.Oval(V::ZeroVector, V(66., 66., 66.), Heated(Finish(0x20303a, .3, 0., 0.), 1., 0.), 24, true);
        for (int I = 0; I < 22; ++I)
        {
            const double A = I * 2.399, Z = -.9 + 1.8 * I / 21.;
            const V Out(cos(A) * FMath::Sqrt(1. - Z * Z), sin(A) * FMath::Sqrt(1. - Z * Z), Z);
            Meadow::Terra::Quartz(Stone, Out * 78., Out * (100. + 46. * Part(I, 3)), 7. + 5. * Part(I, 4), Finish(0x9ab4cc, .28, .6, 0.), 900 + I);
        }
    }

    // --- The land -------------------------------------------------------------
    Mesh Earth{false}, Sheet{false}, Dome{false}, Growth{false}, Loose{false}, FindSlab{false}, FindSheet{false}, DoorSlab{false}, DoorSheet{false}, Veil{false}, Stairs{false}, Treads{false};
    struct Piece2
    {
        Mesh Earth{false}, Gems{false};
        V At;
        double Late, Key;
        UProceduralMeshComponent *Parts[2] = {};
    };
    TArray<TUniquePtr<Piece2>> Isles;
    struct Riser
    {
        Mesh Shape{false};
        V At;
        double Turn, Late;
        UProceduralMeshComponent *Part = nullptr, *Below = nullptr;
    };
    TArray<TUniquePtr<Riser>> Slabs;
    TArray<UMaterialInstanceDynamic *> Mirrors, Grounds;
    TArray<UProceduralMeshComponent *> Lower, FindGlass;
    UMaterialInstanceDynamic *Coat = nullptr, *GlassSkin = nullptr, *Dust = nullptr, *FindSkin = nullptr, *DoorSkin = nullptr;
    UProceduralMeshComponent *Folded[2] = {}, *Splinters = nullptr, *DoorPart = nullptr, *DoorBack = nullptr, *LastBack = nullptr, *Dusty = nullptr;
    UPointLightComponent *Other = nullptr, *Cold = nullptr;

    void BuildEarth()
    {
        // Dry plates with splinters between them. Close to the hero they are fine.
        constexpr int Around = 420, Out = 190;
        auto High = [](double X, double Y) {
            const Shard Plate = Cinema::Split(V(X, Y, 0.) / 92. + V(.13 * FMath::PerlinNoise2D(FVector2D(X, Y) / 140.), .13 * FMath::PerlinNoise2D(FVector2D(Y, X) / 130.), .5));
            const double Crack = exp(-Plate.Edge * 13.);
            const double Trodden = FMath::SmoothStep(30., 260., FMath::Min(V::Dist2D(V(X, Y, 0.), Knelt), V::Dist2D(V(X, Y, 0.), Stand)));
            return FVector2D(Plain(X, Y) + (3.2 * Plate.Step + 3.4 * Plate.Slant) * (.12 + .88 * Trodden) - 6.5 * Crack + 1.1 * Fractal(V(X, Y, 0.) / 26., 2), Crack);
        };
        Earth.Patch(Around + 1, Out, [&](int I, int J) -> Mesh::PatchSample {
            const double A = -I * Tau / Around, R = 8. + 6800. * FMath::Pow(J / (Out - 1.), 2.35);
            const double X = -120. + cos(A) * R, Y = sin(A) * R, D = FMath::Clamp(R * .006, 1.2, 60.);
            const FVector2D Here = High(X, Y);
            const V N = V(High(X - D, Y).X - High(X + D, Y).X, High(X, Y - D).X - High(X, Y + D).X, 2. * D).GetSafeNormal();
            const double Tone = .5 + .5 * Fractal(V(X, Y, 9.) / 420., 3), Air = FMath::SmoothStep(2200., 6800., R);
            Finish Dye = Blend(Finish(0xd2cfd4, .86, 0., 0.), Finish(0x9fa3b8, .9, 0., 0.), Tone);
            Dye = Blend(Dye.Shade(float(1. - .5 * Here.Y)), Finish(0x7f9fb0, 1., 0., 0.), .55 * Air);
            const Shard Block = Cinema::Split(V(X, Y, 0.) / 340. + V(3., 7., .5));
            return {V(X, Y, Here.X), N, Heated(Dye, 0., Arrives(X, Y) + .13 * Block.Step + .12 * Block.Slant)};
        });
        Sheet.Patch(97, 60, [&](int I, int J) -> Mesh::PatchSample {
            const double A = -I * Tau / 96., R = 9200. * FMath::Pow(J / 59., 2.);
            const double X = -120. + cos(A) * R, Y = sin(A) * R;
            return {V(X, Y, -1.2), Up, Heated(Finish(0x9fc4d6, .2, 0., 0.), 0., Arrives(X, Y))};
        });
    }
    void BuildGrowth()
    {
        const Finish Clear(0x7fb6c9, .2, 0., .012), Violet(0x8f8ad0, .2, 0., .014), Rose(0xd9a7c4, .2, 0., .016);
        FRandomStream Pick(1517);
        for (int I = 0; I < 210; ++I)
        {
            const double A = Pick.FRand() * Tau, R = 330. + 6000. * FMath::Pow(Pick.FRand(), 1.7);
            const V At(-120. + cos(A) * R, sin(A) * R, 0.);
            const double Size = Pick.FRandRange(26., 120.) * (1. + R / 2100.);
            // Room for the hero, for whoever films, and for the slabs to come.
            const bool Lane = At.X < 200. && FMath::Abs(At.Y - 60.) < 560. && Size > 30.;
            if (V::Dist2D(At, Knelt) < 240. || Lane)
                continue;
            Meadow::Terra::Druse(Growth, At + Up * Plain(At.X, At.Y), Size, Pick.FRand() < .6 ? Clear : Pick.FRand() < .6 ? Violet : Rose, 5 + int(Pick.FRand() * 7.), 40 + I);
        }
        for (int I = 0; I < 420; ++I)
        {
            // Slivers in the dust. Now and then one of them shines.
            const double A = Pick.FRand() * Tau, R = 60. + 1500. * FMath::Pow(Pick.FRand(), 1.4), S = Pick.FRandRange(2.5, 10.);
            const V At(-120. + cos(A) * R, sin(A) * R, 0.), Way = V(Pick.FRandRange(-1., 1.), Pick.FRandRange(-1., 1.), Pick.FRandRange(.05, .8)).GetSafeNormal();
            if (V::Dist2D(At, Knelt) > 46.)
                Meadow::Terra::Quartz(Loose, At + Up * (Plain(At.X, At.Y) - 1.), At + Up * Plain(At.X, At.Y) + Way * S * 1.6, S * .22, Clear, 3000 + I);
        }
    }
    void BuildSlabs()
    {
        const Finish Mirror(0xd2e6ee, .2, 0., 0.);
        Meadow::Terra::Slab(FindSlab, FindHalf, FindTall, Mirror, 5, false);
        Meadow::Terra::Slab(DoorSlab, DoorHalf, DoorTall, Mirror, 11, false);
        // What a mirror shows is painted far behind it, so that an image has room.
        for (auto [M, Half, Tall] : {TTuple<Mesh *, double, double>{&FindSheet, FindHalf, FindTall}, {&DoorSheet, DoorHalf, DoorTall}})
            for (int S : {-1, 1})
                M->Quad(V(S * 620., -2600., -10.), V(S * 620., 2600., -10.), V(S * 620., 2600., 2600.), V(S * 620., -2600., 2600.), Mirror, V(-S, 0., 0.));
        // Dust on the glass. It goes where the hand has been.
        Veil.Patch(201, 361, [&](int I, int J) -> Mesh::PatchSample {
            const double High = .985 * J / 360., Y = (I / 100. - 1.) * FindHalf * .935 * Meadow::Terra::SlabHalf(High), Z = High * FindTall;
            // Wind has kept some of it clear, most of all near the top and where
            // the image will stand. Bare and Clean say how far inside of a clear
            // place this is, so that the edges of the dust come out smooth.
            const double Bare = 26. * (Fractal(V(Y, Z, 8.) / 17., 3) + 1.5 * (High - .74) + .95 * exp(-(FMath::Square(Y - 46.) + FMath::Square(Z - 190. - .8 * Fit.Taller)) / 700.) - .10);
            double Clean = -900., When = 900.;
            for (int K = 0; K <= 60; ++K)
            {
                const V P = Palm(Wipe + 1.35 * K / 60.);
                const V Local = FRotator(0., -FindTurn, 0.).RotateVector(P - Find);
                const double Wiped = 15. - FVector2D(Local.Y - Y, (Local.Z - Z) * .72).Size() - 5. * FMath::PerlinNoise2D(FVector2D(Y, Z) / 7.);
                if (Wiped > -5.)
                    When = FMath::Min(When, Wipe + 1.35 * K / 60. - .02);
                Clean = FMath::Max(Clean, Wiped);
            }
            const double Tone = .5 + .5 * Fractal(V(Y, Z, 3.) / 34., 3);
            return {V(5.9, Y, Z), V(1., 0., 0.), Heated(Blend(Finish(0xc6c4ca, float(.9 - .02 * Bare), 0., 0.), Finish(0x9a9cb0, float(.9 - .02 * Bare), 0., 0.), Tone), .1 * Clean, When)};
        });
        // They come up out of the glass around the hero.
        int Seed = 60;
        for (const auto &[Angle, Far, Size, Late] : {TTuple<double, double, double, double>{38., 520., 1.25, .16}, {-34., 560., 1.05, .30}, {-78., 470., .92, .06}, {-122., 640., 1.2, .4}, {128., 610., 1.0, .34}, {8., 900., 1.5, .5}, {-58., 930., 1.6, .6}})
        {
            auto &One = *Slabs.Add_GetRef(MakeUnique<Riser>());
            const double A = Angle * Tau / 360.;
            One.At = Stand + V(cos(A), sin(A), 0.) * Far;
            One.Turn = Angle + 180. + 26. * (Part(Seed, 1) - .5);
            One.Late = Ring + .05 + Late;
            Meadow::Terra::Slab(One.Shape, 74. * Size, 290. * Size, Mirror, Seed++, Slabs.Num() > 1); // The image goes into the first one.
        }
    }
    void BuildFar()
    {
        const Finish Soil(0x596884, .92, 0., 0.), Clear(0x86c3d4, .2, 0., .02);
        int Seed = 200;
        for (const auto &[X, Y, Z, Size, Late] : {TTuple<double, double, double, double, double>{1500., -620., 420., 210., .1}, {2300., 250., 640., 300., .3}, {3300., -1500., 900., 420., .2}, {4300., -350., 1000., 380., .5}, {5200., -1300., 1500., 520., .4},
                                                   {700., 1900., 330., 190., .6}, {2700., -2900., 1150., 460., .35}, {6400., 500., 1900., 640., .55}, {950., -1500., 330., 150., .5}, {4600., -3700., 700., 520., .1}})
        {
            auto &One = *Isles.Add_GetRef(MakeUnique<Piece2>());
            One.At = V(X, Y, Z);
            One.Late = Late;
            One.Key = Part(Seed, 5);
            Meadow::Terra::Islet(One.Earth, One.Gems, V::ZeroVector, Size, Soil, Clear, Seed++);
        }
        for (int S : {-1, 1})
            Meadow::Terra::FoldedStair(Stairs, Treads, V(6400., 900., -260.), 1500., S, Finish(0x7d83b4, .8, 0., 0.), Finish(0xd8b6d4, .2, 0., .05));
        // All around, below the ground as well.
        Dome.Patch(65, 49, [&](int I, int J) -> Mesh::PatchSample {
            const double A = I * Tau / 64., E = (J / 48. - .5) * UE_DOUBLE_PI;
            const V N(cos(A) * cos(E), sin(A) * cos(E), sin(E));
            return {N * 41000., -N, Finish(0xffffff, 1., 0., 8.)};
        });
    }
    void DraftLand() override
    {
        const TFunction<void()> Work[] = {[this] { BuildEarth(); }, [this] { BuildGrowth(); }, [this] { BuildSlabs(); }, [this] { BuildFar(); }};
        ParallelFor(UE_ARRAY_COUNT(Work), [&](int I) { Work[I](); }, EParallelForFlags::Unbalanced);
    }

    static void Frame(UMaterialInstanceDynamic *Skin, const V &At, double Turn, double Half, double Tall)
    {
        const V P = District + At, Side = FRotator(0., Turn + 90., 0.).Vector();
        Skin->SetVectorParameterValue(TEXT("PaneAt"), FLinearColor(P.X, P.Y, P.Z, 1.f));
        Skin->SetVectorParameterValue(TEXT("PaneSide"), FLinearColor(Side.X, Side.Y, Side.Z, Half));
        Skin->SetVectorParameterValue(TEXT("PaneUp"), FLinearColor(0.f, 0.f, 1.f, Tall));
    }

    void RaiseLand(Set &Stage) override
    {
        using EPaint = Set::EPaint;
        const auto Here = FTransform::Identity;
        auto Glassy = [&](Mesh &M, FTransform At, bool Shadow = false) {
            auto *Part2 = Stage.Put(M, EPaint::Mirror, Shadow, At);
            Mirrors.Add(Stage.Skin(Part2));
            return Part2;
        };
        for (Mesh &M : Earth.Tiles(1700.))
        {
            auto *Part2 = Stage.Put(M, EPaint::Passing, false, Here);
            Grounds.Add(Stage.Skin(Part2));
            Leave(Part2, Arrives, .8);
        }
        GlassSkin = Stage.Skin(Stage.Put(Sheet, EPaint::Glass, false, Here));
        Glassy(Dome, Here);
        for (Mesh &M : Growth.Tiles(2600.))
        {
            Glassy(M, Here, true);
            Lower.Add(Glassy(M, FTransform(FQuat::Identity, V::ZeroVector, V(1., 1., -1.))));
        }
        Glassy(Loose, Here);
        const FTransform At(FRotator(0., FindTurn, 0.), Find), At2(FRotator(0., -90., 0.), Door);
        FindGlass = {Glassy(FindSlab, At, true), Stage.Put(FindSheet, EPaint::Mirror, false, At)};
        FindSkin = Mirrors.Add_GetRef(Stage.Skin(FindGlass[1]));
        Frame(FindSkin, Find, FindTurn, FindHalf * .95, FindTall * .97);
        Dusty = Stage.Put(Veil, EPaint::Passing, false, At);
        Dust = Stage.Skin(Dusty);
        DoorPart = Glassy(DoorSlab, At2, true);
        DoorBack = Stage.Put(DoorSheet, EPaint::Mirror, false, At2);
        DoorSkin = Mirrors.Add_GetRef(Stage.Skin(DoorBack));
        LastBack = Stage.Put(DoorSheet, EPaint::Mirror, false, FTransform(FRotator(0., Slabs[0]->Turn, 0.), Slabs[0]->At));
        Frame(Mirrors.Add_GetRef(Stage.Skin(LastBack)), Slabs[0]->At, Slabs[0]->Turn, 74. * 1.25 * .95, 290. * 1.25 * .97);
        for (auto &One : Slabs)
        {
            One->Part = Glassy(One->Shape, FTransform(FRotator(0., One->Turn, 0.), One->At), true);
            One->Below = Glassy(One->Shape, FTransform::Identity);
        }
        for (auto &One : Isles)
        {
            One->Parts[0] = Stage.Put(One->Earth, EPaint::Magma, false, FTransform(One->At));
            One->Parts[1] = Glassy(One->Gems, FTransform(One->At));
        }
        Folded[0] = Stage.Put(Stairs, EPaint::Solid, false, Here);
        Folded[1] = Glassy(Treads, Here);
        Mesh Blank(false);
        Splinters = Glassy(Blank, Here, true);
        Coat = Stage.Double();
        Other = Stage.Lamp(V(7600., 2300., 2900.), 16000., FLinearColor(.45f, .84f, 1.f), false);
        Cold = Stage.Lamp(V::ZeroVector, 420., FLinearColor(.5f, .85f, 1.f), false);
    }

    // --- The hero and the image -----------------------------------------------
    // The way of the hand over the glass.
    V Palm(double T) const
    {
        const double U = FMath::Clamp((T - Wipe) / 1.35, 0., 1.);
        const V Side = FRotator(0., FindTurn + 90., 0.).Vector();
        const double Y = Track(U, {{0., -24.}, {.34, 38.}, {.62, -20.}, {1., 26.}}), Z = Track(U, {{0., 160. + .6 * Fit.Taller}, {.34, 151. + .6 * Fit.Taller}, {.62, 134. + .6 * Fit.Taller}, {1., 122. + .6 * Fit.Taller}});
        return Find + FindFace * 7.5 + Side * Y + Up * Z;
    }
    // The hero, down on one knee before the glass.
    void Kneeling(double T, Actor &Hero) const
    {
        const double In = FindTurn - 180.;
        const V Way = FRotator(0., In, 0.).Vector();
        constexpr double Pace = 112., Brake = .9, Halt = Knees - .05;
        const double Yet = FMath::Max(0., Halt - T), Gone = Yet >= Brake ? Pace * (Yet - Brake * .5) : Pace * Yet * Yet / Brake * .5;
        Hero.Feet = Knelt - Way * Gone;
        Hero.Heading = In;
        Hero.Steps = 40. - Gone / Actor::StepLength;
        Hero.Walk = Ease(Yet, 0., Brake * .8);
        Hero.Stow = 1.;
        const double Low = Ease(T, Knees, Knees + .85);
        Hero.Kneel = Low;
        Hero.Lean = 7. * Swell(T, Knees - .2, Knees + .3, Knees + .6, Knees + 1.) + 9. * Low;
        Hero.Nod = 14. * Swell(T, Knees - 1.7, Knees - 1., Knees + .2, Knees + .9) - 7. * Low + 4. * Swell(T, Wipe, Wipe + .3, Wipe + 1.1, Wipe + 1.5);
        Hero.Look = -8. * Swell(T, 1., 1.6, 2.1, 2.6);
        Hero.Reach = Swell(T, Wipe - .45, Wipe, Wipe + 1.35, Wipe + 1.85);
        Hero.Palm = Palm(T);
        Hero.Wrist = FRotator(0., 0., 88.);
        Hero.Twist = 12. * Hero.Reach * sin((T - Wipe) * 4.);
        // They look closer, and tip the head to see whether it does the same.
        Hero.Lean += 6. * Ease(T, Image - .3, Image + .5) - 4. * Ease(T, Leaves - .6, Leaves - .3);
        Hero.Tip = 15. * Swell(T, Image + .45, Image + .8, Image + 1.05, Image + 1.35) - 17. * Swell(T, Image + 1.35, Image + 1.7, Leaves + .1, Leaves + .5);
        Hero.Look += -7. * Swell(T, Image + 1.35, Image + 1.7, Leaves + .1, Leaves + .5);
        Hero.Breath = .5 * sin(T * 1.9);
        Hero.Gust = V(.2, -1., 0.) * (26. + 16. * sin(T * .7));
        // It gets up, and the hero does not. They go back from it.
        const double Shy = Ease(T, Leaves + .28, Leaves + .75);
        Hero.Lean -= 27. * Shy;
        Hero.Nod -= 17. * Ease(T, Leaves + .1, Leaves + 1.) - 6. * Shy;
        Hero.Twist -= 14. * Shy;
        Hero.Shrug = 5. * Shy;
        Hero.Spread = .35 * Shy;
        Hero.Sway.X = -9. * Shy;
        Alive(Hero, T, .3 * (1. - Hero.Walk));
    }
    void Act(double T, Actor &Hero) const
    {
        if (T < Deep)
            return Kneeling(T, Hero);
        Hero.Gust = V(-1., .1, .1) * (60. + 330. * Swell(T, Cracks, Cracks + .4, Under + .6, Under + 1.8));
        if (T < Under)
        {
            // Up from the knee, and then back from what comes.
            Hero.Feet = Knelt;
            Hero.Heading = FMath::Lerp(FindTurn - 180., -4., Ease(T, Back, Back + .9));
            Hero.Kneel = 1. - Ease(T, Back - .1, Back + .85);
            Hero.Lean = 12. * Hero.Kneel + 7. * Swell(T, Back, Back + .3, Back + .5, Back + .95);
            Hero.Stow = 1.;
            const double Fear = Ease(T, Cracks, Cracks + .35);
            Hero.Nod = -11. * Ease(T, Cracks, Cracks + .4) - 5. * Hero.Kneel;
            Hero.Crouch = 13. * Fear;
            Hero.Spread = .55 * Fear;
            Hero.Lean -= 9. * Fear;
            Hero.Shrug = 5. * Swell(T, Cracks, Cracks + .2, Cracks + .7, Cracks + 1.4);
            HalfStep(Hero, T, Cracks + .10, Cracks + .62, -1.);
            HalfStep(Hero, T, Cracks + .72, Cracks + 1.2, -1.);
            HalfStep(Hero, T, Cracks + 1.26, Cracks + 1.74, -1.);
            Alive(Hero, T, .4);
            Tremble(Hero, T, .55 * Fear);
            return;
        }
        Hero.Feet = Stand + V(62., 0., 0.);
        Hero.Heading = -4.;
        Hero.Stow = 1.;
        if (T < Ring)
        {
            // Glass under the boots, and somebody in it.
            const double Seen = Ease(T, Under + .75, Under + 1.05);
            HalfStep(Hero, T, Under + 1.02, Under + 1.5, -1.);
            Hero.Nod = 34. * Seen;
            Hero.Lean = 12. * Seen - 5. * Ease(T, Under + 1.05, Under + 1.4);
            Hero.Crouch = 9. + 7. * Seen;
            Hero.Spread = .5;
            Tremble(Hero, T, .5 * (1. - Seen));
            Alive(Hero, T, .4);
            return;
        }
        Hero.Feet = Stand;
        if (T < Wide2)
            return Fighting(T, Hero);
        After(T, Hero);
    }
    double Between() const { return 1.42 * BlowReach(Weapon); }
    // Where the hero stands on the line of the fight, and the image as well.
    double HeroAt(double T) const { return -92. * (T > Clash ? 1. - exp(-(T - Clash) * 5.) : 0.) + 26. * Ease(T, Strike - .34, Strike - .04); }
    double ImageAt(double T) const
    {
        const double First = Between(), Last = -66. + BlowReach(Weapon) - 6.;
        const double Come = FMath::Lerp(Door.Y - Stand.Y + 90., First, 1. - FMath::Square(1. - FMath::Clamp((T - Ring - .5) / (Clash - .1 - Ring - .5), 0., 1.)));
        return FMath::Lerp(Come, Last, Ease(T, Clash + .34, Miss - .06));
    }
    void Fighting(double T, Actor &Hero) const
    {
        const double Broad = 15. + 6. * Fit.Broad;
        // Round to every side, and then the right one.
        const double Turned = Ease(T, Ring + .62, Ring + 1.3);
        Hero.Heading = FMath::Lerp(-4., 86., Turned);
        Hero.Feet = Stand + V(0., HeroAt(T), 0.);
        Hero.Steps = .5 * Turned;
        Hero.Walk = .75 * Swell(T, Ring + .62, Ring + .8, Ring + 1.1, Ring + 1.3);
        const double Look2 = Swell(T, Ring, Ring + .15, Ring + .4, Ring + .7);
        Hero.Look = -44. * Look2 + 30. * Swell(T, Ring + .55, Ring + .7, Ring + .85, Ring + 1.25);
        const double Draw = Ease(T, Ring + 1.05, Ring + 1.5);
        Hero.Stow = 1. - Draw;
        Hero.Fight = Ease(T, Ring + 1.25, Ring + 1.7);
        Hero.Crouch = 10. + 6. * Look2;
        Hero.Lean = 5.;
        // Two blows of the game's own: one that meets the other weapon, and one
        // from under it that ends it.
        Hero.Move = T < Clash + .5 ? Actor::Stroke::Rise : Actor::Stroke::Cross;
        Hero.Blow = T < Clash + .5 ? T - Clash + Actor::BlowLands : T - Strike + Actor::BlowLands;
        if (Hero.Blow < 0.)
            Hero.Blow = 100.;
        Hero.Aim = T < Clash + .5 ? 128. : 122.;
        // Driven back, with both boots on the glass.
        const double Slid = Swell(T, Clash - .02, Clash + .05, Clash + .55, Miss - .12);
        const V Ahead = FRotator(0., Hero.Heading, 0.).Vector(), Aside(-Ahead.Y, Ahead.X, 0.);
        if (Slid > 0.)
        {
            Hero.LeftFoot.On = Hero.RightFoot.On = Slid;
            Hero.LeftFoot.At = Hero.Feet + Ahead * 34. - Aside * Broad;
            Hero.RightFoot.At = Hero.Feet - Ahead * 46. + Aside * (Broad + 5.);
            Hero.LeftFoot.Turn = -6.;
            Hero.RightFoot.Turn = 30.;
            Hero.RightFoot.Heel = 24. * Slid;
        }
        Hero.Crouch += 22. * Swell(T, Clash, Clash + .16, Clash + .45, Clash + .75);
        Hero.Lean += -13. * Swell(T, Clash, Clash + .08, Clash + .2, Clash + .5) + 15. * Swell(T, Clash + .2, Clash + .5, Miss - .3, Miss);
        Hero.Shrug = 6. * Swell(T, Clash, Clash + .1, Clash + .4, Clash + .8);
        // Under the second blow, and up out of it.
        const double Duck = Swell(T, Miss - .34, Miss - .06, Miss + .12, Strike - .06);
        Hero.Crouch += 52. * Duck;
        Hero.Lean += 30. * Duck;
        Hero.Nod += -16. * Duck;
        Hero.Bank = -12. * Duck;
        const double Over = Ease(T, Strike + .5, Strike + 1.2);
        Hero.Fight *= 1. - .55 * Over;
        Hero.Breath = Over * sin((T - Strike) * 5.2);
        // The burst throws the shoulders back, then the weight comes down again.
        const double Thrown = Swell(T, Burst, Burst + .13, Burst + .22, Burst + .75);
        Hero.Lean += -15. * Thrown + 9. * Ease(T, Burst + .4, Burst + 1.1);
        Hero.Shrug += 7. * Thrown + 3. * Hero.Breath * Over;
        Hero.Look += -17. * Thrown;
        Hero.Crouch += 9. * Swell(T, Burst + .3, Burst + .7, Burst + 1.2, Burst + 2.);
        Hero.Gust = V(0., -1., .1) * (90. + 640. * Swell(T, Clash, Clash + .08, Clash + .3, Clash + .8) + 700. * Swell(T, Burst, Burst + .08, Burst + .3, Burst + 1.));
        Alive(Hero, T, .25);
    }
    // Shards hang in the air. The hero turns to the land and gets their breath.
    void After(double T, Actor &Hero) const
    {
        const double Age = T - Wide2;
        Hero.Feet = Stand + V(0., HeroAt(T), 0.);
        const double Turned = Ease(Age, .2, 1.5);
        Hero.Heading = FMath::Lerp(62., 2., Turned);
        Hero.Steps = Turned;
        Hero.Walk = .55 * Swell(Age, .15, .5, 1.1, 1.55);
        Hero.Stow = Ease(Age, 2.5, 3.5);
        Hero.Fight = .35 * (1. - Ease(Age, .2, 1.4));
        Hero.Breath = (1. - .7 * Ease(Age, 1., 4.)) * sin(T * 4.4 - 1.2 * Ease(Age, 0., 5.));
        Hero.Crouch = 8. * (1. - Ease(Age, .6, 2.6));
        Hero.Lean = 8. * (1. - Ease(Age, .8, 2.8)) + 2.2 * Hero.Breath;
        Hero.Nod = -5. * Ease(Age, 1.6, 3.);
        Hero.Look = 26. * Swell(Age, 1.5, 2.1, 2.8, 3.6) - 20. * Swell(Age, 3.4, 4., 5., 6.4);
        Hero.Gust = V(-.6, -.6, .05) * (70. + 30. * sin(T * .8));
        Alive(Hero, T, .8);
    }

    // It does what the hero does, a little too late. Then it does not.
    void Echo(double T, Shot &Out) const
    {
        double Half = DoorHalf, Tall = DoorTall, Turn = 90. + 180., Clip = 0., Cracked = 0., Gone = 0., Thin = .8;
        V Pane = Door;
        Actor Who;
        if (T < Deep)
        {
            if (T < Image)
                return;
            // At first there is nothing wrong with it.
            const double Late = .42 * Ease(T, Image, Image + .8), Free = Ease(T, Leaves, Leaves + 1.05);
            Act(T - Late, Who);
            if (T > Leaves - .5)
                Act(FMath::Min(T - Late, Leaves - .35), Who);
            Who = Mirrored(Who, Find, FindFace);
            // It gets up while the hero stays down, and looks over them.
            Who.Kneel *= 1. - Free;
            Who.Lean += 6. * Swell(T, Leaves, Leaves + .35, Leaves + .5, Leaves + 1.) - 8. * Free;
            Who.Nod += 15. * Ease(T, Leaves + .5, Leaves + 1.3);
            Who.Tip *= 1. - Free;
            Who.Tip += 9. * Ease(T, Leaves + 1.1, Leaves + 1.7);
            Pane = Find;
            Turn = FindTurn;
            Half = FindHalf * .95;
            Tall = FindTall * .97;
            Clip = 1.;
            Thin = .45 + .3 * Free;
        }
        else if (T >= Back && T < Under)
            return;
        else if (T < Ring && T >= Under)
        {
            // Under the hero's own boots. The hero goes back, and it stays.
            Act(FMath::Min(T, Under + 1.0), Who);
            Who.Below = true;
            Who.Feet.Z = -3.;
            const double Off = Ease(T, Under + 1.25, Under + 1.7);
            Who.Nod = FMath::Lerp(Who.Nod, 8., Off);
            Who.Lean *= 1. - Off;
            Who.Crouch *= 1. - Off;
            Who.Spread *= 1. - Off;
            Who.Look = 40. * Off;
            if (T > Under + 1.45)
                HalfStep(Who, T, Under + 1.45, Under + 2.);
            Clip = 0.;
        }
        else if (T >= Ring && T < Burst + .4)
        {
            const double Then = FMath::Min(T, Strike + .02);
            Who.Feet = Stand + V(8., HeroAt(Then) * 0. + ImageAt(Then), 0.);
            Who.Heading = -91.;
            const double Way = Door.Y - Stand.Y + 90. - ImageAt(Then);
            Who.Steps = Way / Actor::StepLength;
            Who.Walk = 1. - Ease(Then, Clash - .55, Clash - .15);
            Who.Walk = FMath::Max(Who.Walk, .9 * Swell(Then, Clash + .34, Clash + .5, Miss - .4, Miss - .1));
            Who.Fight = Ease(Then, Fight - .2, Clash - .5);
            Who.Move = Then < Clash + .45 ? Actor::Stroke::Cleave : Actor::Stroke::Cross;
            Who.Blow = Then < Clash + .45 ? Then - Clash + Actor::BlowLands : Then - Miss + Actor::BlowLands;
            if (Who.Blow < 0.)
                Who.Blow = 100.;
            Who.Aim = Then < Clash + .45 ? 134. : 186. + Fit.Taller;
            Who.Lean = 6.;
            Who.Crouch = 7.;
            Who.Gust = V(0., 1., 0.) * 160.;
            const double Struck = Ease(T, Strike, Strike + .10);
            Who.Lean += 17. * Struck;
            Who.Twist += 20. * Struck;
            Who.Crouch += 10. * Struck;
            Half = DoorHalf * .95;
            Tall = DoorTall * .97;
            Clip = 1.;
            Cracked = Ease(T, Strike, Strike + .46);
            Gone = FMath::Square(Ease(T, Burst - .02, Burst + .14));
        }
        else if (T >= Wide2)
        {
            // It is in another slab already, whole again. It looks at the hero
            // for a while, turns round, and goes off into the glass.
            const auto &In = *Slabs[0];
            const V Face2 = FRotator(0., In.Turn, 0.).Vector();
            const double Off = T - End + 2.7, Far2 = 112. * FMath::Max(0., Off - .55);
            Who.Feet = In.At - Face2 * 64. + V(.94, .34, 0.) * Far2;
            Who.Heading = FMath::Lerp(FRotator::ClampAxis(In.Turn + 9.), 380., Ease(Off, 0., .85));
            Who.Steps = Off > 0. ? .9 * FMath::Min(Off, .55) + Far2 / Actor::StepLength : 0.;
            Who.Walk = Ease(Off, 0., .4);
            Who.Stow = 1.;
            Who.Look = -40. * Swell(Off, -.25, .05, .3, .8);
            Who.Tip = 11. * Swell(T, End - 4.2, End - 3.6, End - 3., End - 2.6);
            Who.Gust = V(-.6, -.6, .05) * 60.;
            Alive(Who, T + 3., .6);
            Pane = In.At;
            Turn = In.Turn;
            Half = 74. * 1.25 * .95;
            Tall = 290. * 1.25 * .97;
            Clip = 1.;
            Thin = .6;
        }
        else
            return;
        Frame(Coat, Pane, Turn, Half, Tall);
        Coat->SetScalarParameterValue(TEXT("Clip"), Clip);
        Coat->SetScalarParameterValue(TEXT("Glass"), Thin);
        Coat->SetScalarParameterValue(TEXT("Cracked"), Cracked);
        Coat->SetScalarParameterValue(TEXT("Burst"), Gone);
        Who.Shaded = T >= Fight + .3 && T < Burst;
        Out.Image = Who;
    }

    void Watch(double T, Shot &Out, double Held, bool Away) const
    {
        Lens &Cam = Out.Camera;
        const double Sway = .8 * sin(T * .9) + .5 * sin(T * 1.7), Tall = Fit.Taller;
        if (Away || T < 3.35)
        {
            // Low over the dust. Something out there catches the sun.
            Out.Cut = Away ? 30 : 11;
            const double S = Away ? 1. - exp(-Held / 30.) : Ease(T, -1., 4.4);
            Cam.Eye = FMath::Lerp(V(-760., 420., 58.), V(-470., 372., 84.), S) + Up * Sway;
            Cam.Target = FMath::Lerp(V(20., -70., 152.), V(10., 0., 136.), S);
            Cam.View = 46.;
            Cam.Focus = 520.;
            Cam.Stop = 6.;
        }
        else if (T < Image)
        {
            // From inside the glass. The hand lets us see who is out there.
            Out.Cut = 12;
            const double S = Ease(T, 3., Image + .5);
            const V Side = FRotator(0., FindTurn + 90., 0.).Vector();
            Cam.Eye = Find - FindFace * FMath::Lerp(92., 76., S) + Side * FMath::Lerp(12., -4., S) + Up * (140. + .7 * Tall + .3 * Sway);
            Cam.Target = Find + FindFace * 60. + Side * 2. + Up * (149. + .7 * Tall);
            Cam.View = 52.;
            Cam.Focus = 128.;
            Cam.Stop = 5.;
        }
        else if (T < Deep)
        {
            // Over the shoulder. We see both of them.
            Out.Cut = 13;
            const double S = Ease(T, Image - .5, Leaves), Rise = Ease(T, Leaves + .1, Leaves + 1.2), In = FMath::Pow(Ease(T, Deep - 1., Deep + .5), 2.);
            const V Side = FRotator(0., FindTurn + 90., 0.).Vector();
            Cam.Eye = Find + FindFace * FMath::Lerp(232., 214., S) + Side * FMath::Lerp(162., 146., S) + Up * (176. + .6 * Tall + .4 * Sway);
            Cam.Target = Find + FindFace * 10. + Side * 34. + Up * FMath::Lerp(148. + .6 * Tall, 172. + .9 * Tall, Rise);
            Cam.Eye = FMath::Lerp(Cam.Eye, V(40., 40., 196. + Tall), In);
            Cam.Target = FMath::Lerp(Cam.Target, V(190., 122., 200. + Tall), In);
            Cam.View = FMath::Lerp(48., 34., In);
            Cam.Focus = 330.;
            Cam.Stop = 5.;
            Out.Dark = Ease(T, Deep - .28, Deep - .02);
        }
        else if (T < Under)
        {
            // Behind the hero, before all of that sky.
            Out.Cut = 14;
            const double S = Ease(T, Back - .5, Under + .3);
            Cam.Eye = FMath::Lerp(V(-420., -150., 118.), V(-560., -175., 150.), S) + V(0., 0., .5 * Tall + Sway);
            Cam.Target = FMath::Lerp(V(260., 30., 176.), V(500., 40., 250.), S);
            Cam.View = 56.;
            Cam.Focus = 460.;
            Cam.Stop = 8.;
            Out.Dark = 1. - Ease(T, Back, Back + .4);
            Shake(Cam, T, 5. * Swell(T, Cracks - .05, Cracks + .05, Cracks + .2, Cracks + 1.2) + 1.2 * Ease(T, Cracks, Under));
        }
        else if (T < Ring)
        {
            Out.Cut = 15;
            const double S = Ease(T, Under - .3, Ring + .3), Dive = Ease(T, Under + .7, Under + 1.7);
            Cam.Eye = FMath::Lerp(V(-60., 206., 58.), V(-96., 236., 92.), S);
            Cam.Target = V(-262., -40., FMath::Lerp(16., -42., Dive));
            Cam.View = 62.;
            Cam.Stop = 7.;
            Shake(Cam, T, 1.8 * (1. - Ease(T, Under + .6, Under + 1.2)));
        }
        else if (T < Clash - .62)
        {
            // Around the hero while the slabs come up. It is already on its way.
            Out.Cut = 16;
            const double S = Ease(T, Ring - .2, Clash - .4), A = FMath::Lerp(-2.42, -2.68, S);
            Cam.Eye = Stand + V(cos(A) * 330., sin(A) * 330., 132. + .5 * Tall - 20. * S);
            Cam.Target = Stand + FMath::Lerp(V(60., 90., 138. + .4 * Tall), V(20., 190., 146. + .4 * Tall), S);
            Cam.View = 60.;
            Cam.Focus = 420.;
            Cam.Stop = 7.;
            Shake(Cam, T, 3.4 * exp(-FMath::Max(0., T - Ring - .1) * 2.));
        }
        else if (T < Wide2)
        {
            // From the side, with the broken sky behind them.
            Out.Cut = 17;
            const double S = Ease(T, Clash - .8, Burst), After2 = Ease(T, Burst, Wide2 + .5);
            const double Mid = Stand.Y + .5 * (HeroAt(T) + (T < Strike ? ImageAt(T) : ImageAt(Strike)));
            Cam.Eye = V(FMath::Lerp(-880., -800., S), FMath::Lerp(150., -10., S) - 40. * After2, FMath::Lerp(118., 96., S) + .4 * Tall);
            Cam.Target = V(Stand.X, FMath::Lerp(Mid, Stand.Y + HeroAt(T) + 70., .6 * After2), 134. + .4 * Tall);
            Cam.View = 54.;
            Cam.Stop = 7.;
            Shake(Cam, T, 7. * exp(-FMath::Max(0., T - Clash) * 7.) * (T > Clash) + 9. * exp(-FMath::Max(0., T - Strike) * 8.) * (T > Strike) + 8. * exp(-FMath::Max(0., T - Burst) * 5.) * (T > Burst));
        }
        else
        {
            Out.Cut = 18;
            const double S = 1. - exp(-(T - Wide2) * .5);
            Cam.Eye = FMath::Lerp(V(-690., -220., 128.), V(-1400., -270., 212.), S) + V(0., 0., .5 * Tall + Sway);
            Cam.Target = FMath::Lerp(V(900., 120., 178.), V(1500., 250., 146.), S);
            Cam.View = 54.;
            Cam.Focus = 1100.;
            Cam.Stop = 9.;
        }
    }

    void PlayLand(double T, Shot &Out, bool Away) override
    {
        const double Held = -T;
        if (Away)
            T = 1.;
        const double Open = Ease(T, Cracks, Cracks + 1.5), Broken = Track(T, {{Cracks - .5, 0.}, {Cracks, .10}, {Cracks + .5, .34}, {Under + .5, .78}, {Wide2, 1.}});
        Mood &Light = Out.Light;
        // The low sun is left of the horizon that the hero faces.
        Light.SunYaw = 151.;
        Light.SunPitch = -11.;
        Light.Sun = FMath::Lerp(8.5, 6., Open);
        Light.SunTint = FLinearColor(1.f, .74f, .46f);
        Light.Sky = FMath::Lerp(2.3, 1.7, Open);
        Light.Air = FMath::Lerp(FLinearColor(.26f, .36f, .45f), FLinearColor(.12f, .17f, .36f), float(Open));
        Light.Veil = 1500.;
        Light.Density = .10;
        Light.Haze = FMath::Lerp(.62, .34, Open);
        Light.Bloom = .36;
        Light.Shadows = 4200.;
        Light.Face = 1.1;
        Light.Rim = 2.6;
        Light.Fill = .8;
        Light.RimTint = FLinearColor(.6f, .86f, 1.f);
        Light.Bounce = .35;
        Light.BounceTint = FLinearColor(.5f, .75f, 1.f);
        Out.Sky = T < Cracks ? 1 : T < Cracks + .8 ? 2 : T < Under ? 3 : 4;
        Act(T, Out.Hero);
        if (Away)
            Out.Hero.Feet = V(-20000., 0., 0.);
        else
            Echo(T, Out);
        Watch(T, Out, Held, Away);
        if (!Away && T < 1.2)
            Out.Dark = 1. - Ease(T, 0., 1.1);

        const double Second = Ease(T, Cracks + .3, Cracks + 1.6), Depths = Ease(T, Cracks + .4, Under + .4);
        for (auto *Skin : Mirrors)
        {
            Skin->SetScalarParameterValue(TEXT("Broken"), Broken);
            Skin->SetScalarParameterValue(TEXT("Second"), Second);
            Skin->SetScalarParameterValue(TEXT("Depths"), Depths);
            Skin->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
        }
        GlassSkin->SetScalarParameterValue(TEXT("Broken"), Broken);
        GlassSkin->SetScalarParameterValue(TEXT("Second"), Second);
        GlassSkin->SetScalarParameterValue(TEXT("Depths"), 1.);
        GlassSkin->SetScalarParameterValue(TEXT("Reach"), T);
        GlassSkin->SetScalarParameterValue(TEXT("Body"), .16);
        GlassSkin->SetVectorParameterValue(TEXT("Tint"), FLinearColor(.62f, .67f, .80f));
        for (auto *Skin : Grounds)
        {
            Skin->SetScalarParameterValue(TEXT("Reach"), T);
            Skin->SetVectorParameterValue(TEXT("Tint"), FLinearColor(.35f, .75f, 1.f));
        }
        Dust->SetScalarParameterValue(TEXT("Reach"), T);
        Dust->SetScalarParameterValue(TEXT("Power"), 0.);
        Dust->SetScalarParameterValue(TEXT("Heat"), 0.);
        Dust->SetScalarParameterValue(TEXT("Worn"), .9);
        Clear(T);
        const bool Inside = !Away && T >= 3.35 && T < Image;
        for (auto *Part2 : FindGlass)
            Part2->SetVisibility(!Inside);
        for (auto *Part2 : Lower)
            Part2->SetVisibility(T > Cracks);
        for (auto *Part2 : Folded)
            Part2->SetVisibility(T > Under);

        // What comes up, and what comes loose.
        auto Rise = [&](UProceduralMeshComponent *Part2, const V &At, double Turn, double From, double Tall2, double Side = 1.) {
            const double Age = T - From, Up3 = Age <= 0. ? 0. : 1. - exp(-Age * 7.) * cos(Age * 13.);
            Part2->SetVisibility(Age > 0.);
            Part2->SetRelativeTransform(FTransform(FRotator(0., Turn, 0.), District + At - Up * (Side * Tall2 * (1. - Up3)), V(1., 1., Side)));
        };
        for (auto &One : Slabs)
        {
            Rise(One->Part, One->At, One->Turn, One->Late, 330.);
            Rise(One->Below, One->At, One->Turn, One->Late, 330., -1.);
        }
        Rise(DoorPart, Door, -90., Ring - .12, 330.);
        DoorBack->SetVisibility(T > Ring);
        LastBack->SetVisibility(T > Slabs[0]->Late + .1);
        Frame(DoorSkin, Door, -90., DoorHalf * .95, DoorTall * .97);
        for (auto &One : Isles)
        {
            const double Age = T - Cracks - 1.2 - One->Late, Far = One->At.X;
            const double Lifted = Ease(Age, 0., 3.) + .035 * FMath::Max(0., T - Wide2);
            const V At = V(One->At.X, One->At.Y, FMath::Lerp(-.9 * One->At.Z - 200., One->At.Z, FMath::Min(1.06, Lifted)) + 9. * sin(T * .6 + 9. * One->Key));
            for (auto *Part2 : One->Parts)
            {
                Part2->SetVisibility(Age > 0. && Far > 0.);
                Part2->SetRelativeTransform(FTransform(FRotator(3. * sin(T * .3 + One->Key * 7.), 20. * One->Key + 2.2 * T, 3. * cos(T * .27 + One->Key * 5.)), District + At));
            }
        }
        Scatter(T);
        Air Sky(Out.Camera);
        Sparkle(T, Out, Sky);
        Sky.Light.Apply(Motes, Motes->GetMaterial(0));
        Sky.Dust.Apply(Billows, Billows->GetMaterial(0));
        Other->SetIntensity(Away ? 0. : 1.5e7 * Second);
        const bool Low = T < Deep;
        Cold->SetRelativeLocation(District + (Low ? Find + FindFace * 70. + Up * 150. : Stand + V(0., ImageAt(FMath::Min(T, Strike)) - 40., 150.)));
        Cold->SetIntensity(Low ? 0. : 26000. * exp(-FMath::Abs(T - Clash) * 14.) + 60000. * exp(-FMath::Abs(T - Burst) * 9.));
    }

    // What is left of the image. It flies apart, slows down, and hangs there.
    void Scatter(double T)
    {
        Mesh Bits(false);
        const Finish Mirror(0xd8ecf4, .2, 0., .02);
        auto Fly = [&](const V &From, const V &Speed, double Age, double Drag, double Size, int Key, double Hang) {
            const double Gone = (1. - exp(-Age * Drag)) / Drag;
            const V P = From + Speed * Gone + Up * (Hang * 7. * FMath::Max(0., Age - .6) - (1. - Hang) * 480. * Age * Age);
            if (P.Z < 1.)
                return;
            const double Spin = (3.2 * (1. - exp(-Age * Drag)) + .22 * Age) * (.5 + Part(Key, 3));
            const FQuat Turn(V(Part(Key, 5) - .5, Part(Key, 6) - .5, Part(Key, 7) - .5).GetSafeNormal(1.e-6, Up), Key + Spin * 2.6);
            const V X = Turn.RotateVector(V(Size, 0., 0.)), Y = Turn.RotateVector(V(0., Size * (.35 + .5 * Part(Key, 8)), 0.)), N = Turn.RotateVector(Up) * FMath::Min(1.2, Size * .09);
            const V A = P + X, B = P - X * .5 + Y, C = P - X * .7 - Y * .6, D = P + X * .2 - Y;
            for (int S : {-1, 1})
                Bits.Quad(A + N * S, B + N * S, C + N * S, D + N * S, Mirror, N * S);
            const V Ring2[] = {A, B, C, D};
            for (int I = 0; I < 4; ++I)
                Bits.Quad(Ring2[I] + N, Ring2[(I + 1) % 4] + N, Ring2[(I + 1) % 4] - N, Ring2[I] - N, Mirror.Shade(1.5f), Ring2[I] + Ring2[(I + 1) % 4] - P * 2.);
        };
        const V Middle2 = Stand + V(4., ImageAt(Strike), 0.);
        if (T > Burst - .02)
            for (int I = 0; I < 420; ++I)
            {
                const double A = Part(I, 1) * Tau, High = 12. + 190. * Part(I, 2), Off = 8. + 26. * Part(I, 4);
                const V Out(cos(A), sin(A), .2 + .9 * (Part(I, 9) - .35));
                const V From = Middle2 + V(cos(A) * Off, sin(A) * Off, High);
                Fly(From, Out * (260. + 900. * FMath::Square(Part(I, 10))) + V(-60., 420. * Part(I, 11), 70.), T - Burst + .02 + .05 * Part(I, 12), 3.4, 2.4 + 13. * FMath::Pow(Part(I, 13), 2.5), I, I % 3 ? .972 : 1.);
            }
        // Chips from the weapons where they meet.
        for (const double At : {Clash, Strike})
            if (const double Age = T - At; Age > 0. && Age < 1.1)
                for (int I = 0; I < 46; ++I)
                {
                    const double A = Part(I, 21) * Tau;
                    Fly(Stand + V(0., HeroAt(At) + (At == Clash ? .5 * Between() : BlowReach(Weapon) - 20.), At == Clash ? 150. : 125.), V(cos(A), sin(A), .4 + Part(I, 22)) * (160. + 420. * Part(I, 23)), Age, 1.2, 1.2 + 3.2 * Part(I, 24), 700 + I, 0.);
                }
        Bits.Apply(Splinters, Splinters->GetMaterial(0));
    }

    void Sparkle(double T, const Shot &Out, Air &Sky) const
    {
        const FLinearColor Ice(.62f, .90f, 1.f), Gold(1.f, .74f, .40f);
        FRandomStream Pick(505);
        // Glints in the dust, each for a moment.
        for (int I = 0; I < 90; ++I)
        {
            const double A = Pick.FRand() * Tau, R = 90. + 1700. * Pick.FRand(), Phase = Pick.FRand() * Tau, Rate = Pick.FRandRange(.5, 1.6);
            const V P(-120. + cos(A) * R, sin(A) * R, 5. + Pick.FRand() * 16.);
            const double On = FMath::Pow(FMath::Max(0., sin(T * Rate + Phase)), 24.);
            Sky.Mote(P, 5. + R * .006, Gold, 3.2 * On);
            Sky.Mote(P, 26. + R * .02, Gold, .30 * On);
        }
        // Motes that hang in the light of the low sun.
        for (int I = 0; I < 160; ++I)
        {
            const V P(Pick.FRandRange(-700., 900.) - 14. * T, Pick.FRandRange(-600., 600.) + 10. * sin(T * .5 + I), Pick.FRandRange(10., 330.) + 8. * sin(T * .7 + I * 2.));
            Sky.Mote(P, Pick.FRandRange(.6, 1.5), T < Cracks ? Gold : Ice, .55 * (.6 + .4 * sin(T * 1.3 + I)));
        }
        if (T > Wipe && T < Wipe + 2.6)
            for (int I = 0; I < 90; ++I)
            {
                // Dust that the hand takes off.
                const double Start = Wipe + 1.35 * Pick.FRand(), Life = Pick.FRandRange(.6, 1.4), Age = T - Start, U = Age / Life, A = Pick.FRand() * Tau;
                if (U > 0. && U < 1.)
                    Sky.Puff(Palm(Start) + FindFace * (8. + 16. * Age) + V(cos(A) * 14. * Age, sin(A) * 14. * Age, -9. - 62. * Age * Age), 3. + 11. * FMath::Sqrt(U), FLinearColor(.52f, .56f, .66f), .22 * FMath::Square(1. - U), Pick.FRand() * 9., A);
            }
        // The edge of the glass throws up splinters of light as it comes.
        if (T > Cracks && T < Ring)
            for (int I = 0; I < 240; ++I)
            {
                const double Y = Pick.FRandRange(-900., 900.), X = Pick.FRandRange(-900., 2600.), Age = T - Arrives(X, Y), Life = Pick.FRandRange(.25, .7);
                if (Age > 0. && Age < Life)
                    Sky.Mote(V(X, Y, 4. + 210. * Age - 330. * Age * Age), Pick.FRandRange(1., 3.2) * (1. + FMath::Max(0., X) / 1400.), Ice, 3.4 * (1. - Age / Life));
            }
        for (const auto &[At, Place, Big] : {TTuple<double, V, double>{Clash, Stand + V(0., .5 * Between(), 150.), 1.}, {Strike, Stand + V(0., HeroAt(Strike) + BlowReach(Weapon) - 12., 124.), 1.1}, {Burst, Stand + V(0., ImageAt(Strike), 120.), 2.}})
        {
            const double Age = T - At;
            if (Age < 0. || Age > .8)
                continue;
            Sky.Mote(Place, 190. * Big * (.4 + Age * 2.), Ice, 1.5 * exp(-Age * 13.));
            Sky.Mote(Place, 60. * Big, FLinearColor(1.f, 1.f, 1.f), 2.4 * exp(-Age * 18.));
            for (int I = 0; I < 60; ++I)
            {
                const V Way = V(Pick.FRandRange(-1., 1.), Pick.FRandRange(-1., 1.), Pick.FRandRange(-.6, 1.)).GetSafeNormal();
                Sky.Mote(Place + Way * (Pick.FRandRange(160., 620.) * Big * (1. - exp(-Age * 4.)) / 2.) - Up * (260. * Age * Age), Pick.FRandRange(.8, 2.2), Ice, 4. * FMath::Max(0., 1. - Age / .7));
            }
        }
    }

    void See(double T, Shot &Out) const override
    {
        if (T >= Face)
            return;
        // From beyond the core, up to the three who look down at it.
        Out.Cut = 6;
        Lens &Cam = Out.Camera;
        const double S = Ease(T, Deep - DeepShift - .6, Face + .6), A = FMath::Lerp(-.62, -.24, S);
        Cam.Eye = Hung + V(cos(A) * 1290., sin(A) * 1290., FMath::Lerp(40., 130., S));
        Cam.Target = Hung + V(-420., 60., FMath::Lerp(270., 190., S));
        Cam.View = 64.;
        Cam.Focus = 1200.;
        Cam.Stop = 6.;
        Shake(Cam, T, 3. * Swell(T, Ignite + .2, Ignite + .4, Ignite + .6, Ignite + 1.8));
    }

    // Two voices. The second one plays what the first one plays, upside down
    // and a little late, and in the end it is the only one that is wrong.
    void Compose(TArray<int16> &Out) const override
    {
        const double Last = Ends() + 3.2, Key = About().Key;
        Score S(Last);
        FRandomStream Pick(1717);
        auto Note = [&](double Step, bool Turned) { return Key + 36. + (Turned ? 7. - Step : Step); };
        auto Glass = [&](double At, double Level, double Pan, double Ring2) {
            // Nothing in glass is quite in tune.
            const double N = 92. + 22. * Pick.FRand();
            S.Bell(N, At, Level, Pan, Ring2);
            S.Bell(N + 6.4, At + .004, Level * .6, -Pan, Ring2 * .6);
        };
        auto Shatter = [&](double At, double Level, int Count, double Long, int Seed) {
            S.Wind(At, At + .5, 1800., 9500., [&](double T) { return Level * exp(-(T - At) * 13.); }, 0., .45, Seed);
            S.Wind(At, At + .12, 500., 4200., [&](double T) { return 1.3 * Level * exp(-(T - At) * 46.); }, 0., .3, Seed + 1);
            for (int I = 0; I < Count; ++I)
                Glass(At + Long * FMath::Pow(I / double(Count), 1.7) + .03 * Pick.FRand(), .085 * Level * exp(-1.6 * I / Count), Pick.FRandRange(-.8f, .8f), Pick.FRandRange(.15f, .7f));
        };
        auto Swing = [&](double At, double Pan, int Seed) { S.Wind(At - .24, At + .06, 260., 1900., [&](double T) { return .34 * Swell(T, At - .24, At - .07, At - .02, At + .06); }, Pan, .15, Seed); };
        auto Clang = [&](double At, double Level) {
            for (const auto &[N, L] : {TTuple<double, double>{74., 1.}, {81.3, .8}, {86.7, .7}, {93.2, .6}, {99.8, .4}})
                S.Bell(N, At, .10 * Level * L, .2 * sin(N), 1.1);
            S.Wind(At, At + .16, 1500., 9000., [&](double T) { return .4 * Level * exp(-(T - At) * 34.); }, 0., .3, int(At * 77.));
            S.Drum(At, .50 * Level, 62.);
        };
        struct Chord
        {
            double From, Until, Size;
            TArray<double> Notes;
        };

        // The plain. Wind, boots, and a tune with room in it.
        S.Wind(0., Deep, 140., 900., [](double T) { return (.085 + .035 * sin(T * .8)) * Ease(T, 0., 1.4) * (1. - .7 * Ease(T, Leaves, Deep)); }, -.2, .4, 3);
        S.Wind(Back, Cracks + .4, 160., 1100., [](double T) { return .15 * Ease(T, Back, Back + .5) * (1. - Ease(T, Cracks - .3, Cracks)); }, .2, .4, 4);
        Actor Now, Then;
        for (double T = .1; T < Knees; T += 1. / 60.)
        {
            Kneeling(T, Now);
            Kneeling(T - 1. / 60., Then);
            if (FMath::FloorToInt(Now.Steps * 2.) != FMath::FloorToInt(Then.Steps * 2.))
                S.Step(T, .34, .15 * (FMath::FloorToInt(Now.Steps * 2.) % 2 ? 1. : -1.), true, 5 + int(T * 9.));
        }
        S.Step(Knees + .72, .5, 0., true, 31);
        S.Drum(Knees + .72, .13, 82.);
        S.Strings(Key + 24, {.4, Leaves, .095, -.3, 2.4, .9}, .16);
        S.Strings(Key + 31, {1.2, Leaves, .070, .3, 2.4, .9}, .18);
        S.Strings(Key + 38, {3., Leaves, .036, 0., 2., .9}, .25);
        const TTuple<double, double> Tune[] = {{0., 0.}, {.42, 3.}, {.84, 7.}, {1.47, 5.}, {1.89, 3.}, {2.31, 2.}};
        for (const auto &[At, Step] : Tune)
        {
            S.Harp(Note(Step, false), .7 + At, .17, -.35);
            S.Harp(Note(Step, false) + 12., 3.55 + At, .11, -.35);
        }
        // The hand on the glass sings.
        S.Wind(Wipe - .05, Wipe + 1.5, 1300., 5200., [&](double T) { return .000075 * (Palm(T + .02) - Palm(T - .02)).Size() / .04 * Swell(T, Wipe - .05, Wipe + .1, Wipe + 1.25, Wipe + 1.45); }, .1, .2, 8);
        for (const auto &[At, Step] : Tune)
            if (Image - .1 + At < Deep - 1.3)
            {
                S.Harp(Note(Step, false), Image - .1 + At, .12, -.4);
                S.Bell(Note(Step, true) + 12., Image + .20 + At * 1.08, .05, .45, 1.6);
            }
        // It stands up by itself.
        for (const double Off : {0., 1., 6., 13.})
            S.Strings(Key + 24. + Off, {Leaves - .1, Deep + .05, .065, .5 * sin(Off * 2.), 1.5, .12}, .5);
        S.Choir(Key + 37., {Leaves + .1, Deep + .05, .05, .2, 1.5, .1, .9});
        S.Wind(Leaves + .4, Deep + .04, 300., 6000., [](double T) { return .26 * FMath::Pow(Ease(T, Leaves + .4, Deep), 3.); }, 0., .5, 15);
        for (const double At : {Leaves + .05, Leaves + .32, Leaves + .95, Leaves + 1.22, Deep - .3})
            S.Drum(At, .22, 48.);

        // Below. A spark in every mirror, and then all of them at once.
        constexpr double Lights = Ignite + DeepShift;
        S.Drum(Deep, .5, 40.);
        S.Wind(Deep, Back, 60., 380., [](double T) { return .13 * Swell(T, Deep, Deep + .3, Back - .5, Back); }, 0., .5, 21);
        S.Strings(Key, {Deep, Back - .1, .10, 0., .8, .6}, .15);
        for (int I = 0; I < 9; ++I)
            Glass(Deep + .25 + .10 * I, .012 + .002 * I, .7 * sin(I * 2.1), .5);
        S.Bell(Key + 60., Lights, .06, 0., 1.6);
        S.Drum(Lights + .5, .6, 42.);
        S.Wind(Lights + .1, Back, 90., 2600., [&](double T) { return .22 * Swell(T, Lights + .1, Lights + .6, Lights + 1., Back - .2); }, 0., .5, 22);
        for (int I = 0; I < 26; ++I)
        {
            static constexpr double Scale[] = {0, 2, 3, 7, 10};
            const double At = Lights + .45 + 1.5 * FMath::Pow(I / 26., 1.3);
            S.Harp(Key + 24. + Scale[I % 5] + 12. * (I / 5), At, .045, -.7);
            S.Bell(Key + 91. - Scale[I % 5] - 12. * (I / 5), At + .06, .012, .7, .8);
        }
        const Chord Song[] = {{Lights + .45, Back - .1, .8, {0, 12, 19, 24, 27, 31, 38}},
                              {Cracks, Under + .2, .95, {-1, 11, 18, 23, 24, 30, 36}},
                              {Under + .1, Under + .9, .9, {-4, 8, 15, 20, 27, 32, 39}},
                              {Burst + 1.35, Wide2 + 1.3, .95, {-4, 8, 15, 20, 24, 27, 36}},
                              {Wide2 + 1.25, Wide2 + 2.7, 1.05, {-2, 10, 17, 22, 26, 29, 38}},
                              {Wide2 + 2.65, End + 1.4, 1.1, {0, 12, 19, 24, 26, 31, 36, 38}}};
        for (const Chord &C : Song)
            for (const double Step : C.Notes)
            {
                const double N = Key + Step, Weight = C.Size * (Step < 13. ? .19 : .10);
                S.Strings(N, {C.From, C.Until, Weight, .6 * sin(N * 1.7), C.Size > .92 && C.From < Ring ? .1 : .5, .7}, .25 + .3 * C.Size);
                if (Step > 11.)
                    S.Choir(N, {C.From, C.Until, .075 * C.Size, .5 * sin(N * 2.3), .4, .8, .9});
            }

        // The sky goes like a pane.
        S.Drum(Cracks, .62, 40.);
        Shatter(Cracks, .62, 34, 1.7, 41);
        for (int I = 0; I < 11; ++I)
        {
            const double At = Cracks + .16 + .17 * I + .05 * Pick.FRand();
            S.Wind(At, At + .14, 1500., 9000., [&](double T) { return .26 * exp(-(T - At) * 40.); }, Pick.FRandRange(-.8f, .8f), .4, 50 + I);
            S.Drum(At, .12, 90.);
        }
        S.Wind(Cracks, Ring, 30., 170., [](double T) { return .46 * Swell(T, Cracks, Cracks + .3, Under + .4, Under + 1.1) * (.75 + .25 * sin(T * 19.)); }, 0., .4, 43);
        S.Wind(Under - .5, Under + 1.1, 900., 8000., [](double T) { return .30 * Swell(T, Under - .5, Under + .55, Under + .65, Under + 1.1); }, 0., .4, 44);
        Shatter(Under + .62, .34, 20, .7, 45);
        // Somebody is under the boots. Hardly a sound.
        for (int I = 0; I < 4; ++I)
            S.Bell(Note(Tune[I].Get<1>(), true), Under + 1.05 + .30 * I, .045, .4, 2.4);
        S.Strings(Key + 49., {Under + .9, Ring + .1, .028, .3, .7, .2}, .4);

        // The slabs, and what steps out of one.
        for (const double Late : {0., .06, .16, .30, .34, .4, .5, .6})
        {
            S.Drum(Ring - .02 + Late, .30, 52. + 40. * Late);
            S.Step(Ring + Late, .5, .7 * sin(Late * 40.), true, 60 + int(Late * 100.));
            Glass(Ring + .02 + Late, .03, -.7 * sin(Late * 40.), .8);
        }
        for (double At = Ring + .8; At < Clash - .1; At += .34)
            S.Step(At, .24 + .10 * (At - Ring), .5, true, 80 + int(At * 10.)), Glass(At + .01, .010, .5, .3);
        constexpr double Beat = .2325; // Ten of them between the slabs and the first blow.
        for (int I = 0; I < 19; ++I)
        {
            const double At = Clash - 10. * Beat + I * Beat;
            if (At < Ring + .7 || At > Strike - .1)
                continue;
            const double Grow = Ease(At, Ring, Clash);
            S.Drum(At, (I % 5 == 0 || I % 5 == 3 ? .34 : .16) * (.5 + .5 * Grow), I % 5 == 0 ? 50. : 66.);
            for (const double Oct : {12., 24.})
                S.Strings(Key + Oct + (I % 5 == 3 ? 1. : I % 5 == 4 ? 3. : 0.), {At, At + .10, .15 * (.4 + .6 * Grow), Oct < 13. ? -.3 : .3, .02, .10}, .55);
        }
        S.Choir(Key + 36., {Fight - .4, Clash, .05, -.2, 1., .1, .9});
        S.Choir(Key + 37., {Fight - .1, Clash, .05, .2, 1., .1, .9});
        Swing(Clash, 0., 91);
        Clang(Clash, 1.);
        Glass(Clash + .02, .05, .3, 1.);
        S.Wind(Clash + .03, Miss - .1, 700., 3600., [](double T) { return .17 * exp(-(T - Clash) * 4.); }, -.3, .3, 92); // Boots over glass.
        Swing(Miss + .03, .2, 93);
        Swing(Strike, -.2, 94);
        Clang(Strike, .8);
        Shatter(Strike + .01, .34, 14, .5, 95);
        S.Drum(Burst, .62, 38.);
        Shatter(Burst, .72, 60, 2.3, 97);
        // What hangs in the air rings on.
        for (int I = 0; I < 34; ++I)
            Glass(Burst + 1.2 + .17 * I + .1 * Pick.FRand(), .0065, Pick.FRandRange(-.9f, .9f), 1.1);
        S.Wind(Burst + .6, Last, 200., 1500., [](double T) { return .075 * Ease(T, Burst + .6, Wide2 + 1.) * (.8 + .2 * sin(T * 1.3)); }, 0., .5, 98);
        // The tune once more, and its other half after it.
        const double Again = Wide2 + .1;
        for (int I = 0; I < 6; ++I)
        {
            const double At = Again + 1.25 * Tune[I].Get<0>(), Until = Again + 1.25 * (I < 5 ? Tune[I + 1].Get<0>() : 3.6);
            S.Horn(Note(Tune[I].Get<1>(), false) - 12., {At, Until, .23, -.25, .08, .35});
            S.Flute(Note(Tune[I].Get<1>(), true) + 12., {At + .5, Until + .5, .085, .4, .1, .5});
            S.Harp(Note(Tune[I].Get<1>(), false), At, .07, -.4);
            S.Bell(Note(Tune[I].Get<1>(), true) + 12., At + .5, .022, .5, 1.8);
        }
        S.Drum(Wide2, .4, 44.);
        S.Drum(Wide2 + 2.7, .55, 40.);
        S.Finish(Out);
    }
};
} // namespace

static const Billing MirrorScarBilling(TEXT("MirrorScar"), TEXT("The Mirror Scar opens"), TEXT("Something shines in the dust."),
                                       []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<Scar, ESPMode::ThreadSafe>(); });
} // namespace Cinema

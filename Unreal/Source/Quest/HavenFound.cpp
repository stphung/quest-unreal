#include "Cinema.h"
#include "Async/ParallelFor.h"
#include "Components/PointLightComponent.h"
#include "Dom/JsonObject.h"
#include "HavenKit.h"
#include "HavenMap.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "QuestTerrainArt.h"

// The Haven is found. The hero walks out of a dark wood into a clearing with
// old stones, lays a hand on a cold hearth, and sees what could stand here.
// +X leads from the wood to the hearth at the middle of the set and on up the
// hill. The rooms of the vision are the rooms of the Haven, built by the same
// code as the map, and the light reaches them in the order of its tree.
namespace Cinema
{
namespace
{
namespace Terra = Meadow::Terra;
using Terra::Blend;
constexpr double Tau = UE_DOUBLE_PI * 2.;
const V Up(0., 0., 1.), Ahead(1., 0., 0.), Side(0., 1., 0.);

// When the light leaves the hearth, and when the vision lets go.
constexpr double Clear = 5.3, Near = 10.4, Touch = 12.1, Spread = 15., Wane = 23.3, Gone = 26.5, Kindle = 27.1, Rest = 29.;

struct Site
{
    const TCHAR *Room;
    double X, Y, Scale;
    int From[2];
};
constexpr Site Sites[] = {
    {TEXT("Hearthstone"), 820, -700, 8.6, {-1, -1}}, {TEXT("Armory"), 1530, -1420, 7.6, {0, -1}},
    {TEXT("TrainingYard"), 2360, -2230, 7.6, {1, -1}}, {TEXT("TrophyHall"), 2330, -1130, 7.8, {1, -1}},
    {TEXT("Watchtower"), 3330, -2330, 8.6, {2, -1}}, {TEXT("AlchemyLab"), 3240, -1290, 7.8, {3, -1}},
    {TEXT("WarRoom"), 4230, -1640, 8., {4, 5}},      {TEXT("Bedroom"), 1000, 860, 7.6, {0, -1}},
    {TEXT("Garden"), 1850, 640, 7.8, {7, -1}},       {TEXT("Library"), 1900, 1730, 7.8, {7, -1}},
    {TEXT("FishingDock"), 2830, 860, 7.6, {8, -1}},  {TEXT("Workshop"), 2880, 1960, 7.6, {9, -1}},
    {TEXT("Vault"), 3900, 1420, 8.2, {10, 11}},      {TEXT("StormForge"), 5050, -60, 12.5, {6, 12}}};
constexpr int Rooms = UE_ARRAY_COUNT(Sites);

double Rolling(double X, double Y)
{
    const double Bumps = 13. * sin(.0037 * X + 1.2) * cos(.0049 * Y) + 6. * sin(.0113 * X + .0087 * Y) +
                         3. * cos(.021 * Y - .017 * X);
    const double Hill = 640. * FMath::SmoothStep(700., 5000., X) - 260. * FMath::SmoothStep(5700., 8600., X);
    const double Banks = 250. * FMath::SmoothStep(2500., 6200., FMath::Abs(Y + .06 * X));
    return Bumps + Hill + Banks;
}
// The path that the hero takes and the ring around the hearth are level. So
// is the ground under each room.
double Height(double X, double Y)
{
    double H = Rolling(X, Y);
    for (const Site &S : Sites)
    {
        const double D = FMath::Sqrt(FMath::Square(X - S.X) + FMath::Square(Y - S.Y)) / S.Scale;
        if (D < 100.)
            H = FMath::Lerp(Rolling(S.X, S.Y), H, FMath::SmoothStep(58., 100., D));
    }
    const double Path = X < 0. ? FMath::Abs(Y) : FMath::Sqrt(X * X + Y * Y);
    return H * FMath::SmoothStep(150., 640., Path);
}
V Floor(double X, double Y, double Lift = 0.)
{
    return V(X, Y, Height(X, Y) + Lift);
}
// How open the sky is. The wood ends in an uneven edge.
double Clearing(double X, double Y)
{
    const double Edge = 230. * sin(.0031 * Y + 1.) + 120. * sin(.0083 * Y);
    const double West = FMath::SmoothStep(-1500., -900., X + Edge * FMath::SmoothStep(200., 700., FMath::Abs(Y)));
    const double Far = FMath::Square((X - 2700.) / 5000.) + FMath::Square(Y / 3900.);
    return West * (1. - FMath::SmoothStep(.8, 1.15, Far + .06 * sin(.004 * X + .003 * Y)));
}

// Marks cut in the stones, as strokes in a square from -1 to 1.
using Stroke = TArray<FVector2D>;
const TArray<TArray<Stroke>> &Letters()
{
    static const TArray<TArray<Stroke>> All = {
        // The mark for home and what is handed down.
        {{{-.62, -1.}, {.5, .22}, {0., .95}, {-.5, .22}, {.62, -1.}}},
        {{{-.35, -1.}, {-.35, 1.}}, {{-.35, .35}, {.5, .95}}, {{-.35, -.15}, {.5, .45}}},
        {{{-.45, -1.}, {-.45, 1.}, {.45, .3}, {.45, -1.}}},
        {{{-.3, -1.}, {-.3, 1.}}, {{-.3, .6}, {.45, .1}, {-.3, -.4}}},
        {{{0., -1.}, {0., 1.}}, {{-.6, .9}, {0., .1}, {.6, .9}}},
        {{{0., -1.}, {0., 1.}}, {{-.6, .35}, {0., 1.}, {.6, .35}}},
        {{{-.4, -1.}, {-.4, 1.}, {.4, .5}, {-.4, 0.}, {.4, -.5}, {-.4, -1.}}},
        {{{-.5, -1.}, {-.5, 1.}}, {{.5, -1.}, {.5, 1.}}, {{-.5, .4}, {.5, -.4}}},
        {{{-.5, -.8}, {.5, .8}}, {{.5, -.8}, {-.5, .8}}},
    };
    return All;
}
void Carve(Mesh &M, int Letter, V Middle, V Across, V High, double Width, double Start, Finish Ink)
{
    const V Face = (Across ^ High).GetSafeNormal();
    double Length = Start;
    for (const Stroke &Line : Letters()[Letter % Letters().Num()])
        for (int I = 0; I + 1 < Line.Num(); ++I)
        {
            const V A = Middle + Across * Line[I].X + High * Line[I].Y;
            const V B = Middle + Across * Line[I + 1].X + High * Line[I + 1].Y;
            const V Over = ((B - A) ^ Face).GetSafeNormal();
            const double Next = Length + (B - A).Size() * .012;
            const V Cap = (B - A).GetSafeNormal() * Width * .35;
            M.Ribbon(A - Cap, B + Cap, Over * Width, Over * Width, Length, Next, Ink);
            Finish Halo = Ink;
            Halo.Glow *= .075f;
            M.Ribbon(A - Cap * 2., B + Cap * 2., Over * Width * 3.4, Over * Width * 3.4, Length, Next, Halo);
            Length = Next;
        }
}

// A standing stone with a flat face to carve on. It narrows upward and its
// top is broken off at a slant.
struct Megalith
{
    V Foot, Out, Over;
    double Tall, Wide, Deep, Tilt;
    V At(double A, double T) const
    {
        const double C = cos(A), S = sin(A);
        const double Square = FMath::Pow(FMath::Pow(FMath::Abs(C), 3.6) + FMath::Pow(FMath::Abs(S), 3.6), -1. / 3.6);
        const double Seed = Foot.X * .013 + Foot.Y * .021;
        const double Worn = 1. + .035 * sin(3. * A + 5. * T + Seed) + .028 * sin(7. * A - 9. * T + 2. * Seed);
        const double Girth = (1. - .24 * T - .1 * FMath::SmoothStep(.8, 1., T)) * Worn * Square;
        const double Rise = Tall * T * (1. + .1 * FMath::SmoothStep(.6, 1., T) * sin(A + Seed));
        return Foot + Over * (Wide * Girth * S + Tilt * Rise) + Out * (Deep * Girth * C) + Up * (Rise - 14.);
    }
    V Face(double High) const
    {
        const double T = High / Tall;
        return Foot + Over * (Tilt * High) + Out * (Deep * (1. - .24 * T) * 1.05 + 2.) + Up * (High - 14.);
    }
};
Megalith Stand(Mesh &M, V Foot, double Heading, double Tall, double Wide, double Tilt, Finish Stone)
{
    const double A = FMath::DegreesToRadians(Heading);
    const V Out(cos(A), sin(A), 0.);
    const Megalith S{Foot, Out, Up ^ Out, Tall, Wide, Wide * .52, Tilt};
    constexpr int Sides = 30, Rows = 15;
    const Finish Moss(0x5d7440, .95, 0., .1), Pale = Blend(Stone, 0xb8b09b, .5);
    M.Patch(Sides + 1, Rows, [&](int I, int J) -> Mesh::PatchSample {
        const double T = FMath::Min(1., J / double(Rows - 2)), B = (I % Sides) * Tau / Sides;
        const V P = J == Rows - 1 ? S.At(0., 1.) * .5 + S.At(UE_DOUBLE_PI, 1.) * .5 + Up * 3. : S.At(B, T);
        const V N = J >= Rows - 1 ? Up
                                  : ((S.At(B - .05, T) - S.At(B + .05, T)) ^ (S.At(B, T + .02) - S.At(B, T - .02)))
                                        .GetSafeNormal(1.e-12, Up);
        const double Damp = 1. - FMath::SmoothStep(.02, .34, T + .09 * sin(5. * B + Foot.Y));
        const double Cap = FMath::SmoothStep(.84, 1., T + .1 * sin(3. * B));
        const double Vein = .5 + .5 * sin(11. * T + 2.4 * sin(2. * B + Foot.X));
        const Finish Dye = Blend(Blend(Stone, Pale, .55 * Vein * Vein), Moss, .82 * Damp + .5 * Cap);
        return {P, FVector::DotProduct(N, P - S.Foot - Up * (P.Z - S.Foot.Z)) < 0. && J < Rows - 1 ? -N : N,
                Dye.Shade(.7 + .4 * T + .12 * sin(9. * B + 7. * T))};
    });
    return S;
}

void Tuft(Mesh &M, V P, double H, Finish Dye, int Seed)
{
    const auto First = M.FirstVertex();
    for (int K = 0; K < 5; ++K)
    {
        const double A = Seed * 4.1 + K * 2.4, Tall = H * (.72 + .28 * cos(K * 2.1 + Seed));
        const V Out(cos(A), sin(A), 0.), Wide = (Out ^ Up) * H * .065;
        const V Rib = P + Out * (.17 * H) + Up * (.55 * Tall), End = P + Out * (.42 * H) + Up * Tall;
        const V Lit = (Up * .8 - Out * .2).GetSafeNormal();
        M.Tri(P - Wide, P + Wide, Rib, Dye.Shade(.52), Lit);
        M.Tri(Rib - Wide * .72, Rib + Wide * .72, End, Dye.Shade(1.18), Lit);
        M.Tri(P - Wide, Rib - Wide * .72, Rib, Dye.Shade(.66), Lit);
        M.Tri(P + Wide, Rib + Wide * .72, Rib, Dye.Shade(.8), Lit);
    }
    M.Breeze(First, P.Z, H, H * .16);
}
void Fern(Mesh &M, V P, double R, Finish Dye, int Seed)
{
    const auto First = M.FirstVertex();
    for (int J = 0; J < 9; ++J)
    {
        const double A = J * 2.4 + Seed;
        const V Shoot(R * cos(A), R * sin(A), R * (.55 + .4 * sin(2.6 * A)));
        Terra::Broadleaf(M, P, Shoot, R * .16, R * .14 * sin(A), Dye.Shade(.9 + .3 * sin(A)));
    }
    M.Breeze(First, P.Z, R, 3.6);
}

// A tall old tree. Its crown is far above the picture, so spend the shape on
// the trunk, the roots and the boughs that hang into view.
void Elder(Mesh &M, V P, double R, double Tall, Finish Leaves, FRandomStream &Pick, bool Fine)
{
    const Finish Bark = Fine ? Finish(0x4b3a3a, .9, 0., .1) : Finish(0x44474b, .92, 0., .13);
    const V Lean(Pick.FRandRange(-60., 60.), Pick.FRandRange(-40., 40.), 0.);
    const V Top = P + Lean + Up * Tall;
    Terra::Limb(M, P - Up * 30., P + Lean * .3 + Up * (Tall * .5), Top, R * 1.3, R * .7, Bark);
    const int Roots = Fine ? 8 : 5;
    for (int I = 0; I < Roots; ++I)
    {
        const double A = I * Tau / Roots + Pick.FRandRange(-.3, .3), L = R * Pick.FRandRange(2.1, 3.7);
        const V Out(cos(A), sin(A), 0.);
        Terra::Limb(M, P + Up * (R * 1.7), P + Out * (R * 1.35) + Up * (R * .35), P + Out * L - Up * 14., R * .62, 4.,
                    Bark.Shade(I % 2 ? .82 : 1.05));
    }
    for (int I = 0; I < (Fine ? 6 : 4); ++I)
    {
        const double A = I * 2.4 + Pick.FRandRange(-.5, .5), H = Tall * Pick.FRandRange(.62, .98);
        const V Out(cos(A), sin(A), 0.);
        const V From = Terra::BendPoint(P, P + Lean * .3 + Up * (Tall * .5), Top, H / Tall);
        const V Tip = From + Out * Pick.FRandRange(150., 290.) + Up * Pick.FRandRange(20., 130.);
        const auto First = M.FirstVertex();
        Terra::Limb(M, From, From + Out * 90. + Up * 60., Tip, R * .42, 5., Bark);
        for (int K = 0; K < 3; ++K)
        {
            const V Clump = Tip + V(Pick.FRandRange(-90., 90.), Pick.FRandRange(-90., 90.), Pick.FRandRange(-40., 70.));
            Terra::Canopy(M, Clump, V(120., 130., 74.) * Pick.FRandRange(.75, 1.25), Leaves.Shade(Pick.FRandRange(.6, 1.1)),
                          Pick.FRandRange(-.3, .3));
        }
        M.Breeze(First, From.Z, 220., 6.);
    }
}

// A pine for the far side of the clearing, in the shape of those on the map.
void Pine(Mesh &M, V O, double S, int Seed, double Mist, int Points = 22)
{
    const V Axis = Up + Side * (.05 * sin(3.81 * Seed));
    M.Stem(O - Up * 20., O + Axis * (S * .6), S * .04, S * .015, Finish(0x4d3a35, .9, 0., .1), 7);
    const Finish Air(0x8f9c8e, .95, 0., .3);
    for (int J = 0; J < 6; ++J)
    {
        const double Base = .1 + .135 * J, Radius = S * (.235 - J * .03);
        const V Tip = O + Axis * (S * (Base + .3));
        const Finish Foliage = Blend(Blend(0x1c4138, 0x5f8a50, .13 * J + .13 * cos(1.23 * Seed)), Air, Mist);
        M.Patch(Points + 1, 4, [&](int I, int K) -> Mesh::PatchSample {
            if (K == 3)
                return {Tip, Up, Foliage.Shade(1.2)};
            const double A = (I % Points) * Tau / Points + J * .71 + Seed * 1.33;
            const V N(cos(A), sin(A), 0.);
            const double Reach = 1. + .12 * sin(3. * A + Seed) + (I % 2 ? -.16 : .09);
            const V P = O + Axis * (S * (Base + K * .075 - (I % 2 || K ? 0. : .03)));
            const double R = Radius * (K == 0 ? Reach : K == 1 ? .72 : .4);
            return {P + N * R, (N + Up * (.27 + K * .39)).GetSafeNormal(),
                    Foliage.Shade(.74 + .19 * K + .12 * cos(7.6 * A))};
        });
    }
}

// Far mountains, one row behind another. Spurs run down from every peak and
// split on the way. The low sun is painted on, because it cannot reach this far.
void Range(Mesh &M, double Radius, double Rise, double Jag, Finish Low, Finish High, int Seed)
{
    constexpr int N = 901, Rows = 26;
    auto Crest = [&](double A) {
        const double U = A * 5.3 + Seed * 1.7;
        const double Saw = 1. - FMath::Abs(sin(U * 1.9 + .6 * sin(U))) * 1.1;
        return Rise * (.62 + .38 * sin(A * 2.3 + Seed)) +
               Jag * (.62 * Saw + .3 * sin(U * 4.7) * cos(U * 1.3) + .13 * sin(U * 11.3) + .06 * sin(U * 27.));
    };
    auto Sharp = [](double X) { return 1. - 2. * FMath::Abs(FMath::Frac(X) - .5) * 2.; };
    auto Spur = [&](double A, double T) {
        const double Bend = .22 * sin(A * 17. + Seed) + .1 * sin(T * 7. + A * 31.);
        return .56 * Sharp(A * 7.3 + Bend * T + Seed * .37) + .3 * Sharp(A * 17.9 - 1.6 * Bend * T + Seed * .71) * (.35 + .65 * T) +
               .16 * Sharp(A * 43. + 2.3 * Bend + T * .8) * T;
    };
    auto Skin = [&](double A, double T) {
        const V Out(cos(A), sin(A), 0.);
        const double Drop = T * (.72 + .28 * T);
        return Out * (Radius - Radius * .17 * T - Jag * .5 * Spur(A, T) * FMath::Min(1., T * 3.)) +
               Up * (FMath::Lerp(Crest(A), -900., Drop) + Jag * .07 * Spur(A, T) * T * (1. - T));
    };
    const V Sun = V(-.34, -.84, .42).GetSafeNormal();
    const Finish White(0xffe9d6, .9, 0., .62), Blue(0x9fa9d6, .9, 0., .5), Gold(0xf0b488, 1., 0., .5), Wood(0x37564a, 1., 0., .2);
    M.Patch(N, Rows, [&](int I, int J) -> Mesh::PatchSample {
        const double A = FMath::DegreesToRadians(-128. + 256. * I / (N - 1.)), T = J / (Rows - 1.);
        const V Out(cos(A), sin(A), 0.);
        const V Along = Skin(A + .002, T) - Skin(A - .002, T), Down = Skin(A, FMath::Min(1., T + .02)) - Skin(A, FMath::Max(0., T - .02));
        V Face = (Along ^ Down).GetSafeNormal(1.e-9, -Out);
        if ((Face | Out) > 0.)
            Face = -Face;
        const V P = Skin(A, T);
        const double Lit = FMath::SmoothStep(-.05, .42, Face | Sun);
        const double Rough = .06 * sin(A * 190. + 9. * T) + .05 * sin(A * 83. - 14. * T);
        // Snow lies deep on the high peaks and runs down between the spurs.
        const double Line = -.05 + .24 * FMath::SmoothStep(.45, 1.15, Crest(A) / (Rise + Jag * .5)) - .17 * Spur(A, T) + Rough;
        const double Snow = (1. - FMath::SmoothStep(Line - .03, Line + .03, T)) * FMath::SmoothStep(.3, .6, Crest(A) / (Rise + Jag * .5));
        Finish Dye = Blend(High.Shade(.66), Blend(High, Gold, .55), Lit);
        Dye = Blend(Dye, Blend(Blue, White, Lit), Snow);
        // Woods climb the feet, and the haze of the valley hides them.
        const double Trees = FMath::SmoothStep(.5, .56, T + Rough + .08 * Spur(A, T)) * FMath::Clamp(1.3 - Radius / 26000., 0., 1.);
        Dye = Blend(Dye, Wood.Shade(.8 + .45 * Lit), Trees);
        Dye = Blend(Dye, Low, .85 * FMath::SmoothStep(.35, .95, T));
        return {P, (-Out + Up * .4).GetSafeNormal(), Dye};
    });
}

struct Haven final : Film
{
    // Not lit by a sun that is already painted into them.
    Mesh Earth{false}, Grass{false}, Wood{false}, Fringe{false}, Backwood{false}, Rock{false}, Hearth{false}, Vault{false}, Hills{false},
        Rays{false}, Glade{false}, Ring{false}, Paths{false}, Marks{false}, Sweep{false};
    Mesh Hall[Rooms] = {Mesh(false), Mesh(false), Mesh(false), Mesh(false), Mesh(false), Mesh(false), Mesh(false),
                        Mesh(false), Mesh(false), Mesh(false), Mesh(false), Mesh(false), Mesh(false), Mesh(false)};
    double Reached[Rooms] = {}, Grown[Rooms] = {}, Left[Rooms] = {};
    double Longest = 0., Strike = 0.;
    TArray<::Hearth::Vent> Vents[Rooms];
    FTransform Places[Rooms];
    TArray<V> Perches;

    TArray<UProceduralMeshComponent *> Wild, Dreams;
    UProceduralMeshComponent *Fire = nullptr, *Embers = nullptr, *Flock = nullptr, *Shafts = nullptr, *Haze = nullptr,
                             *Smoke = nullptr, *Storm = nullptr;
    UMaterialInstanceDynamic *FireSkin = nullptr, *SweepLight = nullptr, *StormLight = nullptr, *RingLight = nullptr, *PathLight = nullptr, *MarkLight = nullptr;
    TArray<UMaterialInstanceDynamic *> DreamSkin;
    UPointLightComponent *HearthLamp = nullptr, *FaceLamp = nullptr, *HallLamp[3] = {}, *ForgeLamp = nullptr;

    double Length() const override { return Rest; }
    const TCHAR *Title() const override { return TEXT("THE HAVEN"); }
    double TitleAt() const override { return Kindle - .1; }
    TConstArrayView<Caption> Captions() const override
    {
        static constexpr Caption Lines[] = {
            {1.2, 5.6, TEXT("Through the trees, a clearing opens up.")},
            {10.9, 14.7, TEXT("Ancient stones hum with quiet power.")},
            {18.3, 23.2, TEXT("This place could become a stronghold.")}};
        return Lines;
    }

    // What light does along the ground. Meters from the hearth, over time.
    static double Reach(double T)
    {
        const double S = FMath::Max(0., T - Spread);
        return 3.6 * Ease(T, Touch, Touch + 1.4) + 5.2 * S + 1.35 * S * S;
    }
    static double When(double Meters)
    {
        const double M = Meters - 3.6;
        return Spread + (-5.2 + FMath::Sqrt(5.2 * 5.2 + 4. * 1.35 * FMath::Max(0., M))) / (2. * 1.35);
    }

    // The light goes home the way it came, the farthest room first.
    double Ebb(double T) const
    {
        const double S = FMath::Clamp((T - Wane) / (Gone - .75 - Wane), 0., 1.);
        return (Longest + 1.) * (1. - .35 * S - .65 * S * S);
    }

    void Ground(FRandomStream Pick)
    {
        constexpr int Columns = 262, Lines = 235;
        // Close together near the hearth and the path, wider far away.
        auto XAt = [](int I) {
            const double U = I - 118.;
            return U * 30. + (U > 40. ? FMath::Square(U - 40.) * .48 : U < -90. ? -FMath::Square(U + 90.) * 2. : 0.);
        };
        auto YAt = [](int J) {
            const double U = J - 117.;
            return FMath::Sign(U) * (FMath::Abs(U) * 26. + FMath::Square(FMath::Max(0., FMath::Abs(U) - 30.)) * .72);
        };
        const Finish Dirt(0x7a5f43, .95, 0., .05), Clay(0x9c8058, .95, 0., .05), Leafy(0x3e3a2c, .95, 0., .06),
            Mossy(0x3d5238, .95, 0., .07), Deep(0x44683a, .94, 0., .08), Sunny(0x93a24c, .94, 0., .1),
            Straw(0xb5a55c, .94, 0., .1);
        Earth.Patch(Columns, Lines, [&](int I, int J) -> Mesh::PatchSample {
            const double X = XAt(I), Y = YAt(J), H = Height(X, Y);
            const V N(Height(X - 18., Y) - Height(X + 18., Y), Height(X, Y - 18.) - Height(X, Y + 18.), 36.);
            const double Open = Clearing(X, Y);
            const double A = .5 + .24 * sin(.0061 * X + .0047 * Y) + .17 * cos(.0137 * X - .0093 * Y) +
                             .12 * sin(.031 * X + .027 * Y);
            const Finish Meadow = Blend(Blend(Deep, Sunny, A), Straw, FMath::SmoothStep(.62, 1., A) * .7);
            const Finish Forest = Blend(Leafy, Mossy, FMath::SmoothStep(.35, .75, A));
            Finish Dye = Blend(Forest, Meadow, Open);
            const double Bend = Y + 16. * sin(.009 * X) * FMath::SmoothStep(-300., -900., X);
            const double Track = X < 60. ? 1. - FMath::SmoothStep(46., 118., FMath::Abs(Bend) + 15. * sin(.05 * X)) : 0.;
            const double Round = 1. - FMath::SmoothStep(250., 420., FMath::Sqrt(X * X + Y * Y) + 26. * sin(5. * FMath::Atan2(Y, X)));
            Dye = Blend(Dye, Blend(Dirt, Clay, A), .86 * FMath::Max(Track, .8 * Round));
            for (const Site &S : Sites)
            {
                const double D = FMath::Sqrt(FMath::Square(X - S.X) + FMath::Square(Y - S.Y)) / S.Scale;
                if (D < 76.)
                    Dye = Blend(Dye, Dirt, .7 * (1. - FMath::SmoothStep(44., 76., D)));
            }
            return {V(X, Y, H), N.GetSafeNormal(), Dye.Shade(.86 + .2 * A)};
        });
        // Grass thins out where people once walked.
        for (int I = 0; I < 15500; ++I)
        {
            const bool Close = I % 3 != 0;
            const double X = Close ? Pick.FRandRange(-1700., 1500.) : Pick.FRandRange(-1200., 5600.);
            const double Y = Close ? Pick.FRandRange(-900., 900.) : Pick.FRandRange(-3200., 3200.);
            const double Open = Clearing(X, Y), D = FMath::Sqrt(X * X + Y * Y);
            if (Open < Pick.FRand() * .9 || (X < 0. && FMath::Abs(Y) < Pick.FRandRange(58., 120.)) ||
                D < Pick.FRandRange(230., 420.))
                continue;
            const double A = .5 + .4 * sin(.0061 * X + .0047 * Y) + Pick.FRandRange(-.2, .2);
            const Finish Dye = Blend(Finish(0x5a7f3a, .93, 0., .1), Finish(0xc3b75c, .93, 0., .13), A);
            Tuft(Grass, Floor(X, Y, -2.), (Close ? 23. : 34.) * Pick.FRandRange(.6, 1.35), Dye, I);
            if (I % 23 == 0)
                for (int K = 0; K < 3; ++K)
                {
                    const V P = Floor(X + Pick.FRandRange(-30., 30.), Y + Pick.FRandRange(-30., 30.));
                    const V Head = P + Up * Pick.FRandRange(20., 38.);
                    const Finish Bloom(I % 2 ? 0xf3e2b8 : I % 5 ? 0xe8a24a : 0xb79ad8, .9, 0., .3);
                    const auto First = Grass.FirstVertex();
                    Grass.Tri(P - Side, P + Side, Head, Dye, -Ahead);
                    Grass.Oval(Head, V(3.4, 3.4, 2.4), Bloom, 6, true);
                    Grass.Breeze(First, P.Z, 40., 5.);
                }
        }
    }

    void Forest(FRandomStream Pick)
    {
        const Finish Leaves(0x2f5b46, .94, 0., .12), Warm(0x67803f, .94, 0., .16);
        // Trunks that pass between the camera and the hero, and those behind.
        const V Close[] = {{-2790, 290, 13}, {-2330, 262, 12}, {-1890, 320, 17}, {-3330, 246, 16},
                           {-1490, 372, 44}, {-1330, -330, 41}, {-3560, 330, 40}};
        for (const V &T : Close)
            Elder(Wood, Floor(T.X, T.Y), T.Z, 900., Leaves, Pick, true);
        for (int I = 0; I < 112; ++I)
        {
            const double X = Pick.FRandRange(-4300., -1050.), Y = -Pick.FRandRange(230., 3000.);
            if (Clearing(X, Y) < .3)
                Elder(Wood, Floor(X, Y), Pick.FRandRange(19., 46.), Pick.FRandRange(760., 1100.),
                      Blend(Leaves, Warm, Pick.FRand() * .7), Pick, false);
        }
        for (int I = 0; I < 40; ++I)
        {
            const double X = Pick.FRandRange(-4100., -1050.), Y = Pick.FRandRange(860., 2600.);
            if (Clearing(X, Y) < .3)
                Elder(Wood, Floor(X, Y), Pick.FRandRange(22., 48.), Pick.FRandRange(760., 1100.), Leaves, Pick, false);
        }
        for (int I = 0; I < 560; ++I)
        {
            const double X = Pick.FRandRange(-4000., -950.), Y = Pick.FRandRange(-1500., 1100.);
            if (Clearing(X, Y) > .5 || FMath::Abs(Y) < 96.)
                continue;
            const double W = Pick.FRand();
            if (W < .3)
                Terra::Outcrop(Wood, Floor(X, Y, -4.), V(1., 1.3, .7) * Pick.FRandRange(6., 30.), Finish(0x5a6058, .93, 0., .1), .7);
            else if (W < .84 || FMath::Abs(Y) < 190.)
                Fern(Wood, Floor(X, Y, -2.), Pick.FRandRange(26., 58.), Blend(Leaves, Warm, Pick.FRand()).Shade(1.2), I);
            else
            {
                const auto First = Wood.FirstVertex();
                Terra::Canopy(Wood, Floor(X, Y, 14.), V(62., 70., 48.) * Pick.FRandRange(.6, 1.2), Leaves.Shade(Pick.FRandRange(.7, 1.1)));
                Wood.Breeze(First, 0., 90., 4.);
            }
        }
        // Around the clearing. Rows behind rows, higher and paler.
        for (int I = 0; I < 1500; ++I)
        {
            const double X = Pick.FRandRange(-1700., 9200.), Y = Pick.FRandRange(-6800., 6800.);
            const double Open = Clearing(X, Y);
            const double Thin = FMath::SmoothStep(5200., 8800., FMath::Sqrt(FMath::Square(X - 2400.) + Y * Y));
            if (Open > .16 || (X < -900. && FMath::Abs(Y) < 3000.) || Pick.FRand() < .5 * Thin)
                continue;
            // Only the first rows show their needles and throw a shadow.
            const bool Front = Open > .015;
            Pine(Front ? Fringe : Backwood, Floor(X, Y, -10.), Pick.FRandRange(300., 640.) * (1. + .3 * Thin), I, .04 + .34 * Thin,
                 Front ? 18 : 10);
        }
        for (int I = 0; I < 30; ++I)
        {
            const double A = Pick.FRandRange(-2.6, 2.6), R = Pick.FRandRange(.72, .86);
            const V P = Floor(2700. + 5000. * R * cos(A), 3900. * R * sin(A), -8.);
            if (P.X > -800.)
                Pine(Fringe, P, Pick.FRandRange(170., 330.), I * 7, .02);
        }
    }

    void Stones(FRandomStream Pick)
    {
        const Finish Slab(0x827e78, .92, 0., .06), Dark(0x55585c, .93, 0., .05), Ash(0x2b2930, .97, 0., .03);
        // The hearth. A bowl of stone on a waist, cracked and grown over.
        constexpr double R[] = {92., 90., 62., 52., 50., 58., 80., 84., 82., 72., 62., 40., 0.};
        constexpr double Z[] = {-10., 12., 19., 34., 54., 66., 76., 88., 96., 97., 86., 79., 77.};
        constexpr int Sides = 40, Rows = UE_ARRAY_COUNT(R);
        auto Shape = [&](double A, int J) {
            const double Chip = 1. + .022 * sin(5. * A + J) + .017 * sin(11. * A - 2. * J) - (J > 5 && J < 10 ? .05 * exp(-FMath::Square((A - 4.4) * 5.)) : 0.);
            return V(cos(A) * R[J] * Chip, sin(A) * R[J] * Chip, Z[J] + 1.5 * sin(3. * A + J));
        };
        Hearth.Patch(Sides + 1, Rows, [&](int I, int J) -> Mesh::PatchSample {
            const double A = (I % Sides) * Tau / Sides;
            const V P = Shape(A, J);
            const V Out(cos(A), sin(A), 0.);
            const V Rise = Shape(A, FMath::Min(J + 1, Rows - 1)) - Shape(A, FMath::Max(J - 1, 0));
            const V N = J == Rows - 1 ? Up : (Out * Rise.Z - Up * (Rise | Out)).GetSafeNormal(1.e-9, Up);
            const double Worn = .5 + .5 * sin(7. * A + J * 1.9);
            Finish Dye = Blend(Slab, Dark, J < 3 ? .5 : J < 6 ? .4 : .1 + .2 * Worn);
            if (J >= 10)
                Dye = Ash;
            else if (J < 4 || J == 8)
                Dye = Blend(Dye, Finish(0x5f7a42, .95, 0., .1), .62 * FMath::SmoothStep(.2, .9, Worn) * (J == 8 ? .8 : 1.));
            return {P, N, Dye.Shade(J == 8 || J == 9 ? 1.16 : .92)};
        });
        for (int I = 0; I < 5; ++I)
        {
            const double A = I * 1.26 + .4;
            const V Out(cos(A), sin(A), 0.);
            Terra::Limb(Hearth, Out * 44. + Up * 84., Out * 14. + Up * 96., Out * -26. + Up * 90., 7.5, 6., Finish(0x2f2627, .95, 0., .03));
        }
        // Slabs of the old floor, sunk at the edges.
        for (int K = 0; K < 4; ++K)
        {
            const int Count = 11 + 6 * K;
            for (int I = 0; I < Count; ++I)
            {
                const double A = (I + .5 * (K % 2)) * Tau / Count, D = 138. + 66. * K;
                if (Pick.FRand() < .12 + .16 * K)
                    continue;
                const V P(cos(A) * D, sin(A) * D, 1.6 - 1.2 * K + Pick.FRandRange(-.9, .7));
                Terra::Outcrop(Rock, P - Up * 6.5, V(30., D * UE_DOUBLE_PI / Count * .84, 8.) * Pick.FRandRange(.88, 1.02),
                               Blend(Slab, Dark, Pick.FRand() * .5), .35);
            }
        }
        const Finish Blue(0x8fe9ff, 1., 0., 1.6), Gold(0xffc56a, 1., 0., 1.7);
        // The mark for home on the front of the bowl, others around its lip.
        for (int I = 0; I < 14; ++I)
        {
            const double A = I * Tau / 14. + UE_DOUBLE_PI;
            const V Out(cos(A), sin(A), 0.), Over(-sin(A), cos(A), 0.);
            Carve(Ring, I ? 1 + I % 8 : 0, Out * 85.5 + Up * 85., Over * 6.4, Up * 7.6, 1.15,
                  .15 + 1.5 * FMath::Min(I, 14 - I) / 7., Blue);
        }
        Carve(Ring, 0, V(-168., 0., 3.4), V(0., 40., 0.), V(52., 0., 0.), 4.6, .5, Blue);
        // A ring on the ground, and marks between it and the next.
        for (double D : {246., 262., 352.})
            for (int I = 0; I < 72; ++I)
            {
                const double A = I * Tau / 72., B = (I + 1) * Tau / 72.;
                const V P(cos(A) * D, sin(A) * D, 4.2), Q(cos(B) * D, sin(B) * D, 4.2);
                const double W = D < 250. ? 3.2 : D < 300. ? 1.5 : 2.4;
                const double At = 1.7 + (D - 246.) * .012;
                Ring.Ribbon(P, Q, P.GetSafeNormal2D() * W, Q.GetSafeNormal2D() * W, At, At, Blue);
                Finish Soft = Blue;
                Soft.Glow = .15;
                Ring.Ribbon(P, Q, P.GetSafeNormal2D() * W * 6., Q.GetSafeNormal2D() * W * 6., At, At, Soft);
            }
        for (int I = 0; I < 16; ++I)
        {
            const double A = (I + .5) * Tau / 16.;
            const V Out(cos(A), sin(A), 0.), Over(-sin(A), cos(A), 0.);
            Carve(Ring, 1 + (I * 5) % 8, Out * 307. + Up * 4.2, Over * 13., Out * 22., 2.3, 2.3, Blue);
        }
        // Standing stones around the hearth, and one by every old foundation.
        const V Circle[] = {{-250, -520, 300}, {180, -590, 345}, {540, -330, 270}, {585, 300, 315},
                            {240, 600, 362}, {-215, 545, 286}};
        int Index = 0;
        for (const V &C : Circle)
        {
            const double Heading = FMath::RadiansToDegrees(FMath::Atan2(-C.Y, -C.X)) + 9. * sin(Index * 2.);
            const Megalith S = Stand(Rock, Floor(C.X, C.Y), Heading, C.Z, 62. + 9. * sin(Index * 1.7), .05 * sin(Index * 2.6 + 1.), Slab);
            for (int K = 0; K < 3; ++K)
                Carve(Marks, 1 + (Index * 3 + K * 2) % 8, S.Face(C.Z * (.72 - .22 * K)), S.Over * 19., (Up + S.Over * S.Tilt) * 25., 3.,
                      4.3 + K * .55 + .22 * Index, Blue);
            ++Index;
        }
        for (int I = 0; I < Rooms; ++I)
        {
            const Site &S = Sites[I];
            const double Radius = 53. * S.Scale;
            const double Home = FMath::Atan2(-S.Y, -260. - S.X);
            for (int K = 0; K < 26; ++K)
            {
                const double A = K * Tau / 26. + Pick.FRandRange(-.05, .05);
                if (Pick.FRand() < .24)
                    continue;
                const double Tall = Pick.FRandRange(18., 52.) * (Pick.FRand() < .16 ? 2.1 : 1.);
                Terra::Outcrop(Rock, Floor(S.X + cos(A) * Radius, S.Y + sin(A) * Radius, Tall * .2),
                               V(Pick.FRandRange(26., 44.), Pick.FRandRange(40., 58.), Tall), Blend(Slab, Dark, Pick.FRand() * .6), .6);
            }
            const V Post = Floor(S.X + cos(Home + .42) * Radius * 1.12, S.Y + sin(Home + .42) * Radius * 1.12);
            const double Tall = Pick.FRandRange(170., 245.) * (I == 13 ? 1.8 : 1.);
            const Megalith M = Stand(Rock, Post, FMath::RadiansToDegrees(Home), Tall, 40. * (I == 13 ? 1.6 : 1.), Pick.FRandRange(-.11, .11), Slab);
            Carve(Marks, I ? 1 + I % 8 : 0, M.Face(Tall * .62), M.Over * 16. * (I == 13 ? 1.7 : 1.), Up * 23. * (I == 13 ? 1.7 : 1.), 3.2,
                  Reached[I] - .4, Gold);
        }
    }

    // The tree of rooms, drawn on the ground from the hearth.
    void Lines(FRandomStream Pick)
    {
        const Finish Gold(0xffb95c, 1., 0., 1.9), Soft(0xff9a3c, 1., 0., .3);
        auto Lane = [&](V A, V B, double Start, double Sway) {
            const int Steps = FMath::Max(6, int((B - A).Size2D() / 42.));
            const V Over = ((B - A).GetSafeNormal2D() ^ Up);
            double D = Start;
            V Last = V::ZeroVector, LastSide = Over;
            for (int I = 0; I <= Steps; ++I)
            {
                const double T = I / double(Steps);
                const V Flat = FMath::Lerp(A, B, T) + Over * (Sway * sin(UE_DOUBLE_PI * T) + 13. * sin(T * 9. + Sway));
                const V P = Floor(Flat.X, Flat.Y, 12.);
                if (I)
                {
                    const V Now = ((P - Last).GetSafeNormal2D() ^ Up);
                    const double Next = D + (P - Last).Size() * .01;
                    Paths.Ribbon(Last, P, LastSide * 13., Now * 13., D, Next, Gold);
                    Paths.Ribbon(Last - Up * 2., P - Up * 2., LastSide * 95., Now * 95., D, Next, Soft);
                    D = Next;
                    LastSide = Now;
                }
                Last = P;
            }
            return D;
        };
        for (int I = 0; I < Rooms; ++I)
        {
            const Site &S = Sites[I];
            const V End(S.X, S.Y, 0.);
            Reached[I] = 0.;
            for (int From : S.From)
            {
                if (From < 0 && I)
                    continue;
                if (From < 0 && Reached[I] > 0.)
                    continue;
                const V Origin = I ? V(Sites[From].X, Sites[From].Y, 0.) : V::ZeroVector;
                const V Dir = (End - Origin).GetSafeNormal2D();
                const V A = Origin + Dir * (I ? 50. * Sites[From].Scale : 352.), B = End - Dir * (54. * S.Scale);
                const double Start = I ? Reached[From] + .5 : 3.6;
                Reached[I] = FMath::Max(Reached[I], Lane(A, B, Start, Pick.FRandRange(-90., 90.)));
            }
            Grown[I] = When(Reached[I]);
            Longest = FMath::Max(Longest, Reached[I]);
        }
        Strike = Grown[13] + 1.8;
        for (int I = 0; I < Rooms; ++I)
            for (Left[I] = Wane; Ebb(Left[I]) > Reached[I]; Left[I] += .02)
            {
            }
    }

    void Heavens()
    {
        const double Sun = FMath::DegreesToRadians(-70.);
        Vault.Patch(73, 25, [&](int I, int J) -> Mesh::PatchSample {
            const double A = I * Tau / 72., E = FMath::DegreesToRadians(-9. + 99. * FMath::Pow(J / 24., 1.35));
            const V N(cos(A) * cos(E), sin(A) * cos(E), sin(E));
            const double Near = .5 + .5 * cos(A - Sun);
            const double Low = exp(-FMath::Max(0., sin(E)) * 5.6), Mid = exp(-FMath::Max(0., sin(E)) * 2.6);
            Finish Dye = Blend(Finish(0x124fb4, 1., 0., .62), Finish(0x63b2d2, 1., 0., .7), Mid);
            Dye = Blend(Dye, Finish(0xf5824e, 1., 0., .72), Low * (.5 + .35 * Near));
            Dye = Blend(Dye, Finish(0xff9a26, 1., 0., 1.05), Low * Near * Near * .9);
            Dye = Blend(Dye, Finish(0xffe6a8, 1., 0., 1.2), FMath::Pow(Near, 9.) * Low * .9);
            return {N * 42000., -N, Dye};
        });
        for (int I = 0; I < 11; ++I)
        {
            const double Y = -21000. + 4100. * I + 900. * sin(I * 2.3);
            Terra::Cloudbank(Vault, V(33000. - 900. * (I % 3), Y, 7200. + 2600. * sin(I * 1.9)), 3600. + 900. * cos(I * 1.3), 1700. + 500. * sin(I * 3.1),
                             I * 1.7, Finish(0xb58f9e, 1., 0., .6), Finish(0xffd9a0, 1., 0., .95));
        }
        Range(Hills, 31000., 4300., 4600., Finish(0xc99f8e, 1., 0., .5), Finish(0x6f86bd, 1., 0., .5), 3);
        Range(Hills, 23000., 2500., 3000., Finish(0x86a196, 1., 0., .36), Finish(0x4a6d9c, 1., 0., .34), 8);
        Range(Hills, 15500., 1500., 1300., Finish(0x5e8068, 1., 0., .28), Finish(0x47695f, 1., 0., .24), 5);
    }

    void Air(FRandomStream Pick)
    {
        // Low sun through the trunks, seen from the other side of the path.
        const V Fall = V(-.34, 0., -1.).GetSafeNormal();
        for (int I = 0; I < 34; ++I)
        {
            const double X = Pick.FRandRange(-3900., -1100.), Y = -Pick.FRandRange(90., 1500.);
            const double Tall = Pick.FRandRange(420., 640.);
            Rays.Glow(V(X, Y, 330.), Ahead * Pick.FRandRange(26., 105.), Fall * Tall,
                      Finish(I % 3 ? 0xffc983 : 0xffe3ae, 1., 0., Pick.FRandRange(.08, .26)));
        }
        for (int I = 0; I < 9; ++I)
            Rays.Glow(V(-3700. + 340. * I, -1100. - 230. * (I % 3), 190.), Ahead * 900., Up * 330., Finish(0xf0b070, 1., 0., .13));
        Rays.Glow(V(-2050., -2600., 520.), Ahead * 1900., Up * 900., Finish(0xffc27a, 1., 0., .5));
        Rays.Glow(V(-1650., -2500., 480.), Ahead * 700., Up * 520., Finish(0xffe2a8, 1., 0., .7));
        // The clearing glows at the end of the path, and mist lies in it.
        for (int I = 0; I < 3; ++I)
            Glade.Glow(V(-700. + 420. * I, 0., 330.), Side * (820. + 240. * I), Up * (430. + 90. * I), Finish(0xffd596, 1., 0., .055));
        for (int I = 0; I < 16; ++I)
        {
            const V P = Floor(Pick.FRandRange(900., 6200.), Pick.FRandRange(-3000., 3000.), 60.);
            Glade.Glow(P, Side * Pick.FRandRange(600., 1300.), Up * Pick.FRandRange(90., 190.), Finish(0xf6cf9a, 1., 0., .03));
        }
        Glade.Glow(V(21000., -13500., 3300.), V(5200., 8400., 0.), Up * 7600., Finish(0xffc478, 1., 0., .62));
        Glade.Glow(V(21000., -13500., 3000.), V(1700., 2700., 0.), Up * 2500., Finish(0xffecc0, 1., 0., .9));
    }

    // A ring of light over the whole meadow, ahead of everything that rises.
    void Wash()
    {
        const Finish Gold(0xffb45a, 1., 0., .62);
        constexpr int Around = 120, Out = 66;
        auto At = [](int I, int J) {
            const double A = I * Tau / Around, D = 400. + 96. * J;
            const double X = cos(A) * D, Y = sin(A) * D;
            return Floor(X, Y, 9.);
        };
        for (int J = 0; J < Out; ++J)
            for (int I = 0; I < Around; ++I)
            {
                const V A = At(I, J), B = At(I + 1, J), C = At(I, J + 1), D = At(I + 1, J + 1);
                if (FMath::Min(Clearing(A.X, A.Y), Clearing(D.X, D.Y)) < .25)
                    continue;
                Sweep.Shell(A, B, C, D, 4. + .96 * J, 4.96 + .96 * J, Gold);
            }
    }

    void Buildings(FRandomStream Pick)
    {
        for (int I = 0; I < Rooms; ++I)
        {
            const auto Room = MakeShared<FJsonObject>();
            Room->SetStringField(TEXT("id"), Sites[I].Room);
            Room->SetNumberField(TEXT("tier"), 3);
            Room->SetNumberField(TEXT("index"), I);
            ::Hearth::Structure(Hall[I], Room, &Vents[I]);
            // Places on the roofs where the light breaks away later.
            for (int K = 0; K < 26; ++K)
            {
                const double A = Pick.FRand() * Tau, R = Sites[I].Scale * Pick.FRandRange(4., 46.);
                Perches.Add(Floor(Sites[I].X + cos(A) * R, Sites[I].Y + sin(A) * R, Sites[I].Scale * Pick.FRandRange(6., 95.)));
            }
        }
    }
    void Music()
    {
        HavenCues Cue{{}, {}, {}, Clear, Touch, Spread, Strike, Wane, Kindle};
        Actor Before, Now;
        for (double T = 0.; T < Touch; T += .005)
        {
            Tread(T, Now);
            // A boot lands at every half of a full stride.
            if (T > 0. && Now.Walk > .02 && FMath::FloorToInt(Now.Steps * 2.) > FMath::FloorToInt(Before.Steps * 2.) &&
                FMath::Abs(Now.Steps - Before.Steps) < .1)
                Cue.Steps.Add(T);
            Before = Now;
        }
        TArray<int> Order;
        for (int I = 0; I < Rooms; ++I)
            Order.Add(I);
        Order.Sort([this](int A, int B) { return Grown[A] < Grown[B]; });
        for (int I : Order)
        {
            Cue.Rooms.Add(Grown[I]);
            Cue.Sides.Add(FMath::Clamp(Sites[I].Y / 2600., -.8, .8));
        }
        HavenScore(Sound, Rest + 3.2, Cue);
    }

    void Draft() override
    {
        Letters();
        Lines(FRandomStream(7741));
        // Everything else only needs to know when the light gets where.
        const TFunction<void()> Work[] = {[this] { Music(); },
                                          [this] { Ground(FRandomStream(7742)); },
                                          [this] { Forest(FRandomStream(7743)); },
                                          [this] { Stones(FRandomStream(7744)); },
                                          [this] { Buildings(FRandomStream(7745)); },
                                          [this] {
                                              Wash();
                                              Heavens();
                                              Air(FRandomStream(7746));
                                          }};
        ParallelFor(UE_ARRAY_COUNT(Work), [&](int I) { Work[I](); }, EParallelForFlags::Unbalanced);
    }

    void Raise(Set &Stage) override
    {
        using EPaint = Set::EPaint;
        const auto Here = FTransform::Identity;
        Stage.Put(Earth, EPaint::Living, true, Here);
        Stage.Put(Grass, EPaint::Living, false, Here);
        Wild.Add(Stage.Put(Wood, EPaint::Living, true, Here));
        Stage.Put(Fringe, EPaint::Living, true, Here);
        Stage.Put(Backwood, EPaint::Living, false, Here);
        Stage.Put(Rock, EPaint::Solid, true, Here);
        Stage.Put(Hearth, EPaint::Solid, true, Here);
        Stage.Put(Vault, EPaint::Solid, false, Here);
        Stage.Put(Hills, EPaint::Solid, false, Here);
        Shafts = Stage.Put(Rays, EPaint::Glow, false, Here);
        Haze = Stage.Put(Glade, EPaint::Glow, false, Here);
        RingLight = Stage.Skin(Stage.Put(Ring, EPaint::Trail, false, Here));
        PathLight = Stage.Skin(Stage.Put(Paths, EPaint::Trail, false, Here));
        MarkLight = Stage.Skin(Stage.Put(Marks, EPaint::Trail, false, Here));
        for (int I = 0; I < Rooms; ++I)
        {
            const Site &S = Sites[I];
            const double Home = FMath::RadiansToDegrees(FMath::Atan2(S.Y, S.X + 900.));
            Places[I] = FTransform(FRotator(0., Home * .8, 0.), Floor(S.X, S.Y, -6.), V(S.Scale));
            auto *Part = Stage.Put(Hall[I], EPaint::Vision, true, Places[I]);
            Dreams.Add(Part);
            DreamSkin.Add(Stage.Skin(Part));
            DreamSkin.Last()->SetScalarParameterValue(TEXT("Lamps"), .3f);
        }
        Mesh Blank(false);
        Fire = Stage.Put(Blank, EPaint::Flame, false, Here);
        FireSkin = Stage.Skin(Fire);
        Smoke = Stage.Put(Blank, EPaint::Smoke, false, Here);
        Storm = Stage.Put(Blank, EPaint::Trail, false, Here);
        StormLight = Stage.Skin(Storm);
        StormLight->SetScalarParameterValue(TEXT("Reach"), 1000.f);
        SweepLight = Stage.Skin(Stage.Put(Sweep, EPaint::Trail, false, Here));
        Embers = Stage.Put(Blank, EPaint::Glow, false, Here);
        Flock = Stage.Put(Blank, EPaint::Solid, false, Here);
        HearthLamp = Stage.Lamp(V(-20., 0., 150.), 1500., FLinearColor(.45f, .85f, 1.f), true);
        FaceLamp = Stage.Lamp(V(120., -60., 210.), 520., FLinearColor(1.f, .62f, .25f), false);
        for (int I = 0; I < 3; ++I)
            HallLamp[I] = Stage.Lamp(Floor(620. + 1450. * I, I % 2 ? 180. : -120., 760.), 2600., FLinearColor(1.f, .6f, .24f), false);
        ForgeLamp = Stage.Lamp(Floor(4450., -60., 900.), 5200., FLinearColor(.75f, .55f, 1.f), false);
    }

    // How much of each room stands in the light at this time.
    void Vision(double T)
    {
        for (int I = 0; I < Rooms; ++I)
        {
            const double Age = T - Grown[I], Tall = Sites[I].Scale * 152.;
            const double Base = Floor(Sites[I].X, Sites[I].Y).Z;
            const double Climb = Ease(Age, -.05, I == 13 ? 2.3 : 1.7) * (1. - Ease(T, Left[I] - .1, Left[I] + .75));
            Dreams[I]->SetVisibility(Age > -.1 && Climb > 0.);
            DreamSkin[I]->SetScalarParameterValue(TEXT("Height"), Base - 90. + Climb * (Tall + 230.));
            DreamSkin[I]->SetScalarParameterValue(TEXT("Dream"), FMath::Max(1. - Ease(Age, 1., 3.1), Ease(T, Left[I] - .7, Left[I] + .1)));
            DreamSkin[I]->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
        }
    }

    // Sparks around whatever is growing, and the whole vision when it lets go.
    void Sparks(double T, const Shot &Out)
    {
        Mesh M(false);
        const V Sight = (Out.Camera.Target - Out.Camera.Eye).GetSafeNormal();
        const V Wide = (Up ^ Sight).GetSafeNormal(), Tall = Sight ^ Wide;
        auto Mote = [&](V P, double Size, uint32 Dye, double Glow) {
            if (Glow > .01 && ((P - Out.Camera.Eye) | Sight) > 40.)
                M.Glow(P, Wide * Size, Tall * Size, Finish(Dye, 1., 0., Glow));
        };
        FRandomStream Pick(99);
        for (int I = 0; I < Perches.Num(); ++I)
        {
            const V Home = Perches[I];
            const double Born = Grown[I / 26] + Pick.FRandRange(0., 1.9), A = Pick.FRandRange(0., Tau);
            const double Late = Left[I / 26] + Pick.FRandRange(-.1, .7), Life = Pick.FRandRange(1.4, 2.6);
            const double Size = Pick.FRandRange(5., 13.);
            for (const double Start : {Born, Late, Late + .3})
            {
                const double Age = T - Start, U = Age / Life;
                if (Age < 0. || U > 1.)
                    continue;
                const double Lift = Start > Wane ? 120. : 70.;
                const V Drift(34. * sin(Age * 1.7 + A) + 26. * Age, 38. * cos(Age * 1.3 + A), Lift * Age + 16. * Age * Age);
                Mote(Home + Drift, Size * (1. - .5 * U), I % 4 ? 0xffb347 : 0xffe7ad, 2.4 * sin(UE_DOUBLE_PI * FMath::Sqrt(U)));
            }
        }
        // Blue motes rise off the bowl while it hums. Later the fire has its own.
        for (int I = 0; I < 90; ++I)
        {
            const double A = Pick.FRandRange(0., Tau), R = Pick.FRandRange(60., 330.), Life = Pick.FRandRange(1.8, 3.4);
            const double Age = FMath::Fmod(T + Pick.FRandRange(0., 9.), Life), U = Age / Life;
            const double On = Ease(T, Touch + .3, Touch + 1.8) * (1. - Ease(T, Kindle, Rest));
            Mote(V(cos(A + .25 * Age) * R, sin(A + .25 * Age) * R, 8. + 74. * Age), 2.6 + 1.7 * sin(I), 0x9deaff, 1.5 * On * sin(UE_DOUBLE_PI * U));
        }
        const double Burning = Ease(T, Kindle, Kindle + .7);
        // Dust in the sun under the trees.
        for (int I = 0; I < 130; ++I)
        {
            const V P(Pick.FRandRange(-3300., -900.), Pick.FRandRange(-700., 420.), Pick.FRandRange(20., 330.));
            const double A = Pick.FRandRange(0., Tau);
            Mote(P + V(22. * sin(.6 * T + A), 16. * cos(.5 * T + A), 13. * sin(.8 * T + 2. * A)), 1.3 + sin(I) * .5, 0xffdd9f,
                 .75 * (1. - Ease(T, 10., 11.)) * (.5 + .5 * sin(T * 1.4 + A)));
        }
        // The sword throws sparks where the sky has touched it.
        for (int I = 0; I < 120; ++I)
        {
            const double Life = Pick.FRandRange(.7, 1.9), A = Pick.FRandRange(0., Tau), Fast = Pick.FRandRange(150., 720.), Rise = Pick.FRandRange(60., 760.);
            const double Age = T - Strike - .02, U = Age / Life;
            if (U > 0. && U < 1.)
                Mote(Places[13].TransformPosition(V(0., 0., 80.)) + V(cos(A) * Fast * Age, sin(A) * Fast * Age, Rise * Age - 620. * Age * Age), 13. * (1. - .7 * U),
                     I % 3 ? 0xbcd8ff : 0xffe2a0, 4. * (1. - U));
        }
        // Fireflies come out when the day is over.
        for (int I = 0; I < 150; ++I)
        {
            const V P = Floor(Pick.FRandRange(-900., 1500.), Pick.FRandRange(-1700., 420.), Pick.FRandRange(14., 150.));
            const double A = Pick.FRandRange(0., Tau), Pace = Pick.FRandRange(.5, 1.1);
            const double Blink = FMath::Pow(.5 + .5 * sin(T * 1.9 * Pace + 3. * A), 3.);
            Mote(P + V(34. * sin(Pace * T + A), 30. * cos(.8 * Pace * T + 2. * A), 15. * sin(1.3 * Pace * T + A)), 3.4, 0xd8f07a, 1.9 * Blink * Ease(T, Gone, Kindle + .4));
        }
        const double Hum = Ease(T, Touch, Touch + 1.2) * (1. - Burning);
        Mote(V(0., 0., 92.), 190., 0x5fcdf2, .2 * Hum * (1. + .12 * sin(T * 4.)));
        Clouds(T, Out, M);
        M.Apply(Embers, Embers->GetMaterial(0));
    }

    void Flames(double T, const Shot &Out)
    {
        // It leaps up and then settles.
        const double On = Ease(T, Kindle, Kindle + .4) * (1. + .5 * Swell(T, Kindle, Kindle + .25, Kindle + .3, Kindle + 1.2));
        Mesh M(false);
        if (On > .02)
        {
            const V Sight = (Out.Camera.Target - Out.Camera.Eye).GetSafeNormal2D(), Wide = (Up ^ Sight).GetSafeNormal();
            // Low tongues around the bowl, behind and before the great one.
            for (const auto &[Aside, Fore, Tall, Half] : {TTuple<double, double, double, double>{4., 26., 52., 40.}, {-26., 14., 42., 30.}, {28., 9., 38., 28.}, {0., 0., 80., 56.},
                                                          {-15., -14., 36., 28.}, {17., -17., 42., 30.}})
            {
                Finish Dye(0xffffff, 1., 0., FMath::Min(1., On * 1.4));
                M.Puff(V(0., 0., 74. + Tall * On) + Wide * Aside + Sight * Fore, Wide * (Half * FMath::Sqrt(On)), Up * (Tall * On), Dye.Color, Dye.Glow, Aside * .37 + Fore * .11);
            }
        }
        M.Apply(Fire, Fire->GetMaterial(0));
        FireSkin->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
    }

    // What rises with the rooms: earth at their feet, and later their smoke.
    void Clouds(double T, const Shot &Out, Mesh &Light)
    {
        Mesh M(false);
        const V Sight = (Out.Camera.Target - Out.Camera.Eye).GetSafeNormal();
        const V Wide = (Up ^ Sight).GetSafeNormal(), Tall = Sight ^ Wide;
        FRandomStream Pick(311);
        for (int I = 0; I < Rooms; ++I)
        {
            const double S = Sites[I].Scale, Age = T - Grown[I];
            const double Live = Ease(Age, 1.5, 2.6) * (1. - Ease(T, Left[I] - .9, Left[I]));
            for (const auto &From : Vents[I])
                ::Hearth::Exhale(M, Light, From, Places[I], T, Wide, Tall, Live);
            // A shaft of light opens over the place before anything stands.
            const double Beam = Swell(Age, -.35, .25, .7, 1.9) + .55 * Swell(T, Left[I] - .4, Left[I] + .1, Left[I] + .2, Left[I] + 1.1);
            const V Foot = Floor(Sites[I].X, Sites[I].Y);
            if (Beam > .01)
            {
                Light.Glow(Foot + Up * (S * 60.), Wide * (S * 62.), Up * (S * 230.), Finish(0xffb256, 1., 0., .34 * Beam));
                Light.Glow(Foot + Up * (S * 60.), Wide * (S * 17.), Up * (S * 260.), Finish(0xffe3a8, 1., 0., .5 * Beam));
                Light.Glow(Foot + Up * (S * 5.), Wide * (S * 96.), Up * (S * 17.), Finish(0xffc470, 1., 0., .8 * Beam));
            }
            for (int K = 0; K < 30; ++K)
            {
                const double Start = Pick.FRandRange(0., 1.1), Life = Pick.FRandRange(1.5, 2.6), A = Pick.FRandRange(0., Tau), Mark = Pick.FRand();
                const double U = (Age - Start) / Life;
                if (U <= 0. || U >= 1.)
                    continue;
                const double D = S * (47. + 27. * FMath::Sqrt(U)), R = S * (6. + 17. * FMath::Sqrt(U)) * (.7 + .6 * Mark);
                const V P = Floor(Sites[I].X + cos(A) * D, Sites[I].Y + sin(A) * D, S * (3. + 13. * U * (.5 + Mark)));
                const double Turned = Mark * 6. + U * (Mark - .5);
                M.Puff(P, (Wide * cos(Turned) + Tall * sin(Turned)) * R, (Tall * cos(Turned) - Wide * sin(Turned)) * R,
                       FMath::Lerp(FLinearColor(.95f, .56f, .22f), FLinearColor(.42f, .33f, .25f), float(FMath::Min(1., U * 1.6))),
                       .55 * FMath::SmoothStep(0., .12, U) * FMath::Square(1. - U), Mark * 9.);
            }
        }
        // The last fire has smoke of its own.
        ::Hearth::Exhale(M, Light, {::Hearth::Vent::EKind::Fire, V(0., 0., 92.), 46.}, FTransform::Identity, T, Wide, Tall, Ease(T, Kindle, Kindle + .7));
        ::Hearth::Exhale(M, Light, {::Hearth::Vent::EKind::Smoke, V(0., 0., 175.), 17.}, FTransform::Identity, T, Wide, Tall, .6 * Ease(T, Kindle + .3, Kindle + 1.4));
        M.Apply(Smoke, Smoke->GetMaterial(0));
    }

    // Light at the forge. Each stroke of the bolt takes its own way down.
    double Flash(double T) const
    {
        const double Age = T - Strike;
        double Power = 0.;
        for (const auto &[At, Much] : {TPair<double, double>{0., 1.}, {.1, .55}, {.24, .85}, {.52, .3}})
            if (Age >= At)
                Power = FMath::Max(Power, Much * exp(-(Age - At) * 9.));
        return Power;
    }
    void Lightning(double T, const Shot &Out)
    {
        Mesh M(false);
        const double Power = Flash(T);
        if (Power > .02)
        {
            const V Hilt = Places[13].TransformPosition(V(0., 0., 88.)), Sight = Hilt - Out.Camera.Eye;
            const int Stroke = T - Strike < .1 ? 0 : T - Strike < .24 ? 1 : T - Strike < .52 ? 2 : 3;
            FRandomStream Pick(870 + Stroke);
            const Finish Core(0xe9f6ff, 1., 0., 5.), Halo(0x7f9dff, 1., 0., .7);
            TFunction<void(V, V, double, int)> Fork = [&](V From, V To, double Thick, int Depth) {
                const V Along = To - From, Over = (Along ^ Sight).GetSafeNormal(), Deep = (Along ^ Over).GetSafeNormal();
                const int Steps = Depth ? 7 : 17;
                V Last = From;
                for (int I = 1; I <= Steps; ++I)
                {
                    const double U = I / double(Steps), Wild = I == Steps && !Depth ? 0. : Along.Size() * (Depth ? .06 : .034);
                    const V P = From + Along * U + Over * Pick.FRandRange(-Wild, Wild) + Deep * Pick.FRandRange(-Wild, Wild);
                    const V Edge = ((P - Last) ^ Sight).GetSafeNormal();
                    const double W = Thick * (Depth ? 1. - .8 * U : 1.);
                    M.Ribbon(Last, P, Edge * W, Edge * W, 0., 0., Core);
                    M.Ribbon(Last, P, Edge * (W * 9.), Edge * (W * 9.), 0., 0., Halo);
                    if (Depth < 2 && I > 2 && I < Steps && Pick.FRand() < (Depth ? .2 : .42))
                        Fork(P, P + (Along.GetSafeNormal() + Over * Pick.FRandRange(-1.1, 1.1)).GetSafeNormal() * Along.Size() * (Depth ? .3 : Pick.FRandRange(.12, .3)), W * .5, Depth + 1);
                    Last = P;
                }
            };
            Fork(Hilt + V(900., -700. + 500. * Stroke, 5200.), Hilt, 15., 0);
        }
        M.Apply(Storm, Storm->GetMaterial(0));
        StormLight->SetScalarParameterValue(TEXT("Power"), Power);
        StormLight->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
    }

    // Birds leave the trees when the light runs up the hill.
    void Birds(double T)
    {
        Mesh M(false);
        for (int I = 0; I < 23; ++I)
        {
            const double Age = T - (I < 9 ? 6.6 : Spread + 1.5) - .09 * I;
            if (Age < 0. || Age > 9.)
                continue;
            const double West = I < 9 ? -1. : 1.;
            const V P(1700. + 210. * Age + 90. * (I % 5), West * (1500. + 65. * (I % 7)) - West * 330. * Age + 40. * sin(Age * 1.3 + I),
                      900. + 170. * Age + 70. * sin(I * 2.) + 26. * sin(Age * 2. + I));
            const V Dir = V(210., -West * 330., 120.).GetSafeNormal(), Over = (Dir ^ Up).GetSafeNormal();
            const double Flap = sin(Age * (11. + I % 3) + I), S = 25.;
            const Finish Ink(0x2c3440, 1., 0., .08);
            for (int K : {-1, 1})
            {
                const V Mid = P + Over * (K * S * .8) + Up * (S * .5 * Flap), Tip = P + Over * (K * S * 1.7) + Up * (S * .8 * Flap) - Dir * (S * .5);
                M.Tri(P + Dir * (S * .35), Mid, P - Dir * (S * .4), Ink, Up);
                M.Tri(P + Dir * (S * .2), Tip, Mid - Dir * (S * .3), Ink, Up);
            }
        }
        M.Apply(Flock, Flock->GetMaterial(0));
    }

    // Where the hero is on the path. Each walk ends on its spot with a full
    // stride and a slower last step.
    static void Tread(double T, Actor &Hero)
    {
        constexpr double Pace = 132.;
        auto WalkTo = [&](double Stop, double Arrive, double Brake) {
            const double Yet = FMath::Max(0., Arrive - T);
            const double Gone = Yet >= Brake ? Pace * (Yet - Brake * .5) : Pace * Yet * Yet / Brake * .5;
            Hero.Feet = V(Stop - Gone, 0., 0.);
            Hero.Steps = 100. - Gone / Actor::StepLength;
            Hero.Walk = Ease(Yet, 0., Brake * .8);
        };
        if (T < Clear)
        {
            Hero.Feet = V(-3060. + Pace * T, 0., 0.);
            Hero.Steps = T * Pace / Actor::StepLength;
            Hero.Walk = 1.;
        }
        else if (T < Near)
            WalkTo(-830., 8.6, 1.);
        else
            WalkTo(-128., 11.5, .9);
    }

    void Play(double T, Shot &Out) override
    {
        const bool Away = T < 0.;
        const double Held = -T;
        T = FMath::Max(T, 0.);
        const double Sway = .8 * sin(T * .9) + .5 * sin(T * 1.7);
        Actor &Hero = Out.Hero;
        Lens &Cam = Out.Camera;
        Mood &Light = Out.Light;
        Tread(T, Hero);
        const double Hum = Ease(T, Touch, Touch + 1.3);
        const double Glory = Swell(T, Spread + .6, Spread + 4.2, Wane, Wane + 1.8);
        const double Warm = Ease(T, Kindle, Kindle + .8);
        if (Away)
        {
            // The path through the wood, with nobody on it yet.
            Out.Cut = 7;
            Hero = {};
            Hero.Feet = V(-9000., 0., 0.);
            const double On = 1. - exp(-Held / 40.);
            Cam.Eye = V(-3150. + 420. * On, 60., 128. + .8 * sin(Held * .9));
            Cam.Target = V(-600., -40., 190.);
            Cam.View = 48.;
            Cam.Stop = 8.;
            Light.SunYaw = 84.;
            Light.SunPitch = -24.;
            Light.Sun = 6.4;
            Light.Sky = 1.05;
            Light.Bloom = .7;
        }
        else if (T < Clear)
        {
            Out.Cut = 1;
            Hero.Look = -11. * Swell(T, 1.6, 2.6, 4., 5.);
            Hero.Nod = -3.;
            const double S = T / 5.3;
            Cam.Eye = V(Hero.Feet.X - 60. + 170. * S, 690. - 70. * S, 104. + Sway);
            Cam.Target = V(Hero.Feet.X + 80. + 70. * S, 0., 132.);
            Cam.View = 54.;
            Cam.Stop = 2.2;
            Light.SunYaw = 84.;
            Light.SunPitch = -24.;
            Light.Sun = 6.4;
            Light.Air = FLinearColor(.36f, .36f, .3f);
            Light.Veil = 700.;
            Light.Density = .1;
            Light.Haze = .5;
            Light.Face = 1.15;
            Light.Rim = 7.;
            Light.Fill = 2.;
            Light.Sky = 1.05;
            Light.Bloom = .55;
        }
        else if (T < Near)
        {
            Out.Cut = 2;
            const double S = Ease(T, 5.3, 9.9);
            Hero.Stow = Ease(T, 8.5, 9.7);
            Hero.Look = 13. * Swell(T, 7.4, 8.3, 9., 10.) - 9. * Ease(T, 9.2, 10.2);
            Hero.Nod = -5. * Ease(T, 7., 8.);
            Cam.Eye = FMath::Lerp(V(-1840., 128., 84.), V(-1590., 196., 268.), S) + V(0., 0., Sway);
            Cam.Target = FMath::Lerp(V(-300., -30., 178.), V(900., -60., 330.), S);
            Cam.View = FMath::Lerp(42., 52., S);
            Cam.Focus = FMath::Lerp(560., 1300., S);
            Cam.Stop = 6.;
            Light.Shadows = 7000.;
            Light.Air = FLinearColor(.56f, .4f, .27f);
            Light.Veil = 1900.;
            Light.Haze = .32;
            Light.Sun = 7.4;
            Light.Rim = 5.;
            Light.Bloom = FMath::Lerp(.75, .34, Ease(T, 5.3, 8.));
        }
        else if (T < Spread)
        {
            Out.Cut = 3;
            Light.Shadows = 3400.;
            Hero.Stow = 1.;
            Hero.Gather = Ease(T, 11.5, 12.);
            Hero.Reach = Ease(T, 11.35, Touch);
            Hero.Palm = V(-82., -26., 101.);
            Hero.Lean = 9. * Ease(T, 11.3, 12.1);
            Hero.Nod = 13. * Ease(T, 11.2, 11.9) - 5. * Ease(T, 13.2, 14.4);
            const double S = Ease(T, 10.4, Spread);
            Cam.Eye = V(176. - 34. * S, -196. + 20. * S, 146. + 8. * S + Sway * .4);
            Cam.Target = V(-78., 8., 156. + 5. * S);
            Cam.View = 58.;
            Cam.Stop = 4.;
            Light.SunYaw = 128.;
            Light.SunPitch = -17.;
            Light.Sun = 4.6 - 1.6 * Hum;
            Light.Face = 1.7;
            Light.Rim = 4.6;
        }
        else
        {
            Hero.Stow = 1.;
            Hero.Gather = 1.;
            Hero.Palm = V(-82., -26., 101.);
            Hero.Reach = 1. - Ease(T, 17.6, 18.6);
            Hero.Lean = 9. * Hero.Reach;
            Hero.Nod = 8. * Hero.Reach - 6. * Glory;
            Hero.Look = 10. * sin((T - 19.) * .7) * Glory;
            if (T < 17.2)
            {
                // Low over the grass, after the light.
                Out.Cut = 4;
                const double S = (T - Spread) / 2.2;
                Cam.Eye = FMath::Lerp(V(-250., 330., 84.), V(140., 260., 140.), Ease(S, 0., 1.)) + V(0., 0., Sway * .4);
                Cam.Target = FMath::Lerp(V(240., -120., 40.), V(1100., -420., 210.), Ease(S, 0., 1.));
                Cam.View = 46.;
                Cam.Focus = FMath::Lerp(560., 1300., S);
                Cam.Stop = 5.;
            }
            else if (T < Gone)
            {
                Out.Cut = 5;
                const double S = Ease(T, 17.2, 23.);
                Cam.Eye = FMath::Lerp(V(-760., 250., 235.), V(-2480., 340., 830.), S) + V(0., 0., Sway);
                Cam.Target = FMath::Lerp(V(1500., -140., 420.), V(2600., -20., 560.), S);
                Cam.View = FMath::Lerp(54., 60., S);
                Cam.Focus = 3300.;
                Cam.Stop = 8.;
            }
            else
            {
                Out.Cut = 6;
                const double S = Ease(T, Gone, Rest + 1.);
                Hero.Look = 4. * sin(T * .4);
                Hero.Nod = 5.;
                Cam.Eye = V(10. + 24. * S, 610., 112. + Sway * .5);
                Cam.Target = V(58. + 24. * S, 0., 158.);
                Cam.View = 50.;
                Cam.Stop = 4.;
            }
            Light.Sky = .95;
            Light.Sun = FMath::Lerp(3.4, 5.4, Glory) - 1.2 * Ease(T, Wane, Rest);
            if (Out.Cut == 6)
            {
                // The sun is nearly down, and the fire takes over.
                Light.Sun = 3.2;
                Light.Sky = .62;
                Light.Face = 1.3;
            }
            Light.SunPitch = -15.;
            Light.Shadows = Out.Cut == 4 ? 4200. : 11000.;
            Light.Air = FLinearColor(.52f, .36f, .25f);
            Light.Veil = 3000.;
            Light.Haze = .32;
            Light.Bloom = .36 + .2 * Glory;
            Light.Rim = 5.;
        }
        // The whole valley sees the strike and feels it.
        const double Blow = Flash(T), Shock = T > Strike ? 13. * exp(-(T - Strike) * 3.4) : 0.;
        Light.Sky += .9 * Blow;
        Light.Bloom += .35 * Blow;
        Cam.Eye += V(0., sin(T * 61.) * Shock, sin(T * 73. + 1.) * Shock);
        Out.Dark = FMath::Max(1. - Ease(T, 0., 1.1), 0.);

        const double Power = Hum * (1. - .72 * Ease(T, Kindle - .4, Rest));
        RingLight->SetScalarParameterValue(TEXT("Reach"), 3.6 * Ease(T, Touch, Touch + 1.4) + 9. * Ease(T, Touch + 1.4, Spread));
        RingLight->SetScalarParameterValue(TEXT("Power"), Power * (1. + .5 * Glory));
        PathLight->SetScalarParameterValue(TEXT("Reach"), T < Spread ? 0. : T < Wane ? Reach(T) : Ebb(T));
        PathLight->SetScalarParameterValue(TEXT("Power"), (1. - Ease(T, Kindle - .5, Kindle)) * Ease(T, Spread, Spread + .1));
        MarkLight->SetScalarParameterValue(TEXT("Reach"), T < Spread ? Reach(T) + 3.4 * Ease(T, 12.8, 14.6) : FMath::Max(7., Reach(T)));
        MarkLight->SetScalarParameterValue(TEXT("Power"), Power);
        SweepLight->SetScalarParameterValue(TEXT("Reach"), T < Spread ? 0. : Reach(T) + 1.5);
        SweepLight->SetScalarParameterValue(TEXT("Power"), .07 * Ease(T, Spread, Spread + .4) * (1. - Ease(T, Strike - .6, Strike + .6)));
        for (auto *Skin : {RingLight, PathLight, MarkLight, SweepLight})
            Skin->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
        Shafts->SetVisibility(Out.Cut < 3 || Away);
        Wild[0]->SetVisibility(Out.Cut != 4 && Out.Cut != 5);
        Haze->SetVisibility(Out.Cut != 3);
        Vision(T);
        Sparks(Away ? 4. - 4. * cos(.12 * Held) : T, Out);
        Flames(T, Out);
        Lightning(T, Out);
        Birds(T);
        const double Flicker = 1. + .1 * sin(T * 11.) + .07 * sin(T * 17.3) + .05 * sin(T * 29.);
        // Its shadows only show by the fire, and are dear with a forest in reach.
        HearthLamp->SetCastShadows(Out.Cut == 6);
        HearthLamp->SetAttenuationRadius(700. + 800. * Warm);
        HearthLamp->SetRelativeLocation(District + V(Warm > 0. ? 0. : -30., 0., 128. + 62. * Warm));
        HearthLamp->SetLightColor(FMath::Lerp(FLinearColor(.36f, .82f, 1.f), FLinearColor(1.f, .5f, .16f), float(Warm)));
        HearthLamp->SetIntensity(3400. * Hum * (1. - Warm) * (1. + .1 * sin(T * 4.)) + 26000. * Warm * Flicker);
        // By the camera while the bowl is between it and the sun.
        const bool Low = Out.Cut == 4;
        FaceLamp->SetRelativeLocation(District + (Low ? V(-260., 210., 190.) : V(120., -60., 210.)));
        FaceLamp->SetLightColor(Low ? FLinearColor(.55f, .85f, 1.f) : FLinearColor(1.f, .62f, .25f));
        FaceLamp->SetIntensity(Low ? 16000. : 5200. * Glory);
        for (int I = 0; I < 3; ++I)
            HallLamp[I]->SetIntensity(130000. * Swell(T, Spread + .8 + .9 * I, Spread + 2.4 + .9 * I, Wane, Wane + 1.6));
        ForgeLamp->SetIntensity(70000. * Swell(T, Grown[13], Grown[13] + 1.2, Wane, Wane + 1.6) + 5000000. * Flash(T));
        ForgeLamp->SetLightColor(FMath::Lerp(FLinearColor(1.f, .58f, .3f), FLinearColor(.72f, .82f, 1.f), float(FMath::Min(1., 3. * Flash(T)))));
    }
};
} // namespace

static const Billing Bill(TEXT("Haven"), TEXT("The Haven is found"), TEXT("There is light beyond the trees."),
                          []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<Haven, ESPMode::ThreadSafe>(); });
} // namespace Cinema

#include "Scenery.h"
#include "QuestTerrainArt.h"

namespace Cinema
{
namespace
{
namespace Terra = Meadow::Terra;
using Terra::Blend;
constexpr double Tau = UE_DOUBLE_PI * 2.;
const V Up(0., 0., 1.), Side(0., 1., 0.);

// The marks, as strokes in a square from -1 to 1.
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
} // namespace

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

void Pine(Mesh &M, V O, double S, int Seed, double Mist, int Points)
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

void Range(Mesh &M, double Radius, double Rise, double Jag, Finish Low, Finish High, V Sun, int Seed)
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
    Sun = Sun.GetSafeNormal();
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

void Fork(Mesh &M, V From, V To, V Eye, double Thick, int Seed)
{
    const V Sight = To - Eye;
    FRandomStream Pick(Seed);
    const Finish Core(0xe9f6ff, 1., 0., 5.), Halo(0x7f9dff, 1., 0., .7);
    TFunction<void(V, V, double, int)> Branch = [&](V From, V To, double Thick, int Depth) {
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
                Branch(P, P + (Along.GetSafeNormal() + Over * Pick.FRandRange(-1.1, 1.1)).GetSafeNormal() * Along.Size() * (Depth ? .3 : Pick.FRandRange(.12, .3)), W * .5, Depth + 1);
            Last = P;
        }
    };
    Branch(From, To, Thick, 0);
}
} // namespace Cinema

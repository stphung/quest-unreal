#include "Scenery.h"
#include "Async/ParallelFor.h"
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

void Etch(Mesh &M, int Letter, V Middle, V Across, V High, double Width, Finish Groove)
{
    for (const Stroke &Line : Letters()[Letter % Letters().Num()])
        for (int I = 0; I + 1 < Line.Num(); ++I)
            M.Stem(Middle + Across * Line[I].X + High * Line[I].Y, Middle + Across * Line[I + 1].X + High * Line[I + 1].Y, Width, Width, Groove, 6);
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
    const V Axis = Up + Side * (.05 * sin(3.81 * Seed)) + V(.04 * cos(2.3 * Seed), 0., 0.);
    M.Stem(O - Up * 20., O + Axis * (S * .7), S * .026, S * .008, Finish(0x4d3a35, .9, 0., .06), Points > 12 ? 7 : 4);
    const Finish Air(0x8f9c8e, .95, 0., .3);
    const int Tiers = Points > 15 ? 12 : Points > 8 ? 9 : 6, Tips = FMath::Max(Points / 2, 3);
    const double Slim = .185 + .035 * sin(5.3 * Seed), Foot = .07 + .05 * cos(1.9 * Seed);
    const Finish Shade = Blend(0x12302c, 0x1d3f2c, .5 + .5 * cos(1.23 * Seed)), Sunny = Blend(0x47703f, 0x74884a, .5 + .5 * sin(2.71 * Seed));
    for (int J = 0; J < Tiers; ++J)
    {
        const double T = J / (Tiers - 1.), Base = FMath::Lerp(Foot, .9, FMath::Pow(T, .92));
        const double Radius = S * Slim * FMath::Pow(1. - T, .82) + S * .012, High = S * (.17 - .06 * T);
        const Finish Dark = Blend(Shade, Sunny, .1 + .16 * T);
        // Every bough has its own length and hangs by its own weight.
        M.Patch(Tips * 2 + 1, 4, [&](int I, int K) -> Mesh::PatchSample {
            const int At = I % (Tips * 2), Bough = At / 2;
            const double Own = Highland::Chance(Bough, J, Seed), Turn = Highland::Chance(Bough + 40, J, Seed);
            const double A = (At + (At % 2 ? 0. : .5 * (Turn - .5))) * UE_DOUBLE_PI / Tips + J * 2.4 + Seed * 1.33;
            const V N(cos(A), sin(A), 0.);
            const bool Twig = At % 2 == 0;
            const double Long = Radius * (Twig ? .8 + .42 * Own : .5);
            const double R = Long * (K == 0 ? .3 : K == 1 ? 1. : K == 2 ? .5 : .04);
            const double Drop = K == 1 ? (Twig ? .42 + .25 * Own : .16) * Long : K == 0 ? .1 * Radius : 0.;
            const V P = O + Axis * (S * Base + High * (K == 0 ? .02 : K == 1 ? 0. : K == 2 ? .5 : 1.)) + N * R - Up * Drop;
            Finish Dye = K == 0 ? Shade.Shade(.35) : Blend(Dark, Sunny, K == 1 ? (Twig ? .62 + .3 * Own : .08) : K == 2 ? .3 : .12);
            Dye = Blend(Dye.Shade(K == 3 ? .55 : .82 + .3 * Own), Air, Mist);
            const V Face = K == 0 ? N * .3 - Up : N * (K == 1 ? .75 : .9) + Up * (K == 1 ? .5 : .42) + V(-N.Y, N.X, 0.) * (Twig ? 0. : At % 4 == 1 ? .4 : -.4);
            return {P, Face.GetSafeNormal(), Dye};
        });
    }
}

Highland::Tone Daylight(uint32 Dye, float Power)
{
    const FLinearColor C = FLinearColor::FromSRGBColor(FColor(Dye >> 16, Dye >> 8, Dye, 255));
    return Highland::Tone{C.R, C.G, C.B} * Power;
}
Finish Shining(const Highland::Tone &Light, float Body)
{
    // The paint keeps the hue and the glow keeps the strength. A pale body
    // would take the light of the set a second time.
    const float Most = FMath::Max3(Light.R, Light.G, FMath::Max(Light.B, 1.e-4f));
    // Below half a glow the paint would show wear, as on a thing close by.
    Body = FMath::Min(Body, Most / .52f);
    Finish Dye(0xffffff, 1.f, 0.f, Most / Body);
    Dye.Color = FLinearColor(Light.R, Light.G, Light.B) * (Body / Most);
    return Dye;
}

namespace
{
template <typename Work> void AtOnce(int Count, Work Do)
{
    ParallelFor(Count, [&](int I) { Do(I); });
}
} // namespace

void Mountains(Mesh &M, const Highland::Range &Shape, const Highland::Hour &Light, double Power, Highland::View *Seen)
{
    const Highland::Peaks Land = Highland::Raise(Shape, Light, [](int N, auto Do) { AtOnce(N, Do); });
    if (Seen)
        Seen->Add(Land, Shape, 200.f);
    M.Patch(Land.Columns, Land.Rows, [&](int I, int J) -> Mesh::PatchSample {
        const int N = J * Land.Columns + I;
        const Highland::Point &P = Land.Points[N], &Face = Land.Normals[N];
        return {V(P.X, P.Y, P.Z), V(Face.X, Face.Y, Face.Z), Shining(Land.Colors[N] * float(Power), .15f)};
    });
}

void Firmament(Mesh &M, const Highland::Hour &Light, double Yaw, double Power, float Body, int Columns, int Rows)
{
    TArray<V> Ways;
    TArray<Highland::Tone> Seen;
    Ways.SetNumUninitialized(Columns * Rows);
    Seen.SetNumUninitialized(Columns * Rows);
    AtOnce(Rows, [&](int J) {
        const double E = FMath::DegreesToRadians(-9. + 99. * FMath::Pow(J / (Rows - 1.), 1.7));
        for (int I = 0; I < Columns; ++I)
        {
            const double S = 2. * I / (Columns - 1.) - 1.;
            const double A = FMath::DegreesToRadians(Yaw + 180. * (.3 * S + .7 * S * S * S));
            const V N(cos(A) * cos(E), sin(A) * cos(E), sin(E));
            Ways[J * Columns + I] = N;
            Seen[J * Columns + I] = Highland::Heaven({float(N.X), float(N.Y), float(N.Z)}, Light);
        }
    });
    M.Patch(Columns, Rows, [&](int I, int J) -> Mesh::PatchSample {
        const V &N = Ways[J * Columns + I];
        return {N * 42000., -N, Shining(Seen[J * Columns + I] * float(Power), Body)};
    });
}

Meadow::Piece Stormbreaker()
{
    return {TEXT("Greatsword"), TEXT("Legendary")};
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

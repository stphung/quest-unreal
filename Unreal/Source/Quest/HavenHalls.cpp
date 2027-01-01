#include "HavenKit.h"
#include "HavenMap.h"

// The fourteen rooms of the Haven. The map and the scenes show the same ones.
// F stands on the terrace and looks out over the front steps: across runs to
// the right, up is up, and out comes toward the visitor.
namespace Hearth
{
namespace
{
constexpr double Deck = 8.6;

struct Look : Palette
{
    int Tier;
    Finish Trim, Rail;
    bool Fine, Grand;
    TArray<Vent> *Vents;
    VillageDetails *Dock;
    Look(int Level, TArray<Vent> *Out, VillageDetails *Map, bool Built)
        : Palette{Map != nullptr}, Tier(Level), Trim(Level > 2 ? Hue::Gold : Hue::Timber), Rail(Level > 1 ? Hue::Gold : Hue::Copper), Fine(Level > 1), Grand(Level > 2),
          Vents(Out), Dock(Built ? Map : nullptr)
    {
    }
    void Breathes(Vent::EKind Kind, V At, double Size) const
    {
        if (Vents)
            Vents->Add({Kind, At, Size});
    }
};

void Disc(Mesh &M, V P, double Radius, double Crown, TFunctionRef<Finish(double, double)> Dye, int Sides = 40, int Rings = 7)
{
    M.Patch(Sides + 1, Rings, [&](int I, int J) -> Mesh::PatchSample {
        const double A = (I % Sides) * Turn / Sides, T = 1. - J / double(Rings - 1);
        const V N(cos(A), sin(A), 0.);
        return {P + N * (Radius * T) + Z * (Crown * (1. - T * T)), (Z + N * (2. * Crown * T / Radius)).GetSafeNormal(), Dye(A, T)};
    });
}

enum class Floor : uint8 { Paved, Lawn, Pond, Basalt };
void Terrace(Mesh &M, Floor Kind, double Warm, const Look &How)
{
    const Finish Rock = Kind == Floor::Basalt ? Hue::Basalt : Hue::Bluestone;
    Lathe(M, V(0, 0, -5), Z, {{60., 0., Hue::Soil.Shade(.6)}, {56., 5.4, Hue::Soil}, {54., 5.6, Hue::Soil.Shade(.7)}}, 36);
    const Drum Wall{Side(V::ZeroVector), 55.5, 53.6, 7.2};
    Masonry(M, Wall, 0., Turn * Wall.Mean(), 0., 7.2, 3.6, 9.4, 1.5, Rock, 3.);
    const Ground Rim{V(0, 0, 7.), 55.};
    for (int I = 0; I < 34; ++I)
        Block(M, Rim, Turn * 55. * I / 34. + .3, Turn * 55. * (I + 1.) / 34. - .3, 0., 6.4 + Vary(I, .5), 1.9, Tint(Kind == Floor::Basalt ? Rock.Shade(1.2) : Hue::Stone, I * 1.7, .2), I);
    if (Kind == Floor::Pond)
        return;
    const Finish Bed = Kind == Floor::Lawn ? How.Surface(Terra::Blend(Hue::Leafage, Hue::Soil, .3), Grain::Grass) : Hue::Soil.Shade(.8);
    Disc(M, V(0, 0, Kind == Floor::Lawn ? 7.6 : 7.1), 49.4, Kind == Floor::Lawn ? 1. : 0., [&](double A, double T) { return Bed.Shade(.8 + .2 * sin(A * 5. + T * 9.) * T); });
    for (int I = 0; I < 18; ++I)
    {
        const double A = I * 2.4 + .3;
        const V N(cos(A), sin(A), 0.);
        Tuft(M, N * 58. + Z * 0., 4.4 + 2. * Chance(I), How.Surface(Hue::Leafage.Shade(1.1), Grain::Grass), I);
    }
    if (Kind == Floor::Lawn)
        return;
    for (int J = 0; J < 5; ++J)
    {
        const double High = 48.4 - J * 8.2, Mid = High - 4.;
        const int Total = FMath::RoundToInt(Turn * Mid / 10.);
        const Ground Ring{V(0, 0, 7.2), Mid};
        double U = J * 3.;
        for (int I = 0; I < Total; ++I)
        {
            const double Mark = J * 31. + I * 1.7, Wide = Turn * Mid / Total;
            const V At = Ring(U + Wide * .5, 0.);
            // Lamplight has warmed the stones before the door.
            const double Glow = Warm * FMath::Exp(-(FMath::Square(At.X + 34.) + FMath::Square(At.Y)) / 700.);
            const Finish Stone = Terra::Blend(Tint(Kind == Floor::Basalt ? Hue::Basalt.Shade(1.25) : Finish(0x9d8b74, .9), Mark, .2), Finish(0xf0a95a, .9, 0., .16), Glow);
            Block(M, Ring, U + .35, U + Wide - .35, -4. + .3, 4.2 - .3, 1.3 + .5 * Chance(Mark), How.Surface(Stone, Grain::Stone), Mark, .34);
            U += Wide;
        }
    }
}

void Rack(Mesh &M, const Side &F, double Wide, bool Swords)
{
    for (int S : {-1, 1})
    {
        Timber(M, F(S * Wide * .5, 0., -3.), F(S * Wide * .5, 17., -.5), F.Over, 1.1, 1.1, Hue::Oak, S);
        Timber(M, F(S * Wide * .5, 0., 4.), F(S * Wide * .5, 13., -.6), F.Over, .9, .9, Hue::Oak, S + 3.);
    }
    for (double W : {5.5, 14.})
        Timber(M, F(-Wide * .5 - 1.5, W, .8 - W * .1), F(Wide * .5 + 1.5, W, .8 - W * .1), Z, 1., .9, Hue::Timber, W);
    const int Total = FMath::RoundToInt(Wide / 5.);
    for (int I = 0; I < Total; ++I)
    {
        const double U = Wide * ((I + .5) / Total - .5);
        if (I % 3 == 1 || !Swords)
            Spear(M, F(U, .5, 3.4), F(U + Vary(I, 1.), 31. + Vary(I + .3, 2.), -1.6), .62);
        else
            Sword(M, F(U, 17.5, .4), F(U, 1.6, 3.2), F.Out, 1.25, Hue::Steel);
    }
}
void Target(Mesh &M, const Look &How, V P, double Heading, double Size, double Tall)
{
    const Side F = Side(P).Spin(Heading);
    for (int S : {-1, 1})
        Timber(M, F(S * Size * .8, 0., 1.), F(S * Size * .3, Tall + Size * .9, -1.), F.Over, 1.1, 1.1, Hue::Oak, S);
    Timber(M, F(0., 0., -Size * 1.1), F(0., Tall + Size * .6, -2.), F.Over, 1.1, 1.1, Hue::Oak, 4.);
    const Side Face = F.At(0., Tall, 0.).Lean(7.);
    const Finish Straw = How.Surface(Hue::Straw, Grain::Cord), Red = Hue::Crimson, White = Hue::Cream;
    Lathe(M, Face(0., 0., -1.4), Face.Out, {{Size * .96, 0., Straw.Shade(.5)}, {Size * 1.05, 1., Straw.Shade(.9)}, {Size * 1.05, 2.8, Straw}, {Size * .97, 3.6, Straw.Shade(1.2)}, {Size * .8, 3.5, White}, {Size * .79, 3.5, Red},
                                         {Size * .58, 3.6, Red}, {Size * .57, 3.6, White}, {Size * .38, 3.7, White}, {Size * .37, 3.7, Red}, {Size * .19, 3.8, Red}, {Size * .18, 3.8, Hue::Gold}, {0., 3.9, Hue::Gold.Shade(1.2)}},
          20, .1);
    for (int I = 0; I < 3; ++I)
    {
        const double A = I * 2.4 + P.Y, R = Size * (.12 + .2 * I);
        const V Hit = Face(cos(A) * R, sin(A) * R, 2.), Nock = Hit + Face.Out * 13. + Face.Over * Vary(I + P.Y, 4.) + Z * (3. + I);
        M.Stem(Hit, Nock, .34, .34, Hue::Pale, 5);
        const Finish Fletching = How.Surface(I % 2 ? Red : White, Grain::Feather);
        for (int K = 0; K < 3; ++K)
        {
            const V Vane = Face.Over * cos(K * 2.1) + Z * sin(K * 2.1);
            M.Quad(Nock, Nock - Face.Out * 4., Nock - Face.Out * 3.6 + Vane * 1.4,
                   Nock + Vane * 1.4 + Face.Out, Fletching, Vane ^ Face.Out);
        }
    }
}
void Dummy(Mesh &M, const Look &How, V P)
{
    const Finish Straw = How.Surface(Hue::Straw, Grain::Cord);
    Pole(M, P, P + Z * 26., 1.6, 1.4, Hue::Oak);
    for (int S : {-1, 1})
        Timber(M, P + East * (S * 6.) + Z, P + Z * 7., South, .9, .9, Hue::Oak, S);
    Lathe(M, P + Z * 9., Z, {{2.6, 0., Straw.Shade(.6)}, {4.6, 2., Straw}, {4., 6., Straw.Shade(.8)}, {3.7, 6.6, Hue::Rope}, {4.1, 7.2, Straw}, {5.6, 11.5, Straw.Shade(1.1)}, {4.6, 14.5, Straw}, {1.6, 16., Straw.Shade(.7)}}, 11, .18);
    Timber(M, P + V(0., -12., 21.), P + V(0., 12., 21.), South, 1., 1., Hue::Timber, 2.);
    for (int S : {-1, 1})
        Lathe(M, P + V(0., S * 5., 21.), East * S, {{2.4, 0., Straw}, {2., 4.6, Straw.Shade(1.1)}, {2.3, 5., Hue::Rope}, {3., 7.6, Straw.Shade(.9)}, {0., 7., Straw.Shade(.5)}}, 9, .2);
    Lathe(M, P + Z * 25.5, Z, {{1.6, -1., Hue::Rope}, {3., 1., Hue::Rope.Shade(1.1)}, {3.4, 3.4, Hue::Rope.Shade(1.2)}, {4.2, 3.5, Hue::Steel.Shade(.7)}, {4., 5., Hue::Steel}, {2.6, 7.4, Hue::Steel.Shade(1.2)}, {0., 8.6, Hue::Steel.Shade(1.3)}}, 11);
    Shield(M, Side(P + V(-3.4, -11., 19.)), 5.4, Hue::Azure, Hue::Copper);
}
void Skull(Mesh &M, const Look &How, const Side &F, double S)
{
    const Finish Bone(Meadow::Grain::Bone, 0xe8dcc0), Dark = How.Surface(Finish(0x2a1f28, .95), Grain::Bone);
    M.Oval(F(0., .34 * S, 0.), V(.62, .6, .52) * S, Bone, 12, true);
    Lathe(M, F(0., .16 * S, .28 * S), F.Out - F.Rise * .95, {{.46 * S, 0., Bone}, {.36 * S, .5 * S, Bone.Shade(1.05)}, {.25 * S, 1. * S, Bone.Shade(1.1)}, {.27 * S, 1.3 * S, Bone.Shade(1.15)}, {.14 * S, 1.52 * S, Bone}, {0., 1.54 * S, Bone.Shade(.8)}}, 11);
    Crystal(M, F(0., .62 * S, .46 * S), F.Out + F.Rise * .4, .3 * S, .13 * S, How.Surface(Finish(0x6fe0ff, .3, 0., 1.2), Grain::Crystal));
    for (int H : {-1, 1})
    {
        // Heavy brows and cheekbones make it a beast and not a cow.
        Pole(M, F(H * .06 * S, .36 * S, .62 * S), F(H * .6 * S, .62 * S, .3 * S), .12 * S, .15 * S, Bone.Shade(1.08), 8);
        Pole(M, F(H * .2 * S, -.12 * S, .7 * S), F(H * .58 * S, .12 * S, .2 * S), .09 * S, .13 * S, Bone, 8);
    }
    for (int H : {-1, 1})
    {
        M.Oval(F(H * .32 * S, .32 * S, .62 * S), V(.13, .17, .2) * S, Dark, 8, true);
        M.Oval(F(H * .33 * S, .32 * S, .7 * S), V(.06 * S), How.Surface(Finish(0x6fe0ff, .5, 0., 1.6), Grain::Crystal), 6, true);
        M.Oval(F(H * .11 * S, -.62 * S, 1.02 * S), V(.05, .06, .09) * S, Dark, 6, true);
        M.HornCurve(F(H * .4 * S, .6 * S, 0.), F(H * 1.5 * S, .6 * S, .1 * S), F(H * 1.75 * S, 1.95 * S, .5 * S), .24 * S, How.Surface(Finish(0x8d6c4c, .7), Grain::Horn));
        M.HornCurve(F(H * .5 * S, .15 * S, 0.), F(H * 1.05 * S, -.1 * S, .1 * S), F(H * 1.15 * S, -.6 * S, .5 * S), .13 * S, How.Surface(Finish(0x8d6c4c, .7), Grain::Horn));
        for (int K = 0; K < 4; ++K)
            Lathe(M, F(H * (.3 - .03 * K) * S, (-.12 - .17 * K) * S, (.62 + .16 * K) * S), -F.Rise + F.Out * .2, {{.07 * S, 0., Bone}, {0., .26 * S, Bone.Shade(1.2)}}, 5);
    }
}
void Column(Mesh &M, V P, double Radius, double Tall, Finish Stone, Finish Trim)
{
    M.Block(P + Z * 1.4, {Radius * 1.45, Radius * 1.45, 1.4}, Stone.Shade(.85));
    Lathe(M, P + Z * 2.8, Z, {{Radius * 1.3, 0., Stone.Shade(.8)}, {Radius * 1.3, 1.2, Stone}, {Radius, 2.4, Stone.Shade(.8)}, {Radius * 1.06, Tall * .4, Stone}, {Radius * .84, Tall - 8., Stone.Shade(1.05)}, {Radius * 1.05, Tall - 7.6, Trim}, {Radius * 1.05, Tall - 6.6, Trim},
                              {Radius * .86, Tall - 6.4, Stone}, {Radius * 1.35, Tall - 3.6, Stone.Shade(1.15)}, {Radius * 1.35, Tall - 2.8, Stone}},
          12, .1);
    M.Block(P + Z * (Tall - 1.2), {Radius * 1.5, Radius * 1.5, 1.3}, Stone.Shade(1.1));
}
void Cup(Mesh &M, V P, double S)
{
    const Finish Gold = Hue::Gold;
    Lathe(M, P, Z, {{.95 * S, 0., Gold.Shade(.7)}, {.95 * S, .22 * S, Gold}, {.4 * S, .5 * S, Gold.Shade(.8)}, {.2 * S, .85 * S, Gold}, {.36 * S, 1. * S, Gold.Shade(1.2)}, {.2 * S, 1.15 * S, Gold}, {.75 * S, 1.6 * S, Gold.Shade(.85)}, {1.05 * S, 2.3 * S, Gold},
                    {1.12 * S, 3. * S, Gold.Shade(1.15)}, {1.22 * S, 3.1 * S, Gold.Shade(1.3)}, {1.02 * S, 3.1 * S, Gold}, {.9 * S, 2.7 * S, Gold.Shade(.5)}, {0., 2.6 * S, Gold.Shade(.4)}},
          16);
    for (int H : {-1, 1})
    {
        V Last = P + V(0., H * 1.05 * S, 2.8 * S);
        for (int I = 1; I <= 7; ++I)
        {
            const double A = 1.2 - I * .42;
            const V Next = P + V(0., H * (1.02 + .72 * FMath::Max(0., cos(A))) * S, (2.15 + .72 * sin(A)) * S);
            M.Stem(Last, Next, .13 * S, .13 * S, Gold, 7);
            Last = Next;
        }
    }
    Emblem(M, Side(P + V(-1.1 * S, 0., 2.25 * S)), .5 * S, Crest::Star, Gold.Shade(1.5));
}
void Pedestal(Mesh &M, V P, double Half, double Tall, Finish Stone, double Key)
{
    Chunk(M, Side(P + Z * 1.6), Half * 1.3, 1.6, Half * 1.3, Stone.Shade(.85), Key);
    Chunk(M, Side(P + Z * (Tall * .5)), Half, Tall * .5, Half, Stone, Key + 2., .1);
    Chunk(M, Side(P + Z * (Tall - .8)), Half * 1.22, 1.2, Half * 1.22, Stone.Shade(1.12), Key + 4.);
}
void Brazier(Mesh &M, const Look &How, V P, double Tall, double Size)
{
    for (int I = 0; I < 3; ++I)
    {
        const double A = I * Turn / 3. + .5;
        const V N(cos(A), sin(A), 0.);
        M.Stem(P + N * (Size * 1.1), P + N * (Size * .5) + Z * Tall, .7, .6, Hue::Iron, 5);
    }
    Lathe(M, P + Z * (Tall - Size * .5), Z, {{.3 * Size, 0., Hue::Iron.Shade(.7)}, {.9 * Size, .45 * Size, Hue::Iron}, {1.15 * Size, 1. * Size, Hue::Iron.Shade(1.3)}, {1.2 * Size, 1.15 * Size, Hue::Gold}, {1. * Size, 1.15 * Size, Hue::Iron}, {0., .9 * Size, How.Surface(Finish(0xff6a1a, .8, 0., 1.4), Grain::Rock)}}, 12);
    How.Breathes(Vent::EKind::Bowl, P + Z * (Tall + Size * .45), Size * 1.25);
}
void Book(Mesh &M, const Look &How, const Side &F, double S, Finish Cover)
{
    const Finish Page(Meadow::Grain::Linen, 0xf6e6bd), Ink = How.Surface(Finish(0x5b3b2c, .95), Grain::Linen);
    Cover = How.Surface(Cover, Grain::Leather);
    for (int H : {-1, 1})
    {
        auto Leaf = [&](double U, double T, double D) { return F(H * U * S, (T - .5) * 1.35 * S, (.34 * sin(FMath::Pow(U, .6) * UE_DOUBLE_PI * .92) * .62 + D) * S); };
        M.Patch(9, 3, [&](int I, int J) -> Mesh::PatchSample {
            const double U = (H > 0 ? 8 - I : I) / 8., T = J / 2.;
            const V N = ((Leaf(U, 1., 0.) - Leaf(U, 0., 0.)) ^ (Leaf(U + .02, T, 0.) - Leaf(FMath::Max(0., U - .02), T, 0.))).GetSafeNormal() * H;
            return {Leaf(U, T, .12), N, Page.Shade(.72 + .35 * FMath::SmoothStep(0., .4, U))};
        });
        // Many thin pages at the edge, then the cover.
        for (int K = 0; K < 3; ++K)
            M.Quad(Leaf(1., 0., .12 - .05 * K), Leaf(1., 1., .12 - .05 * K), Leaf(1., 1., .08 - .05 * K), Leaf(1., 0., .08 - .05 * K), Page.Shade(K % 2 ? .6 : .9), F.Over * H);
        for (int E : {0, 1})
            for (int I = 0; I < 8; ++I)
                M.Quad(Leaf(I / 8., E, .12), Leaf((I + 1) / 8., E, .12), Leaf((I + 1) / 8., E, -.05), Leaf(I / 8., E, -.05), Page.Shade(.7), F.Rise * (E ? 1. : -1.));
        Block(M, F, H > 0 ? 0. : -1.1 * S, H > 0 ? 1.1 * S : 0., -.76 * S, .76 * S, .07 * S, Cover, H + 3., .08, -.09 * S);
        for (int I = 0; I < 5; ++I)
        {
            const double T = .78 - I * .13, A = .17, B = I == 4 ? .6 : .86 - .08 * Chance(I + H);
            for (int K = 0; K < 3; ++K)
            {
                const double X = FMath::Lerp(A, B, K / 3.), Y = FMath::Lerp(A, B, (K + 1.) / 3.);
                M.Quad(Leaf(X, T, .135), Leaf(Y, T, .135), Leaf(Y, T - .035, .135), Leaf(X, T - .035, .135), Ink, F.Out);
            }
        }
    }
}
void Books(Mesh &M, const Look &How, V P, int Total, double Size, double Key)
{
    const uint32 Covers[] = {0x9e2f33, 0x24608f, 0x2a7a62, 0x6a3f8f, 0xb27a2e};
    double High = 0.;
    for (int I = 0; I < Total; ++I)
    {
        const double Thick = Size * (.2 + .1 * Chance(Key + I)), Heading = Vary(Key + I * 1.3, 26.);
        const Side F = Side(P + Z * (High + Thick)).Spin(Heading);
        const Finish Cover = How.Surface(Finish(Covers[(I + int(Key)) % 5], .8), Grain::Leather);
        if (How.Village)
            for (int S : {-1, 1})
                Block(M, F.At(-Size, 0., S * Size * .48).Spin(-90.), -.14, .14, -Thick, Thick, .22, Hue::Gold, Key + S);
        Chunk(M, F, Size * .92, Thick * .72, Size * .66, Hue::Cream.Shade(.9), Key + I, .05);
        for (int S : {-1, 1})
            M.Block(F(0., S * Thick * .86, 0.), {Size * .72, Size, Thick * .15}, Cover, FRotator(0., -Heading, 0.));
        M.Block(F(-Size * .97, 0., 0.), {Size * .72, Thick * .14, Thick}, Cover.Shade(1.1), FRotator(0., -Heading, 0.));
        High += Thick * 2.02;
    }
}
void Flask(Mesh &M, const Look &How, V P, double S, Finish Brew)
{
    Brew = How.Surface(Brew, Grain::Crystal);
    const Finish Bright = Terra::Blend(Brew, Finish(0xffffff, .3, 0., Brew.Glow * 1.2), .45);
    Lathe(M, P, Z, {{.45 * S, 0., Brew.Shade(.6)}, {.95 * S, .45 * S, Brew.Shade(.85)}, {1.08 * S, 1. * S, Brew}, {.92 * S, 1.5 * S, Bright}, {.86 * S, 1.56 * S, How.Surface(Finish(0xbfe2ea, .2, 0., .3), Grain::Crystal)}, {.4 * S, 2. * S, How.Surface(Finish(0x9fc7d4, .2, 0., .22), Grain::Crystal)}, {.3 * S, 2.7 * S, How.Surface(Finish(0xc8e6ee, .2, 0., .3), Grain::Crystal)},
                    {.42 * S, 2.8 * S, Hue::Gold}, {.4 * S, 2.95 * S, Hue::Gold}, {.28 * S, 3. * S, Hue::Pale}, {.32 * S, 3.4 * S, Hue::Pale.Shade(1.1)}, {0., 3.45 * S, Hue::Pale}},
          14);
    M.Oval(P + V(-.84 * S, -.42 * S, 1.2 * S), V(.1, .16, .3) * S, How.Surface(Finish(0xffffff, .2, 0., 1.1), Grain::Crystal), 6, true);
}
void Fish(Mesh &M, const Look &How, const Side &F, double S, Finish Dye)
{
    Lathe(M, F(-S, 0., 0.), F.Over, {{0., 0., Dye}, {.2 * S, .16 * S, Dye.Shade(1.1)}, {.34 * S, .55 * S, Dye}, {.3 * S, 1. * S, Dye.Shade(1.1)}, {.12 * S, 1.6 * S, Dye.Shade(.8)}, {.05 * S, 1.8 * S, Dye}}, 9, .1);
    for (int H : {-1, 1})
        M.Tri(F(.7 * S, 0., 0.), F(1.25 * S, H * .42 * S, 0.), F(1.02 * S, 0., 0.), Dye.Shade(.7), F.Out);
    M.Tri(F(-.4 * S, .3 * S, 0.), F(.25 * S, .56 * S, 0.), F(.3 * S, .18 * S, 0.), Dye.Shade(.6), F.Out);
    M.Oval(F(-.76 * S, .07 * S, .2 * S), V(.055 * S), How.Surface(Finish(0x1a1420), Grain::Crystal), 5, true);
}
void Gear(Mesh &M, const Side &F, double R, int Teeth, Finish Dye, double Phase = 0.)
{
    Lathe(M, F(0., 0., 0.), F.Out, {{R, 0., Dye.Shade(.6)}, {R, 2.6, Dye}, {R * .92, 3., Dye.Shade(1.25)}, {R * .74, 3., Dye}, {R * .72, 1.6, Dye.Shade(.5)}, {R * .3, 1.6, Dye.Shade(.45)}, {R * .28, 3.4, Dye.Shade(1.1)}, {R * .12, 3.8, Dye.Shade(1.3)}, {0., 3.8, Hue::Iron}}, 24);
    const Bow Arc{F, R};
    for (int I = 0; I < Teeth; ++I)
    {
        const double U = Turn * R * (I + Phase) / Teeth, Half = Turn * R / Teeth * .27;
        Block(M, Arc, U - Half, U + Half, -.4, R * .2, 2.7, Dye.Shade(1.05 + Vary(I, .08)), I, .3);
    }
    for (int I = 0; I < 5; ++I)
    {
        const Side S = F.Roll(I * 72. + 360. * Phase / Teeth);
        Timber(M, S(0., R * .2, 2.4), S(0., R * .8, 2.4), S.Over, R * .09, .8, Dye, I);
    }
}
void Ladder(Mesh &M, V Foot, V Head, V Over, double Wide)
{
    for (int S : {-1, 1})
        Timber(M, Foot + Over * (S * Wide * .5), Head + Over * (S * Wide * .5), Over, .8, .8, Hue::Timber, S);
    const int Total = FMath::RoundToInt((Head - Foot).Size() / 5.);
    for (int I = 1; I < Total; ++I)
    {
        const V P = FMath::Lerp(Foot, Head, I / double(Total));
        M.Stem(P - Over * (Wide * .5), P + Over * (Wide * .5), .6, .6, Hue::Pale, 5);
    }
}
void Fence(Mesh &M, double Radius, double From, double To, double Tall, Finish Wood, bool Pointed)
{
    const int Total = FMath::Max(2, FMath::RoundToInt(FMath::Abs(To - From) * Radius / (Pointed ? 3.7 : 9.)));
    V Last;
    for (int I = 0; I <= Total; ++I)
    {
        const double A = FMath::Lerp(From, To, I / double(Total));
        const V N(-cos(A), sin(A), 0.);
        const V P = N * Radius + Z * Deck;
        const double High = Tall * (1. + Vary(I * 1.3, .08));
        if (Pointed)
        {
            const Finish Log = Tint(Wood, I, .18);
            Lathe(M, P - Z, Z + N * Vary(I, .03), {{1.9, 0., Log.Shade(.6)}, {1.8, High - 4., Log}, {.1, High + .6, Terra::Blend(Log, Hue::Pale, .5)}}, 7, .14);
        }
        else
            Timber(M, P - Z, P + Z * High, N, 1.1, 1.1, Tint(Wood, I, .15), I);
        if (I)
            for (double H : Pointed ? std::initializer_list<double>{.6} : std::initializer_list<double>{.4, .82})
                Timber(M, Last + Z * (Tall * H) + N * (Pointed ? 1.8 : 0.), P + Z * (Tall * H) + N * (Pointed ? 1.8 : 0.), Z, .9, .6, Wood.Shade(1.1), I * 2. + H);
        Last = P;
    }
}
void Coins(Mesh &M, V P, double Size, double Key)
{
    const Finish Gold = Hue::Gold;
    Lathe(M, P, Z, {{Size, 0., Gold.Shade(.6)}, {Size * .72, Size * .3, Gold.Shade(.85)}, {Size * .36, Size * .55, Gold}, {0., Size * .66, Gold.Shade(1.2)}}, 11, .2);
    for (int I = 0; I < 26; ++I)
    {
        const double A = I * 2.4 + Key, T = Chance(Key + I), R = Size * (1.12 * (1. - T) + .05);
        const V N(cos(A), sin(A), 0.);
        const V At = P + N * R + Z * (Size * .62 * T * (1.25 - .25 * T) + .3);
        M.Stem(At, At + (Z + N * .7 + V(Vary(I, .5), Vary(I + 1., .5), 0.)).GetSafeNormal() * (Size * .05), Size * .13, Size * .13, Gold.Shade(.8 + .6 * Chance(I + Key * 2.)), 8);
    }
}
void Bolt(Mesh &M, V From, V To, double Thick, int Steps, double Key, Finish Dye)
{
    V Last = From;
    const V Along = To - From;
    V X, Y;
    Along.GetSafeNormal().FindBestAxisVectors(X, Y);
    for (int I = 1; I <= Steps; ++I)
    {
        const double T = I / double(Steps), Wild = I == Steps ? 0. : Along.Size() * .075;
        const V P = From + Along * T + X * Vary(Key + I * 1.7, Wild) + Y * Vary(Key + I * 2.9, Wild);
        M.Stem(Last, P, Thick, Thick * .8, Dye, 4);
        if (I % 3 == 1 && I < Steps)
            M.Stem(P, P + Along * (.13) + X * Vary(Key + I, Wild * 3.) + Y * Vary(Key - I, Wild * 3.), Thick * .6, .05, Dye, 4);
        Last = P;
    }
}

// The first room: a great hall with a fire that is always lit.
void Hearthstone(Mesh &M, const Side &F, const Look &How)
{
    Cottage Plan;
    Plan.Deep = 24.;
    Plan.Wide = 26.;
    Plan.Wall = 35.;
    Plan.Rise = 41.;
    Plan.Plinth = 13.;
    Plan.Eave = 9.;
    Plan.Porch = 9.;
    Plan.Sag = 5.;
    Plan.Roof = How.Surface(Hue::Crimson, Grain::Stone);
    Plan.Trim = How.Trim;
    Plan.Key = 1.;
    Plan.Front = {{-9., 9., 0., 24.}};
    const Side Seat = F.At(5., 0., -13.);
    const House Home = Build(M, Seat, Plan);
    Door(M, Home.Face.At(0., 0., 2.), 16., 25., How.Surface(Finish(0x8b4a2a, .85), Grain::Wood), Hue::Stone, How.Rail, 2., true);
    Stairs(M, Home.Face.At(0., 0., 3.), 22., 2, 2.2, 4.5, Hue::Stone, 5.);
    Pane Light;
    Light.Wide = 8.;
    Light.Tall = 12.5;
    Light.Shutters = false;
    Light.Flowers = How.Fine;
    for (int S : {-1, 1})
        Window(M, Home.Face.At(S * 18.6, 17.5, 0.), Light, S * 3. + 7., How);
    Rose(M, Home.Face.At(0., 47., 2.), 6., Hue::Stone, 4., How);
    Light.Flowers = false;
    Light.Shutters = true;
    Light.Shutter = Hue::Crimson.Shade(.8);
    for (const Side *Wall : {&Home.Right, &Home.Left})
        Window(M, Wall->At(0., 17., 0.), Light, 21., How);
    Chimney(M, Seat(26. + 8., 0., -2.), 8., 0., 82., Hue::Stone, 6., true, How);
    How.Breathes(Vent::EKind::Smoke, Seat(26. + 8., 0., -2.) + Z * 91., 8.);
    // Carved beasts cross at the gable.
    for (int S : {-1, 1})
        M.HornCurve(Home.Ridge(1.05) + F.Over * S, Home.Ridge(1.05) + F.Over * (S * 8.) + Z * 7., Home.Ridge(1.05) + F.Over * (S * 5.) + Z * 17. + F.Out * 3., 2.5, How.Grand ? Hue::Gold : Hue::Oak);
    if (How.Fine)
    {
        Turret Stair;
        Stair.Foot = 12.5;
        Stair.Head = 11.;
        Stair.Wall = 45.;
        Stair.Rise = 33.;
        Stair.Masonry = .62;
        Stair.Roof = How.Surface(Hue::Crimson, Grain::Stone);
        Stair.Trim = How.Trim;
        Stair.Key = 9.;
        const Drum Wall = Raise(M, F.At(-31., 0., -4.), Stair);
        Pane Slit;
        Slit.Wide = 5.;
        Slit.Tall = 11.;
        Slit.Arch = Slit.Stone = true;
        Slit.Trim = Hue::Stone;
        Slit.Across = 1;
        for (int I = 0; I < 3; ++I)
            Window(M, Wall.At((I - 1) * 13., 9. + I * 5., 1.), Slit, I, How);
        Flag(M, F(-31., 45. + 37., -4.), 17., Hue::Crimson, .8, How.Village);
    }
    if (How.Grand)
        for (int S : {-1, 1})
            Drape(M, Home.Face.At(S * 11.6, 34., 6.), 5.6, 17., Hue::Crimson, Crest::Flame);
    // The hearth itself.
    const V Pit = F(-17., 0., 30.);
    for (int I = 0; I < 11; ++I)
    {
        const double A = I * Turn / 11.;
        const V N(cos(A), sin(A), 0.);
        Chunk(M, Side(Pit + N * 10.4 + Z * 2.2, N), 2.8, 2.6 + Vary(I, .5), 2.2, Tint(Hue::Stone, I * 1.3, .2), I, .34);
    }
    Disc(M, Pit + Z * .7, 9., .6, [&](double A, double T) { return Terra::Blend(How.Surface(Finish(0xff8a24, .9, 0., 1.5), Grain::Rock), Finish(0x3a2620), T * T + .25 * sin(A * 7.) * T); }, 18, 5);
    for (int I = 0; I < 6; ++I)
    {
        const double A = I * Turn / 6. + .4;
        const V N(cos(A), sin(A), 0.);
        Pole(M, Pit + N * 8.4 + Z * 1.6, Pit + N * .6 + Z * 9.5, 1.5, 1.2, How.Surface(Finish(0x4a3024, .95), Grain::Wood), 7);
    }
    How.Breathes(Vent::EKind::Logs, Pit + Z * 1.5, 12.5);
    How.Breathes(Vent::EKind::Fire, Pit + Z * 12., 9.);
    for (int S : {-1, 1})
    {
        const V At = Pit + F.Over * (S * 17.) + F.Out * (S > 0 ? 2. : -3.);
        Pole(M, At + F.Out * 7. + Z * 2., At - F.Out * 7. + Z * 2., 2.1, 2.1, How.Surface(Finish(0x6b4a32, .93), Grain::Wood), 8);
    }
    Barrel(M, F(20., 0., 22.), 4.6, 1.);
    Barrel(M, F(28.5, 0., 17.), 5.2, 2.);
    Sack(M, F(26., 0., 26.5), 3.4, How.Surface(Finish(0xc9a878, .95), Grain::Canvas));
    Logs(M, F(41., 0., 2.), F.Out, 6.5, 4, 2.);
}

void Armory(Mesh &M, const Side &F, const Look &How)
{
    Cottage Plan;
    Plan.Stone = true;
    Plan.Deep = 23.;
    Plan.Wide = 25.;
    Plan.Wall = 33.;
    Plan.Rise = 29.;
    Plan.Eave = 6.;
    Plan.Roof = How.Surface(Hue::Azure, Grain::Stone);
    Plan.Trim = How.Trim;
    Plan.Rock = How.Surface(Finish(0x8c8a92, .86), Grain::Stone);
    Plan.Key = 11.;
    Plan.Front = {{-7., 7., 0., 20.}};
    const Side Seat = F.At(5., 0., -13.);
    const House Home = Build(M, Seat, Plan);
    Door(M, Home.Face.At(0., 0., 1.6), 14., 22., How.Surface(Finish(0x5d4536, .8), Grain::Wood), Hue::Bluestone, How.Rail, 12.);
    Stairs(M, Home.Face.At(0., 0., 3.), 19., 2, 2., 4., Hue::Bluestone, 13.);
    // Buttresses lean on the corners and the long walls.
    for (int S : {-1, 1})
        for (double D : {21., -8.})
            for (int J = 0; J < 4; ++J)
                Chunk(M, Seat.At(S * (26.4 + (3 - J) * 1.5), 3.7 + J * 7.2, D), 2.4 + (3 - J) * 1.4, 3.5, 3.6, Tint(Hue::Bluestone, J * 2. + S + D, .14), J + S, .2);
    Pane Slit;
    Slit.Wide = 5.;
    Slit.Tall = 12.;
    Slit.Arch = Slit.Stone = true;
    Slit.Trim = Hue::Bluestone;
    for (int S : {-1, 1})
        Window(M, Home.Face.At(S * 16.6, 13., 1.), Slit, S * 2. + 5., How);
    Window(M, Home.Right.At(6., 13., 1.), Slit, 31., How);
    Window(M, Home.Left.At(-6., 13., 1.), Slit, 32., How);
    const Side Arms = Home.Face.At(0., 40.5, 5.);
    for (int S : {-1, 1})
        Sword(M, Arms(S * -13., -7.5, S * .7), Arms(S * 7.6, 13., S * .7), Arms.Out, 2.2, Hue::Steel);
    Shield(M, Arms.At(0., 0., 1.6), 8.2, Hue::Azure, How.Grand ? Hue::Gold : Hue::Copper);
    Chimney(M, Seat(17., 0., -16.), 5., 28., 72., Hue::Bluestone, 14., true, How);
    How.Breathes(Vent::EKind::Smoke, Seat(17., 0., -16.) + Z * 81., 5.);
    if (How.Fine)
    {
        Turret Keep;
        Keep.Foot = 11.5;
        Keep.Head = 10.;
        Keep.Wall = 44.;
        Keep.Rise = 27.;
        Keep.Rock = Plan.Rock;
        Keep.Roof = Plan.Roof;
        Keep.Trim = How.Trim;
        Keep.Key = 15.;
        const Drum Wall = Raise(M, F.At(-28., 0., -17.), Keep);
        Slit.Across = 1;
        Slit.Tall = 9.;
        Window(M, Wall.At(2., 26., 1.), Slit, 33., How);
        Flag(M, F(-28., 76., -17.), 16., Hue::Azure, .8, How.Village);
    }
    Rack(M, F.At(-27., 0., 20.).Spin(-22.), 22., true);
    // An anvil on its block, and a suit of armour on a stand.
    const V Block_ = F(17., 0., 27.);
    Lathe(M, Block_, Z, {{5., 0., How.Surface(Finish(0x5a4030), Grain::Wood)}, {4.5, 6., How.Surface(Finish(0x7a573c), Grain::Wood)}, {3.6, 6.1, Hue::Pale}, {0., 6.2, Hue::Pale}}, 10, .2);
    Chunk(M, F.At(17., 7.2, 27.), 3.4, 1.1, 2.4, Hue::Iron, 1.);
    Chunk(M, F.At(17., 9., 27.), 1.8, 1.2, 1.5, Hue::Iron, 2.);
    Chunk(M, F.At(17.6, 11.4, 27.), 4.6, 1.5, 2.3, Hue::Iron.Shade(1.5), 3.);
    Lathe(M, F(13.2, 11.5, 27.), -F.Over, {{1.9, 0., Hue::Iron.Shade(1.4)}, {1.3, 2.5, Hue::Iron.Shade(1.4)}, {0., 5.4, Hue::Iron.Shade(1.6)}}, 9);
    Block(M, F.At(17., 13., 27.).Lean(90.).Roll(8.), -7., 5., -.8, .8, .5, How.Surface(Finish(0xff7a22, .7, 0., 1.6), Grain::WornSteel), 1.);
    const V Stand = F(35., 0., 14.);
    Pole(M, Stand, Stand + Z * 20., 1.2, 1., Hue::Oak);
    Lathe(M, Stand + Z * 4.6, Z, {{4.6, 0., Hue::Gold}, {4.4, .7, Hue::Azure.Shade(.8)}, {3.1, 6., Hue::Azure}, {3., 6.2, Hue::Oak}, {3.1, 7.2, Hue::Oak}}, 14, .14);
    Lathe(M, Stand + Z * 11.6, Z, {{2.9, 0., Hue::Steel.Shade(.6)}, {3.3, 1.4, Hue::Steel}, {4.3, 5., Hue::Steel.Shade(1.1)}, {3.9, 7.2, Hue::Steel}, {1.9, 8.8, Hue::Steel.Shade(.8)}, {1.5, 9.6, Hue::Gold}}, 14);
    Emblem(M, Side(Stand + Z * 16. + F.Out * 4.1), 1.8, Crest::Star, Hue::Gold);
    for (int S : {-1, 1})
        for (int I = 0; I < 3; ++I)
            Lathe(M, Stand + F.Over * (S * (3.6 + I * .9)) + Z * (19.4 - I * 1.5), Z + F.Over * (S * .7), {{2.3 - I * .15, -.9, Hue::Steel.Shade(.6)}, {2.5 - I * .15, .1, I ? Hue::Steel : Hue::Gold}, {1.6, 1.3, Hue::Steel.Shade(1.15)}, {0., 1.8, Hue::Steel.Shade(1.2)}}, 11);
    Lathe(M, Stand + Z * 21.4, Z, {{1.9, 0., Hue::Steel.Shade(.6)}, {2.3, 1., Hue::Steel}, {2.4, 3.4, Hue::Steel}, {2.5, 3.5, Hue::Gold}, {2.4, 4.2, Hue::Gold}, {1.5, 5.8, Hue::Steel.Shade(1.2)}, {0., 6.6, Hue::Steel.Shade(1.2)}}, 13);
    Block(M, Side(Stand + Z * 24. + F.Out * 2.1), -1.9, 1.9, -.4, .4, .4, Hue::Grout, 1.);
    M.HornCurve(Stand + Z * 27.4, Stand + Z * 33. - F.Out * 2., Stand + Z * 24. - F.Out * 9., 1.3, Hue::Crimson);
}

void TrainingYard(Mesh &M, const Side &F, const Look &How)
{
    // A ring of raked sand in front of the tent.
    Disc(M, F(-8., .3, 12.), 27., .5, [&](double A, double T) { return How.Surface(Finish(0xd8b27a, .97), Grain::Soil).Shade(.86 + .1 * sin(T * 40.) + .06 * sin(A * 3.)); }, 36, 12);
    for (int I = 0; I < 30; ++I)
    {
        const double A = I * Turn / 30.;
        const V N(cos(A), sin(A), 0.);
        Chunk(M, Side(F(-8., 1., 12.) + N * 27.6, N), 2.7, 1.2 + Vary(I, .3), 1.3, Tint(Hue::Bluestone, I * 1.9, .2), I, .35);
    }
    Fence(M, 48., 1.75, 4.6, 19., Hue::Timber.Shade(.8), true);
    Pavilion(M, F(19., 0., -20.), 21., 23., 30., Hue::Azure, Hue::Cream, 6, .5, How);
    Flag(M, F(19., 23. + 31., -20.), 16., Hue::Crimson, .85, How.Village);
    Target(M, How, F(-36., 0., -8.), -14., 9., 14.);
    Target(M, How, F(-19., 0., -19.), -6., 10., 16.);
    if (How.Fine)
        Target(M, How, F(-41., 0., 13.), -30., 7.5, 11.);
    Dummy(M, How, F(-14., 0., 13.));
    if (How.Grand)
        Dummy(M, How, F(6., 0., 20.));
    Rack(M, F.At(29., 0., 21.).Spin(28.), 20., false);
    Barrel(M, F(16., 0., 32.), 4.4, 5.);
    for (int I = 0; I < 4; ++I)
        Sword(M, F(16. + Vary(I, 2.), 13. + I * .6, 32. + Vary(I + 4., 2.)), F(16. + Vary(I + 9., 1.), 3., 32.), F.Out.RotateAngleAxis(I * 50., Z), .8, Hue::Pale);
    if (How.Fine)
        for (int S : {-1, 1})
        {
            const V Mast = F(S * 24. - (S > 0 ? -16. : 6.), 0., S > 0 ? 30. : 38.);
            Pole(M, Mast, Mast + Z * 34., 1.3, 1., Hue::Oak, 7);
            Drape(M, Side(Mast + Z * 32. + F.Out * .6), 8., 21., Hue::Azure, Crest::Sword);
            Finial(M, Mast + Z * 34., .8, Hue::Gold);
        }
}

void TrophyHall(Mesh &M, const Side &F, const Look &How)
{
    Cottage Plan;
    Plan.Deep = 21.;
    Plan.Wide = 31.;
    Plan.Wall = 38.;
    Plan.Rise = 32.;
    Plan.Plinth = 14.;
    Plan.Eave = 7.;
    Plan.Porch = 18.;
    Plan.Sag = 4.;
    Plan.Roof = How.Surface(Hue::Azure, Grain::Stone);
    Plan.Trim = How.Trim;
    Plan.Key = 21.;
    Plan.Front = {{-9., 9., 0., 26.}};
    const Side Seat = F.At(0., 0., -17.);
    const House Home = Build(M, Seat, Plan);
    Door(M, Home.Face.At(0., 0., 1.6), 18., 27., How.Surface(Finish(0x7c3f2a, .8), Grain::Wood), Hue::Stone, Hue::Gold, 22., true);
    Pane Tall;
    Tall.Wide = 8.;
    Tall.Tall = 17.;
    Tall.Arch = Tall.Stone = true;
    Tall.Trim = Hue::Stone;
    Tall.Up = 4;
    for (int S : {-1, 1})
        Window(M, Home.Face.At(S * 21., 14., 1.), Tall, S + 23., How);
    for (const Side *Wall : {&Home.Right, &Home.Left})
        for (double U : {-9., 9.})
            Window(M, Wall->At(U, 14., 1.), Tall, U + 27., How);
    // A portico under the gable: four columns, a carved beam and the skull.
    const Side Front = Seat.At(0., 0., 21. + 15.);
    for (double U : {-29., -13., 13., 29.})
        Column(M, Front(U, 0., 0.), 3.7, 37., Hue::Stone.Shade(1.12), How.Grand ? Hue::Gold : Hue::Copper);
    Timber(M, Front(-35., 38.8, 0.), Front(35., 38.8, 0.), Z, 2.5, 3., Hue::Oak, 24.);
    if (How.Fine)
        for (int I = -6; I <= 6; ++I)
            Emblem(M, Front.At(I * 5., 38.8, 3.1), 1.5, Crest::Star, Hue::Gold);
    for (int S : {-1, 1})
        Timber(M, Front(S * 22., 40., 0.), Front(S * 2.5, 61., 0.), F.Out, 1.8, 1.5, Hue::Oak, 25., S * 3.);
    Timber(M, Front(0., 40., -1.), Front(0., 64., -1.), F.Over, 2., 1.6, Hue::Oak, 26.);
    Skull(M, How, Front.At(0., 50., 1.6), How.Grand ? 9.5 : 8.2);
    Stairs(M, Front.At(0., 0., 5.), 34., 2, 2., 4., Hue::Stone, 27.);
    if (How.Grand)
        for (int S : {-1, 1})
            Drape(M, Front.At(S * 21., 36., 0.), 8.5, 23., Hue::Azure, Crest::Star);
    for (int S : {-1, 1})
        Pedestal(M, F(S * 26., 0., 33.), 5.2, 10., Hue::Bluestone.Shade(1.2), S + 28.);
    Cup(M, F(-26., 10.4, 33.), 4.7);
    if (How.Fine)
    {
        Crystal(M, F(26., 10., 33.), Z + East * .1, 16., 4.4, How.Surface(Finish(0x5ec8ff, .25, 0., .75), Grain::Crystal));
        Crystal(M, F(23., 10., 33.), Z - East * .5, 9., 2.6, How.Surface(Finish(0x5ec8ff, .25, 0., .7), Grain::Crystal));
        Crystal(M, F(28.5, 10., 34.), Z + East * .6 - V(.3, 0, 0), 8., 2.4, How.Surface(Finish(0x7ee0ff, .25, 0., .7), Grain::Crystal));
    }
    else
        Shield(M, Side(F(26., 18., 33.)).Lean(10.), 7., Hue::Crimson, Hue::Copper);
    Flag(M, Home.Ridge(.96) + Z * 1., 19., Hue::Crimson, .9, How.Village);
}

void Watchtower(Mesh &M, const Side &F, const Look &How)
{
    const Side Seat = F.At(0., 0., -8.);
    const double Rise = 62.;
    const Drum Wall{Seat, 24., 15.5, Rise, -1.6};
    const double Girth = Turn * Wall.Mean();
    Masonry(M, Wall, 0., Girth, 0., Rise, 6.2, 9., 1.5, How.Surface(Finish(0x8f8a8c, .87), Grain::Stone), 31.);
    for (int I = 0; I < 16; ++I)
    {
        // Heavier stones at the foot, and corbels under the gallery.
        const double U = Girth * I / 16.;
        Block(M, Wall, U + .2, U + Girth / 16. - .2, 0., 6.5, 3., Tint(Hue::Bluestone, I * 1.7, .18), I);
        const Side N = Wall.At(U, Rise - 9.);
        Timber(M, N(0., -3., -1.), N(0., 8.4, 9.5), N.Over, 1.3, 1.3, Hue::Oak, I);
    }
    Door(M, Wall.At(0., 0., .8).Lean(4.), 12., 20., How.Surface(Finish(0x7a4a2e, .85), Grain::Wood), Hue::Bluestone, How.Rail, 32.);
    Pane Slit;
    Slit.Wide = 4.6;
    Slit.Tall = 9.;
    Slit.Arch = Slit.Stone = true;
    Slit.Trim = Hue::Bluestone;
    Slit.Across = 1;
    for (int I = 0; I < 5; ++I)
        Window(M, Wall.At(-22. + 13. * I, 25. + 5.4 * I, .8).Lean(6.), Slit, I, How);
    // The gallery: boards, posts and rails all the way around.
    const V Top = Seat(0., Rise, 0.);
    M.Patch(33, 3, [&](int I, int J) -> Mesh::PatchSample {
        const double A = -(I % 32) * Turn / 32.;
        const V N(cos(A), sin(A), 0.);
        return {Top + N * (J == 0 ? 26.5 : J == 1 ? 26.5 : 0.) + Z * (J == 0 ? -.8 : 1.2), J == 0 ? N : Z, Hue::Timber.Shade(J == 0 ? .7 : .8)};
    });
    M.Patch(33, 2, [&](int I, int J) -> Mesh::PatchSample {
        const double A = (I % 32) * Turn / 32.;
        const V N(cos(A), sin(A), 0.);
        return {Top + N * (J ? 10. : 26.5) - Z * .8, -Z, Hue::Oak.Shade(J ? .4 : .7)};
    });
    const Ground Floorboards{Top + Z * 1.2, 26.8};
    for (int I = 0; I < 38; ++I)
        Block(M, Floorboards, Turn * 26.8 * I / 38. + .15, Turn * 26.8 * (I + 1.) / 38. - .15, 0., 13., .6, Tint(Hue::Timber, I * 1.3, .2), I, .06);
    V Last = Top + South * 25.4;
    for (int I = 1; I <= 16; ++I)
    {
        const double A = I * Turn / 16.;
        const V N = South * cos(A) + East * sin(A), P = Top + N * 25.4;
        Timber(M, P, P + Z * 11., N, 1., 1., Hue::Oak, I);
        M.Oval(P + Z * 11.8, V(1.25), How.Rail, 7, true);
        for (double H : {5., 9.6})
            Timber(M, Last + Z * H, P + Z * H, Z, .8, .7, Hue::Timber, I + H);
        Last = P;
    }
    Turret Room;
    Room.Foot = 13.;
    Room.Head = 13.;
    Room.Wall = 21.;
    Room.Masonry = .3;
    Room.Rise = 33.;
    Room.Eave = 9.;
    Room.Roof = How.Surface(Hue::Azure, Grain::Stone);
    Room.Trim = How.Trim;
    Room.Key = 33.;
    const Drum Cabin = Raise(M, Seat.At(0., Rise + 1.4, 0.), Room);
    Pane Wide;
    Wide.Wide = 7.6;
    Wide.Tall = 10.5;
    Wide.Arch = true;
    for (int I = 0; I < 6; ++I)
        Window(M, Cabin.At(Turn * 13. * I / 6., 7.6, 0.), Wide, I + 40., How);
    if (How.Fine)
    {
        // A long glass on the gallery, pointed at the horizon.
        const V Pivot = Top + V(-19.5, -13., 10.);
        const V Sight = V(-.7, -.5, .34).GetSafeNormal();
        for (int I = 0; I < 3; ++I)
            M.Stem(Pivot + V(cos(I * 2.1), sin(I * 2.1), 0.) * 4.4 - Z * 9., Pivot, .6, .6, Hue::Oak, 5);
        Lathe(M, Pivot - Sight * 7., Sight, {{1.3, 0., Hue::Gold}, {1.6, .8, Hue::Gold}, {1.5, 1., Hue::Copper}, {1.7, 8., Hue::Copper}, {2.2, 8.2, Hue::Gold}, {2.2, 15., Hue::Copper.Shade(1.1)}, {2.7, 15.4, Hue::Gold}, {2.7, 17., Hue::Gold}, {2.2, 17., How.Surface(Finish(0x9fe4ff, .1, 0., .9), Grain::Crystal)}, {0., 17.2, How.Surface(Finish(0xdff8ff, .1, 0., 1.), Grain::Crystal)}}, 12);
    }
    if (How.Grand)
        for (int S : {-1, 1})
            Drape(M, Wall.At(S * 17., 57., 9.5), 7., 24., Hue::Azure, Crest::Star);
    Flag(M, Seat(0., Rise + 1.4 + 21. + 36., 0.), 13., Hue::Crimson, .85, How.Village);
    LampPost(M, F(-22., 0., 33.), F.Over, 24., How);
    Crate(M, F(30., 0., 20.), 5., 20., 1.);
    Crate(M, F(36., 0., 10.), 4.2, -10., 2.);
    Crate(M, F(31., 10., 18.), 3.6, 40., 3.);
    Barrel(M, F(22., 0., 30.), 4.2, 7.);
    Spear(M, F(24., 0., 13.), F(17., 36., 9.), .7);
}

void AlchemyLab(Mesh &M, const Side &F, const Look &How)
{
    Turret Plan;
    Plan.Foot = 21.;
    Plan.Head = 23.;
    Plan.Bulge = -2.6;
    Plan.Wall = 48.;
    Plan.Masonry = .5;
    Plan.Rise = 50.;
    Plan.Eave = 7.;
    Plan.Flare = .13;
    Plan.Bend = V(-2., 13., -3.);
    Plan.Rows = 10;
    Plan.Roof = How.Surface(Finish(0x47719c, .82), Grain::Stone);
    Plan.Trim = How.Trim;
    Plan.Rock = Hue::Stone;
    Plan.Key = 41.;
    const Side Seat = F.At(8., 0., -13.);
    const Drum Wall = Raise(M, Seat, Plan);
    Door(M, Wall.At(-3., 0., 1.).Lean(-2.), 13., 21., How.Surface(Finish(0x4f6b52, .85), Grain::Wood), Hue::Bluestone, How.Rail, 42.);
    Rose(M, Wall.At(3., 35.5, .4), 6., Hue::Oak.Shade(1.2), 43., How);
    Pane Light;
    Light.Wide = 7.;
    Light.Tall = 11.;
    Light.Arch = true;
    for (double U : {-28., 27., 45.})
        Window(M, Wall.At(U, 29., .3), Light, U, How);
    // A copper flue climbs the wall and bends over the roof.
    const V Root = Wall(37., 12., 3.);
    const V Bends[] = {Root, Root + Z * 32. + East * 5., Root + Z * 50. + East * 9., Root + Z * 64. + East * 5., Root + Z * 73. + East * 6.};
    auto Flue = [&](double T) {
        const double At = FMath::Min(T * 4., 3.999);
        const int I = int(At);
        return FMath::CubicInterp(Bends[I], (Bends[I + 1] - Bends[FMath::Max(0, I - 1)]) * .5, Bends[I + 1], (Bends[FMath::Min(4, I + 2)] - Bends[I]) * .5, At - I);
    };
    Beam(M, Flue, 26, South, 2.9, 2.9, Hue::Copper, 45.);
    for (int I = 0; I < 7; ++I)
        Lathe(M, Flue(.06 + I * .15) - Z * 1.2, (Flue(.08 + I * .15) - Flue(.04 + I * .15)), {{3.3, 0., Hue::Copper.Shade(.7)}, {3.7, 1., Hue::Copper.Shade(1.3)}, {3.3, 2., Hue::Copper}}, 12);
    Lathe(M, Bends[4] + Z, Z, {{3., 0., Hue::Copper}, {5.4, 2., Hue::Copper.Shade(1.2)}, {5.2, 2.6, Hue::Copper}, {2.6, 2.4, How.Surface(Finish(0x5dffa8, .8, 0., 1.), Grain::Crystal)}, {0., 2.6, How.Surface(Finish(0xb8ffd0, .8, 0., 1.4), Grain::Crystal)}}, 12);
    // Great flasks on a bench.
    const Side Bench = F.At(-29., 0., 6.).Spin(-26.);
    Boards(M, Bench.At(0., 9., 0.).Lean(90.), -17., 17., -6., 6., 4, false, 1.4, Hue::Timber, 44.);
    for (int S : {-1, 1})
        for (int E : {-1, 1})
            Timber(M, Bench(S * 14., 0., E * 4.4), Bench(S * 14., 9., E * 4.4), Bench.Over, 1.2, 1.2, Hue::Oak, S + E * 2.);
    const Finish Green = How.Surface(Finish(0x2fe08a, .3, 0., 1.05), Grain::Crystal), Amber(Meadow::Grain::Crystal, 0xff8a2a, -1, -1, 1.1), Purple(0xa050f0, .3, 0., 1.15);
    Flask(M, How, Bench(-10.5, 10.6, 0.), 5.1, Green);
    Flask(M, How, Bench(1.5, 10.6, .5), 5.8, Purple);
    Flask(M, How, Bench(12.2, 10.6, 0.), 4.3, Amber);
    Books(M, How, Bench(9., 0., 9.), 3, 3.6, 5.);
    // The cauldron.
    const V Pot = F(22., 0., 27.);
    for (int I = 0; I < 7; ++I)
        Terra::Outcrop(M, Pot + V(cos(I * .9), sin(I * .9), 0.) * 8.6, {2.2, 2.4, 2.4}, Tint(Hue::Bluestone, I, .2), .1);
    How.Breathes(Vent::EKind::Bowl, Pot, 5.);
    How.Breathes(Vent::EKind::Steam, Pot + Z * 17., 5.);
    How.Breathes(Vent::EKind::Smoke, Bends[4] + Z * 6., 3.4);
    Lathe(M, Pot + Z * 4., Z, {{3., 0., Hue::Iron.Shade(.6)}, {7.4, 2.2, Hue::Iron}, {8.8, 6.4, Hue::Iron.Shade(1.2)}, {7.6, 10.4, Hue::Iron}, {8.8, 11.4, Hue::Iron.Shade(1.7)}, {8.6, 12.4, Hue::Iron.Shade(1.3)}, {7.2, 12., Hue::Iron}, {6.8, 11.2, Green}, {0., 11.8, How.Surface(Finish(0xa8ffc8, .3, 0., 1.5), Grain::Crystal)}}, 16);
    const int32 Foam = M.FirstVertex();
    for (int I = 0; I < 9; ++I)
        M.Oval(Pot + V(cos(I * 2.4) * (1. + I * .55), sin(I * 2.4) * (1. + I * .55), 15.8 + (I % 3) * 1.8), V(.7 + 1.1 * Chance(I)), How.Surface(Finish(0x8affb8, .3, 0., 1.1), Grain::Crystal), 7, true);
    M.Stir(Foam, Mesh::EStir::Leaves, [](const V &) { return .9; });
    for (int S : {-1, 1})
        M.Stem(Pot + V(0., S * 9.4, 13.), Pot + V(0., S * 7.8, 15.5), .8, .8, Hue::Iron.Shade(1.4), 6);
    M.Stem(Pot + V(2., 2., 14.), Pot + V(-5., 9., 26.), .7, .6, Hue::Timber, 6);
    if (How.Fine)
    {
        // The still and its coil.
        const V Still = F(37., 0., 8.);
        Lathe(M, Still, Z, {{6.4, 0., Hue::Copper.Shade(.6)}, {6.8, 2., Hue::Copper}, {6.6, 9., Hue::Copper.Shade(1.1)}, {4.4, 13., Hue::Copper}, {1.6, 16., Hue::Copper.Shade(1.2)}, {1.6, 20., Hue::Copper}, {0., 20., Hue::Copper}}, 15);
        Lathe(M, Still + Z * 5., Z, {{6.95, 0., Hue::Gold}, {6.95, 1.2, Hue::Gold}}, 15);
        V Before = Still + Z * 19.;
        for (int I = 1; I < 40; ++I)
        {
            const double T = I / 39., A = T * 26.;
            const V P = T < .2 ? FMath::Lerp(Still + Z * 19., Still + V(-7., 8., 20.), T * 5.) : Still + V(-9. + 2.6 * cos(A), 9. + 2.6 * sin(A), 21. - 18. * (T - .2));
            M.Stem(Before, P, .55, .55, Hue::Copper.Shade(1.15), 5);
            Before = P;
        }
    }
    for (int I = 0; I < 6; ++I)
    {
        const V P = F(-12. + Vary(I, 5.), 0., 37. + Vary(I + .4, 5.));
        const double S = 1.6 + 1.3 * Chance(I + 2.);
        Lathe(M, P, Z, {{.5 * S, 0., Hue::Cream}, {.4 * S, 1.5 * S, Hue::Cream}, {1.5 * S, 1.5 * S, Hue::Cream.Shade(.7)}, {1.4 * S, 1.9 * S, How.Surface(Finish(0x8b45c8, .6, 0., .3), Grain::Crystal)}, {.8 * S, 2.7 * S, How.Surface(Finish(0xb060e8, .6, 0., .45), Grain::Crystal)}, {0., 3. * S, How.Surface(Finish(0xd8a0ff, .6, 0., .55), Grain::Crystal)}}, 10);
    }
    if (How.Grand)
        for (int I = 0; I < 4; ++I)
            Crystal(M, F(39. + Vary(I, 2.), 0., 23. + I * 2.4), Z + V(Vary(I, .6), Vary(I + 3., .6), 0.), 7. + 5. * Chance(I), 1.9, How.Surface(Finish(I % 2 ? 0x9f5cff : 0x4fe0c0, .25, 0., .85), Grain::Crystal));
}

void WarRoom(Mesh &M, const Side &F, const Look &How)
{
    const Finish Navy = How.Surface(Finish(0x3a5d86, .92), Grain::Canvas);
    Pavilion(M, F(0., 0., -13.), 33., 27., 42., Hue::Crimson.Shade(.95), Navy, 8, .52, How);
    // A smaller cap lets the smoke out.
    Pavilion(M, F(0., 27. + 27., -13.), 9.5, 8., 17., Navy, Hue::Crimson, 6, 9., How);
    Flag(M, F(0., 27. + 27. + 25., -13.), 16., Hue::Crimson, 1., How.Village);
    // Light spills from inside.
    Disc(M, F(0., 1., 10.), 13., 0., [&](double, double T) { return Terra::Blend(How.Surface(Finish(0xffb850, .9, 0., 1.), Grain::Rock), Finish(0x6a4a34, .9, 0., .05), T); }, 24, 5);
    Disc(M, F(0., 14., -2.), 0.1, 0., [](double, double) { return Hue::Soil; }, 5, 2);
    // The map table.
    const Side Table = F.At(0., 0., 29.);
    for (int S : {-1, 1})
        for (int E : {-1, 1})
            Timber(M, Table(S * 9., 0., E * 5.), Table(S * 9.6, 10., E * 5.6), Table.Over, 1.3, 1.3, Hue::Oak, S * 2. + E);
    const Side Top = Table.At(0., 10., 0.).Lean(90.);
    Boards(M, Top, -13., 13., -8., 8., 5, false, 1.6, Hue::Timber, 51.);
    M.Patch(9, 7, [&](int I, int J) -> Mesh::PatchSample {
        const double U = 11.4 - I * 2.85, W = -6.6 + J * 2.2;
        const double Land_ = sin(U * .5) + cos(W * .7 + U * .2);
        const Finish Sheet = Terra::Blend(How.Surface(Finish(0xf0d8a0, .95, 0., .16), Grain::Linen), Land_ > .3 ? Finish(0x8fa25a, .95, 0., .12) : Finish(0x7fa6b8, .95, 0., .12), FMath::Clamp(FMath::Abs(Land_ - .3) * .7, 0., .6));
        const double Curl = FMath::SmoothStep(8.5, 11.4, FMath::Abs(U)) * 1.3;
        return {Top(U, W, 1.9 + Curl), Top.Out, Sheet};
    });
    const uint32 Pieces[] = {0xb02a2e, 0x2a5fa8, 0xb02a2e, 0xe0b040, 0x2a5fa8};
    for (int I = 0; I < 5; ++I)
        Lathe(M, Top(-7. + I * 3.4, Vary(I * 2.3, 4.), 2.), Z, {{1.1, 0., How.Surface(Finish(Pieces[I]), Grain::Wood)}, {.9, .5, How.Surface(Finish(Pieces[I]), Grain::Wood)}, {.45, 1.4, How.Surface(Finish(Pieces[I]), Grain::Wood).Shade(1.1)}, {.75, 2.3, How.Surface(Finish(Pieces[I]), Grain::Wood).Shade(1.3)}, {0., 3., How.Surface(Finish(Pieces[I]), Grain::Wood)}}, 8);
    M.Stem(Top(8.4, 4.6, 1.8), Top(8.4, 4.6, 5.), .7, .6, How.Surface(Hue::Cream, Grain::Bone), 7);
    How.Breathes(Vent::EKind::Wick, Top(8.4, 4.6, 5.), 1.2);
    for (int S : {-1, 1})
    {
        // Standards with shields and spears at both sides of the entrance.
        const V Mast = F(S * 27., 0., 27.);
        Pole(M, Mast, Mast + Z * 46., 1.7, 1.2, Hue::Oak, 8);
        Drape(M, Side(Mast + Z * 43. + F.Out * .8), 12., 29., S > 0 ? Navy : Hue::Crimson, S > 0 ? Crest::Crown : Crest::Sword);
        Finial(M, Mast + Z * 46., 1.4, Hue::Gold);
        const Side Pile = Side(F(S * 36., 0., 16.)).Spin(S * 34.);
        for (int I = -1; I <= 1; ++I)
            Spear(M, Pile(I * 5., 0., 2.), Pile(I * -1.6, 34. + I, -.4 * I), .7);
        Shield(M, Pile.At(0., 8.4, 3.2).Lean(12.), 6.6, S > 0 ? Navy : Hue::Crimson, How.Grand ? Hue::Gold : Hue::Steel);
        if (How.Fine)
            Brazier(M, How, F(S * 15.5, 0., 36.), 13., 3.4);
    }
    if (How.Grand)
    {
        const V Drums = F(-41., 0., -4.);
        const Finish Shell = How.Surface(Hue::Crimson, Grain::Wood), Head = How.Surface(Hue::Cream, Grain::Rawhide);
        Lathe(M, Drums, Z, {{6., 0., Hue::Oak}, {8.4, 1., Hue::Gold}, {8.4, 2., Hue::Gold}, {9.4, 7., Shell},
                            {8.6, 12., Hue::Gold}, {8.8, 13., Hue::Gold}, {8., 13.4, Head}, {0., 13.6, Head}}, 16, .06);
    }
    Crate(M, F(41., 0., -6.), 5., 15., 6.);
}

void Bedroom(Mesh &M, const Side &F, const Look &How)
{
    Cottage Plan;
    Plan.Deep = 21.;
    Plan.Wide = 23.;
    Plan.Wall = 27.;
    Plan.Rise = 41.;
    Plan.Plinth = 7.;
    Plan.Eave = 9.;
    Plan.Porch = 8.;
    Plan.Sag = 5.;
    Plan.Flare = .15;
    Plan.Thatch = true;
    Plan.Roof = How.Surface(Finish(0xb8935a, .97), Grain::Bark);
    Plan.Trim = How.Trim;
    Plan.Wash = How.Surface(Finish(0xecd9b4, .93), Grain::Stone);
    Plan.Key = 61.;
    Plan.Front = {{-6., 6., 0., 20.}};
    const Side Seat = F.At(-7., 0., -13.);
    Cottage Wing = Plan;
    Wing.Deep = 15.;
    Wing.Wide = 14.;
    Wing.Wall = 21.;
    Wing.Rise = 27.;
    Wing.Eave = 7.;
    Wing.Key = 66.;
    Wing.Front = {};
    const House Side_ = Build(M, F.At(26., 0., -9.), Wing);
    const House Home = Build(M, Seat, Plan);
    const Finish Shutter = How.Surface(Hue::Teal, Grain::Wood);
    Door(M, Home.Face.At(-7., 0., 1.4), 11.5, 19.5, Hue::Teal.Shade(.9), Hue::Stone, How.Rail, 62.);
    Pane Light;
    Light.Wide = 10.;
    Light.Tall = 11.;
    Light.Shutters = Light.Flowers = true;
    Light.Shutter = Shutter;
    Window(M, Home.Face.At(11., 10.5, 0.), Light, 63., How);
    Light.Wide = 9.;
    Window(M, Side_.Face.At(0., 8.6, 0.), Light, 64., How);
    Light.Flowers = false;
    Window(M, Home.Left.At(0., 10., 0.), Light, 65., How);
    Rose(M, Home.Face.At(0., 39., 1.8), 6.4, Hue::Oak.Shade(1.2), 66., How);
    Chimney(M, Seat(12., 0., -12.), 5., 34., 74., Hue::Stone, 67., true, How);
    How.Breathes(Vent::EKind::Smoke, Seat(12., 0., -12.) + Z * 83., 5.);
    // The moon over the ridge.
    const V Perch = Home.Ridge(.92);
    Pole(M, Perch, Perch + Z * 9., 1.1, .8, Hue::Oak, 7);
    Emblem(M, Side(Perch + Z * 15.), 7., Crest::Moon, How.Surface(Finish(0xffd768, .35, .3, .55), Grain::Gold));
    if (How.Fine)
        Emblem(M, Side(Perch + Z * 18. + East * 4.), 2., Crest::Star, How.Surface(Finish(0xffe9a0, .35, .3, .8), Grain::Gold));
    // Quilts air on a line.
    const Side Yard = F.At(-28., 0., 24.).Spin(-24.);
    for (int S : {-1, 1})
        Pole(M, Yard(S * 14., 0., 0.), Yard(S * 14.6, 21., 0.), 1.3, 1., Hue::Oak, 7);
    Line(M, Yard(-14.5, 20., 0.), Yard(14.5, 20., 0.), 1.6, .3, Hue::Rope, 8);
    const uint32 Patches[] = {0xe06a5a, 0xf1d18a, 0x4aa394, 0xf0e8d8, 0x6a86c0, 0xd98fb0};
    for (int Q = 0; Q < (How.Fine ? 2 : 1); ++Q)
    {
        const double West = Q ? 1.6 : -11.6, Wide = Q ? 9.6 : 11.6;
        for (int J = 0; J < 5; ++J)
            for (int I = 0; I < 4; ++I)
            {
                auto Hang = [&](double U, double T) { return Yard(West + Wide * U, 18.8 - 13.6 * T, .7 + 1.2 * sin(U * 7. + T * 2.) * (.3 + T)); };
                const Finish Dye = Finish(Patches[(I * 2 + J * 3 + Q) % 6], .95, 0., .06).Woven(Grain::MilledWool);
                M.Patch(4, 4, [&](int C, int R) -> Mesh::PatchSample {
                    const double U = (I + 1. - C / 3.) / 4., T = (J + 1. - R / 3.) / 5.;
                    const V N = ((Hang(U, T - .02) - Hang(U, T + .02)) ^ (Hang(U + .02, T) - Hang(U - .02, T))).GetSafeNormal();
                    const bool Seam = C == 0 || C == 3 || R == 0 || R == 3;
                    return {Hang(U, T), N, Dye.Shade((Seam ? .78 : 1.06) + .16 * cos(U * 7. + T * 2.))};
                });
            }
    }
    LampPost(M, F(13., 0., 33.), F.Over, 23., How);
    Bush(M, Home.Face(-19.6, 0., 5.), {5., 5., 5.}, How.Surface(Hue::Leafage, Grain::Leaf), How.Surface(Finish(0xf0a8d0, .85, 0., .12), Grain::Leaf), 8, 1.);
    Bush(M, Side_.Face(9.5, 0., 6.), {5., 5.4, 5.}, How.Surface(Hue::Leafage, Grain::Leaf).Shade(.9), How.Surface(Finish(0xffe08a, .85, 0., .12), Grain::Leaf), 7, 2.);
    if (How.Grand)
        Bush(M, F(30., 0., 28.), {6., 7., 5.}, How.Surface(Hue::Leafage, Grain::Leaf), How.Surface(Finish(0xf27a7a, .85, 0., .12), Grain::Leaf), 10, 3.);
}

void Garden(Mesh &M, const Side &F, const Look &How)
{
    // The old tree holds the whole garden.
    const V Root = F(4., 0., -13.);
    const Finish Bark(Meadow::Grain::Bark, 0x6d4c36);
    const V Foot = Root - Z * 2., Elbow = Root + V(3., -6., 26.), Crown = Root + V(-1., 2., 52.);
    Terra::Bole(M, Foot, Elbow, Crown, 8.9, Bark, true);
    for (int I = 0; I < 7; ++I)
    {
        const double A = I * Turn / 7. + .3;
        const V N(cos(A), sin(A), 0.);
        Terra::Buttress(M, Root, Terra::BendPoint(Foot, Elbow, Crown, .31),
                        Root + N * (17. + 7. * Chance(I)) - Z * 1.2, 5., Bark);
    }
    const int32 Branches = M.FirstVertex();
    for (int I = 0; I < 11; ++I)
    {
        const double A = I * 2.4, R = I ? 11. + 18. * FMath::Sqrt(I / 11.) : 0.;
        const double High = 23. - R * .86 + Vary(I, 7.);
        const V At = Crown + V(cos(A) * R * .92, sin(A) * R, High);
        const V Bud = Terra::BendPoint(Foot, Elbow, Crown, .53 + .027 * I);
        const V Bend = Crown + V(cos(A) * R * .53, sin(A) * R * .53, High * .1 - 6.);
        Terra::Limb(M, Bud, Bend, At, 3.4, 1.2, Bark);
        const Finish Green = Terra::Blend(Finish(0x164734, .78, 0., .065), Finish(0x98b64b, .71, 0., .09),
                                          .09 + .28 * Chance(I + .5) + .26 * High / 24.);
        Terra::Canopy(M, At, V(12.1, 13.8, 7.4) * (1. + Vary(I + .2, .13)), Green, Vary(I, .29), true);
        const V Lip = At + V(cos(A) * 8., sin(A) * 9., -3.);
        Terra::Canopy(M, Lip, V(7.7, 10.3, 4.8), Green.Shade(.62), -.19 * sin(A), true);
        if (I % 2 == 0)
            for (int K = 0; K < 3; ++K)
            {
                const double B = 2.2 + K * .95 + I;
                M.Oval(At + V(cos(B) * 11.4, sin(B) * 12.4, -4.6 + K), V(1.9), How.Grand ? How.Surface(Finish(0xffc23a, .35, .3, .5), Grain::Gold) : How.Surface(Finish(0xd6382f, .5, 0., .12), Grain::Leaf), 8, true);
            }
    }
    M.Stir(Branches, Mesh::EStir::Leaves, [&](const V &P) { return FMath::Min(1.5, .03 * (P - Crown).Size()); });
    for (int S : {-1, 1})
        Lantern(M, Crown + V(-17., S * 15., 4.), 2.8, How.Surface(Finish(0xffc255, .7, 0., 1.4), Grain::Crystal));
    // A swing on the strong branch.
    if (How.Fine)
    {
        const V Seat = F(-19., 9., -8.);
        const int32 Swing = M.FirstVertex();
        for (int S : {-1, 1})
            M.Stem(Seat + East * (S * 4.), Seat + V(1., S * 3.4, 42.), .3, .3, Hue::Rope, 5);
        Chunk(M, Side(Seat), 5.6, .6, 2.3, Hue::Timber, 3.);
        M.Stir(Swing, Mesh::EStir::Hanging, [&](const V &P) { return .09 * (Seat.Z + 42. - P.Z); });
    }
    // Raised beds. Every row grows something else.
    auto Bed = [&](const Side &At, double Wide, int Crop) {
        for (int E = 0; E < 4; ++E)
        {
            const bool Long = E % 2 == 0;
            Boards(M, Side(At).Spin(E * 90.).At(0., 0., Long ? 5.4 : Wide), Long ? -Wide : -5.4, Long ? Wide : 5.4, 0., 6., 2, false, 1.1, Hue::Timber, Crop * 7. + E);
        }
        for (int S : {-1, 1})
            for (int E : {-1, 1})
                Timber(M, At(S * Wide, -.4, E * 5.4), At(S * Wide, 7.4, E * 5.4), At.Over, 1.2, 1.2, Hue::Oak, S + E * 3.);
        M.Block(At(0., 4.4, 0.), {5.2, Wide, .9}, Hue::Soil, FRotator(0., 0., 0.));
        const int Total = FMath::RoundToInt(Wide / 2.1);
        for (int I = 0; I < Total; ++I)
            for (int R : {-1, 1})
            {
                const V P = At(Wide * (-.86 + 1.72 * (I + .5) / Total), 5.2, R * 2.5);
                const double K = Crop * 13. + I * 2. + R;
                if (Crop == 0)
                {
                    for (int L = 0; L < 7; ++L)
                        Terra::Broadleaf(M, P, V(cos(L * .9 + K), sin(L * .9 + K), .75) * 3.4, 1.7, .4, Tint(How.Surface(Finish(0x8fbf62, .9, 0., .08), Grain::Leaf), K + L, .2));
                    M.Oval(P + Z * 1.3, V(1.6, 1.6, 1.5), How.Surface(Finish(0xb8d987, .9, 0., .1), Grain::Leaf), 8, true);
                }
                else if (Crop == 1)
                {
                    M.Stem(P, P + Z * 9., .4, .3, Hue::Pale, 4);
                    Terra::Canopy(M, P + Z * 5., {2.1, 2.1, 4.2}, Tint(How.Surface(Hue::Leafage, Grain::Leaf), K, .2));
                    for (int L = 0; L < 5; ++L)
                        M.Oval(P + V(cos(L * 1.9 + K) * 2., sin(L * 1.9 + K) * 2., 2.6 + L * 1.2), V(.85), How.Surface(Finish(0xe33a28, .5, 0., .15), Grain::Leaf), 6, true);
                }
                else
                {
                    const double Tall = 11. + 4. * Chance(K);
                    M.Stem(P, P + Z * Tall, .45, .35, How.Surface(Hue::Leafage, Grain::Leaf), 5);
                    for (int L = 0; L < 2; ++L)
                        Terra::Broadleaf(M, P + Z * (Tall * (.4 + .2 * L)), V(-1., L ? 2.6 : -2.6, .8) * 1.4, 1.3, .3, How.Surface(Hue::Leafage, Grain::Leaf));
                    const Side Face = Side(P + Z * Tall).Lean(24.);
                    for (int L = 0; L < 10; ++L)
                        Terra::Broadleaf(M, Face.O, (Face.Over * cos(L * Turn / 10.) + Face.Rise * sin(L * Turn / 10.)) * 3.1, .8, .1, How.Surface(Finish(0xffc12e, .85, 0., .2), Grain::Leaf));
                    M.Oval(Face.O, {.8, 1.4, 1.4}, How.Surface(Finish(0x5a3420, .95), Grain::Leaf), 8, true);
                }
            }
    };
    Bed(F.At(-31., 0., 17.).Spin(-30.), 11., 0);
    Bed(F.At(32., 0., 15.).Spin(32.), 11., 1);
    if (How.Fine)
        Bed(F.At(38., 0., -8.).Spin(74.), 10., 2);
    else
        Tuft(M, F(38., 0., -8.), 7., How.Surface(Hue::Leafage, Grain::Leaf), 3.);
    // Roses over the gate.
    const Side Gate = F.At(0., 0., 42.);
    const Finish Whitewash = How.Surface(Hue::Cream, Grain::Wood);
    for (double E : {-2.4, 2.4})
        for (int S : {-1, 1})
            Timber(M, Gate(S * 9., 0., E), Gate(S * 9., 18., E), Gate.Over, .9, .9, Whitewash.Shade(.8), S + E);
    for (double E : {-2.4, 2.4})
        Beam(M, [&](double T) { const double A = UE_DOUBLE_PI * (T - .5); return Gate(sin(A) * 9., 18. + cos(A) * 8., E); }, 10, Gate.Out, .9, .9, Whitewash.Shade(.8), E);
    for (int I = 0; I < 22; ++I)
    {
        const double A = UE_DOUBLE_PI * (I / 21. * 1.5 - .75);
        const double U = FMath::Abs(A) < UE_DOUBLE_PI * .5 ? sin(A) * 9.4 : FMath::Sign(A) * 9.4, W = FMath::Abs(A) < UE_DOUBLE_PI * .5 ? 18. + cos(A) * 8.4 : 18. - (FMath::Abs(A) - UE_DOUBLE_PI * .5) * 18.;
        const V P = Gate(U, W, Vary(I, 1.6));
        Terra::Canopy(M, P, V(3., 2.6, 2.4), Tint(How.Surface(Hue::Leafage, Grain::Leaf).Shade(.9), I, .2), Vary(I, .4));
        const Finish Petal = How.Surface(Finish(I % 3 ? 0xe8476a : 0xffd0dc, .8, 0., .14), Grain::Leaf);
        for (int K = 0; K < 2; ++K)
            M.Oval(P + Gate.Out * 2.7 + V(0., Vary(I + K * 2.1, 2.), Vary(I + K * 3.3, 1.8)), V(1.), Petal.Shade(1. + Vary(I + K, .15)), 6, true);
    }
    Fence(M, 47., .3, 1.6, 7.5, Whitewash.Shade(.75), false);
    Fence(M, 47., -.3, -1.6, 7.5, Whitewash.Shade(.75), false);
    // Stepping stones from the gate to the tree.
    for (int I = 0; I < 6; ++I)
        Terra::Outcrop(M, F(Vary(I * 2.7, 3.), -.5, 37. - I * 6.6), {3.2, 3.8, 1.8}, Tint(Hue::Stone, I, .15), .1);
    // Straw hives.
    for (int I = 0; I < (How.Fine ? 2 : 1); ++I)
    {
        const V P = F(-39. + I * 7., 0., -12. - I * 7.);
        Chunk(M, Side(P + Z * 2.), 3.8, 2., 3.8, Hue::Timber, I);
        Lathe(M, P + Z * 4., Z, {{4., 0., How.Surface(Hue::Straw, Grain::Cord).Shade(.7)}, {4.4, 1.2, How.Surface(Hue::Straw, Grain::Cord)}, {4., 2.2, How.Surface(Hue::Straw, Grain::Cord).Shade(.75)}, {4.1, 3.4, How.Surface(Hue::Straw, Grain::Cord)}, {3.5, 4.4, How.Surface(Hue::Straw, Grain::Cord).Shade(.75)}, {3.3, 5.6, How.Surface(Hue::Straw, Grain::Cord)}, {2.2, 6.6, How.Surface(Hue::Straw, Grain::Cord).Shade(.8)}, {1.6, 7.6, How.Surface(Hue::Straw, Grain::Cord).Shade(1.1)}, {0., 8.4, How.Surface(Hue::Straw, Grain::Cord)}}, 13);
        M.Oval(P + V(-4.2, 0., 5.6), {.5, 1., .8}, Hue::Grout, 7, true);
    }
    for (int I = 0; I < 26; ++I)
    {
        const double A = I * 2.4, R = 16. + 28. * Chance(I * 1.7);
        const V P = V(cos(A) * R, sin(A) * R, Deck);
        if (I % 3)
            Tuft(M, P, 3.6, How.Surface(Hue::Leafage, Grain::Leaf).Shade(1.2), I);
        else
            M.Oval(P + Z * 1.6, V(.9), How.Surface(Finish(I % 2 ? 0xffd45a : 0xf0f0ff, .85, 0., .2), Grain::Leaf), 6, true);
    }
}

void Library(Mesh &M, const Side &F, const Look &How)
{
    Cottage Plan;
    Plan.Deep = 25.;
    Plan.Wide = 25.;
    Plan.Wall = 41.;
    Plan.Rise = 36.;
    Plan.Plinth = 15.;
    Plan.Eave = 6.;
    Plan.Roof = How.Surface(Hue::Teal, Grain::Stone);
    Plan.Trim = How.Trim;
    Plan.Key = 71.;
    Plan.Braces = false;
    Plan.Front = {{-7., 7., 0., 22.}};
    const Side Seat = F.At(-7., 0., -13.);
    const House Home = Build(M, Seat, Plan);
    Door(M, Home.Face.At(0., 0., 2.), 13., 21.5, How.Surface(Finish(0x6b3d2a, .82), Grain::Wood), Hue::Stone, How.Rail, 72.);
    Stairs(M, Home.Face.At(0., 0., 3.), 18., 2, 2., 4., Hue::Stone, 73.);
    Pane Tall;
    Tall.Wide = 8.6;
    Tall.Tall = 22.;
    Tall.Arch = Tall.Stone = true;
    Tall.Trim = Hue::Stone.Shade(1.1);
    Tall.Up = 5;
    Tall.Stained = How.Fine;
    for (int S : {-1, 1})
        Window(M, Home.Face.At(S * 16.8, 15., 1.), Tall, S + 74., How);
    for (double U : {-12., 2.})
        Window(M, Home.Left.At(U + 5., 15., 1.), Tall, U + 78., How);
    // A great window under the gable, over a carved book.
    Rose(M, Home.Face.At(0., 53., .6), 8.2, Hue::Stone, 75., How);
    Book(M, How, Home.Face.At(0., 32., 3.4).Lean(14.), 8., Hue::Crimson);
    // The round tower carries a dome that opens to the sky.
    Turret Tower;
    Tower.Foot = 16.;
    Tower.Head = 14.6;
    Tower.Wall = 62.;
    Tower.Masonry = 1.;
    Tower.Rock = How.Surface(Finish(0x9a9088, .88), Grain::Stone);
    Tower.Key = 76.;
    const Side Base = F.At(27., 0., -14.);
    const Drum Wall{Base, Tower.Foot, Tower.Head, Tower.Wall};
    const double Girth = Turn * Wall.Mean();
    Masonry(M, Wall, 0., Girth, 0., 60., 6., 8.8, 1.3, Tower.Rock, 77.);
    for (int I = 0; I < 18; ++I)
        Block(M, Wall, Girth * I / 18. + .15, Girth * (I + 1.) / 18. - .15, 58., 63., 2.8, Tint(Hue::Stone.Shade(1.15), I * 1.3, .1), I);
    Tall.Tall = 17.;
    Tall.Up = 4;
    Tall.Wide = 7.;
    for (int I = 0; I < 3; ++I)
        Window(M, Wall.At(-15. + 14. * I, 14. + 13. * I, .8), Tall, I + 90., How);
    const V Dome = Base(0., 63., 0.);
    const Finish Roof = How.Surface(Hue::Teal, Grain::Bronze);
    M.Patch(33, 11, [&](int I, int J) -> Mesh::PatchSample {
        const double A = (I % 32) * Turn / 32., E = J / 10. * UE_DOUBLE_PI * .5;
        const V N(cos(A) * cos(E), sin(A) * cos(E), sin(E));
        const double Panel = I % 4 == 0 ? .7 : 1.;
        return {Dome + N * V(16., 16., 15.5), N, Roof.Shade(Panel * (.75 + .5 * sin(E)))};
    });
    for (int I = 0; I < 8; ++I)
    {
        const double A = I * Turn / 8.;
        Beam(M, [&](double T) { const double E = T * UE_DOUBLE_PI * .5; return Dome + V(cos(A) * cos(E) * 16.3, sin(A) * cos(E) * 16.3, sin(E) * 15.8); }, 9, V(-sin(A), cos(A), 0.), .8, .6, How.Rail, I, false);
    }
    Lathe(M, Dome - Z, Z, {{16.4, 0., How.Rail.Shade(.7)}, {17.4, 1., How.Rail.Shade(1.1)}, {17., 2.4, How.Rail}, {15.8, 2.6, How.Rail}}, 32);
    // The slit with the telescope.
    const V Aim = V(-.72, -.2, .66).GetSafeNormal();
    const V Eye = Dome + Z * 3.;
    Lathe(M, Eye + Aim * 9., Aim, {{4.6, 0., Hue::Grout}, {4.6, 5., Hue::Copper}, {3.2, 5.2, Hue::Gold}, {3.2, 12., Hue::Copper.Shade(1.1)}, {3.8, 12.3, Hue::Gold}, {3.8, 14.4, Hue::Gold.Shade(1.2)}, {3.1, 14.4, How.Surface(Finish(0x9fe4ff, .1, 0., 1.), Grain::Crystal)}, {0., 14.8, How.Surface(Finish(0xe2f9ff, .1, 0., 1.2), Grain::Crystal)}}, 14);
    Finial(M, Dome + Z * 15.6, 1.4, How.Rail);
    // An open book as tall as a visitor, and a few that were never put back.
    const Side Stand = F.At(-27., 0., 28.).Spin(-20.);
    Chunk(M, Stand.At(0., 1.2, 0.), 5., 1.2, 4., Hue::Oak, 1.);
    Timber(M, Stand(0., 1., 0.), Stand(0., 10., 0.), Stand.Over, 1.8, 1.8, Hue::Oak, 2.);
    Book(M, How, Stand.At(0., 14., 0.).Lean(38.), 8.5, How.Grand ? Finish(0x5b3b98, .7) : Hue::Azure);
    Books(M, How, F(-14., 0., 33.), 4, 4.2, 1.);
    Books(M, How, F(17., 0., 30.), How.Fine ? 6 : 3, 4.4, 2.);
    Books(M, How, F(25.5, 0., 26.), 3, 4., 4.);
    LampPost(M, F(10., 0., 36.), F.Over, 25., How);
    if (How.Fine)
        LampPost(M, F(-37., 0., 12.), F.Over, 23., How);
    if (How.Grand)
        Drape(M, Wall.At(0., 57., 3.6), 9., 17., Hue::Teal, Crest::Star);
}

void FishingDock(Mesh &M, const Side &F, const Look &How)
{
    const Finish Deep = How.Surface(Finish(0x0e4f74, .18, 0., .1), Grain::Water);
    const Finish Shoal = How.Surface(Finish(0x2f9fae, .2, 0., .16), Grain::Water);
    const Finish Foam = How.Surface(Finish(0xd8f6f2, .5, 0., .3), Grain::Water);
    // A plan has a muted, motionless pond. Only a built dock has live water.
    if (!How.Dock)
    {
        Disc(M, V(0, 0, 6.4), 49.5, .3, [&](double A, double T) {
            const double Wave = .5 + .5 * sin(T * 23. + 2.4 * sin(A * 3.) + A);
            return Terra::Blend(Terra::Blend(Deep, Shoal, FMath::Pow(T, 3.) + .22 * Wave), Foam, T > .95 ? .5 : 0.);
        }, 60, 16);
        for (int I = 0; I < (How.Village ? 0 : 46); ++I)
        {
            // Broken light on the ripples.
            const double A = I * 2.4, R = 46. * FMath::Sqrt(Chance(I + .5));
            const V P(cos(A) * R, sin(A) * R, 6.95);
            const double Wide = 2. + 3.6 * Chance(I);
            M.Quad(P - East * Wide, P + South * .6, P + East * Wide, P - South * .6, Foam.Shade(.8), Z);
        }
    }
    for (int I = 0; I < 17; ++I)
    {
        const double A = I * Turn / 17. + .2;
        const V N(cos(A), sin(A), 0.);
        if (N.X > -.75)
            Terra::Outcrop(M, N * (47. + Vary(I, 2.)) + Z * 6.4, V(5., 6., 3.6) * (.7 + .7 * Chance(I)), Tint(Hue::Bluestone, I, .2), .4);
        if (I % 3 == 0)
            for (int K = 0; K < 6; ++K)
            {
                const V P = N * 44. + V(Vary(I + K, 3.), Vary(I + K * 2.3, 3.), 6.);
                M.Stem(P, P + V(Vary(K, 2.), Vary(K + .5, 2.), 12. + 5. * Chance(K + I)), .45, .15, How.Surface(Hue::Leafage, Grain::Leaf), 4);
                if (K % 2)
                    M.Stem(P + Z * 11., P + Z * 15., .85, .8, How.Surface(Finish(0x6b4226), Grain::Leaf), 6);
            }
    }
    for (int I = 0; I < 5; ++I)
    {
        const V P(28. - I * 4. + Vary(I, 3.), -36. + I * 4. + Vary(I + 2., 4.), 7.);
        Disc(M, P, 3.1 + Vary(I, .8), .3, [&](double A, double T) { return How.Surface(Finish(0x4f9a4a, .7, 0., .06), Grain::Leaf).Shade(.8 + .3 * T + .12 * cos(A * 9.)); }, 12, 3);
        if (I % 2 == 0)
            for (int L = 0; L < 8; ++L)
                Terra::Broadleaf(M, P + Z * .5, V(cos(L * .8), sin(L * .8), .8) * 2.4, .9, .1, How.Surface(Finish(0xf4c4e0, .8, 0., .2), Grain::Leaf));
    }
    // The pier comes in from the front, turns, and carries the boathouse.
    const double Top = 7.;
    auto Pier = [&](double West, double Right, double Low, double High, bool Lengthwise, double Key) {
        const Side Up = F.At(0., Top, 0.).Lean(90.);
        Boards(M, Up, West, Right, Low, High, FMath::Max(3, FMath::RoundToInt((Lengthwise ? High - Low : Right - West) / 5.)), !Lengthwise, 1.4, Finish(0xa8835c, .92), Key);
        for (double U : {West + 2., Right - 2.})
            for (double D = Low + 3.; D < High; D += 13.)
            {
                Pole(M, F(U, -5., -D), F(U, Top + 4.6, -D), 1.7, 1.6, Hue::Oak, How.Village ? 16 : 8);
                if (How.Village)
                {
                    const V Head = F(U, Top + 3.5, -D);
                    M.Stem(Head, Head + Z * .55, 1.83, 1.83, Hue::Iron, 16, true);
                    M.Stem(Head + Z * 1.15, Head + Z * 1.4, .49, .36, Hue::Copper, 10, true);
                }
                if (How.Dock)
                    How.Dock->Piles.Add(F(U, 0., -D));
                else if (!How.Village)
                    Lathe(M, F(U, -2.3, -D), Z, {{2.6, 0., Foam}, {2.9, .1, Foam}}, 9);
                Line(M, F(U, Top + 2.6, -D), F(U, Top + 2.9, -D), 0., 2.05, Hue::Rope, 1);
            }
        for (double D : {Low + 2., High - 2.})
            Timber(M, F(West, Top - 1.2, -D), F(Right, Top - 1.2, -D), Z, 1.2, 1.2, Hue::Oak, D);
    };
    Pier(-9., 9., -50., -6., true, 81.);
    Pier(-13., 40., -6., 32., false, 82.);
    if (How.Village)
    {
        for (int S : {-1, 1})
        {
            // A wet tide line and two courses of rope on the approach.
            for (int I = 0; I < 4; ++I)
            {
                const V Post = F(S * 7., Top + 4., 47. - I * 13.);
                if (I)
                    Line(M, Post, Post + F.Out * 13., 1.25, .36, Hue::Rope, 8);
                const V Wet = Post - Z * 13.;
                M.Stem(Wet, Wet + Z * 1.8, 1.79, 1.74, Hue::Oak.Shade(.52), 14, true);
                for (double H : {-.85, -.37})
                    M.Stem(Post + Z * H, Post + Z * (H + .41), 1.96, 1.96, Hue::Rope, 14, true);
            }
            for (int I = 0; I < 9; ++I)
            {
                const V Nail = F(S * 5.4, Top + 1.34, 47.55 - I * 44. / 9.);
                M.Stem(Nail - Z * .45, Nail + Z * .46, .36, .3, Hue::Iron.Shade(1.4), 8, true);
            }
        }
    }
    Cottage Plan;
    Plan.Deep = 14.;
    Plan.Wide = 17.;
    Plan.Wall = 23.;
    Plan.Rise = 25.;
    Plan.Plinth = 2.;
    Plan.Eave = 6.;
    Plan.Porch = 6.;
    Plan.Roof = How.Surface(Hue::Teal, Grain::Stone);
    Plan.Trim = How.Trim;
    Plan.Wash = How.Surface(Finish(0x9fb7b0, .93), Grain::Stone);
    Plan.Key = 83.;
    const House Home = Build(M, F.At(19., Top + 1.2, -15.), Plan);
    for (int I = 0; I < 2; ++I)
        Boards(M, I ? Home.Left : Home.Face, I ? -14. : -17., I ? 14. : 17., 2., 23., I ? 7 : 9, true, .9, Finish(0x7fa09c, .92), 84. + I * 11.);
    Door(M, Home.Face.At(-7., 0., .9), 9.5, 17., How.Surface(Finish(0xb0603a, .85), Grain::Wood), Hue::Pale, How.Rail, 85.);
    Pane Light;
    Light.Wide = 8.;
    Light.Tall = 9.;
    Light.Shutters = true;
    Light.Shutter = Hue::Crimson;
    Light.Trim = Hue::Cream.Shade(.85);
    Window(M, Home.Face.At(8., 8., .8), Light, 86., How);
    Fish(M, How, Home.Face.At(0., 32., 2.6), 7.6, How.Tier > 3 ? Hue::Gold : How.Surface(Finish(0x4aa8c8, .4, .2, .1), Grain::Scales));
    // A rowing boat with a patched sail.
    const Side Boat = F.At(-31., -1.4, 9.).Spin(-68.);
    if (How.Dock)
    {
        How.Dock->Boat = Boat.O;
        How.Dock->Keel = Boat.Over;
    }
    auto Hull = [&](double U, double T) {
        // Normal probes straddle the ends. A fractional power of a negative
        // beam gives NaN positions on both sides of the bow and stern.
        U = FMath::Clamp(U, -1., 1.);
        const double Beam_ = 7.2 * FMath::Pow(1. - FMath::Pow(FMath::Abs(U), 2.4), .7), Sheer = 2.2 + 4.2 * U * U;
        const double A = T * UE_DOUBLE_PI;
        return Boat(U * 17., Sheer - 7. * sin(A) * (1. - .45 * U * U) + 3.4, cos(A) * Beam_);
    };
    const int32 HullStart = M.FirstVertex();
    for (int In : {0, 1})
        M.Patch(17, 11, [&](int I, int J) -> Mesh::PatchSample {
            const double U = (In ? 8 - I : I - 8) / 8.02, T = J / 10.;
            const V N = ((Hull(U + .01, T) - Hull(U - .01, T)) ^ (Hull(U, T + .01) - Hull(U, T - .01))).GetSafeNormal() * (In ? 1. : -1.);
            const Finish Wood = In ? Hue::Timber.Shade(.6) : (J % 10 == 0 || J == 1 || J == 9) ? Hue::Teal : Hue::Timber.Shade(J % 2 ? .85 : 1.1);
            return {Hull(U, T) + N * (In ? .2 : .5), N, How.Surface(Wood, Grain::Wood)};
        });
    if (How.Village)
        M.AlongTimber(HullStart, Boat.Over);
    for (int S : {-1, 1})
        Beam(M, [&](double T) { return Hull(-1. + 2. * T, S > 0 ? 0. : 1.) + Z * .3; }, 14, Z, .7, .8, How.Rail, S);
    if (How.Village)
        for (int S : {-1, 1})
        {
            for (double T : {.13, .24, .35})
                Beam(M, [&](double U) {
                    return Hull(U * 2. - 1., S > 0 ? T : 1. - T) + Boat.Out * (.48 * S);
                }, 24, Z, .25, .22, T < .2 ? Hue::Pale : Hue::Oak, S + T, false);
            Line(M, Boat(11., 8., S * 3.), F(-7., Top + 4., S > 0 ? 34. : 8.), 2., .29, Hue::Rope, 10);
        }
    for (double U : {-7., 6.})
        Timber(M, Boat(U, 4.4, -6.), Boat(U, 4.4, 6.), Z, .5, 1.6, Hue::Pale, U);
    Pole(M, Boat(1., 0., 0.), Boat(1., 45., 0.), 1.2, .8, Hue::Oak, 8);
    const Finish Canvas(Grain::Canvas, 0xf2e2bc);
    auto Sail = [&](double U, double T) { return Boat(2.2 + (1. - T) * U * 17., 9. + 33. * T + 2. * U * (1. - T), 3.8 * sin(U * UE_DOUBLE_PI * .8) * (1. - T)); };
    for (int H : {-1, 1})
        M.Patch(8, 10, [&](int I, int J) -> Mesh::PatchSample {
            const double U = (H > 0 ? 7 - I : I) / 7., T = J / 9.;
            const V N = ((Sail(U, FMath::Min(1., T + .02)) - Sail(U, T - .02)) ^ (Sail(U + .02, T) - Sail(U - .02, T))).GetSafeNormal() * H;
            return {Sail(U, T) + N * .1, N.IsNearlyZero() ? Boat.Out * H : N, (J == 3 || J == 4 ? Hue::Teal.Woven(Grain::Canvas) : Canvas).Shade(.86 + .2 * U)};
        });
    Timber(M, Boat(1., 9., 0.), Boat(20., 11., 0.), Z, .7, .7, Hue::Oak, 3.);
    Flag(M, Boat(1., 45., 0.), 3., Hue::Crimson, .5, How.Village);
    // The catch dries on a rack.
    const Side Dry = F.At(-7., Top + 1.4, -20.);
    for (int S : {-1, 1})
        for (int E : {-1, 1})
            Timber(M, Dry(S * 8., 0., E * 4.), Dry(S * 8., 17., 0.), Dry.Over, .8, .8, Hue::Oak, S + E * 2.);
    Timber(M, Dry(-9.6, 16.4, 0.), Dry(9.6, 16.4, 0.), Z, .8, .8, Hue::Timber, 5.);
    for (int I = 0; I < (How.Fine ? 5 : 3); ++I)
        Fish(M, How, Dry.At(-6.4 + I * 3.2, 11.4, .6).Roll(-90.), 3.9, Tint(How.Surface(Finish(I % 2 ? 0x7fb6c8 : 0xd09a78, .4, .15), Grain::Scales), I, .15));
    Barrel(M, F(33., Top + 1.4, 3.), 4.2, 8.);
    Crate(M, F(24., Top + 1.4, 3.), 3.8, 12., 7.);
    Fish(M, How, F.At(24., Top + 10.4, 3.4).Lean(80.), 3.6, How.Surface(Finish(0x8fc4d4, .4, .15), Grain::Scales));
    const V Lamp = F(-7., Top + 1., 39.);
    LampPost(M, Lamp, -F.Over, 21., How);
    if (How.Grand)
    {
        Flag(M, Home.Ridge(.94), 14., Hue::Teal, .8, How.Village);
        LampPost(M, F(38., Top + 1., 4.), F.Out, 19., How);
    }
}

void Workshop(Mesh &M, const Side &F, const Look &How)
{
    Cottage Plan;
    Plan.Deep = 21.;
    Plan.Wide = 22.;
    Plan.Wall = 35.;
    Plan.Rise = 29.;
    Plan.Plinth = 9.;
    Plan.Eave = 6.;
    Plan.Roof = How.Surface(Hue::Teal, Grain::Stone);
    Plan.Trim = How.Trim;
    Plan.Key = 101.;
    Plan.Front = {{-9., 9., 0., 22.}};
    const Side Seat = F.At(-11., 0., -14.);
    const House Home = Build(M, Seat, Plan);
    Door(M, Home.Face.At(-1., 0., 1.6), 17., 24., How.Surface(Finish(0x9a6034, .85), Grain::Wood), Hue::Stone, How.Rail, 102., true);
    Chimney(M, Seat(-14., 0., -11.), 5.4, 30., 74., Hue::Stone, 103., true, How);
    How.Breathes(Vent::EKind::Smoke, Seat(-14., 0., -11.) + Z * 83., 5.4);
    // Brass wheels turn on the front wall.
    const Finish Brass = Hue::Gold.Shade(.9);
    Gear(M, Home.Face.At(-5., 41.5, 2.6), 9.6, 14, Brass);
    Gear(M, Home.Face.At(9.3, 35., 2.8), 6., 9, Hue::Copper, .5);
    if (How.Fine)
        Gear(M, Home.Face.At(4.4, 51.4, 2.8), 4.4, 7, Hue::Steel.Shade(.8), .3);
    Pane Light;
    Light.Wide = 7.;
    Light.Tall = 10.;
    Window(M, Home.Face.At(16.5, 12., 0.), Light, 104., How);
    // An open shed with the bench.
    const Side Shed = F.At(27., 0., -9.);
    for (double U : {-13., 14.})
        for (double D : {-13., 14.})
            Timber(M, Shed(U, 0., D), Shed(U, D > 0. ? 25. : 33., D), Shed.Over, 1.6, 1.6, Hue::Oak, U + D);
    for (double U : {-13., 14.})
        Timber(M, Shed(U, 34., -15.), Shed(U, 24.6, 18.), Shed.Over, 1.4, 1.4, Hue::Oak, U);
    Timber(M, Shed(-15.6, 25.6, 14.), Shed(17., 25.6, 14.), Z, 1.6, 1.6, Hue::Oak, 1.);
    auto Lean = [&](double U, double T, double D) { return Shed(U, 26.2 + 9.6 * T, 19. - 35. * T) + (Z + Shed.Out * .27).GetSafeNormal() * D; };
    Skin(M, Lean, -17., 18., 0., 1., 1, 1, [&](V, double, double) { return Plan.Roof.Shade(.2); });
    Tiling Lay;
    Lay.Rows = 6;
    Tiles(M, Lean, [](double) { return TPair<double, double>(-17., 18.); }, [](double) { return 6.6; }, Lay, Plan.Roof, 105.);
    Boards(M, Shed.At(0., 0., -13.), -13., 14., 0., 30., 8, true, 1., Hue::Timber.Shade(.7), 106.);
    const Side Bench = Shed.At(0., 11., 3.).Lean(90.);
    Boards(M, Bench, -11., 12., -5., 5., 3, false, 1.8, Hue::Pale, 107.);
    for (double U : {-9., 10.})
        for (double D : {-3.6, 3.6})
            Timber(M, Shed(U, 0., 3. + D), Shed(U, 11., 3. + D), Shed.Over, 1.2, 1.2, Hue::Oak, U + D);
    Chunk(M, Shed.At(-7., 14.6, 4.), 2.4, 1.9, 1.8, Hue::Iron, 1.);
    M.Stem(Shed(-2., 13., 5.), Shed(4., 13.4, 2.), .7, .7, Hue::Timber, 6);
    Chunk(M, Shed.At(4., 13.8, 2.).Spin(25.), 1.1, .9, 2.1, Hue::Steel, 2.);
    Lantern(M, Shed(1., 25., 13.), 3., How.Surface(Finish(0xffbc4c, .7, 0., 1.4), Grain::Crystal));
    // Tools hang on the back wall.
    for (int I = 0; I < 4; ++I)
    {
        const Side Hook = Shed.At(-8. + I * 5.5, 24., -11.4);
        M.Stem(Hook(0., 0., 0.), Hook(0., -7., 0.), .6, .5, Hue::Pale, 5);
        Chunk(M, Hook.At(I % 2 ? 0. : 1., -7.4, 0.), I % 2 ? 1. : 2.2, I % 2 ? 1.9 : .9, .6, Hue::Steel, I);
    }
    if (How.Fine)
    {
        // The hoist: a mast, a braced boom, a rope and its load.
        const V Foot = F(-39., 0., 9.);
        const V Head = Foot + Z * 56.;
        Timber(M, Foot, Head, F.Out, 2.1, 2.1, Hue::Oak, 6.);
        const V Boom = V(-.93, .1, .2).GetSafeNormal();
        Timber(M, Head - Z * 8., Head - Z * 8. + Boom * 27., Boom ^ Z, 1.5, 1.7, Hue::Timber, 7.);
        Timber(M, Head - Z * 24., Head - Z * 6. + Boom * 15., Boom ^ Z, 1.2, 1.2, Hue::Timber, 8.);
        Line(M, Head, Head - Z * 8. + Boom * 26., -.4, .35, Hue::Rope, 4);
        const V Tip = Head - Z * 9.6 + Boom * 25.;
        Gear(M, Side(Tip + Z * 2. - (Boom ^ Z) * 1.2, Boom ^ Z), 2.6, 8, Hue::Iron.Shade(1.4));
        const int32 Load = M.FirstVertex();
        M.Stem(Tip, Tip - Z * 19., .35, .35, Hue::Rope, 5);
        Crate(M, Tip - Z * 30., 4.6, 24., 9.);
        for (int I = 0; I < 4; ++I)
            M.Stem(Tip - Z * 18.6, Tip + V(I < 2 ? 4.2 : -4.2, I % 2 ? 4.2 : -4.2, -21.), .28, .28, Hue::Rope, 4);
        M.Stir(Load, Mesh::EStir::Hanging, [&](const V &P) { return .06 * (Tip.Z - P.Z); });
        for (int I = 0; I < 3; ++I)
            Timber(M, Foot + V(cos(I * 2.1), sin(I * 2.1), 0.) * 9., Foot + Z * 13., Z, 1.1, 1.1, Hue::Oak, I);
    }
    Logs(M, F(4., 0., 31.), F.Over, 9.5, 3, 2.5);
    for (int I = 0; I < 5; ++I)
        Block(M, F.At(28., .4 + I * 1.2, 28.).Lean(90.), -11. + Vary(I, 1.), 11. + Vary(I + .4, 1.), -4.4 + Vary(I + .7, .5), 4.4, 1.1, Tint(Hue::Pale, I, .15), I, .06);
    Barrel(M, F(-21., 0., 30.), 4.6, 9.);
    if (How.Grand)
        Drape(M, Home.Face.At(-16.6, 31., 3.), 7., 18., Hue::Teal, Crest::Crown);
    Flag(M, Home.Ridge(-.9), 15., Hue::Crimson, .8, How.Village);
}

void Vault(Mesh &M, const Side &F, const Look &How)
{
    const Finish Rock(Meadow::Grain::Rock, 0x7d8494);
    const Side Seat = F.At(0., 0., -14.);
    const double Half = 27., Deep_ = 21., Tall = 47.;
    for (int I = 0; I < 4; ++I)
    {
        const bool Ends = I % 2 == 0;
        const Side W = Seat.Spin(I * 90.);
        auto Face = [&](double U, double T, double D = 0.) {
            const double In = 1. - .1 * T / Tall;
            return W(U * In, T, (Ends ? Deep_ : Half) * In + D);
        };
        const double Wide = Ends ? Half : Deep_;
        Masonry(M, Face, -Wide, Wide, 0., Tall, 9.4, 15., 2., Rock, 111. + I * 9., I == 0 ? Gaps{{-13., 13., 8., 36.}} : Gaps(), .4);
        Block(M, Face, -Wide - 1.6, Wide + 1.6, 0., 6.4, 3.6, Hue::Bluestone.Shade(.8), I);
        Block(M, Face, -Wide - 1.8, Wide + 1.8, Tall - 5.4, Tall, 3.2, Rock.Shade(1.2), I + 4.);
        for (int K = 0; K < 7; ++K)
        {
            // Battlements, and iron studs under them.
            const double U = -Wide + Wide * 2. * (K + .5) / 7.;
            if (K % 2 == 0)
                Chunk(M, Side(Face(U, Tall + 2.8, .8), W.Out), Wide / 7.6, 3.4, 2.4, Tint(Rock.Shade(1.1), K + I * 7., .12), K);
            M.Oval(Face(U, Tall - 2.7, 3.4), V(1.1), Hue::Gold, 7, true);
        }
    }
    M.Block(Seat(0., Tall - 1., 0.), {Deep_ * .9, Half * .9, 1.}, Rock.Shade(.6));
    // A low copper dome with a gem that never goes dark.
    const V Dome = Seat(0., Tall, 0.);
    const Finish Copper = How.Surface(Hue::Teal, Grain::Bronze);
    M.Patch(33, 9, [&](int I, int J) -> Mesh::PatchSample {
        const double A = (I % 32) * Turn / 32., E = J / 8. * UE_DOUBLE_PI * .5;
        const V N(cos(A) * cos(E), sin(A) * cos(E), sin(E));
        const V Radius(17., 21., 15.);
        return {Dome + N * Radius, (N / Radius).GetSafeNormal(),
                Copper.Shade((I % 4 == 0 ? .68 : 1.) * (.75 + .5 * sin(E)))};
    });
    for (int I = 0; I < 8; ++I)
    {
        const double A = I * Turn / 8.;
        Beam(M, [&](double T) { const double E = T * UE_DOUBLE_PI * .5; return Dome + V(cos(A) * cos(E) * 17.3, sin(A) * cos(E) * 21.3, sin(E) * 15.3); }, 9, V(-sin(A), cos(A), 0.), 1., .7, How.Rail, I, false);
    }
    Lathe(M, Dome + Z * 14.4, Z, {{3.4, 0., Hue::Gold.Shade(.7)}, {3.8, 1.4, Hue::Gold}, {2.4, 3., Hue::Gold}, {2.8, 4., Hue::Gold.Shade(1.2)}}, 12);
    Crystal(M, Dome + Z * 18., Z, 12., 4., How.Surface(Finish(0x4fe6d0, .15, 0., 1.05), Grain::Crystal));
    for (int S : {-1, 1})
    {
        Turret Keep;
        Keep.Foot = 12.;
        Keep.Head = 10.4;
        Keep.Wall = 51.;
        Keep.Rise = 26.;
        Keep.Rock = Rock;
        Keep.Roof = How.Surface(Hue::Teal, Grain::Stone);
        Keep.Trim = How.Trim;
        Keep.Key = 115. + S;
        const Drum Wall = Raise(M, F.At(S * 30., 0., -2.), Keep);
        Pane Slit;
        Slit.Wide = 4.2;
        Slit.Tall = 10.;
        Slit.Arch = Slit.Stone = true;
        Slit.Trim = Hue::Bluestone;
        Slit.Across = 1;
        for (double W : {12., 31.})
            Window(M, Wall.At(0., W, 1.), Slit, W + S, How);
        if (How.Fine)
            Flag(M, F(S * 30., 51. + 29., -2.), 14., S > 0 ? Hue::Teal : Hue::Crimson, .75, How.Village);
    }
    // The round door. Bolts, ribs and a wheel that takes two to turn.
    const Side Gate = Seat.At(0., 22.5, 20.6);
    const Bow Arc{Gate, 15.4};
    for (int I = 0; I < 16; ++I)
        Block(M, Arc, Turn * 15.4 * I / 16. + .15, Turn * 15.4 * (I + 1.) / 16. - .15, 0., I % 2 ? 4.6 : 5.6, 5.4, Tint(Hue::Bluestone.Shade(1.2), I * 1.7, .14), I);
    const Finish Steel(Meadow::Grain::Steel, 0x8794a6), Dark = How.Surface(Finish(0x454e5e, .4, .66, .04), Grain::Iron);
    Lathe(M, Gate(0., 0., .4), Gate.Out, {{15.6, 0., Dark}, {15.6, 3., Dark}, {14.4, 5., Hue::Gold}, {13., 5.2, Hue::Gold.Shade(1.15)}, {12.8, 3.6, Dark}, {12., 3.6, Dark}, {11.8, 5.4, Steel}, {9.4, 6.2, Steel.Shade(1.1)}, {9.2, 5.4, Dark}, {5.4, 5.6, Steel.Shade(.8)}, {5.2, 6.8, Hue::Gold}, {3.6, 7.6, Hue::Gold.Shade(1.2)}, {3.4, 7., Dark}, {0., 7.2, How.Surface(Finish(0x4fe6d0, .2, 0., 1.1), Grain::Crystal)}}, 30);
    for (int I = 0; I < 12; ++I)
    {
        const Side Ray = Gate.Roll(I * 30.);
        M.Oval(Ray(0., 10.6, 6.2), V(1.15), Hue::Gold.Shade(1.1), 7, true);
        if (I % 2 == 0)
            Timber(M, Ray(0., 5., 6.4), Ray(0., 11.6, 6.), Ray.Over, 1.3, .8, Steel, I);
        if (I % 3 == 0)
        {
            M.Stem(Gate(0., 0., 9.), Ray.Roll(15.)(0., 8.4, 9.6), .7, .6, Hue::Gold, 7);
            M.Oval(Ray.Roll(15.)(0., 8.8, 9.6), V(1.3), Hue::Gold, 8, true);
        }
    }
    for (int I = 0; I < 20; ++I)
    {
        const double A = I * Turn / 20., B = (I + 1) * Turn / 20.;
        M.Stem(Gate(cos(A) * 6.6, sin(A) * 6.6, 9.4), Gate(cos(B) * 6.6, sin(B) * 6.6, 9.4), .55, .55, Hue::Gold, 6);
    }
    Stairs(M, F.At(0., 0., 9.), 27., 3, 2.4, 4., Hue::Bluestone, 118.);
    // Riches that did not fit.
    const Side Chest = F.At(-24., 0., 27.).Spin(-24.);
    Boards(M, Chest.At(0., 0., 4.6), -7., 7., 0., 7., 3, false, 1., Hue::Timber, 119.);
    M.Block(Chest(0., 3.5, 0.), {4.6, 7., 3.5}, Hue::Oak.Shade(.6), FRotator(0., 24., 0.));
    for (double U : {-6., 0., 6.})
        Block(M, Chest.At(0., 0., 4.6), U - .9, U + .9, 0., 7.4, 1.6, Hue::Gold, U);
    M.Patch(3, 8, [&](int I, int J) -> Mesh::PatchSample {
        const double A = J / 7. * UE_DOUBLE_PI * .9 + .2;
        const V N = Chest.Out * cos(A + 1.) + Z * sin(A + 1.);
        return {Chest(7.2 - 7.2 * I, 8.4, -4.6) + N * 5.4 + Z * 3., N, (I == 1 ? Hue::Gold : Hue::Timber).Shade(.8 + .1 * (J % 2))};
    });
    Coins(M, Chest(0., 6.6, 0.), 5.6, 1.);
    Coins(M, Chest(1., 0., 12.), 6.4, 2.);
    Coins(M, Chest(-13., 0., 5.), 5., 3.);
    for (int J = 0; J < (How.Grand ? 4 : 2); ++J)
        for (int I = 0; I < 4 - J; ++I)
            Chunk(M, F.At(23. + (I - (3 - J) * .5) * 5., 1.5 + J * 2.9, 29.), 2.2, 1.35, 4.4, Hue::Gold.Shade(1. + Vary(I + J * 3., .1)), I + J, .3);
    if (How.Grand)
        for (int S : {-1, 1})
            Drape(M, Seat.At(S * 20.6, 40., 22.4), 6., 22., Hue::Teal, Crest::Crown);
}

// The last room. Here the hero makes Stormbreaker.
void StormForge(Mesh &M, const Side &F, const Look &How)
{
    const Finish Rock = Hue::Basalt.Shade(1.15), Arc = How.Surface(Finish(0x9fe8ff, .2, 0., 3.2), Grain::Rune), Violet = How.Surface(Finish(0xa06bff, .2, 0., 1.9), Grain::Rune), Melt = How.Surface(Finish(0xff7a1c, .8, 0., 1.9), Grain::Rock), White = How.Surface(Finish(0xffe08a, .8, 0., 3.), Grain::Rock);
    const Finish Dark = How.Surface(Finish(0x50556b, .42, .6, .05), Grain::Iron);
    const Side Seat = F.At(0., 0., -4.);
    // Three rings of black stone climb to the crucible.
    for (int J = 0; J < 3; ++J)
    {
        const double R = 38. - J * 6.6, High = 6. * J;
        const Drum Step{Seat.At(0., High, 0.), R, R - .8, 6.};
        Masonry(M, Step, 0., Turn * Step.Mean(), 0., 6., 6., 9.6, 1.4, Rock, 121. + J * 7.);
        const Ground Tread{Seat(0., High + 5.6, 0.), R};
        const int Total = 26 - J * 4;
        for (int I = 0; I < Total; ++I)
            Block(M, Tread, Turn * R * I / Total + .2, Turn * R * (I + 1.) / Total - .2, -.6, 7.2, 1.1, Tint(Rock.Shade(1.25), I * 1.7 + J, .18), I + J * 3.);
        for (int I = 0; I < 9; ++I)
        {
            // Runes hold the storm in.
            const double U = Turn * R * (I + .5 * (J % 2)) / 9.;
            const Side Face = Step.At(U, 3., 1.6);
            Rune(M, Face, 1.9, I * 3 + J, Violet);
        }
    }
    const V Basin = Seat(0., 18., 0.);
    const Drum Bowl{Side(Basin), 15.5, 21.5, 14.};
    Masonry(M, Bowl, 0., Turn * Bowl.Mean(), 0., 14., 7., 9., 1.6, How.Surface(Finish(0x4b4a62, .7), Grain::Stone), 131.);
    Lathe(M, Basin + Z * 13., Z, {{22., 0., Dark}, {24.2, 1., Hue::Gold}, {24.2, 3., Hue::Gold.Shade(1.2)}, {22.4, 4.4, Hue::Gold}, {20., 4., Dark}, {19., 1., Melt}}, 32);
    Disc(M, Basin + Z * 14., 19.6, .5, [&](double A, double T) {
        const double Swirl = .5 + .5 * sin(A * 3. + T * 9. + 1.6 * sin(A * 2. - T * 6.));
        return Terra::Blend(White, Terra::Blend(Melt, Finish(0x8a2410, .9, 0., .8), T * Swirl), FMath::Clamp(.25 + T * .8 * Swirl, 0., 1.));
    }, 40, 9);
    // Molten metal runs over the lip, down the steps, into a trough.
    auto Run = [&](double T) {
        const double D = T < .12 ? 18. + 60. * T : T < .5 ? 25.2 + (T - .12) * 26. : 35. + (T - .5) * 18.;
        const double W = T < .12 ? 33. : T < .5 ? 33. - (T - .12) * 68. : FMath::Max(1.6, 7.2 - (T - .5) * 26.);
        return Seat(0., W, D);
    };
    M.Patch(5, 25, [&](int I, int J) -> Mesh::PatchSample {
        const double T = J / 24., U = 1. - I / 2.;
        const V N = (Run(FMath::Min(1., T + .02)) - Run(FMath::Max(0., T - .02))) ^ Seat.Over;
        return {Run(T) + Seat.Over * (U * (3.4 + .5 * sin(T * 21.))) + N.GetSafeNormal() * (.9 - .8 * U * U), (N.GetSafeNormal() + Seat.Over * (U * .5)).GetSafeNormal(), Terra::Blend(White, Melt, .8 * FMath::Abs(U) + .3 * sin(T * 30.) * .5 + .2)};
    });
    for (int S : {-1, 1})
        for (int I = 0; I < 5; ++I)
        {
            const V P = Run(.2 + I * .17) + Seat.Over * (S * 5.4);
            Chunk(M, Side(P), 1.7, 2.4, 3., Tint(Rock, I + S * 3., .15), I, .3);
        }
    // The sword stands in the fire.
    const V Point = Basin + Z * 12., Hilt = Basin + V(0., 0., 62.);
    const Finish Blade(Meadow::Grain::Steel, 0x93abbd);
    Sword(M, Hilt, Point, South, 5.6, Blade);
    for (int I = 0; I < 5; ++I)
        Rune(M, Side(FMath::Lerp(Hilt, Point, .12 + I * .15) + South * 1.9), 2.7, I * 2 + 1, Arc);
    M.Oval(Hilt + South * 3., V(2.4, 3., 3.), How.Surface(Finish(0x6fe0ff, .2, 0., 2.2), Grain::Crystal), 10, true);
    for (int S : {-1, 1})
    {
        // Two great tusks of steel lean over the forge and draw the lightning.
        const V Root = Seat(S * 34., 2., -8.), Knee = Seat(S * 58., 58., -8.), Tip = Seat(S * 13., 104., -8.);
        auto Tusk = [&](double T) { return Terra::BendPoint(Root, Knee, Tip, T); };
        M.Patch(13, 25, [&](int I, int J) -> Mesh::PatchSample {
            const double T = J / 24., A = (I % 12) * Turn / 12.;
            const V Along = (Tusk(FMath::Min(1., T + .02)) - Tusk(FMath::Max(0., T - .02))).GetSafeNormal();
            const V X = South, Y = (Along ^ X).GetSafeNormal();
            const V N = X * cos(A) + Y * sin(A);
            const double R = 7.6 * FMath::Pow(1. - T, .72) + .2;
            return {Tusk(T) + N * R, N, Dark.Shade((.8 + .5 * T) * (1. + .16 * cos(A * 6.)))};
        });
        for (double T : {.08, .3, .52, .72})
        {
            const V Along = (Tusk(T + .02) - Tusk(T - .02)).GetSafeNormal();
            const double R = 7.6 * FMath::Pow(1. - T, .72) + .9;
            Lathe(M, Tusk(T) - Along * 1.6, Along, {{R, 0., Hue::Gold.Shade(.6)}, {R + .7, .5, Hue::Gold}, {R + .6, 2.6, Hue::Gold.Shade(1.2)}, {R - .3, 3.2, Hue::Gold}}, 14);
        }
        for (double T : {.19, .41, .62})
            M.Oval(Tusk(T) + South * (7.6 * FMath::Pow(1. - T, .72)), V(1.4), Violet, 8, true);
        Turret Tower;
        Tower.Foot = 11.4;
        Tower.Head = 10.;
        Tower.Wall = 47.;
        Tower.Rise = 35.;
        Tower.Eave = 5.;
        Tower.Rock = How.Surface(Finish(0x5a5a74, .8), Grain::Stone);
        Tower.Roof = How.Surface(Hue::Violet, Grain::Stone);
        Tower.Trim = Hue::Gold;
        Tower.Key = 141. + S;
        const Drum Wall = Raise(M, F.At(S * 38., 0., -21.), Tower);
        Pane Slit;
        Slit.Wide = 4.6;
        Slit.Tall = 12.;
        Slit.Arch = Slit.Stone = true;
        Slit.Trim = Hue::Basalt.Shade(1.5);
        Slit.Across = 1;
        for (double W : {13., 28.})
            Window(M, Wall.At(S * -4., W, .8), Slit, W + S, How);
        // Chains hold the bowl.
        const V Link = Tusk(.52), Hold = Basin + V(-6., S * 21.5, 15.);
        for (int I = 0; I < 15; ++I)
        {
            const double A = I / 15., B = (I + 1.15) / 15.;
            const V P = FMath::Lerp(Link, Hold, A) - Z * (9. * 4. * A * (1. - A)), Q = FMath::Lerp(Link, Hold, B) - Z * (9. * 4. * B * (1. - B));
            Timber(M, P, Q, I % 2 ? South : Z, I % 2 ? 1.2 : .5, I % 2 ? .5 : 1.2, Hue::Iron.Shade(1.5), I);
        }
        Brazier(M, How, F(S * 24., 0., 37.), 11., 3.6);
    }
    // The storm itself hangs between the tusks.
    const V Heart = Seat(0., 96., -8.);
    const int32 Gems = M.FirstVertex();
    Crystal(M, Heart - Z * 9., Z, 19., 5.4, How.Surface(Finish(0x8f7bff, .15, 0., 1.5), Grain::Crystal));
    Crystal(M, Heart - Z * 7., -Z, 9., 4.6, How.Surface(Finish(0x8f7bff, .15, 0., 1.4), Grain::Crystal));
    for (int I = 0; I < 5; ++I)
    {
        const double A = I * Turn / 5.;
        Crystal(M, Heart + V(cos(A) * 9., sin(A) * 9., -3. + 3. * sin(I * 2.)), V(cos(A) * .3, sin(A) * .3, 1.), 6., 1.5, How.Surface(Finish(0xb7a4ff, .15, 0., 1.5), Grain::Crystal));
    }
    M.Stir(Gems, Mesh::EStir::Pulse, [](const V &) { return 1.2; });
    const int32 Storm = M.FirstVertex();
    Bolt(M, Heart - Z * 12., Hilt + Z * 21., .55, 6, 3., Arc);
    for (int S : {-1, 1})
        Bolt(M, Heart + East * (S * 4.), Seat(S * 14., 104., -8.), .5, 5, 5. + S, Arc);
    M.Stir(Storm, Mesh::EStir::Lightning, [](const V &) { return 1.6; });
    How.Breathes(Vent::EKind::Forge, Basin + Z * 16., 11.);
    // An anvil for a giant, with work on it.
    const Side Work = F.At(-31., 0., 25.).Spin(-22.);
    Chunk(M, Work.At(0., 3., 0.), 5.4, 3., 4.2, Rock, 1.);
    Chunk(M, Work.At(0., 7., 0.), 3.2, 1.6, 2.6, Hue::Iron, 2.);
    Chunk(M, Work.At(.8, 10.6, 0.), 7.4, 2.3, 3.6, Hue::Iron.Shade(1.5), 3.);
    Lathe(M, Work(-6.2, 10.8, 0.), -Work.Over, {{3., 0., Hue::Iron.Shade(1.5)}, {2.1, 4., Hue::Iron.Shade(1.5)}, {0., 8.6, Hue::Iron.Shade(1.8)}}, 10);
    Block(M, Work.At(1., 13., 0.).Lean(90.).Roll(12.), -9., 7., -1.2, 1.2, .8, White, 4., .1);
    M.Stem(Work(6., 14.6, 2.), Work(15., 1., 8.), .8, .8, Hue::Timber, 7);
    Chunk(M, Work.At(6., 15.4, 2.).Spin(20.), 2., 1.9, 3.4, Hue::Steel.Shade(.8), 5.);
    for (int I = 0; I < 5; ++I)
        Crystal(M, F(30. + Vary(I, 6.), 0., 22. + Vary(I + .6, 6.)), Z + V(Vary(I + 1., .5), Vary(I + 2., .5), 0.), 7. + 6. * Chance(I + 4.), 2.1, How.Surface(Finish(0x8f7bff, .15, 0., .95), Grain::Crystal));
}
} // namespace

void Structure(Mesh &M, const Trials::View &Data, TArray<Vent> *Vents, VillageDetails *Map)
{
    const int Tier = Data->GetIntegerField(TEXT("tier"));
    const FString Room = Data->GetStringField(TEXT("id"));
    const int32 First = M.FirstVertex();
    const Look How(FMath::Max(1, Tier), Tier > 0 ? Vents : nullptr, Map, Tier > 0);
    TGuardValue<bool> Ends(M.FinishCuts, How.Village);
    const Side F(V(0, 0, Deck));
    struct Entry
    {
        const TCHAR *Name;
        void (*Raise)(Mesh &, const Side &, const Look &);
        Floor Kind;
    };
    static const Entry All[] = {{TEXT("Hearthstone"), Hearthstone, Floor::Paved}, {TEXT("Armory"), Armory, Floor::Paved},
                                {TEXT("TrainingYard"), TrainingYard, Floor::Paved}, {TEXT("TrophyHall"), TrophyHall, Floor::Paved},
                                {TEXT("Watchtower"), Watchtower, Floor::Paved}, {TEXT("AlchemyLab"), AlchemyLab, Floor::Paved},
                                {TEXT("WarRoom"), WarRoom, Floor::Paved}, {TEXT("Bedroom"), Bedroom, Floor::Paved},
                                {TEXT("Garden"), Garden, Floor::Lawn}, {TEXT("Library"), Library, Floor::Paved},
                                {TEXT("FishingDock"), FishingDock, Floor::Pond}, {TEXT("Workshop"), Workshop, Floor::Paved},
                                {TEXT("Vault"), Vault, Floor::Paved}, {TEXT("StormForge"), StormForge, Floor::Basalt}};
    for (const Entry &Each : All)
        if (Room == Each.Name)
        {
            Terrace(M, Each.Kind, .8, How);
            if (Each.Kind != Floor::Pond)
                Stairs(M, Side(V(-54., 0., 0.)), 24., 2, 3.6, 4.4, Each.Kind == Floor::Basalt ? Hue::Basalt.Shade(1.3) : Hue::Stone, 9.);
            Each.Raise(M, F, How);
        }
    M.ScaleFinish(First, 1. / 7.5);
    if (Tier > 0)
        return;
    // A room that nobody has built yet is a grey plan of itself. No light is
    // on, and only the shape says what it will be.
    M.Retouch(First, [](const V &, FLinearColor &Dye, float &Glow) {
        const float Light = FMath::Pow(FMath::Clamp(Dye.GetLuminance(), 0.f, 1.f), .8f);
        Dye = FMath::Lerp(FLinearColor(.028f, .034f, .06f), FLinearColor(.2f, .25f, .36f), FMath::Min(1.f, Light * 1.5f));
        Glow = FMath::Min(Glow, .03f);
    });
    M.Rest(First);
}
} // namespace Hearth

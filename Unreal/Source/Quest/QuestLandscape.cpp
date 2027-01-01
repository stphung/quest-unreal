#include "QuestLandscape.h"
#include "Forging.h"
#include "CarvedArch.h"
#include "QuestLandscapeBrush.h"

namespace Meadow::Country
{
namespace
{
// The court is built in the same ground, vista and light sections as the rest of the road.
struct Court
{
    const Finish Stone;
    Scene &Road;
    Mesh &Ground, &Vista;

    Court(Scene &Setting, Finish Base)
        : Stone(Base), Road(Setting), Ground(Setting.Ground), Vista(Setting.Vista) {}

    const Finish Dark{Grain::Iron, 0x171629, .48}, Steel = Forging::BlueSteel;
    const Finish Gilt{Grain::Gold, 0xffbc57, .33, .97, .055}, Gold{Grain::Gold, 0xffdb82, .26, .99, .075};
    const Finish Bronze{Grain::Bronze, 0xb46534, .43}, Ashlar{Grain::Stone, 0x77677a, .61};
    const Finish Garnet{Grain::Crystal, 0xc90838, .18, 0., .18};
    const Finish Velvet = Finish(0xae173c, .8, 0., .066).Woven(Grain::CutVelvet);

    void Gem(V P, double W, double H, Finish Paint)
    {
        Road.SetGem(P, W, H, Paint, Gilt, Gold);
    }

    static V Hanging(V B, double T, double U, bool Pleated = false)
    {
        if (Pleated)
            return B + V(-62. + 5.6 * cos(16. * T + U * 1.8) + 1.9 * sin(32. * T - U * 2.4),
                         97. * (T - .5) + 2.4 * U * sin(6. * U),
                         411. - U * (269. + 41. * sin(T * UE_DOUBLE_PI) + 2.2 * cos(T * 17.)));
        return B + V(-61. + 4. * cos(11. * T + 1.4 * U), 97. * (T - .5),
                     411. - U * (269. + 41. * sin(T * UE_DOUBLE_PI)));
    }

    void Standards()
    {
        // Narrow braid follows the existing folded velvet, with a deeper border at the point.
        for (int S : {-1, 1})
        {
            const V B(254., S * 472., -4.);
            const Finish Thread = Finish(0xffba54, .5, 0, .17).Woven(Grain::Braid);
            auto Hem = [&](double T, double U) { return Hanging(B, T, U, Road.Sub == 2) + Front; };
            for (double Margin : {.04, .094})
            {
                for (double Surface : {Margin, 1. - Margin})
                    Ground.Patch(2, 20, [&](int I, int J) -> Mesh::PatchSample {
                        return {Hem(Surface + .017 * I, .04 + J * (.96 - Margin * .58) / 19.), Front, Thread};
                    });
                Ground.Patch(24, 2, [&](int I, int J) -> Mesh::PatchSample {
                    return {Hem(Margin + I / 23. * (1. - 2. * Margin), 1. - Margin * .58 + .007 * J), Front, Thread};
                });
            }
            for (int K = -3; K <= 3; ++K)
            {
                const V N = Front * cos(K * .42) + Right * sin(K * .42);
                const V Foot = B + N * 38.;
                Ground.Stem(Foot + Up * 37., Foot + Up * 126., 4., 4., Ashlar.Shade(.63), 9);
                Ground.Stem(Foot + Up * 37., Foot + Up * 43., 5., 4., Gilt, 8);
            }
            Ground.Stem(B + Up * 29., B + Up * 36., 47., 44., Steel, 26);
            Ground.Stem(B + Up * 36., B + Up * 39., 45., 43., Gold, 26);
        }
    }

    void Arcade()
    {
        // Recessed joints and projecting keystones on three receding archivolts.
        for (int Bay = 0; Bay < 3; ++Bay)
        {
            const double Radius = 308. - 33. * Bay, W = Radius * .115;
            const V Base(837. + Bay * 428., 0., -19.), Spring = Base + Up * 214.;
            for (int S : {-1, 1})
            {
                const V A = Base + Right * (Radius * S);
                for (int J = 0; J < 6; ++J)
                {
                    const V B = A + Up * (35.66 * J);
                    Vista.Stem(B, B + Up * 35., W * 1.32, W * 1.3, Ashlar.Shade(Road.Pick(.46, .70)), 22);
                }
                for (int K = -4; K <= 4; ++K)
                {
                    const V N = Front * cos(K * .35) + Right * sin(K * .35);
                    V B = A + N * W * 1.31;
                    Vista.Stem(B + Up * 49., B + Up * 173., 5., 5., K % 2 ? Stone : Ashlar, 9);
                    for (int Z : {49, 166})
                        Vista.Stem(B + Up * Z, B + Up * (Z + 7.), 6.5, 6.5, Gilt, 8);
                }
                for (int Cap : {0, 1})
                {
                    const V P = A + Up * (Cap ? 214. : 0.);
                    double Last = 1.9, Z = 0.;
                    for (double Size : {1.9, 1.78, 1.8, 1.58, 1.57, 1.44, 1.49, 1.35})
                    {
                        double End = Z + (Cap ? -1. : 1.) * (Size == 1.58 ? 11. : 5.);
                        Vista.Stem(P + Up * Z, P + Up * End, W * Last, W * Size,
                                   Size == 1.8 || Size == 1.49 ? Gold : Size == 1.58 ? Steel : Ashlar, 24);
                        Last = Size;
                        Z = End;
                    }
                }
            }
            const CarvedArch Arch{Ashlar.Shade(Bay ? .53 : 1.36), Stone.Shade(Bay ? .12 : .19),
                                  Dark, Bronze, Bay ? Bronze : Gilt, Bay ? Bronze : Gold};
            Arch.Build(Vista, Spring, Radius, Bay);
        }
    }

    void Steps(bool Carpet)
    {
        // Cut treads have separate bullnoses, inset risers and staggered joints.
        const Finish Runner = Finish(0xa52138, .83, 0., .095).Woven(Grain::MilledWool, .88, .51);
        const Finish Braid = Finish(0xf5ba59, .7, 0., .12).Woven(Grain::Braid);
        for (int I = 0; I < 11; ++I)
        {
            const double Half = 276. - I * 8.;
            const V Step(480. + I * 39., 0., I * 13.);
            Vista.Block(Step - Up * 2., {20., Half, 7.}, Stone.Shade(.52));
            for (int S : {-1, 1})
            {
                double Y = Carpet ? 73. : 0.;
                for (int Slab = 0; Y < Half; ++Slab)
                {
                    const double End = FMath::Min(Half, Y + (Slab || I % 2 ? 54. : 33.));
                    const V P = Step + Right * (S * .5 * (Y + End));
                    const double W = (End - Y) * .5 - .45;
                    const Finish Dye = Ashlar.Shade(.79 + .24 * cos(2.36 * I + 5.73 * Slab + S));
                    Vista.Block(P, {19., W, 6.}, Dye.Shade(.61));
                    Vista.Block(P + Up * 6., {21., W, 2.6}, Dye);
                    Vista.Block(P + Up * 7.7 + Front * 21., {1., W, .9}, Dye.Shade(1.5));
                    Y = End;
                }
                const V Cap = Step + Right * (S * (Half - 10.));
                Vista.Block(Cap + Up * 10., {20., 14., 9.}, Stone);
                Vista.Block(Cap + Up * 19., {21., 15.5, 2.}, Ashlar);
                Vista.Block(Cap + Up * 15., {20.5, 15., 1.1}, Bronze);
                Vista.Block(Cap + Up * 6. + Front * 20., {1., 10., 5.}, Steel);
                Vista.Oval(Cap + Up * 6. + Front * 22., V(2.), Gilt, 7, true);
                if (Carpet && (I == 1 || I == 8))
                {
                    V Post = Cap + Up * 22.;
                    Vista.Block(Post + Up * 13., {21., 21., 17.}, Steel);
                    Vista.Block(Post + Up * 29., {23., 23., 2.5}, Gilt);
                    Gem(Post + Front * 22. + Up * 12., 7., 11., Garnet);
                    Vista.Stem(Post + Up * 31., Post + Up * 45., 18., 27., Bronze, 24);
                    Vista.Stem(Post + Up * 44., Post + Up * 48., 28., 28., Gold, 24);
                    V Heart = Post + Up * 52.;
                    Vista.Oval(Heart + Up * 8., {13., 13., 17.}, Finish(Grain::Crystal, 0xff7932, .22, 0, 1.75), 20, true);
                    for (int K = 0; K < 8; ++K)
                    {
                        const V Ray = Front * cos(Circle * K / 8.) + Right * sin(Circle * K / 8.);
                        const V Rim = Heart + Ray * 18.;
                        Vista.Stem(Rim - Up * 6., Rim + Up * 25., 2., 1.45, Steel, 8);
                        Vista.Stem(Rim + Up * 22., Rim + Up * 35., 3., .3, Gilt, 7);
                    }
                    Vista.Stem(Heart + Up * 21., Heart + Up * 24., 21., 21., Gold, 22);
                    Vista.Stem(Heart + Up * 24., Heart + Up * 35., 19., 3., Bronze, 22);
                    Vista.Oval(Heart + Up * 37., V(4.), Gold, 9, true);
                    Road.Light(Heart + Front * 23., 62., 83., 0xff761d, .51);
                }
            }
            if (!Carpet)
                continue;
            // Follow the fold around each nosing so the carpet continues down the riser.
            auto Weave = [&](double Y, double W, double Height, Finish Dye) {
                V P = Step + Right * Y + Up * Height;
                Vista.Block(P + Up * 9.2, {20.5, W, 1.}, Dye);
                Vista.Block(P + Front * (20. + Height) + Up * 3., {.85, W, 6.8}, Dye.Shade(1.33));
            };
            Weave(0., 80., 0., Runner);
            const Finish Brocade = Runner.Shade(1.49);
            const V Center = Step + Up * 10.29;
            for (int S : {-1, 1})
                for (int T : {-1, 1})
                {
                    const V A = Center + Right * (S * 24.), B = Center + Front * (T * 19.);
                    Vista.Quad(A, B, B - Front * (T * 3.), A - Right * (S * 4.), Brocade, Up);
                }
            for (int S : {-1, 1})
            {
                Weave(S * 77., 1.7, .42, Braid);
                Weave(S * 66., 1., .51, Braid);
                const V Knot = Step + V(-12., S * 71.5, 10.8);
                Vista.Quad(Knot + Front * 6., Knot + Right * 3.5, Knot - Front * 6., Knot - Right * 3.5, Braid, Up);
                Vista.Stem(Step + V(-19., S * 64., -1.), Step + V(-19., S * 83., -1.), 1.1, 1.1, Gold, 6);
                Vista.Oval(Step + V(-21., S * 81., .2), {2., 2., 2.}, Gold, 7, true);
            }
        }
    }

    void Throne()
    {
        // Velvet, deeply recessed in a pointed frame. The crown rises behind the sitter.
        const V Seat(965., 0., 162.);
        Vista.Block(Seat - Up * 14., {103., 152., 11.}, Stone);
        Vista.Block(Seat - Up * 4., {99., 145., 3.}, Gold);
        Vista.Block(Seat + Up * 12., {91., 134., 15.}, Dark);
        Vista.Block(Seat + Up * 26., {93., 135., 3.}, Bronze);
        Vista.Block(Seat + Up * 31., {86., 116., 4.}, Gilt);
        Vista.Block(Seat + Up * 39., {80., 94., 8.}, Velvet.Shade(.43));
        Vista.Stem(Seat + Front * 80. + Up * 38. - Right * 94., Seat + Front * 80. + Up * 38. + Right * 94., 1.3, 1.3, Gilt, 8);
        Vista.Oval(Seat + Up * 47., {89., 104., 12.}, Velvet, 36, true);
        for (int Z : {3, 20})
            Vista.Block(Seat + V(-91., 0., Z), {2., 125., 1.55}, Gold);
        for (int I = -5; I <= 5; ++I)
            Gem(Seat + V(-94., 20. * I, 12.), 4., 7., I % 2 ? Steel : Bronze);
        const V Back = Seat + V(49., 0., 42.);
        Road.TuftedBack(Back, Velvet, Gilt, 1., 187., 1.);
        for (int S : {-1, 1})
        {
            // Twin mouldings and rising shoulders meet at a single high finial.
            for (int K = 0; K < 3; ++K)
            {
                const V Start = Back + V(-10., S * (73. + K * 10.), 0.);
                const V Elbow = Start + Up * (102. + K * 4.);
                const V Tip = Back + V(-10., 0., 169. + K * 14.);
                const Finish Trim = K == 0 ? Gold : K == 1 ? Steel : Gilt;
                const double Width = K == 0 ? 3. : K == 1 ? 8. : 6.;
                Vista.Stem(Start, Elbow, Width, Width, Trim, 12);
                Vista.Stem(Elbow, Tip, Width, Width, Trim, 12);
            }
            for (int K = 0; K < 3; ++K)
            {
                V Shaft = Seat + V(63., S * (100. + K * 15.), 23.);
                double H = 192. - 32. * K;
                Vista.Stem(Shaft, Shaft + Up * H, 13., 8., K % 2 ? Bronze : Steel, 14);
                for (double Z : {H - 10., H})
                    Vista.Stem(Shaft + Up * Z, Shaft + Up * (Z + 4.), 13., 13., Gold, 16);
                Vista.Stem(Shaft + Up * H, Shaft + Up * (H + 46.), 12., .6, Gilt, 14);
                Gem(Shaft + Front * 13. + Up * (H - 5.), 6., 13., Garnet);
            }
            const V Arm = Seat + Right * (S * 104.) + Up * 61.;
            Vista.Block(Arm, {73., 16., 26.}, Steel);
            Vista.Block(Arm + Up * 24., {77., 20., 6.}, Gilt);
            Vista.Stem(Arm - Front * 69. + Up * 29., Arm + Front * 79. + Up * 29., 15., 15., Velvet, 22);
            const V Post = Arm + Front * 108.;
            Vista.Stem(Arm + Front * 64. + Up * 29., Post + Up * 29., 17., 20., Gold, 20);
            Vista.Stem(Post - Up * 61., Post - Up * 37., 22., 13., Steel, 20);
            Vista.Stem(Post - Up * 37., Post - Up * 19., 13., 20., Gilt, 20);
            Vista.Stem(Post - Up * 57., Post - Up * 52., 25., 23., Gold, 20);
            Vista.Stem(Post - Up * 32., Post + Up * 27., 20., 16., Bronze, 20);
            for (double Z : {-26., -20., 11., 19.})
                Vista.Stem(Post + Up * Z, Post + Up * (Z + 4.), 23., 22., Gold, 20);
            Gem(Post + Front * 21. - Up * 3., 12., 15., Garnet);
            V Medallion = Post + Up * 34.;
            Vista.Stem(Medallion, Medallion + Front * 16., 22., 21., Dark, 32);
            Road.Halo(Vista, Medallion + Front * 17., 19., 3., Gold);
            Gem(Medallion + Front * 18., 11., 16., Garnet);
            for (int I = 0; I < 3; ++I)
            {
                const V B = Back + V(4., S * (24. + 28. * I), 162. - 26. * I);
                Vista.HornCurve(B, B + V(0., 17. * S, 24.), B + V(0., 9. * S, 64.), 12., Gilt);
            }
        }
        const V Crown = Back + V(-21., 0., 177.);
        Gem(Crown, 23., 42., Garnet);
        const V Heart = Back + V(-17., 0., 105.);
        for (int I = 0; I < 16; ++I)
        {
            const V Ray(0., cos(I * Circle / 16.), sin(I * Circle / 16.)), Side = Ray ^ Front;
            Vista.Tri(Heart + Ray * 23. - Side * 5., Heart + Ray * 23. + Side * 5.,
                      Heart + Ray * (I % 2 ? 29. : 40.), I % 2 ? Bronze : Gilt, Front);
        }
        Road.Halo(Vista, Heart, 24., 2.5, Gold);
        Gem(Heart + Front * 4., 14., 26., Garnet);
    }
};

struct Realm : Scene
{
    void Pine(V P, double H, bool Snow)
    {
        const double Lean = .064 * cos(P.X * .27);
        const V Axis = V(.017, Lean, 1.) * H;
        const Finish Tips(Snow ? 0x336875 : 0x316554);
        Terra::Conifer(Vista, P, Axis, Tips.As(Grain::Needles), Snow, Rng, 48);
    }

    // Small warm shapes along the rim of the cold stone. Grow in groups
    // around the rocks, with the same wind direction as the flag.
    void AlpineBank(int Side, bool Frost)
    {
        FRandomStream Wind(4589 + Side * 127 + Sub);
        for (int J = 0; J < 11; ++J)
        {
            const double X = Wind.FRandRange(-61., 189.);
            const V Foot(X, Side * Wind.FRandRange(336., 512.), -5.);
            const double W = Wind.FRandRange(11., 34.);
            const Finish Rock = Finish(Frost ? 0x91a2b1 : 0x524d53).As(Grain::Rock);
            Terra::Outcrop(Ground, Foot, V(1., 1.43, .54) * W, Rock, Frost ? 0. : .36);
            for (int K = 0; K < 6; ++K)
            {
                const V Point = Foot + V(-.58, Wind.FRandRange(-1.4, 1.4), .04) * W;
                const double H = Wind.FRandRange(13., 39.);
                const double Hue = Wind.FRandRange(.19, .86);
                Finish Leaf = Zone == 9 ? Mix(0x35644a, 0xaaba58, Hue) :
                              Mix(Frost ? 0x536376 : 0x485f3f, Frost ? 0x95a8ae : 0xc29951, Hue);
                Leaf = Leaf.As(Grain::Grass);
                Leaf.Glow = Frost ? .12 : .21;
                const auto First = Ground.FirstVertex();
                for (int Blade = -2; Blade <= 2; ++Blade)
                {
                    const V Tip = V(-.11, .29 + .44 * Blade, 1. - .17 * FMath::Abs(Blade)) * H;
                    Terra::Leaf(Ground, Point, Tip, 2.54, .94 * Blade, Leaf);
                }
                if (!Frost && !K)
                {
                    const V Bud = Point + V(-.19, .49, 1.28) * H;
                    Shoot(Ground, Point, Point + Up * H, Bud, 1.37, Finish(Grain::Grass, 0x9d743b));
                    const Finish Flower(0xecc075, .91, 0., .19);
                    Ground.Oval(Bud, V(2.1, 2.1, 4.6), Flower.As(Grain::Leaf), 7, true);
                    if (Zone == 9)
                        for (int Petal = 0; Petal < 5; ++Petal)
                        {
                            const double A = Circle * Petal / 5. + X;
                            const V Ray = V(-.25, cos(A), sin(A)) * 9.;
                            Terra::Leaf(Ground, Bud, Ray, 3., .21, Finish(Grain::Leaf, 0xd4dbf5));
                        }
                }
                Ground.Breeze(First, Point.Z, H, H * (Frost ? .085 : .15));
            }
        }
    }

    // Wind packs the bank against the rock and trails the lip downhill.
    // The underside turns into the ground instead of ending in a flat facet.
    void SnowBank(V Foot, double Width, Finish Snow, double Rise)
    {
        const double Key = Foot.X * .19 + Foot.Y * .07;
        const V Size(Width, 1.32 * Width, Rise * Width);
        constexpr int Sides = 24;
        Ground.Patch(Sides + 1, 8, [&](int I, int J) -> Mesh::PatchSample {
            constexpr double Height[] = {-1.18, -.44, .04, .32, .59, .76, .86, .93};
            constexpr double Span[] = {.63, .89, 1., .96, .85, .68, .39, 0.};
            const double A = Circle * (I % Sides) / Sides;
            const double Wave = .12 * cos(Key + 3. * A) + .052 * sin(5. * A - Key) + .036 * cos(Key + 7. * A);
            const double R = Span[J] * (1. + Wave);
            const double Drift = .14 * sin(Key);
            const double Z = Height[J] + R * (.5 * Wave + Drift * sin(A));
            const V P(R * cos(A) + .19 * Z, R * sin(A) + .12 * Z, Z);
            const V Slope(R * cos(A), R * sin(A) - Drift, Height[J] * (J > 4 ? 1.6 : .8));
            const double Shade = .6 + .48 * FMath::SmoothStep(-.23, .85, Z) + .28 * R * Wave;
            return {Foot + P * Size, (Slope / Size).GetSafeNormal(), Snow.Shade(Shade)};
        });
    }

    void Pass(bool Tundra)
    {
        const bool Snow = Tundra || Sub == 2;
        Sky(Tundra ? 0xf5caa3 : 0xffc78b, Tundra ? 0x3a719d : 0x4882bb);
        Disc({3770., 598., 301.}, Tundra ? 86. : 119., 0xffdea2);
        const Finish StormCloud(0x687795, .93, 0., .42), Snowlight(0xf3dbb6, .96, 0., .69);
        Terra::Cloudbank(Vista, {4081., -801., 144.}, 1071., 334., .91, StormCloud, Snowlight);
        Terra::Cloudbank(Vista, {3649., 113., 129.}, 851., 152., 2.14, StormCloud, Snowlight);
        Terra::Cloudbank(Vista, {3583., 1167., 185.}, 511., 212., 3.61, StormCloud, Snowlight);
        Ridge(3500., 170., 169., Finish(Grain::Rock, 0x5c7899), Finish(Grain::Rock, 0x94a8be), 139.);
        Ridge(2360., 69., 205., Finish(Grain::Rock, 0x314764), Finish(Grain::Rock, 0x7b92ad), Snow ? -61. : 91.);
        Ridge(1500., -41., 126., Finish(Grain::Rock, 0x1e324a), Finish(Grain::Rock, 0x416c89), Snow ? -93. : 53.);
        Light({1560, 102, -67}, 1560., 288., 0x9bc9ff, .33);
        Light({1031., 268., 181.}, 68., 373., 0xffdfa4, .12, 162.);
        Light({1139., 156., 173.}, 24., 286., 0xffe5b5, .09, 204.);
        const Finish Earth(Snow ? Grain::Snow : Grain::Soil, Snow ? 0xcbdde6 : 0x987e67);
        Finish Rock(Grain::Rock, Snow ? 0x688399 : 0x615550);
        Rock.RepeatScale = .54f;
        const Finish Drift(Grain::Snow, 0xd3e5ed), Frost(Grain::Ice, 0x9bcfdd, .28, 0., .12);
        const bool Lake = Tundra && Sub == 3;
        Path(Lake ? Finish(Grain::Ice, 0x448899, .21, 0., .11) : Earth, Rock);
        // Carry the entire treeline on a shared sill above the gorge.
        // Bury the bases so gaps in the row never reveal floating trees.
        auto Sill = [](double Y) { return -62. + .069 * FMath::Abs(Y) + 14. * sin(.014 * Y); };
        Vista.Patch(101, 3, [&](int I, int J) -> Mesh::PatchSample {
            const double Y = (50 - I) * 22.;
            const V P(796. + 39. * J, Y, Sill(Y) - (J == 0 ? 269. : J == 1 ? 13. : 0.));
            return {P, (Front + Up * (.09 + .36 * J)).GetSafeNormal(),
                    Terra::Blend(Finish(Grain::Rock, 0x1e324a), Snow ? 0x90aec0 : 0x395768, .21 * J)};
        });
        for (int S : {-1, 1})
        {
            for (int I = 0; I < 13; ++I)
            {
                V P(Pick(560., 1300.), S * Pick(338., 973.), Pick(-57., 12.));
                double H = Pick(63., 214.) * (Tundra ? .62 : 1.);
                if (!Tundra || Sub == 1 || Sub == 3)
                {
                    // Every isolated tree needs a shelf. The original
                    // boulders cover only the first seven planting sites.
                    const double Shelf = 31. + H * .19;
                    Terra::Outcrop(Vista, P - Up * 83., V(Shelf, Shelf * 1.43, 104.), Rock.Shade(.73));
                    Pine(P, H, Snow);
                }
                if (I < 7)
                    Stone(Vista, P - Up * 47, Pick(73., 137.), Rock.Shade(Pick(.61, .92)), Pick(1., 2.1));
            }
            for (int I = 0; I < 6; ++I)
            {
                V P(Pick(68., 428.), S * Pick(407., 690.), -35.);
                double W = Pick(43., 91.);
                if (Tundra && (Sub == 2 || Sub == 4))
                {
                    double H = Pick(127., 271.) + (I == 1 ? 68. : 0.);
                    const double L = Pick(-71., 48.);
                    P += V(127., 61. * S, 0.);
                    W *= .83;
                    Bluff(P, W, H, L, Finish(Grain::Ice, 0x195379, .32, 0., .11), Frost, true);
                    V Top = P + V(.22 * W, L * .92, H * .93);
                    Vista.Loft({{Top - Up * 12, W * .49, W * .58},
                                {Top - Up * 4, W * .67, W * .76},
                                {Top + Up * 5, W * .58, W * .67},
                                {Top + Up * 14, W * .39, W * .48},
                                {Top + Up * 17, W * .08, W * .14}},
                               Drift, 11, false, .084);
                    for (int J = 0; J < 7; ++J)
                    {
                        V Q = Top + V(-W * .51, Pick(-.52, .51) * W, -3.);
                        Vista.HornCurve(Q, Q + V(-7., 1., -29.), Q + V(-9., S * 3., -Pick(27., 69.)),
                                        Pick(3., 8.), Frost);
                    }
                    Stone(Ground, P + V(-135., -64. * S, 0.), W * 1.19, Rock, 1.31);
                    SnowBank(P + V(-159., -71. * S, .85 * W), W * 1.07, Drift.Shade(.94), .35);
                }
                else
                {
                    double Shape = Pick(.69, 1.93);
                    Stone(Ground, P, W, Rock.Shade(Pick(.64, .98)), Shape);
                    if (Snow)
                        SnowBank(P + V(.12, -.19, Shape * .72) * W, W * .81, Drift, .38);
                }
            }
            // A forest of dark tips just above the snowline.
            for (int I = 0; I < 135; ++I)
            {
                double Y = S * Pick(61., 934.);
                V B(Pick(890., 1370.), Y, Sill(Y) - 29.);
                double H = Pick(60., 139.);
                const Finish Foliage = Finish(Grain::Needles, 0x345568, .91, 0., .14).Shade(Pick(.76, 1.25));
                const double Pocket = .8 + .23 * sin(.019 * Y) + .21 * sin(.011 * Y + 1.7);
                if (Pocket > .57)
                    Terra::FirTree(Vista, B, V(-.017, .081 * sin(Y), 1.) * H * Pocket, Foliage, Y,
                                   Terra::FirDetail::Skyline, .33);
            }
        }
        if (Tundra)
        {
            for (int S : {-1, 1})
                for (int I = 0; I < 14; ++I)
                {
                    V A(Pick(-169., 276.), S * Pick(309., 485.), 4.);
                    SnowBank(A - Up * 3., Pick(24., 71.), Drift.Shade(Pick(.87, 1.08)), Pick(.21, .48));
                    const auto First = Ground.FirstVertex();
                    for (int J = 0; J < 8; ++J)
                    {
                        const V Bend(Pick(-7., 7.), S * 11., 14.);
                        const V Tip(3., Pick(-25., 25.), Pick(19., 43.));
                        const Finish Straw(Grain::Grass, (I + J) % 3 ? 0x7b8d91 : 0x995e36);
                        auto Reed = [&](double T) { return Terra::BendPoint(A, A + Bend, A + Tip, T); };
                        Stroke(Ground, Reed, Straw, J % 3 == 1 ? .92 : 1.6, 8, J % 3 != 1);
                        if (J % 3 == 1)
                        {
                            Ground.Oval(A + Tip, V(1.7, 1.9, 4.8), Straw.Shade(1.3), 6, true);
                            Ground.Oval(A + Tip + Up * 3.6, V(1.9, 2.1, 2.7), Drift, 6, true);
                        }
                    }
                    Ground.Breeze(First, A.Z, 36., 3.7);
                }
            // Curtains of northern light behind the snow-capped ridges.
            for (int I = 0; I < 62; ++I)
            {
                double Y = -2120. + I * 68.;
                double H = 263. + 71. * sin(.0039 * Y) + 22. * cos(.0062 * Y);
                Light({3020, Y, H}, 93., 296., I % 9 ? 0x53f5d6 : 0x9890fd, Pick(.09, .33), -94.);
            }
            if (Sub == 4)
            {
                // Frozen burial portal. The frozen overhang and the warm
                // metalwork follow the same pitch on either side of the door.
                const Finish Ashlar(Grain::Stone, 0x466282), Oak(Grain::Wood, 0x406080);
                const Finish Bronze = Forging::Brass, Iron = Forging::BlueSteel;
                const Finish Rune(Grain::Rune, 0x9eeaff, -1, 0., .92);
                Vista.Block({1010., 0., 100.}, {27., 148., 153.}, Ashlar.Shade(.32));
                for (int I = 0; I < 3; ++I)
                {
                    const V Step(652. + 173. * I, 0., -53. + I * 17.);
                    const double W = (297. - I * 34.) / (9 - I);
                    Vista.Block(Step, {93., W * (9 - I), 41.}, Ashlar.Shade(.46));
                    for (int J = 0; J < 9 - I; ++J)
                    {
                        const V P = Step + Right * ((2 * J + I - 8.) * W);
                        Vista.Block(P + Up * 32., {94., W - 1., 10.}, Ashlar.Shade(.83 + .17 * cos(I + 2.3 * J)));
                        Terra::Paver(Vista, P + Up * 46., 96., W - .6, Drift.Shade(.83 + .06 * cos(J + I)));
                    }
                }
                for (int S : {-1, 1})
                {
                    const V B(977., S * 161., -35.);
                    Forging::Turn(Vista, Up, {{0., 61., .5, Ashlar}, {78., 58., .8, Ashlar},
                                  {86., 59., .86, Bronze}, {96., 49., 1., Bronze},
                                  {102., 45., .65, Ashlar}, {247., 40., .9, Ashlar},
                                  {252., 47., .9, Iron}, {263., 49., 1., Bronze},
                                  {271., 49., 1., Bronze}, {280., 55., 1., Ashlar},
                                  {299., 54., .74, Ashlar}, {303., 53., .96, Drift},
                                  {311., 44., 1., Drift}, {366., 10., 1., Iron},
                                  {379., 3., 1., Bronze}}, B, .09);
                    const V Cap = B + V(-48., 0., 261.);
                    Vista.Stem(Cap, Cap + V(-3., -161. * S, 73.), 21., 31., Ashlar, 24);
                    Vista.Stem(B + V(-50., 0., 102.), Cap, 4., 5., Rune, 12, true);
                    Vista.Stem({899., S * 164., 218.}, {899., 0., 291.}, 6., 8., Bronze, 16, true);
                    Vista.Stem({914., S * 162., 243.}, {914., 0., 317.}, 12., 9., Drift, 18, true);
                    const V Foot(974., S * 61., 28.);
                    Vista.Block(Foot + Up * 72., {7., 58., 71.}, Iron.Shade(.3));
                    for (int K = 0; K < 5; ++K)
                    {
                        const V Plank = Foot + V(-9., (K - 2.) * 23., 71.);
                        Vista.Block(Plank, {3., 10.6, 69.}, Oak.Shade(.83 + .21 * cos(K)));
                        Vista.Block(Plank + V(-3., -9., 0.), {1., 1., 69.}, Oak.Shade(1.4));
                    }
                    for (double Height : {19., 89., 132.})
                    {
                        const V Bar = Foot + V(-15., 0., Height);
                        Vista.Block(Bar, {3., 57., 4.3}, Iron);
                        Vista.Block(Bar + Up * 3., {3.2, 57., 1.}, Bronze);
                        for (int K = -2; K <= 2; ++K)
                            Vista.Oval(Bar + Front * 3. + Right * (K * 23.), V(2.4), Forging::Gilt, 7, true);
                    }
                    const V Boss = Foot + V(-21., -S * 39., 68.);
                    Vista.Stem(Boss - Front * 6., Boss + Front * 4., 10., 6., Bronze, 16, true);
                    Halo(Vista, Boss + Front * 5. - Up * 10., 11., 2.5, Forging::Gilt);
                    for (int I = 0; I < 8; ++I)
                    {
                        const V Drop(901., (35. + I * 15.) * S, 291. - (35. + I * 15.) * .45);
                        const double L = 24. + 13. * cos(4.7 * I + S);
                        Vista.Stem(Drop, Drop - Up * L, 4., .16, Frost, 10, true);
                    }
                }
                const V Crest(893., 0., 224.);
                Vista.Stem({931., 0., 247.}, {931., 0., 331.}, 13., 9., Bronze, 16, true);
                Forging::Turn(Vista, Up, {{0., 21., .7, Iron}, {6., 23., 1., Bronze},
                              {13., 19., 1., Bronze}, {34., 17., 1., Ashlar}, {39., 22., 1., Bronze},
                              {44., 22., 1., Forging::Gilt}, {49., 14., 1., Drift}}, {907., 0., 280.}, 0., 16);
                Crystal(Vista, {907., 0., 323.}, {902., 0., 355.}, 12., Frost, Rune);
                Vista.Stem(Crest - Front * 41., Crest, 56., 53., Iron, 40, true);
                Halo(Vista, Crest + Front, 49., 4., Bronze);
                Halo(Vista, Crest + Front, 41., 1., Forging::Gilt);
                for (int S = -1; S <= 1; ++S)
                    Vista.Stem(Crest + Right * S * 17 - Up * 25,
                               Crest + Right * S * 31 + Up * (S ? 19. : 57.), 8., 2., Rune, 12, true);
                Light(Crest + Front * 9., 97., 134., 0x6cd6f8, .32);
            }
            if (Lake)
            {
                // Pair a dark fissure with a narrow frosted edge. The fork
                // fades towards the middle of the path, away from the banks.
                const Finish Deep(Grain::Ice, 0x123251, .21);
                const Finish Lip(Grain::Ice, 0xa9ecfa, .32, 0., .32);
                for (int I = 0; I < 46; ++I)
                {
                    V B(Pick(-135., 136.), Pick(-615., 527.), -2.15);
                    for (int J = 0; J < 4; ++J)
                    {
                        const V T = B + V(Pick(-21., 17.), Pick(21., 54.), 0.);
                        const double Width = (1. - J * .21) * (FMath::Abs(B.Y) < 150. ? .92 : 1.95);
                        Ground.Quad(B, B + Front * Width, T + Front * (.7 * Width), T, Deep, Up);
                        Ground.Quad(B, B - Front * Width, T - Front * (.65 * Width), T, Lip, Up);
                        if (J == 1)
                            Ground.Tri(B, B + Front * Width, B + V(22., 26., 0.), Lip, Up);
                        B = T;
                    }
                }
            }
            Flurry(0xd7f4ff, 162, 1.11);
        }
        else
        {
            // A trace of the trade route still clings to the cliffs.
            Standard({194., -396., -3.}, 216., 0xa5283b, true,
                     Finish(Grain::Wood, 0x623c29), Forging::Brass, Forging::BlueSteel);
            for (int S : {-1, 1})
                AlpineBank(S, Snow);
            if (Sub == 1)
            {
                const V Hub(271., 421., 59.);
                const Finish Oak(Grain::Wood, 0xa5683c), Band = Forging::BlueSteel;
                const Finish Rim(Grain::Wood, 0x633525);
                // An iron tyre sits proud of the wooden felloe. The axle and
                // pegs are turned about the same axis as the wheel.
                const int32 Axle = Ground.FirstVertex();
                Forging::Turn(Ground, Front, {{-116., 12., .6, Rim}, {-9., 12., .8, Rim},
                              {-8., 15., .8, Band}, {8., 15., 1., Band}, {9., 14., 1., Forging::Brass},
                              {11., 11., 1., Forging::Brass}, {11., 7., .8, Band}, {15., 5., 1., Band}}, Hub);
                Ground.AlongTimber(Axle, Front);
                for (int I = 0; I < 9; ++I)
                {
                    const double Angle = Circle * I / 9;
                    const V Out(0., cos(Angle), sin(Angle));
                    Ground.Stem(Hub + Out * 12., Hub + Out * 60., 4., 3., Oak, 12, true);
                    Ground.Stem(Hub + Out * 55., Hub + Out * 61., 4.3, 4.9, Band, 12, true);
                    Ground.Oval(Hub + Out * 61. + Front * 5., V(1.7, 2., 2.), Forging::Brass, 8, true);
                }
                // Unroll the wooden hoop over whole repeats. The steel tyre
                // keeps its own projection, including at shared bevels.
                const double Tile = Profile(Rim.Kind).RepeatCm;
                const double Roll = Tile * FMath::RoundToInt(Circle * 60. / Tile);
                Ground.Patch(73, 7, [&](int I, int J) -> Mesh::PatchSample {
                    const double A = Circle * I / 72.;
                    const V Out(0., cos(A), sin(A));
                    constexpr double Radius[] = {55., 55., 57., 65., 67., 67., 65.};
                    constexpr double Depth[] = {-5., 4., 6., 6., 4., -4., -5.};
                    const Finish Dye = J >= 3 ? Band : Rim.Shade(1. + .16 * cos(A * 9.));
                    const V N = J <= 1 ? -Out : J <= 3 ? Front : J < 6 ? Out : -Front;
                    return {Hub + Out * Radius[J] + Front * Depth[J], N, Dye};
                }, [&](int I, int, V P, Grain Kind) {
                    const V D = P - Hub;
                    return Kind == Grain::Wood ? V(D.X, FMath::Sqrt(D.Y * D.Y + D.Z * D.Z), Roll * I / 72.) : P;
                });
                const FRotator Tip(0., 0., 29.);
                const V Bed = Hub + V(66., 0., 14.);
                for (int I = -4; I <= 4; ++I)
                {
                    const V Plank = Bed + Tip.RotateVector(Right * (I * 19.));
                    Ground.Block(Plank, {41., 9., 61.}, Oak.Shade(Pick(.67, 1.)), Tip);
                    for (int End : {-1, 1})
                        Ground.Oval(Plank + Front * 45. + Tip.RotateVector(Up * (End * 48.)), V(2.4), Forging::Brass, 7, true);
                }
                for (int End : {-1, 1})
                {
                    const V Strap = Bed + Front * 42. + Tip.RotateVector(Up * (End * 48.));
                    Ground.Block(Strap, {2.2, 86., 4.}, Band, Tip);
                }
            }
            if (Sub == 2)
            {
                // The curve of a half-buried rib cage opens towards the
                // path. Rib roots meet a common line of broken vertebrae.
                const Finish Ivory(Grain::Bone, 0xc2a67d, .63, 0., .061);
                for (int I = 0; I < 6; ++I)
                {
                    const double Y = 356. + 34. * I;
                    const V B(97. + 8. * I, Y, -14.);
                    const double H = 173. - 26. * FMath::Square(I - 2.17) * .61;
                    const V Shoulder = B + V(-51., -43., H);
                    const V End = B + V(-123., -23., .76 * H);
                    Ground.HornCurve(B, Shoulder, End, 13.7 - .48 * I, Ivory);
                    const V Spine = B + V(-9., 1., 23.);
                    Terra::Outcrop(Ground, Spine, {25., 22., 19.}, Ivory.Shade(.74));
                    Terra::Outcrop(Ground, Spine + V(-11., 0., 13.), {21., 21., 9.}, Drift.Shade(.9));
                    Ground.Stem(Spine - Right * 18., Spine + Right * 18., 13., 12., Ivory, 8);
                    const V Crest = FMath::Lerp(FMath::Lerp(B, Shoulder, .57), FMath::Lerp(Shoulder, End, .57), .57);
                    Terra::Outcrop(Ground, Crest + Up * 7., {13.1, 6.3, 4.4}, Drift);
                }
            }
            if (Sub == 3)
                for (int I = 0; I < 3; ++I)
                {
                    // Three tapered gouges in the stone, each with a
                    // chipped rim. The shallow scoring stays below a sole.
                    const V Start(-99. + I * 26., 201. + I * 11., -2.41);
                    Ground.Patch(15, 4, [&](int K, int Row) -> Mesh::PatchSample {
                        const double T = K / 14.;
                        const double W = (5.3 + .94 * cos(K * 2.3 + I)) * sin(T * UE_DOUBLE_PI);
                        const V P = Start + V(36. * T + 63. * T * T, T * (94. + 11. * I), .01);
                        const V Across(-.87, .61, .027);
                        constexpr uint32 Tones[] = {0x756154, 0x403644, 0x443746, 0xd4ae75};
                        return {P + Across * (W * (Row - 1.5)), Up, Finish(Grain::Rock, Tones[Row])};
                    });
                }
            Flurry(Snow ? 0xcdeaff : 0xf6b76f, 64);
        }
    }

    void Well(V P, double W, Finish Rock)
    {
        // The suspension lugs, lower shoe and pouring rim follow the same taper.
        const Finish Iron(Grain::Iron, 0x654043), Lip = Forging::Brass;
        Forging::Turn(Vista, Up, {{-53., W * 1.24, .6, Iron}, {-48., W * 1.31, 1., Iron},
                                  {-39., W * 1.31, 1., Lip}, {-35., W * 1.24, .9, Rock},
                                  {17., W, 1.2, Rock}, {90., W * .81, .95, Rock},
                                  {96., W * .86, .88, Iron}, {107., W * .86, 1.15, Iron},
                                  {112., W * .81, .8, Rock}, {136., W * .92, 1., Rock},
                                  {140., W * .97, .74, Iron}, {151., W * .98, 1., Lip},
                                  {155., W * .95, 1.4, Lip}}, P, 0., 48);
        Vista.Stem(P + Up * 155, P + Up * 158, .90 * W, .90 * W, Flame, 48, true);
        for (int I = 0; I < 12; ++I)
        {
            const V Out(cos(I * Circle / 12.), sin(I * Circle / 12.), 0.);
            const V Lug = P + Up * 101. + Out * (.84 * W);
            Vista.Stem(Lug, Lug + Out * 6., 4., 3., Lip, 10, true);
        }
        Light(P + V(-W, 0., 169.), W * 2.7, W * 1.9, 0xff671c, .53);
    }

    // Trace the pour over the lip, down the rock and across the lower
    // shelf. A single cross section supplies both sides of each join.
    // Cooling crust, orange mantle and the hot vein share its edges.
    void Flow(std::initializer_list<V> Spillway, double W, double Slope)
    {
        constexpr int Samples = 65;
        constexpr double Band[] = {-1.38, -1.05, -.59, -.16, .34, .91, 1.33};
        const Finish Heat[] = {{0x702231, .87, 0, .53}, {0xbd301a, .8, 0, .76}, {0xfa5412, .74, 0, 1.42},
                               {0xffaf34, .72, 0, 2.06}, {0xff7619, .74, 0, 1.68}, {0xed4218, .81, 0, 1.19},
                               {0x862129, .87, 0, .61}};
        const int Last = int(Spillway.size()) - 1;
        auto At = [&](int I) { return Spillway.begin()[FMath::Clamp(I, 0, Last)]; };
        V Bed[Samples];
        double Width[Samples];
        for (int J = 0; J < Samples; ++J)
        {
            const double T = J / double(Samples - 1), U = T * Last;
            const int I = FMath::Min(int(U), Last - 1);
            V A = FMath::CubicInterp(At(I), (At(I + 1) - At(I - 1)) * .39, At(I + 1),
                                     (At(I + 2) - At(I)) * .39, U - I);
            A.Y += Slope * sin(UE_DOUBLE_PI * T) + W * .29 * sin(3 * UE_DOUBLE_PI * T);
            Bed[J] = A;
            Width[J] = W * (1. + .15 * sin(T * 19.) + .07 * cos(T * 36.) + .16 * FMath::SmoothStep(.84, 1., T));
            if (J % 12 == 0)
                Light(A + Front * 6., W * 4.6, W * 8., 0xff4a0e, .27);
        }
        Vista.Patch(19, Samples, [&](int I, int J) -> Mesh::PatchSample {
            const double T = J / double(Samples - 1), U = I / 3.;
            const int L = FMath::Min(5, I / 3);
            const double Across = FMath::Lerp(Band[L], Band[L + 1], U - L);
            const V Down = Bed[FMath::Min(J + 1, Samples - 1)] - Bed[FMath::Max(0, J - 1)];
            const double Swell = .07 * sin(27. * T + 1.63 * U) + .041 * cos(46. * T + 3.71 * U);
            const double Channel = FMath::Square(1. - FMath::Abs(Across) * .71);
            const double Pulse = .16 * sin(9. * T - U) + .079 * cos(31. * T + Across * 3.2);
            // The cooler basalt forms a broken bank welded to the flow.
            // Sculpt the lip from these same samples so it cannot float.
            const double Crust = sin(U * 4.1 + 21. * T) + .69 * cos(2.83 * U - 37. * T) +
                                 .41 * cos(6.79 * U - 87. * T);
            const double Rim = FMath::SmoothStep(.81, 1.41, FMath::Abs(Across) + .21 * Swell);
            const double Shelf = Rim * (.63 + .16 * Crust + .19 * sin(51. * T + U));
            const V P = Bed[J] + (Right * (Across + Swell) + Front * (Channel * (.21 + Pulse) + .27 * Shelf)) * Width[J];
            const V N = ((Right ^ Down).GetSafeNormal() + Right * ((.21 - .36 * Shelf) * Across)).GetSafeNormal();
            const double Flowline = .93 + .17 * sin(24. * T - 1.9 * U) + .11 * cos(13. * T + 7. * U);
            const double Cool = FMath::SmoothStep(.69, 1.3, Crust) * (.29 + .51 * FMath::Abs(Across));
            Finish Pigment = Mix(Heat[L], Heat[L + 1], U - L).Shade(Flowline);
            Pigment.Kind = Grain::Rock;
            const Finish Cinder = Mix(Pigment, Finish(0x88262d, .93, 0., .42), Cool);
            return {P, N, Mix(Cinder, Finish(0x51212e, .94, 0., .22), Shelf)};
        });
    }

    void Canyon(Finish Shale, bool Molten)
    {
        for (int S : {-1, 1})
        {
            for (int I = 0; I < 16; ++I)
            {
                const double W = Pick(107., 185.);
                V A(Pick(559., 2196.), S * Pick(544., 953.), -135.);
                if (I > 10)
                    A.Y *= .78;
                // Preserve the random sequence, but give the vent a clear
                // path in front of the cliffs and loose boulders.
                if (Molten && FMath::Abs(A.Y) < 653. + W)
                    A.X += .64 * FMath::Max(0., 1154. - A.X);
                double H = Pick(319., 721.);
                double Lean = S * Pick(-69., 179.);
                Finish Wall = Shale.Shade(Pick(.92, 1.45));
                Bluff(A, W, H, Lean, Wall, Molten ? 0xb64936 : Zone == 7 ? 0x705395 : 0xbd674e, false);
            }
            for (int I = 0; I < 7; ++I)
            {
                V A(Pick(446., 1336.), S * Pick(409., 822.), -96.);
                if (Molten && FMath::Abs(A.Y) < 819.)
                    A.X += .62 * FMath::Max(0., 1126. - A.X);
                Stone(Vista, A, Pick(73., 177.), Shale.Shade(1.32), Pick(1.1, 2.4));
            }
            if (Molten)
            {
                V B(723., S * (456. + Sub * 12.), -78.);
                double H = 371. + 39 * S;
                Bluff(B, 138., H, S * 27., Shale, 0xcc653e, false);
                V Lip = B + V(-6., S * 18., H * .981);
                // The pouring lip is part of the cliff. The ledge under the
                // falls reaches the waterline rather than stopping at the vent.
                V Basin(247., S * 348., -14.);
                Vista.Loft({{Basin + V(228., S * 36., -13.), 127., 166.},
                            {Basin + V(236., S * 51., 108.), 122., 137.},
                            {Lip + V(-47., -9. * S, -129.), 88., 97.},
                            {Lip + V(-3., 0., -37.), 69., 75.},
                            {Lip, 73., 64.}},
                           Mix(Shale, 0xc64d26, .16), 13, false, .135);
                Vista.Oval(Lip, {77., 45., 7.}, Finish(0xe35124, .87, 0, 1.61), 22, true);
                Flow({Lip + V(-54., 0., 6.), Lip + V(-96., 0., -8.), Lip + V(-151., -19. * S, -112.),
                      Basin + V(180., S * 68., 141. + (S + 1) * 27.), Basin + V(80., S * 31., 126.),
                      Basin + V(44., S * 16., 69.), Basin},
                     Pick(13., 24.), S * 11.);
                Light(Basin + V(-17., 3., 61.), 141., 238., 0xee5027, .33);
                // Flecks of spatter break off the thick pour. Avoid thin
                // continuous arcs that would look like jets of water.
                for (int I = -5; I <= 5; ++I)
                {
                    const double Flight = Pick(.06, .91);
                    const double R = Pick(1.61, 3.5);
                    const V Droplet = Basin + V(-11. + 28. * Flight, I * (7. + Flight * 11.),
                                                  24. + (79. - FMath::Abs(I) * 8.) * Flight);
                    const V Vector = V(-.51, .38 * I, 1.8 - Flight) * R;
                    const V Width = V(0., Vector.Z, -Vector.Y).GetSafeNormal() * R;
                    const Finish Melt = Mix(Flame, 0xc43225, Flight * .53);
                    Vista.Tri(Droplet + Vector, Droplet + Width, Droplet - Width, Melt, Front);
                    Vista.Tri(Droplet - Vector * 1.82, Droplet + Width, Droplet - Width, Melt, Front);
                }
                for (int K = 0; K < 13; ++K)
                {
                    const double A = K * Circle / 13.;
                    if (cos(A) < -.66)
                        continue;
                    const V Root = Lip + V(62. * cos(A), 51. * sin(A), .0);
                    const double Size = 12.3 + 5.4 * cos(K * 4.4 + S);
                    Terra::Outcrop(Vista, Root, V(1., 1.16, .86) * Size, Mix(Shale, 0xb13828, .39));
                }
                Light(Lip + Front * 87., 161., 121., 0xff651f, .41);
            }
        }
    }

    void KilnTower(V B, double H)
    {
        const Finish Brick(Grain::Brick, 0x432d3e), Slate(Grain::Stone, 0x332338);
        const Finish Iron(Grain::Iron, 0x493344), Copper(Grain::Bronze, 0xe29456, .37, .95, .085);
        const V Top = B + Up * H;
        Forging::Turn(Vista, Up, {{0., 99., .6, Slate}, {21., 99., .88, Slate}, {27., 94., 1., Brick},
                                  {H - 94., 84., .86, Brick}, {H - 91., 87., .96, Slate},
                                  {H - 85., 87., 1.2, Slate}, {H - 83., 82., .78, Brick},
                                  {H - 23., 79., 1., Brick}, {H - 17., 84., .63, Iron},
                                  {H - 5., 98., .92, Iron}, {H, 99., 1., Copper}, {H + 6., 99., .86, Copper}},
                      B, 0., 44);
        Forging::Turn(Vista, Up, {{5., 77., 1., Slate}, {60., 27., .76, Slate}, {62., 36., 1., Copper},
                                  {69., 34., .85, Iron}, {72., 25., 1., Iron}, {123., 1., .81, Iron}},
                      Top, 0., 44);
        for (int K = 0; K < 9; ++K)
        {
            const V Out(cos(Circle * K / 9.), sin(Circle * K / 9.), 0.);
            // Standing seams run from the skirt to the underside of the copper cap.
            Vista.Stem(Top + Up * 6. + Out * 76., Top + Up * 61. + Out * 26., 2.7, 1.8, Copper, 10, true);
            const V Thorn = Top + Out * 83.;
            Vista.Stem(Thorn + Up * 5., Thorn + Up * 44., 12., 1., Iron, 14, true);
            Vista.Stem(Top + Out * 95. - Up * 8., Top + Out * 99. - Up * 8., 4., 3., Copper, 10, true);
        }
        // Radial surrounds follow the tapered wall. The hot slit sits behind the iron jambs.
        for (int K : {-1, 0, 1})
        {
            const double Angle = .39 * K;
            const V Out = Front * cos(Angle) + Right * sin(Angle);
            const V Across = Right * cos(Angle) - Front * sin(Angle);
            const V Slit = Top + Out * 82. - Up * 55.;
            const FRotator Rotation = Out.Rotation();
            Vista.Block(Slit, {2., 10., 25.}, Forging::Oxide, Rotation);
            Vista.Block(Slit + Out * 2., {1., 4., 19.}, Flame, Rotation);
            for (int Side : {-1, 1})
            {
                Vista.Block(Slit + Across * (Side * 8.), {5., 2., 23.}, Iron, Rotation);
                Vista.Block(Slit + Up * (Side * 23.), {6., 12., 2.5}, Copper, Rotation);
            }
        }
    }

    void SurveyBridge(int Side)
    {
        const Finish Ashlar(Grain::Stone, 0x533a42), Iron(Grain::Iron, 0x684339);
        const Finish Timber(Grain::Wood, 0x805043), Rivet(Grain::Bronze, 0xe5a356, .38, .95, .072);
        const V Foot(972., Side * 181., -42.), Out = Right * Side;
        for (int J = 0; J < 8; ++J)
        {
            const V P = Foot + Up * (15. + J * 30.);
            const double W = 50. - J;
            Vista.Block(P, {W, W - 9., 14.7}, Ashlar.Shade(.83 + .14 * cos(J * 3.)));
            if (J == 1 || J == 5 || J == 7)
                Vista.Block(P, {W + 3., W - 6., 5.}, Iron);
        }
        const FRotator Tilt(0., 0., Side * 7.);
        for (int I = 0; I < 5; ++I)
        {
            const V P = Foot + Out * (116. * I) + Up * (204. - 15. * I);
            Vista.Block(P, {66., 57.8, 17.}, Iron, Tilt);
            for (int J : {-1, 1})
            {
                Vista.Block(P + Up * (15. * J), {69., 57.8, 3.}, Forging::Temper, Tilt);
                Vista.Block(P + Out * (J * 29.) + Front * 67. - Up * (J * 3.5), {2., 3., 13.}, Iron, Tilt);
                Vista.Stem(P + Out * (J * 29.) + Front * 68. - Up * (J * 3.5),
                           P + Out * (J * 29.) + Front * 72. - Up * (J * 3.5), 3.5, 3., Rivet, 10, true);
            }
        }
        const V Post = Foot + Up * 238.;
        Vista.Stem(Post, Post + Up * 111., 8., 6., Timber, 18, true);
        for (double H : {3., 39., 108.})
            Vista.Stem(Post + Up * H, Post + Up * (H + 7.), 10., 10., Rivet, 18, true);
        const V Anchor = Post + Out * 259. + Up;
        Vista.Stem(Anchor - Up * 56., Anchor + Up * 6., 7., 6., Timber, 16, true);
        Vista.Stem(Anchor - Up * 3., Anchor + Up * 5., 9., 9., Rivet, 16, true);
        Vista.Stem(Post + Up * 42., Anchor, 2., 2., Forging::Temper, 10, true);
        // The inward line hangs over the break. Its severed end turns down under its own weight.
        const Finish Cord = Finish(0x925333).Woven(Grain::Cord);
        const V Start = Post + Up * 46.;
        auto Loose = [&](double T) { return Start - Out * (82. * T - 16. * T * T) - Up * (139. * T * T); };
        for (int J = 0; J < 12; ++J)
            Vista.Stem(Loose(J / 12.), Loose((J + 1.) / 12.), 2.6, 2.6, Cord, 10, true);
        if (Sub == 3)
        {
            const V A = Foot + Front * 75. - Out * 21. + Up * 206.;
            const V B = A + Out * 83. + Up * 92., C = A + Out * 162.;
            Vista.Tri(A, B, C, Iron, Front);
            for (V End : {A, C})
                Vista.Stem(End, B, 4., 4., Rivet, 12, true);
            Vista.Stem(A, C, 4., 4., Rivet, 12, true);
            const V Center = (A + B + C) / 3.;
            Vista.Block(Center - Front * 9. - Up * 17., {9., 6., 32.}, Iron);
            Forging::Turn(Vista, Front, {{-2., 19., .7, Rivet}, {3., 18., 1., Rivet}, {5., 13., 1., Iron}}, Center);
            Vista.Stem(Center + Front * 5., Center + Front * 9., 5., 3., Rivet, 12, true);
        }
    }

    void Furnace()
    {
        const bool Volcano = Zone == 5, Rim = Zone == 12, Kiln = Zone == 13;
        const Finish Coal(Grain::Rock, 0x38283a), Scoria(Grain::Rock, 0x472237);
        const Finish Road(Kiln ? Grain::Stone : Grain::Soil, Volcano ? 0x69423a : 0x65424c);
        Sky(Rim ? 0xff9866 : 0xf05d37, Volcano ? 0x5c3d5f : 0x581c35, .74);
        Ridge(3120., 88., 169., Finish(Grain::Rock, 0x4b2636), Finish(Grain::Rock, 0x9c4553));
        Ridge(1930., -63., 118., Finish(Grain::Rock, 0x341e32), Finish(Grain::Rock, 0x723346));
        Light({1530., 22., 113.}, 1281, 511, 0xff6a2d, .34);
        // The molten river is hotter at its banks. Cool wrinkled crust
        // separates a fighter's arms and the weapon from the hot horizon.
        Vista.Patch(47, 83, [&](int I, int J) -> Mesh::PatchSample {
            const V P(85. + I * 49., (J - 41.) * 44., -44.);
            const double Ripple = .36 * sin(.024 * P.X + .007 * P.Y) + .14 * cos(.062 * P.X - .021 * P.Y);
            const double Margin = FMath::SmoothStep(181., 679., FMath::Abs(P.Y + 104. * Ripple));
            const double Heat = .21 + .46 * Margin + Ripple;
            const Finish Magma = Mix(Finish(Grain::Rock, 0x54233c, .91, 0., .24), Finish(0xff6719, .87, 0., 1.21), Heat);
            return {P, Up, Magma};
        });
        for (int J = 0; J < 182; ++J)
        {
            V B(Pick(401., 1786.), Pick(-1220., 1220.), -42.);
            double R = Pick(8., 96.);
            const bool Center = FMath::Abs(B.Y) < 369.;
            const Finish Ember = Center ? Finish(0xcf4c25, .88, 0., .68) : Flame;
            Vista.Quad(B + Front * R * .085, B - Right * R, B - Front * R * .094, B + Right * R,
                       J % 4 ? Ember : Finish(Grain::Rock, 0x7c2d36), Up);
            if (J % 4 == 0)
                Terra::Outcrop(Vista, B - Up * R * .16, V(.55, 1.11, .36) * R, Coal);
        }
        Path(Road, Coal, Kiln);
        if (Volcano)
        {
            // A broad caldera with a split lip and an incandescent river
            // visible in front of the blackened foothills.
            V Foot(2130., Sub % 2 ? 57. : -39., -74.);
            const V Vent = Foot + V(38., 11., 394.);
            // The fluted cone carries the lava. Its streams are sampled
            // on the same surface as the rock so they follow the gullies.
            auto Flank = [&](double A, double T) {
                const double Folds = .47 * sin(9. * A + 2.7 * T) + .31 * cos(16. * A - 1.5 * T) +
                                     .19 * sin(25. * A + T * 5.1);
                const double Run = T * (.49 + .51 * T);
                const double Scarp = (1. + (.12 + .13 * Run) * Folds);
                const double Rim = 17. * sin(4. * A + .41) + 6. * cos(11. * A) + 4. * sin(21. * A);
                const double Z = (1. - T) * Rim - T * (411. + 32. * Folds) -
                                 17. * sin(UE_DOUBLE_PI * T) * sin(T * 4.7 + A * 6.);
                return Vent + V(-(189. + 539. * Run) * Scarp * cos(A), (219. + 754. * Run) * Scarp * sin(A), Z);
            };
            Vista.Patch(97, 19, [&](int I, int J) -> Mesh::PatchSample {
                const double A = Circle * I / 96., T = J / 18.;
                const V P = Flank(A, T);
                const V Around = Flank(A + .029, T) - Flank(A - .029, T);
                const V Down = Flank(A, T + .024) - Flank(A, T - .024);
                const V Normal = (Around ^ Down).GetSafeNormal();
                const double Rim = exp(-17. * T);
                const double Heat = .15 + .38 * Rim + .09 * cos(A * 11. + 2.1 * T) +
                                    .09 * sin(18. * A - T * 7.4);
                const Finish Ash = Mix(Finish(Grain::Rock, 0x372237), Finish(0xd34727, .9, 0., .63), Heat);
                return {P, Normal, Ash.Shade(.84 + .29 * sin(A * 7. + T * 2.1) + .16 * sin(21. * A))};
            });
            Vista.Patch(97, 2, [&](int I, int J) -> Mesh::PatchSample {
                const V P = Flank(-Circle * I / 96., 0.);
                return {J ? Vent + Up * 19. : P, Up, J ? Flame : Finish(0xf15019, .82, 0., 1.24)};
            });
            constexpr double Sources[] = {-1.26, -.81, -.59, -.27, .23, .61, .78, 1.13};
            for (int K = 0; K < int(UE_ARRAY_COUNT(Sources)); ++K)
            {
                const double Rill = Sources[K];
                const bool Main = K == 1 || K == 6;
                Vista.Patch(5, 37, [&](int I, int J) -> Mesh::PatchSample {
                    const double U = J / 36., T = U * (Main ? .83 : .16 + .11 * sin(K * 2.7));
                    const double Stream = Rill + T * (.09 * sin(K) + .17 * sin(9. * T + K) +
                                                        .036 * cos(25. * T + K * 2.81));
                    const double Width = (Main ? .029 : .016) * (1. - U * U) *
                                         (1. + .39 * cos(18. * U + K) + .14 * sin(33. * U));
                    const V P = Flank(Stream + Width * (I - 2), T) + Up * 3.7 + Front * 5.;
                    const Finish Hot = Main ? Flame : Finish(0xff5727, .85, 0., 1.09);
                    return {P, Front, Mix(Hot, 0x722334, FMath::Abs(I - 2) * .43).As(Grain::Rock)};
                });
            }
            for (int J = 0; J < 24; ++J)
            {
                const double W = Pick(47., 137.);
                V Plume = Vent + V(Pick(-90., 63.), J * 17. + Pick(-68., 68.), J * 9.);
                if (J % 4 == 0)
                    Terra::Cloudbank(Vista, Plume, W * 2.1, W * 1.27, J * .71,
                                     Finish(0x42283d, .94, 0., .21), Finish(0xb05840, .91, 0., .32));
            }
            Light(Vent + Front * 247, 592, 291, 0xff6317, .71);
            if (Sub == 3)
                for (int S : {-1, 1})
                    for (int J = 0; J < 4; ++J)
                    {
                        V B(803. + 147. * J, S * (277. + 124. * J), -47.);
                        double H = 177. + J * 48. + S * 31.;
                        KilnTower(B, H);
                    }
            if (Sub == 4)
                for (int J : {-1, 1})
                {
                    V B(1471., J * 571., -161.);
                    Well(B, Pick(92., 143.), Coal);
                    for (int I = -3; I <= 3; ++I)
                    {
                        V A = B + V(0., I * 21., 154.);
                        Vista.HornCurve(A, A + V(-19., I * 3., 31.), A + V(11., I * 17., Pick(39., 98.)), 7.,
                                        Flame);
                    }
                    Light(B + Front * 123. + Up * 149., 276., 132., 0xff631c, .41);
                }
        }
        else if (!Rim)
        {
            if (Kiln)
            {
                for (int S : {-1, 1})
                    for (int J = 0; J < 3; ++J)
                    {
                        V B(870. + J * 230., S * (375. - 86. * J), 87. + J * 63.);
                        Well(B, 82., Coal);
                        for (int K : {-1, 1})
                        {
                            const V Lug = B + V(8., 79 * K, 132.);
                            Vista.Block(Lug, {10., 10., 17.}, Forging::Oxide);
                            Vista.Stem(Lug, B + V(8., 163 * K, 701.), 7., 7., Forging::BlueSteel, 16, true);
                            Vista.Stem(Lug, Lug + Front * 14., 6., 5., Forging::Brass, 12, true);
                        }
                        Flow({B + V(-50., -37. * S, 158.), B + V(-84., -37. * S, 157.),
                              B + V(-103., -37. * S, 117.), B + V(-121., -39. * S, -19.),
                              B + V(-143., -39. * S, -294.)},
                             9., 5. * S);
                    }
            }
            else
            {
                Disc({1374., 12., 302.}, Sub == 5 ? 106. : 71., 0xff6727);
                for (int I = 0; I < 7; ++I)
                {
                    const double R = 133. + I * 19.;
                    Halo(Vista, {1280., 10., 302.}, R, 2.67, I % 3 ? Forging::Oxide : Flame, I * .67,
                         Pick(1.71, 4.92));
                }
            }
        }
        Canyon(Rim ? Finish(Grain::Rock, 0x604047) : Scoria, !Rim);
        if (Rim)
        {
            // The iron survey bridge gives way over a rift.
            for (int S : {-1, 1})
                SurveyBridge(S);
            Bluff({1740., 117., -137.}, 263., 327., -31., Finish(Grain::Rock, 0x4c2432), 0xac5b44, false);
            Bluff({1650., -239., -168.}, 227., 343., 132., Finish(Grain::Rock, 0x4c2432), 0x98463a, false);
            Vista.Loft({{{1367., -16., -111.}, 241., 432.},
                        {{1424., 0., -24.}, 179., 279.},
                        {{1548., 53., 92.}, 151., 194.},
                        {{1651., 65., 164.}, 74., 102.}},
                       Finish(Grain::Rock, 0x623041), 13, false, .079);
            Flow({{1599., 69., 167.}, {1513., 73., 157.}, {1347., 66., 89.}, {1204., -19., 26.},
                  {1136., -42., -53.}},
                 12., -37.);
            Light({1097., 0., 37.}, 461., 310., 0xff5621, .73);
        }
        for (int S : {-1, 1})
        {
            for (int I = 0; I < 8; ++I)
            {
                V P(Pick(51., 327.), S * Pick(387., 599.), -29.);
                if (!Rim)
                    P.Y += S * .65 * FMath::Max(0., 485. - FMath::Abs(P.Y));
                Stone(Ground, P, Pick(37., 73.), Coal.Shade(Pick(.81, 1.45)), Pick(.98, 1.82));
                if (Rim && Sub >= 4)
                    Crystal(Ground, P, P + V(-53., S * 108., Pick(118., 202.)), 31.,
                            Finish(Grain::Crystal, 0x741a31, .32, 0., .12), Finish(Grain::Crystal, 0xc92239, .22, 0, .54));
            }
            for (int J = 0; J < 4; ++J)
                Fissure(S, Pick(413., 621.), -96. + J * 68., Pick(219., 311.), Coal, Flame);
            Light({302., S * 377., 53.}, 316., 174., 0xff5718, .41);
        }
        Flurry(0xff8f3c, 112, 2.4);
        Flurry(0xa68777, 70, .41);
    }

    void Cloud(V P, double W, uint32 Hue, bool Clear)
    {
        const Finish Underside = Mix(Hue, Clear ? 0x4a6a99 : 0x34264a, .45);
        const Finish Lip(Clear ? 0xffebc8 : 0xcf9186, .93, 0., Clear ? .71 : .32);
        Terra::Cloudbank(Vista, P, W * 2.87, W * (Clear ? .91 : 1.23), P.Y * .016, Underside, Lip);
        Terra::Cloudbank(Vista, P + V(-.49, -.67, -.19) * W, W * 1.93, W * .51,
                         P.Z * .016, Underside, Mix(Hue, Lip, .28));
        if (Clear)
        {
            for (int I = 0; I < 4; ++I)
            {
                V A = P + V(-.68, Pick(-1.27, 1.02), Pick(.22, .43)) * W;
                Shoot(Vista, A, A + V(0., 1.31, -.13) * W, A + V(.01, Pick(1.61, 2.54), .27) * W,
                      W * Pick(.018, .033), Finish(0xc8e8f6, .98, 0, .23));
            }
        }
        Light(P + V(-W, 0., .21 * W), W * 3., W, 0xffebce, Clear ? .13 : .26);
    }

    void Isle(V P, double R)
    {
        const Finish Bank(Grain::Rock, 0x635974, .92, 0, .11), Moss(Grain::Grass, 0x729f47, .91, 0, .086);
        const double Skew = Pick(-.51, .51);
        for (int I = 0; I < 6; ++I)
        {
            V Foot = P + V(-.36, Pick(-.82, .82), -.03) * R;
            V Tip = Foot + V(.33, Skew + Pick(-.34, .12), Pick(-1.55, -.55)) * R;
            V Bend = Foot + V(-.14, .11, -.62) * R;
            Finish Edge = Bank.Shade(Pick(.61, 1.07));
            if (R < 88.)
                Shoot(Vista, Foot, Bend, Tip, R * .184, Edge);
            else
                Vista.HornCurve(Foot, Bend, Tip, R * .184, Edge);
        }
        Vista.Loft({{P + V(R * .17, R * Skew, -R * (1.34 + Skew)), R * .07, R * .139},
                    {P + V(0., R * .24, -R * .87), R * .36, R * .54},
                    {P - Up * R * .28, R * .58, R * .91},
                    {P - Up * R * .09, R * .67, R}},
                   Bank, 12, false, .086);
        Vista.Loft({{P - Up * R * .14, R * .66, R * 1.01},
                    {P, R * .72, R * 1.04},
                    {P + Up * .084 * R, R * .47, R * .78},
                    {P + Up * .122 * R, R * .17, R * .39}},
                   Moss, 12, false, .074);
        for (int S : {-1, 1})
        {
            V B = P + V(-.26, S * .68, -.12) * R;
            Vista.HornCurve(B, B + V(-.13, S * .37, -.35) * R, B + V(.21, -S * .31, -.69) * R, R * .29,
                            Bank.Shade(.81));
            for (int I = 0; I < 5; ++I)
            {
                V Q = P + V(-.71, S * Pick(.17, .77), -.075) * R;
                V Bend = Q + V(-.07, .14 * S, -.29) * R;
                V Tip = Q + V(.16, -.05, Pick(-.84, -.39)) * R;
                const auto First = Vista.FirstVertex();
                const double W = R * Pick(.018, .055);
                const Finish Vine(Grain::Leaf, I % 2 ? 0x336047 : 0x457437);
                if (R < 88.)
                    Shoot(Vista, Q, Bend, Tip, W, Vine);
                else
                    Vista.HornCurve(Q, Bend, Tip, W, Vine);
                Vista.Breeze(First, Q.Z, Tip.Z - Q.Z, FMath::Min(8., R * .048));
            }
        }
        if (R > 70)
        {
            for (int I = 0; I < 41; ++I)
            {
                V A = P + V(-.51, Pick(-.89, .89), .021) * R;
                Vista.Tri(A - Right * .021 * R, A + Right * .034 * R, A + V(-.02, -.03, Pick(.025, .092)) * R,
                          Finish(Grain::Grass, I % 2 ? 0x60903e : 0x9ebd52), Front);
            }
            // Ragged trailing foliage on the undercut banks.
            for (int I = 0; I < 13; ++I)
            {
                const double U = I / 6. - 1.;
                const V Start = P + V(-.74 + .28 * U * U, .91 * U, -.07) * R;
                const double Length = R * (.21 + .13 * sin(I * 2.13));
                const auto First = Vista.FirstVertex();
                for (int K = 0; K < 7; ++K)
                {
                    const V Root = Start + V(-.059, .042 * sin(K), -K / 7.) * Length;
                    Terra::Broadleaf(Vista, Root, V(-.03, .26 * cos(K * 3.), -.39) * Length,
                                     R * .036, .17, Moss.As(Grain::Leaf).Shade(.74 + .27 * cos(K * 1.73)));
                }
                Vista.Breeze(First, Start.Z, -Length, FMath::Min(6.7, Length * .15));
            }
            for (double K : {-.78, -.58, .69})
                Pine(P + Right * R * K, R * Pick(.35, .81), false);
        }
    }

    // Fit the iron shoe and brass hoops to the changing radius of the dock post.
    void DockPost(V P, int Side)
    {
        const Finish Timber(Grain::Wood, 0x70402a);
        Ground.Stem(P, P + Up * 137., 26., 19., Timber, 44, true);
        Forging::Turn(Ground, Up, {{0., 29., .61, Forging::Oxide}, {11., 29., 1., Forging::BlueSteel},
                      {14., 26., 1., Forging::Steel}}, P);
        for (int J : {0, 3, 4, 5})
        {
            const double H = J * 21. + 15.;
            const double R = 26. - 7. * H / 137.;
            Forging::Turn(Ground, Up, {{0., R, .62, Forging::Brass}, {1.4, R + 2., .9, Forging::Brass},
                          {6., R + 1.8, 1.1, Forging::Brass}, {8., R - .25, 1., Forging::Gilt}}, P + Up * H);
            for (int I = -1; I <= 1; ++I)
            {
                const V Pin = P + Up * (H + 4.) + (Front * cos(I * .94) + Right * sin(I * .94)) * (R + 1.8);
                Ground.Oval(Pin, V(1.5), Forging::Steel, 8, true);
            }
        }
        Forging::Turn(Ground, Up, {{127., 20., .67, Forging::Oxide}, {130., 27., .88, Forging::BlueSteel},
                      {137., 27., 1., Forging::BlueSteel}, {139., 25., 1., Forging::Steel},
                      {139., 20., .92, Forging::Brass}, {140., 18., .72, Forging::Oxide}}, P);
        Ground.Stem(P + Up * 95., P + V(0, Side * 324., 6.), 7., 7., Finish(Grain::Cord, 0x70503a), 20, true);
    }

    void Air()
    {
        const bool Storm = Zone == 10 || Sub == 3;
        Sky(Storm ? 0x976d58 : 0x60bddd, Storm ? 0x241d44 : 0x1f4694, Storm ? .68 : .47);
        if (!Storm)
            Disc({3480., 117., 321.}, 73., 0xffdb7a);
        for (int I = -4; I <= 4; ++I)
        {
            V B(Pick(2540., 3420.), 417. * I, Pick(-146., 118.));
            if (!Storm)
                B.Z = -538. + FMath::Abs(I) * 119. + Pick(-26., 58.);
            Cloud(B, Pick(119., 241.), Storm ? 0x836e79 : 0xa5c9e1, !Storm);
            if (Storm)
                Cloud(B + Up * 493, Pick(134., 201.), 0x4a3646, false);
            else if (FMath::Abs(I) >= 2)
                Cloud(B + Up * Pick(209., 376.), Pick(95., 148.), 0x8bb0d7, true);
        }
        Light({1870., -175., 113.}, 1560., 454., Storm ? 0xe48646 : 0xffda83, Storm ? .25 : .083);
        if (Zone == 9)
        {
            Path(Finish(Sub == 1 ? Grain::Stone : Grain::Soil, 0x93755c), Finish(Grain::Rock, 0x635868), Sub == 1);
            for (int S : {-1, 1})
            {
                for (int I = 0; I < 5; ++I)
                {
                    V B(Pick(1587., 2470.), S * Pick(211., 1491.), Pick(-16., 391.));
                    Isle(B, Pick(27., 77.));
                }
                const V L(924., S < 0 ? -589. : 558., Sub < 4 ? (S < 0 ? 278. : 304.) : (S < 0 ? 150. : 192.));
                Isle(L, S < 0 ? 207. : 131.);
                if (S > 0 && (Sub == 1 || Sub == 4))
                {
                    Watchtower(L + V(0., 13., 7.), 115., 26., true);
                    Watchtower(L + V(13., -54., 4.), 71., 18., true);
                    Watchtower(L + V(-17., 64., 1.), 62., 13., true);
                }
                if (S < 0)
                {
                    Isle(L + V(145., -162., 91.), 98.);
                    for (int K = 0; K < 7; ++K)
                    {
                        V A = L + V(-138., 52. + K * 25., 8.);
                        Vista.Block(A, {38., 12., 6.}, Bark.As(Grain::Wood), FRotator(0., 0., Pick(-7., 7.)));
                        if (K % 3 == 0)
                        {
                            Vista.Stem(A - Up * 34, A + Up * 38, 7., 8., Bark.As(Grain::Wood), 20, true);
                            Vista.Stem(A + Up * 24, A + Up * 34, 9., 9., Forging::Brass, 20, true);
                        }
                    }
                    for (int K = 0; K < 8; ++K)
                        Hoop(L + V(-138., 202., -8. - 19. * K), Right.RotateAngleAxis(K % 2 ? 68. : -22., Up),
                             12., 2.5, 20, Forging::Temper);
                }
                if (Sub == 3)
                    Lightning(L + V(0., S * 61., 246.), L + V(0., 0., 57.));
                if (Sub == 1 || Sub == 2)
                    DockPost({179., S * 397., -8.}, S);
                else
                    for (int J = 0; J < 3; ++J)
                    {
                        V B(197. + J * 64., S * (436. + J * 59.), -16.);
                        double H = Pick(49., 99.);
                        Stone(Ground, B, 67., Finish(Grain::Rock, 0x625568), H / 62.);
                        Stone(Ground, B + Up * H * .69, 51., Finish(Grain::Grass, 0x537e40), .54);
                        const auto First = Ground.FirstVertex();
                        for (int K = 0; K < 14; ++K)
                        {
                            V A = B + V(Pick(-42., 19.), Pick(-51., 32.), H * .72);
                            Shoot(Ground, A, A + V(-5., 4., 21.), A + V(2., 17., Pick(21., 48.)),
                                  Pick(2., 5.), Finish(Grain::Grass, K % 2 ? 0x84a43e : 0x6a8a3b));
                        }
                        Ground.Breeze(First, B.Z + H * .72, 41., 6.5);
                    }
            }
            for (int I = -14; I <= 14; ++I)
            {
                V A(393., I * 55., -13.);
                Stone(Ground, A, 31., Finish(Grain::Rock, I % 3 ? 0x5e6850 : 0x598149), Pick(.56, 1.24));
            }
            if (Sub < 4)
                Span({905., -444., 285.}, {905., 478., 312.}, Sub == 2 ? 37. : 51., Sub == 2);
            if (Sub == 1)
                Standard({169., -462., -8.}, 252., 0x9a273d, true,
                         Bark.As(Grain::Wood), Forging::Brass, Forging::BlueSteel);
            for (int S : {-1, 1})
                AlpineBank(S, false);
            if (Weather)
                Weather->Flock = {FlockKind::Birds, Rng.GetCurrentSeed()};
            for (int J = 0; J < 7 * 3; ++J)
                Rng.GetUnsignedInt();
        }
        else
        {
            Path(Finish(Grain::Stone, 0x6b6472), Finish(Grain::Rock, 0x414160), true, false);
            for (int I = -11; I <= 11; ++I)
            {
                V A(419., 65. * I, -18.);
                Ground.Block(A, {21., 32., 27.}, Forging::BlueSteel);
                Terra::Paver(Ground, A + Up * 28., 22., 32., Finish(Grain::Stone, 0x504e67));
                if (I % 3 == 0)
                {
                    Ground.Block(A + Up * 39., {23., 26., 16.}, Finish(Grain::Brick, 0x484464));
                    Ground.Block(A + Up * 54., {24., 27., 1.9}, Forging::Brass);
                    Terra::Paver(Ground, A + Up * 61., 25., 29., Finish(Grain::Stone, 0x605c71));
                }
            }
            for (int S : {-1, 1})
            {
                for (int I = 0; I < 6; ++I)
                {
                    V P(734. + I * 202., S * (774. - 39. * I + 94. * sin(I * 4. + S)), -113.);
                    const double Height = Pick(194., 359.), Width = Pick(44., 76.);
                    Vista.Stem(P - Up * 389., P + Up, Width * 1.66, Width * 1.19, Finish(Grain::Brick, 0x302e50), 32, true);
                    for (int K : {0, 1})
                        Vista.Stem(P - Up * (11. + 76. * K), P - Up * (76. * K), Width * 1.36,
                                   Width * 1.31, Finish(Grain::Stone, 0x615566), 18);
                    Watchtower(P, Height, Width, true);
                }
                // A pair of iron conductors carries the storm above the bridge.
                const V Ball = Conductor({412., S * 438., -3.}, true);
                Light(Ball + Front * 30., 93., 137., 0x57baff, .62);
                Lightning(Ball - Front * 70., V(1021., 136. * S, Sub == 3 ? 233. : 431.));
                Standard({139., S * 395., -3.}, 191., 0x2f426e, false,
                         Bark.As(Grain::Wood), Forging::Brass, Forging::BlueSteel);
            }
            if (Sub == 3)
            {
                V Core(973., 0., 312.);
                for (int I = 0; I < 4; ++I)
                    if (I % 2)
                        Hoop(Core, Right, 121. + I * 21., 6., 96, Forging::Brass);
                    else
                        Halo(Vista, Core, 121. + I * 21., 2., ArcLight);
                Disc(Core, 49., 0x618eff);
            }
            if (Sub == 4)
                Watchtower({1723., -748., -67.}, 243., 48., true);
        }
        Flurry(Storm ? 0x9ee6ff : 0xffddb6, 73);
    }

    // Both flights share a taper and rise. Cut each stone between the same
    // two radial planes as its neighbours, even on the outside of the bend.
    void Flight(int Side, Finish Veil, Finish Body, Finish Shimmer)
    {
        const V Center(1531., -29., -93.);
        auto Radial = [&](double Step) {
            const double A = 7.41 * Step / 51. + .167;
            return V(-Side * sin(A), Side * cos(A), 0.);
        };
        auto Orbit = [&](double Step, double Offset) {
            const double T = Step / 51.;
            return Center + Radial(Step) * (462. - 126. * T + Offset) + Up * (581. * T);
        };
        for (int I = 0; I < 52; ++I)
        {
            const double T = I / 51.;
            const V Root = Orbit(I, 0.);
            const Finish Bed = Mix(Veil, Body, .38 + .31 * T).As(Grain::Stone);
            const Finish Cap = Mix(Body, Shimmer, .26 + .37 * T).As(Grain::Stone);
            // Recess the bed below the projecting nosing and bevel the lip.
            auto Corner = [&](double Step, double Offset, double Height) {
                V P = Orbit(Step, Offset);
                P.Z = Root.Z + Height;
                return P;
            };
            auto Course = [&](double Width, double Height, double Half) {
                return TStaticArray<V, 4>{Corner(I - Half, -Width, Height), Corner(I - Half, Width, Height),
                                          Corner(I + Half, Width, Height), Corner(I + Half, -Width, Height)};
            };
            const auto Base = Course(55., -10., .5), Seat = Course(55., 3., .5);
            const auto Lip = Course(59., 3., .51), Edge = Course(59., 7., .51), Top = Course(57., 9., .48);
            Vista.Quad(Base[0], Base[1], Base[2], Base[3], Bed.Shade(.46), -Up);
            Vista.Quad(Top[0], Top[1], Top[2], Top[3], Cap, Up);
            for (int K = 0; K < 4; ++K)
            {
                const int J = (K + 1) % 4;
                const V Out = ((Seat[K] + Seat[J]) * .5 - Root).GetSafeNormal2D();
                Vista.Quad(Base[K], Base[J], Seat[J], Seat[K], Bed, Out);
                Vista.Quad(Seat[K], Seat[J], Lip[J], Lip[K], Forging::Oxide, -Up);
                Vista.Quad(Lip[K], Lip[J], Edge[J], Edge[K], Cap.Shade(.78), Out);
                Vista.Quad(Edge[K], Edge[J], Top[J], Top[K], Cap.Shade(1.35), Out);
            }
            if (I % 4 == 0 || I == 51)
            {
                const V Post = Orbit(I, 48.);
                Forging::Turn(Vista, Up, {{8., 9., .8, Forging::Oxide}, {12., 9., 1., Forging::Brass},
                              {16., 5., 1.2, Forging::Brass}, {19., 3., 1., Forging::BlueSteel},
                              {36., 3., 1., Forging::BlueSteel}, {40., 6., 1., Forging::Brass},
                              {44., 7., 1.2, Forging::Gilt}, {46., 5., 1., Forging::Gilt}}, Post, 0., 16);
                Crystal(Vista, Post + Up * 45., Post + Up * 65., 7., Shimmer, Shimmer.Shade(1.65));
            }
        }
        // Sweep a round handrail through the collars and two load-bearing
        // stringers under the treads, including the exposed ends of each run.
        auto Rail = [&](double Offset, double Height, double Radius, Finish Metal) {
            auto Point = [&](double Step) { return Orbit(Step, Offset) + Up * Height; };
            Vista.Patch(13, 157, [&](int I, int J) -> Mesh::PatchSample {
                const double Step = J / 3. - .5, Angle = Circle * (I % 12) / 12.;
                const V Along = (Point(Step + .01) - Point(Step - .01)).GetSafeNormal();
                const V Across = (Along ^ Up).GetSafeNormal();
                const V N = Across * cos(Angle) + (Along ^ Across) * sin(Angle);
                return {Point(Step) + N * Radius, N, Metal};
            });
            for (double End : {-.5, 51.5})
                Vista.Oval(Point(End), V(Radius * 1.08), Forging::Brass, 12, true);
        };
        Rail(48., 41., 2.7, Forging::Gilt);
        for (int S : {-1, 1})
            Rail(S * 41., -10., 8., Forging::BlueSteel);
        Light(Center + V(-563., Side * 134., 179.), 241., 277., 0x6cb0ec, .17);
    }

    void Prism()
    {
        const bool Cave = Zone == 7, Sun = Zone == 17;
        const Finish Veil(Grain::Rock, Cave ? 0x392451 : Sun ? 0x925b60 : Zone == 16 ? 0x4a356c : 0x383967);
        const auto &Mirror = Mineral(CrystalCut::Mirror);
        // Fine inclusions on the broad facets. The default gear scale reads
        // as a grid on the distant peaks and the polished face of the Heart.
        auto MineralFace = [](Finish Dye) {
            Dye.RepeatScale = .32f;
            return Dye;
        };
        const Finish Body = MineralFace(Zone == 15 ? Mirror.Body :
            Finish(Grain::Crystal, Cave ? 0x4969b0 : Sun ? 0x7a6392 : 0x9289cb, .22, 0, .097));
        const Finish Shimmer = MineralFace(Zone == 15 ? Mirror.Shine :
            Finish(Grain::Crystal, Cave ? 0x78e0ff : Sun ? 0xffdd84 : 0xffc3f2, .14, 0, .55));
        Finish PeakRock = Body.As(Grain::Rock);
        PeakRock.RepeatScale = .24f;
        Sky(Sun ? 0xffb39a : Cave ? 0x7158b2 : 0x93d8eb, Sun ? 0x673974 : Cave ? 0x17193a : 0x3d448f);
        const Finish Track(Zone >= 16 ? Grain::Stone : Grain::Soil, Sun ? 0x9e8392 : Cave ? 0x675481 : 0x8e9dac);
        Path(Track, Veil, Zone >= 16, Zone < 16);
        Ridge(2310., 117., 179., Veil, PeakRock);
        if (Cave)
        {
            Canyon(Finish(Grain::Rock, 0x2e2148), false);
            for (int I = 0; I < 38; ++I)
            {
                V Top(Pick(535., 1421.), Pick(-1050., 1050.), 509.);
                double L = Pick(82., 201.) + (FMath::Abs(Top.Y) > 519. ? 89. : 0.);
                Crystal(Vista, Top, Top + V(7., Pick(-51., 51.), -L), L * .219,
                        MineralFace(Mix(Veil, Body, .23).As(Grain::Crystal)), Body);
            }
            if (Sub == 4)
            {
                V Heart(1231., 0., -6.);
                Bluff(Heart - Up * 192., 231., 231., -19., Veil, Body, false);
                for (int I = 0; I < 18; ++I)
                {
                    V A = Heart + V(Pick(-156., 31.), Pick(-171., 171.) + (I % 2 ? -477. : 477.), -209.);
                    Crystal(Vista, A, A + V(-9., A.Y * .38, Pick(219., 314.)), 34.,
                            MineralFace(Veil.As(Grain::Crystal)), Body);
                }
                const V Spire = Heart + V(-14., -37., 401.);
                Crystal(Vista, Heart, Spire, 148., MineralFace(Finish(Grain::Crystal, 0x562e88)),
                        MineralFace(Finish(Grain::Crystal, 0xda95f7)));
                // Broken strata cradle the high crystal. Leave the central
                // facet blue-violet to separate it from the colossus.
                for (int I = -4; I <= 4; ++I)
                {
                    const double W = 79. + 21. * sin(2.13 * I);
                    V A = Heart + V(-178. + 13. * I, I * 57., -23. + FMath::Abs(I) * 14.);
                    const double Peak = .77 + .27 * cos(4.2 * I);
                    Terra::Outcrop(Vista, A - Up * 115., V(1.36 * W, 1.13 * W, 148.), Finish(Grain::Rock, 0x422f67));
                    Terra::Outcrop(Vista, A, V(.91, 1.39, Peak) * W, Finish(Grain::Rock, 0x3e285e));
                    Crystal(Vista, A, A + V(-18., I * 21., 48. + FMath::Abs(I) * 23.), W * .33,
                            Finish(Grain::Crystal, 0x3b2a69), Finish(Grain::Crystal, 0x983794));
                }
                Light(Heart + V(-383., 0., 17.), 487., 277., 0x8472fa, .23);
                Light(Heart + V(-128., 0., 257.), 391., 512., 0xed70fb, .34);
                Light(Spire + V(-21., 0., -34.), 81., 232., 0xf0a0ff, .29, 66.);
            }
        }
        if (Sun)
        {
            for (int S = 0; S < (Sub == 5 ? 2 : 1); ++S)
            {
                V B(2210., Sub == 5 ? S * 369. - 178. : 57., S ? 214. : 302.);
                Disc(B, S ? 54. : 83., S ? 0x9ee7ff : 0xffda5c);
                const double Scale = S ? 57. : 84.;
                Hoop(B, Right, Scale * 1.31, 4., 80, Forging::Brass);
                Hoop(B + Front * 3., Right, Scale * 1.41, 2.6, 80, Forging::Gilt);
                Hoop(B, Right, Scale * 1.76, 3.8, 96, Forging::Brass);
                for (int J = 0; J < 24; ++J)
                {
                    const V Out(0., cos(Circle * J / 24.), sin(Circle * J / 24.));
                    const V Hub = B + Out * (Scale * 1.76);
                    Vista.Stem(B + Out * (Scale * 1.28), Hub, 5., 3., Forging::Brass, 12, true);
                    if (J % 2 == 0)
                    {
                        Vista.Stem(Hub, B + Out * (Scale * 2.28), 6., .8, Forging::Gilt, 12, true);
                        Vista.Oval(Hub + Front * 4., {4., 6., 6.}, Shimmer, 12, true);
                    }
                }
            }
        }
        Ridge(1600., -61., 96., Veil, Mix(PeakRock, Veil, .57));
        for (int S : {-1, 1})
        {
            for (int I = 0; I < 21; ++I)
            {
                V A(Pick(633., 1822.), S * Pick(287., 1131.), -61.);
                double H = Pick(151., 449.);
                V B = A + V(17., S * Pick(-97., 186.), H);
                Finish Face = Mix(Body, Veil, Pick(.13, .75));
                Crystal(Vista, A, B, Pick(45., 95.), Face, Mix(Body, Shimmer, .56), !Cave);
            }
            for (int J = 0; J < 4; ++J)
            {
                V B(Pick(-29., 241.), S * Pick(429., 591.), -31.);
                Stone(Ground, B, 72., Veil);
                for (int I = -1; I <= 1; ++I)
                {
                    V Tip = B + V(-28., I * 63., Pick(121., 238.) - FMath::Abs(I) * 46.);
                    Tip.Y += S * (I == 0 ? 26. : 17.) * cos(2.1 * J);
                    Tip.Z *= 1. + .21 * cos(I * 4.3 + J * 2.7 + S);
                    Finish Tone = Mix(Body, Veil, I == 0 ? .14 : .51);
                    Crystal(Ground, B + Right * I * 26., Tip, Pick(23., 38.), Tone, Shimmer, !Cave);
                }
            }
            for (int I = 0; I < 11; ++I)
            {
                const V Foot(29. + 41. * cos(I * 3.4), S * (319. + I * 16.), -7.);
                const double H = 16. + 41. * (.5 + .5 * sin(I * 3.95 + S));
                Terra::Outcrop(Ground, Foot, V(11., 29., 17.), Veil);
                Crystal(Ground, Foot, Foot + V(-7., 29. * cos(I * 4.3), H), H * .21, Body, Shimmer);
            }
            Light({202., S * 399., 69.}, 187., 261., Sun ? 0xff9c4f : Cave ? 0x9e6afa : 0x57e8e7, .24);
            if (Zone == 16)
                Flight(S, Veil, Body, Shimmer);
            if (Zone == 15 && Weather)
                Weather->Crystals.Add(CrystalCut::Mirror, Rng, V::ZeroVector, 0., S);
            if (Cave || Zone == 16)
                for (int J = 0; J < 5; ++J)
                    Light({801., S * (223. + J * 46.), 219.}, Pick(29., 68.), 426.,
                          J % 2 ? 0x7395ff : 0xcf84fe, Pick(.09, .26), S * 163.);
        }
        Flurry(Sun ? 0xffda73 : 0x79f6ff, 132);
    }

    // The last bay of the hall. A leaded rose gives the light a
    // source and makes the silhouettes between the distant columns legible.
    void Apse(Finish Rock, Finish Trim, uint32 Hue, bool Flanking)
    {
        const Finish Wall = Mix(Rock, 0x171a32, .62), Lead(Grain::Iron, 0x33334a, .56);
        const Finish Glass = Mix(Finish(Grain::Crystal, Hue, .34, 0., 1.04), Finish(0x88adcf, .93, 0., .47), .27);
        const Finish Honey = Mix(Finish(Grain::Crystal, 0xe7bd6e, .37, 0., .72), Glass, .29);
        const V End(2347., 0., 0.);
        Vista.Block(End + V(39., 0., 226.), {33., 1566., 434.}, Wall);
        for (int I = -6; I <= 6; ++I)
        {
            const V Base = End + V(-11., 198. * I, -15.);
            if (FMath::Abs(I) >= 2)
            {
                Vista.Stem(Base, Base + Up * 671., 41., 29., Rock.Shade(.87), 12);
                for (int J : {0, 1, 7})
                    Vista.Stem(Base + Up * (59. * J), Base + Up * (59. * J + 17.), 52., 49., Trim, 13);
                const V Pane = Base + V(-3., I < 0 ? -93. : 93., 138.);
                Vista.Block(Pane + Up * 104., {7., 36., 104.}, Glass.Shade(.53));
                Vista.Tri(Pane + V(-7., -36., 207.), Pane + V(-7., 36., 207.),
                          Pane + V(-7., 0., 276.), Glass.Shade(.71), Front);
                for (int L : {-1, 0, 1})
                    Vista.Block(Pane + V(-11., 0., 109. + L * 69.), {4., 36., 5.}, Lead);
                Vista.Block(Pane + V(-11., 0., 123.), {4., 4., 121.}, Lead);
            }
        }
        for (int S : {-1, 1})
        {
            if (!Flanking && S < 0)
                continue;
            const V C = End + V(-89., Flanking ? S * 491. : 0., Flanking ? 278. : 243.);
            const double R = Flanking ? 106. : 158.;
            // Each lead rim needs its own vertices so its metal response ends at the glass.
            constexpr double Rings[] = {.01, .16, .21, .41, .69, .78, .81, .87, .96};
            for (int Band = 0; Band < 8; ++Band)
            {
                const Finish Dye = Band == 1 || Band == 5 ? Lead : Band == 0 || Band == 6 ? Honey : Glass;
                Vista.Patch(81, 2, [&](int I, int Row) -> Mesh::PatchSample {
                    const int J = Band + Row;
                    const double A = Circle * I / 80.;
                    const V Ray(0., cos(A), sin(A));
                    const double Petal = .5 - .5 * cos(A * 8.);
                    const double Radius = Rings[J] * (J == 4 ? .79 + .21 * Petal : 1.);
                    return {C + Ray * (R * Radius), Front, Dye.Shade(.64 + .36 * Petal)};
                });
            }
            for (int J = 0; J < 8; ++J)
            {
                const double A = Circle * J / 8.;
                const V Ray(0., cos(A), sin(A));
                const V Edge = Ray ^ Front;
                Vista.Stem(C + Ray * R * .18, C + Ray * R * .98, R * .017, R * .026, Lead, 5);
                for (int K : {-1, 1})
                {
                    const V Start = C + Front * 4. + Ray * R * .46;
                    Shoot(Vista, Start, Start + Ray * (.29 * R) + Edge * (K * R * .068),
                          Start + Ray * (.29 * R) + Edge * (K * R * .31), R * .02, Trim);
                }
            }
            Halo(Vista, C, R, R * .058, Rock);
            Halo(Vista, C + Front * 9., R * 1.07, R * .019, Trim);
            Light(C + Front * 16., R * 2.2, R * 2.2, Hue, .31);
            for (int J : {-1, 0, 1})
                Light(C + V(-623., 29. * J - 89., -91.), J ? 27. : 61., 282., Hue, .089, 193.);
        }
        for (int S : {-1, 1})
        {
            const V Base(1450., S * 431., -19.);
            Vista.Stem(Base, Base + Up * 531., 36., 26., Rock, 18);
            Light(Base + V(-33., -42. * S, 144.), 207., 496., Hue, .17, S * 73.);
        }
    }

    void Tombs()
    {
        const bool Ruin = Zone == 4, Hall = Zone == 21, Books = Zone == 22, Throne = Zone == 23;
        const uint32 Hue = Ruin ? 0xbb93e7 : Hall ? 0xffaa36 : Books ? 0xe3f2df : 0xe3597f;
        TGuardValue<bool> KeepGround(Ground.KeepFacets, true), KeepVista(Vista.KeepFacets, true);
        const Finish Beacon(Grain::Crystal, Hue, .27, 0, 1.33);
        const Finish Stone(Grain::Stone, Hall ? 0x774339 : Books ? 0x92909a : 0x4a4357);
        const Finish Gilt(Grain::Gold, 0xffc364, .32, .98, .07);
        const Finish Brasswork(Grain::Bronze, 0xe79c55, .39, .94);
        const Finish Glass(Grain::Crystal, Hue, .24, 0., .81);
        // Use the fine, matte ivory profile for wax, separate from the cord and flame.
        const Finish Wax(Grain::Bone, 0xe4c99c, .52);
        const Finish Leather(Grain::Rawhide, 0xebe0c5, .74);
        const Finish Metal = Hall ? Brasswork : Books ? Finish(Grain::Steel, 0xc7d5dd, .38, .93, .17) : Gilt;
        Finish Paving(Grain::Stone, Hall ? 0x93644e : Books ? 0x908e98 : 0x665e76, .48);
        Paving.RepeatScale = 1.34;
        Sky(Hall ? 0x793d37 : Ruin ? 0x483d70 : 0x3d2c60, 0x1c1a37, .43);
        Path(Paving, Stone.As(Grain::Rock).Shade(.67), true, !Books);
        Apse(Stone, Metal, Hue, Throne || (Ruin && Sub == 3));
        Light({1180, 5, 203}, 594., 413., Hue, Books ? .21 : .29);
        // Carry the paved aisle right through the arch to anchor the
        // columns even when the foreground slides away in a transition.
        Vista.Block({1641., 0., -67.}, {1272., 1469., 31.}, Stone.Shade(.74));
        if (!Ruin || Sub != 2)
        {
            for (int I = 0; I < 12; ++I)
                for (int J = -7; J <= 7; ++J)
                {
                    V B(511. + 203. * I, 172. * J + double((I % 2) * 81), -24.);
                    Finish Tile = Mix(Stone, 0xb3a09c, .081).Shade(Pick(.61, .89));
                    const double Aisle = FMath::SmoothStep(.0, 291., FMath::Abs(B.Y));
                    const double Wash = .38 * exp(-FMath::Square((B.X - 1270.) / 597.));
                    Tile = Mix(Tile, Finish(Hue, .89, 0., .27), (1. - Aisle) * Wash);
                    Terra::Paver(Vista, B + Up * 15., 100.6, 85.2, Tile.Shade(1. - .38 * Aisle));
                }
            for (int S : {-1, 1})
            {
                Vista.Block({1443., S * 126., -8.}, {1002., 3., 1.}, Metal);
                Vista.Block({1443., S * 164., -8.}, {1002., 2., 1.}, Metal);
                for (int I = 0; I < 21; ++I)
                {
                    const V Center(473. + I * 91., S * 145., -7.3);
                    Vista.Quad(Center - Right * 13., Center + Front * 28., Center + Right * 13.,
                               Center - Front * 28., Metal, Up);
                }
            }
        }
        if (Ruin && Sub == 2)
        {
            Vista.Block({929, 0, -31}, {731, 1013, 18}, Finish(Grain::Water, 0x155672, .21, 0, .15));
            for (int I = 0; I < 127; ++I)
            {
                V P(Pick(508., 1318.), Pick(-868., 868.), -11.);
                Vista.Quad(P - Right * 54, P - Front * 4, P + Right * 31, P + Front * 6,
                           Finish(Grain::Water, 0x68b68f, .29, 0, .18), Up);
            }
        }
        for (int S : {-1, 1})
        {
            for (int J = 0; J < 5; ++J)
            {
                V P(411. + J * 317., S * (517. + J * 13.), -27.);
                double H = (Ruin && Sub <= 2 ? Pick(123., 378.) : 547.);
                Vista.Loft({{P, 66., 72.},
                            {P + Up * H * .19, 49., 53.},
                            {P + Up * H * .93, 39., 46.},
                            {P + Up * H, 64., 68.}},
                           Stone.Shade(.91), 11, false, .103);
                for (int K : {0, 1, 2})
                    Vista.Stem(P + Up * H * .11 * K, P + Up * (H * .11 * K + 9.), 67., 66., Metal, 18);
                if (H > 369.)
                    for (int K = -3; K <= 3; ++K)
                    {
                        const V Out(-cos(K * .36), sin(K * .36), 0.);
                        Vista.Stem(P + Out * 49. + Up * 114., P + Out * 41. + Up * 411.,
                                   3.5, 2.9, Stone.Shade(K % 2 ? .65 : 1.1), 7);
                        Vista.Stem(P + Out * 49. + Up * 107., P + Out * 49. + Up * 119., 5., 5., Metal, 7);
                    }
                if (Hall)
                {
                    Crystal(Vista, P + V(-81., -37. * S, 17.), P + V(-64., 42. * S, 436.), 84.,
                            Finish(Grain::Crystal, 0x8c431b, .31, 0, .29), Beacon);
                    Light(P + V(-113., 0., 203.), 179., 331., Hue, .32);
                }
                if (J < 4 && (Hall || Throne || (Ruin && Sub <= 2)))
                {
                    V A = P + V(-93., -112. * S, 0.);
                    Vigil(A, 1.07 + .16 * J, Stone.Shade(.71), Beacon, Brasswork);
                    Light(A + V(-68., 0., 121. + 13. * J), 93., 142., Hue, .31);
                }
            }
            if (!Books)
            {
                // Retaining galleries frame the processional instead of
                // letting the flagstones meet the distant sky.
                for (int J = 0; J < 7; ++J)
                {
                    V A(628. + J * 229., S * (671. + J * 37.), -13.);
                    Finish Wall = Stone.Shade(Pick(.51, .81));
                    Vista.Block(A + Up * 314., {118., 47., 324.}, Wall);
                    V Edge = A - Right * S * 47.;
                    Vista.Stem(Edge, Edge + Up * 529., 39., 29., Wall.Shade(1.18), 13);
                    for (int K = 0; K < 4; ++K)
                        Vista.Block(A + Up * (61. + K * 129.), {119., 58., 11.}, Wall.Shade(1.43));
                    if (J % 3)
                        continue;
                    V Lantern = Edge + V(-48., -58. * S, 189.);
                    // A wrought wall arm reaches the underside of each cup.
                    Vista.Stem(Edge + V(-21., -17. * S, 91.), Lantern - Up * 23., 12., 9., Metal, 11);
                    Vista.Stem(Lantern - Up * 39., Lantern + Up * 4., 6., 11., Metal, 11);
                    Vista.Stem(Edge + Up * 129., Lantern - Up * 14., 9., 13., Metal, 9);
                    Vista.Stem(Edge + Up * 184., Lantern, 7., 9., Metal, 9);
                    if (Ruin)
                        Forging::Turn(Vista, Up, {{-17., 11., .67, Brasswork}, {-12., 19., 1., Metal},
                                                   {-9., 19., .82, Brasswork}, {4., 34., 1., Forging::BlueSteel},
                                                   {7., 37., 1., Metal}, {12., 38., 1.21, Metal}}, Lantern);
                    else
                        Vista.Stem(Lantern - Up * 14., Lantern + Up * 12., 18., 38., Metal, 11);
                    WickFire(Lantern + Up * 11., 66., 15., Beacon, S * .92 + J);
                    Light(Lantern + Front * 18., 97., 127., Hue, .39);
                }
            }
            // Tablet niches follow the curving gallery.
            if (Books)
                for (int J = 0; J < 7; ++J)
                    for (int I = 0; I < 8; ++I)
                    {
                        double Y = S * (249. + 81. * I + 17. * (J % 2));
                        V Q(1210. - I * 69., Y, 41. + J * 79.);
                        const Finish Oak(Grain::Wood, 0x614133), Ebony(Grain::Wood, 0x291e2b);
                        Vista.Block(Q, {57., 39., 39.}, Ebony);
                        for (double K : {-1., 1.})
                        {
                            const V Ledge = Q + V(-62., 0., K * 37.);
                            const int Shelf = Vista.FirstVertex();
                            Vista.Block(Ledge, {14., 42., 4.}, Oak);
                            Vista.AlongTimber(Shelf, Right);
                            Vista.Block(Ledge + V(-14., 0., K * 2.), {1., 41., .89}, Brasswork);
                            const V Post = Q + V(-67., K * 37., 0.);
                            Vista.Block(Post, {9., 3.5, 35.}, Oak.Shade(1.4));
                            Vista.Block(Post + Front * 9., {1., 1.2, 32.}, Ebony);
                            for (int End : {-1, 1})
                                Vista.Block(Post + Up * (End * 30.), {10., 4.3, 2.}, Brasswork);
                        }
                        if ((J * 8 + I + Sub) % 7 != 0)
                        {
                            const int Index = (19 * I + 3 * J + S + 5 + Sub) % 11;
                            const Finish Vellum = Mix(Leather, Beacon, Pick(.07, .32));
                            if (Index < 6)
                            {
                                // Stitched spines, grouped and banded below the
                                // shoulder. A little air where one is missing.
                                constexpr uint32 Hide[] = {0x4c5976, 0x93624f, 0x694461, 0x43706e, 0x896856};
                                for (int K = -2; K <= 2; ++K)
                                {
                                    if (K == 2 && Index % 2)
                                        break;
                                    const double H = 43. + 7. * cos(4.7 * K + J) + 4. * sin(5.3 * I - K);
                                    const V Foot = Q + V(-62., K * 11.4, -32.);
                                    const Finish Cover = Mix(Finish(Grain::Leather, Hide[(Index + K + 2) % 5]), Vellum, .1);
                                    Vista.Block(Foot + Up * (H * .5), {6., 5.16, H * .5}, Cover);
                                    auto Spine = [&](double Angle, double Z, double Rise) {
                                        return Foot + V(-6. - (3. + Rise) * cos(Angle), (5.16 + Rise) * sin(Angle), Z);
                                    };
                                    auto Binding = [&](double Bottom, double Top, double Rise, Finish Dye) {
                                        Vista.Patch(7, 2, [&](int L, int Row) -> Mesh::PatchSample {
                                            const double Angle = (L - 3.) * UE_DOUBLE_PI / 6.;
                                            const V N(-5.16 * cos(Angle), 3. * sin(Angle), 0.);
                                            return {Spine(Angle, Row ? Top : Bottom, Rise), N.GetSafeNormal(), Dye};
                                        });
                                    };
                                    Binding(0., H, 0., Cover);
                                    for (double Band : {5., H - 11., H - 6.})
                                        Binding(Band, Band + 1.68, .48, Gilt);
                                    const V Label = Foot + V(-9., 0., H * .54);
                                    Vista.Block(Label, {.44, 3.32, 4.}, Cover.Shade(.42));
                                    Vista.Block(Label + Front * .59, {.32, 2., .85}, Gilt);
                                    Vista.Block(Foot + Up * H, {5., 4., .48}, Leather);
                                }
                            }
                            else
                            {
                                // A gilt seal closes the hanging tablet. The
                                // inscription stays quieter than the HUD.
                                const V Center = Q + V(-65., 0., -3.);
                                Vista.Block(Center, {5., 21., 28.}, Vellum.Shade(.81));
                                for (int End : {-1, 1})
                                {
                                    const V Rod = Center + Up * (End * 26.) + Front * 4.;
                                    Vista.Stem(Rod - Right * 24., Rod + Right * 24., 2.8, 2.8, Oak, 9, true);
                                    for (int Side : {-1, 1})
                                        Vista.Oval(Rod + Right * (Side * 24.), V(3.44), Brasswork, 6, true);
                                }
                                for (int K = 0; K < 4; ++K)
                                {
                                    const V Mark = Center + V(-6., -13., 17. - K * 6.);
                                    const V StrokeEnd = Mark + Right * Pick(10., 26.);
                                    Vista.Quad(Mark, Mark + Up * 1.6, StrokeEnd + Up * 1.6, StrokeEnd,
                                               Finish(Grain::Rawhide, 0x494258), Front);
                                }
                                const V Seal = Center + V(-7., 0., -14.);
                                Vista.Oval(Seal, {2., 6., 6.}, Finish(Grain::Rawhide, 0x962d38), 10, true);
                                Vista.Oval(Seal + Front * 2., {1., 3., 3.}, Gilt, 8, true);
                            }
                        }
                    }
            if (Throne || Books)
            {
                V B(254., S * 472., -4.);
                Ground.Stem(B, B + Up * 488., 37, 41, Stone, 20);
                Ground.Stem(B, B + Up * 13., 54., 52., Stone.Shade(.73), 24);
                Ground.Stem(B + Up * 13., B + Up * 19., 52., 43., Metal, 24);
                Ground.Stem(B + Up * 19., B + Up * 36., 42., 38., Stone, 24);
                Ground.Stem(B + Up * 127., B + Up * 143., 52, 48, Metal, 20);
                Ground.Stem(B + Up * 405., B + Up * 424., 53, 57, Metal, 20);
                const Finish Fabric = Finish(Throne ? 0x831f40 : 0x29496a)
                                          .Woven(Throne ? Grain::CutVelvet : Grain::MilledWool);
                if (Books || Sub == 2)
                {
                    auto Fold = [&](double T, double U) { return Court::Hanging(B, T, U, true); };
                    Drape(Fold, 42, 34, 97., 310., Fabric);
                    if (Books)
                    {
                        const Finish Binding = Finish(0xe2c890, .6, 0., .13).Woven(Grain::Braid);
                        for (double Edge : {.04, .09, .91, .96})
                            Stroke(Ground, [&](double U) { return Fold(Edge, U) + Front; }, Binding, .84, 28);
                        for (double Edge : {.94, .977})
                            Stroke(Ground, [&](double T) { return Fold(T, Edge) + Front; }, Binding, 1.12, 42);
                    }
                }
                else
                    Ground.Cloth([=](double X, double Y) { return Court::Hanging(B, X / 17., Y / 29.); },
                                 17, 29, Fabric);
                V Crest = B + V(-71., 0., 264.);
                for (int I : {-1, 1})
                    for (int J : {-1, 1})
                        Ground.Stem(Crest + Right * I * 26., Crest + Up * J * 49., 2., 2., Metal, 7);
                Ground.Oval(Crest, {4., 9., 17.}, Glass, 13, true);
                // A second narrow inlay frames the existing cut stone on the hanging banner.
                for (int Slope : {-1, 1})
                {
                    const V Corner = Crest + Right * (Slope * 31.);
                    for (int End : {-1, 1})
                        Ground.Stem(Corner, Crest + Up * (End * 59.), 1.4, 1.4, Gilt, 6);
                    Ground.Oval(Corner, {2., 4., 4.}, Gilt, 9, true);
                    Ground.Stem(B + Up * (Slope * 5. + 134.), B + Up * (Slope * 5. + 137.), 53., 54., Gilt, 20);
                }
                Light(Crest + Front * 11., 54., 101., Hue, .38);
            }
        }
        if (Throne)
        {
            Court Royal(*this, Stone);
            Royal.Standards();
            Royal.Arcade();
            Royal.Steps(true);
            if (Sub != 2)
                Royal.Throne();
        }
        else
        {
            for (int J = 0; J < 3; ++J)
            {
                const V B(837. + 428. * J, 0., -19.);
                const double W = Ruin ? 229. : 308. - J * 33.;
                CarvedPiers(B, W, Ruin ? 151. : 214., Stone, Metal);
                const CarvedArch Arch{Stone.Shade(J ? .75 : 1.52), Stone.Shade(.23), Forging::Oxide,
                                      Brasswork, Metal, Metal, Ruin};
                Arch.Build(Vista, B + Up * (Ruin ? 151. : 214.), W, J, Ruin && Sub == 1);
            }
            if (Hall)
                Court(*this, Stone).Steps(false);
        }
        if (Ruin && Sub == 3)
        {
            V Base(1132., 0., -16.);
            Vista.Block(Base + Up * 157., {41., 186., 184.}, Forging::Oxide);
            for (int S : {-1, 1})
            {
                const V Slab = Base + V(-47., S * 78., 175.);
                Vista.Block(Slab, {6., 74., 166.}, Finish(Grain::Wood, 0x653e42));
                for (int K = -2; K <= 2; ++K)
                {
                    const V Inset = Slab + V(-8., K * 27., 0.);
                    Vista.Block(Inset, {2., 12.1, 158.}, Finish(Grain::Wood, 0x57333b).Shade(1. + K * .093));
                    Vista.Block(Inset + Up * 137., {4., 6., 6.}, Metal, FRotator(0., 0., 45.));
                }
                for (int K : {-1, 1})
                {
                    const V A = Slab + V(-11., 71. * K, 0.);
                    Vista.Stem(A - Up * 167., A + Up * 167., 3., 3., Metal, 9);
                }
                for (int K : {-1, 0, 1})
                {
                    const V Band = Slab + V(-11., 0., K * 127.);
                    Vista.Block(Band, {3., 72., 9.}, Forging::BlueSteel);
                    for (int J : {-1, 1})
                        Vista.Oval(Band + V(-4., J * 55., 0.), {3., 4., 4.}, Metal, 8, true);
                }
                // Deep scoring on the barred double doors.
                for (int K = 0; K < 3; ++K)
                {
                    const V Scratch = Slab + V(-12., S * (16. + 12. * K), 78. - 3. * K);
                    Shoot(Vista, Scratch, Scratch + V(-1., -S * 32., -31.),
                          Scratch + V(0., -S * 27., -56.), 2.14, Finish(Grain::Wood, 0xaf8291));
                }
                Vista.Stem(Base + V(-71., -146. * S, 76.), Base + V(-71., 117. * S, 338.), 5., 5., Forging::Steel);
            }
            V Seal = Base + V(-85., 0., 222.);
            Vista.Stem(Seal - Front * 14., Seal - Front, 41., 39., Forging::Oxide, 21);
            for (int I = 0; I < 8; ++I)
            {
                const V Ray(0., cos(Circle * I / 8.), sin(Circle * I / 8.));
                Vista.Tri(Seal + (Ray ^ Front) * 4., Seal - (Ray ^ Front) * 4., Seal + Ray * (I % 2 ? 11. : 22.),
                          Beacon, Front);
            }
            Halo(Vista, Seal, 39., 6., Metal);
            Halo(Vista, Seal, 25., 1.5, Beacon);
            Halo(Vista, Seal + Front * 2., 47., 2.1, Gilt);
            for (int K = 0; K < 8; ++K)
            {
                const V Ray(0., cos(Circle * K / 8.), sin(Circle * K / 8.));
                Vista.Oval(Seal + Ray * 39. + Front * 4., {4., 4., 4.}, Gilt, 8, true);
            }
            Light(Seal + Front * 17., 88., 109., Hue, .34);
        }
        if (Throne && Sub == 2)
        {
            // The vacant council chamber precedes the royal causeway.
            Vista.Block({1362., 0., 61.}, {472., 321., 66.}, Stone);
            Vista.Block({1362., 0., 128.}, {477., 329., 6.}, Stone.Shade(1.23));
            V Table(1174., 0., 201.);
            Vista.Stem(Table - Up * 81., Table, 43., 57., Stone, 19);
            Vista.Stem(Table - Up * 15., Table - Up * 10., 196., 213., Metal, 64);
            Vista.Stem(Table - Up * 10., Table + Up * 6., 213., 213., Forging::BlueSteel, 64);
            Vista.Stem(Table + Up * 6., Table + Up * 10., 214., 214., Metal, 64);
            Vista.Stem(Table + Up * 10., Table + Up * 14., 214., 207., Stone.Shade(1.34), 64);
            for (int Stud = -7; Stud <= 7; ++Stud)
            {
                const V Axis = Front * cos(Stud * .19) + Right * sin(Stud * .19);
                const V P = Table + Axis * 213. - Up * 2.;
                Vista.Stem(P, P + Axis * 3., 3., 2., Metal, 8);
            }
            for (int I = -3; I <= 3; ++I)
            {
                V Out(cos(I * .482), sin(I * .482), 0.);
                V Chair = Table + Out * 241. - Up * 37.;
                Vista.Stem(Chair - Up * 46., Chair - Up * 9., 35., 27., Stone, 12);
                Vista.Block(Chair, {42., 38., 14.}, Stone);
                V Back = Chair + Out * 31.;
                const Finish Velvet = Finish(0x762344).Woven(Grain::CutVelvet);
                Vista.Oval(Chair + Up * 16., {43., 39., 10.}, Velvet, 20, true);
                Vista.Stem(Back, Back + Up * 153., 31., 39., Velvet, 28);
                Vista.Stem(Back + Up * 153., Back + Up * 160., 40., 41., Forging::BlueSteel, 28);
                Vista.Stem(Back + Up * 160., Back + Up * 166., 42., 39., Metal, 28);
                Vista.Oval(Back + Up * 166., {38., 38., 19.}, Velvet, 20, true);
                const V Boss = Back + V(-36., 0., 123.);
                Vista.Oval(Boss, {8., 15., 23.}, Metal, 16, true);
                Vista.Oval(Boss + Front * 5., {6., 11., 18.}, Glass, 16, true);
            }
        }
        if (Books)
        {
            const V C(967., 0., 378.);
            if (Weather)
                Weather->Flock.Kind = FlockKind::Pages;
            Disc(C, 31., Hue);
        }
        if (Hall || Ruin)
            for (int S : {-1, 1})
                for (int I = 0; I < 9; ++I)
                {
                    V A(Pick(113., 314.), S * Pick(352., 532.), -1.);
                    double H = Pick(27., 127.);
                    Forging::Turn(Ground, Up, {{-3., 14., .64, Stone}, {1., 14., .96, Stone},
                                               {3., 12., 1., Metal}, {5., 12., 1.15, Metal},
                                               {6., 10., .83, Forging::BlueSteel}, {11., 10., .96, Forging::BlueSteel},
                                               {12., 11., .91, Gilt}, {14., 11., 1.2, Gilt}, {15., 8., .79, Metal}}, A, 0., 22);
                    // A shallow pool and a wavy lip replace the straight metal cap.
                    // Each trail tapers into the cylinder instead of floating beside it.
                    const V Wick = A + Up * (H + 4.);
                    const double Levels[] = {12., H - 4., H, H + 1., H, H - 1.};
                    const double Radii[] = {8., 8.2, 8.68, 7.8, 6.35, 0.};
                    Ground.Patch(33, 6, [&](int K, int Row) -> Mesh::PatchSample {
                        const double Angle = Circle * K / 32.;
                        const V N(cos(Angle), sin(Angle), 0.);
                        const double Roll = (Row > 1 && Row < 5) ? 1.3 * sin(3. * Angle + I) + .6 * sin(7. * Angle) : 0.;
                        const double Tip = FMath::Clamp((Row - 2.) * .71, 0., 1.);
                        return {A + N * Radii[Row] + Up * (Levels[Row] + Roll),
                                (N * (1. - Tip) + Up * Tip).GetSafeNormal(), Wax.Shade(.91 + .085 * Row)};
                    });
                    for (int K = 0; K < 3; ++K)
                    {
                        const double Angle = .76 * (K - 1) + .24 * sin(I * 3.);
                        const V Cap = A + Up * H + V(-cos(Angle), sin(Angle), 0.) * 8.;
                        const V Drop = Cap - Up * FMath::Min(H - 16., 11. + 6. * cos(I + K * 5.1));
                        Ground.Stem(Cap, Drop, 1.76, 1.02, Wax.Shade(1.18), 10, true);
                        Ground.Oval(Drop, {1.36, 1.36, 2.}, Wax.Shade(1.16), 8, true);
                    }
                    Ground.Stem(Wick - Up * 6., Wick + Up * 2., 1.26, .72, Finish(0x47372e).Woven(Grain::Cord), 8, true);
                    const double Tall = 17. + 4. * cos(I * 3.46);
                    WickFire(Wick - Up * 1.6, Tall, 4.1, Beacon, I * 2.73, true);
                    Light(Wick + Front * 11. + Up * 6., 39., 57., Hue, .31);
                }
        Flurry(Hue, 86, 1.34);
    }
};
} // namespace

bool Build(Mesh &Ground, Mesh &Vista, Mesh &Dust, Mesh &Mist, int Zone, int Subzone, DriftCue *Weather)
{
    TGuardValue<bool> GroundCuts(Ground.FinishCuts, true), VistaCuts(Vista.FinishCuts, true);
    Realm Paint{{Ground, Vista, Dust, Mist, Zone, Subzone, FRandomStream(7919 * Zone + 47 * Subzone), false, Weather}};
    switch (Zone)
    {
    case 3:
    case 6:
        Paint.Pass(Zone == 6);
        break;
    case 5:
    case 12:
    case 13:
    case 14:
        Paint.Furnace();
        break;
    case 7:
    case 15:
    case 16:
    case 17:
        Paint.Prism();
        break;
    case 9:
    case 10:
        Paint.Air();
        break;
    case 4:
    case 21:
    case 22:
    case 23:
        Paint.Tombs();
        break;
    default:
        return Zone >= 31 ? Weaving(Paint) : Fracture(Paint);
    }
    return true;
}
void BuildAround(Mesh &Ground, Mesh &Vista, Mesh &Dust, Mesh &Mist, int Zone, int Subzone)
{
    Scene Paint{Ground, Vista, Dust, Mist, Zone, Subzone, FRandomStream(7919 * Zone + 47 * Subzone), true};
    Weaving(Paint);
}
} // namespace Meadow::Country

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

namespace
{
template <typename Effect>
TSet<Meadow::Grain> CheckRoadFinishes(FAutomationTestBase &Test, const FString &Name,
                                     const FProcMeshSection &Section, Effect AllowPaint)
{
    using namespace Meadow;
    const auto &Vertices = Section.ProcVertexBuffer;
    const auto &Indices = Section.ProcIndexBuffer;
    TSet<Grain> Found;
    int32 Bad = 0, Mixed = 0;
    for (const auto &P : Vertices)
    {
        const Grain Kind = Grain(P.Color.A);
        if (Kind == Grain::Painted)
        {
            Bad += !AllowPaint(P);
            continue;
        }
        Bad += Kind >= Grain::Count || P.UV1.Y >= 0. || P.Position.ContainsNaN() ||
               (Profile(Kind).Metal > .5f) != (P.UV0.Y > .5);
        Found.Add(Kind);
    }
    for (int32 I = 0; I + 2 < Indices.Num(); I += 3)
    {
        const uint8 Kind = Vertices[Indices[I]].Color.A;
        Mixed += Vertices[Indices[I + 1]].Color.A != Kind || Vertices[Indices[I + 2]].Color.A != Kind;
    }
    Test.TestEqual(Name + TEXT(" invalid physical finishes"), Bad, 0);
    Test.TestEqual(Name + TEXT(" triangles crossing finish IDs"), Mixed, 0);
    return Found;
}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestFractureSurfaces, "Quest.Environment.FractureSurfaces",
                                EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestFractureSurfaces::RunTest(const FString &Parameters)
{
    using namespace Meadow;
    auto *Part = NewObject<UProceduralMeshComponent>();
    // The same stream places the scenery and starts the particle layers.
    // Keep the weather from the original roads, including the two quiet horizons.
    struct Route
    {
        int32 Zone, Flakes, Seeds[5];
    };
    constexpr Route Routes[] = {
        {11, 114, {855637834, 1881683989, 679675692, -1768348701}},
        {18, 127, {-1918311751, -1552524520, 564998243, -1984846982, 1687746233}},
        {19, 187, {1568015696, 1121253519, 674491342, -1563943335, -219033012}},
        {20, 47, {1022198201, 1339981047, 1521258957, 613651498, 758219733}},
        {25, 112, {-388177630, -2000729151, -1736900243, -507202506, 483115809}},
        {26, 0, {-1375602714, 510693681, 490537052, 0, -212915863}},
        {27, 44, {-582251304, -1099527081, -1616802858, -1745832260, 1643612884}},
        {28, 39, {667407277, 1227845348, 1788283419, -1946245806, -1385807735}},
        {29, 0, {0, 0, 0, 0, 0}},
        {30, 74, {-1245327195, 1193710436, -1453165197, 1776818402, -79111263}},
    };
    for (const auto &[Zone, Flakes, Seeds] : Routes)
        for (int Sub = 1; Sub <= (Zone == 11 ? 4 : 5); ++Sub)
        {
            Mesh Ground(false), Vista(false), Dust(false), Mist(false);
            DriftCue Cue;
            const FString Place = FString::Printf(TEXT("Fracture %d.%d"), Zone, Sub);
            if (!TestTrue(Place, Country::Build(Ground, Vista, Dust, Mist, Zone, Sub, &Cue)))
                return false;
            TestEqual(Place + TEXT(" particle seed"), Cue.Seed, Seeds[Sub - 1]);
            TestEqual(Place + TEXT(" first layer"), Cue.FirstCount, Zone == 18 && Sub == 4 ? 331 : Flakes);
            TestEqual(Place + TEXT(" second layer"), Cue.SecondCount, Zone == 18 ? 66 : 0);
            const bool Bank = Zone == 11 || Zone == 30 || (Zone == 26 && Sub != 3 && Sub != 5);
            TestEqual(Place + TEXT(" floating fragments"), Cue.Crystals.Count,
                      Bank ? 56 : Zone == 27 && Sub == 4 ? 51 : 0);
            int32 Faces = 0;
            for (Mesh *Layer : {&Ground, &Vista})
            {
                const bool Far = Layer == &Vista;
                const FString Name = Place + (Far ? TEXT(" vista") : TEXT(" ground"));
                Layer->Apply(Part, nullptr);
                const auto *Section = Part->GetProcMeshSection(0);
                if (!TestNotNull(Name, Section) || !TestFalse(Name + TEXT(" empty"), Section->ProcVertexBuffer.IsEmpty()))
                    return false;
                Faces += Section->ProcIndexBuffer.Num() / 3;
                // The first patch is the sky. A 38-degree close-up looking
                // over the hero's shoulder can see past the usual stage edge.
                const double Depth = Section->ProcVertexBuffer[0].Position.X;
                double Left = 0., Right = 0.;
                const auto Found = CheckRoadFinishes(*this, Name, *Section, [&](const FProcMeshVertex &P) {
                    // The sky, cloudbank, stars, fire and light trails are independent of masonry.
                    if (!Far)
                        return false;
                    if (P.Position.X == Depth)
                    {
                        Left = FMath::Min(Left, P.Position.Y);
                        Right = FMath::Max(Right, P.Position.Y);
                    }
                    const bool Cloud = Zone == 18 && P.Position.X > 2200.;
                    const bool Rift = Zone == 11 && Sub == 3 && P.Position.X > 1830. && P.Position.X < 2095.;
                    const bool Wound = Zone == 30 && P.Position.X > 1330. && P.Position.X < 1420.;
                    return P.UV1.X >= .2 || Cloud || Rift || Wound;
                });
                if (!Far)
                {
                    const bool Paved = Zone == 26 || (Zone == 18 && Sub == 3) || (Zone == 25 && Sub == 3) ||
                                       (Zone == 28 && Sub == 4);
                    TestTrue(Name + TEXT(" track and rock"), Found.Contains(Paved ? Grain::Stone : Grain::Soil) &&
                             Found.Contains(Grain::Rock));
                    if (Zone == 11 || Zone == 25 || Zone == 26 || Zone == 28 || Zone == 30)
                        TestTrue(Name + TEXT(" cut crystal"), Found.Contains(Grain::Crystal));
                    if (Zone == 19 || Zone == 20)
                        TestTrue(Name + TEXT(" fossils"), Found.Contains(Grain::Bone));
                    if (Zone == 27)
                        TestTrue(Name + TEXT(" root"), Found.Contains(Grain::Bark));
                }
                else
                {
                    TestTrue(Name + TEXT(" sky covers both sides"), Left <= -1.5 * Depth && Right >= 1.5 * Depth);
                    const bool Gate = ((Zone == 19 || Zone == 20) && Sub == 4) || (Zone == 26 && Sub != 4);
                    if (Gate || Zone == 28 || Zone == 25)
                        TestTrue(Name + TEXT(" cut stone and fittings"), Found.Contains(Grain::Stone) &&
                                 Found.Contains(Grain::WornSteel));
                    if (Zone == 25 && Sub == 3)
                        TestTrue(Name + TEXT(" bridge"), Found.Contains(Grain::Wood) &&
                                 Found.Contains(Grain::Cord) && Found.Contains(Grain::Bronze));
                    if (Zone == 19 && Sub == 1)
                        TestTrue(Name + TEXT(" steps"), Found.Contains(Grain::Stone));
                    if (Zone == 18 || Zone == 27)
                        TestTrue(Name + TEXT(" bark"), Found.Contains(Grain::Bark));
                }
            }
            TestTrue(Place + TEXT(" scenery triangle budget"), Faces < 180000);
        }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestPrismSurfaces, "Quest.Environment.PrismSurfaces",
                                EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestPrismSurfaces::RunTest(const FString &Parameters)
{
    using namespace Meadow;
    auto *Part = NewObject<UProceduralMeshComponent>();
    const auto &Mirror = Country::Mineral(CrystalCut::Mirror);
    TestTrue(TEXT("Floating shards share the cut crystal finish"),
             Mirror.Body.Kind == Grain::Crystal && Mirror.Shine.Kind == Grain::Crystal);
    // Before cutting the treads. Weather continues from the scenery's random stream.
    constexpr int32 Seeds[] = {
        -1511900648, -544404537, 423091574, 1276655274,
        -1135790670, -521977559, 91835552, 705648663, 1319461774,
        929427207, -820196522, 1725147045, -24476684, -1774100413,
        -440767790, -1996594159, 742546768, -813279601, 1925861326,
    };
    int32 Site = 0;
    for (int Zone : {7, 15, 16, 17})
        for (int Sub = 1; Sub <= (Zone == 7 ? 4 : 5); ++Sub)
        {
            Mesh Ground(false), Vista(false), Dust(false), Mist(false);
            DriftCue Weather;
            const FString Place = FString::Printf(TEXT("Prism %d.%d"), Zone, Sub);
            if (!TestTrue(Place, Country::Build(Ground, Vista, Dust, Mist, Zone, Sub, &Weather)))
                return false;
            TestTrue(Place + TEXT(" glints"), Weather.Layer == DriftLayer::Flurry && Weather.FirstCount == 132);
            TestEqual(Place + TEXT(" floating shards"), Weather.Crystals.Count, Zone == 15 ? 30 : 0);
            TestEqual(Place + TEXT(" glint seed"), Weather.Seed, Seeds[Site++]);
            int32 Faces = 0;
            for (Mesh *Layer : {&Ground, &Vista})
            {
                const bool Far = Layer == &Vista;
                const FString Name = Place + (Far ? TEXT(" vista") : TEXT(" ground"));
                Layer->Apply(Part, nullptr);
                const auto *Section = Part->GetProcMeshSection(0);
                if (!TestNotNull(Name, Section))
                    return false;
                Faces += Section->ProcIndexBuffer.Num() / 3;
                const auto Found = CheckRoadFinishes(*this, Name, *Section, [&](const FProcMeshVertex &P) {
                    const bool Sky = P.Position.X == 4920.;
                    const bool Sun = Zone == 17 && P.Position.X > 2190. && P.UV1.X > 2.;
                    return Far && (Sky || Sun);
                });
                TestTrue(Name + TEXT(" crystal on rock"), Found.Contains(Grain::Rock) && Found.Contains(Grain::Crystal));
                if (!Far)
                    TestTrue(Name + TEXT(" track"), Found.Contains(Zone >= 16 ? Grain::Stone : Grain::Soil));
                else if (Zone == 16)
                    TestTrue(Name + TEXT(" stair masonry and fittings"), Found.Contains(Grain::Stone) &&
                             Found.Contains(Grain::Bronze) && Found.Contains(Grain::Iron));
                else if (Zone == 17)
                    TestTrue(Name + TEXT(" solar rings"), Found.Contains(Grain::Gold));
            }
            TestTrue(Place + TEXT(" triangle budget"), Faces < 95000);
        }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestFurnaceSurfaces, "Quest.Environment.FurnaceSurfaces",
                                EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestFurnaceSurfaces::RunTest(const FString &Parameters)
{
    using namespace Meadow;
    auto *Part = NewObject<UProceduralMeshComponent>();
    // Captured before fitting the masonry. The scenery shares its random stream with Niagara.
    constexpr int32 Seeds[] = {
        -1870453476, 1251859155, 79204490, -375753263,
        -442412785, -179769682, 82873421, -452840516, 391674523,
        598375468, -1712441021, 271709786, -2039106703, -54955896,
        -1788889824, -1187941413, -586993002, 13955409, 614903820,
    };
    int32 Site = 0;
    for (int Zone : {5, 12, 13, 14})
        for (int Sub = 1; Sub <= (Zone == 5 ? 4 : 5); ++Sub)
        {
            Mesh Ground(false), Vista(false), Dust(false), Mist(false);
            DriftCue Weather;
            const FString Place = FString::Printf(TEXT("Furnace %d.%d"), Zone, Sub);
            if (!TestTrue(Place, Country::Build(Ground, Vista, Dust, Mist, Zone, Sub, &Weather)))
                return false;
            TestTrue(Place + TEXT(" embers and ash"), Weather.Layer == DriftLayer::Flurry &&
                     Weather.FirstCount == 112 && Weather.SecondCount == 70);
            TestEqual(Place + TEXT(" ash seed"), Weather.Seed, Seeds[Site++]);
            int32 Faces = 0;
            for (Mesh *Layer : {&Ground, &Vista})
            {
                const bool Far = Layer == &Vista;
                const FString Name = Place + (Far ? TEXT(" vista") : TEXT(" ground"));
                Layer->Apply(Part, nullptr);
                const auto *Section = Part->GetProcMeshSection(0);
                if (!TestNotNull(Name, Section))
                    return false;
                Faces += Section->ProcIndexBuffer.Num() / 3;
                const auto Found = CheckRoadFinishes(*this, Name, *Section, [&](const FProcMeshVertex &P) {
                    // Sky, caldera plume and luminous effects are independent of the rock beneath them.
                    const bool Smoke = Zone == 5 && P.Position.X > 1600. && P.Position.Z > 180. && P.UV1.X >= .2;
                    return Far && (P.UV1.X >= .5 || Smoke);
                });
                TestTrue(Name + TEXT(" basalt"), Found.Contains(Grain::Rock));
                if (!Far)
                {
                    TestTrue(Name + TEXT(" paving or ash"), Found.Contains(Zone == 13 ? Grain::Stone : Grain::Soil));
                    if (Zone == 12 && Sub >= 4)
                        TestTrue(Name + TEXT(" bloodglass"), Found.Contains(Grain::Crystal));
                }
                else if (Zone == 12 || Zone == 13 || (Zone == 5 && Sub >= 3))
                {
                    TestTrue(Name + TEXT(" fitted metal"), Found.Contains(Grain::Iron) && Found.Contains(Grain::Bronze));
                    if (Zone == 12)
                        TestTrue(Name + TEXT(" bridge"), Found.Contains(Grain::Stone) && Found.Contains(Grain::Wood) &&
                                 Found.Contains(Grain::Cord));
                    if (Zone == 5 && Sub == 3)
                        TestTrue(Name + TEXT(" tower masonry"), Found.Contains(Grain::Brick));
                }
            }
            TestTrue(Place + TEXT(" triangle budget"), Faces < 115000);
        }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestSkySurfaces, "Quest.Environment.SkySurfaces",
                                EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestSkySurfaces::RunTest(const FString &Parameters)
{
    using namespace Meadow;
    auto *Part = NewObject<UProceduralMeshComponent>();
    for (int Zone : {9, 10})
        for (int Sub = 1; Sub <= 4; ++Sub)
        {
            Mesh Ground(false), Vista(false), Dust(false), Mist(false);
            DriftCue Weather;
            const FString Place = FString::Printf(TEXT("Sky %d.%d"), Zone, Sub);
            if (!TestTrue(Place, Country::Build(Ground, Vista, Dust, Mist, Zone, Sub, &Weather)))
                return false;
            TestTrue(Place + TEXT(" flurry"), Weather.Layer == DriftLayer::Flurry && Weather.FirstCount == 73);
            int32 Faces = 0;
            for (Mesh *Layer : {&Ground, &Vista})
            {
                const bool Far = Layer == &Vista;
                const FString Name = Place + (Far ? TEXT(" vista") : TEXT(" ground"));
                Layer->Apply(Part, nullptr);
                const auto *Section = Part->GetProcMeshSection(0);
                if (!TestNotNull(Name, Section))
                    return false;
                const auto &Vertices = Section->ProcVertexBuffer;
                const auto &Indices = Section->ProcIndexBuffer;
                Faces += Indices.Num() / 3;
                TSet<Grain> Found;
                int32 Bad = 0, Mixed = 0;
                bool Root = false, Tip = false;
                for (const auto &P : Vertices)
                {
                    const Grain Kind = Grain(P.Color.A);
                    if (Kind == Grain::Painted)
                    {
                        // Sky, sun and clouds precede the first island or tower.
                        const bool Sky = Far && Found.IsEmpty() && P.Position.X > 2200.;
                        const bool Arc = Far && P.UV1.X > 1. && (Zone == 10 || Sub == 3);
                        const V Ball(412., P.Position.Y < 0. ? -438. : 438., 318.);
                        const bool Discharge = !Far && Zone == 10 && P.UV1.X > 1. && V::Dist(P.Position, Ball) <= 28.1;
                        Bad += !(Sky || Arc || Discharge);
                        continue;
                    }
                    Bad += Kind >= Grain::Count || P.UV1.Y >= 0. || P.Position.ContainsNaN() ||
                           (Profile(Kind).Metal > .5f) != (P.UV0.Y > .5);
                    Found.Add(Kind);
                    if (Kind == (Far ? Grain::Leaf : Grain::Grass))
                    {
                        Root |= P.UV3.Y == -1.;
                        Tip |= P.UV3.Y < -1.5;
                    }
                }
                for (int32 I = 0; I + 2 < Indices.Num(); I += 3)
                {
                    const uint8 Kind = Vertices[Indices[I]].Color.A;
                    Mixed += Vertices[Indices[I + 1]].Color.A != Kind || Vertices[Indices[I + 2]].Color.A != Kind;
                }
                TestEqual(Name + TEXT(" invalid physical finishes"), Bad, 0);
                TestEqual(Name + TEXT(" triangles crossing finish IDs"), Mixed, 0);
                if (Zone == 9)
                {
                    TestTrue(Name + TEXT(" anchored foliage"), Root && Tip);
                    if (Far)
                        TestTrue(Name + TEXT(" island canopy"), Found.Contains(Grain::Bark) && Found.Contains(Grain::Needles));
                    else
                    {
                        TestTrue(Name + TEXT(" paved dock or earth"), Found.Contains(Sub == 1 ? Grain::Stone : Grain::Soil));
                        if (Sub <= 2)
                            TestTrue(Name + TEXT(" mooring posts and lines"), Found.Contains(Grain::Wood) &&
                                     Found.Contains(Grain::Cord) && Found.Contains(Grain::Bronze));
                    }
                }
                else
                {
                    TestTrue(Name + TEXT(" tower masonry and trim"), Found.Contains(Grain::Stone) && Found.Contains(Grain::Bronze));
                    if (!Far)
                        TestTrue(Name + TEXT(" crystal conductor bands"), Found.Contains(Grain::Crystal));
                }
                if (!Far && (Zone == 10 || Sub == 1))
                    TestTrue(Name + TEXT(" standard"), Found.Contains(Grain::Wood) && Found.Contains(Grain::Canvas) &&
                             Found.Contains(Grain::Braid));
            }
            TestTrue(Place + TEXT(" sky road triangle budget"), Faces < (Zone == 9 ? 215000 : 175000));
        }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestWinterSurfaces, "Quest.Environment.WinterSurfaces",
                                EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestWinterSurfaces::RunTest(const FString &Parameters)
{
    using namespace Meadow;
    auto *Part = NewObject<UProceduralMeshComponent>();
    for (int Zone : {3, 6})
        for (int Sub = 1; Sub <= (Zone == 3 ? 3 : 4); ++Sub)
        {
            Mesh Ground(false), Vista(false), Dust(false), Mist(false);
            const FString Place = FString::Printf(TEXT("Winter %d.%d"), Zone, Sub);
            DriftCue Weather;
            if (!TestTrue(Place, Country::Build(Ground, Vista, Dust, Mist, Zone, Sub, &Weather)))
                return false;
            TestTrue(Place + TEXT(" flurry"), Weather.Layer == DriftLayer::Flurry &&
                     Weather.FirstCount == (Zone == 6 ? 162 : 64) && !Weather.SecondCount);
            TestEqual(Place + TEXT(" no baked diamonds"), Dust.FirstVertex(), 0);
            for (Mesh *Layer : {&Ground, &Vista})
            {
                const bool Far = Layer == &Vista;
                const FString Name = Place + (Far ? TEXT(" vista") : TEXT(" ground"));
                Layer->Apply(Part, nullptr);
                const auto *Section = Part->GetProcMeshSection(0);
                if (!TestNotNull(Name, Section))
                    return false;
                const auto &Vertices = Section->ProcVertexBuffer;
                const auto &Indices = Section->ProcIndexBuffer;
                TSet<Grain> Found;
                int32 Wrong = 0, Mixed = 0;
                bool Summit = false, Flank = false, Root = false, Tip = false;
                for (const auto &P : Vertices)
                {
                    const Grain Kind = Grain(P.Color.A);
                    // The sky wash, sun and cloud banks precede the physical ranges.
                    if (Far && Kind == Grain::Painted && P.Position.X > 3300. && P.UV1.X > .35)
                        continue;
                    Wrong += Kind >= Grain::Count || P.UV1.Y >= 0. || P.Position.ContainsNaN() ||
                             (Profile(Kind).Metal > .5f) != (P.UV0.Y > .5);
                    Found.Add(Kind);
                    if (Far && P.Position.X > 3000.)
                    {
                        Summit |= Kind == Grain::Snow;
                        Flank |= Kind == Grain::Rock;
                    }
                    if (!Far && Kind == Grain::Grass)
                    {
                        Root |= P.UV3.Y == -1.;
                        Tip |= P.UV3.Y < -1.5;
                    }
                }
                for (int I = 0; I + 2 < Indices.Num(); I += 3)
                {
                    const uint8 Material = Vertices[Indices[I]].Color.A;
                    Mixed += Vertices[Indices[I + 1]].Color.A != Material || Vertices[Indices[I + 2]].Color.A != Material;
                }
                TestEqual(Name + TEXT(" wrong physical finishes"), Wrong, 0);
                TestEqual(Name + TEXT(" triangles crossing finish IDs"), Mixed, 0);
                if (!Far && Zone == 3 && Sub == 1)
                {
                    // The horizontal spoke meets a turned axle under the iron tyre.
                    const V Hub(271., 421., 59.);
                    int32 Spoke = 0, Axle = 0, WrongAxis = 0;
                    bool Start = false, End = false, Tyre = false;
                    for (const auto &P : Vertices)
                    {
                        const V Relative = P.Position - Hub;
                        // The bevel shares positions across the seam and the
                        // wood/steel boundary, but not texture coordinates.
                        if (Relative.Equals(V(-6., 57., 0.), .001))
                        {
                            if (P.Color.A == uint8(Grain::WornSteel))
                                Tyre |= V(P.UV2.X, P.UV2.Y, P.UV3.X).Equals(P.Position, .001);
                            else if (P.Color.A == uint8(Grain::Wood))
                            {
                                const double Turns = P.UV3.X / -P.UV1.Y;
                                Start |= FMath::IsNearlyZero(Turns, .001);
                                End |= Turns >= 1. && FMath::IsNearlyEqual(Turns, FMath::RoundToDouble(Turns), .001);
                            }
                        }
                        if (P.Color.A != uint8(Grain::Wood))
                            continue;
                        if (Relative.Equals(V(0., 12., 0.), .001) || Relative.Equals(V(0., 60., 0.), .001))
                        {
                            ++Spoke;
                            WrongAxis += !FMath::IsNearlyEqual(P.UV3.X, P.Position.Y, .001);
                        }
                        if (Relative.Equals(V(116., 0., 0.), .001))
                        {
                            ++Axle;
                            WrongAxis += !FMath::IsNearlyEqual(P.UV3.X, -P.Position.X, .001);
                        }
                    }
                    TestTrue(TEXT("Cart spoke and axle present"), Spoke && Axle);
                    TestTrue(TEXT("Hoop closes on a repeat under a separate steel tyre"), Start && End && Tyre);
                    TestEqual(TEXT("Cart vertices across the grain"), WrongAxis, 0);
                }
                if (Far)
                {
                    TestTrue(Name + TEXT(" snow over rock on the far ridge"), Summit && Flank);
                    TestTrue(Name + TEXT(" evergreen skyline"), Found.Contains(Grain::Needles));
                    if (Zone == 6 && (Sub == 2 || Sub == 4))
                        TestTrue(Name + TEXT(" ice cliffs"), Found.Contains(Grain::Ice));
                }
                else
                {
                    TestTrue(Name + TEXT(" fixed roots and moving blades"), Root && Tip);
                    const Grain Road = Zone == 6 && Sub == 3 ? Grain::Ice :
                                       Zone == 6 || Sub == 2 ? Grain::Snow : Grain::Soil;
                    TestTrue(Name + TEXT(" track"), Found.Contains(Road));
                    if (Zone == 3)
                        TestTrue(Name + TEXT(" pennant and hardware"), Found.Contains(Grain::Braid) &&
                                 Found.Contains(Grain::Canvas) && Found.Contains(Grain::Bronze));
                }
            }
        }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestFlurryStream, "Quest.Environment.FlurryStream",
                                EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestFlurryStream::RunTest(const FString &Parameters)
{
    using namespace Meadow;
    Mesh Ground(false), Vista(false), Dust(false), Mist(false);
    Country::Scene Set{Ground, Vista, Dust, Mist, 18, 4, FRandomStream(181)};
    Set.Pick(0., 1.);
    DriftCue Weather;
    Mesh RoadDust(false);
    Country::Scene Road{Ground, Vista, RoadDust, Mist, 18, 4, Set.Rng, false, &Weather};
    const int32 Seed = Set.Rng.GetCurrentSeed();
    for (auto *Scene : {&Set, &Road})
    {
        Scene->Flurry(0xcbb8ac, 331, .59);
        Scene->Flurry(0xff872c, 66, 1.54);
    }
    TestTrue(TEXT("Set keeps its own diamonds"), Dust.FirstVertex() > 0);
    TestEqual(TEXT("No duplicate road diamonds"), RoadDust.FirstVertex(), 0);
    TestEqual(TEXT("Start at first particle"), Weather.Seed, Seed);
    TestEqual(TEXT("All subsequent scenery draws agree"), Road.Rng.GetCurrentSeed(), Set.Rng.GetCurrentSeed());
    TestTrue(TEXT("Ash and embers keep separate finishes"), Weather.FirstCount == 331 && Weather.SecondCount == 66 &&
             Weather.First.A == .59f && Weather.Second.A == 1.54f && Weather.First.B > Weather.Second.B);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestTombSurfaces, "Quest.Environment.TombSurfaces",
                                EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestTombSurfaces::RunTest(const FString &Parameters)
{
    using namespace Meadow;
    auto *Part = NewObject<UProceduralMeshComponent>();
    // Isolate the statue from the rest of the court. Give the bowl a
    // different metal so it cannot stand in for the smaller fittings.
    for (bool Faceted : {true, false})
    {
        Mesh Ground(false), Vista(false), Dust(false), Mist(false);
        Vista.KeepFacets = Faceted;
        Country::Scene Set{Ground, Vista, Dust, Mist, Faceted ? 23 : 18, 3, FRandomStream(181)};
        const Finish Stone(Grain::Stone, 0x4a4357);
        Set.Vigil(V::ZeroVector, 1.5, Stone, Finish(Grain::Crystal, 0xe3597f), Forging::Gilt);
        Vista.Apply(Part, nullptr);
        const auto *Section = Part->GetProcMeshSection(0);
        if (!TestNotNull(TEXT("Vigil section"), Section))
            return false;
        FColor Trim = Country::Mix(Stone, Country::Brass, .48).Color.ToFColor(false);
        Trim.A = uint8(Grain::Bronze);
        int32 Fittings = 0, Carving = 0, Wrong = 0;
        for (uint32 Index : Section->ProcIndexBuffer)
        {
            const auto &P = Section->ProcVertexBuffer[Index];
            if (Grain(P.Color.A) == Grain::Stone)
            {
                ++Carving;
                Wrong += P.UV0.Y != 0. || P.UV1.Y != -Profile(Grain::Stone).RepeatCm;
            }
            else if (Grain(P.Color.A) == Grain::Bronze)
            {
                ++Fittings;
                Wrong += P.Color != Trim || P.UV0.Y < .9 || P.UV1.Y != -Profile(Grain::Bronze).RepeatCm;
            }
        }
        // Each side of a closed stem contributes two wall and two cap triangles.
        const int32 Sides = 2 * (Faceted ? 8 : 44) + (Faceted ? 16 : 44) + 4 * 6;
        TestEqual(TEXT("Vigil bronze corners"), Fittings, 3 * 4 * Sides);
        TestTrue(TEXT("Vigil retains carved stone"), Carving > 0);
        TestEqual(TEXT("Vigil finish, dye and response"), Wrong, 0);
    }
    // Test the actual section. A texture assignment alone cannot give a flat
    // quad a recessed centre, curved normals or an open span where it broke.
    const Finish Limestone(Grain::Stone, 0x77677a);
    const CarvedArch Arch{Limestone, Limestone.Shade(.2), Forging::Oxide, Forging::Brass,
                          Forging::Gilt, Forging::Gilt};
    for (bool Broken : {false, true})
    {
        Mesh Ring(false);
        Arch.Build(Ring, V::ZeroVector, 308., 0, Broken);
        Ring.Apply(Part, nullptr);
        const auto *Section = Part->GetProcMeshSection(0);
        if (!TestNotNull(TEXT("Arch section"), Section))
            return false;
        bool Raised = false, Inset = false, Curved = false, Crown = false;
        for (const auto &P : Section->ProcVertexBuffer)
        {
            Crown |= P.Position.Z > 260.;
            if (Grain(P.Color.A) != Grain::Stone)
                continue;
            const double Radius = FMath::Sqrt(FMath::Square(P.Position.Y) + FMath::Square(P.Position.Z));
            if (Radius > 280. && Radius < 338.)
            {
                Raised |= P.Position.X < -80.;
                Inset |= P.Position.X > -60. && P.Position.X < -45. && P.Normal.X < -.99;
            }
            if (Radius < 273.)
                Curved |= P.Normal.X < -.3 && P.Normal.X > -.9;
        }
        TestEqual(TEXT("Only an intact arch spans the opening"), Crown, !Broken);
        TestTrue(TEXT("Carved arch has relief and rounded moulding"), Raised && Inset && Curved);
    }

    for (int Zone : {4, 21, 22, 23})
        for (int Sub = 1; Sub <= (Zone == 4 ? 3 : 5); ++Sub)
        {
            Mesh Ground(false), Vista(false), Dust(false), Mist(false);
            const FString Place = FString::Printf(TEXT("Tombs %d.%d"), Zone, Sub);
            DriftCue Weather;
            if (!TestTrue(Place, Country::Build(Ground, Vista, Dust, Mist, Zone, Sub, &Weather)))
                return false;
            TestTrue(Place + TEXT(" sparks"), Weather.Layer == DriftLayer::Flurry && Weather.FirstCount == 86 &&
                     Weather.First.A == 1.34f && !Weather.SecondCount);
            TestEqual(Place + TEXT(" no baked particles"), Dust.FirstVertex(), 0);
            TestEqual(Place + TEXT(" pages"), Weather.Flock.Count(), Zone == 22 ? 15 : 0);
            Mesh Pages(false);
            if (Zone == 22)
                for (int Curl = 0; Curl < 5; ++Curl)
                    Country::ArchivePage(Pages, Curl);
            int32 Faces = 0;
            for (Mesh *Layer : {&Ground, &Vista, &Pages})
            {
                const bool Far = Layer == &Vista, Floating = Layer == &Pages;
                if (Floating && Zone != 22)
                    continue;
                const FString Name = Place + (Far ? TEXT(" vista") : Floating ? TEXT(" pages") : TEXT(" ground"));
                Layer->Apply(Part, nullptr);
                const auto *Section = Part->GetProcMeshSection(0);
                if (!TestNotNull(Name, Section))
                    return false;
                Faces += (Floating ? 3 : 1) * (Section->ProcIndexBuffer.Num() / 3);
                TSet<Grain> Found;
                int32 Wrong = 0;
                for (const auto &P : Section->ProcVertexBuffer)
                {
                    const Grain Role = Grain(P.Color.A);
                    if (Role == Grain::Painted)
                    {
                        // Only sky and the Archive's light lack a substrate.
                        const bool Sky = Far && P.Position.X == 4920.;
                        const bool Halo = Far && Zone == 22 && P.UV1.X > 2.7;
                        Wrong += !(Sky || Halo);
                        continue;
                    }
                    Found.Add(Role);
                    Wrong += Role >= Grain::Count || P.UV1.Y >= 0. ||
                             (Profile(Role).Metal > .5f) != (P.UV0.Y > .5);
                }
                TestEqual(Name + TEXT(" unassigned or invalid surfaces"), Wrong, 0);
                auto Require = [&](Grain Role) {
                    TestTrue(FString::Printf(TEXT("%s carries finish %d"), *Name, int32(Role)), Found.Contains(Role));
                };
                if (!Floating)
                    Require(Grain::Stone);
                if (Far)
                {
                    Require(Grain::Iron);
                    Require(Grain::Crystal);
                    if (Zone == 4 && Sub == 2)
                        Require(Grain::Water);
                    if (Zone == 4 && Sub == 3)
                        Require(Grain::Wood);
                    if (Zone == 22)
                    {
                        Require(Grain::Wood);
                        Require(Grain::Leather);
                    }
                    if (Zone == 23)
                    {
                        Require(Grain::CutVelvet);
                        Require(Grain::MilledWool);
                        Require(Grain::Braid);
                    }
                }
                if (Floating && Zone == 22)
                    Require(Grain::Rawhide);
            }
            TestTrue(FString::Printf(TEXT("%s has %d faces (limit 160000)"), *Place, Faces), Faces <= 160000);
        }
    return true;
}
#endif

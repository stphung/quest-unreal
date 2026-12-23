#include "QuestShore.h"
#include "QuestLandscapeBrush.h"

namespace Meadow::Country
{
namespace
{
// Generated spot names are independent of the current combat zone. The
// chart picks the landmark. Zone and subzone only vary the shoreline.
enum class Coast
{
    Lake,
    Pond,
    Creek,
    Coral,
    Rift,
    Bay,
    Cove,
    Falls
};
struct Fishery
{
    const TCHAR *Name;
    Coast Kind;
    uint32 Horizon, Zenith, Deep, Shallows, Crest, Stone, Ridge, Moss;
};
constexpr Fishery Charts[] = {
    {TEXT("Crystal Lake"), Coast::Lake, 0xffdaaa, 0x4776aa, 0x123669, 0x419aaf, 0x9cf0ff, 0x304161, 0x718caa, 0x73999a},
    {TEXT("Misty Pond"), Coast::Pond, 0xcadca5, 0x235566, 0x102f40, 0x42847a, 0xbee4a2, 0x233545, 0x638477, 0x688a42},
    {TEXT("Rushing Creek"), Coast::Creek, 0xffda8b, 0xad6461, 0x14374a, 0x36798b, 0xa7ece6, 0x4b3941, 0xb97a51, 0x8c873a},
    {TEXT("Coral Shallows"), Coast::Coral, 0xffe29b, 0x288aaa, 0x094c70, 0x47a89a, 0xcdfedc, 0x663849, 0x967665, 0xc69358},
    {TEXT("Abyssal Rift"), Coast::Rift, 0x764da3, 0x181030, 0x120f34, 0x2f3568, 0xbb86ff, 0x1b152d, 0x5c3466, 0x874d97},
    {TEXT("Moonlit Bay"), Coast::Bay, 0x8189c3, 0x142041, 0x0f1737, 0x2b497c, 0x96d3ff, 0x181936, 0x544874, 0x436276},
    {TEXT("Serpent Cove"), Coast::Cove, 0xffb255, 0x804361, 0x0a353d, 0x21857b, 0xffd38f, 0x26303b, 0x954b45, 0x548358},
    {TEXT("Whispering Falls"), Coast::Falls, 0xc5e4bb, 0x318597, 0x153b50, 0x429e97, 0xc3fdf2, 0x25384a, 0x657981, 0x669947},
};

const Fishery &FishingPlace(const FString &Destination)
{
    for (const Fishery &Site : Charts)
        if (Destination == Site.Name || (Site.Kind == Coast::Coral && Destination == TEXT("Storm Reef")))
            return Site;
    return Charts[0];
}

double ReflectionLane(Coast Kind)
{
    switch (Kind)
    {
    case Coast::Bay:
        return .127;
    case Coast::Cove:
        return .20;
    case Coast::Rift:
        return .24;
    default:
        return .151;
    }
}

struct Cascade
{
    V Lip;
    double Width, Drop;
    V At(double U, double T) const
    {
        const double Rill = sin(U * 25.) + .72 * cos(U * 19.);
        return Lip + V(5. * Rill - 57. * T, U * Width * (1 + .14 * T) + 5. * sin(T * 7. + U),
                       -Drop * T * T * (1. + .046 * sin(16. * U)));
    }
};

const Cascade Steps[] = {{{795, 509, 252}, 171, 165}, {{591, 479, 102}, 187, 143},
                         {{600, 610, 108}, 50, 150}, {{575, -634, 142}, 107, 178}};

void Spray(Mesh &Water, double Time)
{
    for (const Cascade &Fall : Steps)
    {
        for (int I = 0; I < 29; ++I)
        {
            const double Phase = I * .133 + Time * (1.01 + .15 * cos(I * 7.)) * (159. / Fall.Drop);
            const double T = .11 + .83 * (Phase - floor(Phase));
            const double U = .46 * sin(I * 3.51);
            const V A = Fall.At(U, T) + Front * 5., B = Fall.At(U, T + .14) + Front * 5.;
            V Mid = (A + B) * .5;
            V Gauge = Right * (2.43 * sin(UE_DOUBLE_PI * (Phase - floor(Phase))));
            Water.Quad(A, Mid + Gauge, B, Mid - Gauge, Finish(0xbdfdfa, .79, 0., .54), Front);
        }
        const V Basin = Fall.Lip - V(75, 0, Fall.Drop - 8.);
        for (int I = 0; I < 33; ++I)
        {
            const double Phase = Time * (1.28 + .34 * sin(I)) + .159 * I;
            const double T = Phase - floor(Phase);
            const V A = Basin + V(-41. * T, (.62 + .12 * T) * Fall.Width * sin(I * 1.49),
                                 T * (153. + 79. * sin(4. * I)) * (1. - T));
            const double R = (3.8 + 1.8 * cos(I)) * sin(T * UE_DOUBLE_PI);
            Water.Quad(A - Up * R, A - Right * R, A + Up * R, A + Right * R, Finish(0x9adcd6, .86, 0., .44), Front);
        }
    }
}

void Sailing(Mesh &Water, double Time)
{
    const Finish Canvas(0x793c60, .86, 0, .29), Hull(0x261b35);
    const double Lift = 3.1 * sin(2.46 * Time) + 1.1 * sin(3.45 * Time);
    const V Base(938, 558 + 5.1 * sin(1.5 * Time), -31. + Lift);
    const double Roll = .029 * sin(Time * 2.46 - 1.);
    auto Frame = [&](double X, double Y, double Z) {
        return Base + V(X, Y - Roll * Z, Z + Roll * Y) * .83;
    };
    Water.Loft({{Frame(0, 0, -14), 18, 88}, {Frame(0, -7, 17), 26, 133}, {Frame(0, -5, 34), 31, 152}},
               Hull, 10);
    Water.Stem(Frame(-34, -174, 36), Frame(-34, 181, 36), 3., 3., Brass, 7);
    Water.Stem(Frame(0, -146, 27), Frame(0, -226, 77), 5., 2., Hull, 7);
    for (int S : {-1, 1})
    {
        const double D = S * 62., H = S > 0 ? 167. : 222.;
        const V Peak = Frame(0, D, 30 + H);
        Water.Stem(Frame(0, D, 30), Peak, 5., 2.8, Hull, 7);
        Water.Stem(Frame(0, D - 57, 30 + H * .8), Frame(0, D + 62, 30 + H * .9), 3., 2., Hull, 7);
        auto Sail = [&](double U, double T) {
            double Gust = 8. * sin(Time * 2.75 - T * .2 + S) + 5. * cos(1.7 * Time + U * .43);
            const double Fill = sin(T * UE_DOUBLE_PI / 19.);
            return Frame(-14. - (26. + Gust) * Fill, D + (U - 5.) * (11. - T * .18) - (31. + Gust) * Fill,
                         30 + H * (.8 + U * .01 - T * .035) + .36 * Gust * T / 18.);
        };
        Water.Cloth(Sail, 10, 18, S > 0 ? Canvas : Finish(0xb7857d, .89, 0, .26));
        Water.Stem(Peak, Frame(5, S * 174, 34), 1.42, 1.42, Brass, 6);
        Water.Tri(Peak, Peak - Up * 17, Peak - V(0, 51, 12 + 6.6 * sin(Time * 4. - S)), 0xed7547, Front);
        // A diamond in the centre of each sail billows with the canvas.
        auto Patch = [&](double U, double T) { return Sail(U, T) + Front * 2.6; };
        for (int I = 4; I < 12; ++I)
        {
            double A = 2.7 - .65 * FMath::Abs(I - 8), B = 2.7 - .65 * FMath::Abs(I - 7);
            Water.Quad(Patch(5 - A, I), Patch(5 + A, I), Patch(5 + B, I + 1), Patch(5 - B, I + 1),
                       Finish(0xf4b766, .95, 0, .42), Front);
        }
    }
    for (int I = -4; I <= 4; ++I)
        Water.Oval(Frame(-38, 24 * I, 22), V(3.4, 3.9, 3.9), Flame, 6, true);
    for (int I = 0; I < 24; ++I)
    {
        const double Wave = Time * .47 + I / 10.;
        const double T = Wave - floor(Wave);
        const double Shine = sin(T * UE_DOUBLE_PI);
        V A(Base.X - 27 - T * 83, Base.Y + sin(I * 1.61) * 118, -27.1);
        V L = Right * (Shine * (32 + 11 * sin(I)));
        Water.Quad(A - L, A + Front * 5., A + L, A - Front * 4.,
                   Mix(0x375584, 0xa6e4ee, Shine * .66), Up);
    }
}

Finish PierWood(const Fishery &Site)
{
    return Finish(Site.Kind == Coast::Bay || Site.Kind == Coast::Rift ? 0x69443e : 0x905638);
}

void Mooring(Mesh &Ground, V Post)
{
    const Finish End(0xb97a45), Rope(0xa98755);
    Ground.Stem(Post, Post + Up * 87, 19, 16, Bark, 17);
    for (int K = 0; K < 3; ++K)
        Ground.Stem(Post + Up * (55 + K * 6), Post + Up * (60 + K * 6), 18, 18, Rope, 15);
    Ground.Stem(Post + Up * 87, Post + Up * 89, 15, 15, End, 18);
    Ground.Stem(Post + Up * 89, Post + Up * 89.7, 10, 10, Bark, 15);
    Ground.Stem(Post + Up * 89.7, Post + Up * 90, 8, 8, End, 13);
}

void PierLantern(Mesh &Ground, Mesh &Mist, Finish Timber)
{
    const Finish Rope(0xa98755), Iron(0x293044, .59, .23);
    // Crooked lantern and iron hook on the far side of the walkway.
    const V Base(108, -457, 35), Cap = Base + V(-8, 14, 205);
    Ground.Stem(Base, Cap, 10, 6, Timber.Shade(.78), 13);
    Ground.Stem(Cap - Up * 68, Cap + Right * 58 - Up * 11, 6., 5., Timber);
    Ground.Stem(Cap - Right * 24, Cap + Right * 88 - Up * 10, 8., 7., Timber);
    for (int I = 0; I < 4; ++I)
        Ground.Stem(Cap - Up * (16 + I * 5), Cap - Up * (12 + I * 5), 9, 9, Rope, 12);
    const V P = Cap + V(0, 74, -78);
    Ground.Stem(P + Up * 16, P + Up * 68, 2.1, 2.1, Iron, 8);
    const Finish Amber(0xffb342, .8, 0, 2.83);
    Ground.Stem(P - Up * 23, P + Up * 17, 12, 17, Amber, 8);
    Ground.Stem(P + Up * 16, P + Up * 34, 23, 5, Iron, 8);
    Ground.Stem(P + Up * 13, P + Up * 17, 19, 21, Brass, 8);
    Ground.Stem(P - Up * 28, P - Up * 22, 12, 17, Brass, 8);
    for (int I = 0; I < 4; ++I)
    {
        const V D(cos(.42 + I * Circle / 4), sin(.42 + I * Circle / 4), 0);
        Ground.Stem(P + D * 13 - Up * 24, P + D * 18 + Up * 17, 1.9, 2.1, Iron, 6);
    }
    Mist.Glow(P + Front * 24, Right * 73, Up * 94, Finish(0xff972b, 1., 0., .62));
}

struct Landing : Scene
{
    const Fishery &Site;
    bool Is(Coast Kind) const { return Site.Kind == Kind; }

    // The reel draws its own concentric rings at (-45, 162..205). Leave
    // that patch dark. Colour and fragment the sun path on the far side.
    void Surface()
    {
        const bool Rapids = Is(Coast::Creek) || Is(Coast::Falls);
        const bool Moon = Is(Coast::Bay);
        const double Lane = ReflectionLane(Site.Kind);
        const Finish Deep(Site.Deep, .59, 0, .16), Clear(Site.Shallows, .53, 0, .23);
        const Finish Foam(Site.Crest, .66, 0, Moon ? .97 : .62);
        auto Paint = [&](V P) {
            const double Vein = .09 * sin(.016 * P.Y + .035 * P.X) + .08 * sin(.054 * P.X - .008 * P.Y);
            const double Channel = P.Y - Lane * (1550. + P.X);
            const double Width = 156. + .088 * P.X;
            const double Reflection = FMath::SmoothStep(0., Width, Width - FMath::Abs(Channel));
            const double Rim = FMath::SmoothStep(260., 640., FMath::Abs(P.Y) - .26 * P.X);
            const double Shoal = Is(Coast::Coral) ? .17 : Is(Coast::Pond) ? .12 : .0;
            const double Ripple = Is(Coast::Rift) ? -.51 * Reflection : .25 * Reflection;
            const double CastShadow = Is(Coast::Coral) || Is(Coast::Pond)
                                          ? .28 * (1. - FMath::SmoothStep(.0, .13, FMath::Abs(P.Y / (1550. + P.X) - .087)))
                                          : .0;
            return Mix(Deep, Clear, .23 + Vein + Ripple - .36 * Rim + Shoal - CastShadow + .00014 * P.X);
        };
        for (int I = -10; I < 45; ++I)
            for (int J = -20; J < 20; ++J)
            {
                V P(I * 62, J * 86, -30);
                Ground.Turf(P, P + Right * 86, P + V(62, 86, 0), P + V(62, 0, 0), Paint);
            }
        // Overlapping wedges follow the current. Ripples vary in length
        // and turn, with fewer hard highlights close to the float.
        for (int I = 0; I < 1490; ++I)
        {
            const double X = Pick(-340., 2150.);
            const double Reach = 1550. + X;
            const bool Silver = I % 5 == 0;
            const double Center = Reach * Lane;
            const double Y = Silver ? Center + Pick(-.045, .045) * Reach : Pick(-.39, .39) * Reach;
            if (X < 150. && Y < 284. && Y > 61.)
                continue;
            const double Sweep = Is(Coast::Creek) ? -.77 + .39 * sin(.031 * Y + .011 * X) : .05 * sin(.078 * X);
            const double Size = Pick(9., Rapids ? 81. : 52.);
            const V Long = V(Sweep, 1, 0) * Size;
            const V Across = V(1, -Sweep, 0) * Pick(1.2, 8.3);
            const V P(X, Y, Pick(-29.8, -28.6));
            const double Bright = Silver ? Pick(.21, Moon ? .99 : .66) : Pick(.018, Rapids ? .35 : .15);
            const Finish Tint = I % 7 ? Mix(Paint(P), Foam, Bright) : Deep;
            Ground.Quad(P - Long, P + Across, P + Long, P - Across * .66 + Up * .19, Tint, Up);
            if (Silver && I % 3 == 0)
                Ground.Tri(P + Long * .38, P - Across * 1.7, P - Long * 1.1, Foam.Shade(.74), Up);
        }
    }

    void Eddy(V P, double R, Finish Dye, int Count = 2)
    {
        P.Z = -28.2;
        for (int L = 0; L < Count; ++L)
        {
            const double W = R * (1. + L * .19);
            const double Start = Pick(.0, Circle);
            const double Gauge = W * (.021 - L * .003);
            for (int I = 0; I < 30; ++I)
            {
                if (I % 9 == 1 || I % 13 == 5)
                    continue;
                const double A = Start + I * Circle / 30., B = A + Circle / 30.;
                const V U(cos(A), 1.25 * sin(A), 0), V2(cos(B), 1.25 * sin(B), 0);
                Ground.Quad(P + U * (W - Gauge), P + U * (W + Gauge), P + V2 * (W + Gauge),
                            P + V2 * (W - Gauge), Dye.Shade(1. - L * .19), Up);
            }
        }
    }

    // One familiar pier in all eight places. The deck is fixed to Rowan's
    // steps; the boards have separate ends, cut edges, bolts and grain.
    void Pier()
    {
        const Finish Timber = PierWood(Site);
        const Finish End(0xb97a45), Rope(0xa98755), Iron(0x293044, .59, .23);
        Ground.Block(V(0, -47, -22), V(145, 18, 12), Timber.Shade(.52));
        for (int I = -3; I <= 3; ++I)
        {
            const double Tip = Pick(-10, 6);
            const V P(I * 41, Tip, -3);
            Finish Board = Timber.Shade(Pick(.77, 1.13));
            Ground.Block(P - Right * 362 - Up * 9, V(20., 362., 9.), Board);
            V Edge = P - V(20, 0, -.23);
            Ground.Quad(Edge, Edge - V(0, 479, 0), Edge - V(0, 460, 0) + V(1, 0, .42), Edge + V(3, 0, .42),
                        Board.Shade(1.44), Up);
            for (int J = 0; J < 16; ++J)
            {
                V A = P + V(Pick(-18, 18), Pick(-529, -99), .32);
                Ground.Tri(A, A + V(1.45, 22, .05), A + Right * Pick(43, 98),
                           J % 3 ? Board.Shade(.52) : End, Up);
            }
            for (int J : {38, 455})
                Ground.Oval(P - Right * J, V(3.2, 3.2, 2.1), Iron, 8, true);
        }
        for (int S : {-1, 1})
            for (int J : {-1, 1})
            {
                V Post(S * 111, -249 + J * 215, -46);
                // The outer plank on the near side is the angler's working
                // space. Keep the short pile below it, clear of the pail.
                if (S == -1 && J == 1)
                    Ground.Stem(Post, Post + Up * 23, 19, 18, Bark, 17);
                else
                    Mooring(Ground, Post);
                Eddy(Post, 28, Finish(Site.Shallows, .7, 0, .4));
            }
        // The tip overhangs the water. Both rests and the diagonal brace
        // are visible in silhouette when the fisher lets go of the grip.
        const V Angle = DockAngle.GetUpVector();
        const V Fork = RodSocket + Angle * 54;
        const V Seat = RodSocket + Angle * 16;
        const V Heel(Fork.X, Fork.Y, -4.);
        Ground.Stem(Heel, Fork - Up * 5, 7.1, 5.1, Bark, 13);
        Ground.Stem(Heel, Heel + Up * 9., 9., 8., Iron, 13);
        Ground.Stem(Fork - Up * 43, Seat - Up * 6, 4.6, 3.7, Timber.Shade(1.27), 12);
        Ground.Stem(Fork - Up * 9, Seat - Up * 12, 4.3, 3.7, Iron, 12);
        for (int I : {0, 1, 2})
            Ground.Stem(Fork - Up * (51 + I * 4), Fork - Up * (48 + I * 4), 7.2, 7.2, Rope, 12);
        for (const V &Rest : {Seat, Fork})
        {
            Ground.Stem(Rest - Up * 16, Rest - Up * 6, 5.5, 6.5, Brass, 13);
            Ground.Stem(Rest - Up * 12, Rest - Up * 9, 6.5, 6.5, Iron, 13);
            for (int S : {-1, 1})
            {
                const V Jaw = Rest + Front * (S * 6.);
                Ground.Stem(Rest - Up * 9, Jaw - Up * 2, 3.8, 2.7, Iron, 12);
                Ground.Stem(Jaw - Up * 2, Jaw + Up * 7, 2.7, 2.1, Brass, 12);
            }
        }
        PierLantern(Ground, Mist, Timber);
    }

    void Shelf(V P, double W, double H, Finish Cover)
    {
        const double S = P.Y > 0 ? 1. : -1.;
        const Finish Rock(Site.Stone);
        Vista.Loft({{P - Up * 36, .61 * W, 1.1 * W},
                    {P + Up * (.28 * H), .53 * W, W},
                    {P + Up * (.75 * H) + Right * (W * .086 * S), .45 * W, .79 * W},
                    {P + Up * H, .44 * W, .82 * W}}, Rock, 12, false, .097);
        Vista.Loft({{P + Up * (.85 * H), .46 * W, .81 * W},
                    {P + Up * (.97 * H), .47 * W, .85 * W},
                    {P + Up * (H + 7.), .43 * W, .80 * W}}, Cover, 12, false, .084);
        for (int I = 0; I < 7; ++I)
        {
            double A = I * Circle / 13. + 1.74;
            V B = P + V(cos(A) * W * .48, sin(A) * W * .91, 4.);
            Stone(Vista, B, Pick(18., 45.), Mix(Rock, Cover, Pick(.06, .24)), Pick(.83, 1.45));
        }
        // Broken layers around the lip keep the banks from reading as
        // cylinders. Leave the walkable rim open where the bridge meets it.
        for (int I = 0; I < 17; ++I)
        {
            const double A = 1.78 + .176 * I;
            const V Lip = P + V(W * .445 * cos(A), W * .805 * sin(A), .92 * H);
            V Point = Lip - V(5, 0, Pick(.06, .21) * H);
            Vista.Oval(Point, V(W * .092, W * .17, Pick(.18, .34) * H),
                       Mix(Rock, Site.Ridge, Pick(.1, .42)), 11, true, Pick(-.16, .21));
            Stone(Vista, Lip, W * Pick(.068, .112), Cover.Shade(Pick(.67, 1.18)), .86);
            if (Is(Coast::Creek) || Is(Coast::Falls) || Is(Coast::Cove))
                for (int J = 0; J < 5; ++J)
                {
                    V Stem = Lip + V(-W * .058, Pick(-8, 8), 3.);
                    V End = Stem + V(-W * .086, Pick(-19, 12), Pick(-66, -18));
                    Shoot(Vista, Stem, (Stem + End) * .5 + Front * 13., End, Pick(2.2, 6.), Cover);
                }
        }
        Eddy(P, W * .91, Finish(Site.Shallows, .7, 0, .23));
    }

    // Tall bent spruce silhouettes. Each shelf of boughs has an illuminated
    // upper edge, a cut lower edge and an irregularly spaced fringe.
    void Spruce(V Foot, double H, Finish Needles, bool Frost = false)
    {
        const double Lean = H * Pick(-.14, .14);
        Vista.Stem(Foot, Foot + V(0, Lean, H), H * .039, 1, Bark, 8);
        for (int I = 0; I < 7; ++I)
        {
            const double T = I / 7.;
            V P = Foot + V(-6, Lean * T, H * (.14 + T * .82));
            V Tip = P + V(-2, Lean * .22, H * .255);
            const double R = H * (.23 - .16 * T);
            for (int J = 0; J < 9; ++J)
            {
                const double U = Circle * J / 9. + I * 1.7;
                const V Out(cos(U), sin(U), 0), Side = Up ^ Out;
                const V Lip = P + (Out - Up * .32) * R * Pick(.85, 1.25);
                const V L = P + (Out * .66 - Side * .48) * R, B = P + (Out * .66 + Side * .48) * R;
                Finish Dye = Needles.Shade(.71 + T * .5);
                Vista.Tri(L, Lip, Tip, Dye, Out);
                Vista.Tri(B, Lip, Tip, Dye.Shade(.64), Out);
                Vista.Tri(L, Lip, B, Dye.Shade(.36), -Up);
                if (Frost && J % 3)
                    Vista.Tri(L + Up * 3., Lip + Up * 1.6, Tip + Out * 2.,
                              Finish(0xb0d5e0, .86, 0, .17).Shade(.7 + .35 * T), Out + Up);
            }
        }
    }

    // Fan-shaped clusters, with the inner leaves folded towards the light.
    void Reed(V P, double H, Finish Dye, bool Rush = false)
    {
        for (int J = -4; J <= 4; ++J)
        {
            const double Angle = .17 * J;
            const double L = H * Pick(.73, 1.14);
            const double W = L * Pick(.038, .073);
            V Tip = P + V(Pick(-.13, .12), 1.3 * sin(Angle), cos(Angle) - FMath::Abs(Angle) * .55) * L;
            V Mid = FMath::Lerp(P, Tip, .6) + Up * (.17 * L);
            V Edge = Right * W;
            Finish Green = Dye.Shade(Pick(.77, 1.19));
            for (int S : {-1, 1})
            {
                V Fold = Mid + Edge * S - Front * 4.;
                Ground.Tri(P, Mid, Fold, Green.Shade(S > 0 ? .48 : .84), Front);
                Ground.Tri(Tip, Mid, Fold, Green.Shade(S > 0 ? .81 : 1.35), Front);
            }
            if (Rush && J % 3 == 0)
            {
                V Top = P + V(-4, L * sin(Angle), L * 1.3);
                Ground.Stem(P, Top, 1.7, 1.3, Green, 6);
                Ground.Oval(Top, V(3.8, 3.8, L * .13), 0xc58031, 10, true, -Angle);
            }
        }
    }

    void Lily(V P, double R, bool Bloom)
    {
        double Start = Pick(.12, .7);
        Finish Pad = Mix(0x225044, 0x83a34c, Pick(.16, .81));
        for (int I = 0; I < 20; ++I)
        {
            const double A = Start + .29 * I, B = A + .29;
            V L = P + V(cos(A), sin(A), .044) * R, End = P + V(cos(B), sin(B), .044) * R;
            Ground.Tri(P, L, End, Pad.Shade(I % 2 == 0 ? .89 : 1.), Up);
            Ground.Tri(P + Up * .2, L, L + V(-sin(A), cos(A), 0.) * R * .055, Pad.Shade(1.33), Up);
        }
        if (!Bloom)
            return;
        P += Up * 2.;
        for (int I = 0; I < 9; ++I)
        {
            double A = I * Circle / 9.;
            V Out(cos(A), sin(A), 0);
            V Base = P + Out * R * .11;
            Ground.HornCurve(Base, Base + (Out - Up * .12) * R * .27,
                             Base + (Up * (I % 2 ? .46 : .31) + Out * .33) * R,
                             R * .095, Finish(I % 2 ? 0xffbd98 : 0xee7790, .75, 0, .32));
        }
        Ground.Oval(P + Up * R * .21, V(1., 1., .68) * R * .16, Flame, 10, true);
    }

    void Lake()
    {
        Ridge(2510, 141, 180, 0x4f678f, 0x86a4bb, 94.);
        Ridge(1670, 60, 108, 0x253758, 0x50749a, 132.);
        Light({1470, -188, 41}, 1340, 190, 0x84b8e8, .27);
        const Finish Ice(0xc9d7ee, .89, 0, .18);
        for (int S : {-1, 1})
        {
            const V P(797, S * 619, -48);
            Shelf(P, 286, 77, Ice);
            for (int I = 0; I < 5; ++I)
                Spruce(P + V(32, Pick(-168., 168.), 66), Pick(97., S < 0 ? 235. : 166.), 0x275268, true);
        }
        // The broken quartz seam has a long central blade and shorter
        // splayed teeth, echoed at half scale on the opposite bank.
        for (int S : {-1, 1})
        {
            V Root(S > 0 ? 445 : 193, S * 432, -43);
            Stone(Ground, Root, 96, Site.Stone, .82);
            for (int I = -3; I <= 3; ++I)
            {
                const double F = (S > 0 ? 1. : .44) * (1. - FMath::Abs(I) * .19);
                V A = Root + V(Pick(-49, 19), I * 35, 9);
                V B = A + V(6, 27 * I + 15 + Pick(-16, 16), 343 * F * Pick(.61, 1.));
                Crystal(Ground, A, B, Pick(25, 46), I % 2 ? 0x2874a0 : 0x435bb3, Finish(0xa1fafa, .52, .08, .89));
            }
            for (int I = -4; I <= 4; ++I)
            {
                const V P = Root + V(Pick(-84., -58.), 31 * I, 14);
                Stone(Ground, P, Pick(19, 38), I % 2 ? Ice : Finish(Site.Stone));
                Crystal(Ground, P - Up * 13, P + V(-18, Pick(-45, 21), Pick(31, 84)),
                        Pick(12, 20), 0x416c9d, Finish(0xa5eff9, .56, .12, .78));
            }
            Eddy(Root, 127, Finish(0x65bdcc, .54, 0, .22));
            Light(Root + Front * 64 + Up * 92., 113, 154, 0x51d4ff, .28);
        }
    }

    void Willow(V Base, double H, double Lean)
    {
        const V Crown = Base + V(0, Lean, H);
        const Finish Wood(0x413541), Shade(0x173d45), Mint(0x82a950);
        Vista.Loft({{Base, 68, 69}, {Base + Up * H * .27, 34, 46},
                    {Base + V(0, Lean * .48, H * .61), 31, 40}, {Crown, 21, 27}}, Wood, 14, false, .12);
        for (int I = 0; I < 7; ++I)
        {
            const double Out = (I - 3) * 59.;
            const V End = Crown + V(Pick(-54, 76), Out, Pick(-33, 51) - FMath::Abs(Out) * .36);
            V Start = Base + V(0, Lean * .35, H * .54);
            Vista.HornCurve(Start, End + V(7, -.34 * Out, 17), End, 20, Wood);
            for (int J = 0; J < 4; ++J)
            {
                V P = End + V(38 - J * 25, Pick(-49, 49), J * 12);
                Vista.Oval(P, V(82, 99, 63 - J * 8), Mix(Shade, Mint, J * .12), 16, true, .13 * I);
            }
            for (int J = 0; J < 12; ++J)
            {
                const double L = H * Pick(.18, .71);
                const V P = End + V(-56, Pick(-71, 71), -6);
                auto Point = [&](double T) { return P + V(-16 * T, T * 15. + sin(7 * T) * 4, -L * T); };
                Finish Leaf = Mix(Shade, Mint, Pick(.19, .8));
                Stroke(Vista, Point, Leaf, Pick(1.8, 5.1), 10, true);
                for (int K = 1; K < 6; ++K)
                {
                    V A = Point(K * .16);
                    Shoot(Vista, A, A + V(-4, 10, -4), A + V(-3, 6, -17), 3.4, Leaf.Shade(1.19));
                }
            }
        }
    }

    void Pond()
    {
        Ridge(2330, 162, 123, 0x254b52, 0x548777);
        for (int I = -13; I <= 13; ++I)
        {
            V P(Pick(996, 1441), I * 84., -38);
            V B = P + V(0, Pick(-94, 74), 302);
            const Finish Ash(0x285453, .9, 0, .11);
            Vista.Stem(P, B, Pick(19, 51), 27., Ash, 10);
            for (int S : {-1, 1})
            {
                V Crown = B + V(38, S * Pick(69, 149), Pick(148, 213));
                Vista.Stem(B - Up * 16, Crown, 20, 11, Ash, 9);
                Vista.Oval(Crown, V(182, 167, Pick(99, 151)), Mix(0x1f4149, 0x42745d, Pick(.1, .89)), 13, true);
            }
            Stone(Vista, P, Pick(73, 121), Site.Stone, .62);
        }
        Light({860, -42, 129}, 1420, 330, 0x8adebb, .57);
        Light({397, 96, -16}, 1324, 94, 0x79cbb1, .37);
        Willow({555, 586, -39}, 349, -99);
        Willow({479, -643, -43}, 393, 83);
        for (int I = 0; I < 38; ++I)
        {
            const double X = Pick(-75, 611);
            Lily({X, Pick(320., 651.), Pick(-27.4, -25.4)}, Pick(17., 44.), I % 6 == 0);
        }
        for (int S : {-1, 1})
            for (int I = 0; I < 3; ++I)
                Reed({Pick(26, 320), S * Pick(413, 581), -38}, Pick(68, 140), Site.Moss, true);
    }

    void Creek()
    {
        Ridge(2450, 172, 159, 0x59394c, 0xb26e60);
        Light({1997, 176, 120}, 1223, 249, 0xffae4f, .33);
        Span({1120, -459, 254}, {1250, 407, 231}, 46, true);
        Light({997, -94, 236}, 773, 163, 0xfcc691, .24);
        for (int S : {-1, 1})
        {
            const V Foot(S > 0 ? 1250 : 1120, S * 615, -49);
            Shelf(Foot, 331, S > 0 ? 273 : 296, 0x946631);
            V Post(1091, -459, 251);
            if (S > 0)
                Post = V(1211, 407, 228);
            Vista.Stem(Post - Up * 40, Post + Up * 77, 12, 10, Bark, 11);
            Vista.Stem(Post + Up * 47, Post + Up * 64, 13, 13, Brass, 11);
            for (int I = 0; I < 8; ++I)
                Spruce(Foot + V(Pick(-46, 95), Pick(-198, 196), S > 0 ? 217 : 238),
                       Pick(86, 225), I % 3 == 0 ? 0xe4822d : I % 2 ? 0x93403d : 0xb34b28);
            for (int J = 0; J < 4; ++J)
            {
                V P(Pick(230, 720), S * Pick(450, 665), -39);
                Stone(Vista, P, Pick(75, 151), Mix(Site.Stone, Site.Ridge, .33), Pick(.73, 1.4));
                Reed(P + Front * 105., Pick(104, 149), 0xb37835);
                for (int K = 0; K < 6; ++K)
                {
                    V A = P + V(-95, Pick(-62, 62), Pick(51, 104));
                    Vista.Stem(P, A, 5., 2., Bark, 6);
                    Vista.Oval(A, V(24, 36, 21), K % 2 ? 0xa33e2f : 0xbf7224, 10, true);
                }
            }
        }
        for (int I = 0; I < 19; ++I)
        {
            const double X = Pick(274, 1130);
            V P(X, Pick(-375, 643), -42);
            const double W = Pick(22., 61.);
            Stone(Ground, P, W, Site.Stone, .99);
            Eddy(P, W * 1.14, Finish(0x9be5dd, .61, 0, .34));
            // The foam parts around exposed rock then gathers downstream.
            P.Z = -27.7;
            for (int S : {-1, 1})
                for (int K = 0; K < 4; ++K)
                {
                    V Last = P + V(S * W, W * .72, .08 * K);
                    for (int J = 1; J <= 7; ++J)
                    {
                        V Next = Last + V(8. + 4. * sin(J + K), -Pick(14., 27.), 0.);
                        V N(Pick(1.3, 5.2), 2., 0);
                        if (K % 2 || J % 4)
                            Ground.Quad(Last, Last + N, Next + N * .74, Next, Finish(Site.Crest, .68, 0, .31), Up);
                        Last = Next;
                    }
                }
        }
    }

    void Fan(V Start, double H, uint32 Color)
    {
        const Finish Base(Color, .8, 0., .17);
        for (int I = -3; I <= 3; ++I)
        {
            const double Angle = .31 * I;
            const V Out(0, sin(Angle), cos(Angle));
            const V Tip = Start + Out * H * Pick(.87, 1.13);
            const V Bend = FMath::Lerp(Start, Tip, .41) + Up * (.11 * H);
            Finish Twig = Base.Shade(.91 + .079 * I);
            Vista.HornCurve(Start, Bend, Tip, .052 * H, Twig);
            for (int S : {-1, 1})
            {
                const double T = S < 0 ? .57 : .74;
                V A = FMath::Lerp(FMath::Lerp(Start, Bend, T), FMath::Lerp(Bend, Tip, T), T);
                const V B = A + V(-.05, S * .19, .024) * H, C = B + Out * (.23 * H);
                Shoot(Vista, A, B, C, .036 * H, Twig.Shade(1.21));
                Vista.Oval(C, V(1., .93, 1.6) * H * .024, Finish(0xffb66c, .78, 0., .38), 8, true);
            }
        }
    }

    void Palm(V Foot, double H, double Lean)
    {
        V Top = Foot + V(0, Lean, H);
        Vista.Loft({{Foot - Up * 9, 23., 26.}, {Foot + Up * H * .24, 16., 17.},
                    {Foot + V(-4, Lean * .57, H * .75), 11., 13.}, {Top, 8., 9.}}, Bark, 10);
        for (int I = 0; I < 11; ++I)
        {
            V Out(cos(Circle * I / 11.), sin(Circle * I / 11.), 0.);
            V Side = Up ^ Out;
            const double Length = Pick(.34, .71) * H;
            auto Frond = [&](double T) {
                return Top + Out * Length * T + Up * (Length * ((1.14 + .31 * sin(I * 7.1)) * T - 1.27 * T * T));
            };
            Finish Green = Mix(0x163846, 0x65a458, Pick(.14, 1.));
            Stroke(Vista, Frond, Green, 5., 11, true);
            for (int K = 1; K < 14; ++K)
            {
                const double T = K / 15.;
                const V A = Frond(T), B = Frond(T + .091);
                for (int S : {-1, 1})
                {
                    V Tip = A + (Out + (Side * S - Up) * .83) * (Length * (.11 + .12 * sin(3.1 * T)));
                    Vista.Tri(A, Tip, B, Green.Shade(Pick(.74, 1.31)), Up + Side * S);
                }
            }
        }
    }

    void Coral()
    {
        Ridge(2540, 44, 107, 0x356178, 0x539899);
        Light({1844, 106, 102}, 1021, 282, 0xffcc86, .31);
        for (int S : {-1, 1})
        {
            const V P(1050, S * 703, -56);
            Shelf(P, 328, 96, 0xe7ad6c);
            Palm(P + Up * 42, S > 0 ? 261 : 179, -S * 125.);
            Palm(P + Up * 39 + Right * 82 * S, S > 0 ? 173 : 232, S * 84.);
            for (int I = 0; I < 7; ++I)
            {
                V A(Pick(190, 620), S * Pick(418, 638), -44);
                Stone(Vista, A, Pick(68, 109), Mix(Site.Stone, Site.Moss, .55), .88);
                Fan(A + Up * 26, Pick(73., 174.), I % 2 ? 0xc53f4e : 0xf56e3d);
            }
        }
        // Pools of pale turquoise between the fingers of coral.
        for (int I = 0; I < 6; ++I)
        {
            V P(Pick(-36, 166), Pick(382, 601), -35);
            Stone(Ground, P, Pick(33, 62), 0xa26756, .7);
            Eddy(P, 62, Finish(0x6fdabe, .53, 0, .45));
            for (int K = 0; K < 9; ++K)
            {
                V B = P + V(Pick(-42, 42), Pick(-51, 51), 0.);
                V End = B + V(-12, Pick(-13, 13), Pick(24, 61));
                Ground.Stem(B, End, 6, 9, 0xad3e63, 11);
                Ground.Stem(End, End + Up * 3, 9, 9, 0xffac6e, 11);
                Ground.Stem(End + Up * 3, End + Up * 4, 6, 6, 0x69234c, 11);
            }
        }
    }

    void Rift()
    {
        // A wound in reality between two chipped ridges. Each edge follows
        // the actual cutout and narrows to a point against the dark sky.
        Ridge(2510, 197, 214, 0x271530, 0x52317c);
        auto Scar = [](double T, double S) {
            const double Beat = sin(T * UE_DOUBLE_PI);
            const double Split = Beat * (79. + 16 * sin(17 * T) + 5 * cos(43 * T));
            const double Veer = 24. * sin(4.7 * T) + 8. * cos(22 * T);
            return V(804., 491. + Veer + S * Split, -32. + 305. * T);
        };
        for (int I = 0; I < 48; ++I)
        {
            const double T = I / 48., U = (I + 1.) / 48.;
            Vista.Quad(Scar(T, 1), Scar(U, 1), Scar(U, -1), Scar(T, -1), 0x0a0513, Front);
        }
        for (int S : {-1, 1})
        {
            for (int I = 0; I < 6; ++I)
            {
                const double X = 1601 - 221 * I;
                V A(X, S * (.35 * (1550. + X) + Pick(20, 134)), -129);
                Bluff(A, Pick(107, 156), Pick(307, 584), -S * 68, Site.Stone, Site.Ridge, false);
            }
            for (int J = 0; J < 4; ++J)
            {
                const V P(698, 487 + S * (154 + 31 * J), -51);
                V Bend = P + V(47, S * 67, 152 - 21 * J);
                V Tip = P + V(54, -S * (38 - J * 21), 298 - 44 * J);
                Vista.HornCurve(P, Bend, Tip, 36., Mix(Site.Stone, 0x65366f, .41));
                Vista.HornCurve(P + Front * 34., Bend + Front * 21., Tip, 6., Finish(0xaf5ecb, .7, 0, .41));
                Stone(Vista, P, 54., Site.Stone);
            }
            for (int I = 0; I < 3; ++I)
            {
                auto Rim = [&](double T) {
                    return Scar(T, S) + V(-4 - I, S * I * (7 + 4 * sin(T * 37. + I)), 0);
                };
                Stroke(Vista, Rim, Finish(I ? 0xa234db : 0xf59cff, .89, 0, I ? .59 : 1.2),
                       I ? 1.6 : 3.4, 48);
            }
            for (int I = 0; I < 5; ++I)
            {
                V P(Pick(72., 265.), S * Pick(384., 536.), -43);
                Crystal(Ground, P, P + V(31, S * Pick(-46, 53), Pick(42., 113.)), Pick(14., 26.),
                        0x31205e, Finish(0xdf69ff, .59, 0., .91));
                Eddy(P, 52, Finish(0x9e57dc, .73, 0., .48));
            }
        }
        Light({753, 479, 125}, 197, 291, 0x982ae5, .28);
        Light({242, -445, 74}, 269, 227, 0x624dff, .26);
    }

    void Bay()
    {
        Stars(0xa1e9ff, 236);
        V Moon(2570, 522, 100);
        Disc(Moon, 92, 0xc4edff);
        Ridge(2190, -12, 72, 0x1e2646, 0x3f4873);
        Light({884, 558, -12}, 348, 68, 0x6c89df, .23);
        Light({881, 558, -14}, 116, 34, 0xff8040, .29);
        for (int S : {-1, 1})
        {
            V P(S < 0 ? 901 : 1070, S < 0 ? -705 : 935, -43);
            Shelf(P, S < 0 ? 227 : 149, S < 0 ? 173 : 96, 0x2a3e60);
            for (int I = 0; I < 4; ++I)
                Spruce(P + V(0, S * 44 * I, S < 0 ? 161 : 87), Pick(126, 214), 0x142643);
        }
        for (int I = 0; I < 10; ++I)
        {
            V P(Pick(-52, 297), Pick(426, 714), -48);
            Stone(Ground, P, Pick(28, 108), 0x212238, .82);
            Eddy(P, 72, Finish(0x6483af, .61, 0, .43));
        }
    }

    void Cove()
    {
        // A hook of basalt with a downturned tooth. The setting sun sits
        // in the opening, above a lagoon of broken orange reflections.
        Disc({1910, 742, 23}, 74, 0xffbd5d);
        Ridge(1710, -28, 68, 0x443349, 0xab6456);
        const V P(571, -632, -47);
        Shelf(P, 276, 113, Site.Moss);
        Palm(P + Up * 107, 214, 146.);
        Palm(P + Up * 101 + Right * 35, 321, 51.);
        const Finish Rock(Site.Stone), Rim(Site.Ridge);
        auto Spine = [](double T) {
            const double Turn = -.91 + 3.62 * T;
            return V(795., 542. + 193. * cos(Turn), 73. + 165. * sin(Turn));
        };
        auto Edge = [&](double T, double A) {
            const double Turn = -.91 + 3.62 * T;
            const double Head = FMath::SmoothStep(.76, .93, T);
            const double Roll = 1. + .062 * cos(7. * A + T * 11.) + .04 * sin(71. * T - 3. * A);
            const double W = (91. - 68. * T + Head * 19.) * Roll *
                             sqrt(1. - FMath::SmoothStep(.925, 1., T));
            return Spine(T) + V(sin(A), cos(A) * cos(Turn), cos(A) * sin(Turn)) * W;
        };
        for (int I = 0; I < 44; ++I)
            for (int J = 0; J < 24; ++J)
            {
                const double T = I / 44., U = (I + 1.) / 44., A = J * Circle / 24., B = (J + 1.) * Circle / 24.;
                const double Turn = -.91 + 3.62 * T;
                const double Layer = .26 + .11 * cos(.69 * I + A) + .084 * sin(3 * A);
                Vista.Quad(Edge(T, A), Edge(T, B), Edge(U, B), Edge(U, A), Mix(Rock, Rim, Layer),
                           V(sin(A), cos(A) * cos(Turn), cos(A) * sin(Turn)));
            }
        const V Jaw = Spine(.948);
        Vista.HornCurve(Jaw, Jaw + V(0, -9, -66), Jaw + V(-23, 13, -111), 19., Mix(Rock, Rim, .69));
        Vista.HornCurve(Jaw + Right * 30, Jaw + V(0, 34, -69), Jaw + V(6, 48, -92), 13., Rim);
        for (int I = 0; I < 19; ++I)
        {
            V Lip = Edge(.23 + I * .031, -.62);
            Stone(Vista, Lip, Pick(11., 26.), Mix(Rock, Site.Moss, .69), .66);
            const V Root = Lip + Front * 17.;
            if (I < 8 || I > 14)
                Shoot(Vista, Root, Root - Up * 36. + Front * 18., Root - Up * Pick(58., 143.), 4.7, 0x2f503a);
        }
        Light({551, 453, 85}, 242, 192, 0xff962b, .23);
        for (int I = 0; I < 6; ++I)
        {
            V B(Pick(-12, 182), Pick(419, 614), -45);
            Stone(Ground, B, Pick(41, 74), Site.Stone, .8);
            Reed(B + Front * 28, Pick(85., 151.), Site.Moss);
        }
    }

    void Pour(const Cascade &Fall)
    {
        const Finish Aqua(0x468fa3, .71, 0, .32), Foam(0xc1ebe3, .72, 0, .79);
        for (int I = -17; I < 17; ++I)
        {
            const double A = I / 34., B = (I + 1.) / 34.;
            const double Rill = Pick(.07, .23) + .14 * cos(.72 * I);
            for (int J = 0; J < 9; ++J)
            {
                const double T = J / 9., U = (J + 1.) / 9.;
                Vista.Quad(Fall.At(A, T), Fall.At(B, T), Fall.At(B, U), Fall.At(A, U),
                           Mix(Aqua, Foam, Rill + .27 * T + .11 * sin(.5 * I + J) + (J == 0 ? .23 : .0)), Front);
            }
        }
        const V Pool = Fall.Lip - V(64, 0, Fall.Drop - 8);
        const double Width = Fall.Width;
        for (int I = 0; I < 31; ++I)
        {
            V P = Pool + V(Pick(-19, 19), Pick(-.62, .62) * Width, Pick(-12., 12.));
            Vista.Oval(P, V(1., 1.21, .59) * Pick(9., 24.), Mix(Aqua, Foam, Pick(.24, .86)), 10, true);
        }
        Light(Pool + Front * 42, Width * 1.7, 117, 0x92ffff, .51);
        if (Pool.Z < 13)
            Eddy(Pool, Width * .79, Foam.Shade(.69), 3);
    }

    void Falls()
    {
        Ridge(2120, 207, 171, 0x294757, 0x59928a);
        for (int I = -5; I <= 5; ++I)
        {
            V P(Pick(980., 1258.), I * 218., -84);
            Bluff(P, Pick(142., 203.), Pick(191., 446.), Pick(-67., 64.), Site.Stone, Site.Ridge, false);
        }
        Shelf({951, 531, -51}, 264, 291, Site.Moss);
        Shelf({757, 548, -49}, 275, 139, Site.Moss);
        Shelf({792, -614, -46}, 341, 180, 0x487443);
        for (const Cascade &Fall : Steps)
            Pour(Fall);
        for (int S : {-1, 1})
        {
            for (int I = 0; I < 5; ++I)
            {
                V P(542, S * Pick(780., 961.), -62);
                Bluff(P, Pick(98., 151.), Pick(255., 467.), -49. * S, Site.Stone, Site.Moss, false);
                Reed(P + Front * 124., Pick(74., 159.), 0x4b8842);
            }
            for (int I = 0; I < 6; ++I)
            {
                V B(Pick(-61, 226), S * Pick(408, 613), -48);
                Stone(Ground, B, Pick(29, 66), Mix(Site.Stone, Site.Moss, .26), .91);
                if (S > 0)
                    Lily(B + Up * 21 - Right * 48., Pick(16, 32), I % 2 == 0);
            }
        }
        Light({384, -35, 141}, 621, 174, 0x79d3bc, .19);
    }

    void Compose()
    {
        const bool Night = Is(Coast::Bay) || Is(Coast::Rift);
        Sky(Site.Horizon, Site.Zenith, Night ? .39 : .76);
        Surface();
        Pier();
        switch (Site.Kind)
        {
        case Coast::Lake:
            Lake();
            break;
        case Coast::Pond:
            Pond();
            break;
        case Coast::Creek:
            Creek();
            break;
        case Coast::Coral:
            Coral();
            break;
        case Coast::Rift:
            Rift();
            break;
        case Coast::Bay:
            Bay();
            break;
        case Coast::Cove:
            Cove();
            break;
        case Coast::Falls:
            Falls();
            break;
        }
    }
};
} // namespace

void FishingShore(Mesh &Ground, Mesh &Vista, Mesh &Dust, Mesh &Mist, int Zone, int Sub, const FString &Destination)
{
    const Fishery &Site = FishingPlace(Destination);
    FRandomStream Random(501 * Zone + 77 * Sub + 719 * int(Site.Kind));
    Landing Painter{{Ground, Vista, Dust, Mist, Zone, Sub, Random}, Site};
    Painter.Compose();
}

// The way back meets the same timber, moorings and crooked light at
// the left edge of the trail. Build them into this visit's landscape,
// so they stand still and keep casting shadows after combat resumes.
void TrailLanding(Mesh &Ground, Mesh &Mist, const FString &Spot)
{
    const Fishery &Site = FishingPlace(Spot);
    const Finish Timber = PierWood(Site);
    FRandomStream Wear(931 + 41 * int(Site.Kind));
    PierLantern(Ground, Mist, Timber);
    for (int S : {-1, 1})
        Mooring(Ground, V(S * 111, -464, -46));
    for (int I = -3; I <= 3; ++I)
    {
        const double End = Wear.FRandRange(-391, -365);
        const V Plank(I * 41, End - 152, -11);
        Ground.Block(Plank, V(20., 152., 9.), Timber.Shade(Wear.FRandRange(.84, 1.14)));
        Ground.Oval(V(Plank.X, -455, -1.4), V(3.2, 3.2, 2.1), Steel, 8, true);
        Ground.Block(Plank + Right * 151, V(19., 1.15, 9.25), Timber.Shade(1.52));
    }
    for (int I = 0; I < 21; ++I)
    {
        const V P(Wear.FRandRange(-131, 129), Wear.FRandRange(-385, -330), -4.3);
        const double R = Wear.FRandRange(3, 11);
        Ground.Oval(P, V(R, R * 1.21, R * .47), Finish(Site.Stone, .57).Shade(Wear.FRandRange(.92, 1.85)), 7, true);
    }
}

// A few tapered reflections can move independently of the shoreline. The
// clock is visual only and never samples the fishing or encounter RNG.
void FishingSurface(Mesh &Water, const FString &Destination, double Time)
{
    const Fishery &Site = FishingPlace(Destination);
    const bool Rapids = Site.Kind == Coast::Creek || Site.Kind == Coast::Falls;
    const double Lane = ReflectionLane(Site.Kind);
    const Finish Bright(Site.Crest, .72, 0., .77);
    const Finish Quiet(Site.Shallows, .69, 0., .29);
    for (int I = 0; I < 124; ++I)
    {
        const double Phase = Time * (Rapids ? .71 : .36) * (1. + .16 * sin(I * 3.41)) + .5178 * I;
        const double T = Phase - floor(Phase);
        const double Shine = FMath::Square(sin(UE_DOUBLE_PI * T));
        const double X = 210. + 1561. * FMath::Square(sin(I * 4.43)) - (Rapids ? 132 : 35) * T;
        const double Y = I % 3 == 0 ? Lane * (1550. + X) + 88. * sin(I * .73) : 790. * cos(I * 1.647);
        const V P(X, Y + (Rapids ? 137. * T : 12. * sin(5. * Phase)), -27.2 + .21 * sin(I));
        const V L = V(Rapids ? -.78 : .025, 1, 0) * Shine * (26 + 13 * cos(.53 * I));
        const V W = V(4.7, Rapids ? 2. : .0, 0) * Shine;
        Water.Quad(P - L, P + W, P + L, P - W, Mix(Quiet, Bright, Shine * (I % 3 ? .31 : .75)), Up);
    }
    if (Site.Kind == Coast::Bay)
        Sailing(Water, Time);
    else if (Site.Kind == Coast::Falls)
        Spray(Water, Time);
    // The fireflies float over the far bank, never across the bobber.
    for (int I = 0; I < 61; ++I)
    {
        const double Drift = 1.514 * I + .64 * Time;
        V P(822 + 422 * cos(7. * I), 827 * sin(5.11 * I) + 21 * cos(Drift), 145 + 129 * sin(I) + 21 * sin(Drift));
        const double R = 1.25 + .81 * sin(Drift * 2.46);
        Water.Quad(P - Up * R, P - Right * R, P + Up * R, P + Right * R,
                   Finish(Site.Kind == Coast::Pond ? 0xffd758 : Site.Crest, .86, 0, 1.42), Front);
    }
}
} // namespace Meadow::Country

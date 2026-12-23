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
    {TEXT("Coral Shallows"), Coast::Coral, 0xffe29b, 0x288aaa, 0x075875, 0x56bda7, 0xcdfedc, 0x663849, 0x967665, 0xc69358},
    {TEXT("Abyssal Rift"), Coast::Rift, 0x764da3, 0x181030, 0x120f34, 0x2f3568, 0xbb86ff, 0x1b152d, 0x5c3466, 0x874d97},
    {TEXT("Moonlit Bay"), Coast::Bay, 0x8189c3, 0x142041, 0x0f1737, 0x2b497c, 0x96d3ff, 0x181936, 0x544874, 0x436276},
    {TEXT("Serpent Cove"), Coast::Cove, 0xffb255, 0x804361, 0x0a353d, 0x21857b, 0xffd38f, 0x26303b, 0x954b45, 0x548358},
    {TEXT("Whispering Falls"), Coast::Falls, 0xc5e4bb, 0x318597, 0x153b50, 0x429e97, 0xc3fdf2, 0x25384a, 0x657981, 0x669947},
};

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
        const double Lane = Moon ? .204 : Is(Coast::Cove) ? .172 : Is(Coast::Rift) ? .24 : .151;
        const Finish Deep(Site.Deep, .59, 0, .16), Clear(Site.Shallows, .53, 0, .23);
        const Finish Foam(Site.Crest, .66, 0, Moon ? .97 : .62);
        auto Paint = [&](V P) {
            const double Vein = .09 * sin(.016 * P.Y + .035 * P.X) + .08 * sin(.054 * P.X - .008 * P.Y);
            const double Channel = P.Y - Lane * (1550. + P.X);
            const double Width = 156. + .088 * P.X;
            const double Reflection = FMath::SmoothStep(0., Width, Width - FMath::Abs(Channel));
            const double Rim = FMath::SmoothStep(260., 640., FMath::Abs(P.Y) - .26 * P.X);
            const double Shoal = Is(Coast::Coral) ? .27 : Is(Coast::Pond) ? .12 : .0;
            const double Ripple = Is(Coast::Rift) ? -.51 * Reflection : .25 * Reflection;
            return Mix(Deep, Clear, .23 + Vein + Ripple - .36 * Rim + Shoal + .00014 * P.X);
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
            const double Sweep = Rapids ? -.77 + .39 * sin(.031 * Y + .011 * X) : .04 * sin(.078 * X);
            const double Size = Pick(11., Rapids ? 103. : 65.);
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
        const Finish Timber(Is(Coast::Bay) || Is(Coast::Rift) ? 0x69443e : 0x905638);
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
                Ground.Stem(Post, Post + Up * 87, 19, 16, Bark, 17);
                for (int K = 0; K < 3; ++K)
                    Ground.Stem(Post + Up * (55 + K * 6), Post + Up * (60 + K * 6), 18, 18, Rope, 15);
                Ground.Stem(Post + Up * 87, Post + Up * 89, 15, 15, End, 18);
                Ground.Stem(Post + Up * 89, Post + Up * 89.7, 10, 10, Bark, 15);
                Ground.Stem(Post + Up * 89.7, Post + Up * 90, 8, 8, End, 13);
                Eddy(Post, 28, Finish(Site.Shallows, .7, 0, .4));
            }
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
        Light(P + Front * 24, 73, 94, 0xff972b, .62);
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
                const double F = (S > 0 ? 1. : .57) * (1. - FMath::Abs(I) * .21);
                V A = Root + V(Pick(-9, 8), I * 35, 9);
                V B = A + V(6, 42 * I + 29, 297 * F * Pick(.91, 1.));
                Crystal(Ground, A, B, Pick(25, 46), I % 2 ? 0x2874a0 : 0x435bb3, Finish(0xa1fafa, .52, .08, .89));
            }
            for (int I = -3; I <= 3; ++I)
                Stone(Ground, Root + V(-51, 33 * I, 12), Pick(19, 41), Ice);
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
            Vista.Stem(P, P + V(0, Pick(-94, 74), 421), Pick(19, 51), 12, Finish(0x285453, .9, 0, .11), 10);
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
        Span({1120, -459, 163}, {1250, 384, 138}, 60, true);
        for (int S : {-1, 1})
        {
            const V Foot(S > 0 ? 1250 : 1120, S * 615, -49);
            Shelf(Foot, 331, S > 0 ? 179 : 204, 0x89653c);
            for (int I = 0; I < 8; ++I)
                Spruce(Foot + V(Pick(-46, 95), Pick(-198, 196), S > 0 ? 123 : 146),
                       Pick(107, 317), I % 3 == 0 ? 0xe4822d : I % 2 ? 0x93403d : 0xb34b28);
            for (int J = 0; J < 4; ++J)
            {
                V P(Pick(230, 720), S * Pick(450, 665), -39);
                Stone(Vista, P, Pick(75, 151), Mix(Site.Stone, Site.Ridge, .33), Pick(.73, 1.4));
                Reed(P + Front * 92, Pick(48, 88), 0xb37835);
            }
        }
        for (int I = 0; I < 19; ++I)
        {
            const double X = Pick(185, 1130);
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
        Ridge(2540, 17, 104, 0x356178, 0x539899);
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
        // The wound in reality descends between two curling walls of
        // black stone. The bright edges break into a widening ink wake.
        Ridge(2510, 197, 214, 0x271530, 0x52317c);
        for (int I = 0; I < 48; ++I)
        {
            double T = I / 48., U = (I + 1.) / 48.;
            auto Rim = [](double Q, int Side) {
                return V(866., 498. + 41 * Q + Side * (19. + 65. * sin(Q * 3.1)), -31. + 417. * Q);
            };
            Vista.Quad(Rim(T, 1), Rim(U, 1), Rim(U, -1), Rim(T, -1), Finish(0x0e081a, .97, 0, .01), Front);
        }
        for (int S : {-1, 1})
        {
            for (int I = 0; I < 6; ++I)
            {
                V A(1543 - 203 * I, S * Pick(566, 822), -129);
                Bluff(A, Pick(119, 203), Pick(295, 578), -S * 87, Site.Stone, Site.Ridge, false);
            }
            V Root(580, 421 + S * 180, -58);
            Vista.HornCurve(Root, Root + V(49, 180 * S, 247), Root + V(64, -76 * S, 422), 67, 0x25183a);
            for (int I = 0; I < 4; ++I)
            {
                auto Edge = [&](double T) {
                    const double Ripple = 11. * sin(11. * T + I) + 4. * sin(34. * T);
                    return V(830. + I, 491. + 41 * T + S * (16. + 6. * I + Ripple + 66. * sin(T * 3.1)),
                             -29. + 411. * T);
                };
                const Finish EdgeDye(I == 0 ? 0xedacfe : 0x8b48d1, .89, 0, I == 0 ? 1.2 : .38);
                Stroke(Vista, Edge, EdgeDye, I == 0 ? 5.1 : 2.4, 42);
            }
        }
        Light({654, 486, 99}, 276, 495, 0x983be5, .52);
        Light({242, -445, 74}, 269, 227, 0x624dff, .26);
        for (int I = 0; I < 47; ++I)
        {
            V P(Pick(250., 787.), Pick(288., 651.), Pick(26., 336.));
            Dust.Oval(P, V(1., 1., 1.) * Pick(1.6, 5.2), Finish(0xeb85ff, .83, 0., 1.71), 7, true);
        }
        for (int I = 0; I < 7; ++I)
        {
            V P(Pick(-55., 213.), Pick(387., 587.), -43);
            Crystal(Ground, P, P + V(31, Pick(-59, 46), Pick(52., 117.)), Pick(16., 31.),
                    0x31205e, Finish(0xdf69ff, .59, 0., .91));
            Eddy(P, 52, Finish(0x9e57dc, .73, 0., .57));
        }
    }

    void Cutter(V Base, double Scale)
    {
        const Finish Canvas(0x724767, .9, 0., .19), Hull(0x211c34);
        auto Frame = [&](double X, double Y, double Z) { return Base + V(X, Y, Z) * Scale; };
        Vista.Loft({{Frame(0, 0, -12), 21 * Scale, 113 * Scale},
                    {Frame(0, -7, 17), 34 * Scale, 163 * Scale},
                    {Frame(0, -5, 34), 42 * Scale, 186 * Scale}}, Hull, 14);
        Vista.Stem(Frame(-43, -173, 36), Frame(-43, 183, 36), 4., 4., Brass);
        Vista.Stem(Frame(0, -146, 27), Frame(0, -226, 77), 6., 3., Hull);
        for (int I : {-1, 1})
        {
            const V Mast = Frame(0, I * 62, 30);
            const double Height = (I > 0 ? 177. : 236.) * Scale;
            Vista.Stem(Mast, Mast + Up * Height, 6, 3, Hull);
            Vista.Stem(Mast - Right * 57 * Scale + Up * Height * .8,
                       Mast + Right * 62 * Scale + Up * Height * .9, 4, 3, Hull);
            auto Sail = [&](double U, double T) {
                return Mast + V(-14. - 27. * sin(T * .149), (U - 5.) * (11. - T * .18) - 32 * sin(.155 * T),
                                0.) * Scale + Up * Height * (.8 + U * .01 - T * .035);
            };
            Vista.Cloth(Sail, 10, 18, I > 0 ? Canvas : Finish(0xa57980));
            Vista.Stem(Mast + Up * Height, Frame(5, I * 174, 34), 1.3, 1.3, Brass);
            Vista.Tri(Mast + Up * Height, Mast + Up * Height - Up * 18,
                      Mast + Up * Height - V(0, 51, 12), 0xe46940, Front);
        }
        for (int I = -4; I <= 4; ++I)
        {
            V P = Frame(-32, 24 * I, 24);
            Vista.Oval(P, V(5., 4., 4.) * Scale, Flame, 7, true);
            Light(P + Front * 6, 22., 20., 0xff8533, .51);
        }
    }

    void Bay()
    {
        Stars(0xa1e9ff, 236);
        V Moon(2670, 858, 137);
        Disc(Moon, 92, 0xc4edff);
        Ridge(2190, -12, 72, 0x1e2646, 0x3f4873);
        Cutter({923, 505, -30}, .88);
        Light({883, 491, -12}, 365, 68, 0x6c89df, .23);
        for (int S : {-1, 1})
        {
            V P(S < 0 ? 901 : 1240, S * 715, -43);
            Shelf(P, 227, S < 0 ? 173 : 96, 0x2a3e60);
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
        // A hook of basalt with a downturned tooth. The waning sun sits
        // in the opening, above a lagoon of broken orange reflections.
        V Sun(2050, 601, 117);
        Disc(Sun, 96, 0xffb23e);
        Ridge(1710, -9, 71, 0x443349, 0xab6456);
        for (int S : {-1, 1})
        {
            V P(S < 0 ? 571 : 1018, S < 0 ? -632 : 735, -47);
            Shelf(P, 276, 113, Site.Moss);
            Palm(P + Up * 107, 214, S * -146.);
            Palm(P + Up * 101 + Right * 35, 321, S * -51.);
        }
        const V Root(664, 639, -91);
        const Finish Rock(Site.Stone), Rim(Site.Ridge);
        // Wind-carved ribs follow a continuous bent spine. The asymmetric
        // rings read as a geological formation, even in silhouette.
        auto Edge = [&](double T, double A) {
            const double Turn = -.65 + T * 3.22;
            const double W = (93. + 56 * cos(4.8 * T) - 27. * T) * (1. + .1 * cos(7. * A + T * 10));
            V Spine = V(0, -202 + 221 * cos(Turn), 185 + 214 * sin(Turn));
            return Root + Spine + V(sin(A), cos(A) * cos(Turn), cos(A) * sin(Turn)) * W;
        };
        for (int I = 0; I < 39; ++I)
            for (int J = 0; J < 22; ++J)
            {
                const double T = I / 39., U = (I + 1.) / 39., A = J * Circle / 22., B = (J + 1.) * Circle / 22.;
                const double Layer = .17 + .13 * cos(.62 * I + A) + .057 * sin(3 * A);
                Vista.Quad(Edge(T, A), Edge(T, B), Edge(U, B), Edge(U, A),
                           Mix(Rock, Rim, Layer), V(sin(A), 0., cos(A)));
            }
        V Fist = Edge(1., .21);
        Stone(Vista, Fist, 57, Rock, 1.23);
        Vista.HornCurve(Fist, Fist + V(0, -8, -66), Fist + V(-23, 24, -125), 29., Mix(Rock, Rim, .47));
        for (int I = 0; I < 11; ++I)
        {
            V P = Edge(.28 + I * .043, -.56);
            Stone(Vista, P, Pick(16., 37.), Mix(Rock, Site.Moss, .51), .98);
            Shoot(Vista, P, P - Up * 36., P - Up * Pick(42., 95.), 4.1, Site.Moss);
        }
        Light({551, 423, 115}, 341, 192, 0xff962b, .22);
        for (int I = 0; I < 5; ++I)
        {
            V P(Pick(-45, 246), Pick(436, 659), -45);
            Stone(Ground, P, Pick(48, 93), Site.Stone, .8);
            Reed(P, Pick(84., 144.), Site.Moss);
        }
    }

    void Pour(V Lip, double Width, double Height)
    {
        const Finish Aqua(0x468fa3, .71, 0, .32), Foam(0xc1ebe3, .72, 0, .79);
        auto Water = [&](double U, double T) {
            const double Rill = sin(U * 29.) + .7 * cos(U * 17.);
            return Lip + V(5. * Rill - 54. * T, U * Width * (1 + .15 * T) + 5. * sin(T * 9. + U),
                           -Height * T * T * (1. + .047 * sin(16. * U)));
        };
        for (int I = -17; I < 17; ++I)
        {
            const double A = I / 34., B = (I + 1.) / 34.;
            const double Rill = Pick(.03, .59) + .21 * cos(1.27 * I);
            for (int J = 0; J < 9; ++J)
            {
                const double T = J / 9., U = (J + 1.) / 9.;
                Vista.Quad(Water(A, T), Water(B, T), Water(B, U), Water(A, U),
                           Mix(Aqua, Foam, Rill + .3 * T + (J == 0 ? .28 : .0)), Front);
            }
        }
        const V Pool = Lip - V(61, 0, Height - 9);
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
        Shelf({992, 523, -51}, 229, 359, Site.Moss);
        Shelf({802, 585, -45}, 259, 191, Site.Moss);
        Shelf({733, -536, -46}, 363, 209, 0x487443);
        Pour({864, 489, 321}, 167, 189);
        Pour({651, 462, 153}, 199, 193);
        Pour({656, 602, 156}, 54, 197);
        Pour({534, -357, 173}, 128, 207);
        for (int S : {-1, 1})
        {
            for (int I = 0; I < 5; ++I)
            {
                V P(498, S * Pick(556., 763.), -62);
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
        Flurry(Is(Coast::Pond) ? 0xffdb51 : Site.Crest, Night ? 98 : 66, 1.36);
    }
};
} // namespace

void FishingShore(Mesh &Ground, Mesh &Vista, Mesh &Dust, Mesh &Mist, int Zone, int Sub, const FString &Destination)
{
    const Fishery *Found = &Charts[0];
    for (const Fishery &Site : Charts)
        if (Destination == Site.Name || (Site.Kind == Coast::Coral && Destination == TEXT("Storm Reef")))
        {
            Found = &Site;
            break;
        }
    FRandomStream Random(501 * Zone + 77 * Sub + 719 * int(Found->Kind));
    Landing Painter{{Ground, Vista, Dust, Mist, Zone, Sub, Random}, *Found};
    Painter.Compose();
}
} // namespace Meadow::Country

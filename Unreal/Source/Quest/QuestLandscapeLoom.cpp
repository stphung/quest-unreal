#include "QuestLandscapeBrush.h"
#include "Forging.h"
#include "CarvedArch.h"

namespace Meadow::Country
{
namespace
{
// Resource colors follow src/ui/loom_graph.rs. When two strands meet, the
// six extractors are paired as in the original game's three archetypes.
constexpr uint32 Ember = 0xff8c00, Reflection = 0x64b4ff, VoidEssence = 0xa050dc;
constexpr uint32 Memory = 0xdcc850, Silence = 0x8c8ca0, Resonance = 0xc86464;
constexpr uint32 ForgedLight = 0xffdc64, EchoGlass = 0xdcf0ff, StillbornSong = 0xb48cdc;
constexpr uint32 CondensedEmber = 0xffb43c, EmberEcho = 0xc8a0c8, PurifiedVoid = 0xb464f0,
                 WovenReality = 0x64dcc8;
constexpr uint32 Extractors[] = {Ember, VoidEssence, Reflection, Memory, Silence, Resonance};

// Use the weapons' edge and trim finishes on the Loom. The ink also
// darkens thread and torn fragments, where it must carry no metal.
const Finish Bronze(Grain::Bronze, 0x96633d, .41), Gilt(Grain::Gold, 0xe1ac57, .31),
    Jade(Grain::Stone, 0x337a7e, .37, 0., .12), Iron(Grain::Iron, 0x43445e),
    Slate(Grain::Stone, 0x41425c), Obsidian(Grain::Crystal, 0x231c35, .36, 0., .035),
    Ink(0x35324e), Violet(0x623656, .72, .11);

Finish Thread(uint32 Dye, double Glow = .76)
{
    return Finish(Dye, .73, .05, Glow);
}

struct Loom : Scene
{
    // Keep the central flagstones quiet, with a thin geometric border
    // inlaid into both edges. Small stars mark the crossing of the bands.
    void Causeway(Finish Paving, Finish Edge, Finish Metal, Finish Filament)
    {
        Edge = Edge.As(Grain::Stone);
        Path(Paving.As(Grain::Stone), Edge, true, false);
        for (int S : {-1, 1})
        {
            V Course(233. * S, 0., -2.);
            for (int I : {-1, 1})
            {
                V EdgeLine = Course + V(25. * I, 0., 0.);
                Ground.Block(EdgeLine, {1.84, 1237., .61}, Metal.Shade(.81));
                Ground.Block(EdgeLine + V(7. * I, 0., 0.), {1., 1237., .57}, Edge.Shade(.62));
            }
            for (int I = -9; I <= 9; ++I)
            {
                V Cross = Course + Right * 126. * I;
                // At close range the inlay alternates over and under
                // itself, echoing the warp on the horizon.
                for (int Strand : {-1, 1})
                {
                    for (int K = 0; K < 6; ++K)
                    {
                        const double T = K / 6., U = (K + 1.) / 6.;
                        const double Offset = Strand * (I % 2 == 0 ? 1. : -1.);
                        auto Point = [&](double Vary) {
                            return Cross + V(Offset * 14. * cos(Vary * UE_DOUBLE_PI), 126. * Vary,
                                             .32 + Offset * .11);
                        };
                        const V EdgeWidth(1.37, 0., 0.);
                        Ground.Quad(Point(T) - EdgeWidth, Point(T) + EdgeWidth, Point(U) + EdgeWidth,
                                    Point(U) - EdgeWidth, Metal.Shade(Offset > 0. ? .87 : .49), Up);
                    }
                }
                for (int J : {-1, 1})
                {
                    V Side = Cross + V(J * 21., 0., .39);
                    for (int K : {-1, 1})
                    {
                        V End = Cross + Right * K * 59.;
                        Ground.Quad(Side, End, End - Right * K * 11., Side - V(J * 3., 0., 0.),
                                    Metal.Shade(.81), Up);
                    }
                }
                Ground.Quad(Cross - Right * 21., Cross + V(8., 0., 0.), Cross + Right * 21.,
                            Cross - V(8., 0., 0.), Filament.Shade(I % 3 ? .26 : .69), Up);
            }
            for (int J = -8; J <= 8; ++J)
            {
                V A(411. * S, J * 154., -8.);
                Ground.Block(A, {54., 75., 11.}, Edge.Shade(Pick(.71, .96)));
                Ground.Block(A + V(-47. * S, 0., 10.), {4., 73., 1.41}, Metal.Shade(.64));
            }
        }
    }

    void Vault(uint32 Horizon, uint32 Zenith, uint32 Haze, int Count = 521)
    {
        // A river of particulate light winds among the constellations.
        // Its hue follows the material of this part of the Loom. Large
        // washes live in the mesh alongside the existing, finer stars.
        const double Phase = Zone * .61 + Sub * .27;
        // The Origin is seen from both sides of the causeway, and a scene
        // looks every way. Continue the same vault around it, including
        // the sky above the wheel.
        const bool Round = Around || Zone == 50;
        Vista.Patch(Round ? 321 : 103, Round ? 145 : 47, [&](int I, int J) -> Mesh::PatchSample {
            const double Az = Circle * (160. - I) / 320., Alt = Circle * (J - 72.) / 288.;
            const V N = Round ? V(cos(Az) * cos(Alt), sin(Az) * cos(Alt), sin(Alt)) : -Front;
            const double Y = Round ? 4920. * N.Y : (51. - I) * 59., Z = Round ? 4920. * N.Z : J * 46. - 1346.;
            const double A = Y * .0027 + Phase;
            const double Fold = 73. * sin(A * 1.31) + 46. * cos(A * .71) + 17. * sin(A * 3.64);
            const double SkyBand = (Z - 186. - .13 * Y - Fold) / (241. + 71. * sin(A));
            const double Stream = exp(-SkyBand * SkyBand);
            const double Wisps = .57 + .19 * cos(.021 * Z - .0071 * Y + Phase) +
                                 .14 * sin(A * 4. - .015 * Z) + .08 * sin(.024 * Y - .051 * Z);
            const double Night = FMath::SmoothStep(-177., 751., Z + 52. * sin(A));
            Finish Silk = Mix(Horizon, Zenith, Night);
            Silk = Mix(Silk, Haze, Stream * (.13 + .21 * Wisps));
            Silk = Mix(Silk, EchoGlass, .098 * Stream * Wisps * Wisps);
            Silk.Glow = .42f;
            return {V(4920. * N.X, Y, Z), -N, Silk.Shade(.73 + .31 * Stream + .047 * Wisps)};
        });
        Stars(EchoGlass, Count);
        Light({2160., -93., 128.}, 1419., 421., Haze, .24, 196.);
        for (int S : {-1, 1})
        {
            const V Bank(2492., S * 874., 172. + 109. * sin(Phase + S));
            Light(Bank, 159., 774., Haze, .109, 387. * S);
            Light(Bank - Right * (96. * S), 39., 551., EchoGlass, .045, 311. * S);
        }
    }

    // A point of reflected light in a dark metal setting. These are
    // mounted on machinery, rather than suspended in front of the lane.
    void Jewel(Mesh &M, V P, double W, uint32 Hue)
    {
        M.Oval(P, V(.39, .92, 1.27) * W, Iron, 15, true);
        M.Oval(P + Front * W * .26, V(.47, .71, 1.01) * W, Gilt, 17, true);
        M.Oval(P + Front * W * .42, V(.56, .51, .77) * W, Thread(Hue, .91), 15, true);
        M.Oval(P + V(-.91, .11, .24) * W, V(.074, .13, .21) * W, Thread(EchoGlass, .92), 8, true);
        Light(P + Front * W * 1.11, W * 3.4, W * 4.01, Hue, .36);
    }

    // Needles stand on fluted bases. The warp passes through the eye
    // and continues out of frame with one fine strand catching sunlight.
    void Needle(Mesh &M, V Base, double H, uint32 Dye, bool Worn = false)
    {
        const double R = H * .132;
        const Finish Band = Worn ? Bronze : Forging::Brass, Cord = Thread(Dye);
        V Crown = Base + Up * H, Eye = Crown - Up * R * .27;
        M.Stem(Base - Up * R * .41, Base + Up * R * .14, 1.63 * R, 1.49 * R, Iron, 19);
        M.Stem(Base + Up * R * .11, Base + Up * R * .19, 1.5 * R, 1.31 * R, Band, 19);
        M.Loft({{Base, R * 1.23, R * 1.19},
                {Base + Up * H * .09, R * 1.19, R * 1.21},
                {Base + Up * H * .19, R * .86, R * .89},
                {Base + Up * H * .52, R * .67, R * .67},
                {Crown - Up * R * 1.39, R * .42, R * .42}},
               Worn ? Finish(Grain::Iron, 0x633d3e) : Forging::Oxide, 12, false, .097);
        for (double T : {.068, .153, .627, .789})
        {
            V A = Base + Up * H * T;
            const double W = R * (1.318 - .99 * T);
            M.Stem(A, A + Up * R * .122, W, W * .977, Band, 17);
            if (T > .5)
                M.Stem(A - Up * R * .103, A - Up * R * .046, W * .94, W * .94, Cord, 17);
        }
        for (int S : {-1, 1})
        {
            V B = Crown - Up * R * 1.57;
            V Tip = Crown + Up * R * 1.74;
            V Shoulder = Eye + Right * S * R * .714;
            M.Stem(B, Shoulder, .29 * R, .137 * R, Band, 13);
            M.Stem(Shoulder, Tip, .137 * R, 1.7, Gilt, 13);
            M.HornCurve(B, B + V(0., S * 1.17, .17) * R, Shoulder + Right * R * .28 * S, .17 * R, Band);
            V Groove = Base + V(-.944, S * .391, 1.54) * R;
            M.Stem(Groove, B + V(-.49, S * .219, 0.) * R, 1.6, 1.2, Band, 7);
        }
        Jewel(M, Eye, R * .57, Dye);
        M.Stem(Crown + Up * R * 1.59, Crown + Up * 669., 2.3, 1.24, Cord, 6);
    }

    void Spool(Mesh &M, V P, double R, double H, uint32 Dye)
    {
        const bool Near = &M == &Ground;
        const int Sides = Near ? 48 : 28;
        const double Tile = R * 1.57;
        const Finish Silk = Thread(Dye, .12).Woven(Grain::Cord, Tile / Profile(Grain::Cord).RepeatCm);
        // Keep the dye variation and the road's random stream. Rounded shoulders
        // support the yarn, with no internal caps between courses.
        double DyeLot[13];
        for (double &Value : DyeLot)
            Value = Pick(.81, 1.09);
        auto Radius = [&](double T) { return R * (.91 + .126 * sin(UE_DOUBLE_PI * T)); };
        const int First = M.FirstVertex();
        M.Patch(Sides + 1, 13, [&](int K, int J) -> Mesh::PatchSample {
            const double T = J / 12., Angle = Circle * K / Sides;
            const V Out(cos(Angle), sin(Angle), 0.);
            const V Normal = Out - Up * (.126 * R * UE_DOUBLE_PI * cos(UE_DOUBLE_PI * T) / H);
            return {P + Up * (T * H) + Out * Radius(T), Normal.GetSafeNormal(), Silk.Shade(DyeLot[J])};
        });
        // Cord's lay is 16 turns across by 24 along. Three repeats around
        // and two back cancel the diagonal, leaving fine horizontal yarn.
        // Start on the back of the roll. The join lands on full repeats.
        M.Pattern(First, [&](int K, V Point) {
            const double Wrap = Tile * ((K % (Sides + 1)) / double(Sides));
            return V(0., 3. * Wrap, Point.Z - P.Z - 2. * Wrap);
        });
        for (int S : {-1, 1})
        {
            const V A = P + Up * (S > 0 ? H : 0.);
            const V Axis = Up * S;
            Forging::Turn(M, Axis * R,
                          {{-.115, .92 * R, .52, Iron}, {-.109, 1.24 * R, .73, Bronze},
                           {-.076, 1.31 * R, 1.34, Gilt}, {-.041, 1.31 * R, 1.08, Gilt},
                           {-.019, 1.287 * R, .81, Bronze}, {.096, 1.287 * R, 1., Bronze},
                           {.118, 1.31 * R, 1., Gilt}, {.155, 1.31 * R, 1.29, Gilt},
                           {.188, 1.22 * R, .85, Bronze}, {.202, 1.08 * R, .51, Iron},
                           {.292, 1.026 * R, 1., Iron}, {.318, 1.06 * R, 1., Forging::Brass},
                           {.361, 1.04 * R, 1.32, Forging::Brass}, {.477, .81 * R, .9, Bronze},
                           {.51, .48 * R, .62, Iron}, {.568, .47 * R, 1., Gilt},
                           {1.404, .187 * R, 1., Bronze}, {1.45, .24 * R, 1., Gilt},
                           {1.556, .24 * R, 1.13, Gilt}, {1.602, .19 * R, .62, Iron}},
                          A, 0., Near ? 44 : 20);
            M.Stem(A + Axis * R * 1.59, A + Axis * 732., 1.25, 1.25, Thread(Dye), 6);
            for (int K = -2; K <= 2; ++K)
            {
                const V Out(-cos(.59 * K), sin(.59 * K), 0.);
                const V Stud = A + Out * R * 1.282 + Axis * R * .039;
                if (Near)
                    M.Stem(Stud - Out, Stud + Out * 2., R * .092, R * .078, Forging::Brass, 14, true);
                M.Oval(Stud + Out * 1.67, V(.058, .058, .058) * R,
                       Thread(Dye, .69).As(Grain::Crystal), Near ? 10 : 6, true);
            }
        }
        for (int I : {-1, 1})
        {
            auto Twist = [&](double T) {
                const double A = I * 8. * T + 1.42;
                return P + V(-cos(A), sin(A), 0.) * (Radius(T) + .94) + Up * (H * T);
            };
            Stroke(M, Twist, Thread(Dye, .41).Woven(Grain::Cord), .8, 56);
        }
        Light(P + V(-1.19 * R, 0., H * .42), R * 2.67, H * 1.35, Dye, .193);
    }

    // The shuttle has a carved, pointed shell with an open inset showing
    // its bobbin. It is modelled along +Y, the direction of the crossing.
    void Shuttle(Mesh &M, V P, double Size, uint32 Dye)
    {
        auto At = [&](double Y) { return P + Right * Size * Y; };
        M.Loft({{At(-1.), .021 * Size, .021 * Size},
                {At(-.69), .104 * Size, .116 * Size},
                {At(-.31), .126 * Size, .167 * Size},
                {At(.31), .126 * Size, .167 * Size},
                {At(.69), .104 * Size, .116 * Size},
                {At(1.), .021 * Size, .021 * Size}},
               Gilt, 14, true, .041);
        M.Oval(P + Front * Size * .093, V(.061, .713, .133) * Size, Iron, 23, true);
        M.Oval(P + Front * Size * .145, V(.038, .531, .081) * Size, Thread(Dye, .46), Around ? 36 : 21, true);
        // Silk wound around the bobbin, for a camera that comes this close.
        // Let the turns catch the light in different places as the shuttle
        // crosses the frame.
        for (int I = -32; Around && I <= 32; ++I)
        {
            const double T = I * .015, R = sqrt(1. - FMath::Square(T / .531));
            V A = P + V(-.145, T, 0.) * Size;
            M.Patch(2, 13, [&](int K, int J) -> Mesh::PatchSample {
                const double Angle = (J - 6) * .24;
                V N(-cos(Angle), 0., sin(Angle));
                return {A + V(.041 * N.X * R, K * .011 + Angle * .004, .083 * N.Z * R) * Size,
                        N, Thread(Dye, .33 + .21 * cos(I * 1.4))};
            });
        }
        for (int K = -6; K <= 6; ++K)
        {
            V A = P + V(-.177, .057 * K, 0.) * Size;
            M.Stem(A - Up * Size * .059, A + Up * Size * .059, Size * .011, Size * .014,
                   K % 3 ? Bronze : Thread(Dye), 7);
        }
        for (int S : {-1, 1})
        {
            V B = At(.68 * S);
            M.Stem(B - Right * Size * .013, B + Right * Size * .013, Size * .133, Size * .133, Forging::Brass, 19);
            M.HornCurve(B + Front * Size * .087, B + V(-.06, S * .19, .31) * Size, At(.96 * S), Size * .028,
                        Forging::Brass);
        }
        Jewel(M, P + Front * Size * .21, .121 * Size, Dye);
    }

    void Gear(V C, double R, int Teeth, uint32 Hue, bool Radiant = false)
    {
        Finish Metal = Radiant ? Gilt : Bronze;
        const V Face = C + Front * R * .063;
        Halo(Vista, C, R * .87, R * .124, Iron);
        Halo(Vista, C + Front * 2., R * .96, R * .051, Metal);
        Halo(Vista, C + Front * 2., R * .78, R * .022, Metal);
        Halo(Vista, Face, R * .849, R * .0081, Thread(Hue, Radiant ? .79 : .29));
        for (int I = 0; I < Teeth; ++I)
        {
            const double A = Circle * I / Teeth;
            V N(0., cos(A), sin(A));
            V B = C + N * R;
            FRotator Turn(0, 0, -FMath::RadiansToDegrees(A));
            Vista.Block(B, {R * .069, R * .081, 1.44 * R / Teeth}, Metal, Turn);
            if (I % 4 == 0)
            {
                Vista.Stem(C + N * R * .124, C + N * R * .79, R * .084, R * .044, Iron, 11);
                Vista.Stem(Face + N * R * .18, Face + N * R * .742, R * .015, R * .013, Metal, 8);
                Vista.Oval(Face + N * R * .916, V(.059, .051, .051) * R, Gilt, 10, true);
            }
        }
        Vista.Stem(C - Front * R * .069, C + Front * R * .12, R * .217, R * .193, Metal, 24);
        Jewel(Vista, C + Front * R * .11, R * .15, Hue);
    }

    // Golden warp at the top of the stage, loose in the wilds and drawn
    // taut at the Loom. The hanks pass behind the framing spindles.
    void Sweep(uint32 Warp, uint32 Weft, double Depth, double Fall, double Tilt, int Hanks)
    {
        for (int K = 0; K < Hanks; ++K)
        {
            const double Phase = Sub * .36 + K * .113;
            auto Point = [&](double T) {
                double B = sin(UE_DOUBLE_PI * T);
                return V(Depth + K * 22., (T - .5) * (Around || Zone == 50 ? 7500. : 2890.),
                         534. + 17. * K - Fall * B + Tilt * (T - .5) + 49. * sin(7. * T + Phase));
            };
            Stroke(Vista, Point, Thread(K % 4 ? Warp : Weft, K % 4 ? .41 : .79), K % 3 ? 1.39 : 2.63, 91);
        }
    }

    void DustLight(uint32 Hue, V ImpactPoint = V::ZeroVector)
    {
        const int Shards = ImpactPoint.IsZero() ? 0 : 71;
        if (Weather)
        {
            // This is the last stroke in every Loom scene. Niagara can take
            // the rest of the stream, starting with the Last Shuttle debris.
            Weather->Layer = DriftLayer::Loom;
            Weather->Seed = Rng.GetCurrentSeed();
            Weather->FirstCount = 88;
            Weather->SecondCount = 47;
            Weather->First = DriftCue::Paint(Finish(Hue, 1, 0, 1.22));
            Weather->Second = DriftCue::Paint(Thread(Hue, 1.12));
            Weather->Shards = Shards;
            Weather->Shuttle = ImpactPoint;
            Weather->ShardColor = DriftCue::Paint(Thread(ForgedLight));
            return;
        }

        // Cinematic sets still bake their lights into the scenery.
        for (int I = 0; I < Shards; ++I)
        {
            V B = ImpactPoint + V(0., Pick(9., 146.), Pick(-116., 139.));
            Dust.Tri(B - Right * 4., B + Up * 6., B + Right * 3., Thread(ForgedLight), Front);
        }
        Flurry(Hue, 88, 1.22);
        for (int I = 0; I < 47; ++I)
        {
            V B(Pick(227., 899.), Pick(-811., 811.), Pick(41., 462.));
            V N(0., Pick(-7., 9.), Pick(4., 11.));
            if (FMath::Abs(B.Y) > 293. || B.Z > 276.)
                Dust.Quad(B - N, B - Right * 1.3, B + N, B + Right * 1.3, Thread(Hue, 1.12), Front);
        }
    }

    // Thread Wilds. The same broad contour is carved by wind in the
    // Wastes and picked out in rows of silver thread in the Weft.
    void Folds(bool Woven)
    {
        for (int J = 0; J < 5; ++J)
        {
            double Phase = Pick(0., Circle);
            auto Surface = [&](double T, double U) {
                double A = 8. * T + Phase;
                double Crest = -119. + J * 62. + 74. * sin(A) + 31. * sin(2.1 * A + J) + 19. * cos(3.91 * A);
                return V(697. + J * 503. + 101. * sin(A * 1.4) - 292. * U, T * 1830. + U * 213.,
                         Crest - U * (119. + 38. * cos(A)) - .291 * U * U * 163.);
            };
            Finish Shadow = Woven ? Finish(0x263754) : Finish(Grain::Rock, 0x7f4842);
            Finish Sunlit = Woven ? Finish(0x5493a1) : Finish(Grain::Rock, 0xe29356);
            // A single indexed cloth surface carries both the long
            // highlights and the fine crossing threads of the dunes.
            Vista.Patch(161, 13, [&](int I, int K) -> Mesh::PatchSample {
                const double T = I / 80. - 1., U = K * .21;
                const V Along = Surface(T + .0125, U) - Surface(T - .0125, U);
                const V Across = Surface(T, U + .06) - Surface(T, U - .06);
                const V N = ((Along ^ Across).GetSafeNormal() + Front * .24 + Up * .34).GetSafeNormal();
                const double Weave = .039 * cos(I * 1.73 + K * .44) + .028 * sin(I * .93 - K * 1.83);
                Finish Dye = Mix(Shadow, Sunlit, .65 + .067 * J - .38 * U + Weave);
                if (Woven)
                    Dye = Dye.Woven(Grain::Canvas, 3.f);
                return {Surface(T, U), N, Dye.Shade(.89 + .19 * sin(13. * T + Phase) + Weave)};
            });
            if (Woven)
                for (int I = J % 3; I < 160; I += 3)
                {
                    const V A = Surface(I / 80. - 1., 0.), B = Surface((I + 1.) / 80. - 1., 0.);
                    Vista.Quad(A + Up * 3., B + Up * 3., B + Up, A + Up, Thread(Reflection, .33), Front);
                }
            for (int I = 0; I < (Woven ? 13 : 4); ++I)
            {
                auto Trace = [&](double T) {
                    return Surface(T * 2. - 1., I * (Woven ? .083 : .081)) + Up * 4. + Front * 3.;
                };
                Finish Cord = Thread(Woven ? (I % 4 ? WovenReality : EchoGlass) : CondensedEmber, .31);
                Stroke(Vista, Trace, Cord.Shade(I % 7 ? .54 : 1.), I % 5 ? 1.34 : 2.26, 129);
            }
        }
    }

    void Frame(V Foot, double W, double H, bool Ruined, uint32 Dye)
    {
        V Cross = Foot + Up * H;
        for (int S : {-1, 1})
        {
            V A = Foot + Right * S * W;
            V B = Cross + Right * S * W;
            if (Ruined)
                B.Y += W * .21;
            Vista.Stem(A, B, 26., 19., Ruined ? Bronze : Iron, 13);
            Vista.Stem(B - Up * 19., B + Up * 37., 31., 29., Forging::Brass, 13);
            Vista.Stem(B + Up * 37., B + Up * 116., 27., .47, Gilt, 11);
            Jewel(Vista, B + Front * 34., 21., Dye);
            for (int I = 0; I < 7; ++I)
            {
                double T = I / 7.;
                V Rope = Cross + Right * (S * W * (T + .063) + (Ruined ? .21 * W : 0.));
                V End = Rope - Up * H;
                if (Ruined)
                    End = Rope + V(12., Pick(-47., -19.), -H * Pick(.23, .89));
                auto ThreadLine = [&](double U) {
                    return FMath::Lerp(Rope, End, U) + Right * sin(U * 6. + T) * U * (Ruined ? 31. : 4.);
                };
                Stroke(Vista, ThreadLine, Thread(I % 3 ? Dye : EchoGlass, .46), I % 3 ? 1.43 : 2.6, 27,
                       Ruined);
            }
        }
        if (Ruined)
            Cross.Y += .21 * W;
        Vista.Stem(Cross - Right * (W + 43.), Cross + Right * (W + 43.), 19., 19., Bronze, 17);
        Vista.Stem(Cross - Right * (W + 17.) + Up * 14., Cross + Right * (W + 17.) + Up * 14., 5., 5., Gilt,
                   11);
    }

    void Wastes()
    {
        Vault(0xf2a95e, 0x5f3a60, 0xff8447, 167);
        Disc({3574., 249., 336.}, 104., 0xffc875);
        Folds(false);
        Path(Finish(Grain::Soil, 0xa67956), Finish(Grain::Rock, 0x65444b));
        for (int S : {-1, 1})
        {
            for (int I = 0; I < (Sub == 2 ? 4 : 2); ++I)
            {
                V A(756. + I * 319., S * (563. - I * 37.), -231.);
                Frame(A, Pick(97., 169.), Pick(341., 515.) + 49. * S, true, Ember);
            }
            if (Sub == 4)
                for (int I = 0; I < 6; ++I)
                    Bluff({428. + 161. * I, S * 673., -197.}, 163., Pick(476., 737.), -S * 114.,
                          Finish(Grain::Rock, 0x754147), Finish(Grain::Rock, 0xa96348), false);
            for (int I = 0; I < 6; ++I)
            {
                V B(Pick(73., 387.), S * Pick(351., 576.), -49.);
                Bluff(B, Pick(61., 89.), Pick(111., 157.), -S * 23.,
                      Finish(Grain::Rock, 0x653f3b), Finish(Grain::Rock, 0xbe784e), false);
                for (int K = 0; K < 8; ++K)
                {
                    const double Lean = sin(I * 4.73 + K * 1.41 + B.X * .077);
                    V P = B + V(-59. + 17. * Lean, K * 11. - 38. + Lean * 16., 39.);
                    V Bend = P + V(-13., 9. + 24. * Lean, 51. + 31. * Lean);
                    Shoot(Ground, P, Bend, P + V(-14., Pick(6., 47.) + 46. * Lean, Pick(49., 104.)),
                          Pick(1.23, 2.94), Finish(Grain::Grass, K % 3 ? 0xb7943e : 0xa45b32));
                }
            }
            if (Sub == 1 || Sub == 3)
                Stone(Ground, {93., S * 457., -31.}, 91., Finish(Grain::Rock, 0x755344), 1.17);
            else
                Needle(Ground, {209., S * 471., -24.}, 216. + S * 44., Ember, true);
        }
        Sweep(Ember, CondensedEmber, 1580., Sub == 4 ? 219. : 117., 471., Sub == 4 ? 14 : 5);
        DustLight(CondensedEmber);
    }

    void Hollow()
    {
        Vault(0x68488c, 0x191836, 0x8952dc, 128);
        Path(Finish(Grain::Soil, 0x70566d), Finish(Grain::Rock, 0x3b3049));
        Ridge(2330., 91., 128., Finish(Grain::Rock, 0x2c213a), Finish(Grain::Rock, 0x69507a));
        for (int S : {-1, 1})
        {
            for (int I = 0; I < 14; ++I)
            {
                V P(Pick(780., 1970.), S * Pick(591., 1187.), -143.);
                Bluff(P, Pick(108., 167.), Pick(367., 723.), -S * 46.,
                      Finish(Grain::Rock, 0x30213d), Finish(Grain::Rock, 0x6a546f), false);
                V Tip = P + Up * 717.;
                Crystal(Vista, Tip, Tip + V(17., -S * Pick(62., 319.), -Pick(149., 379.)), Pick(36., 73.),
                        Finish(Grain::Crystal, 0x312247), Finish(Grain::Crystal, 0x643674));
            }
            Spool(Vista, {794., S * 457., Sub == 1 ? 24. : -13.}, 77., 303. + S * 46., S < 0 ? VoidEssence : Ember);
            if (Sub == 2 || Sub == 4)
                for (int J = 0; J < 4; ++J)
                {
                    V A(717. + 113. * J, S * 503., -93.);
                    Tendril(Vista, A, A + V(103., 195. * S, 599.), A + V(0., -S * 315., 491.), 91.,
                            Finish(Grain::Bark, 0x493043), Finish(Grain::Bark, 0xb55743, .82, 0., .035));
                }
            for (int K = 0; K < 6; ++K)
            {
                V P(Pick(-14., 217.), S * Pick(398., 557.), -13.);
                Stone(Ground, P, 63., Finish(Grain::Rock, 0x4d3650), 1.12);
                Crystal(Ground, P, P + V(-7., S * Pick(-72., 88.), Pick(81., 174.)), 41.,
                        Finish(Grain::Crystal, 0x503976), Thread(K % 3 ? StillbornSong : Ember));
            }
        }
        if (Sub == 1)
        {
            Vista.Block({1288., 0., -43.}, {853., 1471., 36.}, Thread(0x7b68bf, .33).As(Grain::Water));
            for (int S : {-1, 1})
                for (double R : {111., 127., 153.})
                    Vista.Patch(65, 2, [&](int I, int J) -> Mesh::PatchSample {
                        const double T = Circle * I / 64.;
                        const V N(cos(T), sin(T), 0.);
                        return {V(794., S * 457., -5.) + N * (R + 2. * J + 2. * sin(7. * T)),
                                Up, Thread(EmberEcho, .37).As(Grain::Water)};
                    });
            for (int I = 0; I < 137; ++I)
            {
                V A(Pick(507., 1791.), Pick(-764., 764.), -6.);
                Vista.Quad(A - Right * 36., A - Up * .1 - Front * 6., A + Right * 67., A + Front * 6.,
                           Thread(EmberEcho), Up);
            }
        }
        else
        {
            Spool(Vista, {1706., 0., 19.}, 113., 277., PurifiedVoid);
            Sweep(VoidEssence, EmberEcho, 1541., 271., -196., 8);
        }
        DustLight(EmberEcho);
    }

    void Weft()
    {
        Vault(0x64adba, 0x243663, 0x3dcaba, 381);
        Folds(true);
        Causeway(0x638087, 0x263b54, Forging::Steel, Thread(WovenReality));
        for (int S : {-1, 1})
        {
            Needle(Ground, {191., S * 466., -21.}, 266. + S * 32., WovenReality);
            if (Sub == 3)
                for (int I = 0; I < 3; ++I)
                    Frame({693. + 261. * I, S * (582. - 96. * I), -176.}, 126., 437., false, Memory);
            if (Sub >= 4)
                for (int I = 0; I < 21; ++I)
                {
                    V Base(1590., S * (214. + 48. * I), -116.);
                    auto Rise = [&](double T) {
                        return Base + V(12. * T, S * (213. * T + 21. * sin(11. * T + .21 * I)), 711. * T);
                    };
                    Stroke(Vista, Rise, Thread(I % 3 ? Reflection : EchoGlass, .52), 1.43, 47);
                }
        }
        Sweep(Reflection, Memory, 1390., 166., -133., 9);
        DustLight(WovenReality);
    }

    void Converge(V C, int Count, double Turns, double Reach, bool Torn = false)
    {
        for (int I = 0; I < Count; ++I)
        {
            double A = Circle * (I / double(Count));
            uint32 Dye = Extractors[I % 6];
            auto Point = [&](double T) {
                const double U = A + Turns * T + .093 * sin(9. * T + A);
                const double R = 31. + Reach * T * T;
                return C + V(54. * cos(A) + 39. * sin(T * 5. + A), cos(U) * R, sin(U) * R * .716);
            };
            const Finish Cord = Mix(Thread(Dye, I % 3 ? .42 : .71), Violet, I % 4 ? .27 : .18);
            Stroke(Vista, Point, Cord, I % 4 ? 1.57 : 3.27, 108, Torn);
            if (I % 2 == 0)
            {
                V B = Point(Pick(.31, .82));
                Star(B, Pick(7., 19.), Thread(Dye, 1.14));
            }
        }
    }

    void Wilds()
    {
        Vault(0x995066, 0x291c48, 0xe87124);
        Path(Finish(Grain::Soil, 0x806477), Finish(Grain::Rock, 0x50304b));
        Ridge(1990., -69., 143., Finish(Grain::Rock, 0x43243b), Finish(Grain::Rock, 0x80415e));
        V Heart(1933., 0., 261.);
        Converge(Heart, Sub == 2 ? 63 : 31, Sub == 1 ? 1.02 : Sub == 3 ? 8.7 : 4.26, 1861.);
        if (Sub == 3)
            Vista.Oval(Heart + Front * 67., {17., 117., 103.}, Obsidian, 31, true);
        else
            Disc(Heart + Front * 83., 71., CondensedEmber);
        for (int S : {-1, 1})
        {
            for (int I = 0; I < 7; ++I)
            {
                V B(643. + 153. * I, S * (481. + 79. * I), -189.);
                Bluff(B, 151., Pick(311., 483.), S * 97.,
                      Finish(Grain::Rock, 0x532a41), Finish(Grain::Rock, 0x9f5140), false);
            }
            Needle(Ground, {193., S * 452., -24.}, 271., S < 0 ? Ember : VoidEssence, true);
            for (int I = 0; I < 5; ++I)
            {
                V Base(311. - I * 44., S * (498. + 13. * I), -29.);
                V Tip = Base + V(-7., -S * Pick(47., 183.), 16.);
                Tendril(Ground, Base, Base + V(-11., -S * 53., Pick(183., 417.)), Tip, 44., Violet.As(Grain::Bark),
                        Thread(Extractors[I], .57));
            }
        }
        DustLight(ForgedLight);
    }

    // Woven Frontier. The last continuous piece of cloth curls off into
    // open sky. At the heart, the same pattern becomes a series of walls.
    void Curtain(int Side, V P, double Size, Finish Body, uint32 Hue, bool Torn)
    {
        auto Fold = [&](double U, double T) {
            double K = sin(21. * U + T * .37);
            double Fall = (T - .5) * (1. + .31 * cos(4. * U));
            double Drift = Side * (.98 * U - .16 * Fall + .021 * K);
            return P + V(.117 * K + .13 * T * T, Drift, Fall) * Size;
        };
        const int W = 53, H = 36;
        Vista.Cloth([&](double U, double T) { return Fold(Side > 0 ? U / W : 1. - U / W, T / H); }, W, H,
                    Body.Woven(Grain::Satin, 2.f));
        for (int J = 0; J < 23; ++J)
        {
            const double U = J / 22.;
            auto Warp = [&](double T) { return Fold(U, T) + Front * 7.; };
            Stroke(Vista, Warp, Thread(J % 6 ? Hue : EchoGlass, J % 6 ? .29 : .77), J % 5 ? 1.36 : 2.57, 42);
            if (Torn)
            {
                V A = Warp(.021);
                auto Tail = [&](double T) {
                    return A + V(27. * sin(7. * T), -Side * (423. * T * T + 36. * sin(8. * T + J * .33)),
                                 -493. * T);
                };
                Stroke(Vista, Tail, Thread(Hue, .79), 2.2, 31, true);
            }
        }
        for (int J = 0; J < 17; ++J)
        {
            double T = J / 16.;
            auto WeftLine = [&](double U) { return Fold(U, T) + Front * 8.; };
            Stroke(Vista, WeftLine, Thread(Hue, .27), J % 4 ? 1.21 : 3., 74);
        }
    }

    void Edge()
    {
        Vault(0x2c516c, 0x11132e, 0x48a8b9, 709);
        Causeway(0x5e7084, 0x2f3855, Forging::Steel, Thread(Reflection));
        for (int S : {-1, 1})
        {
            Curtain(S, {1201., S * 469., 266.}, 713., 0x254262, Reflection, true);
            Needle(Ground, {174., S * 451., -6.}, Sub == 3 ? 192. : 264., S < 0 ? Reflection : Memory);
            for (int I = 0; I < 13; ++I)
            {
                V Anchor(419. + I * 47., S * 417., -39.);
                auto End = [&](double T) {
                    return Anchor + V(T * 237., S * (T * 621. + 87. * cos(T * 3.)),
                                      T * T * (606. + I * 17.) + 33. * I);
                };
                Stroke(Vista, End, Thread(I % 3 ? Reflection : WovenReality, .51), I % 2 ? 1.31 : 3.2, 21);
            }
        }
        if (Sub == 2)
            for (int I = 0; I < 3; ++I)
                Shuttle(Vista, {958. + I * 41., I * 231. - 185., 97. + I * 126.}, 173., Reflection);
        if (Sub != 4)
            Sweep(Reflection, Memory, 1113., 237., 68., 7);
        DustLight(Reflection);
    }

    void Run()
    {
        Vault(0x25678b, 0x1b173a, 0x4185c6, 263);
        Causeway(0x5a6179, Ink, Forging::Brass, Thread(Memory));
        // The track gets tighter as it recedes. Lean the beams inward,
        // alternating the warp and the return pass at each joint.
        for (int I = 0; I < 8; ++I)
        {
            double W = 491. - 31. * I;
            double H = 512. - 31. * I;
            V P(577. + I * 231., 0., -163.);
            if (Sub != 3 || I % 2 == 0)
            {
                const V Spring = P + Up * H * .61;
                Halo(Vista, Spring, W, 17., Iron, 0., UE_DOUBLE_PI);
                for (double Rim : {-13., 14.})
                    Halo(Vista, Spring + Front * 3., W + Rim, 2., Forging::Brass, 0., UE_DOUBLE_PI);
                for (int J = 0; J < 31; ++J)
                {
                    const double A = (J + .5) * UE_DOUBLE_PI / 31.;
                    const V N(0., cos(A), sin(A));
                    const V Joint = Spring + N * W + Front * 4.;
                    Vista.Block(Joint, {5., 15., 3.}, Forging::Steel, FRotator(0., 0., -FMath::RadiansToDegrees(A)));
                    Vista.Oval(Joint + Front * 5., V(3.1), Bronze, 6, true);
                }
                Halo(Vista, P + Up * H * .61 + Front * 4., W - 17., 3.,
                     Thread(I % 2 ? Reflection : WovenReality), 0., UE_DOUBLE_PI);
            }
            for (int S : {-1, 1})
            {
                V A = P + Right * S * W;
                const V Crown = A + Up * H * .61;
                Forging::Turn(Vista, Up,
                              {{0., 47., .61, Iron}, {H * .41, 37., 1., Forging::BlueSteel},
                               {H * .51, 33., 1.3, Iron}, {H * .51 + 3., 38., .92, Bronze},
                               {H * .51 + 8., 38., 1.24, Gilt}, {H * .51 + 11., 31., .67, Iron},
                               {H * .61 - 6., 31., .91, Iron}, {H * .61, 36., 1.21, Forging::Steel}},
                              A, 0., 24);
                for (int K = -1; K <= 1; ++K)
                {
                    const V Out = Front * cos(K * .81) + Right * sin(K * .81);
                    Vista.Stem(A + Out * 47., A + Up * H * .51 + Out * 33., 3., 2.4, Forging::Brass, 8, true);
                }
                Vista.Oval(Crown + Front * 32. - Up * 12., {6., 9., 9.}, Gilt, 10, true);
                for (int J = 0; J < 7; ++J)
                {
                    double Angle = (J + .46) * UE_DOUBLE_PI / 14.;
                    V N(0., S * cos(Angle), sin(Angle));
                    V B = P + Up * H * .61 + N * W;
                    V End = B - Front * 231. - Up * 19. - N * 31.;
                    Vista.Stem(B, End, 6., 6., J % 3 == 1 ? Thread(Reflection, .38) : Bronze, 7);
                }
            }
        }
        if (Sub != 4)
        {
            V Tram(917., Sub == 2 ? -41. : 43., 291.);
            Shuttle(Vista, Tram, 319., WovenReality);
            for (int K = -4; K <= 4; ++K)
            {
                V A = Tram + V(14., -147., K * 8.);
                Vista.Stem(A, A + V(7., -961., K * 29.), 2.6, .1, Thread(K % 3 ? Memory : Reflection), 7);
            }
        }
        for (int S : {-1, 1})
        {
            V A(261., S * 471., 26.);
            Spool(Ground, A, 53., 127., S > 0 ? Reflection : Memory);
        }
        DustLight(Memory);
    }

    void Gate()
    {
        Vault(0x387677, 0x171f44, 0x55ffcd);
        Causeway(0x586c72, 0x2c3d57, Gilt, Thread(WovenReality));
        V Foot(762., 0., -127.);
        // Carry the procession under all three arches. Muted inlaid
        // lines lead the eye into the gate through the moving filaments.
        Vista.Block(Foot + V(517., 0., 39.), {811., 1356., 68.}, Finish(Grain::Stone, 0x1e3447));
        for (int J = 0; J < 14; ++J)
        {
            const V P(518. + J * 116., 0., -11.);
            for (int K = -7; K <= 7; ++K)
                Terra::Paver(Vista, P + Right * (152. * K + 52. * (J % 2)), 57.4, 75.4,
                             Finish(Grain::Stone, 0x445364).Shade(.88 + .12 * cos(K * 3.1 + J * 1.64)));
            for (int S : {-1, 1})
                for (double D : {251., 294., 589.})
                    Vista.Block(P + V(0., S * D, .61), {58., 2., .51}, D == 294. ? Gilt : Jade);
        }
        for (int I = 0; I < 3; ++I)
        {
            V P = Foot + V(I * 279., 0., 115.);
            const double W = 352. - 32. * I;
            const Finish Body = I == 0 ? Iron : Jade;
            CarvedPiers(P, W, 103., Body, Gilt);
            const CarvedArch Arch{Body.Shade(I ? 1.32 : 2.22), Body.Shade(.32), Forging::Oxide, Bronze, Gilt, Gilt, true};
            Arch.Build(Vista, P + Up * 103., W, I);
            for (int S : {-1, 1})
            {
                V A = P + Right * S * (W + 91.);
                Needle(Vista, A, 373. - 36. * I, Memory);
            }
        }
        const V B(1718., 0., 226.);
        Disc(B, 61., WovenReality);
        for (int I = -22; I <= 22; ++I)
        {
            V Low(808., 11. * I, -17.);
            const double T = I / 22.;
            V High = Low + Up * (437. - 124. * T * T);
            auto Curve = [&](double U) {
                return FMath::Lerp(Low, High, U) +
                       Right * (37. * sin(7. * U + T * 4.) + 19. * sin(13. * U + T * 6.));
            };
            const double Shine = FMath::SmoothStep(.11, .72, FMath::Abs(T));
            const Finish Strand = I % 4 ? Thread(0x398889, .29) : Thread(WovenReality, .74);
            Stroke(Vista, Curve, Mix(0x3b6a70, Strand, .29 + .71 * Shine), I % 3 ? 1.21 : 2.37, 53);
        }
        if (Sub == 3)
            Sweep(Reflection, WovenReality, 642., 261., 1135., 11);
        for (int S : {-1, 1})
        {
            V P(217., S * 457., -7.);
            Standard(P, 217., S > 0 ? 0x19716a : 0x22416c, false,
                     Bark.As(Grain::Wood), Forging::Brass, Forging::BlueSteel);
            Jewel(Ground, P + V(-21., 0., 214.), 21., WovenReality);
        }
        DustLight(WovenReality);
    }

    void Frontier()
    {
        Vault(0x267e93, 0x292159, 0x47baad, 431);
        Causeway(0x696e94, 0x313363, Forging::Steel, Thread(WovenReality));
        // Interleaved bands form a dense, almost solid lattice at the core.
        for (int S : {-1, 1})
        {
            for (int J = 0; J < 3; ++J)
                Curtain(S, {537. + J * 354., S * (447. - 79. * J), 257.}, 576. + J * 41.,
                        J % 2 ? 0x365373 : 0x34466c, J == 0 ? WovenReality : Reflection, false);
            Spool(Ground, {301., S * 493., 27.}, 56., 159., S > 0 ? Memory : Reflection);
            for (int K = 0; K < 7; ++K)
            {
                V B(313. + 13. * K, S * 413., 211. - 9. * K);
                auto Tie = [&](double T) {
                    return B + V(147. * T, S * (381. * T + 54. * sin(T * 5. + K * .36)), 367. * T);
                };
                Stroke(Vista, Tie, Thread(K % 3 ? Reflection : Memory), 1.93, 33);
            }
        }
        V C(1693., 0., 237.);
        for (int I = 0; I < 5; ++I)
        {
            double A = I * .24;
            V N(0., cos(A), sin(A)), Axis = N ^ Front;
            for (int S : {-1, 1})
                for (int K : {-1, 1})
                {
                    V Start = C + N * S * (113. + I * 29.);
                    V End = C + Axis * K * (113. + I * 29.);
                    Vista.Stem(Start, End, 4., 4., I % 2 ? Thread(WovenReality, .91) : Gilt);
                }
        }
        Disc(C, Sub == 3 ? 91. : 54., EchoGlass);
        Sweep(WovenReality, Reflection, 693., 116., -261., 9);
        DustLight(WovenReality);
    }

    // The unraveling. Only a few of the foreground threads are still tied
    // off. Their loose ends turn back against the pull of the central knot.
    void Broken(int Side, bool Snap)
    {
        for (int J = 0; J < 6; ++J)
        {
            V A(539. + J * 136., Side * (572. + J * 31.), -167.);
            double H = 427. + 61. * cos(J * 1.6) + J * 17.;
            Bluff(A, 147., H, -Side * 47., Finish(Grain::Rock, 0x4b2c4a), Finish(Grain::Rock, 0x84505e), false);
            for (int I = 0; I < 7; ++I)
            {
                V P = A + V(-87., -Side * 34., H * (.87 - .071 * I));
                double L = Pick(154., 477.);
                auto Slip = [&](double T) {
                    double Amplitude = Snap ? 31. : 118.;
                    return P + V(-L * .31 * T, Side * (-L * T + .16 * L * sin(T * 7.1)),
                                 Amplitude * sin(T * 3. + I * .21) * T + L * T * T * (I % 3 ? .37 : -.71));
                };
                Stroke(Vista, Slip, Thread(I % 3 ? Resonance : EmberEcho, I % 3 ? .53 : .86),
                       I % 3 ? 2. : 3.1, 38, true);
            }
        }
        for (int I = 0; I < 5; ++I)
        {
            V A(117. + I * 36., Side * (418. + I * 19.), -19.);
            V Tip = A + V(-34., Side * (I * 41. - 31.), Pick(104., 261.));
            Stone(Ground, A, 49., Violet.As(Grain::Rock), 1.64);
            Crystal(Ground, A, Tip, 37., Obsidian, Thread(Resonance), true);
        }
    }

    void Reaches()
    {
        Vault(0x9b4b5e, 0x2b1838, 0xff6359, 307);
        Ridge(2371., 71., 139., Finish(Grain::Rock, 0x342041), Finish(Grain::Rock, 0x8b435e));
        Path(Finish(Grain::Soil, 0x7f5d70), Finish(Grain::Rock, 0x452943));
        for (int S : {-1, 1})
        {
            Broken(S, Sub == 2 || Sub == 4);
            for (int I = 0; I < (Sub == 3 ? 9 : 4); ++I)
            {
                V A(670. + 91. * I, S * (497. + 39. * I), 243. + 29. * I);
                auto Hanging = [&](double T) {
                    return A + V(-93. * T, -S * (134. * sin(5. * T) + 47. * T), -537. * T);
                };
                Stroke(Vista, Hanging, Thread(I % 3 ? Resonance : EmberEcho), Pick(1., 4.1), 47, true);
            }
        }
        if (Sub == 4)
            Star({816., 0., 276.}, 71., Thread(EchoGlass, 1.38));
        Sweep(Resonance, Silence, 911., 147., 371., 6);
        DustLight(EmberEcho);
    }

    void Ends()
    {
        Vault(0x693f67, 0x241935, 0xb94e84);
        Path(Finish(Grain::Soil, 0x70536d), Finish(Grain::Rock, 0x41314c));
        V End(994., 0., 138.);
        for (int S : {-1, 1})
        {
            Curtain(S, {993., S * 471., 413.}, 519., 0x63354f, Resonance, true);
            for (int I = 0; I < 4; ++I)
            {
                V Base(563. + I * 231., S * (571. - I * 77.), -131.);
                Frame(Base, 104., 371. + I * 57., true, Silence);
            }
            Spool(Ground, {126., S * 432., 21.}, 53., 111. + 21. * S, Resonance);
            // Wind the snapped strands around the base of each spool.
            for (int I = 0; I < 16; ++I)
            {
                auto Loop = [&](double T) {
                    double A = I * .39 + T * 8.;
                    double R = 71. + I * 4. + 21. * sin(2. * A);
                    return V(116. + .91 * R * sin(A), S * (438. + R * cos(A)),
                             7. + 31. * T + 19. * sin(A + .43 * I));
                };
                Stroke(Ground, Loop, Thread(I % 4 ? Resonance : Silence, .46), 1.89, 68, true);
            }
        }
        int Num = Sub == 5 ? 1 : Sub == 2 ? 31 : 14;
        for (int I = 0; I < Num; ++I)
        {
            double K = I - (Num - 1) * .5;
            auto Loose = [&](double T) {
                return End + V(26. * K, 37. * K * T + 31. * sin(T * 11. + K * .19), 394. * T - 11. * K);
            };
            Stroke(Vista, Loose, Thread(I % 3 ? Silence : Resonance, .98), I ? 1.47 : 3.74, 73);
            if (I == 0)
                Star(Loose(0.), 21., Thread(EmberEcho));
        }
        DustLight(Resonance);
    }

    void Fates()
    {
        Vault(0x784467, 0x201936, 0x9b5377, 619);
        Causeway(0x695168, 0x452942, Bronze, Thread(Resonance));
        const V C = FateKnot;
        const double SpanY = Sub == 3 ? 113. : 88.;
        // Every loose strand enters the same three-dimensional knot. The
        // linked loops cross well above the edge of the fighting line.
        auto Loop = [&](double A, int Strand) {
            const double R = SpanY + Strand * 1.76;
            return C + V(-R * sin(3. * A) + Strand * 2., R * (sin(A) + 2. * sin(2. * A)),
                         R * (cos(A) - 2. * cos(2. * A)) * .71);
        };
        for (int I = -8; I <= 8; ++I)
        {
            auto Knot = [&](double T) { return Loop(Circle * T, I); };
            Stroke(Vista, Knot, Thread(I % 5 ? I % 2 ? Resonance : Silence : EmberEcho, I % 3 ? .49 : .93),
                   I % 3 ? 2.16 : 3., 228);
            if (I % 4 == 0)
                Star(Knot(.07 * I), 19., Thread(Memory));
        }
        Light(C + Front * 171., 483., 447., 0xb35d95, .29);
        for (int S : {-1, 1})
        {
            Needle(Ground, {217., S * 441., -12.}, 278., S > 0 ? Resonance : Silence);
            for (int J = 0; J < 12; ++J)
            {
                const V P(967. + 23. * J, S * 1251., Pick(-74., 487.));
                const V Tip = Loop(S * (.51 + J * .087), J - 5);
                auto SpanLine = [&](double T) {
                    const double Wave = sin(T * Circle + J * .21) * 74. + (J % 4 - 1.5) * 91.;
                    return FMath::Lerp(P, Tip, T) + Up * (sin(T * UE_DOUBLE_PI) * Wave);
                };
                Stroke(Vista, SpanLine, Thread(J % 3 ? Resonance : Silence), 1.63, 61);
            }
        }
        // In the scene that opens this land, the snarl has pulled the road
        // apart. Each fragment still hangs by the threads that used to run
        // through its inlay.
        if (Around)
        {
            Ridge(2830., -58., 412., 0x281934, 0x97395f, 1.e5, 1600.);
            Ridge(2360., -165., 395., 0x1c1528, 0x653458, 1.e5, 1600.);
            for (int J = -7; J <= 7; ++J)
            {
                const double Phase = J * 2.38;
                for (int I = 0; I < 4; ++I)
                {
                    const double Drift = 38. * I * I;
                    V StoneAt(519. + 122. * I + Drift * .31, J * (113. + 7. * I) + sin(Phase) * Drift * .26,
                              -23. - 17. * I + Drift * (.44 * sin(Phase + I) + .21 * FMath::Abs(J) - .8));
                    Terra::Paver(Vista, StoneAt, 52., 54., Mix(Violet, Obsidian, .5 + .39 * cos(Phase + I)));
                    Vista.Block(StoneAt - Up * 41., {47., 49., 32.}, Obsidian);
                    if ((J + I) % 2) continue;
                    V Last = StoneAt;
                    for (int K = 1; K <= 17; ++K)
                    {
                        double U = K / 17.;
                        V Next = FMath::Lerp(StoneAt, Loop(.41 * J + I * 1.61, J), U) +
                                 V(47. * sin(Phase + U * 7.), 28., -174. + J * 16.) * sin(U * UE_DOUBLE_PI);
                        Vista.Stem(Last, Next, 1.32, 1.32, Thread(J % 3 ? Resonance : EmberEcho, .55), 5);
                        Last = Next;
                    }
                }
            }
        }
        DustLight(EmberEcho);
    }

    void Unravel()
    {
        Vault(0x633050, 0x201029, 0x97495e, 331);
        Path(Finish(Grain::Soil, 0x7f5869), Finish(Grain::Rock, 0x432542));
        V C(1273., -26., 283.);
        Converge(C, 39, Sub == 4 ? 7.2 : 4.9, 1647., true);
        Vista.Oval(C + Front * 153., {43., 134., 137.}, 0x140e23, 39, true);
        Halo(Vista, C + Front * 197., 137., 3., Thread(Resonance, 1.32));
        Light(C + Front * 209., 371., 324., 0x842447, .17);
        for (int I = 0; I < 161; ++I)
        {
            double A = Pick(0., Circle), R = Pick(161., 1174.);
            V N(0., cos(A), sin(A));
            V B = C + V(Pick(-147., 336.), 0., 0.) + N * R;
            double W = Pick(9., 46.);
            Finish Dye = Mix(Violet, Ink, Pick(.13, .91));
            V Side = N ^ Front;
            Vista.Tri(B - N * W, B + N * W + Side * W * .49, B + N * W - Side * W * .21, Dye, Front);
            Vista.Tri(B - N * W, B + Front * 15. + Side * .15 * W, B + N * W + Side * W * .49,
                      Thread(Resonance, .42), Front);
        }
        ShatteredEdge(CrystalCut::Unravel);
        DustLight(Resonance);
    }

    // The Grand Design. Compass marks on the walls, drafting lines and
    // engraved brass carry through to the celestial chart outside.
    void Compass(V C, double R, uint32 Hue)
    {
        const Finish Scribe = Thread(Hue, .73);
        for (double K : {.34, .66, .93, 1.})
            Halo(Vista, C, K * R, 1.54, Scribe);
        for (int I = 0; I < 32; ++I)
        {
            double A = Circle * I / 32.;
            V N(0., cos(A), sin(A)), Side = N ^ Front;
            Vista.Stem(C + N * R * .916, C + N * R * (I % 4 ? .947 : 1.129), 1.7, 1.7, Scribe, 6);
            if (I % 4 == 0)
            {
                V P = C + N * R * .196;
                V Tip = C + N * R * (I % 8 ? .54 : .81);
                Vista.Tri(C, P + Side * R * .136, Tip, Scribe, Front);
                Vista.Tri(C, P - Side * R * .136, Tip, Scribe.Shade(.31), Front);
            }
        }
        Halo(Vista, C + Front * 6., R * .13, 2.1, Gilt);
        Light(C + Front * 14., R * 1.86, R * 1.86, Hue, .24);
    }

    void Blueprint()
    {
        Vault(0x3763a1, 0x192558, 0x65a6db, 227);
        Causeway(0x626d85, 0x344068, Forging::Steel, Thread(Reflection));
        // Full-height drawing board with interrupted ruled lines.
        const V C(1273., -26., 298.);
        Vista.Block(C - Front * 41., {35., 1344., 697.}, Finish(Grain::Wood, 0x172e56));
        for (int I = -23; I <= 23; ++I)
        {
            V P = C + Right * I * 53.;
            Vista.Stem(P - Up * 582., P + Up * 582., 1.07, 1.07, Thread(Reflection, .17).Shade(.37), 5);
            if (I % 2 == 0)
                for (int J = -3; J <= 3; ++J)
                {
                    V B = P + Up * J * 106.;
                    if (FMath::Abs(B.Y) > 341. || B.Z > 221.)
                        Vista.Block(B, {1., 3.6, 3.6}, Thread(EchoGlass, .28));
                }
        }
        for (int I = -10; I <= 10; ++I)
        {
            V P = C + Up * I * 53.;
            Vista.Stem(P - Right * 1291., P + Right * 1291., 1.07, 1.07, Thread(Reflection, .17).Shade(.37),
                       5);
        }
        Compass(C + Front * 17., 164., Reflection);
        for (int S : {-1, 1})
        {
            V Dial = C + V(-21., S * 719., 4.);
            Compass(Dial, 134., EchoGlass);
            for (int I = 0; I < 6; ++I)
            {
                V A = Dial + V(-13., -S * 116., -261. - I * 18.);
                Vista.Block(A, {2., Pick(63., 113.), 2.6}, Thread(Reflection, .43));
                Vista.Block(A + Right * S * 201., {2., 41., 1.84}, Thread(EchoGlass, .51));
            }
            Frame({754., S * 721., -119.}, 131., 564., false, Reflection);
            Needle(Ground, {251., S * 471., -7.}, 226., Reflection);
        }
        if (Sub == 3)
        {
            const V Base(1031., 0., -61.);
            CarvedPiers(Base, 357., 219., Iron, Forging::Steel);
            const CarvedArch Arch{Iron.Shade(1.62), Iron.Shade(.37), Forging::Oxide, Forging::Steel,
                                  Forging::Steel, Forging::Polish, true};
            Arch.Build(Vista, Base + Up * 219., 357.);
        }
        DustLight(EchoGlass);
    }

    void Engine(bool World)
    {
        const uint32 Dye = World ? ForgedLight : Reflection;
        const double Width = World ? 512. : 431.;
        Vista.Block({1441., 0., -39.}, {1061., 1731., 26.}, Slate);
        for (int I = 0; I < 12; ++I)
        {
            const V P(498. + I * 133., 0., -9.);
            for (int J = -6; J <= 6; ++J)
                Terra::Paver(Vista, P + Right * (158. * J + (I % 2) * 73.), 65.9, 78.4,
                             Slate.Shade(.88 + .091 * cos(I * 3. + J)));
            for (int S : {-1, 1})
                Vista.Block(P + V(0., S * 274., .73), {66., 2.3, .61}, Forging::Brass);
        }
        V Beam(1097., 0., World ? 451. : 456.);
        for (int S : {-1, 1})
        {
            // Dim outside wheels support the upper beam and interlock with
            // the larger toothed wheels mounted on the bearing housings.
            Gear({1571., S * 743., 181.}, 316., 36, Dye);
            Gear({1017., S * (Width + 121.), 191.}, World ? 216. : 191., 24, Dye, true);
            V Bearing(832., S * Width, -14.);
            Vista.Loft({{Bearing, 124., 86.},
                        {Bearing + Up * 83., 81., 73.},
                        {Bearing + Up * 316., 53., 49.},
                        {Bearing + Up * 457., 81., 79.}},
                       Finish(Grain::Iron, World ? 0x514e67 : 0x536784), 18, false, .055);
            // The axle housings flare into oval feet. A circular band
            // through the flared skirt would leave only two gold slivers.
            Terra::Paver(Vista, Bearing + Up * 17., 151., 99., Slate);
            Vista.Loft({{Bearing + Up * 16., 141., 101.}, {Bearing + Up * 31., 122., 92.}}, Bronze, 14);
            Vista.Loft({{Bearing + Up * 31., 122., 92.}, {Bearing + Up * 35., 119., 89.}}, Forging::Brass, 14);
            for (int I = 1; I < 4; ++I)
            {
                V B = Bearing + Up * (31. + 114. * I);
                const double R = 91. - 5. * I;
                Forging::Turn(Vista, Up, {{-3., R - 7., .6, Iron}, {0., R, 1.2, Gilt},
                                           {3., R, 1., Gilt}, {5., R - 2., .78, Bronze},
                                           {13., R - 2., 1., Bronze}, {15., R, 1., Gilt},
                                           {18., R, 1.21, Gilt}, {21., R - 7., .65, Iron}}, B);
            }
            for (int K = -2; K <= 2; ++K)
            {
                const double Angle = .5236 * K;
                const V Foot = Bearing + V(-119. * cos(Angle), 86. * sin(Angle), 34.);
                const V Cap = Bearing + V(-77. * cos(Angle), 68. * sin(Angle), 139.);
                Vista.Stem(Foot, Cap, 6.3, 4., Forging::Brass, 12, true);
                const V Out(-cos(Angle), sin(Angle), 0.);
                Vista.Stem(Cap, Bearing + Out * 65. + Up * 269., 4., 2.8, Bronze, 10, true);
                Vista.Oval(Bearing + Out * 85. + Up * 154., {5., 5., 5.}, Gilt, 8, true);
                Vista.Stem(Foot + Up * 1., Foot + Up * 14., 10., 8., Forging::Brass);
            }
            const V Hub = Bearing + V(-78., 0., 244.);
            Halo(Vista, Hub, 43., 4., Bronze);
            Halo(Vista, Hub + Front, 46., 1.3, Gilt);
            Jewel(Vista, Hub, 36., Dye);
        }
        for (int S : {-1, 1})
        {
            V A = Beam - Up * (S < 0 ? 231. : 0.);
            Vista.Stem(A - Right * Width, A + Right * Width, 43., 43., S < 0 ? Bronze : Iron, 32, true);
            for (int J = -12; J <= 12; ++J)
            {
                V B = A + Right * J * 31.;
                Vista.Stem(B - Right * 4., B + Right * 4., 47., 47., J % 4 ? Forging::Brass : Gilt, 19, true);
            }
        }
        for (int I = -28; I <= 28; ++I)
        {
            V B = Beam + Right * I * 13.7 + Front * 37.;
            const uint32 Cord = World ? Extractors[(I + 30) % 6] : I % 3 ? Reflection : Memory;
            V Heddle = B + V(I % 2 ? 24. : -46., 0., -126. + 26. * sin(I * .16 + Sub));
            Vista.Stem(B, Heddle, 1.54, 1.54, Thread(Cord, .39), 6);
            Vista.Stem(Heddle, B - Up * 228., 1.54, 1.54, Thread(Cord, .31), 6);
            if (I % 2 == 0)
            {
                Vista.Block(Heddle, {6., 4., 34.}, Forging::Brass);
                Vista.Block(Heddle + Front * 7., {1., 2., 7.}, Thread(EchoGlass, .67));
            }
            if (World || Sub == 2)
                Vista.Stem(B, B + V(132., I * 11., 341.), 1.83, 1.83, Thread(Cord, .67), 7);
        }
        if (World || Sub != 1)
            Shuttle(Vista, Beam + V(-166., World ? 0. : -183., -112.), World ? 351. : 229., Dye);
        Light(Beam + V(-231., 0., -117.), 611., 297., Dye, .24);
    }

    void Architect()
    {
        Vault(0x28497f, 0x181837, 0x67aed5);
        Causeway(0x626d91, 0x2f3955, Forging::Brass, Thread(Memory));
        Engine(false);
        if (Sub == 5)
        {
            const V Seat(712., 47., 28.);
            Terra::Paver(Vista, Seat - Up * 30., 84., 121., Slate);
            Terra::Paver(Vista, Seat - Up * 22., 76., 107., Forging::Brass);
            const Finish Walnut(Grain::Wood, 0x543044, .76, 0., .11), Ormolu(Grain::Gold, 0xc58a54, .38, -1, .14);
            const Finish Velvet = Finish(0x783b86, .89, .0, .21).Woven(Grain::CutVelvet, 1.f, .45f);
            Terra::Paver(Vista, Seat - Up * 16., 67., 91., Walnut);
            Vista.Block(Seat, {54., 81., 22.}, Walnut);
            Terra::Paver(Vista, Seat + Up * 19., 61., 78., Bronze);
            Vista.Oval(Seat + Up * 29., {67., 76., 13.}, Velvet.Shade(1.35), 32, true);
            Vista.Stem(Seat + V(-60., -69., 25.), Seat + V(-60., 69., 25.), 1.7, 1.7, Ormolu, 12);
            Vista.Block(Seat + V(31., 0., 78.), {12., 69., 87.}, Walnut);
            TuftedBack(Seat + V(16., 0., 28.), Velvet.Shade(1.84), Ormolu, .8, 172., 0.);
            const V Crest = Seat + V(3., 0., 128.);
            Vista.Stem(Crest - Front * 8., Crest, 31., 32., Forging::Oxide, 36);
            Halo(Vista, Crest, 33., 2.1, Bronze);
            Compass(Crest, 26., 0xe09a53);
            for (int S : {-1, 1})
            {
                const V A = Seat + Right * S * 71.;
                const V Rail = A + Front * 54.;
                const V Post = A + V(21., 0., 176.);
                Vista.Block(A + Up * 13., {62., 9., 34.}, Walnut);
                Vista.Stem(Rail - Up * 11., Rail + Up * 66., 9., 7., Bronze, 14);
                Vista.Stem(Rail + Up * 62., A + Up * 62. - Front * 38., 10., 9., Velvet, 20);
                Vista.Stem(Rail + Up * 29., Rail + Up * 48., 9., 11., Forging::BlueSteel, 20);
                Vista.Stem(Rail + Up * 42., Rail + Up * 49., 12., 11., Ormolu, 20);
                Vista.Stem(Rail + Up * 64., Rail + Up * 64. + Front * 13., 14., 12., Ormolu, 24);
                Vista.Oval(Rail + Up * 64. + Front * 14., {4., 8., 8.}, Jade, 16, true);
                Vista.Stem(Rail + Up * 69., A + Up * 69. - Front * 38., 4., 3., Ormolu, 9);
                for (double H : {-14., 19., 53.})
                    Vista.Stem(Rail + Up * H, Rail + Up * (H + 6.), 10.3, 10.8, Ormolu, 13);
                Vista.Stem(Rail + Up * 62., Rail + Up * 76., 11., 6., Bronze, 12);
                Vista.Oval(Rail + Up * 77., {6.3, 6.3, 8.4}, Ormolu, 9, true);
                Vista.Stem(A + V(21., 0., 0.), Post, 9., 6., Bronze, 14);
                Vista.Stem(A + V(12., -S * 11., 29.), Post + V(-9., -S * 11., -10.), 2., 2., Ormolu);
                Vista.Stem(Post, Crest + V(5., 0., 52.), 6., 5., Ormolu, 18);
                Vista.Stem(Post + Front * 10., Crest + V(0., 0., 43.), 4., 3., Forging::BlueSteel, 16);
                Vista.Stem(Post + Front * 10., Post + Front * 10. - Up * 152., 3., 3., Ormolu, 14);
                Vista.Stem(Post, Post + Up * 9., 9., 7., Bronze, 12);
                Vista.Stem(Post + Up * 8., Post + Up * 23., 7., .7, Ormolu, 12);
                const V Apron = Seat + V(-55., 44. * S, -6.);
                Vista.Stem(Apron, Apron - Right * (44. * S), 2.3, 2.3, Bronze);
            }
            Vista.Oval(Seat + V(-57., 0., -6.), {5., 11., 8.}, Bronze, 9, true);
        }
        for (int S : {-1, 1})
            Spool(Ground, {237., S * 481., 27.}, 57., 158., S > 0 ? Reflection : Memory);
        DustLight(Memory);
    }

    void Constellation()
    {
        Vault(0x215898, 0x12163c, 0x5182ef, 1471);
        Causeway(0x615a83, 0x283151, Forging::Steel, Thread(EchoGlass));
        // The North Star, held above a broad starlit ribbon.
        const V Pole = NorthStar;
        Star(Pole, Sub == 5 ? 107. : 76., Thread(EchoGlass, 1.85));
        for (double R : {89., 97., 151.})
            Halo(Vista, Pole, R, 1.46, R < 91. ? Gilt : Thread(Reflection, .62));
        for (int S : {-1, 1})
        {
            for (int J = 0; J < 4; ++J)
            {
                V Prev = Pole;
                for (int I = 0; I < 10; ++I)
                {
                    V B(1984. - I * 53., S * (179. + 137. * I), 217. + J * 73. - 41. * I + Pick(-103., 119.));
                    if (J % 2)
                        B.Z += 173.;
                    Star(B, Pick(8., 24.), Thread(I % 3 ? EchoGlass : Memory, 1.21));
                    Vista.Stem(Prev, B, 1.48, 1.48, Thread(Reflection, .79), 6);
                    if (I % 4 == 0)
                        Halo(Vista, B, 27., 1., Forging::Steel);
                    Prev = B;
                }
            }
            Needle(Ground, {238., S * 489., -12.}, 248. + 27. * S, EchoGlass);
            for (int I = 0; I < 7; ++I)
            {
                V A(63. + I * 47., S * (394. + 41. * I), -9.);
                V Tip = A + V(-7., S * 57., Pick(63., 169.));
                Crystal(Ground, A, Tip, 29., Finish(Grain::Crystal, 0x4a5e91), Thread(Reflection), true);
            }
        }
        Sweep(Reflection, EchoGlass, 1731., 303., 613., 4);
        // For its scene, the same compass lies under the traveller's feet
        // and in the sky. Its long point leads out along a causeway of
        // dark glass.
        if (Around)
        {
            const V Dial = NorthDial - Up * 1.14;
            Ground.Stem(Dial - Up * 8., Dial, 192., 189., Finish(0x263765, .39, .23), 88);
            for (double R : {65., 149., 173., 185.})
                Ground.Patch(121, 2, [&](int I, int J) -> Mesh::PatchSample {
                    const double A = I * Circle / 120.;
                    return {Dial + V(cos(A), sin(A), 0.) * (R + 2.6 * J) + Up * .49, Up, R == 173. ? Gilt : Forging::Steel};
                });
            for (int I = 0; I < 64; ++I)
            {
                const double A = I * Circle / 64.;
                V D(cos(A), sin(A), 0.), N(-D.Y, D.X, 0.);
                Ground.Block(Dial + D * 161. + Up * .6, {I % 4 ? 3. : 8., 1.2, .43}, Gilt, D.Rotation());
                if (I % 8) continue;
                const V Tip = Dial + D * (I % 16 ? 83. : 143.) + Up * .93;
                for (int S : {-1, 1})
                    Ground.Tri(Dial + Up, Dial + N * (S * 21.) + D * 34. + Up, Tip, S > 0 ? Forging::Steel : Thread(Reflection, .41), Up);
            }
            for (int I = 0; I < 14; ++I)
            {
                double Span = 374. - 14. * I;
                V StoneAt(529. + 136. * I, 0., -8. + 4. * I);
                Vista.Block(StoneAt - Up * 45., {66., Span, 43.}, Obsidian);
                Terra::Paver(Vista, StoneAt, 67., Span, Finish(0x293964, .51, .16));
                for (int S : {-1, 1})
                {
                    V Edge = StoneAt + Right * (S * (Span - 19.));
                    Vista.Block(Edge, {67., 2., 1.6}, Forging::Steel);
                    if (I % 2) continue;
                    V Tip = Edge + V(-9., S * 48., 213. - 9. * I + S * 38.);
                    Crystal(Vista, Edge, Tip, 37., 0x365296, Thread(Reflection), true);
                    Star(Tip, 11., Thread(EchoGlass, 1.25));
                }
            }
        }
        DustLight(EchoGlass);
    }

    void Design()
    {
        Vault(0x47669f, 0x1c2148, 0x825add, 784);
        Causeway(0x746782, 0x3d405e, Gilt, Thread(ForgedLight));
        V Center(1274., 0., 274.);
        Compass(Center, 123., ForgedLight);
        for (int I = 0; I < 12; ++I)
        {
            double A = Circle * I / 12.;
            V N(0., cos(A), sin(A));
            V C = Center + N * 169. + Front * 17.;
            Halo(Vista, C, 171., 2.3, I % 2 ? Thread(Reflection, .67) : Forging::Brass);
            Star(C, 13., Thread(I % 2 ? EchoGlass : Memory, 1.34));
            if (I % 2 == 0)
                Halo(Vista, C, 37., 1.6, Gilt);
        }
        for (int S : {-1, 1})
        {
            Frame({1181., S * 821., -151.}, 151., 573., false, ForgedLight);
            Vista.Stem({791., S * 581., -68.}, {791., S * 581., 217.}, 39., 21., Iron, 13);
            Gear({787., S * 581., 221.}, 219., 28, Reflection);
            Needle(Ground, {213., S * 449., -5.}, 281., ForgedLight);
        }
        if (Sub >= 4)
            Sweep(Reflection, ForgedLight, 932., 76., 391., 5);
        DustLight(CondensedEmber);
    }

    void LastShuttle()
    {
        Vault(0x634277, 0x191435, 0x6759b1, 627);
        Causeway(0x726480, 0x372949, Gilt, Thread(CondensedEmber));
        const V C(937., Sub == 1 ? -193. : Sub == 2 ? 166. : 23., 304.);
        for (int I = -16; I <= 16; ++I)
        {
            V A = C + V(87., -179., 4.31 * I);
            auto Wake = [&](double T) {
                return A + V(331. * T, -1321. * T, T * I * 19. + 73. * sin(T * 7. + I * .11) * T);
            };
            Stroke(Vista, Wake, Thread(I % 4 ? CondensedEmber : PurifiedVoid, .64), I % 3 ? 2. : 3.51, 74,
                   true);
        }
        Shuttle(Vista, C, Sub == 4 ? 503. : 379., ForgedLight);
        for (int S : {-1, 1})
        {
            V P(719., S * 591., -174.);
            Frame(P, 163., 634., false, Memory);
            for (int I = 0; I < 4; ++I)
            {
                V A(914. + 213. * I, S * 451., 139. - I * 3.);
                Vista.Stem(A - Up * 279., A, 21., 16., Forging::BlueSteel, 20, true);
                Gear(A, 131. - I * 13., 16, ForgedLight);
            }
            Spool(Ground, {281., S * 519., 29.}, 63., 161., S < 0 ? CondensedEmber : VoidEssence);
        }
        DustLight(CondensedEmber, Sub == 3 ? C + V(-17., 521., -17.) : V::ZeroVector);
    }

    void Seam()
    {
        Vault(0x734873, 0x181437, 0xac678c, 681);
        Causeway(0x69556d, 0x372947, Gilt, Thread(ForgedLight));
        V Center(1317., 0., 181.);
        for (int S : {-1, 1})
        {
            // Tension pulls alternating notches open along the split.
            // One cloth is warm and solid. The far side is still forming.
            Finish Dye = S < 0 ? Finish(0x754449) : Finish(0x3a285d);
            uint32 Cord = S < 0 ? Ember : PurifiedVoid;
            auto Field = [&](double T, double U) {
                double Flutter = sin(U * 41.) + sin(U * 17.);
                double Depth = 117. * cos(11. * T + 1.6 * U) + 27. * cos(42. * T + 5. * U);
                double Gap = (34. + 14. * Flutter) * (1. - T);
                return Center + V(Depth + 67. * T, S * (1191. * T + Gap), -583. + 1281. * U);
            };
            Vista.Cloth([&](double I, double J) { return Field(S > 0 ? I / 77. : 1. - I / 77., J / 67.); },
                        77, 67, Dye.Woven(Grain::Canvas, 2.6f));
            for (int I = 0; I < 37; ++I)
            {
                auto WeftLine = [&](double T) { return Field(T, I / 36.) + Front * 9.; };
                Stroke(Vista, WeftLine, Thread(Cord, I % 3 ? .19 : .31), I % 4 ? 1.1 : 3.3, 84, true);
            }
            auto RidgeLine = [&](double T) { return Field(.001, T) + Front * 16.; };
            Stroke(Vista, RidgeLine, Thread(Cord, 1.06), 7., 134);
            for (int J = 0; J < 12; ++J)
            {
                V A = Center + V(-231., S * 73., -361. + J * 87.);
                V B = A + V(6., -S * 146., 53.);
                Halo(Vista, A, 12., 2.33, Bronze);
                Vista.Stem(A, B, 3.2, 3.2, Thread(ForgedLight, .68), 8);
            }
            Needle(Ground, {231., S * 472., -7.}, 286., Cord);
            Light({924., S * 381., 217.}, 593., 511., Cord, .24);
        }
        Vista.Stem(Center - Up * 611., Center + Up * 661., Sub == 1 ? 2. : 4.5, 5., Thread(EchoGlass, .91), 11);
        Light(Center + Front * 286., 151., 796., ForgedLight, .23);
        DustLight(EmberEcho);
    }

    void WorldLoom()
    {
        Vault(0x655293, 0x1b1535, 0x6e5fcb, 473);
        Causeway(0x746580, 0x372f54, Gilt, Thread(ForgedLight));
        Engine(true);
        for (int S : {-1, 1})
        {
            for (int J = 0; J < 3; ++J)
            {
                V P(497. + J * 137., S * (634. + 89. * J), 13.);
                Spool(Vista, P, 71., 319. + J * 93., Extractors[2 * J + (S > 0 ? 1 : 0)]);
            }
            Needle(Ground, {209., S * 443., -13.}, 273., WovenReality);
            if (Sub == 2 || Sub == 4)
                Spool(Ground, {57., S * 551., 31.}, 67., 183., S > 0 ? Ember : Memory);
        }
        Sweep(ForgedLight, Reflection, 941., 173., 314., 8);
        DustLight(ForgedLight);
    }

    void Origin()
    {
        Vault(0x265975, 0x161735, 0x5399ae, 637);
        Causeway(0x766782, 0x2f3251, Gilt, Thread(ForgedLight));
        // Paired fine wires let into the stone, with the same six crossings
        // as the spindle above. Leave a dark groove on either side of each.
        for (double R : {156., 166., 184.})
            for (int I = 0; I < 180; ++I)
            {
                auto Edge = [&](int K, double W, double Z) {
                    const double A = Circle * K / 180.;
                    const double D = R + W + (R == 166. ? 6. * cos(6. * A) : 0.);
                    return V(D * cos(A), D * sin(A), Z);
                };
                auto Wire = [&](double W, double Z, Finish Metal) {
                    Ground.Quad(Edge(I, -W, Z), Edge(I, W, Z), Edge(I + 1, W, Z), Edge(I + 1, -W, Z), Metal, Up);
                };
                Wire(1.75, -2.82, Obsidian);
                Wire(I % 30 == 0 ? 1.32 : .72, -2.65, Gilt.Shade(.63 + .21 * sin(I * .31)));
            }
        const V C = OriginHalo - Front * 216.;
        const Finish Gold = Thread(ForgedLight, 1.13);
        // Six colors cross the halo. At the center only one thread leaves
        // the weave. No machinery obscures the beginning or end of it.
        for (int I = 0; I < 6; ++I)
        {
            double A = Circle * I / 6. + .29;
            uint32 Hue = Extractors[I];
            for (int J = -2; J <= 2; ++J)
            {
                auto Ribbon = [&](double T) {
                    double B = A + 1.61 * T + J * .037;
                    double R = 3850. * T * T;
                    return C + V(28. * I - 6. * J, R * cos(B), R * sin(B) * .58);
                };
                Stroke(Vista, Ribbon, Thread(Hue, J ? .32 : .67), J ? 1.33 : 3.19, 144, true);
            }
        }
        const V Crown = OriginHalo;
        for (double R : {191., 211., 237.})
            Halo(Vista, Crown, R, R == 211. ? 4.76 : 2.3, R == 211. ? Forging::Brass : Gilt);
        for (int I = 0; I < 56; ++I)
        {
            double A = Circle * I / 56.;
            V N(0., cos(A), sin(A));
            Vista.Stem(Crown + N * 223., Crown + N * (I % 4 ? 237. : 264.), 2.51, .76, Gilt, 7);
            if (I % 7 == 0)
                Star(Crown + N * 237., 19., Gold);
        }
        // The single thread thins through the fighting plane. It stays
        // visible above the halo and where it re-enters the causeway.
        Vista.Patch(3, 23, [&](int I, int J) -> Mesh::PatchSample {
            const double Z = J * 42. - 267.;
            const double Attenuation = FMath::SmoothStep(87., 174., FMath::Abs(Z - 91.));
            const V Point(Crown.X, Crown.Y + (1. - I) * (1.73 + Attenuation * 1.39), Z);
            return {Point, Front, Mix(0x668f9b, Gold, .09 + .91 * Attenuation)};
        });
        Disc(Crown, Sub == 1 ? 18. : 41., ForgedLight);
        Star(Crown + Front * 17., 93., Thread(EchoGlass, 1.67));
        Light(Crown + Front * 37., 79., 671., CondensedEmber, .24);
        for (int S : {-1, 1})
        {
            Needle(Ground, {233., S * 473., -9.}, 276., ForgedLight);
            for (int I = 0; I < 4; ++I)
            {
                V P(791. + 227. * I, S * (657. + 101. * I), -181.);
                Needle(Vista, P, 371. + S * 46. + I * 54., Extractors[(I + 3 + (S > 0)) % 6]);
            }
        }
        Sweep(ForgedLight, WovenReality, 979., 127., -113., 5);
        // Its scene has one shallow stair per pattern. Six tall ribs, one
        // for each colour in the halo, throw their shadows over the way.
        if (Around)
        {
            Ridge(3270., -37., 570., 0x181738, 0x306583, 1.e5, 1800.);
            for (int I = 0; I < 28; ++I)
            {
                const V Step(480. + 32. * I, 0., -6. + 3.9 * I);
                const double Width = 391. - 144. * sin(UE_DOUBLE_PI * I / 27.);
                Vista.Block(Step - Up * 98., {16., Width, 97.}, Obsidian);
                Terra::Paver(Vista, Step, 15.94, Width, Mix(Iron, Bronze, .19 + .09 * sin(I * 1.9)));
                Vista.Block(Step + Front * 15.6, {1.43, Width, .95}, Forging::Brass);
                for (int S : {-1, 1})
                {
                    const V Edge = Step + Right * (S * (Width - 19.));
                    Vista.Block(Edge, {11., 8., .62}, Gold);
                    Vista.Block(Edge + Right * (S * 18.) - Up * 32., {16., 4., 35.}, Forging::Brass);
                }
            }
            for (int I = 0; I < 6; ++I)
            {
                const double Sign = I % 2 ? 1. : -1.;
                const V A(512. + 367. * (I / 2), Sign * (477. - 47. * (I / 2)), -362.);
                const V B = A + V(33., Sign * 119., 1024. - 179. * (I / 2));
                const Finish Yarn = Thread(Extractors[I], .91);
                Vista.Loft({{A, 104., 97.}, {A + Up * 386., 72., 83.}, {A + Up * 443., 48., 71.},
                            {B - Up * 56., 29., 41.}, {B, 8., 7.}}, Iron, 16, false, .3);
                for (double H : {361., 374., 418.})
                    Vista.Stem(A + Up * H, A + Up * (H + 7.), 86., 84., H == 374. ? Yarn : Forging::Brass, 16);
                for (int S : {-1, 1})
                {
                    V Foot = A + V(-63., S * 43., 387.);
                    Vista.Stem(Foot, B, 9., 2., Gilt, 8);
                    Vista.Stem(Foot - Right * (Sign * 91.), B, 3., 1., Yarn, 6);
                }
                Jewel(Vista, B, 22., Extractors[I]);
                Vista.HornCurve(B, B + V(119., -Sign * 155., 206.), B + V(68., -Sign * 249., 183.), 14., Gilt);
            }
        }
        DustLight(ForgedLight);
    }
};
} // namespace

void LoomShuttle(Mesh &Part, uint32 Dye)
{
    Mesh Mist(false);
    TGuardValue<bool> Facets(Part.KeepFacets, true);
    Loom Tool{{Part, Part, Part, Mist, 0, 0, FRandomStream(1)}};
    Tool.Around = true;
    Tool.Shuttle(Part, V::ZeroVector, 160., Dye);
}

void LoomWheel(Mesh &Part, uint32 Dye)
{
    Mesh Mist(false);
    TGuardValue<bool> Facets(Part.KeepFacets, true);
    Loom Tool{{Part, Part, Part, Mist, 0, 0, FRandomStream(1)}};
    Tool.Gear(V::ZeroVector, 211., 36, Dye, true);
}

uint32 LoomSpindle(Mesh &Part, int Extractor)
{
    Mesh Mist(false);
    TGuardValue<bool> Facets(Part.KeepFacets, true);
    Loom Tool{{Part, Part, Part, Mist, 0, 0, FRandomStream(17 + Extractor)}};
    Tool.Spool(Part, V::ZeroVector, 72., 177., Extractors[Extractor]);
    return Extractors[Extractor];
}

bool Weaving(Scene &Location)
{
    TGuardValue<bool> Road(Location.Ground.KeepFacets, true);
    TGuardValue<bool> Scenery(Location.Vista.KeepFacets, true);
    Loom Atlas{Location};
    switch (Location.Zone)
    {
    case 31:
        Atlas.Wastes();
        break;
    case 32:
        Atlas.Hollow();
        break;
    case 33:
        Atlas.Weft();
        break;
    case 34:
        Atlas.Wilds();
        break;
    case 35:
        Atlas.Edge();
        break;
    case 36:
        Atlas.Run();
        break;
    case 37:
        Atlas.Gate();
        break;
    case 38:
        Atlas.Frontier();
        break;
    case 39:
        Atlas.Reaches();
        break;
    case 40:
        Atlas.Ends();
        break;
    case 41:
        Atlas.Fates();
        break;
    case 42:
        Atlas.Unravel();
        break;
    case 43:
        Atlas.Blueprint();
        break;
    case 44:
        Atlas.Architect();
        break;
    case 45:
        Atlas.Constellation();
        break;
    case 46:
        Atlas.Design();
        break;
    case 47:
        Atlas.LastShuttle();
        break;
    case 48:
        Atlas.Seam();
        break;
    case 49:
        Atlas.WorldLoom();
        break;
    case 50:
        Atlas.Origin();
        break;
    default:
        return false;
    }
    return true;
}
} // namespace Meadow::Country

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestLoomSurfaceTest, "Quest.Environment.LoomSurfaces",
                                EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestLoomSurfaceTest::RunTest(const FString &Parameters)
{
    using namespace Meadow;
    auto *Part = NewObject<UProceduralMeshComponent>();
    for (int Zone = 31; Zone <= 50; ++Zone)
        for (int Sub = 1; Sub <= 5; ++Sub)
        {
            const FString Place = FString::Printf(TEXT("Loom %d.%d"), Zone, Sub);
            Mesh Ground(false), Vista(false), Dust(false), Mist(false);
            DriftCue Weather;
            if (!TestTrue(Place, Country::Build(Ground, Vista, Dust, Mist, Zone, Sub, &Weather)))
                return false;
            TestTrue(Place + TEXT(" flurry and glints"), Weather.Layer == DriftLayer::Loom &&
                     Weather.FirstCount == 88 && Weather.First.A == 1.22f &&
                     Weather.SecondCount == 47 && Weather.Second.A == 1.12f);
            const bool Impact = Zone == 47 && Sub == 3;
            TestEqual(Place + TEXT(" shards"), Weather.Shards, Impact ? 71 : 0);
            if (Impact)
                TestTrue(Place + TEXT(" shuttle"), Weather.Shuttle.Equals(V(920, 544, 287)) &&
                         Weather.ShardColor.Equals(DriftCue::Paint(Country::Thread(Country::ForgedLight))));
            TestEqual(Place + TEXT(" crystals"), Weather.Crystals.Count, Zone == 42 ? 56 : 0);
            TestEqual(Place + TEXT(" no baked lights"), Dust.FirstVertex(), 0);

            int32 Faces = 0;
            for (Mesh *Layer : {&Ground, &Vista})
            {
                const bool Road = Layer == &Ground;
                const FString Name = Place + (Road ? TEXT(" ground") : TEXT(" vista"));
                Layer->Apply(Part, nullptr);
                const auto *Section = Part->GetProcMeshSection(0);
                if (!TestNotNull(Name, Section))
                    return false;
                Faces += Section->ProcIndexBuffer.Num() / 3;
                TSet<Grain> Found;
                int32 Wrong = 0;
                for (const auto &P : Section->ProcVertexBuffer)
                {
                    const Grain Role = Grain(P.Color.A);
                    if (Role == Grain::Painted)
                    {
                        // The red seams on the roots in zone 32 are bark, not light.
                        // Other vistas can also have faint lines and sky art.
                        Wrong += P.UV0.Y > .15 || ((Road || Zone == 32) && P.UV1.X <= .3);
                        continue;
                    }
                    Found.Add(Role);
                    Wrong += Role >= Grain::Count || P.UV1.Y >= 0. ||
                             (Profile(Role).Metal > .5f) != (P.UV0.Y > .5);
                }
                TestEqual(Name + TEXT(" unexpected paint or incorrect surface channels"), Wrong, 0);
                auto Require = [&](std::initializer_list<Grain> Roles) {
                    for (Grain Role : Roles)
                        TestTrue(FString::Printf(TEXT("%s carries finish %d"), *Name, int32(Role)),
                                 Found.Contains(Role));
                };
                if (Road && Zone == 32)
                    Require({Grain::Soil, Grain::Rock, Grain::Crystal});
                if (Road && Zone == 35)
                    Require({Grain::Stone, Grain::Steel});
                if (Road && Zone == 37)
                    Require({Grain::Canvas, Grain::Braid, Grain::Wood, Grain::Bronze, Grain::WornSteel});
                if (Road && (Zone == 36 || Zone == 38 || Zone == 40 || Zone == 44 || Zone == 47))
                    Require({Grain::Cord, Grain::Bronze, Grain::Gold});
                if (!Road && Zone == 37)
                    Require({Grain::Iron, Grain::Stone, Grain::Gold});
                if (!Road && Zone == 43 && Sub == 3)
                    Require({Grain::Iron, Grain::Steel});
                if (!Road && Zone == 44 && Sub == 5)
                    Require({Grain::CutVelvet, Grain::Wood, Grain::Gold, Grain::Bronze});
                if (!Road && Zone == 49)
                    Require({Grain::Stone, Grain::Iron, Grain::Bronze, Grain::Gold, Grain::Cord});
            }
            // Naming the metal used to turn large spindles into 44-sided cylinders.
            if (Zone == 49 && Sub == 1)
                TestTrue(FString::Printf(TEXT("%s has %d faces (limit 108383)"), *Place, Faces), Faces <= 108383);
        }
    return true;
}
#endif

#include "QuestShore.h"
#include "GameplayAssets.h"
#include "FishingKit.h"
#include "Forging.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "QuestLandscapeBrush.h"

namespace Meadow::Country
{
V FishingGrid::Point(int I, int J)
{
    // The bottom ray hits the water at X = -462.5 cm. Continue the grid
    // towards the camera to -484.6 without moving the original shoreline.
    const double T = (I - Foreground) / 108.;
    const double X = -398. + 1928. * T + 1261. * T * T;
    const double Y = (J - Rows / 2) * (.0068 * (X + 1550.));
    return V(X, Y, -30.);
}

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

void Sailing(Mesh &Water, double Time)
{
    const Finish Canvas(0x793c60, .86, 0, .29), Hull(Grain::Wood, 0x452b44);
    const double Lift = 3.1 * sin(2.46 * Time) + 1.1 * sin(3.45 * Time);
    const V Base(938, 558 + 5.1 * sin(1.5 * Time), -31. + Lift);
    const double Roll = .029 * sin(Time * 2.46 - 1.);
    auto Frame = [&](double X, double Y, double Z) {
        return Base + V(X, Y - Roll * Z, Z + Roll * Y) * .83;
    };
    // Carve the gunwale and the raised forecastle into the same flowing
    // cross section. One side and the narrow deck are visible from the
    // pier. The moving boat uses fewer vertices than a closed radial loft.
    const Finish Rail(Grain::Bronze, 0xe3a458, -1, -1, .13);
    const Finish Rope(Grain::Cord, 0xcb9262), Pane(Grain::Crystal, 0xffab63, .22, 0., 1.47);
    // Undo the boat's roll and translation in the texture coordinates.
    // Hull planks run fore to aft, spars along their own axes.
    auto Rest = [&](V P) {
        const V Q = P - Base;
        const double Scale = 1. / (1. + Roll * Roll);
        return V(Q.X, (Q.Y + Roll * Q.Z) * Scale, (Q.Z - Roll * Q.Y) * Scale);
    };
    const int32 Planks = Water.FirstVertex();
    Water.Patch(27, 8, [&](int I, int J) -> Mesh::PatchSample {
        constexpr double Beam[] = {13., 22., 31., 34., 34., 35., 36., -8.};
        constexpr double Run[] = {92., 128., 147., 157., 162., 171., 174., 174.};
        constexpr double Height[] = {-19., 1., 11., 24., 28., 31., 36., 36.};
        const double U = 1. - I / 13., Edge = FMath::Abs(U);
        const double Sweep = FMath::SmoothStep(.51, 1., Edge);
        const double Z = Height[J] + Sweep * (U < 0. ? 21. : 27.);
        const V P = Frame(-Beam[J] * (1. - .71 * Sweep), Run[J] * U, Z);
        const V N = J == 7 ? Up : V(-1., U * Sweep, J == 6 ? .61 : -.11).GetSafeNormal();
        const Finish Dye = J == 4 || J == 6 ? Rail : J == 2 ? Finish(Grain::Wood, 0x814b52) : Hull;
        return {P, N, Dye.Shade(1. - .34 * Sweep)};
    });
    for (int I = -6; I <= 6; ++I)
    {
        const double Y = I * 19.;
        Water.Stem(Frame(-35., Y, 20.), Frame(-37., Y, 36.), 1.8, 1.5, Hull.Shade(1.7), 8, true);
        Water.Stem(Frame(-37., Y, 35.), Frame(-37., Y, 38.), 2., 2., Rail, 8, true);
    }
    Water.Stem(Frame(0, -146, 41), Frame(0, -226, 86), 5., 2., Hull, 12, true);
    // The deckhouse has two warm windows and a copper weather roof.
    Water.Quad(Frame(-24., 101., 33.), Frame(-24., 167., 54.), Frame(-24., 157., 82.),
               Frame(-24., 104., 71.), Hull, Front);
    Water.Quad(Frame(-26., 93., 71.), Frame(-26., 172., 83.), Frame(-26., 148., 92.),
               Frame(-26., 114., 87.), Finish(Grain::Bronze, 0xab6370, .43, -1, .15), Front);
    Water.Stem(Frame(-27., 94., 72.), Frame(-27., 169., 83.), 1.8, 1.9, Rail, 5);
    for (int I : {114, 136})
    {
        const double Y = I, Z = I == 114 ? 52. : 58.;
        Water.Quad(Frame(-29., Y, Z), Frame(-29., Y + 12., Z + 3.), Frame(-29., Y + 12., Z + 16.),
                   Frame(-29., Y, Z + 13.), Pane, Front);
        Water.Stem(Frame(-30., Y + 6., Z + 1.), Frame(-30., Y + 6., Z + 15.), 1., 1., Hull, 6);
    }
    auto AlongHull = [&](int, V P) {
        const V Q = Rest(P);
        return V(Q.X, Q.Z, Q.Y);
    };
    Water.Pattern(Planks, AlongHull);
    for (int S : {-1, 1})
    {
        const double D = S * 62., H = S > 0 ? 167. : 222.;
        const V Peak = Frame(0, D, 30 + H);
        const int32 Mast = Water.FirstVertex();
        Water.Stem(Frame(0, D, 30), Peak, 5., 2.8, Hull, 12, true);
        Water.Pattern(Mast, [&](int, V P) { return Rest(P); });
        const int32 Yard = Water.FirstVertex();
        Water.Stem(Frame(0, D - 57, 30 + H * .8), Frame(0, D + 62, 30 + H * .9), 3., 2., Hull, 10, true);
        Water.Pattern(Yard, AlongHull);
        auto Sail = [&](double U, double T) {
            double Gust = 8. * sin(Time * 2.75 - T * .2 + S) + 5. * cos(1.7 * Time + U * .43);
            const double Fill = sin(T * UE_DOUBLE_PI / 19.);
            return Frame(-14. - (26. + Gust) * Fill, D + (U - 5.) * (11. - T * .18) - (31. + Gust) * Fill,
                         30 + H * (.8 + U * .01 - T * .035) + .36 * Gust * T / 18.);
        };
        // The cut, including the embroidered diamond, stays put through a
        // roll or gust. Use the boat's scale, without its animated frame.
        auto Cut = [H](double U, double T) {
            return V(0., (U - 5.) * (11. - T * .18), H * (U * .01 - T * .035)) * .83;
        };
        const int32 Panel = Water.FirstVertex();
        Water.Cloth(Sail, 10, 18, (S > 0 ? Canvas : Finish(0xb7857d, .89, 0, .26)).Woven(Grain::Canvas));
        Water.Pattern(Panel, [&](int I, V) { return Cut(I % 11, I / 11); });
        // Keep the cord axial in the resting boat, even as the mast rolls.
        const int32 Rigging = Water.FirstVertex();
        const V Foot = Frame(5, S * 174, 34);
        Water.Stem(Peak, Foot, 1.42, 1.42, Rope, 8, true);
        const V Line = (Rest(Foot) - Rest(Peak)).GetSafeNormal();
        V Across, Depth;
        Line.FindBestAxisVectors(Across, Depth);
        Water.Pattern(Rigging, [&](int, V P) {
            const V Q = Rest(P);
            return V(Q | Across, Q | Depth, Q | Line);
        });
        const int32 Pennant = Water.FirstVertex();
        Water.Tri(Peak, Peak - Up * 17, Peak - V(0, 51, 12 + 6.6 * sin(Time * 4. - S)),
                  Finish(0xed7547).Woven(Grain::WashedLinen), Front);
        Water.Pattern(Pennant, [&](int, V P) {
            return P == Peak ? V::ZeroVector : P == Peak - Up * 17 ? V(0, 0, -17) : V(0, -51, -12);
        });
        // A diamond in the centre of each sail billows with the canvas.
        auto Patch = [&](double U, double T) { return Sail(U, T) + Front * 2.6; };
        const Finish Hem = Finish(0xdca45d, .76, 0., .21).Woven(Grain::Braid);
        for (double T : {.3, 17.})
        {
            const int32 Border = Water.FirstVertex();
            Water.Patch(11, 2, [&](int I, int J) -> Mesh::PatchSample {
                return {Patch(I, T + J * .42), Front, Hem};
            });
            Water.Pattern(Border, [&](int K, V) { return Cut(K % 11, T + (K / 11) * .42); });
        }
        // Woven seams travel with the curved sail and sit under the
        // heraldry. These little strips follow its existing samples.
        const Finish Thread = Finish(S > 0 ? 0x562542 : 0x8c565d).Woven(Grain::Braid);
        for (double U : {1.47, 8.41})
        {
            const int32 Seam = Water.FirstVertex();
            // Run down the sail first, then left, so the braid faces the pier.
            Water.Patch(10, 2, [&](int I, int J) -> Mesh::PatchSample {
                return {Patch(U - J * .11, I * 1.82 + .66), Front, Thread};
            });
            Water.Pattern(Seam, [&](int K, V) { return Cut(U - (K / 10) * .11, (K % 10) * 1.82 + .66); });
        }
        for (int I = 4; I < 12; ++I)
        {
            double A = 2.7 - .65 * FMath::Abs(I - 8), B = 2.7 - .65 * FMath::Abs(I - 7);
            const V L = Patch(5 - A, I), R = Patch(5 + A, I), Next = Patch(5 + B, I + 1);
            const int32 Badge = Water.FirstVertex();
            Water.Quad(L, R, Next, Patch(5 - B, I + 1),
                       Finish(0xf4b766, .95, 0, .42).Woven(Grain::Canvas), Front);
            Water.Pattern(Badge, [&](int, V P) {
                if (P == L || P == R)
                    return Cut(P == L ? 5 - A : 5 + A, I);
                return Cut(P == Next ? 5 + B : 5 - B, I + 1);
            });
        }
        const V Crest = Patch(5., 8.) + Front * 2.6;
        for (int I : {-1, 1})
        {
            const V End = Patch(5., 8. + 2.7 * I) + Front * 2.2;
            const V Inner = FMath::Lerp(Crest, End, .61) + Front;
            const int32 Stitch = Water.FirstVertex();
            Water.Tri(Crest + Right * 7., End, Crest - Right * 7., Thread, Front);
            Water.Tri(Crest + Right * 3. + Front, Inner, Crest - Right * 3. + Front, Hem, Front);
            Water.Pattern(Stitch, [&](int, V P) {
                const V Center = Cut(5., 8.), Tip = Cut(5., 8. + 2.7 * I);
                if (P == End || P == Inner)
                    return P == End ? Tip : FMath::Lerp(Center, Tip, .61);
                return Center + Right * ((P - Crest) | Right);
            });
        }
    }
    const int32 Ports = Water.FirstVertex();
    for (int I = -4; I <= 4; ++I)
    {
        const double Y = I * 24., Z = 12. + FMath::Abs(I) * .8;
        Water.Quad(Frame(-35., Y - 3., Z), Frame(-35., Y + 3., Z), Frame(-35., Y + 3., Z + 7.),
                   Frame(-35., Y - 3., Z + 7.), I % 4 ? Pane : Rail, Front);
    }
    Water.Pattern(Ports, AlongHull);
    for (int I = 0; I < 24; ++I)
    {
        const double Wave = Time * .47 + I / 10.;
        const double T = Wave - floor(Wave);
        const double Shine = sin(T * UE_DOUBLE_PI);
        V A(Base.X - 27 - T * 83, Base.Y + sin(I * 1.61) * 118, -27.1);
        V L = Right * (Shine * (32 + 11 * sin(I)));
        const bool Lit = I % 4 == 0;
        if (Lit)
            A += V(-63. * T, -31. * T, .17);
        const Finish Gleam = Lit ? Finish(0xff974d, .83, .0, .69) : Finish(0xa6e4ee);
        Water.Quad(A - L, A + Front * 5., A + L, A - Front * 4.,
                   Mix(Finish(Grain::Water, 0x375584), Gleam, Shine * (Lit ? .57 : .66)), Up);
    }
}

Finish PierWood(const Fishery &Site)
{
    return Finish(Grain::Wood, Site.Kind == Coast::Bay || Site.Kind == Coast::Rift ? 0x81503a : 0x985c35);
}

// The wet harbour edge and the bit of jetty back on the road use the
// same timber. Keep the top at the original height under the boot soles.
void Boardwalk(Mesh &M, V End, double Length, Finish Dye, int Row)
{
    const double Key = 2.37 * Row + .72;
    const Finish Damp = Mix(Dye, 0x242c37, .47);
    const Finish Honey = Mix(Dye, 0xd5a46a, .44);
    M.Block(End - Up * 10.8 - Right * Length * .5, V(20., Length * .5, 7.2), Damp);
    const int32 Face = M.FirstVertex();
    M.Patch(9, 24, [&](int I, int J) -> Mesh::PatchSample {
        constexpr double Across[] = {-20., -19., -16., -9., 0., 9., 16., 19., 20.};
        const double U = Across[I];
        const double Y = -Length + J * Length / 23.;
        const bool Edge = I == 0 || I == 8;
        const bool Bevel = I == 1 || I == 7;
        const double Z = Edge ? -3.61 : Bevel ? -1.1 : J == 23 ? -.64 : 0.;
        const double Stain = FMath::SmoothStep(-91., -4., Y + 18. * sin(.062 * U + Key));
        const double Warmth = .29 + .24 * sin(.047 * Y + .19 * U + Key);
        Finish Teak = Mix(Mix(Dye, Honey, Warmth), Damp, Stain * .61);
        Teak.Roughness = .82 - .29 * Stain;
        const V Normal(Edge ? U * .14 : Bevel ? U * .035 : .031 * sin(U), .019 * sin(.047 * Y + Key), 1.);
        const double Grain = .96 + .084 * sin(Key + .012 * Y);
        const double Groove = Edge ? .22 : Bevel ? .68 : I == 2 || I == 6 ? 1.16 : Grain;
        return {End + V(U, Y, Z), Normal.GetSafeNormal(), Teak.Shade(Groove)};
    });
    M.AlongTimber(Face, Right);
    // A wrought strap folds over the exposed beam ends at each crosspiece.
    if (Row == -3)
        for (double Run : {37., Length * .63})
        {
            const V Seat = End - Right * Run - Up * 10.;
            M.Block(Seat + Front * 20., V(1.4, 9., 8.), Forging::BlueSteel);
            M.Block(Seat + Front * 13. + Up * 9., V(8., 9., 1.3), Forging::Temper);
            M.Stem(Seat + Front * 21., Seat + Front * 23., 3.6, 2.7, Forging::Brass, 10, true);
            M.Stem(Seat + Front * 10. + Up * 10., Seat + Front * 10. + Up * 12., 3.6, 2.7, Forging::Brass, 10, true);
        }
    M.Block(End - Up * 10.7 + Right * .33, V(19.91, .74, 8.6), Damp.Shade(.84));
    M.Block(End - Up * 1.34 + Right * .09, V(19.57, .87, .88), Honey.Shade(.87));
    M.Block(End - Up * 4.81 + Right * .13, V(20.03, .94, .72), Damp.Shade(.53));
    for (int I = 0; I < 12; ++I)
    {
        const double U = 15.4 * sin(I * 5.16 + Key);
        const double From = -Length * (.54 + .44 * cos(I * 1.36 + Key));
        const double To = FMath::Min(-38., From + 79. + 61. * sin(I + Key));
        if (To < From + 6.)
            continue;
        V Last = End + V(U, From, .18);
        for (int K = 1; K <= 6; ++K)
        {
            const double T = K / 6., Y = FMath::Lerp(From, To, T);
            const V Next = End + V(U + 1.4 * sin(T * 5.1 + Key) * T, Y, .18);
            const V Lip(1.76 * sin(T * UE_DOUBLE_PI), 0., 0.);
            M.Quad(Last, Last + V(.71, 0., 0.), Next + Lip, Next,
                   I % 3 == 0 ? Honey.Shade(1.08) : Dye.Shade(.57), Up);
            Last = Next;
        }
    }
    if (Row % 2 == 0)
    {
        const V Knot = End + V(7.4 * sin(Key), -Length * (.42 + .28 * sin(Key)), .32);
        M.Oval(Knot, V(3.3, 11., .36), Dye.Shade(.42), 10, true);
        for (int Side : {-1, 1})
            M.Tri(Knot + V(-4.4, 0., .07), Knot + V(3., 0., .13), Knot + Right * (24. * Side),
                  Dye.Shade(.67), Up);
    }
}

// Wrap a continuous line around the pile. Lay the weave out along the
// helix so it follows each turn, including the rise from one coil to the next.
void Lashing(Mesh &M, V Foot, double Radius, double Gauge, int Turns)
{
    const Finish Hemp(Grain::Cord, 0xd68544, -1, 0., .095);
    constexpr int PerTurn = 32, Sides = 8;
    const int32 Start = M.FirstVertex();
    // Follow the coil first so the face winding agrees with the radial normal.
    const int Along = PerTurn * Turns + 1;
    M.Patch(Along, Sides + 1, [&](int I, int J) -> Mesh::PatchSample {
        const double T = double(I) / PerTurn, A = T * Circle, B = J * Circle / Sides;
        const V Out(cos(A), sin(A), 0.);
        const V N = Out * cos(B) + Up * sin(B);
        const V P = Foot + Out * Radius + Up * (2.04 * Gauge * T);
        return {P + N * Gauge, N, Hemp.Shade(.79 + .21 * cos(B))};
    });
    M.Pattern(Start, [&](int K, V) {
        return V((K / Along) * Circle * Gauge / Sides, 0., (K % Along) * Circle * Radius / PerTurn);
    });
}

void Mooring(Mesh &Ground, V Post)
{
    const Finish Stave(Grain::Wood, 0x854933), End(Grain::Wood, 0xbc804a);
    Forging::Turn(Ground, Up, {{0, 19, .52, Stave}, {40, 18.1, .73, Stave}, {53, 17.7, 1., Stave},
                               {86, 16, 1., Stave}, {88, 14.8, 1., End}, {88, 11., .7, End},
                               {88.4, 10.2, 1., End}, {88.4, 7., .8, End}}, Post);
    Forging::Turn(Ground, Up, {{74, 16.8, .7, Forging::Oxide}, {75, 17.4, 1., Forging::Steel},
                               {76, 17.4, 1., Forging::BlueSteel}, {82, 17.3, 1., Forging::BlueSteel},
                               {83, 16.6, 1., Forging::Steel}}, Post);
    for (int I = 0; I < 6; ++I)
    {
        const V Out(cos(I * Circle / 6.), sin(I * Circle / 6.), 0.);
        const V Head = Post + Up * 79. + Out * 17.;
        Ground.Stem(Head, Head + Out * 1.6, 2., 1.4, Forging::Brass, 10, true);
    }
    Lashing(Ground, Post + Up * 55., 18.8, 3.1, 3);
}

void PierLantern(Mesh &Ground, Mesh &Mist, Finish Timber)
{
    const Finish Iron(Grain::Iron, 0x42516b), Brass = Forging::Brass;
    // Crooked lantern and iron hook on the far side of the walkway.
    const V Base(108, -457, 35), Cap = Base + V(-8, 14, 205);
    Ground.Stem(Base, Cap, 10, 6, Timber.Shade(.92), 20, true);
    for (double Height : {13., 112., 171.})
    {
        const V Seat = FMath::Lerp(Base, Cap, Height / 205.);
        const double Rad = 10. - 4. * Height / 205. + 1.;
        Ground.Stem(Seat, Seat + Up * 7., Rad, Rad, Forging::BlueSteel, 22, true);
        Ground.Stem(Seat + Up * 6., Seat + Up * 8., Rad + .4, Rad, Brass, 22, true);
    }
    Ground.Stem(Cap - Up * 68, Cap + Right * 58 - Up * 11, 6., 5., Timber);
    Ground.Stem(Cap - Right * 24, Cap + Right * 88 - Up * 10, 8., 7., Timber);
    Lashing(Ground, Cap - Up * 30., 7.8, 2.1, 4);
    for (V Joint : {Cap, Cap - Up * 64., Cap + Right * 55. - Up * 7.})
    {
        Ground.Stem(Joint + Front * 5., Joint + Front * 9., 5., 4.6, Iron, 12, true);
        Ground.Stem(Joint + Front * 9., Joint + Front * 11., 2.9, 2.5, Brass, 8, true);
    }
    const V P = Cap + V(0, 74, -78);
    Ground.Stem(P + Up * 33., P + Up * 69., 1.7, 1.7, Iron, 10, true);
    Ground.Stem(P + Up * 65., P + Up * 73., 4.3, 4.3, Brass, 16, true);
    for (int I = 0; I < 11; ++I)
    {
        const double T = I * UE_DOUBLE_PI / 11.;
        const double U = (I + 1.) * UE_DOUBLE_PI / 11.;
        const V Ring = P + Up * 31.;
        Ground.Stem(Ring + V(0., cos(T), sin(T)) * 10., Ring + V(0., cos(U), sin(U)) * 10., 1.42, 1.42, Brass, 5);
    }
    const Finish Amber(Grain::Crystal, 0xffb34a, .22, 0., 1.41);
    Ground.Patch(17, 9, [&](int I, int J) -> Mesh::PatchSample {
        const double T = J / 8., A = (I % 16) * Circle / 16.;
        const V N(cos(A), sin(A), -.14);
        const double Warm = .83 * sin(UE_DOUBLE_PI * T) * (.84 + .16 * cos(4. * A));
        const Finish Edge = Mix(Finish(Grain::Crystal, 0xd05c23, .32, 0., .71), Amber, .32 + Warm);
        const Finish Glass = Mix(Edge, Finish(Grain::Crystal, 0xffea9c, .21, .0, 1.73), Warm * Warm);
        const double Radius = 11.3 + 5. * T + 1.27 * sin(T * UE_DOUBLE_PI);
        return {P + V(N.X, N.Y, 0.) * Radius + Up * (T * 40. - 23.), N.GetSafeNormal(), Glass};
    });
    Forging::Turn(Ground, Up, {{13., 19., .75, Iron}, {14., 21., 1., Brass}, {16., 21., 1., Forging::Gilt},
                               {17., 22., .65, Iron}, {19., 21., 1., Brass}, {21., 17., 1., Iron},
                               {32., 6., 1., Iron}, {33., 6.7, 1., Brass}, {36., 5., .9, Brass}}, P);
    Forging::Turn(Ground, Up, {{-28., 12., .7, Iron}, {-24., 18., 1., Brass}, {-22., 18., 1., Forging::Gilt},
                               {-20., 14., .84, Iron}}, P);
    for (int I = 0; I < 8; ++I)
    {
        const V N(cos(I * Circle / 8.), sin(I * Circle / 8.), .0);
        Ground.Stem(P + N * 22. + Up * 17., P + N * 5. + Up * 34., 1.41, 1.11, Brass.Shade(.86), 5);
    }
    for (int I = 0; I < 4; ++I)
    {
        const V D(cos(.42 + I * Circle / 4), sin(.42 + I * Circle / 4), 0);
        Ground.Stem(P + D * 13 - Up * 24, P + D * 18 + Up * 17, 1.9, 2.1, Iron, 6);
    }
    // Raised cage bands stand proud of the glowing panes.
    for (double H : {-16., 10.})
    {
        const double Radius = H < 0. ? 13.9 : 17.;
        Ground.Stem(P + Up * H, P + Up * (H + 1.8), Radius, Radius, Brass, 28, true);
    }
    Ground.Stem(P - Up * 29., P - Up * 24., 13.4, 13.7, Iron, 11);
    Ground.Stem(P - Up * 39., P - Up * 29., 1., 5.3, Brass, 8);
    Mist.Glow(P + Front * 24., Right * 106., Up * 129., Finish(0xff922e, 1., 0., .27));
    Mist.Glow(P + Front * 24., Right * 43., Up * 59., Finish(0xffbb5d, 1., 0., .21));
}

struct Landing : Scene
{
    const Fishery &Site;
    Landing(Mesh &Bank, Mesh &View, Mesh &Particles, Mesh &Haze, int Z, int Part, const Fishery &Place)
        : Scene{Bank, View, Particles, Haze, Z, Part, FRandomStream(501 * Z + 77 * Part + 719 * int(Place.Kind))},
          Site(Place)
    {
    }

    Finish Bedrock() const { return Finish(Grain::Rock, Site.Stone); }
    bool Is(Coast Kind) const { return Site.Kind == Kind; }

    // Preserve the seeded sequence shared with the pier and landmarks.
    // Sparse sun flecks ride above the water. The material supplies the chop.
    void Flecks()
    {
        const bool Rapids = Is(Coast::Creek) || Is(Coast::Falls);
        const bool Moon = Is(Coast::Bay);
        const double Lane = ReflectionLane(Site.Kind);
        const Finish Clear(Grain::Water, Site.Shallows, .26, 0., .12);
        const Finish Foam(Grain::Water, Site.Crest, .41, 0., Moon ? .74 : .41);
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
            const double Screen = FMath::Abs(Y / Reach - .076);
            // Group strokes along the current. Let quiet stretches carry
            // the reflected silhouettes, especially under the fishing line.
            const double Run = sin(.032 * X + .009 * Y) + .51 * cos(.016 * Y - .022 * X);
            if (Run < .18 || (!Silver && (!Rapids || I % 4)))
                continue;
            const double KeepClear = .28 + .72 * FMath::SmoothStep(.02, .136, Screen);
            const Finish Tint = Mix(Clear, Foam, Bright * KeepClear);
            Ground.Quad(P - Long, P + Across, P + Long, P - Across * .66 + Up * .19, Tint, Up);
            if (Silver && I % 3 == 0 && Screen > .095)
                Ground.Tri(P + Long * .38, P - Across * 1.7, P - Long * 1.1, Foam.Shade(.74), Up);
        }
    }

    void Eddy(V P, double R, Finish Dye, int Count = 2)
    {
        Dye = Dye.As(Grain::Water);
        P.Z = -28.2;
        for (int L = 0; L < Count; ++L)
        {
            const double W = R * (1. + L * .19);
            const double Start = Pick(.0, Circle);
            const double Gauge = FMath::Min(3.6, W * (.019 - L * .003));
            // Sample the fastest scallop at least eight times. Taper each
            // broken arc into the surface instead of chopping off its ends.
            const int StepsAround = W > 100. ? 160 : 112;
            auto Arc = [&](double T, int Side) {
                const double A = Start + T * Circle;
                const double Wave = .047 * sin(5. * A + P.Y) + .014 * cos(13. * A + P.X);
                const double Width = FMath::Max(.0, sin(4. * A + L) + .51 * cos(7. * A)) * (.74 + .24 * cos(14. * A));
                const double Radius = W * (1. + Wave) + Side * Gauge * Width;
                return P + V(cos(A), sin(A) * 1.25, 0.) * Radius;
            };
            for (int I = 0; I < StepsAround; ++I)
            {
                const double T = I / double(StepsAround), U = (I + 1.) / StepsAround;
                const V A = Arc(T, -1), B = Arc(T, 1), C = Arc(U, 1), D = Arc(U, -1);
                if (A == B && C == D)
                    continue;
                const double Shade = (.84 - .17 * L) * (.92 + .16 * cos(6. * Circle * T + L));
                Ground.Quad(A, B, C, D, Dye.Shade(Shade), Up);
            }
        }
    }

    // One familiar pier in all eight places. The deck is fixed to Rowan's
    // steps; the boards have separate ends, cut edges, bolts and grain.
    void Pier()
    {
        TGuardValue<bool> Cuts(Ground.FinishCuts, true);
        const Finish Timber = PierWood(Site);
        const Finish Rope(Grain::Cord, 0xa98755, -1, 0, .035);
        const Finish Iron(Grain::Iron, 0x42516b), Brass = Forging::Brass, Bark(Grain::Bark, 0x543637);
        Ground.Block(V(0, -47, -22), V(145, 18, 12), Timber.Shade(.52));
        for (int I = -3; I <= 3; ++I)
        {
            const double Tip = Pick(-10, 6);
            const V P(I * 41, Tip, -3);
            Finish Board = Timber.Shade(Pick(.77, 1.13));
            Boardwalk(Ground, P, 724., Board, I);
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
                Eddy(Post, 28, Finish(Grain::Water, Site.Shallows, .38, 0, .4));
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
        Cover = Cover.As(Is(Coast::Lake) ? Grain::Snow : Is(Coast::Coral) ? Grain::Soil :
                         Is(Coast::Bay) ? Grain::Rock : Grain::Grass);
        const Finish Rock = Bedrock();
        const int32 Ledge = Vista.FirstVertex();
        Vista.Loft({{P - Up * 36, .61 * W, 1.1 * W},
                    {P + Up * (.28 * H), .53 * W, W},
                    {P + Up * (.75 * H) + Right * (W * .086 * S), .45 * W, .79 * W},
                    {P + Up * H, .44 * W, .82 * W}}, Rock, 12, false, .097);
        Vista.Loft({{P + Up * (.85 * H), .46 * W, .81 * W},
                    {P + Up * (.97 * H), .47 * W, .85 * W},
                    {P + Up * (H + 7.), .43 * W, .80 * W}}, Cover, 12, false, .084);
        Vista.ScaleFinish(Ledge, .49);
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
            Terra::Outcrop(Vista, Point, V(W * .092, W * .17, Pick(.18, .34) * H),
                           Mix(Rock, Site.Ridge, Pick(.1, .42)), Is(Coast::Lake) ? 0. : .15);
            Stone(Vista, Lip, W * Pick(.068, .112), Cover.Shade(Pick(.67, 1.18)), .86);
            if (H > 132.)
            {
                const double Size = .31 + .086 * sin(A * 4.7 + S);
                const V Foot = Lip + V(-W * .061, 21. * cos(I * 2.43), H * -.56);
                Terra::Outcrop(Vista, Foot, V(W * .19, W * .21, H * Size), Mix(Rock, Site.Ridge, .21), .11);
                Terra::Outcrop(Vista, Foot + V(-W * .16, 47., H * -.23),
                               V(W * .09, W * .13, H * .174), Mix(Rock, Site.Ridge, .19), .16);
            }
            if (Is(Coast::Creek) || Is(Coast::Falls) || Is(Coast::Cove))
                for (int J = 0; J < 5; ++J)
                {
                    V Stem = Lip + V(-W * .058, Pick(-8, 8), 3.);
                    V End = Stem + V(-W * .086, Pick(-19, 12), Pick(-66, -18));
                    if (J == 1 || J == 3)
                        End -= Up * (19. + 23. * sin(I * .93 + J));
                    const double Width = Pick(1.2, 3.7);
                    const V Bend = (Stem + End) * .5 + V(-12., 12. * cos(I * 2.2 + J), 3.);
                    const auto First = Vista.FirstVertex();
                    Shoot(Vista, Stem, Bend, End, Width, Cover.As(Grain::Leaf).Shade(.83));
                    if (J % 2 == 1)
                        for (int K = 0; K < 9; ++K)
                        {
                            const double T = K / 9.;
                            const V Root = Terra::BendPoint(Stem, Bend, End, T);
                            const V Axis(-3., 9. * (K % 2 ? 1. : -1.), -13.);
                            const Finish Frond = Mix(Cover, Finish(Site.Moss, .93, 0., .31), .59);
                            Terra::Broadleaf(Vista, Root, Axis * (.81 + .21 * cos(K + I)), 5.1, 1.7,
                                             Frond.As(Grain::Leaf).Shade(.93 + .31 * cos(K * 3.8 + I)));
                        }
                    Vista.Breeze(First, Stem.Z, End.Z - Stem.Z, 4.7);
                }
        }
        Eddy(P, W * .91, Finish(Site.Shallows, .7, 0, .23));
    }

    // Tall bent spruce silhouettes. Each shelf of boughs has an illuminated
    // upper edge, a cut lower edge and an irregularly spaced fringe.
    void Spruce(V Foot, double H, Finish Needles, bool Frost = false)
    {
        const double Lean = H * Pick(-.14, .14);
        Terra::Conifer(Vista, Foot, V(.0, Lean, H), Needles.As(Grain::Needles), Frost, Rng, 63);
    }

    // Fan-shaped clusters, with the inner leaves folded towards the light.
    void Reed(V P, double H, Finish Dye, bool Rush = false)
    {
        const auto First = Ground.FirstVertex();
        for (int J = -4; J <= 4; ++J)
        {
            const double Angle = .17 * J;
            const double L = H * Pick(.73, 1.14);
            const double W = L * Pick(.038, .073);
            V Tip = P + V(Pick(-.13, .12), 1.3 * sin(Angle), cos(Angle) - FMath::Abs(Angle) * .55) * L;
            V Mid = FMath::Lerp(P, Tip, .6) + Up * (.17 * L);
            const Finish Green = Dye.As(Grain::Leaf).Shade(Pick(.77, 1.19));
            // Curl each blade away from the raised midrib. Keep its root
            // and bend on the same height weights as the stem.
            Ground.Patch(5, 10, [&](int I, int K) -> Mesh::PatchSample {
                const double T = K / 9., U = (2 - I) * .5;
                const double Span = W * (1. - T) * (.13 + 3.8 * T);
                const V Spine = Terra::BendPoint(P, Mid, Tip, T);
                const V Across = V(.31 * sin(Angle + T), 1., -.65 * sin(Angle)).GetSafeNormal();
                const V Point = Spine + (Across * U - Front * (.54 * FMath::Abs(U))) * Span;
                const V Normal = (Front + Across * (.69 * U) + Up * (.15 + T * .27)).GetSafeNormal();
                return {Point, Normal, Green.Shade(.63 + T * .55 + (I == 2 ? .36 : -.21 * U))};
            });
            if (Rush && J % 3 == 0)
            {
                V Top = P + V(-4, L * sin(Angle), L * 1.3);
                Ground.Stem(P, Top, 1.7, 1.3, Green, 12, true);
                Ground.Oval(Top, V(3.8, 3.8, L * .13), Finish(Grain::Grass, 0xc58031), 20, true, -Angle);
            }
        }
        Ground.Breeze(First, P.Z, H, Rush ? 6.9 : 5.6);
    }

    void Lily(V P, double R, bool Bloom)
    {
        double Start = Pick(.12, .7);
        const Finish Pad = Mix(Finish(Grain::Leaf, 0x225044), 0x83a34c, Pick(.16, .81));
        // A slit opens from the stalk to the lifted rim. A shallow rib
        // catches the sky along each vein, fading before the edge.
        Ground.Patch(65, 7, [&](int I, int J) -> Mesh::PatchSample {
            const double A = Start + 5.8 * (64 - I) / 64., T = J / 6.;
            const V Out(cos(A), sin(A), 0.);
            const double Rib = FMath::Square(1. - (I % 8) * .25);
            const double Curl = .057 + .034 * sin(3. * A + Start) + .016 * cos(7. * A);
            const double Lift = T * T * Curl + .017 * Rib * sin(UE_DOUBLE_PI * T);
            const V Normal = (Up - Out * (2. * T * Curl)).GetSafeNormal();
            const double Tint = .71 + .39 * T + .33 * Rib * (1. - T) + (J == 6 ? .11 : 0.);
            return {P + (Out * T + Up * Lift) * R, Normal, Pad.Shade(Tint)};
        });
        if (!Bloom)
            return;
        P += Up * 2.;
        for (int I = 0; I < 15; ++I)
        {
            const double A = I * Circle / 9. + (I < 9 ? 0. : .35 * I);
            const V Out(cos(A), sin(A), 0.), Side = Up ^ Out;
            const Finish Petal(Grain::Leaf, I < 9 ? 0xe56886 : 0xffbaa1, .44, 0., .24);
            Ground.Patch(5, 7, [&](int K, int J) -> Mesh::PatchSample {
                const double T = J / 6., U = 1. - K * .5;
                const double Width = .137 * sin(UE_DOUBLE_PI * T);
                const V Axis = Out * (I < 9 ? .44 : .24) + Up * ((I < 9 ? .31 : .49) * T);
                const V N = (Up - Out * (1.4 * T) - Side * (.61 * U)).GetSafeNormal();
                return {P + (Axis * T + (Side + Up * (.36 * U)) * (Width * U)) * R,
                        N, Petal.Shade(.69 + .58 * T + .14 * U)};
            });
        }
        Ground.Oval(P + Up * R * .21, V(1., 1., .68) * R * .13, Finish(Grain::Leaf, 0xffbd42, .66, 0., .47), 14, true);
    }

    void Lake()
    {
        Ridge(2510, 141, 180, Finish(Grain::Rock, 0x4f678f), Finish(Grain::Rock, 0x86a4bb), 94.);
        Ridge(1670, 60, 108, Finish(Grain::Rock, 0x253758), Finish(Grain::Rock, 0x50749a), 132.);
        Light({1470, -188, 41}, 1340, 190, 0x84b8e8, .27);
        const Finish Ice(Grain::Ice, 0xc9d7ee, .31, 0, .18);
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
            Stone(Ground, Root, 96, Bedrock(), .82);
            for (int I = -3; I <= 3; ++I)
            {
                const double F = (S > 0 ? 1. : .44) * (1. - FMath::Abs(I) * .19);
                V A = Root + V(Pick(-49, 19), I * 35, 9);
                V B = A + V(6, 27 * I + 15 + Pick(-16, 16), 343 * F * Pick(.61, 1.));
                Crystal(Ground, A, B, Pick(25, 46), Finish(Grain::Crystal, I % 2 ? 0x2874a0 : 0x435bb3),
                        Finish(Grain::Crystal, 0xa1fafa, .21, .08, .89));
            }
            for (int I = -4; I <= 4; ++I)
            {
                const V P = Root + V(Pick(-84., -58.), 31 * I, 14);
                Stone(Ground, P, Pick(19, 38), I % 2 ? Ice : Bedrock());
                Crystal(Ground, P - Up * 13, P + V(-18, Pick(-45, 21), Pick(31, 84)),
                        Pick(12, 20), Finish(Grain::Crystal, 0x416c9d), Finish(Grain::Crystal, 0xa5eff9, .24, .12, .78));
            }
            Eddy(Root, 127, Finish(0x65bdcc, .54, 0, .22));
            Light(Root + Front * 64 + Up * 92., 113, 154, 0x51d4ff, .28);
        }
    }

    void Willow(V Base, double H, double Lean)
    {
        const V Crown = Base + V(0, Lean, H);
        const Finish Wood(Grain::Bark, 0x413541), Shade(Grain::Leaf, 0x173d45), Mint(0x82a950);
        const V Fork = Base + V(.0, Lean * .32, H * .62);
        const V Heel = Base - Up * 34.;
        Terra::Bole(Vista, Heel, Fork, Crown, 46., Wood, true);
        for (int I = 0; I < 6; ++I)
        {
            const double A = I * 1.047 + .17 * sin(I * 4.);
            const V N(cos(A), sin(A), 0.);
            Terra::Buttress(Vista, Base, Terra::BendPoint(Heel, Fork, Crown, .28),
                            Base + N * (123. + 27. * cos(I * 4.1)) - Up * 27., 31., Wood);
        }
        for (int I = 0; I < 7; ++I)
        {
            const double Out = (I - 3) * 59.;
            const V End = Crown + V(Pick(-54, 76), Out, Pick(-33, 51) - FMath::Abs(Out) * .36);
            const V Start = Terra::BendPoint(Heel, Fork, Crown, .44 + .04 * I);
            Terra::Limb(Vista, Start, End + V(7, -.34 * Out, 17), End, 23., 7., Wood);
            for (int J = 0; J < 4; ++J)
            {
                V P = End + V(38 - J * 25, Pick(-49, 49), J * 12);
                const auto First = Vista.FirstVertex();
                const Finish LeafShade = Mix(Shade, Mint, J * .14);
                Terra::Canopy(Vista, P, V(79., 96., 62. - J * 7.), LeafShade, .07 * I);
                // Attach leaf sprays above each curtain, grouped at the
                // tip of a bowed branch instead of in a continuous band.
                if (J >= 2)
                    for (int K = 0; K < 14; ++K)
                    {
                        const double T = K * 1.64 + I * .92;
                        const V Foot = P + V(-65., 61. * sin(T), 27. * cos(T) - 7.);
                        const V ShootTip(-19., 29. * sin(T * 1.27), -29. + 17. * cos(T));
                        const Finish Sunlit = Mix(LeafShade, Finish(0x97bb53, .94, .0, .26), .27);
                        Terra::Broadleaf(Vista, Foot, ShootTip, 7.6, 4.1 * sin(T), Sunlit.Shade(1.21 + .36 * sin(T)));
                    }
                Vista.Breeze(First, P.Z, -69., 4.6);
            }
            for (int J = 0; J < 12; ++J)
            {
                const double L = H * Pick(.18, .71);
                const V P = End + V(-56, Pick(-71, 71), -6);
                const auto First = Vista.FirstVertex();
                auto Point = [&](double T) { return P + V(-16 * T, T * 15. + sin(7 * T) * 4, -L * T); };
                Finish Leaf = Mix(Shade, Mint, Pick(.19, .8));
                Leaf.Glow = .124;
                Stroke(Vista, Point, Leaf, Pick(1.8, 5.1), 10, true);
                for (int K = 1; K < 6; ++K)
                {
                    V A = Point(K * .16);
                    Terra::Broadleaf(Vista, A, V(-3., 7., -17.), 3.8, 2.1, Leaf.Shade(1.34));
                }
                Vista.Breeze(First, P.Z, -L, FMath::Min(8.5, L * .09));
            }
        }
    }

    void Pond()
    {
        Ridge(2330, 162, 123, Finish(Grain::Rock, 0x254b52), Finish(Grain::Rock, 0x548777));
        for (int I = -13; I <= 13; ++I)
        {
            V P(Pick(1031., 1496.), I * 84. + 19. * sin(I * 4.73), -38.);
            if (I >= -2 && I <= 1)
                P.X += 384.;
            V B = P + V(0, Pick(-94, 74), 302);
            const Finish Ash(Grain::Bark, 0x285453, .9, 0, .11);
            const double R = Pick(19, 51);
            const V Fork = FMath::Lerp(P, B, .57) + V(21., 41. * cos(I * 2.13), 0.);
            Terra::Bole(Vista, P, Fork, B, R, Ash, false);
            const V Joint = Terra::BendPoint(P, Fork, B, .57);
            const V Neck = Terra::BendPoint(P, Fork, B, .84);
            Terra::Limb(Vista, Joint, Joint + V(21., 37., 109.), B + V(64., 171., 89.), 16., 2., Ash);
            for (int S : {-1, 1})
            {
                V Crown = B + V(38, S * Pick(69, 149), Pick(148, 213));
                Terra::Limb(Vista, Neck, B + V(4., S * 31., 93.), Crown, 21., 11., Ash);
                Terra::Canopy(Vista, Crown, V(182, 167, Pick(99, 151)), Mix(0x1f4149, 0x42745d, Pick(.1, .89)));
            }
            Stone(Vista, P, Pick(73, 121), Bedrock(), .62);
        }
        // Fade the low mist before its upright plane reaches the water.
        // A separate reflection lies on the pond, keeping the nearer
        // ripples clear of the hard horizon from a clipped fog plane.
        Light({860, -42, 151}, 1420, 198, 0x8adebb, .43);
        Light({397, 96, 63}, 1324, 99, 0x79cbb1, .24);
        Mist.Glow({803., -74., -28.91}, Right * 1196., V(783., 0., 0.), Finish(0x79cbb1, .91, 0., .24));
        Light({776., 284., 193.}, 118., 229., 0xbfefbd, .117, 153.);
        Light({791., 336., 238.}, 34., 267., 0xf2d594, .091, 176.);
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
        Ridge(2450, 172, 159, Finish(Grain::Rock, 0x59394c), Finish(Grain::Rock, 0xb26e60));
        Light({1997, 176, 120}, 1223, 249, 0xffae4f, .33);
        Span({1120, -459, 254}, {1250, 407, 231}, 46, true);
        Light({997, -94, 236}, 773, 163, 0xfcc691, .24);
        for (int S : {-1, 1})
        {
            const V Foot(S > 0 ? 1250 : 1120, S * 615, -49);
            Shelf(Foot, 331, S > 0 ? 273 : 296, 0x946631);
            const Finish Timber(Grain::Wood, 0x543637);
            V Post(1091, -459, 251);
            if (S > 0)
                Post = V(1211, 407, 228);
            Vista.Stem(Post - Up * 40, Post + Up * 77, 12, 10, Timber, 18, true);
            Vista.Stem(Post + Up * 47, Post + Up * 64, 13, 13, Forging::Brass, 18, true);
            for (int I = 0; I < 8; ++I)
                Spruce(Foot + V(Pick(-46, 95), Pick(-198, 196), S > 0 ? 217 : 238),
                       Pick(86, 225), I % 3 == 0 ? 0xe4822d : I % 2 ? 0x93403d : 0xb34b28);
            for (int J = 0; J < 4; ++J)
            {
                V P(Pick(230, 720), S * Pick(450, 665), -39);
                const double Size = Pick(75, 141), Height = Pick(.57, 1.1);
                Terra::Outcrop(Vista, P, V(.94, 1.24, Height) * Size, Mix(Bedrock(), Site.Ridge, .24), .41);
                Terra::Outcrop(Vista, P + V(-86., -23. * S, 4.), V(.63, .81, .49) * Size,
                               Mix(Bedrock(), Site.Ridge, .16), .27);
                Reed(P + Front * 105., Pick(104, 149), 0xb37835);
                for (int K = 0; K < 6; ++K)
                {
                    V A = P + V(-95, Pick(-62, 62), Pick(51, 104));
                    Vista.Stem(P, A, 5., 2., Bark.As(Grain::Bark), 10, true);
                    const Finish Color(Grain::Leaf, K % 2 ? 0xa33e2f : 0xbf7224);
                    const auto First = Vista.FirstVertex();
                    Terra::Canopy(Vista, A, V(22., 29., 18.), Color, .4 * sin(K * 2.7));
                    for (int L = 0; L < 18; ++L)
                    {
                        const double Tilt = 2.17 * L + K;
                        const V Out(-.71, sin(Tilt), cos(Tilt));
                        const V Root = A + V(14., 21., 14.) * Out;
                        const Finish Autumn = Mix(Color, Finish(0xe99031, .94, .0, .23), .27);
                        Terra::Broadleaf(Vista, Root, Out * 21. - Up * 6., 7.1, sin(L * 2.7) * 3.,
                                         Autumn.Shade(1.1 + .39 * cos(4.13 * L)));
                    }
                    Vista.Breeze(First, A.Z - 22., 47., 4.5);
                }
            }
        }
        for (int I = 0; I < 19; ++I)
        {
            const double X = Pick(274, 1130);
            V P(X, Pick(-375, 643), -42);
            const double W = Pick(22., 61.);
            Stone(Ground, P, W, Bedrock(), .99);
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
                            Ground.Quad(Last, Last + N, Next + N * .74, Next, Finish(Grain::Water, Site.Crest, .47, 0, .31), Up);
                        Last = Next;
                    }
                }
        }
    }

    void Fan(V Start, double H, uint32 Color)
    {
        const Finish Base(Grain::Bone, Color, .67, 0., .17);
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
                V A = Terra::BendPoint(Start, Bend, Tip, T);
                const V B = A + V(-.05, S * .19, .024) * H, C = B + Out * (.23 * H);
                const V Bud = Terra::BendPoint(A, B, C, .89);
                const Finish Branch = Twig.Shade(1.21);
                Shoot(Vista, A, B, C, .036 * H, Branch);
                for (int K = 1; K <= 3; ++K)
                {
                    const V Joint = Terra::BendPoint(A, B, C, .23 * K);
                    const V End = Joint + V(-.036, S * (.085 - K * .013), .079) * H;
                    Vista.Stem(Joint, End, H * .014, H * .008, Branch, 7, true);
                    Vista.Oval(End, V(1., 1., 1.32) * (.012 * H), Branch.Shade(1.43), 7, true);
                }
                Vista.Oval(Bud, V(1., .93, 1.61) * H * .023, Finish(Grain::Bone, 0xffb66c, .78, 0., .38), 8, true);
            }
        }
    }

    void Palm(V Foot, double H, double Lean)
    {
        auto Bole = [&](double T) {
            return Foot + V(-7. * sin(T * UE_DOUBLE_PI), Lean * T * T * (1.39 - .39 * T), H * T);
        };
        const V Top = Bole(1.);
        const auto First = Vista.FirstVertex();
        // Rings of old leaf scars taper up a bowed trunk.
        for (int J = 0; J < 19; ++J)
        {
            const double U = J / 19., T = (J + 1.) / 19.;
            const V A = Bole(U) - Up * (J ? 1.7 : 17.), B = Bole(T);
            const double Radius = 6.1 + 7.6 * (1. - U) + 7.3 * exp(-14. * U);
            const Finish Trunk = Mix(Bark.As(Grain::Bark), 0xcc9260, .13 + .076 * sin(2.7 * J));
            Vista.Stem(A, B, Radius * 1.08, Radius * .96, Trunk, 20, true);
            Vista.Stem(B - Up * 2.3, B, Radius * 1.1, Radius, Trunk.Shade(1.53), 20, true);
        }
        for (int I = 0; I < 11; ++I)
        {
            V Out(cos(Circle * I / 11.), sin(Circle * I / 11.), 0.);
            V Side = Up ^ Out;
            const double Length = Pick(.34, .71) * H;
            auto Frond = [&](double T) {
                return Top + Out * Length * T + Up * (Length * ((1.14 + .31 * sin(I * 7.1)) * T - 1.27 * T * T));
            };
            Finish Green = Mix(Finish(Grain::Leaf, 0x163846), 0x65a458, Pick(.14, 1.));
            Stroke(Vista, Frond, Green, 5., 11, true);
            for (int K = 1; K < 14; ++K)
            {
                const double T = K / 15.;
                const V A = Frond(T), B = Frond(T + .091);
                for (int S : {-1, 1})
                {
                    V Tip = A + (Out + (Side * S - Up) * .83) * (Length * (.11 + .12 * sin(3.1 * T)));
                    const Finish Blade = Green.Shade(Pick(.74, 1.31));
                    const V Ridge = (A + B) * .28 + Tip * .44 + Up * (Length * .024);
                    Vista.Tri(A, Tip, Ridge, Blade, Up + Side * S);
                    Vista.Tri(Ridge, Tip, B, Blade.Shade(.76), Up + Side * S);
                    Vista.Tri(A, Ridge, B, Blade.Shade(1.18), Up);
                }
            }
        }
        Vista.Breeze(First, Foot.Z, H * 1.23, 8.6);
    }

    void Coral()
    {
        Ridge(3010., 61., 113., Finish(Grain::Rock, 0x487084), Finish(Grain::Rock, 0x668f92));
        Ridge(2090., -67., 86., Finish(Grain::Rock, 0x285269), Finish(Grain::Rock, 0x347e77));
        Light({1844, 239, 124}, 971, 281, 0xffcc86, .33);
        // A half-submerged spine of weathered stone on the far bank.
        // Keep the channel between Rowan's hands and the bobber open.
        for (int I = 0; I < 6; ++I)
        {
            const V P(1819. + I * 102., 1097. - I * 83., -71.);
            const double H = 91. + 143. * sin(I * .62) + 37. * sin(I * 4.27);
            Bluff(P, 107. + I * 8., H, -37., Finish(Grain::Rock, 0x345c68), 0x598575, false);
            for (int K = -2; K <= 2; ++K)
            {
                const V Grove = P + V(-11., K * 24. - 37., H - FMath::Abs(K) * 11.);
                Terra::Canopy(Vista, Grove, V(39., 37., 21. + 8. * sin(I * 2.44 + K)),
                              Finish(Grain::Leaf, 0x3c605a), .18 * sin(I + K));
            }
        }
        for (int S : {-1, 1})
        {
            const bool West = S < 0;
            const V P(West ? 1070. : 876., West ? -682. : 735., -55.);
            Shelf(P, West ? 307. : 256., West ? 92. : 109., 0xd6ab72);
            Palm(P + Up * (West ? 91. : 105.), West ? 195. : 189., West ? 162. : -184.);
            if (!West)
                Palm(P + V(11., -81., 101.), 149., -114.);
            for (int I = 0; I < 5; ++I)
            {
                const V A(Pick(162., 591.), S * Pick(West ? 452. : 427., 626.), -47.);
                const double W = Pick(61., 117.);
                Terra::Outcrop(Vista, A, V(.86, 1.49, .93) * W, Mix(Bedrock(), Site.Moss, .54), .11);
                Fan(A + Up * (.62 * W), Pick(57., West ? 98. : 145.), I % 2 ? 0x9f3653 : 0xe97242);
            }
        }
        // Laid-up limestone with small colonies of trumpet coral growing
        // out of its crevices. Flared rims and recessed throats separate
        // them from straight stacks of tubes at the gameplay camera.
        for (int I = 0; I < 5; ++I)
        {
            const double X[] = {-7., 121., 44., 143., 236.};
            const double Y[] = {382., 392., 537., 453., 623.};
            V P(X[I], Y[I], -38.);
            const double W = Pick(43., 77.);
            Terra::Outcrop(Ground, P, V(.97, 1.52, .74) * W, Finish(Grain::Rock, 0x956757), .15);
            Eddy(P, W * 1.19, Finish(0x6fdabe, .61, 0., .38));
            if (I % 2)
            {
                Fan(P + Up * W * .54, W * 1.37, 0xc4494b);
                continue;
            }
            const int Count = I == 2 ? 5 : 3;
            for (int K = 0; K < Count; ++K)
            {
                const double Angle = 2.4 * K + I * 1.73;
                const V Foot = P + V((-.28 + .16 * sin(Angle)) * W, .21 * W * cos(Angle), .35 * W);
                const double H = W * Pick(.51, .91) * (1. - .05 * K);
                const double Radius = Pick(5., 10.);
                const V Tip = Foot + V(-H * .27, H * cos(Angle) * .36, H);
                const Finish Root = Mix(Finish(Grain::Bone, 0x902f58, .86, 0., .17), Finish(0xdc6477, .83, 0., .29), Pick(.12, .84));
                for (int J = 0; J < 7; ++J)
                {
                    const double Spread = 2.7 * J + Angle;
                    const V Axis(-.47, sin(Spread), .24 + .39 * cos(Spread));
                    Terra::Leaf(Ground, Foot + Up * (.25 * H), Axis * (.62 * H), Radius * .86, 1.7,
                                Root.As(Grain::Leaf).Shade(.73 + .41 * cos(J * 2.54)));
                }
                Ground.Stem(Foot, Tip - Up * H * .18, Radius * .44, Radius * .83, Root, 18, true);
                Ground.Stem(Tip - Up * H * .18, Tip, Radius * .83, Radius * 1.12, Root.Shade(1.23), 18, true);
                Ground.Stem(Tip, Tip + Up * 2., Radius * 1.12, Radius, Finish(Grain::Bone, 0xef9363), 18, true);
                Ground.Stem(Tip + Up * 2., Tip + Up * 2.31, Radius * .76, Radius * .76, Finish(Grain::Bone, 0x612338), 18, true);
            }
        }
    }

    void RiftLight()
    {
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
            for (int I = 0; I < 3; ++I)
            {
                auto Rim = [&](double T) {
                    return Scar(T, S) + V(-4 - I, S * I * (7 + 4 * sin(T * 37. + I)), 0);
                };
                Stroke(Vista, Rim, Finish(I ? 0xa234db : 0xf59cff, .89, 0, I ? .59 : 1.2),
                       I ? 1.6 : 3.4, 48);
            }
        for (int I = 0; I < 68; ++I)
        {
            const double T = (I + .5) / 68.;
            const int S = I % 2 ? -1 : 1;
            const double Scale = .73 + 1.13 * FMath::Square(sin(2.33 * I));
            const V P = Scar(T, S) + V(-17., S * (38. + 31. * cos(I * 4.45)), 12. * sin(I * 3.59));
            const V U = Right * Scale, Z = Up * Scale * (I % 3 ? 1.17 : 2.41);
            Vista.Quad(P - U, P + Z, P + U, P - Z, Finish(0xeb9dff, .81, .0, 1.21), Front);
        }
    }

    void Rift()
    {
        // A wound in reality between two chipped ridges. Each edge follows
        // the actual cutout and narrows to a point against the dark sky.
        Ridge(2510, 197, 214, Finish(Grain::Rock, 0x271530), Finish(Grain::Rock, 0x52317c));
        for (int S : {-1, 1})
        {
            for (int I = 0; I < 6; ++I)
            {
                const double X = 1601 - 221 * I;
                V A(X, S * (.35 * (1550. + X) + Pick(20, 134)), -129);
                Bluff(A, Pick(107, 156), Pick(307, 584), -S * 68, Bedrock(), Site.Ridge, false);
            }
            for (int J = 0; J < 4; ++J)
            {
                const V P(698, 487 + S * (154 + 31 * J), -51);
                V Bend = P + V(47, S * 67, 152 - 21 * J);
                V Tip = P + V(54, -S * (38 - J * 21), 298 - 44 * J);
                const Finish Spine = Mix(Bedrock(), Finish(Grain::Rock, 0x9f65af, .53, 0., .27), .48);
                Vista.HornCurve(P, Bend, Tip, 36., Spine);
                for (int K = 1; K < 8; ++K)
                {
                    const double T = K * .095;
                    const V Root = Terra::BendPoint(P, Bend, Tip, T);
                    const V Face = Root + Front * (31. * (1. - T));
                    const V Cut = Face + V(-5., S * 18., 12.) * (1. - T);
                    Vista.HornCurve(Root, Face, Cut, 8. * (1. - T), Spine.Shade(1.51));
                }
                Vista.HornCurve(P + Front * 34., Bend + Front * 21., Tip, 6., Finish(Grain::Rune, 0xaf5ecb, .7, 0, .41));
                Stone(Vista, P, 54., Bedrock());
            }
            for (int I = 0; I < 5; ++I)
            {
                V P(Pick(72., 265.), S * Pick(384., 536.), -43);
                Crystal(Ground, P, P + V(31, S * Pick(-46, 53), Pick(42., 113.)), Pick(14., 26.),
                        Finish(Grain::Crystal, 0x31205e), Finish(Grain::Crystal, 0xdf69ff, .26, 0., .91));
                Eddy(P, 38., Finish(0x8746bd, .83, 0., .26));
            }
        }
        Light({753, 479, 125}, 197, 291, 0x982ae5, .28);
        Light({242, -445, 74}, 269, 227, 0x624dff, .26);
    }

    void Bay()
    {
        Ridge(2190, -12, 72, Finish(Grain::Rock, 0x1e2646), Finish(Grain::Rock, 0x3f4873));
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
            Stone(Ground, P, Pick(28, 108), Finish(Grain::Rock, 0x212238), .82);
            Eddy(P, 72, Finish(0x6483af, .61, 0, .43));
        }
    }

    void Cove()
    {
        // A hook of basalt with a downturned tooth. The setting sun sits
        // in the opening, above a lagoon of broken orange reflections.
        Ridge(1710, -28, 68, Finish(Grain::Rock, 0x443349), Finish(Grain::Rock, 0xab6456));
        const V P(571, -632, -47);
        Shelf(P, 276, 113, Site.Moss);
        Palm(P + Up * 107, 214, 146.);
        Palm(P + Up * 101 + Right * 35, 321, 51.);
        const Finish Rock = Bedrock(), Rim(Grain::Rock, Site.Ridge);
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
        // Carry continuous bedding planes around the arch. Adjacent
        // rings share normals, including the seam under the overhang.
        const int32 Arch = Vista.FirstVertex();
        Vista.Patch(49, 97, [&](int I, int J) -> Mesh::PatchSample {
            const double T = J / 96., A = -(I % 48) * Circle / 48.;
            const double Turn = -.91 + 3.62 * T;
            const V Out(sin(A), cos(A) * cos(Turn), cos(A) * sin(Turn));
            const V Along = Edge(FMath::Min(1., T + .006), A) - Edge(FMath::Max(0., T - .006), A);
            const V Across = Edge(T, A + .036) - Edge(T, A - .036);
            V N = (Along ^ Across).GetSafeNormal();
            if (N.IsNearlyZero())
                N = Out;
            else if ((N | Out) < 0.)
                N = -N;
            const double Layer = .35 + .12 * cos(30. * T + A) + .084 * sin(3. * A);
            const double Bed = cos(T * 105. + 1.7 * sin(A * 3. + 21. * T));
            return {Edge(T, A), N, Mix(Rock, Rim, Layer).Shade(1.13 + .36 * Bed + .16 * Out.Z)};
        });
        Vista.ScaleFinish(Arch, .39);
        // Thin, overlapping ledges follow the outside of the bend.
        // Do not fill the open mouth or cover the sunset through it.
        for (int I = 0; I < 29; ++I)
        {
            const double T = .052 + .029 * I;
            const double A = -1.18 + .34 * cos(1.73 * I);
            const double Size = (1. - .61 * T) * (16. + 5. * sin(I * 2.4));
            const V Pile = Edge(T, A);
            const Finish Layer = Mix(Rock, Rim, .34 + .19 * sin(I * 2.74));
            Terra::Outcrop(Vista, Pile, V(.59, 1.36, .51) * Size, Layer, .19);
            Terra::Outcrop(Vista, Pile + V(-.22, .36, .34) * Size, V(.4, .94, .31) * Size, Layer.Shade(1.23), .26);
        }
        const V Jaw = Spine(.948);
        Vista.HornCurve(Jaw, Jaw + V(0, -9, -66), Jaw + V(-23, 13, -111), 19., Mix(Rock, Rim, .69));
        Vista.HornCurve(Jaw + Right * 30, Jaw + V(0, 34, -69), Jaw + V(6, 48, -92), 13., Rim);
        for (int I = 0; I < 19; ++I)
        {
            V Lip = Edge(.23 + I * .031, -.62);
            Stone(Vista, Lip, Pick(11., 26.), Mix(Rock, Site.Moss, .69).As(Grain::Grass), .66);
            const V Root = Lip + Front * 17.;
            if (I < 8 || I > 14)
            {
                const auto First = Vista.FirstVertex();
                const V Bend = Root - Up * 36. + Front * 18.;
                const V Tip = Root - Up * Pick(58., 143.);
                const Finish Ivy(Grain::Leaf, 0x448051, .55, 0., .12);
                Shoot(Vista, Root, Bend, Tip, 2.3, Ivy);
                for (int K = 0; K < 11; ++K)
                {
                    const double T = K / 11.;
                    const V Leaf = Terra::BendPoint(Root, Bend, Tip, T);
                    const double Side = K % 2 ? 1. : -1.;
                    Terra::Broadleaf(Vista, Leaf, V(-4., Side * 9., -14.) * (1. - .48 * T),
                                     4.9 - 2.5 * T, 2.4 * Side, Ivy.Shade(.75 + .47 * cos(2.17 * K)));
                }
                Vista.Breeze(First, Root.Z, Tip.Z - Root.Z, 7.1);
            }
        }
        Light({551, 453, 85}, 242, 192, 0xff962b, .23);
        for (int I = 0; I < 6; ++I)
        {
            V B(Pick(-12, 182), Pick(419, 614), -45);
            Stone(Ground, B, Pick(41, 74), Bedrock(), .8);
            Reed(B + Front * 28, Pick(85., 151.), Site.Moss);
        }
    }

    void Pour(const Cascade &Fall)
    {
        const Finish Aqua(Grain::Water, 0x468fa3, .26, 0, .32), Foam(Grain::Water, 0xc1ebe3, .61, 0, .79);
        double Rills[34];
        for (int I = 0; I < 34; ++I)
            Rills[I] = Pick(.07, .23) + .14 * cos(.72 * (I - 17));
        Vista.Patch(35, 19, [&](int I, int J) -> Mesh::PatchSample {
            const double U = (I - 17.) / 34., T = J / 18.;
            const V Across = Fall.At(U + .008, T) - Fall.At(U - .008, T);
            const V Down = Fall.At(U, T + .014) - Fall.At(U, T - .014);
            const double Break = .076 * sin(.59 * I + J * .91) + .061 * cos(1.23 * I + J * .26);
            const double Rill = Rills[FMath::Min(33, I)];
            const double White = Rill + Break + .17 * T + .29 * FMath::SmoothStep(.68, .99, T) +
                                 .29 * (1. - FMath::SmoothStep(.05, .28, T));
            return {Fall.At(U, T), (Across ^ Down).GetSafeNormal(), Mix(Aqua, Foam, White)};
        });
        for (int I = -7; I <= 7; ++I)
        {
            const double U = I * .069;
            const double Start = .03 + .12 * cos(I * 3.32);
            Vista.Patch(2, 11, [&](int K, int J) -> Mesh::PatchSample {
                const double T = J / 10.;
                const double Width = (.011 + .007 * sin(3.4 * I)) * sin(T * UE_DOUBLE_PI);
                const double Wobble = .017 * sin(4.3 * I + 7.4 * T);
                const V P = Fall.At(U + K * Width + Wobble, .83 * T + FMath::Max(.021, Start));
                return {P + Front * 1.7, Front, Mix(Aqua, Foam, .63 + .26 * sin(9. * T + I * 2.3))};
            });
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
        Ridge(2120, 207, 171, Finish(Grain::Rock, 0x294757), Finish(Grain::Rock, 0x59928a));
        // Stagger the banks into the mist behind the falls, leaving an
        // opening through the middle for the rod and the stream beyond.
        for (int I = -5; I <= 5; ++I)
        {
            const double Offset = FMath::Abs(I) / 5.;
            const double X = Pick(1050., 1401.) + (1. - Offset) * 587.;
            const V P(X, I * 233., -84.);
            const double W = Pick(142., 211.), H = Pick(169., 361.) * (.31 + Offset * 1.12);
            const double Lean = Pick(-67., 64.);
            const Finish Shade = Mix(Bedrock(), 0x498b80, .29);
            Bluff(P, W, H, Lean, Shade, Site.Ridge, false);
            for (int K = -3; K <= 3; ++K)
            {
                const V Top = P + V(.27 * W, Lean + K * 39., .94 * H - 9. * FMath::Square(K));
                Terra::Canopy(Vista, Top, V(69., 68., 46. + 27. * sin(I + 3.1 * K)),
                              Mix(0x194d4b, Site.Moss, .29 + .13 * cos(3.4 * I - K)));
            }
        }
        Light({1480., 41., 118.}, 539., 461., 0x98ffe1, .19, 207.);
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
                Bluff(P, Pick(98., 151.), Pick(255., 467.), -49. * S, Bedrock(), Site.Moss, false);
                Reed(P + Front * 124., Pick(74., 159.), 0x4b8842);
            }
            for (int I = 0; I < 6; ++I)
            {
                V B(Pick(-61, 226), S * Pick(408, 613), -48);
                Stone(Ground, B, Pick(29, 66), Mix(Bedrock(), Site.Moss, .26), .91);
                if (S > 0)
                    Lily(B + Up * 21 - Right * 48., Pick(16, 32), I % 2 == 0);
            }
        }
        Light({384, -35, 141}, 621, 174, 0x79d3bc, .19);
    }

    // Keep the pier first in the seeded stream. Put sky and luminous
    // silhouettes at the start of Vista, ahead of physical landmarks.
    void Prepare()
    {
        Flecks();
        Pier();
        const bool Night = Is(Coast::Bay) || Is(Coast::Rift);
        Sky(Site.Horizon, Site.Zenith, Night ? .39 : .76);
        if (!Night && !Is(Coast::Coral) && !Is(Coast::Pond))
        {
            const Finish Base = Mix(Site.Ridge, Site.Zenith, .64);
            const Finish Bright(Site.Horizon, .94, 0., .79);
            Terra::Cloudbank(Vista, {4197., -731., 147.}, 1091., 331., 2.37, Base, Bright);
            Terra::Cloudbank(Vista, {4103., 933., 119.}, 971., 287., .91, Base, Bright);
        }
        if (Is(Coast::Bay))
        {
            Stars(0xa1e9ff, 236);
            const Finish Dusk(0x253459, .98, 0., .29), Silver(0x8091c0, .96, 0., .47);
            Terra::Cloudbank(Vista, {3350., -902., 221.}, 708., 213., .77, Dusk, Silver);
            Terra::Cloudbank(Vista, {3247., 1284., -12.}, 624., 117., 4.81, Dusk, Silver);
            Terra::Cloudbank(Vista, {3321., 1546., 71.}, 581., 231., 5.38, Dusk, Silver.Shade(.73));
            V Moon(2570, 522, 137);
            Disc(Moon, 92, 0xc4edff);
        }
        else if (Is(Coast::Coral))
        {
            const Finish Cumulus(0xffdfbc, .95, 0., .81), Shade(0x7395ae, .95, 0., .61);
            Terra::Cloudbank(Vista, {3991., -871., 84.}, 794., 368., 1.27, Shade, Cumulus);
            Terra::Cloudbank(Vista, {3927., -639., 137.}, 399., 128., 4.46, Shade.Shade(1.18), Cumulus);
            Terra::Cloudbank(Vista, {3887., 963., 41.}, 788., 317., 2.66, Shade, Cumulus);
            Terra::Cloudbank(Vista, {3687., 114., 274.}, 302., 111., 4.74, Shade.Shade(1.23), Cumulus);
        }
        else if (Is(Coast::Cove))
            Disc({1910, 742, 23}, 74, 0xffbd5d);
        else if (Is(Coast::Rift))
            RiftLight();
    }

    void Landmarks()
    {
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

// The pier and the water share one component. Section zero uses the
// landscape finish library. Section one uses the same wave model as Haven.
void FishingGrid::Install(UProceduralMeshComponent *Ground, const FString &Spot)
{
    const Fishery &Site = FishingPlace(Spot);
    const bool Fast = Site.Kind == Coast::Creek || Site.Kind == Coast::Falls;
    const bool Night = Site.Kind == Coast::Bay || Site.Kind == Coast::Rift;
    const double Lane = ReflectionLane(Site.Kind);
    TArray<V> Points, Normals;
    TArray<int32> Indices;
    TArray<FVector2D> Drift;
    TArray<FColor> Dyes;
    TArray<FProcMeshTangent> Tangents;
    Points.Reserve(Rows * Columns);
    Normals.Reserve(Rows * Columns);
    Tangents.Reserve(Rows * Columns);
    Dyes.Reserve(Rows * Columns);
    Drift.Reserve(Rows * Columns);
    Indices.Reserve(6 * (Rows - 1) * (Columns - 1));
    for (int J = 0; J < Rows; ++J)
        for (int I = 0; I < Columns; ++I)
        {
            const V P = Point(I, J);
            // Keep the reflection lane in view, but quiet the water at
            // the end of the line and in the shadow of the pier.
            const double Angle = P.Y / (1550. + P.X);
            const double Rim = FMath::SmoothStep(.18, .36, FMath::Abs(Angle));
            const double Depth = FMath::SmoothStep(-170., 1820., P.X);
            const double Band = 1. - FMath::SmoothStep(.0, .097, FMath::Abs(Angle - Lane));
            const double Shade = (1. - FMath::SmoothStep(130., 395., FMath::Abs(P.X))) *
                                 (1. - FMath::SmoothStep(-44., 93., P.Y));
            const double Float = (1. - FMath::SmoothStep(0., 140., FMath::Abs(P.Y - 183.))) *
                                 (1. - FMath::SmoothStep(80., 282., FMath::Abs(P.X)));
            const double Curl = .5 + .25 * sin(.034 * P.X + .013 * P.Y) + .25 * cos(.025 * P.X - .011 * P.Y);
            const double Light = (.13 + .26 * Band + .22 * Curl) * (1. - .83 * Shade) * (1. - .72 * Float);
            const double Thin = .35 + .18 * Depth + .14 * Rim + .21 * Band * Curl;
            double Foam = Fast ? .46 * Rim * Curl : 0.;
            if (Site.Kind == Coast::Falls)
                for (const Cascade &Fall : Steps)
                {
                    const V Pool = Fall.Lip - V(64, 0, Fall.Drop - 8);
                    if (Pool.Z < 13.)
                    {
                        const double Distance = V::Dist2D(P, Pool) / Fall.Width;
                        Foam = FMath::Max(Foam, (.73 + .25 * Curl) * (1. - FMath::SmoothStep(.21, .96, Distance)));
                    }
                }
            Dyes.Add(FLinearColor(Foam, Light, .72 * Shade + .34 * Float, Thin).GetClamped().ToFColor(false));
            const int K = Points.Add(P);
            Normals.Add(V(.028 * sin(.041 * P.X - .013 * P.Y), .022 * cos(.079 * P.X + .008 * P.Y), 1.).GetSafeNormal());
            Tangents.Emplace(1.f, 0.f, 0.f);
            Drift.Emplace(-.33 * P.X, .14 * P.Y);
            if (I && J)
                Indices.Append({K - Columns - 1, K - 1, K - Columns, K - Columns, K - 1, K});
        }
    Ground->CreateMeshSection(1, Points, Indices, Normals, Drift, {}, {}, {}, Dyes, Tangents, false);
    auto *Sea = QuestAssets::Startup<UMaterialInterface>(Ground->GetWorld(), TEXT("/Game/M_Sea.M_Sea"));
    if (!ensure(Sea))
        return;
    auto *Pond = Ground->CreateDynamicMaterialInstance(1, Sea);
    Pond->SetVectorParameterValue(TEXT("Deep"), Finish(Site.Deep).Color);
    Pond->SetVectorParameterValue(TEXT("Glass"), Finish(Site.Shallows).Color);
    Pond->SetVectorParameterValue(TEXT("Below"), Finish(Site.Crest).Color);
    Pond->SetVectorParameterValue(TEXT("Sun"), FLinearColor(.92, Lane, .34));
    Pond->SetVectorParameterValue(TEXT("Light"), Finish(Site.Horizon).Color * (Night ? .88f : 1.15f));
    Pond->SetScalarParameterValue(TEXT("Chop"), Fast ? .31f : .14f);
    Pond->SetScalarParameterValue(TEXT("RippleStrength"), Fast ? 1.f : .25f);
}

TArray<FVector4> CascadeSources()
{
    // Niagara reads the same lips and drop heights as the water sheets.
    TArray<FVector4> Sources;
    for (const Cascade &Fall : Steps)
    {
        Sources.Emplace(Fall.Lip, Fall.Width);
        Sources.Emplace(Fall.Drop, 0., 0., 0.);
    }
    return Sources;
}

DriftCue FishingShore(Mesh &Ground, Mesh &Vista, Mesh &Dust, Mesh &Mist, int Zone, int Sub, const FString &Destination)
{
    const Fishery &Site = FishingPlace(Destination);
    Landing Painter(Ground, Vista, Dust, Mist, Zone, Sub, Site);
    Painter.Prepare();
    Painter.Landmarks();
    DriftCue Cue;
    Cue.ShoreCount = 61 + (Site.Kind == Coast::Falls ? UE_ARRAY_COUNT(Steps) * (29 + 33) : 0);
    Cue.Firefly = DriftCue::Paint(Finish(Site.Kind == Coast::Pond ? 0xffd758 : Site.Crest, .86, 0, 1.42));
    return Cue;
}

#if WITH_EDITOR
// Compare the rendered endpoints to the scenery's double-precision sheet.
bool CheckCascade(int32 Slot, double Time, V Center, V Scale, FQuat Turn, FVector4 Lean)
{
    // Match the CPU VM's trigonometry. On ARM even a tiny error in
    // speed can wrap a streak to the other end of the sheet.
    auto VMSin = [](float A) { return VectorGetComponent(VectorSin(VectorSetFloat1(A)), 0); };
    auto VMCos = [](float A) { return VectorGetComponent(VectorCos(VectorSetFloat1(A)), 0); };
    const Cascade &Fall = Steps[Slot / 62];
    const int I = Slot % 62;
    if (I < 29)
    {
        const double Phase = I * .133 + Time * (1.01 + .15 * VMCos(I * 7.f)) * (159. / Fall.Drop);
        const double T = .11 + .83 * (Phase - floor(Phase)), U = .46 * VMSin(I * 3.51f);
        const V End = Turn.GetAxisZ() * Scale.Z + Right * Lean.X;
        return (Center + End).Equals(Fall.At(U, T) + Front * 5., .1) &&
               (Center - End).Equals(Fall.At(U, T + .14) + Front * 5., .1) &&
               FMath::IsNearlyEqual(Scale.Y, FMath::Abs(2.43 * sin(Circle * Phase)), .01);
    }
    const int J = I - 29;
    const V Basin = Fall.Lip - V(75, 0, Fall.Drop - 8.);
    auto MatchesDrop = [&](double Sine, double Cosine)
    {
        const double Phase = Time * (1.28 + .34 * Sine) + .159 * J;
        const double T = Phase - floor(Phase);
        const V Point = Basin + V(-41. * T, (.62 + .12 * T) * Fall.Width * VMSin(J * 1.49f),
                                  T * (153. + 79. * VMSin(4.f * J)) * (1. - T));
        return Center.Equals(Point, .1) && Scale.Equals(V((3.8 + 1.8 * Cosine) * sin(T * UE_DOUBLE_PI)), .01);
    };
#if PLATFORM_CPU_ARM_FAMILY
    // VectorVM can fuse sin(j) and cos(j) into a more accurate pair on ARM.
    const auto Angle = VectorSetFloat1(float(J));
    VectorRegister4Float Sine, Cosine;
    VectorSinCos(&Sine, &Cosine, &Angle);
    if (MatchesDrop(VectorGetComponent(Sine, 0), VectorGetComponent(Cosine, 0)))
        return true;
#endif
    return MatchesDrop(VMSin(float(J)), VMCos(float(J)));
}
#endif

// The way back meets the same timber, moorings and crooked light at
// the left edge of the trail. Build them into this visit's landscape,
// so they stand still and keep casting shadows after combat resumes.
void TrailLanding(Mesh &Ground, Mesh &Mist, const FString &Spot)
{
    TGuardValue<bool> Cuts(Ground.FinishCuts, true);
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
        Boardwalk(Ground, Plank + V(0., 152., 9.), 304., Timber.Shade(Wear.FRandRange(.84, 1.14)), I);
        Ground.Oval(V(Plank.X, -455, -1.4), V(3.2, 3.2, 2.1), Forging::BlueSteel, 8, true);
    }
    for (int I = 0; I < 21; ++I)
    {
        const V P(Wear.FRandRange(-131, 129), Wear.FRandRange(-385, -330), -4.3);
        const double R = Wear.FRandRange(3, 11);
        Ground.Oval(P, V(R, R * 1.21, R * .47), Finish(Grain::Rock, Site.Stone, .57).Shade(Wear.FRandRange(.92, 1.85)), 7, true);
    }
}

// A few tapered reflections can move independently of the shoreline. The
// clock is visual only and never samples the fishing or encounter RNG.
void FishingSurface(Mesh &Water, const FString &Destination, double Time)
{
    const Fishery &Site = FishingPlace(Destination);
    const bool Rapids = Site.Kind == Coast::Creek || Site.Kind == Coast::Falls;
    const double Lane = ReflectionLane(Site.Kind);
    const Finish Bright(Grain::Water, Site.Crest, .36, 0., .52);
    const Finish Quiet(Grain::Water, Site.Shallows, .25, 0., .12);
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
}
} // namespace Meadow::Country

#if WITH_DEV_AUTOMATION_TESTS
#include "GameplayAssetTests.h"

namespace Meadow::Country
{
static void CheckShore(FAutomationTestBase &Test, UProceduralMeshComponent *Part, Mesh &M, const FString &Name,
                       std::initializer_list<Grain> Required, int32 First = 0)
{
    M.Apply(Part, nullptr);
    const auto *Section = Part->GetProcMeshSection(0);
    if (!Test.TestNotNull(Name, Section))
        return;
    TSet<Grain> Found;
    int Bad = 0;
    for (int I = First; I < Section->ProcVertexBuffer.Num(); ++I)
    {
        const auto &Vtx = Section->ProcVertexBuffer[I];
        const Grain Kind = Grain(Vtx.Color.A);
        Bad += Kind >= Grain::Count || Vtx.UV1.Y >= 0. || Vtx.Position.ContainsNaN() ||
               (Profile(Kind).Metal > .5f) != (Vtx.UV0.Y > .5);
        Found.Add(Kind);
    }
    const auto &Indices = Section->ProcIndexBuffer;
    int Mixed = 0;
    for (int I = 0; I + 2 < Indices.Num(); I += 3)
    {
        const auto &Vertices = Section->ProcVertexBuffer;
        const uint8 Role = Vertices[Indices[I]].Color.A;
        Mixed += Role != Vertices[Indices[I + 1]].Color.A || Role != Vertices[Indices[I + 2]].Color.A;
    }
    Test.TestEqual(Name + TEXT(" invalid finish vertices"), Bad, 0);
    Test.TestEqual(Name + TEXT(" triangles spanning finish IDs"), Mixed, 0);
    for (Grain Kind : Required)
        Test.TestTrue(FString::Printf(TEXT("%s finish %d"), *Name, int(Kind)), Found.Contains(Kind));
}

// M_Meadow and M_Verge flip their lighting normals on back faces.
static int ReversedShoreFaces(const FProcMeshSection &Section, Grain Kind)
{
    int Reversed = 0;
    for (int I = 0; I < Section.ProcIndexBuffer.Num(); I += 3)
    {
        const auto &A = Section.ProcVertexBuffer[Section.ProcIndexBuffer[I]];
        if (A.Color.A != uint8(Kind))
            continue;
        const auto &B = Section.ProcVertexBuffer[Section.ProcIndexBuffer[I + 1]];
        const auto &C = Section.ProcVertexBuffer[Section.ProcIndexBuffer[I + 2]];
        const V Face = (C.Position - A.Position) ^ (B.Position - A.Position);
        Reversed += (Face | (A.Normal + B.Normal + C.Normal)) <= 0.;
    }
    return Reversed;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestFishingScenery, "Quest.Environment.FishingScenery",
                                EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestFishingScenery::RunTest(const FString &Parameters)
{
    auto *Part = NewObject<UProceduralMeshComponent>();
    for (const Fishery &Site : Charts)
    {
        Mesh Ground(false), Vista(false), Dust(false), Mist(false);
        Landing Painter(Ground, Vista, Dust, Mist, 10, 1, Site);
        Painter.Prepare();
        const int32 FirstLandmark = Vista.FirstVertex();
        Painter.Landmarks();
        const FString Name(Site.Name);
        CheckShore(*this, Part, Ground, Name + TEXT(" bank"), {Grain::Water, Grain::Wood, Grain::Iron});
        CheckShore(*this, Part, Vista, Name + TEXT(" landscape"), {Grain::Rock}, FirstLandmark);
        if (Site.Kind == Coast::Bay)
        {
            Mesh Boat(false);
            Sailing(Boat, .47);
            CheckShore(*this, Part, Boat, Name + TEXT(" vessel"),
                       {Grain::Wood, Grain::Bronze, Grain::Crystal, Grain::Cord, Grain::Canvas,
                        Grain::WashedLinen, Grain::Braid, Grain::Water});
            const auto *First = Part->GetProcMeshSection(0);
            if (!First)
                return false;
            TestEqual(TEXT("Reversed sail braid triangles"), ReversedShoreFaces(*First, Grain::Braid), 0);
            const auto Previous = First->ProcVertexBuffer;
            Mesh Gust(false);
            Sailing(Gust, 1.24);
            Gust.Apply(Part, nullptr);
            const auto *Next = Part->GetProcMeshSection(0);
            if (!TestTrue(TEXT("The same ship rolls under both gusts"),
                          Next && Previous.Num() == Next->ProcVertexBuffer.Num()))
                return false;
            TestEqual(TEXT("Reversed sail braid triangles in the gust"), ReversedShoreFaces(*Next, Grain::Braid), 0);
            int Loose = 0, Billowing = 0;
            for (int I = 0; I < Previous.Num(); ++I)
            {
                const auto &A = Previous[I], &B = Next->ProcVertexBuffer[I];
                const Grain Kind = Grain(A.Color.A);
                if (Kind == Grain::Water || Kind == Grain::Wood)
                    continue;
                // Allow a tenth of a millimetre for the radial samples of
                // a tilted spar. The sail, emblems and ports use a fixed cut.
                Loose += A.Color.A != B.Color.A || !A.UV2.Equals(B.UV2, .01) || FMath::Abs(A.UV3.X - B.UV3.X) > .01;
                Billowing += Kind == Grain::Braid && !A.Position.Equals(B.Position, 1.);
            }
            TestTrue(TEXT("The embroidered sail moves with the gust"), Billowing > 0);
            TestEqual(TEXT("Rigging, cloth and fittings with sliding grain"), Loose, 0);
        }
    }

    // Two-sided lighting flips the normal on back faces. The lit side
    // of a pad must face the sky and the folded blades must face the pier.
    Mesh Plants(false), Vista(false), Dust(false), Mist(false);
    Landing Pond(Plants, Vista, Dust, Mist, 10, 1, FishingPlace(TEXT("Misty Pond")));
    Pond.Lily(V::ZeroVector, 40., false);
    const int32 ReedStart = Plants.FirstVertex();
    Pond.Reed(V::ZeroVector, 110., 0x567832);
    Plants.Apply(Part, nullptr);
    const auto *Leaves = Part->GetProcMeshSection(0);
    const auto &Indices = Leaves->ProcIndexBuffer;
    const auto &Vertices = Leaves->ProcVertexBuffer;
    bool Pinned = false, Free = false;
    for (int I = ReedStart; I < Vertices.Num(); ++I)
    {
        const auto &Blade = Vertices[I];
        Pinned |= Blade.Position.IsNearlyZero() && Blade.UV3.Y == -1.;
        Free |= Blade.Position.Z > 80. && Blade.UV3.Y < -1.5;
    }
    TestTrue(TEXT("Reed roots stay fixed and tips catch the wind"), Pinned && Free);
    int Backwards = 0;
    for (int I = 0; I < Indices.Num(); I += 3)
    {
        const auto &A = Vertices[Indices[I]], &B = Vertices[Indices[I + 1]], &C = Vertices[Indices[I + 2]];
        const V Face = (C.Position - A.Position) ^ (B.Position - A.Position);
        Backwards += (Face | (A.Normal + B.Normal + C.Normal)) < 0.;
    }
    TestEqual(TEXT("Reversed lily and reed triangles"), Backwards, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestFishingWater, "Quest.Environment.FishingWater",
                                EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestFishingWater::RunTest(const FString &Parameters)
{
    using Grid = FishingGrid;
    FTestWorldWrapper World;
    if (!QuestAssets::PrimeTestWorld(World, *this))
        return false;
    auto *Part = NewObject<UProceduralMeshComponent>(World.GetTestWorld());
    for (const Fishery &Site : Charts)
    {
        const FString Name(Site.Name);
        Mesh Ground(false), Vista(false), Dust(false), Mist(false);
        const auto Cue = FishingShore(Ground, Vista, Dust, Mist, 10, 1, Name);
        TestEqual(Name + TEXT(" fireflies and spray"), Cue.ShoreCount, Site.Kind == Coast::Falls ? 309 : 61);
        const Finish Light(Site.Kind == Coast::Pond ? 0xffd758 : Site.Crest, .86, 0, 1.42);
        TestTrue(Name + TEXT(" firefly tint"), Cue.Firefly.Equals(DriftCue::Paint(Light)));
        TestEqual(Name + TEXT(" no baked particles"), Dust.FirstVertex(), 0);
        Ground.Apply(Part, nullptr);
        int Painted = 0;
        for (const auto &P : Part->GetProcMeshSection(0)->ProcVertexBuffer)
            Painted += P.Position.Z == -30. && P.Color.A == uint8(Grain::Painted) && P.Normal.Z > .99;
        TestTrue(Name + TEXT(" no painted water sheet in ground"), Painted < Grid::Rows);

        Grid::Install(Part, Name);
        auto *Pond = Cast<UMaterialInstanceDynamic>(Part->GetMaterial(1));
        const auto *Water = Part->GetProcMeshSection(1);
        if (!TestTrue(Name + TEXT(" uses the shared sea"), Pond && Pond->GetMaterial()->GetFName() == TEXT("M_Sea")) ||
            !TestTrue(Name + TEXT(" covers the full grid"), Water && !Water->bEnableCollision &&
                      Water->ProcVertexBuffer.Num() == Grid::Rows * Grid::Columns &&
                      Water->ProcIndexBuffer.Num() == 6 * (Grid::Rows - 1) * (Grid::Columns - 1)))
            continue;
        const bool Rapids = Site.Kind == Coast::Creek || Site.Kind == Coast::Falls;
        TestEqual(Name + TEXT(" ripple strength"), Pond->K2_GetScalarParameterValue(TEXT("RippleStrength")),
                  Rapids ? 1.f : .25f);
        TestTrue(Name + TEXT(" deep tint"), Pond->K2_GetVectorParameterValue(TEXT("Deep")).Equals(Finish(Site.Deep).Color));
        bool Valid = true;
        for (int K = 0; K < Water->ProcVertexBuffer.Num(); ++K)
        {
            const auto &P = Water->ProcVertexBuffer[K];
            Valid &= P.Position.Equals(Grid::Point(K % Grid::Columns, K / Grid::Columns)) &&
                     P.Normal.IsNormalized() && P.Normal.Z > .99 && !P.UV0.ContainsNaN();
        }
        TestTrue(Name + TEXT(" follows the original shoreline through the near edge"), Valid);
        Mesh Trail(false), Air(false);
        TrailLanding(Trail, Air, Name);
        Trail.Apply(Part, nullptr);
        TestTrue(Name + TEXT(" no water left on return"), Part->GetProcMeshSection(1)->ProcIndexBuffer.IsEmpty());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestFishingPier, "Quest.Environment.FishingPier",
                                EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestFishingPier::RunTest(const FString &Parameters)
{
    auto *Part = NewObject<UProceduralMeshComponent>();
    for (const Fishery &Site : Charts)
    {
        Mesh Ground(false), Vista(false), Dust(false), Mist(false), Return(false);
        Landing Shore(Ground, Vista, Dust, Mist, 10, 1, Site);
        Shore.Pier();
        CheckShore(*this, Part, Ground, Site.Name, {Grain::Wood, Grain::Iron, Grain::Bronze, Grain::Cord, Grain::Water});
        if (const auto *Dock = Part->GetProcMeshSection(0))
            TestEqual(FString(Site.Name) + TEXT(" reversed pier cord"), ReversedShoreFaces(*Dock, Grain::Cord), 0);
        TrailLanding(Return, Mist, Site.Name);
        CheckShore(*this, Part, Return, FString(Site.Name) + TEXT(" return"), {Grain::Wood, Grain::Bronze, Grain::Cord, Grain::Rock});
        if (const auto *LandingPart = Part->GetProcMeshSection(0))
            TestEqual(FString(Site.Name) + TEXT(" reversed return cord"), ReversedShoreFaces(*LandingPart, Grain::Cord), 0);
    }
    Mesh Pail, Bail;
    Angling::BuildBucket(Pail, Bail);
    CheckShore(*this, Part, Pail, TEXT("Pail"), {Grain::Wood, Grain::Steel, Grain::Water});
    CheckShore(*this, Part, Bail, TEXT("Handle"), {Grain::Steel, Grain::Leather});
    TArray<V> Rest;
    for (double Load : {0., 1.})
    {
        Mesh Pole, Line(false);
        const V Tip = Rod(Pole, Load, 2. * Load);
        CheckShore(*this, Part, Pole, TEXT("Rod"), {Grain::Wood, Grain::Leather, Grain::Bronze, Grain::Iron});
        // Both the bent cane and the moving crank grip must carry their rest grain.
        TArray<V> Pattern;
        for (const auto &P : Part->GetProcMeshSection(0)->ProcVertexBuffer)
            if (P.Color.A == uint8(Grain::Wood))
                Pattern.Emplace(P.UV2.X, P.UV2.Y, P.UV3.X);
        if (Load == 0.)
        {
            TestTrue(TEXT("Resting line starts at the tip"), Tip.Equals(Up * 213.));
            Rest = MoveTemp(Pattern);
        }
        else if (TestEqual(TEXT("Rod sample count"), Pattern.Num(), Rest.Num()))
        {
            int32 Shifted = 0;
            for (int32 I = 0; I < Rest.Num(); ++I)
                Shifted += !Pattern[I].Equals(Rest[I], .0001);
            TestEqual(TEXT("Wood samples sliding under load"), Shifted, 0);
        }
        CastLine(Line, Tip, .4, Load, 1., 0.);
        CheckShore(*this, Part, Line, TEXT("Cast"), {Grain::Cord, Grain::Wood, Grain::Water});
    }
    return true;
}
} // namespace Meadow::Country
#endif

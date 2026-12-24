#include "Meadow.h"
#include "HavenMap.h"
#include "QuestTerrainArt.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"

namespace Hearth
{
using Meadow::Finish;
using Meadow::Mesh;
using Meadow::V;
namespace Terra = Meadow::Terra;
const V District(0, -45300, 0), Z(0, 0, 1), East(0, 1, 0), South(-1, 0, 0);
const Finish House(0xcd9452), Beam(0x633223), Brass(0xe39134, .51, .49), Gilt(0xffcf61, .39, .4, .19),
    Shale(0x41465a), Slate(0x62788c), Iron(0x222436, .66, .36), Stone(0x928b82), Char(0x332b35),
    Fir(0x195045), Water(0x13618a, .49, .08, .11), Tile(0x185879), Tide(0x2dc4c7, .57, .16, .31),
    Wine(0xba2635), Window(0xffac25, .72, 0, 1.48), Flame(0xff751d, .62, 0, 2.21),
    Candle(0xffd95d, .75, 0, 3.39);
V Land(Trials::P Pin)
{
    return V((450 - Pin.Y) / sin(FMath::DegreesToRadians(Angle)), Pin.X - 800, 0);
}
// The village is viewed obliquely from the south. Keep the canopy
// broken into groups, with warmer branch tips facing the high sun.
void Pine(Mesh &M, V O, double S, int Seed)
{
    const double Lean = .084 * sin(3.81 * Seed);
    const V Axis = Z + East * Lean;
    M.Stem(O - Z * 5., O + Axis * (S * .69), S * .061, S * .023, Beam, 7);
    for (int J = 0; J < 4; ++J)
    {
        const double Base = .12 + .178 * J;
        const double Radius = S * (.357 - J * .052);
        const V Tip = O + Axis * (S * (Base + .453));
        const Finish Foliage = Terra::Blend(0x143633, 0x528359, .16 * J + .11 * cos(1.23 * Seed));
        M.Patch(17, 4, [&](int I, int K) -> Mesh::PatchSample {
            if (K == 3)
                return {Tip, Z, Foliage.Shade(1.24)};
            const double A = (I % 16) * Trials::Tau / 16. + J * .71 + Seed * 1.33;
            const V N(cos(A), sin(A), 0.);
            const double Reach = 1. + .086 * sin(3. * A + Seed) + (I % 2 ? -.114 : .069);
            const double Bow = .039 * sin(5. * A - Seed) - (I % 2 ? 0. : .046);
            const V P = O + Axis * (S * (Base + K * .104 + Bow * (1. - K * .33)));
            const double R = Radius * (K == 0 ? Reach : K == 1 ? .74 : .44);
            const double T = .79 + .17 * K + .093 * cos(7.6 * A);
            return {P + N * R, (N + Z * (.27 + K * .39)).GetSafeNormal(), Foliage.Shade(T)};
        });
    }
}

// Stone flags are beveled along the direction of each path. The chipped
// corners and dark grout still read when a path is only twenty pixels wide.
void Flag(Mesh &M, V P, V Along, V Across, double X, double Y, Finish Dye)
{
    const double Key = P.X * .139 + P.Y * .083;
    M.Patch(9, 3, [&](int I, int J) -> Mesh::PatchSample {
        if (J == 2)
            return {P + Z * 2.61, Z, Dye.Shade(1.13)};
        const int K = I % 8;
        const double A = .21 + .14 * cos(3.6 * K + Key);
        const double B = .24 + .11 * sin(2.9 * K + Key);
        const double U = (K < 2 || K > 5 ? 1. : -1.) * (K == 1 || K == 2 || K == 5 || K == 6 ? 1. - A : 1.);
        const double W = (K < 4 ? -1. : 1.) * (K == 0 || K == 3 || K == 4 || K == 7 ? 1. - B : 1.);
        const V Corner = Along * (U * X) + Across * (W * Y);
        const V N = (Along * U + Across * W + Z * (J ? 5.6 : .76)).GetSafeNormal();
        return {P + Corner * (J ? .84 : 1.) + Z * (J ? 2.46 : .11), N, Dye.Shade(J ? 1.03 : .48)};
    });
}

void Lane(Mesh &M, V A, V B, FRandomStream &R)
{
    const V Run = B - A, Along = Run.GetSafeNormal(), Across = (Run ^ Z).GetSafeNormal();
    const int Steps = FMath::Max(1, FMath::RoundToInt(Run.Size() / 13.));
    auto At = [&](double T) { return A + Run * T + Across * (sin(Trials::Tau * T) * 5.); };
    // A dark bed of earth with a worn grassy edge visible behind the
    // stones. Its ends tuck under the circular foundations of both rooms.
    M.Patch(7, Steps + 1, [&](int I, int J) -> Mesh::PatchSample {
        const double T = J / double(Steps);
        const double Width = 18. + 1.11 * sin(.034 * Run.Y + J);
        const double Verge = FMath::SmoothStep(1.34, 3., FMath::Abs(I - 3.));
        const V P = At(T) + Across * ((I - 3) * Width / 3.) - Z * (Verge * 2.8);
        return {P, Z, Terra::Blend(0x614236, 0x43553c, Verge)};
    });
    for (int K = 0; K < Steps; ++K)
    {
        const V L = At(K / double(Steps)), Q = At((K + 1.) / Steps);
        const V Mid = (L + Q) * .5;
        if ((Mid - A).SizeSquared() < 52. * 52. || (Mid - B).SizeSquared() < 52. * 52.)
            continue;
        const V U = (Q - L).GetSafeNormal(), W = (U ^ Z).GetSafeNormal();
        const double H = (Q - L).Size() * .479;
        const Finish Stonework = Terra::Blend(0x756356, 0xb49670, R.FRandRange(.12, .86));
        if (K % 3)
            Flag(M, Mid + W * R.FRandRange(-1.33, 1.33), U, W, H, R.FRandRange(8.6, 11.4), Stonework);
        else
            for (int S : {-1, 1})
                Flag(M, Mid + W * (5.4 * S), U, W, H, 5.11, Stonework.Shade(S > 0 ? .81 : 1.14));
    }
}

void Landscape(Mesh &M, const Trials::List &Rooms)
{
    FRandomStream R(3864), Trail(1742), Brush(3276);
    M.Block({0, 0, -28}, {766, 1060, 21}, Finish(0x112d33));
    auto Nearest = [](V P) {
        double D = 1.e10;
        for (const auto &Node : Plot)
            D = FMath::Min(D, (P - Land(Node)).SizeSquared());
        return sqrt(D);
    };
    auto Turf = [](double X, double Y) {
        return -2.8 + 1.54 * cos(.019 * X) * sin(.024 * Y) + .56 * cos(.053 * Y - .032 * X);
    };
    // Near the buildings the grass has worn back into ochre. Deep cool
    // green shades the forest edge and the footings under the terraces.
    M.Patch(93, 89, [&](int I, int J) -> Mesh::PatchSample {
        const double X = (I - 46) * 14.6, Y = J * 15. - 902.;
        const V P(X, Y, Turf(X, Y));
        const double Distance = Nearest(P);
        const double Clearing = FMath::SmoothStep(59., 134., Distance);
        const double Edge = FMath::SmoothStep(118., 246., Distance);
        const double Sun = .43 + .15 * cos(Y * .019) * sin(X * .011) + .22 * cos(X * .032 + Y * .01) +
                           .13 * sin(Y * .051 + X * .042) + .072 * cos(.089 * Y - .037 * X);
        Finish Grass = Terra::Blend(0x25463c, 0x77964b, Sun);
        Grass = Terra::Blend(0x605339, Grass, .43 + .57 * Clearing);
        Grass = Terra::Blend(Grass, 0x192f32, Edge * .86);
        return {P, Z, Grass.Shade(.62 + .38 * FMath::SmoothStep(54., 83., Distance))};
    });
    TArray<TPair<V, V>> Roads;
    for (int I = 0; I < Rooms.Num() && I < Count; I++)
    {
        const auto View = Rooms[I]->AsObject();
        const V P = Land(Plot[I]);
        M.Stem(P - Z * 6, P + Z * 2, 66, 57, Finish(0x504642), 36);
        for (auto &Link : View->GetArrayField(TEXT("parents")))
        {
            const int Previous = Link->AsNumber();
            if (Previous < 0 || Previous >= Count)
                continue;
            const V From = Land(Plot[Previous]);
            Roads.Emplace(From, P);
            Lane(M, From, P, Trail);
        }
    }
    auto Roadside = [&](V O, double Gap) {
        for (const auto &Track : Roads)
            if (FMath::PointDistToSegment(O, Track.Key, Track.Value) < Gap)
                return true;
        return false;
    };
    // Low split rails pick out the edges of the clearing. Place them
    // beyond the engraved room labels and keep every route unobstructed.
    auto Rail = [&](Trials::P A, Trials::P B, int Phase) {
        const V Begin = Land(A), End = Land(B);
        const V Side = ((End - Begin) ^ Z).GetSafeNormal();
        V Last;
        bool HasPost = false;
        for (int I = 0; I < 5; ++I)
        {
            const double T = I / 4., Wobble = sin(Phase + 3.7 * I);
            V Foot = FMath::Lerp(Begin, End, T) + Side * (8. * sin(T * UE_DOUBLE_PI) + Wobble);
            if (Roadside(Foot, 28.) || Nearest(Foot) < 95.)
            {
                HasPost = false;
                continue;
            }
            Foot.Z = Turf(Foot.X, Foot.Y) - 1.4;
            const V Cap = Foot + Z * (18. + Wobble * 2.3) + East * Wobble;
            const Finish Bark(0x5c3d2d, .91, 0., .083), Cut(0x9f7646, .84, 0., .11);
            M.Stem(Foot, Cap, 3.6, 2.87, Bark, 5);
            M.Stem(Cap, Cap + Z * 2., 3.1, 1., Cut, 5);
            if (HasPost)
                for (double H : {7., 14.})
                    M.Stem(Last + Z * H, Foot + Z * H, 1.83, 1.83, H < 10. ? Bark : Cut, 4);
            if (!I)
            {
                M.Stem(Cap + Z, Cap + Z * 5., 4., 3., Iron, 6);
                M.Stem(Cap + Z * 5., Cap + Z * 13., 3.7, 4.3, Finish(0xffad45, .82, 0., 1.13), 6);
                M.Stem(Cap + Z * 13., Cap + Z * 18., 6., 1., Brass, 6);
            }
            Terra::Outcrop(M, Foot + Side * 5., {6., 8., 4.}, Slate, .53);
            Last = Foot;
            HasPost = true;
        }
    };
    Rail({139., 283.}, {227., 216.}, 1);
    Rail({733., 172.}, {821., 184.}, 2);
    Rail({841., 194.}, {912., 251.}, 4);
    Rail({969., 584.}, {901., 681.}, 5);
    Rail({115., 590.}, {208., 669.}, 7);
    for (int I = 0; I < 384; ++I)
    {
        const double U = R.FRandRange(-42., 1120.), VY = R.FRandRange(-36., 953.);
        V O = Land({U, VY});
        const double Near = Nearest(O);
        const bool Far = U < 51. || U > 1013. || VY < 117. || VY > 812.;
        const double Height = Far ? R.FRandRange(68., 134.) : R.FRandRange(35., 69.);
        if ((Far && Near > 146.) || (Near > 116. && I % 6 == 0 && !Roadside(O, 43.)))
            Pine(M, O - Z * 4., Height, I);
        else if (Near > 84. && I % 3 == 0 && !Roadside(O, 29.))
        {
            const double W = R.FRandRange(5., 15.);
            const Finish Rock = Terra::Blend(Shale, Stone, R.FRandRange(.14, .57));
            Terra::Outcrop(M, O - Z * 4., V(1.02, 1.27, .94) * W, Rock, .52);
            Terra::Outcrop(M, O + V(-.48, 1.13, -.1) * W - Z * 3., V(.73, .68, .58) * W, Rock, .36);
        }
    }
    for (int I = 0; I < 457; ++I)
    {
        const double X = Brush.FRandRange(-487., 478.), Y = Brush.FRandRange(-818., 284.);
        const V P(X, Y, Turf(X, Y) - 1.);
        if (Nearest(P) < 69. || Roadside(P, 22.))
            continue;
        const double H = Brush.FRandRange(5., 13.);
        const Finish Moss = Terra::Blend(0x4f7738, 0x98ae43, Brush.FRandRange(.06, .93));
        const double Heading = I * 4.1;
        for (int K = 0; K < 6; ++K)
        {
            const double A = Heading + K * 2.4;
            const V Out(cos(A), sin(A), 0.), Side = (Out ^ Z) * H * .19;
            const V Rib = P + Out * (.36 * H) + Z * (.53 * H);
            const V End = P + Out * (.78 * H) + Z * H * (.44 + .28 * cos(K * 3.49));
            M.Tri(P, Rib - Side, End, Moss.Shade(.73), Z);
            M.Tri(P, Rib + Side, End, Moss.Shade(1.21), Z);
        }
        if (I % 7 == 1)
        {
            // Pockets of meadow flowers, small enough to stay subordinate
            // to the room gems even at the edge of the dark wood.
            const Finish Bloom(I % 3 == 0 ? 0xaf8cc6 : I % 3 == 1 ? 0xffbd50 : 0xe2cca6, .89, 0., .26);
            for (int J = 0; J < 4; ++J)
            {
                const double A = Heading + J * 2.41, Reach = J * 2.91;
                const V Root = P + V(cos(A), sin(A), 0.) * Reach;
                const V Head = Root + V(.7, cos(A), .72 * H + 2.3 * sin(A));
                M.Tri(Root - East * 1.3, Root + East * 1.3, Head, Moss, South);
                M.Oval(Head, {1.96, 2.17, 1.76}, Bloom.Shade(.79 + .13 * J), 5, true);
            }
        }
    }
}
struct Hall
{
    Mesh &M;
    const bool Lit;
    const int Tier;
    Finish Wall, Roof, Rim, Oak, Glow, Cloth;
    Hall(Mesh &Out, bool Built, int Level, Finish TileColor)
        : M(Out), Lit(Built), Tier(Level), Wall(Built ? House : Slate), Roof(Built ? TileColor : Shale),
          Rim(Built ? Brass : Iron), Oak(Built ? Beam : Char), Glow(Built ? Window : Iron),
          Cloth(Built ? Wine : Shale)
    {
    }
    void Banner(V P, double H)
    {
        const V Tip = P + Z * H;
        M.Stem(P, Tip, 2, 1.2, Oak);
        M.Oval(Tip, {2.7, 2.7, 3.4}, Rim, 8, true);
        auto Pennant = [&](double I, double J) {
            const double U = I / 10., T = J / 4.;
            const double Fold = sin(7.9 * U + .7 * T);
            return Tip + V(3.3 * Fold, -28. * U + 5.4 * sin(T * UE_DOUBLE_PI) * U,
                           -2.7 - T * (14. - 3. * U) - 8. * U + 2. * Fold);
        };
        M.Cloth(Pennant, 10, 4, Cloth.Shade(1.39));
        for (int I = 0; I < 10; ++I)
            M.Quad(Pennant(I, 0.) + South, Pennant(I + 1, 0.) + South,
                   Pennant(I + 1, .42) + South, Pennant(I, .42) + South, Rim, South);
    }

    void Cask(V P, double Size)
    {
        const Finish Stave = Lit ? Finish(0x966037, .86, .0, .14) : Shale;
        M.Patch(13, 8, [&](int I, int J) -> Mesh::PatchSample {
            constexpr double H[] = {.0, .24, .42, .71, 1.14, 1.31, 1.59, 1.59};
            constexpr double R[] = {.74, .96, .98, 1., .98, .96, .84, .0};
            const double A = (I % 12) * Trials::Tau / 12.;
            const V Axis(cos(A), sin(A), 0.);
            const Finish Dye = J == 1 || J == 4 ? Iron : J == 7 ? Oak : Stave.Shade(I % 2 ? .63 : 1.13);
            return {P + (Axis * R[J] + Z * H[J]) * Size, J == 7 ? Z : Axis, Dye};
        });
    }

    void Gable(V Center, double D, double W, double Rise)
    {
        const double Depth = D + 7.;
        auto At = [&](double L, double U, int Side) {
            const double Pitch = U - .097 * sin(UE_DOUBLE_PI * U);
            return Center + V(L, Side * (W + 9.) * (1. - U), -2. + (Rise + 2.) * Pitch);
        };
        // Staggered courses of hand-split slate. A dark lip under each
        // tile and a pale edge give the little roofs depth at map scale.
        constexpr int Rows = 5;
        for (int S : {-1, 1})
        {
            for (int K = 0; K < Rows; ++K)
            {
                const double A = K / double(Rows), B = (K + 1.) / Rows;
                M.Quad(At(-Depth, A, S), At(Depth, A, S), At(Depth, B, S), At(-Depth, B, S),
                       Roof.Shade(.42), Z);
                for (int I = 0; I < 6; ++I)
                {
                    const double L = FMath::Max(-Depth, -Depth + I * 12. - (K % 2) * 6.);
                    const double R = FMath::Min(Depth, -Depth + (I + 1) * 12. - (K % 2) * 6.);
                    if (R - L < 2.)
                        continue;
                    const double Phase = 3.4 * I + S * 1.79 + 2.47 * K;
                    const V Lip = Z * (1.69 + .22 * cos(Phase));
                    const double U = A + .014 * sin(Phase);
                    const V T0 = At(L + .36, U, S) + Lip, T1 = At(R - .36, U, S) + Lip;
                    const V T2 = At(R - .36, B, S) + Z * .61, T3 = At(L + .36, B, S) + Z * .61;
                    const Finish TileDye = Roof.Shade(1.07 + .21 * sin(Phase) + .096 * K);
                    M.Quad(T0, T1, T2, T3, TileDye, Z);
                    M.Quad(T0 - Lip, T1 - Lip, T1, T0, TileDye.Shade(.57), East * S);
                }
                M.Stem(At(-Depth, A, S), At(-Depth, B, S), 2.57, 2.57, Rim, 7);
                M.Stem(At(Depth, A, S), At(Depth, B, S), 2.29, 2.29, Oak, 6);
            }
            M.Stem(At(-Depth - 1., 0., S), At(Depth + 1., 0., S), 2.83, 2.83, Oak, 8);
        }
        for (int I = 0; I < 5; ++I)
        {
            V A = Center + Z * (Rise + 1) + South * ((.4 * I - 1.) * (D + 10.));
            M.Stem(A, A + South * (.4 * (D + 10.)), 3.91, 3.09, Rim.Shade(I % 2 ? .81 : 1.16), 9);
        }
    }

    void HouseAt(V P, double Width, double Height, bool Dormer = true)
    {
        const double D = 23, H = Height + Tier * 2, W = Width;
        V Center = P + Z * H, F = P + South * D;
        M.Block(P + Z * (H / 2), {D, W, H / 2}, Wall);
        M.Block(P + Z * 5, {D + 2, W + 2, 5}, Oak);
        M.Block(P + Z * 2.1, {D + 2.6, W + 2.6, 2.1}, Lit ? Stone : Shale);
        M.Block(Center - Z * 2., {D + 2.7, W + 3.8, 2.7}, Oak);
        for (int S : {-1, 1})
        {
            for (int Side : {-1, 1})
            {
                const V BeamFoot = P + V(Side * D, W * S, 0.);
                M.Block(BeamFoot + Z * (H * .5), {2.7, 2.7, H * .54}, Oak);
                M.Block(BeamFoot + Z * 9., {3.1, 3.1, 1.31}, Rim);
            }
            const V Light = F + V(-1., S * W * .68, H * .53);
            M.Block(Light, {1.8, 6., 7.8}, Oak);
            M.Block(Light + South * 1.8, {1., 4., 5.8}, Glow);
            M.Block(Light + South * 3., {.91, .77, 6.1}, Rim);
            M.Block(Light + South * 3., {1., 4.4, .79}, Rim);
            M.Block(Light + South * 2. - Z * 7., {2., 7., 1.13}, Oak);
            M.Stem(F + V(-1., W * S, H * .74), F + V(-1., W * S * .63, H - 2.), 1.6, 1.6, Oak, 6);
        }
        M.Block(F + South * 1 + Z * 13, {3, 8, 13}, Oak);
        M.Block(F + South * 4 + Z * 11, {2, 6, 11}, Char);
        for (double Offset : {-3.4, .0, 3.4})
            M.Block(F + South * 6.2 + East * Offset + Z * 13., {.71, 1.46, 8.6}, Oak);
        for (double Level : {7., 18.})
            M.Block(F + South * 7.1 + Z * Level, {.41, 5.7, .94}, Iron);
        M.Block(F + South * 6 + Z * 2, {5, 9, 2}, Lit ? Stone : Shale);
        M.Block(F + South * 4 + Z * 23., {2, 9, 1.74}, Rim);
        M.Oval(F + South * 7.7 + V(0, 3, 11), {1, 1.4, 1.4}, Rim, 8, true);
        const double Rise = 29 + Tier * 2;
        M.Tri(Center + East * W + South * D, Center + Z * Rise + South * D, Center - East * W + South * D,
              Wall, South);
        M.Tri(Center + East * W - South * D, Center + Z * Rise - South * D, Center - East * W - South * D,
              Wall, -South);
        Gable(Center, D, W, Rise);
        if (Dormer)
        {
            M.Block(Center + South * (D + 1.) + Z * 11., {2, 8, 8}, Oak, FRotator(0, 0, 45));
            M.Block(Center + South * (D + 3.) + Z * 11., {2, 5.1, 5.1}, Glow, FRotator(0, 0, 45));
            M.Block(Center + South * (D + 5.2) + Z * 11., {1, .84, 7.1}, Rim);
        }
        if (Tier >= 2)
            Banner(Center + Z * Rise - South * 9, 29);
    }
    void Spire(V P, double R, double H, bool Tent = false)
    {
        H += Tier * 4;
        const V Top = P + Z * H;
        M.Stem(P, Top, R * 1.11, R, Tent ? Oak : Wall, 21);
        M.Stem(P, P + Z * 8, R * 1.18, R * 1.2, Oak, 19);
        M.Stem(P + Z * 3, P + Z * 5, R * 1.23, R * 1.19, Rim, 19);
        M.Stem(Top - Z * 8, Top, R * 1.1, R * 1.21, Rim, 19);
        for (int I = 0; I < 8; I++)
        {
            const double A = I * Trials::Tau / 8.;
            const V Dir(cos(A), sin(A), 0), Q = Top + Dir * R;
            M.Stem(Q - Z * (.67 * H), Q - Z * 9, 2.6, 2.4, Oak, 6);
            M.Stem(Q - Z * 23 + Dir * 1.2, Q - Z * 13 + Dir * 1.2, 2, 2, Glow, 7);
            M.Stem(Q - Z * 13. + Dir * 1.2, Q - Z * 10. + Dir * 1.2, 2., .1, Glow, 7);
        }
        const double Cap = Tent ? 1.28 * R : 1.68 * R;
        const double Width = R * (Tent ? 1.56 : 1.42);
        // Concave flared roofs with a slate overlap on masonry towers,
        // radiating stitched panels on the training and war tents.
        const int Courses = Tent ? 1 : 4;
        auto Radius = [&](double T) { return Width * (1. - T - .095 * sin(T * UE_DOUBLE_PI)) + 1.6; };
        for (int I = 0; I < Courses; ++I)
        {
            const double A = I / double(Courses), B = (I + 1.) / Courses;
            M.Patch(25, 4, [&](int J, int K) -> Mesh::PatchSample {
                const double T = K == 0 ? A : FMath::Lerp(A, B, (K - 1.) * .5);
                const double Phi = Trials::Tau * (J % 24) / 24. + I * .143;
                const V N(cos(Phi), sin(Phi), 0.);
                const double Roll = Tent ? 1. + .061 * cos(8. * Phi) : 1.;
                const double Reach = Radius(T) * Roll + (K == 1 ? 1.77 : 0.);
                const V Q = Top + N * Reach + Z * (Cap * T + (K == 0 ? -.67 : 1.));
                const double Seam = Tent ? 0. : .17 * sin(19. * Phi + I * 1.73);
                const double Light = 1.16 + .32 * T + .14 * cos(9. * Phi) + Seam;
                Finish Wash = Roof.Shade(K == 0 ? .31 : K == 1 ? Light * 1.33 : Light);
                if (Tent && J % 3 == 0)
                    Wash = Terra::Blend(Wash, Rim, .46);
                return {Q, (N + Z * (K == 0 ? -.13 : .94)).GetSafeNormal(), Wash};
            });
            if (Tent)
            {
                // A scalloped canvas skirt overhangs each tent bay.
                for (int K = 0; K < 16; ++K)
                {
                    const double A0 = K * Trials::Tau / 16., A1 = (K + 1.) * Trials::Tau / 16.;
                    const V U(cos(A0), sin(A0), 0.), W(cos(A1), sin(A1), 0.);
                    const V Lip = Top + (U + W) * (.48 * (Width + 1.4)) - Z * (K % 2 ? 9. : 11.);
                    M.Tri(Top + U * Width, Top + W * Width, Lip, K % 2 ? Roof.Shade(2.2) : Cloth, U + W);
                    M.Tri(Top + U * Width, Top + U * Width - Z * 2.3, Lip, Rim, U + W);
                }
            }
            else
                for (int K = 0; K < 12; ++K)
                {
                    const double U = (K * 2 + I % 2) * Trials::Tau / 24. + I * .143;
                    const V Axis(cos(U), sin(U), 0.), WidthAxis = (Axis ^ Z) * .87;
                    const V Foot = Top + Axis * (Radius(A) + 1.91) + Z * (Cap * A + 1.);
                    const V Head = Top + Axis * (Radius(B) + .29) + Z * (Cap * B + 1.);
                    M.Tri(Foot - WidthAxis, Foot + WidthAxis, Head, Roof.Shade(.39), Axis);
                }
        }
        M.Stem(Top, Top + Z * 3., Width, Width + 1.76, Rim, 24);
        M.Stem(Top + Z * (Cap - 7.), Top + Z * (Cap + 2.), 6.3, 2.3, Rim, 12);
        M.Oval(Top + Z * Cap, {3, 3, 6}, Rim, 9, true);
        if (Tier >= 1)
            Banner(Top + Z * (Cap + 3), 23);
    }
};

void Structure(Mesh &M, const Trials::View &Data)
{
    const int Tier = Data->GetIntegerField(TEXT("tier"));
    const bool Built = Tier > 0;
    FString Key = Data->GetStringField(TEXT("id"));
    const bool Hearthstone = Key == TEXT("Hearthstone"), Forge = Key == TEXT("StormForge");
    const bool SouthSide = Data->GetIntegerField(TEXT("index")) > 6;
    const Finish Roof = Forge ? Finish(0x412d60) : Hearthstone ? Wine : SouthSide ? Finish(0x28796c) : Tile;
    Hall H(M, Built, Tier, Roof);
    const Finish Rim = H.Rim, Glow = H.Glow, Wood = H.Oak;
    const V Start(0, 0, 6);
    // The raised footing belongs to the room mesh so a new building and
    // its doorstep appear together. Retain the original footprint under
    // the selection ring and keep unbuilt masonry in cool grey.
    const Finish Base = Built ? Finish(0x907769, .91, 0., .08) : Shale;
    M.Stem({0, 0, 0}, Start, 56, 53, Built ? Slate : Finish(0x454650), 40);
    M.Stem(Start, Start + Z * 1.5, 53, 51, Base, 40);
    for (int I = 0; I < 24; ++I)
    {
        const double A = (I + .021) * Trials::Tau / 24., B = (I + .979) * Trials::Tau / 24.;
        const V U(cos(A), sin(A), 0.), W(cos(B), sin(B), 0.);
        const V P = Start + Z * 2.38;
        const Finish Masonry = (Built ? Stone : Slate).Shade(.79 + .14 * cos(2.48 * I));
        M.Quad(P + U * 44., P + U * 51.4, P + W * 51.4, P + W * 44., Masonry, Z);
        M.Quad(P + U * 51.4, P + W * 51.4, W * 56.7, U * 56.7, Masonry.Shade(.67), U + W);
    }
    // A warm pool of lamplight falls over the dressed stoop. A built
    // smithy has a wider pool than a cottage. Grey plans stay unlit.
    M.Patch(33, 7, [&](int I, int J) -> Mesh::PatchSample {
        const double A = -(I % 32) * Trials::Tau / 32., R = J * 7.2;
        const V P = V(cos(A), sin(A), .0) * R;
        const double Reach = Hearthstone ? 31. : Forge ? 41. : 24.;
        const double X = P.X + (Forge ? 16. : 28.);
        const double T = 1. - FMath::SmoothStep(.0, 1., (X * X + P.Y * P.Y * .66) / (Reach * Reach));
        const double Light = Built ? T * (Hearthstone || Forge ? .72 : .35) : .0;
        const Finish Gold(Forge ? 0xec6d29 : 0xeb9d52, .89, 0., .51);
        const Finish Stonework = Base.Shade(.46 + .37 * R / 43.);
        return {Start + P + Z * 2., Z, Terra::Blend(Stonework, Gold, Light)};
    });
    // All blueprints remain recognizable on an empty save. The walls,
    // pennants and fires take on pigment only when Quest builds the room.
    if (Hearthstone)
    {
        H.HouseAt(Start + V(21, -6, 0), 29, 45);
        M.Block({25, 17, 67}, {7, 7, 26}, Slate);
        for (int I = 0; I < 5; ++I)
            M.Block({25., 17., 62. + I * 6.}, {7.4, 7.4, 2.63}, (Built ? Stone : Slate).Shade(.79 + (I % 2) * .16));
        M.Block({25, 17, 92}, {9, 9, 4}, Rim);
        M.Block({25, 17, 97}, {6, 6, 1}, Char);
        H.Cask({-13., 29., 8.}, 8.3);
        H.Cask({-24., 21., 8.}, 6.1);
        const V Firepit(-26., 0., 8.);
        for (int I = 0; I < 11; ++I)
        {
            const V N(cos(Trials::Tau * I / 11.), sin(Trials::Tau * I / 11.), 0.);
            Terra::Outcrop(M, Firepit + N * 17., {5.8, 5.8, 6.6}, I % 2 ? Stone : Slate);
        }
        for (int I : {-1, 1})
            M.Stem({-26. - 4 * I, -12, 12}, {-26. + 4 * I, 12, 13}, 3, 3, Wood);
        for (int J = 0; J < 5; ++J)
        {
            const V P(-26. + 6. * cos(J), 5.1 * sin(J), 13.);
            M.Patch(8, 7, [&](int I, int K) -> Mesh::PatchSample {
                const double T = K / 6., A = (I % 7) * Trials::Tau / 7.;
                const V Side(cos(A), sin(A), 0.);
                const double R = (1. - T) * (5.6 + 2.9 * sin(5.1 * T));
                const V Axis(3.2 * T, 6.7 * cos(2.4 * J + T * 5.1), 23. + 7.4 * cos(2.3 * J));
                const Finish Fire = Built ? Terra::Blend(Candle, Flame, T * T) : Slate;
                return {P + Axis * T + Side * R, (Side + Z * T).GetSafeNormal(), Fire};
            });
        }
        if (Tier >= 2)
            H.Spire({6, -39, 6}, 13, 41);
    }
    if (Key == TEXT("Armory") || Key == TEXT("Workshop"))
    {
        H.HouseAt({9, -6, 6}, 24, 37);
        bool Shop = Key == TEXT("Workshop");
        M.Block({21, 25, 38}, {11, 8, 32}, Stone);
        for (int I = 0; I < 3; I++)
            M.Block({21, 25, 49. + I * 10}, {12, 9, 2.2}, Wood);
        if (Shop)
        {
            H.Cask({-17., -35., 8.}, 7.3);
            H.Cask({-27., -27., 8.}, 5.8);
            V Post(-24, 22, 29);
            M.Stem(Post - South * 16, Post + South * 9, 4, 4, Rim);
            for (int K = 0; K < 12; K++)
            {
                double A = K * Trials::Tau / 12;
                V U(0, cos(A), sin(A)), W(0, cos(A + .524), sin(A + .524));
                M.Stem(Post + U * 21, Post + W * 21, 4, 4, Wood);
                M.Stem(Post + U * 19, Post + U * 25, 3, 3, Rim);
                if (K % 2 == 0)
                    M.Stem(Post, Post + U * 19, 1.6, 2, Wood);
            }
        }
        else
        {
            for (int S : {-1, 1})
            {
                V Hand(-28 + S * 3., -2 + 18. * S, 18);
                V Point = Hand + V(0, -36. * S, 56);
                M.Stem(Hand, Point, 4, .38, Built ? Finish(0xd3e3e7, .32, .58) : Slate);
                M.Stem(Hand + V(0, -12, 3), Hand + V(0, 6, 12), 2.3, 2.3, Rim);
                M.Stem(Hand, Hand + V(0, 2, -9), 2, 3, Wood);
            }
            M.Block({-37, -3, 31}, {3, 13, 13}, H.Cloth, FRotator(0, 0, 45));
            M.Block({-41, -3, 31}, {2, 6, 6}, Rim, FRotator(0, 0, 45));
        }
    }
    if (Key == TEXT("TrainingYard"))
    {
        H.Spire({16, 16, 6}, 19, 31, true);
        for (int K = -1; K <= 1; ++K)
        {
            V P = V(0, -22, 6) + V(17. * K, 10. * K, 0), B = P + Z * (24 + Tier * 3);
            M.Stem(P, B, 3.4, 3., Wood);
            M.Stem(B - South * 4, B + South * 1, 14, 14, Wood, 16);
            M.Stem(B, B + South * 3, 11, 11, Built ? House : Slate, 16);
            M.Stem(B + South * 3, B + South * 4, 7.4, 7.4, H.Cloth, 16);
            M.Stem(B + South * 4, B + South * 5, 3, 3, Glow, 12);
            const V Hit = B + South * 5.4 + East * K * 4.1;
            const V Nock = Hit + South * 19. + East * (K * 6.) + Z * 4.;
            M.Stem(Hit, Nock, .87, .81, Rim, 5);
            M.Tri(Nock - South * 6., Nock + Z * 4., Nock - Z * 3., H.Cloth, East);
        }
        H.Banner({13, -32, 6}, 79);
    }
    if (Key == TEXT("TrophyHall") || Key == TEXT("Library"))
    {
        H.HouseAt({9, 0, 6}, 34, 43);
        bool Library = Key == TEXT("Library");
        if (Library)
            H.Spire({27, -24, 6}, 15, 59);
        for (int S : {-1, 1})
        {
            V P(-21, 27. * S, 6);
            M.Stem(P, P + Z * 38, 6, 5, Built ? House : Slate, 14);
            M.Stem(P + Z * 37, P + Z * 41, 8, 8, Rim, 14);
            M.Oval(P + Z * 45, {6, 6, 6}, Library ? Glow : H.Cloth, 10, true);
        }
        V Icon(-25, 0, 45);
        if (Library)
        {
            for (int I : {-1, 1})
            {
                M.Block(Icon + East * I * 9, {4, 10, 13}, Wood, FRotator(0, 17 * I, 0));
                M.Block(Icon + East * I * 9 + South * 4, {2, 9, 12}, Built ? Finish(0xf7d97b) : Stone,
                        FRotator(0, 17 * I, 0));
                for (int J = -1; J <= 1; J++)
                    M.Stem(Icon + V(-7, 3. * I, J * 5.), Icon + V(-7, 14. * I, J * 5.), .88, .88, Wood);
            }
        }
        else
        {
            M.Stem(Icon - Z * 14, Icon + Z * 6, 5, 16, Rim, 15);
            M.Stem(Icon - Z * 22, Icon - Z * 14, 12, 5, Rim, 14);
            M.Oval(Icon + Z * 6, {15, 15, 4}, Glow, 14);
            for (int I : {-1, 1})
                M.HornCurve(Icon + East * 10 * I - Z * 8, Icon + East * 34 * I + Z * 4,
                            Icon + East * 12 * I + Z * 7, 4, Rim);
        }
    }
    if (Key == TEXT("Watchtower"))
    {
        H.Spire({0, 0, 6}, 26, 64);
        for (int S : {-1, 1})
            M.Stem({-28, 23. * S, 3}, {-18, 16. * S, 54}, 5, 4, Wood);
        M.Stem({0, 0, 42}, {0, 0, 48}, 38, 39, Wood, 14);
        M.Stem({0, 0, 61}, {0, 0, 66}, 32, 33, Rim, 16);
        for (int I = 0; I < 12; ++I)
        {
            const double A = Trials::Tau * I / 12., B = A + Trials::Tau / 12.;
            const V P = V(cos(A), sin(A), 0.) * 36., Q = V(cos(B), sin(B), 0.) * 36.;
            M.Stem(P + Z * 46., P + Z * 63., 2., 1.8, Wood, 5);
            M.Stem(P + Z * 61., Q + Z * 61., 1.54, 1.54, Rim, 5);
            M.Stem(P * .74 + Z * 32., P + Z * 43., 2.6, 1.9, Wood, 5);
        }
    }
    if (Key == TEXT("AlchemyLab"))
    {
        H.Spire({10, -9, 6}, 27, 51);
        for (int I = 0; I < 3; I++)
        {
            V P(-22 + I * 14, 4 + I * 15., 25.);
            M.Stem(P - Z * 19, P, 9, 6, Wood);
            M.Oval(P, {11, 11, 14},
                   Built ? (I == 0   ? Tide
                            : I == 1 ? Flame
                                     : Finish(0x9e54dd, .66, .15, .73))
                         : Shale,
                   14, true);
            M.Stem(P + Z * 4, P + Z * 22, 5, 4, Rim);
            M.Stem(P + Z * 20, P + Z * 24, 6, 6, Slate);
            M.Stem(P + Z * 9., P + Z * 11., 8.2, 7.1, Rim, 12);
            M.Stem(P + Z * 15., P + Z * 17., 4.91, 4.91, Rim, 11);
            M.Stem(P + Z * 24., P + Z * 26., 3.7, 4., Wood);
            M.Oval(P + V(-6.7, 3., 8.4), {1.42, 2.1, 2.3}, Built ? Finish(0xebffff, .6, 0., .39) : Slate, 7, true);
        }
    }
    if (Key == TEXT("WarRoom") || Key == TEXT("Bedroom"))
    {
        bool War = Key == TEXT("WarRoom");
        if (War)
        {
            H.Spire({14, -1, 6}, 30, 45, true);
            for (int I : {1, -1})
            {
                H.Banner({-18, I * 36., 6}, 59);
                M.Block({-23, I * 36., 27}, {3, 8, 9}, H.Cloth, FRotator(0, 0, 45));
            }
            M.Stem({-29, 0, 6}, {-29, 0, 21}, 10, 12, Wood);
            M.Stem({-29, 0, 21}, {-29, 0, 24}, 20, 20, Rim, 16);
            M.Block({-29., 0., 24.7}, {11., 13., .67}, Built ? Finish(0xf6cb83, .91, 0., .21) : Slate);
            for (int K : {-1, 1})
            {
                const V Mark(-29. + K * 4., K * 7., 25.7);
                M.Stem(Mark, Mark + Z * 3.4, 2.7, 2.2, Wood);
                M.Stem(Mark + Z * 3., Mark + Z * 9., 2.2, .32, K < 0 ? H.Cloth : H.Roof);
            }
        }
        else
        {
            H.HouseAt({11, 0, 6}, 31, 34);
            H.HouseAt({-13, -6, 6}, 15, 25);
            for (int I : {1, -1})
                M.Block({-38, I * 14., 11}, {4, 4, 4}, Glow);
        }
    }
    if (Key == TEXT("Garden"))
    {
        M.Stem({8, -8, 6}, {8, -8, 62}, 9, 5, Wood);
        for (int I = 0; I < 13; I++)
        {
            V F(8 + sin(I) * 20, -8 + cos(I) * 19, 48 + I * 2.36);
            M.Stem({8, -8, 23}, F, 3, 2, Wood);
            const Finish Leaf = Built ? (I % 2 ? Finish(0x80a84b) : Fir) : Shale;
            M.Oval(F, {15., 19., 14.}, Leaf, 11, true);
            for (int J = 0; J < 11; ++J)
            {
                const double A = J * 2.39 + 4.6 * I;
                const V N(cos(A), sin(A), 0.);
                const V Root = F + N * 9. + Z * (7.3 + 4.9 * cos(3.4 * J));
                Terra::Leaf(M, Root, N * 14. + South * 4. + Z * (5. + 7. * sin(5.6 * J)), 4.2, 1.8, Leaf);
            }
            if (I % 3)
                M.Oval(F + South * 13. + Z * 7., {3.1, 3.6, 4.}, H.Cloth, 8, true);
        }
        for (int Side : {-1, 1})
            M.Stem({-29., -16. + Side * 5., 8.}, {-6., -16. + Side * 5., 54.}, 1.7, 1.45, Wood, 6);
        for (int I = 0; I < 6; ++I)
        {
            const V Bar(-27. + I * 4., -16., 12. + I * 8.);
            M.Stem(Bar - East * 6., Bar + East * 6., 1.2, 1.19, Rim, 5);
        }
        H.Cask({-17., -31., 8.}, 7.2);
        for (int I = 0; I < 3; I++)
        {
            V Bed(-28 + I * 16, 24., 14);
            M.Block(Bed, {7, 18, 7}, Wood);
            for (int K = -2; K <= 2; K++)
                M.Oval(Bed + East * (K * 7.) + Z * 7, {4, 4, 6}, K < 0 ? Glow : H.Cloth, 9);
        }
    }
    if (Key == TEXT("FishingDock"))
    {
        const Finish Sea = Built ? Water : Iron;
        M.Stem({0, 0, 6}, {0, 0, 12}, 52, 51, Sea, 36);
        for (int I = 0; I < 24; ++I)
        {
            const double A = I * 2.4;
            const V P(cos(A) * 43., sin(A) * 43., 12.36);
            const V Width = East * (3.1 + 2.7 * cos(A));
            M.Quad(P + Width, P - South, P - Width, P + South, Built ? Tide.Shade(.74) : Slate, Z);
        }
        for (int I = -3; I <= 2; ++I)
        {
            M.Block({12., I * 10., 15}, {26, 4.8, 2.}, Wood);
            M.Stem({-17., I * 10., 12}, {-17., I * 10., 22}, 2.5, 2.5, Rim);
        }
        H.HouseAt({19, -12, 16}, 19, 25);
        H.Cask({6., 17., 17.}, 7.9);
        H.Cask({19., 21., 17.}, 5.7);
        M.Oval({-26, 17, 16}, {12, 22, 6}, Wood, 18, true);
        M.Oval({-26, 17, 20}, {9, 19, 4}, Char, 18, true);
        M.Stem({-26, 14, 15}, {-26, 14, 60}, 1.7, 1.5, Wood);
        const Finish Canvas = Built ? Finish(0xffdc9e, .89, 0., .21) : Slate;
        M.Patch(5, 6, [&](int I, int J) -> Mesh::PatchSample {
            const double Vary = J / 5., Reach = (1. - I / 4.) * (1. - Vary);
            const V N(-1., .32 * cos(Reach * UE_DOUBLE_PI), .44);
            return {V(-26. - 7. * sin(Reach * UE_DOUBLE_PI), 16. + 25. * Reach, 27. + 31. * Vary + 3. * Reach),
                    N.GetSafeNormal(), Canvas.Shade(.86 + .26 * Reach)};
        });
    }
    if (Key == TEXT("Vault"))
    {
        for (int I : {-1, 1})
            H.Spire({18, 27. * I, 7}, 15, 43);
        M.Block({1, 0, 27}, {24, 31, 23}, H.Wall);
        M.Block({1, 0, 51}, {29, 35, 6}, Wood);
        M.Stem({-18, 0, 31}, {-28, 0, 31}, 23, 22, Rim, 24);
        M.Stem({-28, 0, 31}, {-31, 0, 31}, 18, 18, Iron, 24);
        for (int K = 0; K < 8; K++)
        {
            double T = K * Trials::Tau / 8;
            M.Stem({-32, 0, 31}, {-32, 17 * cos(T), 31 + 17 * sin(T)}, 1.8, 1.8, Rim);
        }
        M.Oval({-34, 0, 31}, {6, 7, 7}, Glow);
        M.Block({0, 0, 62}, {9, 9, 9}, Rim, FRotator(0, 0, 45));
    }
    if (Forge)
    {
        for (int I : {-1, 1})
        {
            H.Spire({17, 35. * I, 7}, 14, 50);
            M.HornCurve({-4, 36. * I, 8}, {-12, 56. * I, 56}, {-4, 23. * I, 90}, 11, Rim);
        }
        M.Stem({0, 0, 6}, {0, 0, 32}, 33, 31, Iron, 24);
        M.Stem({0, 0, 29}, {0, 0, 37}, 34, 34, Rim, 24);
        const Finish Coals = Built ? Finish(0xed4813, .91, 0., .96) : Char;
        const Finish Hot = Built ? Finish(0xffba32, .91, 0., 1.74) : Shale;
        // Scorched firebrick retains a ring of liquid metal at the lip.
        M.Patch(37, 7, [&](int I, int J) -> Mesh::PatchSample {
            const double A = -(I % 36) * Trials::Tau / 36., T = J / 6.;
            const double Crest = .45 * sin(5. * A + T * 5.) + .27 * cos(A * 7. - 13. * T);
            const double Pool = FMath::SmoothStep(.09, .84, T * (1.1 - T * .4 + Crest));
            const V P(cos(A) * T * 32., sin(A) * T * 32., 39. + 1.46 * Crest * T);
            return {P, Z, Terra::Blend(Coals, Hot, Pool)};
        });
        for (int K = 0; K < 16; ++K)
        {
            const double A = K * Trials::Tau / 16., B = (K + .83) * Trials::Tau / 16.;
            const V N(cos(A), sin(A), 0.), U(cos(B), sin(B), 0.);
            const V Joint = Z * (43. + .79 * sin(K * 2.3));
            const V L = Joint + N * 33., Q = Joint + U * 33.;
            const V A0 = Joint + N * 26., B0 = Joint + U * 26.;
            M.Quad(L, Q, B0, A0, Rim, Z);
            M.Quad(A0, B0, B0 - Z * 8., A0 - Z * 8., Coals.Shade(.69), -N - U);
            M.Quad(L, Q, Q - Z * 7., L - Z * 7., Iron, N + U);
        }
        const V Tip(-14., -6., 35.), Hilt(2., 3., 86.);
        const Finish Steel = Built ? Finish(0x9bbcc9, .52, .61, .16) : Slate;
        for (int I : {-1, 1})
        {
            const V Edge = East * (10. * I), Shoulder = Hilt + Edge;
            M.Tri(Tip, Hilt + South * 5., Shoulder, Steel.Shade(I > 0 ? 1.27 : .56), South);
            M.Stem(Hilt, Shoulder + Edge * 1.1 - Z * 6., 5.4, 3.1, Rim, 8);
            M.Stem(Shoulder + Edge * 1.1 - Z * 6., Shoulder + Edge * 1.45 + Z * 4., 3.3, .39, Rim, 8);
        }
        M.Stem(Tip + South * 1.8 + Z * 6., Hilt + South * 5.1, .68, 1.34, Built ? Tide : Shale, 6);
        M.Stem(Hilt, Hilt + V(6., 4., 17.), 4.2, 3.8, Wood, 8);
        M.Block(Hilt + V(6., 4., 18.), {5., 5., 5.}, Rim, FRotator(0, 0, 45));
        M.Block(Hilt + South * 6., {4., 6., 6.}, H.Cloth, FRotator(0, 0, 45));
    }
}

} // namespace Hearth

void AMeadowHUD::HavenScene()
{
    using namespace Hearth;
    const auto Panel = Run.Object(TEXT("panel"));
    const Trials::View *State = nullptr;
    const Trials::List *Rooms = nullptr;
    const bool Active = Panel && Panel->TryGetObjectField(TEXT("haven"), State) &&
                        (*State)->TryGetArrayField(TEXT("rooms"), Rooms) && Rooms->Num() == Count;
    if (!Active)
    {
        if (AtHome)
        {
            if (!InFlight && !ShrineMotion.Open)
                PlayerOwner->SetViewTarget(RoadCamera);
            for (auto &Part : HomeParts)
                Part->SetVisibility(false);
            HomeLight->SetVisibility(false);
        }
        AtHome = false;
        return;
    }
    if (!HomeCamera)
    {
        const FRotator Pitch(-Angle, 0, 0);
        HomeCamera = GetWorld()->SpawnActor<ACameraActor>(District - Pitch.Vector() * 1150., Pitch);
        auto *Lens = HomeCamera->GetCameraComponent();
        Lens->SetProjectionMode(ECameraProjectionMode::Orthographic);
        Lens->bConstrainAspectRatio = true;
        Lens->SetAspectRatio(16.f / 9);
        Lens->SetOrthoWidth(1600.f);
        Lens->SetAutoCalculateOrthoPlanes(false);
        Lens->SetOrthoNearClipPlane(8);
        Lens->SetOrthoFarClipPlane(2450);
        Lens->PostProcessSettings = RoadCamera->GetCameraComponent()->PostProcessSettings;
        Lens->PostProcessSettings.DepthOfFieldFocalDistance = 0;
        Lens->PostProcessSettings.BloomIntensity = .29;
        HomeLight = NewObject<UPointLightComponent>(Stage);
        HomeLight->SetMobility(EComponentMobility::Movable);
        HomeLight->SetCastShadows(false);
        HomeLight->SetSourceRadius(42);
        HomeLight->SetAttenuationRadius(218);
        HomeLight->RegisterComponent();
        HomeParts.Add(MakePart(false));
        Mesh Base(false);
        Landscape(Base, *Rooms);
        Base.Apply(HomeParts[0], Surface);
        HomeParts[0]->SetWorldLocation(District);
        HomeTiers.Init(-1, Count);
        HomeTimes.Init(-20.f, Count);
        for (int I = 0; I < Count; ++I)
            HomeParts.Add(MakePart());
    }
    if (!AtHome)
    {
        for (auto &Part : HomeParts)
            Part->SetVisibility(true);
        HomeLight->SetVisibility(true);
        PlayerOwner->SetViewTarget(HomeCamera);
    }
    for (int I = 0; I < Count; ++I)
    {
        const auto Room = (*Rooms)[I]->AsObject();
        const int Tier = Room->GetIntegerField(TEXT("tier"));
        auto *Part = HomeParts[I + 1].Get();
        if (Tier != HomeTiers[I])
        {
            Mesh HallGeometry(false);
            Structure(HallGeometry, Room);
            HallGeometry.Apply(Part, Surface);
            if (AtHome && Tier > HomeTiers[I])
                HomeTimes[I] = Clock;
            HomeTiers[I] = Tier;
        }
        const double T = Trials::Smooth((Clock - HomeTimes[I]) / .48);
        const double Size = Tier > 0 ? 1. : Room->GetBoolField(TEXT("unlocked")) ? .88 : .77;
        const V O = District + Land(Plot[I]);
        Part->SetWorldTransform(FTransform(
            FQuat::Identity, O, V(Size, Size, Size * (.56 + .44 * T + .24 * sin(T * UE_DOUBLE_PI)))));
        if (Room->GetBoolField(TEXT("selected")))
        {
            HomeLight->SetWorldLocation(O + V(-72, -27, 115));
            HomeLight->SetIntensity((I == 13 ? 1870 : 3580) + 120 * sin(Clock * 4) + 5300 * (1 - T));
            HomeLight->SetLightColor(Room->GetBoolField(TEXT("unlocked")) ? FLinearColor(1, .69, .34)
                                                                          : FLinearColor(.46, .73, 1.));
        }
    }
    AtHome = true;
}

#include "HavenLand.h"
#include "Dom/JsonObject.h"
#include "HavenMap.h"

namespace Cinema
{
namespace Vale
{
namespace
{
double Rolling(double X, double Y)
{
    const double Bumps = 13. * sin(.0037 * X + 1.2) * cos(.0049 * Y) + 6. * sin(.0113 * X + .0087 * Y) +
                         3. * cos(.021 * Y - .017 * X);
    const double Hill = 640. * FMath::SmoothStep(700., 5000., X) - 260. * FMath::SmoothStep(5700., 8600., X);
    const double Banks = 250. * FMath::SmoothStep(2500., 6200., FMath::Abs(Y + .06 * X));
    return Bumps + Hill + Banks;
}
} // namespace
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
double Clearing(double X, double Y)
{
    const double Edge = 230. * sin(.0031 * Y + 1.) + 120. * sin(.0083 * Y);
    const double West = FMath::SmoothStep(-1500., -900., X + Edge * FMath::SmoothStep(200., 700., FMath::Abs(Y)));
    const double Far = FMath::Square((X - 2700.) / 5000.) + FMath::Square(Y / 3900.);
    return West * (1. - FMath::SmoothStep(.8, 1.15, Far + .06 * sin(.004 * X + .003 * Y)));
}
} // namespace Vale
using namespace Vale;

HavenLand::HavenLand()
{
    for (int I = 0; I < Rooms; ++I)
    {
        const Site &S = Sites[I];
        const double Home = FMath::RadiansToDegrees(FMath::Atan2(S.Y, S.X + 900.));
        Places[I] = FTransform(FRotator(0., Home * .8, 0.), Floor(S.X, S.Y, -6.), V(S.Scale));
    }
}

void HavenLand::Ground(FRandomStream Pick)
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
    const Finish Dirt(Meadow::Grain::Soil, 0x7a5f43), Clay(Meadow::Grain::Soil, 0x9c8058), Leafy(0x3e3a2c, .95, 0., .06),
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

void HavenLand::Forest(FRandomStream Pick)
{
    const Finish Leaves(0x2f5b46, .94, 0., .12), Warm(0x67803f, .94, 0., .16);
    // The side track travels from -3060 to -2360. Hold the near
    // trees at either end of it, with two low forks behind the hero.
    const V Close[] = {{-2760, -530, 37}, {-2240, -414, 46}, {-1890, 320, 17}, {-3330, 246, 16},
                       {-1490, 372, 44}, {-1330, -330, 41}, {-3560, 330, 40}};
    for (const V &T : Close)
        Elder(Wood, Floor(T.X, T.Y), T.Z, 900., Leaves, Pick, true);
    for (int I = 0; I < 112; ++I)
    {
        const double X = Pick.FRandRange(-4300., -1050.), Y = -Pick.FRandRange(230., 3000.);
        if (Clearing(X, Y) < .3 && (Y < -830. || FMath::Abs(X + 2510.) > 413.))
            Elder(Wood, Floor(X, Y), Pick.FRandRange(19., 46.), Pick.FRandRange(645., 1090.),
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
        else if (W < .84 || FMath::Abs(Y) < 190. || (Y > 0. && Y < 600. && X < -1990.))
        {
            const double Scale = Y > 0. && Y < 600. ? .52 : 1.;
            Fern(Wood, Floor(X, Y, -2.), Scale * Pick.FRandRange(26., 58.), Blend(Leaves, Warm, Pick.FRand()).Shade(1.2), I);
        }
        else
        {
            const auto First = Wood.FirstVertex();
            Terra::Canopy(Wood, Floor(X, Y, 14.), V(62., 70., 48.) * Pick.FRandRange(.6, 1.2), Leaves.Shade(Pick.FRandRange(.7, 1.1)));
            Wood.Breeze(First, 0., 90., 4.);
        }
    }
    // Stands follow the folds of the hill. Leave channels of sky between them.
    for (int I = 0; I < 1500; ++I)
    {
        const double X = Pick.FRandRange(-1700., 9200.), Y = Pick.FRandRange(-6800., 6800.);
        const double Open = Clearing(X, Y);
        const double Thin = FMath::SmoothStep(5200., 8800., FMath::Sqrt(FMath::Square(X - 2400.) + Y * Y));
        if (Open > .16 || (X < -900. && FMath::Abs(Y) < 3000.) || Pick.FRand() < .5 * Thin)
            continue;
        // Only the first rows show their needles and throw a shadow.
        const bool Front = Open > .015;
        const double Stand = sin(.0043 * X + .0029 * Y) + .64 * cos(.005 * Y - .002 * X);
        const double Height = Pick.FRandRange(300., 640.) * (1. + .3 * Thin + .16 * Stand);
        if (Front || Stand > -.97)
            Pine(Front ? Fringe : Backwood, Floor(X, Y, -10.), Height, I, .04 + .34 * Thin, Front ? 18 : 10);
    }
    for (int I = 0; I < 30; ++I)
    {
        const double A = Pick.FRandRange(-2.6, 2.6), R = Pick.FRandRange(.72, .86);
        const V P = Floor(2700. + 5000. * R * cos(A), 3900. * R * sin(A), -8.);
        if (P.X > -800.)
            Pine(Fringe, P, Pick.FRandRange(170., 330.), I * 7, .02);
    }
}

void HavenLand::Stones(FRandomStream Pick)
{
    const Finish Slab(Meadow::Grain::Stone, 0x827e78), Dark(0x55585c, .93, 0., .05), Ash(0x2b2930, .97, 0., .03);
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

void HavenLand::Buildings(FRandomStream Pick)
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

void HavenLand::Blaze(Mesh &M, double On, const V &Sight)
{
    const V Wide = (Up ^ Sight).GetSafeNormal();
    const double Footprint = FMath::Sqrt(On);
    const V Bed(0., 0., 74.);
    // Let the rim and fuel occlude the feet, even in the low shot.
    M.Puff(Bed + Sight * 9 + Up * (89. * On), Wide * (92. * Footprint), Up * (97. * On),
           FLinearColor::White, FMath::Min(1., On * 1.4), 3.1, Mesh::Fuel::Wood);
    for (int S : {-1, 1})
    {
        const double Height = (50. + S * 9.) * On;
        M.Puff(Bed + Wide * (S * 31.) - Sight * 16. + Up * (.92 * Height), Wide * (33. * Footprint),
               Up * Height + Wide * (7. * S * On), FLinearColor::White, .82 * FMath::Min(1., On), S * 2.7);
    }
}
} // namespace Cinema

#include "HungryDark.h"
#include "QuestTerrainArt.h"

namespace Meadow::Terra
{
namespace
{
constexpr double Tau = UE_DOUBLE_PI * 2.;
const V Up(0., 0., 1.);
double Part(int Seed, int K) { return FMath::Frac(sin(Seed * 12.9898 + K * 78.233) * 43758.5453); }

// Limbs that grow into each other, like wax that ran and set.
struct Wick
{
    V A, B;
    double RA, RB;
};
double Around(const Wick &L, const V &P)
{
    const V Way = L.B - L.A;
    const double T = FMath::Clamp(((P - L.A) | Way) / FMath::Max(Way.SizeSquared(), 1.e-6), 0., 1.);
    return (P - L.A - Way * T).Size() - FMath::Lerp(L.RA, L.RB, T);
}
double Melt(double A, double B, double Soft)
{
    const double H = FMath::Max(Soft - FMath::Abs(A - B), 0.) / Soft;
    return FMath::Min(A, B) - H * H * Soft * .25;
}
struct Bones
{
    TArray<Wick> Limbs;
    V Hollow;     // Where a face would be.
    V Hand;       // The one that reaches furthest.
};
Bones Pose(EBurnt Kind)
{
    Bones Out;
    auto Add = [&](V A, V B, double RA, double RB) { Out.Limbs.Add({A, B, RA, RB}); };
    const bool Knees = Kind == EBurnt::Kneels, Bent = Kind == EBurnt::Bows, Back = Kind == EBurnt::Turns;
    const V Hip = Knees ? V(-6., 0., 50.) : V(0., 0., 91.);
    const V Chest = Hip + (Knees ? V(15., 0., 38.) : Bent ? V(27., 0., 31.) : Back ? V(3., 2., 41.) : V(9., 0., 40.));
    const V Head = Chest + (Knees ? V(15., 0., 27.) : Bent ? V(25., 0., 14.) : V(9., Back ? 3. : 0., 29.));
    for (int S : {-1, 1})
    {
        const V Socket = Hip + V(0., 9. * S, -4.);
        if (Knees)
        {
            Add(Socket, V(17., 13. * S, 9.), 10., 8.);
            Add(V(17., 13. * S, 9.), V(-26., 15. * S, 6.), 8., 5.5);
        }
        else
        {
            const double Ahead = S < 0 ? 1. : -1.;
            const V Knee(Ahead > 0. ? 17. : -7., 11. * S, 47.), Ankle(Ahead > 0. ? 21. : -31., 11. * S, Ahead > 0. ? 6. : 15.);
            Add(Socket, Knee, 10., 7.5);
            Add(Knee, Ankle, 7.5, 5.);
            Add(Ankle, Ankle + V(Ahead > 0. ? 15. : 11., 2. * S, Ahead > 0. ? -3. : -11.), 5., 4.);
        }
    }
    // A robe that hangs in heavy folds, and drags a little behind.
    const double Hem = Knees ? 9. : 30.;
    for (int I = 0; I < 9; ++I)
    {
        const double A = I * Tau / 9. + .3;
        const V Round(cos(A), sin(A), 0.);
        Add(Hip + Round * 9. + Up * 4., V(Hip.X - 5., 0., Hem) + V(Round.X * 21. - 5., Round.Y * 19., 5. * sin(I * 2.3)), 9., 5.5);
    }
    Add(Hip, Chest - (Chest - Hip) * .15, 15., 17.);
    Add(Chest + V(-2., -13., 4.), Chest + V(-2., 13., 4.), 10., 10.);
    Add(Chest, Head, 9., 8.);
    // The hood, with a point that hangs down the back.
    const V Look = Bent ? V(.75, 0., -.66) : Back ? V(.98, 0., .12) : Knees ? V(.94, 0., .3) : V(.93, 0., -.36);
    Add(Head, Head + V(-3., 0., 3.), 13.5, 13.);
    Add(Head + V(-4., 0., 5.), Head + V(-23., 0., -7.), 11., 4.);
    Add(Head + V(-7., 0., -6.), Chest + V(-13., 0., 2.), 11., 12.);
    // A cloak on the shoulders.
    for (int S : {-1, 0, 1})
        Add(Chest + V(-10., 12. * S, 2.), V(Hip.X - (Knees ? 30. : 25.) - 3. * FMath::Abs(S), 17. * S, Hem + (Knees ? 6. : 14.) + 5. * S), 9., 5.);
    Out.Hollow = Head + Look * 12.5;
    auto Arm = [&](int S, V Elbow, V Hand2) {
        const V Shoulder = Chest + V(0., 20. * S, 5.);
        Add(Shoulder, Elbow, 7.5, 6.);
        Add(Elbow, Hand2, 6.8, 4.3);
        // The sleeve hangs down from the forearm.
        Add(FMath::Lerp(Elbow, Hand2, .15), FMath::Lerp(Elbow, Hand2, .55) - Up * 13., 5., 3.);
        const V Way = (Hand2 - Elbow).GetSafeNormal();
        Add(Hand2, Hand2 + Way * 6., 4.6, 4.);
        const V Wide = (Way ^ Up).GetSafeNormal(1.e-6, V(0., 1., 0.));
        for (int F = -1; F <= 2; ++F)
            Add(Hand2 + Way * 7. + Wide * (F * 2.3), Hand2 + Way * (15. - 1.2 * FMath::Abs(F)) + Wide * (F * 3.4) - Up * 1.5, 1.7, 1.2);
        return Hand2 + Way * 14.;
    };
    switch (Kind)
    {
    case EBurnt::Walks:
        Out.Hand = Arm(-1, Chest + V(25., -25., -14.), Chest + V(50., -20., -3.));
        Arm(1, Chest + V(-6., 27., -23.), Chest + V(8., 27., -44.));
        break;
    case EBurnt::Bows:
        Out.Hand = Arm(1, Chest + V(17., 24., -19.), Chest + V(37., 17., -20.));
        Arm(-1, Chest + V(5., -24., -24.), Chest + V(16., -17., -45.));
        Add(V(66., 17., 3.), V(63., 18., 152.), 2.8, 2.4);
        break;
    case EBurnt::Carries:
        Out.Hand = Arm(-1, Chest + V(17., -25., -13.), Chest + V(39., -23., 9.));
        Arm(1, Chest + V(1., 27., -24.), Chest + V(15., 14., -33.));
        Add(Chest + V(45., -23., 5.), Chest + V(45., -23., -11.), 1.6, 1.6);
        Add(Chest + V(45., -23., -14.), Chest + V(45., -23., -31.), 7., 8.);
        break;
    case EBurnt::Kneels:
        Out.Hand = Arm(-1, Chest + V(27., -19., 3.), Chest + V(53., -14., 18.));
        Arm(1, Chest + V(15., 24., -21.), Chest + V(31., 19., -49.));
        break;
    default:
        Out.Hand = Arm(-1, Chest + V(26., -17., -13.), Chest + V(52., -6., -7.));
        Arm(1, Chest + V(5., 25., -23.), Chest + V(18., 9., -17.));
    }
    return Out;
}
} // namespace

void Sculpt(Mesh &M, V Low, V High, double Step, TFunctionRef<double(const V &)> Shape, TFunctionRef<Finish(const V &, const V &)> Dye)
{
    const int NX = FMath::CeilToInt((High.X - Low.X) / Step) + 1, NY = FMath::CeilToInt((High.Y - Low.Y) / Step) + 1, NZ = FMath::CeilToInt((High.Z - Low.Z) / Step) + 1;
    auto Key = [&](int X, int Y, int Z) { return X + NX * (Y + NY * Z); };
    TArray<float> Far;
    Far.SetNumUninitialized(NX * NY * NZ);
    for (int Z = 0; Z < NZ; ++Z)
        for (int Y = 0; Y < NY; ++Y)
            for (int X = 0; X < NX; ++X)
                Far[Key(X, Y, Z)] = float(Shape(Low + V(X, Y, Z) * Step));
    // One point in every cell that the surface goes through, at the middle of
    // where it cuts the edges.
    struct Point
    {
        V At, Out;
        Finish Paint{0xffffff};
    };
    TMap<int, Point> Points;
    for (int Z = 0; Z + 1 < NZ; ++Z)
        for (int Y = 0; Y + 1 < NY; ++Y)
            for (int X = 0; X + 1 < NX; ++X)
            {
                V Sum = V::ZeroVector;
                int Cuts = 0;
                for (int E = 0; E < 12; ++E)
                {
                    const int Axis = E / 4, U = E & 1, W = (E >> 1) & 1;
                    const int A[3] = {Axis == 0 ? 0 : U, Axis == 1 ? 0 : Axis == 0 ? U : W, Axis == 2 ? 0 : W};
                    const int B[3] = {A[0] + (Axis == 0), A[1] + (Axis == 1), A[2] + (Axis == 2)};
                    const double FA = Far[Key(X + A[0], Y + A[1], Z + A[2])], FB = Far[Key(X + B[0], Y + B[1], Z + B[2])];
                    if ((FA < 0.) == (FB < 0.))
                        continue;
                    Sum += FMath::Lerp(V(A[0], A[1], A[2]), V(B[0], B[1], B[2]), FA / (FA - FB));
                    ++Cuts;
                }
                if (!Cuts)
                    continue;
                Point P;
                P.At = Low + (V(X, Y, Z) + Sum / Cuts) * Step;
                const double D = Step * .5;
                P.Out = V(Shape(P.At + V(D, 0., 0.)) - Shape(P.At - V(D, 0., 0.)), Shape(P.At + V(0., D, 0.)) - Shape(P.At - V(0., D, 0.)),
                          Shape(P.At + V(0., 0., D)) - Shape(P.At - V(0., 0., D))).GetSafeNormal(1.e-9, Up);
                P.Paint = Dye(P.At, P.Out);
                Points.Add(Key(X, Y, Z), P);
            }
    // And a face across every edge that it cuts, between the four cells around it.
    for (int Z = 1; Z + 1 < NZ; ++Z)
        for (int Y = 1; Y + 1 < NY; ++Y)
            for (int X = 1; X + 1 < NX; ++X)
                for (int Axis = 0; Axis < 3; ++Axis)
                {
                    const bool In = Far[Key(X, Y, Z)] < 0.f, Next = Far[Key(X + (Axis == 0), Y + (Axis == 1), Z + (Axis == 2))] < 0.f;
                    if (In == Next)
                        continue;
                    const int DU[3] = {Axis == 1, Axis == 2, Axis == 0}, DW[3] = {Axis == 2, Axis == 0, Axis == 1};
                    const Point *Q[4];
                    for (int I = 0; I < 4; ++I)
                    {
                        const int U = I & 1, W = I >> 1;
                        Q[I] = Points.Find(Key(X - (U ? 0 : 1) * DU[0] - (W ? 0 : 1) * DW[0], Y - (U ? 0 : 1) * DU[1] - (W ? 0 : 1) * DW[1], Z - (U ? 0 : 1) * DU[2] - (W ? 0 : 1) * DW[2]));
                    }
                    if (!Q[0] || !Q[1] || !Q[2] || !Q[3])
                        continue;
                    M.Patch(2, 2, [&](int I, int J) -> Mesh::PatchSample {
                        const Point &P = *Q[In ? J + 2 * I : I + 2 * J];
                        return {P.At, P.Out, P.Paint};
                    });
                }
}

V BurntHand(EBurnt Kind) { return Pose(Kind).Hand; }

void Burnt(Mesh &M, EBurnt Kind, double Detail, Finish Coal, Finish Ash, double Ember, int Seed, const FTransform &At, TFunctionRef<double(double)> Lost)
{
    const Bones Body = Pose(Kind);
    const V Shift(Part(Seed, 1) * 400., Part(Seed, 2) * 400., 0.);
    auto Shape = [&](const V &P) {
        double D = 1.e3;
        for (const Wick &L : Body.Limbs)
            D = Melt(D, Around(L, P), 5.5);
        // Nobody is left under the hood.
        D = FMath::Max(D, 9.6 - V::Dist(P, Body.Hollow));
        const V Q = P + Shift;
        const double Chip = FMath::PerlinNoise3D(Q / 9.);
        return D + 1.5 * FMath::PerlinNoise3D(Q / 21.) + 1.1 * Chip + 2.4 * FMath::Max(0., Chip - .34) * 3.;
    };
    TArray<V> Low{V(1.e3)}, High{V(-1.e3)};
    for (const Wick &L : Body.Limbs)
        for (const auto &[P, R] : {TTuple<V, double>{L.A, L.RA}, {L.B, L.RB}})
        {
            Low[0] = Low[0].ComponentMin(P - V(R + 4.));
            High[0] = High[0].ComponentMax(P + V(R + 4.));
        }
    Mesh Whole(false);
    Sculpt(Whole, Low[0] - V(2. * Detail), High[0] + V(2. * Detail), Detail, Shape, [&](const V &P, const V &N) {
        const V Q = P + Shift;
        const double Tone = .5 + .5 * FMath::PerlinNoise3D(Q / 14.);
        // Ash has settled on everything that looks up.
        const double Lying = FMath::SmoothStep(.35, .8, N.Z + .35 * FMath::PerlinNoise3D(Q / 6.));
        Finish Dye = Blend(Coal.Shade(float(.7 + .7 * Tone)), Ash, .8 * Lying);
        Dye.Metal = float(Lost(V::Dist(P, Body.Hand) + 9. * FMath::PerlinNoise3D(Q / 11.)));
        // A trace of heat tells the surface that this is charcoal.
        Dye.Glow = float(.02 + Ember * (1. - Lying) * FMath::SmoothStep(.1, .5, FMath::PerlinNoise3D(Q / 30. + V(7.)) + .25));
        return Dye;
    });
    Whole.Reshape([&](V P) { return At.TransformPosition(P); });
    M.Append(Whole);
}

void Fang(Mesh &M, V Root, V Bend, V Tip, double Radius, Finish Old, Finish Young, int Seed, int Sides)
{
    const V Side = ((Bend - Root) ^ (Tip - Bend)).GetSafeNormal(1.e-9, V(0., 1., 0.));
    const int Rows = Sides < 24 ? 13 : 34; // The far ones are only a few pixels.
    const double Long = (Bend - Root).Size() + (Tip - Bend).Size();
    auto At = [&](double A, double T) {
        const V P = FMath::Lerp(Root, Bend, T), Q = FMath::Lerp(Bend, Tip, T), Axis = (Q - P).GetSafeNormal(), W = Axis ^ Side;
        const double Groove = .5 + .5 * cos(A * 11. + 2. * sin(T * 5. + Seed) + Seed);
        const double Grown = .035 * sin(T * T * 44. + .6 * sin(A * 3. + Seed)) + .10 * FMath::SmoothStep(.16, 0., T);
        const double R = Radius * FMath::Pow(1. - T, .82) * (1. - .13 * Groove * Groove * (1. - T) + Grown + .05 * sin(A * 2. + Seed));
        return FMath::Lerp(P, Q, T) + (Side * cos(A) * .82 + W * sin(A)) * R;
    };
    M.Patch(Sides + 1, Rows, [&](int I, int J) -> Mesh::PatchSample {
        const double A = Tau * (I % Sides) / Sides, T = FMath::Min(.996, FMath::Pow(J / (Rows - 1.), .86));
        const V P = At(A, T), Du = At(A - .02, T) - At(A + .02, T), Dv = At(A, FMath::Min(.999, T + .006)) - At(A, FMath::Max(0., T - .006));
        const V Mid = FMath::Lerp(FMath::Lerp(Root, Bend, T), FMath::Lerp(Bend, Tip, T), T);
        V N = (Du ^ Dv).GetSafeNormal(1.e-9, (P - Mid).GetSafeNormal());
        if ((N | (P - Mid)) < 0.)
            N = -N;
        const double Groove = .5 + .5 * cos(A * 11. + 2. * sin(T * 5. + Seed) + Seed);
        const double Worn = FMath::Clamp(T * 1.25 - .12 + .16 * sin(T * T * 44. + A) + .1 * FMath::PerlinNoise3D(P * (9. / Long)), 0., 1.);
        return {P, N, Blend(Old, Young, Worn).Shade(float(1. - .42 * Groove * (1. - .7 * T)))};
    });
}
} // namespace Meadow::Terra

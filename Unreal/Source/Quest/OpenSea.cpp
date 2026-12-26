#include "OpenSea.h"
#include "Async/ParallelFor.h"
#include "ProceduralMeshComponent.h"

namespace Cinema
{
namespace
{
constexpr double Tau = UE_DOUBLE_PI * 2.;
double Part(double X)
{
    return X - floor(X);
}
} // namespace

Tide::Tide(double High, double Length, double Heading, double Break, int Count, int Seed) : Longest(Length), Choppy(Break)
{
    FRandomStream Pick(Seed);
    for (int I = 0; I < Count; ++I)
    {
        const double Size = FMath::Pow(.6, double(I)), Long = Length * Size * Pick.FRandRange(.9f, 1.1f);
        const double Turn = FMath::DegreesToRadians(Heading + (I ? Pick.FRandRange(-52.f, 52.f) : 0.));
        const double Number = Tau / Long;
        Waves.Add({FVector2D(cos(Turn), sin(Turn)), Number, High * FMath::Pow(Size, 1.12), FMath::Sqrt(981. * Number), Pick.FRandRange(0.f, float(Tau))});
    }
}
V Tide::Carry(double X, double Y, double T, double Coarse) const
{
    V Out(X, Y, 0.);
    for (const Wave &W : Waves)
    {
        const double Keep = Coarse <= 0. ? 1. : 1. - FMath::SmoothStep(.13, .3, Coarse * W.Number / Tau);
        if (Keep <= 0.)
            continue;
        double S, C;
        FMath::SinCos(&S, &C, W.Number * (W.Way.X * X + W.Way.Y * Y) - W.Speed * T + W.Late);
        Out.Z += Keep * W.High * C;
        Out.X -= Keep * Choppy * W.High * W.Way.X * S;
        Out.Y -= Keep * Choppy * W.High * W.Way.Y * S;
    }
    return Out;
}
double Tide::Level(double X, double Y, double T) const
{
    // Find the water that has been carried here.
    double U = X, W = Y;
    for (int I = 0; I < 4; ++I)
    {
        const V P = Carry(U, W, T);
        U += X - P.X;
        W += Y - P.Y;
    }
    return Carry(U, W, T).Z;
}
FTransform Tide::Float(V Middle, double Heading, double Long, double Wide, double T) const
{
    const FRotator Home(0., Heading, 0.);
    const V Fore = Home.RotateVector(V(Long, 0., 0.)), Over = Home.RotateVector(V(0., Wide, 0.));
    const auto At = [&](V P) { return Level(Middle.X + P.X, Middle.Y + P.Y, T); };
    const double Bow = At(Fore), Stern = At(-Fore), Left = At(-Over), Right = At(Over), Here = At(V::ZeroVector);
    const double Pitch = FMath::RadiansToDegrees(atan2(Bow - Stern, 2. * Long)), Roll = FMath::RadiansToDegrees(atan2(Left - Right, 2. * Wide));
    return FTransform(FRotator(.86 * Pitch, Heading, .72 * Roll), V(Middle.X, Middle.Y, (Bow + Stern + Left + Right + Here) / 5.));
}

Sheet::Sheet(int Half, double Fine)
{
    // Even in the middle, and then each step a little wider than the last.
    double At = 0., Step = Fine;
    TArray<double> Side{0.};
    for (int I = 1; I <= Half; ++I)
    {
        Side.Add(At += Step);
        Step *= I < Half * .42 ? 1.004 : I < Half * .8 ? 1.052 : 1.3;
    }
    for (int I = Half; I > 0; --I)
        Line.Add(-Side[I]);
    Line.Append(Side);
    const int N = Line.Num();
    Rest.SetNum(N * N);
    Points.SetNum(N * N);
    Normals.Init(V::UpVector, N * N);
    Drift.SetNum(N * N);
    Dyes.SetNum(N * N);
    Colors.SetNum(N * N);
    Tangents.Init(FProcMeshTangent(1.f, 0.f, 0.f), N * N);
    for (int J = 0; J < N; ++J)
        for (int I = 0; I < N; ++I)
        {
            Rest[J * N + I] = V(Line[I], Line[J], 0.);
            if (I && J)
            {
                const int D = J * N + I, C = D - 1, B = D - N, A = B - 1;
                Faces.Append({A, C, B, C, D, B});
            }
        }
}

void Sheet::Draw(UProceduralMeshComponent *Component, UMaterialInterface *Coat, const Tide &Sea, V Middle, double T, double White, Stirring Extra)
{
    const int N = Line.Num();
    double High = 0.;
    for (const auto &W : Sea.Waves)
        High += W.High * .5;
    const auto Slot = [N](int I) { return FMath::Clamp(I, 0, N - 1); };
    ParallelFor(N, [&](int J) {
        for (int I = 0; I < N; ++I)
        {
            const int K = J * N + I;
            const double X = Middle.X + Line[I], Y = Middle.Y + Line[J];
            const double Coarse = FMath::Max(Line[Slot(I + 1)] - Line[Slot(I - 1)], Line[Slot(J + 1)] - Line[Slot(J - 1)]) * .5;
            V P = Sea.Carry(X, Y, T, Coarse);
            Drift[K] = FVector2D(P.X - X, P.Y - Y);
            const Ripple More = Extra(P.X, P.Y);
            const double Crest = FMath::SmoothStep(-.2, 1.25, P.Z / FMath::Max(1., High));
            P.Z += More.Lift;
            Points[K] = P;
            Dyes[K] = FLinearColor(float(More.Foam), float(More.Light), float(More.Shade), float(Crest));
        }
    });
    ParallelFor(N, [&](int J) {
        for (int I = 0; I < N; ++I)
        {
            const int K = J * N + I, L = J * N + Slot(I - 1), R = J * N + Slot(I + 1), A = Slot(J - 1) * N + I, B = Slot(J + 1) * N + I;
            const V DX = Points[R] - Points[L], DY = Points[B] - Points[A];
            Normals[K] = (DX ^ DY).GetSafeNormal();
            Tangents[K] = FProcMeshTangent(DX.GetSafeNormal(), false);
            // Where the crest crowds together, it breaks.
            const double Wide = (Line[Slot(I + 1)] - Line[Slot(I - 1)]) * (Line[Slot(J + 1)] - Line[Slot(J - 1)]);
            const double Crowd = 1. - FMath::Max(0., DX.X * DY.Y - DX.Y * DY.X) / Wide;
            const double Fold = FMath::SmoothStep(.17, .62, Crowd);
            FLinearColor Dye = Dyes[K];
            Dye.R = float(FMath::Clamp(Dye.R + White * Fold * (.35 + .65 * Dye.A), 0., 1.));
            Colors[K] = Dye.GetClamped().ToFColor(false);
        }
    });
    if (!Component->GetNumSections())
    {
        Component->CreateMeshSection(0, Points, Faces, Normals, Drift, None, None, None, Colors, Tangents, false);
        Component->SetMaterial(0, Coat);
    }
    else
        Component->UpdateMeshSection(0, Points, Normals, Drift, None, None, None, Colors, Tangents);
}

namespace Skiff
{
double Beam(double X)
{
    const double S = X / Long;
    return S > 0. ? 106. * FMath::Pow(FMath::Max(0., 1. - FMath::Pow(FMath::Min(S, 1.), 2.5)), .74) : 106. * (1. - .36 * FMath::Pow(-S, 2.2));
}
double Rail(double X)
{
    const double S = X / Long;
    return 58. + (S > 0. ? 46. : 20.) * S * S;
}
namespace
{
double Keel(double X)
{
    const double S = X / Long;
    return -44. + 9. * S * S + (S > .62 ? 340. * FMath::Pow(S - .62, 2.2) : 0.);
}
// Round in the bilge and nearly upright at the top. T runs from keel to rail.
V Skin(double X, double T, double In)
{
    const double A = T * UE_DOUBLE_PI * .5, B = Beam(X), Low = Keel(X), High = Rail(X);
    const double Y = B * FMath::Pow(sin(A), .82), Z = FMath::Lerp(Low, High, .42 * T + .58 * (1. - cos(A)));
    const double S = FMath::Max(X, 0.) / Long;
    // The stem leans forward.
    return V(X + 34. * S * S * S * T, FMath::Max(0., Y - In * (.35 + .65 * T)), Z + In * (1. - T));
}
} // namespace
double Inside(V Local)
{
    if (FMath::Abs(Local.X) > Long)
        return -1000.;
    // The width at the waterline.
    return FMath::Min(Beam(Local.X) * .9 - FMath::Abs(Local.Y), Long - 4. - FMath::Abs(Local.X));
}

void Build(Mesh &M, Mesh &Glow)
{
    const Finish Oak(0x5b3d27, .74), Tar(0x2b211b, .7), Pale(0x8a6440, .78), Iron(0x2f3236, .48, .62), Brass(0xa9793a, .42, .7), Rope(0x9c8457, .93), Cloth(0x39464a, .95);
    constexpr int Strakes = 7, Columns = 57;
    const V Up(0., 0., 1.);
    const auto Along = [](int I) { return -Long + 2. * Long * I / (Columns - 1.); };
    const auto Grain = [](double X, double T, int K) {
        return .86 + .1 * sin(X * .061 + K * 2.1) + .07 * sin(X * .23 + 5. * T + K) + .05 * sin(T * 90. + .8 * sin(X * .03 + K));
    };
    for (int Side : {-1, 1})
    {
        const auto Turn = [Side](V P) { return V(P.X, P.Y * Side, P.Z); };
        for (int K = 0; K < Strakes; ++K)
        {
            const double A = double(K) / Strakes, B = double(K + 1) / Strakes;
            // Each plank stands out over the one below it.
            const auto Outer = [&](double X, double U) { return Turn(Skin(X, FMath::Lerp(A, B, U), -3.2 * (1. - U))); };
            const auto Inner = [&](double X, double U) { return Turn(Skin(X, FMath::Lerp(A, B, U), 2.6 - 2.2 * (1. - U))); };
            const Finish Plank = K == Strakes - 1 ? Finish(0x7b3527, .66) : K < 3 ? Tar : Oak;
            for (int Face : {1, -1})
            {
                const auto Shape = [&](double X, double U) { return Face > 0 ? Outer(X, U) : Inner(X, U); };
                const auto Row = [&](int I, int J) -> Mesh::PatchSample {
                    const double X = Along(I), U = J / 3.;
                    const V P = Shape(X, U), DX = Shape(FMath::Min(X + 3., Long), U) - Shape(X - 3., U), DU = Shape(X, U + .04) - Shape(X, U - .04);
                    V Out = (DX ^ DU).GetSafeNormal();
                    if ((Out.Y * Side > 0.) != (Face > 0))
                        Out = -Out;
                    // Wet and dark low down, worn pale at the top edge.
                    const double Damp = .6 + .4 * FMath::SmoothStep(-6., 30., P.Z);
                    return {P, Out, (Face > 0 ? Plank : Pale.Shade(.72)).Shade(float(Grain(X, U + K, K + 9 * Face) * Damp))};
                };
                // The winding follows the side that is seen.
                if (Face * Side > 0)
                    M.Patch(Columns, 4, [&](int I, int J) { return Row(I, J); });
                else
                    M.Patch(Columns, 4, [&](int I, int J) { return Row(Columns - 1 - I, J); });
            }
            // The edge below each plank, which draws its line of shadow.
            for (int I = 1; I < Columns; ++I)
            {
                const double X = Along(I - 1), Z = Along(I);
                M.Quad(Outer(X, 0.), Outer(Z, 0.), Turn(Skin(Z, A, 0.)), Turn(Skin(X, A, 0.)), Plank.Shade(.5), -Up);
            }
        }
        // Ribs, and the rail over their heads.
        for (int I = 0; I < 13; ++I)
        {
            const double X = -285. + 46. * I;
            V Last = Turn(Skin(X, .12, 4.));
            for (int J = 1; J <= 8; ++J)
            {
                const V Next = Turn(Skin(X, .12 + .86 * J / 8., 4.));
                M.Stem(Last, Next, 3.4, 3.4, Pale.Shade(.62), 6);
                Last = Next;
            }
        }
        for (int I = 1; I < Columns; ++I)
        {
            const V A = Turn(Skin(Along(I - 1), 1., 1.)) + Up * 2., B = Turn(Skin(Along(I), 1., 1.)) + Up * 2.;
            const V Out(0., Side * 5.4, 0.), Thick(0., 0., 3.2);
            const Finish Wear = Pale.Shade(float(Grain(Along(I), 0., 31)));
            M.Quad(A - Out + Thick, B - Out + Thick, B + Out + Thick, A + Out + Thick, Wear, Up);
            M.Quad(A + Out + Thick, B + Out + Thick, B + Out - Thick, A + Out - Thick, Wear.Shade(.8), Out);
            M.Quad(A - Out + Thick, B - Out + Thick, B - Out - Thick, A - Out - Thick, Wear.Shade(.7), -Out);
            M.Quad(A - Out - Thick, B - Out - Thick, B + Out - Thick, A + Out - Thick, Wear.Shade(.5), -Up);
        }
        // An oar along the side, and the pin that holds it.
        const V Butt(-235., Side * 71., 41.), Blade(150., Side * 66., 45.);
        M.Stem(Butt, Blade, 2.8, 2.5, Pale, 9);
        M.Block(Blade + V(36., 0., 1.), {40., 8., 1.4}, Pale.Shade(.9), FRotator(1., 0., 20. * Side));
        const V Pin = Turn(Skin(-20., 1., 1.)) + Up * 4.;
        for (int S : {-1, 1})
            M.Stem(Pin + V(6. * S, 0., 0.), Pin + V(7. * S, 0., 15.), 1.5, 1.3, Iron, 8);
    }
    // The stern is closed by a flat board. The bow has a stem that stands proud.
    for (int Face : {-1, 1})
        for (int J = 1; J <= 14; ++J)
        {
            const V A = Skin(-Long, (J - 1) / 14., 0.) + V(Face * 2.5, 0., 0.), B = Skin(-Long, J / 14., 0.) + V(Face * 2.5, 0., 0.);
            M.Quad(V(A.X, -A.Y, A.Z), A, B, V(B.X, -B.Y, B.Z), (J % 5 == 0 ? Tar : Oak).Shade(float(Grain(J * 9., 0., 3))), V(Face, 0., 0.));
        }
    M.Block(V(-Long, 0., Rail(-Long) + 3.), {5., Beam(-Long) + 4., 4.}, Pale);
    V Last(150., 0., Keel(150.) - 5.);
    for (int I = 1; I <= 18; ++I)
    {
        const double U = I / 18., X = FMath::Lerp(150., Long, FMath::Min(1., U * 1.5)), T = FMath::Max(0., U * 1.5 - 1.) * 2.;
        const V Next = T > 0. ? Skin(Long, T, 0.) + V(4., 0., T >= 1. ? 14. : 0.) : V(X, 0., Keel(X) - 5.);
        M.Stem(Last, Next, 6.4, 6.4, I == 18 ? Pale : Tar, 8);
        Last = Next;
    }
    M.Block(V(-90., 0., Keel(0.) - 4.), {240., 4.5, 6.}, Tar);
    // Floor boards with gaps, and three benches.
    for (int I = -4; I <= 4; ++I)
    {
        const double Y = I * 17.4, Far = I == 0 ? 268. : 262. - 14. * FMath::Abs(I);
        M.Block(V((Far - 306.) * .5, Y, Floor - 2.), {(Far + 306.) * .5, 8.1, 2.}, Pale.Shade(float(.66 + .07 * sin(I * 2.7))));
    }
    for (double X : {-222., 176.})
    {
        M.Block(V(X, 0., 39.), {15., Beam(X) - 7., 2.4}, Pale.Shade(.86));
        M.Block(V(X, 0., 24.), {3., 6., 14.}, Oak);
    }
    // A crook at the bow with the lantern on it.
    const V Foot(262., -34., 20.), Head(262., -40., 202.);
    M.Stem(Foot, Head, 4.4, 3.3, Oak, 11);
    M.Stem(Head - Up * 6., Lantern + Up * 22., 2.6, 1.8, Iron, 9);
    for (double Z : {60., 196.})
        M.Stem(V(262., -36., Z), V(262., -36.5, Z + 5.), 5., 5., Iron, 11);
    M.Stem(Lantern + Up * 14., Lantern + Up * 23., 1., 1., Iron, 7);
    M.Stem(Lantern + Up * 9., Lantern + Up * 15., 10., 2.5, Brass, 12);
    M.Stem(Lantern - Up * 13., Lantern - Up * 10., 9., 9., Brass, 12);
    for (int I = 0; I < 6; ++I)
    {
        const V Out(8. * cos(I * Tau / 6.), 8. * sin(I * Tau / 6.), 0.);
        M.Stem(Lantern + Out - Up * 11., Lantern + Out + Up * 10., .8, .8, Iron, 6);
    }
    Glow.Stem(Lantern - Up * 10., Lantern + Up * 9., 6.2, 5.6, Finish(0xffb347, .8, 0., 5.5), 14);
    // What is brought along: a coil of rope, a chest of tackle, a bucket and a
    // tarpaulin under the bow.
    for (int I = 0; I < 5; ++I)
    {
        V From(-158. + 21., 40., Floor + 3. + 4.2 * I);
        for (int J = 1; J <= 20; ++J)
        {
            const double A = J * Tau / 20., R = 21. - 1.1 * (I % 2);
            const V Next(-158. + R * cos(A), 40. + R * sin(A), Floor + 3. + 4.2 * (I + J / 20.));
            M.Stem(From, Next, 2.3, 2.3, Rope.Shade(float(.8 + .12 * sin(J * 3. + I))), 6);
            From = Next;
        }
    }
    M.Block(V(-264., -22., Floor + 17.), {24., 34., 17.}, Oak.Shade(.9), FRotator(0., 6., 0.));
    M.Block(V(-264., -22., Floor + 36.), {25.5, 35.5, 3.}, Oak.Shade(1.12), FRotator(0., 6., 0.));
    for (int S : {-1, 1})
        M.Block(V(-264., -22. + 20. * S, Floor + 19.), {26., 2.4, 19.}, Iron, FRotator(0., 6., 0.));
    M.Stem(V(-140., -46., Floor), V(-140., -46., Floor + 27.), 12., 15., Pale.Shade(.8), 16);
    for (double Z : {5., 19.})
        M.Stem(V(-140., -46., Floor + Z), V(-140., -46., Floor + Z + 3.), 13.4 + Z * .1, 13.8 + Z * .1, Iron, 16);
    M.Cloth([&](double I, double J) {
        const double X = 196. + 9. * I, U = J / 14. * 2. - 1., B = Beam(X) - 9.;
        return V(X, B * U, Floor + 13. + 9. * (1. - U * U) + 4. * sin(I * 1.3 + 3. * U) * (1. - U * U) + 3. * sin(9. * U + I * .4) + .05 * I * I);
    }, 11, 14, Cloth);
}
} // namespace Skiff

void Spume::Card(EKind Kind, V P, V U, V W, FLinearColor Light, float Body, double Late)
{
    Leaves.Add({{P - U - W, P + U - W, P - U + W, P + U + W},
                {FVector2D(-1., -1.), FVector2D(1., -1.), FVector2D(-1., 1.), FVector2D(1., 1.)},
                {Body, Body, Body, Body}, Light, float(16. * double(uint8(Kind)) + 15.9 * Late), 0.});
}
void Spume::Wall(const V (&P)[4], const FVector2D (&Coord)[4], const float (&Body)[4], FLinearColor Light, double Late)
{
    Leaves.Add({{P[0], P[1], P[2], P[3]}, {Coord[0], Coord[1], Coord[2], Coord[3]}, {Body[0], Body[1], Body[2], Body[3]},
                Light, float(16. * double(uint8(EKind::Wall)) + 15.9 * Late), 0.});
}
void Spume::Fill(Mesh &M, V Eye)
{
    TArray<TPair<double, int32>> Order;
    Order.Reserve(Leaves.Num());
    for (int32 I = 0; I < Leaves.Num(); ++I)
        Order.Emplace(((Leaves[I].P[0] + Leaves[I].P[3]) * .5 - Eye).SizeSquared(), I);
    Order.Sort([](const auto &A, const auto &B) { return A.Key > B.Key; });
    for (const auto &[Far, I] : Order)
        M.Veil(Leaves[I].P, Leaves[I].Coord, Leaves[I].Body, Leaves[I].Light, Leaves[I].Key);
}

void Throw(Spume &M, const Spout &S, double T, V Eye, FLinearColor Light)
{
    if (T < S.At || T > S.Until + S.Life * 1.6)
        return;
    FRandomStream Pick(S.Seed);
    for (int I = 0; I < S.Count; ++I)
    {
        const double Born = FMath::Lerp(S.At, S.Until, FMath::Pow(Pick.FRand(), 1.4f));
        const double A = Pick.FRand() * Tau, R = FMath::Lerp(S.Hollow, 1., FMath::Sqrt(Pick.FRand())), Tall = Pick.FRandRange(.3f, 1.1f), Late = Pick.FRand(), Kind = Pick.FRand();
        const bool Mist = Kind < S.Fine;
        const double Life = S.Life * Pick.FRandRange(.55f, 1.f) * (Mist ? 1.6 : 1.), Age = T - Born;
        const V Spill(Pick.FRandRange(-1.f, 1.f), Pick.FRandRange(-1.f, 1.f), Pick.FRandRange(-.5f, .8f));
        if (Age <= 0. || Age >= Life)
            continue;
        const V Out(cos(A), sin(A), 0.);
        // Air holds back what is fine. It hangs and drifts while the rest falls.
        const double Held = Mist ? 2.6 : .45, Slowed = (1. - exp(-Held * Age)) / Held, Weight = Mist ? 60. : 981.;
        const V Speed = S.Way * Tall + Out * (S.Wild * R) + Spill * (S.Wild * .3);
        const V P = S.From + Out * (S.Wide * R) + Speed * Slowed - V::UpVector * (.5 * Weight * Age * Age / (1. + .5 * Held * Age));
        const V Now = Speed * exp(-Held * Age) - V::UpVector * (Weight * Age / (1. + Held * Age));
        const V Sight = (P - Eye).GetSafeNormal();
        V Long = V::VectorPlaneProject(Now, Sight);
        const double Pace = Long.Size();
        Long = !Mist && Pace > 1. ? Long / Pace : V::VectorPlaneProject(V::UpVector, Sight).GetSafeNormal();
        const double U = Age / Life, Grow = S.Size * (Mist ? .6 + 1.5 * FMath::Sqrt(U) : .4 + .6 * U) * (.7 + .6 * Late);
        const double Stretch = Mist ? 1. : 1.1 + .9 * FMath::Min(1., Pace / 1100.);
        // Do not fill the picture when some of it passes the lens.
        const double Clear = FMath::SmoothStep(150., 600., (P - Eye).Size());
        const float Left = float(FMath::Min(1., Age * (Mist ? 5. : 12.)) * (1. - U * U) * (Mist ? .5 * (1. - .5 * U) : 1.) * S.Thick * Clear);
        if (Left > .02f)
            M.Card(Mist ? Spume::EKind::Mist : Spume::EKind::Drops, P, (Long ^ Sight) * Grow, Long * (Grow * Stretch), Light * float(.8 + .3 * Late), Left, Late);
    }
}

void Raise(Spume &M, const Crown &C, double T, V Eye, FLinearColor Light)
{
    constexpr int Round = 60, High = 22;
    constexpr double Life = 1.35;
    if (T <= C.At || T > C.Until + Life)
        return;
    const V Side = V::CrossProduct(V::UpVector, C.Along).GetSafeNormal();
    // Uneven around, but closed.
    const auto Rough = [&](double A, double Way) {
        const double P = C.Seed * 1.7;
        return .5 + .22 * sin(3. * A + P) + .15 * sin(7. * A - 2. * P + Way) + .08 * sin(13. * A + 3. * P - Way);
    };
    struct Point
    {
        V P;
        FVector2D Coord;
        float Body;
    };
    TArray<Point> Grid;
    Grid.SetNum((Round + 1) * (High + 1));
    // The first water thrown is the upper edge, and the last is at the foot.
    const double Last = FMath::Min(T, C.Until), Length = FMath::Max(.05, C.Until - C.At);
    for (int J = 0; J <= High; ++J)
        for (int I = 0; I <= Round; ++I)
        {
            const double A = Tau * I / Round, V0 = double(J) / High, Born = FMath::Lerp(C.At, Last, V0), Age = T - Born, Spent = (Born - C.At) / Length;
            const double Jag = Rough(A, 5. * Spent), Push = (1. - .62 * Spent) * (.62 + .62 * Jag);
            const V Dir = C.Along * (cos(A) * C.Long) + Side * sin(A);
            const double Slowed = (1. - exp(-.5 * Age)) / .5;
            const V Go = C.Way * Push + Dir * (C.Out * (.55 + .75 * Rough(A + 1., 0.)) * (1. - .35 * Spent)) + V::UpVector * (C.Rise * Push);
            Point &Q = Grid[J * (Round + 1) + I];
            Q.P = C.From + Dir * C.Wide + Go * Slowed - V::UpVector * (490.5 * Age * Age / (1. + .16 * Age));
            // The pattern travels with the water.
            Q.Coord = FVector2D(A * C.Wide * (.5 + .5 * C.Long) * .01, Born * C.Rise * .0062);
            // It thins as it spreads, and most of all at the edge.
            const double Thin = FMath::Clamp(1. - Age / (Life * (.55 + .5 * Jag)), 0., 1.);
            Q.Body = float(Thin * FMath::SmoothStep(-.02, .3, V0 + .10 * Jag) * FMath::SmoothStep(-140., 30., Q.P.Z - C.From.Z + 60.) * FMath::Min(1., (T - C.At) * 12.) * FMath::SmoothStep(150., 500., (Q.P - Eye).Size()));
        }
    for (int J = 0; J < High; ++J)
        for (int I = 0; I < Round; ++I)
        {
            const Point *Q[4] = {&Grid[J * (Round + 1) + I], &Grid[J * (Round + 1) + I + 1], &Grid[(J + 1) * (Round + 1) + I], &Grid[(J + 1) * (Round + 1) + I + 1]};
            if (Q[0]->Body + Q[1]->Body + Q[2]->Body + Q[3]->Body < .04f)
                continue;
            M.Wall({Q[0]->P, Q[1]->P, Q[2]->P, Q[3]->P}, {Q[0]->Coord, Q[1]->Coord, Q[2]->Coord, Q[3]->Coord},
                   {Q[0]->Body, Q[1]->Body, Q[2]->Body, Q[3]->Body}, Light, FMath::Frac(C.Seed * .137));
        }
}

void Pour(Mesh &M, double T, V Eye, V Look, V Wind, int Count, FLinearColor Light)
{
    FRandomStream Pick(77);
    const V Fall = V(0., 0., -900.) + Wind;
    const V Middle = Eye + Look.GetSafeNormal() * 620.;
    constexpr double Box = 720.;
    for (int I = 0; I < Count; ++I)
    {
        const V Start(Pick.FRand(), Pick.FRand(), Pick.FRand());
        const double Quick = Pick.FRandRange(.9f, 1.15f), Bright = Pick.FRandRange(.35f, 1.f);
        const V Gone = Start * (2. * Box) + Fall * (Quick * T) - Middle;
        const V P = Middle - V(Box) + V(Part(Gone.X / (2. * Box)), Part(Gone.Y / (2. * Box)), Part(Gone.Z / (2. * Box))) * (2. * Box);
        const V Way = P - Eye;
        const double Far = Way.Size();
        if (Far < 70. || (Way | Look) < 0.)
            continue;
        const V Long = Fall.GetSafeNormal() * (11. + 16. * Bright), Across = (Fall ^ Way).GetSafeNormal() * (.13 + .00042 * Far);
        Finish Drop(0xffffff, 1.f, 0.f, float(.34 * Bright * FMath::SmoothStep(70., 190., Far) * (1. - FMath::SmoothStep(900., 1500., Far))));
        Drop.Color = Light;
        M.Glow(P, Across, Long, Drop);
    }
}
} // namespace Cinema

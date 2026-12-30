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

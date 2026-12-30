#include "Vessel.h"
#include "Async/ParallelFor.h"
#include "Components/PointLightComponent.h"
#include "HavenKit.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Scenery.h"

namespace Cinema
{
namespace
{
using Hearth::Chance;
using Hearth::Mottle;
using Hearth::Side;
using Hearth::Tint;
using Hearth::Vary;
using Meadow::Terra::Blend;
constexpr double Pi = UE_DOUBLE_PI, Tau = UE_DOUBLE_TWO_PI;
const V Up(0., 0., 1.), Bow(1., 0., 0.), East(0., 1., 0.);

// What the ship is made of.
namespace Dye
{
const Finish Cedar(0x8a4a28, .7), Oak(0x5c3524, .78), Pitch(0x1f1a20, .92), Plankwood(0xa0683c, .76), Root(0x7a604a, .88), Night(0x1d3558, .5),
    Sea(0x2f5f8e, .48), Brass(0xb77a34, .34, .78, .03), Gold(0xe2a748, .28, .82, .04), Bronze(0x8c5030, .42, .72, .03), Steel(0x56637a, .33, .78, .03),
    Iron(0x2b2f40, .46, .66), Stone(0xa79a88, .9), Slate(0x7d8696, .88), Leather(0x4d2a20, .66), Hemp(0xc7a468, .94), Ember(0xff9a34, .6, 0., 1.6),
    Teal(0x35d3c4, .4, 0., 1.1);
// The seven dyes of the Loom.
const uint32 Yarn[] = {0xffb43c, 0xb464f0, 0x64dcc8, 0xffdc64, 0x64b4ff, 0xff8c00, 0xb48cdc};
} // namespace Dye

// The shape of the hull, after hull.hpp of Departure-07. U runs from the stern
// to the bow and W from the keel to the gunwale.
constexpr double Unit = Vessel::Unit, Stern = -5.6 * Unit, Long = 12. * Unit;
constexpr double StepBack = 778., StepFront = 948., StepTop = 160., Bulkhead = 1040.;
double Along(double X)
{
    return (X - Stern) / Long;
}
double Foot(double U)
{
    return Unit * (-1.73 + 1.5 * FMath::Pow(1. - U, 3.) + 3.73 * FMath::Pow(U, 5.));
}
double Edge(double U)
{
    return Unit * (.26 + .87 * FMath::Pow(1. - U, 3.) + 2.07 * FMath::Pow(U, 5.));
}
// The deck lies level and leaves the edge of the hull to rise past it.
double Walk(double X)
{
    const double U = Along(X);
    return U < .55 ? Edge(U) : Edge(.55) + (U - .55) * .9 * Unit;
}
double Half(double U, double W)
{
    return Unit * 1.65 * FMath::Pow(FMath::Max(0., sin(UE_DOUBLE_PI * FMath::Clamp(U, 0., 1.))), .68) * FMath::Pow(FMath::Max(W, 0.), .54);
}
V Shape(double U, double W, int Hand)
{
    return V(Stern + Long * U, Hand * Half(U, W), FMath::Lerp(Foot(U), Edge(U), W));
}
V Away(double U, double W, int Hand)
{
    U = FMath::Clamp(U, .012, .988);
    W = FMath::Clamp(W, .02, .99);
    const V N = (Shape(U + .004, W, Hand) - Shape(U - .004, W, Hand)) ^ (Shape(U, W + .008, Hand) - Shape(U, W - .008, Hand));
    return N.GetSafeNormal() * ((N | V(0., Hand, -.4)) < 0. ? -1. : 1.);
}
// A place on the hull, and so far outside it.
V Hull(double U, double W, int Hand, double Out = 0.)
{
    return Shape(U, W, Hand) + Away(U, W, Hand) * Out;
}
double RailTop(double U)
{
    const double Fore = 8. + 40. * FMath::SmoothStep(.8, .87, U) * (1. - FMath::SmoothStep(.92, 1., U));
    return FMath::Max(Walk(Stern + Long * FMath::Min(U, Along(Bulkhead))) + 90., Edge(U) + Fore);
}
// The ribs stand outside the planks and hold the stones between them.
constexpr int Ribs = 14;
double RibAt(int I)
{
    return (I + .62) / 14.2;
}

// A surface from two numbers between zero and one, facing Out in its middle.
template <typename Map, typename Ink> void Sheet(Mesh &M, int Columns, int Rows, V Out, Map At, Ink Paint)
{
    auto Slope = [&](double U, double W) {
        const double A = .3 / Columns, B = .3 / Rows;
        return (At(FMath::Min(1., U + A), W) - At(FMath::Max(0., U - A), W)) ^ (At(U, FMath::Min(1., W + B)) - At(U, FMath::Max(0., W - B)));
    };
    const bool Flip = (Slope(.5, .5) | Out) < 0.;
    M.Patch(Columns + 1, Rows + 1, [&](int I, int J) -> Mesh::PatchSample {
        const double U = Flip ? 1. - double(I) / Columns : double(I) / Columns, W = double(J) / Rows;
        const V P = At(U, W);
        return {P, Slope(U, W).GetSafeNormal(1.e-20) * (Flip ? -1. : 1.), Paint(U, W, P)};
    });
}

// A round thing along a path. Thick and Paint take the way along it, from zero
// to one, and the angle around it.
template <typename Path, typename Girth, typename Ink>
void Sweep(Mesh &M, int Steps, int Sides, Path At, Girth Thick, Ink Paint)
{
    TArray<V> Mid, Over, Side, Ahead;
    V Last = V::ZeroVector;
    for (int J = 0; J <= Steps; ++J)
    {
        const double T = double(J) / Steps;
        const V Run = (At(FMath::Min(1., T + .3 / Steps)) - At(FMath::Max(0., T - .3 / Steps))).GetSafeNormal(1.e-20);
        if (!J)
            Last = (FMath::Abs(Run.Z) < .9 ? Up : Bow);
        Last = (Last - Run * (Last | Run)).GetSafeNormal(1.e-20);
        Mid.Add(At(T));
        Ahead.Add(Run);
        Over.Add(Last);
        Side.Add(Run ^ Last);
    }
    M.Patch(Sides + 1, Steps + 3, [&](int I, int J) -> Mesh::PatchSample {
        const int K = FMath::Clamp(J - 1, 0, Steps);
        const double T = double(K) / Steps, A = (I % Sides) * Tau / Sides;
        const V Ray = Over[K] * cos(A) + Side[K] * sin(A);
        if (J == 0 || J == Steps + 2)
            return {Mid[K], J ? Ahead[K] : -Ahead[K], Paint(T, A).Shade(.8)};
        return {Mid[K] + Ray * Thick(T, A), Ray, Paint(T, A)};
    });
}
template <typename Path> void Wire(Mesh &M, int Steps, int Sides, double R, Finish Paint, Path At)
{
    Sweep(M, Steps, Sides, At, [=](double, double) { return R; }, [=](double, double) { return Paint; });
}

// A board with soft edges on any surface. At takes the way along it, the way
// across from zero to one, and the height over the surface.
struct Cut
{
    double Thick = 4., Soft = .05, Tip = 2.;
    int Steps = 8, Grain = 6;
};
template <typename Map> void Board(Mesh &M, Map At, double From, double To, Cut How, Finish Paint, double Key)
{
    struct Line
    {
        double Place, Rise, Turn;
    };
    TArray<Line> Across, Length;
    auto Ends = [](TArray<Line> &Out, double A, double B, double Soft, int Inner) {
        Out.Append({{A, 0., -3.}, {A, .68, -1.3}, {A + Soft, 1., -.25}});
        for (int I = 1; I < Inner; ++I)
            Out.Add({FMath::Lerp(A + Soft, B - Soft, double(I) / Inner), 1., 0.});
        Out.Append({{B - Soft, 1., .25}, {B, .68, 1.3}, {B, 0., 3.}});
    };
    Ends(Across, 0., 1., How.Soft, How.Grain);
    Ends(Length, From, To, FMath::Min(How.Tip, .2 * (To - From)), How.Steps);
    const double Mid = .5 * (From + To), Step = (To - From) * .01;
    const V Face = At(Mid, .5, 1.) - At(Mid, .5, 0.);
    const bool Flip = (((At(Mid, .52, 0.) - At(Mid, .48, 0.)) ^ (At(Mid + Step, .5, 0.) - At(Mid - Step, .5, 0.))) | Face) < 0.;
    M.Patch(Across.Num(), Length.Num(), [&](int I, int J) -> Mesh::PatchSample {
        const Line &A = Across[Flip ? Across.Num() - 1 - I : I], &B = Length[J];
        const double Rise = FMath::Min(A.Rise, B.Rise), D = Rise > 0. ? How.Thick * Rise : -.3 * How.Thick;
        const V P = At(B.Place, A.Place, D);
        const V Wide = (At(B.Place, A.Place + .02, D) - At(B.Place, A.Place - .02, D)).GetSafeNormal(1.e-20);
        const V Run = (At(B.Place + Step, A.Place, D) - At(B.Place - Step, A.Place, D)).GetSafeNormal(1.e-20);
        const V Out = (Wide ^ Run).GetSafeNormal(1.e-20) * (Flip ? -1. : 1.);
        // Streaks run with the grain, and the cut ends drink more of the oil.
        const double Streak = Vary(Key + A.Place * 17.3, .13) + .07 * sin(B.Place * .021 + Key * 9. + A.Place * 5.) + .06 * sin(B.Place * .071 - A.Place * 8. + Key);
        const double Tip = 1. - .22 * exp(-FMath::Min(B.Place - From, To - B.Place) / 9.);
        const double Lit = Rise == 0. ? .34 : Rise < 1. ? .86 : FMath::Abs(A.Turn) > 0. ? 1.14 : 1.;
        return {P, (Out + Wide * A.Turn + Run * B.Turn).GetSafeNormal(), Paint.Shade((1. + Streak) * Tip * Lit)};
    });
}

// The head of a rivet or a nail.
void Stud(Mesh &M, V P, V N, double R, Finish Paint)
{
    V A, B;
    N.FindBestAxisVectors(A, B);
    if (((A ^ B) | N) < 0.)
        B = -B;
    // Only the larger ones are ever seen close enough to look round.
    const int Sides = R > 2.3 ? 16 : 8, Rows = R > 2.3 ? 5 : 3;
    M.Patch(Sides + 1, Rows, [&](int I, int J) -> Mesh::PatchSample {
        const double T = (I % Sides) * Tau / Sides, Q = .5 * Pi * J / (Rows - 1.);
        const V Ray = A * cos(T) + B * sin(T);
        return {P + Ray * (R * cos(Q)) + N * (R * (.72 * sin(Q) - .1)), (N * (.2 + sin(Q)) + Ray * cos(Q)).GetSafeNormal(), Paint.Shade(J ? 1.1 : .62)};
    });
}

// A cut stone in a diamond of metal.
void Jewel(Mesh &M, V P, V A, V B, V N, Finish Mount, Finish Gem)
{
    auto Corner = [&](int I, double R, double H) { return P + (I % 2 ? B : A) * (I % 4 < 2 ? R : -R) + N * H; };
    constexpr double R[] = {1., 1., .92, .74, .68, .34, 0.}, H[] = {-.2, .5, .72, .72, .42, 1., 1.06};
    for (int J = 0; J < 6; ++J)
        for (int I = 0; I < 4; ++I)
        {
            const V Q = Corner(I, R[J], H[J]), S = Corner(I + 1, R[J], H[J]), T = Corner(I + 1, R[J + 1], H[J + 1]), U = Corner(I, R[J + 1], H[J + 1]);
            const V Out = (Q + S) * .5 - P + N * .3;
            M.Quad(Q, S, T, U, J < 4 ? Mount.Shade(J == 1 ? 1.3 : J == 3 ? .5 : 1.) : Gem.Shade(.72 + .17 * ((I + J) % 4)), J == 3 ? N : Out);
        }
}

// A long feather or blade that bends from A over B to C, with a raised spine.
// Barbs of one makes a feather, and zero a smooth blade.
void Feather(Mesh &M, V A, V B, V C, V Out, double Width, Finish Fill, Finish Spine, double Barbs = 1., double Swell = .3)
{
    const double Whole = (B - A).Size() + (C - B).Size();
    const bool Small = Width < 11. && Barbs > 0.;
    auto Mid = [&](double F) { return A * ((1. - F) * (1. - F)) + B * (2. * F * (1. - F)) + C * (F * F); };
    auto Over = [&](double F) { return (Out ^ ((B - A) * (1. - F) + (C - B) * F)).GetSafeNormal(1.e-20); };
    // A feather is broad and round toward its end, and a blade is pointed.
    auto Wide = [&](double F) {
        return Barbs > 0. ? Width * FMath::Pow(FMath::Max(.0002, sin(Pi * FMath::Pow(FMath::Clamp(F, 0., 1.), 1.55))), .5) * (.55 + .5 * F)
                          : Width * FMath::Pow(FMath::Max(.0004, sin(Pi * FMath::Pow(F, .86))), .62) * (1.18 - .5 * F);
    };
    auto At = [&](double T, double F, double Lift) {
        const double S = 2. * T - 1., W = Wide(F);
        const V N = (((B - A) * (1. - F) + (C - B) * F) ^ Over(F)).GetSafeNormal(1.e-20);
        const V Face = (N | Out) < 0. ? -N : N;
        return Mid(F) + Over(F) * (S * W) + Face * (Lift * W * Swell * FMath::Pow(1. - S * S, .8));
    };
    // The barbs run out from the spine toward the tip, as lines in the paint.
    const double Lines = Whole / FMath::Clamp(Width * .16, 1.4, 5.);
    const int Rows = Small ? 14 : Barbs > 0. ? FMath::Clamp(int(Lines * 3.), 24, 110) : 18;
    for (double Lift : {1., -.45})
        Sheet(M, Small ? 6 : 10, Rows, Out * Lift, [&](double T, double F) { return At(T, F, Lift); }, [&](double T, double F, const V &) {
            const double S = FMath::Abs(2. * T - 1.);
            const double Line = Small ? 0. : Barbs * .15 * sin((F * Lines - S * Width * .1) * Tau);
            const double Band = Barbs * .13 * sin(F * 9. + S * 2.);
            return Blend(Fill, Spine, FMath::SmoothStep(.8, 1., S) * .55).Shade((.78 + .34 * F + Line + Band) * (Lift > 0. ? 1. : .7));
        });
    Sweep(M, Small ? 7 : 20, Small ? 4 : 6, [&](double F) { return At(.5, .01 + .95 * F, 1.); }, [&](double F, double) { return Width * (.1 - .07 * F); },
          [&](double, double) { return Spine; });
    if (Small)
        return;
    for (double T : {0., 1.})
        Sweep(M, 26, 5, [&](double F) { return At(T, .02 + .97 * F, 1.); }, [&](double, double) { return FMath::Min(1.6, Width * .035); }, [&](double, double) { return Spine; });
}

double Apart(const Finish &A, const Finish &B)
{
    return FMath::Abs(A.Color.R - B.Color.R) + FMath::Abs(A.Color.G - B.Color.G) + FMath::Abs(A.Color.B - B.Color.B);
}
// A shape turned on a lathe: rings of radius, height and paint. The metal is
// smooth where it bends gently and keeps a crisp edge where it doesn't.
void Turned(Mesh &M, V At, V Axis, std::initializer_list<Hearth::Ring> List, int Sides)
{
    const TArray<Hearth::Ring> Rings(List);
    Axis = Axis.GetSafeNormal();
    V A, Spare;
    Axis.FindBestAxisVectors(A, Spare);
    const V B = Axis ^ A;
    auto Lean = [&](int J) {
        const FVector2D D(Rings[J + 1].H - Rings[J].H, Rings[J].R - Rings[J + 1].R);
        return D.GetSafeNormal(1.e-12);
    };
    for (int J = 0; J + 1 < Rings.Num(); ++J)
    {
        const FVector2D Own = Lean(J), Below = J ? Lean(J - 1) : Own, Above = J + 2 < Rings.Num() ? Lean(J + 1) : Own;
        const bool Seam = Apart(Rings[J].Dye, Rings[J + 1].Dye) > .08;
        const FVector2D Ends[] = {(Own | Below) > .72 ? (Own + Below).GetSafeNormal() : Own, (Own | Above) > .72 ? (Own + Above).GetSafeNormal() : Own};
        M.Patch(Sides + 1, 2, [&](int I, int K) -> Mesh::PatchSample {
            const double T = (I % Sides) * Tau / Sides;
            const V Out = A * cos(T) + B * sin(T);
            const Hearth::Ring &Here = Rings[J + K];
            // Two metals meet at a clean line and never run into each other.
            return {At + Out * Here.R + Axis * Here.H, (Out * Ends[K].X + Axis * Ends[K].Y).GetSafeNormal(), (Seam ? Rings[J + 1] : Here).Dye.Shade(1. + .05 * sin(5. * T + J))};
        });
    }
}

// Laid rope, two strands around each other.
template <typename Path> void Rope(Mesh &M, int Steps, double R, double Turns, Finish Paint, Path At)
{
    Sweep(M, Steps, 6, At, [=](double T, double A) { return R * (1. + .2 * cos(2. * A - Tau * Turns * T)); },
          [=](double T, double A) { return Paint.Shade(.86 + .3 * cos(2. * A - Tau * Turns * T)); });
}

// ---------------------------------------------------------------- the hull ---

double Low(int Course)
{
    return .02 + .07 * Course;
}
void Strakes(Mesh &M, int Course)
{
    const double A = Low(Course), B = A + .07;
    const bool Wale = Course == 7, Top = Course == 13;
    for (int Hand : {-1, 1})
    {
        // The first course also closes the bottom as far as the keel.
        if (!Course)
            for (int I = 0; I < 7; ++I)
            {
                auto Under = [&](double X, double T, double D) { return Shape(Along(X), .024 * FMath::Pow(FMath::Max(T, 0.) * .97 + .03, 1.85), Hand) - Up * (D - 2.); };
                const double Each = (Long - 8.) / 7., From = Stern + 4. + Each * I;
                Board(M, Under, From + .35, From + Each - .35, {4.4, .06, 1.4, 24, 5}, Tint(Blend(Dye::Cedar, Dye::Oak, .5), I * 2.9 + Hand, .15), I * 2.9 + Hand);
            }
        // A dark lining behind the planks lets no sky through the seams.
        Sheet(M, 3, 90, V(0., Hand, 0.), [&](double T, double S) { return Hull(FMath::Lerp(.003, .997, S), FMath::Lerp(A - .008, FMath::Min(1., B + .008), T), Hand, -1.5); }, [](double, double, const V &) { return Dye::Pitch; });
        // The lower edge of each plank covers the upper edge of the one below.
        auto At = [&](double X, double T, double D) { return Hull(Along(X), FMath::Lerp(A - .004, B, T), Hand, D + FMath::Lerp(4.6, .4, T) + (Wale || Top ? 3. : 0.)); };
        const double Each = 390.;
        double From = Stern + 4.;
        for (int I = 0; From < Stern + Long - 8.; ++I)
        {
            const double Key = Course * 13.7 + I * 3.1 + Hand;
            double To = I ? From + Each * (.88 + .24 * Chance(Key)) : Stern + Each * (.25 + .75 * FMath::Frac(Course * .382 + (Hand > 0 ? .2 : 0.)));
            if (To > Stern + Long - 150.)
                To = Stern + Long - 4.;
            Finish Wood = Wale || Top ? Tint(Dye::Night, Key, .08) : Tint(Blend(Dye::Cedar, Dye::Oak, .5 * Chance(Key + 5.)), Key, .15);
            Board(M, At, From + .35, To - .35, {4.4, .06, 1.4, FMath::Max(4, int((To - From) / 17.)), 7}, Wood, Key);
            for (double End : {From + 7., To - 7.})
                for (double T : {.26, .72})
                    Stud(M, At(End, T, 4.3), Away(Along(End), A, Hand), 1.5, Dye::Bronze);
            From = To;
        }
        // Clenched nails hold each plank to the one below.
        for (double X = Stern + 30.; X < Stern + Long - 26.; X += 41.)
            Stud(M, At(X, .1, 4.2), Away(Along(X), A, Hand), 1.25, Dye::Brass);
        // The yarn that it was woven from still shows in the seam.
        const Finish Yarn = Blend(Dye::Gold, Finish(Dye::Yarn[Course % 7], .5, .35, .22), .55);
        Rope(M, 190, 1.5, 110., Yarn, [&](double T) { return Hull(FMath::Lerp(.006, .994, T), A - .0035, Hand, 5.4 + (Wale || Top ? 3. : 0.)); });
        if (Wale || Top)
            for (double T : {.13, .87})
                Wire(M, 150, 6, 1.7, Dye::Gold, [&](double S) { return At(Stern + Long * FMath::Lerp(.006, .994, S), T, 4.6); });
    }
}
// One stone of light for each of the 28 patterns, along the edge of the hull.
void Patterns(Mesh &M)
{
    for (int Hand : {-1, 1})
        for (int I = 0; I < 14; ++I)
        {
            const double U = .115 + .0585 * I, W = Low(13) + .035;
            const V N = Away(U, W, Hand), T = (Hull(U + .003, W, Hand) - Hull(U - .003, W, Hand)).GetSafeNormal(), S = (N ^ T).GetSafeNormal();
            const V P = Hull(U, W, Hand, 9.6);
            Jewel(M, P, T * 15., S * 10., N * 4., Dye::Gold, Finish(Dye::Yarn[(I + (Hand > 0 ? 0 : 3)) % 7], .3, 0., .95));
            for (int E : {-1, 1})
            {
                Feather(M, P + T * (E * 14.) - N * 1., P + T * (E * 30.) + S * 5., P + T * (E * 52.) - S * 3., N, 4.4, Dye::Gold, Dye::Gold, 0.);
                Feather(M, P + T * (E * 14.) - N * 1., P + T * (E * 28.) - S * 6., P + T * (E * 43.) - S * 1., N, 3.4, Dye::Brass, Dye::Gold, 0.);
            }
        }
}

// ---------------------------------------------------------------- the keel ---

// The way of the roots, from the stern up into the bow.
V RootWay(int I, int Hand, double T)
{
    const double U = FMath::Lerp(.045, .985 - .03 * I, T), Phase = U * 17. + I * 1.9 + (Hand > 0 ? .8 : 0.);
    const double W = .035 + .047 * I + .034 * sin(Phase) + .3 * FMath::Pow(U, 5.) + .02 * sin(U * 41. + I);
    return Hull(U, FMath::Clamp(W, .006, .9), Hand, 22. + 12. * cos(Phase * 1.3) + 2. * I);
}
void Roots(Mesh &M)
{
    // A beam of old wood first, from the stern to the stem.
    auto Spine = [](double T) {
        const double U = FMath::Lerp(.02, 1., T);
        return V(Stern + Long * U, 0., Foot(U) - 14.);
    };
    Hearth::Beam(M, Spine, 70, East, 17., 22., Dye::Oak, 3.);
    for (int Hand : {-1, 1})
        Wire(M, 80, 6, 2., Dye::Brass, [&](double T) { return Spine(T) + V(0., Hand * 17., -8.); });
    // The stem goes on upward and carries the figurehead.
    Hearth::Beam(M, [](double T) { return FMath::Lerp(V(Stern + Long * .985, 0., Foot(.985) - 6.), V(1492., 0., 566.), T) + V(26. * sin(Pi * T * .9), 0., 0.); }, 12, East, 16., 24.,
                 Dye::Oak, 5.);
    for (int Hand : {-1, 1})
        for (int I = 0; I < 6; ++I)
        {
            const double Fat = I == 0 ? 27. : 24. - 2.6 * I;
            auto Girth = [&](double T, double A) {
                const double Knot = .16 * FMath::Pow(FMath::Max(0., sin(T * 31. + I * 2.3)), 6.);
                // It runs out into a point at the bow.
                return Fat * (1.08 - .55 * T) * FMath::Sqrt(1. - .985 * FMath::SmoothStep(.8, 1., T)) * (1. + Knot + .09 * cos(3. * A + T * 26. + I) + .05 * cos(7. * A - T * 40.));
            };
            Sweep(M, 150, 14, [&](double T) { return RootWay(I, Hand, T); }, Girth, [&](double T, double A) {
                const double Groove = .5 + .5 * cos(7. * A - T * 40.);
                return Blend(Dye::Root, Dye::Cedar, .28 + .2 * sin(T * 23. + I * 2.)).Shade(.66 + .4 * Groove + .1 * sin(T * 90. + A * 3.));
            });
            // Finer roots leave it and hold on to the planks.
            for (int K = 0; K < 7; ++K)
            {
                const double T = .06 + .13 * K + .03 * Vary(I * 7. + K, 1.), U = FMath::Lerp(.045, .985, T);
                const V A = RootWay(I, Hand, T), Q = RootWay(I, Hand, T + .035);
                const double W = FMath::Clamp((Q.Z - Foot(U)) / (Edge(U) - Foot(U)) + .05 + .06 * Chance(K + I * 3.), .02, .5);
                const V C = Hull(FMath::Min(.985, U + .065), W, Hand, 4.);
                Sweep(M, 12, 7, [&](double F) { return A * ((1. - F) * (1. - F)) + (Q + Up * 9.) * (2. * F * (1. - F)) + C * (F * F); },
                      [&](double F, double S) { return Fat * .36 * (1.05 - F) * (1. + .1 * cos(3. * S)); }, [&](double F, double) { return Dye::Root.Shade(.8 + .3 * F); });
            }
        }
}
// The conduit that the light runs through: a pipe on the ribs from the helm to
// the stern, on both sides.
constexpr double PipeW = .455;
// Ahead of this rib the pipes climb to the helm.
constexpr double PipeTurn = .67;
V Pipe(double T, int Strand, int Hand, double Out = 0.)
{
    const double Down = FMath::SmoothStep(0., .2, T), U = FMath::Lerp(.763, .075, FMath::Clamp((T - .07) / .93, 0., 1.));
    const double Twist = T * 34. + Strand * Tau / 3.;
    return Hull(U, FMath::Lerp(1.02, PipeW, Down) + .012 * sin(Twist) * Down, Hand, 33. + 3.6 * cos(Twist) + Out);
}
void Frames(Mesh &M)
{
    for (int Hand : {-1, 1})
    {
        for (int I = 0; I < Ribs; ++I)
        {
            const double U = RibAt(I), Key = I * 2.7 + Hand;
            auto Path = [&](double Out) { return [=](double T) { return Hull(U, FMath::Lerp(.015, 1., T), Hand, Out); }; };
            Hearth::Beam(M, Path(16.), 22, Bow, 9., 12., Tint(Dye::Oak, Key, .1), Key);
            Hearth::Beam(M, Path(28.6), 22, Bow, 2.4, 1.3, Dye::Gold, Key, false);
            for (double W : {.07, .2, .34, .53, .725, .915})
            {
                Hearth::Beam(M, [&](double T) { return Hull(U, W + .02 * (T - .5), Hand, 16.5); }, 2, Bow, 10.6, 13.6, Dye::Brass, Key + W);
                for (int E : {-1, 1})
                    Stud(M, Hull(U, W, Hand, 30.) + Bow * (E * 6.4), Away(U, W, Hand), 1.9, Dye::Gold);
            }
            // The pipe lies in a clamp on each rib that it crosses.
            if (U < PipeTurn && U > .08)
            {
                const V P = Hull(U, PipeW, Hand, 30.), N = Away(U, PipeW, Hand);
                const V S = (N ^ Bow).GetSafeNormal();
                for (int E : {-1, 1})
                    Hearth::Beam(M, [&](double T) { const double A = Pi * T; return P + Bow * (E * 6.) + S * (12. * cos(A)) + N * (12. * sin(A) - 2.); }, 8, Bow, 2.4, 1.8, Dye::Bronze, Key);
                Jewel(M, P + N * 13., Bow * 9., S * 12., N * 4., Dye::Gold, Dye::Iron);
            }
        }
        for (int K = 0; K < 3; ++K)
            Sweep(M, 220, 8, [&](double T) { return Pipe(T, K, Hand); }, [](double, double) { return 2.5; },
                  [&](double T, double A) { return (K == 1 ? Dye::Brass : Dye::Bronze).Shade(1. + .1 * cos(A + T * 9.)); });
    }
}

// ------------------------------------------------------------- the ballast ---

struct Seat
{
    V Mid, Out, Run, Rise;
    double U = 0.;
    int Hand = 1, Row = 0, Index = 0;
};
// A stone of the Haven between two ribs. Its face is dressed by hand and its
// edges are worn round.
Seat Stone(Mesh &M, int Index, int Row, int Hand)
{
    const double A = RibAt(Index) + 13. / Long, B = RibAt(Index + 1) - 13. / Long, C = Row ? .738 : .56, D = Row ? .888 : .71;
    const double Key = Index * 5.3 + Row * 2.1 + Hand * 7.;
    Seat S;
    S.U = .5 * (A + B);
    S.Hand = Hand;
    S.Row = Row;
    S.Index = Index;
    const double W = .5 * (C + D);
    S.Mid = Hull(S.U, W, Hand, 12.);
    S.Out = Away(S.U, W, Hand);
    S.Run = (Hull(B, W, Hand) - Hull(A, W, Hand)).GetSafeNormal();
    S.Rise = (S.Run ^ S.Out).GetSafeNormal();
    if (S.Rise.Z < 0.)
        S.Rise = -S.Rise;
    const double Wide = (B - A) * Long, Tall = (Hull(S.U, D, Hand) - Hull(S.U, C, Hand)).Size();
    auto At = [&](double X, double Y) {
        // From the back over the round edge and across the face.
        const double Rim = .075;
        auto Fold = [&](double T, double &Inside) {
            const double E = FMath::Min(T, 1. - T);
            Inside = FMath::Min(1., E / Rim);
            return E < Rim ? (T < .5 ? 0. : 1.) : (T - Rim) / (1. - 2. * Rim);
        };
        double IX, IY;
        const double SX = Fold(X, IX), SY = Fold(Y, IY), In = FMath::Min(IX, IY);
        const double EX = FMath::Min(SX, 1. - SX) * Wide, EY = FMath::Min(SY, 1. - SY) * Tall, E = FMath::Min(EX, EY);
        const double Round = 5. * (1. - FMath::SmoothStep(0., 6.5, E)), Margin = 1.3 * FMath::SmoothStep(8., 10.5, E);
        const double Chip = 2.2 * FMath::Max(0., Mottle(V(SX * Wide, SY * Tall, Key * 20.) * .55)) * (1. - FMath::SmoothStep(0., 12., E));
        const double Tool = .5 * Mottle(V(SX * Wide, SY * Tall, Key * 31.) * .9) * FMath::SmoothStep(9., 13., E);
        const double Pull = .55 * (Round + Chip) * (EX < EY ? 1. : 0.), Drop = .55 * (Round + Chip) * (EX < EY ? 0. : 1.);
        const double PX = SX + (SX < .5 ? Pull : -Pull) / Wide * (E < 9. ? 1. - E / 9. : 0.), PY = SY + (SY < .5 ? Drop : -Drop) / Tall * (E < 9. ? 1. - E / 9. : 0.);
        const double Face = 25. + Margin + Tool - Round * .8 - Chip;
        return Hull(FMath::Lerp(A, B, PX), FMath::Lerp(C, D, PY), Hand, FMath::Lerp(1., Face, In)) - S.Mid;
    };
    const Finish Rock = Tint(Blend(Dye::Stone, Dye::Slate, Chance(Key)), Key, .12);
    Sheet(M, 30, 22, S.Out, At, [&](double X, double Y, const V &P) {
        const double E = FMath::Min(FMath::Min(X, 1. - X) * Wide, FMath::Min(Y, 1. - Y) * Tall);
        const double Lichen = FMath::SmoothStep(.45, .95, Mottle((P + S.Mid) * .13));
        return Blend(Rock, Finish(0x8f9466, .95), .3 * Lichen).Shade((.9 + .13 * Mottle(P * .5) + .06 * Mottle(P * 1.6)) * (.45 + .6 * FMath::SmoothStep(2., 11., E)));
    });
    // The mark of the mason, or of the house, with gold laid into it.
    if ((Index + Row) % 2 == 0)
        Etch(M, Index * 3 + Row * 5 + (Hand > 0 ? 1 : 0), S.Out * 15.2, S.Run * (17. * Hand), S.Rise * 17., 1.05, Dye::Gold);
    else
        Jewel(M, S.Out * 14.4, S.Run * 12., S.Rise * 14., S.Out * 4., Dye::Brass, Finish(0x5d7fa8, .3, .1, .16));
    for (int E : {-1, 1})
        for (int F : {-1, 1})
            Stud(M, S.Run * (E * (.5 * Wide - 12.)) + S.Rise * (F * (.5 * Tall - 11.)) + S.Out * 14., S.Out, 2.6, Dye::Bronze);
    return S;
}

// ---------------------------------------------------------------- the deck ---

// Boards along the ship between two places, clipped by the hull.
template <typename High, typename Free> void Planking(Mesh &M, double From, double To, double Inside, High Z, Free Skip, double Seed)
{
    constexpr double Wide = 19.;
    for (int J = -21; J <= 21; ++J)
    {
        const double Y = J * Wide;
        double A = To, B = From;
        for (double X = From; X <= To; X += 6.)
            if (Half(Along(X), 1.) - Inside > FMath::Abs(Y) + Wide * .5 && !Skip(X, Y))
            {
                A = FMath::Min(A, X);
                B = FMath::Max(B, X);
            }
        if (B - A < 24.)
            continue;
        auto At = [&](double X, double T, double D) { return V(X, Y + (T - .5) * (Wide - .7), Z(X) + D - 3.); };
        double Start = A;
        for (int I = 0; Start < B - 1.; ++I)
        {
            const double Key = Seed + J * 5.9 + I * 2.3;
            double End = Start + (I ? 330. : 90. + 260. * FMath::Frac(J * .382 + 10.)) * (.9 + .2 * Chance(Key));
            if (End > B - 60.)
                End = B;
            Board(M, At, Start + .25, End - .25, {3., .05, 1., FMath::Max(3, int((End - Start) / 40.)), 5}, Tint(Dye::Plankwood, Key, .13), Key);
            for (double N : {Start + 5., End - 5.})
                for (double T : {.22, .78})
                    Stud(M, At(N, T, 2.8), Up, .95, Dye::Iron);
            Start = End;
        }
    }
    Sheet(M, 24, 6, Up, [&](double U, double W) { const double X = FMath::Lerp(From, To, U); return V(X, (W * 2. - 1.) * (Half(Along(X), 1.) - 9.), Z(X) - 3.4); },
          [](double, double, const V &) { return Dye::Pitch; });
}
bool UnderHall(double X, double Y)
{
    return X < -210. && FMath::Abs(Y) < 156.;
}
void Decks(Mesh &M)
{
    Planking(M, -1080., Bulkhead - 4., 21., [](double X) { return Walk(X); }, UnderHall, 3.);
    Planking(M, Bulkhead + 6., 1478., 19., [](double X) { return Edge(Along(X)); }, [](double, double) { return false; }, 71.);
    for (int Hand : {-1, 1})
    {
        // A heavy board where the deck meets the side, then the side itself.
        auto Water = [&](double X, double T, double D) {
            const double U = Along(X), Z = Walk(X);
            const double W = FMath::Clamp((Z - Foot(U)) / (Edge(U) - Foot(U)), 0., 1.);
            return V(X, Hand * (Half(U, W) - 3. - 20. * T), Z + D - 1.);
        };
        // A flat board below the ends of the planks closes the steps between them.
        Board(M, [&](double X, double T, double D) { const V P = Water(X, 1., 0.); return V(X, P.Y - Hand * 55. * T, Walk(X) - 4.6 + D); }, -1080., Bulkhead - 6., {3., .02, 1., 90, 3}, Dye::Plankwood.Shade(.78), 2.3 + Hand);
        for (int I = 0; I < 6; ++I)
            Board(M, Water, -1080. + 353. * I, -1080. + 353. * (I + 1) - .6, {6., .08, 1.5, 18, 5}, Tint(Dye::Oak, I * 3. + Hand, .1), I * 3. + Hand);
        for (int J = 0; J < 4; ++J)
            Board(M,
                  [&](double X, double T, double D) {
                      const double U = Along(X), Z = FMath::Lerp(Walk(X) + 3., Edge(U) - 1., (J + T) / 4.);
                      return V(X, Hand * (Half(U, (Z - Foot(U)) / (Edge(U) - Foot(U))) - 7. - D), Z);
                  },
                  430., Bulkhead, {3., .06, 1.5, 24, 5}, Tint(Dye::Cedar, J * 7. + Hand, .12), J * 7. + Hand);
        for (int I = 0; I < 7; ++I)
        {
            const double X = 560. + 76. * I, U = Along(X);
            if (Edge(U) - Walk(X) > 12.)
                Hearth::Timber(M, V(X, Hand * (Half(U, .93) - 14.), Walk(X)), V(X, Hand * (Half(U, 1.) - 12.), Edge(U)), Bow, 5.5, 5., Dye::Oak, I * 2.);
        }
        // The gunwale lies on top of the planks and the ribs.
        auto Cap = [&](double X, double T, double D) {
            const double U = Along(X);
            return V(X, Hand * (Half(U, 1.) + 33. - 50. * T), Edge(U) + D);
        };
        for (int I = 0; I < 8; ++I)
            Board(M, Cap, Stern + 60. + 347. * I, Stern + 60. + 347. * (I + 1) - .8, {8., .07, 1.5, 20, 6}, Tint(Dye::Oak, I * 5.1 + Hand, .08), I * 5.1 + Hand);
        for (double T : {-.01, 1.01})
            Wire(M, 150, 7, 2.6, Dye::Gold, [&](double S) { return Cap(Stern + Long * FMath::Lerp(.025, .985, S), T, 3.4); });
    }
}
void Rails(Mesh &M)
{
    for (int Hand : {-1, 1})
    {
        auto Line = [&](double U) { return V(Stern + Long * U, Hand * (Half(U, 1.) + 8.), RailTop(U)); };
        Sweep(M, 170, 12, [&](double T) { return Line(FMath::Lerp(.07, .975, T)) - Up * 5.; },
              [](double, double A) { return 6.4 * (1. + .12 * cos(2. * A + Pi)); }, [&](double T, double A) { return Dye::Cedar.Shade(1.02 + .1 * cos(A) + .08 * sin(T * 60. + 3. * A)); });
        Wire(M, 150, 6, 1.2, Dye::Gold, [&](double T) { return Line(FMath::Lerp(.07, .975, T)) + V(0., Hand * 6.2, -5.); });
        for (int I = 0; I < 38; ++I)
        {
            const double U = .078 + .0238 * I;
            const V Top = Line(U) - Up * 9.;
            const V Base(Top.X, Top.Y, Edge(U) + 7.);
            const double H = Top.Z - Base.Z;
            if (H < 12.)
                continue;
            const Finish Wood = Tint(Dye::Cedar, I * 1.7 + Hand, .1);
            Turned(M, Base, Up, {{5.4, 0., Dye::Brass}, {5.4, 3., Dye::Brass}, {3.4, 4.5, Dye::Brass}, {3., .12 * H, Wood}, {4.8, .3 * H, Wood.Shade(1.1)}, {3., .5 * H, Wood}, {2.5, .56 * H, Dye::Gold}, {3.6, .62 * H, Wood},
                                 {4.3, .75 * H, Wood.Shade(1.1)}, {2.7, .92 * H, Wood}, {4., H, Dye::Brass}}, 10);
        }
        // A rope swings from post to post below the rail.
        for (int I = 0; I < 9; ++I)
        {
            const double A = .078 + .0952 * I, B = A + .0952;
            if (B > .8)
                break;
            Rope(M, 26, 1.5, 22., Dye::Hemp, [&](double T) {
                const double U = FMath::Lerp(A, B, T);
                return V(Stern + Long * U, Hand * (Half(U, 1.) + 13.), RailTop(U) - 22. - 24. * 4. * T * (1. - T));
            });
        }
    }
}

// A ship's lamp on its own foot. Size is the radius of the glass.
void ShipLamp(Mesh &M, V P, double Size)
{
    const Finish Glass(0xffb24a, .5, 0., 1.5);
    Turned(M, P, Up, {{1.1 * Size, 0., Dye::Brass}, {1.15 * Size, .16 * Size, Dye::Gold}, {.8 * Size, .3 * Size, Dye::Brass}, {.72 * Size, .4 * Size, Glass.Shade(.6)}, {.92 * Size, 1. * Size, Glass.Shade(1.2)}, {.9 * Size, 1.4 * Size, Glass},
                      {.7 * Size, 2. * Size, Glass.Shade(.6)}, {1.1 * Size, 2. * Size, Dye::Gold}, {1.12 * Size, 2.14 * Size, Dye::Brass}, {.62 * Size, 2.6 * Size, Dye::Brass}, {.24 * Size, 2.9 * Size, Dye::Gold}, {.3 * Size, 3.15 * Size, Dye::Gold}, {0., 3.4 * Size, Dye::Gold}}, 16);
    for (int I = 0; I < 8; ++I)
    {
        const V Ray(cos(I * Tau / 8.), sin(I * Tau / 8.), 0.);
        Wire(M, 7, 5, .06 * Size, Dye::Brass, [&](double T) { return P + Up * (Size * (.3 + 1.75 * T)) + Ray * (Size * (.82 + .22 * sin(Pi * T))); });
    }
    Wire(M, 20, 5, .05 * Size, Dye::Brass, [&](double T) { return P + V(cos(Tau * T), sin(Tau * T), 0.) * (Size * 1.03) + Up * (1.2 * Size); });
}

// ---------------------------------------------------------------- the helm ---

// The lever stands dead ahead of the hero, with a bar for both hands.
const V Axle(853. + 52., 0., StepTop + 82.);
constexpr double Reach = 63.;
double Rake(double Lever)
{
    return FMath::Lerp(-.42, .4, Lever);
}
void Helm(Mesh &M)
{
    // A low step with cut corners.
    const double A = StepBack, B = StepFront, W = 118., C = 34.;
    const V Corners[] = {{A, -W + C, 0.}, {A + C, -W, 0.}, {B, -W, 0.}, {B, W, 0.}, {A + C, W, 0.}, {A, W - C, 0.}};
    for (int I = 0; I < 6; ++I)
    {
        const V P = Corners[I], Q = Corners[(I + 1) % 6], Out = ((P + Q) * .5 - V(.5 * (A + B), 0., 0.)).GetSafeNormal();
        auto Drop = [&](V R, double Z) { return V(R.X, R.Y, Z); };
        M.Quad(Drop(P, StepTop - 1.), Drop(Q, StepTop - 1.), Drop(Q, Walk(Q.X) - 6.), Drop(P, Walk(P.X) - 6.), Dye::Night, Out);
        Wire(M, 2, 8, 2., Dye::Gold, [&](double T) { return Drop(FMath::Lerp(P, Q, T), StepTop - 1.2); });
        Wire(M, 2, 6, 1.4, Dye::Brass, [&](double T) { return Drop(FMath::Lerp(P, Q, T), FMath::Lerp(Walk(P.X), Walk(Q.X), T) + 1.); });
    }
    constexpr int Rows = 12;
    for (int J = 0; J < Rows; ++J)
    {
        const double Y0 = FMath::Lerp(-W, W, double(J) / Rows), Y1 = FMath::Lerp(-W, W, (J + 1.) / Rows), Far = FMath::Max(FMath::Abs(Y0), FMath::Abs(Y1));
        const double Start = A + FMath::Max(0., Far - (W - C)) + 1.5;
        Board(M, [&](double X, double T, double D) { return V(X, FMath::Lerp(Y0 + .3, Y1 - .3, T), StepTop - 2.6 + D); }, Start, B - 1.5, {2.6, .05, 1., 6, 6}, Tint(Dye::Cedar, J * 3.3, .1), J * 3.3);
    }
    // Two rings of brass in the boards where the hero stands.
    for (double R : {58., 63.})
        Wire(M, 60, 5, .9, Dye::Gold, [&](double T) { return V(853. + R * cos(Tau * T), R * sin(Tau * T), StepTop); });
    // The pedestal.
    const V F(Axle.X, 0., StepTop);
    Turned(M, F, Up, {{31., 0., Dye::Night}, {31., 5., Dye::Gold}, {29., 7., Dye::Night}, {26., 12., Dye::Brass}, {21., 15., Dye::Night}, {15.5, 26., Dye::Night.Shade(1.1)}, {13.5, 42., Dye::Night.Shade(1.2)}, {15., 54., Dye::Night},
                      {18., 58., Dye::Gold}, {18., 62., Dye::Brass}, {14., 64., Dye::Night}}, 28);
    for (int I = 0; I < 8; ++I)
    {
        const V Ray(cos((I + .5) * Tau / 8.), sin((I + .5) * Tau / 8.), 0.);
        Feather(M, F + Ray * 27. + Up * 8., F + Ray * 17. + Up * 24., F + Ray * 16.5 + Up * 56., Ray, 3.6, Dye::Brass, Dye::Gold, 0.);
    }
    // The drum on the axle, with a scale that the bar passes.
    for (int E : {-1, 1})
    {
        Turned(M, Axle, East * E, {{20., 0., Dye::Steel}, {20., 11., Dye::Steel}, {21.5, 11.5, Dye::Gold}, {21.5, 14., Dye::Gold}, {19., 14.6, Dye::Night}, {13., 15., Dye::Night.Shade(1.2)}, {12., 16.6, Dye::Brass}, {8., 17.2, Dye::Gold}, {0., 17.6, Dye::Brass}}, 44);
        for (int I = 0; I < 24; ++I)
        {
            const double T = I * Tau / 24.;
            const V Ray(cos(T), 0., sin(T));
            Hearth::Timber(M, Axle + East * (E * 15.) + Ray * 14.6, Axle + East * (E * 15.) + Ray * (I % 3 ? 16.6 : 18.2), East, .35, .3, I % 3 ? Dye::Brass : Dye::Gold);
        }
        Jewel(M, Axle + East * (E * 17.), Bow * 6., Up * 6., East * (E * 3.), Dye::Gold, Dye::Night);
    }
    // Two fine rails run over the drum, with even marks between them.
    for (int E : {-1, 1})
        Wire(M, 60, 5, .55, Dye::Gold, [&](double T) { return Axle + V(20.2 * cos(Tau * T), E * 4.4, 20.2 * sin(Tau * T)); });
    for (int I = 0; I < 40; ++I)
    {
        const double T = I * Tau / 40.;
        const V Ray(cos(T), 0., sin(T));
        Hearth::Timber(M, Axle + Ray * 19.9 - East * 3.6, Axle + Ray * 19.9 + East * 3.6, Ray, I % 5 ? .35 : .8, .5, I % 5 ? Dye::Brass : Dye::Gold);
    }
    // Two pipes leave the pedestal and go down through the deck.
    for (int E : {-1, 1})
        Wire(M, 24, 9, 3.2, Dye::Bronze, [&](double T) { const double S = FMath::SmoothStep(0., 1., T); return F + V(20. + 34. * T, E * (6. + 22. * S), 44. * (1. - T) * (1. - T) - 2.); });
}
// Around the axle, upright.
void Handle(Mesh &M)
{
    for (int E : {-1, 1})
    {
        const V Hub = East * (E * 21.5);
        Turned(M, Hub - East * (E * 3.), East * E, {{10., 0., Dye::Brass}, {10.4, 3., Dye::Gold}, {10., 6., Dye::Brass}, {5.4, 7., Dye::Night}, {5., 9., Dye::Gold}, {0., 9.4, Dye::Gold}}, 30);
        Sweep(M, 16, 12, [&](double T) { return Hub + V(0., E * 6. * sin(Pi * T * .5), 6. + (Reach - 9.) * T); }, [](double T, double A) { return (4.2 - 1.3 * T + .8 * T * T) * (1. + .16 * cos(2. * A)); },
              [](double T, double A) { return Dye::Brass.Shade(1. + .1 * cos(A)); });
        Wire(M, 16, 5, .8, Dye::Gold, [&](double T) { return Hub + V(0., E * (4.2 + 6. * sin(Pi * T * .5)), 8. + (Reach - 13.) * T); });
        Turned(M, V(0., E * 24., Reach), East * E, {{0., -1., Dye::Gold}, {4.4, -.6, Dye::Gold}, {5.2, .8, Dye::Gold}, {5.2, 6., Dye::Brass}, {4., 7., Dye::Night}, {5.6, 8., Dye::Gold}, {5.6, 10.6, Dye::Gold}, {5., 12.2, Dye::Gold}, {3.7, 13.5, Dye::Gold}, {1.9, 14.2, Dye::Gold}, {0., 14.4, Dye::Gold}}, 32);
    }
    // The bar itself: round, level, 2.4 cm thick from its middle, wound with
    // leather where the hands close around it.
    Wire(M, 6, 20, 2.3, Dye::Oak, [&](double T) { return V(0., FMath::Lerp(-25., 25., T), Reach); });
    for (int E : {-1, 1})
    {
        Sweep(M, 72, 20, [&](double T) { return V(0., E * FMath::Lerp(10., 23.4, T), Reach); }, [](double T, double A) { return 2.4 + .1 * cos(A - T * Tau * 12.); },
              [](double T, double A) { return Dye::Leather.Shade(1. + .22 * cos(A - T * Tau * 12.)); });
        Turned(M, V(0., E * 8.6, Reach), East * E, {{2.4, -.7, Dye::Gold}, {3., -.3, Dye::Gold}, {3., .7, Dye::Gold}, {2.4, 1.2, Dye::Gold}}, 22);
    }
    Jewel(M, V(-2.6, 0., Reach), East * 5.4, Up * 3.4, Bow * -1.6, Dye::Gold, Dye::Night);
}

// The wall below the foredeck, with a mark that faces the helm.
void Fore(Mesh &M)
{
    const double U = Along(Bulkhead), Z0 = Walk(Bulkhead), Z1 = Edge(U);
    const Side F(V(Bulkhead - 2., 0., 0.), -Bow);
    const double Wide = Half(U, .9) - 10.;
    constexpr int Total = 25;
    for (int I = 0; I < Total; ++I)
    {
        const double A = FMath::Lerp(-Wide, Wide, double(I) / Total), B = FMath::Lerp(-Wide, Wide, (I + 1.) / Total);
        Board(M, [&](double Z, double T, double D) { return F(FMath::Lerp(A + .3, B - .3, T), Z, D); }, Z0 - 2., Z1 - 2., {3., .06, 1., 5, 5}, Tint(I % 5 == 2 ? Dye::Night : Dye::Cedar, I * 2.9, .1), I * 2.9);
    }
    for (double Z : {Z0 + 5., Z1 - 6.})
        Hearth::Timber(M, F(-Wide, Z, 4.), F(Wide, Z, 4.), Up, 5.5, 3.5, Dye::Oak, Z);
    Wire(M, 2, 7, 1.7, Dye::Gold, [&](double T) { return F(FMath::Lerp(-Wide, Wide, T), Z1 - 6., 8.); });
    Wire(M, 2, 9, 4., Dye::Cedar, [&](double T) { return F(FMath::Lerp(-Wide - 14., Wide + 14., T), Z1 + 3., 2.); });
    // The three lobes that every work of this house carries, around a stone.
    const V C = F(0., .5 * (Z0 + Z1), 6.);
    Jewel(M, C, East * 15., Up * 21., -Bow * 7., Dye::Gold, Dye::Teal);
    for (int E : {-1, 1})
        for (int K = 0; K < 4; ++K)
            Feather(M, C + East * (E * 13.) + Up * (8. - 7. * K), C + East * (E * (42. + 4. * K)) + Up * (20. - 13. * K), C + East * (E * (86. - 11. * K)) + Up * (24. - 14. * K), -Bow, 6.6, K % 2 ? Dye::Sea : Dye::Gold, Dye::Gold);
    for (int E : {-1, 1})
        ShipLamp(M, V(Bulkhead + 12., E * (Wide - 34.), Z1 + 4.), 12.);
}

// ----------------------------------------------------------- the figurehead ---

// A great bird of gilded wood that looks ahead. Its wings lie along the bow.
void Figurehead(Mesh &M)
{
    const V Root(1476., 0., 540.);
    const V Way[] = {Root + V(-6., 0., -52.), Root + V(12., 0., 0.), Root + V(48., 0., 52.), Root + V(64., 0., 104.), Root + V(82., 0., 140.), Root + V(120., 0., 158.), Root + V(164., 0., 152.), Root + V(196., 0., 137.), Root + V(205., 0., 112.)};
    const double Tall[] = {38., 42., 37., 30., 31., 31., 19., 9., .8}, Wide[] = {27., 31., 28., 24., 27., 25., 12., 5.5, .8};
    auto Pick = [](const double *List, double T) {
        const double S = FMath::Clamp(T, 0., .99999) * 8.;
        const int I = int(S);
        auto Q = [&](int K) { return List[FMath::Clamp(K, 0, 8)]; };
        return FMath::CubicInterp(Q(I), (Q(I + 1) - Q(I - 1)) * .45, Q(I + 1), (Q(I + 2) - Q(I)) * .45, S - I);
    };
    auto Spine = [&](double T) {
        const double S = FMath::Clamp(T, 0., .99999) * 8.;
        const int I = int(S);
        auto Q = [&](int K) { return Way[FMath::Clamp(K, 0, 8)]; };
        return FMath::CubicInterp(Q(I), (Q(I + 1) - Q(I - 1)) * .45, Q(I + 1), (Q(I + 2) - Q(I)) * .45, S - I);
    };
    // Over is in the plane of the neck, so the angle starts at its back.
    auto Skin = [&](double T, double A, double Lift) {
        const V Run = (Spine(FMath::Min(1., T + .01)) - Spine(FMath::Max(0., T - .01))).GetSafeNormal(1.e-20), Over = East ^ Run, Out = Over * -1.;
        const double C = cos(A), S = sin(A), Beak = FMath::SmoothStep(.7, .76, T);
        const double Brow = 4. * exp(-FMath::Square((T - .62) / .05)) * exp(-FMath::Square((FMath::Abs(A) - .95) / .3));
        const double Jaw = -.5 * Beak * FMath::Max(0., -C);
        return Spine(T) + Out * (C * (Pick(Tall, T) * (1. + .3 * Jaw) + Lift + Brow)) + East * (S * (Pick(Wide, T) + Lift + Brow));
    };
    Sheet(M, 40, 90, Skin(.5, 0., 1.) - Skin(.5, 0., 0.), [&](double U, double T) { return Skin(T, (U * 2. - 1.) * Pi, 0.); }, [&](double U, double T, const V &) {
        const double A = FMath::Abs(U * 2. - 1.) * Pi;
        if (T > .74)
            return Dye::Gold.Shade(1.05 + .1 * sin(T * 70.) - .5 * exp(-FMath::Square((A - 1.9) / .06)));
        return Blend(Dye::Brass, Dye::Gold, FMath::SmoothStep(.5, .68, T)).Shade(.72 + .3 * FMath::SmoothStep(.1, .7, T));
    });
    // Rows of small feathers down the neck, smaller toward the head.
    for (int J = 0; J < 13; ++J)
    {
        const double T = .06 + .04 * J;
        const int Total = 13;
        for (int I = 0; I < Total; ++I)
        {
            const double A = (I + (J % 2 ? .5 : 0.)) * Tau / Total - Pi;
            const V P = Skin(T + .012, A, 1.4), Q = Skin(T - .02, A, 5.4), R = Skin(T - .062, A, 5.);
            const V N = (Skin(T, A, 6.) - Skin(T, A, 0.)).GetSafeNormal();
            const double Key = J * 3.1 + I * 1.7;
            Feather(M, P, Q, R, N, 8.6 - .28 * J, Tint(J < 5 && (I + J) % 3 == 0 ? Dye::Sea : Blend(Dye::Brass, Dye::Gold, .3 + .05 * J), Key, .14), Dye::Gold, .7, .26);
        }
    }
    for (int Hand : {-1, 1})
    {
        const V Eye = Skin(.655, Hand * 1.18, 0.);
        const V N = (Skin(.655, Hand * 1.18, 6.) - Skin(.655, Hand * 1.18, 0.)).GetSafeNormal();
        M.Oval(Eye + N * .5, V(6.4, 5., 5.6), Dye::Iron);
        M.Oval(Eye + N * 2.6, V(4., 3.4, 3.9), Dye::Teal.Shade(1.3));
        // A brow like a blade over the eye, and long feathers behind it.
        Feather(M, Eye + V(26., -Hand * 3., 5.), Eye + V(2., Hand * 5., 14.), Eye + V(-52., Hand * 6., 22.), (N + Up * .5).GetSafeNormal(), 6.4, Dye::Gold, Dye::Gold, 0.);
        for (int K = 0; K < 6; ++K)
        {
            const V A = Skin(.6 - .024 * K, Hand * (.32 + .13 * K), 1.);
            const double Size = 1. - .07 * K;
            Feather(M, A, A + V(-34., Hand * (7. + 4. * K), 26. - 7. * K) * Size, A + V(-96., Hand * (15. + 7. * K), 34. - 15. * K) * Size, (V(0., Hand, .3) + Up * .2).GetSafeNormal(), 9. * Size, K % 2 ? Dye::Sea : Dye::Gold, Dye::Gold);
        }
        // The wings: short feathers over long ones, swept back along the bow.
        for (int Row = 1; Row >= 0; --Row)
            for (int K = 0; K < 8; ++K)
            {
                const double W0 = .93 - .052 * K, W1 = .9 - .1 * K, L = (Row ? .16 : .1) - .006 * K, Lift = Row ? 15. : 24.;
                const V A = Hull(.988 - .004 * K, W0, Hand, Lift - 4.), C = Hull(.985 - L, FMath::Max(.08, W1 + (Row ? 0. : .05)), Hand, Lift - 3.), B = Hull(.986 - .5 * L, .5 * (W0 + W1) + .06, Hand, Lift + 7.);
                Feather(M, A, B, C, Away(.92, .6, Hand), Row ? 17. : 13.5, K % 2 ? (Row ? Dye::Night : Dye::Sea) : (Row ? Dye::Brass : Dye::Gold), Dye::Gold);
            }
    }
    // A stone on its breast.
    const V P = Skin(.2, Pi, 3.);
    Jewel(M, P, East * 13., (Up * .8 + Bow * .55) * 18., (Bow * .8 - Up * .55) * 6., Dye::Gold, Dye::Teal);
}

// ---------------------------------------------------------------- the hall ---

constexpr double Kit = 7.5; // The Haven's kit is made for its map. At this size a door fits the hero.
const V HallFoot(-540., 0., 190.);
V KitPlace(V P)
{
    return HallFoot + P * Kit;
}
void Hall(Mesh &Out, Mesh &Living)
{
    Mesh M, Moving;
    Hearth::Cottage How;
    How.Deep = 44.;
    How.Wide = 21.;
    How.Wall = 36.;
    How.Rise = 25.;
    How.Plinth = 1.;
    How.Eave = 5.5;
    How.Porch = 6.;
    How.Sag = 3.;
    How.Roof = Hearth::Hue::Azure;
    How.Wash = Hearth::Hue::Timber;
    How.Trim = Hearth::Hue::Gold;
    How.Key = 11.;
    const Side F(V::ZeroVector, Bow);
    const Hearth::House Home = Hearth::Build(M, F, How);
    // Stones of the Haven carry it on the deck.
    for (const Side &Wall : {F.At(0., 0., 44.), F.Spin(90.).At(0., 0., 21.), F.Spin(-90.).At(0., 0., 21.)})
    {
        const double Half = FMath::Abs(Wall.Out.X) > .5 ? 22. : 45.;
        Hearth::Masonry(M, Wall.At(0., 0., .6), -Half, Half, -13., 0., 4.4, 8., 1.4, Hearth::Hue::Stone, 5. + Wall.Out.Y * 3.);
        Hearth::Timber(M, Wall(-Half - 1., -.2, 1.8), Wall(Half + 1., -.2, 1.8), Up, 1., 1.6, Hearth::Hue::Oak, 3.);
    }
    // Tall enough for anybody who sails with it.
    Hearth::Door(M, Home.Face.At(0., 2.6), 14., 27.2, Hearth::Hue::Timber, Hearth::Hue::Stone, Hearth::Hue::Gold, 3.);
    Hearth::Stairs(M, F.At(0., -12.6, 44.), 18., 6, 2.5, 3.7, Hearth::Hue::Stone, 9.);
    Hearth::Rose(M, Home.Face.At(0., 44.5), 6., Hearth::Hue::Gold, 5.);
    Hearth::Rose(M, Home.Back.At(0., 37.), 9., Hearth::Hue::Gold, 8.);
    Hearth::Pane Glass;
    Glass.Wide = 11.;
    Glass.Tall = 19.;
    Glass.Arch = true;
    Glass.Trim = Hearth::Hue::Gold;
    Glass.Stained = false;
    Glass.Across = 3;
    Glass.Up = 4;
    for (const Side *Wall : {&Home.Right, &Home.Left})
        for (int I = -1; I <= 1; ++I)
            Hearth::Window(M, Wall->At(I * 17.6, 9.5), Glass, 17. + I * 3. + Wall->Out.Y);
    for (int E : {-1, 1})
        Hearth::Lantern(Moving, Home.Face(E * 14.4, 26., 5.), 1.5, Finish(0xffb545, .7, 0., 1.35));
    Hearth::Finial(M, Home.Ridge(1.) + Up * 2.2, 2.6, Hearth::Hue::Gold);
    // A banner at the stern in the red of the hero's cloak.
    Hearth::Flag(Moving, Home.Ridge(-.93), 25., Finish(0xc02a2c, .84), 1.7, false);
    M.Reshape(KitPlace);
    Moving.Reshape(KitPlace);
    Out.Append(M);
    Living.Append(Moving);
    ShipLamp(Out, KitPlace(Home.Ridge(.1)) + Up * 12., 21.);
}

// --------------------------------------------------------------- the engine ---

const V Hub(-5.22 * Unit, 0., .35 * Unit);
V Ray(double A)
{
    return V(0., cos(A), sin(A));
}
// A ring of the engine that faces the stern, with bevels on both rims.
void Band(Mesh &M, double X, double In, double Out, double Deep, Finish Face, Finish Rim, int Sides = 96)
{
    Turned(M, Bow * X, -Bow, {{Out, -Deep * .5, Rim}, {Out, Deep * .5 - 1.4, Rim}, {Out - 1.4, Deep * .5, Rim}, {In + 1.4, Deep * .5, Face}, {In, Deep * .5 - 1.4, Rim}, {In, -Deep * .5, Rim}}, Sides);
}
void Casing(Mesh &M)
{
    Turned(M, Hub + Bow * 168., -Bow, {{40., -10., Dye::Oak}, {112., 14., Dye::Night}, {172., 58., Dye::Night.Shade(1.1)}, {218., 118., Dye::Night.Shade(1.2)}, {243., 188., Dye::Night.Shade(1.1)}, {249., 262., Dye::Night}, {258., 266., Dye::Gold}, {262., 280., Dye::Brass}, {258., 306., Dye::Brass},
                                       {252., 312., Dye::Gold}, {222., 312., Dye::Brass}, {216., 300., Dye::Iron}, {214., 190., Dye::Iron.Shade(.6)}, {150., 150., Dye::Pitch}, {0., 145., Dye::Pitch}}, 72);
    for (const auto &Hoop : {FVector2D(144., 96.), FVector2D(197., 40.), FVector2D(232., -20.)})
        Turned(M, Hub + Bow * Hoop.Y, -Bow, {{Hoop.X, 0., Dye::Bronze}, {Hoop.X + 9., 3., Dye::Gold}, {Hoop.X + 9., 15., Dye::Brass}, {Hoop.X + 4., 18., Dye::Bronze}}, 72);
    for (int I = 0; I < 14; ++I)
    {
        const double A = (I + .5) * Tau / 14.;
        const V D = Ray(A), T = Bow ^ D;
        // Staves like those of a barrel, and one golden spur over each.
        Sweep(M, 16, 9, [&](double S) { const double X = FMath::Lerp(140., -96., S); return Hub + Bow * X + D * (FMath::Lerp(124., 256., FMath::Pow(S, .6)) + 3.); }, [](double S, double B) { return (6. + 4. * sin(Pi * S)) * (1. + .1 * cos(2. * B)); },
              [&](double S, double) { return Dye::Bronze.Shade(1. + .15 * sin(S * 9.)); });
        for (int E : {-1, 1})
            Stud(M, Hub + Bow * -124. + Ray(A + E * .11) * 262., Ray(A + E * .11), 4.4, Dye::Gold);
    }
    // A collar of metal feathers lies close around the mouth.
    for (int Row = 0; Row < 2; ++Row)
        for (int I = 0; I < 28; ++I)
        {
            const V D = Ray((I + .5 * Row) * Tau / 28.);
            const double X = -90. + 6. * Row, Span = Row ? 78. : 132., Lift = Row ? 7. : 2.;
            Feather(M, Hub + Bow * X + D * (251. + Lift), Hub + Bow * (X + Span * .5) + D * (253. + Lift), Hub + Bow * (X + Span) + D * (Row ? 251. : 243.), D, 27., Row ? Dye::Gold : I % 2 ? Dye::Sea : Dye::Night, Dye::Gold, .7, .16);
        }
}
// The Forge, around its own axis at zero, with its mouth toward -X.
constexpr double Throat = 138.;
void Furnace(Mesh &M)
{
    Turned(M, Bow * 112., -Bow, {{0., -30., Dye::Steel}, {60., -24., Dye::Steel}, {104., 0., Dye::Steel.Shade(1.1)}, {150., 34., Dye::Iron}, {196., 74., Dye::Iron.Shade(1.2)}, {205., 92., Dye::Steel}, {205., 232., Dye::Steel.Shade(.9)}, {209., 236., Dye::Gold}, {209., 256., Dye::Brass}}, 72);
    // Grates in its side show the fire. The glow lies behind the bars.
    for (int I = 0; I < 14; ++I)
    {
        const double A = I * Tau / 14.;
        const V D = Ray(A), T = Bow ^ D;
        const V P = Bow * -40. + D * 206.;
        M.Quad(P - Bow * 34. - T * 22., P + Bow * 34. - T * 22., P + Bow * 34. + T * 22., P - Bow * 34. + T * 22., Dye::Ember, D);
        for (int K = -2; K <= 2; ++K)
            Hearth::Timber(M, P + Bow * (K * 13.) - T * 24. + D * 3., P + Bow * (K * 13.) + T * 24. + D * 3., Bow, 2.6, 3., Dye::Iron, I + K);
        for (int E : {-1, 1})
            Hearth::Timber(M, P + T * (E * 25.) - Bow * 40. + D * 3., P + T * (E * 25.) + Bow * 40. + D * 3., T, 4., 5., Dye::Brass, I + E);
        Stud(M, Bow * 30. + D * 207., D, 5., Dye::Gold);
        // Pipes bring the heat forward to the flange.
        Wire(M, 14, 8, 5., Dye::Bronze, [&](double S) { return Bow * FMath::Lerp(18., -150., S) + Ray(A + Tau / 28.) * (206. + 12. * sin(Pi * S)); });
    }
    // The flange that closes on the sleeve, and the seats of the two rings.
    Turned(M, Bow * -146., -Bow, {{212., 0., Dye::Night}, {262., 0., Dye::Night}, {266., 5., Dye::Gold}, {266., 21., Dye::Brass}, {262., 26., Dye::Gold}, {250., 28., Dye::Night}, {248., 34., Dye::Iron}, {146., 34., Dye::Iron}}, 84);
    Turned(M, Bow * -120., -Bow, {{Throat + 8., 60., Dye::Iron}, {Throat + 8., 100., Dye::Brass}, {Throat + 2., 104., Dye::Gold}, {Throat - 4., 100., Dye::Gold}, {Throat - 4., 40., Dye::Iron}, {Throat - 8., 0., Dye::Pitch}}, 84);
    for (int I = 0; I < 28; ++I)
        Stud(M, Bow * -174. + Ray((I + .5) * Tau / 28.) * 256., -Bow, 4.2, Dye::Gold);
}
// Outer is one ring and inner the other. They turn against each other.
void Wheel(Mesh &M, bool Outer)
{
    const double R = Outer ? 218. : 169., X = Outer ? -192. : -208.;
    Band(M, X, R - 21., R + 21., 13., Outer ? Dye::Steel.Shade(1.15) : Dye::Bronze.Shade(1.1), Outer ? Dye::Iron : Dye::Brass);
    for (int E : {-1, 1})
        Band(M, X - 5., R + E * 19. - 3., R + E * 19. + 3., 8., Dye::Gold, Dye::Brass);
    for (int I = 0; I < 14; ++I)
    {
        const double A = I * Tau / 14. + (Outer ? 0. : .2);
        const V D = Ray(A), T = Bow ^ D, P = Bow * (X - 2.) + D * R;
        Jewel(M, P, D * 17., T * 12.5, -Bow * 7., Dye::Gold, Finish(Dye::Yarn[(I + (Outer ? 0 : 3)) % 7], .3, 0., 1.1));
        // Between the stones run three strands, plaited like the yarn of the Loom.
        for (int K = 0; K < 3; ++K)
            Wire(M, 30, 6, 2.3, K == 1 ? Dye::Gold : K ? Dye::Bronze : Dye::Brass, [&](double S) {
                const double Turn = S * Tau * 1.5 + K * Tau / 3., Close = FMath::SmoothStep(0., .14, S) * FMath::SmoothStep(0., .14, 1. - S);
                return Bow * (X - 8.5 - 1.8 * sin(2. * Turn) * Close) + Ray(A + Tau / 14. * FMath::Lerp(.2, .8, S)) * (R + 6.5 * sin(Turn) * Close);
            });
    }
}
// One leaf of the iris, around its hinge at zero. The middle of the engine lies
// at -Pivot along +Y. Each leaf covers the edge of the next.
constexpr double Pivot = Throat + 6.;
void Leaf(Mesh &M)
{
    auto At = [](double T, double S, double Face) {
        const double R = Pivot * (1. - S), S2 = 2. * T - 1.;
        const double Half = (.3 * R + 7.) * FMath::Min(1., 3.6 * S + .42) * (1. - .75 * FMath::SmoothStep(.93, 1., S));
        return V(-S2 * 3.4 - 2.6 * (1. - S2 * S2) * Face - .9 * Face, -Pivot * S * 1.015, S2 * Half + 20. * sin(Pi * S));
    };
    for (double Face : {1., -1.})
        Sheet(M, 8, 26, -Bow * Face, [&](double T, double S) { return At(T, S, Face); }, [&](double T, double S, const V &) {
            const double Brush = .07 * sin(T * 60. + S * 9.) + .06 * sin(S * 140.);
            return Blend(Dye::Steel, Dye::Iron, .55 * S).Shade((T > .5 ? 1.16 : .82) + Brush);
        });
    for (double T : {0., 1.})
        Wire(M, 26, 5, T > .5 ? 1.3 : .9, T > .5 ? Dye::Gold : Dye::Brass, [&](double S) { return At(T, .02 + .97 * S, 0.); });
    Wire(M, 20, 4, .8, Dye::Gold, [&](double S) { return At(.5, .1 + .78 * S, 1.) - Bow * .4; });
    for (double S : {.2, .42, .62})
        Stud(M, At(.74, S, 1.), -Bow, 1.7, Dye::Brass);
    Turned(M, Bow * 4., -Bow, {{8.6, 0., Dye::Brass}, {8.6, 9., Dye::Gold}, {5.6, 11.4, Dye::Gold}, {4.4, 11., Dye::Night}, {0., 11., Dye::Brass}}, 20);
}
// The fire behind the iris, in two layers that turn.
void Flames(Mesh &M, int Layer)
{
    const Finish Core(0xffe09a, .8, 0., 1.9), Heart(0xffa634, .8, 0., 1.6), Edge(0xf0581a, .8, 0., 1.25), Rim(0x7c2410, .8, 0., .7);
    const double R = Layer ? 118. : Throat - 5.;
    Sheet(M, 96, 22, -Bow, [&](double U, double T) { return Bow * (Layer ? -152. - 5. * (1. - T) : -146.) + Ray(U * Tau) * (R * T * (Layer ? .88 + .12 * sin(U * Tau * 7. + 3. * T) : 1.)); }, [&](double U, double T, const V &) {
        const double Swirl = .5 + .5 * sin(U * Tau * (Layer ? 7. : 9.) + (Layer ? -9. : 12.) * T + 1.7 * sin(U * Tau * 3. + 5. * T));
        const double Hot = FMath::Clamp(1.25 - 1.15 * T + .5 * (Swirl - .5), 0., 1.);
        return Hot > .66 ? Blend(Heart, Core, (Hot - .66) * 3.) : Hot > .33 ? Blend(Edge, Heart, (Hot - .33) * 3.) : Blend(Rim, Edge, Hot * 3.);
    });
}
// A claw that folds over the flange, around its hinge at zero. +Y points away
// from the axis.
void Claw(Mesh &M)
{
    Turned(M, V(0., 0., -17.), Up, {{0., 0., Dye::Gold}, {8., 0., Dye::Gold}, {9., 2., Dye::Brass}, {9., 32., Dye::Brass}, {8., 34., Dye::Gold}, {0., 34., Dye::Gold}}, 20);
    Sweep(M, 18, 10, [](double T) { return V(-58. * T, 9. * sin(Pi * T) - 18. * FMath::SmoothStep(.62, 1., T), 0.); }, [](double T, double A) { return (11. - 4.5 * T) * (1. + .3 * cos(2. * A + Pi)); },
          [](double T, double A) { return Dye::Bronze.Shade(1. + .12 * cos(A)); });
    Feather(M, V(4., 10., 0.), V(-30., 24., 0.), V(-62., -6., 0.), East, 9., Dye::Gold, Dye::Gold, 0.);
}
// Great pinions at the stern, folded back beside the engine.
void Fins(Mesh &M)
{
    for (int Hand : {-1, 1})
    {
        const V Root = Hull(.245, .62, Hand, 34.);
        const V Face = V(-.12, Hand, .3).GetSafeNormal();
        for (int K = 0; K < 7; ++K)
        {
            // Long pinions first, each a little under the one above it.
            const V A = Root + V(-10. * K, Hand * (6. - 4. * K), 30. - 15. * K);
            const V B = A + V(-210. + 8. * K, Hand * 118., 150. - 42. * K), C = A + V(-590. + 34. * K, Hand * (112. + 6. * K), 330. - 82. * K);
            Feather(M, A, B, C, Face, 46. - 2. * K, K % 2 ? Dye::Night : Dye::Sea, Dye::Gold, 1., .13);
        }
        for (int K = 0; K < 6; ++K)
        {
            const V A = Root + V(12. - 8. * K, Hand * (20. - 3. * K), 34. - 15. * K);
            Feather(M, A, A + V(-110., Hand * 66., 74. - 26. * K), A + V(-292. + 14. * K, Hand * (78. + 4. * K), 168. - 48. * K), Face, 33. - K, K % 2 ? Dye::Brass : Dye::Gold, Dye::Gold, 1., .16);
        }
        const V N = (Away(.25, .62, Hand) + V(0., Hand, 0.)).GetSafeNormal();
        const V P = Root + N * 8. + Up * 26.;
        Turned(M, P, N, {{84., -26., Dye::Night}, {90., 0., Dye::Gold}, {90., 7., Dye::Brass}, {80., 11., Dye::Night}, {66., 15., Dye::Night.Shade(1.2)}, {64., 19., Dye::Gold}, {57., 19., Dye::Gold}, {55., 16., Dye::Sea}, {0., 27., Dye::Sea}}, 48);
        const V S = (Up ^ N).GetSafeNormal(), R = N ^ S;
        for (int I = 0; I < 12; ++I)
            Stud(M, P + N * 12. + (S * cos(I * Tau / 12.) + R * sin(I * Tau / 12.)) * 73., N, 3.6, Dye::Gold);
        Jewel(M, P + N * 24., S * 25., R * 33., N * 10., Dye::Gold, Dye::Teal);
        for (int I = 0; I < 3; ++I)
        {
            const double T = Pi * .5 + I * Tau / 3.;
            const V D = S * cos(T) + R * sin(T);
            Feather(M, P + N * 22. + D * 28., P + N * 28. + D * 42., P + N * 20. + D * 60., N, 10., Dye::Gold, Dye::Gold, 0.);
        }
    }
}

// ------------------------------------------------------- the light it gives ---

constexpr double PipeLong = 26.; // Meters of light from the helm to the stern.
void Running(Mesh &M)
{
    const Finish Core(0xffd98c, 1., 0., 3.2), Halo(0xff8a2a, 1., 0., .7);
    constexpr int Steps = 240;
    for (int Hand : {-1, 1})
        for (int K = 0; K < 3; ++K)
            for (int I = 0; I < Steps; ++I)
            {
                const double T = double(I) / Steps, S = (I + 1.) / Steps;
                const V A = Pipe(T, K, Hand, 3.), B = Pipe(S, K, Hand, 3.), N = (Pipe(T, K, Hand, 8.) - A).GetSafeNormal();
                const V Wide = ((B - A) ^ N).GetSafeNormal();
                M.Ribbon(A, B, Wide * 2.2, Wide * 2.2, T * PipeLong, S * PipeLong, Core);
                M.Ribbon(A + N * 2., B + N * 2., Wide * 17., Wide * 17., T * PipeLong, S * PipeLong, Halo);
            }
    // The stones on the clamps light up as it passes.
    for (int Hand : {-1, 1})
        for (int I = 0; I < Ribs; ++I)
        {
            const double U = RibAt(I);
            if (U > PipeTurn || U < .08)
                continue;
            const V N = Away(U, PipeW, Hand), P = Hull(U, PipeW, Hand, 30.) + N * 17.6, S = (N ^ Bow).GetSafeNormal();
            const double Far = PipeLong * (.07 + .93 * (.763 - U) / .688);
            M.Shell(P - S * 9., P + Bow * 7., P - Bow * 7., P + S * 9., Far, Far, Finish(0xffc070, 1., 0., 2.6));
            // A glow like a lens along the pipe, without any hard end.
            auto Wide = [&](double T) { return S * (31. * FMath::Pow(FMath::Max(0., 1. - T * T), 1.4)); };
            for (int J = -6; J < 6; ++J)
                M.Ribbon(P + N + Bow * (J * 9.), P + N + Bow * ((J + 1) * 9.), Wide(J / 6.), Wide((J + 1) / 6.), Far, Far, Finish(0xff8a2a, 1., 0., .5));
        }
}
// The burn behind the mouth. It is one meter long, and its component stretches it.
void Burn(Mesh &M, int Layer)
{
    // Sheets through its axis, soft toward both sides, add up to a round glow
    // without an outline from wherever it is seen.
    const uint32 Hue[] = {0xfff0cc, 0xffb040, 0xff641c};
    const double Wide[] = {74., 128., 215.}, Gain[] = {1.5, .5, .15}, Far[] = {.66, .88, 1.};
    constexpr int Sheets = 7, Steps = 34;
    for (int K = 0; K < Sheets; ++K)
    {
        const V D = Ray((K + Layer / 3.) * Pi / Sheets);
        auto Half = [&](double T) {
            return D * (Wide[Layer] * FMath::Pow(1. - T, .55) * (1. + .16 * sin(T * 23. + K * 2.1 + Layer) * T * 2.) * (.72 + .28 * FMath::Min(1., 7. * T)) + .3);
        };
        for (int J = 0; J < Steps; ++J)
        {
            const double T = double(J) / Steps, S = (J + 1.) / Steps, Fade = FMath::Pow(1. - T, 1.3) * FMath::Min(1., .3 + 6. * T);
            M.Ribbon(Bow * (-100. * Far[Layer] * T), Bow * (-100. * Far[Layer] * S), Half(T), Half(S), 0., 0., Finish(Hue[Layer], 1., 0., Gain[Layer] * Fade));
        }
    }
}
// Threads of light that wind around it, two by two against each other.
void Strands(Mesh &M, int Hand)
{
    constexpr int Steps = 90;
    for (int K = 0; K < 7; ++K)
    {
        auto At = [&](double T) {
            const double A = Hand * (K * Tau / 7. + T * 10.), R = 58. + 60. * T + 16. * sin(K * 2.1 + T * 19.);
            return Ray(A) * R - Bow * (100. * T);
        };
        for (int I = 0; I < Steps; ++I)
        {
            const double T = double(I) / Steps, S = (I + 1.) / Steps, Fade = FMath::Pow(1. - T, 1.4);
            const V A = At(T), B = At(S), Wide = (((B - A) * V(20., 1., 1.)) ^ V(0., A.Y, A.Z)).GetSafeNormal() * (3.2 * (1. - .8 * T));
            const Finish Glow(Dye::Yarn[K], 1., 0., 2.2 * Fade);
            M.Ribbon(A, B, Wide, Wide, 0., 0., Glow);
        }
    }
}
} // namespace

struct Vessel::Works
{
    // A part that climbs out of light. Until it is done it wears that look, and
    // after that the ordinary painted surface.
    struct Growth
    {
        Mesh Shape;
        UProceduralMeshComponent *Young = nullptr, *Grown = nullptr;
        UMaterialInstanceDynamic *Skin = nullptr;
        void Raise(Set &Stage)
        {
            Young = Stage.Put(Shape, Set::EPaint::Vision, true, FTransform::Identity);
            Skin = Stage.Skin(Young);
            Skin->SetScalarParameterValue(TEXT("Lamps"), .5f);
            Skin->SetScalarParameterValue(TEXT("Dream"), .22f);
            Grown = Stage.Put(Shape, Set::EPaint::Solid, true, FTransform::Identity);
        }
    };
    Growth Courses[Vessel::Courses], Roots, Frames, Casing, Fitted;
    Mesh Living, Stones[4 * (Ribs - 1)], Handle, Furnace, Outer, Inner, Leaf, Claw, Fire[2], Running, Burn[3], Strands[2];
    Seat Seats[4 * (Ribs - 1)];
    UProceduralMeshComponent *Alive = nullptr, *Rock[4 * (Ribs - 1)] = {}, *Bar = nullptr, *Oven = nullptr, *Rings[2] = {}, *Leaves[14] = {}, *Claws[7] = {},
                             *Hot[2] = {}, *Run = nullptr, *Plume[3] = {}, *Wound[2] = {};
    UMaterialInstanceDynamic *AliveSkin = nullptr, *RunSkin = nullptr, *PlumeSkin[3] = {}, *WoundSkin[2] = {};
    UPointLightComponent *Engine = nullptr, *Door = nullptr, *Prow = nullptr;
};

Vessel::Vessel() = default;
Vessel::~Vessel() = default;

void Vessel::Draft()
{
    Made = MakeUnique<Works>();
    Works &W = *Made;
    TArray<TFunction<void()>> Jobs;
    for (int I = 0; I < Courses; ++I)
        Jobs.Add([&W, I] { Strakes(W.Courses[I].Shape, I); });
    Jobs.Add([&W] { Roots(W.Roots.Shape); });
    Jobs.Add([&W] { Frames(W.Frames.Shape); });
    Jobs.Add([&W] { Casing(W.Casing.Shape); });
    for (int I = 0; I < 4 * (Ribs - 1); ++I)
        Jobs.Add([&W, I] { W.Seats[I] = Stone(W.Stones[I], I % (Ribs - 1), I / (Ribs - 1) % 2, I < 2 * (Ribs - 1) ? 1 : -1); });
    Mesh Parts[7];
    Jobs.Add([&] { Decks(Parts[0]); });
    Jobs.Add([&] { Rails(Parts[1]); });
    Jobs.Add([&] { Cinema::Helm(Parts[2]); });
    Jobs.Add([&] { Fore(Parts[3]); });
    Jobs.Add([&] { Figurehead(Parts[4]); });
    Jobs.Add([&] { Hall(Parts[5], W.Living); });
    Jobs.Add([&] { Fins(Parts[6]); Patterns(Parts[6]); });
    Jobs.Add([&W] { Cinema::Handle(W.Handle); });
    Jobs.Add([&W] { Furnace(W.Furnace); });
    Jobs.Add([&W] { Wheel(W.Outer, true); Wheel(W.Inner, false); });
    Jobs.Add([&W] { Cinema::Leaf(W.Leaf); Cinema::Claw(W.Claw); });
    Jobs.Add([&W] { Flames(W.Fire[0], 0); Flames(W.Fire[1], 1); });
    Jobs.Add([&W] { Cinema::Running(W.Running); });
    Jobs.Add([&W] {
        for (int I = 0; I < 3; ++I)
            Cinema::Burn(W.Burn[I], I);
        Cinema::Strands(W.Strands[0], 1);
        Cinema::Strands(W.Strands[1], -1);
    });
    ParallelFor(Jobs.Num(), [&](int I) { Jobs[I](); });
    for (const Mesh &Part : Parts)
        W.Fitted.Shape.Append(Part);
}

void Vessel::Raise(Set &Stage)
{
    using EPaint = Set::EPaint;
    Works &W = *Made;
    const FTransform Here;
    for (auto &Course : W.Courses)
        Course.Raise(Stage);
    for (auto *Part : {&W.Roots, &W.Frames, &W.Casing, &W.Fitted})
        Part->Raise(Stage);
    W.Alive = Stage.Put(W.Living, EPaint::Vision, true, Here);
    W.AliveSkin = Stage.Skin(W.Alive);
    W.AliveSkin->SetScalarParameterValue(TEXT("Lamps"), 1.f);
    for (int I = 0; I < UE_ARRAY_COUNT(W.Rock); ++I)
        W.Rock[I] = Stage.Put(W.Stones[I], EPaint::Solid, true, Here);
    W.Bar = Stage.Put(W.Handle, EPaint::Solid, true, Here);
    W.Oven = Stage.Put(W.Furnace, EPaint::Solid, true, Here);
    W.Rings[0] = Stage.Put(W.Outer, EPaint::Solid, true, Here);
    W.Rings[1] = Stage.Put(W.Inner, EPaint::Solid, true, Here);
    for (auto &Part : W.Leaves)
        Part = Stage.Put(W.Leaf, EPaint::Solid, true, Here);
    for (auto &Part : W.Claws)
        Part = Stage.Put(W.Claw, EPaint::Solid, true, Here);
    for (int I = 0; I < 2; ++I)
    {
        W.Hot[I] = Stage.Put(W.Fire[I], EPaint::Solid, false, Here);
        W.Wound[I] = Stage.Put(W.Strands[I], EPaint::Trail, false, Here);
        W.WoundSkin[I] = Stage.Skin(W.Wound[I]);
        W.WoundSkin[I]->SetScalarParameterValue(TEXT("Reach"), 1000.f);
    }
    W.Run = Stage.Put(W.Running, EPaint::Trail, false, Here);
    W.RunSkin = Stage.Skin(W.Run);
    for (int I = 0; I < 3; ++I)
    {
        W.Plume[I] = Stage.Put(W.Burn[I], EPaint::Trail, false, Here);
        W.PlumeSkin[I] = Stage.Skin(W.Plume[I]);
        W.PlumeSkin[I]->SetScalarParameterValue(TEXT("Reach"), 1000.f);
    }
    W.Engine = Stage.Lamp(V::ZeroVector, 2600., FLinearColor(1.f, .5f, .17f), true);
    W.Door = Stage.Lamp(V::ZeroVector, 900., FLinearColor(1.f, .62f, .28f), false);
    W.Prow = Stage.Lamp(V::ZeroVector, 800., FLinearColor(1.f, .62f, .28f), false);
}

void Vessel::Pose(const State &Now)
{
    Works &W = *Made;
    const FQuat Turn = Now.Place.GetRotation();
    const V Ahead = Turn.RotateVector(Bow), Home = District + Now.Place.GetLocation();
    const double Size = Now.Place.GetScale3D().X;
    auto Lay = [&](USceneComponent *Part, bool Seen, const FTransform &Local = FTransform::Identity) {
        Part->SetVisibility(Now.Shown && Seen);
        if (!Now.Shown || !Seen)
            return;
        FTransform World = Local * Now.Place;
        World.AddToTranslation(District);
        Part->SetWorldTransform(World);
    };
    // Grows along Way, as far as Far.
    auto Grow = [&](Works::Growth &Part, double Share, V Way, double Far) {
        Lay(Part.Grown, Share >= 1.);
        Lay(Part.Young, Share > 0. && Share < 1.);
        if (Share <= 0. || Share >= 1.)
            return;
        Part.Skin->SetVectorParameterValue(TEXT("Origin"), FLinearColor(Home.X, Home.Y, Home.Z));
        Part.Skin->SetVectorParameterValue(TEXT("Along"), FLinearColor(Way.X, Way.Y, Way.Z));
        Part.Skin->SetScalarParameterValue(TEXT("Height"), (Home | Way) + Far * Size);
        Part.Skin->SetScalarParameterValue(TEXT("BreezeSeconds"), Now.Seconds);
    };
    // The edge is ragged. It begins and ends that much farther out.
    auto Bowward = [](double Share, double From, double To) { return FMath::Lerp(From, To, Share) + (2. * Share - 1.) * 80.; };
    for (int I = 0; I < Courses; ++I)
    {
        const double Share = Front(Now.Hull, I);
        Grow(W.Courses[I], Share, Ahead, Bowward(Share, Stern, Stern + Long));
    }
    const V Rise = Turn.RotateVector(Up);
    const double Root = FMath::Clamp(Now.Keel / .62, 0., 1.), Rib = FMath::Clamp((Now.Keel - .5) / .5, 0., 1.);
    Grow(W.Roots, Root, Ahead, Bowward(Root, Stern, 1560.));
    Grow(W.Frames, Rib, Rise, Bowward(Rib, -440., 590.));
    Grow(W.Casing, Rib, Ahead, Bowward(Rib, -1400., -1040.));
    Grow(W.Fitted, Now.Fittings, Rise, Bowward(Now.Fittings, -190., 960.));

    // Each stone comes from above and outside, hangs in front of its place for a
    // moment, and slides home between its ribs.
    constexpr int Total = 4 * (Ribs - 1);
    for (int I = 0; I < Total; ++I)
    {
        const Seat &S = W.Seats[I];
        const double Wait = .045 * S.Index + .14 * S.Row + (S.Hand > 0 ? 0. : .02);
        const double T = FMath::Clamp((Now.Ballast - Wait * .82) / .4, 0., 1.);
        const double Come = 1. - FMath::Pow(1. - FMath::Clamp(T / .72, 0., 1.), 2.2), Slide = FMath::SmoothStep(.7, 1., T);
        const double Key = I * 1.7, Free = 1. - Come;
        const V Off = S.Out * (330. * Free + 46. * (1. - Slide)) + Up * (420. * Free * Free + 5. * (1. - Slide) * sin(T * 11.)) + Bow * (Vary(Key, 160.) * Free);
        const FQuat Tumble = FQuat(S.Run, Free * Vary(Key + 1., 1.5)) * FQuat(S.Out, Free * Vary(Key + 2., 1.1));
        Lay(W.Rock[I], T > 0., FTransform(Tumble, S.Mid + Off));
    }
    Lay(W.Alive, Now.Fittings >= .98);
    W.AliveSkin->SetScalarParameterValue(TEXT("Height"), 1.e6f);
    W.AliveSkin->SetScalarParameterValue(TEXT("Dream"), 0.f);
    W.AliveSkin->SetScalarParameterValue(TEXT("BreezeSeconds"), Now.Seconds);
    // The arc runs from the bow back toward the hero.
    Lay(W.Bar, Now.Fittings >= .6, FTransform(FQuat(East, -Rake(Now.Lever)), Axle));

    // The Forge slides in along the axis and turns until it is locked.
    const FTransform Oven(FQuat(Bow, (1. - Now.Locks) * -.72), Hub - Bow * (600. * (1. - Now.Forge)));
    const bool Seen = Now.Forge > 0.;
    Lay(W.Oven, Seen, Oven);
    for (int I = 0; I < 2; ++I)
    {
        const double A = FMath::DegreesToRadians(Now.Spin * (I ? -1.55 : 1.));
        Lay(W.Rings[I], Seen, FTransform(FQuat(Bow, A)) * Oven);
        Lay(W.Hot[I], Seen, FTransform(FQuat(Bow, Now.Seconds * (I ? -1.3 : .7))) * Oven);
    }
    const FTransform Swing(FQuat(Bow, -1.02 * Now.Iris), V(-193., Pivot, 0.));
    for (int I = 0; I < 14; ++I)
        Lay(W.Leaves[I], Seen, Swing * FTransform(FQuat(Bow, I * Tau / 14.)) * Oven);
    // The claws belong to the ship and close over the flange.
    const double Grip = FMath::SmoothStep(.55, 1., Now.Locks);
    for (int I = 0; I < 7; ++I)
        Lay(W.Claws[I], Now.Fittings >= .6 || Now.Forge >= 1., FTransform(FQuat(Up, -1.15 * (1. - Grip)), V(-116., 284., 0.)) * FTransform(FQuat(Bow, (I + .25) * Tau / 7.)) * FTransform(Hub));

    Lay(W.Run, Now.Power > 0. && Now.Fittings >= 1.);
    W.RunSkin->SetScalarParameterValue(TEXT("Reach"), Now.Power * (PipeLong + 2.));
    W.RunSkin->SetScalarParameterValue(TEXT("Power"), .75f);
    W.RunSkin->SetScalarParameterValue(TEXT("BreezeSeconds"), Now.Seconds);
    const double Beat = 1. + .05 * sin(Now.Seconds * 31.) + .035 * sin(Now.Seconds * 53. + 1.);
    const V Start = Mouth() + Bow * 16.;
    for (int I = 0; I < 3; ++I)
    {
        const double Far = (4. + 56. * Now.Thrust) * Beat, Wide = .3 + .7 * FMath::Sqrt(FMath::Clamp(Now.Thrust, 0., 1.));
        Lay(W.Plume[I], Now.Thrust > .002, FTransform(FQuat(Bow, Now.Seconds * (2. + I)), Start, V(Far, Wide, Wide)));
        W.PlumeSkin[I]->SetScalarParameterValue(TEXT("Power"), FMath::Min(1., 1.6 * Now.Thrust) * Beat);
    }
    for (int I = 0; I < 2; ++I)
    {
        Lay(W.Wound[I], Now.Thrust > .002, FTransform(FQuat(Bow, (I ? -1. : 1.) * Now.Seconds * 2.2), Start, V((3. + 44. * Now.Thrust) * Beat, 1., 1.)));
        W.WoundSkin[I]->SetScalarParameterValue(TEXT("Power"), FMath::Min(1., 1.8 * Now.Thrust));
    }
    auto Light = [&](UPointLightComponent *Lamp, V Spot, double Power) {
        Lamp->SetWorldLocation(District + Now.Place.TransformPosition(Spot));
        Lamp->SetIntensity(Now.Shown ? Power : 0.);
    };
    const V Glow = Oven.TransformPosition(Bow * (-390. - 160. * Now.Thrust));
    Light(W.Engine, Glow, Seen ? (24000. + 230000. * Now.Iris + 700000. * Now.Thrust) * Beat : 0.);
    const double Lit = FMath::SmoothStep(.7, 1., Now.Fittings) * (1. + .04 * sin(Now.Seconds * 7.) + .03 * sin(Now.Seconds * 12.7));
    Light(W.Door, V(-90., 0., 330.), 13000. * Lit);
    Light(W.Prow, V(Bulkhead - 60., 0., 300.), 7000. * Lit);
}

FTransform Vessel::Helm(const Measure &Who)
{
    // Shorter arms stand a little closer.
    return FTransform(V(853. + 62. * (1. - Who.Reach), 0., StepTop));
}
V Vessel::Grip(double Lever, bool Right)
{
    const double A = Rake(Lever);
    return Axle + V(-sin(A) * Reach, Right ? 17. : -17., cos(A) * Reach);
}
double Vessel::Deck(double X)
{
    return X >= StepBack && X <= StepFront ? StepTop : X > Bulkhead ? Edge(Along(X)) : Walk(X);
}
V Vessel::Rail(double X, bool Right)
{
    const double U = Along(X);
    return V(X, (Right ? 1. : -1.) * (Half(U, 1.) + 8.), RailTop(U) + 1.4);
}
V Vessel::Thread(int Course, bool Right, double U)
{
    return Hull(U, Low(Course) + .035, Right ? 1 : -1, 12.);
}
double Vessel::Front(double Hull, int Course)
{
    // The lower planks go first, and all of them are on the way together.
    return FMath::Clamp(Hull * 1.3 - .3 * Course / (Courses - 1.), 0., 1.);
}
V Vessel::Mouth()
{
    return Hub - Bow * 226.;
}
} // namespace Cinema

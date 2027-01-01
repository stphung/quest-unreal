#include "Skiff.h"
#include "HavenKit.h"
#include "Shipwright.h"

namespace Cinema
{
namespace Skiff
{
namespace
{
constexpr double Seat = 50.;
using namespace Shipwright;

double Keel(double X)
{
    const double S = X / Long;
    return Big * (-44. + 9. * S * S + (S > .62 ? 340. * FMath::Pow(S - .62, 2.2) : 0.));
}
// Round in the bilge and nearly upright at the top. T runs from keel to rail.
V Skin(double X, double T, double In)
{
    const double A = T * UE_DOUBLE_PI * .5, B = Beam(X), Low = Keel(X), High = Rail(X);
    const double Y = B * FMath::Pow(FMath::Max(0., sin(A)), .82), Z = FMath::Lerp(Low, High, .42 * T + .58 * (1. - cos(A)));
    const double S = FMath::Max(X, 0.) / Long;
    // The stem leans forward.
    return V(X + Big * 34. * S * S * S * T, FMath::Max(0., Y - In * (.35 + .65 * T)), Z + In * (1. - T));
}
double Rung(double X, double Z)
{
    double Low = 0., High = 1.;
    for (int I = 0; I < 18; ++I)
    {
        const double Mid = (Low + High) * .5;
        (Skin(X, Mid, 3.).Z < Z ? Low : High) = Mid;
    }
    return Low;
}

void Planks(Mesh &M, int Side)
{
    constexpr int Strakes = 9, Columns = 181, Rows = 7;
    static constexpr double Height[Rows] = {0., .09, .27, .5, .73, .91, 1.};
    const auto Turn = [Side](V P) { return V(P.X, P.Y * Side, P.Z); };
    const auto At = [](int I) { return -Long + 2. * Long * I / (Columns - 1.); };
    for (int K = 0; K < Strakes; ++K)
    {
        const double A = double(K) / Strakes, B = double(K + 1) / Strakes;
        // Each plank stands out over the one below it, and its face is not quite even.
        const auto Outer = [&](double X, double U) {
            const double Hewn = .35 * (Noise(X * .021, K * 3. + 2. * U) - .5) + .22 * (Noise(X * .11, (K + U) * 7.) - .5);
            const double Round = .9 * FMath::Square(FMath::Square(2. * U - 1.));
            return Turn(Skin(X, FMath::Lerp(A, B, U), -3.6 * (1. - U) - Hewn + Round));
        };
        const auto Inner = [&](double X, double U) { return Turn(Skin(X, FMath::Lerp(A, B, U), 3. - 2.4 * (1. - U))); };
        for (int Face : {1, -1})
        {
            const auto Shape = [&](double X, double U) { return Face > 0 ? Outer(X, U) : Inner(X, U); };
            const auto Row = [&](int I, int J) -> Mesh::PatchSample {
                const double X = At(I), U = Height[J];
                const V P = Shape(X, U), DX = Shape(FMath::Min(X + 2., Long), U) - Shape(X - 2., U), DU = Shape(X, U + .04) - Shape(X, U - .04);
                V Out = (DX ^ DU).GetSafeNormal();
                if ((Out.Y * Side > 0.) != (Face > 0))
                    Out = -Out;
                const double Key = K + 11. * Side + 5. * Face, Over = (K + U) * 7., Rough = Noise(X * .055, Over * .4 + 9. * Side);
                Finish Dye = Face < 0 ? Made::Oak.Shade(.92f) : K < 4 ? Made::Tarred : Made::Oak;
                if (Face > 0 && K >= Strakes - 2)
                {
                    // Red paint, gone along the edges, where ropes and piers rub.
                    const double Rub = FMath::SmoothStep(.3, .48, FMath::Abs(U - .5));
                    const double Bare = .5 * Noise(X * .07, Key * 5.) + .3 * Noise(X * .21, Over * 1.3 + Key) + .34 * Rub;
                    Dye = Mixed(Made::Painted, Made::Worn.Shade(.62f), .8 * FMath::SmoothStep(.68, .76, Bare));
                }
                // No two planks came from the same tree.
                const double Length = floor((X + Long - 60. - FMath::Fmod(K * 137., 230.)) / 236.);
                Dye = Dye.Shade(float(Grain(X, Over, Key) * (.8 + .5 * Lot(Length + 9. * Side, K + 2.))));
                if (Face > 0)
                {
                    // Weed grows at the waterline, the sea keeps the wood above
                    // it wet, and dries to a pale edge of salt.
                    const double High = P.Z + 9. * (Rough - .5);
                    Dye = Mixed(Dye, Made::Weed.Shade(float(.6 + .8 * Rough)), .7 * (1. - FMath::SmoothStep(-9., 2., High)) * FMath::SmoothStep(.3, .62, Noise(X * .13, Over * 1.7)));
                    Dye = Mixed(Dye, Finish(0xa9a596, .9), .26 * FMath::SmoothStep(21., 28., High) * (1. - FMath::SmoothStep(29., 35., High)) * (.4 + Rough));
                    Dye = Soaked(Dye, FMath::Min(1., (1. - FMath::SmoothStep(14., 27., High)) * .9 + .3 * FMath::SmoothStep(.55, .8, Noise(X * .03, K * 5. + Side))));
                }
                else
                    Dye = Soaked(Dye, (1. - FMath::SmoothStep(4., 30., P.Z + 16. * (Rough - .5))));
                return {P, Out, Dye};
            };
            // The winding follows the side that is seen.
            if (Face * Side < 0)
                M.Patch(Columns, Rows, [&](int I, int J) { return Row(I, J); });
            else
                M.Patch(Columns, Rows, [&](int I, int J) { return Row(Columns - 1 - I, J); });
        }
        const Finish Lip = (K < 4 ? Made::Tarred : K < Strakes - 2 ? Made::Oak : Made::Painted).Shade(.42f);
        // The edge below each plank, which draws its line of shadow.
        for (int I = 1; I < Columns; ++I)
            M.Quad(Outer(At(I - 1), 0.), Outer(At(I), 0.), Turn(Skin(At(I), A, .4)), Turn(Skin(At(I - 1), A, .4)), Lip, -Up);
        if (K)
            for (int I = 1; I < Columns; ++I)
                M.Quad(Turn(Skin(At(I - 1), A, 3.4)), Turn(Skin(At(I), A, 3.4)), Turn(Skin(At(I), A, -.2)), Turn(Skin(At(I - 1), A, -.2)), Made::Oak.Shade(.3f), Up);
        // Rivets along every lap, and two planks that meet end to end.
        if (K)
            for (double X = -Long + 9.; X < Long - 12.; X += 17.)
            {
                const double Near = X + 5. * (Lot(X, K) - .5);
                const V P = Outer(Near, .13);
                const V Out = V(0., Side, -.25).GetSafeNormal();
                Stud(M, P, Out, 1.15, Lot(X, K + 3.) > .72 ? Made::Rust : Made::Iron);
            }
        for (double X = -Long + 60. + FMath::Fmod(K * 137., 230.); X < Long - 60.; X += 236.)
        {
            const V Low = Outer(X, .02), High = Outer(X, .98), Mid = Outer(X, .5), Out = V(0., Side * .24, 0.);
            const V Wide(.55, 0., 0.);
            M.Quad(Low - Wide + Out, Low + Wide + Out, Mid + Wide + Out * 1.6, Mid - Wide + Out * 1.6, Made::Tarred.Shade(.4f), V(0., Side, 0.));
            M.Quad(Mid - Wide + Out * 1.6, Mid + Wide + Out * 1.6, High + Wide + Out, High - Wide + Out, Made::Tarred.Shade(.4f), V(0., Side, 0.));
            for (int E : {-1, 1})
                for (double U : {.3, .55, .8})
                    Stud(M, Outer(X + 4.5 * E, U), V(0., Side, 0.), 1.1, Made::Rust);
        }
    }
}

void Frame(Mesh &M, int Side)
{
    const auto Turned = [Side](V P) { return V(P.X, P.Y * Side, P.Z); };
    // Ribs of split oak, nailed through every plank.
    int Count = 0;
    for (double X = -Long + 34.; X < Long - 66.; X += 35., ++Count)
    {
        const double Low = .1 + .16 * FMath::SmoothStep(.5, .9, X / Long);
        Spar(M, [&](double T) { return Turned(Skin(X, FMath::Lerp(Low, .975, T), 5.6)); }, Ahead, 2.7, 2.4, Made::Oak.Shade(float(1.02 + .16 * Lot(Count, Side))), Count * 3. + Side);
        for (int K = 3; K <= 9; ++K)
            Stud(M, Turned(Skin(X, K / 9. - .035, 8.2)), V(0., -Side, .2).GetSafeNormal(), .85, Made::Iron);
    }
    // The stringer that carries the benches, the inner rail, the wide rail over
    // all the heads, and a rubbing strake with an iron shoe outside.
    Spar(M, [&](double T) { const double X = FMath::Lerp(-Long + 6., Long - 92., T); return Turned(Skin(X, Rung(X, Seat - 6.), 8.6)); }, Up, 3.6, 1.7, Made::Oak.Shade(1.1f), 5. + Side);
    Spar(M, [&](double T) { return Turned(Skin(FMath::Lerp(-Long + 3., Long - 14., T), .95, 9.)); }, Up, 3.4, 2.1, Made::Worn.Shade(.86f), 7. + Side);
    Spar(M, [&](double T) { return Turned(Skin(FMath::Lerp(-Long - 2., Long, T), 1., 2.6)) + Up * 2.4; }, Across, 8.6, 2.7, Made::Worn, 9. + Side);
    Spar(M, [&](double T) { return Turned(Skin(FMath::Lerp(-Long, Long - 2., T), .9, -5.)); }, Up, 3.2, 2.5, Made::Oak.Shade(.9f), 11. + Side);
    Spar(M, [&](double T) { return Turned(Skin(FMath::Lerp(-Long, Long - 2., T), .9, -7.9)); }, Up, 1.5, .5, Made::Iron, 13. + Side);
    for (double X = -Long + 20.; X < Long - 20.; X += 41.)
    {
        Stud(M, Turned(Skin(X, .9, -8.6)), V(0., Side, 0.), 1.2, Made::Rust);
        Stud(M, Turned(Skin(X + 14., 1., 2.6)) + Up * 5., Up, 1.05, Made::Iron);
    }
    // A rowlock on its block, forged from one bar.
    const V Foot = Turned(Skin(-96., 1., 1.)) + Up * 5.;
    Board(M, Foot - Ahead * 17. + Up * 2., Foot + Ahead * 17. + Up * 2., Across, 6., 2.4, Made::Oak, 3.);
    M.Block(Foot + Up * 4.8, {9., 4.2, .5}, Made::Iron);
    for (int S : {-1, 1})
        Stud(M, Foot + V(6.8 * S, 0., 5.3), Up, 1.2, Made::Rust);
    M.Stem(Foot + Up * 4., Foot + Up * 9., 1.9, 1.7, Made::Iron, 10);
    Hoop(M, Foot + Up * 15.5, Across, Ahead, 6.6, 1.35, UE_DOUBLE_PI, Made::Iron, 12, 8);
    for (int S : {-1, 1})
        M.Stem(Foot + V(6.6 * S, 0., 15.5), Foot + V(8.4 * S, 0., 23.), 1.35, 1.1, Made::Iron, 8);
    // An oar lies along the side, lashed to a rib at both ends.
    const V Butt = Turned(V(-292., Breadth(-292., 62.) - 12., 63.)), Tip = Turned(V(196., Breadth(196., 60.) - 13., 62.));
    const V Way = (Tip - Butt).GetSafeNormal();
    Hearth::Lathe(M, Butt, Way, {{0., -.4, Made::Worn}, {2.1, 0., Made::Worn.Shade(.8f)}, {2.6, 6., Made::Worn}, {2.2, 24., Made::Worn}, {3.3, 34., Made::Worn.Shade(.9f)}, {3.4, 96., Made::Worn.Shade(.9f)},
                                 {3.9, 96.2, Made::Leather}, {3.9, 128., Made::Leather.Shade(1.15f)}, {3.4, 128.2, Made::Worn.Shade(.85f)}, {2.7, 330., Made::Worn.Shade(.9f)}, {2.2, 356., Made::Worn}}, 14, .07);
    for (int I = 0; I < 7; ++I)
        Hoop(M, Butt + Way * (99. + 4.4 * I), Way, Up, 3.95, .28, Tau, Made::Leather.Shade(.5f), 12, 4);
    {
        const V Flat = (Way ^ Up).GetSafeNormal() * Side, Wide = (Flat ^ Way).GetSafeNormal();
        for (int Face : {-1, 1})
            M.Patch(9, 19, [&](int I, int J) -> Mesh::PatchSample {
                const double T = J / 18., U = (I / 4. - 1.) * Face * Side, Half = 9.6 * FMath::Pow(FMath::SmoothStep(-.12, .42, T), .8) * (1. - .22 * FMath::Square(FMath::Square(T)));
                const V P = Butt + Way * (352. + 118. * T) + Wide * (Half * U) + Flat * (Face * (2.1 * (1. - .75 * T) * (1. - U * U) + .35));
                Finish Dye = Mixed(Made::Worn, Made::Painted, T > .82 || (T > .66 && T < .74) ? .85 : 0.);
                return {P, (Flat * Face + Wide * (.35 * U)).GetSafeNormal(), Dye.Shade(float(Grain(T * 118., U * 5., 3.)))};
            });
    }
    for (double T : {.16, .72})
    {
        const V P = FMath::Lerp(Butt, Tip, T), Wall = Turned(V(P.X, Breadth(P.X, P.Z) + 1., P.Z));
        for (int I = -2; I <= 2; ++I)
            Cord(M, [&](double U) {
                const double A = U * Tau;
                const V Mid = (P + Wall) * .5;
                return Mid + V(I * 1.9 + .8 * sin(A), (FMath::Abs(Wall.Y - P.Y) * .5 + 4.4) * cos(A), 5. * sin(A));
            }, 18, .85, Made::Hemp, I * 2.);
    }
}

// A bench of two boards. Bent knees tie it to the side of the boat.
void Bench(Mesh &M, double X, double Wide, double Key)
{
    const double Half = Breadth(X, Seat) - 6.;
    for (int S : {-1, 1})
        Spar(M, [&](double T) { return V(X + S * (Wide * .5 + .4), FMath::Lerp(-Half, Half, T), Seat + .8 * sin(T * 9. + Key)); }, Ahead, Wide * .5 - .3, 2.7, Made::Worn.Shade(float(.86 + .1 * S)), Key + S);
    for (int Side : {-1, 1})
    {
        for (int S : {-1, 1})
        {
            const V Low(X + S * Wide * .62, Side * (Half - 31.), Seat + 5.), Corner(X + S * Wide * .62, Side * (Half - 4.), Seat + 6.), High(X + S * Wide * .62, Side * (Breadth(X, Rail(X) - 8.) - 6.), Rail(X) - 6.);
            Spar(M, [&](double T) { return FMath::Lerp(FMath::Lerp(Low, Corner, T), FMath::Lerp(Corner, High, T), T); }, Ahead, 2.4, 3.1, Made::Oak.Shade(1.06f), Key + 3. * S + Side);
            Stud(M, FMath::Lerp(Low, Corner, .3) + Up * 3.4, Up, 1.2, Made::Iron);
        }
        for (int I : {-1, 0, 1})
            Stud(M, V(X + I * Wide * .6, Side * (Half - 6.), Seat + 3.2), Up, 1., Made::Rust);
    }
    // A turned post under the middle.
    Hearth::Lathe(M, V(X, 0., Floor), Up, {{4.6, 0., Made::Oak}, {4.6, 6., Made::Oak.Shade(1.1f)}, {3., 9., Made::Oak}, {3.6, 20., Made::Oak.Shade(1.1f)}, {2.8, 31., Made::Oak}, {4.4, 34., Made::Oak.Shade(1.1f)}, {4.4, Seat - Floor - 2.6, Made::Oak}}, 14, .08);
}

void Bow(Mesh &M)
{
    // The keel runs forward into the stem, which stands proud and ends in a
    // carved scroll. Iron along its edge takes the beach.
    const V Top = Skin(Long, 1., 0.) + V(5., 0., 0.), Foot = Skin(Long, 0., 0.);
    const auto Stem = [&](double T, double Out) {
        constexpr double Turned = .5;
        // One bend carries the keel up into the stem.
        const V A(120., 0., Keel(120.) - 3.), B(Long * .93, 0., Keel(Long * .8) - 4.), C = FMath::Lerp(Foot, Top, .3);
        const auto Low = [&](double S) { return FMath::Lerp(FMath::Lerp(A, B, S), FMath::Lerp(B, C, S), S); };
        const auto Way = [&](double S) { return S < Turned ? Low(S / Turned) : FMath::Lerp(C, Top, (S - Turned) / (1. - Turned)) + V(5. * sin(UE_DOUBLE_PI * (S - Turned) / (1. - Turned)), 0., 0.); };
        const V Along = (Way(FMath::Min(1., T + .05)) - Way(FMath::Max(0., T - .05))).GetSafeNormal();
        return Way(T) + (Along ^ Across) * -Out;
    };
    Spar(M, [&](double T) { return Stem(T, 1.); }, Across, 5.6, 7.2, Made::Oak.Shade(1.04f), 3., .3);
    Spar(M, [&](double T) { return Stem(.94 * T, 8.6); }, Across, 3.2, .7, Made::Iron, 5.);
    for (int I = 1; I < 22; ++I)
        Stud(M, Stem(.94 * I / 22., 9.3), (Stem(.94 * I / 22., 10.) - Stem(.94 * I / 22., 9.)).GetSafeNormal(), 1.2, Made::Rust);
    // The scroll: it rises, leans forward and rolls in, thinner with every turn.
    {
        const V Rise = (Stem(1., 0.) - Stem(.95, 0.)).GetSafeNormal(), Fore = V(Rise.Z, 0., -Rise.X);
        const auto Curl = [&](double T) {
            const double A = T * 8.4, R = 21. * exp(-.23 * A);
            const V Eye = Top + Rise * 22. - Fore * 21.;
            return T <= 0. ? Top + Rise * (22. + 60. * T) : Eye + (Fore * cos(A) + Rise * sin(A)) * R;
        };
        constexpr int Steps = 64;
        M.Patch(9, Steps + 1, [&](int I, int J) -> Mesh::PatchSample {
            const double T = double(J) / Steps * 1.4 - .4, Thick = FMath::Lerp(7.2, 1.9, FMath::SmoothStep(-.05, .8, T)), Wide = FMath::Lerp(5.6, 4.4, FMath::SmoothStep(0., 1., T));
            const V Along = (Curl(T + .01) - Curl(T - .01)).GetSafeNormal(), Out = Across ^ Along;
            static constexpr double U[] = {1., 1., .7, -.7, -1., -1., -.7, .7, 1.}, W[] = {.6, -.6, -1., -1., -.6, .6, 1., 1., .6};
            const V N = (Across * (FMath::Abs(U[I]) > .9 ? U[I] : .3 * U[I]) + Out * (FMath::Abs(W[I]) > .9 ? W[I] : .3 * W[I])).GetSafeNormal();
            return {Curl(T) + Across * (U[I] * Wide) + Out * (W[I] * Thick), N, Made::Oak.Shade(float(1.1 * Grain(T * 160., I * .5, 71.)))};
        });
        for (int S : {-1, 1})
            Stud(M, Top + Rise * 22. - Fore * 21. + Across * (4.2 * S), Across * S, 4.6, Made::Bronze, 12);
        for (double H : {4., 15.})
            Spar(M, [&](double T) { const double A = T * Tau; return Top + Rise * (H + .01 * T) + Across * (6.2 * cos(A)) + Fore * (8. * sin(A)); }, Rise, 2., .7, Made::Iron, H);
    }
    M.Block(V(-90. * Big, 0., Keel(0.) - 4.), {240. * Big, 5., 7.}, Made::Tarred);
    // A small deck with a curb. What has to stay dry lies under it.
    const double From = Long - 104.;
    for (int K = -5; K <= 5; ++K)
    {
        const double Y = K * 15.6;
        M.Patch(24, 5, [&](int I, int J) -> Mesh::PatchSample {
            const double S = FMath::Lerp(From, Long - 1., I / 23.);
            const V Hull = Skin(S, .97, 5.);
            const double X = FMath::Lerp(S, Hull.X, FMath::SmoothStep(From, From + 40., S)), Room = FMath::Max(.5, Hull.Y);
            const double Edge = J == 0 || J == 4 ? 1. : 0., W = FMath::Clamp(Y + (J < 2 ? -7.4 : J > 2 ? 7.4 : 0.), -Room, Room);
            const double Z = Rail(S) - 2.5 + 5. * (1. - FMath::Square(W / 90.)) - 2.4 * Edge;
            const Finish Dye = Soaked(Made::Worn.Shade(float(Grain(X, K * 3. + J, K + 40.) * (Edge > 0. ? .5 : .96))), .5 * FMath::SmoothStep(.4, .7, Noise(X * .04, W * .05)));
            return {V(X, W, Z), V(.06, J == 0 ? -.7 : J == 4 ? .7 : 0., 1.).GetSafeNormal(), Dye};
        });
        if (FMath::Abs(Y) < Beam(From + 6.) - 12.)
            for (int S : {-1, 1})
                Stud(M, V(From + 6., Y + 3.6 * S, Rail(From) + 3.6 - 5. * FMath::Square(Y / 90.)), Up, .9, Made::Iron);
    }
    const double Half = Beam(From) - 9.;
    Spar(M, [&](double T) { const double Y = FMath::Lerp(-Half, Half, T); return V(From - 2., Y, Rail(From) - 1. + 5. * (1. - FMath::Square(Y / 90.))); }, Up, 7., 2.6, Made::Oak.Shade(1.12f), 8.);
    // The post that lines are made fast to, with a few turns on it.
    const V Post(Long - 62., 0., Rail(Long - 62.) - 4.);
    Board(M, Post - Up * 26., Post + Up * 27., Ahead, 6., 6., Made::Oak.Shade(1.05f), 6.);
    Board(M, Post + V(0., -17., 17.), Post + V(0., 17., 17.), Up, 2.6, 2.6, Made::Oak, 9.);
    Hearth::Lathe(M, Post + Up * 27., Up, {{8., 0., Made::Iron}, {8.4, 2.2, Made::Iron}, {4., 4.6, Made::Iron.Shade(1.2f)}, {0., 5.2, Made::Iron}}, 12);
    Cord(M, [&](double T) { const double A = T * Tau * 4.; return Post + V(8.8 * cos(A), 8.8 * sin(A), 1.5 + 10. * T); }, 90, 1.35, Made::Hemp);
    Cord(M, [&](double T) { return FMath::Lerp(Post + V(-8., 4., 5.), V(From + 3., 34., Rail(From) + 5.2), T) + V(0., 14. * sin(T * UE_DOUBLE_PI), 2. * (1. - T)); }, 22, 1.35, Made::Hemp, 2.);
    Cord(M, [&](double T) { const double A = T * Tau * 5.5, R = 5. + 12. * T; return V(From + 22. + R * cos(A), 40. + R * sin(A), Rail(From) + 5.); }, 120, 1.35, Made::Hemp, 4.);
    // A grapnel with four claws beside it.
    const V Eye(From + 60., -34., Rail(From) + 12.), Crown(From + 14., -44., Rail(From) + 9.);
    M.Stem(Eye, Crown, 1.7, 2.2, Made::Iron, 10);
    Hoop(M, Eye + V(4.4, 1., 0.), Up, Ahead, 4.2, 1., Tau, Made::Iron, 14, 7);
    const V Along = (Crown - Eye).GetSafeNormal();
    for (int I = 0; I < 4; ++I)
    {
        V A, B;
        Along.FindBestAxisVectors(A, B);
        const double U = .6 + I * Tau / 4.;
        const V Out = A * cos(U) + B * sin(U), Knee = Crown + Out * 11. + Along * 3., Tip = Crown + Out * 17. - Along * 11.;
        M.HornCurve(Crown, Knee + Along * 4., Tip, 2.1, Made::Iron);
        M.Stem(Tip + Along * 6. - Out * 1., Tip + Along * 2., .8, 2.7, Made::Iron, 6);
        M.Stem(Tip + Along * 2., Tip - Along * 5. + Out * 1.4, 2.7, .1, Made::Iron, 6);
    }
    // Ring bolt for the mooring line.
    const V Ring = FMath::Lerp(Foot, Top, .74) + V(15., 0., 0.);
    Hoop(M, Ring + V(1.4, 0., -5.4), Across, Up, 5.4, 1.15, Tau, Made::Iron, 16, 8);
    M.Cloth([&](double Column, double Row) {
        const double I = Column / 3., J = Row / 3.;
        const double X = From + 2. + 6.6 * I, U = J / 16. * 2. - 1., B = Breadth(X, 24.) - 5.;
        return V(X, B * U, Floor + 13. + 13. * (1. - U * U) + 5. * sin(I * 1.1 + 3. * U) * (1. - U * U) + 3.4 * sin(9. * U + I * .4));
    }, 36, 48, Made::Canvas);
}

void Stern(Mesh &M)
{
    // Broad boards close it, held by a frame inside.
    for (int Face : {-1, 1})
        M.Patch(23, 41, [&](int I, int J) -> Mesh::PatchSample {
            const double T = J / 40., U = (I / 11. - 1.) * Face;
            const V Edge = Skin(-Long, T, 0.);
            const double Y = Edge.Y * U, Board = FMath::Frac((Edge.Z + 200.) / 24.), Seam = 1. - FMath::SmoothStep(0., .05, FMath::Min(Board, 1. - Board));
            Finish Dye = Face > 0 ? Made::Oak : Edge.Z > 44. ? Made::Painted : Made::Oak;
            Dye = Dye.Shade(float(Grain(Y, Edge.Z * .3, floor((Edge.Z + 200.) / 24.)) * (1. - .7 * Seam)));
            Dye = Soaked(Dye, 1. - FMath::SmoothStep(8., 34., Edge.Z + 12. * (Noise(Y * .06, 4.) - .5)));
            return {V(Edge.X + Face * (2.6 - 1.1 * Seam), Y, Edge.Z), V(Face, 0., 0.), Dye};
        });
    const double High = Rail(-Long);
    Spar(M, [&](double T) { const double Y = FMath::Lerp(-Beam(-Long) - 3., Beam(-Long) + 3., T); return V(-Long, Y, High + 5. + 5. * (1. - FMath::Square(2. * T - 1.))); }, Ahead, 6.4, 3.2, Made::Worn, 21.);
    for (double Y : {-46., 46.})
        Board(M, V(-Long + 5., Y * .8, -24.), V(-Long + 5., Y, High), Across, 4., 3., Made::Oak, Y);
    // A seat across it with a locker below.
    for (int K = 0; K < 5; ++K)
    {
        const double X = -Long + 14. + 15.6 * K, Half = Breadth(X, Seat) - 4.;
        Board(M, V(X, -Half, Seat), V(X, Half, Seat), Ahead, 7.5, 2.3, Made::Worn.Shade(float(.82 + .06 * (K % 3))), K * 7.);
    }
    const double Front = -Long + 82.;
    for (int K = -5; K <= 5; ++K)
    {
        const double Y = K * 17.6;
        if (FMath::Abs(Y) < Breadth(Front, 26.) - 6.)
            Board(M, V(Front, Y, Floor + 1.), V(Front, Y, Seat - 3.), Across, 8.4, 1.5, Made::Oak.Shade(float(.95 + .1 * Lot(K, 2.))), K * 3.);
    }
    M.Block(V(Front + 2., 0., 33.), {.6, 13., 1.6}, Made::Iron);
    Hoop(M, V(Front + 3.6, 0., 28.), Ahead, Across, 5., .9, Tau, Made::Iron, 14, 7);
    // The rudder on its two iron pins, and a tiller tied down amidships.
    const auto Blade = [&](double T, double U) {
        const double Z = FMath::Lerp(-50., High + 17., T), Wide = FMath::Lerp(46., 13., FMath::SmoothStep(.25, .75, T));
        return V(-Long - 9. - Wide * U, 0., Z);
    };
    for (int Face : {-1, 1})
        M.Patch(7, 31, [&](int I, int J) -> Mesh::PatchSample {
            const double U = Face > 0 ? I / 6. : 1. - I / 6., T = J / 30.;
            V P = Blade(T, U);
            P.Y = Face * 2.9 * (U > .9 ? .35 : 1.);
            return {P, V(U > .9 ? -.6 : 0., Face, 0.).GetSafeNormal(), Soaked(Mixed(Made::Tarred, Made::Oak, FMath::SmoothStep(-4., 14., P.Z)).Shade(float(Grain(P.Z, U * 6., 51.) * 1.05)), 1. - FMath::SmoothStep(8., 34., P.Z))};
        });
    for (double Z : {-20., 40.})
    {
        M.Block(V(-Long - 21., 0., Z), {17., 3.7, 2.6}, Made::Iron);
        M.Stem(V(-Long - 5., 0., Z - 5.), V(-Long - 5., 0., Z + 6.), 2.2, 2.2, Made::Iron, 10);
        for (int S : {-1, 1})
            for (double X : {-14., -30.})
                Stud(M, V(-Long + X, S * 3.7, Z), V(0., S, 0.), 1.3, Made::Rust);
    }
    Spar(M, [&](double T) { return V(-Long - 17. + 128. * T, 7. * T, High + 17. + 13. * sin(T * 2.3) - 4. * T); }, Across, 3.3, 3.2, Made::Worn.Shade(1.05f), 33.);
    for (int S : {-1, 1})
        Cord(M, [&](double T) { return FMath::Lerp(V(-Long + 84., 5., High + 24.), V(-Long + 60., S * (Beam(-Long + 60.) - 3.), Rail(-Long + 60.) + 5.), T) - Up * (7. * sin(T * UE_DOUBLE_PI)); }, 24, 1.1, Made::Hemp, S);
}

void Boards(Mesh &M)
{
    // The floor. It is worn pale where people stand, and wet where they do not.
    for (int K = -4; K <= 4; ++K)
    {
        const double Y = K * 19.6;
        double Back = -Long + 84., Fore = Long - 60.;
        while (Fore > 0. && Breadth(Fore, Floor) < FMath::Abs(Y) + 12.)
            Fore -= 4.;
        while (Back < 0. && Breadth(Back, Floor) < FMath::Abs(Y) + 12.)
            Back += 4.;
        const int Steps = FMath::Max(4, int((Fore - Back) / 7.));
        M.Patch(7, Steps + 1, [&](int I, int J) -> Mesh::PatchSample {
            static constexpr double Out[] = {-9.1, -9.1, -8., 0., 8., 9.1, 9.1}, Down[] = {-3.6, -1., 0., 0., 0., -1., -3.6};
            const double X = FMath::Lerp(Back, Fore, double(J) / Steps), W = Y + Out[6 - I];
            const double Stood = exp(-(FMath::Square((X - 10.) / 120.) + FMath::Square(W / 46.)));
            const double Wet = FMath::Clamp(1.2 * FMath::SmoothStep(.42, .62, .6 * Noise(X * .021, W * .035) + .4 * Noise(X * .08, W * .09)) + FMath::SmoothStep(50., 95., FMath::Abs(W)) - .5 * Stood, 0., 1.);
            const V N = I < 2 ? V(0., 1., I ? .8 : 0.) : I > 4 ? V(0., -1., I < 6 ? .8 : 0.) : V(0., 0., 1.);
            const double Z = Floor + Down[I] - .5 * Noise(X * .03, K * 9.);
            return {V(X, W, Z), N.GetSafeNormal(), Soaked(Mixed(Made::Oak, Made::Worn, .35 + .6 * Stood).Shade(float(Grain(X, Out[I] * .3 + K * 5., K + 60.) * (I < 2 || I > 4 ? .5 : 1.))), .85 * Wet)};
        });
        for (double X = Back + 14.; X < Fore; X += 62.)
            for (int S : {-1, 1})
                Stud(M, V(X, Y + 5.6 * S, Floor - .2), Up, .95, Made::Rust);
    }
    for (double X = -Long + 98.; X < Long - 80.; X += 62.)
    {
        const double Half = Breadth(X, Floor - 5.);
        M.Block(V(X, 0., Floor - 6.), {4., Half, 2.6}, Made::Oak.Shade(.5f));
    }
}

void Light(Mesh &M, Mesh &Glow, Finish Wax)
{
    // A crook on the bow with an iron lantern on three links.
    const double X = Lantern.X + 26., Y = Lantern.Y + 2.;
    const V Foot(X, Y, Floor), Head(X, Y - 2., Lantern.Z + 38.);
    Hearth::Lathe(M, Foot, Head - Foot, {{6., 0., Made::Oak}, {5.4, 70., Made::Oak.Shade(1.1f)}, {5.8, 70.2, Made::Iron}, {5.8, 76., Made::Iron}, {5.2, 76.2, Made::Oak}, {4.4, 196., Made::Oak.Shade(1.1f)},
                                         {4.9, 196.2, Made::Iron}, {4.9, 203., Made::Iron}, {4.3, 203.2, Made::Oak}, {4.2, 218., Made::Oak}, {3., 222., Made::Iron}, {0., 224., Made::Iron}}, 16, .08);
    const V Hook = Lantern + Up * 34.;
    V Last = Head - Up * 22.;
    for (int I = 1; I <= 14; ++I)
    {
        const double T = I / 14.;
        const V Next = FMath::Lerp(FMath::Lerp(Head - Up * 22., Head + V(-8., 0., 10.), T), FMath::Lerp(Head + V(-8., 0., 10.), Hook, T), T);
        M.Stem(Last, Next, 1.7 - .5 * T, 1.7 - .5 * T, Made::Iron, 8);
        Last = Next;
    }
    Hoop(M, Hook - Up * 2.4, Across, Up, 2.4, .8, Tau * .8, Made::Iron, 12, 6);
    for (int I = 0; I < 3; ++I)
        Hoop(M, Hook - Up * (6. + 4. * I), I % 2 ? Across : Ahead, Up, 2.5, .6, Tau, Made::Iron, 12, 6);
    const V L = Lantern;
    Hearth::Lathe(M, L - Up * 14., Up, {{0., 0., Made::Iron}, {8.6, 0., Made::Iron}, {10.2, 1.4, Made::Bronze}, {10.2, 3., Made::Bronze}, {8., 3.6, Made::Iron}, {0., 3.7, Made::Iron}}, 18);
    Hearth::Lathe(M, L + Up * 9., Up, {{8., 0., Made::Iron}, {11.6, .4, Made::Bronze}, {11.2, 2., Made::Bronze}, {5., 7.6, Made::Bronze.Shade(1.1f)}, {5., 9.4, Made::Iron}, {6.2, 9.8, Made::Bronze}, {2.4, 13.2, Made::Bronze}, {0., 14., Made::Bronze}}, 18);
    for (int I = 0; I < 6; ++I)
    {
        const V Out(8.6 * cos(I * Tau / 6.), 8.6 * sin(I * Tau / 6.), 0.);
        M.Stem(L + Out - Up * 11., L + Out + Up * 10., .75, .75, Made::Iron, 6);
    }
    for (double Z : {-4., 3.})
        Hoop(M, L + Up * Z, Up, Ahead, 8.9, .5, Tau, Made::Iron, 24, 5);
    M.Stem(L - Up * 11., L - Up * 5., 3.2, 3., Wax, 12);
    Glow.Oval(L - Up * .4, V(3.1, 3.1, 7.6), Finish(0xffb347, .8, 0., 7.), 10, true);
    Glow.Oval(L - Up * 2., V(1.6, 1.6, 4.), Finish(0xfff0b0, .8, 0., 11.), 8, true);
}

void Cargo(Mesh &M, Finish Cork, Finish Pool)
{
    // A coil of heavy rope, laid turn on turn.
    const V Coil(-196., 46., Floor);
    for (int Layer = 0; Layer < 4; ++Layer)
        Cord(M, [&](double T) { const double A = T * Tau * 3. + Layer, R = 26. - 5.6 * (Layer % 2 ? 1. - T : T) * 2.; return Coil + V(R * cos(A), R * sin(A), 2.6 + 4.7 * Layer); }, 96, 2.5, Made::Hemp.Shade(float(.86 + .07 * Layer)), Layer);
    Cord(M, [&](double T) { return Coil + V(26. + 46. * T, 2. + 26. * sin(T * 2.6), 2.4 + 14. * FMath::Square(1. - T)); }, 40, 2.5, Made::Hemp, 7.);
    // The tackle chest, with iron at its corners.
    const V Box(-262., -36., Floor);
    const FRotator Turn(0., 7., 0.);
    const auto In = [&](double X, double Y, double Z) { return Box + Turn.RotateVector(V(X, Y, Z)); };
    for (int K = 0; K < 3; ++K)
    {
        const double Z = 6.2 + 11.6 * K;
        for (int S : {-1, 1})
        {
            Board(M, In(S * 25., -40., Z), In(S * 25., 40., Z), Up, 5.6, 1.6, Made::Oak.Shade(float(.9 + .1 * Lot(K, S))), K + 5. * S);
            Board(M, In(-24., S * 40., Z), In(24., S * 40., Z), Up, 5.6, 1.6, Made::Oak.Shade(float(.9 + .1 * Lot(K, S + 4.))), K + 9. * S);
        }
    }
    for (int K = 0; K < 5; ++K)
    {
        const double A = (K - 2.) * .42;
        Board(M, In(29. * sin(A), -42., 17. + 23. * cos(A)), In(29. * sin(A), 42., 17. + 23. * cos(A)), Turn.RotateVector(V(cos(A), 0., -sin(A))), 6.4, 1.6, Made::Oak.Shade(float(1.02 + .08 * (K % 2))), K * 5.);
    }
    for (double Y : {-26., 26.})
    {
        Spar(M, [&](double T) { const double A = (T - .5) * 2.1; return In(30.8 * sin(A), Y, 17. + 25. * cos(A)); }, Turn.RotateVector(Across), 2.6, .6, Made::Iron, Y);
        for (int S : {-1, 1})
            Board(M, In(S * 27.4, Y, 0.), In(S * 27.4, Y, 32.), Turn.RotateVector(Across), 2.6, .6, Made::Iron, Y);
        for (int I = -3; I <= 3; ++I)
            Stud(M, In(31.4 * sin(I * .3), Y, 17. + 25.6 * cos(I * .3)), Turn.RotateVector(V(sin(I * .3), 0., cos(I * .3))), 1., Made::Rust);
    }
    M.Block(In(28.6, 0., 27.), {1.2, 6., 7.}, Made::Bronze, Turn);
    Hoop(M, In(30.4, 0., 22.), Turn.RotateVector(Ahead), Turn.RotateVector(Across), 3.6, .9, Tau, Made::Iron, 14, 6);
    // A bailing bucket on its rope.
    const V Pail(-172., -58., Floor);
    const Finish Lip = Made::Oak.Shade(.6f);
    Hearth::Lathe(M, Pail, Up,
                  {{12.4, 0., Made::Oak}, {13.3, 4., Made::Worn.Shade(.8f)}, {13.9, 4.2, Made::Iron},
                   {14.3, 7., Made::Iron}, {13.8, 7.2, Made::Worn.Shade(.8f)}, {15.4, 22., Made::Worn.Shade(.86f)},
                   {16., 22.2, Made::Iron}, {16.3, 25., Made::Iron}, {15.8, 25.2, Made::Worn},
                   {16.4, 31., Made::Worn}, {14.6, 31., Made::Worn}, {13.4, 19., Lip}}, 20, .16);
    // The last ring closes on one point. Give the water its own rim or
    // both outer corners vote for the wood on every triangle of the cap.
    const Finish Edge = Pool.Kind == Meadow::Grain::Water ? Lip.As(Meadow::Grain::Water) : Lip;
    Hearth::Lathe(M, Pail, Up, {{13.4, 19., Edge}, {0., 19., Pool}}, 20, .16);
    Cord(M, [&](double T) { const double A = T * UE_DOUBLE_PI; return Pail + V(6. * sin(A), -16.5 * cos(A), 29. + 13. * sin(A)); }, 24, 1., Made::Hemp);
    // A net dries over the rail with its floats of cork.
    const auto Net = [&](double U, double W) {
        const double X = -238. + 104. * U, Top = Rail(X) + 8.5, S = W * 74. - 26.;
        const double In_ = Beam(X) - 4.;
        const V Over = S < 0. ? V(X, In_ + 9. - 3. * exp(S * .2), Top + S) : S < 10. ? V(X, In_ + 8. - 1.8 * S, Top + 1.6) : V(X, In_ - 11. - 3. * sin(X * .1), Top - (S - 10.));
        return Over + V(3. * sin(W * 7. + U * 9.), 0., 1.6 * sin(U * 13. + W * 3.));
    };
    for (int I = 0; I <= 17; ++I)
        for (int S : {-1, 1})
        {
            V From = Net(FMath::Clamp(I / 17., 0., 1.), 0.);
            for (int J = 1; J <= 12; ++J)
            {
                const double U = I / 17. + S * (J % 2) * .029;
                const V Next = Net(FMath::Clamp(U, 0., 1.), J / 12.);
                M.Stem(From, Next, .42, .42, Made::Hemp.Shade(float(.6 + .2 * Lot(I, J))), 4);
                From = Next;
            }
        }
    for (double W : {0., 1.})
        Cord(M, [&](double T) { return Net(T, W); }, 30, .9, Made::Hemp, W);
    for (int I = 0; I < 7; ++I)
        M.Oval(Net((I + .5) / 7., 0.) - Up * 1.5, V(4.2, 3.6, 3.6), Cork.Shade(float(.8 + .3 * Lot(I, 5.))), 9, true);
    // A boat hook under the other rail.
    const V Butt(-250., -Breadth(-250., 74.) + 9., 74.), Head(70., -Breadth(70., 72.) + 9., 72.);
    M.Stem(Butt, Head, 2., 1.8, Made::Worn.Shade(.85f), 10);
    M.Stem(Head, Head + Ahead * 19., 2.4, .3, Made::Iron, 8);
    Hoop(M, Head + V(9., 0., 5.4), Across, V(0., 0., -1.), 5.4, 1., 3.6, Made::Iron, 12, 6);
}
} // namespace

double Beam(double X)
{
    const double S = X / Long;
    return Big * (S > 0. ? 106. * FMath::Pow(FMath::Max(0., 1. - FMath::Pow(FMath::Min(S, 1.), 2.5)), .74) : 106. * (1. - .36 * FMath::Pow(-S, 2.2)));
}
double Rail(double X)
{
    const double S = X / Long;
    return Big * (58. + (S > 0. ? 46. : 20.) * S * S);
}
double Breadth(double X, double Z)
{
    return Skin(X, Rung(X, Z), 3.).Y;
}
double Inside(V Local)
{
    if (FMath::Abs(Local.X) > Long)
        return -1000.;
    // The width at the waterline.
    return FMath::Min(Beam(Local.X) * .9 - FMath::Abs(Local.Y), Long - 4. - FMath::Abs(Local.X));
}

namespace
{
void Hull(Mesh &M)
{
    for (int Side : {-1, 1})
    {
        Planks(M, Side);
        Frame(M, Side);
    }
    Stern(M);
    Bow(M);
    Boards(M);
    Bench(M, -164. * Big, 26., 3.);
    Bench(M, ForeSeat, 26., 8.);
    // The ordinary rod sits in a bronze cup on the forward thwart.
    Hearth::Lathe(M, RodRest, Up, {{9., 0., Made::Bronze}, {9., 2., Made::Bronze}, {7., 3., Made::Iron}, {7., 9., Made::Iron}, {7.4, 10., Made::Bronze}, {5.8, 10., Made::Bronze}, {5.8, 2., Made::Tarred}, {0., 2., Made::Tarred}}, 18);
}

void Wash(Mesh &M, double Level, double Tilt, double Heel, double Clock, Finish Surface)
{
    constexpr int Columns = 54, Rows = 15;
    const auto Wave = [&](double X, double Y) {
        return .8 * sin(X * .045 - Clock * 3.1) * cos(Y * .05 + Clock * 1.7) * .7 + .4 * sin(X * .13 + Y * .09 + Clock * 5.3);
    };
    M.Patch(Columns, Rows, [&](int I, int J) -> Mesh::PatchSample {
        const double X = FMath::Lerp(-Long + 85., Long - 70., I / (Columns - 1.));
        const double Flat = Floor + Level + Tilt * X * .01;
        const double Half = Breadth(X, FMath::Clamp(Flat, -20., 40.)) + 1., Y = Half * (2. * J / (Rows - 1.) - 1.);
        const double Z = Flat + Heel * Y * .01 + Wave(X, Y);
        const V N(-(Wave(X + 1., Y) - Wave(X - 1., Y)) * .5 - Tilt * .01, -(Wave(X, Y + 1.) - Wave(X, Y - 1.)) * .5 - Heel * .01, 1.);
        // Froth gathers where it runs up the planks.
        const double Froth = FMath::SmoothStep(.86, 1., FMath::Abs(Y) / Half) * FMath::SmoothStep(.4, .7, Noise(X * .09 + Clock * .4, Y * .1));
        return {V(X, Y, Z), N.GetSafeNormal(), Mixed(Surface, Finish(0xaab4ae, .6), .55 * Froth)};
    });
}
} // namespace

void Build(Mesh &M, Mesh &Glow)
{
    Hull(M);
    Light(M, Glow, Made::Tallow);
    Cargo(M, Made::Cork, Finish(0x1c2a28, .05));
}

void Bilge(Mesh &M, double Level, double Tilt, double Heel, double Clock)
{
    Wash(M, Level, Tilt, Heel, Clock, Finish(0x16231f, .05));
}

void BuildEncounter(Mesh &Boat)
{
    // The landing uses the original finishes above. Here the small wax
    // candle uses the same fine ivory grain as the candles in the tombs.
    Hull(Boat);
    auto Wax = Made::Tallow.As(Meadow::Grain::Bone);
    Wax.Roughness = Made::Tallow.Roughness;
    Light(Boat, Boat, Wax);
    // The cork floats are only eight centimetres long.
    auto Cork = Made::Cork.As(Meadow::Grain::Bark);
    Cork.RepeatScale = .125f;
    Cork.Roughness = Made::Cork.Roughness;
    Cargo(Boat, Cork, Finish(0x1c2a28, .05).As(Meadow::Grain::Water));
    Wash(Boat, -1.4, -.6, 1.3, 0., Finish(0x16231f, .05).As(Meadow::Grain::Water));
}
} // namespace Skiff
} // namespace Cinema

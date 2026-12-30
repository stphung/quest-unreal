#include "Tackle.h"
#include "HavenKit.h"
#include "Shipwright.h"

namespace Cinema::Tackle
{
using namespace Shipwright;
namespace
{
constexpr double Round = 17., Cheek = 29.; // The drum without its chain, and the side plates.

// A forged bar with worn edges.
void Bar(Mesh &M, V From, V To, V Over, double A, double B, Finish Dye = Made::Iron)
{
    Board(M, From, To, Over, A, B, Dye, 3.);
}
void Bolt(Mesh &M, V P, V Out, double R)
{
    Hearth::Lathe(M, P, Out, {{R * 1.7, 0., Made::Iron}, {R * 1.7, R * .3, Made::Iron}, {R, R * .32, Made::Iron}, {R, R * 1.1, Made::Steel.Shade(.7f)}, {R * .7, R * 1.35, Made::Steel.Shade(.8f)}, {0., R * 1.4, Made::Steel.Shade(.8f)}}, 6);
}
// A flat plate with an outline, as thick as Half on either side of Y.
template <typename Edge> void Plate(Mesh &M, Edge At, int Steps, double Y, double Half, Finish Dye, double Key)
{
    V Middle(0., 0., 0.);
    for (int I = 0; I < Steps; ++I)
        Middle += At(double(I) / Steps) / Steps;
    for (int S : {-1, 1})
        M.Patch(Steps + 1, 4, [&](int I, int J) -> Mesh::PatchSample {
            const double T = double(S > 0 ? I : Steps - I) / Steps;
            const V P = FMath::Lerp(Middle, At(FMath::Frac(T)), J == 3 ? 1. : J == 2 ? .965 : .55 * J);
            return {V(P.X, Y + S * (J == 3 ? Half * .7 : Half), P.Z), V(0., S, 0.), Dye.Shade(float(Grain(P.Z, P.X * .3, Key + S) * (J == 3 ? .8 : 1.)))};
        });
    M.Patch(Steps + 1, 2, [&](int I, int J) -> Mesh::PatchSample {
        const double T = FMath::Frac(double(I) / Steps);
        const V P = At(T), D = At(FMath::Frac(T + .004)) - At(FMath::Frac(T + .996));
        return {V(P.X, Y + (J ? Half : -Half) * .7, P.Z), (D ^ Across).GetSafeNormal() * -1., Dye.Shade(float(1.15 * Grain(T * 200., J, Key)))};
    });
}
// One link: two half circles joined by straight sides. Flat is its broad side.
void Link(Mesh &M, V P, V Along, V Flat, double Half, double Side, double Thick, Finish Dye, int Rounds, int Sides)
{
    const V N = Along ^ Flat;
    M.Patch(Sides + 1, Rounds + 1, [&](int I, int J) -> Mesh::PatchSample {
        // Duplicate the two tangencies to give each straight a proper end.
        const int Halfway = Rounds / 2;
        const double Sign = J < Halfway ? 1. : -1.;
        const double A = UE_DOUBLE_PI * ((J % Halfway) / (Halfway - 1.) + (J >= Halfway && J < Rounds ? 1. : 0.));
        const double C = cos(A), S = sin(A), U = Tau * I / Sides;
        const V Mid = P + Along * (S * Side + (J == Rounds ? 1. : Sign) * (Half - Side)) + Flat * (C * Side);
        const V Out = Along * S + Flat * C, Face = Out * cos(U) + N * sin(U);
        // Worn bright where it bears on the next one.
        return {Mid + Face * Thick, Face, Mixed(Dye, Made::Steel, .55 * FMath::Square(S) * FMath::Max(0., -cos(U)))};
    });
}
constexpr double Pitch = 11.5;
template <typename Way> void Links(Mesh &M, Way At, double Tall, double Fed, double Fine)
{
    const double First = Pitch - FMath::Fmod(FMath::Fmod(Fed, 2. * Pitch) + 2. * Pitch, 2. * Pitch);
    const int Rounds = Fine > .6 ? 16 : 8, Sides = Fine > .6 ? 8 : 4;
    for (int I = 0;; ++I)
    {
        const double D = First + I * Pitch;
        if (D > Tall - Pitch * .3)
            break;
        if (D < Pitch * .3)
            continue;
        const V P = At(D / Tall), Along = (At(FMath::Min(1., (D + 3.) / Tall)) - At(FMath::Max(0., (D - 3.) / Tall))).GetSafeNormal();
        V A = V::VectorPlaneProject(Across, Along).GetSafeNormal(), B = Along ^ A;
        if (A.IsNearlyZero())
            Along.FindBestAxisVectors(A, B);
        const double Turn = (I % 2 ? .25 : 0.) * Tau + .35 + .22 * (Lot(I, 3.) - .5);
        Link(M, P, Along, A * cos(Turn) + B * sin(Turn), 7.6, 4.1, 1.55, Mixed(Made::Iron, Made::Rust, .5 * Lot(I % 13, 7.)), Rounds, Sides);
    }
}
} // namespace

void Step(Mesh &M)
{
    // Two heavy oak beams from rib to rib, iron over the ends, and a ring on top.
    for (int S : {-1, 1})
    {
        const double X = 27. * S, Half = Skiff::Breadth(Foot.X + X, Skiff::Floor + 5.) - 5.;
        Board(M, V(X, -Half, 5.), V(X, Half, 5.), Ahead, 11., 5.2, Made::Oak.Shade(1.08f), 4. + S, .3);
        for (int E : {-1, 1})
        {
            for (double Y : {Half - 26., 58.})
            {
                Bar(M, V(X - 12., E * Y, 10.6), V(X + 12., E * Y, 10.6), Across, 3.6, .6);
                for (int K : {-1, 1})
                    Bar(M, V(X + 11.5 * K, E * Y, 0.), V(X + 11.5 * K, E * Y, 10.8), Across, 3.6, .6);
                Bolt(M, V(X, E * Y, 11.), Up, 1.9);
            }
        }
    }
    for (int E : {-1, 1})
        Board(M, V(-46., 37. * E, 5.), V(46., 37. * E, 5.), Across, 7., 4., Made::Oak.Shade(.95f), 9. + E, .3);
    Hearth::Lathe(M, V(0., 0., 9.), Up, {{47., 0., Made::Iron}, {48., 1., Made::Iron}, {48., 4., Made::Iron}, {46., 5., Made::Steel.Shade(.7f)}, {33., 5., Made::Steel.Shade(.6f)}, {32., 4., Made::Iron}, {0., 4., Made::Iron}}, 48, .06);
    for (int I = 0; I < 12; ++I)
        Bolt(M, V(43.5 * cos((I + .5) * Tau / 12.), 43.5 * sin((I + .5) * Tau / 12.), 13.6), Up, 1.3);
}

void Carriage(Mesh &M)
{
    Hearth::Lathe(M, V(0., 0., -1.2), Up, {{38., 0., Made::Iron}, {39., .8, Made::Iron.Shade(1.2f)}, {39., 3., Made::Iron}, {37., 4., Made::Iron.Shade(1.2f)}, {0., 4., Made::Iron}}, 48, .06);
    // The side plates, of oak in a frame of iron.
    const auto Shape = [](double T) {
        static const V P[] = {V(-33., 0., 3.), V(39., 0., 3.), V(41., 0., 34.), V(35., 0., 66.), V(22., 0., 73.), V(9., 0., 72.), V(6., 0., 86.), V(-4., 0., 90.), V(-15., 0., 86.), V(-21., 0., 64.), V(-28., 0., 34.)};
        constexpr int N = UE_ARRAY_COUNT(P);
        const double At = T * N;
        const int I = int(At) % N;
        return FMath::Lerp(P[I], P[(I + 1) % N], At - floor(At));
    };
    for (int S : {-1, 1})
    {
        const double Y = Cheek * S;
        Plate(M, Shape, 66, Y, 3.4, Made::Oak.Shade(1.05f), 5. + S);
        // Straps along the edge, over both bearings and across the foot.
        Spar(M, [&](double T) { return Shape(FMath::Lerp(.095, .995, T)) + V(0., Y, 0.); }, Across, 4.3, .7, Made::Iron, 3. + S);
        for (int I = 0; I < 15; ++I)
        {
            const V P = Shape(FMath::Lerp(.12, .97, I / 14.));
            Stud(M, FMath::Lerp(P, V(2., 0., 42.), .09) + V(0., Y + 3.4 * S, 0.), Across * S, 1.3, I % 4 == 1 ? Made::Rust : Made::Steel.Shade(.6f), 8);
        }
        Bar(M, V(-30., Y + 3.9 * S, 9.), V(38., Y + 3.9 * S, 9.), Up, 4., .7);
        for (const V &At : {Axle, Pin})
            Hearth::Lathe(M, At + V(0., Y + 2. * S, 0.), Across * S, {{10., 0., Made::Iron}, {10., 2.6, Made::Iron.Shade(1.2f)}, {8., 3.4, Made::Iron}, {6.4, 3.4, Made::Bronze.Shade(.8f)}, {6.4, 5., Made::Bronze}, {0., 5.2, Made::Bronze.Shade(.7f)}}, 24, .05);
        for (double X : {-26., 4., 33.})
            Bolt(M, V(X, Y + 4.6 * S, 9.), Across * S, 1.7);
    }
    // Bars that hold the plates apart. The rod comes down on the front one.
    Hearth::Lathe(M, V(-27., -Cheek, 20.), Across, {{3., 0., Made::Iron}, {3., Cheek * 2., Made::Iron}}, 14);
    Hearth::Lathe(M, V(33., -Cheek, 12.), Across, {{3., 0., Made::Iron}, {3., Cheek * 2., Made::Iron}}, 14);
    // The rest: two forged arms forward to a padded saddle.
    const V Dir(cos(FMath::DegreesToRadians(Ready)), 0., sin(FMath::DegreesToRadians(Ready)));
    const V Saddle = Pin + Dir * 47. + (Dir ^ Across) * 14.5;
    for (int S : {-1, 1})
    {
        Spar(M, [&](double T) { return FMath::Lerp(FMath::Lerp(V(40., S * Cheek, 30.), V(62., S * 26., 52.), T), FMath::Lerp(V(62., S * 26., 52.), Saddle + V(0., S * 15., 0.), T), T); }, Across, 2.6, 3.4, Made::Iron, 13. + S);
        Bolt(M, V(40., S * (Cheek + 3.), 31.), Across * S, 1.8);
    }
    Hearth::Lathe(M, Saddle - Across * 19., Across, {{3.4, 0., Made::Iron}, {4., .6, Made::Iron}, {4., 6., Made::Iron}, {4.6, 6.2, Made::Leather}, {4.2, 19., Made::Leather.Shade(.8f)}, {4.6, 31.8, Made::Leather}, {4., 32., Made::Iron}, {4., 37.4, Made::Iron}, {3.4, 38., Made::Iron}}, 18);
    // The pawl that falls into the teeth, and the shoe of the brake.
    Bar(M, V(-23., Wide - 1., 40.), Axle + V(-20., Wide - 1., -10.), Across, 1.8, 2.2, Made::Steel.Shade(.7f));
    Hearth::Lathe(M, V(-24., Wide - 6., 39.), Across, {{2.6, 0., Made::Iron}, {2.6, 12., Made::Iron}, {0., 12.1, Made::Iron}}, 12);
    Spar(M, [&](double T) { const double A = FMath::Lerp(.1, 3.9, T); return Axle + V(cos(A) * 26.6, -Wide + 1., sin(A) * 26.6 * -1.); }, Across, 3., .7, Made::Rust.Shade(.8f), 6.);
    Bar(M, Axle + V(26., -Wide + 1., -3.), V(36., -Wide + 1., 44.), Across, 2., 1.3);
}

void Drum(Mesh &M)
{
    // Turned from one oak log. The chain lies on it in rounds.
    Hearth::Lathe(M, V(0., -Cheek - 10., 0.), Across, {{3.6, 0., Made::Steel.Shade(.6f)}, {4.2, .8, Made::Steel.Shade(.7f)}, {4.2, Cheek * 2. + 19., Made::Steel.Shade(.7f)}, {3.6, Cheek * 2. + 20., Made::Steel.Shade(.6f)}, {0., Cheek * 2. + 20., Made::Steel.Shade(.5f)}}, 18);
    Hearth::Lathe(M, V(0., -Wide, 0.), Across, {{Round, 0., Made::Oak}, {Round, Wide * 2., Made::Oak}}, 30, .14);
    // A brake wheel on the right and a toothed wheel on the left.
    Hearth::Lathe(M, V(0., -Wide - 3., 0.), Across, {{0., 0., Made::Iron}, {24., 0., Made::Iron}, {25.6, .5, Made::Steel.Shade(.8f)}, {25.6, 6., Made::Steel.Shade(.9f)}, {24., 6.6, Made::Iron}, {0., 6.6, Made::Iron}}, 44);
    constexpr int Teeth = 26;
    const auto Tooth = [](double T) {
        // Steep on one side, so that the pawl holds it one way only.
        const double At = T * Teeth, F = At - floor(At), R = F < .12 ? FMath::Lerp(23.6, 28.4, F / .12) : FMath::Lerp(28.4, 23.6, (F - .12) / .88);
        return V(cos(T * Tau) * R, 0., sin(T * Tau) * R);
    };
    Plate(M, Tooth, Teeth * 6, Wide - .2, 2.6, Made::Iron.Shade(1.25f), 3.);
    for (int S : {-1, 1})
        for (int I = 0; I < 6; ++I)
        {
            const double A = I * Tau / 6. + .3;
            const V Out(cos(A), 0., sin(A));
            Bolt(M, Out * 19.5 + Across * (S * (Wide + 2.8)), Across * S, 1.5);
            Bar(M, Out * 5. + Across * (S * (Wide + 3.)), Out * 17. + Across * (S * (Wide + 3.)), Across, .7, 2.2);
        }
    // The chain that is wound on it, two deep.
    for (int Layer = 0; Layer < 2; ++Layer)
    {
        const double R = Round + 3.6 + 5.6 * Layer, Half = Wide - 5.;
        constexpr double Turns = 4.;
        Links(M, [&](double T) { const double A = T * Turns * Tau; return V(cos(A) * R, FMath::Lerp(-Half, Half, Layer ? 1. - T : T), sin(A) * R); }, Turns * Tau * R, 3. * Layer, .3);
    }
}

void Lever(Mesh &M)
{
    // Two bent arms outside the plates and a bar between them for two hands.
    const double Out = Cheek + 11.;
    for (int S : {-1, 1})
    {
        Spar(M, [&](double T) { return V(3. * sin(T * UE_DOUBLE_PI), S * (Out - 1. * T), FMath::Lerp(-9., Arm, T)); }, Across, 1.9, 3.1, Made::Iron.Shade(1.1f), 3. + S);
        Hearth::Lathe(M, V(0., S * (Out - 4.), 0.), Across * S, {{7.4, 0., Made::Iron}, {7.8, .8, Made::Iron}, {7.8, 7., Made::Iron}, {6.6, 8., Made::Iron}, {4., 8., Made::Steel.Shade(.7f)}, {4., 9.6, Made::Steel}, {0., 9.8, Made::Steel.Shade(.8f)}}, 20);
        Hearth::Lathe(M, V(0., S * (Out - 5.), Arm), Across * S, {{3.6, 0., Made::Iron}, {4.4, 1., Made::Iron}, {4.4, 8., Made::Iron}, {3., 9., Made::Iron}, {0., 9.3, Made::Iron}}, 16);
    }
    Hearth::Lathe(M, V(0., -Out, Arm), Across, {{2.5, 0., Made::Oak}, {2.5, 7., Made::Oak}, {3., 7.2, Made::Leather}, {3.1, 22., Made::Leather.Shade(1.2f)}, {3., 32., Made::Leather}, {2.5, 32.2, Made::Worn.Shade(.8f)}, {2.7, Out, Made::Worn.Shade(.9f)},
                                                 {2.5, 2. * Out - 32.2, Made::Worn.Shade(.8f)}, {3., 2. * Out - 32., Made::Leather}, {3.1, 2. * Out - 22., Made::Leather.Shade(1.2f)}, {3., 2. * Out - 7.2, Made::Leather}, {2.5, 2. * Out - 7., Made::Oak}, {2.5, 2. * Out, Made::Oak}}, 16, .08);
    for (int S : {-1, 1})
        Cord(M, [&](double T) { const double A = T * Tau * 7.; return V(3.2 * cos(A), S * (Out - 8. - 23. * T), Arm + 3.2 * sin(A)); }, 120, .5, Made::Hemp, S);
}

void Hook(Mesh &M)
{
    // A harpoon as long as an arm: a ring, a shank with rope, and a broad point
    // with two barbs that fold out behind it.
    Hoop(M, V(0., 0., 0.), Across, Ahead, 6., 1.7, Tau, Made::Iron, 24, 10);
    Hearth::Lathe(M, V(5., 0., 0.), Ahead, {{2.4, 0., Made::Iron}, {3.8, 2., Made::Iron}, {3.8, 6., Made::Iron}, {2.6, 8., Made::Steel.Shade(.7f)}, {2.3, 48., Made::Steel.Shade(.7f)}, {3.6, 50., Made::Iron}, {3.6, 56., Made::Iron}, {2.2, 58., Made::Steel.Shade(.8f)}, {1.6, 84., Made::Steel}}, 14, .05);
    Cord(M, [&](double T) { const double A = T * Tau * 9.; return V(17. + 24. * T, 2.9 * cos(A), 2.9 * sin(A)); }, 170, 1.1, Made::Hemp);
    for (int S : {-1, 1})
    {
        // The blade is a flat diamond, ground on both faces.
        const V Tip(104., 0., 0.), Back(66., 0., 0.), Edge(74., 0., 10.5 * S);
        for (int Face : {-1, 1})
        {
            const V Ridge(78., 2.6 * Face, 0.);
            M.Tri(Tip, Edge, Ridge, Made::Steel, V(0., Face, 0.));
            M.Tri(Edge, Back, Ridge, Made::Steel.Shade(.8f), V(0., Face, 0.));
        }
        M.HornCurve(V(62., 0., 0.), V(58., 0., 15. * S), V(37., 0., 21. * S), 2.7, Made::Steel.Shade(.75f));
        M.HornCurve(V(60., 0., 0.), V(56., 14. * S, 0.), V(38., 18. * S, 0.), 2.4, Made::Steel.Shade(.75f));
    }
}

Bend::Bend(double Rise, double Load, V Pull)
{
    const double A = FMath::DegreesToRadians(Rise);
    const V First(cos(A), 0., sin(A));
    V P = Pin;
    for (int I = 0; I <= Steps; ++I)
    {
        const double T = double(I) / Steps;
        // It gives more and more toward the tip.
        const V To = (Pull - P).GetSafeNormal(), Turn = First ^ To;
        const double Whole = FMath::Atan2(Turn.Size(), First | To), Give = FMath::Min(.92 * Whole, 1.32 * Load) * FMath::Pow(T, 1.7);
        const V Way = Turn.Size() < 1.e-4 ? First : FQuat(Turn.GetSafeNormal(), Give).RotateVector(First);
        if (I)
            P += (Way + Along[I - 1]).GetSafeNormal() * (Long / Steps);
        At[I] = P;
        Along[I] = Way;
        // Transport the ring side through the bend, even on a sideways pull.
        Over[I] = I ? V::VectorPlaneProject(Over[I - 1], Way).GetSafeNormal() : First ^ Across;
    }
    Tip = At[Steps] + Along[Steps] * 9. + Over[Steps] * 8.;
}
V Bend::Place(double T, double Off) const
{
    const double S = FMath::Clamp(T, 0., 1.) * Steps;
    const int I = FMath::Min(int(S), Steps - 1);
    return FMath::Lerp(At[I], At[I + 1], S - I) + FMath::Lerp(Over[I], Over[I + 1], S - I) * Off;
}

namespace
{
double Girth(double T)
{
    return FMath::Lerp(10.4, 3.3, FMath::Pow(T, .85));
}
} // namespace

void Rod(Mesh &M, const Bend &B)
{
    // Staves of ash and dark horn glued around a core. Seams run up its length.
    constexpr int Sides = 24, Rows = 97;
    M.Patch(Sides + 1, Rows, [&](int I, int J) -> Mesh::PatchSample {
        const double T = J / (Rows - 1.), S = T * Bend::Steps;
        const int K = FMath::Min(int(S), Bend::Steps - 1);
        const V Along = FMath::Lerp(B.Along[K], B.Along[K + 1], S - K).GetSafeNormal(), Over = V::VectorPlaneProject(FMath::Lerp(B.Over[K], B.Over[K + 1], S - K), Along).GetSafeNormal();
        const double A = Tau * I / Sides;
        const int Stave = (I % Sides) / 4;
        const V Out = Over * cos(A) + (Along ^ Over) * sin(A);
        Finish Dye = Stave % 2 ? Made::Oak.Shade(.62f) : Made::Worn.Shade(.8f);
        Dye.Roughness = .42f;
        return {B.Place(T) + Out * Girth(T), Out, Dye.Shade(float(Grain(T * Long, Stave * 5. + (I % 4) * .6, Stave) * ((I % 4) ? 1. : .5)))};
    });
    const auto About = [&](double T, double Half, double R, Finish Dye, double Edge = .8) {
        const V P = B.Place(T), Way = (B.Place(FMath::Min(1., T + .01)) - B.Place(T - .01)).GetSafeNormal();
        const double G = Girth(T);
        Hearth::Lathe(M, P - Way * Half, Way, {{G, 0., Dye.Shade(.8f)}, {G + R, Edge, Dye.Shade(1.15f)}, {G + R, 2. * Half - Edge, Dye}, {G, 2. * Half, Dye.Shade(.8f)}}, 24, .04);
    };
    // The socket it stands in, with its pin.
    {
        const V Way = B.Along[0];
        Hearth::Lathe(M, B.At[0] - Way * 15., Way, {{0., 0., Made::Iron}, {11., 0., Made::Iron}, {13.4, 2.4, Made::Iron.Shade(1.2f)}, {13.4, 9., Made::Iron}, {14.6, 9.6, Made::Iron.Shade(1.2f)}, {14.6, 20., Made::Iron}, {13.2, 20.6, Made::Iron}, {12.8, 66., Made::Iron}, {14., 66.6, Made::Iron.Shade(1.2f)}, {14., 72., Made::Iron}, {11., 73., Made::Iron}, {10., 73., Made::Tarred}}, 30, .05);
        Hearth::Lathe(M, B.At[0] - Across * (Cheek + 3.), Across, {{5., 0., Made::Steel.Shade(.7f)}, {5., 2. * Cheek + 6., Made::Steel.Shade(.7f)}}, 18);
        for (int I = 0; I < 8; ++I)
            for (double H : {5.2, 69.})
            {
                const double A = I * Tau / 8.;
                const V Out = B.Over[0] * cos(A) + Across * sin(A);
                Stud(M, B.At[0] + Way * (H - (H < 9. ? 5. : 15.)) + Out * (H < 9. ? 14.5 : 13.9), Out, 1.5, Made::Steel.Shade(.7f), 8);
            }
    }
    for (double T : {.24, .43, .61, .77, .9})
    {
        // An iron band, rope beside it, and the ring that the chain runs through.
        About(T, 4.2, 1.1, Made::Iron);
        const double G = Girth(T);
        const V Way = (B.Place(T + .01) - B.Place(T - .01)).GetSafeNormal(), Over = V::VectorPlaneProject(B.Place(T, 1.) - B.Place(T), Way).GetSafeNormal(), Side = Way ^ Over;
        for (int E : {-1, 1})
            Cord(M, [&](double U) { const double A = U * Tau * 6., H = T + E * (.011 + .02 * U); const V P = B.Place(H); return P + (Over * cos(A) + Side * sin(A)) * (Girth(H) + .5); }, 96, .85, Made::Hemp.Shade(.8f), T * 9. + E);
        const double Ring = 6.4;
        for (int E : {-1, 1})
            M.Stem(B.Place(T) + Over * (G * .7) + Side * (E * G * .6), B.Place(T, G + 3.) + Side * (E * Ring * .72), 1.6, 1.4, Made::Iron, 8);
        Hoop(M, B.Place(T, G + 8.4), Way, Over, Ring, 1.3, Tau, Made::Steel.Shade(.7f), 22, 8);
    }
    // The tip: a fork with a wheel for the chain.
    About(.985, 6., .9, Made::Iron);
    const V Way = B.Along[Bend::Steps], Over = V::VectorPlaneProject(B.Over[Bend::Steps], Way).GetSafeNormal(), Side = Way ^ Over, End = B.At[Bend::Steps];
    for (int E : {-1, 1})
        Bar(M, End - Way * 5. + Side * (4.4 * E), End + Way * 14. + Side * (4.4 * E) + Over * 2., Side, .8, 3.2, Made::Iron.Shade(1.1f));
    const V Hub = End + Way * 9. + Over * 2.;
    Hearth::Lathe(M, Hub - Side * 3.4, Side, {{0., 0., Made::Bronze}, {8., 0., Made::Bronze}, {8., 1., Made::Bronze}, {5.4, 2.6, Made::Bronze.Shade(1.2f)}, {5.4, 4.2, Made::Bronze.Shade(1.2f)}, {8., 5.8, Made::Bronze}, {8., 6.8, Made::Bronze}, {0., 6.8, Made::Bronze}}, 26);
    Hearth::Lathe(M, Hub - Side * 6.4, Side, {{0., 0., Made::Steel}, {2.2, 0., Made::Steel}, {2.2, 12.8, Made::Steel}, {0., 12.8, Made::Steel}}, 12);
}

// Space links by distance over the curve. Otherwise a loose chain opens
// gaps at its ends and piles its links up in the middle.
static void Run(Mesh &M, const TArray<V> &Way, double Fed, double Fine)
{
    double Tall = 0.;
    TArray<double> Far;
    Far.Add(0.);
    for (int I = 1; I < Way.Num(); ++I)
        Far.Add(Tall += (Way[I] - Way[I - 1]).Size());
    if (Tall < Pitch)
        return;
    Links(M, [&](double T) {
        const double D = T * Tall;
        int I = 1;
        while (I + 1 < Way.Num() && Far[I] < D)
            ++I;
        return FMath::Lerp(Way[I - 1], Way[I], (D - Far[I - 1]) / (Far[I] - Far[I - 1]));
    }, Tall, -Fed, Fine);
}

void Along(Mesh &M, const Bend &B, double Fed)
{
    // Off the back of the drum, through every ring and over the wheel.
    TArray<V> Way;
    const V First = B.Place(.24, Girth(.24) + 8.4), Off = Axle;
    const V To = (First - Off).GetSafeNormal(), Back = (Across ^ To).GetSafeNormal() * -1.;
    const double R = Round + 9.6;
    const V Leaves = Off + (Back.Z > 0. ? Back : -Back) * R;
    Way.Add(Leaves);
    for (int I = 0; I <= 24; ++I)
    {
        const double T = FMath::Lerp(.24, 1., I / 24.);
        Way.Add(B.Place(T, Girth(T) + 8.4 * (1. - FMath::SmoothStep(.9, 1.02, T)) + 1.));
    }
    Way.Add(B.Tip);
    Run(M, Way, Fed, 1.);
}

void Chain(Mesh &M, V From, V To, double Sag, double Fed, double Fine)
{
    TArray<V> Way;
    for (int I = 0; I <= 40; ++I)
    {
        const double T = I / 40.;
        Way.Add(FMath::Lerp(From, To, T) - Up * (4. * Sag * T * (1. - T)));
    }
    Run(M, Way, Fed, Fine);
}

V Grip(double Degrees, int Hand)
{
    const double A = FMath::DegreesToRadians(Degrees);
    // Somebody who faces +X has the left hand at -Y.
    return Axle + V(-sin(A) * Arm, -Hand * 20.5, cos(A) * Arm);
}
} // namespace Cinema::Tackle

#pragma once

#include "MeadowMesh.h"

// What the boats and the heavy gear in them are made of, and the few shapes
// that all of it is built from: hewn wood, forged iron and laid rope.
namespace Cinema::Shipwright
{
using Meadow::Finish;
using Meadow::Mesh;
using Meadow::V;
inline constexpr double Tau = UE_DOUBLE_PI * 2.;
inline const V Up(0., 0., 1.), Ahead(1., 0., 0.), Across(0., 1., 0.);

// What each part is made of.
namespace Made
{
using Meadow::Grain;
inline const Finish Oak(Grain::Wood, 0x6a4a30, .76), Tarred(Grain::Wood, 0x43352b, .62), Worn(Grain::Wood, 0xa37f58, .82), Painted(Grain::Wood, 0x842f22, .58), Weed(0x34431f, .5);
inline const Finish Iron(Grain::Iron, 0x3a3d41), Rust(Grain::Iron, 0x6d3d25, .86, .2), Bronze(Grain::Bronze, 0xb0803c), Steel(Grain::WornSteel, 0x858c92);
inline const Finish Hemp(Grain::Cord, 0xa58c68), Canvas(Grain::Canvas, 0x3c4a4c), Leather(Grain::Leather, 0x55301d), Cork(0xb58d5a, .9), Tallow(0xe6d6a8, .6);
} // namespace Made

inline double Lot(double A, double B)
{
    const double S = sin(A * 127.1 + B * 311.7) * 43758.5453;
    return S - floor(S);
}
inline double Noise(double X, double Y)
{
    const double I = floor(X), J = floor(Y), U = FMath::SmoothStep(0., 1., X - I), W = FMath::SmoothStep(0., 1., Y - J);
    return FMath::Lerp(FMath::Lerp(Lot(I, J), Lot(I + 1., J), U), FMath::Lerp(Lot(I, J + 1.), Lot(I + 1., J + 1.), U), W);
}
inline Finish Mixed(Finish A, const Finish &B, double T)
{
    const float U = float(FMath::Clamp(T, 0., 1.));
    A.Color = FMath::Lerp(A.Color, B.Color, U);
    A.Roughness = FMath::Lerp(A.Roughness, B.Roughness, U);
    A.Metal = FMath::Lerp(A.Metal, B.Metal, U);
    return A;
}
// Long streaks of the grain, finer ones over them, and a knot here and there.
inline double Grain(double Along, double Over, double Key)
{
    const double Bent = Over + .5 * Noise(Along * .013, Key);
    const double Knot = FMath::SmoothStep(.8, .93, Noise(Along * .045 + Key * 3., Over * .16 + Key));
    const double Streak = Noise(Along * .016, Bent * 2.6 + Key * 7.);
    return .52 + .5 * Streak + .34 * Noise(Along * .06, Bent * 1.3 + Key) + .16 * (Lot(floor(Over * 3.), Key) - .5) - .34 * Knot;
}
// Water makes wood dark and lets it shine.
inline Finish Soaked(Finish Dye, double Wet)
{
    Dye.Color *= float(FMath::Lerp(1., .5, Wet));
    Dye.Roughness = FMath::Lerp(Dye.Roughness, .2f, float(Wet));
    return Dye;
}

// The head of a nail, a bolt or a rivet.
inline void Stud(Mesh &M, V P, V Out, double R, Finish Dye, int Sides = 6)
{
    V A, B;
    Out.FindBestAxisVectors(A, B);
    for (int I = 0; I < Sides; ++I)
    {
        const double U = I * Tau / Sides, W = (I + 1) * Tau / Sides;
        const V C = P + (A * cos(U) + B * sin(U)) * R, D = P + (A * cos(W) + B * sin(W)) * R;
        M.Tri(P + Out * (R * .55), C, D, Dye, Out);
    }
}
// Laid rope along a way, with its strands.
template <typename Path> void Cord(Mesh &M, Path At, int Steps, double R, Finish Dye, double Key = 0.)
{
    constexpr int Sides = 8;
    double Far = 0.;
    M.Patch(Sides + 1, Steps + 1, [&](int I, int J) -> Mesh::PatchSample {
        const double T = double(J) / Steps, E = .5 / Steps;
        const V P = At(T), Along = (At(FMath::Min(1., T + E)) - At(FMath::Max(0., T - E))).GetSafeNormal();
        if (I == 0 && J)
            Far += (P - At(double(J - 1) / Steps)).Size();
        V A, B;
        Along.FindBestAxisVectors(A, B);
        const double U = -I * Tau / Sides, Strand = .5 + .5 * sin(3. * U + Far / R * 1.1 + Key);
        const V Out = A * cos(U) + B * sin(U);
        return {P + Out * (R * (.88 + .16 * Strand)), Out, Dye.Shade(float(.55 + .55 * Strand + .12 * Lot(J, Key)))};
    });
}
// A plain ring or part of one, about an axis.
inline void Hoop(Mesh &M, V Center, V Axis, V Start, double Radius, double Thick, double Turn, Finish Dye, int Steps = 16, int Sides = 6)
{
    Start = Start.GetSafeNormal();
    const V Side = (Axis ^ Start).GetSafeNormal();
    V Last = Center + Start * Radius;
    for (int I = 1; I <= Steps; ++I)
    {
        const double A = Turn * I / Steps;
        const V Next = Center + (Start * cos(A) + Side * sin(A)) * Radius;
        M.Stem(Last, Next, Thick, Thick, Dye, Sides);
        Last = Next;
    }
}

// A hewn piece of wood along a way: A to either side, B up and down. The edges
// are cut off and worn pale, and the grain runs from end to end.
template <typename Path> void Spar(Mesh &M, Path At, V Over, double A, double B, Finish Dye, double Key, double Wet = 0.)
{
    double Tall = 0.;
    for (int I = 1; I <= 12; ++I)
        Tall += (At(I / 12.) - At((I - 1) / 12.)).Size();
    const int Steps = FMath::Clamp(int(Tall / 9.), 2, 110);
    const double C = FMath::Min(.9, .3 * FMath::Min(A, B)), H = A > 1.6 * B ? .36 : 0., W = B > 1.6 * A ? .36 : 0.;
    // Once around: right side, top, left side, bottom, with the bevels between.
    const FVector2D Ring[] = {{A, -B + C}, {A, W * -B}, {A, W * B}, {A, B - C}, {A - C, B}, {H * A, B}, {H * -A, B}, {-A + C, B},
                              {-A, B - C}, {-A, W * B}, {-A, W * -B}, {-A, -B + C}, {-A + C, -B}, {H * -A, -B}, {H * A, -B}, {A - C, -B}};
    const FVector2D Face[] = {{1., 0.}, {0., 1.}, {-1., 0.}, {0., -1.}};
    const auto Frame = [&](double T, V &P, V &S, V &N) {
        P = At(T);
        const V Along = (At(FMath::Min(1., T + .02)) - At(FMath::Max(0., T - .02))).GetSafeNormal();
        N = (Along ^ Over).GetSafeNormal();
        S = (N ^ Along).GetSafeNormal();
        return Along;
    };
    M.Patch(17, Steps + 1, [&](int I, int J) -> Mesh::PatchSample {
        const int K = I % 16, F = K / 4;
        const double T = double(J) / Steps, X = T * Tall, Hewn = 1. + .05 * (Noise(X * .03, Key) - .5);
        V P, S, N;
        Frame(T, P, S, N);
        const bool Edge = K % 4 == 0 || K % 4 == 3;
        FVector2D Out = Face[F];
        if (Edge)
            Out = Out + Face[(F + (K % 4 ? 1 : 3)) % 4] * .42;
        const double Round = K < 4 || (K > 7 && K < 12) ? Ring[K].Y : Ring[K].X;
        double Tone = Grain(X, Round * .28 + F * 5., Key + F);
        // Hands and ropes wear the edges, and the ends drink water.
        Finish Own = Edge ? Mixed(Dye, Made::Worn, .3 * Noise(X * .06, Key + K)) : Dye;
        Own = Soaked(Own.Shade(float(Tone)), FMath::Clamp(Wet + .5 * FMath::SmoothStep(.62, .84, Noise(X * .026, Key * 3. + F)), 0., 1.));
        return {P + S * (Ring[K].X * Hewn) + N * (Ring[K].Y * Hewn), (S * Out.X + N * Out.Y).GetSafeNormal(), Own};
    });
    for (int End : {0, 1})
    {
        V P, S, N;
        const V Out = Frame(End, P, S, N) * (End ? 1. : -1.);
        M.Patch(17, 3, [&](int I, int J) -> Mesh::PatchSample {
            const int K = End ? I % 16 : (16 - I) % 16;
            const double R = J == 0 ? 1. : J == 1 ? .55 : 0.;
            return {P + (S * Ring[K].X + N * Ring[K].Y) * R + Out * (J ? .1 : 0.), Out, Mixed(Dye, Made::Worn, .4).Shade(J == 0 ? .6f : J == 1 ? .95f : .6f)};
        });
    }
}
inline void Board(Mesh &M, V From, V To, V Over, double A, double B, Finish Dye, double Key, double Wet = 0.)
{
    Spar(M, [&](double T) { return FMath::Lerp(From, To, T); }, Over, A, B, Dye, Key + From.X * .31 + From.Y * .17, Wet);
}

} // namespace Cinema::Shipwright

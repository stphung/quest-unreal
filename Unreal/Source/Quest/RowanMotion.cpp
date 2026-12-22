#include "RowanMotion.h"

namespace Rowan
{
namespace
{
// Nonuniform Hermite keys. Keep extrema and settle poses stationary, but
// carry velocity between keys on the downswing, including through contact.
double Tangent(double A, double B)
{
    return A * B <= 0 ? 0 : 2 * A * B / (A + B);
}

template <int N> Key Sample(const Key (&Keys)[N], double T)
{
    if (T <= Keys[0].Time || T >= Keys[N - 1].Time)
        return Keys[0];
    int I = 0;
    while (T > Keys[I + 1].Time)
        ++I;
    const Key &A = Keys[I], &B = Keys[I + 1];
    const Key &Prev = Keys[FMath::Max(I - 1, 0)], &Next = Keys[FMath::Min(I + 2, N - 1)];
    const double Span = B.Time - A.Time, F = (T - A.Time) / Span;
    auto Value = [&](double P, double X, double Y, double Q) {
        const double Speed = (Y - X) / Span;
        const double Start = I ? Tangent((X - P) / (A.Time - Prev.Time), Speed) : 0;
        const double End = I + 2 < N ? Tangent(Speed, (Q - Y) / (Next.Time - B.Time)) : 0;
        return FMath::CubicInterp(X, Start * Span, Y, End * Span, F);
    };
    Key Out{};
    for (int Axis = 0; Axis < 3; ++Axis)
    {
        Out.Hilt[Axis] = Value(Prev.Hilt[Axis], A.Hilt[Axis], B.Hilt[Axis], Next.Hilt[Axis]);
        Out.Free[Axis] = Value(Prev.Free[Axis], A.Free[Axis], B.Free[Axis], Next.Free[Axis]);
    }
    for (auto Field : {&Key::Blade, &Key::Yaw, &Key::Lean, &Key::Twist, &Key::Shift, &Key::Sink})
        Out.*Field = Value(Prev.*Field, A.*Field, B.*Field, Next.*Field);
    return Out;
}
}

Key Strike(double Time, bool Great, bool Heavy, bool Spear, bool Short)
{
    // Load onto the rear foot, lift the hilt clear of the brow, turn the
    // ribcage into the cut, then let the tip pass the hands before settling.
    static const Key Cut[] = {
        {0, {-31, 54, 135}, 55, 1, 1, 17, 0, 0, {25, 60, 154}},
        {.095, {-34, 56, 156}, 36, 13, -3, 23, -5, -4, {22, 66, 159}},
        {.19, {-26, 69, 218}, -28, 18, -6, 20, -9, -2, {21, 69, 167}},
        {.243, {-22, 74, 226}, -43, 15, -4, 15, -6, -1, {26, 56, 165}},
        {.304, {-20, 83, 207}, 9, 8, 1, 4, 1, -2, {33, 38, 148}},
        {Contact, {-17, 91, 148}, 103, -5, 8, -14, 10, -7, {34, 4, 124}},
        {.458, {-25, 74, 123}, 127, -14, 10, -21, 13, -10, {36, -8, 121}},
        {.56, {-39, 63, 121}, 128, -21, 8, -18, 10, -8, {32, 2, 120}},
        {.742, {-45, 45, 124}, 95, -8, 3, 1, 4, -4, {24, 40, 136}},
        {.91, {-33, 55, 137}, 52, 3, 0, 18, -1, -1, {25, 61, 155}},
        {1.035, {-31, 54, 135}, 55, 1, 1, 17, 0, 0, {25, 60, 154}},
    };
    // A linear thrust, including a rearward draw and a separate withdrawal.
    static const Key Thrust[] = {
        {0, {-34, 51, 137}, 61, -12, 2, 17, 0, 0, {20, 63, 155}},
        {.17, {-36, 5, 133}, 84, -8, -2, 33, -7, -3, {18, 72, 150}},
        {.245, {-37, 2, 134}, 95, -6, -2, 30, -9, -5, {18, 72, 149}},
        {Contact, {-24, 91, 133}, 96, -5, 8, -13, 10, -8, {35, 1, 124}},
        {.437, {-21, 96, 131}, 98, -6, 9, -16, 12, -8, {35, -4, 122}},
        {.69, {-39, 35, 126}, 80, -9, 4, 16, 0, -4, {22, 47, 134}},
        {.89, {-34, 51, 137}, 61, -12, 2, 17, 0, 0, {20, 63, 155}},
    };
    if (Spear)
        return Sample(Thrust, Time);
    // A shorter blade recovers sooner. Always resolve at the same instant.
    const double Scale = Heavy ? 1 : Short ? 1.42 : 1.2;
    Key K = Sample(Cut, Contact + (Time - Contact) * Scale);
    if (Great)
    {
        K.Hilt.X = K.Hilt.X * .57 + 1;
        K.Blade -= 6 * (1 - FMath::SmoothStep(.0, .2, Time)) + 6 * FMath::SmoothStep(.75, 1., Time);
    }
    if (Short)
    {
        K.Hilt.Z -= 37 * FMath::SmoothStep(160., 220., K.Hilt.Z);
        K.Blade = 85 + (K.Blade - 85) * .64;
    }
    return K;
}

double Road(double T)
{
    // Short acceleration and braking ramps with a constant walking speed
    // in between. Integrating the speed keeps boot and scenery travel equal.
    constexpr double Ramp = .15;
    const double U = FMath::Min(T, 1 - T);
    const double D = (U < Ramp ? U * U / (2 * Ramp) : U - Ramp * .5) / (1 - Ramp);
    return T > .5 ? 1 - D : D;
}
}

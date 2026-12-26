#include "Beats.h"

namespace Beats
{
double Ease(double T, double A, double B)
{
    return FMath::SmoothStep(A, B, T);
}
double Pulse(double T, double A, double B, double C, double D)
{
    return Ease(T, A, B) * (1 - Ease(T, C, D));
}

namespace
{
// Slow at first and then hard to hold: that is how pressure builds.
double Build(double T, double A, double B)
{
    return FMath::Cube(FMath::Clamp((T - A) / (B - A), 0., 1.));
}
double Recover(double T, double A, double B)
{
    return 1 - FMath::Cube(1 - FMath::Clamp((T - A) / (B - A), 0., 1.));
}
double Fall(double T, double A, double Time)
{
    return T < A ? 1 : FMath::Exp(-(T - A) / Time);
}

// Darkness, a breath of silence, and then all of it at once.
void Seal(FBeat &B, double T)
{
    B.Hall = FMath::Lerp(FMath::Lerp(1., .6, Ease(T, 0, 1.2)), .42, Ease(T, 1.2, 2.9));
    B.Exposure = -.2 * Ease(T, 1.2, 2.8);
    if (T < 2.8)
    {
        // Each crack lets out more of it, and it never goes back.
        B.Below = .15 * Build(T, 0, 1.2);
        for (const double Crack : {1.2, 1.55, 1.8})
            B.Below += .18 * Ease(T, Crack, Crack + .07);
    }
    else if (T < Burst)
        B.Below = FMath::Lerp(.69, .05, Ease(T, 2.8, 2.87));
    else
    {
        B.Below = .8 + 3.2 * Fall(T, Burst + .08, .15);
        B.White = .75 * Fall(T, Burst + .06, .12);
        B.Exposure = -.5 * (1 - Recover(T, 3.4, 4.7));
        B.Bloom = FMath::Lerp(.22, .5, Fall(T, Burst + .1, .3));
    }
}
} // namespace

FBeat At(EScene Kind, double T, double Length, bool Calm, TConstArrayView<double> Steps)
{
    FBeat B;
    const bool Last = Kind == EScene::Origin;
    switch (Kind)
    {
    case EScene::Ride:
        B.Hall = FMath::Lerp(.35, 1., Ease(T, Length - 1.4, Length - .1));
        B.Next = B.Passing = .3;
        B.Exposure = -.2 * Pulse(T, .3, .9, Length - .8, Length);
        break;
    case EScene::Break:
        Seal(B, T);
        B.Quick = T > 2.5 && T < 4.5;
        if (T >= Burst)
        {
            B.Below *= FMath::Lerp(1., .5, Ease(T, 3.5, 5.2)) * (1 - Ease(T, 5.2, 8.2));
            B.Hall = FMath::Lerp(.42, .8, Ease(T, 3.5, 5.2));
        }
        // What has been a glow in a hole becomes a place.
        B.Next = FMath::Lerp(.35, 1., Ease(T, 5.2, 8.2));
        break;
    case EScene::Core:
    case EScene::Origin:
    {
        Seal(B, T);
        const double Go = Rise(Last), End = Top(Last);
        B.Quick = (T > 2.5 && T < 6) || (T > End - .5 && T < End + 2);
        B.Core = FMath::Lerp(1., .3, Ease(T, 1.8, Burst));
        if (T >= Burst)
        {
            B.Below *= 1 - Ease(T, 3.5, 5.);
            B.Hall = FMath::Lerp(.42, .7, Ease(T, 3.6, 5.6));
            // It opens its eyes, and its heart beats twice.
            B.Core = FMath::Lerp(1., 2.2, Ease(T, 3.1, 5.6)) * (1 + .15 * (Pulse(T, 3.8, 4., 4.1, 4.6) + Pulse(T, 4.8, 5., 5.1, 5.6))) + 5 * Fall(T, Burst + .1, .22);
        }
        if (T >= Go)
        {
            const double Up = Pulse(T, Go, Go + .5, End, End + (Last ? 7. : 1.8));
            B.Front = (Last ? FMath::Lerp(1.2, 2.2, Ease(T, Go, End)) : 2.) * Up;
            B.Passing = FMath::Lerp(1., .3, Ease(T, Go - .3, Go + .3)) + .7 * Ease(T, End, End + 1.5);
            B.Hall = FMath::Lerp(.7, 1., Ease(T, End, End + 2.4));
            B.Core = FMath::Lerp(B.Core, 1., Ease(T, Go, Go + 1.5));
            B.Exposure = -.1 * Pulse(T, Go, Go + .5, End - .4, End + .4);
        }
        B.Next = FMath::Lerp(.3, 1., Ease(T, End, End + 2.4));
        if (Last)
            // Home. All of them together: one slow swell, and no flash.
            B.Front += 1.5 * Pulse(T, End + 2.6, End + 3.5, End + 3.7, End + 5.3);
        break;
    }
    case EScene::Gate:
        B.Hall = FMath::Lerp(FMath::Lerp(1., .5, Ease(T, 2.2, 3.2)), .6, Ease(T, 3.8, 6.4));
        B.Exposure = -.2 * Pulse(T, 2.4, 3.2, 3.8, 5.);
        B.Quick = T > 2.9 && T < 7.4;
        // First a line, then a gap, then a gate.
        B.Wide = .04 * Ease(T, 3.2, 3.3) + .36 * Recover(T, 3.42, 3.8) + .72 * Ease(T, 3.8, 6.4) - .12 * Ease(T, 6.4, 6.9);
        B.Gate = T < 3.2 ? FMath::Lerp(.1, .4, Ease(T, 2.4, 3.2)) : T < 3.42 ? 1. : FMath::Lerp(2.5, 1.6, Ease(T, 3.6, 6.4));
        for (const double Step : Steps)
            B.Gate *= 1 + .25 * Pulse(T, Step - .12, Step + .03, Step + .06, Step + .46);
        B.Bloom = .3;
        break;
    case EScene::Hold:
        // It gets darker while they push. Then the light is cut off, and only the lamps are left.
        B.Hall = FMath::Lerp(FMath::Lerp(1., .55, Ease(T, 0, 2.4)), .3, Ease(T, Slam - .1, Slam + .05)) + .5 * Ease(T, Slam + .5, Length - .3);
        B.Exposure = -.12 * Ease(T, 1.2, 2.8) - .3 * Pulse(T, Slam - .05, Slam + .05, Slam + .15, Slam + 1.3);
        B.Quick = T > 2. && T < 4.5;
        break;
    case EScene::Raise:
        B.Quick = T > 2.5 && T < 4.5;
        break;
    default:
        break;
    }
    if (Calm)
    {
        B.Below = FMath::Min(B.Below, .8);
        B.Core = FMath::Min(B.Core, 2.2);
        B.Front = FMath::Min(B.Front, 1.2);
        B.Gate = FMath::Min(B.Gate, 1.6);
        B.White = B.Exposure = 0;
        B.Bloom = .22;
    }
    return B;
}
} // namespace Beats

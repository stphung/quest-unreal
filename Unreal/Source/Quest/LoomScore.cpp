#include "LoomScore.h"
#include "Cinema.h"
#include "Score.h"

namespace Cinema
{
namespace
{
// The chamber has a long, low resonance. The loom clicks twice on each
// return, first the shuttle against the box, then the reed against silk.
void Workshop(Score &S, const LoomCues &C)
{
    int Step = 0;
    for (double At : C.Feet)
    {
        S.Step(At, .25, Step % 2 ? -.13 : .14, true, Step);
        ++Step;
    }
    S.Wind(0., C.End, 67., 344., [&](double T) {
        return (.056 + .022 * sin(T * 1.69)) * (1. - .7 * Ease(T, C.Beat, C.Part));
    }, 0., .5, 87);
    S.Wind(C.Pull - 1.6, C.Pull + .17, 350., 2700., [&](double T) {
        return .067 * Swell(T, C.Pull - 1.6, C.Pull - .8, C.Pull - .12, C.Pull + .17) * (.79 + .21 * sin(T * 45.));
    }, -.23, .33, 9);
    S.Drum(C.Pull, .38, 53.);
    for (int I = 1; I <= C.Passes; ++I)
    {
        const double At = C.Cross(I), Start = C.Cross(I - 1), Pan = I % 2 ? .61 : -.61;
        S.Wind(Start, At, 680., 5800., [&](double T) {
            return .032 * sin(UE_DOUBLE_PI * (T - Start) / (At - Start));
        }, Pan, .27, 40 + I);
        S.Wind(At - .02, At + .26, 270., 3700., [&](double T) {
            return .24 * exp(-35. * FMath::Max(0., T - At));
        }, Pan, .19, 60 + I);
        S.Drum(At + .073, I == C.Passes ? .53 : .28, 64. - I * 2.);
        S.Bell(82.3, At, .019, Pan, .75);
    }
    S.Wind(C.Part - .44, C.Land + .45, 280., 1300., [&](double T) {
        return .14 * Swell(T, C.Part - .44, C.Part + .7, C.Land - .56, C.Land + .45);
    }, 0., .45, 5);
}

// Four notes picked out of the machinery answer one another in the open air.
void Wilds(Score &S, const LoomCues &C)
{
    S.Harp(47., .02, .13, -.32);
    S.Strings(35., {0., C.Pull, .11, .12, 1.3, 1.5}, .18);
    S.Strings(54., {.75, C.Pull, .065, -.34, 1.1, .9}, .3);
    for (int I = 0; I < 4; ++I)
    {
        const double N[] = {59., 66., 62., 64.};
        S.Harp(N[I], .72 + .56 * I, .079, .4 * sin(3.7 * I));
        S.Harp(N[I] + 12., C.Cross(I) + .06, .076, I % 2 ? .45 : -.45);
        S.Strings(N[I] - 12., {C.Cross(I), C.Beat + .22, .086, .32 * sin(I * 4.), .3, .51}, .48);
    }
    S.Flute(69., {3.06, 3.86, .09, .2, .12, .18, .7});
    S.Flute(66., {3.89, 5.14, .074, .2, .12, .55, .7});
    for (double N : {28., 40., 47., 54., 59., 64.})
        S.Strings(N, {C.Beat, C.Land, N < 48. ? .13 : .07, .5 * sin(N), .32, 1.}, .41);
    S.Bell(76., C.Beat, .071, 0., 3.1);
    for (int I = 0; I < 8; ++I)
    {
        const double N[] = {52., 59., 64., 66., 71., 76., 78., 83.};
        S.Harp(N[I], C.Part + .13 * I, .062, -.5 + .14 * I);
    }
    for (double N : {31., 43., 50., 55., 59., 62., 69.})
    {
        S.Strings(N, {C.Land - .35, C.End - .55, N < 48. ? .14 : .066, .6 * sin(N * 1.8), .61, 1.7}, .65);
        if (N < 60.)
            S.Horn(N, {C.Land - .11, C.End - 1.5, .068, .35 * sin(N), .76, 1.4});
    }
    for (const auto &[Note, At, Length] : {TTuple<double, double, double>{71., .02, .66}, {78., .73, .5},
                                           {74., 1.28, .65}, {76., 1.98, 1.02}, {71., 3.1, 1.65}})
        S.Flute(Note, {C.Land + At, C.Land + At + Length, .105, -.14, .12, .42, .84});
    S.Wind(C.Land - .2, C.End, 650., 4400., [&](double T) {
        return .038 * (.7 + .3 * sin(T * 2.)) * Ease(T, C.Land - .2, C.Land + .86);
    }, .36, .3, 71);
}
} // namespace

void LoomScore(TArray<int16> &Out, const LoomCues &C)
{
    Score S(C.End + 3.4);
    Workshop(S, C);
    Wilds(S, C);
    S.Finish(Out);
}
} // namespace Cinema

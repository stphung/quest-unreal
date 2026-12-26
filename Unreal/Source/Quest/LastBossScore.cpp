#include "Cinema.h"
#include "Score.h"

// Six threads being wound tighter and tighter. The blow interrupts the sixth.
// After the ring has fallen the rhythm is the hero's own breathing.
namespace Cinema
{
void LastBossScore(TArray<int16> &Out, double Seconds, double Blow, double Stone, double Rim, double Knee)
{
    Score S(Seconds);
    S.Wind(0., Seconds, 115., 1040., [&](double T) {
        return .053 * (.67 + .17 * cos(T * 1.3) + .16 * sin(T * 3.1)) * Ease(T, 0., .6) *
               (1. - .86 * Ease(T, Stone, Knee)) * (1. - Ease(T, Seconds - 2., Seconds));
    }, -.12, .52, 19);
    auto Rush = [&](double From, double At, double Until, double Low, double High, double Volume, double Pan) {
        S.Wind(From, Until, Low, High, [&](double T) {
            return Volume * Swell(T, From, At, At, Until);
        }, Pan, .47, int(At * 121.));
    };
    // The deep beat of the World Loom, with half a beat missing at the end.
    const double Thread[] = {41., 48., 55., 56., 63., 70.};
    for (int I = 0; I < 6; ++I)
    {
        const double At = .11 + I * .92, Pan = .5 * sin(I * 2.7);
        S.Drum(At, .32 + .04 * I, 49. + 2. * I);
        S.Strings(Thread[I], {At, Blow, .09, Pan, .63, .17}, .58);
        S.Bell(Thread[I] + 12., At + .08, .044, Pan, 1.9);
        for (int J = 0; J <= I; ++J)
            S.Harp(Thread[J] + 12., At + .39 + .078 * J, .047, .6 * sin(J * 2.));
    }
    S.Horn(29, {.05, Blow, .14, -.15, 1.9, .27});
    S.Horn(36, {1.1, Blow, .11, .22, 1.8, .27});
    S.Choir(60, {1.6, Blow, .075, -.25, 2., .25, .92});
    Rush(.05, 2.48, 3.3, 350., 2400., .09, .4);
    Rush(3.02, 3.73, 4.24, 760., 3500., .055, -.2);
    S.Step(4.72, .37, -.4, true, 44);
    S.Step(5.15, .46, -.23, true, 42);
    Rush(Blow - .53, Blow - .035, Blow + .15, 325., 4500., .27, -.2);

    auto Crash = [&](double At, double Gain, double Pan) {
        S.Drum(At, .78 * Gain, 37.);
        S.Drum(At + .063, .45 * Gain, 56.);
        S.Wind(At - .009, At + 2.6, 43., 520., [&](double T) {
            const double D = FMath::Max(T - At, 0.);
            return Gain * .43 * exp(-D * 2.5) * (.74 + .26 * cos(D * 26.)) * Ease(T, At - .009, At + .014);
        }, Pan, .72, int(At * 227.));
        Rush(At - .04, At, At + .22, 1600., 9800., Gain * .29, Pan);
    };
    Crash(Blow, .94, -.12);
    for (const double Pitch : {65., 72.04, 84.5, 89.3, 96.8})
        S.Bell(Pitch, Blow, Pitch < 80. ? .11 : .047, .17, 3.6);
    // The chord opens as the quills spread, then falls apart from the bottom up.
    for (const double Pitch : {29., 41., 48., 53., 60., 65., 68., 72., 79.})
    {
        const double Pan = .55 * sin(Pitch);
        S.Strings(Pitch, {Blow + .03, Stone - .5, Pitch < 50. ? .115 : .078, Pan, .29, .84}, .75);
        if (Pitch > 50.)
            S.Choir(Pitch, {Blow + .2, Stone - .09, .053, -Pan, 1., .68, .85});
        else
            S.Horn(Pitch, {Blow + .05, Stone - .95, .125, Pan, .38, .9});
    }
    Rush(Blow + .05, Blow + .55, Blow + 2.3, 900., 6100., .105, .42);
    Rush(Stone - 1.15, Stone, Stone + .45, 65., 1220., .29, .15);
    Crash(Stone, 1.28, .16);
    Crash(Rim, .68, .52);
    for (int I = 0; I < 6; ++I)
        S.Bell(Thread[5 - I] + 7., Rim + I * .047, .046, .45 - .11 * I, 3.1);
    for (int I = 0; I < 23; ++I)
    {
        const double U = I / 23.;
        S.Step(Stone + .11 + 1.65 * U * U, .19 * (1. - U), .8 * sin(I * 4.), true, I);
    }
    S.Crackle(Stone, Knee + 1.6, .084, 71);
    S.Step(Knee, .33, -.25, true, 18);
    S.Drum(Knee, .22, 81.);
    // Air close to the ear, cloth moving against the cuirass.
    for (double At : {Knee + .18, Knee + 1.71, Knee + 3.55, Knee + 6.4})
    {
        const double Long = Ease(At, Knee, Knee + 5.);
        Rush(At, At + .31, At + .59, 520., 2350., .035 - .016 * Long, -.19);
        Rush(At + .57, At + .86, At + 1.44 + .75 * Long, 280., 1340., .051 - .027 * Long, -.13);
    }
    // A single plucked string, with room for the last note to die away.
    S.Strings(41., {Knee + 2.1, Seconds - 3.2, .052, -.3, 2.8, 2.6}, .12);
    S.Strings(48., {Knee + 3.1, Seconds - 3.1, .036, .3, 2.6, 2.5}, .18);
    for (const auto &[When, Pitch] : {TTuple<double, double>{2.6, 60.}, {3.47, 67.}, {4.92, 65.}, {6.46, 57.}, {7.12, 60.}, {8.75, 53.}})
        S.Harp(Pitch, Knee + When, .073, .07);
    S.Finish(Out);
}
} // namespace Cinema

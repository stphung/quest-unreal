#include "Cinema.h"
#include "LastBossCues.h"
#include "Score.h"

// Six threads being wound tighter and tighter. The blow interrupts the sixth.
// After the ring has fallen the rhythm is the hero's own breathing.
namespace Cinema::OriginCues
{
void ScoreFight(TArray<int16> &Out)
{
    constexpr double Seconds = Rest + 3.4;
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
        const double At = .11 + I * 1.82, Pan = .5 * sin(I * 2.7);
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
    for (double At : {.66, 1.47, 8.86, 9.29, 9.62, 9.94, 10.28, 10.71, 21.34, 22.12, 23.02})
        S.Step(At, At < 11. ? .35 : .23, -.3, true, int(At * 127.));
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
    // A glancing parry, then a full cast. The blade rasps along the road.
    Rush(2.31, Parry, 3.22, 720., 6300., .23, .31);
    Crash(Parry, .55, -.32);
    for (double Pitch : {74., 86.5, 93.})
        S.Bell(Pitch, Parry, .095, -.39, 1.7);
    Rush(3.84, Bind, 5.57, 117., 3500., .29, .39);
    Crash(Bind, .86, -.19);
    Rush(Bind, 5.54, 6.33, 850., 5100., .24, -.43);
    Crash(Skid, .42, -.55);
    S.Crackle(5.45, 7.3, .085, 92);
    Rush(6.37, 6.84, 7.42, 430., 2190., .096, -.16);
    Rush(7.46, BreakFree, 8.53, 420., 7400., .24, -.26);
    Crash(BreakFree, .61, -.28);
    S.Bell(77., BreakFree, .13, -.2, 2.4);
    for (int I = 0; I < 5; ++I)
        S.Drum(8.43 + .51 * I, .35 + .061 * I, 52. - 3. * I);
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
    for (int I = 0; I < 6; ++I)
    {
        const double At = Snap(I), Pan = .49 * sin(I * 2.3);
        Rush(At - .03, At, At + .16, 2100., 10200., .26, Pan);
        S.Harp(Thread[5 - I] + 12., At, .17, Pan);
    }
    S.Bell(84., Release, .12, -.11, 4.1);
    Rush(Release - .11, Release + .19, Rim, 670., 5100., .19, .3);
    Crash(Rim, .83, .52);
    Rush(Rim, Rim + .31, Split + .24, 62., 760., .24, .61);
    for (int I = 0; I < 7; ++I)
        S.Step(Rim + .21 * I + .012 * I * I, .3, .44 + .05 * I, true, 137 + I);
    Crash(Split, .62, .71);
    for (int I = 0; I < 6; ++I)
    {
        S.Step(Split + .64 + .08 * I, .25, .63, true, 88 + I);
        S.Bell(Thread[I], Split + .64 + .08 * I, .047, .62, 1.7);
    }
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
    for (double At : {Knee + .18, Knee + 1.71, Knee + 3.55, Knee + 6.4, 25.9})
    {
        const double Long = Ease(At, Knee, Knee + 5.);
        Rush(At, At + .31, At + .59, 520., 2350., .035 - .016 * Long, -.19);
        Rush(At + .57, At + .86, At + 1.44 + .75 * Long, 280., 1340., .051 - .027 * Long, -.13);
    }
    S.Step(19.39, .24, -.18, true, 27);
    Rush(18., 19.28, 20.17, 270., 3200., .073, -.19);
    Rush(23.36, 25.19, 28.72, 550., 4700., .076, .34);
    S.Bell(77., 24.38, .063, .22, 4.7);
    S.Bell(84., 25.16, .05, .27, 4.3);
    // A single plucked string, with room for the last note to die away.
    S.Strings(41., {Knee + 2.1, Seconds - 3.2, .052, -.3, 2.8, 2.6}, .12);
    S.Strings(48., {Knee + 3.1, Seconds - 3.1, .036, .3, 2.6, 2.5}, .18);
    for (const auto &[When, Pitch] : {TTuple<double, double>{2.6, 60.}, {3.47, 67.}, {4.92, 65.}, {6.46, 57.}, {7.12, 60.}, {8.75, 53.}})
        S.Harp(Pitch, Knee + When, .073, .07);
    S.Finish(Out);
}
} // namespace Cinema::OriginCues::OriginCues

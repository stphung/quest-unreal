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
        S.Step(At, At < C.Part ? .25 : .15, Step % 2 ? -.13 : .14, true, Step);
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
        const double Gust = Swell(T - C.Land, .88, 1.68, 2.03, 3.21);
        return (.038 + .064 * Gust) * (.7 + .3 * sin(T * 2.)) * Ease(T, C.Land - .2, C.Land + .86);
    }, .36, .3, 71);
}
// The hero runs in sixes. The three gate arches answer in brass.
void Running(Score &S, const LoomCues &C)
{
    const double Notes[] = {45., 52., 57., 61., 64., 59.};
    for (int Bar = 0; Bar < 7; ++Bar)
    {
        const double Start = .01 + Bar * 1.2, Root = Bar % 3 == 2 ? -2. : 0.;
        S.Drum(Start, .26, 83.);
        S.Drum(Start + .61, .21, 73.);
        for (int I = 0; I < 6; ++I)
            S.Harp(Notes[I] + Root, Start + I * .2, I % 3 ? .085 : .138, .51 * cos(1.81 * I));
        S.Strings(33. + Root, {Start, Start + 1.18, .147, -.13, .08, .31}, .7);
        S.Horn(52. + Root, {Start + .32, Start + .85, .108, .27, .08, .21});
    }
    for (int I = 0; I < 3; ++I)
    {
        const double T = C.Part + I * .8;
        S.Horn(50. + 4. * I, {T, T + 1.23, .125, .4 * (I - 1), .12, .38});
        S.Bell(74. + 4. * I, T, .052, .31 * (I - 1), 1.4);
    }
    for (double N : {26., 38., 45., 52., 57., 62., 66.})
        S.Strings(N, {C.Land - .37, C.End, .117, sin(N) * .54, .31, 2.}, .63);
    for (int I = 0; I < 12; ++I)
        S.Harp(Notes[I % 6] + 5. + I / 6 * 12., C.Land + I * .2, .085, sin(I * 2.) * .54);
    S.Flute(78., {C.Land + .3, C.Land + 1.8, .12, .11, .14, .46});
    S.Harp(81., C.Land + 2.86, .12, -.26);
    S.Flute(76., {C.Land + 1.73, C.End - .58, .11, .11, .26, 1.34});
}

// One tuning slips against its neighbour. Each time the thread slips, the
// high strings drop a little further below the low strings' octave.
void Strain(Score &S, const LoomCues &C)
{
    S.Bell(45., 0., .092, .3, 4.);
    S.Strings(33., {.01, C.Pull + .13, .164, .29, .36, .43}, .28);
    S.Strings(57.18, {.1, C.Pull, .08, -.47, 1.26, .4}, .89);
    S.Choir(64., {1.1, C.Pull, .084, .4, 1.4, .54});
    for (int I = 0; I < C.Passes; ++I)
    {
        const double T = C.Cross(I), Pan = I % 2 ? .56 : -.56;
        S.Strings(45., {T, T + .81, .096, Pan, .17, .33}, .71);
        S.Strings(57. - .23 * I, {T, T + .92, .094, -Pan, .14, .52}, .92);
        S.Harp(76. - I, T + .27, .074, Pan);
    }
    S.Wind(C.Beat - .17, C.Beat + .71, 590., 7900., [&](double T) {
        return .27 * Swell(T, C.Beat - .17, C.Beat, C.Beat + .025, C.Beat + .56);
    }, -.1, .61, 77);
    S.Step(C.Beat + .46, .32, -.11, true, 16);
    S.Step(C.Beat + .99, .37, .16, true, 17);
    S.Wind(C.Land + 3.33, C.Land + 4.1, 630., 4900., [&](double T) {
        return .13 * Swell(T - C.Land, 3.33, 3.51, 3.56, 4.1);
    }, .25, .53, 99);
    S.Step(C.Land + 4.21, .26, -.15, true, 18);
    for (double N : {29., 36., 44., 48., 51., 55.})
    {
        S.Strings(N, {C.Part - .32, C.End - .39, .099, .49 * sin(N), 1.28, 2.14}, .3);
        S.Choir(N + 12., {C.Land - 1.09, C.End, .076, -.51 * sin(N), 1.1, 1.73});
    }
    for (int I = 0; I < 5; ++I)
        S.Bell(80. - 5. * I, C.Land - .2 + I * .78, .053, .44 - .22 * I, 2.8);
}

// Two turns of the compass in opposite directions. Each star picks up
// the note the previous one left ringing.
void North(Score &S, const LoomCues &C)
{
    const double Scale[] = {50., 57., 61., 66., 68., 73., 76., 81.};
    for (int I = 0; I < 22; ++I)
    {
        const double T = .01 + I * C.Beat / 22., Pan = .64 * sin(I * .58);
        S.Bell(Scale[I % 8], T, .061, Pan, 2.54);
        S.Harp(Scale[7 - I % 8] - 12., T + .18, .071, -Pan);
    }
    for (double N : {26., 38., 45., 49., 54.})
        S.Strings(N, {0., C.Beat, .084, .37 * sin(N), 2.7, 1.18}, .22);
    S.Flute(73., {C.Pull + .14, C.Beat - 1.63, .08, -.27, .43, .79});
    S.Flute(68., {C.Beat - 1.85, C.Part + .17, .11, -.27, .4, .74});
    for (double N : {30., 37., 49., 54., 57., 61., 64., 68.})
    {
        S.Choir(N, {C.Beat, C.End, .093, .39 * sin(N), 2.71, 2.4});
        S.Strings(N, {C.Land - 1.09, C.End - .32, .078, -.45 * sin(N), 1.13, 1.95}, .52);
    }
    for (int I = 0; I < 8; ++I)
        S.Bell(Scale[I], C.Land - .93 + .41 * I, .061, .62 - .16 * I, 3.3);
}

// The four pitches from the Wilds return at half speed. The machine takes
// them over, then falls silent for the first time when the last socket fills.
void Completion(Score &S, const LoomCues &C)
{
    const double Memory[] = {59., 66., 62., 64.};
    for (int I = 0; I < 4; ++I)
    {
        const double T = .01 + I * 1.12;
        S.Harp(Memory[I] - 12., T, .145, .47 * cos(I * 2.));
        S.Choir(Memory[I], {T + .11, C.Pull - .18, .061, .32 * sin(I * 4.), 1.25, 1.4});
    }
    S.Strings(28., {.01, C.Pull - .05, .164, .03, 1.07, 1.49}, .23);
    S.Strings(35., {2.7, C.Pull, .124, .14, .71, .82}, .31);
    S.Wind(C.Pull + .32, C.Pull + 1.3, 56., 760., [&](double T) {
        return .13 * Swell(T, C.Pull + .32, C.Pull + .68, C.Pull + .77, C.Pull + 1.3);
    }, .11, .3, 26);
    S.Step(C.Pull + .72, .45, .17, true, 4);
    for (int I = 0; I < C.Passes; ++I)
    {
        const double T = C.Cross(I), Pan = I % 2 ? .36 : -.36;
        S.Horn(Memory[I % 4] - (I < 4 ? 24. : 12.), {T, T + 1.41, .11, Pan, .31, .74});
        S.Strings(Memory[I % 4] - 12., {T, C.Beat + .12, .068, -Pan, .35, .55}, .6);
        S.Harp(Memory[(I + 1) % 4], T + .42, .083, -Pan);
    }
    for (int I = 0; I < 28; ++I)
    {
        const double N[] = {52., 59., 64., 66., 67., 71., 76.};
        S.Harp(N[I % 7] + 4. * (I / 7), C.Beat - 2.7 + .1 * I, .042, -.7 + .05 * I);
    }
    S.Bell(83., C.Beat, .086, .58, 3.46);
    for (double N : {31., 38., 43., 47., 54., 59., 62.})
        S.Choir(N, {C.Part - .34, C.Land + .76, .094, .4 * sin(N), 1.9, 1.22});
    S.Flute(69., {C.Part + .55, C.Land - .1, .09, -.2, .59, .91});
    const double Start = C.Land - .47;
    S.Drum(Start, .48, 48.);
    for (double N : {24., 36., 43., 48., 52., 59., 64., 67., 74.})
    {
        const double Pan = .52 * sin(N * .77);
        S.Strings(N, {Start, C.End - .79, .094, Pan, .57, 2.36}, .67);
        if (N > 40.)
            S.Choir(N, {Start, C.End - .4, .072, -Pan, 1.35, 2.8});
    }
    for (int I = 0; I < 4; ++I)
    {
        const double T = Start + I * .94;
        S.Horn(Memory[I] - 12., {T, T + 1.53, .116, .14, .22, .52});
        S.Flute(Memory[I] + 12., {T + .12, T + 1.33, .087, -.2, .13, .44});
    }
    S.Harp(64., C.End - 2.7, .091, -.11);
    S.Harp(71., C.End - 2.4, .068, .24);
}
} // namespace

void LoomScore(TArray<int16> &Out, const LoomCues &C)
{
    Score S(C.End + 3.4);
    Workshop(S, C);
    if (C.Patterns == 28) Completion(S, C);
    else if (C.Patterns == 22) North(S, C);
    else if (C.Patterns == 16) Strain(S, C);
    else if (C.Patterns == 8) Running(S, C);
    else Wilds(S, C);
    S.Finish(Out);
    // As loud as the other scenes. The busy ones come out of the mix louder.
    const double Level = C.Patterns == 4 ? .69 : C.Patterns == 8 ? .6 : C.Patterns == 22 ? .74 : C.Patterns == 28 ? .89 : 1.;
    for (int16 &Sample : Out)
        Sample = int16(Sample * Level);
}
} // namespace Cinema

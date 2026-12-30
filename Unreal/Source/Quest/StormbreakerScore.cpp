#include "Stormbreaker.h"
#include "Cinema.h"
#include "Score.h"

// The music for the forge. A cold hum on D under the wind. The hand on the anvil
// gives it a pulse, the lightning gives it a voice, and each blow of the hammer
// raises the chord by a step, until the last one lets it open into D major.
namespace Cinema
{
void StormbreakerScore(TArray<int16> &Out, double Seconds, const StormbreakerCues &Cue)
{
    Score S(Seconds);
    const double First = Cue.Blows[0], Last = Cue.Blows.Last();
    const auto Calm = [&](double T) { return T < Last ? 1. : FMath::Lerp(1., .35, Ease(T, Last, Cue.Rest)); };
    S.Wind(0., Seconds, 60., 420., [&](double T) { return .15 * (.65 + .25 * sin(T * .7) + .1 * sin(T * 2.1 + 1.)) * Ease(T, 0., .8) * Calm(T); }, 0., .3, 3);
    S.Wind(0., Seconds, 900., 3200., [&](double T) { return .028 * FMath::Square(.5 + .5 * sin(T * .61 + .8)) * Ease(T, 0., 1.) * Calm(T); }, .3, .4, 4);
    for (int I = 0; I < Cue.Steps.Num(); ++I)
        S.Step(Cue.Steps[I], .22, I % 2 ? .1 : -.1, true, 40 + I);
    // Thunder that stays far away.
    for (int I = 0; I < Cue.Bolts.Num(); ++I)
    {
        const double At = Cue.Bolts[I] + .35;
        S.Wind(At, At + 2.8, 32., 210., [&](double T) { const double Age = T - At; return .28 * exp(-Age * 1.5) * (.6 + .4 * sin(Age * 11. + I) * sin(Age * 5.)) * Ease(Age, 0., .1) * Calm(T); }, .5 * sin(I * 2.), .6, 171 + I);
    }

    // Cold iron, and one line that asks.
    S.Strings(26, {.2, Cue.Strike, .15, 0., 1.6, .3}, .15);
    S.Strings(33, {1.2, Cue.Strike, .08, .2, 2., .3}, .2);
    for (const auto &[Note, From, Until] : {TTuple<double, double, double>{62, 1.1, 2.3}, {65, 2.3, 3.1}, {64, 3.1, Cue.Touch - 1.}})
        S.Horn(Note, {From, Until, .07, -.2, .3, .6, .9});
    // The hand is on it. A heart starts in the iron.
    S.Bell(38, Cue.Touch, .16, 0., 5.);
    S.Bell(62, Cue.Touch, .035, .1, 4.);
    for (double At = Cue.Touch + .5, Gap = .78; At < Cue.Strike - .1; At += Gap, Gap = FMath::Max(.3, Gap * .87))
        S.Drum(At, .2 + .25 * Ease(At, Cue.Touch, Cue.Strike), 42.), S.Drum(At + .16, .14 + .12 * Ease(At, Cue.Touch, Cue.Strike), 38.);
    S.Crackle(Cue.Touch + .2, Cue.Strike, .25, 9);
    for (int I = 0; I < 9; ++I)
        S.Harp(TArray<double>{50, 57, 62, 65, 69, 74, 77, 81, 86}[I], FMath::Lerp(Cue.Touch + .3, Cue.Wake + .9, I / 8.), .1, .5 * sin(I * 1.9));
    for (double Note : {50., 57., 62., 65., 69.})
        S.Choir(Note, {Cue.Touch + .6, Cue.Strike, .06, .5 * sin(Note * 2.3), 1.8, .1, 1.1});
    S.Wind(Cue.Wake, Cue.Strike, 700., 6000., [&](double T) { return .2 * FMath::Square(Ease(T, Cue.Wake, Cue.Strike)); }, 0., .4, 21);

    const auto Crash = [&](double At, double Size, int Seed) {
        S.Drum(At, 1. * Size, 31.);
        S.Drum(At + .03, .6 * Size, 52.);
        S.Wind(At - .02, At + .6, 1500., 9500., [&](double T) { return .5 * Size * exp(-FMath::Max(0., T - At) * 9.) * Ease(T, At - .02, At); }, 0., .4, Seed);
        S.Wind(At, At + 2.6, 30., 300., [&](double T) { const double Age = T - At; return .6 * Size * exp(-Age * 1.6) * (.65 + .35 * sin(Age * 14.) * sin(Age * 6.)) * Ease(Age, 0., .05); }, 0., .5, Seed + 1);
    };
    Crash(Cue.Strike, 1., 60);
    // It stays. The hum of it goes on until the steel has taken all of it.
    S.Crackle(Cue.Strike, Last, .75, 10);
    S.Wind(Cue.Strike, Last, 1900., 8200., [&](double T) { return .085 * (.7 + .3 * sin(T * 117.) * sin(T * 31.)) * (1. - .7 * Ease(T, First, Last)); }, 0., .3, 22);
    S.Growl(Cue.Strike, Last, 73.4, 73.4, .22, 5);
    S.Strings(26, {Cue.Strike, First, .16, 0., .05, .2}, .5);
    for (double Note : {50., 57., 62., 64.})
        S.Strings(Note, {Cue.Strike + .2, Cue.Laid, .07, .5 * sin(Note * 1.7), .8, .3, .8}, .6);
    // The fist closes on it, and brings it down.
    S.Crackle(Cue.Seize, Cue.Seize + .7, .9, 11);
    S.Drum(Cue.Seize, .6, 46.);
    S.Horn(50, {Cue.Seize, Cue.Laid + .3, .13, 0., .1, .4});
    S.Horn(57, {Cue.Seize + .35, Cue.Laid + .3, .11, .2, .1, .4});
    S.Wind(Cue.Laid - .5, Cue.Laid + .1, 500., 5200., [&](double T) { return .2 * Swell(T, Cue.Laid - .5, Cue.Laid - .05, Cue.Laid, Cue.Laid + .1); }, 0., .2, 23);
    Crash(Cue.Laid, .35, 64);

    // Three blows. Each rings in the chord that it opens.
    const double Roots[] = {38., 41., 43.};
    const TArray<double> Over[] = {{50, 57, 62, 65}, {53, 60, 65, 69}, {55, 62, 67, 71}};
    for (int I = 0; I < 3; ++I)
    {
        const double At = Cue.Blows[I], Until = I < 2 ? Cue.Blows[I + 1] - .1 : Cue.Lift + .3, Size = .75 + .25 * I;
        S.Wind(At - .28, At, 400., 3200., [&](double T) { return .26 * Size * Swell(T, At - .28, At - .05, At - .02, At); }, .2, .1, 30 + I);
        S.Drum(At, .9 * Size, 58.);
        S.Drum(At, .5 * Size, 128.);
        for (double Note : {86.2, 91.8, 95.4, 101.7})
            S.Bell(Note + 2. * I, At, .075 * Size, .1, 2.2);
        S.Bell(Roots[I] + 24., At, .12 * Size, -.1, 3.4);
        Crash(At + .02, .45 + .3 * I, 70 + 3 * I);
        S.Strings(Roots[I] - 12., {At, Until, .17, 0., .03, .25}, .5);
        for (double Note : Over[I])
        {
            S.Horn(Note, {At, FMath::Lerp(At, Until, .8), .085, .3 * sin(Note), .03, .35});
            S.Strings(Note + 12., {At + .05, Until, .06, .5 * sin(Note * 1.7), .1, .3, .8}, .7);
        }
        for (double Beat = At + .3; Beat < Until - .3; Beat += .3)
            S.Drum(Beat, .26, 48.);
    }
    // Lifted, and all the sky answers to it.
    S.Wind(Cue.Lift + .2, Cue.Raise, 600., 7000., [&](double T) { return .15 * FMath::Square(Ease(T, Cue.Lift + .2, Cue.Raise)); }, 0., .4, 24);
    for (int I = 0; I < 7; ++I)
        S.Harp(TArray<double>{57, 62, 66, 69, 74, 78, 81}[I], FMath::Lerp(Cue.Lift + .4, Cue.Raise - .05, I / 6.), .12, .5 * sin(I * 1.9));
    Crash(Cue.Raise, .9, 90);
    S.Crackle(Cue.Raise, Cue.Rest - .4, .6, 12);
    for (double Note : {26., 38., 50., 57., 62., 66., 69., 74., 78.})
    {
        S.Strings(Note, {Cue.Raise, Cue.Rest + 1.4, Note < 46 ? .15 : .085, .5 * sin(Note * 1.7), .05, 2.2, .8}, .75);
        if (Note > 36 && Note < 70)
            S.Horn(Note, {Cue.Raise, Cue.Rest + .3, .09, .3 * sin(Note), .04, 1.2});
        if (Note > 48)
            S.Choir(Note, {Cue.Raise, Cue.Rest + 1., .07, .5 * sin(Note * 2.3), .15, 2., 1.1});
    }
    // Quiet, and the blade still hums a little.
    S.Strings(38, {Cue.Rest, Seconds + 12., .1, 0., 1.4, 3.}, .2);
    S.Strings(69, {Cue.Rest + .6, Seconds + 12., .045, .2, 1.8, 3.}, .3);
    for (const auto &[Note, Late] : {TPair<double, double>{74., .7}, {78., 1.35}, {81., 2.}, {86., 3.1}})
        S.Harp(Note, Cue.Rest + Late, .11, .3 * sin(Note)), S.Bell(Note, Cue.Rest + Late, .02, .2, 3.);
    S.Finish(Out);
}
} // namespace Cinema

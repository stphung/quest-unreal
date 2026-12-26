#include "Depths.h"
#include "Score.h"

// The music for the finding of the Deep. One high note over an empty plain,
// a stair that breathes, a tune for the captain, and then a fall that takes
// the notes down with it.
namespace Cinema
{
void DeepScore(TArray<int16> &Out, double Seconds, const DeepCues &Cue)
{
    Score S(Seconds);
    S.Wind(0., Cue.Drop, 260., 1500., [&](double T) { return .055 * (.6 + .3 * sin(T * .7) + .1 * sin(T * 2.3)) * Ease(T, 0., 1.4) * (1. - .6 * Ease(T, Cue.Give, Cue.Under)); }, 0., .4, 3);
    int Foot = 0;
    for (const double At : Cue.Steps)
        S.Step(At, .28, Foot % 2 ? .08 : -.08, true, Foot), ++Foot;
    // Out here: a wide fifth, and stars.
    S.Strings(45, {.2, Cue.Give, .07, -.3, 1.8, 1.2}, .2);
    S.Strings(76, {.4, Cue.Give + .4, .035, .3, 1.8, 1.4}, .5);
    S.Strings(83, {1.2, Cue.Give + .2, .024, -.2, 1.6, 1.4}, .5);
    S.Choir(57, {.4, Cue.Give, .035, 0., 1.6, 1.2, .9});
    for (const auto &[Note, At] : {TTuple<double, double>{88, .7}, {83, 1.35}, {95, 1.9}, {90, 2.5}})
        S.Bell(Note, At, .018, .6 * sin(Note), 2.4);
    // The ground goes, and the hollow under it answers.
    for (double Off : {-.42, -.25, -.12})
        S.Wind(Cue.Give + Off, Cue.Give + Off + .2, 1100., 8000., [&](double T) { return .24 * exp(-(T - Cue.Give - Off) * 32.); }, .5 * sin(Off * 30.), .3, 40 + int(Off * 100.));
    S.Drum(Cue.Give, .6, 42.);
    S.Wind(Cue.Give, Cue.Under + .6, 70., 1700., [&](double T) { return .36 * exp(-FMath::Max(0., T - Cue.Give) * 1.35) * Ease(T, Cue.Give, Cue.Give + .06); }, 0., .5, 21);
    FRandomStream Pick(12);
    for (int I = 0; I < 24; ++I)
    {
        const double At = Cue.Give + .28 + .095 * I + .08 * Pick.FRand();
        S.Drum(At, .22 * exp(-I * .10), 54. + 60. * Pick.FRand());
        S.Step(At, .42 * exp(-I * .09), Pick.FRandRange(-.6f, .6f), true, 60 + I);
    }
    // A cold breath from below, and footsteps in it.
    S.Wind(Cue.Under - .7, Cue.Talk, 90., 420., [&](double T) { return .20 * Swell(T, Cue.Under - .7, Cue.Under + .5, Cue.Meet, Cue.Talk) * (.8 + .2 * sin(T * 1.9)); }, 0., .7, 31);
    for (int I = 0; I < Cue.Climb.Num(); ++I)
    {
        const double At = Cue.Climb[I], Near = Ease(At, Cue.Under - .5, Cue.Talk);
        S.Step(At, .10 + .26 * Near, .15, true, 200 + I);
        S.Bell(98 + (I % 2), At + .06, .006 + .006 * Near, .2, .25); // The lantern swings on its ring.
    }
    S.Strings(38, {Cue.Under - .6, Cue.Meet + 1.6, .11, -.2, 1.2, 1.2}, .14);
    S.Strings(39, {Cue.Under + .6, Cue.Meet, .035, .3, 1., .8}, .2);
    S.Drum(Cue.Under, .24, 44.);
    for (const auto &[Note, From, Until] : {TTuple<double, double, double>{50, Cue.Meet - .2, Cue.Meet + 1.1}, {53, Cue.Meet + 1.15, Cue.Meet + 1.8}, {57, Cue.Meet + 1.85, Cue.Talk - .2}, {55, Cue.Talk - .1, Cue.Talk + 1.4}, {53, Cue.Talk + 1.45, Cue.Talk + 2.3}, {50, Cue.Talk + 2.4, Cue.Drop - .5}})
    {
        // The captain's tune, low and a little worn.
        S.Horn(Note, {From, Until, .12, -.1, .12, .5});
        S.Strings(Note - 12, {From, Until, .07, .2, .2, .5}, .2);
    }
    for (const auto &[Note, Level] : {TTuple<double, double>{38, .09}, {45, .06}, {50, .045}, {57, .035}, {62, .03}})
        S.Strings(Note, {Cue.Meet + 1.5, Cue.Drop - .2, Level, .5 * sin(Note), 1.6, .8}, .3);
    for (int I = 0; I < 9; ++I)
        S.Harp(TArray<double>{62, 65, 69, 74, 72, 69, 65, 67, 69}[I], Cue.Talk + .5 + .46 * I, .05, .5 * sin(I * 2.));
    // Paper.
    S.Wind(Cue.Talk + .5, Cue.Talk + 1.6, 1500., 7000., [&](double T) { return .05 * (.5 + .5 * sin(T * 47.)) * Swell(T, Cue.Talk + .5, Cue.Talk + .7, Cue.Talk + 1.2, Cue.Talk + 1.6); }, .2, .1, 44);

    // The fall. Every floor passes with a rush, and the chord sinks.
    const double Go = Cue.Drop + .55;
    S.Crackle(Cue.Drop, Go + 2.4, .16, 91);
    S.Wind(Go, Cue.Edge + .8, 120., 1900., [&](double T) { return .22 * Swell(T, Go, Go + 2.6, Cue.Edge - 1.6, Cue.Edge + .8); }, 0., .5, 51);
    double At = Go;
    for (int I = 1; I < 17 && At < Cue.Edge; ++I)
    {
        while (1500. * 1500. / 620. * FMath::Loge(cosh(620. * (At - Go) / 1500.)) < 560. * I - 230.)
            At += .004;
        const double Here = At;
        S.Wind(Here - .1, Here + .3, 200., 2600., [&](double T) { return .15 * exp(-FMath::Square((T - Here) / .075)) * exp(-I * .06); }, .5 * sin(I * 2.), .5, 300 + I);
        S.Harp(TArray<double>{86, 81, 77, 74, 69, 65, 62, 57}[(I - 1) % 8] - 12 * ((I - 1) / 8), Here, .075, .6 * sin(I * 1.7));
    }
    struct Chord
    {
        double From, Until, Size;
        TArray<double> Notes;
    };
    const Chord Song[] = {{Go - .1, Go + 2., .7, {38, 50, 57, 62, 65}},
                          {Go + 1.95, Go + 3.8, .85, {34, 46, 53, 58, 62, 65}},
                          {Go + 3.75, Go + 5.6, 1., {31, 43, 50, 55, 58, 62}},
                          {Go + 5.55, Cue.Edge + 1.2, .9, {33, 45, 52, 57, 61}},
                          {Cue.Edge + 1.15, Seconds - 1.8, 1.05, {26, 38, 45, 50, 57, 62, 65, 69}}};
    for (const Chord &C : Song)
        for (const double Note : C.Notes)
        {
            S.Strings(Note, {C.From, C.Until, C.Size * (Note < 46 ? .12 : .06), .6 * sin(Note * 1.7), .35, .8}, .25 + .3 * C.Size);
            if (Note > 48)
                S.Choir(Note, {C.From, C.Until, .042 * C.Size, .5 * sin(Note * 2.3), .5, .9, .9});
            else if (C.Size > .8)
                S.Horn(Note, {C.From, C.Until, .07 * C.Size, .3 * sin(Note), .3, .7});
        }
    S.Drum(Cue.Edge + 1.2, .5, 36.);
    S.Bell(74, Cue.Edge + 1.2, .05, .1, 4.4);
    for (const auto &[Note, From, Until] : {TTuple<double, double, double>{62, Cue.Edge + 1.3, Cue.Edge + 2.4}, {65, Cue.Edge + 2.45, Cue.Edge + 3.}, {69, Cue.Edge + 3.05, Cue.Edge + 6.}})
        S.Horn(Note - 12, {From, Until, .13, -.1, .12, .6});
    S.Wind(Cue.Edge, Seconds, 40., 260., [&](double T) { return .14 * Ease(T, Cue.Edge, Cue.Edge + 2.) * (.8 + .2 * sin(T * .9)); }, 0., .7, 81);
    S.Finish(Out);
    // As loud as the scene of the Haven.
    for (int16 &Sample : Out)
        Sample = int16(Sample * .84);
}
} // namespace Cinema

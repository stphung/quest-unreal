#include "Cinema.h"
#include "Score.h"

namespace Cinema
{
// Low and close, as if the fog lay on the instruments too. Two hauls of the
// same three notes: the first falls back, the second gets through. The room
// opens with the wingbeat, and ends with the phrase of the first Ascension.
void HauledWingsScore(TArray<int16> &Out, const Script &Lines, double Seconds, TConstArrayView<double> Steps)
{
    constexpr double Stir = 5.2, Slip = 9.3, Snap = 10.75, Strain = 12.95, Tear = 14.3;
    constexpr double Beat = 16.9, Land = 19.5, Shake = 20.75, Lit = 21.55;
    Score S(Lines.Now(Seconds));
    S.Follow([&](double T) { return Lines.Now(T); }, [&](double T) { return Lines.Story(T); });
    S.Wind(0., Seconds, 90., 420., [&](double T) {
        return .032 * Ease(T, 0., .7) * (1. - Ease(T, Seconds - 1.8, Seconds)) * (1. + 1.2 * Swell(T, Beat, Beat + .4, 18., Land));
    }, 0., .7, 5);
    const auto Splash = [&](double At, double Long, double Size, double Low, double High, double Pan, int Seed) {
        S.Wind(At, At + Long, Low, High, [&](double T) { return Size * Swell(T, At, At + .08 * Long, At + .15 * Long, At + Long); }, Pan, .35, Seed);
    };
    const auto Breath = [&](double At, double Long, double Size, int Seed) {
        S.Wind(At, At + Long, 700., 2500., [&](double T) { return Size * Swell(T, At, At + .3 * Long, At + .45 * Long, At + Long); }, 0., .08, Seed);
    };
    // Every step rings for a long time. Then there are no more of them.
    int Count = 0;
    for (const double At : Steps)
    {
        S.Step(At, At > Tear ? .3 : .13, -.1, false, ++Count);
        Splash(At, .5, At > Tear ? .2 : .07, 420., 4200., -.1, 20 + Count);
        if (At < Tear)
            S.Bell(59 + (Count % 2) * 5, At + .05, .034, .2 * sin(Count), 4.5);
    }
    S.Strings(35, {.4, Slip, .06, -.2, 1.8, 1.}, .1);
    S.Strings(42, {1.9, Slip, .035, .25, 1.6, 1.}, .1);

    // From above. One slow heart, far below, and a breath that is not the hero's.
    for (const double At : {3.95, Stir, Stir + 1.35})
    {
        S.Drum(At, .34, 29.);
        S.Drum(At + .3, .19, 27.);
    }
    for (const int N : {47, 54, 57, 62})
        S.Choir(N, {3.9 + .06 * (N - 47), 7.8, .042, .5 * sin(N), 1.4, 1.2, .95});
    S.Wind(Stir - .1, Stir + 2.2, 50., 380., [&](double T) { return .17 * Swell(T, Stir - .1, Stir + .9, Stir + 1.1, Stir + 2.2); }, 0., .8, 31);
    S.Bell(74, Stir + .75, .03, .3, 5.);
    S.Bell(66, Stir + 1.3, .026, -.3, 5.);

    // Down on one knee, both arms in, and the fists close.
    S.Step(8.15, .2, .05, false, 41);
    Splash(8.68, .8, .13, 300., 3600., .1, 42);
    S.Drum(8.95, .16, 48.);
    Breath(8.72, .5, .055, 43);
    // The boot slides before anything else moves.
    S.Wind(Slip, Slip + .5, 900., 5200., [&](double T) { return .085 * Swell(T, Slip, Slip + .1, Slip + .3, Slip + .5); }, .15, .3, 44);
    // The skin of the lake creaks like leather, higher as it stretches.
    const auto Creak = [&](double From, double Until, double Size, int Seed) {
        FRandomStream Pick(Seed);
        for (double At = From; At < Until; At += Pick.FRandRange(.045, .13))
        {
            const double U = (At - From) / (Until - From), Low = 190. + 330. * U + Pick.FRandRange(-40., 40.), Long = Pick.FRandRange(.05, .11);
            S.Wind(At, At + Long, Low, Low * 1.35, [&](double T) { return Size * (.5 + .7 * U) * Swell(T, At, At + .012, At + .02, At + Long); }, .3 * sin(At * 9.), .25, Seed + int(At * 100.));
        }
    };
    Creak(Slip + .2, Snap, .3, 45);
    for (const int N : {35, 42})
        S.Strings(N, {Slip, Snap, .1, .4 * sin(N), .5, .05}, .6);
    S.Horn(47, {Slip + .1, 10.1, .075, -.2, .2, .12});
    S.Horn(50, {10.1, 10.45, .085, -.2, .1, .1});
    S.Horn(52, {10.45, Snap, .095, -.2, .1, .04});
    // It pulls back.
    S.Drum(Snap + .04, .62, 34.);
    S.Wind(Snap, Snap + 1.1, 60., 1100., [&](double T) { return .3 * Swell(T, Snap, Snap + .12, Snap + .22, Snap + 1.1); }, 0., .5, 46);
    Splash(Snap + .22, 1., .26, 260., 3900., -.1, 47);
    Breath(11.12, .28, .09, 48);
    for (int I = 0; I < 7; ++I)
        S.Bell(86 + (I * 5) % 9, 11.3 + .13 * I + .02 * I * I, .009, .6 * sin(I * 2.), .7);
    Splash(12.32, .7, .14, 300., 4000., -.1, 49);
    S.Step(12.58, .24, -.05, false, 50);
    Breath(12.42, .5, .075, 51);

    // Again, with the whole orchestra under the legs.
    Creak(Strain, Tear, .36, 60);
    for (const int N : {23, 35, 42, 47})
        S.Strings(N, {Strain - .1, Tear, .105, .4 * sin(N), .9, .05}, .65);
    S.Horn(47, {Strain, 13.4, .09, -.2, .15, .1});
    S.Horn(50, {13.4, 13.8, .1, -.2, .1, .1});
    S.Horn(52, {13.8, 14.08, .11, -.2, .08, .06});
    S.Horn(54, {14.08, Tear + .08, .13, -.2, .06, .05});
    for (int I = 0; I < 6; ++I)
        S.Drum(Strain + .1 + 1.3 * FMath::Sqrt(I / 6.), .12 + .04 * I, 41.);
    // A long tear, then all the water that was in them.
    S.Wind(Tear, Tear + .55, 700., 7200., [&](double T) { return .34 * Swell(T, Tear, Tear + .03, Tear + .1, Tear + .55); }, 0., .4, 61);
    S.Drum(Tear, .7, 37.);
    S.Wind(Tear + .06, Beat, 160., 4300., [&](double T) { return .23 * Ease(T, Tear + .06, Tear + .3) * exp(-(T - Tear) * .8) * (1. - Ease(T, Beat - .2, Beat)); }, .1, .5, 62);
    for (const int N : {35, 47, 54, 59})
        S.Strings(N, {Tear + .05, 16.2, .07, .5 * sin(N), .1, 1.2}, .4);
    for (int I = 0; I < 3; ++I)
        Breath(15.05 + .56 * I, .4, .06 - .008 * I, 63 + I);

    // The knees load. One beat, and there is a sky.
    S.Strings(42, {16., Beat, .09, 0., .7, .05}, .7);
    S.Wind(16.15, Beat, 60., 700., [&](double T) { return .17 * FMath::Square(Ease(T, 16.15, Beat)); }, 0., .5, 70);
    for (const auto &[Hz, Size] : {TPair<double, double>{31., .9}, {46., .6}})
        S.Drum(Beat + .03, Size, Hz);
    S.Wind(Beat, Beat + 1.9, 50., 2600., [&](double T) { return .42 * Ease(T, Beat, Beat + .04) * exp(-(T - Beat) * 2.1) * (1. - Ease(T, Beat + 1.6, Beat + 1.9)); }, 0., .8, 71);
    for (const int N : {35, 47, 54, 59, 66, 69, 74, 78})
    {
        S.Strings(N, {Beat + .06, Land + .6, N < 50 ? .1 : .06, .6 * sin(N), .25, 1.5}, .55);
        if (N > 50)
            S.Choir(N, {Beat + .1, Land + 1., .05, .6 * cos(N), .4, 1.7, .95});
    }
    S.Horn(59, {17.1, 17.75, .12, -.25, .1, .2});
    S.Horn(66, {17.75, 19., .13, -.25, .12, .7});
    S.Drum(18.12, .4, 44.);
    Splash(18.05, .5, .12, 70., 900., 0., 72);
    for (int I = 0; I < 9; ++I)
        S.Harp(66 + (I * 7) % 17, 17.5 + .11 * I, .03, .7 * sin(I * 1.7));

    // Down in their own rain.
    for (const double At : {19.12, 19.36})
        Splash(At, .35, .13, 70., 800., 0., int(At * 100.));
    S.Drum(Land, .6, 38.);
    Splash(Land, 1.1, .27, 180., 3900., 0., 80);
    for (int I = 0; I < 26; ++I)
    {
        const double At = Land + .4 + 3. * FMath::Square(I / 26.);
        Splash(At, .22, .05 - .0012 * I, 1200., 6400., .8 * sin(I * 2.1), 81 + I);
        if (I % 3 == 0)
            S.Bell(83 + (I * 5) % 12, At + .02, .011, .7 * sin(I * 2.1), 1.2);
    }
    for (int I = 0; I < 5; ++I)
        Breath(19.85 + .59 * I, .42, .055 - .007 * I, 110 + I);
    S.Wind(Shake, Shake + .8, 250., 2600., [&](double T) { return .13 * Swell(T, Shake, Shake + .1, Shake + .3, Shake + .8) * (.55 + .45 * sin((T - Shake) * 68.)); }, 0., .3, 120);
    // Over there somebody has woken up.
    S.Bell(78, Lit, .05, .35, 3.);
    S.Bell(83, Lit + .16, .03, .4, 3.);
    for (const int N : {47, 54, 57, 62})
        S.Strings(N, {Land + .9, Seconds - .9, .042, .5 * sin(N), 1.2, 1.1}, .25);
    // The phrase from the first Ascension, once.
    S.Horn(54, {Lit + .3, 22.45, .085, -.25, .2, .35});
    S.Horn(50, {22.45, 22.9, .085, -.25, .12, .35});
    S.Horn(49, {22.9, Seconds - .5, .09, -.25, .15, .6});
    S.Finish(Out, 2.1);
}
} // namespace Cinema

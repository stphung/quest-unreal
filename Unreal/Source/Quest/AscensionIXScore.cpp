#include "Cinema.h"
#include "Score.h"

namespace Cinema
{
// The stars are single high notes that find each other and become a chord.
// One blow ends it, a tone presses until it breaks, and the voices leave one
// by one. The low horn plays the phrase of the first Ascension at the end.
void StarGiantScore(TArray<int16> &Out, const Script &Lines, double Seconds, TConstArrayView<double> Steps)
{
    constexpr double Gather = 3.8, Draw = 6.6, Pace = 8.6, Test = 9.6, Blow = 11.9, Knee = 13.55, Low = 15.2, Bind = 16.2;
    constexpr double Rise = 17.9, Haul = 18.2, Turned = 19.85, Quiet = 20.8, Homage = 22.1, Answer = 24.6, Pour = 25.4;
    Score S(Lines.Now(Seconds));
    S.Follow([&](double T) { return Lines.Now(T); }, [&](double T) { return Lines.Story(T); });
    // Almost no wind. It stops for the blow and comes back after it.
    S.Wind(0., Seconds, 130., 620., [&](double T) {
        return .03 * Ease(T, 0., .5) * (1. - .8 * Swell(T, Blow, Blow + .3, Quiet, 23.)) * (1. - Ease(T, Seconds - 2., Seconds));
    }, .1, .6, 5);
    const auto Water = [&](double At, double Size, double Pan, int Seed) {
        S.Wind(At, At + .51, 490., 4900., [&](double T) { return Size * Swell(T, At, At + .05, At + .06, At + .47); }, Pan, .31, Seed);
    };
    int Count = 0;
    for (const double At : Steps)
    {
        S.Step(At, .13, -.1, false, ++Count);
        Water(At, .08, -.1, Count);
        S.Bell(83 + (Count % 3) * 2, At + .07, .012, -.1, .9);
    }

    // One star. Then another. Then all of them.
    S.Strings(35, {.3, Gather + 2., .07, -.2, 1.4, 1.6}, .15);
    S.Bell(90, 2.4, .06, .28, 4.);
    S.Bell(85, 3., .055, -.32, 4.);
    S.Bell(97, 3.25, .035, .5, 3.);
    S.Bell(92, 3.55, .035, -.5, 3.);
    constexpr int Scale[] = {71, 73, 76, 78, 80, 83, 85, 88, 90, 92, 95};
    FRandomStream Pick(44);
    for (int I = 0; I < 46; ++I)
    {
        // Loose at first, and closer to the chord with every one that lands.
        const double U = I / 45., At = Gather + .1 + 3.6 * FMath::Sqrt(U);
        const int Note = U > .55 ? (I % 4 == 0 ? 71 : I % 4 == 1 ? 78 : I % 4 == 2 ? 83 : 87) : Scale[Pick.RandHelper(UE_ARRAY_COUNT(Scale))];
        (I % 2 ? S.Bell(Note, At, .017 + .012 * U, Pick.FRandRange(-.8, .8), 2.2) : S.Harp(Note, At, .026 + .014 * U, Pick.FRandRange(-.7, .7)));
    }
    for (const int N : {47, 54, 59, 66, 71, 75})
    {
        const double From = Gather + .5 + (N - 47) * .055;
        S.Choir(N, {From, Test + .4, .05, .4 * sin(N), 1.3, .9, .95});
        S.Strings(N - 12, {From + .4, Test + .5, .056, .4 * cos(N), 1.5, .5}, .3);
    }
    // The hero draws. Half a second later so does the sky, much lower.
    const auto Blade = [&](double At, double Size, double Low1, double High) {
        S.Wind(At, At + .8, Low1, High, [&](double T) { return Size * Swell(T, At, At + .2, At + .3, At + .8); }, .1, .5, int(At * 10.));
    };
    Blade(Draw, .06, 2200., 7000.);
    S.Bell(95, Draw + .3, .025, .1, 1.1);
    Blade(Draw + .5, .16, 160., 900.);
    S.Drum(Draw + .8, .25, 36.);
    // A step of each, over the water and over a mountain.
    S.Step(Pace + .3, .15, -.1, false, 41);
    S.Step(Pace + .55, .13, .1, false, 42);
    S.Drum(Pace + .9, .42, 31.);
    S.Drum(Pace + 1.05, .33, 34.);
    Blade(Test + .2, .09, 700., 3800.);
    // This swing does not stop.
    S.Wind(Test + .7, Blow + .1, 50., 900., [&](double T) { return .36 * FMath::Square(Ease(T, Test + .7, Blow)) * (T < Blow ? 1. : 0.); }, 0., .6, 71);
    S.Wind(Test + 1., Blow + .1, 600., 4200., [&](double T) { return .15 * FMath::Cube(Ease(T, Test + 1., Blow)) * (T < Blow ? 1. : 0.); }, .2, .4, 72);
    for (const int N : {30, 42, 49})
        S.Strings(N, {Test + .6, Blow - .06, .1, .3 * sin(N), 1.6, .08}, .6);

    // One blow. Three drums at once, a bell as large as the valley, and the
    // echo that goes round the lake and comes back.
    for (const auto &[Hz, Size] : {TPair<double, double>{27., .95}, {39., .8}, {58., .5}})
        S.Drum(Blow, Size, Hz);
    S.Bell(47, Blow, .17, 0., 6.);
    S.Bell(59, Blow, .1, .2, 5.);
    S.Bell(95, Blow, .05, -.1, 1.2);
    S.Wind(Blow, Blow + 2.4, 40., 1500., [&](double T) { return .4 * exp(-(T - Blow) * 2.3) * Ease(T, Blow, Blow + .02); }, 0., .8, 73);
    for (int I = 1; I < 5; ++I)
        S.Drum(Blow + .74 * I, .3 / I, 30. + 2. * I);
    // The tone that presses. It climbs by half steps as the elbows fold, and
    // tightens again on the way up.
    for (const int N : {35, 41, 42})
        S.Strings(N, {Blow + .3, Turned - .04, .085, .5 * sin(N), .8, .07}, .7);
    constexpr double Climb[] = {Blow + .4, Knee, Low, Bind + .9, Rise, Rise + .55, Rise + 1.05, Rise + 1.5, Turned};
    for (int I = 0; I + 1 < int(UE_ARRAY_COUNT(Climb)); ++I)
    {
        const double Size = .05 + .007 * I;
        S.Strings(59 + I, {Climb[I], Climb[I + 1], Size, -.3, .2, .1}, .75);
        S.Strings(65 + I, {Climb[I], Climb[I + 1], Size * .8, .3, .2, .1}, .75);
        if (I > 3)
            S.Horn(47 + I, {Climb[I], Climb[I + 1], .07, 0., .1, .12});
    }
    S.Step(Knee + .42, .3, 0., false, 43);
    Water(Knee + .42, .2, 0., 44);
    S.Drum(Knee + .42, .3, 50.);
    // Short breaths under the load, and one that is held.
    const auto Breath = [&](double At, double Long, double Size, int Seed) {
        S.Wind(At, At + Long, 700., 2600., [&](double T) { return Size * Swell(T, At, At + .3 * Long, At + .45 * Long, At + Long); }, 0., .08, Seed);
    };
    for (int I = 0; I < 7; ++I)
        Breath(12.7 + .49 * I, .34, .035, 80 + I);
    Breath(Rise - .55, .5, .06, 88);

    // Twenty-two strands wind round the grip and draw tight, one after the
    // other. The last pull is the string of a bow.
    for (int I = 0; I < 11; ++I)
        S.Harp(54 + (I * 5) % 12, Bind + .2 + .115 * I, .03 + .003 * I, .5 * sin(I * 1.3));
    S.Strings(47, {Bind + 1.4, Rise + .1, .09, 0., .05, .2}, .9);
    // The wings break out of the water and push once.
    S.Wind(Haul, Haul + 1.1, 200., 3400., [&](double T) { return .2 * Swell(T, Haul, Haul + .3, Haul + .4, Haul + 1.1); }, 0., .5, 89);
    S.Drum(Haul + 1., .55, 42.);
    S.Wind(Haul + .8, Haul + 1.7, 50., 800., [&](double T) { return .26 * Swell(T, Haul + .8, Haul + 1.02, Haul + 1.1, Haul + 1.7); }, 0., .6, 90);

    // It breaks open: the blade goes into the lake, and the water falls shut.
    for (const int N : {35, 47, 54, 59, 63, 66, 71, 78})
    {
        S.Strings(N, {Turned, Quiet + .9, N < 50 ? .11 : .062, .5 * sin(N), .05, 1.4}, .6);
        if (N > 50)
            S.Choir(N, {Turned, Quiet + 1.1, .05, .5 * cos(N), .1, 1.6, .95});
    }
    S.Drum(Turned + .05, .75, 33.);
    S.Wind(Turned, Quiet + 1.4, 70., 3800., [&](double T) { return .33 * Swell(T, Turned, Turned + .12, Turned + .35, Quiet + 1.3); }, -.35, .6, 91);
    S.Drum(20.72, .62, 40.);
    for (int I = 0; I < 14; ++I)
        Water(20.9 + .17 * I + .012 * I * I, .07 - .004 * I, .7 * sin(I * 2.1), 92 + I);
    // Both breathe. The hero is quick and the sky is slow.
    for (int I = 0; I < 4; ++I)
        Breath(21.05 + .62 * I, .42, .04 - .007 * I, 110 + I);

    // Step by step it goes quiet, until it has knelt.
    constexpr int Leaving[] = {42, 49, 54, 61, 66, 73};
    for (int I = 0; I < int(UE_ARRAY_COUNT(Leaving)); ++I)
        S.Choir(Leaving[I], {Homage - .5, 23.1 + .42 * (5 - I), .05, .4 * sin(I * 2.), .9, .7, .95});
    S.Drum(23.5, .4, 28.);
    S.Drum(24., .27, 31.);
    S.Strings(30, {Homage, Answer + .6, .075, 0., 1.1, 1.2}, .15);
    S.Bell(66, Answer + .5, .05, 0., 4.);

    // A thousand small bells, fewer and fewer.
    for (int I = 0; I < 150; ++I)
    {
        const double U = Pick.FRand(), At = Pour + .5 + 3.5 * FMath::Pow(U, 1.35);
        S.Bell(Scale[Pick.RandHelper(UE_ARRAY_COUNT(Scale))] + (I % 3 ? 0 : 12), At, .011 * (1. - .5 * U), Pick.FRandRange(-.9, .9), 1.5);
    }
    S.Wind(Pour + .2, 29.2, 1500., 6500., [&](double T) { return .05 * Swell(T, Pour + .2, 26.4, 27.1, 29.2); }, 0., .7, 120);
    for (const int N : {47, 54, 59, 63, 66})
        S.Strings(N, {Pour + .5, Seconds - 1.1, .05, .4 * sin(N), 1.4, 1.}, .3);
    S.Choir(71, {Pour + .9, 28.4, .04, .2, 1.3, 1.6, .95});
    // The phrase from the first Ascension, once.
    S.Horn(54, {27.3, 28.25, .1, -.25, .24, .5});
    S.Horn(50, {28.25, 28.8, .1, -.25, .15, .45});
    S.Horn(49, {28.8, Seconds - 1.1, .105, -.25, .22, .9});
    Blade(27.6, .045, 1800., 6000.);
    S.Finish(Out, 2.6);
}
} // namespace Cinema

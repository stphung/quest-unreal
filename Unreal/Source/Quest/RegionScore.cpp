#include "RegionOpens.h"
#include "Score.h"

// The music for the opening of a region. It starts almost without any, among
// drips and footsteps, and finds its chord when the core wakes. Key is the
// lowest note, so that every region sounds like itself.
namespace Cinema
{
void RegionScore(TArray<int16> &Out, double Seconds, double Key)
{
    using R = RegionOpens;
    Score S(Seconds);
    // The air of a deep room, and heat behind a wall.
    S.Wind(0., R::Land, 60., 340., [](double T) { return (.10 + .05 * sin(T * .7)) * Ease(T, 0., 1.4) * (1. - .5 * Ease(T, R::Climb, R::Land)); }, 0., .5, 11);
    S.Wind(R::Warm, R::Break + .4, 34., 120., [](double T) { return .34 * FMath::Square(Ease(T, R::Warm, R::Break)) * (.7 + .3 * sin(T * 21.)); }, 0., .3, 12);
    for (const auto &[At, Note, Pan] : {TTuple<double, double, double>{.5, 91., -.6}, {1.9, 88., .7}, {3.0, 93., .2}, {7.8, 90., -.5}, {8.7, 86., .6}})
        S.Bell(Note, At, .010, Pan, .5);
    int Foot = 0;
    for (const double At : {.35, .99, 1.62, 2.22})
        S.Step(At, .30, Foot % 2 ? .12 : -.12, true, Foot), ++Foot;
    for (const double At : {7.45, 7.9})
        S.Step(At, .24, .2, true, 9 + int(At * 10.));
    S.Strings(Key, {.3, R::Break - .3, .10, -.2, 2.2, .9}, .12);
    S.Strings(Key + 12, {1.4, R::Break - .2, .055, .25, 1.6, .8}, .14);
    S.Strings(Key + 13, {2.9, R::Break, .040, -.3, 1.6, .5}, .22);
    // Stone cracks, and then it goes.
    for (const auto &[At, Level] : {TTuple<double, double>{2.7, .12}, {3.35, .2}, {3.8, .2}, {4.15, .3}, {4.4, .34}, {4.55, .3}})
    {
        S.Wind(At, At + .22, 900., 7000., [&](double T) { return Level * exp(-(T - At) * 34.); }, .4 * sin(At * 9.), .35, int(At * 100.));
        S.Drum(At, Level * .5, 74.);
    }
    S.Drum(R::Break, .62, 44.);
    S.Wind(R::Break - .02, R::Gaze + .4, 60., 1500., [](double T) { return .42 * exp(-FMath::Max(0., T - R::Break) * 1.5) * Ease(T, R::Break - .02, R::Break + .05); }, 0., .5, 21);
    FRandomStream Pick(31);
    for (int I = 0; I < 26; ++I)
    {
        // Blocks strike the walls on their way down, each fainter than the last.
        const double At = R::Break + .12 + .1 * I + .1 * Pick.FRand();
        S.Drum(At, .20 * exp(-I * .10), 58. + 60. * Pick.FRand());
        S.Step(At, .35 * exp(-I * .09), Pick.FRandRange(-.6f, .6f), true, 40 + I);
    }
    // The core. A breath, a spark that fails, and then the chord.
    S.Strings(Key + 24, {R::Gaze, R::Ignite + .3, .04, .1, 1., .6}, .2);
    S.Choir(Key + 24, {R::Gaze + .4, R::Ignite + .2, .04, -.1, 1.2, .5, .9});
    S.Bell(Key + 48, R::Ignite, .07, 0., 1.4);
    S.Drum(R::Ignite, .2, 60.);
    S.Wind(R::Ignite + .15, R::Face + .6, 40., 420., [](double T) { return .40 * Swell(T, R::Ignite + .15, R::Ignite + .7, R::Ignite + 1.1, R::Face + .6); }, 0., .5, 33);
    S.Drum(R::Ignite + .5, .55, 40.);
    struct Chord
    {
        double From, Until, Size;
        TArray<double> Notes;
    };
    const Chord Song[] = {{R::Ignite + .45, R::Climb, .62, {0, 12, 19, 24, 27, 31}},
                          {R::Climb - .05, 16.05, .62, {-4, 8, 20, 24, 27, 32}},
                          {16., R::Land + .05, .85, {-2, 10, 22, 26, 29, 34, 38}},
                          {R::Land, R::Split + .5, .34, {0, 12, 19}},
                          {R::Split + .5, R::Along + 1.2, 1.15, {0, 12, 19, 24, 27, 31, 36}},
                          {R::Along + 1.15, R::Wide, 1.2, {-4, 8, 15, 20, 24, 27, 32, 36}},
                          {R::Wide - .05, R::Wide + 1.75, 1.2, {-2, 10, 17, 22, 26, 29, 34, 38}},
                          {R::Wide + 1.7, R::Rest + 1.6, 1.05, {0, 12, 19, 24, 28, 31, 36, 40}}};
    for (const Chord &C : Song)
        for (const double Step : C.Notes)
        {
            const double Note = Key + Step, Weight = C.Size * (Step < 13. ? .12 : .06);
            S.Strings(Note, {C.From, C.Until, Weight, .6 * sin(Note * 1.7), C.Size > 1. ? .14 : .45, .7}, .22 + .35 * C.Size);
            if (Step > 11. && C.Size > .6)
                S.Choir(Note, {C.From, C.Until, .046 * C.Size, .5 * sin(Note * 2.3), .45, .8, .9});
            if (Step < 30. && C.Size > .8)
                S.Horn(Note, {C.From, C.Until, .07 * C.Size, .3 * sin(Note), .25, .6});
        }
    // The light climbs, and the strings with it.
    for (int I = 0; I < 22; ++I)
    {
        static constexpr double Scale[] = {0, 3, 7, 10, 12, 15, 19, 22, 24, 27, 31, 34};
        const double At = R::Climb + 3. * FMath::Pow(I / 22., .8);
        S.Harp(Key + 12 + Scale[I % 12] + 12 * (I / 12), At, .035 + .002 * I, .6 * sin(I * 1.3));
    }
    S.Wind(R::Climb, R::Land + .2, 300., 5200., [](double T) { return .16 * FMath::Square(Ease(T, R::Climb, R::Land)); }, 0., .5, 51);
    // The ground: a groan, a crack that runs, and the fall.
    S.Wind(R::Land - .3, R::Rest, 26., 150., [](double T) { return .50 * Swell(T, R::Land - .3, R::Split, R::Along + 2.2, R::Wide + 2.5) * (.75 + .25 * sin(T * 17. + 3. * sin(T * 5.))); }, 0., .4, 61);
    for (int I = 0; I < 8; ++I)
    {
        const double At = R::Land + .35 + .13 * I;
        S.Wind(At, At + .2, 1100., 8000., [&](double T) { return .22 * exp(-(T - At) * 30.); }, .7 * sin(I * 2.), .3, 70 + I);
    }
    S.Drum(R::Split + .3, .75, 36.);
    S.Drum(R::Split + .5, .5, 52.);
    for (int I = 0; I < 34; ++I)
    {
        const double At = R::Split + .5 + .115 * I + .07 * Pick.FRand();
        S.Drum(At, .30 * exp(-I * .035), 40. + 34. * Pick.FRand());
        S.Step(At + .05, .5 * exp(-I * .05), Pick.FRandRange(-.7f, .7f), true, 100 + I);
    }
    S.Wind(R::Split + .5, Seconds, 90., 900., [](double T) { return .15 * Ease(T, R::Split + .5, R::Along) * (.8 + .2 * sin(T * 2.3)); }, 0., .4, 91);
    S.Crackle(R::Along, Seconds, .11, 95);
    // Horns say what this is.
    for (const auto &[Step, From, Until] : {TTuple<double, double, double>{12, R::Split + .6, 20.2}, {19, 20.2, 20.9}, {24, 20.95, 22.1}, {27, 22.15, 22.7}, {26, 22.7, R::Wide}, {22, R::Wide, 24.2}, {26, 24.2, 25.}, {24, 25., 28.6}})
    {
        S.Horn(Key + Step, {From, Until, .17, -.1, .08, .5});
        S.Horn(Key + Step + 12, {From, Until, .08, .2, .1, .5});
        S.Strings(Key + Step + 24, {From, Until, .055, .3, .12, .6}, .8);
    }
    S.Drum(R::Wide + 1.7, .5, 40.);
    S.Bell(Key + 36, R::Wide + 1.7, .06, 0., 4.);
    S.Finish(Out);
    // As loud as the scene of the Haven.
    for (int16 &Sample : Out)
        Sample = int16(Sample * .84);
}
} // namespace Cinema

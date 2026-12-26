#include "Cinema.h"
#include "Score.h"

// The music for the finding of the Haven. A quiet wood in D, one flute for the
// clearing, a hum from the stones, and then a chord for every few rooms until
// the forge at the top of the hill brings it home.
namespace Cinema
{
void HavenScore(TArray<int16> &Out, double Seconds, const HavenCues &Cue)
{
    Score S(Seconds);
    using Voice = Score::Voice;
    // The wood, then the open air of the clearing.
    S.Wind(0., Seconds, 180., 900., [&](double T) {
        const double Gust = .55 + .27 * sin(T * .83) + .18 * sin(T * 2.1 + 1.);
        return (.052 * (1. - .5 * Ease(T, 9., 12.)) + .03 * Swell(T, 5., 6.5, 8., 10.)) * Gust * Ease(T, 0., 1.4);
    }, 0., .2, 3);
    S.Wind(0., 11., 2600., 7000., [](double T) { return .017 * (.6 + .4 * sin(T * 1.9)) * (1. - Ease(T, 8., 11.)) * Ease(T, 0., 1.4); }, 0., .1, 8);
    for (const auto &[At, Level, Pan] : {TTuple<double, double, double>{.9, .034, -.7}, {2.3, .026, .6}, {3.1, .02, -.3}, {4.6, .034, .8},
                                         {6.1, .03, -.6}, {7.4, .024, .4}, {8.9, .03, -.8}, {10.1, .016, .7}})
        S.Bird(At, Level, Pan, int(At * 100.));
    int Foot = 0;
    for (const double At : Cue.Steps)
    {
        S.Step(At, (At < Cue.Clear ? .3 : .22) * (Foot % 2 ? .86 : 1.), Foot % 2 ? .1 : -.1, At > Cue.Touch - 3., Foot);
        ++Foot;
    }

    // Under the trees: a held fifth and a few plucked notes.
    S.Strings(38, {.3, 5.2, .11, -.2, 2.4, 2.4}, .2);
    S.Strings(45, {1.2, 5.2, .07, .2, 2.4, 2.4}, .25);
    for (const auto &[Note, At] : {TTuple<double, double>{62, 1.5}, {69, 2.0}, {66, 2.5}, {74, 3.4}, {69, 3.9}, {64, 4.4}, {69, 4.85}})
        S.Harp(Note, At, .055, .35 * sin(Note));
    // The clearing opens.
    for (const auto &[Note, Level] : {TTuple<double, double>{38, .11}, {50, .08}, {57, .075}, {62, .06}, {66, .06}, {69, .045}, {76, .03}})
        S.Strings(Note, {Cue.Clear - .3, 9.3, Level, .4 * sin(Note * 1.7), 1.7, 2.2}, .42);
    for (const auto &[Note, From, Until, Level] :
         {TTuple<double, double, double, double>{69, 5.6, 6.5, .07}, {74, 6.55, 7.2, .078}, {76, 7.25, 7.55, .07}, {78, 7.6, 8.75, .085},
          {76, 8.8, 9.25, .066}, {74, 9.3, 10.6, .07}})
        S.Flute(Note, {From, Until, Level, .12, .11, .3, .9});
    for (int I = 0; I < 9; ++I)
        S.Harp(TArray<double>{50, 57, 62, 66, 69, 74, 78, 81, 86}[I], Cue.Clear - .15 + I * .085, .045 + .003 * I, -.5 + .12 * I);

    // The stones answer a hand. Two tones a hair apart beat against each other.
    S.Strings(43, {9.6, 14.6, .07, 0., 1.6, 1.2}, .16);
    S.Strings(50, {10.2, 14.6, .045, .3, 1.6, 1.2}, .2);
    S.Drum(Cue.Touch, .3, 49.);
    for (const double Off : {-.06, .05})
    {
        S.Horn(38 + Off, {Cue.Touch, 16., .13, Off * 4., .9, 2.});
        S.Choir(50 + Off, {Cue.Touch + .2, 16., .05, Off * 6., 1.2, 1.6, .8});
    }
    S.Bell(62, Cue.Touch + .02, .1, 0., 4.4);
    for (int I = 0; I < 9; ++I)
        S.Bell(TArray<double>{69, 74, 76, 81, 78, 86, 81, 88, 93}[I], Cue.Touch + .5 + .29 * I, .026 + .002 * I, .8 * sin(I * 2.1), 2.4);

    // The light runs, and the rooms rise in its wake.
    struct Chord
    {
        double From, Until, Size;
        TArray<double> Notes;
    };
    const double Top = Cue.Rooms.Last();
    const Chord Song[] = {{Cue.Spread, 16.75, .52, {35, 47, 54, 62, 66}},
                          {16.7, 18.35, .68, {31, 43, 50, 59, 62, 67}},
                          {18.3, 19.5, .82, {30, 42, 50, 57, 62, 66, 69}},
                          {19.45, Top + .05, .95, {33, 45, 52, 57, 61, 64, 69, 73}},
                          {Top, Top + 2.1, 1.3, {26, 38, 45, 50, 57, 62, 66, 69, 74, 78}},
                          {Top + 2.05, Cue.Wane + .3, 1., {31, 43, 50, 59, 62, 67, 71, 74}},
                          {Cue.Wane + .2, Cue.Kindle, .5, {33, 45, 57, 62, 64, 69}},
                          {Cue.Kindle - .05, Cue.Kindle + 2.6, .62, {26, 38, 45, 54, 57, 62, 66, 69}}};
    for (const Chord &C : Song)
        for (const double Note : C.Notes)
        {
            const double Weight = C.Size * (Note < 45 ? .115 : .062);
            S.Strings(Note, {C.From, C.Until, Weight, .6 * sin(Note * 1.7), C.Size > 1. ? .12 : .5, .8}, .3 + .35 * C.Size);
            if (Note > 48 && C.Size > .6)
                S.Choir(Note, {C.From, C.Until, .042 * C.Size, .5 * sin(Note * 2.3), .5, .9, .9});
            if (Note < 60 && C.Size > .8)
                S.Horn(Note, {C.From, C.Until, .07 * C.Size, .3 * sin(Note), .3, .7});
        }
    // The flute's tune again, in the horns and high strings.
    for (const auto &[Note, From, Until] : {TTuple<double, double, double>{69, 18.3, 19.4}, {73, 19.45, 19.95}, {76, 19.95, Top - .05},
                                            {78, Top, Top + 1.25}, {76, Top + 1.3, Top + 1.75}, {74, Top + 1.8, Cue.Wane + .1}})
    {
        S.Horn(Note - 12, {From, Until, .16, -.15, .09, .5});
        S.Strings(Note, {From, Until, .085, .2, .12, .5}, .8);
        S.Strings(Note + 12, {From, Until, .045, -.3, .16, .5}, .8);
    }
    for (int I = 0; I < 44; ++I)
    {
        const double At = Cue.Spread + .16 * I;
        const auto &Notes = Song[At < 16.7 ? 0 : At < 18.3 ? 1 : At < 19.45 ? 2 : At < Top ? 3 : 4].Notes;
        S.Harp(Notes[2 + (I * 3) % (Notes.Num() - 2)] + 12, At, .022 + .0007 * I, .7 * sin(I * 1.1));
    }
    for (int I = 0; I < Cue.Rooms.Num(); ++I)
    {
        const double At = Cue.Rooms[I], Pan = Cue.Sides[I];
        const bool Last = I + 1 == Cue.Rooms.Num();
        S.Drum(At + .06, Last ? .52 : .2, Last ? 41. : 62.);
        S.Bell(TArray<double>{74, 78, 81, 86}[I % 4], At + .1, .022, Pan, 2.2);
        S.Wind(At - .2, At + 2.2, 120., 700., [&](double T) { return (Last ? .13 : .06) * Swell(T, At - .2, At + .35, At + .5, At + 2.); }, Pan, .4, 20 + I);
    }
    S.Drum(Top, .5, 55.);
    // The storm finds the sword: a crack, a blow, and a roll over the hills.
    S.Wind(Cue.Strike - .02, Cue.Strike + .5, 1800., 11000., [&](double T) { return .34 * exp(-FMath::Max(0., T - Cue.Strike) * 13.) * Ease(T, Cue.Strike - .02, Cue.Strike); }, .1, .4, 131);
    S.Drum(Cue.Strike, .62, 38.);
    S.Drum(Cue.Strike + .11, .34, 47.);
    S.Wind(Cue.Strike, Cue.Strike + 3.2, 34., 260., [&](double T) {
        const double Age = T - Cue.Strike;
        return .42 * exp(-Age * 1.35) * (.62 + .38 * sin(Age * 9. + 2. * sin(Age * 3.7))) * Ease(Age, 0., .04) * (1. - Ease(Age, 2.4, 3.2));
    }, .1, .7, 137);
    S.Wind(Cue.Spread - 1., Top + 1.4, 700., 5200., [&](double T) { return .055 * Swell(T, Cue.Spread - 1., Cue.Spread + .8, Top - .2, Top + 1.3); }, 0., .5, 51);
    // It lets go, and only the fire is left.
    S.Wind(Cue.Wane, Cue.Kindle, 1500., 8000., [&](double T) { return .05 * Swell(T, Cue.Wane, Cue.Wane + .7, Cue.Wane + .9, Cue.Kindle); }, 0., .7, 63);
    for (int I = 0; I < 12; ++I)
        S.Bell(TArray<double>{93, 90, 86, 85, 81, 78}[I % 6], Cue.Wane + .12 * I + .05 * sin(I), .017, .8 * sin(I * 1.9), 1.8);
    S.Wind(Cue.Kindle - .06, Cue.Kindle + 1.5, 90., 1300., [&](double T) { return .3 * Swell(T, Cue.Kindle - .06, Cue.Kindle + .12, Cue.Kindle + .16, Cue.Kindle + 1.4); }, 0., .25, 77);
    S.Crackle(Cue.Kindle, Seconds, .16, 91);
    for (const auto &[Note, From, Until] : {TTuple<double, double, double>{69, Cue.Kindle + .2, Cue.Kindle + .95}, {74, Cue.Kindle + 1., Cue.Kindle + 3.}})
        S.Flute(Note, {From, Until, .075, .1, .12, 1., .9});
    S.Finish(Out);
}
} // namespace Cinema

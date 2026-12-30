#include "LeviathanCues.h"
#include "Score.h"

// The music for the last fight with the Storm Leviathan. Drums and low strings
// in D minor under wind and rain, silence while it passes below, everything at
// once for the leap, and D major when the sea lies still.
namespace Cinema::StormCues
{
void ScoreStorm(TArray<int16> &Out, const Script &Lines, TConstArrayView<double> Bolts, TConstArrayView<Tooth> Ratchet)
{
    constexpr double Seconds = Rest + 4.2;
    Score S(Lines.Now(Rest) + Seconds - Rest);
    S.Follow([Lines](double T) { return Lines.Now(T); }, [Lines](double T) { return Lines.Story(T); });
    using Voice = Score::Voice;
    // The wind dies while the camera hangs above the keel. Let the low voices
    // decay completely before the first sound of the sea rising again.
    const auto Hush = [&](double T) { return 1. - .94 * Swell(T, Below, Below + .7, Breach - .1, Breach + .15); };
    const auto Raging = [&](double T) { return Ease(T, 0., 1.) * (1. - Ease(T, Morning - 1.2, Morning + .4)) * Hush(T); };
    S.Wind(0., Morning + .5, 90., 620., [&](double T) { return .15 * (.62 + .24 * sin(T * .9) + .14 * sin(T * 2.3 + 1.)) * Raging(T); }, 0., .25, 3);
    S.Wind(0., Morning + .5, 480., 1500., [&](double T) { return .05 * FMath::Square(.5 + .5 * sin(T * .74 + .4)) * Raging(T); }, .2, .4, 4);
    S.Wind(0., Morning + .5, 2600., 9000., [&](double T) { return .062 * Raging(T); }, 0., .06, 5);
    // The sea against the planks.
    for (double At : {.6, 2.55, 3.5, 5.15, 6.6, Haul + .4, Haul + 1.7, Yield + .6})
        S.Wind(At - .1, At + 1.6, 220., 2600., [&](double T) { return .17 * Swell(T, At - .1, At + .12, At + .2, At + 1.5); }, .3 * sin(At * 5.), .25, int(At * 10.) + 30);
    // Thunder follows each stroke, later when it is farther away.
    for (int I = 0; I < Bolts.Num(); ++I)
    {
        const double At = Bolts[I] + (I == 4 || I == 6 ? .06 : .32), Size = I == 3 ? .3 : I == 4 || I == 6 ? 1.15 : .75;
        S.Wind(At - .02, At + .5, 1500., 9000., [&](double T) { return .27 * Size * exp(-FMath::Max(0., T - At) * 12.) * Ease(T, At - .02, At); }, .5 * sin(I * 2.), .4, 131 + I);
        S.Drum(At, .5 * Size, 36.);
        S.Wind(At, At + 3., 32., 240., [&](double T) {
            const double Age = T - At;
            return .62 * Size * exp(-Age * 1.5) * (.6 + .4 * sin(Age * 13. + I) * sin(Age * 5.)) * Ease(Age, 0., .08);
        }, .4 * sin(I * 2.), .5, 141 + I);
    }

    // The fight. A pulse that never stops, with a cry in the horns.
    const auto Beat = [&](double From, double Until, double Step, double Size) {
        int I = 0;
        for (double At = From; At < Until; At += Step, ++I)
            S.Drum(At, Size * (I % 4 == 0 ? 1. : I % 4 == 2 ? .72 : .42), I % 4 == 0 ? 50. : 66.);
    };
    Beat(1.2, Below - .1, .4, .3);
    S.Strings(26, {.2, Below, .2, 0., 1.4, .5}, .25);
    S.Strings(38, {.2, Below, .13, -.2, 1.2, .5}, .4);
    const auto Drive = [&](double From, double Until, TArray<double> Notes, double Size) {
        int I = 0;
        for (double At = From; At < Until - .05; At += .2, ++I)
            S.Strings(Notes[I % Notes.Num()], {At, At + .1, Size * (I % 4 == 0 ? 1.25 : .85), -.35, .012, .09, .3}, .75);
    };
    Drive(1.2, Below, {50, 50, 53, 50, 57, 50, 56, 53}, .16);
    Drive(Close, Below, {62, 65, 62, 69, 68, 65, 62, 61}, .085);
    for (const auto &[Note, From, Until] : {TTuple<double, double, double>{50, 1.9, 2.7}, {57, 2.75, 3.5}, {56, 3.55, 4.2}, {58, 4.35, 5.5}, {57, 5.55, 6.1}, {62, 6.15, 7.5}})
        S.Horn(Note, {From, Until, .2, .1, .06, .4});

    // Something passes below. One low note, and a far voice.
    const double Fade = Breach - 2.7;
    S.Strings(26, {Below - .1, Fade + .1, .2, 0., .6, .3}, .1);
    S.Horn(25, {Below + .3, Fade + .1, .13, 0., .9, .3});
    S.Choir(62, {Below + .3, Fade, .05, -.4, .9, .5, 1.});
    S.Choir(63, {Below + .9, Fade, .045, .4, .7, .5, 1.});
    S.Bell(86, Below + .5, .03, .5, 3.);
    S.Bell(81, Below + 1.3, .026, -.5, 3.);
    S.Growl(Below + .5, Fade - .1, 46., 38., .2, 1);
    S.Wind(Breach - .5, Breach + .4, 60., 900., [&](double T) { return .5 * Ease(T, Breach - .5, Breach + .35); }, 0., .3, 61);

    // The leap.
    const double Break = Breach + .3;
    S.Drum(Break, .95, 34.);
    S.Drum(Break + .05, .5, 52.);
    S.Wind(Break - .05, Break + 2.8, 180., 5200., [&](double T) { return .52 * exp(-FMath::Max(0., T - Break) * 1.25) * Ease(T, Break - .05, Break + .1); }, .3, .3, 62);
    S.Growl(Break + .25, Break + 2.5, 74., 104., .62, 2);
    for (double Note : {26., 38., 45., 50., 53., 57., 62., 65., 69., 74.})
    {
        S.Strings(Note, {Break, Under, Note < 46 ? .17 : .1, .5 * sin(Note * 1.7), .06, .4}, .8);
        if (Note > 44)
            S.Choir(Note, {Break + .1, Under, .085, .5 * sin(Note * 2.3), .22, .5, .9});
        if (Note < 63)
            S.Horn(Note, {Break, Under, .11, .3 * sin(Note), .06, .5});
    }
    // Under its belly everything hangs in the air.
    for (double Note : {34., 46., 53., 58., 62., 65., 70., 74., 77.})
    {
        S.Strings(Note, {Under - .05, Fall, Note < 47 ? .15 : .085, .5 * sin(Note * 1.7), .12, .3}, .6);
        if (Note > 50)
            S.Choir(Note, {Under - .05, Fall, .1, .5 * sin(Note * 2.3), .2, .4, 1.1});
    }
    S.Growl(Under + .5, Fall - .1, 58., 42., .36, 3);
    // The fall, and the line snaps tight.
    const double Land = Fall + .27;
    S.Drum(Land, .7, 38.);
    S.Drum(Land + .36, 1.05, 31.);
    S.Drum(Land + .43, .6, 45.);
    S.Wind(Land - .05, Land + 3.2, 60., 4200., [&](double T) { return .74 * exp(-FMath::Max(0., T - Land - .4) * 1.1) * (.55 * Ease(T, Land - .05, Land + .08) + .45 * Ease(T, Land + .3, Land + .45)); }, -.2, .4, 63);
    S.Harp(38, Fall + 1.13, .3);
    S.Harp(39, Fall + 1.13, .2);

    // The last haul.
    Beat(Haul - .8, Yield + .6, .4, .4);
    Drive(Haul - .8, Yield + .4, {50, 57, 53, 57, 50, 58, 53, 58}, .17);
    Drive(Haul, Yield + .4, {62, 69, 65, 69, 62, 70, 65, 70}, .11);
    S.Growl(Haul + .25, Haul + 1.9, 92., 66., .5, 4);
    S.Growl(Yield + .5, Morning - .5, 60., 36., .3, 5);
    for (const auto &[Note, From, Until] : {TTuple<double, double, double>{62, Haul, Haul + .95}, {65, Haul + 1., Haul + 1.9}, {64, Haul + 1.95, Haul + 2.6}, {69, Haul + 2.65, Yield + 1.4}, {67, Yield + 1.45, Morning - .68}})
        for (double Octave : {0., 12.})
            S.Horn(Note - Octave, {From, Until, .16, .1, .06, .5});
    S.Strings(26, {Haul - .8, Morning - .3, .19, 0., .3, 1.}, .4);
    S.Strings(38, {Haul - .8, Morning - .3, .13, .2, .3, 1.}, .5);
    // The iron socket catches, then the pawl chatters over the teeth.
    S.Drum(.92, .36, 72.);
    S.Bell(80, .93, .055, .1, .36);
    for (const auto &Run : Ratchet)
    {
        const auto &[At, Speed] = Run;
        S.Bell(101, At, .014 * Speed, .1, .05);
        S.Wind(At, At + .043, 800., 4300., [&](double T) { return .065 * Speed * exp(-110. * (T - At)); }, .1, .1, 224);
    }

    // Quiet water.
    S.Wind(Morning - .2, Seconds, 200., 900., [&](double T) { return .045 * FMath::Square(.5 + .5 * sin(T * 1.5)) * Ease(T, Morning - .2, Morning + 1.); }, 0., .2, 71);
    S.Wind(Morning - .2, Seconds, 1200., 5200., [&](double T) { return .012 * FMath::Square(.5 + .5 * sin(T * 1.5 - .5)) * Ease(T, Morning, Morning + 1.); }, .3, .2, 72);
    // One long breath.
    S.Wind(Morning + .8, Morning + 3.4, 110., 760., [&](double T) { return .13 * Swell(T, Morning + .8, Morning + 1.5, Morning + 1.8, Morning + 3.3); }, .3, .5, 73);
    S.Strings(38, {Morning - .1, Wide, .09, -.2, 1.2, 1.}, .2);
    S.Strings(45, {Morning + .3, Wide, .06, .2, 1.2, 1.}, .25);
    S.Strings(54, {Morning + .8, Wide, .05, 0., 1.2, 1.}, .3);
    for (const auto &[Note, From, Until] : {TTuple<double, double, double>{69, Morning + .5, Morning + 1.3}, {74, Morning + 1.35, Touch - .1}})
        S.Flute(Note, {From, Until, .075, .1, .12, .4, .9});
    // The hand, and what goes into it.
    S.Bell(74, Touch, .09, 0., 4.);
    for (int I = 0; I < 9; ++I)
        S.Bell(TArray<double>{81, 86, 90, 93, 88, 98, 93, 102, 98}[I], Touch + .08 + .1 * I, .022, .6 * sin(I * 2.1), 1.8);
    S.Crackle(Touch, Touch + 2.4, .2, 9);
    S.Drum(Touch, .3, 44.);
    S.Choir(62, {Touch, Wide, .06, -.3, .8, 1., 1.});
    S.Choir(69, {Touch + .2, Wide, .05, .3, .8, 1., 1.});
    // The whole of it, lying there.
    for (double Note : {26., 38., 45., 54., 57., 62., 66., 69., 74.})
    {
        S.Strings(Note, {Wide - .1, Seconds - 1.8, Note < 46 ? .12 : .062, .6 * sin(Note * 1.7), .7, 1.6}, .45);
        if (Note > 50)
            S.Choir(Note, {Wide, Seconds - 1.8, .045, .5 * sin(Note * 2.3), .9, 1.6, 1.});
    }
    for (const auto &[Note, From, Until] : {TTuple<double, double, double>{62, Wide + .1, Wide + 1.2}, {69, Wide + 1.25, Wide + 2.1}, {66, Wide + 2.15, Wide + 2.8}, {62, Wide + 2.85, Wide + 5.4}})
        S.Horn(Note, {From, Until, .16, 0., .14, .8});
    S.Drum(Wide + 1.5, .2, 38.); // Far away.
    S.Finish(Out);
}
} // namespace Cinema::StormCues

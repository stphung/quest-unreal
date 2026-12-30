#include "DepartureScore.h"
#include "Cinema.h"
#include "Score.h"

// The music for the end of Act I. The Haven's tune in D comes back alone and
// tired, the ship is built on a slow climb, one far voice answers it, and the
// tune leaves home in the horns. The last picture has almost nothing.
namespace Cinema
{
void DepartureScore(const Script &Lines, double Seconds, const DepartureCues &Cue, TFunctionRef<bool(TArray<int16> &&)> Take)
{
    Score S(Seconds);
    S.Follow([&Lines](double T) { return Lines.Now(T); }, [&Lines](double T) { return Lines.Story(T); });
    using Tone = TTuple<double, double, double>;
    auto Chord = [&](double From, double Until, double Size, std::initializer_list<double> Notes, bool Voices = false, bool Brass = false) {
        for (const double Note : Notes)
        {
            S.Strings(Note, {From, Until, Size * (Note < 45 ? .115 : .06), .6 * sin(Note * 1.7), Size > .9 ? .35 : 1.4, 1.5}, .22 + .35 * Size);
            if (Voices && Note > 48)
                S.Choir(Note, {From, Until, .042 * Size, .5 * sin(Note * 2.3), .9, 1.4, .9});
            if (Brass && Note < 63)
                S.Horn(Note, {From, Until, .075 * Size, .3 * sin(Note), .3, .9});
        }
    };
    // Air: the quay at dusk, the hall, the ship under way, and then none.
    S.Air(0., 14., 160., 800., [](double T) { return .055 * (.6 + .28 * sin(T * .8) + .14 * sin(T * 2.1)) * Ease(T, 0., 1.6) * (1. - Ease(T, 13., 14.)); }, 0., .25, 3);
    S.Air(35., Cue.Launch, 160., 760., [=](double T) { return .045 * (.6 + .28 * sin(T * .7) + .14 * sin(T * 1.9)) * Ease(T, 35., 37.); }, 0., .25, 5);
    int Foot = 0;
    for (const double At : Cue.Steps)
    {
        S.Step(At, .3 * (Foot % 2 ? .86 : 1.), Foot % 2 ? .1 : -.1, At < 40., Foot);
        ++Foot;
    }

    // Home, and a branch that is dying.
    Chord(.6, 7.4, .46, {38, 45, 57});
    for (const auto &[Note, At, Until] : {Tone{69, 1.6, 2.7}, {74, 2.75, 3.7}, {72, 3.75, 4.2}, {69, 4.25, 6.4}})
        S.Flute(Note, {At, Until, .07, .12, .14, .6, .9});
    Chord(7.2, 14.4, .42, {34, 46, 53, 62});
    for (const auto &[Note, At, Until] : {Tone{65, 8.7, 9.7}, {64, 9.75, 10.7}, {62, 10.8, 13.4}})
        S.Flute(Note, {At, Until, .06, -.1, .16, .9, .9});
    S.Harp(74, 12.4, .04, .2);

    // The hall of the Loom.
    Chord(14.1, 18.3, .5, {31, 43, 50, 58});
    Chord(18.1, Cue.Unweave + .5, .55, {33, 45, 52, 57, 61});
    for (int I = 0; I < 6; ++I)
        S.Harp(TArray<double>{50, 57, 62, 65, 69, 74}[I], 18.4 + .55 * I, .04, -.4 + .16 * I);
    // It runs backwards, faster and faster, and the threads sing as they go.
    for (int I = 0; I < 30; ++I)
    {
        const double At = Cue.Unweave + .5 + 5.4 * FMath::Pow(I / 30., .68);
        S.Step(At, .16 + .1 * (I % 4 == 0), I % 2 ? .5 : -.5, false, 300 + I);
    }
    S.Drum(Cue.Unweave + .55, .36, 47.);
    S.Air(Cue.Unweave + .4, 35.2, 900., 6200., [=](double T) { return .06 * Swell(T, Cue.Unweave + .4, Cue.Unweave + 4., 32., 35.2) * (.8 + .2 * sin(T * 5.)); }, 0., .5, 51);
    Chord(Cue.Unweave + .5, Cue.Threads + .2, .6, {31, 43, 50, 55, 62, 65});
    Chord(Cue.Threads, 31.4, .66, {34, 46, 53, 62, 65, 70}, true);
    Chord(31.2, Cue.Hull + .3, .74, {36, 48, 55, 64, 67, 72}, true);
    const double Scale[] = {62, 65, 69, 74, 77, 81, 86};
    for (int I = 0; I < 28; ++I)
        S.Harp(Scale[I % 7] + (I >= 14 ? 5. : 0.), Cue.Threads + .2 + .235 * I, .036, .8 * sin(I * 1.3));

    // The hull. Each course that is bound has its own note.
    Chord(Cue.Hull, 38.6, .74, {38, 45, 57, 62, 65, 69}, true);
    Chord(38.4, Cue.Root + .2, .84, {34, 46, 53, 62, 65, 70, 74}, true, true);
    for (int I = 0; I < 40; ++I)
        S.Harp(Scale[(I * 3) % 7] + 12. * (I % 3 == 0), Cue.Hull + .8 + .145 * I, .026 + .0004 * I, .7 * sin(I * 1.1));
    // Roots: wood that has not moved for an age.
    Chord(Cue.Root, 48.6, .8, {26, 38, 45, 50, 53}, false, true);
    for (const auto &[At, Hz] : {TPair<double, double>{Cue.Root + .6, 58.}, {Cue.Root + 2.3, 47.}, {Cue.Root + 4.1, 66.}})
        S.Cry({At, 1.7, Hz, .16, 2.6, .85, .5, .2 * sin(At)}, int(At * 10.));
    S.Air(Cue.Root, 48.8, 34., 220., [=](double T) { return .3 * Swell(T, Cue.Root, Cue.Root + 2., 46.5, 48.8) * (.75 + .25 * sin(T * 3.1)); }, 0., .5, 61);
    // Stones, and the Forge that finds its seat.
    Chord(48.4, 52.8, .8, {31, 43, 50, 55, 58, 62, 67}, true, true);
    for (int I = 0; I < Cue.Stones.Num(); ++I)
    {
        S.Drum(Cue.Stones[I], .22 + .1 * (I % 3 == 0), 48. + 6. * (I % 4));
        S.Air(Cue.Stones[I] - 1., Cue.Stones[I], 300., 1900., [At = Cue.Stones[I]](double T) { return .05 * Swell(T, At - 1., At - .35, At - .2, At); }, I % 2 ? .5 : -.5, .2, 70 + I);
    }
    Chord(52.6, Cue.Seat, .9, {33, 45, 52, 57, 61, 64, 69}, true, true);
    S.Crackle(52.5, 57.2, .15, 91);
    S.Drum(Cue.Seat, .62, 38.);
    S.Drum(Cue.Seat + .03, .4, 61.);
    S.Bell(38, Cue.Seat, .12, 0., 5.);
    S.Bell(50, Cue.Seat + .01, .07, -.1, 4.);
    Chord(Cue.Seat + .05, 57.4, .8, {26, 38, 50, 57, 62}, false, true);

    // The whole ship. The Haven's tune, given back.
    Chord(57.2, 60.4, .82, {38, 45, 54, 57, 62, 66, 69}, true);
    Chord(60.2, 62.4, .8, {31, 43, 50, 59, 62, 67, 71}, true);
    Chord(62.2, Cue.Signal - .1, .6, {33, 45, 57, 61, 64});
    for (const auto &[Note, At, Until] : {Tone{69, 57.6, 58.5}, {74, 58.55, 59.3}, {76, 59.35, 59.7}, {78, 59.75, 61.2}, {76, 61.25, 61.8}, {74, 61.9, 64.2}})
    {
        S.Horn(Note - 12, {At, Until, .13, -.15, .1, .5});
        S.Strings(Note, {At, Until, .07, .2, .15, .6}, .7);
    }

    // Far away: three beats of light. Nothing else speaks until they are over.
    for (int I = 0; I < 3; ++I)
    {
        S.Bell(86, Cue.Signal + 1.7 * I + .3, .06 - .012 * I, .3, 5.);
        S.Bell(93, Cue.Signal + 1.7 * I + .42, .026, .4, 4.);
        S.Choir(74, {Cue.Signal + 1.7 * I + .2, Cue.Signal + 1.7 * I + 1., .035, .3, .4, 1.2, 1.});
    }
    Chord(67.6, 71.2, .34, {50, 57, 64, 66});
    // The last look back.
    Chord(71., 74.6, .5, {43, 50, 59, 66});
    Chord(74.4, 78.2, .46, {42, 50, 57, 62});
    for (const auto &[Note, At, Until] : {Tone{69, 71.6, 72.7}, {74, 72.75, 73.7}, {73, 73.75, 74.2}, {69, 74.3, 75.4}, {66, 75.5, 77.4}})
        S.Flute(Note, {At, Until, .075, .1, .14, .8, .9});

    // The lever. Wood and iron groan, give a little, take it back, and then go.
    Chord(78.4, Cue.LastPull, .5, {33, 45, 52}, false);
    S.Cry({Cue.FirstPull - .1, 1., 92., .15, 1.7, .9, .35, .1}, 811);
    S.Drum(Cue.FirstPull + .95, .3, 74.);
    S.Cry({Cue.LastPull - .1, 1.4, 78., .2, 1.9, .9, .35, .1}, 812);
    S.Drum(Cue.LastPull + 1.33, .66, 42.);
    S.Bell(45, Cue.LastPull + 1.34, .1, 0., 4.);
    S.Step(Cue.LastPull + 1.33, .7, .05, true, 813);

    // The ship wakes: a drone that climbs by one voice with every part.
    const double Awake = Cue.LastPull + 1.4;
    S.Air(Awake, Cue.Launch + 1., 38., 190., [=](double T) { return .34 * FMath::Square(Ease(T, Awake, Cue.Launch)) * (.86 + .14 * sin(T * (8. + .1 * (T - Awake)))); }, 0., .3, 95);
    Chord(Awake, Cue.Light + .2, .55, {26, 38, 45, 50}, false, true);
    for (int I = 0; I < 3; ++I)
    {
        S.Cry({Cue.Claws + .4 + .22 * I, 1.3, 64. - 6. * I, .13, 2.3, .85, .5, -.4 + .4 * I}, 820 + I);
        S.Drum(Cue.Claws + 1.6 + .22 * I, .3, 52.);
    }
    Chord(Cue.Light, Cue.Iris - 1.4, .7, {29, 41, 48, 53, 57, 60}, true, true);
    for (int I = 0; I < 16; ++I)
        S.Bell(TArray<double>{65, 69, 72, 77, 81, 84, 89, 93}[I % 8], Cue.Light + .21 * I, .02, .8 - .1 * I, 2.4);
    Chord(Cue.Iris - 1.6, 96.2, .8, {31, 43, 50, 55, 59, 62, 67}, true, true);
    S.Bell(43, Cue.Iris, .08, .1, 4.);
    // A held breath on the hero's face.
    Chord(96., Cue.Lift - .5, .5, {33, 45, 57, 64}, true);
    Chord(Cue.Lift - .7, Cue.Launch, 1., {33, 45, 52, 57, 61, 64, 67, 73}, true, true);
    for (int I = 0; I < 22; ++I)
        S.Drum(Cue.Lift + .2 + (Cue.Launch - Cue.Lift - .3) * FMath::Pow(I / 22., .72), .1 + .012 * I, 52.);

    // It goes.
    const double Go = Cue.Launch;
    S.Drum(Go, .8, 34.);
    S.Drum(Go + .06, .5, 52.);
    S.Air(Go - .05, Go + 17., 40., 420., [=](double T) { return .5 * Ease(T, Go - .05, Go + .1) * (.34 + .66 * exp(-(T - Go) * .32)) * (1. - Ease(T, Go + 11., Go + 16.)); }, 0., .45, 101);
    S.Air(Go, Go + 15., 900., 6800., [=](double T) { return .16 * Ease(T, Go, Go + .25) * (.3 + .7 * exp(-(T - Go) * .5)) * (1. - Ease(T, Go + 9., Go + 14.)); }, .1, .4, 102);
    Chord(Go, 109.9, 1.25, {26, 38, 45, 50, 57, 62, 66, 69, 74}, true, true);
    Chord(109.7, 112.4, 1.15, {31, 43, 50, 59, 62, 67, 71, 74}, true, true);
    Chord(112.2, 115.3, 1.15, {33, 45, 52, 57, 61, 64, 69, 73}, true, true);
    Chord(115.1, 118.6, 1., {35, 47, 54, 59, 62, 66, 71}, true, true);
    Chord(118.4, 121.6, .66, {31, 43, 50, 59, 62, 67}, true);
    Chord(121.4, 126.6, .42, {38, 45, 57, 66}, true);
    for (const auto &[Note, At, Until] : {Tone{69, 107.4, 108.3}, {74, 108.35, 109.1}, {76, 109.15, 109.6}, {78, 109.7, 111.4}, {79, 111.45, 112.1}, {81, 112.2, 114.1},
                                          {78, 114.15, 115.}, {76, 115.1, 116.4}, {74, 116.45, 118.5}})
    {
        S.Horn(Note - 12, {At, Until, .17, -.15, .09, .5});
        S.Strings(Note, {At, Until, .09, .2, .12, .5}, .8);
        S.Strings(Note + 12, {At, Until, .045, -.3, .16, .5}, .8);
    }
    for (int I = 0; I < 9; ++I)
        S.Drum(Go + 1.18 * (I + 1), .34 * (1. - I * .08), 47.);
    for (const auto &[Note, At, Until] : {Tone{69, 119.2, 120.2}, {74, 120.25, 121.3}, {73, 121.35, 121.8}, {69, 121.9, 124.2}})
        S.Flute(Note, {At, Until, .06, .1, .16, 1.2, 1.});

    // The dark. The same far voice, once, and the quiet after it.
    S.Bell(86, Cue.Answer + .3, .06, .45, 5.5);
    S.Bell(93, Cue.Answer + .42, .024, .5, 4.5);
    S.Choir(74, {Cue.Answer + .2, Cue.Answer + 1.2, .035, .4, .5, 1.8, 1.});
    // From one whole run. It changes only when the music does.
    constexpr double Gain = 1.327;
    const double Best = S.Stream(Gain, 8., Take);
    UE_LOG(LogTemp, Display, TEXT("The departure's own gain is %.3f"), Best);
}
} // namespace Cinema

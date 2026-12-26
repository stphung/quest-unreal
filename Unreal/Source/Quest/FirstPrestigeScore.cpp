#include "FirstPrestige.h"
#include "Cinema.h"
#include "Score.h"

// The music of a prestige. One tired tune in A minor for the end of the road,
// almost nothing through the night, and then the same tune climbs into A major
// with everything that was given up, until a bell and the morning answer it.
namespace Cinema
{
void FirstPrestigeScore(TArray<int16> &Out, double Seconds, const PrestigeCues &Cue)
{
    Score S(Seconds);
    // Wind on the pass. It dies down at night and comes back warm.
    S.Wind(0., Cue.Night + 1., 160., 780., [&](double T) {
        const double Gust = .55 + .28 * sin(T * .91) + .19 * sin(T * 2.3 + 1.);
        return .085 * Gust * Ease(T, 0., 1.) * (1. - .75 * Ease(T, Cue.Lay, Cue.Night)) * (1. - Ease(T, Cue.Night, Cue.Night + 1.));
    }, -.1, .25, 5);
    S.Wind(0., Cue.Pile, 1900., 5200., [&](double T) { return .014 * (.5 + .5 * sin(T * 1.7)) * Ease(T, 0., 1.) * (1. - Ease(T, Cue.Lay, Cue.Pile)); }, .3, .2, 6);
    int Foot = 0;
    for (const double At : Cue.Steps)
    {
        S.Step(At, (At < Cue.Dawn ? .3 : .2) * (Foot % 2 ? .86 : 1.), Foot % 2 ? .1 : -.1, false, Foot);
        ++Foot;
    }

    // The end of the road.
    for (const auto &[Note, From, Until, Level] : {TTuple<double, double, double, double>{33, .2, 5.6, .13}, {45, .4, 5.6, .085}, {52, .9, 5.6, .06}, {60, 1.6, 5.6, .04},
                                                   {29, 5.3, 9.3, .12}, {41, 5.3, 9.3, .08}, {48, 5.4, 9.3, .055}, {57, 5.5, 9.3, .045}, {60, 5.7, 9.3, .035},
                                                   {26, 9., 12.7, .1}, {38, 9., 12.7, .07}, {53, 9.1, 12.7, .04}, {57, 9.2, 12.7, .035}})
        S.Strings(Note, {From, Until, Level, .4 * sin(Note * 1.7), 1.1, 1.5}, .2);
    for (const auto &[Note, From, Until, Level] : {TTuple<double, double, double, double>{64, 1.2, 2.2, .072}, {69, 2.25, 3.0, .08}, {71, 3.05, 3.5, .07}, {72, 3.55, 4.9, .085},
                                                   {71, 5.2, 5.75, .06}, {69, 5.8, 6.35, .062}, {65, 6.4, 7.7, .066}, {64, 9.9, 10.7, .05}, {62, 10.75, 12.2, .05}})
        S.Flute(Note, {From, Until, Level, -.12, .12, .35, .8});
    // Cloth and leather as the hero goes down on one knee.
    S.Wind(Cue.Kneel, Cue.Kneel + 1.4, 420., 1900., [&](double T) { return .05 * Swell(T, Cue.Kneel, Cue.Kneel + .5, Cue.Kneel + .8, Cue.Kneel + 1.4); }, 0., .1, 9);
    S.Drum(Cue.Kneel + 1.35, .22, 58.);
    // Metal meets stone, and there is no taking it up again.
    S.Drum(Cue.Lay, .34, 64.);
    for (const auto &[Note, Level] : {TTuple<double, double>{81.3, .035}, {88.7, .024}, {94.1, .015}, {57., .05}})
        S.Bell(Note, Cue.Lay + .01, Level, .12, Note < 60. ? 3.6 : 1.1);
    S.Bell(52, Cue.Pile + 1.5, .035, -.2, 3.);

    // Night. Two voices so low that they are hardly there, and the stars.
    S.Choir(45, {Cue.Night + .2, Cue.Break + .4, .03, -.3, 1.6, 1.2, .95});
    S.Choir(52, {Cue.Night + .8, Cue.Break + .4, .024, .3, 1.6, 1.2, .95});
    for (int I = 0; I < 9; ++I)
        S.Bell(TArray<double>{88, 93, 95, 100, 92, 97, 88, 95, 100}[I], Cue.Night + .55 + .33 * I + .07 * sin(I * 3.), .0085 + .001 * (I % 3), .9 * sin(I * 2.3), 2.6);
    // The first sparks.
    for (int I = 0; I < 6; ++I)
        S.Harp(TArray<double>{69, 76, 73, 81, 80, 85}[I], Cue.Wake + .28 * I, .026 + .004 * I, .5 * sin(I * 2.));
    S.Crackle(Cue.Wake, Cue.Break + 2.8, .05, 33);

    // It lets go. Everything climbs, a voice at a time.
    const double Span = Cue.Take - Cue.Break;
    struct Chord
    {
        double From, Until, Size;
        TArray<double> Notes;
    };
    const Chord Song[] = {{Cue.Break - .3, Cue.Break + Span * .36, .5, {30, 42, 54, 57, 61}},
                          {Cue.Break + Span * .33, Cue.Break + Span * .7, .75, {26, 38, 50, 54, 57, 62, 66}},
                          {Cue.Break + Span * .67, Cue.Take + .03, 1., {28, 40, 52, 56, 59, 64, 68, 71}},
                          {Cue.Take, Cue.Dawn - .3, 1.25, {21, 33, 45, 52, 57, 61, 64, 69, 73, 76}},
                          {Cue.Dawn - .5, Cue.Dawn + 1.5, .7, {26, 38, 50, 57, 62, 66, 69}},
                          {Cue.Dawn + 1.4, Cue.Dawn + 2.9, .75, {28, 40, 52, 56, 59, 64, 71}},
                          {Cue.Dawn + 2.8, Seconds - 1.2, .85, {21, 33, 45, 52, 57, 61, 64, 69, 76}}};
    for (const Chord &C : Song)
        for (const double Note : C.Notes)
        {
            const bool Strong = C.Size > 1.2;
            S.Strings(Note, {C.From, C.Until, C.Size * (Note < 45 ? .11 : .06), .6 * sin(Note * 1.7), Strong ? .1 : .5, .9}, .28 + .36 * C.Size);
            if (Note > 48 && C.Size > .7)
                S.Choir(Note, {C.From, C.Until, .042 * C.Size, .5 * sin(Note * 2.3), .4, .9, .9});
            if (Note > 24 && Note < 60 && C.Size >= .75)
                S.Horn(Note, {C.From, C.Until, .065 * C.Size, .3 * sin(Note), .25, .8});
        }
    for (int I = 0; I < 30; ++I)
    {
        const double U = I / 29.;
        const auto &Notes = Song[U < .36 ? 0 : U < .7 ? 1 : 2].Notes;
        S.Harp(Notes[2 + (I * 2) % (Notes.Num() - 2)] + 12 + 12 * (I % 5 == 4), Cue.Break + Span * U, .018 + .024 * U, .7 * sin(I * 1.1));
    }
    S.Wind(Cue.Break - .2, Cue.Take + .3, 600., 4800., [&](double T) { return .11 * FMath::Square(FMath::Clamp((T - Cue.Break + .2) / (Span + .2), 0., 1.)) * (1. - Ease(T, Cue.Take, Cue.Take + .25)); }, 0., .5, 41);
    // The tune again, higher at every step.
    for (const auto &[Note, From, Until] : {TTuple<double, double, double>{64, Cue.Break + .1, Cue.Break + .8}, {69, Cue.Break + .85, Cue.Break + 1.6}, {71, Cue.Break + 1.65, Cue.Break + 2.3},
                                            {73, Cue.Break + 2.35, Cue.Break + 2.9}, {76, Cue.Break + 2.95, Cue.Take - .04}, {81, Cue.Take, Cue.Take + 2.1}})
    {
        S.Strings(Note, {From, Until, .085, .2, .1, .5}, .8);
        S.Strings(Note + 12, {From, Until, .04, -.3, .14, .5}, .8);
        S.Horn(Note - 12, {From, Until, .12, -.15, .09, .5});
    }
    // It is theirs now, and the stone writes it down.
    S.Drum(Cue.Take, .6, 40.);
    S.Drum(Cue.Take + .02, .4, 57.);
    S.Wind(Cue.Take - .02, Cue.Take + 1.8, 70., 900., [&](double T) { return .3 * Swell(T, Cue.Take - .02, Cue.Take + .08, Cue.Take + .12, Cue.Take + 1.7); }, 0., .5, 43);
    for (const auto &[Note, At, Level] : {TTuple<double, double, double>{69, .12, .1}, {76, .16, .05}, {81, .2, .045}, {88, .55, .02}, {93, .8, .014}})
        S.Bell(Note, Cue.Take + At, Level, .15, 4.6);

    // Morning on the other side.
    S.Wind(Cue.Dawn - .3, Seconds, 220., 1100., [&](double T) { return .042 * (.6 + .3 * sin(T * .9) + .1 * sin(T * 2.1)) * Ease(T, Cue.Dawn - .3, Cue.Dawn + 1.) * (1. - Ease(T, Seconds - 1.6, Seconds - .1)); }, .1, .25, 45);
    for (const auto &[At, Level, Pan] : {TTuple<double, double, double>{.5, .026, .6}, {1.3, .032, -.5}, {2.4, .024, .8}, {3.1, .03, .1}, {4.3, .026, -.7}, {5.4, .02, .5}, {6.5, .02, -.2}})
        S.Bird(Cue.Dawn + At, Level, Pan, int(At * 100.));
    for (const auto &[Note, From, Until, Level] : {TTuple<double, double, double, double>{64, .3, .95, .07}, {69, 1., 1.6, .078}, {71, 1.65, 2.1, .072}, {73, 2.15, 3., .08}, {76, 3.05, 5.6, .078}})
        S.Flute(Note, {Cue.Dawn + From, Cue.Dawn + Until, Level, .1, .1, .5, .85});
    for (int I = 0; I < 12; ++I)
        S.Harp(TArray<double>{57, 64, 69, 73, 76, 81, 85, 88, 81, 76, 73, 69}[I], Cue.Dawn + 2.85 + .17 * I, .036 - .0015 * I, -.5 + .09 * I);
    S.Finish(Out);
}

void NextPrestigeScore(TArray<int16> &Out, double Seconds, double Take, double Dawn, int Rank)
{
    Score S(Seconds);
    // It moves with every rank, so that no two in a row are the same.
    const double Key = TArray<double>{0, 3, -2, 5, 1}[Rank % 5];
    S.Wind(0., Take + .2, 700., 5200., [&](double T) { return .075 * FMath::Square(FMath::Clamp(T / Take, 0., 1.)) * (1. - Ease(T, Take, Take + .18)); }, 0., .5, 11 + Rank);
    S.Crackle(0., Take, .04, 5 + Rank);
    for (int I = 0; I < 9; ++I)
        S.Harp(TArray<double>{57, 61, 64, 69, 73, 76, 81, 85, 88}[I] + Key, .1 + (Take - .15) * I / 9., .026 + .003 * I, -.5 + .12 * I);
    for (const double Note : {40., 52., 59., 64., 68.})
        S.Strings(Note + Key, {0., Take + .03, Note < 45. ? .07 : .04, .5 * sin(Note), .9, .3}, .5);
    S.Drum(Take, .34, 46.);
    for (const double Note : {33., 45., 52., 57., 61., 64., 69.})
        S.Strings(Note + Key, {Take, Seconds - .9, Note < 46. ? .085 : .044, .5 * sin(Note * 1.7), .1, 1.1}, .55);
    S.Bell(69 + Key, Take + .02, .075, .1, 3.2);
    S.Bell(76 + Key, Take + .06, .035, -.2, 2.6);
    S.Flute(73 + Key, {Dawn + .05, Dawn + .6, .055, .1, .08, .3, .8});
    S.Flute(76 + Key, {Dawn + .62, Dawn + 2.1, .06, .1, .08, .9, .85});
    S.Bird(Dawn + .5, .022, .6, Rank * 7);
    S.Step(Dawn + .3, .16, .1, false, 1);
    S.Step(Dawn + .84, .14, -.1, false, 2);
    S.Step(Dawn + 1.38, .14, .1, false, 3);
    S.Finish(Out);
    // It is heard again and again, so it stays a little under the long film.
    for (int16 &Sample : Out)
        Sample = int16(Sample * .5);
}
} // namespace Cinema

#include "StormsEnd.h"
#include "Cinema.h"
#include "Score.h"

// The music for the end of the storm. C minor under wind and thunder, climbing
// with the hero, everything at once for the cut, and then nothing: the first
// silence. One voice finds C major, and the Expanse opens with a note in it
// that does not belong to the old world.
namespace Cinema
{
void StormsEndScore(TArray<int16> &Out, double Seconds, const StormsEndCues &Cue)
{
    Score S(Seconds);
    using Line = TTuple<double, double, double>;
    // Held breath while it is on one knee, and again at the top of the leap.
    const auto Hush = [&](double T) { return (1. - .6 * Swell(T, Cue.Knee, Cue.Knee + .4, Cue.Run - .4, Cue.Run)) * (1. - .5 * Swell(T, Cue.Leap + .3, Cue.Leap + .8, Cue.Cut - .15, Cue.Cut)) * (1. - .75 * Swell(T, Cue.Hold - .1, Cue.Hold + .05, Cue.Cut - .1, Cue.Cut)); };
    const auto Raging = [&](double T) { return Ease(T, 0., .5) * (T < Cue.Break ? 1. : exp(-(T - Cue.Break) * 5.)) * Hush(T); };
    const double Gone = Cue.Break + 1.2;
    S.Wind(0., Gone, 70., 520., [&](double T) { return .2 * (.62 + .24 * sin(T * .9) + .14 * sin(T * 2.3 + 1.)) * Raging(T); }, 0., .25, 3);
    S.Wind(0., Gone, 420., 1500., [&](double T) { return .065 * FMath::Square(.5 + .5 * sin(T * .84 + .4)) * Raging(T); }, .2, .4, 4);
    S.Wind(0., Gone, 2600., 9000., [&](double T) { return .05 * Raging(T); }, 0., .06, 5);
    for (int I = 0; I < Cue.Bolts.Num(); ++I)
    {
        const double At = Cue.Bolts[I] + (Cue.Bolts[I] > Cue.Run ? .03 : .2), Size = .55 + .35 * FMath::Frac(sin(I * 12.9) * 43.7);
        S.Wind(At - .02, At + .5, 1500., 9000., [&](double T) { return .3 * Size * exp(-FMath::Max(0., T - At) * 13.) * Ease(T, At - .02, At); }, .6 * sin(I * 2.), .4, 131 + I);
        S.Drum(At, .5 * Size, 37.);
        S.Wind(At, At + 2.6, 32., 240., [&](double T) {
            const double Age = T - At;
            return .5 * Size * exp(-Age * 1.7) * (.6 + .4 * sin(Age * 13. + I) * sin(Age * 5.)) * Ease(Age, 0., .06) * (1. - .85 * Swell(T, Cue.Hold - .1, Cue.Hold + .1, Cue.Cut - .05, Cue.Cut)) * (T < Cue.Break ? 1. : exp(-(T - Cue.Break) * 3.));
        }, .4 * sin(I * 2.), .5, 171 + I);
    }
    for (int I = 0; I < Cue.Steps.Num(); ++I)
        S.Step(Cue.Steps[I], Cue.Steps[I] > Cue.Break ? .16 : .24, I % 2 ? .1 : -.1, Cue.Steps[I] < Cue.Fist, 40 + I);

    // A blow lands: low skin, stone and grit.
    const auto Blow = [&](double At, double Size, int Seed) {
        S.Drum(At, .95 * Size, 33.);
        S.Drum(At + .04, .55 * Size, 54.);
        S.Wind(At - .02, At + 1.8, 50., 1500., [&](double T) { return .55 * Size * exp(-FMath::Max(0., T - At) * 2.6) * Ease(T, At - .02, At + .02); }, 0., .35, Seed);
        S.Wind(At, At + 1.3, 900., 4200., [&](double T) { return .1 * Size * exp(-(T - At) * 3.) * (.5 + .5 * sin(T * 91.) * sin(T * 57.)); }, .3, .3, Seed + 1);
    };
    // Steel through air, and steel that is struck.
    const auto Swing = [&](double From, double Until, double Size, int Seed) {
        const double Mid = FMath::Lerp(From, Until, .6);
        S.Wind(From, Until, 500., 3800., [&](double T) { return .3 * Size * Swell(T, From, Mid - .02, Mid + .02, Until); }, .2, .15, Seed);
    };
    const auto Ring = [&](double At, double Size) {
        for (double Note : {86.3, 91.7, 98.4, 103.2})
            S.Bell(Note, At, .05 * Size, .15, 1.6);
        S.Drum(At, .3 * Size, 140.);
    };

    // The end of the ordinary fight. The blade goes up while the storm growls at
    // it, and one low note waits with it.
    S.Growl(.3, Cue.Blow, 74., 110., .3, 8);
    S.Strings(24, {.1, Cue.Rise + .4, .2, 0., .8, .5}, .3);
    S.Strings(31, {.6, Cue.Blow, .1, .1, 1.2, .1}, .5);
    S.Strings(79, {1.2, Cue.Blow - .1, .05, .2, 1.2, .05}, .3);
    for (double At = .9; At < Cue.Blow - .5; At += .62)
        S.Drum(At, .26, 40.), S.Drum(At + .17, .16, 38.);
    Swing(Cue.Blow - .3, Cue.Blow + .1, 1.2, 50);
    Ring(Cue.Blow, .5);
    S.Drum(Cue.Blow, .8, 41.);
    S.Growl(Cue.Blow, Cue.Blow + 1.9, 120., 260., .4, 1);
    S.Strings(36, {Cue.Blow, Cue.Rise + .4, .15, 0., .1, .5}, .5);
    S.Horn(43, {Cue.Blow, Cue.Blow + 1.1, .16, .1, .06, .5});
    // It is drawn up into the clouds, and for a moment it seems to be over.
    S.Wind(Cue.Blow, Cue.Rise - .3, 200., 2600., [&](double T) { return .26 * FMath::Square(Ease(T, Cue.Blow, Cue.Blow + 1.6)) * (1. - Ease(T, Cue.Blow + 1.6, Cue.Rise - .3)); }, 0., .5, 51);
    // It comes up, all of it.
    const auto Up = [&](double U) { return FMath::Lerp(Cue.Rise, Cue.Slam, U); };
    S.Growl(Cue.Rise + .2, Cue.Slam, 34., 58., .75, 2);
    S.Growl(Cue.Rise + 1.2, Cue.Slam + .5, 68., 92., .35, 3);
    for (const auto &[Note, From, Until] : {Line{36, Cue.Rise, Up(.4)}, Line{39, Up(.4), Up(.67)}, Line{42, Up(.67), Cue.Slam}, Line{43, Cue.Slam, Cue.Beam}})
        for (double Over : {-12., 0., 7., 12.})
            S.Horn(Note + Over, {From, Until, .13, .2 * sin(Over), .1, .3});
    for (double Note : {24., 31., 36., 48., 55., 60., 63., 67.})
        S.Choir(Note + 12., {Cue.Rise + .5, Cue.Slam + .4, .065, .5 * sin(Note * 2.3), 1.6, .4, 1.});
    for (double U : {.19, .46, .67, .8, .88})
        S.Drum(Up(U), .4, 44.);
    Blow(Cue.Slam, 1., 60);

    // The drive under all of it, quicker for the run.
    const auto Beat = [&](double From, double Until, double Step, double Size) {
        int I = 0;
        for (double At = From; At < Until; At += Step, ++I)
            S.Drum(At, Size * (I % 4 == 0 ? 1. : I % 4 == 2 ? .7 : .4), I % 4 == 0 ? 48. : 66.);
    };
    const auto Drive = [&](double From, double Until, double Step, TArray<double> Notes, double Size) {
        int I = 0;
        for (double At = From; At < Until - .03; At += Step, ++I)
            S.Strings(Notes[I % Notes.Num()], {At, At + Step * .55, Size * (I % 4 == 0 ? 1.25 : .85), -.35, .012, .08, .3}, .75);
    };
    // Its light gathers, and then all of it is against the blade.
    S.Crackle(Cue.Beam - .8, Cue.Beam, .35, 13);
    S.Wind(Cue.Beam - .9, Cue.Beam, 900., 7000., [&](double T) { return .14 * FMath::Square(Ease(T, Cue.Beam - .9, Cue.Beam)); }, .1, .3, 63);
    S.Crackle(Cue.Beam, Cue.Thrown, .8, 9);
    S.Wind(Cue.Beam - .03, Cue.Thrown + .1, 1800., 9000., [&](double T) { return .2 * Swell(T, Cue.Beam - .03, Cue.Beam, Cue.Thrown, Cue.Thrown + .1) * (.7 + .3 * sin(T * 120.) * sin(T * 37.)); }, .1, .3, 62);
    S.Growl(Cue.Beam, Cue.Thrown, 96., 150., .4, 4);
    Ring(Cue.Beam, 1.);
    Beat(Cue.Beam, Cue.Thrown, .19, .34);
    Drive(Cue.Beam, Cue.Thrown, .095, {48, 51, 55, 51, 56, 51, 55, 54}, .14);
    for (int I = 0; I < 5; ++I)
        for (double Over : {0., 7., 12.})
            S.Horn(TArray<double>{48, 49, 51, 53, 54}[I] + Over, {Cue.Beam + .4 * I, Cue.Beam + .4 * (I + 1), .11, .2, .04, .15});
    Blow(Cue.Thrown, .8, 64);
    Ring(Cue.Thrown, .7);

    // On one knee. A heart, a breath, and a single line that will not lie down.
    S.Strings(24, {Cue.Knee, Cue.Run + .2, .15, 0., .3, .4}, .1);
    for (double At = Cue.Knee + .15; At < Cue.Run - .1; At += .62)
        S.Drum(At, .32, 40.), S.Drum(At + .17, .2, 38.);
    for (double At : {Cue.Knee + .3, Cue.Knee + 1.})
        S.Wind(At, At + .6, 500., 1900., [&](double T) { return .035 * Swell(T, At, At + .2, At + .25, At + .6); }, 0., .1, 66);
    for (const auto &[Note, From, Until] : {Line{55, Cue.Knee + .5, Cue.Knee + 1.1}, Line{60, Cue.Knee + 1.1, Cue.Knee + 1.65}, Line{63, Cue.Knee + 1.65, Cue.Run + .05}})
        S.Strings(Note, {From, Until, .12, .1, .16, .2}, .5);
    S.Wind(Cue.Run - .45, Cue.Run, 2500., 8000., [&](double T) { return .1 * Swell(T, Cue.Run - .45, Cue.Run - .2, Cue.Run - .1, Cue.Run); }, .2, .4, 67);

    // The run, over the stone and up the arm, climbing by a step every bar.
    const double Bar = (Cue.Heave - Cue.Run) / 4.;
    for (int I = 0; I < 4; ++I)
    {
        const double At = Cue.Run + Bar * I, Root = TArray<double>{36, 39, 41, 43}[I];
        Drive(At, At + Bar, Bar / 10., {Root + 12, Root + 24, Root + 19, Root + 24, Root + 15, Root + 24, Root + 19, Root + 24, Root + 27, Root + 24}, .17);
        S.Strings(Root - 12, {At, At + Bar, .19, 0., .04, .1}, .5);
        for (double Over : {12., 19., 24.})
            S.Horn(Root + Over, {At, At + Bar * .92, .125, .2 * sin(Over), .05, .15});
    }
    Beat(Cue.Run, Cue.Heave, .195, .42);
    Swing(Cue.Parry - .16, Cue.Parry + .2, 1., 70);
    Ring(Cue.Parry, 1.3);
    S.Crackle(Cue.Parry, Cue.Parry + .6, .7, 10);
    S.Growl(Cue.Fist - .5, Cue.Fist, 80., 55., .5, 5);
    Blow(Cue.Fist, 1.15, 72);
    S.Growl(Cue.Heave - .1, Cue.Leap + .6, 70., 135., .75, 6);
    S.Wind(Cue.Heave, Cue.Hold, 300., 2400., [&](double T) { return .26 * Swell(T, Cue.Heave, Cue.Heave + .4, Cue.Leap, Cue.Leap + .9); }, .3, .4, 74);

    // Above it. Everything leans on one chord that wants to fall.
    for (double Note : {31., 43., 50., 53., 55., 59., 62., 65., 67., 71.})
    {
        S.Strings(Note, {Cue.Leap - .2, Cue.Hold, Note < 46 ? .13 : .085, .5 * sin(Note * 1.7), .5, .05, .8}, .7);
        S.Choir(Note + 12., {Cue.Leap, Cue.Hold, .075, .5 * sin(Note * 2.3), .9, .05, 1.1});
    }
    for (double At = Cue.Leap + .4, Gap = .16; At < Cue.Hold - .02; At += Gap, Gap = FMath::Max(.05, Gap * .9))
        S.Drum(At, .15 + .3 * Ease(At, Cue.Leap, Cue.Hold), 60.);
    S.Crackle(Cue.Leap, Cue.Hold, .7, 11);
    // Then almost nothing: one high string, and a breath that is drawn in.
    S.Hush(Cue.Hold, Cue.Cut - .3, .16);
    S.Strings(91, {Cue.Hold - .1, Cue.Cut - .3, .12, .1, .1, .04}, .3);
    S.Wind(Cue.Hold + .08, Cue.Cut - .32, 500., 1900., [&](double T) { return .2 * Swell(T, Cue.Hold + .08, Cue.Cut - .45, Cue.Cut - .42, Cue.Cut - .32); }, 0., .1, 75);
    S.Crackle(Cue.Cut, Cue.Loose, .8, 12);
    // The cut. It bites, and for a breath there is only the ring of it.
    Swing(Cue.Cut - .32, Cue.Cut, 1.8, 76);
    Blow(Cue.Cut, 1.2, 84);
    Ring(Cue.Cut, 1.4);
    S.Drum(Cue.Cut, 1., 38.);
    for (double Note : {24., 36., 43., 48., 55., 60., 63., 67., 72.})
        S.Horn(Note, {Cue.Cut, Cue.Cut + .3, .1, .3 * sin(Note), .02, .25});
    // Then down through rock, in two pulls, with the storm screaming over it.
    const double Slips = Cue.Cut + .38;
    const auto Tears = [&](double From, double Until, int Seed) {
        S.Wind(From, Until + .2, 500., 5200., [&](double T) { return .4 * Swell(T, From, From + .15, Until - .05, Until + .2) * (.72 + .28 * sin(T * 77.) * sin(T * 23.)); }, 0., .3, Seed);
        S.Wind(From, Until + .2, 60., 320., [&](double T) { return .5 * Swell(T, From, From + .15, Until - .05, Until + .2) * (.6 + .4 * sin(T * 51.)); }, 0., .3, Seed + 1);
        for (double At = From + .05; At < Until; At += .085)
            S.Drum(At, .2 + .1 * sin(At * 37.), 90. + 40. * sin(At * 53.));
    };
    Tears(Slips, Cue.Catch - .03, 77);
    Blow(Cue.Catch, .7, 86);
    Ring(Cue.Catch, .7);
    Tears(Cue.Catch + .2, Cue.Loose, 88);
    S.Growl(Slips, Cue.Loose + .3, 230., 120., .85, 7);
    S.Growl(Slips + .1, Cue.Stab, 460., 150., .35, 14);
    for (double Note : {24., 36., 43., 48., 55., 60., 63., 67., 72., 75., 79.})
    {
        S.Strings(Note, {Slips, Cue.Loose + .1, Note < 46 ? .17 : .1, .5 * sin(Note * 1.7), .03, .3, .8}, .85);
        if (Note < 68)
            S.Horn(Note, {Slips, Cue.Loose + .1, .11, .3 * sin(Note), .03, .25});
        if (Note > 44)
            S.Choir(Note, {Slips, Cue.Stab, .085, .5 * sin(Note * 2.3), .08, .4, 1.});
    }
    Blow(Cue.Loose, .6, 90);
    Blow(Cue.Stab, 1.1, 78);
    Ring(Cue.Stab, .9);
    // Breath, and stone that still falls.
    S.Wind(Cue.Stab + .55, Cue.Stab + 1.2, 500., 1900., [&](double T) { return .05 * Swell(T, Cue.Stab + .55, Cue.Stab + .8, Cue.Stab + .85, Cue.Stab + 1.2); }, 0., .1, 92);
    for (double Late : {.35, .52, .6, .83, 1.05})
        S.Drum(Cue.Stab + Late, .1 * (1.3 - Late), 210. + 160. * Late);
    // Not a sound but the light that runs through it, and then it breaks.
    S.Bell(96, Cue.Stab + .25, .04, .2, 2.);
    S.Wind(Cue.Stab + .3, Cue.Break, 3000., 11000., [&](double T) { return .11 * FMath::Square(Ease(T, Cue.Stab + .3, Cue.Break)); }, 0., .5, 79);
    S.Drum(Cue.Break, 1.1, 29.);
    S.Drum(Cue.Break + .03, .8, 41.);
    S.Wind(Cue.Break - .02, Cue.Break + 3.2, 28., 900., [&](double T) { return .85 * exp(-FMath::Max(0., T - Cue.Break) * 1.8) * Ease(T, Cue.Break - .02, Cue.Break + .03); }, 0., .5, 80);
    S.Wind(Cue.Break - .02, Cue.Break + 2.4, 900., 7000., [&](double T) { return .3 * exp(-FMath::Max(0., T - Cue.Break) * 2.6) * Ease(T, Cue.Break - .02, Cue.Break + .03); }, .2, .6, 81);

    // The first quiet. Drops that fall from the stone, and a breath.
    for (int I = 0; I < 9; ++I)
        S.Bell(TArray<double>{91, 96, 88, 94, 99, 91, 96, 87, 98}[I], Cue.Quiet - .3 + .31 * I + .1 * sin(I * 5.), .011, .7 * sin(I * 2.7), .35);
    for (double At : {Cue.Quiet + .35, Cue.Quiet + 1.25, Cue.Quiet + 2.6})
        S.Wind(At, At + .9, 450., 1700., [&](double T) { return .03 * Swell(T, At, At + .3, At + .4, At + .9); }, 0., .15, 82);
    S.Flute(67, {Cue.Quiet + .7, Cue.Quiet + 1.6, .08, .1, .16, .3, .9});
    S.Flute(72, {Cue.Quiet + 1.65, Cue.Quiet + 2.5, .08, .1, .12, .3, .9});
    S.Flute(76, {Cue.Quiet + 2.55, Cue.Beyond + .2, .085, .1, .14, .7, .9});
    S.Strings(48, {Cue.Quiet + 1.6, Cue.Beyond + .4, .07, -.2, 1.2, .8}, .2);
    S.Strings(55, {Cue.Quiet + 2., Cue.Beyond + .4, .055, .2, 1.2, .8}, .25);
    S.Strings(64, {Cue.Quiet + 2.6, Cue.Beyond + .4, .045, 0., 1., .8}, .3);

    // The Expanse.
    S.Wind(Cue.Beyond - .4, Seconds, 160., 700., [&](double T) { return .035 * (.6 + .4 * sin(T * .7)) * Ease(T, Cue.Beyond - .4, Cue.Beyond + 1.5) * (1. - Ease(T, Seconds - 2., Seconds)); }, -.2, .6, 83);
    for (double Note : {24., 36., 43., 48., 52., 55., 60., 64., 67., 71.})
    {
        S.Strings(Note, {Cue.Beyond, Seconds - 1.8, Note < 45 ? .13 : .068, .6 * sin(Note * 1.7), .8, 1.7}, .45);
        if (Note > 47)
            S.Choir(Note + (Note < 60 ? 12. : 0.), {Cue.Beyond + .4, Seconds - 1.8, .055, .5 * sin(Note * 2.3), 1.2, 1.7, 1.1});
    }
    // The raised fourth.
    S.Choir(78, {Cue.Beyond + 1.6, Seconds - 2., .06, .3, 1., 1.6, 1.2});
    S.Flute(90, {Cue.Beyond + 1.9, Seconds - 2.2, .025, -.4, 1.2, 1.4, 1.});
    for (const auto &[Note, From, Until] : {Line{55, Cue.Beyond + .1, Cue.Beyond + .75}, Line{60, Cue.Beyond + .8, Cue.Beyond + 1.45}, Line{67, Cue.Beyond + 1.5, Cue.Beyond + 2.6}, Line{66, Cue.Beyond + 2.65, Cue.Beyond + 3.2}, Line{64, Cue.Beyond + 3.25, Seconds - 2.2}})
        for (double Under : {0., 12.})
            S.Horn(Note - Under, {From, Until, .14, 0., .1, .8});
    S.Drum(Cue.Beyond + 1.5, .45, 36.);
    for (int I = 0; I < 14; ++I)
        S.Bell(TArray<double>{84, 91, 90, 96, 88, 95, 102, 90, 100, 95, 91, 103, 96, 102}[I], Cue.Beyond + 1.5 + .24 * I, .02, .7 * sin(I * 2.1), 2.6);
    S.Finish(Out);
}
} // namespace Cinema

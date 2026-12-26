#include "Cinema.h"
#include "Score.h"

namespace Cinema
{
// The last two beats down below leave only their echo in the hall. After
// the long rest the same interval returns, now five octaves up in the harp.
void GatewayScore(TArray<int16> &Samples, double End, double Touch, const TArray<double> &Steps)
{
    Score S(End);
    S.Strings(26., {0., 6.67, .17, -.29, .44, 1.18}, .24);
    S.Strings(33., {.4, 6.2, .13, .21, .76, 1.}, .19);
    S.Wind(0., 7.1, 51., 272., [](double T) { return (.14 + .035 * sin(4.6 * T)) * (1. - Ease(T, 5.4, 7.1)); });
    for (double At : {.08, 1.42, 3.62})
    {
        S.Drum(At, .66, 49.);
        S.Drum(At + .26, .33, 69.);
        S.Wind(At, At + 1.2, 175., 1700., [At](double T) { return .21 * exp(-5. * (T - At)); }, -.23, .65);
    }
    S.Horn(38., {1.26, 5.71, .16, -.34, .79, 1.34});
    S.Horn(45., {2.1, 6.45, .14, .3, .63, 1.1});
    S.Wind(3.45, 6.6, 204., 1250., [](double T) {
        return .27 * Swell(T, 3.45, 3.81, 4.77, 6.6) * (.72 + .28 * sin(T * 13.));
    });
    S.Crackle(3.45, 5.93, .09, 17);
    S.Wind(6.5, Touch, 154., 662., [Touch](double T) {
        return .029 * Swell(T, 6.5, 8.1, Touch - 2., Touch);
    }, .3, .63, 604);
    int I = 0;
    for (double At : Steps)
    {
        const double Pan = I % 2 ? -.2 : .05;
        const double Weight = (.18 + .087 * Ease(At, 6.6, 12.8)) * (1. + .16 * cos(3.7 * I));
        S.Step(At, Weight, Pan, true, I);
        S.Step(At + .214, .16 * Weight, -Pan, true, I);
        if (At > 17.9 && At < 20.) S.Drum(At, .18, 96. - I);
        ++I;
    }
    S.Wind(14.6, 16.5, 491., 2472., [](double T) { return .019 * Swell(T, 14.6, 15.25, 15.58, 16.5); }, -.22);
    S.Harp(74., Touch, .079, -.21);
    S.Harp(86., Touch + .071, .046, -.23);
    S.Harp(69., Touch + .51, .061, -.28);
    S.Bell(81., Touch + .17, .04, .1, 3.7);
    S.Strings(50., {Touch + .37, Touch + 6., .12, -.14, 1.93, 1.24}, .3);
    S.Wind(Touch, Touch + 5.7, 249., 3540., [Touch](double T) {
        return .056 * Swell(T - Touch, 0., .83, 1.41, 5.7);
    }, -.4, .39, 85);
    for (double At : {Touch + 1.42, Touch + 2.95, Touch + 4.62})
    {
        S.Drum(At, .47, 61.);
        for (double Delay : {0., .122, .184})
        {
            const double Hit = At + Delay;
            S.Wind(Hit, Hit + .24, 381., 2900., [Hit, Delay](double T) {
                return (.26 - Delay) * exp(-36. * (T - Hit));
            }, At < Touch + 4. ? -.55 : .5, .47, int(Hit * 859.));
        }
        S.Bell(62., At, .067, At < Touch + 4. ? -.37 : .4);
    }
    // The teeth of the wheels mesh. The threads sound in their order across
    // the reed, from the left to the far side, four to a chord.
    for (int J = 0; J < 35; ++J)
    {
        const double At = Touch + 4.62 + J * .398;
        const double Pan = J % 2 ? .34 : -.34;
        S.Wind(At, At + .33, 180., 1540., [At](double T) { return .104 * exp(-21. * (T - At)); }, Pan, .37, 208 + J);
        if (J % 4 == 0) S.Drum(At, .24, 50.);
        if (J >= 24) continue;
        const double Pluck[] = {50., 57., 64., 69., 54., 62., 69., 74., 59., 66., 71., 78.};
        S.Harp(Pluck[J % 12] + (J >= 12 ? 12. : 0.), Touch + 4.61 + J * .199, .076, -.66 + .055 * J);
    }
    auto Chord = [&](double At, double To, std::initializer_list<double> Notes, double Level) {
        for (double N : Notes)
        {
            double Pan = .59 * sin(N * 1.4);
            S.Strings(N, {At, To, Level * (N < 48. ? .12 : .076), Pan, 1.2, 1.6}, .57);
            if (N >= 50.) S.Choir(N, {At + .2, To, .069 * Level, -Pan, 1.1, 1.29, .75});
        }
    };
    Chord(20., 25.11, {26., 38., 45., 52., 57.}, .74);
    Chord(23.7, 28.71, {35., 42., 50., 54., 61., 66.}, 1.);
    Chord(27.3, 32.5, {31., 43., 50., 59., 64., 69.}, 1.16);
    Chord(31.21, 37.26, {26., 38., 45., 52., 57., 62., 66., 73.}, 1.28);
    for (auto [At, Until, Note] : {TTuple<double, double, double>{24.28, 26.37, 50.}, {26.25, 27.6, 57.},
                                   {27.57, 30.25, 59.}, {30.12, 31.5, 55.}, {31.4, 35.79, 54.}})
        S.Horn(Note, {At, Until, .15, .19, .37, .75, .63});
    S.Bell(78., 32.36, .091, -.2, 4.);
    S.Harp(81., 34.1, .096, .26);
    S.Harp(86., 34.93, .074, -.28);
    // Let the brass and the last tooth of the ratchet fall silent.
    // One course of the harp answers the first touch, an octave lower.
    // The last two seconds belong to the stone hall.
    S.Strings(38., {35.7, 39.16, .095, -.18, .91, 2.1}, .26);
    S.Strings(57., {35.86, 39.24, .061, .26, .75, 2.26}, .38);
    S.Harp(62., 36.41, .095, -.26);
    S.Harp(74., 36.49, .054, -.18);
    S.Bell(74., 36.49, .028, .24, 2.1);
    S.Wind(34.3, End, 136., 542., [End](double T) {
        return .027 * Swell(T, 34.3, 36.61, 38.9, End);
    }, .06, .69, 231);
    S.Finish(Samples);
}
} // namespace Cinema

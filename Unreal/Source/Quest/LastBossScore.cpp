#include "Cinema.h"
#include "LastBossCues.h"
#include "Score.h"

// The first two plucks move the sky. Six more tighten around the hero.
// The same bass string sounds once more as the last knot slips free.
namespace Cinema::OriginCues
{
void ScoreFight(TArray<int16> &Out, const Script &Lines, TConstArrayView<double> Boots)
{
    constexpr double Seconds = Rest + 3.4;
    Score S(Lines.Now(Rest) + Seconds - Rest);
    S.Follow([Lines](double T) { return Lines.Now(T); }, [Lines](double T) { return Lines.Story(T); });
    auto Rush = [&](double From, double At, double Until, double Low, double High, double Volume, double Pan) {
        S.Wind(From, Until, Low, High, [&](double T) {
            return Volume * Swell(T, From, At, At, Until);
        }, Pan, .43, int(At * 121.));
    };
    auto Crash = [&](double At, double Gain, double Pan) {
        S.Drum(At, .72 * Gain, 39.);
        S.Drum(At + .056, .43 * Gain, 58.);
        S.Wind(At - .009, At + 2.6, 43., 520., [&](double T) {
            const double D = FMath::Max(T - At, 0.);
            return Gain * .43 * exp(-D * 2.5) * (.74 + .26 * cos(D * 26.)) * Ease(T, At - .009, At + .014);
        }, Pan, .72, int(At * 227.));
        Rush(At - .036, At, At + .22, 1600., 9800., Gain * .29, Pan);
    };
    auto Boot = [&](double At, double Power) {
        S.Step(At, Power, -.34, true, int(At * 117.));
    };
    auto Pluck = [&](double At, double Key, double Level) {
        S.Harp(Key, At, Level, .27);
        S.Harp(Key + 12.04, At + .009, Level * .48, -.22);
        S.Drum(At, Level * .57, 51.);
    };
    S.Wind(0., Seconds, 106., 1000., [&](double T) {
        return .042 * (.68 + .17 * cos(T * 1.3) + .15 * sin(T * 3.1)) * Ease(T, 0., .6) *
               (1. - .82 * Ease(T, 27., 31.)) * (1. - Ease(T, Seconds - 2., Seconds));
    }, -.12, .52, 19);
    // The boots that walk come from the sequence and the stride of whoever plays.
    for (const double Heard : Boots)
    {
        const double At = Lines.Story(Heard);
        Boot(At, At < 5. ? .32 : At < 10. ? .29 : At < 25. ? FMath::Lerp(.41, .81, Ease(At, 23.4, Leap)) : FMath::Max(.08, .32 - (At - 34.28) * .048));
    }
    Pluck(1.14, 38., .38);
    Pluck(2.73, 31., .37);
    Rush(1.13, 1.53, 2.28, 260., 2410., .084, -.47);
    Rush(2.73, 3.21, 3.87, 260., 2610., .1, .42);

    S.Strings(86., {4.78, 5.71, .058, .26, .62, .11}, .42);
    S.Horn(31., {5.47, 9.41, .13, .14, 1.12, .09});
    for (double At : {Dodge, Parry, Duck})
    {
        Rush(At - .38, At, At + .28, 466., 5990., .21, .41);
        Rush(At - .19, At + .04, At + .48, 169., 2530., .14, -.52);
    }
    Boot(9.09, .53);
    Crash(Dodge, .46, -.24);
    S.Crackle(Dodge, 6.42, .12, 39);
    S.Bell(79., Parry, .15, -.3, .97);
    S.Bell(91.4, Parry + .007, .082, -.21, .78);
    S.Drum(Parry, .25, 79.);
    Rush(Duck - .07, Duck, 8.23, 2150., 9800., .18, -.46);
    S.Bell(98., Duck, .047, -.36, .52);
    Rush(8.89, 9.37, 9.58, 102., 2550., .24, -.39);
    Crash(Block, 1.01, -.17);
    for (double Key : {58., 69.1, 78.4, 88.})
        S.Bell(Key, Block + .004, Key > 77. ? .06 : .107, .07, 2.6);
    Rush(9.73, 9.99, 10.29, 1120., 6210., .23, -.31);
    for (double At : {10.43, 10.67, 10.97})
        Boot(At, .45);
    Rush(10.36, 10.69, 11.26, 350., 3650., .15, -.57);

    constexpr double Keys[] = {38., 45., 50., 57., 63., 70.};
    for (int I = 0; I < 6; ++I)
    {
        const double At = Catch[I], Pan = .47 * cos(I * 2.2);
        S.Harp(Keys[I], At, .25, Pan);
        S.Strings(Keys[I], {At + .04, 16.87, .052, Pan, .38, .41}, .69);
        Rush(At - .24, At, At + .11, 771., 7500., .15, -.22);
        Boot(At + .051, .17);
    }
    Rush(11.68, 13.62, Knee, 440., 3240., .14, -.42);
    Crash(Knee, .43, -.36);
    // The passing teeth slow in pitch and disappear into one breath.
    S.Wind(14.37, 17.53, 75., 1320., [](double T) {
        const double D = T - 14.37;
        return .31 * (.69 + .31 * cos(UE_DOUBLE_PI * (47. - 5.8 * D) * D)) * Swell(T, 14.37, 16.34, 16.88, 17.53);
    }, -.13, .41, 45);
    for (int I = 0; I < 5; ++I)
    {
        const double At = 14.49 + I * .41;
        S.Horn(43. - I * 2., {At, At + .32, .093, -.26, .32, .46});
    }
    Rush(17.29, 17.8, 18.12, 551., 2060., .079, -.17);
    S.Drum(18.21, .31, 57.);
    S.Drum(18.39, .15, 71.);
    Rush(18.44, 18.78, 19.09, 302., 1710., .049, -.09);
    Boot(19.2, .37);
    S.Harp(38., Pull, .19, -.3);
    Rush(19.44, 19.74, 19.98, 810., 3110., .144, -.5);
    Boot(20.16, .49);
    Rush(20.19, Haul, Stone, 110., 2110., .21, -.28);
    Crash(Stone, 1.09, .32);
    S.Crackle(Stone, 21.78, .11, 23);
    Rush(Stone, 21.02, 21.65, 229., 2650., .21, .39);

    for (double Key : {38., 45., 52., 57., 62., 65.})
    {
        const double Pan = .48 * sin(Key);
        S.Strings(Key, {Stone + .04, 24.22, .089, Pan, .34, .51}, .71);
        if (Key < 53.)
            S.Horn(Key, {Stone + .11, 24.13, .11, -Pan, .61, .62});
    }
    Rush(21.5, 22.3, 22.96, 179., 2730., .15, .37);
    Rush(24.16, 24.72, 25.07, 291., 4830., .23, -.1);

    // The point arrives silently. The low sound comes with the guard.
    constexpr double Guard = 25.48;
    Crash(Guard, 1.19, .14);
    S.Horn(26., {Guard, 26.57, .197, -.03, .13, 1.03});
    S.Bell(71., Guard + .08, .115, .25, 2.9);
    Rush(25.89, 26.46, 26.84, 564., 6731., .25, .1);
    S.Crackle(25.89, 27.12, .149, 29);
    Boot(26.61, .48);
    Boot(26.69, .44);
    for (int I = 0; I < 6; ++I)
    {
        const double At = Release + .064 * I;
        Rush(At, At + .25, At + .67, 225., 1528., .058, .48 * sin(I * 1.3));
    }
    Boot(27.37, .37);
    Crash(Mask, .62, .42);
    for (double Key : {59., 74.08, 85.})
        S.Bell(Key, Mask, .083, .49, 1.64);
    Rush(Mask + .06, 28.56, 29.32, 705., 4610., .14, .3);
    Rush(28.64, 29.47, 29.71, 55., 1310., .28, -.36);
    Crash(Rim, 1.27, -.02);
    for (int I = 0; I < 6; ++I)
        S.Bell(Keys[5 - I], Rim + .018 * I, .066, -.56 + .2 * I, 1.61);
    for (int I = 0; I < 14; ++I)
        S.Step(Rim + .13 + I * I * .006, .14 - I * .008, .6 * cos(I * 7.), true, 84 + I);

    Rush(30.34, 30.74, 31.22, 316., 1720., .072, -.21);
    Pluck(31.21, 38., .149);
    Rush(31.24, 31.92, 32.74, 300., 2430., .058, .19);
    for (double Key : {38., 45., 54., 57., 64., 69.})
        S.Strings(Key, {Loose, 36.52, Key < 53. ? .067 : .039, .58 * sin(Key), .97, 2.39}, .26);
    S.Harp(62., Loose + .12, .082, -.31);
    S.Finish(Out);

    // Gate the reverberation as well. The room would otherwise continue
    // to ring across the head turn and across the silent contact.
    for (int I = 0; I < Out.Num() / 2; ++I)
    {
        const double T = Lines.Story(I / double(Score::Rate));
        const double Gain = 1. - Swell(T, 3.69, 4.08, 4.71, 4.99) - Swell(T, 24.91, 25.09, 25.42, Guard);
        Out[I * 2] = int16(Out[I * 2] * Gain);
        Out[I * 2 + 1] = int16(Out[I * 2 + 1] * Gain);
    }
}
} // namespace Cinema::OriginCues

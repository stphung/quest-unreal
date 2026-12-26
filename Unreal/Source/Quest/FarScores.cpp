#include "FarRegions.h"
#include "Score.h"

namespace Cinema::Far
{
void Procession(TArray<int16> &Out, double Seconds)
{
    Score S(Seconds);
    S.Wind(0., 6.89, 44., 331., [](double T) { return .13 + .09 * sin(T * 2.1); }, .15, .44, 193);
    S.Strings(38., {.03, 6.9, .103, -.36, 1.5, .79}, .17);
    S.Bell(69., .21, .031, -.51);
    S.Bell(65., 1.62, .038, .51);
    S.Bell(50., 2.28, .112, .06, 5.);
    S.Drum(2.28, .25, 48.);
    S.Wind(2.18, 4.32, 148., 2204., [](double T) { return .23 * exp(-(T - 2.18) * 1.84); }, .12, .51, 17);
    S.Horn(45., {2.68, 5.73, .079, .21, .57, 1.42});
    S.Horn(46., {4.94, 7.42, .057, -.22, .69, 1.48});
    S.Bell(57., 6.79, .072, .32, 4.6);
    S.Crackle(6.78, 13.48, .064, 771);

    // A boot gets an answer from the rows of stone, first on one side,
    // then on both. The grit of the turn ends in the clack of the stop.
    int Step = 0;
    for (double T : {7.01, 7.51, 8.01, 8.51, 9.06, 10.39, 11.29, 12.19, 12.75, 13.32})
    {
        S.Step(T, T == 10.39 ? .34 : .20, Step % 2 ? .17 : -.17, true, Step + 212);
        ++Step;
    }
    for (int I = 0; I < 5; ++I)
    {
        const double At = 8.87 + I * 1.04, Pan = I % 2 ? .68 : -.68, Fade = exp(-.19 * I);
        S.Wind(At, At + .69, 72., 1304., [=](double T) {
            return Fade * (.09 + .015 * cos((T - At) * 42.) + .025 * sin(T * 68.)) * Swell(T, At, At + .14, At + .52, At + .69);
        }, Pan, .62, 682 + I);
        S.Step(At + .62, .15 * Fade, Pan, true, 73 + I);
        S.Drum(At + .59, .18 * Fade, 72.);
    }
    S.Strings(41., {7.2, 12.6, .05, -.4, 1.12, 1.86}, .15);
    S.Strings(40., {9.46, 13.8, .06, .27, 1.37, 1.12}, .23);
    S.Strings(52., {11.71, 14.33, .042, -.14, .63, 1.07}, .42);
    // The pale pages. A run of harp strings comes to rest on the same D
    // sounded by the core, now in the register of the procession.
    int Page = 0;
    for (double Note : {62., 64., 69., 72., 76., 81., 84., 81., 76., 72., 69., 62.})
    {
        const double At = 13.56 + Page * .226, Pan = .6 * sin(Page * .44);
        S.Harp(Note, At, .052 - .0017 * Page, Pan);
        S.Wind(At, At + .32, 1120., 4330., [=](double T) { return .022 * sin((T - At) * 9.8); }, Pan, .17, Page * 17);
        ++Page;
    }
    for (int I = 0; I < 8; ++I)
    {
        const double At = StepAt + Tread * I + .39;
        S.Step(At, .24 - .009 * I, I % 2 ? .12 : -.12, true, 15 + I);
        if (!(I % 2))
            S.Drum(At, .18, 53. + I);
        S.Harp(I % 2 ? 45. : 38., At, .041, -.25);
    }
    for (auto [Note, At, To] : {TTuple<double, double, double>{50., 16.64, 18.51}, {53., 18.19, 19.58}, {52., 19.44, 20.32}, {45., 20.03, 22.36}})
        S.Horn(Note, {At, To, .086, -.21, .27, .58});
    S.Strings(38., {16.24, 22.39, .077, .31, .79, 1.25}, .21);
    S.Wind(20.17, 21.52, 273., 1763., [](double T) { return .071 * Swell(T, 20.17, 20.54, 20.68, 21.41); }, 0., .17, 979);
    S.Bell(74., 21.68, .049, -.5, 5.);
    S.Bell(69., 22.45, .05, .4, 4.);
    S.Bell(62., 23.92, .074, .05, 6.);
    S.Drum(23.92, .19, 42.);
    for (double Note : {38., 45., 53., 57., 64.})
    {
        const double Pan = .49 * sin(Note * 4.);
        S.Strings(Note, {23.74, 30.87, .045, Pan, 2.37, 2.21}, .25);
        if (Note >= 45.)
            S.Choir(Note, {23.95, 30.3, .041, -Pan, 1.55, 2.7, .68});
    }
    S.Horn(50., {25.34, 30.17, .074, .2, 1.04, 2.49});
    S.Bell(81., 27.67, .028, .43, 3.6);
    S.Finish(Out);
}

void Lament(TArray<int16> &Out, double Seconds)
{
    Score S(Seconds);
    // Salt underfoot. The answer comes late, from the other shore.
    S.Wind(0., 3.85, 88., 560., [](double T) { return .039 * (1. - Ease(T, 1.7, 3.85)); });
    S.Step(.73, .23, -.24, true, 622);
    S.Step(1.62, .27, .13, true, 623);
    S.Bell(83., 2.17, .025, -.66, 3.3);
    S.Flute(78., {2.62, 5.44, .034, .41, .87, 1.12, 1.});
    S.Strings(35., {3.5, 10.43, .09, -.24, 1.68, .82}, .13);
    S.Wind(3.71, 10.26, 57., 377., [](double T) { return .11 + .05 * cos(T * 3.1); }, .13, .82, 794);
    for (int I = 0; I < 5; ++I)
    {
        const double At = 6.07 + .44 * I, Pan = .62 * sin(1.2 * I);
        S.Bell(59. + I * 5., At, .04, Pan, 2.6);
        S.Flute(59. + I * 5., {At, At + 1.94, .036, -Pan, .21, .89, .87});
    }
    S.Choir(54., {6.56, 10.64, .061, -.4, .67, 1.4, .7});
    S.Choir(61., {7.12, 10.97, .056, .43, .76, 1.51, .7});

    // A single bowed B under the bridge. The bars sound at contact.
    S.Strings(47., {9.24, Quiet + .4, .086, .14, .94, .24}, .27);
    S.Flute(71., {9.57, Quiet + .4, .031, -.27, .78, .21});
    constexpr double Bars[] = {59., 66., 71., 73., 74., 73., 66., 59., 61., 68., 73., 76., 78., 73., 71., 66.};
    for (int I = 0; I < UE_ARRAY_COUNT(Bars); ++I)
    {
        const double At = FirstNote + Beat * I, Pan = -.54 + I * .071;
        S.Step(At, .133, Pan * .43, true, 21 + I);
        S.Harp(Bars[I], At, .034, Pan);
        S.Bell(Bars[I] + 12., At + .036, .012, -Pan, 1.54);
    }
    S.Wind(15.46, Quiet + .06, 72., 1396., [](double T) { return .117 * Ease(T, 15.45, Quiet); }, -.38, .42, 1191);
    S.Flute(71., {Return, 19.84, .05, .19, .23, .73, .7});
    S.Strings(47., {Return + .1, 19.64, .067, .15, .31, .8}, .19);
    S.Step(17.87, .13, .22, true, 612);
    S.Bell(59., 17.88, .064, -.45, 4.1);
    S.Step(20.31, .107, .23, true, 742);
    S.Harp(78., 21.82, .033, -.22);
    S.Bell(90., 22.34, .008, .36, 4.3);
    S.Choir(47., {23.24, 30.98, .069, .56, 1.6, 2.2, .79});
    S.Choir(54., {23.42, 31.12, .061, -.41, 1.8, 2.6, .83});
    S.Choir(61., {24.14, 30.83, .048, .22, 1.37, 2.4, .81});
    S.Strings(35., {24.48, 31.28, .063, -.12, 1.23, 2.65}, .14);
    S.Step(25.61, .11, -.24, true, 883);
    S.Step(26.81, .09, .18, true, 889);
    S.Bell(83., 27.93, .015, .18, 4.2);
    S.Finish(Out);

    // A single voice breaks away from the choir. The vowel opens as the
    // pitch falls. A quieter delayed reflection reaches the opposite ear.
    auto Cry = [&](double At, double Until, double High, double Low, double Level, int Side) {
        double Phase = 0.;
        for (int I = 0; I < int((Until - At) * Score::Rate); ++I)
        {
            const double T = double(I) / Score::Rate, U = T / (Until - At), Open = Ease(U, .08, .7);
            const double Hz = Score::Pitch(FMath::Lerp(High, Low, Open) + .16 * sin(32. * T) * Open - .62 * Ease(U, .79, 1.));
            Phase += UE_DOUBLE_PI * 2. * Hz / Score::Rate;
            const double Air = sin(Phase) + (.21 + .47 * Open) * sin(2. * Phase) + (.38 - .22 * Open) * sin(3. * Phase) + .14 * sin(5. * Phase);
            const double Voice = Level * Air * Swell(U, 0., .27, .46, 1.);
            const int Index = 2 * (int(At * Score::Rate) + I);
            for (int J = 0; J < 3; ++J)
            {
                const int K = Index + (J == 2 ? 14016 : 0) + (J == 0 ? Side : 1 - Side);
                if (Out.IsValidIndex(K))
                    Out[K] = int16(FMath::Clamp(Out[K] + Voice * (J == 0 ? 1. : J == 1 ? .61 : .32), -31700., 31700.));
            }
        }
    };
    Cry(4.41, 8.84, 71., 66., 2700., 1);
    Cry(12.72, 16.5, 78., 73., 3900., 0);
    Cry(Return, 21.86, 71., 66., 4600., 1);
    Cry(22.26, 27.18, 78., 74., 2910., 0);
    Cry(25.49, 29.62, 73., 71., 3340., 1);
    // Cut even the returns of the room when the bridge lets go.
    for (int I = int((Quiet - .09) * Score::Rate); I < int(Return * Score::Rate); ++I)
    {
        const double Gain = 1. - Ease(double(I) / Score::Rate, Quiet - .08, Quiet);
        Out[2 * I] = int16(Out[2 * I] * Gain);
        Out[2 * I + 1] = int16(Out[2 * I + 1] * Gain);
    }
}
} // namespace Cinema::Far

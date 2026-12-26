#include "Cinema.h"
#include "Score.h"

namespace Cinema
{
// A single falling phrase in the low horns. On the updraft, a second
// voice turns it upside down. At the crest the two sing in octaves.
void AscensionScore(TArray<int16> &Out, double Seconds, int Level, double Beat, double Land, TConstArrayView<double> Steps)
{
    Score S(Seconds);
    const double Key = Level ? (Level * 7) % 9 - 4 : 0.;
    const double Strong = Level == 10 ? 1.22 : 1.;
    S.Wind(0., Seconds, 148., 760., [&](double T) {
        return (.039 + .017 * sin(T * 1.65)) * Ease(T, 0., .36) * (1. - Ease(T, Seconds - 2., Seconds));
    }, -.1, .52, 13);
    // Small drops and the spray that comes back after a wing beat.
    auto Water = [&](double At, double Size, double Pan, int Seed) {
        S.Wind(At, At + .51, 490., 4900., [&](double T) {
            return Size * Swell(T, At, At + .049, At + .06, At + .47);
        }, Pan, .31, Seed);
        S.Bell(Key + 86 + (Seed % 5) * 2, At + .09, .11 * Size, Pan, .54);
    };
    if (!Level)
    {
        int I = 0;
        for (const double At : Steps)
        {
            S.Step(At, .13, -.16, false, ++I);
            Water(At, .086, -.12, I);
        }
        S.Strings(35, {0., 4.62, .11, -.23, .59, 1.5}, .18);
        S.Strings(42, {.21, 4.62, .065, .28, 1.6, 1.3}, .29);
        S.Horn(54, {.47, 1.43, .076, -.31, .24, .54});
        S.Horn(50, {1.41, 1.94, .077, -.31, .15, .47});
        S.Horn(49, {1.93, 3.48, .082, -.31, .22, .98});
        Water(2.31, .075, .4, 57);
        S.Bell(83, 2.35, .049, .4, 3.3);
        for (const auto &[At, Note] : {TPair<double, int>{2.69, 59}, {3.08, 66}, {3.71, 73}, {4.05, 78}, {4.58, 83}})
            S.Harp(Note, At, .052, sin(At * 3.) * .34);
        S.Choir(62, {3.24, 5.64, .07, -.37, .74, 1.35, .83});
        S.Choir(66, {3.8, 6.16, .065, .37, .69, 1.12, .83});
        S.Bell(71, 4.57, .067, .09, 2.5);
        S.Strings(40, {4.64, 6.27, .095, .11, .75, .66}, .27);
        // A soft catch at the temple. A second glint travels to
        // the shoulder, then the low pulse that disturbs the lake.
        S.Wind(5.85, 7.17, 410., 3400., [](double T) {
            return .046 * Swell(T, 5.85, 6.43, 6.55, 7.17);
        }, .24, .38, 46);
        S.Bell(83, 6.98, .046, .25, 1.7);
        S.Harp(78, 7.69, .058, .31);
        S.Harp(71, 8.06, .063, .21);
        S.Wind(7.69, 8.77, 950., 5500., [](double T) {
            return .089 * Swell(T, 7.69, 8.1, 8.28, 8.77);
        }, .18, .42, 37);
        S.Drum(8.55, .41, 46.);
        S.Drum(8.81, .23, 54.);
        S.Wind(11.91, 13.24, 450., 3600., [](double T) {
            return .112 * Swell(T, 11.91, 12.46, 12.88, 13.24);
        }, -.14, .43, 47);
        S.Drum(13.04, .56, 37.);
        for (int K = 0; K < 17; ++K)
            Water(8.6 + .117 * K, .028, .82 * sin(K * 2.2), 70 + K);
    }
    const double From = Level ? 0. : 8.67;
    for (int I = 0; I < 2; ++I)
    {
        const double At = From + (Beat - From) * .47 * I;
        const double To = From + (Beat - From) * (.47 + .51 * I);
        for (int N : {28, 40, 47, 54, 55, 62})
            S.Strings(Key + N + I * 2, {At, To, N < 48 ? .091 : .047, .46 * sin(N), .34, .49}, .48);
        S.Horn(Key + (I ? 49 : 47), {At, To, .103, -.28, .25, .46});
    }
    S.Wind(From, Beat, 540., 4300., [&](double T) {
        return .125 * Swell(T, From, Beat - .37, Beat - .22, Beat);
    }, 0., .6, 11);
    for (int I = 0; I < 8; ++I)
    {
        constexpr int Notes[] = {52, 59, 62, 66, 70, 73, 78, 82};
        S.Harp(Key + Notes[I], FMath::Lerp(From, Beat - .15, I / 7.), .042 + I * .004, .67 * sin(2. * I));
    }

    // The rush of air moves away from the center. The second half of
    // the downstroke is softer and higher, the ends of the feathers.
    S.Drum(Beat, Level ? .63 : .38, 39.);
    S.Drum(Beat + .13, .32, 47.);
    for (int Side : {-1, 1})
    {
        S.Wind(Beat - .24, Beat + 1.58, 46., 700., [&](double T) {
            return .28 * Swell(T, Beat - .24, Beat + .12, Beat + .16, Beat + 1.55);
        }, Side * .44, .68, 25 + Side);
        S.Wind(Beat, Beat + 1.84, 850., 5700., [&](double T) {
            return .09 * Swell(T, Beat, Beat + .31, Beat + .45, Beat + 1.72);
        }, Side * .77, .43, 28 + Side);
    }
    for (int N : {23, 35, 42, 47, 54, 59, 61, 66, 71})
    {
        S.Strings(Key + N, {Beat, Land - .38, (N < 50 ? .116 : .066) * Strong, .54 * sin(N), .21, .82}, .67);
        if (N >= 47) S.Choir(Key + N, {Beat, Land - .49, .055 * Strong, .43 * cos(N), .39, .83, .93});
    }
    constexpr int Tune[] = {59, 63, 64, 66, 71, 68, 66};
    constexpr double At[] = {0., .14, .21, .37, .49, .73, .81, 1.};
    for (int I = 0; I < 7; ++I)
    {
        const double Start = FMath::Lerp(Beat, Land, At[I]), End = FMath::Lerp(Beat, Land, At[I + 1]);
        S.Horn(Key + Tune[I] - 12, {Start, End, .15, -.19, .095, .39});
        S.Strings(Key + Tune[I], {Start, End, .093, .24, .11, .39}, .68);
        if (!Level || Level == 10) S.Choir(Key + Tune[I] + 12, {Start, End, .04, .07, .19, .53, .95});
    }
    if (Level > 0 && Level < 10)
    {
        // A widening spray of overtones as each star reaches the arc.
        constexpr int Chimes[] = {71, 78, 83, 85, 90};
        for (int I = 0; I < Level; ++I)
        {
            const double Side = I - .5 * (Level - 1);
            S.Bell(Key + Chimes[int(FMath::Abs(Side))], Beat + .38 + .08 * I, .028, Side * .19, 1.37);
        }
    }
    if (Level == 10)
    {
        constexpr int Stars[] = {71, 78, 82, 85, 90};
        const double Crest = FMath::Lerp(Beat, Land, .355);
        S.Wind(Beat + .3, Crest + .46, 160., 3200., [&](double T) {
            return .16 * Swell(T, Beat + .3, Crest - .17, Crest, Crest + .46);
        }, 0., .78, 91);
        S.Drum(Crest, .39, 34.);
        for (int N : {47, 54, 66, 71})
            S.Choir(Key + N, {Crest - .24, Land - .92, .071, .57 * sin(N), .32, .69, .98});
        for (int I = 0; I < 5; ++I)
            for (int Side : {-1, 1})
            {
                S.Bell(Key + Stars[I], Beat - .28 + .16 * I + Side * .034, .033, Side * .63, 2.5);
                S.Harp(Key + Stars[I], Crest + .081 * I + Side * .024, .043, Side * .72);
            }
    }
    S.Bell(Key + 83, Beat + .13, .071, .22, 3.61);
    const double Sweep = Level ? FMath::Lerp(Beat, Land, .45) : 13.29;
    S.Wind(Sweep - .29, Sweep + .73, 91., 1750., [&](double T) {
        return .19 * Swell(T, Sweep - .29, Sweep, Sweep + .06, Sweep + .73);
    }, -.21, .57, 59);
    S.Drum(Land, .38, 55.);
    const double Hand = Land + .31 / (!Level ? 1. : Level == 10 ? 1.6 : 2.4);
    S.Step(Hand, .24, -.18, false, 63);
    Water(Hand, .19, -.18, 63);
    for (int I = 0; I < 11; ++I)
        Water(Land + .084 * I, .086 - .006 * I, .68 * sin(I * 1.88), 84 + I);
    for (int N : {35, 47, 54, 63, 66, 71})
        S.Strings(Key + N, {Land, Seconds - 1., N < 48 ? .076 : .039, .37 * sin(N), .32, .91}, .28);
    S.Bell(Key + 71, Land + .32, .071, .15, 3.8);
    if (!Level)
    {
        for (int I = 0; I < 15; ++I)
            Water(18.97 + I * .083, .053 - .002 * I, .71 * cos(I * 2.37), 105 + I);
        S.Horn(54, {20.24, 21.2, .076, -.31, .24, .54});
        S.Horn(50, {21.18, 21.71, .077, -.31, .15, .47});
        S.Horn(49, {21.7, 23.24, .082, -.31, .22, .98});
        Water(21.41, .067, .14, 27);
        Water(22.07, .04, -.12, 30);
        S.Wind(20.58, 23.43, 1650., 5600., [](double T) {
            return (.04 + .026 * sin(7. * T)) * Swell(T, 20.58, 21.1, 23.04, 23.43);
        }, .31, .24, 67);
        S.Harp(78, 22.26, .047, .37);
        S.Bell(83, 23.35, .058, .12, 2.2);
        S.Harp(59, 23.99, .046, -.09);
        S.Bell(83, 24.75, .046, -.25, 2.14);
        S.Wind(24.95, 26.39, 161., 1560., [](double T) {
            return .068 * Swell(T, 24.95, 25.17, 25.31, 26.39);
        }, -.07, .51, 17);
    }
    S.Finish(Out);
    if (Level)
        for (int16 &Sample : Out) Sample = int16(Sample * .66);
}
} // namespace Cinema

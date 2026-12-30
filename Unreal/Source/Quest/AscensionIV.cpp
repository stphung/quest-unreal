#include "AscensionSet.h"
#include "Async/ParallelFor.h"
#include "Components/PointLightComponent.h"
#include "QuestTerrainArt.h"
#include "Scenery.h"
#include "Score.h"

// The fourth Ascension. A mountainside comes down on a village, and the hero stops it
// with their back, their wings and the sole of one boot. The giant of the third film
// stands in the lake and looks east. The slope lies behind it, in the west.
//
// The wave is one finished piece from the start. It lies in the slope, rises out of it
// on the way down and stays as it stops. Dust and blocks run ahead of it.
namespace Cinema::Avalanche
{
using namespace Ascent;
using Meadow::Terra::Blend;

constexpr double Crack = 1.15, Watch = 2.15, Loose = 4., Leave = 8.2, Roofs = 10.2, Land = 11.75, Face = 11.8, Blow = 13.4;
constexpr double Close = 16., Gives = 16.15, Thrown = 16.75, Stop = 18.35, Circle = 19.6;
constexpr double Wide = 23., Door = 23.7, Rest = 28.;
constexpr double Wall = -6800.;            // The upper wall of the highest house.
constexpr double Sill = Wall - 295.;       // The stone step before its door.
constexpr double Held = Sill - 58.;        // Where the hero comes to a stop,
constexpr double Given = 1000.;            // after giving this much ground.
constexpr double Top = -14300.;            // The line at which the snow breaks.
const V Shelf(214., -646., 4151.);         // On the shoulder of the giant.
const Finish White(0xc4dcf4, .88, .01, .5), Shaded(0x6f8bb6, .9, 0., .22), Ice(0x8fc2dc, .3, .12, .5);
const Finish Bark(0x2f2a31, .9, .02, .1), Timber(0x4a3335, .86, .03, .17), Slate(0x394464, .83, .08, .26);
const Finish Glow(0xffb75c, 1., 0., 2.7), Unlit(0x1c2534, .4, .2, .1);

// A soft corner where a slope changes.
double Corner(double U, double At, double Soft) { return Soft * FMath::Loge(1. + FMath::Exp(FMath::Clamp((U - At) / Soft, -40., 40.))); }
double Hill(double X, double Y)
{
    const double U = -X - 5400.;
    double Z = .37 * Corner(U, 0., 60.) - .29 * Corner(U, 1390., 60.) + .6 * Corner(U, 2950., 260.) - .55 * Corner(U, 9700., 600.) - 25.;
    // A gully. Its sides are higher, and only they are rough.
    const double Aside = FMath::Max(0., FMath::Abs(Y) - 900.), High = Ease(U, 100., 3600.);
    Z += High * .000028 * Aside * Aside;
    const double Rough = Ease(Aside, 0., 1300.) + .35 * Ease(U, 3000., 4200.);
    return Z + Rough * High * (430. * (Highland::Broken(float(X * .0011), float(Y * .0014), 53, 4) - .5) +
                               90. * (Highland::Broken(float(X * .006), float(Y * .007), 11, 3) - .5));
}
V OnHill(double X, double Y, double Over = 0.) { return V(X, Y, Hill(X, Y) + Over); }

// How far the hero has been pushed. Fast at first, and slower all the way.
double Pushed(double T)
{
    const double U = FMath::Clamp((T - Blow) / (Stop - Blow), 0., 1.);
    return Given * (1. - FMath::Pow(1. - U, 2.3));
}
double Stand(double T) { return Held - Given + Pushed(T); }
// The foot of the wave.
double Front(double T)
{
    const double Met = Held - Given - 36.;
    if (T >= Blow)
        return Stand(T) - 36.;
    return FMath::Lerp(Top + 260., Met, FMath::Pow(FMath::Clamp((T - Loose - .35) / (Blow - Loose - .35), 0., 1.), 1.85));
}
// It rises out of the slope as it comes down.
double Sunk(double T) { return 2750. * (1. - Ease(T, 5.6, Blow - .1)); }

constexpr House Village[] = {{-5640., -1180., 1., 5.}, {-5720., 540., .95, 5.7}, {-5900., -330., 1.1, 6.2}, {-6060., 1240., 1., 6.}, {-6150., -1560., 1.05, 6.7},
                             {-6310., 520., .95, 7.1}, {-6420., -820., 1., 7.3}, {-6560., 1660., .9, 7.6}};

TConstArrayView<House> Houses() { return Village; }
V Halted() { return V(Held - 36., 0., Hill(Held, 0.)); }
void Mountainside(Mesh &Slope, Mesh &Woods)
{
    constexpr int Across2 = 191, Down = 231;
    Slope.Patch(Across2, Down, [](int I, int J) -> Mesh::PatchSample {
        const double A = 2. * I / (Across2 - 1.) - 1., B = double(J) / (Down - 1);
        const double Y = 6900. * A * (.35 + .65 * A * A), X = -5180. - 10800. * B * (.55 + .45 * B);
        constexpr double E = 14.;
        const V N = V(Hill(X - E, Y) - Hill(X + E, Y), Hill(X, Y - E) - Hill(X, Y + E), 2. * E).GetSafeNormal();
        const double Drift = Highland::Broken(float(X * .004), float(Y * .0016), 71, 4), Steep = 1. - N.Z;
        Finish Dye = Blend(White, Shaded, FMath::Clamp(.75 * (Drift - .35) + .5 * Steep, 0., 1.));
        Dye = Blend(Dye, Slate, Ease(Steep + .3 * (Drift - .5), .36, .5));
        return {V(X, Y, Hill(X, Y)), N, Blend(Slate.Shade(.7), Dye, Ease(Hill(X, Y), 6., 40.))};
    });
    FRandomStream Pick(4141);
    for (int I = 0; I < 330; ++I)
    {
        const double U = Pick.FRand(), Side = Pick.FRand() < .5 ? -1. : 1.;
        const double X = -5500. - 7600. * U, Y = Side * (1950. + 420. * sin(X * .002) + 3700. * FMath::Square(Pick.FRand()));
        Pine(Woods, OnHill(X, Y, -8.), Pick.FRandRange(190., 430.), I, .3, 13);
        if (I % 5 == 0)
            Meadow::Terra::Outcrop(Woods, OnHill(X - 160., Y + 210., -90.), V(210., 260., 280.) * Pick.FRandRange(.5, 1.2), Slate, .1);
    }
}

// A log house from the ground up. Its door is in the wall toward the slope.
void Cabin(Mesh &M, V Foot, V Half, bool Near)
{
    const double High = Half.Z;
    M.Block(Foot + V(0., 0., -70.), V(Half.X + 16., Half.Y + 16., 82.), Slate);
    if (Near)
    {
        // Round logs, crossed at the corners. The doorway stays open.
        constexpr double Gap = 58., Log = 12.;
        for (int I = 0; I < int(2. * High / (2. * Log)); ++I)
        {
            const double Z = 12. + Log * (2 * I + 1), Shade = .86 + .22 * sin(I * 2.7);
            for (const double S : {-1., 1.})
            {
                M.Stem(Foot + V(-Half.X - 24., S * Half.Y, Z), Foot + V(Half.X + 24., S * Half.Y, Z), Log, Log, Timber.Shade(Shade), 9);
                if (Z < 226.)
                    M.Stem(Foot + V(-Half.X, S * Gap, Z), Foot + V(-Half.X, S * (Half.Y + 24.), Z), Log, Log, Timber.Shade(Shade), 9);
            }
            M.Stem(Foot + V(Half.X, -Half.Y - 24., Z), Foot + V(Half.X, Half.Y + 24., Z), Log, Log, Timber.Shade(Shade), 9);
            if (Z >= 226.)
                M.Stem(Foot + V(-Half.X, -Half.Y - 24., Z), Foot + V(-Half.X, Half.Y + 24., Z), Log, Log, Timber.Shade(Shade), 9);
        }
        for (const double S : {-1., 1.})
            M.Block(Foot + V(-Half.X - 13., S * (Gap + 5.), 122.), V(8., 9., 112.), Bark);
        M.Block(Foot + V(-Half.X - 13., 0., 236.), V(8., Gap + 22., 9.), Bark);
    }
    else
        M.Block(Foot + Up * High, V(Half.X, Half.Y, High), Timber);
    // The ridge runs with the slope. A thick coat of snow lies on it.
    const double Eave = 2. * High + 6., Rise = Half.Y * .72, Long = Half.X + 46.;
    const double Tilt = FMath::RadiansToDegrees(FMath::Atan2(Rise, Half.Y)), Lies = FMath::Sqrt(Rise * Rise + Half.Y * Half.Y) * .5 + 26.;
    for (const double S : {-1., 1.})
    {
        const V Middle = Foot + V(0., S * Half.Y * .52, Eave + Rise * .5);
        const FRotator Pitched(0., 0., -S * Tilt * -1.);
        M.Block(Middle, V(Long, Lies, 7.), Bark, Pitched);
        M.Block(Middle + Up * 21., V(Long - 5., Lies - 3., 15.), White, Pitched);
        const double End = S * (Half.X + 2.);
        M.Tri(Foot + V(End, -Half.Y, Eave - 8.), Foot + V(End, Half.Y, Eave - 8.), Foot + V(End, 0., Eave + Rise), Timber.Shade(.8), V(S, 0., 0.));
    }
    M.Stem(Foot + V(.3 * Half.X, 0., Eave), Foot + V(.3 * Half.X, 0., Eave + Rise + 75.), 26., 23., Slate, 7);
    M.Oval(Foot + V(.3 * Half.X, 0., Eave + Rise + 78.), V(29., 29., 11.), White, 8);
}
V Window(const House &H) { return OnHill(H.X + 112. * H.Size, H.Y, 118. * H.Size); }
void Cabins(Mesh &Homes)
{
    for (const auto &H : Village)
    {
        Cabin(Homes, OnHill(H.X, H.Y, 10.), V(112., 96., 84.) * H.Size, false);
        Homes.Block(Window(H) - East * 2., V(3., 27., 25.) * H.Size, Unlit);
    }
}

// The wave, from the foot in front to where it lies on the slope behind. Measured
// from where it meets the hero: uphill, across and up.
V Curl(double A, double Y)
{
    struct Spot { double D, Z; };
    constexpr Spot Line[] = {{-14., -150.}, {4., -20.}, {13., 90.}, {30., 200.}, {74., 330.}, {190., 560.}, {345., 860.}, {452., 1190.}, {470., 1530.}, {372., 1890.}, {150., 2220.},
                             {-170., 2480.}, {-520., 2600.}, {-820., 2545.}, {-1010., 2385.}, {-985., 2470.}, {-800., 2700.}, {-420., 2850.}, {100., 2900.}, {760., 2830.}, {1600., 2690.}, {2700., 2560.}, {4000., 2480.}};
    constexpr int Last = UE_ARRAY_COUNT(Line) - 1;
    const double At = FMath::Clamp(A, 0., 1.) * Last;
    const int I = FMath::Min(int(At), Last - 1);
    const double U = At - I;
    const auto P = [&](int J) { return FVector2D(Line[FMath::Clamp(J, 0, Last)].D, Line[FMath::Clamp(J, 0, Last)].Z); };
    const FVector2D S = FMath::CubicInterp(P(I), (P(I + 1) - P(I - 1)) * .5, P(I + 1), (P(I + 2) - P(I)) * .5, U);
    // Lower and further back toward both ends, and never the same twice.
    const double Far = FMath::Abs(Y) / 3000., Low = 1. - .62 * FMath::Pow(FMath::Min(1., Far), 2.6);
    const double Ragged = Ease(S.Y, 150., 900.);
    const double Lump = Highland::Broken(float(Y * .0042 + 9.), float(At * .33), 87, 4) - .5, Fine = Highland::Broken(float(Y * .017), float(At * 1.3), 29, 3) - .5;
    const double Reach = 1. + .22 * sin(Y * .0021 + .6) + .1 * sin(Y * .0053);
    double D = S.X < 0. ? S.X * Reach : S.X, Z = S.Y * (S.Y > 0. ? Low * (1. + .06 * sin(Y * .0034 + 1.)) : 1.);
    D += 520. * FMath::Square(FMath::Min(1.3, Far)) * (1. - Ragged) + Ragged * (420. * Lump + 90. * Fine);
    Z += Ragged * (300. * Lump + 70. * Fine);
    // Room for a back, two arms and two wings. Lumps of old snow stick out of the foot, but not where the hero stands.
    D += 84. * (1. - Ragged);
    D -= (1. - Ragged) * Ease(FMath::Abs(Y), 130., 420.) * (170. * (Lump + .35) + 60. * Fine);
    return V(-D, Y, Z);
}
void Breaker(Mesh &Surf, Mesh &Wreck)
{
    constexpr int Along2 = 241, Up2 = 116;
    Surf.Patch(Along2, Up2, [](int I, int J) -> Mesh::PatchSample {
        const double B = 2. * I / (Along2 - 1.) - 1., Y = 3300. * B * (.42 + .58 * B * B), A = double(J) / (Up2 - 1);
        const V P = Curl(A, Y), Da = Curl(A + .004, Y) - Curl(A - .004, Y), Db = Curl(A, Y + 9.) - Curl(A, Y - 9.);
        V N = (Db ^ Da).GetSafeNormal();
        // The face looks down the slope, the back up into the sky.
        if ((A < .5 && N.X < 0. && A < .3) || (A > .72 && N.Z < 0.))
            N = -N;
        const double Streak = Highland::Broken(float(Y * .009), float(A * 9.), 45, 4), Deep = Swell(A, .1, .3, .5, .66);
        Finish Dye = Blend(White, Shaded, FMath::Clamp(.75 * (Streak - .3) + .4 * Deep, 0., 1.));
        Dye = Blend(Dye, Ice, .7 * Ease(Streak, .58, .76) * Deep);
        return {P, N, Dye};
    });
    // Ice, whole trees and stones that it took along.
    FRandomStream Pick(1207);
    for (int I = 0; I < 120; ++I)
    {
        const double Y = Pick.FRandRange(-2500., 2500.), A = Pick.FRandRange(.2, .66);
        const V P = Curl(A, Y), Out = (Curl(A, Y + 9.) - Curl(A, Y - 9.) ^ (Curl(A + .004, Y) - Curl(A - .004, Y))).GetSafeNormal() * (A < .3 ? 1. : 1.);
        const double R = Pick.FRandRange(26., 105.);
        Meadow::Terra::Outcrop(Wreck, P - Out * (.2 * R), V(R, R * 1.2, R * .8), I % 3 ? White.Shade(Pick.FRandRange(.8, 1.05)) : I % 2 ? Ice : Slate);
    }
    for (int I = 0; I < 23; ++I)
    {
        const double Y = -2350. + 205. * I + Pick.FRandRange(-60., 60.), A = Pick.FRandRange(.24, .62);
        if (FMath::Abs(Y) < 230. && A < .34)
            continue;
        const V P = Curl(A, Y), Way = V(Pick.FRandRange(.5, 1.), Pick.FRandRange(-.8, .8), Pick.FRandRange(-.55, .65)).GetSafeNormal();
        const double Long = Pick.FRandRange(240., 470.);
        Wreck.Stem(P - Way * 90., P + Way * Long, 15., 4., Bark, 8);
        // What is left of its branches hangs to one side.
        for (int J = 0; J < 11; ++J)
        {
            const double U = .22 + .07 * J, Turn = J * 2.4;
            V E, F;
            Way.FindBestAxisVectors(E, F);
            const V Twig = (E * cos(Turn) + F * sin(Turn) + Way * .5 - Up * .3).GetSafeNormal() * (110. * (1.15 - U));
            const V Root = P + Way * (Long * U);
            Wreck.Stem(Root, Root + Twig, 4., 1.2, Bark, 5);
            Wreck.Oval(Root + Twig * .62, V(26., 26., 13.) * (1.3 - U), J % 3 ? Finish(0x24473f, .92, 0., .1) : White, 7);
        }
    }
}

struct AscensionIV final : Climb
{
    NightLake Night;
    Flight Wings;
    Mesh Slope{false}, Woods{false}, Homes{false}, Yard{false}, Leaf{false}, Someone{false}, King{false}, Surf{false}, Wreck{false}, Tree{false}, Tongue{false};
    UProceduralMeshComponent *Wave = nullptr, *Broken = nullptr, *Spill = nullptr, *DoorLeaf = nullptr;
    UProceduralMeshComponent *Debris = nullptr, *Dust = nullptr, *Shine = nullptr, *Falling[16] = {};
    UPointLightComponent *Hearth = nullptr, *Pane = nullptr, *Lower[2] = {};
    TArray<double> Steps;

    AscensionIV() : Climb(4, {{TEXT("Crack"), Crack}, {TEXT("Loose"), Loose}, {TEXT("Leave"), Leave}, {TEXT("Roofs"), Roofs}, {TEXT("Land"), Land}, {TEXT("Blow"), Blow},
                              {TEXT("Close"), Close}, {TEXT("Stop"), Stop}, {TEXT("Round"), Circle}, {TEXT("Wide"), Wide}, {TEXT("Rest"), Rest}},
                          {{12.2, 14.8, TEXT("Not one step more.")}}, Rest, 24.)
    {
    }

    // ---------------------------------------------------------------- the sound

    void Soundtrack()
    {
        Score S(Lines.Now(Rest) + 1.);
        S.Follow([this](double T) { return Lines.Now(T); }, [this](double T) { return Lines.Story(T); });
        S.Wind(0., Rest, 120., 520., [](double T) { return .03 * Ease(T, 0., .6) * (1. - .85 * Swell(T, 11.9, 12.3, 18.6, 21.)); }, .15, .5, 4);
        S.Horn(42, {.2, 3.6, .08, -.25, .8, 1.1});
        // One dry crack, and the lake gives it back twice.
        S.Crackle(Crack, Crack + .12, .75, 9);
        S.Drum(Crack, .5, 88.);
        for (const double Late : {.62, 1.2})
            S.Wind(Crack + Late, Crack + Late + .5, 300., 1500., [=](double T) { return .07 / (1. + Late) * Swell(T, Crack + Late, Crack + Late + .04, Crack + Late + .06, Crack + Late + .5); }, Late > 1. ? .7 : -.7, .4, 6);
        S.Wind(2.7, 3.5, 2100., 6200., [](double T) { return .028 * Swell(T, 2.7, 2.85, 3., 3.5); }, .3, .6, 8);
        // It never stops growing, except for the breath before it lands.
        const auto Roar = [](double T) {
            return (.02 + .3 * FMath::Square(Ease(T, Loose, Blow - 1.))) * Ease(T, Loose, Loose + 1.2) * (1. - .86 * Swell(T, 12.1, 12.55, Blow - .1, Blow)) *
                   (1. + .35 * Swell(T, Blow, Blow + .05, 14.2, 15.)) * (1. - Ease(T, Stop - .12, Stop + .3));
        };
        S.Wind(Loose, Stop + .4, 34., 210., Roar, 0., .3, 21);
        S.Wind(Loose + .8, Stop + .4, 260., 2600., [&](double T) { return .42 * Roar(T); }, -.15, .5, 22);
        S.Growl(5.4, Stop, 31., 58., .16, 5);
        for (const double At : {7.2, 7.9, 8.5, 8.9, 9.5, 9.9, 10.6, 11.2, 14.1, 15.2, 16.2})
            S.Crackle(At, At + .22, .2, int(At * 31.));
        // The flight.
        S.Wind(Leave, Land + .2, 240., 3000., [](double T) { return .17 * Swell(T, Leave, Roofs - .3, Land - .5, Land + .2) * (1. + .3 * sin(T * 9.)); }, .2, .35, 14);
        for (int I = 0; I < 4; ++I)
            S.Strings(38. + 7. * I, {Loose + .6 + .7 * I, 12., .07 + .012 * I, .4 * cos(2. * I), 1.8, .35});
        S.Drum(Land, .5, 58.);
        S.Step(Land, .3, 0., false, 4);
        // One breath.
        S.Wind(12.45, 13.2, 420., 2300., [](double T) { return .1 * Swell(T, 12.45, 12.95, 13.05, 13.2); }, .05, .5, 17);
        S.Drum(Blow, .95, 38.);
        S.Drum(Blow + .07, .6, 61.);
        S.Horn(37, {Blow, 16.1, .15, -.2, .1, .5});
        S.Horn(44, {Blow + .1, 16.1, .12, .25, .1, .5});
        S.Drum(Gives, .6, 46.);
        S.Strings(43, {Gives, Stop, .12, -.3, .3, .06});
        S.Strings(49, {Gives + .4, Stop, .11, .3, .3, .06});
        S.Strings(55, {Thrown, Stop, .11, 0., .3, .06});
        S.Drum(Stop, .8, 44.);
        S.Step(Stop, .34, 0., true, 41);
        // Snow trickles, ice ticks, and somebody breathes.
        S.Wind(Stop + .1, 21.8, 2600., 7000., [](double T) { return .05 * Swell(T, Stop + .1, Stop + .3, 18.9, 21.8); }, -.35, .7, 31);
        for (const double At : {19.1, 19.9, 20.35, 21.15, 22.05, 22.7, 24.4, 26.1})
            S.Bell(91. + 5. * sin(At * 9.), At, .035, .6 * sin(At * 5.), .35);
        for (const double At : {18.9, 20.05, 21.5, 22.6, 23.6, 24.7, 25.9})
            S.Wind(At, At + .85, 260., 1700., [=](double T) { return .055 * Swell(T, At, At + .3, At + .4, At + .85); }, 0., .5, int(At * 7.));
        for (const double At : Steps)
            S.Step(At, .12, .1, false, int(At * 13.));
        // The door, and a small melody.
        S.Growl(Door, Door + .5, 210., 330., .035, 3);
        constexpr double Tune[][2] = {{24.1, 66.}, {24.65, 69.}, {25.2, 73.}, {26., 71.}, {26.55, 69.}, {27.3, 66.}};
        for (const auto &Note : Tune)
            S.Harp(Note[1], Note[0], .15, .2);
        S.Strings(42, {23.9, Rest + .4, .055, -.3, 1.4, 1.3}, .25);
        S.Strings(50, {24.4, Rest + .4, .05, .3, 1.4, 1.3}, .25);
        S.Horn(49, {26.2, Rest + .4, .075, -.25, .5, .8});
        S.Finish(Sound, 1.95);
    }

    // ---------------------------------------------------------------- the place

    static V Foot4() { return V(Wall + 250., 0., Hill(Wall, 0.) + 4.); }
    void Farm()
    {
        Cabins(Homes);
        const V Foot = Foot4();
        Cabin(Yard, Foot, V(250., 215., 126.), true);
        // Inside: a floor, a back wall and a stove that glows.
        Yard.Block(Foot + V(0., 0., 5.), V(236., 200., 6.), Timber.Shade(.7));
        Yard.Block(Foot + V(120., 0., 120.), V(6., 200., 116.), Finish(0x7b4b31, .85, .03, .5));
        // A small window beside the door, the step, and a path trodden to it.
        Yard.Block(Foot + V(-262., 137., 143.), V(5., 31., 29.), Bark);
        const double Ground = Hill(Sill, 0.);
        Yard.Block(V(Sill + 26., 0., Ground + 2.), V(26., 88., 15.), Slate.Shade(1.25), FRotator(0., 2., 0.));
        Yard.Block(V(Sill + 26., 2., Ground + 19.), V(23., 81., 3.), White, FRotator(0., 2., 0.));
        for (int I = 0; I < 6; ++I)
            Yard.Block(V(Sill + 80. + 36. * I, 7. * sin(I * 2.2), Hill(Sill + 80. + 36. * I, 0.) + 1.), V(16., 34., 5.), Slate.Shade(.9 + .1 * (I % 3)), FRotator(0., 14. * sin(I * 1.9), 0.));
        // The fence. It ends on both sides of the step.
        for (const double S : {-1., 1.})
            for (int I = 0; I < 9; ++I)
            {
                const V A = OnHill(Sill - 12., S * (150. + 128. * I), 0.), B = OnHill(Sill - 12., S * (278. + 128. * I), 0.);
                Yard.Stem(A - Up * 20., A + V(2. * sin(I * 3.), 0., 104.), 8., 7., Bark, 7);
                Yard.Oval(A + V(2. * sin(I * 3.), 0., 106.), V(12., 12., 8.), White, 7);
                for (const double Z : {42., 82.})
                {
                    Yard.Stem(A + Up * (Z + 3. * sin(I * 5.)), B + Up * (Z + 3. * sin(I * 5. + 5.)), 5.5, 5., Timber, 6);
                    Yard.Stem(A + Up * (Z + 6. + 3. * sin(I * 5.)), B + Up * (Z + 6. + 3. * sin(I * 5. + 5.)), 4., 4., White, 5);
                }
            }
        FRandomStream Pick(77);
        for (int I = 0; I < 40; ++I)
        {
            const double X = Pick.FRandRange(Sill - 1300., Wall), Y = Pick.FRandRange(420., 1500.) * (I % 2 ? 1. : -1.);
            Yard.Oval(OnHill(X, Y, -6.), V(Pick.FRandRange(40., 120.), Pick.FRandRange(30., 90.), Pick.FRandRange(14., 34.)), White.Shade(Pick.FRandRange(.86, 1.04)), 12);
        }
        // The leaf turns on its left edge, and somebody stands behind it.
        for (int I = 0; I < 5; ++I)
            Leaf.Block(V(0., 11. + 22. * I, 108.), V(3.5, 10.4, 102.), Timber.Shade(1. + .16 * sin(I * 3.1)));
        for (const double Z : {48., 170.})
            Leaf.Block(V(-5., 55., Z), V(3., 53., 7.), Bark);
        Someone.Loft({{V(0., 0., 0.), 25., 22.}, {V(0., 0., 60.), 19., 20.}, {V(0., 0., 118.), 15., 24.}, {V(0., 0., 134.), 8., 9.}}, Bark, 14);
        Someone.Oval(V(0., 0., 149.), V(12., 11., 15.), Bark, 12);
    }

    // What breaks past on the left when the wing gives way.
    void Slide()
    {
        Tongue.Patch(49, 33, [](int I, int J) -> Mesh::PatchSample {
            const auto At = [](double A, double B) {
                const double High = 165. * FMath::Pow(FMath::Max(0., sin(Pi * FMath::Clamp(A, 0., 1.))), .6) * (1. - .75 * FMath::Pow(FMath::Clamp(B, 0., 1.), 3.));
                const double Lump = Highland::Broken(float(A * 7.), float(B * 9.), 65, 4) - .5;
                return V(-900. + 900. * B - 260. * FMath::Square(2. * A - 1.), -640. + 560. * A, High * (1. + .9 * Lump) - 22.);
            };
            const double A = I / 48., B = J / 32.;
            const V N = ((At(A + .01, B) - At(A - .01, B)) ^ (At(A, B - .01) - At(A, B + .01))).GetSafeNormal();
            return {At(A, B), N.Z < 0. ? -N : N, Blend(White, Shaded, .7 * Highland::Broken(float(A * 9.), float(B * 14.), 3, 3))};
        });
    }

    void Draft() override
    {
        Steps = Footfalls();
        ParallelFor(15, [&](int I) {
            if (I == 0) Soundtrack();
            else if (I == 1) Night.Horizon(true, false);
            else if (I == 2) Night.Water(false);
            else if (I == 3) Giant(King, false);
            else if (I == 4) Mountainside(Slope, Woods);
            else if (I == 5) Farm();
            else if (I == 6)
            {
                Breaker(Surf, Wreck);
                Slide();
                Pine(Tree, V::ZeroVector, 330., 7, .1, 16);
            }
            else Wings.Make(I - 7, 4);
        }, EParallelForFlags::Unbalanced);
    }

    static V Bole(int I) { return OnHill(-8700. - 330. * (I % 8) - 60. * sin(I * 4.), (I % 2 ? 1. : -1.) * (330. + 190. * (I * 5 % 7)), -6.); }

    void Raise(Set &Stage) override
    {
        using Paint = Set::EPaint;
        const auto Here = FTransform::Identity;
        Night.PlaceLake(Stage);
        Wings.Raise(Stage);
        Stage.Put(King, Paint::Solid, true, Here);
        Stage.Put(Slope, Paint::Solid, true, Here);
        Stage.Put(Woods, Paint::Living, true, Here);
        Stage.Put(Homes, Paint::Solid, true, Here);
        Stage.Put(Yard, Paint::Solid, true, Here);
        const V Foot = Foot4();
        DoorLeaf = Stage.Put(Leaf, Paint::Solid, true, FTransform(Foot + V(-262., -55., 8.)));
        Stage.Put(Someone, Paint::Solid, true, FTransform(Foot + V(-170., 14., 10.)));
        Wave = Stage.Put(Surf, Paint::Solid, true, Here);
        Broken = Stage.Put(Wreck, Paint::Solid, true, Here);
        Spill = Stage.Put(Tongue, Paint::Solid, true, Here);
        for (int I = 0; I < int(UE_ARRAY_COUNT(Falling)); ++I)
            Falling[I] = Stage.Put(Tree, Paint::Living, true, FTransform(Bole(I)));
        Mesh Empty(false);
        Debris = Stage.Put(Empty, Paint::Solid, true, Here);
        Dust = Stage.Put(Empty, Paint::Smoke, false, Here);
        Shine = Stage.Put(Empty, Paint::Glow, false, Here);
        // The stove throws the shadow of whoever opens. The pane lights the hero's face.
        Hearth = Stage.Lamp(Foot + V(95., 34., 112.), 1350., FLinearColor(1.f, .5f, .19f), true);
        Pane = Stage.Lamp(Foot + V(-300., 137., 150.), 1250., FLinearColor(1.f, .52f, .22f), false);
        for (const int I : {0, 1})
            Lower[I] = Stage.Lamp(Window(Village[I * 2]) + East * 40., 700., FLinearColor(1.f, .45f, .16f), false);
    }

    // -------------------------------------------------------------- the contact

    void Hands(double T, Actor &H) const
    {
        const double Arm = Build->Reach;
        const FQuat Body = H.Facing() * FRotator(0., 90., 0.).Quaternion();
        const V Chest = H.Feet + Body.RotateVector(V(H.Sway.X + .5 * H.Lean, H.Sway.Y, Build->SwordArm.Z + H.Sway.Z - 50. * H.Kneel));
        const auto By = [&](double Ahead, double Right, double High) { return Chest + Body.RotateVector(V(Ahead, Right, High) * Arm); };
        // Out to both sides for the landing, then flat against the snow behind.
        const double Brake = Swell(T, Land - .75, Land - .25, Land + .15, Land + .7), Set = Ease(T, 12.2, 12.9);
        const double RightOff = Ease(T, 20.75, 21.3), LeftOff = Ease(T, 19.95, 20.55), Up1 = Ease(T, Gives + .22, Thrown), Strain = sin(T * 41.) * Swell(T, Blow, Blow + .1, Stop - .2, Stop);
        const double Knees = Ease(T, 23.5, 24.5) * (1. - Ease(T, 26.5, 27.4));
        const V Behind = V(-25., 57., -34.), Raised = V(-17., -31., 44.);
        const V Lap = Body.RotateVector(V(31., 0., 0.)) + H.Feet + Up * 66.;
        const V Side = Body.RotateVector(Across);
        V Right = FMath::Lerp(By(16., 74., 12.), By(Behind.X, Behind.Y, Behind.Z), Set), Left = FMath::Lerp(By(16., -74., 12.), By(Behind.X, -Behind.Y, Behind.Z), Set);
        Left = FMath::Lerp(Left, By(Raised.X, Raised.Y, Raised.Z), Up1);
        H.Give = FMath::Max3(Brake, Set * (1. - RightOff), Knees);
        H.Reach = FMath::Max3(Brake, Set * (1. - LeftOff), Knees);
        H.Hilt = FMath::Lerp(Right, Lap + Side * 21., Knees) + V(.4, .3, .5) * Strain;
        H.Palm = FMath::Lerp(Left, Lap - Side * 21., Knees) + V(.3, -.4, .5) * Strain;
        const double Flat = Set * (1. - Knees);
        H.Right.Open = FMath::Max(Brake, Flat * (1. - RightOff));
        H.Left.Open = FMath::Max(Brake, Flat * (1. - LeftOff));
        H.Right.Spread = H.Left.Spread = .6 * Set;
        H.Wrist = FMath::Lerp(FRotator(20., -30., 10.), FRotator(74., 95., 0.), Up1 * (1. - Knees));
        H.Steel = FRotator(-70., H.Heading - 90., 12.).Quaternion();
    }

    // The two wings. The left one bends in when the snow breaks past.
    void Spread(double T, Flight::Stroke &Left, Flight::Stroke &Right) const
    {
        const double Fly = Swell(T, Leave - .1, Leave + .5, Land - .8, Land - .35), Brake = Swell(T, Land - .8, Land - .3, Land + .1, Land + .6);
        const double Set = Swell(T, 12.1, 12.8, 20.6, 21.4), Quake = Swell(T, Blow, Blow + .05, Stop - .1, Stop) * sin(T * 37.);
        const double Beat = sin((T - Leave) * 8.4) * Swell(T, Leave + .2, Leave + .6, Roofs - .6, Roofs);
        const double Fold = Along(T, {{0., 74.}, {Leave - .5, 74.}, {Leave - .05, 66.}, {Leave + .35, 38.}, {Roofs, 49.}, {Land - .8, 45.}, {Land - .25, 6.}, {Land + .3, 24.},
                                     {12.8, 13.}, {Blow, 13.}, {Blow + .12, 27.}, {Close, 22.}, {Stop, 19.}, {20.6, 22.}, {21.5, 55.}, {23.5, 64.}, {Rest, 71.}});
        const double Pitch = 5. + 24. * Beat * Fly + 38. * Brake - 9. * Set + 1.6 * Quake + 4. * Swell(T, Blow - .7, Blow - .2, Blow, Blow + .3) - 13. * Ease(T, 21., 22.4);
        Left = {Fold, Pitch, 4. * Beat * Fly};
        Right = Left;
        const double Bent = Swell(T, Gives, Gives + .3, Thrown + .15, Stop - .3);
        Left.Fold += 43. * Bent + 15. * Swell(T, Thrown, Stop, 20., 20.6);
        Left.Pitch -= 27. * Bent + 9. * Swell(T, Thrown, Stop, 21., 22.5);
        Left.Trail += 5. * Bent;
    }

    void Dress(double Now, Shot &Out) override
    {
        const double T = Now < 0. ? 0. : Lines.Story(Now);
        Actor &H = Out.Hero;
        H.Gear = &Worn;
        Hands(T, H);
        Flight::Stroke Left, Right;
        Spread(T, Left, Right);
        Wings.Carry(H, *Build, Left, Right);

        // The wave, and the trees in its way.
        const double At = Front(T), Under = Sunk(T);
        const bool Seen = T > 5.4;
        const V Place = V(At, 0., Hill(At + 36., 0.) - Under);
        for (auto *Part : {Wave, Broken})
        {
            Part->SetVisibility(Seen);
            Part->SetWorldLocation(District + Place);
        }
        const double Slip = Ease(T, Gives, Stop - .2);
        Spill->SetVisibility(T > Gives);
        Spill->SetWorldLocation(District + OnHill(FMath::Lerp(At - 40., Sill + 95., Slip), 0., -70. + 72. * Ease(T, Gives, Gives + .4)));
        for (int I = 0; I < int(UE_ARRAY_COUNT(Falling)); ++I)
        {
            const V Root = Bole(I);
            // It breaks a little before the wall gets there, falls down the slope and is gone under it.
            const double Over = Ease(At + 520., Root.X, Root.X + 540.);
            Falling[I]->SetVisibility(At < Root.X + 700.);
            Falling[I]->SetWorldLocationAndRotation(District + Root + V(260. * Over, 0., -.3 * 260. * Over), FRotator(-96. * Over, 11. * sin(I * 3.) * Over, 0.));
        }
        // The door.
        const double Open = 98. * Ease(T, Door, Door + 1.1);
        DoorLeaf->SetWorldRotation(FRotator(0., Open, 0.));
        const double Flicker = 1. + .05 * sin(T * 9.) + .04 * sin(T * 23.);
        Hearth->SetIntensity(30000. * Flicker * Ease(T, Door + .05, Door + .9));
        Pane->SetIntensity(5200. * Flicker * Ease(T, 7.5, 7.8));
        for (const int I : {0, 1})
            Lower[I]->SetIntensity(3000. * Ease(T, Village[I * 2].Lit, Village[I * 2].Lit + .2));
        Powder(T, Out, At);
    }

    // Everything small: the crack, blocks that roll, powder, furrows, breath and lamps.
    void Powder(double T, const Shot &Out, double At)
    {
        const Actor &H = Out.Hero;
        const V Eye = Out.Camera.Eye, View = (Out.Camera.Target - Eye).GetSafeNormal();
        const V Right = (Up ^ View).GetSafeNormal(), High = View ^ Right;
        Mesh Rubble(false), Mist(false), Lamps(false);
        const FLinearColor Snow(.72f, .84f, 1.f);
        const auto Cloud = [&](V P, double R, double Body, double Seed) {
            const double Thick = Body * Ease((P - Eye).Size(), 1.2 * R, 3. * R);
            if (Thick > .004)
                Mist.Puff(P, Right * R, High * (R * .8), Snow, float(Thick), float(Seed));
        };
        // Windows.
        for (const auto &Home : Village)
        {
            const double Lit = Ease(T, Home.Lit, Home.Lit + .12);
            if (Lit <= 0.)
                continue;
            const V P = Window(Home);
            Rubble.Block(P + East * 1.5, V(2.4, 25., 23.) * Home.Size, Glow);
            Lamps.Glow(P + East * 8., Right * 110., High * 110., Finish(0xff9a42, 1., 0., .5));
        }
        const V Near = Foot4() + V(-268., 137., 143.);
        if (T > 7.5)
        {
            Rubble.Block(Near, V(2., 26., 24.), Glow);
            for (const V &Bar : {V(3., 2., 25.), V(3., 27., 2.)})
                Rubble.Block(Near - East * 1.6, Bar, Bark);
            Lamps.Glow(Near - East * 12., Right * 120., High * 120., Finish(0xff9a42, 1., 0., .34));
        }
        // The line in the snow. It runs from one side to the other.
        const double Ran = Ease(T, Crack, Crack + .75);
        if (Ran > 0. && T < 7.4)
        {
            const auto Edge = [](int I) {
                const double Y = -1900. + 63. * I;
                return OnHill(Top + 170. * sin(Y * .0021) + 46. * sin(I * 1.9) + 30. * sin(I * 4.3), Y, 14.);
            };
            const double Gape = 16. + 60. * Ease(T, Loose, 5.6);
            for (int I = 0; I < 60. * Ran; ++I)
                Rubble.Ribbon(Edge(I), Edge(I + 1), V(Gape, 0., .5 * Gape), V(Gape, 0., .5 * Gape), 0., 0., Finish(0x070b16, .95, 0., 0.));
        }
        FRandomStream Pick(88);
        // A little snow slides off before anything else moves.
        for (int I = 0; I < 26; ++I)
        {
            const double Start = 2.65 + .6 * Pick.FRand(), Age = T - Start, Y = Pick.FRandRange(-360., 260.);
            if (Age > 0. && Age < 2.6)
                Cloud(OnHill(Top + 90. + 230. * Age * Age, Y, 30.), 60. + 70. * Age, .3 * Swell(Age, 0., .3, 1., 2.6), I * .7);
        }
        // The front: powder that boils and blocks that roll, thrown ahead by what is behind them.
        const double Run = T < Blow ? 1. : 1. - Ease(T, Blow + .3, Stop - .2), Began = Loose + .35;
        for (int I = 0; I < 190; ++I)
        {
            const double Y = 3000. * (2. * Pick.FRand() - 1.), Phase = Pick.FRand(), Long = Pick.FRandRange(1.5, 2.6), Loft = Pick.FRand(), Seed = Pick.FRand() * 9.;
            const double Turn = (T - Began) / Long + Phase, Born = T - FMath::Frac(Turn) * Long, Age = T - Born;
            if (Born < Began || Born > Stop - .4)
                continue;
            // Clear in front of the hero while the wave holds its breath.
            const double Shy = T > 12. && FMath::Abs(Y) < 420. ? .15 : 1.;
            const double Root = Front(Born), Bold = Ease(Born, Began, 7.5) * (Born < Blow ? 1. : .5);
            const double X = FMath::Min(Root + (220. + 620. * Loft) * Age * Bold, Front(T) + 520. - 380. * (1. - Shy));
            Cloud(OnHill(X, Y * (1. + .06 * Age), (60. + 420. * Loft * Age) * (.35 + .65 * Bold)), (130. + 190. * Age) * (.55 + .6 * Bold), .42 * Shy * Swell(Age, 0., .25, .5 * Long, Long), Seed);
        }
        for (int I = 0; I < 160; ++I)
        {
            const double Y = 2500. * (2. * Pick.FRand() - 1.), Size = 13. + 46. * FMath::Pow(Pick.FRand(), 3.), Ahead = Pick.FRand(), Spin = Pick.FRandRange(3., 9.), Hop = Pick.FRand();
            if (T < Began || (T > Blow && FMath::Abs(Y) < 200.))
                continue;
            const double Go = Ease(T, Began, 7.), X = At + (40. + 520. * Ahead * Ahead) * Go * (.4 + .6 * Run);
            const double Bounce = Run * Go * 90. * Hop * FMath::Abs(sin((T * (2. + Hop) + Hop) * 3.));
            const FRotator Roll(-57.3 * Spin * (T < Stop ? T : Stop), 60. * Hop, 25. * Ahead);
            Rubble.Block(OnHill(X, Y, .4 * Size + Bounce), V(1., .85, .75) * Size, I % 5 ? White.Shade(.86 + .2 * Hop) : Ice, Roll);
        }
        // Where the boots plough: a ridge on both sides, and a dark bed between.
        if (T > Blow)
        {
            for (const double S : {-1., 1.})
            {
                const double Line = S < 0. ? -Build->LeadAnkle.X : -Build->RearAnkle.X, Ahead = S < 0. ? 46. : 2.;
                const int Rows = FMath::CeilToInt(Pushed(T) / 24.);
                for (int I = 0; I < Rows; ++I)
                {
                    const double X = Stand(Blow) + Ahead + 24. * I, Z = 3. * sin(I * 2.1 + S), Next = FMath::Min(X + 25., Stand(T) + Ahead);
                    Rubble.Ribbon(OnHill(X, Line, 1.6), OnHill(Next, Line, 1.6), Across * 10., Across * 10., 0., 0., Finish(0x3a4d70, .93, 0., .08));
                    for (const double E : {-1., 1.})
                        Rubble.Oval(OnHill(X + 12., Line + E * 17., Z), V(17., 9., 11. + 3. * sin(I * 1.7 + E)), White.Shade(.97 + .06 * sin(I * 3.)), 7);
                }
                for (int I = 0; I < 5; ++I)
                    Rubble.Oval(OnHill(Stand(T) + Ahead + 21. + 3. * I, Line + 9. * (I - 2), 4. + 3. * (I % 2)), V(10., 10., 9.) * (.7 + .5 * Ease(Pushed(T), 0., 600.)), White, 7);
            }
        }
        // Thrown up by the landing, the blow, the wing that gives and the stop.
        struct Burst { double At, X, Y, Power; int Count; };
        const Burst Bursts[] = {{Land, Held - Given, 0., .8, 60}, {Blow, Held - Given - 20., 0., 1.7, 150}, {Gives + .1, Stand(Gives) - 20., -95., 1.4, 120}, {Stop, Sill - 30., 0., .7, 40}};
        for (const auto &B : Bursts)
            for (int I = 0; I < B.Count; ++I)
            {
                const double A = Pick.FRandRange(-1.6, 1.6), Wild = Pick.FRand(), Age = T - B.At - .12 * Pick.FRand(), Size = 1.5 + 5. * FMath::Pow(Pick.FRand(), 3.);
                const double Aside = Pick.FRandRange(-60., 60.);
                if (Age <= 0. || Age > 1.5)
                    continue;
                const V From = OnHill(B.X, B.Y + Aside, 30. + 190. * Wild * (B.Power > 1. ? 1. : .1)), Way = V(cos(A), sin(A), .5 + Wild);
                const V P = From + Way * (B.Power * (120. + 260. * Wild) * Age) - Up * (490. * Age * Age);
                if (P.Z > Hill(P.X, P.Y))
                    Rubble.Oval(P, V(Size), White, 5);
                if (I % 9 == 0)
                    Cloud(From + Way * (150. * Age * B.Power), 45. + 95. * Age, .34 * Swell(Age, 0., .1, .3, 1.5), I * .31);
            }
        // Grains still run down the face after it has stopped, slower and slower.
        for (int I = 0; I < 90; ++I)
        {
            const double Start = Stop + 5. * FMath::Square(Pick.FRand()), Age = T - Start, Y = Pick.FRandRange(-900., 700.);
            if (Age <= 0. || Age > 1.6)
                continue;
            const V P = V(Held - 36., 0., Hill(Held, 0.)) + Curl(.56 - .02 * Pick.FRand(), Y) - Up * (490. * Age * Age) + V(30., 0., 0.);
            if (P.Z > Hill(P.X, P.Y))
                Rubble.Oval(P, V(3., 3., 5.), White, 5);
        }
        // Frost on the feathers, once the snow has been on them.
        const double Rime = Ease(T, Blow, Stop);
        if (Rime > 0.)
        {
            Flight::Stroke L, R;
            Spread(T, L, R);
            for (const auto &W : Wings.Rows)
            {
                const FTransform Turn = Flight::Hinge(H, *Build, W, W.Side < 0 ? L : R);
                for (const auto &Fan : W.Fans)
                {
                    const auto Skin = Fan.Plumes.VerticesSince(0);
                    for (int I = 0; I < 34 * Rime; ++I)
                    {
                        const double S = 2.5 + 3.5 * FMath::Frac(I * .618);
                        Rubble.Oval(Turn.TransformPosition(Skin[int((int64(I) * 7919 + 131 * W.Bank) % Skin.Num())]), V(S * 1.5, S * 1.5, S), White, 5);
                    }
                }
            }
        }
        // Breath in the cold.
        const V Mouth = H.Feet + H.Facing().RotateVector(V(0., 30. + H.Sway.X + .9 * H.Lean, Build->Visor.Z - 12. + H.Sway.Z - .3 * FMath::Max(0., H.Lean)));
        for (const double Sigh : {12.35, 19., 20.2, 21.7, 22.7, 23.8, 24.9, 26.1, 27.2})
            for (int I = 0; I < 3; ++I)
            {
                const double Age = T - Sigh - .09 * I;
                if (Age > 0. && Age < 1.1)
                    Cloud(Mouth + Round(FMath::DegreesToRadians(H.Heading)) * (62. * Age) + Up * (19. * Age), 7. + 25. * Age, .2 * Swell(Age, 0., .1, .3, 1.1), I + Sigh);
            }
        // Smoke stands over the roofs until the hero pulls it along.
        for (const auto &Home : Village)
            for (int I = 0; I < 5; ++I)
            {
                const double Age = FMath::Frac(T * .2 + .2 * I + Home.Y * .01) * 5.;
                const V P = OnHill(Home.X + 34. * Home.Size, Home.Y, 330. * Home.Size + 62. * Age);
                const double Drag = Swell(T, Roofs, 10.9, 11.4, 13.) * exp(-FMath::Square(Home.Y / 700.));
                Cloud(P - East * (420. * Drag * Age * .3) + Across * (11. * Age), 24. + 17. * Age, .13 * Swell(Age, 0., .6, 2.5, 5.) * Ease(T, Home.Lit - 3., Home.Lit), I + Home.X);
            }
        Rubble.Apply(Debris, Debris->GetMaterial(0));
        Mist.Apply(Dust, Dust->GetMaterial(0));
        Lamps.Apply(Shine, Shine->GetMaterial(0));
    }
};

static const Billing AscensionIVBilling(TEXT("AscensionIV"), TEXT("The falling mountain"), TEXT("Not one step more."),
    []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<AscensionIV, ESPMode::ThreadSafe>(); });
} // namespace Cinema::Avalanche

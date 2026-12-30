#include "AscensionSet.h"
#include "Async/ParallelFor.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "QuestTerrainArt.h"
#include "Scenery.h"
#include "Score.h"

// The tenth Ascension. The hero hauls the sun up over the edge of the world with the
// rope of the seventh. The wings go in the attempt, and the last steps are on the air.
//
// The summit stands in the middle of the set at full size. The hero pulls to the west
// (-X), and the sun comes up in the east (+X) behind a sea of cloud. In the west lies
// the country of all ten flights as a model, a good fifth of its size. The painted sun,
// the light that it throws and the edge of the morning all follow from the hero's climb.
namespace Cinema::Daybreak
{
using namespace Ascent;
using Meadow::Terra::Blend;

constexpr double Haul = 3.6, Slip = 6.15, Second = 7.6, Last = 12., Alone = 14.4, Over2 = 14.9, Again = 15.9, West = 20., Free = 21.;
constexpr double Shoulder = 24., Loose = 25., Down = 26.2, Water = 27.05, Back = 28.4, Rest = 32.;
constexpr double Beats[] = {8.35, 9.65, 11.05, Last}; // Each one takes a bank of feathers.
constexpr double Top = 2600., Brink = -142., East2 = 720.; // The summit, and where it ends on both sides.
constexpr double Model = .22, Wall = 500.;            // The country, and the ridge that keeps the morning from it.
constexpr double Disc = 3300., Far = 29000.;
const V Country(-6200., 0., 0.);
const Finish White(0xc4dcf4, .88, .01, .035), Shaded(0x6f8bb6, .9, 0., .02), Slate(0x394464, .83, .08, .02);
const Finish Star(0xfff1c9, 1., 0., 4.2);

double Rough(double X, double Y, double Size, int Seed, int Octaves = 4) { return Highland::Broken(float(X / Size), float(Y / Size), Seed, Octaves) - .5; }

// ------------------------------------------------------------------ the ground

double Crest(double Y) { return (1830. + 520. * Rough(Y, 0., 1500., 5)) * (1. - Ease(FMath::Abs(Y), 6500., 9000.)); }
double Summit(double X, double Y)
{
    const double Dx = FMath::Max3(Brink - X, X - East2, 0.), Dy = FMath::Max(FMath::Abs(Y) - 165. - 38. * sin(X * .011) - 21. * sin(X * .037), 0.);
    const double D = FMath::Sqrt(Dx * Dx + Dy * Dy), Wild = Ease(D, 25., 600.);
    double Z = Top + 2. - 2750. * (1. - FMath::Exp(-D / 1350.)) - 62. * Ease(D, 0., 34.);
    Z += Wild * (520. * Rough(X, Y, 640., 53) + 150. * Rough(X, Y, 150., 11)) + (1. - Wild) * 5. * Rough(X, Y, 37., 7, 3);
    // The ridge runs on to the north and the south.
    const double Aside = X - Wall - 260. * sin(Y * .0009), Ridge = Crest(Y) * FMath::Exp(-FMath::Abs(Aside) / 1000.) - 90. + 240. * Rough(X, Y, 420., 31);
    return FMath::Max(Z, Ridge);
}
double Plain(double X, double Y)
{
    const double Q = FVector::Dist2D(V(X, Y, 0.), Country);
    // The shore is ragged, and the slope of the fourth flight grows out of the hills.
    const double Shore = 1560. + 520. * Highland::Broken(float(X / 560.), float(Y / 560.), 41, 4), Beside = FMath::Abs(Y) - 1430.;
    const double Slide = Country.X - X > 1000. ? Model * Avalanche::Hill((X - Country.X) / Model, Y / Model) * (1. - Ease(Beside, 0., 2600.)) * (1. - Ease(Country.X - X, 3300., 5200.)) - (Beside < 0. && Country.X - X < 3480. ? 70. : 0.) : -100.;
    return FMath::Max(Slide, 0.) - 17. + Ease(Q, Shore, 2900.) * (1. - .8 * Ease(Slide, 0., 200.)) * (45. + 330. * Highland::Broken(float(X / 1500.), float(Y / 1500.), 23, 5)) + Ease(-X, 9000., 13500.) * 1500. * Highland::Broken(float(X / 2600.), float(Y / 2600.), 66, 5);
}
double Cloud2(double X, double Y)
{
    const double R = FMath::Sqrt(X * X + Y * Y);
    const auto Billow = [&](double Size, int Seed) { return .5 - FMath::Abs(Rough(X, Y, Size, Seed, 3)) * 2.4; };
    return FMath::Lerp(1180., 2070., Ease(R, 1100., 3300.)) + (.35 + .65 * Ease(R, 1500., 6000.)) * (300. * Rough(X, Y, 3400., 8) + 150. * Billow(900., 21) + 60. * Billow(300., 37));
}
template <typename Height> V Slope(const Height &At, double X, double Y, double E)
{
    return V(At(X - E, Y) - At(X + E, Y), At(X, Y - E) - At(X, Y + E), 2. * E).GetSafeNormal();
}

// --------------------------------------------------------------- how far they are

double Pace() { return Actor::StepLength / 160.; }
// On the snow: four steps, each heavier than the one before.
double Hauled(double T) { return Along(T, {{7.85, 0.}, {Beats[0], 80.}, {8.95, 95.}, {Beats[1], 160.}, {10.3, 173.}, {Beats[2], 240.}, {11.56, 253.}, {11.88, 320.}}); }
// On the air: one step, a long rest, and then on and on.
double Climbed(double T)
{
    return Along(T, {{14.5, 0.}, {Over2, 80.}, {Again, 83.}, {16.4, 160.}, {16.75, 171.}, {17.1, 240.}, {17.4, 253.}, {17.75, 320.}, {18., 336.}, {18.33, 400.}, {18.9, 480.}, {19.4, 560.}, {19.85, 640.}, {20.35, 720.}, {20.85, 800.}});
}
constexpr double Whole = 800.;
double Height(double Went) { return Top + .34 * FMath::Max(0., Went - 80.); }
V Place(double T)
{
    const double P = Pace(), End = -90.;
    if (T < Last)
        return V(End + 320. * P - 80. * (1. - Ease(T, Slip + .04, 6.75)) - P * Hauled(T), 0., Top);
    const double Went = Climbed(T);
    return V(End - P * Went, 0., Height(Went));
}
const V &Stood()
{
    static V At;
    At = Place(Back);
    return At;
}

// What the sun has gained. It goes only as the hips of the hero go.
double Gained(double T)
{
    const double Sag = .35 * Swell(T, 15.05, 15.35, 15.6, Again + .1) / 8.;
    return (Height(Climbed(FMath::Min(T, West))) - Top) / (Height(Climbed(West)) - Top) - Sag;
}
// The middle of the disc, in degrees over the summit.
double SunHigh(double T)
{
    if (T >= Back)
        return 9.5;
    if (T >= West)
        return Along(T, {{West, 7.}, {21.2, 10.5}, {22.6, 18.}, {23.6, 23.}, {Shoulder + .5, 24.}, {Back, 24.}});
    return -6.8 + 8. * Gained(T) - 2.6 * (1. - Ease(T, Over2 - .07, Over2 + .05));
}
double SunAside(double T) { return T >= Back ? -23. : 0.; }
V SunPlace(double T)
{
    const double E = FMath::DegreesToRadians(SunHigh(T)), A = FMath::DegreesToRadians(SunAside(T));
    return (Round(A) * cos(E) + Up * sin(E)) * Far + Up * (Top + 100.);
}
// How much of the morning has come to a place in the country.
double Morning(double T, V P)
{
    if (T < West)
        return 0.;
    return Ease(tan(FMath::DegreesToRadians(SunHigh(FMath::Min(T, Down)))) * (Wall - P.X) - (1900. - P.Z), -160., 160.);
}

struct AscensionX final : Climb
{
    NightLake Night;
    Flight Wings;
    Mesh Black{false}, Blue{false}, Rock{false}, Ground{false}, Clouds{false}, King{false}, Line{false}, LineGlow{false}, Slopes{false}, Woods{false}, Surf{false}, Wreck{false}, Orb{false}, Aura{false}, Quill{false};
    TArray<UProceduralMeshComponent *> Always, Dark2, Day;
    UProceduralMeshComponent *Sun = nullptr, *Halo = nullptr, *Feather1 = nullptr;
    UProceduralMeshComponent *Heaven = nullptr, *Milk = nullptr, *Things = nullptr, *Mist2 = nullptr, *Shine = nullptr, *Threads = nullptr;
    UPointLightComponent *Pinions[2] = {}, *Rope[2] = {}, *Deep[4] = {}, *Ember = nullptr;
    TArray<double> Steps;
    struct Torn
    {
        double Start;
        V Root, End, Wide, Speed, Axis;
        double Spin, Seed;
    };
    TArray<Torn> Lost;

    AscensionX() : Climb(10, {{TEXT("Haul"), Haul}, {TEXT("Slip"), Slip}, {TEXT("Second"), Second}, {TEXT("Last"), Last}, {TEXT("Alone"), Alone}, {TEXT("Over"), Over2}, {TEXT("Again"), Again},
                              {TEXT("West"), West}, {TEXT("Free"), Free}, {TEXT("Shoulder"), Shoulder}, {TEXT("Loose"), Loose}, {TEXT("Down"), Down}, {TEXT("Water"), Water}, {TEXT("Back"), Back}, {TEXT("Rest"), Rest}},
                         {{.8, 3.6, TEXT("You have walked this road before.")}, {15.6, 19.2, TEXT("This time, you bring the morning.")}}, Rest, 28.9)
    {
    }

    // ---------------------------------------------------------------- the sound

    void Soundtrack()
    {
        Score S(Lines.Now(Rest) + 1.2);
        S.Follow([this](double T) { return Lines.Now(T); }, [this](double T) { return Lines.Story(T); });
        S.Wind(0., Loose + .8, 90., 640., [](double T) { return .055 * Ease(T, 0., 1.) * (1. - .5 * Ease(T, 16., 19.)) * (1. - Ease(T, 24.6, 25.8)) + .03 * Swell(T, Last, 12.4, 13.9, 14.6); }, .1, .5, 4);
        S.Wind(0., 14.6, 700., 3600., [](double T) { return .02 * (1. + sin(T * 1.7)) * Ease(T, 0., 1.) * (1. - Ease(T, 13.8, 14.6)); }, -.35, .6, 5);
        S.Horn(54., {.5, 2., .11, -.2, .3, .6});
        S.Horn(50., {1.9, 2.8, .1, -.2, .25, .5});
        S.Horn(49., {2.7, 5.2, .1, -.2, .3, 1.2});
        // The rope takes the load, and hums.
        for (const double At : {4.25, 4.7, 5.05, 5.5, 7.95, 9.1, 10.5, 11.5, 14.62})
            S.Growl(At, At + .3, 118., 176., .1, int(At * 17.));
        S.Strings(35., {4.3, Slip, .1, .2, .8, .05});
        S.Strings(42., {4.8, Slip, .08, -.2, .8, .05});
        S.Drum(4.35, .3, 60.);
        S.Wind(Slip, 7.1, 260., 2400., [](double T) { return .2 * Swell(T, Slip, Slip + .08, 6.6, 7.1); }, .1, .4, 12);
        S.Step(Slip + .3, .32, .1, false, 8);
        S.Drum(Slip + .3, .4, 52.);
        const auto Sigh = [&](double At, double Loud, double Long) {
            S.Wind(At, At + Long, 260., 1800., [=](double T) { return Loud * Swell(T, At, At + .3 * Long, At + .45 * Long, At + Long); }, 0., .4, int(At * 11.));
        };
        for (const double At : {5.1, 6.5, 7.25, 12.65, 13.25, 13.8, 28.6, 29.2, 29.9})
            Sigh(At, .075, .55);
        // Three drums and a fourth. Each time a bank of feathers rips like cloth.
        for (int I = 0; I < 4; ++I)
        {
            const double At = Beats[I];
            S.Drum(At, .62 + .1 * I, 50. - 3. * I);
            S.Step(At, .2, .1, false, 30 + I);
            S.Crackle(At + .02, At + .3, .35 + .07 * I, 60 + I);
            S.Wind(At, At + .9, 700., 5200., [=](double T) { return (.13 + .03 * I) * Swell(T, At, At + .05, At + .2, At + .9); }, .3 - .2 * I, .5, 70 + I);
            S.Wind(At - .6, At, 90., 520., [=](double T) { return .15 * Ease(T, At - .6, At - .05); }, 0., .3, 80 + I);
            for (int K = 0; K < 3; ++K)
                S.Strings(35. + 7. * K + 2. * I, {At - .45, FMath::Min(At + .85, Last + .02), .075 + .012 * I, .3 * (K - 1), .4, .04});
        }
        S.Hush(Last + .12, 14.35, .12);
        S.Crackle(12.4, 12.7, .16, 91);
        // Every step on the air rings, and every step brings another voice.
        constexpr double Rings[] = {62., 66., 69., 74., 76., 78., 81., 86., 90., 93., 86., 90., 93.};
        constexpr double Voices[] = {38., 45., 50., 54., 57., 62., 66., 69.};
        int Count = 0;
        for (const double At : Steps)
            if (At > Over2 - .2 && At < Shoulder)
            {
                S.Bell(Rings[Count % 13], At, .15, .3 * cos(Count * 2.), 2.4);
                S.Harp(Rings[Count % 13] - 12., At, .1, -.3 * cos(Count * 2.));
                if (Count < 8)
                {
                    S.Strings(Voices[Count], {At, 24.7, .06 + .006 * Count, .4 * cos(Count * 2.3), Count ? .5 : .05, 1.6});
                    if (Count > 2)
                        S.Choir(Voices[Count], {At + .1, 24.4, .045, -.4 * cos(Count * 2.3), .9, 1.8});
                }
                ++Count;
            }
        S.Drum(Over2, .7, 40.);
        S.Growl(Over2, 19.5, 32., 44., .1, 101);
        // The melody of the first flight, whole at last.
        constexpr double Tune[][3] = {{20.05, 20.6, 66.}, {20.55, 20.95, 62.}, {Free, 21.9, 69.}, {21.85, 22.3, 66.}, {22.25, 22.75, 71.}, {22.7, 24.6, 74.}};
        for (const auto &N : Tune)
        {
            S.Horn(N[2] - 12., {N[0], N[1], .15, -.2, .12, .5});
            S.Strings(N[2], {N[0], N[1], .1, .25, .12, .5});
        }
        S.Drum(West, .6, 42.);
        for (int I = 0; I < 14; ++I)
            S.Harp(62. + (I % 7) * 3. + 5. * (I / 7), Free + .045 * I, .1, -.6 + .09 * I);
        // Down with the feather. One layer after the other stays behind.
        S.Wind(Loose, Water, 300., 2600., [](double T) { return .1 * Swell(T, Loose, 25.9, 26.6, Water); }, 0., .5, 111);
        S.Harp(59., Water, .24, 0.);
        S.Bell(83., Water, .06, 0., 2.2);
        S.Step(27.5, .13, -.7, false, 113);
        S.Step(28.05, .15, -.6, false, 114);
        for (int I = 0; I < 6; ++I)
        {
            constexpr double Chord[] = {38., 45., 54., 57., 62., 66.};
            S.Strings(Chord[I], {Back + .05 * I, Rest + .6, .085, .5 * cos(I * 1.9), .5, 1.3});
            S.Choir(Chord[I] + 12., {Back + .3, Rest + .5, .035, -.5 * cos(I * 1.9), 1.2, 1.3});
        }
        S.Horn(50., {29.1, 30.2, .1, -.2, .4, .5});
        S.Horn(54., {30.1, 30.8, .1, -.2, .3, .4});
        S.Horn(57., {30.7, Rest + .4, .12, -.2, .3, 1.2});
        for (const double At : Steps)
            if (At > Back && At < Rest + .5)
                S.Bell(86., At, .1, 0., 2.);
        S.Finish(Sound);
    }

    // ---------------------------------------------------------------- the place

    static void Vault(Mesh &M, const Highland::Hour &Light, double Yaw)
    {
        Firmament(M, Light, Yaw, 1., .1f, 520, 110);
        for (const int I : {0, 1})
        {
            Highland::Range Ridge;
            Ridge.From = 42.f;
            Ridge.To = 318.f;
            Ridge.Ground = -300.f;
            Ridge.Rise = I ? 700.f : 1300.f;
            Ridge.Jag = I ? 2900.f : 6300.f;
            Ridge.Peak = I ? 3100.f : 6700.f;
            Ridge.Foot = I ? 13800.f : 19500.f;
            Ridge.Crest = I ? 18600.f : 27200.f;
            Ridge.Seed = I ? 19 : 42;
            Ridge.Snow = I ? .5f : .3f;
            Ridge.Wood = I ? .33f : .14f;
            Ridge.Columns = 820;
            Ridge.Rows = 56;
            Mountains(M, Ridge, Light, .8);
        }
    }
    void Heavens(bool Bright)
    {
        Highland::Hour H;
        if (Bright)
        {
            H.Sun = {38500.f, 0.f, 9000.f};
            H.Glare = {2.1f, 1.55f, 1.02f};
            H.Shade = {.24f, .33f, .58f};
            H.High = Daylight(0x3a78c8, .8f);
            H.Middle = Daylight(0x8fb9e2, .85f);
            H.Low = Daylight(0xf0c9b0, .95f);
            H.Near = Daylight(0xffcf94, 1.1f);
            H.Core = Daylight(0xffe6b4, 1.5f);
            H.CloudLit = Daylight(0xffe9d2, 1.1f);
            H.CloudDark = Daylight(0x8796bd, .7f);
            H.Veil = Daylight(0x9db4d6, .7f);
            H.Clouds = .42f;
            H.Haze = .62f;
        }
        else
        {
            // No moon, no stars and no color. They are all with the hero.
            H.Sun = {38500.f, 0.f, 500.f};
            H.Glare = {.012f, .014f, .02f};
            H.Shade = {.03f, .037f, .075f};
            H.High = Daylight(0x05070f, .4f);
            H.Middle = Daylight(0x0b1122, .4f);
            H.Low = Daylight(0x1b2742, .4f);
            H.Near = Daylight(0x1e2946, .4f);
            H.Core = Daylight(0x232f4e, .4f);
            H.CloudLit = Daylight(0x121a30, .4f);
            H.CloudDark = Daylight(0x05070e, .4f);
            H.Veil = Daylight(0x121a30, .4f);
            H.Clouds = .3f;
            H.Haze = .5f;
        }
        Vault(Bright ? Blue : Black, H, Bright ? 180. : 0.);
    }
    void Mountain()
    {
        constexpr int Sides = 288, Rows = 122;
        Rock.Patch(Sides + 1, Rows, [](int I, int J) -> Mesh::PatchSample {
            const V P = V(120., 0., 0.) + Round(-Tau * (I % Sides) / Sides) * (9200. * FMath::Pow(J / (Rows - 1.), 2.1));
            const V N = Slope(Summit, P.X, P.Y, 6. + .012 * P.Size2D());
            const double Z = Summit(P.X, P.Y), Drift = Rough(P.X, P.Y * 2.2, 260., 71) + .5, Steep = 1. - N.Z;
            Finish Dye = Blend(White, Shaded, FMath::Clamp(.7 * (Drift - .35) + .4 * Steep, 0., 1.));
            Dye = Blend(Dye, Slate, Ease(Steep + .3 * (Drift - .5), .33, .47));
            return {V(P.X, P.Y, Z), N, Dye};
        });
    }
    void Land()
    {
        constexpr int Sides = 200, Rows = 74;
        Ground.Patch(Sides + 1, Rows, [](int I, int J) -> Mesh::PatchSample {
            // Most of it lies in the west, where the picture looks down on it.
            const double R = 28400. * FMath::Pow(J / (Rows - 1.), 1.5);
            const V P = Round(-Tau * (I % Sides) / Sides) * R + V(-6200. * (1. - R / 28400.), 0., 0.);
            const V N = Slope(Plain, P.X, P.Y, 60.);
            // Nothing stands any more where the snow came down.
            const double Trees = Rough(P.X, P.Y, 420., 12) + .5 + .7 * Ease(Country.X - P.X, 900., 1300.) * (1. - Ease(Country.X - P.X, 3600., 5000.)) * (1. - Ease(FMath::Abs(P.Y), 1700., 2900.));
            return {V(P.X, P.Y, Plain(P.X, P.Y)), N, Blend(Finish(0x223c3a, .95, 0., .02), Blend(White, Shaded, Trees), Ease(Trees + .5 * Rough(P.X, P.Y, 90., 3), .42, .6))};
        });
    }
    void Sea()
    {
        constexpr int Sides = 260, Rows = 130;
        Clouds.Patch(Sides + 1, Rows, [](int I, int J) -> Mesh::PatchSample {
            const double S = 1. - 2. * I / Sides, A = FMath::DegreesToRadians(108. * (.45 * S + .55 * S * S * S)), R = 1100. + 27400. * FMath::Pow(J / (Rows - 1.), 1.7);
            const V P = Round(A) * R;
            const V N = Slope(Cloud2, P.X, P.Y, 20. + .008 * R);
            return {V(P.X, P.Y, Cloud2(P.X, P.Y)), N, Blend(Finish(0x5b6788, 1., 0., .035), Finish(0xc3cfe6, 1., 0., .05), Ease(N.Z, .75, 1.))};
        });
    }
    void Daystar()
    {
        Orb.Patch(97, 25, [](int I, int J) -> Mesh::PatchSample {
            const double R = J / 24., A = Tau * I / 96.;
            return {V(0., R * cos(A), R * sin(A)) * Disc, -East, Blend(Finish(0xffe2a0, 1., 0., 4.6), Finish(0xff8c38, 1., 0., 3.2), FMath::Pow(R, 3.))};
        });
        for (const auto &[Size, Power] : {TPair<double, double>{1.35, .75}, {2.1, .34}, {4.2, .15}})
            Aura.Glow(V(-60. * Size, 0., 0.), Across * (Size * Disc), Up * (Size * Disc), Finish(Size < 2. ? 0xffb45c : 0xff7a3a, 1., 0., Power));
        FirstQuill(Quill, 1, 1., V::ZeroVector, FQuat::Identity);
    }

    // Bake where every feather is as its bank tears off, so that a held picture never changes.
    void Tear()
    {
        FRandomStream Pick(1010);
        for (int K = 0; K < 4; ++K)
        {
            const double At2 = Beats[K];
            const Actor H = At(At2);
            const FQuat Body = H.Facing() * FRotator(0., 90., 0.).Quaternion();
            Flight::Stroke L, R;
            Spread(At2, L, R);
            for (const auto &W : Wings.Rows)
                if (W.Bank == 3 - K)
                    for (int I = 0; I < Wing::Quills(W.Bank); ++I)
                    {
                        const FTransform Turn = Flight::Hinge(H, *Build, W, W.Side < 0 ? L : R);
                        V A, B;
                        Wing::Quill(W.Side, W.Bank, I, A, B);
                        const V Root = Turn.TransformPosition(A), End = Turn.TransformPosition(B), Way = (End - Root).GetSafeNormal();
                        const double Half = W.Bank == 0 ? 21. : W.Bank == 1 ? 15. : W.Bank == 2 ? 11. : 8.;
                        Lost.Add({At2, Root, End, (Turn.TransformVectorNoScale(East) ^ Way).GetSafeNormal() * Half,
                                  Body.RotateVector(V(-Pick.FRandRange(130., 640.), W.Side * Pick.FRandRange(-60., 190.), Pick.FRandRange(10., 330.))),
                                  Pick.VRand(), Pick.FRandRange(-260., 260.), Pick.FRand()});
                    }
        }
    }

    void Draft() override
    {
        Steps = Footfalls();
        ParallelFor(20, [&](int I) {
            if (I == 0) Soundtrack();
            else if (I == 1) Night.Horizon();
            else if (I == 2) Night.Water();
            else if (I < 5) Heavens(I == 4);
            else if (I == 5)
            {
                Giant(King, true);
                Seam(Line, LineGlow, false);
            }
            else if (I == 6)
            {
                Avalanche::Mountainside(Slopes, Woods);
                Avalanche::Cabins(Slopes);
            }
            else if (I == 7) Avalanche::Breaker(Surf, Wreck);
            else if (I == 8) Mountain();
            else if (I == 9) Land();
            else if (I == 10) Sea();
            else if (I == 11) Daystar();
            else Wings.Make(I - 12, 10);
        }, EParallelForFlags::Unbalanced);
        Lost.Reset();
        Tear();
    }

    void Raise(Set &Stage) override
    {
        using Paint = Set::EPaint;
        const auto Here = FTransform::Identity;
        const FTransform Small(FQuat::Identity, Country, V(Model)), Hung(FQuat::Identity, Country + Avalanche::Halted() * Model, V(Model));
        Always.Reset();
        Dark2.Reset();
        Day.Reset();
        Night.PlaceLake(Stage);
        Wings.Raise(Stage);
        Dark2.Add(Stage.Put(Black, Paint::Solid, false, Here));
        Day.Add(Stage.Put(Blue, Paint::Solid, false, Here));
        for (auto *Part : {&Rock, &Ground, &Clouds})
            Always.Add(Stage.Put(*Part, Paint::Solid, true, Here));
        Always.Add(Stage.Put(Line, Paint::Solid, false, Here));
        Always.Add(Stage.Put(LineGlow, Paint::Glow, false, Here));
        for (auto *Part : {&King, &Slopes, &Woods, &Night.Shore})
            Always.Add(Stage.Put(*Part, Paint::Solid, true, Small));
        for (auto *Part : {&Surf, &Wreck})
            Always.Add(Stage.Put(*Part, Paint::Solid, true, Hung));
        Sun = Stage.Put(Orb, Paint::Solid, false, Here);
        Halo = Stage.Put(Aura, Paint::Glow, false, Here);
        Feather1 = Stage.Put(Quill, Paint::Solid, true, Here);
        Mesh Empty(false);
        Heaven = Stage.Put(Empty, Paint::Solid, false, Here);
        Milk = Stage.Put(Empty, Paint::Solid, false, Here);
        Things = Stage.Put(Empty, Paint::Solid, true, Here);
        Mist2 = Stage.Put(Empty, Paint::Smoke, false, Here);
        Shine = Stage.Put(Empty, Paint::Glow, false, Here);
        Threads = Stage.Put(Empty, Paint::Trail, false, Here);
        auto *Gleam = Stage.Skin(Threads);
        Gleam->SetScalarParameterValue(TEXT("Reach"), 1000.f);
        Gleam->SetScalarParameterValue(TEXT("Power"), .9f);
        for (auto *&Lamp : Pinions)
            Lamp = Stage.Lamp(V::ZeroVector, 900., FLinearColor(.74f, .86f, 1.f), false);
        Rope[0] = Stage.Lamp(V::ZeroVector, 520., FLinearColor(.34f, 1.f, .8f), true);
        Rope[1] = Stage.Lamp(V::ZeroVector, 620., FLinearColor(.34f, 1.f, .8f), false);
        for (int I = 0; I < 4; ++I)
            Deep[I] = Stage.Lamp(Country + Round(Pi * (.25 + .5 * I)) * 900. + Up * 130., 2700., FLinearColor(.57f, .81f, 1.f), false);
        Ember = Stage.Lamp(V::ZeroVector, 290., FLinearColor(1.f, .59f, .23f), false);
    }

    // -------------------------------------------------------------- the contact

    static FQuat Upright(const Actor &H) { return H.Facing() * FRotator(0., 90., 0.).Quaternion(); }
    // A place on the leaning trunk: ahead, to the right and up, as if the hero stood straight.
    V OnTrunk(const Actor &H, V P) const
    {
        const FQuat Body = Upright(H), Trunk = Body * FRotator(-H.Lean, H.Twist, H.Bank).Quaternion();
        const double Hips = Build->LeadKnee.Z * 1.69;
        return H.Feet + Body.RotateVector(H.Sway + Up * (Hips - 50. * H.Kneel)) + Trunk.RotateVector(P - Up * Hips);
    }
    double Shoulders() const { return Build->SwordArm.Z; }
    void Hands(double T, Actor &H) const
    {
        const double Arm = Build->Reach, High = Shoulders();
        const FQuat Body = Upright(H);
        const double Planted = Swell(T, Last - .05, Last + .17, 13.55, 14.), Off = Ease(T, Free - .05, Free + .4), Knee = Swell(T, Back - .01, Back, 29.5, 30.05);
        const double Heave = Swell(T, 4.3, 5., 6., 6.2) + Swell(T, 7.9, 8.3, 11.9, 12.) * (.6 + .4 * sin((T - 7.9) * 4.9));
        // Both fists before the chest. The rope comes over the right shoulder.
        const V Right2 = OnTrunk(H, V(31. - 5. * Heave, 8., High / Arm - 29. - 3. * Heave - 27. * Planted) * Arm), Left2 = OnTrunk(H, V(29. - 5. * Heave, 1., High / Arm - 12. - 2. * Heave) * Arm);
        const V Snow = V(H.Feet.X, 0., Top + 4.) + Body.RotateVector(V(44., -19., 0.) * Arm);
        const V Thigh = H.Feet + Body.RotateVector(V(27., -13., 63.) + V(1., 0., .6) * (1.6 * sin(T * 6.4)));
        const V Let = OnTrunk(H, V(27., 34., High / Arm - 24. + 21. * Swell(T, Free, 21.5, 21.8, 22.6)) * Arm);
        const V Hang = OnTrunk(H, V(12., -27., High / Arm - 57.) * Arm);
        const double Offer = Swell(T, 12.98, 13.2, 13.7, 14.) * 9.; // They look at what is left in the fist.
        H.Give = T < Free ? 1. : 1. - Ease(T, 22.2, 23.);
        H.Reach = FMath::Max(1. - Ease(T, Free, Free + .7), Knee);
        H.Hilt = FMath::Lerp(Right2 + Body.RotateVector(V(Offer, 0., .8 * Offer)), Let, Off);
        H.Palm = FMath::Lerp(FMath::Lerp(FMath::Lerp(Left2, Snow, Planted), Hang, Off), Thigh, Knee);
        H.Right.Fist = 1. - Off;
        H.Right.Open = Off * H.Give;
        H.Left.Fist = (1. - Planted) * (1. - Off);
        H.Left.Open = FMath::Max3(Planted, .7 * Knee, .5 * Off * H.Reach);
        H.Left.Spread = .6 * Planted;
        H.Wrist = FMath::Lerp(FMath::Lerp(FRotator(13., 24., -71.), FRotator(-7., 5., 84.), Planted), FRotator(-30., 12., 70.), Knee);
        H.Steel = Body * FRotator(-14., -34., 78.).Quaternion();
    }
    // Wide and shining at first. Every haul is one stroke, and each takes what it takes.
    void Spread(double T, Flight::Stroke &L, Flight::Stroke &R) const
    {
        double Up2 = 0., Strike = 0.;
        for (const double At2 : Beats)
        {
            Up2 += Swell(T, At2 - .85, At2 - .4, At2 - .33, At2 - .05);
            Strike += Swell(T, At2 - .3, At2 - .02, At2 + .06, At2 + .5);
        }
        const double Strain = Swell(T, 4.4, 5.2, 6.1, 6.3) * sin(T * 33.), Flinch = Swell(T, Slip, Slip + .15, 6.7, 7.4);
        const double Fold = Along(T, {{0., 13.}, {Haul, 15.}, {4.2, 33.}, {Slip, 27.}, {6.6, 47.}, {7.7, 24.}, {Last, 19.}, {Rest, 19.}});
        L = {Fold - 6. * Strike, 7. + 4. * sin(T * 1.3) + 30. * Up2 - 33. * Strike + 1.2 * Strain - 14. * Flinch, 4. * (Up2 - Strike)};
        R = L;
        R.Pitch += 7. * Flinch;
    }

    void Dress(double Now, Shot &Out) override
    {
        const double T = Now < 0. ? 0. : Lines.Story(Now);
        Actor &H = Out.Hero;
        H.Gear = &Worn;
        H.Gale = T < West ? 1.2 : .7;
        Out.Sky = T < Alone ? 0 : T < West ? 1 : T < Down ? 2 : T < Back ? 3 : 4;
        const bool Lake2 = T >= Down && T < Back;
        Night.ShowLake(Lake2);
        for (auto *Part : Always)
            Part->SetVisibility(!Lake2);
        for (auto *Part : Dark2)
            Part->SetVisibility(T < West);
        for (auto *Part : Day)
            Part->SetVisibility(T >= West && !Lake2);
        Hands(T, H);
        Flight::Stroke L, R;
        Spread(T, L, R);
        Wings.Carry(H, *Build, L, R);
        for (auto &W : Wings.Rows)
            for (auto &Fan : W.Fans)
                Fan.Part->SetVisibility(T < Beats[3 - W.Bank]);
        // Nothing of the sun shows before the first step.
        const bool Up2 = (T >= Alone && T < Down) || T >= Back;
        const V Place2 = SunPlace(T);
        const FRotator Faces((FVector(0., 0., Top + 100.) - Place2).GetSafeNormal().Rotation());
        for (auto *Part : {Sun, Halo})
        {
            Part->SetVisibility(Up2);
            Part->SetWorldLocationAndRotation(District + Place2, FRotator(0., FMath::UnwindDegrees(Faces.Yaw - 180.), 0.));
            Part->SetWorldScale3D(V(1., T >= Back ? .52 : 1., T >= Back ? .52 : 1.));
        }
        // The feathers give the light first, then the rope, and then neither is needed.
        const double Left = 1. - .16 * (T > Beats[0]) - .22 * (T > Beats[1]) - .27 * (T > Beats[2]) - .35 * (T > Beats[3]);
        for (const int I : {0, 1})
        {
            const auto &W = Wings.Rows[I];
            Pinions[I]->SetWorldLocation(District + Flight::Hinge(H, *Build, W, W.Side < 0 ? L : R).TransformPosition(V(60., W.Side * 190., 60.)));
            Pinions[I]->SetIntensity(T < Last + .3 ? 15000. * Left : 0.);
            Rope[I]->SetWorldLocation(District + (I ? OnTrunk(H, V(-70., 40., Shoulders() + 25.)) : H.Hilt + Upright(H).RotateVector(V(34., 8., 9.))));
            Rope[I]->SetIntensity(T < Free ? (I ? 2700. : 1700.) * (1. + .1 * sin(T * 8. + I)) : 0.);
        }
        for (int I = 0; I < 4; ++I)
            Deep[I]->SetIntensity(Lake2 ? 0. : 52000. * (1. - Ease(T, 21.6, 23.2)));
        Paint2(T, Out, L, R);
    }

    // -------------------------------------------------------- what moves by itself

    static V LastRoot(double T, V From)
    {
        // It rocks as it comes loose, and then it goes.
        const double Age = FMath::Max(0., T - Loose);
        return From + V(31. * sin(Age * 2.9) + 24. * Age, 15. * sin(Age * 4.3), -52. * Age - 540. * FMath::Max(0., Age - .22) * FMath::Max(0., Age - .22));
    }
    static V OnLake(double T)
    {
        const double U = FMath::Clamp((T - Down) / (Water - Down), 0., 1.), Left = 1. - U;
        return LakeFeather + V(46. * sin(5. * Left) * Left, -30. * Left * cos(4. * Left), 430. * Left * (.55 + .45 * Left));
    }

    void Paint2(double T, const Shot &Out, const Flight::Stroke &L, const Flight::Stroke &R)
    {
        const Actor &H = Out.Hero;
        const V Eye = Out.Camera.Eye, View = (Out.Camera.Target - Eye).GetSafeNormal(), Beside = (Up ^ View).GetSafeNormal(), Over = View ^ Beside;
        const FQuat Body = Upright(H);
        Mesh Solid(false), Mist(false), Glows(false), Lines2(false), Sky2(false), Pool(false);
        const auto Dot = [&](V P, double Size, uint32 Dye, double Bright) {
            if (Bright > .003 && ((P - Eye) | View) > 10.)
                Glows.Glow(P, Beside * Size, Over * Size, Finish(Dye, 1., 0., Bright));
        };
        const auto Puff = [&](V P, double Size, double Thick, double Seed, const FLinearColor &Dye) {
            const double Seen = Thick * Ease((P - Eye).Size(), 1.1 * Size, 2.6 * Size);
            if (Seen > .004)
                Mist.Puff(P, Beside * Size, Over * (Size * .8), Dye, float(Seen), float(Seed));
        };
        if (T >= Down && T < Back)
            Shore2(T, Solid, Dot);
        else
        {
            Feathers(T, H, L, R, Solid, Dot);
            if (T < Free + 2.6)
                Cable(T, H, Eye, Solid, Lines2, Dot);
            Snow(T, H, Body, Solid, Puff);
            Footlights(T, Solid, Glows);
            Lands(T, Solid, Pool, Puff, Dot);
            Dawn(T, Sky2, Glows);
        }
        // The last feather. It has been on the cloak all the time.
        const V Seat = OnTrunk(H, V(-19., -17., Shoulders() - 3.));
        const bool Hangs = T >= Last && T < Loose;
        Feather1->SetVisibility((T >= Last && T < Back));
        const FQuat Tucked = Body * FRotator(-151. + 4. * sin(T * 3.1), 20., 0.).Quaternion();
        V At2 = Seat;
        FQuat Turn = Tucked;
        if (T >= Down)
        {
            const double Left = 1. - FMath::Clamp((T - Down) / (Water - Down), 0., 1.);
            At2 = OnLake(T);
            Turn = FRotator(-77. + 60. * sin(5. * Left) * Left, 29. - 170. * Left, 9. + 40. * cos(7. * Left) * Left).Quaternion();
        }
        else if (!Hangs)
        {
            const double Age = T - Loose;
            At2 = LastRoot(T, Seat);
            Turn = FQuat::Slerp(Tucked, FRotator(-90. + 47. * sin(Age * 5.1), 31. + 190. * Age, 29. * sin(Age * 4.)).Quaternion(), Ease(Age, 0., .5));
        }
        Feather1->SetWorldLocationAndRotation(District + At2, Turn);
        const double Warm = Swell(T, Shoulder + .3, Loose, 40., 41.) * (T < Back ? 1. : 0.);
        const V Middle = At2 + Turn.GetUpVector() * 17.;
        Dot(Middle, 24., 0xffcb66, .3 * Warm);
        Dot(Middle, 60., 0xffac42, .1 * Warm);
        Ember->SetWorldLocation(District + Middle + Up * 9.);
        Ember->SetIntensity(170. * Warm);

        Sky2.Apply(Heaven, Heaven->GetMaterial(0));
        Pool.Apply(Milk, Milk->GetMaterial(0));
        Solid.Apply(Things, Things->GetMaterial(0));
        Mist.Apply(Mist2, Mist2->GetMaterial(0));
        Glows.Apply(Shine, Shine->GetMaterial(0));
        Lines2.Apply(Threads, Threads->GetMaterial(0));
    }

    // Every feather that is still on carries a star, and every one that goes takes it along.
    template <typename Light> void Feathers(double T, const Actor &H, const Flight::Stroke &L, const Flight::Stroke &R, Mesh &Solid, const Light &Dot)
    {
        if (T >= Last + 5.)
            return;
        const auto Twinkle = [&](V P, double Seed, double Size) {
            const double Beat = .65 + .35 * sin(T * (2. + 5. * Seed) + Seed * 40.);
            Solid.Oval(P, V((1.1 + 1.3 * Seed) * Size), Star, 5);
            Dot(P, (10. + 15. * Seed) * Size, Seed > .8 ? 0xffd9a0 : 0xbfe2ff, .62 * Beat);
        };
        for (const auto &W : Wings.Rows)
        {
            if (T >= Beats[3 - W.Bank])
                continue;
            const FTransform Turn = Flight::Hinge(H, *Build, W, W.Side < 0 ? L : R);
            for (int I = 0; I < Wing::Quills(W.Bank); ++I)
            {
                V A, B;
                Wing::Quill(W.Side, W.Bank, I, A, B);
                for (int K = 0; K < (W.Bank ? 1 : 3); ++K)
                {
                    const double Seed = FMath::Frac(I * .618 + W.Bank * .29 + K * .37 + (W.Side > 0 ? .11 : 0.));
                    Twinkle(Turn.TransformPosition(FMath::Lerp(A, B, .35 + .27 * K + .3 * Seed) + East * 5.), Seed, T < Haul ? 2.1 : 1.);
                }
            }
        }
        for (const auto &F : Lost)
        {
            const double Age = T - F.Start;
            if (Age <= 0. || Age > 3.4)
                continue;
            const V Gone = F.Speed * Age + V(430., 0., 170.) * (.5 * Age * Age) + V(0., 31. * sin(Age * 3. + 9. * F.Seed), 24. * sin(Age * 4.1 + 5. * F.Seed)) * FMath::Min(1., Age);
            const FQuat Turn(F.Axis, FMath::DegreesToRadians(F.Spin) * Age);
            const V Middle = (F.Root + F.End) * .5, Half = Turn.RotateVector(F.End - F.Root) * .5, Wide = Turn.RotateVector(F.Wide), Out2 = (Half ^ Wide).GetSafeNormal();
            const V P = Middle + Gone;
            Solid.Patch(5, 8, [&](int I, int J) -> Mesh::PatchSample {
                const double S = .5 * I - 1., U = J / 7., Width = FMath::Pow(FMath::Max(0., sin(Pi * U)), .59) * (1.28 - .57 * U);
                const V Q = P + Half * (2. * U - 1.) + Wide * (S * Width) - Half.GetSafeNormal() * (F.Wide.Size() * -.5 * FMath::Abs(S) * Width) + Out2 * (F.Wide.Size() * .3 * (sin(Pi * U) - .4 * S * S));
                return {Q, Out2, Blend(Blend(Finish(0x10213d, .65, .23, .13), Finish(0x217891, .58, .29, .26), Ease(U, .08, .6)), Finish(0xa0e7df, .48, .28, .5), Ease(U, .5, .95)).Shade(S < 0. ? .74 : 1.)};
            });
            Twinkle(P + Half * (.4 * F.Seed), F.Seed, 1.2 + .5 * Age);
        }
    }

    // From the loose end below the fists, over the right shoulder and away to the sun.
    template <typename Light> void Cable(double T, const Actor &H, V Eye, Mesh &Solid, Mesh &Lines2, const Light &Dot)
    {
        const double High = Shoulders(), Arm = Build->Reach;
        const FQuat Body = Upright(H);
        const V Above = OnTrunk(H, V(-7., 15. * Arm, High + 8.5)), Behind = OnTrunk(H, V(-23., 15. * Arm, High - 1.));
        if (T < Free)
        {
            const double Taut = Swell(T, 4.15, 4.75, Slip + .02, Slip + .2) + Swell(T, 6.5, 6.75, 7.1, 7.5) * .8 + Ease(T, 7.85, 8.1) * (1. - .55 * Swell(T, Last + .1, Last + .35, 14.1, 14.6));
            TArray<V> Knots;
            // The end that they have already won lies in the snow behind the left boot.
            const double Tail = T < Alone ? Top + 5. : H.Feet.Z - 60.;
            const V Low = H.Hilt + Body.RotateVector(V(5., 3., -47.));
            Knots.Append({V(H.Feet.X + 60., 74., Tail), V(H.Feet.X - 6., 44., Tail), FMath::Lerp(V(H.Feet.X - 6., 44., Tail), Low, .55) + Body.RotateVector(V(9., 0., -14.)), Low,
                          H.Hilt - Up * 9., H.Hilt, FMath::Lerp(H.Palm, H.Hilt, T > Last && T < 14. ? 1. : 0.) + Up * (T > Last && T < 14. ? 7. : 0.)});
            Knots.Append({OnTrunk(H, V(20., 12. * Arm, High - 7.)), OnTrunk(H, V(8., 15. * Arm, High + 6.)), Above, Behind});
            const V Edge(East2 + 20., 0., Top + 5.), Under(2900., 0., Cloud2(2900., 0.) - 160.);
            const double Hum = Taut * (T < 14. ? 2.6 : 1.4);
            TArray<V> Line2;
            // A round line through the knots.
            const int Count = Knots.Num();
            for (int I = 0; I + 1 < Count; ++I)
                for (int J = 0; J < 6; ++J)
                {
                    const V &A = Knots[I], &B = Knots[I + 1], &Before2 = Knots[FMath::Max(0, I - 1)], &After = Knots[FMath::Min(Count - 1, I + 2)];
                    Line2.Add(FMath::CubicInterp(A, (B - Before2) * .4, B, (After - A) * .4, J / 6.));
                }
            constexpr int Long = 46;
            for (int I = 0; I <= Long; ++I)
            {
                const double U = double(I) / Long, W = U * U * .4 + U * .6;
                V P = FMath::Lerp(Behind, Edge, W);
                P.Y += Hum * sin(Pi * U) * sin(U * 25. - T * 61.);
                P.Z += Hum * sin(Pi * U) * sin(U * 25. + T * 57.);
                const V Lies(P.X, 11. * sin(P.X * .021) * Ease(U, 0., .3), FMath::Max(Top + 4., FMath::Lerp(Behind.Z, Top + 4., Ease((P.X - Behind.X) / 150., 0., 1.))));
                Line2.Add(FMath::Lerp(Lies, P, FMath::Clamp(Taut, 0., 1.)));
            }
            for (int I = 1; I <= 20; ++I)
                Line2.Add(FMath::Lerp(Edge, Under, I / 20.) + Up * (40. * sin(Pi * I / 20.)));
            Braid(Solid, Line2, 28);
            for (int I = 40; I < Line2.Num(); I += 2)
                Dot(Line2[I], T < Haul ? 46. : 21., 0x54f8c8, T < Haul ? .2 : .13);
            // The first light runs down the rope to the hero.
            const double Run = Swell(T, Over2, Over2 + .02, 15.3, 16.2);
            if (Run > 0.)
                for (int I = 0; I < 60; ++I)
                {
                    const double U = I / 60., Come = 1. - Ease(T, Over2, Over2 + .5);
                    if (U >= Come)
                        Dot(FMath::Lerp(Behind, Edge, U), 26., 0xff9a4a, .4 * Run);
                }
            return;
        }
        // It springs apart. Twenty-eight strands fly out over the country as the first rays.
        const V From = FMath::Lerp(Above, H.Hilt, .4);
        for (int I = 0; I < 28; ++I)
        {
            const double Late = .013 * (I * 11 % 28), Front = Ease(T, Free + Late, Free + Late + 1.05), Tail = Ease(T, Free + .4 + Late, Free + 2.1 + .5 * Late), A = Pi + FMath::DegreesToRadians(-58. + 4.3 * I);
            if (Front <= 0. || Tail >= 1.)
                continue;
            const V To = From + Round(A) * (5200. + 2700. * FMath::Frac(I * .618)) - Up * (2450. - 1500. * FMath::Frac(I * .382));
            const auto Way = [&](double U) { return FMath::Lerp(From, To, U) + Up * (560. * sin(Pi * U)) + V(sin(A), -cos(A), 0.) * (170. * sin(9. * U + I) * (1. - U) * (1. - Front)); };
            constexpr int Parts = 26;
            for (int K = 0; K < Parts; ++K)
            {
                const double Au = FMath::Lerp(Tail, Front, double(K) / Parts), Bu = FMath::Lerp(Tail, Front, (K + 1.) / Parts);
                const V P = Way(Au), Q = Way(Bu);
                const auto Wide = [&](V X) { return ((Q - P) ^ (X - Eye)).GetSafeNormal() * FMath::Max(1.4, .0016 * (X - Eye).Size()); };
                Lines2.Ribbon(P, Q, Wide(P), Wide(Q), 0., 0., Finish(I % 4 ? 0xffd27a : 0xfff0c8, 1., 0., 1.7 * (.25 + .75 * K / Parts) * (1. - .6 * Tail)));
            }
            Dot(Way(Front), 90., 0xffdf9a, .7 * (1. - Tail));
        }
    }

    template <typename Fog> void Snow(double T, const Actor &H, const FQuat &Body, Mesh &Solid, const Fog &Puff)
    {
        const FLinearColor Cold(.62f, .74f, .95f), Rosy(.95f, .7f, .55f);
        FRandomStream Pick(515);
        const double From = Place(Haul).X, To = Place(7.).X, Dragged = FMath::Lerp(From, To, Ease(T, Slip + .04, 6.75));
        // The furrow stays in the snow.
        if (T > Slip && T < Last + 9.)
            for (const double S : {-1., 1.})
            {
                const double Line2 = S * Build->LeadAnkle.X;
                const int Rows = FMath::CeilToInt((Dragged - From) / 6.);
                for (int I = 0; I < Rows; ++I)
                {
                    const double X = From - 26. + 6. * I;
                    Solid.Ribbon(V(X, Line2, Top + 3.4), V(X + 6.5, Line2, Top + 3.4), Across * 10., Across * 10., 0., 0., Finish(0x31425f, .93, 0., .02));
                    for (const double E : {-1., 1.})
                        Solid.Oval(V(X, Line2 + E * 16., Top + 3.), V(8., 7., 7. + 3. * sin(I * 1.7 + E)), White, 6);
                }
            }
        // Pressed up around the boots while they push.
        if (T > 4.2 && T < Last)
            for (int I = 0; I < 12; ++I)
            {
                const double S = I % 2 ? 1. : -1., Press = Ease(T, 4.3, 5.4);
                Solid.Oval(V(Place(T).X + (S > 0. ? 41. : -27.) + 9. * sin(I * 2.1), S * Build->LeadAnkle.X + 9. * cos(I * 2.1), Top + 1.), V(8., 8., 7. * Press + 1.), White, 6);
            }
        struct Burst { double At, X, Y, Power; int Count; };
        TArray<Burst> Bursts = {{Slip, From, 0., 1.2, 60}, {Slip + .3, To, -9., .8, 40}, {Last + .12, Place(Last).X - 40., 18., 1., 50}};
        for (const double At2 : Beats)
            Bursts.Add({At2, Place(At2).X, 0., .7, 30});
        for (const auto &B : Bursts)
            for (int I = 0; I < B.Count; ++I)
            {
                const double A = Pick.FRandRange(0., Tau), Wild = Pick.FRand(), Age = T - B.At - .1 * Pick.FRand(), Size = .8 + 2.6 * FMath::Pow(Pick.FRand(), 3.);
                if (Age <= 0. || Age > 1.2)
                    continue;
                const V Way = V(cos(A) + .7, sin(A), .7 + Wild), Root(B.X + 18. * cos(A), B.Y + 18. * sin(A), Top + 5.), P = Root + Way * (B.Power * (60. + 130. * Wild) * Age) - Up * (490. * Age * Age);
                if (P.Z > Top || P.X < Brink)
                    Solid.Oval(P, V(Size), White, 5);
                if (I % 7 == 0)
                    Puff(Root + Way * (70. * Age * B.Power), 16. + 46. * Age, .26 * Swell(Age, 0., .1, .3, 1.2), I * .31, Cold);
            }
        // The edge breaks under the hand, and falls out of sight without a sound.
        for (int I = 0; I < 22; ++I)
        {
            const double Age = T - 12.38 - .4 * FMath::Square(Pick.FRand()), Size = Pick.FRandRange(2., 10.), Y = Pick.FRandRange(-26., 62.);
            const V Root(Brink + Pick.FRandRange(-9., 5.), Y, Top - 4.);
            if (Age < 2.4)
                Solid.Block(Root + (Age > 0. ? V(-23. * Age, 6. * Age * sin(I * 2.), -490. * Age * Age) : V::ZeroVector), V(Size, 1.2 * Size, .6 * Size), White, FRotator(90. * FMath::Max(0., Age) + 20. * sin(I * 3.), 40. * I, 50. * FMath::Max(0., Age)));
        }
        // The wind combs loose snow over the summit and out into the dark.
        if (T < Shoulder)
            for (int I = 0; I < 46; ++I)
            {
                const double Long = Pick.FRandRange(1.4, 2.8), Seed = Pick.FRand(), Y = Pick.FRandRange(-210., 210.), Start = Pick.FRandRange(Brink, East2 - 200.), U = FMath::Frac(T / Long + Seed);
                Puff(V(Start + 420. * U, Y + 30. * sin(6. * U + I), Top + 9. + 26. * U), 24. + 60. * U, .12 * Swell(U, 0., .2, .5, 1.), I * .7, T > Alone ? Rosy : Cold);
            }
        // Breath.
        const V Mouth = OnTrunk(H, V(17., 0., Build->Visor.Z - 12.));
        for (const double Sigh : {.9, 2.6, 5.05, 6.5, 7.25, 8.4, 9.7, 11.1, 12.65, 13.25, 13.8, 15.4, 17.2, 18.6, 22., 28.6, 29.2, 29.9, 31.})
            for (int I = 0; I < 3; ++I)
            {
                const double Age = T - Sigh - .09 * I;
                if (Age > 0. && Age < 1.1)
                    Puff(Mouth + Body.RotateVector(V(52. * Age, 0., 17. * Age)), 6. + 23. * Age, .2 * Swell(Age, 0., .1, .3, 1.1), I + Sigh, T > Alone ? Rosy : Cold);
            }
    }

    // Under every boot on the air a ring of light spreads, like the one on the water.
    void Footlights(double T, Mesh &Solid, Mesh &Glows) const
    {
        int Count = 0;
        for (const double Step : Steps)
        {
            if (Step < Over2 - .2 || (Step > Shoulder && Step < Back))
                continue;
            const double Age = T - Step, Side = Count++ % 2 ? 1. : -1.;
            if (Age <= 0. || Age > 2.6)
                continue;
            const Actor Then = this->At(Step);
            const V P = Then.Feet + V(-14., Side * Build->LeadAnkle.X, -2.);
            Ripple(Solid, P, Age, 118., 2.1, 2.2, Finish(0xffd48a, 1., 0., 2.3));
            Ripple(Solid, P, Age - .16, 84., 1.4, 2., Finish(0xfff0cf, 1., 0., 1.9));
            Glows.Glow(P, East * (46. + 40. * Age), Across * (46. + 40. * Age), Finish(0xffb45e, 1., 0., .85 * exp(-1.7 * Age)));
        }
        if (T >= Back)
            for (const double S : {-1., 1.})
                Ripple(Solid, Stood() + V(0., S * Build->LeadAnkle.X, -2.), FMath::Frac((T - Back) / 1.9 + .25 * S) * 1.9, 70., 1.4, 1.9, Finish(0xffd48a, 1., 0., 1.6));
    }

    // The lake, the lamps of the village and the smoke from its chimneys.
    template <typename Fog, typename Light> void Lands(double T, Mesh &Solid, Mesh &Pool, const Fog &Puff, const Light &Dot) const
    {
        if (T >= Haul && T < West)
            return;
        Pool.Patch(73, 22, [&](int I, int J) -> Mesh::PatchSample {
            const V P = Country + Round(-Tau * I / 72.) * (2115. * J / 21.) + Up * 1.5;
            const double Lit = Morning(T, P), Stir = Highland::Broken(float(P.X * .004), float(P.Y * .012 + .1 * T), 9, 3);
            return {P, V(.04 * (Stir - .5), .1 * (Stir - .5), 1.).GetSafeNormal(), Blend(Finish(0xc9e4ff, .5, 0., .75 + .3 * Stir), Finish(0x35628a, .24, .2, .12), Lit)};
        });
        // Where the light and the lake meet, the edge glitters.
        if (T > West && T < Shoulder)
            for (int I = 0; I < 170; ++I)
            {
                const V P = Country + Round(I * 2.39996) * (2080. * FMath::Sqrt((I + .5) / 170.)) + Up * 6.;
                const double Lit = Morning(T, P);
                Dot(P, 15. + 10. * FMath::Frac(I * .618), 0xffdf9c, 1.2 * Lit * FMath::Square(.5 + .5 * sin(3. * T + I * 1.9)));
            }
        for (const auto &Home : Avalanche::Houses())
        {
            const V Door = Country + Avalanche::Window(Home) * Model;
            Solid.Block(Door + East * 1.2, V(1., 6., 6.), Finish(0xffb75c, 1., 0., 3.4));
            Dot(Door + East * 4., 48., 0xff9a42, .75);
            if (T >= West)
                for (int I = 0; I < 7; ++I)
                {
                    const double Age = FMath::Frac(T * .13 + I / 7. + Home.Y * .01);
                    Puff(Door + V(-20. + 60. * Age, 26. * Age, 24. + 330. * Age), 11. + 44. * Age, .3 * Swell(Age, 0., .1, .4, 1.), I + Home.X, FLinearColor(.95f, .84f, .76f));
                }
        }
    }

    // Before the sun: one hair of red on the edge of the clouds. Behind it, the piece of
    // sky that the long lens sees. It goes from night to morning as the hero climbs.
    static void Dawn(double T, Mesh &Sky2, Mesh &Glows)
    {
        const double Hair = Ease(T, 10.6, 11.8) * (1. - .45 * Swell(T, Last + .3, 13.4, 14.3, 14.8));
        if (Hair > 0. && T < Alone + 1.)
            for (int I = -30; I <= 30; ++I)
            {
                const double A = FMath::DegreesToRadians(.75 * I), Near = exp(-FMath::Square(I / 15.));
                const V P = Round(A) * 28300. + Up * (2230. - 190. * Swell(T, Last + .3, 13.4, 14.3, 14.8)), Side = (Up ^ Round(A));
                Glows.Glow(P, Side * 640., Up * 42., Finish(0xff3a1c, 1., 0., 1.5 * Near * Hair));
                Glows.Glow(P + Up * 180., Side * 1500., Up * 620., Finish(0xb8201c, 1., 0., .13 * Near * Hair));
            }
        if (T < Alone || T >= West)
            return;
        const double Come = FMath::Clamp(Gained(T), 0., 1.), Day2 = .16 * Ease(T, Over2 - .05, Over2 + .3) + .84 * FMath::Pow(Come, .8);
        Sky2.Patch(47, 41, [&](int I, int J) -> Mesh::PatchSample {
            const double Y = -8200. + 16400. * I / 46., Z = 1500. + 8600. * J / 40., High = FMath::Max(0., Z - 2200.) / 7900., Round2 = exp(-FMath::Square(Y / 5200.)) * exp(-High * 3.);
            const double Bar = Highland::Broken(float(Y * .00022), float(Z * .0017), 77, 4);
            Finish Low = Blend(Finish(0x141a33, 1., 0., .16), Finish(0xff8a48, 1., 0., 1.45), Day2), Tall = Blend(Finish(0x05070f, 1., 0., .06), Finish(0x9a5f8e, 1., 0., .62), Day2);
            Finish Dye = Blend(Low, Tall, Ease(High, .02, .8));
            Dye = Blend(Dye, Finish(0xffc070, 1., 0., 2.3), .75 * Round2 * Day2);
            return {V(30200., Y, Z), -East, Blend(Dye, Finish(0x3a2146, 1., 0., .12 + .5 * Day2), .6 * Ease(Bar, .5, .66) * Ease(High, .04, .16))};
        });
    }

    // The first picture of the first flight. A feather lies on black water, and someone comes.
    template <typename Light> void Shore2(double T, Mesh &Solid, const Light &Dot) const
    {
        const Finish Pale(0xb8d6f0, .3, .3, .85);
        Ripple(Solid, LakeFeather * V(1., 1., 0.) + Up * 1.5, T - Water, 96., 1.5, 2.6, Pale);
        Ripple(Solid, LakeFeather * V(1., 1., 0.) + Up * 1.5, T - Water - .3, 70., 1.1, 2.2, Pale);
        const double Step = Build->LeadAnkle.X;
        Ripple(Solid, V(-470., -Step, 1.5), T - 27.5, 210., 2., 2.4, Pale);
        Ripple(Solid, V(-390., Step, 1.5), T - 28.05, 210., 2., 2.4, Pale);
        for (int I = 0; I < 5; ++I)
            Dot(OnLake(T) * V(1., 1., 0.) + V(5. * sin(I * 2.), 6. * cos(I * 3.), 2.), 16. + 3. * I, 0xffb552, .12 * Ease(T, 26.8, 27.2));
    }
};

static const Billing AscensionXBilling(TEXT("AscensionX"), TEXT("The first morning"), TEXT("This time, you bring the morning."),
    []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<AscensionX, ESPMode::ThreadSafe>(); });
} // namespace Cinema::Daybreak

#include "AscensionSet.h"
#include "Async/ParallelFor.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "QuestTerrainArt.h"
#include "Scenery.h"
#include "Score.h"

// The fifth Ascension. The storm throws the hero out of the sky. On the way down they
// see that the drops beside them stand still, stop fighting, and open the wings. They
// stop, and all the rain stops with them. Then it goes back up.
//
// The drops that hang are one piece. It falls as fast as the hero does, stands when they
// stand and rises when they beat their wings. The hero leaves from the crest of the wave.
namespace Cinema::StillRain
{
using namespace Ascent;
using Meadow::Terra::Blend;

constexpr double Run = 1.8, Leap = 3.12, Gust = 5.65, Climbed = 8., Folded = 8.35, Drop = 8.95, Tumble = 9.6;
constexpr double Quiet = 12.95, Open = 14., Stopped = 14.75, Circle = 14.8, Touch = 17.3, Lift = 19.6, Beat = 20.55, Struck = 21.25;
constexpr double Through = 22.6, Rest = 26.;
constexpr double Hover = 3000.;    // Over the lake, where the fall ends.
constexpr double Fore = 1500.;      // In front of the giant. The storm turns around this line.
constexpr double Funnel = 3600.;    // The turning wall.
constexpr double Middle = 112.;    // The body turns about this height above the boots.
constexpr double Swift = 2200., Lazy = Swift / 980.;

double Fallen(double T) { return Swift * (T - Lazy * (1. - exp(-T / Lazy))); }
double Speed(double T) { return Swift * (1. - exp(-T / Lazy)); }
double Braked(double T)
{
    const double S = FMath::Clamp(T - Open, 0., Stopped - Open), Long = Stopped - Open;
    return Speed(Open - Drop) * (S - S * S / (2. * Long));
}
const double Highest = Hover + Fallen(Open - Drop) + Braked(Rest);
// The crest of the wave, a little before its edge.
V Crest(double T)
{
    const double Went = FMath::Pow(FMath::Clamp((T - Run) / (Leap - Run), 0., 1.), 1.24);
    return Avalanche::Halted() + Avalanche::Curl(FMath::Lerp(17.2, 16., Went) / 22., 0.);
}
// The middle of the body.
V Centre(double T)
{
    const V Edge = Crest(Leap) + Up * Middle;
    if (T < Leap)
        return Crest(T) + Up * Middle;
    const double X = Along(T, {{Leap, Edge.X}, {4.4, Edge.X + 1650.}, {6.6, -600.}, {Climbed, Fore}, {Beat + .35, Fore}, {Through, 1050.}, {24., 700.}, {Rest, -500.}});
    double Z;
    if (T < Drop)
        Z = Along(T, {{Leap, Edge.Z}, {Leap + .3, Edge.Z + 26.}, {4., Edge.Z + 620.}, {Gust, Edge.Z + 3100.}, {Gust + .55, Edge.Z + 3420.}, {Climbed, Highest - 330.}, {Drop, Highest}});
    else if (T < Open)
        Z = Highest - Fallen(T - Drop);
    else if (T < Beat)
        Z = Hover + Braked(Rest) - Braked(T) - 30. * Swell(T, Lift, Beat - .1, Beat, Beat + .01);
    else
        Z = Along(T, {{Beat, Hover}, {Beat + .35, Hover + 420.}, {Through, Ceiling - 700.}, {23.5, Ceiling + 1010.}, {24.6, Ceiling + 1190.}, {Rest, Ceiling + 1090.}});
    // The wind throws them about on the way up.
    const double Thrown = Swell(T, Leap + .4, 4.8, Climbed, Drop);
    return V(X, Thrown * (190. * sin(T * 1.9) + 330. * Swell(T, Gust, Gust + .5, Gust + .7, 7.6)), Z);
}
double Rained(double T)
{
    // Down with the hero, then still, then back up.
    const double Up2 = FMath::Max(0., T - Beat - .12);
    return Centre(FMath::Min(T, Stopped)).Z + 3300. * Up2 * Up2;
}

// The upper side of the cloud, lit by the moon, and the dark side that rained.
static V Bank(double A, double S, double Hole)
{
    constexpr double Lip = 520., Thick = 430., Edge = .2, Reach = 9000.;
    const double Q = FMath::Abs(S), Side = S < 0. ? -1. : 1.;
    double R = Hole + Lip, Z = Side * Thick, Loose = 1.;
    if (Q < Edge)
    {
        const double Turn = .5 * Pi * S / Edge;
        R -= Lip * cos(Turn);
        Z = Thick * sin(Turn);
        Loose = .45 + .55 * Q / Edge;
    }
    else
        R += (Reach - R) * FMath::Pow((Q - Edge) / (1. - Edge), 1.7);
    const V P = Round(A) * R;
    const double Billow = Highland::Broken(float(P.X * .0011), float(P.Y * .0011 + 5. * (S < 0.)), 62, 5) - .42;
    const double Close = 1. - Ease(R, Reach - 900., Reach);
    Z = FMath::Lerp(Side * Thick, Z, Close) + Side * Loose * Close * (S > 0. ? 1050. : 520.) * Billow;
    return P * (1. + .07 * Close * sin(3. * A + 1.) * Swell(Q, 0., .01, .1, .7)) + Up * (Ceiling + Z);
}
void CloudHole(Mesh &M, double Hole)
{
    constexpr int Sides = 132, Rows = 45;
    TArray<V> Seat;
    Seat.SetNumUninitialized((Sides + 1) * Rows);
    ParallelFor(Rows, [&](int J) {
        for (int I = 0; I <= Sides; ++I)
            Seat[J * (Sides + 1) + I] = Bank(Tau * (I % Sides) / Sides, 2. * J / (Rows - 1.) - 1., Hole);
    });
    M.Patch(Sides + 1, Rows, [&](int I, int J) -> Mesh::PatchSample {
        const auto P = [&](int A, int B) { return Seat[FMath::Clamp(B, 0, Rows - 1) * (Sides + 1) + (A + Sides) % Sides]; };
        const V N = ((P(I + 1, J) - P(I - 1, J)) ^ (P(I, J - 1) - P(I, J + 1))).GetSafeNormal();
        const double S = 2. * J / (Rows - 1.) - 1.;
        const V Out = Round(Tau * I / Sides) * -(1. - FMath::Min(1., FMath::Abs(S) * 5.)) + Up * S;
        const Finish Dark(0x1f2735, 1., 0., .22), Pale(0x9db4d6, 1., 0., .3), Silver(0xd9e9ff, 1., 0., .62);
        const V Q = P(I, J);
        Finish Dye = Blend(Dark, Pale, Ease(S, -.25, .3));
        Dye = Blend(Dye, Silver, .8 * Swell(S, -.2, -.02, .12, .4) * Ease(Hole, 100., 900.));
        return {Q, (N | Out) < 0. ? -N : N, Dye.Shade(.8 + .5 * (Highland::Broken(float(Q.X * .002), float(Q.Y * .002), 18, 3)))};
    });
}
// Far out it lies still.
void CloudSea(Mesh &Sea)
{
    Sea.Patch(121, 26, [](int I, int J) -> Mesh::PatchSample {
        const auto At = [](double A, double R) {
            const V P = Round(A) * R;
            return P + Up * (Ceiling + 430. + Ease(R, 8900., 11000.) * 1500. * (Highland::Broken(float(P.X * .00045), float(P.Y * .00045), 62, 5) - .42));
        };
        const double A = -Tau * (I % 120) / 120., R = 8900. + 20500. * FMath::Pow(J / 25., 1.3);
        const V N = ((At(A + .01, R) - At(A - .01, R)) ^ (At(A, R - 60.) - At(A, R + 60.))).GetSafeNormal();
        return {At(A, R), N.Z < 0. ? -N : N, Blend(Finish(0x6d84ab, 1., 0., .27), Finish(0xa9bfdf, 1., 0., .32), Ease(N.Z, .7, 1.))};
    });
}

struct AscensionV final : Climb
{
    NightLake Night;
    Flight Wings;
    Mesh King{false}, Slope{false}, Woods{false}, Homes{false}, Surf{false}, Wreck{false}, Tower{false}, Beads{false}, Crowns{false}, Sea{false}, Cliffs{false};
    UProceduralMeshComponent *Wave[2] = {}, *Land[4] = {}, *Wall = nullptr, *Hung = nullptr, *Splashes = nullptr, *Outer = nullptr, *Deck = nullptr;
    UProceduralMeshComponent *Streaks = nullptr, *Air = nullptr, *Shine = nullptr, *Small = nullptr;
    UPointLightComponent *Lamps[3] = {}, *Bright = nullptr;
    TArray<double> Steps;
    double Drawn = -1.;

    AscensionV() : Climb(5, {{TEXT("Run"), Run}, {TEXT("Leap"), Leap}, {TEXT("Gust"), Gust}, {TEXT("Climbed"), Climbed}, {TEXT("Tumble"), Tumble}, {TEXT("Open"), Open},
                             {TEXT("Still"), Stopped}, {TEXT("Touch"), Touch}, {TEXT("Lift"), Lift}, {TEXT("Beat"), Beat}, {TEXT("Through"), Through}, {TEXT("Rest"), Rest}},
                         {{15.6, 18.8, TEXT("Even the storm holds its breath.")}}, Rest, 23.4)
    {
    }

    void Soundtrack()
    {
        Score S(Lines.Now(Rest) + 1.);
        S.Follow([this](double T) { return Lines.Now(T); }, [this](double T) { return Lines.Story(T); });
        // The storm ends in one instant. Nothing of it may ring on.
        const auto Blows = [](double T) { return Ease(T, 0., .5) * (1. - Ease(T, Stopped - .06, Stopped)); };
        S.Wind(0., Stopped, 700., 7200., [&](double T) { return .085 * Blows(T) * (1. - .7 * Ease(T, 9.6, 12.5)); }, 0., .8, 3);
        S.Wind(0., Stopped, 70., 460., [&](double T) { return .17 * Blows(T) * (.7 + .3 * sin(T * 1.7)) * (1. + .5 * Ease(T, Leap, 7.)); }, -.55, .4, 4);
        S.Wind(2., Stopped, 110., 760., [&](double T) { return .15 * Blows(T) * (.6 + .4 * sin(T * 2.3 + 2.)); }, .6, .4, 5);
        S.Growl(.4, Climbed + .6, 29., 47., .1, 8);
        for (const double At : Steps)
            S.Step(At, .22, .05, false, int(At * 17.));
        for (const double At : {.9, 1.6})
            S.Wind(At, At + .25, 900., 3100., [=](double T) { return .06 * Swell(T, At, At + .02, At + .04, At + .25); }, .4, .5, int(At * 9.));
        // Each stroke gains less.
        constexpr double Strokes[] = {3.25, 3.95, 4.7, 5.45, 6.35, 7.05, 7.7};
        for (int I = 0; I < int(UE_ARRAY_COUNT(Strokes)); ++I)
        {
            const double At = Strokes[I];
            S.Drum(At, .5 - .04 * I, 60. - 2. * I);
            S.Wind(At, At + .42, 160., 1300., [=](double T) { return .15 * Swell(T, At, At + .07, At + .1, At + .42); }, 0., .4, I);
        }
        for (int I = 0; I < 5; ++I)
            S.Strings(33. + 5. * I + (I > 2), {Leap + .3 * I, Drop, .1, .35 * cos(I * 2.), 1.3, .5});
        S.Drum(Gust, .55, 41.);
        S.Drum(Folded, .95, 36.);
        S.Crackle(Folded, Folded + .3, .4, 12);
        // Air that rushes higher and higher, and one breath louder than all of it.
        S.Wind(Drop, Stopped, 180., 900., [](double T) { return .3 * FMath::Square((T - Drop) / (Stopped - Drop)) * (1. - Ease(T, Stopped - .05, Stopped)); }, 0., .5, 15);
        S.Wind(10.6, Stopped, 1500., 4800., [](double T) { return .17 * FMath::Square(Ease(T, 10.6, Stopped)) * (1. - Ease(T, Stopped - .05, Stopped)); }, .2, .6, 16);
        for (const double At : {10.85, 12.05})
            S.Drum(At, .4, 52.);
        S.Wind(Quiet + .1, Quiet + .85, 380., 1900., [](double T) { return .3 * Swell(T, Quiet + .1, Quiet + .5, Quiet + .6, Quiet + .85); }, 0., .5, 19);
        S.Drum(Open + .05, .7, 48.);
        S.Drum(Open + .2, .5, 71.);
        S.Hush(Stopped, Stopped + .8, .02);
        // One clear note.
        S.Bell(83., 15.35, .15, .1, 4.4);
        S.Bell(90., Touch, .22, .12, 3.6);
        S.Flute(83., {17.7, Beat + .2, .06, -.1, 1.6, .5});
        S.Wind(16.2, 17., 330., 1500., [](double T) { return .05 * Swell(T, 16.2, 16.5, 16.6, 17.); }, 0., .5, 23);
        // The note swells into a chord as the wings come up.
        for (int I = 0; I < 7; ++I)
        {
            constexpr double Chord[] = {35., 42., 47., 54., 59., 63., 66.};
            S.Strings(Chord[I], {Lift + .1 * I, 24.4, .05 + .012 * I, .5 * cos(I * 2.4), 1.2, 1.6});
        }
        S.Choir(59., {Beat, 24.6, .16, -.2, .5, 1.5});
        S.Choir(66., {Beat + .1, 24.6, .15, .2, .5, 1.5});
        S.Drum(Beat + .08, 1., 40.);
        S.Wind(Beat, Through + .4, 600., 6900., [](double T) { return .17 * Swell(T, Beat, Beat + .3, Struck, Through + .4); }, 0., .7, 27);
        S.Drum(Struck, .7, 33.);
        S.Horn(54., {Struck, 22.5, .17, -.2, .25, .4});
        S.Horn(50., {22.45, 23.3, .15, -.2, .2, .4});
        S.Horn(49., {23.25, 25.7, .15, -.2, .2, 1.2});
        S.Wind(Through, Rest + .8, 210., 900., [](double T) { return .05 * Swell(T, Through, 23.1, 25.2, Rest + .8); }, .25, .4, 29);
        S.Wind(23., Rest + .8, 1500., 5200., [](double T) { return .024 * Swell(T, 23., 24., 25.4, Rest + .8); }, -.35, .7, 30);
        for (const double At : {23.6, 24.25, 25.1})
            S.Harp(66. + 5. * (At > 24.) + 2. * (At > 25.), At, .1, .25);
        S.Finish(Sound);
    }

    // ---------------------------------------------------------------- the place

    static V Cliff(int I)
    {
        constexpr double At[] = {-.9, -.28, .36, .95, 1.7};
        return Round(At[I]) * 5650.;
    }
    static double Tall(int I) { return 1500. + 340. * sin(I * 2.3 + 1.); }
    void Country()
    {
        Avalanche::Mountainside(Slope, Woods);
        Avalanche::Cabins(Homes);
        Avalanche::Breaker(Surf, Wreck);
        FRandomStream Pick(515);
        const Finish Rock(0x2c3648, .88, .08, .1), Snow(0xc3d6ec, .86, .01, .22);
        for (int I = 0; I < 5; ++I)
        {
            const V Foot = Cliff(I), Out = Foot.GetSafeNormal(), Beside = Up ^ Out;
            for (int J = -4; J <= 4; ++J)
            {
                const double Pile = Tall(I) * (1. - .045 * J * J) * Pick.FRandRange(.86, 1.08);
                const V P = Foot + Beside * (235. * J) + Out * (210. + 25. * J * J);
                Meadow::Terra::Outcrop(Cliffs, P, V(250., 250., Pile), Rock.Shade(.9 + .3 * Pick.FRand()));
                Meadow::Terra::Outcrop(Cliffs, P + Up * (.9 * Pile), V(255., 255., 150.), Snow);
            }
            // White water, from the clean rain.
            for (int J = 0; J < 7; ++J)
            {
                const double Across2 = 26. * (J - 3) + 9. * sin(J * 5.);
                const V Lip = Foot + Beside * Across2 + Out * 30. + Up * (Tall(I) * .98), Mid = Lip - Out * 120. - Up * (Tall(I) * .3), Low = Foot + Beside * (1.5 * Across2) - Out * 165.;
                Cliffs.Stem(Lip, Mid, 17., 22., Finish(0xe6f3ff, .4, .1, .75), 6);
                Cliffs.Stem(Mid, Low, 22., 37., Finish(0xd7e9f9, .5, .1, .62), 6);
            }
        }
    }
    // The inside of the storm. Its streaks wind upward, so it seems to climb as it turns.
    void Storm()
    {
        const auto At = [](double A, double Z) {
            const double Wind = A * 3. - Z * .0021;
            const double Bulge = 330. * sin(Wind) + 210. * sin(2. * A + Z * .0013) + 900. * (Highland::Broken(float(cos(A) * 4. + Z * .0004), float(sin(A) * 4. + Z * .0006), 94, 4) - .5);
            return Round(A) * (Funnel + Bulge) + Up * Z;
        };
        Tower.Patch(145, 91, [&](int I, int J) -> Mesh::PatchSample {
            const double A = Tau * (I % 144) / 144., Z = -300. + 15500. * J / 90.;
            const V P = At(A, Z), N = ((At(A + .02, Z) - At(A - .02, Z)) ^ (At(A, Z + 60.) - At(A, Z - 60.))).GetSafeNormal();
            const double Rope = Highland::Broken(float(6. * (A * 3. - Z * .0021)), float(Z * .0007 + 3. * sin(A)), 37, 4);
            const Finish Slate2(0x232c3b, 1., 0., .3), Silver(0x8597ad, 1., 0., .5);
            return {P, (N | Round(A)) > 0. ? -N : N, Blend(Slate2, Silver, FMath::Clamp(1.5 * (Rope - .3) + .25 * Ease(Z, 6000., 12000.), 0., 1.))};
        });
    }
    void DrawBank(double Hole)
    {
        if (FMath::Abs(Hole - Drawn) < .5)
            return;
        Drawn = Hole;
        Mesh M(false);
        CloudHole(M, Hole);
        M.Apply(Deck, Deck->GetMaterial(0));
    }
    void Heavens()
    {
        CloudSea(Sea);
        // What hangs in the air. None of it touches the hero or the way of the camera.
        FRandomStream Pick(6006);
        const Finish Clear(0xc9e6ff, .08, .35, .55);
        for (int I = 0; I < 3000; ++I)
        {
            const double Near = I < 500 ? 420. : 1500., A = Pick.FRandRange(0., Tau), R = Near * FMath::Sqrt(Pick.FRand());
            const V P = Round(A) * R + Up * (Near * .75 * Pick.FRandRange(-1., 1.));
            if ((R < 95. && FMath::Abs(P.Z) < 150.) || (R > 250. && R < 490. && P.Z > -90. && P.Z < 260.))
                continue;
            const double Size = Pick.FRandRange(1.1, 2.4) * (I < 500 ? .8 : 1.35);
            Beads.Oval(P, V(Size, Size, Size * Pick.FRandRange(1.1, 1.7)), Clear, I < 500 ? 8 : 5);
        }
        for (int I = 0; I < 190; ++I)
        {
            const V P = Round(Pick.FRandRange(0., Tau)) * (3400. * FMath::Sqrt(Pick.FRand()));
            const double R = Pick.FRandRange(15., 34.);
            const Finish Foam(0xcfe7fb, .2, .3, .8);
            for (int J = 0; J < 9; ++J)
            {
                const V Way = Round(Tau * J / 9.);
                const V Tip = P + Way * (1.5 * R) + Up * (R * (1.5 + .3 * sin(J * 4.)));
                Crowns.Stem(P + Way * R, Tip, .16 * R, .05 * R, Foam, 5);
                Crowns.Oval(Tip + Up * (.2 * R), V(.11 * R), Foam, 5);
                Crowns.Stem(P + Way * R + Up * 2., P + Round(Tau * (J + 1) / 9.) * R + Up * 2., .15 * R, .15 * R, Foam, 5);
            }
        }
    }

    void Draft() override
    {
        Steps = Footfalls();
        ParallelFor(15, [&](int I) {
            if (I == 0) Soundtrack();
            else if (I == 1) Night.Horizon(true, false);
            else if (I == 2) Night.Water(false);
            else if (I == 3) Giant(King, true);
            else if (I == 4) Country();
            else if (I == 5) Storm();
            else if (I == 6) Heavens();
            else Wings.Make(I - 7, 5);
        }, EParallelForFlags::Unbalanced);
    }

    void Raise(Set &Stage) override
    {
        using Paint = Set::EPaint;
        const auto Here = FTransform::Identity;
        Drawn = -1.;
        Night.PlaceLake(Stage);
        Wings.Raise(Stage);
        Stage.Put(King, Paint::Solid, true, Here);
        Land[0] = Stage.Put(Slope, Paint::Solid, true, Here);
        Land[1] = Stage.Put(Woods, Paint::Living, false, Here);
        Land[2] = Stage.Put(Homes, Paint::Solid, false, Here);
        Land[3] = Stage.Put(Cliffs, Paint::Solid, false, Here);
        Wave[0] = Stage.Put(Surf, Paint::Solid, true, FTransform(Avalanche::Halted()));
        Wave[1] = Stage.Put(Wreck, Paint::Solid, true, FTransform(Avalanche::Halted()));
        Wall = Stage.Put(Tower, Paint::Solid, false, Here);
        Hung = Stage.Put(Beads, Paint::Solid, false, Here);
        Splashes = Stage.Put(Crowns, Paint::Solid, false, Here);
        Outer = Stage.Put(Sea, Paint::Solid, false, Here);
        Mesh Empty(false);
        Deck = Stage.Put(Empty, Paint::Solid, false, Here);
        Small = Stage.Put(Empty, Paint::Solid, false, Here);
        Air = Stage.Put(Empty, Paint::Smoke, false, Here);
        Shine = Stage.Put(Empty, Paint::Glow, false, Here);
        Streaks = Stage.Put(Empty, Paint::Trail, false, Here);
        auto *Wet = Stage.Skin(Streaks);
        Wet->SetScalarParameterValue(TEXT("Reach"), 1000.f);
        Wet->SetScalarParameterValue(TEXT("Power"), .5f);
        const auto Houses = Avalanche::Houses();
        for (const int I : {0, 1, 2})
            Lamps[I] = Stage.Lamp(Avalanche::Window(Houses[I * 2 + 1]) + East * 40., 800., FLinearColor(1.f, .45f, .16f), false);
        Bright = Stage.Lamp(V::ZeroVector, 1500., FLinearColor(.72f, .86f, 1.f), false);
    }

    // -------------------------------------------------------------- the contact

    static FQuat Lies(const Actor &H) { return H.Facing() * FRotator(0., 90., 0.).Quaternion(); }
    static V Bead(double T) { return V(66., 17., 28. + .5 * sin(T)); } // The drop in front of the hero.
    void Hands(double T, Actor &H) const
    {
        const double Arm = Build->Reach;
        const FQuat Body = Lies(H);
        const V Chest = H.Feet + Body.RotateVector(V(H.Sway.X + .5 * H.Lean, H.Sway.Y, Build->SwordArm.Z + H.Sway.Z));
        const auto By = [&](double Ahead, double Right, double Up2) { return Chest + Body.RotateVector(V(Ahead, Right, Up2) * Arm); };
        // An arm before the face in the rain, both flung out in the fall, crossed for one
        // breath, and then open as far as they go.
        const double Guard = Swell(T, 1.1, 1.6, 2., 2.5), Shield = Swell(T, 6.3, 6.8, 7.9, 8.3), Flung = Swell(T, Folded, Drop, 12.4, 12.9);
        const double Crossed = Swell(T, 12.6, Quiet + .1, Open - .05, Open + .08), Wide = Swell(T, Open - .02, Open + .2, 16.9, 17.6), Ring = Swell(T, 16.5, Touch - .05, Touch + .5, 18.3);
        const double Under = Swell(T, 18., 19., Beat - .1, Beat + .2), Bear = Swell(T, Stopped, 15.2, 19., 20.);
        const double Shake = Bear * (sin(T * 39.) + .6 * sin(T * 61.)), Waver = sin(T * 7.);
        H.Give = FMath::Max3(Flung, Crossed, FMath::Max3(Wide, Ring, Under));
        H.Reach = FMath::Max3(FMath::Max(Guard, Shield), FMath::Max3(Flung, Crossed, Wide), Under);
        V Right = By(8. + 26. * sin(T * 5.1), 66., 27. + 24. * Waver), Left = By(14. + 23. * sin(T * 4.3 + 2.), -68., 31. - 21. * Waver);
        Left = FMath::Lerp(Left, By(41., 3., 37.), FMath::Max(Guard, Shield));
        Right = FMath::Lerp(Right, By(29., -17., -13.), Crossed);
        Left = FMath::Lerp(Left, By(33., 15., -21.), Crossed);
        const double Spread2 = Ease(T, Open - .02, Open + .2);
        Right = FMath::Lerp(Right, By(-6., 82., 13.), Spread2 * (1. - Crossed));
        Left = FMath::Lerp(Left, By(-6., -82., 13.), Spread2 * (1. - Crossed));
        Right = FMath::Lerp(Right, FMath::Lerp(By(47., 19., 14.), Centre(Stopped) + Bead(T) * V(1., 1., 1.) - V(9., 0., 3.), Ease(T, 16.9, Touch)), Ring);
        // Under the load, as if the wings were a roof that has to come up.
        Right = FMath::Lerp(Right, By(13., 47., 22. + 21. * Ease(T, Lift, Beat - .2)), Under);
        Left = FMath::Lerp(Left, By(13., -47., 22. + 21. * Ease(T, Lift, Beat - .2)), Under);
        H.Hilt = Right + V(.3, .5, .6) * Shake;
        H.Palm = Left + V(.3, -.5, .6) * Shake;
        H.Right.Open = FMath::Max(Flung, Wide * (1. - Ring));
        H.Left.Open = FMath::Max3(Flung, Wide, .6 * Guard);
        H.Right.Spread = H.Left.Spread = .9 * FMath::Max(Flung, Wide);
        H.Right.Fist = Crossed + .75 * Ring + Under;
        H.Left.Fist = Crossed + Under;
        H.Wrist = FMath::Lerp(FRotator(12., -40., 20.), FRotator(-7., 5., 84.), FMath::Max(Guard, Shield));
        H.Steel = Body * FRotator(-60., -80., 10.).Quaternion();
    }
    void Spread(double T, Flight::Stroke &Left, Flight::Stroke &Right) const
    {
        // Seven strokes up. Later one that throws the rain back.
        const double Up1 = Swell(T, Leap - .05, Leap + .2, Climbed, Folded), Late = Ease(T, Beat + .5, Beat + .9) * (1. - Ease(T, Through + .3, 23.4));
        const double Stroke = sin(Tau * (T - Leap) / .74 + 1.7) * Up1 + sin(Tau * (T - Beat) / .62) * Late;
        const double Fold = Along(T, {{0., 73.}, {Run, 71.}, {Leap - .15, 34.}, {Leap + .1, 10.}, {Folded, 14.}, {Folded + .3, 58.}, {10.7, 63.}, {11.05, 31.}, {11.35, 70.}, {11.95, 63.}, {12.2, 37.}, {12.5, 72.},
                                     {Quiet + .2, 83.}, {Open - .03, 83.}, {Open + .16, 5.}, {Stopped, 3.}, {Lift, 5.}, {Beat, 12.}, {Beat + .3, 2.}, {Through, 12.}, {23.5, 7.}, {Rest, 9.}});
        const double Load = Along(T, {{Open, 0.}, {Open + .2, 47.}, {Stopped - .1, 39.}, {Stopped + .4, 17.}, {Lift, 14.}, {Beat - .15, 57.}, {Beat, 58.}, {Beat + .22, -41.}, {Beat + .5, -29.}, {Beat + .8, 0.}, {Rest, 0.}});
        const double Shake = Swell(T, Open + .1, Stopped, 19.6, Beat) * (1.3 * sin(T * 39.) + .8 * sin(T * 57.)), Torn = Swell(T, Drop, 9.7, 12.7, Quiet + .2) * 9. * sin(T * 13.);
        Left = {Fold, 5. + 33. * Stroke + Load + Shake + Torn + 11. * Ease(T, 23., 23.8), 5. * Stroke - .13 * Load};
        Right = Left;
        // The gust takes hold of one side, and later folds the other all the way back.
        const double First = Swell(T, Gust, Gust + .16, Gust + .4, Gust + 1.), Full = Swell(T, Folded - .1, Folded + .07, 9.3, Tumble);
        Left.Pitch += 37. * First;
        Right.Fold += 27. * First + 52. * Full * (1. - Ease(T, Folded + .1, 9.4));
        Right.Pitch -= 21. * First - 33. * Full;
        Right.Pitch -= 1.7 * Torn;
    }

    void Dress(double Now, Shot &Out) override
    {
        const double T = Now < 0. ? 0. : Lines.Story(Now);
        Actor &H = Out.Hero;
        H.Gear = &Worn;
        H.Gale = 1.6 * (1. - Ease(T, Open, Stopped)) + .25;
        Out.Sky = T < Through ? 0 : 1; // Up here there are stars.
        Hands(T, H);
        Flight::Stroke Left, Right;
        Spread(T, Left, Right);
        Wings.Carry(H, *Build, Left, Right);

        const bool Inside = T > Leap && T < Circle, Above = T >= Through;
        // It turns until the storm holds its breath. Then the beat pushes it out of the way.
        const double Turned2 = 26. * FMath::Min(T, Stopped) + 60. * Ease(T, Beat, Rest), Wider = 1. + 2.4 * Ease(T, Beat + .15, Through);
        Wall->SetVisibility(!Above && T > 0.);
        Wall->SetWorldLocationAndRotation(District + East * Fore, FRotator(0., -Turned2, 0.));
        Wall->SetWorldScale3D(V(Wider, Wider, 1.));
        const double Hole = Opened * Ease(T, Struck - .1, Through + .1);
        Deck->SetVisibility(T < Leap || T >= Lift);
        Outer->SetVisibility(T < Leap || T >= Lift);
        DrawBank(Hole);
        for (auto *Part : Land)
            Part->SetVisibility(!Inside);
        for (auto *Part : Wave)
            Part->SetVisibility(!Inside || T < 4.);
        Hung->SetVisibility(T >= Tumble && T < Through);
        Hung->SetWorldLocation(District + East * Fore + Up * Rained(T));
        Splashes->SetVisibility(T >= Open && T < Through);
        Splashes->SetWorldLocation(District - Up * (90. * Ease(T, Beat + .1, Beat + .5)));
        // One lamp goes out, then the next.
        for (const int I : {0, 1, 2})
            Lamps[I]->SetIntensity(3000. * Lit(I * 2 + 1, T));
        // Between the hero and whoever watches, so that no face is lost in the storm.
        const V Core = Centre(T), Toward = (Out.Camera.Eye - Core).GetClampedToMaxSize(340.);
        Bright->SetWorldLocation(District + Core + Toward + Up * 130.);
        Bright->SetIntensity(3900. * Swell(T, .1, .8, Struck, Through) + 5000. * Swell(T, Struck, 21.7, 22.4, Through));
        Weather(T, Out, Left, Right);
    }
    static double Lit(int I, double T)
    {
        constexpr double Off[] = {.75, 1.5, .1, 2.05, .1, 1.2, .1, 2.5};
        return I % 2 ? 1. - Ease(T, Off[I], Off[I] + .08) + Ease(T, Through + .1 * I, Through + .3 + .1 * I) : Ease(T, Through + .1 * I, Through + .3 + .1 * I);
    }

    void Weather(double T, const Shot &Out, const Flight::Stroke &Left, const Flight::Stroke &Right)
    {
        const Actor &H = Out.Hero;
        const V Eye = Out.Camera.Eye, View = (Out.Camera.Target - Eye).GetSafeNormal(), Beside = (Up ^ View).GetSafeNormal(), Over = View ^ Beside;
        Mesh Rain(false), Mist(false), Glows(false), Bits(false);
        FRandomStream Pick(909);
        // Falling rain, in a box that goes along with the camera.
        const double Falls = 1. - Ease(T, Tumble - .02, Tumble), Rises = Swell(T, Beat + .2, Beat + .5, Through - .2, Through);
        if (Falls > 0. || Rises > 0.)
        {
            const V Box(1900., 1900., 1500.);
            const V Way = Falls > 0. ? V(560., 330. * sin(T * .3 + 1.), -1750.) : V(0., 0., 3300.);
            // Long distances stay exact when only the part inside of the box is kept.
            const double Past = Falls > 0. ? T : T - Beat;
            for (int I = 0; I < 620; ++I)
            {
                V P(Pick.FRand(), Pick.FRand(), Pick.FRand());
                for (int K = 0; K < 3; ++K)
                {
                    const double At = P[K] + (Way[K] * Past - Eye[K]) / Box[K];
                    P[K] = Eye[K] + (At - FMath::FloorToDouble(At) - .5) * Box[K];
                }
                const double Far = (P - Eye).Size(), Bold = Ease(Far, 60., 170.) * (1. - Ease(Far, 620., 900.));
                if (Bold < .02 || ((P - Eye) | View) < 20.)
                    continue;
                const V End = P + Way * .021, Side = (Way ^ (P - Eye)).GetSafeNormal() * FMath::Max(.5, .0011 * Far);
                Rain.Ribbon(P, End, Side, Side, 0., 0., Finish(0xb9d3ea, 1., 0., .75 * Bold * FMath::Max(Falls, Rises)));
            }
        }
        const FLinearColor Grey(.4f, .47f, .57f), Bright2(.72f, .82f, .96f);
        const auto Cloud = [&](V P, double R, double Body, double Seed, const FLinearColor &Dye) {
            const double Seen = Body * Ease((P - Eye).Size(), 1.1 * R, 2.6 * R);
            if (Seen > .004)
                Mist.Puff(P, Beside * R, Over * (R * .8), Dye, float(Seen), float(Seed));
        };
        // Rags of cloud go past, down on the way up and up on the way down.
        const double Within = Swell(T, 3.9, 5.2, Open - .5, Open + .1);
        if (Within > 0.)
        {
            const V C = Centre(T);
            for (int I = 0; I < 70; ++I)
            {
                const double A = Pick.FRandRange(0., Tau), R = Pick.FRandRange(420., 1700.), Tall = 4200., Size = Pick.FRandRange(190., 460.), Seed = Pick.FRand() * 9.;
                const double At = Pick.FRand() - C.Z / Tall;
                const double Z = C.Z + (At - FMath::FloorToDouble(At) - .5) * Tall;
                Cloud(V(C.X, C.Y, Z) + Round(A + .5 * T) * R, Size, .23 * Within * (1. - Ease(FMath::Abs(Z - C.Z), 1500., 2100.)), Seed, Grey);
            }
        }
        // Spray off the crest and off the wings while it rains.
        for (int I = 0; I < 60; ++I)
        {
            const double Life = .34, Phase = Pick.FRand(), Age = FMath::Frac(T / Life + Phase) * Life;
            const auto &W = Wings.Rows[I % 2];
            const auto Skin = W.Fans[0].Plumes.VerticesSince(0);
            const int Pick2 = Pick.RandHelper(Skin.Num());
            const V Bounce = V(Pick.FRandRange(-1., 1.), Pick.FRandRange(-1., 1.), Pick.FRandRange(.4, 1.4)) * 210.;
            if (T > Folded)
                continue;
            const V P = Flight::Hinge(H, *Build, W, W.Side < 0 ? Left : Right).TransformPosition(Skin[Pick2]) + Bounce * Age - Up * (490. * Age * Age);
            Bits.Oval(P, V(1.3), Finish(0xcfe7fb, .1, .3, .7), 5);
        }
        // Lamps in the village.
        const auto Houses = Avalanche::Houses();
        for (int I = 0; I < Houses.Num(); ++I)
        {
            const double On = FMath::Clamp(Lit(I, T), 0., 1.);
            const V P = Avalanche::Window(Houses[I]);
            if (On > .02 && (T < Leap || T >= Through))
            {
                Bits.Block(P + East * 1.5, V(2.4, 25., 23.) * Houses[I].Size, Finish(0xffb75c, 1., 0., 2.7 * On));
                Glows.Glow(P + East * 8., Beside * 130., Over * 130., Finish(0xff9a42, 1., 0., .55 * On));
            }
        }
        // The drop that rings, and its light on the ones around it.
        if (T >= Circle && T < Beat + .3)
        {
            const V P = V(Centre(Stopped).X, Centre(Stopped).Y, Rained(T)) + Bead(0.);
            const double Age = T - Touch, Shiver = Age > 0. ? exp(-Age * 2.2) * sin(Age * 43.) : 0.;
            Bits.Oval(P, V(3.1 + .5 * Shiver, 3.1 + .5 * Shiver, 4.3 - .8 * Shiver), Finish(0xe9f6ff, .05, .3, 1.1), 12);
            Glows.Glow(P, Beside * 16., Over * 16., Finish(0xbfe2ff, 1., 0., .35 + 1.3 * (Age > 0. ? exp(-Age * 1.8) : 0.)));
            for (int I = 0; I < 2; ++I)
            {
                const double Late = Age - .22 * I, R = 150. * Late;
                if (Late <= 0. || Late > 1.5)
                    continue;
                for (int K = 0; K < 40; ++K)
                {
                    const auto At = [&](int J) { return P + (Beside * cos(Tau * J / 40.) + Over * sin(Tau * J / 40.)) * R; };
                    const V Wide = (At(K) - P).GetSafeNormal() * .8;
                    Rain.Ribbon(At(K), At(K + 1), Wide, Wide, 0., 0., Finish(0xd8eeff, 1., 0., .8 * Ease(1.5 - Late, 0., 1.3)));
                }
            }
        }
        // The rain hits the cloud from below. The rim boils and rolls outward.
        const double Hit = Swell(T, Struck - .25, Struck + .15, Through - .1, 24.6);
        if (Hit > 0.)
        {
            const double Hole = Opened * Ease(T, Struck - .1, Through + .1);
            for (int I = 0; I < 84; ++I)
            {
                const double A = Tau * (I + Pick.FRand()) / 84., Off = Pick.FRandRange(-160., 420.), Turn = T * .6 + I;
                Cloud(Round(A) * (Hole + Off + 60. * sin(Turn)) + Up * (Ceiling + Pick.FRandRange(-420., 500.) + 50. * cos(Turn)), Pick.FRandRange(260., 520.), .3 * Hit, I * .37, Bright2);
            }
        }
        // Dripping, on the way through and after it.
        if (T > Through)
            for (int I = 0; I < 120; ++I)
            {
                const double Start = Through + 3.2 * FMath::Square(Pick.FRand()), Age = T - Start;
                const auto &W = Wings.Rows[I % 4];
                const auto Skin = W.Fans[0].Plumes.VerticesSince(0);
                const int At = Pick.RandHelper(Skin.Num());
                if (Age <= 0. || Age > 1.1)
                    continue;
                // It leaves from where the wing was.
                const Actor Then = this->At(Start);
                Flight::Stroke L, R;
                Spread(Start, L, R);
                const V P = Flight::Hinge(Then, *Build, W, W.Side < 0 ? L : R).TransformPosition(Skin[At]) + V(260. * Age, 0., -490. * Age * Age);
                Bits.Oval(P, V(1.7, 1.7, 2.6), Finish(0xe2f2ff, .1, .3, 1.1), 5);
            }
        Rain.Apply(Streaks, Streaks->GetMaterial(0));
        Mist.Apply(Air, Air->GetMaterial(0));
        Glows.Apply(Shine, Shine->GetMaterial(0));
        Bits.Apply(Small, Small->GetMaterial(0));
    }
};

static const Billing AscensionVBilling(TEXT("AscensionV"), TEXT("The still rain"), TEXT("Even the storm holds its breath."),
    []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<AscensionV, ESPMode::ThreadSafe>(); });
} // namespace Cinema::StillRain

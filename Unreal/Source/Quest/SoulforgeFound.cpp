#include "Async/ParallelFor.h"
#include "Cinema.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "QuestTerrainArt.h"
#include "Scenery.h"
#include "Score.h"
#include "Smithy.h"

// The Soulforge is found. The hero comes in from the daylight to a hall that
// went cold long ago. The fires wake for them, one after another, and the great
// hammer falls once, by itself. It is the same hall as the one on the page.
// The door is at -X and the fires are at the far wall. The floor lies at zero.
namespace Cinema
{
namespace
{
namespace Terra = Meadow::Terra;
using Terra::Blend;
constexpr double Tau = UE_DOUBLE_PI * 2.;
const V Up(0., 0., 1.);
const V Home(0., 0., -Temper::Bottom); // From the hall's own space to the set.

// The story, in seconds.
constexpr double Wake = 3.5, Awe = 6.7, Heave = 8.3, Blow = 9.75, End = 12.2;
constexpr double Lit[] = {Wake + .55, Wake + 1.75, Wake + 1.1}; // Left, middle, right.
constexpr double Gate = -960., Wide = 1130., Tall = 1020.;
const V Stand(-470., -150., 0.);

struct Soulforge final : Film
{
    Meadow::Figure Body{};
    Mesh Hall{false}, Shell{false}, Anvil{true}, Billet{true}, Hammer{true}, Fires[3] = {Mesh(false), Mesh(false), Mesh(false)}, Day{false}, Wave{false};
    UProceduralMeshComponent *Flames = nullptr, *Dust = nullptr, *Embers = nullptr, *Great = nullptr, *Beds[3] = {}, *Hot = nullptr, *Outside = nullptr;
    UMaterialInstanceDynamic *FlameSkin = nullptr, *WaveLight = nullptr;
    UPointLightComponent *Lamps[3] = {}, *Strike = nullptr, *Rune = nullptr;

    double Length() const override { return End; }
    bool Brisk() const override { return true; }
    const TCHAR *Title() const override { return TEXT("THE SOULFORGE"); }
    double TitleAt() const override { return Blow + .35; }
    TConstArrayView<Caption> Captions() const override
    {
        static constexpr Caption All[] = {{.9, 3.4, TEXT("No fire has burned here in a very long time.")}};
        return All;
    }
    void Cast(const Role &Part) override { Body = Part.Now.Body; }

    // Walls, a door and a vault for the hall, which the page never shows.
    void Close(FRandomStream Pick)
    {
        const Finish Stone(0x4b4350, .92, 0., .02), Dark(0x2a2632, .94, 0., .02), Worn(0x6a5f63, .9, 0., .03), Iron(0x2f2d38, .55, .6, .02);
        const auto Course = [&](V Middle, V Half, double Tone) { Shell.Block(Middle, Half, Blend(Dark, Blend(Stone, Worn, Tone), .35 + .65 * Tone)); };
        for (int J = 0; J < 14; ++J)
        {
            const double Z = 37. + 74. * J;
            for (int S : {-1, 1})
                for (int I = 0; I < 11; ++I)
                    Course(V(Gate + 76. + 152. * I + (J % 2) * 60., S * (Wide + Pick.FRandRange(-7., 7.)), Z), V(74., 54., 35.5), Pick.FRand());
            for (int I = -8; I <= 8; ++I)
            {
                const double Y = I * 142. + (J % 2) * 66.;
                // The door has a round top.
                const double Open = Z < 250. ? 150. : Z < 400. ? FMath::Sqrt(FMath::Max(0., FMath::Square(150.) - FMath::Square(Z - 250.))) : 0.;
                const double Left = Y - 69., Right = Y + 69.;
                if (Open > 0. && Left < Open && Right > -Open)
                {
                    if (Left < -Open - 8.)
                        Course(V(Gate, (Left - Open) * .5, Z), V(54., (-Open - Left) * .5, 35.5), Pick.FRand());
                    if (Right > Open + 8.)
                        Course(V(Gate, (Right + Open) * .5, Z), V(54., (Right - Open) * .5, 35.5), Pick.FRand());
                    continue;
                }
                Course(V(Gate + Pick.FRandRange(-6., 6.), Y, Z), V(54., 69., 35.5), Pick.FRand());
            }
        }
        for (int K = 0; K < 15; ++K)
        {
            const double A = UE_DOUBLE_PI * (K + .5) / 15.;
            Shell.Block(V(Gate + 26., 172. * cos(A), 250. + 172. * sin(A)), V(58., 19., 24.), Worn.Shade(Pick.FRandRange(.7, 1.05)), FRotator(0., 0., -FMath::RadiansToDegrees(A) + 90.));
        }
        for (int S : {-1, 1})
            Shell.Block(V(Gate + 26., S * 172., 122.), V(58., 24., 130.), Worn.Shade(.85));
        // Nothing shines in between the stones.
        for (int S : {-1, 1})
            Shell.Block(V(Gate - 6., S * 740., 500.), V(38., 560., 560.), Dark.Shade(.6));
        Shell.Block(V(Gate - 6., 0., 780.), V(38., 200., 330.), Dark.Shade(.6));
        // Ribs that meet over the anvil, and the dark between them.
        for (int I = 0; I < 5; ++I)
        {
            const double X = Gate + 130. + 340. * I;
            V Last = V::ZeroVector;
            for (int K = 0; K <= 16; ++K)
            {
                const double A = UE_DOUBLE_PI * K / 16.;
                const V P(X, -Wide * 1.02 * cos(A), 560. + 520. * sin(A));
                if (K)
                    Shell.Stem(Last, P, 40., 40., Blend(Stone, Worn, .3).Shade(.7), 8);
                Last = P;
            }
        }
        Shell.Block(V(-180., 0., Tall + 120.), V(960., 1300., 40.), Dark.Shade(.5));
        // The floor goes on to the door, and out of it.
        for (int I = 0; I < 5; ++I)
            for (int J = -4; J <= 4; ++J)
                Shell.Block(V(Gate - 40. - 94. * I, J * 96. + (I % 2) * 48., -19.), V(46., 47., 19.), Worn.Shade(Pick.FRandRange(.5, .8)));
        // Tools that somebody put down and never took up again.
        for (int I = 0; I < 5; ++I)
        {
            const V Foot(-610. + 55. * I, -Wide + 88., 0.), Head(-606. + 55. * I, -Wide + 62., 172. + 14. * (I % 3));
            Shell.Stem(Foot, Head, 3., 3., Finish(0x4a3524, .92, 0., .02), 8);
            Shell.Block(Head, V(9. + 3. * (I % 2), 6., 12.), Iron, FRotator(0., 14. * I, 0.));
        }
        for (int I = 0; I < 60; ++I)
        {
            const double S = Pick.FRandRange(4., 17.);
            const V P(Pick.FRandRange(Gate + 90., 260.), Pick.FRandRange(-1000., 1000.), S * .2);
            if (FMath::Abs(P.Y - FMath::Lerp(0., Stand.Y, FMath::Clamp((P.X - Gate) / 490., 0., 1.))) > 90. && P.Size2D() > 350.)
                Terra::Outcrop(Shell, P, V(S, S * 1.2, S * .7), Blend(Stone, Worn, Pick.FRand()), 0.);
        }
    }

    void Smith()
    {
        Temper::Hall(Hall, false);
        Temper::Axle(Hall);
        Temper::Anvil(Anvil, false);
        Temper::Hammer(Hammer);
        for (int I = 0; I < 3; ++I)
            Temper::Fire(Fires[I], I);
        // A bar that was never finished lies on the anvil. One blow, and it glows.
        Anvil.Block({-3, -6, 7}, {31, 97, 5}, Finish(0x3a3540, .6, .5, .02));
        Billet.Block({-3, -6, 7}, {31.4, 97.4, 5.3}, Finish(0xff7a1e, .73, .1, 1.35));
        Billet.Block({-3, -6, 7.2}, {22., 62., 5.5}, Finish(0xffb44a, .73, .1, 1.7));
        // The morning beyond the door: a sky with thin clouds and two lines of
        // hills. They shine by themselves and take no light from the set, or
        // the low sun would wash them out.
        using Highland::Mix;
        const Highland::Tone Warm = Daylight(0xf0a878, .3f), Blue = Daylight(0x3a68bc, .24f), Pale = Daylight(0xffcfa4, .36f);
        // Only a low strip of the sky shows in the door, so it turns blue early.
        Day.Patch(141, 81, [&](int I, int J) -> Mesh::PatchSample {
            const V P(Gate - 620., -1400. + 20. * I, 100. + 12.5 * J);
            const double Cloud = FMath::SmoothStep(.48, .76, double(Highland::Broken(P.Y * .0045f, P.Z * .013f, 23, 5)));
            return {P, V(1., 0., 0.), Shining(Mix(Mix(Warm, Blue, Highland::Smooth(260.f, 560.f, float(P.Z))), Pale, float(.62 * Cloud)))};
        });
        const auto Hills = [&](double Back, double Top, double Rough, int Seed, Highland::Tone Low, Highland::Tone High) {
            Day.Patch(141, 15, [&](int I, int J) -> Mesh::PatchSample {
                const double Ridge = Top + Rough * (Highland::Broken(I * .073f + Seed, .5f, Seed, 4) - .5);
                return {V(Gate - 620. + Back, -1400. + 20. * I, FMath::Lerp(-300., Ridge, J / 14.)), V(1., 0., 0.), Shining(Mix(Low, High, J / 14.f))};
            });
        };
        Hills(6., 330., 260., 5, Daylight(0xb09aa6, .27f), Daylight(0x5a70a6, .23f));
        Hills(12., 150., 150., 9, Daylight(0x8a9cb8, .22f), Daylight(0x384f7c, .2f));
        for (const V &P : {V(-430., -330., 470.), V(-520., -210., 390.), V(-560., 60., 430.), V(-470., 260., 520.), V(-330., -440., 560.)})
            Pine(Day, V(Gate + P.X, P.Y, -60.), P.Z, int(P.Z), .12, 16);
        // The blow runs over the floor as one ring of light.
        const Finish Gold(0xffb04c, 1., 0., .26);
        constexpr int Around = 96, Out = 30;
        auto At = [](int I, int J) {
            const double A = I * Tau / Around, D = 306. + 26. * J;
            return V(cos(A) * D, sin(A) * D, 3.);
        };
        for (int J = 0; J < Out; ++J)
            for (int I = 0; I < Around; ++I)
                Wave.Shell(At(I, J), At(I + 1, J), At(I, J + 1), At(I + 1, J + 1), .4 + .34 * J, .74 + .34 * J, Gold.Shade(1. - .9 * J / Out));
    }

    void Music()
    {
        Score S(End + 3.4);
        // Wind in the door, steps on stone, and a room that answers them.
        S.Wind(0., Wake + 1., 120., 520., [](double T) { return .07 * (.7 + .3 * sin(T * 1.3)) * Ease(T, 0., .7) * (1. - Ease(T, 2.6, Wake + 1.)); }, -.2, .6, 6);
        Actor Was, Now;
        int Foot = 0;
        for (double T = 0.; T < Awe; T += .005)
        {
            Tread(T, Now);
            if (T > 0. && Now.Walk > .03 && FMath::FloorToInt(Now.Steps * 2.) > FMath::FloorToInt(Was.Steps * 2.) && FMath::Abs(Now.Steps - Was.Steps) < .1)
                S.Step(T, .34, Foot % 2 ? .1 : -.1, true, 60 + Foot), ++Foot;
            Was = Now;
        }
        for (const auto &[Note, Level] : {TTuple<double, double>{33, .12}, {40, .07}, {45, .05}})
            S.Strings(Note, {.2, Wake + 1.2, Level, .3 * sin(Note), 1.6, 1.2, .8}, .18);
        S.Bell(76, 1.5, .03, .5, 3.6);
        S.Bell(81, 2.6, .024, -.4, 3.6);
        // Each fire draws a breath before it catches, and lifts the chord.
        const double Root[] = {33., 36., 40.};
        const int Order[] = {0, 2, 1};
        for (int K = 0; K < 3; ++K)
        {
            const double At = Lit[Order[K]], Big = K == 2 ? 1.45 : 1.;
            S.Wind(At - .45, At + 1.7, 60., 640. + 160. * K, [&](double T) { return .3 * Big * (.5 * Ease(T, At - .45, At) * (T < At ? 1. : 0.) + (T >= At ? exp(-(T - At) * 2.3) : 0.)); }, -.6 + .6 * Order[K], .4, 30 + K);
            S.Drum(At + .02, .34 * Big, 50. - 5. * K);
            for (double Note : {0., 7., 12.})
                S.Strings(Root[K] + Note, {At, Blow + .1, .07 * Big, .4 * sin(Note + K), .25, .5, .7}, .3 + .12 * K);
            S.Horn(Root[K] + 12., {At + .03, At + .6 + .9 * (K == 2), .13 * Big, 0., .08, .4, .7});
        }
        S.Crackle(Lit[0], End + 2.4, .2, 13);
        S.Wind(Lit[0], End + 3., 70., 330., [](double T) { return .075 * (.8 + .2 * sin(T * 5.) * sin(T * 3.1)) * Ease(T, Lit[0], Lit[1] + .5) * (1. - Ease(T, End + .6, End + 3.)); }, 0., .3, 14);
        // The chain runs, the hammer hangs, and falls.
        S.Choir(57, {Awe, Blow + .05, .06, -.2, 1.5, .2, 1.});
        S.Choir(64, {Awe + .5, Blow + .05, .05, .2, 1.2, .2, 1.});
        for (int I = 0; I < 9; ++I)
            S.Bell(91. - 2. * (I % 2), Heave + .05 + .105 * I, .02, .4, .12);
        S.Wind(Blow - .4, Blow + .03, 200., 1700., [](double T) { return .3 * FMath::Square(Ease(T, Blow - .4, Blow)); }, .1, .2, 44);
        S.Drum(Blow, 1.1, 36.);
        S.Drum(Blow + .015, .6, 62.);
        for (const auto &[Note, Level, Long] : {TTuple<double, double, double>{57, .34, 5.}, {64.2, .2, 4.4}, {71.6, .14, 3.4}, {80.3, .08, 2.2}})
            S.Bell(Note, Blow, Level, .05, Long);
        for (const auto &[Note, Level] : {TTuple<double, double>{33, .17}, {45, .12}, {52, .1}, {57, .09}, {61, .08}, {64, .07}, {69, .06}})
        {
            S.Strings(Note, {Blow + .02, End + 2.4, Level, .5 * sin(Note * 1.7), .1, 2.2, .7}, .55);
            if (Note > 44 && Note < 62)
                S.Horn(Note, {Blow + .04, End + 1., .09, .3 * sin(Note), .12, 1.6, .7});
        }
        S.Finish(Sound);
    }

    void Draft() override
    {
        const TFunction<void()> Work[] = {[this] { Music(); }, [this] { Close(FRandomStream(511)); }, [this] { Smith(); }};
        ParallelFor(UE_ARRAY_COUNT(Work), [&](int I) { Work[I](); }, EParallelForFlags::Unbalanced);
    }

    void Raise(Set &Stage) override
    {
        using EPaint = Set::EPaint;
        const FTransform Here = FTransform::Identity, There(Home);
        Stage.Put(Hall, EPaint::Solid, true, There);
        Stage.Put(Shell, EPaint::Solid, true, Here);
        Stage.Put(Anvil, EPaint::Solid, true, There);
        Hot = Stage.Put(Billet, EPaint::Solid, false, There);
        Great = Stage.Put(Hammer, EPaint::Solid, true, There);
        Outside = Stage.Put(Day, EPaint::Solid, false, Here);
        for (int I = 0; I < 3; ++I)
        {
            Beds[I] = Stage.Put(Fires[I], EPaint::Solid, false, There);
            double R;
            const V Mouth = Temper::Arch(I, R) + Home;
            Lamps[I] = Stage.Lamp(Mouth + V(-150., 0., -70.), I == 1 ? 2600. : 2000., FLinearColor(1.f, .36f, .1f), I == 1);
        }
        Mesh Blank(false);
        Flames = Stage.Put(Blank, EPaint::Flame, false, Here);
        FlameSkin = Stage.Skin(Flames);
        Dust = Stage.Put(Blank, EPaint::Smoke, false, Here);
        Embers = Stage.Put(Blank, EPaint::Glow, false, Here);
        WaveLight = Stage.Skin(Stage.Put(Wave, EPaint::Trail, false, Here));
        Strike = Stage.Lamp(Home + V(-150., -70., 86.), 1700., FLinearColor(1.f, .62f, .26f), true);
        Rune = Stage.Lamp(Home + V(-150., 0., 90.), 420., FLinearColor(.36f, .9f, 1.f), false);
    }

    static double Lift(double T)
    {
        // It hangs a hand above the anvil, is drawn up with effort, and falls.
        const double Up1 = 9. + 35. * FMath::Pow(Ease(T, Heave, Blow - .32), 1.2) + .7 * sin(T * 31.) * Swell(T, Heave + .1, Heave + .5, Blow - .6, Blow - .4);
        if (T < Blow - .3)
            return Up1;
        if (T < Blow)
            return 44. * (1. - FMath::Square((T - Blow + .3) / .3));
        const double S = T - Blow;
        return 5.5 * FMath::Abs(sin(FMath::Min(S * 8.5, UE_DOUBLE_PI))) * exp(-S * 3.);
    }
    static double Burn(int I, double T)
    {
        const double Age = T - Lit[I];
        // A flare, and then a steady fire.
        return Age < 0. ? 0. : Ease(Age, 0., .22) * (1. + .65 * exp(-Age * 2.6));
    }

    static void Tread(double T, Actor &Hero)
    {
        constexpr double Pace = 124., Arrive = 5.05, Brake = 1.1;
        const V From(Gate - 160., 0., 0.);
        const double All = (Stand - From).Size(), Yet = FMath::Max(0., Arrive - T);
        const double Gone = Yet >= Brake ? Pace * (Yet - Brake * .5) : Pace * Yet * Yet / Brake * .5;
        Hero.Feet = Stand - (Stand - From) * (Gone / All);
        Hero.Heading = FMath::RadiansToDegrees(FMath::Atan2(Stand.Y, Stand.X - From.X)) * Ease(Yet, 0., 1.2) + 14. * (1. - Ease(Yet, 0., 1.2));
        Hero.Steps = 100. - Gone / Actor::StepLength;
        Hero.Walk = Ease(Yet, 0., Brake * .8);
    }
    static double Ring(double T, double At, double Beat, double Calm)
    {
        return T < At ? 0. : exp(-(T - At) * Calm) * sin((T - At) * Beat);
    }
    void Move(double T, Actor &Hero) const
    {
        const Measure Size(Body);
        Tread(T, Hero);
        Hero.Stow = 1.;
        Hero.Gather = .3 * (1. - Hero.Walk);
        Hero.Open = .6;
        // The first fires make them start. The great one makes them shield their eyes.
        const double Start = Ring(T, Lit[0] + .06, 8., 3.) + .7 * Ring(T, Lit[2] + .06, 8., 3.2), Glare = Swell(T, Lit[1] - .02, Lit[1] + .3, Awe + .35, Awe + 1.35);
        const double Look = Ease(T, Awe + .5, Awe + 1.4), Shock = Ring(T, Blow + .03, 9., 2.6), Bolt = T > Blow ? exp(-(T - Blow) * 2.4) : 0.;
        Hero.Look = -26. * Swell(T, 1., 1.9, 2.4, 3.2) + 17. * Swell(T, 2.7, 3.4, 3.7, Lit[0] + .1) - 28. * Swell(T, Lit[0], Lit[0] + .24, Lit[2] - .05, Lit[2] + .15) +
                    26. * Swell(T, Lit[2], Lit[2] + .2, Lit[1] - .1, Lit[1] + .15) - 10. * Glare;
        Hero.Nod = -5. * Ease(T, .4, 1.6) + 12. * Glare - 9. * Look * (1. - Ease(T, Blow - .3, Blow)) + 4. * Bolt;
        Hero.Tip = 5. * Glare;
        Hero.Lean = 3. * Hero.Walk - 6. * FMath::Max(0., Start) - 7. * Glare - 3. * Look - 14. * Bolt - 4. * Shock;
        Hero.Sway = V(-5. * FMath::Max(0., Start) - 9. * Glare - 3. * Look - 13. * Bolt, 1.6 * sin(T * .9) * (1. - Hero.Walk) - 3. * Glare, -4. * Glare - 6. * Bolt + .6 * sin(T * 1.8));
        Hero.Twist = 16. * Glare - 5. * Look + 5. * Shock;
        Hero.Bank = -3. * Glare;
        Hero.Breath = .4 * sin(T * 1.9) + .9 * FMath::Max(0., Start) + 1.1 * Swell(T, Awe + .7, Awe + 1.7, Blow - .3, Blow + .3) - .8 * Swell(T, Blow + .5, Blow + 1.4, Blow + 1.6, Blow + 2.4);
        Hero.Shrug = 3.4 * Glare + 2.5 * FMath::Max(0., Start) + 4.5 * Bolt - 2. * Ease(T, Blow + .9, Blow + 1.8);
        Hero.Lids = FMath::Max3(.75 * Swell(T, Lit[1], Lit[1] + .16, Awe - .2, Awe + .8), .95 * Swell(T, Blow - .02, Blow + .05, Blow + .2, Blow + .5), .9 * Swell(T, Awe + 1.62, Awe + 1.68, Awe + 1.72, Awe + 1.82));
        Hero.Eyes = FVector2D(-.2 * Glare, .7 * Look * (1. - Ease(T, Blow - .2, Blow)));
        // The blow drives one foot back, and the weight goes on to it.
        const double Back = FMath::Clamp((T - Blow - .05) / .3, 0., 1.);
        Hero.Right.On = FMath::SmoothStep(0., 1., Back);
        Hero.Right.At = Hero.Feet + FRotator(0., Hero.Heading, 0.).RotateVector(V(-58., 21., 10. * sin(UE_DOUBLE_PI * Back)));
        Hero.Right.Turn = 24.;
        Hero.Right.Heel = 24. * Swell(T, Blow + .05, Blow + .2, Blow + .3, Blow + .55);
        Hero.Crouch = 9. * Swell(T, Blow + .04, Blow + .3, Blow + .5, Blow + 1.5) + 2.5 * Hero.Right.On;
        Hero.Sway.X -= 7. * Hero.Right.On;
        // Up before the eyes for the great fire, and once more for the blow.
        const double Ward = Swell(T, Blow - .04, Blow + .16, Blow + .75, Blow + 1.6);
        Hero.Reach = FMath::Max(Glare, Ward);
        Hero.Palm = Hero.Feet + FRotator(0., Hero.Heading, 0.).RotateVector(V(39., -4., 176. - 8. * Ward + Size.Taller)) + Up * (1.3 * sin(T * 21.) * Glare);
        Hero.Wrist = FRotator(70., 0., -30.);
    }

    void Smokes(double T, const Shot &Out)
    {
        const V Sight = (Out.Camera.Target - Out.Camera.Eye).GetSafeNormal(), Flat = Sight.GetSafeNormal2D(), Side = (Up ^ Flat).GetSafeNormal(), High = (Sight ^ Side).GetSafeNormal();
        Mesh Fire(false), Puffs(false), Motes(false);
        FRandomStream Pick(91);
        auto Mote = [&](V P, double Size, uint32 Dye, double Glow) {
            if (Glow > .01 && ((P - Out.Camera.Eye) | Sight) > 25.)
                Motes.Glow(P, Side * Size, High * Size, Finish(Dye, 1., 0., Glow));
        };
        for (int I = 0; I < 3; ++I)
        {
            const double On = Burn(I, T);
            double R;
            const V Mouth = Temper::Arch(I, R) + Home;
            for (int K = 0; K < 7; ++K)
            {
                const double Place = (K - 3.) / 3.4, A = Pick.FRand();
                if (On < .02)
                    continue;
                const double Reach = R * (.42 + .4 * A) * (1. - .45 * Place * Place) * On;
                Fire.Puff(Mouth + V(-8. - 9. * (K % 3), Place * R * .82, -R * 1.02 + Reach), V(0., R * .34, 0.), Up * Reach, FLinearColor::White, FMath::Min(.9, On), 5. * A + I);
            }
            for (int K = 0; K < 34; ++K)
            {
                const double Life = Pick.FRandRange(1.2, 2.6), A = Pick.FRandRange(-1., 1.), U = FMath::Frac(T / Life + Pick.FRand()), B = Pick.FRandRange(0., Tau);
                Mote(Mouth + V(-60. - 260. * U - 60. * U * sin(B), A * R * .8 + 40. * sin(U * 6. + B), -R * .8 + 250. * U + 20. * sin(U * 9. + B)), 1.9 * (1. - .6 * U), K % 3 ? 0xff7a22 : 0xffbe60,
                     2.2 * On * sin(UE_DOUBLE_PI * FMath::Sqrt(U)));
            }
            // Each one coughs up the dust of an age.
            for (int K = 0; K < 12; ++K)
            {
                const double Life = Pick.FRandRange(1.5, 2.6), U = (T - Lit[I]) / Life, Mark = Pick.FRand(), A = Pick.FRandRange(-1., 1.);
                if (U > 0. && U < 1.)
                    Puffs.Puff(Mouth + V(-70. - 330. * (1. - FMath::Square(1. - U)) * (.5 + .5 * Mark), A * R * (1. + .5 * U), -R * .9 + 60. * U * Mark), Side * (30. + 90. * U), High * (24. + 62. * U),
                               FMath::Lerp(FLinearColor(.8f, .36f, .15f), FLinearColor(.24f, .2f, .22f), float(U)), .34 * Ease(U, 0., .1) * FMath::Square(1. - U), Mark * 9.);
            }
        }
        // Dust hangs in the daylight from the door.
        const double Daylit = 1. - .7 * Ease(T, Lit[0], Lit[1] + .8);
        for (int I = 0; I < 150; ++I)
        {
            const V P(Pick.FRandRange(Gate + 40., -260.), Pick.FRandRange(-170., 170.), Pick.FRandRange(8., 330.));
            const double A = Pick.FRandRange(0., Tau);
            Mote(P + V(24. * sin(.4 * T + A), 18. * sin(.33 * T + 2. * A), 14. * sin(.5 * T + 3. * A)), 1.2, 0xd9e6ff, .8 * Daylit * (.5 + .5 * sin(1.3 * T + A)));
        }
        // What the blow throws out: hot flakes that bounce once and go dark.
        const double Age = T - Blow;
        if (Age > 0. && Age < 2.6)
        {
            const V Face = Home + V(-20., 0., 14.);
            for (int I = 0; I < 420; ++I)
            {
                const double A = Pick.FRandRange(0., Tau), Fast = Pick.FRandRange(160., 1000.), Rise = Pick.FRandRange(-20., 560.), Life = Pick.FRandRange(.45, 1.9), U = Age / Life;
                if (U >= 1.)
                    continue;
                const auto At = [&](double S) {
                    const double Way = (1. - exp(-1.5 * S)) / 1.5;
                    double Z = Face.Z + Rise * S - 490. * S * S;
                    if (Z < 3.)
                        Z = 3. + FMath::Abs(Z - 3.) * .16 * exp(-2. * S);
                    return V(Face.X + cos(A) * Fast * Way, Face.Y + sin(A) * Fast * Way, Z);
                };
                const V P = At(Age), Q = At(FMath::Max(0., Age - .016)), Along = P - Q, Way = (Along - Sight * (Along | Sight));
                if (((P - Out.Camera.Eye) | Sight) < 25.)
                    continue;
                const double Size = .6 + .9 * Pick.FRand();
                const V Dir = Way.GetSafeNormal(1.e-6, Side);
                Motes.Glow(P, Dir * FMath::Max(Size, Way.Size() * .6), (Dir ^ Sight) * Size, Finish(I % 4 ? 0xffa63c : 0xfff0c0, 1., 0., 3.4 * (1. - U)));
            }
            for (int I = 0; I < 26; ++I)
            {
                const double A = Tau * (I + Pick.FRand()) / 26., U = Age / Pick.FRandRange(1.4, 2.5), Mark = Pick.FRand();
                if (U < 1.)
                    Puffs.Puff(V(cos(A), sin(A), 0.) * (300. + 330. * (1. - FMath::Square(1. - U))) + Up * (10. + 50. * U * Mark), Side * (30. + 80. * U), High * (20. + 46. * U), FLinearColor(.5f, .3f, .2f),
                               .3 * Ease(U, 0., .08) * FMath::Square(1. - U), Mark * 9.);
            }
        }
        const double Ringing = T > Blow ? exp(-Age * 2.8) : 0.;
        Mote(Home + V(-45., -80., 20.), 120., 0xffa040, .3 * Ringing);
        Mote(Home + V(-52., -90., 16.), 42., 0xffd48a, .42 * Ringing);
        Fire.Apply(Flames, Flames->GetMaterial(0));
        Puffs.Apply(Dust, Dust->GetMaterial(0));
        Motes.Apply(Embers, Embers->GetMaterial(0));
        FlameSkin->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
    }

    void Play(double Now, Shot &Out) override
    {
        const double T = Now < 0. ? .4 : Now;
        const Measure Size(Body);
        Lens &Cam = Out.Camera;
        Mood &Light = Out.Light;
        Move(T, Out.Hero);
        const double Sway = .8 * sin(T * .9) + .5 * sin(T * 1.7);
        if (T < Wake)
        {
            // From the dark beside the anvil, toward the only light.
            Out.Cut = 1;
            const double S = Ease(T, -.8, Wake + .6);
            Cam.Eye = V(-262. - 30. * S, 214. - 20. * S, 84. + 26. * S + .4 * Sway);
            Cam.Target = V(-900., -58. - 34. * S, 150. - 6. * S);
            Cam.View = 56.;
            Cam.Focus = 720. - 260. * S;
            Cam.Stop = 5.;
            if (Now < 0.)
                Out.Hero.Feet.X = Gate - 2600.;
        }
        else if (T < Awe)
        {
            // Through the door, behind them. The fires come on across the whole wall.
            Out.Cut = 2;
            const double S = Ease(T, Wake - .6, Awe + .5);
            Cam.Eye = V(-1190. + 120. * S, -24., 112. + 26. * S + .4 * Sway);
            Cam.Target = V(200., 10., 212. + 22. * S);
            Cam.View = 54.;
            Cam.Focus = 860.;
            Cam.Stop = 9.;
        }
        else if (T < Heave)
        {
            // The arm comes down, and the fire is in their eyes.
            Out.Cut = 3;
            const double S = Ease(T, Awe - .4, Heave + .4);
            Cam.Eye = Stand + V(126. - 12. * S, 44. - 8. * S, 192. + Size.Face + 2. * S + .1 * Sway);
            Cam.Target = Stand + V(0., -3., 211. + Size.Face);
            Cam.View = 46.;
            Cam.Stop = 3.6;
        }
        else
        {
            // From the side, low: the hammer over the anvil, and the hero before it.
            Out.Cut = 4;
            const double S = Ease(T, Heave - .5, End + 1.);
            Cam.Eye = V(-560. - 14. * S, -560. + 26. * S, 104. + 16. * S + .4 * Sway);
            Cam.Target = V(-295., -136., 200. - 6. * S);
            Cam.View = 74.;
            Cam.Focus = 600.;
            Cam.Stop = 9.;
            const double Shock = T > Blow ? 8. * exp(-(T - Blow) * 5.) : 0.;
            Cam.Eye += V(0., sin(T * 61.) * Shock * .6, sin(T * 73. + 1.) * Shock);
        }
        const double Warm = FMath::Min(1., (Burn(0, T) + Burn(1, T) + Burn(2, T)) / 3.), Flash = T > Blow ? exp(-(T - Blow) * 4.6) : 0.;
        // The low sun comes in by the door. Everything else is dark until it burns.
        Light.SunYaw = 7.;
        Light.SunPitch = -17.;
        Light.Sun = 17. - 9. * Warm;
        Light.SunTint = FLinearColor(.78f, .88f, 1.f);
        Light.Sky = .1;
        Light.Air = FMath::Lerp(FLinearColor(.05f, .075f, .12f), FLinearColor(.16f, .07f, .045f), float(Warm));
        Light.Veil = 500.;
        Light.Density = .06;
        Light.Haze = .22;
        Light.Face = .1 + .25 * Warm;
        Light.Fill = .16;
        Light.Bounce = 0.;
        Light.Rim = 1.1 + .5 * Warm;
        Light.RimTint = FLinearColor(.7f, .85f, 1.f);
        Light.Bloom = .4 + .25 * Flash;
        Light.Shadows = 2600.;
        Out.Dark = FMath::Max(1. - Ease(T, 0., .9), 0.);
        for (int I = 0; I < 3; ++I)
        {
            const double On = Burn(I, T), Flicker = 1. + .09 * sin(T * 11. + I) + .06 * sin(T * 17.3 + 2. * I) + .05 * sin(T * 29. + I);
            Beds[I]->SetVisibility(On > .02);
            Lamps[I]->SetIntensity((I == 1 ? 62000. : 34000.) * On * Flicker);
        }
        Hot->SetVisibility(T > Blow);
        Strike->SetIntensity(118000. * Flash + 3800. * Ease(T, Blow, Blow + .1));
        Rune->SetIntensity(1100. * (.8 + .2 * sin(T * 2.)) * Ease(T, 0., 1.));
        Great->SetWorldTransform(Temper::Raised(Lift(T)) * FTransform(District + Home));
        WaveLight->SetScalarParameterValue(TEXT("Reach"), T < Blow ? 0. : 10. * (1. - exp(-(T - Blow) * 2.)));
        WaveLight->SetScalarParameterValue(TEXT("Power"), T < Blow ? 0. : 1.3 * exp(-(T - Blow) * 1.7));
        WaveLight->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
        Outside->SetVisibility(Out.Cut == 1);
        Smokes(T, Out);
    }
};
} // namespace

static const Billing SoulforgeBilling(TEXT("Soulforge"), TEXT("The Soulforge is found"), TEXT("A door stands open under the hill."),
                                      []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<Soulforge, ESPMode::ThreadSafe>(); });
} // namespace Cinema

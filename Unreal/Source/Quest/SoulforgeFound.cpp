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
using Meadow::Grain;
using Terra::Blend;
constexpr double Tau = UE_DOUBLE_PI * 2.;
const V Up(0., 0., 1.);
const V Home(0., 0., -Temper::Bottom); // From the hall's own space to the set.

// The story, in seconds. The marks of the sequence move it.
constexpr double Wake = 3.5, Awe = 6.7, Heave = 8.3, Blow = 9.75, Rest = 12.2;
constexpr double Lit[] = {Wake + .55, Wake + 1.75, Wake + 1.1}; // Left, middle, right.
constexpr double Gate = -960., Wide = 1130., Tall = 1020.;
const V Stand(-470., -150., 0.);

struct Soulforge final : Film
{
    Measure Fit{Meadow::Outfit().Body};
    Script Lines{{{TEXT("Wake"), Wake}, {TEXT("First"), Lit[0]}, {TEXT("Second"), Lit[2]}, {TEXT("Great"), Lit[1]}, {TEXT("Awe"), Awe}, {TEXT("Heave"), Heave}, {TEXT("Blow"), Blow}, {TEXT("Rest"), Rest}}};
    Trek Trail;
    Caption Spoken[1] = {};
    Mesh Hall{false}, Shell{false}, Anvil{true}, Billet{true}, Hammer{true}, Coals[3] = {Mesh(false), Mesh(false), Mesh(false)}, Blaze[3] = {Mesh(false), Mesh(false), Mesh(false)}, Day{false}, Wave{false};
    UProceduralMeshComponent *Dust = nullptr, *Sparks = nullptr, *Great = nullptr, *Beds[3] = {}, *Fires[3] = {}, *Hot = nullptr, *Outside = nullptr;
    UMaterialInstanceDynamic *WaveLight = nullptr;
    UPointLightComponent *Lamps[3] = {}, *Strike = nullptr, *Rune = nullptr;

    const TCHAR *Sequence() const override { return TEXT("/Game/Scenes/S_Soulforge.S_Soulforge"); }
    bool Cue(const TMap<FName, double> &Written, const Trek &Walked) override
    {
        Trail = Walked;
        if (!Lines.Read(Written))
            return false;
        Spoken[0] = {Lines.Now(.9), Lines.Now(3.4), TEXT("No fire has burned here in a very long time.")};
        return true;
    }
    double Length() const override { return Lines.Now(Rest); }
    const TCHAR *Title() const override { return TEXT("THE SOULFORGE"); }
    double TitleAt() const override { return Lines.Now(Blow + .35); }
    TConstArrayView<Caption> Captions() const override { return Spoken; }
    void Cast(const Role &Part) override { Fit = Measure(Part.Now.Body); }

    // Walls, a door and a vault for the hall, which the page never shows.
    void Close(FRandomStream Pick)
    {
        const Finish Stone(Grain::Stone, 0x4b4350), Dark(Grain::Stone, 0x2a2632), Worn(Grain::Stone, 0x6a5f63), Iron(Grain::Iron, 0x2f2d38);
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
            Shell.Stem(Foot, Head, 3., 3., Finish(Grain::Wood, 0x4a3524), 8);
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
        {
            Temper::Embers(Coals[I], I, true);
            Temper::Flames(Blaze[I], I);
        }
        // A bar that was never finished lies on the anvil. One blow, and it glows.
        Anvil.Block({-3, -6, 7}, {31, 97, 5}, Finish(Grain::Iron, 0x3a3540));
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
        Score S(Length() + 3.4);
        // The boots are heard where the sequence puts them down.
        int Foot = 0;
        for (const double At : Trail.Footfalls())
            S.Step(At, .34, Foot % 2 ? .1 : -.1, true, 60 + Foot), ++Foot;
        S.Follow([this](double T) { return Lines.Now(T); }, [this](double T) { return Lines.Story(T); });
        // Wind in the door, steps on stone, and a room that answers them.
        S.Wind(0., Wake + 1., 120., 520., [](double T) { return .07 * (.7 + .3 * sin(T * 1.3)) * Ease(T, 0., .7) * (1. - Ease(T, 2.6, Wake + 1.)); }, -.2, .6, 6);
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
        S.Crackle(Lit[0], Rest + 2.4, .2, 13);
        S.Wind(Lit[0], Rest + 3., 70., 330., [](double T) { return .075 * (.8 + .2 * sin(T * 5.) * sin(T * 3.1)) * Ease(T, Lit[0], Lit[1] + .5) * (1. - Ease(T, Rest + .6, Rest + 3.)); }, 0., .3, 14);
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
            S.Strings(Note, {Blow + .02, Rest + 2.4, Level, .5 * sin(Note * 1.7), .1, 2.2, .7}, .55);
            if (Note > 44 && Note < 62)
                S.Horn(Note, {Blow + .04, Rest + 1., .09, .3 * sin(Note), .12, 1.6, .7});
        }
        S.Finish(Sound, 2.05);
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
            Beds[I] = Stage.Put(Coals[I], EPaint::Solid, false, There);
            Fires[I] = Stage.Put(Blaze[I], EPaint::Solid, false, There);
            double R;
            const V Mouth = Temper::Arch(I, R) + Home;
            Lamps[I] = Stage.Lamp(Mouth + V(-150., 0., -70.), I == 1 ? 2600. : 2000., FLinearColor(1.f, .36f, .1f), I == 1);
        }
        Mesh Blank(false);
        Dust = Stage.Put(Blank, EPaint::Smoke, false, Here);
        Sparks = Stage.Put(Blank, EPaint::Glow, false, Here);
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

    void Smokes(double T, const Shot &Out)
    {
        const V Sight = (Out.Camera.Target - Out.Camera.Eye).GetSafeNormal(), Flat = Sight.GetSafeNormal2D(), Side = (Up ^ Flat).GetSafeNormal(), High = (Sight ^ Side).GetSafeNormal();
        Mesh Puffs(false), Motes(false);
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
        Puffs.Apply(Dust, Dust->GetMaterial(0));
        Motes.Apply(Sparks, Sparks->GetMaterial(0));
    }

    void Dress(double Now, Shot &Out) override
    {
        const bool Alone = Now < 0.;
        const double T = Alone ? .4 : Lines.Story(Now);
        Actor &Hero = Out.Hero;
        const double Glare = Swell(T, Lit[1] - .02, Lit[1] + .3, Awe + .35, Awe + 1.35), Ward = Swell(T, Blow - .04, Blow + .16, Blow + .75, Blow + 1.6);
        Hero.Gale = .6;
        // The hand comes up before the face, wherever that is.
        Hero.Palm.Z += Fit.Taller;
        Hero.Wrist = FRotator(70., 0., -30.);
        Hero.Left.Open = .9 * FMath::Max(Glare, Ward);
        Hero.Left.Spread = .35 * Glare;
        if (Out.Cut == 3)
        {
            Out.Camera.Eye.Z += Fit.Face;
            Out.Camera.Target.Z += Fit.Face;
        }
        for (int I = 0; I < 3; ++I)
        {
            const double On = Alone ? 0. : Burn(I, T), Flicker = 1. + .09 * sin(T * 11. + I) + .06 * sin(T * 17.3 + 2. * I) + .05 * sin(T * 29. + I);
            Beds[I]->SetVisibility(On > .02);
            // They grow out of the coals.
            double R;
            const V Bed = Temper::Arch(I, R) - Up * 119.;
            const double High = FMath::Max(.02, FMath::Min(1.35, On));
            Fires[I]->SetVisibility(On > .02);
            Fires[I]->SetWorldTransform(FTransform(FQuat::Identity, District + Home + Bed - V(1., 1., High) * Bed, V(1., 1., High)));
            Lamps[I]->SetIntensity((I == 1 ? 62000. : 34000.) * On * Flicker);
        }
        const double Flash = T > Blow ? exp(-(T - Blow) * 4.6) : 0.;
        Hot->SetVisibility(T > Blow);
        Strike->SetIntensity(118000. * Flash + 3800. * Ease(T, Blow, Blow + .1));
        Rune->SetIntensity(1100. * (.8 + .2 * sin(T * 2.)) * Ease(T, 0., 1.));
        Great->SetWorldTransform(Temper::Raised(Lift(T)) * FTransform(District + Home));
        WaveLight->SetScalarParameterValue(TEXT("Reach"), T < Blow ? 0. : 10. * (1. - exp(-(T - Blow) * 2.)));
        WaveLight->SetScalarParameterValue(TEXT("Power"), T < Blow ? 0. : 1.3 * exp(-(T - Blow) * 1.7));
        WaveLight->SetScalarParameterValue(TEXT("BreezeSeconds"), Now);
        Outside->SetVisibility(Out.Cut == 1);
        Smokes(T, Out);
    }

};
} // namespace

static const Billing SoulforgeBilling(TEXT("Soulforge"), TEXT("The Soulforge is found"), TEXT("A door stands open under the hill."),
                                      []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<Soulforge, ESPMode::ThreadSafe>(); });
} // namespace Cinema

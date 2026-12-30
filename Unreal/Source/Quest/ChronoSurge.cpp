#include "Async/ParallelFor.h"
#include "Cinema.h"
#include "Components/PointLightComponent.h"
#include "ProceduralMeshComponent.h"
#include "QuestTerrainArt.h"
#include "Scenery.h"
#include "Score.h"
#include "Stormglass.h"

// A Chrono Surge. The hero closes a fist on a piece of Stormglass, and the hours
// that were in it run past them: the sun goes under, the stars turn, the moon
// crosses over and it is morning. Only the hero stands still.
// Quest works through those hours meanwhile, in ten seconds of its own.
// The hero faces +X. The night comes from yaw 140, and the morning goes there last.
namespace Cinema
{
namespace
{
namespace Terra = Meadow::Terra;
using Highland::Tone;
using Meadow::Grain;
using Terra::Blend;
constexpr double Tau = UE_DOUBLE_PI * 2.;
const V Up(0., 0., 1.);
constexpr double West = 140.;

// The story, in seconds. The marks of the sequence move it.
constexpr double Crush = 1.5, Run = 2., Noon = 5., Morning = 7.7, Open = 8.35, Rest = 10.4;

V Way(double Yaw, double Pitch = 0.) { return FRotator(Pitch, Yaw, 0.).Vector(); }
double Height(double X, double Y)
{
    const double Far = FMath::Sqrt(X * X + Y * Y), Fall = -.77 * X + .64 * Y;
    const double Rough = 10. * sin(.0061 * X + .7) * cos(.0071 * Y + 1.1) + 5. * sin(.013 * X - .012 * Y) + 1.5 * cos(.031 * Y + .023 * X);
    return Rough * FMath::SmoothStep(110., 460., Far) - 900. * FMath::SmoothStep(420., 5200., Fall) - 160. * FMath::SmoothStep(300., 2400., -Fall);
}
V Floor(double X, double Y, double Lift = 0.) { return V(X, Y, Height(X, Y) + Lift); }

// How far the hours have run, from zero at dusk to one in the morning. They start
// with a lurch, race, and are let go again.
double Hours(double T)
{
    const double U = FMath::Clamp((T - Run) / (Morning - Run), 0., 1.);
    return U * U * U * (U * (U * 6. - 15.) + 10.);
}

// What the sky looks like at one of those hours.
struct Hour
{
    double At;
    Tone High, Middle, Low, Cloud;
    double Stars;
};
Hour Now(double H)
{
    static const Hour All[] = {
        {0., Daylight(0x2c3f6e, .5f), Daylight(0x86709a, .62f), Daylight(0xffa05c, 1.15f), Daylight(0xe07a62, .85f), 0.},
        {.2, Daylight(0x131c3f, .3f), Daylight(0x2b3566, .34f), Daylight(0x7a4c6c, .42f), Daylight(0x4a3a62, .3f), .45},
        {.38, Daylight(0x0b1230, .2f), Daylight(0x16224a, .26f), Daylight(0x243a62, .32f), Daylight(0x2c3c62, .26f), 1.},
        {.66, Daylight(0x0b1433, .2f), Daylight(0x182850, .26f), Daylight(0x2b4468, .34f), Daylight(0x31456c, .27f), 1.},
        {.84, Daylight(0x2b4173, .4f), Daylight(0x6e6f9c, .5f), Daylight(0xd08f94, .72f), Daylight(0xb27c94, .6f), .35},
        {1., Daylight(0x5b8cc4, .66f), Daylight(0x9ec0dc, .84f), Daylight(0xffe0b4, 1.05f), Daylight(0xffd9b8, 1.05f), 0.}};
    int I = 0;
    while (I < UE_ARRAY_COUNT(All) - 2 && H > All[I + 1].At)
        ++I;
    const Hour &A = All[I], &B = All[I + 1];
    const double Part = FMath::SmoothStep(A.At, B.At, H);
    const float U = float(Part);
    return {H, Mix(A.High, B.High, U), Mix(A.Middle, B.Middle, U), Mix(A.Low, B.Low, U), Mix(A.Cloud, B.Cloud, U), FMath::Lerp(A.Stars, B.Stars, Part)};
}
// The sun goes down in the west, and the moon follows it there over the hero's head.
V Sun(double H) { return Way(West - 6. + 10. * H, 7. - 60. * H); }
V Moon(double H) { return Way(West - 62. + 96. * (H - .22), 9. + 34. * sin(UE_DOUBLE_PI * FMath::Clamp((H - .2) / .72, 0., 1.))); }

struct Surge final : Film
{
    static constexpr int Around = 97, Tall = 45, Ranges = 3, Long = 150, Deep = 15, Stars = 330;
    Measure Fit{Meadow::Outfit().Body};
    Script Lines{{{TEXT("Crush"), Crush}, {TEXT("Run"), Run}, {TEXT("Noon"), Noon}, {TEXT("Morning"), Morning}, {TEXT("Open"), Open}, {TEXT("Rest"), Rest}}};
    Mesh Earth{false}, Grass{false}, Rock{false}, Trees{false};
    // The far country keeps its shape while the light goes over it.
    struct Place
    {
        V At, Normal;
        float Grain;
    };
    TArray<Place> Hills[Ranges];
    TArray<Shard> Glass;
    UProceduralMeshComponent *Heaven = nullptr, *Country = nullptr, *Bits = nullptr, *Shine = nullptr, *Mist = nullptr, *Traces = nullptr;
    UMaterialInstanceDynamic *TraceLight = nullptr;
    UPointLightComponent *Heart = nullptr;

    const TCHAR *Sequence() const override { return TEXT("/Game/Scenes/S_ChronoSurge.S_ChronoSurge"); }
    bool Cue(const TMap<FName, double> &Written, const Trek &) override { return Lines.Read(Written); }
    double Length() const override { return Lines.Now(Rest); }
    bool Passing() const override { return true; }
    const TCHAR *Title() const override { return TEXT("CHRONO SURGE"); }
    double TitleAt() const override { return Lines.Now(Open - .1); }
    TConstArrayView<Caption> Captions() const override { return {}; }
    void Cast(const Role &Part) override { Fit = Measure(Part.Now.Body); }

    void Ground(FRandomStream Pick)
    {
        constexpr int Side = 170;
        const auto At = [](int I) {
            const double U = (I - Side / 2) / (Side * .5);
            return FMath::Sign(U) * (520. * FMath::Abs(U) + 7000. * FMath::Pow(FMath::Abs(U), 4.));
        };
        const Finish Dirt(Grain::Soil, 0x6a5b48), Low(Grain::Soil, 0x36553f), Straw(Grain::Soil, 0x8b8c56);
        Earth.Patch(Side, Side, [&](int I, int J) -> Mesh::PatchSample {
            const double X = At(I), Y = At(J), D = FMath::Clamp(FMath::Sqrt(X * X + Y * Y) * .012, 5., 90.);
            const V N(Height(X - D, Y) - Height(X + D, Y), Height(X, Y - D) - Height(X, Y + D), 2. * D);
            const double Fine = Highland::Broken(X * .06f, Y * .06f, 51, 4), Broad = Highland::Broken(X * .009f, Y * .009f, 57, 3);
            Finish Dye = Blend(Low, Straw, FMath::SmoothStep(.3, .75, Broad));
            Dye = Blend(Dye, Dirt, .85 * (1. - FMath::SmoothStep(50., 130., FMath::Sqrt(X * X + Y * Y) + 70. * (Fine - .5))));
            return {Floor(X, Y), N.GetSafeNormal(), Dye.Shade(.72 + .52 * Fine)};
        });
        for (int I = 0; I < 5200; ++I)
        {
            const double A = Pick.FRandRange(0., Tau), D = 60. + 780. * FMath::Pow(Pick.FRand(), .75), X = cos(A) * D, Y = sin(A) * D;
            if (D < Pick.FRandRange(60., 130.) || Pick.FRand() < .2 + .3 * sin(.013 * X + 1.) * sin(.016 * Y))
                continue;
            const Finish Dye = Blend(Finish(0x41624a, .93, 0., .03), Finish(0xa6a066, .93, 0., .04), .45 + .35 * sin(.011 * X + .009 * Y) + Pick.FRandRange(-.2, .2));
            Tuft(Grass, Floor(X, Y, -2.), Pick.FRandRange(14., 36.), Dye, I);
        }
        const Finish Stone(Grain::Rock, 0x77747a), Dark(Grain::Rock, 0x46464e);
        for (int I = 0; I < 26; ++I)
        {
            const double A = Pick.FRandRange(0., Tau), D = Pick.FRandRange(170., 1000.), Size = Pick.FRandRange(7., 34.) * (.7 + D / 900.);
            // Nothing between the lens and the hero.
            if (FMath::Abs(FMath::FindDeltaAngleDegrees(FMath::RadiansToDegrees(A), West - 180.)) < 26.)
                continue;
            Terra::Outcrop(Rock, Floor(cos(A) * D, sin(A) * D, -Size * .12), V(Size, Size * Pick.FRandRange(.8, 1.4), Size * Pick.FRandRange(.6, 1.2)), Blend(Stone, Dark, Pick.FRand()), .6);
        }
        for (const V &P : {V(-430., 90., 520.), V(-560., -20., 610.), V(80., 640., 560.), V(-20., 760., 480.)})
            Pine(Trees, Floor(P.X, P.Y, -10.), P.Z, int(P.X), .02, 20);
        for (int I = 0; I < 150; ++I)
        {
            const double A = West + Pick.FRandRange(-62., 62.), D = 1500. + 5200. * FMath::Square(Pick.FRand());
            const V P = Way(A) * D;
            Pine(Trees, Floor(P.X, P.Y, -10.), Pick.FRandRange(330., 560.), I, .05 + .3 * FMath::SmoothStep(900., 6000., D), D < 2400. ? 12 : 7);
        }
    }

    void Far()
    {
        for (int K = 0; K < Ranges; ++K)
        {
            const double Radius = 15000. + 9000. * K, Peak = 1150. + 1500. * K;
            const auto At = [&](double U, double W) {
                const double A = West - 80. + 160. * U, Crest = Peak * (.42 + .9 * Highland::Broken(float(U * (9. + 3. * K)), 3.f * K, 61 + K, 5, .56f));
                const double Worn = Highland::Ridges(float(U * 34.), float(W * 2.1), 71 + K, 4);
                const double Rise = -900. + (Crest + 900.) * FMath::Pow(W, 1.15) + 170. * (1. + K) * (Worn - .4) * W * (1. - W) * 2.;
                return Way(A) * (Radius + 2600. * W + 900. * (1. - Worn) * (1. - W)) + Up * Rise;
            };
            Hills[K].SetNum(Long * Deep);
            for (int J = 0; J < Deep; ++J)
                for (int I = 0; I < Long; ++I)
                {
                    const double U = double(I) / (Long - 1), W = double(J) / (Deep - 1), E = .003;
                    // Along to the left and then up, which points to the hero.
                    const V Along = At(U + E, W) - At(U - E, W), Rise = At(U, FMath::Min(1., W + .05)) - At(U, FMath::Max(0., W - .05));
                    V N = (Along ^ Rise).GetSafeNormal();
                    if ((N | Way(West)) > 0.)
                        N *= -1.;
                    Hills[K][J * Long + I] = {At(U, W), N, Highland::Broken(float(U * 90.), float(W * 7.), 83 + K, 3)};
                }
        }
        FRandomStream Pick(641);
        for (int I = 0; I < 64; ++I)
        {
            Shard P;
            const double A = Pick.FRandRange(0., Tau), High = Pick.FRandRange(-.35, 1.);
            P.Way = V(cos(A), sin(A), High).GetSafeNormal();
            P.Foot = V::ZeroVector;
            P.Long = I < 12 ? Pick.FRandRange(6., 11.) : Pick.FRandRange(1.6, 5.);
            P.Thick = P.Long * Pick.FRandRange(.13, .24);
            P.Turn = Pick.FRandRange(0., Tau);
            P.Born = Pick.FRand();
            P.Seed = I;
            Glass.Add(P);
        }
    }

    void Music()
    {
        Score S(Length() + 1.6);
        S.Follow([this](double T) { return Lines.Now(T); }, [this](double T) { return Lines.Story(T); });
        // A quiet evening. The glass hums in the hand.
        S.Wind(0., Run, 160., 900., [](double T) { return .08 * Ease(T, 0., .5) * (1. - Ease(T, Crush, Run)); }, 0., .3, 5);
        S.Bell(88., .25, .07, .1, 2.4);
        S.Choir(64., {.1, Crush, .06, -.2, .7, .1, 1.});
        S.Strings(40., {.1, Crush, .1, 0., .7, .1, .7}, .25);
        // The fist closes. For half a breath nothing is heard but the pieces.
        S.Crackle(Crush, Crush + .5, .6, 41);
        S.Drum(Crush + .02, .6, 44.);
        for (int I = 0; I < 9; ++I)
            S.Bell(83. + 12. * FMath::Frac(I * .618), Crush + .03 + .055 * I, .05, .8 * sin(I * 2.), 1.8);
        // The hours. A pulse that gets faster and faster, and slows again.
        double Beat = Run;
        for (int I = 0; Beat < Morning; ++I)
        {
            const double Fast = Swell(Beat, Run, Run + 2., Noon + .7, Morning);
            S.Drum(Beat, .2 + .16 * (I % 4 == 0), I % 4 == 0 ? 50. : 72.);
            const double Tune[] = {64., 71., 76., 80., 83., 80., 76., 71.};
            S.Harp(Tune[I % 8] + (I / 8 % 2 ? 2. : 0.), Beat, .13, .6 * sin(I * 1.3));
            Beat += FMath::Lerp(.34, .115, Fast);
        }
        S.Wind(Run, Morning + .5, 240., 2400., [](double T) { return .3 * Swell(T, Run, Noon - .6, Noon + .6, Morning + .4) * (.8 + .2 * sin(T * 21.)); }, .4, .5, 11);
        for (const auto &[Note, Level] : {TTuple<double, double>{40., .13}, {47., .1}, {52., .09}, {59., .08}})
            S.Strings(Note, {Run, Morning, Level, .4 * sin(Note), 1.6, .8, .8}, .4);
        S.Horn(52., {Run + .5, Noon, .11, -.2, .4, .5, .7});
        S.Horn(59., {Noon, Morning, .13, .1, .3, .6, .7});
        // Morning, and what is left of the glass blows away.
        for (const auto &[Note, Level] : {TTuple<double, double>{40., .1}, {52., .09}, {59., .08}, {64., .07}, {68., .07}, {76., .045}})
            S.Strings(Note, {Morning - .1, Rest + .6, Level, .5 * sin(Note * 1.7), .5, 1.6, .8}, .5);
        S.Choir(71., {Morning, Rest + .3, .05, .2, .6, 1.4, 1.});
        S.Horn(64., {Morning + .1, Rest, .1, -.1, .2, 1., .7});
        S.Bell(76., Morning, .1, 0., 3.4);
        S.Bell(88., Open + .1, .06, .3, 2.6);
        S.Finish(Sound, .92);
    }

    void Draft() override
    {
        const TFunction<void()> Work[] = {[this] { Music(); }, [this] { Ground(FRandomStream(631)); }, [this] { Far(); }};
        ParallelFor(UE_ARRAY_COUNT(Work), [&](int I) { Work[I](); }, EParallelForFlags::Unbalanced);
    }

    void Raise(Set &Stage) override
    {
        using EPaint = Set::EPaint;
        const auto Here = FTransform::Identity;
        Stage.Put(Earth, EPaint::Living, true, Here);
        Stage.Put(Grass, EPaint::Living, false, Here);
        Stage.Put(Rock, EPaint::Solid, true, Here);
        Stage.Put(Trees, EPaint::Living, false, Here);
        Mesh Blank(false);
        Heaven = Stage.Put(Blank, EPaint::Solid, false, Here);
        Country = Stage.Put(Blank, EPaint::Solid, false, Here);
        Bits = Stage.Put(Blank, EPaint::Solid, true, Here);
        Shine = Stage.Put(Blank, EPaint::Glow, false, Here);
        Mist = Stage.Put(Blank, EPaint::Smoke, false, Here);
        Traces = Stage.Put(Blank, EPaint::Trail, false, Here);
        TraceLight = Stage.Skin(Traces);
        TraceLight->SetScalarParameterValue(TEXT("Reach"), 1000.f);
        Heart = Stage.Lamp(Held(0.), 620., FLinearColor(.36f, .82f, 1.f), true);
    }

    // The left hand with the glass, before the chest. Later it opens beside it.
    V Held(double T) const
    {
        const V Up1(46., -15., 137. + .6 * Fit.Taller), Low(43., -21., 121. + .5 * Fit.Taller), Out(49., -25., 118. + .5 * Fit.Taller);
        const double Shut = Ease(T, Crush - .14, Crush + .1), Give = Ease(T, Open - .5, Open + .2);
        return FMath::Lerp(FMath::Lerp(Up1, Low, Shut), Out, Give) + Up * (.7 * sin(T * 1.9)) - V(1.8, 0., 0.) * Shiver(T);
    }
    // What it costs to hold on.
    static double Shiver(double T) { return Swell(T, Crush, Crush + .3, Morning - .8, Morning + .2) * sin(T * 47.) * .35; }
    void Hand(double T, Actor &Hero) const
    {
        const double Shut = Ease(T, Crush - .14, Crush + .04) * (1. - Ease(T, Open - .15, Open + .35)), Give = Ease(T, Open - .5, Open + .2);
        Hero.Palm = Held(T);
        Hero.Wrist = FRotator(FMath::Lerp(-38., -8., Give) - 6. * Shut, 0., FMath::Lerp(-24., -64., Give));
        Hero.Left.Pinch = .55 * (1. - Shut) * (1. - Give);
        Hero.Left.Cradle = .4 * (1. - Shut);
        Hero.Left.Fist = Shut;
        Hero.Left.Open = .75 * Ease(T, Open - .1, Open + .4);
    }

    void Heavens(double H, double Clouds) const
    {
        const Hour Light = Now(H);
        const V Down = Sun(H), Lit = Moon(H);
        const double Bright = Ease(H, .24, .36) * (1. - Ease(H, .78, .93)), Dusk = 1. - Ease(H, .1, .32);
        // Each row of the sky is worked out by itself, so the rows can be shared out.
        TArray<Mesh::PatchSample> All;
        All.SetNumUninitialized(Around * Tall);
        ParallelFor(Tall, [&](int J) {
            for (int I = 0; I < Around; ++I)
            {
                const double Rise = -7. + 84. * FMath::Pow(J / double(Tall - 1), 1.35), Yaw = West - 98. + 196. * I / (Around - 1);
                const V D = Way(Yaw, Rise);
                const float High = float(FMath::Clamp(Rise / 62., 0., 1.));
                Tone Dye = Mix(Mix(Light.Low, Light.Middle, Highland::Smooth(0.f, .3f, High)), Light.High, Highland::Smooth(.18f, .95f, High));
                // Warm around the sun and pale around the moon.
                Dye = Dye + Daylight(0xff8a3c, 1.f) * float(.9 * Dusk * exp(-(1. - (D | Down)) * 26.)) + Daylight(0x9fc0f0, 1.f) * float(.16 * Bright * exp(-(1. - (D | Lit)) * 60.));
                // The clouds run toward the hero, and they stretch as they come.
                const double Near = 1. / FMath::Max(.09, D.Z + .06);
                const float Mass = Highland::Broken(float(D.X * Near * .85 + Clouds), float(D.Y * Near * .85 - Clouds * .8), 91, 5, .54f);
                const float Thick = Highland::Smooth(.47f, .72f, Mass) * Highland::Smooth(.01f, .09f, float(D.Z)) * .85f;
                const Tone Edge = Light.Cloud * (1.f + .8f * Highland::Smooth(.72f, .5f, Mass)) + Daylight(0xaccaf5, 1.f) * float(.22 * Bright * exp(-(1. - (D | Lit)) * 24.));
                All[J * Around + I] = {D * 41000., -D, Shining(Mix(Dye, Edge, Thick), .3f)};
            }
        });
        Mesh Dome(false), Land(false);
        // Columns go to the left and rows up, so its face is turned in.
        Dome.Patch(Around, Tall, [&](int I, int J) { return All[J * Around + (Around - 1 - I)]; });
        Dome.Apply(Heaven, Heaven->GetMaterial(0));
        const V From = Dusk > .02 ? Down : H < .86 ? Lit : Way(West + 180., 16.);
        const Tone Beam = Dusk > .02 ? Daylight(0xffa468, float(.8 * Dusk)) : H < .86 ? Daylight(0x9cbcf0, float(.3 * Bright)) : Daylight(0xffd2a0, float(1.15 * Ease(H, .86, 1.)));
        for (int K = 0; K < Ranges; ++K)
        {
            const float Fog = .34f + .2f * K;
            Land.Patch(Long, Deep, [&](int I, int J) -> Mesh::PatchSample {
                const Place &P = Hills[K][J * Long + (Long - 1 - I)];
                const float Face = float(FMath::Max(0., P.Normal | From)), W = float(J) / (Deep - 1), Snow = Highland::Smooth(.62f, .82f, W + .3f * (P.Grain - .5f)) * (K ? 1.f : .25f);
                const Tone Skin = Mix(Tone{.1f, .13f, .16f}, Tone{.62f, .68f, .78f}, Snow) * (.75f + .5f * P.Grain);
                const Tone Seen = Skin * (Beam * (2.1f * Face) + Light.Middle * 1.1f);
                return {P.At, P.Normal, Shining(Mix(Seen, Mix(Light.Low, Light.Middle, .45f), FMath::Min(.93f, Fog + .42f * (1.f - W))), .4f)};
            });
        }
        Land.Apply(Country, Country->GetMaterial(0));
    }

    void Pieces(double T, const Shot &Out)
    {
        const V Eye = Out.Camera.Eye, Sight = (Out.Camera.Target - Eye).GetSafeNormal(), Side = (Up ^ Sight).GetSafeNormal(), High = (Sight ^ Side).GetSafeNormal();
        const double H = Hours(T), Gale = Swell(T, Run, Run + 1., Morning - .9, Morning + .1);
        Mesh Solid(false), Light(false), Fog(false), Arcs(false);
        const auto Dot = [&](V P, double Size, uint32 Dye, double Power) {
            if (Power > .004 && ((P - Eye) | Sight) > 12.)
                Light.Glow(P, Side * Size, High * Size, Finish(Dye, 1., 0., Power));
        };
        const V Heart1 = Held(T) + V(3., 0., 6.);
        const double Burst = T - Crush;
        if (Burst < 0.)
        {
            // Whole. It holds a storm, and that has been waiting.
            const Shard Kept{Held(T) - V(0., 0., 5.), V(.16, .12 * sin(T * 1.1), 1.), 22., 4.3, .6 * T, 0., 3};
            const double Eager = .5 + .5 * sin(T * 9.) * Ease(T, .4, Crush);
            Grown(Solid, Kept, 1., .5 + .7 * Eager);
            Dot(Heart1, 30., 0x58c8f0, .09 + .07 * Eager);
            Dot(Heart1 + Up * 6., 3., 0xe8fcff, .7);
        }
        else
        {
            // Every piece flies out, and hangs. The hours turn all of them around the
            // hero, and when time lets go they fall to dust.
            const double Flown = 1. - exp(-Burst * 7.), Turned = 5.2 * H, Gone = Ease(T, Morning - .1, Open + .5);
            for (const Shard &Whole : Glass)
            {
                const double Left = 1. - Ease(Gone, .6 * Whole.Born, .4 + .6 * Whole.Born);
                if (Left < .02)
                    continue;
                const FQuat Spin(Up, Turned * (.8 + .5 * Whole.Born));
                V P = Spin.RotateVector(Whole.Way * (34. + 78. * Whole.Born) * Flown);
                P = FMath::Lerp(Heart1, V(6., 0., 118.), FMath::Min(1., Burst * .8)) + P + Up * (6. * sin(Whole.Seed + T * 1.7) - 26. * Gone * Gone);
                Shard S = Whole;
                S.Foot = P;
                S.Way = FQuat(V(sin(Whole.Seed * 3.), cos(Whole.Seed * 5.), .3).GetSafeNormal(), Whole.Seed + .5 * T + 9. * H).RotateVector(Whole.Way);
                S.Long *= Left;
                S.Thick *= Left;
                Grown(Solid, S, 1., .7 + .5 * sin(T * 7. + Whole.Seed));
                Dot(P, 2.2 * Whole.Long * Left, 0x62d0f8, .05 + .05 * sin(T * 5. + Whole.Seed));
                // Fast ones draw a thread of light behind them.
                if (Whole.Seed < 26 && Gale > .05)
                {
                    V Last = P;
                    for (int K = 1; K <= 7; ++K)
                    {
                        const V Next = V(6., 0., P.Z) + FQuat(Up, -.075 * K * Gale).RotateVector((P - V(6., 0., P.Z)));
                        const V Edge = ((Next - Last) ^ Sight).GetSafeNormal();
                        Arcs.Ribbon(Last, Next, Edge * .34, Edge * .34, 0., 0., Finish(0x9fe6ff, 1., 0., 1.1 * Gale * (1. - K / 8.)));
                        Last = Next;
                    }
                }
            }
            // A ring runs out over the grass from the closed fist.
            if (Burst < 1.3 && !Gentle)
            {
                const double R = 900. * (1. - exp(-Burst * 2.6)), Left = FMath::Square(1. - Burst / 1.3);
                for (int I = 0; I < 72; ++I)
                {
                    const V A = Way(5. * I) * R, B = Way(5. * (I + 1)) * R;
                    const V P = Floor(A.X, A.Y, 9.), Q = Floor(B.X, B.Y, 9.);
                    Arcs.Ribbon(P, Q, Up * (3. + 13. * Left), Up * (3. + 13. * Left), 0., 0., Finish(0x74d8ff, 1., 0., .9 * Left));
                }
                Dot(Heart1, 60. + 240. * Burst, 0xbdf0ff, .55 * exp(-Burst * 5.));
            }
            // What is still in the fist shows between the fingers.
            const double Glowing = (1. - Ease(T, Morning, Open)) * (.8 + .2 * sin(T * 11.));
            Dot(Heart1, 15., 0x8fe6ff, .34 * Glowing);
            Dot(Heart1, 5., 0xf0fdff, .5 * Glowing);
        }
        // The dust of it leaves the open hand.
        FRandomStream Pick(655);
        for (int I = 0; I < 120; ++I)
        {
            const double Start = Open - .1 + 1.1 * Pick.FRand(), Life = Pick.FRandRange(1., 2.3), Age = T - Start, Wild = Pick.FRand(), A = Pick.FRandRange(0., Tau);
            if (Age <= 0. || Age > Life)
                continue;
            const V P = Held(Open + .2) + V(3., 0., 6.) + V(-22. * Age - 34. * Age * Age * Wild, 16. * Age + 40. * Age * Age * (.3 + Wild), 13. * Age + 20. * Age * Age * Wild) + V(cos(A), sin(A), .4) * (3. + 5. * Age);
            Dot(P, .8 + .7 * Wild, I % 3 ? 0x9fe8ff : 0xfff0d0, 1.4 * sin(UE_DOUBLE_PI * Age / Life));
        }
        // The stars go around one that stays, and draw longer lines the faster it goes.
        const double Seen = Now(H).Stars;
        if (Seen > .01)
        {
            const V Pole = Way(West - 22., 47.);
            FRandomStream Sow(661);
            const double Trace = .012 + .2 * Gale;
            for (int I = 0; I < Stars; ++I)
            {
                const double Off = 78. * FMath::Sqrt(Sow.FRand()), A = Sow.FRandRange(0., Tau), Mag = FMath::Pow(Sow.FRand(), 3.), Tint = Sow.FRand();
                V E, F;
                Pole.FindBestAxisVectors(E, F);
                const auto On = [&](double Turn) {
                    const double R = FMath::DegreesToRadians(Off);
                    return Pole * cos(R) + (E * cos(A + Turn) + F * sin(A + Turn)) * sin(R);
                };
                const double Turn = 2.4 * H;
                const V Star = On(Turn);
                const double Clear = Seen * Ease(Star.Z, .05, .2) * (.35 + .65 * Mag);
                if (Clear < .02 || (Star | Sight) < .3)
                    continue;
                const uint32 Dye = Tint < .2 ? 0xffd9b0 : Tint < .6 ? 0xe9f1ff : 0xb8d2ff;
                const int Parts = FMath::Clamp(int(Off * Trace * .22), 1, 5);
                V Last = Star * 39500.;
                for (int K = 1; K <= Parts; ++K)
                {
                    const V Next = On(Turn - Trace * K / Parts) * 39500., Edge = ((Next - Last) ^ Star).GetSafeNormal() * (22. + 40. * Mag);
                    Arcs.Ribbon(Last, Next, Edge, Edge, 0., 0., Finish(Dye, 1., 0., 1.5 * Clear * (1. - (K - 1.) / Parts)));
                    Last = Next;
                }
                Light.Glow(Star * 39400., Side * (75. + 120. * Mag), High * (75. + 120. * Mag), Finish(Dye, 1., 0., 1.6 * Clear));
            }
        }
        // The sun and the moon themselves.
        const V Down = Sun(H), Lit = Moon(H);
        const double Dusk = 1. - Ease(Down.Z, -.06, -.12), Bright = Ease(H, .22, .32) * (1. - Ease(H, .8, .95));
        if (Dusk < 1. && Down.Z > -.12)
        {
            Light.Glow(Down * 40000., Side * 1500., High * 1500., Finish(0xffd08a, 1., 0., 2.4 * (1. - Dusk)));
            Light.Glow(Down * 40000., Side * 6500., High * 5200., Finish(0xff7a34, 1., 0., .34 * (1. - Dusk)));
        }
        if (Bright > .01)
        {
            for (int K = 0; K < 26; ++K)
            {
                // It smears along its way when it goes fast.
                const V P = Moon(H - .0024 * K * Gale) * 38600.;
                Light.Glow(P, Side * 1050., High * 1050., Finish(0xe6eeff, 1., 0., (K ? .075 * (1. - K / 26.) : 1.7) * Bright));
            }
            Light.Glow(Lit * 38600., Side * 4300., High * 4300., Finish(0x86a8e8, 1., 0., .2 * Bright));
        }
        // Mist fills the valley at night. By morning it runs over the hill, past the boots.
        for (int I = 0; I < 46; ++I)
        {
            const double Seat = Pick.FRand(), Away = Pick.FRand(), Size = Pick.FRandRange(120., 300.), U = FMath::Frac(Seat + 2.1 * H + .03 * T);
            const V P = Way(West + 68. - 136. * U) * (420. + 2900. * Away);
            const double Thick = .17 * sin(UE_DOUBLE_PI * U) * (.25 + .75 * Ease(H, .2, .6)) * Ease((P - Eye).Size(), 1.1 * Size, 2.6 * Size);
            const Tone Dye = Mix(Now(H).Low, Now(H).Middle, .5f);
            Fog.Puff(Floor(P.X, P.Y, 30. + 120. * Away), Side * Size * (1.8 + 1.6 * Gale), High * Size * .42, FLinearColor(.12f + .7f * Dye.R, .13f + .7f * Dye.G, .15f + .7f * Dye.B), float(Thick), float(Seat * 9.));
        }
        Solid.Apply(Bits, Bits->GetMaterial(0));
        Light.Apply(Shine, Shine->GetMaterial(0));
        Fog.Apply(Mist, Mist->GetMaterial(0));
        Arcs.Apply(Traces, Traces->GetMaterial(0));
        TraceLight->SetScalarParameterValue(TEXT("BreezeSeconds"), float(T));
        Heart->SetWorldLocation(District + Heart1 + V(17., -6., 20.));
        Heart->SetIntensity(float((Burst < 0. ? 420. : 560. * (1. - Ease(T, Morning - .3, Open)) + (Gentle ? 0. : 2600. * exp(-Burst * 6.))) * (.9 + .1 * sin(T * 13.))));
    }

    void Dress(double Told, Shot &Out) override
    {
        const double T = Told < 0. ? .2 : Lines.Story(Told), H = Hours(T);
        Actor &Hero = Out.Hero;
        Hand(T, Hero);
        // The wind of all those hours goes through the cloak at once.
        Hero.Gale = .4 + 1.7 * Swell(T, Run, Run + .8, Morning - .7, Morning + .3);
        if (Out.Cut != 2)
        {
            Out.Camera.Eye.Z += .5 * Fit.Taller;
            Out.Camera.Target.Z += .6 * Fit.Taller;
        }
        Heavens(H, .035 * T + 5.5 * H);
        Pieces(T, Out);
    }

};
} // namespace

static const Billing SurgeBilling(TEXT("ChronoSurge"), TEXT("A Chrono Surge"), TEXT("The glass hums in your hand."),
                                  []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<Surge, ESPMode::ThreadSafe>(); });
} // namespace Cinema

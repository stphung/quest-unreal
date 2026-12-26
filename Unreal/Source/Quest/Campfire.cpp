#include "Async/ParallelFor.h"
#include "Cinema.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "QuestTerrainArt.h"
#include "Scenery.h"
#include "Score.h"

// The player comes back. The hero has kept a fire at the side of the road, and
// gets up from it. After a few hours that is all there is to see, one shot of
// three seconds. After a longer time the stars turn over them first, the fire
// burns down, and the day comes. The card with the numbers follows.
// The hero faces +X, with the fire before them. The day comes up behind their
// right shoulder, and the road runs by on the other side of the fire.
namespace Cinema
{
namespace
{
namespace Terra = Meadow::Terra;
using Terra::Blend;
constexpr double Tau = UE_DOUBLE_PI * 2.;
const V Up(0., 0., 1.);
const V Pit(98., -4., 0.); // The middle of the fire.

double Height(double X, double Y)
{
    const double Far = FMath::Sqrt(X * X + Y * Y);
    const double Rough = 9. * sin(.0062 * X + .8) * cos(.0071 * Y) + 5. * sin(.016 * X + .013 * Y) + 2. * cos(.031 * Y - .024 * X);
    // It falls away to the valley where the day comes from, and climbs behind the lens.
    const double Down = -.27 * X + .96 * Y;
    return Rough * FMath::SmoothStep(130., 520., Far) - 900. * FMath::SmoothStep(520., 5200., Down) + 260. * FMath::SmoothStep(420., 2600., -Down);
}
V Floor(double X, double Y, double Lift = 0.)
{
    return V(X, Y, Height(X, Y) + Lift);
}
double RoadAt(double X)
{
    return -330. - 46. * sin(X * .0031 + .5);
}

struct Campfire final : Film
{
    enum EHour { Dark, Morning, Hours };
    bool Long = false;
    // The story, in seconds. The short one has only its last part.
    double Close = 0., Day = 0., End = 3.3;
    Meadow::Figure Body{};
    Mesh Earth{false}, Grass{false}, Rock{false}, Trees{false}, Camp{true}, Coals{false}, Dome[Hours]{Mesh(false), Mesh(false)}, Country[Hours]{Mesh(false), Mesh(false)},
        Lights[Hours]{Mesh(false), Mesh(false)};
    UProceduralMeshComponent *Domes[Hours] = {}, *Lands[Hours] = {}, *Glows[Hours] = {}, *Fire = nullptr, *Embers = nullptr, *Smoke = nullptr;
    UMaterialInstanceDynamic *FireSkin = nullptr, *CoalSkin = nullptr;
    UPointLightComponent *FireLamp = nullptr;

    double Length() const override { return End; }
    bool Passing() const override { return true; }
    const TCHAR *Title() const override { return TEXT(""); }
    double TitleAt() const override { return 1.e6; }
    TConstArrayView<Caption> Captions() const override { return {}; }

    void Cast(const Role &Part) override
    {
        Body = Part.Now.Body;
        Long = Part.Away >= 4 * 3600;
        if (Long)
        {
            Close = 2.7;
            Day = 4.3;
            End = 7.7;
        }
    }

    void Ground(FRandomStream Pick)
    {
        constexpr int Side = 210;
        const auto At = [](int I) {
            const double U = (I - Side / 2) / (Side * .5);
            return FMath::Sign(U) * (560. * FMath::Abs(U) + 7600. * FMath::Pow(FMath::Abs(U), 4.));
        };
        const Finish Dirt(0x6f553c, .95, 0., .04), Clay(0x9a7a55, .95, 0., .04), Deep(0x35553a, .94, 0., .05), Sunny(0x7d8c4a, .94, 0., .06), Ash(0x4a4641, .96, 0., .04);
        Earth.Patch(Side, Side, [&](int I, int J) -> Mesh::PatchSample {
            const double X = At(I), Y = At(J), D = FMath::Clamp(FMath::Sqrt(X * X + Y * Y) * .012, 5., 90.);
            const V N(Height(X - D, Y) - Height(X + D, Y), Height(X, Y - D) - Height(X, Y + D), 2. * D);
            const double A = .5 + .22 * sin(.011 * X + .008 * Y) + .16 * cos(.027 * X - .019 * Y) + .12 * sin(.071 * X + .053 * Y);
            const double Fine = Highland::Broken(X * .06f, Y * .06f, 12, 4);
            Finish Dye = Blend(Deep, Sunny, A);
            const double Worn = 1. - FMath::SmoothStep(120., 235., FMath::Sqrt(FMath::Square(X - 60.) + Y * Y) + 34. * (Fine - .5) * 2.);
            const double Track = 1. - FMath::SmoothStep(46., 92., FMath::Abs(Y - RoadAt(X)) + 26. * (Fine - .5));
            Dye = Blend(Dye, Blend(Dirt, Clay, .3 + .6 * Fine), .94 * FMath::Max(Worn, Track));
            Dye = Blend(Dye, Ash, .85 * (1. - FMath::SmoothStep(24., 62., (V(X, Y, 0.) - Pit).Size2D() + 14. * (Fine - .5))));
            return {Floor(X, Y), N.GetSafeNormal(), Dye.Shade(.74 + .5 * Fine)};
        });
        for (int I = 0; I < 7600; ++I)
        {
            const bool Near = I % 3 != 0;
            const double X = Pick.FRandRange(Near ? -480. : -1300., Near ? 420. : 700.), Y = Pick.FRandRange(Near ? -420. : -520., Near ? 520. : 1700.);
            const double Bare = FMath::Sqrt(FMath::Square(X - 60.) + Y * Y);
            if (Bare < Pick.FRandRange(135., 230.) || FMath::Abs(Y - RoadAt(X)) < Pick.FRandRange(52., 100.) || Pick.FRand() < .3 + .3 * sin(.012 * X) * sin(.014 * Y))
                continue;
            const Finish Dye = Blend(Finish(0x3f6238, .93, 0., .05), Finish(0xa9a45a, .93, 0., .07), .4 + .35 * sin(.011 * X + .008 * Y) + Pick.FRandRange(-.2, .2));
            Tuft(Grass, Floor(X, Y, -2.), Pick.FRandRange(13., 34.), Dye, I);
        }
    }

    void Woods(FRandomStream Pick)
    {
        // Close dark ones frame the picture, and pale ones go down into the valley.
        const auto Tree = [&](double X, double Y, double S, double Mist, int Points) { Pine(Trees, Floor(X, Y, -10.), S, int(X * 3. + Y), Mist, Points); };
        for (const V &P : {V(-420., 210., 640.), V(-560., 330., 720.), V(-300., 430., 560.), V(-760., 160., 800.), V(330., 560., 610.), V(520., 430., 700.), V(610., 690., 760.)})
            Tree(P.X, P.Y, P.Z, .02, 24);
        for (int I = 0; I < 420; ++I)
        {
            const double A = FMath::DegreesToRadians(Pick.FRandRange(62., 205.)), D = 900. + 6200. * FMath::Square(Pick.FRand());
            // A gap that the sun looks through.
            if (FMath::Abs(FMath::RadiansToDegrees(A) - 118.) < 15. - 8. * D / 7000. && D < 5200.)
                continue;
            Tree(cos(A) * D, sin(A) * D, Pick.FRandRange(420., 720.), .06 + .42 * FMath::SmoothStep(900., 6000., D), D < 2200. ? 14 : 7);
        }
    }

    // What somebody needs who stays the night: stones around the fire, a pot
    // over it, a log, a pack and a blanket.
    void Things(FRandomStream Pick)
    {
        const Finish Stone(0x77736e, .92, 0., .04), Soot(0x2b2828, .95, 0., .03), Bark(0x4b3626, .95, 0., .04), Heart(0xb48a5a, .9, 0., .05), Char(0x17130f, .96, 0., .02),
            Iron(0x2f3033, .52, .7, .02), Leather(0x6a4325, .74, 0., .04), Strap(0x3a2417, .7, 0., .04), Wool(0x7c3030, .96, 0., .05), Stripe(0xc9a970, .96, 0., .05), Brass(0xd29a45, .4, .8, .04);
        for (int I = 0; I < 11; ++I)
        {
            const double A = Tau * (I + Pick.FRandRange(-.18, .18)) / 11., R = Pick.FRandRange(36., 41.);
            Terra::Outcrop(Rock, Pit + V(cos(A) * R, sin(A) * R, 3.), V(Pick.FRandRange(8., 11.5), Pick.FRandRange(7., 10.), Pick.FRandRange(7., 10.)), Blend(Stone, Soot, Pick.FRandRange(.15, .6)), 0.);
        }
        for (int I = 0; I < 7; ++I)
        {
            const double A = Tau * I / 7. + .3;
            const V Out(cos(A), sin(A), 0.);
            const V From = Pit + Out * 27. + Up * 3., To = Pit - Out * 3. + Up * (13. + 2. * (I % 3));
            Camp.Stem(From, FMath::Lerp(From, To, .55), 3.6, 3.3, I % 2 ? Bark : Char, 9);
            Camp.Stem(FMath::Lerp(From, To, .55), To, 3.3, 2.2, Char, 9);
        }
        // Three poles, a chain and a small pot.
        const V Top = Pit + V(-3., 5., 122.);
        for (int I = 0; I < 3; ++I)
        {
            const double A = Tau * I / 3. + 1.05;
            const V Foot = Pit + V(cos(A), sin(A), 0.) * 60.;
            Camp.Stem(Foot - Up * 4., Top + (Top - Foot).GetSafeNormal() * 11., 2.5, 1.7, Bark, 8);
        }
        Camp.Stem(Top - Up * 5., Top + Up * 1., 4.1, 4., Strap, 10);
        for (int I = 0; I < 9; ++I)
        {
            const V Link = Top - Up * (8. + 5.6 * I);
            Camp.Stem(Link, Link - Up * 5., 1.1, 1.1, Iron, 6);
        }
        const V Pot = Top - Up * 74.;
        Camp.Loft({{Pot - Up * 12., 5., 5.}, {Pot - Up * 9., 11.5, 11.5}, {Pot, 14.5, 14.5}, {Pot + Up * 7., 12.5, 12.5}, {Pot + Up * 9., 13.6, 13.6}, {Pot + Up * 10.2, 13.4, 13.4}}, Iron, 14);
        for (int S : {-1, 1})
            Camp.HornCurve(Pot + V(0., 12.5 * S, 8.), Pot + V(0., 13. * S, 22.), Pot + V(0., 0., 24.), 1., Iron);
        // Somebody cut wood for the night.
        const auto Log = [&](V A, V B, double R) {
            Camp.Stem(A, B, R, R * .94, Bark, 14);
            const V Way = (B - A).GetSafeNormal();
            Camp.Stem(B, B + Way * .7, R * .86, R * .82, Heart, 14);
            Camp.Stem(A - Way * .7, A, R * .84, R * .86, Heart, 14);
        };
        Log(V(-92., -96., 15.), V(-120., 62., 16.), 17.);
        for (int I = 0; I < 6; ++I)
            Log(V(150. + 8. * (I % 3) - 3. * (I / 3), 58. + 15. * (I % 3), 7. + 12. * (I / 3)), V(196. + 6. * (I % 3), 76. + 15. * (I % 3), 7. + 12. * (I / 3)), 6.6);
        // A rolled blanket on a pack.
        const V Pack(-84., 82., 0.);
        Camp.Loft({{Pack + Up * 0., 23., 18.}, {Pack + Up * 7., 27., 21.}, {Pack + Up * 25., 26., 20.}, {Pack + Up * 38., 20., 16.}, {Pack + Up * 42., 11., 9.}}, Leather, 16);
        for (int S : {-1, 1})
            Camp.Stem(Pack + V(11. * S, -21., 6.), Pack + V(11. * S, -19., 36.), 2., 2., Strap, 8);
        Camp.Stem(Pack + V(-33., 2., 50.), Pack + V(33., 2., 50.), 10.5, 10.5, Wool, 18);
        for (int S : {-1, 1})
        {
            Camp.Stem(Pack + V(22. * S, 2., 50.), Pack + V(26. * S, 2., 50.), 10.9, 10.9, Stripe, 18);
            Camp.Stem(Pack + V(11. * S, 2., 50.), Pack + V(14. * S, 2., 50.), 11.2, 11.2, Strap, 18);
            Camp.Oval(Pack + V(12.5 * S, -9.6, 50.), V(2.6, 1.4, 2.6), Brass, 10);
        }
        for (int I = 0; I < 26; ++I)
        {
            const double A = Pick.FRandRange(0., Tau), D = Pick.FRandRange(170., 900.), X = cos(A) * D, Y = sin(A) * D, S = Pick.FRandRange(6., 26.) * (1. + D / 900.);
            if (FMath::Abs(Y - RoadAt(X)) > 70. && (X < 150. || Y > 60.))
                Terra::Outcrop(Rock, Floor(X, Y, -S * .15), V(S, S * Pick.FRandRange(.8, 1.4), S * Pick.FRandRange(.5, .9)), Blend(Stone, Soot, Pick.FRandRange(0., .3)), .6);
        }
        // The hottest ones lie in the middle, and ash covers the others.
        for (int I = 0; I < 190; ++I)
        {
            const double A = Pick.FRandRange(0., Tau), Way = FMath::Sqrt(Pick.FRand()), D = 27. * Way, S = Pick.FRandRange(1.1, 2.9), Hot = FMath::Clamp(1.25 - Way - .55 * Pick.FRand(), 0., 1.);
            const V Place = Pit + V(cos(A) * D, sin(A) * D, 1.6 + 5.4 * (1. - Way) + Pick.FRandRange(-.6, .6)), Half(S, S * Pick.FRandRange(.6, 1.), S * Pick.FRandRange(.5, .9));
            if (Hot < .3)
                Camp.Oval(Place, Half, Blend(Char, Finish(0x6f6963, .97, 0., .02), Pick.FRand()), 7);
            else
                Coals.Oval(Place, Half, Blend(Finish(0x8f1c06, .9, 0., .3), Finish(0xff6a1c, .9, 0., 1.1), Hot), 7);
        }
    }

    void Overhead(EHour Hour, FRandomStream Pick)
    {
        Highland::Hour Air;
        const bool Night = Hour == Dark;
        const double Yaw = Night ? 135. : 118., Sun = FMath::DegreesToRadians(Night ? 60. : 118.);
        Air.Sun = {float(38000. * cos(Sun)), float(38000. * sin(Sun)), Night ? 24000.f : 6200.f};
        if (Night)
        {
            Air.Glare = {.10f, .15f, .27f};
            Air.Shade = {.012f, .022f, .05f};
            Air.High = Daylight(0x060c22, .5f);
            Air.Middle = Daylight(0x0f2050, .55f);
            Air.Low = Daylight(0x203a68, .5f);
            Air.Near = Daylight(0x2a4e80, .42f);
            Air.Core = Daylight(0x2f588c, .3f);
            Air.Warmth = .3f;
            Air.CloudLit = Daylight(0x2a3c6c, .4f);
            Air.CloudDark = Daylight(0x10183a, .4f);
            Air.Veil = Daylight(0x1a2c58, .34f);
            Air.Clouds = 0.f;
            Air.Haze = .7f;
        }
        else
        {
            Air.Glare = {2.1f, 1.5f, .95f};
            Air.Shade = {.24f, .42f, .62f};
            Air.High = Daylight(0x2c5cb8, .46f);
            Air.Middle = Daylight(0x86a0dc, .52f);
            Air.Low = Daylight(0xf4b08c, .62f);
            Air.Near = Daylight(0xffa25c, .82f);
            Air.Core = Daylight(0xffc67c, 1.05f);
            Air.CloudLit = Daylight(0xffae84, 1.f);
            Air.CloudDark = Daylight(0x6a68a4, .42f);
            Air.Veil = Daylight(0x8c96c4, .4f);
            Air.Clouds = .8f;
            Air.Haze = .55f;
        }
        Firmament(Dome[Hour], Air, Yaw, 1., Night ? .12f : .3f, Night ? 300 : 560, Night ? 70 : 120);
        Highland::Range Far;
        Far.Seed = 27;
        Far.Snow = .5f;
        Far.Wood = .2f;
        Far.From = 60.f;
        Far.To = 212.f;
        Far.Ground = -1500.f;
        Far.Columns = Night ? 420 : 760;
        Far.Rows = Night ? 36 : 60;
        Far.Foot = 15500.f;
        Far.Crest = 30000.f;
        Far.Rise = 1500.f;
        Far.Jag = 4600.f;
        Far.Peak = 5600.f;
        Far.Pass = 118.f;
        Far.Open = 15.f;
        Far.Deep = .72f;
        Highland::Range Close1 = Far;
        Close1.Seed = 41;
        Close1.Foot = 8200.f;
        Close1.Crest = 17500.f;
        Close1.Rise = 500.f;
        Close1.Jag = 2300.f;
        Close1.Peak = 3000.f;
        Close1.Open = 24.f;
        Close1.Deep = .9f;
        Close1.Wood = .5f;
        Close1.Snow = .16f;
        Mountains(Country[Hour], Far, Air);
        Mountains(Country[Hour], Close1, Air);
        const V Toward(cos(Sun), sin(Sun), 0.), Across(-sin(Sun), cos(Sun), 0.);
        if (Night)
        {
            for (int I = 0; I < 2200; ++I)
            {
                V N = V(Pick.FRandRange(-1., 1.), Pick.FRandRange(-1., 1.), Pick.FRandRange(-1., 1.)).GetSafeNormal(1.e-6, Up);
                const V Pole = V(.45, .35, .6).GetSafeNormal();
                if (I % 3 == 0)
                    N = (N - Pole * ((N | Pole) * .88)).GetSafeNormal(1.e-6, Up);
                const double Bright = FMath::Pow(Pick.FRand(), 3.2), Size = 34. + 88. * Bright;
                const V Wide = (N ^ V(.1, .2, 1.)).GetSafeNormal(1.e-6, V(0., 1., 0.)), High = N ^ Wide;
                Lights[Hour].Glow(N * 39000., Wide * Size, High * Size, Finish(I % 7 ? 0xd7e5ff : I % 2 ? 0xffd9b0 : 0x9fc0ff, 1., 0., .5 + 3. * Bright));
            }
            return;
        }
        const V Eye = Toward * 38000. + Up * 2500.;
        Lights[Hour].Glow(Eye, Across * 14000., Up * 6000., Finish(0xff9a50, 1., 0., .24));
        Lights[Hour].Glow(Eye, Across * 4600., Up * 3800., Finish(0xffb45c, 1., 0., .6));
        Lights[Hour].Glow(Eye, Across * 1000., Up * 1000., Finish(0xffcf7a, 1., 0., 9.));
    }

    void Music()
    {
        // The last sound may ring under the card.
        Score S(End + 3.2);
        const double From = Long ? Day : 0.;
        S.Crackle(0., End + 1.4, Long ? .2 : .16, 5);
        S.Wind(0., End + 3., 150., 720., [&](double T) { return .05 * (.6 + .4 * sin(T * 1.1)) * Ease(T, 0., .8) * (1. - Ease(T, End, End + 3.)); }, 0., .3, 4);
        if (Long)
        {
            // Crickets, an owl, and one long low chord under the stars.
            for (int I = 0; I < 2; ++I)
                S.Wind(0., Close + 1.4, 3900. + 500. * I, 4500. + 500. * I, [&](double T) {
                    return .05 * FMath::Square(FMath::Max(0., sin(T * (44. + 5. * I)))) * (sin(T * (5.1 + I) + I) > .1 ? 1. : .1) * (1. - Ease(T, Close - .4, Close + 1.2)) * Ease(T, 0., .6);
                }, I ? .6 : -.6, .1, 90 + I);
            for (const auto &[Note, Level] : {TTuple<double, double>{38, .11}, {45, .08}, {54, .05}})
                S.Strings(Note, {.1, Day - .1, Level, .3 * sin(Note), 1.2, 1.4}, .2);
            for (const auto &[Note, At] : {TTuple<double, double>{66, .8}, {69, 1.5}, {74, 2.2}, {73, 3.2}})
                S.Harp(Note, At, .06, .3 * sin(Note));
        }
        // The day: three notes up, as the hero gets to their feet.
        for (const auto &[Note, Level] : {TTuple<double, double>{38, .1}, {50, .08}, {57, .07}, {62, .06}, {66, .05}})
            S.Strings(Note, {From + .1, End + 2.2, Level, .4 * sin(Note * 1.7), .8, 2.}, .42);
        for (const auto &[Note, At, Until] : {TTuple<double, double, double>{69, .55, 1.05}, {74, 1.1, 1.62}, {78, 1.68, 3.7}})
            S.Flute(Note, {From + At, From + Until, .085, .15, .1, .4, .8});
        S.Horn(62, {From + 1.6, End + 1.4, .06, -.2, .3, 1.2});
        for (int I = 0; I < 5; ++I)
            S.Harp(TArray<double>{50, 57, 62, 66, 74}[I], From + 1.62 + .07 * I, .05, -.3 + .15 * I);
        for (const auto &[At, Level, Pan] : {TTuple<double, double, double>{.5, .035, .7}, {1.5, .028, -.6}, {2.4, .03, .4}, {3.5, .02, -.5}})
            S.Bird(From + At, Level, Pan, int(At * 100.) + 7);
        S.Step(From + 1.35, .2, .1, false, 3);
        S.Finish(Sound);
    }

    void Draft() override
    {
        const TFunction<void()> Work[] = {[this] { Music(); },
                                          [this] { Ground(FRandomStream(411)); },
                                          [this] { Woods(FRandomStream(412)); },
                                          [this] { Things(FRandomStream(413)); },
                                          [this] { if (Long) Overhead(Dark, FRandomStream(414)); },
                                          [this] { Overhead(Morning, FRandomStream(415)); }};
        ParallelFor(UE_ARRAY_COUNT(Work), [&](int I) { Work[I](); }, EParallelForFlags::Unbalanced);
    }

    void Raise(Set &Stage) override
    {
        using EPaint = Set::EPaint;
        const auto Here = FTransform::Identity;
        Stage.Put(Earth, EPaint::Living, true, Here);
        Stage.Put(Grass, EPaint::Living, false, Here);
        Stage.Put(Rock, EPaint::Solid, true, Here);
        Stage.Put(Camp, EPaint::Solid, true, Here);
        Stage.Put(Trees, EPaint::Living, false, Here);
        CoalSkin = Stage.Skin(Stage.Put(Coals, EPaint::Vision, false, Here));
        CoalSkin->SetScalarParameterValue(TEXT("Height"), 1000.f);
        CoalSkin->SetScalarParameterValue(TEXT("Dream"), 0.f);
        for (int I = 0; I < Hours; ++I)
        {
            if (I == Dark && !Long)
                continue;
            Domes[I] = Stage.Put(Dome[I], EPaint::Solid, false, Here);
            Lands[I] = Stage.Put(Country[I], EPaint::Solid, false, Here);
            Glows[I] = Stage.Put(Lights[I], EPaint::Glow, false, Here);
        }
        Mesh Blank(false);
        Fire = Stage.Put(Blank, EPaint::Flame, false, Here);
        FireSkin = Stage.Skin(Fire);
        Smoke = Stage.Put(Blank, EPaint::Smoke, false, Here);
        Embers = Stage.Put(Blank, EPaint::Glow, false, Here);
        FireLamp = Stage.Lamp(Pit + Up * 34., 900., FLinearColor(1.f, .46f, .15f), true);
    }

    // How high the fire burns.
    double Blaze(double T) const
    {
        return !Long ? .5 - .16 * Ease(T, 0., End) : 1. - .22 * Ease(T, 0., Close) - .62 * Ease(T, Close + .1, Day - .1);
    }

    void Flames(double T, const Shot &Out)
    {
        const V Sight = (Out.Camera.Target - Out.Camera.Eye).GetSafeNormal(), Flat = Sight.GetSafeNormal2D(), Wide = (Up ^ Flat).GetSafeNormal(), Tall = (Sight ^ Wide).GetSafeNormal();
        const double On = Blaze(T);
        Mesh M(false), Puffs(false), Motes(false);
        for (const auto &[Aside, Fore, High, Half] : {TTuple<double, double, double, double>{2., 12., 21., 14.}, {-12., 7., 17., 11.}, {13., 5., 18., 12.}, {0., 0., 34., 19.}, {-7., -8., 24., 13.}, {9., -9., 22., 12.}})
        {
            const double Reach = High * (.35 + .75 * On) * (1. + .1 * sin(T * 7. + Aside));
            M.Puff(Pit + Up * (7. + Reach) + Wide * Aside + Flat * Fore, Wide * (Half * (.6 + .4 * On)), Up * Reach, FLinearColor::White, FMath::Min(1., On * 1.7), Aside * .37 + Fore * .11);
        }
        M.Apply(Fire, Fire->GetMaterial(0));
        FireSkin->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
        // A thin line of smoke that leans with the wind, and more of it from a dying fire.
        FRandomStream Pick(71);
        for (int I = 0; I < 34; ++I)
        {
            const double Life = Pick.FRandRange(3., 5.), Key = Pick.FRandRange(0., 9.), U = FMath::Frac(T / Life + Pick.FRand());
            const double R = 7. + 46. * U, High = 52. + 330. * U;
            const V P = Pit + V(-60. * U * U + 9. * sin(U * 6. + Key), 95. * U * U + 7. * cos(U * 5. + Key), High);
            Puffs.Puff(P, Wide * R, Tall * R, FMath::Lerp(FLinearColor(.5f, .47f, .46f), FLinearColor(.6f, .62f, .68f), float(U)), (.2 - .1 * On) * FMath::SmoothStep(0., .14, U) * FMath::Square(1. - U), Key);
        }
        Puffs.Apply(Smoke, Smoke->GetMaterial(0));
        for (int I = 0; I < 46; ++I)
        {
            const double Life = Pick.FRandRange(1.1, 2.4), A = Pick.FRandRange(0., Tau), U = FMath::Frac(T / Life + Pick.FRand()), Mark = Pick.FRand();
            const V P = Pit + V(cos(A) * (9. + 13. * U) - 34. * U * U + 6. * sin(U * 9. + A), sin(A) * (9. + 13. * U) + 46. * U * U, 22. + (120. + 110. * Mark) * U);
            Motes.Glow(P, Wide * (.75 * (1. - .6 * U)), Tall * (.75 * (1. - .6 * U)), Finish(I % 3 ? 0xff8a2c : 0xffc470, 1., 0., 2.6 * On * sin(UE_DOUBLE_PI * FMath::Sqrt(U)) * (.7 + .3 * sin(T * 19. + A))));
        }
        const bool Sunlit = T >= Day;
        for (int I = 0; I < 60 && Sunlit; ++I)
        {
            const V P(Pick.FRandRange(-260., 190.), Pick.FRandRange(-190., 330.), Pick.FRandRange(14., 210.));
            const double A = Pick.FRandRange(0., Tau);
            Motes.Glow(P + V(26. * sin(.5 * T + A), 20. * sin(.4 * T + 2. * A), 9. * sin(.8 * T + 3. * A)), Wide * .8, Tall * .8, Finish(0xffdca0, 1., 0., .7 * (.5 + .5 * sin(1.6 * T + A))));
        }
        Motes.Apply(Embers, Embers->GetMaterial(0));
    }

    static double Ring(double T, double At, double Beat, double Calm)
    {
        return T < At ? 0. : exp(-(T - At) * Calm) * sin((T - At) * Beat);
    }

    void Move(double T, Actor &Hero) const
    {
        const Measure Size(Body);
        Hero.Feet = V::ZeroVector;
        Hero.Heading = 0.;
        Hero.Stow = 1.;
        Hero.LeftHip = true;
        Hero.Gather = .45;
        Hero.Open = .5;
        const V Warm = Pit + V(-39., -9., 66.), Leg(33., -20. + 3. * (1. - Size.Broad), 74. - 8. * (1. - Size.Broad));
        if (Long && T < Day)
        {
            // Half asleep by the fire. The head sinks, and jerks up again.
            const double Doze = Ease(T, .2, 1.55) - Ease(T, 1.62, 1.8), Tend = Ease(T, 1.95, 2.6);
            Hero.Kneel = 1.;
            Hero.Lean = 12. + 6. * Doze + 4. * Tend - 3. * Ring(T, 1.62, 10., 4.);
            Hero.Nod = 14. + 17. * Doze - 5. * Tend - 4. * Ring(T, 1.64, 9., 4.);
            Hero.Tip = 6. * Doze;
            Hero.Look = -4. * Doze;
            Hero.Breath = .7 * sin(T * 2.3) + .5 * Swell(T, 1.6, 1.8, 1.9, 2.4);
            Hero.Shrug = 1. - 2.5 * Doze + 2.4 * Ring(T, 1.62, 9., 4.);
            Hero.Lids = FMath::Max(.97 * Ease(T, .5, 1.2) * (1. - Ease(T, 1.6, 1.7)), .9 * Swell(T, 2.1, 2.16, 2.2, 2.32));
            Hero.Sway = V(-2. * Doze + 4. * Tend, 1.5 * sin(T * 1.2), -2.5 * Doze);
            Hero.Reach = 1.;
            Hero.Palm = FMath::Lerp(Leg, Warm, Tend) + Up * (1.4 * sin(T * 2.3));
            Hero.Wrist = FRotator(FMath::Lerp(55., 12., Tend), 0., 0.);
            Hero.Eyes = FVector2D(0., -.6);
            return;
        }
        const double S = T - Day;
        // Once more the hands to the fire, a look up, and then the push off the knee.
        const double Lift = Ease(S, .15, .85), Load = Swell(S, .55, 1., 1.15, 1.75), Rise = Ease(S, .95, 2.05), Stand = Ease(S, 1.75, 2.6);
        Hero.Kneel = 1. - Rise;
        Hero.Gather = .45 + .1 * Rise;
        Hero.Lean = 13. * (1. - Rise) + 15. * Load - 3.4 * Swell(S, 1.8, 2.4, 2.6, 3.4) - 1.5 * Ring(S, 2., 6., 2.6);
        Hero.Nod = 15. * (1. - Lift) + 9. * Load - 6. * Stand;
        // Over to where the day comes from, and back to the road.
        Hero.Look = 20. * Swell(S, .2, .9, 1.1, 1.6) + 26. * Swell(S, 2., 2.7, 3.6, 5.2);
        Hero.Tip = -2.5 * Swell(S, 2., 2.7, 3.6, 5.2);
        Hero.Breath = .5 * sin(T * 1.9) * (1. - Lift) - .6 * Load + 1.25 * Swell(S, 1.7, 2.6, 2.8, 3.9) + .35 * sin(T * 1.6) * Ease(S, 3.4, 4.6);
        Hero.Shrug = 3.2 * Load + 1.6 * Swell(S, 1.7, 2.5, 2.7, 3.6) - 2.6 * Ease(S, 2.8, 3.8);
        Hero.Twist = 5. * Load - 4. * Stand + 1.4 * sin(T * .9) * Stand;
        Hero.Bank = -3. * Load + 1.6 * sin(T * .8) * Stand;
        Hero.Sway = V(9. * Load - 2. * Stand, 2. * Load + 2.4 * sin(T * .8) * Stand, -2.5 * Load + .7 * sin(T * 1.6) * Stand);
        Hero.Lids = FMath::Max(.9 * Swell(S, .42, .48, .52, .62), .5 * Swell(S, 2.2, 2.5, 3.2, 3.6));
        Hero.Eyes = FVector2D(.4 * Swell(S, .2, .7, 1., 1.5) + .4 * Stand, -.5 * (1. - Lift));
        const double Knee = Ease(S, .45, .85), Off = Ease(S, 1.6, 2.2);
        Hero.Reach = 1. - Off;
        Hero.Palm = FMath::Lerp(Warm + Up * (1.2 * sin(T * 2.)), Leg + V(-10. * Rise, 0., 27. * Rise), Knee);
        Hero.Wrist = FRotator(FMath::Lerp(12., 60., Knee), 0., 0.);
    }

    void Play(double Now, Shot &Out) override
    {
        const double T = FMath::Max(0., Now);
        const Measure Size(Body);
        Lens &Cam = Out.Camera;
        Mood &Light = Out.Light;
        Move(T, Out.Hero);
        const double Sway = .8 * sin(T * .9) + .5 * sin(T * 1.7);
        EHour Hour = Morning;
        if (Long && T < Close)
        {
            // Low by the fire, with the whole sky over them.
            Out.Cut = 1;
            Hour = Dark;
            const double S = Ease(T, -1., Close + .4);
            Cam.Eye = V(372. - 26. * S, -196. + 18. * S, 40. + 5. * S + .3 * Sway);
            Cam.Target = V(16., 4., 128. - 6. * S);
            Cam.View = 58.;
            Cam.Focus = 380.;
            Cam.Stop = 5.;
        }
        else if (Long && T < Day)
        {
            // The fire burns down, and the colour of the light says what hour it is.
            Out.Cut = 2;
            const double S = (T - Close) / (Day - Close);
            Cam.Eye = V(200. - 7. * S, -112. + 8. * S, 84. - 3. * S);
            Cam.Target = V(80., -4., 24. + 3. * S);
            Cam.View = 46.;
            Cam.Focus = 158.;
            Cam.Stop = 3.4;
        }
        else
        {
            Out.Cut = 3;
            const double S = T - Day, Go = Ease(S, -.5, 3.6), Hold = FMath::Max(0., S - 3.);
            // Up with the hero, and a little back from them.
            Cam.Eye = V(262. + 30. * Go, -262. - 34. * Go, 78. + 50. * Go + .3 * Sway + 1.2 * sin(Hold * .4));
            // The hero ends on the left, because the card comes on the right.
            const double Aside = 74. * Ease(S, .6, 3.8);
            Cam.Target = V(28. - .76 * Aside, 10. - 4. * Go - .65 * Aside, 104. + (44. + .5 * Size.Taller) * Go);
            Cam.View = 52.;
            Cam.Focus = 372.;
            Cam.Stop = 4.5;
        }
        const double On = Blaze(T), Dawn = Out.Cut == 2 ? Ease(T, Close + .25, Day - .2) : Hour == Morning ? 1. : 0.;
        // The moon, and then the low sun on the other side.
        Light.SunYaw = Out.Cut == 2 ? 298. : Hour == Dark ? 250. : 298.;
        Light.SunPitch = Hour == Dark ? -38. : -11. - 4. * Ease(T - Day, 0., 4.);
        Light.Sun = Hour == Dark ? 1.5 : 7.4 * Dawn;
        Light.SunTint = Hour == Dark ? FLinearColor(.42f, .6f, 1.f) : FLinearColor(1.f, .7f, .42f);
        Light.Sky = FMath::Lerp(Out.Cut == 2 ? .1 : .8, 1.1, Dawn);
        Light.Air = FMath::Lerp(FLinearColor(.03f, .055f, .12f), FLinearColor(.5f, .38f, .34f), float(Dawn));
        Light.Veil = 1800.;
        Light.Density = .05;
        Light.Haze = .24;
        Light.Face = FMath::Lerp(.14, .8, Dawn);
        Light.Fill = FMath::Lerp(.25, 1., Dawn);
        Light.Rim = FMath::Lerp(1.4, 3.4, Dawn);
        Light.RimTint = FMath::Lerp(FLinearColor(.5f, .7f, 1.f), FLinearColor(1.f, .78f, .5f), float(Dawn));
        Light.Bounce = 0.;
        Light.Shadows = 2600.;
        Light.Bloom = .42;
        Out.Sky = 1 + Hour;
        Out.Dark = FMath::Max(1. - Ease(T, 0., .4), Long ? Swell(T, Close - .16, Close - .01, Close + .01, Close + .2) + Swell(T, Day - .14, Day - .01, Day + .02, Day + .3) : 0.);
        for (int I = 0; I < Hours; ++I)
            for (auto *Part : {Domes[I], Lands[I], Glows[I]})
                if (Part)
                    Part->SetVisibility(I == Hour);
        if (Glows[Dark])
            Glows[Dark]->SetWorldRotation(FQuat(V(-.5, .45, .74).GetSafeNormal(), FMath::DegreesToRadians(17. * T)));
        const double Flicker = 1. + .1 * sin(T * 11.) + .07 * sin(T * 17.3) + .05 * sin(T * 29.);
        FireLamp->SetIntensity((900. + 5200. * On) * Flicker);
        // Between the logs and the pot, where neither ever covers it.
        FireLamp->SetWorldLocation(District + Pit + V(2.4 * sin(T * 9.), 2. * sin(T * 12.7), 26. + 1.2 * sin(T * 15.)));
        CoalSkin->SetScalarParameterValue(TEXT("Lamps"), .5 + .5 * On + .12 * sin(T * 2.6));
        Flames(T, Out);
    }
};
} // namespace

static const Billing ReturnBilling(TEXT("Return"), TEXT("Back on the road"), TEXT("The fire is still burning."),
                                   []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<Campfire, ESPMode::ThreadSafe>(); });
} // namespace Cinema

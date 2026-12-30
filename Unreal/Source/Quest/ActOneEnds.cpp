#include "Cinema.h"
#include "Async/ParallelFor.h"
#include "Components/PointLightComponent.h"
#include "HavenLand.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Preferences.h"
#include "Scenery.h"
#include "Score.h"

// Everything is ready for the end of Act I. In the evening the hero comes home to
// the clearing where the Haven was found, and by now all of it stands. The threads
// of the 28 finished patterns come out of the land, rush past the hero, and draw a
// hull of light in the sky over the roofs. There the scene stops and asks whether
// to watch the departure.
//
// The hull is that of Vessel.cpp: the same curves, and one thread for each of its
// 28 planks. Nothing here says where a ship might go.
namespace Cinema
{
namespace
{
using namespace Vale;

constexpr double Turn = 2.7, Wide1 = 4.9, Whole = 8.1, Asked = 8.8;
constexpr int Threads = 28, Planks = Threads / 2;
// Of the hull, in cm for each meter of the ship.
constexpr double Size = 124.;

struct EndCues
{
    TArray<double> Steps, Passes, Lands; // In the story.
};

// The tune is the one that the flute played when the Haven was found.
void EndScore(TArray<int16> &Out, const Script &Lines, double Seconds, const EndCues &Cue)
{
    Score S(Seconds);
    S.Follow([&Lines](double T) { return Lines.Now(T); }, [&Lines](double T) { return Lines.Story(T); });
    S.Wind(0., Seconds, 170., 760., [&](double T) { return .05 * (.6 + .26 * sin(T * .83) + .14 * sin(T * 2.1 + 1.)) * Ease(T, 0., 1.) * (1. - Ease(T, Seconds - 3., Seconds)); }, 0., .2, 3);
    S.Crackle(0., Seconds, .05, 91);
    for (int I = 0; I < Cue.Steps.Num(); ++I)
        S.Step(Cue.Steps[I], .26 * (I % 2 ? .86 : 1.), I % 2 ? .1 : -.1, false, I);
    S.Strings(38, {0., 5.2, .1, -.2, .8, 1.}, .2);
    S.Strings(45, {.3, 5.2, .06, .2, .8, 1.}, .25);
    // Each thread is a breath of air and a plucked note, higher every time.
    constexpr int Scale[] = {62, 64, 66, 69, 71, 74, 76, 78, 81, 83, 86, 88, 90, 93};
    for (int I = 0; I < Cue.Passes.Num(); ++I)
    {
        const double At = Cue.Passes[I], Pan = I % 2 ? .75 : -.75;
        S.Wind(At - .45, At + .5, 320. + 40. * I, 2600. + 120. * I, [&](double T) { return .062 * exp(-FMath::Square((T - At) / .13)); }, Pan, .3, 200 + I);
        S.Harp(Scale[I / 2], At, .034, .6 * Pan);
    }
    for (int I = 0; I < Cue.Lands.Num(); I += 2)
        S.Bell(Scale[I / 2] + 12, Cue.Lands[I], .014 + .0006 * I, .5 * sin(I * 1.3), 2.4);
    struct Chord
    {
        double From, Until, Size;
        TArray<double> Notes;
    };
    const TArray<Chord> Song = {{Turn - .4, Wide1 - .1, .42, {43, 50, 57, 62, 66}},
                                {Wide1 - .2, 6.3, .62, {31, 43, 50, 59, 62, 67}},
                                {6.2, Whole - .05, .85, {33, 45, 52, 57, 61, 64, 69}},
                                {Whole - .1, 12.5, 1.15, {26, 38, 45, 50, 57, 62, 66, 69, 74}}};
    for (const Chord &C : Song)
        for (const double Note : C.Notes)
        {
            S.Strings(Note, {C.From, C.Until, C.Size * (Note < 45 ? .115 : .06), .6 * sin(Note * 1.7), C.Size > 1. ? .14 : .4, .8}, .3 + .35 * C.Size);
            if (Note > 48 && C.Size > .6)
                S.Choir(Note, {C.From, C.Until, .042 * C.Size, .5 * sin(Note * 2.3), .4, .9, .9});
            if (Note < 60 && C.Size > .8)
                S.Horn(Note, {C.From, C.Until, .07 * C.Size, .3 * sin(Note), .25, .7});
        }
    auto Tune = [&](std::initializer_list<TTuple<double, double, double>> Notes, double Level) {
        for (const auto &[Note, From, Until] : Notes)
        {
            S.Horn(Note - 12, {From, Until, .16 * Level, -.15, .09, .5});
            S.Strings(Note, {From, Until, .085 * Level, .2, .12, .5}, .8);
            S.Strings(Note + 12, {From, Until, .04 * Level, -.3, .16, .5}, .8);
        }
    };
    S.Flute(69, {.5, 1.5, .06, .1, .12, .4, .9});
    S.Flute(74, {1.55, 2.6, .065, .1, .12, .5, .9});
    Tune({{69, 5.3, 6.2}, {74, 6.25, 6.95}, {76, 7., 7.35}, {78, 7.4, 9.}}, .9);
    S.Wind(Turn - .3, Whole, 600., 5200., [&](double T) { return .05 * Swell(T, Turn - .3, Turn + 1.6, Whole - .5, Whole); }, 0., .5, 51);
    S.Drum(Whole, .5, 41.);
    S.Drum(Whole + .02, .34, 62.);
    for (int I = 0; I < 12; ++I)
        S.Harp(TArray<double>{50, 57, 62, 66, 69, 74, 78, 81, 86, 90, 93, 98}[I], Whole - .55 + .05 * I, .034 + .002 * I, -.6 + .1 * I);
    S.Bell(74, Whole, .06, 0., 4.4);
    // It waits for an answer, with a little light in it.
    for (const auto &[Note, Level] : {TTuple<double, double>{38, .07}, {45, .05}, {57, .035}, {62, .03}, {69, .022}})
    {
        S.Strings(Note, {11.6, Seconds - 1., Level, .5 * sin(Note), 1.6, 5.}, .22);
        S.Choir(Note + 12, {12.4, Seconds - 1., Level * .4, -.5 * sin(Note), 2., 5., .95});
    }
    for (int I = 0; I < 26; ++I)
        S.Harp(TArray<double>{74, 69, 78, 76, 69, 81, 74, 66}[I % 8], 11.4 + .74 * I, .026 * (1. - I / 30.), .6 * sin(I * 1.7));
    S.Finish(Out, 1.2);
}

struct ActOneEnds final : Film, HavenLand
{
    struct Strand
    {
        TArray<V> P;       // Places along it, from the wood to the bow.
        TArray<double> D;  // Centimeters up to each.
        double Joins = 0.; // Where the hull begins.
        double Sets = 0.;  // The second it sets out, and the one it reaches the hull.
        double Lands = 0., Passes = 0.;
        int Side1 = 1, Plank = 0;
    } Line[Threads];
    static constexpr double Fast = 2300., Lay = 1.55, Streak = 1500.;

    Mesh Dome{false}, Country{false}, Lights{false}, Haze{false};
    UProceduralMeshComponent *Weave = nullptr, *Motes = nullptr, *Fire = nullptr, *Smoke = nullptr, *Drift = nullptr, *Trees = nullptr;
    UMaterialInstanceDynamic *WeaveLight = nullptr, *FireSkin = nullptr, *RingLight = nullptr, *MarkLight = nullptr;
    TArray<Mesh> Moving;
    TArray<UMaterialInstanceDynamic *> RoomSkin;
    UPointLightComponent *HearthLamp = nullptr, *Passing1 = nullptr, *Glow1 = nullptr, *HullLamp[3] = {}, *RoomLamp[3] = {};

    Measure Fit{Meadow::Figure()};
    TArray<double> Footfalls; // In the story.
    Script Lines{{{TEXT("Turn"), Turn}, {TEXT("Wide"), Wide1}, {TEXT("Whole"), Whole}, {TEXT("Asked"), Asked}}};
    TArray<Caption> Spoken;

    const TCHAR *Sequence() const override { return TEXT("/Game/Scenes/S_ActOneEnds.S_ActOneEnds"); }
    bool Cue(const TMap<FName, double> &Written, const Trek &Way) override
    {
        if (!Lines.Read(Written))
            return false;
        for (const Caption &Words : {Caption{.7, 4.5, TEXT("Twenty-eight patterns are finished.")}, {5.2, 8.2, TEXT("Now the threads make something of their own.")}})
            Spoken.Add({Lines.Now(Words.From), Lines.Now(Words.To), Words.Text});
        for (const double At : Way.Footfalls())
            Footfalls.Add(Lines.Story(At));
        return true;
    }
    void Cast(const Role &Who) override { Fit = Measure(Who.Now.Body); }
    // It carries the question, so nobody goes without it.
    bool Calm() const override { return true; }
    double Length() const override { return Lines.Now(Asked); }
    const TCHAR *Title() const override { return TEXT("THE VESSEL"); }
    double TitleAt() const override { return Lines.Now(Whole - .2); }
    TConstArrayView<Caption> Captions() const override { return Spoken; }
    const Question *Ask() const override
    {
        static constexpr Question Only{TEXT("See how Act I ends. You can also watch it later from Journey."), TEXT("Watch now"), TEXT("Later"), TEXT("Departure")};
        return &Only;
    }

    // The hull. U runs from stern to bow and W from the keel up, as in Vessel.cpp.
    static V Bow() { return V(-.30, .95, .045).GetSafeNormal(); }
    static V Hull(double U, double W, int Which)
    {
        const double X = U * 12. - 5.6, Beam = FMath::Pow(FMath::Max(0., sin(U * UE_DOUBLE_PI)), .68);
        const double Low = -1.73 + 1.5 * FMath::Pow(1. - U, 3.) + 3.73 * FMath::Pow(U, 5.), High = .26 + .87 * FMath::Pow(1. - U, 3.) + 2.07 * FMath::Pow(U, 5.);
        const double Out = 1.65 * Beam * FMath::Pow(FMath::Max(0., W), .54);
        return Ship(X, FMath::Lerp(Low, High, W), Which * Out);
    }
    // Forward, up and sideways on the ship, in meters.
    static V Ship(double X, double Y, double Z)
    {
        const V Along = Bow(), Over = (Along ^ Up).GetSafeNormal(), Rise = Over ^ Along;
        return V(3400., -40., 1710.) + (Along * X + Rise * Y + Over * Z) * Size;
    }
    static V Afloat(double T) { return Up * (13. * sin(.7 * T)) + Side * (7. * sin(.43 * T + 1.)); }

    void Paths(FRandomStream Pick)
    {
        for (int I = 0; I < Threads; ++I)
        {
            Strand &L = Line[I];
            L.Side1 = I % 2 ? 1 : -1;
            L.Plank = I / 2;
            const double W = (L.Plank + .45) / Planks, Lane = L.Side1 * (105. + 400. * Pick.FRand()), High = 60. + 230. * Pick.FRand();
            // One of the first comes so low over the path that the hero has to duck.
            const bool Low = I == 5;
            const V Joint = Hull(0., W, L.Side1);
            TArray<V> K;
            K.Add(V(-4700. - 900. * Pick.FRand(), Lane * 3.4, 240. + 300. * Pick.FRand()));
            K.Add(V(-2300., Lane * 1.5, High + 60.));
            K.Add(V(-1050., Low ? 6. : Lane, Low ? 214. + Fit.Taller : High));
            K.Add(V(150., Lane * 1.5 + 60., High + 230.));
            K.Add(V(1100., -760. + 420. * Pick.FRand(), 830. + 240. * Pick.FRand()));
            K.Add(Joint - Bow() * 620. - Up * (120. - 14. * L.Plank));
            K.Add(Joint);
            K.Insert(K[0] * 2. - K[1], 0);
            K.Add(Hull(.1, W, L.Side1));
            for (int J = 1; J + 2 < K.Num(); ++J)
            {
                const int Steps = FMath::Max(4, int((K[J + 1] - K[J]).Size() / 62.));
                for (int S = 0; S < Steps; ++S)
                {
                    const double T = S / double(Steps);
                    L.P.Add((K[J] * 2. + (K[J + 1] - K[J - 1]) * T + (K[J - 1] * 2. - K[J] * 5. + K[J + 1] * 4. - K[J + 2]) * T * T + (K[J] * 3. - K[J - 1] - K[J + 1] * 3. + K[J + 2]) * T * T * T) * .5);
                }
            }
            const int Before = L.P.Num();
            for (int S = 0; S <= 46; ++S)
                L.P.Add(Hull(S / 46., W, L.Side1));
            double Sum = 0., Near = 1.e9, Beside = 0.;
            for (int S = 0; S < L.P.Num(); ++S)
            {
                Sum += S ? (L.P[S] - L.P[S - 1]).Size() : 0.;
                L.D.Add(Sum);
                if (const double Off = FMath::Abs(L.P[S].X + 1010.); Off < Near && S < Before)
                    Near = Off, Beside = Sum;
            }
            L.Joins = L.D[Before];
            L.Passes = .95 + 2.95 * L.Plank / (Planks - 1.) + .12 * (I % 2) + Pick.FRandRange(-.07, .07);
            L.Sets = L.Passes - Beside / Fast;
            L.Lands = L.Sets + L.Joins / Fast;
        }
    }
    // How far its head has come. It slows down where it becomes a plank.
    double Head(const Strand &L, double T) const
    {
        const double Along = L.D.Last() - L.Joins, U = FMath::Max(0., (T - L.Lands) / Lay);
        return T < L.Lands ? Fast * (T - L.Sets) : L.Joins + (Along + 700.) * (U < 1. ? U * (1.6 - .6 * U) : 1.);
    }
    double Drawn(double T) const { return Ease(T, Line[0].Lands, Whole); }

    void Heavens(FRandomStream Pick)
    {
        // The sun has gone down on the left, behind the hill.
        const float Sun = FMath::DegreesToRadians(-34.f);
        Highland::Hour Air;
        Air.Sun = {38500.f * FMath::Cos(Sun), 38500.f * FMath::Sin(Sun), 5200.f};
        Air.Glare = {.62f, .3f, .24f};
        Air.Shade = {.05f, .08f, .19f};
        Air.High = Daylight(0x0c1d58, .5f);
        Air.Middle = Daylight(0x2c4a96, .52f);
        Air.Low = Daylight(0x9a5f86, .5f);
        Air.Near = Daylight(0xe07040, .62f);
        Air.Core = Daylight(0xffa050, .8f);
        Air.CloudLit = Daylight(0xd8705c, .62f);
        Air.CloudDark = Daylight(0x2a2c5c, .42f);
        Air.Veil = Daylight(0x4a5494, .4f);
        Air.Clouds = .42f;
        Air.Haze = .7f;
        Firmament(Dome, Air, 6., 1., .18f, 700, 150);
        Highland::Range Far;
        Far.From = -100.f;
        Far.To = 100.f;
        Far.Ground = -900.f;
        Far.Foot = 15000.f;
        Far.Crest = 30500.f;
        Far.Rise = 2200.f;
        Far.Jag = 5400.f;
        Far.Peak = 6600.f;
        Far.Snow = .46f;
        Far.Wood = .22f;
        Far.Seed = 5;
        Far.Columns = 1300;
        Far.Rows = 90;
        Mountains(Country, Far, Air);
        Highland::Range Close1 = Far;
        Close1.Foot = 9500.f;
        Close1.Crest = 19500.f;
        Close1.Rise = 900.f;
        Close1.Jag = 2500.f;
        Close1.Peak = 4300.f;
        Close1.Snow = .62f;
        Close1.Wood = .5f;
        Close1.Seed = 9;
        Mountains(Country, Close1, Air);
        for (int I = 0; I < 1500; ++I)
        {
            const double A = Pick.FRandRange(-1.9, 1.9), E = FMath::Asin(Pick.FRandRange(.16, 1.));
            const V N(cos(A) * cos(E), sin(A) * cos(E), sin(E));
            const double Bright = FMath::Pow(Pick.FRand(), 3.4) * Ease(E, .15, .6), Large = 30. + 80. * Bright;
            const V Over = (N ^ Up).GetSafeNormal(1.e-6, Side), High = Over ^ N;
            Lights.Glow(N * 39000., Over * Large, High * Large, Finish(I % 7 ? 0xd7e5ff : 0xffd9b0, 1., 0., (.35 + 2.6 * Bright) * Ease(E, .15, .5)));
        }
        // Mist gathers in the clearing when the day is over.
        for (int I = 0; I < 26; ++I)
        {
            const V P = Floor(Pick.FRandRange(700., 6000.), Pick.FRandRange(-3000., 3000.), 55.);
            Haze.Glow(P, Side * Pick.FRandRange(700., 1400.), Up * Pick.FRandRange(80., 170.), Finish(I % 2 ? 0x8d9ad0 : 0xb79ab8, 1., 0., .022));
        }
    }

    void Music()
    {
        EndCues Cue;
        Cue.Steps = Footfalls;
        for (const Strand &L : Line)
        {
            Cue.Passes.Add(L.Passes);
            Cue.Lands.Add(L.Lands);
        }
        EndScore(Sound, Lines, Lines.Now(34.), Cue);
    }

    void FinishedRooms()
    {
        Buildings(FRandomStream(7745));
        Moving.Reserve(Rooms);
        for (auto &Room : Hall)
            Moving.Add(Room.TakeAnimated());
    }

    void Draft() override
    {
        Paths(FRandomStream(2828));
        const TFunction<void()> Work[] = {[this] { Music(); },
                                          [this] { Ground(FRandomStream(7742)); },
                                          [this] { Forest(FRandomStream(7743)); },
                                          [this] { Stones(FRandomStream(7744)); },
                                          [this] { FinishedRooms(); },
                                          [this] { Heavens(FRandomStream(2829)); }};
        ParallelFor(UE_ARRAY_COUNT(Work), [&](int I) { Work[I](); }, EParallelForFlags::Unbalanced);
    }

    void Raise(Set &Stage) override
    {
        using EPaint = Set::EPaint;
        const auto Here = FTransform::Identity;
        // Nothing that was built here moves, so the fire draws its shadows once.
        auto Still = [](UProceduralMeshComponent *Part) {
            Part->SetMobility(EComponentMobility::Stationary);
            return Part;
        };
        Still(Stage.Put(Earth, EPaint::Living, true, Here));
        Stage.Put(Grass, EPaint::Living, false, Here);
        // Their shadows cost a sixth of the picture, and nobody sees them at dusk.
        Trees = Stage.Put(Wood, EPaint::Living, false, Here);
        Stage.Put(Fringe, EPaint::Living, false, Here);
        Stage.Put(Backwood, EPaint::Living, false, Here);
        Still(Stage.Put(Rock, EPaint::Solid, true, Here));
        Still(Stage.Put(Hearth, EPaint::Solid, true, Here));
        Stage.Put(Dome, EPaint::Solid, false, Here);
        Stage.Put(Country, EPaint::Solid, false, Here);
        Stage.Put(Lights, EPaint::Glow, false, Here);
        Stage.Put(Haze, EPaint::Glow, false, Here);
        RingLight = Stage.Skin(Stage.Put(Ring, EPaint::Trail, false, Here));
        MarkLight = Stage.Skin(Stage.Put(Marks, EPaint::Trail, false, Here));
        for (int I = 0; I < Rooms; ++I)
        {
            // No wall dissolves here. Only flags, lamps and other moving details
            // need the costlier material, both in view and in the shadows.
            Still(Stage.Put(Hall[I], EPaint::Solid, true, Places[I]));
            RoomSkin.Add(Stage.Skin(Still(Stage.Put(Moving[I], EPaint::Vision, true, Places[I]))));
            RoomSkin.Last()->SetScalarParameterValue(TEXT("Height"), 1.e6f);
            RoomSkin.Last()->SetScalarParameterValue(TEXT("Dream"), 0.f);
        }
        Mesh Blank(false);
        Weave = Stage.Put(Blank, EPaint::Trail, false, Here);
        WeaveLight = Stage.Skin(Weave);
        WeaveLight->SetScalarParameterValue(TEXT("Reach"), 100.f);
        Motes = Stage.Put(Blank, EPaint::Glow, false, Here);
        Fire = Stage.Put(Blank, EPaint::Flame, false, Here);
        FireSkin = Stage.Skin(Fire);
        Smoke = Stage.Put(Blank, EPaint::Smoke, false, Here);
        Drift = Stage.Put(Blank, EPaint::Solid, false, Here);
        HearthLamp = Stage.Lamp(V(0., 0., 190.), 1500., FLinearColor(1.f, .5f, .16f), true);
        // Both stand where the threads are that are nearest to the hero.
        Passing1 = Stage.Lamp(V::ZeroVector, 700., FLinearColor(1.f, .7f, .34f), true);
        Glow1 = Stage.Lamp(V::ZeroVector, 1500., FLinearColor(1.f, .74f, .4f), false);
        for (auto *&Lamp : HullLamp)
            Lamp = Stage.Lamp(V::ZeroVector, 5200., FLinearColor(1.f, .72f, .36f), false);
        // What comes out of the windows of the rooms near the hearth.
        const int Lit[] = {0, 7, 8};
        for (int I = 0; I < 3; ++I)
        {
            const Site &S = Sites[Lit[I]];
            const V Out = V(-S.X - 300., -S.Y * .6, 0.).GetSafeNormal();
            RoomLamp[I] = Stage.Lamp(Floor(S.X, S.Y) + Out * (S.Scale * 62.) + Up * (S.Scale * 26.), 1500., FLinearColor(1.f, .6f, .26f), false);
        }
    }

    void Draw(double T, const Shot &Out)
    {
        Mesh M(false), Dust(false);
        const V Eye = Out.Camera.Eye, Sight = (Out.Camera.Target - Eye).GetSafeNormal(), Wide = (Up ^ Sight).GetSafeNormal(), Tall = Sight ^ Wide;
        const V Shift = Afloat(T);
        auto Beam = [&](const V &A, const V &B, double From, double To, double Thick, Finish Dye, double Soft) {
            const V Mid = (A + B) * .5 - Eye;
            const double Away = Mid.Size();
            if ((Mid | Sight) < 10.)
                return;
            // As wide as a cord, but never too thin to see from afar.
            const V Edge = ((B - A) ^ Mid).GetSafeNormal();
            const double W = Thick * FMath::Max(1.5, Away * .00105);
            M.Ribbon(A, B, Edge * W, Edge * W, From, To, Dye);
            Finish Halo = Dye;
            Halo.Glow *= float(Soft);
            const double H = FMath::Min(W * 9., 5. + .0115 * Away);
            M.Ribbon(A, B, Edge * H, Edge * H, From, To, Halo);
        };
        const V Hero = Out.Hero.Feet + Up * 120.;
        V Sum1 = V::ZeroVector;
        double Near = 0.;
        for (int I = 0; I < Threads; ++I)
        {
            const Strand &L = Line[I];
            const double Tip = Head(L, T), Tail = FMath::Min(L.Joins, Fast * (T - L.Sets) - Streak);
            if (Tip <= 0.)
                continue;
            const Finish Dye(I % 7 == 3 ? 0x9fe0ff : I % 3 ? 0xffb653 : 0xffdc98, 1., 0., 1.);
            auto At = [&](int S) {
                const double D = L.D[S], Free = 1. - Ease(D, L.Joins - 900., L.Joins);
                const V Loose = Side * (17. * sin(D * .0085 - T * 8. + I)) + Up * (13. * sin(D * .0067 - T * 6.3 + 2. * I));
                return L.P[S] + Loose * Free + Shift * (1. - Free);
            };
            double Best = 1.e9;
            V Spot = V::ZeroVector;
            for (int S = 0; S + 1 < L.P.Num(); ++S)
            {
                const double A = FMath::Max(L.D[S], Tail), B = FMath::Min(L.D[S + 1], Tip), All = L.D[S + 1] - L.D[S];
                if (B <= A || All <= 0.)
                    continue;
                const V P0 = At(S), P1 = At(S + 1), P = FMath::Lerp(P0, P1, (A - L.D[S]) / All), Q = FMath::Lerp(P0, P1, (B - L.D[S]) / All);
                const bool Laid = L.D[S] >= L.Joins - 1.;
                const double U = Laid ? (A - L.Joins) / (L.D.Last() - L.Joins) : 0.;
                Finish Now = Dye;
                Now.Glow = float(Laid ? .6 + .7 * exp(-FMath::Max(0., Tip - A) * .004) : 1.7 * Ease(A, Tail, Tail + 900.));
                Beam(P, Q, 100. + (A - Tip) * .01, 100. + (B - Tip) * .01, Laid ? (L.Plank == Planks - 1 || L.Plank == 7 ? 1.5 : 1.) : 1.15, Now, Laid ? .06 : .16);
                if (const double Off = (Q - Hero).SizeSquared(); !Laid && Off < Best)
                    Best = Off, Spot = Q;
            }
            if (Best < 1.e8)
            {
                const double Much = exp(-Best / FMath::Square(430.));
                Near += Much;
                Sum1 += (Spot - Hero) * Much;
            }
            // Sparks that the head leaves behind.
            FRandomStream Pick(I * 77 + 5);
            for (int K = 0; K < 13; ++K)
            {
                const double Born = L.Sets + (L.Lands + Lay - L.Sets) * (K + Pick.FRand()) / 13., Life = Pick.FRandRange(.5, 1.3), U = (T - Born) / Life;
                const V Fling(Pick.FRandRange(-60., 160.), Pick.FRandRange(-70., 70.), Pick.FRandRange(-50., 70.));
                if (U <= 0. || U >= 1.)
                    continue;
                const double D = Head(L, Born);
                const int S = FMath::Clamp(Algo::LowerBound(L.D, D), 0, L.P.Num() - 1);
                const V P = L.P[S] + Fling * (U * Life) - Up * (60. * U * U);
                const double Large = FMath::Max(1.7, (P - Eye).Size() * .0016) * (1. - .6 * U);
                if (((P - Eye) | Sight) > 60.)
                    Dust.Glow(P, Wide * Large, Tall * Large, Finish(0xffcf85, 1., 0., 3.2 * (1. - U)));
            }
        }
        // The frames between the planks, and the line of keel, stem and stern.
        for (int I = 0; I < 13; ++I)
        {
            const double U = .06 + .88 * I / 12., Grown = Ease(T, 6.7 + .9 * U, 7.5 + .9 * U);
            for (int Which : {-1, 1})
                for (int S = 0; S < 9; ++S)
                {
                    const double A = S / 9., B = FMath::Min(Grown, (S + 1) / 9.);
                    if (B > A)
                        Beam(Hull(U, A, Which) + Shift, Hull(U, B, Which) + Shift, 90., 90., .8, Finish(0xffb653, 1., 0., .3), .06);
                }
        }
        const double Spine = Ease(T, 6.2, 8.);
        for (int S = 0; S < 40; ++S)
            if (const double A = S / 40., B = FMath::Min(Spine, (S + 1) / 40.); B > A)
                Beam(Hull(A, 0., 1) + Shift, Hull(B, 0., 1) + Shift, 90., 90., 1.9, Finish(0xffdc98, 1., 0., 1.1), .16);
        // The bird on the prow and the feathers at the stern, as they are on the ship.
        auto Curve = [&](TConstArrayView<FVector> K, int Which, double Grown, double Thick, Finish Dye) {
            const int Steps = 9 * (K.Num() - 1);
            for (int S = 0; S < Steps && S < Grown * Steps; ++S)
            {
                auto Place = [&](double A) {
                    const double At = FMath::Min(A, Grown) * (K.Num() - 1);
                    const int J = FMath::Min(int(At), K.Num() - 2);
                    const double F = At - J;
                    const V B = K[J], C = K[J + 1], A0 = J ? K[J - 1] : B * 2. - C, D = J + 2 < K.Num() ? K[J + 2] : C * 2. - B;
                    const V P = (B * 2. + (C - A0) * F + (A0 * 2. - B * 5. + C * 4. - D) * F * F + (B * 3. - A0 - C * 3. + D) * F * F * F) * .5;
                    return Ship(P.X, P.Y, P.Z * Which) + Shift;
                };
                // Both ends run out softly.
                Finish Now = Dye;
                Now.Glow *= float(FMath::Min(1., FMath::Min(S + .6, Steps - S - .2) / 3.));
                Beam(Place(S / double(Steps)), Place((S + 1) / double(Steps)), 90., 90., Thick, Now, .045);
            }
        };
        const double Head1 = Ease(T, 7.2, 8.3), Tail1 = Ease(T, 6.9, 8.2);
        if (Head1 > 0. || Tail1 > 0.)
        {
            const Finish Gold(0xffc873, 1., 0., 1.), Blue(0x9fe0ff, 1., 0., .9);
            const V N(6.25, 2.108, 0.);
            // The neck, front and back, then the head with its beak.
            Curve({N + V(.2, -.3, 0.), N + V(.24, 0., 0.), N + V(.36, .26, 0.), N + V(.5, .4, 0.), N + V(.55, .5, 0.)}, 1, Head1, 1.5, Gold);
            Curve({N + V(-.22, -.4, 0.), N + V(-.16, .1, 0.), N + V(.05, .5, 0.), N + V(.14, .74, 0.), N + V(.36, .84, 0.), N + V(.6, .8, 0.), N + V(.8, .7, 0.), N + V(.92, .54, 0.), N + V(.9, .44, 0.), N + V(.76, .57, 0.), N + V(.55, .5, 0.)}, 1, Head1, 1.7, Gold);
            for (int Which : {-1, 1})
            {
                for (int I = 0; I < 5; ++I)
                {
                    const double A = I * .096;
                    Curve({N + V(.434 - A * .73, .706 - A, .138), N + V(.05 - A * .56, .68 - A * .6, .25), N + V(-.382 - .147 * I, 1.018 - .188 * I, .44 + .093 * I)}, Which, Ease(T, 7.5 + .08 * I, 8.3 + .08 * I), 1.1, I % 2 ? Blue : Gold);
                }
                for (int I = 0; I < 6; ++I)
                {
                    const V Root(-1.916 - .032 * I, -.27 + .071 * I, 1.72);
                    Curve({Root, Root + V(-1.3 - .05 * I, .76 - .13 * I, .5), Root + V(-2.97 - .25 * I, 1.686 - .26 * I, .39 + .068 * I)}, Which, Ease(T, 6.9 + .1 * I, 7.8 + .1 * I), 1.3, I % 3 == 1 ? Blue : Gold);
                }
                const V Look = Ship(N.X + .404, N.Y + .66, .18 * Which) + Shift;
                const double Large = 3. + .0026 * (Look - Eye).Size();
                Dust.Glow(Look, Wide * Large, Tall * Large, Finish(0x9ff4ff, 1., 0., 5. * Ease(T, 8., 8.3)));
                Dust.Glow(Look, Wide * Large * 5., Tall * Large * 5., Finish(0x5fd8ff, 1., 0., .5 * Ease(T, 8., 8.3)));
            }
        }
        // Between the threads the planks begin to show, as thin as breath.
        const double Skin = .022 * Ease(T, 7., 8.6);
        if (Skin > .001)
            for (int Which : {-1, 1})
                for (int I = 0; I < 24; ++I)
                    for (int J = 0; J < 7; ++J)
                    {
                        const double A = I / 24., B = (I + 1) / 24., C = J / 7., D = (J + 1) / 7.;
                        M.Shell(Hull(A, C, Which) + Shift, Hull(B, C, Which) + Shift, Hull(A, D, Which) + Shift, Hull(B, D, Which) + Shift, 90., 90., Finish(0xffa240, 1., 0., Skin));
                    }
        M.Apply(Weave, Weave->GetMaterial(0));
        WeaveLight->SetScalarParameterValue(TEXT("Power"), 1.f);
        WeaveLight->SetScalarParameterValue(TEXT("BreezeSeconds"), T);

        const double Done = Drawn(T);
        const V Heart = Hull(.5, .4, 1) + Shift;
        Dust.Glow(Heart, Wide * 1500., Tall * 640., Finish(0xffa040, 1., 0., .06 * Done));
        FRandomStream Pick(41);
        // Light drips from the finished hull onto the roofs.
        for (int I = 0; I < 130; ++I)
        {
            const double U0 = Pick.FRand(), W0 = Pick.FRand(), Life = Pick.FRandRange(2.2, 5.), Phase = Pick.FRand();
            const int Which = Pick.FRand() < .5 ? -1 : 1;
            const double Age = FMath::Frac(T / Life + Phase), On = Ease(T, 7., 9.);
            const V P = Hull(U0, W0, Which) + Shift + V(40. * sin(I * 2. + 2. * Age), 40. * cos(I * 3. + 2. * Age), 40. * Age - 620. * Age * Age);
            const double Large = FMath::Max(1.6, (P - Eye).Size() * .0015);
            if (((P - Eye) | Sight) > 80.)
                Dust.Glow(P, Wide * Large, Tall * Large, Finish(I % 3 ? 0xffc470 : 0xfff0c8, 1., 0., 2.6 * On * sin(UE_DOUBLE_PI * Age)));
        }
        // Fireflies.
        for (int I = 0; I < 70; ++I)
        {
            const V P = Floor(Pick.FRandRange(-1700., 1300.), Pick.FRandRange(-1300., 900.), Pick.FRandRange(14., 130.));
            const double A = Pick.FRandRange(0., Tau), Pace = Pick.FRandRange(.5, 1.1), Blink = FMath::Pow(.5 + .5 * sin(T * 1.9 * Pace + 3. * A), 3.);
            const V Now = P + V(34. * sin(Pace * T + A), 30. * cos(.8 * Pace * T + 2. * A), 15. * sin(1.3 * Pace * T + A));
            if (((Now - Eye) | Sight) > 60.)
                Dust.Glow(Now, Wide * 3., Tall * 3., Finish(0xd8f07a, 1., 0., 1.7 * Blink));
        }
        // Smoke from the chimneys, and the fire that has burnt since the first evening.
        Mesh Fumes(false);
        for (int I = 0; I < Rooms; ++I)
            for (const auto &From : Vents[I])
                ::Hearth::Exhale(Fumes, Dust, From, Places[I], T, Wide, Tall, .9);
        ::Hearth::Exhale(Fumes, Dust, {::Hearth::Vent::EKind::Fire, V(0., 0., 92.), 46.}, FTransform::Identity, T, Wide, Tall, 1.);
        Dust.Apply(Motes, Motes->GetMaterial(0));
        Fumes.Apply(Smoke, Smoke->GetMaterial(0));
        Mesh Flame(false);
        Blaze(Flame, 1., Sight.GetSafeNormal2D());
        Flame.Apply(Fire, Fire->GetMaterial(0));
        FireSkin->SetScalarParameterValue(TEXT("BreezeSeconds"), T);

        // Leaves and stalks go along with the rush of air.
        Mesh Blown(false);
        for (int I = 0; I < 120; ++I)
        {
            const double Start = Pick.FRandRange(.7, 4.6), Pace = Pick.FRandRange(420., 900.), Life = Pick.FRandRange(1.2, 2.4), A = Pick.FRandRange(0., Tau), Lane = Pick.FRandRange(-420., 380.), High = Pick.FRandRange(10., 210.);
            const double From = Pick.FRandRange(-1700., -700.), Age = T - Start, U = Age / Life;
            if (U < 0. || U > 1.)
                continue;
            const V P(From + Pace * Age, Lane + 30. * sin(Age * 5. + A), 6. + High * sin(UE_DOUBLE_PI * U) + 14. * sin(Age * 8. + A));
            const V E = V(cos(Age * 9. + A), sin(Age * 7. + A), sin(Age * 11. + 2. * A)).GetSafeNormal(1.e-6, Up) * 4.6, F = (E ^ V(sin(A), cos(A), .4)).GetSafeNormal(1.e-6, Side) * 2.3;
            const Finish Leaf(I % 3 ? 0x7d7a34 : 0xa5642c, .9, 0., .1);
            Blown.Tri(P - E, P + F, P + E, Leaf, Up);
            Blown.Tri(P - E, P + E, P - F, Leaf, Up);
        }
        Blown.Apply(Drift, Drift->GetMaterial(0));

        // Light stands where the threads are, never closer than an arm.
        V Where = Near > .001 ? Sum1 / Near : Up * 150.;
        Where = Where.GetSafeNormal(1.e-6, Up) * FMath::Max(150., Where.Size());
        Passing1->SetRelativeLocation(District + Hero + Where);
        // Close to a face, the same light asks for a shorter exposure.
        const double Dim = Out.Cut == 2 ? .24 : 1.;
        Passing1->SetIntensity(T < Wide1 + 1. ? 15000. * Dim * FMath::Min(3., Near) : 0.);
        Glow1->SetRelativeLocation(District + Hero + V(500., 0., 160.));
        Glow1->SetIntensity(T < Wide1 + 1. ? 14000. * Dim * FMath::Min(3., Near) : 0.);
        for (int I = 0; I < 3; ++I)
        {
            const double U = .2 + .3 * I;
            HullLamp[I]->SetRelativeLocation(District + Hull(U, 0., 1) + Shift - Up * 90.);
            HullLamp[I]->SetIntensity(430000. * (Ease(T, Line[0].Lands + .8 * U, Whole - .8 + .8 * U)));
        }
    }

    // One hand goes up before a thread that comes too close, and the other is held
    // before the eyes until they are used to the light. The air moves with it all.
    void Meet(double T, Actor &Hero) const
    {
        if (T < Turn)
        {
            const double At = Line[5].Passes;
            Hero.Reach = Ease(T, At - .3, At - .02) * (1. - Ease(T, At + .4, At + 1.));
            Hero.Palm = Hero.Feet + V(26., -20., 196. + Fit.Face);
            Hero.Wrist = FRotator(0., 0., 60.);
            Hero.Gust = V(300., 60., 20.) * Swell(T, .8, 1.2, Turn, Turn + 1.);
        }
        else if (T < Wide1)
        {
            const double S = T - Turn;
            Hero.Reach = 1. - Ease(S, .75, 1.35);
            Hero.Palm = Hero.Feet + V(60., -15. - 3. * Fit.Broad, 215. + Fit.Face);
            Hero.Wrist = FRotator(0., 0., 62.);
            // Past the face and not across it.
            Hero.Gust = V(420. + 160. * sin(T * 5.), -520. + 120. * sin(T * 3.1), 10.);
        }
        else
            Hero.Gust = V(620. * (1. - Ease(T, Whole - .6, Whole + 1.4)) + 120. + 90. * sin(T * 1.3), 60. * sin(T * .9), 30.);
        if (Gentle)
            Hero.Gust *= .3;
    }

    void Dress(double Now, Shot &Out) override
    {
        const bool Away = Now < 0.;
        const double T = Lines.Story(FMath::Max(Now, 0.)), Clock = Away ? -Now : T;
        if (!Away)
        {
            Meet(T, Out.Hero);
            // The camera is as high as the face.
            if (Out.Cut == 2)
            {
                Out.Camera.Eye.Z += Fit.Face;
                Out.Camera.Target.Z += Fit.Face;
            }
            else if (Out.Cut == 1)
                Out.Camera.Target.Z += .5 * Fit.Taller;
        }
        Draw(T, Out);
        const bool Even = Gentle || QuestPreferences::ReducedMotion();
        HearthLamp->SetIntensity(26000. * (Even ? 1. : 1. + .1 * sin(Clock * 11.) + .07 * sin(Clock * 17.3) + .05 * sin(Clock * 29.)));
        HearthLamp->SetCastShadows(Out.Cut == 3);
        for (int I = 0; I < 3; ++I)
            RoomLamp[I]->SetIntensity(24000. * (1. + .04 * sin(Clock * 3. + I)));
        for (auto *Skin : RoomSkin)
        {
            Skin->SetScalarParameterValue(TEXT("Lamps"), .75f);
            Skin->SetScalarParameterValue(TEXT("BreezeSeconds"), Clock);
        }
        for (auto *Skin : {RingLight, MarkLight})
        {
            Skin->SetScalarParameterValue(TEXT("Reach"), 1000.f);
            Skin->SetScalarParameterValue(TEXT("Power"), .22f + .5f * Drawn(T));
            Skin->SetScalarParameterValue(TEXT("BreezeSeconds"), Clock);
        }
        Trees->SetVisibility(Out.Cut != 3);
    }
};
} // namespace

static const Billing EndBilling(TEXT("ActOneEnds"), TEXT("The threads of the Loom"), TEXT("The threads of the Loom are stirring."),
                                []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<ActOneEnds, ESPMode::ThreadSafe>(); });
} // namespace Cinema

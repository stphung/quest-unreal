#include "Cinema.h"
#include "Async/Async.h"
#include "Async/ParallelFor.h"
#include "Components/PointLightComponent.h"
#include "DepartureScore.h"
#include "HavenMap.h"
#include "LoomWorks.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "QuestTerrainArt.h"
#include "Scenery.h"
#include "Vessel.h"
#include <atomic>

// The end of Act I. The hero gives the Loom, the roots of the Deep, the stones
// of the Haven and the Forge to one ship, and leaves with it. Only a showing:
// the Vessel is still docked when the picture comes back.
//
// The dock lies at the middle of the set with the bow to +X. Home is behind it
// at -X, and the evening sun behind that. Close to the hero the ship stands
// still and the world goes away from it, so that cloth and light keep their feet.
namespace Cinema
{
namespace
{
using Meadow::Terra::Blend;
const V Ahead(1., 0., 0.), Side(0., 1., 0.), Up(0., 0., 1.);
constexpr double Tau = UE_DOUBLE_PI * 2.;

// When each picture begins.
constexpr double Leaf = 7.5, Hall = 14., Unweave = 22., Threads = 27.5, Weld = 35., Roots = 42., Stones = 48.5, Forge = 52.5,
                 Whole = 57., Helm = 64., Face = 67.9, Glance = 71., Lever = 78., Claws = 85., Keel = 88., Rings = 92., Glow = 96.,
                 Lift = 100., Fire = 105., Launch = 106.2, Away = 107., Brace = 115., Far = 124., Over = 137.;
constexpr double Signal = 65., FirstPull = 79.9, LastPull = 82.1, Locked = 55.7, Answer = 127.6;
const V Berth(0., 0., 150.);
const uint32 Dyes[] = {0xffb43c, 0xb464f0, 0x64dcc8, 0xffdc64, 0x64b4ff, 0xff8c00, 0xb48cdc};

const Caption Lines[] = {{1.2, 6.6, TEXT("The Origin Thread has spoken.")},
                         {8.2, 13.2, TEXT("This branch of Yggdrasil is dying.")},
                         {14.8, 21.2, TEXT("Everything you built was preparation for this moment.")},
                         {22.8, 27.2, TEXT("The Loom unweaves itself.")},
                         {28.3, 34.2, TEXT("Twenty-eight patterns unspool into something new.")},
                         {36., 41., TEXT("Woven fate becomes woven hull.")},
                         {42.8, 47.9, TEXT("Reality folds. The Deep's roots become a keel.")},
                         {49.2, 56.2, TEXT("Haven's stones become ballast. The forge becomes an engine.")},
                         {58., 63.2, TEXT("A vessel takes shape from everything you were.")},
                         {66.4, 69.6, TEXT("A signal from 10,000 light-years away.")},
                         {71.5, 77., TEXT("A living branch. The last hope of a dying tree.")},
                         {108.5, 113.5, TEXT("The Vessel launches into the void.")}};

V Curve(const V (&P)[4], double U)
{
    const double W = 1. - U;
    return P[0] * (W * W * W) + P[1] * (3. * W * W * U) + P[2] * (3. * W * U * U) + P[3] * (U * U * U);
}

// A walk that ends on its spot with a slower last step.
struct Stroll
{
    double Pace, Arrive, Brake = 1.;
    double Left(double T) const
    {
        const double Yet = FMath::Max(0., Arrive - T);
        return Yet >= Brake ? Pace * (Yet - Brake * .5) : Pace * Yet * Yet / Brake * .5;
    }
    double Walk(double T) const { return Ease(Arrive - T, 0., Brake * .8); }
};
constexpr Stroll ToLoom{116., 20.6}, ToHelm{118., 62.7};

struct Departure final : Film
{
    TOptional<Measure> Body;
    LoomWorks Machine;
    Vessel Ship;
    Mesh Land{false}, Wild{false}, Tree{false}, Crown{false}, Sea{false}, Dusk{false}, DuskStars{false}, Night{false}, NightStars{false},
        Room[Hearth::Count] = {Mesh(false), Mesh(false), Mesh(false), Mesh(false), Mesh(false), Mesh(false), Mesh(false),
                               Mesh(false), Mesh(false), Mesh(false), Mesh(false), Mesh(false), Mesh(false), Mesh(false)};
    Mesh Claw{false}, Arms{false}, Rock[4] = {Mesh(false), Mesh(false), Mesh(false), Mesh(false)};

    // Everything that stays behind when the ship leaves.
    struct Rooted
    {
        UProceduralMeshComponent *Part;
        FTransform Place;
    };
    TArray<Rooted> Home;
    TArray<UProceduralMeshComponent *> Evening, Void;
    UProceduralMeshComponent *Water{}, *Reach{}, *Hand[6]{}, *Flying[14]{}, *Silk{}, *Air{}, *Mist{}, *Falling{};
    UMaterialInstanceDynamic *SilkLight{};
    UPointLightComponent *Runner[3]{}, *Window[2]{}, *Beacon{};
    // What goes on behind the first pictures.
    TFuture<void> Band, Crew;
    FEventRef Began{EEventMode::ManualReset};
    TQueue<TArray<int16>> Tape;
    std::atomic<bool> Stop{false}, Made{false};
    bool Built = false;
    Set Stock;

    double Length() const override { return Over; }
    const TCHAR *Title() const override { return TEXT("The Departure"); }
    double TitleAt() const override { return 132.4; }
    TConstArrayView<Caption> Captions() const override { return Lines; }
    void Cast(const Role &Part) override { Body.Emplace(Part.Now.Body); }

    // ---------------------------------------------------------------- the set

    static double Ground(double X, double Y)
    {
        const double Hill = -170. + 1500. * Ease(-X, 3300., 8600.) + 60. * sin(X * .0023) * cos(Y * .0031);
        return FMath::Lerp(5. * sin(X * .006) * sin(Y * .007), Hill, Ease(-X, 1750., 3400.));
    }
    // An island is a rounded plate with roots under it.
    void Island(V Middle, V Half, double Square, double Deep, uint32 Dye)
    {
        auto Rim = [&](double A) {
            const double C = FMath::Abs(cos(A)), S = FMath::Abs(sin(A));
            const double R = FMath::Pow(FMath::Pow(C, Square) + FMath::Pow(S, Square), -1. / Square);
            return V(cos(A) * Half.X, sin(A) * Half.Y, 0.) * (R * (1. + .012 * sin(A * 9.) + .009 * sin(A * 23.)));
        };
        auto At = [&](double A, double R, bool Under) {
            V P = Middle + Rim(A) * R;
            if (!Under)
                P.Z = Ground(P.X, P.Y) - 70. * FMath::Pow(R, 26.);
            else
            {
                const double In = 1. - R;
                P.Z = Ground(P.X, P.Y) - 70. - Deep * FMath::Pow(In, .62) * (.72 + .28 * sin(A * 7. + R * 5.)) - 120. * FMath::Abs(sin(A * 17.)) * FMath::Min(1., In * 6.);
            }
            return P;
        };
        constexpr int Around = 168, Out = 46;
        for (const bool Under : {false, true})
            Land.Patch(Around + 1, Out + 1, [&](int I, int J) -> Mesh::PatchSample {
                const double A = Tau * (Under ? I : Around - I) / Around, R = 1. - FMath::Pow(1. - J / double(Out), 1.35);
                const V P = At(A, FMath::Max(R, .001), Under);
                const V N = ((At(A + .01, FMath::Max(R, .02), Under) - At(A - .01, FMath::Max(R, .02), Under)) ^
                             (At(A, FMath::Min(1., R + .01), Under) - At(A, FMath::Max(.001, R - .01), Under))).GetSafeNormal();
                const double Grain = .84 + .2 * sin(P.X * .011 + 3. * sin(P.Y * .008)) * sin(P.Y * .013);
                const Finish Soil(Under ? 0x4b3c3a : Dye, .92, 0., .06);
                return {P, N * ((N.Z > 0.) == Under ? -1. : 1.), Soil.Shade(Grain * (Under ? .55 + .5 * R : 1.))};
            });
    }

    void Homeland()
    {
        Island(V(-6100., 100., 0.), V(4300., 3700., 0.), 2.6, 2600., 0x5f6440);
        Island(V(-820., 1560., 0.), V(1430., 1000., 0.), 7., 900., 0x5b5648);
        // The quay is paved along the ship.
        FRandomStream Pick(5511);
        for (int I = 0; I < 24; ++I)
            for (int J = 0; J < 7; ++J)
                Meadow::Terra::Paver(Land, V(-2140. + 114. * I + 26. * (J % 2), 612. + 92. * J, 7. + Pick.FRandRange(-1.5, 1.5)), 55., 44.,
                                     Finish(I * 7 + J * 3 & 1 ? 0x6d6875 : 0x7a7280, .86, 0., .05).Shade(Pick.FRandRange(.82, 1.12)));
        for (int I = 0; I < 70; ++I)
        {
            const double A = Pick.FRandRange(0., Tau);
            const V P = V(-6100., 100., 0.) + V(cos(A) * 4180., sin(A) * 3600., 0.);
            Meadow::Terra::Outcrop(Land, V(P.X, P.Y, Ground(P.X, P.Y) - 40.), V(Pick.FRandRange(90., 260.), Pick.FRandRange(90., 260.), Pick.FRandRange(60., 190.)),
                                   Finish(0x61606a, .9, 0., .05), .3);
        }
        for (int I = 0; I < 150; ++I)
        {
            const double X = Pick.FRandRange(-9600., -2700.), Y = (I % 2 ? 1. : -1.) * Pick.FRandRange(1500., 3300.);
            if (FMath::Square((X + 6100.) / 4000.) + FMath::Square(Y / 3400.) < 1.)
                Pine(Wild, V(X, Y, Ground(X, Y) - 12.), Pick.FRandRange(420., 860.), I, .16, 14);
        }
        for (int I = 0; I < 460; ++I)
        {
            const double X = Pick.FRandRange(-3600., 500.), Y = Pick.FRandRange(1290., 2480.);
            Tuft(Wild, V(X, Y, Ground(X, Y) - 2.), Pick.FRandRange(18., 52.), Finish(I % 3 ? 0x7c7a45 : 0x9a8448, .9, 0., .1), I);
        }
    }

    void Rooms()
    {
        ParallelFor(Hearth::Count, [&](int I) {
            const auto Data = MakeShared<FJsonObject>();
            const TArray<const TCHAR *> Names{TEXT("Hearthstone"), TEXT("Bedroom"), TEXT("Garden"), TEXT("Library"), TEXT("Armory"), TEXT("TrophyHall"), TEXT("AlchemyLab"),
                                              TEXT("Workshop"), TEXT("Watchtower"), TEXT("TrainingYard"), TEXT("WarRoom"), TEXT("FishingDock"), TEXT("Vault"), TEXT("StormForge")};
            Data->SetStringField(TEXT("id"), Names[I]);
            Data->SetNumberField(TEXT("tier"), 3);
            Data->SetNumberField(TEXT("index"), I);
            Hearth::Structure(Room[I], Data);
            Room[I].Rest(0);
        }, EParallelForFlags::Unbalanced);
    }
    static FTransform Plot(int I)
    {
        const int Row = I / 3, Column = I % 3;
        const double X = -4000. - 1050. * Row - 160. * Column, Y = (Column - 1) * 1350. + 260. * sin(I * 2.3) + (Row == 4 ? 700. : 0.);
        return FTransform(FRotator(0., 180. + 7. * sin(I * 1.7), 0.), V(X, Y, Ground(X, Y) - 14.), V(I == 13 ? 13. : 9.5 + 1.2 * sin(I * 3.1)));
    }

    // The branch that all of this has grown on, with hardly a leaf left.
    void Yggdrasil()
    {
        const Finish Ash(0x57505c, .93, 0., .11), Dead(0x6a6068, .93, 0., .12);
        FRandomStream Pick(907);
        Meadow::Terra::Limb(Tree, V(-27500., 1500., -9000.), V(-24500., 800., 6000.), V(-26500., -1500., 24000.), 3900., 2300., Ash);
        Meadow::Terra::Limb(Tree, V(-25500., 500., 9000.), V(-15000., -5200., 15500.), V(-3500., -7200., 11500.), 1300., 170., Ash);
        Meadow::Terra::Limb(Tree, V(-25500., 900., 12000.), V(-15500., 6800., 19500.), V(-2500., 10500., 13500.), 1150., 150., Ash);
        Meadow::Terra::Limb(Tree, V(-24500., 1200., -3000.), V(-15000., 300., -5200.), V(-6500., 100., -1400.), 1700., 700., Ash);
        for (int I = 0; I < 46; ++I)
        {
            const bool Left = I % 2;
            const double U = Pick.FRandRange(.3, 1.);
            const V Root = Left ? Meadow::Terra::BendPoint(V(-25500., 500., 9000.), V(-15000., -5200., 15500.), V(-3500., -7200., 11500.), U)
                                : Meadow::Terra::BendPoint(V(-25500., 900., 12000.), V(-15500., 6800., 19500.), V(-2500., 10500., 13500.), U);
            const V Way = V(Pick.FRandRange(-.2, 1.), Pick.FRandRange(-1., 1.), Pick.FRandRange(-.85, .5)).GetSafeNormal();
            const double Long = Pick.FRandRange(1500., 4200.);
            const V Tip = Root + Way * Long;
            Meadow::Terra::Limb(Tree, Root, Root + Way * Long * .5 + Up * Long * .16, Tip, 60. + 150. * (1. - U), 12., Dead);
            if (I % 3 == 0)
                Meadow::Terra::Canopy(Crown, Tip, V(620., 700., 330.) * Pick.FRandRange(.6, 1.2), Finish(I % 2 ? 0x8d7d5c : 0x7c7468, .95, 0., .12), .1);
        }
    }

    // One wide surface, worked out by the whole computer at once.
    template <typename Shape> static void Broad(Mesh &M, int Columns, int Rows, Shape At)
    {
        TArray<Mesh::PatchSample> All;
        All.SetNumUninitialized(Columns * Rows);
        ParallelFor(Rows, [&](int J) {
            for (int I = 0; I < Columns; ++I)
                All[J * Columns + I] = At(I, J);
        });
        M.Patch(Columns, Rows, [&](int I, int J) { return All[J * Columns + I]; });
    }
    static void Below(Mesh &M, const Highland::Tone &Rim, const Highland::Tone &Deep)
    {
        M.Patch(49, 9, [&](int I, int J) -> Mesh::PatchSample {
            const double A = Tau * I / 48., E = FMath::DegreesToRadians(-90. + 81.5 * J / 8.);
            const V N(cos(A) * cos(E), sin(A) * cos(E), sin(E));
            return {N * 42100., -N, Shining(Highland::Mix(Deep, Rim, float(FMath::Pow(J / 8., 3.))), .3f)};
        });
    }
    static void Stars(Mesh &M, bool Early)
    {
        FRandomStream Pick(1207 + Early);
        for (int I = 0; I < (Early ? 650 : 2000); ++I)
        {
            const V N = Pick.VRand();
            const double Big = FMath::Pow(Pick.FRand(), 5.), S = 34. + 120. * Big;
            if (Early && (N.X < -.1 || N.Z < .1))
                continue;
            V A, B;
            N.FindBestAxisVectors(A, B);
            M.Glow(N * 40500., A * S, B * S, Finish(I % 5 ? 0xe6eeff : 0xffe0b8, 1., 0., (Early ? .55 : 1.1) + 1.8 * Big));
        }
    }
    void Evenfall()
    {
        Highland::Hour At;
        At.Sun = {-30000.f, 21000.f, 5600.f};
        At.High = Daylight(0x151d48, .5f);
        At.Middle = Daylight(0x4a4080, .56f);
        At.Low = Daylight(0xb0607f, .62f);
        At.Near = Daylight(0xff9458, .8f);
        At.Core = Daylight(0xffd08c, 1.f);
        At.CloudLit = Daylight(0xffae78, .8f);
        At.CloudDark = Daylight(0x4c3f70, .5f);
        At.Clouds = .42f;
        Firmament(Dusk, At, 160., 1., .3f, 520, 130);
        Below(Dusk, Daylight(0x8a5580, .5f), Daylight(0x2a2550, .4f));
        Stars(DuskStars, true);
    }
    void Nightfall()
    {
        // The void: nearly black, with a slow river of dust across it.
        auto Dark = [](const V &N) {
            const float River = Highland::Broken(float(N.X * 2.3 + N.Z), float(N.Y * 2.3 - N.Z * 1.7), 31, 5);
            const double Haze = exp(-FMath::Square((N.Z - .32 + .5 * N.Y) * 2.6));
            Highland::Tone Tone = Highland::Mix(Daylight(0x060a1e, .5f), Daylight(0x14204a, .5f), float(.5 + .5 * N.Z));
            Tone = Tone + Daylight(0x4a3a86, .4f) * float(Haze * River * River * 1.5);
            return Tone + Daylight(0x1e7f86, .4f) * float(Haze * FMath::Pow(double(River), 4.) * 1.7);
        };
        Broad(Night, 181, 91, [&](int I, int J) -> Mesh::PatchSample {
            const double A = Tau * I / 180., E = FMath::DegreesToRadians(-90. + 2. * J);
            const V N(cos(A) * cos(E), sin(A) * cos(E), sin(E));
            return {N * 42000., -N, Shining(Dark(N), .3f)};
        });
        Stars(NightStars, false);
    }
    void Clouds()
    {
        // Clouds far below, with the last sun on their backs.
        auto High = [](double X, double Y) {
            return -3300. + 1500. * (Highland::Broken(float(X * .00042), float(Y * .00042), 71, 5) - .5) + 700. * (Highland::Broken(float(X * .0014), float(Y * .0014), 78, 4) - .5);
        };
        Broad(Sea, 321, 161, [&](int I, int J) -> Mesh::PatchSample {
            const double A = -Tau * I / 320., R = 300. + 34700. * FMath::Pow(J / 160., 2.);
            const double X = cos(A) * R, Y = sin(A) * R, E = 60. + R * .02;
            const V N = V(High(X - E, Y) - High(X + E, Y), High(X, Y - E) - High(X, Y + E), 2. * E).GetSafeNormal();
            const double Lit = FMath::Clamp(.42 + 1.1 * (N | V(-.8, .56, .2)), 0., 1.), Toward = .5 + .5 * cos(A - 2.53);
            const Highland::Tone Dye = Highland::Mix(Daylight(0x3d3568, .5f), Highland::Mix(Daylight(0xa06a94, .6f), Daylight(0xffa468, .75f), float(Toward)), float(Lit));
            return {V(X, Y, High(X, Y)), N, Shining(Highland::Mix(Dye, Daylight(0x9a5a80, .55f), float(Ease(R, 15000., 38000.))), .4f)};
        });
    }

    // Three pairs of roots hold the ship. Each ends in a claw that lets go.
    void Cradle()
    {
        const Finish Bark(0x56433a, .92, 0., .06);
        for (int I = 0; I < 3; ++I)
            for (int S : {-1, 1})
            {
                const double X = -773. + 778. * I;
                Meadow::Terra::Limb(Arms, V(X - 260., S * 900., -1500.), V(X, S * 640., -700.), V(X, S * 160., -354.), 130., 62., Bark);
                Meadow::Terra::Limb(Arms, V(X, S * 160., -354.), V(X, S * 40., -330.), V(X, -S * 40., -372.), 62., 30., Bark);
            }
        Meadow::Terra::Limb(Arms, V(-2300., 1100., -900.), V(-900., 200., -1350.), V(1250., 0., -900.), 260., 60., Bark);
        Claw.Oval(V::ZeroVector, V(66., 60., 60.), Bark, 14, true);
        Meadow::Terra::Limb(Claw, V::ZeroVector, V(0., 210., 60.), V(0., 262., 330.), 52., 15., Bark);
        for (int S : {-1, 1})
            Meadow::Terra::Limb(Claw, V(0., 140., 30.), V(S * 70., 240., 90.), V(S * 88., 236., 270.), 26., 6., Bark);
        FRandomStream Pick(12);
        for (Mesh &M : Rock)
            Meadow::Terra::Outcrop(M, V(&M - Rock, 0., 0.) * 7., V(Pick.FRandRange(38., 58.), Pick.FRandRange(34., 50.), Pick.FRandRange(26., 42.)), Finish(0x74727f, .9, 0., .06), .25);
    }

    void Music()
    {
        DepartureCues Cue{{}, {}, Unweave, Threads, Weld, Roots, Locked, Signal, FirstPull, LastPull, Claws, Keel, Rings + 1.6, Lift + .6, Launch, Answer, Over};
        auto Tread = [&](const Stroll &Way, double From) {
            for (double T = From; T < Way.Arrive; T += .005)
                if (Way.Walk(T) > .02 && FMath::FloorToInt(-2. * Way.Left(T) / Actor::StepLength) > FMath::FloorToInt(-2. * Way.Left(T - .005) / Actor::StepLength))
                    Cue.Steps.Add(T);
        };
        Tread(ToLoom, Hall);
        Tread(ToHelm, Whole + .3);
        for (int I = 0; I < UE_ARRAY_COUNT(Flying); ++I)
            Cue.Stones.Add(Drop(I));
        bool First = true;
        DepartureScore(Over + 3.3, Cue, [&](TArray<int16> &&Piece) {
            if (First)
            {
                Sound = MoveTemp(Piece);
                Began->Trigger();
            }
            else
                Tape.Enqueue(MoveTemp(Piece));
            First = false;
            return !Stop;
        });
    }

    // The evening and the first notes are enough to begin with. The hall of the
    // Loom, the ship and the night are made while the first two shots play.
    void Draft() override
    {
        Band = Async(EAsyncExecution::Thread, [this] { Music(); });
        Together({[this] { Homeland(); }, [this] { Yggdrasil(); }, [this] { Evenfall(); }, [this] { Clouds(); }, [this] { Rooms(); }}, TEXT("evening"));
        Began->Wait();
        Crew = Async(EAsyncExecution::Thread, [this] {
            Together({[this] { Machine.Draft(28, 0xffc975); }, [this] { Ship.Draft(); }, [this] { Nightfall(); }, [this] { Cradle(); }}, TEXT("rest"));
            Made = true;
        });
    }
    static void Together(TConstArrayView<TFunction<void()>> Work, const TCHAR *Name)
    {
        ParallelFor(Work.Num(), [&](int I) {
            const double Start = FPlatformTime::Seconds();
            Work[I]();
            UE_LOG(LogTemp, Display, TEXT("Departure %s, part %d: %.2f s"), Name, I, FPlatformTime::Seconds() - Start);
        }, EParallelForFlags::Unbalanced);
    }
    bool Ready(double T) const override { return T < Hall || Made; }
    bool More(TArray<int16> &Next) override { return Tape.Dequeue(Next); }
    void Settle() override
    {
        if (Band.IsValid())
            Band.Wait();
        if (Crew.IsValid())
            Crew.Wait();
    }
    ~Departure() override
    {
        Stop = true;
        Settle();
    }

    void Raise(Set &Stage) override
    {
        using EPaint = Set::EPaint;
        Stock = Stage;
        const auto Here = FTransform::Identity;
        auto Stay = [&](Mesh &M, EPaint Paint, bool Shadow, FTransform At = FTransform::Identity) {
            auto *Part = Stage.Put(M, Paint, Shadow, At);
            Home.Add({Part, At});
            return Part;
        };
        Stay(Land, EPaint::Solid, true);
        Stay(Wild, EPaint::Living, true);
        Stay(Tree, EPaint::Solid, false);
        Stay(Crown, EPaint::Solid, false);
        for (int I = 0; I < Hearth::Count; ++I)
        {
            auto *Skin = Stage.Skin(Stay(Room[I], EPaint::Vision, true, Plot(I)));
            Skin->SetScalarParameterValue(TEXT("Height"), 1.e6f);
            Skin->SetScalarParameterValue(TEXT("Dream"), 0.f);
            Skin->SetScalarParameterValue(TEXT("Lamps"), 1.f);
        }
        Water = Stay(Sea, EPaint::Solid, false);
        // The road has a backdrop of its own, which begins behind this.
        const FTransform Nearer(FQuat::Identity, V::ZeroVector, V(.86));
        Evening.Add(Stage.Put(Dusk, EPaint::Solid, false, Nearer));
        Evening.Add(Stage.Put(DuskStars, EPaint::Glow, false, Nearer));
        Mesh Blank(false);
        Silk = Stage.Put(Blank, EPaint::Trail, false, Here);
        SilkLight = Stage.Skin(Silk);
        SilkLight->SetScalarParameterValue(TEXT("Reach"), 1000.f);
        Air = Stage.Put(Blank, EPaint::Glow, false, Here);
        Mist = Stage.Put(Blank, EPaint::Smoke, false, Here);
        Falling = Stage.Put(Blank, EPaint::Solid, false, Here);
        for (auto *&L : Runner)
            L = Stage.Lamp(V::ZeroVector, 1500., FLinearColor(1.f, .74f, .36f), false);
        for (int I = 0; I < 2; ++I)
            Window[I] = Stage.Lamp(V(-4300. - 2300. * I, I ? 500. : -300., 700. + 500. * I), 3000., FLinearColor(1.f, .56f, .22f), false);
        Beacon = Stage.Lamp(V::ZeroVector, 900., FLinearColor(.35f, 1.f, .8f), false);
    }

    // The other half, behind the dark between the quay and the hall.
    void Complete()
    {
        if (Built)
            return;
        if (Crew.IsValid())
            Crew.Wait();
        const double Start = FPlatformTime::Seconds();
        using EPaint = Set::EPaint;
        const auto Here = FTransform::Identity;
        const FTransform Nearer(FQuat::Identity, V::ZeroVector, V(.86));
        Machine.Raise(Stock);
        Ship.Raise(Stock);
        Reach = Stock.Put(Arms, EPaint::Solid, true, Here);
        Home.Add({Reach, Here});
        for (auto &H : Hand)
            H = Stock.Put(Claw, EPaint::Solid, true, Here);
        for (int I = 0; I < UE_ARRAY_COUNT(Flying); ++I)
            Flying[I] = Stock.Put(Rock[I % 4], EPaint::Solid, true, Here);
        Void.Add(Stock.Put(Night, EPaint::Solid, false, Nearer));
        Void.Add(Stock.Put(NightStars, EPaint::Glow, false, Nearer));
        Built = true;
        UE_LOG(LogTemp, Display, TEXT("Departure, second half up in %.0f ms"), (FPlatformTime::Seconds() - Start) * 1000.);
    }

    // --------------------------------------------------------- what moves in it

    static double Climbing(double T) { return Ease(T, Lift + 2.2, Lift + 4.6); }
    // How far the ship has flown.
    static double Flown(double T) { return 450. * FMath::Square(FMath::Max(0., T - Launch)); }
    static FTransform ShipAt(double T)
    {
        const V Pin(-773., 0., -440.);
        const double Nose = T < Brace ? 16.7 * Climbing(T) : 5.;
        const FQuat Turned = FRotator(Nose, 0., 0.).Quaternion();
        V Place = Berth + Up * (380. * Ease(T, Lift + .6, Lift + 2.6)) + Pin - Turned.RotateVector(Pin);
        if (T >= Lift && T < Brace)
            Place += V(sin(T * 53.), sin(T * 47. + 1.), sin(T * 61. + 2.)) * (1.6 * Ease(T, Launch - .8, Launch) + .35);
        return FTransform(Turned, Place);
    }
    double Pull(double T) const
    {
        // The first try is not enough, and the bar takes most of it back.
        const double First = .35 * Ease(T, FirstPull, FirstPull + .75), Lost = .2 * Ease(T, FirstPull + .85, FirstPull + 1.25);
        return First - Lost + .85 * FMath::Pow(Ease(T, LastPull, LastPull + 1.35), 1.5);
    }
    Vessel::State Shape(double T) const
    {
        Vessel::State S;
        S.Place = ShipAt(T);
        S.Shown = T >= Weld;
        S.Hull = Ease(T, Weld + .7, Roots - .4);
        S.Keel = Ease(T, Roots + .5, Stones - .7);
        S.Ballast = FMath::Clamp((T - Stones - .5) / 3.6, 0., 1.);
        S.Fittings = Ease(T, Locked + 1.1, 59.9);
        S.Forge = T < Stones ? 0. : .02 + .98 * FMath::Pow(Ease(T, Forge - .5, Locked - .5), 1.3);
        S.Locks = Ease(T, Locked - .5, Locked);
        S.Lever = Pull(T);
        S.Power = Ease(T, Keel - .3, Keel + 3.4);
        S.Iris = Ease(T, Rings + 1.4, Rings + 3.2);
        // Slow at first, and then as fast as the eye can still follow.
        const double Run = FMath::Max(0., T - Rings);
        S.Spin = 22. * Run * Run * Run / (Run + 6.) + 4. * FMath::Max(0., T - Keel);
        S.Thrust = .16 * Ease(T, Lift + .4, Lift + 1.6) + .84 * Ease(T, Launch - .5, Launch + .5);
        S.Seconds = T;
        return S;
    }

    static double Drop(int I) { return Stones + 1.15 + .13 * I; }

    // Where one of the threads runs at this point of the story.
    static V Course(int I, double U, double T)
    {
        const double Aside = 41. * (I - 13.5), Wave = sin(I * 2.4);
        if (T < Weld)
        {
            const V P[4] = {V(380., Aside, 781.), V(130., Aside * 1.5, 640. + 60. * Wave), V(-190., Aside * .42, 130. + 34. * (I % 4)), V(-2300., Aside * 1.2, 760. + 80. * Wave)};
            return Curve(P, U) + V(0., 7. * sin(U * 13. - T * 5. + I), 9. * sin(U * 10. - T * 4.2 + 2. * I)) * sin(U * UE_DOUBLE_PI);
        }
        const bool Right = I >= 14;
        const double Front = Vessel::Front(Ease(T, Weld + .7, Roots - .4), I % 14);
        const V End = Berth + Vessel::Thread(I % 14, Right, Front);
        const V P[4] = {V(-4200., 2300. + Aside * 1.6, 1900. + 210. * Wave), V(-1900., 1300. + Aside, 1500. + 160. * Wave),
                        End + V(-160., (Right ? 1. : -1.) * 330. + 40. * Wave, 560. + 14. * (I % 14)), End};
        return Curve(P, U) + V(6., 12. * sin(U * 11. - T * 4. + I), 16. * sin(U * 9. - T * 3.4 + 2. * I)) * sin(U * UE_DOUBLE_PI);
    }

    void Spin(double T, const Lens &Cam)
    {
        Mesh M(false);
        const bool Indoors = T >= Unweave && T < Weld, Outside = T >= Weld && T < Roots + .1;
        if (Indoors || Outside)
            for (int I = 0; I < 28; ++I)
            {
                const double Start = Indoors ? Unweave + 1.4 + .16 * I : Weld - .6 + .03 * I;
                const double Until = Ease(T, Start, Start + (Indoors ? 4.6 : 1.1)), From = Outside ? Ease(T, Roots - 1.4, Roots - .2) : 0.;
                if (Until <= From)
                    continue;
                const Finish Core = Finish(Dyes[I % 7], 1., 0., 2.4), Halo(Dyes[I % 7], 1., 0., .26);
                constexpr int Steps = 56;
                V Last = Course(I, From, T), Edge = V::ZeroVector;
                for (int K = 1; K <= Steps; ++K)
                {
                    const V P = Course(I, FMath::Lerp(From, Until, K / double(Steps)), T);
                    const V Now = ((P - Last) ^ (Cam.Eye - P)).GetSafeNormal(), Was = Edge.IsZero() ? Now : Edge;
                    // Never thinner than a line on the screen.
                    const double Wide = 1.5 + .0011 * (P - Cam.Eye).Size();
                    M.Ribbon(Last, P, Was * Wide, Now * Wide, K * .1, K * .1 + .1, Core);
                    M.Ribbon(Last, P, Was * (Wide * 7.), Now * (Wide * 7.), K * .1, K * .1 + .1, Halo);
                    Last = P;
                    Edge = Now;
                }
            }
        // The way that the ship has come, in the last picture.
        if (T >= Far)
        {
            const V There = ShipFar(T), Off = HomeFar(T);
            V Last = Off;
            for (int K = 1; K <= 60; ++K)
            {
                const double U = K / 60.;
                const V P = FMath::Lerp(Off, There, U) + Up * (900. * sin(U * UE_DOUBLE_PI)), Edge = ((P - Last) ^ (Cam.Eye - P)).GetSafeNormal();
                M.Ribbon(Last, P, Edge * 26., Edge * 26., 0., 0., Finish(0xffb468, 1., 0., .75 * U * U));
                Last = P;
            }
        }
        M.Apply(Silk, Silk->GetMaterial(0));
        SilkLight->SetScalarParameterValue(TEXT("Power"), 1.f);
        SilkLight->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
        for (int I = 0; I < 3; ++I)
        {
            const bool On = Indoors ? T > Unweave + 1.5 : Outside;
            Runner[I]->SetVisibility(On);
            if (On)
                Runner[I]->SetWorldLocation(District + Course(5 + 9 * I, Indoors ? FMath::Clamp(.36 + .12 * I, 0., Ease(T, Unweave + 2., Unweave + 6.)) : .985, T) + Up * 20.);
            Runner[I]->SetIntensity((Indoors ? 9000. : 26000.) * (1. + .16 * sin(T * 7. + I * 2.)) * (Outside ? 1. - Ease(T, Roots - 1., Roots) : 1.));
            Runner[I]->SetLightColor(Finish(Dyes[I * 2]).Color);
        }
    }

    static V SignalAt(double T) { return FRotator(T < Far ? 22. : 10., T < Far ? 5. : -19., 0.).Vector() * 34000.; }
    static double Pulse(double T)
    {
        if (T >= Far)
            return .1 + 1.5 * Swell(T, Answer, Answer + .5, Answer + .9, Answer + 3.);
        double Sum = .16 * Ease(T, Signal, Signal + 1.);
        for (int I = 0; I < 3; ++I)
            Sum += Swell(T, Signal + 1.7 * I, Signal + 1.7 * I + .3, Signal + 1.7 * I + .45, Signal + 1.7 * I + 1.5) * (I ? .75 : 1.);
        return Sum;
    }

    // Light, dust and smoke in the air, all turned to the camera.
    void Weather(double T, const Shot &Out)
    {
        Mesh M(false), Puffs(false), Leaves(false);
        const Lens &Cam = Out.Camera;
        const V Sight = (Cam.Target - Cam.Eye).GetSafeNormal(), Wide = (Up ^ Sight).GetSafeNormal(), Tall = Sight ^ Wide;
        auto Mote = [&](V P, double Size, uint32 Dye, double Much) {
            if (Much > .01 && ((P - Cam.Eye) | Sight) > 30.)
                M.Glow(P, Wide * Size, Tall * Size, Finish(Dye, 1., 0., Much));
        };
        FRandomStream Pick(613);
        const FTransform Place = ShipAt(T);
        // The answer from the other side of the dark.
        const double Beat = Pulse(T);
        if (T >= Signal)
        {
            const V P = SignalAt(T);
            Mote(P, 150. + 240. * Beat, 0xd8fff0, 2.2 * FMath::Min(1., Beat * 2.));
            Mote(P, 700. + 1800. * Beat, 0x46e8b8, .5 * Beat);
            M.Glow(P, Wide * (2600. * Beat), Tall * 60., Finish(0x8affdc, 1., 0., .9 * Beat));
            M.Glow(P, Wide * 60., Tall * (2600. * Beat), Finish(0x8affdc, 1., 0., .7 * Beat));
        }
        Beacon->SetVisibility(T >= Helm && T < Glance);
        Beacon->SetWorldLocation(District + Berth + V(1250., -60., 520.));
        Beacon->SetIntensity(9000. * Beat);
        // Where each thread is made fast.
        if (T >= Weld && T < Roots)
            for (int I = 0; I < 28; ++I)
            {
                const double Hull = Ease(T, Weld + .7, Roots - .4), Front = Vessel::Front(Hull, I % 14), On = Swell(Hull, 0., .04, .96, 1.);
                const V P = Berth + Vessel::Thread(I % 14, I >= 14, Front);
                Mote(P, 26. + 6. * sin(T * 23. + I), 0xfff0c8, 1.7 * On);
                Mote(P, 105., Dyes[I % 7], .4 * On);
                for (int K = 0; K < 7; ++K)
                {
                    const double Age = FMath::Fmod(T * 1.3 + Pick.FRand(), 1.);
                    Mote(P + V(Pick.FRandRange(-90., 40.), Pick.FRandRange(-60., 60.), 30.) * Age - Up * (190. * Age * Age), 4.5 * (1. - Age), 0xffd28a, 2. * (1. - Age) * On);
                }
            }
        // Out of the dark below come the roots.
        if (T >= Roots && T < Stones)
            for (int I = 0; I < 60; ++I)
            {
                const double Age = FMath::Fmod(T * .35 + Pick.FRand(), 1.);
                Mote(V(Pick.FRandRange(-1300., 1300.), Pick.FRandRange(-420., 420.), -900. + 760. * Age), Pick.FRandRange(4., 11.), I % 3 ? 0x7fe0d0 : 0xb080ff, 1.4 * sin(Age * UE_DOUBLE_PI));
                if (I < 26)
                    Puffs.Puff(V(-1200. + 95. * I, Pick.FRandRange(-500., 500.), -760. + 160. * Age), Wide * 380., Tall * 240., FLinearColor(.16f, .13f, .26f), .22 * sin(Age * UE_DOUBLE_PI), I);
            }
        // Dust where a stone goes in, and sparks where the Forge comes home.
        for (int I = 0; I < UE_ARRAY_COUNT(Flying); ++I)
        {
            const double Age = (T - Drop(I)) / 1.4;
            if (Age > 0. && Age < 1.)
                for (int K = 0; K < 5; ++K)
                    Puffs.Puff(StoneEnd(I) + V(Pick.FRandRange(-70., 70.), 0., 40. + 90. * Age), Wide * (60. + 130. * Age), Tall * (50. + 100. * Age), FLinearColor(.5f, .42f, .4f),
                               .4 * (1. - Age) * Ease(Age, 0., .1), I + K);
        }
        if (const double Age = T - Locked; Age > 0. && Age < 2.2)
        {
            Mote(Berth + V(-1330., 0., 84.), 900., 0xffb060, 1.3 * exp(-Age * 5.));
            for (int I = 0; I < 150; ++I)
            {
                const double A = Pick.FRandRange(0., Tau), Fast = Pick.FRandRange(160., 760.), Life = Pick.FRandRange(.6, 2.);
                if (Age < Life)
                    Mote(Berth + V(-1330. + Pick.FRandRange(-200., 120.) * Age, cos(A) * (215. + Fast * Age), 84. + sin(A) * (215. + Fast * Age) - 420. * Age * Age), 7. * (1. - Age / Life), 0xffc070, 3.);
            }
        }
        // The claws open, and what lay on them for a moment falls away.
        if (T >= Claws && T < Keel)
            for (int I = 0; I < 40; ++I)
            {
                const double Age = (T - Claws - .7 - Pick.FRandRange(0., 1.)) / 1.6;
                if (Age > 0. && Age < 1.)
                    Puffs.Puff(V(-773. + 778. * (I % 3) + Pick.FRandRange(-90., 90.), Pick.FRandRange(-260., 260.), -150. - 260. * Age * Age), Wide * (50. + 120. * Age), Tall * (40. + 90. * Age),
                               FLinearColor(.42f, .34f, .34f), .4 * (1. - Age) * Ease(Age, 0., .12), I);
            }
        // Steam under the ship, driven out over the quay by the fire.
        if (T >= Lift && T < Brace)
        {
            const double Hot = Ease(T, Lift + .3, Lift + 1.2);
            const V Off = HomeOff(T);
            for (int I = 0; I < 70; ++I)
            {
                const double Age = FMath::Fmod(T * .5 + Pick.FRand(), 1.), A = Pick.FRandRange(-.9, .9), Fast = Pick.FRandRange(700., 2600.);
                const V P = V(-1500., 0., -160.) + Off - V(cos(A), sin(A) * 1.3, -.16) * (Fast * Age);
                Puffs.Puff(P, Wide * (120. + 460. * Age), Tall * (90. + 330. * Age), FMath::Lerp(FLinearColor(1.f, .55f, .25f), FLinearColor(.36f, .3f, .42f), float(FMath::Min(1., Age * 2.))),
                           .5 * Hot * FMath::Square(1. - Age) * Ease(Age, 0., .08), I * .7);
            }
        }
        // Cloud tears past while the ship breaks out of the sky.
        if (T >= Away + 2.5 && T < Far)
        {
            const double Much = Ease(T, Away + 2.5, Brace) * (1. - Ease(T, Brace + 3., Brace + 6.5));
            for (int I = 0; I < 60; ++I)
            {
                const double A = Pick.FRandRange(0., Tau), R = Pick.FRandRange(650., 2600.), X = 5200. - FMath::Fmod(Pick.FRandRange(0., 13000.) + T * 7200., 13000.);
                const V P = Place.GetLocation() + V(X, cos(A) * R, 260. + sin(A) * R);
                if ((P - Cam.Eye).Size() > 500.)
                    Puffs.Puff(P, Wide * R * .5, Tall * R * .3, FMath::Lerp(FLinearColor(.95f, .55f, .45f), FLinearColor(.2f, .2f, .42f), float(Ease(T, Brace, Brace + 5.))), .34 * Much, I);
            }
            for (int I = 0; I < 90; ++I)
            {
                const double A = Pick.FRandRange(0., Tau), R = Pick.FRandRange(500., 1900.), X = 4200. - FMath::Fmod(Pick.FRandRange(0., 9000.) + T * 9400., 9000.);
                const V P = Place.GetLocation() + V(X, cos(A) * R, 260. + sin(A) * R);
                const V Edge = (Ahead ^ (Cam.Eye - P)).GetSafeNormal();
                M.Glow(P, Ahead * 210., Edge * 1.8, Finish(I % 3 ? 0xcfe4ff : 0xffd8a8, 1., 0., .7 * Ease(T, Away + 3., Brace + 1.) * (1. - .7 * Ease(T, Brace + 5., Far))));
            }
        }
        // Dust in the evening light, and leaves that the branch lets go of.
        if (T < Hall || (T >= Weld && T < Lift))
            for (int I = 0; I < 90; ++I)
            {
                const double A = Pick.FRandRange(0., Tau);
                const V Near = Out.Hero.Feet + V(Pick.FRandRange(-420., 420.), Pick.FRandRange(-420., 420.), Pick.FRandRange(20., 330.));
                Mote(Near + V(20. * sin(.5 * T + A), 18. * cos(.4 * T + A), 14. * sin(.7 * T + 2. * A)), 1.1 + .4 * sin(I), 0xffd59a, .8 * (.5 + .5 * sin(T * 1.2 + A)));
            }
        if (T < Hall || (T >= Glance && T < Lever))
            for (int I = 0; I < 26; ++I)
            {
                const double Life = Pick.FRandRange(6., 10.), Age = FMath::Fmod(T + Pick.FRandRange(0., 10.), Life), A = Pick.FRandRange(0., Tau);
                const V Drop = Out.Hero.Feet + V(Pick.FRandRange(-1500., 1500.) + 50. * Age, Pick.FRandRange(-1300., 1300.) - 30. * Age, 760. - 92. * Age) + V(26. * sin(1.9 * Age + A), 34. * cos(1.6 * Age + A), 0.);
                if ((Drop - Cam.Eye).Size() > 170.)
                    Meadow::Terra::Leaf(Leaves, Drop, FRotator(50. * sin(2.1 * Age + A), 60. * Age + 90. * A, 40. * cos(1.7 * Age)).RotateVector(V(15., 0., 0.)), 4.5, 1.5, Finish(I % 3 ? 0x8d8276 : 0xa08a5a, .9, 0., .08));
            }
        // One of them comes down right in front of the hero.
        if (T >= Leaf && T < Hall)
        {
            const V P = LeafAt(T);
            Meadow::Terra::Leaf(Leaves, P, FRotator(35. * sin(T * 2.1), 40. * T, 30. * cos(T * 1.7)).RotateVector(V(9., 0., 0.)), 3., 1., Finish(0x9a9086, .9, 0., .12));
        }
        M.Apply(Air, Air->GetMaterial(0));
        Puffs.Apply(Mist, Mist->GetMaterial(0));
        Leaves.Apply(Falling, Falling->GetMaterial(0));
    }
    V LeafAt(double T) const
    {
        const double U = (T - Leaf) / (Hall - Leaf);
        return V(-1300. - 62. + 7. * sin(T * 1.6), 1500. - 43. - 5. * Body->Broad + 9. * sin(T * 2.), 256. + Body->Face - 118. * U);
    }

    static V StoneEnd(int I) { return Berth + V(-760. + 118. * I, 60. * sin(I * 1.9), 60.); }
    void Fly(double T)
    {
        for (int I = 0; I < UE_ARRAY_COUNT(Flying); ++I)
        {
            const double U = (T - Drop(I) + 2.3) / 2.3;
            const bool On = T >= Stones && U > 0. && U < 1.;
            Flying[I]->SetVisibility(On);
            if (!On)
                continue;
            // Low over the quay, right where the hero stands.
            const V P[4] = {V(-3300., 2300. + 90. * sin(I * 2.), 260.), V(-1500., 1900., 700. + 60. * (I % 3)), V(-300. + 60. * I, 760., 330. + 70. * (I % 4)), StoneEnd(I)};
            Flying[I]->SetWorldLocationAndRotation(District + Curve(P, U * U * .35 + U * .65), FRotator(140. * U + 40. * I, 90. * U * (I % 2 ? 1. : -1.), 70. * I));
        }
    }

    // What stays behind goes away from the ship. Beyond the reach of the sky it
    // also shrinks toward the camera, which looks the same.
    static V HomeOff(double T)
    {
        const double D = Flown(T);
        return -V(cos(FMath::DegreesToRadians(16.7)), 0., sin(FMath::DegreesToRadians(16.7))) * D;
    }
    static V ShipFar(double T) { return V(-900. + 260. * (T - Far), 0., 150.); }
    // In the wide shot the island recedes to the left of the wake.
    static V HomeFar(double T)
    {
        return FMath::Lerp(V(-2400., -12700., -700.), V(-5200., -16100., -1750.), Ease(T, Far - 2., Over + 4.));
    }
    void Leave(double T, const Lens &Cam)
    {
        const V Off = HomeOff(T);
        const double Small = FMath::Min(1., 33000. / (28000. + Off.Size()));
        for (const Rooted &R : Home)
        {
            FTransform At = R.Place;
            if (T >= Far)
            {
                const double Scale = FMath::Lerp(.27, .08, Ease(T, Far - 2., Over + 4.));
                At.SetLocation(HomeFar(T) + (At.GetLocation() + V(5000., 0., 0.)) * Scale);
                At.SetScale3D(At.GetScale3D() * Scale);
            }
            else if (T >= Launch)
            {
                At.SetLocation(Cam.Eye + (At.GetLocation() + Off - Cam.Eye) * Small);
                At.SetScale3D(At.GetScale3D() * Small);
            }
            if (R.Part == Reach)
                At.AddToTranslation(-Up * (1500. * (1. - Ease(T, Roots + .3, Stones - 1.4))));
            At.AddToTranslation(District);
            R.Part->SetWorldTransform(At);
        }
        for (int I = 0; Built && I < 6; ++I)
        {
            const double S = I % 2 ? 1. : -1., Open = Ease(T, Claws + .5 + .22 * (I / 2), Claws + 1.6 + .22 * (I / 2));
            const double Rise = Ease(T, Roots + 1.4, Stones - .9);
            const FTransform At(FRotator(0., S > 0. ? 0. : 180., 0.).Quaternion() * FQuat(Ahead, -FMath::DegreesToRadians(52. * Open + 40. * (1. - Rise))),
                                V(-773. + 778. * (I / 2), S * 156., -354. - 900. * (1. - Rise)) + Off + District);
            Hand[I]->SetWorldTransform(At);
        }
    }

    // --------------------------------------------------------------- the hero

    double DeckAt(double X) const
    {
        const double High = Vessel::Helm(*Body).GetLocation().Z;
        return FMath::Lerp(Vessel::Deck(FMath::Min(X, 776.)), High, Ease(X, 742., 800.));
    }
    // Nobody stands still. Breath, weight and eyes go on in every picture.
    static void Live(double T, Actor &Hero)
    {
        const double Breath = sin(T * 1.75);
        Hero.Stow = 1.;
        Hero.Breath = .5 * Breath;
        Hero.Sway = V(1.3 * sin(T * .71), 2.6 * sin(T * .47 + 1.), .5 * Breath - .6);
        Hero.Bank = 1.4 * sin(T * .47 + 1.);
        Hero.Twist = 2. * sin(T * .39);
        Hero.Look = 3.2 * sin(T * .53);
        Hero.Tip = 1.6 * sin(T * .61);
        Hero.Shrug = .5 * Breath;
        Hero.Eyes = FVector2D(.18 * sin(T * .9), .08 * sin(T * 1.3));
        const double Blink = FMath::Fmod(T + .6 * sin(T * .31), 3.9);
        Hero.Lids = Swell(Blink, .1, .17, .2, .33);
    }
    void AtHelm(double T, Actor &Hero, const FTransform &Place) const
    {
        const FTransform Stand = Vessel::Helm(*Body) * Place;
        Hero.Feet = Stand.GetLocation();
        Hero.Heading = 0.;
        Hero.Gather = .15;
    }
    void Take(double T, Actor &Hero, const FTransform &Place, double Much) const
    {
        const double Bar = Pull(T);
        Hero.Reach = Hero.Grasp = Much;
        Hero.Palm = Place.TransformPosition(Vessel::Grip(Bar, false));
        Hero.Hold = Place.TransformPosition(Vessel::Grip(Bar, true));
        Hero.Wrist = FRotator(84., 0., 0.);
        Hero.HoldWrist = FRotator(-84., 0., 0.);
    }

    void Perform(double T, Actor &Hero) const
    {
        Live(T, Hero);
        const FTransform Place = ShipAt(T);
        if (T < Hall)
        {
            // On the quay, with home and the dying branch ahead.
            Hero.Feet = V(-1300., 1500., Ground(-1300., 1500.));
            Hero.Heading = 180.;
            const double Lifted = Swell(T, 1.6, 3.4, 5.2, 7.);
            Hero.Nod = -9. * Lifted;
            Hero.Shrug += 1.5 * Lifted - 3. * Swell(T, 5., 6., 6.4, 7.4);
            Hero.Breath += .5 * Swell(T, 1., 2.6, 3., 4.4) - .7 * Swell(T, 4.6, 5.8, 6.1, 7.2);
            if (T >= Leaf)
            {
                // The eyes find the leaf and go down with it.
                const double U = (T - Leaf) / (Hall - Leaf), Found = Ease(T, Leaf + .5, Leaf + 1.3);
                Hero.Nod = FMath::Lerp(-4., -13. + 36. * U, Found);
                Hero.Eyes = FMath::Lerp(Hero.Eyes, FVector2D(.55 + .12 * sin(T * 2.), .5 - 1.2 * U), Found);
                Hero.Look += (11. + 2. * sin(T * 2.)) * Found;
                Hero.Lean = 3. * U;
                Hero.Breath -= .8 * Swell(T, 11.8, 12.8, 13., 14.);
                Hero.Lids = FMath::Max(Hero.Lids, .3 * Ease(T, 11., 12.6));
            }
        }
        else if (T < Weld)
        {
            // Into the hall of the Loom, and still before it.
            const double Left = ToLoom.Left(T), Walk = ToLoom.Walk(T);
            Hero.Feet = V(-70. - Left, 0., 0.);
            Hero.Steps = 100. - Left / Actor::StepLength;
            Hero.Walk = Walk;
            const double Beat = sin(Hero.Steps * Tau) * Walk;
            Hero.Sway += V(3. * Walk, 3. * Beat, -2. * Beat * Beat);
            Hero.Bank += 2.5 * Beat;
            Hero.Lean = 4. * Walk;
            Hero.Nod = -7. * Ease(T, 18.5, 20.5);
            // It comes loose all at once. A step of weight back, and a hand up.
            const double Start = Swell(T, Unweave + .5, Unweave + .9, Unweave + 1.2, Unweave + 2.8);
            Hero.Sway += V(-9. * Start, -3. * Start, -5. * Start);
            Hero.Lean -= 7. * Start;
            Hero.Breath += .9 * Start;
            Hero.Shrug += 4. * Start;
            Hero.Eyes.Y += .5 * Ease(T, Unweave + .6, Unweave + 1.6);
            Hero.Look += 13. * sin((T - Unweave) * .9) * Swell(T, Unweave + 1.5, Unweave + 2.6, Threads, Threads + 1.);
            // The threads pass over the head. The hero turns after them and
            // lets one run through the fingers.
            const double After = Ease(T, Threads + .4, Threads + 2.6);
            Hero.Nod -= 13. * After;
            Hero.Look += 22. * sin((T - Threads) * .8) * After;
            Hero.Twist += 12. * sin((T - Threads) * .8) * After;
            Hero.Reach = Swell(T, Threads + .8, Threads + 2.4, Threads + 5.4, Threads + 7.);
            Hero.Palm = Hero.Feet + V(38. * Body->Reach, -46. + 9. * sin(T * 1.1), 213. + Body->Taller + 5. * sin(T * 1.7));
            Hero.Wrist = FRotator(-20., -8., -30.);
        }
        else if (T < Whole)
        {
            // Small on the quay, beside what is growing there.
            const bool Late = T >= Forge;
            Hero.Feet = Late ? V(-1040., 700., 14.) : V(-190., 760., 14.);
            Hero.Heading = -90.;
            if (T < Roots)
            {
                Hero.Look += 26. * sin((T - Weld) * .55 - .5);
                Hero.Nod = -9.;
                Hero.Sway.X += 5. * Swell(T, 37., 38.5, 40., 41.5);
                Hero.Lean += 3. * Swell(T, 37., 38.5, 40., 41.5);
            }
            else if (T < Stones)
            {
                Hero.Nod = 14.;
                Hero.Lean = 7. + 3. * sin(T * .9);
            }
            else if (!Late)
            {
                // The first stones come too close for comfort.
                const double Duck = Swell(T, Stones + .55, Stones + .95, Stones + 1.5, Stones + 2.6);
                Hero.Crouch = 34. * Duck;
                Hero.Lean = 26. * Duck;
                Hero.Nod = 22. * Duck - 12. * Ease(T, Stones + 2.2, Stones + 3.2);
                Hero.Twist += 14. * Duck;
                Hero.Bank -= 8. * Duck;
                Hero.Lids = FMath::Max(Hero.Lids, .8 * Swell(T, Stones + .7, Stones + .9, Stones + 1.1, Stones + 1.5));
                Hero.Reach = Swell(T, Stones + .45, Stones + .85, Stones + 1.7, Stones + 2.6);
                Hero.Palm = Hero.Feet + V(-34., -32. * Body->Reach, 218. + Body->Taller - 40. * Duck);
                Hero.Wrist = FRotator(-10., 0., -70.);
            }
            else
            {
                // Heat on the face when the Forge goes home, and a blow in the ground.
                const double Heat = Swell(T, Locked - .9, Locked - .1, Locked + .4, Locked + 1.4), Blow = T > Locked ? exp(-(T - Locked) * 4.) * sin((T - Locked) * 17.) : 0.;
                Hero.Look -= 34. * Ease(T, Forge, Forge + 1.);
                Hero.Lean = -8. * Heat;
                Hero.Sway += V(-8. * Heat - 7. * Blow, 0., -6. * Heat - 6. * Blow);
                Hero.Nod = 9. * Heat;
                Hero.Reach = Heat;
                Hero.Palm = Hero.Feet + V(-26., -41. * Body->Reach, 207. + Body->Face);
                Hero.Wrist = FRotator(-10., 0., -76.);
                Hero.Lids = FMath::Max(Hero.Lids, .5 * Heat);
            }
        }
        else if (T < Helm)
        {
            const double Left = ToHelm.Left(T), Walk = ToHelm.Walk(T), X = 853. - Left;
            Hero.Feet = Place.TransformPosition(V(X, 0., DeckAt(X)));
            Hero.Steps = 100. - Left / Actor::StepLength;
            Hero.Walk = Walk;
            const double Beat = sin(Hero.Steps * Tau) * Walk;
            Hero.Sway += V(3. * Walk, 3. * Beat, -2. * Beat * Beat);
            Hero.Look += 17. * Swell(T, 58.5, 59.6, 60.4, 61.6) - 12. * Swell(T, 61., 61.8, 62.3, 63.2);
            Hero.Nod = -5.;
        }
        else if (T < Glance)
        {
            AtHelm(T, Hero, Place);
            // Light, far away. The breath stops before there is a word for it.
            const double Seen = Ease(T, Signal + .35, Signal + 1.), Hold = Swell(T, Signal + .3, Signal + .8, Signal + 1.6, Signal + 3.2);
            Hero.Breath = FMath::Lerp(Hero.Breath, .9, Hold);
            Hero.Shrug += 3. * Hold - 2.5 * Swell(T, Signal + 2.2, Signal + 3.6, Signal + 4., Signal + 6.);
            Hero.Nod = FMath::Lerp(6., -7., Seen);
            Hero.Look = FMath::Lerp(Hero.Look, -4. + .6 * Hero.Look, Seen);
            Hero.Sway.X += 7. * Ease(T, Signal + .9, Signal + 2.4);
            Hero.Lean = 4. * Ease(T, Signal + .9, Signal + 2.4);
            Hero.Eyes = FMath::Lerp(Hero.Eyes, FVector2D(-.05, .22), Seen);
            Hero.Lids = FMath::Max(Hero.Lids * (1. - Hold), .0);
        }
        else if (T < Lever)
        {
            // One look back over the shoulder. Then the head comes round again.
            AtHelm(T, Hero, Place);
            const double Back = Swell(T, Glance + .1, Glance + 1.5, Glance + 4.6, Glance + 6.4);
            const double Chest = Swell(T, Glance + .45, Glance + 1.8, Glance + 4.3, Glance + 5.8);
            Hero.Look = 56. * Back + 2. * sin(T * .7);
            Hero.Twist = 26. * Chest;
            Hero.Bank += 3. * Back;
            Hero.Nod = 5. * Back - 3.;
            Hero.Eyes = FVector2D(.8 * Swell(T, Glance, Glance + .5, Glance + 5.2, Glance + 6.7), .05 * sin(T));
            Hero.Shrug -= 3. * Swell(T, Glance + 2.6, Glance + 3.8, Glance + 4.4, Glance + 5.8);
            Hero.Breath -= .8 * Swell(T, Glance + 2.4, Glance + 3.8, Glance + 4.2, Glance + 5.6);
            Hero.Lids = FMath::Max(Hero.Lids, Swell(T, Glance + 4.3, Glance + 4.7, Glance + 5., Glance + 5.6));
        }
        else if (T < Claws)
        {
            AtHelm(T, Hero, Place);
            Take(T, Hero, Place, Ease(T, Lever + .3, Lever + 1.4));
            const double Set = Ease(T, Lever + 1.2, FirstPull), One = Swell(T, FirstPull - .1, FirstPull + .5, FirstPull + .8, FirstPull + 1.3);
            const double Slip = Swell(T, FirstPull + .85, FirstPull + 1.15, FirstPull + 1.3, FirstPull + 1.9), Two = Ease(T, LastPull - .25, LastPull + 1.2);
            const double Strain = FMath::Max(One, Swell(T, LastPull - .2, LastPull + .4, LastPull + 1., LastPull + 1.5)), Shake = Strain * sin(T * 37.) * sin(T * 23.);
            const double Done = Ease(T, LastPull + 1.35, LastPull + 2.4);
            // The slack goes out of the arms before the bar moves at all. The
            // hips start each pull, then the ribs, and the shoulders run on.
            const double Slack = FMath::Max(Swell(T, FirstPull - .42, FirstPull - .12, FirstPull, FirstPull + .4), Swell(T, LastPull - .42, LastPull - .12, LastPull, LastPull + .4));
            const double Hips = FMath::Max(One, Ease(T, LastPull - .3, LastPull + 1.05)), Caught = T > LastPull + 1.3 ? exp(-(T - LastPull - 1.3) * 5.) * sin((T - LastPull - 1.3) * 11.) : 0.;
            Hero.Sway += V(9. * Set - 5. * Slack - 15. * Hips + 9. * Slip - 13. * Two + 9. * Done - 6. * Caught, 1.5 * Shake, -5. * Set - 3. * Slack - 5. * One - 11. * Two + 6. * Done);
            Hero.Lean = 10. * Set - 4. * Slack - 10. * One + 12. * Slip - 20. * Two + 13. * Done - 8. * Caught;
            Hero.Crouch = 6. * Set + 6. * One + 9. * Two * (1. - Done);
            Hero.Nod = 9. * Set + 6. * One + 7. * Slip - 5. * Done;
            Hero.Breath = .8 * Strain - .9 * Slip - .8 * Done + .4 * sin(T * 3.) * (1. - Strain);
            Hero.Shrug = 5. * Strain - 5. * Slack - 2. * Done + Shake;
            Hero.Twist += 5. * One - 6. * Two * (1. - Done);
            Hero.Lids = FMath::Max(Hero.Lids, .6 * Strain);
        }
        else if (T < Glow)
        {
            AtHelm(T, Hero, Place);
            Take(T, Hero, Place, 1.);
            Hero.Sway.X -= 12.;
            Hero.Nod = 4.;
        }
        else if (T < Brace)
        {
            AtHelm(T, Hero, Place);
            Take(T, Hero, Place, 1.);
            // The light comes up from below and the deck begins to hum.
            Hero.Nod = 5. - 9. * Ease(T, Glow + 1.2, Glow + 2.8);
            const double Hum = Ease(T, Glow, Lift), Wind = Ease(T, Lift + .5, Launch), Push = Ease(T, Launch, Launch + .8);
            // The floor goes first and the hero is thrown back before leaning
            // into it. While it rises, the knees take the weight.
            const double Thrown = Swell(T, Launch - .02, Launch + .22, Launch + .3, Launch + .95), Rise = Swell(T, Lift + .6, Lift + 1.1, Lift + 1.7, Lift + 2.7);
            Hero.Sway += V(-9. - 5. * Push - 15. * Thrown, .5 * sin(T * 31.) * Hum, .5 * sin(T * 37.) * Hum - 4. * Rise - 5. * Thrown);
            Hero.Crouch = 8. * Rise + 6. * Push;
            Hero.Nod += 6. * Rise - 11. * Swell(T, Launch + .12, Launch + .4, Launch + .5, Launch + 1.2);
            Hero.Breath += .8 * Swell(T, Glow + 1., Glow + 2.4, Glow + 2.8, Lift);
            Hero.Eyes = FMath::Lerp(Hero.Eyes, FVector2D(0., .15), Hum);
            Hero.Lids = FMath::Max(Hero.Lids, .28 * Ease(T, Glow + 2., Lift));
            Hero.Lean = 5. * Wind + 9. * Push - 17. * Thrown;
            Hero.Gust = V(-170. * Wind - 620. * Push, 40. * sin(T * 2.3), 30. * sin(T * 3.1));
        }
        else if (T < Far)
        {
            AtHelm(T, Hero, Place);
            Take(T, Hero, Place, 1.);
            // Pressed back and braced, until the air is gone and it is quiet.
            const double Calm = Ease(T, Brace + 4., Brace + 7.5), Rough = 1. - Calm;
            Hero.Sway += V(-17. * Rough - 4., 2.4 * sin(T * 13.) * Rough + 1.2 * sin(T * 29.) * Rough, -6. * Rough + 1.3 * sin(T * 23.) * Rough);
            // The push comes in steps. When it eases off, everything floats up.
            const double Kick = Rough * FMath::Pow(.5 + .5 * sin(T * 5.1 + 2. * sin(T * 1.7)), 3.), Float = Swell(T, Brace + 5.2, Brace + 6., Brace + 6.3, Brace + 8.);
            Hero.Crouch = 9. * Rough + 5. * Kick;
            Hero.Lean = 13. * Rough + 1. - 6. * Kick - 5. * Float;
            Hero.Sway += V(-5. * Kick + 4. * Float, 0., 4. * Float);
            Hero.Nod = 9. * Rough - 6. * Calm;
            Hero.Shrug += 4. * Rough - 4. * Swell(T, Brace + 5., Brace + 6.6, Brace + 7., Brace + 8.6);
            Hero.Breath += .6 * Rough - 1. * Swell(T, Brace + 5., Brace + 6.6, Brace + 7., Brace + 8.6);
            Hero.Lids = FMath::Max(Hero.Lids, .35 * Rough);
            Hero.Gust = V(-720. * Rough, 90. * sin(T * 3.7) * Rough, 60. * sin(T * 4.3) * Rough);
        }
        else
        {
            Hero.Feet = V(-9000., 0., -20000.);
        }
    }

    // ------------------------------------------------------------- the camera

    void Frame(double T, Shot &Out) const
    {
        Lens &Cam = Out.Camera;
        const V Feet = Out.Hero.Feet;
        const FTransform Place = ShipAt(T);
        const double Drift = .8 * sin(T * .9) + .5 * sin(T * 1.7), High = Body->Face;
        auto Move = [&](int Cut, double From, double To, Lens A, Lens B) {
            const double U = Ease(T, From, To);
            Out.Cut = Cut;
            Cam = {FMath::Lerp(A.Eye, B.Eye, U) + Up * (Drift * .5), FMath::Lerp(A.Target, B.Target, U), FMath::Lerp(A.View, B.View, U),
                   A.Focus > 0. ? FMath::Lerp(A.Focus, B.Focus, U) : 0., A.Stop, FMath::Lerp(A.Roll, B.Roll, U)};
        };
        if (T < Leaf)
            Move(1, -1., Leaf + 1., {Feet + V(420., 150., 96.), Feet + V(-2200., -330., 560.), 56., 480., 6.}, {Feet + V(610., 230., 205.), Feet + V(-2200., -330., 760.), 60., 700., 6.});
        else if (T < Hall)
            Move(2, Leaf, Hall, {Feet + V(-212., 58., 212. + High), Feet + V(0., -14., 209. + High), 38., 0., 3.}, {Feet + V(-180., 42., 207. + High), Feet + V(0., -12., 206. + High), 35., 0., 3.});
        else if (T < 18.2)
            Move(3, Hall - .5, 19., {V(-1290., 330., 86.), V(260., 0., 330.), 66., 0., 9.}, {V(-1010., 250., 150.), V(340., 0., 380.), 66., 0., 9.});
        else if (T < Unweave)
            Move(4, 18., Unweave + .5, {V(215., -205., 214. + High), Feet + V(8., 0., 182. + High), 46., 0., 4.}, {V(128., -135., 206. + High), V(-66., 0., 194. + High), 40., 0., 4.});
        else if (T < 24.9)
            Move(5, Unweave, 25.6, {V(-520., 230., 165.), V(420., 0., 400.), 64., 0., 9.}, {V(-660., 60., 205.), V(420., 0., 470.), 68., 0., 9.});
        else if (T < Threads)
            Move(6, 24.6, Threads + .4, {V(170., -560., 660.), V(390., 40., 700.), 50., 0., 6.}, {V(60., -330., 620.), V(380., 160., 770.), 56., 0., 6.});
        else if (T < 31.5)
            Move(7, Threads, 32., {V(190., 170., 118.), Feet + V(-30., -10., 232.), 62., 0., 6.}, {V(150., 120., 112.), Feet + V(-120., -10., 268.), 66., 0., 6.});
        else if (T < Weld)
            Move(8, 31.4, Weld + .4, {V(-640., -170., 104.), Feet + V(0., 0., 330.), 62., 0., 8.}, {V(-880., -80., 122.), Feet + V(0., 0., 390.), 66., 0., 8.});
        else if (T < 38.7)
            Move(9, Weld, 39.4, {V(620., 1880., 300.), V(-620., 120., 330.), 62., 1300., 10.}, {V(800., 1700., 350.), V(-400., 80., 310.), 62., 1300., 10.});
        else if (T < Roots)
            Move(10, 38.5, Roots + .3, {V(2250., 1560., 640.), V(150., 60., 300.), 54., 0., 10.}, {V(2480., 1240., 580.), V(250., 0., 330.), 54., 0., 10.});
        else if (T < Stones)
            Move(11, Roots, Stones, {V(-1500., -760., -900.), V(-300., 60., -150.), 66., 0., 11., -5.}, {V(1050., -900., -760.), V(150., 40., -120.), 66., 0., 11., 4.});
        else if (T < Forge)
            Move(12, Stones, Forge + .3, {Feet + V(330., 330., 120.), Feet + V(-120., -190., 190.), 62., 0., 7.}, {Feet + V(250., 410., 175.), Feet + V(60., -420., 220.), 64., 0., 7.});
        else if (T < Whole)
            Move(13, Forge - .2, Whole, {V(-1330., 1560., 215.), V(-1390., 100., 240.), 58., 0., 10.}, {V(-1210., 1440., 190.), V(-1250., 100., 236.), 54., 0., 10.});
        else if (T < 60.3)
            Move(14, Whole - .3, 61., {V(-1900., 2300., 260.), V(-100., 0., 280.), 56., 0., 11.}, {V(300., 2700., 900.), V(150., 0., 300.), 58., 0., 11.});
        else if (T < Helm)
            Move(15, 60.2, Helm + .4, {V(1170., 270., 470.), Feet + V(0., 0., 168.), 46., 0., 7.}, {V(1160., 160., 500.), Feet + V(0., 0., 182. + High), 42., 0., 6.});
        else if (T < Face)
            Move(16, Helm, Face + .5, {Feet + V(-262., 108., 146.), Feet + V(2000., -170., 862.), 48., 270., 9.}, {Feet + V(-222., 90., 143.), Feet + V(2000., -170., 900.), 45., 235., 9.});
        else if (T < Glance)
            Move(17, Face, Glance, {Feet + V(206., -52., 213. + High), Feet + V(4., 0., 209. + High), 36., 0., 3.}, {Feet + V(182., -40., 213. + High), Feet + V(6., 0., 211. + High), 33., 0., 3.});
        else if (T < Lever)
            Move(18, Glance, Lever, {Feet + V(182., 128., 214. + High), Feet + V(-60., 14., 190. + High), 50., 210., 5.}, {Feet + V(226., 176., 224. + High), Feet + V(-120., 26., 196. + High), 54., 280., 7.});
        else if (T < 80.3)
            Move(19, Lever, 80.6, {Feet + V(178., 128., 168.), Feet + V(52., 0., 138.), 38., 0., 4.}, {Feet + V(152., 108., 172.), Feet + V(52., 0., 140.), 35., 0., 4.});
        else if (T < 83.7)
            Move(20, 80., 84., {Feet + V(232., -150., 150.), Feet + V(18., 0., 177. + .5 * High), 51., 0., 5., 0.}, {Feet + V(204., -118., 158.), Feet + V(4., 0., 178. + .5 * High), 49., 0., 5., -3.});
        else if (T < Claws)
            Move(21, 83.6, Claws + .4, {Feet + V(-170., 210., 236.), Feet + V(60., 0., 150.), 50., 0., 6.}, {Feet + V(-230., 250., 262.), Feet + V(60., 0., 154.), 52., 0., 6.});
        else if (T < Keel)
            Move(22, Claws, Keel, {V(-320., -1180., -470.), V(-40., -60., -210.), 62., 0., 11.}, {V(-110., -1080., -540.), V(40., -40., -200.), 62., 0., 11.});
        else if (T < Rings)
            Move(23, Keel, Rings, {V(1050., -820., -430.), V(460., 0., -100.), 58., 0., 10.}, {V(-1250., -980., -330.), V(-1000., 0., 60.), 62., 0., 10.});
        else if (T < Glow)
            Move(24, Rings, Glow, {V(-2620., 470., 390.), V(-1330., 0., 240.), 40., 0., 9.}, {V(-2330., 210., 310.), V(-1330., 0., 236.), 38., 0., 9.});
        else if (T < Lift)
            Move(25, Glow, Lift + .2, {Feet + V(210., 66., 196. + High), Feet + V(4., 0., 205. + High), 38., 0., 3.}, {Feet + V(180., 50., 196. + High), Feet + V(4., 0., 208. + High), 34., 0., 3.});
        else if (T < Fire)
            Move(26, Lift - .2, Fire + .3, {V(1500., 2350., -260.), V(60., 0., 300.), 62., 0., 12.}, {V(1750., 2500., -180.), V(120., 0., 640.), 64., 0., 12.});
        else if (T < Away)
            Move(27, Fire, Away + .2, {Place.TransformPosition(V(-1950., 560., 330.)), Place.TransformPosition(V(-1420., 0., 80.)), 54., 0., 7.},
                 {Place.TransformPosition(V(-1700., 660., 300.)), Place.TransformPosition(V(-1300., 0., 100.)), 58., 0., 7.});
        else if (T < Brace)
        {
            // Beside the ship at first. Then it is faster than the eye.
            const double U = Ease(T, Away - .4, Brace + 2.), V0 = Ease(T, 110.8, Brace + 1.);
            Out.Cut = 28;
            const V Mid = Place.GetLocation();
            Cam.Eye = Mid + FMath::Lerp(V(1650., 3350., 140.), V(-1700., 3300., -250.), U) + V(-3400., 600., -900.) * V0;
            Cam.Target = Mid + FMath::Lerp(V(0., 0., 220.), V(500., 0., 260.), U);
            Cam.View = 56.;
            Cam.Stop = 14.;
            Cam.Eye += V(sin(T * 31.), sin(T * 37.), sin(T * 43.)) * (7. * Swell(T, Away, Away + .4, Away + 1., Away + 4.));
        }
        else if (T < Far)
        {
            Move(29, Brace, Far, {Feet + V(236., -96., 196. + High), Feet + V(-60., 26., 186. + High), 58., 250., 8.}, {Feet + V(286., -150., 226. + High), Feet + V(-60., 34., 190. + High), 56., 320., 8.});
            const double Rough = 1. - Ease(T, Brace + 3., Brace + 6.5);
            Cam.Eye += V(0., sin(T * 41.), sin(T * 47. + 1.)) * (1.5 * Rough);
        }
        else
            Move(30, Far - 1., Over + 5., {V(-9800., 11800., 2600.), V(2300., -4600., 1350.), 58., 0., 22.}, {V(-10900., 13100., 3000.), V(2500., -4600., 1700.), 58., 0., 22.});
        // The ground feels the Forge come home and the fire take hold.
        const double Shock = (T > Locked && T < Whole ? 11. * exp(-(T - Locked) * 4.) : 0.) + (T > Launch && T < Away ? 5. : 0.);
        Cam.Eye += V(0., sin(T * 61.) * Shock, sin(T * 73. + 1.) * Shock);
    }

    void Light(double T, Shot &Out) const
    {
        Mood &L = Out.Light;
        // One low sun behind home. Everything else is lit by what shines.
        L.SunYaw = -35.;
        L.SunPitch = -13.;
        L.Sun = 5.4;
        L.SunTint = FLinearColor(1.f, .64f, .36f);
        L.Sky = 1.;
        L.Bounce = L.Fill = 0.;
        L.Face = 1.1;
        L.Rim = 3.4;
        L.RimTint = FLinearColor(1.f, .7f, .45f);
        L.Air = FLinearColor(.36f, .24f, .34f);
        L.Veil = 3200.;
        L.Density = .05;
        L.Haze = .34;
        L.Bloom = .4;
        L.Shadows = 7000.;
        Out.Sky = 1;
        if (T >= Hall && T < Weld)
        {
            Out.Sky = 2;
            L.SunYaw = 51.;
            L.SunPitch = -32.;
            L.SunTint = Finish(0xffd6a6).Color;
            L.Sun = 2.9;
            L.Sky = .86;
            L.RimTint = Finish(0xffc975).Color;
            L.Face = 1.4;
            L.Air = Finish(0x454673).Color;
            L.Veil = 690.;
            L.Density = .083;
            L.Haze = .39;
            L.Bloom = .3;
            L.Shadows = 4900.;
        }
        else if (T >= Roots && T < Stones)
        {
            L.Sky = .8;
            L.Air = FLinearColor(.1f, .1f, .22f);
            L.Veil = 1200.;
        }
        else if (T >= Brace)
        {
            const double Gone = T >= Far ? 1. : Ease(T, Brace, Brace + 6.);
            Out.Sky = 3;
            L.Sun = FMath::Lerp(4.2, 1.5, Gone);
            L.SunTint = FMath::Lerp(FLinearColor(1.f, .6f, .38f), FLinearColor(.62f, .74f, 1.f), float(Gone));
            L.Sky = FMath::Lerp(.9, .7, Gone);
            L.Air = FLinearColor(.02f, .03f, .08f);
            L.Haze = .12;
            L.Rim = 2.6;
            L.RimTint = FMath::Lerp(FLinearColor(1.f, .62f, .35f), FLinearColor(.5f, .9f, .86f), float(Gone));
            L.Shadows = 5000.;
        }
        if (T >= Glow && T < Lift)
            L.Bloom = .4 + .3 * Ease(T, Glow + 1., Lift);
    }

    void Play(double Now, Shot &Out) override
    {
        const bool Alone = Now < 0.;
        const double T = Alone ? 0. : Now;
        Perform(T, Out.Hero);
        Frame(T, Out);
        Light(T, Out);
        if (Alone)
        {
            // The quay without the hero, while the player is away.
            const V Feet = Out.Hero.Feet;
            Out.Hero = {};
            Out.Hero.Feet = V(-9000., 0., -20000.);
            Out.Cut = 40;
            const double On = 1. - exp(Now / 40.);
            Out.Camera = {Feet + V(900. - 260. * On, 210., 150. + .8 * sin(Now * .9)), Feet + V(-2200., -330., 640.), 56., 0., 9.};
        }
        else
        {
            Out.Dark = 1. - Ease(T, 0., 1.4);
            // The two halls and the void do not touch each other.
            for (const double Edge : {Hall, Weld})
                Out.Dark = FMath::Max(Out.Dark, Swell(T, Edge - .32, Edge - .02, Edge + .06, Edge + .5));
        }
        const bool Indoors = T >= Hall && T < Weld, Dark = T >= Brace;
        if (T >= Hall)
            Complete();
        if (Built)
            Machine.Show(Indoors);
        for (const Rooted &R : Home)
            R.Part->SetVisibility(!Indoors);
        Water->SetVisibility(!Indoors && !Dark);
        if (Built)
        {
            for (auto *Part : Hand)
                Part->SetVisibility(T >= Roots && !Dark);
            Reach->SetVisibility(T >= Roots && !Dark);
        }
        for (auto *Part : Evening)
            Part->SetVisibility(!Indoors && !Dark);
        for (auto *Part : Void)
            Part->SetVisibility(Dark);
        for (int I = 0; I < 2; ++I)
            Window[I]->SetIntensity(Indoors || T >= Launch ? 0. : 90000. * (1. + .04 * sin(T * 3. + I)));
        if (Indoors)
        {
            // What was woven runs back out of the cloth, row by row.
            const double Undone = Ease(T, Unweave + .6, Weld - 1.);
            const double Rush = FMath::Square(FMath::Max(0., T - Unweave - .4)) * .22;
            Machine.Turn({T, 24. - FMath::Min(Rush, 24.), 1. - Undone, 0., 0., V(55., -28., 202. + 420. * Ease(T, Unweave, Unweave + 2.))}, Out.Camera);
        }
        Vessel::State State = Shape(T);
        if (T >= Far)
            State.Place = FTransform(FRotator(4., 0., 0.), ShipFar(T));
        if (Built)
        {
            Ship.Pose(State);
            Fly(T);
        }
        Leave(T, Out.Camera);
        Spin(T, Out.Camera);
        Weather(T, Out);
    }
};
} // namespace

static const Billing DepartureBilling(TEXT("Departure"), TEXT("The Vessel departs"), TEXT("The Vessel waits at the dock."),
                                      []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<Departure, ESPMode::ThreadSafe>(); });
} // namespace Cinema

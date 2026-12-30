#include "Cinema.h"
#include "Async/ParallelFor.h"
#include "Components/PointLightComponent.h"
#include "HavenLand.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Preferences.h"

// The Haven is found. The hero walks out of a dark wood into a clearing with
// old stones, lays a hand on a cold hearth, and sees what could stand here.
// +X leads from the wood to the hearth at the middle of the set and on up the
// hill. The rooms of the vision are the rooms of the Haven, built by the same
// code as the map, and the light reaches them in the order of its tree.
namespace Cinema
{
namespace
{
using namespace Vale;

struct Haven final : Film, HavenLand
{
    Mesh Vault{false}, Hills{false}, Rays{false}, Glade{false}, Paths{false}, Sweep{false};
    double Grown[Rooms] = {}, Left[Rooms] = {};
    double Longest = 0., Strike = 0.;
    // The marks of the sequence.
    double Clear = 0., Near = 0., Touch = 0., Spread = 0., Wane = 0., Gone = 0., Kindle = 0., Rest = 0.;
    Trek Way;

    TArray<UProceduralMeshComponent *> Wild, Dreams;
    UProceduralMeshComponent *Fire = nullptr, *Embers = nullptr, *Flock = nullptr, *Shafts = nullptr, *Haze = nullptr,
                             *Smoke = nullptr, *Storm = nullptr;
    UMaterialInstanceDynamic *FireSkin = nullptr, *SweepLight = nullptr, *StormLight = nullptr, *RingLight = nullptr, *PathLight = nullptr, *MarkLight = nullptr;
    TArray<UMaterialInstanceDynamic *> DreamSkin;
    UPointLightComponent *HearthLamp = nullptr, *FaceLamp = nullptr, *HallLamp[3] = {}, *ForgeLamp = nullptr;

    const TCHAR *Sequence() const override { return TEXT("/Game/Scenes/S_Haven.S_Haven"); }
    bool Cue(const TMap<FName, double> &Named, const Trek &Walked) override
    {
        Way = Walked;
        const TPair<const TCHAR *, double *> Known[] = {{TEXT("Clear"), &Clear}, {TEXT("Near"), &Near},     {TEXT("Touch"), &Touch},
                                                        {TEXT("Spread"), &Spread}, {TEXT("Strike"), &Strike}, {TEXT("Wane"), &Wane},
                                                        {TEXT("Gone"), &Gone},   {TEXT("Kindle"), &Kindle}, {TEXT("Rest"), &Rest}};
        for (const auto &[Name, Time] : Known)
        {
            const double *Mark = Named.Find(Name);
            if (!Mark)
                return false;
            *Time = *Mark;
        }
        return true;
    }
    double Length() const override { return Rest; }
    const TCHAR *Title() const override { return TEXT("THE HAVEN"); }
    double TitleAt() const override { return Kindle - .1; }
    TConstArrayView<Caption> Captions() const override
    {
        static constexpr Caption Lines[] = {
            {1.2, 5.6, TEXT("Through the trees, a clearing opens up.")},
            {10.9, 14.7, TEXT("Ancient stones hum with quiet power.")},
            {18.3, 23.2, TEXT("This place could become a stronghold.")}};
        return Lines;
    }

    // What light does along the ground. Meters from the hearth, over time.
    double Reach(double T) const
    {
        const double S = FMath::Max(0., T - Spread);
        return 3.6 * Ease(T, Touch, Touch + 1.4) + 5.2 * S + 1.35 * S * S;
    }
    double When(double Meters) const
    {
        const double M = Meters - 3.6;
        return Spread + (-5.2 + FMath::Sqrt(5.2 * 5.2 + 4. * 1.35 * FMath::Max(0., M))) / (2. * 1.35);
    }

    // The light goes home the way it came, the farthest room first.
    double Ebb(double T) const
    {
        const double S = FMath::Clamp((T - Wane) / (Gone - .75 - Wane), 0., 1.);
        return (Longest + 1.) * (1. - .35 * S - .65 * S * S);
    }

    // The tree of rooms, drawn on the ground from the hearth.
    void Lines(FRandomStream Pick)
    {
        const Finish Gold(0xffb95c, 1., 0., 1.9), Soft(0xff9a3c, 1., 0., .3);
        auto Lane = [&](V A, V B, double Start, double Sway) {
            const int Steps = FMath::Max(6, int((B - A).Size2D() / 42.));
            const V Over = ((B - A).GetSafeNormal2D() ^ Up);
            double D = Start;
            V Last = V::ZeroVector, LastSide = Over;
            for (int I = 0; I <= Steps; ++I)
            {
                const double T = I / double(Steps);
                const V Flat = FMath::Lerp(A, B, T) + Over * (Sway * sin(UE_DOUBLE_PI * T) + 13. * sin(T * 9. + Sway));
                const V P = Floor(Flat.X, Flat.Y, 12.);
                if (I)
                {
                    const V Now = ((P - Last).GetSafeNormal2D() ^ Up);
                    const double Next = D + (P - Last).Size() * .01;
                    Paths.Ribbon(Last, P, LastSide * 13., Now * 13., D, Next, Gold);
                    Paths.Ribbon(Last - Up * 2., P - Up * 2., LastSide * 95., Now * 95., D, Next, Soft);
                    D = Next;
                    LastSide = Now;
                }
                Last = P;
            }
            return D;
        };
        for (int I = 0; I < Rooms; ++I)
        {
            const Site &S = Sites[I];
            const V End(S.X, S.Y, 0.);
            Reached[I] = 0.;
            for (int From : S.From)
            {
                if (From < 0 && I)
                    continue;
                if (From < 0 && Reached[I] > 0.)
                    continue;
                const V Origin = I ? V(Sites[From].X, Sites[From].Y, 0.) : V::ZeroVector;
                const V Dir = (End - Origin).GetSafeNormal2D();
                const V A = Origin + Dir * (I ? 50. * Sites[From].Scale : 352.), B = End - Dir * (54. * S.Scale);
                const double Start = I ? Reached[From] + .5 : 3.6;
                Reached[I] = FMath::Max(Reached[I], Lane(A, B, Start, Pick.FRandRange(-90., 90.)));
            }
            Grown[I] = When(Reached[I]);
            Longest = FMath::Max(Longest, Reached[I]);
        }
        for (int I = 0; I < Rooms; ++I)
            for (Left[I] = Wane; Ebb(Left[I]) > Reached[I]; Left[I] += .02)
            {
            }
    }

    void Heavens()
    {
        const double Sun = FMath::DegreesToRadians(-70.);
        Vault.Patch(73, 25, [&](int I, int J) -> Mesh::PatchSample {
            const double A = I * Tau / 72., E = FMath::DegreesToRadians(-9. + 99. * FMath::Pow(J / 24., 1.35));
            const V N(cos(A) * cos(E), sin(A) * cos(E), sin(E));
            const double SunAlignment = .5 + .5 * cos(A - Sun);
            const double Low = exp(-FMath::Max(0., sin(E)) * 5.6), Mid = exp(-FMath::Max(0., sin(E)) * 2.6);
            Finish Dye = Blend(Finish(0x124fb4, 1., 0., .62), Finish(0x63b2d2, 1., 0., .7), Mid);
            Dye = Blend(Dye, Finish(0xf5824e, 1., 0., .72), Low * (.5 + .35 * SunAlignment));
            Dye = Blend(Dye, Finish(0xff9a26, 1., 0., 1.05), Low * SunAlignment * SunAlignment * .9);
            Dye = Blend(Dye, Finish(0xffe6a8, 1., 0., 1.2), FMath::Pow(SunAlignment, 9.) * Low * .9);
            return {N * 42000., -N, Dye};
        });
        for (int I = 0; I < 11; ++I)
        {
            const double Y = -21000. + 4100. * I + 900. * sin(I * 2.3);
            Terra::Cloudbank(Vault, V(33000. - 900. * (I % 3), Y, 7200. + 2600. * sin(I * 1.9)), 3600. + 900. * cos(I * 1.3), 1700. + 500. * sin(I * 3.1),
                             I * 1.7, Finish(0xb58f9e, 1., 0., .6), Finish(0xffd9a0, 1., 0., .95));
        }
        const V Light(-.34, -.84, .42); // Low in the sky, behind the wood.
        Range(Hills, 31000., 4300., 4600., Finish(0xc99f8e, 1., 0., .5), Finish(0x6f86bd, 1., 0., .5), Light, 3);
        Range(Hills, 23000., 2500., 3000., Finish(0x86a196, 1., 0., .36), Finish(0x4a6d9c, 1., 0., .34), Light, 8);
        Range(Hills, 15500., 1500., 1300., Finish(0x5e8068, 1., 0., .28), Finish(0x47695f, 1., 0., .24), Light, 5);
    }

    void Air(FRandomStream Pick)
    {
        // Low sun through the trunks, seen from the other side of the path.
        const V Fall = V(-.34, 0., -1.).GetSafeNormal();
        for (int I = 0; I < 34; ++I)
        {
            const double X = Pick.FRandRange(-3900., -1100.), Y = -Pick.FRandRange(90., 1500.);
            const double Tall = Pick.FRandRange(420., 640.);
            Rays.Glow(V(X, Y, 330.), Ahead * Pick.FRandRange(26., 105.), Fall * Tall,
                      Finish(I % 3 ? 0xffc983 : 0xffe3ae, 1., 0., Pick.FRandRange(.08, .26)));
        }
        for (int I = 0; I < 9; ++I)
            Rays.Glow(V(-3700. + 340. * I, -1100. - 230. * (I % 3), 190.), Ahead * 900., Up * 330., Finish(0xf0b070, 1., 0., .13));
        Rays.Glow(V(-2050., -2600., 520.), Ahead * 1900., Up * 900., Finish(0xffc27a, 1., 0., .5));
        Rays.Glow(V(-1650., -2500., 480.), Ahead * 700., Up * 520., Finish(0xffe2a8, 1., 0., .7));
        // The clearing glows at the end of the path, and mist lies in it.
        for (int I = 0; I < 3; ++I)
            Glade.Glow(V(-700. + 420. * I, 0., 330.), Side * (820. + 240. * I), Up * (430. + 90. * I), Finish(0xffd596, 1., 0., .055));
        for (int I = 0; I < 16; ++I)
        {
            const V P = Floor(Pick.FRandRange(900., 6200.), Pick.FRandRange(-3000., 3000.), 60.);
            Glade.Glow(P, Side * Pick.FRandRange(600., 1300.), Up * Pick.FRandRange(90., 190.), Finish(0xf6cf9a, 1., 0., .03));
        }
        Glade.Glow(V(21000., -13500., 3300.), V(5200., 8400., 0.), Up * 7600., Finish(0xffc478, 1., 0., .62));
        Glade.Glow(V(21000., -13500., 3000.), V(1700., 2700., 0.), Up * 2500., Finish(0xffecc0, 1., 0., .9));
    }

    // A ring of light over the whole meadow, ahead of everything that rises.
    void Wash()
    {
        const Finish Gold(0xffb45a, 1., 0., .62);
        constexpr int Around = 120, Out = 66;
        auto At = [](int I, int J) {
            const double A = I * Tau / Around, D = 400. + 96. * J;
            const double X = cos(A) * D, Y = sin(A) * D;
            return Floor(X, Y, 9.);
        };
        for (int J = 0; J < Out; ++J)
            for (int I = 0; I < Around; ++I)
            {
                const V A = At(I, J), B = At(I + 1, J), C = At(I, J + 1), D = At(I + 1, J + 1);
                if (FMath::Min(Clearing(A.X, A.Y), Clearing(D.X, D.Y)) < .25)
                    continue;
                Sweep.Shell(A, B, C, D, 4. + .96 * J, 4.96 + .96 * J, Gold);
            }
    }

    void Music()
    {
        HavenCues Cue{{}, {}, {}, Clear, Touch, Spread, Strike, Wane, Kindle};
        Actor Before, Now;
        for (double T = 0.; T < Touch; T += .005)
        {
            Now.Steps = Way.Steps(T);
            Now.Walk = Way.Walk[FMath::Min(FMath::FloorToInt(T * Trek::Rate), Way.Walk.Num() - 1)];
            // A boot lands at every half of a full stride.
            if (T > 0. && Now.Walk > .02 && FMath::FloorToInt(Now.Steps * 2.) > FMath::FloorToInt(Before.Steps * 2.) &&
                FMath::Abs(Now.Steps - Before.Steps) < .1)
                Cue.Steps.Add(T);
            Before = Now;
        }
        TArray<int> Order;
        for (int I = 0; I < Rooms; ++I)
            Order.Add(I);
        Order.Sort([this](int A, int B) { return Grown[A] < Grown[B]; });
        for (int I : Order)
        {
            Cue.Rooms.Add(Grown[I]);
            Cue.Sides.Add(FMath::Clamp(Sites[I].Y / 2600., -.8, .8));
        }
        HavenScore(Sound, Rest + 3.2, Cue);
    }

    void Draft() override
    {
        Lines(FRandomStream(7741));
        // Everything else only needs to know when the light gets where.
        const TFunction<void()> Work[] = {[this] { Music(); },
                                          [this] { Ground(FRandomStream(7742)); },
                                          [this] { Forest(FRandomStream(7743)); },
                                          [this] { Stones(FRandomStream(7744)); },
                                          [this] { Buildings(FRandomStream(7745)); },
                                          [this] {
                                              Wash();
                                              Heavens();
                                              Air(FRandomStream(7746));
                                          }};
        ParallelFor(UE_ARRAY_COUNT(Work), [&](int I) { Work[I](); }, EParallelForFlags::Unbalanced);
    }

    void Raise(Set &Stage) override
    {
        using EPaint = Set::EPaint;
        const auto Here = FTransform::Identity;
        Stage.Put(Earth, EPaint::Living, true, Here);
        Stage.Put(Grass, EPaint::Living, false, Here);
        Wild.Add(Stage.Put(Wood, EPaint::Living, true, Here));
        Stage.Put(Fringe, EPaint::Living, true, Here);
        Stage.Put(Backwood, EPaint::Living, false, Here);
        Stage.Put(Rock, EPaint::Solid, true, Here);
        Stage.Put(Hearth, EPaint::Solid, true, Here);
        Stage.Put(Vault, EPaint::Solid, false, Here);
        Stage.Put(Hills, EPaint::Solid, false, Here);
        Shafts = Stage.Put(Rays, EPaint::Glow, false, Here);
        Haze = Stage.Put(Glade, EPaint::Glow, false, Here);
        RingLight = Stage.Skin(Stage.Put(Ring, EPaint::Trail, false, Here));
        PathLight = Stage.Skin(Stage.Put(Paths, EPaint::Trail, false, Here));
        MarkLight = Stage.Skin(Stage.Put(Marks, EPaint::Trail, false, Here));
        for (int I = 0; I < Rooms; ++I)
        {
            auto *Part = Stage.Put(Hall[I], EPaint::Vision, true, Places[I]);
            Dreams.Add(Part);
            DreamSkin.Add(Stage.Skin(Part));
            DreamSkin.Last()->SetScalarParameterValue(TEXT("Lamps"), .3f);
        }
        Mesh Blank(false);
        Fire = Stage.Put(Blank, EPaint::Flame, false, Here);
        FireSkin = Stage.Skin(Fire);
        Smoke = Stage.Put(Blank, EPaint::Smoke, false, Here);
        Storm = Stage.Put(Blank, EPaint::Trail, false, Here);
        StormLight = Stage.Skin(Storm);
        StormLight->SetScalarParameterValue(TEXT("Reach"), 1000.f);
        SweepLight = Stage.Skin(Stage.Put(Sweep, EPaint::Trail, false, Here));
        Embers = Stage.Put(Blank, EPaint::Glow, false, Here);
        Flock = Stage.Put(Blank, EPaint::Solid, false, Here);
        HearthLamp = Stage.Lamp(V(-20., 0., 150.), 1500., FLinearColor(.45f, .85f, 1.f), true);
        FaceLamp = Stage.Lamp(V(120., -60., 210.), 520., FLinearColor(1.f, .62f, .25f), false);
        for (int I = 0; I < 3; ++I)
            HallLamp[I] = Stage.Lamp(Floor(620. + 1450. * I, I % 2 ? 180. : -120., 760.), 2600., FLinearColor(1.f, .6f, .24f), false);
        ForgeLamp = Stage.Lamp(Floor(4450., -60., 900.), 5200., FLinearColor(.75f, .55f, 1.f), false);
    }

    // How much of each room stands in the light at this time.
    void Vision(double T)
    {
        for (int I = 0; I < Rooms; ++I)
        {
            const double Age = T - Grown[I], Tall = Sites[I].Scale * 152.;
            const double Base = Floor(Sites[I].X, Sites[I].Y).Z;
            const double Climb = Ease(Age, -.05, I == 13 ? 2.3 : 1.7) * (1. - Ease(T, Left[I] - .1, Left[I] + .75));
            Dreams[I]->SetVisibility(Age > -.1 && Climb > 0.);
            DreamSkin[I]->SetScalarParameterValue(TEXT("Height"), Base - 90. + Climb * (Tall + 230.));
            DreamSkin[I]->SetScalarParameterValue(TEXT("Dream"), FMath::Max(1. - Ease(Age, 1., 3.1), Ease(T, Left[I] - .7, Left[I] + .1)));
            DreamSkin[I]->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
        }
    }

    // Sparks around whatever is growing, and the whole vision when it lets go.
    void Sparks(double T, const Shot &Out)
    {
        Mesh M(false);
        const V Sight = (Out.Camera.Target - Out.Camera.Eye).GetSafeNormal();
        const V Wide = (Up ^ Sight).GetSafeNormal(), Tall = Sight ^ Wide;
        auto Mote = [&](V P, double Size, uint32 Dye, double Glow) {
            if (Glow > .01 && ((P - Out.Camera.Eye) | Sight) > 40.)
                M.Glow(P, Wide * Size, Tall * Size, Finish(Dye, 1., 0., Glow));
        };
        FRandomStream Pick(99);
        for (int I = 0; I < Perches.Num(); ++I)
        {
            const V Home = Perches[I];
            const double Born = Grown[I / 26] + Pick.FRandRange(0., 1.9), A = Pick.FRandRange(0., Tau);
            const double Late = Left[I / 26] + Pick.FRandRange(-.1, .7), Life = Pick.FRandRange(1.4, 2.6);
            const double Size = Pick.FRandRange(5., 13.);
            for (const double Start : {Born, Late, Late + .3})
            {
                const double Age = T - Start, U = Age / Life;
                if (Age < 0. || U > 1.)
                    continue;
                const double Lift = Start > Wane ? 120. : 70.;
                const V Drift(34. * sin(Age * 1.7 + A) + 26. * Age, 38. * cos(Age * 1.3 + A), Lift * Age + 16. * Age * Age);
                Mote(Home + Drift, Size * (1. - .5 * U), I % 4 ? 0xffb347 : 0xffe7ad, 2.4 * sin(UE_DOUBLE_PI * FMath::Sqrt(U)));
            }
        }
        // Blue motes rise off the bowl while it hums. Later the fire has its own.
        for (int I = 0; I < 90; ++I)
        {
            const double A = Pick.FRandRange(0., Tau), R = Pick.FRandRange(60., 330.), Life = Pick.FRandRange(1.8, 3.4);
            const double Age = FMath::Fmod(T + Pick.FRandRange(0., 9.), Life), U = Age / Life;
            const double On = Ease(T, Touch + .3, Touch + 1.8) * (1. - Ease(T, Kindle, Rest));
            Mote(V(cos(A + .25 * Age) * R, sin(A + .25 * Age) * R, 8. + 74. * Age), 2.6 + 1.7 * sin(I), 0x9deaff, 1.5 * On * sin(UE_DOUBLE_PI * U));
        }
        const double Burning = Ease(T, Kindle, Kindle + .7);
        // Dust in the sun under the trees.
        for (int I = 0; I < 130; ++I)
        {
            const V P(Pick.FRandRange(-3300., -900.), Pick.FRandRange(-700., 420.), Pick.FRandRange(20., 330.));
            const double A = Pick.FRandRange(0., Tau);
            Mote(P + V(22. * sin(.6 * T + A), 16. * cos(.5 * T + A), 13. * sin(.8 * T + 2. * A)), 1.3 + sin(I) * .5, 0xffdd9f,
                 .75 * (1. - Ease(T, 10., 11.)) * (.5 + .5 * sin(T * 1.4 + A)));
        }
        // The sword throws sparks where the sky has touched it.
        for (int I = 0; I < 120; ++I)
        {
            const double Life = Pick.FRandRange(.7, 1.9), A = Pick.FRandRange(0., Tau), Fast = Pick.FRandRange(150., 720.), Rise = Pick.FRandRange(60., 760.);
            const double Age = T - Strike - .02, U = Age / Life;
            if (U > 0. && U < 1.)
                Mote(Places[13].TransformPosition(V(0., 0., 80.)) + V(cos(A) * Fast * Age, sin(A) * Fast * Age, Rise * Age - 620. * Age * Age), 13. * (1. - .7 * U),
                     I % 3 ? 0xbcd8ff : 0xffe2a0, 4. * (1. - U));
        }
        // Fireflies come out when the day is over.
        for (int I = 0; I < 150; ++I)
        {
            const V P = Floor(Pick.FRandRange(-900., 1500.), Pick.FRandRange(-1700., 420.), Pick.FRandRange(14., 150.));
            const double A = Pick.FRandRange(0., Tau), Pace = Pick.FRandRange(.5, 1.1);
            const double Blink = FMath::Pow(.5 + .5 * sin(T * 1.9 * Pace + 3. * A), 3.);
            Mote(P + V(34. * sin(Pace * T + A), 30. * cos(.8 * Pace * T + 2. * A), 15. * sin(1.3 * Pace * T + A)), 3.4, 0xd8f07a, 1.9 * Blink * Ease(T, Gone, Kindle + .4));
        }
        const double Hum = Ease(T, Touch, Touch + 1.2) * (1. - Burning);
        Mote(V(0., 0., 92.), 190., 0x5fcdf2, .2 * Hum * (1. + .12 * sin(T * 4.)));
        Clouds(T, Out, M);
        M.Apply(Embers, Embers->GetMaterial(0), FireSkin);
    }

    void Flames(double T, const Shot &Out)
    {
        // It leaps up and then settles.
        const double On = Ease(T, Kindle, Kindle + .4) * (1. + .5 * Swell(T, Kindle, Kindle + .25, Kindle + .3, Kindle + 1.2));
        Mesh M(false);
        if (On > .02)
            Blaze(M, On, (Out.Camera.Target - Out.Camera.Eye).GetSafeNormal2D());
        M.Apply(Fire, Fire->GetMaterial(0));
        FireSkin->SetScalarParameterValue(TEXT("BreezeSeconds"), QuestPreferences::ReducedMotion() ? 0. : T);
    }

    // What rises with the rooms: earth at their feet, and later their smoke.
    void Clouds(double T, const Shot &Out, Mesh &Light)
    {
        Mesh M(false);
        const V Sight = (Out.Camera.Target - Out.Camera.Eye).GetSafeNormal();
        const V Wide = (Up ^ Sight).GetSafeNormal(), Tall = Sight ^ Wide;
        FRandomStream Pick(311);
        for (int I = 0; I < Rooms; ++I)
        {
            const double S = Sites[I].Scale, Age = T - Grown[I];
            const double Live = Ease(Age, 1.5, 2.6) * (1. - Ease(T, Left[I] - .9, Left[I]));
            for (const auto &From : Vents[I])
                ::Hearth::Exhale(M, Light, From, Places[I], T, Wide, Tall, Live);
            // A shaft of light opens over the place before anything stands.
            const double Beam = Swell(Age, -.35, .25, .7, 1.9) + .55 * Swell(T, Left[I] - .4, Left[I] + .1, Left[I] + .2, Left[I] + 1.1);
            const V Foot = Floor(Sites[I].X, Sites[I].Y);
            if (Beam > .01)
            {
                Light.Glow(Foot + Up * (S * 60.), Wide * (S * 62.), Up * (S * 230.), Finish(0xffb256, 1., 0., .34 * Beam));
                Light.Glow(Foot + Up * (S * 60.), Wide * (S * 17.), Up * (S * 260.), Finish(0xffe3a8, 1., 0., .5 * Beam));
                Light.Glow(Foot + Up * (S * 5.), Wide * (S * 96.), Up * (S * 17.), Finish(0xffc470, 1., 0., .8 * Beam));
            }
            for (int K = 0; K < 30; ++K)
            {
                const double Start = Pick.FRandRange(0., 1.1), Life = Pick.FRandRange(1.5, 2.6), A = Pick.FRandRange(0., Tau), Mark = Pick.FRand();
                const double U = (Age - Start) / Life;
                if (U <= 0. || U >= 1.)
                    continue;
                const double D = S * (47. + 27. * FMath::Sqrt(U)), R = S * (6. + 17. * FMath::Sqrt(U)) * (.7 + .6 * Mark);
                const V P = Floor(Sites[I].X + cos(A) * D, Sites[I].Y + sin(A) * D, S * (3. + 13. * U * (.5 + Mark)));
                const double Turned = Mark * 6. + U * (Mark - .5);
                M.Puff(P, (Wide * cos(Turned) + Tall * sin(Turned)) * R, (Tall * cos(Turned) - Wide * sin(Turned)) * R,
                       FMath::Lerp(FLinearColor(.95f, .56f, .22f), FLinearColor(.42f, .33f, .25f), float(FMath::Min(1., U * 1.6))),
                       .55 * FMath::SmoothStep(0., .12, U) * FMath::Square(1. - U), Mark * 9.);
            }
        }
        // The last fire has smoke of its own.
        ::Hearth::Exhale(M, Light, {::Hearth::Vent::EKind::Fire, V(0., 0., 92.), 46.}, FTransform::Identity, T, Wide, Tall, Ease(T, Kindle, Kindle + .7));
        ::Hearth::Exhale(M, Light, {::Hearth::Vent::EKind::Smoke, V(0., 0., 175.), 17.}, FTransform::Identity, T, Wide, Tall, .6 * Ease(T, Kindle + .3, Kindle + 1.4));
        M.Apply(Smoke, Smoke->GetMaterial(0));
    }

    // Light at the forge. Each stroke of the bolt takes its own way down.
    double Flash(double T) const
    {
        const double Age = T - Strike;
        double Power = 0.;
        for (const auto &[At, Much] : {TPair<double, double>{0., 1.}, {.1, .55}, {.24, .85}, {.52, .3}})
            if (Age >= At)
                Power = FMath::Max(Power, Much * exp(-(Age - At) * 9.));
        // One soft glow instead of four flashes.
        return Gentle ? .3 * Swell(T, Strike, Strike + .5, Strike + .7, Strike + 1.8) : Power;
    }
    void Lightning(double T, const Shot &Out)
    {
        Mesh M(false);
        const double Power = Flash(T);
        if (Power > .02 && !Gentle)
        {
            const V Hilt = Places[13].TransformPosition(V(0., 0., 88.)), Sight = Hilt - Out.Camera.Eye;
            const int Stroke = T - Strike < .1 ? 0 : T - Strike < .24 ? 1 : T - Strike < .52 ? 2 : 3;
            FRandomStream Pick(870 + Stroke);
            const Finish Core(0xe9f6ff, 1., 0., 5.), Halo(0x7f9dff, 1., 0., .7);
            TFunction<void(V, V, double, int)> Fork = [&](V From, V To, double Thick, int Depth) {
                const V Along = To - From, Over = (Along ^ Sight).GetSafeNormal(), Deep = (Along ^ Over).GetSafeNormal();
                const int Steps = Depth ? 7 : 17;
                V Last = From;
                for (int I = 1; I <= Steps; ++I)
                {
                    const double U = I / double(Steps), Wild = I == Steps && !Depth ? 0. : Along.Size() * (Depth ? .06 : .034);
                    const V P = From + Along * U + Over * Pick.FRandRange(-Wild, Wild) + Deep * Pick.FRandRange(-Wild, Wild);
                    const V Edge = ((P - Last) ^ Sight).GetSafeNormal();
                    const double W = Thick * (Depth ? 1. - .8 * U : 1.);
                    M.Ribbon(Last, P, Edge * W, Edge * W, 0., 0., Core);
                    M.Ribbon(Last, P, Edge * (W * 9.), Edge * (W * 9.), 0., 0., Halo);
                    if (Depth < 2 && I > 2 && I < Steps && Pick.FRand() < (Depth ? .2 : .42))
                        Fork(P, P + (Along.GetSafeNormal() + Over * Pick.FRandRange(-1.1, 1.1)).GetSafeNormal() * Along.Size() * (Depth ? .3 : Pick.FRandRange(.12, .3)), W * .5, Depth + 1);
                    Last = P;
                }
            };
            Fork(Hilt + V(900., -700. + 500. * Stroke, 5200.), Hilt, 15., 0);
        }
        M.Apply(Storm, Storm->GetMaterial(0));
        StormLight->SetScalarParameterValue(TEXT("Power"), Power);
        StormLight->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
    }

    // Birds leave the trees when the light runs up the hill.
    void Birds(double T)
    {
        Mesh M(false);
        for (int I = 0; I < 23; ++I)
        {
            const double Age = T - (I < 9 ? 6.6 : Spread + 1.5) - .09 * I;
            if (Age < 0. || Age > 9.)
                continue;
            const double West = I < 9 ? -1. : 1.;
            const V P(1700. + 210. * Age + 90. * (I % 5), West * (1500. + 65. * (I % 7)) - West * 330. * Age + 40. * sin(Age * 1.3 + I),
                      900. + 170. * Age + 70. * sin(I * 2.) + 26. * sin(Age * 2. + I));
            const V Dir = V(210., -West * 330., 120.).GetSafeNormal(), Over = (Dir ^ Up).GetSafeNormal();
            const double Flap = sin(Age * (11. + I % 3) + I), S = 25.;
            const Finish Ink(0x2c3440, 1., 0., .08);
            for (int K : {-1, 1})
            {
                const V Mid = P + Over * (K * S * .8) + Up * (S * .5 * Flap), Tip = P + Over * (K * S * 1.7) + Up * (S * .8 * Flap) - Dir * (S * .5);
                M.Tri(P + Dir * (S * .35), Mid, P - Dir * (S * .4), Ink, Up);
                M.Tri(P + Dir * (S * .2), Tip, Mid - Dir * (S * .3), Ink, Up);
            }
        }
        M.Apply(Flock, Flock->GetMaterial(0));
    }

    // The hand on the stone, and everything that glows, burns, rises or flies.
    void Dress(double T, Shot &Out) override
    {
        const bool Away = T < 0.;
        const double Held = -T;
        T = FMath::Max(T, 0.);
        Actor &Hero = Out.Hero;
        const double Hum = Ease(T, Touch, Touch + 1.3);
        const double Glory = Swell(T, Spread + .6, Spread + 4.2, Wane, Wane + 1.8);
        const double Warm = Ease(T, Kindle, Kindle + .8);
        if (Out.Body == Meadow::Figure::Aspen && Hero.Reach > 0.)
        {
            // Aspen's shorter hand reaches across the edge. Let the fingers
            // open on the way in and settle onto the stone, then ease away.
            Hero.Palm = V(-80., -26., 104.04);
            Hero.Wrist = FRotator(15., 0., 4.);
            Hero.Left.Reach = .98 * Hero.Reach;
        }

        const double Power = Hum * (1. - .72 * Ease(T, Kindle - .4, Rest));
        RingLight->SetScalarParameterValue(TEXT("Reach"), 3.6 * Ease(T, Touch, Touch + 1.4) + 9. * Ease(T, Touch + 1.4, Spread));
        RingLight->SetScalarParameterValue(TEXT("Power"), Power * (1. + .5 * Glory));
        PathLight->SetScalarParameterValue(TEXT("Reach"), T < Spread ? 0. : T < Wane ? Reach(T) : Ebb(T));
        PathLight->SetScalarParameterValue(TEXT("Power"), (1. - Ease(T, Kindle - .5, Kindle)) * Ease(T, Spread, Spread + .1));
        MarkLight->SetScalarParameterValue(TEXT("Reach"), T < Spread ? Reach(T) + 3.4 * Ease(T, 12.8, 14.6) : FMath::Max(7., Reach(T)));
        MarkLight->SetScalarParameterValue(TEXT("Power"), Power);
        SweepLight->SetScalarParameterValue(TEXT("Reach"), T < Spread ? 0. : Reach(T) + 1.5);
        SweepLight->SetScalarParameterValue(TEXT("Power"), .07 * Ease(T, Spread, Spread + .4) * (1. - Ease(T, Strike - .6, Strike + .6)));
        for (auto *Skin : {RingLight, PathLight, MarkLight, SweepLight})
            Skin->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
        Shafts->SetVisibility(Out.Cut < 3 || Away);
        Wild[0]->SetVisibility(Out.Cut != 4 && Out.Cut != 5);
        Haze->SetVisibility(Out.Cut != 3);
        Vision(T);
        Sparks(Away ? 4. - 4. * cos(.12 * Held) : T, Out);
        Flames(T, Out);
        Lightning(T, Out);
        Birds(T);
        const double Flicker = QuestPreferences::ReducedMotion() ? 1. : 1. + .07 * sin(T * 6.7) + .045 * sin(T * 11.9 + 1.3);
        // Its shadows only show by the fire, and are dear with a forest in reach.
        HearthLamp->SetCastShadows(Out.Cut == 6);
        HearthLamp->SetAttenuationRadius(700. + 800. * Warm);
        HearthLamp->SetRelativeLocation(District + V(Warm > 0. ? 0. : -30., 0., 128. + 16. * Warm));
        HearthLamp->SetLightColor(FMath::Lerp(FLinearColor(.36f, .82f, 1.f), FLinearColor(1.f, .5f, .16f), float(Warm)));
        HearthLamp->SetIntensity(3400. * Hum * (1. - Warm) * (1. + .1 * sin(T * 4.)) + 26000. * Warm * Flicker);
        // By the camera while the bowl is between it and the sun.
        const bool Low = Out.Cut == 4;
        FaceLamp->SetRelativeLocation(District + (Low ? V(-260., 210., 190.) : V(120., -60., 210.)));
        FaceLamp->SetLightColor(Low ? FLinearColor(.55f, .85f, 1.f) : FLinearColor(1.f, .62f, .25f));
        FaceLamp->SetIntensity(Low ? 16000. : 5200. * Glory);
        for (int I = 0; I < 3; ++I)
            HallLamp[I]->SetIntensity(130000. * Swell(T, Spread + .8 + .9 * I, Spread + 2.4 + .9 * I, Wane, Wane + 1.6));
        ForgeLamp->SetIntensity(70000. * Swell(T, Grown[13], Grown[13] + 1.2, Wane, Wane + 1.6) + 5000000. * Flash(T));
        ForgeLamp->SetLightColor(FMath::Lerp(FLinearColor(1.f, .58f, .3f), FLinearColor(.72f, .82f, 1.f), float(FMath::Min(1., 3. * Flash(T)))));
    }
};
} // namespace

static const Billing HavenBilling(TEXT("Haven"), TEXT("The Haven is found"), TEXT("There is light beyond the trees."),
                                  []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<Haven, ESPMode::ThreadSafe>(); });
} // namespace Cinema

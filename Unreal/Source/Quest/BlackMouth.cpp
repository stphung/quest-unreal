#include "RegionOpens.h"
#include "Async/ParallelFor.h"
#include "Components/PointLightComponent.h"
#include "HungryDark.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "QuestTerrainArt.h"
#include "Score.h"

// The Black Mouth. Below, a core of nothing drinks the light from the lanterns.
// Above, ash falls on a road of burnt people, and all of them walk the same way.
// One has turned round. The hero takes its hand, and it falls to ash. Then the
// ash stands still in the air, and begins to move: something ahead breathes in.
// What is left is the land of Zones 18 to 20.
namespace Cinema
{
namespace
{
using Meadow::Terra::Blend;
using Meadow::Terra::EBurnt;
constexpr double Tau = UE_DOUBLE_PI * 2.;
const V Up(0., 0., 1.);
double Part(int A, int B) { return FMath::Frac(sin(A * 12.9898 + B * 78.233) * 43758.5453); }

// When it happens.
constexpr double Ashes = 7.2, Meet = 10.3, Touch = 11.55, Still = 13.0, Draws = 14.2, Opens = 15.0, Drag = 17.0, Plant = 18.55, Inside = 20.4, Stops = 21.7, Wide2 = 22.3, Sighs = 24.7, End = 30.2;
constexpr double DeepShift = -7.35; // The way below is this much behind.

// The mouth, in front of the hero, and how wide it is in the end.
const V Mouth(2060., -40., 0.);
constexpr double MouthWide = 1660., EyeAt = -760., EyeWide = 430.; // And the black that hangs in it.
// The one that turned round.
const V Turned(131., 14., 0.);
constexpr double Last = 318.; // Where the hero comes to a stop.

double Plain(double X, double Y)
{
    const double Off = FMath::Abs(Y + 24. * sin(X / 310.));
    // A road that many feet have worn, between drifts of ash.
    return 15. * FMath::SmoothStep(170., 420., Off) + (3. + 13. * FMath::SmoothStep(150., 700., Off)) * Fractal(V(X, Y, 0.) / 420., 3) - 3.;
}
double RimAt(double A) { return MouthWide * (1. + .022 * sin(A * 5. + 1.) + .013 * sin(A * 13.) + .009 * sin(A * 29. + 2.) - .012 * cos(A)); }
// When this piece of ground falls. It begins far out and comes to the hero.
double Falls(double X, double Y)
{
    const V Way(X - Mouth.X, Y - Mouth.Y, 0.);
    const double Far = Way.Size() / RimAt(FMath::Atan2(Way.Y, Way.X));
    if (Far >= 1.)
        return 900. + 4000. * (Far - 1.);
    return Far < .80 ? Opens + .1 + 2.0 * FMath::Pow(Far / .80, 1.35) : FMath::Lerp(Opens + 2.1, Stops - .35, FMath::Pow((Far - .80) / .20, .8));
}

struct Maw final : RegionOpens
{
    const Region &About() const override
    {
        static const Region Mine{TEXT("THE BLACK MOUTH"),
                                 TEXT("The flames lean toward the dark."),
                                 TEXT("A core pulses in the Black Mouth, feeding on the dark."),
                                 TEXT("The final wound has opened wide enough to hunger."),
                                 FLinearColor(.10f, .035f, .20f), FLinearColor(.36f, .12f, .95f, 1.f),
                                 Finish(0x4a4350, .9, 0., 0.), Finish(0x17131f, .95, 0., 0.), Finish(0x2c2633, .5, 0., 0.), 34.};
        return Mine;
    }
    double Below(double T) const override { return T < Ashes ? T - DeepShift : -1.; }
    double Ends() const override { return End; }
    double Named() const override { return Wide2 + 2.6; }
    TArray<Caption> Spoken() const override { return {{.5, 2.5, About().Below}, {3., 6.2, About().Wakes}, {Draws - .5, Opens + 2.2, About().Above}}; }

    // --- Below ----------------------------------------------------------------
    // Nothing at all, with a ring of light around it.
    void Heart(Mesh &Stone, Mesh &Light) override
    {
        Stone.Oval(V::ZeroVector, V(84., 84., 84.), Finish(0x000000, 1., 0., 0.), 64, true);
    }
    // Whoever looks, there is a thin ring of light around the black.
    static void Ring(Air &Sky, const V &Core, double Round2, double T, double Awake)
    {
        const FLinearColor Violet(.50f, .20f, 1.f);
        const double Far = (Core - Sky.Eye).Size(), Edge = Round2 / FMath::Sqrt(1. - FMath::Square(Round2 / Far));
        const V Way = (Core - Sky.Eye) / Far, Side = (Up ^ Way).GetSafeNormal(), Over = Way ^ Side;
        if (Awake > 0.)
            for (int I = 0; I < 420; ++I)
            {
                const double A = I * Tau / 420., Wave = .5 + .5 * sin(A * 2. - 1.3 * T) * sin(A * 3. + .7 * T);
                const double R2 = Edge * (1.012 + .010 * sin(A * 7. + 3. * T) * sin(A * 4. - 2. * T));
                Sky.Mote(Core + Side * (cos(A) * R2) + Over * (sin(A) * R2), Round2 * (.023 + .033 * Wave), FMath::Lerp(Violet, FLinearColor(1.f, .86f, 1.f), float(.5 * Wave)), Awake * (.35 + 1.5 * Wave));
            }
    }
    // What burns near the core goes there in long threads.
    void Stir(double T, Air &Sky) const override
    {
        const FLinearColor Violet(.50f, .20f, 1.f), Hot(1.f, .42f, .12f);
        const V Core = Down + Hung;
        const double Awake = Ease(T, Ignite + .1, Ignite + 1.2);
        Ring(Sky, Core, 215., T, Awake);
        FRandomStream Pick(1818);
        // From the lanterns, for as long as they burn.
        const V Lamps3[] = {V(637., -90., 116.), V(523., 106., 116.), V(393., -214., 116.)};
        for (int I = 0; I < 210; ++I)
        {
            const int K = I % 3;
            const double Life = Pick.FRandRange(.5, 1.1), Age = FMath::Fmod(T + Pick.FRandRange(0., 9.), Life), U = Age / Life, Key = Pick.FRand();
            const V From = Lamps3[K], Pull2 = (Hung - From).GetSafeNormal();
            const V P = From + Pull2 * (30. * U + 330. * U * U) + V(0., 9. * (Key - .5), 26. * U * (1. - U) + 9. * sin(Key * 40. + 6. * U)) * U;
            for (int J = 0; J < 3; ++J)
                Sky.Mote(Down + P - Pull2 * (J * 2.4 * U), .9 + .9 * Key, Hot, 6. * Hunger(T) * Lit(K, T) * (1. - U));
        }
        // The flames themselves come out of the glass and point there.
        for (int K = 0; K < 3; ++K)
            for (int I = 0; I < 26; ++I)
            {
                const double U = I / 26., Long = 46. * Hunger(T) * FMath::Min(1., 1.5 * Lit(K, T)) * (.85 + .15 * sin(T * 23. + K));
                const V Pull2 = (Hung - Lamps3[K]).GetSafeNormal();
                Sky.Mote(Down + Lamps3[K] + Pull2 * (Long * U) + V(0., 3.4 * U * sin(T * 17. + 5. * U + K), 9. * U * (1. - U) + 2.6 * U * sin(T * 21. - 6. * U)), 5.2 * (1. - .82 * U), FMath::Lerp(FLinearColor(1.f, .62f, .24f), Hot, float(U)), 2.2 * Hunger(T) * Lit(K, T) * (1. - .7 * U));
            }
        // And from the lava, up and round, until it is gone.
        for (int I = 0; I < 520; ++I)
        {
            const double Life = Pick.FRandRange(1.6, 3.4), Age = FMath::Fmod(T + Pick.FRandRange(0., 9.), Life), U = Age / Life, Key = Pick.FRand();
            const double A = Pick.FRand() * Tau + 2.6 * U * U + .3 * T, R2 = FMath::Lerp(Pick.FRandRange(620., 1350.), 210., FMath::Pow(U, 1.6)), Z = FMath::Lerp(Pick.FRandRange(-620., 420.), 0., FMath::Pow(U, .8));
            for (int J = 0; J < 4; ++J)
            {
                const double B2 = A - .022 * J * (1. + 2. * U);
                Sky.Mote(Core + V(cos(B2) * (R2 + 9. * J), sin(B2) * (R2 + 9. * J), Z), (1.6 + 2.6 * Key) * (1. - .18 * J), FMath::Lerp(Hot, Violet, float(FMath::SmoothStep(.35, .8, U))), Awake * 2.4 * FMath::SmoothStep(0., .2, U) * (1. - .22 * J));
            }
        }
    }
    double Out3(int I) const { return I == 1 ? 8.85 : I == 2 ? 9.4 : 13.65; } // When a lantern goes out.
    double Lit(int I, double T) const override
    {
        const double Gone = Ease(T, Out3(I) - .55, Out3(I));
        return (1. - Gone) * (1. - .68 * Hunger(T) * (.7 + .3 * sin(T * 31. + I) * sin(T * 17.)));
    }
    double Hunger(double T) const override { return Ease(T, 7.5, 8.8) * (.82 + .18 * sin((T - 8.) * 2.6)); }
    void See(double T, Shot &Out) const override
    {
        Lens &Cam = Out.Camera;
        const double Sway = .8 * sin(T * .9);
        if (T < Ignite + .25)
        {
            // All three at the edge, and three flames that point into it.
            Out.Cut = 7;
            const double S = Ease(T, 6.8, Ignite + .6);
            Cam.Eye = FMath::Lerp(V(935., -292., 178.), V(898., -262., 168.), S) + Up * (.4 * Sway);
            Cam.Target = FMath::Lerp(V(470., -62., 144.), V(490., -58., 146.), S);
            Cam.View = 52.;
            Cam.Focus = 470.;
            Cam.Stop = 4.;
        }
        else if (T < Face)
        {
            Out.Cut = 8;
            const double S = Ease(T, Ignite - .2, Face + .5), A = FMath::Lerp(.75, .30, S);
            Cam.Eye = Hung + V(cos(A) * 1190., sin(A) * 1190., FMath::Lerp(330., 160., S));
            Cam.Target = Hung + V(-110., 0., FMath::Lerp(60., 45., S));
            Cam.View = 58.;
            Cam.Focus = 1100.;
            Cam.Stop = 6.;
            Shake(Cam, T, 1.6 * Swell(T, Ignite + .3, Ignite + .6, Face - .4, Face));
        }
        // The last flame goes out before the captain's face.
        Out.Light.Air = FLinearColor(.020f, .010f, .034f);
        Out.Light.Bloom = .5;
    }

    // --- The land -------------------------------------------------------------
    Mesh Earth{false}, Crowd{false}, Throat{false}, Dome{false}, Eye2{false}, Kinds[int(EBurnt::Count)] = {Mesh(false), Mesh(false), Mesh(false), Mesh(false), Mesh(false)};
    struct Tooth
    {
        Mesh Shape{false};
        V At;
        double Late, Deep;
        UProceduralMeshComponent *Part = nullptr;
    };
    TArray<TUniquePtr<Tooth>> Teeth;
    struct Walker
    {
        EBurnt Kind;
        V At;
        double Turn, Size, Goes; // Goes is when the pull takes it.
        UProceduralMeshComponent *Part = nullptr;
        UMaterialInstanceDynamic *Skin = nullptr;
    };
    TArray<Walker> Walkers;
    TArray<UMaterialInstanceDynamic *> Grounds;
    UMaterialInstanceDynamic *GulletSkin = nullptr;
    UProceduralMeshComponent *Gullet = nullptr, *Pupil = nullptr;
    double CrowdGone = 0.;
    UProceduralMeshComponent *CrowdPart = nullptr;
    UPointLightComponent *Deep2 = nullptr, *Lip = nullptr, *Kindle = nullptr;

    void BuildEarth()
    {
        constexpr int Around = 440, Out = 210;
        auto High = [](double X, double Y) {
            const Shard Plate = Cinema::Split(V(X, Y, 0.) / 120. + V(.2 * FMath::PerlinNoise2D(FVector2D(X, Y) / 150.), .2 * FMath::PerlinNoise2D(FVector2D(Y, X) / 140.), .5));
            const double Crack = exp(-Plate.Edge * 10.) * FMath::SmoothStep(-.1, .35, double(FMath::PerlinNoise2D(FVector2D(X, Y) / 420.)));
            // Wind has laid the ash in ripples across the road.
            const double Ripple = sin(X / 15. + 2.6 * FMath::PerlinNoise2D(FVector2D(X, Y) / 90.) + Y / 60.);
            return FVector2D(Plain(X, Y) + 1.1 * Ripple * (.5 + .5 * FMath::PerlinNoise2D(FVector2D(X, Y) / 170.)) - 4. * Crack + 1.3 * Fractal(V(X, Y, 0.) / 34., 2), Crack);
        };
        Earth.Patch(Around + 1, Out, [&](int I, int J) -> Mesh::PatchSample {
            const double A = -I * Tau / Around, R = 6. + 7600. * FMath::Pow(J / (Out - 1.), 2.3);
            const double X = 130. + cos(A) * R, Y = sin(A) * R, D = FMath::Clamp(R * .006, 1.2, 60.);
            const FVector2D Here = High(X, Y);
            const V N = V(High(X - D, Y).X - High(X + D, Y).X, High(X, Y - D).X - High(X, Y + D).X, 2. * D).GetSafeNormal();
            const double Tone = .5 + .5 * Fractal(V(X, Y, 9.) / 330., 3);
            const double Ember = .52 * Here.Y * FMath::SmoothStep(0., .3, double(FMath::PerlinNoise2D(FVector2D(Y, X) / 260.)));
            Finish Dye = Blend(Finish(0x8d817f, .96, 0., 0.), Finish(0x5f5558, .96, 0., 0.), Tone);
            const Shard Block = Cinema::Split(V(X, Y, 0.) / 230. + V(3., 7., .5));
            return {V(X, Y, Here.X), N, Heated(Dye.Shade(float(1. - .6 * Here.Y)), Ember, Falls(X, Y) + .16 * Block.Step + .15 * Block.Slant)};
        });
    }
    void BuildCrowd()
    {
        const Finish Coal(0x2b2327, .92, 0., 0.), Ash(0xa2948f, .97, 0., 0.);
        ParallelFor(int(EBurnt::Count), [&](int I) {
            Meadow::Terra::Burnt(Kinds[I], EBurnt(I), 2.7, Coal, Ash, .34, 11 + I * 3, FTransform::Identity, [&](double Far) { return EBurnt(I) == EBurnt::Turns ? Far * .0105 : FMath::Max(0., 1.25 - Far * .0068); });
        });
        // Far away they are one long line, up to where the ground will open.
        FRandomStream Pick(1820);
        struct Far2
        {
            EBurnt Kind;
            FTransform At;
            int Seed;
            double When;
        };
        TArray<Far2> Line;
        for (int I = 0; I < 64; ++I)
        {
            const double X = 560. + (Mouth.X + .9 * MouthWide - 560.) * FMath::Pow((I + Pick.FRand()) / 64., 1.15), S = I % 2 ? 1. : -1.;
            const V At(X, S * Pick.FRandRange(36., 200.) - 24. * sin(X / 310.), 0.);
            Line.Add({EBurnt(I % 4), FTransform(FRotator(0., Pick.FRandRange(-13., 13.), 0.), At + Up * (Plain(At.X, At.Y) - 2.), V(Pick.FRandRange(.9, 1.12))), 100 + I, Falls(At.X, At.Y) - .12});
        }
        TArray<Mesh> Each;
        for (const Far2 &One : Line)
        {
            Each.Emplace(false);
            CrowdGone = FMath::Max(CrowdGone, One.When);
        }
        ParallelFor(Line.Num(), [&](int I) {
            const Far2 &One = Line[I];
            Meadow::Terra::Burnt(Each[I], One.Kind, One.At.GetLocation().X < 1500. ? 5. : 7.5, Coal, Ash, .3, One.Seed, One.At, [&](double Far) { return One.When - .004 * Far; });
        });
        for (Mesh &M : Each)
            Crowd.Append(M);
    }
    void BuildThroat()
    {
        // The lip, ledges like the roof of a mouth, and then nothing.
        const Finish Night(0x231a30, .8, 0., 0.), Flesh(0x5d3a63, .62, 0., 0.);
        constexpr int Around = 320, Down2 = 110;
        auto At = [&](double A, double T) {
            const double Fold = sin(A * 9. + 5. * T) + .43 * cos(19. * A - 9. * T);
            const double Ring2 = T * 17. + .22 * Fold, Ledge = FMath::Frac(Ring2), Sharp = FMath::Pow(Ledge, 2.6);
            const double R = RimAt(A) * FMath::Lerp(1.008, .19, FMath::Pow(T, .72)) * (1. + .012 * Fold * FMath::Min(1., T * 40.)) - 66. * Sharp * FMath::Min(1., T * 14.);
            // Its top is right under the edge of the ground.
            const V Edge = Mouth + V(cos(A) * R, sin(A) * R, 0.);
            return Edge + Up * (FMath::Lerp(Plain(Edge.X, Edge.Y) - 3., -16. - 2300. * FMath::Pow(T, 1.25) - 7. * Fold, FMath::Min(1., T * 40.)));
        };
        Throat.Patch(Around + 1, Down2, [&](int I, int J) -> Mesh::PatchSample {
            const double A = -Tau * (I % Around) / Around, T = J / (Down2 - 1.);
            const V P = At(A, T), Du = At(A - .008, T) - At(A + .008, T), Dv = At(A, FMath::Min(1., T + .003)) - At(A, FMath::Max(0., T - .003));
            V N = -(Du ^ Dv).GetSafeNormal(1.e-9, Up);
            if ((N | V(-cos(A), -sin(A), .8)) < 0.)
                N = -N;
            const double Fold = sin(A * 9. + 5. * T) + .43 * cos(19. * A - 9. * T), Ledge = FMath::Frac(T * 17. + .22 * Fold);
            Finish Dye = Blend(Night, Flesh, FMath::Clamp(FMath::Pow(Ledge, 2.) * (1. - .7 * T) + .15 * FMath::PerlinNoise3D(P / 90.), 0., 1.));
            return {P, N, Heated(Dye.Shade(float(1. - .75 * T)), FMath::Clamp(.30 + .5 * FMath::PerlinNoise3D(P / 260.), 0., .55), 0.)};
        });
        // Teeth in rows, the biggest around the lip. They leave room for the hero.
        const Finish Old(0x2f2438, .7, 0., 0.), Young(0xcdb7cf, .42, 0., 0.);
        int Seed = 40;
        auto Grow = [&](double A, double T, double Tall, double Lean, double Late) {
            auto &One = *Teeth.Add_GetRef(MakeUnique<Tooth>());
            const V In(-cos(A), -sin(A), 0.), Side(In.Y, -In.X, 0.);
            One.At = At(A, T);
            One.Late = Late;
            One.Deep = Tall * 1.25;
            const double Twist = .3 * (Part(Seed, 1) - .5);
            Meadow::Terra::Fang(One.Shape, In * (-Tall * .06) - Up * (Tall * .12), In * (Tall * Lean * .02) + Side * (Tall * Twist) + Up * (Tall * .68), In * (Tall * Lean) + Side * (Tall * Twist * .7) + Up * (Tall * (.98 - .22 * Lean)), Tall * .135, Old, Young, Seed);
            ++Seed;
        };
        for (int I = 0; I < 26; ++I)
        {
            const double A = UE_DOUBLE_PI + (I + .5) / 26. * Tau + .07 * (Part(I, 5) - .5);
            const double Off = FMath::Abs(FMath::FindDeltaAngleRadians(UE_DOUBLE_PI, A)), Tall = FMath::Lerp(330., 760., FMath::SmoothStep(.1, 1.9, Off)) * (I ? .8 + .45 * Part(I, 6) : .34); // The first is a small one, for a clear view.
            Grow(A, .012, Tall, .52 + .2 * Part(I, 7), 1.5 + .9 * Part(I, 8) + .5 * (1. - Off / UE_DOUBLE_PI));
        }
        // The rows further down leave a way to look out, back at the hero.
        for (int I = 2; I < 29; ++I)
            Grow(UE_DOUBLE_PI + I / 30. * Tau + .1 * Part(I, 9), .12, 300. * (.7 + .6 * Part(I, 10)), .75, 1.2 + .8 * Part(I, 11));
        for (int I = 2; I < 25; ++I)
            Grow(UE_DOUBLE_PI + I / 26. * Tau + .1 * Part(I, 12), .30, 260. * (.7 + .6 * Part(I, 13)), .85, 1. + .8 * Part(I, 14));
        Eye2.Oval(V::ZeroVector, V(EyeWide), Finish(0x000000, 1., 0., 0.), 64, true);
    }
    void BuildSky()
    {
        Dome.Patch(73, 33, [&](int I, int J) -> Mesh::PatchSample {
            const double A = I * Tau / 72., E = FMath::DegreesToRadians(-8. + 98. * FMath::Pow(J / 32., 1.3));
            const V N(cos(A) * cos(E), sin(A) * cos(E), sin(E));
            const double Ahead = .5 + .5 * cos(A - .35), High2 = FMath::Max(0., sin(E));
            Finish Dye = Blend(Finish(0x3a3440, 1., 0., .55), Finish(0x7b6463, 1., 0., .75), exp(-High2 * 3.2));
            Dye = Blend(Dye, Finish(0xd98a63, 1., 0., 1.), .8 * FMath::Pow(Ahead, 5.) * exp(-High2 * 6.));
            Dye.Color *= float(1. + .30 * Fractal(V(N.X * 2.2, N.Y * 2.2, N.Z * 7.) + V(3.), 4));
            return {N * 41000., -N, Dye};
        });
        // Burnt hills in the haze.
        for (int K = 0; K < 2; ++K)
            Dome.Patch(181, 2, [&](int I, int J) -> Mesh::PatchSample {
                const double A = I * Tau / 180., R = 15000. + 9000. * K;
                const double Tall = (700. + 900. * K) * (1. + .8 * Fractal(V(cos(A) * 3.1, sin(A) * 3.1, K * 5.) * 1.7, 4));
                const double Ahead = .5 + .5 * cos(A - .35);
                return {V(cos(A) * R, sin(A) * R, J ? Tall : -300.), V(-cos(A), -sin(A), 0.), Blend(Finish(K ? 0x5e4d52 : 0x453a42, 1., 0., .55), Finish(K ? 0xa5705c : 0x74544f, 1., 0., .7), FMath::Pow(Ahead, 4.) * (J ? 1. : .8))};
            });
    }
    void DraftLand() override
    {
        // Who is near enough to be seen going.
        const TTuple<EBurnt, double, double, double> Near[] = {{EBurnt::Turns, Turned.X, Turned.Y, 178.}, {EBurnt::Walks, -128., 96., 6.}, {EBurnt::Bows, -262., -118., -8.}, {EBurnt::Carries, -395., 112., 3.}, {EBurnt::Walks, -545., -86., 9.},
                                                              {EBurnt::Bows, -690., 92., -4.}, {EBurnt::Carries, -168., -215., 7.}, {EBurnt::Walks, 262., 172., -5.}, {EBurnt::Kneels, 352., 246., 4.}, {EBurnt::Bows, 396., 40., 2.},
                                                              {EBurnt::Walks, 470., -236., -9.}, {EBurnt::Kneels, -40., 206., -11.}, {EBurnt::Walks, 170., 226., 8.}, {EBurnt::Carries, 500., 150., 5.}};
        int I = 0;
        for (const auto &[Kind, X, Y, Turn] : Near)
        {
            Walker One;
            One.Kind = Kind;
            One.At = V(X, Y, Plain(X, Y) - 1.5);
            One.Turn = Turn;
            One.Size = I ? .95 + .14 * Part(I, 30) : 1.;
            One.Goes = Drag + .15 + .0016 * (460. - X) + .35 * Part(I, 31);
            Walkers.Add(One);
            ++I;
        }
        const TFunction<void()> Work[] = {[this] { BuildCrowd(); }, [this] { BuildEarth(); }, [this] { BuildThroat(); }, [this] { BuildSky(); }};
        ParallelFor(UE_ARRAY_COUNT(Work), [&](int K) { Work[K](); }, EParallelForFlags::Unbalanced);
    }
    void RaiseLand(Set &Stage) override
    {
        using EPaint = Set::EPaint;
        const auto Here = FTransform::Identity;
        Stage.Put(Dome, EPaint::Solid, false, Here);
        for (Mesh &M : Earth.Tiles(1700.))
        {
            auto *Part2 = Stage.Put(M, EPaint::Passing, false, Here);
            Grounds.Add(Stage.Skin(Part2));
            Leave(Part2, Falls, .8);
        }
        // The light in the mouth comes from below, and must not shine through the
        // ground. A plain ring around the hole holds it back for a fraction of
        // what the shadows of the cracked and burning ground would cost.
        Mesh Collar(false);
        constexpr int Around = 160;
        for (int I = 0; I < Around; ++I)
            for (int J = 0; J < 4; ++J)
            {
                auto At = [](int K, int L) {
                    const double A = K * Tau / Around, R = RimAt(A) * (1. + .1 * L * L * .5);
                    const double X = Mouth.X + cos(A) * R, Y = Mouth.Y + sin(A) * R;
                    return V(X, Y, Plain(X, Y) - 5.);
                };
                Collar.Quad(At(I, J), At(I + 1, J), At(I + 1, J + 1), At(I, J + 1), Finish(0x231a30, .9, 0., 0.));
            }
        auto *Holds = Stage.Put(Collar, EPaint::Solid, true, Here);
        Holds->bCastShadowAsTwoSided = true;
        Holds->SetCastHiddenShadow(true);
        Holds->SetHiddenInGame(true);
        CrowdPart = Stage.Put(Crowd, EPaint::Passing, true, Here);
        Grounds.Add(Stage.Skin(CrowdPart));
        Leave(CrowdPart, [this](double, double) { return CrowdGone; }, .8);
        Gullet = Stage.Put(Throat, EPaint::Magma, false, Here);
        GulletSkin = Stage.Skin(Gullet);
        Pupil = Stage.Put(Eye2, EPaint::Solid, false, FTransform(Mouth + Up * EyeAt));
        for (auto &One : Teeth)
            One->Part = Stage.Put(One->Shape, EPaint::Solid, true, FTransform(One->At));
        for (Walker &One : Walkers)
        {
            Mesh Copy = Kinds[int(One.Kind)];
            One.Part = Stage.Put(Copy, EPaint::Passing, true, FTransform(FRotator(0., One.Turn, 0.), One.At, V(One.Size)));
            One.Skin = Stage.Skin(One.Part);
        }
        Deep2 = Stage.Lamp(Mouth - Up * 900., 5200., FLinearColor(.52f, .30f, 1.f), true);
        Deep2->SetSourceRadius(320.f);
        Lip = Stage.Lamp(Mouth + V(-MouthWide + 420., 0., -240.), 1500., FLinearColor(.62f, .38f, 1.f), true);
        Kindle = Stage.Lamp(Turned + Up * 90., 420., FLinearColor(1.f, .42f, .12f), false);
    }

    // --- The hero ---------------------------------------------------------------
    // How hard the mouth draws at this second. Below zero it breathes out.
    double Pull(double T) const
    {
        const double Sigh = Swell(T, Sighs, Sighs + .9, Sighs + 1.8, Sighs + 3.4);
        return .16 * Ease(T, Draws - .3, Opens) + .30 * Ease(T, Opens, Drag) + .54 * Ease(T, Drag, Plant + .4) - Ease(T, Stops - .25, Stops + .12) - .62 * Sigh + .16 * Ease(T, Sighs + 3.6, End);
    }
    // How far the hero has been dragged.
    double Dragged(double T) const { return Track(T, {{Drag, 0.}, {Drag + .65, 62.}, {Plant, 170.}, {Plant + .55, 236.}, {Stops, Last}}); }
    // The turn of the weapon with its point down, tipped back against the pull.
    FQuat Driven(double Heading, double Tip) const
    {
        const V Shaft = Weapon.Is(TEXT("Spear")) ? Meadow::LanceAxis : Up;
        const V Way = FRotator(0., Heading, 0.).Vector();
        return FQuat::FindBetweenNormals(Shaft.GetSafeNormal(), (-Up + Way * Tip).GetSafeNormal());
    }
    double HiltHigh() const
    {
        if (!Weapon.Worn())
            return 13.; // Bare hands dig into the ground.
        const double Long = Weapon.Is(TEXT("Spear")) ? Meadow::LanceTip : Weapon.BladeEnd();
        return FMath::Min(104., .92 * Long - 22.);
    }
    V Palm(double T) const
    {
        const V Hand = Turned + FRotator(0., 178., 0.).RotateVector(Meadow::Terra::BurntHand(EBurnt::Turns));
        return FMath::Lerp(Hand + V(-20., -4., -15.), Hand + V(-3., 0., -5.), Ease(T, Touch - .5, Touch));
    }
    void Act(double T, Actor &Hero) const
    {
        constexpr double Pace = 100., Halt = Meet + .35, Brake = .9;
        const double Yet = FMath::Max(0., Halt - T), Gone = Yet >= Brake ? Pace * (Yet - Brake * .5) : Pace * Yet * Yet / Brake * .5;
        const double Draw2 = FMath::Max(0., Pull(T));
        Hero.Feet = V(-Gone, 0., 0.);
        Hero.Steps = 60. - Gone / Actor::StepLength;
        Hero.Walk = Ease(Yet, 0., Brake * .8);
        Hero.Stow = 1.;
        // On one knee, the cloak streams past the shoulder and not over the head.
        const double Bent = Ease(T, Plant, Plant + .6);
        Hero.Gust = FMath::Lerp(V(1., .05, .12), V(.34, .62, -.10), Bent) * (1500. * FMath::Pow(Draw2, 1.4)) + V(-.4, .5, 0.) * (24. + 14. * sin(T * .8));
        if (T < Still)
        {
            // From one to the next, and none of them has a face.
            Hero.Look = 34. * Swell(T, Ashes + .2, Ashes + .8, Ashes + 1.3, Ashes + 1.9) - 30. * Swell(T, Ashes + 1.6, Ashes + 2.1, Ashes + 2.5, Ashes + 3.);
            Hero.Nod = 5. * Swell(T, Meet, Meet + .4, Touch + .4, Touch + .8);
            Hero.Lean = 3. + 6. * Swell(T, Meet + .3, Touch, Touch + .15, Touch + .5);
            Hero.Reach = Swell(T, Touch - .85, Touch - .1, Touch + .25, Touch + .85);
            Hero.Palm = Palm(T);
            Hero.Wrist = FRotator(0., 0., 24.);
            Hero.Breath = .4 * sin(T * 1.8) + .8 * Swell(T, Touch + .15, Touch + .4, Touch + .6, Touch + 1.4);
            // It goes to ash in the hero's hand.
            const double Shy = Swell(T, Touch + .18, Touch + .5, Touch + .9, Still + .6);
            Hero.Lean -= 13. * Shy;
            Hero.Shrug = 5. * Shy;
            Hero.Twist = -11. * Shy;
            HalfStep(Hero, T, Touch + .22, Touch + .72, -1.);
            Hero.Nod += 9. * Swell(T, Touch + .6, Touch + 1., Still - .1, Still + .5);
            Alive(Hero, T, .35 * (1. - Hero.Walk));
            return;
        }
        const double Slip = Dragged(T), Base = -.5 * Actor::StepLength;
        Hero.Feet = V(Base + Slip * (Last - Base) / Last, 0., 0.);
        Hero.Steps = 59.5;
        Hero.Walk = 0.;
        if (T < Drag)
        {
            // Not a flake moves. Then all of them do, and the same way.
            Hero.Look = -26. * Swell(T, Still + .15, Still + .5, Still + .8, Still + 1.15) + 24. * Swell(T, Still + .85, Still + 1.2, Draws + .1, Draws + .5);
            Hero.Nod = -8. * Swell(T, Still + .1, Still + .5, Draws, Draws + .5);
            Hero.Eyes = FVector2D(-.6 * Swell(T, Still + .1, Still + .3, Still + .8, Still + 1.) + .6 * Swell(T, Still + .8, Still + 1., Draws, Draws + .3), .2);
            Hero.Breath = -.5 + 1.2 * Ease(T, Draws, Draws + .5);
            const double Brace = Ease(T, Opens - .1, Opens + .7);
            Hero.Crouch = 18. * Brace + 8. * Ease(T, Drag - .7, Drag);
            Hero.Lean = -5. * Swell(T, Draws, Draws + .4, Opens, Opens + .5) - 13. * Brace;
            Hero.Spread = .5 * Brace;
            Hero.Sway.X = -7. * Brace;
            HalfStep(Hero, T, Opens + .25, Opens + .72, -1.);
            HalfStep(Hero, T, Opens + 1.1, Opens + 1.55, 1.);
            Alive(Hero, T, .5 * (1. - Brace));
            Tremble(Hero, T, .5 * Brace);
            return;
        }
        // Both boots plough through the ash, the body thrown back.
        const double Down = Ease(T, Plant + .08, Plant + .75), Up3 = Ease(T, Wide2 + .9, Wide2 + 2.3), Knee = Down * (1. - Up3), Fight2 = 1. - Down;
        const double Broad = 15. + 6. * Fit.Broad;
        const V Slide = Hero.Feet;
        Hero.LeftFoot.On = Hero.RightFoot.On = Fight2 * Ease(T, Drag, Drag + .2);
        const double Catch = 9. * sin((T - Drag) * 13.) * (T < Plant);
        // A boot comes up and finds no hold, then the other one.
        const double Lost1 = Swell(T, Drag + .50, Drag + .66, Drag + .70, Drag + .88), Lost2 = Swell(T, Drag + .98, Drag + 1.12, Drag + 1.16, Drag + 1.32);
        Hero.LeftFoot.At = Slide + V(42. + Catch - 34. * Lost1, -Broad, 17. * Lost1);
        Hero.RightFoot.At = Slide + V(-30. - .5 * Catch + 26. * Lost2, Broad + 5., 14. * Lost2);
        Hero.LeftFoot.Turn = -10.;
        Hero.RightFoot.Turn = 34.;
        Hero.LeftFoot.Heel = 0.;
        Hero.Crouch = 26. * Fight2 + 13. * Swell(T, Drag, Drag + .15, Drag + .3, Drag + .6);
        Hero.Lean = (-21. + 15. * Lost1 - 9. * Lost2) * Fight2 + 13. * Down * (1. - Up3) - 5. * Down * Ease(T, Inside, Stops) * (1. - Up3);
        Hero.Sway.X = -17. * Fight2;
        Hero.Spread = .8 * Swell(T, Drag, Drag + .2, Plant - .7, Plant - .4);
        Hero.Twist = (15. * sin((T - Drag) * 5.) + 13. * Lost1 - 16. * Lost2) * Fight2;
        Hero.Crouch += 11. * (Lost1 + Lost2);
        Hero.Kneel = Knee;
        // Out with the weapon, over the head, and into the ground.
        const double Out4 = Ease(T, Drag + .35, Drag + .85), Away = Ease(T, Wide2 + 2., Wide2 + 2.9);
        Hero.Stow = 1. - Out4 * (1. - Away);
        const double High = Swell(T, Plant - .62, Plant - .22, Plant - .16, Plant);
        const double In = Ease(T, Plant - .16, Plant);
        Hero.Give = Ease(T, Plant - .62, Plant - .28) * (1. - Ease(T, Wide2 + 1.2, Wide2 + 2.));
        // A long shaft stands beside the face, not before it.
        const double Aside = Weapon.Is(TEXT("Spear")) * In;
        const V Front2 = Slide + V(FMath::Lerp(34., 47., In), FMath::Lerp(9., 7., In) + 7. * Aside, 0.);
        const double Grip = HiltHigh();
        Hero.Hilt = Front2 + Up * (FMath::Lerp(150. + Fit.Taller, Grip, In) + 22. * High + 4. * exp(-FMath::Max(0., T - Plant) * 9.) * sin((T - Plant) * 60.) * (T > Plant));
        // It bends back as the ground takes it along.
        Hero.Steel = Driven(-55. * Aside, .30 * Ease(T, Plant, Plant + .7) - .22 * (1. - In));
        Hero.Reach = Ease(T, Plant - .5, Plant - .2) * (1. - Ease(T, Wide2 + 1., Wide2 + 1.8));
        Hero.Palm = Hero.Hilt + (Weapon.Worn() ? V(-3., -8., Weapon.Is(TEXT("Dagger")) ? 5. : 11.) : V(4., -30., -5.));
        Hero.Shrug = 7. * Swell(T, Plant - .5, Plant - .2, Plant, Plant + .4) + 4. * Knee * (T < Stops);
        // Head down against it, eyes on what comes nearer. Then it is over.
        const double Quiet = Ease(T, Stops, Stops + .5);
        Hero.Nod = 6. * Fight2 + (15. - 20. * Swell(T, Inside, Inside + .4, Stops, Stops + .5)) * Knee + 13. * Up3 - 9. * Ease(T, Sighs, Sighs + 1.2);
        Hero.Breath = Quiet * (1. - .75 * Ease(T, Wide2 + 1., Sighs)) * sin((T - Stops) * 4.8);
        Hero.Lids = .9 * Swell(T, Stops + .2, Stops + .45, Stops + .7, Stops + 1.);
        // A warm breath comes up, and an arm goes before the face.
        const double Warm2 = Swell(T, Sighs + .25, Sighs + .8, Sighs + 1.7, Sighs + 2.7);
        Hero.Lean -= 8. * Warm2;
        if (T > Sighs)
        {
            Hero.Reach = Warm2;
            Hero.Palm = Hero.Feet + V(33., 3., 183. + .9 * Fit.Taller);
            Hero.Wrist = FRotator(0., 0., 60.);
        }
        Hero.RightFoot.On = FMath::Max(Hero.RightFoot.On, 0.);
        Hero.Look = 13. * Swell(T, Sighs + 2.6, Sighs + 3.1, End - 1.5, End - .6);
        Hero.Gust += V(-1., .1, .35) * (620. * FMath::Max(0., -Pull(T) - 0.) * (T > Sighs));
        Alive(Hero, T, .7 * Ease(T, Wide2 + 1.8, Wide2 + 3.));
        Tremble(Hero, T, .75 * Swell(T, Drag, Drag + .2, Stops - .1, Stops));
    }

    void Watch(double T, Shot &Out, double Held, bool Away) const
    {
        Lens &Cam = Out.Camera;
        const double Sway = .8 * sin(T * .9) + .5 * sin(T * 1.7), Tall = Fit.Taller;
        const V At = Out.Hero.Feet;
        if (Away || T < Meet)
        {
            // They all come toward us. One of them is alive.
            Out.Cut = Away ? 30 : 11;
            const double S = Away ? 1. - exp(-Held / 30.) : Ease(T, Ashes - .8, Meet + .6);
            Cam.Eye = FMath::Lerp(V(262., -128., 118.), V(432., -168., 138.), S) + V(0., 0., .4 * Tall + Sway);
            Cam.Target = FMath::Lerp(V(-420., 14., 140.), V(-300., 60., 136.), S);
            Cam.View = 58.;
            Cam.Focus = Away ? 520. : FMath::Max(260., Cam.Eye.X - At.X);
            Cam.Stop = 5.;
            Out.Dark = Away ? 0. : 1. - Ease(T, Ashes, Ashes + .7);
        }
        else if (T < Still)
        {
            Out.Cut = 12;
            const double S = Ease(T, Meet - .3, Still + .4), Near = Ease(T, Touch - .7, Touch + .3);
            Cam.Eye = FMath::Lerp(V(96., -430., 138.), V(60., -352., 146.), S) + V(0., 0., .5 * Tall + .4 * Sway);
            Cam.Target = FMath::Lerp(V(50., 0., 143.), V(44., 0., 150.), Near) + V(-62. * Ease(T, Touch + .3, Still), 0., .5 * Tall);
            Cam.View = 54.;
            Cam.Stop = 4.5;
        }
        else if (T < Opens)
        {
            // The face, and the ash in the air before it.
            Out.Cut = 13;
            const double S = Ease(T, Still - .4, Opens + .5);
            const V Head = At + V(6., 0., 209. + Fit.Face);
            Cam.Eye = Head + FMath::Lerp(V(166., 66., -18.), V(140., 48., -12.), S) + Up * (.4 * Sway);
            Cam.Target = Head + V(0., 9., 1.);
            Cam.View = 48.;
            Cam.Stop = 3.6;
        }
        else if (T < Drag)
        {
            // Over the hero, to where the ground goes.
            Out.Cut = 14;
            const double S = Ease(T, Opens - .3, Drag + .4);
            Cam.Eye = FMath::Lerp(V(-470., -190., 262.), V(-410., -170., 292.), S) + Up * Sway;
            Cam.Target = FMath::Lerp(V(900., 60., 116.), V(900., 40., 60.), S);
            Cam.View = 56.;
            Cam.Focus = 900.;
            Cam.Stop = 9.;
            Shake(Cam, T, 1. + 5. * Swell(T, Opens + .1, Opens + .5, Drag - .4, Drag + .6));
        }
        else if (T < Inside)
        {
            // Along with the hero, close to the ground.
            Out.Cut = 15;
            const double S = Ease(T, Drag - .3, Inside + .3), Low = Ease(T, Plant - .1, Plant + .7);
            const double X = FMath::Lerp(Out.Hero.Feet.X, -62. + 380. * S, .35);
            Cam.Eye = V(X + FMath::Lerp(150., 92., S), FMath::Lerp(-470., -404., S), FMath::Lerp(84., 54., S)) + V(0., 0., .3 * Tall);
            Cam.Target = V(X + FMath::Lerp(8., 26., S), 0., FMath::Lerp(112., 88., Low) + .4 * Tall);
            Cam.View = 62.;
            Cam.Stop = 6.;
            Shake(Cam, T, 2.2 + 7. * exp(-FMath::Max(0., T - Plant) * 6.) * (T > Plant));
        }
        else if (T < Wide2)
        {
            // Out of the mouth, back at the one who holds on.
            Out.Cut = 16;
            const double S = Ease(T, Inside - .3, Wide2 + .2);
            Cam.Eye = FMath::Lerp(V(1010., -150., -168.), V(860., -110., -86.), S);
            Cam.Target = V(Out.Hero.Feet.X + 20., 0., FMath::Lerp(74., 86., S));
            Cam.View = 44.;
            Cam.Stop = 7.;
            Shake(Cam, T, 3.2 * (1. - Ease(T, Stops - .2, Stops + .1)));
        }
        else
        {
            Out.Cut = 17;
            const double S = 1. - exp(-(T - Wide2) * .42);
            Cam.Eye = FMath::Lerp(V(-150., -260., 168.), V(-600., -470., 560.), S) + V(0., 0., .5 * Tall + Sway);
            Cam.Target = FMath::Lerp(V(900., 90., 40.), V(1500., 210., -40.), S);
            Cam.View = 56.;
            Cam.Focus = 900.;
            Cam.Stop = 9.;
        }
    }

    void PlayLand(double T, Shot &Out, bool Away) override
    {
        const double Held = -T;
        if (Away)
            T = Ashes + 1.2;
        const double Dark2 = Ease(T, Opens, Drag + 1.2), Sigh = FMath::Max(0., -Pull(T)) * (T > Sighs), Quiet = Ease(T, Stops, Stops + .8);
        Mood &Light = Out.Light;
        // A low sun behind the ash, over the place where they all go.
        Light.SunYaw = 201.;
        Light.SunPitch = -13.;
        Light.Sun = FMath::Lerp(7.5, 1.1, Dark2);
        Light.SunTint = FMath::Lerp(FLinearColor(1.f, .60f, .36f), FLinearColor(.72f, .42f, .60f), float(Dark2));
        Light.Sky = FMath::Lerp(1.9, 1.0, Dark2);
        Light.Air = FMath::Lerp(FLinearColor(.30f, .215f, .205f), FLinearColor(.050f, .030f, .075f), float(Dark2));
        Light.Veil = 420.;
        Light.Density = .16;
        Light.Haze = FMath::Lerp(.82, .74, Dark2);
        Light.Bloom = .42;
        Light.Shadows = 4200.;
        Light.Face = FMath::Lerp(1.2, .7, Dark2);
        Light.Rim = FMath::Lerp(2.4, 3.1, Dark2);
        Light.Fill = .8;
        Light.RimTint = FMath::Lerp(FLinearColor(1.f, .66f, .42f), FLinearColor(.62f, .36f, 1.f), float(Dark2));
        Light.Bounce = .35;
        Light.BounceTint = FMath::Lerp(FLinearColor(1.f, .62f, .42f), FLinearColor(.55f, .3f, 1.f), float(Dark2));
        Out.Sky = T < Opens ? 1 : T < Drag ? 2 : 3;
        Act(T, Out.Hero);
        if (Away)
            Out.Hero.Feet = V(-20000., 0., 0.);
        Watch(T, Out, Held, Away);

        for (auto *Skin : Grounds)
        {
            Skin->SetScalarParameterValue(TEXT("Reach"), T);
            Skin->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
            Skin->SetScalarParameterValue(TEXT("Heat"), 1.);
            Skin->SetScalarParameterValue(TEXT("Power"), 1. + 1.6 * FMath::Max(0., Pull(T)));
            Skin->SetVectorParameterValue(TEXT("Tint"), FLinearColor(1.5f, .42f, .10f));
        }
        Clear(T);
        CrowdPart->SetCastShadow(T < Opens); // In the dark nobody would see it.
        const bool Open = T > Opens - .05;
        Gullet->SetVisibility(Open);
        Pupil->SetVisibility(Open);
        const double Pulse = .5 + .5 * sin((T - Opens) * 2.6);
        GulletSkin->SetScalarParameterValue(TEXT("Reach"), 100.);
        GulletSkin->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
        GulletSkin->SetScalarParameterValue(TEXT("Heat"), .62 + .2 * Pulse * (1. - .6 * Quiet) + .3 * Sigh);
        GulletSkin->SetScalarParameterValue(TEXT("Power"), .8 + .5 * Pulse * (1. - .5 * Quiet) + 1.3 * Sigh);
        GulletSkin->SetVectorParameterValue(TEXT("Tint"), FLinearColor(.95f, .34f, 2.1f));
        GulletSkin->SetScalarParameterValue(TEXT("Tinted"), 1.);
        for (auto &One : Teeth)
        {
            const double Age = T - Opens - One->Late, Up3 = Age <= 0. ? 0. : 1. - exp(-Age * 3.4) * cos(Age * 5.);
            One->Part->SetVisibility(Age > 0.);
            One->Part->SetRelativeLocation(District + One->At - Up * (One->Deep * (1. - Up3)));
        }
        for (Walker &One : Walkers)
        {
            const bool First = One.Kind == EBurnt::Turns;
            // The first goes when it is touched. The others lose their hold, slide and tip.
            const double Age = T - (First ? Touch + .12 : One.Goes), Pulled = First ? 0. : FMath::Max(0., Age);
            V At = One.At + V(Pulled * Pulled * 330., -.0010 * One.At.Y * Pulled * Pulled * 330., 0.);
            const FQuat Tip = FQuat(V(0., 1., 0.), FMath::DegreesToRadians(FMath::Min(80., 60. * Pulled * Pulled))) * FRotator(0., One.Turn, 0.).Quaternion();
            One.Part->SetVisibility(Age < (First ? 2.4 : 1.9));
            One.Part->SetRelativeTransform(FTransform(Tip, District + At, V(One.Size)));
            One.Skin->SetScalarParameterValue(TEXT("Reach"), First ? Age * 1.25 : Age - .35);
            One.Skin->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
            One.Skin->SetScalarParameterValue(TEXT("Power"), 1.1 + 1.5 * FMath::Max(0., Pull(T)));
            One.Skin->SetVectorParameterValue(TEXT("Tint"), FLinearColor(1.7f, .34f, .06f));
        }
        Air Sky(Out.Camera);
        Smoulder(T, Out, Sky);
        Sky.Light.Apply(Motes, Motes->GetMaterial(0));
        Sky.Dust.Apply(Billows, Billows->GetMaterial(0));
        Deep2->SetIntensity(Away ? 0. : (2.4e6 * Ease(T, Opens + .2, Drag) * (.6 + .4 * Pulse) * (1. - .35 * Quiet) + 6.e6 * Sigh));
        Lip->SetIntensity(2.4e4 * (1. - .5 * Quiet));
        // It lights the hero for the look out of the mouth. In other shots it only costs.
        Lip->SetVisibility(!Away && T >= Inside && T < Wide2);
        Kindle->SetIntensity(5200. * Swell(T, Touch, Touch + .2, Touch + .7, Touch + 1.7));
    }

    // Where a flake of ash is that started here. It falls, stands still, and
    // then it goes where everything goes.
    V Flake(const V &Home, double T, double Speed, int I, double Low, double High) const
    {
        const double Fell = FMath::Min(T, Still - .25 + .3 * Part(I, 40)), Tall = High - Low;
        V P = Home;
        P.Z = Low + FMath::Fmod(FMath::Fmod(Home.Z - Low - Speed * Fell, Tall) + Tall, Tall);
        P.X += 17. * sin(Fell * .8 + I) + 7. * sin(Fell * 2.1 + I * 2.);
        P.Y += 15. * sin(Fell * .7 + I * 1.7);
        return P;
    }
    void Smoulder(double T, const Shot &Out, Air &Sky) const
    {
        const FLinearColor Hot(1.f, .40f, .10f), Violet(.52f, .20f, 1.f);
        FRandomStream Pick(1819);
        const double Lit2 = 1. - .72 * Ease(T, Opens, Drag + 1.);
        const FLinearColor Grey = FLinearColor(.56f, .50f, .50f) * float(Lit2), Rose = FLinearColor(.80f, .52f, .40f) * float(Lit2);
        const V Eye = Out.Camera.Eye;
        // Ash like snow, all around whoever looks. Each flake lives in a box that
        // comes along, and wraps round at its sides.
        const double Go = FMath::Max(0., T - Draws), Swept = T < Stops ? 26. * Go * Go + 34. * FMath::Pow(Go, 3.4) : 0.;
        const bool Hush = T > Stops;
        for (int I = 0; I < 620; ++I)
        {
            constexpr double Box = 1100.;
            V Home(Pick.FRand() * Box, Pick.FRand() * Box, Pick.FRand() * 520.);
            const double Size = Pick.FRandRange(1.0, 2.7), Speed = Pick.FRandRange(26., 58.), Key = Pick.FRand();
            V P = Hush ? Flake(Home, 0., 0., I, 0., 520.) + V(0., 0., 0.) : Flake(Home, T, Speed, I, 0., 520.);
            if (Hush)
            {
                // First nothing moves. Then the breath lifts it, and it comes down again.
                const double Age = T - Stops, Lift = Track(T, {{Sighs, 0.}, {Sighs + 2.2, 1.}, {End + 2., 1.35}});
                P += V(-560. * Lift, 60. * Lift * sin(I), 150. * Lift - 7. * Age);
            }
            else
                P.X += Swept * (.7 + .6 * Key);
            auto Wrap = [&](double A, double Mid) { return Mid - Box * .5 + FMath::Fmod(FMath::Fmod(A - Mid + Box * .5, Box) + Box, Box); };
            const V Sight = Sky.Sight;
            P.X = Wrap(P.X, Eye.X + Sight.X * 480.);
            P.Y = Wrap(P.Y, Eye.Y + Sight.Y * 480.);
            P.Z = FMath::Fmod(P.Z + 520., 520.) + FMath::Min(0., Eye.Z - 60.);
            const double Far = (P - Eye) | Sight;
            if (Far < 34.)
                continue;
            // Those that rush by leave a streak.
            const double Rush = T < Stops ? FMath::Min(1., .012 * (52. * Go + 115. * FMath::Pow(Go, 2.4)) / 9.) : 0.;
            const V Long = V(1., -.0004 * P.Y, 0.) * (Size * 9. * Rush);
            Sky.Dust.Puff(P, Sky.Wide * Size + Long, Sky.Tall * Size, FMath::Lerp(Grey, Rose, float(Key)), .85f * float(FMath::SmoothStep(34., 90., Far)), float(Key * 9.));
            if (I % 9 == 0)
                Sky.Mote(P + V(9., 5., 4.), 1.5, Hot, 1.5 * (.6 + .4 * sin(T * 5. + I)));
        }
        // Those that hang before the hero's face.
        if (T > Still - .3 && T < Opens + .1)
            for (int I = 0; I < 70; ++I)
            {
                const double Key = Part(I, 110), Deep3 = FMath::Lerp(46., 128., Part(I, 111)), Off = 26. * Go * Go * (.7 + .6 * Key) + 90. * FMath::Pow(Go, 3.);
                const V P = V(Deep3 + 6., 130. * (Part(I, 112) - .5) + .35 * Deep3, 209. + Fit.Face + 82. * (Part(I, 113) - .5)) + V(Out.Hero.Feet.X - Off, .8 * sin(T * .7 + I), 0.);
                const double Far = (P - Eye) | Sky.Sight;
                if (Far > 16.)
                    Sky.Dust.Puff(P, Sky.Wide * (.45 + .75 * Key), Sky.Tall * (.45 + .75 * Key), FMath::Lerp(Grey, Rose, float(Key)) * 1.25f, .9f * float(FMath::SmoothStep(16., 40., Far)), float(Key * 9.));
            }
        // The sun, for as long as it is there.
        const V Sun = V(33000. * cos(.36), 33000. * sin(.36), 7300.);
        const double Shine = 1. - Ease(T, Opens + .3, Drag + .2);
        Sky.Mote(Sun, 1500., FLinearColor(1.f, .62f, .36f), 2.2 * Shine);
        Sky.Mote(Sun, 6200., FLinearColor(1.f, .46f, .24f), .42 * Shine);
        // Smoke that crawls between the walkers.
        for (int I = 0; I < 34; ++I)
        {
            const double X = Pick.FRandRange(-900., 1500.), Y = Pick.FRandRange(-520., 520.), Size = Pick.FRandRange(90., 210.), Key = Pick.FRand();
            const double Off = T > Draws && T < Stops ? 60. * Go * Go : 0.;
            if (T < Stops)
                Sky.Puff(V(X + Off - 10. * T, Y, 26. + 16. * Key), Size, FMath::Lerp(Grey, Rose, .3f) * .8f, .10 * (1. - .8 * Ease(T, Drag, Plant)), Key * 9., Key * Tau + .05 * T);
        }
        // The one that was touched, on its way down.
        auto Crumble = [&](const V &At, double Age, double Long2, int Count, double Drawn, int Seed) {
            if (Age < 0. || Age > Long2 + 1.4)
                return;
            for (int I = 0; I < Count; ++I)
            {
                const double Start = Long2 * Part(Seed + I, 1), Life = .7 + .8 * Part(Seed + I, 2), Old = Age - Start, U = Old / Life;
                if (U <= 0. || U >= 1.)
                    continue;
                const double A = Part(Seed + I, 3) * Tau, High = 165. * (1. - Start / Long2 * .85) * (.75 + .3 * Part(Seed + I, 4));
                const V P = At + V(cos(A) * 15. + Drawn * Old * Old, sin(A) * 17., FMath::Max(3., High - (Drawn > 0. ? 60. : 150.) * Old * Old)) + V(cos(A), sin(A), 0.) * (24. * Old);
                if (I % 4)
                    Sky.Puff(P, 5. + 19. * FMath::Sqrt(U), Grey * .55f, .30 * FMath::Square(1. - U), I * .37, A + Old);
                else
                    Sky.Mote(P, .8 + 1.4 * Part(Seed + I, 5), Hot, 3.6 * (1. - U));
            }
        };
        Crumble(Turned, T - Touch - .1, 1.3, 170, 0., 100);
        int Seed = 900;
        for (const Walker &One : Walkers)
        {
            const double Age = T - One.Goes;
            if (One.Kind != EBurnt::Turns)
                Crumble(One.At + V(FMath::Square(FMath::Clamp(Age, 0., 1.6)) * 330., 0., 0.), Age - .2, 1.1, 46, 640., Seed);
            Seed += 200;
        }
        if (T < Opens)
            return;
        // Under the ash the ground still glows, where boots and steel have cut it.
        for (int K = 0; K < 3; ++K)
        {
            const double From = K < 2 ? Drag : Plant, Until = K < 2 ? Plant + .5 : Stops;
            for (double Then = From; Then < FMath::Min(T, Until); Then += .006)
            {
                const double Base = -.5 * Actor::StepLength, X = Base + Dragged(Then) * (Last - Base) / Last + (K == 0 ? 36. : K == 1 ? -34. : 47.), Old = T - Then;
                const double Y = K == 0 ? -17. : K == 1 ? 24. : 7.;
                const int N = int((Then - From) / .006 + .5);
                const V P(X + 5. * Part(N, 50 + K), Y + 13. * (Part(N, 60 + K) - .5), Plain(X, Y) + 1.);
                Sky.Mote(P, .9 + 1.8 * FMath::Square(Part(N, 70 + K)), FLinearColor(1.f, .20f, .03f), 2.4 * Part(N, 75 + K) * exp(-Old * 1.7));
                if (N % 6 == 0 && Old < 1.1)
                {
                    const double U = Old / 1.1;
                    Sky.Puff(P + V(190. * Old + 420. * Old * Old, 34. * (Part(N, 80 + K) - .5) * Old, 7. + 46. * Old), 9. + 46. * FMath::Sqrt(U), Grey * .85f, .34 * FMath::Square(1. - U), N * .7, N + 2. * Old);
                    Sky.Mote(P + V(260. * Old + 420. * Old * Old, 90. * (Part(N, 90 + K) - .5) * Old, 100. * Old * (1.2 - Old) * Part(N, 95)), 1.2, Hot, 4. * (1. - U));
                }
            }
        }
        // The edge of the ground breaks off in dust that never comes up again.
        for (int I = 0; I < 150; ++I)
        {
            const double A = UE_DOUBLE_PI + 2.4 * (Pick.FRand() - .5), Start = FMath::Lerp(Opens + .2, Stops - .2, double(Pick.FRand())), Life = Pick.FRandRange(.9, 2.), Old = T - Start, U = Old / Life, Key = Pick.FRand();
            if (U <= 0. || U >= 1.)
                continue;
            const double S = Start < Opens + 2.1 ? .80 * FMath::Pow(FMath::Max(0., Start - Opens - .1) / 2., 1. / 1.35) : .80 + .20 * FMath::Pow((Start - Opens - 2.1) / (Stops - .35 - Opens - 2.1), 1.25);
            const V In(-cos(A), -sin(A), 0.), P = Mouth - In * (RimAt(A) * S) + In * (260. * Old * Old) + Up * (28. * Old - 210. * Old * Old);
            Sky.Puff(P, 46. + 130. * FMath::Sqrt(U), Grey * .7f, .26 * FMath::SmoothStep(0., .12, U) * FMath::Square(1. - U), Key * 9., A * 3. + Old);
            if (I % 3 == 0)
                Sky.Mote(P + In * 40., 3. + 4. * Key, Hot, 3. * (1. - U));
        }
        // The black in the middle, as the core below.
        const double There = Ease(T, Opens + .3, Drag), Beat = .5 + .5 * sin((T - Opens) * 2.6), Sigh = FMath::Max(0., -Pull(T)) * (T > Sighs);
        Ring(Sky, Mouth + Up * EyeAt, EyeWide, T, There * (.55 + .25 * Beat + .8 * Sigh));
        Sky.Mote(Mouth + Up * EyeAt, 1500., Violet, There * (.10 + .05 * Beat + .3 * Sigh));
        // Sparks that rise with the breath, and a slow whirl of ash over it all.
        for (int I = 0; I < 230; ++I)
        {
            const double A = Pick.FRand() * Tau, R = FMath::Sqrt(Pick.FRand()) * 1450., Key = Pick.FRand(), Start = Sighs + 1.6 * Pick.FRand(), Old = T - Start;
            const double Rise = 620. * (1. - exp(-Old * .8)) * (.5 + Key);
            if (Old > 0.)
                Sky.Mote(Mouth + V(cos(A + .1 * Old) * R - 110. * Old, sin(A + .1 * Old) * R, -330. + Rise), 2.5 + 5. * Key, I % 3 ? Violet : Hot, 3. * Ease(Old, 0., .5) * exp(-Old * .42));
        }
        for (int I = 0; I < 80; ++I)
        {
            const double A0 = Pick.FRand() * Tau, Ring2 = Pick.FRand(), Key = Pick.FRand(), R = FMath::Lerp(700., 5200., Ring2);
            const double A = A0 + (T - Opens) * (.10 + .34 * (1. - Ring2)) * (1. - .7 * Quieten(T));
            const V P = Mouth + V(cos(A) * R, sin(A) * R, 900. + 1500. * Ring2 + 200. * sin(A * 2. + Key * 9.));
            Sky.Puff(P, 520. + 700. * Ring2, FMath::Lerp(FLinearColor(.11f, .075f, .10f), FLinearColor(.17f, .09f, .27f), float(1. - Ring2)), .30 * There, Key * 9., -A);
        }
    }
    static double Quieten(double T) { return Ease(T, Stops, Stops + 1.5); }

    // Something breathes. All the music goes in and out with it, and where it
    // holds its breath there is none.
    void Compose(TArray<int16> &Out) const override
    {
        const double Last2 = Ends() + 3.2, Key = About().Key;
        Score S(Last2);
        FRandomStream Pick(1820);
        auto Heart2 = [&](double At, double Level) {
            S.Drum(At, Level, 44.);
            S.Drum(At + .23, .62 * Level, 39.);
        };
        // Air that goes in gets higher on its way, and air that comes out lower.
        auto Breathe = [&](double From, double Until, double Level, bool In, double Low, double High, int Seed) {
            for (int I = 0; I < 3; ++I)
                S.Wind(From, Until, Low * (1. + I), High * (.4 + .7 * I), [&](double T) {
                    const double U = (T - From) / (Until - From), Mid = In ? .35 + .3 * I : .75 - .3 * I;
                    return Level * sin(UE_DOUBLE_PI * U) * exp(-FMath::Square((U - Mid) / .34));
                }, .2 * (I - 1), .5, Seed + I);
        };
        auto Chord = [&](double From, double Until, double Size, std::initializer_list<double> Notes, double Attack, double Release, double Bright, double Voices) {
            for (const double Step : Notes)
            {
                const double N = Key + Step;
                S.Strings(N, {From, Until, Size * (Step < 13. ? .19 : .10), .6 * sin(N * 1.7), Attack, Release}, Bright);
                if (Step > 11.)
                    S.Choir(N, {From, Until, Voices * .085 * Size, .5 * sin(N * 2.3), Attack * .9, Release, .9});
            }
        };

        // Below. Each flame that goes takes a voice along.
        constexpr double First = 8.85 + DeepShift, Second = 9.4 + DeepShift, Wakes = Ignite + DeepShift, Third = 13.65 + DeepShift;
        Breathe(.1, 2.3, .34, true, 90., 900., 3);
        Breathe(3.3, 5.1, .22, true, 70., 700., 7);
        S.Strings(Key + 24., {.1, First, .10, -.3, .7, .12}, .3);
        S.Strings(Key + 31., {.1, Second, .10, .3, .7, .12}, .3);
        S.Strings(Key + 36., {.1, Third, .055, 0., .9, .10}, .3);
        S.Strings(Key + 12., {.1, Ashes, .15, 0., 1., .5}, .2);
        for (const double At : {First, Second, Third})
        {
            S.Wind(At - .45, At + .05, 500., 4200., [&](double T) { return .30 * FMath::Square((T - At + .45) / .5); }, At == First ? .4 : At == Second ? -.4 : 0., .4, 11 + int(At * 9.));
            S.Drum(At + .02, .26, 58.);
        }
        Chord(Wakes + .1, Ashes - .5, .85, {0, 7, 12, 13, 19, 25}, 1.1, .7, .2, 1.1);
        for (double At = Wakes + .4; At < Ashes; At += 1.15)
            Heart2(At, At < Face + DeepShift ? .52 : .34);

        // The road. A slow march, for people who have long been gone.
        S.Wind(Ashes - .2, Still - .05, 180., 1300., [](double T) { return (.10 + .03 * sin(T * .9)) * Swell(T, Ashes - .2, Ashes + 1., Still - .5, Still - .05); }, .1, .4, 21);
        Actor Now, Then;
        for (double T = Ashes; T < Still; T += 1. / 60.)
        {
            Act(T, Now);
            Act(T - 1. / 60., Then);
            if (FMath::FloorToInt(Now.Steps * 2.) != FMath::FloorToInt(Then.Steps * 2.))
                S.Step(T, .40, .15 * (FMath::FloorToInt(Now.Steps * 2.) % 2 ? 1. : -1.), false, 5 + int(T * 9.));
        }
        for (const double At : {Ashes + .1, Ashes + 1.3, Ashes + 1.7, Ashes + 2.5, Ashes + 3.7})
            S.Drum(At, .30, 50.);
        Chord(Ashes, Ashes + 2.45, .85, {0, 12, 19, 24, 27}, .5, .4, .25, 1.);
        Chord(Ashes + 2.4, Touch + .15, .85, {-4, 8, 15, 20, 27}, .4, .25, .25, 1.);
        const TTuple<double, double, double> Song[] = {{.0, .8, 31.}, {.8, 1.2, 34.}, {1.2, 2.4, 36.}, {2.4, 3.2, 32.}, {3.2, 4.3, 31.}};
        for (const auto &[From, Until, Step] : Song)
            S.Horn(Key + Step - 12., {Ashes + .15 + From, Ashes + .15 + Until, .20, -.2, .09, .3});
        S.Flute(Key + 55., {Touch - .7, Touch + .15, .05, .2, .5, .2});
        // It goes to ash. The notes run through the fingers.
        S.Wind(Touch + .1, Still - .02, 900., 7000., [](double T) { return .30 * Swell(T, Touch + .1, Touch + .3, Touch + .5, Still - .05); }, -.2, .4, 31);
        for (int I = 0; I < 22; ++I)
        {
            static constexpr double Down3[] = {0., 2., 4., 7., 9.};
            S.Harp(Key + 60. - Down3[I % 5] - 12. * (I / 5), Touch + .14 + .042 * I + .01 * Pick.FRand(), .10 - .003 * I, .5 - I * .04);
        }
        for (int I = 0; I < 9; ++I)
            S.Step(Touch + .3 + .13 * I, .16, -.2, false, 40 + I);

        // Nothing at all. Then one low note that wasn't there before.
        S.Bell(Key + 67., Still + .12, .028, .1, 1.5);
        Heart2(Still + .45, .16);
        S.Strings(Key + 61., {Still + .3, Opens, .014, 0., .8, .15}, .4);
        S.Wind(Draws - .5, Stops, 45., 260., [this](double T) { return .72 * FMath::Max(0., Pull(T)); }, 0., .4, 51);
        S.Wind(Draws - .2, Stops, 260., 2600., [this](double T) { return .38 * FMath::Max(0., Pull(T)) * (.85 + .15 * sin(T * 9.)); }, 0., .4, 52);
        S.Wind(Drag, Stops, 1500., 8000., [this](double T) { return .17 * FMath::Max(0., Pull(T)) * (.75 + .25 * sin(T * 13.)); }, 0., .4, 53);

        // The ground goes.
        S.Drum(Opens, 1.05, 34.);
        for (int I = 0; I < 26; ++I)
        {
            const double At = Opens + .1 + (Stops - Opens - .4) * FMath::Pow(I / 26., .9) + .1 * Pick.FRand();
            S.Drum(At, .16 + .12 * Pick.FRand(), Pick.FRandRange(48.f, 92.f));
            S.Step(At + .03, .7, Pick.FRandRange(-.7f, .7f), true, 60 + I);
        }
        Chord(Opens - .05, Drag, 1.05, {0, 1, 12, 18, 24, 25, 30}, .12, .3, .75, 1.1);
        S.Horn(Key + 12., {Opens, Drag - .1, .38, -.2, .06, .4});
        S.Horn(Key + 18., {Opens + .5, Drag - .1, .34, .2, .06, .4});
        // Dragged along. Short strokes that climb a half step at a time.
        constexpr double Beat = .1938;
        for (int I = 0; Drag + I * Beat < Stops - .08; ++I)
        {
            const double At = Drag + I * Beat, Rise = I / 4, Loud = .55 + .45 * Ease(At, Drag, Inside);
            const bool Strong = I % 8 == 0 || I % 8 == 3 || I % 8 == 6;
            S.Drum(At, (Strong ? .34 : .12) * Loud, Strong ? 48. : 70.);
            for (const double Oct : {12., 24., 36.})
                S.Strings(Key + Oct + Rise + (I % 4 == 2 ? 1. : 0.), {At, At + .10, (Strong ? .19 : .13) * Loud * (Oct > 30. ? .5 : 1.), .012 * Oct - .3, .015, .09}, .75);
        }
        for (int I = 0; I < 3; ++I)
            for (const double Off : {24., 31., 36.})
                S.Horn(Key + Off + I * 2. - 12., {Drag + .02 + I * 1.55, FMath::Min(Drag + 1.5 + I * 1.55, Stops - .1), .19, .25 * sin(Off), .07, .1});
        S.Choir(Key + 37., {Plant, Stops - .06, .10, -.3, 1.6, .05, .9});
        S.Choir(Key + 42., {Inside - .6, Stops - .06, .11, .3, 1.2, .05, .9});
        // Boots through the ash, and the weapon into the ground.
        S.Wind(Drag, Plant + .7, 500., 3400., [](double T) { return .34 * Swell(T, Drag, Drag + .15, Plant + .1, Plant + .7) * (.7 + .3 * sin(T * 41.)); }, -.1, .2, 81);
        S.Wind(Plant - .28, Plant + .02, 300., 2100., [](double T) { return .40 * Swell(T, Plant - .28, Plant - .08, Plant - .03, Plant + .02); }, 0., .2, 82);
        S.Drum(Plant, 1.0, 56.);
        for (const double N : {71., 78.6, 85.1})
            S.Bell(N, Plant + .01, .055, .1, .9);
        S.Wind(Plant, Stops, 700., 5200., [](double T) { return .30 * exp(-(T - Plant) * 5.) + .10 * Ease(T, Plant + .5, Stops) * (.5 + .5 * sin(T * 57.)); }, .1, .25, 83);

        // It stops. A heart, and somebody who is out of breath.
        for (int I = 0; I < 3; ++I)
            Heart2(Stops + .30 + I * .95, .30 - .04 * I);
        for (int I = 0; I < 3; ++I)
        {
            // As the shoulders go up and down.
            const double At = Stops + .02 + I * UE_DOUBLE_PI * 2. / 4.8;
            S.Wind(At, At + .55, 900., 3600., [&](double T) { return .085 * (1. - .22 * I) * Swell(T, At, At + .2, At + .3, At + .55); }, .05, .1, 90 + I);
            S.Wind(At + .62, At + 1.25, 420., 1700., [&](double T) { return .11 * (1. - .22 * I) * Swell(T, At + .62, At + .75, At + .85, At + 1.25); }, .05, .1, 95 + I);
        }
        Chord(Wide2 + .2, Sighs + .1, .55, {0, 12, 19}, 1.4, .5, .1, .8);
        // And then it breathes out.
        Breathe(Sighs - .1, Sighs + 3.6, .70, false, 50., 620., 101);
        S.Wind(Sighs, Sighs + 3.4, 700., 3800., [](double T) { return .15 * Swell(T, Sighs, Sighs + .8, Sighs + 1.4, Sighs + 3.4); }, 0., .5, 105);
        S.Drum(Sighs + .15, .62, 34.);
        Chord(Sighs, Sighs + 2.0, .95, {-4, 8, 15, 20, 24, 27, 32}, .8, .5, .45, 1.2);
        Chord(Sighs + 1.95, Sighs + 3.4, .92, {-2, 10, 17, 22, 25, 29, 34}, .3, .4, .45, 1.2);
        Chord(Sighs + 3.35, End + 1.2, .95, {0, 12, 13, 19, 24, 27, 31, 36}, .35, 1.6, .4, 1.25);
        for (const auto &[From, Until, Step] : {TTuple<double, double, double>{.0, .7, 31.}, {.7, 1.1, 34.}, {1.1, 2.2, 36.}, {2.2, 2.9, 34.}, {2.9, 3.5, 32.}, {3.5, 5.6, 31.}})
        {
            S.Horn(Key + Step - 12., {Sighs + .1 + From, Sighs + .1 + Until, .22, -.25, .08, .35});
            S.Horn(Key + Step, {Sighs + .1 + From, Sighs + .1 + Until, .12, .25, .08, .35});
        }
        S.Drum(Sighs + 1.95, .45, 40.);
        S.Drum(Sighs + 3.35, .62, 36.);
        for (double At = Sighs + 4.3; At < End + 1.6; At += 1.2)
            Heart2(At, .34);
        Breathe(End - 1.4, Last2, .22, true, 60., 700., 111);
        S.Finish(Out);
    }
};
} // namespace

static const Billing BlackMouthBilling(TEXT("BlackMouth"), TEXT("The Black Mouth opens"), TEXT("The flames lean toward the dark."),
                                       []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<Maw, ESPMode::ThreadSafe>(); });
} // namespace Cinema

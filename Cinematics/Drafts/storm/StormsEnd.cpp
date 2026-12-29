#include "StormsEnd.h"
#include "Algo/BinarySearch.h"
#include "Cinema.h"
#include "Bestiary.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Highland.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "OpenSea.h"
#include "ProceduralMeshComponent.h"
#include "QuestLandscapeBrush.h"
#include "Scenery.h"

// The Undying Storm falls. What the hero has just cut down on the highest tower
// of the citadel was only the part of it that fits there. All of it comes, and
// it takes a run over its own arm and one long cut from the crown down to end
// it. Then nothing is left above but the Expanse, which was always there.
namespace Cinema
{
namespace
{
namespace Terra = Meadow::Terra;
constexpr double Tau = UE_DOUBLE_PI * 2.;
const V Up(0., 0., 1.);

// Where each view begins.
constexpr double Rise = 2.45, Drive = 6.3, Knee = 9., Run = 11.2, Climb = 13.35, Leap = 15.2, Cut = 17., Break = 20.3, Quiet = 23.05, Beyond = 27.05, Rest = 31.85;
// The top of the spire is round. The side ahead, along +X, is broken off.
constexpr double Radius = 900.;
// The whole storm beside the one in the ordinary fight, and where its wind ends.
constexpr double Giant = 13., Sunk = -1270.;
constexpr double Closes = 13.2;               // From here to the break it is seen from close by.
constexpr double Hold = 16.6, Strike = 17.6;  // Still for a beat above it, and the view that follows the blow.
constexpr double Bite = 17.3, Loose = 18.85, Stab = 19.3; // The blade goes in, comes free, and goes into the stone.
constexpr double Burst = Break + .75;         // The sky is torn open.

double Slide(double A, double B, double X)
{
    return FMath::SmoothStep(0., 1., (X - A) / (B - A));
}

// All of this is told without a pause. The film takes its breath where something
// has to sink in: from one moment to another the story goes on at only this part
// of its speed, while rain, wind and cloud keep theirs.
struct Pause
{
    double From, Until, Speed;
};
const Pause Pauses[] = {{0., .36, .16},          // The blade goes up, and waits for the first line.
                        {1.95, 2.42, .36},       // There is nothing left to fight.
                        {4.6, 5., .4},           // The hand hangs over the spire.
                        {5.8, 6.28, .5},         // The dust of it, before the light.
                        {6.36, 6.66, .4},        // The light gathers in the claw.
                        {9.5, 10.3, .5},         // Spent.
                        {16.55, 17., .45},       // Above all of it.
                        {Bite + .02, Bite + .13, .3}, // The blow stops the body.
                        {Stab + .4, Break - .02, .62}, // The weight of the landing.
                        {Break + .08, Burst - .12, .45}, // Not a sound.
                        {Burst + 1.3, Quiet - .05, .6}, // The sky, open.
                        {26.1, Beyond - .02, .6},
                        {29.9, Rest, .72}};
struct Telling
{
    static constexpr int Rate = 240, Last = 40 * Rate;
    TArray<double> Row;
    Telling()
    {
        Row.Add(0.);
        for (int I = 0; I < Last; ++I)
        {
            double Speed = 1.;
            const double T = (I + .5) / Rate;
            for (const Pause &P : Pauses)
            {
                const double Edge = FMath::Min(.1, .3 * (P.Until - P.From));
                Speed = FMath::Min(Speed, 1. - (1. - P.Speed) * Swell(T, P.From > 0. ? P.From : -1., P.From > 0. ? P.From + Edge : 0., P.Until - Edge, P.Until));
            }
            Row.Add(Row.Last() + 1. / (Rate * Speed));
        }
    }
};
const Telling &Told()
{
    static const Telling One;
    return One;
}
// When a moment of the story is seen on the film, and which one is seen then.
double Seen(double T)
{
    const TArray<double> &Row = Told().Row;
    const double At = FMath::Clamp(T * Telling::Rate, 0., Telling::Last - 1.);
    const int I = int(At);
    return FMath::Lerp(Row[I], Row[I + 1], At - I) + FMath::Min(T, 0.);
}
double Story(double Time)
{
    const TArray<double> &Row = Told().Row;
    const int I = FMath::Clamp(int(Algo::UpperBound(Row, Time)) - 1, 0, Telling::Last - 1);
    return (I + FMath::Clamp((Time - Row[I]) / (Row[I + 1] - Row[I]), 0., 1.)) / Telling::Rate;
}

// A row of poses that flows on through each of them. The ends hold.
template <int N> struct Beat
{
    double At;
    double To[N];
};
template <int N> TStaticArray<double, N> Flow(TConstArrayView<Beat<N>> Row, double T)
{
    TStaticArray<double, N> Out;
    int I = 0;
    while (I + 1 < Row.Num() && Row[I + 1].At <= T)
        ++I;
    const Beat<N> &A = Row[I], &B = Row[FMath::Min(I + 1, Row.Num() - 1)];
    const Beat<N> &Before = Row[FMath::Max(I - 1, 0)], &After = Row[FMath::Min(I + 2, Row.Num() - 1)];
    const double Span = B.At - A.At;
    for (int K = 0; K < N; ++K)
    {
        if (Span <= 0. || T <= A.At)
        {
            Out[K] = A.To[K];
            continue;
        }
        const double Speed = (B.To[K] - A.To[K]) / Span;
        const auto Turn = [](double P, double Q) { return P * Q <= 0. ? 0. : 2. * P * Q / (P + Q); };
        const double Start = I ? Turn((A.To[K] - Before.To[K]) / (A.At - Before.At), Speed) : 0.;
        const double End = I + 2 < Row.Num() ? Turn(Speed, (After.To[K] - B.To[K]) / (After.At - B.At)) : 0.;
        Out[K] = FMath::CubicInterp(A.To[K], Start * Span, B.To[K], End * Span, (T - A.At) / Span);
    }
    return Out;
}

// Lightning. Seen is one when the stroke is in the picture, and then it goes to
// this place. Yaw is where in the clouds it is.
struct Bolt
{
    double At, Power, Yaw;
    bool Seen;
    V Foot;
};
const Bolt Bolts[] = {{.54, .7, 60., false, {}}, {1.62, .6, -50., false, {}}, {3.2, 1., 12., true, {5200., -1500., -400.}}, {4.35, .8, -24., true, {4600., 2100., -400.}}, {5.42, 1., 5., false, {}},
                      {6.72, 1., 0., false, {}}, {8.74, 1.1, 10., false, {}}, {10.1, .6, 200., true, {-5200., 1500., -600.}},
                      {11.62, .9, 270., true, {-330., -330., 0.}}, {12.02, 1., 268., true, {350., 235., 0.}}, {12.52, 1.15, 285., false, {}}, {12.98, .9, 262., true, {470., -360., 0.}},
                      {13.5, 1., 0., false, {}}, {14.5, .8, 24., true, {4300., 1900., -300.}}, {15.62, .9, 0., false, {}}, {16.16, 1., 20., false, {}}, {16.44, 1.2, -20., false, {}}};
double Glare(const Bolt &B, double Time)
{
    const double Age = Time - Seen(B.At);
    if (Age < 0. || Age > 1.2)
        return 0.;
    // Several strokes run down the same way, one after another.
    double Sum = 0.;
    for (const auto &[Late, Much] : {TPair<double, double>{0., .75}, {.075, 1.}, {.21, .5}})
        if (Age >= Late)
            Sum = FMath::Max(Sum, Much * exp(-(Age - Late) * 7.5));
    return B.Power * Sum * FMath::Min(1., Age / .016);
}

// One boot. It stands where it landed until it lifts again. In the air it is
// held beside the body, to the left, ahead and up.
struct Print
{
    double Lift, Land;
    V Place;
    double High = 12.;
    bool Air = false;
    double Toe = 0.;
};

struct Ended final : Film
{
    Meadow::Outfit Armed;
    const Meadow::Physique *Build = nullptr;
    double Taller = 0., Broad = 1.;
    TArray<Print> Prints[2]; // The lead boot and the rear one.

    Mesh Spire{true}, Stones{true}, Towers{false}, Dome{false}, Heavens{false}, Rings{false}, Suns{false}, Shards{false}, Isles{false}, Lights{false};
    UProceduralMeshComponent *Storm = nullptr, *Violet = nullptr, *Wreath = nullptr, *PaleSun = nullptr, *Drift = nullptr, *Rocks = nullptr, *Cloud = nullptr, *Rain = nullptr, *Stroke = nullptr, *Halo = nullptr, *Chips = nullptr, *Blade = nullptr;
    UMaterialInstanceDynamic *StormSkin = nullptr, *StrokeSkin = nullptr, *BladeSkin = nullptr, *GiantSkin = nullptr, *SmallSkin = nullptr;
    UMaterialInstanceDynamic *CloudSkin = nullptr;
    UPoseableMeshComponent *Whole = nullptr, *Part = nullptr;
    V Spark = V::ZeroVector; // A light that runs through the body of the storm, and how bright it is.
    double Sparks = 0.;
    UPointLightComponent *Edge = nullptr, *Core = nullptr, *Hit = nullptr;

    double Reel = 0.; // Seconds of the film, or of the wait for it.
    double Length() const override { return Seen(Rest); }
    const TCHAR *Title() const override { return TEXT("STORM'S END"); }
    double TitleAt() const override { return Seen(Beyond + 1.5); }
    TConstArrayView<Caption> Captions() const override
    {
        static const Caption Lines[] = {{.4, Seen(.3), TEXT("Nothing has ever hurt the Undying Storm.")},
                                        {Seen(Rise) + .8, Seen(5.15), TEXT("Now it knows that something can.")},
                                        {Seen(Quiet) + .9, Seen(26.3), TEXT("For the first time, the sky is quiet.")}};
        return Lines;
    }
    void Cast(const Role &Who) override
    {
        Armed = Who.Now;
        Armed.Weapon = Stormbreaker();
        Build = &Meadow::Build(Who.Now.Body);
        const Measure Size(Who.Now.Body);
        Taller = Size.Taller;
        Broad = Size.Broad;
        Walkway();
    }

    // Where the hero is, on the way over the stone and through the air.
    V Way(double T) const
    {
        static constexpr Beat<3> Fight[] = {{0., {-150., 0., 0.}}, {.32, {-146., 0., 0.}}, {.66, {-84., 0., 0.}}, {1.35, {-88., 0., 0.}}, {1.85, {-132., 0., 0.}}, {3.3, {-132., 0., 0.}}, {4.3, {-150., 0., 0.}}, {5.36, {-152., 0., 0.}}, {5.75, {-198., 0., 0.}}, {6.3, {-200., 0., 0.}}};
        static constexpr Beat<3> Down[] = {{Knee, {-606., 0., 0.}}, {9.13, {-634., 0., 0.}}, {9.3, {-640., 0., 0.}}, {10.6, {-640., 0., 0.}}, {Run, {-618., 0., 0.}}};
        static constexpr Beat<3> Charge[] = {{Run, {-618., 0., 0.}}, {11.5, {-520., 0., 0.}}, {12., {-270., 0., 0.}}, {12.55, {35., 0., 0.}}, {13.1, {345., 40., 0.}}, {13.5, {575., 78., 0.}}, {13.68, {680., 30., 44.}}, {13.9, {830., -120., 160.}}, {14.08, {955., -212., 140.}},
                                             {14.4, {1110., -276., 140.}}, {14.75, {1250., -330., 134.}}, {15.06, {1345., -366., 142.}}, {15.2, {1366., -350., 340.}}, {15.5, {1392., -230., 820.}}, {15.95, {1418., -70., 1370.}}, {16.35, {1436., -8., 1650.}}, {Hold, {1444., 0., 1712.}}, {17., {1458., 0., 1748.}}};
        static constexpr Beat<3> Last[] = {{Break, {740., 0., 0.}}, {25.75, {740., 0., 0.}}, {26.55, {764., 0., 0.}}, {27.35, {792., 0., 0.}}, {28.15, {812., 0., 0.}}};
        const auto At = [T](TConstArrayView<Beat<3>> Row) { const auto P = Flow<3>(Row, T); return V(P[0], P[1], P[2]); };
        return T < Drive ? At(Fight) : T < Knee ? V(-200., 0., 0.) + Slid(T) : T < Run ? At(Down) : T < Cut ? At(Charge) : T < Break ? Falls(T) : At(Last);
    }
    // Down onto the brow, down the face on the blade, and off it onto the stone.
    V Falls(double T) const
    {
        const V Top(1458., 0., 1748.), Met = Rode.Num() ? Rode[0] : V(1440., 0., 1310.), Left = Rode.Num() ? Rode.Last() : V(930., 0., 300.);
        if (T < Bite)
        {
            const double U = (T - Cut) / (Bite - Cut);
            return V(FMath::Lerp(Top.X, Met.X, U), Met.Y * U, FMath::Lerp(Top.Z, Met.Z, FMath::Pow(U, 1.7)));
        }
        if (T < Loose)
        {
            const double At = FMath::Clamp((T - Bite) / (Loose - Bite), 0., 1.) * (Rode.Num() - 1);
            return Rode.Num() < 2 ? FMath::Lerp(Met, Left, (T - Bite) / (Loose - Bite)) : FMath::Lerp(Rode[int(At)], Rode[FMath::Min(int(At) + 1, Rode.Num() - 1)], At - int(At));
        }
        const double U = FMath::Clamp((T - Loose) / (Stab - .02 - Loose), 0., 1.);
        return V(FMath::Lerp(Left.X, Landed, 1. - FMath::Square(1. - U)), Left.Y * (1. - U), Left.Z * (1. - .5 * U - .5 * U * U)) + Slid(T);
    }
    static constexpr double Landed = 846.;
    // Where the blade is in the face of the storm, from the root of its neck:
    // ahead, to its left and up, in the measures of the model. It bites in the
    // brow, comes down the nose, catches in the teeth and leaves by the chin.
    static V Furrow(double T)
    {
        static constexpr Beat<3> Row[] = {{Bite, {32., 0., 47.}}, {17.5, {33.5, 0., 45.}}, {17.62, {38., .5, 39.}}, {17.8, {45.5, .9, 27.}}, {17.95, {48.5, .2, 15.}}, {18.08, {47., -.5, 5.}}, {18.2, {43., -.5, -2.}}, {18.36, {42.5, 0., -4.5}}, {18.5, {43.5, .4, -14.}}, {18.68, {47., .2, -27.}}, {Loose, {50., 0., -40.}}};
        const auto P = Flow<3>(Row, T);
        return V(P[0], P[1], P[2]);
    }
    // The same place on the set, for a head that is turned like this one. What is
    // under the teeth goes with the jaw.
    static V OnFace(const FTransform &Head, double Jaw, V Q)
    {
        const double A = FMath::DegreesToRadians(34. * Jaw - 4.) * FMath::SmoothStep(5., 13., -Q.Z), C = cos(A), S = sin(A);
        Q = V(Q.X * C + (Q.Z - 2.) * S, Q.Y, 2. + (Q.Z - 2.) * C - Q.X * S);
        const double Size = Head.GetScale3D().X;
        return Head.GetLocation() - District + (Head.GetUnitAxis(EAxis::X) * -Q.X + Head.GetUnitAxis(EAxis::Z) * Q.Y + Head.GetUnitAxis(EAxis::Y) * -Q.Z) * Size;
    }
    TArray<V> Bitten, Rode; // Where the blade is held on its way down, and the feet under it.
    static constexpr double Deep = 46.; // How much of the blade is in.
    V Held(const TArray<V> &Row, double T) const
    {
        const double At = FMath::Clamp((T - Bite) / (Loose - Bite), 0., 1.) * (Row.Num() - 1);
        return FMath::Lerp(Row[int(At)], Row[FMath::Min(int(At) + 1, Row.Num() - 1)], At - int(At));
    }
    // The storm throws itself about with the hero on it, so the way down is taken
    // from its own head.
    void Measured()
    {
        constexpr int Steps = 186;
        TArray<V> Places, Feet;
        for (int I = 0; I <= Steps; ++I)
        {
            const double T = FMath::Lerp(Bite, Loose, I / double(Steps));
            const Bestiary::Whirl How = Reels(T);
            Bestiary::Loom(Whole, How);
            Places.Add(OnFace(Whole->GetBoneTransformByName(TEXT("Head"), EBoneSpaces::WorldSpace), How.Jaw, Furrow(T)));
        }
        Bitten = Places;
        for (int I = 0; I <= Steps; ++I)
            Feet.Add(Act(FMath::Lerp(Bite, Loose - .0001, I / double(Steps))).Feet);
        Rode = Feet;
    }
    // The boots are dragged backward over the stone here, without a step.
    static V Slid(double T)
    {
        if (T >= Stab && T < Break)
            return V(-74. * (1. - exp(-(T - Stab) * 6.5)), 0., 0.);
        static constexpr Beat<1> Pushed[] = {{6.7, {0.}}, {6.95, {-52.}}, {7.35, {-104.}}, {7.62, {-150.}}, {8.05, {-176.}}, {8.62, {-262.}}, {8.8, {-330.}}, {9., {-450.}}};
        return V(T < Drive || T >= Knee ? 0. : Flow<1>(Pushed, T)[0], 0., 0.);
    }
    static double Faced(double T)
    {
        static constexpr Beat<1> Turned[] = {{13.2, {0.}}, {13.8, {-17.}}, {14.6, {-5.}}, {15.3, {6.}}, {16.2, {0.}}};
        return T < 13.2 || T >= Cut ? 0. : Flow<1>(Turned, T)[0];
    }

    void Walkway()
    {
        const double Side[] = {Build->LeadAnkle.X, Build->RearAnkle.X};
        // A step to a stance, with this much more width and length.
        const auto Stand = [&](int Foot, double Lift, double Land, double Wide, double Long, double High = 12.) {
            const V Home = Way(Land);
            Prints[Foot].Add({Lift, Land, V(Home.X + (Foot ? -34. - Long : 28. + Long), Home.Y - Side[Foot] * (1. + Wide), 0.), High});
        };
        const auto Hang = [&](int Foot, double Lift, double Land, V Off, double Toe) { Prints[Foot].Add({Lift, Land, Off, 0., true, Toe}); };
        Prints[0].Reset();
        Prints[1].Reset();
        // The last blow of the ordinary fight, a step back, and the stagger when
        // its hand comes down.
        Stand(0, -1., -.5, .4, 0.), Stand(1, -1., -.5, .4, 6.);
        Stand(0, .3, .55, .4, 40., 17.);
        Stand(1, 1.3, 1.62, .5, 14.), Stand(0, 1.62, 1.95, .5, 8.);
        // Two wary steps, wider each time.
        Stand(1, 3.35, 3.75, 1.1, 14.), Stand(0, 3.95, 4.35, 1., 14.);
        Stand(1, 5.38, 5.62, .8, 34., 17.), Stand(0, 5.6, 5.86, .6, 28.);
        // A foot that gives way under the light, and one that is set again.
        Stand(1, 7.42, 7.62, .6, 46., 13.), Stand(0, 8.0, 8.2, .6, 34., 11.);
        // On one knee, and up again.
        Stand(0, 8.9, Knee, .3, 6.), Stand(1, 8.9, Knee, .2, 4.);
        Prints[0].Last().Place.X -= 34., Prints[1].Last().Place.X -= 34.;
        Stand(1, 10.62, 10.9, .2, 10., 14.);
        // The run. Each boot lands ahead of the body and leaves the ground well
        // before the other one lands.
        const double Lands[] = {11.3, 11.62, 11.93, 12.23, 12.52, 12.8, 13.07, 13.33, 13.56, 14.1, 14.36, 14.61, 14.85, 15.06};
        double Free[2] = {Run + .02, Run + .16};
        for (int I = 0; I < UE_ARRAY_COUNT(Lands); ++I)
        {
            const int Foot = I % 2;
            const V Home = Way(Lands[I]);
            const double Ahead = I == 0 ? 20. : 30.;
            Prints[Foot].Add({FMath::Min(Free[Foot], Lands[I] - .1), Lands[I], V(Home.X + Ahead, Home.Y - Side[Foot] * .7, I < 9 ? 0. : Home.Z), I == 0 ? 14. : 30.});
            Free[Foot] = Lands[I] + (I < 2 ? .2 : .16);
        }
        // Off the rear boot with the other knee driven up, a tuck, and both heels
        // far behind. The legs come through before the blade does.
        Hang(0, 14.97, 15.22, V(-2., 26., 78.), 34.), Hang(1, 15.14, 15.4, V(2., -44., 14.), 74.);
        Hang(0, 15.4, 15.8, V(2., -2., 58.), 58.), Hang(1, 15.5, 15.9, V(-2., 58., 74.), 30.);
        Hang(0, 15.95, 16.5, V(4., -62., 50.), 78.), Hang(1, 16., 16.56, V(-5., -34., 74.), 84.);
        Hang(0, 16.6, 16.98, V(5., -70., 58.), 84.), Hang(1, 16.6, 17., V(-6., -42., 82.), 88.);
        // Both boots go into the brow. Then nothing holds but the sword, and the
        // legs swing under it.
        Hang(0, 17., 17.28, V(4., 46., 52.), 24.), Hang(1, 17.04, Bite, V(-5., 70., 36.), 16.);
        Hang(0, 17.31, 17.44, V(4., 60., 70.), 0.), Hang(1, 17.31, 17.46, V(-5., 74., 60.), 0.);
        Hang(0, 17.52, 17.74, V(5., -26., 12.), 60.), Hang(1, 17.5, 17.78, V(-7., -54., 32.), 70.);
        Hang(0, 17.78, 18., V(6., 36., 24.), 30.), Hang(1, 17.83, 18.05, V(-5., -8., 6.), 52.);
        Hang(0, 18.09, 18.27, V(4., 54., 42.), 8.), Hang(1, 18.11, 18.31, V(-6., 30., 20.), 20.);
        Hang(0, 18.36, 18.6, V(5., -36., 18.), 62.), Hang(1, 18.36, 18.62, V(-7., -14., 38.), 66.);
        Hang(0, 18.78, 19., V(4., 38., 60.), 20.), Hang(1, 18.8, 19.02, V(-6., -24., 62.), 60.);
        Prints[0].Add({19.08, Stab - .03, V(Landed + 42., -Side[0] * 1.4, 0.), 0.});
        Prints[1].Add({19.08, Stab, V(Landed - 48., -Side[1] * 1.3, 0.), 0.});
        // At rest, and a step to the edge.
        Stand(0, Break - .02, Break, .3, 14.), Stand(1, Break - .02, Break, .2, 10.);
        Stand(1, 24.6, 25., .1, -14., 9.), Stand(0, 24.95, 25.35, .1, -10., 8.);
        Stand(1, 25.8, 26.17, .1, -40., 10.), Stand(0, 26.3, 26.67, .1, 0., 10.), Stand(1, 26.85, 27.21, .1, -40., 10.), Stand(0, 27.35, 27.71, .1, -2., 10.), Stand(1, 27.85, 28.21, .1, -10., 9.);
    }
    // Where the ankle of this boot is over its ground, beside the body's middle.
    void Boot(int Foot, double T, V &Mark, double &Toe) const
    {
        const TArray<Print> &Row = Prints[Foot];
        int I = 0;
        while (I + 1 < Row.Num() && Row[I + 1].Land <= T)
            ++I;
        const V Body = Way(T);
        const FQuat Turned = FRotator(0., Faced(T) - 90., 0.).Quaternion();
        const double Home = Foot ? -34. : 28., Side = Foot ? Build->RearAnkle.X : Build->LeadAnkle.X;
        const auto Local = [&](const Print &P) { return P.Air ? P.Place + V(Side, 0., 0.) : Turned.UnrotateVector(P.Place + Slid(T) - Body); };
        const auto Peel = [&](const Print &P, double Lift) { return P.Air || P.High < 20. ? 0. : Slide(Lift - .1, Lift, T); };
        const Print &Now = Row[I];
        V At = Local(Now);
        Toe = Now.Air ? Now.Toe : 0.;
        if (I + 1 < Row.Num())
        {
            const Print &Next = Row[I + 1];
            // The heel leaves the ground while the body moves on over the toes.
            const double Off = Peel(Next, Next.Lift);
            At += V(0., 7., 15.) * Off;
            Toe += 40. * Off;
            if (T > Next.Lift)
            {
                const double U = FMath::Clamp((T - Next.Lift) / (Next.Land - Next.Lift), 0., 1.), S = FMath::SmoothStep(0., 1., U);
                At = FMath::Lerp(At, Local(Next), S);
                At.Z += Next.High * sin(UE_DOUBLE_PI * FMath::Pow(U, .75)) * (Next.High > 20. ? 1.15 : 1.);
                Toe = FMath::Lerp(Toe, Next.Air ? Next.Toe : 0., S) + (Next.High > 20. ? 46. * sin(UE_DOUBLE_PI * FMath::Pow(U, .6)) * (1. - U) : 0.);
            }
        }
        Mark = V(At.X - Side, At.Y - Home, At.Z);
    }

    // The arms and the back. Hands with the hilt, the blade, then the lean, the
    // twist, a shift ahead and a dip.
    static Rowan::Key Held(double T)
    {
        using K = Rowan::Key;
        static const K Fight[] = {{0., {-10, 6, 236}, -100, 8, -12, 20, -6, -4, {}}, {.34, {-10, 0, 238}, -116, 10, -19, 24, -10, -6, {}}, {.47, {-6, 50, 214}, -22, -4, 2, 6, 2, -4, {}}, {.57, {4, 88, 146}, 78, -26, 20, -18, 12, -9, {}}, {.68, {16, 74, 104}, 124, -48, 25, -32, 12, -13, {}}, {1.05, {16, 60, 108}, 120, -50, 17, -28, 7, -9, {}},
                                  {1.6, {-20, 44, 128}, 60, -12, 0, 14, -4, -4, {}}, {2.2, {-22, 40, 138}, 40, -8, -6, 17, -6, -3, {}}, {3.2, {-24, 38, 142}, 33, -8, -9, 18, -7, -3, {}},
                                  {5.3, {-22, 40, 138}, 38, -8, -5, 17, -4, -6, {}}, {5.55, {-16, 46, 118}, 58, -12, 18, 4, -12, -20, {}}, {6.1, {-16, 48, 126}, 30, -6, 6, 13, 2, -11, {}}, {6.3, {-14, 50, 128}, 20, -4, 8, 11, 4, -11, {}}};
        static const K Brace[] = {{6.3, {-14, 50, 128}, 20, -4, 8, 11, 4, -11, {}}, {6.62, {-8, 56, 126}, 6, 0, 17, 6, 8, -15, {}}, {6.76, {-4, 34, 132}, -16, 2, -3, 9, -9, -12, {}}, {7.1, {-6, 48, 128}, 0, 0, 25, 6, 8, -24, {}},
                                  {7.42, {-10, 32, 134}, -14, 5, 9, 13, -4, -22, {}}, {7.64, {-10, 24, 132}, -21, 6, 3, 16, -7, -33, {}}, {8.0, {-8, 40, 128}, -7, 2, 24, 8, 6, -34, {}}, {8.3, {-4, 60, 130}, 9, -2, 36, 0, 13, -28, {}}, {8.6, {-5, 56, 130}, 5, 0, 34, 3, 11, -31, {}}, {8.74, {-14, 24, 156}, -42, 12, -18, 12, -14, -12, {}}, {9., {-34, 14, 170}, -74, 18, -34, 24, -30, -8, {}}};
        static const K Low[] = {{Knee, {-8, 48, 124}, 160, 0, 24, 6, 0, 0, {}}, {10.5, {-8, 48, 124}, 160, 0, 18, 6, 0, 0, {}}, {10.95, {-20, 44, 120}, 128, -8, 20, 14, 4, -6, {}}, {Run, {-38, 10, 112}, 206, -14, 25, 26, 6, -10, {}}};
        static const K Charge[] = {{Run, {-38, 10, 112}, 206, -14, 25, 26, 6, -10, {}}, {11.45, {-42, -6, 104}, 234, -20, 34, 33, 4, -9, {}}, {12.2, {-42, -8, 104}, 236, -19, 33, 34, 2, -9, {}}, {12.38, {-40, 0, 100}, 214, -20, 34, 38, 0, -13, {}},
                                   {12.53, {-8, 74, 126}, 92, -14, 13, 2, 8, -8, {}}, {12.66, {12, 66, 172}, 24, -34, -3, -26, 8, -2, {}}, {12.85, {10, 42, 196}, -28, -28, -4, -22, 4, -4, {}}, {13.2, {-16, 28, 182}, -58, -10, 18, 14, 2, -9, {}},
                                   {13.46, {-30, 10, 140}, -20, -14, 24, 24, 2, -12, {}}, {13.75, {-40, -4, 112}, 196, -18, 20, 26, 2, -4, {}}, {14.1, {-42, -8, 106}, 232, -20, 31, 32, 2, -12, {}}, {14.55, {-42, -9, 105}, 238, -20, 29, 34, 2, -9, {}},
                                   {14.96, {-42, -12, 98}, 240, -22, 38, 36, 0, -26, {}}, {15.14, {-34, 40, 118}, 128, -14, 14, 10, 2, 2, {}}, {15.32, {-18, 56, 190}, 40, -8, -6, -8, 4, 4, {}}, {15.65, {-14, 34, 218}, -36, -4, -4, 10, 0, 0, {}},
                                   {16.1, {-14, 8, 232}, -92, -4, -20, 26, -4, 0, {}}, {Hold, {-14, -8, 236}, -124, -4, -33, 33, -8, 0, {}}, {17., {-14, -13, 236}, -136, -4, -39, 36, -10, 0, {}}};
        static const K Fall[] = {{17., {-14, -13, 236}, -136, -4, -39, 36, -10, 0, {}}, {17.08, {-12, 2, 242}, -112, -4, -24, 24, -4, 0, {}}, {17.2, {-8, 60, 222}, 0, 0, 10, -4, 6, 0, {}}, {Bite, {-6, 90, 184}, 64, 0, 30, -16, 10, 0, {}},
                                 {17.48, {-6, 92, 176}, 68, 0, 36, -15, 14, -6, {}}, {17.64, {-6, 66, 214}, 58, 0, 14, -6, 4, 0, {}}, {17.8, {-6, 44, 238}, 50, 0, -6, 5, 0, 0, {}}, {18.06, {-6, 40, 240}, 48, 4, -10, -9, 0, 0, {}}, {18.2, {-6, 60, 224}, 57, 2, 10, -4, 5, 0, {}},
                                 {18.36, {-6, 62, 220}, 58, 0, 10, 2, 5, 0, {}}, {18.54, {-6, 40, 240}, 48, -4, -9, 9, 0, 0, {}}, {Loose, {-6, 48, 236}, 44, 0, -12, 6, 0, 0, {}}, {19., {-8, 24, 240}, -24, 0, -20, 12, -4, 0, {}}, {19.15, {-6, 62, 212}, 34, 0, 8, -4, 4, 0, {}},
                                 {Stab, {-6, 78, 112}, 124, 0, 42, 0, 4, -12, {}}, {19.46, {-6, 70, 98}, 136, 0, 52, 0, 2, -22, {}}, {19.95, {-6, 66, 110}, 141, 0, 40, 0, 0, -6, {}}, {Break, {-6, 66, 112}, 140, 0, 36, 0, 0, -2, {}}};
        static const K Last[] = {{Break, {-8, 52, 122}, 158, 0, 24, 2, 0, 0, {}}, {24.45, {-8, 52, 122}, 158, 0, 16, 3, 0, 0, {}}, {25.15, {-20, 46, 112}, 142, -4, 8, 12, 0, -4, {}}, {25.95, {-34, 34, 106}, 128, -8, 1, 14, -1, -1, {}}, {28.95, {-38, 32, 106}, 126, -8, -1, 13, -1, -1, {}}, {29.4, {-32, 44, 118}, 88, -8, 3, 8, 1, -4, {}}, {30., {-26, 26, 158}, -46, 6, -3, 15, -4, 0, {}}, {30.35, {-27, 24, 154}, -58, 7, -2, 14, -4, -1, {}}};
        return Rowan::Flow(T < Drive ? MakeConstArrayView(Fight) : T < Knee ? MakeConstArrayView(Brace) : T < Run ? MakeConstArrayView(Low) : T < Cut ? MakeConstArrayView(Charge) : T < Break ? MakeConstArrayView(Fall) : MakeConstArrayView(Last), T);
    }
    // The sword stands in the stone here, and holds up whoever holds it.
    double Planted() const { return 103. + 1.5 * Taller; }
    static FQuat Stuck() { return FRotator(-158., 0., 0.).Quaternion(); }

    // In the air the whole body goes with the blow: into the jump, bent back like
    // a bow, and over. It turns about its middle.
    static void Pitch(Actor &Hero, double T)
    {
        static constexpr Beat<2> Over[] = {{14.9, {0., 0.}}, {15.14, {-15., -4.}}, {15.42, {-9., 5.}}, {15.85, {8., 9.}}, {16.3, {19., 6.}}, {Hold, {25., 4.}}, {17., {29., 3.}}, {17.1, {14., 0.}}, {Bite, {-16., -3.}}, {17.46, {-34., -2.}}, {17.72, {15., 9.}}, {17.96, {-11., -12.}}, {18.17, {20., 7.}}, {18.33, {-27., 4.}}, {18.6, {17., -9.}}, {Loose, {-8., 0.}}, {19.04, {-24., 0.}}, {19.2, {-7., 0.}}, {Stab, {0., 0.}}};
        const auto To = Flow<2>(Over, T);
        const V Middle = Up * 96.;
        Hero.Deck = FRotator(To[0], 0., To[1]);
        Hero.Feet += Middle - Hero.Deck.RotateVector(Middle);
    }

    // The whole body at this moment, without the head.
    Actor Act(double T) const
    {
        Actor Hero;
        const double Clock = Seen(T);
        Hero.Feet = Way(T);
        Hero.Heading = Faced(T);
        Hero.Guard = 1.;
        Hero.Stance = Held(T);
        Hero.Gale = T < Break ? 1.5 : .35;
        Boot(0, T, Hero.Lead, Hero.Toes.X);
        Boot(1, T, Hero.Rear, Hero.Toes.Y);
        const double Shake = T > 6.7 && T < 8.7 ? sin(Clock * 61.) * (.6 + .4 * sin(Clock * 17.)) : 0.;
        if (T < Drive)
        {
            Hero.Crouch = 6. + 1.5 * sin(Clock * 2.3);
            Hero.Sway = V(2. * sin(Clock * 1.1) - 9. * Swell(T, 3.4, 4., 4.4, 5.1), 2.5 * sin(Clock * .9), 0.);
            Hero.Breath = .9 * sin(Clock * 3.2);
        }
        else if (T < Knee)
        {
            // The whole weight against it. It wins, a hand's breadth at a time.
            Hero.Sway = V(16. * Slide(6.75, 7.2, T) * (1. - Slide(8.6, 8.8, T)) - 22. * Swell(T, 7.3, 7.6, 7.7, 8.1) + 1.2 * Shake, 6. * Swell(T, 7.3, 7.6, 7.8, 8.2) + .9 * Shake, 0.);
            Hero.Bank = 7. * Swell(T, 7.3, 7.6, 7.8, 8.25);
            Hero.Stance.Hilt += V(.8 * Shake, 0., .9 * sin(Clock * 53.));
            Hero.Stance.Blade += 1.6 * Shake;
            Hero.Shrug = 3. * Slide(6.8, 7.4, T);
            // Thrown.
            Hero.Feet.Z += 34. * Slide(8.76, 8.95, T);
            Hero.Lean = -16. * Slide(8.72, 8.95, T);
        }
        else if (T < Run)
        {
            const double Rises = Ease(T, 10.42, 11.02);
            Hero.Kneel = 1. - Rises;
            Hero.Give = 1. - Ease(T, 10.62, 10.95);
            Hero.Hilt = V(-640. + 47. + 2. * sin(Clock * 2.7), 5., Planted());
            Hero.Steel = Stuck();
            Hero.Breath = 3.4 * sin(Clock * 6.1) * (1. - Rises);
            // It sinks onto the sword, and then the head comes up.
            const double Heavy = Swell(T, Knee - .4, Knee + .25, 9.45, 10.);
            Hero.Lean = 15. * Heavy;
            Hero.Shrug = 2.6 * sin(Clock * 5.3 - .5) * (1. - Rises) - 3. * Heavy;
            Hero.Crouch = 5. * Heavy + 15. * exp(-FMath::Max(0., T - 9.08) * 6.) * Slide(Knee, 9.1, T) + 10. * Swell(T, 10.2, 10.45, 10.5, 10.9);
            Hero.Sway = V(5. * Heavy, 2. * sin(Clock * 1.7), 0.);
        }
        else if (T < Cut)
        {
            // Up and down with each step of the run.
            const double Going = Ease(T, Run, 11.7) * (1. - Ease(T, 13.52, 13.62)) + Swell(T, 14.1, 14.2, 14.95, 15.06);
            const double Pace = FMath::Fmod(T, 100.);
            Hero.Sway.Z = Going * 8. * sin((Pace - 11.3) * Tau / .285 - 1.2);
            Hero.Crouch = 11. * Going + 13. * Swell(T, 13.4, 13.52, 13.54, 13.7) + 16. * Swell(T, 14.03, 14.14, 14.16, 14.34) + 26. * Swell(T, 14.86, 15.02, 15.05, 15.18);
            Hero.Lean = 20. * Going;
            Hero.Twist = Going * 13. * sin((Pace - 11.3) * Tau / .57);
            Hero.Bank = Going * 5. * sin((Pace - 11.3) * Tau / .57 + .8);
            Hero.Breath = sin(Clock * 7.);
            Pitch(Hero, T);
        }
        else if (T < Break)
        {
            // Everything it brought along goes down into the knees, and some of it
            // comes back.
            const double Lands = Slide(Stab - .02, Stab + .2, T);
            Hero.Kneel = .92 * Lands;
            Hero.Crouch = 7. * Lands + 24. * Swell(T, Stab - .01, Stab + .13, Stab + .2, Stab + .75);
            Hero.Shrug = -4. * Swell(T, Stab, Stab + .12, Stab + .3, Break);
            Hero.Breath = -1. * Lands + 1.6 * Swell(T, Stab + .5, Stab + .85, Stab + .9, Break + .2);
            Pitch(Hero, T);
            if (T >= Bite && T < Loose && Bitten.Num())
                // It hangs from the blade.
                Hero.Feet += Held(Bitten, T) - Steel(Hero).TransformPosition(Up * (Armed.Weapon.BladeEnd() - Deep));
        }
        else
        {
            const double Rises = Ease(T, 24.2, 25.15);
            Hero.Kneel = 1. - Rises;
            Hero.Give = 1. - Ease(T, 24.55, 25.1);
            Hero.Hilt = V(740. + 51., 5., Planted());
            Hero.Steel = Stuck();
            // Out of breath, then one deep one, and the shoulders come down.
            const double Tired = 1. - .8 * Ease(T, Quiet, 25.65);
            Hero.Breath = 2.4 * Tired * sin(Clock * 4.4) + 2.4 * Swell(T, 25.25, 25.95, 26.05, 27.05) + (1. - Tired) * .8 * sin(Clock * 1.6);
            Hero.Shrug = 2. * Tired * sin(Clock * 4.4 - .5) + 3. * Swell(T, 25.25, 25.95, 26.05, 26.85) - 2.5 * Ease(T, 26.15, 27.05);
            Hero.Lean = 7. * Tired;
            Hero.Crouch = 5. * (1. - Rises) + 8. * Swell(T, 24.05, 24.35, 24.45, 25.05);
            Hero.Sway = V(3. * sin(Clock * .7), 3. * sin(Clock * .53 + 1.) * Rises + 7. * Swell(T, 28.85, 30.05, 31.85, 32.85), 0.);
            Hero.Twist = 7. * Swell(T, 28.45, 29.65, 30.25, 31.85);
            Hero.Guard = 1. - .92 * Ease(T, 25.55, 26.85) + .92 * Ease(T, 28.85, 29.55);
        }
        return Hero;
    }
    // The same way to the hilt that the pose takes. Out is up the blade.
    FTransform Steel(const Actor &Hero) const
    {
        const Rowan::Key &K = Hero.Stance;
        const V Base(-Hero.Sway.Y, K.Shift + Hero.Sway.X, K.Sink - Hero.Crouch - 50. * Hero.Kneel + Hero.Sway.Z);
        const V Hand = Hero.Feet + Hero.Facing().RotateVector(Base + Build->Hand(K.Hilt, true));
        const FQuat Turn = Hero.Facing() * FRotator(0., K.Yaw, K.Blade).Quaternion();
        return FTransform(FQuat::Slerp(Turn, Hero.Steel, Hero.Give), FMath::Lerp(Hand, Hero.Hilt, Hero.Give));
    }

    // What the storm does. Its chest and head, both hands beside the chest (to
    // its left, ahead and up), its wrists and claws, and where it stands.
    enum { EBow, ETurn, EBank, ENod, ELook, EHeave, EWide, ERight, ELeft = ERight + 3, EWrists = ELeft + 3, EClaws = EWrists + 2, EFoot = EClaws + 2, Controls = EFoot + 2 };
    static Bestiary::Whirl Stance(double T)
    {
        // Bow Turn Bank  Nod Look Heave Wide   right hand       left hand       wrists   claws     foot
        static constexpr Beat<Controls> Moves[] = {
            {Rise, {30, 0, 0, 20, 0, 0, 0, -40, 40, 100, 40, 40, 100, 0, 0, .6, .6, 3000, -4100}},
            {3.9, {22, -6, 0, 10, 0, 0, .3, -52, 40, 120, 52, 40, 120, 20, 20, .3, .3, 2800, -2500}},
            {4.7, {4, 8, 4, -12, 0, 4, .8, -86, 34, 178, 90, 44, 200, 40, 40, -.6, -.6, 2620, -1500}},
            {5.36, {20, 0, 0, 2, 0, 0, .5, -20, 112, 92, 22, 112, 92, 0, 0, .1, .1, 2380, -1300}},
            {5.75, {17, 0, 0, -20, 0, 6, 1., -20, 112, 92, 22, 112, 92, 0, 0, .35, .35, 2360, -1270}},
            {Drive, {10, -14, -4, 6, 0, 4, .7, -30, 60, 160, 40, 105, 92, 20, 0, -.5, .35, 2340, -1270}},
            {6.7, {18, 12, 0, 8, 0, 0, .6, -14, 104, 150, 60, 70, 130, 30, 10, -.9, .5, 2300, -1270}},
            {8.4, {24, 14, 2, 6, 0, 0, .8, -10, 108, 146, 74, 60, 140, 30, 10, -1., .8, 2260, -1270}},
            {8.75, {30, 20, 2, 4, 0, 0, 1., -4, 116, 138, 84, 40, 160, 30, 20, -1., .8, 2260, -1270}},
            {Knee, {14, 0, 0, 14, 0, 0, .5, -44, 66, 140, 70, 60, 130, 10, 10, .2, .3, 2300, -1270}},
            {10.5, {6, -8, 0, 10, 4, 3, .7, -60, 52, 170, 84, 52, 160, 30, 30, -.4, -.4, 2300, -1270}},
            {12.6, {2, 22, 6, 14, -10, 6, 1., -74, 60, 140, 74, 10, 226, 10, 20, .2, .9, 2320, -1270}},
            {13.2, {-4, 28, 8, 16, -12, 8, 1., -70, 60, 130, 66, -4, 240, 10, 10, .2, .6, 2320, -1270}},
            {13.46, {30, -14, -4, 0, 0, 0, .7, -74, 34, 126, 18, 99, 95, 10, -4, .3, .05, 2300, -1270}},
            {13.8, {25, -10, -3, 10, -4, 0, .5, -78, 30, 132, 18, 99, 94, 10, -4, .2, -.1, 2300, -1270}},
            {14.95, {22, -8, -2, 16, -8, 0, .6, -70, 60, 170, 18, 99, 94, 10, -4, -.5, .3, 2300, -1270}},
            {15.2, {12, 6, 4, 6, -6, 3, .8, -74, 58, 168, 42, 84, 132, 10, 20, -.6, .0, 2290, -1270}},
            {15.55, {-6, 20, 8, -24, -6, 8, 1., -78, 50, 160, 104, 16, 206, 10, 60, -.6, -.8, 2260, -1270}},
            {16.3, {-2, 4, 0, -34, 0, 18, 1., -78, 46, 190, 74, 38, 200, 30, 40, -1., -1., 2160, -1270}},
            {17., {0, 0, 0, -30, 0, 22, 1., -60, 50, 214, 60, 50, 214, 40, 40, -.6, -.6, 2040, -1270}},
            // The blow drives the head down. Then it throws itself from side to side
            // to be rid of what hangs in its face, and is pulled down by it.
            {Bite - .02, {0, 0, 0, -30, 0, 22, 1., -62, 50, 212, 62, 50, 212, 40, 40, -.6, -.6, 2040, -1270}},
            {17.38, {9, 0, 0, -15, 0, 12, .4, -84, 62, 186, 84, 62, 186, 10, 10, .7, .7, 2062, -1270}},
            {17.6, {3, 2, 1, -21, 2, 10, .9, -106, 16, 214, 106, 16, 214, 50, 50, -1., -1., 2056, -1270}},
            {17.86, {-3, 6, 5, -29, 8, 7, 1.1, -112, 6, 196, 100, 30, 190, 40, 40, -1., -1., 2050, -1270}},
            {18.12, {5, -7, -6, -15, -9, 3, .7, -96, 34, 190, 112, 6, 200, 40, 40, -.6, -.9, 2046, -1270}},
            {18.36, {-1, 5, 4, -21, 6, 1, 1., -110, 10, 200, 98, 30, 186, 50, 40, -1., -.7, 2046, -1270}},
            {18.62, {4, -4, -2, -18, -4, -3, .8, -98, 26, 186, 108, 12, 194, 40, 50, -.8, -1., 2042, -1270}},
            {Loose, {0, 0, 0, -23, 0, -5, .9, -104, 14, 190, 104, 14, 190, 40, 40, -1., -1., 2042, -1270}},
            {19.12, {-15, 5, 3, -40, 4, 7, 1.3, -114, -14, 206, 114, -14, 206, 60, 60, -1., -1., 2150, -1270}},
            {19.65, {-7, -2, -1, -17, -2, -3, .8, -96, 22, 168, 96, 22, 168, 20, 20, -.5, -.5, 2110, -1270}},
            {20.1, {4, 0, 0, 2, -3, -4, .7, -84, 40, 140, 84, 40, 140, 10, 10, .1, .1, 2120, -1270}},
            {Break, {5, 0, 0, 4, -2, -4, .7, -82, 44, 136, 82, 44, 136, 10, 10, .2, .2, 2130, -1270}},
            {Burst - .1, {-6, 0, 0, -10, 0, 4, 1.1, -104, 18, 176, 104, 18, 176, 40, 40, -1., -1., 2130, -1270}},
            {Burst + .8, {-12, 0, 0, -36, 0, 10, 1.3, -108, 0, 196, 108, 0, 196, 60, 60, -1., -1., 2140, -1270}}};
        static_assert(sizeof(Moves[0].To) == Controls * sizeof(double));
        const auto P = Flow<Controls>(Moves, T);
        Bestiary::Whirl How;
        How.Size = Giant;
        How.Heading = 180.;
        How.Bow = P[EBow], How.Turn = P[ETurn], How.Bank = P[EBank], How.Nod = P[ENod], How.Look = P[ELook], How.Heave = P[EHeave], How.Wide = P[EWide];
        // From where the hands rest.
        How.Hands[0] = V(P[ERight] + 68., P[ERight + 1] - 62., P[ERight + 2] - 108.);
        How.Hands[1] = V(P[ELeft] - 68., P[ELeft + 1] - 62., P[ELeft + 2] - 108.);
        for (int I : {0, 1})
            How.Wrists[I] = P[EWrists + I], How.Claws[I] = P[EClaws + I];
        How.Foot = V(P[EFoot], 0., P[EFoot + 1]);
        // Something this large is never in a hurry.
        How.Clock = Seen(T) * .62;
        How.Spin = .9;
        static constexpr Beat<1> Jaws[] = {{Rise, {.15}}, {3.9, {.3}}, {4.6, {.95}}, {5.3, {.2}}, {5.8, {.1}}, {6.5, {.5}}, {6.75, {1.}}, {8.7, {1.05}}, {Knee, {.35}}, {11., {.15}}, {12.55, {.5}}, {13.44, {.9}}, {14., {.3}}, {15.1, {.35}}, {15.6, {1.05}}, {17.2, {.8}}, {17.36, {0.}}, {17.5, {.15}}, {17.7, {1.1}}, {18.1, {.75}}, {18.24, {.45}}, {18.4, {.6}}, {18.6, {1.}}, {Loose, {.7}}, {19.1, {1.2}}, {19.7, {.5}}, {Break, {.35}}, {Burst - .1, {1.}}, {Burst + .8, {1.25}}};
        How.Jaw = Flow<1>(Jaws, T)[0];
        return How;
    }
    // The same on the set, with what shakes it.
    static Bestiary::Whirl Reels(double T)
    {
        Bestiary::Whirl How = Stance(T);
        const double Shivers = T >= Bite && T < Burst ? 14. * Slide(Break, Burst, T) + 5. : 0.;
        How.Foot += District + V(80. * Swell(T, Bite - .01, Bite + .05, Bite + .08, 18.), Shivers * sin(T * 71.), Shivers * sin(T * 83.));
        return How;
    }

    void Draft() override;
    void Raise(Set &Stage) override;
    void Play(double Time, Shot &Out) override;
    void Weather(double T, const Shot &Out, double Gain, double Power, int Which, bool Away);
};

// Puffs of cloud, drawn from the farthest to the nearest.
struct Billows
{
    struct Puff
    {
        V P;
        double R;
        FLinearColor Dye;
        float Body, Key;
        double Turn, Far;
        V Pull;
    };
    TArray<Puff> All;
    V Eye, Lamp = V::ZeroVector;
    double Lit = 0., Reach = 330.;
    // Pull draws it out along the wind.
    void Add(V P, double R, FLinearColor Dye, double Body, double Key, double Turn = 0., V Pull = V::ZeroVector)
    {
        if (Lit > 0.)
            Dye += FLinearColor(.34f, .52f, 1.1f) * float(Lit * exp(-(P - Lamp).SizeSquared() / FMath::Square(Reach + .6 * R)));
        const double Far = (P - Eye).Size();
        // Never the lens inside a card.
        Body *= FMath::SmoothStep(.5 * R, 1.6 * R, Far);
        if (Body > .012)
            All.Add({P, R, Dye, float(Body), float(Key), Turn, Far, Pull});
    }
    void Fill(Mesh &M)
    {
        All.Sort([](const Puff &A, const Puff &B) { return A.Far > B.Far; });
        for (const Puff &One : All)
        {
            const V Sight = (One.P - Eye).GetSafeNormal(), Wide = (Up ^ Sight).GetSafeNormal(), Tall = Sight ^ Wide;
            const V Drawn = One.Pull - Sight * (One.Pull | Sight);
            if (Drawn.SizeSquared() > .01)
            {
                M.Puff(One.P, Drawn.GetSafeNormal() * One.R * (1. + Drawn.Size()), (Drawn ^ Sight).GetSafeNormal() * One.R, One.Dye, One.Body, One.Key);
                continue;
            }
            const double C = cos(One.Turn), S = sin(One.Turn);
            M.Puff(One.P, (Wide * C + Tall * S) * One.R, (Tall * C - Wide * S) * One.R, One.Dye, One.Body, One.Key);
        }
    }
};

void Ended::Draft()
{
    using namespace Meadow::Country;
    const Finish Stone(0x6b6472), Dark(0x3b3650), Trim(0xb98448, .55, .4);
    FRandomStream Pick(1010);
    // The top of the spire, laid with the slabs of the walkway below it. The
    // storm has bitten off the side ahead.
    const auto Rim = [](double A) { return Radius - 26. - (FMath::Abs(A) < .72 ? 30. * (1. + sin(A * 17.)) + 22. * sin(A * 41. + 1.) + 18. : 0.); };
    for (int I = -16; I <= 16; ++I)
        for (int J = -11; J <= 11; ++J)
        {
            const V P(I * 58. + (J % 2 ? 29. : 0.), J * 91., 0.);
            const double A = atan2(P.Y, P.X), Far = P.Size2D();
            if (Far > Rim(A) - 18.)
                continue;
            const double Worn = Pick.FRandRange(.82f, 1.05f) * (1. - .22 * Slide(500., 900., Far));
            Terra::Paver(Spire, P + Up * (FMath::Abs(A) < .8 && Far > 690. ? Pick.FRandRange(-7.f, 1.f) : 0.), 28.6, 45., Terra::Blend(Stone, Dark, .35 * Slide(300., 900., Far)).Shade(Worn));
        }
    Spire.Stem(Up * -46., Up * -12., Radius - 34., Radius - 40., Dark.Shade(.7), 60);
    // Down the outside of the tower.
    for (int K = 0; K < 7; ++K)
    {
        const double Z = -40. - 190. * K, R = Radius - 40. - 26. * K;
        Spire.Stem(V(0., 0., Z - 190.), V(0., 0., Z), R - 26., R, Dark.Shade(.86 + .1 * (K % 2)), 56);
        Spire.Stem(V(0., 0., Z - 34.), V(0., 0., Z - 12.), R + 13., R + 16., K % 2 ? Trim : Stone.Shade(.8), 56);
        for (int I = 0; I < 26; ++I)
        {
            const double A = Tau * (I + .5 * (K % 2)) / 26.;
            const V Out(cos(A), sin(A), 0.);
            Spire.Block(Out * (R - 8.) - Up * (100. - Z), {15., 26., 46.}, Stone.Shade(Pick.FRandRange(.5f, .7f)), FRotator(0., FMath::RadiansToDegrees(A), 0.));
        }
    }
    // What is left of the parapet, with the gold strip of the walkway.
    for (int I = 0; I < 78; ++I)
    {
        const double A = Tau * I / 78. - UE_DOUBLE_PI, Torn = FMath::Abs(A);
        if (Torn < .74)
            continue;
        const V Out(cos(A), sin(A), 0.), P = Out * (Radius - 22.);
        const FRotator Turn(0., FMath::RadiansToDegrees(A), 0.);
        const double Left = Torn < .95 ? Pick.FRandRange(.25f, .8f) : 1.;
        Spire.Block(P + Up * (15. * Left), {21., 34., 27. * Left}, Dark.Shade(1.2), Turn);
        if (Left < 1.)
        {
            Terra::Outcrop(Spire, P + Up * (32. * Left), V(17., 26., 15.), Stone.Shade(.7));
            continue;
        }
        Spire.Block(P + Up * 44., {25., 34.5, 4.}, Stone, Turn);
        if (I % 3 == 0)
        {
            Spire.Block(P + Up * 60., {23., 25., 16.}, Dark.Shade(1.25), Turn);
            Spire.Block(P + Up * 77., {24., 26., 1.9}, Trim, Turn);
            Spire.Block(P + Up * 83., {25., 27., 5.}, Stone.Shade(.92), Turn);
        }
    }
    for (int I = 0; I < 54; ++I)
    {
        const double A = Pick.FRandRange(-.8f, .8f), R = Rim(A) + Pick.FRandRange(-52.f, 22.f), W = Pick.FRandRange(9.f, 34.f);
        Terra::Outcrop(Spire, V(cos(A) * R, sin(A) * R, -W * .9 - 4.), V(W, W * 1.4, W * Pick.FRandRange(.6f, 1.1f)), Stone.Shade(Pick.FRandRange(.55f, .85f)));
    }
    {
        // The conductors that the citadel is built around, and its banners.
        Scene Kit{Spire, Spire, Lights, Lights, 10, 4, FRandomStream(410)};
        for (double A : {1.34, -1.12, 2.35, -2.35})
        {
            const V Foot(cos(A) * (Radius - 96.), sin(A) * (Radius - 96.), -3.);
            Kit.Conductor(Foot);
            Kit.Standard(V(cos(A + .24) * (Radius - 70.), sin(A + .24) * (Radius - 70.), -3.), 214., 0x2f426e, true);
        }
    }
    {
        // The towers of the citadel, all lower than this one. They stand ahead
        // here and are put on three sides.
        Mesh None(false);
        Scene Kit{Towers, Towers, None, None, 10, 4, FRandomStream(98)};
        for (int I = 0; I < 9; ++I)
        {
            const double Far = 1750. + 330. * I + Kit.Pick(-120., 120.), A = (I % 2 ? 1. : -1.) * (.14 + .072 * I) + Kit.Pick(-.05, .05), Wide = Kit.Pick(78., 126.);
            const V P(cos(A) * Far, sin(A) * Far, -900. + 34. * I);
            Towers.Stem(P - Up * 700., P + Up, Wide * 1.66, Wide * 1.19, 0x302e50, 14);
            Kit.Watchtower(P, Kit.Pick(430., 700.), Wide);
        }
    }

    constexpr int Round = 72, High = 40;
    Dome.Patch(Round + 1, High + 1, [&](int I, int J) -> Mesh::PatchSample {
        const double A = -Tau * I / Round, E = UE_DOUBLE_PI * (J / double(High) - .5);
        const V Out(cos(E) * cos(A), cos(E) * sin(A), sin(E));
        return {Out * SkyRadius, -Out, Finish(0xffffff)};
    });
    // The Expanse, in the colors that its first part has in the game. Most of
    // the points lie where the last picture looks.
    using Highland::Broken;
    using Highland::Tone;
    constexpr int Wide = 720, Tall = 260;
    const V Heart = V(1., .24, .13).GetSafeNormal();
    TArray<Tone> Tones;
    TArray<V> Ways;
    Tones.SetNumUninitialized(Wide * Tall);
    Ways.SetNumUninitialized(Wide * Tall);
    ParallelFor(Tall, [&](int J) {
        const double E = FMath::DegreesToRadians(-90. + 180. * (J < 60 ? .5 * J / 60. * .92 : .46 + .54 * FMath::Pow((J - 60) / (Tall - 61.), 1.5)));
        for (int I = 0; I < Wide; ++I)
        {
            const double S = 2. * I / (Wide - 1.) - 1., A = UE_DOUBLE_PI * (.35 * S + .65 * S * S * S);
            const V N(cos(A) * cos(E), sin(A) * cos(E), sin(E));
            const float High = float(FMath::Max(N.Z, 0.)), Low = float(exp(-High * 4.4)), Near = float(FMath::Max(0., N | Heart));
            const float U = float(A * 2.1), W = float(N.Z * 5.2);
            const float Warp = Broken(U * 1.3f + 3.f, W * 1.1f, 31, 4), Gas = Broken(U * 1.6f + 1.9f * Warp, W * 2.1f - 1.4f * Warp, 71, 6), Fine = Broken(U * 5.f + Warp * 3.f, W * 6.f, 91, 5);
            Tone Sky = Highland::Mix(Daylight(0x120a30, .62f), Highland::Mix(Daylight(0x33306b, .8f), Daylight(0x4a1f63, .9f), Near), FMath::Clamp(Low * 1.5f, 0.f, 1.f));
            Sky = Highland::Mix(Sky, Daylight(0xa5426f, .9f), Low * Low * (.12f + .88f * Near * Near));
            const float Lit = Highland::Smooth(.44f, .74f, Gas) * (.35f + .65f * Fine);
            Sky = Sky + Highland::Mix(Daylight(0x4d5296, .5f), Daylight(0x74409a, .55f), Near) * (Lit * (.35f + .8f * Low)) + Daylight(0xd9607f, .75f) * (Lit * Lit * Near * Near * 1.2f);
            Sky = Sky * (1.f - .45f * Highland::Smooth(.52f, .3f, Gas) * (1.f - .6f * Low));
            Sky = Sky + Daylight(0xffb07a, 1.f) * (.55f * FMath::Pow(Near, 26.f) + .16f * FMath::Pow(Near, 5.f));
            Sky = Sky * float(.74 - .34 * FMath::SmoothStep(.1, .7, N.Z));
            if (N.Z < 0.)
                Sky = Highland::Mix(Sky, Daylight(0x0d0718, .5f), float(FMath::SmoothStep(0., .55, -N.Z)));
            Ways[J * Wide + I] = N;
            Tones[J * Wide + I] = Sky;
        }
    });
    Heavens.Patch(Wide, Tall, [&](int I, int J) -> Mesh::PatchSample {
        const V &N = Ways[J * Wide + (Wide - 1 - I)];
        return {N * 42000., -N, Shining(Tones[J * Wide + (Wide - 1 - I)], .3f)};
    });
    // The pale sun of the Expanse in its rings of light, and the stars.
    {
        const V Sun = Heart * 30000., Across = (Up ^ Heart).GetSafeNormal(), Over = Heart ^ Across;
        for (int I = 0; I < 30; ++I)
        {
            const double Start = I * .79, Curl = Pick.FRandRange(2.4f, 5.4f), Size = Pick.FRandRange(26.f, 96.f);
            const Finish Ink = I % 3 ? Finish(0xb85d93, 1., 0., Pick.FRandRange(.5f, .9f)) : Finish(0xffad90, 1., 0., Pick.FRandRange(.7f, 1.2f));
            const auto Wind = [&](double T) {
                const double A = Start + Curl * T, R = 1500. + T * T * 19000.;
                return Sun + Across * (R * cos(A)) + Over * (R * (.34 * sin(A) + .13 * cos(A)));
            };
            constexpr int Steps = 88;
            for (int K = 0; K < Steps; ++K)
            {
                const double A = K / double(Steps), B = (K + 1.) / Steps;
                const V P = Wind(A), Q = Wind(B), Side = ((Q - P) ^ Heart).GetSafeNormal();
                const auto Thin = [&](double T) { return Size * (.25 + 2.4 * T) * (1. - T * T) * Slide(0., .08, T); };
                Rings.Ribbon(P, Q, Side * Thin(A), Side * Thin(B), 0., 0., Ink);
            }
        }
        for (int I = 0; I < 1700; ++I)
        {
            const double A = Pick.FRandRange(-UE_DOUBLE_PI, UE_DOUBLE_PI), E = asin(Pick.FRandRange(.02f, 1.f));
            const V N(cos(A) * cos(E), sin(A) * cos(E), sin(E)), S = (Up ^ N).GetSafeNormal(), O = N ^ S;
            const double R = Pick.FRandRange(18.f, 44.f) * (I % 37 ? 1. : 2.4);
            Suns.Glow(N * 36000., S * R, O * R, Finish(I % 9 ? 0xd6e0ff : 0xffcf9a, 1., 0., Pick.FRandRange(.7f, 3.4f)));
        }
        Suns.Glow(Sun, Across * 5200., Over * 5200., Finish(0xff9d72, 1., 0., .8));
        Suns.Glow(Sun, Across * 1500., Over * 1500., Finish(0xffd9ac, 1., 0., 3.));
        Suns.Oval(Sun - Heart * 200., V(620.), Finish(0xffe9c8, 1., 0., 6.), 28);
    }
    {
        // Broken ground and red crystal, adrift past the last of the stone.
        const Finish Night(0x30273f), Slate(0x563f63), Ether(0xea6182, .87, .02, 1.08);
        Mesh None(false);
        Scene Kit{Isles, Isles, Shards, None, 11, 1, FRandomStream(1147)};
        for (int I = 0; I < 11; ++I)
        {
            const double Far = 3400. + 1100. * I, A = (I % 2 ? 1. : -1.) * (.16 + .042 * I) + Kit.Pick(-.04, .04), W = Kit.Pick(260., 520.) * (1. + .07 * I);
            const V P(cos(A) * Far, sin(A) * Far, Kit.Pick(-900., 420.) - 60. * I);
            Kit.Bluff(P, W, W * Kit.Pick(.5, 1.1), W * .2, Night, Slate, false);
            // Each one hangs over its own torn roots.
            for (int K = 0; K < 5; ++K)
            {
                const V Root = P + V(W * Kit.Pick(-.2, .8), W * Kit.Pick(-.8, .8), W * .1);
                Isles.HornCurve(Root, Root + V(20., Kit.Pick(-.2, .2) * W, -.6 * W), Root + V(40., Kit.Pick(-.5, .5) * W, -W * Kit.Pick(1., 2.1)), W * Kit.Pick(.3, .52), Night.Shade(Kit.Pick(.7, 1.)));
            }
            for (int K = 0; K < 4; ++K)
            {
                const V Q = P + V(W * Kit.Pick(-.3, .3), W * Kit.Pick(-.7, .7), W * .4);
                Kit.Crystal(Isles, Q, Q + V(-.2 * W, W * Kit.Pick(-.4, .4), W * Kit.Pick(.5, 1.1)), W * Kit.Pick(.08, .16), Slate, Ether, true);
            }
        }
        for (int I = 0; I < 120; ++I)
        {
            const double Far = FMath::Lerp(1500., 9000., FMath::Square(Kit.Pick(0., 1.))), A = Kit.Pick(-.85, .85), W = Kit.Pick(9., 46.) * (.5 + Far / 4200.);
            const V P(cos(A) * Far, sin(A) * Far, Kit.Pick(-.16, .36) * Far), Way = V(Kit.Pick(-1., 1.), Kit.Pick(-1., 1.), Kit.Pick(-1., 1.)).GetSafeNormal();
            Kit.Crystal(Shards, P - Way * W, P + Way * (W * 1.5), W * .42, Slate, Ether, true);
        }
    }
    StormsEndCues Cue;
    for (const Bolt &B : Bolts)
        Cue.Bolts.Add(Seen(B.At));
    for (const auto &Row : Prints)
        for (const Print &P : Row)
            if (!P.Air && P.Land > 0. && P.Land != Knee && P.Land != Break)
                Cue.Steps.Add(Seen(P.Land));
    Cue.Blow = Seen(.5), Cue.Rise = Seen(Rise), Cue.Slam = Seen(5.36), Cue.Beam = Seen(6.72), Cue.Thrown = Seen(8.74), Cue.Knee = Seen(Knee), Cue.Run = Seen(Run), Cue.Parry = Seen(12.53), Cue.Fist = Seen(13.46), Cue.Heave = Seen(15.1);
    Cue.Leap = Seen(Leap), Cue.Hold = Seen(Hold + .06), Cue.Cut = Seen(Bite), Cue.Catch = Seen(18.2), Cue.Loose = Seen(Loose), Cue.Stab = Seen(Stab), Cue.Break = Seen(Burst), Cue.Quiet = Seen(Quiet), Cue.Beyond = Seen(Beyond);
    StormsEndScore(Sound, Seen(Rest) + 4.2, Cue);
}

void Ended::Raise(Set &Stage)
{
    using EPaint = Set::EPaint;
    const FTransform Here = FTransform::Identity;
    Mesh None(false);
    Stage.Put(Spire, EPaint::Solid, true, Here);
    for (double Yaw : {-90., 90., 180.})
        Stage.Put(Towers, EPaint::Solid, false, FTransform(FRotator(0., Yaw, 0.)));
    Storm = Stage.Put(Dome, EPaint::Heaven, false, Here);
    Violet = Stage.Put(Heavens, EPaint::Solid, false, Here);
    Wreath = Stage.Put(Rings, EPaint::Trail, false, Here);
    Rocks = Stage.Put(Isles, EPaint::Solid, false, Here);
    PaleSun = Stage.Put(Suns, EPaint::Glow, false, Here);
    Drift = Stage.Put(Shards, EPaint::Solid, false, Here);
    Cloud = Stage.Put(None, EPaint::Smoke, false, Here);
    Rain = Stage.Put(None, EPaint::Glow, false, Here);
    Halo = Stage.Put(None, EPaint::Glow, false, Here);
    Stroke = Stage.Put(None, EPaint::Trail, false, Here);
    Blade = Stage.Put(None, EPaint::Trail, false, Here);
    Chips = Stage.Put(None, EPaint::Solid, true, Here);
    StormSkin = Stage.Skin(Storm);
    StrokeSkin = Stage.Skin(Stroke);
    BladeSkin = Stage.Skin(Blade);
    for (auto *Skin : {StrokeSkin, BladeSkin, Stage.Skin(Wreath)})
        Skin->SetScalarParameterValue(TEXT("Reach"), 1000.f);
    CloudSkin = UMaterialInstanceDynamic::Create(Cloud->GetMaterial(0), Cloud);
    for (auto *Piece : {Cloud, Rain, Halo, Stroke, Blade, Wreath, PaleSun, Violet})
        Piece->SetVisibleInRayTracing(false);
    const TCHAR *Skin = TEXT("/Game/M_Squall.M_Squall"), *Shape = TEXT("/Game/Figures/UndyingStorm.UndyingStorm");
    Whole = Stage.Beast(Shape, Skin);
    Part = Stage.Beast(Shape, Skin);
    GiantSkin = ::Cast<UMaterialInstanceDynamic>(Whole->GetMaterial(0));
    SmallSkin = ::Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0));
    Edge = Stage.Lamp(V::ZeroVector, 900., FLinearColor(.45f, .75f, 1.f), false);
    Core = Stage.Lamp(V::ZeroVector, 5200., FLinearColor(.62f, .7f, 1.f), false);
    Core->SetSourceRadius(120.f);
    Hit = Stage.Lamp(V::ZeroVector, 2600., FLinearColor(.6f, .8f, 1.f), true);
}

void Ended::Play(double Time, Shot &Out)
{
    const bool Away = Time < 0.;
    const double T = Away ? 0. : Story(Time), Clock = FMath::Abs(Time);
    if (!Bitten.Num())
        Measured();
    const bool Clear = !Away && T >= Burst + .12;
    Actor &Hero = Out.Hero;
    Lens &Cam = Out.Camera;
    Mood &Light = Out.Light;
    Hero = Act(T);
    Hero.Gear = &Armed;
    Hero.Aloft = !Away && (Hero.Feet.Z > 3. || (T > 13.7 && T < Stab));
    if (Away)
    {
        // Waiting on the spire with the guard up.
        Hero.Stance = {0., {-22 + 1.2 * sin(Clock * .7), 40, 138 + 1.4 * sin(Clock * 1.8)}, 40 + 2. * sin(Clock * .9), -8, -4 + 1.5 * sin(Clock * 1.8), 17, -4, -4, {}};
        Hero.Sway = V(4. * sin(Clock * .62), 3. * sin(Clock * .47), 0.);
        Hero.Lead = V(0., 12., 0.);
        Hero.Rear = V(-3., -10., 0.);
        Hero.Toes = FVector2D::ZeroVector;
    }

    double Power = 0., Yaw = 20.;
    int Which = INDEX_NONE;
    if (!Clear)
        for (int I = 0; I < UE_ARRAY_COUNT(Bolts); ++I)
        {
            const double P = Away ? .7 * Glare(Bolts[I], FMath::Fmod(Clock, 25.)) : Glare(Bolts[I], Clock);
            if (P > Power)
                Power = P, Yaw = Bolts[I].Yaw, Which = I;
        }
    // The beam and the cut burn on by themselves.
    const double Beam = Away ? 0. : Swell(T, 6.7, 6.76, 8.66, 8.78);
    const double Wound = Away || T < Cut ? 0. : Slide(Bite, Bite + .2, T) * (1. - Slide(Burst + 1.3, Burst + 2.2, T));
    const double Flash = Away ? 0. : Swell(T, Burst - .1, Burst, Burst + .06, Burst + .75);
    const FTransform Sword = Steel(Hero);
    const V Tip = Sword.TransformPosition(Up * Armed.Weapon.BladeEnd()), Mid = Sword.TransformPosition(Up * 92.);

    // The light of the storm comes from behind it. That of the Expanse is low
    // and warm, from the pale sun.
    const V Bolted = FRotator(0., Yaw, 0.).RotateVector(V(1., 0., .5)).GetSafeNormal();
    const double Climbs = !Away && T >= Climb && T < Break ? 1. : 0.;
    const V Toward = Clear ? V(1., .24, .2).GetSafeNormal() : Climbs > .5 ? V(.45, -.62, .5).GetSafeNormal() : Power > .06 ? V(Bolted.X, Bolted.Y, .62).GetSafeNormal() : V(.55, .62, .6).GetSafeNormal();
    const FLinearColor Shine = Clear ? FLinearColor(1.f, .66f, .46f) : FMath::Lerp(FLinearColor(.62f, .56f, .92f), FLinearColor(.72f, .83f, 1.f), float(FMath::Min(1., Power * 4.)));
    const FRotator Sunward = (-Toward).Rotation();
    Light.SunYaw = Sunward.Yaw;
    Light.SunPitch = Sunward.Pitch;
    Light.Sun = Clear ? 7. : 2.4 + 13. * Power;
    Light.SunTint = Shine;
    Light.Sky = Clear ? 2.3 + 7. * Flash : 2.5 + 3. * Power + 5. * Flash;
    Light.Air = Clear ? FLinearColor(.2f, .078f, .16f) : FLinearColor(.042f, .036f, .07f) * float(1. + 2.2 * Power);
    Light.Veil = Clear ? 2600. : 1100.;
    Light.Density = Clear ? .035 : .085;
    Light.Haze = Clear ? .55 : .9;
    Light.Face = .5 + .9 * Climbs;
    Light.Rim = Clear ? 2.4 : 2.4 + 3.5 * Power;
    Light.RimTint = Clear ? FLinearColor(1.f, .68f, .56f) : FLinearColor(.6f, .72f, 1.f);
    Light.Bounce = 0.;
    Light.Fill = 0.;
    Light.Bloom = .36 + .25 * Power + 1.2 * Flash;
    Light.Vignette = .5;
    Light.Shadows = 5200.;
    Light.Mirror = 0.;
    Out.Sky = Clear ? 1 : 0;

    // The storm itself. The small one is the end of the ordinary fight.
    const bool Looms = !Away && T >= Rise && T < Burst + 2.4, Small = !Away && T < Rise;
    if (Looms)
    {
        Bestiary::Loom(Whole, Reels(T));
    }
    Whole->SetVisibility(Looms);
    // Its flying pieces would have the whole shadow map drawn anew each time,
    // and from close by it is cloud, which casts none.
    Whole->SetCastShadow(T < Closes || (T >= Break && T < Burst));
    GiantSkin->SetScalarParameterValue(TEXT("BreezeSeconds"), Clock * .8);
    GiantSkin->SetScalarParameterValue(TEXT("Scale"), Giant);
    GiantSkin->SetScalarParameterValue(TEXT("Grey"), .72f);
    GiantSkin->SetScalarParameterValue(TEXT("Swell"), 46.f);
    GiantSkin->SetScalarParameterValue(TEXT("Power"), .55 + 1.6 * Power + 1.4 * Beam + 1.5 * Swell(T, 16., 16.8, 17., Bite) + 2.2 * Wound);
    // Behind the blade, and then on down to the heart by itself.
    GiantSkin->SetScalarParameterValue(TEXT("Drawn"), T < Bite ? 1000. : T < Loose ? 160. + Furrow(T).Z : FMath::Lerp(120., 40., Slide(Loose, Break - .2, T)));
    GiantSkin->SetScalarParameterValue(TEXT("Cleft"), Wound * (.42 + .1 * sin(T * 31.) + 2.6 * Slide(Break + .3, Burst, T)));
    const double Parts = T < Burst - .25 ? 0. : 130. * FMath::Square((T - Burst + .25) / .8);
    GiantSkin->SetScalarParameterValue(TEXT("Gap"), T < Bite ? -100. : FMath::Lerp(1.15, 2.6, Slide(Break, Burst, T)));
    GiantSkin->SetVectorParameterValue(TEXT("Apart"), FLinearColor(0.f, float(-Parts), 0.f));
    GiantSkin->SetScalarParameterValue(TEXT("Fade"), Slide(Burst, Burst + 2., T));
    if (Small)
    {
        // Cut through, it loses its shape and is drawn up into the clouds.
        const double Gone = Ease(T, .7, 2.3), Struck = Slide(.5, .8, T);
        Bestiary::Whirl How;
        How.Size = 1.13 * (1. + .25 * Gone);
        How.Clock = Clock;
        How.Heading = 180.;
        How.Foot = District + V(88. + 44. * Struck + 120. * Gone, 0., -3. + 6. * sin(Clock * 3.) + 26. * Struck + 760. * Gone * Gone);
        How.Bow = 9. - 41. * Struck;
        How.Turn = 16. * Struck;
        How.Bank = -8.;
        How.Nod = 4. - 30. * Struck;
        How.Spin = 2. + 4. * Gone;
        How.Wide = 1. + Gone;
        How.Hands[0] = FMath::Lerp(V(6., 24., 22.), V(-26., -10., 34.), Struck);
        How.Hands[1] = FMath::Lerp(V(0., 6., 10.), V(30., -8., 46.), Struck);
        How.Claws[0] = How.Claws[1] = .3 - 1.3 * Struck;
        How.Jaw = .25 + .1 * sin(Clock * 2.1) + .9 * Struck;
        Bestiary::Loom(Part, How);
        SmallSkin->SetScalarParameterValue(TEXT("Fade"), Slide(.85, 2.3, T));
        SmallSkin->SetScalarParameterValue(TEXT("Cleft"), .9 * Slide(.48, .56, T));
        SmallSkin->SetScalarParameterValue(TEXT("Drawn"), 205. - 235. * Slide(.49, .66, T));
        SmallSkin->SetScalarParameterValue(TEXT("Aslant"), 1.f);
        SmallSkin->SetScalarParameterValue(TEXT("Gap"), T < .5 ? -100. : .5);
        SmallSkin->SetScalarParameterValue(TEXT("Power"), 2.);
        SmallSkin->SetScalarParameterValue(TEXT("Fray"), 1. + Gone);
        SmallSkin->SetScalarParameterValue(TEXT("BreezeSeconds"), Clock);
    }
    Part->SetVisibility(Small);
    const auto Bone = [&](const TCHAR *Name) { return Looms ? Whole->GetBoneLocationByName(Name, EBoneSpaces::WorldSpace) - District : V(2300., 0., 600.); };
    const V Face = Bone(TEXT("Head")) + V(-180., 0., 200.), Chest = Bone(TEXT("Vortex")), Gem = Bone(TEXT("Impact"));

    // Light that comes down the arm from inside, one after another, and then up
    // through the chest into the head.
    Sparks = 0.;
    if (Looms)
    {
        const V Shoulder = Bone(TEXT("GustFar")), Elbow = Bone(TEXT("BraceFar")), Palm = Bone(TEXT("PalmFar"));
        for (double At : {13.55, 13.95, 14.3, 14.62, 14.95, 15.5, 16.05, 16.4})
        {
            const double U = (T - At) / .42, On = U <= 0. || U >= 1. ? 0. : sin(UE_DOUBLE_PI * FMath::Pow(U, .6));
            if (On <= Sparks)
                continue;
            Sparks = On;
            Spark = At > 15.2 ? FMath::Lerp(Chest, Face + V(260., 0., -60.), U) : U < .5 ? FMath::Lerp(Shoulder, Elbow, U * 2.) : FMath::Lerp(Elbow, Palm, U * 2. - 1.);
        }
    }
    GiantSkin->SetScalarParameterValue(TEXT("Bare"), !Away && T >= Closes && T < Break ? 1. : 0.);

    const double Hand = 1.4 * sin(Clock * 1.9) + .8 * sin(Clock * 3.1 + 1.);
    double Gain = .85, Jolt = 0.;
    const V Body = Hero.Feet;
    if (Away)
    {
        Cam.Eye = V(-900. + 90. * sin(Clock * .05), 2800. + 60. * cos(Clock * .06), 520. + 30. * sin(Clock * .2));
        Cam.Target = V(150., 0., 130.);
        Cam.View = 40.;
        Cam.Stop = 11.;
    }
    else if (T < Rise)
    {
        // From the side that the fight is seen from.
        const double S = Ease(T, 0., Rise + .4), Lifts = Ease(T, 1.05, 2.7);
        Cam.Eye = V(-60. - 40. * S, 730. - 150. * S, 138. - 30. * S);
        Cam.Target = V(46. - 66. * S, 0., 152. + 106. * Lifts + Taller * .5);
        Cam.View = 54. - 4. * S;
        Cam.Focus = 640.;
        Cam.Stop = 5.;
        Out.Dark = 1. - Ease(Clock, 0., .7);
        Jolt = 9. * Swell(T, .52, .57, .62, 1.);
    }
    else if (T < Drive)
    {
        // Low behind the hero, and up.
        Out.Cut = 1;
        const double S = (T - Rise) / (Drive - Rise);
        Cam.Eye = V(-700. - 50. * S, 235. * Broad - 60. * S, 56. + 14. * S);
        Cam.Target = V(900., 60., 330. + 270. * Ease(T, 3., 4.7) - 60. * Ease(T, 5.1, 5.6));
        Cam.View = 72.;
        Cam.Focus = 900.;
        Cam.Stop = 11.;
        Jolt = 13. * Swell(T, 5.34, 5.4, 5.45, 6.1) + 2.5 * Swell(T, 3.4, 4.2, 5., 5.3);
    }
    else if (T < Knee)
    {
        Out.Cut = 2;
        const double S = (T - Drive) / (Knee - Drive);
        // Beside the hero, dragged along late, so that every hand's breadth shows.
        const double Back = Way(FMath::Max(Drive, T - .14)).X;
        Cam.Eye = V(Back - 210. + 90. * S, 440. - 40. * S, 84. + 14. * S + Taller * .4);
        Cam.Target = V(Back + 84. - 90. * Slide(8.65, 8.9, T), -10., 150. + Taller * .5);
        Cam.View = 62.;
        Cam.Focus = 460.;
        Cam.Stop = 6.;
        Cam.Roll = -3. - 2. * S;
        Jolt = 7. * Swell(T, 6.7, 6.76, 6.9, 7.3) + 2.2 * Beam + 10. * Swell(T, 8.72, 8.77, 8.8, 9.1);
    }
    else if (T < Run)
    {
        // Close, from in front. The storm is behind the lens.
        Out.Cut = 3;
        const double S = Ease(T, Knee, Run + .4), Rises = Ease(T, 10.45, 11.1);
        Cam.Eye = V(-640. + 340. - 30. * S, 170. - 26. * S, 112. + 30. * Rises + Taller);
        Cam.Target = V(-640. + 6., 6., 132. + 36. * Rises + 14. * Ease(T, 9.8, 10.4) + Taller * .9);
        Cam.View = 46.;
        Cam.Stop = 3.2;
        Jolt = 1.2;
    }
    else if (T < Climb)
    {
        // Along with the run, low over the stone.
        Out.Cut = 4;
        const V Then = Way(FMath::Max(Run, T - .06));
        const double S = (T - Run) / (Climb - Run);
        Cam.Eye = V(Then.X + 210. - 250. * S, 470. - 30. * S, 74. + 10. * S);
        Cam.Target = V(Then.X + 60. + 60. * S, 0., 118. + Taller * .4 + 20. * S);
        Cam.View = 58.;
        Cam.Focus = 480.;
        Cam.Stop = 6.;
        for (double At : {11.62, 12.02, 12.53, 12.98})
            Jolt = FMath::Max(Jolt, 8. * Swell(T, At, At + .03, At + .06, At + .4));
    }
    else if (T < Strike)
    {
        // One view from the arm to the blow, from the side of the run. The hero
        // goes on to the right and up, before the light behind the clouds.
        Out.Cut = 5;
        // From the hero: the eye, what it looks at, the width and the tilt.
        static constexpr Beat<8> Along[] = {{Climb, {40., 570., 30., 150., 0., 150., 62., -4.}}, {13.9, {-150., 600., 90., 130., 0., 140., 52., -7.}}, {14.6, {-250., 600., 76., 150., 0., 108., 52., -9.}}, {15.06, {-230., 610., 20., 160., 0., 140., 53., -8.}},
                                            {15.5, {-190., 740., -70., 150., 0., 160., 56., -5.}}, {16., {-160., 800., -90., 160., 0., 160., 55., -2.}}, {Hold, {-120., 760., -10., 150., 0., 158., 53., 1.}}, {17.05, {-100., 690., 10., 140., 0., 150., 51., 2.}}, {Bite, {-150., 640., 190., 150., 0., 130., 54., 2.}}, {Strike, {-120., 590., 180., 140., 0., 140., 52., 5.}}};
        const auto To = Flow<8>(Along, T);
        // It comes after a jump late, and has caught up at the top.
        const V Then = Way(FMath::Max(Climb, T - .05 * (1. - Slide(15., 15.3, T))));
        Cam.Eye = Then + V(To[0], To[1], To[2] + Taller * .5);
        Cam.Target = Then + V(To[3], To[4], To[5] + Taller * .5);
        Cam.View = To[6];
        Cam.Roll = To[7];
        Cam.Focus = 640.;
        Cam.Stop = 7.;
        Jolt = 16. * Swell(T, 13.45, 13.49, 13.54, 14.1) + 7. * Swell(T, 15.05, 15.12, 15.2, 15.6) + 20. * Swell(T, Bite - .02, Bite, Bite + .05, Bite + .3);
        for (const Print &P : Prints[0])
            Jolt += P.Air || P.Land < 13.7 || P.Land > 15.1 ? 0. : 2.5 * Swell(T, P.Land, P.Land + .03, P.Land + .04, P.Land + .2);
    }
    else if (T < Break)
    {
        // Down with the cut, close beside it.
        Out.Cut = 7;
        // A mean of the way, so that each tug and swing shows. It is down first.
        const double Down = Ease(T, Strike, Stab), Settles = Ease(T, Loose + .15, Stab + .7);
        V Then = V::ZeroVector;
        for (int I = 0; I < 9; ++I)
            Then += Way(FMath::Clamp(T + .03 * (I - 4) + .02, Strike, Break - .01)) / 9.;
        Cam.Eye = V(Then.X - 560. + 100. * Down - 20. * Settles, 640. - 160. * Settles, FMath::Max(84., Then.Z + 120. - 40. * Down));
        Cam.Target = V(Then.X + 130. - 70. * Settles, 0., FMath::Max(150., Then.Z + 200.) - 56. * Settles);
        Cam.View = 61. - 7. * Settles;
        Cam.Focus = 700.;
        Cam.Stop = 9.;
        Cam.Roll = 5. * (1. - Down) - 2. * Settles;
        Jolt = 5. * Swell(T, 17.6, 17.7, 18.7, Loose) + 12. * Swell(T, 18.18, 18.22, 18.25, 18.5) + 9. * Swell(T, Loose, Loose + .03, Loose + .06, Loose + .3) + 22. * Swell(T, Stab - .01, Stab + .02, Stab + .06, Stab + .7);
    }
    else if (T < Quiet)
    {
        // All of it, from far off.
        Out.Cut = 8;
        const double S = Ease(T, Break, Quiet + .5);
        const double Falls_ = Ease(T, Burst + .3, Quiet - .3);
        Cam.Eye = V(-1560. - 420. * S, -560. - 120. * S, 330. + 60. * S);
        Cam.Target = V(1500., 60. + 120. * S, 960. - 500. * Falls_);
        Cam.View = 72. - 10. * Falls_;
        Cam.Focus = 3000.;
        Cam.Stop = 14.;
        Jolt = 26. * Swell(T, Burst, Burst + .05, Burst + .15, Burst + 1.3);
        Gain = .8 * (1. - Slide(Burst, Burst + .3, T));
    }
    else if (T < Beyond)
    {
        Out.Cut = 9;
        const double S = Ease(T, Quiet, Beyond + .5), Rises = Ease(T, 24.25, 25.25);
        Cam.Eye = V(740. + 350. - 50. * S, -215. + 45. * S, 142. + 30. * Rises + Taller);
        Cam.Target = V(740. + 2., 4., 140. + 57. * Rises + Taller);
        Cam.View = 44.;
        Cam.Stop = 3.4;
        Gain = 0.;
    }
    else
    {
        Out.Cut = 10;
        const double S = Ease(T, Beyond - .6, Rest + 3.);
        Cam.Eye = V(150. - 260. * S, -128. - 26. * S, 176. + 74. * S);
        Cam.Target = V(1500., 250. - 10. * S, 218. + 72. * S);
        Cam.View = 58.;
        Cam.Focus = 1500.;
        Cam.Stop = 16.;
        Gain = 0.;
    }
    if (!Away)
        Cam.Eye += V(Hand * .6 + .4 * Jolt * sin(T * 41.), Jolt * sin(T * 53.), Hand + Jolt * sin(T * 67. + 1.));

    // The eyes stay on it, wherever it goes.
    {
        const V Eyes = Body + Hero.Facing().RotateVector(V(-Hero.Sway.Y, Hero.Sway.X + Hero.Stance.Shift, 0.)) + Up * (188. + Taller - Hero.Crouch - 50. * Hero.Kneel);
        V It = Away ? V(3000., 0., 700.) : T < Rise ? FMath::Lerp(V(100., 0., 170.), V(560., 0., 900.), Ease(T, .9, 1.9)) : T < Burst ? Face : FMath::Lerp(V(2200., 0., 1100.), V(6000., 1300., 900.), Ease(T, Quiet + 1.2, 26.85)) + V(0., 5200. * Swell(T, 28.15, 29.45, 30.05, 32.05) - 1500. * Ease(T, 26.85, 28.15), 0.);
        const V D = Hero.Facing().UnrotateVector(It - Eyes);
        double Turn = FMath::RadiansToDegrees(atan2(-D.X, D.Y)), Dip = FMath::RadiansToDegrees(atan2(-D.Z, D.Size2D()));
        const double Lean = Hero.Lean + Hero.Stance.Lean, Twist = Hero.Twist + Hero.Stance.Twist;
        // Spent, the head hangs before it comes up again.
        const double Hangs = Away ? 0. : Swell(T, Knee - .5, Knee, 9.5, 9.95) + (T >= Break ? 1. - Ease(T, Quiet + .5, Quiet + 1.5) : 0.) + Slide(Stab, Stab + .22, T) * (T < Break ? 1. : 0.);
        Dip = FMath::Lerp(Dip, 26., Hangs);
        Hero.Look = FMath::Clamp(Turn, -60., 60.) * (1. - .7 * Hangs) - .2 * (Twist - 15.);
        Hero.Nod = FMath::Clamp(Dip, -44., 30.) - 1. - .35 * Lean;
        Hero.Lids = Swell(T, 25.85, 26.03, 26.35, 26.65);
    }

    // The two skies.
    Storm->SetVisibility(!Clear);
    Violet->SetVisibility(Clear);
    Wreath->SetVisibility(Clear);
    Rocks->SetVisibility(Clear);
    PaleSun->SetVisibility(Clear);
    Drift->SetVisibility(Clear);
    if (Clear)
    {
        const double Turns = T - Burst;
        Drift->SetWorldTransform(FTransform(FRotator(0., .22 * Turns, 0.), District + V(0., 0., 14. * sin(T * .5))));
        Rocks->SetWorldLocation(District + V(0., 0., 9. * sin(T * .31)));
    }
    StormSkin->SetScalarParameterValue(TEXT("BreezeSeconds"), Clock * 2.6);
    StormSkin->SetVectorParameterValue(TEXT("Tint"), FLinearColor(1.3f, .82f, 1.6f));
    // The set stands far above the ground, so the sky goes on below the eye.
    StormSkin->SetVectorParameterValue(TEXT("Origin"), FLinearColor(0.f, 0.f, float(-.13 * SkyRadius)));
    StormSkin->SetVectorParameterValue(TEXT("Sun"), FLinearColor(.8f, .5f, .3f));
    StormSkin->SetVectorParameterValue(TEXT("Light"), FLinearColor(.75f, .5f, .95f));
    StormSkin->SetVectorParameterValue(TEXT("Bolt"), FLinearColor(Bolted.X, Bolted.Y, Bolted.Z, float(FMath::Max(Power, .8 * Flash))));

    // Light that the blade, the beam and the storm throw on the stone.
    const double Charged = Away ? 0. : Swell(T, 6.72, 6.8, 8.7, 8.9) + .3 * Swell(T, 11.2, 11.6, 12.4, 12.6) + 1.4 * Swell(T, 12.51, 12.54, 12.6, 13.1) + Slide(15.6, 16.6, T) * (1. - Slide(Stab + .1, Stab + .8, T));
    Edge->SetWorldLocation(District + Mid - Hero.Facing().RotateVector(V(26., 12., 0.)));
    Edge->SetIntensity(9000. * Charged * (.7 + .3 * sin(T * 47.) * sin(T * 31.)));
    Core->SetWorldLocation(District + Chest + V(-420., 0., 60.));
    Core->SetIntensity(Looms ? 90000. * (.35 + 1.4 * Power + 1.2 * Beam) + 900000. * Wound * (1. - .7 * Slide(Burst, Burst + .5, T)) : 0.);
    V Struck(0., 0., 60.);
    double Struck_ = 0.;
    if (Which != INDEX_NONE && Bolts[Which].Seen && FMath::Abs(Bolts[Which].Foot.X) < 1000.)
        Struck = Bolts[Which].Foot + Up * 70., Struck_ = Power;
    Hit->SetWorldLocation(District + Struck);
    Hit->SetIntensity(130000. * Struck_);

    Reel = Clock;
    Weather(T, Out, Gain, Power, Which, Away);
}

void Ended::Weather(double T, const Shot &Out, double Gain, double Power, int Which, bool Away)
{
    const bool Clear = !Away && T >= Burst + .12;
    const V Eye = Out.Camera.Eye, Look = Out.Camera.Target - Eye;
    const double Clock = Away ? 1000. + Reel : Reel;
    const FLinearColor Pale = FLinearColor(.13f, .12f, .19f) + FLinearColor(.75f, .85f, 1.f) * float(1.2 * Power);
    Mesh Fine(false), Soft(false), Fire(false), Arc(false), Glows(false), Rubble(false);
    if (Gain > 0.)
        Pour(Fine, Clock, Eye, Look, V(-420., 90., -80.), int(950 * Gain), Pale * 1.6f);
    // The last few drops.
    if (!Away && T >= Quiet && T < Quiet + 2.4)
        Pour(Fine, Clock, Eye, Look, V::ZeroVector, int(90 * (1. - Slide(Quiet, Quiet + 2.4, T))), FLinearColor(.8f, .5f, .45f));
    Fine.Apply(Rain, Rain->GetMaterial(0));

    Billows Clouds;
    Clouds.Eye = Eye;
    Clouds.Lamp = Spark, Clouds.Lit = Away ? 0. : Sparks;
    if (!Away && T >= Bite && T < Break)
    {
        // The blade burns in the cloud that it goes through.
        Clouds.Lamp = Steel(Out.Hero).TransformPosition(Up * Armed.Weapon.BladeEnd()) + V(120., 0., 0.);
        Clouds.Lit = (.62 + 1.5 * exp(-(T - Bite) * 8.) + .16 * sin(T * 71.)) * (1. - Slide(Stab, Break, T));
        Clouds.Reach = 250.;
    }
    FRandomStream Pick(505);
    const V Toward = Clear ? V(1., .24, .2) : V(.55, .62, .6);
    const V Right = (Up ^ Look).GetSafeNormal();
    const FLinearColor Dusk = Clear ? FLinearColor(.30f, .13f, .25f) : FLinearColor(.056f, .047f, .09f) * float(1. + 2.6 * Power);
    // How far the break has pushed all of it away from the spire.
    const double Blown = Away || T < Burst ? 0. : 1. - exp(-(T - Burst) * 1.5);
    {
        // The sea of cloud that the citadel stands in.
        const double Turns = Clear ? .012 : .05;
        for (int I = 0; I < 110; ++I)
        {
            const double A = Tau * Pick.FRand() + Turns * Clock * (1. + .4 * Pick.FRand()), U = Pick.FRand(), Key = Pick.FRand() * 7., Bob = Pick.FRand();
            const double Far = FMath::Lerp(1500., 8800., U) + 1500. * Blown, R = FMath::Lerp(620., 1900., U) * (.75 + .5 * Bob);
            Clouds.Add(V(cos(A) * Far, sin(A) * Far, -760. - 300. * U - 240. * Blown + 50. * sin(Clock * .4 + 7. * Bob)), R, Dusk * float(.75 + .6 * Bob), Clear ? .42 : .9, Key, A);
        }
    }
    {
        // Banks of cloud all round, so that nothing ends in a line.
        for (int I = 0; I < 40; ++I)
        {
            const double Late = Pick.FRand(), Key = Pick.FRand() * 9., A = Tau * (I + .8 * Late) / 40. + .006 * Clock, Far = 10500. + 5000. * Pick.FRand();
            const V P(cos(A) * Far, sin(A) * Far, -2300. + 1500. * Late * (Clear ? .55 : 1.));
            if (((P - Eye).GetSafeNormal() | Look.GetSafeNormal()) > .3)
                Clouds.Add(P, 2300. + 1500. * Pick.FRand(), Dusk * float(1.05 + .8 * Late), Clear ? .6 : .95, Key, .5 * sin(Key));
        }
    }
    // None of the cloud in the climb comes between the lens and the hero.
    const V Middle = Out.Hero.Feet + Up * 100., Sees = (Middle - Eye).GetSafeNormal();
    const double Far = (Middle - Eye).Size();
    const auto Open = [&](V P, double R) {
        const V At = P - Eye;
        const double Along = At | Sees, Beside = (At - Sees * Along).Size();
        return FMath::Max(FMath::SmoothStep(.55 * R + 60., R + 190., Beside), FMath::SmoothStep(Far + 90., Far + 170., Along));
    };
    if (!Away && Whole->IsVisible() && (T < Closes || T >= Break))
    {
        // Its body is only the thick of the cloud. More hangs from every limb.
        // From close by all of it is cloud, further down.
        const auto Bone = [&](const TCHAR *Name) { return Whole->GetBoneLocationByName(Name, EBoneSpaces::WorldSpace) - District; };
        const double There = 1. - Slide(Burst - .1, Burst + .9, T);
        const V Hero = Out.Hero.Feet + Up * 100.;
        const auto Wrap = [&](V A, V B, int Count, double Thick, double Off, double Body) {
            for (int I = 0; I < Count; ++I)
            {
                const double U = (I + Pick.FRand()) / Count, Key = Pick.FRand() * 9., Late = Pick.FRand(), A2 = Tau * Pick.FRand() + .35 * T;
                const V Along = (B - A).GetSafeNormal(), S = (Along ^ V(.3, .2, 1.)).GetSafeNormal(), O = Along ^ S;
                const V P = FMath::Lerp(A, B, U) + (S * cos(A2) + O * sin(A2)) * Off * (.8 + .4 * Late) + V(0., 0., 30. * sin(T * .9 + Key));
                // Never over the one who runs along it.
                const double Free = FMath::SmoothStep(Thick, Thick + 330., (P - Hero).Size()) * FMath::SmoothStep(300., 1000., (P - Eye).Size());
                Clouds.Add(P + V(-.3 * Off, 0., 0.), Thick * (.75 + .6 * Late), FMath::Lerp(FLinearColor(.035f, .029f, .058f), FLinearColor(.115f, .1f, .175f), float(Late)) * float(1. + 1.7 * Power + 1.2 * Slide(Bite, Burst, T)), Body * There * Free, Key, Key + .1 * T);
            }
        };
        const V Hip = Bone(TEXT("Body")), Breast = Bone(TEXT("Vortex")), Head = Bone(TEXT("Head"));
        Wrap(Hip + Up * -260., Breast, 22, 260., 430., .8);
        Wrap(Breast + V(260., 0., 60.), Head + V(330., 0., 420.), 14, 300., 260., .85);
        for (const TCHAR *Side : {TEXT("Near"), TEXT("Far")})
        {
            const V Shoulder = Bone(*FString::Printf(TEXT("Gust%s"), Side)), Elbow = Bone(*FString::Printf(TEXT("Brace%s"), Side)), Palm = Bone(*FString::Printf(TEXT("Palm%s"), Side));
            Wrap(Shoulder + (Shoulder - Breast) * .15, Elbow, 13, 210., 200., .8);
            Wrap(Elbow, FMath::Lerp(Elbow, Palm, .85), 13, 165., 170., .72);
            for (int J = 0; J < 4; ++J)
            {
                const V Root = Bone(*FString::Printf(TEXT("Smoke%d%s"), J, Side));
                Wrap(Root, Root + (Root - Breast).GetSafeNormal() * 700. + V(420., 0., 260. * (J - 1)), 5, 290., 120., .75);
            }
        }
    }
    if (!Away && T >= Rise - .2 && T < Burst + 3.)
    {
        // The storm gathers round its body, and is thrown off by the cut.
        const Bestiary::Whirl How = Stance(FMath::Max(T, Rise));
        const double There = Slide(Rise - .2, Rise + 1.2, T) * (1. - Slide(Burst + .1, Burst + 1.5, T));
        FRandomStream Own(515);
        for (int I = 0; I < 90; ++I)
        {
            const double U = Own.FRand(), Key = Own.FRand() * 9., Late = Own.FRand(), A = Tau * Late + T * (1.5 - .7 * U) + 5. * U;
            const double High = FMath::Lerp(-500., 1500., U), Wide = (520. + 620. * FMath::Square(1. - U) + 260. * U) * (1. + .3 * sin(Key)) + 2600. * Blown;
            const V P = V(How.Foot.X + 260. * U, 0., How.Foot.Z + 1270. - 380. + High) + V(cos(A) * Wide, sin(A) * Wide, 700. * Blown * (U - .3));
            Clouds.Add(P, (230. + 220. * Late) * (1. + 2.2 * Blown), FMath::Lerp(FLinearColor(.058f, .046f, .105f), FLinearColor(.145f, .125f, .26f), float(Late)) * float(1. + 2.2 * Power + 1. * (1. - Blown) * Slide(Bite, Burst, T)), .62 * There * (T >= Closes && T < Break ? Open(P, 230. + 220. * Late) : 1.), Key, A);
        }
    }
    if (!Away && T >= Burst && T < Burst + 5.)
    {
        // The ring that opens the sky.
        const double Age = T - Burst, Out_ = 700. + 6200. * (1. - exp(-Age * 1.25));
        for (int I = 0; I < 130; ++I)
        {
            const double Late = Pick.FRand(), Key = Pick.FRand() * 9., A = Tau * (I + Late) / 130., Lift = Pick.FRandRange(-.6f, .5f);
            const V P(1300. + cos(A) * Out_ * (.85 + .3 * Late), sin(A) * Out_ * (.85 + .3 * Late), 260. + 620. * Lift * (1. - exp(-Age)));
            Clouds.Add(P, 380. + 520. * (1. - exp(-Age)) * (.6 + .8 * Late), FMath::Lerp(FLinearColor(.5f, .42f, .6f), FLinearColor(.27f, .12f, .25f), float(Slide(0., .9, Age))), .75 * FMath::SmoothStep(1100., 3000., (P - Eye).Size()) * (1. - Slide(.5, 2.4, Age)) * Slide(0., .15, Age), Key, A * 3. + Age * .3);
        }
    }
    const auto Dust = [&](V From, double At, double Wide, double Tall, int Count, double Life, FLinearColor Dye) {
        const double Age = Reel - Seen(At);
        FRandomStream One(int(At * 100.));
        for (int I = 0; I < Count; ++I)
        {
            const double A = Tau * One.FRand(), Late = One.FRand(), Key = One.FRand() * 9., U = Age / (Life * (.6 + .4 * Late));
            if (Age <= 0. || U >= 1.)
                continue;
            const double Go = 1. - exp(-3.2 * U);
            const V P = From + V(cos(A) * Wide * Go * (.4 + .6 * Late), sin(A) * Wide * Go * (.4 + .6 * Late), Tall * Go * Late);
            Clouds.Add(P, Wide * (.16 + .3 * Go) * (.7 + .6 * Late), Dye * float(1. + 1.5 * Power), .6 * (1. - U) * (1. - U) * FMath::Min(1., U * 12.) * (.35 + .65 * FMath::SmoothStep(120., 420., (P - Out.Hero.Feet - Up * 90.).Size())), Key, A);
        }
    };
    const auto Throw = [&](V From, double At, int Count, double Speed, double Size) {
        // Broken stone, that falls again.
        const double Age = Reel - Seen(At);
        for (int I = 0; I < Count; ++I)
        {
            // Each has its own lots, so that none changes when another is left out.
            FRandomStream One(int(At * 100.) + 7 + 911 * I);
            const double A = Tau * One.FRand(), W = Size * FMath::Lerp(.16, 1.1, FMath::Cube(One.FRand())), S = Speed * One.FRandRange(.35f, 1.f), Spin = One.FRandRange(-500.f, 500.f), Steep = One.FRandRange(.5f, 1.6f);
            if (Age <= 0. || Age > 1.8)
                continue;
            const V P = From + V(cos(A) * S * Age, sin(A) * S * Age, S * Steep * Age - 490. * Age * Age);
            if ((P.Z < -30. && P.Size2D() < Radius) || (P - Eye).Size() < 420.)
                continue;
            // A lump with two uneven rings of corners between two points.
            const FQuat Tumbles = FRotator(Spin * Age, Spin * .7 * Age, 40. * I).Quaternion();
            const Finish Grey = Finish(0x8d86a6).Shade(One.FRandRange(.5f, 1.15f));
            const V Shape(One.FRandRange(.6f, 1.2f), One.FRandRange(.6f, 1.2f), One.FRandRange(.55f, 1.5f));
            constexpr int Round = 5;
            V Ring[2][Round];
            for (int J = 0; J < 2; ++J)
                for (int K = 0; K < Round; ++K)
                {
                    const double R = W * One.FRandRange(.6f, 1.1f), B = Tau * (K + .5 * J + One.FRandRange(-.2f, .2f)) / Round;
                    Ring[J][K] = P + Tumbles.RotateVector(V(R * cos(B), R * sin(B), W * ((J ? .38 : -.38) + One.FRandRange(-.18f, .18f))) * Shape);
                }
            const V Top = P + Tumbles.RotateVector(V(.2 * W, -.1 * W, .8 * W) * Shape), Low = P - Tumbles.RotateVector(V(.1 * W, .2 * W, .7 * W) * Shape);
            const auto Side = [&](const V &A, const V &B, const V &C) { Rubble.Tri(A, B, C, Grey, A + B + C - 3. * P); };
            for (int K = 0; K < Round; ++K)
            {
                const int Next = (K + 1) % Round;
                Side(Ring[0][K], Ring[0][Next], Low), Side(Ring[1][K], Ring[1][Next], Top);
                Side(Ring[0][K], Ring[0][Next], Ring[1][K]), Side(Ring[0][Next], Ring[1][Next], Ring[1][K]);
            }
        }
    };
    const FLinearColor Grit(.17f, .15f, .2f);
    double Bright = 0.;
    if (!Away)
    {
        for (int S : {-1, 1})
            Dust(V(840., S * 270., 10.), 5.36, 420., 260., 26, 1.5, Grit), Throw(V(850., S * 270., 10.), 5.36, 26, 760., 17.);
        Dust(V(860., -330., 10.), 13.46, 460., 300., 18, .85, Grit), Throw(V(830., -240., 10.), 13.46, 40, 820., 12.);
        Dust(V(Landed + 20., 0., 4.), Stab, 420., 170., 34, 1.5, Grit), Throw(V(Landed + 60., 0., 4.), Stab, 46, 620., 12.);
        // What the blade breaks out of its face.
        if (T >= Bite && T < Stab + 1.8)
            for (const auto &[At, Count, Wild, Size] : {TTuple<double, int, double, double>{Bite, 60, 900., 30.}, {17.64, 16, 520., 17.}, {17.76, 18, 560., 20.}, {17.88, 18, 560., 18.}, {18.02, 18, 560., 20.}, {18.22, 40, 760., 24.}, {18.46, 18, 560., 20.}, {18.6, 20, 560., 22.}, {18.74, 20, 600., 18.}, {Loose, 44, 860., 26.}})
                if (T > At)
                    Throw(Steel(Act(At)).TransformPosition(Up * (Armed.Weapon.BladeEnd() - Deep - 14.)), At, Count, Wild, Size);
        // The small storm comes apart.
        if (T < Rise + .3)
            for (int I = 0; I < 60; ++I)
            {
                const double Late = Pick.FRand(), Key = Pick.FRand() * 9., Born = .55 + 1.4 * Late, Age = T - Born, Side = Pick.FRandRange(-1.f, 1.f);
                if (Age <= 0. || Age > 1.4)
                    continue;
                const double G = Ease(Born, .7, 2.3), A = Key + 5. * Age;
                const V P(130. + 120. * G + cos(A) * (60. + 90. * Age), sin(A) * (60. + 90. * Age), 120. + 60. * Side + 760. * G * G + 420. * Age * Age);
                Clouds.Add(P, 34. + 90. * Age, FLinearColor(.17f, .13f, .34f) * float(1. + 1.5 * Power), .55 * Slide(0., .15, Age) * (1. - Slide(.6, 1.4, Age)), Key, A);
            }
        // Scraped stone under the boots.
        if (T > 6.72 && T < 9.)
            for (int I = 0; I < 50; ++I)
            {
                const double Born = 6.74 + 1.95 * Pick.FRand(), Age = T - Born, Late = Pick.FRand(), Key = Pick.FRand() * 9.;
                const int Side = I % 2;
                if (Age <= 0. || Age > .9)
                    continue;
                const V Foot(-200. + Slid(Born).X + (Side ? 30. : -44.), Side ? -20. : 22., 6.);
                Clouds.Add(Foot + V(150. * Age * Late, (Late - .5) * 90. * Age, 40. * Age), 16. + 52. * Age, Grit * 1.4f, .5 * FMath::Square(1. - Age / .9), Key, Key);
            }

        if (T >= Closes && T < Break)
        {
            const V Gust(-1., .12, .1);
            const FLinearColor Mist(.15f, .14f, .235f);
            const auto Bone = [&](const TCHAR *Name) { return Whole->GetBoneLocationByName(Name, EBoneSpaces::WorldSpace) - District; };
            const V Shoulder = Bone(TEXT("GustFar")), Elbow = Bone(TEXT("BraceFar")), Palm = Bone(TEXT("PalmFar")), Head = Bone(TEXT("Head")), Breast = Bone(TEXT("Vortex"));
            const float Shone = float(1. + 1.4 * Power);
            // Cloud over all of it. Each puff is as light as the side it is on.
            const V Sunny = (T < Strike ? V(.35, -.55, .75) : V(-.45, .25, .8)).GetSafeNormal();
            // Each part draws its own lots, so that none changes with what is left out.
            int Part_ = 0;
            const double Thick = 1. - Slide(Stab, Break, T) * .5;
            const auto Coat = [&](V A, V B, int Count, double Round, double R) {
                FRandomStream Own(700 + ++Part_);
                const V Along = (B - A).GetSafeNormal(), S = (Along ^ V(.3, .2, 1.)).GetSafeNormal(), O = Along ^ S;
                // Dark inside, so that nothing shows through it.
                for (int I = 0; I < Count / 5; ++I)
                {
                    const double Key = Own.FRand() * 9.;
                    const V P = FMath::Lerp(A, B, (I + .5) / (Count / 5));
                    Clouds.Add(P, 1.25 * R + .5 * Round, FLinearColor(.03f, .026f, .05f) * Shone, .97 * Open(P, R + .5 * Round) * Thick, Key, Key + .15 * T);
                }
                for (int I = 0; I < Count; ++I)
                {
                    const double U = (I + Own.FRand()) / Count, Key = Own.FRand() * 9., Late = Own.FRand(), Odd = Own.FRand(), A2 = Tau * Own.FRand() + .5 * T * (.6 + Late);
                    const V Side = S * cos(A2) + O * sin(A2);
                    if ((Side | (Eye - A).GetSafeNormal()) < -.45)
                        continue;
                    const double Big = R * (.6 + .7 * Late), Rolls = 1. + .1 * sin(2.3 * T + Key);
                    const V P = FMath::Lerp(A, B, U) + Side * Round * Rolls;
                    const float Day = float(FMath::Square(FMath::Clamp(.5 + .5 * (Side | Sunny) + .7 * (Odd - .5), 0., 1.)));
                    Clouds.Add(P, Big, FMath::Lerp(FLinearColor(.03f, .026f, .05f), FLinearColor(.25f, .235f, .37f), Day) * Shone, .93 * Open(P, Big) * Thick, Key, Key + (Late - .5) * T, Gust * .3);
                }
            };
            // Its chest and head, in the measures of the model: ahead, aside, up.
            const auto Ball = [&](const TCHAR *Name, V Middle, V Radii, int Count, double R, bool Burns = false) {
                FRandomStream Own(700 + ++Part_);
                const FTransform At = Whole->GetBoneTransformByName(Name, EBoneSpaces::WorldSpace);
                const double Size = At.GetScale3D().X;
                const V Ahead = -At.GetUnitAxis(EAxis::X), High = -At.GetUnitAxis(EAxis::Y), Aside = At.GetUnitAxis(EAxis::Z);
                const auto Place = [&](V Q) { return At.GetLocation() - District + (Ahead * Q.X + Aside * Q.Y + High * Q.Z) * Size; };
                Clouds.Add(Place(Middle - V(.35 * Radii.X, 0., 0.)), Size * (R + .75 * Radii.GetMax()), FLinearColor(.03f, .026f, .05f) * Shone, .97 * Thick, 3., .15 * T);
                for (int I = 0; I < Count; ++I)
                {
                    const double Key = Own.FRand() * 9., Late = Own.FRand(), Odd = Own.FRand(), Z = 1. - 2. * (I + Own.FRand()) / Count, A = 2.4 * I + .35 * T * (.5 + Late), W = FMath::Sqrt(1. - Z * Z);
                    const V Out_ = Ahead * (W * cos(A)) + Aside * (W * sin(A)) + High * Z;
                    if ((Out_ | (Eye - Place(Middle)).GetSafeNormal()) < -.4)
                        continue;
                    const double Big = Size * R * (.6 + .7 * Late), Rolls = 1. + .08 * sin(2.3 * T + Key);
                    const V Q = Middle + V(W * cos(A), W * sin(A), Z) * Radii * Rolls, P = Place(Q);
                    // The eyes and the mouth light what is round them.
                    const double Near = Burns ? exp(-(V(Q.X, FMath::Abs(Q.Y), Q.Z) - V(27., 20., 25.)).SizeSquared() / 260.) + .8 * exp(-(V(Q.X, .5 * Q.Y, Q.Z) - V(34., 0., 2.)).SizeSquared() / 260.) : 0.;
                    const float Day = float(FMath::Square(FMath::Clamp(.5 + .5 * (Out_ | Sunny) + .7 * (Odd - .5), 0., 1.)));
                    Clouds.Add(P, Big, FMath::Lerp(FLinearColor(.03f, .026f, .05f), FLinearColor(.25f, .235f, .37f), Day) * Shone + FLinearColor(.06f, .20f, .26f) * float(Near * (.5 + Late)), .93 * Open(P, Big) * Thick, Key, Key + (Late - .5) * T, Gust * .3);
                }
            };
            Ball(TEXT("Vortex"), V(6., 0., 4.), V(24., 34., 26.), 46, 21.5);
            Ball(TEXT("Body"), V(2., 0., 8.), V(20., 24., 24.), 18, 21.);
            Ball(TEXT("Head"), V(10., 0., 26.), V(22., 16., 25.), 80, 13., true);
            for (int S : {-1, 1})
                Ball(TEXT("Head"), V(10., 22. * S, 62.), V(5., 5., 18.), 12, 9.), Ball(TEXT("Head"), V(-20., 22. * S, 62.), V(5., 5., 20.), 12, 9.);
            if (T < 16.4)
                Coat(Elbow, Palm + (Palm - Elbow) * .4, 33, 120., 138.), Coat(Shoulder, Elbow, 21, 170., 200.);
            // The way up is over cloud, that boils and is blown away behind.
            FRandomStream Bed(606);
            if (T < 16.2)
                for (int I = 0; I < 56; ++I)
                {
                    const double Key = Bed.FRand() * 9., Late = Bed.FRand(), Side = Bed.FRandRange(-1.f, 1.f), U = FMath::Frac(Bed.FRand() - .22 * T);
                    const V P = Way(FMath::Lerp(13.72, 15.06, U)) + V(Late * 60. - 30., 150. * Side, -46. - 34. * Late + 10. * sin(5. * T + Key) - 36. * FMath::Abs(Side));
                    Clouds.Add(P, 62. + 58. * Late, Mist * Shone * float(.7 + .7 * Late), .34 * FMath::Min(1., 6. * U * (1. - U)) * (1. - Slide(15.4, 16.2, T)) * Slide(Climb, 13.7, T), Key, Key + .8 * T, Gust * (.5 + .5 * Late));
                }
            // Each boot goes in, and throws it up.
            for (const auto &Row : Prints)
                for (const Print &P : Row)
                {
                    const double Age = T - P.Land;
                    if (P.Air || P.Land < 13.7 || P.Land > 15.12 || Age <= 0. || Age > .75)
                        continue;
                    FRandomStream One(int(P.Land * 100.));
                    for (int I = 0; I < 14; ++I)
                    {
                        const double A = Tau * One.FRand(), Late = One.FRand(), Go = 1. - exp(-5. * Age), Key = One.FRand() * 9.;
                        const V At = P.Place + V(cos(A) * 95. * Go * (.4 + Late) - 330. * Age * Age - 40. * Age, sin(A) * 95. * Go * (.4 + Late), -6. + 78. * Go * Late - 30. * Age);
                        Clouds.Add(At, 15. + 62. * Go * (.5 + Late), (Mist * 1.5f + FLinearColor(.28f, .45f, 1.f) * float(1.3 * exp(-Age * 9.))) * Shone, .72 * Slide(0., .05, Age) * FMath::Square(1. - Age / .75), Key, A, Gust * (1.4 * Age));
                    }
                }
            // The point cuts a furrow that rolls open.
            for (int I = 0; I < 46; ++I)
            {
                const double Born = 13.86 + 1.25 * (I + Pick.FRand()) / 46., Age = T - Born, Late = Pick.FRand(), Key = Pick.FRand() * 9.;
                if (Age <= 0. || Age > .7)
                    continue;
                const V At = Steel(Act(Born)).TransformPosition(Up * (Armed.Weapon.BladeEnd() - 26. * Late));
                const double S = I % 2 ? 1. : -1., Go = 1. - exp(-4. * Age);
                Clouds.Add(At + V(-150. * Age, S * 60. * Go, 62. * Go * (.4 + Late) - 14.), 12. + 48. * Go, Mist * 1.4f * Shone + FLinearColor(.4f, .62f, 1.3f) * float(1.2 * exp(-Age * 7.)), .75 * Slide(0., .04, Age) * FMath::Square(1. - Age / .7), Key, Key + S * 5. * Age, Gust * .7);
            }
            // The strokes that run down its arm with that light.
            if (Sparks > .1 && T < 15.4)
            {
                FRandomStream Skip(int(T * 22.) * 17 + 3);
                V Last = Spark + V(0., 70., 40.);
                for (int I = 0; I < 3; ++I)
                {
                    const V Next = Spark + ((Palm - Elbow).GetSafeNormal() * (-330. * (I - 1.4))) + V(Skip.FRandRange(-60.f, 60.f), 120. + Skip.FRandRange(-40.f, 40.f), Skip.FRandRange(-20.f, 120.f));
                    Fork(Fire, Last, Next, Eye, 3.6 * Sparks, Skip.RandRange(1, 9000));
                    Last = Next;
                }
                Bright = FMath::Max(Bright, .8 * Sparks);
            }
            // What the wind tears from its arms, chest and head.
            for (int I = 0; I < 84; ++I)
            {
                const double Late = Pick.FRand(), Key = Pick.FRand() * 9., U = FMath::Frac(Pick.FRand() + T * (.55 + .35 * Late)), Side = Pick.FRandRange(-1.f, 1.f), Lift = Pick.FRand();
                const V From = I % 3 == 0 ? FMath::Lerp(Palm, Elbow, Late) : I % 3 == 1 ? FMath::Lerp(Elbow, Shoulder, Late) : FMath::Lerp(Breast, Head + Up * 260., Late);
                const V P = From + V(-160. - 1150. * U, 190. * Side + 120. * U, 150. * Lift + 130. * sin(3. * U + Key));
                // It passes behind the hero, and never before.
                const double Before = (P - Out.Hero.Feet).Y;
                Clouds.Add(P, (60. + 130. * U) * (.6 + .7 * Late), FMath::Lerp(Mist, FLinearColor(.085f, .075f, .14f), float(U)) * Shone, .36 * sin(UE_DOUBLE_PI * FMath::Sqrt(U)) * (1. - Slide(-160., 30., Before)), Key, Key, Gust * (1.6 + 1.8 * U));
            }
            // Where the blow goes in, it is thrown out to both sides.
            for (int I = 0; I < 100; ++I)
            {
                const double Born = Bite + (Loose - Bite) * I / 100., Age = T - Born, Late = Pick.FRand(), Key = Pick.FRand() * 9., Side = Pick.FRand();
                if (Age <= 0. || Age > .6)
                    continue;
                const V At = Steel(Act(Born)).TransformPosition(Up * (Armed.Weapon.BladeEnd() * (.6 + .5 * Late)));
                const double Go = 1. - exp(-5. * Age), S = I % 2 ? 1. : -1.;
                Clouds.Add(At + V(-190. * Go * Side + 60., S * 330. * Go * (.3 + Late), 260. * Age), 24. + 130. * Go * (.5 + .5 * Late), Mist * .9f * Shone + FLinearColor(.3f, .55f, 1.5f) * float(1.2 * exp(-Age * 8.)), .75 * Slide(0., .03, Age) * FMath::Square(1. - Age / .6), Key, Key, V(-.4, S, 1.4) * (.9 * Go));
            }
        }

        const FTransform Sword = Steel(Out.Hero);
        const auto Seed = [&](double Rate) { return int(T * Rate) * 13 + 5; };
        const V Mid = Sword.TransformPosition(Up * 96.);
        // The beam against the blade, and what splits off to both sides.
        const double Beam = Swell(T, 6.7, 6.76, 8.66, 8.78);
        if (Beam > .01)
        {
            const V Gem = Whole->GetBoneLocationByName(TEXT("Impact"), EBoneSpaces::WorldSpace) - District;
            for (int I = 0; I < 3; ++I)
                Fork(Fire, Gem, Mid, Eye, I ? 1.8 : 4.2, Seed(17.) + 100 * I);
            FRandomStream Split(Seed(21.));
            for (int I = 0; I < 7; ++I)
            {
                const double A = Split.FRandRange(-1.25f, 1.25f), High = Split.FRandRange(-.2f, .9f);
                Fork(Fire, Mid, Mid + V(-cos(A) * 260., (sin(A) > 0. ? .3 : -1.) * (120. + 220. * FMath::Abs(sin(A))), High * 260. - 60.), Eye, .8, Seed(21.) + 31 * I);
            }
            const V Sight = (Mid - Eye).GetSafeNormal(), Wide = (Up ^ Sight).GetSafeNormal(), Tall = Sight ^ Wide;
            Glows.Glow(Mid - Sight * 30., Wide * 60., Tall * 60., Finish(0xdcecff, 1., 0., 1.5));
            Glows.Glow(Mid - Sight * 30., Wide * 260., Tall * 260., Finish(0x5d86ff, 1., 0., .30));
            const V Along = (Mid - Gem).GetSafeNormal(), Over = (Along ^ Sight).GetSafeNormal();
            Glows.Glow((Gem + Mid) * .5, (Mid - Gem) * .62, Over * 150., Finish(0x5f82ff, 1., 0., .5));
            Arc.Ribbon(Gem, Mid, Over * 15., Over * 4., 0., 0., Finish(0xe8f4ff, 1., 0., 4.));
            Bright = Beam;
        }
        // Sparks from the soles while they are dragged.
        for (int I = 0; I < 360; ++I)
        {
            const bool Scrape = I < 170, Drags = I >= 260;
            const double Born = Scrape ? 6.76 + 1.9 * Pick.FRand() : Drags ? 11.3 + 1.05 * Pick.FRand() : 12.53 + .06 * Pick.FRand(), Life = .18 + .4 * Pick.FRand(), Age = T - Born;
            const V Wild(Pick.FRandRange(-1.f, 1.f), Pick.FRandRange(-1.f, 1.f), Pick.FRand());
            if (Age <= 0. || Age > Life)
                continue;
            const V From = Scrape ? V(-200. + Slid(Born).X + (I % 2 ? 40. : -52.), I % 2 ? -21. : 21., 3.) : Drags ? Steel(Act(Born)).TransformPosition(Up * Armed.Weapon.BladeEnd()) : Steel(Act(12.53)).TransformPosition(Up * 120.);
            const V Speed = Scrape ? V(260. + 260. * Wild.X, 170. * Wild.Y, 90. + 250. * Wild.Z) : Drags ? V(-120. + 160. * Wild.X, 110. * Wild.Y, 60. + 200. * Wild.Z) : V(500. * Wild.X, 500. * Wild.Y, 620. * Wild.Z - 120.);
            const V P = From + Speed * Age - Up * (490. * Age * Age), Going = Speed - Up * (981. * Age), Sight = P - Eye;
            const V Long = Going * .018, Thin = (Going ^ Sight).GetSafeNormal() * .9;
            if (P.Z > 0.)
                Arc.Ribbon(P - Long, P + Long, Thin, Thin, 0., 0., Finish(Scrape || Drags ? 0xffb35a : 0xbfe0ff, 1., 0., float(6. * (1. - Age / Life))));
        }
        // The edge leaves light where it went, brighter the more it carries.
        const double Charge = FMath::Max3(T < Strike ? .25 : 0., 1.1 * Swell(T, 12.4, 12.5, 12.75, 13.1), Slide(15.6, 16.5, T) * (T < Strike ? 1.5 : 0.));
        const double From = T < Rise ? 0. : T < Drive ? Rise : T < Knee ? Drive : T < Run ? Knee : T < Climb ? Run : T < Strike ? Climb : T < Break ? Strike : T;
        const double Tail = FMath::Min(T - From, T < Break && T > Cut ? .15 : .1);
        const double Long = Armed.Weapon.BladeEnd();
        if (Tail > .004)
        {
            constexpr int Steps = 18;
            V LastIn, LastOut;
            for (int I = 0; I <= Steps; ++I)
            {
                const double U = I / double(Steps);
                const FTransform Was = Steel(Act(T - Tail * (1. - U)));
                const V In = Was.TransformPosition(Up * (Long * .4)), Tip = Was.TransformPosition(Up * (Long - 2.));
                if (I)
                {
                    const double Fast = FMath::Clamp((Tip - LastOut).Size() * Steps / Tail / 2600., 0., 1.);
                    // Faint near the hilt and strongest at the point.
                    for (int K = 0; K < 14; ++K)
                    {
                        const double A = K / 14., B = (K + 1) / 14.;
                        Arc.Shell(FMath::Lerp(LastIn, LastOut, A), FMath::Lerp(LastIn, LastOut, B), FMath::Lerp(In, Tip, A), FMath::Lerp(In, Tip, B), 0., 0., Finish(0x5f95ff, 1., 0., float(1.5 * Charge * U * U * B * B * B * Fast)));
                    }
                    const V Lip = (Tip - In).GetSafeNormal() * 5.;
                    Arc.Shell(LastOut - Lip, LastOut, Tip - Lip, Tip, 0., 0., Finish(0xe6f3ff, 1., 0., float(3. * Charge * U * U * Fast)));
                }
                LastIn = In, LastOut = Tip;
            }
        }
        // The cut stays open behind the point, and burns. It is part of the face
        // now, and goes where that goes.
        if (T > Bite && T < Break && Whole->IsVisible())
        {
            constexpr int Steps = 14;
            FRandomStream Torn(77);
            const FTransform Head = Whole->GetBoneTransformByName(TEXT("Head"), EBoneSpaces::WorldSpace);
            const double Jaw = Stance(T).Jaw;
            V Last = OnFace(Head, Jaw, Furrow(Bite) + V(0., 0., 5.));
            for (int I = 0; I < Steps && T > FMath::Lerp(Bite, Loose, I / double(Steps)); ++I)
            {
                const double Ends = FMath::Lerp(Bite, Loose, (I + 1.) / Steps), Age = T - FMath::Min(T, Ends);
                const V P = OnFace(Head, Jaw, Furrow(FMath::Min(T, Ends)) + V(-1.6, Torn.FRandRange(-.9f, .9f), 0.));
                Fork(Fire, Last, P, Eye, 3.4 * exp(-1.1 * Age), 60 + I * 7 + Seed(Age < .12 ? 20. : 7.));
                Glows.Glow((Last + P) * .5, ((P - Last) ^ (P - Eye)).GetSafeNormal() * (90. + 90. * exp(-3. * Age)), (P - Last) * .8, Finish(0x5d86ff, 1., 0., float(.42 * exp(-1.2 * Age))));
                Last = P;
            }
            Bright = FMath::Max(Bright, .9);
        }
        // Charge that crawls over the steel.
        const double Crawls = FMath::Max3(Beam, .9 * Swell(T, 12.5, 12.55, 12.8, 13.3), Slide(15.65, 16.1, T) * (T < Break ? 1. : 0.));
        if (Crawls > .02)
        {
            FRandomStream Skip(Seed(24.));
            for (int I = 0; I < 6; ++I)
            {
                const double A = Skip.FRandRange(24.f, 110.f), B = A + Skip.FRandRange(18.f, 48.f);
                const V Off(Skip.FRandRange(-9.f, 9.f), Skip.FRandRange(-9.f, 9.f), 0.);
                Fork(Fire, Sword.TransformPosition(Up * A + Off), Sword.TransformPosition(Up * B - Off), Eye, .34, Skip.RandRange(1, 9000));
            }
            const V Sight = (Mid - Eye).GetSafeNormal(), Axis = Sword.GetUnitAxis(EAxis::Z), Wide = (Axis ^ Sight).GetSafeNormal();
            Glows.Glow(Sword.TransformPosition(Up * 92.) - Sight * 6., Wide * 34., Axis * 96., Finish(0x79a9ff, 1., 0., float(.6 * Crawls)));
            Bright = FMath::Max(Bright, Crawls);
        }
        // One stroke that was meant for the hero, met and sent away.
        const double Met = Swell(T, 12.5, 12.52, 12.58, 12.78);
        if (Met > .02)
        {
            const V At = Steel(Act(FMath::Min(T, 12.6))).TransformPosition(Up * 126.);
            Fork(Fire, V(1500., -1200., 3200.), At, Eye, 6., Seed(16.));
            Fork(Fire, At, V(700., -1900., 500.), Eye, 4., Seed(16.) + 3);
            const V Sight = (At - Eye).GetSafeNormal(), Wide = (Up ^ Sight).GetSafeNormal(), Tall = Sight ^ Wide;
            Glows.Glow(At, Wide * 190., Tall * 190., Finish(0xa9c8ff, 1., 0., float(1.3 * Met)));
            Bright = FMath::Max(Bright, Met);
        }
        // The whole sky runs into the blade.
        for (double At : {15.62, 16.16, 16.44})
        {
            const double Now = T >= At && T < Hold + .1 ? exp(-(T - At) * 5.) : 0.;
            if (Now < .06)
                continue;
            const V Point = Sword.TransformPosition(Up * (Long - 4.));
            FRandomStream Skip(int(At * 100.) + int((T - At) * 18.));
            // The last stretch is finer than the long way down from the clouds.
            for (int I = 0; I < 3; ++I)
            {
                const V Near = Point + V(Skip.FRandRange(-60.f, 190.f), Skip.FRandRange(-170.f, 170.f), 330.);
                Fork(Fire, Near, Point, Eye, 1.3 - .3 * I, Skip.RandRange(1, 9000));
                Fork(Fire, Near + V(Skip.FRandRange(200.f, 900.f), Skip.FRandRange(-700.f, 700.f), 2400.), Near, Eye, 1.6 - .3 * I, Skip.RandRange(1, 9000));
            }
            Bright = FMath::Max(Bright, Now);
        }
        // The blade goes in. For the length of two pictures nothing else moves.
        const double Bites = Swell(T, Bite - .02, Bite, Bite + .08, Bite + .35);
        if (Bites > .02)
        {
            const V At = Steel(Act(FMath::Min(T, Bite + .05))).TransformPosition(Up * (Long * .86)), Sight = (At - Eye).GetSafeNormal(), Wide = (Up ^ Sight).GetSafeNormal(), Tall = Sight ^ Wide;
            FRandomStream Skip(Seed(20.));
            for (int I = 0; I < 8; ++I)
            {
                const double A = Tau * (I + Skip.FRand()) / 8.;
                Fork(Fire, At, At + (Wide * cos(A) + Tall * sin(A)) * Skip.FRandRange(150.f, 380.f) + Sight * 60., Eye, 1.1, Skip.RandRange(1, 9000));
            }
            Glows.Glow(At, Wide * 300. + Tall * 60., Tall * 22. - Wide * 4., Finish(0xdcecff, 1., 0., float(1.2 * Bites)));
            Glows.Glow(At, Wide * 330., Tall * 330., Finish(0x86abff, 1., 0., float(1.1 * Bites)));
            Bright = FMath::Max(Bright, Bites);
        }
        const double Flash = Swell(T, Burst - .1, Burst, Burst + .06, Burst + .6);
        if (Flash > .01)
        {
            const V At(1500., 0., 500.), Sight = (At - Eye).GetSafeNormal(), Wide = (Up ^ Sight).GetSafeNormal(), Tall = Sight ^ Wide;
            Glows.Glow(At, Wide * 3600., Tall * 3600., Finish(0xdfe6ff, 1., 0., float(.8 * Flash)));
            Glows.Glow(At, Wide * 9000., Tall * 1100., Finish(0xb7c8ff, 1., 0., float(1.6 * Flash)));
        }
    }
    if (Which != INDEX_NONE && Bolts[Which].Seen && Power > .04)
    {
        const Bolt &B = Bolts[Which];
        const double Age = Reel - Seen(B.At);
        const int Again = Age < .07 ? 0 : Age < .2 ? 1 : 2;
        const bool Close = FMath::Abs(B.Foot.X) < 1000.;
        Fork(Fire, B.Foot + V(500. - 340. * Again, Close ? -260. : 1200., Close ? 2600. : 6800.), B.Foot, Eye, Close ? 5. : 20., 200 + 17 * Which + Again);
        Bright = FMath::Max(Bright, Power);
    }
    for (const Bolt &B : Bolts)
        if (!Away && B.Seen && FMath::Abs(B.Foot.X) < 1000.)
            Dust(B.Foot, B.At, 170., 150., 16, 1.1, Grit), Throw(B.Foot, B.At, 18, 480., 8.);
    Clouds.Fill(Soft);
    Soft.Apply(Cloud, CloudSkin);
    const FLinearColor Glint = Clear ? FLinearColor(2.1f, 1.15f, .95f) : FLinearColor(1.25f, 1.15f, 1.5f) + FLinearColor(1.6f, 1.9f, 2.4f) * float(Power);
    CloudSkin->SetVectorParameterValue(TEXT("Lit"), Glint);
    const V Ahead = Look.GetSafeNormal();
    CloudSkin->SetVectorParameterValue(TEXT("Sun"), FLinearColor(float(Toward.GetSafeNormal() | Right), float(Toward.GetSafeNormal() | (Ahead ^ Right)), 0.f));
    CloudSkin->SetScalarParameterValue(TEXT("BreezeSeconds"), Clock);
    CloudSkin->SetScalarParameterValue(TEXT("Detail"), 1.f);
    CloudSkin->SetScalarParameterValue(TEXT("Soft"), 110.f);
    Fire.Apply(Stroke, Stroke->GetMaterial(0));
    StrokeSkin->SetScalarParameterValue(TEXT("Power"), Bright);
    StrokeSkin->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
    Arc.Apply(Blade, Blade->GetMaterial(0));
    BladeSkin->SetScalarParameterValue(TEXT("Power"), 1.);
    Glows.Apply(Halo, Halo->GetMaterial(0));
    Rubble.Apply(Chips, Chips->GetMaterial(0));
}
} // namespace

static const Billing StormsEndBilling(TEXT("StormsEnd"), TEXT("The end of the storm"), TEXT("Something gathers over the spire."),
                                      []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<Ended, ESPMode::ThreadSafe>(); });
} // namespace Cinema

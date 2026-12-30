#include "StormsEnd.h"
#include "Algo/BinarySearch.h"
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
constexpr double Giant = 13.;
constexpr double Closes = 13.2;               // From here to the break it is seen from close by.
constexpr double Slam = 5.36, Thrown = 8.74, Fist = 13.46; // Its hand comes down, the light throws the hero, and it strikes again.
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

// A moment of the sequence as the player's own hero has it: where the feet are, where
// each boot stands, and the sword in the hands.
struct Pictured
{
    V Feet, Boots[2];
    FTransform Sword;
};

// When a boot comes down, and which.
struct Tread
{
    double At;
    bool Rear;
};
constexpr Tread Treads[] = {{.55, false}, {1.62, true}, {1.95, false}, {3.75, true}, {4.35, false}, {5.62, true}, {5.86, false}, {7.62, true}, {8.2, false}, {10.9, true},
                            {11.3, false}, {11.62, true}, {11.93, false}, {12.23, true}, {12.52, false}, {12.8, true}, {13.07, false}, {13.33, true}, {13.56, false},
                            {14.1, true}, {14.36, false}, {14.61, true}, {14.85, false}, {15.06, true}, {Stab - .03, false}, {Stab, true},
                            {25., true}, {25.35, false}, {26.17, true}, {26.67, false}, {27.21, true}, {27.71, false}, {28.21, true}};

struct Ended final : Film
{
    Meadow::Outfit Armed;
    const Meadow::Physique *Build = nullptr;
    double Taller = 0., Broad = 1.;
    Script Lines{{{TEXT("Rise"), Seen(Rise)}, {TEXT("Slam"), Seen(Slam)}, {TEXT("Drive"), Seen(Drive)}, {TEXT("Thrown"), Seen(Thrown)}, {TEXT("Knee"), Seen(Knee)},
                  {TEXT("Run"), Seen(Run)}, {TEXT("Climb"), Seen(Climb)}, {TEXT("Fist"), Seen(Fist)}, {TEXT("Leap"), Seen(Leap)}, {TEXT("Bite"), Seen(Bite)},
                  {TEXT("Strike"), Seen(Strike)}, {TEXT("Stab"), Seen(Stab)}, {TEXT("Break"), Seen(Break)}, {TEXT("Burst"), Seen(Burst)}, {TEXT("Quiet"), Seen(Quiet)},
                  {TEXT("Beyond"), Seen(Beyond)}, {TEXT("Rest"), Seen(Rest)}}};
    Trek Trail;
    TArray<Pictured> Pictures; // Over the whole sequence, for whatever looks back at it.
    static constexpr double PerSecond = 240.;

    Mesh Spire{true}, Towers{false}, Dome{false}, Heavens{false}, Rings{false}, Suns{false}, Shards{false}, Isles{false}, Lights{false};
    UProceduralMeshComponent *Storm = nullptr, *Violet = nullptr, *Wreath = nullptr, *PaleSun = nullptr, *Drift = nullptr, *Rocks = nullptr, *Cloud = nullptr, *Rain = nullptr, *Stroke = nullptr, *Halo = nullptr, *Chips = nullptr, *Blade = nullptr;
    UMaterialInstanceDynamic *StormSkin = nullptr, *StrokeSkin = nullptr, *BladeSkin = nullptr, *GiantSkin = nullptr, *SmallSkin = nullptr;
    UMaterialInstanceDynamic *CloudSkin = nullptr;
    UPoseableMeshComponent *Whole = nullptr, *Part = nullptr;
    V Spark = V::ZeroVector; // A light that runs through the body of the storm, and how bright it is.
    double Sparks = 0.;
    UPointLightComponent *Edge = nullptr, *Core = nullptr, *Hit = nullptr;

    double Since = 0.; // Seconds of the film as it was written, or of the wait for it.
    // A moment of the story in seconds of the sequence.
    double When(double T) const { return Lines.Now(Seen(T)); }
    const TCHAR *Sequence() const override { return TEXT("/Game/Scenes/S_StormsEnd.S_StormsEnd"); }
    bool Cue(const TMap<FName, double> &Marks, const Trek &Walked) override
    {
        Trail = Walked;
        if (!Lines.Read(Marks))
            return false;
        Said[0] = {Lines.Now(.4), When(.3), TEXT("Nothing has ever hurt the Undying Storm.")};
        Said[1] = {When(Rise) + .8, When(5.15), TEXT("Now it knows that something can.")};
        Said[2] = {When(Quiet) + .9, When(26.3), TEXT("For the first time, the sky is quiet.")};
        return true;
    }
    double Length() const override { return When(Rest); }
    const TCHAR *Title() const override { return TEXT("STORM'S END"); }
    double TitleAt() const override { return When(Beyond + 1.5); }
    Caption Said[3] = {};
    TConstArrayView<Caption> Captions() const override { return Said; }
    void Cast(const Role &Who) override
    {
        Armed = Who.Now;
        Armed.Weapon = Stormbreaker();
        Build = &Meadow::Build(Who.Now.Body);
        const Measure Size(Who.Now.Body);
        Taller = Size.Taller;
        Broad = Size.Broad;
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
    TArray<V> Bitten; // Where the blade is held on its way down.
    static constexpr double Deep = 46.; // How much of the blade is in.
    static constexpr int Rungs = 186;
    V Held(const TArray<V> &Row, double T) const
    {
        const double At = FMath::Clamp((T - Bite) / (Loose - Bite), 0., 1.) * (Row.Num() - 1);
        return FMath::Lerp(Row[int(At)], Row[FMath::Min(int(At) + 1, Row.Num() - 1)], At - int(At));
    }
    // The hands, for the first body: the hilt across, ahead and up, then how far the
    // blade has swung and turned.
    static TStaticArray<double, 5> Swung(double T)
    {
        static constexpr Beat<5> Fight[] = {
            {0., {-10, 6, 236, -100, 8}}, {.34, {-10, 0, 238, -116, 10}}, {.47, {-6, 50, 214, -22, -4}}, {.57, {4, 88, 146, 78, -26}}, {.68, {16, 74, 104, 124, -48}},
            {1.05, {16, 60, 108, 120, -50}}, {1.6, {-20, 44, 128, 60, -12}}, {2.2, {-22, 40, 138, 40, -8}}, {3.2, {-24, 38, 142, 33, -8}}, {5.3, {-22, 40, 138, 38, -8}},
            {5.55, {-16, 46, 118, 58, -12}}, {6.1, {-16, 48, 126, 30, -6}}, {6.3, {-14, 50, 128, 20, -4}}};
        static constexpr Beat<5> Brace[] = {
            {6.3, {-14, 50, 128, 20, -4}}, {6.62, {-8, 56, 126, 6, 0}}, {6.76, {-4, 34, 132, -16, 2}}, {7.1, {-6, 48, 128, 0, 0}}, {7.42, {-10, 32, 134, -14, 5}},
            {7.64, {-10, 24, 132, -21, 6}}, {8.0, {-8, 40, 128, -7, 2}}, {8.3, {-4, 60, 130, 9, -2}}, {8.6, {-5, 56, 130, 5, 0}}, {8.74, {-14, 24, 156, -42, 12}},
            {9., {-34, 14, 170, -74, 18}}};
        static constexpr Beat<5> Low[] = {
            {Knee, {-8, 48, 124, 160, 0}}, {10.5, {-8, 48, 124, 160, 0}}, {10.95, {-20, 44, 120, 128, -8}}, {Run, {-38, 10, 112, 206, -14}}};
        static constexpr Beat<5> Charge[] = {
            {Run, {-38, 10, 112, 206, -14}}, {11.45, {-42, -6, 104, 234, -20}}, {12.2, {-42, -8, 104, 236, -19}}, {12.38, {-40, 0, 100, 214, -20}}, {12.53, {-8, 74, 126, 92, -14}},
            {12.66, {12, 66, 172, 24, -34}}, {12.85, {10, 42, 196, -28, -28}}, {13.2, {-16, 28, 182, -58, -10}}, {13.46, {-30, 10, 140, -20, -14}}, {13.75, {-40, -4, 112, 196, -18}},
            {14.1, {-42, -8, 106, 232, -20}}, {14.55, {-42, -9, 105, 238, -20}}, {14.96, {-42, -12, 98, 240, -22}}, {15.14, {-34, 40, 118, 128, -14}}, {15.32, {-18, 56, 190, 40, -8}},
            {15.65, {-14, 34, 218, -36, -4}}, {16.1, {-14, 8, 232, -92, -4}}, {Hold, {-14, -8, 236, -124, -4}}, {17., {-14, -13, 236, -136, -4}}};
        static constexpr Beat<5> Fall[] = {
            {17., {-14, -13, 236, -136, -4}}, {17.08, {-12, 2, 242, -112, -4}}, {17.2, {-8, 60, 222, 0, 0}}, {Bite, {-6, 90, 184, 64, 0}}, {17.48, {-6, 92, 176, 68, 0}},
            {17.64, {-6, 66, 214, 58, 0}}, {17.8, {-6, 44, 238, 50, 0}}, {18.06, {-6, 40, 240, 48, 4}}, {18.2, {-6, 60, 224, 57, 2}}, {18.36, {-6, 62, 220, 58, 0}},
            {18.54, {-6, 40, 240, 48, -4}}, {Loose, {-6, 48, 236, 44, 0}}, {19., {-8, 24, 240, -24, 0}}, {19.15, {-6, 62, 212, 34, 0}}, {Stab, {-6, 78, 112, 124, 0}},
            {19.46, {-6, 70, 98, 136, 0}}, {19.95, {-6, 66, 110, 141, 0}}, {Break, {-6, 66, 112, 140, 0}}};
        static constexpr Beat<5> Last[] = {
            {Break, {-8, 52, 122, 158, 0}}, {24.45, {-8, 52, 122, 158, 0}}, {25.15, {-20, 46, 112, 142, -4}}, {25.95, {-34, 34, 106, 128, -8}}, {28.95, {-38, 32, 106, 126, -8}},
            {29.4, {-32, 44, 118, 88, -8}}, {30., {-26, 26, 158, -46, 6}}, {30.35, {-27, 24, 154, -58, 7}}};
        using Row = TConstArrayView<Beat<5>>;
        return Flow<5>(T < Drive ? Row(Fight) : T < Knee ? Row(Brace) : T < Run ? Row(Low) : T < Cut ? Row(Charge) : T < Break ? Row(Fall) : Row(Last), T);
    }
    // The sword stands in the stone here, and holds up whoever holds it.
    double Planted() const { return 103. + 1.5 * Taller; }
    static FQuat Stuck() { return FRotator(-158., 0., 0.).Quaternion(); }

    // The sword in both hands. The sequence has the body, and this follows it, because
    // the arms differ from hero to hero. Out is up the blade.
    FTransform Steel(double T, const Actor &H) const
    {
        const auto Key = Swung(FMath::Max(T, 0.));
        double Aside = Key[0], Ahead = Key[1], High = Key[2], Swing = Key[3], Yaw = Key[4];
        const double Clock = T < 0. ? -T : Seen(T);
        double Planting = 0.;
        V Mark(0., 5., Planted());
        if (T < 0.)
        {
            // Waiting on the spire with the guard up.
            Aside = -22. + 1.2 * sin(Clock * .7), Ahead = 40., High = 138. + 1.4 * sin(Clock * 1.8);
            Swing = 40. + 2. * sin(Clock * .9), Yaw = -8.;
        }
        else if (T >= Drive && T < Knee)
        {
            const double Shake = Shaken(T);
            Aside += .8 * Shake, High += .9 * sin(Clock * 53.), Swing += 1.6 * Shake;
        }
        else if (T >= Knee && T < Run)
            Planting = 1. - Ease(T, 10.62, 10.95), Mark.X = -640. + 47. + 2. * sin(Clock * 2.7);
        else if (T >= Break)
            Planting = 1. - Ease(T, 24.55, 25.1), Mark.X = 740. + 51.;
        const V Hips(-H.Sway.Y, H.Sway.X - 4., H.Sway.Z - 50. * H.Kneel);
        const V Hand = H.Feet + H.Facing().RotateVector(Hips + Build->Hand(V(Aside, Ahead, High), true));
        const FQuat Turn = H.Facing() * FRotator(0., Yaw, Swing).Quaternion();
        return FTransform(FQuat::Slerp(Turn, Stuck(), Planting), FMath::Lerp(Hand, Mark, Planting));
    }
    // Rain in the picture, from none to a downpour.
    static double Raining(double T, bool Away)
    {
        return Away || T < Break ? .85 : T < Quiet ? .8 * (1. - Slide(Burst, Burst + .3, T)) : 0.;
    }
    // The arms tremble while they hold back the light.
    static double Shaken(double T) { return T > 6.7 && T < 8.7 ? sin(Seen(T) * 61.) * (.6 + .4 * sin(Seen(T) * 17.)) : 0.; }
    V Buried(const FTransform &Sword) const { return Sword.TransformPosition(Up * (Armed.Weapon.BladeEnd() - Deep)); }
    // Between the bite and the chin the hero hangs from the blade, and the blade is in
    // the face of the storm. Longer or shorter arms meet it on the way there.
    V Hung(double T, const Actor &H) const
    {
        if (!Bitten.Num() || !Trail.Hero || T < Cut || T >= Stab)
            return V::ZeroVector;
        const auto Miss = [&](double At, const Actor &Then) { return Held(Bitten, At) - Buried(Steel(At, Then)); };
        if (T < Bite)
            return Miss(Bite, Trail.Hero(When(Bite))) * FMath::Square((T - Cut) / (Bite - Cut));
        if (T < Loose)
            return Miss(T, H);
        constexpr double Last = Loose - .001;
        return Miss(Last, Trail.Hero(When(Last))) * (1. - Ease(T, Loose, Stab));
    }
    // Both hands on the sword, wherever the sequence has the body.
    void Grasp(double T, Actor &H) const
    {
        H.Feet += Hung(T, H);
        const FTransform Sword = Steel(T, H);
        H.Give = H.Reach = T < 0. ? 1. : 1. - .92 * (Ease(T, 25.55, 26.85) - Ease(T, 28.85, 29.55));
        H.Hilt = Sword.GetLocation();
        H.Steel = Sword.GetRotation();
        H.Palm = Sword.TransformPosition(Up * -Meadow::GreatswordSpacing);
        H.Wrist = (H.Facing().Inverse() * H.Steel).Rotator();
    }
    void Picture()
    {
        Pictures.Reset();
        if (!Trail.Hero)
            return;
        for (int I = 0; I <= FMath::CeilToInt((Length() + 1.) * PerSecond); ++I)
        {
            const double Now = I / PerSecond;
            Actor Then = Trail.Hero(Now);
            Grasp(Story(Lines.Story(Now)), Then);
            const auto Boot = [&](const V &Ankle, double Ahead, const V &Mark) { return Then.Feet + Then.Facing().RotateVector(V(Ankle.X, Ahead, 0.) + Mark); };
            Pictures.Add({Then.Feet, {Boot(Build->LeadAnkle, 28., Then.Lead), Boot(Build->RearAnkle, -34., Then.Rear)}, FTransform(Then.Steel, Then.Hilt)});
        }
    }
    Pictured Back(double T) const
    {
        if (!Pictures.Num())
            return {};
        const double At = FMath::Clamp(When(T) * PerSecond, 0., Pictures.Num() - 1.);
        const int I = FMath::Min(int(At), Pictures.Num() - 2);
        const Pictured &A = Pictures[I], &B = Pictures[I + 1];
        const double U = At - I;
        // Never across a cut, where the hero is somewhere else.
        if ((B.Feet - A.Feet).Size() > 60.)
            return U < 1. ? A : B;
        Pictured Out{FMath::Lerp(A.Feet, B.Feet, U), {FMath::Lerp(A.Boots[0], B.Boots[0], U), FMath::Lerp(A.Boots[1], B.Boots[1], U)}, A.Sword};
        Out.Sword.Blend(A.Sword, B.Sword, U);
        return Out;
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
    void Dress(double Now, Shot &Out) override;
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
    const Finish Stone(Meadow::Grain::Stone, 0x6b6472), Dark(Meadow::Grain::Stone, 0x3b3650), Trim(Meadow::Grain::Bronze, 0xb98448);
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
    StormsEndCues Heard;
    for (const Bolt &B : Bolts)
        Heard.Bolts.Add(When(B.At));
    for (const Tread &Step : Treads)
        Heard.Steps.Add(When(Step.At));
    Heard.Blow = When(.5), Heard.Rise = When(Rise), Heard.Slam = When(5.36), Heard.Beam = When(6.72), Heard.Thrown = When(8.74), Heard.Knee = When(Knee), Heard.Run = When(Run), Heard.Parry = When(12.53), Heard.Fist = When(13.46), Heard.Heave = When(15.1);
    Heard.Leap = When(Leap), Heard.Hold = When(Hold + .06), Heard.Cut = When(Bite), Heard.Catch = When(18.2), Heard.Loose = When(Loose), Heard.Stab = When(Stab), Heard.Break = When(Burst), Heard.Quiet = When(Quiet), Heard.Beyond = When(Beyond);
    StormsEndScore(Sound, Length() + 4.2, Heard);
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
    Cloud->SetMaterial(0, CloudSkin);
    for (auto *Piece : {Cloud, Rain, Halo, Stroke, Blade, Wreath, PaleSun, Violet})
        Piece->SetVisibleInRayTracing(false);
    const auto Form = Bestiary::Identify(TEXT("The Undying Storm"), TEXT(""), true, 10);
    Whole = Stage.Creature(Form);
    Part = Stage.Creature(Form);
    if (!Whole || !Part)
        return;
    GiantSkin = ::Cast<UMaterialInstanceDynamic>(Whole->GetMaterial(0));
    SmallSkin = ::Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0));
    Edge = Stage.Lamp(V::ZeroVector, 900., FLinearColor(.45f, .75f, 1.f), false);
    Core = Stage.Lamp(V::ZeroVector, 5200., FLinearColor(.62f, .7f, 1.f), false);
    Core->SetSourceRadius(120.f);
    Hit = Stage.Lamp(V::ZeroVector, 2600., FLinearColor(.6f, .8f, 1.f), true);
    // The storm throws itself about with the hero on it, so the way down is taken
    // from its own head.
    Bitten.Reset();
    for (int I = 0; I <= Rungs; ++I)
    {
        const double T = FMath::Lerp(Bite, Loose, I / double(Rungs));
        const Bestiary::Whirl How = Reels(T);
        Bestiary::Loom(Whole, How);
        Bitten.Add(OnFace(Whole->GetBoneTransformByName(TEXT("Head"), EBoneSpaces::WorldSpace), How.Jaw, Furrow(T)));
    }
    Picture();
}

void Ended::Dress(double Now, Shot &Out)
{
    if (!Whole || !Part)
        return;
    const bool Away = Now < 0.;
    const double Clock = Away ? -Now : Lines.Story(Now), T = Away ? 0. : Story(Clock);
    const bool Clear = !Away && T >= Burst + .12;
    Actor &Hero = Out.Hero;
    Lens &Cam = Out.Camera;
    Mood &Light = Out.Light;
    Hero.Gear = &Armed;
    Hero.Gale = Away || T < Break ? 1.5 : .35;
    Grasp(Away ? Now : T, Hero);
    // The cameras were set up for the first body: how much of a taller head the eye and
    // the target of each view take.
    if (constexpr double Rises[][2] = {{0., .5}, {0., 0.}, {.4, .5}, {1., .9}, {0., .4}, {.5, .5}, {0., 0.}, {0., 0.}, {1., 1.}, {0., 0.}}; !Away && Out.Cut >= 1 && Out.Cut <= UE_ARRAY_COUNT(Rises))
        Cam.Eye.Z += Rises[Out.Cut - 1][0] * Taller, Cam.Target.Z += Rises[Out.Cut - 1][1] * Taller;
    if (!Away && Out.Cut == 2)
        Cam.Eye.Y += 235. * (Broad - 1.);

    double Power = 0., Yaw = 20.;
    int Which = INDEX_NONE;
    if (!Clear && !Gentle)
        for (int I = 0; I < UE_ARRAY_COUNT(Bolts); ++I)
        {
            const double P = Away ? .7 * Glare(Bolts[I], FMath::Fmod(Clock, 25.)) : Glare(Bolts[I], Clock);
            if (P > Power)
                Power = P, Yaw = Bolts[I].Yaw, Which = I;
        }
    // The beam and the cut burn on by themselves.
    const double Beam = Away ? 0. : Swell(T, 6.7, 6.76, 8.66, 8.78);
    const double Wound = Away || T < Cut ? 0. : Slide(Bite, Bite + .2, T) * (1. - Slide(Burst + 1.3, Burst + 2.2, T));
    const double Flash = Away || Gentle ? 0. : Swell(T, Burst - .1, Burst, Burst + .06, Burst + .75);
    const FTransform Sword = FTransform(Hero.Steel, Hero.Hilt);
    const V Mid = Sword.TransformPosition(Up * 92.);

    // Lightning comes from behind the storm, over the light that the sequence has.
    const V Bolted = FRotator(0., Yaw, 0.).RotateVector(V(1., 0., .5)).GetSafeNormal();
    if (Power > .06 && (Away || T < Climb || T >= Break))
    {
        const FRotator Down = (-V(Bolted.X, Bolted.Y, .62)).Rotation();
        Light.SunYaw = Down.Yaw;
        Light.SunPitch = Down.Pitch;
    }
    Light.Sun += 13. * Power;
    Light.SunTint = FMath::Lerp(Light.SunTint, FLinearColor(.72f, .83f, 1.f), float(FMath::Min(1., Power * 4.)));
    Light.Sky += 3. * Power + (Clear ? 7. : 5.) * Flash;
    Light.Air *= float(1. + 2.2 * Power);
    Light.Rim += 3.5 * Power;
    Light.Bloom += .25 * Power + 1.2 * Flash;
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

    Since = Clock;
    Weather(T, Out, Raining(T, Away), Power, Which, Away);
}

void Ended::Weather(double T, const Shot &Out, double Gain, double Power, int Which, bool Away)
{
    const bool Clear = !Away && T >= Burst + .12;
    const V Eye = Out.Camera.Eye, Look = Out.Camera.Target - Eye;
    const double Clock = Away ? 1000. + Since : Since;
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
        Clouds.Lamp = FTransform(Out.Hero.Steel, Out.Hero.Hilt).TransformPosition(Up * Armed.Weapon.BladeEnd()) + V(120., 0., 0.);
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
        const double Age = Since - Seen(At);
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
        const double Age = Since - Seen(At);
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
                    Throw(Back(At).Sword.TransformPosition(Up * (Armed.Weapon.BladeEnd() - Deep - 14.)), At, Count, Wild, Size);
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
                const V Foot(Back(Born).Feet.X + (Side ? 30. : -44.), Side ? -20. : 22., 6.);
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
                    const V P = Back(FMath::Lerp(13.72, 15.06, U)).Feet + V(Late * 60. - 30., 150. * Side, -46. - 34. * Late + 10. * sin(5. * T + Key) - 36. * FMath::Abs(Side));
                    Clouds.Add(P, 62. + 58. * Late, Mist * Shone * float(.7 + .7 * Late), .34 * FMath::Min(1., 6. * U * (1. - U)) * (1. - Slide(15.4, 16.2, T)) * Slide(Climb, 13.7, T), Key, Key + .8 * T, Gust * (.5 + .5 * Late));
                }
            // Each boot goes in, and throws it up.
            for (const Tread &Step : Treads)
                {
                    const double Age = T - Step.At;
                    if (Step.At < 13.7 || Step.At > 15.12 || Age <= 0. || Age > .75)
                        continue;
                    const V Print = Back(Step.At).Boots[Step.Rear];
                    FRandomStream One(int(Step.At * 100.));
                    for (int I = 0; I < 14; ++I)
                    {
                        const double A = Tau * One.FRand(), Late = One.FRand(), Go = 1. - exp(-5. * Age), Key = One.FRand() * 9.;
                        const V At = Print + V(cos(A) * 95. * Go * (.4 + Late) - 330. * Age * Age - 40. * Age, sin(A) * 95. * Go * (.4 + Late), -6. + 78. * Go * Late - 30. * Age);
                        Clouds.Add(At, 15. + 62. * Go * (.5 + Late), (Mist * 1.5f + FLinearColor(.28f, .45f, 1.f) * float(1.3 * exp(-Age * 9.))) * Shone, .72 * Slide(0., .05, Age) * FMath::Square(1. - Age / .75), Key, A, Gust * (1.4 * Age));
                    }
                }
            // The point cuts a furrow that rolls open.
            for (int I = 0; I < 46; ++I)
            {
                const double Born = 13.86 + 1.25 * (I + Pick.FRand()) / 46., Age = T - Born, Late = Pick.FRand(), Key = Pick.FRand() * 9.;
                if (Age <= 0. || Age > .7)
                    continue;
                const V At = Back(Born).Sword.TransformPosition(Up * (Armed.Weapon.BladeEnd() - 26. * Late));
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
                const V At = Back(Born).Sword.TransformPosition(Up * (Armed.Weapon.BladeEnd() * (.6 + .5 * Late)));
                const double Go = 1. - exp(-5. * Age), S = I % 2 ? 1. : -1.;
                Clouds.Add(At + V(-190. * Go * Side + 60., S * 330. * Go * (.3 + Late), 260. * Age), 24. + 130. * Go * (.5 + .5 * Late), Mist * .9f * Shone + FLinearColor(.3f, .55f, 1.5f) * float(1.2 * exp(-Age * 8.)), .75 * Slide(0., .03, Age) * FMath::Square(1. - Age / .6), Key, Key, V(-.4, S, 1.4) * (.9 * Go));
            }
        }

        const FTransform Sword = FTransform(Out.Hero.Steel, Out.Hero.Hilt);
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
            const V From = Scrape ? V(Back(Born).Feet.X + (I % 2 ? 40. : -52.), I % 2 ? -21. : 21., 3.) : Drags ? Back(Born).Sword.TransformPosition(Up * Armed.Weapon.BladeEnd()) : Back(12.53).Sword.TransformPosition(Up * 120.);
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
            constexpr int Steps = 24;
            V Last;
            for (int I = 0; I <= Steps; ++I)
            {
                const double U = I / double(Steps);
                const FTransform Was = Back(T - Tail * (1. - U)).Sword;
                const V Tip = Was.TransformPosition(Up * (Long - 2.)), Keen = Tip - Was.TransformPosition(Up * (Long * .45));
                const double Fast = I ? FMath::Clamp((Tip - Last).Size() * Steps / Tail / 2600., 0., 1.) : 0.;
                Arc.TrailRow(Tip, Keen * (.3 + .7 * U), float(1.3 * Charge * U * U * Fast), !I);
                Last = Tip;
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
            const V At = Back(FMath::Min(T, 12.6)).Sword.TransformPosition(Up * 126.);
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
            const V At = Back(FMath::Min(T, Bite + .05)).Sword.TransformPosition(Up * (Long * .86)), Sight = (At - Eye).GetSafeNormal(), Wide = (Up ^ Sight).GetSafeNormal(), Tall = Sight ^ Wide;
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
        const double Age = Since - Seen(B.At);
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

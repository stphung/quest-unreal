#include "Cinema.h"
#include "Async/ParallelFor.h"
#include "Bestiary.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "OpenSea.h"
#include "ProceduralMeshComponent.h"
#include "Scenery.h"
#include "Tackle.h"

// The Storm Leviathan is landed, after ten times that it got away. A skiff in a
// storm, a line that holds, one leap right over the hero's head, and then a
// still morning with a hand on its brow. The creature is the one of the
// encounters in Leviathan.cpp, and so are the skiff and the sea.
namespace Cinema
{
namespace
{
constexpr double Tau = UE_DOUBLE_PI * 2.;
const V Up(0., 0., 1.);

// Where each view begins. Yield is when the fight goes out of it.
constexpr double Close = 4.8, Below = 8.4, Listen = 11.55, Breach = 14.25, Under = 16.5, Fall = 18.5;
constexpr double Haul = 21., Yield = 24.3, Calm = 27.5, Touch = 30.3, Wide = 33.55, Rest = 38.4;
// The creature is about twenty-six meters long.
constexpr double Scale = 7.;
// It leaves the water this far from the skiff and dives as far behind it.
constexpr double Span = 1950., Peak = 1290., Over = 12.5, Pace = 1222.;

// Where the hand comes to rest on its brow.
const V Palm(30., 161., 112.);

// From zero at A to one at B, whichever of them is larger.
double Slide(double A, double B, double X)
{
    return FMath::SmoothStep(0., 1., (X - A) / (B - A));
}

struct Flash
{
    double At, Power, Yaw, Seen; // Seen is one when the stroke itself is in the picture.
};
constexpr Flash Flashes[] = {{.75, .55, 118., 1.}, {2.75, 1., 62., 1.}, {6.1, .85, 40., 0.}, {9.3, .35, 200., 0.},
                             {Breach + .4, 1.05, 70., 1.}, {Under - .35, .5, 112., 0.}, {Under + .6, .8, 5., 1.}, {Fall + .7, .8, 205., 1.},
                             {Haul + 1.1, 1., 158., 1.}, {Yield - .5, .7, 118., 0.}, {Fall + 1.4, .75, 212., 0.}};

double Glare(const Flash &F, double T)
{
    const double Age = T - F.At;
    if (Age < 0. || Age > 1.5)
        return 0.;
    // Several strokes run down the same way, one after another. The sky never
    // goes dark between them, so that it flares and does not blink.
    const double Strokes = FMath::Max3(exp(-Age * 15.), .85 * exp(-FMath::Square((Age - .17) / .05)), .6 * exp(-FMath::Max(0., Age - .3) * 6.) * (Age > .3 ? 1. : 0.));
    return F.Power * (.42 * Strokes + .58 * exp(-Age * 2.7)) * (1. - FMath::SmoothStep(1., 1.5, Age));
}

// One number over time, that eases from each mark to the next.
struct Mark
{
    double At, Value;
};
double Track(TConstArrayView<Mark> Marks, double T)
{
    int I = 0;
    while (I < Marks.Num() && Marks[I].At <= T)
        ++I;
    if (I == 0)
        return Marks[0].Value;
    if (I == Marks.Num())
        return Marks.Last().Value;
    return FMath::Lerp(Marks[I - 1].Value, Marks[I].Value, Ease(T, Marks[I - 1].At, Marks[I].At));
}
// Who is winning the line. At one the hero has thrown everything back against
// it, and at minus one it drags the hero toward the bow.
constexpr Mark Struggle[] = {
    {0., 0.}, {.62, -.1}, {.95, -.7}, {1.12, -.64}, {2.1, .84}, {2.42, .7},
    {2.8, -.9}, {3.12, -.82}, {4.03, .85}, {4.54, .7},
    {5.16, -1.}, {5.5, -.86}, {6.43, .96}, {6.75, .82},
    {7.04, -.95}, {7.35, -.75}, {8.32, .4}, {8.54, -.5}, {9., -.4},
    {9.78, .63}, {10.54, .08}, {11.7, .18}, {12.95, -.08}, {14.1, -.18},
    {15.48, .43}, {16.8, .48}, {17.9, .6}, {18.9, .08}, {19.58, -.04},
    {19.87, -1.}, {20.14, -.9}, {21.12, .8}, {21.5, .68},
    {21.92, -1.}, {22.19, -.88}, {23.25, 1.}, {23.63, .83}, {24.1, .68},
    {24.63, -.94}, {25.04, -.86}, {26.37, 1.}, {26.74, .93}, {27.5, .55}};

// When the ratchet holds, the lever comes forward without paying out chain.
// When the brake slips the weight goes the other way, throwing sparks.
double Slip(double T)
{
    return Swell(T, .67, .81, .94, 1.24) + Swell(T, 2.46, 2.65, 2.8, 3.09)
         + Swell(T, 4.78, 5., 5.17, 5.49) + Swell(T, 6.83, 7., 7.14, 7.4)
         + Swell(T, 19.55, 19.72, 19.93, 20.24) + Swell(T, 21.58, 21.76, 21.95, 22.26)
         + Swell(T, 24.17, 24.42, 24.62, 24.98);
}
double Payout(double T)
{
    double Length = 0.;
    for (int I = 1; I < UE_ARRAY_COUNT(Struggle) && Struggle[I - 1].At < T; ++I)
    {
        const Mark A = Struggle[I - 1], B = Struggle[I];
        const double Change = B.Value - A.Value;
        const double Travel = Change > 0. ? -16. * Change : B.Value < -.5 ? -95. * Change : 0.;
        Length += Travel * Ease(T, A.At, B.At);
    }
    return Length + 1600. * Ease(T, Breach, Fall + .6);
}
// The hull weathercocks under tension. On the breach it swings round with
// the pull instead of jumping half a turn in the cut to the last haul.
double Bearing(double T)
{
    static constexpr Mark Turn[] = {{0., 106.}, {2.8, 75.}, {5.4, 39.}, {8.55, 17.}, {11.7, 2.},
                                    {14.9, 0.}, {16.9, 17.}, {18.95, 117.}, {20.9, 180.}};
    return Track(Turn, T);
}
double Tension(double T)
{
    return Ease(T, .45, .86) * (1. - Ease(T, 9.24, 10.22))
         + .09 * Swell(T, Breach, Breach + .6, Fall + .6, Fall + 1.08)
         + Ease(T, Fall + .99, Fall + 1.27) * (1. - .8 * Ease(T, Yield + 1.8, Calm));
}
// The last two runs tow the skiff a moment after the brake slips.
double Towed(double T)
{
    static constexpr Mark Tow[] = {{Haul, 0.}, {21.9, 150.}, {22.65, 580.}, {24.55, 760.}, {25.37, 1270.}, {Calm, 1500.}};
    return T < Haul || T >= Calm ? 0. : Track(Tow, T);
}

struct Landed final : Film
{
    Mesh Hull{false}, Lit{false}, Dome{false};
    Mesh Bed{false}, Forks{false}, Wheel{false}, Handle{false}, Barb{false};
    UProceduralMeshComponent *Mount = nullptr, *Swivel = nullptr, *Drum = nullptr, *Lever = nullptr, *Hook = nullptr;
    UProceduralMeshComponent *Bow = nullptr, *Bilge = nullptr;
    Tide Storm{205., 5200., 24., .8, 9, 5}, Still{13., 1500., 70., .7, 7, 11};
    TUniquePtr<Sheet> Water;
    TArray<Spout> Spouts;
    TArray<Crown> Crowns;
    // How the hero differs from the body that the shots were first framed with:
    // the head and each shoulder in centimeters, and a step toward the creature
    // that brings a shorter arm to it.
    double Taller = 0., Broader = 0., Nearer = 0.;
    // The leap by the distance along it.
    static constexpr int Marks = 400;
    double Along[Marks + 1] = {};

    UProceduralMeshComponent *Boat = nullptr, *Glow = nullptr, *Halo = nullptr, *Sea = nullptr, *Sky = nullptr, *Mist = nullptr, *Rain = nullptr, *Stroke = nullptr;
    UMaterialInstanceDynamic *SeaSkin = nullptr, *SkySkin = nullptr, *StrokeSkin = nullptr, *Hide = nullptr, *MistSkin = nullptr;
    UPoseableMeshComponent *Beast = nullptr;
    UPointLightComponent *Lantern = nullptr, *Spark = nullptr;

    void Cast(const Role &Who) override
    {
        const Measure Size(Who.Now.Body);
        Taller = Size.Taller;
        Broader = 9.8 * (Size.Broad - 1.);
        Nearer = Size.Nearer;
    }
    double Length() const override { return Rest; }
    const TCHAR *Title() const override { return TEXT("THE STORM LEVIATHAN"); }
    double TitleAt() const override { return Wide + .9; }
    double TitleX() const override { return 1096.; }
    TConstArrayView<Caption> Captions() const override
    {
        static constexpr Caption Lines[] = {{.9, 4.07, TEXT("Ten times it has slipped away.")},
                                            {Haul + .4, Yield + 1.65, TEXT("This time, the line holds.")},
                                            {Touch - .38, Wide - .67, TEXT("The storm goes quiet under your hand.")}};
        return Lines;
    }

    static double Arc(double X) { return Peak * (1. - FMath::Square(X / Span)); }
    // Where along Y the body leaves the sea and goes back into it, and from when
    // to when it passes there, in the time of the leap.
    static constexpr double Out0 = -43., In0 = 36., Up0 = 10.23, Up1 = 11.48, Down0 = 13.5, Down1 = 14.78;
    static constexpr double Far = 5200.;
    double Run(double X) const
    {
        const double At = FMath::Clamp((Far - X) / (2. * Far), 0., 1.) * Marks;
        const int I = FMath::Min(int(At), Marks - 1);
        return FMath::Lerp(Along[I], Along[I + 1], At - I);
    }
    double Back(double S) const
    {
        int Low = 0, High = Marks;
        while (High - Low > 1)
        {
            const int Mid = (Low + High) / 2;
            (Along[Mid] < S ? Low : High) = Mid;
        }
        return Far - 2. * Far * (Low + (S - Along[Low]) / (Along[High] - Along[Low])) / Marks;
    }
    // The leap runs toward -X. T is the time of the leap itself.
    FTransform Leap(double T, double A) const
    {
        const double X = Back(Run(-Pace * (T - Over)) - A);
        const double Sway = 90. * sin(X * .0021 + 1.) + 34. * sin(A * .0033 + T * 2.2);
        const V P(X, Sway + 40., Arc(X)), Ahead = V(-1., 0., 2. * Peak * X / (Span * Span)).GetSafeNormal();
        // It rolls over as it goes, and shows its belly to the sky at the end.
        const double Roll = FMath::Lerp(-16., 34., Slide(1500., -1700., X));
        const V Lift = FQuat(Ahead, FMath::DegreesToRadians(Roll)).RotateVector(V::VectorPlaneProject(Up, Ahead).GetSafeNormal());
        return FTransform(FMatrix(-Ahead ^ Lift, -Ahead, Lift, V::ZeroVector).ToQuat(), P);
    }
    static FTransform Frame(V P, V Tail, V Lift)
    {
        Tail.Normalize();
        Lift = V::VectorPlaneProject(Lift, Tail).GetSafeNormal();
        return FTransform(FMatrix(Tail ^ Lift, Tail, Lift, V::ZeroVector).ToQuat(), P);
    }
    // How far it has given up the fight, over the last haul.
    static double Spent(double T) { return Ease(T, Haul + 1.2, Calm - .3); }
    FTransform Way(double T, double A) const
    {
        const auto Swum = [&](TFunctionRef<V(double)> At, V Lift) {
            return Frame(At(A), At(A + 20.) - At(A - 20.), Lift);
        };
        if (T < Below)
            // Behind the skiff, half out of the water.
            return Swum([&](double B) {
                const double X = -3300. + 1080. * T - B;
                const double Bob = sin(X * .0021 + 1.4);
                return V(X, 2300. + 120. * sin(X * .0017), .75 * Storm.Level(X, 2300., T) - 300. + 110. * Bob);
            }, Up + V(0., -.24, 0.));
        if (T < Breach)
            // Carry the tail clear, then dive out of sight.
            return Swum([&](double B) {
                const double X = -1900. + 1170. * (T - Below) - B;
                return V(X, 60. + 210. * sin(X * .0016 - T * .9), -560. - 560. * Ease(T, Listen - .7, Listen + .5));
            }, Up);
        if (T < Haul)
            return Leap(Flown(T), A);
        if (T < Calm)
        {
            const double Tired = Spent(T), Fight = 1. - Tired, Age = T - Haul;
            const double Near = FMath::Lerp(1180., 860., Ease(T, Haul, Calm - .6));
            return Swum([&](double B) {
                const double Tail = (B + 149. * Scale) / (300. * Scale);
                const double Rear = Fight * (170. + 90. * sin(Age * 2.5)) * Slide(.75, 0., Tail);
                const double Lash = Fight * (230. * sin(Age * 3.1 - Tail * 2.6) * (.3 + Tail)) + 60. * sin(Age * 1.1 - Tail * 3.);
                const double X = -Near - Towed(T) - (B + 149. * Scale) * .985;
                return V(X, 70. + Lash, .5 * Storm.Level(X, 0., T) + 260. * (.2 + .8 * Fight) + 1.1 * Rear - 380. * Slide(.35, 1.15, Tail));
            }, Up + V(0., .3 * Fight * sin(Age * 2.2), 0.));
        }
        // At rest with its nose by the skiff. It breathes.
        return Swum([&](double B) {
            // The neck bends toward the skiff and the fins stay clear of it.
            const double Tail = (B + 149. * Scale) / (373. * Scale), Bend = FMath::Max(0., Tail - .17), Drift = 2700. * FMath::Pow(Bend, 1.5) / (1. + 1.4 * Bend);
            return V(622. + .8 * B - .6 * Drift, 805. + .6 * B + .8 * Drift, 16. + 9. * sin(T * .9) - 120. * Slide(.5, 1., Tail));
        }, Up);
    }
    // One continuous arc, slowed as the camera passes under the belly.
    // The spray, collars and spine all use this same flight time.
    static double Flown(double T)
    {
        if (T < Under)
            return FMath::Lerp(10.1, 11.95, (T - Breach) / (Under - Breach));
        if (T < Fall)
            return FMath::Lerp(11.95, 13.25, (T - Under) / (Fall - Under));
        return 13.25 + (T - Fall);
    }
    Tide Surface(double T) const
    {
        Tide SeaState = T >= Calm ? Still : Storm;
        const double Hush = Swell(T, Below + .8, Listen + .35, Breach - .04, Breach + 1.4);
        for (auto &Wave : SeaState.Waves)
            Wave.High *= 1. - .96 * Hush;
        return SeaState;
    }

    // What the creature does to the sea.
    Ripple Stir(double T, double X, double Y, const TArray<FTransform> &Spine, const FTransform &Craft, const Tide &SurfaceNow) const
    {
        Ripple R;
        const double Now = T >= Breach && T < Haul ? Flown(T) : T;
        const auto Ring = [&](double CX, double CY, double Born, double Size) {
            const double Age = Now - Born;
            if (Age < 0.)
                return;
            const double D = FMath::Sqrt(FMath::Square(X - CX) + FMath::Square(Y - CY)), Front = 260. + 900. * Age;
            R.Lift += Size * exp(-FMath::Square((D - Front) / 260.)) * exp(-Age * .55) * FMath::Min(1., Age * 5.);
            R.Lift -= .7 * Size * exp(-FMath::Square(D / 330.)) * Swell(Age, 0., .4, .6, 1.9);
            R.Foam += .6 * Slide(Front + 130., Front - 260., D) * exp(-Age * .24) * (.55 + .45 * Slide(0., Front, D));
        };
        // While the body goes through the surface the sea stands up around it.
        const auto Collar = [&](double CX, double CY, double From, double Until, double Size) {
            const double Much = Swell(Now, From - .04, From + .25, Until - .1, Until + .55);
            if (Much <= 0.)
                return;
            const double A = atan2(Y - CY, X - CX), D = FMath::Sqrt(FMath::Square((X - CX) / 1.3) + FMath::Square(Y - CY)) * (1. + .1 * sin(5. * A + 7. * Now) + .07 * sin(11. * A - 9. * Now));
            R.Lift += Size * Much * (exp(-FMath::Square((D - 430.) / 190.)) - .55 * exp(-FMath::Square(D / 260.)));
            R.Foam += Much * (.38 + .4 * FMath::Square(sin(2.5 * A + 1.3 * Now))) * Slide(900., 330., D);
        };
        if (T >= Breach && T < Haul)
        {
            // The sea is pushed up before it breaks.
            const double D = FMath::Square(X - Span) + FMath::Square(Y - Out0);
            R.Lift += 330. * Swell(Now, 9.95, 10.3, 10.32, 11.1) * exp(-D / FMath::Square(520.));
            Ring(Span - 100., Out0, 10.08, 90.);
            Collar(Span, Out0, Up0, Up1, 120.);
            Ring(-Span, In0, 13.6, 190.);
            Collar(-Span, In0, Down0, Down1, 170.);
        }
        if (Spine.Num())
        {
            // Close to the body the water is torn up, or shows what is under it.
            double Best = 1.e9, Deep = 0.;
            double Tail = 0.;
            for (int I = 1; I < Spine.Num(); ++I)
            {
                const V A = Spine[I - 1].GetLocation(), B = Spine[I].GetLocation();
                const double DX = B.X - A.X, DY = B.Y - A.Y;
                const double U = FMath::Clamp(((X - A.X) * DX + (Y - A.Y) * DY) / FMath::Max(1., DX * DX + DY * DY), 0., 1.);
                const double D = FMath::Square(X - A.X - U * DX) + FMath::Square(Y - A.Y - U * DY);
                if (D < Best)
                    Best = D, Tail = (I - 1 + U) / (Spine.Num() - 1.), Deep = FMath::Lerp(A.Z, B.Z, U);
            }
            const double D = FMath::Sqrt(Best);
            const double Girth = Scale * (Tail < .3 ? FMath::Lerp(16., 43., Ease(Tail, 0., .22)) : FMath::Lerp(43., 6., Ease(Tail, .3, .93)) + 26. * Swell(Tail, .88, .95, .99, 1.02));
            // The fins sweep back and end in a point.
            const double Out = FMath::Clamp((D - Girth * .7) / (Scale * 62.), 0., 1.);
            const double Fins = Slide(75., -60., (FMath::Abs(Tail - .33 - .17 * Out) - .07 * (1. - Out)) * 373. * Scale) * Slide(1., .8, Out);
            if (T >= Below && T < Breach)
            {
                // Deep down, with an edge that the moving water never lets settle.
                const double Drift = 46. * sin(X * .013 + T * 1.7) * sin(Y * .011 - T * 1.3) + 30. * sin(X * .031 - T * 2.6) * sin(Y * .027 + T * 2.1);
                const double Shape = FMath::Max(Slide(170., -120., D - Girth + .6 * Drift), .95 * Fins);
                R.Shade = Shape * Ease(T, Below + .1, Below + 1.1);
                const double Beat = .55 + .45 * sin(Tail * 21. - T * 5.);
                R.Light = .26 * (.5 * Beat * exp(-FMath::Square(D / 60.)) + .4 * exp(-FMath::Square((D - Girth * .8) / 30.)) * FMath::Max(0., sin(Tail * 47. - T * 4.) * sin(Tail * 13. + 1.))) * Ease(Tail, .02, .1);
                // Two eyes.
                const V E = Spine[0].TransformPosition(V(0., 50. * Scale, 0.));
                const V Off = Spine[0].InverseTransformPosition(V(X, Y, E.Z));
                R.Light += .22 * exp(-(FMath::Square(FMath::Abs(Off.X) - 38. * Scale) + FMath::Square(Off.Y - 50. * Scale)) / 2600.);
                const double Gone = Ease(T, Listen - .8, Listen + .12);
                R.Light *= 1. - Gone;
                R.Shade *= 1. - Gone;
            }
            else if (T < Calm)
            {
                const double Skin = FMath::Abs(Deep) / (Girth + 60.);
                R.Foam += .9 * (1. - FMath::Min(1., Skin)) * exp(-FMath::Max(0., D - Girth) / 150.);
            }
            else
                R.Foam += .16 * exp(-FMath::Abs(D - Girth * .9) / 26.) * (.5 + .5 * sin(X * .03));
        }
        // The hull keeps the sea out and pushes it aside.
        const V Local = Craft.InverseTransformPosition(V(X, Y, Craft.GetLocation().Z));
        const double In = Skiff::Inside(Local);
        if (In > -160.)
        {
            const double Rough = T < Calm ? 1. - .95 * Swell(T, 9.2, Listen, Breach, Breach + .6) : .12;
            R.Foam += Rough * .8 * exp(-FMath::Max(0., -In) / 34.) * (.45 + .55 * Slide(-100., 300., Local.X));
            R.Lift -= 95. * Slide(-1., 7., In);
            // A crest that is higher than the rail is parted by the hull.
            const double Edge = Craft.TransformPosition(V(Local.X, FMath::Sign(Local.Y) * Skiff::Beam(Local.X), Skiff::Rail(Local.X) - 34.)).Z;
            const double Above = SurfaceNow.Level(X, Y, T) + FMath::Max(0., R.Lift) - Edge;
            if (Above > 0. && In < 7.)
                R.Lift -= Above * Slide(-150., -20., In), R.Foam *= 1. - .6 * Slide(-150., -20., In);
        }
        // Torn water behind it while it is towed.
        if (T >= Haul && T < Calm)
        {
            const double Behind = -Local.X - 200., Fast = .25 + .75 * FMath::Clamp((Towed(T) - Towed(T - .2)) / 110., 0., 1.);
            if (Behind > 0. && Behind < 1500.)
                R.Foam += .85 * Fast * exp(-Behind / 620.) * Slide(1.25, .7, FMath::Abs(Local.Y) / (92. + .3 * Behind)) * (.6 + .4 * sin(Local.Y * .07 + Behind * .02));
        }
        return R;
    }

    FTransform Craft(double T) const
    {
        if (T >= Calm)
        {
            FTransform F = Still.Float(V::ZeroVector, 180., 210., 90., T);
            F.AddToTranslation(Up * 2.);
            return F;
        }
        const double Now = T >= Breach && T < Haul ? Flown(T) : T;
        FTransform F = Surface(T).Float(V(-Towed(T), 0., 0.), Bearing(T), Skiff::Long * .86, Skiff::Beam(0.), T);
        // The wave from the fall lifts the bow and passes under.
        const double Hit = Now - 14.4;
        if (T >= Under && T < Haul)
        {
            const double Surge = Swell(Hit, 0., .55, .7, 1.7);
            F.AddToTranslation(Up * (150. * Surge));
            F.SetRotation(FRotator(17. * Swell(Hit, .4, 1., 1., 1.8) - 15. * Swell(Hit, 0., .4, .5, 1.), 0., 5. * Surge).Quaternion() * F.GetRotation());
        }
        // The line drags the bow down.
        const double Won = Track(Struggle, T - .06), Drag = FMath::Max(0., -Won), Back = FMath::Max(0., Won);
        const double Taut = Tension(T);
        // Toward the side that it swims on, and back when the hero wins.
        const double Yank = T < Below ? 1. : sin((T - Haul) * 3.1);
        F.SetRotation(F.GetRotation() * FRotator(-Taut * (1.6 + 4.2 * Drag - 1.8 * Back), Taut * 3.5 * Yank * Drag, Taut * Yank * (4. * Drag - 2.5 * Back)).Quaternion());
        F.AddToTranslation(Up * 5.);
        return F;
    }

    void Draft() override
    {
        double Sum = 0.;
        for (int I = 0; I <= Marks; ++I)
        {
            const double X = Far - 2. * Far * I / Marks, Step = 2. * Far / Marks;
            if (I)
                Sum += FMath::Sqrt(Step * Step + FMath::Square(Arc(X) - Arc(X + Step)));
            Along[I] = Sum;
        }
        Water = MakeUnique<Sheet>();
        Skiff::Build(Hull, Lit);
        Tackle::Step(Bed);
        Tackle::Carriage(Forks);
        Tackle::Drum(Wheel);
        Tackle::Lever(Handle);
        Tackle::Hook(Barb);
        constexpr int Round = 72, High = 40;
        Dome.Patch(Round + 1, High + 1, [&](int I, int J) -> Mesh::PatchSample {
            const double A = -Tau * I / Round, E = UE_DOUBLE_PI * (J / double(High) - .5);
            const V Out(cos(E) * cos(A), cos(E) * sin(A), sin(E));
            return {Out * SkyRadius, -Out, Finish(0xffffff)};
        });
        const auto Add = [&](V From, V Speed, double At, double Until, double Wide, double Wild, double Size, double Life, int Count) {
            Spouts.Add({From, Speed, At, Until, Wide, Wild, Size, Life, Count, 100 + Spouts.Num() * 37});
            // Where the bow is by then.
            Spouts.Last().From = Craft(At).TransformPosition(At < Haul ? From : V(-From.X, -From.Y, From.Z));
            Spouts.Last().Fine = 0.;
            Spouts.Last().Thick = .55;
        };
        // The bow hits a sea now and then.
        for (double At : {2.55, 3.5, 5.15, 6.6, 8.6})
        {
            // A thin sheet to each side, and the drops that it comes apart into.
            Add(V(300., -40., 14.), V(90., -270., 330.), At, At + .4, 60., 210., 40., 1., 110);
            Add(V(280., 60., 14.), V(60., 280., 300.), At + .04, At + .42, 50., 210., 38., 1., 90);
        }
        for (double At : {Haul + .4, Haul + 1.7})
        {
            Add(V(-300., -40., 26.), V(-50., -250., At < Haul + 1. ? 330. : 210.), At, At + .3, 60., 150., 24., 1., 130);
            Add(V(-300., 50., 26.), V(-50., 250., At < Haul + 1. ? 310. : 190.), At + .05, At + .3, 60., 150., 24., 1., 110);
        }
        // The leap out of the sea, and the fall back into it. The water stands
        // up in walls that tear, and what they are torn into flies on.
        const auto Ringed = [&](V From, V Way, double At, double Until, double Width, double Out, double Rise, int Drops, int Veils) {
            Crowns.Add({From, Way, At, Until, Width, Out, Rise, 7 + Crowns.Num() * 5, V(1., 0., 0.), 1.25});
            Spouts.Add({From, Way + Up * (Rise * 1.02), At, Until + .1, Width * 1.1, Out * 1.15, 95., 2.2, Drops, 900 + Spouts.Num() * 37, 0., .72});
            Spouts.Add({From, Way * .8 + Up * (Rise * 1.25), At + .06, Until + .3, Width * 1.2, Out * 1.5, 250., 1.9, Veils, 950 + Spouts.Num() * 37, 1., .4});
        };
        const V Rises(Span, Out0, -130.), Sinks(-Span, In0, -130.);
        Ringed(Rises, V(-420., 0., 0.), Up0 - .04, Up0 + .42, 400., 300., 980., 460, 80);
        Ringed(Rises, V(-250., 0., 0.), Up0 + .3, Up1, 390., 430., 860., 460, 90);
        Ringed(Sinks, V(-260., 0., 0.), Down0 - .02, Down0 + .45, 300., 380., 1050., 420, 70);
        Ringed(Sinks, V(-160., 0., 0.), Down0 + .3, Down0 + .9, 420., 560., 1480., 620, 130);
        Ringed(Sinks, V(-60., 0., 0.), Down1 - .4, Down1 + .12, 300., 300., 1150., 420, 80);

        StormCues Cue;
        for (const Flash &F : Flashes)
            Cue.Bolts.Add(F.At);
        Cue.Close = Close, Cue.Below = Below, Cue.Breach = Breach, Cue.Under = Under, Cue.Fall = Fall, Cue.Haul = Haul, Cue.Yield = Yield, Cue.Calm = Calm, Cue.Touch = Touch, Cue.Wide = Wide;
        // Count the teeth passing the pawl during each pull. The drum runs
        // free while the creature is in the air.
        const double Tooth = Tau * 26.6 / 26.;
        for (double At = 0.; At < Calm; At += .005)
        {
            const double Then = Payout(At), Next = Payout(At + .005);
            if ((At < Listen || At > Fall + .95) && floor(Then / Tooth) != floor(Next / Tooth))
                Cue.Ratchet.Emplace(At, FMath::Clamp(FMath::Abs(Next - Then) * 1.5, .4, 1.));
        }
        StormScore(Sound, Rest + 4.2, Cue);
    }

    void Raise(Set &Stage) override
    {
        const FTransform Here = FTransform::Identity;
        Mesh None(false);
        Boat = Stage.Put(Hull, Set::EPaint::Solid, true, Here);
        Mount = Stage.Put(Bed, Set::EPaint::Solid, true, Here);
        Swivel = Stage.Put(Forks, Set::EPaint::Solid, true, Here);
        Drum = Stage.Put(Wheel, Set::EPaint::Solid, false, Here);
        Lever = Stage.Put(Handle, Set::EPaint::Solid, true, Here);
        Hook = Stage.Put(Barb, Set::EPaint::Solid, false, Here);
        Bow = Stage.Put(None, Set::EPaint::Solid, false, Here);
        Bilge = Stage.Put(None, Set::EPaint::Solid, false, Here);
        Glow = Stage.Put(Lit, Set::EPaint::Solid, false, Here);
        Halo = Stage.Put(None, Set::EPaint::Glow, false, Here);
        Sea = Stage.Put(None, Set::EPaint::Water, false, Here);
        Sea->ClearAllMeshSections();
        Sky = Stage.Put(Dome, Set::EPaint::Heaven, false, Here);
        Mist = Stage.Put(None, Set::EPaint::Spray, false, Here);
        Rain = Stage.Put(None, Set::EPaint::Glow, false, Here);
        Stroke = Stage.Put(None, Set::EPaint::Trail, false, Here);
        SeaSkin = Stage.Skin(Sea);
        SkySkin = Stage.Skin(Sky);
        MistSkin = Stage.Skin(Mist);
        StrokeSkin = Stage.Skin(Stroke);
        // All of a stroke is there at once.
        StrokeSkin->SetScalarParameterValue(TEXT("Reach"), 1000.f);
        for (auto *Part : {Mist, Rain, Halo, Stroke})
            Part->SetVisibleInRayTracing(false);
        Beast = Stage.Beast(TEXT("/Game/Legends/StormLeviathan.StormLeviathan"), TEXT("/Game/M_Hide.M_Hide"));
        Hide = Cast<UMaterialInstanceDynamic>(Beast->GetMaterial(0));
        Lantern = Stage.Lamp(V::ZeroVector, 1500., FLinearColor(1.f, .52f, .18f), true);
        Lantern->SetSourceRadius(6.f);
        Spark = Stage.Lamp(V::ZeroVector, 900., FLinearColor(.42f, .78f, 1.f), false);
    }

    void Play(double T, Shot &Out) override
    {
        const bool Away = T < 0.;
        const double Held = Away ? -T : 0.;
        if (Away)
            T = Held;
        const bool Dawn = !Away && T >= Calm;
        const double Now = !Away && T >= Breach && T < Haul ? Flown(T) : T;
        const Tide Swells = Away ? Storm : Surface(T);
        const FTransform Hulled = Craft(Away ? 0. : T);
        const FTransform Craft = Away ? Storm.Float(V::ZeroVector, Bearing(0.), Skiff::Long * .86, Skiff::Beam(0.), T) : Hulled;

        // The hero stands on the floor of the skiff and gives with the sea.
        Actor &Hero = Out.Hero;
        const double Boatways = Away ? Bearing(0.) : Bearing(T);
        const auto Aboard = [&](double X, double Y, double Z) { return Craft.TransformPosition(V(X, Y, Z)); };
        const double Action = Away ? 0. : T;
        const double Swung = 10. * sin(Action * .93) * (1. - Ease(Action, Below, Listen)) + 18. * Swell(Action, Under, Fall, Fall + .6, Haul);
        const FQuat SwivelTurn = FRotator(0., Swung, 0.).Quaternion();
        const V Base = Tackle::Foot + Up * Tackle::Top;
        const FTransform Rig(Craft.GetRotation() * SwivelTurn, Craft.TransformPosition(Base));
        Hero.Feet = Craft.TransformPosition(Tackle::Foot + SwivelTurn.RotateVector(V(-83. + Nearer * .39, 0., 0.)));
        // The boots stay on the boards, however the skiff lies.
        const auto Tilt = [&](const FTransform &At) { return At.GetRotation() * FRotator(0., Boatways, 0.).Quaternion().Inverse(); };
        Hero.Deck = Tilt(Craft).Rotator();
        Hero.Stow = 1.;
        Hero.Gale = Dawn ? .5 : 1.3 - .95 * Swell(Action, 9.5, Listen, Breach, Breach + .5);

        Lens &Cam = Out.Camera;
        Mood &Light = Out.Light;
        const double Sway = 3. * sin(T * 1.9) + 1.6 * sin(T * 3.1 + 1.);

        // Lightning.
        double Power = 0., Yaw = 60., Shown = 0.;
        int Which = 0;
        if (!Dawn)
            for (int I = 0; I < UE_ARRAY_COUNT(Flashes); ++I)
            {
                const double P = Away ? .7 * Glare(Flashes[I], FMath::Fmod(T, 23.)) : Glare(Flashes[I], T);
                if (P > Power)
                    Power = P, Yaw = Flashes[I].Yaw, Shown = Flashes[I].Seen, Which = I;
            }
        const V Bolt = FRotator(0., Yaw, 0.).RotateVector(V(1., 0., .34)).GetSafeNormal();
        // Between the strokes there is the paler sky to one side.
        const V Pale = V(.45, .8, .5).GetSafeNormal();
        const V Toward = Dawn ? V(-.36, .92, .17).GetSafeNormal() : Power > .06 ? V(Bolt.X, Bolt.Y, .62).GetSafeNormal() : Pale;
        const FLinearColor Beam = Dawn ? FLinearColor(1.f, .62f, .34f) : FMath::Lerp(FLinearColor(.5f, .68f, .8f), FLinearColor(.72f, .83f, 1.f), float(FMath::Min(1., Power * 4.)));
        const FRotator Shine = (-Toward).Rotation();
        Light.SunYaw = Shine.Yaw;
        Light.SunPitch = Shine.Pitch;
        Light.Sun = Dawn ? 7.5 : 1.5 + 15. * Power;
        Light.SunTint = Beam;
        Light.Sky = Dawn ? (T < Wide ? 3.8 : 2.1) : 2.6 + 3.2 * Power;
        Light.Air = Dawn ? FLinearColor(.62f, .42f, .33f) : FLinearColor(.055f, .08f, .1f) * float(1. + 1.5 * Power);
        Light.Veil = Dawn ? 3000. : 900.;
        Light.Density = Dawn ? .05 : .13;
        Light.Haze = Dawn ? .5 : .97;
        Light.Face = Dawn ? .5 : .35;
        Light.Rim = Dawn ? 2.6 : 2.2 + 4. * Power;
        Light.RimTint = Dawn ? FLinearColor(1.f, .66f, .4f) : FLinearColor(.55f, .78f, 1.f);
        Light.Bounce = 0.;
        Light.Fill = 0.;
        Light.Bloom = .34 + .3 * Power;
        Light.Vignette = .5;
        Light.Shadows = 5200.;
        Out.Sky = Dawn ? 1 : 0;

        // The whole body fights for the line. Legs and hips throw the weight back
        // first and the arms follow. When it pulls, it takes the arms first.
        double Since = 0.;
        for (double At : {Haul, Calm})
            Since = T >= At ? At : Since;
        const auto Late = [&](double By) { return FMath::Max(T - By, Since); };
        // The direction of each stroke decides which end leads, including
        // the part of a pull before it passes upright. Never reset at a cut.
        const auto Won = [&](double Back, double Drag) {
            double Pose = Struggle[0].Value;
            for (int I = 1; I < UE_ARRAY_COUNT(Struggle) && Struggle[I - 1].At < T; ++I)
            {
                const Mark A = Struggle[I - 1], B = Struggle[I];
                Pose += (B.Value - A.Value) * Ease(T - (B.Value > A.Value ? Back : Drag), A.At, B.At);
            }
            return Pose;
        };
        const double Hips = Won(0., .075), Ribs = Won(.07, .0375), Arms = Won(.12, 0.);
        const auto Back = [](double X) { return FMath::Max(0., X); };
        const double Taut = Dawn ? 0. : Tension(Action);
        const double Shake = sin(T * 37.) * Back(Arms) * Taut;
        const double LeverAngle = Away ? 24. + 3. * sin(T * 1.8) : Dawn ? 55. : 23. + 42. * Back(Arms) - 17. * Back(-Arms) + Shake;
        Hero.Heading = Boatways + Swung;
        // Feet either side of the keel, one boot against the bed. Keep the
        // weight behind the hands even as the lever is pulled to its stop.
        Hero.Gather = .82;
        Hero.Lead = V(9., 9., 0.);
        Hero.Rear = V(-10., -6., 0.);
        Hero.Sway = V(-48. * Back(Hips) + 3. * Back(-Hips), 5. * Hips, 0.);
        Hero.Crouch = 13. + 21. * Back(Hips) + 7. * Back(-Hips);
        Hero.Lean = -10. * Back(Ribs) + 19. * Back(-Ribs) + .5 * Shake;
        Hero.Shrug = -4. * Taut + 2.5 * Back(Ribs);
        Hero.Breath = 1.1 * sin(T * 3.7);
        if (Away)
        {
            Hero.Sway = V(3. * sin(T * 1.8), -3. * sin(T * .7), 0.);
            Hero.Crouch = 9.;
            Hero.Lean = 6. + 2. * sin(T * 1.8);
            Hero.Shrug = 0.;
        }
        if (!Dawn)
        {
            Hero.Give = Hero.Reach = 1.;
            Hero.Hilt = Rig.TransformPosition(Tackle::Grip(LeverAngle, -1));
            Hero.Palm = Rig.TransformPosition(Tackle::Grip(LeverAngle, 1));
            Hero.Wrist = FRotator(0., 90., 90.);
            Hero.Steel = Hero.Facing() * FRotator(0., -90., 90.).Quaternion();
        }
        double Jaw = .1, Spread = .4, Stormy = .8 + .9 * Power;
        double Gain = 0.; // Rain.
        V Look(1., 0., 0.);
        if (Away)
        {
            // High enough to see the skiff over most of the waves.
            Cam.Eye = V(-2600., -3900., 640. + 20. * sin(T * .3));
            Cam.Target = V(900. + 120. * sin(T * .06), 2600., 520.);
            Cam.View = 46.;
            Cam.Stop = 11.;
            Gain = .8;
        }
        else if (T < Close)
        {
            const double S = Ease(T, -.6, Close + .4);
            Cam.Eye = V(-420. + 230. * S, -1750. + 260. * S, 380. - 60. * S + .55 * Storm.Level(-400., -1400., T) + Sway * 2.);
            Cam.Target = V(150., 260., 198. + .72 * Craft.GetLocation().Z);
            Cam.View = 50.;
            Cam.Focus = 1750.;
            Cam.Stop = 9.;
            Gain = 1.;
            Out.Dark = 1. - Ease(T, 0., .9);
        }
        else if (T < Below)
        {
            Out.Cut = 1;
            Light.Mirror = 0.;
            const double S = (T - Close) / (Below - Close);
            Cam.Eye = Aboard(198. - 90. * S, 440. - 70. * S, 234. - 24. * S + Taller) + V(0., 0., Sway * .5);
            Cam.Target = Aboard(60., 0., 145. + Taller);
            Cam.View = 51.;
            Cam.Stop = 3.2;
            Gain = 1.;
        }
        else if (T < Listen)
        {
            // The last blue light passes the keel. The chain drops in a loop.
            Out.Cut = 2;
            const double S = Ease(T, Below, Listen);
            Hero.Slack = 340. * Ease(T, 9.24, 10.55);
            Cam.Eye = V(-190. + 340. * S, -560., 3000. - 260. * S);
            Cam.Target = V(-190. + 340. * S, 50., 0.);
            Cam.View = 50.;
            Cam.Stop = 9.;
            Cam.Roll = 5. - 9. * S;
            Gain = .7 - .58 * S;
        }
        else if (T < Breach)
        {
            // A breath between the light going out and the sea coming up.
            // Follow the eyes from the loose ratchet to the water beyond it.
            Out.Cut = 10;
            const double S = Ease(T, Listen - .3, Breach + .3);
            Cam.Eye = Aboard(153. - 96. * S, -336. + 58. * S, 192. + Taller - 19. * S);
            Cam.Target = Aboard(31. - 21. * S, 0., 151. + Taller + 26. * S);
            Cam.View = 45.;
            Cam.Stop = 4.5;
            Hero.Slack = 340.;
            Gain = .12;
            Hero.Breath = .9 * sin((T - Listen) * 2.1) * (1. - Ease(T, Listen + 1.2, Breach - .45));
            Hero.Lids = Swell(T, Listen + .65, Listen + .71, Listen + .76, Listen + .84);
            Hero.Eyes.Y = .65 * Ease(T, Listen + .86, Listen + 1.42);
        }
        else if (T < Under)
        {
            Out.Cut = 3;
            Hero.Slack = 340. - 200. * Ease(T, Breach, Breach + .6);
            const double S = Ease(T, Breach, Under + .5);
            Cam.Eye = V(560. - 330. * S, -4300. + 260. * S, 260. + 60. * S);
            Cam.Target = V(480. - 420. * S, 100., 560. + 110. * S);
            Cam.View = 56.;
            Cam.Focus = 4300.;
            Cam.Stop = 11.;
            Jaw = .8;
            Spread = 1.;
            Gain = .9;
        }
        else if (T < Fall)
        {
            Out.Cut = 4;
            const double S = Ease(T, Under, Fall);
            Hero.Slack = 160.;
            Cam.Eye = Aboard(-169. + 24. * S, -95. - Broader, 98. + Taller) + V(0., 0., Sway * .4);
            Cam.Target = Aboard(-8., 2., 300. + 60. * S);
            Cam.View = 76.;
            Cam.Focus = 900.;
            Cam.Stop = 9.;
            Jaw = .55;
            Spread = 1.;
            Gain = .9;
        }
        else if (T < Haul)
        {
            // It comes down behind, and the sea it moves arrives.
            Out.Cut = 5;
            const double S = Ease(T, Fall, Haul);
            Hero.Slack = 150. * (1. - Ease(T, Fall + .99, Fall + 1.27));
            // From behind the bow, far enough away to see the whole of the fall.
            Cam.Eye = V(690. + 50. * S, -470. + 20. * S, 250. + .5 * Craft.GetLocation().Z + Sway * 2.);
            Cam.Target = V(-900., 60., 420. - 120. * S + .4 * Craft.GetLocation().Z);
            Cam.View = 60.;
            Cam.Focus = 1400.;
            Cam.Stop = 9.;
            Jaw = .4;
            Spread = 1.;
            Gain = 1.;
        }
        else if (T < Yield)
        {
            Out.Cut = 6;
            const double S = Ease(T, Haul, Yield + .4);
            Cam.Eye = Aboard(-375. + 40. * S, 236. - 20. * S + Broader, 260. + Taller) + V(0., 0., Sway);
            Cam.Target = FMath::Lerp(Aboard(420., -20., 170.), Way(T, -110. * Scale).GetLocation(), .55);
            // Both of them stay in the picture when the bow drops.
            Cam.Target.Z = FMath::Lerp(Aboard(420., -20., 190.).Z, Cam.Target.Z, .35);
            Cam.View = 62.;
            Cam.Focus = 420.;
            Cam.Stop = 7.;
            Jaw = .75 + .25 * sin((T - Haul) * 2.9);
            Spread = .9;
            Gain = 1.;
        }
        else if (T < Calm)
        {
            Out.Cut = 7;
            Light.Mirror = 0.;
            const double S = Ease(T, Yield, Calm);
            Cam.Eye = Aboard(256. - 72. * S, 395., 245. + Taller) + V(0., 0., Sway * .7);
            // The deck throws the hero up when the haul begins.
            Cam.Target = Aboard(38., -10., 140. + 30. * (1. - Ease(T, Yield + .4, Yield + 1.3)) + Taller);
            Cam.View = 52.;
            Cam.Stop = 7.;
            Jaw = .5 * (1. - Spent(T));
            Gain = 1. - .6 * S;
            Out.Dark = Ease(T, Calm - .65, Calm);
        }
        else
        {
            // Out of breath, one step to the side, and the hand stops once on its way.
            const double Hand = .62 * Ease(T, Calm + 1.1, Calm + 1.95) + .38 * Ease(T, Touch - .55, Touch), Rests = Ease(T, Touch, Touch + .9), Tired = 1. - .65 * Ease(T, Calm + .3, Touch + 1.);
            const double Go = Ease(T, Calm + .25, Calm + 1.12), One = Ease(T, Calm + .2, Calm + .69), Two = Ease(T, Calm + .64, Calm + 1.12);
            // The skiff has turned round, so the creature lies to its left.
            const double Stride = 32. + Nearer;
            Hero.Feet = Aboard(-4., 6. - Stride * Go, Skiff::Floor);
            Hero.Heading = 82.;
            Hero.Gather = .9;
            Hero.Rear = V(-3., Stride * (Two - Go), 9. * FMath::Square(sin(UE_DOUBLE_PI * Two)));
            Hero.Lead = V(3., Stride * (One - Go), 9. * FMath::Square(sin(UE_DOUBLE_PI * One)));
            Hero.Reach = Hand;
            // It settles into the wet skin, and strokes it.
            Hero.Palm = Palm + V(-15. * Swell(T, Touch + 1.3, Touch + 2.5, Wide + 1.2, Wide + 2.6) - 2. * sin(T * 1.1) * Rests, 0., 1.6 * sin(T * .9));
            Hero.Sway = V(13. * Hand + 3. * Rests - 5. * Swell(T, Touch - 1., Touch - .74, Touch - .6, Touch - .2), -4. * sin(T * .8), 0.);
            Hero.Crouch = 4. + 3. * Tired;
            Hero.Lean = 6. * Tired + 3. + 19. * Hand - 4. * Swell(T, Touch - 1., Touch - .74, Touch - .6, Touch - .2);
            Hero.Twist = 13. * Hand;
            Hero.Bank = 1.5 * sin(T * .8 + .6);
            Hero.Shrug = -1.5 * Tired;
            Hero.Breath = (2.6 * Tired - .3) * sin(T * 2.9);
            Hero.Sway.Z = -3. * Rests + 1.2 * Tired * sin(T * 2.9 + .5);
            Jaw = .03;
            Spread = .1;
            const double Runs = Swell(T, Touch, Touch + .25, Touch + .9, Wide + .4);
            Stormy = .16 + .1 * sin(T * 1.1) + .75 * Runs;
            Out.Dark = 1. - Ease(T, Calm, Calm + .7);
            if (T < Wide)
            {
                Out.Cut = 8;
                const double S = Ease(T, Calm, Wide + .5);
                Cam.Eye = V(445. - 50. * S, -400. + 40. * S, 240. - 14. * S + Sway * .3);
                Cam.Target = V(132., 110., 146. + Taller);
                Cam.View = 58.;
                Cam.Stop = 4.5;
            }
            else
            {
                Out.Cut = 9;
                const double S = Ease(T, Wide - .4, Rest + 3.);
                Cam.Eye = V(1880. + 560. * S, -1560. - 740. * S, 290. + 220. * S);
                Cam.Target = V(430. - 40. * S, 520., 470. + 90. * S);
                Cam.View = 46.;
                Cam.Focus = 2900.;
                Cam.Stop = 12.;
            }
        }
        // Knees and hips keep the head over the boots. The body is always a
        // little late, so it sways after every wave.
        const FTransform Was = Away ? Craft : this->Craft(Late(.13));
        Actor Then = Hero;
        Then.Deck = Tilt(Was).Rotator();
        const V Level = Then.Facing().UnrotateVector(Up);
        const double Side = FMath::RadiansToDegrees(asin(Level.X)), Fore = FMath::RadiansToDegrees(asin(Level.Y));
        const double Balance = Dawn ? 84. : 13.;
        Hero.Sway += V(Balance * Level.Y, -Balance * Level.X, 0.);
        Hero.Bank -= .8 * Side;
        Hero.Lean += (Dawn ? .8 : .18) * Fore;
        if (!Dawn && !Away)
        {
            const double Step = .1;
            const double Heave = T - Step > Since ? (this->Craft(T).GetLocation().Z - 2. * this->Craft(T - Step * .5).GetLocation().Z + this->Craft(T - Step).GetLocation().Z) / FMath::Square(Step * .5) : 0.;
            Hero.Crouch += FMath::Clamp(.02 * Heave, -4., 12.);
        }
        // The head follows it, and the rod and the shoulders turn that way too.
        if (!Away)
        {
            const V Head = Hero.Feet + Hero.Facing().RotateVector(V(-Hero.Sway.Y, Hero.Sway.X, Hero.Sway.Z) + V(0., 0., 165. + Taller));
            const V It = Dawn ? FMath::Lerp(Way(T, -70. * Scale).GetLocation(), Hero.Palm + V(40., 30., -10.), Ease(T, Calm + .9, Touch - .57) * (1. - .8 * Ease(T, Wide + .6, Wide + 1.6))) : Way(T, -130. * Scale).GetLocation();
            const V D = Hero.Facing().UnrotateVector(It - Head);
            const double Turn = FMath::RadiansToDegrees(atan2(-D.X, D.Y)), Dip = FMath::RadiansToDegrees(atan2(-D.Z, D.Size2D()));
            // Straight overhead there is no side to turn to.
            const double Flat = Ease(D.Size2D() / D.Size(), .1, .5);
            if (!Dawn)
            {
                Hero.Twist = Flat * FMath::Clamp(.28 * Turn, -14., 14.) - 7. * Back(Ribs);
            }
            Hero.Look = Flat * FMath::Clamp(Turn, -68., 68.) - .2 * (Hero.Twist - 10.);
            Hero.Nod = FMath::Clamp(Dip, -46., 26.) - (.35 * (2.8 - 1.1 + Hero.Lean) + (Dawn ? 1. : 12.));
        }
        if (Out.Cut == 10)
        {
            const double Realise = Ease(T, Listen + .94, Listen + 1.88);
            Hero.Look = -12. + 15. * Realise;
            Hero.Nod = 21. - 34. * Realise;
            Hero.Tip = 6. * (1. - Realise);
        }
        // Never in a wave.
        if (Out.Cut == 0 || Out.Cut == 3 || Out.Cut == 5)
            Cam.Eye.Z = FMath::Max(Cam.Eye.Z, Swells.Level(Cam.Eye.X, Cam.Eye.Y, T) + 150.);
        // The body of a leap that lands next to you.
        const double Shock = Out.Cut == 5 ? 9. * Swell(T, Fall + .65, Fall + .8, Fall + .95, Haul - .1) : Out.Cut == 3 ? 4. * Swell(T, Breach + .3, Breach + .5, Breach + .8, Breach + 1.7) : 0.;
        Cam.Eye += V(0., sin(T * 53.) * Shock, sin(T * 67. + 1.) * Shock);
        Look = Cam.Target - Cam.Eye;

        // The creature.
        TArray<FTransform> Spine;
        if (!Away)
        {
            for (int I = 0; I <= 26; ++I)
                Spine.Add(Way(T, Scale * FMath::Lerp(-149., 224., I / 26.)));
            // It closes its eyes for a moment under the hand.
            const double Lids = Dawn ? .34 - .1 * Ease(T, Calm + .9, Touch - .48) + .42 * Swell(T, Touch + .2, Touch + .75, Touch + 1.15, Touch + 2.) + .7 * Swell(T, Wide + 1.6, Wide + 1.8, Wide + 1.9, Wide + 2.2)
                                     : .1 + .8 * Swell(T, Haul + 1.2, Haul + 1.26, Haul + 1.3, Haul + 1.42);
            Hide->SetScalarParameterValue(TEXT("Lid"), FMath::Lerp(.5, -.54, Lids));
            Hide->SetScalarParameterValue(TEXT("Pupil"), Dawn ? .55 + .3 * Swell(T, Touch + 1.2, Touch + 2.2, 90., 91.) : .9 - .5 * Power);
            const Bestiary::Swim How{Scale, T, Jaw, .5 * Power, Dawn ? .2 + .3 * sin(T * .9) : .5, Spread, Dawn ? .15 : 1., Dawn ? 1. : 0., Lids};
            Bestiary::Lay(Beast, [&](double A) {
                FTransform P = Way(T, A);
                P.AddToTranslation(District);
                return P;
            }, How);
            Hero.Line = Beast->GetBoneLocationByName(TEXT("Hook"), EBoneSpaces::WorldSpace) - District;
        }
        else
        {
            // The line goes down into the sea where it will come up.
            const V Deep = Way(0., -130. * Scale).GetLocation();
            Hero.Line = V(Deep.X, Deep.Y, Storm.Level(Deep.X, Deep.Y, T) - 60.);
        }
        Beast->SetVisibility(!Away && !(T >= Below && T < Breach));
        Hide->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
        Hide->SetScalarParameterValue(TEXT("Storm"), Stormy);
        Hide->SetScalarParameterValue(TEXT("Scale"), Scale);
        Hide->SetScalarParameterValue(TEXT("Wet"), Dawn ? .4 : 1.);

        // The sea and the sky.
        const V Middle = Away ? V(-600., -900., 0.) : V(-Towed(T), 0., 0.);
        Water->Draw(Sea, Sea->GetMaterial(0), Swells, Middle, T, Dawn ? 0. : .7, [&](double X, double Y) { return Stir(Away ? 0. : T, X, Y, Spine, Craft, Swells); });
        const FLinearColor Sunlight = Beam * float(Light.Sun);
        SeaSkin->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
        SeaSkin->SetVectorParameterValue(TEXT("Sun"), FLinearColor(Toward.X, Toward.Y, Toward.Z));
        SeaSkin->SetVectorParameterValue(TEXT("Light"), Dawn ? Sunlight * .22f : Beam * float(.27 + .8 * Power));
        SeaSkin->SetVectorParameterValue(TEXT("Glass"), Dawn ? FLinearColor(.006f, .014f, .014f) : FLinearColor(.045f, .19f, .155f));
        // Seen from straight above, the sea shows its own color.
        SeaSkin->SetVectorParameterValue(TEXT("Deep"), Out.Cut == 2 ? FLinearColor(.07f, .155f, .145f) : FLinearColor(.006f, .016f, .018f));
        SeaSkin->SetScalarParameterValue(TEXT("Rain"), Gain);
        SeaSkin->SetScalarParameterValue(TEXT("Chop"), Dawn ? .28 : 1. - .92 * Swell(T, 9.3, Listen, Breach, Breach + .8));
        SeaSkin->SetVectorParameterValue(TEXT("Below"), FLinearColor(.10f, .42f, .5f) * float(1. + 1.4 * Power));
        SkySkin->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
        SkySkin->SetScalarParameterValue(TEXT("Storm"), Dawn ? 0. : 1.);
        SkySkin->SetVectorParameterValue(TEXT("Sun"), FLinearColor(Toward.X, Toward.Y, Toward.Z));
        SkySkin->SetVectorParameterValue(TEXT("Light"), Dawn ? Beam * 1.1f : FLinearColor(.4f, .5f, .6f));
        const double Beyond = Dawn ? .8 * FMath::Max(Glare({Wide + 1.1, 1., 0., 0.}, T), Glare({Wide + 3.6, .6, 0., 0.}, T)) : Power;
        const V Strikes = Dawn ? V(-.8, .3, .12).GetSafeNormal() : Bolt;
        SkySkin->SetVectorParameterValue(TEXT("Bolt"), FLinearColor(Strikes.X, Strikes.Y, Strikes.Z, Beyond));

        MistSkin->SetVectorParameterValue(TEXT("Sun"), FLinearColor(Toward.X, Toward.Y, Toward.Z));
        MistSkin->SetVectorParameterValue(TEXT("Light"), Beam * float(.13 + .95 * Power));

        // The skiff and its lantern.
        const FTransform At(Craft.GetRotation(), Craft.GetLocation() + District);
        Boat->SetWorldTransform(At);
        Mesh Wash(false);
        const V Vertical = Was.GetRotation().UnrotateVector(Up);
        Skiff::Bilge(Wash, -1.4, -8. * Vertical.X, -14. * Vertical.Y, T);
        Bilge->SetWorldTransform(At);
        Wash.Apply(Bilge, Bilge->GetMaterial(0));
        WorkGear(At, Rig, Hero.Line, LeverAngle, Taut, Hero.Slack, Action, Dawn, Out.Cut);

        Glow->SetWorldTransform(At);
        Halo->SetWorldTransform(At);
        const double Burn = (Dawn ? .4 : 1.) * (1. + .07 * sin(T * 9.) + .05 * sin(T * 15.7));
        // A little inboard. Closer to its post, half the sea would lie in shadow.
        Lantern->SetWorldLocation(At.TransformPosition(Skiff::Lantern + V(-24., 0., -4.)));
        Lantern->SetIntensity(15000. * Burn);
        Lantern->SetCastShadows(!Away && (Out.Cut == 1 || Out.Cut >= 4) && !Dawn);
        {
            Mesh M(false);
            const V Sight = Craft.InverseTransformPosition(Cam.Eye) - Skiff::Lantern;
            const V Across = (Sight ^ Up).GetSafeNormal(), Rise = (Across ^ Sight).GetSafeNormal();
            M.Glow(Skiff::Lantern + Sight.GetSafeNormal() * 14., Across * 46., Rise * 46., Finish(0xff9a3a, 1., 0., float(.5 * Burn)));
            M.Glow(Skiff::Lantern + Sight.GetSafeNormal() * 14., Across * 150., Rise * 150., Finish(0xff7a28, 1., 0., float((Dawn ? .03 : .09) * Burn)));
            M.Apply(Halo, Halo->GetMaterial(0));
        }

        Weather(T, Now, Gain, Power, Shown, Which, Out, Look, Bolt, Craft, Away);
        // What passes from the creature into the hand.
        const double Runs = Dawn ? Swell(T, Touch, Touch + .12, Touch + .7, Touch + 2.1) : 0.;
        Spark->SetWorldLocation(District + Palm + V(5., -24., 15.));
        Spark->SetIntensity(1300. * Runs * (.65 + .35 * sin(T * 47.) * sin(T * 31.)));
    }

    void WorkGear(const FTransform &HullAt, const FTransform &Rig, V Mouth, double Angle, double Load, double Slack, double T, bool Dawn, int Cut)
    {
        const FTransform Seat(Rig.GetRotation(), Rig.GetLocation() + District);
        Mount->SetWorldTransform(FTransform(HullAt.GetRotation(), HullAt.TransformPosition(Tackle::Foot)));
        Swivel->SetWorldTransform(Seat);
        const V Axis = Seat.TransformPosition(Tackle::Axle);
        const double Fed = Payout(T);
        Lever->SetWorldTransform(FTransform(Seat.GetRotation() * FRotator(Angle, 0., 0.).Quaternion(), Axis));
        Drum->SetWorldTransform(FTransform(Seat.GetRotation() * FRotator(-FMath::RadiansToDegrees(Fed / 26.6), 0., 0.).Quaternion(), Axis));

        // The mast drops into the saddle. When the pull goes away it springs
        // back upright, then bows a second time when the chain comes tight.
        const double Rise = FMath::Lerp(Tackle::Stowed, Tackle::Ready, Ease(T, .21, .92))
                          + 15. * Swell(T, 9.35, 10.48, 16.15, 19.6);
        const V Pull = Rig.InverseTransformPosition(Mouth);
        const double Strain = Load * (.76 + .25 * Slip(T) + .035 * sin(T * 26.));
        const Tackle::Bend Curve(Rise, Strain, Pull);
        Mesh Gear(false);
        Tackle::Rod(Gear, Curve);
        Tackle::Along(Gear, Curve, Fed);
        // The hook bone carries the point. The eye trails behind, tangent
        // to the last few links. At dawn the hook hangs clear of the creature.
        const V End = Dawn ? Curve.Tip - Up * 161. : Pull;
        const V Way = (End - Curve.Tip + Up * (4. * Slack)).GetSafeNormal();
        const V Eye = End - Way * 83.;
        Hook->SetWorldTransform(FTransform(Seat.GetRotation() * Way.Rotation().Quaternion(), Seat.TransformPosition(Eye)));
        const bool Near = Cut == 1 || Cut == 7 || Cut == 10;
        Tackle::Chain(Gear, Curve.Tip, Eye, Slack, Fed, Near ? 1. : .4);
        Bow->SetWorldTransform(Seat);
        Gear.Apply(Bow, Bow->GetMaterial(0));
    }

    void Weather(double T, double Now, double Gain, double Power, double Shown, int Which, const Shot &Out, V Look, V Bolt, const FTransform &Craft, bool Away)
    {
        const V Eye = Out.Camera.Eye;
        const FLinearColor Pale = FLinearColor(.105f, .14f, .165f) + FLinearColor(.75f, .88f, 1.f) * float(1.25 * Power);
        Mesh Drops(false), Fine(false), Fire(false);
        Spume Foam;
        if (Gain > 0.)
            Pour(Fine, T, Eye, Look, V(190., -260., 0.), Out.Cut == 2 ? 300 : int(1050 * Gain), Pale * 1.7f);
        // Hot iron flakes fly from the brake, then fall with their own weight.
        if (!Away && T < Calm)
        {
            FRandomStream Pick(802);
            const V Across = (Look ^ Up).GetSafeNormal();
            const V Start = Drum->GetComponentLocation() - District + Drum->GetRightVector() * -21. - Up * 24.;
            for (int I = 0; I < 64; ++I)
            {
                const double Age = FMath::Fmod(T + Pick.FRand() * .32, .32);
                const V Kick = Craft.TransformVector(V(Pick.FRandRange(-340.f, -80.f), Pick.FRandRange(-210.f, 100.f), Pick.FRandRange(40.f, 260.f)));
                const double Hot = Slip(T - Age) * (1. - Age / .32);
                if (Hot > .04)
                {
                    const V P = Start + Kick * Age - Up * (490. * Age * Age);
                    Fine.Glow(P, Across * 1.8, (Kick - Up * (980. * Age)) * .021, Finish(0xff942f, .3, 0., float(Hot * 12.)));
                }
            }
        }
        Fine.Apply(Rain, Rain->GetMaterial(0));
        if (!Away && T < Calm)
        {
            for (const Spout &S : Spouts)
                if (S.At < Below + .5 ? T < Listen : S.At >= Haul ? T >= Haul : T >= Breach && T < Haul)
                    Throw(Foam, S, S.At < Below + .5 || S.At >= Haul ? T : Now, Eye, Pale);
            for (const Crown &C : Crowns)
                if (T >= Breach && T < Haul)
                    Cinema::Raise(Foam, C, Now, Eye, Pale);
            if (T >= Breach && T < Haul)
                Shed(Foam, Now, Eye, Pale);
        }
        Foam.Fill(Drops, Eye);
        Drops.Apply(Mist, Mist->GetMaterial(0));
        double Bright = Shown * Power;
        if (Bright > .03)
        {
            const Flash &F = Flashes[Which];
            const int Beat = T - F.At < .1 ? 0 : T - F.At < .27 ? 1 : 2;
            const V Foot = FMath::Lerp(V::ZeroVector, V(Eye.X, Eye.Y, 0.), .6) + V(Bolt.X, Bolt.Y, 0.).GetSafeNormal() * 26000.;
            Fork(Fire, Foot + V(-1800. + 900. * Beat, 2400., 15000.), Foot, Eye, 40., 300 + 17 * Which + (Beat == 2 ? 1 : 0));
        }
        else if (T >= Touch && T < Touch + 2.3)
        {
            // Little sparks run over the skin and into the glove.
            Bright = Swell(T, Touch, Touch + .1, Touch + .8, Touch + 2.2);
            FRandomStream Pick(int(T * 19.) * 7 + 3);
            for (int I = 0; I < 7; ++I)
            {
                const double Way = Pick.FRandRange(-1.f, 1.f), Reach = Pick.FRandRange(16.f, 46.f);
                const V From = Palm + V(cos(Way * 3.) * Reach, -10., sin(Way * 3.) * Reach * .7 + 8.);
                Fork(Fire, From, Palm + V(Pick.FRandRange(-5.f, 5.f), -14., Pick.FRandRange(4.f, 12.f)), Eye, .11, Pick.RandRange(1, 9000));
            }
        }
        Fire.Apply(Stroke, Stroke->GetMaterial(0));
        StrokeSkin->SetScalarParameterValue(TEXT("Power"), Bright);
        StrokeSkin->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
    }

    // The sea runs off the body for the whole way of the leap.
    void Shed(Spume &M, double Now, V Eye, FLinearColor Light) const
    {
        FRandomStream Pick(4242);
        for (int I = 0; I < 3000; ++I)
        {
            const double Born = Pick.FRandRange(10.4f, 15.2f), A = Scale * Pick.FRandRange(-135.f, 205.f), Round = Pick.FRandRange(-1.3f, 1.3f), Late = Pick.FRand();
            const V Wild(Pick.FRandRange(-1.f, 1.f), Pick.FRandRange(-1.f, 1.f), Pick.FRandRange(-1.f, .6f));
            const double Age = Now - Born, Life = 1.05 + .5 * Late;
            if (Age <= 0. || Age > Life)
                continue;
            const FTransform F = Leap(Born, A);
            const double Tail = (A / Scale + 149.) / 373., Girth = Scale * (Tail < .3 ? 34. : FMath::Lerp(36., 6., (Tail - .3) / .7));
            const V Start = F.TransformPosition(V(Girth * sin(Round), 0., -Girth * .8 * cos(Round)));
            if (Start.Z < 0.)
                continue;
            const V Speed = (Leap(Born + .02, A).GetLocation() - F.GetLocation()) / .02 * .55 + Wild * 150.;
            const V P = Start + Speed * Age - Up * (490.5 * Age * Age), Going = Speed - Up * (981. * Age);
            if (P.Z < -40.)
                continue;
            const V Sight = (P - Eye).GetSafeNormal();
            const V Long = V::VectorPlaneProject(Going, Sight).GetSafeNormal();
            const double U = Age / Life, Size = (11. + 30. * U) * (.6 + .6 * Late * Late), Clear = Slide(90., 420., (P - Eye).Size());
            M.Card(Spume::EKind::Drops, P, (Long ^ Sight) * Size, Long * (Size * 2.3), Light * float(.8 + .4 * Late), float((1. - U * U) * .85 * Clear), Late);
        }
    }
};
} // namespace

static const Billing LeviathanBilling(TEXT("Leviathan"), TEXT("The Storm Leviathan is landed"), TEXT("Something pulls at the line."),
                                      []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<Landed, ESPMode::ThreadSafe>(); });
} // namespace Cinema

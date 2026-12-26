#include "Cinema.h"
#include "Async/ParallelFor.h"
#include "Bestiary.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "OpenSea.h"
#include "ProceduralMeshComponent.h"
#include "Scenery.h"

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
constexpr double Close = 4.3, Below = 7.7, Breach = 10.1, Under = 12.35, Fall = 14.2, Haul = 16.1, Yield = 18.5, Calm = 20.9, Touch = 23., Wide = 25.6, Rest = 29.4;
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
constexpr Flash Flashes[] = {{.75, .55, 118., 1.}, {2.75, 1., 62., 1.}, {6.1, .85, 40., 0.}, {9.55, .35, 200., 0.},
                             {10.5, 1.05, 70., 1.}, {12.0, .5, 112., 0.}, {12.95, .8, 5., 1.}, {14.9, .8, 205., 1.}, {17.2, 1., 158., 1.}, {18.12, .7, 118., 0.}, {15.6, .75, 212., 0.}};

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
constexpr Mark Struggle[] = {{0., .3}, {.55, -.6}, {.8, -.5}, {1.5, .75}, {1.9, .55}, {2.35, -.85}, {2.55, -.75}, {3.2, .85}, {3.6, .7}, {4.1, -.2}, {4.45, -.35},
                          {4.8, -1.}, {4.98, -.9}, {5.65, 1.}, {5.95, .85}, {6.35, -.2}, {6.55, -.35}, {6.8, -.95}, {6.95, -.8}, {7.55, .85}, {7.9, .8},
                          {8.2, 1.}, {8.75, .1}, {9.6, -.3}, {10.4, -.15}, {11.1, .6}, {12.35, .8}, {13.3, 1.}, {14.2, .7}, {14.75, .15}, {15.2, .05},
                          {15.42, -1.}, {15.62, -.9}, {16.1, .2}, {16.55, 1.}, {16.8, .85}, {17.08, -1.}, {17.3, -.92}, {17.95, 1.}, {18.2, .85}, {18.5, -.1},
                          {18.78, -1.}, {19., -.9}, {19.65, 1.}, {19.9, .9}, {20.15, -.15}, {20.7, 1.}, {20.9, .95}};
// Where the hero faces, in degrees. It only changes while a boot is in the air.
constexpr Mark Faced[] = {{.4, 104.}, {.95, 84.}, {1.3, 84.}, {1.85, 62.}, {2.25, 62.}, {2.8, 46.}, {3.4, 46.}, {3.85, 38.}, {4.65, 38.}, {5.25, 28.}, {6.6, 28.}, {7.1, 20.},
                          {8., 20.}, {8.5, 6.}, {10.1, 6.}, {10.2, 0.}, {13.95, 0.}, {14.35, 78.}, {14.4, 78.}, {14.85, 180.}};
// Each step, and where the boot goes: toward the left hand and ahead.
struct Stride
{
    double At, Long;
    bool Lead;
    double Left, Ahead;
};
constexpr Stride Strides[] = {{-1., .1, true, 9., 6.}, {-1., .1, false, -10., -8.},
                              {.4, .28, true, 10., 20.}, {.68, .27, false, -11., 4.}, {1.3, .28, false, -13., -14.}, {1.58, .27, true, 9., 6.},
                              {2.25, .26, true, 12., 30.}, {2.51, .29, false, -11., 8.}, {2.95, .28, false, -15., -18.}, {3.4, .25, true, 10., 10.}, {3.62, .23, false, -14., -12.},
                              {4.65, .24, true, 12., 38.}, {4.9, .3, false, -10., 18.}, {5.25, .3, false, -17., -20.}, {5.62, .26, true, 12., 14.},
                              {6.6, .25, true, 14., 40.}, {6.85, .25, false, -14., 6.}, {7.15, .28, false, -17., -20.}, {8.02, .26, false, -15., -34.}, {8.3, .24, true, 10., -4.}, {8.9, .4, true, 14., 16.},
                              {10.7, .3, false, -15., -22.}, {12.6, .3, false, -18., -32.}, {13.2, .35, true, 12., -6.},
                              {13.95, .2, true, 8., 4.}, {14.15, .2, false, -10., -4.}, {14.4, .22, true, 10., 6.}, {14.62, .23, false, -12., -10.},
                              {15.34, .22, true, 12., 44.}, {15.55, .24, false, -12., 20.}, {15.82, .26, false, -18., -20.},
                              {16.3, .24, true, 14., 12.}, {17., .22, true, 13., 46.}, {17.22, .24, false, -12., 22.}, {17.5, .28, false, -19., -22.}, {17.8, .24, true, 14., 14.},
                              {18.7, .22, true, 13., 46.}, {18.94, .24, false, -12., 20.}, {19.2, .28, false, -19., -24.}, {19.5, .24, true, 14., 14.}, {20.3, .28, false, -20., -30.}};
V Stand(bool Lead, double T)
{
    V At = V::ZeroVector;
    for (const Stride &S : Strides)
    {
        if (S.Lead != Lead || T < S.At)
            continue;
        const double U = FMath::Min(1., (T - S.At) / S.Long);
        At = FMath::Lerp(V(At.X, At.Y, 0.), V(S.Left, S.Ahead, 0.), Ease(U, 0., 1.)) + Up * (11. * FMath::Square(sin(UE_DOUBLE_PI * U)));
    }
    return At;
}
// The reel. Line comes in while the rod goes down after a haul, and is torn
// off again when the hero is dragged.
double Wound(double T)
{
    double Turn = 0.;
    for (int I = 1; I < UE_ARRAY_COUNT(Struggle) && Struggle[I - 1].At < T; ++I)
    {
        const double Change = Struggle[I].Value - Struggle[I - 1].Value;
        const double Turns = Change > 0. ? 5. * Change : Struggle[I].Value < -.5 ? 24. * Change : -32. * Change;
        Turn += Turns * Ease(T, Struggle[I - 1].At, Struggle[I].At);
    }
    return Turn;
}
// How far the skiff has been towed since the last haul began.
double Towed(double T)
{
    static constexpr Mark Tow[] = {{Haul, 0.}, {16.95, 150.}, {17.6, 560.}, {18.6, 760.}, {19.35, 1180.}, {Calm, 1500.}};
    return T < Haul || T >= Calm ? 0. : Track(Tow, T);
}

struct Landed final : Film
{
    Mesh Hull{false}, Lit{false}, Dome{false};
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

    double Length() const override { return Rest; }
    const TCHAR *Title() const override { return TEXT("THE STORM LEVIATHAN"); }
    double TitleAt() const override { return Wide + .9; }
    double TitleX() const override { return 1096.; }
    TConstArrayView<Caption> Captions() const override
    {
        static constexpr Caption Lines[] = {{.9, 4., TEXT("Ten times it has slipped away.")},
                                            {16.7, 20., TEXT("This time, the line holds.")},
                                            {22.7, 25.5, TEXT("The storm goes quiet under your hand.")}};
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
                const double Bow = sin(X * .0021 + 1.4);
                return V(X, 2300. + 120. * sin(X * .0017), .75 * Storm.Level(X, 2300., T) - 300. + 110. * Bow);
            }, Up + V(0., -.24, 0.));
        if (T < Breach)
            // Right under it, and slow.
            return Swum([&](double B) {
                const double X = -1900. + 900. * (T - Below) - B;
                return V(X, 60. + 210. * sin(X * .0016 - T * .9), -560.);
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
    // From below, the leap is seen again from its highest point and a little
    // slower. Then it falls into the sea.
    static double Flown(double T)
    {
        return T < Under ? T : T < Fall ? 11.62 + (T - Under) * .88 : 13.25 + (T - Fall);
    }

    // What the creature does to the sea.
    Ripple Stir(double T, double X, double Y, const TArray<FTransform> &Spine, const FTransform &Craft) const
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
            const double Rough = T < Calm ? 1. : .12;
            R.Foam += Rough * .8 * exp(-FMath::Max(0., -In) / 34.) * (.45 + .55 * Slide(-100., 300., Local.X));
            R.Lift -= 95. * Slide(-1., 7., In);
            // A crest that is higher than the rail is parted by the hull.
            const double Edge = Craft.TransformPosition(V(Local.X, Local.Y > 0. ? 90. : -90., Skiff::Rail(Local.X) - 34.)).Z;
            const double Above = (T < Calm ? Storm : Still).Level(X, Y, Now) + FMath::Max(0., R.Lift) - Edge;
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
        FTransform F = Storm.Float(V(-Towed(T), 0., 0.), T < Haul ? 0. : 180., 300., 150., Now);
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
        const double Taut = T < 8. ? 1. : T < Below + .9 ? 1. - Ease(T, 8., 8.6) : T < 15.3 ? 0. : 1.6 * (1. - .4 * Spent(T));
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
        for (double At : {16.5, 17.7})
        {
            Add(V(-300., -40., 26.), V(-50., -250., At < 17. ? 330. : 210.), At, At + .3, 60., 150., 24., 1., 130);
            Add(V(-300., 50., 26.), V(-50., 250., At < 17. ? 310. : 190.), At + .05, At + .3, 60., 150., 24., 1., 110);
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
        StormScore(Sound, Rest + 4.2, Cue);
    }

    void Raise(Set &Stage) override
    {
        const FTransform Here = FTransform::Identity;
        const Meadow::Physique &Body = *Stage.Body;
        Taller = Body.Skull.Z - 201.;
        Broader = -Body.SwordArm.X - 29.;
        // The hand rests 48 below a shoulder of 175, with the arm stretched out.
        const double Arm = 93.6 * Body.Reach, Drop = 48. + Body.GuardArm.Z - 175.;
        Nearer = FMath::Clamp(80. - FMath::Sqrt(FMath::Max(0., Arm * Arm - Drop * Drop)) + 10. - Body.GuardArm.Y, -30., 30.);
        Mesh None(false);
        Boat = Stage.Put(Hull, Set::EPaint::Solid, true, Here);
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
        Beast = Stage.Beast(TEXT("/Game/Legends/StormLeviathan.StormLeviathan"));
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
        const Tide &Swells = Dawn ? Still : Storm;
        const FTransform Hulled = Craft(Away ? 0. : T);
        const FTransform Craft = Away ? Storm.Float(V::ZeroVector, 0., 300., 150., T) : Hulled;

        // The hero stands on the floor of the skiff and gives with the sea.
        Actor &Hero = Out.Hero;
        const double Boatways = T >= Haul ? 180. : 0.;
        const auto Aboard = [&](double X, double Y, double Z) { return Craft.TransformPosition(V(X, Y, Z)); };
        Hero.Feet = Aboard(6., 0., Skiff::Floor);
        // The boots stay on the boards, however the skiff lies.
        const auto Tilt = [&](const FTransform &At) { return At.GetRotation() * FRotator(0., Boatways, 0.).Quaternion().Inverse(); };
        Hero.Deck = Tilt(Craft).Rotator();
        Hero.Stow = 1.;
        Hero.Gale = Dawn ? .5 : 1.3;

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
        Out.Heaven = Dawn ? 1 : 0;

        // The whole body fights for the line. Legs and hips throw the weight back
        // first and the arms follow. When it pulls, it takes the arms first.
        double Since = 0.;
        for (double At : {Close, Below, Breach, Under, Fall, Haul, Yield, Calm})
            Since = T >= At ? At : Since;
        const auto Late = [&](double By) { return FMath::Max(T - By, Since); };
        const auto Won = [&](double Back, double Drag) { return FMath::Max(0., Track(Struggle, Late(Back))) + FMath::Min(0., Track(Struggle, Late(Drag))); };
        const double Hips = Won(0., .1), Ribs = Won(.07, .05), Arms = Won(.12, 0.);
        const auto Back = [](double X) { return FMath::Max(0., X); };
        const double Taut = T < Below ? 1. : T < Breach ? 1. - Ease(T, 8., 8.5) : T < 15.3 ? .12 : 1.;
        Hero.Rod = Dawn ? 0. : 1.;
        Hero.Heading = Track(Faced, T);
        Hero.Lead = Stand(true, T);
        Hero.Rear = Stand(false, T);
        const double Shake = sin(T * 37.) * Back(Arms) * Taut;
        Hero.Weight = V(-5. * Hips, -34. * Back(Hips) + 27. * Back(-Hips), 0.);
        Hero.Crouch = 7. + 15. * Back(Hips) + 9. * Back(-Hips);
        Hero.Lean = -25. * Back(Ribs) + 25. * Back(-Ribs) + .5 * Shake;
        Hero.Hands = V(-9. * Back(Arms), -5. * Back(Arms) + 13. * Back(-Arms), 3. * Back(Arms) - 13. * Back(-Arms) + .4 * Shake);
        Hero.Haul = .36 + .6 * Back(Arms) - .42 * Back(-Arms);
        Hero.Strain = Taut * (.72 + .36 * Back(Arms) + .3 * Back(-Arms) + .04 * sin(T * 23.));
        Hero.Crank = Wound(T);
        // The left hand turns the reel while the rod goes down.
        const double Winds = (Track(Struggle, T - .08) - Track(Struggle, T + .08)) / .16;
        Hero.Reeling = Ease(Winds, .35, 1.1) * Ease(Track(Struggle, T), -.35, .1);
        Hero.Heave = 1.1 * sin(T * 3.7);
        if (Away)
        {
            // The fight has not begun. The hero feels something at the line,
            // however long nobody is there to watch.
            const double Tug = FMath::Square(FMath::Square(sin(T * .8))) * (.6 + .4 * sin(T * 5.3));
            Hero.Heading = Track(Faced, 0.);
            Hero.Lead = Stand(true, 0.);
            Hero.Rear = Stand(false, 0.);
            Hero.Weight = V(3. * sin(T * .7), 9. * Tug, 0.);
            Hero.Crouch = 6. + 5. * Tug;
            Hero.Lean = 3. + 8. * Tug;
            Hero.Hands = V(0., 5. * Tug, -5. * Tug);
            Hero.Haul = .36 - .14 * Tug;
            Hero.Strain = .3 + .5 * Tug;
            Hero.Crank = Hero.Reeling = 0.;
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
            Cam.Target = V(150., 260., 120. + .72 * Craft.GetLocation().Z);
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
            Cam.Eye = Aboard(418. - 40. * S, 318. - 24. * S, 214. - 8. * S + Taller) + V(0., 0., Sway * .5);
            Cam.Target = Aboard(26., 0., 138. + Taller);
            Cam.View = 51.;
            Cam.Stop = 3.2;
            Gain = 1.;
        }
        else if (T < Breach)
        {
            // From high above. For a moment nothing pulls.
            Out.Cut = 2;
            const double S = Ease(T, Below, Breach), Loose = Ease(T, 8., 8.7);
            Hero.Slack = 90. * Loose;
            Cam.Eye = V(-90. + 60. * S, -560., 3000. - 260. * S);
            Cam.Target = V(-90. + 60. * S, 50., 0.);
            Cam.View = 50.;
            Cam.Stop = 9.;
            Cam.Roll = 5. - 9. * S;
            Gain = .7;
        }
        else if (T < Under)
        {
            Out.Cut = 3;
            Hero.Slack = 140.;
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
            Cam.Eye = Aboard(-256. + 16. * S, -82. - Broader, 74. + Taller) + V(0., 0., Sway * .4);
            Cam.Target = Aboard(60., -8., 262. + 60. * S);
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
            Hero.Slack = 150. * (1. - Ease(T, 15.12, 15.34));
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
            Cam.Eye = Aboard(-310. + 40. * S, 150. - 20. * S + Broader, 226. + Taller) + V(0., 0., Sway);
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
            Cam.Eye = Aboard(400. - 34. * S, 325., 262. + Taller) + V(0., 0., Sway * .7);
            // The deck throws the hero up when the haul begins.
            Cam.Target = Aboard(98., -10., 156. + 30. * (1. - Ease(T, 18.7, 19.5)) + Taller);
            Cam.View = 52.;
            Cam.Stop = 7.;
            Jaw = .5 * (1. - Spent(T));
            Gain = 1. - .6 * S;
            Out.Dark = Ease(T, Calm - .35, Calm);
        }
        else
        {
            // Out of breath, one step to the side, and the hand stops once on its way.
            const double Hand = .62 * Ease(T, 21.75, 22.4) + .38 * Ease(T, 22.55, Touch), Rests = Ease(T, Touch, Touch + .9), Tired = 1. - .65 * Ease(T, 21.2, 24.);
            const double Go = Ease(T, 21.05, 21.8), One = Ease(T, 21., 21.42), Two = Ease(T, 21.38, 21.8);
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
            Hero.Weight = V(4. * sin(T * .8), 13. * Hand + 3. * Rests - 5. * Swell(T, 22.2, 22.45, 22.5, 22.8), 0.);
            Hero.Crouch = 4. + 3. * Tired;
            Hero.Lean = 6. * Tired + 3. + 19. * Hand - 4. * Swell(T, 22.2, 22.45, 22.5, 22.8);
            Hero.Twist = 13. * Hand;
            Hero.Bank = 1.5 * sin(T * .8 + .6);
            Hero.Hands = V::ZeroVector;
            Hero.Strain = Hero.Haul = Hero.Reeling = 0.;
            Hero.Heave = (2.6 * Tired - .3) * sin(T * 2.9);
            Hero.Weight.Z = -3. * Rests + 1.2 * Tired * sin(T * 2.9 + .5);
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
        Hero.Weight += V(84. * Level.X, 84. * Level.Y, 0.);
        Hero.Bank -= .8 * Side;
        Hero.Lean += .8 * Fore;
        if (!Dawn && !Away)
        {
            const double Step = .1;
            const double Heave = T - Step > Since ? (this->Craft(T).GetLocation().Z - 2. * this->Craft(T - Step * .5).GetLocation().Z + this->Craft(T - Step).GetLocation().Z) / FMath::Square(Step * .5) : 0.;
            Hero.Crouch += FMath::Clamp(.02 * Heave, -4., 12.);
        }
        // The head follows it, and the rod and the shoulders turn that way too.
        if (!Away)
        {
            const V Head = Hero.Feet + Hero.Facing().RotateVector(Hero.Weight + V(0., 0., 165. + Taller));
            const V It = Dawn ? FMath::Lerp(Way(T, -70. * Scale).GetLocation(), Hero.Palm + V(40., 30., -10.), Ease(T, 21.6, 22.3) * (1. - .8 * Ease(T, Wide + .6, Wide + 1.6))) : Way(T, -130. * Scale).GetLocation();
            const V D = Hero.Facing().UnrotateVector(It - Head);
            const double Turn = FMath::RadiansToDegrees(atan2(-D.X, D.Y)), Dip = FMath::RadiansToDegrees(atan2(-D.Z, D.Size2D()));
            // Straight overhead there is no side to turn to.
            const double Flat = Ease(D.Size2D() / D.Size(), .1, .5);
            if (!Dawn)
            {
                Hero.Swing = Flat * Taut * FMath::Clamp(.75 * Turn, -48., 48.);
                Hero.Twist = Flat * FMath::Clamp(.42 * Turn, -30., 30.) - 9. * Back(Ribs);
            }
            Hero.Look = Flat * FMath::Clamp(Turn, -68., 68.) - .2 * (Hero.Twist - 10.);
            Hero.Nod = FMath::Clamp(Dip, -46., 26.) - (.35 * (2.8 - 1.1 - 13.5 * Hero.Haul + Hero.Lean) + (Dawn ? 1. : 12.));
        }
        // Never in a wave.
        if (Out.Cut == 0 || Out.Cut == 3 || Out.Cut == 5)
            Cam.Eye.Z = FMath::Max(Cam.Eye.Z, Storm.Level(Cam.Eye.X, Cam.Eye.Y, Now) + 150.);
        // The body of a leap that lands next to you.
        const double Shock = Out.Cut == 5 ? 9. * Swell(T, 14.85, 15., 15.15, 16.) : Out.Cut == 3 ? 4. * Swell(T, 10.4, 10.6, 10.9, 11.8) : 0.;
        Cam.Eye += V(0., sin(T * 53.) * Shock, sin(T * 67. + 1.) * Shock);
        Look = Cam.Target - Cam.Eye;

        // The creature.
        TArray<FTransform> Spine;
        if (!Away)
        {
            for (int I = 0; I <= 26; ++I)
                Spine.Add(Way(T, Scale * FMath::Lerp(-149., 224., I / 26.)));
            // It closes its eyes for a moment under the hand.
            const double Lids = Dawn ? .34 - .1 * Ease(T, 21.6, 22.4) + .42 * Swell(T, Touch + .2, Touch + .75, Touch + 1.15, Touch + 2.) + .7 * Swell(T, Wide + 1.6, Wide + 1.8, Wide + 1.9, Wide + 2.2)
                                     : .1 + .8 * Swell(T, 17.3, 17.36, 17.4, 17.52);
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
        Water->Draw(Sea, Sea->GetMaterial(0), Swells, Middle, Now, Dawn ? 0. : .7, [&](double X, double Y) { return Stir(Away ? 0. : T, X, Y, Spine, Craft); });
        const FLinearColor Sunlight = Beam * float(Light.Sun);
        SeaSkin->SetScalarParameterValue(TEXT("BreezeSeconds"), Now);
        SeaSkin->SetVectorParameterValue(TEXT("Sun"), FLinearColor(Toward.X, Toward.Y, Toward.Z));
        SeaSkin->SetVectorParameterValue(TEXT("Light"), Dawn ? Sunlight * .22f : Beam * float(.27 + .8 * Power));
        SeaSkin->SetVectorParameterValue(TEXT("Glass"), Dawn ? FLinearColor(.006f, .014f, .014f) : FLinearColor(.045f, .19f, .155f));
        // Seen from straight above, the sea shows its own color.
        SeaSkin->SetVectorParameterValue(TEXT("Deep"), Out.Cut == 2 ? FLinearColor(.07f, .155f, .145f) : FLinearColor(.006f, .016f, .018f));
        SeaSkin->SetScalarParameterValue(TEXT("Rain"), Gain);
        SeaSkin->SetScalarParameterValue(TEXT("Chop"), Dawn ? .28 : 1.);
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

        // The skiff and its lantern, which swings.
        const FTransform At(Craft.GetRotation(), Craft.GetLocation() + District);
        Boat->SetWorldTransform(At);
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

    void Weather(double T, double Now, double Gain, double Power, double Shown, int Which, const Shot &Out, V Look, V Bolt, const FTransform &Craft, bool Away)
    {
        const V Eye = Out.Camera.Eye;
        const FLinearColor Pale = FLinearColor(.105f, .14f, .165f) + FLinearColor(.75f, .88f, 1.f) * float(1.25 * Power);
        Mesh Drops(false), Fine(false), Fire(false);
        Spume Foam;
        if (Gain > 0.)
            Pour(Fine, T, Eye, Look, V(190., -260., 0.), Out.Cut == 2 ? 300 : int(1050 * Gain), Pale * 1.7f);
        Fine.Apply(Rain, Rain->GetMaterial(0));
        if (!Away && T < Calm)
        {
            for (const Spout &S : Spouts)
                if (T < Haul || S.At >= Haul)
                    Throw(Foam, S, Now, Eye, Pale);
            for (const Crown &C : Crowns)
                if (T < Haul)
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

#include "LeviathanCues.h"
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
using namespace StormCues;
constexpr double Tau = UE_DOUBLE_PI * 2.;
const V Up(0., 0., 1.);

// The shots of the sequence, in order.
enum EView
{
    Open = 1,
    Toil, // The hero at the crank.
    Keel,  // Straight down on the skiff, with the shadow below it.
    Quiet,
    Leap,
    Belly,
    Plunge,
    Drag,
    Tire,
    Hand,
    Dawn
};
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
         + Ease(T, Fall + .99, Fall + 1.27) * (1. - .8 * Ease(T, Yield + 1.8, Morning));
}
// The last two runs tow the skiff a moment after the brake slips.
double Towed(double T)
{
    static constexpr Mark Tow[] = {{Haul, 0.}, {21.9, 150.}, {22.65, 580.}, {24.55, 760.}, {25.37, 1270.}, {Morning, 1500.}};
    return T < Haul || T >= Morning ? 0. : Track(Tow, T);
}

struct Landed final : Film
{
    Script Lines{{{TEXT("Close"), Close}, {TEXT("Below"), Below}, {TEXT("Listen"), Listen}, {TEXT("Breach"), Breach}, {TEXT("Under"), Under},
                  {TEXT("Fall"), Fall}, {TEXT("Haul"), Haul}, {TEXT("Yield"), Yield}, {TEXT("Morning"), Morning}, {TEXT("Touch"), Touch},
                  {TEXT("Wide"), Wide}, {TEXT("Rest"), Rest}}};
    Mesh Hull{false}, Lit{false}, Dome{false};
    Mesh Bed{false}, Forks{false}, Wheel{false}, Handle{false}, Barb{false};
    UProceduralMeshComponent *Mount = nullptr, *Swivel = nullptr, *Drum = nullptr, *Lever = nullptr, *Hook = nullptr;
    UProceduralMeshComponent *Bow = nullptr, *Wet = nullptr;
    Tide Storm{205., 5200., 24., .8, 9, 5}, Glassy{13., 1500., 70., .7, 7, 11};
    TUniquePtr<Sheet> Surf;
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
    V Middle = District; // Of the set, in the world.
    UMaterialInstanceDynamic *SeaSkin = nullptr, *SkySkin = nullptr, *StrokeSkin = nullptr, *Hide = nullptr, *MistSkin = nullptr;
    UPoseableMeshComponent *Beast = nullptr;
    UPointLightComponent *Lantern = nullptr, *Spark = nullptr;

    void Cast(const Role &Who) override
    {
        const Measure Size(Who.Now.Body);
        Taller = Size.Taller;
        Broader = 9.8 * (Size.Broad - 1.);
        // The deck lifts the shoulders away from the hand, so slender ones stand closer.
        Nearer = Size.Nearer + 20. * FMath::Clamp(1. - Size.Broad, 0., 1.);
    }
    const TCHAR *Sequence() const override { return TEXT("/Game/Scenes/S_Leviathan.S_Leviathan"); }
    bool Cue(const TMap<FName, double> &Cues, const Trek &) override
    {
        if (!Lines.Read(Cues))
            return false;
        // The words keep to the story too.
        Said[0] = {Lines.Now(.9), Lines.Now(4.07), TEXT("Ten times it has slipped away.")};
        Said[1] = {Lines.Now(Haul + .4), Lines.Now(Yield + 1.65), TEXT("This time, the line holds.")};
        Said[2] = {Lines.Now(Touch - .38), Lines.Now(Wide - .67), TEXT("The storm goes quiet under your hand.")};
        return true;
    }
    double Length() const override { return Lines.Now(Rest); }
    const TCHAR *Title() const override { return TEXT("THE STORM LEVIATHAN"); }
    double TitleAt() const override { return Lines.Now(Wide + .9); }
    double TitleX() const override { return 1096.; }
    Caption Said[3] = {};
    TConstArrayView<Caption> Captions() const override { return Said; }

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
    FTransform Jump(double T, double A) const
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
    static double Spent(double T) { return Ease(T, Haul + 1.2, Morning - .3); }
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
            return Jump(Flown(T), A);
        if (T < Morning)
        {
            const double Tired = Spent(T), Fight = 1. - Tired, Age = T - Haul;
            const double Near = FMath::Lerp(1180., 860., Ease(T, Haul, Morning - .6));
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
        Tide SeaState = T >= Morning ? Glassy : Storm;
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
            else if (T < Morning)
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
            const double Rough = T < Morning ? 1. - .95 * Swell(T, 9.2, Listen, Breach, Breach + .6) : .12;
            R.Foam += Rough * .8 * exp(-FMath::Max(0., -In) / 34.) * (.45 + .55 * Slide(-100., 300., Local.X));
            R.Lift -= 95. * Slide(-1., 7., In);
            // A crest that is higher than the rail is parted by the hull.
            const double Edge = Craft.TransformPosition(V(Local.X, FMath::Sign(Local.Y) * Skiff::Beam(Local.X), Skiff::Rail(Local.X) - 34.)).Z;
            const double Above = SurfaceNow.Level(X, Y, T) + FMath::Max(0., R.Lift) - Edge;
            if (Above > 0. && In < 7.)
                R.Lift -= Above * Slide(-150., -20., In), R.Foam *= 1. - .6 * Slide(-150., -20., In);
        }
        // Torn water behind it while it is towed.
        if (T >= Haul && T < Morning)
        {
            const double Behind = -Local.X - 200., Fast = .25 + .75 * FMath::Clamp((Towed(T) - Towed(T - .2)) / 110., 0., 1.);
            if (Behind > 0. && Behind < 1500.)
                R.Foam += .85 * Fast * exp(-Behind / 620.) * Slide(1.25, .7, FMath::Abs(Local.Y) / (92. + .3 * Behind)) * (.6 + .4 * sin(Local.Y * .07 + Behind * .02));
        }
        return R;
    }

    // The skiff while nobody is there to see the story.
    FTransform Adrift(double T) const { return Storm.Float(V::ZeroVector, Bearing(0.), Skiff::Long * .86, Skiff::Beam(0.), T); }
    FTransform Craft(double T) const
    {
        if (T >= Morning)
        {
            FTransform F = Glassy.Float(V::ZeroVector, 180., 210., 90., T);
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
        Surf = MakeUnique<Sheet>();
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

        TArray<double> Bolts;
        for (const Flash &F : Flashes)
            Bolts.Add(F.At);
        // Count the teeth passing the pawl during each pull. The drum runs
        // free while the creature is in the air.
        TArray<Tooth> Ratchet;
        constexpr double Step = Tau * 26.6 / 26.;
        for (double At = 0.; At < Morning; At += .005)
        {
            const double Then = Payout(At), Next = Payout(At + .005);
            if ((At < Listen || At > Fall + .95) && floor(Then / Step) != floor(Next / Step))
                Ratchet.Add({At, FMath::Clamp(FMath::Abs(Next - Then) * 1.5, .4, 1.)});
        }
        ScoreStorm(Sound, Lines, Bolts, Ratchet);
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
        Wet = Stage.Put(None, Set::EPaint::Solid, false, Here);
        Glow = Stage.Put(Lit, Set::EPaint::Solid, false, Here);
        Halo = Stage.Put(None, Set::EPaint::Glow, false, Here);
        Sea = Stage.Put(None, Set::EPaint::Water, false, Here);
        Sea->ClearAllMeshSections();
        Sky = Stage.Put(Dome, Set::EPaint::Heaven, false, Here);
        Mist = Stage.Put(None, Set::EPaint::Spume, false, Here);
        Rain = Stage.Put(None, Set::EPaint::Glow, false, Here);
        Stroke = Stage.Put(None, Set::EPaint::Trail, false, Here);
        SeaSkin = Stage.Skin(Sea);
        SkySkin = Stage.Skin(Sky);
        MistSkin = Stage.Skin(Mist);
        StrokeSkin = Stage.Skin(Stroke);
        // All of a stroke is there at once.
        StrokeSkin->SetScalarParameterValue(TEXT("Reach"), 1000.f);
        for (auto *Part : {Rain, Halo, Stroke})
            Part->SetVisibleInRayTracing(false);
        Beast = Stage.Creature({TEXT("StormLeviathan"), 142., 193., 16.});
        Hide = Beast ? Stage.Skin(Beast) : nullptr;
        Lantern = Stage.Lamp(V::ZeroVector, 1500., FLinearColor(1.f, .52f, .18f), true);
        Lantern->SetSourceRadius(6.f);
        Spark = Stage.Lamp(V::ZeroVector, 900., FLinearColor(.42f, .78f, 1.f), false);
        // The stage of the game has no root, and the one in the editor has moved.
        if (const auto *Root = Lantern->GetAttachParent())
            Middle = Root->GetComponentLocation() + District;
    }

    // The two moments between which the skiff is somewhere else. Nothing that is
    // late may look back across them.
    static double Since(double T) { return T >= Morning ? Morning : T >= Haul ? Haul : 0.; }

    // Where the struggle has got to in the legs, the chest or the arms. The direction
    // of each stroke decides which end leads, including the part of a pull before it
    // passes upright.
    static double Won(double T, double Back, double Drag)
    {
        double Pose = Struggle[0].Value;
        for (int I = 1; I < UE_ARRAY_COUNT(Struggle) && Struggle[I - 1].At < T; ++I)
        {
            const Mark A = Struggle[I - 1], B = Struggle[I];
            Pose += (B.Value - A.Value) * Ease(T - (B.Value > A.Value ? Back : Drag), A.At, B.At);
        }
        return Pose;
    }
    static double Shake(double T) { return T >= Morning ? 0. : sin(T * 37.) * FMath::Max(0., Won(T, .12, 0.)) * Tension(T); }
    // How far the lever has gone over, in degrees from upright.
    static double Cranked(double T, bool Away)
    {
        const double Arms = Won(T, .12, 0.);
        return Away ? 24. + 3. * sin(T * 1.8) : T >= Morning ? 55. : 23. + 42. * FMath::Max(0., Arms) - 17. * FMath::Max(0., -Arms) + Shake(T);
    }
    // The mount follows the line round.
    static double Swung(double T) { return 10. * sin(T * .93) * (1. - Ease(T, Below, Listen)) + 18. * Swell(T, Under, Fall, Fall + .6, Haul); }
    // How far the chain hangs down when nothing pulls at it.
    static double Slack(double T)
    {
        return T < Below ? 0. : T < Breach ? 340. * Ease(T, 9.24, 10.55) : T < Under ? 340. - 200. * Ease(T, Breach, Breach + .6) :
               T < Fall ? 160. : T < Haul ? 150. * (1. - Ease(T, Fall + .99, Fall + 1.27)) : 0.;
    }
    // Rain in the picture, from none to a downpour.
    static double Raining(double T)
    {
        return T < Below ? 1. : T < Listen ? .7 - .58 * Ease(T, Below, Listen) : T < Breach ? .12 : T < Fall ? .9 : T < Yield ? 1. : T < Morning ? 1. - .6 * Ease(T, Yield, Morning) : 0.;
    }

    // The sequence has the hero's place and performance on the boards. The sea carries
    // them, and the hero gives with it.
    void Ride(double T, bool Away, const FTransform &Hulled, Actor &H) const
    {
        const bool Ashen = !Away && T >= Morning;
        H.Feet = Hulled.TransformPosition(H.Feet);
        H.Deck = Hulled.Rotator();
        // The boots stay on the boards, however the skiff lies.
        H.Aloft = 1.;
        // Knees and hips keep the head over the boots. The body is always a
        // little late, so it sways after every wave.
        Actor Then = H;
        if (!Away)
            Then.Deck = Craft(FMath::Max(T - .13, Since(T))).Rotator();
        const V Level = Then.Facing().UnrotateVector(Up);
        const double Side = FMath::RadiansToDegrees(asin(Level.X)), Fore = FMath::RadiansToDegrees(asin(Level.Y));
        const double Balance = Ashen ? 84. : 13.;
        H.Sway += V(Balance * Level.Y, -Balance * Level.X, 0.);
        H.Bank -= .8 * Side;
        H.Lean += (Ashen ? .8 : .18) * Fore;
        if (Ashen || Away)
            return;
        constexpr double Step = .1;
        const double Heave = T - Step > Since(T) ? (Craft(T).GetLocation().Z - 2. * Craft(T - Step * .5).GetLocation().Z + Craft(T - Step).GetLocation().Z) / FMath::Square(Step * .5) : 0.;
        H.Sway.Z -= FMath::Clamp(.02 * Heave, -4., 12.);
    }

    void Dress(double Second, Shot &Out) override
    {
        const bool Away = Second < 0.;
        const double T = Away ? -Second : Lines.Story(Second);
        const bool Still = !Away && T >= Morning;
        const double Now = !Away && T >= Breach && T < Haul ? Flown(T) : T;
        const Tide Swells = Away ? Storm : Surface(T);
        const FTransform Hulled = Away ? Adrift(T) : Craft(T);
        Lens &Cam = Out.Camera;
        Mood &Light = Out.Light;

        // The hero.
        Actor &Hero = Out.Hero;
        const double Angle = Cranked(T, Away), Taut = Still || Away ? 0. : Tension(T);
        const FTransform Rig(Hulled.GetRotation() * FRotator(0., Away ? 0. : Swung(T), 0.).Quaternion(), Hulled.TransformPosition(Tackle::Foot + Up * Tackle::Top));
        if (Still)
        {
            // A shorter arm takes a longer step.
            const double Go = Ease(T, Morning + .25, Morning + 1.12), One = Ease(T, Morning + .2, Morning + .69), Two = Ease(T, Morning + .64, Morning + 1.12);
            Hero.Feet.Y -= Nearer * Go;
            Hero.Rear.Y += Nearer * (Two - Go);
            Hero.Lead.Y += Nearer * (One - Go);
            // The skiff rises and falls, and the hand strokes the skin as it does.
            Hero.Palm.Z += .85 * Hulled.GetLocation().Z * Hero.Reach;
            Hero.Lean += .3 * (Nearer - 20.) * Hero.Reach;
        }
        else
            Hero.Feet += FRotator(0., Hero.Heading, 0.).Vector() * (Nearer * .39);
        Ride(T, Away, Hulled, Hero);
        // The cloak and scarf stay out of the lens while it looks up from the deck.
        Hero.Gale = Still ? .5 : Away ? 1.3 : Out.Cut == Belly ? .3 : 1.3 - .95 * Swell(T, 9.5, Listen, Breach, Breach + .5);
        if (!Still)
        {
            Hero.Give = 1.;
            Hero.Hilt = Rig.TransformPosition(Tackle::Grip(Angle, -1));
            Hero.Palm = Rig.TransformPosition(Tackle::Grip(Angle, 1));
            Hero.Wrist = FRotator(0., 90., 90.);
            Hero.Steel = Hero.Facing() * FRotator(0., -90., 90.).Quaternion();
            Hero.Left.Grip = Hero.Right.Grip = 1.;
        }

        // The cameras were set up for the first body.
        if (!Away && (Out.Cut == Toil || Out.Cut == Quiet || Out.Cut == Tire))
            Cam.Eye.Z += Taller, Cam.Target.Z += Taller;
        else if (!Away && (Out.Cut == Belly || Out.Cut == Drag))
        {
            const V Beside = Hulled.TransformVector(V(0., Out.Cut == Belly ? -Broader : Broader, Taller));
            Cam.Eye += Beside, Cam.Target += Beside;
        }
        else if (!Away && Out.Cut == Hand)
            Cam.Target.Z += Taller;

        // Lightning, over the light that the sequence has. A player who reduced motion
        // gets the storm without it.
        double Power = 0., Yaw = 60., Shown = 0.;
        int Which = 0;
        if (!Still && !Gentle)
            for (int I = 0; I < UE_ARRAY_COUNT(Flashes); ++I)
            {
                const double P = Away ? .7 * Glare(Flashes[I], FMath::Fmod(T, 23.)) : Glare(Flashes[I], T);
                if (P > Power)
                    Power = P, Yaw = Flashes[I].Yaw, Shown = Flashes[I].Seen, Which = I;
            }
        const V Bolt = FRotator(0., Yaw, 0.).RotateVector(V(1., 0., .34)).GetSafeNormal();
        const bool Struck = Power > .06;
        const V Toward = Struck ? V(Bolt.X, Bolt.Y, .62).GetSafeNormal() : -FRotator(Light.SunPitch, Light.SunYaw, 0.).Vector();
        if (Struck)
        {
            const FRotator Down = (-Toward).Rotation();
            Light.SunYaw = Down.Yaw;
            Light.SunPitch = Down.Pitch;
        }
        Light.Sun += 15. * Power;
        Light.SunTint = FMath::Lerp(Light.SunTint, FLinearColor(.72f, .83f, 1.f), float(FMath::Min(1., Power * 4.)));
        Light.Sky += 3.2 * Power;
        Light.Air *= float(1. + 1.5 * Power);
        Light.Rim += 4. * Power;
        Light.Bloom += .3 * Power;
        Light.Horizon = SkyRadius * .9;
        Light.Mirror = Out.Cut == Toil || Out.Cut == Tire ? 0. : 1.;
        Out.Sky = Still ? 1 : 0;
        if (!Boat || !Beast)
            return;

        // The creature.
        double Jaw = .1, Spread = .4;
        switch (Away ? 0 : Out.Cut)
        {
        case Leap: Jaw = .8, Spread = 1.; break;
        case Belly: Jaw = .55, Spread = 1.; break;
        case Plunge: Jaw = .4, Spread = 1.; break;
        case Drag: Jaw = .75 + .25 * sin((T - Haul) * 2.9), Spread = .9; break;
        case Tire: Jaw = .5 * (1. - Spent(T)); break;
        case Hand:
        case Dawn: Jaw = .03, Spread = .1; break;
        default: break;
        }
        TArray<FTransform> Spine;
        V Mouth;
        if (!Away)
        {
            for (int I = 0; I <= 26; ++I)
                Spine.Add(Way(T, Scale * FMath::Lerp(-149., 224., I / 26.)));
            // It closes its eyes for a moment under the hand.
            const double Lids = Still ? .34 - .1 * Ease(T, Morning + .9, Touch - .48) + .42 * Swell(T, Touch + .2, Touch + .75, Touch + 1.15, Touch + 2.) + .7 * Swell(T, Wide + 1.6, Wide + 1.8, Wide + 1.9, Wide + 2.2)
                                      : .1 + .8 * Swell(T, Haul + 1.2, Haul + 1.26, Haul + 1.3, Haul + 1.42);
            Hide->SetScalarParameterValue(TEXT("Lid"), FMath::Lerp(.5, -.54, Lids));
            Hide->SetScalarParameterValue(TEXT("Pupil"), Still ? .55 + .3 * Swell(T, Touch + 1.2, Touch + 2.2, 90., 91.) : .9 - .5 * Power);
            const Bestiary::Swim How{Scale, T, Jaw, .5 * Power, Still ? .2 + .3 * sin(T * .9) : .5, Spread, Still ? .15 : 1., Still ? 1. : 0., Lids};
            Bestiary::Lay(Beast, [&](double A) {
                FTransform P = Way(T, A);
                P.AddToTranslation(Middle);
                return P;
            }, How);
            Mouth = Beast->GetBoneLocationByName(TEXT("Hook"), EBoneSpaces::WorldSpace) - Middle;
        }
        else
        {
            // The line goes down into the sea where it will come up.
            const V Deep = Way(0., -130. * Scale).GetLocation();
            Mouth = V(Deep.X, Deep.Y, Storm.Level(Deep.X, Deep.Y, T) - 60.);
        }
        const double Runs = Still ? Swell(T, Touch, Touch + .25, Touch + .9, Wide + .4) : 0.;
        Beast->SetVisibility(!Away && !(T >= Below && T < Breach));
        Hide->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
        Hide->SetScalarParameterValue(TEXT("Storm"), Still ? .16 + .1 * sin(T * 1.1) + .75 * Runs : .8 + .9 * Power);
        Hide->SetScalarParameterValue(TEXT("Scale"), Scale);
        Hide->SetScalarParameterValue(TEXT("Wet"), Still ? .4 : 1.);

        // The sea and the sky.
        const double Rainy = Away ? .8 : Raining(T);
        const V Around = Away ? V(-600., -900., 0.) : V(-Towed(T), 0., 0.);
        Surf->Draw(Sea, Sea->GetMaterial(0), Swells, Around, T, Still ? 0. : .7, [&](double X, double Y) { return Stir(Away ? 0. : T, X, Y, Spine, Hulled, Swells); });
        const FLinearColor Beam = Light.SunTint, Sunward(Toward.X, Toward.Y, Toward.Z);
        SeaSkin->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
        SeaSkin->SetVectorParameterValue(TEXT("Sun"), Sunward);
        SeaSkin->SetVectorParameterValue(TEXT("Light"), Still ? Beam * float(.22 * Light.Sun) : Beam * float(.27 + .8 * Power));
        SeaSkin->SetVectorParameterValue(TEXT("Glass"), Still ? FLinearColor(.006f, .014f, .014f) : FLinearColor(.045f, .19f, .155f));
        // Seen from straight above, the sea shows its own color.
        SeaSkin->SetVectorParameterValue(TEXT("Deep"), !Away && Out.Cut == Keel ? FLinearColor(.07f, .155f, .145f) : FLinearColor(.006f, .016f, .018f));
        SeaSkin->SetScalarParameterValue(TEXT("Rain"), Rainy);
        SeaSkin->SetScalarParameterValue(TEXT("Chop"), Still ? .28 : 1. - .92 * Swell(T, 9.3, Listen, Breach, Breach + .8));
        SeaSkin->SetVectorParameterValue(TEXT("Below"), FLinearColor(.10f, .42f, .5f) * float(1. + 1.4 * Power));
        SkySkin->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
        SkySkin->SetScalarParameterValue(TEXT("Storm"), Still ? 0. : 1.);
        SkySkin->SetVectorParameterValue(TEXT("Sun"), Sunward);
        SkySkin->SetVectorParameterValue(TEXT("Light"), Still ? Beam * 1.1f : FLinearColor(.4f, .5f, .6f));
        // The storm has gone past, and still flickers on the horizon.
        const double Beyond = Still && !Gentle ? .8 * FMath::Max(Glare({Wide + 1.1, 1., 0., 0.}, T), Glare({Wide + 3.6, .6, 0., 0.}, T)) : Power;
        const V Strikes = Still ? V(-.8, .3, .12).GetSafeNormal() : Bolt;
        SkySkin->SetVectorParameterValue(TEXT("Bolt"), FLinearColor(Strikes.X, Strikes.Y, Strikes.Z, Beyond));
        MistSkin->SetVectorParameterValue(TEXT("Sun"), Sunward);
        MistSkin->SetVectorParameterValue(TEXT("Light"), Beam * float(.13 + .95 * Power));

        // The skiff and its lantern.
        const FTransform At(Hulled.GetRotation(), Hulled.GetLocation() + Middle);
        Boat->SetWorldTransform(At);
        Mesh Wash(false);
        const FTransform Was = Away ? Hulled : Craft(FMath::Max(T - .13, Since(T)));
        const V Vertical = Was.GetRotation().UnrotateVector(Up);
        Skiff::Bilge(Wash, -1.4, -8. * Vertical.X, -14. * Vertical.Y, T);
        Wet->SetWorldTransform(At);
        Wash.Apply(Wet, Wet->GetMaterial(0));
        WorkGear(At, Rig, Mouth, Angle, Taut, Away ? 0. : Slack(T), Away ? 0. : T, Still, Away ? 0 : Out.Cut);
        Glow->SetWorldTransform(At);
        Halo->SetWorldTransform(At);
        const double Burn = (Still ? .4 : 1.) * (1. + .07 * sin(T * 9.) + .05 * sin(T * 15.7));
        // A little inboard. Closer to its post, half the sea would lie in shadow.
        Lantern->SetWorldLocation(At.TransformPosition(Skiff::Lantern + V(-24., 0., -4.)));
        Lantern->SetIntensity(15000. * Burn);
        Lantern->SetCastShadows(!Away && !Still && Out.Cut != Open && Out.Cut != Keel && Out.Cut != Leap);
        {
            Mesh M(false);
            const V Sight = Hulled.InverseTransformPosition(Cam.Eye) - Skiff::Lantern;
            const V Across = (Sight ^ Up).GetSafeNormal(), Rise = (Across ^ Sight).GetSafeNormal();
            M.Glow(Skiff::Lantern + Sight.GetSafeNormal() * 14., Across * 46., Rise * 46., Finish(0xff9a3a, 1., 0., float(.5 * Burn)));
            M.Glow(Skiff::Lantern + Sight.GetSafeNormal() * 14., Across * 150., Rise * 150., Finish(0xff7a28, 1., 0., float((Still ? .03 : .09) * Burn)));
            M.Apply(Halo, Halo->GetMaterial(0));
        }

        Weather(T, Now, Rainy, Power, Shown, Which, Out, Cam.Target - Cam.Eye, Bolt, Hulled, Away);
        // What passes from the creature into the hand.
        const double Charge = Still ? Swell(T, Touch, Touch + .12, Touch + .7, Touch + 2.1) : 0.;
        Spark->SetWorldLocation(Middle + Palm + V(5., -24., 15.));
        Spark->SetIntensity(1300. * Charge * (Gentle ? .65 : .65 + .35 * sin(T * 47.) * sin(T * 31.)));
    }

    void WorkGear(const FTransform &HullAt, const FTransform &Rig, V Mouth, double Angle, double Load, double Slack, double T, bool Still, int Cut)
    {
        const FTransform Seat(Rig.GetRotation(), Rig.GetLocation() + Middle);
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
        const V End = Still ? Curve.Tip - Up * 161. : Pull;
        const V Way = (End - Curve.Tip + Up * (4. * Slack)).GetSafeNormal();
        const V Eye = End - Way * 83.;
        Hook->SetWorldTransform(FTransform(Seat.GetRotation() * Way.Rotation().Quaternion(), Seat.TransformPosition(Eye)));
        const bool Near = Cut == Toil || Cut == Tire || Cut == Quiet;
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
            Pour(Fine, T, Eye, Look, V(190., -260., 0.), !Away && Out.Cut == Keel ? 300 : int(1050 * Gain), Pale * 1.7f);
        // Hot iron flakes fly from the brake, then fall with their own weight.
        if (!Away && T < Morning)
        {
            FRandomStream Pick(802);
            const V Across = (Look ^ Up).GetSafeNormal();
            const V Start = Drum->GetComponentLocation() - Middle + Drum->GetRightVector() * -21. - Up * 24.;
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
        if (!Away && T < Morning)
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
            const FTransform F = Jump(Born, A);
            const double Tail = (A / Scale + 149.) / 373., Girth = Scale * (Tail < .3 ? 34. : FMath::Lerp(36., 6., (Tail - .3) / .7));
            const V Start = F.TransformPosition(V(Girth * sin(Round), 0., -Girth * .8 * cos(Round)));
            if (Start.Z < 0.)
                continue;
            const V Speed = (Jump(Born + .02, A).GetLocation() - F.GetLocation()) / .02 * .55 + Wild * 150.;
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

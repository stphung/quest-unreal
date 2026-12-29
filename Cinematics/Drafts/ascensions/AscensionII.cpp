#include "AscensionSet.h"
#include "Async/ParallelFor.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "QuestTerrainArt.h"
#include "Scenery.h"

// The lake of the first Ascension on another night, black and thick with fog.
// The wings have been lying under it all along, and they are heavy. The hero
// walks east (+X). The moon and the houses are to their left (-Y).
namespace Cinema
{
void HauledWingsScore(TArray<int16> &Out, double Seconds, TConstArrayView<double> Steps);

namespace HauledWings
{
using namespace Ascent;
using Meadow::Terra::Blend;

constexpr double Halt = 2.9, Above = 3.8, Stir = 5.2, Level = 7.4, Grasp = 8.9, Slip = 9.3, Pull = 9.9, Snap = 10.75;
constexpr double Close = 12., Strain = 12.95, Tear = 14.3, Stagger = 14.6, Behind = 15.8, Beat = 16.9, Descend = 19.;
constexpr double Land = 19.5, Shake = 20.75, Lit = 21.55, Rest = 23.;
constexpr double Lagoon = 1400.; // The part of the lake that can move.
constexpr double Bank = 2500.;   // Inside this wall of fog until it opens.
constexpr double Asleep = -95.;  // How deep the wings lie.

struct Mark
{
    double At, To;
};
// Through every mark in turn without overshooting. It rests only where the
// movement turns round or where two marks are the same.
double Along(double T, std::initializer_list<Mark> Marks)
{
    const Mark *M = Marks.begin();
    const int Last = int(Marks.size()) - 1;
    if (T <= M[0].At)
        return M[0].To;
    if (T >= M[Last].At)
        return M[Last].To;
    int I = 0;
    while (T >= M[I + 1].At)
        ++I;
    const auto Slope = [&](int J) { return (M[J + 1].To - M[J].To) / (M[J + 1].At - M[J].At); };
    const auto Pace = [&](int J) {
        if (J == 0 || J == Last)
            return 0.;
        const double A = Slope(J - 1), B = Slope(J);
        return A * B <= 0. ? 0. : 2. * A * B / (A + B);
    };
    const double Long = M[I + 1].At - M[I].At, U = (T - M[I].At) / Long, W = 1. - U;
    return M[I].To * (1. + 2. * U) * W * W + Pace(I) * Long * U * W * W + M[I + 1].To * U * U * (3. - 2. * U) -
           Pace(I + 1) * Long * U * U * W;
}

struct Film2 final : Film, NightLake
{
    Meadow::Outfit Worn, Before;
    Wing Wings[8];
    Mesh Bed{false}, Wall{false}, Lamplight{false};
    TArray<Finish> WaterDye;
    TArray<double> Steps;
    UProceduralMeshComponent *SkyPart = nullptr, *StarPart = nullptr, *ShorePart = nullptr, *ReedPart = nullptr, *LakePart = nullptr;
    UProceduralMeshComponent *BedPart = nullptr, *WallPart = nullptr, *LampPart = nullptr;
    UProceduralMeshComponent *Pool = nullptr, *Points = nullptr, *Spray = nullptr, *Lines = nullptr;
    UMaterialInterface *Paint = nullptr;
    UPointLightComponent *Hearth = nullptr;

    double Length() const override { return Rest; }
    double TitleAt() const override { return 19.9; }
    const TCHAR *Title() const override { return TEXT("ASCENSION II"); }
    TConstArrayView<Caption> Captions() const override
    {
        static constexpr Caption Spoken[] = {{4.4, 7., TEXT("They were always yours.")}};
        return Spoken;
    }
    void Cast(const Role &Part) override
    {
        // The film brings its own level, so that a hero at ten sees two.
        Worn = Before = Part.Now;
        Worn.Ascension = 2;
        Before.Ascension = 1;
    }
    const Meadow::Physique &Body() const { return Meadow::Build(Worn.Body); }
    // From the rig, with its sword arm on -X and its face to +Y, to the scene.
    static V Scene(V P) { return V(P.Y, -P.X, P.Z); }
    static FQuat ToScene() { return FRotator(0., -90., 0.).Quaternion(); }

    // --------------------------------------------------------------- the wings

    // How high the fists are over the water. Everything that is lifted hangs
    // on this: the wings, the skin of the lake and the back that pulls.
    static double Fist(double T)
    {
        const double Fight = .8 * sin(T * 41.) * (Swell(T, Pull, Pull + .2, Snap - .1, Snap) + Swell(T, Strain, Strain + .2, Tear - .1, Tear));
        return Fight + Along(T, {{Grasp, -42.}, {Slip + .1, -41.}, {Pull, -36.}, {10.25, 12.}, {10.6, 33.}, {Snap, 34.}, {11.02, -64.}, {11.3, -61.},
                                 {12.2, -58.}, {Strain, -50.}, {13.5, 9.}, {13.68, 11.}, {13.8, 5.}, {14.12, 58.}, {Tear, 88.}});
    }
    V Back(const Actor &H) const
    {
        const auto &B = Body();
        return H.Feet + H.Sway + V(B.Cape.Y - 42. * B.Reach + 49. * H.Kneel, 0., B.Cape.Z - 34. * B.Reach - 70. * H.Kneel);
    }
    // They lie flat with the front edge ahead. The haul stands them up and
    // brings them round to the shoulders. Nothing of them is ever scaled.
    FTransform Spread(double T, const Actor &H, int S, int Row) const
    {
        const double D = T - (3 - FMath::Min(Row, 3)) * .05 - S * .03;
        const double On = Ease(T, Tear + .02, Tear + .85), Flat = 1. - Ease(D, Tear, Tear + .8);
        const double Breath = 4.5 * Swell(D, Stir, Stir + .9, Stir + 1., Stir + 2.1);
        const double Rattle = 11. * sin((D - Shake) * 34.) * Swell(D, Shake, Shake + .12, Shake + .25, Shake + .95);
        const double Roll = Breath + Rattle +
            Along(D, {{Pull, 0.}, {Tear, -9.}, {Tear + .7, -33.}, {15.3, -38.}, {16.1, -34.}, {16.72, 41.}, {Beat, 38.}, {Beat + .23, -43.}, {17.45, -31.},
                      {17.95, 26.}, {18.2, -24.}, {18.7, 6.}, {Descend, 27.}, {19.2, -17.}, {19.38, 23.}, {Land + .12, -12.}, {20.2, -4.}, {Shake, 6.}, {21.7, -3.}}) +
            2.2 * sin(D * 1.4 + .5 * S) * On;
        const double Fold = Along(D, {{Tear, 0.}, {15., 38.}, {16.1, 41.}, {16.7, 2.}, {18.8, 6.}, {19.6, 15.}, {20.6, 58.}, {Shake + .3, 34.}, {21.9, 51.}, {Rest, 47.}}) +
            1.5 * sin(D * 1.1);
        const double Deep = T < Grasp ? Asleep + 9. * Swell(T, Stir, Stir + 1., Stir + 1.2, Stir + 2.3) : FMath::Max(Asleep - 15., Fist(T) - 45.);
        const V Below(4., 0., T < Grasp ? Deep : FMath::Lerp(Asleep, Deep, Ease(T, Grasp, Grasp + .3)));
        const V Joint = Back(H) + Across * (S * Body().GuardArm.X * .58);
        const V Root = FMath::Lerp(Below, Joint, On) + V(38., 29. * S, 16.) * sin(Pi * On);
        const auto Turn = [](V Axis, double Degrees) { return FQuat(Axis, FMath::DegreesToRadians(Degrees)); };
        return FTransform(Turn(Across, 90. * Flat) * Turn(Up, S * Fold) * Turn(East, S * Roll), Root);
    }
    // Where a fist holds the front edge, on the wing itself.
    V Hold(int S) const { return V(-43., 58. * S * Body().Reach, 27.); }

    // ---------------------------------------------------------------- the hero

    static void Walk(double T, Actor &H)
    {
        const double Left = FMath::Max(0., Halt - T);
        const double Way = 122. * (Left > .8 ? Left - .4 : Left * Left / 1.6);
        // Two short steps under the weight, and half a one after the landing.
        const double Reel = 126. * Ease(T, Stagger, 15.72), Catch = 27. * Ease(T, Land + .1, Land + .6);
        H.Feet = V(Reel + Catch - Way, 0., 0.);
        H.Steps = 8. + H.Feet.X / Actor::StepLength;
        H.Walk = Ease(Left, .01, .7) + .8 * Swell(T, Stagger, Stagger + .2, 15.4, 15.75) + .7 * Swell(T, Land + .08, Land + .22, Land + .45, Land + .7);
    }
    static double Aloft(double T)
    {
        if (T < Beat || T >= Land)
            return 0.;
        if (T >= Descend)
        {
            // The braking strokes take speed out of it. It still ends hard.
            const double U = (T - Descend) / (Land - Descend);
            return 245. * (1. - U) * (1. - .45 * U);
        }
        const double U = (T - Beat) / (Descend - Beat);
        return 720. * U * (2. - U) * Ease(T, Beat, Beat + .3);
    }
    void Move(double T, Actor &H) const
    {
        const double Arm = Body().Reach;
        Walk(T, H);
        H.Gear = T < Descend ? &Before : &Worn;
        H.Feet.Z = H.Airborne = Aloft(T);
        H.Stow = 1.;
        const double Air = sin(T * 2.05), Pant = sin(T * 5.3);
        const double Fly = Swell(T, Beat + .05, Beat + .3, Land - .1, Land);
        const double See = Swell(T, 2.75, 3.3, Level, 7.9), Spent = Ease(T, Tear + .4, 15.4);
        // Pulling against something that does not move yet, twice.
        const double Haul1 = Swell(T, Slip - .1, Pull, Snap - .04, Snap + .06), Haul2 = Swell(T, Strain - .1, Strain + .5, Tear, Tear + .1);
        const double Effort = FMath::Max(Haul1, Haul2), Tremor = Effort * (sin(T * 43.) + .6 * sin(T * 71.));

        // Down on the right knee, and later low on both legs. The hips keep
        // their height as one becomes the other.
        const double Swap = Ease(T, 12.72, 13.15), Drop = Ease(T, 7.65, 8.3);
        H.Kneel = Drop * (1. - Swap);
        const double Squat = -48. * Swap * (1. - Ease(T, Strain + .1, Tear + .05));
        const double Heavy = Along(T, {{Tear, 0.}, {Tear + .16, 5.}, {14.75, -19.}, {15.05, -9.}, {15.4, -17.}, {15.95, -14.}, {16.66, -43.}, {16.8, -43.},
                                       {Beat + .1, 7.}, {17.4, 0.}, {Land - .1, 0.}, {Land + .13, -37.}, {Land + .3, -31.}, {20.15, -9.}, {20.7, -7.}, {21.5, -4.}, {Rest, -4.}});
        const double Gait = H.Walk * sin(Tau * H.Steps);
        H.Sway = V(Along(T, {{7.7, 0.}, {8.5, 7.}, {Slip, 6.}, {Pull, -7.}, {10.6, -13.}, {Snap, -13.}, {11.02, 19.}, {12.2, 15.}, {Strain, 5.}, {14.1, -9.}, {Tear, -12.},
                             {Tear + .22, -20.}, {14.95, 8.}, {15.8, 7.}, {16.7, 4.}, {17.1, 0.}, {Land, 0.}, {Land + .2, 13.}, {20.3, 5.}, {Rest, 3.}}),
                   1.8 * Gait + 1.1 * Air + .4 * Tremor + 5. * Swell(T, 14.75, 15., 15.1, 15.5) - 3. * Swell(T, 15.3, 15.6, 15.7, 16.1),
                   -1.8 * Gait * Gait + Squat + Heavy - 13. * Swell(T, Snap, 11.02, 11.9, 12.7) + .7 * Air);
        // The back is straight while the legs push. Only the lake bends it.
        H.Lean = 3. + 1.1 * Air + 5. * See + 2.2 * Pant * Spent * (1. - Fly) + .5 * Tremor +
            Along(T, {{7.65, 0.}, {8.5, 39.}, {Slip, 41.}, {Pull, 27.}, {10.6, 6.}, {Snap, 5.}, {11.02, 55.}, {11.35, 50.}, {12.2, 43.}, {Strain, 37.}, {13.6, 23.}, {Tear, -7.},
                      {Tear + .25, -15.}, {14.95, 27.}, {15.35, 19.}, {15.9, 25.}, {16.66, 35.}, {Beat + .12, -9.}, {17.6, 4.}, {18.8, 9.}, {Land, 7.}, {Land + .16, 33.},
                      {20.2, 17.}, {20.7, 14.}, {21.3, 7.}, {Rest, 6.}});
        H.Twist = 5. * Gait - 9. * Swell(T, 11.02, 11.4, 11.9, 12.4) + 7. * Swell(T, 12.1, 12.4, 12.6, 13.) + 6. * Swell(T, 14.7, 14.95, 15.05, 15.4) - 15. * Ease(T, 21.8, 22.5);
        H.Bank = 2.4 * Gait + 6. * Swell(T, 11., 11.15, 11.9, 12.6) - 3. * Swell(T, 14.8, 15., 15.2, 15.6) + .5 * Tremor;
        H.Shrug = 1.2 * Air - 5. * Effort + 5. * Swell(T, Snap, 11., 11.8, 12.6) - 3. * Spent * (1. - Fly) + 2.2 * Pant * Spent * (1. - Fly);
        H.Breath = .5 * Air + .8 * Swell(T, 8.7, 9.2, 9.3, Pull) + .9 * Swell(T, 12.4, 12.85, Strain, 13.4) - .8 * Swell(T, 13.7, 14.1, Tear, 14.6) +
            .75 * Pant * Spent * (1. - Fly) + .7 * Fly;
        H.Look = 4. * sin(T * .9) * (1. - Effort) - 11. * Swell(T, 11.2, 11.5, 11.8, 12.2) + 13. * Swell(T, 17.6, 18.1, 18.6, Descend) * -1. - 55. * Ease(T, 21.75, 22.3);
        H.Nod = 4. + 1.2 * Air + .8 * Tremor +
            Along(T, {{2.5, 0.}, {3.2, 33.}, {7.4, 35.}, {8.6, 24.}, {Slip, 21.}, {Pull, 4.}, {10.6, -9.}, {Snap, -9.}, {11.02, 27.}, {11.5, 20.}, {12.3, 6.}, {Strain, -6.},
                      {Tear, -19.}, {14.6, -14.}, {14.95, 17.}, {15.5, 12.}, {16.6, 20.}, {17.1, -21.}, {17.8, -9.}, {18.6, 9.}, {Land, 15.}, {Land + .2, 26.}, {20.4, 16.},
                      {21.4, 5.}, {22.2, -5.}, {Rest, -5.}});
        H.Tip = 2. * sin(T * 1.2) * (1. - Effort) + 5. * Swell(T, 22.1, 22.7, 24., 25.);
        H.Eyes = FVector2D(-.45 * Ease(T, 21.6, 21.8) * (1. - Ease(T, 22.1, 22.5)), -.7 * See - .3 * Swell(T, 8., 8.5, 9.4, 9.9) + .3 * Haul2);
        H.Lids = FMath::Max3(.45 * Effort, Swell(T, Snap, Snap + .07, 11.05, 11.3), Swell(T, Tear, Tear + .05, 14.4, 14.6));
        for (const double Blink : {1.6, 6.9, 12.15, 15.6, 20.4, 21.35, 22.75})
            H.Lids = FMath::Max(H.Lids, Swell(T, Blink, Blink + .07, Blink + .1, Blink + .21));

        // The feet. The left one stands ahead. The right one slips backwards
        // over the water before anything else gives, and the left one breaks
        // in when the lake pulls back.
        const double Apart = Swell(T, 2.2, Halt, Stagger, Stagger + .2) + Ease(T, 15.6, 15.9), Skid = Swell(T, Slip, Slip + .42, 12.3, 12.7);
        H.Lead.Ahead = (15. * Apart + 11. * Drop * (1. - Ease(T, Stagger, Stagger + .2)) - 15. * Fly) * Arm;
        H.Rear.Ahead = (-9. * Apart - 33. * Skid - 12. * Swap * (1. - Ease(T, Stagger, Stagger + .2)) - 9. * Fly) * Arm;
        H.Lead.Lift = Along(T, {{Snap + .08, 0.}, {11.06, -47.}, {11.3, -44.}, {12.1, -46.}, {12.42, 13.}, {12.62, 0.}}) + 15. * Fly;
        H.Rear.Lift = 6. * Fly;
        H.Lead.Pitch = 30. * Fly;
        H.Rear.Pitch = 43. * Fly;
        H.Gather = .35 * Fly;

        // Both hands are free. The weapon stays in its sling.
        const double Grab = Ease(T, 8.35, Grasp) * (1. - Ease(T, Tear + .16, Tear + .6));
        const double Poise = Ease(T, Tear + .16, Tear + .6) * (1. - Ease(T, 20., 20.9));
        const V Pivot = H.Feet + H.Sway;
        const double Wide = Along(T, {{Tear, 58.}, {14.9, 74.}, {15.7, 50.}, {16.6, 63.}, {17.1, 47.}, {18.6, 55.}, {Land, 72.}, {Land + .3, 67.}, {20.5, 45.}});
        const double High = Along(T, {{Tear, 138.}, {14.9, 121.}, {15.7, 97.}, {16.6, 83.}, {17.1, 90.}, {18.6, 108.}, {Land, 125.}, {Land + .3, 98.}, {20.5, 88.}});
        const double Ahead = Along(T, {{Tear, 20.}, {14.9, 31.}, {16.6, -13.}, {17.1, -11.}, {18.6, 9.}, {Land + .2, 25.}, {20.5, 11.}});
        const auto Place = [&](int S) {
            const V Held = Spread(T, H, S, 0).TransformPosition(Hold(S)), Free = Pivot + V(Ahead, S * Wide, High) * V(Arm, Arm, 1.);
            return FMath::Lerp(Held, Free, Ease(T, Tear + .16, Tear + .6));
        };
        const auto Wrist = [&](int S) {
            const V Way = FMath::Lerp(V(0., -S, 0.), V(.72, -.28 * S, .2), Poise).GetSafeNormal();
            return FRotationMatrix::MakeFromZY(Way, V(.25, 0., 1.)).ToQuat();
        };
        H.Give = H.Reach = FMath::Max(Grab, Poise);
        H.Hilt = Place(1);
        H.Palm = Place(-1);
        H.Steel = Wrist(1);
        H.Wrist = (ToScene().Inverse() * Wrist(-1)).Rotator();
        H.Left.Fist = H.Right.Fist = Grab * Ease(T, Grasp - .15, Grasp + .1);
        H.Left.Open = H.Right.Open = FMath::Max(.7 * Swell(T, 8.2, 8.5, Grasp - .15, Grasp), .55 * Poise);
        H.Left.Spread = H.Right.Spread = .5 * Swell(T, Land - .1, Land + .05, 19.8, 20.4);
    }

    // --------------------------------------------------------------- the water

    // How high the skin stands. It breaks at once.
    static double Skin(double T)
    {
        const double Up1 = T < Slip ? 0. : FMath::Max(0., Fist(FMath::Min(T, Tear)) + 19.) * Ease(T, Pull - .05, Pull + .25);
        return T < Tear ? Up1 : Up1 * exp(-(T - Tear) * 17.);
    }
    static double Surface(double X, double Y, double T)
    {
        const double R2 = X * X + Y * Y;
        if (R2 >= Lagoon * Lagoon)
            return 0.;
        double Z = 0.;
        const double Out = FMath::Abs(Y), High = Skin(T);
        if (High > .05 && Out < 560.)
        {
            // It hangs over the front edge of both wings like a wet cloth,
            // steep on the side of the hero and drawn out ahead.
            const double From = X - 36. + .17 * FMath::Max(0., Out - 60.), Broad = From < 0. ? 21. + .08 * Out : 47. + .17 * Out;
            const double Pleat = 1. + .045 * sin(Out * .19 + X * .02) * Ease(High, 10., 50.);
            Z += 1.24 * High * Pleat * FMath::Pow(1. - Out / 560., 1.7) * (.56 + .44 * Ease(Out, 2., 54.)) * exp(-FMath::Pow(FMath::Abs(From) / Broad, 1.25));
        }
        // Sucked back down after the first haul.
        const double Suck = T - Snap;
        if (Suck > 0. && Suck < 2.4)
            Z -= 21. * exp(-Suck * 2.4) * cos(Suck * 9.) * Ease(Suck, 0., .12) * exp(-R2 / 26000.);
        // One wall of water runs away from the stroke, and a low one from the landing.
        const double R = FMath::Sqrt(FMath::Square(X - (T < Beat ? 20. : 126.)) + Y * Y), Shelf = 1. - Ease(FMath::Sqrt(R2), 950., Lagoon - 20.);
        const auto Ring = [&](double At, double Size, double Speed) {
            const double Age = T - At;
            return Age <= 0. || Age > 3. ? 0. : Size * Ease(Age, 0., .12) * exp(-Age * 1.7) * exp(-FMath::Square((R - 80. - Speed * Age) / (70. + 40. * Age))) * Shelf;
        };
        return Z + Ring(Tear, 21., 520.) + Ring(Beat + .06, 128., 790.) + Ring(Land, 34., 520.);
    }
    static Finish Water(V P)
    {
        // Black, with one torn road of silver toward the moon.
        const V Way = Moon.GetSafeNormal2D();
        const double Off = P.X * Way.Y - P.Y * Way.X, Toward = P | Way;
        const double Breeze = Highland::Broken(float(P.X * .0042), float(P.Y * .0013), 61, 4), Rill = Highland::Broken(float(P.X * .034), float(P.Y * .0061), 17, 3);
        const double Road = exp(-FMath::Square(Off / (260. + .16 * FMath::Max(0., Toward)))) * Ease(Toward, -700., 1300.);
        const double Light = .08 + .22 * Breeze + .95 * Road * Ease(Rill, .4, .66) + .1 * Ease(Rill, .6, .8);
        return Blend(Finish(0x0b1623, .15, .55, .16), Finish(0xb9cfe6, .24, .45, .62), FMath::Clamp(Light, 0., 1.));
    }
    // The pale shape under the boots, as far as black water shows it.
    static double Pale(V P, double T)
    {
        const double Out = FMath::Abs(P.Y), From = P.X - 20. + .32 * Out;
        const double Shape = exp(-FMath::Square(From / (52. + .1 * Out))) * (1. - Ease(Out, 330., 520.));
        return Shape * (.24 * Ease(T, 1.7, 3.2) * (.8 + .2 * sin(T * 1.7 - Out * .012)) * (1. - Ease(T, Tear - .1, Tear)));
    }
    static constexpr int PoolSides = 168, PoolRings = 64;
    static V PoolPoint(int I, int J)
    {
        const double U = J / (PoolRings - 1.);
        return Round(Tau * I / PoolSides) * (Lagoon * U * (.4 + .6 * U));
    }
    void DrawPool(double T) const
    {
        Mesh M(false);
        const double High = Skin(T);
        M.Patch(PoolSides + 1, PoolRings, [&](int I, int J) -> Mesh::PatchSample {
            V P = PoolPoint(I, J);
            P.Z = Surface(P.X, P.Y, T);
            constexpr double E = 5.;
            V N = V(P.Z - Surface(P.X + E, P.Y, T), P.Z - Surface(P.X, P.Y + E, T), E).GetSafeNormal();
            const double Ripple = sin(P.X * .043 + T * 1.5) * cos(P.Y * .031 - T * 1.1);
            N = (N + V(.021 * Ripple, .016 * Ripple, 0.)).GetSafeNormal();
            // Where the skin is thin, the feathers shine through it.
            const double Thin = High > 1. ? .5 * Ease(P.Z, .25 * High, 1.05 * High) * Ease(High, 8., 60.) : 0.;
            return {P, N, Blend(WaterDye[J * (PoolSides + 1) + I], Finish(0x8fb9c9, .13, .25, .3), FMath::Max(Pale(P, T), Thin))};
        });
        M.Apply(Pool, Paint);
    }

    // --------------------------------------------------------------- the place

    static V House(int I)
    {
        constexpr double Far[] = {-3890., -4060., -3940., -4130., -3990., -4080.};
        return V(2300. + 345. * I + 60. * sin(I * 2.3), Far[I] + 330. + 95. * I, 84. + 13. * sin(I * 1.7));
    }
    static constexpr int Second = 2; // The house where a lamp is lit.
    static V Pane(int I) { return House(I) + V(17. - 34. * (I % 2), 95., 16.); }
    void Village()
    {
        const Finish Snow(0xb9d6f4, .86, .01, .5), Slate(0x394464, .83, .08, .3), Timber(0x3d2d36, .84, .03, .2);
        Meadow::Terra::Outcrop(Shore, V(3150., -3640., -130.), V(1450., 520., 210.), Snow.Shade(.74), .3);
        for (int I = 0; I < 6; ++I)
        {
            const V P = House(I);
            const double Size = .84 + .08 * (I * 5 % 4);
            Shore.Block(P, V(106., 90., 84.) * Size, Timber.Shade(.85 + .07 * (I % 4)));
            const double Eaves = P.Z + 80. * Size, Ridge = Eaves + 92. * Size;
            for (const double Y : {P.Y - 88. * Size, P.Y + 88. * Size})
                Shore.Tri(V(P.X - 105. * Size, Y, Eaves), V(P.X + 105. * Size, Y, Eaves), V(P.X, Y, Ridge), Timber, Across * (Y > P.Y ? 1. : -1.));
            for (const int S : {-1, 1})
            {
                const V Slope(P.X + 60. * S * Size, P.Y, Eaves + 40. * Size);
                Shore.Block(Slope, V(86., 118., 9.) * Size, Slate, FRotator(-41. * S, 0., 0.));
                Shore.Block(Slope + Up * 13., V(86., 119., 6.) * Size, Snow, FRotator(-41. * S, 0., 0.));
            }
            Shore.Block(P + V(-46., -30., 150.) * Size, V(13., 14., 46.), Slate);
            // Everybody there is asleep.
            Shore.Block(Pane(I), V(17., 4., 21.), Finish(0x101a2b, .2, .3, .05));
            Pine(Shore, P + V(170. + 40. * (I % 2), -130. - 40. * (I % 3), -60.), 330. + 50. * (I % 3), 71 + I, .24, 15);
        }
        const V Glass = Pane(Second);
        Lamplight.Block(Glass + Across * 2., V(17., 4., 21.), Finish(0xffc765, 1., 0., 3.1));
        Lamplight.Block(Glass + Across * 7., V(1.6, 1.6, 21.), Timber);
        Lamplight.Block(Glass + Across * 7., V(17., 1.6, 1.6), Timber);
    }
    void Bottom()
    {
        // Straight down through the water, to the dark bed.
        Bed.Patch(61, 41, [](int I, int J) -> Mesh::PatchSample {
            const double X = -900. + 45. * J, Y = -1350. + 45. * I, Rough = Highland::Broken(float(X * .006), float(Y * .006), 27, 4);
            return {V(X, Y, -250. + 55. * Rough), Up, Blend(Finish(0x04080f, .9, .02, .1), Finish(0x122033, .9, .02, .16), Rough)};
        });
        // The fog with the moon somewhere behind it.
        const V Glare = Moon.GetSafeNormal();
        Wall.Patch(97, 33, [&](int I, int J) -> Mesh::PatchSample {
            const double A = Tau * I / 96., B = -.04 + 1.6 * J / 32.;
            const V N = Round(A) * cos(B) + Up * sin(B);
            const double Near = FMath::Max(0., N | Glare), Curl = Highland::Broken(float(3.1 * N.X + 5.), float(3.1 * N.Y + 9. * N.Z), 88, 4);
            const double Light = .12 + .3 * FMath::Pow(Near, 3.) + .62 * FMath::Pow(Near, 26.) + .13 * (Curl - .5) + .08 * cos(B);
            return {N * Bank, -N, Blend(Finish(0x1a2432, 1., 0., .5), Finish(0xb4c4d8, 1., 0., .86), FMath::Clamp(Light, 0., 1.))};
        });
    }

    void Draft() override
    {
        Actor Earlier, H;
        for (double T = 0.; T <= 16.; T += .005)
        {
            Walk(T, H);
            if (T > 0. && H.Walk > .02 && int(H.Steps * 2.) != int(Earlier.Steps * 2.))
                Steps.Add(T);
            Earlier = H;
        }
        ParallelFor(4 + int(UE_ARRAY_COUNT(Wings)), [&](int I) {
            if (I == 0)
                HauledWingsScore(Sound, Length() + 1.2, Steps);
            else if (I == 1)
                Horizon();
            else if (I == 2)
            {
                NightLake::Water();
                Village();
                Bottom();
            }
            else if (I == 3)
            {
                WaterDye.Reserve((PoolSides + 1) * PoolRings);
                for (int J = 0; J < PoolRings; ++J)
                    for (int K = 0; K <= PoolSides; ++K)
                        WaterDye.Add(Water(PoolPoint(K, J)));
            }
            else
                Wings[I - 4].Make(I % 2 ? 1 : -1, (I - 4) / 2, 2, 0.);
        }, EParallelForFlags::Unbalanced);
        // This night needs a black lake, with room in the middle for the part
        // that moves.
        Lake = Mesh(false);
        Lake.Patch(PoolSides * 2 + 1, 110, [](int K, int J) -> Mesh::PatchSample {
            const V P = Round(Pi * K / PoolSides) * (Lagoon + 24. * J + .42 * J * J);
            const double Wind = Highland::Broken(float(P.X * .017), float(P.Y * .003), 9, 4);
            return {P, V(0., .06 * (Wind - .5), 1.).GetSafeNormal(), Water(P)};
        });
    }

    void Raise(Set &Stock) override
    {
        using Coat = Set::EPaint;
        const auto Here = FTransform::Identity;
        SkyPart = Stock.Put(Sky, Coat::Solid, false, Here);
        StarPart = Stock.Put(Stars, Coat::Glow, false, Here);
        LakePart = Stock.Put(Lake, Coat::Solid, false, Here);
        ShorePart = Stock.Put(Shore, Coat::Living, false, Here);
        ReedPart = Stock.Put(Reeds, Coat::Living, false, Here);
        BedPart = Stock.Put(Bed, Coat::Solid, false, Here);
        WallPart = Stock.Put(Wall, Coat::Solid, false, Here);
        LampPart = Stock.Put(Lamplight, Coat::Solid, false, Here);
        for (auto &W : Wings)
            for (auto &Group : W.Fans)
                Group.Part = Stock.Put(Group.Plumes, Coat::Solid, true, Here);
        Mesh Empty(false);
        Pool = Stock.Put(Empty, Coat::Solid, false, Here);
        Paint = Pool->GetMaterial(0);
        Points = Stock.Put(Empty, Coat::Glow, false, Here);
        Spray = Stock.Put(Empty, Coat::Smoke, false, Here);
        Lines = Stock.Put(Empty, Coat::Trail, false, Here);
        auto *Gleam = Stock.Skin(Lines);
        Gleam->SetScalarParameterValue(TEXT("Reach"), 1000.f);
        Gleam->SetScalarParameterValue(TEXT("Power"), .8f);
        // The lamp that somebody lights. There is no other light but the moon.
        Hearth = Stock.Lamp(Pane(Second) + Across * 45., 900., FLinearColor(1.f, .62f, .28f), false);
    }

    // -------------------------------------------------------------- the camera

    void Camera(double T, double Now, Shot &Out) const
    {
        auto &Cam = Out.Camera;
        const Actor &H = Out.Hero;
        const double Eye = Body().Visor.Z;
        if (Now < 0.)
        {
            Out.Cut = 9;
            Cam = {V(170., 760., 74. + 5. * sin(Now * .3)), V(90. + 25. * sin(Now * .1), -700., 90.), 50., 1500., 7.};
        }
        else if (T < Above)
        {
            // Low, wide and with the pale moon behind, then in to the hero.
            const double U = Ease(T, .2, Above);
            Out.Cut = 1;
            Cam = {V(200. - 40. * U, 760. - 290. * U, 44. + 12. * U), V(-50. + 62. * U, -20., 108. + 18. * U - 9. * Ease(T, 2.9, 3.8)), 51. - 3. * U, 0., 5.};
        }
        else if (T < Level)
        {
            const double U = (T - Above) / (Level - Above);
            Out.Cut = 2;
            Cam = {V(48., 0., 1010. - 85. * U), V(60., 0., 0.), 62., 0., 8., 2.5 - 5. * U};
        }
        else if (T < Close)
        {
            const double U = Ease(T, Level, 11.6), Hit = T < Snap ? 0. : exp(-(T - Snap) * 7.) * sin((T - Snap) * 38.);
            Out.Cut = 3;
            Cam = {V(352. - 35. * U, 372. - 30. * U, 34. + 2.5 * Hit), V(20., -6., 88. - 11. * Swell(T, Snap, 11.1, 11.8, Close) + 5. * Hit), 45., 0., 5.};
        }
        else if (T < Behind)
        {
            const double Open = Ease(T, Tear - .02, 15.2), Push = Ease(T, Close, Tear);
            Out.Cut = 4;
            Cam = {V(368. - 26. * Push + 285. * Open, 222. + 95. * Open, 63. + 26. * Open), V(16. * (1. - Open) + .8 * H.Feet.X, -9. * Open, .42 * Eye + 31. * Push - Open), 49. + 5. * Open, 0., 4.6};
        }
        else if (T < Descend)
        {
            // Up out of the fog with the hero, and a little slower.
            const double Z = Aloft(T - .05), U = Ease(T, Behind, Descend);
            Out.Cut = 5;
            Cam = {V(-250. - 70. * U, 590. + 90. * U, 96. + .84 * Z), V(H.Feet.X + 60. * U, -40. - 230. * U, 116. + .93 * Z), 63., 0., 7.};
        }
        else
        {
            const double U = Ease(T, Land, 22.6), Hit = T < Land ? 0. : exp(-(T - Land) * 9.) * sin((T - Land) * 47.);
            Out.Cut = 6;
            Cam = {V(45. + 24. * U, 535. - 70. * U, 104. + 6. * U), V(232. + 12. * U, 0., .74 * Eye - 9. * (1. - U) + 5. * Hit), 55. - 3. * U, 0., 6.3};
        }
    }

    // ------------------------------------------------------------- the picture

    void Effects(double T, const Shot &Out)
    {
        const Actor &H = Out.Hero;
        const V Eye = Out.Camera.Eye, View = (Out.Camera.Target - Eye).GetSafeNormal();
        const V Right = (Up ^ View).GetSafeNormal(), High = View ^ Right;
        const bool Under = Out.Cut == 2, Inside = T < Behind;
        SkyPart->SetVisibility(!Inside);
        StarPart->SetVisibility(!Inside);
        ShorePart->SetVisibility(!Inside);
        ReedPart->SetVisibility(!Inside);
        WallPart->SetVisibility(Inside && !Under);
        LakePart->SetVisibility(!Under);
        Pool->SetVisibility(!Under);
        BedPart->SetVisibility(Under);
        // A match, a flame that ducks once, then a steady lamp.
        const double Lamp = Ease(T, Lit, Lit + .12) * (1. - .55 * Swell(T, Lit + .14, Lit + .22, Lit + .26, Lit + .55));
        LampPart->SetVisibility(T >= Lit);
        Hearth->SetIntensity(5200. * Lamp);
        // Black water hides the wings until the skin tears, except from above.
        const bool Shown = Under || T >= Tear;
        for (auto &W : Wings)
        {
            FTransform At = Spread(T, H, W.Side, W.Bank);
            At.AddToTranslation(District);
            for (auto &Group : W.Fans)
            {
                Group.Part->SetVisibility(Shown);
                if (Shown)
                    Group.Part->SetWorldTransform(At);
            }
        }

        Mesh Glow(false), Mist(false), Trails(false);
        const auto Dot = [&](V P, double R, uint32 Color, double Bright) {
            if (Bright > .002 && ((P - Eye) | View) > 12.)
                Glow.Glow(P, Right * R, High * R, Finish(Color, 1., 0., Bright));
        };
        const auto Line = [&](V A, V B, double Half, uint32 Color, double Bright) {
            if (Bright < .002 || ((A - Eye) | View) < 12. || ((B - Eye) | View) < 12.)
                return;
            const V Beside = ((B - A) ^ (A - Eye)).GetSafeNormal() * Half;
            Trails.Ribbon(A, B, Beside, Beside, 0., 0., Finish(Color, 1., 0., Bright));
        };
        const auto Cloud = [&](V P, double R, FLinearColor Dye, double Dense, double Seed) {
            // Never a grey veil right in front of the lens.
            const double Seen = Dense * Ease((P - Eye).Size(), 1.4 * R, 3.6 * R);
            if (Seen > .003)
                Mist.Puff(P, Right * R, High * (R * .62), Dye, float(Seen), float(Seed));
        };
        if (Under)
            Murk(T, Mist);
        else
            Fog(T, Cloud);
        Drops(T, Dot, Line, Cloud);
        Streams(T, Line);
        Rings(T, Trails);
        if (Lamp > 0.)
        {
            Dot(Pane(Second) + Across * 14., 118., 0xff9a3c, .85 * Lamp);
            Line(Pane(Second) + V(0., 420., -92.), Pane(Second) + V(6., 1750., -92.), 26., 0xff9a3c, .2 * Lamp);
        }
        DrawPool(T);
        Glow.Apply(Points, Points->GetMaterial(0));
        Mist.Apply(Spray, Spray->GetMaterial(0));
        Trails.Apply(Lines, Lines->GetMaterial(0));
    }
    // Two thin layers of dark water over the wings, seen from above.
    void Murk(double T, Mesh &Mist) const
    {
        const auto Sheet = [&](V P, double X, double Y, double Dense, double Seed) {
            Mist.Puff(P, Across * Y, East * X, FLinearColor(.035f, .07f, .11f), float(Dense), float(Seed));
        };
        for (int I = 0; I < 11; ++I)
        {
            const double A = I * 2.4, Drift = 34. * sin(T * .35 + I);
            Sheet(V(150. * sin(A) + Drift, -520. + 104. * I, -9. - I), 290., 330., .42, I * .71);
        }
    }
    // It lies on the lake as round banks. The stroke drives all of them away in
    // one ring, over the shore and between the trees.
    template <typename Puff> void Fog(double T, const Puff &Cloud) const
    {
        FRandomStream Pick(301);
        const double Age = FMath::Max(0., T - Beat - .1), Front = 1750. * Age / (1. + .13 * Age);
        for (int I = 0; I < 78; ++I)
        {
            const double U = Pick.FRand(), From = 380. + 3300. * FMath::Pow(U, .8), Size = Pick.FRandRange(250., 400.) + .1 * From;
            const double A = Pick.FRandRange(0., Tau) + .012 * T * (I % 2 ? 1. : -1.), Lift = Pick.FRandRange(35., 130.) + .045 * From;
            const double Dense = Pick.FRandRange(.3, .5), Seed = Pick.FRandRange(0., 30.);
            const double R = FMath::Sqrt(From * From + .95 * Front * Front);
            // Lit through from behind on the side of the moon.
            const double Toward = FMath::Max(0., Round(A) | Moon.GetSafeNormal2D());
            const double Bright = .16 + .3 * Toward * Toward;
            const double Left = exp(-FMath::Square(Front / 3300.)), Thin = FMath::Lerp(.045, 1., Left);
            Cloud(Round(A) * R + Up * (Lift + 70. * (1. - exp(-Age * 2.)) * sin(I * 3.)), Size * (1. + .25 * (1. - Left)), FLinearColor(float(.8 * Bright), float(.92 * Bright), float(1.12 * Bright)),
                  Dense * Thin, Seed);
        }
    }

    template <typename Bead, typename Streak, typename Puff> void Drops(double T, const Bead &Dot, const Streak &Line, const Puff &Cloud) const
    {
        struct Burst
        {
            double At, Power, Ring;
            int Count;
            bool Ridge; // Along the torn skin, and not around the hero.
        };
        static constexpr Burst Bursts[] = {{8.72, .3, 46., 60, false}, {Snap + .2, .62, 42., 170, false}, {12.36, .42, 26., 80, false}, {Tear, 1., 0., 460, true},
                                           {Beat + .05, 1.7, 120., 480, false}, {Land, .85, 48., 260, false}, {Shake + .1, 0., 0., 0, false}};
        FRandomStream Pick(512);
        const FLinearColor Foam(.42f, .5f, .6f);
        for (const auto &B : Bursts)
        {
            Actor At;
            Walk(B.At, At);
            for (int I = 0; I < B.Count; ++I)
            {
                const double A = Pick.FRandRange(0., Tau), Wild = Pick.FRand(), Reach = Pick.FRandRange(-1., 1.), Fat = Pick.FRand(), Age = T - B.At - .09 * Wild;
                if (Age <= 0. || Age > 1.9)
                    continue;
                const V Way = Round(A);
                V From = V(At.Feet.X, 0., 0.) + Way * B.Ring;
                if (B.Ridge)
                    From = V(36. - 85. * FMath::Abs(Reach), 470. * Reach, 99. * FMath::Pow(1. - FMath::Abs(Reach), 1.5));
                const double Speed = B.Power * (130. + 420. * Wild);
                const V Run = Way * (B.Power * (60. + 240. * (1. - Wild))) + Up * Speed;
                const V P = From + Run * Age - Up * (490. * Age * Age);
                if (P.Z < Surface(P.X, P.Y, T) - 4.)
                    continue;
                // Drops catch the moon. The quick ones are short lines.
                Dot(P, 1.1 + 1.9 * Fat, 0xcfe2f6, (.55 + .6 * Fat) * (1. - .4 * Age));
                if (I % 3 == 0)
                    Line(P - (Run - Up * (980. * Age)) * .022, P, .7, 0xbdd4ea, .5);
                if (I % 13 == 0)
                    Cloud(FMath::Lerp(From, P, .6), 34. + 60. * Age * B.Power, Foam, .17 * Swell(Age, 0., .16, .28, 1.2), I * .37);
            }
        }
        // They throw the last of it off, like a bird.
        for (int I = 0; I < 190; ++I)
        {
            const double Start = Shake + .06 + .6 * Pick.FRand(), Age = T - Start, S = I % 2 ? 1. : -1., Out = Pick.FRandRange(70., 380.), Kick = Pick.FRandRange(60., 260.);
            const double Rise = Pick.FRandRange(-20., 170.);
            if (Age <= 0. || Age > 1.4)
                continue;
            const V From = V(125. - .5 * Out, S * Out * .72, 128. + .16 * Out), P = From + V(-.4, S * .7, 0.) * (Kick * Age) + Up * (Rise * Age - 490. * Age * Age);
            if (P.Z > 0.)
                Dot(P, 1.8, 0xcfe2f6, .95);
        }
    }
    // Water runs out of the feathers, less and less. A drop starts where the
    // wing was at that moment.
    template <typename Streak> void Streams(double T, const Streak &Line) const
    {
        if (T < Tear || T > 23.6)
            return;
        constexpr double Tick = .05;
        const int Newest = FMath::FloorToInt(T / Tick);
        for (int K = 0; K < 13; ++K)
        {
            const double Start = (Newest - K) * Tick, Age = T - Start;
            if (Start < Tear)
                break;
            const double Wet = exp(-(Start - Tear) * .42);
            const int Count = int(34. * Wet) + (Start < 21.5 ? 2 : 1);
            Actor Then;
            Move(Start, Then);
            FRandomStream Pick(Newest - K);
            for (const int S : {-1, 1})
            {
                const FTransform At = Spread(Start, Then, S, 1);
                for (int I = 0; I < Count; ++I)
                {
                    // From the tips of the feathers, and denser near the body.
                    const double U = FMath::Pow(Pick.FRand(), 1.3), Low = Pick.FRandRange(-1., .15);
                    const V From = At.TransformPosition(V(-70. - 70. * U, S * (40. + 400. * U), -40. + 250. * U * U + 70. * Low));
                    const double Fall = 490. * Age * Age, Speed = 980. * Age;
                    const V P = From - Up * Fall;
                    if (P.Z < 0.)
                        continue;
                    Line(P + Up * FMath::Min(Fall, 5. + .034 * Speed), P, .75 + .5 * Wet, 0xa9c4dd, .28 + .42 * Wet);
                }
            }
        }
    }
    void Rings(double T, Mesh &Trails) const
    {
        const auto Ripple = [&](V Where, double Age, double Size, double Power, double Oval = 1.) {
            const double U = Age / 2.6;
            if (U <= 0. || U >= 1.)
                return;
            const double R = Size * (.05 + U * (1.7 - .68 * U)), M = Power * (1. - U) * Ease(Age, 0., .11);
            const int Pieces = Size < 100. ? 36 : 96;
            const auto Wave = [&](int J) {
                const double A = Tau * J / Pieces;
                const V Way = Round(A) * (1. + .02 * sin(A * 5. + Age) + .011 * cos(A * 17. - Age * 4.)), P = Where + Way * V(R * Oval, R, 0.);
                return V(P.X, P.Y, Surface(P.X, P.Y, T) + 1.2);
            };
            for (int K = 0; K < Pieces; ++K)
            {
                const V A = Wave(K), B = Wave(K + 1), Out = Round(Tau * (K + .5) / Pieces) * (1. + .007 * R);
                // The side toward the moon is the bright one.
                const double Bright = .35 + .65 * FMath::Max(0., Round(Tau * (K + .5) / Pieces) | Moon.GetSafeNormal2D());
                Trails.Ribbon(A, B, Out, Out, 0., 0., Finish(0xb9cfe6, 1., 0., M * Bright * (.7 + .3 * sin(K * .8 + Age * 8.))));
            }
        };
        const auto &B = Body();
        for (const double Step : Steps)
        {
            Actor At;
            Walk(Step, At);
            const V Place = At.Feet + East * 22. + Across * ((int(At.Steps * 2.) % 2 ? 1. : -1.) * B.LeadAnkle.X);
            for (const double Late : {0., .24})
                Ripple(Place, T - Step - Late, 170., .75 - 1.5 * Late);
        }
        // The lake swells once as the wings move below it.
        for (int I = 0; I < 3; ++I)
            Ripple(V(-20., 0., 0.), T - Stir - .75 - .3 * I, 430., .42 - .1 * I, .55);
        Ripple(V(-20., -B.RearAnkle.X, 0.), T - 8.15, 120., .9);
        for (const int S : {-1, 1})
            Ripple(V(34., 58. * S, 0.), T - 8.68, 76., .8);
        // The boot that slips. It draws two lines over the water.
        const double Skid = Ease(T, Slip, Slip + .42), Fade = Swell(T, Slip, Slip + .1, Slip + .6, 11.);
        if (Fade > .01)
            for (const double S : {-1., 1.})
                for (int I = 0; I < 9; ++I)
                {
                    const auto Wake = [&](double U) { return V(-26. - 50. * Skid * U, -B.RearAnkle.X + S * (5. + 15. * (1. - U) * Skid), 1.2); };
                    Trails.Ribbon(Wake(I / 9.), Wake((I + 1) / 9.), Across * .9, Across * .9, 0., 0., Finish(0xb9cfe6, 1., 0., .9 * Fade));
                }
        for (int I = 0; I < 2; ++I)
            Ripple(V(-78., -B.RearAnkle.X, 0.), T - Slip - .36 - .22 * I, 90., .9 - .3 * I);
        for (int I = 0; I < 4; ++I)
        {
            Ripple(V::ZeroVector, T - Snap - .2 - .2 * I, 260., .8 - .17 * I);
            Ripple(V(126., 0., 0.), T - Beat - .1 - .16 * I, 900., 1. - .2 * I);
            Ripple(V(130., 0., 0.), T - Land - .17 * I, 420., 1. - .2 * I);
        }
        // Drops, slower and slower.
        FRandomStream Pick(77);
        for (int I = 0; I < 30; ++I)
        {
            const V P(Pick.FRandRange(-90., 160.), Pick.FRandRange(-330., 330.), 0.);
            Ripple(P, T - 19.9 - 3.2 * FMath::Square(Pick.FRand()), 40., .55);
        }
    }

    void Play(double Now, Shot &Out) override
    {
        const double T = FMath::Clamp(Now, 0., Rest + 60.);
        Move(T, Out.Hero);
        Camera(T, Now, Out);
        if (Now < 0.)
            Out.Hero.Feet = Out.Hero.Hilt = Out.Hero.Palm = V(-9100., 0., -410.);
        auto &L = Out.Light;
        // The moon behind the fog, and then the moon.
        const double Clear = Ease(T, Beat + .1, 18.2);
        const FRotator Moonlight = (-Moon).Rotation();
        L.SunYaw = Moonlight.Yaw;
        L.SunPitch = Moonlight.Pitch;
        L.Sun = FMath::Lerp(2.7, 6.2, Clear);
        L.SunTint = FLinearColor(.6f, .76f, 1.f);
        L.Sky = FMath::Lerp(1.25, 1.78, Clear);
        L.Fill = L.Bounce = L.Face = L.Rim = 0.;
        L.Air = FMath::Lerp(FLinearColor(.12f, .15f, .2f), FLinearColor(.13f, .18f, .34f), float(Clear));
        L.Veil = FMath::Lerp(260., 1250., Clear);
        L.Density = FMath::Lerp(.16, .055, Clear);
        L.Haze = FMath::Lerp(.62, .37, Clear);
        L.Bloom = .27;
        L.Shadows = 2100.;
        Out.Sky = T < Behind ? 0 : 1;
        Out.Dark = Now < 0. ? 0. : 1. - Ease(Now, 0., .9);
        Effects(T, Out);
    }
};
} // namespace HauledWings

static const Billing AscensionIIBilling(TEXT("AscensionII"), TEXT("Wings from the lake"), TEXT("Something pale lies under the water."),
    []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<HauledWings::Film2, ESPMode::ThreadSafe>(); });
} // namespace Cinema

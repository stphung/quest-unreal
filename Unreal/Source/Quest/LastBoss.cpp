#include "Cinema.h"
#include "LastBossCues.h"
#include "Async/ParallelFor.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "QuestLandscape.h"

// The fight for the Origin. The same wheel stops the first blow, frames
// the second and falls over the hero. The last thread goes free.
namespace Cinema
{
namespace
{
using namespace OriginCues;
constexpr double Tau = UE_DOUBLE_PI * 2., Size = 1.13;
const V Up(0., 0., 1.);

// The backdrop is a sphere. Neither a pan to the side nor a look up
// should take the sky through the exposure change for the distant loom.
constexpr bool InsideVault(double X, double Y, double Z)
{
    return X * X + Y * Y + Z * Z < 4700. * 4700.;
}
static_assert(InsideVault(1375., -27., 334.));
static_assert(!InsideVault(4920., 0., 0.) && !InsideVault(0., 4920., 0.) && !InsideVault(0., 0., 4920.));

double Echo(double T, double At, double Frequency, double Decay)
{
    const double D = FMath::Max(T - At, 0.);
    return sin(Frequency * D) * exp(-Decay * D);
}

struct LastBoss final : Film
{
    Meadow::Outfit Clothes;
    Mesh Floor, Sky{false}, Dust{false}, Mist{false};
    Bestiary::Form Form;
    UPoseableMeshComponent *Origin = nullptr, *Wheel = nullptr;
    UMaterialInstanceDynamic *Ash = nullptr;
    FQuat Axle;
    V Tips[10];
    V Tip, Strike, Contact;
    bool Spear = false, Great = false, Heavy = false, Mace = false, Short = false;
    double Landing = 0., Takeoff = 0.;

    double Length() const override { return Rest; }
    const TCHAR *Title() const override { return TEXT("THE ORIGIN FALLS"); }
    double TitleAt() const override { return 34.; }
    TConstArrayView<Caption> Captions() const override { return {}; }

    void Cast(const Role &Role) override
    {
        Clothes = Role.Again ? Role.Now : Role.Before;
        const auto &W = Clothes.Weapon;
        Spear = W.Is(TEXT("Spear"));
        Great = W.Is(TEXT("Greatsword"));
        Mace = W.Is(TEXT("Mace"));
        Heavy = Mace || W.Is(TEXT("Axe"));
        Short = W.Is(TEXT("Dagger"));
        Tip = Spear ? Meadow::LanceAxis * Meadow::LanceTip : Mace ? V(0., 14., 102.) :
              Heavy ? V(0., 34., 95.) : Up * W.BladeEnd();
        // A long point reaches the light while its bearer is still inside the wheel.
        const double Reach = Measure(Clothes.Body).Reach;
        Landing = 304. - Tip.Size() * (Heavy ? .79 : 1.) - 58. * Reach;
        Takeoff = Landing - 329. - (Spear ? 23. : 0.);
        Form = Bestiary::Identify(TEXT("The Origin"), TEXT(""), true, 50);
    }

    void Draft() override
    {
        ParallelFor(2, [&](int I) {
            if (I)
                return ScoreFight(Sound);
            Meadow::Country::Build(Floor, Sky, Dust, Mist, 50, 5);
            // Hold the distant thread below the brightness of the one being cut.
            Sky.Retouch(0, [](V P, FLinearColor &Dye, float &Glow) {
                if (InsideVault(P.X, P.Y, P.Z))
                {
                    Dye *= .31f;
                    Glow *= .52f;
                }
            });
            Mist.Retouch(0, [](V P, FLinearColor &, float &Glow) {
                // Keep the distant spindle behind the fight.
                if (P.X > 1200. && P.X < 1400.)
                    Glow *= .19f;
            });
            FRandomStream Pick(4361);
            for (int K = 0; K < 2400; ++K)
            {
                const V N = V(Pick.VRand()), P = N * 4200.;
                V A, B;
                N.FindBestAxisVectors(A, B);
                const double R = 1. + 5. * FMath::Pow(Pick.FRand(), 6.);
                Sky.Quad(P - A * R, P + B * R, P + A * R, P - B * R, Finish(K % 7 ? 0xbad8ff : 0xffd891, 1., 0., R * .38), -N);
            }
        });
    }

    // Freeze the pose and the lens together. Let the initial recoil through
    // before the stop, and ease back onto the clock without delaying a cut.
    static double Held(double T, double At, double Hold)
    {
        const double D = T - At - .034;
        return D <= 0. ? T : T - FMath::Min(D, Hold) * (1. - Ease(D, Hold, Hold + .45));
    }

    // Constant speed between short ramps. The integral drives the boot cycle.
    static double Travel(double T, double A, double B, double Ramp)
    {
        const double D = FMath::Clamp(T - A, 0., B - A);
        const double Left = B - A - D;
        if (D < Ramp)
            return .5 * D * D / (Ramp * (B - A - Ramp));
        if (Left < Ramp)
            return 1. - .5 * Left * Left / (Ramp * (B - A - Ramp));
        return (D - .5 * Ramp) / (B - A - Ramp);
    }

    // Key the weight and hands separately. During the first blow the hips
    // start at 9.1 and the chest turns through square before the blade falls.
    struct Stance
    {
        double At;
        V Weight; // forward, right, up
        double Lean, Twist, Bank, Nod;
    };
    struct Hands
    {
        double At;
        V Weapon, Free; // from shoulder height, before the weight shift
        double Swing, Across;
    };

    template <class Key, int Count>
    static void Sample(double T, const Key (&Keys)[Count], auto Blend)
    {
        int N = 1;
        while (N < Count - 1 && T > Keys[N].At)
            ++N;
        const auto &A = Keys[N - 1], &B = Keys[N];
        Blend(A, B, Ease(T, A.At, B.At));
    }

    void Weight(double T, Actor &H) const
    {
        static const Stance Poses[] = {
            {0., {0, 0, 0}, 3, 2, 0, -6},
            {3.84, {5, -3, -3}, 5, -7, 1, -12},
            {5.35, {-6, 8, -14}, 14, 13, 6, -15},
            {5.79, {14, -21, -24}, 23, 21, -18, -8},
            {6.22, {7, 4, -13}, 15, 14, 5, -6},
            {6.58, {-5, 9, -23}, 18, 32, 14, 5},
            {Parry, {12, -6, -13}, 12, -24, -8, -5},
            {6.94, {3, 10, -9}, 6, 15, 12, -10},
            {7.38, {11, -4, -16}, 22, 14, -4, -9},
            {7.79, {24, -17, -48}, 53, 11, -23, 1},
            {8.07, {19, -13, -42}, 47, -5, -12, -19},
            {8.65, {9, 4, -9}, 9, 12, 4, -11},
            {9.09, {-14, 13, -16}, -7, 41, 12, -5},
            {9.36, {12, -5, -19}, 9, 7, -3, -5},
            {Block, {23, -8, -18}, 24, -32, -9, 8},
            {9.73, {19, -12, -33}, 35, -37, -18, 14},
            {9.97, {8, 18, -37}, 39, 24, 24, 27},
            {10.28, {-14, 9, -11}, -13, 31, 9, -17},
            {10.67, {-4, -8, -20}, 12, -8, -14, 6},
            {10.99, {20, -12, -45}, 52, 10, -25, 17},
            {11.34, {6, -8, -17}, 22, 17, -8, -8},
            {11.68, {0, 10, -12}, 6, -21, 6, -13},
            {12.05, {-11, -8, -9}, -7, 20, -5, 5},
            {12.48, {-13, 7, -29}, 13, 9, 17, 23},
            {12.82, {-17, -8, -14}, -11, -13, -11, -8},
            {13.22, {-21, 4, -21}, -17, 17, 7, -15},
            {13.66, {19, -8, -28}, 31, 6, -9, 15},
            {13.83, {7, -10, -20}, 16, 21, -9, -9},
            {Knee, {23, 9, -13}, 46, -22, 14, 26},
            {14.53, {11, 4, -9}, 39, -9, 8, 32},
            {15.46, {-2, -3, 1}, 17, 7, -6, -12},
            {15.89, {18, 9, -16}, 45, -18, 13, 29},
            {16.88, {14, 4, -10}, 36, -13, 7, -18},
            {17.37, {11, 1, -8}, 31, -8, 2, -27},
            {18.12, {10, -4, -6}, 25, 8, -5, 18},
            {18.99, {14, -9, -6}, 24, 21, -8, -12},
            {19.24, {23, -11, -11}, 35, 27, -9, -9},
            {19.62, {-12, 7, 1}, -4, -18, 12, -12},
            {19.95, {18, -8, -14}, 38, 19, -7, 22},
            {20.31, {23, -13, -16}, 41, 33, -6, 19},
            {20.63, {-18, 10, -20}, -11, -28, 8, -16},
            {20.86, {-22, 13, -12}, -18, -38, 13, -4},
            {21.49, {-11, 6, -15}, -7, -19, 5, -4},
            {21.93, {15, -14, -24}, 29, 29, -15, 6},
            {22.39, {-15, 7, -25}, -8, 14, 3, 16},
            {22.82, {-9, -5, -20}, 7, 21, -8, -20},
            {23.18, {13, -3, -17}, 24, 6, -4, -12},
            {23.68, {17, 4, -21}, 29, 10, 8, -13},
            {24.08, {19, -7, -34}, 37, 24, -6, -16},
            {24.46, {1, 0, -5}, 7, 12, 1, -33},
            {24.88, {0, 0, 0}, 3, -6, -2, -43},
            {Blow, {0, 0, 0}, 7, -22, -5, -39},
            {25.42, {4, -3, -8}, 21, -34, -8, -13},
            {25.79, {19, -7, -29}, 35, -27, -12, 14},
            {26.09, {12, -3, -16}, 24, -19, -6, 2},
            {26.52, {-9, 8, -12}, 3, 14, 9, -11},
            {27.12, {19, -6, -12}, 41, -8, -6, 29},
            {28.38, {13, -3, -7}, 34, -3, -3, 28},
            {29.16, {9, 7, -8}, 28, 13, 8, 9},
            {Rim, {14, 3, -17}, 43, 7, 5, 26},
            {30.39, {8, 0, -6}, 24, -6, 0, -18},
            {30.76, {20, -8, -9}, 32, -3, -4, 11},
            {31.44, {1, -4, -3}, 8, 13, -5, 19},
            {32.51, {3, -5, 0}, 5, 17, -3, 28},
            {Loose, {0, 5, -4}, 4, 5, 1, 12},
            {34.18, {9, -5, -10}, 14, -9, -6, 11},
            {35.3, {4, 0, -1}, 4, 5, 2, -7},
        };
        Sample(T, Poses, [&](const Stance &A, const Stance &B, double U) {
            H.Sway = FMath::Lerp(A.Weight, B.Weight, U);
            H.Lean = FMath::Lerp(A.Lean, B.Lean, U);
            H.Twist = FMath::Lerp(A.Twist, B.Twist, U);
            H.Bank = FMath::Lerp(A.Bank, B.Bank, U);
            H.Nod = FMath::Lerp(A.Nod, B.Nod, U);
        });
        const double Strain = Swell(T, 13.86, Knee, 16.71, 17.52);
        // On both pulls, seat the heel and drive the hips first. The
        // breastbone trails the pelvis and the elbow finishes last.
        const double Effort = Swell(T, 19.22, 19.51, 19.62, 19.88) + Swell(T, 20.24, 20.56, 20.71, 21.23);
        H.Sway.X -= 8. * Effort;
        H.Sway.Z -= 7. * Effort;
        const double Rattle = Strain * (sin(34. * T) + .5 * sin(53. * T));
        const double Shock = Echo(T, Block, 22., 6.) + Echo(T, Stone, 24., 6.) +
                             Echo(T, Blow, 21., 6.) + Echo(T, Rim, 19., 4.) + .6 * Echo(T, Knee, 19., 7.);
        H.Breath = .48 * sin(2.83 * T) + .57 * sin(5.36 * T) * Swell(T, 7., 10., 16., 17.);
        for (double At : {17.46, 19.82, 22.34, 27.14, 28.51, 30.16, 31.52})
            H.Breath += 1.23 * Swell(T, At, At + .49, At + .61, At + 1.18) - .72 * Swell(T, At + .61, At + 1.2, At + 1.24, At + 1.51);
        H.Shrug = Rattle * 1.5 + 4. * Strain - 7. * Shock - 3. * H.Kneel - 6. * Effort;
        H.Sway += V(-7. * Shock + Rattle, 1.8 * sin(T * 2.), H.Breath - 9. * Shock);
        H.Lean += 8. * Shock + Rattle;
        H.Bank += 4. * Shock + Rattle;
        H.Nod += 7. * (Echo(T, Block + .056, 19., 6.) + Echo(T, Stone + .05, 18., 6.) +
                      Echo(T, Blow + .07, 18., 6.) + Echo(T, Rim + .06, 18., 4.)) - 2. * H.Breath;
        const double Notice = Swell(T, 17.22, 17.79, 18.16, 18.89);
        const double Gold = Swell(T, 30.77, 31.65, 32.93, 33.65);
        H.Look = -6. - .36 * H.Twist - 21. * Notice - 14. * Gold + 52. * Swell(T, 28.53, 29.14, 29.2, Rim);
        H.Tip = .3 * H.Bank - 7. * Notice + 6. * Gold;
        H.Eyes = FVector2D(-.78 * (Notice + Gold), .38 - 1.34 * (Notice + Gold) + .48 * Strain);
        for (double At : {3.6, 6.82, 9.52, 11., 14.16, 15.86, 18.42, 20.68, 25.23, 27.08, 29.43, 32.65})
            H.Lids += Swell(T, At - .056, At, At + .057, At + .18);
    }
    void Grip(double T, Actor &H) const
    {
        const auto &Body = Meadow::Build(Clothes.Body);
        const double R = Body.Reach;
        const bool Two = Great || Spear;
        const Hands Keys[] = {
            {0., {-48, 17, -62}, {47, 8, -58}, 118, 39},
            {3.62, {-45, 28, -58}, {42, 24, -49}, 108, 29},
            {5.39, {-49, 28, -56}, {47, 44, -26}, 110, 24},
            {5.84, {-57, -7, -41}, {35, 67, -14}, 111, 51},
            {6.47, {-47, 27, -59}, {41, 59, -27}, 117, 24},
            {Parry, {-26, Short ? 37. : 56., -36}, {33, 25, -22}, Spear ? 87. : Great ? 12. : 63., Spear ? -57. : -16.},
            {6.97, {-78, 23, 6}, {59, 14, -27}, 27, 67},
            {7.45, {-59, -17, -29}, {49, 57, -38}, 92, 53},
            {7.84, {-57, -31, -38}, {48, 77, -99}, 107, 105},
            {8.45, {-51, 18, -42}, {54, 63, -21}, 57, 37},
            {9.09, {-47, -21, 35}, {37, 59, 6}, -52, 28},
            {9.34, {-36, 14, 47}, {28, 59, 5}, -32, 18},
            {9.43, {-27, 53, 32}, {39, 24, -9}, 57, 13},
            {Block, {-24, 73, 8}, {53, -3, -23}, Short ? 101. : 124., 8},
            {9.73, {-22, 72, 1}, {46, 8, -18}, Mace ? 35. : 124., -2},
            {10., {-33, 58, -43}, {57, 9, -45}, 119, -37},
            {10.38, {-72, 44, -18}, {47, 59, -9}, 61, 62},
            {11., {-51, 9, -42}, {47, 76, -98}, 112, 74},
            {11.34, {-42, 38, -33}, {54, 54, -24}, 52, 7},
            {11.68, {-28, 61, -12}, {51, 22, -38}, 41, 9},
            {12.11, {-48, 32, -32}, {37, 55, -14}, 67, 31},
            {12.79, {-41, 9, -27}, {38, 19, -22}, 39, 23},
            {13.34, {-61, 51, -37}, {39, 67, -29}, 87, 32},
            {13.83, {-41, 48, 4}, {47, 38, -31}, 51, 9},
            {Knee, {-48, 59, -87}, {46, 74, -36}, 99, 22},
            {15.44, {-42, 58, -74}, {36, 62, -12}, 91, 17},
            {15.91, {-49, 58, -87}, {47, 79, -38}, 101, 31},
            {17.28, {-47, 56, -84}, {48, 76, -33}, 98, 17},
            {18.01, {-46, 57, -79}, {36, 71, -14}, 98, 17},
            {18.64, {-47, 56, -77}, {11, 62, -11}, 97, 23},
            {19.26, {-41, 59, -79}, {32, 82, -17}, 99, 19},
            {19.54, {-59, 34, -65}, {17, 34, -33}, 103, 36},
            {20.24, {-47, 62, -81}, {24, 85, -21}, 99, 23},
            {20.75, {-63, 39, -56}, {15, 27, -33}, 104, 52},
            {21.48, {-57, 21, -53}, {24, 31, -31}, 111, 41},
            {21.99, {-49, 51, -47}, {31, 88, -11}, 119, 22},
            {22.84, {-55, 17, -56}, {27, 74, -18}, 114, 35},
            {23.61, {-47, 27, -36}, {38, 56, -19}, 89, 18},
            {24.13, {-46, 8, -37}, {31, 64, 5}, 75, 21},
            {24.57, {-25, 57, -9}, {36, 24, -24}, 90, 3},
            {Blow, {-19, 69, 1}, {32, 17, -19}, 90, 0},
            {25.62, {-19, 42, -7}, {51, 21, -25}, 90, -5},
            {26.06, {-21, 58, 3}, {36, 33, -21}, 86, -5},
            {26.55, {-51, 11, -31}, {54, 57, -11}, 68, 29},
            {27.16, {-57, 51, -64}, {49, 60, -63}, 105, 38},
            {29.32, {-53, 55, -59}, {49, 62, -52}, 103, 35},
            {29.57, {-41, 59, -57}, {21, 63, -31}, 89, -8},
            {30.49, {-54, 48, -54}, {42, 53, -36}, 97, 29},
            {31.52, {-51, 11, -64}, {31, 52, -30}, 112, 59},
            {32.56, {-49, 9, -68}, {23, 49, -28}, 108, 63},
            {Loose, {-47, 6, -69}, {49, 26, -63}, 109, 67},
            {34.1, {-44, 24, -47}, {46, 34, -43}, 89, 42},
            {35.54, {-45, 15, -64}, {45, 17, -63}, 117, 44},
        };
        V Hand, Free;
        double Angle = 0., Across = 0.;
        Sample(T, Keys, [&](const Hands &A, const Hands &B, double U) {
            Hand = FMath::Lerp(A.Weapon, B.Weapon, U);
            Free = FMath::Lerp(A.Free, B.Free, U);
            Angle = FMath::Lerp(A.Swing, B.Swing, U);
            Across = FMath::Lerp(A.Across, B.Across, U);
        });
        const double LooseArm = Swell(T, 19.23, 19.38, 19.42, 19.61) + Swell(T, 20.26, 20.47, 20.52, 20.79);
        Free.Y += 11. * LooseArm;
        const double Swing = H.Walk * sin(Tau * H.Steps);
        const double Shift = Swell(T, 2.49, 2.81, 2.89, 3.19);
        const double Wound = Ease(T, 17.9, 18.64) * (1. - Ease(T, 32.62, Loose));
        Hand.Y += 19. * Swing;
        Free.Y -= 24. * Swing;
        Angle -= 14. * Shift + 6. * Swing;
        Hand.Z += 8. * Shift;
        // Wrist, forearm, two ankles, ribs, weapon. Each jerk lands before
        // the corresponding recovery, even when the body is being dragged.
        for (int I = 0; I < 6; ++I)
        {
            const double J = Echo(T, Catch[I], 21., 6.);
            if (I == 0 || I == 5)
                Hand += V(11., 34., I == 0 ? 11. : -39.) * J;
            if (I == 1)
                Free += V(-9., 39., 21.) * J;
            if (I == 2 || I == 3)
                (I == 2 ? H.Lead : H.Rear) += V(0., 34., 17.) * J;
            const double Ribs = Echo(T, Catch[I] + (I == 4 ? 0. : .046), 19., 6.);
            H.Sway.X += (I == 4 ? 31. : 9.) * Ribs;
            H.Twist += (I % 2 ? 15. : -15.) * Ribs;
            H.Lean += (I == 4 ? 27. : 7.) * Ribs;
            H.Nod += 12. * Echo(T, Catch[I] + .094, 17., 6.);
        }
        const V Shifted(-H.Sway.Y, H.Sway.X, H.Sway.Z - 50. * H.Kneel);
        const V Shoulder = H.Feet + H.Facing().RotateVector(Shifted + Up * Body.SwordArm.Z);
        H.Give = H.Reach = 1.;
        H.Hilt = Shoulder + Hand * R;
        H.Palm = Shoulder + Free * R;
        const double Ground = Swell(T, 7.58, Duck, 7.93, 8.25) + Swell(T, 10.77, 11., 11.08, 11.31);
        H.Palm.Z = FMath::Lerp(H.Palm.Z, 10., Ground);
        H.Hilt.Z = FMath::Lerp(H.Hilt.Z, 15., Swell(T, 13.87, Knee, 14.67, 15.51) + Swell(T, 15.51, 15.91, 16.73, 17.47));
        H.Hilt.Y -= 21. * Swell(T, 14.43, 14.98, 18.95, 19.36);
        // Keep the edge inside the circle until the rim is down.
        const double Shelter = Swell(T, 28.42, 29.17, 29.73, 30.61);
        Angle = FMath::Lerp(Angle, 88., Shelter);
        Across = FMath::Lerp(Across, -141., Shelter);
        H.Hilt += V(13., 24., 6.) * Shelter;
        if (Heavy)
        {
            // Keep the head beside the hip until the shoulders clear the rim.
            const double Load = Swell(T, 24.13, 24.51, 24.79, Blow);
            H.Hilt += V(-12., -59., -36.) * Load;
            Angle -= 64. * Load;
            Angle += 37. * Swell(T, 24.87, Blow, 25.48, 26.23);
        }
        const double Thrust = Swell(T, 24.78, Blow, 25.48, 26.17);
        H.Hilt.X = FMath::Lerp(H.Hilt.X, -19., Thrust);
        if (Short)
            H.Palm += V(-19., 56., 11.) * Thrust;
        if (Spear)
            H.Hilt.Y -= 12. * Thrust;
        // Leave the edge just clear of the road even during the binding.
        const double Limit = 90. + FMath::RadiansToDegrees(asin(FMath::Clamp((H.Hilt.Z - 8.) / Tip.Size(), 0., 1.)));
        Angle = FMath::Min(Angle, Limit);
        H.Steel = FRotator(0., Across, Angle).Quaternion() * FQuat::FindBetweenNormals(Tip.GetSafeNormal(), Up);
        if (T > Block && T < 9.95 && !Mace)
        {
            const double Sink = WheelDip(T);
            const double Lock = 1. - Ease(T, Short ? 9.61 : 9.72, 9.95);
            H.Hilt += (Strike - Up * Sink - Edge(H, Bite())) * Lock;
        }
        // The point stays in the palm as the elbow folds behind it. Take
        // the pressure off the shaft only when the rear boot is down.
        if (T > Blow && T < 26.57)
        {
            const double Push = Ease(T, Blow, 25.81);
            H.Slide = Spear ? 16. * Swell(T, 25.35, 25.83, 26.04, 26.57) : 0.;
            const V Mark = Contact + V(6., 48., -28.) * Push;
            H.Hilt += (Mark - Edge(H)) * (1. - Ease(T, 26.02, 26.57));
        }
        H.Wrist = FRotator(0., -27. + 97. * Wound, 51. + 104. * Wound + 37. * Ground);
        H.Left.Fist = 1. - Ease(T, 32.82, 33.27);
        H.Left.Open = .6 * Swell(T, 32.89, 33.3, 33.66, 34.29);
        if (Two)
        {
            const double Hold = Swell(T, 5.96, 6.56, 7., 7.37) + Swell(T, 8.26, 8.92, 9.95, 10.56) +
                                Swell(T, 23.21, 24.08, 26.3, 26.77);
            const V Shaft = H.Steel.RotateVector(Tip.GetSafeNormal());
            const double Slip = Swell(T, 9.5, 9.71, 9.91, 10.25) + Swell(T, 25.2, 25.61, 25.79, 26.18);
            H.Palm = FMath::Lerp(H.Palm, H.Hilt + Shaft * (Spear ? 22. - 15. * Slip : -25.), Hold);
            H.Wrist = FQuat::Slerp(H.Wrist.Quaternion(), H.Facing().Inverse() * H.Steel, Hold).Rotator();
        }
    }
    void Move(double T, Actor &H) const
    {
        H.Gear = &Clothes;
        const double Approach = Travel(T, 0., 3.89, .46);
        const double Close = Travel(T, 5.38, 9.1, .43);
        const double Retreat = Travel(T, 9.91, 10.98, .23);
        const double Drag = .23 * Ease(T, 11.42, 12.16) + .18 * Ease(T, 12.24, 12.85) +
                            .32 * Ease(T, 12.89, 13.54) + .27 * Ease(T, 13.56, Knee);
        const double Brace = Ease(T, 19.06, 19.32) - .67 * Ease(T, 19.65, 19.93) + .67 * Ease(T, 20., Haul);
        const double PullBack = Ease(T, Haul - .09, 21.28);
        // Three strides accelerate into the jump. Match the derivative at
        // takeoff to the distance covered in the air, with no pause on the toe.
        const double Run = FMath::Clamp((T - 22.85) / (Leap - 22.85), 0., 1.);
        const double Charge = FMath::Pow(Run, (Landing - Takeoff) * (Leap - 22.85) / (186. * (Blow - Leap)));
        const double Back = Ease(T, 26.13, 26.78);
        const double WalkOn = Travel(T, 33.54, 39.42, .42);
        H.Steps = .5 + 2.5 * Approach + 5. * Close - 1.5 * Retreat + 1.5 * Charge - .5 * Back + 5. * WalkOn;
        H.Walk = Swell(T, 0., .42, 3.52, 3.89) + Swell(T, 5.38, 5.78, 8.82, 9.1) +
                 Swell(T, 9.91, 10.12, 10.79, 10.98) + Swell(T, 22.85, 23.12, 24.12, 24.39) +
                 Swell(T, 26.13, 26.33, 26.61, 26.78) + Swell(T, 33.54, 33.91, 39.11, 39.42);
        H.Heading = 90. + 19. * Swell(T, 8.72, 9.08, 9.1, 9.38) - 7. * Swell(T, 9.33, 9.49, 9.8, 10.2);
        H.Kneel = Swell(T, 13.62, Knee, Haul - .15, 20.77) + Swell(T, 26.62, 27.16, 30.65, 31.48);
        H.Rear = V(0., -44. * Brace * (1. - PullBack), 19. * Swell(T, 19.06, 19.18, 19.21, 19.33));
        H.Rear.Z += 15. * Swell(T, 9.22, 9.49, 9.76, 10.02);
        Weight(T, H);
        double Y = -1120. + Actor::StepLength * (2.5 * Approach + 5. * Close - 1.5 * Retreat) + 186. * Drag;
        Y -= 31. * Brace + 166. * PullBack;
        Y = FMath::Lerp(Y, Takeoff - 186., Ease(T, 21.57, 22.68)) + 186. * Charge;
        const double X = 85. * Swell(T, 5.37, 5.86, 6.12, 7.39) - 28. * Swell(T, 7.54, 8.09, 8.18, 9.04);
        // Fly about the breastbone. Rotating about the feet throws the hero
        // two metres farther forward, and puts the trailing boot in the rim.
        const double U = FMath::Clamp((T - Leap) / (Blow - Leap), 0., 1.);
        const double Fly = Swell(T, Leap, 24.68, Blow, 25.81);
        const double Land = Ease(T, Blow, 25.82);
        const double Stretch = Swell(T, 24.08, 24.47, 25.33, 25.84);
        H.Dive = 79. * Fly;
        H.Gather = .88 * Stretch;
        H.Lead += V(0., -8., 27.) * Swell(T, 24.39, 24.82, 25.29, 25.66);
        H.Rear += V(0., -9., 37.) * Swell(T, 24.09, 24.45, 25.59, 25.86);
        const double Height = 4. * U * (1. - U) * 62. + (55. + (Heavy ? 55. : 0.)) * (U - Land);
        Y += (Landing - Takeoff) * U + 62. * (Land - Back) + 5. * Actor::StepLength * WalkOn;
        H.Feet = V(X, Y, Height - 3.) + Up * 178. - H.Facing().RotateVector(Up * 178.);
        // The rear foot catches up with the lead boot over the fallen rim.
        H.Rear.Y += 37. * Swell(T, 34.38, 34.77, 35.29, 35.82);
        H.Rear.Z += 43. * Swell(T, 34.38, 34.58, 34.73, 34.91);
        H.Lead.Z += 41. * Swell(T, 34.81, 35., 35.16, 35.32);
        Grip(T, H);
    }

    static double WheelDip(double T) { return 20. * Ease(T, Block, 9.7) + 14. * Echo(T, Block, 22., 7.); }
    double Bite() const { return Heavy || Spear ? .97 : Short ? .84 : .8; }
    V Edge(const Actor &H, double Along = 1.) const { return H.Hilt + H.Steel.RotateVector(Tip - Tip.GetSafeNormal() * H.Slide) * Along; }
    V Bone(FName Name) const { return Origin->GetBoneLocation(Name) - District; }
    V Spindle(int I) const { return Wheel->GetBoneLocation(*FString::Printf(TEXT("Star%d"), I)) - District; }

    // The wheel has a separate copy of the road rig so its material survives
    // the burning hem. Keep only the Halo subtree. Derive the spindle plane
    // from two of its actual stones, independent of the imported bone roll.
    void Raise(Set &Stage) override
    {
        using Paint = Set::EPaint;
        const auto Here = FTransform::Identity;
        Stage.Put(Floor, Paint::Solid, true, Here);
        Stage.Put(Sky, Paint::Solid, false, Here);
        Stage.Put(Mist, Paint::Glow, false, Here);
        Stage.Put(Dust, Paint::Living, false, Here);
        Origin = Stage.Creature(Form);
        Wheel = Stage.Creature(Form);
        if (!Origin || !Wheel)
            return;
        Ash = Stage.Skin(Origin);
        // The ten hanging points in atelier.py, stored in their own joint
        // frames so we can find the lowest one even with the body pitched.
        for (int I = 0; I < 10; ++I)
        {
            const double A = Tau * I / 10.;
            const V Tail(68. + 25. * cos(A), -25. * sin(A), -71. + 8. * sin(A) + 9. * sin(I * 3.));
            const auto Fold = Origin->GetBoneTransformByName(*FString::Printf(TEXT("Fold%d"), I), EBoneSpaces::ComponentSpace);
            Tips[I] = Fold.InverseTransformVector(Tail);
        }
        const Bestiary::Cue Idle{0., 0., 0., 0., 130., 0., 0., Size};
        Bestiary::Animate(Wheel, Form, Idle);
        const auto World = EBoneSpaces::WorldSpace;
        const FTransform Halo = Wheel->GetBoneTransformByName(TEXT("Halo"), World);
        const V Centre = Halo.GetLocation() - District;
        const FQuat Axes = FRotationMatrix::MakeFromYZ(Centre - Spindle(0), Spindle(1) - Centre).ToQuat();
        Axle = Axes.Inverse() * Halo.GetRotation();
        FTransform Body = Wheel->GetBoneTransformByName(TEXT("Body"), World);
        Body.SetScale3D(V(.001));
        Body.SetLocation(V(0., 0., -100.));
        Wheel->SetBoneTransformByName(TEXT("Body"), Body, World);
        Actor First, Last;
        Move(Block, First);
        Strike = Edge(First, Bite());
        Move(Blow, Last);
        Contact = Edge(Last);
    }
    // Solve the casting arm from the live shoulder to the light in the
    // palm. Neither the wheel nor the hand pulls the floating body along
    // until the second heave.
    void Offer(V Goal, double Amount)
    {
        if (Amount <= 0.)
            return;
        const auto World = EBoneSpaces::WorldSpace;
        auto A = Origin->GetBoneTransformByName(TEXT("RaiseNear"), World);
        auto B = Origin->GetBoneTransformByName(TEXT("SleeveNear"), World);
        auto C = Origin->GetBoneTransformByName(TEXT("GraspNear"), World);
        const V Upper = B.GetLocation() - A.GetLocation(), Lower = C.GetLocation() - B.GetLocation();
        const V Change = Goal + District - Origin->GetBoneLocationByName(TEXT("Gem"), World);
        const V Delta = C.GetLocation() + Change * Amount - A.GetLocation();
        const V Axis = Delta.GetSafeNormal();
        const double D = FMath::Clamp(Delta.Size(), 15., Upper.Size() + Lower.Size() - .2);
        const double Along = (Upper.SizeSquared() - Lower.SizeSquared() + D * D) / (2. * D);
        const V Draw = FMath::Lerp(Upper.GetSafeNormal(), V(-.87, .35, -1.), Amount);
        const V Pole = V::VectorPlaneProject(Draw, Axis).GetSafeNormal();
        const V Elbow = Axis * Along + Pole * sqrt(FMath::Max(0., Upper.SizeSquared() - Along * Along));
        A.SetRotation(FQuat::FindBetweenVectors(Upper, Elbow) * A.GetRotation());
        B.SetLocation(A.GetLocation() + Elbow);
        B.SetRotation(FQuat::FindBetweenVectors(Lower, Axis * D - Elbow) * B.GetRotation());
        C.SetLocation(A.GetLocation() + Axis * D);
        Origin->SetBoneTransformByName(TEXT("RaiseNear"), A, World);
        Origin->SetBoneTransformByName(TEXT("SleeveNear"), B, World);
        Origin->SetBoneTransformByName(TEXT("GraspNear"), C, World);
    }

    void Pose(double T, const Actor &H)
    {
        const double Time = FMath::Max(0., T);
        const double Look = Ease(Time, 4.08, 4.81), Turn = Ease(Time, 5.24, 5.83);
        const double Pluck = Swell(T, .71, 1.14, 1.22, 1.78) + Swell(T, 2.43, 2.73, 2.82, 3.42);
        const double Cast = Swell(T, 5.31, Dodge, Dodge, 6.17) + Swell(T, 6.49, Parry, Parry, 7.16) +
                            Swell(T, 7.46, Duck, Duck, 8.34);
        const double Clench = Swell(T, 11.17, Knee, 20.46, 20.69);
        const double Yank = Swell(T, 20.44, 20.63, 21.14, 21.78);
        const double Escape = Ease(T, 21.5, 22.44);
        const double Crash = Echo(T, Stone, 23., 5.);
        const double Struck = Ease(T, Blow, 25.69);
        const double End = Ease(T, Release, Mask);
        const double Reaction = Echo(T, Block, 22., 6.) + Echo(T, Blow, 18., 4.);
        const double Draw = .17 * Clench + .15 * Swell(T, 21.47, 22.44, 24.67, 25.09);
        Bestiary::Cue Q{3. + T * .52, Draw, 0., 0., 130., 0., 0., Size};
        Bestiary::Animate(Origin, Form, Q);
        const double Y = 209. - 101. * Ease(T, Stone, 21.27) + 330. * Escape + 36. * Struck - 36. * Swell(T, 24.48, 25.08, 26.05, 26.57);
        const double Z = 70. + 4. * sin(T * 2.) - 69. * Swell(T, 20.52, Stone, 21.39, 22.17) + 13. * Crash;
        const V Place(17., Y, Z - 69. * End);
        Origin->SetWorldLocationAndRotation(District + Place,
            FRotator(0., 124. * (1. - Turn), 0.).Quaternion() * Origin->GetComponentQuat());
        const auto World = EBoneSpaces::WorldSpace;
        auto Rotate = [&](FName Name, double Pitch, double Yaw, double Roll) {
            auto Joint = Origin->GetBoneTransformByName(Name, World);
            Joint.SetRotation(FRotator(Pitch, Yaw, Roll).Quaternion() * Joint.GetRotation());
            Origin->SetBoneTransformByName(Name, Joint, World);
        };
        Rotate(TEXT("Body"), -7. * Yank, 6. * Crash,
               -12. * Clench - 26. * Yank + 18. * Escape + 10. * Reaction + 7. * Crash - 44. * End);
        Rotate(TEXT("Head"), -6. * Look, -103. * (Look - Turn) + 24. * Crash,
               12. * (Look - Turn) - 17. * Reaction + 14. * Yank + 19. * End);
        Rotate(TEXT("GraspNear"), 3. * Cast, -18. * Pluck, -23. * Cast + 19. * Reaction);
        Rotate(TEXT("DigitNear1"), 0., 0., -48. * (Pluck + Swell(T, 4.94, 5.29, 5.42, 5.7)));
        for (int I = 0; I < 4; ++I)
            for (const TCHAR *Side : {TEXT("Near"), TEXT("Far")})
                Rotate(*FString::Printf(TEXT("Digit%s%d"), Side, I), 0., 0., -39. * Clench);
        if (T < 22.28)
        {
            double Low = 1000.;
            for (int I = 0; I < 10; ++I)
            {
                const auto Fold = Origin->GetBoneTransformByName(*FString::Printf(TEXT("Fold%d"), I), World);
                Low = FMath::Min(Low, Fold.TransformPosition(Tips[I]).Z);
            }
            const double Ground = Swell(T, 20.53, Stone, 21.44, 22.18);
            const double Hem = 60. - 63. * Ground + 9. * FMath::Abs(Crash);
            Origin->AddWorldOffset(Up * ((Hem - Low) * (1. - Ease(T, 21.86, 22.28))));
        }
        Offer(Place + V(-62., -129. - 22. * Cast, 143. + 56. * Cast), Swell(T, 5.32, 5.74, 8.24, 8.88));
        Offer(Place + V(-52., -158., 132.), Yank);
        const V Target = T <= Blow ? Contact : Edge(H);
        Offer(Target, Swell(T, 24.58, 25.13, 26.02, 26.4));
        // A surviving mask is the last part to reach the ground.
        if (T > Release)
        {
            auto Head = Origin->GetBoneTransformByName(TEXT("Head"), World);
            const double Drop = FMath::Square(Ease(T, 27.18, Mask));
            Head.SetLocation(FMath::Lerp(Head.GetLocation(), District + V(-24., 357., 51.), Drop) +
                             Up * (12. * FMath::Abs(Echo(T, Mask, 22., 7.))));
            Head.SetRotation(FRotator(0., 23. * Drop, -36. * Drop).Quaternion() * Head.GetRotation());
            Origin->SetBoneTransformByName(TEXT("Head"), Head, World);
        }
        auto Hide = [&](FName Name) {
            const int I = Origin->GetBoneIndex(Name);
            if (I != INDEX_NONE)
                Origin->BoneSpaceTransforms[I].SetScale3D(V(.0001));
        };
        Hide(TEXT("Halo"));
        if (T >= Blow + .09)
            Hide(TEXT("Gem"));
        Origin->MarkRefreshTransformDirty();
        Origin->RefreshBoneTransforms();
        Origin->SetVisibility(T < 28.63);
        Ash->SetScalarParameterValue(TEXT("Height"), -90. + 145. * End + 236. * Ease(T, 28.16, 28.63));
    }

    struct Ring
    {
        V Centre;
        double Yaw, Spin, Tilt;
        FQuat Turn() const { return FRotator(-Tilt, Yaw, Spin).Quaternion(); }
    };

    Ring Orbit(double T) const
    {
        const double Shield = Swell(T, 8.87, 9.41, 10.05, 11.17);
        const double Dip = WheelDip(T);
        const double Wrench = Ease(T, 9.65, 10.);
        const double Saw = Ease(T, 14.38, 15.76);
        const double Back = Ease(T, 20.51, 21.44);
        const double Retreat = Ease(T, 21.53, 22.47);
        const double Stand = Ease(T, 25.61, 27.52);
        const double Drop = FMath::Square(FMath::Clamp((T - 28.45) / (Rim - 28.45), 0., 1.));
        const double Tilt = 90. * Drop - 6. * FMath::Abs(Echo(T, Rim, 17., 5.));
        const double Rad = FMath::DegreesToRadians(Tilt);
        const double Spin = 18. * FMath::Min(T, 8.9) + 90. * Wrench +
                            867. * FMath::Max(0., FMath::Min(T, 20.59) - 14.62) + 49. * Echo(T, 20.59, 16., 6.);
        V C(131., 247., 254. + 7. * sin(T * 1.9));
        C = FMath::Lerp(C, Strike + V(98., 7., 97. - Dip), Shield);
        C += V(0., -248., 152.) * sin(UE_DOUBLE_PI * Shield);
        C = FMath::Lerp(C, V(0., -146., 532. - 157. * Ease(T, 15.61, 17.01)), Saw);
        C = FMath::Lerp(C, V(0., -33., 212. + 24. * Echo(T, Stone, 16., 4.)), Back);
        C = FMath::Lerp(C, V(0., Landing - (Spear ? 19. : 58.) - (Spear ? 153. : 115.) * Ease(T, Blow, 25.45), 240. + (Heavy ? 29. : 0.)), Retreat);
        // Pivot about the bottom tooth. The opening sweeps over the bowed
        // head before coming to rest with the knee close to its centre.
        const double Reach = 166.;
        C = FMath::Lerp(C, V(0., Landing - Reach + Reach * sin(Rad), Reach * cos(Rad) + 16.), Stand);
        return {C, 90. * (Shield + Back), Spin, Tilt};
    }

    void TurnWheel(double T)
    {
        const Ring R = Orbit(T);
        Wheel->SetWorldLocation(District + R.Centre);
        const FTransform Frame(R.Turn() * Axle, District + R.Centre, V(Size));
        Wheel->SetBoneTransformByName(TEXT("Halo"), Frame, EBoneSpaces::WorldSpace);
        Wheel->RefreshBoneTransforms();
    }
    void Camera(double T, Shot &Out) const
    {
        const auto &H = Out.Hero;
        const auto &Body = Meadow::Build(Clothes.Body);
        const V Face = H.Feet + H.Facing().RotateVector(V(-H.Sway.Y, 24. + H.Sway.X + .86 * H.Lean,
                                       Body.Visor.Z + H.Sway.Z - 50. * H.Kneel - .43 * H.Lean));
        const V Head = Bone(TEXT("Head"));
        auto &Cam = Out.Camera;
        const double Breath = 2. * sin(T * 1.6);
        if (T < 0.)
        {
            Out.Cut = 16;
            Out.Hero.Feet = V(0., 0., -4000.);
            Cam = {Head + V(-402. + 33. * sin(.3 * T), -284., -54. + Breath), Head + V(0., 17., 27.), 47., 0., 5.};
        }
        else if (T < 4.)
        {
            Out.Cut = 1;
            const double U = Ease(T, -.44, 4.62);
            Cam = {V(-243. + 57. * U, -1552. + 322. * U, 21. + 34. * U),
                   V(0., H.Feet.Y + 344., 180. + 53. * U), 59., 0., 7.4};
        }
        else if (T < 5.4)
        {
            Out.Cut = 2;
            const double U = Ease(T, 3.78, 5.57);
            Cam = {V(-337. + 69. * U, 350. - 134. * U, 224. + 19. * U), Head + V(-8., -7., 22.), 49., 0., 3.2};
        }
        else if (T < 9.)
        {
            Out.Cut = 3;
            const double U = Travel(T, 5.31, 9.28, .45);
            Cam = {V(-1071. + 294. * U, H.Feet.Y + 325. - 271. * U, 219. - 144. * U),
                   V(0., .51 * H.Feet.Y + 95., 176. - 29. * Swell(T, 7.42, Duck, 8.11, 8.72)), 66., 0., 9.};
        }
        else if (T < 11.2)
        {
            Out.Cut = 4;
            const double U = Ease(T, 8.83, 11.48), Fall = Ease(T, 9.87, 11.07);
            const double Kick = Echo(T, Block, 29., 6.);
            Cam = {V(-388. - 206. * U, -551. + 401. * U, 123. + 86. * U + 9. * Kick),
                   FMath::Lerp(Strike + V(0., -47., 69. + 6. * Kick), H.Feet + V(0., 65., 106.), Fall),
                   60., 0., 6., -3. * Kick};
        }
        else if (T < 14.4)
        {
            Out.Cut = 5;
            const double U = Ease(T, 11.03, 14.69);
            Cam = {V(-916. + 221. * U, -238. + 173. * U, 243. - 207. * U),
                   V(0., .5 * H.Feet.Y + 79., 162. - 37. * U), 63., 0., 7.};
        }
        else if (T < 17.)
        {
            Out.Cut = 6;
            const double U = Ease(T, 14.17, 17.33);
            Cam = {V(-531. + 125. * U, 128. - 98. * U, 13. + 9. * U),
                   V(0., -148., 205. - 37. * U), 77., 0., 6.};
        }
        else if (T < 19.)
        {
            Out.Cut = 7;
            const double U = Ease(T, 17.28, 18.91);
            Cam = {Face + V(-121. - 137. * U, 176. - 203. * U, -35. + 26. * U),
                   FMath::Lerp(Face, H.Palm + V(0., 40., 13.), U), 39. + 13. * U, 0., 3.3};
        }
        else if (T < 22.4)
        {
            Out.Cut = 8;
            const double U = Ease(T, 19.09, 22.58), Kick = Echo(T, Stone, 22., 5.);
            Cam = {V(-908. - 192. * U, -98. + 148. * U, 153. - 61. * U + 13. * Kick),
                   V(0., -36. - 109. * Swell(T, 20.24, 21.23, 21.47, 22.35), 198. - 47. * U + 7. * Kick),
                   63., 0., 8., 2. * Kick};
        }
        else if (T < Leap)
        {
            Out.Cut = 9;
            const double U = Ease(T, 22.32, 24.41);
            Cam = {H.Feet + V(-481. + 125. * U, 93. - 264. * U, 19. + 18. * U),
                   H.Feet + V(0., 67. + 76. * U, 92. + 36. * U), 64., 0., 5.};
        }
        else if (T < Blow)
        {
            Out.Cut = 10;
            const double U = Ease(T, 24.08, 25.37);
            const V Centre = Orbit(T).Centre;
            Cam = {V(-254. - 67. * U, 546. - 117. * U, 268. + 77. * U), Centre + V(0., -32., -12.), 62., 0., 7.};
        }
        else if (T < 28.2)
        {
            Out.Cut = 11;
            const double U = Ease(T, 25.89, 28.52), Kick = Echo(T, Blow, 26., 5.);
            const V Aim = FMath::Lerp((Head + Face + Contact) / 3., V(0., (Landing + 373.) * .5, 126.), U);
            Cam = {Aim + V(-481. - 356. * U - .65 * Tip.Size(), -61. + 154. * U, -39. + 121. * U + 9. * Kick),
                   Aim + Up * (-8. + 6. * Kick), 51., 0., 5.8, -2. * Kick};
        }
        else if (T < 30.4)
        {
            Out.Cut = 12;
            const double U = Ease(T, 28.06, 30.72), Kick = Echo(T, Rim, 21., 4.8);
            Cam = {V(-842. - 144. * U, Landing + 324. - 188. * U, 204. + 173. * U + 22. * Kick),
                   V(0., Landing - 36., 147. - 85. * Ease(T, 28.83, 29.73) + 8. * Kick), 57., 0., 7., 2.6 * Kick};
        }
        else if (T < Loose)
        {
            Out.Cut = 13;
            const double U = Ease(T, 30.21, 33.69);
            Cam = {V(-151. + 90. * U, Landing + 387. - 86. * U, 92. + 23. * U + Breath),
                   FMath::Lerp(Face, H.Palm, .46) + V(0., 0., -14.), 53., 0., 4.};
        }
        else
        {
            Out.Cut = 14;
            const double U = 1. - exp(-.42 * (T - Loose));
            Cam = {V(-332. - 164. * U, Landing - 588. - 143. * U, 164. + 406. * U + Breath),
                   V(0., Landing + 47. + 247. * U, 91. + 34. * U), 59., 0., 8.};
        }
    }

    void Play(double Time, Shot &Out) override
    {
        const double T = Held(Held(Time, Block, .1), Blow, .15);
        Move(FMath::Max(0., T), Out.Hero);
        if (Origin && Wheel)
        {
            Pose(T, Out.Hero);
            TurnWheel(T);
            Camera(T, Out);
        }
        auto &L = Out.Light;
        L.SunYaw = 78.;
        L.SunPitch = -33.;
        L.Sun = 4.35;
        L.SunTint = FLinearColor(1.f, .73f, .53f);
        L.Face = .63;
        L.Rim = 3.2;
        L.Bounce = L.Fill = 0.;
        L.Sky = .89;
        L.Bloom = .32;
        L.Air = FLinearColor(.046f, .084f, .16f);
        L.Veil = 584.;
        L.Density = .13;
        L.Haze = .51;
        L.Shadows = 2460.;
        Out.Dark = T < 0. ? 0. : 1. - Ease(T, 0., .64);
    }
};
} // namespace
static const Billing LastBossBilling(TEXT("LastBoss"), TEXT("The Origin falls"), TEXT("The last thread is drawn tight."),
                                      []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<LastBoss, ESPMode::ThreadSafe>(); });
} // namespace Cinema

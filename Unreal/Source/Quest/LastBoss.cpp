#include "Cinema.h"
#include "LastBossCues.h"
#include "Async/ParallelFor.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "QuestLandscape.h"
#include "QuestTerrainArt.h"

// The fight for the Origin. The same wheel stops the first blow, frames
// the second and falls over the hero. The last thread goes free.
namespace Cinema
{
namespace
{
using namespace OriginCues;
constexpr double Tau = UE_DOUBLE_PI * 2., Size = 1.13, Stature = 2.16;
const V Up(0., 0., 1.);
constexpr uint32 Hues[] = {0xffab49, 0xc698ff, 0x83dfff, 0xffdd7f, 0xc2daeb, 0xff8b78};
constexpr uint32 Gold = 0xffca59;
const V Crown(143., 619., 0.);
// The mask and its sockets share a cut. The wheel carries the mask rig
// out of the shot, but the sockets are part of the road's effects mesh.
constexpr double RiseShot = 30.4;
constexpr bool ShowMask(double T) { return T > Release && T < RiseShot; }
static_assert(ShowMask(Mask) && ShowMask(Rim) && !ShowMask(Loose));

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

// What the hero brings to the fight, and what of the staging hangs on it.
struct Arms
{
    Meadow::Figure Body = Meadow::Figure::Rowan;
    bool Spear = false, Great = false, Heavy = false, Mace = false, Short = false;
    V Tip;
    double Landing = 0., Takeoff = 0.; // Where the last leap ends and begins.
    explicit Arms(const Meadow::Outfit &Worn) : Body(Worn.Body)
    {
        const auto &W = Worn.Weapon;
        Spear = W.Is(TEXT("Spear"));
        Great = W.Is(TEXT("Greatsword"));
        Mace = W.Is(TEXT("Mace"));
        Heavy = Mace || W.Is(TEXT("Axe"));
        Short = W.Is(TEXT("Dagger"));
        Tip = Spear ? Meadow::LanceAxis * Meadow::LanceTip : Mace ? V(0., 14., 102.) : Heavy ? V(0., 34., 95.) : Up * W.BladeEnd();
        // A long point reaches the light while its bearer is still inside the wheel.
        Landing = 330. - Tip.Size() * (Heavy ? .8 : 1.) - 59. * Measure(Body).Reach;
        Takeoff = Landing - 329. - (Spear ? 23. : 0.);
    }
    double Bite() const { return Heavy || Spear ? .97 : Short ? .84 : .8; }
    double DeflectAt() const { return Heavy ? .96 : Spear ? .44 : Short ? .71 : .56; }
};
Meadow::Outfit Swordsman()
{
    Meadow::Outfit Kit;
    Kit.Weapon = {TEXT("Sword"), TEXT("Common")};
    return Kit;
}
// The sequence was performed with these.
const Arms &Plain()
{
    static const Arms Kit(Swordsman());
    return Kit;
}

struct LastBoss final : Film
{
    Meadow::Outfit Clothes = Swordsman();
    Arms Own = Plain();
    Script Lines{{{TEXT("Dodge"), Dodge}, {TEXT("Parry"), Parry}, {TEXT("Duck"), Duck}, {TEXT("Block"), Block}, {TEXT("Knee"), Knee},
                  {TEXT("Pull"), Pull}, {TEXT("Haul"), Haul}, {TEXT("Stone"), Stone}, {TEXT("Leap"), Leap}, {TEXT("Blow"), Blow},
                  {TEXT("Release"), Release}, {TEXT("Mask"), Mask}, {TEXT("Rim"), Rim}, {TEXT("Loose"), Loose}, {TEXT("Rest"), Rest}}};
    Trek Trail;
    Mesh Floor, Sky{false}, Dust{false}, Mist{false};
    Bestiary::Form Form;
    UPoseableMeshComponent *Origin = nullptr, *Wheel = nullptr;
    UProceduralMeshComponent *Light = nullptr, *Smoke = nullptr, *Shade = nullptr, *Chips = nullptr;
    UPointLightComponent *Palm = nullptr, *Ember = nullptr;
    Lens View;
    double SceneTime = 0.;
    V Middle = District; // Of the set, in the world.
    V Parried, Graze, Strike, PlainStrike;
    FQuat Axle, RestHead;
    FTransform MaskPose;
    V Tips[10];
    V Eye, OtherEye;
    static V Dais(double T) { return V(0., 163., 97.) * (1. - Ease(T, 3.47, 5.39)); }
    static constexpr double Resting = 262., Charging = 22.4;

    const TCHAR *Sequence() const override { return TEXT("/Game/Scenes/S_LastBoss.S_LastBoss"); }
    bool Cue(const TMap<FName, double> &Marks, const Trek &Walked) override
    {
        Trail = Walked;
        return Lines.Read(Marks);
    }
    double Length() const override { return Lines.Now(Rest); }
    const TCHAR *Title() const override { return TEXT("THE ORIGIN FALLS"); }
    double TitleAt() const override { return Lines.Now(34.); }
    TConstArrayView<Caption> Captions() const override { return {}; }

    void Cast(const Role &Role) override
    {
        Clothes = Role.Again ? Role.Now : Role.Before;
        // Nobody brings down the Origin with bare hands.
        if (!Clothes.Weapon.Worn())
            Clothes.Weapon = Swordsman().Weapon;
        Own = Arms(Clothes);
        Form = Bestiary::Identify(TEXT("The Origin"), TEXT(""), true, 50);
    }

    // The road set ends just outside the gameplay view. The reverse
    // angle and the last crane shot both look along the paving.
    void ExtendRoad()
    {
        FRandomStream Wear(191);
        for (int S : {-1, 1})
        {
            Floor.Block({0., 3295. * S, -43.}, {498., 1805., 35.}, Finish(0x201e35));
            for (int I = -8; I < 8; ++I)
            {
                const double Side = Ease(FMath::Abs(I + .5), 1.5, 6.5);
                const auto Stone = Meadow::Terra::Blend(0x766782, 0x2f3251, .72 * Side);
                for (int J = 15; J < 56; ++J)
                {
                    const V P(I * 58. + 29., S * (J * 91. + 45.5) + (I % 2 ? 36. : 0.), -3.);
                    Meadow::Terra::Paver(Floor, P, 28.67, 45.08, Stone.Shade((.82 - .28 * Side) * Wear.FRandRange(.85, 1.048)));
                }
            }
            for (double X : {-258., -208., 208., 258.})
                Floor.Block({X, 3166. * S, -2.}, {1.84, 1929., .61}, Finish(0xb98356, .54, .62));
        }
    }

    void Draft() override
    {
        ParallelFor(2, [&](int I) {
            if (I)
                return ScoreFight(Sound, Lines, Trail.Footfalls());
            Meadow::Country::Build(Floor, Sky, Dust, Mist, 50, 5);
            ExtendRoad();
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

    static double Stopped(double T) { return Held(Held(Held(T, Block, .1), Blow, .15), 25.396, .065); }

    // The sequence has the weight. The hands follow it here, because they differ
    // from weapon to weapon.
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

    // One moving contact, shared by the mask, the weapon and the camera.
    // The eye travels with the recoiling head. The cut then travels down
    // from it, taking the arms, the hanging body and finally the feet.
    static V Brow(double T)
    {
        const double Arch = Ease(T, Blow, 25.84);
        return V(-19., 330. + 83. * Arch + 23. * Echo(T, 25.43, 15., 5.), 415. + 24. * Arch - 24. * Ease(T, 25.92, 26.64));
    }

    static V WoundAt(double T)
    {
        const double Tear = Ease(T, 25.91, 26.68);
        return Brow(T) + V(-4., 16., -290.) * Tear;
    }

    void Grip(double T, Actor &H, const Arms &A) const
    {
        const auto &Body = Meadow::Build(A.Body);
        const auto &[Of, Spear, Great, Heavy, Mace, Short, Tip, Landing, Takeoff] = A;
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
            {26.69, {-42, 58, -19}, {54, 57, -11}, 94, 11},
            {27.03, {-55, -11, -41}, {56, 36, -38}, 105, 54},
            {27.38, {-57, 51, -64}, {49, 60, -63}, 105, 38},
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
        Sample(T, Keys, [&](const Hands &Was, const Hands &Next, double U) {
            Hand = FMath::Lerp(Was.Weapon, Next.Weapon, U);
            Free = FMath::Lerp(Was.Free, Next.Free, U);
            Angle = FMath::Lerp(Was.Swing, Next.Swing, U);
            Across = FMath::Lerp(Was.Across, Next.Across, U);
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
        // The silk catches the wrist, the forearm, two ankles, the ribs and the weapon.
        // The sequence has what the body feels of it.
        Hand += V(11., 34., 11.) * Echo(T, Catch[0], 21., 6.) + V(11., 34., -39.) * Echo(T, Catch[5], 21., 6.);
        Free += V(-9., 39., 21.) * Echo(T, Catch[1], 21., 6.);
        const V Shifted(-H.Sway.Y, H.Sway.X, H.Sway.Z - 50. * H.Kneel);
        const V Shoulder = H.Feet + H.Facing().RotateVector(Shifted + Up * Body.SwordArm.Z);
        H.Give = H.Reach = 1.;
        H.Hilt = Shoulder + Hand * R;
        H.Palm = Shoulder + Free * R;
        const double Ground = Swell(T, 7.58, Duck, 7.93, 8.25) + Swell(T, 10.77, 11., 11.08, 11.31);
        // Brace the off hand on the lead knee until the gaze follows the
        // gold thread away from it. The second kneel catches the same knee.
        const double Brace = Swell(T, 13.77, Knee, 17.29, 17.94) + Swell(T, 26.87, 27.42, 30.36, 30.98);
        H.Palm = FMath::Lerp(H.Palm, H.Feet + V(25., 48., 74.) * R, Brace);
        H.Palm.Z = FMath::Lerp(H.Palm.Z, 10., Ground);
        H.Hilt.Z = FMath::Lerp(H.Hilt.Z, 15., Swell(T, 13.87, Knee, 14.67, 15.51) + Swell(T, 15.51, 15.91, 16.73, 17.47));
        H.Hilt.Y -= 21. * Swell(T, 14.43, 14.98, 18.95, 19.36);
        // Keep the edge inside the circle until the rim is down.
        const double Shelter = Swell(T, 28.42, 29.17, 31.13, 31.8);
        Angle = FMath::Lerp(Angle, 88. + (Spear ? 18. * Ease(T, 30., 30.7) : 0.), Shelter);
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
        const double Thrust = Swell(T, 24.78, Blow, 26.67, 27.18);
        H.Hilt.X = FMath::Lerp(H.Hilt.X, -19., Thrust);
        if (Short)
            H.Palm += V(-19., 56., 11.) * Thrust;
        if (!Heavy)
            H.Hilt.Z -= 14. * Thrust;
        // Leave the edge just clear of the road even during the binding.
        const double Limit = 90. + FMath::RadiansToDegrees(asin(FMath::Clamp((H.Hilt.Z - 8.) / Tip.Size(), 0., 1.)));
        Angle = FMath::Min(Angle, Limit);
        H.Steel = FRotator(0., Across, Angle).Quaternion() * FQuat::FindBetweenNormals(Tip.GetSafeNormal(), Up);
        if (T > Block && T < 9.95 && !Mace)
        {
            const double Sink = WheelDip(T);
            const double Lock = 1. - Ease(T, Short ? 9.61 : 9.72, 9.95);
            H.Hilt += (Strike - Up * Sink - Edge(H, A, A.Bite())) * Lock;
        }
        // Set the point first. The guard follows, then the hips swing
        // underneath it. On the spear the hands run up the trapped shaft.
        const double Pin = Swell(T, 24.81, Blow, 26.63, 27.14);
        if (Pin > 0.)
        {
            const double Drive = Ease(T, Blow, 25.43);
            const double Hang = Ease(T, 25.46, 25.94);
            const double Tear = Ease(T, 25.91, 26.68);
            const double Pitch = Heavy ? 127. - 43. * Hang + 26. * Tear : 90. - 12. * Hang + 17. * Tear;
            H.Steel = FQuat::Slerp(H.Steel, FRotator(0., 0., Pitch).Quaternion() *
                                   FQuat::FindBetweenNormals(Tip.GetSafeNormal(), Up), Pin);
            H.Slide = Spear ? 78. * Drive * Pin : 0.;
            const double Stop = Heavy ? Tip.Size() - 21. : Spear ? 41. : 28.;
            const double Depth = FMath::Lerp(Tip.Size(), Stop, Drive) + 16. * Tear;
            const V Along = H.Steel.RotateVector(Tip.GetSafeNormal());
            V Mark = WoundAt(T) - Along * Depth;
            if (T < Blow)
                Mark -= V(0., 330. * (Blow - T), 0.);
            // Use the hilt as the pivot of the swing. Keep both soles
            // clear of the stones until the last part of the downward cut.
            const V Reach = FMath::Lerp(V(-19., 59., Heavy ? 7. : -14.),
                                        V(-19., 38., 52.), Hang) * R;
            const V Want = Shoulder + Reach;
            V Offset = Mark - Want;
            if (T > Blow)
            {
                const double HangHeight = 205. * (1. - Ease(T, 26., 26.62));
                Offset.Z = FMath::Lerp(Offset.Z, HangHeight - 3. - H.Feet.Z, Hang);
            }
            H.Feet += Offset * Pin;
            H.Hilt = FMath::Lerp(H.Hilt, Mark, Pin);
            H.Palm += Offset * Pin;
        }
        H.Wrist = FRotator(0., -21. + 31. * Wound, 43. - 63. * Wound + 36. * Ground);
        H.Left.Fist = 1. - Ease(T, 32.82, 33.27);
        H.Left.Open = .6 * Swell(T, 32.89, 33.3, 33.66, 34.29);
        if (Two)
        {
            const double Hold = Swell(T, 5.96, 6.56, 7., 7.37) + Swell(T, 8.26, 8.92, 9.95, 10.56) +
                                Swell(T, 23.21, 24.08, 26.79, 27.23);
            const V Shaft = H.Steel.RotateVector(Tip.GetSafeNormal());
            const double Slip = Swell(T, 9.5, 9.71, 9.91, 10.25) + Swell(T, 25.2, 25.61, 26.41, 26.81);
            H.Palm = FMath::Lerp(H.Palm, H.Hilt + Shaft * (Spear ? 22. - 15. * Slip : -25.), Hold);
            H.Wrist = FQuat::Slerp(H.Wrist.Quaternion(), H.Facing().Inverse() * H.Steel, Hold).Rotator();
        }
    }
    static double WheelDip(double T) { return 20. * Ease(T, Block, 9.7) + 14. * Echo(T, Block, 22., 7.); }
    // The point of the weapon, or a place along it.
    static V Edge(const Actor &H, const Arms &A, double Along = 1.) { return H.Hilt + H.Steel.RotateVector(A.Tip - A.Tip.GetSafeNormal() * H.Slide) * Along; }
    V Bone(FName Name) const { return Origin->GetBoneLocation(Name) - Middle; }
    V Spindle(int I) const { return Wheel->GetBoneLocation(*FString::Printf(TEXT("Star%d"), I)) - Middle; }

    // Where the hero stands when the wheel, a thread or the ground is met. The weapon
    // is locked to the same place then, so these only have to be close.
    static Actor Standing(double T)
    {
        Actor H;
        H.Feet = T == Block ? V(0., -190., -3.) : T == Parry ? V(38., -583., -3.) : V(-13., -394., -3.);
        H.Sway = T == Block ? V(23., -7.7, -17.2) : T == Parry ? V(12., -4.5, -12.8) : V(24., -16.8, -48.1);
        H.Heading = T == Block ? 83. : 90.;
        return H;
    }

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
        Mesh Blank(false);
        Light = Stage.Put(Blank, Paint::Glow, false, Here);
        Smoke = Stage.Put(Blank, Paint::Smoke, false, Here);
        Shade = Stage.Put(Blank, Paint::Shade, false, FTransform(-Up * 2.32));
        Chips = Stage.Put(Blank, Paint::Solid, false, Here);
        Palm = Stage.Lamp(V::ZeroVector, 526., FLinearColor(1.f, .51f, .16f), false);
        Ember = Stage.Lamp(V::ZeroVector, 174., FLinearColor(1.f, .45f, .12f), false);
        Origin = Stage.Creature(Form);
        Wheel = Stage.Creature(Form);
        if (!Origin || !Wheel)
            return;
        // The stage of the game has no root, and the one in the editor has moved.
        if (const auto *Root = Origin->GetAttachParent())
            Middle = Root->GetComponentLocation() + District;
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
        const V Centre = Halo.GetLocation() - Middle;
        const FQuat Axes = FRotationMatrix::MakeFromYZ(Centre - Spindle(0), Spindle(1) - Centre).ToQuat();
        Axle = Axes.Inverse() * Halo.GetRotation();
        RestHead = Wheel->GetBoneTransformByName(TEXT("Head"), World).GetRotation();
        MaskPose = Wheel->GetBoneTransformByName(TEXT("Head"), World);
        FTransform Body = Wheel->GetBoneTransformByName(TEXT("Body"), World);
        Body.SetScale3D(V(.001));
        Body.SetLocation(V(0., 0., -100.));
        Wheel->SetBoneTransformByName(TEXT("Body"), Body, World);
        // The near eye in loomcraft.face, in the mask's rest frame.
        const auto Rest = EBoneSpaces::ComponentSpace;
        const auto Head = Origin->GetBoneTransformByName(TEXT("Head"), Rest);
        const V Front = Origin->GetBoneLocationByName(TEXT("Forward"), Rest).GetSafeNormal();
        const V Near = Origin->GetBoneLocationByName(TEXT("RaiseNear"), Rest) -
                       Origin->GetBoneLocationByName(TEXT("RaiseFar"), Rest);
        Eye = Head.InverseTransformVector(28. * Front + 25. * Near.GetSafeNormal() + 20.5 * Up);
        OtherEye = Head.InverseTransformVector(28. * Front - 25. * Near.GetSafeNormal() + 20.5 * Up);
        // Where the wheel meets this weapon, and where the plain one that the sequence was made with.
        Actor First = Standing(Block), Usual = First, Guard = Standing(Parry);
        Grip(Block, First, Own);
        Strike = Edge(First, Own, Own.Bite());
        Grip(Block, Usual, Plain());
        PlainStrike = Edge(Usual, Plain(), Plain().Bite());
        Grip(Parry, Guard, Own);
        Parried = Edge(Guard, Own, Own.DeflectAt());
        Graze = Standing(Duck).Feet + V(-9., 75., 146.);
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
        const V Change = Goal + Middle - Origin->GetBoneLocationByName(TEXT("Gem"), World);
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

    void Pose(double T)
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
        const double Arch = Swell(T, 25.43, 25.94, 26.12, 27.17);
        const double Open = Swell(T, 25.26, 25.86, 26.51, 27.81);
        const double End = Ease(T, 26.44, 27.63);
        const double Reaction = Echo(T, Block, 22., 6.) + Echo(T, Blow, 18., 4.);
        const double Snap = Echo(T, 25.43, 18., 5.);
        const double Draw = .17 * Clench + .15 * Swell(T, 21.47, 22.44, 24.67, 25.09);
        Bestiary::Cue Q{3. + T * .52, Draw, 0., 0., 130., 0., 0., Stature};
        Bestiary::Animate(Origin, Form, Q);
        const double Y = 296. - 101. * Ease(T, Stone, 21.27) + 330. * Escape + 88. * Ease(T, Blow, 25.91);
        const double Z = 70. + 4. * sin(T * 2.);
        const V Place = V(17., Y, Z) + Dais(T);
        Origin->SetWorldLocationAndRotation(Middle + Place,
            FRotator(0., -185. * (1. - Turn), 0.).Quaternion() * Origin->GetComponentQuat());
        const auto World = EBoneSpaces::WorldSpace;
        auto Rotate = [&](FName Name, double Pitch, double Yaw, double Roll) {
            auto Joint = Origin->GetBoneTransformByName(Name, World);
            Joint.SetRotation(FRotator(Pitch, Yaw, Roll).Quaternion() * Joint.GetRotation());
            Origin->SetBoneTransformByName(Name, Joint, World);
        };
        const double Loom = 14. * Swell(T, 5.25, 5.81, 10.17, 11.12) + 14. * Swell(T, 8.78, 9.32, 9.94, 10.7);
        Rotate(TEXT("Body"), -7. * Yank, 6. * Crash,
               -Loom - 23. * Clench - 26. * Yank + 12. * Escape + 10. * Reaction + 7. * Crash - 43. * End + 15. * Arch);
        Rotate(TEXT("Head"), -6. * Look, 68. * (Look - Turn) + 24. * Crash,
               12. * (Look - Turn) + 15. * Reaction + 14. * Yank - 28. * End + 26. * Arch + 34. * Snap);
        Rotate(TEXT("Mantle"), 0., -14. * End, -17. * End);
        Rotate(TEXT("RaiseNear"), 61. * Open, -38. * Open, 29. * Arch - 51. * End);
        Rotate(TEXT("RaiseFar"), -56. * Open, 47. * Open, 48. * Arch - 39. * End + 59. * (1. - Turn));
        Rotate(TEXT("SleeveNear"), 0., 31. * Open, 57. * Arch);
        Rotate(TEXT("SleeveFar"), 0., -37. * Open, -31. * Arch);
        Rotate(TEXT("GraspNear"), 3. * Cast, -18. * Pluck, -23. * Cast + 19. * Reaction);
        Rotate(TEXT("DigitNear1"), 0., 0., -48. * (Pluck + Swell(T, 4.94, 5.29, 5.42, 5.7)));
        for (int I = 0; I < 4; ++I)
            for (const TCHAR *Side : {TEXT("Near"), TEXT("Far")})
                Rotate(*FString::Printf(TEXT("Digit%s%d"), Side, I), 0., 0., -39. * Clench + 47. * Open);
        // The outer feathers lose tension in a wave, from the lowest
        // pair through the two at the crown.
        if (T > 26.28)
            for (const TCHAR *Side : {TEXT("Near"), TEXT("Far")})
                for (int I = 0; I < 6; ++I)
                {
                    const double Limp = Ease(T + .074 * I, 26.71, 27.77);
                    Rotate(*FString::Printf(TEXT("Quill%s%d"), Side, I), 0., 0., (97. - I * 9.) * Limp);
                    Rotate(*FString::Printf(TEXT("Nib%s%d"), Side, I), 0., 0., 27. * Limp);
                }
        if (T < 22.28)
        {
            double Low = 1000.;
            for (int I = 0; I < 10; ++I)
            {
                const auto Fold = Origin->GetBoneTransformByName(*FString::Printf(TEXT("Fold%d"), I), World);
                Low = FMath::Min(Low, Fold.TransformPosition(Tips[I]).Z);
            }
            const double Ground = Swell(T, 20.53, Stone, 21.44, 22.18);
            const double Hem = 60. + Dais(T).Z - 65. * Ground + 9. * FMath::Abs(Crash);
            Origin->AddWorldOffset(Up * ((Hem - Low) * (1. - Ease(T, 21.86, 22.28))));
        }
        Offer(Place + V(-87., -239. - 32. * Cast, 214. + 62. * Cast), Swell(T, 5.32, 5.74, 8.24, 8.88));
        Offer(Origin->GetComponentLocation() - Middle + V(-65., -273., 161.), Yank);
        // The palm comes up just too late. The blade passes through its
        // light and catches in the eye. The head takes the body with it.
        const double Set = Swell(T, 24.31, 25.09, 26.69, 27.48);
        if (Set > 0.)
        {
            const auto Head = Origin->GetBoneTransformByName(TEXT("Head"), World);
            Origin->AddWorldOffset((Middle + Brow(T) - Head.TransformPosition(Eye)) * Set);
        }
        const V Ward = FMath::Lerp(V(-39., 518., 181.), Brow(T) - V(0., 21., 5.), Ease(T, 24.77, 25.17));
        Offer(Ward, Swell(T, 23.56, 24.13, Blow, 25.52));
        Offer(V(-156., 631. - 69. * End, 303. - 194. * End), Swell(T, 25.29, 25.76, 28.83, 29.25));
        // A surviving mask is the last part to reach the ground.
        if (ShowMask(T))
        {
            auto Head = Origin->GetBoneTransformByName(TEXT("Head"), World);
            const double Drop = FMath::Square(Ease(T, 27.13, Mask));
            const double TurnMask = Ease(T, 27.21, Mask + .12);
            const double Bounce = Echo(T, Mask, 22., 7.);
            // Keep the mask on the unburned rig with the wheel. Its crest
            // rests across the road, clear of the hero's last two steps.
            const FQuat Flat = FRotator(61., -66., 23.).Quaternion() * RestHead;
            Head.SetLocation(FMath::Lerp(Head.GetLocation(), Middle + Crown + Up * 59., Drop) +
                             Up * (17. * FMath::Abs(Bounce)));
            Head.SetRotation(FRotator(0., 0., 14. * Bounce).Quaternion() *
                             FQuat::Slerp(Head.GetRotation(), Flat, TurnMask));
            MaskPose = Head;
        }
        auto Hide = [&](FName Name) {
            const int I = Origin->GetBoneIndex(Name);
            if (I != INDEX_NONE)
                Origin->BoneSpaceTransforms[I].SetScale3D(V(.0001));
        };
        Hide(TEXT("Halo"));
        if (T > Release)
            Hide(TEXT("Head"));
        if (T >= Blow - .016)
            Hide(TEXT("Gem"));
        // Let the shoulder feathers go first, then the two arms and the
        // ten individual panels of the robe. A height cut across the
        // whole character would slice all the hanging points at once.
        if (T > Mask && T < 29.26)
        {
            auto Shed = [&](FName Name, double Start, double Span, V Drift) {
                const double U = Ease(T, Start, Start + Span);
                if (U <= 0.)
                    return;
                auto Joint = Origin->GetBoneTransformByName(Name, World);
                Joint.AddToTranslation(Drift * U);
                Joint.SetScale3D(Joint.GetScale3D() * (1. - .999 * U));
                Origin->SetBoneTransformByName(Name, Joint, World);
            };
            for (int Side : {-1, 1})
            {
                const TCHAR *Tag = Side < 0 ? TEXT("Near") : TEXT("Far");
                for (int I = 0; I < 6; ++I)
                    Shed(*FString::Printf(TEXT("Quill%s%d"), Tag, I), Mask + .073 * I, .47,
                         V(Side * 116., 37., -51. - 11. * I));
                Shed(*FString::Printf(TEXT("Raise%s"), Tag), Mask + .31 + .11 * Side, .64,
                     V(Side * 87., 23., -104.));
            }
            for (int I = 0; I < 10; ++I)
            {
                const double A = Tau * I / 10.;
                Shed(*FString::Printf(TEXT("Fold%d"), I), Mask + .24 + .051 * ((I * 3) % 10),
                     .55, V(121. * sin(A), 84. * cos(A), -63.));
            }
            Shed(TEXT("Mantle"), Mask + .37, .61, V(0., 27., -97.));
            Shed(TEXT("Body"), Mask + .76, .59, V(0., 37., -87.));
        }
        Origin->MarkRefreshTransformDirty();
        Origin->RefreshBoneTransforms();
        Origin->SetVisibility(T < 29.26);
    }

    struct Ring
    {
        V Centre;
        double Yaw, Spin, Tilt, Scale;
        FQuat Turn() const { return FRotator(-Tilt, Yaw, Spin).Quaternion(); }
    };

    Ring Orbit(double T, const Arms &A, const V &Hit) const
    {
        const double Shield = Swell(T, 8.87, 9.41, 10.05, 11.17);
        const double Dip = WheelDip(T);
        const double Wrench = Ease(T, 9.65, 10.);
        const double Saw = Ease(T, 14.38, 15.76);
        const double Back = Ease(T, 20.51, 21.44);
        const double Retreat = Ease(T, 21.53, 22.47);
        const double Stand = Ease(T, 25.59, 27.61);
        const double Drop = FMath::Square(FMath::Clamp((T - 28.45) / (Rim - 28.45), 0., 1.));
        const double Tilt = 90. * Drop - 6. * FMath::Abs(Echo(T, Rim, 17., 5.));
        const double Rad = FMath::DegreesToRadians(Tilt);
        const double Spin = 18. * FMath::Min(T, 8.9) + 90. * Wrench +
                            867. * FMath::Max(0., FMath::Min(T, 20.59) - 14.62) + 49. * Echo(T, 20.59, 16., 6.);
        V C = V(236., 330., 369. + 7. * sin(T * 1.9)) + Dais(T);
        C = FMath::Lerp(C, Hit + V(98., 7., 97. - Dip), Shield);
        C += V(0., -248., 152.) * sin(UE_DOUBLE_PI * Shield);
        C = FMath::Lerp(C, V(0., -146., 532. - 177. * Ease(T, 15.61, 17.01)), Saw);
        C = FMath::Lerp(C, V(0., -33., 212. + 24. * Echo(T, Stone, 16., 4.)), Back);
        C = FMath::Lerp(C, V(0., A.Landing - (A.Spear ? 19. : 58.) - (A.Spear ? 153. : 115.) * Ease(T, Blow, 25.45), 315. + (A.Heavy ? 21. : 0.) + 74. * Ease(T, 24.38, 25.33)), Retreat);
        // Pivot about the bottom tooth. The opening sweeps over the bowed
        // head before coming to rest with the knee close to its centre.
        const double Spread = Swell(T, 28.57, 29.23, 31.96, 33.27);
        const double Scale = Size + .28 * Spread;
        const double Reach = 166. * Scale / Size;
        C = FMath::Lerp(C, V(0., Resting - Reach + Reach * sin(Rad), Reach * cos(Rad) + 16.), Stand);
        // The wheel answers the rising hero. Lift clear of the shoulders
        // before turning upright behind them. Let go with the last thread.
        const double Lift = Ease(T, 30.54, 31.78);
        const double Free = Ease(T, 32.94, 35.61);
        const double Rise = Ease(T, 31.51, 32.91);
        const double Cant = Swell(T, 30.58, 31.05, 31.51, 32.09);
        C += V(0., -211. * Rise, 346. * Lift + 438. * Free);
        return {C, 90. * (Shield + Back), Spin + 96. * Lift + 49. * Free,
                Tilt - 90. * Rise - 22. * Cant, Scale};
    }

    void TurnWheel(double T)
    {
        const Ring R = Orbit(T, Own, Strike);
        Wheel->SetWorldLocation(Middle + R.Centre);
        const FTransform Frame(R.Turn() * Axle, Middle + R.Centre, V(R.Scale));
        Wheel->SetBoneTransformByName(TEXT("Halo"), Frame, EBoneSpaces::WorldSpace);
        FTransform Face = MaskPose;
        if (!ShowMask(T))
        {
            Face.SetScale3D(V(.0001));
            Face.SetLocation(Middle - Up * 150.);
        }
        Wheel->SetBoneTransformByName(TEXT("Head"), Face, EBoneSpaces::WorldSpace);
        Wheel->RefreshBoneTransforms();
    }
    // All of the following positions come from this frame's completed rig.
    // A cut, a seek or a single dropped frame cannot leave a thread behind.
    struct Silk
    {
        Mesh Light{false}, Dust{false}, Stones{false}, Shadow{false};
        V Eye, Sight, Wide, Tall;
        double T, Bright;

        Silk(const Lens &Cam, double Time, double Most) : Eye(Cam.Eye), T(Time), Bright(Most)
        {
            Sight = (Cam.Target - Eye).GetSafeNormal();
            Wide = (Up ^ Sight).GetSafeNormal();
            Tall = Sight ^ Wide;
        }
        double Flash(double At) const
        {
            return Bright * Ease(T, At - .008, At + .033) * exp(-8. * FMath::Max(0., T - At - .033));
        }
        void Dot(V P, double R, uint32 Dye, double Power)
        {
            if (Power > .004 && ((P - Eye) | Sight) > 30.)
                Light.Glow(P, Wide * R, Tall * R, Finish(Dye, 1., 0., Power));
        }
        void Line(V A, V B, double W, uint32 Dye, double Power)
        {
            const V D = B - A;
            if (Power > .004 && D.SizeSquared() > .01)
                Light.Glow((A + B) * .5, D * .89, (D ^ Sight).GetSafeNormal() * W, Finish(Dye, 1., 0., Power));
        }
        // A hot core over the much wider, faint bloom of the strand.
        void Cord(V A, V B, uint32 Dye, double Power, double Width = 2.4)
        {
            Line(A, B, Width, Dye, Power * 1.6);
            Line(A, B, Width * 4., Dye, Power * .13);
        }
        void Burst(V From, double At, int Count, double Speed, int Seed)
        {
            const double Age = T - At;
            if (Age < 0. || Age > 1.46)
                return;
            FRandomStream F(Seed);
            for (int I = 0; I < Count; ++I)
            {
                const double A = F.FRandRange(0., Tau), Fast = F.FRand();
                const double D = Age - F.FRandRange(0., .103), Life = .29 + Fast;
                const V Velocity = V(cos(A), sin(A), 0.) * ((.19 + Fast) * Speed) + Up * F.FRandRange(65., 351.);
                if (D < 0. || D > Life)
                    continue;
                auto Arc = [&](double U) {
                    V P = From + Velocity * U - Up * (490. * U * U);
                    P.Z = FMath::Max(-1., P.Z);
                    return P;
                };
                Line(Arc(D), Arc(FMath::Max(0., D - .035)), .91 + Fast, I % 4 ? 0xffa742 : 0xfff4ce, 2.3 * (1. - D / Life));
            }
        }
        void Impact(V Centre, double At, double Radius, int Seed)
        {
            const double Age = T - At;
            if (Age < 0. || Age > 1.77)
                return;
            FRandomStream F(Seed);
            for (int I = 0; I < 82; ++I)
            {
                const double A = F.FRandRange(0., Tau), D = Age - F.FRandRange(0., .17);
                const double Speed = F.FRandRange(83., 280.), R = F.FRandRange(19., 58.) * (1. + .58 * D);
                const V P = Centre + V(cos(A), sin(A), 0.) * (Radius + Speed * (1. - exp(-2. * D))) + Up * (R * .22 + 16. * D);
                if (D > 0.)
                    Dust.Puff(P, Wide * R, Tall * R * .68, FLinearColor(.48f, .37f, .34f),
                              .19 * Swell(D, 0., .12, .31, 1.58), I * .71);
            }
        }
        void Crack(V From, V Direction, double At, double Width, int Seed)
        {
            const double D = T - At;
            if (D < 0.)
                return;
            FRandomStream F(Seed);
            const V Side = Direction.GetSafeNormal() ^ Up;
            V Last(From.X, From.Y, -1.8);
            for (int J = 0; J < 12 && D >= .018 * J; ++J)
            {
                V Next = Last + Direction * F.FRandRange(11., 27.) + Side * F.FRandRange(-2.6 * Width, 2.6 * Width);
                const V W = Side * (Width * (1. - .073 * J));
                Stones.Quad(Last - W, Next - W * .88, Next + W * .88, Last + W, Finish(0x160e22), Up);
                Line(Last + Up, Next + Up, 3.8, 0xffb853, 1.73 * exp(-3. * (D - .018 * J)));
                Last = Next;
            }
        }
    };

    void Warp(Silk &S, V Gem) const
    {
        const double T = S.T;
        if (T > 9.17)
            return;
        // A pluck travels up the warp and sets off a wave in the weft.
        const double Fade = 1. - Ease(T, 5.26, 9.16);
        for (int I = 0; I < 6; ++I)
        {
            const V Anchor = Spindle(I);
            const double A = Tau * I / 6.;
            const V End(821. * cos(A), 231. + 1380. * sin(A), 2410.);
            const double Start = I == 1 ? 1.14 : I == 4 ? 2.73 : -4.;
            V Last = Anchor;
            for (int J = 1; J <= 32; ++J)
            {
                const double U = J / 32.;
                const double D = T - Start - 1.38 * U;
                const double Wave = Echo(D, 0., 24., 4.);
                const V P = FMath::Lerp(Anchor, End, U) + V(39., 124., 0.) * Wave;
                S.Cord(Last, P, Hues[I], Fade * (.64 + 2. * FMath::Abs(Wave)), 2.7 + 5. * U);
                Last = P;
            }
            S.Cord(Gem, Anchor, Hues[I], Fade * Swell(T, Start - .47, Start, Start + .07, Start + .56));
            S.Dot(Anchor, 48., Hues[I], Fade * (.33 + 2. * S.Flash(Start)));
        }
        for (int K = 0; K < 9; ++K)
        {
            V Last;
            for (int J = 0; J <= 43; ++J)
            {
                const double U = J / 43., Lag = 1.26 * FMath::Abs(U - .5) + .067 * K;
                const double Wave = Echo(T, 1.27 + Lag, 18., 3.) + Echo(T, 2.89 + Lag, 17., 3.);
                const V P(-2250. + 4500. * U, 1520. + K * 171., 550. + K * 57. + 246. * FMath::Square(2. * U - 1.) + 154. * Wave);
                if (J)
                    S.Line(Last, P, 8., Hues[K % 6], Fade * (.36 + 1.23 * FMath::Abs(Wave)));
                Last = P;
            }
        }
    }

    void Attacks(Silk &S, V Gem, const FTransform &Weapon, V Head) const
    {
        const double T = S.T;
        const V Scar(0., -768., 0.);
        S.Crack(Scar - V(0., 109., 0.), V(0., .88, 0.), Dodge, 2.4, 73);
        if (T < 5.17 || T > 11.29)
            return;
        const V Guard = Weapon.TransformPosition(Own.Tip * Own.DeflectAt());
        const V Clip = Head + V(-4., 3., 28.);
        for (int I = 0; I < 3; ++I)
        {
            const double At = Dodge + I, D = T - At;
            if (D < -.59 || D > .54)
                continue;
            const double Lift = Ease(D, -.16, 0.), Away = Ease(D, .015, .45);
            const V Aim = I == 0 ? Scar + Up * (973. * (1. - Lift)) :
                          I == 1 ? Guard + V(-688., 0., 9.) * (1. - Lift) + V(354., -161., 263.) * Away :
                                   Clip + V(621. * (1. - Lift) - 737. * Away, 0., 0.);
            const double On = Swell(D, -.59, -.24, .13, .54);
            V Last = Gem;
            for (int J = 1; J <= 24; ++J)
            {
                const double U = J / 24.;
                const V P = FMath::Lerp(Gem, Aim, U) + Up * (sin(U * UE_DOUBLE_PI) * (131. * (1. - Lift) + 123. * Away));
                S.Cord(Last, P, Hues[I], On, 3.4);
                Last = P;
            }
            S.Dot(Aim, 71., Hues[I], .61 * On + 1.29 * S.Flash(At));
        }
        S.Burst(Scar, Dodge, 116, 202., 711);
        S.Burst(Parried, Parry, 126, 287., 412);
        S.Burst(Graze, Duck, 39, 197., 143);
        S.Burst(Strike, Block, 263, 361., 524);
        S.Dot(Strike, 98., 0xffdc87, .8 * S.Flash(Block));
        // Metal tears around a quarter of the wheel.
        for (int I = 0; I < 18; ++I)
        {
            const double A = .5 * UE_DOUBLE_PI * I / 17.;
            const V P = Strike + V(98., 7., 97.) - V(98. * cos(A) - 97. * sin(A), 0., 97. * cos(A) + 98. * sin(A));
            S.Dot(P - Up * WheelDip(T), 21., 0xffbe59, .5 * S.Flash(Block + I * .013));
        }
    }

    // The gold strand wraps the same forearm that it pulled. Keep the
    // winding on the live elbow-to-wrist line, not on the camera plane.
    V Wind(Silk &S, V Elbow, V Wrist, V Face) const
    {
        const double T = S.T;
        const V Arm = Wrist - Elbow, Axis = Arm.GetSafeNormal();
        const V X = (Axis ^ V(1., 0., 0.)).GetSafeNormal(), Y = Axis ^ X;
        const double Coil = Ease(T, 17.82, 18.67), Slide = Ease(T, 32.86, Loose);
        const double Pulse = Swell(T, 30.69, 31.29, 31.62, 32.43);
        const double Bright = Swell(T, Catch[1], Catch[1] + .09, 33.26, Loose);
        auto Curl = [&](double U) {
            const double A = -1.6 + Tau * U * (.74 + 1.52 * Coil);
            return Elbow + Arm * (.44 + .26 * U + .53 * Slide) +
                   (X * cos(A) + Y * sin(A)) * (13.8 + 4. * Slide) - Up * (14. * Slide);
        };
        const V Knot = Curl(1.);
        if (Bright > 0.)
        {
            V Last = Curl(0.);
            for (int J = 1; J <= 41; ++J)
            {
                const V P = Curl(J / 41.);
                S.Cord(Last, P, Gold, Bright * (.81 + Pulse), 1.79);
                Last = P;
            }
            S.Dot(Knot, 29., Gold, Bright * (.33 + Pulse));
        }
        const double Climb = Ease(T, 31.03, 31.97);
        const V Spark = FMath::Lerp(Knot, Face - V(8., -13., 0.), Climb) - V(15., 0., 0.) * sin(UE_DOUBLE_PI * Climb);
        S.Dot(Spark, 37., Gold, Pulse * .2);
        Ember->SetWorldLocation(Middle + Spark + V(-21., 22., 5.));
        Ember->SetIntensity((235. + 363. * Ease(T, 30.49, 31.21) + 560. * Pulse) * Bright);
        return Knot;
    }

    void Bind(Silk &S, V Source, const V (&Ends)[6]) const
    {
        const double T = S.T;
        if (T < 11.04 || T > 28.59)
            return;
        const double Slack = Ease(T, Release, Release + .9);
        const double Tight = Swell(T, 19.19, Pull, 19.62, 19.99) + Swell(T, Haul, Stone, 20.96, 21.39) +
                             Swell(T, 21.52, 22.28, 23.68, 24.36);
        for (int I = 0; I < 6; ++I)
        {
            const double D = T - Catch[I];
            // On the close reverse the metal is behind the near strands.
            // Keep the eye and the edge legible through the silk.
            const double Focus = Swell(T, 16.97, 17., 17.63, 18.49);
            const double Dive = Swell(T, 24.09, 24.23, 25.86, 26.63);
            const double On = Swell(T, Catch[I] - .3, Catch[I], 27.39, 28.53) *
                              (1. - .91 * Focus - .83 * Dive);
            if (On <= 0.)
                continue;
            const double CatchUp = Ease(D, -.3, 0.);
            const uint32 Dye = I == 1 ? Gold : Hues[I];
            const double A = Tau * I / 6.;
            const V Bow(cos(A), 0., sin(A));
            const V Anchor = FMath::Lerp(Source, V(143. * cos(A), 496. + I * 18., 1.), Slack);
            const V End = FMath::Lerp(Ends[I], V(91. * sin(A), Resting + 109. * cos(A), 1.), Slack);
            V Last = Anchor;
            for (int J = 1; J <= 24; ++J)
            {
                const double U = J / 24. * CatchUp, Bend = sin(UE_DOUBLE_PI * U);
                const double Whip = Echo(D - .17 * (1. - U), 0., 41., 6.) + Echo(T - .16 * U, Stone, 29., 6.);
                const double BowOut = (17. + 119. * (1. - CatchUp) + 37. * Whip + 3. * sin(13. * T + A)) * (1. - Tight);
                V P = FMath::Lerp(Anchor, End, U) + Bow * (Bend * BowOut * (1. - Slack));
                P += V(139. * sin(A + U * 4.8), 47. * cos(A + U * 5.), -196.) * (Bend * Slack);
                P.Z = FMath::Max(-.4, P.Z);
                const double Race = S.Flash(Blow + .18 + .48 * U);
                const double Power = (.66 + .36 * Tight + 1.87 * Race + .33 * S.Flash(Catch[I])) * On;
                S.Cord(Last, P, Dye, Power, 2.45);
                Last = P;
            }
            S.Dot(Last, 31., Dye, On * (.32 + 1.14 * S.Flash(Catch[I])));
        }
        // Each boot leaves its own furrow. The second pull travels back
        // along the same stones.
        const double Drag = Ease(T, 11.69, Knee);
        for (int Side : {-1, 1})
        {
            const V From(Side * 20., -427. + Side * 22., -1.97);
            const V To = From + V(0., 236. * Drag, 0.);
            const V W(3., 0., 0.);
            if (Drag > 0.)
                S.Stones.Quad(From - W, From + W, To + W, To - W, Finish(0x241830), Up);
            S.Line(From, To, 4., 0xffbb77, .67 * Swell(T, 11.7, 12.8, Knee, 15.57));
        }
    }

    void Unravel(Silk &S) const
    {
        const double T = S.T;
        if (T < Blow || T > 30.2)
            return;
        // The fissure grows only as far as the edge has torn, then bends
        // with the robe. It is still hot when the mask falls away.
        const double Fold = Ease(T, 26.51, 27.52);
        const V Chest = Bone(TEXT("Mantle"));
        const V Top = FMath::Lerp(Brow(T), Chest + V(-123., -64., 36.), Fold);
        const V Bottom = FMath::Lerp(WoundAt(T), Bone(TEXT("Body")) + V(-75., -47., -35.), Fold);
        for (int I = 0; I < 5; ++I)
        {
            V Prev = Top;
            for (int J = 1; J <= 24; ++J)
            {
                const double U = J / 24.;
                const V P = FMath::Lerp(Top, Bottom, U) + V(-9. * I, 11. * sin(37. * U + I), 0.) * sin(UE_DOUBLE_PI * U);
                const double Glow = Swell(T, 25.91, 26.21, 27.94 + .49 * U, 28.47 + .46 * U);
                S.Cord(Prev, P, I == 0 ? 0xfff4ce : 0xff9b37, Glow * (I == 0 ? .82 : .24), I == 0 ? 3. : 1.7);
                Prev = P;
            }
        }
        if (T < Mask)
            return;
        // The tear opens at the collar. The next strands pull free farther
        // down the cut, curl away from the folds and trail over the ground.
        FRandomStream Pick(728);
        for (int I = 0; I < 93; ++I)
        {
            const double A = I * Tau / 93., R = Pick.FRandRange(52., 104.);
            const double Start = Mask + Pick.FRandRange(.09, 1.13);
            const double D = (T - Start) / 1.02;
            if (D <= 0. || D >= 1.)
                continue;
            const V Out(cos(A), sin(A), 0.);
            const V P = FMath::Lerp(Top, Bottom, Ease(Start, Mask, Mask + 1.14));
            V Last = P;
            for (int J = 1; J <= 12; ++J)
            {
                const double U = J / 12., W = U * D;
                V Next = P + Out * (R * U + 309. * W) +
                         V(31. * U * sin(12. * W + I), 84. * W, -243. * W + 53. * U * sin(11. * W + A));
                Next.Z = FMath::Max(1., Next.Z);
                S.Line(Last, Next, 1.91, I % 3 ? 0xffb340 : Hues[I % 6], sin(UE_DOUBLE_PI * D) * (.19 + U));
                Last = Next;
            }
            S.Dot(Last, 8., 0xffedac, .86 * sin(UE_DOUBLE_PI * D));
        }
    }

    void LastThread(Silk &S, V Knot) const
    {
        const double T = S.T;
        if (T < 33.06)
            return;
        const double Float = Ease(T, 33.18, 35.06);
        const double On = Ease(T, 33.06, Loose);
        const V Centre = FMath::Lerp(Knot, V(-43., Resting + 96., 164.), Ease(T, 33.14, 34.69));
        for (int Sign : {-1, 1})
        {
            V Last = Centre;
            const double Length = 1086. * Ease(T, 33.12, 35.24);
            for (int I = 1; I <= 65; ++I)
            {
                const double Distance = Length * I / 65.;
                const double D = Distance / 720.;
                V P = Centre + V(-.87, .49, 0.) * (Sign * Distance);
                P.Z += (139. * D * D + Sign * 34. * D) * Float + 13. * sin(11. * D + 4. * T) * (1. - Float);
                double LightLeft = 1.;
                for (int J = 0; J < 6; ++J)
                {
                    const double Delta = Distance - (T - Loose - .15 - J * .145) * 657.;
                    const double Pulse = On * (1. - Ease(FMath::Abs(Delta), 15., 56.));
                    if (Pulse > 0.)
                    {
                        S.Line(Last, P, 5.1, Hues[J], Pulse * 1.21);
                        S.Line(Last, P, 16., Hues[J], Pulse * .14);
                        LightLeft *= 1. - Pulse;
                    }
                }
                S.Cord(Last, P, Gold, On * .68 * LightLeft, 2.71);
                Last = P;
            }
        }
    }

    void Posed(TFunctionRef<V(FName)> Joint, const FTransform &Weapon) override
    {
        if (!Origin || !Wheel)
            return;
        const double T = SceneTime;
        Silk S(View, T, Gentle ? .22 : 1.);
        const V Gem = Bone(TEXT("Gem")), Head = Joint(TEXT("Head"));
        const V Source = FMath::Lerp(Gem, WoundAt(T), Ease(T, Blow - .04, Blow + .09));
        const V Knot = Wind(S, Joint(TEXT("GuardForearm")), Joint(TEXT("GuardGrip")), Head);
        const V Ends[] = {Joint(TEXT("Grip")), Knot, Joint(TEXT("LeadFoot")), Joint(TEXT("RearFoot")),
                          Joint(TEXT("Chest")) + V(-17., 14., 6.), Weapon.TransformPosition(Own.Tip * .71)};
        Warp(S, Gem);
        Attacks(S, Gem, Weapon, Head);
        Bind(S, Source, Ends);
        Unravel(S);
        LastThread(S, Knot);
        const double Hit = S.Flash(Blow) + .63 * S.Flash(25.43);
        const double Burn = Swell(T, Blow, 25.46, Release, 27.47);
        const double Shine = 1. - Ease(T, 24.83, Blow);
        S.Dot(Gem, 69., Gold, Shine * .89);
        if (Hit > .01)
        {
            // Show the weapon against a fine lip of light, leaving the
            // centre of the eye open even during the contact hold.
            for (int I = 0; I < 18; ++I)
            {
                auto Lip = [&](double A) { return Source + V(-14., 21. * cos(A), 13. * sin(A)); };
                S.Line(Lip(Tau * I / 18.), Lip(Tau * (I + 1) / 18.), 1.65, Gold, Hit * 1.21);
            }
        }
        if (ShowMask(T) && T > Mask + .001)
        {
            // Cover the luminous insets of the live mask. The remaining
            // light flickers once in the wounded socket and dies.
            const double Dark = Ease(T, Mask, Mask + .29);
            for (V Socket : {Eye, OtherEye})
            {
                const V P = MaskPose.TransformPosition(Socket) - Middle;
                S.Stones.Oval(P, V(24., 20., 25.) * Dark, Finish(0x100f24), 14, true);
            }
            const double Glimmer = (1. - Ease(T, 28.18, 29.52)) * (1. + .46 * sin(19. * T));
            S.Dot(MaskPose.TransformPosition(Eye) - Middle + V(-22., -13., 7.), 43., Gold, Glimmer);
        }
        const V Candle = FMath::Lerp(Source, Bone(TEXT("Mantle")), Ease(T, Release, 27.53));
        Palm->SetWorldLocation(Middle + Candle + V(-41., -36., 18.));
        Palm->SetLightColor(FMath::Lerp(FLinearColor(1.f, .48f, .13f), FLinearColor(1.f, .92f, .77f), FMath::Min(1., Hit)));
        Palm->SetIntensity(3200. * Shine + 4900. * Hit + 3700. * Burn);
        const V Hem(16., 214., -1.), Fallen(0., Resting, -1.);
        S.Burst(Hem, Stone, 117, 276., 48);
        S.Burst(Brow(Blow), Blow, 113, 397., 119);
        S.Burst(Brow(25.43), 25.43, 76, 424., 432);
        S.Burst(Crown, Mask, 91, 194., 22);
        S.Impact(Hem, Stone, 27., 325);
        S.Impact(Crown, Mask, 31., 182);
        const double Radius = 122. * Orbit(Rim, Own, Strike).Scale;
        S.Impact(Fallen, Rim, Radius, 65);
        S.Crack(Hem, V(-.73, -.73, 0.), Stone, 4.3, 90);
        S.Crack(Hem, V(.73, .73, 0.), Stone, 3.5, 37);
        // The dust runs out from the teeth, leaving the centre undisturbed.
        for (int I = 0; I < 12; ++I)
        {
            const double A = Tau * I / 12.;
            const V Dir(cos(A), sin(A), 0.), Tooth = Fallen + Dir * Radius;
            S.Burst(Tooth, Rim, 13, 167., 803 + I);
            if (I % 3 == 0)
                S.Crack(Tooth, Dir * .59, Rim, 2., 605 + I);
        }
        const V Body = Bone(TEXT("Body"));
        S.Shadow.GroundShade(Body.X, Body.Y, 141., 193., (.28 + .53 * S.Flash(Stone)) * (1. - Ease(T, Mask, 28.73)));
        S.Shadow.GroundShade(Fallen.X, Fallen.Y, 164., 169., .51 * Swell(T, 29.29, Rim, 30.62, 31.44));
        if (ShowMask(T))
            S.Shadow.GroundShade(Crown.X, Crown.Y, 101., 152., .72 * Ease(T, Mask - .19, Mask));
        S.Shadow.Apply(Shade, Shade->GetMaterial(0));
        S.Light.Apply(Light, Light->GetMaterial(0));
        S.Stones.Apply(Chips, Chips->GetMaterial(0));
        S.Dust.Apply(Smoke, Smoke->GetMaterial(0));
    }

    // How far along the road the last charge, the leap and the landing are.
    static V Flight(double T, const Arms &A)
    {
        const double U = FMath::Clamp((T - Leap) / (Blow - Leap), 0., 1.), Land = Ease(T, 25.42, 25.95);
        return V(0., A.Takeoff + (A.Landing - A.Takeoff) * U + (Resting + 62. - A.Landing) * Land, A.Heavy ? 55. * (U - Land) : 0.);
    }
    // The hands and the weapon, the Origin and its wheel. The sequence was performed
    // with a sword, so another weapon moves the hero and the camera a little.
    void Dress(double Now, Shot &Out) override
    {
        const double T = Now < 0. ? Now : Stopped(Lines.Story(Now));
        SceneTime = T;
        Actor &H = Out.Hero;
        H.Gear = &Clothes;
        auto &Cam = Out.Camera;
        const double Taller = Measure(Clothes.Body).Taller;
        const V Shift = Out.Cut >= 9 && T >= 0. ? Flight(T, Own) - Flight(T, Plain()) : V::ZeroVector;
        H.Feet += Shift;
        if (Out.Cut == 4)
            Cam.Target += (Strike - PlainStrike) * (1. - Ease(T, 9.77, 10.63));
        else if (Out.Cut == 7 || Out.Cut == 13)
            Cam.Eye.Z += Taller, Cam.Target.Z += Taller;
        else if (Out.Cut == 9)
            Cam.Eye += Shift, Cam.Target += Shift;
        else if (Out.Cut == 10)
            Cam.Target += Orbit(T, Own, Strike).Centre - Orbit(T, Plain(), PlainStrike).Centre;
        else if (Out.Cut == 11)
            Cam.Eye.X -= .5 * (Own.Tip.Size() - Plain().Tip.Size());
        if (T >= 0.)
            Grip(T, H, Own);
        if (Origin && Wheel)
        {
            Pose(T);
            TurnWheel(T);
        }
        View = Cam;
    }
};
} // namespace
static const Billing LastBossBilling(TEXT("LastBoss"), TEXT("The Origin falls"), TEXT("The last thread is drawn tight."),
                                      []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<LastBoss, ESPMode::ThreadSafe>(); });
} // namespace Cinema

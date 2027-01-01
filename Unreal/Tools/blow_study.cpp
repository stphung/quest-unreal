// Strikes every blow with every weapon, without Unreal, and measures how far each
// hand stays from the place that the blow gives it. check_blows.py builds this
// with RowanMotion.cpp and with the lines of Meadow.cpp that aim a blow, so it
// runs what the game runs. Only the few Unreal types that they use are made here.
#include "../Source/Quest/Anatomy.h"
#include "../Source/Quest/ArmAudit.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#define TEXT(X) X
#define UE_DOUBLE_PI 3.14159265358979323846
using uint8 = uint8_t;
using uint32 = uint32_t;
using int32 = int32_t;

struct FVector
{
    double X = 0, Y = 0, Z = 0;
    static const FVector ZeroVector, UpVector, RightVector;
    FVector() = default;
    FVector(double A, double B, double C) : X(A), Y(B), Z(C) {}
    FVector(const Anatomy::Vec &V) : X(V.X), Y(V.Y), Z(V.Z) {}
    operator Anatomy::Vec() const { return {X, Y, Z}; }
    double &operator[](int I) { return I == 0 ? X : I == 1 ? Y : Z; }
    double operator[](int I) const { return I == 0 ? X : I == 1 ? Y : Z; }
    FVector operator+(const FVector &B) const { return {X + B.X, Y + B.Y, Z + B.Z}; }
    FVector operator-(const FVector &B) const { return {X - B.X, Y - B.Y, Z - B.Z}; }
    FVector operator*(double K) const { return {X * K, Y * K, Z * K}; }
    friend FVector operator*(double K, const FVector &A) { return A * K; }
    double operator|(const FVector &B) const { return X * B.X + Y * B.Y + Z * B.Z; }
    void operator+=(const FVector &B) { *this = *this + B; }
    void operator-=(const FVector &B) { *this = *this - B; }
    double SizeSquared() const { return *this | *this; }
    double Size() const { return std::sqrt(SizeSquared()); }
    FVector GetSafeNormal() const { return Size() < 1e-8 ? FVector() : *this * (1. / Size()); }
    static double Distance(const FVector &A, const FVector &B) { return (A - B).Size(); }
    static FVector CrossProduct(const FVector &A, const FVector &B) { return Anatomy::Cross(A, B); }
};
const FVector FVector::ZeroVector{}, FVector::UpVector{0, 0, 1}, FVector::RightVector{0, 1, 0};

struct FMath
{
    template <class T> static T Max(T A, T B) { return A > B ? A : B; }
    template <class T> static T Min(T A, T B) { return A < B ? A : B; }
    template <class T> static T Max3(T A, T B, T C) { return Max(Max(A, B), C); }
    template <class T> static T Clamp(T X, T A, T B) { return X < A ? A : X > B ? B : X; }
    static double Square(double X) { return X * X; }
    static double Sqrt(double X) { return std::sqrt(X); }
    static double Pow(double X, double Y) { return std::pow(X, Y); }
    static int RoundToInt(double X) { return static_cast<int>(std::floor(X + .5)); }
    static double Abs(double X) { return std::fabs(X); }
    static double Sin(double X) { return std::sin(X); }
    static double DegreesToRadians(double X) { return X * UE_DOUBLE_PI / 180.; }
    static double Atan2(double A, double B) { return std::atan2(A, B); }
    static double Lerp(double A, double B, double T) { return A + (B - A) * T; }
    static FVector Lerp(const FVector &A, const FVector &B, double T) { return A + (B - A) * T; }
    static double SmoothStep(double A, double B, double X) { return X >= B ? 1. : Anatomy::Ease(A, B, X); }
    static double CubicInterp(double A, double Out, double B, double In, double T)
    {
        const double S = T * T, C = S * T;
        return (2 * C - 3 * S + 1) * A + (C - 2 * S + T) * Out + (C - S) * In + (-2 * C + 3 * S) * B;
    }
};

struct FQuat : Anatomy::Turn
{
    static const FQuat Identity;
    FQuat(const Anatomy::Turn &T = {}) : Turn(T) {}
    FQuat(const FVector &Axis, double Angle) : Turn(Anatomy::About(Axis, Angle)) {}
    FQuat operator*(const FQuat &B) const { return Turn::operator*(B); }
    FVector RotateVector(const FVector &V) const { return (*this)(Anatomy::Vec(V)); }
    FVector UnrotateVector(const FVector &V) const { return Back()(Anatomy::Vec(V)); }
    FVector GetUpVector() const { return RotateVector({0, 0, 1}); }
    FQuat Inverse() const { return Back(); }
    static FQuat FindBetweenNormals(const FVector &A, const FVector &B) { return Anatomy::Toward(A, B); }
    static FQuat Slerp(const FQuat &A, const FQuat &B, double T)
    {
        const Anatomy::Turn Way = B * A.Inverse();
        const FVector Axis = FVector(Way.X, Way.Y, Way.Z) * (Way.W < 0 ? -1. : 1.);
        return Axis.Size() < 1e-9 ? A : FQuat(Axis, Way.Angle() * T) * A;
    }
};
const FQuat FQuat::Identity{};
struct FRotator
{
    double Pitch, Yaw, Roll;
    FRotator(double P, double Y, double R) : Pitch(P), Yaw(Y), Roll(R) {}
    FQuat Quaternion() const
    {
        const double K = UE_DOUBLE_PI / 360.;
        const double SP = sin(Pitch * K), CP = cos(Pitch * K), SY = sin(Yaw * K), CY = cos(Yaw * K), SR = sin(Roll * K), CR = cos(Roll * K);
        return Anatomy::Turn{CR * SP * SY - SR * CP * CY, -CR * SP * CY - SR * CP * SY, CR * CP * SY - SR * SP * CY,
                             CR * CP * CY + SR * SP * SY};
    }
    FVector RotateVector(const FVector &V) const { return Quaternion().RotateVector(V); }
};

#include "RowanMotion.cpp"
#include "GreatMid.h"

namespace
{
using Anatomy::Rest;
using Anatomy::Vec;
// From the grip back to the wrist, for each hero's right hand.
struct Hand
{
    const char *Name;
    Vec Rowan, Aspen;
};
const Hand Hands[] = {{"no wrist", {}, {}},
                      {"wrist at 9", {0, -9, 0}, {0, -9 * 80.9 / 94, 0}},
                      {"wrist at 11", {0, -11, 0}, {0, -11 * 80.9 / 94, 0}},
                      // Measured on the sculpted hands around a grip, where the wrist lies behind the shaft.
                      {"sculpted hand", {-6.7, -10.9, -2.7}, {-4.3, -8.9, -2.2}}};
const Hand *Palm = Hands;

// One arm of a body in rowan.py and aspen.py, with the names that Meadow.cpp uses.
struct Side
{
    Rest Of;
    Vec Root;
    double Missed = 0, Moved = 0;
    void Wear(Vec Wrist)
    {
        if (Anatomy::Length(Of.Wrist) == 0.)
        {
            Of.Wrist = Wrist;
            Of.Wrist.X *= -Of.Side;
        }
    }
    Anatomy::Settled Settle(const FVector &Way, const FQuat &Wrist, const FQuat &Chest, double Burden, double Out, const FVector &Slide,
                            double Holds, double Scale, double Loose, double Guide, bool Finish, double Relax) const
    {
        Rest R = Of;
        R.Hand = Of.Shoulder + (R.Hand - Of.Shoulder) * Scale;
        R.Elbow = Of.Shoulder + (R.Elbow - Of.Shoulder) * Scale;
        R.Wrist = R.Wrist * Scale;
        R.Reserve -= 1.24 * FMath::Clamp(Relax, 0., 1.) * (1. - Holds);
        const Vec Target = FVector(Of.Shoulder) + Chest.UnrotateVector(Way);
        return Anatomy::Settle(R, Of.Shoulder + (Root - Of.Shoulder) * Scale, Of.Shoulder,
                               {Target, Chest.Inverse() * Wrist, {0, 1, 0}, Out, FMath::Clamp(Holds, 0., 1.),
                                FMath::Clamp(Loose, 0., 1.), Burden, Chest.UnrotateVector(Slide), Guide}, Finish);
    }
    FVector Short(const FVector &Way, const FQuat &Wrist, const FQuat &Chest, double Burden, double Out, const FVector &Slide, double Full) const
    {
        const double Scale = Full / (Of.Upper() + Of.Lower());
        const auto Now = Settle(Way, Wrist, Chest, Burden, Out, Slide, 1., Scale, 0., Of.Side > 0. ? Burden : 0., false, 0.);
        const FVector Hand = FVector(Now.Got.Arm.Hand) - Of.Shoulder;
        return Way - Chest.RotateVector(Hand);
    }
    FVector Socket;
    double Strain = 0.;
    FQuat Held{};
    double RawRoll = 0., Tilt = 0.;
    template <class Rig> FVector Place(Rig, const FVector &Target, const FQuat &Wrist, const FQuat &Chest, double Burden, double Out, const FVector &Slide,
                  double Holds, double Loose, double Guide, bool Finish, double Relax)
    {
        const auto Now = Settle(Target - Socket, Wrist, Chest, Burden, Out, Slide, Holds, 1., Loose, Guide, Finish, Relax);
        const FVector Hand = Socket + Chest.RotateVector(FVector(Now.Got.Arm.Hand) - Of.Shoulder);
        const Anatomy::Turn Local = Now.Got.Eased * (Chest.Inverse() * Wrist);
        Strain = Anatomy::Strain(Now.Got.Arm, Local({0, 1, 0}), Local({0, 0, 1}), Of.Side);
        Held = Chest * Local;
        RawRoll = std::abs(Anatomy::Wound(Now.Got.Arm, Local({0,1,0}), Local({0,0,1})));
        Tilt = Anatomy::Between(Wrist.GetUpVector(), Held.GetUpVector());
        Missed = FVector::Distance(Hand, Target);
        Moved = FVector::Distance(Now.Shoulder, Of.Shoulder) * 94. / (Of.Upper() + Of.Lower());
        return Hand;
    }
};
struct Rig
{
    const Rest *Of;
    FVector Origin;
    FQuat Chest;
    FVector GetBoneLocationByName(const char *Name, int) const
    {
        const std::string Bone = Name;
        return Origin + Chest.RotateVector(Bone == "GuardArm" ? Of->Shoulder : Bone == "GuardForearm" ? Of->Elbow : Of->Hand);
    }
};
struct Physique
{
    const char *Name;
    FVector Ribs, SwordArm, GuardArm;
    double Reach;
    Side Right, Left;
    FVector Hand(const FVector &Target, bool Sword) const;
};
const Physique Rowans{"Rowan", {0, 5, 158}, {-24, -2, 194}, {22, 8, 192}, .84,
                      {{{-24, -2, 194}, {-24, -2, 155.36}, {-24, 38.32, 155.36}, -1, {}, {}}, {-4, 6, 190}, 0, 0, {}},
                      {{{22, 8, 192}, {21.832, 20.852, 155.544}, {12.76, 48.32, 183.6}, 1, {}, {}}, {4, 8, 190}, 0, 0, {}}};
const Physique Aspens{"Aspen", {0, 3.2, 160}, {-13.6, -1.6, 181.5}, {13.9, 6.6, 179.5}, .861,
                      {{{-13.6, -1.6, 181.5}, {-13.6, -1.6, 142}, {-13.6, 39.9, 142}, -1, {}, {}}, {-3.6, 5, 179}, 0, 0, {}},
                      {{{13.9, 6.6, 179.5}, {13.9, 19.5, 142.2}, {4.4, 48, 170.8}, 1, {}, {}}, {3.6, 6.6, 179}, 0, 0, {}}};
#include "blow_hand.inc"

struct Steel
{
    const char *Name;
    Rowan::Weapon Kit;
    double End;
    bool Held = true;
    bool Worn() const { return Held; }
    double BladeEnd() const { return End; }
};
const Steel Weapons[] = {{"dagger", {false, false, false, true, false}, 72}, {"sword", {false, false, false, false, false}, 128},
                         {"axe", {false, true, false, false, true}, 119},    {"mace", {false, true, false, false, false}, 126},
                         {"greatsword", {true, true, false, false, false}, 157}, {"spear", {false, false, true, false, false}, 175},
                         {"bare hands", {false, false, false, true, false}, 94, false}};
namespace Meadow
{
enum class Figure { Rowan, Aspen };
const Physique &Build(Figure Body) { return Body == Figure::Aspen ? Aspens : Rowans; }
const FVector LanceAxis(.29, 0, 1);
constexpr double LanceTip = 175;
constexpr double GreatswordSpacing = 21.;
constexpr double MinGreatswordSpacing = 18.;
}

// std::max can discard a NaN in the second hand before Worst sees it.
double Peak(double A, double B)
{
    return ::Meadow::ArmStudy::Worse(B, A) ? B : A;
}

struct Seen
{
    double Sword = 0, Guide = 0, Shoulder = 0, Other = 0;
    FVector Base;
    FQuat Support;
    FVector Hilt, Tip, Mark;
    double LeadStrain = 0., Roll = 0., Tilt = 0., Spacing = 0.;
    double Strain = 0.;
};

Seen Blow(const Physique &Limbs, const Steel &Weapon, const Rowan::Phrase &Gesture, double GuardZ, double HitTime,
          double Idle = 0., Rowan::GreatswordAim *Sequence = nullptr)
{
    using namespace std;
    const auto &Kit = Weapon.Kit;
    const bool Great = Kit.Great, Heavy = Kit.Heavy, Spear = Kit.Spear, Short = Kit.Short, Axe = Kit.Axe;
    const double ContactTime = Rowan::Contact;
    const auto Motion = [](double T, double A, double B) { return FMath::SmoothStep(A, B, T); };
    // Nothing but the blow: no walk, wound, rod, pail or scene.
    const bool TwoHands = Kit.TwoHands(), Leaving = false, OnBack = false, ShowRod = false;
    const double Clock = 0, Share = 0, Stooping = 0, Walk = 0, Flinch = 0, Stagger = 0, Rest = 0, Breath = 0, Lift = 0, Follow = 0,
                 Cycle = 0, PivotWeight = 0, TurnPhase = 0, Wind = 0, Single = 0, BounceZ = 0, LoadTurn = 0, Wound = 0, Tension = 0,
                 Grip = 0, TurnLead = 0, Glance = 0, Step = 0, ArmPhase = 0, Lag = 0, Carrying = 0, Unarmed = 0, Holster = 0,
                 Travel = 1;
    const struct
    {
        double Lean = 0, Heading = 0, Kneel = 0, Give = 0, Twist = 0, Bank = 0, Breath = 0, Shrug = 0, Clasp = 0, Slide = 0, Stow = 0;
        FVector Feet{0, 0, 0}, Hilt{0, 0, 0}, Sway{0, 0, 0};
        FQuat Steel{};
        FQuat Facing() const { return {}; }
    } Nobody, *Staged = &Nobody;
    const bool Acting = false, AtRoster = false, LedHands = false, IsAspen = std::string(Limbs.Name) == "Aspen";
    // An armed strike has no staged weight transfer or relaxed hand lift.
    constexpr double Bear = 0., Relax = 0., Planted = 0., EaseUp = 0.;
    constexpr double RestPose = 0.;
    Rowan::GreatswordAim SingleBlow;
    auto &GreatAim = Sequence ? *Sequence : SingleBlow;
    const double HoldsRight = 1., CarrySlant = 30.;
    const struct { double Ahead = 0., Rise = 0., Nod = 0.; } Paces;
    const struct { double Sway = 0., Lean = 0., ChestYaw = 0., ChestRoll = 0., HipRoll = 0., HipYaw = 0.; } Gaited;
    const struct { double Weight = 0; } Bucket;
    Side SwordSide = Limbs.Right, GuardSide = Limbs.Left;
    SwordSide.Of.FitElbow = GuardSide.Of.FitElbow = !IsAspen;
    SwordSide.Wear(IsAspen ? Palm->Aspen : Palm->Rowan);
    GuardSide.Wear(IsAspen ? Palm->Aspen : Palm->Rowan);

    auto K = Rowan::Strike(HitTime, Kit, Gesture);
    const FVector AuthoredHilt = K.Hilt;
    K.Hilt = Limbs.Hand(AuthoredHilt, true);
    K.Free = Limbs.Hand(K.Free, false);
    // This study aims a road strike from the authored pose. The editor's
    // hero-motion check exercises the native montage and its final IK.
    constexpr bool OnRoad = true, NativeGuard = false, FromGraph = false;
    constexpr double Swing = -1.; // The Unreal rehearsal covers montage playback.
#include "blow_aim.inc"
#include "blow_body.inc"
    // The same chain of bones that Meadow.cpp turns.
    const FVector Origin = Base + FVector(0, 0, 116) + Hips.RotateVector({0, 0, 18}) + LowerBack.RotateVector(Limbs.Ribs - FVector(0, 0, 134)) -
                           Chest.RotateVector(Limbs.Ribs);
    SwordSide.Socket = Origin + Chest.RotateVector(Limbs.SwordArm);
    GuardSide.Socket = Origin + Chest.RotateVector(Limbs.GuardArm);
    FVector Target = K.Hilt + FVector(0, 0, 1.7 * Idle * (1. - Bind));
#include "blow_blade.inc"
#include "blow_ground.inc"
    FQuat RightWrist = BladeRotation;
    // The rig as Meadow.cpp asks for it.
    const Rig Bones{&GuardSide.Of, Origin, Chest}, *HeroRig = &Bones;
    constexpr int Space = 0;
#include "blow_sword.inc"
    const FVector Hand = FittedHand;
    const double Support = TwoHands;
#include "blow_guide.inc"
    Seen Now;
    Now.Sword = SwordSide.Missed;
    if (TwoHands)
    {
        const auto Rear = GuardSide.Place(HeroRig, Guide, SupportWrist, Chest, Support, GuardOut, GuardSlide,
                                          Support, FollowArm, Support, Great, .9 * Relax);
        Now.Spacing = (Hand - Rear) | BladeRotation.GetUpVector();
        Now.LeadStrain = SwordSide.Strain;
        Now.Roll = Peak(GuardSide.RawRoll, SwordSide.RawRoll);
        Now.Tilt = Peak(GuardSide.Tilt, SwordSide.Tilt);
        Now.Hilt = Hand;
        Now.Tip = Hand + BladeRotation.GetUpVector() * Weapon.End;
        Now.Mark = Hand + BladeRotation.RotateVector(Edge);
        Now.Guide = GuardSide.Missed;
        Now.Strain = GuardSide.Strain;
        Now.Support = GuardSide.Held;
    }
    else if (!Short && Gesture.Move == Rowan::Stroke::Rise)
    {
        // The free hand follows the one-handed sweep, with no carry or scene overlay.
        const FVector Swept{}, HandsLate{};
        const FQuat TurnIn = FQuat::Identity;
        const double FreeSlant = 0.;
#include "blow_free.inc"
        GuardSide.Place(HeroRig, Free, LeftWrist, Chest, 0., GuardOut, GuardSlide, 0., 0., 0., false, 0.);
        Now.Support = GuardSide.Held;
    }
    Now.Shoulder = SwordSide.Moved;
    Now.Other = GuardSide.Moved;
    Now.Base = Base;
    return Now;
}

struct Worst
{
    double Limit, Value = 0;
    std::string Where{};
    void Take(double Now, const std::string &At)
    {
        if (::Meadow::ArmStudy::Worse(Now, Value))
        {
            Value = Now;
            Where = At;
        }
    }
    bool Judge(const char *What) const
    {
        const bool Good = std::isfinite(Value) && Value <= Limit;
        std::printf("%s %-62s %6.2f of %5.2f  %s\n", Good ? "ok    " : "FAILED", What, Value, Limit, Where.c_str());
        return Good;
    }
};

// Measured bind lengths and grasp offsets with a two-handed sword. Keep
// left and right separate: the imported joints are not exact mirrors.
void Fit(Side &Arm, double Upper, double Fore, Vec Wrist)
{
    auto &R = Arm.Of;
    const auto Way = Anatomy::Unit(R.Hand - R.Elbow);
    R.Elbow = R.Shoulder + Anatomy::Unit(R.Elbow - R.Shoulder) * Upper;
    R.Hand = R.Elbow + Way * (Fore + Anatomy::Length(Wrist));
    R.Wrist = Wrist;
}

bool Greatsword()
{
    using namespace Rowan;
    Physique Long = Rowans, Short = Aspens;
    Fit(Long.Right, 38.63994350, 27.46274443, {-6.22461787, -10.91582692, -2.72162133});
    Fit(Long.Left, 38.65541151, 27.44067159, {6.22484792, -10.91582692, -2.72162133});
    Fit(Short.Right, 39.49998881, 31.24716149, {-4.62583518, -8.8782059, -2.21358534});
    Fit(Short.Left, 39.46768297, 31.22553738, {4.62597321, -8.8782059, -2.21358534});
    const auto &Sword = Weapons[4];
    Worst Miss{.02}, Strain{1.}, Roll{Anatomy::Rolled}, Tilt{1.e-7}, Gap{0.}, ContactError{.02}, Join{.001};
    Worst Splice{.05}, QuickHilt{11.}, QuickPoint{35.};
    const auto CheckGrip = [&](const Seen &S, const std::string &Where)
    {
        Miss.Take(Peak(S.Sword, S.Guide), Where);
        Strain.Take(Peak(S.LeadStrain, S.Strain), Where);
        Roll.Take(S.Roll, Where);
        Tilt.Take(S.Tilt, Where);
        Gap.Take(Peak(17.99 - S.Spacing, S.Spacing - 21.01), Where);
    };
    const Guard Start[] = {Guard::Ready, Guard::Close, Guard::Close, Guard::Low};
    for (const auto *Body : {&Long, &Short})
        for (int M = 0; M < 4; ++M)
            for (bool Blocked : {false, true})
                for (double Idle : {-1., 0., 1.})
                {
                    const Phrase F{Stroke(M), Start[M], Blocked, true};
                    const auto At = std::string(Body->Name) + ", move " + std::to_string(M) + (Blocked ? " blocked" : " free");
                    // The swimming enemies don't have integral bind heights after import.
                    for (double H : {102.5, 102.999992, 103., 104., 104.9999, 105., 105.0001, 105.48, 105.999992, 106., 106.4999})
                    {
                        GreatswordAim Aim;
                        for (double T : {0., .136, .14075, .174, .214, .227, .237, .304, .366, .380, .3915, .40675,
                                         .41454, .415, .431, .450, .493, .520, .530, .620, .837, .91990, 1.016})
                        {
                            const auto S = Blow(*Body, Sword, F, H, T, Idle, &Aim);
                            const auto Where = At + " at " + std::to_string(H) + " cm, " + std::to_string(T) + " s";
                            CheckGrip(S, Where);
                            if (T == .38)
                                ContactError.Take((S.Mark - FVector(7, 95, H + 8)).Size(), Where);
                        }
                    }
                    // A new enemy becomes visible on the old strike's contact frame.
                    // Neither the rebound nor the next opening can change guard abruptly.
                    for (double H : {71., 105., 139.})
                    {
                        const double Next = H == 105. ? 139. : 105.;
                        GreatswordAim Aim;
                        Blow(*Body, Sword, F, H, .366, Idle, &Aim);
                        for (double T : {.38, .415, .530})
                        {
                            const auto Original = Blow(*Body, Sword, F, H, T, Idle);
                            const auto Changed = Blow(*Body, Sword, F, Next, T, Idle, &Aim);
                            Join.Take((Original.Tip - Changed.Tip).Size(), At + ", replacement");
                        }
                        const auto End = Blow(*Body, Sword, F, Next, 1.016, Idle, &Aim);
                        const Phrase Following{F.Finish() == Guard::Low ? Stroke::Drive : M == 1 ? Stroke::Cross : Stroke::Rise, F.Finish(), false, true};
                        const auto First = Blow(*Body, Sword, Following, Next, -.0001, Idle, &Aim);
                        Join.Take((End.Tip - First.Tip).Size(), At + ", next guard");
                    }
                }
    // Match the editor's four single attacks from Ready. Include each side
    // of contact and the return, where a hand can tip off an otherwise
    // correctly placed hilt. The low Beetle has a guard height of 71 cm.
    for (const auto *Body : {&Long, &Short})
        for (int M = 0; M < 4; ++M)
            for (double H : {71., 105., 107., 139.})
            {
                const Phrase F{Stroke(M), Guard::Ready, false, true};
                GreatswordAim Aim;
                for (int Frame = 11; Frame <= 46; ++Frame)
                {
                    const double T = Frame == 11 ? 0. : Contact + (Frame - 23) / 30.;
                    const auto S = Blow(*Body, Sword, F, H, T, std::sin(2.6 * (5. + Frame / 30.)), &Aim);
                    const auto At = std::string(Body->Name) + ", move " + std::to_string(M) + " from Ready at "
                                  + std::to_string(int(H)) + " cm, frame " + std::to_string(Frame);
                    CheckGrip(S, At);
                    if (Frame == 23)
                        ContactError.Take((S.Mark - FVector(7, 95, H + 8)).Size(), At);
                }
            }
    // Start with a fresh sequence, then carry the guard through two
    // four-strike phrases. The next foe can appear on the fourth hit.
    for (const auto *Body : {&Long, &Short})
        for (double FirstHeight : {101., 103.})
        {
            Sequence Queue;
            GreatswordAim Aim;
            const Stroke Expected[] = {Stroke::Cleave, Stroke::Rise, Stroke::Cross, Stroke::Drive,
                                       Stroke::Cross, Stroke::Cleave, Stroke::Drive, Stroke::Rise};
            Seen Last;
            for (int I = 0; I < 8; ++I)
            {
                const double H = I < 4 ? FirstHeight : 103.;
                const auto F = Queue.Next(false, true, false, H, 1.);
                if (F.Move != Expected[I])
                    return false;
                const auto At = std::string(Body->Name) + ", sequence strike " + std::to_string(I + 1);
                const auto First = Blow(*Body, Sword, F, H, 0., 0., &Aim);
                if (I)
                    Join.Take((Last.Tip - First.Tip).Size(), At + " start");
                // At the top of the idle breath, Low to Rise used to
                // bend the wrist off the shaft between the editor frames.
                for (int Tick = 0; Tick <= 33; ++Tick)
                {
                    const double Time = Tick / 240.;
                    CheckGrip(Blow(*Body, Sword, F, H, Time, 1.), At + " opening at " + std::to_string(Time));
                }
                for (double T : {.046, .136, .203})
                {
                    const auto Before = Blow(*Body, Sword, F, H, T - 1.e-8, 0., &Aim);
                    const auto After = Blow(*Body, Sword, F, H, T + 1.e-8, 0., &Aim);
                    Join.Take((After.Tip - Before.Tip).Size(), At + " at " + std::to_string(T));
                }
                for (int Frame = 22; Frame <= 24; ++Frame)
                {
                    const double Visible = I == 3 && Frame >= 23 ? 103. : H;
                    const auto S = Blow(*Body, Sword, F, Visible, Contact + (Frame - 23) / 30., 0., &Aim);
                    const auto Where = At + ", frame " + std::to_string(Frame);
                    CheckGrip(S, Where);
                    if (Frame == 23)
                        ContactError.Take((S.Mark - FVector(7, 95, H + 8)).Size(), Where);
                }
                Last = Blow(*Body, Sword, F, I == 3 ? 103. : H, 1.016, 0., &Aim);
            }
        }
    // Replacement at contact or during recovery must not retarget Drive.
    for (const auto *Body : {&Long, &Short})
        for (double Arrival : {.38, .58})
        {
            const Phrase Drive{Stroke::Drive, Guard::Low, false, true};
            GreatswordAim Aim;
            for (double T : {.366, .38, .58, .64})
            {
                const auto Kept = Blow(*Body, Sword, Drive, 101., T);
                const auto Changed = Blow(*Body, Sword, Drive, T < Arrival ? 101. : 103., T, 0., &Aim);
                const auto At = std::string(Body->Name) + " Drive replacement at " + std::to_string(Arrival)
                              + ", recovery at " + std::to_string(T);
                Join.Take((Kept.Tip - Changed.Tip).Size(), At + " tip");
                Join.Take((Kept.Hilt - Changed.Hilt).Size(), At + " hilt");
            }
        }
    // At the queue tolerance, compare the last withdrawal to the next
    // attack with idle held fixed. Exercise both directions across each cut.
    for (const auto *Body : {&Long, &Short})
        for (double H : {71., 102.4999, 102.5, 105., 106.5, 139.})
            for (double Next : {71., 102.5, 105., 106.5, 139.})
                for (auto Move : {Stroke::Cross, Stroke::Rise})
                {
                    const Phrase Out{Stroke::Drive, Guard::Low, false, true};
                    const Phrase In{Move, Guard::Close, false, true};
                    const auto Where = std::string(Body->Name) + " Drive to " + (Move == Stroke::Cross ? "Cross" : "Rise")
                                     + " at " + std::to_string(H) + " to " + std::to_string(Next);
                    for (double Arrive : {.38, .5301, .85, .91990})
                    {
                        GreatswordAim Aim;
                        Blow(*Body, Sword, Out, H, .366, 0., &Aim);
                        Blow(*Body, Sword, Out, Next, Arrive, 0., &Aim);
                        const auto Last = Blow(*Body, Sword, Out, Next, .91990, 0., &Aim);
                        const auto First = Blow(*Body, Sword, In, Next, -.00010, 0., &Aim);
                        const auto At = Where + " first visible " + std::to_string(Arrive);
                        Splice.Take((Last.Tip - First.Tip).Size(), At + " tip");
                        Splice.Take((Last.Hilt - First.Hilt).Size(), At + " hilt");
                    }

                    // An opponent can first appear while waiting, well
                    // after the last attack had time to lower the sword.
                    for (double Arrive : {.5301, .85, 1.016})
                    {
                        GreatswordAim Late;
                        Blow(*Body, Sword, Out, H, .366, 0., &Late);
                        Blow(*Body, Sword, Out, Next, Arrive, 0., &Late);
                        const auto End = Blow(*Body, Sword, Out, Next, 1.016, 0., &Late);
                        const auto StartNow = Blow(*Body, Sword, In, Next, 0., 0., &Late);
                        Join.Take((End.Tip - StartNow.Tip).Size(), Where + " late guard");
                        const auto Before = Blow(*Body, Sword, In, Next, .046 - 1.e-8, 0., &Late);
                        const auto After = Blow(*Body, Sword, In, Next, .046 + 1.e-8, 0., &Late);
                        Join.Take((After.Tip - Before.Tip).Size(), Where + " first tangent");
                    }
                }
    // Two delayed 30 Hz handoffs with the same contact frame and a one-frame
    // difference in when the second attack becomes visible. Exercise both
    // sides of the tolerance in CombatPose as well as the nominal guard.
    for (const auto *Body : {&Long, &Short})
        for (double Previous : {71., 102.4999, 105., 106.5, 139.})
            for (double Travel : {2.718201, 2.701534, 2.020033333, 2.032466667})
            {
                const bool Rising = Travel > 2.5;
                const double Pace = 1.067 / (Rising ? .6 : .7);
                const double When = Travel + .28, Next = When + .92 / Pace;
                const int Change = int(std::ceil(30. * (Next - .3801 / Pace)));
                GreatswordAim Aim;
                const Phrase A{Stroke::Drive, Guard::Low, false, true};
                const Phrase B{Rising ? Stroke::Rise : Stroke::Cross, Guard::Close, false, true};
                Blow(*Body, Sword, A, Previous, .366, 0., &Aim);
                Blow(*Body, Sword, A, 105., .38, 0., &Aim);
                Seen Outgoing;
                for (int Frame = Change - 3; Frame <= Change + 3; ++Frame)
                {
                    const auto Idle = std::sin(Frame * 2.6 / 30.);
                    if (Frame < Change)
                    {
                        Outgoing = Blow(*Body, Sword, A, 105., .38 + (Frame - std::ceil(When * 30.)) * Pace / 30., Idle, &Aim);
                        continue;
                    }
                    const double T = .38 + (Frame / 30. - Next) * Pace;
                    const auto SeenNow = Blow(*Body, Sword, B, 105., T, Idle, &Aim);
                    const auto Fresh = Blow(*Body, Sword, B, 105., T, Idle);
                    const auto Where = std::string(Body->Name) + " queued at " + std::to_string(T);
                    if (Frame == Change)
                    {
                        QuickHilt.Take((SeenNow.Hilt - Outgoing.Hilt).Size(), Where);
                        QuickPoint.Take((SeenNow.Tip - Outgoing.Tip).Size(), Where);
                    }
                    Join.Take((SeenNow.Tip - Fresh.Tip).Size(), Where);
                    CheckGrip(SeenNow, Where);
                }
            }
    bool Good = Miss.Judge("greatsword, both hands on the grip (cm)");
    // Compare the delayed 30 Hz handoffs at 101 cm with a6c79f6d.
    // Allow .001 cm for rounding the reference and the float phase.
    const auto High = [&](const Physique &Body, bool Quick, double Published)
    {
        const int RiseNumber = Quick ? 4 : 2;
        const double Pace = std::max(1., 1.067 / (Quick ? .7 : 1.2));
        Sequence Queue;
        GreatswordAim Aim;
        Phrase Out;
        for (int I = 1; I <= RiseNumber; ++I)
        {
            Out = Queue.Next(false, true, false, 101., Pace);
            Blow(Body, Sword, Out, 101., Contact, 0., &Aim);
        }
        const auto In = Queue.Next(false, true, false, 101., Pace);
        const double When = 2.718201 + .28 + (RiseNumber - 1) * .92 / Pace, Next = When + .92 / Pace;
        const int F = int(std::ceil(30. * (Next - .3801 / Pace)));
        const float Last = float(.38 + (F - 1 - std::ceil(30. * When)) * Pace / 30.);
        const float First = float(.38 + (F / 30. - Next) * Pace);
        const auto A = Blow(Body, Sword, Out, 101., Last, std::sin((F - 1) * 2.6 / 30.), &Aim);
        const auto B = Blow(Body, Sword, In, 101., First, std::sin(F * 2.6 / 30.), &Aim);
        const double Travel = (B.Hilt - A.Hilt).Size();
        const bool Pass = Out.Move == Stroke::Rise && In.From == Guard::High &&
                          In.Move == (Quick ? Stroke::Cleave : Stroke::Cross) && Travel <= Published + .001;
        std::printf("%s %s High to %s frame %d hilt %.4f cm (limit %.4f)\n", Pass ? "ok" : "FAILED",
                    Body.Name, Quick ? "Cleave" : "Cross", F, Travel, Published + .001);
        return Pass;
    };
    Good &= High(Long, false, 8.4964);
    Good &= High(Short, false, 7.6235);
    Good &= High(Long, true, 14.3878);
    Good &= High(Short, true, 13.2065);
    Good &= Strain.Judge("greatsword, maximum wrist strain");
    Good &= Roll.Judge("greatsword, raw forearm roll (radians)");
    Good &= Tilt.Judge("greatsword, hand off shaft axis (radians)");
    Good &= Gap.Judge("greatsword, separation outside winding (cm)");
    Good &= ContactError.Judge("greatsword, blade off impact mark (cm)");
    Good &= Splice.Judge("greatsword, queued guard displacement at equal idle (cm)");
    Good &= QuickHilt.Judge("greatsword, hilt travel across the queued frame (cm)");
    Good &= QuickPoint.Judge("greatsword, tip travel across the queued frame (cm)");
    Good &= Join.Judge("greatsword, tip displacement when enemies change (cm)");
    return Good;
}

} // namespace

int main(int Count, char **Given)
{
    for (double Bad : {std::numeric_limits<double>::quiet_NaN(), -std::numeric_limits<double>::infinity()})
        if (std::isfinite(Peak(0., Bad)) || std::isfinite(Peak(Bad, 0.)))
        {
            std::puts("FAILED invalid measurement hidden by the other hand");
            return 1;
        }
    const bool Table = Count > 1 && !std::strcmp(Given[1], "--table");
    const char *Moves[] = {"overhead", "rising", "crosscut", "drive"};
    Worst Hit{1.}, Guide{1.5}, Bent{1.5}, Rush{11.5}, Loose{18.}, High{20.}, Shrug{27.}, Pull{30.};
    Worst WristUse{1.75}, HandTurn{55.}, FreeTurn{60.};
    int Blows = 0;
    for (const Hand &Wrist : Hands)
        for (const Physique *Body : {&Rowans, &Aspens})
            for (const Steel &Weapon : Weapons)
                for (int Move = 0; Move < 4; ++Move)
                    for (const double Height : {60., 75., 98., 120., 139.})
                    {
                        Palm = &Wrist;
                        ++Blows;
                        const Rowan::Phrase Action{Rowan::Stroke(Move), Rowan::Guard::Ready, false, true};
                        const std::string At = std::string(Body->Name) + ", " + Weapon.Name + ", " + Moves[Move] + " at " +
                                               std::to_string(int(Height)) + " cm, " + Wrist.Name;
                        double Near = 0, Any = 0, Second = 0, Quick = 0;
                        FVector Last;
                        FQuat Previous, TwoFramesBack;
                        for (int Frame = 0; Frame <= 66; ++Frame)
                        {
                            const double Time = Frame / 60.;
                            const Seen Now = Blow(*Body, Weapon, Action, Height, Time);
                            const std::string When = At + ", " + std::to_string(Time).substr(0, 5) + " s";
                            if (std::abs(Time - Rowan::Contact) < .025)
                            {
                                Hit.Take(Now.Sword, When);
                                Near = Peak(Near, Now.Sword);
                            }
                            (&Wrist != Hands ? Bent : Guide).Take(Now.Guide, When);
                            (Wrist.Rowan.X ? High : Loose).Take(Now.Sword, When);
                            WristUse.Take(Now.Strain, When);
                            if (!Weapon.Kit.TwoHands() && !Weapon.Kit.Short && Action.Move == Rowan::Stroke::Rise && Frame >= 2)
                                FreeTurn.Take((Now.Support * TwoFramesBack.Inverse()).Angle() * 180. / Anatomy::Pi, When);
                            if (Frame && Weapon.Kit.TwoHands())
                                HandTurn.Take((Now.Support * Previous.Inverse()).Angle() * 180. / Anatomy::Pi, When);
                            TwoFramesBack = Previous;
                            Previous = Now.Support;
                            Shrug.Take(Now.Shoulder, When);
                            Pull.Take(Now.Other, When);
                            Any = Peak(Any, Now.Sword);
                            Second = Peak(Second, Now.Guide);
                            if (Frame)
                            {
                                Rush.Take((Now.Base - Last).Size(), When);
                                Quick = Peak(Quick, (Now.Base - Last).Size());
                            }
                            Last = Now.Base;
                        }
                        if (Table)
                            std::printf("%-58s hit %5.2f  any time %5.2f  second hand %5.2f  body %5.2f a frame\n", At.c_str(), Near, Any, Second, Quick);
                    }
    bool Good = Hit.Judge("sword hand off its place at the hit, centimeters");
    Good &= Guide.Judge("second hand off the shaft, any time");
    Good &= Bent.Judge("second hand off the shaft with a separate wrist");
    Good &= WristUse.Judge("range used by the wrist on the shaft");
    Good &= HandTurn.Judge("turn of the support hand in one frame at 60 Hz, degrees");
    Good &= FreeTurn.Judge("turn of the free hand in a rising cut at 30 Hz, degrees");
    Good &= Rush.Judge("body in one frame of 60 a second");
    Good &= Loose.Judge("sword hand short of the drawn wind-up and follow-through");
    Good &= High.Judge("the same with a sculpted hand, whose wrist lies further back");
    Good &= Shrug.Judge("travel of the shoulder of the sword arm, on Rowan's size");
    Good &= Pull.Judge("the same of the arm that comes to a shaft");
    Good &= Greatsword();
    if (Good)
        std::printf("Both hands get where they strike in %d blows\n", Blows);
    return Good ? 0 : 1;
}

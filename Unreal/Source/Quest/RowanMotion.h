#pragma once
#include "CoreMinimal.h"

namespace Rowan
{
// Pose controls in centimeters from the foot of the rig. Y is forward.
// Key the hands and weight shift. The rig solves elbows, knees and wrists.
constexpr float Contact = .38f;
struct StrikePoint
{
    FVector Last = FVector::ZeroVector;
    FVector Point = FVector::ZeroVector;
    double LastTime = -1;
    FVector Direction = FVector::ZeroVector;

    // Estimate the instant at which the edge crosses the guard, even if
    // a dropped frame spans contact. Hold that point for the entire flash.
    void Trace(double Time, const FVector &Tip)
    {
        if (LastTime < 0 || Time < LastTime)
            Direction = FVector::ZeroVector;
        else if (LastTime < Contact && Time > LastTime)
            Direction = (Tip - Last).GetSafeNormal();
        if (LastTime < 0 || Time < LastTime || Time <= Contact)
            Point = Tip;
        else if (LastTime < Contact && Time > LastTime)
            Point = FMath::Lerp(Last, Tip, (Contact - LastTime) / (Time - LastTime));
        LastTime = Time;
        Last = Tip;
    }
};
struct Key
{
    double Time;
    FVector Hilt;
    double Blade, Yaw, Lean, Twist, Shift, Sink;
    FVector Free;
};

// A single resolved attack has one contact marker, irrespective of the number
// of damage entries. The free hand and both feet move with this same clock.
enum class Stroke : uint8 { Cleave, Rise, Cross, Drive };
enum class Guard : uint8 { Ready, Low, High, Outside, Close };
struct Phrase
{
    Stroke Move = Stroke::Cleave;
    Guard From = Guard::Ready;
    bool Blocked = false;
    bool Played = false;
    Guard Finish() const;
};
// The next enemy can appear on the contact frame. Finish the old strike at
// its original height, and enter the next one from the guard it left behind.
struct GreatswordAim
{
    Phrase Last;
    double Height = 0.;
    double Opening = 0.;
    double Prepared = 0.;
    double PrepareAt = -1.;
    struct Offset
    {
        FVector Hilt = FVector::ZeroVector;
        double Blade = 0., Yaw = 0.;
    };
    Offset Residual, Entry;

    static bool Fits(double Z) { return Z >= 102.5 && Z < 106.5; }
    bool Middle() const { return Fits(Height); }

    void Follow(const Phrase &Action, double GuardZ, double Time)
    {
        if (!Action.Played)
        {
            *this = {};
            return;
        }
        // Sequence never repeats the same move back to back.
        if (!Last.Played || Last.Move != Action.Move || Last.From != Action.From || Last.Blocked != Action.Blocked)
        {
            Opening = Last.Played && Last.Finish() == Action.From ? Prepared : double(Fits(GuardZ));
            Entry = Action.From == Guard::Close && Fits(GuardZ) ? Residual : Offset{};
            Residual = {};
            Height = GuardZ;
            Last = Action;
            Prepared = double(Middle());
            PrepareAt = -1.;
        }
        // A killing blow may already show the new opponent as its point
        // withdraws. Prepare the close guard before the next quick attack.
        if (!Middle() && PrepareAt < 0. && Fits(GuardZ))
            PrepareAt = FMath::Max(.53, Time);
        if (PrepareAt >= 0.)
            Prepared = FMath::SmoothStep(PrepareAt, PrepareAt + .307, Time);
    }
};

struct Sequence
{
    // Local to this view. No combat state or random draws are shared.
    Phrase Last;
    uint32 Count = 0;
    uint8 Used = 0;
    Phrase Next(bool Blocked, bool TwoHands, bool Short, double GuardZ, double Tempo);
};
struct Weapon
{
    bool Great, Heavy, Spear, Short, Axe;
    bool Blunt() const { return Heavy && !Great && !Axe; }
    bool TwoHands() const { return Great || Spear; }
};
Key Strike(double Time, const Weapon &Kit, const Phrase &Action, bool MidCut = false);
Key MidCross(double Phase);
// Lower the weapon between encounters. Reverse the blend from its actual
// value if a new foe appears before the recover pose has settled.
struct Watch
{
    double Rest = 0, From = 0, At = -1;
    bool Relaxing = false;
    double Settle(Key &Pose, double Clock, bool Safe, double Swing, double Recoil, bool Long, bool Spear);
};
struct Weight
{
    double Yaw, Lean, Bank, Shift, Sink, Cross, Step, Raise, Roll, Heel, Coil, Drive;
    double Shoulder = 0, Reach = 0, RollArm = 0, Elbow = 0;
    double Hinge = 0, Ribs = 0, Head = 0, Sweep = 0;
};
Weight Footwork(double Time, const Weapon &Kit, const Phrase &Action);
double Road(double Progress);
// A path consists of a departure, an edit under cover, and an approach.
// Its clock drives both the stride in the skeleton and displacement in
// the world. The ground and lens do not have to follow the character.
struct Crossing
{
    float Start = 0, Stop = 1, Cut = .5, Out = 0, In = 0, Strides = 0;
    bool Room = false, Backtrack = false;
    float PivotSpan = .19f;
    float Far = 0; // The whole way in centimeters.
    // Keep the time, and cover the way in strides of a natural length for it.
    void Fit(double Seconds, double Leg);
    // The way from the lane by this stride, and where the hips will face.
    FVector Where(double Strode, bool Arriving, double &Yaw) const;
    bool Pivot() const { return FMath::Abs(Out) == 180.f; }
    float Progress(float T) const { return FMath::Clamp((T - Start) / (Stop - Start), 0.f, 1.f); }
    float Weight(float T) const;
    float Turn(float T) const;
    float FootYaw(float T, bool Lead, double &Lift) const;
    double Angle(float T) const;
    FVector Offset(float T) const;
};
}

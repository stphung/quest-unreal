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
Key Strike(double Time, bool Great, bool Heavy, bool Spear, bool Short, bool Axe, bool Reply);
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
};
Weight Footwork(double Time, bool Great, bool Heavy, bool Spear, bool Short, bool Reply);
double Road(double Progress);
// A path consists of a departure, an edit under cover, and an approach.
// Its clock drives both the stride in the skeleton and displacement in
// the world. The ground and lens do not have to follow the character.
struct Crossing
{
    float Start = 0, Stop = 1, Cut = .5, Out = 0, In = 0, Strides = 0;
    bool Room = false, Backtrack = false;
    float PivotSpan = .19f;
    bool Pivot() const { return FMath::Abs(Out) == 180.f; }
    float Progress(float T) const { return FMath::Clamp((T - Start) / (Stop - Start), 0.f, 1.f); }
    float Weight(float T) const;
    float Turn(float T) const;
    float FootYaw(float T, bool Lead, double &Lift) const;
    double Angle(float T) const;
    FVector Offset(float T) const;
};
}

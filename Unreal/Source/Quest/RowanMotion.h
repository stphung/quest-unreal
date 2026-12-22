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
Key Strike(double Time, bool Great, bool Heavy, bool Spear, bool Short, bool Axe);
struct Weight
{
    double Yaw, Lean, Bank, Shift, Sink, Cross, Step, Raise, Roll, Heel, Coil, Drive;
};
Weight Footwork(double Time, bool Great, bool Heavy, bool Spear, bool Short);
double Road(double Progress);
}

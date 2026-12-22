#pragma once
#include "CoreMinimal.h"

namespace Rowan
{
// Pose controls in centimeters from the foot of the rig. Y is forward.
// Key the hands and weight shift. The rig solves elbows, knees and wrists.
constexpr float Contact = .38f;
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

#include "RowanMotion.h"

namespace Rowan
{
namespace
{
// Nonuniform Hermite keys. Keep extrema and settle poses stationary, but
// carry velocity between keys on the downswing, including through contact.
double Tangent(double A, double B)
{
    return A * B <= 0 ? 0 : 2 * A * B / (A + B);
}

template <int N> Key Sample(const Key (&Keys)[N], double T)
{
    if (T <= Keys[0].Time || T >= Keys[N - 1].Time)
        return Keys[0];
    int I = 0;
    while (T > Keys[I + 1].Time)
        ++I;
    const Key &A = Keys[I], &B = Keys[I + 1];
    const Key &Prev = Keys[FMath::Max(I - 1, 0)], &Next = Keys[FMath::Min(I + 2, N - 1)];
    const double Span = B.Time - A.Time, F = (T - A.Time) / Span;
    auto Value = [&](double P, double X, double Y, double Q) {
        const double Speed = (Y - X) / Span;
        const double Start = I ? Tangent((X - P) / (A.Time - Prev.Time), Speed) : 0;
        const double End = I + 2 < N ? Tangent(Speed, (Q - Y) / (Next.Time - B.Time)) : 0;
        return FMath::CubicInterp(X, Start * Span, Y, End * Span, F);
    };
    Key Out{};
    for (int Axis = 0; Axis < 3; ++Axis)
    {
        Out.Hilt[Axis] = Value(Prev.Hilt[Axis], A.Hilt[Axis], B.Hilt[Axis], Next.Hilt[Axis]);
        Out.Free[Axis] = Value(Prev.Free[Axis], A.Free[Axis], B.Free[Axis], Next.Free[Axis]);
    }
    for (auto Field : {&Key::Blade, &Key::Yaw, &Key::Lean, &Key::Twist, &Key::Shift, &Key::Sink})
        Out.*Field = Value(Prev.*Field, A.*Field, B.*Field, Next.*Field);
    return Out;
}
}

Key Strike(double Time, bool Great, bool Heavy, bool Spear, bool Short, bool Axe, bool Reply)
{
    // A second line of attack for a continuing exchange. All poses keep
    // the same bind point and timing. The body's windup, weight transfer
    // and follow-through describe a different attack around that contact.
    if (Reply)
    {
        if (Short)
        {
            // The low draw is followed by a compact descending cut. Guard
            // the jaw, bring the elbow over, and roll under the returning arm.
            static const Key Drop[] = {
                {0, {-31,54,135},65,1,1,17,0,0,{25,60,154}},
                {.113,{-53,37,167},42,18,-2,26,-6,-4,{28,62,160}},
                {.207,{-53,25,198},-15,30,-5,31,-10,2,{24,70,166}},
                {.258,{-43,43,211},-41,18,-3,26,-7,4,{22,72,162}},
                {.314,{-39,79,185},24,9,3,8,1,-2,{27,53,148}},
                {Contact,{-18,96,117},102,-4,12,-19,12,-8,{34,1,133}},
                {.459,{-26,69,101},134,-15,14,-26,11,-10,{40,-11,128}},
                {.555,{-40,47,99},132,-19,7,-13,6,-8,{37,7,123}},
                {.696,{-44,50,125},88,-7,-1,8,-2,-2,{28,42,155}},
                {.846,{-31,54,135},65,1,1,17,0,0,{25,60,154}},
            };
            return Sample(Drop, Time);
        }
        if (Spear)
        {
            // Chamber high under the rear elbow. Press the point down
            // through the guard and recover along the far shoulder.
            static const Key Press[] = {
                {0, {-33,43,133},61,-12,2,17,0,0,{}},
                {.112,{-46,14,161},59,-8,-1,3,-5,-4,{}},
                {.209,{-42,-3,190},69,2,-5,-21,-11,0,{}},
                {.281,{-34,12,184},84,-4,-2,-8,-6,3,{}},
                {Contact,{-25,52,137},95,-5,7,39,10,-7,{}},
                {.461,{-16,51,127},106,-12,9,43,11,-9,{}},
                {.586,{-27,28,117},105,-19,6,29,6,-8,{}},
                {.736,{-41,19,136},77,-17,2,8,-3,-3,{}},
                {.89,{-33,43,133},61,-12,2,17,0,0,{}},
            };
            return Sample(Press, Time);
        }
        // A low sweep driven by the hips. Load the rear heel, come up
        // through the guard, then unwind across the chest. Keep the heavy
        // head away from the ground and the guide hand on the pommel.
        static const Key Sweep[] = {
            {0,{-31,54,135},55,1,1,17,0,0,{25,60,154}},
            {.103,{-47,30,123},86,23,-1,29,-7,-5,{21,67,164}},
            {.203,{-54,6,110},111,43,-6,35,-12,-11,{17,74,176}},
            {.266,{-53,21,109},118,39,-2,24,-7,-12,{20,65,165}},
            {.319,{-49,69,118},116,17,2,8,4,-9,{29,39,145}},
            {Contact,{-17,91,148},103,-5,8,-14,10,-7,{34,4,124}},
            {.466,{1,80,175},68,-21,6,-25,12,-2,{35,-11,120}},
            {.559,{7,64,198},32,-28,3,-31,8,3,{40,-13,129}},
            {.677,{-19,55,178},21,-17,-2,-8,-1,-3,{36,10,146}},
            {.827,{-36,51,141},45,5,0,14,-3,-4,{27,55,161}},
            {1.036,{-31,54,135},55,1,1,17,0,0,{25,60,154}},
        };
        const double Phase = Contact + (Time - Contact) * (Heavy ? 1. : 1.2);
        Key K = Sample(Sweep, Phase);
        // Leave the visor clear as the rear quillon passes the brow.
        const double Clear = FMath::SmoothStep(.458, .593, Phase) *
                             (1. - FMath::SmoothStep(.706, .894, Phase));
        K.Hilt.Y += (Great ? 27. : Heavy ? 5. : 21.) * Clear;
        const double Bind = FMath::SmoothStep(.24, double(Contact), Time) *
                            (1. - FMath::SmoothStep(double(Contact), .49, Time));
        if (Great)
        {
            // Leave room for the lower fist on the long pommel. Both
            // hands pass in front of the belt as the knees compress.
            const double Room = FMath::SmoothStep(.0, .169, Time) *
                                (1. - FMath::SmoothStep(.237, .344, Time));
            K.Hilt.X = K.Hilt.X * .57 + 1;
            K.Hilt.Y += 53 * Room;
            K.Hilt.Z += 10 * Room;
            K.Blade -= 6 * (1 - FMath::SmoothStep(.0, .2, Time)) + 6 * FMath::SmoothStep(.75, 1., Time);
        }
        else if (Heavy)
        {
            K.Hilt += (Axe ? FVector(-2,-3,-1) : FVector(-8,0,-3)) * Bind;
            K.Blade += (Axe ? -6. : 4.) * Bind;
            K.Yaw -= Bind;
            if (!Axe)
            {
                // Open the elbow as the mace drops. Keep the flanges
                // forward of the planted boot and release into the same hit.
                const double Draw = FMath::SmoothStep(.024, .185, Time) *
                                    (1. - FMath::SmoothStep(.222, .365, Time));
                K.Hilt += FVector(2, 42, 12) * Draw;
                K.Yaw -= 16 * Draw;
                K.Blade -= 5.5 * Draw;
            }
        }
        return K;
    }
    // Load onto the rear foot, lift the hilt clear of the brow, turn the
    // ribcage into the cut, then let the tip pass the hands before settling.
    static const Key Cut[] = {
        {0, {-31, 54, 135}, 55, 1, 1, 17, 0, 0, {25, 60, 154}},
        {.095, {-34, 56, 156}, 36, 13, -3, 23, -5, -4, {22, 66, 159}},
        {.19, {-26, 69, 218}, -28, 18, -6, 20, -9, -2, {21, 69, 167}},
        {.243, {-22, 74, 226}, -43, 15, -4, 15, -6, -1, {26, 56, 165}},
        {.304, {-20, 83, 207}, 9, 8, 1, 4, 1, -2, {33, 38, 148}},
        {Contact, {-17, 91, 148}, 103, -5, 8, -14, 10, -7, {34, 4, 124}},
        {.458, {-25, 74, 123}, 127, -14, 10, -21, 13, -10, {36, -8, 121}},
        {.56, {-39, 63, 121}, 128, -21, 8, -18, 10, -8, {32, 2, 120}},
        {.742, {-45, 45, 124}, 95, -8, 3, 1, 4, -4, {24, 40, 136}},
        {.91, {-33, 55, 137}, 52, 3, 0, 18, -1, -1, {25, 61, 155}},
        {1.035, {-31, 54, 135}, 55, 1, 1, 17, 0, 0, {25, 60, 154}},
    };
    // A left lead and a low rear hand pull the lance back. The guide
    // slides down the shaft on extension and opens again in recovery.
    static const Key Thrust[] = {
        {0, {-33, 43, 133}, 61, -12, 2, 17, 0, 0, {}},
        {.13, {-39, 9, 132}, 78, -8, -2, -12, -7, -3, {}},
        {.218, {-37,-11,134}, 90, -6, -3, -19,-10, -6, {}},
        {.272, {-33, 2,132}, 94, -5, -1, -3,-6,-5, {}},
        {Contact, {-25,52,137},95,-5, 7,39,10,-7, {}},
        {.446, {-23,57,137},97,-6,8,41,12,-8, {}},
        {.57, {-32,34,129},93,-9,5,24,4,-6, {}},
        {.69, {-39,18,126},78,-12,3,8,0,-4, {}},
        {.89, {-33,43,133},61,-12,2,17,0,0, {}},
    };
    if (Spear)
        return Sample(Thrust, Time);
    // Cut from the outside of the hip. The free hand protects the chin
    // during the gathering step, then counterbalances the rising edge.
    static const Key Draw[] = {
        {0, {-31,54,135},65,1,1,17,0,0,{25,60,154}},
        {.12,{-46,31,114},91,21,-3,28,-6,-6,{22,65,164}},
        {.21,{-49,14,110},119,29,-4,32,-10,-9,{20,70,176}},
        {.28,{-47,37,112},111,22,2,14,-2,-11,{31,52,167}},
        {Contact,{-18,96,117},102,-4,12,-19,12,-8,{34,1,133}},
        {.423,{-12,99,120},101,-6,12,-22,13,-8,{36,-4,128}},
        {.51,{11,82,173},51,-23,9,-29,13,-2,{32,-14,123}},
        {.589,{14,70,178},41,-24,5,-22,9,-1,{31,-1,124}},
        {.72,{-14,51,146},52,-7,2,2,2,-3,{25,50,147}},
        {.846,{-31,54,135},65,1,1,17,0,0,{25,60,154}},
    };
    if (Short)
        return Sample(Draw, Time);

    // The axe drops in a close chopping arc. Let the edge stick briefly,
    // keeping the shoulders moving over the planted foot, then pull free.
    static const Key Hew[] = {
        {0, {-31,54,135},55,1,1,17,0,0,{25,60,154}},
        {.122,{-52,35,162},23,18,-6,29,-8,-7,{21,72,155}},
        {.23,{-48,54,211},-54,22,-8,23,-8,1,{21,71,163}},
        {.311,{-32,83,190},14,12,3,1,2,-1,{30,41,142}},
        {Contact,{-19,88,147},97,-6,9,-16,11,-7,{35,0,128}},
        {.467,{-18,85,146},98,-7,12,-22,14,-10,{35,-10,121}},
        {.583,{-37,59,120},119,-2,6,-10,7,-12,{30,14,119}},
        {.773,{-50,28,134},81,17,0,10,-3,-3,{22,51,142}},
        {1.02,{-31,54,135},55,1,1,17,0,0,{25,60,154}},
    };
    if (Axe)
        return Sample(Hew, Time);
    // A flanged mace rolls behind the shoulder. Its mass passes the wrist
    // after impact and the counterbalancing arm follows it down.
    static const Key Crush[] = {
        {0, {-31,54,135},55,1,1,17,0,0,{25,60,154}},
        {.127,{-49,12,172},12,33,-4,32,-8,-5,{20,69,169}},
        {.218,{-52,23,205},-78,23,-7,34,-11,-1,{25,72,168}},
        {.292,{-38,64,219},-32,15,-3,21,-3,1,{24,53,158}},
        {.341,{-32,89,187},42,4,4,3,5,0,{32,25,154}},
        {Contact,{-25,91,145},107,-7,8,-12,11,-7,{32,2,136}},
        {.476,{-17,68,115},146,-18,12,-25,12,-11,{32,-14,124}},
        {.626,{-30,54,113},137,-14,8,-19,9,-10,{34,2,112}},
        {.795,{-46,36,119},88,9,2,6,-4,-3,{24,51,144}},
        {1.066,{-31,54,135},55,1,1,17,0,0,{25,60,154}},
    };
    if (Heavy && !Great)
        return Sample(Crush, Time);

    Key K = Sample(Cut, Contact + (Time - Contact) * (Great ? 1. : 1.2));
    if (Great)
    {
        const double Gather = FMath::SmoothStep(.0, .16, Time) * (1 - FMath::SmoothStep(.22, double(Contact), Time));
        K.Hilt.X = K.Hilt.X * .57 + 1 - 15 * Gather;
        K.Hilt.Y -= 5 * Gather;
        K.Yaw += 19 * Gather;
        K.Twist += 11 * Gather;
        K.Blade -= 20 * Gather + 6 * (1 - FMath::SmoothStep(.0, .2, Time)) + 6 * FMath::SmoothStep(.75, 1., Time);
    }
    return K;
}

double Watch::Settle(Key &Pose, double Clock, bool Safe, double Swing, double Recoil, bool Long, bool Spear)
{
    if (Safe != Relaxing || Clock < At)
    {
        From = Rest;
        At = Clock;
        Relaxing = Safe;
    }
    const double Rise = FMath::SmoothStep(0., Safe ? .74 : .49, Clock - At);
    Rest = FMath::Lerp(From, Safe ? 1. : 0., Rise);
    // No modification to a live strike, including its impact frame.
    const double Ready = FMath::SmoothStep(.58, .91, Swing) * FMath::SmoothStep(.53, .78, Recoil);
    const double Relax = Rest * Ready;
    if (Relax > 0)
    {
        const double Breath = sin(Clock * 1.77);
        const FVector Hang = Spear  ? FVector(-32, 29, 113)
                             : Long ? FVector(-30, 48, 124)
                                    : FVector(-42, 33, 107);
        Pose.Hilt = FMath::Lerp(Pose.Hilt, Hang + FVector(0, 2 * Breath, 1.5 * Breath), Relax);
        Pose.Free = FMath::Lerp(Pose.Free, FVector(39, 15 + 3 * Breath, 100), Relax);
        Pose.Blade = FMath::Lerp(Pose.Blade, (Spear ? 95. : Long ? 99. : 112.) + 2 * Breath, Relax);
        Pose.Yaw = FMath::Lerp(Pose.Yaw, Spear ? -12. : -4., Relax);
        Pose.Lean = FMath::Lerp(Pose.Lean, 1.6 * Breath, Relax);
        Pose.Twist = FMath::Lerp(Pose.Twist, 9. - 2.5 * Breath, Relax);
        Pose.Shift -= Relax * 3.;
    }
    return Relax;
}

Weight Footwork(double T, bool Great, bool Heavy, bool Spear, bool Short, bool Reply)
{
    // Compression precedes the backswing. Lead foot plants BEFORE contact.
    // The pelvis unwinds ahead of the shoulders, followed by the blade.
    const double End = Heavy ? .98 : Spear ? .86 : Short ? .814 : .895;
    auto S = [T](double A, double B) { return FMath::SmoothStep(A,B,T); };
    const double Coil = S(0,.154) * (1-S(.181,.336));
    const double Drive = S(.192,.341) * (1-S(.484,End-.082));
    const double Squat = S(.205,.395) * (1-S(.511,End));
    const double Lift = S(.127,.223) * (1-S(.232,.343));
    const double Pass = S(.291,.477) * (1-S(.498,End-.049));
    const double Advance = S(.128,.323);
    const double Retract = S(Heavy?.632:.552,End-.044);
    const double Air = sin(Advance*UE_DOUBLE_PI);
    const double Back = sin(Retract*UE_DOUBLE_PI);
    const double Stamp = S(.258,.36)*(1-S(.398,.51));
    const double Amount = Great ? 1.1 : Heavy ? 1. : Spear ? 1.06 : Short ? .84 : .94;
    if (Reply)
    {
        // A different entry and recovery step. Give overhand cuts an
        // upward push off the rear knee and sweeps a low hip turn. The
        // lead foot is set by the time the weapon reaches the opponent.
        const bool Over = Short || Spear;
        const double Load = S(0, .177) * (1 - S(.213, .353));
        const double Hip = S(.211,.355) * (1 - S(.46,End-.146));
        const double Up = S(.21, .275) * (1 - S(.294, .365));
        const double Settle = S(.401,.52) * (1 - S(.53,End-.095));
        const double Release = S(.168,.357);
        const double Recover = S(Heavy?.587:.511,End-.04);
        const double Plant = sin(Release * UE_DOUBLE_PI);
        const double Close = sin(Recover * UE_DOUBLE_PI);
        const double Wind = 1 - S(.241,.37);
        return {
            (Spear ? -1. : 1.) * (23*Load - (Short ? 28:22)*Hip + 9*Settle),
            -6*Load + 6*Hip + (Over?5:-2)*Settle,
            (Over?-2:7)*Load - 4*Hip + (Over?4:-3)*Settle + 4*Close,
            (-10*Load + 10*Hip + 3*Settle)*Amount,
            ((Over?-5:-11)*Load + (Over?6:-4)*Up - (Short?3:7)*Squat - 3*Stamp - 4*Close)*Amount,
            -9*Load + 6*Hip + (Over?-3:4)*Settle,
            (Spear?22:Heavy?19:16)*(Release-Recover),
            (Over?13:8)*Plant + 7*Close,
            -16*Plant + 8*Close,
            (Spear?23:18)*Hip + 3*Wind*Plant,
            Load,Hip
        };
    }
    return {
        (Spear ? -1. : 1.) * (17*Coil - (Short?28:22)*Drive + 4*Pass), // waist yaw
        -4*Coil + 6*Drive + 3*Pass,            // hip hinge
        5*Coil - 4*Drive + 3*Back,             // lateral hip tilt
        (-8*Coil + 10*Drive + 2*Pass)*Amount,
        (-8*Coil + (Short?-2:6)*Lift - (Short?3:7)*Squat - 3*Stamp - 3*Back)*Amount,
        -6*Coil + 6*Drive,
        (Spear ? 24 : Heavy ? 18 : 15)*(Advance-Retract),
        (Heavy?13:10)*Air + 9*Back,
        -12*Air+11*Back,
        (Spear?23:18)*Drive,
        Coil, Drive
    };
}

double Road(double T)
{
    // Short acceleration and braking ramps with a constant walking speed
    // in between. Integrating the speed keeps boot and scenery travel equal.
    constexpr double Ramp = .15;
    const double U = FMath::Min(T, 1 - T);
    const double D = (U < Ramp ? U * U / (2 * Ramp) : U - Ramp * .5) / (1 - Ramp);
    return T > .5 ? 1 - D : D;
}
}

namespace Rowan
{
float Crossing::Weight(float T) const
{
    const float P = Progress(T);
    return FMath::SmoothStep(0.f, .15f, P) * (1 - FMath::SmoothStep(.85f, 1.f, P));
}

float Crossing::Turn(float T) const
{
    if (!Pivot())
        return 0;
    return FMath::Clamp((T - (Start - PivotSpan)) / PivotSpan, 0.f, 1.f);
}

double Crossing::Angle(float T) const
{
    if (T >= Cut)
        return In * (1 - FMath::SmoothStep(.66f, 1.f, Progress(T)));
    if (Pivot())
        return Out * FMath::SmoothStep(0.f, 1.f, Turn(T));
    return Out * FMath::SmoothStep(.0f, .27f, Progress(T));
}

float Crossing::FootYaw(float T, bool Lead, double &Lift) const
{
    Lift = 0;
    if (!Pivot() || T >= Cut)
        return 0;
    // Pivot in two steps, using the first walking swing to finish the
    // rear foot's turn. Both ankles stay fixed while bearing weight. A
    // shorter first arc leaves the other boot a clear place to land.
    const float P = Turn(T);
    const float First = FMath::Clamp(P / .47f, 0.f, 1.f);
    const float Second = FMath::Clamp((P - .49f) / .51f, 0.f, 1.f);
    const float Away = FMath::SmoothStep(.0f, .33f, float(Road(Progress(T)) * Strides));
    const float Step = Lead ? FMath::SmoothStep(0.f, 1.f, Second)
                            : .60f * FMath::SmoothStep(0.f, 1.f, First) + .4f * Away;
    Lift = FMath::Sin((Lead ? Second : First) * UE_DOUBLE_PI) * (Lead ? 17. : 14.);
    return Out * (Step - FMath::SmoothStep(0.f, 1.f, P));
}

FVector Crossing::Offset(float T) const
{
    const bool Arriving = T >= Cut;
    const double Distance = Strides * 124. * (Road(Progress(T)) - (Arriving ? 1. : 0.));
    return FRotator(0, Arriving ? In : Out, 0).RotateVector({0, Distance, 0});
}
}

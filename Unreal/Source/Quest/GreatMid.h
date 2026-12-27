#pragma once
#include "RowanMotion.h"
#include <cmath>

// Measured greatsword controls at the middle bind. These are targets, not
// solved joints. Keep torso, feet, idle, floor and the two arm solves live.
namespace Rowan::GreatMid
{
struct Control
{
    FVector H = FVector::ZeroVector;
    double Blade = 0., Yaw = 0.;

    Control operator+(Control B) const { return {H + B.H, Blade + B.Blade, Yaw + B.Yaw}; }
    Control operator-(Control B) const { return {H - B.H, Blade - B.Blade, Yaw - B.Yaw}; }
    Control operator*(double X) const { return {H * X, Blade * X, Yaw * X}; }
};

inline Control Mix(Control A, Control B, double U) { return A + (B - A) * U; }
inline double Unit(double T) { return FMath::Clamp(T, 0., 1.); }
inline double S(double A, double B, double T) { return FMath::SmoothStep(A, B, T); }

// Tangents in cm/s and degrees/s on the strike clock.
inline Control Join(double T, double A, double B, Control P, Control V, Control Q, Control W)
{
    const double U = Unit((T - A) / (B - A)), R = 1. - U;
    return Mix(P, Q, U * U * (3. - 2. * U)) + (V * R - W * U) * ((B - A) * U * R);
}

inline void GuardOffset(Key &K, Guard G, double Amount)
{
    if (G == Guard::Close)
    {
        K.Hilt += FVector(0, 6, -12) * Amount;
        K.Blade -= 13. * Amount;
    }
    if (G == Guard::High)
        K.Blade -= 2.5 * Amount;
}

template<class Body>
inline Control CloseGuard(const Body &Limbs, double Amount = 1.)
{
    Key K{};
    K.Hilt = Limbs.Hand({-20,53,140}, true) + FVector(0,-136,-7);
    K.Blade = 47.;
    GuardOffset(K, Guard::Close, Amount);
    return {K.Hilt, K.Blade, -6.};
}

inline double CutBind(double T)
{
    const double U = Unit((T - .38) / .078), R = 1. - U;
    const double A = S(.389, .538, .458);
    return 1. - A * U * U * (3. - 2. * U + 3. * R * R * R) - (1. - A) * S(.458, .538, T);
}

struct Path
{
    double T, Size, Bind, Sunk, Idle;
    FVector Stance;
    bool Blocked;
    bool Checked;
    FVector Sink = FVector::ZeroVector;
    double Edge = 0.;

    // Continuous interpolation between the two measured reach ratios.
    Control Fit(Control Long, Control Short) const { return Mix(Long, Short, Size); }
    FVector Fit(FVector Long, FVector Short) const { return FMath::Lerp(Long, Short, Size); }
    double Fit(double Long, double Short) const { return FMath::Lerp(Long, Short, Size); }
    double Phase() const { return Checked ? .38 - .044 * S(.38, .493, T) : T; }

    Control Cross(Control K, Weight &Act, const Phrase &Gesture, const Weapon &Kit)
    {
        const double U = S(.136, .2, T);
        Sink = FMath::Lerp(Fit({-.00055617,-.01523377,.00340855}, {.00194675,.00562004,-.01431153}),
                           Fit({0,0,0}, {-.08918078,4.50728671,-4.41363096}), U);
        Edge = FMath::Lerp(Fit(-85.462125,-85.758626), Fit(-47.690691,-46.387216), U);
        if (T < .136)
        {
            if (T > .046)
            {
                const Control Angles = Join(T, .046, .136, {FVector::ZeroVector,41.015513,-4.479940}, {FVector::ZeroVector,333.508991,170.395126},
                                            {FVector::ZeroVector,33,11}, {FVector::ZeroVector,0,210});
                // These tangents start from Close. Keep the difference from
                // the actual opening guard until Strike has blended it out.
                Key Start = Strike(0., Kit, Gesture);
                GuardOffset(Start, Gesture.From, 1.);
                const double From = 1. - S(0., .136, T);
                K.Blade = Angles.Blade + (Start.Blade - 34.) * From;
                K.Yaw = Angles.Yaw + (Start.Yaw + 6.) * From;
            }
            K.H += Sink * Sunk;
            return K;
        }
        if (T < .2)
            return Join(T, .136, .2,
                Fit({ {-55.8921878, -121.69141543, 142.30073407}, 33, 11 },
                       { {-38.72049859, -126.38926357, 146.96226699}, 33, 11 }),
                Fit({ {-311.74670955, -293.6938435, 292.8690563}, 0, 210 },
                       { {-278.13913828, -281.2330905, 231.55333622}, 0, 210 }),
                Fit({ {-69.86665338, -124.53030885, 118.1317314}, 48.128, 36.28 },
                       { {-51.17293828, -126.55318705, 118.28801631}, 48.128, 36.28 }),
                Fit({ {108.30130904, 162.27080252, -312.36536934}, 120.5165011, 136.46076599 },
                       { {111.98985455, 185.55659999, -346.14105488}, 120.5165011, 136.46076599 }));

        const double P = Phase();
        const Key D = MidCross(P);
        const double Arc = Checked ? 1. - S(.445, 1.016, T) : 1.;
        K.H += D.Hilt * Arc + Sink * (Sunk - Bind);
        K.Yaw += D.Yaw * Arc;
        K.Blade += D.Blade * Arc;
        Act.Reach += D.Free.Y * Arc;
        Act.Shoulder += D.Free.Z * Arc;
        K.H += Fit({-6.73017024,5.46576692,5.57788268}, {-19.35017024,16.99276692,-2.78711732}) * Bind;

        // Both approaches use the free arc. The blocked body starts loading
        // before impact, so subtract its translation from the target only.
        if (T > .315 && Blocked)
        {
            const double At = FMath::Min(T, .38);
            const double F = .82 * S(.315, .472, At), End = .87 * S(.345, .519, At);
            K.H += FVector(-4 * F, 3 * F + 22 * End, -12 * End) * (Checked ? Bind : 1.);
        }
        const double Tip = S(.34, .38, P) * (Checked ? 1. : 1. - S(.38, .41, T));
        const double Angle = K.Blade + 1.2 * Idle * (1. - Bind);
        const auto Axis = [&](double B) { return FRotator(0, K.Yaw, B).RotateVector({0,0,118}); };
        K.H += Axis(Angle) - Axis(Angle - Tip);
        K.Blade -= Tip;
        if (Checked)
        {
            K.H += FVector(22,-14,5) * (S(.38,.414,T) * (1. - S(.414,.447,T)));
            K.H += FVector(-12,-7,-2) * (S(.414,.447,T) * (1. - S(.447,.493,T)));
        }
        return K;
    }

    template<class Socket, class Body>
    Control Rise(Control K, const Key &Pose, const Weight &Act, const Body &Limbs, Socket Lead)
    {
        const FVector Old = Fit({.00017097,-.00721016,-.01015319}, {-.00304151,-.00251380,-.00200571});
        const FVector Press = Fit({-.00300853,.00013236,.00046955}, {.07172768,7.31033967,-9.50904266});
        Sink = FMath::Lerp(Old, Press, S(.203, .38, T));
        Edge = Fit(28.98806722,28.89848745);
        if (T < .203)
        {
            const double D = FMath::Max(0., T - .136);
            const double Q = (D < .006 ? D * D / .012 : D - .003) / .064;
            K.H += Sink * Sunk;
            // Start lifting the point as the weight leaves the low guard.
            // Waiting for the hilt to move overextends the wrist.
            K.Blade -= 10. * S(0., .11, T);
            return K + Control{{-8,-14,-18},0,-8} * S(.046, .136, T)
                     + Control{{0,-10,0},-5,-4} * (Q * (2. - Q));
        }
        const Control Hit{{-2.03871762,-19.84779666,87.46012556},77.5,-4.5};
        const Control Speed{{170,160,210},-255,Fit(-112.84984381,-112.14640204)};
        if (T <= .38)
        {
            const Control P = Fit({{-48.53487797,-136.91044920,49.96276634},96,31},
                                  {{-32.47203098,-143.84814960,61.80675580},96,31});
            const Control V = Fit({{33.173886,141.651874,-155.474189},153.847203,.001330},
                                  {{33.157304,141.676125,-151.499383},153.847203,.001330});
            const double U = (T - .203) / .177;
            K = Join(T, .203, .38, P, V, Hit, Speed)
              + Control{{0,-10,0},-2,-3} * (16. * FMath::Square(U * (1. - U)));
        }
        else if (T <= .431)
        {
            const double D = T - .38, U = D / .051;
            const double Time = Checked ? D * (1. - D / .028) / (1. + D / .025) : D * (1. - D / .160);
            K = Hit + Speed * Time + Control{{-4,-17,5},1.75,1.5} * (U * U * (2. - U));
        }
        else if (!Checked)
        {
            const Control P = Fit({ {-0.13228012, -31.28879666, 99.75631306}, 70.39034375, -6.92082676 },
                                      { {-0.13228012, -31.28879666, 99.75631306}, 70.39034375, -6.89638656 });
            const Control V = Fit({ {-16.80637255, -275.33333333, 174.16421569}, -58.12377451, -11.49630367 },
                                      { {-16.80637255, -275.33333333, 174.16421569}, -58.12377451, -11.24130603 });
            const Control High{Limbs.Hand({-12,64,158}, true) + FVector(0,-134,-4),11.5,-11};
            // A queued stroke can already take over at .92 s. Recover
            // the high guard earlier without changing the impact tangent.
            const double Return = T + .06 * S(.60, .88, T);
            K = Join(Return, .431, 1.016, P, V, High, {})
              + Control{{0,4,-14},-9,0} * (S(.556,.756,Return) * (1. - S(.774,1.016,Return)));
        }
        else
        {
            // The checked blade returns relative to the neutral shoulder.
            // Anchor before Late, using the full Turn drop from Footwork.
            const FQuat Hip = FRotator(Act.Bank, Act.Yaw, .56 * Act.Lean).Quaternion();
            const FQuat Rib = FRotator(0, 0, Act.Hinge).Quaternion() *
                FRotator(-1.4 * Act.Bank, Pose.Twist + 6 * Act.Coil - 10 * Act.Drive + Act.Ribs, Pose.Lean + Act.Lean).Quaternion();
            const FVector Anchor = Stance + Sink * Sunk + Lead(Hip, FQuat::Slerp(Hip, Rib, .47), Rib)
                                 + FVector(0, Act.Reach, Act.Shoulder);
            const Control P{Fit({12.3063998,47.0019547,-79.3803686}, {-2.7251978,43.2230899,-71.4922427}),
                            82.764039,Fit(-1.44486764,-1.45456145)};
            const Control V{Fit({-172.3965855,-289.0738266,-100.2114196}, {-176.9847244,-303.5760515,-106.3728318}),
                            209.76340025,Fit(107.0567388,106.5727442)};
            const Control Close{Fit({5.5014495,70.9830994,-50.0947578},{5.9926486,58.0606712,-44.7713743}),34,-6};
            const double D = T - .431, U = Unit(D / .585);
            K = Mix(P + V * (D * std::exp(-D / .051)), Close, S(0.,1.,U * (2. - U)));
            K.H += Anchor;
        }
        K.H += (Sink - Old) * (Sunk - Bind);
        return K;
    }

    // Linear angular speed ramps at each end of the Low preparation.
    static double Ramp(double P, double V, double Q, double W, double U, double Start, double End)
    {
        const double X = .057 * V, Y = .057 * W;
        const double M = (Q - P - .5 * (Start * X + End * Y)) / (1. - .5 * (Start + End));
        return P + M * U + .5 * (X - M) * Start * (1. - FMath::Square(Unit(1. - U / Start)))
                         + .5 * (Y - M) * End * FMath::Square(Unit(1. - (1. - U) / End));
    }

    Control Thrust(double At) const
    {
        const Control P = Fit({ {-32.71763979, -127.56001257, 107.97208631}, 62.06078645, 22.0697685 },
                                  { {-17.71842599, -133.80114991, 115.45100027}, 62.06078645, 22.0697685 });
        const Control V = Fit({ {-111.03007391, -900.83927735, -58.79851889}, 173.93279558, 157.57047571 },
                                  { {-100.13344445, -835.98655991, -76.05683263}, 173.93279558, 157.57047571 });
        const Control Q = Fit({ {-33.05821991, -138.39541262, 113.34697427}, 45.28486292, 0.56558148 },
                                  { {-19.36436695, -140.39151957, 116.22961307}, 45.28486292, 0.56558148 });
        const Control W = Fit({ {18.01216616, -98.29272956, -22.46288662}, 0, 0 },
                                  { {2.70660292, -48.47497004, -76.34147108}, 0, 0 });
        const Control Hit = Fit({ {-18.92842925, -52.04742944, 64.48433188}, 72, -10 },
                                  { {-18.92842925, -52.04742944, 64.48433188}, 72, -10 });
        const Control Speed = Fit({ {27.57883033, 292.68422396, -80.57918847}, 34.39803439, 0 },
                                  { {18.59037768, 272.00839533, -72.96275012}, 34.39803439, 0 });
        const Control Turn = Fit({ {-27.8784815, -114.60878128, 94.57020861}, 54.50176738, -3.33333959 },
                                  { {-19.47810335, -114.1553436, 94.81152335}, 54.50176738, -3.33333959 });
        const Control Out = Fit({ {98.63390479, 592.50550707, -291.52531918}, 196.78785826, -82.11135987 },
                                  { {-2.84040516, 607.63362083, -308.86901617}, 196.78785826, -82.11135987 });
        const Control Raised = Q + Control{{0,0,-13},8,14};
        const Control Lowering{{W.H.X,W.H.Y,-120},-80,-110};
        Control K;
        if (At < .193)
        {
            const double U = Unit((At - .136) / .057), R = 1. - U;
            K = Join(At, .136, .193, P, V, Raised, Lowering);
            const double X = .057 * V.H.Y, Y = .057 * W.H.Y;
            K.H.Y = P.H.Y + (X * (1. - FMath::Pow(R,8.)) + Y * FMath::Pow(U,8.)) / 8.
                  + (Q.H.Y - P.H.Y - (X + Y) / 8.) * S(0.,1.,U);
            K.Blade = Ramp(P.Blade,V.Blade,Raised.Blade,-80,U,.11,.73);
            K.Yaw = Ramp(P.Yaw,V.Yaw,Raised.Yaw,-110,U,.14,.67);
        }
        else
        {
            K = Join(At, .193, .38, Q, W, Hit, Speed);
            K.H.Z -= 3. * S(.193,.235,At) * (1. - S(.235,.310,At));
            if (At < .27)
            {
                const Control Lead = Join(At, .193, .27, Raised, Lowering, Turn, Out);
                K.H.Z = Lead.H.Z;
                K.Blade = Lead.Blade;
                K.Yaw = Lead.Yaw;
            }
        }
        K.H.Y -= 7. * S(.156,.205,At) * (1. - S(.205,.27,At));
        return K;
    }

    template<class Body>
    Control Drive(Control K, const Body &Limbs, FVector AtHit)
    {
        Sink = FMath::Lerp(Fit({.00599217,-.01645512,.00490021},{.00676253,.00315795,.01436929}),
                           Fit({0,0,0},{-2.979482,9.697854,-10.488361}), S(.136,.193,T));
        if (T < .136)
        {
            K.H += Sink * Sunk;
            return K + Control{{0,-6,-10},-21,-8} * S(.051,.136,T);
        }
        if (T <= .38)
            return Thrust(T);
        const Control Close = CloseGuard(Limbs);
        if (Checked)
        {
            // Follow the recoil of the planted body. Hold the common impact
            // until the checked phase draws the point back.
            Control Back = Thrust(Phase());
            Back.H += Stance - AtHit + Sink * (Sunk - 1.);
            Back.Blade -= 8. * S(.38,.45,T) * (1. - S(.535,.65,T));
            return Mix(Back, Close, S(.445, .837, T));
        }
        if (T <= .410)
        {
            K.H += Fit({-13.43926663,7.54690277,-54.41940284},{-26.19826663,17.40590277,-62.08940284}) * Bind
                 + Sink * (Sunk - Bind);
            K.Blade -= 31.6 + 4.1 * S(.397,.427,T);
            K.Yaw += 2.;
            return K;
        }

        // Sample the held point with this frame's idle. Undo the ordinary
        // addition here because the shared pose applies it after Late.
        const Control Breath{{0,0,1.7 * Idle},1.2 * Idle,0};
        const auto Withdraw = [&](double At) {
            const Control Hold = Fit({ {-16.42954618, -28.29377456, 64.53661893}, 68.89988654, -9.99993741 },
                                  { {-15.03081455, -30.81193455, 64.49841052}, 68.89988654, -9.99993741 });
            const double U = S(.48,.837,At);
            Control Result = Mix(Hold + Breath * S(.389,.538,.4275)
                + Control{{0,3.3,-5},0,0} * S(.427,.46,At)
                + Control{FVector::ZeroVector,-12,0} * S(.427,.50,At), Close + Breath, U);
            Result.H.Z += 24. * U * (1. - U);
            return Result;
        };
        if (T < .450)
        {
            const Control P = Fit({ {-17.67681747, -38.33900493, 64.84894937}, 71.19473415, -10 },
                                  { {-17.37169244, -39.63560071, 64.92716013}, 71.19473415, -10 });
            const Control V = Fit({ {66.54294643, 556.89412271, 187.46406491}, -183.26528004, 0 },
                                  { {110.50511585, 494.12530505, 183.39467057}, -183.26528004, 0 });
            const double U = .021 / .149;
            const double R = .023 / .033, B = .023 / .073;
            const Control W = Control{{0,3.3,-5},0,0} * (6. * R * (1. - R) / .033)
                            + Control{FVector::ZeroVector,-12,0} * (6. * B * (1. - B) / .073);
            K = Join(T, .41, .45, P + Breath * S(.389,.538,.41), V + Breath * (6. * U * (1. - U) / .149), Withdraw(.45), W);
        }
        else
            K = Withdraw(T);
        return K - Breath * (1. - Bind);
    }

    template<class Body>
    Control Cleave(Control K, const Body &Limbs)
    {
        Edge = Fit(-4.94731421,-5.09478879);
        Sink = Fit({-.00434764,-.00032813,.00107327},{0,0,0});
        if (T < .56 || Checked)
        {
            K.H += Fit({11.17916262,.46257948,-43.27203218},{-1.39774738,12.12857948,-50.94203218}) * Bind
                 + Sink * (Sunk - Bind);
            // Fold the backswing closer to the shoulders so the lead
            // elbow can stay bent at the top of the cut.
            K = K + Control{{4,-15,-22},38. + 6. * S(.19,.23,T),-12} * (S(.105,.19,T) * (1. - S(.249,.326,T)));
            // Check the descending blade with the elbows still flexed.
            // Draw both wrists down and back as the hips absorb the catch.
            if (Checked)
            {
                const double Check = S(.38,.42,T) * (1. - S(.62,.87,T));
                K.H += FVector(0,-9,-17) * Check;
                K.Blade -= 6. * Check;
                K.H.Z -= 10. * S(.425,.51,T) * (1. - S(.59,.83,T));
            }
            if (!Checked && T > .38)
            {
                const double D = K.Blade - 73.;
                const double F = D > 0. ? 3. * std::tanh(D / 3.) / D : 1.;
                K.Blade = 73. + D * F;
                K.Yaw *= F;
                K.H.Z -= 11. * S(.458,.530,T);
            }
            return K;
        }
        const Control P{Fit({-21.23,63,112.94444727},{-6.91003,55.226,124.36744727}),76,-1.17052026};
        const Control V{Fit({-30.304848,-103.178473,-37.031610},{-26.092474,-88.836665,-37.031580}),0,.322086};
        const Control Low{Limbs.Hand({-20,42,117},true),55,11};
        K = Join(T,.56,.837,P,V,Low,{});
        const double U = S(.56,.837,T);
        K.H += FMath::Lerp(Stance,FVector(0,-129,-7),U) + Sink * Sunk;
        K.H.Z -= 2. * U * (1. - S(.785,.88,T));
        return K;
    }
};
} // namespace Rowan::GreatMid

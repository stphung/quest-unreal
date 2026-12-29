#pragma once

#include "Cloth.h"
#include <array>

// The riding coat has one back and two free front corners. Work in cm about
// the pelvis, with velocities in world space so the corners trail a turn.
// The two outer columns meet at the front, from the belt to the end of the seam.
namespace Cloth
{
struct Stride
{
    Frame Hips;
    Vec Elbow{}, Hand{}, Pommel{};
    Vec Thigh[2], Knee[2]; // Lead then rear, in the frame of the hips.
    Vec Crossguard{}, Hilt{}, SwordElbow{}, SwordHand{};
};

struct SplitHem
{
    static constexpr int Across = 25, Rows = 8, Pinned = 2 * Across, Seam = 4, Count = Across * Rows;
    static constexpr int At(int I, int J) { return J * Across + I; }
    using Grid = std::array<Vec, Count>;
    Grid Cut{}, Points{};
    Relief Belt;
    bool Clasp = false;

    // Radii over the imported trousers, in cm. The centres follow the
    // actual joints. Check these sections after changing the hip or thigh.
    static constexpr float Seat = 13.4f, Front = 12.95f, SwordSide = 11.25f;
    static constexpr float Thigh = 10.1f, RaisedFold = 2.6f, Taper = 1.8f;

    void Sew(const Grid &Pattern)
    {
        Ready = false;
        Cut = Pattern;
        Weave.clear();
        Weave.reserve(6 * (Count - Pinned));
        for (int K = Pinned; K < Count; ++K)
        {
            const int I = K % Across;
            const Vec P = Cut[K];
            Normal[K] = Unit({P.X, P.Y, 0});
            // Give the centre folds more room to close than the short sides.
            const float T = float(K / Across) / (Rows - 1);
            Ease[K] = std::max(.2f, T * T * (1.1f + 1.9f * std::abs(Normal[K].Y)));
            auto Thread = [&](int A, float Strength) {
                Weave.push_back({A, K, Length(Cut[A] - P), Strength});
            };
            // Hold warp and weft taut, shear on the bias, bend across two courses.
            Thread(K - Across, 1.f);
            if (I)
            {
                Thread(K - 1, 1.f);
                Thread(K - Across - 1, .20f);
            }
            if (I < Across - 1)
                Thread(K - Across + 1, .20f);
            Thread(K - 2 * Across, .20f);
            if (I > 1)
                Thread(K - 2, .08f);
        }
    }

    // A repeated sample holds the last mesh, including any contact folds.
    bool Follow(double Time, int Scene, const Stride &Now, const Air &Wind)
    {
        const float Dt = float(Time - Seconds);
        const Vec Delta = Now.Hips.P - Last.Hips.P;
        if (!Ready || Scene != CutTo || !std::isfinite(Dt) || Dt < 0 || Dt > .25f ||
            Dot(Delta, Delta) > 55.f * 55.f || Dot(Now.Hips.Y, Last.Hips.Y) < .35f || Dot(Now.Hips.Z, Last.Hips.Z) < .35f)
        {
            // Arrive already hanging in the new pose, without inheriting a
            // stride or wind-up from the previous shot.
            Points = Cut;
            Velocity = {};
            for (int I = 0; I < 42; ++I)
                Advance(1.f / 120.f, Now, Now.Hips, {}, {}, false);
            Velocity = {};
            Ready = true;
        }
        else
        {
            if (Dt == 0)
                return false;
            const int Steps = std::max(1, int(std::round(Dt * 120.f)));
            const Vec Breeze = Wind.Calm ? Vec{} : Wind.At(Now.Hips.P);
            Frame Before = Last.Hips;
            for (int I = 1; I <= Steps; ++I)
            {
                const float T = float(I) / Steps;
                Stride Body;
                Body.Hips = Mix(Last.Hips, Now.Hips, T);
                Body.Elbow = Mix(Last.Elbow, Now.Elbow, T);
                Body.Hand = Mix(Last.Hand, Now.Hand, T);
                Body.Pommel = Mix(Last.Pommel, Now.Pommel, T);
                Body.Crossguard = Mix(Last.Crossguard, Now.Crossguard, T);
                Body.Hilt = Mix(Last.Hilt, Now.Hilt, T);
                Body.SwordElbow = Mix(Last.SwordElbow, Now.SwordElbow, T);
                Body.SwordHand = Mix(Last.SwordHand, Now.SwordHand, T);
                for (int S = 0; S < 2; ++S)
                {
                    Body.Thigh[S] = Mix(Last.Thigh[S], Now.Thigh[S], T);
                    Body.Knee[S] = Mix(Last.Knee[S], Now.Knee[S], T);
                }
                Advance(Dt / Steps, Body, Before, Delta * (1.f / Steps), Breeze, Wind.Calm);
                Before = Body.Hips;
            }
        }
        Last = Now;
        // A supporting hand near the pommel brings the handle against
        // the centre front. Leave the raised knee the room it needs.
        const float Support = std::clamp((24.f - Length(Now.Hand - Now.Pommel)) * .2f, 0.f, 1.f);
        TwoHanded = Support * std::clamp((55.f - Now.Knee[0].Y) / 19.f, 0.f, 1.f);
        RaisedGrip = Support - TwoHanded;
        Seconds = Time;
        CutTo = Scene;
        return true;
    }

    // The pouch hangs at the back. Megingjord replaces it with a wide
    // clasp facing diagonally outwards. Project the inside of either
    // fitting and the wool into the same frame on the moving belt.
    Vec Inward() const { return Clasp ? Vec{.8f, .6f, 0} : Vec{0, 1, 0}; }

    Vec OnBelt(Vec P) const
    {
        const Vec N = Inward();
        return {P.X * N.Y - P.Y * N.X, -Dot(P, N), P.Z};
    }

    float UnderBelt(Vec P) const
    {
        const Vec Q = OnBelt(P);
        const float Depth = Q.Y - Belt.At(Q.X, Q.Z);
        // Carry the fold beyond the deep turned rim of the rigid clasp.
        if (Clasp)
            return std::clamp(.6f * (Depth + 3.7f), 0.f, 4.6f);
        return std::clamp(.8f * (Depth + .6f), 0.f, 3.8f);
    }

    // A pommel can pass between two coarse points as the hand drops.
    // Press the lining in towards the trouser leg. With both hands on
    // the hilt and the opposite knee up, roll the loose edge over the cap.
    Vec UnderGrip(Vec P, float Course) const
    {
        const Vec H = Last.Pommel;
        if (H.X >= -8.f || H.Y <= 9.f || H.Z >= 7.f || P.Y <= 0.f)
            return {};
        const Vec D = P - H;
        const float Reach = std::clamp((-H.X - 8.f) * .25f, 0.f, 1.f) * std::clamp((H.Y - 9.f) * .25f, 0.f, 1.f)
                            * std::clamp((7.f - H.Z) * .25f, 0.f, 1.f);
        const float Radius = 6.3f + .7f * RaisedGrip;
        const float R = Radius * Radius - D.X * D.X - D.Z * D.Z;
        float Tuck = 0;
        if (R > 0 && D.Y < 1.f)
        {
            const Vec Leg = P - Last.Thigh[1];
            const float Room = std::clamp(Leg.Y - Thigh + .045f * Leg.X * Leg.X, 0.f, 2.7f + .8f * RaisedGrip);
            Tuck = std::clamp(std::sqrt(R) + D.Y, 0.f, Room) * std::clamp((1.f - D.Y) / 3.f, 0.f, 1.f);
        }
        const float Lift = 1.9f * RaisedGrip * std::max(0.f, 1.f - .01f * Dot(D, D))
                         * std::clamp((D.Y + 3.f) / 3.f, 0.f, 1.f) * std::clamp((Course - Seam) * .4f, 0.f, 1.f);
        return {0, -Reach * Tuck, Reach * Lift};
    }

    // The heel of the palm and the end of a short handle can also pass
    // between samples. Tuck the visible threads towards the leg, within
    // the spare room on that side. Ease off as the hand crosses the body.
    float AtSide(Vec P) const
    {
        auto Press = [](float Gap, float Depth, float Room) {
            return std::clamp(Depth - Gap, 0.f, Room) * std::clamp((Gap + 1.f) * .5f, 0.f, 1.f);
        };
        const Vec H = Last.Pommel, Palm = Last.Hand;
        if (P.X < 0 && H.X < -16.f && H.Y < 15.f && H.Z < 18.f)
        {
            const Vec D = P - H;
            const float Depth = 5.f - .052f * D.Y * D.Y - .074f * D.Z * D.Z;
            if (Depth > 0)
                return Press(D.X, Depth, 1.1f) * std::clamp((-16.f - H.X) * .25f, 0.f, 1.f)
                       * std::clamp((18.f - H.Z) * .25f, 0.f, 1.f) * std::clamp((15.f - H.Y) * .25f, 0.f, 1.f);
        }
        if (P.X > 0 && Palm.X > 16.f && Palm.Z < 30.f)
        {
            const Vec D = P - Palm - Vec{0, 2.5f, -4.f};
            const float Depth = 5.f - .04f * D.Y * D.Y - .065f * D.Z * D.Z;
            if (Depth > 0)
                return -Press(-D.X, Depth, 1.5f) * std::clamp((Palm.X - 16.f) * .25f, 0.f, 1.f)
                       * std::clamp((30.f - Palm.Z) * .25f, 0.f, 1.f);
        }
        return 0;
    }

    // Turn the free corners out around a long handle. A small rotation
    // lifts each lip as it parts. Above the split, press straight back
    // only as far as the trousers. Course runs from the belt to Rows - 1.
    Vec AroundGrip(Vec P, float Course, bool Leading) const
    {
        if (!TwoHanded || P.Y <= 1.f)
            return {};
        const float Press = TwoHanded * std::min(1.f, (P.Y - 1.f) / 13.f);
        const float Angle = .4f * Press * std::clamp((31.f - Last.Hand.Y) * .1f, 0.f, 1.f)
                            * std::clamp((19.f - std::abs(Last.Hand.X)) / 12.f, 0.f, 1.f)
                            * std::clamp((19.f - std::abs(P.X)) / 16.f, 0.f, 1.f);
        const float Drop = std::max(0.f, Cut[At(0, Seam)].Z - P.Z);
        const float Spread = Angle * Drop * std::clamp((Course - Seam) * 1.6f, 0.f, 1.f);
        Vec Shift{Leading ? Spread : -Spread, 0, .5f * Angle * Spread};
        P += Shift;
        const Vec D = P - Last.Pommel, Palm = P - Last.Hand - Vec{1, 0, 0};
        const float End = Last.Pommel.Y - 6.5f + .02f * (D.X * D.X + D.Z * D.Z);
        const float Hand = Last.Hand.Y - 7.f + .045f * (Palm.X * Palm.X + Palm.Z * Palm.Z);
        // The shirt lining comes forward over the leading thigh.
        const float Leg = 13.f + .14f * P.X + .01f * std::max(0.f, P.X) * P.X + std::clamp(.3f * P.X, 0.f, 1.5f);
        const float Room = P.Y - std::max(Leg, std::min(End, Hand));
        Shift.Y = -.9f * Press * std::max(0.f, Room) * std::clamp((Course - 1.75f) / 2.75f, 0.f, 1.f);
        // Above the hand, the supporting arm can lie across the waist.
        // Yield in the small space between the belt and the top of the leg.
        P.Y += Shift.Y;
        if (P.X > 3.f && P.Y > 4.f && P.Z > 8.f)
        {
            float U;
            const Vec Arm = Offset(P, Last.Hand, Last.Elbow, U);
            const float R = 4.f + 2.6f * U;
            const float Depth = R * R - Arm.X * Arm.X - Arm.Z * Arm.Z;
            if (Depth > 0 && Arm.Y < 1.f)
            {
                const float Yield = std::clamp(.85f * (Arm.Y + std::sqrt(Depth)), 0.f, 1.8f);
                Shift.Y -= TwoHanded * Yield * std::min(1.f, (1.f - Arm.Y) * .5f)
                           * std::min(1.f, (P.X - 3.f) * .2f) * std::min(1.f, (P.Y - 4.f) * .2f)
                           * std::min(1.f, (P.Z - 8.f) * .2f) * std::clamp((Course - 1.f) / .75f, 0.f, 1.f);
            }
        }
        return Shift;
    }

    // Over two threads, resist a fold turning back through itself. Half
    // the original span still leaves room to bend. At the sword hip the
    // grip holds the depth, so slide the crease along the side instead.
    static Vec Unfold(Vec Span, Vec Rest, float X)
    {
        const float Length2 = Dot(Rest, Rest);
        const float Short = .5f * Length2 - Dot(Span, Rest);
        if (Short <= 0)
            return {};
        Vec Along = Rest;
        Along.X *= std::clamp((18.f + X) * .25f, 0.f, 1.f);
        const float Reach = std::max(.1f * Length2, Dot(Along, Rest));
        return Along * (.3f * Short / Reach);
    }

  private:
    struct Link
    {
        int A, B;
        float Rest, Strength;
    };
    std::vector<Link> Weave;
    Grid Velocity{}, Normal{};
    std::array<float, Count> Ease{};
    Stride Last;
    float TwoHanded = 0, RaisedGrip = 0;
    double Seconds = 0;
    int CutTo = 0;
    bool Ready = false;

    // Elliptical sections measured over the clothed Aspen mesh. The hips stay
    // in the pelvis frame. The tapered thighs turn with the actual leg joints.
    static void Clear(Vec &P, Vec D, Vec Scale, float Radius)
    {
        const Vec Q{D.X * Scale.X, D.Y * Scale.Y, D.Z * Scale.Z};
        const float R = Dot(Q, Q);
        if (R < Radius * Radius)
            P += D * (Radius / std::max(.01f, std::sqrt(R)) - 1.f);
    }

    // Offset from the nearest point on a moving limb. U gives the
    // taper from elbow or hip to wrist or knee.
    static Vec Offset(Vec P, Vec A, Vec B, float &U)
    {
        const Vec Axis = B - A;
        U = std::clamp(Dot(P - A, Axis) / std::max(1.f, Dot(Axis, Axis)), 0.f, 1.f);
        return P - A - Axis * U;
    }

    void Fit(int K, const Stride &Body)
    {
        Vec &P = Points[K];
        const Vec N = Normal[K];
        const float In = Dot(Cut[K] - P, N);
        const Vec ToPommel = P - Body.Pommel;
        const float Range = Dot(ToPommel, ToPommel);
        // The hilt can press a fold into the recess above the rear thigh.
        float Room = Ease[K];
        if (N.X < 0 && N.Y > 0 && Range < 144.f)
            Room = std::max(Room, 1.4f * std::min(1.f, (144.f - Range) / 80.f));
        if (In > Room)
            P += N * (In - Room);

        // The crossguard bears against the sword-side panel when the
        // weapon hangs from the belt. The trousers take precedence where
        // a hand or a hilt leaves too little room.
        if (N.X < -.3f && Body.Crossguard.X < -13.f && Body.Crossguard.Y < 3.f)
        {
            const Vec D = P - Body.Crossguard;
            const float Lip = 11.f - .055f * D.Y * D.Y - .12f * D.Z * D.Z;
            if (D.X > -2.f && D.X < Lip)
                P.X += Lip - D.X;
            const Vec G = P - Body.Hilt;
            const float Radius = 4.5f - .06f * G.Y * G.Y - .1f * G.Z * G.Z;
            if (G.X > -1.f && G.X < Radius)
                P.X += Radius - G.X;
        }
        // Round off the two outside contacts. Press in from the side that
        // touches the wool, so it cannot pop to the far side of the hilt.
        if (Range < 225.f)
        {
            const Vec Off = P - Body.Pommel;
            const Vec Radial = Unit({P.X, P.Y, 0});
            const float Out = Dot(Off, Radial);
            const float Depth = 6.15f - .065f * (Dot(Off, Off) - Out * Out);
            if (Depth > 0 && Out > -8.f && Out < 1.f)
                P -= Radial * (std::clamp(Out + Depth, 0.f, 4.5f) * std::min(1.f, (1.f - Out) * .5f));
        }
        // The cape hangs over the back of the coat. Turn the wool just
        // inside the cut, leaving the outer layer room for its own folds.
        if (Cut[K].Y < -18.f)
        {
            const float Cover = std::min(1.f, (-18.f - Cut[K].Y) * .25f);
            P.Y += std::max(0.f, Cut[K].Y + .18f - P.Y) * Cover;
        }
        const int S = P.X < 0;
        const float Side = S ? -1.f : 1.f;
        const Vec Hip = P - Body.Thigh[S];
        Clear(P, Hip - Vec{.3f * Side, -7.7f, -4.f}, {1.f, .87f, .91f}, Seat);
        if (N.Y > 0.f)
            Clear(P, P - Body.Thigh[S] - Vec{-2.f * Side, 4.3f, 1.f}, {1.3f, 1.f, 1.17f}, S ? SwordSide : Front);
        for (int I = 0; I < 2; ++I)
        {
            float U;
            const Vec Off = Offset(P, Body.Thigh[I], Body.Knee[I], U);
            const float Lift = std::clamp((Body.Knee[I].Y - Body.Thigh[I].Y - 1.f) / 26.f, 0.f, 1.f);
            Clear(P, Off, {1.f, .702f, 1.f}, Thigh + RaisedFold * Lift - Taper * U);
        }
        // At the belt the front turns up around the top of the thigh.
        if (N.X < -.45f && N.Y > -.3f && N.Y < .9f && P.Z > 4.f)
        {
            const float T = std::min(1.f, (P.Z - 4.f) * .25f);
            const float FrontHip = 19.f - .029f * (P.Z - 10.f) * (P.Z - 10.f);
            // The grip can deepen the fold at the hip. Ease it back
            // into the centre panel without opening the stitched seam.
            const float SideFold = std::clamp((14.2f - P.Y) * .36f, 0.f, 1.f);
            const float ClearGrip = SideFold * std::clamp((Range - 169.f) / 260.f, 0.f, 1.f);
            const float Reach = FrontHip + ClearGrip * .42f - (.052f - .02f * ClearGrip) * P.Y * P.Y;
            P.X -= T * std::max(0.f, Reach + P.X);
        }
        // At the small of the back the shirt stays tucked under the belt.
        if (N.Y < -.85f)
        {
            const float Waist = .28f * std::max(0.f, P.Z - 18.f);
            const float Depth = 23.f - .029f * (P.Z - 13.f) * (P.Z - 13.f) - Waist;
            P.Y = std::min(P.Y, -Depth + .038f * P.X * P.X);
        }
        // The two hands travel differently. The sword elbow brushes the
        // side of the coat while the free palm can press a deeper fold.
        if (N.X < -.47f && Body.SwordElbow.X < -12.f)
        {
            float U;
            const Vec Off = Offset(P, Body.SwordElbow, Body.SwordHand, U);
            const float R = 5.8f - 2.9f * U;
            const float Depth = R * R - .7f * Off.Y * Off.Y - Off.Z * Off.Z;
            if (Depth > 0 && Off.X > -2.f)
            {
                const float Weight = std::clamp((-Body.SwordElbow.X - 12.f) * .1f, 0.f, 1.f);
                const float Give = std::max(0.f, Cut[K].X + 2.f - P.X);
                P.X += std::clamp(std::sqrt(Depth) - Off.X, 0.f, Give) * Weight;
            }
        }
        if (N.X > .58f && Body.Hand.X > 9.f)
        {
            const float Before = P.X;
            const Vec Palm = P - Body.Hand;
            const float Width = 6.1f - .05f * Palm.Y * Palm.Y - .068f * (Palm.Z + 4.f) * (Palm.Z + 4.f);
            if (Palm.X <= 0 && Width > 0)
                P.X = std::min(P.X, Body.Hand.X - Width);
            float U;
            const Vec Off = Offset(P, Body.Elbow, Body.Hand, U);
            const float R = 6.4f - 3.9f * U;
            const float Depth = R * R - .65f * Off.Y * Off.Y - Off.Z * Off.Z;
            if (Off.X < 0 && Depth > 0)
                P.X = std::min(P.X, P.X - Off.X - std::sqrt(Depth));
            const float Stop = std::max(P.X, Cut[K].X - Ease[K] - 1.9f);
            P.X = Before + std::clamp((Body.Hand.X - 9.f) * .1f, 0.f, 1.f) * (Stop - Before);
        }
    }

    static Vec Limit(Vec V, float Max)
    {
        const float D = Dot(V, V);
        return D > Max * Max ? V * (Max / std::sqrt(D)) : V;
    }

    void Advance(float Dt, const Stride &Body, Frame Before, Vec Shift, Vec Breeze, bool Calm)
    {
        const Grid Prev = Points;
        Frame After = Body.Hips;
        Before.P = After.P = {};
        const float Drag = std::exp(-(Calm ? 44.f : 9.f) * Dt);
        for (int K = Pinned; K < Count; ++K)
        {
            // Carry momentum across changes of heading. Limit relative
            // travel most at the belt, where the lining supports the wool.
            const Vec Local = After.In(Before.Out(Prev[K]) + Velocity[K] * Dt - Shift);
            const int Row = K / Across;
            const float Speed = (Calm ? 30.f : 70.f) * (.4f + .6f * float(Row) / (Rows - 1));
            const float Support = 170.f + 135.f * (Rows - 1 - Row);
            const Vec Force = After.In(Vec{0, 0, -980.f} + Breeze * .62f - Velocity[K] * 1.9f)
                              + (Cut[K] - Prev[K]) * Support;
            Points[K] += Limit(Local - Prev[K], Speed * Dt) * Drag + Force * (Dt * Dt);
        }
        // Resist extension more than compression so excess length can fold.
        for (int Pass = 0; Pass < 4; ++Pass)
        {
            for (const Link &L : Weave)
            {
                const Vec D = Points[L.B] - Points[L.A];
                const float Distance = Length(D);
                if (Distance < .0001f)
                    continue;
                const bool Held = L.A < Pinned;
                const float Force = L.Strength == 1.f ? (Distance > L.Rest ? 1.32f : .85f) : L.Strength;
                const Vec Pull = D * ((1.f - L.Rest / Distance) * Force * (Held ? 1.f : .5f));
                if (!Held)
                    Points[L.A] += Pull;
                Points[L.B] -= Pull;
            }
            for (int K = Pinned; K < Count; ++K)
                Fit(K, Body);
            for (int J = 2; J < Rows; ++J)
            {
                Vec &Lead = Points[At(0, J)], &Rear = Points[At(Across - 1, J)];
                if (J <= Seam)
                    Lead = Rear = Mix(Lead, Rear, .5f);
                else
                {
                    // Leave room for the turned edges. The open corners are
                    // free to travel independently fore and aft.
                    const float Gap = std::max(0.f, ((J - Seam) * .72f - (Lead.X - Rear.X)) * .5f);
                    Lead.X += Gap;
                    Rear.X -= Gap;
                }
            }
        }
        for (int K = Pinned; K < Count; ++K)
            Velocity[K] = Limit((After.Out(Points[K]) - Before.Out(Prev[K]) + Shift) * (1.f / Dt), 580.f);
    }
};
} // namespace Cloth

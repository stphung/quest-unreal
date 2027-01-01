#pragma once

#include <algorithm>
#include <cmath>
#include <functional>
#include <utility>

// How a person walks. Plain C++ without Unreal, so that Tools/check_gait.py
// can walk it over hills and stairs on any computer. WALKING.md has the study
// behind every number, and a table for anybody else who has to walk.
//
// Centimeters, seconds and degrees. On the walker X is across with the lead
// side positive, Y is ahead and Z is up. A cycle is one stride of both legs
// and starts as the lead heel strikes.
namespace Gait
{
constexpr double Pi = 3.14159265358979323846;

struct Spot
{
    double X = 0, Y = 0, Z = 0;
    Spot operator+(const Spot &B) const { return {X + B.X, Y + B.Y, Z + B.Z}; }
    Spot operator-(const Spot &B) const { return {X - B.X, Y - B.Y, Z - B.Z}; }
    Spot operator*(double K) const { return {X * K, Y * K, Z * K}; }
};
inline double Flat(const Spot &A) { return std::hypot(A.X, A.Y); }
inline double Mix(double A, double B, double T) { return A + (B - A) * T; }
inline Spot Mix(const Spot &A, const Spot &B, double T) { return A + (B - A) * T; }
inline double Clamp(double T, double A = 0, double B = 1) { return std::min(std::max(T, A), B); }
inline double Ease(double T, double A = 0, double B = 1)
{
    const double U = Clamp((T - A) / (B - A));
    return U * U * (3 - 2 * U);
}
inline double Wave(double Turns) { return std::cos(2 * Pi * Turns); }
inline double Rad(double Degrees) { return Degrees * Pi / 180; }
// A yaw turns ahead toward the rear side, as Unreal's does.
inline Spot Turned(const Spot &P, double Yaw)
{
    const double C = std::cos(Rad(Yaw)), S = std::sin(Rad(Yaw));
    return {P.X * C - P.Y * S, P.X * S + P.Y * C, P.Z};
}
inline double Around(double Yaw) { return Yaw - 360 * std::floor((Yaw + 180) / 360); }

// Joints of a person over one stride from heel strike, every five percent.
// The mean of 42 healthy adults at their own pace. Fukuchi et al. 2018.
enum class Joint { Foot, Drop, Turn };
inline double Person(Joint What, double Share)
{
    static constexpr double Rows[][20] = {
        {22.9, 9.6, 2., .8, .4, 0., -.5, -1.3, -2.7, -5.6, -11.3, -22.9, -45.1, -63.9, -61.8, -48.8, -30.8, -11.4, 6.7, 20.3},
        {.6, 1.8, 3.9, 5.1, 4.6, 2.9, 1.3, .1, -.3, -.3, -.5, -1.7, -3.8, -5.1, -4.7, -3., -1.3, -.2, .3, .3},
        {5.8, 6., 4.5, 3.7, 3.7, 2.8, 1.1, -.7, -2.4, -4.2, -5.6, -5.9, -4.6, -3.7, -3.7, -2.9, -1.1, .8, 2.5, 4.3}};
    const double *Row = Rows[int(What)];
    const double At = (Share - std::floor(Share)) * 20;
    const int I = int(At) % 20;
    const double T = At - std::floor(At);
    const double A = Row[(I + 19) % 20], B = Row[I], C = Row[(I + 1) % 20], D = Row[(I + 2) % 20];
    return B + .5 * T * (C - A + T * (2 * A - 5 * B + 4 * C - D + T * (3 * (B - C) + D - A)));
}

// Whoever walks. Take the lengths from the skeleton, never from a name.
struct Body
{
    double Thigh = 60.4, Calf = 51.5, Ankle = 13;     // Ankle is its height over the sole.
    double Hip = 13, Shoulder = 27;                   // Half of the width between the joints.
    double Stand = 116;                               // Height of the hips on guard.
    double Heel = 12, Ball = 16, Toe = 33, Half = 13; // The boot around the ankle, and half its width.
    double Load = 0;                                  // Armor and weapon, from nothing to one.
    double Leg() const { return Thigh + Calf + Ankle; }
    double Reach() const { return .996 * (Thigh + Calf); }
    // A purposeful stride. A load shortens it a little.
    double Stride() const { return Leg() * (1.28 - .03 * Load); }
    // Feet land nearly in line, and never so near that the boots touch.
    double Track() const { return std::max(.065 * Leg(), .9 * Half); }
    double Stance() const { return .61 + .02 * Load; }
    // Broad shoulders over narrow hips swing the shoulders. Others the hips.
    double Hips() const { return Clamp(1.75 * Hip / Shoulder, .6, 1.) * (1 - .12 * Load); }
};

// A boot on or over the ground. Pitch lifts the toes, and the heel below
// zero. Bend is how far the toes stay behind at the ball as the heel rises.
struct Boot
{
    Spot At;              // The ankle.
    double Yaw = 0, Pitch = 0, Bend = 0;
    bool Down = true;
};

// Where the ankle goes, from where it is on a flat boot, as the boot rolls
// over the heel, then the ball and at last the toe. Y ahead, Z up.
inline Spot Roll(const Body &B, double Pitch, double Bend)
{
    const double A = Rad(std::abs(Pitch)), C = std::cos(A), S = std::sin(A);
    if (Pitch >= 0)
        return {0, -B.Heel + B.Heel * C - B.Ankle * S, B.Heel * S + B.Ankle * C - B.Ankle};
    const double Over = Rad(std::max(0., -Pitch - Bend)), Tip = B.Toe - B.Ball;
    return {0, B.Toe - Tip * std::cos(Over) - B.Ball * C + B.Ankle * S,
            Tip * std::sin(Over) + B.Ball * S + B.Ankle * C - B.Ankle};
}
constexpr double ToesBend = 36;
inline double Bent(double Pitch) { return Clamp(-Pitch, 0, ToesBend); }

// A boot through its share of time on the ground, for a stride of this length.
inline double StancePitch(const Body &B, double Share, double Strike)
{
    if (Share < .13)
        return Strike * (1 - Ease(Share, 0, .13));
    return std::min(0., Person(Joint::Foot, Share * .61 / B.Stance())) * Ease(Share, .28, .42) * (1 - .12 * B.Load);
}

// Everything above the legs, for the moment in the stride.
struct Trunk
{
    double Sway = 0, Rise = 0, Surge = 0; // Of the hips, in centimeters.
    double HipYaw = 0, HipRoll = 0;       // A positive roll lifts the lead side.
    double ChestYaw = 0, ChestRoll = 0, Lean = 0;
};
inline double Bounce(const Body &B, double Stride) { return .018 * B.Leg() * std::pow(Stride / B.Stride(), 1.4); }
inline Trunk Carriage(const Body &B, double Cycles, double Stride, double Slope = 0)
{
    const double Long = Clamp(Stride / B.Stride(), .3, 1.25), Hips = B.Hips();
    Trunk T;
    // Over the foot that bears the weight, highest as the other passes it.
    T.Sway = .27 * B.Track() * Wave(Cycles - .30);
    T.Rise = Bounce(B, Stride) * Wave(2 * (Cycles - .31));
    T.Surge = .9 * Long * Wave(2 * (Cycles - .05));
    T.HipYaw = .5 * (Person(Joint::Turn, Cycles) - Person(Joint::Turn, Cycles + .5)) * Long * Hips;
    T.HipRoll = .5 * (Person(Joint::Drop, Cycles) - Person(Joint::Drop, Cycles + .5)) * Long * .72 * Hips;
    // The chest turns against the hips and stays level over them.
    T.ChestYaw = -(3.1 + 1.6 * (1 - Hips)) * Long * Wave(Cycles - .03) * (1 - .3 * B.Load);
    T.ChestRoll = -.22 * T.HipRoll;
    T.Lean = 3. + 2.6 * B.Load + .7 * Wave(2 * (Cycles - .12)) + 22. * Slope;
    return T;
}

// One arm. Swing is the upper arm ahead of the shoulder, Elbow its bend and
// Out how far it hangs from the side.
struct Limb
{
    double Swing, Elbow, Out;
};
// Busy is one for a hand that carries something it must not swing.
// Much is how much of a walk it is, from none to one.
// A light coat can have the same width at the belt as a heavy one.
// Bulk limits the sideways angle without changing the pendulum.
inline Limb Arm(const Body &B, double Cycles, bool Lead, double Much = 1, double Busy = 0, double Bulk = 0)
{
    // Against the leg on the same side. The forearm follows like a pendulum.
    const double At = Cycles - (Lead ? .5 : 0.);
    const double Free = (1 - .62 * Busy) * (1 - .22 * B.Load) * Much;
    return {-1. + 17. * Free * Wave(At - .02), 24. + 14. * Busy + 9.5 * Free * Wave(At - .09), 7. + .22 * B.Shoulder + 4. * std::max(B.Load, Bulk)};
}

// The height of the hips over the ground, that keeps the bearing leg nearly
// straight and still reaches the ground as the heel strikes.
inline constexpr double Landing = .26; // How far ahead of the hips a foot lands, in strides.
inline double Tall(const Body &B, double Stride, double Slope = 0)
{
    const double Up = Bounce(B, Stride), Strike = 20 * Clamp(Stride / B.Stride(), 0, 1);
    double High = 1e9;
    for (int I = 0; I <= 14; ++I)
    {
        const double Q = .43 * I / 14, Pitch = StancePitch(B, Q, Strike);
        const Spot Off = Roll(B, Pitch, Bent(Pitch));
        const double Ahead = (Landing - Q) * Stride + Off.Y;
        const double Leg = std::sqrt(std::max(0., B.Reach() * B.Reach() - Ahead * Ahead));
        High = std::min(High, B.Ankle + Off.Z + Leg + std::min(0., .8 * Slope * Ahead) - Up * Wave(2 * (Q - .31)));
    }
    return High - .6 * B.Load;
}

// The parts of a body do not move as one. In a movement of its own it starts at
// the hips and ends at the hands. A body that is moved starts where it was
// touched. Seconds after the part that is first.
enum class Part { Hips, Chest, Head, Hands };
inline double Late(Part P, Part First = Part::Hips)
{
    // The hands hang from the chest, .09 behind it. The rest is one spine.
    const auto Up = [](Part Q) { return Q == Part::Hips ? 0. : Q == Part::Head ? .10 : .06; };
    const double Arms = .09 * ((P == Part::Hands) != (First == Part::Hands));
    return std::abs(Up(P) - Up(First)) + Arms;
}
// Any track by its time, as this part of the body follows it.
template <class Track> auto After(const Track &What, double Time, Part P, Part First = Part::Hips) { return What(Time - Late(P, First)); }
// The same for something that is only known as it happens.
class Trail
{
  public:
    void Reset() { Count = 0; }
    void Note(double Time, double Value)
    {
        if (Count && (Time < At[(Count - 1) % Size].first || Time > At[(Count - 1) % Size].first + .5))
            Reset();
        if (!Count || Time > At[(Count - 1) % Size].first)
            At[Count++ % Size] = {Time, Value};
        else
            At[(Count - 1) % Size].second = Value;
    }
    double operator()(double Time) const
    {
        const int Oldest = std::max(0, Count - Size);
        for (int I = Count - 1; I > Oldest; --I)
        {
            const auto &New = At[I % Size], &Old = At[(I - 1) % Size];
            if (Time >= Old.first)
                return Mix(Old.second, New.second, Clamp((Time - Old.first) / std::max(1e-9, New.first - Old.first)));
        }
        return Count ? At[Oldest % Size].second : 0;
    }

  private:
    static constexpr int Size = 64; // Enough for the hands at 400 pictures a second.
    std::pair<double, double> At[Size];
    int Count = 0;
};

// Which leg carries somebody who stands and waits: 1 the lead leg, -1 the rear.
// Now and then, never on a beat, the weight goes over to the other one.
inline double Legs(double Time, unsigned Seed = 1)
{
    const auto Any = [Seed](long long N) {
        unsigned long long H = static_cast<unsigned long long>(N) * 0x9E3779B97F4A7C15ull + Seed * 0xD1B54A32D192ED03ull;
        H = (H ^ (H >> 30)) * 0xBF58476D1CE4E5B9ull;
        H = (H ^ (H >> 27)) * 0x94D049BB133111EBull;
        return double((H ^ (H >> 31)) >> 11) / 9007199254740992.;
    };
    constexpr double Usual = 11.5, Stray = 3.3, Takes = .9; // Every 8.2 to 14.8 seconds.
    const auto Start = [&](long long N) { return (N + .5) * Usual + Stray * (Any(N) - .5); };
    const auto Side = [&](long long N) { return ((N + Seed) & 1 ? 1. : -1.) * (.78 + .22 * Any(N + 7919)); };
    long long N = static_cast<long long>(std::floor(Time / Usual));
    if (Time < Start(N))
        --N;
    return Mix(Side(N - 1), Side(N), Ease(Time - Start(N), 0, Takes));
}

// How a body stands on one leg more than on the other. That hip rides up, the
// shoulders tip back over it, and the free knee stays soft.
struct Stand
{
    double Sway = 0, Ahead = 0, Rise = 0, HipRoll = 0, HipYaw = 0, ChestRoll = 0, ChestYaw = 0;
    double Heel = 0; // How far the free heel comes up, in degrees, when it is near enough.
};
inline double Straight(const Body &B, double Knee) // From hip to ankle.
{
    return std::sqrt(B.Thigh * B.Thigh + B.Calf * B.Calf + 2 * B.Thigh * B.Calf * std::cos(Rad(Knee)));
}
// The ordinary stand returns to the low fighting stance between legs.
// When both feet stay close together, keep enough height over them for
// soft knees. Fade that height out as Stood raises the supporting hip.
inline double GatheredRise(const Body &B, double Bear)
{
    const double Tall = B.Ankle + Straight(B, 22.);
    return std::max(0., Tall - B.Stand) * (1. - Ease(std::abs(Bear)));
}
// With both feet close and a short sword put away, the elbow trails
// the belt. Allow room for the guard until the sword hip has settled.
struct RestingArms
{
    double Trail, Out; // Swing back and open by this many degrees.
    double Lift;       // Rise of the free shoulder in cm.
};
inline RestingArms BesideBelt(double Bear)
{
    const double Free = Ease(Bear, .08, .94);
    const double Across = 1. - Ease(std::abs(Bear), .6, 1.);
    return {3.1 + .9 * Free, 1.85 * Across + .75 * Ease(-Bear, .25, .95) - 1.65 * Free, 1.6 * Free};
}
inline Stand Stood(const Body &B, double Hips, double Chest, const Spot Rest[2])
{
    Stand Out;
    if (Hips == 0 && Chest == 0)
        return Out;
    const double Much = std::min(1., std::abs(Hips));
    Out.Sway = Hips * std::min(.05 * B.Leg(), .45 * std::abs(Rest[Hips > 0].X));
    Out.Ahead = Much * .26 * (Rest[Hips > 0].Y - .5 * (Rest[0].Y + Rest[1].Y));
    Out.HipRoll = 4 * Hips;
    Out.HipYaw = -2.5 * Hips;
    Out.ChestRoll = -3 * Chest;
    Out.ChestYaw = 2 * Chest;
    Out.Heel = 15 * Ease(Much, .2, 1) * (1 - Ease((Rest[1].Y - Rest[0].Y) / B.Leg(), .24, .46));
    double High = 1e9;
    for (int S = 0; S < 2; ++S)
    {
        const bool Free = (S == 1) != (Hips > 0);
        const double Side = S ? 1 : -1, Leg = Straight(B, Free ? 24 : 10);
        const Spot Off = Free ? Roll(B, -Out.Heel, Bent(-Out.Heel)) : Spot();
        const double X = Out.Sway + Side * B.Hip - Rest[S].X, Y = Out.Ahead - Rest[S].Y - Off.Y;
        High = std::min(High, B.Ankle + Off.Z + std::sqrt(std::max(1., Leg * Leg - X * X - Y * Y)) - Side * B.Hip * std::sin(Rad(Out.HipRoll)));
    }
    Out.Rise = Ease(Much) * (High - B.Stand);
    return Out;
}

// Where the walker is or will be: the point on the ground under the body, and
// which way it faces.
struct Place
{
    Spot At;
    double Yaw = 0;
};
struct Moment
{
    double Dt = 0, Cycles = 0, Walk = 0;
    Place Now;
    Spot Rest[2];         // Each ankle on guard, from the point under the body.
    double Stride = 0;    // Zero for the body's own.
    double End = -1;      // The cycle at which the walk ends, if anyone knows.
    double Bear = 0, Ribs = 0; // Which leg carries while they stand, and what the chest has felt of it.
    std::function<Place(double)> Route;                  // The way ahead by cycles, if anyone knows.
    std::function<double(double, double, double)> Ground; // Its height near a point, if it isn't even.
};
struct Pose
{
    Boot Feet[2]; // Rear, then lead. In the world.
    double Bear = 0; // -1 over the rear leg, +1 over the lead, 0 evenly planted.
    Trunk Body;   // Already as much as the walk is.
    double Rise = 0, Ahead = 0; // Of the hips, from where they are on guard.
    double Nod = 0;             // Leans ahead to set off and back to stop, in degrees.
    double Look = 0;            // The head turns into a bend before the chest does.
};

// Something heavy on a spring. It comes late, goes a little too far and settles.
struct Heavy
{
    double At = 0, Rate = 0;
    double Follow(double To, double Dt, double Beats, double Damped)
    {
        const double W = 2 * Pi * Beats;
        for (double Left = Dt; Left > 1e-9; Left -= 1. / 240)
        {
            const double D = std::min(Left, 1. / 240);
            Rate += (W * W * (To - At) - 2 * Damped * W * Rate) * D;
            At += Rate * D;
        }
        return At;
    }
};

// Walks one hero. A boot that is down stays where it is until it lifts, and
// lifts and lands with the stride. It lands where the body will need it.
class Walker
{
  public:
    Pose Step(const Body &B, const Moment &M)
    {
        const double Whole = M.Stride > 0 ? M.Stride : B.Stride();
        // Somewhere else, or facing another way, nothing from before still counts.
        if (Flat(M.Now.At - Last.At) > .45 * Whole + 25 || std::abs(Around(M.Now.Yaw - Last.Yaw)) > 75)
            Known = false;
        Follow(M, Whole);
        const double Long = Clamp(Flat(Pace), .25 * Whole, 1.35 * Whole);
        const Spot Heading = Turned({0, 1, 0}, M.Now.Yaw);
        const double Slope = Flat(Pace) > 1 ? Clamp((Pace.X * Heading.X + Pace.Y * Heading.Y) / Flat(Pace), -1, 1) * Pace.Z / Flat(Pace) : 0;
        if (Known && Settled && std::abs(M.Cycles - Cycles) > .3 && Flat(M.Now.At - Last.At) < 30)
        {
            // Another walk begins where the last one ended.
            for (int S = 0; S < 2; ++S)
                Side_[S].Count = std::floor(M.Cycles + Offset(S)) - Offset(S);
            Cycles = M.Cycles;
        }
        const bool Jump = !Known || std::abs(M.Cycles - Cycles) > .3;
        if (Jump)
            Begin(B, M, Long);
        else if (M.Walk <= 0 && !Moving)
            Carry(M);
        Known = true;
        Fading = M.Walk < Walk - 1e-6 ? true : M.Walk > Walk + 1e-6 ? false : Fading && M.Walk < 1;

        Pose Out;
        const double W = Clamp(M.Walk);
        Out.Body = Carriage(B, M.Cycles, Long, Slope);
        Sense(M, Jump);
        for (double *Part : {&Out.Body.Sway, &Out.Body.Rise, &Out.Body.Surge, &Out.Body.HipYaw, &Out.Body.HipRoll,
                             &Out.Body.ChestYaw, &Out.Body.ChestRoll})
            *Part *= W;
        // The weight goes over the leg that stays before the other can lift.
        // Count switches to the next landing at lift-off. Keep the same
        // supporting side until the first weight transfer has finished.
        if (Jump || Settled)
            Support = Side_[1].Count > Side_[0].Count ? 1 : -1;
        if (!Fading)
            Out.Body.Sway += Support * .34 * std::abs(M.Rest[1].X) * Ease(W, 0, .55) * (1 - Ease(W, .65, 1));
        Out.Bear = Clamp(M.Bear, -1., 1.) * (1 - W);
        const Gait::Stand On = Stood(B, Out.Bear, M.Ribs * (1 - W), M.Rest);
        Out.Body.Sway += On.Sway;
        Out.Body.HipRoll += On.HipRoll;
        Out.Body.HipYaw += On.HipYaw;
        Out.Body.ChestRoll += On.ChestRoll;
        Out.Body.ChestYaw += On.ChestYaw;
        Out.Body.HipRoll += .4 * Bank.At;
        Out.Body.ChestRoll += Bank.At;
        Out.Nod = Nod.At;
        Out.Look = Look.At;
        Out.Ahead = W * (Lead(B, M, Whole) + Out.Body.Surge) + Run.At + On.Ahead;
        for (int S = 0; S < 2; ++S)
            Advance(B, M, S, Long, Slope);
        for (int S = 0; S < 2; ++S)
        {
            // The free heel comes up and goes down in its own time.
            const double Wish = First && (S == 1) != (M.Bear > 0) ? On.Heel : 0;
            Heels[S] = Jump ? Wish : Heels[S] + Clamp(Wish - Heels[S], -70 * M.Dt, 70 * M.Dt);
            Out.Feet[S] = Shape(B, M, S, Long, Heels[S]);
        }

        // Hold the hips where both planted boots can be reached, and let the
        // heel behind come up for the rest.
        const double Wish = Mix(B.Stand, Tall(B, Long, Slope) + Out.Body.Rise / std::max(W, 1e-6), W) + On.Rise;
        double Room = 0;
        Spot Hip[2];
        for (int S = 0; S < 2; ++S)
        {
            const double Side = S ? 1 : -1;
            Hip[S] = M.Now.At + Turned({Out.Body.Sway + Side * B.Hip, Out.Ahead + Side * B.Hip * std::sin(Rad(Out.Body.HipYaw)), Wish}, M.Now.Yaw);
            Hip[S].Z += Side * B.Hip * std::sin(Rad(Out.Body.HipRoll));
            if (!Side_[S].Up)
                Room = std::max(Room, Hip[S].Z - Highest(B, S, Hip[S], Out.Feet[S]));
            else if (!Side_[S].Settling)
                // Sink in good time for a boot that is about to land lower or further away.
                Room = std::max(Room, Short(B, M, S, Whole, Long, Slope) * Ease(Side_[S].Way, .2, .97));
        }
        Dip = std::max(Room, Dip * std::exp(-M.Dt / .07));
        Out.Rise = Wish - Dip - B.Stand;
        for (int S = 0; S < 2; ++S)
        {
            Hip[S].Z -= Dip;
            if (!Side_[S].Up)
                Raise(B, S, Hip[S], Out.Feet[S]);
        }
        for (int S = 0; S < 2; ++S)
        {
            Side_[S].Seen = Out.Feet[S];
            Moving = Moving || Side_[S].Up;
        }
        Last = M.Now;
        Cycles = M.Cycles;
        Walk = M.Walk;
        Settled = M.Walk <= 0 && !Side_[0].Up && !Side_[1].Up;
        First = First || Settled;
        if (Settled)
            Moving = Off(M, 0) || Off(M, 1);
        return Out;
    }
    // The body still settles for a moment after the walk has ended.
    Pose Rest(double Dt)
    {
        Pose Out;
        Out.Nod = Nod.Follow(0, Dt, 1.5, .62);
        Out.Look = Look.Follow(0, Dt, 1.6, .9);
        Out.Ahead = Run.Follow(0, Dt, 1.3, .5);
        Out.Body = Trunk();
        Out.Body.ChestRoll = Bank.Follow(0, Dt, 1.2, .8);
        Speed = -1;
        return Out;
    }
    void Forget() { Known = false; Swap = 0; First = true; }
    // The leg that carries stays, and the free one takes the first step. Adds to
    // the cycles of a walk what that needs. The first strides are a little short
    // and quick until it has caught up, so that a walk ends where it always did.
    double Swapped(double Raw, double Much, double Bear, const Spot Rest[2], double Leg)
    {
        if (Much <= 0 && (Settled || !Known))
        {
            // On guard the rear foot is so far behind that it always goes first.
            const bool Near = Rest[1].Y - Rest[0].Y < .36 * Leg, Rear = Bear > 0;
            const double Share = Raw - std::floor(Raw);
            Swap = 0;
            if (Near && std::abs(Bear) > .4 && (Share < .5) != Rear)
            {
                const double Start = Rear ? 1. : .72;
                Swap = Start - Share;
                if (Swap < 0)
                    Swap += 1;
            }
            Set = Raw;
        }
        return Swap <= 0 ? 0 : Mix(Swap, std::ceil(Swap - 1e-9), Ease(Raw - Set, .3, 1.9));
    }
    // Somebody else has placed the boots, as in a fight. Walk on from there.
    void Hold(const Place &Now, const Spot Ankles[2], const double Yaws[2])
    {
        for (int S = 0; S < 2; ++S)
        {
            Side_[S] = Foot();
            Side_[S].Plant = Ankles[S];
            Side_[S].Yaw = Yaws[S];
            Side_[S].Seen.At = Ankles[S];
            Side_[S].Seen.Yaw = Yaws[S];
        }
        Last = Now;
        Known = Settled = First = true;
        Moving = Fading = false;
        Walk = Dip = Swap = 0;
    }

  private:
    struct Foot
    {
        Spot Plant;          // The ankle over a flat boot that is or was down.
        double Yaw = 0, Tilt = 0, Strike = 0;
        double Since = 9;    // Seconds on the ground.
        double Count = 0;    // The cycle on which it landed, or is going to land.
        double Shift = 0;    // How far it moved to find an even place.
        double Lift = 0;     // The cycle on which it left the ground.
        double Down = 0;     // The cycle on which it comes back.
        double Way = 0;      // How far through the swing it is.
        bool Up = false, Settling = false;
        Boot Left, Seen;     // As it left the ground, and as last drawn.
    } Side_[2];
    Place Last;
    Spot Pace;
    double Turning = 0, Cycles = 0, Walk = 0, Dip = 0;
    Heavy Nod, Bank, Look, Run;
    double Swap = 0, Set = 0, Heels[2] = {0, 0};
    bool First = true; // Nobody has stepped yet.
    double Support = 0;
    double Speed = -1; // In centimeters a second, or below zero before anyone knows.
    bool Known = false, Moving = false, Fading = false, Settled = false;

    static double Offset(int S) { return S ? 0. : .5; }
    // What the body feels: it lags behind a start, runs on into a stop and
    // leans into a bend, by a part of what would keep it in balance.
    void Sense(const Moment &M, bool Jump)
    {
        if (Jump)
        {
            Nod = Bank = Look = Run = Heavy();
            Speed = -1;
        }
        if (Jump || M.Dt <= 1e-6)
            return;
        const double Now = Flat(M.Now.At - Last.At) / M.Dt;
        const double Push = Speed < 0 ? 0 : (Now - Speed) / M.Dt, Turn = Clamp(Around(M.Now.Yaw - Last.Yaw) / M.Dt, -200, 200);
        Speed = Now;
        Nod.Follow(Clamp(.03 * Push, -5, 5), M.Dt, 1.5, .62);
        Run.Follow(Clamp(-.022 * Push, 0, 4), M.Dt, 1.3, .5);
        Bank.Follow(Clamp(.6 * std::atan(Now * Rad(Turn) / 981) * 180 / Pi, -5, 5), M.Dt, 1.2, .8);
        Look.Follow(Clamp(.24 * Turn, -22, 22), M.Dt, 1.6, .9);
    }
    // The hips go a little ahead of the point between the boots, so that the
    // last step of a walk lands in the stance that a fight begins from.
    static double Lead(const Body &, const Moment &M, double Whole) { return Clamp((.5 - Landing) * Whole + M.Rest[0].Y, 0, .06 * Whole); }

    void Follow(const Moment &M, double Whole)
    {
        const double Gone = M.Cycles - Cycles;
        const Spot Even = Turned({0, Whole, 0}, M.Now.Yaw);
        if (!Known || std::abs(Gone) > .3)
        {
            Pace = Even;
            Turning = 0;
        }
        else if (Gone > 1e-5)
        {
            const Spot Seen = (M.Now.At - Last.At) * (1 / Gone);
            const double Keep = std::exp(-Gone / .06);
            Pace = Flat(Seen) < 2 * Whole ? Mix(Seen, Pace, Keep) : Pace;
            Turning = Mix(Clamp(Around(M.Now.Yaw - Last.Yaw) / Gone, -400, 400), Turning, Keep);
        }
    }
    Place Then(const Moment &M, double At) const
    {
        if (M.Route)
            return M.Route(At);
        const double Left = Clamp(At - M.Cycles, -1, 1);
        // Follow a bend rather than leave it on the tangent.
        const Spot Way = Turned(Pace, .5 * Turning * Left);
        return {M.Now.At + Way * Left, M.Now.Yaw + Turning * Left};
    }
    double Height(const Moment &M, const Spot &P) const { return M.Ground ? M.Ground(P.X, P.Y, P.Z) : P.Z; }

    // Where a boot comes down on this cycle, and how.
    Foot Land(const Body &B, const Moment &M, int S, double Count, double Long, double Slope, double Guard, double Before = 0) const
    {
        const double Side = S ? 1 : -1, Whole = M.Stride > 0 ? M.Stride : B.Stride();
        const Place Body = Then(M, Count);
        Foot F;
        F.Count = Count;
        const Spot Own{Side * B.Track(), Landing * Long + Lead(B, M, Whole), 0};
        Spot At = Body.At + Turned(Own, Body.Yaw);
        F.Yaw = Body.Yaw - Side * 5;
        At.Z += Slope * Own.Y;
        double Strike = 21 * Clamp(1.3 * Long / Whole - .3) * Clamp(1 - 3 * std::abs(Slope));
        if (Guard > 0)
        {
            const Place Stop = Then(M, M.End >= 0 ? M.End : std::ceil(Count - 1e-6));
            const Spot Stand = Stop.At + Turned({M.Rest[S].X, M.Rest[S].Y, 0}, Stop.Yaw);
            At = Mix(At, Stand, Guard);
            F.Yaw += Around(Stop.Yaw - F.Yaw) * Guard;
            Strike *= 1 - .6 * Guard;
        }
        F.Tilt = Slope;
        if (M.Ground)
        {
            // Put the whole boot on one stair, or along the slope.
            const Spot Ahead = Turned({0, 1, 0}, F.Yaw);
            double Best = 0, Least = 1e9;
            for (double Try : {Before, 0., 5., -5., 10., -10., 16., -16., 23., -23., 31., -31.})
            {
                const double Fore = Height(M, At + Ahead * (Try + B.Toe)), Mid = Height(M, At + Ahead * (Try + 2)), Aft = Height(M, At + Ahead * (Try - B.Heel - 2));
                const double Uneven = std::abs((Fore - Mid) / (B.Toe - 2) - (Mid - Aft) / (B.Heel + 4)) * 100 + .1 * std::abs(Try);
                if (Uneven < Least)
                    Least = Uneven, Best = Try;
                if (Uneven < 5)
                    break;
            }
            At = At + Ahead * Best;
            F.Shift = Best;
            F.Tilt = Clamp((Height(M, At + Ahead * B.Ball) - Height(M, At - Ahead * B.Heel)) / (B.Ball + B.Heel), -.4, .4);
            At.Z = Height(M, At);
            if (std::abs(Slope) > .1 && std::abs(F.Tilt) < .05)
                Strike *= .25; // Stairs are met with a flat boot.
        }
        F.Plant = At;
        F.Strike = Strike;
        return F;
    }
    double Guarded(const Moment &M, double Count) const
    {
        if (M.End >= 0)
            return Count > M.End - .75 ? 1 : 0;
        return Fading ? Ease(1 - M.Walk, 0, .8) : 0;
    }
    void LiftAtStance(const Body &B, Foot &F) const
    {
        F.Lift = F.Count + B.Stance();
        const double Pitch = StancePitch(B, B.Stance(), 0);
        F.Left = Flatten(B, F, Pitch, Bent(Pitch));
    }
    void Begin(const Body &B, const Moment &M, double Long)
    {
        Moving = false;
        First = M.Walk <= 0;
        Dip = 0;
        const double Slope = Flat(Pace) > 1 ? Pace.Z / Flat(Pace) : 0;
        for (int S = 0; S < 2; ++S)
        {
            Foot &F = Side_[S];
            if (M.Walk <= 0)
            {
                F = Foot();
                Stand(M, S, F);
                F.Count = std::floor(M.Cycles + Offset(S)) - Offset(S);
                continue;
            }
            const double Count = std::floor(M.Cycles + Offset(S)) - Offset(S), Share = M.Cycles - Count;
            F = Land(B, M, S, Count, Long, Slope, Guarded(M, Count));
            if (Share > B.Stance())
            {
                F.Up = true;
                LiftAtStance(B, F);
                F.Count = Count + 1;
                F.Way = (Share - B.Stance()) / (1 - B.Stance());
            }
        }
    }
    static void Stand(const Moment &M, int S, Foot &F)
    {
        F.Plant = M.Now.At + Turned({M.Rest[S].X, M.Rest[S].Y, 0}, M.Now.Yaw);
        if (M.Ground)
            F.Plant.Z = M.Ground(F.Plant.X, F.Plant.Y, F.Plant.Z);
        F.Yaw = M.Now.Yaw;
        F.Tilt = F.Strike = 0;
    }
    // Whatever moves a hero who doesn't walk takes the boots along.
    void Carry(const Moment &M)
    {
        const Spot Gone = M.Now.At - Last.At;
        if (std::abs(Gone.X) + std::abs(Gone.Y) + std::abs(Gone.Z) > 0)
            for (Foot &F : Side_)
                F.Plant = F.Plant + Gone;
    }
    // Too far from the stance to stay there.
    bool Off(const Moment &M, int S) const
    {
        Foot Home;
        Stand(M, S, Home);
        const double Far = Flat(Home.Plant - Side_[S].Plant), Twist = std::abs(Around(Home.Yaw - Side_[S].Yaw));
        const bool Quiet = std::abs(Around(M.Now.Yaw - Last.Yaw)) < .02;
        return Far > (Quiet ? 12 : 17) || Twist > (Quiet ? 13 : 24);
    }
    Boot Flatten(const Body &B, const Foot &F, double Pitch, double Bend) const
    {
        // The slope of the ground turns the whole boot about the ankle's foot.
        const double A = std::atan(F.Tilt), C = std::cos(A), S = std::sin(A);
        const Spot R = Roll(B, Pitch, Bend);
        const double Y = R.Y, Z = R.Z + B.Ankle;
        Boot Out;
        Out.At = F.Plant + Turned({0, Y * C - Z * S, Y * S + Z * C}, F.Yaw);
        Out.Yaw = F.Yaw;
        Out.Pitch = Pitch + A * 180 / Pi;
        Out.Bend = Bend;
        return Out;
    }
    void Advance(const Body &B, const Moment &M, int S, double Long, double Slope)
    {
        Foot &F = Side_[S];
        const Foot &Other = Side_[1 - S];
        F.Since += M.Dt;
        if (!F.Up)
        {
            const double Share = M.Cycles - F.Count;
            // Leave early rather than overstretch, as when setting off.
            const Spot Back = Turned(F.Plant - M.Now.At, -M.Now.Yaw);
            const double Limit = (B.Stance() - Landing + .035) * Long;
            const bool Late = Share > .3 && Lead(B, M, M.Stride > 0 ? M.Stride : B.Stride()) * M.Walk - Back.Y > Limit;
            const bool Ends = M.End >= 0 && F.Count > M.End - .75;
            if (M.Walk > (First ? .3 : 0) && !Ends && !Other.Up && (Share >= B.Stance() || Late))
            {
                First = false;
                F.Up = true;
                F.Settling = false;
                // In a steady level walk the toe leaves between samples. Use
                // that instant, as at a cut. Freezing the previous ankle for
                // a frame straightens one knee more than the other at 30 Hz.
                if (M.Ground && M.Walk == 1 && Slope == 0 && F.Tilt == 0 && Cycles < F.Count + B.Stance() && Share >= B.Stance())
                    LiftAtStance(B, F);
                else
                {
                    F.Lift = M.Cycles;
                    F.Left = F.Seen;
                }
                F.Count = std::floor(M.Cycles + Offset(S) + 1e-9) + 1 - Offset(S);
                F.Way = 0;
            }
            else if (M.Walk <= 0 && !Other.Up && Off(M, S) && F.Since > .05)
            {
                F.Up = F.Settling = true;
                F.Left = F.Seen;
                F.Way = 0;
            }
        }
        if (!F.Up)
            return;
        Foot Next;
        if (F.Settling || M.Walk <= 0)
        {
            // A small step back into the stance, in its own time.
            F.Settling = true;
            Stand(M, S, Next);
            Next.Count = std::floor(M.Cycles + Offset(S)) - Offset(S);
            F.Way = std::min(1., F.Way + M.Dt / .34);
        }
        else
        {
            const double Guard = Guarded(M, F.Count);
            Next = Land(B, M, S, F.Count, Long, Slope, Guard, F.Shift);
            // The last step is down before the weight has come to rest on it.
            const bool Final = std::abs(F.Count - std::ceil(F.Count - 1e-6)) < .1;
            F.Down = F.Count - (Final ? .13 * Guard : 0);
            F.Way = std::max(F.Way, Clamp((M.Cycles - F.Lift) / std::max(.05, F.Down - F.Lift)));
        }
        F.Plant = Next.Plant;
        F.Yaw = Next.Yaw;
        F.Tilt = Next.Tilt;
        F.Strike = Next.Strike;
        F.Shift = Next.Shift;
        F.Count = Next.Count;
        if (F.Way >= 1)
        {
            F.Up = F.Settling = false;
            F.Since = 0;
        }
    }
    // The lowest point of a boot under its ankle.
    static double Depth(const Body &B, double Pitch, double Bend)
    {
        const double A = Rad(Pitch), C = std::cos(A), S = std::sin(A);
        const double Heel = -B.Heel * S - B.Ankle * C, Ball = B.Ball * S - B.Ankle * C;
        return -std::min({Heel, Ball, Ball + (B.Toe - B.Ball) * std::sin(Rad(Pitch + Bend))});
    }
    Boot Shape(const Body &B, const Moment &M, int S, double Long, double Heel) const
    {
        const Foot &F = Side_[S];
        if (!F.Up)
        {
            const double Share = std::max(0., M.Cycles - F.Count);
            // The boot comes down flat in time even when the walk stops on it.
            const double Early = Share < .13 ? 1 - Ease(F.Since, 0, .16) : 1;
            const double Pitch = Share < .13 ? std::min(StancePitch(B, Share, F.Strike), F.Strike * Early)
                                             : StancePitch(B, Share, 0) * Clamp(M.Walk) * Clamp(Long / B.Stride());
            if (Heel > 0)
                return Flatten(B, F, std::min(Pitch, 0.) - Heel, Bent(std::min(Pitch, 0.) - Heel));
            return Flatten(B, F, Pitch, Bent(Pitch));
        }
        const double U = F.Way, Small = F.Settling ? 1 : Clamp(1 - Long / B.Stride());
        const Boot To = Flatten(B, F, F.Strike, 0);
        Boot Out;
        Out.Down = false;
        Out.Yaw = F.Left.Yaw + Around(F.Yaw - F.Left.Yaw) * Ease(U, .05, .85);
        // The toes leave last, then the boot swings level and lifts for the heel.
        const double Swing = Person(Joint::Foot, .61 + .37 * U) * (1 - .15 * B.Load) * (1 - .75 * Small);
        const double Tilt = std::atan(F.Tilt) * 180 / Pi;
        Out.Pitch = Mix(Mix(F.Left.Pitch, Swing, Ease(U, 0, .3)), To.Pitch, Ease(U, .62, .97));
        if (!F.Settling)
            Out.Pitch += Tilt * Ease(U, .1, .5) * (1 - Ease(U, .62, .97));
        Out.Bend = F.Left.Bend * (1 - Ease(U, 0, .3));
        // Smooth at both ends, a little sooner than halfway, past the other boot.
        const double Go = Ease(U, -.06, 1.02);
        const double From = Ease(0, -.06, 1.02), Till = Ease(1, -.06, 1.02), Along = (Go - From) / (Till - From);
        Out.At = Mix(F.Left.At, To.At, Along);
        const double Pass = (S ? 1 : -1) * std::sin(Pi * U) * (.16 * B.Half + (F.Settling ? 0 : .5));
        Out.At = Out.At + Turned({Pass, 0, 0}, Out.Yaw);
        // Clear the ground by a little, whatever the boot does.
        const std::pair<double, double> Sole{F.Left.At.Z - Depth(B, F.Left.Pitch, F.Left.Bend), To.At.Z - Depth(B, To.Pitch, 0)};
        const double Under = Mix(Sole.first, Sole.second, Along);
        double Arch = std::sin(Pi * std::pow(U, .8)) * (2.6 + 1.6 * Small);
        if (M.Ground)
        {
            // Over the edge of every stair on the way, in one even arc.
            double Need = 0;
            for (double T = .06; T < .97; T += .06)
            {
                const double Gone = (Ease(T, -.06, 1.02) - From) / (Till - From);
                const Spot On = Mix(F.Left.At, To.At, Gone), Fore = Turned({0, B.Toe + 2, 0}, Out.Yaw), Aft = Turned({0, -B.Heel, 0}, Out.Yaw);
                const double Edge = std::max({Height(M, On + Fore) - F.Tilt * B.Toe, Height(M, On), Height(M, On + Aft) + F.Tilt * B.Heel});
                Need = std::max(Need, (Edge + 2 - Mix(Sole.first, Sole.second, Gone)) / std::max(.45, std::sin(Pi * std::pow(T, .7))));
            }
            Arch = std::max(Arch, Need * std::sin(Pi * std::pow(U, .7)));
        }
        Out.At.Z = Under + Arch + Depth(B, Out.Pitch, Out.Bend);
        return Out;
    }
    double Short(const Body &B, const Moment &M, int S, double Whole, double Long, double Slope) const
    {
        const Foot &F = Side_[S];
        const Place There = Then(M, F.Down);
        const double Walks = Clamp(M.Walk), Side = S ? 1 : -1;
        const double High = Mix(B.Stand, Tall(B, Long, Slope) + Bounce(B, Long) * Wave(2 * (F.Down - F.Count - .31)), Walks);
        const Spot Hip = There.At + Turned({Side * B.Hip, Walks * Lead(B, M, Whole), High}, There.Yaw);
        return Hip.Z - Over(B, Hip, Flatten(B, F, F.Strike, 0).At);
    }
    static double Over(const Body &B, const Spot &Hip, const Spot &Ankle)
    {
        const double Far = Flat(Ankle - Hip);
        return Ankle.Z + std::sqrt(std::max(0., B.Reach() * B.Reach() - Far * Far));
    }
    bool Behind(int S, const Spot &Hip) const { return Turned(Hip - Side_[S].Plant, -Side_[S].Yaw).Y > 4; }
    double Highest(const Body &B, int S, const Spot &Hip, const Boot &Now) const
    {
        double High = Over(B, Hip, Now.At);
        if (!Side_[S].Up && Behind(S, Hip))
            for (double Pitch = -8; Pitch >= -60; Pitch -= 8)
                High = std::max(High, Over(B, Hip, Flatten(B, Side_[S], Pitch, Bent(Pitch)).At));
        return High;
    }
    void Raise(const Body &B, int S, const Spot &Hip, Boot &Now) const
    {
        if (!Behind(S, Hip) || Over(B, Hip, Now.At) >= Hip.Z)
            return;
        double Less = std::min(0., Now.Pitch - std::atan(Side_[S].Tilt) * 180 / Pi), More = -64;
        for (int I = 0; I < 12; ++I)
        {
            const double Half = .5 * (Less + More);
            (Over(B, Hip, Flatten(B, Side_[S], Half, Bent(Half)).At) >= Hip.Z ? More : Less) = Half;
        }
        Now = Flatten(B, Side_[S], More, Bent(More));
    }
};
} // namespace Gait

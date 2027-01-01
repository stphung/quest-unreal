#pragma once

#include <algorithm>
#include <cmath>

// How one arm bends, in plain C++ without Unreal, so that Tools/check_anatomy.py
// can swing it through its whole range on any computer. Centimeters and radians,
// in the space of the chest. X is to the hero's left, Y ahead and Z up.
//
// A turn "from the way an arm hangs to the way it points now" has no answer when
// the arm points straight up, and spins wildly close to it. So every direction
// here is reached from the middle of the arm's range instead. The one direction
// without an answer then points back into the body, where no elbow ever goes.
namespace Anatomy
{
constexpr double Pi = 3.14159265358979323846;

struct Vec
{
    double X = 0, Y = 0, Z = 0;
    Vec operator+(const Vec &B) const { return {X + B.X, Y + B.Y, Z + B.Z}; }
    Vec operator-(const Vec &B) const { return {X - B.X, Y - B.Y, Z - B.Z}; }
    Vec operator*(double K) const { return {X * K, Y * K, Z * K}; }
};
inline double Dot(const Vec &A, const Vec &B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
inline Vec Cross(const Vec &A, const Vec &B)
{
    return {A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X};
}
inline double Length(const Vec &A) { return std::sqrt(Dot(A, A)); }
inline Vec Unit(const Vec &A) { return A * (1. / std::max(Length(A), 1e-12)); }
inline double Between(const Vec &A, const Vec &B)
{
    return std::atan2(Length(Cross(A, B)), Dot(A, B));
}
inline double Ease(double From, double To, double X)
{
    const double T = std::clamp((X - From) / (To - From), 0., 1.);
    return T * T * (3. - 2. * T);
}

struct Turn
{
    double X = 0, Y = 0, Z = 0, W = 1;
    Turn operator*(const Turn &B) const
    {
        return {W * B.X + X * B.W + Y * B.Z - Z * B.Y, W * B.Y - X * B.Z + Y * B.W + Z * B.X,
                W * B.Z + X * B.Y - Y * B.X + Z * B.W, W * B.W - X * B.X - Y * B.Y - Z * B.Z};
    }
    Turn Back() const { return {-X, -Y, -Z, W}; }
    Vec operator()(const Vec &V) const
    {
        const Vec Q{X, Y, Z};
        return V + Cross(Q, Cross(Q, V) + V * W) * 2.;
    }
    double Angle() const { return 2. * std::atan2(std::sqrt(X * X + Y * Y + Z * Z), std::abs(W)); }
};
inline Turn About(const Vec &Axis, double Angle)
{
    const Vec A = Unit(Axis) * std::sin(Angle * .5);
    return {A.X, A.Y, A.Z, std::cos(Angle * .5)};
}
// A share of the shortest turn from one direction to another.
inline Turn Toward(const Vec &From, const Vec &To, double Share = 1.)
{
    return About(Cross(From, To), Between(From, To) * Share);
}
// The turn that carries one pair of upright directions onto another.
inline Turn Carry(const Vec &A, const Vec &B, const Vec &C, const Vec &D)
{
    const Turn First = Toward(A, C);
    const Vec Now = First(B);
    return About(C, std::atan2(Dot(Cross(Now, D), Unit(C)), Dot(Now, D))) * First;
}

// The middle of the range of the upper arm: ahead, outward and a little down.
inline Vec Centre(double Side) { return Unit({.5 * Side, .7, -.5}); }
constexpr Vec Down{0, 0, -1};

// What a part turns by when the arm swings from one direction to another and
// the part follows a share of it. One follows the arm without twisting on it.
inline Turn Follow(const Vec &Rest, const Vec &Now, double Side, double Share)
{
    const Vec C = Centre(Side);
    return Toward(C, Now, Share) * Toward(C, Rest, Share).Back();
}

// How far the arm is raised from hanging, in degrees.
inline double Raised(const Vec &Upper) { return Between(Down, Upper) * 180. / Pi; }

// The shoulder blade carries a third of every raise, and the arm two. A plate
// that hangs from the collar goes with the shoulder blade and never with the
// roll of the arm. The lowest lame is strapped round the arm and slides a little.
constexpr double Yield = 1. / 3., Strapped = 5. / 6.;
inline Turn Lame(const Vec &Upper, double Side, double Low)
{
    return Follow(Down, Upper, Side, Yield + (Strapped - Yield) * Low);
}

// Where the tip of the collarbone goes, about its root at the breastbone. It
// lifts and swings back as the arm comes up, and forward into a long or a
// crossing reach. A hand that goes high and far takes it along, up beside the
// ear, instead of leaving it behind. Reach is the way from the socket to the hand.
inline Vec Collar(const Vec &Bone, const Vec &Reach, double Full, const Vec &Upper, double Side)
{
    const double Up = Ease(30, 130, Raised(Upper)), Way = std::max(1., Length(Reach));
    const double Long = Ease(.85, 1.02, Way / Full), Ahead = std::max(0., Reach.Y / Way);
    const double Past = Ease(1., 1.3, Way / Full) * Ahead;
    const double High = Ease(.4, 1.1, Way / Full) * std::max(0., Reach.Z / Way);
    const double Over = Ease(0, .6, -Reach.X * Side / Full) * Ease(0, .3, Reach.Y / Full);
    const double Lift = 9. * Up + 14. * High + 4. * Past, Back = 16. * Up * (1. - .5 * High) * (1. - Long * Ahead) - 14. * Long * Ahead - 12. * Past - 12. * Over;
    const Vec Out{Side, 0, 0};
    return About(Cross(Out, {0, -1, 0}), Back * Pi / 180.)(About(Cross(Out, {0, 0, 1}), Lift * Pi / 180.)(Bone));
}

// Where the elbow goes, seen from the line between shoulder and hand. It hangs
// down and out with the hand ahead, points back with the hand at the hip and
// points ahead with the hand overhead, and never has to change its mind.
inline Vec ElbowSide(const Vec &Reach, double Side, double Out)
{
    const Vec Ahead = Unit({0, 1, .1});
    const Vec Hangs{(.5 + .72 * Out) * Side, 0, -1};
    return Toward(Ahead, Reach)(Unit(Hangs - Ahead * Dot(Hangs, Ahead)));
}

// The joints in the pose that the skin and the gear were made in.
struct Rest
{
    Vec Shoulder, Elbow, Hand;
    double Side = 1; // One on the left and minus one on the right.
    Vec Heel;        // From the fist to its wrist. Both rest with the thumb up.
    Vec Wrist;       // The same for a hand that bends there. Zero bends in the fist.
    // The margin keeps the elbow bent as an arm reaches its full span.
    // A resting arm with no load can hang closer to straight.
    double Reserve = 1.6;
    bool FitElbow = false; // A fitted two-handed grip can pivot at the elbow to spare the wrist.
    double Upper() const { return Length(Elbow - Shoulder); }
    double Lower() const { return Length(Hand - Elbow); }
    // The bone that is left when the hand takes its own part of that length.
    double Fore() const { return std::max(1., Lower() - Length(Wrist)); }
};

struct Pose
{
    Vec Elbow, Hand, Wrist;         // The arm ends at the wrist. The fist may lie beyond it.
    Vec Upper, Lower, Hinge;        // Along both bones, and the axis of the elbow.
    Turn UpperTurn, LowerTurn;      // Of each bone since the rest pose.
    double Bend = 0;                // Between both bones. Zero is a straight arm.
    double Twist = 0;               // Of the upper arm at the elbow. The shoulder end has none.
    double Roll = 0;                // Of the wrist about the forearm. Zero has the thumb on the side of the shoulder.
};

inline Pose Solve(const Rest &Of, const Vec &Shoulder, const Vec &Target, double Out, double Pivot = 0.)
{
    const double L1 = Of.Upper(), L2 = Of.Fore();
    Pose P;
    const Vec Way = Unit(Target - Shoulder);
    const double D = std::clamp(Length(Target - Shoulder), std::abs(L1 - L2) + 1., L1 + L2 - Of.Reserve);
    const double Along = (L1 * L1 - L2 * L2 + D * D) / (2 * D);
    Vec Aside = ElbowSide(Way, Of.Side, Out);
    if (Pivot != 0.)
        Aside = About(Way, Pivot)(Aside);
    P.Elbow = Shoulder + Way * Along + Aside * std::sqrt(std::max(0., L1 * L1 - Along * Along));
    P.Hand = P.Wrist = Shoulder + Way * D;
    P.Upper = Unit(P.Elbow - Shoulder);
    P.Lower = Unit(P.Hand - P.Elbow);
    P.Hinge = Unit(Cross(Aside, Way));
    P.Bend = Between(P.Upper, P.Lower);
    const Vec U = Unit(Of.Elbow - Of.Shoulder), V = Unit(Of.Hand - Of.Elbow), N = Unit(Cross(U, V));
    // Both bones turn about one hinge, so the sleeve is never wrung there.
    P.UpperTurn = Carry(U, N, P.Upper, P.Hinge);
    P.LowerTurn = Carry(V, N, P.Lower, P.Hinge);
    const Turn Left = Follow(U, P.Upper, Of.Side, 1.).Back() * P.UpperTurn;
    P.Twist = std::remainder(2. * std::atan2(Dot({Left.X, Left.Y, Left.Z}, U), Left.W), 2. * Pi);
    return P;
}

// How far one direction is turned from another about an axis.
inline double Round(const Vec &Axis, const Vec &From, const Vec &To)
{
    const Vec A = From - Axis * Dot(Axis, From), B = To - Axis * Dot(Axis, To);
    return std::atan2(Dot(Cross(A, B), Axis), Dot(A, B));
}

// How far a wrist bends each way, in degrees: to the palm, to the back of the
// hand, to the thumb and to the little finger. It can't twist at all.
constexpr double ToPalm = 60, ToBack = 65, ToThumb = 20, ToLittle = 40;

// How much of its range a wrist uses. One is all of it. The fingers and the
// thumb say how the hand is held.
inline double Strain(const Pose &P, const Vec &Fingers, const Vec &Thumb, double Side)
{
    const Vec Bent = Fingers - P.Lower * Dot(P.Lower, Fingers);
    const Vec Up = Toward(Fingers, P.Lower)(Unit(Thumb - Fingers * Dot(Fingers, Thumb)));
    const double Angle = Between(P.Lower, Fingers) * 180. / Pi / std::max(Length(Bent), 1e-9);
    const double Palm = Dot(Bent, Cross(P.Lower, Up)) * -Side * Angle, Edge = Dot(Bent, Up) * Angle;
    return std::hypot(Palm / (Palm > 0 ? ToPalm : ToBack), Edge / (Edge > 0 ? ToThumb : ToLittle));
}
// What the hand turns by when it is held further than that. Holds is one for a
// fist around a handle and zero for a hand that is empty or only laid on something.
inline Turn Relieve(const Pose &P, Vec Fingers, Vec Thumb, double Side, double Holds, double Guide)
{
    // A fist slides around what it holds, which moves neither the handle nor the
    // arm. It has nowhere to go when the handle points along the forearm.
    const double Across = Ease(.15, .7, Length(P.Lower - Thumb * Dot(Thumb, P.Lower)));
    const double Off = Round(Thumb, Fingers, P.Lower), Least = 20. * Pi / 180.;
    const double Far = std::max(0., std::abs(Off) - Least) * (1. - Ease(2.1, Pi, std::abs(Off)));
    // The lead hand sets the edge. The other one can turn all the way around
    // the same shaft. Turning it back at half a turn would reverse the wrist.
    const double Lead = std::copysign(Far, Off) * Across;
    const Turn Slide = About(Thumb, (Lead + Guide * (Off - Lead)) * Holds);
    Fingers = Slide(Fingers);
    // The rest slants the handle in the palm, but only so far, or it would let go.
    const double Now = Strain(P, Fingers, Thumb, Side), Most = (430. + (36. - 430.) * Holds) * Pi / 180.;
    if (Now <= 1.)
        return Slide;
    const double Over = Between(Fingers, P.Lower) * (1. - 1. / Now);
    // Give in softly, so that no hand stops with a jerk.
    return About(Cross(Fingers, P.Lower), Over / std::sqrt(1. + std::pow(Over / Most, 2))) * Slide;
}

// An arm that brings a hand to its target, held as asked. The arm reaches for the
// wrist, so how the hand is held decides where the elbow goes. Fingers says which
// way the hand points at rest. Holds is one for a fist around a handle. Loose is
// one for an empty hand that hangs in line with its forearm.
struct Reached
{
    Pose Arm;
    Turn Eased; // What the hand gave way by.
};
inline Reached Reach(const Rest &Of, const Vec &Shoulder, const Vec &Target, const Turn &Asked, const Vec &Fingers,
                     double Out, double Holds, double Loose, double Guide = 0., bool FinishGrip = false, double Pivot = 0.)
{
    const Vec Ahead = Asked(Fingers), Thumb = Asked({0, 0, 1});
    const double Slack = Loose * (1. - Holds), Long = Length(Of.Wrist);
    // A hand that crosses the belt draws the elbow forward around the ribs.
    // Choose the bend plane from the target, before the wrist starts to turn.
    const Vec Way = (Target - Shoulder) * (1. / (Of.Upper() + Of.Lower()));
    Out += 2.25 * Ease(.22, .56, -Of.Side * Way.X) * Ease(.20, .50, -Way.Z);
    Reached R;
    // Where the hand hangs straight, its wrist lies on the way to the elbow. Begin
    // there. The forearm and the hand then settle on each other, in smaller steps
    // wherever they swing past the place where both agree.
    Vec Wrist = Target, Before;
    double Step = 1.;
    for (int Round = 0; Round < 40; ++Round)
    {
        R.Arm = Solve(Of, Shoulder, Wrist, Out, Pivot);
        R.Eased = Relieve(R.Arm, Ahead, Thumb, Of.Side, Holds, Guide);
        R.Eased = Toward(R.Eased(Ahead), R.Arm.Lower, Slack) * R.Eased;
        const Vec Move = Target + (R.Eased * Asked)(Of.Wrist) - Wrist;
        if (Long <= 0. || Length(Move) < .02)
        {
            // Only the final rear sword grip needs the last fraction of a millimetre.
            // Preserve the settled hand angle and leave either reach limit alone.
            if (FinishGrip && Guide == 1. && Long > 0.)
            {
                const double Near = std::abs(Of.Upper() - Of.Fore()) + 1., Far = Of.Upper() + Of.Fore() - Of.Reserve;
                const Vec Wanted = Target + (R.Eased * Asked)(Of.Wrist);
                const double Now = Length(Wrist - Shoulder), Next = Length(Wanted - Shoulder);
                if (Near < Now && Now < Far && Near < Next && Next < Far)
                    R.Arm = Solve(Of, Shoulder, Wanted, Out, Pivot);
            }
            break;
        }
        Step = Dot(Move, Before) < 0. ? std::max(.08, Step * .6) : std::min(1., Step * 1.1);
        Wrist = Wrist + Move * Step;
        Before = Move;
    }
    R.Arm.Hand = R.Arm.Wrist - (R.Eased * Asked)(Of.Wrist);
    return R;
}

// What a pose asks of one arm, in the space of the chest. Slide is what the pose
// itself moves the shoulder by, and Burden is one where it goes out to a load.
struct Order
{
    Vec Target;
    Turn Hand;
    Vec Fingers{0, 1, 0};
    double Out = 0, Holds = 0, Loose = 0, Burden = 0;
    Vec Slide;
    double Guide = 0.; // Share of a two-handed grip that this hand only guides.
};
// Where the shoulder goes for that, and the arm from there. The collarbone moves
// with the arm, and the arm starts from the collarbone. The first guess is close,
// so two rounds settle it. Root is the root of the collarbone.
struct Settled
{
    Vec Shoulder;
    Reached Got;
};
inline Settled Settle(const Rest &Of, const Vec &Root, const Vec &Socket, const Order &Do, bool FinishGrip = false,
                      const Turn *PreviousGrip = nullptr)
{
    const auto Try = [&](const Vec &At) { return Reach(Of, At, Do.Target, Do.Hand, Do.Fingers, Do.Out, Do.Holds, Do.Loose, Do.Guide); };
    // From a shoulder to the wrist, which is what the arm itself has to span.
    const double Span = Of.Upper() + Of.Fore();
    const auto Way = [&](const Vec &At) {
        const Vec Straight = Do.Target - At;
        return Length(Of.Wrist) > 0. ? Straight + (Try(At).Eased * Do.Hand)(Of.Wrist) : Straight;
    };
    Vec Shoulder = Socket + Do.Slide;
    for (int Round = 0; Round < 2; ++Round)
        Shoulder = Root + Collar(Socket - Root, Do.Target - Socket, Of.Upper() + Of.Lower(), Try(Shoulder).Arm.Upper, Of.Side) + Do.Slide;
    // The shoulder blade protracts under load, keeping the elbow loose
    // as the other hand finds the handle. Leave weapon poses untouched.
    if (Do.Burden > 0.)
    {
        const Vec Now = Way(Shoulder);
        // Keep the guide elbow's normal reach reserve as the shoulder
        // moves forward. Its cuff has to clear the pommel under load.
        const double LoadedSpan = Length(Now) + (PreviousGrip ? Of.Reserve : 0.);
        Shoulder = Shoulder + Unit(Now) * (9. * Do.Burden * Ease(Span - 13., Span + 3., LoadedSpan));
    }
    // A little glide at full extension keeps the fist on the shaft without
    // hyperextending the elbow.
    const Vec Still = Way(Shoulder);
    Shoulder = Shoulder + Unit(Still) * std::clamp(Length(Still) - (Span - 1.25 * Of.Reserve), 0., 10.);
    const auto At = [&](double Angle) {
        return Reach(Of, Shoulder, Do.Target, Do.Hand, Do.Fingers, Do.Out, Do.Holds, Do.Loose, Do.Guide, FinishGrip, Angle);
    };
    Reached Got = At(0.);
    if (!Of.FitElbow || !FinishGrip)
        return {Shoulder, Got};

    // The shorter forearm leaves less room to bend the wrist on a rigid grip.
    // Pivot the elbow around the shoulder-to-wrist line to seat the fist. Look
    // either way, then find the smallest turn that keeps the shaft straight.
    const Vec Axis = Do.Hand({0, 0, 1}), Fingers = Do.Hand(Do.Fingers);
    const auto Error = [&](const Reached &R) {
        const Vec Up = R.Eased(Axis);
        // As the shaft points along the forearm, opposite turns around it
        // can seat the rear hand equally well. Keep the same side of the
        // grip when comparing those elbows. The palm stays on the shaft.
        const double Roll = PreviousGrip ? (PreviousGrip->Back() * R.Eased * Do.Hand).Angle() : 0.;
        const double Across = std::max(0., Roll - Pi / 6.);
        // A little clearance at the bend limit covers the final wrist solve.
        return .8 * Across + Between(Axis, Up) + std::max(0., Strain(R.Arm, R.Eased(Fingers), Up, Of.Side) - .995);
    };
    // The rear elbow can pass either side of the shaft. Cover the full
    // circle with the same number of candidates, then refine as usual.
    const double Step = PreviousGrip ? Pi / 16. : .075;
    constexpr double Seated = 1.e-8;
    double Best = Error(Got);
    for (int I = 1; I <= 16 && Best > Seated; ++I)
        for (double Angle : {Step * I, -Step * I})
        {
            const Reached Candidate = At(Angle);
            const double Miss = Error(Candidate);
            if (Miss >= Best)
                continue;
            Got = Candidate;
            Best = Miss;
            if (Best > Seated)
                continue;
            double Far = Angle, Near = Angle * (I - 1) / I;
            for (int Round = 0; Round < 7; ++Round)
            {
                const double Mid = (Near + Far) * .5;
                const Reached Next = At(Mid);
                if (Error(Next) > Seated)
                    Near = Mid;
                else
                {
                    Got = Next;
                    Far = Mid;
                }
            }
            break;
        }
    return {Shoulder, Got};
}

// How far the forearm has to roll for a hand that is held this way. No forearm
// goes past Rolled. A hand turned right round has no way that is shorter.
constexpr double Rolled = 1.75;
inline double Wound(const Pose &P, const Vec &Fingers, const Vec &Thumb)
{
    const Vec Now = Toward(Fingers, P.Lower)(Thumb), Neutral = Cross(P.Hinge, P.Lower);
    return std::atan2(Dot(Cross(Neutral, Now), P.Lower), Dot(Neutral, Now));
}
inline double Roll(const Pose &P, const Vec &Fingers, const Vec &Thumb)
{
    const double All = Wound(P, Fingers, Thumb);
    return std::abs(All) <= Rolled ? All : std::copysign(Rolled * (Pi - std::abs(All)) / (Pi - Rolled), All);
}

// A share of the way from one hold of a hand to another. That is the shorter way
// round, unless the forearm would have to roll past its end half way there and the
// other way is easier. Winds says how far it rolls for a hold on the middle of the way.
template <class Winding> Turn Swing(const Turn &From, const Turn &To, double Share, const Winding &Winds)
{
    const Turn All = To * From.Back();
    const Vec Axis = Vec{All.X, All.Y, All.Z} * (All.W < 0. ? -1. : 1.);
    const double Near = All.Angle(), Far = Near - 2. * Pi;
    if (Near < 1e-6)
        return To;
    const auto Way = [&](double Angle, double Part) { return About(Axis, Angle * Part) * From; };
    const double Tight = std::abs(Winds(Way(Near, .5)));
    return Way(Tight > Rolled && std::abs(Winds(Way(Far, .5))) < Tight ? Far : Near, Share);
}

// The bones under the skin of an arm, as turns since the rest pose. company/road.py
// casts the skin in the guard and bends it back by the same numbers, so change both.
struct Skin
{
    Turn Shoulder, Biceps, Ulna, Radius, Clavicle;
    Vec Wrist;
    double Wrung = 0; // Between both ends of the upper arm.

    // Rowan's two end frames agree on the elbow-to-wrist axis. With
    // linear skinning a half turn between them would flatten the middle
    // to a line. Split that rotation along the same axis before blending.
    static constexpr int Sections = 8;
    Turn Forearm(int Index) const
    {
        if (Index == 0)
            return Ulna;
        if (Index == Sections)
            return Radius;
        const Turn Roll = Radius * Ulna.Back();
        const Vec Axis = Vec{Roll.X, Roll.Y, Roll.Z} * (Roll.W < 0. ? -1. : 1.);
        return About(Axis, Roll.Angle() * Index / Sections) * Ulna;
    }
};
// The deltoid spans the clavicle and the upper arm. Share a raised arm's
// turn between the two sides of the seam, without moving a joint centre.
inline void LiftShoulder(Skin &S, const Vec &Upper, double Side, const Turn &Open)
{
    const double Across = Ease(-.29, .5, -Side * Upper.X) * Ease(-.13, .43, Upper.Y);
    const double Up = Ease(-.48, .6, Upper.Z);
    const Turn Pull = S.Shoulder * (S.Clavicle * Open).Back();
    // Ease out near a half-turn, where the shortest direction would flip.
    const double Share = (1. - (1. - Across) * (1. - .86 * Up)) * Ease(.01, .2, std::abs(Pull.W));
    const Vec Axis = Vec{Pull.X, Pull.Y, Pull.Z} * (Pull.W < 0. ? -1. : 1.);
    const double Arc = Pull.Angle() * Share;
    S.Clavicle = About(Axis, .24 * Arc) * S.Clavicle;
    const Turn Out = About({0., 1., 0.}, -6. * Share * Side * Pi / 180.);
    S.Shoulder = Out * About(Axis, -.18 * Arc) * S.Shoulder;
}

inline Skin Flesh(const Rest &Of, const Pose &P, const Turn &Hand, bool CommonAxis = false, double Slant = 0.,
                  const Turn *RowanClavicle = nullptr)
{
    const bool Left = Of.Side > 0;
    // Shared skin rotation and elbow fold, checked against both sculpted guards.
    const Vec Guard = Left ? Vec{-.54, -.225, -.01} : Vec{.45, .40, 0};
    const double Fold = (Left ? 53.5 : 29.) * Pi / 180.;
    // The thumb rests at this angle from the bend of the elbow, which takes a share of any more.
    const double Rests = (Left ? 10. : -50.) * Pi / 180., Share = .35;
    const Vec U = Unit(Of.Elbow - Of.Shoulder);
    const Vec V = Unit((RowanClavicle ? Of.Hand + Of.Heel : Of.Hand) - Of.Elbow);
    Skin S;
    const auto Rolls = [&U](const Turn &T) {
        return std::remainder(2. * std::atan2(Dot({T.X, T.Y, T.Z}, U), T.W), 2. * Pi);
    };
    const Turn Start = About(Guard, Length(Guard));
    const Vec Cast = Start(U);
    // The elbow end goes with the hinge, and the shoulder end gives a third of any roll
    // since that guard, so that the skin between them is never wrung out.
    S.Shoulder = Follow(U, P.Upper, Of.Side, 1.) * About(U, Rolls(Follow(U, Cast, Of.Side, 1.).Back() * Start));
    S.Biceps = About(P.Upper, -Fold) * P.UpperTurn;
    const double Beyond = Rolls(S.Shoulder.Back() * S.Biceps);
    S.Shoulder = About(P.Upper, Beyond / 3.) * S.Shoulder;
    S.Wrung = Beyond * 2. / 3.;
    // The far end of the forearm turns with the hand, about the wrist of that hand.
    const bool Bends = Length(Of.Wrist) > 0.;
    // Guard.hold casts the twist bone along the sculpted grip-to-wrist offset.
    // Opening the hand moves the wrist, but does not change that axis in the skin.
    const Vec Heel = Hand(RowanClavicle && Bends ? Vec{0, -1, 0} : Of.Heel);
    S.Wrist = Bends ? P.Wrist : P.Hand + Heel;
    const Vec Axis = Unit(S.Wrist - P.Elbow), Crook = Cross(P.Hinge, P.Lower);
    const Turn Straight = Toward(Heel, P.Elbow - S.Wrist);
    S.Radius = Straight * Hand;
    // The sine agrees with small turns and is zero again half way around, so nothing snaps there.
    const double Turned = Round(Axis, Crook, Straight(Hand({0, 0, 1}))) - Rests;
    S.Ulna = About(Axis, Share * std::sin(Turned)) * Carry(V, Unit(Cross(U, V)), Axis, Unit(Cross(Axis, Crook)));
    if (RowanClavicle)
    {
        // The fitted skin uses the wrist rather than the centre of the grip
        // as its axis at both ends. Match the open arm in rowan_form.opened.
        S.Radius = S.Radius * Toward(V, {0., 1., 0.});
        S.Clavicle = *RowanClavicle;
        const Turn Open = Toward(Cast, Unit({Of.Side * .51, -.06, -1.})) * Start;
        LiftShoulder(S, P.Upper, Of.Side, Open);
    }
    else if (CommonAxis)
    {
        // Both ends turn about the line through the skin in the bind pose.
        // A grip is off that line. Using its heel as the second axis would
        // swing the middle of the forearm sideways as the wrist rolls.
        const Vec Shaft = Unit(Of.Hand + Of.Heel - Of.Elbow);
        S.Ulna = S.Ulna * Toward(Shaft, V);
        // Match Handwear::Move. Its short sleeve rolls about the line
        // of the fingers, even when a shaft sits obliquely in the fist.
        const Vec Fingers{0., 1., 0.};
        const Turn Palm = Hand * About({1., 0., 0.}, Slant);
        S.Radius = Toward(Palm(Fingers), Axis) * Palm * Toward(Shaft, Fingers);
    }
    return S;
}

// One supported layer across the front of the rib cage. Motion is relative
// to the chest in hero space. Sample before the road or camera moves it.
class Bodice
{
    Vec At, Speed, Offset, Rate;
    double Time = 0., Interval = 0., Give = 0.;
    int Cut = 0;

  public:
    // Seconds and centimeters. A cut, a wardrobe change or a large jump
    // discards all inertia. A held picture never advances the filter.
    Vec Follow(Vec Anchor, double Now, int Scene, double Freedom)
    {
        const double Dt = Now - Time;
        if (Freedom == 0. || Give != Freedom || Scene != Cut || Dt < 0. || Dt > .25 ||
            Length(Anchor - At) > 2. + 650. * Dt)
        {
            At = Anchor;
            Time = Now;
            Cut = Scene;
            Interval = 0.;
            Give = Freedom;
            Rate = Offset = Speed = {};
            return {};
        }
        if (Dt < .002)
            return Offset;
        const Vec Velocity = (Anchor - At) * (1. / Dt);
        const Vec Inertia = (Speed - Velocity) * (Interval > 0. ? 2. / (Interval + Dt) : 0.);
        At = Anchor;
        Speed = Velocity;
        Time = Now;
        Interval = Dt;

        // A smooth limit keeps sharp reversals within the allowance of the
        // shirt. The analytic critically damped step settles without ringing.
        const Vec Force{.00019 * Inertia.X, .00014 * Inertia.Y, .00055 * Inertia.Z};
        constexpr double Limit = .68, Omega = 28.;
        const Vec Goal = Force * (Give / std::sqrt(1. + Dot(Force, Force) / (Limit * Limit)));
        const double Decay = std::exp(-Omega * Dt);
        const Vec Error = Offset - Goal, Slope = Rate + Error * Omega;
        Offset = Goal + (Error + Slope * Dt) * Decay;
        Rate = (Rate - Slope * (Omega * Dt)) * Decay;
        return Offset;
    }
};
} // namespace Anatomy

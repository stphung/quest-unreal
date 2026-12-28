#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <vector>

// One hand: its bones, the poses it can take and the skin over them. Plain C++
// without Unreal, so that Tools/check_hands.py can bend it on any computer.
//
// Centimeters, from the crease of the wrist. X leaves the back of the hand, Y
// runs to the finger tips and Z to the thumb. That is a left hand. The right
// one is its mirror image in X.
namespace Hand
{
constexpr double Pi = 3.14159265358979;
inline double Rad(double Degrees) { return Degrees * Pi / 180.; }
inline double Clamp(double X, double A = 0., double B = 1.) { return X < A ? A : X > B ? B : X; }
inline double Smooth(double A, double B, double X)
{
    const double T = Clamp((X - A) / (B - A));
    return T * T * (3. - 2. * T);
}
inline double Mix(double A, double B, double T) { return A + (B - A) * T; }
inline double Bell(double X, double At, double Span)
{
    const double T = (X - At) / Span;
    return std::exp(-T * T);
}

struct Vec
{
    double X = 0, Y = 0, Z = 0;
    Vec operator+(const Vec &B) const { return {X + B.X, Y + B.Y, Z + B.Z}; }
    Vec operator-(const Vec &B) const { return {X - B.X, Y - B.Y, Z - B.Z}; }
    Vec operator*(double K) const { return {X * K, Y * K, Z * K}; }
    Vec operator-() const { return {-X, -Y, -Z}; }
};
inline double Dot(const Vec &A, const Vec &B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
inline Vec Cross(const Vec &A, const Vec &B)
{
    return {A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X};
}
inline double Length(const Vec &A) { return std::sqrt(Dot(A, A)); }
inline Vec Unit(const Vec &A) { return A * (1. / std::max(Length(A), 1e-12)); }
inline Vec Mix(const Vec &A, const Vec &B, double T) { return A + (B - A) * T; }

struct Turn
{
    double W = 1, X = 0, Y = 0, Z = 0;
    static Turn About(const Vec &Axis, double Angle)
    {
        const double S = std::sin(Angle * .5);
        return {std::cos(Angle * .5), Axis.X * S, Axis.Y * S, Axis.Z * S};
    }
    // The turn that lays X, Y and Z of a frame along these.
    static Turn Frame(const Vec &A, const Vec &B, const Vec &C)
    {
        const double T = A.X + B.Y + C.Z;
        Turn Q;
        if (T > 0)
            Q = {1 + T, B.Z - C.Y, C.X - A.Z, A.Y - B.X};
        else if (A.X > B.Y && A.X > C.Z)
            Q = {B.Z - C.Y, 1 + A.X - B.Y - C.Z, B.X + A.Y, C.X + A.Z};
        else if (B.Y > C.Z)
            Q = {C.X - A.Z, B.X + A.Y, 1 + B.Y - A.X - C.Z, C.Y + B.Z};
        else
            Q = {A.Y - B.X, C.X + A.Z, C.Y + B.Z, 1 + C.Z - A.X - B.Y};
        return Q.Even();
    }
    static Turn Between(const Vec &A, const Vec &B)
    {
        const Vec C = Cross(A, B);
        const double D = Dot(A, B);
        if (D < -.99999)
            return About(Unit(std::abs(A.X) < .8 ? Cross(A, Vec{1, 0, 0}) : Cross(A, Vec{0, 1, 0})), Pi);
        return Turn{1 + D, C.X, C.Y, C.Z}.Even();
    }
    Turn Even() const
    {
        const double L = 1. / std::sqrt(W * W + X * X + Y * Y + Z * Z);
        return {W * L, X * L, Y * L, Z * L};
    }
    Turn Back() const { return {W, -X, -Y, -Z}; }
    Turn operator*(const Turn &B) const
    {
        return {W * B.W - X * B.X - Y * B.Y - Z * B.Z, W * B.X + X * B.W + Y * B.Z - Z * B.Y,
                W * B.Y - X * B.Z + Y * B.W + Z * B.X, W * B.Z + X * B.Y - Y * B.X + Z * B.W};
    }
    Vec operator*(const Vec &V) const
    {
        const Vec Q{X, Y, Z}, T = Cross(Q, V) * 2.;
        return V + T * W + Cross(Q, T);
    }
    // This share of the way from no turn at all.
    Turn Share(double T) const
    {
        const double S = W < 0 ? -1 : 1, C = Clamp(W * S), A = std::acos(C);
        if (A < 1e-6)
            return {};
        const double K = std::sin(A * T) / std::sin(A) * S;
        return {std::cos(A * T), X * K, Y * K, Z * K};
    }
};
inline Turn Mix(const Turn &A, const Turn &B, double T) { return A * (A.Back() * B).Share(T); }

enum Digit : int { Thumb, Index, Middle, Ring, Little, Digits };

// The measures of a hand. Everything else follows from these, so a hero of
// another build needs one more line in Tailor.cpp and nothing here.
struct Build
{
    double Long = 30.;  // Crease of the wrist to the tip of the middle finger.
    double Wide = 1.;   // Of the palm, beside the usual hand.
    double Thick = 1.;  // Of the fingers, beside the usual hand.
    double Nail = 1.;   // Length of the nails.
    double Seat = .375;  // Where a shaft lies in the palm, from the wrist.
    double Wrist = 1.;  // Its girth, beside the usual hand.
    double Slant = 14.; // It crosses the palm from the index finger to the heel. Degrees.
    double Relief = 1.; // Definition of the bones and tendons on the back of the hand.
    bool operator==(const Build &B) const
    {
        return Long == B.Long && Wide == B.Wide && Thick == B.Thick && Nail == B.Nail && Seat == B.Seat &&
               Wrist == B.Wrist && Slant == B.Slant && Relief == B.Relief;
    }
};

// How far each joint is bent. Degrees.
struct Pose
{
    struct Bend
    {
        double Root = 0, Mid = 0, Tip = 0; // Closing, from straight.
        double Side = 0;                   // Toward the thumb.
    };
    Bend Finger[Digits];
    // The first bone of the thumb points along Reach, with its nail to Face.
    Vec Reach{-.42, .80, .42}, Face{.35, -.1, .93};
    double ThumbLift = 0; // In a mitt the thumb must clear all four fingers together.
    double Cup = 0; // How far the little finger's side of the palm folds in.
};

// The usual limits, for the check and for whatever solves a pose.
constexpr double RootLimit = 92, MidLimit = 108, TipLimit = 86;

inline Pose Mix(const Pose &A, const Pose &B, double T)
{
    Pose P;
    for (int I = 0; I < Digits; ++I)
    {
        P.Finger[I].Root = Mix(A.Finger[I].Root, B.Finger[I].Root, T);
        P.Finger[I].Mid = Mix(A.Finger[I].Mid, B.Finger[I].Mid, T);
        P.Finger[I].Tip = Mix(A.Finger[I].Tip, B.Finger[I].Tip, T);
        P.Finger[I].Side = Mix(A.Finger[I].Side, B.Finger[I].Side, T);
    }
    P.Reach = Unit(Mix(Unit(A.Reach), Unit(B.Reach), T));
    P.Face = Unit(Mix(Unit(A.Face), Unit(B.Face), T));
    const double Swing = std::abs(A.Finger[Middle].Mid - B.Finger[Middle].Mid);
    P.ThumbLift = Mix(A.ThumbLift, B.ThumbLift, T) + 1.6 * Swing * T * (1. - T);
    P.Cup = Mix(A.Cup, B.Cup, T);
    return P;
}

// The table of poses. Angles from the study of motion (Unreal/MOTION.md, A8).
// The first row of each is the thumb: its middle and its tip joint.
inline Pose Relaxed(bool Aspen = false)
{
    Pose P;
    if (Aspen)
    {
        // The index leads, with the other fingertips settling inside
        // it. The thumb stays beside the palm, clear of the index.
        P.Finger[Thumb] = {0, 26, 12, 0};
        P.Finger[Index] = {11, 18, 7, 1};
        P.Finger[Middle] = {24, 27, 10, .5};
        P.Finger[Ring] = {29, 27, 9, .5};
        P.Finger[Little] = {32, 26, 10, -1};
        P.Reach = {-.35, .82, .50};
        P.Face = {-.08, -.20, .96};
        P.Cup = 4.;
        return P;
    }
    P.Finger[Thumb] = {0, 22, 14, 0};
    P.Finger[Index] = {24, 27, 12, 1};
    P.Finger[Middle] = {31, 32, 15, 0};
    P.Finger[Ring] = {35, 37, 17, -1};
    P.Finger[Little] = {36, 38, 18, -6};
    P.Reach = {-.42, .82, .39};
    P.Face = {.30, -.16, .94};
    P.Cup = 5;
    return P;
}
inline Pose Open()
{
    Pose P;
    P.Finger[Thumb] = {0, 9, 4, 0};
    P.Finger[Index] = {5, 12, 5, 6};
    P.Finger[Middle] = {10, 16, 6, 0};
    P.Finger[Ring] = {15, 20, 8, -4};
    P.Finger[Little] = {12, 22, 10, -12};
    P.Reach = {-.22, .72, .66};
    P.Face = {.62, -.28, .73};
    P.Cup = 3;
    return P;
}
inline Pose Spread()
{
    Pose P;
    P.Finger[Thumb] = {0, 2, -4, 0};
    P.Finger[Index] = {0, 5, 2, 10};
    P.Finger[Middle] = {0, 5, 2, 0};
    P.Finger[Ring] = {0, 6, 2, -7};
    P.Finger[Little] = {0, 8, 3, -18};
    P.Reach = {-.06, .66, .75};
    P.Face = {.78, -.30, .54};
    return P;
}
inline Pose Reaching()
{
    // Lead with the index, keeping the outer fingers a little curled.
    Pose P = Open();
    P.Finger[Index] = {0, 4, 2, 6};
    P.Finger[Middle] = {7, 9, 4, 1};
    P.Reach = {-.12, .69, .72};
    return P;
}
inline Pose Pointing()
{
    Pose P;
    P.Finger[Thumb] = {0, 26, 34, 0};
    P.Finger[Index] = {5, 8, 3, 0};
    P.Finger[Middle] = {80, 98, 56, 0};
    P.Finger[Ring] = {84, 97, 56, 0};
    P.Finger[Little] = {85, 94, 58, 0};
    P.Reach = {-.79, .59, .18};
    P.Face = {-.37, -.48, .80};
    P.Cup = 6;
    return P;
}
inline Pose Cradle()
{
    Pose P;
    P.Finger[Thumb] = {0, 14, 10, 0};
    P.Finger[Index] = {22, 26, 12, 5};
    P.Finger[Middle] = {27, 30, 13, 0};
    P.Finger[Ring] = {31, 33, 14, -4};
    P.Finger[Little] = {34, 35, 16, -9};
    P.Reach = {-.40, .72, .56};
    P.Face = {.46, -.22, .86};
    P.Cup = 9;
    return P;
}
inline Pose Fist()
{
    Pose P;
    P.Finger[Thumb] = {0, 26, 46, 0};
    P.Finger[Index] = {84, 102, 54, 0};
    P.Finger[Middle] = {87, 101, 52, 0};
    P.Finger[Ring] = {87, 99, 52, 0};
    P.Finger[Little] = {86, 97, 54, 0};
    P.Reach = {-.78, .59, .20};
    P.Face = {-.38, -.52, .77};
    P.Cup = 7;
    return P;
}
inline Pose Pinch()
{
    Pose P;
    P.Finger[Thumb] = {0, 0, 0, 0};
    P.Finger[Index] = {52, 50, 30, 0};
    P.Finger[Middle] = {56, 54, 32, 0};
    P.Finger[Ring] = {42, 42, 20, -2};
    P.Finger[Little] = {32, 38, 20, -8};
    P.Reach = {-.55, .81, .19};
    P.Face = {-.10, -.12, .99};
    P.Cup = 4;
    return P;
}

// The bones at rest: spread flat, as the skin is sculpted.
struct Skeleton
{
    Build Of;
    Vec Joint[Digits][4];    // Root, middle, tip joint and the very end.
    Vec Along[Digits], Axis[Digits], Up[Digits]; // Down the finger, about which it closes, and to the nail.
    double Radius[Digits][4];
    Turn Rest[Digits];

    // Fan spreads the fingers for the sculptor, so that a thick glove keeps them
    // apart. No pose depends on it.
    explicit Skeleton(const Build &B, double Fan = 1.) : Of(B)
    {
        const double L = B.Long;
        const double Sides[Digits] = {0, 9 * Fan, 0, -9 * Fan, -19 * Fan};
        const double Roots[Digits][3] = {{-.030, .115, .098}, {.004, .500, .160}, {.013, .515, .051},
                                         {.004, .482, -.057}, {-.014, .437, -.157}};
        const double Bones[Digits][3] = {{.235, .160, .130}, {.212, .121, .106}, {.234, .140, .110},
                                         {.217, .134, .110}, {.172, .097, .100}};
        const double Girth[Digits][4] = {{.070, .061, .058, .044}, {.0560, .0530, .0480, .0355}, {.0570, .0540, .0490, .0365},
                                         {.0545, .0510, .0465, .0345}, {.0485, .0450, .0410, .0305}};
        for (int I = 0; I < Digits; ++I)
        {
            Joint[I][0] = {Roots[I][0] * L, Roots[I][1] * L, Roots[I][2] * L * B.Wide};
            if (I == Thumb)
                SetThumb({-.30, .74, .60}, {.55, -.22, .80}, Rest[I]);
            else
                Rest[I] = Turn::About({1, 0, 0}, Rad(Sides[I]));
            Up[I] = Rest[I] * Vec{1, 0, 0};
            Along[I] = Rest[I] * Vec{0, 1, 0};
            Axis[I] = Rest[I] * Vec{0, 0, 1};
            for (int K = 0; K < 3; ++K)
                Joint[I][K + 1] = Joint[I][K] + Along[I] * (Bones[I][K] * L);
            for (int K = 0; K < 4; ++K)
                Radius[I][K] = Girth[I][K] * L * B.Thick;
            // The bone ends inside the flesh of the tip.
            Joint[I][3] = Joint[I][3] - Along[I] * Radius[I][3];
        }
    }
    static void SetThumb(const Vec &Reach, const Vec &Face, Turn &Out)
    {
        const Vec Y = Unit(Reach), X = Unit(Face - Y * Dot(Face, Y));
        Out = Turn::Frame(X, Y, Cross(X, Y));
    }
};

// How each joint has turned from rest, for one pose.
struct Bones
{
    Turn Root[Digits];              // From rest, about the first joint.
    double Mid[Digits], Tip[Digits]; // Closing, about the finger's own axis.
    Turn Fold;                      // The palm behind the little finger.
    Turn Arm;                       // The forearm, about the crease of the wrist.

    Bones(const Skeleton &S, const Pose &P)
    {
        // Closing fingers aim at the root of the thumb and not at each other.
        const double Lean[Digits] = {0, -2, 1, 4, 8};
        for (int I = 0; I < Digits; ++I)
        {
            const Pose::Bend &B = P.Finger[I];
            Mid[I] = Rad(B.Mid);
            Tip[I] = Rad(B.Tip);
            if (I == Thumb)
            {
                Turn To;
                Skeleton::SetThumb(P.Reach, P.Face, To);
                Root[I] = To * S.Rest[I].Back();
                continue;
            }
            const double T = Rad(Lean[I]);
            const Turn To = Turn::About({1, 0, 0}, Rad(B.Side)) * Turn::About({0, std::sin(T), std::cos(T)}, Rad(B.Root));
            Root[I] = To * S.Rest[I].Back();
        }
        Fold = Turn::About(Unit({0, 1, .25}), Rad(-P.Cup));
    }
};

inline double FoldShare(int I) { return I == Little ? 1. : I == Ring ? .5 : 0.; }

// How much of each joint a point of the skin takes.
struct Weight
{
    float Root = 0, Mid = 0, Tip = 0, Fold = 0, Stub = 0;
    float Other = 0; // The share that follows a second digit, in a web.
    float OtherRoot = 0, OtherFold = 0;
    int8_t Digit = Middle, Second = Middle;
};

inline Vec Swing(const Vec &P, const Vec &At, const Turn &By, double Share, Vec &N)
{
    if (Share <= 0.)
        return P;
    const Turn T = Share >= 1. ? By : By.Share(Share);
    N = T * N;
    return At + T * (P - At);
}

inline Vec Follow(const Skeleton &S, const Bones &B, int I, double Root, double Mid, double Tip, double Fold, Vec P, Vec &N)
{
    if (Tip > 0.)
        P = Swing(P, S.Joint[I][2], Turn::About(S.Axis[I], B.Tip[I] * Tip), 1., N);
    if (Mid > 0.)
        P = Swing(P, S.Joint[I][1], Turn::About(S.Axis[I], B.Mid[I] * Mid), 1., N);
    P = Swing(P, S.Joint[I][0], B.Root[I], Root, N);
    return Swing(P, {0, .12 * S.Of.Long, 0}, B.Fold, Fold, N);
}

inline Vec Move(const Skeleton &S, const Bones &B, const Weight &W, const Vec &P, const Vec &Normal, Vec &Out)
{
    Vec N = Normal;
    Vec At = Follow(S, B, W.Digit, W.Root, W.Mid, W.Tip, W.Fold, P, N);
    if (W.Other > 0.f)
    {
        Vec M = Normal;
        At = Mix(At, Follow(S, B, W.Second, W.OtherRoot, 0., 0., W.OtherFold, P, M), W.Other);
        N = Unit(Mix(N, M, W.Other));
    }
    At = Swing(At, {}, B.Arm, W.Stub, N);
    Out = N;
    return At;
}

// What is hard moves with one bone. Zero to two are the bones of a digit, and
// anything less belongs to the back of the hand. Half of a joint is a plate
// that lies between two others.
inline Weight Rigid(int I, double Bone)
{
    Weight W;
    W.Digit = W.Second = int8_t(I);
    W.Root = float(Clamp(Bone + 1.));
    W.Mid = float(Clamp(Bone));
    W.Tip = float(Clamp(Bone - 1.));
    W.Fold = float(FoldShare(I));
    return W;
}

// Where a joint is in a pose. Four of them make a finger.
inline std::array<Vec, 4> Chain(const Skeleton &S, const Bones &B, int I)
{
    std::array<Vec, 4> Out;
    Vec N;
    const double F = FoldShare(I);
    Out[0] = Follow(S, B, I, 0, 0, 0, F, S.Joint[I][0], N);
    Out[1] = Follow(S, B, I, 1, 0, 0, F, S.Joint[I][1], N);
    Out[2] = Follow(S, B, I, 1, 1, 0, F, S.Joint[I][2], N);
    Out[3] = Follow(S, B, I, 1, 1, 1, F, S.Joint[I][3], N);
    return Out;
}

// The nearest two points of two bones, as shares of their lengths.
inline double Between(const Vec &A, const Vec &B, const Vec &C, const Vec &D, double &S, double &T)
{
    const Vec U = B - A, V = D - C, W = A - C;
    const double a = Dot(U, U), b = Dot(U, V), c = Dot(V, V), d = Dot(U, W), e = Dot(V, W), Den = a * c - b * b;
    S = Den > 1e-9 ? Clamp((b * e - c * d) / Den) : 0.;
    T = c > 1e-9 ? Clamp((b * S + e) / c) : 0.;
    S = a > 1e-9 ? Clamp((b * T - d) / a) : 0.;
    return Length(A + U * S - C - V * T);
}

// A round shaft in the hand. Its place and direction are in the hand's space.
struct Shaft
{
    Vec At, Axis{0, 0, 1};
    double Radius = 4;
    double Gap(const Vec &A, const Vec &B, double Ra, double Rb) const
    {
        double S, T;
        const double D = Between(A, B, At - Axis * 60., At + Axis * 60., S, T);
        return D - Radius - Mix(Ra, Rb, S);
    }
};

// A field of distances around the hand. Everything that is worn is cut from
// it as well, so that a glove always fits the hand inside.
class Flesh
{
  public:
    enum class ECut { Skin, Glove, Mitt };

    // A glove slips just inside the cuff. A longer lining folds into the
    // pommel on a crosscut. Bare skin overlaps the forearm a little more.
    static constexpr double Cuff = .075, Bare = .10;
    // Sleeve is how far the skin runs up the forearm, as a share of the hand.
    Flesh(const Skeleton &Of, ECut Kind, double Padding, double Sleeve) : S(Of), Cut(Kind), Pad(Padding), Sleeve(Sleeve) {}

    static double Blend(double A, double B, double K)
    {
        const double H = std::max(K - std::abs(A - B), 0.) / std::max(K, 1e-9);
        return std::min(A, B) - H * H * H * K / 6.;
    }
    // A bone with flesh, thinner at one end.
    static double Cone(const Vec &P, const Vec &A, const Vec &B, double Ra, double Rb)
    {
        const Vec D = B - A, W = P - A;
        const double T = Clamp(Dot(W, D) / std::max(Dot(D, D), 1e-9));
        return Length(W - D * T) - Mix(Ra, Rb, T);
    }
    static double Egg(const Vec &P, const Vec &At, const Vec &R)
    {
        const Vec D = P - At, Q{D.X / R.X, D.Y / R.Y, D.Z / R.Z}, G{Q.X / R.X, Q.Y / R.Y, Q.Z / R.Z};
        const double K = Length(Q);
        return K < 1e-6 ? -std::min({R.X, R.Y, R.Z}) : K * (K - 1.) / std::max(Length(G), 1e-9);
    }

    double Finger(const Vec &P, int I) const
    {
        const auto &J = S.Joint[I];
        const auto &R = S.Radius[I];
        const double L = S.Of.Long, K = .020 * L;
        const Vec &U = S.Up[I], &A = S.Along[I];
        double D = Cone(P, J[0], J[1], R[0] * (I ? 1. : .98), R[1] * .97);
        D = Blend(D, Cone(P, J[1], J[2], R[1] * .97, R[2] * .97), K);
        D = Blend(D, Cone(P, J[2] - A * (.1 * R[2]), J[3], R[2] * .97, R[3]), K);
        // Fuller under each bone, tighter at the joints, with a soft pad.
        const double Under = Cut == ECut::Skin ? 1. : .6;
        D = Blend(D, Egg(P, Mix(J[2], J[3], .52) - U * (.10 * R[2]), {R[2] * .88, length(I, 2) * .50, R[2] * .96}), K * .7);
        if (I)
            D = Blend(D, Egg(P, Mix(J[0], J[1], .60) - U * (.20 * R[1] * Under), {R[1] * .98, length(I, 0) * .30, R[1] * 1.0}), K);
        D = Blend(D, Egg(P, Mix(J[1], J[2], .50) - U * (.17 * R[2] * Under), {R[2] * .98, length(I, 1) * .33, R[2] * 1.0}), K);
        // Knuckles.
        const double Rise = Cut == ECut::Skin ? Mix(.68, 1., S.Of.Relief) : 1.;
        if (I)
            D = Blend(D, Egg(P, J[0] + U * (.37 * Rise * R[0]) + A * (.10 * R[0]), {R[0] * .78, R[0] * .95, R[0] * .80}), K * .9);
        D = Blend(D, Egg(P, J[1] + U * (.24 * Rise * R[1]), {R[1] * .86, R[1] * .92, R[1] * .90}), K * .6);
        D = Blend(D, Egg(P, J[2] + U * (.15 * Rise * R[2]), {R[2] * .88, R[2] * .80, R[2] * .92}), K * .6);
        return D;
    }

    double Palm(const Vec &P) const
    {
        const double L = S.Of.Long, W = S.Of.Wide;
        // From the wrist each long bone fans out to its knuckle.
        double D = 1e9;
        const double Fan[Digits] = {0, .062, .022, -.020, -.060};
        for (int I = Index; I <= Little; ++I)
        {
            const Vec Root{(I == Little ? -.004 : .004) * L, .09 * L, Fan[I] * L * W}, &End = S.Joint[I][0];
            const double R = (I == Little ? .058 : .064) * L;
            const double Bone = Cone(P, Root - Vec{.012 * L, 0, 0}, End - Vec{(I == Little ? .008 : .018) * L, .012 * L, 0}, R, (I == Little ? .054 : .060) * L);
            D = I == Index ? Bone : Blend(D, Bone, .075 * L);
        }
        // The ball of the thumb, the heel under the little finger and the row
        // of pads before the fingers. The hollow of the hand lies between.
        const Vec &C = S.Joint[Thumb][0], &M = S.Joint[Thumb][1];
        D = Blend(D, Cone(P, C, M, .066 * L, .053 * L), .075 * L);
        D = Blend(D, Egg(P, Mix(C, M, .42) + Vec{-.030 * L, .0, -.040 * L * W}, {.062 * L, .125 * L, .070 * L}), .060 * L);
        D = Blend(D, Egg(P, {-.036 * L, .185 * L, -.095 * L * W}, {.055 * L, .150 * L, .052 * L * W}), .060 * L);
        D = Blend(D, Cone(P, S.Joint[Index][0] + Vec{-.036 * L, .010 * L, -.012 * L}, S.Joint[Little][0] + Vec{-.022 * L, .012 * L, .006 * L},
                          .040 * L, .034 * L), .060 * L);
        // The skin between thumb and index finger.
        D = Blend(D, Cone(P, Mix(C, M, .62), Mix(Vec{0, .1 * L, .062 * L * W}, S.Joint[Index][0], .62) + Vec{-.012 * L, 0, 0}, .034 * L, .038 * L), .075 * L);
        // The wrist is a rounded bar, wider than it is thick, with the section of
        // the forearms in Tools/company. A short sleeve lies on the end of that
        // skin like a film and sinks into it behind.
        const double Y = Clamp(P.Y, -Sleeve * L, .05 * L), Up = Smooth(0., -.3 * L, P.Y), Film = Smooth(.4, .1, Sleeve);
        const double Size = L * S.Of.Wrist * (1. + .05 * Up + Film * (.012 * Smooth(0., -.03 * L, P.Y) - .045 * Smooth(-.055 * L, -.11 * L, P.Y)));
        const double Round = .098 * Size, X = std::abs(P.X) - .1105 * Size + Round, Z = std::abs(P.Z) - .155 * Size + Round;
        const double Stub = Length({std::max(X, 0.), P.Y - Y, std::max(Z, 0.)}) + std::min(std::max(X, Z), 0.) - Round;
        return Blend(D, Stub, .11 * L);
    }

    // The one room of a mitt. A flat bag over all four fingers, round at its
    // end and a little loose.
    double Room(const Vec &P) const
    {
        const double L = S.Of.Long, Arch = P.Z / (.15 * L * S.Of.Wide) - .06;
        const double Y = Clamp(P.Y, .40 * L, (.835 - .10 * std::min(Arch * Arch, 1.6)) * L), T = (P.Y / L - .44) / .5;
        const double Side = L * S.Of.Wide * Mix(.150, .100, Smooth(.1, 1., T)), Mid = L * Mix(-.002, .014, Smooth(0., 1., T));
        const double Z = Clamp(P.Z - Mid, -Side, Side);
        return Length({(P.X - .006 * L) * 1.02, P.Y - Y, P.Z - Mid - Z}) - L * Mix(.066, .060, T) - .004 * L * std::sin(P.Y / L * 34. + P.Z / L * 5.) * Smooth(.3, 0., std::abs(T - .3));
    }

    double At(const Vec &P) const
    {
        const double L = S.Of.Long;
        double D = Palm(P);
        const double Base = P.Y - S.Joint[Middle][0].Y;
        const double Web = L * Mix(.052, .004, Smooth(.015 * L, .115 * L, Base));
        double Four = 1e9;
        if (Cut == ECut::Mitt)
            Four = Room(P);
        else
            for (int I = Index; I <= Little; ++I)
                Four = I == Index ? Finger(P, I) : Blend(Four, Finger(P, I), Web);
        D = Blend(D, Four, L * Mix(.050, .012, Smooth(.02 * L, .12 * L, Base)));
        // The thumb leaves the web and never touches the others.
        const Vec &C = S.Joint[Thumb][0], &M = S.Joint[Thumb][1];
        const double Far = Dot(P - C, S.Along[Thumb]) - Length(M - C);
        D = Blend(D, Finger(P, Thumb), L * Mix(.05, .006, Smooth(-.02 * L, .07 * L, Far)));
        // A continuous pad softens the four ridges behind the knuckles.
        // Keep the palm and finger webs clear so the grip is unchanged.
        if (Cut == ECut::Skin && S.Of.Relief < 1. && P.X > 0. && P.Y > 0. && P.Y < .50 * L)
        {
            const double Back = Egg(P, {-.022 * L, .025 * L, .012 * L}, {.113 * L, .60 * L, .225 * L * S.Of.Wide});
            const double Cover = (1. - S.Of.Relief) * Smooth(.006 * L, .045 * L, P.X) *
                                 Smooth(0., .16 * L, P.Y) * Smooth(.50 * L, .425 * L, P.Y) *
                                 Smooth(.181 * L, .111 * L, std::abs(P.Z));
            D = Mix(D, Blend(D, Back, .044 * L), Cover);
        }
        D -= Pad;
        if (Cut != ECut::Mitt)
            D += Detail(P);
        return D;
    }
    Vec Normal(const Vec &P) const
    {
        // A softer back picks up the light across the knuckles as a group.
        // Keep the true surface and the fine normals at the nails and web.
        const double L = S.Of.Long;
        const double Soft = Cut == ECut::Skin ? (1. - S.Of.Relief) * Smooth(.009, .044, P.X / L) *
                            Smooth(.21, .39, P.Y / L) * Smooth(.58, .48, P.Y / L) : 0.;
        const double E = Mix(.0022, .035, Soft) * L;
        return Unit({At(P + Vec{E, 0, 0}) - At(P - Vec{E, 0, 0}), At(P + Vec{0, E, 0}) - At(P - Vec{0, E, 0}),
                     At(P + Vec{0, 0, E}) - At(P - Vec{0, 0, E})});
    }
    // Walk out from a point inside until the surface. Plates, rings, nails and
    // straps are laid on like this.
    Vec Out(Vec P, const Vec &Way, double Lift = 0.) const
    {
        for (int I = 0; I < 40; ++I)
        {
            const double D = At(P);
            if (std::abs(D) < .003)
                break;
            P = P - Way * (D * .9);
        }
        return P + Way * Lift;
    }

    // Sinews, folds and the lines of the hand. A little is enough to read.
    double Detail(const Vec &P) const
    {
        const double L = S.Of.Long;
        const bool Worn = Cut != ECut::Skin;
        double D = 0;
        for (int I = Index; I <= Little; ++I)
        {
            const Vec Q = P - S.Joint[I][1];
            const double Y = Dot(Q, S.Along[I]), U = Dot(Q, S.Up[I]), Z = Dot(Q, S.Axis[I]), R = S.Radius[I][1];
            if (std::abs(Z) > 1.6 * R)
                continue;
            const double Bone = length(I, 1);
            if (U > 0 && std::abs(Y) < 1.4 * R)
                D += .0015 * L * Smooth(.1 * R, .8 * R, U) * Bell(Y, 0, .50 * R) * std::sin(Y / R * 9.);
            if (U < 0)
                D += .0050 * L * Smooth(0., .5 * R, -U) *
                     (Bell(Y, 0., .13 * R) + .7 * Bell(Y, Bone, .12 * R) + .8 * Bell(Y, -.60 * length(I, 0), .13 * R));
            const double Back = Dot(P - S.Joint[I][0], {0, 1, 0});
            if (!Worn && P.X > 0 && Back < .02 * L && Back > -.36 * L)
            {
                const double Line = P.Z - Mix(S.Joint[I][0].Z, S.Joint[I][0].Z * .42, Clamp(-Back / (.36 * L)));
                D -= S.Of.Relief * .0052 * L * Bell(Line, 0, .016 * L) * Smooth(.02 * L, -.05 * L, Back) * Smooth(-.36 * L, -.18 * L, Back);
            }
        }
        // Leather gathers above the wrist and across the ball of the thumb.
        if (Worn)
        {
            const double Q = P.Y / L, Z = P.Z / L;
            return D * 1.25 + .0030 * L * (Bell(Q, .035, .055) * std::sin(Q * 150. + 1.7 * std::sin(Z * 19.) + (P.X > 0 ? 0. : 2.)) +
                                           .8 * Bell(Q, .27, .11) * Bell(Z, .13, .09) * std::sin(Q * 62. - Z * 78.));
        }
        if (P.X < 0 && P.Y > .05 * L && P.Y < .52 * L)
        {
            const double Y = P.Y / L, Z = P.Z / (L * S.Of.Wide), In = Smooth(-.02 * L, -.05 * L, P.X);
            const double Life = std::hypot(Y - .16, Z - .15) - .185;
            const double Head = Y - (.355 + .28 * Z), Heart = Y - (.425 - .16 * Z - 1.1 * (Z - .02) * (Z - .02));
            D += .0045 * L * In *
                 (Bell(Life, 0, .013) * Smooth(.03, .10, Y) * Smooth(.13, .08, Z) + .7 * Bell(Head, 0, .012) * Smooth(-.10, -.04, Z) * Smooth(.13, .09, Z) +
                  .8 * Bell(Heart, 0, .012) * Smooth(.09, .04, Z));
        }
        return D;
    }
    // How deep in a fold a point is, for paint. Zero is open skin.
    double Crease(const Vec &P) const { return Clamp(Detail(P) / (.0045 * S.Of.Long)); }

    double length(int I, int K) const { return Length(S.Joint[I][K + 1] - S.Joint[I][K]); }

    const Skeleton &S;
    const ECut Cut;
    const double Pad, Sleeve;
};

// Say which joints a point on the skin follows.
inline Weight Bind(const Skeleton &S, const Vec &P, bool Mitt = false, bool Short = false)
{
    const double L = S.Of.Long;
    Weight W;
    // The two nearest fingers.
    double Near = 1e9, Next = 1e9;
    int A = Middle, B = Middle;
    for (int I = Index; I <= Little; ++I)
    {
        // Straight back into the palm, and from the knuckle down the finger.
        const double D = std::min(Flesh::Cone(P, S.Joint[I][0] - Vec{0, .30 * L, 0}, S.Joint[I][0], 0, 0),
                                  Flesh::Cone(P, S.Joint[I][0], S.Joint[I][3], 0, 0)) / S.Radius[I][1];
        if (D < Near)
        {
            Next = Near;
            B = A;
            Near = D;
            A = I;
        }
        else if (D < Next)
        {
            Next = D;
            B = I;
        }
    }
    // Four fingers in one room turn about the longest.
    if (Mitt)
        A = B = Middle;
    const auto Past = [&](int I, int K, double Back, double Ahead) {
        const double Y = Dot(P - S.Joint[I][K], S.Along[I]);
        // Skin on the back starts to turn earlier than the pad under it.
        const double U = Clamp(Dot(P - S.Joint[I][K], S.Up[I]) / S.Radius[I][K], -1., 1.);
        return Smooth(-Back * S.Radius[I][K], Ahead * S.Radius[I][K], Y - .12 * U * S.Radius[I][K]);
    };
    W.Digit = int8_t(A);
    W.Second = int8_t(B);
    W.Root = float(Past(A, 0, .85, .95));
    W.Mid = float(Past(A, 1, .72, .72));
    W.Tip = float(Past(A, 2, .62, .62));
    const double Up = Smooth(.12 * L, .42 * L, P.Y);
    W.Fold = float(FoldShare(A) * Up);
    W.OtherRoot = float(Past(B, 0, .85, .95));
    W.OtherFold = float(FoldShare(B) * Up);
    // In a web both fingers pull. Behind the knuckles the palm is one piece.
    const double Room = Mix(.60, .12, Smooth(.04 * L, .20 * L, P.Y - S.Joint[Middle][0].Y));
    W.Other = float(.5 * Smooth(Room, 0., Mitt ? 1e9 : Next - Near));

    // The thumb takes over from the palm across its whole ball.
    const Vec &C = S.Joint[Thumb][0], &M = S.Joint[Thumb][1];
    const double Own = Flesh::Cone(P, C, S.Joint[Thumb][3], .062 * L, .045 * L);
    const Vec Q = P - Mix(C, Vec{0, .1 * L, .05 * L}, .35);
    const double Palm = std::min({Flesh::Cone(P, S.Joint[Index][0], S.Joint[Index][3], .062 * L, .045 * L),
                                 Flesh::Cone(P, {0, .02 * L, .02 * L}, S.Joint[Index][0], .062 * L, .062 * L),
                                 Flesh::Cone(P, {0, .02 * L, 0}, S.Joint[Middle][0], .062 * L, .062 * L)});
    const double Ahead = Dot(Q, S.Along[Thumb]);
    double T = Smooth(-.09 * L, .09 * L, Palm - Own) * Smooth(-.09 * L, .15 * L, Ahead);
    const double Clear = Dot(P - M, S.Along[Thumb]);
    if (Own < .06 * L)
        T = std::max(T, Smooth(-.12 * L, .03 * L, Clear) * Smooth(.06 * L, .0, Own));
    if (T > 0.)
    {
        if (T >= .999)
        {
            W = Weight();
            W.Digit = W.Second = int8_t(Thumb);
            W.Root = 1.f;
            W.Mid = float(Past(Thumb, 1, .75, .75));
            W.Tip = float(Past(Thumb, 2, .62, .62));
        }
        else
        {
            // The finger's own turn has not begun this near to the thumb.
            W = Weight();
            W.Digit = W.Second = int8_t(Thumb);
            W.Root = float(T);
            W.Mid = float(Past(Thumb, 1, .75, .75) * T);
        }
    }
    // Bare skin has turned with the arm by the time it meets it.
    W.Stub = float(Short ? Smooth(.15 * L, -.025 * L, P.Y) : Smooth(.03 * L, -.10 * L, P.Y));
    return W;
}

struct Vertex
{
    Vec P, N;
    Weight W;
};

// Walk downhill in a few numbers, with smaller and smaller steps.
template <size_t N, class F>
double Settle(std::array<double, N> &X, const std::array<double, N> &Low, const std::array<double, N> &High, double Step, const F &Cost)
{
    double Best = Cost(X);
    for (; Step > .4; Step *= .5)
        for (int Round = 0; Round < 24; ++Round)
        {
            const double Before = Best;
            for (size_t I = 0; I < N; ++I)
                for (double Way : {-1., 1.})
                {
                    std::array<double, N> Y = X;
                    Y[I] = Clamp(X[I] + Way * Step, Low[I], High[I]);
                    const double C = Cost(Y);
                    if (C < Best)
                    {
                        Best = C;
                        X = Y;
                    }
                }
            if (Best >= Before)
                break;
        }
    return Best;
}

// The thumb as numbers: away from the fingers, around to the palm, turned
// about itself, and its two joints.
using Reach = std::array<double, 5>;
constexpr Reach ThumbLow{8, -10, -70, 0, 0}, ThumbHigh{88, 110, 10, 62, 78};
inline void Aim(Pose &P, const Reach &R)
{
    const double Out = Rad(R[0]), Round = Rad(R[1]);
    P.Reach = {-std::sin(Out) * std::sin(Round), std::cos(Out), std::sin(Out) * std::cos(Round)};
    const Vec From = Unit({-.30, .74, .60});
    P.Face = Turn::About(P.Reach, Rad(R[2])) * (Turn::Between(From, P.Reach) * Unit({.55, -.22, .80}));
    P.Finger[Thumb].Mid = R[3];
    P.Finger[Thumb].Tip = R[4];
}

// Where a shaft comes to rest against the palm.
inline Shaft Held(const Flesh &F, double Radius)
{
    const Build &B = F.S.Of;
    Shaft S;
    S.Radius = Radius;
    // A mitt folds along one line and holds the shaft along it.
    const double Slant = Rad(B.Slant * (F.Cut == Flesh::ECut::Mitt ? .2 : 1.));
    S.Axis = {0, std::sin(Slant), std::cos(Slant)};
    double Low = 0, High = .2 * B.Long;
    for (int K = 0; K < 14; ++K)
    {
        const double X = (Low + High) * .5;
        double Gap = 1e9;
        for (int I = -5; I <= 3; ++I)
            Gap = std::min(Gap, F.Palm(Vec{-X - Radius, B.Seat * B.Long, 0} + S.Axis * (I * .022 * B.Long)) - F.Pad - Radius);
        (Gap < -.012 * B.Long ? Low : High) = X;
    }
    S.At = {-High - Radius, B.Seat * B.Long, 0};
    return S;
}

// How far one finger reaches into another. Below zero they overlap.
inline double Apart(const Skeleton &S, const std::array<Vec, 4> &A, int I, int K, const std::array<Vec, 4> &B, int J, int M, double Padding)
{
    double U, V;
    const double D = Between(A[K], A[K + 1], B[M], B[M + 1], U, V);
    return D - (Mix(S.Radius[I][K], S.Radius[I][K + 1], U) + Mix(S.Radius[J][M], S.Radius[J][M + 1], V)) * .97 - 2. * Padding;
}

// Close every finger until it touches what it holds, joint by joint, and lay
// the thumb around the other side.
inline Pose Close(const Flesh &F, double Radius)
{
    const Skeleton &S = F.S;
    const double Padding = F.Pad;
    const Shaft Bar = Held(F, Radius);
    Pose P = Fist();
    P.Cup = 4;
    const bool Mitt = F.Cut == Flesh::ECut::Mitt;
    const auto Touch = [&](int I, double Pose::Bend::*Joint, double Limit, int Bone) {
        double Low = Bone ? 4. : 6., High = Limit;
        for (int K = 0; K < 18; ++K)
        {
            const double Angle = (Low + High) * .5;
            P.Finger[I].*Joint = Angle;
            const auto C = Chain(S, Bones(S, P), I);
            const double Wool = Padding * (Mitt ? 2. : 1.);
            const bool In = Bar.Gap(C[Bone], C[Bone + 1], S.Radius[I][Bone] * .97 + Wool, S.Radius[I][Bone + 1] * .97 + Wool) < -.05;
            (In ? High : Low) = Angle;
        }
        P.Finger[I].*Joint = Low;
    };
    std::array<std::array<Vec, 4>, Digits> Others;
    for (int I = Index; I <= Little; ++I)
        P.Finger[I] = {40, 0, 0, 0};
    for (int I = Index; I <= Little; ++I)
    {
        // In a mitt the four fingers close as one.
        if (Mitt && I != Middle)
            continue;
        Touch(I, &Pose::Bend::Root, 88, 0);
        Touch(I, &Pose::Bend::Mid, MidLimit, 1);
        Touch(I, &Pose::Bend::Tip, 70, 2);
    }
    for (int I = Index; I <= Little; ++I)
    {
        if (Mitt)
            P.Finger[I] = P.Finger[Middle];
        Others[I] = Chain(S, Bones(S, P), I);
    }
    const auto Cost = [&](const Reach &R) {
        Pose Try = P;
        Aim(Try, R);
        const auto C = Chain(S, Bones(S, Try), Thumb);
        double Sum = 0;
        for (int K = 0; K < 3; ++K)
        {
            const double G = Bar.Gap(C[K], C[K + 1], S.Radius[Thumb][K] * (K ? .97 : .7) + Padding, S.Radius[Thumb][K + 1] * .97 + Padding);
            // Around a thin shaft it lies on the fingers instead.
            double Near = G;
            for (int I = Index; I <= Ring && K; ++I)
                for (int J = 0; J < 3; ++J)
                {
                    const double D = Apart(S, C, Thumb, K, Others[I], I, J, Padding * .5);
                    Near = std::min(Near, D);
                    if (D < 0)
                        Sum += 60. * D * D;
                }
            Sum += (G < 0 ? 60. * G * G : 0.) + (K == 2 ? 1.5 : K ? .6 : .02) * Near * Near;
        }
        // Its pad presses on the shaft, across from the middle finger.
        const Vec Side = Unit(C[3] - Bar.At - Bar.Axis * Dot(C[3] - Bar.At, Bar.Axis));
        Vec Up = S.Up[Thumb];
        Follow(S, Bones(S, Try), Thumb, 1, 1, 1, 0, C[3], Up);
        Sum += 4. * (1. - Dot(Up, Side));
        Sum += .15 * std::pow((C[3].Z - .035 * S.Of.Long) / S.Of.Long * 33., 2);
        for (int K = 2; K < 5; ++K)
            Sum += .0006 * std::pow(R[K] - (K == 2 ? -30 : 26), 2);
        return Sum;
    };
    Reach R{62, 62, -30, 30, 34};
    Settle(R, ThumbLow, ThumbHigh, 16., Cost);
    Aim(P, R);
    return P;
}

// A mitt has one room for four fingers. They go where the straightest goes.
inline Pose Mitten(Pose P)
{
    // Give the thumb room to pass over the wool as the fingers uncurl.
    const Turn Lift = Turn::About({0, 0, 1}, Rad(P.ThumbLift));
    P.Reach = Lift * P.Reach;
    P.Face = Lift * P.Face;
    Pose::Bend All = P.Finger[Middle];
    if (P.Finger[Index].Mid + 25 < All.Mid)
        All = P.Finger[Index];
    All.Root = std::min(All.Root, 82.);
    All.Tip = std::min(All.Tip, 46.);
    for (int I = Index; I <= Little; ++I)
        P.Finger[I] = All;
    return P;
}

// Several poses at once, each with its strength. What they leave belongs to
// the first one.
struct Part
{
    double Strength;
    Pose Of;
};
inline Pose Blend(const Pose &Base, const std::vector<Part> &Parts)
{
    double Sum = 0, Done = 0;
    for (const Part &One : Parts)
        Sum += std::max(One.Strength, 0.);
    const double Scale = Sum > 1. ? 1. / Sum : 1.;
    Pose P = Base;
    Done = std::max(1. - Sum, 0.);
    for (const Part &One : Parts)
        if (const double Share = std::max(One.Strength, 0.) * Scale; Share > 0.)
        {
            Done += Share;
            P = Mix(P, One.Of, Share / Done);
        }
    return P;
}

// On the way from one pose to another the thumb steps aside for the fingers.
inline Pose Clear(const Skeleton &S, const Pose &Want, double Padding)
{
    std::array<std::array<Vec, 4>, Digits> Others;
    const Bones Set(S, Want);
    for (int I = Index; I <= Little; ++I)
        Others[I] = Chain(S, Set, I);
    const auto Give = [&](const std::array<double, 4> &X) {
        Pose P = Want;
        const Turn Aside = Turn::About(Unit(Cross(Unit(Want.Reach), {-1, 0, 0})), Rad(X[0])) * Turn::About({0, 1, 0}, Rad(X[1]));
        P.Reach = Aside * Unit(Want.Reach);
        P.Face = Aside * Unit(Want.Face);
        P.Finger[Thumb].Mid += X[2];
        P.Finger[Thumb].Tip += X[3];
        return P;
    };
    const auto Cost = [&](const std::array<double, 4> &X) {
        const Pose P = Give(X);
        const auto C = Chain(S, Bones(S, P), Thumb);
        double Sum = 0;
        for (int K = 1; K < 3; ++K)
            for (int I = Index; I <= Little; ++I)
                for (int J = 0; J < 3; ++J)
                    if (const double D = Apart(S, C, Thumb, K, Others[I], I, J, Padding); D < 0)
                        Sum += D * D;
        for (double A : X)
            Sum += .00002 * A * A;
        return Sum;
    };
    std::array<double, 4> X{0, 0, 0, 0};
    const double Mid = Want.Finger[Thumb].Mid, Tip = Want.Finger[Thumb].Tip;
    Settle(X, {-20, -30, std::min(-Mid, 0.), std::min(-Tip, 0.)}, {45, 30, std::max(62 - Mid, 0.), std::max(78 - Tip, 0.)}, 8., Cost);
    return Give(X);
}

// The same pose in a glove of this cut.
inline Pose Fit(const Flesh &F, const Pose &P)
{
    return Clear(F.S, F.Cut == Flesh::ECut::Mitt ? Mitten(P) : P, F.Pad);
}

// The surface of a field as a mesh. A net of nearly square cells, with one
// point in every cell that the surface crosses.
struct Skin
{
    std::vector<Vertex> Points;
    std::vector<int> Index;

    void Cast(const Flesh &F)
    {
        Cast(F, [](int Count, const auto &Job) {
            for (int I = 0; I < Count; ++I)
                Job(I);
        });
    }
    // Each runs a job for every number below Count, on as many threads as it likes.
    template <typename Each> void Cast(const Flesh &F, Each Spread)
    {
        const double L = F.S.Of.Long, Cell = .015 * L, Room = .02 * L + F.Pad + Cell * 2;
        // Around every bone, and a piece of the forearm.
        Vec Low{-.14 * L, -.30 * L, -.22 * L}, High{.13 * L, .1 * L, .22 * L};
        for (int I = 0; I < Digits; ++I)
            for (int K = 0; K < 4; ++K)
            {
                const Vec &J = F.S.Joint[I][K];
                const double R = F.S.Radius[I][0] * 1.7;
                Low = {std::min(Low.X, J.X - R), Low.Y, std::min(Low.Z, J.Z - R)};
                High = {std::max(High.X, J.X + R), std::max(High.Y, J.Y + R), std::max(High.Z, J.Z + R)};
            }
        Low = Low - Vec{Room, 0, Room};
        High = High + Vec{Room, Room, Room};
        const int Nx = int((High.X - Low.X) / Cell) + 2, Ny = int((High.Y - Low.Y) / Cell) + 2, Nz = int((High.Z - Low.Z) / Cell) + 2;
        std::vector<float> D(size_t(Nx) * Ny * Nz, 1e3f);
        const auto At = [&](int I, int J, int K) { return (size_t(K) * Ny + J) * Nx + I; };
        const auto Place = [&](double I, double J, double K) { return Low + Vec{I, J, K} * Cell; };
        constexpr int B = 6;
        Spread((Nz + B - 1) / B, [&](int Slab) {
            const int K0 = Slab * B;
            for (int J0 = 0; J0 < Ny; J0 += B)
                for (int I0 = 0; I0 < Nx; I0 += B)
                {
                    const double Half = (B - 1) * .5, Middle = F.At(Place(I0 + Half, J0 + Half, K0 + Half));
                    const bool Skip = std::abs(Middle) > Cell * (B * .5 + 1.) * 1.7321 * 1.35;
                    for (int K = K0; K < std::min(K0 + B, Nz); ++K)
                        for (int J = J0; J < std::min(J0 + B, Ny); ++J)
                            for (int I = I0; I < std::min(I0 + B, Nx); ++I)
                                D[At(I, J, K)] = float(Skip ? Middle : F.At(Place(I, J, K)));
                }
        });
        std::vector<int> Cells(D.size(), -1);
        for (int K = 0; K + 1 < Nz; ++K)
            for (int J = 0; J + 1 < Ny; ++J)
                for (int I = 0; I + 1 < Nx; ++I)
                {
                    float C[8];
                    int In = 0;
                    for (int N = 0; N < 8; ++N)
                        In += (C[N] = D[At(I + (N & 1), J + (N >> 1 & 1), K + (N >> 2))]) < 0;
                    if (In == 0 || In == 8)
                        continue;
                    Vec Sum;
                    int Count = 0;
                    for (int N = 0; N < 8; ++N)
                        for (int Bit : {1, 2, 4})
                            if (!(N & Bit) && (C[N] < 0) != (C[N | Bit] < 0))
                            {
                                const double T = C[N] / (C[N] - C[N | Bit]);
                                Sum = Sum + Vec{(N & 1) + (Bit == 1 ? T : 0), (N >> 1 & 1) + (Bit == 2 ? T : 0), (N >> 2) + (Bit == 4 ? T : 0)};
                                ++Count;
                            }
                    Vertex X;
                    X.P = Place(I, J, K) + Sum * (Cell / Count);
                    Cells[At(I, J, K)] = int(Points.size());
                    Points.push_back(X);
                }
        Spread(int(Points.size()), [&](int I) {
            Vertex &X = Points[I];
            X.N = F.Normal(X.P);
            // Settle on the true surface.
            X.P = X.P - X.N * Clamp(F.At(X.P), -.5 * Cell, .5 * Cell);
            X.W = Bind(F.S, X.P, F.Cut == Flesh::ECut::Mitt, F.Sleeve < .2);
        });
        for (int K = 1; K + 1 < Nz; ++K)
            for (int J = 1; J + 1 < Ny; ++J)
                for (int I = 1; I + 1 < Nx; ++I)
                {
                    const bool In = D[At(I, J, K)] < 0;
                    const auto Face = [&](int A, int B0, int C, int E, bool Out) {
                        if (A < 0 || B0 < 0 || C < 0 || E < 0)
                            return;
                        // Unreal draws a face whose points run the other way.
                        if (Out)
                            Index.insert(Index.end(), {A, C, B0, B0, C, E});
                        else
                            Index.insert(Index.end(), {A, B0, C, B0, E, C});
                    };
                    if (In != (D[At(I + 1, J, K)] < 0))
                        Face(Cells[At(I, J - 1, K - 1)], Cells[At(I, J, K - 1)], Cells[At(I, J - 1, K)], Cells[At(I, J, K)], In);
                    if (In != (D[At(I, J + 1, K)] < 0))
                        Face(Cells[At(I - 1, J, K - 1)], Cells[At(I - 1, J, K)], Cells[At(I, J, K - 1)], Cells[At(I, J, K)], In);
                    if (In != (D[At(I, J, K + 1)] < 0))
                        Face(Cells[At(I - 1, J - 1, K)], Cells[At(I, J - 1, K)], Cells[At(I - 1, J, K)], Cells[At(I, J, K)], In);
                }
    }
};
} // namespace Hand

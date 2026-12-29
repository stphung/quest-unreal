// The unarmoured riding coat. Exercise the same pins, split and contact
// envelopes as the game, with the wind turned off to isolate each response.
#include "../Source/Quest/SplitHem.h"
#include <cstdio>
#include <limits>

namespace
{
using namespace Cloth;
using Hem = SplitHem;
constexpr int Lead = Hem::At(0, Hem::Rows - 1), Rear = Hem::Count - 1;
int Failures = 0;

void Check(bool Good, const char *Message, float Value)
{
    if (!Good)
    {
        ++Failures;
        std::printf("FAILED tunic: %s (%.3f)\n", Message, Value);
    }
}

Hem::Grid Pattern()
{
    // Short sides, two turned front corners. Measure down from the belt.
    Hem::Grid Cut;
    for (int I = 0; I < Hem::Across; ++I)
    {
        const float A = I * 6.2831853f / (Hem::Across - 1);
        const float X = std::sin(A), Y = std::cos(A);
        for (int J = 0; J < Hem::Rows; ++J)
        {
            const float T = float(J) / (Hem::Rows - 1);
            const float H = T * (2.f - T);
            const float Lip = std::max(0, J - Hem::Seam) * .7f;
            Cut[Hem::At(I, J)] = {X * (13.f + 12.f * H) + (I == 0 ? Lip : I == Hem::Across - 1 ? -Lip : 0.f),
                                  Y * (15.f + 9.f * H) + 3.f - 5.f * H,
                                  29.f - (28.f + 9.f * Y * Y) * T};
        }
    }
    return Cut;
}

float Difference(const Hem::Grid &A, const Hem::Grid &B, int End = Hem::Count)
{
    float D = 0;
    for (int K = 0; K < End; ++K)
    {
        const float Distance = Length(A[K] - B[K]);
        if (!std::isfinite(Distance))
            return std::numeric_limits<float>::infinity();
        D = std::max(D, Distance);
    }
    return D;
}

Stride At(float Time)
{
    const float Yaw = std::clamp((Time - 4.f / 3.f) * 4.6875f, 0.f, 1.25f);
    const float Lift = std::max(0.f, 1.f - std::abs(Time - 3.f) * 2.f);
    const float Angle = Lift * 1.13f;
    const Frame Hips{{0, std::clamp(Time - .6f, 0.f, 1.f) * 132.f, 116},
                     {std::cos(Yaw), std::sin(Yaw), 0}, {-std::sin(Yaw), std::cos(Yaw), 0}};
    return {Hips, {28, 0, 26}, {32, 2, -12}, {-27, -11, 5}, {{11, 0, 0}, {-11, 0, 0}},
            {{12, 55 * std::sin(Angle), -55 * std::cos(Angle)}, {-12, -8, -54}}};
}

struct Walk
{
    std::vector<Hem::Grid> Frames;
    float Turn = 0;
    Walk(int Rate, bool Calm = false, double Begin = 0.)
    {
        Hem Coat;
        Coat.Sew(Pattern());
        const Air Still{0, 0, Calm};
        float Pinned = 0, Through = 0, Gap = 100, Seam = 0, Stretch = 0;
        bool Finite = true;
        for (int F = 0; F <= 5 * Rate; ++F)
        {
            const double Time = double(F) / Rate;
            const auto Body = At(float(Time));
            Coat.Follow(Begin + Time, 0, Body, Still);
            const auto &P = Coat.Points;
            Pinned = std::max(Pinned, Difference(P, Coat.Cut, Hem::Pinned));
            for (int J = 2; J <= Hem::Seam; ++J)
                Seam = std::max(Seam, Length(P[Hem::At(0, J)] - P[Hem::At(Hem::Across - 1, J)]));
            Gap = std::min(Gap, P[Lead].X - P[Rear].X);
            for (int K = Hem::Pinned; K < Hem::Count; ++K)
            {
                Finite &= std::isfinite(Length(P[K]));
                for (int A : {K - Hem::Across, K - 1})
                    if (A != K - 1 || K % Hem::Across)
                        Stretch = std::max(Stretch, Length(P[K] - P[A]) / Length(Coat.Cut[K] - Coat.Cut[A]));
                const int S = P[K].X < 0;
                const Vec Leg = Body.Knee[S] - Body.Thigh[S], D = P[K] - Body.Thigh[S];
                const float U = std::clamp(Dot(D, Leg) / Dot(Leg, Leg), 0.f, 1.f);
                Vec Off = D - Leg * U;
                Off.Y *= .715f;
                const float Radius = Leg.Y >= 27.f ? 12.25f : 10.f;
                Through = std::max(Through, Radius - 1.8f * U - Length(Off));
            }
            Frames.push_back(P);
            if (Time >= 1.35 && Time <= 2.)
                Turn = std::max(Turn, Difference(P, Frames[Rate / 2]));
        }
        Check(Finite && Pinned == 0, "invalid point or loose waistband, cm", Pinned);
        Check(Seam < .001f && Gap >= 1.f, "seam tore or the lips crossed, cm", Gap);
        Check(Through < .2f, "entered a moving thigh, cm", Through);
        Check(Stretch < 1.15f, "stretched thread, ratio", Stretch);
        const auto &Rest = Frames[Rate / 2], &Step = Frames[3 * Rate];
        const float Open = Length(Step[Lead] - Rest[Lead]) - Length(Step[Rear] - Rest[Rear]);
        Check(Open > 2.f, "the leading edge did not lift independently, cm", Open);
        const float Settled = Difference(Frames[5 * Rate - Rate / 4], Frames.back());
        Check(Settled < .05f, "did not settle after stopping, cm", Settled);
        const float Drift = Difference(Rest, Frames.back());
        Check(Drift < 1.4f, "settled outside the original folds, cm", Drift);
    }
};

void Contact()
{
    // Bring the forearm and pommel in against opposite side panels without
    // moving the belt. A cloth that only follows the legs will miss both.
    Hem Coat;
    Coat.Sew(Pattern());
    Stride Body = At(0);
    const Air Still{0, 0, false};
    Body.Pommel = {-40, -8, 6};
    Body.Elbow = {38, 1, 22};
    Body.Hand = {38, 3, -13};
    Coat.Follow(0., 0, Body, Still);
    const auto Rest = Coat.Points;
    for (int I = 1; I <= 30; ++I)
    {
        const float T = float(I) / 30;
        Body.Pommel.X = -40.f + 14.f * T;
        Body.Elbow.X = Body.Hand.X = 38.f - 12.f * T;
        Coat.Follow(I / 60., 0, Body, Still);
    }
    const int Hilt = Hem::At(17, 6), Sleeve = Hem::At(6, 5);
    const float Left = Coat.Points[Hilt].X - Rest[Hilt].X;
    const float Right = Rest[Sleeve].X - Coat.Points[Sleeve].X;
    Check(Left > 2.f, "the hilt went through the wool, cm", Left);
    Check(Right > 1.f, "the forearm went through the wool, cm", Right);
    // With the sword hung from the belt the pommel is far above the hem.
    // The crossguard still presses the back of the same panel inwards.
    Body = At(0);
    Body.Pommel = {-27, 22, 23};
    Coat.Follow(1., 1, Body, Still);
    const int AtGuard = Hem::At(16, 6);
    const float Hanging = Coat.Points[AtGuard].X;
    Body.Crossguard = {-27, -16, 2};
    Body.Hilt = {-27, 1, 11};
    for (int I = 1; I <= 36; ++I)
        Coat.Follow(1. + I / 60., 1, Body, Still);
    const float Tuck = Coat.Points[AtGuard].X - Hanging;
    Check(Tuck > 2.f, "the stowed crossguard went through the wool, cm", Tuck);
    // The sword arm can swing past a stowed weapon or pass over the
    // other hip when wielding a spear. Sample it separately from the grip.
    Body = At(0);
    Body.Pommel = {-40, -8, 6};
    Body.SwordElbow = {-40, 1, 22};
    Body.SwordHand = {-40, 3, -13};
    Coat.Follow(2., 2, Body, Still);
    const int SwordSide = Hem::At(18, 5);
    const float Outside = Coat.Points[SwordSide].X;
    for (int I = 1; I <= 30; ++I)
    {
        Body.SwordElbow.X = Body.SwordHand.X = -40.f + .5f * I;
        Coat.Follow(2. + I / 60., 2, Body, Still);
    }
    const float Press = Coat.Points[SwordSide].X - Outside;
    Check(Press > 1.f, "the sword arm passed through the side seam, cm", Press);
    // The centre of the descending pommel can land between threads.
    // A tight fold yields only while there is room above the trousers.
    Body.Pommel = {-18, 15, 2};
    Coat.Follow(3., 3, Body, Still);
    const float Fold = -Coat.UnderGrip({-16, 12, 2}, 7).Y;
    Check(Fold > 1.5f && Fold < 2.8f, "lining missed the descending pommel, cm", Fold);
    Check(Length(Coat.UnderGrip({-16, 8, 2}, 7)) == 0 && Length(Coat.UnderGrip({-16, 12, 18}, 7)) == 0,
          "pressed the trousers or a distant fold", 0);
    Body.Pommel = {-23, 4, 10};
    Body.Hand = {23, 3, 20};
    Coat.Follow(4., 4, Body, Still);
    const float Handle = Coat.AtSide({-19, 2, 10}), Palm = Coat.AtSide({19, 8, 14});
    Check(Handle > .6f && Handle <= 1.1f && Palm < -.3f && Palm >= -1.5f,
          "missed the short handle or palm between samples, cm", Handle - Palm);
    Check(Coat.AtSide({-15, 4, 10}) == 0 && Coat.AtSide({19, -10, 14}) == 0,
          "a hand pulled a distant fold", 0);
    // The belt may carry a pouch or just a buckle. Fold the cloth in
    // under the actual leather, with no pull on the opposite hip.
    const Vec Folded{-15, -20, 141};
    Check(Coat.UnderBelt(Folded) == 0, "an empty belt pressed on the coat", 0);
    Coat.Belt.Clear(120, 165);
    Coat.Belt.Mark(Coat.OnBelt({-15, -17, 141}));
    Coat.Belt.Finish();
    const float Back = Coat.UnderBelt(Folded);
    Check(Back > 2.5f && Back < 3.5f, "the pouch went through the back pleat, cm", Back);
    Check(Coat.UnderBelt({15, -20, 141}) == 0 && Coat.UnderBelt({-15, -15, 141}) == 0,
          "pouch moved cloth clear of the belt", 0);
    // Megingjord bears diagonally against the hip. Test the visible face
    // and the opposite corner in the same frame as the moving clasp.
    Coat.Clasp = true;
    Coat.Belt.Clear(102, 165);
    Coat.Belt.Mark(Coat.OnBelt({-20, -15, 120}));
    Coat.Belt.Finish();
    const float Side = Coat.UnderBelt({-22, -16.5f, 120});
    Check(Side > 3.5f && Side < 4.f && Coat.Inward().X > .7f, "missed the angled belt clasp, cm", Side);
    Check(Coat.UnderBelt({20, -15, 120}) == 0 && Coat.UnderBelt({-44, -33, 120}) <= 4.6f,
          "clasp overcompressed a fold", 0);
    Check(Difference(Coat.Cut, Coat.Points, Hem::Pinned) == 0, "contact loosened the belt", 0);
}

void Crease()
{
    // The grip presses two threads past one another. They should slip
    // around the grip without pushing either one back into it.
    const Vec Bias{.6f, 1.8f, -2.f};
    Vec Across{1.f, -.7f, 1.f};
    for (int I = 0; I < 6; ++I)
        Across += Hem::Unfold(Across, Bias, -21.f) * 2.f;
    const float Span = Dot(Across, Bias) / Dot(Bias, Bias);
    Check(Span > .45f && Span <= .5f && Across.X == 1.f, "turned a fold inside out under the hilt", Span);
    Check(Length(Hem::Unfold(Bias, Bias, -16.f)) == 0 && Length(Hem::Unfold({}, {}, -21.f)) == 0,
          "moved a straight or empty thread", 0);
}

void TwoHands()
{
    Hem Coat;
    Coat.Sew(Pattern());
    Stride Body = At(0);
    Body.Hand = {-2, 20, 0};
    Body.Pommel = {0, 7, -9};
    const Vec Tip{1, 21, -9};
    Coat.Follow(0., 0, Body, {});
    const auto A = Coat.AroundGrip(Tip, 7, true), B = Coat.AroundGrip({-1, 21, -9}, 7, false);
    Check(A.X > 4 && B.X < -4 && A.Z > 0 && B.Z > 0, "two-handed grip caught the split, cm", A.X - B.X);
    Check(A.Y < -2 && Tip.Y + A.Y > 12, "lining did not fit between palm and thigh, cm", A.Y);
    Check(Coat.AroundGrip(Tip, Hem::Seam, true).X == 0, "grip opened the sewn edge", 0);
    Body.Knee[0].Y = 56;
    Coat.Follow(.1, 0, Body, {});
    Check(Length(Coat.AroundGrip(Tip, 7, true)) == 0, "pressed through the raised leg", 0);
    Body.Pommel = {-12, 15, 0};
    Body.Hand = {-17, 30, 6};
    Coat.Follow(.15, 0, Body, {});
    const Vec Edge{-11, 14, 0};
    const Vec Roll = Coat.UnderGrip(Edge, 7);
    Check(Roll.Z > 1.f && Roll.Z < 1.9f && Roll.Y < -2.f, "pommel missed the turned hem, cm", Roll.Z);
    Check(Coat.UnderGrip(Edge, Hem::Seam).Z == 0, "pommel lifted the closed seam, cm", 0);
    Body.Knee[0].Y = 0;
    Body.Hand.X = 42;
    Coat.Follow(.2, 0, Body, {});
    Check(Coat.UnderGrip(Edge, 7).Z == 0, "held the lifted edge after releasing the grip, cm", 0);
    Check(Length(Coat.AroundGrip(Tip, 7, true)) == 0, "kept a fold after the hand let go", 0);
    Body.Pommel = {-3, 18.5f, -3};
    Body.Hand = {-3, 29, 11};
    Body.Elbow = {24, 3, 27};
    Coat.Follow(.3, 0, Body, {});
    const float Lining = 16 + Coat.AroundGrip({4.5f, 16, 4}, 4.75f, true).Y;
    Check(Lining > 15.2f, "the grip pushed the wool through the shirt hem, cm", Lining);
    const float Sleeve = Coat.AroundGrip({12, 13, 17}, 2.5f, true).Y;
    Check(Sleeve < -1.1f && Sleeve >= -1.8f, "the support arm missed the fold below the belt, cm", Sleeve);
}

void Resets()
{
    Hem Coat;
    Coat.Sew(Pattern());
    Coat.Follow(1.4, 0, At(1.4f), {});
    Coat.Follow(1.5, 0, At(1.5f), {});
    const auto Moved = Coat.Points;
    Check(!Coat.Follow(1.5, 0, At(1.5f), {}) && Difference(Moved, Coat.Points) == 0, "moved during a hold", 0);
    auto Reset = [&](double Time, int Scene, Stride Body) {
        Coat.Follow(Time, Scene, Body, {});
        Hem Fresh;
        Fresh.Sew(Pattern());
        Fresh.Follow(Time, Scene, Body, {});
        const float Error = Difference(Fresh.Points, Coat.Points);
        Check(Error == 0, "inherited motion after a cut, hitch or jump, cm", Error);
    };
    Reset(1.51, 1, At(1.5f));
    Reset(1.4, 1, At(1.4f));
    Reset(4., 1, At(3.f));
    Reset(4.01, 1, At(.5f));
    Reset(4.015, 1, At(1.6f));
    auto Reversed = At(1.6f);
    Reversed.Hips.X = Reversed.Hips.X * -1;
    Reversed.Hips.Y = Reversed.Hips.Y * -1;
    Reset(4.017, 1, Reversed);
    Reset(std::numeric_limits<double>::quiet_NaN(), 1, At(3.f));
    Reset(4.02, 1, At(3.f));
    // Re-equip at the same instant in the same shot, after motion.
    Coat.Follow(4.04, 1, At(3.1f), {});
    Coat.Sew(Pattern());
    Reset(4.04, 1, At(3.1f));
}
} // namespace

int main()
{
    const Walk A(30), B(60), Calm(60, true), Late(60, false, 14. * 86400.);
    Check(A.Turn > 2.f, "hem did not trail the turn, cm", A.Turn);
    Check(Calm.Turn < B.Turn * .7f, "reduced motion too lively, cm", Calm.Turn);
    float Error = 0;
    for (size_t I = 0; I < A.Frames.size(); ++I)
        Error = std::max(Error, Difference(A.Frames[I], B.Frames[I * 2]));
    Check(Error < .7f, "different paths at 30 and 60 fps, cm", Error);
    float Drift = 0;
    for (size_t I = 0; I < B.Frames.size(); ++I)
        Drift = std::max(Drift, Difference(B.Frames[I], Late.Frames[I]));
    Check(Drift < .02f, "uneven motion late in a session, cm", Drift);
    Contact();
    Crease();
    TwoHands();
    Resets();
    std::printf("Riding coat under a turn, high step, hold and reset, 30/60 fps differ by %.3f cm\n", Error);
    return Failures != 0;
}

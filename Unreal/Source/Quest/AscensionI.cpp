#include "AscensionSet.h"
#include "Async/ParallelFor.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

// A high lake, where the first thing to fall upwards is a feather. The
// hero walks east (+X). The moon is to their left, above the far shore.
namespace Cinema
{
void AscensionScore(TArray<int16> &Out, const Script &Lines, double Seconds, double Beat, double Land, TConstArrayView<double> Steps);

namespace
{
using namespace Ascent;
constexpr double Touch = 4.6, Pin = 6.98, Ignite = 7.69, Heart = 8.59, Unfurl = 9.35;
constexpr double Leap = 11.8, Peak = 13.85, Fall = 16.15, Land = 18.2, Rest = 26.;

struct AscensionI final : Climb, NightLake
{
    Mesh Quills[2] = {Mesh(false), Mesh(false)};
    V Seat = V::ZeroVector, Root = V::ZeroVector, Sight = V::ForwardVector;
    double Picture = 0.;
    Wing Wings[8];
    TArray<double> Steps;
    UProceduralMeshComponent *Loose[2] = {}, *FirstPair[2] = {}, *Gleam = nullptr, *Drops = nullptr, *Spray = nullptr, *Trace = nullptr;
    UMaterialInstanceDynamic *Light = nullptr;
    UPointLightComponent *Seed = nullptr, *Pinions[2] = {};

    AscensionI() : Climb(1, {{TEXT("Touch"), Touch}, {TEXT("Pin"), Pin}, {TEXT("Unfurl"), Unfurl}, {TEXT("Leap"), Leap}, {TEXT("Peak"), Peak}, {TEXT("Fall"), Fall},
                             {TEXT("Land"), Land}, {TEXT("Rest"), Rest}},
                         {{2.3, 5.7, TEXT("You have walked this road before.")}, {13.1, 16.8, TEXT("This time, you rise.")}}, Rest, Land + .6)
    {
    }

    void Draft() override
    {
        Steps = Footfalls();
        ParallelFor(4 + UE_ARRAY_COUNT(Wings), [&](int I) {
            if (I == 0) AscensionScore(Sound, Lines, Rest + 1.16, Leap, Land, Steps);
            else if (I == 1) Horizon();
            else if (I == 2) Water();
            else if (I == 3)
            {
                Seat = Temple(Meadow::Traveler(Before).Headgear, Before);
                for (int J : {0, 1})
                    FirstQuill(Quills[J], J ? -1 : 1, Build->Reach, V::ZeroVector, FQuat::Identity);
            }
            else Wings[I - 4].Make(I % 2 ? 1 : -1, (I - 4) / 2, Rank, Land);
        }, EParallelForFlags::Unbalanced);
        Rainfall();
    }
    void Raise(Set &Stage) override
    {
        using Paint = Set::EPaint;
        const auto Here = FTransform::Identity;
        PlaceLake(Stage);
        for (auto &W : Wings)
            for (auto &Group : W.Fans)
                Group.Part = Stage.Put(Group.Plumes, Paint::Solid, false, Here);
        for (int I : {0, 1})
        {
            Loose[I] = Stage.Put(Quills[I], Paint::Solid, false, Here);
            FirstPair[I] = Stage.Put(Quills[I], Paint::Solid, false, Here);
        }
        Mesh Empty(false);
        Gleam = Stage.Put(Empty, Paint::Glow, false, Here);
        Seed = Stage.Lamp(V::ZeroVector, 290., FLinearColor(1.f, .59f, .23f), false);
        Drops = Stage.Put(Empty, Paint::Glow, false, Here);
        Spray = Stage.Put(Empty, Paint::Smoke, false, Here);
        Trace = Stage.Put(Empty, Paint::Trail, false, Here);
        Light = Stage.Skin(Trace);
        Light->SetScalarParameterValue(TEXT("Reach"), 1000.f);
        Light->SetScalarParameterValue(TEXT("Power"), .86f);
        for (auto &Lamp : Pinions)
            Lamp = Stage.Lamp(V::ZeroVector, 660., FLinearColor(.24f, .83f, 1.f), false);
    }

    // Each stroke starts at the shoulder. The outer rows follow it,
    // and the trailing leg finishes its kick after the breast rises.
    static double Stroke(double T) { return .67 * Swell(T, 11.59, 12.21, 12.34, 13.) + Swell(T, 13., 13.97, 14.07, 15.67); }
    static V Handprint(const Meadow::Physique &Body)
    {
        return V(63. * Body.Reach, -Body.SwordArm.X + 11. * Body.Reach, 7. * Body.Reach);
    }

    // The sequence has the body. The left hand takes the feather to the head, the right
    // one finds the water and then the second feather.
    void Hands(double T, Actor &H) const
    {
        const auto &Body = *Build;
        const double Arm = Body.Reach, Breath = sin(2.85 * T);
        const double Take = Swell(T, 3.05, 4.58, 8.46, 9.53), Pull = Ease(T, 5.12, 6.1);
        const double Reveal = Swell(T, 5.67, 6.64, 7.27, 8.07);
        const double Spread = Swell(T, 9.2, 10.36, 10.73, 11.64), Open = Swell(T, 11.62, 12.65, 16.42, 18.5);
        const double Hang = Swell(T, 12.18, 13.8, 15., 16.9), Check = Swell(T, 16., 18.03, 18.19, 18.75);
        const double Catch = Swell(T, 18.11, 18.52, 18.82, 19.87), Plant = Swell(T, 17.82, 18.51, 18.86, 19.62);
        const double Drive = Stroke(T), Kick = Stroke(T - .24);
        const double ReachUp = Swell(T, 12.82, 13.98, 14.24, 15.27), Tuck = Swell(T, 15.16, 16.54, 16.76, 18.02);
        const double Test = Swell(T, 19.08, 20.45, 20.75, 22.64);
        const V Pivot = H.Feet + H.Sway - Up * (50. * H.Kneel), Left = Turned(Body.GuardArm), Right = Turned(Body.SwordArm);
        const double Held = Swell(T, 5.38, 6.13, 6.25, 6.99);
        const double Push = Spread + Open + Check * (1. - Open);
        const V Offer = Left + V(54., -14., -23. + 17. * Ease(T, 3.4, 4.84)) * Arm;
        const V CloseIn(Body.Visor.Y + 14., -24., Body.Ribs.Z + 15.);
        const V Palm = FMath::Lerp(Offer, CloseIn, Pull) + V(2., -20., 21.) * (Arm * Reveal);
        const double Float = Swell(T, 12.42, 13.63, 14.71, 16.38);
        const V Wide(14. - 32. * Push + 31. * Float - 29. * Drive - 39. * Catch, -17. - 52. * Push - 38. * Catch,
                     -61. + 43. * Push + 24. * Spread + 19. * Check - 23. * Float + 36. * ReachUp - 29. * Kick + 51. * Catch);
        H.Reach = FMath::Max(Take, Swell(T, 6.23, 9.3, 18.7, 20.46));
        H.Palm = Pivot + FMath::Lerp(Palm, Left + Wide * Arm, Ease(T, 8.47, 10.18));
        H.Wrist = FRotator(-66. * Take + 17. * Held + 46. * Push + 26. * Reveal, 17. * Take - 27. * Reveal, 8. + 38. * Push - 23. * Reveal);
        H.Left.Cradle = Swell(T, 3.25, 4.34, Touch, 5.01);
        H.Left.Pinch = Swell(T, Touch, 5.01, Pin, 7.35);
        H.Left.Open = Swell(T, Pin, 7.35, 10.58, 11.61) + Swell(T, 11.71, 12.73, 17.05, 18.13);
        H.Right.Open = Swell(T, 6.2, 6.67, 10.58, 11.61) + Swell(T, 11.71, 12.73, 18.86, 19.73);
        H.Give = Swell(T, 4.97, 6.17, 25.27, 25.83);
        const V Other(15. - 23. * Push + 28. * Catch + 43. * Hang - 28. * Kick + 39. * Tuck, 13. + 55. * Push - 21. * Hang - 31. * Tuck,
                      -63. + 52. * Push + 8. * Spread + 47. * Hang - 38. * Kick + 22. * ReachUp - 36. * Tuck);
        const V Fist = Right + V(56., -4., 1. + 5. * Breath) * Arm, Clasp(Body.Visor.Y + 8., 12., Body.Ribs.Z - 10.);
        H.Hilt = Pivot + FMath::Lerp(FMath::Lerp(Right + Other * Arm, Clasp, Held), Fist, Test);
        H.Hilt = FMath::Lerp(H.Hilt, H.Feet + Handprint(Body), Plant);
        H.Steel = FRotator(0., -90., 0.).Quaternion() * FRotator(51. * Held - 44. * Push + 52. * Test, -9. - 17. * Test, 16. * Push + 22. * Test).Quaternion();
        if (T <= 20.08)
            return;
        // The second feather finds the other hand. The hand dips under it, lifts it to
        // the temple and falls.
        const double Offered = Ease(T, 21.27, 23.25), Close = Ease(T, 23.87, 24.75), Dip = Swell(T, 23.25, 23.69, 23.73, 24.2);
        const double Holds = Offered * (1. - Ease(T, 25.03, 25.63));
        const V Waiting = Right + V(48., 21., -14. - 12. * Dip) * Arm, Raised(Body.Visor.Y + 11., 42., Body.Visor.Z - 12.);
        H.Hilt = FMath::Lerp(H.Hilt, Pivot + FMath::Lerp(Waiting, Raised, Close), Holds);
        H.Steel = FQuat::Slerp(H.Steel, FRotator(48. - 18. * Close, -102., 7. - 22. * Dip).Quaternion(), Holds);
        H.Right.Cradle = Offered * (1. - Ease(T, 23.35, 24.));
        H.Right.Pinch = Swell(T, 23.35, 24., 24.75, 24.98);
        H.Right.Open = Swell(T, 24.75, 24.98, 25.34, 25.78);
    }

    void AtHead(const FTransform &Headgear, Actor &H) override
    {
        const double T = Picture, Size = Build->Reach;
        const double Catch = Ease(T, 2.22, Touch), Lift = Ease(T, 5.81, Pin);
        const double Return = Ease(T, 20.34, 23.35), Rock = sin(4. * Pi * Return) * (1. - Return);
        const double LastLift = Ease(T, 24.06, 24.75);
        // Reach to the fitted rim. Keep the feather at the rim while
        // the hand opens and moves away. Never exchange or scale props.
        auto Tuck = [&](int I, V &Hand, double Carry, double Place, double Leave, V Free, FRotator Spin) {
            const int S = I ? -1 : 1;
            const FQuat Pinned = Headgear.GetRotation() * QuillAngle(S);
            const V Socket = Headgear.TransformPosition(Seat * V(S, 1., 1.));
            const V FingersAt = Socket + Headgear.TransformVector(V(13. * S, 6., 1.) * Size);
            const V Arc = V(8., -S * 13., 8.) * (Size * sin(Pi * Place));
            const V InHand = Hand + V(1., 3. * S, 3.) * Size;
            const V Where = FMath::Lerp(FMath::Lerp(Free, InHand, Carry), Socket, Place) + Arc;
            Hand = FMath::Lerp(Hand, FingersAt, Place * (1. - Leave)) + Arc;
            const FQuat Angle = FQuat::Slerp(Spin.Quaternion(), Pinned, Place);
            Loose[I]->SetWorldLocationAndRotation(Where, Angle);
            return Where - District;
        };
        const V Start = District + LakeFeather + V(14. * sin(Catch * Tau), -27. * sin(Pi * Catch), 15. * sin(Pi * Catch));
        const V First = Tuck(0, H.Palm, Catch, Lift, Ease(T, 7.26, 7.97), Start,
                             FRotator(-77. + 88. * Catch, 29. + 349. * Catch, 9. + 12. * sin(T * 3.) * Catch));
        const V High = District + V(31. + (18. + 24. * Size) * Return, 61. + 23. * Ease(Return, .54, .85) - 29. * Rock,
                                    Build->Visor.Z + 117. - Return * 142.);
        const V Second = Tuck(1, H.Hilt, Ease(T, 22.21, 23.35), LastLift, Ease(T, 24.95, 25.41), High,
                              FRotator(11. + 27. * Rock, -18. - 360. * Return, -6. - 63. * Rock));
        Loose[1]->SetVisibility(T > 20.2);

        const V Back = Root + V(9., 0., 16.) * Size;
        auto Bud = [&](int S) { return Back + Across * (S * 19. * Size); };
        for (int I : {0, 1})
        {
            const int S = I ? 1 : -1;
            const double Rise = Ease(T, 9.19 + .065 * I, 9.67 + .065 * I);
            // Slide out of the mantle at full size, root first hidden
            // under the cloth. Fold back into the wing on the landing.
            const double Free = Rise * (1. - Ease(T, 18.15, 18.97));
            const FQuat Fan = FRotator(65. - 37. * Free, 0., S * 52. * Free).Quaternion();
            FirstPair[I]->SetWorldLocationAndRotation(District + Bud(S) - Fan.GetUpVector() * ((1. - Free) * QuillLength * Size), Fan);
            FirstPair[I]->SetVisibility(Free > 0.);
        }

        Mesh Glow(false);
        const V Wide = (Up ^ Sight).GetSafeNormal(), Tall = Sight ^ Wide;
        auto LightAt = [&](V P, double R, uint32 Color, double Power) {
            Glow.Glow(P, Wide * R, Tall * R, Finish(Color, 1., 0., Power));
        };
        const FQuat Turn = Loose[0]->GetComponentQuat();
        auto Quill = [&](double U) {
            return First + Turn.RotateVector((Up * (QuillLength * U) + V(.64 * QuillWidth, QuillBow, 0.) * sin(Pi * U)) * Size);
        };
        const double Gold = Swell(T, Touch, 5.32, Ignite, 8.08);
        if (Gold > 0.)
            for (int I = 1; I < 24; ++I)
                LightAt(Quill(I / 24.) - Sight, 6., 0xffb342, Gold * .165);
        V Source = Quill(.54);
        double Power = (.14 + .38 * Catch) * (1. - .74 * Lift);
        if (T >= Ignite && T < 10.51)
        {
            // One travelling pulse follows the actual quill to its
            // socket, rounds the ear and forks at the base of the neck.
            const V Ear = First + Headgear.TransformVector(V(18., -23., -10.) * Size);
            const V Nape = Root + V(16., -14., 35.) * Size;
            auto Path = [&](double U, int S) {
                if (U <= 1.) return Quill(1. - U);
                if (U < 2.)
                {
                    const double D = U - 1.;
                    return FMath::Lerp(FMath::Lerp(First, Ear, D), FMath::Lerp(Ear, Nape, D), D);
                }
                const double D = U - 2.;
                return FMath::Lerp(Nape, Bud(S), D) + V(-5., 7. * S, 4.) * (Size * sin(Pi * D));
            };
            const double Front = Ease(T, Ignite, 8.06) + Ease(T, 8.03, Heart) + Ease(T, Heart, 9.44);
            const double Pulse = Swell(T, Ignite, 7.8, 9.61, 10.51);
            Source = Path(Front, -1);
            Power = 1.04 * Pulse + .21 * (1. - Ease(T, Ignite, 7.89));
            for (int J = 0; J <= 64; ++J)
            {
                const double U = Front - .016 * J;
                if (U < 0.) break;
                const double Heat = Pulse * FMath::Square(1. - J / 65.);
                for (int S : {-1, 1})
                {
                    if (S > 0 && U <= 2.) continue;
                    const V P = Path(U, S);
                    LightAt(P, 3.7, 0xffefaa, Heat * .68);
                    LightAt(P, 12., 0xffab43, Heat * .041);
                    if (!J) LightAt(P, 33., 0xffc568, Pulse * .35);
                }
            }
        }
        else if (T >= 10.51)
        {
            Source = Second + Loose[1]->GetUpVector() * (17. * Size);
            Power = Ease(T, 20.34, 21.16) * (.49 + .41 * Return + .42 * Swell(T, 23.05, 23.35, 23.43, 24.08)
                                            - .9 * Ease(T, 24.75, 25.44));
        }
        Gleam->SetVisibility(Power > .001);
        if (Power > .001)
        {
            LightAt(Source, 19., 0xffcb66, Power * .22);
            LightAt(Source, 48., 0xffac42, Power * .076);
            Glow.Apply(Gleam, Gleam->GetMaterial(0));
        }
        Seed->SetWorldLocation(District + Source);
        Seed->SetIntensity(224. * Power);
    }

    FTransform SpreadWing(double T, const Wing &W, V Back) const
    {
        const auto &Body = Meadow::Build(Worn.Body);
        const double S = W.Side;
        const double D = T - (3 - FMath::Min(W.Bank, 3)) * .061 - S * .054 * Swell(T, Unfurl, 11.03, 17.99, 19.54);
        const double Open = Swell(D, Unfurl, 10.83, 17.84, 19.45);
        const double Beat = Stroke(D);
        const double Brake = Swell(D, 15.97, 17.44, 17.83, 18.63);
        const double Lift = Swell(D, 10.74, 11.57, 11.58, 12.28);
        const double Roll = 8. * S * Swell(D, 12.83, 14.2, 14.77, 16.69);
        double Pitch = 26. * Lift - 42. * Beat + 17. * Brake + 5. * sin(D * 2.3 + S * .36) + Roll;
        double Fold = 68. * (1. - Open) + 9. * Beat + 6. * sin(D * 1.45);
        const double Scale = Ease(D, Unfurl, 10.83);
        const V Joint = Back + Across * (S * Body.GuardArm.X * .58);
        const double Close = Ease(D, Land, 19.24);
        Fold = FMath::Lerp(Fold, 79., Close);
        Pitch = FMath::Lerp(Pitch, -21., Close);
        const FQuat Turn = FQuat(Up, S * FMath::DegreesToRadians(Fold)) * FQuat(East, S * FMath::DegreesToRadians(Pitch));
        return FTransform(Turn, Joint, V(Scale));
    }

    struct Bead
    {
        double Start, Flight;
        V Origin, Speed;
    };
    TArray<Bead> Rain;

    // Bake each release from the actual position of the folding wing.
    // A held frame or a missed frame then has exactly the same rain.
    void Rainfall()
    {
        FRandomStream R(481);
        for (const auto &W : Wings)
            for (const auto &Group : W.Fans)
            {
                const FTransform At = SpreadWing(Group.Break, W, Nape(*Build, this->At(Group.Break)));
                for (V P : Group.Beads)
                {
                    const V From = At.TransformPosition(P);
                    if (From.Z < 0.) continue;
                    const V Speed(R.FRandRange(-42., 38.), W.Side * R.FRandRange(21., 103.), R.FRandRange(0., 105.));
                    const double Flight = (Speed.Z + FMath::Sqrt(Speed.Z * Speed.Z + 1960. * From.Z)) / 980.;
                    Rain.Add(Bead{Group.Break, Flight, From, Speed});
                }
            }
    }

    void Effects(double T, const Shot &Out)
    {
        const Actor &H = Out.Hero;
        const V View = (Out.Camera.Target - Out.Camera.Eye).GetSafeNormal();
        const V Wide = (Up ^ View).GetSafeNormal(), High = View ^ Wide;
        const auto &Body = Meadow::Build(Worn.Body);
        Mesh Mist(false), Glow(false), Trails(false);
        auto Point = [&](V P, double R, uint32 Color, double Bright) {
            if (Bright > .002 && ((P - Out.Camera.Eye) | View) > 24.)
                Glow.Glow(P, Wide * R, High * R, Finish(Color, 1., 0., Bright));
        };
        Sight = View;
        const double Full = Swell(T, Unfurl, 11.03, 17.99, 19.54);
        Root = Nape(Body, H);
        for (auto &W : Wings)
        {
            const FTransform Pose = SpreadWing(T, W, Root);
            for (int I = 0; I < W.Fans.Num(); ++I)
            {
                const auto &Group = W.Fans[I];
                FTransform At = Pose;
                if (!W.Bank && T < 11.2)
                {
                    const double D = T - .183 - W.Side * .054 * Full;
                    At.SetScale3D(V(Ease(D, Unfurl + I * .033, 10.83)));
                }
                const bool Visible = At.GetScale3D().X > .001 && T < Group.Break;
                Group.Part->SetVisibility(Visible);
                if (!Visible) continue;
                At.AddToTranslation(District);
                Group.Part->SetWorldTransform(At);
            }
            if (W.Bank == 1)
            {
                auto *Lamp = Pinions[W.Side > 0 ? 1 : 0];
                const V Here = Pose.TransformPosition(V(0., 134. * W.Side, 91.));
                Lamp->SetWorldLocation(District + Here);
                Lamp->SetIntensity(Full * 4700.);
                Point(Here, 182., 0x63eeff, .13 * Full);
            }
        }
        // The northern lights move across the sky in two veils. Light on
        // the water breaks into short strokes across the wind.
        for (int I = 0; I < 310; ++I)
        {
            const double A = 1.74 + .0095 * I;
            const V N = Round(A), Side = Up ^ N;
            const double Fold = sin(7. * A + .27 * T) + .31 * sin(21. * A - T * .51);
            const double Height = 12200. + 2350. * Fold + 1100. * cos(3. * A + .42 * T);
            const double Power = (.63 + .37 * sin(19. * A + Fold)) * (.64 + .36 * cos(61. * A + .76 * T));
            const V Place = N * 33300. + Up * Height;
            Glow.Glow(Place, Side * 1310., Up * 7700. - Side * 1900., Finish(0x3ebcad, 1., 0., .085 * Power));
            Glow.Glow(Place + Up * 5100., Side * 1110., Up * 6100. - Side * 1550., Finish(0x9970ff, 1., 0., .052 * Power));
            Glow.Glow(Place - Up * 2840., Side * 870., Up * 2050. - Side * 510., Finish(0x54f8da, 1., 0., .071 * Power));
        }
        FRandomStream Wind(374);
        for (int I = 0; I < 1200; ++I)
        {
            const double A = Wind.FRandRange(1.6, 5.1), R = Wind.FRandRange(80., 2260.);
            const double Width = Wind.FRandRange(6., 27.) * (1. + R * .00068);
            const double Flicker = FMath::Square(.5 + .5 * sin(2.3 * T + I * 1.91));
            const V Way = Round(A);
            const V Here = Way * R + Up * 1.2 + Across * (7. * sin(T * 1.4 + I));
            const double LitPath = .28 + .61 * FMath::Square(sin(3. * A + .7));
            Glow.Glow(Here, (Up ^ Way) * Width, Way * (1.3 + .002 * R), Finish(I % 3 ? 0x7dcce0 : 0x9f98ff, 1., 0., .44 * LitPath * Flicker));
        }
        for (int I = 0; I < 42; ++I)
        {
            const double A = 1.5 + I * .097, R = 1960. + 455. * sin(1.67 * I);
            Glow.Glow(Round(A) * R + Up * (47. + 27. * sin(I * 1.8)) + Across * (110. * sin(.27 * T + I)),
                      (Up ^ Round(A)) * 940., Up * (170. + 35. * sin(1.2 * I)), Finish(0x8296d1, 1., 0., .083));
        }
        auto Ripple = [&](V Where, double Age, double Size, double Power) {
            const double U = Age / 2.;
            if (Age < 0. || U >= 1.) return;
            const double R = Size * (.05 + U * (1.7 - .68 * U));
            const double M = Power * (1. - U) * Ease(Age, 0., .11);
            const int Pieces = Size < 85. ? 32 : 90;
            for (int K = 0; K < Pieces; ++K)
            {
                auto Wave = [&](int J) {
                    const double Phase = Tau * J / Pieces;
                    return Round(Phase) * (1. + .023 * sin(Phase * 5. + Age) + .012 * cos(Phase * 17. - Age * 4.));
                };
                const V A = Wave(K), B = Wave(K + 1);
                const V O = Where + Up * 1.3;
                Trails.Ribbon(O + A * R, O + B * R, A * (1.1 + .008 * R), B * (1.1 + .008 * R), 0., 0.,
                              Finish(0xa3efff, 1., 0., M * (.61 + .28 * sin(K * .8 + Age * 8.) + .1 * cos(K * 1.77 - Age * 4.))));
            }
        };
        if (T >= Land && T < 22.4)
            for (int I = 0; I < Rain.Num(); ++I)
            {
                const auto &Drop = Rain[I];
                const double Age = T - Drop.Start;
                if (Age < 0.) continue;
                if (Age < Drop.Flight)
                {
                    const V P = Drop.Origin + (Drop.Speed - Up * (490. * Age)) * Age;
                    Point(P, I % 4 ? 3.3 : 5.4, I % 5 ? 0xa6f3ff : 0xffda89, 1.9);
                    Point(P + Up * (Age * 13.), 2.8, 0xa6f3ff, .73);
                }
                else if (I % 29 == 0)
                {
                    const V Hit = (Drop.Origin + Drop.Speed * Drop.Flight) * V(1., 1., 0.);
                    Ripple(Hit, Age - Drop.Flight, 46. + I % 33, .79);
                }
            }
        for (double Step : Steps)
        {
            const Actor At = this->At(Step);
            Ripple(At.Feet + East * 22. + Across * ((int(At.Steps * 2.) % 2 ? 1 : -1) * Body.LeadAnkle.X), T - Step, 124., .76);
        }
        Ripple(V(47. * Body.Reach, -Body.LeadAnkle.X, 0.), T - 21.41, 114., .74);
        Ripple(V(-4., -Body.RearAnkle.X, 0.), T - 22.07, 86., .55);
        for (int I = 0; I < 7; ++I)
            Ripple(V(-27. - 6. * I, -Body.RearAnkle.X, 0.), T - 12.18 - .128 * I, 69., .63);
        // Draw in around both soles before pushing a trough out behind the heel.
        for (int S : {-1, 1})
            Ripple(V(26. * S, -S * Body.LeadAnkle.X, 0.), T - 11.27, 102., 1.15);
        Ripple(LakeFeather, T - 2.2, 92., .9);
        Ripple(Handprint(Body) * V(1., 1., 0.), T - 18.51, 121., 1.4);
        for (int I = 0; I < 4; ++I)
        {
            Ripple(V::ZeroVector, T - Heart - I * .25, 400., 1.1 - .18 * I);
            Ripple(V::ZeroVector, T - Leap - I * .12, 273., .91 - .16 * I);
            Ripple(V::ZeroVector, T - 13.04 - I * .15, 724., 1.26 - .22 * I);
            Ripple(V::ZeroVector, T - Land - I * .18, 413., 1. - .19 * I);
        }
        FRandomStream R(729);
        for (int I = 0; I < 1460; ++I)
        {
            const double A = R.FRandRange(0., Tau), Wild = R.FRand(), Age = R.FRandRange(0., 1.65);
            const double Radius = R.FRandRange(99., 550.);
            const V Dir = Round(A);
            const double Lift = (T - Heart - Age) / 4.7;
            if (Lift > 0. && Lift < 1.)
            {
                const V Drop = Round(A + Lift * .71) * Radius + Up * (Lift * Lift * (560. + 640. * Wild));
                Point(Drop, 1.5 + Wild * 2., 0x93ddff, 1.05 * sin(Pi * Lift));
            }
            if (I > 470) continue;
            const bool FirstKick = T < 13.04;
            const double Hit = T > 15.7 ? Land : FirstKick ? Leap : 13.04;
            const double Time = T - Hit - Age * .16;
            const double Energy = Hit == Land ? .58 : FirstKick ? .47 : 1.;
            if (Time > 0. && Time < 1.7)
            {
                const V Drop = Dir * ((39. + Time * Radius) * Energy) + Up * (Time * ((115. + Wild * 351.) * Energy - 385. * Time));
                Point(Drop, 2.7, 0xb8e7ff, 1.26 * (1. - Time / 1.7));
                if (I < 56)
                {
                    const V Cloud = Dir * ((33. + Time * 289.) * Energy) + Up * (11. + Time * 53. * Wild);
                    const double Span = (31. + Time * 117.) * Energy;
                    Mist.Puff(Cloud, Wide * Span, High * (Span * .54), FLinearColor(.36f, .6f, .77f),
                              .084 * Swell(Time, 0., .23, .29, 1.45), I * .23);
                }
            }
            const V Mote = Dir * (Radius * 1.63) + Up * (Wild * 822. + 34. * sin(A + T * .7));
            Point(Mote, 1.8, 0xa3cfff, (.22 + .42 * Full) * FMath::Square(sin(A + T * 1.3)));
        }
        Glow.Apply(Drops, Drops->GetMaterial(0));
        Mist.Apply(Spray, Spray->GetMaterial(0));
        Trails.Apply(Trace, Trace->GetMaterial(0));
        Light->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
    }

    void Dress(double Now, Shot &Out) override
    {
        const double T = Now < 0. ? 0. : Lines.Story(Now);
        Picture = T;
        Out.Hero.Gear = &Before; // The two quills stay with the head themselves.
        Hands(T, Out.Hero);
        Effects(T, Out);
    }
};
const Billing AscensionIBilling(TEXT("FirstAscension"), TEXT("The first Ascension"), TEXT("A feather rises from the lake."),
    []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<AscensionI, ESPMode::ThreadSafe>(); });
} // namespace
} // namespace Cinema

#include "Cinema.h"
#include "AscensionSet.h"
#include "Async/ParallelFor.h"
#include "Components/PointLightComponent.h"
#include "Score.h"

// Eight curtains. Each hem feeds into the hand, then the eight separate
// lengths are twisted together by turning the whole weight of the body.
namespace Cinema::Weaver
{
using namespace Ascent;

constexpr double Snag[] = {4.46, 7.31, 8.87, 10.14, 11.16, 11.93, 12.54, 13.69};
constexpr double Draw[] = {2.52, 1.34, 1.14, .92, .71, .59, .84, .64};
constexpr uint32 Thread[] = {0x74ffbf, 0x51cbea, 0xe8c77a, 0x42e9c1, 0xb6b6ff, 0x7affde, 0xffc874, 0x73dfcc};
constexpr double Knot = 20.04, Walk = 23.;

V Hook(int I)
{
    return V(-3760. + 893. * I, 514. * cos(1.92 * I), 2781. + 234. * sin(1.7 * I));
}

double Twist(double T)
{
    return 2. * Ease(T, Knot, 22.04) + .74 * Swell(T, 16.16, 16.96, 17.26, 17.65);
}

V Path(double T)
{
    if (T >= Walk)
        return V(-260. + 206. * Ease(T, 26.26, 28.69), 0., 0.);
    V Point = Hook(0);
    for (int I = 1; I < 8; ++I)
    {
        const double From = I == 1 ? 6.29 : Snag[I - 1] + Draw[I - 1] * .31;
        const double U = Ease(T, From, Snag[I]);
        Point += (Hook(I) - Hook(I - 1)) * U;
        Point += V(0., 127. * sin(2.6 * I), 94. + 46. * cos(I)) * sin(Pi * U);
    }
    const double Strain = Swell(T, 12.5, 12.94, 13.11, 13.69);
    Point.X -= 174. * Strain;
    Point.Z += 46. * sin(8. * Pi * Ease(T, 12.55, 13.69)) * Strain;
    const double Rise = Ease(T, 2.72, 4.14);
    const double Kite = Swell(T, 14.63, 15.32, 15.92, 16.54);
    Point += V(183. * sin(T * 8.3), -329. * cos(T * 5.7), 453.) * Kite;
    Point.Z += 28. * sin(T * 3.73) * Rise - 148. * Swell(T, 17.31, 17.76, 18.32, 19.64);
    return FMath::Lerp(V(-1050., 180., 0.), Point, Rise);
}

struct AscensionVII final : Film
{
    Meadow::Outfit Gear;
    Flight Wings;
    NightLake Night;
    Mesh Stone{false}, Gold{false}, Gleam{false};
    UProceduralMeshComponent *Lights = nullptr, *Lines = nullptr;
    UPointLightComponent *Hands[2] = {};

    void Cast(const Role &Part) override
    {
        Gear = Part.Now;
        Gear.Ascension = 7;
    }
    double Length() const override { return 28.; }
    const TCHAR *Title() const override { return TEXT("ASCENSION VII"); }
    double TitleAt() const override { return 24.2; }
    TConstArrayView<Caption> Captions() const override
    {
        static constexpr Caption Words[] = {{19.6, 22.6, TEXT("The night can be carried.")}};
        return Words;
    }

    void Soundtrack()
    {
        Score S(Length());
        constexpr double Voices[] = {47., 54., 59., 62., 66., 69., 71., 76.};
        S.Wind(0., 28., 93., 721., [](double T) {
            return .041 + .098 * Swell(T, 2.7, 3.52, 3.89, 4.54) + .1 * Swell(T, 7.1, 11.24, 13.1, 14.18);
        });
        for (int I = 0; I < 8; ++I)
        {
            const double Pan = .54 * cos(2.1 * I), At = Snag[I], Note = Voices[I];
            S.Choir(Note + .51 * sin(.99 * (I + 1)), {.08 * I, At + .41, .045, Pan, .79, .45});
            S.Strings(Note, {At, 17.57, .074, Pan, Draw[I] * .83, .56});
            S.Harp(Note + 12., At, .066, Pan);
            S.Wind(At, At + Draw[I], 279., 4146., [=](double U) { return .082 * sin(Pi * (U - At) / Draw[I]); }, Pan);
            S.Strings(Note, {19.22 + I * .34, 24.51, .065, Pan, .79, 1.21});
        }
        for (int I = 0; I < 4; ++I) S.Drum(12.59 + .28 * I, .244, 53. - 2. * I);
        S.Drum(14.94, .39, 61.);
        S.Wind(14.64, 16.4, 261., 5480., [](double T) { return .15 * Swell(T, 14.64, 15.03, 15.86, 16.4); });
        S.Harp(40, 17.46, .37);
        S.Crackle(17.46, 17.95, .32, 67);
        S.Step(19.36, .18, .32, false, 222);
        for (int I = 0; I < 8; ++I) S.Harp(31 + I * 2., 19.9 + I * .307, .091, .41 * cos(I));
        S.Drum(22.31, .42, 47.);
        S.Horn(54, {23.8, 24.8, .107, -.23, .22, .41});
        S.Horn(50, {24.78, 25.36, .106, -.23, .16, .37});
        S.Horn(49, {25.33, 26.92, .112, -.23, .22, .86});
        for (int I = 0; I < 4; ++I)
        {
            S.Step(26.47 + .46 * I, .094, .18 * cos(Pi * I), false, 133 + I);
            S.Harp(47, 26.47 + .46 * I, .072, .24);
        }
        S.Finish(Sound);
    }

    void Draft() override
    {
        ParallelFor(12, [&](int I) {
            if (I == 0) Soundtrack();
            else if (I == 1) Night.Horizon(true, false);
            else if (I == 2) Night.Water(false);
            else if (I == 3)
            {
                Giant(Stone, true);
                Seam(Gold, Gleam, true);
            }
            else Wings.Make(I - 4, 7);
        }, EParallelForFlags::Unbalanced);
    }

    void Raise(Set &Stage) override
    {
        using Paint = Set::EPaint;
        Night.PlaceLake(Stage);
        Wings.Raise(Stage);
        Stage.Put(Stone, Paint::Solid, true, FTransform(V(2710., 3390., 0.)));
        Stage.Put(Gold, Paint::Solid, false, FTransform::Identity);
        Stage.Put(Gleam, Paint::Glow, false, FTransform::Identity);
        Mesh Empty(false);
        Lights = Stage.Put(Empty, Paint::Glow, false, FTransform::Identity);
        Lines = Stage.Put(Empty, Paint::Solid, false, FTransform::Identity);
        for (auto &Light : Hands) Light = Stage.Lamp(V::ZeroVector, 376., FLinearColor(.29f, 1.f, .79f), false);
    }

    void Gather(double T, Actor &H) const
    {
        const double Rise = 1. - Ease(T, .18, 1.8), Roll = Swell(T, .83, 1.65, 1.84, 2.34);
        const double Fly = Swell(T, 2.71, 3.64, 13.91, 14.55);
        const double Kite = Swell(T, 14.48, 15.23, 15.88, 16.57);
        const double Recoil = Swell(T, 17.28, 17.57, 17.73, 18.81);
        const double Grasp = Swell(T, 18.74, 19.29, 19.37, 19.82);
        const double Turn = Twist(T), Wring = Swell(T, 19.31, 19.94, 21.9, 22.44);
        const double Taut = Swell(T, 21.98, 22.31, 22.64, 23.05);
        const double Dip = Swell(T, Walk, 23.58, 23.87, 24.77);
        const double Sling = Ease(T, 23.92, 24.96), Heavy = Swell(T, 24.68, 25.04, 25.37, 26.29);
        double Pull = 0.;
        for (int I = 0; I < 8; ++I)
            Pull += Swell(T, Snag[I], Snag[I] + .39 * Draw[I], Snag[I] + .49 * Draw[I], Snag[I] + Draw[I]);
        const double Strain = Swell(T, 12.56, 12.83, 13.43, 13.81);
        H.Gear = &Gear;
        H.Stow = 1.;
        H.Feet = Path(T);
        H.Airborne = H.Feet.Z;
        H.Heading = 129. * (1. - Ease(T, 3.16, 4.64)) + 29. * Fly * sin(T * 2.31) +
                    157. * Kite * sin(5.1 * T) + 360. * Turn;
        H.Walk = Ease(T, 26.28, 26.74);
        H.Steps = (H.Feet.X + 260.) / Actor::StepLength;
        H.Kneel = Rise + .44 * Dip;
        H.Lean = 39. * Rise + Fly * (17. + 18. * Strain) - 23. * Pull - 19. * Kite + 32. * Recoil +
                 12. * Wring - 24. * Taut + 47. * Dip + 15. * Sling + 28. * Heavy;
        H.Nod = 27. * Rise - 34. * Swell(T, 1.69, 2.52, 4.34, 5.07) + 18. * Pull + 24. * Heavy;
        H.Bank = -14. * Roll + 13. * Pull + 36. * Kite + 23. * Recoil - 19. * Grasp + 24. * Heavy;
        H.Twist = 19. * Roll - 36. * Pull - 39. * Grasp + 41. * sin(Tau * Turn) * Wring;
        H.Breath = .64 * sin(4.8 * T) - Pull + Strain * sin(T * 22.);
        H.Shrug = 12. * Roll + 7. * Pull - 8. * Heavy;
        H.Sway = V(14. * Dip - 18. * Pull, 8. * Roll, -29. * Heavy - 21. * Dip);
        H.Lead = {26. * Fly - 37. * Kite, 24. * Fly, 37. * Fly + 24. * Kite};
        H.Rear = {-63. * Fly - 39. * Kite, 61. * Fly + 19. * Kite, 58. * Fly + 49. * Kite};
        H.Look = -21. * Fly + 39. * Recoil - 37. * Grasp;
        H.Lids = Swell(T, 17.26, 17.48, 17.67, 18.04) + Swell(T, 24.81, 25.09, 25.47, 25.76);

        const auto &Body = Meadow::Build(Gear.Body);
        const V F = Round(H.Heading * Pi / 180.), Side = Up ^ F;
        const V Chest = H.Feet + F * (H.Sway.X + .58 * H.Lean) + Up * (Body.Ribs.Z + H.Sway.Z - 55. * H.Kneel);
        const double Gap = 13. + 46. * Taut + 31. * Recoil;
        const double Torque = 21. * Wring * sin(2. * Tau * Turn);
        H.Palm = Chest + (F * (57. - 31. * Pull - 18. * Taut) - Side * Gap +
                          Up * (32. * Fly - 57. * Pull - 23. * Wring + Torque - 61. * Dip - 17. * Sling)) * Body.Reach;
        H.Hilt = Chest + (F * (43. + 26. * Grasp - 13. * Taut) + Side * (Gap + 19. * Grasp) +
                          Up * (31. * Kite + 36. * Grasp - Torque - 68. * Dip + 16. * Sling)) * Body.Reach;
        H.Reach = Ease(T, 3.74, 4.42);
        H.Give = Ease(T, 13.44, 14.16);
        H.Left.Fist = Ease(T, Snag[0], Snag[0] + .18);
        H.Right.Fist = H.Give * (1. - Swell(T, 17.27, 17.54, 19.24, 19.38));
        H.Right.Open = H.Give - H.Right.Fist;
        H.Left.Open = H.Reach - H.Left.Fist;
        H.Wrist = FRotator(-28., 18., -41. + 134. * Wring);
        H.Steel = FRotator(19., H.Heading - 89., 39. - 139. * Wring).Quaternion();
    }

    static void FilmAt(double T, Shot &Out)
    {
        const Actor &H = Out.Hero;
        auto &Cam = Out.Camera;
        const V P = H.Feet;
        if (T < 3.4)
        {
            Out.Cut = 1;
            const double U = Ease(T, 0., 2.77);
            Cam = {V(1810. - 2390. * U, 3460. - 2480. * U, 43.), P + V(-282., 0., 854. - 616. * U), 72., 0., 10.};
        }
        else if (T < 7.2)
        {
            Out.Cut = 2;
            const double U = Ease(T, 3.63, 5.76);
            Cam = {P + V(1940. - 1461. * U, 2890. - 2294. * U, -716. + 809. * U),
                   P + V(31., -168. + 121. * U, 508. - 337. * U), 64. - 21. * U, 0., 8.};
        }
        else if (T < 14.)
        {
            Out.Cut = 3;
            const double U = Ease(T, 7.2, 13.6);
            Cam = {P + V(-1340. + 436. * U, 634. * cos(T * 1.61), 314. - 231. * U),
                   P + V(291., 0., 165.), 67., 0., 9., 7. * sin(T * 2.13)};
        }
        else if (T < 19.)
        {
            Out.Cut = 4;
            const double Shake = Swell(T, 14.64, 15.16, 16.07, 16.71);
            const V Hold = FMath::Lerp(P, Hook(7), .76 * Shake);
            Cam = {Hold + V(419., 881. + Shake * 1402., 155.), Hold + Up * (134. + 131. * Shake), 56., 0., 6.};
        }
        else if (T < Walk)
        {
            Out.Cut = 5;
            const double Turn = Twist(T) * Tau;
            const double U = Swell(T, 19.69, 20.38, 21.94, 22.32);
            Cam = {P + Round(.53 + .45 * Turn) * (348. + 499. * U) + Up * (169. - 133. * U),
                   P + V(24., 0., 159. - 28. * U), 43. + 13. * U, 0., 8.};
        }
        else
        {
            Out.Cut = 6;
            const double U = Ease(T, 23., 27.91);
            Cam = {P + V(1189. - 538. * U, 678. - 253. * U, 388. - 286. * U),
                   P + V(-89., 0., 74. + 43. * U), 61. - 13. * U, 0., 8.};
        }
    }

    static void Curtain(double T, int I, V Fist, Mesh &Glow)
    {
        const double Taken = (T - Snag[I]) / Draw[I];
        if (Taken >= 1.) return;
        const V Base = Hook(I) + V(41., -33., 172.);
        // Move each row through the folds before it reaches the hand.
        // The upper edge stays high while the hem is drawn in.
        const V Span = Round(1.47 + .46 * cos(.97 * I)), Normal = Up ^ Span;
        for (int X = 0; X <= 31; ++X)
        {
            const double U = (X - 15.5) / 15.5, Wind = 12. * U + 1.21 * T + I;
            const double Reach = .14 * FMath::Abs(U);
            const double Bright = .54 + .23 * sin(5.62 * X + T) + .16 * sin(Wind);
            auto Row = [&](double Y) {
                const double Vary = .09 * Y + .36 * sin(Y * Pi);
                const double In = Ease(Taken, .62 * Y + Reach, .62 * Y + Reach + .24);
                const double Fold = sin(Pi * In);
                const V Cloth = Base + Span * (1630. * U + 291. * Y * sin(T + I)) +
                                Normal * (189. * sin(Wind + Vary) + 71. * sin(Wind * 2.13 - T)) +
                                Up * (4140. * Y + 136. * sin(6. * U + T + I) + 711. * U * U);
                return FMath::Lerp(Cloth, Fist, In) + Fold * (Up * (161. * cos(26. * In + 7. * U)) +
                       Normal * (217. * sin(39. * In + Y * 7.)) + Span * (97. * sin(8. * In + Wind)));
            };
            V A = Row(0.);
            for (int J = 1; J <= 24; ++J)
            {
                const double Y = J / 24.;
                const V B = Row(Y);
                if (!A.Equals(B, .12))
                {
                    const double D = FMath::Min(159., (A - Fist).Size() * .39 + 11.);
                    const double Level = (.064 + .098 * (1. - Y) + (J < 3 ? .16 : 0.)) * Bright;
                    Glow.Glow((A + B) * .5, Span * D, (B - A) * .89, Finish(J > 16 ? 0x9869fb : Thread[I], 1., 0., Level));
                }
                A = B;
            }
        }
    }

    static void TwistLine(double T, const Actor &H, Mesh &M, Mesh &Glow)
    {
        const double Bound = Ease(T, Knot, 22.23);
        const double Trial = Swell(T, 16.11, 16.91, 17.21, 17.64);
        const double Throw = Swell(T, 14.66, 15.21, 15.96, 16.41);
        const double Break = Swell(T, 17.29, 17.68, 18.94, 19.34);
        for (int I = 0; I < 8; ++I)
        {
            Curtain(T, I, H.Palm, Glow);
            const double Paid = Ease(T, Snag[I], Snag[I] + Draw[I]);
            if (Paid == 0.) continue;
            const double Phase = Tau * I / 8.;
            const V Fist = FMath::Lerp(H.Palm, H.Hilt, H.Give);
            const V Loose = I == 6 ? V(86., -233., 186. * sin(T * 11.)) * Break : V::ZeroVector;
            const V Start = Fist + Loose;
            const double Length = 2631. * Paid;
            auto At = [&](double U) {
                const double Angle = Phase + U * 8.1 + T * 3.42 + 26. * U * (Bound + Trial);
                const double TwistAt = FMath::Max(Ease(Bound, .78 * U, .78 * U + .22), Trial * (1. - .45 * U));
                const double Spread = FMath::Lerp(5. + 433. * U, 3., TwistAt);
                const double Whip = sin(Pi * U) * (1. - TwistAt);
                return Start - East * (U * Length) +
                       (Across * cos(Angle) + Up * sin(Angle)) * Spread +
                       V(0., 176. * sin(6. * U + T), 103. * cos(8. * U - T)) * Whip * (1. + 3. * Throw) * Paid;
            };
            V P = Start;
            for (int J = 1; J <= 72; ++J)
            {
                const V Q = At(J / 72.);
                const Finish Dye(Thread[I], .41, .12, 1.84);
                M.Stem(P, Q, 1.47, 1.47, Dye, 5);
                if (J % 2 == 0) Glow.Glow(Q, Across * 16., Up * 17., Finish(Thread[I], 1., 0., .23));
                P = Q;
            }
            if (H.Give > 0.)
            {
                const V Shift = (East * cos(Phase) + Up * sin(Phase)) * (3. + 12. * (1. - Bound));
                const V Middle = FMath::Lerp(Start, H.Palm, .5) + Shift;
                M.Stem(Start, Middle, 1.38, 1.38, Finish(Thread[I], .42, .11, 1.89), 6);
                M.Stem(Middle, H.Palm, 1.38, 1.38, Finish(Thread[I], .42, .11, 1.89), 6);
            }
        }
    }

    static void Coil(double T, const Actor &H, Mesh &M)
    {
        const double Lift = Ease(T, 23.53, 25.28);
        const V Rest = H.Feet + V(4., 31., 186. + H.Sway.Z);
        TArray<V> Line;
        for (int I = 0; I <= 244; ++I)
        {
            const double U = I / 244., A = U * 4.7 * Tau;
            const V Pool = V(-710., 19., 6.) + Round(A) * (313. + 217. * U);
            const V Loop = Rest + V(41. * cos(A), 6. * U, 71. * sin(A) - 63.);
            const double Upward = Ease(Lift, .72 * U, .72 * U + .28);
            Line.Add(FMath::Lerp(Pool, Loop, Upward));
        }
        Line.Add(Rest);
        Line.Add(H.Hilt);
        Line.Add(H.Palm);
        Line.Add(H.Palm + V(7., 18., -53.));
        Braid(M, Line, 8, Lift * 318.);
    }

    void Play(double Now, Shot &Out) override
    {
        const double T = FMath::Max(Now, 0.);
        Actor &H = Out.Hero;
        Gather(T, H);
        FilmAt(T, Out);
        Moonlight(Out.Light);
        Out.Dark = Now < 0. ? 0. : 1. - Ease(T, 0., .68);
        Mesh M(false), Glow(false);
        if (T < Walk) TwistLine(T, H, M, Glow);
        else Coil(T, H, M);
        Boats(M, T, [](V) { return 0.; });
        const double Open = Swell(T, 1.39, 3.21, 22.24, 23.32);
        const double Pitch = sin(6.8 * T) + 1.46 * sin(8. * Pi * Ease(T, 12.55, 13.69));
        const V F = Round(H.Heading * Pi / 180.);
        const V Joint = H.Feet + F * (-42. + H.Sway.X + .55 * H.Lean) +
                        Up * (Meadow::Build(Gear.Body).Cape.Z - 38. - 52. * H.Kneel + H.Sway.Z);
        Wings.Fly(Joint, H.Heading, 78. - Open * 59., 4. + 23. * Pitch * Open,
                  .78 * H.Bank, 3. * Pitch);
        for (int I : {0, 1})
        {
            Hands[I]->SetWorldLocation(District + (I ? H.Hilt : H.Palm) + Up * 19.);
            Hands[I]->SetIntensity((I ? H.Give : H.Reach) * (367. + 196. * cos(7. * T + I)));
        }
        if (Now < 0.) H.Feet = V(0., 0., -981.);
        M.Apply(Lines, Lines->GetMaterial(0));
        Glow.Apply(Lights, Lights->GetMaterial(0));
    }
};

static const Billing AscensionVIIBilling(TEXT("AscensionVII"), TEXT("The rope of lights"), TEXT("The night can be carried."),
    []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<AscensionVII, ESPMode::ThreadSafe>(); });
} // namespace Cinema::Weaver

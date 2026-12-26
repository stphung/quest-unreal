#include "Cinema.h"
#include "Async/ParallelFor.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "QuestTerrainArt.h"
#include "Scenery.h"

// A high lake, where the first thing to fall upwards is a feather. The
// hero walks east (+X). The moon is to their left, above the far shore.
namespace Cinema
{
void AscensionScore(TArray<int16> &Out, double Seconds, int Level, double Beat, double Land, TConstArrayView<double> Steps);

namespace
{
using Meadow::Terra::Blend;
constexpr double Pi = UE_DOUBLE_PI, Tau = 2. * Pi;
const V Up(0., 0., 1.), East(1., 0., 0.), Across(0., 1., 0.);
V Round(double A) { return V(cos(A), sin(A), 0.); }

// A flight feather. A curved quill, a light vane on the windward side
// and a darker, broader one behind. The barbs separate near the tip.
void Feather(Mesh &M, V Root, V End, V Front, double Half, double Bow, int Seed, double Shine, bool Fine, bool Sunlit = false)
{
    const V Way = (End - Root).GetSafeNormal(), Edge = (Front ^ Way).GetSafeNormal();
    const V Out = Way ^ Edge;
    const int Rows = Fine ? 39 : 17;
    const double Tilt = .18 * sin(Seed * 1.73);
    const Finish Ink(Sunlit ? 0x38224f : 0x10213d, .65, .23, .13), Blue(Sunlit ? 0xb6583b : 0x217891, .58, .29, .26),
        Pearl(Sunlit ? 0xffbe64 : 0xa0e7df, .48, .28, .46 * Shine), Gilt(Sunlit ? 0xfff4bf : 0xffca71, .41, .46, .87 * Shine);
    auto Spine = [&](double T) {
        return FMath::Lerp(Root, End, T) + (Edge * Bow + Out * (Half * .64)) * sin(Pi * T);
    };
    constexpr double Cut[] = {-1., -.84, -.34, -.045, 0., .045, .34, .85, 1.};
    M.Patch(UE_ARRAY_COUNT(Cut), Rows, [&](int I, int J) -> Mesh::PatchSample {
        const double T = double(J) / (Rows - 1), A = Cut[I], F = FMath::Abs(A);
        const double Mark = .04 * sin(Seed * 3.2);
        const double Width = Half * FMath::Pow(FMath::Max(0., sin(Pi * T)), .59) * (1.28 - .57 * T);
        const double Split = (J + Seed * (A < 0 ? 3 : 5)) % 7 == 0 && T > .34 ? .32 * F * F : 0.;
        const double Lateral = A * Width * (1. - Split) * (A < 0. ? .86 : 1.12);
        const double Sweep = F * Width * (.6 + .25 * T);
        const V P = Spine(T) + Edge * Lateral + Way * Sweep + Out * (Lateral * Tilt - Width * (.25 * F * F + .12 * F));
        const V N = (Out + Edge * (.58 * A - Tilt) - Way * (.18 * cos(Pi * T))).GetSafeNormal();
        const double Band = T + F * .046 + Mark;
        Finish Dye = Blend(Ink, Blue, Ease(Band, .08, .73));
        Dye = Blend(Dye, Pearl, Ease(Band, .48, .93));
        Dye = Blend(Dye, Gilt, Ease(Band, .9, .98));
        if (I == 4 || (I == 8 && Seed % 3 == 1))
            Dye = Blend(Dye, Gilt, .52 + .4 * T);
        const double Barbs = .06 * sin(3.1 * J + Seed + 1.9 * F);
        return {P, N, Dye.Shade((A < 0. ? .73 : 1.) + Barbs - .18 * F)};
    });
    if (Fine)
        for (int K = 0; K < 10; ++K)
            M.Stem(Spine(.09 * K), Spine(.09 * (K + 1)), Half * (.038 - .003 * K), Half * (.035 - .003 * K), Gilt, 5);
}
} // namespace

// A small spray tucked behind each temple. Work on the finished, fitted
// headpiece so a hood and a helmet can both keep their own silhouette.
void AscensionCrest(Mesh &Headgear, const Meadow::Outfit &Gear)
{
    const auto &Body = Meadow::Build(Gear.Body);
    const double Scale = Body.Reach;
    V Base = Body.Skull + Up * (Body.Visor.Z - Body.Skull.Z);
    double Width = FMath::Abs(Body.Iris.X) * 2.5;
    for (const V &P : Headgear.VerticesSince(0))
        if (FMath::Abs(P.Z - Base.Z) < 12. * Scale)
            Width = FMath::Max(Width, FMath::Abs(P.X));
    for (int S : {-1, 1})
    {
        const V Side = East * S;
        const V Root = Base + Side * (Width * .68) - Across * (5. * Scale);
        for (int I = 0; I < Gear.Ascension; ++I)
        {
            // Overlapping rows, like the primaries and coverts in flight.
            const double Row = I / 5;
            const double U = (I % 5) * .25;
            const double A = .98 - .55 * U - .12 * Row;
            const V Tip = Side * (cos(A) * 32.) + Up * (sin(A) * 34.) - Across * (14. + 16. * U);
            const V End = Root + (Tip * (1. - .24 * U - .16 * Row) + Across * (Row * 6.)) * Scale;
            Feather(Headgear, Root, End, (Across + Side * .7).GetSafeNormal(), 4.4 * Scale, -S * 2., I, 1.6, false);
        }
    }
}

namespace
{
constexpr double Touch = 4.6, Heart = 6.55, Unfurl = 7.65, Leap = 10.1, Peak = 12.15, Fall = 14.45, Land = 16.5, Rest = 19.8;

struct Wing
{
    Mesh Plumes{false};
    UProceduralMeshComponent *Part = nullptr;
    int Side = 0, Bank = 0;

    // Long fingers at the ends, a shorter fan by the body and three
    // overlapping rows of coverts along the leading edge.
    void Make(int Sign, int Row, int Rank)
    {
        Side = Sign;
        Bank = Row;
        const V Y = Across * Sign;
        if (Row >= 4)
        {
            // Each purchase adds another gold primary to the high fan.
            // Only the last ascent has a third, downward-sweeping pair.
            const bool High = Row == 4;
            for (int I = 0; I < Rank; ++I)
            {
                const double U = I / 9., Bend = sin(Pi * U);
                const V Root = Y * (27. + 75. * U) - East * (15. + 22. * U) + Up * (20. + 26. * U);
                const V Tip = Y * (211. + 188. * U + 42. * Bend) - East * (66. + 74. * Bend) +
                    Up * (-34. + 236. * U - 28. * Bend + 9. * sin(I * 2.));
                Feather(Plumes, Root, Tip, East, 24. - 4. * U, -Sign * (17. + 17. * U), I, 1.46, true, High);
                Feather(Plumes, Root + East * 9., FMath::Lerp(Root, Tip, .62) + East * 13., East,
                        17., -Sign * 13., I + 11, 1.14, false, High);
            }
            return;
        }
        const int Count = Row == 0 ? 16 : 12 + Row * 6;
        for (int I = 0; I < Count; ++I)
        {
            const double U = double(I) / (Count - 1), A = U * 2.14 - .79;
            const double Arc = sin(Pi * U), J = sin(I * 7.31 + Row * 4.2);
            const V Root = Y * (8. + U * 169.) + Up * (4. + 125. * U - 21. * Arc) - East * (32. * Arc + 52. * U);
            const V Last = Y * (64. + 416. * U + 29. * sin(U * 3.7)) +
                Up * (-109. + 332. * U * U + 44. * U + 8. * J) - East * (80. + 84. * Arc + 50. * U);
            const double Shorten = Row == 0 ? 1. : Row == 1 ? .7 : Row == 2 ? .47 : .27;
            const V Start = Root + East * (Row * 13. + U * 6.) + Up * (5. * Row);
            const V End = Start + (Last - Root) * Shorten + Up * ((Row ? 5. : 0.) * J);
            Feather(Plumes, Start, End, East, (Row == 0 ? 25. : Row == 1 ? 17. : Row == 2 ? 12. : 9.) * (1. + .08 * J),
                    Sign * ((Row ? -11. : -32.) + 8. * cos(A)), I + 23 * Row, Row ? .93 : 1.3, Row < 2);
        }
    }
};

struct Ascension final : Film
{
    const bool Short;
    Meadow::Outfit Worn, Before;
    int Level = 1;
    FString TitleText;
    Mesh Sky{false}, Shore{false}, Lake{false}, Stars{false}, Reeds{false}, Quill{false};
    Wing Wings[12];
    int WingParts() const { return Last() ? 12 : Short ? 10 : 8; }
    double Doublings = 0.;
    UProceduralMeshComponent *Loose = nullptr, *Drops = nullptr, *Spray = nullptr, *Lines = nullptr;
    UMaterialInstanceDynamic *Light = nullptr;
    UPointLightComponent *Seed = nullptr, *Pinions[2] = {};

    explicit Ascension(bool Passing) : Short(Passing) {}
    bool Passing() const override { return Short; }
    bool Last() const { return Short && Level == 10; }
    double Length() const override { return !Short ? Rest : Last() ? 9.4 : 4.6; }
    double TitleAt() const override { return !Short ? Land + .53 : Last() ? 7.15 : 2.95; }
    const TCHAR *Title() const override { return *TitleText; }
    TConstArrayView<Caption> Captions() const override
    {
        static constexpr Caption LinesOfText[] = {
            {2.25, 5.65, TEXT("You have walked this road before.")},
            {11.35, 15.05, TEXT("This time, you rise.")}
        };
        return Short ? TConstArrayView<Caption>() : TConstArrayView<Caption>(LinesOfText);
    }
    void Cast(const Role &Part) override
    {
        Worn = Part.Now;
        Level = Short ? FMath::Clamp(Worn.Ascension, 1, 10) : 1;
        // One unit of span per doubling, including fractional doublings.
        Doublings = Short ? FMath::Log2(FMath::Max(1., Part.AscensionMultiplier)) : 0.;
        Worn.Ascension = Level;
        Before = Worn;
        Before.Ascension = Level - 1;
        static constexpr const TCHAR *Roman[] = {TEXT("I"), TEXT("II"), TEXT("III"), TEXT("IV"), TEXT("V"),
                                                TEXT("VI"), TEXT("VII"), TEXT("VIII"), TEXT("IX"), TEXT("X")};
        TitleText = FString::Printf(TEXT("ASCENSION %s"), Roman[Level - 1]);
    }

    void Horizon()
    {
        Highland::Hour Night;
        Night.Sun = {27900.f, -24200.f, 15700.f};
        Night.Glare = {.62f, .82f, 1.24f};
        Night.Shade = {.07f, .085f, .21f};
        Night.High = Daylight(0x080d32, .6f);
        Night.Middle = Daylight(0x26386d, .55f);
        Night.Low = Daylight(0x977197, .57f);
        Night.Near = Daylight(0x527eaf, .6f);
        Night.Core = Daylight(0x99ceec, .7f);
        Night.CloudLit = Daylight(0xa388ad, .48f);
        Night.CloudDark = Daylight(0x362751, .42f);
        Night.Veil = Daylight(0x4e5982, .47f);
        Night.Clouds = .58f;
        Night.Haze = .6f;
        Firmament(Sky, Night, 175., 1., .1f, 660, 138);
        for (int I : {0, 1})
        {
            Highland::Range Ridge;
            Ridge.From = 55.f;
            Ridge.To = 335.f;
            Ridge.Ground = -410.f;
            Ridge.Rise = I ? 650.f : 985.f;
            Ridge.Jag = I ? 3000.f : 6250.f;
            Ridge.Peak = I ? 2900.f : 6700.f;
            Ridge.Foot = I ? 6400.f : 14800.f;
            Ridge.Crest = I ? 12100.f : 26600.f;
            Ridge.Seed = I ? 19 : 42;
            Ridge.Snow = I ? .64f : .32f;
            Ridge.Wood = I ? .33f : .14f;
            Ridge.Columns = 1420;
            Ridge.Rows = 65;
            Mountains(Sky, Ridge, Night, .72);
        }

        FRandomStream R(714);
        for (int I = 0; I < 4800; ++I)
        {
            const double A = R.FRandRange(0., Tau), H = R.FRandRange(.07, 1.);
            const V N = Round(A) * sqrt(1. - H * H) + Up * H, U = (Up ^ N).GetSafeNormal();
            const double Star = FMath::Pow(R.FRand(), 5.), Radius = 18. + 45. * Star;
            Stars.Glow(N * 39000., U * Radius, (N ^ U) * Radius, Finish(I % 6 ? 0xbfe2ff : 0xffd296, 1., 0., .16 + 2.3 * Star));
        }
    }

    void Water()
    {
        constexpr int Rings = 124, Sides = 320;
        Lake.Patch(Sides + 1, Rings, [](int I, int J) -> Mesh::PatchSample {
            const V Way = Round(Tau * I / Sides);
            const V P = Way * (4. * J + .0049 * J * J * J);
            const double Wind = Highland::Broken(P.X * .017f, P.Y * .003f, 9, 4);
            const double S = .5 + .5 * sin(.045 * P.X + .059 * P.Y + 8. * Wind);
            const double Rill = Highland::Broken(P.X * .046f, P.Y * .006f, 74, 3);
            const double Far = Ease(J, 60., 120.);
            const V N = V(.028 * (S - .5), .075 * (Wind - .5), 1.).GetSafeNormal();
            const Finish Deep(0x142742, .29, .72, .36), Pale(0x6b8ab1, .34, .6, .58);
            return {P, N, Blend(Deep, Pale, .15 * S + .47 * Wind + .3 * Far + (Rill - .5) * .43)};
        });
        FRandomStream Pick(857);
        for (int I = 0; I < 530; ++I)
        {
            const double A = Pick.FRandRange(0., Tau);
            const V P = Round(A) * (4930. + 1100. * sin(A * 5. + .7) + 1220. * sin(8. * A) + Pick.FRandRange(0., 1400.));
            const double R = Pick.FRandRange(90., 360.);
            Meadow::Terra::Outcrop(Shore, P - Up * (R * .45), V(1.3, 1., .8) * R, Finish(0x27354b, .86, .12, .1), .75);
            if (I % 4)
                Pine(Shore, P, Pick.FRandRange(140., 497.), I, .22, 15);
        }
        for (int I = 0; I < 92; ++I)
        {
            const double A = Pick.FRandRange(0., Tau);
            const V P = Round(A) * Pick.FRandRange(520., 1300.);
            if (P.X > 0. || FMath::Abs(P.Y) < 535.) continue;
            const double R = Pick.FRandRange(9., 58.);
            Meadow::Terra::Outcrop(Shore, P - Up * (.31 * R), V(1.6, 1., .62) * R, Finish(0x32405a, .4, .37), .52);
            for (int J = 0; J < 10; ++J)
                Tuft(Reeds, P + Round(1.6 * J) * R * 1.1, Pick.FRandRange(25., 72.), Finish(0x478183, .8, .2, .12), I + J);
        }
    }

    // Both echoes use the same action. Give the downstroke and the
    // landing enough frames even in the very short one.
    double BeatAt() const { return !Short ? Leap : Last() ? 2.8 : 1.46; }
    double LandAt() const { return !Short ? Land : Last() ? 7.1 : 3.35; }
    double Story(double T) const
    {
        if (!Short) return T;
        if (T < BeatAt()) return FMath::Lerp(Last() ? Heart : Unfurl, Leap, T / BeatAt());
        if (T < LandAt())
        {
            const double U = (T - BeatAt()) / (LandAt() - BeatAt());
            // In the brief echo linger on the first downstroke and the
            // last moments of the descent. Cross the hover more quickly.
            return FMath::Lerp(Leap, Land, Last() ? U : .54 * U + .46 * Ease(U, 0., 1.));
        }
        return Land + (T - LandAt()) * (Last() ? 1.6 : 2.4);
    }
    static void Walk(double T, Actor &H)
    {
        const double Left = FMath::Max(0., 2.98 - T);
        const double Way = 126. * (Left > .8 ? Left - .4 : Left * Left / 1.6);
        H.Feet.X = -Way;
        H.Steps = 8. - Way / Actor::StepLength;
        H.Walk = Ease(Left, .01, .7);
    }
    TArray<double> Steps;
    void Music()
    {
        AscensionScore(Sound, Length() + (Short ? .18 : 3.26), Short ? Level : 0, BeatAt(), LandAt(), Steps);
    }
    void Draft() override
    {
        Actor Previous, H;
        for (double T = 0.; T <= 3.; T += .005)
        {
            Walk(T, H);
            if (T > 0. && int(H.Steps * 2.) != int(Previous.Steps * 2.))
                Steps.Add(T);
            Previous = H;
        }
        ParallelFor(4 + WingParts(), [&](int I) {
            if (I == 0) Music();
            else if (I == 1) Horizon();
            else if (I == 2) Water();
            else if (I == 3) Feather(Quill, -Up * 21., Up * 22., East, 6.3, 3., 4, 1.9, true);
            else Wings[I - 4].Make(I % 2 ? 1 : -1, (I - 4) / 2, Level);
        }, EParallelForFlags::Unbalanced);
    }
    void Raise(Set &Stage) override
    {
        using Paint = Set::EPaint;
        const auto Here = FTransform::Identity;
        Stage.Put(Sky, Paint::Solid, false, Here);
        Stage.Put(Stars, Paint::Glow, false, Here);
        Stage.Put(Lake, Paint::Solid, false, Here);
        Stage.Put(Shore, Paint::Living, false, Here);
        Stage.Put(Reeds, Paint::Living, false, Here);
        Loose = Stage.Put(Quill, Paint::Solid, false, Here);
        for (auto &W : MakeArrayView(Wings, WingParts()))
            W.Part = Stage.Put(W.Plumes, Paint::Solid, false, Here);
        Mesh Empty(false);
        Drops = Stage.Put(Empty, Paint::Glow, false, Here);
        Spray = Stage.Put(Empty, Paint::Smoke, false, Here);
        Lines = Stage.Put(Empty, Paint::Trail, false, Here);
        Light = Stage.Skin(Lines);
        Light->SetScalarParameterValue(TEXT("Reach"), 1000.f);
        Light->SetScalarParameterValue(TEXT("Power"), .86f);
        Seed = Stage.Lamp(V::ZeroVector, 290., FLinearColor(1.f, .59f, .23f), false);
        for (auto &Lamp : Pinions)
            Lamp = Stage.Lamp(V::ZeroVector, 660., FLinearColor(.24f, .83f, 1.f), false);
    }

    static double Alight(double T)
    {
        // A push from the surface, a slow crest and a quickening fall.
        if (T <= Leap || T >= Land) return 0.;
        if (T < Peak)
        {
            const double U = (T - Leap) / (Peak - Leap);
            return 1. - FMath::Square(1. - U);
        }
        if (T < Fall) return 1. - .085 * Ease(T, Peak, Fall);
        const double D = (T - Fall) / (Land - Fall);
        return .915 * (1. - D * D);
    }
    static double Recoil(double Age)
    {
        return Age < 0. ? 0. : sin(Age * 8.) * exp(-Age * 3.3);
    }
    // Each stroke starts at the shoulder. The outer rows follow it,
    // and the trailing leg finishes its kick after the breast rises.
    static double Stroke(double T)
    {
        return Swell(T, 9.89, 10.79, 10.9, 12.36) + .59 * Swell(T, 12.53, 13.43, 13.57, 14.85);
    }
    static V Handprint(const Meadow::Physique &Body)
    {
        return V(63. * Body.Reach, -Body.SwordArm.X + 11. * Body.Reach, 7. * Body.Reach);
    }

    void Move(double T, Actor &H) const
    {
        const auto &Body = Meadow::Build(Worn.Body);
        const Measure Size(Worn.Body);
        Walk(T, H);
        const double Gait = H.Walk * sin(Tau * H.Steps), Breath = sin(2.85 * T);
        const double Notice = Swell(T, .48, 1.68, 3.3, 4.94);
        const double Bend = Swell(T, 2.55, 3.95, 4.5, 5.65);
        const double Take = Swell(T, 3.05, 4.58, 7.26, 8.15);
        const double Pull = Ease(T, 4.94, 6.42);
        const double Brace = Swell(T, 6.24, 7.32, 7.61, 8.73);
        const double Spread = Swell(T, 7.5, 8.66, 9.18, 9.94);
        const double Coil = Swell(T, 9., 9.9, 9.92, 10.26);
        const double Open = Swell(T, 9.92, 10.95, 14.72, 16.8);
        const double Hang = Swell(T, 10.48, 12.1, 13.3, 15.2);
        const double Check = Swell(T, 14.3, 16.33, 16.49, 17.05);
        const double Catch = Swell(T, 16.41, 16.82, 17.12, 18.17);
        const double Plant = Swell(T, 16.12, 16.81, 17.16, 17.92);
        const double Drive = Stroke(T), Kick = Stroke(T - .24);
        const double ReachUp = Swell(T, 11.12, 12.28, 12.54, 13.57);
        const double Tuck = Swell(T, 13.46, 14.84, 15.06, 16.32);
        const double Rise = Ease(T, 17., 18.68);
        const double Study = Swell(T, 3.62, 4.83, 5.36, 6.55);
        const double Test = Short && !Last() ? 0. : Swell(T, 17.38, 18.64, 18.85, 20.18);
        const double After = Recoil(T - 2.84) + Recoil(T - 7.89) + Recoil(T - 16.61);
        H.Gear = T >= Leap ? &Worn : &Before;
        H.Stow = 1.;
        H.Airborne = Alight(T) * (Short ? 122. + 15. * Doublings * Doublings : 365.);
        if (Last())
            H.Airborne += 8040. * Swell(T, 10.65, 12.67, 14.01, 15.94);
        H.Feet.Z = H.Airborne;
        const double Air = Swell(T, Leap, 10.61, 15.67, Land);
        const double Leg = Air * (Body.LeadKnee.Z - Body.LeadAnkle.Z);
        H.Lead = {Leg * (.11 + .32 * Kick - .48 * ReachUp + .23 * Tuck),
                  Leg * (.24 + .75 * Kick + .58 * Tuck), Air * (21. + 23. * ReachUp + 12. * Tuck)};
        H.Rear = {Leg * (-.29 - .36 * Kick + .56 * ReachUp),
                  Leg * (.39 + .47 * ReachUp + .29 * Kick - .22 * Tuck), Air * (48. + 18. * Kick - 25. * Tuck)};
        H.Kneel = Swell(T, 16.45, 16.8, 17.27, 18.19);
        H.Gather = .53 * Ease(T, 2.5, 3.3) - .38 * Ease(T, 7.3, 8.5) + .21 * Rise;
        H.Lean = 2. + 12. * Bend - 6. * Pull + 25. * Brace - 6. * Spread + 31. * Coil -
            8. * Open - 16. * Drive + 21. * ReachUp + 16. * Tuck + 7. * Check + 62. * Catch + 5. * After + 1.2 * Breath;
        H.Sway = V(9. * Bend + 11. * Brace + 12. * Coil + 15. * Drive - 12. * ReachUp + 13. * Catch + 3. * After,
                   2.1 * Gait - 6. * Bend + 4. * Brace - 5. * Coil + 11. * Hang - 8. * Kick + 6. * Catch + 1.7 * sin(T * 1.6),
                   -2. * Gait * Gait - 8. * Bend - 16. * Brace - 27. * Coil - (17. + 45. * (1. - Size.Reach)) * Catch -
                   3. * After + .71 * Breath + 19. * Kick - 14. * ReachUp - 11. * Tuck);
        H.Twist = 7. * Gait + 14. * Bend - 17. * Take * Pull + 12. * Spread - 9. * Coil +
            24. * Hang - 18. * Drive - 12. * Check - 17. * Catch - 6. * Rise + 2.8 * sin(1.9 * T);
        H.Bank = 3.2 * Gait - 6. * Bend + 5. * Brace + 11. * Hang - 10. * Kick + 14. * Catch + 1.4 * sin(T * 2.);
        H.Shrug = 2. * Gait + 1.4 * Breath + 4. * Take - 5. * Brace + 6. * Spread + 5. * Coil +
            2. * Open - 5. * Catch - 2. * Rise + 2. * After;
        H.Breath = .45 * Breath + .74 * Take - 1.2 * Brace + .9 * Spread - .84 * Coil + .83 * Open - Catch;
        H.Look = -21. * Notice - 12. * Bend - 6. * Take - 27. * Spread + 38. * Hang - 20. * Check +
            21. * Test - 29. * Study + 4. * sin(1.4 * T);
        H.Nod = 4. + 16. * Notice + 10. * Bend + 11. * Take * Pull + 18. * Brace - 14. * Spread +
            16. * Coil - 23. * Swell(T, 9.67, 10.31, 13.78, 15.02) - 11. * Stroke(T + .26) + 12. * Hang +
            14. * Check + 23. * Catch - 10. * Rise + 23. * Test + 6. * Study + 2. * Breath;
        H.Tip = -6. * Take + 8. * Spread - 6. * Hang + 3. * sin(1.33 * T);
        H.Lids = FMath::Max3(Swell(T, 6.15, 6.5, 7.73, 8.16), Swell(T, 9.58, 9.89, 10.26, 10.63),
                              Swell(T, 16.46, 16.6, 17., 17.42));
        H.Eyes = FVector2D(-.6 * Notice - .7 * Spread + .68 * Hang - .73 * Study + .6 * Test,
                           -.7 * Notice + .62 * Open - .71 * Check - .49 * Study - .6 * Test);

        const V Pivot = H.Feet + H.Sway - Up * (50. * H.Kneel);
        const double Arm = Size.Reach;
        const V Left = V(Body.GuardArm.Y, -Body.GuardArm.X, Body.GuardArm.Z);
        const V Right = V(Body.SwordArm.Y, -Body.SwordArm.X, Body.SwordArm.Z);
        const double Held = Swell(T, 5.68, 6.72, 7.47, 8.32);
        const double Push = Spread + Open + Check * (1. - Open);
        H.Reach = FMath::Max(Take, Swell(T, 6.4, 7.6, 17., 18.65));
        const V Offer = Left + V(54., -14., -23. + 17. * Ease(T, 3.4, 4.84)) * Arm;
        const V Palm = FMath::Lerp(Offer, V(Body.Visor.Y + 8., -7., Body.Ribs.Z + 9.), Pull);
        const double Float = Swell(T, 10.72, 11.93, 13.01, 14.68);
        const V Wide(14. - 32. * Push + 31. * Float - 29. * Drive - 39. * Catch, -17. - 52. * Push - 38. * Catch,
                     -61. + 43. * Push + 24. * Spread + 19. * Check - 23. * Float + 36. * ReachUp - 29. * Kick + 51. * Catch);
        H.Palm = Pivot + FMath::Lerp(Palm, Left + Wide * Arm, Ease(T, 7.34, 8.48));
        H.Wrist = FRotator(-66. * Take + 29. * Held + 46. * Push, 17. * Take, 8. + 38. * Push);
        H.Give = Swell(T, 4.97, 6.32, 20.55, 22.83);
        const V Other(15. - 23. * Push + 28. * Catch + 43. * Hang - 28. * Kick + 39. * Tuck,
                      13. + 55. * Push - 21. * Hang - 31. * Tuck,
                      -63. + 52. * Push + 8. * Spread + 47. * Hang - 38. * Kick + 22. * ReachUp - 36. * Tuck);
        const V Fist = Right + V(56., -4., 1. + 5. * Breath) * Arm;
        const V Clasp(Body.Visor.Y + 8., 12., Body.Ribs.Z - 10.);
        H.Hilt = Pivot + FMath::Lerp(FMath::Lerp(Right + Other * Arm, Clasp, Held), Fist, Test);
        H.Hilt = FMath::Lerp(H.Hilt, H.Feet + Handprint(Body), Plant);
        H.Steel = FRotator(0., -90., 0.).Quaternion() *
            FRotator(51. * Held - 44. * Push + 52. * Test, -9. - 17. * Test, 16. * Push + 22. * Test).Quaternion();
        if (!Short && T > 18.38)
        {
            const double Follow = Ease(T, 18.38, 19.49), Reach = Ease(T, 19.22, 20.61);
            const double Close = Ease(T, 21.05, 22.52), Dip = Swell(T, 20.61, 20.92, 20.95, 21.47);
            H.Look -= 47. * Follow - 22. * Reach - 12. * Close + 6. * Follow * sin(5. * T);
            H.Nod += -24. * Follow + 44. * Reach + 8. * Dip + 7. * Close;
            H.Eyes = FVector2D(-.71 * Follow + .46 * Close, .84 * Follow - 1.48 * Reach);
            H.Tip += 11. * Follow - 15. * Reach;
            H.Twist += -19. * Follow + 26. * Reach - 15. * Close;
            H.Lean += -5. * Follow + 11. * Reach + 3. * Dip - 8. * Close;
            H.Sway.Y -= 8. * Follow - 9. * Close;
            H.Lids = Swell(T, 21.94, 22.18, 22.42, 22.84);
            H.Reach = FMath::Max(H.Reach, Reach);
            const V Waiting = Left + V(48., -21., -14. - 12. * Dip) * Arm;
            H.Palm = H.Feet + H.Sway + FMath::Lerp(Waiting, V(Body.Visor.Y + 11., -12., Body.Ribs.Z + 1.), Close);
            H.Wrist = FRotator(-66. + 25. * Close, 17., 8. + 22. * Dip);
        }
    }

    void Camera(double T, double Now, Shot &Out) const
    {
        auto &Cam = Out.Camera;
        const auto &H = Out.Hero;
        const Measure Size(Worn.Body);
        const double Eye = Meadow::Build(Worn.Body).Visor.Z;
        const V Mark = H.Feet + Up * Eye;
        if (Now < 0.)
        {
            Out.Cut = 9;
            Cam = {V(234., 434., 24.), V(-385., -850., 133. + 14. * sin(Now * .28)), 49., 930., 8.};
        }
        else if (T < 3.32)
        {
            Out.Cut = 1;
            const double U = Ease(T, -.6, 3.7);
            Cam = {V(40. + 129. * U, 648. - 69. * U, 212. - 131. * U), H.Feet + V(84., -24., Eye * .55),
                   59., 703. - 120. * U, 4.};
        }
        else if (!Short && T < 6.58)
        {
            Out.Cut = 2;
            const double U = Ease(T, 3., 6.94);
            Cam = {Mark + V(245. - 41. * U + 24. * Size.Broad, 104. - 74. * U, -25. + 35. * U),
                   Mark + V(35. - 17. * U, -16. + 12. * U, -38. + 22. * U), 47., 0., 4.6};
        }
        else if (!Short && T < 8.19)
        {
            Out.Cut = 3;
            const double U = Ease(T, 6.23, 8.6);
            Cam = {V(185. + 170. * U, 304. + 108. * U, 714. - 160. * U), V(9., 0., 84.), 49., 0., 7., -10. + 10. * U};
        }
        else if (T < 12.37 || (Short && !Last() && T < 16.32))
        {
            Out.Cut = 4;
            const double U = Ease(T, 7.7, 12.9);
            const double A = FMath::Lerp(.44, -.1, U) + (Short ? .1 * sin(Level * 4.) : 0.);
            const double Distance = (998. + 382. * U) * (Short ? .87 + .043 * Doublings : 1.);
            const double Follow = FMath::Max(0., H.Airborne - 392.);
            Cam = {Round(A) * Distance + Up * (104. - 78. * U + Follow),
                   H.Feet + Up * (Eye * .64 + 118. * Swell(T, 7.9, 9.65, 10.01, 10.93)
                       - 45. * Swell(T, 10.1, 10.9, 11.15, 12.25) + 67. * Ease(T, 11.25, 12.5)), 57., 0., 8.};
        }
        else if (Last() && T < Fall)
        {
            Out.Cut = 8;
            const double U = Ease(T, 12.01, 14.81);
            Cam = {Mark + Round(.49 - .93 * U) * (2090. - 296. * U) + Up * (301. - 441. * U),
                   H.Feet + Up * (.72 * Eye), 57., 0., 9.};
        }
        else if (T < Fall)
        {
            Out.Cut = 5;
            const double U = Ease(T, 12., 14.87);
            Cam = {Mark + V(176. + 71. * U, 158. - 101. * U, -14. + 59. * U), Mark + V(0., 8. - 19. * U, -7.), 49., 0., 3.8};
        }
        else if (T < 16.32)
        {
            Out.Cut = 6;
            const double U = Ease(T, Fall, Land);
            const double Distance = Last() ? 1.21 : 1.;
            Cam = {V((1330. - 201. * U) * Distance, (355. + 235. * U) * Distance,
                     143. - 89. * U + FMath::Max(0., H.Airborne - 405.)),
                   H.Feet + V(-24., 0., Eye * .83 + 85. - 67. * U), 57., 0., 6.};
        }
        else
        {
            // Meet the hand at water level. Rise with the face, leaving
            // space on the far side for the title and the returning quill.
            Out.Cut = 7;
            const double Rise = Ease(T, 17.06, 18.65), Slide = Ease(T, 16., 20.75);
            const double Approach = 1. - Ease(T, 16.49, 16.86);
            Cam = {V(346. + 54. * Slide, 441. - 353. * Slide + 70. * Approach, 32. + 142. * Rise),
                   H.Feet + V(23. - 35. * Rise, -92. * Slide, Eye * (.47 + .36 * Rise + .13 * Approach)),
                   57. - 7. * Slide, 0., 6.};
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
        const double Catch = Ease(T, 2.22, Touch), Draw = Ease(T, Touch, Heart);
        const V Start(70., -48., 9.);
        // Seat the quill between the thumb and curled fingers. The wrist
        // rolls in as the hand travels to the chest.
        const V Grip = H.Palm + Across * (7. * Body.Reach * (1. - Draw)) + Up * (23. - 16. * Draw);
        V P = FMath::Lerp(Start, Grip, Catch) +
            V(14. * sin(Catch * Tau), -27. * sin(Pi * Catch), 15. * sin(Pi * Catch));
        double Alive = 1. - Ease(T, Heart - .46, Heart + .12);
        FRotator Spin(-77. + 88. * Catch, 29. + 349. * Catch, 9. + 12. * sin(T * 3.) * Catch);
        double Lit = (1. - Ease(T, Heart + .08, Unfurl + .14)) * (.17 + .83 * Catch + 1.04 * Draw);
        V Hold = FMath::Lerp(P, H.Feet + H.Sway + V(Body.Visor.Y + 13., -12., Body.Ribs.Z), Draw);
        if (!Short && T > 18.5)
        {
            // One feather survives the shower. It rocks edge to edge
            // until the left hand takes its weight and draws it in.
            const double U = Ease(T, 18.56, 20.68), Close = Ease(T, 21.05, 22.52);
            const double Rock = sin(4. * Pi * U) * (1. - U);
            const V Free(31. + 18. * U, -56. - 52. * Ease(U, .54, .85) + 33. * Rock, Body.Visor.Z + 105. - U * 126.);
            P = FMath::Lerp(Free, H.Palm + Across * (7. * Body.Reach) + Up * 22., Ease(T, 19.88, 20.68));
            Spin = FRotator(11. + 27. * Rock, 18. + 360. * U, 6. + 63. * Rock - 17. * Close);
            Alive = Ease(T, 18.5, 18.83);
            Lit = Alive * (.39 + .54 * U + .42 * Swell(T, 20.47, 20.68, 20.74, 21.24) - .31 * Close);
            Hold = P;
        }
        Loose->SetWorldTransform(FTransform(Spin, District + P, V(FMath::Max(.001, Alive))));
        Point(Hold, 18., 0xffcb66, Lit * .32);
        Point(Hold, 49., 0xffac42, Lit * .11);
        Seed->SetWorldLocation(District + Hold + East * 13.);
        Seed->SetIntensity(345. * Lit);
        const double Full = Swell(T, Unfurl, 9.33, 16.29, 17.84);
        const V Root = H.Feet + H.Sway + V(Body.Cape.Y - 42. * Body.Reach + 49. * H.Kneel, 0.,
                                            Body.Cape.Z - 34. * Body.Reach - 70. * H.Kneel);
        for (auto &W : MakeArrayView(Wings, WingParts()))
        {
            const double S = W.Side;
            const double D = T - (3 - FMath::Min(W.Bank, 3)) * .061 - S * .054 * Full;
            const double Open = Swell(D, Unfurl, 9.13, 16.14, 17.75);
            const double Beat = Stroke(D);
            const double Brake = Swell(D, 14.27, 15.74, 16.13, 16.93);
            const double Lift = Swell(D, 9.04, 9.87, 9.88, 10.58);
            const double Roll = 8. * S * Swell(D, 11.13, 12.5, 13.07, 14.99);
            const double Fan = Swell(D, 10.16, 11.91, 14.37, 16.12);
            double Pitch = 26. * Lift - 42. * Beat + 17. * Brake + 5. * sin(D * 2.3 + S * .36) + Roll;
            double Fold = 68. * (1. - Open) + 9. * Beat + 6. * sin(D * 1.45);
            double Scale = Open * (Short ? .65 + .09 * Doublings : 1.);
            V Joint = Root + Across * (S * Body.GuardArm.X * .58);
            if (W.Bank >= 4)
            {
                const bool Upper = W.Bank == 4;
                Pitch = .46 * Pitch + (Upper ? 23. + 19. * Fan : -36. - 28. * Fan);
                Fold += 11. + 6. * sin(3. * T);
                Joint -= East * 39.;
                Scale *= Upper ? .77 + .22 * Fan : .88 * Fan;
            }
            const FQuat Turn = FQuat(Up, S * FMath::DegreesToRadians(Fold)) * FQuat(East, S * FMath::DegreesToRadians(Pitch));
            W.Part->SetWorldTransform(FTransform(Turn, District + Joint, V(FMath::Max(.0001, Scale))));
            W.Part->SetVisibility(Scale > .001);
            if (W.Bank == 1)
            {
                auto *Lamp = Pinions[S > 0. ? 1 : 0];
                const V Here = Root + Turn.RotateVector(V(0., 134. * S, 91.) * Scale);
                Lamp->SetWorldLocation(District + Here);
                Lamp->SetIntensity(Open * 4700.);
                Point(Here, 182., 0x63eeff, .13 * Open);
            }
        }
        // A new star joins the arc on each ascent. At ten it closes
        // into the wreath, with the stars embedded in the aurora.
        if (Short && !Last() && T > Leap && T < Land)
        {
            for (int I = 0; I < Level; ++I)
            {
                const double A = (I - .5 * (Level - 1)) * .29;
                const double U = Swell(T, Leap + .26 * FMath::Abs(A), 11.82, 14.39, 16.28);
                const V N = Across * sin(A) + Up * cos(A);
                const V Star = H.Feet - East * 283. + Up * (Body.Ribs.Z - 289. * (1. - U))
                    + N * ((215. + 23. * Doublings) * U) + Across * (sin(A) * 282.);
                Point(Star, 51., 0xffa543, .79 * U);
                Point(Star, 14., 0xfff5cd, 3.1 * U);
                Glow.Glow(Star, (East ^ N) * 4., N * 68., Finish(0xffdf91, 1., 0., 1.5 * U));
            }
        }
        // At ten the lake sends a flight of ten stars up with the hero.
        // Each breaks into a fine trail where the air turns them outwards.
        if (Last())
        {
            // Beyond the peaks the veils curl into a wreath. The two
            // rims undulate at different depths as the camera crosses.
            const double Crown = Swell(T, 11.04, 12.48, 14.08, 15.57);
            if (Crown > 0.)
            {
                const V Center = H.Feet + Up * (Body.Ribs.Z + 3.) - East * 620.;
                for (int I = 0; I < 340; ++I)
                {
                    const double A = Tau * I / 340., Wave = sin(7. * A - 2.2 * T) + .4 * sin(17. * A + 3. * T);
                    const V N = Across * cos(A) + Up * sin(A), Along = East ^ N;
                    const V Rim = Center + Across * (cos(A) * 418.) + N * (535. + 43. * Wave + 420. * (1. - Crown))
                        + East * (169. * sin(3. * A - T));
                    const double Ray = .48 + .32 * sin(39. * A + 1.6 * T) + .18 * cos(91. * A + Wave);
                    const V Brush = N * (214. + 157. * Ray) + Along * (84. + 46. * Wave);
                    Glow.Glow(Rim, Along * 88., Brush, Finish(0x45edc9, 1., 0., .14 * Ray * Crown));
                    Glow.Glow(Rim + Brush * .65, Along * 106., Brush, Finish(0xb276ff, 1., 0., .11 * Ray * Crown));
                    Glow.Glow(Rim - Brush * .31, Along * 68., Brush * .28, Finish(0xbfffee, 1., 0., .14 * Ray * Crown));
                    if (I % 34 == 0)
                    {
                        Point(Rim, 67., 0xffc16b, .67 * Crown);
                        Point(Rim, 17., 0xffebbc, 2.7 * Crown);
                        Glow.Glow(Rim, Along * 6., N * 116., Finish(0xffda83, 1., 0., 1.3 * Crown));
                    }
                }
            }
            for (int I = 0; I < 10; ++I)
            {
                const double Age = T - 9.37 - (I % 5) * .23 - .16 * sin(I * 4.82);
                const double Side = I < 5 ? -1. : 1.;
                const double Angle = .27 + .15 * (I % 5);
                auto Star = [&](double U) {
                    const double D = 172. + 217. * U + 77. * U * U;
                    return V(-D, Side * (145. + Angle * D + 134. * U), U * (581. - 45. * U + 69. * sin(I * 2.6)));
                };
                if (Age <= 0. || Age >= 5.) continue;
                Point(Star(Age), 17., 0xffbf59, 1.28 * Swell(Age, 0., .3, 2.32, 3.8));
                for (int J = 0; J < 64; ++J)
                {
                    const double U = Age - .024 * J;
                    if (U <= 0.) break;
                    const double Bright = Swell(U, 0., .3, 2.32, 3.8) * FMath::Square(1. - J / 64.);
                    const V Center = Star(U);
                    Trails.Ribbon(Center, Star(U + .024), Wide * 2., Wide * 2., 0., 0., Finish(0xffdf95, 1., 0., 1.68 * Bright));
                    Point(Center + Wide * (.55 * J * sin(I + J * 2.36)), 3., 0xffce73, 1.7 * Bright);
                }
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
            for (int K = 0; K < 90; ++K)
            {
                auto Wave = [&](int J) {
                    const double Phase = Tau * J / 90.;
                    return Round(Phase) * (1. + .023 * sin(Phase * 5. + Age) + .012 * cos(Phase * 17. - Age * 4.));
                };
                const V A = Wave(K), B = Wave(K + 1);
                const V O = Where + Up * 1.3;
                Trails.Ribbon(O + A * R, O + B * R, A * (1.1 + .008 * R), B * (1.1 + .008 * R), 0., 0.,
                              Finish(0xa3efff, 1., 0., M * (.61 + .28 * sin(K * .8 + Age * 8.) + .1 * cos(K * 1.77 - Age * 4.))));
            }
        };
        for (double Step : Steps)
        {
            Actor At;
            Walk(Step, At);
            Ripple(At.Feet + East * 22. + Across * ((int(At.Steps * 2.) % 2 ? 1 : -1) * Body.LeadAnkle.X), T - Step, 124., .76);
        }
        Ripple(Start, T - 2.2, 92., .9);
        Ripple(Handprint(Body) * V(1., 1., 0.), T - 16.81, 121., 1.4);
        for (int I = 0; I < 4; ++I)
        {
            Ripple(V::ZeroVector, T - Heart - I * .25, 400., 1.1 - .18 * I);
            Ripple(V::ZeroVector, T - Leap - I * .15, 724., 1.26 - .22 * I);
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
            const double Down = (T - 15.65 - Age) / 3.5;
            if (Down > 0. && Down < 1.)
            {
                const V Dust = Dir * (72. + Radius * .83 + 98. * Down) + Up * (42. + 565. * Wild - Down * Down * 495.);
                Point(Dust, 1.3 + 1.88 * Wild, I % 3 ? 0xffd88e : 0x89ffff, 1.2 * sin(Pi * Down));
            }
            if (I > 470) continue;
            const double Time = T - (T < 14. ? Leap : Land) - Age * .16;
            const double Energy = T < 14. ? 1. : .58;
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
        Trails.Apply(Lines, Lines->GetMaterial(0));
        Light->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
    }

    void Play(double Now, Shot &Out) override
    {
        const double T = Story(FMath::Max(0., Now));
        Move(T, Out.Hero);
        Camera(T, Now, Out);
        if (Now < 0.) Out.Hero.Feet = V(-9100., 0., -410.);
        auto &L = Out.Light;
        L.SunYaw = 139.;
        L.SunPitch = -24.;
        L.Sun = 6.2;
        L.SunTint = FLinearColor(.55f, .74f, 1.f);
        L.Sky = 1.78;
        L.Fill = L.Bounce = L.Face = L.Rim = 0.;
        L.Air = FLinearColor(.13f, .18f, .34f);
        L.Veil = 1250.;
        L.Density = .055;
        L.Haze = .37;
        L.Bloom = .27;
        L.Shadows = 2100.;
        Out.Dark = Now < 0. ? 0. : 1. - Ease(Now, 0., Short ? .28 : .78);
        Effects(T, Out);
    }
};
} // namespace

static const Billing FirstAscensionBilling(TEXT("FirstAscension"), TEXT("The first Ascension"), TEXT("A feather rises from the lake."),
    []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<Ascension, ESPMode::ThreadSafe>(false); });
static const Billing NextAscensionBilling(TEXT("NextAscension"), TEXT("A later Ascension"), TEXT(""),
    []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<Ascension, ESPMode::ThreadSafe>(true); });
} // namespace Cinema

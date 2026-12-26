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

// The first pair are the two real props. Use this same socket and quill
// for the loose feather, the fitted one and the crest worn on the road.
V Temple(const Mesh &Headgear, const Meadow::Outfit &Gear)
{
    const auto &Body = Meadow::Build(Gear.Body);
    const double Scale = Body.Reach;
    const V Base = Body.Skull + Up * (Body.Visor.Z - Body.Skull.Z);
    double Width = FMath::Abs(Body.Iris.X) * 2.5;
    for (const V &P : Headgear.VerticesSince(0))
        if (FMath::Abs(P.Z - Base.Z) < 12. * Scale)
            Width = FMath::Max(Width, FMath::Abs(P.X));
    return Base + East * (Width * .68) - Across * (5. * Scale);
}

FQuat QuillAngle(int S)
{
    const V Side = East * S;
    const V Way = Side * (cos(.98) * 32.) + Up * (sin(.98) * 34.) - Across * 14.;
    return FRotationMatrix::MakeFromZX(Way, Across + Side * .7).ToQuat();
}

constexpr double QuillLength = 36.2, QuillWidth = 5.1, QuillBow = 2.;

void FirstQuill(Mesh &M, int S, double Scale, V Root, FQuat Angle)
{
    Feather(M, Root, Root + Angle.GetUpVector() * (QuillLength * Scale), Angle.GetForwardVector(),
            QuillWidth * Scale, -S * QuillBow, 4, 1.9, true);
}
} // namespace

void AscensionCrest(Mesh &Headgear, const Meadow::Outfit &Gear)
{
    const double Scale = Meadow::Build(Gear.Body).Reach;
    const V Seat = Temple(Headgear, Gear);
    for (int S : {-1, 1})
    {
        const V Side = East * S;
        const V Root = Seat * V(S, 1., 1.);
        FirstQuill(Headgear, S, Scale, Root, QuillAngle(S));
        for (int I = 1; I < Gear.Ascension; ++I)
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
constexpr double Touch = 4.6, Pin = 6.98, Ignite = 7.69, Heart = 8.59, Unfurl = 9.35;
constexpr double Leap = 11.8, Peak = 13.85, Fall = 16.15, Land = 18.2, Rest = 26.;

const V LakeFeather(70., -48., 9.), Window(577., -3790., 148.);
const V Moon = Round(4.82) * 32000. + Up * 7570.;

struct Wing
{
    // Single outer primaries, then small overlapping groups of coverts.
    struct Fan
    {
        Mesh Plumes{false};
        UProceduralMeshComponent *Part = nullptr;
        double Break = 0.;
        TArray<V> Beads;
    };
    TArray<Fan> Fans;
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
            Mesh &Plumes = Fans.AddDefaulted_GetRef().Plumes;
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
        Fans.SetNum(Rank == 1 ? (Row ? 5 : Count) : 1);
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
            Fan &Group = Fans[I * Fans.Num() / Count];
            if (Rank == 1)
            {
                Group.Break = Land + .51 + .17 * Row + .51 * (1. - U) + .036 * Sign;
                const int Beads = Row ? 4 : 19;
                for (int K = 0; K < Beads; ++K)
                {
                    const double Along = (K + .6) / Beads;
                    Group.Beads.Add(FMath::Lerp(Start, End, Along) + V(9. * sin(K * 3.7), J * 11., 7. * cos(K * 1.3)));
                }
            }
            Feather(Group.Plumes, Start, End, East, (Row == 0 ? 25. : Row == 1 ? 17. : Row == 2 ? 12. : 9.) * (1. + .08 * J),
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
    Mesh Sky{false}, Shore{false}, Lake{false}, Stars{false}, Reeds{false};
    Mesh Quills[2] = {Mesh(false), Mesh(false)};
    V Seat = V::ZeroVector, Root = V::ZeroVector, Sight = V::ForwardVector;
    double Picture = 0.;
    Wing Wings[12];
    int WingParts() const { return Last() ? 12 : Short ? 10 : 8; }
    double Doublings = 0.;
    UProceduralMeshComponent *Loose[2] = {}, *FirstPair[2] = {}, *Gleam = nullptr, *Drops = nullptr, *Spray = nullptr, *Lines = nullptr;
    UMaterialInstanceDynamic *Light = nullptr;
    UPointLightComponent *Seed = nullptr, *Pinions[2] = {};

    explicit Ascension(bool Passing) : Short(Passing) {}
    bool Passing() const override { return Short; }
    bool Last() const { return Short && Level == 10; }
    double Length() const override { return !Short ? Rest : Last() ? 9.4 : 4.6; }
    double TitleAt() const override { return !Short ? Land + .6 : Last() ? 7.15 : 2.95; }
    const TCHAR *Title() const override { return *TitleText; }
    TConstArrayView<Caption> Captions() const override
    {
        static constexpr Caption LinesOfText[] = {
            {2.3, 5.7, TEXT("You have walked this road before.")},
            {13.1, 16.8, TEXT("This time, you rise.")}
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
        Night.Sun = Short ? Highland::Point{27900.f, -24200.f, 15700.f}
                          : Highland::Point{float(Moon.X), float(Moon.Y), float(Moon.Z)};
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

        if (!Short)
        {
            // The edge is bright, the seas on the face of the moon
            // colder and faintly flecked. Leave room for the title below.
            const V Face = -Moon.GetSafeNormal(), West = (Face ^ Up).GetSafeNormal(), High = West ^ Face;
            Sky.Patch(97, 33, [&](int I, int J) -> Mesh::PatchSample {
                const double R = J / 32., A = Tau * I / 96., X = R * cos(A), Y = R * sin(A);
                const double Sea = Highland::Broken(2.7 * X, 2.7 * Y, 31, 5);
                const double White = .84 * Ease(Sea, .32, .7) + .34 * Ease(R, .68, 1.);
                return {Moon + (West * X + High * Y) * 1290., Face,
                        Blend(Finish(0x849bb7, 1., 0., .86), Finish(0xe6faff, 1., 0., 1.87), White)};
            });
            Stars.Glow(Moon + Face * 10., West * 4900., High * 4900., Finish(0x8bbeff, 1., 0., .28));
            Stars.Glow(Window, East * 112., Up * 109., Finish(0xff9037, 1., 0., .87));
            // The storm is still beyond the hills. Only its upper
            // billows break the skyline, beside the red hairline.
            for (int I = 0; I < 4; ++I)
                Meadow::Terra::Cloudbank(Sky, V(-11200. + I * 210., -19400., 2580. + I * 711.),
                                        3190. - I * 362., 2910., I * 2.17,
                                        Finish(0x282842, 1., 0., .43), Finish(0xbbaad2, 1., 0., .64));
            Stars.Glow(Round(5.25) * 22200. + Up * 3610., (Up ^ Round(5.25)) * 8100., Up * 2680., Finish(0xff8c56, 1., 0., .32));
            for (int I = 0; I < 38; ++I)
            {
                const double A = 4.32 + .011 * I;
                const V Place = Round(A) * 28000. + Up * (6670. + 216. * sin(I * .39) + 53. * I + 47. * sin(4.2 * I));
                Stars.Glow(Place, (Up ^ Round(A)) * 601., Up * 52., Finish(0xec6347, 1., 0., .37));
            }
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
        if (!Short)
        {
            // Five fingertips, a snow shelf and one window above the mist.
            for (int I = 0; I < 5; ++I)
            {
                const double Height = 124. + 65. * sin(.8 * I);
                const V Place(-655. + I * 96., -1230. - 80. * sin(I * 1.3), 0.);
                Meadow::Terra::Outcrop(Shore, Place, V(51., 89., Height), Finish(0x31415a, .72, .21, .18), .38);
            }
            // Broken ribs of slate and a projecting cornice, with a few
            // wind-cut pines for scale between the rock and the lamp.
            const V Crag(1570., -4700., 0.);
            const Finish Slate(0x394464, .83, .08, .36), Snow(0xb9d6f4, .86, .01, .66);
            FRandomStream Ridge(972);
            for (int I = 0; I < 25; ++I)
            {
                const double U = I / 24., H = 301. + 714. * sin(Pi * U) + 110. * sin(13. * U);
                const V Face = Crag + V(84. * I - 803., Ridge.FRandRange(-230., 70.), 0.);
                Meadow::Terra::Outcrop(Shore, Face, V(233., 350., H * 1.12), Slate.Shade(.57 + .51 * Ridge.FRand()));
                Meadow::Terra::Outcrop(Shore, Face + Up * (H * .93) - East * 86.,
                                       V(229., 309., 98. + 78. * sin(U * Pi)), Snow.Shade(.83 + .24 * Ridge.FRand()));
                for (int J = 0; J < 3; ++J)
                {
                    const double Size = Ridge.FRandRange(61., 156.);
                    const V Spur = Face + Across * (330. + 83. * J) + Up * (.59 * H * (1. - .44 * J));
                    Meadow::Terra::Outcrop(Shore, Spur, V(Size, 142., H * .35), Slate.Shade(.81 + .42 * Ridge.FRand()));
                    if (I % 3) Pine(Shore, Spur + Up * (.23 * H), Size * 1.5, 23 * J + I, .37, 10);
                }
            }
            const Finish Wood(0x492f3a, .81, .05, .25);
            const V Hut = Window - Across * 92.;
            Shore.Block(Hut - Up * 47., V(114., 88., 106.), Wood);
            Shore.Tri(Window + V(-114., -3., 57.), Window + V(114., -3., 57.), Window + Up * 151., Wood, Across);
            for (int S : {-1, 1})
            {
                const V Eave = Hut + V(65. * S, 0., 101.);
                Shore.Block(Eave, V(93., 125., 12.), Slate, FRotator(-38. * S, 0., 0.));
                Shore.Block(Eave + Up * 13., V(93., 125., 4.), Snow, FRotator(-38. * S, 0., 0.));
            }
            Shore.Block(Hut + V(-52., -27., 131.), V(13., 14., 53.), Wood);
            Shore.Block(Window, V(21., 4., 25.), Finish(0xffce6c, 1., 0., 3.1));
            Shore.Block(Window + Across * 5., V(2., 2., 26.), Wood);
            Shore.Block(Window + Across * 5., V(22., 2., 2.), Wood);
        }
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
        AscensionScore(Sound, Length() + (Short ? .18 : 1.16), Short ? Level : 0, BeatAt(), LandAt(), Steps);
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
            else if (I == 3)
            {
                if (Short) return;
                Seat = Temple(Meadow::Traveler(Before).Headgear, Before);
                for (int J : {0, 1})
                    FirstQuill(Quills[J], J ? -1 : 1, Meadow::Build(Worn.Body).Reach, V::ZeroVector, FQuat::Identity);
            }
            else Wings[I - 4].Make(I % 2 ? 1 : -1, (I - 4) / 2, Level);
        }, EParallelForFlags::Unbalanced);
        if (!Short) Rainfall();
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
        for (auto &W : MakeArrayView(Wings, WingParts()))
            for (auto &Group : W.Fans)
                Group.Part = Stage.Put(Group.Plumes, Paint::Solid, false, Here);
        Mesh Empty(false);
        if (!Short)
        {
            for (int I : {0, 1})
            {
                Loose[I] = Stage.Put(Quills[I], Paint::Solid, false, Here);
                FirstPair[I] = Stage.Put(Quills[I], Paint::Solid, false, Here);
            }
            Gleam = Stage.Put(Empty, Paint::Glow, false, Here);
            Seed = Stage.Lamp(V::ZeroVector, 290., FLinearColor(1.f, .59f, .23f), false);
        }
        Drops = Stage.Put(Empty, Paint::Glow, false, Here);
        Spray = Stage.Put(Empty, Paint::Smoke, false, Here);
        Lines = Stage.Put(Empty, Paint::Trail, false, Here);
        Light = Stage.Skin(Lines);
        Light->SetScalarParameterValue(TEXT("Reach"), 1000.f);
        Light->SetScalarParameterValue(TEXT("Power"), .86f);
        for (auto &Lamp : Pinions)
            Lamp = Stage.Lamp(V::ZeroVector, 660., FLinearColor(.24f, .83f, 1.f), false);
    }

    double Alight(double T) const
    {
        // A push from the surface, a slow crest and a quickening fall.
        if (T <= Leap || T >= Land) return 0.;
        if (!Short)
        {
            // The first kick only clears the water. The toes drag and
            // the second stroke catches the weight just before it falls.
            if (T < 13.04) return .121 * Swell(T, Leap, 12.48, 12.54, 13.04);
            if (T < Fall) return Ease(T, 13.04, 14.86) - .085 * Ease(T, 14.86, Fall);
        }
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
    double Stroke(double T) const
    {
        if (!Short) return .67 * Swell(T, 11.59, 12.21, 12.34, 13.) + Swell(T, 13., 13.97, 14.07, 15.67);
        return Swell(T, 11.59, 12.49, 12.6, 14.06) + .59 * Swell(T, 14.23, 15.13, 15.27, 16.55);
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
        const double Take = Swell(T, 3.05, 4.58, 8.46, 9.53);
        const double Pull = Ease(T, 5.12, 6.1);
        const double Reveal = Swell(T, 5.67, 6.64, 7.27, 8.07);
        const double Flinch = Recoil(T - 7.98) + .7 * Recoil(T - Heart);
        const double Brace = Swell(T, 8.01, 9.17, 9.31, 10.43);
        const double Spread = Swell(T, 9.2, 10.36, 10.73, 11.64);
        const double Coil = Swell(T, 10.73, 11.6, 11.62, 11.96);
        const double Open = Swell(T, 11.62, 12.65, 16.42, 18.5);
        const double Hang = Swell(T, 12.18, 13.8, 15., 16.9);
        const double Check = Swell(T, 16., 18.03, 18.19, 18.75);
        const double Catch = Swell(T, 18.11, 18.52, 18.82, 19.87);
        const double Plant = Swell(T, 17.82, 18.51, 18.86, 19.62);
        const double Drive = Stroke(T), Kick = Stroke(T - .24);
        const double ReachUp = Swell(T, 12.82, 13.98, 14.24, 15.27);
        const double Tuck = Swell(T, 15.16, 16.54, 16.76, 18.02);
        const double Rise = Ease(T, 18.7, 20.51);
        const double Study = Swell(T, 3.62, 4.83, 5.36, 6.28);
        const double Test = Short && !Last() ? 0. : Swell(T, 19.08, 20.45, 20.75, 22.64);
        const double After = Recoil(T - 2.84) + Recoil(T - 9.59) + Recoil(T - 18.31);
        // In the first film the two quills stay with the head themselves.
        H.Gear = Short && T >= Leap ? &Worn : &Before;
        H.Stow = 1.;
        H.Airborne = Alight(T) * (Short ? 122. + 15. * Doublings * Doublings : 365.);
        if (Last())
            H.Airborne += 8040. * Swell(T, 12.35, 14.37, 15.71, 17.64);
        H.Feet.Z = H.Airborne;
        const double Air = Swell(T, Leap, 12.31, 17.37, Land);
        const double Leg = Air * (Body.LeadKnee.Z - Body.LeadAnkle.Z);
        H.Lead = {Leg * (.11 + .32 * Kick - .48 * ReachUp + .23 * Tuck),
                  Leg * (.24 + .75 * Kick + .58 * Tuck), Air * (21. + 23. * ReachUp + 12. * Tuck)};
        H.Rear = {Leg * (-.29 - .36 * Kick + .56 * ReachUp),
                  Leg * (.39 + .47 * ReachUp + .29 * Kick - .22 * Tuck), Air * (48. + 18. * Kick - 25. * Tuck)};
        if (!Short)
        {
            const double Drag = Swell(T, Leap, 12.21, 13., 13.47);
            H.Rear.Lift = FMath::Lerp(H.Rear.Lift, 4. - H.Airborne, Drag);
            H.Rear.Pitch = FMath::Lerp(H.Rear.Pitch, 13., Drag);
            H.Rear.Ahead -= 28. * Drag;
            // Carry the weight between the two footfalls. Only subtract
            // this shift from the ankles, never the opening walk.
            const double Step = Ease(T, 20.66, 21.41), Settle = Ease(T, 21.4, 22.07);
            const double Shift = 24. * Body.Reach * Ease(T, 20.76, 21.94);
            H.Feet.X += Shift;
            H.Lead.Ahead += 24. * Body.Reach * Step - Shift;
            H.Lead.Lift += 12. * sin(Pi * Step);
            H.Rear.Ahead += 24. * Body.Reach * Settle - Shift;
            H.Rear.Lift += 7. * sin(Pi * Settle);
        }
        H.Kneel = Swell(T, 18.15, 18.5, 18.97, 19.89);
        H.Gather = .53 * Ease(T, 2.5, 3.3) - .38 * Ease(T, 9., 10.2) + .21 * Rise;
        H.Lean = 2. + 12. * Bend - 6. * Pull - 3. * Reveal - 9. * Flinch + 25. * Brace - 6. * Spread + 31. * Coil -
            8. * Open - 16. * Drive + 21. * ReachUp + 16. * Tuck + 7. * Check + 62. * Catch + 5. * After + 1.2 * Breath;
        H.Sway = V(9. * Bend + 11. * Brace + 12. * Coil + 15. * Drive - 12. * ReachUp + 13. * Catch + 3. * After,
                   2.1 * Gait - 6. * Bend + 4. * Brace - 5. * Coil + 11. * Hang - 8. * Kick + 6. * Catch + 1.7 * sin(T * 1.6),
                   -2. * Gait * Gait - 8. * Bend - 16. * Brace - 27. * Coil - (17. + 45. * (1. - Size.Reach)) * Catch -
                   3. * After + .71 * Breath + 19. * Kick - 14. * ReachUp - 11. * Tuck);
        H.Twist = 7. * Gait + 14. * Bend - 9. * Take * Pull + 13. * Reveal + 12. * Spread - 9. * Coil +
            24. * Hang - 18. * Drive - 12. * Check - 17. * Catch - 6. * Rise + 2.8 * sin(1.9 * T);
        H.Bank = 3.2 * Gait - 6. * Bend + 5. * Brace + 11. * Hang - 10. * Kick + 14. * Catch + 1.4 * sin(T * 2.);
        H.Shrug = 2. * Gait + 1.4 * Breath + 4. * Take - 5. * Brace + 6. * Spread + 5. * Coil +
            2. * Open - 5. * Catch - 2. * Rise + 2. * After;
        H.Breath = .45 * Breath + .74 * Take - 1.2 * Brace + .9 * Spread - .84 * Coil + .83 * Open - Catch;
        H.Look = -21. * Notice - 12. * Bend - 6. * Take - 27. * Spread + 38. * Hang - 20. * Check +
            21. * Test - 29. * Study + 16. * Reveal - 18. * Swell(T, 5.26, 5.92, 6.17, 6.84) + 4. * sin(1.4 * T);
        H.Nod = 4. + 16. * Notice + 10. * Bend + 11. * Take * Pull - 19. * Reveal - 11. * Flinch + 18. * Brace - 14. * Spread +
            16. * Coil - 23. * Swell(T, 11.37, 12.01, 15.48, 16.72) - 11. * Stroke(T + .26) + 12. * Hang +
            14. * Check + 23. * Catch - 10. * Rise + 23. * Test + 6. * Study + 2. * Breath;
        H.Tip = -6. * Take + 8. * Spread - 6. * Hang + 3. * sin(1.33 * T);
        H.Lids = FMath::Max3(Swell(T, 6.45, 6.84, 9.43, 9.86), Swell(T, 11.28, 11.59, 11.96, 12.33),
                              Swell(T, 18.16, 18.3, 18.7, 19.12));
        H.Eyes = FVector2D(-.6 * Notice - .7 * Spread + .68 * Hang - .73 * Study + .6 * Test,
                           -.7 * Notice + .36 * Reveal + .62 * Open - .71 * Check - .49 * Study - .6 * Test);

        const V Pivot = H.Feet + H.Sway - Up * (50. * H.Kneel);
        const double Arm = Size.Reach;
        const V Left = V(Body.GuardArm.Y, -Body.GuardArm.X, Body.GuardArm.Z);
        const V Right = V(Body.SwordArm.Y, -Body.SwordArm.X, Body.SwordArm.Z);
        const double Held = Swell(T, 5.38, 6.13, 6.25, 6.99);
        const double Push = Spread + Open + Check * (1. - Open);
        H.Reach = FMath::Max(Take, Swell(T, 6.23, 9.3, 18.7, 20.46));
        const V Offer = Left + V(54., -14., -23. + 17. * Ease(T, 3.4, 4.84)) * Arm;
        const V CloseIn(Body.Visor.Y + 14., -24., Body.Ribs.Z + 15.);
        const V Palm = FMath::Lerp(Offer, CloseIn, Pull) + V(2., -20., 21.) * (Arm * Reveal);
        const double Float = Swell(T, 12.42, 13.63, 14.71, 16.38);
        const V Wide(14. - 32. * Push + 31. * Float - 29. * Drive - 39. * Catch, -17. - 52. * Push - 38. * Catch,
                     -61. + 43. * Push + 24. * Spread + 19. * Check - 23. * Float + 36. * ReachUp - 29. * Kick + 51. * Catch);
        H.Palm = Pivot + FMath::Lerp(Palm, Left + Wide * Arm, Ease(T, 8.47, 10.18));
        H.Wrist = FRotator(-66. * Take + 17. * Held + 46. * Push + 26. * Reveal,
                           17. * Take - 27. * Reveal, 8. + 38. * Push - 23. * Reveal);
        H.Left.Cradle = Swell(T, 3.25, 4.34, Touch, 5.01);
        H.Left.Pinch = Swell(T, Touch, 5.01, Pin, 7.35);
        H.Left.Open = Swell(T, Pin, 7.35, 10.58, 11.61) + Swell(T, 11.71, 12.73, 17.05, 18.13);
        H.Right.Open = Swell(T, 6.2, 6.67, 10.58, 11.61) + Swell(T, 11.71, 12.73, 18.86, 19.73);
        H.Give = Swell(T, 4.97, 6.17, 25.27, 25.83);
        const V Other(15. - 23. * Push + 28. * Catch + 43. * Hang - 28. * Kick + 39. * Tuck,
                      13. + 55. * Push - 21. * Hang - 31. * Tuck,
                      -63. + 52. * Push + 8. * Spread + 47. * Hang - 38. * Kick + 22. * ReachUp - 36. * Tuck);
        const V Fist = Right + V(56., -4., 1. + 5. * Breath) * Arm;
        const V Clasp(Body.Visor.Y + 8., 12., Body.Ribs.Z - 10.);
        H.Hilt = Pivot + FMath::Lerp(FMath::Lerp(Right + Other * Arm, Clasp, Held), Fist, Test);
        H.Hilt = FMath::Lerp(H.Hilt, H.Feet + Handprint(Body), Plant);
        H.Steel = FRotator(0., -90., 0.).Quaternion() *
            FRotator(51. * Held - 44. * Push + 52. * Test, -9. - 17. * Test, 16. * Push + 22. * Test).Quaternion();
        if (!Short && T > 20.08)
        {
            // The second feather finds the other hand. The shoulders
            // dip under it. A nod as it settles, then the hand falls.
            const double Follow = Ease(T, 20.08, 21.66), Reach = Ease(T, 21.27, 23.25);
            const double Close = Ease(T, 23.87, 24.75), Dip = Swell(T, 23.25, 23.69, 23.73, 24.2);
            const double Release = Ease(T, 25.03, 25.63);
            H.Look += 36. * Follow - 17. * Reach - 19. * Close + 5. * Follow * sin(5. * T) * (1. - Close);
            H.Nod += -24. * Follow + 44. * Reach + 8. * Dip - 18. * Close;
            H.Eyes = FVector2D(.68 * (Follow - Close), .84 * Follow - 1.48 * Reach + .64 * Close);
            H.Tip += -11. * Follow + 15. * Reach - 4. * Release;
            H.Twist += 19. * Follow - 26. * Reach + 7. * Close;
            H.Lean += -5. * Follow + 11. * Reach + 3. * Dip - 8. * Close;
            H.Sway.Y += 8. * (Follow - Close);
            H.Lids = Swell(T, 24.45, 24.67, 24.93, 25.27);
            const V Waiting = Right + V(48., 21., -14. - 12. * Dip) * Arm;
            const V Raised(Body.Visor.Y + 11., 42., Body.Visor.Z - 12.);
            H.Hilt = FMath::Lerp(H.Hilt, Pivot + FMath::Lerp(Waiting, Raised, Close), Reach * (1. - Release));
            H.Steel = FQuat::Slerp(H.Steel, FRotator(48. - 18. * Close, -102., 7. - 22. * Dip).Quaternion(), Reach * (1. - Release));
            H.Right.Cradle = Reach * (1. - Ease(T, 23.35, 24.));
            H.Right.Pinch = Swell(T, 23.35, 24., 24.75, 24.98);
            H.Right.Open = Swell(T, 24.75, 24.98, 25.34, 25.78);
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
            Cam = {V(40. + 129. * U, 648. - 69. * U, 168. - 87. * U), H.Feet + V(84., -24., Eye * .74),
                   74., 703. - 120. * U, 4.};
        }
        else if (!Short && T < 7.6)
        {
            Out.Cut = 2;
            const double U = Ease(T, 3., 6.64), Turn = Ease(T, 5.26, 7.92);
            Cam = {Mark + V(245. - 32. * U + 32. * Size.Broad, 104. - 74. * U - 178. * Turn, -25. + 35. * U + 26. * Turn),
                   Mark + V(35. - 11. * U, -16. - 2. * Turn, -38. + 21. * U + 21. * Turn + 9. * Swell(T, 5.81, 6.41, 6.83, 7.42)), 48., 0., 7.};
        }
        else if (!Short && T < 10.14)
        {
            Out.Cut = 3;
            // Follow the light over the near shoulder. Let the lake
            // enter the picture again as the two roots separate.
            const double U = Ease(T, 7.71, 9.47), Lift = Ease(T, 8.5, 10.64);
            const V Aim = H.Sway + FMath::Lerp(V(4., -19., Eye - 5.), V(-29., -15., Eye - 39.), U);
            Cam = {Aim + Round(-1.79 - 1.27 * U) * (154. + 195. * Lift) + Up * (61. + 350. * Lift),
                   Aim - Up * (55. * Lift), 50., 0., 8.};
        }
        else if (T < (Short ? 14.07 : 14.83) || (Short && !Last() && T < 18.02))
        {
            Out.Cut = 4;
            const double U = Ease(T, 9.4, 14.6);
            const double A = FMath::Lerp(.44, -.1, U) + (Short ? .1 * sin(Level * 4.) : 0.);
            const double Distance = (998. + 382. * U) * (Short ? .87 + .043 * Doublings : 1.);
            const double Follow = FMath::Max(0., H.Airborne - 392.);
            Cam = {Round(A) * Distance + Up * (104. - 78. * U + Follow),
                   H.Feet + Up * (Eye * .64 + 118. * Swell(T, 9.6, 10.6, 11.71, 12.63)
                       - 45. * Swell(T, 11.8, 12.6, 12.85, 13.95) + 67. * Ease(T, 12.95, 14.2)), 57., 0., 8.};
        }
        else if (Last() && T < Fall)
        {
            Out.Cut = 8;
            const double U = Ease(T, 13.71, 16.51);
            Cam = {Mark + Round(.49 - .93 * U) * (2090. - 296. * U) + Up * (301. - 441. * U),
                   H.Feet + Up * (.72 * Eye), 57., 0., 9.};
        }
        else if (T < Fall)
        {
            Out.Cut = 5;
            const double U = Ease(T, 13.7, 16.57);
            Cam = {Mark + V(176. + 71. * U, 158. - 101. * U, -14. + 59. * U), Mark + V(0., 8. - 19. * U, -7.), 49., 0., 3.8};
        }
        else if (T < 18.02)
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
            const double Rise = Ease(T, 18.76, 20.46), Slide = Ease(T, 17.7, 23.45);
            const double Approach = 1. - Ease(T, 18.19, 18.56);
            const double Drift = Short ? 0. : Ease(T, 20.08, 24.24);
            Cam = {V(346. + 54. * Slide, 441. - 353. * Slide + 70. * Approach, 32. + 142. * Rise),
                   H.Feet + V(23. - 35. * Rise, -58. * Slide, Eye * (.47 + .41 * Rise + .13 * Approach) + 12. * Drift),
                   57. - 7. * Slide - 3. * Drift, 0., 6.};
        }
    }

    void AtHead(const FTransform &Headgear, Actor &H) override
    {
        if (Short) return;
        const double T = Picture, Size = Meadow::Build(Worn.Body).Reach;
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
                                    Meadow::Build(Worn.Body).Visor.Z + 117. - Return * 142.);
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

    V Shoulder(const Actor &H) const
    {
        const auto &Body = Meadow::Build(Worn.Body);
        return H.Feet + H.Sway + V(Body.Cape.Y - 42. * Body.Reach + 49. * H.Kneel, 0.,
                                    Body.Cape.Z - 34. * Body.Reach - 70. * H.Kneel);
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
        const double Fan = Swell(D, 11.86, 13.61, 16.07, 17.82);
        double Pitch = 26. * Lift - 42. * Beat + 17. * Brake + 5. * sin(D * 2.3 + S * .36) + Roll;
        double Fold = 68. * (1. - Open) + 9. * Beat + 6. * sin(D * 1.45);
        double Scale = Short ? Open * (.65 + .09 * Doublings) : Ease(D, Unfurl, 10.83);
        V Joint = Back + Across * (S * Body.GuardArm.X * .58);
        if (!Short)
        {
            const double Close = Ease(D, Land, 19.24);
            Fold = FMath::Lerp(Fold, 79., Close);
            Pitch = FMath::Lerp(Pitch, -21., Close);
        }
        if (W.Bank >= 4)
        {
            const bool Upper = W.Bank == 4;
            Pitch = .46 * Pitch + (Upper ? 23. + 19. * Fan : -36. - 28. * Fan);
            Fold += 11. + 6. * sin(3. * T);
            Joint -= East * 39.;
            Scale *= Upper ? .77 + .22 * Fan : .88 * Fan;
        }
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
        for (const auto &W : MakeArrayView(Wings, WingParts()))
            for (const auto &Group : W.Fans)
            {
                Actor H;
                Move(Group.Break, H);
                const FTransform At = SpreadWing(Group.Break, W, Shoulder(H));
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
        Root = Shoulder(H);
        for (auto &W : MakeArrayView(Wings, WingParts()))
        {
            const FTransform Pose = SpreadWing(T, W, Root);
            for (int I = 0; I < W.Fans.Num(); ++I)
            {
                const auto &Group = W.Fans[I];
                FTransform At = Pose;
                if (!Short && !W.Bank && T < 11.2)
                {
                    const double D = T - .183 - W.Side * .054 * Full;
                    At.SetScale3D(V(Ease(D, Unfurl + I * .033, 10.83)));
                }
                const bool Visible = At.GetScale3D().X > .001 && (Short || T < Group.Break);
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
        // A new star joins the arc on each ascent. At ten it closes
        // into the wreath, with the stars embedded in the aurora.
        if (Short && !Last() && T > Leap && T < Land)
        {
            for (int I = 0; I < Level; ++I)
            {
                const double A = (I - .5 * (Level - 1)) * .29;
                const double U = Swell(T, Leap + .26 * FMath::Abs(A), 13.52, 16.09, 17.98);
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
            const double Crown = Swell(T, 12.74, 14.18, 15.78, 17.27);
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
                const double Age = T - 11.07 - (I % 5) * .23 - .16 * sin(I * 4.82);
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
            Actor At;
            Walk(Step, At);
            Ripple(At.Feet + East * 22. + Across * ((int(At.Steps * 2.) % 2 ? 1 : -1) * Body.LeadAnkle.X), T - Step, 124., .76);
        }
        if (!Short)
        {
            Ripple(V(47. * Body.Reach, -Body.LeadAnkle.X, 0.), T - 21.41, 114., .74);
            Ripple(V(-4., -Body.RearAnkle.X, 0.), T - 22.07, 86., .55);
            for (int I = 0; I < 7; ++I)
                Ripple(V(-27. - 6. * I, -Body.RearAnkle.X, 0.), T - 12.18 - .128 * I, 69., .63);
            // Draw in around both soles before pushing a trough out behind the heel.
            for (int S : {-1, 1})
                Ripple(V(26. * S, -S * Body.LeadAnkle.X, 0.), T - 11.27, 102., 1.15);
        }
        Ripple(LakeFeather, T - 2.2, 92., .9);
        Ripple(Handprint(Body) * V(1., 1., 0.), T - 18.51, 121., 1.4);
        for (int I = 0; I < 4; ++I)
        {
            Ripple(V::ZeroVector, T - Heart - I * .25, 400., 1.1 - .18 * I);
            if (!Short) Ripple(V::ZeroVector, T - Leap - I * .12, 273., .91 - .16 * I);
            Ripple(V::ZeroVector, T - (Short ? Leap : 13.04) - I * .15, 724., 1.26 - .22 * I);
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
            const double Down = (T - 17.35 - Age) / 3.5;
            if (Short && Down > 0. && Down < 1.)
            {
                const V Dust = Dir * (72. + Radius * .83 + 98. * Down) + Up * (42. + 565. * Wild - Down * Down * 495.);
                Point(Dust, 1.3 + 1.88 * Wild, I % 3 ? 0xffd88e : 0x89ffff, 1.2 * sin(Pi * Down));
            }
            if (I > 470) continue;
            const bool FirstKick = !Short && T < 13.04;
            const double Hit = T > 15.7 ? Land : (FirstKick || Short) ? Leap : 13.04;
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
        Trails.Apply(Lines, Lines->GetMaterial(0));
        Light->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
    }

    void Play(double Now, Shot &Out) override
    {
        const double T = Story(FMath::Max(0., Now));
        Picture = T;
        Move(T, Out.Hero);
        Camera(T, Now, Out);
        if (Now < 0.) Out.Hero.Feet = V(-9100., 0., -410.);
        auto &L = Out.Light;
        const FRotator Moonlight = (-Moon).Rotation();
        L.SunYaw = Short ? 139. : Moonlight.Yaw;
        L.SunPitch = Short ? -24. : Moonlight.Pitch;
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

#include "AscensionSet.h"
#include "QuestTerrainArt.h"
#include "Scenery.h"

namespace Cinema::Ascent
{
using Meadow::Terra::Blend;
const V Window(577., -3790., 148.);

double Along(double T, std::initializer_list<Mark> Marks)
{
    const Mark *M = Marks.begin();
    const int Last = int(Marks.size()) - 1;
    if (T <= M[0].At)
        return M[0].To;
    if (T >= M[Last].At)
        return M[Last].To;
    int I = 0;
    while (T >= M[I + 1].At)
        ++I;
    const auto Slope = [&](int J) { return (M[J + 1].To - M[J].To) / (M[J + 1].At - M[J].At); };
    const auto Pace = [&](int J) {
        if (J == 0 || J == Last)
            return 0.;
        const double A = Slope(J - 1), B = Slope(J);
        return A * B <= 0. ? 0. : 2. * A * B / (A + B);
    };
    const double Long = M[I + 1].At - M[I].At, U = (T - M[I].At) / Long, W = 1. - U;
    return M[I].To * (1. + 2. * U) * W * W + Pace(I) * Long * U * W * W + M[I + 1].To * U * U * (3. - 2. * U) -
           Pace(I + 1) * Long * U * U * W;
}

constexpr const TCHAR *Roman[] = {TEXT("I"), TEXT("II"), TEXT("III"), TEXT("IV"), TEXT("V"), TEXT("VI"), TEXT("VII"), TEXT("VIII"), TEXT("IX"), TEXT("X")};
const TCHAR *Climb::Sequence() const
{
    static const TArray<FString> All = [] {
        TArray<FString> Out;
        for (const TCHAR *Number : Roman)
            Out.Add(FString::Printf(TEXT("/Game/Scenes/S_Ascension%s.S_Ascension%s"), Number, Number));
        return Out;
    }();
    return *All[Rank - 1];
}
const TCHAR *Climb::Title() const
{
    static const TArray<FString> All = [] {
        TArray<FString> Out;
        for (const TCHAR *Number : Roman)
            Out.Add(FString::Printf(TEXT("ASCENSION %s"), Number));
        return Out;
    }();
    return *All[Rank - 1];
}
bool Climb::Cue(const TMap<FName, double> &Written, const Trek &Walked)
{
    Trail = Walked;
    if (!Lines.Read(Written))
        return false;
    Spoken.Reset();
    for (const Caption &Line : Words)
        Spoken.Add({Lines.Now(Line.From), Lines.Now(Line.To), Line.Text});
    return true;
}
void Climb::Cast(const Role &Who)
{
    Worn = Before = Who.Now;
    Worn.Ascension = Rank;
    Before.Ascension = Rank - 1;
    Build = &Meadow::Build(Worn.Body);
    Fit = Measure(Worn.Body);
}
TArray<double> Climb::Footfalls() const
{
    TArray<double> Out = Trail.Footfalls();
    for (double &At : Out)
        At = Lines.Story(At);
    return Out;
}
V Nape(const Meadow::Physique &Body, const Actor &H)
{
    return H.Feet + H.Sway + V(Body.Cape.Y - 42. * Body.Reach + 49. * H.Kneel, 0., Body.Cape.Z - 34. * Body.Reach - 70. * H.Kneel);
}

// A flight feather. A curved quill, a light vane on the windward side
// and a darker, broader one behind. The barbs separate near the tip.
void Feather(Mesh &M, V Root, V End, V Front, double Half, double Bow, int Seed, double Shine, bool Fine, bool Sunlit)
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
        // The gold streak is a dye on the vane. Only the raised central
        // shaft is metal. Keep the film's original light on the loose prop.
        if (M.FinishCuts)
            Dye = Dye.As(Meadow::Grain::Feather);
        const double Barbs = .06 * sin(3.1 * J + Seed + 1.9 * F);
        return {P, N, Dye.Shade((A < 0. ? .73 : 1.) + Barbs - .18 * F)};
    });
    if (Fine)
        for (int K = 0; K < 10; ++K)
            M.Stem(Spine(.09 * K), Spine(.09 * (K + 1)), Half * (.038 - .003 * K), Half * (.035 - .003 * K),
                   M.FinishCuts ? Gilt.As(Meadow::Grain::Gold) : Gilt, 5);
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

void FirstQuill(Mesh &M, int S, double Scale, V Root, FQuat Angle)
{
    Feather(M, Root, Root + Angle.GetUpVector() * (QuillLength * Scale), Angle.GetForwardVector(),
            QuillWidth * Scale, -S * QuillBow, 4, 1.9, true);
}

void Wing::Quill(int Sign, int Row, int I, V &Start, V &End)
{
    const V Y = Across * Sign;
    const double U = double(I) / (Quills(Row) - 1), Arc = sin(Pi * U), J = sin(I * 7.31 + Row * 4.2);
    const V Root = Y * (8. + U * 169.) + Up * (4. + 125. * U - 21. * Arc) - East * (32. * Arc + 52. * U);
    const V Last = Y * (64. + 416. * U + 29. * sin(U * 3.7)) +
        Up * (-109. + 332. * U * U + 44. * U + 8. * J) - East * (80. + 84. * Arc + 50. * U);
    const double Shorten = Row == 0 ? 1. : Row == 1 ? .7 : Row == 2 ? .47 : .27;
    Start = Root + East * (Row * 13. + U * 6.) + Up * (5. * Row);
    End = Start + (Last - Root) * Shorten + Up * ((Row ? 5. : 0.) * J);
}

// Long fingers at the ends, a shorter fan by the body and three
// overlapping rows of coverts along the leading edge.
void Wing::Make(int Sign, int Row, int Rank, double Landing)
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
    const int Count = Quills(Row);
    Fans.SetNum(Rank == 1 ? (Row ? 5 : Count) : 1);
    for (int I = 0; I < Count; ++I)
    {
        const double U = double(I) / (Count - 1), A = U * 2.14 - .79;
        const double J = sin(I * 7.31 + Row * 4.2);
        V Start, End;
        Quill(Sign, Row, I, Start, End);
        Fan &Group = Fans[I * Fans.Num() / Count];
        if (Rank == 1)
        {
            Group.Break = Landing + .51 + .17 * Row + .51 * (1. - U) + .036 * Sign;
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

void NightLake::Horizon(bool WithMoon, bool Storm)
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
        // The other side, behind whoever lands on the lake. Only the high flights see it.
        if (Short)
            continue;
        Ridge.From = 318.f;
        Ridge.To = 432.f;
        Ridge.Seed += 7;
        Ridge.Columns = 580;
        Mountains(Sky, Ridge, Night, .72);
    }

    if (!Short && WithMoon)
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
    }
    if (!Short) Stars.Glow(Window, East * 112., Up * 109., Finish(0xff9037, 1., 0., .87));
    if (!Short && Storm)
    {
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

void NightLake::Water(bool Tips)
{
    constexpr int Rings = 124, Sides = 320;
    Lake.Patch(Sides + 1, Rings, [](int I, int J) -> Mesh::PatchSample {
        const V Way = Round(-Tau * I / Sides);
        const V P = Way * (4. * J + .0049 * J * J * J);
        const double Wind = Highland::Broken(P.X * .017f, P.Y * .003f, 9, 4);
        const double S = .5 + .5 * sin(.045 * P.X + .059 * P.Y + 8. * Wind);
        const double Rill = Highland::Broken(P.X * .046f, P.Y * .006f, 74, 3);
        const double Far = Ease(J, 60., 120.);
        const V N = V(.028 * (S - .5), .075 * (Wind - .5), 1.).GetSafeNormal();
        const Finish Deep(0x142742, .43, .6, .36), Pale(0x6b8ab1, .47, .5, .58);
        return {P, N, Blend(Deep, Pale, .15 * S + .47 * Wind + .3 * Far + (Rill - .5) * .43)};
    });
    if (!Short && Tips)
    {
        // Five fingertips before the third Ascension.
        for (int I = 0; I < 5; ++I)
        {
            const double Height = 124. + 65. * sin(.8 * I);
            const V Place(-655. + I * 96., -1230. - 80. * sin(I * 1.3), 0.);
            Meadow::Terra::Outcrop(Shore, Place, V(51., 89., Height), Finish(0x31415a, .72, .21, .18), .38);
        }
    }
    if (!Short)
    {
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

void NightLake::PlaceLake(Set &Stage)
{
    using Paint = Set::EPaint;
    const auto Here = FTransform::Identity;
    LakeParts.Add(Stage.Put(Sky, Paint::Solid, false, Here));
    LakeParts.Add(Stage.Put(Stars, Paint::Glow, false, Here));
    LakeParts.Add(Stage.Put(Lake, Paint::Solid, false, Here));
    LakeParts.Add(Stage.Put(Shore, Paint::Living, false, Here));
    LakeParts.Add(Stage.Put(Reeds, Paint::Living, false, Here));
}

void NightLake::ShowLake(bool Visible)
{
    for (auto *Piece : LakeParts) Piece->SetVisibility(Visible);
}

void Flight::Make(int I, int Level)
{
    Rows[I].Make(I % 2 ? 1 : -1, I / 2, Level, 0.);
}

void Flight::Raise(Set &Stage)
{
    for (auto &W : Rows)
        for (auto &Fan : W.Fans)
            Fan.Part = Stage.Put(Fan.Plumes, Set::EPaint::Solid, false, FTransform::Identity);
}

void Flight::Fly(V Root, double Heading, double Fold, double Pitch, double Bank, double Lag) const
{
    const FQuat Yaw(Up, FMath::DegreesToRadians(Heading));
    for (const auto &W : Rows)
    {
        const double Sign = W.Side;
        const V Joint = Root + (Yaw.GetRightVector() * (Sign * 19.));
        const double Sweep = FMath::DegreesToRadians(Sign * (Fold + 2. * W.Bank));
        const double Beat = FMath::DegreesToRadians(Sign * (Pitch + Lag * (W.Bank - 1.5)) + Bank);
        const FQuat Turn = Yaw * FQuat(Up, Sweep) * FQuat(East, Beat);
        for (const auto &Fan : W.Fans)
            Fan.Part->SetWorldLocationAndRotation(District + Joint, Turn);
    }
}

FTransform Flight::Hinge(const Actor &H, const Meadow::Physique &Body, const Wing &W, Stroke How)
{
    const FQuat Whole = H.Facing() * FRotator(0., 90., 0.).Quaternion();
    const FQuat Trunk = Whole * FRotator(-H.Lean, H.Twist, H.Bank).Quaternion();
    const double Hips = Body.LeadKnee.Z * 1.69, Sign = W.Side;
    const V Joint = H.Feet + Whole.RotateVector(H.Sway + Up * (Hips - 50. * H.Kneel)) +
                    Trunk.RotateVector(V(Body.Cape.Y - 42. * Body.Reach, Sign * 19., Body.Cape.Z - 34. * Body.Reach - Hips));
    const FQuat Sweep(Up, FMath::DegreesToRadians(Sign * (How.Fold + 2. * W.Bank)));
    const FQuat Beat(East, FMath::DegreesToRadians(Sign * (How.Pitch + How.Trail * (W.Bank - 1.5))));
    return FTransform(Trunk * Sweep * Beat, Joint);
}
void Flight::Carry(const Actor &H, const Meadow::Physique &Body, Stroke Left, Stroke Right) const
{
    for (const auto &W : Rows)
    {
        FTransform At = Hinge(H, Body, W, W.Side < 0 ? Left : Right);
        At.AddToTranslation(District);
        for (const auto &Fan : W.Fans)
            Fan.Part->SetWorldTransform(At);
    }
}

void Moonlight(Mood &L)
{
    const auto Angle = (-Moon).Rotation();
    L.SunYaw = Angle.Yaw;
    L.SunPitch = Angle.Pitch;
    L.Sun = 6.2;
    L.SunTint = FLinearColor(.55f, .74f, 1.f);
    L.Sky = 1.78;
    L.Fill = L.Bounce = L.Face = L.Rim = 0.;
    L.Air = FLinearColor(.13f, .18f, .34f);
    L.Veil = 1720.;
    L.Density = .048;
    L.Haze = .37;
    L.Bloom = .27;
    L.Shadows = 8900.;
}

void Ripple(Mesh &M, V Center, double Age, double Speed, double Width, double Life, Finish Paint)
{
    if (Age <= 0. || Age >= Life) return;
    const double Radius = Speed * Age * (1. - .24 * Age / Life);
    const double Breadth = Width * Ease(Age, 0., .08) * Ease(Life - Age, 0., Life * .44);
    const int Sides = Radius > 650. ? 144 : 64;
    for (int I = 0; I < Sides; ++I)
    {
        const V U = Round(Tau * I / Sides), W = Round(Tau * (I + 1) / Sides);
        M.Ribbon(Center + Radius * U, Center + Radius * W, Breadth * U, Breadth * W, 0., 0., Paint);
    }
}

// The head is a single carving. In III the water shows it again, turned
// towards the sky, between the points of the crown. The eyes stay shut.
void Visage(Mesh &M, bool Distant)
{
    const Finish Basalt(0x45546c, .86, .1, .17), Brow(0x82919c, .83, .14, .21),
        Shadow(0x202937, .83, .07, .17), Silver(0xa0adb2, .77, .2, .16);
    // A square jaw, an old break across the chin, temples wider than the mouth.
    constexpr double Face[][4] = {
        {4220., 154., 207., 120.}, {4290., 336., 318., 76.}, {4480., 429., 390., 33.},
        {4710., 468., 449., 9.}, {4910., 486., 504., 0.}, {5090., 469., 497., -10.},
        {5240., 494., 515., -9.}, {5410., 505., 539., -36.}, {5570., 467., 488., -32.}
    };
    const int Sides = Distant ? 24 : 64;
    M.Patch(Sides + 1, UE_ARRAY_COUNT(Face), [&](int I, int J) -> Mesh::PatchSample {
        const double A = Tau * I / Sides;
        const auto &F = Face[J];
        const V Unit = Round(A);
        auto Square = [](double U) { return FMath::Sign(U) * pow(FMath::Abs(U), .73); };
        const V P(F[3] + F[1] * Square(Unit.X), F[2] * Square(Unit.Y), F[0]);
        const V N = (Unit * Unit.GetAbs() - Up * (.36 * Ease(4710. - F[0], 0., 420.))).GetSafeNormal();
        return {P, N, Blend(Basalt, Brow, .18 + .37 * Unit.X + .1 * cos(6. * A + J))};
    });
    for (int S : {-1, 1})
    {
        auto P = [S](double X, double Y, double Z) { return V(X, Y * S, Z); };
        // Eyelid and overhanging lintel, cut into the round of the skull.
        M.Stem(P(467., 57., 5059.), P(386., 364., 5112.), 76., 97., Shadow, 7);
        M.Stem(P(484., 89., 5094.), P(410., 331., 5118.), 57., 38., Basalt, 6);
        M.Stem(P(534., 87., 5058.), P(450., 327., 5082.), 10., 6., Shadow, 5);
        M.Stem(P(546., 49., 5190.), P(366., 433., 5300.), 101., 66., Brow, 7);
        M.Stem(P(506., 51., 5176.), P(558., 60., 5330.), 44., 13., Silver, 5);
        M.Stem(P(465., 120., 4912.), P(352., 403., 5011.), 75., 86., Brow, 6);
        M.Stem(P(514., 105., 4805.), P(454., 243., 4564.), 37., 24., Basalt, 6);
        M.Stem(P(512., 0., 4621.), P(466., 201., 4590.), 37., 13., Brow, 6);
        M.Stem(P(518., 0., 4593.), P(460., 181., 4579.), 13., 9., Shadow, 5);
        M.Stem(P(492., 0., 4555.), P(459., 150., 4568.), 34., 17., Silver, 6);
        M.Stem(P(391., 364., 5266.), P(233., 481., 4487.), 87., 73., Basalt, 6);
        M.Oval(P(42., 504., 4889.), V(105., 68., 151.), Basalt, 9);
        M.Stem(P(543., 47., 4791.), P(587., 94., 4802.), 43., 29., Shadow, 7);
    }
    M.Stem(V(492., 0., 5240.), V(606., 0., 4838.), 54., 112., Brow, 5);
    M.Stem(V(557., 0., 5129.), V(689., 0., 4838.), 25., 39., Silver, 5);
    M.Oval(V(428., 0., 4392.), V(81., 178., 105.), Basalt, 9);
}

void Giant(Mesh &Stone, bool Distant)
{
    const int First = Stone.FirstVertex();
    const Finish Cloak(0x334965, .81, .12, .2), Slate(0x536b80, .86, .11, .16),
        Light(0x8f9caa, .8, .14, .21), Band(0x887455, .75, .29, .18),
        Dark(0x233141, .88, .1, .14), Moss(0x284d44, .94, .03, .19);
    // Tapered stone mantle from below the waterline to the neck. Two
    // crossing folds hide the arms. The shoulder shelf is the landing.
    Stone.Loft({{V(-186., 0., -224.), 1040., 1820.}, {V(-118., 0., 1980.), 878., 1620.},
                {V(-118., 0., 3460.), 792., 1470.}, {V(-152., 0., 3830.), 716., 1340.},
                {V(-131., 0., 4050.), 557., 850.}, {V(-191., 0., 4110.), 511., 490.}},
               Cloak, Distant ? 12 : 41, false, .048);
    Stone.Stem(V(-122., 0., 3850.), V(-93., 0., 4650.), 621., 412., Slate, 17);
    for (int Sign : {-1, 1})
    {
        auto P = [Sign](double X, double Y, double Z) { return V(X, Y * Sign, Z); };
        Stone.Oval(P(-56., 808., 3830.), V(564., 607., 304.), Slate, 14);
        Stone.Block(P(178., 662., 4099.), V(278., 293., 51.), Slate);
        Stone.Stem(P(109., 1290., 3760.), P(731., 12., 3220.), 184., 192., Light, 7);
        Stone.Stem(P(79., 1320., 3640.), P(724., 18., 3100.), 188., 207., Slate, 7);
        Stone.Stem(P(112., 1307., 3530.), P(772., 0., 2950.), 87., 106., Band, 8);
        for (int I = 0; I < 7; ++I)
        {
            const double U = I / 6., A = U * 1.66;
            const V Top = P(622. * cos(A) - 54., 1461. * sin(A), 3190. + 410. * U);
            const V Base = P(918. * cos(A) - 108., 1810. * sin(A), -62.);
            Stone.Stem(Top, Base, 84. + 51. * U, 121. + 103. * U, Slate.Shade(.71 + .13 * cos(3.1 * I)), 8);
        }
        for (int I = 0; I < 4; ++I)
            Stone.Stem(P(-91. + 96. * I, 501., 5240.), P(-371. + I * 115., 693., 4140.),
                       96., 114., I % 2 ? Slate : Dark, 8);
    }
    Stone.Stem(V(761., 0., 3120.), V(899., 0., 3120.), 263., 254., Band, 10);
    Stone.Stem(V(896., 0., 3120.), V(931., 0., 3120.), 211., 194., Dark, 10);
    for (int I = 0; I < 5; ++I)
    {
        const double A = Tau * I / 5.;
        Stone.Stem(V(934., 0., 3120.), V(942., 165. * sin(A), 3120. + 165. * cos(A)), 49., 5., Light, 6);
    }
    Visage(Stone, Distant);
    // Five points on a flanged rim. The bottom face at z=5520 is the
    // surface that transmits the hero's effort to the whole statue.
    Stone.Stem(Up * 5414., Up * 5536., 557., 571., Dark, 37);
    Stone.Stem(Up * 5520., Up * 5542., 678., 684., Light, 60);
    Stone.Stem(Up * 5542., Up * 5631., 679., 671., Slate, 60);
    Stone.Stem(Up * 5628., Up * 5654., 674., 683., Band, 60);
    for (int I = 0; I < 5; ++I)
    {
        const V Ray = Round(I * Tau / 5. + Pi);
        const double Height = 346. - 54. * (I % 3);
        const V Foot = Ray * 571. + Up * 5640., Tip = Foot + Ray * 63. + Up * Height;
        Stone.Stem(Foot, Tip, 131., 34., Slate, 7);
        Stone.Stem(Foot + Ray * 95., Tip + Ray * 24., 45., 7., Light, 5);
        Stone.Stem(Foot - Ray * 101., Tip - Ray * 29., 31., 9., Band, 6);
        Stone.Stem(Foot + Ray * 109. - Up * 58., Foot + Ray * 142. - Up * 58., 58., 51., Dark, 5);
    }
    if (!Distant)
    {
        FRandomStream R(474);
        for (int I = 0; I < 173; ++I)
        {
            const double A = R.FRandRange(.84, 5.72);
            const V Ray = Round(A);
            const V Root = Ray * 677. + Up * 5641.;
            const double Drop = R.FRandRange(43., 335.) * (.6 + .38 * cos(13. * A));
            Stone.Stem(Root, Root + Ray * 8. - Up * Drop, R.FRandRange(5., 18.), 2., Moss.Shade(.78 + .4 * R.FRand()), 5);
        }
        // Pale mineral veins left by centuries of water.
        Stone.Retouch(First, [](V P, FLinearColor &Dye, float &Shine) {
            const float Grain = Highland::Broken(P.Y * .011 + P.X * .006, P.Z * .008, 625, 4);
            const float Salt = Highland::Broken(P.Y * .0017, P.Z * .009 + P.X * .0007, 239, 4);
            const float Mottle = .68f + Grain * .62f + (Salt > .72f ? .31f : 0.f);
            Dye.R *= Mottle;
            Dye.G *= Mottle;
            Dye.B *= Mottle;
            Shine *= Mottle;
        });
    }
}

void Braid(Mesh &M, TConstArrayView<V> Line, int Strands, double Travel)
{
    if (Line.Num() < 2) return;
    const double Radius = 2.38 + .074 * Strands;
    const Finish Blue(0x137490, .52, .17, .68), Mint(0x41e1b3, .36, .17, 1.61), Light(0xffdc80, .43, .21, 1.65);
    V Tangent = (Line[1] - Line[0]).GetSafeNormal();
    if (Tangent.IsNearlyZero()) Tangent = Up;
    V A, B;
    Tangent.FindBestAxisVectors(A, B);
    // Parallel transport avoids a flip when a loop passes vertical.
    // Phase advances by arc length, independent of the sampling density.
    M.Patch(2 * Strands + 1, Line.Num(), [&](int I, int J) -> Mesh::PatchSample {
        if (I == 0)
        {
            const V Next = Line[FMath::Min(J + 1, Line.Num() - 1)] - Line[FMath::Max(J - 1, 0)];
            if (!Next.IsNearlyZero())
            {
                const V Axis = Next.GetSafeNormal();
                A = FQuat::FindBetweenNormals(Tangent, Axis).RotateVector(A);
                Tangent = Axis;
                B = Tangent ^ A;
            }
            if (J) Travel += (Line[J] - Line[J - 1]).Size();
        }
        const double Angle = Pi * I / Strands + Travel * .048;
        const V N = A * cos(Angle) + B * sin(Angle);
        const Finish Strand = I % 2 == 0 ? Blue : I % 8 == 3 ? Light : Mint;
        return {Line[J] + N * Radius * (I % 2 ? 1. : .91), N, Strand};
    });
}

void Seam(Mesh &M, Mesh &Glow, bool Reflection)
{
    auto Position = [](double A) {
        return Round(A) * 27600. + Up * (4980. + 347. * sin(3. * A) + 126. * cos(7. * A));
    };
    const Finish Gold(0xffbd5a, .67, .08, 2.05);
    for (int I = 0; I < 160; ++I)
    {
        const double A = Tau * I / 160.;
        const V P = Position(A), Q = Position(A + Tau / 160.);
        M.Stem(P, Q, 17., 17., Gold, 4);
        Glow.Glow(P, (Up ^ Round(A)) * 1422., Up * 144., Finish(0xffaa4e, 1., 0., .26));
        if (Reflection)
        {
            const double Z = 1.42 + .6 * sin(I * .71);
            M.Stem(P * V(.118, .118, 0.) + Up * Z, Q * V(.118, .118, 0.) + Up * Z,
                   2.1, 1.3, Finish(0xfaaf4c, .41, .43, .81), 4);
        }
    }
}

void Boats(Mesh &M, double T, TFunctionRef<double(V)> Surface)
{
    const Finish Oak(0x402c36, .72, .05, .24), Sail(0xe1c589, .85, .07, .46);
    for (int I = 0; I < 5; ++I)
    {
        const V Place = V(-1394. + I * 526. + 61. * T, -3220. - 249. * sin(I * 5.9), 0.);
        const V P = Place + Up * (Surface(Place) + 7. + 1.9 * sin(3.4 * T + I));
        M.Oval(P, V(166., 47., 28.), Oak, 10);
        M.Stem(P, P + Up * 207., 6., 3., Oak, 6);
        M.Tri(P + Up * 191., P + V(-114., 0., 32.), P + V(0., 13., 44.), Sail, Across);
        M.Tri(P + V(9., 0., 151.), P + V(9., 4., 41.), P + V(94., 0., 35.), Sail, Across);
        M.Oval(P + V(97., 4., 33.), V(8., 8., 14.), Finish(0xff9437, 1., 0., 3.62), 6);
    }
}
} // namespace Cinema::Ascent

void Cinema::AscensionCrest(Mesh &Headgear, const Meadow::Outfit &Gear)
{
    using namespace Ascent;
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

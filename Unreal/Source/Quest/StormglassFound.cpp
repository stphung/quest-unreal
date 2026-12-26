#include "Async/ParallelFor.h"
#include "Cinema.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "QuestTerrainArt.h"
#include "Scenery.h"
#include "Score.h"

// Stormglass is found. The hero has put down gear that nobody wants, on a stone
// beside the road, with a storm on the way. Something in the air finds the
// metal. Glass grows through it until there is only glass, and the hero takes
// the first piece in hand and holds it to the light.
// The hero faces +X, with the stone before them. The last light is at yaw 140.
namespace Cinema
{
namespace
{
namespace Terra = Meadow::Terra;
using Meadow::Outfit;
using Terra::Blend;
constexpr double Tau = UE_DOUBLE_PI * 2.;
const V Up(0., 0., 1.);
constexpr double Top = 34.; // The height of the flat stone.
const V Slab(82., 0., Top);

// The story, in seconds.
constexpr double Down = 1.25, Spark = 3., Grow = 3.55, Take = 6.35, Hold = 7.25, End = 10.2;

double Height(double X, double Y)
{
    const double Far = FMath::Sqrt(X * X + Y * Y), Fall = -.62 * X + .78 * Y;
    const double Rough = 11. * sin(.0058 * X + 2.1) * cos(.0066 * Y) + 6. * sin(.014 * X - .011 * Y) + 2. * cos(.029 * Y + .021 * X);
    return Rough * FMath::SmoothStep(120., 480., Far) - 700. * FMath::SmoothStep(620., 5600., Fall) + 330. * FMath::SmoothStep(380., 2400., -Fall);
}
V Floor(double X, double Y, double Lift = 0.)
{
    return V(X, Y, Height(X, Y) + Lift);
}
FBox Bounds(const Mesh &M)
{
    const auto Points = M.VerticesSince(0);
    return FBox(Points.GetData(), Points.Num());
}

// One piece of the glass: a prism with six sides and a slanted point.
struct Shard
{
    V Foot, Way;
    double Long, Thick, Turn, Born;
    int Seed;
};
void Grown(Mesh &M, const Shard &S, double Much, double Lit)
{
    if (Much < .01)
        return;
    const V Way = S.Way.GetSafeNormal();
    V Side, Over;
    Way.FindBestAxisVectors(Side, Over);
    const double Long = S.Long * Much, Thick = S.Thick * FMath::Pow(Much, .6);
    const V Tip = S.Foot + Way * Long + (Side * cos(S.Seed * 1.7) + Over * sin(S.Seed * 1.7)) * Thick * .35;
    const auto Edge = [&](int I) {
        const double A = S.Turn + Tau * I / 6., R = Thick * (1. + .22 * sin(I * 2.3 + S.Seed));
        return (Side * cos(A) + Over * sin(A)) * R;
    };
    for (int I = 0; I < 6; ++I)
    {
        const V A = Edge(I), B = Edge(I + 1);
        const double High = .66 + .13 * sin(I * 1.9 + S.Seed), Next = .66 + .13 * sin((I + 1) % 6 * 1.9 + S.Seed);
        // Each face catches the light of another part of the sky.
        const double Tone = .5 + .5 * sin(I * 2.6 + S.Seed * 1.3);
        const Finish Face(Tone > .62 ? 0x86cfe0 : Tone > .3 ? 0x2f7fa6 : 0x1d4274, .06, .1, .02 + (.05 + .13 * Tone) * Lit);
        const V Low1 = S.Foot + A * .82, Low2 = S.Foot + B * .82, Mid1 = S.Foot + Way * Long * High + A, Mid2 = S.Foot + Way * Long * Next + B;
        // Dark and deep at the root, and clear toward the point.
        const V Half1 = FMath::Lerp(Low1, Mid1, .52), Half2 = FMath::Lerp(Low2, Mid2, .52);
        Finish Root = Face.Shade(.5), Point = Face.Shade(1.25);
        Root.Glow *= .45f;
        Point.Glow *= 1.7f;
        M.Quad(Low1, Low2, Half2, Half1, Root, A + B);
        M.Quad(Half1, Half2, Mid2, Mid1, Face, A + B);
        M.Tri(Mid1, Mid2, Tip, Point, A + B + Way * Thick);
        // An edge of glass always holds a line of light. On a small piece nobody sees it.
        if (S.Long < 14.)
            continue;
        const Finish Line(0xd6f7ff, .1, .1, .1 + .32 * Lit);
        M.Stem(Half1, Mid1, Thick * .02, Thick * .045, Line, 4);
        M.Stem(Mid1, Tip, Thick * .045, Thick * .02, Line, 4);
    }
}

struct Stormglass final : Film
{
    enum { Pieces = 5, Banks = 8 };
    static constexpr double Settle = 1.3;
    Meadow::Figure Body{};
    Mesh Earth{false}, Grass{false}, Rock{false}, Trees{false}, Dome{false}, Country{false}, Glow{false}, Gear[Pieces] = {Mesh(true), Mesh(true), Mesh(true), Mesh(true), Mesh(true)};
    TArray<Shard> Glass;
    UProceduralMeshComponent *Old[Pieces] = {}, *Crystal[Banks] = {}, *Mine = nullptr, *Motes = nullptr, *Sparks = nullptr, *Mist = nullptr;
    UMaterialInstanceDynamic *OldSkin[Pieces] = {}, *SparkLight = nullptr;
    int Rest[Banks] = {};
    UPointLightComponent *Heart = nullptr, *Hand = nullptr;

    double Length() const override { return End; }
    bool Brisk() const override { return true; }
    const TCHAR *Title() const override { return TEXT("STORMGLASS"); }
    double TitleAt() const override { return Hold + .7; }
    TConstArrayView<Caption> Captions() const override
    {
        static constexpr Caption All[] = {{.6, 3., TEXT("Too much to carry, and nobody to give it to.")}};
        return All;
    }
    void Cast(const Role &Part) override { Body = Part.Now.Body; }

    void Ground(FRandomStream Pick)
    {
        constexpr int Side = 210;
        const auto At = [](int I) {
            const double U = (I - Side / 2) / (Side * .5);
            return FMath::Sign(U) * (560. * FMath::Abs(U) + 7600. * FMath::Pow(FMath::Abs(U), 4.));
        };
        const Finish Dirt(0x5f5144, .95, 0., .04), Deep(0x33503f, .94, 0., .05), Heath(0x6d5c6c, .94, 0., .06), Straw(0x8d8a5a, .94, 0., .06);
        Earth.Patch(Side, Side, [&](int I, int J) -> Mesh::PatchSample {
            const double X = At(I), Y = At(J), D = FMath::Clamp(FMath::Sqrt(X * X + Y * Y) * .012, 5., 90.);
            const V N(Height(X - D, Y) - Height(X + D, Y), Height(X, Y - D) - Height(X, Y + D), 2. * D);
            const double A = .5 + .22 * sin(.012 * X + .007 * Y) + .16 * cos(.025 * X - .021 * Y) + .12 * sin(.069 * X + .057 * Y), Fine = Highland::Broken(X * .06f, Y * .06f, 21, 4);
            Finish Dye = Blend(Blend(Deep, Straw, A), Heath, FMath::SmoothStep(.5, .8, double(Highland::Broken(X * .004f, Y * .004f, 5, 3))));
            Dye = Blend(Dye, Dirt, .9 * (1. - FMath::SmoothStep(110., 220., FMath::Sqrt(FMath::Square(X - 40.) + Y * Y) + 60. * (Fine - .5))));
            return {Floor(X, Y), N.GetSafeNormal(), Dye.Shade(.72 + .52 * Fine)};
        });
        for (int I = 0; I < 7600; ++I)
        {
            const bool Near = I % 3 != 0;
            const double X = Pick.FRandRange(Near ? -480. : -1500., Near ? 380. : 700.), Y = Pick.FRandRange(Near ? -340. : -500., Near ? 520. : 1700.);
            if (FMath::Sqrt(FMath::Square(X - 40.) + Y * Y) < Pick.FRandRange(118., 215.) || Pick.FRand() < .25 + .3 * sin(.012 * X) * sin(.015 * Y))
                continue;
            const Finish Dye = Blend(Finish(0x3d5b41, .93, 0., .05), Finish(0xa29a62, .93, 0., .07), .4 + .35 * sin(.012 * X + .007 * Y) + Pick.FRandRange(-.2, .2));
            Tuft(Grass, Floor(X, Y, -2.), Pick.FRandRange(15., 40.), Dye, I);
            if (I % 23 == 0)
                Grass.Oval(Floor(X, Y, Pick.FRandRange(16., 30.)), V(2.4, 2.4, 3.), Finish(0x9a7fc0, .9, 0., .12), 6, true);
        }
    }

    void Stones(FRandomStream Pick)
    {
        const Finish Stone(0x747078, .9, 0., .04), Dark(0x44444c, .92, 0., .04), Moss(0x56704a, .95, 0., .05);
        // A low flat stone, broad enough for a heap of old iron.
        constexpr int Sides = 120, Rows = 26;
        const double Z[] = {-4., 6., 16., 25., 31., 33.4, Top}, R[] = {1.05, 1.08, 1.04, 1., .97, .94, .9};
        Rock.Patch(Sides + 1, Rows, [&](int I, int J) -> Mesh::PatchSample {
            const auto Shape = [&](double A, int K) {
                const double Chip = 1. + .05 * sin(3. * A + 1.) + .03 * sin(7. * A + .5 * K) + .02 * sin(13. * A - K);
                const double Far = K < 7 ? R[K] : R[6] * (1. - (K - 6.) / (Rows - 7.));
                const V P(46. * cos(A) * Far * Chip, 66. * sin(A) * Far * Chip, 0.);
                return Slab + P + Up * ((K < 7 ? Z[K] : Top) - Top + (K < 7 ? 0. : 1.5 * (Highland::Broken(P.X * .06f + 3.f, P.Y * .06f, 17, 4) - .5)));
            };
            const double A = (I % Sides) * Tau / Sides;
            const V P = Shape(A, J), Along = Shape(A + .03, J) - Shape(A - .03, J), Rise = Shape(A, FMath::Min(J + 1, Rows - 1)) - Shape(A, FMath::Max(J - 1, 0));
            const V N = J == Rows - 1 ? Up : (Along ^ Rise).GetSafeNormal(1.e-9, Up);
            const double Grain = Highland::Broken(P.X * .12f, P.Y * .12f + P.Z * .1f, 41, 5, .62f);
            Finish Dye = Blend(Blend(Stone, Dark, FMath::SmoothStep(.4, .75, Grain)), Moss, (J < 4 ? .7 : .35) * FMath::SmoothStep(.5, .66, double(Highland::Broken(P.X * .04f, P.Y * .04f + P.Z * .03f, 47, 3))));
            return {P, N, Dye.Shade(.72 + .55 * Grain)};
        });
        for (int I = 0; I < 40; ++I)
        {
            const double A = Pick.FRandRange(0., Tau), D = Pick.FRandRange(190., 1300.), S = Pick.FRandRange(8., 40.) * (.7 + D / 900.);
            if (cos(A) * D > 120. && sin(A) * D < 40.)
                continue;
            Terra::Outcrop(Rock, Floor(cos(A) * D, sin(A) * D, -S * .12), V(S, S * Pick.FRandRange(.8, 1.4), S * Pick.FRandRange(.6, 1.2)), Blend(Stone, Dark, Pick.FRand()), .6);
        }
        for (const V &P : {V(-330., 330., 610.), V(-470., 190., 700.), V(-520., 470., 660.), V(210., 640., 560.)})
            Pine(Trees, Floor(P.X, P.Y, -10.), P.Z, int(P.X), .02, 24);
        for (int I = 0; I < 240; ++I)
        {
            const double A = FMath::DegreesToRadians(Pick.FRandRange(80., 215.)), D = 1100. + 6000. * FMath::Square(Pick.FRand());
            if (FMath::Abs(FMath::RadiansToDegrees(A) - 140.) < 13. && D < 4600.)
                continue;
            Pine(Trees, Floor(cos(A) * D, sin(A) * D, -10.), Pick.FRandRange(360., 640.), I, .05 + .4 * FMath::SmoothStep(900., 6000., D), D < 2200. ? 13 : 7);
        }
    }

    // Plain old things, made as they are when somebody wears them.
    void Heap(FRandomStream Pick)
    {
        Outfit Plain;
        Plain.Body = Body;
        Plain.Weapon = {TEXT("Sword"), TEXT("Common")};
        Plain.Armor = {TEXT("Leather Armor"), TEXT("Common")};
        Plain.Helmet = {TEXT("Cap"), TEXT("Common")};
        Outfit Spare = Plain, Third = Plain;
        Spare.Weapon = {TEXT("Axe"), TEXT("Common")};
        Spare.Helmet = {TEXT("Coif"), TEXT("Common")};
        Third.Weapon = {TEXT("Mace"), TEXT("Common")};
        Meadow::Traveler Kit(Plain), Other(Spare), More(Third);
        const auto Lay = [&](int I, Mesh &&From, FRotator Turn, V Where) {
            Gear[I] = MoveTemp(From);
            const FQuat Q = Turn.Quaternion();
            Gear[I].Reshape([&](V P) { return Q.RotateVector(P); });
            const FBox Box = Bounds(Gear[I]);
            const V Shift(Where.X - Box.GetCenter().X, Where.Y - Box.GetCenter().Y, Where.Z - Box.Min.Z);
            Gear[I].Reshape([&](V P) { return P + Shift; });
        };
        // A weapon lies on its flat side, whatever its shape.
        const auto Drop = [&](int I, Mesh &&From, double Yaw, double Rise, V Where) {
            const auto Points = From.VerticesSince(0);
            V Mean = V::ZeroVector;
            for (const V &P : Points)
                Mean += P / FMath::Max(1, Points.Num());
            const auto Longest = [&](V Start, V Without) {
                for (int K = 0; K < 24; ++K)
                {
                    V Next = V::ZeroVector;
                    for (const V &P : Points)
                        Next += (P - Mean) * ((P - Mean) | Start);
                    Start = (Next - Without * (Next | Without)).GetSafeNormal(1.e-9, Start);
                }
                return Start;
            };
            const V Long = Longest(V(.5, .6, .62), V::ZeroVector), Broad = Longest((Long ^ V(.31, .8, .5)).GetSafeNormal(), Long);
            const FQuat Lying = FRotator(Rise, Yaw, 0.).Quaternion() * FRotationMatrix::MakeFromXY(Long, Broad).ToQuat().Inverse();
            Lay(I, MoveTemp(From), Lying.Rotator(), Where);
        };
        Drop(0, MoveTemp(Kit.Weapon), 118., 9., Slab + V(14., -2., 5.));
        Drop(3, MoveTemp(Other.Weapon), 34., -7., Slab + V(-4., 6., 1.));
        Drop(4, MoveTemp(More.Weapon), 78., 4., Slab + V(24., -10., 0.));
        Lay(1, MoveTemp(Kit.Headgear), FRotator(0., -118., -16.), Slab + V(16., -20., 3.));
        Lay(2, MoveTemp(Other.Headgear), FRotator(-20., -150., 24.), Slab + V(-8., 24., 0.));
        for (int I = 0; I < 96; ++I)
        {
            const double A = Pick.FRandRange(0., Tau), D = 31. * FMath::Sqrt(Pick.FRand()), Out = D / 31.;
            Shard S;
            S.Foot = Slab + V(cos(A) * D * .8, sin(A) * D * 1.15, -2. + 7. * (1. - Out));
            S.Way = V(cos(A) * (.25 + 1. * Out) + Pick.FRandRange(-.25, .25), sin(A) * (.25 + 1. * Out) + Pick.FRandRange(-.25, .25), 1.15);
            S.Long = (I % 2 ? Pick.FRandRange(5., 13.) : Pick.FRandRange(14., 27.)) * (1.45 - .75 * Out);
            S.Thick = S.Long * Pick.FRandRange(.09, .17);
            S.Turn = Pick.FRandRange(0., Tau);
            S.Born = Grow + 1.5 * Out + Pick.FRandRange(0., .45);
            S.Seed = I;
            Glass.Add(S);
        }
        Glass.Sort([](const Shard &A, const Shard &B) { return A.Born < B.Born; });
    }

    void Overhead()
    {
        Highland::Hour Air;
        const double Sun = FMath::DegreesToRadians(140.);
        Air.Sun = {float(38000. * cos(Sun)), float(38000. * sin(Sun)), 3800.f};
        Air.Glare = {1.f, .74f, .5f};
        Air.Shade = {.14f, .2f, .3f};
        Air.High = Daylight(0x24324c, .42f);
        Air.Middle = Daylight(0x43587a, .46f);
        Air.Low = Daylight(0x8f9a9c, .5f);
        Air.Near = Daylight(0xe0b27a, .7f);
        Air.Core = Daylight(0xffd292, .95f);
        Air.CloudLit = Daylight(0xa58f92, .62f);
        Air.CloudDark = Daylight(0x232b42, .34f);
        Air.Veil = Daylight(0x55657e, .36f);
        Air.Clouds = 1.f;
        Air.Haze = .75f;
        Firmament(Dome, Air, 140., 1., .25f, 620, 140);
        Highland::Range Far;
        Far.Seed = 33;
        Far.From = 76.f;
        Far.To = 216.f;
        Far.Ground = -1300.f;
        Far.Columns = 700;
        Far.Rows = 56;
        Far.Foot = 9000.f;
        Far.Crest = 21000.f;
        Far.Rise = 700.f;
        Far.Jag = 3300.f;
        Far.Peak = 4300.f;
        Far.Pass = 140.f;
        Far.Open = 17.f;
        Far.Deep = .85f;
        Far.Snow = .5f;
        Far.Wood = .35f;
        Mountains(Country, Far, Air);
        const V Toward(cos(Sun), sin(Sun), 0.), Across(-sin(Sun), cos(Sun), 0.), Eye = Toward * 38000. + Up * 1500.;
        Glow.Glow(Eye, Across * 15000., Up * 3600., Finish(0xffb26a, 1., 0., .2));
        Glow.Glow(Eye, Across * 6000., Up * 1900., Finish(0xffd49a, 1., 0., .3));
    }

    void Music()
    {
        Score S(End + 3.4);
        S.Wind(0., End + 3., 170., 1000., [](double T) { return .085 * (.6 + .28 * sin(T * .9) + .12 * sin(T * 2.7)) * Ease(T, 0., .7) * (1. - .55 * Ease(T, Take, Hold)) * (1. - Ease(T, End, End + 3.)); }, 0., .3, 4);
        // Thunder, a long way off.
        for (const auto &[At, Level] : {TTuple<double, double>{.75, .16}, {2.75, .3}})
            S.Wind(At, At + 2.6, 30., 170., [&](double T) { return Level * Swell(T, At, At + .2, At + .5, At + 2.6) * (.6 + .4 * sin(T * 13. + 2. * sin(T * 5.))); }, .4, .5, int(At * 100.));
        for (const auto &[Note, Level] : {TTuple<double, double>{40, .1}, {47, .07}, {52, .05}, {55, .045}})
            S.Strings(Note, {.2, Grow + .6, Level, .4 * sin(Note), 1.5, 1.4, .7}, .25);
        S.Drum(Down + .95, .14, 72.);
        // It finds the metal, and then every new point of glass has a note of its own.
        S.Crackle(Spark, Grow + 1.2, .34, 31);
        const double Scale[] = {76., 79., 83., 86., 88., 91., 95., 98.};
        for (const Shard &P : Glass)
            S.Bell(Scale[(P.Seed * 5) % 8] - 12. * (P.Long > 24.), P.Born + .1, .008 + .0008 * P.Long, .7 * sin(P.Seed * 2.1), 2.2);
        S.Choir(64, {Grow, Take + .4, .06, -.3, 1.6, 1.3, 1.});
        S.Choir(71, {Grow + .7, Take + .4, .05, .3, 1.4, 1.3, 1.});
        for (const auto &[Note, Level] : {TTuple<double, double>{40, .1}, {52, .08}, {59, .07}, {64, .06}, {68, .055}, {71, .045}, {76, .035}})
            S.Strings(Note, {Take + .2, End + 2.4, Level, .5 * sin(Note * 1.7), 1., 2.2, .8}, .5);
        // It lets go of the heap with a clean crack, and rings in the hand.
        S.Bell(100, Take + .22, .06, .1, .5);
        S.Bell(88, Hold, .1, 0., 4.6);
        S.Bell(95, Hold + .03, .05, .2, 4.);
        for (const auto &[Note, At, Until] : {TTuple<double, double, double>{76, .1, .62}, {80, .65, 1.15}, {83, 1.18, 3.2}})
            S.Flute(Note, {Hold + At, Hold + Until, .075, .1, .1, .5, .9});
        S.Finish(Sound);
    }

    void Draft() override
    {
        // The glass is laid out first, because each piece of it is also heard.
        Heap(FRandomStream(613));
        const TFunction<void()> Work[] = {[this] { Music(); }, [this] { Ground(FRandomStream(611)); }, [this] { Stones(FRandomStream(612)); }, [this] { Overhead(); }};
        ParallelFor(UE_ARRAY_COUNT(Work), [&](int I) { Work[I](); }, EParallelForFlags::Unbalanced);
    }

    void Raise(Set &Stage) override
    {
        using EPaint = Set::EPaint;
        const auto Here = FTransform::Identity;
        Stage.Put(Earth, EPaint::Living, true, Here);
        Stage.Put(Grass, EPaint::Living, false, Here);
        Stage.Put(Rock, EPaint::Solid, true, Here);
        Stage.Put(Trees, EPaint::Living, false, Here);
        Stage.Put(Dome, EPaint::Solid, false, Here);
        Stage.Put(Country, EPaint::Solid, false, Here);
        Stage.Put(Glow, EPaint::Glow, false, Here);
        for (int I = 0; I < Pieces; ++I)
        {
            Old[I] = Stage.Put(Gear[I], EPaint::Vision, true, Here);
            OldSkin[I] = Stage.Skin(Old[I]);
            OldSkin[I]->SetScalarParameterValue(TEXT("Detail"), 10.f);
            OldSkin[I]->SetVectorParameterValue(TEXT("Tint"), FLinearColor(.045f, .24f, .42f));
        }
        Mesh Blank(false);
        for (int I = 0; I < Banks; ++I)
        {
            Crystal[I] = Stage.Put(Blank, EPaint::Solid, true, Here);
            Rest[I] = 0;
        }
        Mine = Stage.Put(Blank, EPaint::Solid, true, Here);
        Motes = Stage.Put(Blank, EPaint::Glow, false, Here);
        Mist = Stage.Put(Blank, EPaint::Smoke, false, Here);
        Sparks = Stage.Put(Blank, EPaint::Trail, false, Here);
        SparkLight = Stage.Skin(Sparks);
        SparkLight->SetScalarParameterValue(TEXT("Reach"), 1000.f);
        Heart = Stage.Lamp(Slab + V(-4., 0., 44.), 520., FLinearColor(.32f, .8f, 1.f), true);
        Hand = Stage.Lamp(Slab, 300., FLinearColor(.5f, .9f, 1.f), false);
    }

    // Where the first piece goes: from the heap up before the eyes.
    V Held(double T) const
    {
        const Measure Size(Body);
        const double U = Ease(T, Take + .2, Hold + .1);
        const V From = Slab + V(-14., -10., 18.), To(47., -19., 120. + .55 * Size.Taller);
        return FMath::Lerp(From, To, U) + V(-9. - 90. * (1. - Size.Reach), -5., 0.) * sin(UE_DOUBLE_PI * U) + Up * (1.1 * sin(T * 1.8) * U);
    }
    static double Ring(double T, double At, double Beat, double Calm)
    {
        return T < At ? 0. : exp(-(T - At) * Calm) * sin((T - At) * Beat);
    }
    void Move(double T, Actor &Hero) const
    {
        const Measure Size(Body);
        const double Knee = FMath::Square(Ease(T, Down, Down + 1.15)), Land = Ring(T, Down + 1.02, 9., 4.), Start = Ring(T, Spark + .05, 9., 3.);
        const double Lean = Ease(T, Grow + .7, Grow + 1.9) * (1. - Ease(T, Take + .3, Hold)), Pick = Swell(T, Take - .5, Take + .1, Take + .25, Take + .8), Seen = Ease(T, Take + .4, Hold + .3);
        Hero.Feet = V::ZeroVector;
        Hero.Stow = 1.;
        Hero.Kneel = Knee;
        Hero.Gather = .4;
        Hero.Open = .45;
        Hero.Lean = 6. + 4. * Knee + 3. * Land - 9. * FMath::Max(0., Start) + 6. * Lean + 9. * Pick - 5. * Seen;
        Hero.Nod = 15. + 6. * Knee + 5. * Pick - 6. * Seen + 1.5 * sin(T * .8) * Seen - 5. * FMath::Max(0., Start);
        Hero.Look = -7. * Swell(T, .1, .7, 1., 1.7) - 4. * Seen;
        Hero.Tip = 5. * Lean - 7. * Ease(T, Hold, Hold + .9) + 6. * Swell(T, Hold + 1.2, Hold + 2., Hold + 2.6, Hold + 3.4);
        Hero.Twist = -5. * Pick - 6. * Seen;
        Hero.Bank = 2.5 * Lean + 1.3 * sin(T * .85);
        Hero.Sway = V(-7. * FMath::Max(0., Start) + 4. * Lean + 5. * Pick - 2. * Seen, 1.6 * sin(T * .85), 1.5 * Land - 2. * Pick);
        Hero.Breath = .45 * sin(T * 1.8) - .5 * Swell(T, Down, Down + .8, Down + 1.1, Down + 1.8) + .9 * FMath::Max(0., Start) + 1.2 * Swell(T, Hold - .3, Hold + .6, Hold + .8, Hold + 1.8);
        Hero.Shrug = -1.5 * Ease(T, .2, 1.) + 3.2 * FMath::Max(0., Start) + 1.5 * Seen;
        Hero.Lids = FMath::Max(.9 * Swell(T, Spark, Spark + .06, Spark + .12, Spark + .3), .9 * Swell(T, Hold + .72, Hold + .78, Hold + .82, Hold + .93));
        Hero.Eyes = FVector2D(-.2 * Seen, -.5 + .1 * Seen);
        // The hand rests on the knee, goes out over the glass, and brings a piece of it back.
        const double Slim = 1. - Size.Broad, Out = Ease(T, Grow + 1.1, Take + .1), Rest = Ease(T, Down + .4, Down + 1.1);
        const V Leg(33., -20. + 3. * Slim, 74. - 8. * Slim), Over = Slab + V(-20., -10., 30. + 4. * sin(T * 1.7));
        const V Free = FMath::Lerp(Leg, Over, Out * (1. - Ease(T, Take - .1, Take + .2)));
        Hero.Reach = Rest;
        Hero.Palm = T < Take ? FMath::Lerp(Free, Held(T) - V(6., 0., 5.), Ease(T, Take - .25, Take)) : Held(T) - V(6., 0., 5.);
        Hero.Palm += V(-9., -2., 8.) * FMath::Max(0., Start);
        Hero.Wrist = FRotator(FMath::Lerp(55., 25., Out) - 65. * Seen, 0., -20. * Seen);
    }

    void Glint(double T, const Shot &Out)
    {
        const V Sight = (Out.Camera.Target - Out.Camera.Eye).GetSafeNormal(), Side = (Up ^ Sight).GetSafeNormal(), High = (Sight ^ Side).GetSafeNormal();
        Mesh Solid(false), Light(false), Lines(false), Fog(false);
        auto Mote = [&](V P, double Size, uint32 Dye, double Power) {
            if (Power > .01 && ((P - Out.Camera.Eye) | Sight) > 15.)
                Light.Glow(P, Side * Size, High * Size, Finish(Dye, 1., 0., Power));
        };
        const double Fresh = Swell(T, Grow, Grow + .8, Grow + 2.4, Take + 1.4);
        // The pieces are sorted by age. Each group is built anew only while one of its pieces moves.
        const int Each = FMath::DivideAndRoundUp(Glass.Num(), int(Banks));
        for (int Bank = 0; Bank < Banks; ++Bank)
        {
            const auto Group = TConstArrayView<Shard>(Glass).Mid(Bank * Each, Each);
            const int Now = Group.IsEmpty() || T < Group[0].Born ? 0 : T > Group.Last().Born + Settle ? 2 : 1;
            if (Now != 1 && Now == Rest[Bank])
                continue;
            Rest[Bank] = Now;
            Mesh Solid(false);
            for (const Shard &S : Group)
            {
                const double Age = FMath::Min(T - S.Born, Settle), U = FMath::Clamp(Age / .75, 0., 1.);
                // It shoots up, and stops with a snap.
                const double Much = Age <= 0. ? 0. : 1. - FMath::Pow(1. - U, 3.) + .05 * sin(Age * 22.) * exp(-Age * 7.);
                Grown(Solid, S, Much, .55 + 1.3 * (Age > 0. ? exp(-Age * 3.) : 0.) + .15 * sin(S.Seed));
                if (Age > 0. && Age < .6)
                    Mote(S.Foot + S.Way.GetSafeNormal() * S.Long * Much, 1.8 * (1. - Age / .6), 0xc8f6ff, .8 * (1. - Age / .6));
            }
            Solid.Apply(Crystal[Bank], Crystal[Bank]->GetMaterial(0));
        }
        if (T > Take - .1)
        {
            // The piece in the hand turns, and throws the light about.
            const Shard Kept{Held(T) - V(0., 0., 6.), V(.2, .15 * sin(T * .9), 1.), 21., 4.1, .5 * T, 0., 3};
            const double Bright = Ease(T, Hold - .2, Hold + .5);
            Grown(Solid, Kept, 1., .35 + .3 * Bright + .1 * sin(T * 2.2));
            const V At = Held(T) + Up * 5.;
            Mote(At, 26., 0x58c8f0, .06 * Bright);
            Mote(At + V(1., -1., 7.), 2.6 + 1.2 * sin(T * 3.1), 0xe8fcff, .6 * Bright * (.6 + .4 * sin(T * 2.3)));
        }
        FRandomStream Pick(615);
        // What jumps between the pieces of metal, for a blink at a time.
        const double Charge = Swell(T, Spark, Spark + .1, Grow + .7, Grow + 1.6);
        for (int I = 0; I < 7 && Charge > .02; ++I)
        {
            const int Beat = FMath::FloorToInt(T * 14. + I * .37);
            FRandomStream Jump(Beat * 71 + I * 13);
            if (Jump.FRand() > .5 * Charge)
                continue;
            const auto Any = [&] { return Slab + V(Jump.FRandRange(-26., 26.), Jump.FRandRange(-38., 38.), Jump.FRandRange(3., 20.)); };
            const V A = Any(), B = Any(), Way = B - A;
            V Last = A;
            for (int K = 1; K <= 9; ++K)
            {
                const double U = K / 9.;
                const V P = A + Way * U + Up * (13. * sin(UE_DOUBLE_PI * U)) + (K < 9 ? V(Jump.FRandRange(-3., 3.), Jump.FRandRange(-3., 3.), Jump.FRandRange(-3., 3.)) : V::ZeroVector);
                const V Edge = ((P - Last) ^ Sight).GetSafeNormal();
                Lines.Ribbon(Last, P, Edge * .3, Edge * .3, 0., 0., Finish(0xe4f8ff, 1., 0., 3.4 * Charge));
                Lines.Ribbon(Last, P, Edge * 2.2, Edge * 2.2, 0., 0., Finish(0x4fb4ff, 1., 0., .32 * Charge));
                Last = P;
            }
        }
        for (int I = 0; I < 90; ++I)
        {
            const double A = Pick.FRandRange(0., Tau), Life = Pick.FRandRange(1.4, 2.8), U = FMath::Frac(T / Life + Pick.FRand());
            Mote(Slab + V(cos(A + U) * (30. + 16. * U), sin(A + U) * (42. + 16. * U), 4. + 96. * U), .9 * (1. - .5 * U), I % 3 ? 0x7fdcff : 0xe4fbff, 1.5 * (Fresh + .3 * Ease(T, Take, Hold)) * sin(UE_DOUBLE_PI * U));
        }
        // Rain in the air, not yet on the ground, and leaves that the wind has taken.
        for (int I = 0; I < 26; ++I)
        {
            const double Life = Pick.FRandRange(5., 9.), U = FMath::Frac(T / Life + Pick.FRand()), Y = Pick.FRandRange(60., 900.), Mark = Pick.FRand(), R = 80. + 130. * Mark;
            Fog.Puff(V(500. - 1300. * U, Y, 14. + 60. * Mark), Side * R * 1.7, High * R * .5, FLinearColor(.42f, .5f, .58f), .09 * sin(UE_DOUBLE_PI * U), Mark * 9.);
        }
        Solid.Apply(Mine, Mine->GetMaterial(0));
        Light.Apply(Motes, Motes->GetMaterial(0));
        Lines.Apply(Sparks, Sparks->GetMaterial(0));
        Fog.Apply(Mist, Mist->GetMaterial(0));
        SparkLight->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
        // The old things go from the ground up, as the glass takes them.
        for (int I = 0; I < Pieces; ++I)
        {
            const double Gone = Ease(T, Grow + .75 + .06 * I, Grow + 2. + .06 * I);
            Old[I]->SetVisibility(Gone < 1.);
            OldSkin[I]->SetScalarParameterValue(TEXT("Height"), Gone > 0. ? FMath::Lerp(Top + 62., Top - 10., Gone) : 1.e5);
            OldSkin[I]->SetScalarParameterValue(TEXT("Dream"), .2 * Ease(T, Grow + .1, Grow + 1.1));
            OldSkin[I]->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
        }
        const double Flicker = .75 + .25 * sin(T * 37.) * sin(T * 23.);
        Heart->SetIntensity(1500. * Charge * Flicker + 1150. * Fresh + 700. * Ease(T, Take, Hold));
        Hand->SetWorldLocation(District + Held(T) + V(12., -3., 8.));
        Hand->SetIntensity(300. * Ease(T, Take + .3, Hold + .4) * (1. + .12 * sin(T * 2.2)));
    }

    void Play(double Now, Shot &Out) override
    {
        const double T = Now < 0. ? .3 : Now;
        const Measure Size(Body);
        Lens &Cam = Out.Camera;
        Mood &Light = Out.Light;
        Move(T, Out.Hero);
        if (Now < 0.)
            Out.Hero.Feet = V(9000., 0., 0.);
        const double Sway = .8 * sin(T * .9) + .5 * sin(T * 1.7);
        if (T < Spark - .1)
        {
            Out.Cut = 1;
            const double S = Ease(T, -.8, Spark + .5);
            Cam.Eye = V(344. - 40. * S, -226. + 30. * S, 88. - 6. * S + .3 * Sway);
            Cam.Target = V(24., 6., 150. - 48. * Ease(T, Down + .1, Spark + .1) + .5 * Size.Taller);
            Cam.View = 62. - 5. * S;
            Cam.Focus = 370.;
            Cam.Stop = 5.;
        }
        else if (T < Take - .35)
        {
            Out.Cut = 2;
            const double S = Ease(T, Spark - .5, Take);
            Cam.Eye = V(242. - 24. * S, -122. - 8. * S, 108. - 10. * S + .1 * Sway);
            Cam.Target = V(58., 2., 58. + 8. * S);
            Cam.View = 46.;
            Cam.Focus = 208.;
            Cam.Stop = 5.;
        }
        else
        {
            Out.Cut = 3;
            const double S = Ease(T, Take - .8, End + .6), Rise = Ease(T, Take, Hold + .2);
            Cam.Eye = V(214. - 26. * Rise + 4. * S, -150. + 18. * Rise - 4. * S, 104. + 16. * Rise + .55 * Size.Taller * Rise + .2 * Sway);
            // The face ends on the left, clear of the name and of Quest's card.
            Cam.Target = V(18. - 26. * Rise, -4. - 35. * Rise, 94. + 40. * Rise + .6 * Size.Taller * Rise);
            Cam.View = 60. - 13. * Rise;
            Cam.Focus = 200.;
            Cam.Stop = 4.;
        }
        // Lightning in the clouds, far away and without a sound of its own yet.
        double Flash = 0.;
        for (const auto &[At, Much] : {TPair<double, double>{.35, .6}, {.47, .4}, {2.42, 1.}, {2.52, .5}, {2.66, .8}, {5.2, .35}, {8.6, .3}})
            if (T > At)
                Flash = FMath::Max(Flash, Much * exp(-(T - At) * 9.));
        Light.SunYaw = 320.;
        Light.SunPitch = -9.;
        Light.Sun = 3.1;
        Light.SunTint = FLinearColor(1.f, .74f, .46f);
        Light.Sky = 1. + 1.1 * Flash;
        Light.Air = FLinearColor(.2f, .25f, .33f) * float(1. + .8 * Flash);
        Light.Veil = 1300.;
        Light.Density = .07;
        Light.Haze = .3;
        Light.Face = T < Spark - .1 ? .95 : .5;
        Light.Fill = T < Spark - .1 ? .9 : .5;
        Light.Bounce = 0.;
        Light.Rim = 2.4;
        Light.RimTint = FLinearColor(1.f, .84f, .62f);
        Light.Shadows = 2600.;
        Light.Bloom = .42;
        Out.Dark = FMath::Max(1. - Ease(T, 0., .7), 0.);
        Glint(T, Out);
    }
};
} // namespace

static const Billing StormglassBilling(TEXT("Stormglass"), TEXT("Stormglass is found"), TEXT("A storm is close, and the old iron hums."),
                                       []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<Stormglass, ESPMode::ThreadSafe>(); });
} // namespace Cinema

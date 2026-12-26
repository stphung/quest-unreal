#include "FirstPrestige.h"
#include "Async/ParallelFor.h"
#include "Cinema.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Physique.h"
#include "ProceduralMeshComponent.h"
#include "QuestTerrainArt.h"
#include "Scenery.h"

// The first prestige. At the end of the day the hero climbs to an old stone on
// a pass, kneels, and lays down all that they own. They keep watch through the
// night. Then everything they left breaks into light, the light goes into them,
// and at sunrise they walk down the new road without any of it.
// Every later prestige shows only the light and the first steps.
// +X leads from the old road over the pass and down into the next valley. The
// sun sets behind the hero and rises ahead of them.
namespace Cinema
{
namespace
{
namespace Terra = Meadow::Terra;
using Meadow::Outfit;
using Meadow::Piece;
using Terra::Blend;
constexpr double Tau = UE_DOUBLE_PI * 2.;
const V Up(0., 0., 1.), Ahead(1., 0., 0.), Side(0., 1., 0.);

// The story, in seconds.
constexpr double Kneel = 4.9, Lay = 8., Pile = 9.5, Night = 12.6, Wake = 15.6, Break = 17.3, Take = 20.8, Face = 22.1, Dawn = 24.1, Rest = 29.2;
constexpr double Haste = 1.95, Over = 2.15; // The later prestiges go from the light to the road here.
constexpr double Top = 62.; // The height of the flat stone.
const V Post(-124., 0., 0.); // Where the hero kneels.

double RoadAt(double X)
{
    const double W = FMath::Max(0., X - 60.), Past = FMath::Max(0., -420. - X);
    return 165. * FMath::SmoothStep(-420., 40., X) + .17 * W * sin(W / (640. + .1 * W)) + .2 * Past * sin(Past / (620. + .1 * Past));
}
// How far a place is from the road, or from the last steps to the stone.
double Astray(double X, double Y)
{
    return FMath::Min(FMath::Abs(Y - RoadAt(X)), X > -420. && X < -60. ? FMath::Abs(Y) : 1e9);
}
double RiverAt(double X)
{
    return -1500. + .3 * (X - 3000.) + (500. + .06 * X) * sin(X / 1250.);
}
// Fields where it is high and dark woods where it is low.
double Copse(double X, double Y)
{
    return sin(.0016 * X + .5 * sin(.0008 * Y)) * sin(.0013 * Y + .4 * sin(.0011 * X));
}
double Height(double X, double Y)
{
    const double Rough = 15. * sin(.0041 * X + 1.2) * cos(.0053 * Y) + 7. * sin(.0117 * X + .0091 * Y) + 3. * cos(.023 * Y - .018 * X);
    const double Near = exp(-FMath::Square(X / 2600.));
    const double Shoulder = Near * (430. * FMath::SmoothStep(420., 2100., -Y) - 520. * FMath::SmoothStep(520., 3200., Y));
    const double East = -2350. * FMath::SmoothStep(230., 7600., X), West = -300. * FMath::SmoothStep(250., 1700., -X);
    const double Walls = 2300. * FMath::SmoothStep(4200., 15000., FMath::Abs(Y + .1 * X)) * FMath::SmoothStep(1500., 7000., X) *
                         (.8 + .2 * sin(.0007 * X + (Y > 0. ? 1. : 3.)));
    const double Fields = 60. * sin(.0011 * X + .0007 * Y) * cos(.0009 * Y) * FMath::SmoothStep(5000., 9000., X);
    const double Path = FMath::Min(FMath::Abs(Y - RoadAt(X)), X < -420. ? 1e9 : X < 0. ? FMath::Abs(Y) : FMath::Sqrt(X * X + Y * Y));
    return Rough * FMath::SmoothStep(140., 620., Path) + Shoulder * FMath::SmoothStep(150., 900., Path) + East + West + Walls + Fields;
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

// The way that most of a long thing runs. A spear is not held straight.
V Shaft(const Mesh &M)
{
    const V Middle = Bounds(M).GetCenter();
    V Way = Up;
    for (int Turn = 0; Turn < 12; ++Turn)
    {
        V Sum = V::ZeroVector;
        for (const V &P : M.VerticesSince(0))
            Sum += (P - Middle) * ((P - Middle) | Way);
        Way = Sum.GetSafeNormal(1.e-9, Up);
    }
    return Way.Z < 0. ? -Way : Way;
}

// A whole sky with its far country. Only one is up at a time.
struct Heaven
{
    Mesh Dome{false}, Country{false}, Lights{false};
};
struct Weather
{
    uint32 High, Middle, Low, Near, Core, CloudShade, CloudLit;
    double Power;
};

struct Prestige final : Film
{
    enum EHour { Dusk, Dark, Sunrise, Hours };
    const bool Brief;
    Outfit Before, After;
    int Rank = 1;
    bool Keeps = false;
    FString Name;

    Mesh Earth{false}, Grass{false}, Rock{false}, Trees{false}, Cold{false}, Mist{false}, Wave{false};
    Mesh Lit[5] = {Mesh(false), Mesh(false), Mesh(false), Mesh(false), Mesh(false)};
    Heaven Skies[Hours];
    struct Prop
    {
        Mesh Shape;
        UProceduralMeshComponent *Part = nullptr;
        UMaterialInstanceDynamic *Skin = nullptr;
        double From = 0.; // On the stone from this second on.
        bool Kept = false;
    };
    TArray<TUniquePtr<Prop>> Props;
    TArray<V> Perches; // Points on the gear that light leaves from.
    V Hilt = V(-34., 50., 68.), Crown = V(20., -76., 98.);
    FQuat Flat = FQuat::Identity;
    double HighestProp = 120.;

    UProceduralMeshComponent *Domes[Hours] = {}, *Lands[Hours] = {}, *Glows[Hours] = {}, *Embers = nullptr, *Streams = nullptr, *Sea = nullptr, *Forest = nullptr;
    UMaterialInstanceDynamic *StreamLight = nullptr, *WaveLight = nullptr, *MarkLight[5] = {};
    UPointLightComponent *PileLamp = nullptr, *HeartLamp = nullptr, *MarkLamp = nullptr, *Wisps[2] = {};

    explicit Prestige(bool Short) : Brief(Short) {}

    double Length() const override { return Brief ? 4.1 : Rest; }
    bool Passing() const override { return Brief; }
    const TCHAR *Title() const override { return Brief ? *Name : TEXT("A NEW ROAD"); }
    double TitleAt() const override { return Brief ? Over + .05 : Dawn + 1.9; }
    TConstArrayView<Caption> Captions() const override
    {
        static constexpr Caption First{1., 4.3, TEXT("One road ends here.")}, Last{18.2, 22.3, TEXT("Everything you learned goes with you.")};
        static constexpr Caption Bare[] = {First, {7.6, 11.9, TEXT("Everything you own stays behind.")}, Last};
        static constexpr Caption Vault[] = {First, {7.6, 11.9, TEXT("Almost everything you own stays behind.")}, Last};
        return Brief ? TConstArrayView<Caption>() : TConstArrayView<Caption>(Keeps ? Vault : Bare);
    }
    // The short scene shows two pieces of the same story, a little faster.
    double Story(double T) const
    {
        if (!Brief)
            return T;
        return T < Over ? Break + .3 + T * Haste : Dawn + 2.5 + (T - Over);
    }

    void Cast(const Role &Part) override
    {
        Before = Part.Before;
        After = Part.Now;
        Rank = FMath::Max(1, Part.Rank);
        Name = FString::Printf(TEXT("PRESTIGE %d"), Rank);
        const auto Any = [](const Outfit &Kit) {
            return Kit.Weapon.Worn() || Kit.Armor.Worn() || Kit.Helmet.Worn() || Kit.Gloves.Worn() || Kit.Boots.Worn() ||
                   Kit.Amulet.Worn() || Kit.Ring.Worn();
        };
        if (!Any(Before) && !Brief)
        {
            // Watched again with nothing on. Everybody once owned these.
            Before.Weapon = {TEXT("Sword"), TEXT("Common")};
            Before.Armor = {TEXT("Leather Armor"), TEXT("Common")};
            Before.Helmet = {TEXT("Cap"), TEXT("Common")};
        }
        if (Part.Again)
        {
            After = {};
            After.Body = Before.Body;
        }
        Keeps = Any(After); // The Haven's Vault holds on to what it is given.
        // A bare head shows the face of the one who gave it all away.
        After.HoodDown = !After.Helmet.Worn();
        Before.HoodDown = !Before.Helmet.Worn() && Before.Body == Meadow::Figure::Aspen;
    }

    // Put a finished piece of gear down in the scene, on its lowest point.
    // The hero's own space has Y ahead, and here a piece faces +X.
    Prop *Set(Mesh &&Shape, FRotator Turn, V Where, double Shown, bool Stand = true)
    {
        auto Item = MakeUnique<Prop>();
        Item->Shape = MoveTemp(Shape);
        Item->From = Shown;
        const FQuat Q = Turn.Quaternion();
        Item->Shape.Reshape([&](V P) { return Q.RotateVector(P); });
        const FBox Box = Bounds(Item->Shape);
        const V Middle = Box.GetCenter();
        const V Shift = Stand ? V(Where.X - Middle.X, Where.Y - Middle.Y, Where.Z - Box.Min.Z) : Where;
        Item->Shape.Reshape([&](V P) { return P + Shift; });
        HighestProp = FMath::Max(HighestProp, Box.Max.Z + Shift.Z);
        Props.Add(MoveTemp(Item));
        return Props.Last().Get();
    }

    void Belongings(FRandomStream Pick)
    {
        const auto Lost = [&](const Piece Outfit::*Slot) { return (Before.*Slot).Worn() && !(Before.*Slot == After.*Slot); };
        Meadow::Traveler Kit(Before);
        // A blade lies flat with its point to the hero's left.
        Flat = FRotationMatrix::MakeFromXZ(Up, -Side).ToQuat() * FQuat::FindBetweenNormals(Shaft(Kit.Weapon), Up);
        {
            Mesh Probe = Kit.Weapon;
            Probe.Reshape([&](V P) { return Flat.RotateVector(P); });
            Hilt.Z = Top + 1. - Bounds(Probe).Min.Z;
        }
        if (Lost(&Outfit::Armor))
        {
            // The cape goes first. It lies over the stone and down its front.
            Mesh Cloth = MoveTemp(Kit.Cape);
            Cloth.Reshape([](V P) { return V(P.X, P.Y * .001, P.Z); });
            Cloth.Reshape([](V P) {
                const bool Silk = P.X > 80.;
                const double Down = -P.Z, Edge = 97.;
                const double X = Silk ? (P.X - 95.) + 72. + .06 * Down * sin(Down * .05) : P.X * (.86 + .1 * sin(Down * .03));
                const double Wrinkle = 1.5 * sin(.19 * X + .06 * Down) + 1.1 * sin(.33 * X - .09 * Down + 2.) + .7 * sin(.6 * X + 1.);
                const double Fall = FMath::Max(0., Down - Edge), Bend = FMath::SmoothStep(-9., 9., Down - Edge);
                const double Fold = FMath::Min(1., Fall / 26.) * (3.6 + 3.4 * sin(.21 * X + .8) + 1.5 * sin(.47 * X + 2.));
                return V(-27. + FMath::Min(Down, Edge) + 3. * Bend + Fold, 4. - X + 5. * sin(Down * .021),
                         FMath::Max(1.5 + .5 * sin(X), Top + 2.8 + (1. - Bend) * Wrinkle - 2. * Bend - Fall * .985));
            });
            auto Item = MakeUnique<Prop>();
            Item->Shape = MoveTemp(Cloth);
            Item->From = Pile;
            Props.Add(MoveTemp(Item));
            // The coat stands as it was worn, with its shoulders on.
            const auto &Limbs = Meadow::Build(Before.Body);
            const FRotator Turn(0., -90. + 48., 0.);
            const V Spot(10., -92., Top + 3.);
            const FBox Box = Bounds(Kit.Chest);
            const V Foot(0., Box.GetCenter().Y, Box.Min.Z);
            const FQuat Q = Turn.Quaternion();
            const auto Seat = [&](Mesh &&Shape, V Joint) {
                Set(MoveTemp(Shape), Turn, Spot + Q.RotateVector(Joint - Foot), Pile, false);
            };
            Mesh Right = Kit.Shoulder, Left = MoveTemp(Kit.Shoulder);
            Seat(MoveTemp(Kit.Chest), V::ZeroVector);
            Seat(MoveTemp(Right), Limbs.SwordArm + V(-1., -4., -3.));
            Seat(MoveTemp(Left), Limbs.GuardArm + V(1., -4., -3.));
        }
        // Even the plain first blade goes down here. One that the hero may keep
        // waits on the stone until they stand up.
        Set(MoveTemp(Kit.Weapon), Flat.Rotator(), Hilt, Lay, false)->Kept = After.Weapon.Worn();
        if (Lost(&Outfit::Helmet))
        {
            Set(MoveTemp(Kit.Headgear), FRotator(0., -90. + 34., 0.), V(0., -14., Top + 2.), Pile);
            // The hand rests on the helmet, not on the feathers above it. They
            // are thin from some side, and a head is not.
            const auto Points = Props.Last()->Shape.VerticesSince(0);
            const FBox Box = Bounds(Props.Last()->Shape);
            Crown = V(Box.GetCenter().X - 8., Box.GetCenter().Y, Box.Max.Z);
            constexpr double Slice = 2.;
            for (double High = Box.Max.Z; High > Box.GetCenter().Z; High -= Slice)
            {
                FBox Round(ForceInit);
                double Thin = 1e9;
                for (int Turn = 0; Turn < 12; ++Turn)
                {
                    const V Across(cos(Turn * UE_DOUBLE_PI / 12.), sin(Turn * UE_DOUBLE_PI / 12.), 0.);
                    double Least = 1e9, Most = -1e9;
                    for (const V &P : Points)
                        if (P.Z <= High && P.Z > High - Slice)
                        {
                            Least = FMath::Min(Least, P | Across);
                            Most = FMath::Max(Most, P | Across);
                            Round += P;
                        }
                    Thin = FMath::Min(Thin, Most - Least);
                }
                if (Thin > 14. && Round.IsValid)
                {
                    Crown = V(Round.GetCenter().X - 5., Round.GetCenter().Y, High);
                    break;
                }
            }
        }
        else
            Crown = V(-30., -34., Top + 4.);
        if (Lost(&Outfit::Gloves))
        {
            Set(MoveTemp(Kit.RightGlove), FRotator(0., 200., 78.), V(44., -26., Top + 1.), Pile);
            Set(MoveTemp(Kit.LeftGlove), FRotator(0., 160., 82.), V(46., 10., Top + 1.), Pile);
        }
        if (Lost(&Outfit::Boots))
        {
            for (int I : {0, 1})
            {
                Mesh &Boot = I ? Kit.LeadBoot : Kit.RearBoot, &Shin = I ? Kit.LeadShin : Kit.RearShin;
                const FRotator Turn(0., -90. + (I ? 22. : -6.), 0.);
                const FBox Box = Bounds(Boot);
                const V Foot(Box.GetCenter().X, Box.GetCenter().Y, Box.Min.Z);
                const V Spot = V(88. + 10. * I, -50. - 34. * I, .5) - Turn.RotateVector(Foot);
                Set(MoveTemp(Boot), Turn, Spot, Pile, false);
                Set(MoveTemp(Shin), Turn, Spot, Pile, false);
            }
        }
        for (const auto &Item : Props)
        {
            if (Item->Kept)
                continue;
            const auto Points = Item->Shape.VerticesSince(0);
            const int Count = FMath::Max(60, 2600 / Props.Num());
            for (int I = 0; I < Count; ++I)
                Perches.Add(Points[Pick.RandRange(0, Points.Num() - 1)]);
        }
        if (Perches.IsEmpty())
            for (int I = 0; I < 1600; ++I)
                Perches.Add(V(Pick.FRandRange(-40., 40.), Pick.FRandRange(-110., 110.), Top + Pick.FRandRange(0., 20.)));
    }

    void Ground(FRandomStream Pick)
    {
        constexpr int Columns = 262, Lines = 235;
        auto XAt = [](int I) {
            const double U = I - 105.;
            return U * 24. + (U > 40. ? FMath::Square(U - 40.) * 1.75 : U < -45. ? -FMath::Square(U + 45.) * 1.6 : 0.);
        };
        auto YAt = [](int J) {
            const double U = J - 117.;
            return FMath::Sign(U) * (FMath::Abs(U) * 23. + FMath::Square(FMath::Max(0., FMath::Abs(U) - 32.)) * 2.1);
        };
        const Finish Dirt(0x7d6046, .95, 0., .04), Clay(0xa5855f, .95, 0., .04), Deep(0x3f6138, .94, 0., .05), Sunny(0x8c9a4a, .94, 0., .06),
            Straw(0xb29c58, .94, 0., .06), Bare(0x6b6a68, .92, 0., .05), Wheat(0xc2a355, .94, 0., .07), Wood(0x34543c, .95, 0., .05);
        Earth.Patch(Columns, Lines, [&](int I, int J) -> Mesh::PatchSample {
            const double X = XAt(I), Y = YAt(J), H = Height(X, Y);
            const double D = FMath::Clamp(FMath::Abs(X) * .012, 14., 160.);
            const V N(Height(X - D, Y) - Height(X + D, Y), Height(X, Y - D) - Height(X, Y + D), 2. * D);
            const double A = .5 + .24 * sin(.0061 * X + .0047 * Y) + .17 * cos(.0137 * X - .0093 * Y) + .12 * sin(.031 * X + .027 * Y);
            Finish Dye = Blend(Blend(Deep, Sunny, A), Straw, FMath::SmoothStep(.55, 1., A) * .75);
            // Down in the valley there are fields and dark woods.
            const double Low = FMath::SmoothStep(1500., 4200., X) + .8 * FMath::SmoothStep(1100., 2800., -X);
            const double Plot = Copse(X, Y);
            Dye = Blend(Dye, Blend(Blend(Finish(0x3f7a3a, .94, 0., .07), Finish(0x7da348, .94, 0., .07), .5 + .5 * sin(.004 * Y)), Wheat, FMath::SmoothStep(.1, .25, Plot)), .75 * Low);
            Dye = Blend(Dye, Wood, FMath::SmoothStep(.18, .34, -Plot) * Low);
            const double Steep = 1. - N.GetSafeNormal().Z;
            Dye = Blend(Dye, Bare, (1. - .85 * Low) * FMath::SmoothStep(.1, .24, Steep + .04 * A));
            const double Wide = FMath::Lerp(58., 95., FMath::SmoothStep(900., 5000., FMath::Abs(X)));
            const double Off = Astray(X, Y) + 13. * sin(.05 * X);
            const double Track = 1. - FMath::SmoothStep(Wide * .72, Wide * 1.75, Off);
            const double Round = 1. - FMath::SmoothStep(170., 330., FMath::Sqrt(X * X + Y * Y) + 30. * sin(5. * FMath::Atan2(Y, X)));
            Dye = Blend(Dye, Blend(Dirt, Clay, A), .92 * FMath::Max(Track, .8 * Round));
            return {V(X, Y, H), N.GetSafeNormal(), Dye.Shade(.84 + .22 * A)};
        });
        // A river that carries the morning sky. Its banks wander.
        constexpr int Reaches = 260, Wide = 13;
        Earth.Patch(Reaches, Wide, [&](int I, int J) -> Mesh::PatchSample {
            const double X = 2500. + 46. * I + .172 * I * I, W = 2. * J / (Wide - 1.) - 1.;
            const double Half = (190. + .04 * X) * (1. + .22 * sin(X * .0031 + 2. * W) + .1 * sin(X * .0083));
            const double Y = RiverAt(X) + W * Half, Shore = FMath::SmoothStep(.8, 1., FMath::Abs(W));
            const Finish Water = Blend(Finish(0xffab70, .3, 0., .3), Finish(0xe29a88, .36, 0., .24), .5 + .5 * sin(X * .004 + 3. * W));
            return {Floor(X, Y, 95. - 150. * Shore), Up, Blend(Water, Finish(0x6d7a44, .94, 0., .06), Shore)};
        });
        // The new road, all the way down.
        Earth.Patch(330, 9, [&](int I, int J) -> Mesh::PatchSample {
            const double X = 900. + 28. * I + .13 * I * I, W = J / 4. - 1., Half = 62. + .014 * X;
            const double Turned = (RoadAt(X + 14.) - RoadAt(X - 14.)) / 28., Side1 = 1. / FMath::Sqrt(1. + Turned * Turned);
            const double A = .5 + .3 * sin(.021 * X + 3. * W) + .2 * sin(.053 * X - 5. * W), Verge = FMath::SmoothStep(.7, 1., FMath::Abs(W));
            const V P(X - Turned * Side1 * W * Half, RoadAt(X) + Side1 * W * Half, 0.);
            return {Floor(P.X, P.Y, FMath::Min(38., .03 * (X - 900.)) - 46. * Verge), Up, Blend(Blend(Finish(0xa9814f, .95, 0., .05), Finish(0xd2aa70, .95, 0., .06), A), Sunny, .8 * Verge)};
        });
        const int Blades = 15000;
        for (int I = 0; I < Blades; ++I)
        {
            const bool Close = I % 4 != 0;
            const double X = Close ? Pick.FRandRange(-900., 1100.) : Pick.FRandRange(-1800., 3200.);
            const double Y = Close ? Pick.FRandRange(-900., 900.) : Pick.FRandRange(-2400., 2400.);
            const double D = FMath::Sqrt(X * X + Y * Y);
            const double Off = Astray(X, Y);
            if (Off < Pick.FRandRange(50., 112.) || D < Pick.FRandRange(165., 330.) || Pick.FRand() < .25 + .35 * sin(.006 * X) * sin(.007 * Y))
                continue;
            const double A = .5 + .4 * sin(.0061 * X + .0047 * Y) + Pick.FRandRange(-.2, .2);
            const Finish Dye = Blend(Finish(0x57763a, .93, 0., .06), Finish(0xc9b466, .93, 0., .08), A);
            Tuft(Grass, Floor(X, Y, -2.), (Close ? 26. : 36.) * Pick.FRandRange(.6, 1.45), Dye, I);
            if (I % 31 == 0)
                for (int K = 0; K < 3; ++K)
                {
                    const V P = Floor(X + Pick.FRandRange(-26., 26.), Y + Pick.FRandRange(-26., 26.));
                    const V Head = P + Up * Pick.FRandRange(18., 36.);
                    const Finish Bloom(I % 2 ? 0xf0e4c4 : I % 5 ? 0xb58fd6 : 0xe4a24c, .9, 0., .12);
                    const auto First = Grass.FirstVertex();
                    Grass.Tri(P - Side, P + Side, Head, Dye, -Ahead);
                    Grass.Oval(Head, V(3.2, 3.2, 2.3), Bloom, 6, true);
                    Grass.Breeze(First, P.Z, 40., 6.);
                }
        }
        // Woods on the slopes. They stay clear of the view down the road.
        for (int I = 0; I < 3200; ++I)
        {
            const double X = Pick.FRandRange(1500., 11000.), Y = Pick.FRandRange(-9000., 9000.);
            const double Clump = sin(.0011 * X + 1.) * cos(.0013 * Y) + .4 * sin(.003 * X + .002 * Y);
            if (Clump < .02 || FMath::Abs(Y - RoadAt(X)) < 360. + .04 * X || FMath::Abs(Y - RiverAt(X)) < 260. + .05 * X)
                continue;
            Pine(Trees, Floor(X, Y, -10.), Pick.FRandRange(330., 640.), I, .08 + .3 * FMath::SmoothStep(3000., 11000., X), 10);
        }
        for (int I = 0; I < 9000; ++I)
        {
            const double X = Pick.FRandRange(7000., 23000.), Y = Pick.FRandRange(-.42, .55) * X;
            if (Copse(X, Y) > -.3 || FMath::Abs(Y - RoadAt(X)) < 300. + .02 * X || FMath::Abs(Y - RiverAt(X)) < 420. + .05 * X)
                continue;
            Pine(Trees, Floor(X, Y, -10.), Pick.FRandRange(300., 560.), I, .3 + .3 * FMath::SmoothStep(9000., 22000., X), 5);
        }
        // The land behind, that the hero has crossed.
        for (int I = 0; I < 2600; ++I)
        {
            const double X = -Pick.FRandRange(1700., 8000.), Y = Pick.FRandRange(-.8, .8) * X;
            if (Copse(X, Y) > -.32 || Astray(X, Y) < 170. - .03 * X)
                continue;
            Pine(Trees, Floor(X, Y, -8.), Pick.FRandRange(190., 400.), I, .1 + .3 * FMath::SmoothStep(2000., 8000., -X), 8);
        }
        for (int I = 0; I < 90; ++I)
        {
            const double X = Pick.FRandRange(-2600., 900.), Y = (I % 2 ? 1. : -1.) * Pick.FRandRange(1000., 2600.);
            Pine(Trees, Floor(X, Y, -8.), Pick.FRandRange(240., 460.), I * 7, .04, 16);
        }
    }

    // A flat stone on two others, the tall one behind it, and what fell here.
    void Stones(FRandomStream Pick)
    {
        const Finish Slab(0x857f76, .9, 0., .04), Dark(0x54565a, .92, 0., .04), Moss(0x5f7a42, .95, 0., .06), Lichen(0xb09a62, .94, 0., .06);
        constexpr double R[] = {0., .82, .95, 1.01, 1., .975, .93, .55, 0.};
        constexpr double Z[] = {41., 41., 43., 48., 56., 60.6, Top, Top + .4, Top};
        constexpr int Sides = 84, Rows = UE_ARRAY_COUNT(R);
        auto Shape = [&](double A, int J) {
            const double C = cos(A), S = sin(A), P = 3.4;
            const double Square = FMath::Pow(FMath::Pow(FMath::Abs(C), P) + FMath::Pow(FMath::Abs(S), P), -1. / P);
            const double Chip = 1. + .012 * sin(7. * A + J) + .018 * sin(3. * A + .6 * J + 1.) - .035 * exp(-FMath::Square((A - 2.1) * 6.)) - .03 * exp(-FMath::Square((A - 5.) * 8.));
            return V(62. * C, 146. * S, 0.) * (R[J] * Square * Chip) + Up * (Z[J] + (J > 0 && J < 6 ? 1.2 * sin(5. * A + J) : 0.));
        };
        Rock.Patch(Sides + 1, Rows, [&](int I, int J) -> Mesh::PatchSample {
            const double A = (I % Sides) * Tau / Sides;
            const V P = Shape(A, J), Along = Shape(A + .03, J) - Shape(A - .03, J);
            const V Rise = Shape(A, FMath::Min(J + 1, Rows - 1)) - Shape(A, FMath::Max(J - 1, 0));
            const V N = J == Rows - 1 ? Up : J == 0 ? -Up : (Along ^ Rise).GetSafeNormal(1.e-9, Up);
            const double Worn = .5 + .5 * sin(7. * A + J * 1.9);
            Finish Dye = Blend(Slab, Dark, J < 3 ? .75 : J < 6 ? .35 + .2 * Worn : .08);
            Dye = Blend(Dye, Moss, J > 1 && J < 6 ? .5 * FMath::SmoothStep(.35, .95, Worn) : 0.);
            Dye = Blend(Dye, Lichen, J >= 6 && J < 8 ? .28 * FMath::SmoothStep(.6, 1., .5 + .5 * sin(5. * A + 2.)) : 0.);
            return {P, N, Dye.Shade(J == 5 || J == 6 ? 1.14 : .94)};
        });
        for (const double Y : {-88., 82.})
            Terra::Outcrop(Rock, V(0., Y, 12.), V(44., 30., 34.), Blend(Slab, Dark, .5), .7);
        const Megalith Tall = Stand(Rock, Floor(132., -150.), 180. - 24., 452., 74., .035, Slab);
        const Finish Gold(0xffb95c, 1., 0., 2.1), Groove(0x37353a, .96, 0., .02);
        for (int I = 0; I < 5; ++I)
        {
            const double High = 146. + 58. * I;
            const V Middle = Tall.Face(High), Wide = Tall.Over * 16., Rise = (Up + Tall.Over * Tall.Tilt) * 21.;
            Etch(Cold, 1 + I, Middle - Tall.Out * 3.2, Wide, Rise, 2.3, Groove);
            Carve(Lit[I], 1 + I, Middle, Wide, Rise, 2.7, .2, Gold);
        }
        Terra::Outcrop(Rock, Floor(176., -78., 6.), V(40., 34., 38.), Slab, .8);
        Terra::Outcrop(Rock, Floor(92., -236., 4.), V(36., 44., 30.), Dark, .8);
        for (int I = 0; I < 34; ++I)
        {
            const double A = Pick.FRandRange(0., Tau), D = Pick.FRandRange(230., 1500.);
            const double X = cos(A) * D, Y = sin(A) * D;
            if (Astray(X, Y) < 150.)
                continue;
            const double S = Pick.FRandRange(14., 60.) * (1. + D / 1500.);
            Terra::Outcrop(Rock, Floor(X, Y, -S * .1), V(S, S * Pick.FRandRange(.8, 1.5), S * Pick.FRandRange(.5, 1.)), Blend(Slab, Dark, Pick.FRand()), .7);
        }
    }

    void Overhead(EHour Hour, FRandomStream Pick)
    {
        static constexpr Weather Kinds[] = {
            {0x182a66, 0x5b5f9e, 0xd9653f, 0xff7a24, 0xffc06a, 0x584a78, 0xff9a62, 1.},
            {0x050a1e, 0x0c1a40, 0x1c3560, 0x26487a, 0x2c5284, 0x10183a, 0x2a3c6c, .55},
            {0x2456b4, 0x6f8fd0, 0xff8a66, 0xff7a2c, 0xffc870, 0x8a6494, 0xffb074, .62}};
        const Weather &K = Kinds[Hour];
        Heaven &Sky = Skies[Hour];
        // The day ends behind the hero and starts again ahead.
        const double Sun = FMath::DegreesToRadians(Hour == Sunrise ? 9. : 171.);
        Sky.Dome.Patch(97, 33, [&](int I, int J) -> Mesh::PatchSample {
            const double A = I * Tau / 96., E = FMath::DegreesToRadians(-9. + 99. * FMath::Pow(J / 32., 1.35));
            const V N(cos(A) * cos(E), sin(A) * cos(E), sin(E));
            const double Near = .5 + .5 * cos(A - Sun);
            const double Low = exp(-FMath::Max(0., sin(E)) * 6.4), Mid = exp(-FMath::Max(0., sin(E)) * 2.5);
            Finish Dye = Blend(Finish(K.High, 1., 0., .58), Finish(K.Middle, 1., 0., .66), Mid);
            Dye = Blend(Dye, Finish(K.Low, 1., 0., .72), Low * (.4 + .5 * Near));
            Dye = Blend(Dye, Finish(K.Near, 1., 0., 1.05), Low * Near * Near * (Hour == Dark ? .3 : .9));
            Dye = Blend(Dye, Finish(K.Core, 1., 0., 1.25), FMath::Pow(Near, 11.) * Low * (Hour == Dark ? .2 : .95));
            Dye.Glow *= K.Power;
            return {N * 42000., -N, Dye};
        });
        const V Toward(cos(Sun), sin(Sun), 0.), Across(-sin(Sun), cos(Sun), 0.);
        for (int I = 0; I < (Hour == Dark ? 5 : 13); ++I)
        {
            // Long thin banks near the sun and a few heavier ones to the side.
            const double Aside = -24000. + 4000. * I + 1400. * sin(I * 2.3);
            const V P = Toward * (34500. - 700. * (I % 3)) + Across * Aside + Up * (4700. + 3300. * FMath::Abs(sin(I * 1.9)) + .1 * FMath::Abs(Aside));
            // The bank is painted for a view along X. Turn it to this sun.
            Mesh Bank(false);
            Terra::Cloudbank(Bank, V::ZeroVector, 4300. + 1500. * cos(I * 1.3), 820. + 420. * sin(I * 3.1), I * 1.7,
                             Finish(K.CloudShade, 1., 0., .6 * K.Power), Finish(K.CloudLit, 1., 0., .95 * K.Power));
            Bank.Reshape([&](V Q) { return P + Toward * Q.X + Across * Q.Y + Up * Q.Z; });
            Sky.Country.Append(Bank);
        }
        const V Light = Hour == Dark ? V(.3, .8, .6) : V(-.12, Hour == Sunrise ? .5 : -.5, .34);
        const auto Tone = [&](uint32 Dye, double Glow) { return Finish(Dye, 1., 0., Glow * K.Power); };
        Mesh Hills(false);
        if (Hour == Dusk)
        {
            Range(Hills, 30000., 3700., 4300., Tone(0xc06a58, .55), Tone(0x584a80, .5), Light, 4);
            Range(Hills, 20500., 1700., 2300., Tone(0x6a4664, .4), Tone(0x3a3058, .34), Light, 9);
        }
        else if (Hour == Dark)
        {
            Range(Hills, 30000., 3700., 4300., Tone(0x1c335c, .5), Tone(0x101c40, .5), Light, 4);
            Range(Hills, 20500., 1700., 2300., Tone(0x0e1c3a, .4), Tone(0x081228, .4), Light, 9);
        }
        else
        {
            Range(Hills, 33500., 2500., 4600., Tone(0xe89a80, .62), Tone(0x7480c0, .6), Light, 3);
            Range(Hills, 26000., 900., 3000., Tone(0xa8808c, .5), Tone(0x46609a, .46), Light, 8);
        }
        const double Yaw = Hour == Sunrise ? 0. : UE_DOUBLE_PI;
        Hills.Reshape([&](V P) { return V(P.X * cos(Yaw), P.Y * cos(Yaw), P.Z - 900. * (Hour == Sunrise)); });
        // Peaks keep their colour, but only the far side of the sky has them.
        Sky.Country.Append(Hills);
        if (Hour == Dark)
        {
            for (int I = 0; I < 3000; ++I)
            {
                // A third of them lie in one pale band.
                V N = V(Pick.FRandRange(-1., 1.), Pick.FRandRange(-1., 1.), Pick.FRandRange(-1., 1.)).GetSafeNormal(1.e-6, Up);
                if (I % 3 == 0)
                    N = (N - V(.3, .55, .5).GetSafeNormal() * ((N | V(.3, .55, .5).GetSafeNormal()) * .88)).GetSafeNormal(1.e-6, Up);
                const double Bright = FMath::Pow(Pick.FRand(), 3.2), Size = 34. + 92. * Bright;
                const V Wide = (N ^ V(.1, .2, 1.)).GetSafeNormal(1.e-6, Side), High = N ^ Wide;
                Sky.Lights.Glow(N * 39000., Wide * Size, High * Size, Finish(I % 7 ? 0xd7e5ff : I % 2 ? 0xffd9b0 : 0x9fc0ff, 1., 0., .5 + 3.2 * Bright));
            }
            for (int I = 0; I < 70; ++I)
            {
                const V Pole = V(.3, .55, .5).GetSafeNormal();
                V N = V(Pick.FRandRange(-1., 1.), Pick.FRandRange(-1., 1.), Pick.FRandRange(-1., 1.)).GetSafeNormal(1.e-6, Up);
                N = (N - Pole * (N | Pole)).GetSafeNormal(1.e-6, Up);
                const V High = Pole, Wide = N ^ Pole;
                Sky.Lights.Glow(N * 39500. + Pole * Pick.FRandRange(-2600., 2600.), Wide * Pick.FRandRange(4000., 8000.), High * Pick.FRandRange(1500., 3600.),
                                Finish(I % 3 ? 0x5d7fc4 : 0x8a78c0, 1., 0., Pick.FRandRange(.04, .1)));
            }
            return;
        }
        // The sun itself, on the ridge line.
        const V Eye = Toward * 38500. + Up * (Hour == Sunrise ? 2350. : 3050.);
        const double Warm = Hour == Sunrise ? 1.15 : .9;
        Sky.Lights.Glow(Eye, Across * 15000., Up * 6400., Finish(K.Near, 1., 0., .34 * Warm));
        Sky.Lights.Glow(Eye, Across * 5200., Up * 4200., Finish(K.Core, 1., 0., .5 * Warm));
        Sky.Lights.Glow(Eye, Across * 1500., Up * 1500., Finish(0xfff2cc, 1., 0., 2.6 * Warm));
    }

    void Air(FRandomStream Pick)
    {
        // Morning mist lies on the valley floor, in layers.
        for (int I = 0; I < 64; ++I)
        {
            const double X = Pick.FRandRange(6500., 13000.), Y = Pick.FRandRange(-9000., 9000.);
            Mist.Glow(Floor(X, Y, Pick.FRandRange(60., 420.)), Side * Pick.FRandRange(1500., 4200.), Up * Pick.FRandRange(200., 460.),
                      Finish(I % 3 ? 0xffcfa4 : 0xe9c0c6, 1., 0., Pick.FRandRange(.025, .06)));
        }
        // A ring of light over the grass when the hero has taken it in.
        const Finish Gold(0xffb45a, 1., 0., .3);
        constexpr int Around = 96, Out = 40;
        auto At = [](int I, int J) {
            const double A = I * Tau / Around, D = 40. + 34. * J;
            return Floor(Post.X + cos(A) * D, sin(A) * D, 13.);
        };
        for (int J = 0; J < Out; ++J)
            for (int I = 0; I < Around; ++I)
                Wave.Shell(At(I, J), At(I + 1, J), At(I, J + 1), At(I + 1, J + 1), .4 + .34 * J, .74 + .34 * J, Gold.Shade(1. - .8 * J / Out));
    }

    void Music()
    {
        if (Brief)
        {
            NextPrestigeScore(Sound, Length() + 1.6, (Take - Break - .3) / Haste, Over, Rank);
            return;
        }
        PrestigeCues Cue{{}, Kneel, Lay, Pile, Night, Wake, Break, Take, Face, Dawn};
        Actor Was, Now;
        for (double T = 0.; T < Rest + 3.; T += .005)
        {
            Tread(T, Now);
            if (T > 0. && Now.Walk > .02 && FMath::FloorToInt(Now.Steps * 2.) > FMath::FloorToInt(Was.Steps * 2.) && FMath::Abs(Now.Steps - Was.Steps) < .1)
                Cue.Steps.Add(T);
            Was = Now;
        }
        FirstPrestigeScore(Sound, Rest + 3.6, Cue);
    }

    void Draft() override
    {
        const TFunction<void()> Work[] = {[this] { Music(); },
                                          [this] { Ground(FRandomStream(911)); },
                                          [this] { Stones(FRandomStream(912)); },
                                          [this] { Belongings(FRandomStream(913)); },
                                          [this] { if (!Brief) Overhead(Dusk, FRandomStream(914)); },
                                          [this] { Overhead(Dark, FRandomStream(915)); },
                                          [this] { Overhead(Sunrise, FRandomStream(916)); },
                                          [this] { Air(FRandomStream(917)); }};
        ParallelFor(UE_ARRAY_COUNT(Work), [&](int I) { Work[I](); }, EParallelForFlags::Unbalanced);
    }

    void Raise(Cinema::Set &Stage) override
    {
        using EPaint = Cinema::Set::EPaint;
        const auto Here = FTransform::Identity;
        Stage.Put(Earth, EPaint::Living, true, Here);
        Stage.Put(Grass, EPaint::Living, false, Here);
        Stage.Put(Rock, EPaint::Solid, true, Here);
        Stage.Put(Cold, EPaint::Solid, false, Here);
        Forest = Stage.Put(Trees, EPaint::Living, false, Here);
        for (int I = 0; I < Hours; ++I)
        {
            Domes[I] = Stage.Put(Skies[I].Dome, EPaint::Solid, false, Here);
            Lands[I] = Stage.Put(Skies[I].Country, EPaint::Solid, false, Here);
            Glows[I] = Stage.Put(Skies[I].Lights, EPaint::Glow, false, Here);
        }
        Sea = Stage.Put(Mist, EPaint::Glow, false, Here);
        for (int I = 0; I < 5; ++I)
            MarkLight[I] = Stage.Skin(Stage.Put(Lit[I], EPaint::Trail, false, Here));
        for (auto &Item : Props)
        {
            Item->Part = Stage.Put(Item->Shape, EPaint::Vision, true, Here);
            Item->Skin = Stage.Skin(Item->Part);
            Item->Skin->SetScalarParameterValue(TEXT("Detail"), 4.f);
        }
        Mesh Blank(false);
        Streams = Stage.Put(Blank, EPaint::Trail, false, Here);
        StreamLight = Stage.Skin(Streams);
        StreamLight->SetScalarParameterValue(TEXT("Reach"), 1000.f);
        WaveLight = Stage.Skin(Stage.Put(Wave, EPaint::Trail, false, Here));
        Embers = Stage.Put(Blank, EPaint::Glow, false, Here);
        PileLamp = Stage.Lamp(V(6., 0., 118.), 900., FLinearColor(1.f, .56f, .2f), true);
        HeartLamp = Stage.Lamp(V(-90., 0., 150.), 420., FLinearColor(1.f, .62f, .28f), false);
        MarkLamp = Stage.Lamp(V(80., -130., 260.), 380., FLinearColor(1.f, .6f, .24f), false);
        for (auto &Wisp : Wisps)
            Wisp = Stage.Lamp(Post, 520., FLinearColor(1.f, .6f, .24f), false);
    }

    // The middle of the chest, wherever the hero has risen to.
    static V Heart(double T)
    {
        const double Standing = Ease(T, Break + 1.3, Break + 2.9);
        return Post + V(17., 0., FMath::Lerp(112., 164., Standing));
    }
    // One grain of light on its way from the gear into the hero. It leaves its
    // place, circles, and comes home.
    static V Flight(V From, double U, double Wild, const V &Home)
    {
        const V Off = From - Post;
        const double Start = FMath::Atan2(Off.Y, Off.X), Radius = Off.Size2D();
        const double Turn = (1.15 + .5 * Wild) * Tau * FMath::Pow(U, 1.35);
        const double Wide = Radius * FMath::Square(1. - U) + (52. + 62. * Wild) * sin(UE_DOUBLE_PI * FMath::Pow(U, .8)) * (1. - .55 * U);
        const V Axis = FMath::Lerp(Post, V(Home.X, Home.Y, 0.), Ease(U, .55, 1.));
        const double High = FMath::Lerp(From.Z, Home.Z, Ease(U, 0., 1.)) + (40. + 95. * Wild) * FMath::Pow(sin(UE_DOUBLE_PI * U), 1.4);
        return V(Axis.X + cos(Start + Turn) * Wide, Axis.Y + sin(Start + Turn) * Wide, High);
    }
    double Melt(double T) const
    {
        return FMath::Lerp(HighestProp + 48., -35., FMath::Pow(FMath::Clamp((T - Break) / 2.7, 0., 1.), 1.25));
    }

    void Sparks(double T, const Shot &Out)
    {
        Mesh M(false), Lines(false);
        const V Sight = (Out.Camera.Target - Out.Camera.Eye).GetSafeNormal();
        const V Wide = (Up ^ Sight).GetSafeNormal(), Tall = Sight ^ Wide;
        auto Mote = [&](V P, double Size, uint32 Dye, double Glow) {
            if (Glow > .01 && ((P - Out.Camera.Eye) | Sight) > 25.)
                M.Glow(P, Wide * Size, Tall * Size, Finish(Dye, 1., 0., Glow));
        };
        FRandomStream Pick(77);
        const V Home = Heart(T);
        if (T > Wake - .5 && T < Dawn)
            for (int I = 0; I < Perches.Num(); ++I)
            {
                const V From = Perches[I];
                const double Mark = Pick.FRand(), Wild = Pick.FRand(), Fast = Pick.FRandRange(.8, 1.25), A = Pick.FRandRange(0., Tau);
                // The first few leave early, one by one.
                const double Edge = Break + 2.7 * FMath::Pow(FMath::Clamp((HighestProp + 48. - From.Z) / (HighestProp + 83.), 0., 1.), .8);
                const double Born = I % 60 == 0 ? Wake - .4 + 1.7 * Mark : Edge - .25 + .6 * Mark;
                const bool Early = I % 60 == 0;
                const double Life = Early ? 3.4 * Fast : 1.5 * Fast + .35, U = (T - Born) / Life;
                if (U <= 0. || U >= 1.)
                    continue;
                const uint32 Dye = I % 4 ? 0xffab42 : 0xffe4a6;
                if (Early)
                {
                    const V P = From + V(16. * sin(U * 7. + A), 16. * cos(U * 6. + A), 170. * U);
                    Mote(P, 1.7 * (1. - .5 * U), I % 120 ? 0xff8a26 : 0xffc05a, 1.25 * sin(UE_DOUBLE_PI * FMath::Sqrt(U)) * (.8 + .2 * sin(T * 9. + A)));
                    continue;
                }
                if (I % 6 == 5)
                {
                    // Some are let go. They climb until they are stars.
                    const V P = From + V(26. * sin(U * 5. + A), 26. * cos(U * 4. + A), 420. * U * (.6 + U));
                    Mote(P, 1.5 * (1. - .6 * U), Dye, 2.4 * sin(UE_DOUBLE_PI * FMath::Sqrt(U)));
                    continue;
                }
                const V P = Flight(From, U, Wild, Home), Q = Flight(From, FMath::Max(0., U - .03), Wild, Home);
                const double Bright = 2.6 * FMath::SmoothStep(0., .12, U) * (1. - .45 * U);
                const V Along = P - Q;
                const V Flat2 = Along - Sight * (Along | Sight);
                const double Size = (.55 + 1.15 * Mark * Mark) * (1. - .3 * U);
                if (((P - Out.Camera.Eye) | Sight) > 25.)
                {
                    // Longer when it is faster, as an eye or a lens sees it.
                    const V Dir = Flat2.GetSafeNormal(1.e-6, Wide), Thin = Dir ^ Sight;
                    M.Glow(P - Flat2 * .5, Dir * FMath::Max(Size, Flat2.Size() * .55), Thin * Size, Finish(Dye, 1., 0., Bright));
                }
            }
        // Ribbons of light that carry the most of it.
        for (int I = 0; I < 11 && Perches.Num(); ++I)
        {
            const V From = Perches[(I * 97 + 13) % Perches.Num()];
            const double Born = Break + .35 + .21 * I, Life = 2.05, Head = (T - Born) / Life;
            if (Head <= 0. || Head >= 1.4 || T > Dawn)
                continue;
            const double Wild = .5 + .5 * sin(I * 2.7);
            V Last, LastSide, Lean = Up;
            constexpr int Steps = 40;
            for (int K = 0; K <= Steps; ++K)
            {
                const double Back = K / double(Steps), U = FMath::Clamp(Head - .4 * Back, 0., 1.);
                const V P = Flight(From, U, Wild, Home);
                const V Q = Flight(From, FMath::Min(1., U + .01), Wild, Home);
                Lean = ((Q - P) ^ (P - Out.Camera.Eye)).GetSafeNormal(1.e-6, Lean);
                const V Edge = Lean * ((1.5 * FMath::Pow(1. - Back, .7) + .15) * FMath::Min(1., .08 + 11. * Back));
                if (K && !(P - Last).IsNearlyZero(.01))
                {
                    const double Body = (1. - Back) * (Head > 1. ? 1. - (Head - 1.) / .4 : 1.) * FMath::SmoothStep(0., .1, U);
                    Lines.Ribbon(Last, P, LastSide, Edge, 0., 0., Finish(0xffd48a, 1., 0., 2.6 * Body));
                    Lines.Ribbon(Last, P, LastSide * 6., Edge * 6., 0., 0., Finish(0xff8f2c, 1., 0., .22 * Body));
                }
                Last = P;
                LastSide = Edge;
            }
        }
        // The hero holds it. It burns down to a small steady light, and stays.
        const double Held = Ease(T, Break + 1.6, Take), Flash = Swell(T, Take - .3, Take, Take + .1, Take + 1.5);
        const V Glint = Home - Sight * 34.;
        if (T < Dawn)
        {
            // Many soft layers. One bright one burns out to a flat disc.
            Mote(Glint, 5. + 3. * Flash, 0xffeec4, .75 * Held + .35 * Flash);
            Mote(Glint, 13. + 12. * Flash, 0xffcf86, .28 * Held + .34 * Flash);
            Mote(Glint, 32. + 44. * Flash, 0xffa040, .16 * Held + .36 * Flash);
            Mote(Home, 150., 0xff8a2a, .1 * Held + .32 * Flash);
        }
        // Dust and seeds in the low sun, and nothing at all at night.
        const double Day = T < Pile ? 1. : T > Dawn ? 1. : 0.;
        for (int I = 0; I < 90 && Day > 0.; ++I)
        {
            const V P(Pick.FRandRange(-420., 700.), Pick.FRandRange(-330., 420.), Pick.FRandRange(10., 250.));
            const double A = Pick.FRandRange(0., Tau);
            Mote(P + V(60. * sin(.5 * T + A), 42. * sin(.37 * T + 2. * A), 18. * sin(.8 * T + 3. * A)), 1.1 + .5 * sin(I), 0xffdca0, .7 * (.5 + .5 * sin(1.6 * T + A)));
        }
        M.Apply(Embers, Embers->GetMaterial(0));
        Lines.Apply(Streams, Streams->GetMaterial(0));
        StreamLight->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
    }

    static void Tread(double T, Actor &Hero)
    {
        constexpr double Pace = 131.;
        if (T < Dawn)
        {
            const double Arrive = 4.6, Brake = 1., Yet = FMath::Max(0., Arrive - T);
            const double Gone = Yet >= Brake ? Pace * (Yet - Brake * .5) : Pace * Yet * Yet / Brake * .5;
            Hero.Feet = Floor(Post.X - Gone, 0.);
            Hero.Steps = 100. - Gone / Actor::StepLength;
            Hero.Walk = Ease(Yet, 0., Brake * .8);
            Hero.Heading = 0.;
            return;
        }
        // Along the road, measured on the ground.
        const double Far = 116. * (T - Dawn);
        double X = 34., Left = Far;
        while (Left > 0.)
        {
            const double Step = FMath::Min(Left, 6.), Slope = (RoadAt(X + 3.) - RoadAt(X - 3.)) / 6.;
            X += Step / FMath::Sqrt(1. + Slope * Slope);
            Left -= Step;
        }
        Hero.Feet = Floor(X, RoadAt(X));
        Hero.Heading = FMath::RadiansToDegrees(FMath::Atan((RoadAt(X + 30.) - RoadAt(X - 10.)) / 40.));
        Hero.Steps = Far / Actor::StepLength + .2;
        Hero.Walk = 1.;
    }

    void Play(double Now, Shot &Out) override
    {
        const double T = Now < 0. ? .5 : Story(Now);
        Actor &Hero = Out.Hero;
        Lens &Cam = Out.Camera;
        Mood &Light = Out.Light;
        const double Sway = .8 * sin(T * .9) + .5 * sin(T * 1.7);
        Tread(T, Hero);
        Hero.Gear = T < Pile ? &Before : &After;
        const double Rise = Ease(T, Break + 1.3, Break + 2.9);
        const double Melting = Swell(T, Break - .2, Break + 1.1, Take - .3, Take + 1.2);
        const double Flash = T > Take - .3 ? Ease(T, Take - .3, Take) * exp(-FMath::Max(0., T - Take) * 1.9) : 0.;
        EHour Hour = Dusk;

        if (T >= Kneel && T < Dawn)
        {
            Hero.Kneel = Ease(T, Kneel, Kneel + 1.5) * (1. - Rise);
            Hero.Gather = .4 * Ease(T, Kneel, Kneel + 1.);
            // Bring the weapon across, hold it over the stone, and let it down.
            const double Across = Ease(T, Kneel + .7, Kneel + 2.1), Down = Ease(T, Lay - .95, Lay), Let = Ease(T, Lay + .5, Lay + 1.4);
            if (T < Pile)
            {
                Hero.Give = Across * (1. - Let);
                Hero.Steel = Flat;
                Hero.Hilt = Hilt + V(-9., 0., 30.) * (1. - Down) + V(-6., 0., 10. * Let);
                Hero.Reach = Ease(T, Kneel + 1.2, Kneel + 2.3) * (1. - Let);
                Hero.Palm = Hero.Hilt + V(-2., -72., Down > .97 ? 9. : FMath::Lerp(-7., 9., Ease(Down, .6, 1.)));
                Hero.Bare = T >= Lay;
                Hero.Stow = Hero.Bare ? 1. : 0.;
                Hero.Lean = 15. * Ease(T, Kneel + .4, Kneel + 1.8) + 5. * Down;
                Hero.Nod = 12. * Across;
            }
            else
            {
                Hero.Bare = T < Face || !After.Weapon.Worn();
                Hero.Stow = 1.;
                const double Away = Ease(T, Pile + 1.5, Pile + 2.5);
                if (T < Night)
                {
                    Hero.Reach = 1. - Away;
                    Hero.Palm = Crown + V(4. - 22. * Away, 12. * Away, -5. + 13. * Away);
                    Hero.Lean = (Before.Body == Meadow::Figure::Aspen ? 34. : 21.) * (1. - Away) + 12. * Away;
                    Hero.Look = -20. * (1. - Away);
                    Hero.Nod = 15.;
                }
                else
                {
                    const double Seen = Ease(T, Wake + .1, Wake + 1.2);
                    Hero.Lean = FMath::Lerp(17., 6., Seen) * (1. - Rise);
                    Hero.Nod = FMath::Lerp(25., 4., Seen) - 13. * Ease(T, Break + 1.4, Take) + 9. * Ease(T, Take + .3, Take + 1.4);
                    Hero.Look = -7. * Seen * (1. - Rise);
                    Hero.Gather = .4 * (1. - Rise) + .55 * Rise;
                }
            }
        }
        else if (T >= Dawn)
        {
            Hero.Bare = !After.Weapon.Worn();
            Hero.Stow = Hero.Bare ? 1. : 0.;
            Hero.Nod = -4.;
            Hero.Look = 6. * sin((T - Dawn) * .5);
        }
        else
        {
            Hero.Nod = 3.;
        }

        if (T < Kneel - .2)
        {
            Out.Cut = 1;
            const double S = T / Kneel;
            Cam.Eye = V(262. - 34. * S, 196. - 30. * S, 74. + 22. * S + Sway * .5);
            Cam.Target = FMath::Lerp(V(-330., 20., 138.), V(-210., -10., 170.), Ease(S, 0., .95));
            Cam.View = 50.;
            Cam.Focus = FMath::Lerp(760., 370., S);
            Cam.Stop = 4.;
        }
        else if (T < Pile)
        {
            Out.Cut = 2;
            const double S = Ease(T, Kneel - .2, Pile);
            Cam.Eye = V(196. - 34. * S, 118. - 40. * S, 124. - 2. * S + Sway * .3);
            Cam.Target = V(-92., 0., 156. - 30. * Ease(T, Kneel, Kneel + 1.6));
            Cam.View = 56.;
            Cam.Focus = FMath::Lerp(280., 215., S);
            Cam.Stop = 4.5;
        }
        else if (T < Night)
        {
            Out.Cut = 3;
            const double S = (T - Pile) / (Night - Pile);
            Cam.Eye = FMath::Lerp(V(44., 252., 122.), V(-14., 226., 114.), Ease(S, -.1, 1.05)) + V(0., 0., Sway * .2);
            Cam.Target = FMath::Lerp(V(-26., 0., 92.), V(-30., -16., 98.), Ease(S, -.1, 1.05));
            // Keep the face in the picture. Rowan is broader and taller.
            const bool Broad = Before.Body == Meadow::Figure::Rowan;
            Cam.Target.Z += Broad ? 24. : 9.;
            Cam.Eye.Y += Broad ? 26. : 4.;
            Cam.View = Broad ? 52. : 50.;
            Cam.Stop = 4.;
        }
        else if (T < Break)
        {
            Out.Cut = 4;
            Hour = Dark;
            const double S = (T - Night) / (Break - Night);
            Cam.Eye = V(246. - 34. * S, 118. - 20. * S, 44. + 6. * S);
            Cam.Target = V(-84., -8., 132. - 8. * S);
            Cam.View = 54.;
            Cam.Focus = 350.;
            Cam.Stop = 5.;
        }
        else if (T < Face)
        {
            Out.Cut = 5;
            Hour = Dark;
            const double S = (T - Break) / (Face - Break), A = FMath::DegreesToRadians(FMath::Lerp(110., 133., Ease(S, 0., 1.)) + (Brief ? 8. * sin(Rank * 2.4) : 0.));
            const double Far = FMath::Lerp(420., 520., S);
            Cam.Eye = V(-50. + cos(A) * Far, sin(A) * Far, 92. + 34. * S + Sway * .4);
            Cam.Target = V(-22., -26., 128. + 38. * Ease(S, .1, .75));
            Cam.View = 54.;
            Cam.Stop = 7.;
        }
        else if (T < Dawn)
        {
            Out.Cut = 6;
            Hour = Dark;
            const double S = (T - Face) / (Dawn - Face);
            Cam.Eye = V(22. - 16. * S, -64. + 12. * S, 206. + 4. * S);
            Cam.Target = V(-112., 0., 211. + 2. * S);
            // The same look into the eyes of a shorter hero.
            const double Lower = Meadow::Build(Before.Body).Skull.Z - Meadow::Build(Meadow::Figure::Rowan).Skull.Z;
            Cam.Eye.Z += Lower;
            Cam.Target.Z += Lower;
            Cam.View = 36.;
            Cam.Stop = 3.2;
        }
        else
        {
            Out.Cut = 7;
            Hour = Sunrise;
            const double S = Ease(T, Dawn - 1., Rest + 4.);
            Cam.Eye = V(-262. - 90. * S, -34. - 20. * S, 150. + 100. * S + Sway * .4);
            Cam.Target = Cam.Eye + 1000. * V(1., FMath::Lerp(.08, .33, Ease(T, Dawn + .2, Dawn + 3.6)), FMath::Lerp(-.03, -.1, S));
            Cam.View = 52.;
            Cam.Focus = 700.;
            Cam.Stop = 11.;
        }

        Light.Shadows = 2600.;
        if (Hour == Dusk)
        {
            // The last sun comes from behind the hero and goes while they kneel.
            const double Late = Ease(T, Kneel, Night);
            Light.SunYaw = -9.;
            Light.SunPitch = -8.5 + 3.5 * Late;
            Light.Sun = 6.6 + 1.6 * Ease(T, Pile - .1, Pile) - 7. * Ease(T, Pile + 1.2, Night);
            Light.SunTint = FMath::Lerp(FLinearColor(1.f, .5f, .2f), FLinearColor(1.f, .3f, .14f), float(Late));
            Light.Sky = 1.15 + .75 * Ease(T, Pile - .1, Pile) - .7 * Ease(T, Pile + 1.4, Night);
            Light.Air = FLinearColor(.5f, .24f, .2f);
            Light.Veil = 2600.;
            Light.Haze = .36;
            Light.Face = .9;
            Light.Rim = 3.;
            Light.RimTint = FLinearColor(1.f, .55f, .3f);
            Light.Fill = 1.1;
            Light.Bloom = .5;
        }
        else if (Hour == Dark)
        {
            // The moon stands to the left. Then the only light is their own.
            Light.SunYaw = 62.;
            Light.SunPitch = -34.;
            Light.Sun = 2.1 - 1.1 * Melting;
            Light.SunTint = FLinearColor(.42f, .6f, 1.f);
            Light.Sky = 1.5;
            Light.Air = FLinearColor(.03f, .055f, .12f);
            Light.Veil = 2200.;
            Light.Haze = .3;
            Light.Face = .28;
            Light.Rim = 1.5;
            Light.RimTint = FLinearColor(.5f, .7f, 1.f);
            Light.Fill = .5;
            Light.Bloom = .5 + .35 * Melting + .5 * Flash;
        }
        else
        {
            Light.SunYaw = 189.;
            Light.SunPitch = -9. - 3. * Ease(T, Dawn, Rest);
            Light.Sun = 7.6;
            Light.SunTint = FLinearColor(1.f, .7f, .4f);
            Light.Sky = 1.1;
            Light.Air = FLinearColor(.62f, .36f, .24f);
            Light.Veil = 5200.;
            Light.Density = .05;
            Light.Haze = .17;
            Light.Face = .9;
            Light.Rim = 4.;
            Light.RimTint = FLinearColor(1.f, .8f, .52f);
            Light.Fill = 1.2;
            Light.Shadows = 5200.;
            Light.Bloom = .62;
        }
        Out.Sky = 1 + Hour;
        // Hours pass in the dark between two pictures.
        const double Start = Brief ? 0. : .9;
        Out.Dark = FMath::Max3(Now < 0. ? 0. : 1. - Ease(Now, 0., FMath::Max(.25, Start)), Swell(T, Night - .3, Night - .02, Night + .12, Night + .9),
                               Brief ? Swell(Now, Over - .2, Over - .02, Over + .02, Over + .3) : Swell(T, Dawn - .25, Dawn - .02, Dawn + .1, Dawn + .8));

        for (int I = 0; I < Hours; ++I)
            for (auto *Part : {Domes[I], Lands[I], Glows[I]})
                Part->SetVisibility(I == Hour);
        // The stars run while the hero keeps still, then stand.
        const double Wheel = 34. * (1. - FMath::Pow(1. - FMath::Clamp((T - Night) / (Wake + .4 - Night), 0., 1.), 2.2)) + .4 * (T - Night);
        Glows[Dark]->SetWorldRotation(FQuat(V(-.55, .2, .8).GetSafeNormal(), FMath::DegreesToRadians(Wheel)));
        Sea->SetVisibility(Hour == Sunrise);
        Forest->SetVisibility(Hour != Dark || Out.Cut == 5);
        const double Edge = T < Break ? 1000. : Melt(T);
        for (auto &Item : Props)
        {
            Item->Part->SetVisibility(T >= Item->From && T < (Item->Kept ? Face : Break + 3.));
            Item->Skin->SetScalarParameterValue(TEXT("Height"), Item->Kept ? 1000. : Edge);
            Item->Skin->SetScalarParameterValue(TEXT("Dream"), Item->Kept ? 0. : .75 * Ease(T, Break - .7, Break + 1.) + .05 * Ease(T, Wake, Break - .7));
            Item->Skin->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
        }
        Sparks(T, Out);
        // Marks of the ranks before this one are already lit. Now one more is.
        const int Fifth = (Rank - 1) % 5;
        for (int I = 0; I < 5; ++I)
        {
            const double Lately = Ease(T, Take + .05, Take + 1.1), Power = I < Fifth ? .8 + .5 * Flash : I == Fifth ? Lately * (1.5 + 1.6 * Flash) : 0.;
            MarkLight[I]->SetScalarParameterValue(TEXT("Reach"), I < Fifth ? 1000.f : float(3.4 * Lately));
            MarkLight[I]->SetScalarParameterValue(TEXT("Power"), Power);
            MarkLight[I]->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
        }
        WaveLight->SetScalarParameterValue(TEXT("Reach"), T < Take ? 0. : 11.5 * (1. - exp(-(T - Take) * 1.5)));
        WaveLight->SetScalarParameterValue(TEXT("Power"), T < Take || T > Dawn ? 0. : .24 * exp(-(T - Take) * 1.1)); // A ring, with little behind it.
        WaveLight->SetScalarParameterValue(TEXT("BreezeSeconds"), T);

        const double Flicker = 1. + .08 * sin(T * 11.) + .06 * sin(T * 17.3);
        const double Glowing = Ease(T, Break - .8, Break + .9) * (1. - Ease(T, Break + 1.9, Break + 3.1)) + .06 * Swell(T, Wake, Wake + .8, Break - .8, Break);
        PileLamp->SetIntensity(34000. * Glowing * Flicker);
        const V Home = Heart(T);
        HeartLamp->SetWorldLocation(District + Home + V(34., -12., 4.));
        HeartLamp->SetIntensity(T > Dawn ? 0. : (T > Face ? 3000. : 5200.) * Ease(T, Break + 1.8, Take) * (1. - .55 * Ease(T, Take, Dawn)) + (T > Face ? 9000. : 42000.) * Flash);
        const V Stone(74., -128., 146. + 58. * Fifth);
        MarkLamp->SetWorldLocation(District + Stone);
        MarkLamp->SetIntensity(3800. * Ease(T, Take + .1, Take + 1.) * (Hour == Sunrise ? .35 : 1.));
        for (int I = 0; I < 2; ++I)
        {
            const double A = T * 3.4 + I * UE_DOUBLE_PI;
            Wisps[I]->SetWorldLocation(District + Post + V(cos(A) * 105., sin(A) * 105., 120. + 60. * sin(T * 1.3 + I)));
            Wisps[I]->SetIntensity(9000. * Swell(T, Break + .7, Break + 1.6, Take - .4, Take + .1));
        }
    }
};
} // namespace

static const Billing FirstPrestigeBilling(TEXT("FirstPrestige"), TEXT("The first prestige"), TEXT("The road ends at an old stone."),
                                          []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<Prestige, ESPMode::ThreadSafe>(false); });
static const Billing NextPrestigeBilling(TEXT("NextPrestige"), TEXT("A later prestige"), TEXT("The stone is waiting."),
                                         []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<Prestige, ESPMode::ThreadSafe>(true); });
} // namespace Cinema

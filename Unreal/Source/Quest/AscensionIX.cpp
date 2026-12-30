#include "AscensionSet.h"
#include "Async/ParallelFor.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "QuestTerrainArt.h"
#include "Scenery.h"

// The ninth Ascension. The moon lies in the lake and lights the world from
// below. The stars gather into a giant with the hero's own helmet, shoulders
// and weapon. It strikes once, then kneels, and leaves itself in the wings.
//
// Every star has three homes: a place in the sky, one on the giant and one on
// a feather. A star only ever moves between them. None is dimmed or added.
// The hero walks east (+X). The giant stands there and moves like a mirror.
namespace Cinema
{
void StarGiantScore(TArray<int16> &Out, const Script &Lines, double Seconds, TConstArrayView<double> Steps);

namespace StarGiant
{
using namespace Ascent;
using Meadow::Terra::Blend;

constexpr double Halt = 2.55, Gather = 3.8, Draw = 6.6, Side = 8.2, Pace = 8.6, Test = 9.6, Under = 11.6;
constexpr double Blow = 11.9, Knee = 13.55, Low = 15.2, Bind = 16.2, Rise = 17.9, Haul = 18.2, Turned = 19.85;
constexpr double Quiet = 20.8, Homage = 22.1, Answer = 24.6, Pour = 25.4, Rest = 30.;
constexpr double Lag = .5;            // How far the giant is behind the hero.
constexpr double Lagoon = 1400.;      // The part of the lake that a blow can move.
constexpr double FarStars = 31000.;
constexpr double Trench = -225.;      // Where the turned blade goes down, beside the hero.
constexpr double Submerged = 620.;    // The wings wait below the water before they are hauled up.
const V MoonInLake(2500., 1100., 0.);
const V StoneGiant(7600., -3000., 0.);
constexpr double Farther = .64;        // It stands far out in the lake and looks east. The hero looks north.

// The pose stops at the blow, creeps on and then catches up. The clock of the
// game and the sound go on. See Unreal/MOTION.md, C2.
double Held(double T, double At, double Hold, double Back)
{
    constexpr double Creep = .06;
    const double X = T - At, From = At + Creep * Hold;
    if (X <= 0. || X >= Hold + Back)
        return T;
    return X < Hold ? At + Creep * X : FMath::Lerp(From, At + Hold + Back, (X - Hold) / Back);
}

enum EJoint
{
    Head, Chest, PadR, PadL, UpperR, LowerR, UpperL, LowerL, ThighR, ShinR, ThighL, ShinL, Steel, Joints
};

struct Star
{
    V Sky = V::UpVector;        // A direction.
    int Joint = INDEX_NONE;     // On the giant, or nowhere on it.
    V Local = V::ZeroVector;
    int Plume = 0, Fan = 0, Bead = 0; // On the wings.
    V Nudge = V::ZeroVector;
    double Size = 1., Wait = 0., Fall = 0.;
    double Along = 0., Edge = 0.; // On the blade that comes down.
};
// Two stars of the giant with a thin line between them.
struct Link
{
    int A, B;
};

struct AscensionIX final : Climb
{
    Mesh Sky{false}, Shore{false}, Lake{false}, Gold{false}, Statue{false}, Islet{false}, Pines[3] = {Mesh(false), Mesh(false), Mesh(false)};
    TArray<Finish> WaterDye;
    Wing Wings[8];
    TArray<Star> Stars;
    TArray<Link> Links;
    TArray<double> Steps;
    V SteelAxis = V::UpVector, Tip = V::UpVector;
    double Crown = 236., Broadness = 9.;
    UProceduralMeshComponent *Pool = nullptr, *Points = nullptr, *Strokes = nullptr, *Spray = nullptr, *Rope = nullptr;
    UProceduralMeshComponent *IsletPart = nullptr, *PineParts[3] = {};
    UMaterialInterface *Paint = nullptr;
    UPointLightComponent *Deep[4] = {}, *Edges[2] = {}, *Pinions[2] = {};

    AscensionIX() : Climb(9, {{TEXT("Gather"), Gather}, {TEXT("Side"), Side}, {TEXT("Test"), Test}, {TEXT("Blow"), Blow}, {TEXT("Knee"), Knee}, {TEXT("Bind"), Bind},
                              {TEXT("Haul"), Haul}, {TEXT("Turned"), Turned}, {TEXT("Quiet"), Quiet}, {TEXT("Homage"), Homage}, {TEXT("Pour"), Pour}, {TEXT("Rest"), Rest}},
                          {{21.6, 24.8, TEXT("Now the sky knows you.")}}, Rest, 26.4)
    {
    }
    void Cast(const Role &Who) override
    {
        Climb::Cast(Who);
        SteelAxis = Worn.Weapon.Is(TEXT("Spear")) ? Meadow::LanceAxis.GetSafeNormal() : V::UpVector;
        Tip = Worn.Weapon.Is(TEXT("Spear")) ? Meadow::LanceAxis * Meadow::LanceTip : Up * Worn.Weapon.BladeEnd();
    }
    const Meadow::Physique &Body() const { return *Build; }
    static FQuat ToScene() { return FRotator(0., -90., 0.).Quaternion(); }

    // ---------------------------------------------------------------- the hero

    // How deep the water gives way under the boots.
    static double Bowl(double T)
    {
        if (T < Blow)
            return 0.;
        const double Age = T - Blow, Sprung = 1. - exp(-Age * 6.5) * cos(Age * 9.);
        return 122. * Sprung * (1. - Ease(T, Rise + .3, Turned + .5));
    }
    // The weapon turned so that it points along Way, with an edge toward Face.
    FQuat Hold(V Way, V Face) const
    {
        return FRotationMatrix::MakeFromZY(Way.GetSafeNormal(), Face.GetSafeNormal()).ToQuat() *
               FQuat::FindBetweenNormals(SteelAxis, V::UpVector);
    }
    double Overhead() const { return Body().SwordArm.Z + 77. * Body().Reach; }
    // Where on the weapon the blade of stars lands, from the right hand.
    double Meeting() const
    {
        const auto &W = Worn.Weapon;
        return (W.Is(TEXT("Dagger")) ? 32. : W.Is(TEXT("Axe")) || W.Is(TEXT("Mace")) ? 38. : 41.) * FMath::Lerp(1., Body().Reach, .5);
    }

    struct Key
    {
        double At;
        V Hand;
        FQuat Turn;
    };
    // The right hand measured from the middle of the body, and the weapon.
    void Handle(double T, V &Hand, FQuat &Turn) const
    {
        const double Arm = Body().Reach, Top = Overhead(), Fold = FMath::Min(Crown + 9., Top - 14. * Arm);
        const double Wide = 36. * Arm;
        const FQuat Guard = Hold(V(.5, -.2, .84), V(.84, 0., -.5)), Cross = Hold(V(.04, -1., .05), Up);
        const FQuat Slope = Hold(V(.16, -.74, -.65), V(.1, -.64, .76)), Hang = Hold(V(.46, -.42, -.78), V(.8, -.1, .5));
        const Key Keys[] = {
            {7.4, V(43. * Arm, 29., 119.), Guard},
            {Test, V(43. * Arm, 29., 119.), Guard},
            {Test + .3, V(-9. * Arm, 47., Top - 23.), Hold(V(-.5, .4, .77), V(.8, -.2, .56))},
            {Test + .55, V(57. * Arm, -21., 101.), Hold(V(.74, -.64, -.21), V(.2, -.1, -.97))},
            {Test + .9, V(51. * Arm, -27., 97.), Hold(V(.6, -.76, -.24), V(.2, -.1, -.97))},
            {Blow - .4, V(19., Wide, Top), Cross},
            {Knee + .5, V(17., Wide, Top - 4.), Cross},
            {Low, V(13., Wide, Fold), Cross},
            {Rise + 1., V(13., Wide, Fold + 2.), Cross},
            {Turned - .15, V(19., Wide, Top), Cross},
            {Turned + .16, V(33. * Arm, .66 * Wide, Top - 31.), Slope},
            {Quiet - .1, V(41. * Arm, .7 * Wide, 103.), Hang},
            {Answer, V(41. * Arm, .7 * Wide, 101.), Hang},
            {Answer + .8, V(33. * Arm, .9 * Wide, 94.), Hold(V(.36, -.1, -.93), V(.93, 0., .36))}};
        const int Last = UE_ARRAY_COUNT(Keys) - 1;
        int I = 0;
        while (I < Last - 1 && T > Keys[I + 1].At)
            ++I;
        // A blow is fastest where it lands. Everything else comes to rest.
        const double U = FMath::Clamp((T - Keys[I].At) / (Keys[I + 1].At - Keys[I].At), 0., 1.);
        const double Eased = I == 2 ? U * U * (1.6 - .6 * U) : FMath::SmoothStep(0., 1., U);
        Hand = FMath::Lerp(Keys[I].Hand, Keys[I + 1].Hand, Eased);
        // Swing the test cut around the shoulder, so that the elbow stays below it.
        if (I == 2)
            Hand += V(16., 33., -14.) * (4. * Eased * (1. - Eased));
        Turn = FQuat::Slerp(Keys[I].Turn, Keys[I + 1].Turn, Eased);
    }

    // Where the hands and the weapon are, for the pose that the sequence gives.
    void Hands(double Now, Actor &H) const
    {
        const double T = Held(Now, Blow, .2, .3), Arm = Body().Reach;
        const double Air = sin(T * 2.05);
        const double Wind = Swell(T, Test, Test + .3, Test + .36, Test + .6), Cut = Swell(T, Test + .3, Test + .58, 10.5, 11.);
        const double Load = Swell(T, Blow - .02, Blow + .07, Turned - .1, Turned + .2);
        const double Fold = Ease(T, Knee + .55, Low) * (1. - Ease(T, Rise + 1., Turned - .15));
        const double Tremor = Load * (.5 + .8 * Fold) * sin(T * 43.) + .4 * Load * sin(T * 71.);
        const V Pivot = H.Feet + H.Sway - Up * (50. * H.Kneel);
        H.Give = Ease(T, Draw + .3, 7.4) * (1. - Ease(T, 27.1, 27.75));
        V Hand;
        Handle(T, Hand, H.Steel);
        H.Hilt = Pivot + Hand + V(.3, .2, .5) * Tremor;
        H.Right.Fist = Load;

        // The left hand never touches an edge. It holds the wrist of the sword
        // hand, or the shaft, and the rope later ties both to the grip.
        const V Way = H.Steel.RotateVector(SteelAxis);
        const auto &W = Worn.Weapon;
        const bool Shaft = W.Is(TEXT("Axe")) || W.Is(TEXT("Mace")), Spear = W.Is(TEXT("Spear")), Great = W.Is(TEXT("Greatsword"));
        // The guiding hand slides back along the shaft for the wind-up.
        const double Slide = 48. * Swell(T, Test - .3, Test + .15, Test + .42, Test + .85);
        const V Clasp = Spear ? H.Hilt + Way * ((74. - Slide) * Arm)
                        : Shaft ? H.Hilt + Way * (57. * Arm)
                        : Great ? H.Hilt - Way * 25.
                                : H.Hilt + V(-4., 3., -11.) * Arm;
        const V Easy = Pivot + V(12., Ascent::Turned(Body().GuardArm).Y - 11., 98. + 2. * Air);
        const V Balance = Pivot + V(31., Ascent::Turned(Body().GuardArm).Y - 27., 128.) + V(-12. * Wind, 0., 9. * Cut);
        const double Ready = Swell(T, Draw + .5, 7.6, 20.4, 21.5);
        // A long weapon is in both hands from the start.
        const double Two = FMath::Max(Ease(T, 10.75, Blow - .4) * (1. - Ease(T, Quiet - .35, Quiet + .35)), Great || Spear ? Ready : 0.);
        H.Palm = FMath::Lerp(FMath::Lerp(Easy, Balance, Ready), Clasp, Two);
        // Lay the rope back on the shoulder at the end.
        const double Lay = Swell(T, 28.35, 28.85, 29.35, 29.9);
        H.Palm = FMath::Lerp(H.Palm, Pivot + V(19., 13., Body().SwordArm.Z - 7.), Lay);
        H.Reach = FMath::Max3(Ready, Two, Lay);
        H.Wrist = FQuat::Slerp(FRotator(0., -20., 40.).Quaternion(), ToScene().Inverse() * H.Steel, Two).Rotator();
        H.Left.Fist = Two;
        H.Left.Open = .35 * Ready * (1. - Two);
        H.Left.Cradle = .7 * Lay;
    }

    // -------------------------------------------------------------- the figure

    // The joints of the hero, worked out from the pose alone. The game solves
    // the real rig from the same numbers. Around the feet, facing +X.
    void Skeleton(const Actor &H, FTransform (&Out)[Joints]) const
    {
        const auto &B = Body();
        const double Arm = B.Reach, HipHigh = B.LeadKnee.Z * 1.69;
        const V Hips = H.Sway + Up * (HipHigh - 50. * H.Kneel);
        const FQuat Trunk = FRotator(-H.Lean, H.Twist, H.Bank).Quaternion();
        const auto OnTrunk = [&](V Rig) { return Hips + Trunk.RotateVector(Ascent::Turned(Rig) - Up * HipHigh); };
        const auto About = [&](FQuat Turn, V Rig, V Place) {
            const FQuat All = Turn * ToScene();
            return FTransform(All, Place - All.RotateVector(Rig));
        };
        const auto Bone = [](V From, V To) { return FTransform(FQuat::FindBetweenNormals(V::UpVector, (To - From).GetSafeNormal()), From); };
        // Two lengths that meet at an elbow or a knee, bent toward Pole.
        const auto Bend = [](V From, V &To, double A, double C, V Pole) {
            const V Delta = To - From, Along = Delta.GetSafeNormal();
            const double D = FMath::Clamp(Delta.Size(), FMath::Abs(A - C) + 1., A + C - 1.);
            To = From + Along * D;
            const double Foot = (A * A - C * C + D * D) / (2. * D);
            return From + Along * Foot + V::VectorPlaneProject(Pole, Along).GetSafeNormal() * FMath::Sqrt(FMath::Max(0., A * A - Foot * Foot));
        };
        Out[Head] = About(FRotator(-H.Nod - .3 * H.Lean, H.Look + .3 * H.Twist, H.Tip).Quaternion(), B.Skull, OnTrunk(B.Skull));
        Out[Chest] = About(Trunk, B.Ribs, OnTrunk(B.Ribs));

        const FTransform Taken(H.Steel, H.Hilt - H.Feet);
        const bool OnBack = Worn.Weapon.Is(TEXT("Spear")) || Worn.Weapon.Is(TEXT("Greatsword"));
        const FQuat Sling = Trunk * ToScene() *
            FQuat::FindBetweenNormals(SteelAxis, OnBack ? V(.205, -.40, .92).GetSafeNormal() : V(-.1, -.36, -.93).GetSafeNormal());
        const FTransform Slung(Sling, OnTrunk(OnBack ? V(-7., -47., 135.) : V(-42., -6., 114.) * V(Arm, Arm, 1.)));
        const double Free = FMath::Clamp(H.Stow, 0., 1.);
        Out[Steel].Blend(Taken, Slung, FMath::SmoothStep(.1, .8, Free));

        for (const bool Right : {true, false})
        {
            const double S = Right ? 1. : -1.;
            const V Socket = OnTrunk(Right ? B.SwordArm : B.GuardArm) + Up * H.Shrug;
            const V Loose = Socket + Trunk.RotateVector(V(14., 9. * S, -83.) * Arm);
            V Hand = Right ? FMath::Lerp(Loose, H.Hilt - H.Feet, H.Give) : FMath::Lerp(Loose, H.Palm - H.Feet, H.Reach);
            const V Elbow = Bend(Socket, Hand, 48. * Arm, 47. * Arm, V(-.73, .84 * S, -1.));
            Out[Right ? PadR : PadL] = FTransform(Trunk * ToScene(), Socket);
            Out[Right ? UpperR : UpperL] = Bone(Socket, Elbow);
            Out[Right ? LowerR : LowerL] = Bone(Elbow, Hand);

            const auto &Boot = Right ? H.Rear : H.Lead;
            V Ankle = Ascent::Turned(Right ? B.RearAnkle : B.LeadAnkle) + V(Boot.Y, 0., Boot.Z) +
                      (Right ? V(-16., 2., 19.) : V(9., -3., 0.)) * H.Kneel;
            const V Hip = Hips + V(0., 12. * S * Arm, 0.);
            const V Knuckle = Bend(Hip, Ankle, HipHigh - B.LeadKnee.Z + 2., B.LeadKnee.Z - B.LeadAnkle.Z + 2., V(1., .12 * S, .1));
            Out[Right ? ThighR : ThighL] = Bone(Hip, Knuckle);
            Out[Right ? ShinR : ShinL] = Bone(Knuckle, Ankle);
        }
    }

    // It follows the hero half a second late, until its swing doesn't stop.
    void Colossus(double T, Actor &H) const
    {
        const double Free = Test + .3 + Lag;
        const double Then = FMath::Min(T - Lag, T < Quiet ? Test + .3 : Homage);
        H = At(Then);
        Hands(Then, H);
        H.Feet.X = 0.;
        H.Feet.Z = 0.;
        // The hero looks up at it. It looks down.
        H.Nod = 9.;
        H.Look = H.Tip = 0.;
        if (T > Free && T < Quiet)
        {
            // Up on the toes, over the whole sky, and down.
            const double Lift = Ease(T, Free, Free + .72), Fall = FMath::Square(FMath::Clamp((T - 10.92) / (Blow - 10.92), 0., 1.));
            const V Pivot = H.Feet + H.Sway;
            const V High = Pivot + V(-13., 21., Overhead() + 6.), Down = Pivot + V(83. * Body().Reach, -6., 127.);
            H.Hilt = FMath::Lerp(FMath::Lerp(H.Hilt, High, Lift), Down, Fall);
            H.Steel = FQuat::Slerp(FQuat::Slerp(H.Steel, Hold(V(-.55, 0., .84), V(.84, 0., .55)), Lift),
                                   Hold(V(.97, 0., -.24), V(-.24, 0., -.97)), Fall);
            H.Palm = H.Hilt - H.Steel.RotateVector(SteelAxis) * 19.;
            H.Reach = Lift;
            H.Lean += -14. * Lift + 47. * Fall;
            H.Nod += 13. * Fall;
        }
        if (T >= Quiet)
        {
            // Stand and breathe. Lower the weapon. Then do what the hero does not.
            const double Lower = Ease(T, Homage, Homage + .9), Down = Ease(T, Homage + .6, 24.), Bowed = Ease(T, 23.4, 24.9);
            H = Actor();
            const double Air = sin(T * 1.25);
            H.Kneel = Down;
            H.Lead.Y = 26.;
            H.Rear.Y = -19.;
            H.Sway = V(6. + 13. * Bowed, 1.5 * Air, -11. * (1. - Down) - 9. * Bowed + Air);
            H.Lean = 13. - 6. * Lower + 9. * Down + 31. * Bowed + Air;
            H.Nod = 8. + 6. * Down + 23. * Bowed;
            H.Breath = Air;
            const V Pivot = H.Feet + H.Sway - Up * (50. * H.Kneel);
            const double Arm = Body().Reach;
            H.Give = H.Reach = 1.;
            H.Hilt = Pivot + FMath::Lerp(V(61. * Arm, 24., 118.), V(38. * Arm, 47., 92. + 7. * Bowed), Lower);
            H.Steel = FQuat::Slerp(Hold(V(.72, -.5, -.48), V(-.4, .1, -.9)), Hold(V(.1, .55, -.83), V(.9, .2, .25)), Lower);
            H.Palm = Pivot + FMath::Lerp(V(49. * Arm, -21., 106.), V(38. * Arm, -14., 79.), Down);
        }
    }
    // Its size and place are chosen for each shot. Behind the mountains it
    // could never reach the hero.
    void Stage(double T, V &Foot, double &Scale) const
    {
        // Leave room above for the tip of a long weapon.
        const double Room = FMath::Clamp(1. - .0029 * (Tip.Size() - 92.), .74, 1.);
        if (T < Side)
        {
            Foot = V(26000., 0., -2700.);
            Scale = 83. * Room;
        }
        else if (T < Quiet)
        {
            Foot = V(27000., 0., -2500.);
            Scale = 76. * Room;
        }
        else
        {
            const double Down = Ease(T, Homage + .6, 24.9);
            Foot = V(19000. - 1500. * Down, 0., -900. - 1200. * Down);
            Scale = 57.;
        }
    }

    // --------------------------------------------------------------- the stars

    void Add(int Joint, V Local, double Size)
    {
        Star &S = Stars.AddDefaulted_GetRef();
        S.Joint = Joint;
        S.Local = Local;
        S.Size = Size;
    }
    // A line drawing of a real piece of the hero's gear, seen from the front.
    // Find where its picture ends or suddenly gets deeper, lay stars along
    // those edges at even distances and tie the neighbours together.
    void Outline(const Mesh &Piece, int Joint, V Along, V Beside, double Gap, double Size, double Flip = 1.)
    {
        const TConstArrayView<V> Skin = Piece.VerticesSince(0);
        const TConstArrayView<int32> Corners = Piece.Triangles();
        if (Corners.IsEmpty())
            return;
        const V Toward = Along ^ Beside; // The rig faces +Y.
        double Left = UE_BIG_NUMBER, Bottom = UE_BIG_NUMBER, Wide = 0.;
        for (const V &P : Skin)
        {
            Left = FMath::Min(Left, P | Beside);
            Bottom = FMath::Min(Bottom, P | Along);
        }
        for (const V &P : Skin)
            Wide = FMath::Max3(Wide, (P | Beside) - Left, (P | Along) - Bottom);
        constexpr int Fine = 150;
        constexpr double Nothing = -1.e6;
        const double Cell = Wide / (Fine - 5.);
        TArray<double> Depth;
        Depth.Init(Nothing, Fine * Fine);
        for (int T = 0; T + 2 < Corners.Num(); T += 3)
        {
            const V &A = Skin[Corners[T]], &B = Skin[Corners[T + 1]], &C = Skin[Corners[T + 2]];
            const double Long = FMath::Max3((A - B).Size(), (B - C).Size(), (C - A).Size());
            const int Parts = FMath::Clamp(FMath::CeilToInt(1.6 * Long / Cell), 1, 220);
            for (int I = 0; I <= Parts; ++I)
                for (int J = 0; J <= Parts - I; ++J)
                {
                    const V P = A + (B - A) * (double(I) / Parts) + (C - A) * (double(J) / Parts);
                    const int X = int(((P | Beside) - Left) / Cell + 2.), Y = int(((P | Along) - Bottom) / Cell + 2.);
                    double &D = Depth[Y * Fine + X];
                    D = FMath::Max(D, P | Toward);
                }
        }
        TArray<V> Rims;
        for (int Y = 1; Y < Fine - 1; ++Y)
            for (int X = 1; X < Fine - 1; ++X)
            {
                const double D = Depth[Y * Fine + X];
                if (D == Nothing)
                    continue;
                double Drop = 0.;
                for (const int N : {-1, 1, -Fine, Fine})
                    Drop = FMath::Max(Drop, D - Depth[Y * Fine + X + N]);
                if (Drop > 2.6 + 1.5 * Cell)
                    Rims.Add(Beside * ((X - 1.5) * Cell + Left) + Along * ((Y - 1.5) * Cell + Bottom) + Toward * D);
            }
        if (Rims.IsEmpty())
            return;
        const auto Apart = [&](const V &A, const V &B) {
            return FMath::Square((A - B) | Beside) + FMath::Square((A - B) | Along);
        };
        const int First = Stars.Num();
        TArray<V> Kept;
        TArray<double> Room;
        Room.Init(UE_BIG_NUMBER, Rims.Num());
        // Always the point with the most room around it, until none is left.
        for (int Next = 0; Kept.Num() < 260;)
        {
            const V P = Rims[Next];
            for (int I = 0; I < Kept.Num(); ++I)
                if (Apart(P, Kept[I]) < FMath::Square(1.9 * Gap))
                    Links.Add({First + I, First + Kept.Num()});
            Kept.Add(P);
            Add(Joint, P * V(Flip, 1., 1.), Size);
            Next = 0;
            for (int I = 0; I < Rims.Num(); ++I)
            {
                Room[I] = FMath::Min(Room[I], Apart(P, Rims[I]));
                if (Room[I] > Room[Next])
                    Next = I;
            }
            if (Room[Next] < Gap * Gap)
                break;
        }
    }
    void Limb(int Joint, double Long, double Thick, double Thin, int Count)
    {
        for (const double S : {-1., 1.})
            for (int I = 0; I < Count; ++I)
            {
                const double U = (I + .5) / Count;
                Add(Joint, V(0., S * FMath::Lerp(Thick, Thin, U), Long * U), .72);
                if (I)
                    Links.Add({Stars.Num() - 2, Stars.Num() - 1});
            }
    }

    void Heavens()
    {
        FRandomStream Pick(909);
        const auto &B = Body();
        Meadow::Traveler Kit(Worn);
        // Helmet, weapon and shoulders say who this is. They get the densest
        // and the brightest stars.
        const V Beside(1., 0., 0.);
        for (const V &P : Kit.Headgear.VerticesSince(0))
            Crown = FMath::Max(Crown, P.Z);
        if (Kit.Headgear.FirstVertex() <= 60)
            for (int I = 0; I < 46; ++I)
            {
                const double A = Tau * I / 46.;
                Add(Head, B.Skull + V(14.5 * cos(A), 4., 13. + 18. * sin(A)) * V(B.Reach, 1., 1.), 1.5);
                if (I)
                    Links.Add({Stars.Num() - 2, Stars.Num() - 1});
            }
        AscensionCrest(Kit.Headgear, Worn);
        Outline(Kit.Headgear, Head, Up, Beside, 3.4, 1.6);

        const TConstArrayView<V> Edge = Kit.Weapon.VerticesSince(0);
        Outline(Kit.Weapon, Steel, SteelAxis, V(0., 1., 0.), 3.8, 1.65);
        double Sum = 0.;
        int Seen = 0;
        for (const V &P : Edge)
            if ((P | SteelAxis) > .45 * Tip.Size())
            {
                Sum += FMath::Abs(P.Y);
                ++Seen;
            }
        Broadness = Seen ? Sum / Seen : 9.;

        for (const double S : {1., -1.})
            Outline(Kit.Shoulder, S > 0. ? PadR : PadL, Up, Beside, 4.4, 1.55, S);
        Outline(Kit.Chest, Chest, Up, Beside, 6.5, 1.1);
        const double R = B.Reach, HipHigh = B.LeadKnee.Z * 1.69;
        for (const int J : {UpperR, UpperL})
            Limb(J, 48. * R, 8. * R, 6.5 * R, 7);
        for (const int J : {LowerR, LowerL})
            Limb(J, 47. * R, 8.5 * R, 5.5 * R, 8);
        for (const int J : {ThighR, ThighL})
            Limb(J, HipHigh - B.LeadKnee.Z, 11. * R, 8.5 * R, 8);
        for (const int J : {ShinR, ShinL})
            Limb(J, B.LeadKnee.Z - B.LeadAnkle.Z, 9.5 * R, 8. * R, 8);
        // The cloak hangs behind it as two long borders and a hem.
        for (int I = 0; I < 46; ++I)
        {
            const double U = I / 45., Turn = FMath::Clamp(U * 3. - 1., 0., 1.), Fall = U < .33 ? 3. * U : U > .67 ? 3. * (1. - U) : 1.;
            Add(Chest, V((Turn * 2. - 1.) * (27. + 23. * Fall) * R, -24. - 9. * Fall, B.Cape.Z - 148. * Fall + 5. * sin(I * 1.9) * Fall), .7);
            if (I)
                Links.Add({Stars.Num() - 2, Stars.Num() - 1});
        }
        const int Giant = Stars.Num();
        Stars.SetNum(FMath::Max(2200, Giant + 1000));

        for (int I = 0; I < Stars.Num(); ++I)
        {
            Star &S = Stars[I];
            const bool Kept = I >= Giant;
            const double A = Kept ? Pick.FRandRange(0., Tau) : Pick.FRandRange(-1.15, 1.15);
            const double High = Kept ? FMath::Asin(Pick.FRandRange(.09, 1.)) : Pick.FRandRange(.2, 1.15);
            S.Sky = Round(A) * cos(High) + Up * sin(High);
            if (Kept)
                S.Size = .55 + 1.05 * FMath::Pow(Pick.FRand(), 4.);
            S.Wait = Pick.FRand();
            // The head comes apart first, and the sky empties from the top.
            S.Fall = Kept ? 1. - High / (.5 * Pi)
                          : S.Joint == Head ? .02 : S.Joint == PadR || S.Joint == PadL ? .2 : S.Joint == Chest ? .33
                          : S.Joint == Steel ? .52 : S.Joint >= ThighR ? .72 : .42;
            const double Close = Pick.FRand();
            S.Along = I % 4 ? FMath::Lerp(-900., 1500., Close) : FMath::Lerp(-1500., 6800., Close * Close);
            const double Row = Pick.FRand();
            S.Edge = Row < .56 ? 0. : Row < .74 ? 1. : Pick.FRand();
            S.Plume = I % UE_ARRAY_COUNT(Wings);
            S.Nudge = V(Pick.FRandRange(-3., 3.), Pick.FRandRange(-6., 6.), Pick.FRandRange(-6., 6.));
        }
        // The first ones to stir are bright and easy to see.
        for (const int I : {0, 1, 2, 3, 4})
        {
            const double A = -.21 + .13 * I, High = .47 + .09 * sin(I * 2.4);
            Stars[I].Sky = Round(A) * cos(High) + Up * sin(High);
            Stars[I].Size = FMath::Max(Stars[I].Size, 1.6);
        }
    }
    // After the wings are made. More stars sit on the long outer feathers.
    void Perches()
    {
        TArray<FIntVector> Places;
        for (int W = 0; W < int(UE_ARRAY_COUNT(Wings)); ++W)
            for (int F = 0; F < Wings[W].Fans.Num(); ++F)
                for (int K = 0; K < Wings[W].Fans[F].Beads.Num(); ++K)
                    Places.Add({W, F, K});
        if (Places.IsEmpty())
            return;
        // A step without a common divisor visits every place in turn.
        for (int I = 0; I < Stars.Num(); ++I)
        {
            const FIntVector &P = Places[int((int64(I) * 7919) % Places.Num())];
            Stars[I].Plume = P.X;
            Stars[I].Fan = P.Y;
            Stars[I].Bead = P.Z;
        }
    }

    // --------------------------------------------------------------- the wings

    V Back(const Actor &H) const
    {
        const auto &B = Body();
        return H.Feet + H.Sway + V(B.Cape.Y - 42. * B.Reach + 49. * H.Kneel, 0., B.Cape.Z - 34. * B.Reach - 70. * H.Kneel);
    }
    // They lie under the lake at full size, come up streaming, press on the
    // water once, rest, and open wide for the stars.
    FTransform Spread(double T, const Wing &W, V Root) const
    {
        const double S = W.Side, D = T - (3 - FMath::Min(W.Bank, 3)) * .06 - S * .05;
        const double Up1 = Ease(D, Haul, Haul + .6), Press = Swell(D, Haul + .62, Haul + 1.15, Turned - .2, Quiet - .1);
        const double Raise = Swell(D, Haul + .15, Haul + .62, Haul + .66, Haul + 1.1), Wide = Ease(D, Pour, Pour + 1.4);
        const double Open = FMath::Max(Swell(D, Haul + .1, Haul + .6, Turned, Quiet + .4) * .9 + .3 * Ease(D, Quiet - .3, Quiet + .5), Wide);
        const double Fold = 74. * (1. - Open) + 7. * Press + 3. * sin(D * 1.2 + S);
        const double Pitch = -12. + 41. * Raise - 34. * Press + 25. * Wide + 3. * sin(D * 1.45 + .4 * S);
        const V Joint = Root + Across * (S * Body().GuardArm.X * .58) - Up * (Submerged * (1. - Up1));
        return FTransform(FQuat(Up, S * FMath::DegreesToRadians(Fold)) * FQuat(East, S * FMath::DegreesToRadians(Pitch)), Joint);
    }

    // --------------------------------------------------------------- the water

    static double Surface(double X, double Y, double T)
    {
        const double R2 = X * X + Y * Y;
        if (T < Blow || R2 >= Lagoon * Lagoon)
            return 0.;
        const double R = FMath::Sqrt(R2), Shelf = 1. - Ease(R, 950., Lagoon - 20.);
        double Z = -Bowl(T) * FMath::Square(FMath::Max(0., 1. - R2 / 490000.));
        // The push runs outward as one ring.
        const double Age = T - Blow, Front = 130. + 640. * Age;
        Z += 47. * exp(-Age * 1.5) * exp(-FMath::Square((R - Front) / 105.)) * Shelf;
        const double Split = Swell(T, Turned, Turned + .1, 20.12, 20.75);
        if (Split > 0.)
        {
            const double D = FMath::Abs(Y - Trench - 11. * sin(X * .011));
            Z += Split * Shelf * (-430. * exp(-FMath::Square(D / 68.)) + 96. * exp(-FMath::Square((D - 148.) / 43.)));
        }
        const double Shut = T - 20.7;
        if (Shut > 0.)
            Z += 74. * exp(-Shut * 3.1) * cos(Shut * 7.) * exp(-FMath::Square((Y - Trench) / 90.)) * Shelf;
        return Z;
    }
    static Finish Water(V P)
    {
        // The moon shines through from the bottom. The glow is strongest above
        // it, and the wind breaks it into long pale strokes.
        const double Near = exp(-(P - MoonInLake).SizeSquared2D() / FMath::Square(3300.));
        const double Breeze = Highland::Broken(float(P.X * .004), float(P.Y * .0011), 61, 4);
        const double Rill = Highland::Broken(float(P.X * .031), float(P.Y * .0052), 17, 3);
        const double Light = .2 + .72 * Near + .85 * (Breeze - .5) + .5 * (Rill - .5);
        return Blend(Finish(0x1c3757, .3, .4, .2), Finish(0x86b4e0, .26, .3, .78), FMath::Clamp(Light, 0., 1.));
    }
    static constexpr int PoolSides = 168, PoolRings = 60;
    static V PoolPoint(int I, int J)
    {
        const double U = J / (PoolRings - 1.);
        return Round(-Tau * I / PoolSides) * (Lagoon * U * (.45 + .55 * U));
    }
    void DrawPool(double T) const
    {
        Mesh M(false);
        M.Patch(PoolSides + 1, PoolRings, [&](int I, int J) -> Mesh::PatchSample {
            V P = PoolPoint(I, J);
            P.Z = Surface(P.X, P.Y, T);
            V N = Up;
            if (T >= Blow)
            {
                constexpr double E = 6.;
                N = V(P.Z - Surface(P.X + E, P.Y, T), P.Z - Surface(P.X, P.Y + E, T), E).GetSafeNormal();
            }
            const double Ripple = sin(P.X * .043 + T * 1.7) * cos(P.Y * .031 - T * 1.2);
            N = (N + V(.018 * Ripple, .014 * Ripple, 0.)).GetSafeNormal();
            // The cut goes down to the dark bed.
            const Finish Bed(0x11161f, .8, .05, .03);
            return {P, N, Blend(WaterDye[J * (PoolSides + 1) + I], Bed, Ease(-P.Z, 170., 330.))};
        });
        M.Apply(Pool, Paint);
    }

    // --------------------------------------------------------------- the place

    void Country()
    {
        Highland::Hour Night;
        // The light comes up from the lake, so every slope that faces it is lit.
        Night.Sun = {float(MoonInLake.X), float(MoonInLake.Y), 700.f};
        Night.Glare = {.33f, .42f, .53f};
        Night.Shade = {.012f, .016f, .034f};
        Night.High = Daylight(0x04060f, .4f);
        Night.Middle = Daylight(0x070b1a, .45f);
        Night.Low = Daylight(0x182338, .5f);
        Night.Near = Daylight(0x1f2f48, .5f);
        Night.Core = Daylight(0x2a405c, .5f);
        Night.Veil = Daylight(0x1a2740, .4f);
        Night.Warmth = .4f;
        Night.Clouds = 0.f;
        Night.Haze = .45f;
        Firmament(Sky, Night, 0., 1., .1f, 660, 138);
        for (const int I : {0, 1})
        {
            Highland::Range Ridge;
            Ridge.From = -180.f;
            Ridge.To = 180.f;
            Ridge.Ground = -410.f;
            Ridge.Rise = I ? 560.f : 985.f;
            Ridge.Jag = I ? 2200.f : 5200.f;
            Ridge.Peak = I ? 2900.f : 6700.f;
            Ridge.Foot = I ? 6400.f : 14800.f;
            Ridge.Crest = I ? 12000.f : 29000.f;
            Ridge.Seed = I ? 19 : 42;
            Ridge.Snow = I ? .58f : .32f;
            Ridge.Wood = I ? .33f : .14f;
            Ridge.Columns = 1500;
            Ridge.Rows = 65;
            Mountains(Sky, Ridge, Night, .72);
        }
        // The gold seam where the crack was, and the giant that the hero raised.
        Ascent::Seam(Sky, Gold, false);
        Giant(Statue, true);
        Shoreline();
    }
    static V Cliff(int I)
    {
        constexpr double At[] = {-.64, .36, .78};
        return Round(At[I]) * 5650.;
    }
    static constexpr double CliffHigh[] = {1500., 1850., 1350.};
    void Shoreline()
    {
        FRandomStream Pick(857);
        const Finish Rock(0x27303f, .88, .08, .06), Snow(0xc9d9ea, .86, .01, .1);
        for (int I = 0; I < 430; ++I)
        {
            const double A = Pick.FRandRange(0., Tau);
            const V P = Round(A) * (5150. + 900. * sin(A * 5. + .7) + 800. * sin(8. * A) + Pick.FRandRange(0., 1400.));
            const double R = Pick.FRandRange(90., 360.);
            Meadow::Terra::Outcrop(Shore, P - Up * (R * .45), V(1.3, 1., .8) * R, Rock, .6);
            if (I % 4)
                Pine(Shore, P, Pick.FRandRange(140., 470.), I, .3, 14);
        }
        for (const int I : {0, 1, 2})
        {
            const V Foot = Cliff(I), Out = Foot.GetSafeNormal(), Beside = Up ^ Out;
            for (int J = -4; J <= 4; ++J)
            {
                const double High = CliffHigh[I] * (1. - .045 * J * J) * Pick.FRandRange(.86, 1.08);
                const V P = Foot + Beside * (235. * J) + Out * (210. + 25. * J * J);
                Meadow::Terra::Outcrop(Shore, P, V(250., 250., High), Rock.Shade(.9 + .3 * Pick.FRand()));
                Meadow::Terra::Outcrop(Shore, P + Up * (.9 * High), V(255., 255., 150.), Snow);
            }
        }
        // A village with lit windows, and over it the wave of snow that hangs
        // there since the fourth film.
        const V Hamlet = Round(.56) * 5350., Out = Hamlet.GetSafeNormal(), Beside = Up ^ Out;
        const Finish Drift(0xdbe7f3, .9, 0., .16), Hollow(0x7f95b4, .92, 0., .08);
        Shore.Patch(61, 27, [&](int I, int J) -> Mesh::PatchSample {
            const double U = I / 60., W = J / 26., Taper = FMath::Pow(FMath::Max(.0, sin(Pi * FMath::Clamp(U, .02, .98))), .45);
            const double A = FMath::Lerp(-1.35, 2.5, W), Rough = Highland::Broken(float(U * 11.), float(W * 6.), 23, 4) - .5;
            const double R = (1120. + 330. * Rough) * Taper;
            const V Wall = Out * (cos(A) * R) + Up * (sin(A) * R);
            const V P = Hamlet + Out * 950. + Up * (820. * Taper) + Beside * (3000. * (U - .5)) + Wall;
            return {P, (-Wall).GetSafeNormal(), Blend(Hollow, Drift, .35 + .5 * W + 1.1 * Rough)};
        });
        for (int I = 0; I < 9; ++I)
        {
            const V P = Hamlet + Beside * (Pick.FRandRange(-900., 900.)) + Out * (70. * (I % 4)) + Up * (55. * (I % 4) + 40.);
            const double S = Pick.FRandRange(.8, 1.15);
            Shore.Block(P, V(96., 108., 88.) * S, Finish(0x3d3036, .85, 0., .04), FRotator(0., FMath::RadiansToDegrees(.56), 0.));
            for (const double Pitch : {-1., 1.})
                Shore.Block(P + Up * (112. * S) + Beside * (Pitch * 52. * S), V(112., 78., 9.) * S, Snow,
                            FRotator(0., FMath::RadiansToDegrees(.56), Pitch * 34.));
            Shore.Block(P - Out * (97. * S) + Beside * 22., V(4., 17., 24.) * S, Finish(0xffbf66, 1., 0., 2.6), FRotator(0., FMath::RadiansToDegrees(.56), 0.));
        }
        // Something dark and close for the shot from the side.
        const V Islet0(-596., -134., 0.);
        for (int I = 0; I < 14; ++I)
        {
            const double R = Pick.FRandRange(28., 74.);
            Meadow::Terra::Outcrop(Islet, Islet0 + Round(Pick.FRandRange(0., Tau)) * Pick.FRandRange(0., 105.) - Up * (.4 * R), V(1.3, 1., .8) * R, Rock.Shade(.8), .5);
        }
        for (const int I : {0, 1, 2})
            Pine(Pines[I], V::ZeroVector, 215. + 85. * sin(I * 2.7), 40 + I, 0., 26);
    }
    static V PineAt(int I) { return V(-596., -134., 6.) + V(38. * I - 45., 74. * sin(I * 2.2) + 31., 0.); }

    void Draft() override
    {
        Steps = Footfalls();
        ParallelFor(4 + int(UE_ARRAY_COUNT(Wings)), [&](int I) {
            if (I == 0)
                StarGiantScore(Sound, Lines, Rest + 1.2, Steps);
            else if (I == 1)
                Country();
            else if (I == 2)
                Heavens();
            else if (I == 3)
            {
                WaterDye.Reserve((PoolSides + 1) * PoolRings);
                for (int J = 0; J < PoolRings; ++J)
                    for (int K = 0; K <= PoolSides; ++K)
                        WaterDye.Add(Water(PoolPoint(K, J)));
                Lake.Patch(PoolSides * 2 + 1, 110, [](int K, int J) -> Mesh::PatchSample {
                    const V P = Round(-Pi * K / PoolSides) * (Lagoon + 24. * J + .42 * J * J);
                    const double Wind = Highland::Broken(float(P.X * .017), float(P.Y * .003), 9, 4);
                    return {P, V(0., .07 * (Wind - .5), 1.).GetSafeNormal(), Water(P)};
                });
            }
            else
                Wings[I - 4].Make(I % 2 ? 1 : -1, (I - 4) / 2, 1, 0.);
        }, EParallelForFlags::Unbalanced);
        Perches();
    }

    void Raise(Set &Stock) override
    {
        using Coat = Set::EPaint;
        const auto Here = FTransform::Identity;
        Stock.Put(Sky, Coat::Solid, false, Here);
        Stock.Put(Gold, Coat::Glow, false, Here);
        Stock.Put(Statue, Coat::Solid, false, FTransform(FRotator(0., 90., 0.).Quaternion(), StoneGiant, V(Farther)));
        Stock.Put(Lake, Coat::Solid, false, Here);
        Stock.Put(Shore, Coat::Living, false, Here);
        IsletPart = Stock.Put(Islet, Coat::Solid, false, Here);
        for (const int I : {0, 1, 2})
            PineParts[I] = Stock.Put(Pines[I], Coat::Living, false, FTransform(PineAt(I)));
        for (auto &W : Wings)
            for (auto &Group : W.Fans)
                Group.Part = Stock.Put(Group.Plumes, Coat::Solid, false, Here);
        Mesh Empty(false);
        Pool = Stock.Put(Empty, Coat::Solid, false, Here);
        Paint = Pool->GetMaterial(0);
        Rope = Stock.Put(Empty, Coat::Solid, false, Here);
        Points = Stock.Put(Empty, Coat::Glow, false, Here);
        Spray = Stock.Put(Empty, Coat::Smoke, false, Here);
        Strokes = Stock.Put(Empty, Coat::Trail, false, Here);
        auto *Gleam = Stock.Skin(Strokes);
        Gleam->SetScalarParameterValue(TEXT("Reach"), 1000.f);
        Gleam->SetScalarParameterValue(TEXT("Power"), .86f);
        // The moon lies in the lake. The shining surface does most of the work,
        // and these four only carry it a little further up.
        for (int I = 0; I < 4; ++I)
            Deep[I] = Stock.Lamp(V(I & 1 ? 620. : -620., I & 2 ? 620. : -620., -240.), 2600., FLinearColor(.78f, .9f, 1.f), false);
        for (auto *&Lamp : Edges)
            Lamp = Stock.Lamp(V::ZeroVector, 900., FLinearColor(.66f, .82f, 1.f), &Lamp == Edges);
        for (auto *&Lamp : Pinions)
            Lamp = Stock.Lamp(V::ZeroVector, 760., FLinearColor(.72f, .86f, 1.f), false);
    }

    // ------------------------------------------------------------- the picture

    // The blade that comes down on the hero. It lies along the way to the
    // giant and is tied to the weapon that stops it.
    V BladePoint(double T, const Actor &H, double Along, double High) const
    {
        const V Contact = H.Hilt + H.Steel.RotateVector(SteelAxis) * (Meeting() + 71. * Ease(T, Turned - .1, Turned + .05)) + Up * 4.;
        const double Tall = 95. + 6.5 * Broadness;
        // At full speed until it lands. Then off the end of the weapon.
        const double Above = 4300. * FMath::Max(0., Blow - T), Down = FMath::Square(FMath::Clamp((T - Turned + .02) / .2, 0., 1.));
        const V Bed(0., Trench, -260.);
        const V Middle = FMath::Lerp(Contact, Bed, Down);
        const double Slope = FMath::Lerp(.21, .05, Down);
        return Middle + V(cos(Slope), 0., sin(Slope)) * Along + V(-sin(Slope), 0., cos(Slope)) * (Tall * High) + Up * Above;
    }

    void Effects(double T, const Shot &Out)
    {
        const Actor &H = Out.Hero;
        const V Eye = Out.Camera.Eye, View = (Out.Camera.Target - Eye).GetSafeNormal();
        const V Right = (Up ^ View).GetSafeNormal(), High = View ^ Right;
        Mesh Glow(false), Mist(false), Trails(false);
        const auto Dot = [&](V P, double R, uint32 Color, double Bright) {
            if (Bright > .002 && ((P - Eye) | View) > 12.)
                Glow.Glow(P, Right * R, High * R, Finish(Color, 1., 0., Bright));
        };
        const auto Line = [&](V A, V B, double Half, uint32 Color, double Bright) {
            if (Bright < .002 || ((A - Eye) | View) < 12. || ((B - Eye) | View) < 12.)
                return;
            const V Beside = ((B - A) ^ (A - Eye)).GetSafeNormal() * Half;
            Trails.Ribbon(A, B, Beside, Beside, 0., 0., Finish(Color, 1., 0., Bright));
        };

        // The wings. Nothing of them is scaled.
        const V Root = Back(H);
        FTransform Pose[UE_ARRAY_COUNT(Wings)];
        const bool Winged = T > Haul - .1;
        for (int I = 0; I < int(UE_ARRAY_COUNT(Wings)); ++I)
        {
            Pose[I] = Spread(T, Wings[I], Root);
            FTransform At = Pose[I];
            At.AddToTranslation(District);
            for (auto &Group : Wings[I].Fans)
            {
                Group.Part->SetVisibility(Winged);
                if (Winged)
                    Group.Part->SetWorldTransform(At);
            }
        }

        // The giant, in the hero's pose of half a second ago.
        Actor Other;
        Colossus(T, Other);
        FTransform Bones[Joints];
        Skeleton(Other, Bones);
        V Foot;
        double Scale;
        Stage(T, Foot, Scale);
        const V Shifted = Other.Feet;
        const auto OnGiant = [&](const Star &S) {
            const V P = Bones[S.Joint].TransformPosition(S.Local) + Shifted;
            return Foot + V(-P.X, P.Y, P.Z) * Scale;
        };
        const bool Striking = T >= Under && T < Quiet;
        constexpr double Turn[Joints] = {.45, .95, 0., .1, 1.3, 1.45, 1.35, 1.5, 1.6, 1.7, 1.65, 1.75, .8};
        TArray<V> Now;
        TArray<double> Home;
        Now.SetNumUninitialized(Stars.Num());
        Home.SetNumZeroed(Stars.Num());
        double Landed = 0.;
        for (int I = 0; I < Stars.Num(); ++I)
        {
            const Star &S = Stars[I];
            V N = S.Sky;
            if (I < 5)
            {
                // One star moves. Then another.
                constexpr double Stir[] = {2.4, 3., 3.25, 3.42, 3.55};
                N = FQuat(Up, .075 * Ease(T, Stir[I], Stir[I] + .85) * (I % 2 ? -1. : 1.)).RotateVector(N);
            }
            V P = N * FarStars;
            double Near = 0.;
            if (S.Joint != INDEX_NONE)
            {
                const double Go = Gather + .1 + Turn[S.Joint] + .55 * S.Wait, Come = Ease(T, Go, Go + 1.25);
                Home[I] = Come;
                if (Come > 0.)
                {
                    // Slide over the dome, never through the ground.
                    const V To = OnGiant(S);
                    const V Way = FMath::Lerp(N, To.GetSafeNormal(), Come).GetSafeNormal();
                    P = Way * FMath::Lerp(FarStars, To.Size(), Come);
                }
                if (Striking)
                {
                    P = BladePoint(T, H, S.Along, S.Edge * (.35 + .65 * Ease(S.Along, -1500., -500.)));
                    Near = 1.;
                }
            }
            const double Leave = Pour + .1 + 1.95 * S.Fall + .5 * S.Wait, Fly = FMath::Clamp((T - Leave) / 1.35, 0., 1.);
            const double Twinkle = .8 + .2 * sin(T * (2.1 + 2.7 * S.Wait) + 40. * S.Wait);
            if (Fly > 0. && Wings[S.Plume].Fans.IsValidIndex(S.Fan))
            {
                // Down from the sky, past the camera and into one feather.
                const V Perch = Pose[S.Plume].TransformPosition(Wings[S.Plume].Fans[S.Fan].Beads[S.Bead] + S.Nudge);
                const V From = P, Over = P * .3 + Up * (900. + 1500. * S.Wait);
                const V Close = Perch + V(760. * (P.X > 0. ? 1. : -1.), (S.Wait - .5) * 620., 390. + 260. * S.Wait);
                const auto Path = [&](double U) {
                    const double A = 1. - U;
                    return From * (A * A * A) + Over * (3. * A * A * U) + Close * (3. * A * U * U) + Perch * (U * U * U);
                };
                const double U = 1. - FMath::Pow(1. - Fly, 2.2);
                P = Path(U);
                Near = Ease(U, .55, 1.);
                Home[I] *= 1. - Ease(Fly, 0., .12);
                Landed += Fly >= 1. ? 1. : 0.;
                if (Fly < 1.)
                    Line(Path(FMath::Max(0., U - .045)), P, FMath::Max(1.1, .0007 * (P - Eye).Size()), 0xbfe0ff, .8 * S.Size);
            }
            Now[I] = P;
            const double Far = (P - Eye).Size();
            const double R = FMath::Lerp(.00095 * Far, Striking ? 3.1 : 2.1, Near) * (.62 + .6 * S.Size);
            const uint32 Tint = I % 7 ? 0xd9ecff : 0xffdfae;
            Dot(P, R, Tint, 2.5 * Twinkle * (.55 + .45 * S.Size));
            if (S.Size > 1.25)
                Dot(P, R * 4.6, 0x7fb4ff, .16 * Twinkle);
        }
        Landed /= Stars.Num();
        if (!Striking && T < Pour + 3.2)
            for (const Link &L : Links)
            {
                const double Lit = Ease(FMath::Min(Home[L.A], Home[L.B]), .93, 1.);
                const double Bold = Stars[L.A].Size > 1.3 ? 1. : .5;
                if (Lit > .02)
                    Line(Now[L.A], Now[L.B], .0005 * (Now[L.A] - Eye).Size(), 0x9cc8ff, .62 * Lit * Bold);
            }

        // The edge of the blade is one hard line of light, with a faint sheet
        // of it above. It throws real light on everything under it.
        double Edge = 0.;
        if (Striking)
        {
            Edge = 1. - Ease(T, Turned + .3, Quiet - .1);
            const double Flash = T < Blow ? 0. : exp(-(T - Blow) * 5.);
            const V Tall = BladePoint(T, H, 0., 1.) - BladePoint(T, H, 0., 0.);
            for (int I = 0; I < 46; ++I)
            {
                const auto S = [](int J) { return -1500. + 45. * J + 3.1 * J * J; };
                const V A = BladePoint(T, H, S(I), 0.), B = BladePoint(T, H, S(I + 1), 0.);
                const double Ends = Ease(I, 0., 6.);
                Line(A, B, 3.4, 0xffffff, 2.6 * Ends);
                Line(A, B, 19., 0x8fc4ff, (.62 + .9 * Flash) * Ends);
                Line(A + Tall, B + Tall, 2.2, 0xbcdcff, .9 * Ends);
                Trails.Ribbon(A + Tall * .5, B + Tall * .5, Tall * .5, Tall * .5, 0., 0., Finish(0x6aa4ec, 1., 0., .17 * Ends));
            }
            const V Contact = BladePoint(T, H, 0., 0.);
            if (T >= Blow && T < Turned)
            {
                Dot(Contact, 26. + 110. * Flash, 0xcfe6ff, .5 + 1.1 * Flash);
                // Sparks spring from the one point that holds, in short bursts.
                FRandomStream Pick(31);
                for (int I = 0; I < 130; ++I)
                {
                    const double Life = Pick.FRandRange(.22, .6), Start = Blow + (I < 70 ? 0. : Pick.FRandRange(.25, Turned - Blow)), Age = T - Start;
                    const V Speed(Pick.FRandRange(-330., 330.), Pick.FRandRange(-520., 380.), Pick.FRandRange(-60., 430.));
                    if (Age <= 0. || Age >= Life)
                        continue;
                    const V P = Contact + Speed * Age - Up * (490. * Age * Age);
                    Line(P - Speed * .016, P, 1., 0xe4f1ff, 2.4 * (1. - Age / Life));
                }
            }
            for (const int I : {0, 1})
            {
                Edges[I]->SetWorldLocation(District + BladePoint(T, H, I ? 240. : -170., -.12));
                Edges[I]->SetIntensity(Edge * (6200. + 15500. * Flash) * Ease(T, Blow - .2, Blow));
            }
        }
        else
            for (auto *Lamp : Edges)
                Lamp->SetIntensity(0.);
        for (const int I : {0, 1})
        {
            Pinions[I]->SetWorldLocation(District + Pose[I].TransformPosition(V(-30., 190. * Wings[I].Side, 105.)));
            Pinions[I]->SetIntensity(5200. * Landed);
        }
        for (auto *Lamp : Deep)
            Lamp->SetIntensity(1500.);

        Drops(T, H, Dot, Mist, Eye, Right, High);
        Rings(T, Trails);
        Falls(T, Glow, Mist, Right, High);
        DrawPool(T);
        DrawRope(T, H);
        const bool Beside = T >= Side && T < Under;
        IsletPart->SetVisibility(Beside);
        for (const int I : {0, 1, 2})
        {
            // The air that the great blade pushes ahead bends them away.
            const double Gust = Swell(T, 10.35 + .1 * I, 11.25, 11.7, 12.6) * (17. + 3. * sin(T * 17. + I)) + 1.3 * sin(T * 1.6 + I);
            PineParts[I]->SetVisibility(Beside);
            PineParts[I]->SetWorldRotation(FRotator(Gust, 0., .3 * Gust));
        }
        Glow.Apply(Points, Points->GetMaterial(0));
        Mist.Apply(Spray, Spray->GetMaterial(0));
        Trails.Apply(Strokes, Strokes->GetMaterial(0));
    }

    template <typename Mark> void Drops(double T, const Actor &H, const Mark &Dot, Mesh &Mist, V Eye, V Right, V High) const
    {
        FRandomStream Pick(512);
        const FLinearColor Foam(.72f, .84f, .95f);
        const auto Cloud = [&](V P, double R, double Body, double Seed) {
            // Never a grey veil right in front of the lens.
            const double Seen = Body * Ease((P - Eye).Size(), 2. * R, 5. * R);
            if (Seen > .003)
                Mist.Puff(P, Right * R, High * (R * .7), Foam, float(Seen), float(Seed));
        };
        // Four times the water is thrown up: by the blow, by the wings as they
        // break the surface, by their one stroke, and by the turned blade.
        struct Burst
        {
            double At, Power, Ring;
            bool Row; // Along the cut, and not around the hero.
        };
        static constexpr Burst Bursts[] = {{Blow, 1.25, 210., false}, {Haul + .1, .6, 95., false}, {Haul + 1., .8, 330., false}, {Turned + .02, 1.6, 0., true}};
        for (const auto &B : Bursts)
            for (int I = 0; I < 420; ++I)
            {
                const double A = Pick.FRandRange(0., Tau), Wild = Pick.FRand(), Reach = Pick.FRandRange(-1050., 1050.);
                const double Age = T - B.At - .1 * Wild;
                if (Age <= 0. || Age > 1.9)
                    continue;
                const V Way = B.Row ? Across * (A < Pi ? 1. : -1.) : Round(A);
                const V From = B.Row ? V(Reach, Trench, 0.) + Way * 130. : V(H.Feet.X, H.Feet.Y, 0.) + Way * B.Ring;
                const double Speed = B.Power * (170. + 460. * Wild);
                const V P = From + Way * (Age * B.Power * (70. + 210. * (1. - Wild))) + Up * (Speed * Age - 490. * Age * Age);
                if (P.Z < -30.)
                    continue;
                Dot(P, 1.6 + 2.6 * Pick.FRand(), 0xdcefff, 1.5 * (1. - .4 * Age));
                if (I % 12 == 0)
                    Cloud(FMath::Lerp(From, P, .6), 46. + 62. * Age * B.Power, .16 * Swell(Age, 0., .18, .3, 1.1), I * .37);
            }
        // The gust before the blade runs over the lake toward the hero.
        if (T > 10.3 && T < 12.2)
            for (int I = 0; I < 34; ++I)
            {
                const double U = (T - 10.3 - .5 * Pick.FRand()) / 1.2, Y = Pick.FRandRange(-1700., 1700.);
                if (U > 0. && U < 1.)
                    Cloud(V(FMath::Lerp(4600., -500., U), Y, 40. + 60. * Pick.FRand()), 170. + 240. * U, .1 * sin(Pi * U), I * .61);
            }
        // Water runs off the wings for a moment, slower and slower.
        if (T > Haul && T < 24.)
            for (int I = 0; I < 170; ++I)
            {
                const double Start = Haul + .3 + 5. * FMath::Square(Pick.FRand()), Age = T - Start, S = I % 2 ? 1. : -1.;
                const V From = Back(H) + V(Pick.FRandRange(-90., -20.), S * Pick.FRandRange(60., 390.), Pick.FRandRange(-60., 120.));
                const V P = From - Up * (490. * Age * Age);
                if (Age > 0. && P.Z > 0.)
                    Dot(P, 2.1, 0xdcefff, 1.2);
            }
    }

    void Rings(double T, Mesh &Trails) const
    {
        const auto Ripple = [&](V Where, double Age, double Size, double Power) {
            const double U = Age / 2.2;
            if (U <= 0. || U >= 1.)
                return;
            const double R = Size * (.05 + U * (1.7 - .68 * U)), M = Power * (1. - U) * Ease(Age, 0., .11);
            const int Pieces = Size < 100. ? 36 : 96;
            const auto Wave = [&](int J) {
                const double A = Tau * J / Pieces;
                const V Way = Round(A) * (1. + .02 * sin(A * 5. + Age) + .011 * cos(A * 17. - Age * 4.));
                const V P = Where + Way * R;
                return V(P.X, P.Y, Surface(P.X, P.Y, T) + 1.4);
            };
            for (int K = 0; K < Pieces; ++K)
            {
                const V A = Wave(K), B = Wave(K + 1), Out = Round(Tau * (K + .5) / Pieces) * (1.2 + .008 * R);
                Trails.Ribbon(A, B, Out, Out, 0., 0., Finish(0xffffff, 1., 0., M * (.7 + .3 * sin(K * .8 + Age * 8.))));
            }
        };
        const auto &B = Body();
        for (const double Step : Steps)
        {
            const Actor At = this->At(Step);
            Ripple(At.Feet + East * 22. + Across * ((int(At.Steps * 2.) % 2 ? 1. : -1.) * B.LeadAnkle.X), T - Step, 124., .8);
        }
        Ripple(V(8., -B.LeadAnkle.X, 0.), T - Pace - .3, 92., .9);
        Ripple(V(-8., -B.RearAnkle.X, 0.), T - Pace - .55, 92., .8);
        Ripple(V(-28., -B.RearAnkle.X, 0.), T - Knee - .4, 110., 1.2);
        for (int I = 0; I < 5; ++I)
        {
            Ripple(V::ZeroVector, T - Blow - .16 * I, 860., 1.4 - .2 * I);
            Ripple(V::ZeroVector, T - Haul - 1. - .15 * I, 560., 1. - .15 * I);
        }
        // Drops from the wings, while both stand still.
        FRandomStream Pick(77);
        for (int I = 0; I < 26; ++I)
        {
            const V P(Pick.FRandRange(-150., 40.), Pick.FRandRange(-400., 400.), 0.);
            Ripple(P, T - 20.9 - 3.1 * FMath::Square(Pick.FRand()), 44., .7);
        }
    }
    // White water on three cliffs, falling since the fifth film.
    void Falls(double T, Mesh &Glow, Mesh &Mist, V Right, V High) const
    {
        if (T >= Under && T < Quiet)
            return;
        for (const int I : {0, 1, 2})
        {
            const V Foot = Cliff(I) - Cliff(I).GetSafeNormal() * 75., Beside = Up ^ Cliff(I).GetSafeNormal();
            for (int J = 0; J < 44; ++J)
            {
                const double Seed = J * .618034, U = FMath::Frac(T * .31 + Seed), Drop = CliffHigh[I] * .93 * (1. - U * U);
                const V P = Foot + Beside * (52. * sin(J * 2.4)) + Up * Drop;
                Glow.Glow(P, Beside * (24. + 26. * U), Up * (120. + 90. * U), Finish(0xdcebf7, 1., 0., .3 * Ease(U, 0., .08)));
            }
            for (int J = 0; J < 5; ++J)
                Mist.Puff(Foot + Beside * (60. * (J - 2)) + Up * (55. + 22. * sin(T * .7 + J)), Right * (165. + 25. * sin(T + J)), High * 110.,
                          FLinearColor(.66f, .78f, .9f), .13f, float(J + 7 * I));
        }
    }

    // The rope of northern lights. It lies over the shoulder in three turns,
    // slides off, and winds itself round both fists and the grip.
    void DrawRope(double T, const Actor &H) const
    {
        const auto &B = Body();
        const double Arm = B.Reach, Broad = Fit.Broad;
        const FQuat Trunk = FRotator(-H.Lean, H.Twist, H.Bank).Quaternion();
        const V Middle = H.Feet + H.Sway - Up * (50. * H.Kneel) + V(0., 0., B.Ribs.Z - 22. * Arm);
        const V Slant = V(0., .66, .75), Way = H.Steel.RotateVector(SteelAxis);
        const bool Long = Worn.Weapon.Is(TEXT("Spear")) || Worn.Weapon.Is(TEXT("Axe")) || Worn.Weapon.Is(TEXT("Mace"));
        const double Span = Long ? 57. * Arm : 15.;
        constexpr int Parts = 112;
        const auto Shoulder = [&](double U) {
            const double A = Tau * 3. * U + 1.1;
            const V Loop = Slant * (sin(A) * (54. + 3.5 * Broad) * Arm) + East * (cos(A) * (27. + 3. * Broad) * Arm) +
                           V(0., .75, -.66) * (13. * (U - .5) * 2.);
            return Middle + Trunk.RotateVector(Loop);
        };
        const auto Fists = [&](double U) {
            const double A = Tau * (Long ? 7. : 3.) * U, Coil = U < .86 ? 1. : 0.;
            const V Out = Way.GetSafeNormal(), Beside = (Out ^ East).GetSafeNormal(), Over = Beside ^ Out;
            const V At = H.Hilt + Out * FMath::Lerp(-7., Span, FMath::Min(1., U / .86));
            if (Coil > 0.)
                return At + (Beside * cos(A) + Over * sin(A)) * ((Long ? 7. : 8.8) * FMath::Lerp(1., Arm, .6));
            // The end hangs down and swings.
            const double Hang = (U - .86) / .14;
            return At - Up * (9. + 92. * Hang) + V(5., 9., 0.) * (Hang * sin(T * 2.1 + Hang));
        };
        const auto Place = [&](double U) {
            // One end leads and the rest follows it round.
            const double On = Ease(T, Bind + .15 + .75 * (1. - U), Bind + .8 + .75 * (1. - U));
            const double Off = Ease(T, 28.3 + .5 * U, 28.95 + .5 * U), Tied = On * (1. - Off);
            const V A = Shoulder(U), C = Fists(U);
            return FMath::Lerp(A, C, Tied) + (East * 34. + Up * 21.) * sin(Pi * Tied);
        };
        Mesh M(false);
        TArray<V> Line;
        for (int I = 0; I <= Parts; ++I)
            Line.Add(Place(double(I) / Parts));
        Braid(M, Line, 22);
        M.Apply(Rope, Paint);
    }

    void Dress(double Now, Shot &Out) override
    {
        const double T = Now < 0. ? 0. : Lines.Story(Now);
        Actor &H = Out.Hero;
        H.Gear = T < Pour ? &Before : &Worn;
        Hands(T, H);
        Effects(T, Out);
    }
};
} // namespace StarGiant

static const Billing AscensionIXBilling(TEXT("AscensionIX"), TEXT("The giant of stars"), TEXT("A star has moved."),
    []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<StarGiant::AscensionIX, ESPMode::ThreadSafe>(); });
} // namespace Cinema

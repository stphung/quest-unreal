#include "Physique.h"
#include "Gloves.h"

// The equipment is cut once, on Rowan. A pattern carries each finished part
// onto another figure, so seams, straps and layers keep their order and all
// 33 items fit without a second set of models.
namespace Meadow
{
namespace
{
// One level of the body. Heights and depths are in centimeters in the rest
// pose. Axis is the middle of Rowan's section and Shift is where it moves.
struct Station
{
    double Z, To, Axis, Shift, Wide, Deep;
};

// Hermite slopes that never overshoot a level. A straight blend would leave
// a visible crease across polished steel at every station.
class Pattern
{
    static constexpr int Fields = 5;
    struct Level
    {
        double Z, Value[Fields], Slope[Fields];
    };
    TArray<Level> Levels;

  public:
    Pattern(std::initializer_list<Station> Stations)
    {
        for (const Station &S : Stations)
            Levels.Add({S.Z, {S.To, S.Axis, S.Shift, S.Wide, S.Deep}, {}});
        const int Last = Levels.Num() - 1;
        for (int I = 0; I <= Last; ++I)
            for (int F = 0; F < Fields; ++F)
            {
                auto Rise = [&](int J) {
                    return (Levels[J + 1].Value[F] - Levels[J].Value[F]) / (Levels[J + 1].Z - Levels[J].Z);
                };
                const double Below = Rise(FMath::Max(I - 1, 0)), Above = Rise(FMath::Min(I, Last - 1));
                Levels[I].Slope[F] = Below * Above <= 0 ? 0 : 2 * Below * Above / (Below + Above);
            }
    }

    V Fit(V P) const
    {
        int I = 0;
        while (I < Levels.Num() - 2 && P.Z > Levels[I + 1].Z)
            ++I;
        const Level &A = Levels[I], &B = Levels[I + 1];
        const double Span = B.Z - A.Z, Raw = (P.Z - A.Z) / Span, T = FMath::Clamp(Raw, 0., 1.);
        double At[Fields];
        for (int F = 0; F < Fields; ++F)
            At[F] = FMath::CubicInterp(A.Value[F], A.Slope[F] * Span, B.Value[F], B.Slope[F] * Span, T);
        // Beyond the last level only the height keeps moving.
        const double Past = (Raw - T) * Span * (Raw < 0 ? A.Slope[0] : B.Slope[0]);
        return V(P.X * At[3], At[2] + (P.Y - At[1]) * At[4], At[0] + Past);
    }
};

// Aspen stands 230 cm to Rowan's 238 with the same leg length, a smaller head and a finer frame.
// Her shoulders are narrow, her waist is high and her hips are as wide as her shoulders. Each level
// clears her shirt by about as much as it clears his.
const Pattern &AspenTorso()
{
    static const Pattern Cut{{84, 90, -2, 2.5, .70, .66},       {94, 100, -1, 2, .73, .61},
                             {104, 110, .3, 1, .755, .58},     {113, 118, 1, .6, .75, .52},
                             {121, 126, 1, 1, .71, .47},        {129, 133.5, 1.3, 2.6, .615, .49},
                             {137, 140.5, 1.6, 3.8, .52, .53},  {145, 147, 2, 4.8, .55, .665},
                             {153, 154, 2.8, 6.4, .57, .745},   {161, 161, 4.5, 7, .545, .79},
                             {169, 168, 6.3, 6.6, .49, .755},   {176, 175, 6.5, 4.8, .47, .68},
                             {181, 181.5, 6.2, 3.6, .51, .60},  {187, 186, 5.4, 2.8, .49, .55},
                             {192, 189.5, 5.6, 3.8, .44, .43},  {200, 193.5, 6.5, 5.6, .43, .41},
                             {210, 198, 7, 7, .43, .41}};
    return Cut;
}

const Pattern &AspenHead()
{
    static const Pattern Cut{{186, 185, 6, 4, .50, .50},           {193, 190, 7.5, 6, .62, .60},
                             {199, 194.6, 10, 8.4, .76, .76},      {208, 202, 13, 10.4, .83, .83},
                             {217, 209, 13.4, 10.6, .85, .84},     {229, 219.4, 13.4, 10.6, .855, .85},
                             {241, 230, 13.4, 10.4, .855, .85},    {250, 238, 12, 9.2, .855, .85}};
    return Cut;
}

// The cut above makes room for a full bust. This rounds it. Straps and plates bridge the valley
// between, as pulled leather and hammered steel do.
V Bust(V P, double Front)
{
    // Round forms with a soft edge, fuller below and longer above.
    const double Height = P.Z - 164, Side = FMath::Abs(P.X) - 6.5;
    const double Ring = sqrt(FMath::Square(Side / (Side > 0 ? 8. : 10.)) +
                             FMath::Square(Height / (Height > 0 ? 12. : 8.)));
    const double Dome = 1 - FMath::Pow(Ring, 2.3);
    const double Swell = 1.6 * FMath::Pow(.5 * (Dome + sqrt(Dome * Dome + .02)), .78) *
                         FMath::SmoothStep(.5, 9., Front);
    P.X += (P.X < 0 ? -.10 : .10) * Swell * FMath::SmoothStep(4., 13., FMath::Abs(P.X));
    P.Y += Swell;
    return P;
}

// She stands with the sword arm drawn back, which rounds the shoulder blade behind it.
V Blade(V P)
{
    const double Round = FMath::SmoothStep(140., 150., P.Z) * (1 - FMath::SmoothStep(172., 186., P.Z)) *
                         FMath::SmoothStep(1., 9., -P.X) * FMath::SmoothStep(-4., 5., -P.Y);
    return P - V(1.8, 2.2, 0) * Round;
}
} // namespace

const Physique &Build(Figure Body)
{
    static const Physique Rowan{TEXT("Rowan"),  {0, 5, 158},   {0, 11, 201},  {0, -5, 197}, {-29, -3, 178},
                                {25, 10, 175},  1.,            {-17, -14, 62}, {17, 36, 62}, {-21, -34, 13},
                                {21, 28, 13},   1.,            1.74,          false,        false,
                                {-10, 35, 214}, {-6.15, -.06, .28}, 1.};
    static const Physique Aspen{TEXT("Aspen"),  {0, 3.2, 160}, {0, 8.6, 197.5}, {0, -3.5, 189}, {-13.6, -1.6, 181.5},
                                {13.9, 6.6, 179.5}, .861,      {-12, -12, 62}, {12, 32, 62}, {-14, -30, 13},
                                {14, 25, 13},   .62,           3.3,           true,         true,
                                {-8.4, 28.7, 206.7}, {-5.55, -2.5, 0}, .66};
    return Body == Figure::Aspen ? Aspen : Rowan;
}

// A fifth larger than life beside each body, with the proportions of a
// real hand, so that fingers still read across the road.
const Hand::Build &Palm(Figure Body)
{
    static const Hand::Build Rowan{30., 1., 1., 1., .375, 1., 14.}, Aspen{24.4, .93, .92, 2.2, .375, .87, 14.};
    return Body == Figure::Aspen ? Aspen : Rowan;
}

// The first two are the skin of rowan.py and aspen.py, so that hand and arm are one.
const Complexion &Tone(Figure Body)
{
    static const Complexion Rowan{{0xcd865a, .62}, {0x96452f, .66}, {0xcf8b70, .36}, {0xe6bfa2, .36}},
        Aspen{{0xf4b997, .58}, {0xd98a72, .62}, {0xf3b3a0, .34}, {0xfbe3d6, .34}};
    return Body == Figure::Aspen ? Aspen : Rowan;
}

// How far each forearm runs beyond the wrist, to the shaft in the old fist.
// The sleeve and the bracer end where the hand begins.
namespace
{
double Sleeve(Figure Body, double Length)
{
    // The crease of the wrist, with room for it to turn.
    return Length - Palm(Body).Seat * Palm(Body).Long * 1.06 + .035 * Palm(Body).Long;
}
// Leave the cuff as it is and gather the last part toward the wrist.
V Gather(V P, const V &Axis, double Length, double End, double Slim)
{
    const double Along = P | Axis, From = Length * .36;
    const V Off = P - Axis * Along;
    const double T = FMath::Max(0., (Along - From) / (Length - From));
    return Axis * (Along <= From ? Along : From + (End - From) * T) + Off * FMath::Lerp(1., Slim, FMath::SmoothStep(.1, 1., T));
}
} // namespace

FVector Physique::Hand(const FVector &Target, bool Right) const
{
    const Physique &Author = Build(Figure::Rowan);
    if (this == &Author)
        return Target;
    return Right ? SwordArm + (Target - Author.SwordArm) * Reach : GuardArm + (Target - Author.GuardArm) * Reach;
}

namespace
{
FQuat About(const FVector &Axis, double Degrees) { return FQuat(Axis, FMath::DegreesToRadians(Degrees)); }
double Between(const FVector &Axis, const FVector &From, const FVector &To)
{
    const FVector A = FVector::VectorPlaneProject(From, Axis), B = FVector::VectorPlaneProject(To, Axis);
    return FMath::RadiansToDegrees(atan2((A ^ B) | Axis, A | B));
}
// This agrees with small turns and is zero again half way around, so nothing snaps there.
double Yield(double Turn) { return FMath::RadiansToDegrees(sin(FMath::DegreesToRadians(Turn))); }
}

FQuat Rotate(bool Right, const FVector &U, const FVector &V, const FQuat &Swing, const FVector &Way,
             const FVector &Along, FVector &Crook)
{
    // The way the elbow folds in the guard, from the way it folds at rest.
    const double Guard = Right ? 29. : 14.;
    const FVector Axis = Way.GetSafeNormal(), Fold = Swing.RotateVector(U ^ V);
    const FQuat Turn = About(Axis, Yield(Between(Axis, Fold, Way ^ Along) - Guard));
    const FVector Hinge = FQuat::FindBetweenVectors(Way, Along) * Turn * About(Axis, Guard) * Fold;
    Crook = Hinge ^ Along;
    return Turn;
}

Forearm Pronate(bool Right, const FVector &U, const FVector &V, const FVector &Rest, const FVector &Heel,
                const FVector &Crook, const FVector &Elbow, const FVector &Fist, FQuat Hand, const FVector &Handle,
                double Holds)
{
    // An elbow is a hinge. The thumb rests at Ease from the way it bends.
    const double Ease = Right ? -50. : 10., Share = .35;
    FVector Thumb = Handle.GetSafeNormal();
    {
        // A strike turns the weapon further than any wrist. Let the fist slide around the handle
        // until its wrist is on the side of the elbow.
        const FVector Axis = (Fist - Elbow).GetSafeNormal();
        Hand = About(Thumb, Between(Thumb, Hand.RotateVector(Heel), Elbow - Fist)) * Hand;
        // What is left is the bend of the wrist and the turn of the forearm. An empty hand
        // follows the arm. One that holds on gives way before the skin is wrung.
        const FVector Back = Hand.RotateVector(Heel).GetSafeNormal();
        const double Bend = FMath::RadiansToDegrees(acos(FMath::Clamp(-(Back | Axis), -1., 1.)));
        const double Turn = FMath::UnwindDegrees(Between(Axis, Crook, Thumb) - Ease);
        const double Kept = Yield(Turn) * FMath::Lerp(.2, 1., Holds);
        const double Bent = FMath::Lerp(.35 * Bend, FMath::Min(Bend, 45.) + .3 * FMath::Max(0., Bend - 45.), Holds);
        // A closed grip can turn around its shaft, but tilting across it
        // drives the little finger into the pommel and opens the thumb.
        const FQuat Loose = About(Axis, Kept - Turn) * About((Back ^ -Axis).GetSafeNormal(), Bend - Bent);
        const FQuat Relief = FQuat::Slerp(Loose, FQuat::Identity, Holds);
        Hand = Relief * Hand;
        Thumb = Relief.RotateVector(Thumb);
    }
    const FVector Wrist = Fist + Hand.RotateVector(Heel), Axis = (Wrist - Elbow).GetSafeNormal();
    const FQuat Straight = FQuat::FindBetweenVectors(Hand.RotateVector(Rest), Elbow - Wrist);
    const double Turn = Between(Axis, Crook, Straight.RotateVector(Thumb)) - Ease;
    const FQuat Made = FRotationMatrix::MakeFromXY(V, U ^ V).ToQuat();
    return {Hand, Straight * Hand,
            About(Axis, Share * Yield(Turn)) * FRotationMatrix::MakeFromXY(Axis, Axis ^ Crook).ToQuat() * Made.Inverse(),
            Wrist};
}

void Traveler::Fit(const Outfit &Gear, bool Filmed)
{
    const Figure Body = Gear.Body;
    if (Filmed)
        return;
    const V Cross = V(-10.8, 32.7, 33.4).GetSafeNormal();
    const double Scale = Body == Figure::Aspen ? .865 : 1.;
    Vambrace.Reshape([&](V P) { return Gather(P, V::RightVector, 48., Sleeve(Body, 48. * Scale) / Scale, .80); });
    // Gather past this fitting reference to leave the turning wrist clear.
    // Fitting to the full 47.97 cm stem would extend the cuff by 3.01 cm or 2.45 cm.
    constexpr double CuffReference = 40.76;
    OffHand.Reshape([&](V P) { return Gather(P, Cross, CuffReference, Sleeve(Body, CuffReference * Scale) / Scale, .80); });
    if (Body != Figure::Aspen)
    {
        FitWeapon(Gear.Weapon, 1.);
        return;
    }
    const Pattern &Torso = AspenTorso(), &Skull = AspenHead();
    auto Trunk = [&](V P) {
        const V Q = Torso.Fit(P);
        return Blade(Bust(Q, Q.Y - 2.2));
    };
    Chest.Reshape(Trunk);
    Legs.Reshape(Trunk);
    Headgear.Reshape([&](V P) { return Skull.Fit(P); });
    // Sleeves and plates are local to their joints. Slim the limb and keep
    // its proportion of the shorter reach.
    Shoulder.Reshape([](V P) { return P * .42; });
    Arm.Reshape([](V P) { return V(P.X * .55, P.Y * .55, P.Z * .86); });
    Vambrace.Reshape([](V P) { return V(P.X * .47, P.Y * .865, P.Z * .47); });
    OffHand.Reshape([](V P) {
        const V Axis = V(-10.8, 32.7, 33.4).GetSafeNormal();
        const V Along = Axis * (P | Axis);
        return Along * .865 + (P - Along) * .47;
    });
    // Scale the cross section, never the cant or the distance to the
    // point. Keep the whole sliding support grip inside the smaller hand.
    static constexpr double Palm = .60;
    const bool Pike = Gear.Weapon.Is(TEXT("Spear")), Long = Gear.Weapon.Is(TEXT("Greatsword"));
    const V Axis = Pike ? LanceAxis.GetSafeNormal() : V::UpVector;
    FitWeapon(Gear.Weapon, Palm);
    Weapon.Reshape([=](V P) {
        const double Z = P | Axis;
        // The spear hand can slide to 84 cm. Allow the fingers ahead
        // of the palm to close before flaring out under the langets.
        const double Grip = Pike ? 90. : Long && Z < 0. ? 36. : 11.;
        const double Slim = FMath::Lerp(Palm, .84, FMath::SmoothStep(Grip, Grip + 8., FMath::Abs(Z)));
        return Axis * Z + (P - Axis * Z) * Slim;
    });
    // The stance is narrower but the footwork, ankles and soles match.
    for (int S : {-1, 1})
    {
        const V Ankle = Build(Figure::Rowan).Ankle(S > 0), Knee = Build(Figure::Rowan).Knee(S > 0);
        const V Heel = Build(Body).Ankle(S > 0), Bend = Build(Body).Knee(S > 0);
        const auto Last = [](double Along) { return FMath::Lerp(.57, .46, FMath::SmoothStep(4., 34., Along)); };
        (S > 0 ? LeadBoot : RearBoot).Reshape([=](V P) {
            return V(Heel.X + (P.X - Ankle.X) * Last(P.Y - Ankle.Y), Heel.Y + (P.Y - Ankle.Y) * .62, P.Z * (P.Z > 0 ? .76 : 1.));
        });
        (S > 0 ? LeadShin : RearShin).Reshape([=](V P) {
            const double T = (P.Z - 13) / 49, Slim = FMath::Lerp(.53, .57, FMath::SmoothStep(16., 42., P.Z));
            const V From = FMath::Lerp(Ankle, Knee, T), To = FMath::Lerp(Heel, Bend, T);
            return V(To.X + (P.X - From.X) * Slim, To.Y + (P.Y - From.Y) * Slim, P.Z);
        });
    }
}
} // namespace Meadow

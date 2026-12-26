#include "Physique.h"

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

// Aspen stands 230 cm to Rowan's 238 with the same leg length, a smaller
// head and a finer frame. Belt and straps close on her waist and ribs.
const Pattern &AspenTorso()
{
    static const Pattern Cut{{84, 92, -2, 1.5, .60, .56},      {104, 110, .3, .5, .58, .455},
                             {114, 118.5, 1, .5, .57, .445},   {124, 127, 1, 1.7, .585, .475},
                             {131, 136, 1.4, 2.6, .525, .435},  {140, 145, 1.7, 2.3, .52, .465},
                             {150, 155, 2.3, 2.3, .525, .495}, {160, 165, 4.3, 2.3, .55, .50},
                             {172, 175, 6.6, 1.8, .535, .485}, {180, 181.5, 6.2, 1.6, .49, .465},
                             {186, 185.5, 5.4, 2, .44, .43},   {192, 189.5, 5.6, 3.8, .43, .42},
                             {200, 193.5, 6.5, 5.6, .43, .41}, {210, 198, 7, 7, .43, .41}};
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

// A full bust under the cloth or plate. The sculpt in aspen.py has the same
// forms. Straps and plates stand slightly proud of them and bridge the
// valley between, as pulled leather and hammered steel do.
V Bust(V P, double Front)
{
    // Round forms with a soft edge, fuller below and longer above.
    const double Height = P.Z - 166.4, Side = FMath::Abs(P.X) - 9.5;
    const double Ring = sqrt(FMath::Square(Side / (Side > 0 ? 9.1 : 15.)) +
                             FMath::Square(Height / (Height > 0 ? 13.2 : 8.3)));
    const double Dome = 1 - FMath::Pow(Ring, 2.3);
    const double Swell = 10.7 * FMath::Pow(.5 * (Dome + sqrt(Dome * Dome + .02)), .78) *
                         FMath::SmoothStep(.5, 9., Front);
    P.X += (P.X < 0 ? -.10 : .10) * Swell * FMath::SmoothStep(4., 13., FMath::Abs(P.X));
    P.Y += Swell;
    return P;
}
} // namespace

const Physique &Build(Figure Body)
{
    static const Physique Rowan{TEXT("Rowan"),  {0, 5, 158},   {0, 11, 201},  {0, -5, 197}, {-29, -3, 178},
                                {25, 10, 175},  1.,            {-17, -14, 62}, {17, 36, 62}, {-21, -34, 13},
                                {21, 28, 13},   1.,            1.74,          false,        false,
                                {-10, 35, 214}, {-6.15, -.06, .28}};
    static const Physique Aspen{TEXT("Aspen"),  {0, 3.2, 160}, {0, 8.6, 197.5}, {0, -3.5, 189}, {-19.2, -1.6, 181.5},
                                {17.6, 6.6, 179.5}, .861,      {-12, -12, 62}, {12, 32, 62}, {-14, -30, 13},
                                {14, 25, 13},   .62,           3.3,           true,         true,
                                {-8.4, 28.7, 206.7}, {-5.55, -2.5, 0}};
    return Body == Figure::Aspen ? Aspen : Rowan;
}

FVector Physique::Hand(const FVector &Target, bool Right) const
{
    const Physique &Author = Build(Figure::Rowan);
    if (this == &Author)
        return Target;
    return Right ? SwordArm + (Target - Author.SwordArm) * Reach : GuardArm + (Target - Author.GuardArm) * Reach;
}

void Traveler::Fit(const Outfit &Gear)
{
    const Figure Body = Gear.Body;
    if (Body != Figure::Aspen)
    {
        FitWeapon(Gear.Weapon, 1.);
        return;
    }
    const Pattern &Torso = AspenTorso(), &Skull = AspenHead();
    auto Trunk = [&](V P) {
        const V Q = Torso.Fit(P);
        return Bust(Q, Q.Y - 2.2);
    };
    Chest.Reshape(Trunk);
    Legs.Reshape(Trunk);
    Headgear.Reshape([&](V P) { return Skull.Fit(P); });
    // Sleeves and plates are local to their joints. Slim the limb and keep
    // its proportion of the shorter reach.
    Shoulder.Reshape([](V P) { return P * .48; });
    Arm.Reshape([](V P) { return V(P.X * .42, P.Y * .42, P.Z * .86); });
    Vambrace.Reshape([](V P) { return V(P.X * .47, P.Y * .865, P.Z * .47); });
    OffHand.Reshape([](V P) {
        const V Axis = V(-8, 21, 34).GetSafeNormal();
        const V Along = Axis * (P | Axis);
        return Along * .862 + (P - Along) * .47;
    });
    // Her palm closes on a finer grip. The blade keeps its length and reach.
    static constexpr double Palm = .60;
    for (auto *Glove : {&RightGlove, &LeftGlove})
        Glove->Reshape([](V P) { return P * Palm; });
    // Scale the cross section, never the cant or the distance to the
    // point. Keep the whole sliding support grip inside the smaller hand.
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

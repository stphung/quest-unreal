#include "Physique.h"
#include "Gloves.h"

// The equipment is cut once, on the original guard. A pattern carries each finished part
// onto another figure, so seams, straps and layers keep their order and all
// 33 items fit without a second set of models.
namespace Meadow
{
namespace
{
// One level of the body. Heights and depths are in centimeters in the rest
// pose. Axis is the middle of the original section and Shift is where it moves.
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

// Positions on the equipment pattern, before fitting either hero.
V BootLast(int Side) { return V(21 * Side, Side > 0 ? 28 : -34, 13); }
V ShinLast(int Side) { return V(17 * Side, Side > 0 ? 36 : -14, 62); }

const Pattern &RowanTorso()
{
    // Gather the coat into the hips. Give the upper chest room, then
    // let the shoulder seams rise to the new clavicles in rowan.py.
    static const Pattern Cut{{84, 100, -2, .2, .65, .62},      {94, 107, -1, .2, .67, .61},
                             {104, 114, .3, .1, .70, .61},      {113, 121, 1, .2, .73, .60},
                             {121, 129, 1, .6, .72, .58},       {129, 136.5, 1.3, 1., .69, .56},
                             {137, 142.5, 1.6, 1.4, .68, .56}, {145, 150, 2, 1.8, .70, .60},
                             {153, 160, 2.8, 2.5, .72, .65},    {161, 171, 4.5, 3.5, .73, .68},
                             {169, 181, 6.3, 4.6, .71, .69},    {176, 190, 6.5, 4.4, .71, .67},
                             {181, 195, 6.2, 4.3, .72, .66},    {187, 200, 5.4, 4.9, .69, .65},
                             {192, 204, 5.6, 5.2, .67, .62},    {200, 210, 6.5, 6.1, .66, .61},
                             {210, 217, 7, 7, .66, .61}};
    return Cut;
}

// Follow the shirt out from the high waist, across the ribs and over the
// shoulder blades. Both the strap and the armor use the same armholes.
const Pattern &AspenTorso()
{
    static const Pattern Cut{{84, 90, -2, 2.5, .70, .66},       {94, 100, -1, 2, .73, .61},
                             {104, 110, .3, 1, .755, .58},     {113, 118, 1, .6, .75, .52},
                             {121, 126, 1, 1, .71, .47},        {129, 133.5, 1.3, 2.6, .615, .49},
                             {137, 140.5, 1.6, 3.8, .52, .53},  {145, 147, 2, 5.6, .565, .665},
                             {153, 154, 2.8, 7.7, .61, .745},   {161, 161, 4.5, 7.5, .64, .80},
                             {169, 168, 6.3, 7.3, .63, .81},    {176, 175, 6.5, 4.6, .59, .77},
                             {181, 181.5, 6.2, 2.1, .55, .68},  {187, 186, 5.4, 1.5, .50, .63},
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
    static const Physique Rowan{TEXT("Rowan"), {0, 5, 158}, {0, 9, 210}, {0, -4, 207}, {-24, -2, 194},
                                {22, 8, 192}, .84, {-13.5, -12.396, 64.344}, {13.5, 24.498, 68.594}, {-16, -34, 13},
                                {16, 28, 13}, .79, 1.2528, false,
                                {-7.2, 26.28, 219.36}, {-4.428, -.0432, .2016}, .78};
    static const Physique Aspen{TEXT("Aspen"),  {0, 3.2, 160}, {0, 8.6, 197.5}, {0, -3.5, 189}, {-13.6, -1.6, 181.5},
                                {13.9, 6.6, 179.5}, .861,      {-12, -12, 66}, {12, 32, 66}, {-14, -30, 13},
                                {14, 25, 13},   .575,          3.3,           true,
                                {-8.4, 28.7, 206.7}, {-5.55, -2.5, 0}, .66};
    return Body == Figure::Aspen ? Aspen : Rowan;
}

// Keep the fingers legible across the road. The grip-to-wrist offsets
// in the sculpt come from these hands closing on the two guard radii.
const Hand::Build &Palm(Figure Body)
{
    // Aspen's shorter palm still meets the same forearm. Seat a handle
    // nearer the knuckles so the little finger can wrap the pail bar.
    static const Hand::Build Rowan{24., 1., 1., 1., .375, 1., 14., 1.}, Aspen{20.8, .93, .92, 1.28, .415, .97, 14., .08};
    return Body == Figure::Aspen ? Aspen : Rowan;
}

// The first two are the skin of rowan.py and aspen.py, so that hand and arm are one.
const Complexion &Tone(Figure Body)
{
    static const Complexion Rowan{{Grain::Skin, 0xcd865a, .62}, {Grain::Skin, 0x96452f, .66},
                                  {Grain::Skin, 0xcf8b70, .36, 0, .035}, {Grain::Skin, 0xe6bfa2, .36, 0, .035}},
        Aspen{{Grain::Skin, 0xf4b997, .58}, {Grain::Skin, 0xd98a72, .62},
              {Grain::Skin, 0xe59e8e, .49, 0, .035}, {Grain::Skin, 0xf1bbab, .47, 0, .035}};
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
    // Targets are authored relative to the original guard, independently
    // of the shoulder positions on either fitted hero.
    const FVector SwordSocket{-29, -3, 178}, GuardSocket{25, 10, 175};
    return Right ? SwordArm + (Target - SwordSocket) * Reach : GuardArm + (Target - GuardSocket) * Reach;
}

namespace
{
void FitRowan(Mesh &Chest, Mesh &Legs, Mesh &Headgear, const Outfit &Gear)
{
    const Pattern &Torso = RowanTorso();
    const auto Trunk = [&](V P) { return Torso.Fit(P); };
    // The padded jack in Harness follows the ribs as a single piece.
    // Leave room for the moving shirt at the small of Rowan's back
    // and above the belt when he bends or turns through a cut.
    const bool Padded = Gear.Armor.Is(TEXT("Leather Armor")) || Gear.Armor.Is(TEXT("Chain Mail")) ||
                        Gear.Armor.Is(TEXT("Scale Mail"));
    const bool Plated = Gear.Armor.Is(TEXT("Plate Mail")) || Gear.Armor.Is(TEXT("Asprika"));
    Chest.Reshape([&](V P) {
        V Q = Trunk(P);
        if (Padded)
        {
            const double Band = FMath::SmoothStep(136., 145., Q.Z) * (1. - FMath::SmoothStep(180., 191., Q.Z));
            const double Back = (4.2 - .53 * FMath::SmoothStep(148., 154., Q.Z)) * (1. - FMath::SmoothStep(-7., 2., Q.Y));
            const double Hem = FMath::SmoothStep(138., 145., Q.Z) * (1. - FMath::SmoothStep(150., 163., Q.Z));
            const double Front = FMath::SmoothStep(165., 181., Q.Z) * (1. - FMath::SmoothStep(185., 198., Q.Z));
            Q.X *= 1. + .104 * Band;
            Q.Y += (3.64 * Hem + 1.83 * Front) * FMath::SmoothStep(4., 12., Q.Y) - Back * Band;
        }
        else if (Plated)
        {
            // The rigid backplate meets the same shirt just above the belt.
            const double Back = FMath::SmoothStep(135., 145., Q.Z) * (1. - FMath::SmoothStep(162., 178., Q.Z))
                              * FMath::SmoothStep(-1., 8., -Q.Y);
            Q.X *= 1. + .088 * Back;
            Q.Y -= 2.8 * Back;
        }
        return Q;
    });
    Legs.Reshape(Trunk);
    Headgear.Reshape([](V P) { return Build(Figure::Rowan).Skull + (P - V(0, 11, 201)) * .72; });
}

void FitAspen(Mesh &Chest, Mesh &Legs, Mesh &Headgear, const Outfit &Gear)
{
    const Pattern &Torso = AspenTorso(), &Skull = AspenHead();
    auto Trunk = [&](V P) {
        const V Q = Torso.Fit(P);
        return Blade(Bust(Q, Q.Y - 2.2));
    };
    // Follow the shirt from the small of the back into the seat. Stop
    // at the side seam so the sword can hang against the outside plate.
    const bool Armored = Gear.Armor.Worn();
    const bool Travel = !Armored && !Gear.Ring.Is(TEXT("Megingjord"));
    auto Back = [](V P) {
        const double Rear = FMath::SmoothStep(0., 12., -P.Y) * (1. - FMath::SmoothStep(16., 24., FMath::Abs(P.X)));
        return Rear * FMath::SmoothStep(95., 123., P.Z) * (1. - FMath::SmoothStep(139., 165., P.Z));
    };
    const bool Rigid = Gear.Armor.Is(TEXT("Plate Mail")) || Gear.Armor.Is(TEXT("Asprika"));
    Chest.Reshape([&](V P) {
        V Q = Trunk(P);
        Q.Y -= (Armored ? 4.1 : 5.6) * Back(Q);
        if (Armored)
        {
            // Round the whole front out to the armholes. A narrow
            // breastplate can clear the seam and still cut into the shirt
            // just behind the clasp when the arm comes forward.
            const double Rise = FMath::SmoothStep(151., 164., Q.Z) * (1. - FMath::SmoothStep(178., 193., Q.Z));
            const double Front = Rise * FMath::SmoothStep(1., 17., Q.Y);
            Q.X *= 1. + .17 * Front;
            Q.Y += 1.6 * Front;
            // Draw in the lower ribs and keep the trim seated on the panel.
            const double Ribs = FMath::SmoothStep(141., 153., Q.Z) * (1. - FMath::SmoothStep(155., 166., Q.Z));
            Q.Y -= ((Rigid ? .1 : .075) * Rise + .22 * Ribs) * FMath::Max(0., Q.Y - 12.);
        }
        else
        {
            // Strap, stitching and buckle follow one arc over the cloth.
            const double Arch = FMath::SmoothStep(155., 164., Q.Z) * (1. - FMath::SmoothStep(173., 186., Q.Z));
            Q.Y += 5.24 * Arch * FMath::SmoothStep(8., 15., Q.Y) * (1. - .22 * FMath::SmoothStep(-7., 1., Q.X));
            if (Travel)
            {
                // Overlap the shorter riding coat as the chest turns.
                // Keep the pouch clear of the swinging hand.
                const double Band = FMath::SmoothStep(126., 138., Q.Z) * (1. - FMath::SmoothStep(142., 151., Q.Z))
                                    * (1. - FMath::SmoothStep(20., 28., Q.Size2D()));
                Q.X *= 1. + .08 * Band;
                Q.Y *= 1. + .08 * Band;
                Q.Z -= 2.4 * Band;
            }
        }
        return Q;
    });
    // Turn the wide hip plates in toward the narrower stance. Compress
    // only their outside and leave the centre vent and buckle alone.
    Legs.Reshape([&](V P) {
        V Q = Trunk(P);
        if (Armored)
        {
            const double Side = FMath::Abs(Q.X) - 21.;
            const double Inset = .62 * (Side > 2. ? Side : FMath::Square(FMath::Max(0., Side + 2.)) / 8.);
            Q.X += Q.X < 0. ? Inset : -Inset;
        }
        Q.Y -= (Armored ? 7.8 : 7.) * Back(Q);
        // Bow the front panels over the shirt below the buckle. Fade
        // into the sides before the hand and the scabbard pass them.
        const double Front = FMath::SmoothStep(6., 14., Q.Y) * (1. - FMath::SmoothStep(6., 16., FMath::Abs(Q.X)));
        const double Fold = FMath::SmoothStep(107., 125., Q.Z) * (1. - FMath::SmoothStep(129., 141., Q.Z));
        Q.Y += 3.25 * Front * Fold;
        if (Armored)
        {
            // Ease the left panel over the leading thigh. Turn in the
            // front edge under the fingertips as the hand swings past.
            const double Hip = FMath::SmoothStep(13., 22., Q.X) * (1. - FMath::SmoothStep(108., 130., Q.Z));
            const double Forward = Q.Y - 2. * (1. - FMath::SmoothStep(95., 111., Q.Z));
            Q.X += 2.4 * Hip * (1. - FMath::SmoothStep(5., 13., Forward));

            // The lower split clears the advancing thigh by turning back
            // under the fingers. Move its piping and lining together.
            const double Hem = FMath::SmoothStep(13., 22., Q.X) * (1. - FMath::SmoothStep(91., 111., Q.Z));
            Q.X += 3. * Hem * FMath::SmoothStep(-5., 6., Q.Y);
            Q.Y -= 2.5 * Hem * FMath::SmoothStep(1., 10., Q.Y);

            // Tilt the sword-side tasset from the belt. Leave its high
            // rear corner close to the body for the sheathed blade.
            const double Corner = FMath::SmoothStep(98., 107., Q.Z) * (1. - FMath::SmoothStep(-12., -5., Q.Y));
            const double Swing = .19 * (120. - Q.Z) * (1. - FMath::SmoothStep(105., 120., Q.Z));
            Q.X -= Swing * FMath::SmoothStep(12., 21., -Q.X) * (1. - .8 * Corner);
        }
        else if (Travel)
        {
            // Ease the back seams only. A wider skirt at the sides would
            // swing into the sword and the hanging hand.
            const double Panel = FMath::SmoothStep(125., 135., Q.Z) * (1. - FMath::SmoothStep(138., 144., Q.Z))
                                 * FMath::SmoothStep(2., 8., FMath::Abs(Q.X)) * FMath::SmoothStep(5., 10., -Q.Y);
            Q.X *= 1. + .16 * Panel;
            Q.Y *= 1. + .16 * Panel;
        }
        if (!Armored)
        {
            // Let out the rolled hem behind the leading thigh. Just above
            // it, tuck the side seam under the forearm as the foot lifts.
            const double Left = FMath::SmoothStep(11., 20., Q.X);
            const double Lip = Left * FMath::SmoothStep(0., 7., -Q.Y) * (1. - FMath::SmoothStep(119., 128., Q.Z));
            const double Tuck = Left * (1. - FMath::SmoothStep(1., 14., FMath::Abs(Q.Y)))
                                * FMath::SmoothStep(120., 124., Q.Z) * (1. - FMath::SmoothStep(129., 138., Q.Z));
            Q.X += 1.3 * Lip - 1.5 * Tuck;
            Q.Y -= Lip;
        }
        return Q;
    });
    Headgear.Reshape([&](V P) { return Skull.Fit(P); });
}
} // namespace

void Traveler::Fit(const Outfit &Gear, bool Filmed)
{
    const Figure Body = Gear.Body;
    if (Filmed)
        return;
    const V Cross = V(-10.8, 32.7, 33.4).GetSafeNormal();
    const double Scale = Body == Figure::Aspen ? .865 : Build(Body).Reach;
    Vambrace.Reshape([&](V P) { return Gather(P, V::RightVector, 48., Sleeve(Body, 48. * Scale) / Scale, .80); });
    // Gather past this fitting reference to leave the turning wrist clear.
    // Fitting to the full 47.97 cm stem would extend the cuff by 3.01 cm or 2.45 cm.
    constexpr double CuffReference = 40.76;
    OffHand.Reshape([&](V P) { return Gather(P, Cross, CuffReference, Sleeve(Body, CuffReference * Scale) / Scale, .80); });
    const bool Male = Body == Figure::Rowan;
    if (Male)
        FitRowan(Chest, Legs, Headgear, Gear);
    else
        FitAspen(Chest, Legs, Headgear, Gear);

    // Sleeve and plate coordinates are local to their own joints.
    const double Upper = Male ? .73 : .55, Lower = Male ? .71 : .47;
    // The unarmored saddle sits over a gathered sleeve. Keep it narrow
    // across the shoulders and leave room for the folds front and back.
    const bool Rolled = Male && !Gear.Armor.Worn();
    Shoulder.Reshape([=](V P) {
        // Extend the lower lip along the arm while keeping the crown at the same height.
        if (Male)
            return Rolled ? V(.735 * P.X - .75, .77 * P.Y, .83 * P.Z) : P * .66;
        // Seat the cap over the wider sleeve without lifting the neck edge.
        return V(.515 * P.X, .53 * P.Y, .49 * P.Z - .5);
    });
    Arm.Reshape([=](V P) {
        if (Rolled)
            return V(.88 * P.X - 1., .88 * P.Y + 1.9, P.Z * Scale);
        // The strap on Aspen's sword arm follows the front of the
        // gathered sleeve. Leave the elbow cup on the joint.
        const double Facing = Male ? 0. : 1.75 * (1. - FMath::SmoothStep(30., 37., -P.Z));
        return V(P.X * Upper, P.Y * Upper + Facing, P.Z * (Male ? Scale : .86));
    });
    Vambrace.Reshape([=](V P) { return V(P.X * Lower, P.Y * Scale, P.Z * Lower); });
    OffHand.Reshape([=](V P) {
        const V Along = Cross * (P | Cross);
        return Along * Scale + (P - Along) * Lower;
    });
    // Scale the cross section, never the cant or the distance to the
    // point. Keep the whole sliding support grip inside the smaller hand.
    // Let Blade trim both bindings to the 3.5 cm radius Rowan grips.
    const double Palm = Male ? .88 : .60;
    const bool Pike = Gear.Weapon.Is(TEXT("Spear")), Long = Gear.Weapon.Is(TEXT("Greatsword"));
    const V Axis = Pike ? LanceAxis.GetSafeNormal() : V::UpVector;
    FitWeapon(Gear.Weapon, Palm);
    Weapon.Reshape([=](V P) {
        const double Z = P | Axis;
        // The spear hand can slide to 84 cm. Allow the fingers ahead
        // of the palm to close before flaring out under the langets.
        const double Grip = Pike ? 90. : Long && Z < 0. ? 36. : 11.;
        const double Slim = FMath::Lerp(Palm, Male ? 1. : .84, FMath::SmoothStep(Grip, Grip + 8., FMath::Abs(Z)));
        return Axis * Z + (P - Axis * Z) * Slim;
    });
    // The stance is narrower but the footwork, ankles and soles match.
    for (int S : {-1, 1})
    {
        const V Ankle = BootLast(S), Knee = ShinLast(S);
        const V Heel = Build(Body).Ankle(S > 0), Bend = Build(Body).Knee(S > 0);
        const bool Shod = Gear.Boots.Worn();
        const auto Last = [Male, Shod](double Along) {
            if (Male)
                return FMath::Lerp(.70, .64, FMath::SmoothStep(4., 34., Along));
            return FMath::Lerp(Shod ? .57 : .48, Shod ? .46 : .37, FMath::SmoothStep(4., 34., Along));
        };
        (S > 0 ? LeadBoot : RearBoot).Reshape([=](V P) {
            return V(Heel.X + (P.X - Ankle.X) * Last(P.Y - Ankle.Y), Heel.Y + (P.Y - Ankle.Y) * Build(Body).Foot,
                     P.Z * (P.Z > 0 ? (Male ? .86 : .76) : 1.));
        });
        (S > 0 ? LeadShin : RearShin).Reshape([=](V P) {
            const double T = (P.Z - Ankle.Z) / (Knee.Z - Ankle.Z);
            const V From = FMath::Lerp(Ankle, Knee, T), To = FMath::Lerp(Heel, Bend, T);
            if (Male)
            {
                const double Width = FMath::Lerp(.67, .76, FMath::SmoothStep(18., 46., P.Z));
                return V(To.X + (P.X - From.X) * Width, To.Y + (P.Y - From.Y) * Width, To.Z);
            }
            // Keep the boot narrow across the ankle but give the high back
            // of the rolled cuff room to clear the calf during toe-off.
            const double Slim = Shod ? FMath::Lerp(.53, .57, FMath::SmoothStep(16., 42., P.Z)) : .47;
            const double Back = FMath::SmoothStep(0., 12., From.Y - P.Y);
            const double Cuff = Back * FMath::SmoothStep(.24, .56, T);
            const double Depth = (Shod ? Slim : .48 + .08 * Back) + (Shod ? .06 : .08) * Cuff;
            return V(To.X + (P.X - From.X) * Slim, To.Y + (P.Y - From.Y) * Depth, To.Z);
        });
    }
}
} // namespace Meadow

#include "Cinema.h"
#include "Async/ParallelFor.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "QuestLandscape.h"
#include "RowanMotion.h"

// The Origin Thread. The six strands draw tight in its hand. Steel breaks
// the grip, the great wheel comes down and the whole causeway falls quiet.
namespace Cinema
{
void LastBossScore(TArray<int16> &Out, double Seconds, double Blow, double Stone, double Rim, double Knee);
namespace
{
constexpr double Blow = 5.8, Stone = 9.45, Rim = 10.02, Knee = 12.1, Rest = 21.;
constexpr double Tau = UE_DOUBLE_PI * 2., Size = 1.13;
const V Up(0., 0., 1.), Right(-1., 0., 0.);

double Echo(double T, double At, double Frequency, double Decay)
{
    const double D = FMath::Max(T - At, 0.);
    return sin(Frequency * D) * exp(-Decay * D);
}

struct LastBoss final : Film
{
    Meadow::Outfit Clothes;
    Mesh Floor, Sky{false}, Dust{false}, Mist{false};
    Bestiary::Form Form;
    UPoseableMeshComponent *Origin = nullptr;
    UMaterialInstanceDynamic *Ash = nullptr;
    UProceduralMeshComponent *Light = nullptr, *Smoke = nullptr, *Shade = nullptr;
    UPointLightComponent *Palm = nullptr, *Coal = nullptr;
    V Tip, Place, Contact, PalmStrike, WheelStrike;
    double Guard = 0.;

    double Length() const override { return Rest; }
    const TCHAR *Title() const override { return TEXT("THE ORIGIN"); }
    double TitleAt() const override { return 19.55; }
    TConstArrayView<Caption> Captions() const override { return {}; }

    void Cast(const Role &Role) override
    {
        Clothes = Role.Again ? Role.Now : Role.Before;
        const auto &W = Clothes.Weapon;
        Tip = W.Is(TEXT("Spear")) ? Meadow::LanceAxis * Meadow::LanceTip :
              W.Is(TEXT("Axe")) ? V(0., 34., 95.) : W.Is(TEXT("Mace")) ? V(0., 14., 102.) : Up * W.BladeEnd();
        // Meet the gem with the working end, even with a long pole.
        Guard = Tip.Size() * .87 + 56. * Measure(Clothes.Body).Reach;
        Form = Bestiary::Identify(TEXT("The Origin"), TEXT(""), true, 50);
    }

    void Draft() override
    {
        ParallelFor(2, [&](int I) {
            if (I)
                return LastBossScore(Sound, Rest + 3.4, Blow, Stone, Rim, Knee);
            Meadow::Country::Build(Floor, Sky, Dust, Mist, 50, 5);
            // Hold the distant thread below the brightness of the one being cut.
            Sky.Retouch(0, [](V P, FLinearColor &Dye, float &Glow) {
                // The vault is a sphere. Cutting on X left a bright circular
                // window behind the combatants, visible from either end.
                if (P.SizeSquared() < FMath::Square(4700.))
                {
                    Dye *= .31f;
                    Glow *= .52f;
                }
            });
            FRandomStream Pick(4361);
            for (int K = 0; K < 2400; ++K)
            {
                const V N = V(Pick.VRand()), P = N * 4200.;
                V A, B;
                N.FindBestAxisVectors(A, B);
                const double R = 1. + 5. * FMath::Pow(Pick.FRand(), 6.);
                Sky.Quad(P - A * R, P + B * R, P + A * R, P - B * R, Finish(K % 7 ? 0xbad8ff : 0xffd891, 1., 0., R * .38), -N);
            }
        });
    }

    // Distance fixes the stride. The feet plant before the shoulders turn.
    void Move(double T, Actor &H) const
    {
        const Measure Body(Clothes.Body);
        const auto &Build = Meadow::Build(Clothes.Body);
        const double Run = Ease(T, 3.83, 5.32), Wind = Swell(T, 3.18, 5.32, 5.38, 5.95);
        const double Drive = Swell(T, 5.27, 5.86, 6.17, 7.49);
        const double Watch = Swell(T, 6.26, 7.58, 8.45, 9.7);
        const double Shield = Swell(T, 9.03, 9.49, 9.86, 11.04);
        const double Down = Ease(T, 11.16, Knee), Rise = Ease(T, 14.6, 17.93);
        const double Weight = Echo(T, Stone, 18., 3.) + .47 * Echo(T, Rim, 22., 4.) + Echo(T, Knee, 14., 4.1);
        double Air = .7 * sin(3.8 * T) * (1. - Ease(T, 3., 4.)) + Wind - Drive + .78 * Watch - Shield;
        for (double At : {Knee + .18, Knee + 1.71, Knee + 3.55, Knee + 6.4})
            Air += 1.16 * Swell(T, At, At + .57, At + .65, At + 1.35) - .61 * Swell(T, At + .68, At + 1.26, At + 1.37, At + 1.76);
        Air += .49 * sin(2.45 * (T - Rest)) * Ease(T, 19., Rest);
        H.Gear = &Clothes;
        H.Feet = V(0., -Guard - 2. * Actor::StepLength * (1. - Run), -3.);
        H.Heading = 90.;
        H.Walk = Swell(T, 3.83, 4.18, 5.05, 5.32);
        H.Steps = 2. * Run;
        H.Kneel = Down;
        H.Breath = Air;
        H.Shrug = 5. * Swell(T, 2.58, 3.46, 3.55, 4.12) + 3. * Wind - 4. * Drive + 5. * Shield - 4. * Down + 2. * Rise - 4. * Weight;
        H.Sway = V(3. - 10. * Wind + 19. * Drive - 11. * Shield + 12. * Down - 9. * Rise + 2. * Weight - Air,
                   2. * sin(T * 1.9) + 9. * Wind - 8. * Drive - 5. * Shield + 4. * Down,
                   -6. - 9. * Wind - 9. * Drive + 5. * Watch - 15. * Shield - 5. * Down + 5. * Rise - 6. * Weight + Air);
        H.Lean = 9. - 11. * Wind + 17. * Drive - 12. * Watch + 18. * Shield + 16. * Down - 21. * Rise + 5. * Weight;
        H.Twist = 5. + 28. * Wind - 32. * Drive + 9. * Watch - 19. * Shield - 13. * Down + 8. * Rise + 2.5 * Air;
        H.Bank = 7. * Wind - 11. * Drive + 9. * Shield + 6. * Down - 6. * Rise + 3. * Weight + sin(2. * T);
        H.Nod = -8. + 15. * Swell(T, 2.35, 2.75, 2.84, 3.72) - 6. * Wind + 7. * Drive - 17. * Watch + 31. * Shield + 26. * Down - 14. * Rise + 4. * Weight - 2. * Air;
        H.Look = -3. - 12. * Swell(T, 2.1, 2.67, 2.75, 3.61) - .45 * H.Twist + 7. * sin(T * 1.3) - 10. * Down + 17. * Rise;
        H.Tip = -4. * Wind + 8. * Drive + 7. * Shield - 7. * Down + 6. * Rise;
        H.Lids = Swell(T, 3.06, 3.16, 3.22, 3.39) + Swell(T, 5.72, 5.81, 5.9, 6.17) +
                 Swell(T, 9.31, 9.43, 9.89, 10.24) + Swell(T, 14.78, 15.17, 16.18, 16.57) + Swell(T, 19.1, 19.24, 19.35, 19.58);
        H.Eyes = FVector2D(.48 * sin(1.21 * T) + .35 * Rise, .28 + .47 * Watch - .99 * Down + .69 * Rise);

        // The wrist leads a rising cut. Rotate the actual blade axis, including
        // the cant of a spear. A long weapon settles more level above the stone.
        const double Through = Ease(T, 5.35, 6.14), Back = Ease(T, 6.24, 8.37), Lower = Ease(T, 9.78, Knee + 1.15);
        const double High = Swell(T, 5.47, 6.19, 6.24, 7.86);
        const double Reach = Body.Reach;
        H.Give = 1.;
        H.Hilt = H.Feet + V(-FMath::Abs(Build.SwordArm.X) - 23. * Wind + 18. * High - 19. * Shield - 15. * Lower,
                             37. * Reach - 51. * Wind + 29. * Drive - 12. * Shield + 16. * Lower,
                             Build.SwordArm.Z - 41. * Reach - 16. * Wind + 65. * High - 19. * Shield - 50. * Down - 23. * Lower + 4. * Rise) +
                 V(-H.Sway.Y, H.Sway.X, H.Sway.Z + 1.7 * Air);
        const double Swing = 59. + 25. * Swell(T, 2.1, 2.6, 3.32, 4.22) + 68. * Wind - 30. * High + 14. * Back + 19. * Shield + 30. * Lower +
                             Swell(T, 5.38, Blow, Blow, 6.2) * (35. - FMath::RadiansToDegrees(asin(FMath::Clamp((206. - H.Hilt.Z) / Tip.Size(), -.8, .8))));
        // Round off the bottom of the arc before a pole can scrape the floor.
        const double Limit = 90. + FMath::RadiansToDegrees(asin(FMath::Clamp((H.Hilt.Z - 13.) / Tip.Size(), 0., 1.)));
        const double Angle = FMath::Min(Swing, Limit) - 2.5 * FMath::Square(FMath::Max(0., 1. - FMath::Abs(Swing - Limit) * .1));
        const double Across = 10. + 46. * Wind - 46. * Through + 39. * Back + 12. * Lower;
        H.Steel = FRotator(0., Across, Angle).Quaternion() * FQuat::FindBetweenNormals(Tip.GetSafeNormal(), Up);
        // Follow the movement with the other arm. Last, the palm finds
        // the chest under the scarf and feels it rise and fall.
        const double Heart = Ease(T, 13.92, 15.37), Along = Swell(T, 3.17, 4.31, 5.31, 6.18);
        H.Reach = .8 + .2 * Heart;
        H.Palm = H.Feet + V(Build.GuardArm.X + Reach * (21. + 21. * Drive - 36. * Shield) - H.Sway.Y,
                              Reach * (45. + 16. * Wind - 78. * Drive + 19. * Shield) + H.Sway.X,
                              Build.GuardArm.Z - Reach * (27. + 13. * Along - 51. * Shield) - 50. * Down + H.Sway.Z);
        H.Palm = FMath::Lerp(H.Palm, H.Feet + V(-9. - 6. * Body.Broad, 27. + H.Sway.X + 10. * (1. - Rise) + 1.5 * Air,
                                                Build.Ribs.Z - 39. + H.Sway.Z + Air), Heart);
        H.Wrist = FRotator(0., -39. + 86. * Heart, 51. + 28. * Heart);
        if (Clothes.Weapon.Is(TEXT("Greatsword")) || Clothes.Weapon.Is(TEXT("Spear")))
        {
            const double Hold = Swell(T, 2.76, 4.27, 6.42, 7.37);
            const V Grip = H.Steel.RotateVector(Tip.GetSafeNormal());
            H.Reach = FMath::Lerp(H.Reach, 1., Hold);
            H.Palm = FMath::Lerp(H.Palm, H.Hilt + Grip * (Clothes.Weapon.Is(TEXT("Spear")) ? 34. : -25.), Hold);
            H.Wrist = FQuat::Slerp(H.Wrist.Quaternion(), H.Steel, Hold).Rotator();
        }
    }

    V Bone(FName Name) const { return Origin->GetBoneLocation(Name) - District; }

    // Use the encounter's actual grasp, mask, wheel and fall. Slow the cast
    // before contact and the first recoil, then let the body accelerate.
    void Pose(double T)
    {
        const double Age = T - Blow;
        const double D = FMath::Max(0., Age);
        const double Crest = Ease(T, Blow, 7.48);
        const double Plunge = FMath::Square(FMath::Clamp((T - 7.48) / (Stone - 7.48), 0., 1.));
        const double F = .16 * Crest + .32 * Plunge + .08 * FMath::Clamp((T - Stone) / (Rim - Stone), 0., 1.) + .08 * Ease(T, Rim, Rim + .53);
        const double Clock = 3. + FMath::Min(T, Blow) * .72 + .63 * (1. - exp(-D));
        const double CastAt = .175 * Ease(T, 0., Blow) + .025 * Crest;
        Bestiary::Cue Q{Clock, CastAt, Rowan::Contact + .43 * (1. - exp(-D * .68)), 0., 130., 0., 0., Size, F};
        Bestiary::Animate(Origin, Form, Q);
        const double Lift = 113. * Crest - (108. + Place.Z) * Plunge + 10. * Echo(T, Stone, 16., 6.)
                            - 39. * Ease(T, Stone, Rim) + 4. * Echo(T, Rim, 19., 8.);
        const V Drift(14. * Crest, 66. * Crest - 12. * Plunge, Lift);
        Origin->AddWorldOffset(District + Place + Drift);
    }

    void Raise(Set &Stage) override
    {
        using Paint = Set::EPaint;
        const auto Here = FTransform::Identity;
        Stage.Put(Floor, Paint::Solid, true, Here);
        Stage.Put(Sky, Paint::Solid, false, Here);
        Stage.Put(Mist, Paint::Glow, false, Here);
        Stage.Put(Dust, Paint::Living, false, Here);
        Mesh Blank(false);
        Light = Stage.Put(Blank, Paint::Glow, false, Here);
        Smoke = Stage.Put(Blank, Paint::Smoke, false, Here);
        Shade = Stage.Put(Blank, Paint::Shade, false, Here);
        Palm = Stage.Lamp(V::ZeroVector, 560., FLinearColor(1.f, .51f, .16f), false);
        Coal = Stage.Lamp(V::ZeroVector, 460., FLinearColor(1.f, .37f, .1f), false);
        Origin = Stage.Creature(Form);
        if (!Origin)
            return;
        Ash = Stage.Skin(Origin);
        Actor At;
        Move(Blow, At);
        Contact = At.Hilt + At.Steel.RotateVector(Tip);
        Place = V::ZeroVector;
        Pose(Blow);
        Place = Contact - Bone(TEXT("Gem"));
        // Cache the contacts before the recoil. Once kicked up, dust
        // stays on the flagstones even while the hand and wheel settle.
        Pose(Stone);
        PalmStrike = Bone(TEXT("Gem"));
        PalmStrike.Z = 1.;
        Pose(Rim);
        WheelStrike = Bone(TEXT("Halo"));
        WheelStrike.Z = 1.;
    }

    void Camera(double T, Shot &Out)
    {
        const Measure Body(Clothes.Body);
        auto &Cam = Out.Camera;
        const auto &H = Out.Hero;
        const V Face = H.Feet + V(-H.Sway.Y, 25. + H.Sway.X + .86 * H.Lean, 211. + Body.Face + H.Sway.Z - H.Kneel * 50. - .32 * H.Lean);
        const double Air = .63 * sin(T * 1.8) + .37 * sin(T * 3.1);
        if (T < 0.)
        {
            Out.Cut = 8;
            Out.Hero.Feet = V(0., 0., -4000.);
            // Stay with the adversary while waiting for the player.
            Cam = {Place + V(-364. + 19. * sin(.27 * T), -321., 234. + 6. * Air),
                   Place + V(-6., -33., 222.), 37., 0., 3.8};
        }
        else if (T < 2.6)
        {
            Out.Cut = 1;
            const double U = Ease(T, -.5, 3.);
            Cam = {Place + V(-436. + 83. * U, -364. - 45. * U, 123. + 54. * U),
                   Place + V(-18., -68., 183. + 28. * U), 52., 0., 3.8, -4. + 4. * U};
        }
        else if (T < 4.35)
        {
            Out.Cut = 2;
            const double U = Ease(T, 2.3, 4.81);
            Cam = {Face + V(-142. + 42. * U, 157., -22. + 4. * Air),
                   Face + V(0., 13., -16. + 10. * U), 38. + 4. * Body.Broad, 0., 3.4};
        }
        else if (T < 6.86)
        {
            Out.Cut = 3;
            const double U = Ease(T, 4.25, 6.95), Close = Swell(T, 4.55, 5.77, 5.87, 6.97);
            const double Kick = Echo(T, Blow, 23., 5.);
            Cam = {V(-782. + 134. * Close, -323. + U * 238., 92. + 70. * U + 7. * Kick),
                   V(0., (H.Feet.Y + Place.Y) * .5, 152. + 58. * U + 9. * Kick), 60., 0., 6., -3. + U * 6. - 2. * Kick};
        }
        else if (T < 11.64)
        {
            Out.Cut = 4;
            const double U = Ease(T, 6.36, 12.), Drop = Ease(T, 8.14, 9.88);
            const double Shock = Echo(T, Stone, 22., 4.6) + .58 * Echo(T, Rim, 27., 5.7);
            Cam = {V(-819. - 122. * U, -293. + 490. * U, 95. + 264. * U + 14. * Shock),
                   V(0., 72. + 59. * U, 231. - 126. * Drop + 6. * Shock), 63., 0., 6.5, 1.6 - 2. * U + 1.3 * Shock};
        }
        else if (T < 14.57)
        {
            Out.Cut = 5;
            const double U = Ease(T, 11.43, 15.);
            Cam = {V(-419. - 17. * U, Place.Y + 5., 69. + 66. * U),
                   V(0., 16. - 133. * U - .43 * (Guard - 142.), 82. + 19. * U), 57., 415. + 129. * U, 3.8};
        }
        else if (T < 18.45)
        {
            Out.Cut = 6;
            const double U = Ease(T, 14.2, 18.95);
            Cam = {H.Feet + V(-161. + 65. * U, 204. - 34. * U, 137. + Body.Taller + 9. * U + Air),
                   Face + V(0., 12., -23. + 17. * U), 38. + 5. * Body.Broad, 0., 3.4};
        }
        else
        {
            Out.Cut = 7;
            const double U = 1. - exp(-(T - 18.45) * .26);
            Cam = {V(-675. - 197. * U, 81. + 35. * U, 134. + 36. * U + Air),
                   V(0., 22., 143. + 18. * U), 52., 0., 5.6};
        }
    }

    void Threads(double T, const Lens &Cam)
    {
        Mesh M(false), Clouds(false), ContactShade(false);
        const V Sight = (Cam.Target - Cam.Eye).GetSafeNormal();
        const V Wide = (Up ^ Sight).GetSafeNormal(), Tall = Sight ^ Wide;
        auto Dot = [&](V P, double R, uint32 Dye, double Power) {
            if (Power > .004 && ((P - Cam.Eye) | Sight) > 30.)
                M.Glow(P, Wide * R, Tall * R, Finish(Dye, 1., 0., Power));
        };
        auto Silk = [&](V A, V B, double W, uint32 Dye, double Power) {
            const V Line = B - A, L = Line - Sight * (Line | Sight);
            if (L.SizeSquared() > .01 && Power > .004)
                M.Glow((A + B) * .5, L * .91, (L ^ Sight).GetSafeNormal() * W, Finish(Dye, 1., 0., Power));
        };
        const double Hit = Ease(T, Blow, Blow + .047) * exp(-7. * FMath::Max(0., T - Blow - .047));
        const double On = Swell(T, -.5, Blow, Blow, Blow + .62);
        const V Gem = Bone(TEXT("Gem"));
        const double Hot = Swell(T, Stone, Rim + .64, 12.9, 14.4);
        const double Edge = -42. + 301. * Ease(T, Rim + 1.4, 15.27);
        Ash->SetScalarParameterValue(TEXT("Height"), Edge);
        Origin->SetVisibility(T < 14.4);
        Palm->SetWorldLocation(District + Gem + Right * 27.);
        Palm->SetIntensity(2600. * On + 17400. * Hit);
        Dot(Gem + Right * 19., 78., 0xffbf65, .26 * On);
        // Fine gold drawn into the palm in the instant before the cut.
        for (int I = 0; I < 46 && T < Blow + .21; ++I)
        {
            const double A = I * 2.39996 + T * 1.58;
            const double R = 24. + 55. * FMath::Frac(4. + I * .378 - .41 * T);
            Dot(Gem + V(-21. - .39 * R, cos(A) * R, sin(A) * R), 1.38, 0xffdb94,
                .82 * On * Swell(R, 24., 30., 45., 79.));
        }
        Dot(Contact + Right * 24., 97., 0xffedbe, .76 * Hit);

        // Each live spindle has its own thread. Tension travels out from
        // the severed end. The far end follows the turning wheel throughout.
        constexpr uint32 Hues[] = {0xffab49, 0xc698ff, 0x83dfff, 0xffdd7f, 0xc2daeb, 0xff8b78};
        if (T < Blow + 1.47)
            for (int I = 0; I < 6; ++I)
            {
                const V P = Bone(*FString::Printf(TEXT("Star%d"), I));
                const double Loose = Ease(T, Blow + .045 * I, Blow + 1.14 + .062 * I);
                const double Shine = Ease(T, I * .45, I * .45 + 1.35) * (1. - Loose);
                const V Bend = V(-171., 89. * sin(I * 3.6), 175. * cos(I * 2.9));
                Dot(P + Right * 12., 47., Hues[I], .46 * Shine);
                V Last = P;
                for (int J = 1; J <= 46; ++J)
                {
                    const double U = J / 46. * (1. - Loose);
                    const double A = U * 11. - T * 5. + I * 1.64;
                    const V Bow = Bend * (1.17 - .58 * On) + V(9. * sin(A), 11. * cos(A), 13. * sin(A));
                    const V End = FMath::Lerp(P, Gem, U) + Bow * sin(UE_DOUBLE_PI * U) + Up * (119. * Loose * sin(8. * U + A) * U);
                    const double Knot = FMath::Pow(.5 + .5 * cos(U * 14. - T * 7.), 9.);
                    Silk(Last, End, 1.5 + .57 * sin(A), Hues[I], Shine * (.85 + 1.14 * Knot));
                    Dot(End, 3.6, Hues[I], .39 * Shine * Knot);
                    Last = End;
                }
            }
        // The cutting edge, sampled along the same arc as the hand.
        if (T > 5.37 && T < 6.28)
        {
            V Last = V::ZeroVector;
            for (int I = 0; I <= 16; ++I)
            {
                Actor Hero;
                Move(T - .009 * I, Hero);
                const V EdgeAt = Hero.Hilt + Hero.Steel.RotateVector(Tip);
                if (I)
                    Silk(Last, EdgeAt, 3.7, 0xffedc3, Swell(T, 5.37, 5.7, 5.93, 6.28) * (1. - I / 16.));
                Last = EdgeAt;
            }
        }
        FRandomStream Pick(122);
        const V Mask = Bone(TEXT("Head")), Wheel = Bone(TEXT("Halo"));
        Coal->SetWorldLocation(District + V(Mask.X - 18., Mask.Y, FMath::Max(38., Edge + 12.)));
        Coal->SetIntensity(5400. * Hot * (1. - Ease(T, 11.7, 13.8)));
        const double Low = Ease(T, 8.45, Stone);
        ContactShade.GroundShade(Mask.X, Mask.Y, 111., 145., (.29 + Low * .57) * (1. - Ease(T, 11., 12.76)));
        ContactShade.GroundShade(Wheel.X, Wheel.Y, 151., 164., .51 * Swell(T, Stone, Rim, 11., 12.5));
        ContactShade.Apply(Shade, Shade->GetMaterial(0));
        Shade->SetWorldLocation(District - Up * 2.32);
        // Three distinct impacts. Ballistic flecks go ahead of the slower
        // dust front. A few skip once across the flagstones.
        for (int Event = 0; Event < 3; ++Event)
        {
            const double At = Event == 0 ? Blow : Event == 1 ? Stone : Rim;
            const V From = Event == 0 ? Contact : Event == 1 ? PalmStrike : WheelStrike;
            const double Age = T - At;
            FRandomStream Burst(526 + Event);
            if (Age < 0. || Age > 3.5)
                continue;
            for (int I = 0; I < 310; ++I)
            {
                const double A = Burst.FRandRange(0., Tau), Fast = Burst.FRand(), Born = Burst.FRandRange(0., .17);
                const double D = Age - Born, Life = .37 + 1.3 * Fast;
                const V Dir(cos(A), sin(A), 0.);
                const double Speed = 57. + 387. * Fast, Rise = Burst.FRandRange(42., 314.);
                if (D < 0. || D > Life)
                    continue;
                auto Arc = [&](double S) {
                    const double Z = From.Z + Rise * S - 392. * S * S;
                    return From + Dir * (Speed * S / (1. + S)) + Up * ((Z > 0. ? Z : FMath::Max(0., -.26 * Z - 490. * FMath::Square(S - Rise / 392.))) - From.Z);
                };
                const V P = Arc(D);
                Silk(P, Arc(FMath::Max(0., D - .037)), .82 + .91 * Fast, I % 3 ? 0xffae4f : 0xffefbb,
                     (Event ? 1.2 : 2.3) * (1. - D / Life));
            }
            if (Event)
                for (int I = 0; I < 70; ++I)
                {
                    const double A = Burst.FRandRange(0., Tau), D = Age - Burst.FRandRange(0., .36);
                    const double Spread = Burst.FRandRange(97., 375.), R = Burst.FRandRange(22., 65.) * (1. + .57 * D);
                    const V P = From + V(cos(A), sin(A), 0.) * (Spread * (1. - exp(-2. * D))) + Up * (R * .16 + 17. * D);
                    if (D > 0.)
                        Clouds.Puff(P, Wide * R, Tall * R * .72, FLinearColor(.39f, .31f, .32f), .155 * Swell(D, 0., .15, .38, 1.72), I * .71);
                }
        }
        // The shock catches in the inlaid wire. Each crossing picks up the
        // light as the front expands across the stone and loses it behind.
        if (T > Stone && T < Rim + 1.54)
            for (double R : {156., 184.})
                for (int I = 0; I < 138; ++I)
                {
                    const double A = I * Tau / 138.;
                    const V P = V(R * cos(A), R * sin(A), -1.);
                    const double D = T - Stone - V::Dist(P, PalmStrike) / 446.;
                    const double Glint = Swell(D, 0., .08, .1, .85);
                    Silk(P, P + V(-sin(A), cos(A), 0.) * (R * Tau / 138.), 1.5, 0xffc065, Glint);
                    Dot(P, 16., 0xffaf55, .08 * Glint);
                }
        // Burn away at the same height as the defeat material on the road.
        for (int I = 0; I < 1050; ++I)
        {
            const double A = Pick.FRandRange(0., Tau), R = Pick.FRandRange(2., 134.);
            const double Start = Rim + .4 + Pick.FRandRange(0., 2.56), U = (T - Start) / 2.47;
            if (U < 0. || U >= 1.)
                continue;
            const V P = V(Mask.X, Mask.Y + 83., 4.) + V(cos(A), 1.61 * sin(A), 0.) * R +
                        V(-85. * U + 24. * sin(A + 8. * U), 64. * U * cos(A), 278. * U * U + 21. * U + 28. * (Start - Rim));
            Dot(P, 1.1 + 1.7 * U, I % 4 ? 0xff9a49 : 0xffdc91, 1.9 * sin(UE_DOUBLE_PI * sqrt(U)));
        }
        for (int I = 0; I < 350; ++I)
        {
            const V P(Pick.FRandRange(-310., 510.), Pick.FRandRange(-545., 670.), Pick.FRandRange(7., 386.));
            Dot(P + V(21. * sin(T + I), 33. * cos(T * .61 + I), 27. * sin(I + T * .63)), 1.9, 0xffe4aa, .6 * (.5 + .5 * sin(I + 1.75 * T)));
        }
        M.Apply(Light, Light->GetMaterial(0));
        Clouds.Apply(Smoke, Smoke->GetMaterial(0));
    }

    void Play(double T, Shot &Out) override
    {
        Move(FMath::Max(0., T), Out.Hero);
        Camera(T, Out);
        auto &L = Out.Light;
        L.SunYaw = 78.;
        L.SunPitch = -33.;
        L.Sun = 4.35;
        L.SunTint = FLinearColor(1.f, .73f, .53f);
        L.Face = .63;
        L.Rim = 3.2;
        L.Bounce = L.Fill = 0.;
        L.Sky = .89;
        L.Bloom = .32;
        L.Air = FLinearColor(.046f, .084f, .16f);
        L.Veil = 584.;
        L.Density = .13;
        L.Haze = .51;
        L.Shadows = 2460.;
        Out.Dark = T < 0. ? 0. : 1. - Ease(T, 0., .73);
        if (Origin)
        {
            Pose(T);
            Threads(T, Out.Camera);
        }
    }
};
} // namespace
static const Billing LastBossBilling(TEXT("LastBoss"), TEXT("The Origin falls"), TEXT("The last thread is drawn tight."),
                                      []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<LastBoss, ESPMode::ThreadSafe>(); });
} // namespace Cinema

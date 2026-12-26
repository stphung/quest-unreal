#include "Cinema.h"
#include "LastBossCues.h"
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
namespace
{
using namespace OriginCues;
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
    double TitleAt() const override { return 25.11; }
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
                return ScoreFight(Sound);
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

    // The first cast is turned on the blade. The second drives the hero
    // back a stride on the stones. Only the skid moves a planted boot.
    void Move(double T, Actor &H) const
    {
        const Measure Body(Clothes.Body);
        const auto &Build = Meadow::Build(Clothes.Body);
        const double Advance = Ease(T, 0., 2.18), Slide = 1. - FMath::Square(1. - FMath::Clamp((T - Bind) / (Skid - Bind), 0., 1.));
        const double Run = Ease(T, 8.39, 10.99), Step = Ease(T, 20.58, 23.67);
        const double Block = Swell(T, 2.24, Parry, 3.09, 4.14);
        const double Clash = Echo(T, Parry, 17., 3.6), Buckle = Echo(T, Bind, 11., 3.1);
        const double Brace = Swell(T, 4.04, 4.97, Bind, 5.55);
        const double Caught = Swell(T, Bind, Skid, 6.79, 8.29);
        const double Cut = Swell(T, 7.54, 8.16, 8.29, 9.03);
        const double Wind = Swell(T, 9.11, 10.94, 11.03, 11.55);
        const double Drive = Swell(T, 10.94, Blow + .04, 11.78, 12.94);
        const double Watch = Swell(T, 12., 13.24, 14.62, 15.71);
        const double Shield = Swell(T, 14.98, Stone, 15.99, 17.57);
        const double Down = Swell(T, 15.61, Knee, 17.89, 19.92);
        const double Rise = Ease(T, 17.9, 20.23);
        const double Wonder = Ease(T, 22.96, 25.66);
        const double Weight = Echo(T, Stone, 18., 3.) + .47 * Echo(T, Rim, 22., 4.) + Echo(T, Knee, 14., 4.1)
                            + Echo(T, Skid, 15., 4.) + .6 * Echo(T, Blow, 23., 5.);
        double Air = .56 * sin(3.8 * T) + Block - Caught + Cut + Wind - Drive + .78 * Watch - Shield;
        for (double At : {6.37, Knee + .18, Knee + 1.71, Knee + 3.55, Knee + 6.4, 25.9})
            Air += 1.16 * Swell(T, At, At + .57, At + .65, At + 1.35) - .61 * Swell(T, At + .68, At + 1.26, At + 1.37, At + 1.76);
        H.Gear = &Clothes;
        H.Steps = Advance + 3. * Run + 1.5 * Step;
        H.Feet = V(0., -Guard + Actor::StepLength * (H.Steps - 3. - Slide), -3.);
        H.Heading = 90.;
        H.Walk = Swell(T, 0., .44, 1.81, 2.18) + Swell(T, 8.39, 8.85, 10.65, 10.99) + Swell(T, 20.58, 21.16, 23.1, 23.67);
        H.Kneel = Down + Caught;
        H.Breath = Air;
        H.Shrug = 5. * Block + 4. * Cut + 3. * Wind - 4. * Drive + 5. * Shield - 4. * H.Kneel - 4. * Weight;
        H.Sway = V(3. - 10. * Wind + 19. * Drive - 11. * Shield + 12. * H.Kneel + 2. * Weight - Air
                       + 9. * Block - 16. * Clash + 12. * Brace - 27. * Buckle - 10. * Cut,
                   3. * sin(T * 1.9) + 9. * Wind - 8. * Drive - 5. * Shield + 4. * Down + 10. * Caught - 13. * Cut - 8. * Block,
                   -6. - 9. * Wind - 9. * Drive + 5. * Watch - 15. * Shield - 5. * H.Kneel - 6. * Weight + Air
                       - 9. * Clash - 8. * Brace - 11. * Caught + 5. * Wonder);
        H.Lean = 9. - 11. * Wind + 17. * Drive - 12. * Watch + 18. * Shield + 16. * Down + 5. * Weight
               + 11. * Block - 20. * Clash - 28. * Buckle + 27. * Caught - 14. * Cut - 10. * Wonder;
        H.Twist = 5. + 28. * Wind - 32. * Drive + 9. * Watch - 19. * Shield - 13. * Down + 2.5 * Air
                - 28. * Block + 22. * Clash + 18. * Brace + 24. * Caught - 39. * Cut - 12. * Wonder;
        H.Bank = 7. * Wind - 11. * Drive + 9. * Shield + 6. * Down + 3. * Weight + 3. * sin(2. * T)
               - 9. * Block + 17. * Buckle + 12. * Caught - 14. * Cut;
        H.Nod = -8. - 6. * Wind + 7. * Drive - 17. * Watch + 31. * Shield + 26. * Down + 4. * Weight - 2. * Air
              + 9. * Clash - 16. * Buckle + 29. * Caught - 27. * Swell(T, 6.43, 7.45, 7.66, 8.2)
              + 17. * Swell(T, 18.92, 20.2, 21.5, 23.8) - 24. * Wonder;
        H.Look = -3. - .45 * H.Twist + 6. * sin(T * 1.3) - 10. * Down - 12. * Caught + 9. * Rise;
        H.Tip = -4. * Wind + 8. * Drive + 7. * Shield - 7. * Down + 11. * Caught - 9. * Cut + 5. * Wonder;
        H.Lids = Swell(T, 2.86, 2.93, 3.04, 3.22) + Swell(T, 5.13, 5.21, 6.38, 6.92) +
                 Swell(T, 11.32, Blow, 11.5, 11.77) + Swell(T, 15.51, Stone, 16., 16.46) +
                 Swell(T, 17.1, 17.4, 17.84, 18.13) + Swell(T, 23.3, 23.44, 23.54, 23.76);
        H.Eyes = FVector2D(.31 * sin(1.21 * T), .28 + .47 * Watch - .99 * Down + .45 * Wonder);

        const double Through = Ease(T, 10.99, 11.74), Back = Ease(T, 11.84, 13.97), Lower = Ease(T, 15.98, Knee + 1.15);
        const double High = Swell(T, 11.07, 11.79, 11.84, 13.46);
        const double Reach = Body.Reach;
        H.Give = 1.;
        H.Hilt = H.Feet + V(Build.SwordArm.X - 23. * Wind + 18. * High - 19. * Shield - 15. * Lower
                                 + 11. * Block - 13. * Caught + 25. * Cut,
                             Reach * (37. - 51. * Wind + 25. * Drive - 12. * Shield + 12. * Lower
                                 + 17. * Block - 21. * Clash - 13. * Caught + 22. * Cut - 21. * Rise),
                             Build.SwordArm.Z - Reach * (41. + 16. * Wind - 65. * High + 19. * Shield
                                 - 32. * Block - 14. * Brace + 22. * Caught - 55. * Cut + 20. * Lower) - 50. * H.Kneel) +
                 V(-H.Sway.Y, H.Sway.X, H.Sway.Z + 1.7 * Air);
        const double Swing = 59. - 34. * Block + 19. * Clash + 22. * Brace + 50. * Caught - 39. * Cut
                           + 68. * Wind - 30. * High + 14. * Back + 19. * Shield + 30. * Lower +
                             Swell(T, 10.98, Blow, Blow, 11.8) * (35. - FMath::RadiansToDegrees(asin(FMath::Clamp((206. - H.Hilt.Z) / Tip.Size(), -.8, .8))));
        const double Limit = 90. + FMath::RadiansToDegrees(asin(FMath::Clamp((H.Hilt.Z - 13.) / Tip.Size(), 0., 1.)));
        const double Angle = FMath::Min(Swing, Limit) - 2.5 * FMath::Square(FMath::Max(0., 1. - FMath::Abs(Swing - Limit) * .1));
        const double Across = 10. + 46. * Wind - 46. * Through + 39. * Back + 12. * Lower
                            - 39. * Block + 31. * Brace + 44. * Caught - 52. * Cut + 22. * Rise;
        H.Steel = FRotator(0., Across, Angle).Quaternion() * FQuat::FindBetweenNormals(Tip.GetSafeNormal(), Up);

        const double Heart = Swell(T, 16.85, 17.86, 19.76, 21.05);
        H.Reach = .8 + .2 * Heart;
        H.Palm = H.Feet + V(Build.GuardArm.X + Reach * (21. + 21. * Drive - 36. * Shield - 17. * Block - 12. * Wonder) - H.Sway.Y,
                              Reach * (45. + 16. * Wind - 78. * Drive + 19. * Shield - 67. * Cut + 24. * Wonder) + H.Sway.X,
                              Build.GuardArm.Z - Reach * (27. + 13. * Wind - 51. * Shield + 42. * Caught - 38. * Wonder) - 50. * H.Kneel + H.Sway.Z);
        H.Palm = FMath::Lerp(H.Palm, H.Feet + V(-9. - 6. * Body.Broad, 27. + H.Sway.X + 10. * Down + 1.5 * Air,
                                                Build.Ribs.Z + 11. - 50. * Down + H.Sway.Z + Air), Heart);
        H.Wrist = FRotator(0., -39. + 86. * Heart, 51. + 28. * Heart - 65. * Wonder);
        if (Clothes.Weapon.Is(TEXT("Greatsword")) || Clothes.Weapon.Is(TEXT("Spear")))
        {
            const double Hold = Swell(T, 1.32, 2.36, 5.2, 5.82) + Swell(T, 7.04, 7.82, 12.02, 12.97);
            const V Grip = H.Steel.RotateVector(Tip.GetSafeNormal());
            H.Reach = FMath::Lerp(H.Reach, 1., Hold);
            H.Palm = FMath::Lerp(H.Palm, H.Hilt + Grip * (Clothes.Weapon.Is(TEXT("Spear")) ? 30. : -25.), Hold);
            H.Wrist = FQuat::Slerp(H.Wrist.Quaternion(), H.Steel, Hold).Rotator();
        }
    }

    V Bone(FName Name) const { return Origin->GetBoneLocation(Name) - District; }
    V Spindle(int I) const { return Bone(*FString::Printf(TEXT("Star%d"), I)); }

    void Pose(double T)
    {
        const double D = FMath::Max(0., T - Blow);
        const double Crest = Ease(T, Blow, Release);
        const double Plunge = FMath::Square(FMath::Clamp((T - Release) / (Stone - Release), 0., 1.));
        const double F = .16 * Crest + .32 * Plunge + .08 * FMath::Clamp((T - Stone) / .57, 0., 1.) + .08 * Ease(T, Stone + .57, Stone + 1.1);
        const double Clock = 3. + FMath::Min(T, Blow) * .72 + .63 * (1. - exp(-D));
        // Run the road cast twice. The last draw never reaches release.
        const double CastAt = T < 3.92 ? .18 * Ease(T, 0., 2.11) + .2 * Ease(T, 2.11, 2.77) + .54 * Ease(T, 2.77, 3.92)
                            : T < 7.88 ? .18 * Ease(T, 3.92, 4.61) + .2 * Ease(T, 4.61, 5.08) + .54 * Ease(T, 5.08, 7.88)
                            : .175 * Ease(T, 8.08, Blow) + .025 * Crest;
        const double Hurt = T < 9.3 ? .83 * Ease(T, 7.86, 8.74) : Rowan::Contact * Ease(T, 9.3, Blow) + .43 * (1. - exp(-D * .68));
        Bestiary::Cue Q{Clock, CastAt, Hurt, 0., 130., 0., 0., Size, F};
        Bestiary::Animate(Origin, Form, Q);
        const double Lift = 113. * Crest - (108. + Place.Z) * Plunge + 10. * Echo(T, Stone, 16., 6.)
                            - 39. * Ease(T, Stone, Stone + .57) + 4. * Echo(T, Stone + .57, 19., 8.);
        const V Drift(14. * Crest, 66. * Crest - 12. * Plunge + 59. * Swell(T, BreakFree, 8.53, 8.71, 10.42),
                      Lift + 59. * Swell(T, 3.93, 4.98, 5.28, 7.23));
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
        else if (T < 2.22)
        {
            Out.Cut = 1;
            const double U = Ease(T, -.31, 2.53);
            Cam = {H.Feet + V(-143. - 48. * U, -234. + 94. * U, 47. + 34. * U),
                   V(0., H.Feet.Y + 269., 185. + 29. * U), 68., 0., 7.4, -4. + 3. * U};
        }
        else if (T < 4.03)
        {
            Out.Cut = 2;
            const double U = Ease(T, 2., 4.4), Kick = Echo(T, Parry, 25., 5.);
            Cam = {H.Feet + V(-438. + 76. * U, 331. - 194. * U, 179. + 39. * U + 8. * Kick),
                   Face + V(0., 93., -14. + 6. * Kick), 56., 0., 5., -3. * Kick};
        }
        else if (T < 5.04)
        {
            Out.Cut = 3;
            Cam = {Place + V(-471. + 97. * (T - 4.), -392., 119.),
                   Place + V(-21., -52., 214. + 49. * (T - 4.)), 52., 0., 4.8};
        }
        else if (T < 6.62)
        {
            Out.Cut = 4;
            const double U = Ease(T, 5., 6.77), Kick = Echo(T, Bind, 26., 5.) + .65 * Echo(T, Skid, 23., 6.);
            Cam = {V(-891. + 131. * U, 137. - 393. * U, 347. - 237. * U + 16. * Kick),
                   V(0., .56 * H.Feet.Y, 166. - 51. * U + 7. * Kick), 66., 0., 7., 4. * Kick - 4. * U};
        }
        else if (T < 7.81)
        {
            Out.Cut = 5;
            const double U = Ease(T, 6.41, 8.);
            Cam = {Face + V(-142. + 69. * U, 178., -66. + 33. * U),
                   Face + V(0., 12., -13.), 44. + 4. * Body.Broad, 0., 3.7};
        }
        else if (T < 10.84)
        {
            Out.Cut = 6;
            const double U = Ease(T, 8., 11.), Kick = Echo(T, BreakFree, 22., 5.);
            Cam = {V(-637. + 251. * U, H.Feet.Y - 26. - 273. * U, 85. + 8. * Kick + 45. * U),
                   V(0., H.Feet.Y + 134., 121. + 46. * U), 62., 0., 6., 3. - 6. * U + 2. * Kick};
        }
        else if (T < 12.21)
        {
            Out.Cut = 7;
            const double U = Ease(T, 10.81, 12.36), Kick = Echo(T, Blow, 27., 5.);
            Cam = {Contact + V(-407. + 137. * U, -134. + 205. * U, -57. + 88. * U + 13. * Kick),
                   Contact + V(0., -69. + 78. * U, -36. + 55. * U + 6. * Kick), 51., 0., 5., -5. + 9. * U - 4. * Kick};
        }
        else if (T < 14.32)
        {
            Out.Cut = 9;
            const double U = Ease(T, 12., 14.62);
            Cam = {V(-397. - 94. * U, -476. + 213. * U, 78. + 41. * U),
                   V(0., 117., 251. + 53. * U), 59., 0., 6.1};
        }
        else if (T < 18.12)
        {
            Out.Cut = 10;
            const double U = Ease(T, 14.07, 18.7);
            const double Shock = Echo(T, Stone, 22., 4.6) + .58 * Echo(T, Rim, 27., 5.7) + .33 * Echo(T, Split, 25., 5.);
            Cam = {V(-1050. - 137. * U, -122. + 621. * U, 226. + 473. * U + 17. * Shock),
                   V(0., 174. + 107. * U, 196. - 143. * Ease(T, 14.51, 16.51) + 6. * Shock), 62., 0., 7.5, 2. - 5. * U + 2. * Shock};
        }
        else if (T < 20.78)
        {
            Out.Cut = 11;
            const double U = Ease(T, 17.98, 21.);
            Cam = {Face + V(-223. + 123. * U, 264. - 59. * U, -51. + Air),
                   Face + V(0., 9., -38. + 26. * U), 46. + 4. * Body.Broad, 0., 4.};
        }
        else
        {
            Out.Cut = 12;
            const double U = 1. - exp(-(T - 20.78) * .24);
            Cam = {V(-573. - 161. * U, 373. - 591. * U, 96. + 88. * U + Air),
                   V(0., H.Feet.Y + 127., 131. + 54. * U), 56., 0., 5.6};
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
        const double Hot = Swell(T, Stone, Knee, 18.1, 19.9);
        const double Edge = -42. + 301. * Ease(T, Knee + .36, 20.1);
        Ash->SetScalarParameterValue(TEXT("Height"), Edge);
        Origin->SetVisibility(T < 20.1);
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
        if (T > 10.97 && T < 11.88)
        {
            V Last = V::ZeroVector;
            for (int I = 0; I <= 16; ++I)
            {
                Actor Hero;
                Move(T - .009 * I, Hero);
                const V EdgeAt = Hero.Hilt + Hero.Steel.RotateVector(Tip);
                if (I)
                    Silk(Last, EdgeAt, 3.7, 0xffedc3, Swell(T, 10.97, 11.3, 11.53, 11.88) * (1. - I / 16.));
                Last = EdgeAt;
            }
        }
        FRandomStream Pick(122);
        const V Mask = Bone(TEXT("Head")), Wheel = Bone(TEXT("Halo"));
        Coal->SetWorldLocation(District + V(Mask.X - 18., Mask.Y, FMath::Max(38., Edge + 12.)));
        Coal->SetIntensity(5400. * Hot * (1. - Ease(T, 17.6, 19.6)));
        const double Low = Ease(T, 14.45, Stone);
        ContactShade.GroundShade(Mask.X, Mask.Y, 111., 145., (.29 + Low * .57) * (1. - Ease(T, 17.42, 19.25)));
        ContactShade.GroundShade(Wheel.X, Wheel.Y, 151., 164., .51 * Swell(T, Rim, Stone, 16.61, 17.5));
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
            const double Start = Stone + .4 + Pick.FRandRange(0., 2.56), U = (T - Start) / 2.47;
            if (U < 0. || U >= 1.)
                continue;
            const V P = V(Mask.X, Mask.Y + 83., 4.) + V(cos(A), 1.61 * sin(A), 0.) * R +
                        V(-85. * U + 24. * sin(A + 8. * U), 64. * U * cos(A), 278. * U * U + 21. * U + 28. * (Start - Stone));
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

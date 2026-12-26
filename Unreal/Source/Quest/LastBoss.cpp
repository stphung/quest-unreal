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
constexpr double Radius = 122. * Size;
constexpr uint32 Hues[] = {0xffab49, 0xc698ff, 0x83dfff, 0xffdd7f, 0xc2daeb, 0xff8b78};
const V Up(0., 0., 1.), Right(-1., 0., 0.);

// The backdrop is a sphere. Neither a pan to the side nor a look up
// should take the sky through the exposure change for the distant loom.
constexpr bool InsideVault(double X, double Y, double Z)
{
    return X * X + Y * Y + Z * Z < 4700. * 4700.;
}
static_assert(InsideVault(1375., -27., 334.));
static_assert(!InsideVault(4920., 0., 0.) && !InsideVault(0., 4920., 0.) && !InsideVault(0., 0., 4920.));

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
    Mesh Sectors[6], Core;
    UProceduralMeshComponent *Arcs[6] = {}, *Jewel = nullptr, *Chips = nullptr;
    V Axle, Deflect, ChestHit, KneelAt, Slash;
    FQuat WheelFrame;
    double Guard = 0., WheelAngle = 0.;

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
            Forge();
            Meadow::Country::Build(Floor, Sky, Dust, Mist, 50, 5);
            // Hold the distant thread below the brightness of the one being cut.
            Sky.Retouch(0, [](V P, FLinearColor &Dye, float &Glow) {
                if (InsideVault(P.X, P.Y, P.Z))
                {
                    Dye *= .31f;
                    Glow *= .52f;
                }
            });
            Mist.Retouch(0, [](V P, FLinearColor &, float &Glow) {
                // Quiet the distant spindle behind the released star.
                if (P.X > 1200. && P.X < 1400.)
                    Glow *= .19f;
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
        const double SwingArm = H.Walk * sin(Tau * H.Steps);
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
                - 28. * Block + 22. * Clash + 18. * Brace + 24. * Caught - 39. * Cut - 12. * Wonder + 7. * SwingArm;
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
                                 + 17. * Block - 21. * Clash - 13. * Caught + 22. * Cut - 27. * Rise + 13. * SwingArm),
                             Build.SwordArm.Z - Reach * (41. + 16. * Wind - 65. * High + 19. * Shield
                                 - 32. * Block - 14. * Brace + 22. * Caught - 55. * Cut + 20. * Lower + 14. * Rise) - 50. * H.Kneel) +
                 V(-H.Sway.Y, H.Sway.X, H.Sway.Z + 1.7 * Air);
        const double Swing = 59. - 34. * Block + 19. * Clash + 22. * Brace + 50. * Caught - 39. * Cut
                           + 68. * Wind - 30. * High + 14. * Back + 19. * Shield + 30. * Lower + 23. * Rise + 6. * SwingArm +
                             Swell(T, 10.98, Blow, Blow, 11.8) * (35. - FMath::RadiansToDegrees(asin(FMath::Clamp((206. - H.Hilt.Z) / Tip.Size(), -.8, .8))));
        const double Limit = 90. + FMath::RadiansToDegrees(asin(FMath::Clamp((H.Hilt.Z - 13. - 31. * Rise) / Tip.Size(), 0., 1.)));
        const double Angle = FMath::Min(Swing, Limit) - 2.5 * FMath::Square(FMath::Max(0., 1. - FMath::Abs(Swing - Limit) * .1));
        const double Across = 10. + 46. * Wind - 46. * Through + 39. * Back + 12. * Lower
                            - 39. * Block + 31. * Brace + 44. * Caught - 52. * Cut + 39. * Rise + 7. * SwingArm;
        H.Steel = FRotator(0., Across, Angle).Quaternion() * FQuat::FindBetweenNormals(Tip.GetSafeNormal(), Up);

        const double Heart = Swell(T, 16.85, 17.86, 19.76, 21.05);
        H.Reach = .8 + .2 * Heart;
        H.Palm = H.Feet + V(Build.GuardArm.X + Reach * (21. + 21. * Drive - 36. * Shield - 17. * Block - 12. * Wonder) - H.Sway.Y,
                              Reach * (45. + 16. * Wind - 78. * Drive + 19. * Shield - 67. * Cut + 24. * Wonder - 24. * SwingArm) + H.Sway.X,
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
                      Lift + 152. * (1. - Ease(T, 1.63, 3.97)) + 59. * Swell(T, 3.93, 4.98, 5.28, 7.23));
        Origin->AddWorldOffset(District + Place + Drift);
    }

    // Each arc is built once, about its own centre of mass. Register the
    // joints with the six live bezels before letting the rim fly apart.
    void Forge()
    {
        const Finish Gold(0xd5984b, .43, .58), Lip(0xffda91, .4, .56), Dark(0x372438, .51, .4);
        for (int I = 0; I < 6; ++I)
        {
            auto &M = Sectors[I];
            auto Ray = [](double U) {
                const double A = (U - .5) * Tau / 6.;
                return V(0., cos(A), sin(A));
            };
            const Finish Inlay(Hues[I], .4, .23, 1.2);
            const V Axis(0., Radius, 0.);
            for (int J = 0; J < 18; ++J)
            {
                const V A = Ray(J / 18.), B = Ray((J + 1.) / 18.);
                M.Stem(A * Radius - Axis, B * Radius - Axis, 11., 11., Gold, 8);
                for (int S : {-1, 1})
                {
                    const V Offset = Right * (S * 10.) - Axis;
                    M.Stem(A * Radius + Offset, B * Radius + Offset, 5., 5., Dark, 6);
                    M.Stem(A * Radius + Offset + Right * (4. * S), B * Radius + Offset + Right * (4. * S), 2., 2., Inlay, 5);
                }
                M.Stem(A * (Radius - 14.) - Axis, B * (Radius - 14.) - Axis, 2., 2., Lip, 5);
            }
            for (int J = 1; J <= 4; ++J)
            {
                const V N = Ray(.2 * J);
                M.Stem(N * Radius - Axis, N * (Radius + (J == 2 ? 32. : 18.)) - Axis, 8., .3, Lip, 5);
            }
            const V P = Ray(0.) * Radius - Axis;
            M.Oval(P, V(17., 18., 18.), Dark, 12);
            for (int S : {-1, 1})
            {
                M.Oval(P + Right * (9. * S), V(12., 16., 16.), Gold, 12);
                M.Oval(P + Right * (16. * S), V(9., 11., 11.), Inlay, 12);
            }
        }
        // The light inside the gold setting, exposed when it breaks.
        Core.Oval(V::ZeroVector, V(13.), Finish(0xffffe4, .24, .2, 5.), 14, true);
        for (int I = 0; I < 8; ++I)
        {
            const double A = Tau * I / 8.;
            const V N(0., cos(A), sin(A));
            Core.Stem(N * 6., N * (I % 2 ? 23. : 41.), 7., .19, Finish(0xffb350, .41, .3, 1.26), 5);
        }
    }

    V Star(double T) const
    {
        const double Lift = Ease(T, Blow, Release), Fall = Ease(T, Release, 19.24);
        const double Rise = Ease(T, 22.81, 28.37);
        const V Summit(-97., 13., 371.);
        const V Near(-38., 1.5 * Actor::StepLength - Guard + 135., 128.);
        return FMath::Lerp(FMath::Lerp(Contact, Summit, Lift), Near, Fall) +
               V(35. * sin(1.63 * T) * Fall, 31. * Rise, 143. * Rise + 13. * sin(2.19 * T) * Fall);
    }

    V Roll(double T) const
    {
        const double U = FMath::Clamp((T - Release) / (Rim - Release), 0., 1.);
        const double D = FMath::Clamp(T - Rim, 0., Split - Rim);
        const double Skip = 37. * FMath::Abs(Echo(T, Rim, 9., 2.8));
        V Centre = FMath::Lerp(Axle, WheelStrike + Up * (Radius + 16.), U);
        Centre.Z += (Axle.Z - Radius + 29.) * U * (1. - U) + Skip;
        Centre.Y += D * (213. - 34. * D);
        return Centre;
    }

    void Shatter(double T)
    {
        // Animate resets the bind pose on every sample, including a seek
        // back across the cut. Retire only the pieces that have come loose.
        auto Remove = [&](FName Name) {
            const int Index = Origin->GetBoneIndex(Name);
            if (Index != INDEX_NONE)
                Origin->BoneSpaceTransforms[Index].SetScale3D(V(.0001));
        };
        if (T >= Blow)
        {
            Remove(TEXT("Gem"));
            if (T >= Release)
                Remove(TEXT("Halo"));
            Origin->MarkRefreshTransformDirty();
            Origin->RefreshBoneTransforms();
        }
        Jewel->SetVisibility(T >= Blow);
        Jewel->SetWorldLocationAndRotation(District + Star(T), FRotator(0., 21. * sin(T), 73. * T));
        const V Centre = Roll(T);
        const double Spin = -(Centre.Y - Axle.Y) / (Radius + 16.);
        const double Crack = Ease(T, Rim, Split);
        // Keep the same face towards the camera whichever way the
        // spindle indices run around the axle.
        FQuat Upright(V::ForwardVector, WheelAngle);
        if (WheelFrame.GetAxisX().X < 0.)
            Upright *= FQuat(V::RightVector, UE_DOUBLE_PI);
        const FQuat Level = FQuat::Slerp(WheelFrame, Upright, Ease(T, Release, Rim));
        for (int I = 0; I < 6; ++I)
        {
            auto *Piece = Arcs[I];
            Piece->SetVisibility(T >= Release);
            if (T < Release)
                continue;
            const double A = (I + .5) * Tau / 6.;
            const FQuat Turn = FQuat(V::ForwardVector, Spin) * Level * FQuat(V::ForwardVector, A);
            const V Radial = Turn.GetAxisY();
            const V Start = Centre + Radial * (Radius + Crack * (I % 2 ? 13. : 4.));
            const double D = FMath::Clamp((T - Split) / (.64 + .08 * I), 0., 1.);
            const V End(177. * cos(A), Start.Y + 53. + 74. * sin(A), 21.);
            const FQuat Flat = FRotator(90., 57. * I, 0.).Quaternion();
            const V P = FMath::Lerp(Start, End, D) + Up * (D * (1. - D) * (Start.Z + 123.));
            Piece->SetWorldLocationAndRotation(District + P, FQuat::Slerp(Turn, Flat, D));
        }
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
        const FTransform Below(V(0., 0., -1800.));
        for (int I = 0; I < 6; ++I)
            Arcs[I] = Stage.Put(Sectors[I], Paint::Solid, true, Below);
        Jewel = Stage.Put(Core, Paint::Solid, false, Below);
        Chips = Stage.Put(Blank, Paint::Solid, false, Here);
        Palm = Stage.Lamp(V::ZeroVector, 810., FLinearColor(1.f, .51f, .16f), false);
        Coal = Stage.Lamp(V::ZeroVector, 460., FLinearColor(1.f, .37f, .1f), false);
        Origin = Stage.Creature(Form);
        if (!Origin)
            return;
        Ash = Stage.Skin(Origin);
        Actor At;
        Move(Parry, At);
        Deflect = At.Hilt + At.Steel.RotateVector(Tip) * .58;
        Move(Bind, At);
        ChestHit = At.Feet + V(-18., 35., Meadow::Build(Clothes.Body).Ribs.Z);
        Move(Skid, At);
        KneelAt = At.Feet + V(-19., -6., 4.);
        Move(BreakFree, At);
        Slash = At.Hilt + At.Steel.RotateVector(Tip) * .65;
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
        Pose(Release);
        Axle = Bone(TEXT("Halo"));
        const V First = Spindle(0) - Axle;
        WheelFrame = FRotationMatrix::MakeFromYZ(First, Spindle(1) - Axle).ToQuat();
        WheelAngle = atan2(First.Z, First.Y);
        WheelStrike = V(-98., Axle.Y + 179., 0.);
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
            Cam = {Place + V(-364. + 19. * sin(.27 * T), -321., 386. + 6. * Air),
                   Place + V(-6., -33., 374.), 37., 0., 3.8};
        }
        else if (T < 2.22)
        {
            Out.Cut = 1;
            const double U = Ease(T, -.31, 2.53);
            Cam = {H.Feet + V(-152. - 94. * U, -284. + 145. * U, 24. + 28. * U),
                   V(0., H.Feet.Y + 313., 212. + 58. * U), 62., 0., 7.4, -4. + 3. * U};
        }
        else if (T < 4.03)
        {
            Out.Cut = 2;
            const double U = Ease(T, 2., 4.4), Kick = Echo(T, Parry, 25., 5.);
            Cam = {H.Feet + V(-438. + 76. * U, 331. - 194. * U, 179. + 39. * U + 8. * Kick),
                   Face + V(0., 75., -8. + .23 * Tip.Size() + 6. * Kick), 58., 0., 5., -3. * Kick};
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
                   V(0., .43 * H.Feet.Y, 175. - 35. * U + 7. * Kick), 66., 0., 7., 4. * Kick - 4. * U};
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
                   V(0., H.Feet.Y + 134., 153. + 14. * U), 64., 0., 6., 3. - 6. * U + 2. * Kick};
        }
        else if (T < 12.21)
        {
            Out.Cut = 7;
            const double U = Ease(T, 10.81, 12.36), Kick = Echo(T, Blow, 27., 5.);
            Cam = {Contact + V(-428. + 124. * U, -134. + 205. * U, -57. + 88. * U + 13. * Kick),
                   Contact + V(0., -69. + 78. * U, -36. + 56. * U + 6. * Kick + 67. * Ease(T, Blow, 12.23)), 51., 0., 5., -5. + 9. * U - 4. * Kick};
        }
        else if (T < 14.32)
        {
            Out.Cut = 9;
            const double U = Ease(T, 12., 14.62);
            Cam = {V(-501. - 136. * U, -387. + 254. * U, 93. + 62. * U),
                   V(0., 88., 276. + 38. * U), 59., 0., 6.1};
        }
        else if (T < 18.12)
        {
            Out.Cut = 10;
            const double U = Ease(T, 14.07, 18.7);
            const double Shock = Echo(T, Stone, 22., 4.6) + .58 * Echo(T, Rim, 27., 5.7) + .33 * Echo(T, Split, 25., 5.);
            Cam = {V(-1050. - 226. * U, -122. + 621. * U, 226. + 473. * U + 17. * Shock),
                   V(0., 185. + 201. * U, 196. - 143. * Ease(T, 14.51, 16.51) + 6. * Shock), 62., 0., 7.5, 2. - 5. * U + 2. * Shock};
        }
        else if (T < 20.78)
        {
            Out.Cut = 11;
            const double U = Ease(T, 17.98, 21.);
            Cam = {Face + V(-248. + 76. * U, 237. - 87. * U, -51. + Air),
                   Face + V(0., 9., -19. + 17. * U), 46. + 4. * Body.Broad, 0., 4.};
        }
        else
        {
            Out.Cut = 12;
            const double U = 1. - exp(-(T - 20.78) * .24);
            // Follow the final step. A fixed world mark lines the released
            // star up with the nearest lamp when the hero has a short blade.
            const double Track = FMath::Lerp(369., H.Feet.Y - 115., U);
            Cam = {V(-573. - 161. * U, Track, 96. + 96. * U + Air),
                   V(0., H.Feet.Y + 146., 138. + 39. * U), 56., 0., 5.6};
        }
    }

    void Threads(double T, const Lens &Cam, const Actor &H)
    {
        Mesh M(false), Clouds(false), ContactShade(false), Debris(false);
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
        auto Flash = [&](double At) {
            return Ease(T, At, At + .047) * exp(-7. * FMath::Max(0., T - At - .047));
        };
        const double Hit = Flash(Blow), Free = Ease(T, Blow, Release);
        const double Cast = Swell(T, 1.3, 2.67, Parry, 3.53) + Swell(T, 3.84, 4.95, Bind, 5.92);
        const double On = .32 + .68 * (Cast + Ease(T, 8.16, Blow));
        const V Gem = T < Blow ? Bone(TEXT("Gem")) : Star(T);
        const double Hot = Swell(T, Stone, Knee, 18.1, 19.9);
        const double Edge = -42. + 301. * Ease(T, Knee + .36, 20.1);
        Ash->SetScalarParameterValue(TEXT("Height"), Edge);
        Origin->SetVisibility(T < 20.1);
        Palm->SetWorldLocation(District + Gem + Right * (27. - 27. * Free));
        Palm->SetLightColor(FMath::Lerp(FLinearColor(1.f, .51f, .16f), FLinearColor(.44f, .83f, 1.f), Free));
        Palm->SetIntensity(3600. * On + 23700. * Hit + Free * (6100. + 1400. * sin(T * 2.19)) + 19700. * Flash(Release));
        Dot(Gem + Right * 19., 78., 0xffbf65, .38 * On);
        Dot(Gem, 159., 0x92e9ff, Free * (.34 + .11 * sin(T * 2.19)));
        // Each severed strand leaves a trace circling the unbound core.
        for (int I = 0; I < 6 && T > Blow; ++I)
        {
            const double Fade = Ease(T, Snap(I), Snap(I) + .53);
            const double R = 48. + 11. * sin(1.7 * T + I);
            V Last = Gem;
            for (int J = 0; J <= 18; ++J)
            {
                const double A = T * 1.42 + I * Tau / 6. - J * .041;
                const V P = Gem + V(.58 * R * cos(A * 2.), R * cos(A), R * sin(A));
                if (J)
                    Silk(Last, P, 1.3, Hues[I], Fade * (1. - J / 18.));
                else
                    Dot(P, 5., Hues[I], 2.8 * Fade);
                Last = P;
            }
        }
        Dot(Gem, 226., 0xf0fcff, 1.7 * Flash(Release));
        for (int I = 0; I < 63; ++I)
        {
            const double A = I * 2.39996 + T * 1.58;
            const double R = 24. + (55. + Free * 59.) * FMath::Frac(100. + I * .378 - .41 * T);
            Dot(Gem + V(-21. - .39 * R, cos(A) * R, sin(A) * R), 1.9, T < Blow ? 0xffdb94 : 0xb9faff,
                .96 * On * Swell(R, 24., 30., 45., 79. + 59. * Free));
        }
        Dot(Contact + Right * 24., 162., 0xffedbe, 1.51 * Hit);

        // A pulse leaves the palm and meets the steel. On the next cast
        // the strands wind round the hero and follow the skid until cut.
        const double Lash = Swell(T, 2.46, Parry, 3.08, 3.67);
        const double Snare = Swell(T, 4.72, Bind, BreakFree, 8.57);
        const double Sweep = Lash + Snare;
        const V Blade = H.Hilt + H.Steel.RotateVector(Tip) * .58;
        const V Ribs = H.Feet + V(-H.Sway.Y, H.Sway.X + 23., Meadow::Build(Clothes.Body).Ribs.Z + H.Sway.Z - 50. * H.Kneel);
        const V Catch = FMath::Lerp(Ribs, Blade, Ease(T, 7.55, BreakFree));
        const V Target = T < 4. ? Blade : Catch;
        Dot(Target, 113., 0xffbc64, Flash(Parry) + 1.4 * Flash(Bind) + Flash(BreakFree));
        if (T < Release)
            for (int I = 0; I < 6; ++I)
            {
                const V P = Spindle(I);
                const double Loose = Ease(T, Snap(I), Snap(I) + .29);
                const double Shine = Ease(T, I * .23, I * .23 + .81) * (1. - Loose);
                const V Bend = V(-171., 89. * sin(I * 3.6), 175. * cos(I * 2.9));
                Dot(P + Right * 12., 58., Hues[I], (.46 + Cast + 2. * Flash(Snap(I))) * Shine);
                V Last = P;
                for (int J = 1; J <= 46; ++J)
                {
                    const double U = J / 46. * (1. - Loose);
                    const double A = U * 11. - T * 5. + I * 1.64;
                    const V Bow = Bend * (1.17 - .58 * On) + V(9. * sin(A), 11. * cos(A), 13. * sin(A));
                    const V End = FMath::Lerp(P, Gem, U) + Bow * sin(UE_DOUBLE_PI * U) + Up * (119. * Loose * sin(8. * U + A) * U);
                    const double Knot = FMath::Pow(.5 + .5 * cos(U * 14. - T * 7.), 9.);
                    Silk(Last, End, 2.2 + .57 * sin(A) + 2.1 * Free, Hues[I], Shine * (1.22 + 1.14 * Knot));
                    Dot(End, 3.6, Hues[I], .39 * Shine * Knot);
                    Last = End;
                }
                Dot(Last, 39., Hues[I], 3.1 * Flash(Snap(I)));
                Last = Gem;
                for (int J = 1; J <= 55 && Sweep > 0.; ++J)
                {
                    const double U = Sweep * J / 55., A = Tau * (I / 6. + U * 1.41) - T * 5.;
                    const double W = (12. + 31. * (1. - Cast)) * sin(UE_DOUBLE_PI * U);
                    const double Loop = Snare * Ease(U, .82, 1.) * (1. - Ease(T, 7.51, BreakFree));
                    const V Coil(57. * cos(A + 29. * U), 46. * sin(A + 29. * U), 84. * (U - 1.) + 12. * (I - 2));
                    const V End = FMath::Lerp(Gem, Target, U) + V(W * sin(A), 0., W * cos(A)) + Coil * Loop;
                    Silk(Last, End, 2.75, Hues[I], 1.5 * Sweep);
                    Silk(Last, End, 13., Hues[I], .16 * Sweep);
                    Last = End;
                }
            }
        // The cutting edge, sampled along the same arc as the hand.
        for (double At : {Parry, BreakFree, Blow})
        {
            const double Trace = Swell(T, At - .43, At - .1, At + .13, At + .48);
            if (Trace <= 0.)
                continue;
            V Last = V::ZeroVector;
            for (int I = 0; I <= 16; ++I)
            {
                Actor Hero;
                Move(T - .009 * I, Hero);
                const V EdgeAt = Hero.Hilt + Hero.Steel.RotateVector(Tip);
                if (I)
                    Silk(Last, EdgeAt, 5.7, 0xffedc3, 1.62 * Trace * (1. - I / 16.));
                Last = EdgeAt;
            }
        }
        FRandomStream Pick(122);
        const V Mask = Bone(TEXT("Head")), Wheel = T < Release ? Bone(TEXT("Halo")) : Roll(T);
        Coal->SetWorldLocation(District + (T < Blow ? Target + Right * 27. : V(Mask.X - 18., Mask.Y, FMath::Max(38., Edge + 12.))));
        const double CoilLight = 2200. - 1760. * Swell(T, 5.65, 6.52, 7.66, 8.04);
        Coal->SetIntensity(5400. * Hot * (1. - Ease(T, 17.6, 19.6)) + CoilLight * Sweep +
                           9700. * (Flash(Parry) + Flash(Bind) + Flash(BreakFree)));
        const double Low = Ease(T, 14.45, Stone);
        ContactShade.GroundShade(Mask.X, Mask.Y, 111., 145., (.29 + Low * .57) * (1. - Ease(T, 17.42, 19.25)));
        ContactShade.GroundShade(Wheel.X, Wheel.Y, 151., 164., .51 * Swell(T, Rim, Stone, 16.61, 17.5));
        // The joints begin to spit light before the six arcs part.
        for (int I = 0; I < 6 && T > Rim && T < Split + 1.; ++I)
        {
            const V P = Arcs[I]->GetComponentLocation() - District;
            const V Joint = P + Arcs[I]->GetComponentQuat().RotateVector(V(0., -.134 * Radius, -.5 * Radius));
            const double Burn = Swell(T, Rim + .17 * I, Rim + .3 + .17 * I, Split, Split + .84);
            Dot(Joint, 43., Hues[I], Burn * 1.2);
            for (int J = 0; J < 9; ++J)
            {
                const double D = FMath::Frac(3. * T + .39 * J);
                const V Tail = V(33. * cos(J), 49. * sin(J), 76. - 121. * D);
                Silk(Joint + Tail * D, Joint + Tail * (D + .09), 1.6, 0xffce75, 1.6 * Burn * (1. - D));
            }
        }
        ContactShade.Apply(Shade, Shade->GetMaterial(0));
        Shade->SetWorldLocation(District - Up * 2.32);
        // Ballistic flecks go ahead of the slower dust front.
        const V SplitAt = Roll(Split);
        const double Times[] = {Blow, Stone, Rim, Parry, Bind, Skid, BreakFree, Split};
        const V Places[] = {Contact, PalmStrike, WheelStrike, Deflect, ChestHit, KneelAt, Slash, SplitAt};
        for (int Event = 0; Event < UE_ARRAY_COUNT(Times); ++Event)
        {
            const double At = Times[Event];
            const V From = Places[Event];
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
            if (From.Z < 10.)
                for (int I = 0; I < 70; ++I)
                {
                    const double A = Burst.FRandRange(0., Tau), D = Age - Burst.FRandRange(0., .36);
                    const double Spread = Burst.FRandRange(97., 375.), R = Burst.FRandRange(22., 65.) * (1. + .57 * D);
                    const V P = From + V(cos(A), sin(A), 0.) * (Spread * (1. - exp(-2. * D))) + Up * (R * .16 + 17. * D);
                    if (D > 0.)
                        Clouds.Puff(P, Wide * R, Tall * R * .72, FLinearColor(.39f, .31f, .32f), .155 * Swell(D, 0., .15, .38, 1.72), I * .71);
                }
        }
        // Split the paving radially at each contact. The hot seam cools
        // to a dark fissure and the broken lips of the stone stay behind.
        for (int K = 0; K < 3; ++K)
        {
            const double D = T - Times[K == 2 ? 5 : K + 1];
            if (D <= 0.)
                continue;
            FRandomStream Rock(791 + K);
            const V Centre = K == 0 ? PalmStrike : K == 1 ? WheelStrike : KneelAt;
            const double Scale = K == 2 ? .54 : 1.;
            for (int I = 0; I < 11; ++I)
            {
                const double A = I * Tau / 11. + Rock.FRand() * .29;
                const V Dir(cos(A), sin(A), 0.), Side = Dir ^ Up;
                V Last(Centre.X, Centre.Y, -1.85);
                for (int J = 0; J < 9; ++J)
                {
                    const V Next = Last + (Dir * Rock.FRandRange(9., 27.) + Side * Rock.FRandRange(-14., 14.)) * Scale;
                    const V W = Side * ((10. - J) * .41 * Scale);
                    if (D > .027 * J)
                    {
                        Debris.Quad(Last - W, Next - W * .86, Next + W * .86, Last + W, Finish(0x130e23), Up);
                        Silk(Last + Up, Next + Up, 3.4, 0xffad46, 1.74 * exp(-2.6 * (D - .027 * J)));
                    }
                    Last = Next;
                }
                const double Speed = Rock.FRandRange(146., 386.), SizeOfChip = Scale * Rock.FRandRange(4., 13.);
                const double Flight = FMath::Min(D, Speed / 490.);
                const V P = Centre + Dir * (Scale * Flight * Rock.FRandRange(133., 328.)) +
                            Up * (Flight * (Speed - 490. * Flight) + SizeOfChip * .17);
                Debris.Block(P, V(1., .64, .46) * SizeOfChip, Finish(I % 3 ? 0x55475d : 0x998193),
                             FRotator(Flight * 483., I * 41., Flight * 275.));
            }
        }
        Debris.Apply(Chips, Chips->GetMaterial(0));
        // The shock catches in the inlaid wire. Each crossing picks up the
        // light as the front expands across the stone and loses it behind.
        if (T > Stone && T < Stone + 1.54)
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
        const double Dawn = Ease(T, Release - .12, Release + 1.72);
        L.Sun = 4.35 + 2.7 * Dawn;
        L.SunTint = FMath::Lerp(FLinearColor(1.f, .73f, .53f), FLinearColor(.57f, .84f, 1.f), Dawn);
        L.Face = .63;
        L.Rim = 3.2;
        L.Bounce = L.Fill = 0.;
        L.Sky = .89 + .57 * Dawn;
        L.Bloom = .32;
        L.Air = FMath::Lerp(FLinearColor(.046f, .084f, .16f), FLinearColor(.11f, .24f, .39f), Dawn);
        L.Veil = 584.;
        L.Density = .13;
        L.Haze = .51;
        L.Shadows = 2460.;
        Out.Dark = T < 0. ? 0. : 1. - Ease(T, 0., .73);
        if (Origin)
        {
            Pose(T);
            Shatter(T);
            Threads(T, Out.Camera, Out.Hero);
        }
    }
};
} // namespace
static const Billing LastBossBilling(TEXT("LastBoss"), TEXT("The Origin falls"), TEXT("The last thread is drawn tight."),
                                      []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<LastBoss, ESPMode::ThreadSafe>(); });
} // namespace Cinema

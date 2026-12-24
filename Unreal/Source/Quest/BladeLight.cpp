#include "Meadow.h"
#include "Camera/CameraActor.h"

// Brief light caught by the moving steel. Keep only the end of the recent
// swing. A creature lunging over the hand can obscure the contact for a few
// frames. Place the glint on the same sight line just ahead of its muzzle.
void AMeadowHUD::EdgeLight(bool Visible)
{
    using namespace Meadow;
    const double Now = HitTime;
    Sheen->SetVisibility(false);
#if !UE_BUILD_SHIPPING
    static const bool Bare = FParse::Param(FCommandLine::Get(), TEXT("QuestNoTrails"));
    if (Reviewing && Bare)
        Visible = false;
#endif
    if (!Visible || Now < .17 || Now > .56)
    {
        EdgeHistory.Reset();
        return;
    }
    if (!EdgeHistory.IsEmpty() && (Now <= EdgeHistory.Last().At || Now - EdgeHistory.Last().At > .17))
    {
        EdgeHistory.Reset();
    }
    constexpr double Memory = .072;
    const double Start = Now - Memory;
    while (EdgeHistory.Num() >= 2 && EdgeHistory[1].At < Start)
        EdgeHistory.RemoveAt(0, 1, EAllowShrinking::No);
    EdgeHistory.Add({Now, Sword->GetComponentLocation(), Sword->GetComponentQuat()});

    const double Strength = FMath::SmoothStep(.255, .345, Now) * (1. - FMath::SmoothStep(.393, .505, Now));
    if (Strength <= 0.)
        return;
    const auto &Weapon = Appearance->Weapon;
    const bool Axe = Weapon.Is(TEXT("Axe"));
    const bool Hammer = Weapon.Is(TEXT("Mace"));
    const bool Spear = Weapon.Is(TEXT("Spear"));
    const bool Point = Spear || (Gesture.Move == Rowan::Stroke::Drive && !Hammer && !Axe);
    const V Length = Spear    ? LanceAxis * LanceTip
                     : Axe    ? V(0, 34, 95)
                     : Hammer ? V(0, 14, 102)
                              : V(0, 0, Weapon.BladeEnd());
    const V Eye = RoadCamera->GetActorLocation();
    auto Project = [&](V P) {
        const V Ray = P - Eye;
        return Eye + Ray * ((-119. - Eye.X) / Ray.X);
    };
    const auto &Frame = EdgeHistory.Last();
    const V Tip = Project(Frame.Grip + Frame.Aim.RotateVector(Length));
    const V Edge = Tip - Project(Frame.Grip);
    Mesh Ray(false);
    // Cast a very short highlight along the bevel. A thrust catches light
    // at the spearhead only. Blunt weapons have no lengthwise cutting edge.
    const V Shine = Axe ? Frame.Aim.RotateVector(V(0, 0, 16)) : Edge * (Hammer ? .09 : Point ? .136 : .369);
    const V Half = V(0, Shine.Y, Shine.Z);
    const V Centre = (Axe || Hammer) ? Tip : Tip - Half;
    const V Normal = (V(1, 0, 0) ^ Half).GetSafeNormal();
    Ray.Glow(Centre, Half * 1.44, Normal * 8.0, Finish(0x89caff, 1, 0, Strength * .54));
    Ray.Glow(Centre, Half * 1.30, Normal * 2.55, Finish(0xe6fbff, 1, 0, Strength * 1.85));
    if (!Point && !Hammer)
    {
        // Reconstruct the sweep from successive wrist transforms. Sampling
        // the rotation avoids straight chords at low refresh rates. There
        // is no effect in a guard, a turn, or across two different weapons.
        const double Width = Axe ? .128 : .245;
        bool First = true;
        for (int I = 1; I < EdgeHistory.Num(); ++I)
        {
            const auto &A = EdgeHistory[I - 1], &B = EdgeHistory[I];
            const double T0 = FMath::Max(A.At, Start);
            int Samples = FMath::Clamp(FMath::CeilToInt((B.At - T0) * 128), 1, 10);
            for (int J = First ? 0 : 1; J <= Samples; ++J)
            {
                const double T = FMath::Lerp(T0, B.At, double(J) / Samples);
                const double F = (T - A.At) / (B.At - A.At);
                const V Grip = FMath::Lerp(A.Grip, B.Grip, F);
                const V Reach = FQuat::Slerp(A.Aim, B.Aim, F).RotateVector(Length);
                const double Weight = FMath::Clamp((T - Start) / Memory, 0., 1.);
                const V Outer = Project(Grip + Reach * (.925 + Weight * .058));
                const V Core = Outer - Project(Grip);
                const double Gain = Strength * FMath::Square(Weight);
                Ray.TrailRow(Outer, Core * (Width * (.22 + .78 * Weight)), Gain, First);
                First = false;
            }
        }
    }
    Ray.Apply(Sheen, Haze);
    Sheen->SetVisibility(true);
}

#include "Bestiary.h"
#include "RowanMotion.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"

namespace Bestiary
{
Form Identify(const FString &Name, const FString &Family, bool Boss, int Zone)
{
    if (Name.IsEmpty())
        return {};
    if (Name.EndsWith(TEXT("Mantis")))
        return {TEXT("LeafMantis"), 115};
    if (Name == TEXT("Field Guardian"))
        return {TEXT("FieldGuardian"), 114, 151};
    if (Name.EndsWith(TEXT("Wasp")))
        return {TEXT("AmberWasp"), 106, 109, 44};
    if (Name.EndsWith(TEXT("Moth")))
        return {TEXT("NightMoth"), 106, 120, 42};
    if (Name.Contains(TEXT("Spider")) || Name.Contains(TEXT("Widow")) || Name.Contains(TEXT("Arachne")))
        return {Boss ? TEXT("PrismWidow") : TEXT("WoodWidow"), 112, 175};
    if (Name.EndsWith(TEXT("Beetle")))
        return {TEXT("SunBeetle"), 111, 145};
    return {};
}

namespace
{
using V = FVector;
using T = FTransform;
constexpr double Circle = 2 * UE_DOUBLE_PI;

double Ease(double Time, double A, double B)
{
    return FMath::SmoothStep(A, B, Time);
}

double Beat(double Time, double Start, double Peak, double Release, double End)
{
    return Ease(Time, Start, Peak) * (1 - Ease(Time, Release, End));
}

FName Key(const TCHAR *Stem, int Side)
{
    return FName(*(FString(Stem) + (Side < 0 ? TEXT("Near") : TEXT("Far"))));
}

// Edit a hierarchy in stage space using the original bind vectors, independent
// of the FBX bone roll. Children follow their parent until explicitly posed.
// Publish the complete pose once, so a fast claw cannot lag a frame behind.
struct Skeleton
{
    UPoseableMeshComponent *Rig;
    const FReferenceSkeleton &Ref;
    TArray<T> &Local;
    T Basis;
    Skeleton(UPoseableMeshComponent *Mesh)
        : Rig(Mesh), Ref(Mesh->GetSkinnedAsset()->GetRefSkeleton()), Local(Mesh->BoneSpaceTransforms)
    {
        Basis = T::Identity;
        Local = Ref.GetRefBonePose();
        const V Forward = At(TEXT("Forward"));
        ensureAlwaysMsgf(Forward.Size() > .1, TEXT("Missing reference axis on %s"),
                         *Mesh->GetSkinnedAsset()->GetName());
        Basis = T(FRotator(0, -90 - Forward.Rotation().Yaw, 0), V::ZeroVector,
                  V(100. / FMath::Max(.1, Forward.Size())));
    }
    int Index(FName Name) const { return Ref.FindBoneIndex(Name); }
    bool Has(FName Name) const { return Index(Name) != INDEX_NONE; }
    T Frame(int I, bool Rest = false) const
    {
        if (I == INDEX_NONE)
            return Basis;
        return (Rest ? Ref.GetRefBonePose()[I] : Local[I]) * Frame(Ref.GetParentIndex(I), Rest);
    }
    V At(FName Name, bool Rest = false) const { return Frame(Index(Name), Rest).GetLocation(); }
    void Set(int I, const T &World)
    {
        Local[I] = World.GetRelativeTransform(Frame(Ref.GetParentIndex(I)));
        Local[I].NormalizeRotation();
    }
    void Move(FName Name, V Delta, double Roll = 0, double Yaw = 0, double Bank = 0)
    {
        const int I = Index(Name);
        if (I == INDEX_NONE)
            return;
        T Pose = Frame(I);
        Pose.AddToTranslation(Delta);
        Pose.SetRotation(FRotator(Bank, Yaw, Roll).Quaternion() * Pose.GetRotation());
        Set(I, Pose);
    }
    void Turn(FName Name, double Roll, double Yaw = 0, double Bank = 0)
    {
        Move(Name, V::ZeroVector, Roll, Yaw, Bank);
    }
    // Bend in the original knee plane while preserving both segment lengths.
    // Keep the toe orientation independent of the shin.
    void Limb(const FString &Name, V Shift, double Toe)
    {
        const int A = Index(*Name), B = Index(*(Name + TEXT("Shin"))), C = Index(*(Name + TEXT("Foot")));
        if (A == INDEX_NONE || B == INDEX_NONE || C == INDEX_NONE)
            return;
        T Upper = Frame(A, true), Lower = Frame(B, true), Paw = Frame(C, true);
        const V U = Lower.GetLocation() - Upper.GetLocation();
        const V W = Paw.GetLocation() - Lower.GetLocation();
        const V Start = Frame(A).GetLocation();
        const V Goal = Paw.GetLocation() + Shift - Start;
        const double L = U.Size(), R = W.Size();
        const double D = FMath::Clamp(Goal.Size(), FMath::Abs(L - R) + .03, L + R - .03);
        const V Axis = Goal.GetSafeNormal();
        const double Along = (L * L - R * R + D * D) / (2 * D);
        const V Pole = V::VectorPlaneProject(U, (U + W).GetSafeNormal());
        const V Elbow = Axis * Along + V::VectorPlaneProject(Pole, Axis).GetSafeNormal() *
                                           sqrt(FMath::Max(0., L * L - Along * Along));
        Upper.SetLocation(Start);
        Upper.SetRotation(FQuat::FindBetweenVectors(U, Elbow) * Upper.GetRotation());
        Lower.SetLocation(Start + Elbow);
        Lower.SetRotation(FQuat::FindBetweenVectors(W, Axis * D - Elbow) * Lower.GetRotation());
        Paw.SetLocation(Start + Axis * D);
        Paw.SetRotation(FRotator(0, 0, Toe).Quaternion() * Paw.GetRotation());
        Set(A, Upper);
        Set(B, Lower);
        Set(C, Paw);
    }
    void Publish(V Location, double Size)
    {
        T World = Basis;
        World.SetLocation(Location);
        World.MultiplyScale3D(V(Size));
        Rig->SetWorldTransform(World);
        Rig->MarkRefreshTransformDirty();
        Rig->RefreshBoneTransforms();
    }
};

struct Motion
{
    const Cue &Q;
    const double Time, Wind, Hit, Snap, Recover, Flinch, Breath, Step, Run;
    double Height = 0;
    double Offset = 0;
    Motion(const Cue &In)
        : Q(In), Time(In.Clock + In.Phase),
          Wind(Beat(Q.HurtTime, 0, .225, .242, Rowan::Contact)),
          Hit(Beat(Q.HurtTime, .24, Rowan::Contact, .417, .79)),
          Snap(Beat(Q.HurtTime, .282, Rowan::Contact, .4, .58)),
          Recover(Beat(Q.HurtTime, .39, .515, .52, .92)),
          Flinch(Beat(Q.HitTime, Rowan::Contact, .466, .48, .71) * (1 - Hit)),
          Breath(sin(Time * 2.84)), Step(-566 * Q.Approach / Q.Stride), Run(Ease(Q.Approach, 0, .155))
    {
    }
    void StepLeg(Skeleton &M, const FString &Leg, double Phase, double HeightZ, double Pitch,
                 double Shift = 0, double Rise = 0) const
    {
        const double P = Step + Phase;
        const double T0 = P - floor(P);
        // Stance moves the foot backwards at road speed, then the toes lift.
        const double U = FMath::Max(0., 2 * T0 - 1);
        const double Heel = sin(UE_DOUBLE_PI * U);
        const double Reach = T0 < .5 ? T0 - .25 : .25 - .5 * Ease(U, 0, 1);
        M.Limb(Leg, V(0, Shift + Reach * Q.Stride * Run, Rise + HeightZ * Heel * Run),
               Pitch * Heel * Run * (2 * U - 1));
    }
    double GroundY(const Skeleton &M) const
    {
        const double Target = FMath::Clamp(-82. - M.At(TEXT("Impact")).Y * Q.Size, -12., Q.Mark);
        return FMath::Lerp(Q.Mark + Offset + 20 * Flinch + 19 * Wind, Target, Hit);
    }
    // Shift the toes in the opposite direction to the body during stance.
    // On a charge each foot leaves its original mark, then lands under the
    // new centre of mass. Break contact in alternating sets on the way back.
    void Bound(Skeleton &M, const FString &Leg, double Phase, bool Front,
               double Leap, double Fold, double Splay = 0) const
    {
        const double T0 = Q.HurtTime;
        const double Drive = (Q.Mark - GroundY(M)) / Q.Size;
        const double Order = FMath::Frac(Phase);
        const double TakeOff = .178 + (Front ? 0 : .073) + Order * .027;
        const double Touch = .368 + (Front ? 0 : .074) + Order * .046;
        const double Air = Ease(T0, TakeOff, Touch);
        const double Kick = sin(Air * UE_DOUBLE_PI);
        const double Back = Ease(T0, .426 + .129 * Order, .676 + .154 * Order);
        const double Lift = sin(Back * UE_DOUBLE_PI);
        const double Goal = FMath::Max(0., Q.Mark - FMath::Max(-12., -82. - M.At(TEXT("Impact")).Y * Q.Size)) / Q.Size;
        double Plant = Drive - Goal * Air * (1 - Back);
        Plant = FMath::Clamp(Plant, -32., 32.);
        const double Up = Leap * (Kick + .66 * Lift) + Fold;
        StepLeg(M, Leg, Phase, 24, 21, Plant + Splay, Up);
        M.Turn(*(Leg + TEXT("Foot")), 32 * Kick - 21 * Lift);
    }

    void Insect(Skeleton &M)
    {
        const bool Wings = M.Has(TEXT("WingNear"));
        const bool Silk = M.Has(TEXT("Silk"));
        const bool Mantis = M.Has(TEXT("ScytheNear"));
        const bool Spider = M.Has(TEXT("Leg3Near"));
        const double Tap = sin(Step * Circle * 2) * Run;
        if (Wings)
        {
            Height = 8 * sin(Time * 5.8) + 45 * Q.Approach + (Silk ? 26 : 41) * Wind +
                     (Silk ? 14 : -4) * Hit + (Silk ? 55 : 15) * Recover;
            M.Turn(TEXT("Body"), 4 * Breath + 16 * Wind - (Silk ? 5 : 12) * Hit + 11 * Flinch,
                   Silk ? 11 * Wind - 9 * Recover : 0, Silk ? 24 * Wind - 23 * Recover : 0);
            M.Turn(TEXT("Head"), -3 * Breath - 10 * Wind + 8 * Hit);
            M.Turn(TEXT("Tail"), 9 * Breath - 24 * Wind + 14 * Hit - 18 * Recover);
            M.Turn(TEXT("Sting"), 13 * sin(Time * 5.8 - .5) + 35 * Hit - 22 * Wind);
        }
        else
        {
            const double Crouch = Spider ? 17 : Mantis ? 10 : 9;
            const double Apex = Beat(Q.HurtTime,.206,.302,.305,.38);
            Height = (Mantis ? 4 : Spider ? 29 : 17) * Apex +
                     (Mantis ? 1 : 9) * Beat(Q.HurtTime,.448,.549,.577,.696);
            M.Move(TEXT("Body"), V(0, Wind * 6 - 7 * Hit, 2 * Breath - Crouch * Wind + 3 * Tap + 2 * Hit),
                   (Spider ? 13 : -9) * Wind + (Spider ? -4 : 4) * Hit + 8 * Flinch, 4 * Tap);
            M.Turn(TEXT("Head"), 4 * Breath + (Spider ? 31 : -13) * Wind +
                                  (Spider ? -14 : 4) * Hit + 7 * Flinch - 6 * Recover);
            M.Turn(TEXT("Tail"), -6 * Breath + 18 * Wind - 8 * Recover);
            if (Mantis)
                M.Turn(TEXT("Neck"), 3 * Breath + 17 * Wind - 13 * Hit - 4 * Recover);
        }
        for (int S : {-1, 1})
        {
            M.Turn(Key(TEXT("Antenna"), S), 11 * sin(6.2 * Time + S) + 22 * Wind - 30 * Snap);
            M.Turn(Key(TEXT("Jaw"), S), -9 * Wind + 17 * Snap, S * (5 + 3 * Breath + 28 * Wind - 8 * Hit));
            M.Turn(Key(TEXT("Shell"), S), -3 * Breath - 12 * Wind + 5 * Recover, 0, S * (4 + 14 * Wind));
            if (Wings)
            {
                const double Flap = Time * (Silk ? 19 : 34) + .19 * S;
                M.Turn(Key(TEXT("Wing"), S), -12 * cos(Flap), -S * 12 * sin(Flap),
                       S * (19 + 34 * sin(Flap)));
                M.Turn(Key(TEXT("Hindwing"), S), 14 * cos(Flap - .7), -S * 9 * sin(Flap),
                       S * (18 + 36 * sin(Flap - .7)));
            }
            if (Mantis)
            {
                const double Lead = S < 0 ? 1. : .38;
                // Fold behind the brow, extend shoulder then elbow, release
                // the hook last and carry it below the line of the cut.
                M.Turn(Key(TEXT("Arm"), S), 4 * sin(Time * 3 + S) + Lead * (32 * Wind + 37 * Hit) - 12 * Flinch);
                M.Turn(Key(TEXT("Elbow"), S), Lead * (-9 * Wind - 54 * Hit + 7 * Recover));
                M.Turn(Key(TEXT("Scythe"), S), Lead * (4 * Breath - 4 * Wind + 83 * Snap + 42 * Hit - 8 * Recover));
            }
        }
        for (int S : {-1, 1})
        {
            const int N = Mantis ? 2 : Spider ? 4 : 3;
            for (int I = 0; I < N; ++I)
            {
                const FString Name = FString::Printf(TEXT("Leg%d%s"), I, S < 0 ? TEXT("Near") : TEXT("Far"));
                if (Wings)
                {
                    M.Turn(*Name, 12 * sin(5 * Time + I) + (I == 0 ? 61 : 26) * Hit - 21 * Wind);
                    M.Turn(*(Name + TEXT("Shin")), 16 * sin(5 * Time + I - .6) + 26 * Hit);
                }
                else
                {
                    const bool Front = I == 0;
                    Bound(M, Name, (S < 0) * .5 + I * (Spider ? .39 : .5), Front,
                          Spider ? 35 : Mantis ? 17 : 26, Front ? (Spider ? 17 : 12) * Wind : 0,
                          Spider && Front && S < 0 ? 14 * Hit : 0);
                }
            }
        }
    }
};
}

FVector Animate(UPoseableMeshComponent *Rig, const Form &Shape, const Cue &Action)
{
    Skeleton M(Rig);
    Motion Anim(Action);
    Anim.Insect(M);
    const V Point = M.At(TEXT("Impact"));
    const double Y = Anim.GroundY(M);
    const V Position(0, Y + 566 * Action.Approach, Shape.Lift + Anim.Height - 3.);
    M.Publish(Position, Action.Size);
    return Position + Point * Action.Size;
}
}

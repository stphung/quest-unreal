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
    if (Name.EndsWith(TEXT("Serpent")))
        return {Zone == 5 ? TEXT("EmberAdder") : TEXT("GrassAdder"), 94, 134};
    if (Name.EndsWith(TEXT("Eel")))
        return {TEXT("BrineEel"), 95, 154, 9};
    if (Name.EndsWith(TEXT("Grub")))
        return {TEXT("AmberGrub"), 119, 142};
    if (Name.EndsWith(TEXT("Toad")))
        return {TEXT("MarshToad"), 97, 128};
    if (Name.EndsWith(TEXT("Sprout")))
        return {TEXT("BriarSprout"), 77, 116};
    if (Name == TEXT("Sporeling Queen"))
        return {TEXT("SporeQueen"), 77, 129};
    if (Name == TEXT("Thicket Horror"))
        return {TEXT("BriarHorror"), 109, 155};
    if (Name.EndsWith(TEXT("Boar"))) return {TEXT("FieldBoar"), 117, 126};
    if (Name.EndsWith(TEXT("Hare")) || Name.EndsWith(TEXT("Rabbit")))
        return {TEXT("GrassHare"), 104, 110};
    if (Name == TEXT("Dire Wolf Alpha")) return {TEXT("DireWolf"), 130, 156};
    if (Name.EndsWith(TEXT("Wolf"))) return {Boss?TEXT("WolfAlpha"):TEXT("DuskWolf"), 132, 145};
    if (Name.EndsWith(TEXT("Hound")) || Name.EndsWith(TEXT("Hellhound")) || Name.EndsWith(TEXT("Jackal")))
        return {Zone == 15 || Zone == 25 ? TEXT("PrismJackal") : TEXT("EmberHound"), 131, 151};
    if (Name.EndsWith(TEXT("Lynx"))) return {TEXT("BriarLynx"), 116, 143};
    if (Name.EndsWith(TEXT("Bear"))) return {TEXT("FrostBear"), 118, 151};
    if (Name.EndsWith(TEXT("Goat"))) return {TEXT("CliffGoat"), 113, 147};
    if (Name.EndsWith(TEXT("Ram"))) return {TEXT("CragRam"), 124, 147};
    if (Name.EndsWith(TEXT("Moose"))) return {TEXT("ReedMoose"), 114, 151};
    if (Name.EndsWith(TEXT("Mammoth"))) return {TEXT("FrostMammoth"), 152, 202};
    if (Name.EndsWith(TEXT("Salamander"))) return {TEXT("LavaNewt"), 134, 164};
    if (Name.EndsWith(TEXT("Behemoth")) || Name.EndsWith(TEXT("Ravager")))
        return {TEXT("RiftRavager"), 130, 159};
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

    void Serpent(Skeleton &M)
    {
        const bool Eel = !M.Has(TEXT("Curl5"));
        const double Slither = sin(Step * Circle);
        const double Dive = Beat(Q.HurtTime,.161,.31,.336,.51);
        if (Eel)
            Height = sin(Time*4.5)*9 + 44*Wind - 13*Hit + 23*Recover;
        M.Move(TEXT("Body"), V(Slither*7*Run, -8*Hit, Breath*2),
               (Eel?9:3)*Wind - 3*Hit + 5*Flinch, 11*Slither*Run + 6*Wind - 5*Hit);
        // Release the bend near the ground before the neck and head snap
        // level. The return wave propagates back into the supporting loop.
        const double Strike[] = {-9,-21,-35,-14,38,32,9};
        const double Prime[] = {4,10,1,-3,-15,-12,14};
        const double Swim[] = {7,-24,-47,-12,29,29,22};
        for (int I = 0; I < 7; ++I)
        {
            const double Wave = sin(4*Time-.61*I);
            const double Lead = Beat(Q.HurtTime,.19+.013*I,.325+.008*I,.411+.014*I,.739+.019*I);
            M.Turn(*FString::Printf(TEXT("Coil%d"),I),
                   (Eel?3:1.3)*Wave + Prime[I]*Wind + (Eel?Swim[I]:Strike[I])*Lead,
                   3*sin(Time*3 - I*.55) + (Run*11+3*Recover)*sin(Step*Circle-I*.7));
            M.Turn(*FString::Printf(TEXT("Curl%d"),I),
                   (Eel?15:1.4)*sin(4.6*Time-.96*I) - (Eel?4:1)*Dive,
                   (Run*11+3)*sin(Time*6-I*.92) + (I<3?4:-4)*Hit);
        }
        M.Turn(TEXT("Head"),-6*Breath+16*Wind-13*Hit+7*Flinch-9*Recover,-7*Slither*Run);
        M.Turn(TEXT("Chin"),9+6*Breath-50*Wind-19*Dive+13*Snap);
        M.Move(TEXT("Tongue"),V(0,4-9*sin(8*Time)-19*Wind,0), 9*sin(Time*12));
    }

    void Grub(Skeleton &M)
    {
        // The trailing segments bunch together and a wave lifts the mandibles.
        const double T = Q.HurtTime;
        M.Move(TEXT("Body"),V(0,0,1+Breath),10*Flinch-8*Wind+4*Run*sin(Step*Circle));
        for (int I=0; I<6; ++I)
        {
            const double Pulse = Beat(T,.079+.036*I,.195+.036*I,.24+.036*I,.537+.042*I);
            const double Crawl = sin(Step*Circle-I*.88)*Run;
            M.Move(*FString::Printf(TEXT("Ring%d"),I),
                   V(3*sin(Time*3-.8*I),10*Crawl+4*I*Wind-5*I*Pulse,
                     (1+I*1.2)*FMath::Max(0.,Crawl) + I*I*1.83*Pulse + (I+1)*.57*Breath),
                   Pulse*I*4 - 2*Wind*I, Crawl*5);
        }
        M.Turn(TEXT("Head"),-15*Hit+29*Wind-9*Recover+7*Breath);
        for(int S:{-1,1})
            M.Turn(Key(TEXT("Pincer"),S), 8*Breath+15*Hit, S*(4+36*Wind-13*Snap));
    }

    void Toad(Skeleton &M)
    {
        const double Hop = Run*FMath::Max(0.,sin(Step*Circle));
        const double Leap = Beat(Q.HurtTime,.20,.306,.318,.448);
        Height = 32*Hop + 29*Leap + 17*Beat(Q.HurtTime,.49,.6,.618,.774);
        M.Move(TEXT("Body"),V(0,9*Wind-16*Hit, 2*Breath - 17*Wind - 6*Hit + 13*Leap),
               9*Hop - 9*Wind+9*Hit+8*Flinch-5*Recover);
        M.Turn(TEXT("Head"),4*Breath+18*Wind+6*Hit-11*Recover);
        M.Turn(TEXT("Chin"),4-24*Wind-28*Hit+2*Breath);
        M.Move(TEXT("Sac"),V(0,-6*Wind,-7*Wind+5*Breath));
        const double Stick = Beat(Q.HurtTime,.304,Rowan::Contact,.421,.563);
        M.Move(TEXT("Lick"),V(0,-41*Stick,-13*Stick));
        M.Move(TEXT("Tip"),V(0,-46*Stick,-15*Stick));
        for(int S:{-1,1})
        {
            Bound(M,Key(TEXT("Front"),S).ToString(),S<0?.0:.28,true,14,13*(Hop+Leap));
            Bound(M,Key(TEXT("Hind"),S).ToString(),S<0?.23:.43,false,8,7*Hop,
                  22*Hop + 28*Leap - 13*Recover);
        }
    }

    void Plant(Skeleton &M)
    {
        const bool Maw = M.Has(TEXT("Chin"));
        const bool Cap = M.Has(TEXT("Cap"));
        const double Roll = Run*sin(Step*Circle);
        Height = (Maw?12:23)*Beat(Q.HurtTime,.222,.315,.332,.422);
        M.Move(TEXT("Body"),V(8*Roll,0,3*Breath-8*Wind+6*Hit),
               6*Wind+(Maw?-9:4)*Hit+9*Flinch,12*Wind-14*Hit+6*Roll);
        for(int I=0; I<4; ++I)
        {
            const double Drive = Beat(Q.HurtTime,.164+.034*I,.3+.026*I,.408+.026*I,.64+.049*I);
            const double Bend = I<2?-1:1;
            M.Turn(*FString::Printf(TEXT("Stem%d"),I),3*sin(Time*3-I*.96) +
                   Bend*((Maw?29:Cap?4:9)*Drive - (Maw?16:9)*Wind) + 3*Roll,4*Breath);
        }
        M.Turn(TEXT("Head"),-5*Breath+19*Wind+3*Hit-15*Recover-6*Roll,-14*Wind+11*Hit);
        M.Turn(TEXT("Cap"),5*Breath-17*Wind+8*Hit+16*Recover);
        M.Turn(TEXT("Bud"),9*sin(5*Time)-32*Wind+21*Hit);
        M.Turn(TEXT("Chin"),-39*Wind+14*Snap-23*Recover);
        for(int S:{-1,1})
        {
            const double Strike = (S<0?1.:Cap?.83:.23);
            const double Whip = Strike * Beat(Q.HurtTime,.208,.362,.424,.681);
            M.Turn(Key(TEXT("Vine"),S),7*sin(4*Time+S) + 28*Wind + Strike*(19*Hit - 16*Recover),
                   S*(16*Wind - 11*Snap));
            M.Move(Key(TEXT("Hook"),S), V(0,(Maw?-12:Cap?-65:-45)*Whip,8*Whip),
                   -3*Breath-12*Wind+Strike*(-9*Hit-8*Snap+18*Recover),-S*13*Hit);
            for(int I=0; I<2; ++I)
                Bound(M,Key(I==0?TEXT("Root0"):TEXT("Root1"),S).ToString(),
                      FMath::Frac((S<0?.0:.54)+.43*I),I==0,26,2*Wind);
        }
    }

    void Beast(Skeleton &M)
    {
        const bool Hare = M.Has(TEXT("Cottontail"));
        const bool Tusk = M.Has(TEXT("Matriarch"));
        const bool Boar = !Hare && !M.Has(TEXT("Neck"));
        const bool Grazer = M.Has(TEXT("Grazer"));
        const bool Bear = M.Has(TEXT("Bruin"));
        const bool Lizard = M.Has(TEXT("Lizard"));
        const bool Charge = Tusk || Boar || Grazer;
        const bool Cat = M.Has(TEXT("Prowler"));
        const double Gallop = sin(Step*Circle)*Run;
        const double Rear = Beat(Q.HurtTime,.058,.216,.239,.356);
        const double Land = Beat(Q.HurtTime,.34,.441,.454,.592);
        const double Air = Beat(Q.HurtTime,.205,.298,.313,.445);
        const double BoundBack = Beat(Q.HurtTime,.481,.59,.613,.788);
        const double Spring = Hare?46:Cat?39:Charge?5:Bear?14:21;
        Height = Spring*(Air+.55*BoundBack) + (Hare?37:Cat?20:Tusk?2:7)*FMath::Max(0.,Gallop);
        const double Pitch = Charge ? (Grazer ? -5*Wind-11*Hit : -4*Wind+4*Snap)
                                    : (Bear?24:12)*Rear + 5*Air - (Lizard?1:7)*Land;
        M.Move(TEXT("Body"),V(4*Gallop,9*Wind-11*Hit,
                             2*Breath + (Tusk?2:4)*Gallop-(Charge?8:13)*Wind-5*Land),
               Pitch + 4*Flinch + (Hare?8:3)*Gallop, -4*Gallop+4*Wind-5*Hit);
        M.Turn(TEXT("Spine"), 2*Breath - 4*Gallop - (Charge?3:9)*Wind +
               (Lizard?17:5)*Hit + 3*Flinch - (Bear?5:1)*Recover,
               -4*Wind+3*Hit,4*Gallop);
        M.Turn(TEXT("Neck"), (Grazer? -24:Tusk?-4:9)*Wind+(Tusk?6:Grazer?-13:Lizard?13:1)*Snap
               - 2*Breath+5*Flinch);
        M.Turn(TEXT("Head"), (Boar?-9:Charge?-13:Hare?17:20)*Wind +
               (Boar?19:Grazer?4:Hare?-7:Tusk?6:-6)*Snap + 4*Breath - 6*Recover - 5*Gallop,7*Flinch);
        M.Turn(TEXT("Chin"), 4*Breath - 31*Wind - 23*Air + 18*Snap - 12*Recover);
        M.Turn(TEXT("Tail"), 13*sin(Time*6)+22*Wind-18*Hit, 19*sin(Time*4.4));
        for (int I=0; I<5; ++I)
            M.Turn(*FString::Printf(TEXT("Brush%d"),I), 6*sin(Time*4.2-I*.81)+5*Gallop+9*Wind-7*Hit,
                   (Lizard?15:6)*sin(Time*4.85-.78*I) + 9*Run*sin(Step*Circle-.52*I));
        if (Tusk)
            for (int I=0; I<6; ++I)
                M.Turn(*FString::Printf(TEXT("Trunk%d"),I), 5*sin(Time*3.32-I*.8)-5*Wind+
                       (I<3?14:24)*Beat(Q.HurtTime,.153+.027*I,.328+.026*I,.41+.026*I,.72+.019*I),
                       5*sin(Time*3-I*.42));
        for (int S : {-1,1})
        {
            M.Turn(Key(TEXT("Ear"),S), (Hare?9:4)*sin(Time*4.71+S) + (Hare?34:16)*Wind
                   +(Hare?22:9)*Air - 13*Land + 6*Flinch, S*(7*Breath-13*Hit));
            const double Near = S<0?0.:1.;
            const double P = (Hare?.082:Tusk?.47:.35)*Near;
            const double Reach = (Cat?23:Bear?21:Hare?14:9)*(Air+.61*Snap);
            Bound(M, Key(TEXT("Front"),S).ToString(),P,true, Charge?15:24,
                  (Bear?46:Charge?0:18)*Rear + (Cat?18:9)*Air, -Reach);
            Bound(M, Key(TEXT("Hind"),S).ToString(), FMath::Frac(.49+P),false,Charge?14:19,
                  (Hare?13:6)*Air, (Hare?26:17)*Air);
        }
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

double GuardHeight(UPoseableMeshComponent *Rig, const Form &Shape, double Scale)
{
    Skeleton M(Rig);
    const FName Anchor = M.Has(TEXT("Head")) ? FName(TEXT("Head")) : FName(TEXT("Body"));
    return FMath::Clamp(M.At(Anchor, true).Z * Scale + Shape.Lift - 3., 71., 139.);
}

FVector Animate(UPoseableMeshComponent *Rig, const Form &Shape, const Cue &Action)
{
    Skeleton M(Rig);
    Motion Anim(Action);
    if (M.Has(TEXT("Coil0")))
        Anim.Serpent(M);
    else if (M.Has(TEXT("Ring5")))
        Anim.Grub(M);
    else if (M.Has(TEXT("Lick")))
        Anim.Toad(M);
    else if (M.Has(TEXT("Stem0")))
        Anim.Plant(M);
    else if (M.Has(TEXT("Spine")) && M.Has(TEXT("FrontNearFoot")))
        Anim.Beast(M);
    else
        Anim.Insect(M);
    const V Point = M.At(TEXT("Impact"));
    const double Y = Anim.GroundY(M);
    const V Position(0, Y + 566 * Action.Approach, Shape.Lift + Anim.Height - 3.);
    M.Publish(Position, Action.Size);
    return Position + Point * Action.Size;
}
}

#include "ArmHarness.h"
#include "Physique.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ProceduralMeshComponent.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

namespace Meadow
{
namespace
{
using Anatomy::Turn;
using Anatomy::Vec;
constexpr auto Space = EBoneSpaces::WorldSpace;
// Frames along each part. A point lies between two of them.
constexpr int32 Stops = 17;
// The cuff begins a little before the elbow and the sleeve ends a little after.
constexpr double CuffFrom = -.3, SleeveTo = 1.3;

Vec To(const FVector &P)
{
    return {P.X, P.Y, P.Z};
}
FVector From(const Vec &P)
{
    return FVector(P.X, P.Y, P.Z);
}
FQuat From(const Turn &T)
{
    return FQuat(T.X, T.Y, T.Z, T.W);
}

// Metal is stiff. Find the pieces of a mesh, and give all points of a stiff one
// the same place on the limb. A stud belongs to the plate that it is set in.
template <typename Where> void Cut(ArmHarness::Strapped &Item, UProceduralMeshComponent *Part, Where Place)
{
    Item = {};
    Item.Part = Part;
    const FProcMeshSection *Section = Part ? Part->GetProcMeshSection(0) : nullptr;
    if (!Section || Section->ProcVertexBuffer.IsEmpty())
    {
        Item.Part = nullptr;
        return;
    }
    const auto &Mesh = Section->ProcVertexBuffer;
    const auto &Index = Section->ProcIndexBuffer;
    const int32 Count = Mesh.Num();
    for (const FProcMeshVertex &Vertex : Mesh)
    {
        Item.Points.Add(FVector3f(Vertex.Position));
        Item.Normals.Add(FVector3f(Vertex.Normal));
        Item.Tangents.Add(FVector3f(Vertex.Tangent.TangentX));
        Item.Along.Add(float(Place(Vertex.Position)));
    }
    TArray<int32> Root;
    for (int32 I = 0; I < Count; ++I)
        Root.Add(I);
    const auto Find = [&Root](int32 I) {
        while (Root[I] != I)
            I = Root[I] = Root[Root[I]];
        return I;
    };
    // Flat faces don't share their corners, so join those that meet.
    TMap<FIntVector, int32> Corners;
    for (int32 I = 0; I < Count; ++I)
    {
        const FVector P = Mesh[I].Position * 50.;
        const int32 Other = Corners.FindOrAdd(FIntVector(FMath::RoundToInt(P.X), FMath::RoundToInt(P.Y), FMath::RoundToInt(P.Z)), I);
        Root[Find(I)] = Find(Other);
    }
    for (int32 I = 0; I + 2 < Index.Num(); I += 3)
    {
        Root[Find(Index[I + 1])] = Find(Index[I]);
        Root[Find(Index[I + 2])] = Find(Index[I]);
    }
    struct Piece
    {
        FBox Box{ForceInit};
        TArray<int32> Points;
        double Metal = 0.;
        double Size() const { return Box.GetSize().Size(); }
    };
    TMap<int32, Piece> Found;
    for (int32 I = 0; I < Count; ++I)
    {
        Piece &At = Found.FindOrAdd(Find(I));
        At.Box += Mesh[I].Position;
        At.Points.Add(I);
        At.Metal += Mesh[I].UV0.Y;
    }
    TArray<Piece> Stiff;
    for (auto &[Key, At] : Found)
        if (At.Metal > .22 * At.Points.Num())
            Stiff.Add(MoveTemp(At));
    Stiff.Sort([](const Piece &A, const Piece &B) { return A.Size() > B.Size(); });
    for (int32 I = 0; I < Stiff.Num(); ++I)
    {
        const Piece &Small = Stiff[I];
        float Along = 0.f;
        for (int32 Point : Small.Points)
            Along += Item.Along[Point] / Small.Points.Num();
        const double Near = FMath::Max(.8, .05 * Small.Size());
        bool Set = false;
        for (int32 J = 0; J < I && !Set; ++J)
        {
            const Piece &Large = Stiff[J];
            if (Large.Size() < 1.8 * Small.Size() || !Large.Box.ExpandBy(Near).Intersect(Small.Box))
                continue;
            for (int32 A = 0; A < Small.Points.Num() && !Set; A += FMath::Max(1, Small.Points.Num() / 16))
                for (int32 B = 0; B < Large.Points.Num() && !Set; B += 2)
                    Set = FVector::DistSquared(Mesh[Small.Points[A]].Position, Mesh[Large.Points[B]].Position) < Near * Near;
            if (Set)
                Along = Item.Along[Large.Points[0]];
        }
        for (int32 Point : Small.Points)
            Item.Along[Point] = Along;
    }
}

// Move the part with one stop, and bend it by what the others differ. The part
// itself then carries most of the motion, which keeps a fast swing sharp.
template <typename Frame> void Bend(ArmHarness::Strapped &Item, int32 Home, Frame At)
{
    if (!Item.Part)
        return;
    const FVector Scale = Item.Part->GetComponentScale();
    FTransform Base = At(Home / (Stops - 1.));
    Base.SetScale3D(Scale);
    Item.Part->SetWorldLocationAndRotation(Base.GetLocation(), Base.GetRotation());
    const FMatrix Back = Base.ToMatrixWithScale().Inverse();
    FMatrix44f Now[Stops];
    double Moved = Item.Shown.Num() ? 0. : 1.;
    for (int32 I = 0; I < Stops; ++I)
    {
        FTransform Stop = At(I / (Stops - 1.));
        Stop.SetScale3D(Scale);
        Now[I] = FMatrix44f(Stop.ToMatrixWithScale() * Back);
        if (Item.Shown.Num())
            for (int32 R = 0; R < 4; ++R)
                for (int32 C = 0; C < 3; ++C)
                    Moved = FMath::Max(Moved, FMath::Abs(Now[I].M[R][C] - Item.Shown[I].M[R][C]) * (R == 3 ? 1. : 20.));
    }
    // Less than half a millimeter shows on nobody's screen.
    if (Moved < .05)
        return;
    Item.Shown = TArray<FMatrix44f>(Now, Stops);
    const int32 Count = Item.Points.Num();
    TArray<FVector> Points, Normals;
    TArray<FProcMeshTangent> Tangents;
    Points.SetNumUninitialized(Count);
    Normals.SetNumUninitialized(Count);
    Tangents.SetNumUninitialized(Count);
    for (int32 I = 0; I < Count; ++I)
    {
        const float Along = FMath::Clamp(Item.Along[I], 0.f, 1.f) * (Stops - 1);
        const int32 K = FMath::Min(int32(Along), Stops - 2);
        const FMatrix44f &A = Now[K], &B = Now[K + 1];
        const float T = Along - K;
        const auto Mix = [&](const FVector3f &P, float Shift) {
            float Out[3];
            for (int32 C = 0; C < 3; ++C)
                Out[C] = P.X * FMath::Lerp(A.M[0][C], B.M[0][C], T) + P.Y * FMath::Lerp(A.M[1][C], B.M[1][C], T) +
                         P.Z * FMath::Lerp(A.M[2][C], B.M[2][C], T) + Shift * FMath::Lerp(A.M[3][C], B.M[3][C], T);
            return FVector(Out[0], Out[1], Out[2]);
        };
        Points[I] = Mix(Item.Points[I], 1.f);
        Normals[I] = Mix(Item.Normals[I], 0.f).GetSafeNormal();
        Tangents[I] = FProcMeshTangent(Mix(Item.Tangents[I], 0.f).GetSafeNormal(), false);
    }
    Item.Part->UpdateMeshSection(0, Points, Normals, TArray<FVector2D>(), TArray<FColor>(), Tangents);
}
} // namespace

void ArmHarness::Wear(bool IsRight, UProceduralMeshComponent *Over, UProceduralMeshComponent *Upper, UProceduralMeshComponent *Lower,
                   UProceduralMeshComponent *Hand, UPoseableMeshComponent *Rig, const Hands &Build)
{
    Right = IsRight;
    Glove = Hand;
    const auto &Bones = Rig->GetSkinnedAsset()->GetRefSkeleton();
    // FBX importers disagree on the axes. The head says which way is ahead.
    const auto Joint = [&](const TCHAR *Name) {
        FTransform At = FTransform::Identity;
        for (int32 I = Bones.FindBoneIndex(Name); I != INDEX_NONE; I = Bones.GetParentIndex(I))
            At = At * Bones.GetRefBonePose()[I];
        return At.GetLocation();
    };
    const double Yaw = 90. - Joint(TEXT("Head")).Rotation().Yaw;
    const auto Resting = [&](const TCHAR *Name) { return To(FRotator(0, Yaw, 0).RotateVector(Joint(Name))); };
    Rest.Side = Right ? -1. : 1.;
    Rest.Shoulder = Resting(Right ? TEXT("SwordArm") : TEXT("GuardArm"));
    Rest.Elbow = Resting(Right ? TEXT("Forearm") : TEXT("GuardForearm"));
    Rest.Hand = Resting(Right ? TEXT("Grip") : TEXT("GuardGrip"));
    Rest.Heel = Resting(Right ? TEXT("ForearmTwistR") : TEXT("ForearmTwistL")) - Rest.Hand;
    Shape = &Build;
    Root = Resting(Right ? TEXT("ClavicleR") : TEXT("ClavicleL"));
    // The rounds of a shoulder plate slide over a ball, whatever their size.
    Cut(Plate, Over, [](const FVector &P) {
        return FMath::Clamp((40. - FMath::RadiansToDegrees(atan2(P.Z, P.Size2D()))) / 110., 0., 1.);
    });
    const double Upward = Rest.Upper(), Onward = Rest.Fore();
    Cut(Sleeve, Upper, [=](const FVector &P) { return -P.Z / (Upward * SleeveTo); });
    const FVector Way = From(Anatomy::Unit(Rest.Hand - Rest.Elbow));
    Cut(Cuff, Lower, [=](const FVector &P) { return ((P | Way) / Onward - CuffFrom) / (1. - CuffFrom); });
}

Anatomy::Rest ArmHarness::Drawn(double Size) const
{
    Anatomy::Rest Limb = Rest;
    Limb.Wrist = To(Right ? Shape->Right : Shape->Left);
    for (Vec *P : {&Limb.Shoulder, &Limb.Elbow, &Limb.Hand, &Limb.Heel, &Limb.Wrist})
        *P = *P * Size;
    return Limb;
}

// Hands with a wrist of their own point along Y. The bare hands point away from their heel.
Vec ArmHarness::Fingers() const
{
    const bool Wristed = !(Right ? Shape->Right : Shape->Left).IsZero();
    return Shape->Bare && !Wristed ? Anatomy::Unit(Rest.Heel * -1.) : Vec{0, 1, 0};
}

ArmHarness::Trial ArmHarness::Try(const FVector &Way, const FQuat &Wrist, const FQuat &Chest, double Burden, double ElbowOut,
                            const FVector &ShoulderSlide, double Holds, double Full) const
{
    const double Size = Full / FMath::Max(1., Rest.Upper() + Rest.Lower());
    const Anatomy::Rest Limb = Drawn(Size);
    const FQuat Asked = Chest.Inverse() * Wrist;
    const Vec Target = Limb.Shoulder + To(Chest.UnrotateVector(Way));
    const Anatomy::Settled Found =
        Anatomy::Settle(Limb, Root * Size, Limb.Shoulder,
                        {Target, Turn{Asked.X, Asked.Y, Asked.Z, Asked.W}, Fingers(), ElbowOut, Holds, 0., Burden,
                         To(Chest.UnrotateVector(ShoulderSlide)), Right ? 0. : Burden});
    return {Found.Got.Arm, Target};
}

FVector ArmHarness::Short(const FVector &Way, const FQuat &Wrist, const FQuat &Chest, double Burden, double ElbowOut,
                       const FVector &ShoulderSlide, double Full) const
{
    const Trial Found = Try(Way, Wrist, Chest, Burden, ElbowOut, ShoulderSlide, 1., Full);
    return Chest.RotateVector(From(Found.Target - Found.Arm.Hand));
}

FQuat ArmHarness::Swing(const FQuat &Old, const FQuat &New, double Share, const FVector &Way, const FQuat &Chest,
                     double ElbowOut, const FVector &ShoulderSlide, double Full) const
{
    const auto Inward = [&](const FQuat &Q) {
        const FQuat Held = Chest.Inverse() * Q;
        return Turn{Held.X, Held.Y, Held.Z, Held.W};
    };
    const auto Winds = [&](const Turn &Hold) {
        const Anatomy::Pose Arm = Try(Way, Chest * From(Hold), Chest, 0., ElbowOut, ShoulderSlide, 0., Full).Arm;
        return Anatomy::Wound(Arm, Hold(Fingers()), Hold({0, 0, 1}));
    };
    return Chest * From(Anatomy::Swing(Inward(Old), Inward(New), Share, Winds));
}

FVector ArmHarness::Place(UPoseableMeshComponent *Rig, const FVector &Target, FQuat Wrist, const FQuat &Chest, double Burden,
                       double ElbowOut, const FVector &ShoulderSlide, double Holds, double Loose, double Guide, bool FinishGrip, double Relax)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(QuestHero_RigArm);
    const FName Upper = Right ? TEXT("SwordArm") : TEXT("GuardArm");
    const FName Lower = Right ? TEXT("Forearm") : TEXT("GuardForearm");
    const FName Palm = Right ? TEXT("Grip") : TEXT("GuardGrip");
    const auto A = Rig->GetBoneTransformByName(Upper, Space);
    const auto B = Rig->GetBoneTransformByName(Lower, Space);
    const auto C = Rig->GetBoneTransformByName(Palm, Space);
    const FName Biceps = Right ? TEXT("ArmTwistR") : TEXT("ArmTwistL");
    const FName TwistBone = Right ? TEXT("ForearmTwistR") : TEXT("ForearmTwistL");
    const bool Split = Rig->GetBoneIndex(Biceps) != INDEX_NONE, Wristed = Rig->GetBoneIndex(TwistBone) != INDEX_NONE;
    const FTransform Muscle = Split ? Rig->GetBoneTransformByName(Biceps, Space) : A;
    const FTransform Radius = Wristed ? Rig->GetBoneTransformByName(TwistBone, Space) : C;
    static const FName NearRoll[] = {TEXT("ForearmRollR1"), TEXT("ForearmRollR2"), TEXT("ForearmRollR3"), TEXT("ForearmRollR4"),
                                     TEXT("ForearmRollR5"), TEXT("ForearmRollR6"), TEXT("ForearmRollR7")};
    static const FName FarRoll[] = {TEXT("ForearmRollL1"), TEXT("ForearmRollL2"), TEXT("ForearmRollL3"), TEXT("ForearmRollL4"),
                                    TEXT("ForearmRollL5"), TEXT("ForearmRollL6"), TEXT("ForearmRollL7")};
    static_assert(UE_ARRAY_COUNT(NearRoll) == Anatomy::Skin::Sections - 1 && UE_ARRAY_COUNT(FarRoll) == UE_ARRAY_COUNT(NearRoll));
    const FName *RollBones = Right ? NearRoll : FarRoll;
    const bool Rolls = Wristed && Rig->GetBoneIndex(RollBones[Anatomy::Skin::Sections - 2]) != INDEX_NONE;
    // Read the rest frames before moving any of their parents.
    FTransform Forearm[Anatomy::Skin::Sections - 1];
    if (Rolls)
        for (int32 I = 0; I < Anatomy::Skin::Sections - 1; ++I)
            Forearm[I] = Rig->GetBoneTransformByName(RollBones[I], Space);
    const FVector Socket = A.GetLocation();
    const double Full = (B.GetLocation() - Socket).Size() + (C.GetLocation() - B.GetLocation()).Size();
    // The rest pose is as large as the rig is drawn.
    const double Size = Full / FMath::Max(1., Rest.Upper() + Rest.Lower());
    Anatomy::Rest Limb = Drawn(Size);
    Limb.FitElbow = Rolls || Shape->SharedGrip;
    Limb.Reserve -= 1.24 * FMath::Clamp(Relax, 0., 1.) * (1. - Holds);
    const auto Inward = [&](const FVector &P) { return To(Chest.UnrotateVector(P)); };
    const FQuat Asked = Chest.Inverse() * Wrist;
    const Vec Ahead = Fingers();
    const FName Collar = Right ? TEXT("ClavicleR") : TEXT("ClavicleL");
    const bool Collared = Rig->GetBoneIndex(Collar) != INDEX_NONE;
    const FVector Start = Collared ? Rig->GetBoneLocationByName(Collar, Space) : Socket;
    const bool Rear = !Right && Shape->SharedGrip;
    const bool Following = Rear && Shape->ContinuingGrip;
    const FQuat Prior = Following ? Chest.Inverse() * Glove->GetComponentQuat() : FQuat::Identity;
    const Turn Previous{Prior.X, Prior.Y, Prior.Z, Prior.W};
    const Anatomy::Settled Found = Anatomy::Settle(
        Limb, Inward(Start), Inward(Socket),
        {Inward(Target), Turn{Asked.X, Asked.Y, Asked.Z, Asked.W}, Ahead, Rear ? 4. : ElbowOut, FMath::Clamp(Holds, 0., 1.),
         FMath::Clamp(Loose, 0., 1.), Burden, Inward(ShoulderSlide), Guide}, FinishGrip || Shape->SharedGrip, Following ? &Previous : nullptr);
    const FVector Shoulder = Chest.RotateVector(From(Found.Shoulder));
    const Anatomy::Reached &Now = Found.Got;
    const Anatomy::Pose &Arm = Now.Arm;
    const Turn &Eased = Now.Eased;
    const FVector Elbow = Chest.RotateVector(From(Arm.Elbow)), Hand = Chest.RotateVector(From(Arm.Hand));
    const FQuat Fist = From(Eased) * Asked;
    const Turn Hold{Fist.X, Fist.Y, Fist.Z, Fist.W};
    Wrist = Chest * Fist;
    const double Roll = Anatomy::Roll(Arm, Hold(Ahead), Hold({0, 0, 1}));
    const auto Outward = [&](const Turn &T) { return Chest * From(T); };

    // The skin. Every bone still turns with the chest here.
    const double Slant = Right ? Shape->RightSlant : Shape->LeftSlant;
    const FQuat Lift = Collared ? FQuat::FindBetweenVectors(Socket - Start, Shoulder - Start) : FQuat::Identity;
    const FQuat Local = Chest.Inverse() * Lift * Chest;
    const Turn Shrug{Local.X, Local.Y, Local.Z, Local.W};
    const Anatomy::Skin Skin = Anatomy::Flesh(Limb, Arm, Hold, Shape->CommonAxis, Slant, Rolls ? &Shrug : nullptr);
    if (Collared)
    {
        auto Clavicle = Rig->GetBoneTransformByName(Collar, Space);
        const FQuat By = Rolls ? Outward(Skin.Clavicle) * Chest.Inverse() : Lift;
        Clavicle.SetRotation(By * Clavicle.GetRotation());
        Rig->SetBoneTransformByName(Collar, Clavicle, Space);
    }
    const auto Move = [&](FName Name, FTransform Bone, const Turn &By, const FVector &Spot) {
        Bone.SetRotation(Outward(By) * Chest.Inverse() * Bone.GetRotation());
        Bone.SetLocation(Spot);
        Rig->SetBoneTransformByName(Name, Bone, Space);
    };
    Move(Upper, A, Split ? Skin.Shoulder : Skin.Biceps, Shoulder);
    if (Split)
        Move(Biceps, Muscle, Skin.Biceps, Shoulder + Outward(Skin.Biceps).RotateVector(Chest.UnrotateVector(Muscle.GetLocation() - Socket)));
    const FVector WristAt = Chest.RotateVector(From(Skin.Wrist));
    Move(Lower, B, Skin.Ulna, Elbow);
    if (Rolls)
        for (int32 I = 1; I < Anatomy::Skin::Sections; ++I)
            Move(RollBones[I - 1], Forearm[I - 1], Skin.Forearm(I), FMath::Lerp(Elbow, WristAt, double(I) / Anatomy::Skin::Sections));
    if (Wristed)
        Move(TwistBone, Radius, Skin.Radius, WristAt);
    Move(Palm, C, Hold, Hand);
    Glove->SetWorldLocationAndRotation(Hand, Wrist);
    ForearmInHand = Wrist.UnrotateVector(WristAt - Elbow);
    Missed = FVector::Distance(Target, Hand);
#if !UE_BUILD_SHIPPING
    // One line for each hand and picture. It finds the moments of a film where a
    // hand is asked for more than an arm can do.
    static const bool Watched = FParse::Param(FCommandLine::Get(), TEXT("QuestHands"));
    if (Watched)
        UE_LOG(LogTemp, Display, TEXT("Quest hands %s eased %.1f missed %.1f"), Right ? TEXT("right") : TEXT("left"),
               FMath::RadiansToDegrees(Eased.Angle()), Missed);
#endif

    // The plate rides on the shoulder. A raised arm pushes it out and up, clear
    // of the neck.
    // The fitted cap on Rowan is narrower than the span of the shoulders.
    const double Broad = Rolls ? .66 : FMath::Abs(Rest.Shoulder.X) / 29.;
    const double Clear = 1.9 * Anatomy::Ease(60, 120, Anatomy::Raised(Arm.Upper));
    // As the elbow goes behind the back, the front strap draws the saddle
    // back over the deltoid instead of leaving it against the breastplate.
    const double Back = 5. * FMath::Min(0., Arm.Upper.Y);
    const FVector Seat = Shoulder + Chest.RotateVector(FVector(Rest.Side * (1. + Clear), -4. + Back, -3. + Clear) * Broad);
    // A broad outer row sits halfway down the cap by angle, even when
    // strapped to the biceps. Take up the slack on a raise, keeping the
    // collar and the last row fixed at their original shares.
    const double Taut = Anatomy::Ease(20., 70., Anatomy::Raised(Arm.Upper));
    TRACE_CPUPROFILER_EVENT_SCOPE(QuestHero_ArmSections);
    Bend(Plate, 5, [&](double Low) {
        Low += Taut * Low * (1. - Low);
        const FQuat Turned = Outward(Anatomy::Lame(Arm.Upper, Rest.Side, Low));
        // The strap also pulls the lower edge along the arm. The collar
        // stays put, and each rigid piece keeps a single transform.
        const FVector Pull = Chest.RotateVector(From(Arm.Upper)) - Turned.RotateVector(FVector::DownVector);
        return FTransform(Turned, Seat + Pull * (Low * 8. * Broad));
    });
    // Both sleeves lean into the elbow and meet half way through the bend.
    const double Crease = FMath::Min(Arm.Bend, FMath::DegreesToRadians(84.));
    Bend(Sleeve, 7, [&](double Along) {
        const double T = Along * SleeveTo;
        const Turn Lean = Anatomy::About(Arm.Hinge, Crease * Anatomy::Ease(.7, 1.3, T));
        const FQuat Leaning = Outward(Lean * Anatomy::Follow(Anatomy::Down, Arm.Upper, Rest.Side, 1.) *
                                  Anatomy::About(Anatomy::Down, Arm.Twist * Anatomy::Ease(.05, .8, T)));
        return FTransform(Leaning, Elbow - Leaning.RotateVector(From(Anatomy::Down * Limb.Upper())));
    });
    Bend(Cuff, 11, [&](double Along) {
        const double T = CuffFrom + Along * (1. - CuffFrom);
        const Turn Lean = Anatomy::About(Arm.Hinge, -Crease * (1. - Anatomy::Ease(-.2, .2, T)));
        const Turn Rolled = Anatomy::About(Arm.Lower, Roll * Anatomy::Ease(.05, .95, T));
        return FTransform(Outward(Lean * Rolled * Arm.LowerTurn), Elbow);
    });
    return Hand;
}
} // namespace Meadow

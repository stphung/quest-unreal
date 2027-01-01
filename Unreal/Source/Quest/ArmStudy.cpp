#include "ArmStudy.h"
#include "ArmAudit.h"
#include "ElbowStudy.h"
#include "Meadow.h"
#include "Physique.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/SkeletalMesh.h"
#include "UnrealClient.h"

#if !UE_BUILD_SHIPPING
// Both arms through everything that the game and the films ask of them, on the
// player's own figure and gear. Tools/check_arms.py films it from close by, and
// measures how the armor stays on the body.
namespace Meadow::ArmStudy
{
namespace
{
// A hand about its own shoulder, in centimeters on Rowan. X is away from the
// body, Y ahead and Z up. Along is where the fingers point and Thumb the way
// that the thumb does.
struct Hold
{
    FVector At, Along, Thumb;
};
const Hold Hang{{9, 9, -84}, {-.06, .3, -1}, {-.15, 1, .3}}, Ahead{{4, 86, 2}, {0, 1, 0}, {0, .1, 1}},
    Above{{12, 10, 88}, {-.05, .1, 1}, {-.25, -1, 0}}, Aside{{86, 8, 4}, {1, .05, 0}, {0, .35, 1}},
    Brow{{-12, 38, 34}, {-.72, -.05, .62}, {.2, -.9, .35}}, Across{{-46, 36, -10}, {-1, .12, .1}, {.1, .2, 1}},
    Ready{{-13, 45, -52}, {-.15, 1, .1}, {0, -.2, 1}}, Wound{{8, -6, 42}, {-.2, .1, 1}, {.25, -1, -.35}},
    Through{{-52, 42, -48}, {-.7, .65, -.5}, {-.55, .1, .8}}, Behind{{14, -40, -72}, {0, -.45, -1}, {-.1, 1, -.35}};

struct Beat
{
    double At;
    const Hold &Right, &Left;
    double Armed = 0.;
};
const Beat Exercise[] = {
    {0., Hang, Hang},           {.4, Hang, Hang},          {1.2, Ahead, Ahead},       {2., Above, Above},
    {2.3, Above, Above},        {3.1, Aside, Aside},       {3.9, Hang, Hang},         {4.7, Brow, Hang},
    {5., Brow, Hang},           {5.8, Hang, Brow},         {6.1, Hang, Brow},         {6.8, Across, Hang},
    {7.6, Hang, Across},        {8.4, Ready, Hang, 1.},   {8.7, Ready, Hang, 1.},   {9.3, Wound, Hang, 1.},
    {9.6, Through, Hang, 1.}, {9.8, Through, Hang, 1.}, {10.4, Ready, Hang, 1.}, {11., Behind, Behind},
    {11.5, Hang, Hang}};

// The hand swings about the shoulder. It never cuts through the chest.
FVector Swing(const FVector &A, const FVector &B, double T)
{
    const FQuat Turn = FQuat::FindBetweenVectors(A, B);
    return FQuat::Slerp(FQuat::Identity, Turn, T).RotateVector(A.GetSafeNormal()) * FMath::Lerp(A.Size(), B.Size(), T);
}
FQuat Palm(const Hold &At, double Side)
{
    const FVector Mirror(Side, 1., 1.);
    return FRotationMatrix::MakeFromYZ(At.Along * Mirror, At.Thumb * Mirror).ToQuat();
}
} // namespace

Reaching At(double Seconds, const Physique &Body, bool Spear)
{
    int I = 0;
    while (I < int(UE_ARRAY_COUNT(Exercise)) - 2 && Seconds > Exercise[I + 1].At)
        ++I;
    const Beat &A = Exercise[I], &B = Exercise[I + 1];
    const double T = FMath::SmoothStep(A.At, B.At, Seconds);
    Reaching Out;
    Out.Armed = FMath::Lerp(A.Armed, B.Armed, T);
    Out.Right = Body.SwordArm + Swing(A.Right.At, B.Right.At, T) * FVector(-1, 1, 1) * Body.Reach;
    Out.Left = Body.GuardArm + Swing(A.Left.At, B.Left.At, T) * Body.Reach;
    Out.RightWrist = FQuat::Slerp(Palm(A.Right, -1.), Palm(B.Right, -1.), T);
    Out.LeftWrist = FQuat::Slerp(Palm(A.Left, 1.), Palm(B.Left, 1.), T);
    if (Spear && Out.Armed > 0.)
    {
        // The spear's main arc is a thrust. The exercise has no combat torso
        // turn, so keep the hilt at least as far forward as its ready pose.
        const Rowan::Weapon Pole{false, false, true, false, false};
        const Rowan::Phrase Thrust{Rowan::Stroke::Cleave, Rowan::Guard::Ready, false, true};
        const auto Key = Rowan::Strike(FMath::Max(0., Seconds - (9.6 - Rowan::Contact)), Pole, Thrust);
        FVector Hilt = Body.Hand(Key.Hilt, true);
        Hilt.Y = FMath::Max(Hilt.Y, Body.SwordArm.Y + Ready.At.Y * Body.Reach);
        Out.Right = FMath::Lerp(Out.Right, Hilt, Out.Armed);
        Out.RightWrist = FQuat::Slerp(Out.RightWrist, FRotator(0, Key.Yaw, Key.Blade).Quaternion(), Out.Armed);
    }
    return Out;
}
} // namespace Meadow::ArmStudy

namespace
{
constexpr auto World = EBoneSpaces::WorldSpace;

// One arm and what is strapped to it, measured on the vertices that are drawn
// and the bones that carry the skin. Nothing here knows how they were placed.
struct Watched
{
    FString Name;
    TArray<const UProceduralMeshComponent *> Parts; // The shoulder plate comes first.
    FName Upper, UpperTwist, Lower, Twist, Palm;
    double Fold;                                    // From the skin above the elbow to its bend, as it was made.
    FVector Hinge = FVector::ZeroVector;            // The axis of the elbow in the rest pose.
    FVector Back = FVector::ZeroVector;             // Back along the sculpted wrist in the rest pose.
    TArray<TArray<int32>> Marks;
    TArray<FVector> Last, First;
    TArray<int32> Crown, Hem;                       // The top and the bottom of the plate.
    FVector LastHand, LastElbow, FirstCrown, FirstMiddle;
    FQuat LastPalm = FQuat::Identity;
    double FirstInside = 0.;
    TMap<FString, Meadow::ArmStudy::Worst> Found;
    bool Invalid = false;
};
TArray<Watched> Arms;

FVector Middle(const TArray<FVector> &Points, const TArray<int32> &Chosen)
{
    FVector Sum = FVector::ZeroVector;
    for (int32 I : Chosen)
        Sum += Points[I];
    return Sum / FMath::Max(1, Chosen.Num());
}
double Degrees(const FVector &A, const FVector &B)
{
    if (A.ContainsNaN() || B.ContainsNaN())
        return std::numeric_limits<double>::quiet_NaN();
    const double Dot = A.GetSafeNormal() | B.GetSafeNormal();
    if (!FMath::IsFinite(Dot))
        return std::numeric_limits<double>::quiet_NaN();
    return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Dot, -1., 1.)));
}
} // namespace

// Every picture of the exercise from where the shot asks, or only the numbers.
void AMeadowHUD::StudyArms(const FString &Shot, int Frame)
{
    using namespace Meadow;
    const bool Spear = Appearance && Appearance->Weapon.Is(TEXT("Spear"));
    LedHands = ArmStudy::At(FMath::Max(0, Frame) / double(ArmStudy::Rate), Hero(), Spear);
    Clock = 5.f;
    SpawnTime = 4;
    HitTime = HurtTime = 100;
    Pose();
    Sword->SetVisibility(LedHands->Armed > .5);
    for (USceneComponent *Part : {static_cast<USceneComponent *>(BeastRig), static_cast<USceneComponent *>(EnemyShade),
                                  static_cast<USceneComponent *>(Sparks), static_cast<USceneComponent *>(Sheen)})
        Part->SetVisibility(false);
    // Show the far sleeve in profile. Keep the rear view clear of the tree.
    const FVector Sides[] = {{-.30, 1, .05}, {1, .12, .05}, {-.38, -1, .16}, {-.42, .30, 1}};
    int32 View = 1;
    Run.Frame->TryGetNumberField(TEXT("armView"), View);
    const FVector Way = Sides[FMath::Clamp(View, 0, 3)];
    const FVector Aim = HeroRig->GetComponentLocation() + FVector(0, 6, Hero().Skull.Z - 28.);
    const FVector Eye = Aim + Way.GetSafeNormal() * 430.;
    RoadCamera->SetActorLocationAndRotation(Eye, (Aim - Eye).Rotation());
    auto *Lens = RoadCamera->GetCameraComponent();
    Lens->SetFieldOfView(42.f);
    Lens->PostProcessSettings.bOverride_DepthOfFieldFstop = true;
    Lens->PostProcessSettings.DepthOfFieldFstop = 32.f;
    Lens->PostProcessSettings.DepthOfFieldFocalDistance = 430.f;
    HiddenUI = true;
}

// Measure the outside of the fitted panel, including between its vertices.
static double Depth(UProceduralMeshComponent *Part, double X, double Z, double Forward = -1.)
{
    double Result = 0.;
    if (const auto *Panel = Part->GetProcMeshSection(0))
    {
        const auto &Indices = Panel->ProcIndexBuffer;
        auto Point = [&](int32 I) { return Panel->ProcVertexBuffer[Indices[I]].Position; };
        FVector Hit, Normal;
        for (int32 I = 0; I + 2 < Indices.Num(); I += 3)
            if (FMath::SegmentTriangleIntersection({X, Forward * 40., Z}, {X, 0., Z}, Point(I), Point(I + 1),
                                                   Point(I + 2), Hit, Normal))
                Result = FMath::Max(Result, Forward * Hit.Y);
    }
    return Result;
}

void AMeadowHUD::TraceArms(const FString &Shot, int Frame)
{
    using namespace Meadow;
    const auto &Limbs = Hero();
    const double Size = FMath::Abs(Limbs.SwordArm.X) / 29.;
    const FTransform Chest = Body->GetComponentTransform();
    if (Frame == 0)
    {
        Arms.Reset();
        if (Appearance && Appearance->Body == Meadow::Figure::Aspen && Appearance->Armor.Worn())
        {
            // Check both sides of the curve where the open hand passes the
            // left hip. Letting out the entire panel would catch the fingers.
            double Hip = 0., Edge = 0., Plate = 0., Hem = 0., Split = 0.;
            if (const auto *Panel = Legs->GetProcMeshSection(0))
                for (const auto &Vertex : Panel->ProcVertexBuffer)
                {
                    const FVector &P = Vertex.Position;
                    if (P.Z > 107. && P.Z < 113. && P.Y > -8. && P.Y < 0.)
                        Hip = FMath::Max(Hip, P.X);
                    if (P.Z > 101. && P.Z < 114. && P.Y > 9. && P.Y < 14.)
                        Edge = FMath::Max(Edge, P.X);
                    // The sword-side plate and its lower trim both need
                    // to cover the thigh. The other split must miss the fingers.
                    if (P.Z > 103. && P.Z < 109. && P.Y > -4. && P.Y < 2.)
                        Plate = FMath::Max(Plate, -P.X);
                    if (P.Z > 85. && P.Z < 91. && P.Y > -5. && P.Y < 0.)
                        Hem = FMath::Max(Hem, -P.X);
                    if (P.Z > 90. && P.Z < 96. && P.X > 22.)
                        Split = FMath::Max(Split, P.Y);
                }
            UE_LOG(LogTemp, Display, TEXT("Quest coat %s %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f"), *Shot,
                   Hip, Edge, Plate, Hem, Split, Depth(Body, -13., 168., 1.), Depth(Body, 13., 168., 1.),
                   Depth(Body, -20., 167., 1.));
        }
        else if (Appearance && Appearance->Body == Meadow::Figure::Aspen)
        {
            // The short coat turns under at the back of the leading thigh.
            // Check its inside lip and the path of the forearm just above it.
            double Lip = TNumericLimits<double>::Max(), Side = 0.;
            if (const auto *Panel = Legs->GetProcMeshSection(0))
                for (const auto &Vertex : Panel->ProcVertexBuffer)
                {
                    const FVector &P = Vertex.Position;
                    if (P.Z > 117. && P.Z < 119.5 && P.Y > -15. && P.Y < -9. && P.X > 14.)
                        Lip = FMath::Min(Lip, P.Size2D());
                    if (P.Z > 124. && P.Z < 129. && FMath::Abs(P.Y) < 3.)
                        Side = FMath::Max(Side, P.X);
                }
            UE_LOG(LogTemp, Display, TEXT("Quest riding coat %s %.3f %.3f %.3f %.3f"), *Shot, Lip, Side,
                   Depth(Legs, -4., 128., 1.), Depth(Legs, 4., 128., 1.));
        }
        else if (Appearance && Appearance->Body == Meadow::Figure::Rowan)
        {
            // Sample the panels on both sides of the belt. At 130 cm both
            // probes still hit the coat even with the deeper Megingjord belt.
            UE_LOG(LogTemp, Display, TEXT("Quest rear fit %s %.3f %.3f %.3f %.3f %.3f %.3f"), *Shot,
                   Depth(Legs, -14., 122.), Depth(Legs, 14., 122.), Depth(Legs, -11., 130.), Depth(Legs, 11., 130.),
                   Depth(Body, -6., 148.), Depth(Body, 6., 148.));
        }
        Arms.Add({TEXT("right"), {Shoulder, Arm, Vambrace, RightGlove}, TEXT("SwordArm"), TEXT("ArmTwistR"), TEXT("Forearm"), TEXT("ForearmTwistR"), TEXT("Grip"), 29.});
        Arms.Add({TEXT("left"), {GuardShoulder, OffHand, LeftGlove}, TEXT("GuardArm"), TEXT("ArmTwistL"), TEXT("GuardForearm"), TEXT("ForearmTwistL"), TEXT("GuardGrip"), 53.5});
    }
    const auto Bone = [&](FName Name) { return HeroRig->GetBoneTransformByName(Name, World); };
    if (LedHands->Armed >= 1.)
    {
        const bool Spear = Appearance->Weapon.Is(TEXT("Spear"));
        const auto Shaft = Spear ? LanceAxis.GetSafeNormal() : FVector::UpVector;
        const FVector Axis = Sword->GetComponentQuat().RotateVector(Shaft);
        const FVector Offset = Bone(TEXT("GuardGrip")).GetLocation() - Sword->GetComponentLocation();
        UE_LOG(LogTemp, Display, TEXT("Quest exercise grip %s %d %.4f %.4f"), *Shot, Frame,
               (Offset | Axis), (Offset ^ Axis).Size());
        // Both wrists can meet the pole while its middle cuts through the armor.
        if (const auto *Panel = Spear ? Body->GetProcMeshSection(0) : nullptr)
        {
            const FVector A = Chest.InverseTransformPosition(Sword->GetComponentLocation());
            const FVector B = Chest.InverseTransformPosition(Sword->GetComponentLocation() + Axis * (Offset | Axis));
            const auto &Indices = Panel->ProcIndexBuffer;
            auto Vertex = [&](int32 I) { return Panel->ProcVertexBuffer[Indices[I]].Position; };
            FVector Hit, Normal;
            for (int32 I = 0; I + 2 < Indices.Num(); I += 3)
                if (FMath::SegmentTriangleIntersection(A, B, Vertex(I), Vertex(I + 1), Vertex(I + 2), Hit, Normal))
                {
                    UE_LOG(LogTemp, Display, TEXT("Quest shaft crosses chest %s %d"), *Shot, Frame);
                    break;
                }
        }
    }
    // How far a bone has turned since the rest pose, in the scene.
    const auto &Skeleton = HeroRig->GetSkinnedAsset()->GetRefSkeleton();
    const auto Turned = [&](FName Name) {
        FTransform Rest = FTransform::Identity;
        for (int32 I = Skeleton.FindBoneIndex(Name); I != INDEX_NONE; I = Skeleton.GetParentIndex(I))
            Rest = Rest * Skeleton.GetRefBonePose()[I];
        return Bone(Name).GetRotation() * (HeroRig->GetComponentQuat() * Rest.GetRotation()).Inverse();
    };
    for (Watched &A : Arms)
    {
        if (A.Invalid)
            continue;
        TArray<FVector> Now;
        for (int32 P = 0; P < A.Parts.Num(); ++P)
        {
            auto *Part = const_cast<UProceduralMeshComponent *>(A.Parts[P]);
            const auto *Section = Part->GetProcMeshSection(0);
            const auto *Wrist = P == A.Parts.Num() - 1 ? Part->GetProcMeshSection(1) : nullptr;
            const TArray<FProcMeshVertex> None;
            const auto &Points = Section ? Section->ProcVertexBuffer : None;
            if (Frame == 0)
            {
                auto &Marks = A.Marks.AddDefaulted_GetRef();
                const int32 VertexCount = Points.Num() + (Wrist ? Wrist->ProcVertexBuffer.Num() : 0);
                for (int32 K = 0, Count = VertexCount == 0 ? 0 : P ? 160 : 500; K < Count; ++K)
                    Marks.Add(int32(int64(VertexCount - 1) * K / (Count - 1)));
            }
            for (int32 K : A.Marks[P])
            {
                const auto &Point = K < Points.Num() ? Points[K] : Wrist->ProcVertexBuffer[K - Points.Num()];
                Now.Add(Chest.InverseTransformPosition(Part->GetComponentTransform().TransformPosition(Point.Position)));
            }
        }
        const FVector Joint = Chest.InverseTransformPosition(Bone(A.Upper).GetLocation());
        const FVector Elbow = Chest.InverseTransformPosition(Bone(A.Lower).GetLocation());
        const FVector Hand = Chest.InverseTransformPosition(Bone(A.Palm).GetLocation());
        const int32 Plate = A.Marks[0].Num();
        TArray<int32> All;
        for (int32 I = 0; I < Plate; ++I)
            All.Add(I);
        // Points of the plate inside the ribs, the neck or the head.
        const FVector HeadAt = Chest.InverseTransformPosition(Headgear->GetComponentTransform().TransformPosition(FVector(0, 14, 218)));
        // Reject the first bad pose before sorting vertices or taking maxima.
        if (!FMath::IsFinite(Size) || Size <= 0. || HeadAt.ContainsNaN() || Joint.ContainsNaN() ||
            Elbow.ContainsNaN() || Hand.ContainsNaN() || Now.ContainsByPredicate([](const FVector &P) { return P.ContainsNaN(); }))
        {
            UE_LOG(LogTemp, Display, TEXT("Quest arms %s %s geometry nan %d"), *Shot, *A.Name, Frame);
            A.Invalid = true;
            continue;
        }
        const auto Inside = [&](const FVector &P) {
            const bool Ribs = P.Z > 125. && P.Z < 186. && FMath::Square(P.X / (25. * Size)) + FMath::Square((P.Y - 3.) / (22. * Size)) < 1.;
            return Ribs || (P - HeadAt).Size() < 15. * FMath::Max(Size, .8);
        };
        double Within = 0.;
        for (int32 I = 0; I < Plate; ++I)
            Within += Inside(Now[I]) ? 1. / Plate : 0.;
        if (Frame == 0)
        {
            TArray<int32> Order = All;
            Order.Sort([&](int32 L, int32 R) { return Now[L].Z < Now[R].Z; });
            A.Hem = TArray<int32>(Order.GetData(), Plate / 6);
            A.Crown = TArray<int32>(Order.GetData() + Plate - Plate / 6, Plate / 6);
            A.First = A.Last = Now;
            A.LastHand = Hand;
            A.LastElbow = Elbow;
            A.FirstCrown = Middle(Now, A.Crown) - Joint;
            A.FirstMiddle = Middle(Now, All) - Joint;
            A.FirstInside = Within;
            // The elbow in the pose that the skin was made in.
            const auto Rest = [&](FName Name) {
                FTransform T = FTransform::Identity;
                for (int32 I = Skeleton.FindBoneIndex(Name); I != INDEX_NONE; I = Skeleton.GetParentIndex(I))
                    T = T * Skeleton.GetRefBonePose()[I];
                return HeroRig->GetComponentQuat().RotateVector(T.GetLocation());
            };
            const FVector S = Rest(A.Upper), E = Rest(A.Lower), G = Rest(A.Palm);
            A.Hinge = ((E - S) ^ (G - E)).GetSafeNormal();
            A.Back = Palms.CommonAxis ? E - Rest(A.Twist) : Rest(A.Twist) - G;
        }
        ArmStudy::Worst Jump, Moved;
        for (int32 I = 0; I < Now.Num(); ++I)
            Jump.Take((Now[I] - A.Last[I]).Size(), Frame);
        Moved.Take((Hand - A.LastHand).Size(), Frame);
        Moved.Take((Elbow - A.LastElbow).Size(), Frame);
        A.Found.FindOrAdd(TEXT("snap")).Take(Jump.Value - 1.6 * Moved.Value, Frame);
        A.Found.FindOrAdd(TEXT("flip")).Take(Plate ? Degrees(Middle(Now, A.Crown) - Joint, A.FirstCrown) : 0., Frame);
        A.Found.FindOrAdd(TEXT("strap")).Take(Plate ? Degrees(Middle(Now, A.Hem) - Joint, Elbow - Joint) : 0., Frame);
        A.Found.FindOrAdd(TEXT("loose")).Take(Plate ? FMath::Abs((Middle(Now, All) - Joint).Size() - A.FirstMiddle.Size()) / Size : 0., Frame);
        A.Found.FindOrAdd(TEXT("sunk")).Take(100. * (Within - A.FirstInside), Frame);
        A.Found.FindOrAdd(TEXT("ribs")).Take(ArmStudy::RibDepth(Elbow.X, Elbow.Y, Elbow.Z, Size), Frame);
        // Compare the skin's hinge, corrected for the sculpted guard, with the posed elbow.
        const FName Above = HeroRig->GetBoneIndex(A.UpperTwist) != INDEX_NONE ? A.UpperTwist : A.Upper;
        const auto Vector = [](const FVector &V) { return Anatomy::Vec{V.X, V.Y, V.Z}; };
        const auto At = [&](FName Name) { return Vector(Bone(Name).GetLocation()); };
        const auto Skin = Vector(Turned(Above).RotateVector(A.Hinge));
        const bool Wristed = HeroRig->GetBoneIndex(A.Twist) != INDEX_NONE;
        A.Found.FindOrAdd(TEXT("wrung")).Take(Wristed ? ArmStudy::Wrung(A, At, Skin) : 180., Frame);
        // The wrist end of the sculpted forearm must point back to the elbow, even with an open hand.
        const auto Bow = [&]() {
            const FVector Back = Bone(A.Lower).GetLocation() - Bone(A.Twist).GetLocation();
            const double WristAngle = Degrees(Turned(A.Twist).RotateVector(A.Back), Back);
            return Palms.CommonAxis ? FMath::Max(WristAngle, Degrees(Turned(A.Lower).RotateVector(A.Back), Back)) : WristAngle;
        };
        A.Found.FindOrAdd(TEXT("bow")).Take(Wristed ? Bow() : 180., Frame);
        const FQuat Palm = Bone(A.Palm).GetRotation();
        if (Frame > 0)
            A.Found.FindOrAdd(TEXT("wrist")).Take(FMath::RadiansToDegrees(Palm.AngularDistance(A.LastPalm)), Frame);
        A.LastPalm = Palm;
        A.Last = Now;
        A.LastHand = Hand;
        A.LastElbow = Elbow;
        if (Frame == ArmStudy::Frames - 1)
            for (const auto &[Measure, Bad] : A.Found)
                UE_LOG(LogTemp, Display, TEXT("Quest arms %s %s %s %.17g %d"), *Shot, *A.Name, *Measure, Bad.Value, Bad.Frame);
    }
}
#endif

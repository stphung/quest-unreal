#include "DeepPlay.h"
#include "Meadow.h"
#include "Preferences.h"
#if WITH_EDITOR
#include "Kismet/GameplayStatics.h"
#endif
#if !UE_BUILD_SHIPPING
#include "GripStudy.h"
#include "VisibleSections.h"
#include "HeroMotion.h"
#include "Animation/AnimMontage.h"
#include "BeastMotion.h"
#include "NiagaraComponent.h"
#include "LegIK.h"
#include "Components/SkeletalMeshComponent.h"
#include "QuestPointer.h"
#include "HAL/IConsoleManager.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkinWeightVertexBuffer.h"
#include "UnrealClient.h"
#include "QuestFilm.h"
#include "DynamicRHI.h"
#include "HAL/PlatformMemoryHelpers.h"
#include "RenderTimer.h"
#include "RHIStats.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

namespace
{
// Both the belt and weapon tests need the final visible skin. A wrist vertex
// influenced by both chains contributes to both clearance measurements.
struct FSupportArm
{
    using Surface = Meadow::GripStudy::Surface;
    Surface Palm, Cuff, Shoulder;

    FSupportArm(USkeletalMeshComponent *Mesh, const FTransform &Space)
    {
        const int32 Level = Mesh->GetPredictedLODLevel();
        const auto *Asset = Mesh->GetSkinnedAsset();
        const auto *Render = Asset ? Asset->GetResourceForRendering() : nullptr;
        if (!Render || !Render->LODRenderData.IsValidIndex(Level) || !Mesh->IsVisible() || Mesh->bHiddenInGame)
            return;
        const auto &LOD = Render->LODRenderData[Level];
        const auto *Index = LOD.MultiSizeIndexContainer.GetIndexBuffer();
        auto *Weights = Mesh->GetSkinWeightBuffer(Level);
        const int32 Wrist = Mesh->GetBoneIndex(TEXT("hand_l"));
        const int32 Elbow = Mesh->GetBoneIndex(TEXT("lowerarm_l"));
        const int32 Upper = Mesh->GetBoneIndex(TEXT("upperarm_l"));
        if (!Weights || !Index || Wrist == INDEX_NONE || Elbow == INDEX_NONE || Upper == INDEX_NONE)
            return;
        enum { Hand = 1, Forearm = 2, Biceps = 4 };
        const auto &Rig = Asset->GetRefSkeleton();
        TArray<uint8, TInlineAllocator<96>> Areas;
        for (int32 I = 0; I < Rig.GetNum(); ++I)
            Areas.Add(I == Wrist || Rig.BoneIsChildOf(I, Wrist) ? Hand :
                      I == Elbow || Rig.BoneIsChildOf(I, Elbow) ? Forearm :
                      I == Upper || Rig.BoneIsChildOf(I, Upper) ? Biceps : 0);

        const FTransform Relative = Mesh->GetComponentTransform().GetRelativeTransform(Space);
        TArray<FMatrix44f> Matrices;
        Mesh->GetCurrentRefToLocalMatrices(Matrices, Level);
        TArray<uint8> Mask;
        TArray<FVector> Points;
        for (const auto &Section : LOD.RenderSections)
        {
            if (!Section.IsValid() || !Mesh->IsMaterialSectionShown(Section.MaterialIndex, Level))
                continue;
            Mask.Reset();
            Mask.AddZeroed(Section.NumVertices);
            Points.SetNumUninitialized(Section.NumVertices);
            for (uint32 N = 0; N < Section.NumVertices; ++N)
            {
                const uint32 I = Section.BaseVertexIndex + N;
                for (uint32 J = 0; J < Weights->GetMaxBoneInfluences() && Weights->GetBoneWeight(I, J); ++J)
                    Mask[N] |= Areas[Section.BoneMap[Weights->GetBoneIndex(I, J)]];
                if (Mask[N])
                {
                    const FVector Local(USkinnedMeshComponent::GetSkinnedVertexPosition(Mesh, I, LOD, *Weights, Matrices));
                    Points[N] = Relative.TransformPosition(Local);
                }
            }
            for (uint32 I = Section.BaseIndex; I < Section.BaseIndex + Section.NumTriangles * 3; I += 3)
            {
                const uint32 A = Index->Get(I) - Section.BaseVertexIndex;
                const uint32 B = Index->Get(I + 1) - Section.BaseVertexIndex;
                const uint32 C = Index->Get(I + 2) - Section.BaseVertexIndex;
                if (!Mask[A] || !Mask[B] || !Mask[C])
                    continue;
                const uint8 Part = Mask[A] | Mask[B] | Mask[C];
                if (Part & Hand)
                    Palm.Add(Points[A], Points[B], Points[C]);
                if (Part & Forearm)
                    Cuff.Add(Points[A], Points[B], Points[C]);
                if (Part & Biceps)
                    Shoulder.Add(Points[A], Points[B], Points[C]);
            }
        }
    }
};
} // namespace

// Capture the solved world-space positions without a frame readback.
// The check consumes the same tick recordings as the visible rehearsals.
void AMeadowHUD::TraceJourney(int Frame)
{
    const Trials::View *Screen = nullptr;
    const auto LivePanel = Run.Object(TEXT("panel"));
    const bool HasPage = ShownFrame->TryGetObjectField(TEXT("panel"), Screen);
    if (LivePanel || HasPage)
        UE_LOG(LogTemp, Display, TEXT("Quest menu %d %d %d %d"), Frame, int(bool(LivePanel)), int(HasPage),
               int(HasPage && *Screen == LivePanel));
    if (Appearance && Run.Frame->GetNumberField(TEXT("prestige")) > 0)
    {
        const auto &Kit = *Appearance;
        const int Slots = Kit.Weapon.Worn() + Kit.Armor.Worn() + Kit.Helmet.Worn() + Kit.Gloves.Worn() +
                          Kit.Boots.Worn() + Kit.Amulet.Worn() + Kit.Ring.Worn();
        UE_LOG(LogTemp, Display, TEXT("Quest outfit %d %.0f %.0f %d %d"), Frame, Run.Frame->GetNumberField(TEXT("prestige")),
               ShownFrame->GetNumberField(TEXT("prestige")), ShownFrame->GetIntegerField(TEXT("level")), Slots);
    }
    for (const auto &N : Numbers)
        if (N.Kind == QuestCombat::EKind::Heal && PresentTime >= N.At && PresentTime - N.At < 1. / 30)
            UE_LOG(LogTemp, Display, TEXT("Quest heal %d %.0f %d"), Frame, N.Amount,
                   ShownFrame->GetIntegerField(TEXT("hp")));
    if (Travel < 1 && Appearance && Appearance->Weapon.Is(TEXT("Spear")) &&
        ((LastScene.Z == 1 && !OnLocation) || (FromScene.Z == 1 && OnLocation)))
    {
        // Project the helmet mark and the actual skinned eye surfaces of
        // the visible head through the same lens at the reference 1600px width.
        const auto Lens = RoadCamera->GetActorTransform().Inverse();
        const double Focal = 800. / FMath::Tan(FMath::DegreesToRadians(
                                    RoadCamera->GetCameraComponent()->FieldOfView * .5));
        auto Project = [&](FVector World) {
            const FVector Point = Lens.TransformPosition(World);
            return FVector2D(Point.Y, Point.Z) * (Focal / Point.X);
        };
        const auto Steel = Sword->GetComponentTransform();
        const auto Tip = Project(Steel.TransformPosition(Meadow::LanceAxis * Meadow::LanceTip));
        const auto Butt = Project(Steel.GetLocation());
        const auto Blade = Tip - Butt;
        auto Gap = [&](FVector2D Mark) {
            const auto U = FMath::Clamp(((Mark - Butt) | Blade) / FMath::Max(1., Blade.SizeSquared()), 0., 1.);
            return (Mark - (Butt + U * Blade)).Size();
        };
        const int Level = HeroHead->GetPredictedLODLevel();
        const int Iris = HeroHead->GetMaterialIndex(TEXT("Iris"));
        const auto *Data = HeroHead->GetSkinnedAsset()->GetResourceForRendering();
        double Eye = MAX_dbl;
        if (Data && Data->LODRenderData.IsValidIndex(Level) && Iris != INDEX_NONE &&
            HeroHead->IsVisible() && !HeroHead->bHiddenInGame && HeroHead->IsMaterialSectionShown(Iris, Level))
        {
            const auto &LOD = Data->LODRenderData[Level];
            if (auto *Weights = HeroHead->GetSkinWeightBuffer(Level))
                for (const auto &Section : LOD.RenderSections)
                    if (Section.IsValid() && Section.MaterialIndex == Iris)
                        for (uint32 I = Section.BaseVertexIndex; I < Section.BaseVertexIndex + Section.NumVertices; ++I)
                        {
                            const FVector P(USkinnedMeshComponent::GetSkinnedVertexPosition(HeroHead, I, LOD, *Weights));
                            Eye = FMath::Min(Eye, Gap(Project(HeroHead->GetComponentTransform().TransformPosition(P))));
                        }
        }
        if (Eye == MAX_dbl)
        {
            UE_LOG(LogTemp, Error, TEXT("Missing visible Iris section at frame %d"), Frame);
            Eye = 0.;
        }
        if (Headgear->IsVisible() && !Headgear->bHiddenInGame)
        {
            const auto &Face = Meadow::Build(Appearance->Body);
            Eye = FMath::Min(Eye, Gap(Project(Headgear->GetComponentTransform().TransformPosition(Face.Visor))));
        }
        UE_LOG(LogTemp, Display, TEXT("Quest visor %d %.2f"), Frame, Eye);
    }
    if (Sheet)
        UE_LOG(LogTemp, Display, TEXT("Quest read book %d %d %d"), Frame, SheetPage, Reels.Num());
    const auto Foot = [&](bool Lead) {
        auto *Boot = Lead ? LeadBoot.Get() : RearBoot.Get();
        const auto Transform = Boot->GetComponentTransform();
        const auto &Limbs = Hero();
        const FVector Ankle = Limbs.Ankle(Lead) * FVector(1, 1, 0);
        const FVector Heel = Transform.TransformPosition(Ankle - FVector(0, 10 * Limbs.Foot, 0));
        const FVector Toe = Transform.TransformPosition(Ankle + FVector(0, 33 * Limbs.Foot, 0));
        // The route trace retains its original heel XY and lowest endpoint Z.
        // Keep both ends separate here and check the actual fitted mesh, whose
        // welt extends past those marks. Omit missing boots so the audit fails.
        if (const auto *Section = Boot->GetProcMeshSection(0); Appearance && Section && !Section->ProcVertexBuffer.IsEmpty())
        {
            double Bottom = TNumericLimits<double>::Max();
            for (const auto &Vertex : Section->ProcVertexBuffer)
                Bottom = FMath::Min(Bottom, Transform.TransformPosition(Vertex.Position).Z);
            UE_LOG(LogTemp, Display, TEXT("Quest footing %d %s %s %s %.3f %.3f %.3f %.3f %.3f"),
                   Frame, Appearance->Body == Meadow::Figure::Aspen ? TEXT("Aspen") : TEXT("Rowan"),
                   Appearance->Helmet.Worn() ? *Appearance->Helmet.Model : TEXT("Empty"),
                   Lead ? TEXT("Lead") : TEXT("Rear"), Heel.Z, Toe.X, Toe.Y, Toe.Z, Bottom);
        }
        return FVector(Heel.X, Heel.Y, FMath::Min(Heel.Z, Toe.Z));
    };
    const FVector Lead = Foot(true), Rear = Foot(false);
    // The graph moves the pelvis inside the mesh. Measure the same visible
    // landmark on both sides of a transition, including attack windup.
    const FVector Root = Mannequin->GetBoneLocation(TEXT("pelvis"));
    const double Drift = GroundPart->GetComponentLocation().Size() +
                         VistaPart->GetComponentLocation().Size() + MistPart->GetComponentLocation().Size();
    const double Leaf = DoorLeft && DoorLeft->IsVisible() ? DoorLeft->GetComponentRotation().Yaw : 0;
    if (Gate && Gate->IsVisible() && IsGateChained())
        UE_LOG(LogTemp, Display, TEXT("Quest chain %d %.3f"), Frame, Gate->GetComponentLocation().Z);
    if (!LegendaryNotice && ShowNotice())
        UE_LOG(LogTemp, Display, TEXT("Quest banner %d %d %s"), Frame, int(NoticeExit), *Notice);
    if (CofferLid && CofferLid->IsVisible())
    {
        const FVector Pin = CofferLid->GetComponentLocation();
        const FVector Front = CofferLid->GetComponentQuat().RotateVector(-FVector::ForwardVector);
        const double Angle = FMath::RadiansToDegrees(atan2(Front.Z, -Front.X));
        UE_LOG(LogTemp, Display, TEXT("Quest coffer %d %.3f %.3f %.3f %.3f %.3f %d"),
               Frame, Pin.X, Pin.Y, Pin.Z, Angle, InspectCoffer, int(CofferGlints->IsVisible()));
    }
    if (PailPart->IsVisible())
    {
        const FVector P = PailPart->GetComponentLocation(), H = RightGlove->GetComponentLocation();
        const auto Hinge = PailPart->GetComponentTransform().TransformPosition(Meadow::Angling::Pivot);
        const auto GripPos = BailPart->GetComponentTransform().TransformPosition({0, 0, Meadow::Angling::Rise});
        const double Share = !OnLocation ? FMath::SmoothStep(.29, .88, double(WalkPath.Turn(Travel))) : 0.;
        const FVector Handle = BailPart->GetComponentQuat().RotateVector({10 * Share, 0, 0});
        const double Other = FVector::Distance(LeftGlove->GetComponentLocation(), GripPos + Handle);
        // Check the fitted boots and greaves against the actual carried
        // bucket, not their screen-space overlap. Include the thigh under
        // the tunic with a swept leg segment between the solved joints.
        const auto InBucket = PailPart->GetComponentTransform().Inverse();
        double Gap = 1000., Bones = 1000.;
        auto Distance = [&](const FVector &World) {
            const FVector Q = InBucket.TransformPosition(World);
            const double Size = FMath::Lerp(29., 37., FMath::Clamp(Q.Z / Meadow::Angling::Rim, 0., 1.));
            return FMath::Max3(Q.Size2D() - Size, -Q.Z, Q.Z - Meadow::Angling::Rim);
        };
        for (auto Part : {LeadShin, RearShin, LeadBoot, RearBoot, Legs})
        {
            const auto *Section = Part->GetProcMeshSection(0);
            if (Section)
                for (const auto &Vertex : Section->ProcVertexBuffer)
                    Gap = FMath::Min(Gap, Distance(Part->GetComponentTransform().TransformPosition(Vertex.Position)));
        }
        for (const FString &Side : {FString(TEXT("Lead")), FString(TEXT("Rear"))})
        {
            const auto Thigh = HeroRig->GetBoneLocationByName(*(Side + TEXT("Thigh")), EBoneSpaces::WorldSpace);
            const auto Knee = HeroRig->GetBoneLocationByName(*(Side + TEXT("Calf")), EBoneSpaces::WorldSpace);
            for (int K = 0; K <= 8; ++K)
                Bones = FMath::Min(Bones, Distance(FMath::Lerp(Thigh, Knee, K / 8.)) - 15.);
        }
        UE_LOG(LogTemp, Display, TEXT("Quest clearance %d %.3f %.3f"), Frame, Gap, Bones);
        if (!OnLocation && WalkPath.Turn(Travel) > 0)
        {
            // Jerkin's widest belt (Megingjord) spans 122..143 in
            // chest space. Measure the actual hand and forearm vertices
            // after the pivot so a palm outside cannot hide a buried wrist.
            const auto &Jacket = Body->GetComponentTransform();
            auto BeltGap = [&](FVector Point) {
                const auto V = Jacket.InverseTransformPosition(Point);
                return FMath::Max3(V.Size2D() - 33., 122. - V.Z, V.Z - 143.);
            };
            double Palm = 1000., Cuff = 1000.;
            if (Palms.Bare)
            {
                const FSupportArm Skin(Mannequin, FTransform::Identity);
                const auto Measure = [&](const Meadow::GripStudy::Surface &Part, double &Nearest) {
                    for (const auto &Face : Part.Faces)
                        for (const auto &Point : Face.P)
                            Nearest = FMath::Min(Nearest, BeltGap(Point));
                };
                Measure(Skin.Palm, Palm);
                Measure(Skin.Cuff, Cuff);
            }
            else
            {
                auto MeasurePart = [&](UProceduralMeshComponent *Part, double &Nearest) {
                    if (!Part || !Part->IsVisible() || Part->bHiddenInGame)
                        return;
                    const auto &World = Part->GetComponentTransform();
                    for (int32 S = 0; S < Part->GetNumSections(); ++S)
                        if (const auto *Section = Part->GetProcMeshSection(S); Section && Section->bSectionVisible)
                            for (const auto &Vertex : Section->ProcVertexBuffer)
                                Nearest = FMath::Min(Nearest, BeltGap(World.TransformPosition(Vertex.Position)));
                };
                MeasurePart(LeftGlove, Palm);
                MeasurePart(OffHand, Cuff);
            }
            UE_LOG(LogTemp, Display, TEXT("Quest belt %d %.3f %.3f"), Frame, Palm, Cuff);
        }
        const FVector Rod = RodPart->GetComponentLocation();
        const double Age = Landings.IsEmpty() ? -1. : CatchAge();
        const int32 Count = Landings.IsEmpty() ? 0 : Landings.Num();
        UE_LOG(LogTemp, Display,
               TEXT("Quest pail %d %.3f %.3f %.3f %.3f %.3f %.3f %.3f %d %.4f %d %d %.3f %.3f %d"),
               Frame, P.X, P.Y, P.Z, FVector::Distance(Hinge, BailPart->GetComponentLocation()),
               FVector::Distance(H, GripPos - Handle), FVector::Distance(Rod, Meadow::RodSocket),
               FVector::Distance(H, Rod), Count, Age, int(LinePart->IsVisible()), int(CatchPart->IsVisible()),
               Share, Other, int(PailFish->IsVisible()));
    }
    if (!Model.IsEmpty() || !EnemyBar.Name.IsEmpty())
    {
        if (EncounterRequest.State() == QuestAssets::EState::Pending)
            UE_LOG(LogTemp, Display, TEXT("Quest pending opponent %d"), Frame);
        const double Value = Model.IsEmpty() ? 0. : ShownFrame->GetNumberField(TEXT("life"));
        const double Cap = Model.IsEmpty() ? 0. : ShownFrame->GetNumberField(TEXT("maxLife"));
        UE_LOG(LogTemp, Display, TEXT("Quest bar %d %d %d %.0f %.0f %.0f %.0f %.3f %s|%s"),
               Frame, LastEncounter, int(EnemyBar.Defeated), EnemyBar.Current, EnemyBar.Maximum,
               Value, Cap, EnemyBar.Opacity, *EnemyBar.Name, *Model);
    }
    if (!OnLocation && LeftBoss)
        UE_LOG(LogTemp, Display, TEXT("Quest boss card %s"), BossCard());
    const bool ContactFlash = Sparks->IsVisible() || CounterSparks->IsVisible();
    UE_LOG(LogTemp, Display,
           TEXT("Quest route %d %.4f %d %d %d %d %d %.4f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f "
                "%.3f %d %d %d %d %d %.3f"),
           Frame, Travel, int(OnLocation), int(WalkPath.Room), int(InAisle()), FromScene.Z, LastScene.Z,
           WorldFade, InAisle() ? 0. : WalkPath.Angle(Travel), Root.X, Root.Y, Root.Z, Lead.X, Lead.Y, Lead.Z,
           Rear.X, Rear.Y, Rear.Z, Drift, int(ContactFlash), int(Retreat), int(BeastRig->IsVisible()),
           int(FallenRig->IsVisible()), int(RodPart->IsVisible()), Leaf);
}

// A finger can fall between two widely spaced rings of the shaft.
// Clip each triangle edge to the hand span. Its greatest radius must
// be at one of the clipped endpoints, even on a sloping ferrule.
static double HandleDiameter(const FProcMeshSection &Section, FVector Axis, double From, double To)
{
    const auto &Points = Section.ProcVertexBuffer;
    const auto &Index = Section.ProcIndexBuffer;
    double Largest = 0.;
    for (int32 I = 0; I < Index.Num(); ++I)
    {
        const FVector A(Points[Index[I]].Position);
        const FVector B(Points[Index[I % 3 == 2 ? I - 2 : I + 1]].Position);
        const double S = A | Axis, T = B | Axis;
        if (S >= From && S <= To)
            Largest = FMath::Max(Largest, (A - Axis * S).SizeSquared());
        for (double End : {From, To})
            if ((S < End && T > End) || (T < End && S > End))
            {
                const FVector P = FMath::Lerp(A, B, (End - S) / (T - S));
                Largest = FMath::Max(Largest, (P - Axis * End).SizeSquared());
            }
    }
    return 2. * FMath::Sqrt(Largest);
}

// These measurements come from the final components after the wrist
// constraints, body turn, armor attachments and both leg solves.
// Editor evidence only. The combat event and the weapon's aim both precede
// this measurement. A nominal guard point can't detect a ducking opponent.
static bool TouchesOpponent(USkeletalMeshComponent *Rig, FVector Start, FVector End,
                            UProceduralMeshComponent *Blade = nullptr)
{
    const auto &Lod = Rig->GetSkinnedAsset()->GetResourceForRendering()->LODRenderData[0];
    auto *Weights = Rig->GetSkinWeightBuffer(0);
    const auto *Triangles = Lod.MultiSizeIndexContainer.GetIndexBuffer();
    if (!Weights || !Triangles)
        return false;
    Start = Rig->GetComponentTransform().InverseTransformPosition(Start);
    End = Rig->GetComponentTransform().InverseTransformPosition(End);
    TArray<FVector> Points;
    Points.Reserve(Lod.GetNumVertices());
    TArray<FMatrix44f> Matrices;
    Rig->CacheRefToLocalMatrices(Matrices);
    for (uint32 I = 0; I < Lod.GetNumVertices(); ++I)
        Points.Add(FVector(USkinnedMeshComponent::GetSkinnedVertexPosition(Rig, I, Lod, *Weights, Matrices)));
    if (Blade)
    {
        // A ray or a pommel crossing the guard cannot certify a short strike.
        // Measure only the working blade against the final skinned surface.
        const auto Space = Blade->GetComponentTransform();
        Meadow::GripStudy::Surface Edge(Blade, Space), Skin;
        Edge.Faces.RemoveAll([](const Meadow::GripStudy::Face &Face) { return Face.Bounds.Min.Z < 24.; });
        const auto Relative = Rig->GetComponentTransform().GetRelativeTransform(Space);
        for (auto &Point : Points)
            Point = Relative.TransformPosition(Point);
        for (int32 I = 0; I + 2 < Triangles->Num(); I += 3)
            Skin.Add(Points[Triangles->Get(I)], Points[Triangles->Get(I + 1)], Points[Triangles->Get(I + 2)]);
        return Edge.Touches(Skin);
    }
    FVector Hit, Normal;
    for (int32 I = 0; I + 2 < Triangles->Num(); I += 3)
        if (FMath::SegmentTriangleIntersection(Start, End, Points[Triangles->Get(I)], Points[Triangles->Get(I + 1)],
                                               Points[Triangles->Get(I + 2)], Hit, Normal))
            return true;
    return false;
}

// Challenge the same solver as Footfalls with each imported rig's measured
// lengths. A straight leg can pull a planted boot off its mark even if it
// never slides between frames.
static bool CheckLegPlacement(const Gait::Body &Build)
{
    const double Reach = Build.Thigh + Build.Calf;
    const FVector Hip(17, -131, Build.Stand), Forward(0, 1, 0);
    const FVector Knee = Hip - FVector::UpVector * Build.Thigh;
    const FVector Foot = Hip - FVector::UpVector * Reach;
    for (double Distance : {0., .9 * Reach, Reach, Reach + 6.})
    {
        const FVector Mark = Hip - FVector::UpVector * Distance;
        const auto Free = Meadow::PlaceLeg(Hip, Knee, Foot, Build.Thigh, Build.Calf, Forward, Mark, false);
        const auto Loaded = Meadow::PlaceLeg(Hip, Knee, Foot, Build.Thigh, Build.Calf, Forward, Mark, true);
        if (!Loaded.Ankle.Equals(Mark, .001) || !Loaded.Knee.Equals(Free.Knee, .001) ||
            Free.Knee.Y <= Hip.Y || !FMath::IsNearlyEqual(FVector::Distance(Hip, Free.Knee), Build.Thigh, .001) ||
            !FMath::IsNearlyEqual(FVector::Distance(Free.Knee, Free.Ankle), Build.Calf, .001) ||
            (Distance > 0. && Distance < Reach && !Free.Ankle.Equals(Mark, .001)))
            return false;
    }
    return true;
}

void AMeadowHUD::TraceStrike(const FString &Name, int Frame)
{
    const auto &Piece = Appearance->Weapon;
    const bool Long = Piece.Is(TEXT("Greatsword"));
    const bool Spear = Piece.Is(TEXT("Spear"));
    const bool Axe = Piece.Is(TEXT("Axe"));
    const bool Hammer = Piece.Is(TEXT("Mace"));
    const FVector Shaft = Spear ? Meadow::LanceAxis : FVector::UpVector;
    const FVector Local = Axe ? FVector(0,34,95) : Hammer ? FVector(0,0,112) : Shaft * Piece.BladeEnd();
    const auto Pose = Sword->GetComponentTransform();
    const FVector Tip = Pose.TransformPosition(Local);
    const FVector Grip = Pose.GetLocation();
    const FTransform Shown = VisibleSupportGrip();
    const FVector Support = Shown.GetLocation();
    const FVector Direction = Pose.GetRotation().RotateVector(Shaft).GetSafeNormal();
    const double Spacing = FMath::Clamp((Grip - Support) | Direction, Meadow::MinGreatswordSpacing, Meadow::GreatswordSpacing);
    const auto OffGrip = Spear ? FVector::CrossProduct(Support - Grip, Direction).Size()
                        : Long ? FVector::Distance(Support, Grip - Direction * Spacing) : 0.;
    // Use the same visible hand in live encounters and in fixed-rate rehearsals.
    static const bool AuditOffHand = FParse::Param(FCommandLine::Get(), TEXT("QuestOffHandAudit"));
    if (AuditOffHand)
    {
        if (!Sword->IsVisible() || Sword->bHiddenInGame)
            return;
        // Verify the posed opponent at contact. A Dive label alone does
        // not show that the off hand followed a different encounter.
        if (Studying && FMath::Abs(HitTime - ContactTime) < .0001)
            if (auto *Opponent = StrikeTarget())
            {
                const FVector Mark = Bestiary::GuardPoint(Opponent, Shape, LiveCue, 0., false, Piece.OneHandedBlade());
                UE_LOG(LogTemp, Display, TEXT("Quest guard mark %s %d %.3f %.3f %.3f"),
                       *Name, Frame, Mark.X, Mark.Y, Mark.Z);
            }
        double SwordBend = -1., HiltOffset = -1.;
        if (Palms.Bare)
        {
            // Measure the visible hand independently of the weapon target.
            const FVector Wrist = Mannequin->GetBoneLocation(TEXT("hand_r"));
            const FVector LowerArm = Wrist - Mannequin->GetBoneLocation(TEXT("lowerarm_r"));
            const FVector Hand = Mannequin->GetBoneLocation(TEXT("middle_01_r")) - Wrist;
            const auto *Player = CastChecked<UHeroMotion>(Mannequin->GetAnimInstance());
            const FVector Center = Mannequin->GetComponentTransform().TransformPosition(Player->Palm(true).GetLocation());
            SwordBend = FMath::RadiansToDegrees(FMath::Acos(LowerArm.GetSafeNormal() | Hand.GetSafeNormal()));
            HiltOffset = FVector::Distance(Grip, Center);
        }
        const FQuat Palm = Shown.GetRotation();
        const FVector Delta = Support - Grip;
        const FVector Axis = Palms.Bare ? Palm.UnrotateVector(Mannequin->GetBoneLocation(TEXT("hand_l")) -
                                                               Mannequin->GetBoneLocation(TEXT("lowerarm_l"))) :
                                          GuardSide.ForearmInHand;
        const double Bend = FMath::RadiansToDegrees(FMath::Acos(Axis.GetSafeNormal().Y));
        // Gloves replace the mannequin hand and cuff. Armor independently
        // replaces the shoulder. A hidden component cannot certify contact.
        TOptional<FSupportArm> Skin;
        const bool BareShoulder = !Appearance->Armor.Worn();
        if (Palms.Bare || BareShoulder)
            Skin.Emplace(Mannequin, Pose);
        TOptional<Meadow::GripStudy::Surface> Steel;
        const auto Crosses = [&](UProceduralMeshComponent *Part, const Meadow::GripStudy::Surface *Bare) {
            if (Bare ? !Bare->Bounds.IsValid : !Part->IsVisible() || Part->bHiddenInGame || !Part->GetNumSections())
            {
                UE_LOG(LogTemp, Error, TEXT("Missing visible arm surface at frame %d"), Frame);
                return true;
            }
            if (!Bare && !Part->Bounds.GetBox().Intersect(Sword->Bounds.GetBox()))
                return false;
            if (!Steel)
                Steel.Emplace(Sword.Get(), Pose);
            return Bare ? Steel->Touches(*Bare) : Steel->Touches(Meadow::GripStudy::Surface(Part, Pose));
        };
        const bool HandHit = !Long && !Spear && Crosses(LeftGlove, Palms.Bare ? &Skin->Palm : nullptr);
        const bool CuffHit = Crosses(OffHand, Palms.Bare ? &Skin->Cuff : nullptr);
        const bool ShoulderHit = Crosses(GuardShoulder, BareShoulder ? &Skin->Shoulder : nullptr);
        UE_LOG(LogTemp, Display,
               TEXT("Quest offhand %s %d %s %s %d %.5f %.5f %.7f %.7f %.7f %.7f %.3f %.3f %.3f %.3f %.3f %d %d %d"),
               *Name, Frame, Appearance->Body == Meadow::Figure::Aspen ? TEXT("Aspen") : TEXT("Rowan"),
               Piece.Worn() ? *Piece.Model : TEXT("Starter"), Gesture.Played ? int(Gesture.Move) : -1, Clock, HitTime,
               Palm.X, Palm.Y, Palm.Z, Palm.W, Bend, Delta | Direction, (Delta ^ Direction).Size(),
               SwordBend, HiltOffset, int(HandHit), int(CuffHit), int(ShoulderHit));
        return;
    }
    static const bool CheckGrip = FParse::Param(FCommandLine::Get(), TEXT("QuestGripContact"));
    if (CheckGrip && Long && Frame >= 10 && Frame < 47)
        Meadow::GripStudy::Trace(Name, Frame, Sword, RightGlove, LeftGlove, Vambrace, OffHand);
    // The trace and the guide hand both use the nominal shaft axis.
    // A fit that scales the cant as well as the grip can fool both.
    if (Frame == 0)
    {
        const FVector Axis = Shaft.GetSafeNormal();
        double Distance = MAX_dbl, Diameter = 0., RearDiameter = 0.;
        if (const auto *Section = Sword->GetProcMeshSection(0))
        {
            Diameter = HandleDiameter(*Section, Axis, -6.5, 6.5);
            if (Spear)
            {
                RearDiameter = HandleDiameter(*Section, Axis, 32., 90.);
                for (const auto &Vertex : Section->ProcVertexBuffer)
                    Distance = FMath::Min(Distance, FVector::Distance(FVector(Vertex.Position), Local));
            }
            else if (Long)
            {
                // Include the gauntlet's axial overhang beyond the fingers.
                const double Center = -Meadow::GreatswordSpacing;
                RearDiameter = HandleDiameter(*Section, Axis, Center - 8.3, Center + 6.5);
            }
        }
        UE_LOG(LogTemp, Display, TEXT("Quest handle %s %.4f %.4f"), *Name, Diameter, RearDiameter);
        if (Spear)
            UE_LOG(LogTemp, Display, TEXT("Quest spear point %s %.4f"), *Name, Distance);
    }
    if (Long)
    {
        // Project the actual turned gloves onto the shaft. Disjoint intervals
        // guarantee clearance at any rotation of either fist around the grip.
        double Upper = DBL_MAX, Lower = -DBL_MAX, End = DBL_MAX;
        for (auto Glove : {RightGlove, LeftGlove})
        {
            const auto ToSword = Glove->GetComponentTransform().GetRelativeTransform(Pose);
            for (int32 S = 0; S < Glove->GetNumSections(); ++S)
                if (const auto *Section = Glove->GetProcMeshSection(S))
                    for (const auto &Vertex : Section->ProcVertexBuffer)
                    {
                        const double Z = ToSword.TransformPosition(FVector(Vertex.Position)).Z;
                        if (Glove == RightGlove)
                            Upper = FMath::Min(Upper, Z);
                        else
                        {
                            Lower = FMath::Max(Lower, Z);
                            End = FMath::Min(End, Z);
                        }
                    }
        }
        // The audit requires a sample for every frame, so a missing glove fails it.
        if (Upper < DBL_MAX && Lower > -DBL_MAX)
            UE_LOG(LogTemp, Display, TEXT("Quest hand gap %s %d %.4f %.4f %.4f"),
                   *Name, Frame, (Grip - Support) | Direction, Upper - Lower, End - Meadow::GreatswordLip);
    }
    if (Hammer && Gesture.Move == Rowan::Stroke::Rise && HitTime <= ContactTime)
    {
        // Separate the projected head from the lead sabaton along the
        // rising diagonal. Account for the camera pitch and perspective.
        const auto Lens = RoadCamera->GetActorTransform().Inverse();
        const double Scale = 800. / (FMath::Sqrt(2.) * FMath::Tan(FMath::DegreesToRadians(
                                        RoadCamera->GetCameraComponent()->FieldOfView * .5)));
        auto Edge = [&](UProceduralMeshComponent *Part, bool Head)
        {
            double Bound = MAX_dbl;
            const auto PartToWorld = Part->GetComponentTransform();
            if (const auto *Section = Part->GetProcMeshSection(0))
                for (const auto &V : Section->ProcVertexBuffer)
                {
                    // The steel collar starts 62 cm along the haft.
                    if (Head && V.Position.Z < 62.)
                        continue;
                    const FVector P = Lens.TransformPosition(PartToWorld.TransformPosition(V.Position));
                    const double D = Scale * (P.Y + P.Z) / P.X;
                    Bound = FMath::Min(Bound, Head ? D : -D);
                }
            return Bound;
        };
        const double Gap = Edge(Sword, true) + Edge(LeadBoot, false);
        UE_LOG(LogTemp, Display, TEXT("Quest mace gap %s %d %.3f"), *Name, Frame, Gap);
    }
    const FVector Foot = LeadBoot->GetComponentTransform().TransformPosition(Hero().Ankle(true) * FVector(1, 1, 0) - FVector(0, 10 * Hero().Foot, 0));
    // A planted montage moves the pelvis inside a stationary component.
    // Read the joints after the graph and the equipment fit have both run.
    const auto *MotionPlayer = CastChecked<UHeroMotion>(Mannequin->GetAnimInstance());
    const FVector Center = MotionPlayer->Landmark(TEXT("pelvis"));
    if (Long || Piece.OneHandedBlade())
    {
        const FVector Front = Mannequin->GetBoneLocation(TEXT("calf_l"));
        const FVector Back = Mannequin->GetBoneLocation(TEXT("calf_r"));
        const FVector A = MotionPlayer->Landmark(TEXT("LeadFoot"));
        const FVector B = MotionPlayer->Landmark(TEXT("RearFoot"));
        UE_LOG(LogTemp, Display, TEXT("Quest stance %s %d %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f"),
               *Name, Frame, Front.X, Front.Y, Front.Z, Back.X, Back.Y, Back.Z, A.X, A.Y, A.Z, B.X, B.Y, B.Z);
    }
    const FVector Hit = BladeTrace.Point;
    // The old tip marker can clear the road even when a flange or bevel
    // passes through it. Inspect the fitted vertices during an audit only.
    double Metal = DBL_MAX;
    if (const auto *Section = Sword->GetProcMeshSection(0))
        for (const auto &Vertex : Section->ProcVertexBuffer)
            Metal = FMath::Min(Metal, Pose.TransformPosition(FVector(Vertex.Position)).Z);
    const FVector Toe = RearBoot->GetComponentTransform().TransformPosition(Hero().Ankle(false) * FVector(1, 1, 0) + FVector(0, 34 * Hero().Foot, 0));
    const FVector ShoulderAt = MotionPlayer->Landmark(TEXT("SwordArm"));
    // Verify the actual leading edge of the fitted weapon, not merely an
    // animation curve. Local Y is the bevel across a sword and the bit of an axe.
    const FVector Bevel = Pose.GetRotation().GetRightVector();
    const FVector AxisAt = Pose.GetRotation().RotateVector(Shaft).GetSafeNormal();
    const FVector Across = FVector::CrossProduct(AxisAt, Bevel);
    const FVector RearPalm = VisibleSupportGrip().GetLocation();
    if ((Long || Piece.OneHandedBlade()) && FParse::Param(FCommandLine::Get(), TEXT("QuestMotionAudit")))
    {
        if (Frame == 0 && !CheckLegPlacement(WalkBuild))
            UE_LOG(LogTemp, Error, TEXT("Quest leg placement failed for %s"), *Name);
        const auto *Player = Cast<UHeroMotion>(Mannequin->GetAnimInstance());
        const double Along = FMath::Clamp((Grip - RearPalm) | Direction,
                                           Meadow::MinGreatswordSpacing, Meadow::GreatswordSpacing);
        const double Slip = Long ? FVector::Distance(RearPalm, Grip - Along * Direction) :
                                   FVector::Distance(Palms.Bare ? MotionPlayer->Landmark(TEXT("Grip")) : RightGlove->GetComponentLocation(), Grip);
        const bool Check = FMath::Abs(HitTime - ContactTime) < .07;
        auto *Opponent = StrikeTarget();
        const bool Crossed = Check && Opponent && TouchesOpponent(Opponent, Grip + 24. * Direction, Tip,
                                                                   Long ? nullptr : Sword.Get());
        if (!Long && Frame == 23)
        {
            const auto *Montage = MotionPlayer->GetCurrentActiveMontage();
            const auto *Playing = Montage ? MotionPlayer->GetActiveInstanceForMontage(Montage) : nullptr;
            UE_LOG(LogTemp, Display, TEXT("Quest blade cue %s %s %s %.5f %s %.5f %.5f %.5f %d"),
                   Piece.Worn() ? *Piece.Model : TEXT("Starter"),
                   *Name, Opponent ? *GetNameSafe(Opponent->GetSkinnedAsset()) : TEXT("None"), HurtTime,
                   Montage ? *GetNameSafe(Montage->GetFirstAnimReference()) : TEXT("None"),
                   Playing ? Playing->GetPosition() : 0., Playing ? Playing->GetWeight() : 0.,
                   Gesture.Played ? MotionPlayer->ContactFor(Gesture.Move).Time : 0., int(Crossed));
        }
        // The in-game camera sees the attack cross contact between frames 60
        // and 61. Read the actual effect component after the HUD has posed it.
        if (Name.Contains(TEXT("Rival")) && Frame >= 12)
        {
            auto *Graph = Opponent ? Cast<UBeastMotion>(Opponent->GetAnimInstance()) : nullptr;
            if (!Graph || !Graph->MatchesGraph())
            {
                UE_LOG(LogTemp, Error, TEXT("Missing final enemy graph pose on %s frame %d"), *Name, Frame);
            }
            else
            {
                const FVector Paw = Bestiary::Joint(Opponent, TEXT("FrontNearFoot")).GetLocation();
                const FVector Muzzle = Bestiary::Joint(Opponent, TEXT("Impact")).GetLocation();
                const FVector Burst = CounterSparks->GetComponentLocation();
                const bool Visible = CounterSparks->IsVisible();
                bool HasAge = false;
                const float Age = CounterChips->GetVariableFloat(TEXT("User.ImpactAge"), HasAge);
                if (Visible && (!HasAge || !CounterChips->GetComponentLocation().Equals(Burst, .01) ||
                                FMath::Abs(Age - (HurtTime - ContactTime)) > .001))
                    UE_LOG(LogTemp, Error, TEXT("Late or misplaced enemy burst on %s frame %d"), *Name, Frame);
                UE_LOG(LogTemp, Display, TEXT("Quest rival %s %d %s %.2f %.5f %.3f %.3f %.3f %.3f %d %.3f %.3f"),
                       *Name, Frame, *GetNameSafe(Opponent->GetSkinnedAsset()), LiveCue.Size, HurtTime,
                       Paw.Y, Paw.Z, Muzzle.Y, Muzzle.Z, int(Visible), Burst.Y, Burst.Z);
            }
        }
        const FVector A = MotionPlayer->Landmark(TEXT("LeadFoot"));
        const FVector B = MotionPlayer->Landmark(TEXT("RearFoot"));
        if (Name.EndsWith(TEXT("Block")) && Player)
            UE_LOG(LogTemp, Display, TEXT("Quest deflection %s %d %.5f"), *Name, Frame,
                   Player->Montage_GetPosition(Player->GetCurrentActiveMontage()));
        UE_LOG(LogTemp, Display, TEXT("Quest motion %s %d %.5f %.4f %d %d %.2f %.2f %.2f %.3f %.3f %.3f %.3f %.3f %.3f"),
               *Name, Frame, HitTime, Slip, int(Player && Player->GetCurrentActiveMontage()), int(Crossed),
               Grip.Y, Grip.Z, Metal, A.X, A.Y, A.Z, B.X, B.Y, B.Z);
    }
    // Inspect the silhouette independent of the blade arc. Work in the
    // plane of the field camera, where a depth-only turn is easy to miss.
    const FVector Crown = MotionPlayer->Landmark(TEXT("Head"));
    const FVector Ribs = MotionPlayer->Landmark(TEXT("Chest"));
    const FVector Opposite = MotionPlayer->Landmark(TEXT("GuardArm"));
    const FVector Elbow = MotionPlayer->Landmark(TEXT("Forearm"));
    UE_LOG(LogTemp, Display, TEXT("Quest weight %s %d %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f"),
           *Name, Frame, Crown.Y, Crown.Z, Ribs.Y, Ribs.Z, Opposite.X, Opposite.Y, Opposite.Z,
           Elbow.X, Elbow.Y, Elbow.Z);
    UE_LOG(LogTemp, Display, TEXT("Quest edge %s %d %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f"),
           *Name, Frame, Bevel.X, Bevel.Y, Bevel.Z, Across.X, Across.Y, Across.Z,
           RearPalm.X, RearPalm.Y, RearPalm.Z, Grip.X, Grip.Y, Grip.Z);
    UE_LOG(LogTemp, Display, TEXT("Quest support %s %d %.4f %.4f %.4f %.4f %.4f %.4f %.4f"),
           *Name, Frame, Metal, Toe.X, Toe.Y, Toe.Z, ShoulderAt.X, ShoulderAt.Y, ShoulderAt.Z);
    // The weapon goes wherever the hand got to, so only the arms know what they missed.
    UE_LOG(LogTemp, Display, TEXT("Quest missed %s %d %.4f %.4f"), *Name, Frame, SwordSide.Missed, Long || Spear ? GuardSide.Missed : 0.);
    UE_LOG(LogTemp, Display,
           TEXT("Quest gesture %s %d %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %d %d"),
           *Name, Frame, HitTime, Center.Y, Center.Z, Body->GetComponentRotation().Yaw,
           Legs->GetComponentRotation().Yaw, Foot.Y, Foot.Z, Grip.Y, Grip.Z,
           FVector::Distance(Grip,(Palms.Bare ? MotionPlayer->Landmark(TEXT("Grip")) : RightGlove->GetComponentLocation())), OffGrip, Tip.X, Tip.Y, Tip.Z, Hit.X, Hit.Y, Hit.Z,
           int(Sparks->IsVisible()), int(Sheen->IsVisible()));
}

// The fitted kit excludes the mannequin and its separate head. Count
// enabled sections at the predicted LOD. Actual draws come from the RHI.
int32 AMeadowHUD::GearSections() const
{
    int32 Parts = 0;
    for (auto Part : {Legs, LeadShin, RearShin, LeadBoot, RearBoot, Arm, Shoulder, GuardShoulder, OffHand, Vambrace,
                      Body, Headgear, Sword, Scarf, LeftGlove, RightGlove})
        Parts += Meadow::VisibleSections::Count(Part.Get());
    return Parts;
}

// Measure scene presentation separately from reading back PNGs.
// The same snapshots, action sequence and warmup are used on every run.
void AMeadowHUD::MeasureFrameTimes()
{
    constexpr int Warm = 45, Frames = 150, Block = Warm + Frames;
    static const bool HeroCost = FParse::Param(FCommandLine::Get(), TEXT("QuestHeroCost"));
    struct FWork
    {
        double Game, Render, GPU, Physical;
        int32 Draws;
    };
    static TArray<FWork, TInlineAllocator<Frames>> Work;
    const int ShotIndex = ReviewFrame / Block;
    const int Phase = ReviewFrame++ % Block;
    const double Start = FPlatformTime::Seconds();
    if (HeroCost && (Phase > Warm || (Phase == 0 && !Timing.IsEmpty())))
    {
        // The latest completed work on each thread can trail the pose.
        // Compare distributions over a shot, never attribute a GPU cost to one pose.
        Work.Add(FWork{FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime),
                       FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()),
                       PlatformMemoryHelpers::GetFrameMemoryStats().UsedPhysical / (1024. * 1024.), GNumDrawCallsRHI[0]});
    }
    if (Phase == 0 && !Timing.IsEmpty())
    {
        Timing.Add((Start - ProbeLast) * 1000.);
        Timing.Sort();
        double Total = 0;
        for (double Sample : Timing)
            Total += Sample;
        UE_LOG(LogTemp, Display,
               TEXT("Quest timing %s: %d frames, %.1f fps, %.2f ms median, %.2f ms p95, %.2f ms worst"),
               *Shots[ShotIndex - 1], Timing.Num(), Timing.Num() * 1000. / Total, Timing[Timing.Num() / 2],
               Timing[Timing.Num() * 95 / 100], Timing.Last());
        Timing.Reset();
        if (HeroCost)
        {
            // Write only between shots. The next 45 frames are not measured.
            int32 Width, Height;
            PlayerOwner->GetViewportSize(Width, Height);
            const auto Value = [](const TCHAR *Name) { return IConsoleManager::Get().FindConsoleVariable(Name)->GetFloat(); };
            const int32 Parts = GearSections();
            const int32 Rig = Meadow::VisibleSections::Count(Mannequin.Get());
            const FString &Label = Shots[ShotIndex - 1];
            UE_LOG(LogTemp, Display, TEXT("Quest cost %s %s %s %d %d %.2f %.0f %.0f %.0f %d %d"),
                   *Label, Appearance->Body == Meadow::Figure::Aspen ? TEXT("Aspen") : TEXT("Rowan"),
                   GDynamicRHI->GetName(), Width, Height, Value(TEXT("r.ScreenPercentage")), Value(TEXT("r.AntiAliasingMethod")),
                   Value(TEXT("r.VSync")), Value(TEXT("t.MaxFPS")), Rig, Parts);
            for (int I = 0; I < Work.Num(); ++I)
            {
                const auto &Sample = Work[I];
                UE_LOG(LogTemp, Display, TEXT("Quest work %s %d %.4f %.4f %.4f %.2f %d"),
                       *Label, I, Sample.Game, Sample.Render, Sample.GPU, Sample.Physical, Sample.Draws);
            }
            Work.Reset();
        }
    }
    if (ShotIndex >= Shots.Num())
    {
        FPlatformMisc::RequestExit(false);
        return;
    }
    if (Phase == 0)
    {
        Run.Frame = Take->GetObjectField(Shots[ShotIndex]);
        Pose();
    }
    if (Phase > Warm)
        Timing.Add((Start - ProbeLast) * 1000.);
    ProbeLast = Start;
    Clock = (HeroCost ? Phase : ReviewFrame) / 45.f;
    SpawnTime = 1.5f;
    HurtTime = Phase > 63 ? (Phase - 63) / 45.f : 100;
    HitTime = Phase > 114 ? (Phase - 114) / 45.f : 100;
    if (HeroCost)
        Gesture = {Rowan::Stroke::Cleave, Rowan::Guard::Ready, false, Phase > 114};
    Pose();
    if (HeroCost)
    {
        bool Loading = StreamingReview();
#if WITH_EDITOR
        Loading |= GShaderCompilingManager && GShaderCompilingManager->IsCompiling();
#endif
        if (Loading)
        {
            // Restart the whole warmup and measurement after any new request.
            ReviewFrame = ShotIndex * Block;
            Timing.Reset();
            Work.Reset();
            return;
        }
        if (Phase == 132 && (!BeastRig->IsVisible() || !Appearance->Weapon.Is(TEXT("Greatsword")) ||
                             !Mannequin->GetAnimInstance() || !Mannequin->GetAnimInstance()->IsAnyMontagePlaying()))
            UE_LOG(LogTemp, Error, TEXT("Missing active greatsword montage or opponent in %s"), *Shots[ShotIndex]);
    }
}

// These runs go through the actual viewport and the same Rust library as
// play.sh. They can only start on disposable, isolated copies of Ascent runs.
bool AMeadowHUD::StartProbe()
{
    if (!FParse::Value(FCommandLine::Get(), TEXT("QuestProbe="), ProbeMode))
        return true;
    const FString Root = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Playtests"));
    const FString Dir =
        FPaths::ConvertRelativePathToFull(FPlatformMisc::GetEnvironmentVariable(TEXT("QUEST_DIR")));
    if (!FPaths::IsUnderDirectory(Dir, Root) || !Dir.EndsWith(TEXT("/Saved/QuestProfiles")) ||
        FPlatformMisc::GetEnvironmentVariable(TEXT("QUEST_UNREAL_SAVE")) != TEXT("1"))
    {
        UE_LOG(LogTemp, Error, TEXT("Quest probe requires live_check.py and a throwaway profile"));
        FPlatformMisc::RequestExitWithStatus(false, 2);
        return false;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("QuestFilm")) &&
        (ProbeMode == TEXT("New") || ProbeMode == TEXT("Panels") ||
         ProbeMode == TEXT("Import") || ProbeMode == TEXT("MixedImport") ||
         ProbeMode == TEXT("Departure")))
    {
        ProbeFilm = MakeShared<FQuestFilm>();
        ProbeFilm->Start();
    }
    return true;
}
// Hardware cursors are outside Unreal's screenshots. Check their painted
// hotspot and the actual input path independently of the desktop mouse.
static bool CheckPointer()
{
    using namespace QuestControls;
    for (int Count : {8, 10, 11})
    {
        Trials::Memory::Window List;
        if (List.Follow(Count - 1, Count, 20) != 0 || List.Follow(Count, Count, 20) != 1 ||
            List.Follow(1, Count, 20) != 1 || List.Follow(0, Count, 20) != 0)
            return false;
    }
    if (!QuestPointer::CheckShapes())
        return false;
    for (const FVector2D Size : {FVector2D(1280, 720), FVector2D(1920, 1080), FVector2D(1920, 1200),
                                 FVector2D(2560, 1440), FVector2D(3440, 1440)})
    {
        FScreen Test;
        Test.Begin(Size);
        Test.Rest();
        Test.End();
        if (Test.Cursor() != EMouseCursor::None)
            return false;
        Test.Point({10, 10}, false);
        if (Test.Cursor() != EMouseCursor::Default)
            return false;
        TArray<FString> Presses;
        auto Aim = [&](FVector2D At) {
            Test.Begin(Size);
            const FVector2D Pixel = Test.ToPixel(At);
            Test.Point({FMath::RoundToDouble(Pixel.X), FMath::RoundToDouble(Pixel.Y)}, false);
            FTarget Target;
            Target.Area = FBox2D({400, 300}, {412, 312});
            Target.Press = TEXT("First");
            Test.Add(Target);
            Target.Area = FBox2D({412, 300}, {424, 312});
            Target.Press = TEXT("Second");
            Test.Add(Target);
            Target.Area = FBox2D({400, 400}, {600, 600});
            Target.Hub = {500, 500};
            Target.Kind = FTarget::EKind::Steer;
            Target.Press = TEXT("SpaceBar");
            Target.Heading = {1, 0};
            Test.Add(Target);
            Test.End();
        };
        auto Click = [&](FVector2D At, const TCHAR *Expected) {
            Aim(At);
            if (Test.Cursor() != EMouseCursor::Hand)
                return false;
            Presses.Reset();
            Test.Mouse(EKeys::LeftMouseButton, IE_Pressed, Presses);
            Test.Mouse(EKeys::LeftMouseButton, IE_Released, Presses);
            return Presses.Num() == 1 && Presses[0] == Expected;
        };
        if (!Click({410, 306}, TEXT("First")) || !Click({414, 306}, TEXT("Second")) ||
            !Click({410, 480}, TEXT("Up")) || !Click({410, 520}, TEXT("Down")))
            return false;
        Test.Release();
        Test.Point(Test.ToPixel({450, 346}), false);
        Test.WakePad({});
        if (Test.Cursor() != EMouseCursor::None)
            return false;
        Test.Point(Test.ToPixel({450, 346}) + FVector2D(1, 1));
        if (Test.Cursor() != EMouseCursor::None)
            return false;
        Test.Point({20, 20});
        if (Test.Cursor() != EMouseCursor::Default)
            return false;
    }
    return true;
}

void AMeadowHUD::Probe()
{
    auto *Keys = Cast<UQuestViewport>(GetWorld()->GetGameViewport());
#if WITH_EDITOR
    if (ProbeMode == TEXT("Deep"))
    {
        Ready = QuestDeepPlay::Tick(Run, *Keys);
        return;
    }
#endif
    auto Panel = Run.Object(TEXT("panel"));
    auto Read = [&](const TCHAR *Field) -> Trials::View {
        const Trials::View *Out = nullptr;
        return Panel && Panel->TryGetObjectField(Field, Out) ? *Out : nullptr;
    };
    auto Game = Read(TEXT("board")), Lobby = Read(TEXT("lobby")), Loom = Read(TEXT("loom"));
    auto Check = [&](bool Good, const TCHAR *What) {
        if (!Good)
        {
            UE_LOG(LogTemp, Error, TEXT("Quest probe %s failed at step %d (%s)"), *ProbeMode, ProbeStep,
                   What);
            Keys->Discard();
            FPlatformMisc::RequestExitWithStatus(false, 3);
        }
        return Good;
    };
    auto Shot = [&](const TCHAR *Label) {
        if (ProbeFilm)
            return;
        FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Probe-%s-%s.png"), *ProbeMode, Label),
                                              Keys->HasSliders(), false, false, FIntRect(), true);
    };
    auto Passed = [&]() {
        if (ProbeFilm)
            ProbeFilm->Stop();
        UE_LOG(LogTemp, Display, TEXT("Quest probe passed %s after %d frames and %d steps"), *ProbeMode,
               ReviewFrame, ProbeStep);
        FPlatformMisc::RequestExit(false);
    };
    const bool FullMatch = ProbeMode == TEXT("Victories");
    const int FrameLimit = FullMatch || ProbeMode == TEXT("Departure") ? 200000 : 30000;
    if (!Check(++ReviewFrame < FrameLimit, TEXT("timeout")) || ReviewFrame < 30)
        return;
    const double Time = FPlatformTime::Seconds();
    if (ProbeFilm)
    {
        // Cut after the first complete caption and rejoin at the distant
        // signal. The scene, input checks and game clock run throughout.
        const bool Middle = ProbeMode == TEXT("Departure") && ProbeStep == 6 && Film &&
                            FilmAt > 6. && Film->Length() - FilmAt > 6.;
        ProbeFilm->Sample(Time, Middle);
        // The first viewport readback can cost a second on a cold start.
        // Keep the field visible for a beat before the Journey shortcut.
        if (ReviewFrame == 30 || (ReviewFrame == 31 && ProbeMode == TEXT("Departure")))
            ProbeTime = Time + 1.25;
    }
    auto Key = [&](FKey K, TCHAR Ch = 0, bool Hold = false) { Keys->TryKey(K, Ch, Hold); };
    auto Enter = [&]() { Key(EKeys::Enter); };
    auto Back = [&]() { Key(EKeys::Escape, 0, true); };
    auto Next = [&](double Wait = .055) {
        ++ProbeStep;
        // Give a viewer time to read the page before the next test
        // input. No modifications to the live clock or UI transitions.
        ProbeTime = Time + (ProbeFilm ? FMath::Max(Wait, 1.4) : Wait);
    };
    if (Time < ProbeTime)
        return;
    // Snapshot a destination only after it is actually visible. A fixed
    // delay could coincide exactly with the darkest part of the crossing.
    // Leave Cadence, Go and Skyward on their own input clocks.
    const bool Mixed = ProbeMode == TEXT("MixedImport");
    const bool InJourney = ProbeMode.StartsWith(TEXT("Departure")) && !Film;
    if ((InJourney || ProbeMode == TEXT("Panels") || ProbeMode == TEXT("New") ||
         ProbeMode.StartsWith(TEXT("Mouse")) || ProbeMode == TEXT("Import") || Mixed) &&
        (Clock - PassageAt < .36 || (Sheet && (FocusAmount < .995f || WorldFade > .05f))))
        return;
    if (ProbeMode == TEXT("Trials") || FullMatch)
    {
        ProbeTrials(*Keys, Time);
        return;
    }
    if (ProbeMode == TEXT("Cadence"))
    {
        const int Played = Run.Object(TEXT("journal"))->GetIntegerField(TEXT("time"));
        if (!ProbeStep)
        {
            ProbeBegin = ProbeLast = Time;
            ProbeCursor = Played;
            ProbeCount = ProbeFrames = 0;
            ++ProbeStep;
        }
        ++ProbeFrames;
        ProbeMax = FMath::Max(ProbeMax, Time - ProbeLast);
        ProbeLast = Time;
        const double Duration = Time - ProbeBegin;
        if (Duration < 14.)
            return;
        const double Expected = Duration * 1000. / Run.Number(TEXT("tickMs"));
        UE_LOG(LogTemp, Display,
               TEXT("Quest probe cadence %.2fs, %.1f fps, %.1f ms longest frame, %d / %.1f steps, %d game "
                    "seconds"),
               Duration, ProbeFrames / Duration, 1000. * ProbeMax, ProbeCount, Expected,
               Played - ProbeCursor);
        if (Check(FMath::Abs(ProbeCount - Expected) <= 2. &&
                      FMath::Abs(Played - ProbeCursor - Duration) <= 1.2,
                  TEXT("Quest clock follows elapsed time")))
            Passed();
        return;
    }
    if (ProbeMode == TEXT("Import") || Mixed || ProbeMode == TEXT("Reload"))
    {
        auto Accounts = Read(TEXT("accounts"));
        // Let the current frame finish before sending the next key or
        // requesting shutdown. Screenshot reads on Metal are deferred.
        auto Posing = [&](const TCHAR *TitleName) {
            if (ProbeCount == ProbeStep + 1)
                return false;
            ProbeCount = ProbeStep + 1;
            Shot(TitleName);
            ProbeTime = Time + (ProbeFilm ? 1.2 : .18);
            return true;
        };
        if (ProbeMode == TEXT("Reload"))
        {
            if (!Check(Lobby && Lobby->GetStringField(TEXT("page")) == TEXT("heroes") &&
                           Lobby->GetStringField(TEXT("account")).StartsWith(TEXT("CLI copy")) &&
                           Lobby->GetArrayField(TEXT("heroes")).Num() == 1 &&
                           Lobby->GetArrayField(TEXT("otherAccounts")).Num() == 1 &&
                           Lobby->GetArrayField(TEXT("otherAccounts"))[0]->AsObject()->GetArrayField(
                               TEXT("heroes")).Num() == 1 &&
                           Lobby->GetArrayField(TEXT("otherAccounts"))[0]->AsObject()->GetArrayField(
                               TEXT("heroes"))[0]->AsObject()->GetStringField(TEXT("name")) == TEXT("Nia"),
                       TEXT("remembered import with original local hero still visible")))
                return;
            if (Posing(TEXT("Copied")))
                return;
            Passed();
            return;
        }
        switch (ProbeStep)
        {
        case 0:
            if (!Check(Lobby && Lobby->GetStringField(TEXT("page")) == TEXT("create"),
                       TEXT("clean local account")))
                return;
            Key(EKeys::N, 'N');
            Key(EKeys::I, 'i');
            Key(EKeys::A, 'a');
            Key(EKeys::Tab);
            break;
        case 1:
            if (!Check(Accounts && Accounts->GetBoolField(TEXT("enabled")) &&
                           Accounts->GetObjectField(TEXT("details"))->GetArrayField(TEXT("heroes")).Num() ==
                               1,
                       TEXT("read-only CLI preview")))
                return;
            if (Posing(TEXT("Inspect")))
                return;
            Key(EKeys::Right);
            break;
        case 2:
            if (!Check(Accounts && !Accounts->GetBoolField(TEXT("confirm")) &&
                           Accounts->GetIntegerField(TEXT("firstWarning")) == (Mixed ? 2 : 0) &&
                           Accounts->GetObjectField(TEXT("details"))->GetArrayField(TEXT("warnings")).Num() ==
                               (Mixed ? 3 : 0),
                       TEXT("page through skipped exports before copying")))
                return;
            if (Mixed && Posing(TEXT("Skipped")))
                return;
            Enter();
            break;
        case 3:
            if (!Check(Accounts && Accounts->GetBoolField(TEXT("confirm")) &&
                           Accounts->GetIntegerField(TEXT("firstWarning")) == 0,
                       TEXT("copy requires explicit confirmation")))
                return;
            if (Posing(TEXT("ReviewCopy")))
                return;
            Back();
            break;
        case 4:
            if (!Check(Accounts && !Accounts->GetBoolField(TEXT("confirm")) &&
                           Accounts->GetArrayField(TEXT("rows")).Num() == 2,
                       TEXT("confirmation cancelled")))
                return;
            Back();
            break;
        case 5:
            if (!Check(Lobby && Lobby->GetStringField(TEXT("name")) == TEXT("Nia"),
                       TEXT("unfinished name preserved")))
                return;
            Enter();
            break;
        case 6:
            if (!Check(Lobby && Lobby->GetArrayField(TEXT("heroes")).Num() == 1, TEXT("local hero created")))
                return;
            Key(EKeys::Tab);
            Enter();
            Enter();
            break;
        case 7:
            if (!Check(Accounts && Accounts->GetBoolField(TEXT("copyReady")) &&
                           Accounts->GetIntegerField(TEXT("cursor")) == 2 &&
                           Accounts->GetArrayField(TEXT("rows"))[1]->AsObject()->GetBoolField(TEXT("current")),
                       TEXT("creating a copy leaves Nia selected")))
                return;
            if (Posing(TEXT("CopyReady")))
                return;
            if (Mixed)
                Back();
            else
                Enter();
            break;
        case 8:
            if (Mixed)
            {
                if (!Check(Lobby && Lobby->GetBoolField(TEXT("local")) &&
                               Lobby->GetArrayField(TEXT("otherAccounts")).Num() == 1,
                           TEXT("stay with local roster without losing the new copy")))
                    return;
                if (Posing(TEXT("StayLocal")))
                    return;
                Key(EKeys::Tab);
                Key(EKeys::Down);
                Enter();
            }
            break;
        case 9:
            if (!Check(Lobby && Lobby->GetArrayField(TEXT("heroes")).Num() == 1 &&
                           Lobby->GetArrayField(TEXT("heroes"))[0]->AsObject()->GetStringField(
                               TEXT("name")) == TEXT("Rowan") &&
                           Lobby->GetArrayField(TEXT("otherAccounts")).Num() == 1,
                       TEXT("CLI hero published alongside local roster")))
                return;
            if (Posing(TEXT("Imported")))
                return;
            Key(EKeys::L, 'l');
            break;
        case 10:
            if (!Check(Accounts && Accounts->GetArrayField(TEXT("rows")).Num() == 3 &&
                           Accounts->GetIntegerField(TEXT("cursor")) == 1 &&
                           Accounts->GetArrayField(TEXT("rows"))[2]->AsObject()->GetBoolField(TEXT("current")),
                       TEXT("shortcut highlights local heroes without switching")))
                return;
            if (Posing(TEXT("SwitchToLocal")))
                return;
            Enter();
            break;
        case 11:
            if (!Check(Lobby && Lobby->GetArrayField(TEXT("heroes")).Num() == 1 &&
                           Lobby->GetArrayField(TEXT("heroes"))[0]->AsObject()->GetStringField(
                               TEXT("name")) == TEXT("Nia"),
                       TEXT("local roster survived")))
                return;
            if (Posing(TEXT("Original")))
                return;
            Key(EKeys::Tab);
            break;
        case 12:
            if (!Check(Accounts && Accounts->GetIntegerField(TEXT("cursor")) == 1 &&
                           !Accounts->GetBoolField(TEXT("import")), TEXT("Tab highlights current roster")))
                return;
            Key(EKeys::I, 'i');
            break;
        case 13:
            if (!Check(Accounts && Accounts->GetBoolField(TEXT("duplicate")) &&
                           Accounts->GetArrayField(TEXT("rows")).Num() == 3,
                       TEXT("detect the previously imported hero")))
                return;
            if (Posing(TEXT("Existing")))
                return;
            Enter();
            break;
        case 14:
            if (!Check(Accounts && Accounts->GetBoolField(TEXT("duplicate")) &&
                           Accounts->GetBoolField(TEXT("confirm")), TEXT("confirm another copy explicitly")))
                return;
            if (Posing(TEXT("Repeat")))
                return;
            if (Mixed)
                Key(EKeys::E, 'e');
            else
                Enter();
            break;
        case 15:
            if (!Check(Accounts && Accounts->GetIntegerField(TEXT("cursor")) == 2 &&
                           !Accounts->GetBoolField(TEXT("import")), TEXT("return to existing copy")))
                return;
            Enter();
            break;
        case 16:
            if (!Check(Lobby && Lobby->GetStringField(TEXT("account")).StartsWith(TEXT("CLI copy")),
                       TEXT("reopen copy")))
                return;
            ProbeCursor = Lobby->GetArrayField(TEXT("heroes"))[0]->AsObject()->GetIntegerField(TEXT("level"));
            Enter();
            break;
        case 17:
            if (!Check(!Lobby && Run.Text(TEXT("hero")) == TEXT("Rowan") &&
                           Run.Number(TEXT("level")) >= ProbeCursor,
                       TEXT("original load and progression")))
                return;
            if (Panel)
            {
                if (!Check(++ProbeAttempts < 30, TEXT("dismiss resumed prompt")))
                    return;
                Enter();
                ProbeTime = Time + .14;
                return;
            }
            Next(1.85);
            return;
        default:
            if (!Check(!Lobby && Run.Text(TEXT("hero")) == TEXT("Rowan"), TEXT("live imported hero")))
                return;
            if (ProbeStep == 18)
            {
                Shot(TEXT("Adventure"));
                Next(.12);
                return;
            }
            UE_LOG(LogTemp, Display, TEXT("Quest probe resumed %s at level %d, rank %.0f, zone %d"),
                   *Run.Text(TEXT("hero")), Run.Number(TEXT("level")), Run.Frame->GetNumberField(TEXT("prestige")),
                   Run.Number(TEXT("zoneId")));
            Passed();
            return;
        }
        Next(.16);
        return;
    }
    // These two never press a key once the hero has a name.
    auto Reach = [&](const FString &Press, double Across = .5, FKey Button = EKeys::LeftMouseButton,
                     bool Twice = false) {
        for (const auto &Target : Keys->Screen.Targets())
            if (Target.Press == Press || Target.Press.StartsWith(Press + TEXT(":")))
            {
                const auto &Box = Target.Area;
                const FVector2D Place(FMath::Lerp(Box.Min.X, Box.Max.X, Across), (Box.Min.Y + Box.Max.Y) * .5);
                Keys->TryClick(Place, Button, Twice);
                return true;
            }
        return false;
    };
    auto Click = [&](const FString &Press, double Across = .5) {
        return Check(Reach(Press, Across), *(TEXT("nothing to click for ") + Press));
    };
    if (ProbeMode == TEXT("Mouse") || ProbeMode == TEXT("MouseAgain"))
    {
        using namespace QuestPreferences;
        auto Setting = [](const TCHAR *Name) {
            const auto *Variable = IConsoleManager::Get().FindConsoleVariable(Name);
            return Variable ? Variable->GetInt() : -1;
        };
        auto SmoothGraphics = [&]() {
            return Value(Option::Quality) == 1 && Setting(TEXT("r.ScreenPercentage")) == 83 &&
                   Setting(TEXT("r.AntiAliasingMethod")) == 2 && Setting(TEXT("r.Shadow.Virtual.Enable")) == 0 &&
                   Setting(TEXT("r.RayTracing.Enable")) == 0 && Setting(TEXT("r.ReflectionMethod")) == 2;
        };
        auto CustomGraphics = [&]() {
            return Value(Option::Quality) == 3 && Setting(TEXT("r.ScreenPercentage")) == 100 &&
                   Setting(TEXT("r.AntiAliasingMethod")) == 4 && Setting(TEXT("r.DynamicGlobalIlluminationMethod")) == 1 &&
                   Setting(TEXT("r.Lumen.ScreenProbeGather.DownsampleFactor")) == 16 &&
                   Setting(TEXT("r.Lumen.HardwareRayTracing")) == 0 && Setting(TEXT("r.MegaLights.HardwareRayTracing")) == 0 &&
                   Setting(TEXT("r.MegaLights.EnableForProject")) == 0 && Setting(TEXT("r.Shadow.Virtual.Enable")) == 0 &&
                   Setting(TEXT("r.RayTracing.Enable")) == 0 && Setting(TEXT("r.ReflectionMethod")) == 2;
        };
        if (ProbeMode == TEXT("MouseAgain"))
        {
            if (Check(CustomGraphics() && Value(Option::Music) == 25 && Value(Option::Frames) == 30 && Value(Option::Still) == 1,
                      TEXT("settings survive a restart")))
                Passed();
            return;
        }
        const int Played = Lobby ? 0 : Run.Object(TEXT("journal"))->GetIntegerField(TEXT("time"));
        switch (ProbeStep)
        {
        case 0:
            if (!Check(CheckPointer(), TEXT("pointer tip, hover, clicks and device changes")))
                return;
            Key(EKeys::N, 'N');
            Key(EKeys::I, 'i');
            Key(EKeys::A, 'a');
            break;
        case 1:
            if (Lobby && Lobby->GetStringField(TEXT("figure")) == TEXT("male"))
            {
                if (Click(TEXT("QuestPick:figures:0,1")))
                    ProbeTime = Time + .4;
                return;
            }
            if (!Click(TEXT("Enter")))
                return;
            break;
        case 2:
            if (!Check(Lobby && Lobby->GetStringField(TEXT("page")) == TEXT("heroes") &&
                           Lobby->GetArrayField(TEXT("heroes"))[0]->AsObject()->GetStringField(TEXT("figure")) == TEXT("female"),
                       TEXT("the chosen hero, created by a click")) ||
                !Click(TEXT("QuestPick:heroes:0,0")))
                return;
            Next(.12);
            return;
        case 3:
            if (!Check(Reach(TEXT("QuestPick:heroes:0,0"), .5, EKeys::LeftMouseButton, true), TEXT("hero row")))
                return;
            break;
        case 4:
            if (!Check(!Panel && Run.Text(TEXT("hero")) == TEXT("Nia"), TEXT("double-click starts the hero")) ||
                !Click(TEXT("Text:c")))
                return;
            break;
        case 5:
            if (!Check(Sheet && SheetPage == 0, TEXT("open the hero sheet")) || !Click(TEXT("Sheet:1")))
                return;
            break;
        case 6:
            if (!Check(Sheet && SheetPage == 1, TEXT("sheet tab")) || !Click(TEXT("Escape")))
                return;
            Shot(TEXT("Road"));
            break;
        case 7:
            if (!Check(!Sheet, TEXT("close the sheet")) || !Click(TEXT("Menu:Open")))
                return;
            ProbeCursor = Played;
            ProbeBegin = Time;
            Shot(TEXT("Menu"));
            break;
        case 8:
            if (!Check(GameMenu.IsOpen(), TEXT("open the menu")) || !Click(TEXT("Menu:Row:1")))
                return;
            Shot(TEXT("Display"));
            break;
        case 9:
            if (!Check(GameMenu.ShowsSettings() && Value(Option::Frames) == 60, TEXT("open settings")) ||
                !Click(TEXT("Menu:Nudge:FrameLimit:-1")))
                return;
            break;
        case 10:
            if (!Check(Value(Option::Frames) == 30, TEXT("change the frame rate limit")) || !Click(TEXT("Menu:Tab:2")))
                return;
            break;
        case 11: {
            if (!Check(Keys->CheckSliders(), TEXT("native slider ranges, labels and capture")))
                return;
            // The slider leaves 12 units at both ends of its track.
            for (const auto &Target : Keys->Screen.Targets())
                if (Target.Press.StartsWith(TEXT("Menu:Set:MusicVolume")))
                {
                    const double Track = Target.Area.GetSize().X - 24;
                    if (!Click(Target.Press, (12 + Track * .25) / (Track + 24)))
                        return;
                }
            Shot(TEXT("Audio"));
            break;
        }
        case 12:
            if (!Check(Value(Option::Music) == 25, TEXT("drag the music level")) || !Click(TEXT("Menu:Tab:4")))
                return;
            break;
        case 13:
            if (!Click(TEXT("Menu:Choose:ReduceMotion:1")))
                return;
            Shot(TEXT("Comfort"));
            break;
        case 14:
            if (!Check(Value(Option::Still) == 1, TEXT("reduce motion")) || !Click(TEXT("Escape")))
                return;
            break;
        case 15:
            if (Time - ProbeBegin < 4.)
                return;
            UE_LOG(LogTemp, Display, TEXT("Quest menu clock %d s in %.3f s"), Played - ProbeCursor, Time - ProbeBegin);
            if (!Check(FMath::Abs(Played - ProbeCursor - (Time - ProbeBegin)) <= 1.5, TEXT("clock runs behind the menu")) ||
                !Click(TEXT("Menu:Row:1")))
                return;
            break;
        // Keep the original menu clock interval separate from switching
        // rendering methods, which can rebuild the scene and compile shaders.
        case 16:
            if (!Click(TEXT("Menu:Tab:1")))
                return;
            break;
        case 17:
            if (!Check(SmoothGraphics(), TEXT("Medium in an isolated run")))
                return;
            Shot(TEXT("Graphics"));
            break;
        case 18:
            ProbeCursor = Played;
            ProbeBegin = Time;
            if (!Click(TEXT("Menu:Choose:Quality:0")))
                return;
            break;
        case 19:
            if (!Check(Setting(TEXT("r.ScreenPercentage")) == 67 && Setting(TEXT("r.ReflectionMethod")) == 0,
                       TEXT("Low switches off reflections")) || !Click(TEXT("Text:r")))
                return;
            break;
        case 20:
            if (!Check(SmoothGraphics(), TEXT("Use recommended selects Medium")) || !Click(TEXT("Menu:Choose:Quality:4")))
                return;
            break;
        case 21:
            if (!Check(Value(Option::Quality) == 4 && Setting(TEXT("r.ScreenPercentage")) == 100 &&
                           Setting(TEXT("r.AntiAliasingMethod")) == 4 &&
                           Setting(TEXT("r.Lumen.HardwareRayTracing")) == int(Supported(Option::Hardware, 1)) &&
                           Setting(TEXT("r.RayTracing.Enable")) == int(Supported(Option::Hardware, 1)) &&
                           Setting(TEXT("r.Lumen.ScreenProbeGather.DownsampleFactor")) == 8 &&
                           Setting(TEXT("r.Lumen.ScreenProbeGather.TracingOctahedronResolution")) == 16 &&
                           Setting(TEXT("r.Shadow.Virtual.Enable")) == int(Supported(Option::Shadows, 2)) &&
                           Setting(TEXT("r.ReflectionMethod")) == 2, TEXT("High uses available features")))
                return;
            {
                // Players on a Mac can't trace rays. Every computer can check what they get.
                const bool Rays = Offered(Option::Hardware);
                auto *Player = IConsoleManager::Get().FindConsoleVariable(TEXT("Quest.PlayerRays"));
                Player->Set(1);
                const bool Off = !Offered(Option::Hardware) && !Value(Option::Hardware) &&
                                 Setting(TEXT("r.RayTracing.Enable")) == 0 &&
                                 Setting(TEXT("r.Lumen.HardwareRayTracing")) == 0 &&
                                 Setting(TEXT("r.MegaLights.HardwareRayTracing")) == 0;
                Player->Set(0);
                if (!Check(Off && Value(Option::Quality) == 4, TEXT("High works without rays for a player on a Mac")) ||
                    !Check(Offered(Option::Hardware) == Rays && Setting(TEXT("r.RayTracing.Enable")) == int(Rays),
                           TEXT("a development build keeps its rays")) ||
                    !Click(TEXT("Menu:Choose:Quality:3")))
                    return;
            }
            break;
        case 22:
            if (!Check(Value(Option::Quality) == 3 && Setting(TEXT("r.ScreenPercentage")) == 100 &&
                       Setting(TEXT("r.ReflectionMethod")) == 2, TEXT("first Custom keeps the picture")) ||
                !Click(TEXT("Menu:Choose:Lighting:1")))
                return;
            break;
        case 23:
            if (Offered(Option::Hardware) && !Click(TEXT("Menu:Choose:HardwareLumen:0")))
                return;
            break;
        case 24:
            if (!Click(TEXT("Menu:Choose:Shadows:1")))
                return;
            break;
        case 25:
            if (!Check(CustomGraphics(), TEXT("graphics controls update the renderer")) ||
                !Click(TEXT("Menu:Choose:Quality:0")))
                return;
            break;
        case 26:
            if (!Click(TEXT("Menu:Choose:AntiAliasing:1")))
                return;
            break;
        case 27:
            if (!Check(Value(Option::Quality) == 0, TEXT("wait before overwriting Custom")) || !Click(TEXT("Escape")))
                return;
            break;
        case 28:
            if (!Check(Value(Option::Quality) == 0, TEXT("cancel keeps Low")) || !Click(TEXT("Menu:Choose:Quality:3")))
                return;
            break;
        case 29:
            UE_LOG(LogTemp, Display, TEXT("Quest graphics switches %d s in %.3f s"), Played - ProbeCursor, Time - ProbeBegin);
            if (!Check(CustomGraphics(), TEXT("graphics controls update the renderer")))
                return;
            Shot(TEXT("Custom"));
            break;
        case 30:
            if (!Click(TEXT("Menu:Row:1")))
                return;
            break;
        case 31:
            if (!Click(TEXT("Escape")))
                return;
            break;
        case 32:
            if (!Check(GameMenu.ShowsSettings() && CustomGraphics(), TEXT("cancel sample keeps the picture")) ||
                !Click(TEXT("Menu:Row:1")))
                return;
            ProbeCursor = Played;
            ProbeBegin = Time;
            break;
        case 33:
            Shot(TEXT("Measuring"));
            break;
        case 34:
            if (!GameMenu.HasMeasurement() && Time - ProbeBegin < 18.)
                return;
            if (!Check(GameMenu.HasMeasurement(), TEXT("review the measured frame times")) ||
                !Check(Played - ProbeCursor >= 9, TEXT("field keeps playing during the check")))
                return;
            Shot(TEXT("Advice"));
            break;
        case 35:
            if (!Click(TEXT("Escape")))
                return;
            break;
        case 36:
            if (!Check(GameMenu.ShowsSettings() && CustomGraphics(), TEXT("decline the suggestion")) ||
                !Click(TEXT("Escape")))
                return;
            break;
        case 37:
            if (!Click(TEXT("Menu:Row:2")))
                return;
            Shot(TEXT("Roster"));
            break;
        case 38:
            if (!Check(Lobby && Lobby->GetStringField(TEXT("page")) == TEXT("heroes") && !GameMenu.IsOpen(),
                       TEXT("change hero")) || !Click(TEXT("Enter")))
                return;
            break;
        default:
            if (Check(!Lobby && Run.Text(TEXT("hero")) == TEXT("Nia"), TEXT("return to the road")))
                Passed();
            return;
        }
        Next(.4);
        return;
    }
    if (ProbeMode == TEXT("New"))
    {
        switch (ProbeStep)
        {
        case 0:
            if (!Check(Lobby && Lobby->GetStringField(TEXT("page")) == TEXT("create"), TEXT("new hero")))
                return;
            Shot(TEXT("Create"));
            break;
        case 1:
            Key(EKeys::N, 'N', true);
            Key(EKeys::I, 'i');
            Key(EKeys::Z, 'z');
            Key(EKeys::BackSpace, 0, true);
            Key(EKeys::A, 'a');
            Key(EKeys::Right, 0, true);
            Shot(TEXT("Choice"));
            break;
        case 2:
            if (!Check(Lobby && Lobby->GetStringField(TEXT("name")) == TEXT("Nia"),
                       TEXT("paired text and repeat")))
                return;
            if (!Check(Lobby->GetStringField(TEXT("figure")) == TEXT("female") && Appearance &&
                           Appearance->Body == Meadow::Figure::Aspen,
                       TEXT("preview of the chosen hero")))
                return;
            // Creation returns to the roster. Confirm the selected hero.
            Enter();
            Enter();
            break;
        case 3:
            if (!Check(!Panel && Run.Text(TEXT("hero")) == TEXT("Nia"), TEXT("start")))
                return;
            if (!Check(Run.Text(TEXT("figure")) == TEXT("female") && Appearance &&
                           Appearance->Body == Meadow::Figure::Aspen,
                       TEXT("chosen hero on the road")))
                return;
            Shot(TEXT("Meadow"));
            break;
        case 4:
            Key(EKeys::C, 'c', true);
            break;
        case 5:
            if (!Check(Sheet && SheetPage == 0, TEXT("open character sheet")))
                return;
            Shot(TEXT("Hero"));
            break;
        case 6:
            Key(EKeys::Right, 0, true);
            break;
        case 7:
            if (!Check(Sheet && SheetPage == 1, TEXT("page once")))
                return;
            Back();
            Key(EKeys::F2, 0, true);
            break;
        case 8:
            if (!Check(HiddenUI && !Sheet, TEXT("clean view")))
                return;
            Back();
            Key(EKeys::A, 'a', true);
            break;
        case 9:
            if (!Check(bool(Panel) && !Lobby && !HiddenUI, TEXT("achievements")))
                return;
            Shot(TEXT("Achievements"));
            break;
        case 10:
            Back();
            Back();
            break;
        case 11:
            // The second Escape opened the menu. Change hero is its third row.
            if (!Check(GameMenu.IsOpen() && !Panel, TEXT("Escape opens the menu")))
                return;
            Shot(TEXT("Menu"));
            Key(EKeys::Down);
            Key(EKeys::Down);
            Enter();
            break;
        case 12:
            if (!Check(Lobby && Lobby->GetStringField(TEXT("page")) == TEXT("heroes") &&
                           Lobby->GetArrayField(TEXT("heroes")).Num() == 1,
                       TEXT("roster")))
                return;
            Shot(TEXT("Roster"));
            break;
        case 13:
            Key(EKeys::Right, 0, true);
            break;
        case 14:
            // A hero that already exists changes on the road at once.
            if (!Check(Lobby && Lobby->GetArrayField(TEXT("heroes"))[0]->AsObject()->GetStringField(TEXT("figure")) ==
                                    TEXT("male") &&
                           Appearance && Appearance->Body == Meadow::Figure::Rowan,
                       TEXT("new look on the roster")))
                return;
            Shot(TEXT("Look"));
            break;
        case 15:
            Enter();
            break;
        case 16:
            if (!Check(!Lobby && Run.Text(TEXT("hero")) == TEXT("Nia") && Run.Text(TEXT("figure")) == TEXT("male"),
                       TEXT("reload")))
                return;
            if (ProbeFilm)
            {
                Passed();
                return;
            }
            Back();
            break;
        case 17:
            // A held key and a second press in the same poll must only open the question.
            Key(EKeys::Up);
            Key(EKeys::Enter, 0, true);
            Enter();
            break;
        default:
            if (Check(GameMenu.IsOpen() && Keys->Screen.Targets().Num() == 2 && !Run.Flag(TEXT("quit")),
                      TEXT("wait for a separate Quit confirmation")))
                Passed();
            return;
        }
        Next(.14);
        return;
    }
    // A restored run may have a welcome message or a discovery to read.
    if (ProbeStep == 0 && Panel && ProbeMode != TEXT("MouseBoards"))
    {
        if (!Check(++ProbeAttempts < 12, TEXT("opening modal")))
            return;
        Enter();
        ProbeTime = Time + .12;
        return;
    }
    if (ProbeMode.StartsWith(TEXT("Departure")))
    {
        const bool Locked = ProbeMode == TEXT("DepartureLocked");
        const auto Book = Run.Object(TEXT("journal"));
        const int Played = Book->GetIntegerField(TEXT("time"));
        const bool Shown = Film && Screening == EScreening::Rolling;
        const bool Home = !Film && !Panel && Sheet && SheetPage == 2;
        if (!Check(Book->GetBoolField(TEXT("ready")) != Locked, TEXT("original launch conditions")))
            return;
        if (ProbeMode == TEXT("DepartureMouse"))
        {
            switch (ProbeStep)
            {
            case 0:
                if (!Click(TEXT("Text:j")))
                    return;
                break;
            case 1:
                if (!Check(Home, TEXT("open Journey")) || !Click(TEXT("Text:f")))
                    return;
                break;
            case 2:
                if (!Shown || FilmAt < 5.)
                    return;
                if (!Check(Keys->Screen.Cursor() == EMouseCursor::None, TEXT("idle scene hides cursor")))
                    return;
                // A moving pointer brings the controls back.
                Keys->TryPoint({800, 400});
                break;
            case 3:
                if (!Check(Keys->Screen.Cursor() != EMouseCursor::None, TEXT("movement wakes the cursor")) ||
                    !Click(TEXT("SpaceBar")))
                    return;
                break;
            case 4:
                if (!Check(FilmPaused, TEXT("pause the scene")))
                    return;
                Keys->TryClick({1180, 786});
                break;
            case 5:
                if (!Check(QuestPreferences::Value(QuestPreferences::Option::Film) == 0, TEXT("film volume left endpoint")))
                    return;
                Keys->TryClick({1460, 786});
                break;
            case 6:
                if (!Check(QuestPreferences::Value(QuestPreferences::Option::Film) == 100, TEXT("film volume right endpoint")) ||
                    !Click(TEXT("Film"), .5))
                    return;
                ProbeBegin = FilmAt;
                ProbeCursor = Played;
                ProbeLast = Time;
                break;
            case 7:
                if (Time - ProbeLast < 2.5)
                    return;
                if (!Check(FMath::Abs(FilmAt - ProbeBegin) < .1 && Played - ProbeCursor >= 2,
                           TEXT("the scene waits and the clock runs")) ||
                    !Check(QuestPreferences::Value(QuestPreferences::Option::Film) == 50, TEXT("film volume")))
                    return;
                Shot(TEXT("Paused"));
                Next(.3);
                return;
            case 8:
                if (!Click(TEXT("SpaceBar")))
                    return;
                Next(1.);
                return;
            case 9:
                if (!Check(!FilmPaused && FilmAt > ProbeBegin + .4, TEXT("resume the scene")) || !Click(TEXT("Escape")))
                    return;
                Next(1.6);
                return;
            default:
                if (Check(Home, TEXT("skip back to Journey")))
                    Passed();
                return;
            }
            Next(.3);
            return;
        }
        switch (ProbeStep)
        {
        case 0:
            ProbeCursor = Played;
            Key(EKeys::F, 'f');
            Key(EKeys::J, 'j');
            break;
        case 1:
            if (!Check(Home && CanWatchDeparture() != Locked, TEXT("the scene is on offer in Journey")))
                return;
            Shot(TEXT("Journey"));
            break;
        case 2:
            Key(EKeys::F, 'f', true);
            break;
        case 3:
            if (Locked)
            {
                if (Check(Home, TEXT("nothing to watch yet")))
                    Passed();
                return;
            }
            if (!Check(Film && FilmBill && FString(FilmBill->Moment) == TEXT("Departure"), TEXT("opened the scene")))
                return;
            if (!Shown || FilmAt < (ProbeFilm ? 2.5 : 1.25))
                return;
            if (!Check(FilmReel && FilmReel->Rolling() && FilmSound && FilmSound->IsPlaying(), TEXT("picture and sound")))
                return;
            Back();
            Key(EKeys::P, 'p'); // Must not reach the underlying prestige command.
            break;
        case 4:
            if (Film)
                return;
            if (!Check(Home, TEXT("returned to Journey")))
                return;
            Shot(TEXT("Return"));
            break;
        case 5:
            Key(EKeys::F, 'f');
            ProbeCount = 0;
            break;
        case 6:
            if (Film)
            {
                // A picture from each part, up to the answer from far away.
                constexpr double Markers[] = {4., 17., 38., 55., 68., 98., 113., 130.};
                const TCHAR *Labels[] = {TEXT("Home"), TEXT("Loom"), TEXT("Hull"), TEXT("Forge"), TEXT("Helm"), TEXT("Glow"), TEXT("Launch"), TEXT("Signal")};
                static_assert(UE_ARRAY_COUNT(Markers) == UE_ARRAY_COUNT(Labels));
                if (Shown && ProbeCount < int(UE_ARRAY_COUNT(Markers)) && FilmAt >= Markers[ProbeCount])
                {
                    UE_LOG(LogTemp, Display, TEXT("Quest probe Departure %s %.2fs"), Labels[ProbeCount], FilmAt);
                    if (!ProbeFilm)
                        Shot(Labels[ProbeCount]);
                    ++ProbeCount;
                    ProbeBegin = FilmAt;
                }
                return;
            }
            UE_LOG(LogTemp, Display, TEXT("Quest probe Departure ended, game clock +%ds"), Played - ProbeCursor);
            if (!Check(Home && ProbeCount == 8 && Played > ProbeCursor + 100, TEXT("replay, natural end and live clock")))
                return;
            Shot(TEXT("Complete"));
            break;
        case 7:
            Back();
            Key(EKeys::V, 'v');
            break;
        default:
            if (Check(!Film && !Panel && !Sheet, TEXT("Act I remains docked")))
                Passed();
            return;
        }
        Next(.42);
        return;
    }
    if (ProbeMode == TEXT("Panels"))
    {
        switch (ProbeStep)
        {
        case 0:
            Key(EKeys::L, 'l');
            break;
        case 1:
            if (!Check(bool(Loom), TEXT("open Loom")))
                return;
            ProbeCount = Loom->GetIntegerField(TEXT("shuttles"));
            Shot(TEXT("Network"));
            break;
        case 2:
            Key(EKeys::Right, 0, true);
            Key(EKeys::D, 'd', true);
            break;
        case 3:
            if (!Check(Loom && Loom->GetStringField(TEXT("mode")) == TEXT("demolish") &&
                           ProbeCount == Loom->GetIntegerField(TEXT("shuttles")),
                       TEXT("held D cannot confirm")))
                return;
            Shot(TEXT("Demolish"));
            break;
        case 4:
            Enter();
            break;
        case 5:
            if (!Check(Loom && Loom->GetStringField(TEXT("mode")) == TEXT("shuttle") &&
                           ProbeCount == Loom->GetIntegerField(TEXT("shuttles")),
                       TEXT("cancel demolition")))
                return;
            Back();
            Key(EKeys::A, 'a');
            Key(EKeys::Right);
            break;
        case 6:
            if (!Check(bool(Panel), TEXT("late achievements")))
                return;
            Shot(TEXT("Chronicle"));
            break;
        case 7:
            Back();
            Key(EKeys::J, 'j', true);
            break;
        case 8:
            if (!Check(!Panel && Sheet && SheetPage == 2, TEXT("journey")))
                return;
            Shot(TEXT("Journey"));
            break;
        case 9:
            Key(EKeys::Right);
            Key(EKeys::Right);
            break;
        case 10:
            if (!Check(Sheet && SheetPage == 4, TEXT("discovered Deep page")))
                return;
            Shot(TEXT("Cores"));
            break;
        case 11:
            Key(EKeys::Right);
            break;
        case 12:
            if (!Check(Sheet && SheetPage == 0, TEXT("page wraps after the Deep")))
                return;
            Back();
            Key(EKeys::V, 'v');
            break;
        default:
            if (Check(!Panel && !Sheet && Run.Text(TEXT("hero")) == TEXT("Rowan"), TEXT("Act I boundary")))
                Passed();
            return;
        }
        Next(.14);
        return;
    }
    // Buy trials in the Stormglass with clicks until enough boards have been
    // played on. Each one has to take the square under the pointer.
    if (ProbeMode == TEXT("MouseBoards"))
    {
        const FString Kind = Game ? Game->GetStringField(TEXT("kind")) : FString();
        if (!Check(++ProbeAttempts < 900, TEXT("too many clicks")))
            return;
        if (ProbeSeen.Num() >= 4 && !Panel)
        {
            Passed();
            return;
        }
        auto First = [&](std::initializer_list<const TCHAR *> Presses) {
            for (const TCHAR *Press : Presses)
                if (Reach(Press))
                    return;
        };
        static const TSet<FString> Boards = {TEXT("Chess"), TEXT("Go"), TEXT("Gomoku"),
                                             TEXT("Minesweeper"), TEXT("RunicLights"), TEXT("Sudoku")};
        ProbeTime = Time + .3;
        if (Kind == TEXT("Menu"))
        {
            const auto &Offers = Game->GetArrayField(TEXT("offers"));
            const FString Offer = Offers.Num() ? Offers[0]->AsObject()->GetStringField(TEXT("kind")) : FString();
            if (!Offers.Num() || ProbeSeen.Num() >= 4)
                First({TEXT("Escape")});
            else if (Game->GetBoolField(TEXT("detail")))
                First({Boards.Contains(Offer) && !ProbeSeen.Contains(Offer) ? TEXT("Enter") : TEXT("Text:d")});
            else if (!ProbeTarget.IsEmpty() && Game->GetIntegerField(TEXT("index")) == 0)
            {
                ProbeTarget.Reset();
                First({TEXT("Enter")});
            }
            else
            {
                ProbeTarget = TEXT("offer");
                First({TEXT("QuestPick:offers:0,0")});
            }
            return;
        }
        if (Game)
        {
            const TArray<TSharedPtr<FJsonValue>> *Cursor = nullptr;
            FString Outcome;
            Game->TryGetStringField(TEXT("outcome"), Outcome);
            const bool Fresh = Outcome.IsEmpty() && !Game->GetBoolField(TEXT("forfeit")) && !ProbeSeen.Contains(Kind);
            if (!Fresh)
                First({TEXT("Escape"), TEXT("Enter"), TEXT("SpaceBar")}); // The second Escape forfeits.
            else if (ProbeTarget.StartsWith(TEXT("QuestPick:square:")))
            {
                if (!Check(Game->TryGetArrayField(TEXT("cursor"), Cursor) && Cursor->Num() == 2 &&
                               ProbeTarget == FString::Printf(TEXT("QuestPick:square:%d,%d"),
                                                              int((*Cursor)[0]->AsNumber()), int((*Cursor)[1]->AsNumber())),
                           *(Kind + TEXT(" cursor under the pointer"))))
                    return;
                UE_LOG(LogTemp, Display, TEXT("Quest probe MouseBoards %s took a click on %s"), *Kind, *ProbeTarget);
                Shot(*Kind);
                ProbeSeen.Add(Kind);
                ProbeTarget.Reset();
            }
            else
            {
                TArray<FString> Squares;
                for (const auto &Target : Keys->Screen.Targets())
                    if (Target.Press.StartsWith(TEXT("QuestPick:square:")))
                        Squares.Add(Target.Press);
                if (Squares.Num())
                {
                    TArray<FString> Parts;
                    const FString Square = Squares[Squares.Num() / 3];
                    Square.ParseIntoArray(Parts, TEXT(":"));
                    ProbeTarget = FString::Join(TArrayView<FString>(Parts).Left(3), TEXT(":"));
                    Reach(Square);
                }
            }
            return;
        }
        ProbeTarget.Reset();
        if (ProbeSeen.Num() >= 4)
            First({TEXT("Escape"), TEXT("Enter"), TEXT("SpaceBar")});
        else if (Panel)
            First({TEXT("Text:y"), TEXT("Enter"), TEXT("SpaceBar"), TEXT("Escape")});
        else
            First({TEXT("Text:g")});
        return;
    }
    const bool Fly = ProbeMode == TEXT("Skyward");
    if (!Check(Fly || ProbeMode == TEXT("Go"), TEXT("unknown test")))
        return;
    // Accept and launch in the same queue. Physics is sampled on the
    // following frame. Fly by reading the same openings the player sees,
    // measuring the first flap instead of duplicating tuning constants.
    if (Fly && ProbeStep >= 3)
    {
        if (ProbeStep >= 9)
        {
            if (Check(!Game || Game->GetStringField(TEXT("kind")) != TEXT("FlappyBird"),
                      TEXT("return from flight")))
                Passed();
            return;
        }
        if (!Check(Game && Game->GetStringField(TEXT("kind")) == TEXT("FlappyBird"),
                   TEXT("active Skyward board")))
            return;
        const double Height = Game->GetNumberField(TEXT("y"));
        const double Scroll = Game->GetNumberField(TEXT("scroll"));
        const int Score = Game->GetIntegerField(TEXT("score"));
        const bool Forfeit = Game->GetBoolField(TEXT("forfeit"));
        switch (ProbeStep)
        {
        case 3:
            if (!Check(!Game->GetBoolField(TEXT("waiting")) && Scroll == 0 && Run.Flag(TEXT("realtime")),
                       TEXT("buffered launch before first physics step")))
                return;
            ProbeBegin = Height;
            Next(0);
            return;
        case 4:
            if (!Check(Time - ProbeTime < 3., TEXT("first flight arc timeout")))
                return;
            if (Scroll == 0 || Game->GetNumberField(TEXT("velocity")) < 0)
                return;
            ProbeMax = ProbeBegin - Height;
            if (!Check(ProbeMax > 0, TEXT("gained height from first press")))
                return;
            ProbeLast = Scroll;
            Back();
            Shot(TEXT("Paused"));
            Next(.24);
            return;
        case 5:
            if (!Check(Forfeit && Scroll == ProbeLast && FMath::IsNearlyEqual(Height, ProbeBegin - ProbeMax),
                       TEXT("held Escape pauses flight without a second press")))
                return;
            Key(EKeys::SpaceBar, ' ', true);
            ProbeBegin = Time;
            Next(0);
            return;
        case 6: {
            if (!Check(!Forfeit && Time - ProbeBegin < 180., TEXT("resume and fly")))
                return;
            ++ProbeFrames;
            const FString Outcome = Game->GetStringField(TEXT("outcome"));
            if (!Outcome.IsEmpty())
            {
                UE_LOG(
                    LogTemp, Display,
                    TEXT(
                        "Quest probe Skyward %s after %d rolls, %d/%d gates, %d lives, %d frames in %.2fs"),
                    *Outcome, ProbeAttempts, Score, Game->GetIntegerField(TEXT("target")),
                    Game->GetIntegerField(TEXT("lives")), ProbeFrames, Time - ProbeBegin);
                if (!Check(Outcome == TEXT("Win") && Score == Game->GetIntegerField(TEXT("target")),
                           TEXT("flew through every gate")))
                    return;
                Shot(TEXT("Win"));
                Next(.35);
                return;
            }
            if (Score != ProbeCursor)
            {
                if (!ProbeCursor)
                    Shot(TEXT("FirstGate"));
                ProbeCursor = Score;
            }
            double Aim = Game->GetNumberField(TEXT("h")) / 2;
            for (const auto &Pipe : Game->GetArrayField(TEXT("gates")))
            {
                const auto &Gap = Pipe->AsArray();
                if (!Gap[3]->AsBool())
                {
                    Aim = (Gap[1]->AsNumber() + Gap[2]->AsNumber() - 1) * .5;
                    break;
                }
            }
            if (Game->GetBoolField(TEXT("waiting")) || Height >= Aim + ProbeMax * .5)
                Key(EKeys::Up);
            return;
        }
        case 7:
            if (!Check(Game->GetIntegerField(TEXT("closeInMs")) < 0, TEXT("result ready")))
                return;
            Enter();
            Next(2.35);
            return;
        case 8:
            if (!Check(Game->GetIntegerField(TEXT("closeInMs")) == 0, TEXT("flight cooldown finished")))
                return;
            Enter();
            Next(.21);
            return;
        default:
            Check(false, TEXT("unexpected flight step"));
            return;
        }
    }
    const FString Offering = Fly ? TEXT("FlappyBird") : TEXT("Go");
    switch (ProbeStep)
    {
    case 0:
        if (!Check(++ProbeAttempts < 96, TEXT("find trial via Invoke Challenge")))
            return;
        Key(EKeys::G, 'g');
        Enter();
        Key(EKeys::Y, 'y');
        Next(.27);
        return;
    case 1:
        Enter();
        Enter();
        break;
    case 2:
        if (!Check(Game && Game->GetStringField(TEXT("kind")) == TEXT("Menu") &&
                       !Game->GetArrayField(TEXT("offers")).IsEmpty(),
                   TEXT("invitation")))
            return;
        if (Game->GetArrayField(TEXT("offers"))[0]->AsObject()->GetStringField(TEXT("kind")) != Offering)
        {
            Enter();
            Key(EKeys::D, 'd');
            ProbeStep = 0;
            ProbeTime = Time + .04;
            return;
        }
        Enter();
        Enter();
        if (Fly)
        {
            Key(EKeys::SpaceBar, ' ', true);
            Next(0);
            return;
        }
        break;
    case 3:
        if (!Check(Game && Game->GetStringField(TEXT("kind")) == TEXT("Go"), TEXT("Go started")))
            return;
        ProbeCursor = Game->GetArrayField(TEXT("cursor"))[1]->AsNumber();
        Enter();
        ProbeBegin = ProbeLast = Time;
        Next(0);
        return;
    case 4:
        if (!Check(bool(Game), TEXT("Go in progress")))
            return;
        if (Game->GetBoolField(TEXT("ai")))
        {
            ProbeMax = FMath::Max(ProbeMax, Time - ProbeLast);
            ProbeLast = Time;
            ++ProbeCount;
            // Quest now searches in the background. Input during the
            // opponent's turn must not become a move after the reply.
            if (ProbeCount == 1)
            {
                Key(EKeys::Right, 0, true);
                Back();
            }
            if (Run.Waiting())
                ++ProbeFrames;
            return;
        }
        {
            int Stones[3] = {};
            for (const auto &Value : Game->GetArrayField(TEXT("pieces")))
                ++Stones[FMath::Clamp(int(Value->AsNumber()), 0, 2)];
            UE_LOG(LogTemp, Display,
                   TEXT("Quest probe Go played after %d rolls, %d frames during %.3fs opponent turn, %d "
                        "during pending work, longest frame %.1fms, stones %d/%d"),
                   ProbeAttempts, ProbeCount, Time - ProbeBegin, ProbeFrames, 1000 * ProbeMax, Stones[1],
                   Stones[2]);
            UE_LOG(LogTemp, Display,
                   TEXT("Quest probe Go reply at frame %d, %d queued keys, notice %d"),
                   ReviewFrame, Keys->Commands.Num(), int(Game->HasField(TEXT("alert"))));
            if (!Check(Stones[1] == 1 && Stones[2] == 1 && ProbeCount > 0 &&
                           Keys->Commands.IsEmpty() &&
                           Game->GetArrayField(TEXT("cursor"))[1]->AsNumber() == ProbeCursor &&
                           !Game->GetBoolField(TEXT("forfeit")),
                       TEXT("Go ignored input during the opponent turn")))
                return;
        }
        Key(EKeys::Left, 0, true);
        Back();
        Shot(TEXT("ReplyPrompt"));
        break;
    case 5:
        if (Game)
            UE_LOG(LogTemp, Display, TEXT("Quest probe Go after input at frame %d, cursor %.0f, prompt %d"),
                   ReviewFrame, Game->GetArrayField(TEXT("cursor"))[1]->AsNumber(),
                   int(Game->GetBoolField(TEXT("forfeit"))));
        if (!Check(Game && Game->GetBoolField(TEXT("forfeit")) &&
                       Game->GetArrayField(TEXT("cursor"))[1]->AsNumber() == ProbeCursor - 1,
                   TEXT("move and Escape after reply")))
            return;
        break;
    case 6:
        if (!Check(Game && Game->GetBoolField(TEXT("forfeit")) &&
                       Game->GetStringField(TEXT("outcome")).IsEmpty(),
                   TEXT("held Escape only shows prompt")))
            return;
        Key(EKeys::SpaceBar, ' ');
        Shot(TEXT("Reply"));
        break;
    case 7:
        if (!Check(Game && !Game->GetBoolField(TEXT("forfeit")), TEXT("resume")))
            return;
        Back();
        Back();
        break;
    case 8:
        if (!Check(Game && Game->GetStringField(TEXT("outcome")) == TEXT("Loss") &&
                       Game->GetIntegerField(TEXT("closeInMs")) < 0,
                   TEXT("forfeit")))
            return;
        Enter();
        Enter();
        Next(.6);
        return;
    case 9:
        if (!Check(Game && Game->GetIntegerField(TEXT("closeInMs")) > 0, TEXT("cooldown")))
            return;
        Shot(TEXT("Report"));
        Next(2.05);
        return;
    case 10:
        Enter();
        break;
    default:
        if (Check(!Game || Game->GetStringField(TEXT("kind")) != TEXT("Go"), TEXT("result closed")))
            Passed();
        return;
    }
    Next();
}
#endif

#if WITH_EDITOR
// Only numeric rehearsals share a process. Reload the map so each pass
// gets a fresh world, HUD, pose and playback clock.
bool AMeadowHUD::StartAudit(FString &TakeName)
{
    TArray<FString> Names;
    TakeName.ParseIntoArray(Names, TEXT("+"), false);
    AuditIndex = FCString::Atoi(GetWorld()->URL.GetOption(TEXT("QuestReviewIndex="), TEXT("0")));
    const bool ArmStudy = FParse::Param(FCommandLine::Get(), TEXT("QuestArms"));
    const bool Strokes = Studying && Forms && !ArmStudy && FParse::Param(FCommandLine::Get(), TEXT("QuestStrikeAudit")) &&
                         FParse::Param(FCommandLine::Get(), TEXT("QuestMotionAudit"));
    const bool Fittings = Studying && ArmStudy && FParse::Param(FCommandLine::Get(), TEXT("QuestArmAudit"));
    const bool Routes = AnimatedReview && !Studying && FParse::Param(FCommandLine::Get(), TEXT("QuestRouteAudit"));
    if (!Names.IsValidIndex(AuditIndex) || Names[AuditIndex].IsEmpty() || (!Fittings && !Strokes && !Routes) ||
        (Strokes && Names.Num() != 4) || FParse::Param(FCommandLine::Get(), TEXT("QuestClip")))
    {
        UE_LOG(LogTemp, Error, TEXT("Invalid Quest review batch"));
        FPlatformMisc::RequestExitWithStatus(false, 1);
        return false;
    }
    TakeName = Names[AuditIndex];
    MoreAudits = AuditIndex + 1 < Names.Num();
    UE_LOG(LogTemp, Display, TEXT("Quest audit start %d %s"), AuditIndex, *TakeName);
    return true;
}
#endif

void AMeadowHUD::FinishAudit()
{
#if WITH_EDITOR
    if (AuditIndex != INDEX_NONE)
        UE_LOG(LogTemp, Display, TEXT("Quest audit end %d %s"), AuditIndex, *Sequence);
    if (MoreAudits)
    {
        SetActorTickEnabled(false);
        UGameplayStatics::OpenLevel(this, GetWorld()->GetOutermost()->GetFName(), true,
                                    FString::Printf(TEXT("QuestReviewIndex=%d"), AuditIndex + 1));
        return;
    }
#endif
    FPlatformMisc::RequestExit(false);
}

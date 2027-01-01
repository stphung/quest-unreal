#pragma once

// Opt-in review of the final visible LOD and the procedural fittings. These
// meshes have no matching physics bodies. Keep this out of gameplay and cooks.
#include "ArmStudy.h"
#include "Async/ParallelFor.h"
#include "Cloak.h"
#include "MeadowMesh.h"
#include "Components/SkinnedMeshComponent.h"
#include "Engine/SkinnedAsset.h"
#include "Math/GenericOctree.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkinWeightVertexBuffer.h"

namespace ClearanceStudy
{
// A corner moves at most this far between tests in the wearer's frame.
// Two moving parts can close up to twice that far. This is a sampling
// limit, not a guarantee about the actual pose between game ticks.
constexpr double Step = .25;
constexpr double Contact = .01; // cm. Shared endpoints and grazing touches are allowed.

struct Triangle
{
    FVector P[3];

    FBox Box() const { return FBox(P, 3); }

    double Travel(const Triangle &Other) const
    {
        return FMath::Max3(FVector::Dist(P[0], Other.P[0]), FVector::Dist(P[1], Other.P[1]), FVector::Dist(P[2], Other.P[2]));
    }

    Triangle To(const Triangle &Other, double T) const
    {
        return {{FMath::Lerp(P[0], Other.P[0], T), FMath::Lerp(P[1], Other.P[1], T), FMath::Lerp(P[2], Other.P[2], T)}};
    }
};

// All corners interpolate linearly. The interpolated centre of a triangle's
// two endpoint boxes, padded by their larger half-extents, therefore bounds
// every intermediate triangle, even when a different corner is outermost.
struct Motion
{
    FVector From, To, Extent;
    int Steps;

    Motion(const FBox &A, const FBox &B, double Travel)
        : From(A.GetCenter()), To(B.GetCenter()), Extent(A.GetExtent().ComponentMax(B.GetExtent())),
          Steps(FMath::Max(1, FMath::CeilToInt(Travel / Step)))
    {
    }

    // Work in the other box's frame. Clip from both ends and round outwards
    // on the original sample grid. Never restart the grid at first contact.
    bool Window(const Motion &Other, int Count, int &Low, int &High, double &Probe) const
    {
        const FVector Start = From - Other.From, End = To - Other.To;
        const FVector Half = Extent + Other.Extent + FVector(UE_KINDA_SMALL_NUMBER);
        const FBox Box(-Half, Half);
        FVector Hit, Normal;
        float Enter, Leave;
        if (!FMath::LineExtentBoxIntersection(Box, Start, End, FVector::ZeroVector, Hit, Normal, Enter) ||
            !FMath::LineExtentBoxIntersection(Box, End, Start, FVector::ZeroVector, Hit, Normal, Leave))
            return false;
        const double Exit = 1. - double(Leave);
        Low = FMath::Max(1, FMath::FloorToInt(double(Enter) * Count));
        High = FMath::Min(Count, FMath::CeilToInt(Exit * Count));
        // Thin surfaces can meet and part entirely within a single grid
        // step. Also test the centre of that short overlap, even on slow
        // frames. The box is only a bound, so still require a piercing.
        if (Exit > Enter && (Exit - Enter) * Count < 1.)
            Probe = (Enter + Exit) * .5;
        return Low <= High;
    }
};

struct Finding
{
    double First = 2., Worst = 0., Depth = 0.;
    FVector At = FVector::ZeroVector;
    int Steps = 1, PeakSteps = 0;

    void Edges(const Triangle &Edge, const Triangle &Face, double Time)
    {
        const FVector Plane = (Face.P[1] - Face.P[0]) ^ (Face.P[2] - Face.P[0]);
        const auto Side = [&](int I) { return (Edge.P[I] - Face.P[0]) | Plane; };
        const double Distance[] = {Side(0), Side(1), Side(2)};
        for (int I = 0; I < 3; ++I)
        {
            if (Distance[I] * Distance[(I + 1) % 3] > 0.)
                continue;
            const FVector A = Edge.P[I], B = Edge.P[(I + 1) % 3];
            FVector Hit, Normal;
            if (!FMath::SegmentTriangleIntersection(A, B, Face.P[0], Face.P[1], Face.P[2], Hit, Normal))
                continue;
            // Distance along the face normal to the nearer end of the
            // crossing edge. This measures a local crossing, not volume
            // overlap or the translation needed to separate two bodies.
            const double Through = FMath::Min(FMath::Abs((A - Hit) | Normal), FMath::Abs((B - Hit) | Normal));
            if (Through <= Contact)
                continue;
            First = FMath::Min(First, Time);
            if (Through > Depth)
            {
                Depth = Through;
                Worst = Time;
                At = Hit;
            }
        }
    }

    // Only visit swept box overlaps. Split faster motion more finely and
    // test both edge directions, including when a whole corner goes through
    // a larger face. The last frame of the previous interval was tested then.
    void Between(const Triangle &A0, const Triangle &A1, const Motion &APath,
                 const Triangle &B0, const Triangle &B1, const Motion &BPath)
    {
        const int Count = FMath::Max(APath.Steps, BPath.Steps);
        Steps = FMath::Max(Steps, Count);
        int Low = 1, High = Count;
        double Probe = 0.;
        if ((Count > 1 || APath.From != APath.To || BPath.From != BPath.To) &&
            !APath.Window(BPath, Count, Low, High, Probe))
            return;
        const auto Sample = [&](double T) {
            const Triangle A = A0.To(A1, T), B = B0.To(B1, T);
            if (A.Box().Intersect(B.Box()))
            {
                const double Before = Depth;
                Edges(A, B, T);
                Edges(B, A, T);
                if (Depth > Before)
                    PeakSteps = Count;
            }
        };
        for (int I = Low; I <= High; ++I)
            Sample(double(I) / Count);
        if (Probe > 0.)
            Sample(Probe);
    }
};

struct Entry
{
    FBoxCenterAndExtent Bounds;
    int Index;
    Motion Path;
};

struct IndexRules
{
    enum { MaxElementsPerLeaf = 16, MaxNodeDepth = 8 };
    using ElementAllocator = FDefaultAllocator;
    static const FBoxCenterAndExtent &GetBoundingBox(const Entry &E) { return E.Bounds; }
    static void SetElementId(const Entry &, FOctreeElementId2) {}
};

struct Surface
{
    TArray<Triangle> Faces;
    FBox Bounds = FBox(ForceInit);

    void Add(const FVector &A, const FVector &B, const FVector &C)
    {
        Faces.Add(Triangle{{A, B, C}});
        Bounds += A;
        Bounds += B;
        Bounds += C;
    }

    void Read(UProceduralMeshComponent *Part, const FTransform &Chest, int Limit = MAX_int32)
    {
        if (!Part || !Part->IsVisible() || Part->bHiddenInGame)
            return;
        const FProcMeshSection *Section = Part->GetProcMeshSection(0);
        if (!Section || !Section->bSectionVisible)
            return;
        const auto &Index = Section->ProcIndexBuffer;
        const FTransform Relative = Part->GetComponentTransform().GetRelativeTransform(Chest);
        TArray<FVector> Points;
        const int Count = FMath::Min(Limit, Section->ProcVertexBuffer.Num());
        Points.Reserve(Count);
        for (int I = 0; I < Count; ++I)
            Points.Add(Relative.TransformPosition(Section->ProcVertexBuffer[I].Position));
        Faces.Reserve(Index.Num() / 3);
        for (int I = 0; I + 2 < Index.Num(); I += 3)
            if (FMath::Max3(Index[I], Index[I + 1], Index[I + 2]) < uint32(Count))
                Add(Points[Index[I]], Points[Index[I + 1]], Points[Index[I + 2]]);
    }

    // HeroHead follows the mannequin. Its Locks and Pins sections are hidden
    // under closed helmets. The old hair bones belong to the hidden driver.
    void Locks(USkinnedMeshComponent *Head, int Level, const FTransform &Chest)
    {
        const auto *Asset = Head->GetSkinnedAsset();
        const auto *Resource = Asset ? Asset->GetResourceForRendering() : nullptr;
        if (!Resource || !Resource->LODRenderData.IsValidIndex(Level))
            return;
        const int Hair = Head->GetMaterialIndex(TEXT("Locks")), Pins = Head->GetMaterialIndex(TEXT("Pins"));
        const auto &LOD = Resource->LODRenderData[Level];
        auto *Weights = Head->GetSkinWeightBuffer(Level);
        const auto *Index = LOD.MultiSizeIndexContainer.GetIndexBuffer();
        if (!Weights || !Index || Hair == INDEX_NONE)
            return;
        const FTransform Relative = Head->GetComponentTransform().GetRelativeTransform(Chest);
        TArray<FVector> Points;
        for (const auto &Section : LOD.RenderSections)
        {
            const int Slot = Section.MaterialIndex;
            if ((Slot != Hair && Slot != Pins) || !Section.IsValid() || !Head->IsMaterialSectionShown(Slot, Level))
                continue;
            Points.SetNumUninitialized(Section.NumVertices);
            for (uint32 I = 0; I < Section.NumVertices; ++I)
            {
                const FVector P(USkinnedMeshComponent::GetSkinnedVertexPosition(Head, Section.BaseVertexIndex + I, LOD, *Weights));
                Points[I] = Relative.TransformPosition(P);
            }
            const auto Point = [&](uint32 I) { return Points[Index->Get(I) - Section.BaseVertexIndex]; };
            for (uint32 I = Section.BaseIndex; I < Section.BaseIndex + Section.NumTriangles * 3; I += 3)
                Add(Point(I), Point(I + 1), Point(I + 2));
        }
    }
};

inline Finding Compare(const Surface &A0, const Surface &A1, const Surface &B0, const Surface &B1)
{
    Finding Result;
    const FBox A = A0.Bounds + A1.Bounds, B = B0.Bounds + B1.Bounds;
    if (!A.Intersect(B))
        return Result;
    TOctree2<Entry, IndexRules> Tree(B.GetCenter(), B.GetExtent().GetMax() + 1.);
    for (int I = 0; I < B1.Faces.Num(); ++I)
    {
        const FBox From = B0.Faces[I].Box(), To = B1.Faces[I].Box(), Box = From + To;
        if (A.Intersect(Box))
            Tree.AddElement(Entry{FBoxCenterAndExtent(Box), I, Motion(From, To, B0.Faces[I].Travel(B1.Faces[I]))});
    }
    // Workers only read the captured faces and finished tree. Reduce in
    // mesh order so equal-depth contacts choose the same point every run.
    constexpr int Batch = 128;
    TArray<Finding> Results;
    Results.SetNum(FMath::DivideAndRoundUp(A1.Faces.Num(), Batch));
    ParallelFor(Results.Num(), [&](int Chunk) {
        Finding Local;
        const int Last = FMath::Min((Chunk + 1) * Batch, A1.Faces.Num());
        for (int I = Chunk * Batch; I < Last; ++I)
        {
            const FBox From = A0.Faces[I].Box(), To = A1.Faces[I].Box(), Box = From + To;
            if (!B.Intersect(Box))
                continue;
            const Motion Path(From, To, A0.Faces[I].Travel(A1.Faces[I]));
            Tree.FindElementsWithBoundsTest(FBoxCenterAndExtent(Box), [&](const Entry &E) {
                Local.Between(A0.Faces[I], A1.Faces[I], Path, B0.Faces[E.Index], B1.Faces[E.Index], E.Path);
            });
        }
        Results[Chunk] = Local;
    }, EParallelForFlags::Unbalanced);
    for (const Finding &Local : Results)
    {
        const double First = FMath::Min(Result.First, Local.First);
        const int Steps = FMath::Max(Result.Steps, Local.Steps);
        if (Local.Depth > Result.Depth)
            Result = Local;
        Result.First = First;
        Result.Steps = Steps;
    }
    return Result;
}

// Calibrate the same broad and narrow phases as the equipped mesh checks.
inline bool Trial()
{
    // Full swept bounds overlap in both cases. Opposite motions actually
    // meet on samples 19 to 21. The second pair stays one centimetre apart.
    const auto Box = [](double X) { return FBox(FVector(X, 0., 0.) - FVector(.25), FVector(X, 0., 0.) + FVector(.25)); };
    const Motion Moving(Box(-5.), Box(5.), 10.), Returning(Box(5.), Box(-5.), 10.), Ahead(Box(-4.), Box(6.), 10.);
    int Low, High;
    double Probe = 0.;
    if (!Moving.Window(Returning, 40, Low, High, Probe) || Low > 19 || High < 21 || Low < 17 || High > 23 ||
        Moving.Window(Ahead, 40, Low, High, Probe))
        return false;
    const auto Corner = [](double X, double Y) {
        Surface S;
        S.Add({X, Y, -1.}, {X, Y, 1.}, {X, Y + .5, 0.});
        return S;
    };
    Surface Sheet, Touch;
    Sheet.Add({-2., -2., 0.}, {2., -2., 0.}, {-2., 2., 0.});
    Touch.Add({-1., -1., 0.}, {-1., -1., 1.}, {0., -1., 1.});
    const Surface Left = Corner(-5., -1.), Right = Corner(5., -1.);
    const Finding Forward = Compare(Left, Right, Sheet, Sheet);
    const Finding Reverse = Compare(Sheet, Sheet, Right, Left);
    // A 0.06 cm fold passes through the sheet between consecutive samples
    // on the 0.25 cm grid. Reverse twice, including a single-step interval.
    // Moving 0.01 cm outside the diagonal keeps the boxes overlapping.
    const auto Fold = [](double Z, double X) {
        Surface S;
        S.Add({X, -1., Z + .03}, {X + .1, -1., Z - .03}, {X, -.9, Z - .03});
        return S;
    };
    const double Stops[] = {-1.125, 2.875, -.125, .125};
    for (int I = 1; I < 4; ++I)
    {
        const double A = Stops[I - 1], B = Stops[I];
        const Surface Start = Fold(A, -1.), Finish = Fold(B, -1.);
        const Finding Pierce = Compare(Start, Finish, Sheet, Sheet);
        if (Compare(Start, Start, Sheet, Sheet).Depth || Compare(Finish, Finish, Sheet, Sheet).Depth ||
            Compare(Fold(A, 1.01), Fold(B, 1.01), Sheet, Sheet).Depth ||
            Pierce.PeakSteps != FMath::CeilToInt(FMath::Abs(B - A) / Step) ||
            !FMath::IsNearlyEqual(Pierce.Depth, .03, .0001) ||
            !FMath::IsNearlyEqual(Pierce.Worst, A / (A - B), .0001))
            return false;
    }
    return Forward.First > 0. && Forward.First < 1. && Forward.Depth > .99 &&
           Reverse.First > 0. && Reverse.First < 1. && Reverse.Depth > .99 &&
           !Compare(Left, Left, Sheet, Sheet).Depth && !Compare(Right, Right, Sheet, Sheet).Depth &&
           !Compare(Corner(.5, -.49), Corner(1., -.49), Sheet, Sheet).Depth &&
           !Compare(Touch, Touch, Sheet, Sheet).Depth;
}

struct Frame
{
    int Number = -1, Restarts = 0, Level = INDEX_NONE;
    double Clock = 0.;
    TWeakObjectPtr<USkinnedMeshComponent> Rig;
    Meadow::Outfit Worn;
    Surface Hair, Cape, Weapon, Helmet, Bracer, Cuff, Shoulder, FarShoulder;
};

struct Study
{
    Frame Last;

    void Trace(int Number, double Clock, int Restarts, const Meadow::Outfit &Gear, float Stowed,
               USkinnedMeshComponent *Rig, UProceduralMeshComponent *Cape, UProceduralMeshComponent *Weapon,
               UProceduralMeshComponent *Helmet, UProceduralMeshComponent *Bracer, UProceduralMeshComponent *Cuff,
               UProceduralMeshComponent *Shoulder, UProceduralMeshComponent *FarShoulder)
    {
        if (Last.Number < 0)
        {
            if (!Trial())
            {
                UE_LOG(LogTemp, Error, TEXT("Quest clearance failed its crossing and near-miss controls"));
            }
            else
            {
                UE_LOG(LogTemp, Display, TEXT("Quest clearance controls passed, visible heads, window probe, corner step %.3f cm, contact %.3f cm"), Step, Contact);
            }
        }
        // The exercise freezes the world clock, advancing only the hands.
        static const bool Arms = FParse::Param(FCommandLine::Get(), TEXT("QuestArms"));
        Frame Now;
        Now.Number = Number;
        Now.Clock = Arms ? double(Number) / Meadow::ArmStudy::Rate : Clock;
        Now.Restarts = Restarts;
        if (!Rig || !Rig->IsVisible() || Rig->bHiddenInGame || !Rig->LeaderPoseComponent.IsValid())
        {
            UE_LOG(LogTemp, Error, TEXT("Quest clearance lost the visible head or its leader"));
            return;
        }
        Now.Rig = Rig;
        Now.Level = Rig->GetPredictedLODLevel();
        Now.Worn = Gear;
        FTransform Chest = Cape->GetComponentTransform();
        Chest.SetScale3D(FVector::OneVector);
        const bool Aspen = Gear.Body == Meadow::Figure::Aspen;
        Now.Hair.Locks(Rig, Now.Level, Chest);
        // The trailing scarf ribbons follow the main panel. Keep separate
        // scarf contacts (#53) out of the cape test.
        Now.Cape.Read(Cape, Chest, Meadow::CapePattern::Columns * Meadow::CapePattern::Rows);
        Now.Weapon.Read(Weapon, Chest);
        if (Gear.Helmet.Worn())
        {
            Now.Helmet.Read(Helmet, Chest);
            Now.Bracer.Read(Bracer, Chest);
            Now.Cuff.Read(Cuff, Chest);
            Now.Shoulder.Read(Shoulder, Chest);
            Now.FarShoulder.Read(FarShoulder, Chest);
        }
        const double Elapsed = Now.Clock - Last.Clock;
        const bool Continuous = Last.Rig.Get() == Rig && Last.Level == Now.Level && Last.Number + 1 == Number &&
                                Last.Worn == Gear && Last.Restarts == Restarts && Elapsed > 0. &&
                                Elapsed <= Cloth::Fabric::Hitch;
        UE_LOG(LogTemp, Display, TEXT("Quest fit frame %d %s %.6f %d %.4f %d %d %d %d %d %d %d %d"),
               Number, Aspen ? TEXT("Aspen") : TEXT("Rowan"), Now.Clock, int(Continuous), Stowed,
               Now.Hair.Faces.Num(), Now.Cape.Faces.Num(), Now.Weapon.Faces.Num(), Now.Helmet.Faces.Num(),
               Now.Bracer.Faces.Num(), Now.Cuff.Faces.Num(), Now.Shoulder.Faces.Num(), Now.FarShoulder.Faces.Num());
        const auto Check = [&](const TCHAR *Pair, const Surface &A0, const Surface &A1, const Surface &B0, const Surface &B1) {
            if (A1.Faces.IsEmpty() || B1.Faces.IsEmpty())
                return;
            const bool Sweep = Continuous && A0.Faces.Num() == A1.Faces.Num() && B0.Faces.Num() == B1.Faces.Num();
            const Finding Hit = Compare(Sweep ? A0 : A1, A1, Sweep ? B0 : B1, B1);
            UE_LOG(LogTemp, Display, TEXT("Quest fit pair %d %s %d %d %.6f %.6f %.5f %.3f %.3f %.3f %d"),
                   Number, Pair, int(Sweep), Hit.Steps, Hit.First, Hit.Worst, Hit.Depth, Hit.At.X, Hit.At.Y, Hit.At.Z,
                   Hit.PeakSteps);
        };
        Check(TEXT("hair-cape"), Last.Hair, Now.Hair, Last.Cape, Now.Cape);
        Check(TEXT("hair-weapon"), Last.Hair, Now.Hair, Last.Weapon, Now.Weapon);
        Check(TEXT("cape-weapon"), Last.Cape, Now.Cape, Last.Weapon, Now.Weapon);
        Check(TEXT("bracer-helmet"), Last.Bracer, Now.Bracer, Last.Helmet, Now.Helmet);
        Check(TEXT("cuff-helmet"), Last.Cuff, Now.Cuff, Last.Helmet, Now.Helmet);
        Check(TEXT("shoulder-helmet"), Last.Shoulder, Now.Shoulder, Last.Helmet, Now.Helmet);
        Check(TEXT("farshoulder-helmet"), Last.FarShoulder, Now.FarShoulder, Last.Helmet, Now.Helmet);
        Last = MoveTemp(Now);
    }
};
} // namespace ClearanceStudy

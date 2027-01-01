#pragma once

#include "MeadowMesh.h"
#include "ProceduralMeshComponent.h"

// Only used in the strike audit. Two parts can overlap along the shaft but
// pass on either side of it. Test the surfaces after the harness has bent them.
namespace Meadow::GripStudy
{
struct Face
{
    FVector P[3];
    FBox Bounds;

    bool Cuts(const Face &Other) const
    {
        FVector Hit, Normal;
        for (int Edge = 0; Edge < 3; ++Edge)
            if (FMath::SegmentTriangleIntersection(P[Edge], P[(Edge + 1) % 3], Other.P[0], Other.P[1], Other.P[2], Hit, Normal))
                return true;
        return false;
    }
};

struct Surface
{
    FBox Bounds{ForceInit};
    TArray<Face> Faces;

    Surface() = default;
    void Add(FVector A, FVector B, FVector C)
    {
        Face &F = Faces.Add_GetRef(Face{{A, B, C}, FBox(ForceInit)});
        for (const FVector &P : F.P)
            F.Bounds += P;
        Bounds += F.Bounds;
    }

    Surface(UProceduralMeshComponent *Part, const FTransform &Blade, bool Pommel = false)
    {
        const FTransform ToBlade = Part->GetComponentTransform().GetRelativeTransform(Blade);
        for (int Section = 0; Section < Part->GetNumSections(); ++Section)
        {
            const auto *Mesh = Part->GetProcMeshSection(Section);
            if (!Mesh || !Mesh->bSectionVisible)
                continue;
            TArray<FVector> Points;
            Points.Reserve(Mesh->ProcVertexBuffer.Num());
            for (const auto &V : Mesh->ProcVertexBuffer)
                Points.Add(ToBlade.TransformPosition(V.Position));
            const auto &Indices = Mesh->ProcIndexBuffer;
            for (int I = 0; I + 2 < Indices.Num(); I += 3)
            {
                const FVector &A = Points[Indices[I]], &B = Points[Indices[I + 1]], &C = Points[Indices[I + 2]];
                // Skip the long shaft triangles, which go through the closed hand.
                if (Pommel && FMath::Max3(A.Z, B.Z, C.Z) > GreatswordLip + .01)
                    continue;
                Add(A, B, C);
            }
        }
    }

    bool Touches(const Surface &Other) const
    {
        if (!Bounds.Intersect(Other.Bounds))
            return false;
        TArray<const Face *> Near;
        for (const Face &B : Other.Faces)
            if (B.Bounds.Intersect(Bounds))
                Near.Add(&B);
        for (const Face &A : Faces)
            if (A.Bounds.Intersect(Other.Bounds))
                for (const Face *B : Near)
                    if (A.Bounds.Intersect(B->Bounds) && (A.Cuts(*B) || B->Cuts(A)))
                        return true;
        return false;
    }
};

inline void Trace(const FString &Name, int Frame, UProceduralMeshComponent *Sword, UProceduralMeshComponent *Front,
                  UProceduralMeshComponent *Rear, UProceduralMeshComponent *FrontCuff, UProceduralMeshComponent *RearCuff)
{
    const auto &Blade = Sword->GetComponentTransform();
    const Surface Pommel(Sword, Blade, true), A(Front, Blade), B(Rear, Blade), C(FrontCuff, Blade), D(RearCuff, Blade);
    const bool Complete = Pommel.Bounds.IsValid && A.Bounds.IsValid && B.Bounds.IsValid && C.Bounds.IsValid && D.Bounds.IsValid;
    UE_LOG(LogTemp, Display, TEXT("Quest grip fit %s %d %d %.3f %.3f %d %d %d %d %d %d %d %d"),
           *Name, Frame, int(Complete), A.Bounds.Min.Z - B.Bounds.Max.Z, B.Bounds.Min.Z - Pommel.Bounds.Max.Z,
           int(A.Touches(B)), int(B.Touches(Pommel)), int(D.Touches(Pommel)), int(C.Touches(Pommel)),
           int(A.Touches(D)), int(B.Touches(C)), int(A.Touches(C)), int(B.Touches(D)));
}
} // namespace Meadow::GripStudy

#include "Tunic.h"
#include "Components/PoseableMeshComponent.h"

namespace Meadow
{
namespace
{
using HemGrid = Cloth::SplitHem;
constexpr int Columns = Tunic::Width, Rows = Tunic::Height, Panel = Columns * Rows;
constexpr int Skip = (Columns - 1) / (HemGrid::Across - 1), Step = (Rows - 1) / (HemGrid::Rows - 1);
static_assert(Skip * (HemGrid::Across - 1) == Columns - 1 && Step * (HemGrid::Rows - 1) == Rows - 1);
const FVector Pivot(0, 0, 116);

Cloth::Vec Centimeters(const FVector &P)
{
    return {float(P.X), float(P.Y), float(P.Z)};
}

FVector SurfaceNormal(const TArray<FVector> &Mesh, int K)
{
    const int I = K % Columns;
    const auto Across = Mesh[I + 1 < Columns ? K + 1 : K] - Mesh[I ? K - 1 : K];
    const auto Down = Mesh[K + Columns < Panel ? K + Columns : K] - Mesh[K >= Columns ? K - Columns : K];
    return (Across ^ Down).GetSafeNormal(1.e-12, FVector::RightVector);
}

// Interpolate displacements, preserving the fine folds already in the cut.
template <int Span, int Count, typename Read>
FVector Smooth(int Index, Read Sample)
{
    const int I = Index / Span;
    if (Index % Span == 0)
        return Sample(I);
    const FVector A = Sample(I), B = Sample(I + 1);
    const FVector Start = I ? (B - Sample(I - 1)) * .5 : B - A;
    const FVector End = I + 2 < Count ? (Sample(I + 2) - A) * .5 : B - A;
    return FMath::CubicInterp(A, Start, B, End, double(Index % Span) / Span);
}
} // namespace

Tunic::Allowance::Allowance(const Tunic *Coat, UProceduralMeshComponent *Chest, UProceduralMeshComponent *Legs)
{
    if (!Coat)
        return;
    // Measure over the folded leather at the belt and the back pleats at
    // their fullest. Only the game-thread samples move. The guards put
    // back their exact depths before the first pose or mesh update.
    for (auto &V : Chest->GetProcMeshSection(0)->ProcVertexBuffer)
        if (V.Position.Y < -11. && V.Position.Z < 157.)
            Depths.Emplace(V.Position.Y, V.Position.Y - 4.15);
    for (auto &V : Legs->GetProcMeshSection(0)->ProcVertexBuffer)
        if (V.Position.Y < -16.)
            Depths.Emplace(V.Position.Y, V.Position.Y - 1.8);
}

void Tunic::Tack(int Vertex, double Column, double Down, Detail Kind)
{
    const double Row = (Rows - 1) * Down;
    const int I = FMath::Min(Columns - 2, int(Column)), J = FMath::Min(Rows - 2, int(Row));
    Trim.SetNum(Vertex - Panel + 1);
    Trim.Last() = {J * Columns + I, float(Column - I), float(Row - J)};
    // Sample one normal through the middle of the braid, or one per
    // course down each rolled edge. All points in that turn move together.
    if (Kind == Detail::Welt)
        Trim.Last().Guide = (Rows - 3) * Columns + int(Column);
    if (Kind == Detail::Facing)
    {
        Trim.Last().Guide = FMath::RoundToInt(Row) * Columns + int(Column);
        Trim.Last().Rolled = true;
    }
}

void Tunic::HangBelt(TConstArrayView<FVector> Fitting)
{
    Hem.Belt.Clear(102, 165);
    for (const FVector &P : Fitting)
        Hem.Belt.Mark(Hem.OnBelt(Centimeters(P)));
    Hem.Belt.Finish();
}

void Tunic::Tailor(UProceduralMeshComponent *Part, UProceduralMeshComponent *Weapon, FVector Shaft)
{
    // Measure the end of the fitted handle along the actual shaft. No
    // assumptions about the length of a dagger, greatsword or lance.
    Shaft.Normalize();
    double End = 0;
    for (const auto &V : Weapon->GetProcMeshSection(0)->ProcVertexBuffer)
        End = FMath::Min(End, V.Position | Shaft);
    Pommel = Shaft * (End + 5.);
    Crossguard = Shaft * 19.; // The ferrule above the grip in Blade.

    const auto &Vertices = Part->GetProcMeshSection(0)->ProcVertexBuffer;
    Pattern.Reserve(Vertices.Num());
    for (const auto &V : Vertices)
        Pattern.Add(V.Position);
    Points = Pattern;
    Normals.SetNum(Vertices.Num());
    Tangents.SetNum(Vertices.Num());

    // Patch duplicates corners at material changes. Share the original
    // binding so there are no cracks where the dyes meet.
    Trim.SetNum(Vertices.Num() - Panel);
    TMap<FVector, int> Attached;
    Attached.Reserve(Vertices.Num());
    for (int I = 0; I < Vertices.Num(); ++I)
    {
        if (I < Panel || Trim[I - Panel].First >= 0)
        {
            Attached.Add(Pattern[I], I);
            continue;
        }
        const int Same = Attached.FindChecked(Pattern[I]);
        Trim[I - Panel] = Same < Panel ? Binding{Same} : Trim[Same - Panel];
    }

    HemGrid::Grid Grid;
    for (int J = 0; J < HemGrid::Rows; ++J)
        for (int I = 0; I < HemGrid::Across; ++I)
            Grid[HemGrid::At(I, J)] = Centimeters(Pattern[J * Step * Columns + I * Skip] - Pivot);
    Hem.Sew(Grid);
}

void Tunic::Drape(UProceduralMeshComponent *Part, UProceduralMeshComponent *Chest, UProceduralMeshComponent *Weapon,
                  UPoseableMeshComponent *Rig, double Time, int Scene, const Cloth::Air &Wind)
{
    const FTransform &Hips = Part->GetComponentTransform();
    const auto Joint = [&](const TCHAR *Name) {
        const FVector World = Rig->GetBoneLocationByName(Name, EBoneSpaces::WorldSpace);
        return Centimeters(Hips.InverseTransformPosition(World) - Pivot);
    };
    const Cloth::Frame Home{Centimeters(Hips.TransformPosition(Pivot)), Centimeters(Hips.GetUnitAxis(EAxis::X)),
                            Centimeters(Hips.GetUnitAxis(EAxis::Y)), Centimeters(Hips.GetUnitAxis(EAxis::Z))};
    const auto Hilt = [&](FVector P) {
        const FVector World = Weapon->GetComponentTransform().TransformPosition(P);
        return Centimeters(Hips.InverseTransformPosition(World) - Pivot);
    };
    const Cloth::Stride Pose{Home, Joint(TEXT("GuardForearm")), Joint(TEXT("GuardGrip")),
                             Hilt(Pommel),
                             {Joint(TEXT("LeadThigh")), Joint(TEXT("RearThigh"))},
                             {Joint(TEXT("LeadCalf")), Joint(TEXT("RearCalf"))},
                             Hilt(Crossguard), Hilt(FVector::ZeroVector), Joint(TEXT("Forearm")), Joint(TEXT("Grip"))};
    if (Hem.Follow(Time, Scene, Pose, Wind))
        Draw(Part, Hips.GetRelativeTransform(Chest->GetComponentTransform()));
}

// A sharply lifted corner can lengthen a short thread between two samples.
// Ease that excess across its neighbours, in both directions. Leave the
// pressed folds alone and keep the top rows exactly on their attachments.
void Tunic::KeepLength()
{
    auto Crease = [&](int A, int B) {
        const auto D = HemGrid::Unfold(Centimeters(Points[B] - Points[A]), Centimeters(Pattern[B] - Pattern[A]),
                                      float(Pattern[B].X));
        const FVector Shift(D.X, D.Y, D.Z);
        Points[A] -= Shift;
        Points[B] += Shift;
    };
    auto Thread = [&](int A, int B, double Allowance) {
        const FVector D = Points[B] - Points[A];
        const double Length2 = D.SizeSquared();
        const double Limit2 = FVector::DistSquared(Pattern[A], Pattern[B]) * Allowance;
        if (Length2 <= Limit2)
            return;
        const bool Held = A < (Step + 1) * Columns;
        const FVector Shift = D * ((1. - FMath::Sqrt(Limit2 / Length2)) * (Held ? 1. : .5));
        if (!Held)
            Points[A] += Shift;
        Points[B] -= Shift;
    };
    for (int Pass = 0; Pass < 8; ++Pass)
    {
        // The guard and the pommel can pinch the side below the seam.
        // Open a collapsed weave along both threads and both diagonals
        // before taking up any excess length in the last two sweeps.
        if (Pass < 6)
        {
            for (int J = Rows - 1; J >= Step * HemGrid::Seam; --J)
                for (int I = Columns / 2 + 2; I < Columns; ++I)
                {
                    const int B = J * Columns + I, A = B - 2 * Columns;
                    if (Pattern[B].X > -9.)
                        continue;
                    Crease(B - 2, B);
                    Crease(A, B);
                    Crease(A - 2, B);
                    Crease(A, B - 2);
                }
        }
        // In the last sweeps, share only the remaining peaks
        // with their neighbours, especially where the front opens.
        const double Allowance = FMath::Square(Pass < 4 ? 1.015 : 1.045);
        const bool Up = Pass % 2 == 0;
        for (int Y = Step + 1; Y < Rows; ++Y)
        {
            const int J = Up ? Rows + Step - Y : Y, Start = J * Columns;
            for (int X = 0; X < Columns; ++X)
            {
                const int I = Start + (Up ? Columns - 1 - X : X);
                if (I > Start)
                    Thread(I - 1, I, Allowance);
                Thread(I - Columns, I, Allowance);
            }
        }
        // A vertical correction can also move the preceding course.
        // Close the entire seam once both sets of threads are in place.
        for (int J = Step + 1; J <= Step * HemGrid::Seam; ++J)
        {
            FVector &A = Points[J * Columns], &B = Points[(J + 1) * Columns - 1];
            A = B = (A + B) * .5;
        }
    }
}

void Tunic::Draw(UProceduralMeshComponent *Part, const FTransform &Belt)
{
    const auto Axis = Hem.Inward();
    const FVector Inward = Hem.Clasp ? Belt.InverseTransformVectorNoScale({Axis.X, Axis.Y, Axis.Z}) : FVector::RightVector;
    FVector Bands[HemGrid::Rows][Columns];
    for (int J = 0; J < HemGrid::Rows; ++J)
        for (int I = 0; I < Columns; ++I)
            Bands[J][I] = Smooth<Skip, HemGrid::Across>(I, [&](int X) {
                const int K = HemGrid::At(X, J);
                const auto D = Hem.Points[K] - Hem.Cut[K];
                return FVector(D.X, D.Y, D.Z);
            });
    for (int J = Step + 1; J < Rows; ++J)
    {
        const int Start = J * Columns;
        for (int I = 0; I < Columns; ++I)
        {
            FVector &P = Points[Start + I];
            P = Pattern[Start + I] + Smooth<Step, HemGrid::Rows>(J, [&](int Y) { return Bands[Y][I]; });
            const float Course = float(J) / Step;
            const auto Fold = Hem.UnderGrip(Centimeters(P - Pivot), Course);
            P.Y += Fold.Y;
            P.Z += Fold.Z;
            P.X += Hem.AtSide(Centimeters(P - Pivot));
            const auto Shift = Hem.AroundGrip(Centimeters(P - Pivot), Course, I < Columns / 2);
            P += FVector(Shift.X, Shift.Y, Shift.Z);
            if (Hem.Clasp || P.Y < -10.)
                P += Inward * Hem.UnderBelt(Centimeters(Belt.TransformPosition(P)));
        }
        if (J <= Step * HemGrid::Seam)
            Points[Start + Columns - 1] = Points[Start];
    }
    KeepLength();
    for (int K = 0; K < Trim.Num(); ++K)
    {
        const Binding &B = Trim[K];
        auto Sample = [&](const TArray<FVector> &Mesh) {
            auto Along = [&](int I) {
                return B.Across > 0 ? FMath::Lerp(Mesh[I], Mesh[I + 1], double(B.Across)) : Mesh[I];
            };
            const FVector A = Along(B.First);
            return B.Down > 0 ? FMath::Lerp(A, Along(B.First + Columns), double(B.Down)) : A;
        };
        FVector Offset = Pattern[Panel + K] - Sample(Pattern);
        if (B.Guide != INDEX_NONE)
        {
            const FVector Start = SurfaceNormal(Pattern, B.Guide), Now = SurfaceNormal(Points, B.Guide);
            // Roll the facing with the edge. The braid is stitched flat
            // and can slide across the bend, but stands at least 2 mm proud.
            if (B.Rolled)
                Offset = FQuat::FindBetweenNormals(Start, Now).RotateVector(Offset);
            else
                Offset += Now * (FMath::Max(.2, Offset | Start) - (Offset | Now));
        }
        Points[Panel + K] = Sample(Points) + Offset;
    }

    // The two lips need separate normals below the seam. Keep the texture
    // coordinates and dye in the original pattern space as the wool turns.
    const auto &Section = *Part->GetProcMeshSection(0);
    const auto &Index = Section.ProcIndexBuffer;
    for (auto &N : Normals)
        N = FVector::ZeroVector;
    for (int I = 0; I < Index.Num(); I += 3)
    {
        const int A = Index[I], B = Index[I + 1], C = Index[I + 2];
        const FVector N = (Points[C] - Points[A]) ^ (Points[B] - Points[A]);
        Normals[A] += N;
        Normals[B] += N;
        Normals[C] += N;
    }
    for (int J = 0; J <= Step * HemGrid::Seam; ++J)
    {
        FVector &A = Normals[J * Columns], &B = Normals[J * Columns + Columns - 1];
        A = B = A + B;
    }
    for (int K = 0; K < Points.Num(); ++K)
    {
        FVector Tangent, Other;
        if (!Normals[K].Normalize())
            Normals[K] = Section.ProcVertexBuffer[K].Normal;
        Normals[K].FindBestAxisVectors(Tangent, Other);
        Tangents[K] = FProcMeshTangent(Tangent, false);
    }
    Part->UpdateMeshSection(0, Points, Normals, {}, {}, {}, {}, {}, Tangents);
}
} // namespace Meadow

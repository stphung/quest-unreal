#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "SplitHem.h"

class UPoseableMeshComponent;

namespace Meadow
{
// The visible mesh includes the welt, lining and darn. They ride the wool
// underneath them and add no mass or constraints of their own.
class Tunic
{
  public:
    static constexpr int Width = 145, Height = 29;
    enum class Detail { Darn, Welt, Facing };
    explicit Tunic(bool Clasp) { Hem.Clasp = Clasp; }
    bool HasClasp() const { return Hem.Clasp; }

    // Only while another layer takes its measurements at dressing time.
    class Allowance
    {
      public:
        Allowance(const Tunic *Coat, UProceduralMeshComponent *Chest, UProceduralMeshComponent *Legs);

      private:
        TArray<TGuardValue<double>> Depths;
    };

    void Tack(int Vertex, double Column, double Down, Detail Kind = Detail::Darn);
    void HangBelt(TConstArrayView<FVector> Fitting);
    void Tailor(UProceduralMeshComponent *Part, UProceduralMeshComponent *Weapon, FVector Shaft);
    void Drape(UProceduralMeshComponent *Part, UProceduralMeshComponent *Chest, UProceduralMeshComponent *Weapon,
               UPoseableMeshComponent *Rig, double Time, int Scene, const Cloth::Air &Wind);

  private:
    struct Binding
    {
        int First = -1;
        float Across = 0, Down = 0;
        int Guide = INDEX_NONE;
        bool Rolled = false;
    };
    Cloth::SplitHem Hem;
    FVector Pommel, Crossguard;
    TArray<Binding> Trim;
    TArray<FVector> Pattern, Points, Normals;
    TArray<FProcMeshTangent> Tangents;
    void KeepLength();
    void Draw(UProceduralMeshComponent *Part, const FTransform &Belt);
};
} // namespace Meadow

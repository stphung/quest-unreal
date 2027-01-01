#pragma once

#include "Anatomy.h"
#include "CoreMinimal.h"

class UPoseableMeshComponent;
class UProceduralMeshComponent;

namespace Meadow
{
// One arm, and how its armor is strapped to it. Every scene and the game itself
// place the arm here, for any figure and any item.
//
// A shoulder plate hangs from the collar. Its lames follow the arm more, the
// lower they sit. Cloth and leather bend with the limb, and every piece of metal
// stays stiff where it is riveted on.
class ArmHarness
{
  public:
    // One item as it was cut, and how far along the limb each point sits.
    struct Strapped
    {
        UProceduralMeshComponent *Part = nullptr;
        TArray<FVector3f> Points, Normals, Tangents;
        TArray<float> Along;
        TArray<FMatrix44f> Shown;
    };

    // From the middle of the grip to the wrist, in the space of the hand as it was
    // made on this figure: X to the hero's left, Y along the fingers and Z to the
    // thumb. The wrist moves as the fingers open, so this is read again for every
    // pose. Zero bends the hand in the grip itself.
    struct Hands
    {
        FVector Right = FVector::ZeroVector, Left = FVector::ZeroVector;
        double RightSlant = 0., LeftSlant = 0.;
        // A single two-handed grip also constrains the lead wrist.
        bool SharedGrip = false;
        bool ContinuingGrip = false;
        bool Bare = false;
        bool CommonAxis = false; // Both forearm bones share the elbow-to-wrist axis in the sculpt.
    };

    // After new gear is on. The plate and the sleeve may be missing. Build has to
    // live as long as the harness.
    void Wear(bool Right, UProceduralMeshComponent *Plate, UProceduralMeshComponent *Sleeve,
              UProceduralMeshComponent *Cuff, UProceduralMeshComponent *Glove, UPoseableMeshComponent *Rig, const Hands &Build);
    // Bring the hand to its target, with the body already posed. Returns where
    // the hand got to. Holds is one for a fist around something, and zero for a
    // hand that is empty or only laid on something. Loose is one for an empty hand
    // that hangs in line with its forearm. Guide lets a second fist roll around the shaft.
    FVector Place(UPoseableMeshComponent *Rig, const FVector &Target, FQuat Wrist, const FQuat &Chest, double Burden,
                  double ElbowOut, const FVector &ShoulderSlide, double Holds, double Loose = 0., double Guide = 0., bool FinishGrip = false,
                  double Relax = 0.);
    // How far a fist would still be from its place, before anything is posed. Way
    // goes from the socket of the shoulder to that place, and Full is the length of
    // the arm. Zero is a hand that gets there.
    FVector Short(const FVector &Way, const FQuat &Wrist, const FQuat &Chest, double Burden, double ElbowOut,
                  const FVector &ShoulderSlide, double Full) const;
    // A share of the way that an empty hand turns from one hold to another, on the
    // side where its forearm can follow. Way goes to the middle between both places.
    FQuat Swing(const FQuat &From, const FQuat &To, double Share, const FVector &Way, const FQuat &Chest,
                double ElbowOut, const FVector &ShoulderSlide, double Full) const;

    FVector ForearmInHand = FVector::ZeroVector; // Elbow to wrist in the posed glove frame.
    double Missed = 0.; // How far the last hand stayed from its target.

  private:
    Strapped Plate, Sleeve, Cuff;
    UProceduralMeshComponent *Glove = nullptr;
    const Hands *Shape = nullptr;
    Anatomy::Rest Rest;
    Anatomy::Vec Root; // Of the collarbone.
    Anatomy::Rest Drawn(double Size) const;
    Anatomy::Vec Fingers() const;
    // An arm before anything is posed, on a body as large as Full asks for.
    struct Trial
    {
        Anatomy::Pose Arm;
        Anatomy::Vec Target;
    };
    Trial Try(const FVector &Way, const FQuat &Wrist, const FQuat &Chest, double Burden, double ElbowOut,
              const FVector &ShoulderSlide, double Holds, double Full) const;
    bool Right = true;
};
} // namespace Meadow

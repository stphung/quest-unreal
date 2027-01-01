#pragma once

#include "Cinema.h"
#include "Hand.h"

namespace Meadow
{
// The measures of each hero's hand. A new body changes them here, and the
// forearms, gloves and grips all follow.
const Hand::Build &Palm(Figure Body);
// The skin of the arm, where it folds or blood shows, and a nail and its edge.
struct Complexion
{
    Finish Light, Deep, Nail, Tip;
};
const Complexion &Tone(Figure Body);

// One hand of a hero with whatever is on it. The skin and every glove are laid
// on the same bones, so that anything worn bends with the fingers inside.
//
// The hand is placed by the middle of the shaft that it closes around, with
// the shaft along Z, the thumb up and the fingers starting along Y. An empty
// hand is placed by the skin of its palm.
class Handwear
{
  public:
    struct Sculpt;
    Handwear(const Outfit &Gear, bool Right);

    // The radius of a finished weapon where a hand closes on it, that far along
    // its shaft from the middle of the grip. Zero when nothing is there.
    static double Girth(const Mesh &Weapon, const V &Shaft, double Along);

    // Held is how far the hand has closed around a shaft of this radius. A
    // film says the rest.
    // Uncurl opens the fingers independently of the shaft seat during release.
    void Pose(double Radius, double Held, const Cinema::Fingers &Film, double Uncurl = 0.);

    // Where the wrist is, from the place of the hand.
    V Wrist() const;
    double GripSlant() const { return Slant; }
    // Bend the end of the sleeve to the forearm. In the space of the hand.
    void Bend(const V &Forearm);

    void Show(UProceduralMeshComponent *Part, UMaterialInterface *Material);
    void Update(UProceduralMeshComponent *Part);
    Mesh Still();

  private:
    void Move(TConstArrayView<int32> Source = {});
    TArray<int32> Sections[2]; // Palm and fingers, then wrist.
    TSharedPtr<const Sculpt> Shape;
    bool Right = false, Stale = true, Bent = false;
    Hand::Pose Now;
    Hand::Vec At;                 // The place of the hand, from its wrist.
    double Slant = 0., Shut = 0.; // How the shaft crosses the palm, and how much it is one.
    Hand::Vec Arm{0, 1, 0};
    double AskedRadius = -1., AskedHeld = -1., AskedUncurl = 0.;
    Cinema::Fingers Asked;
    TArray<V> Points, Normals;
    TArray<FProcMeshTangent> Tangents;
};

// What Traveler.cpp lends to the hand.
namespace Bench
{
void Signet(Mesh &M, const Piece &Ring);
Finish Binding(const Piece &Part);
Finish Stone(const Piece &Part);
void Jewel(Mesh &M, V P, double W, double H, Finish Gem, Finish Rim);
} // namespace Bench
} // namespace Meadow

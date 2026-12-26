#pragma once

#include "MeadowMesh.h"

// What Zones 18 to 20 are made of: people whom a fire has left standing, and the
// teeth around the Black Mouth. The road and the scene that opens this land
// build with the same pieces.
namespace Meadow::Terra
{
// A smooth surface around a shape that is given by its distance. Below zero is
// inside. Low and High are the corners of the box to look in, and Step is how
// fine to look. Dye gets the place and the way that the surface looks.
void Sculpt(Mesh &M, V Low, V High, double Step, TFunctionRef<double(const V &)> Shape, TFunctionRef<Finish(const V &, const V &)> Dye);

// Hooded walkers of charcoal, all on their way to the same place.
enum class EBurnt : uint8
{
    Walks,   // With a hand ahead.
    Bows,    // Bent over a stick.
    Carries, // A lantern that went out long ago.
    Kneels,  // Down on the knees, and still reaching.
    Turns,   // The only one that looks back, with a hand out for help.
    Count
};
// Where the hand is that reaches out furthest, for one that stands on zero and faces +X.
V BurntHand(EBurnt Pose);
// About 180 cm tall, on zero, facing +X. Detail is the size of the smallest
// part in cm. Lost says for a place, in cm from that hand, when it is gone, for
// the material M_Passing. Ember is how much still glows in the cracks.
void Burnt(Mesh &M, EBurnt Pose, double Detail, Finish Coal, Finish Ash, double Ember, int Seed,
           const FTransform &At = FTransform::Identity, TFunctionRef<double(double)> Lost = [](double) { return 0.; });

// A long curved tooth, grooved along its length and ringed where it grew.
void Fang(Mesh &M, V Root, V Bend, V Tip, double Radius, Finish Old, Finish Young, int Seed, int Sides = 40);
} // namespace Meadow::Terra

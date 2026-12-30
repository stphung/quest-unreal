#pragma once

#include "Skiff.h"

// The heavy gear for a catch that no fishing rod can hold. A rod as thick as a
// mast stands in an iron socket on a mount that is bolted across the keel and
// turns. Its chain runs from a drum with teeth over the tip to a barbed hook, and
// two hands on a long lever wind it in. The front of the mount is +X.
namespace Cinema::Tackle
{
using Meadow::Finish;
using Meadow::Mesh;
using Meadow::V;

// Where the mount stands in the boat, and the height of its turning top.
inline const V Foot(78., 0., Skiff::Floor);
inline constexpr double Top = 15.;
// From there: the axle of the drum and the lever, and the pin the rod tips on.
inline const V Axle(-4., 0., 74.), Pin(24., 0., 58.);
inline constexpr double Long = 470., Arm = 77., Wide = 21.;
// How steep the rod stands, in degrees: tied upright, and down in its rest.
inline constexpr double Stowed = 88., Ready = 57.;

void Step(Mesh &M);     // Bolted to the boat. Its middle is Foot.
void Carriage(Mesh &M); // Turns on the step.
void Drum(Mesh &M);     // Turns about its middle, which goes on the axle.
void Lever(Mesh &M);    // The same, and stands upright.
void Hook(Mesh &M);     // The eye is in the middle and the point is at +X.

// The rod as it bends. Everything is measured from the top of the mount.
struct Bend
{
    static constexpr int Steps = 32;
    V At[Steps + 1], Along[Steps + 1], Over[Steps + 1]; // Over is the side with the rings.
    V Tip;
    // Load is one when it is bent as far as is good for it.
    Bend(double Rise, double Load, V Pull);
    V Place(double T, double Off = 0.) const;
};
void Rod(Mesh &M, const Bend &B);
// The chain from the drum along the rod, and from the tip to the hook. Fed is
// how much of it has run out, so that the links move along.
void Along(Mesh &M, const Bend &B, double Fed);
void Chain(Mesh &M, V From, V To, double Sag, double Fed, double Fine = 1.);
// Where a hand holds the lever, with the lever that many degrees from upright.
// One is the left hand of somebody behind the mount, and minus one the right.
V Grip(double Degrees, int Hand);
} // namespace Cinema::Tackle

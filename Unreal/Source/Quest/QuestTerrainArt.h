#pragma once

#include "MeadowMesh.h"

// Painted, indexed scenery. All brushwork is local to the stage constructed
// on arrival. No per-frame geometry, game random numbers or new materials.
namespace Meadow::Terra
{
inline Finish Blend(Finish A, Finish B, double T)
{
    const float U = float(FMath::Clamp(T, 0., 1.));
    A.Color = FMath::Lerp(A.Color, B.Color, U);
    A.Roughness = FMath::Lerp(A.Roughness, B.Roughness, U);
    A.Metal = FMath::Lerp(A.Metal, B.Metal, U);
    A.Glow = FMath::Lerp(A.Glow, B.Glow, U);
    return A;
}

// A broken, low rock with a tilted bedding plane. Use the same deposit
// for tiny chips, the deep shadow by the road, and mossy bank boulders.
void Outcrop(Mesh &M, V P, V Size, Finish Stone, double Moss = 0.);

// Top of the slab is exactly P.Z so feet and contact effects keep their
// reference height. Each cut stone retains its own joints and chamfer.
void Paver(Mesh &M, V P, double X, double Y, Finish Dye);

// A smaller bough grows from a point on the actual curve of its parent.
// In particular the middle control point can lie well outside the bark.
inline V BendPoint(V Root, V Joint, V Tip, double T)
{
    return FMath::Lerp(FMath::Lerp(Root, Joint, T), FMath::Lerp(Joint, Tip, T), T);
}

// The ends meet another branch, a crown or the ground. Leave buried
// faces open, with a continuous bark grain over the bend.
void Limb(Mesh &M, V Root, V Joint, V Tip, double Thick, double Thin, Finish Wood);

// Detail is chosen once for the closest view in a shot. Skyline is for
// distant, front-facing ridges only. Forked keeps the Stand arrangement
// but divides each bough into smaller sprays for close views.
enum class FirDetail { Skyline, Stand, Specimen, Forked };
void FirTree(Mesh &M, V Foot, V Rise, Finish Needles, double Seed, FirDetail Detail,
             double Spread = .255, bool Snow = false, bool Wind = true);

void Conifer(Mesh &M, V P, V Rise, Finish Needles, bool Snow, FRandomStream &Seed, int Tips);

// A rising trunk with a flared foot. Use BendPoint with these same
// three anchors for grafts, so they stay seated even on a leaning tree.
void Bole(Mesh &M, V Foot, V Elbow, V Crown, double Radius, Finish Bark, bool Close);
void Buttress(Mesh &M, V Foot, V Chest, V End, double Radius, Finish Bark, bool Close = false);

void Broadleaf(Mesh &M, V Root, V Axis, double Width, double Fold, Finish Dye);

// Close crowns grow folded sprays on their lit shoulders and silhouette.
void Canopy(Mesh &M, V P, V Size, Finish Paint, double Tilt = 0., bool Close = false);

void Cloudbank(Mesh &M, V P, double Width, double H, double Key, Finish Shade, Finish Crown);

// An individual blade or leaf with a dark fold and a lifted, lit edge.
void Leaf(Mesh &M, V Root, V Axis, double Width, double Bend, Finish Dye);
} // namespace Meadow::Terra

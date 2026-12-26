#pragma once

#include "Cinema.h"

// The open sea with its weather, for the Storm Leviathan and whoever fishes for
// it. Everything on the water asks the same swell for its height, so a hull, a
// back and a splash all sit in it.
namespace Cinema
{
struct Tide
{
    struct Wave
    {
        FVector2D Way;
        double Number, High, Speed, Late;
    };
    TArray<Wave> Waves;
    double Longest = 1.;
    // Height of the largest wave from the middle to the crest, its length, and
    // where it runs to in degrees. Waves break more the higher Choppy is.
    Tide(double High, double Length, double Heading, double Break, int Count, int Seed);
    // Where the water that rests at X and Y is now. Coarse leaves out waves
    // that are too short to show between points this far apart.
    V Carry(double X, double Y, double T, double Coarse = 0.) const;
    double Level(double X, double Y, double T) const;
    // How a hull of this size lies in it, with +X forward.
    FTransform Float(V Middle, double Heading, double Long, double Wide, double T) const;

  private:
    double Choppy;
};

// What a scene does to the water beyond the swell.
struct Ripple
{
    double Lift = 0., Foam = 0., Light = 0., Shade = 0.;
};
using Stirring = TFunctionRef<Ripple(double X, double Y)>;

// One sheet from the middle to the horizon, close together in the middle.
class Sheet
{
  public:
    explicit Sheet(int Half = 104, double Fine = 21.);
    // Rebuild it for this moment. The first call makes the part's section.
    void Draw(UProceduralMeshComponent *Part, UMaterialInterface *Coat, const Tide &Sea, V Middle, double T, double White, Stirring Extra);
    double Reach() const { return Line.Last(); }

  private:
    TArray<double> Line;
    TArray<V> Rest, Points, Normals;
    TArray<int32> Faces;
    TArray<FVector2D> Drift, None;
    TArray<FLinearColor> Dyes;
    TArray<FColor> Colors;
    TArray<FProcMeshTangent> Tangents;
};

// A clinker-built skiff. It points to +X, floats with its waterline at zero
// and has a floor to stand on.
namespace Skiff
{
inline constexpr double Long = 330., Floor = 9.;
double Beam(double X);
double Rail(double X);
// How far inside the hull a place is, in cm. Below zero is outside.
double Inside(V Local);
inline const V Lantern(236., -46., 176.);
void Build(Mesh &Wood, Mesh &Glow);
} // namespace Skiff

// Thrown water is seen through other thrown water. All of it is gathered here,
// and then drawn from the farthest to the nearest.
class Spume
{
  public:
    enum class EKind : uint8
    {
        Mist,
        Drops,
        Wall
    };
    // Late runs from zero to one and tells one card from the next.
    void Card(EKind Kind, V P, V U, V W, FLinearColor Light, float Body, double Late);
    void Wall(const V (&P)[4], const FVector2D (&Coord)[4], const float (&Body)[4], FLinearColor Light, double Late);
    void Fill(Mesh &M, V Eye);

  private:
    struct Leaf
    {
        V P[4];
        FVector2D Coord[4];
        float Body[4];
        FLinearColor Light;
        float Key;
        double Far;
    };
    TArray<Leaf> Leaves;
};

// Water that was thrown. Every drop flies from where it started, so the same
// moment always gives the same picture.
struct Spout
{
    V From, Way;             // The middle of the throw, and its speed in cm/s.
    double At, Until;        // When it is thrown.
    double Wide, Wild;       // Around the start, and how far drops leave the way.
    double Size, Life;       // Of a drop at the end, and how long it is seen.
    int Count, Seed;
    double Fine = .4;        // How much of it is mist.
    double Thick = 1.;       // Less than one is only drops, with nothing between them.
    double Hollow = 0.;      // From zero for a jet to one for a ring.
};
void Throw(Spume &M, const Spout &S, double T, V Eye, FLinearColor Light);
// The wall of water that stands up around something large as it goes through
// the surface. It starts whole, tears at its upper edge and falls outward.
struct Crown
{
    V From, Way;        // The middle at the surface, and a speed that all of it shares.
    double At, Until;   // While it is pushed up.
    double Wide, Out, Rise; // Radius in cm, and speeds outward and upward in cm/s.
    int Seed;
    V Along = V(1., 0., 0.); // The long way of an opening that is not round.
    double Long = 1.;        // And how many times longer it is.
};
void Raise(Spume &M, const Crown &C, double T, V Eye, FLinearColor Light);
// Rain around the camera, falling with the wind.
void Pour(Mesh &M, double T, V Eye, V Look, V Wind, int Count, FLinearColor Light);
} // namespace Cinema

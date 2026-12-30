#pragma once

#include "Cinema.h"

class UPoseableMeshComponent;

// Rock, old masonry, a lantern and other people for scenes under the ground.
namespace Cinema
{
// Smooth noise around zero, with finer and finer parts.
double Fractal(const V &P, int Octaves);
// Rock breaks into blocks. This tells which block a place belongs to.
struct Shard
{
    double Edge;  // How far to the crack around it. Zero is in the crack.
    double Step;  // From -1 to 1, the same all over the block.
    double Slant; // How far its face leans at this place.
};
Shard Split(const V &P);

struct Rockface
{
    double Depth = 120.;           // How far the largest forms stand out.
    double Block = 260., Bed = 0.; // Size of its blocks, and height of its level ledges.
    Finish Pale{0x9a8f80, .92, 0., 0.}, Dark{0x3d3a3d, .95, 0., 0.};
    int Seed = 1;
    // Less than one where feet, walls or water need the plain surface.
    TFunction<double(const V &)> Rough;
};
// Rock over any smooth sheet that is given by two numbers from 0 to 1. It faces
// the place Toward.
void Cliff(Mesh &M, int Columns, int Rows, TFunctionRef<V(double, double)> Sheet, const Rockface &Look, V Toward);

// A cut stone that has lost its sharp edges. The three sides are half as long
// as the stone.
void Ashlar(Mesh &M, V Middle, V X, V Y, V Z, Finish Stone, int Seed, int Fine = 5);
// A piece of rock with broken faces all around.
void Rubble(Mesh &M, V Middle, V Size, Finish Stone, int Seed, int Fine = 9);
// A lantern that hangs from the middle of its ring. The flame is a thing apart.
void Lantern(Mesh &Metal, Mesh &Glass);
constexpr double LanternDrop = 34.; // From the ring down to the flame.

// A number that goes from one mark to the next. Each mark is a second and what
// it has reached by then, and it slows down at each.
inline double Track(double T, std::initializer_list<FVector2D> Marks)
{
    const FVector2D *Last = Marks.begin();
    for (const FVector2D &Mark : Marks)
    {
        if (T < Mark.X)
            return FMath::Lerp(Last->Y, Mark.Y, Mark.X > Last->X ? Ease(T, Last->X, Mark.X) : 1.);
        Last = &Mark;
    }
    return Last->Y;
}
// Somebody other than the hero, whom the sequence moves as a guest. The figure of
// the captain comes from Tools/captain.py.
class Player
{
  public:
    // Where a hand goes that holds something.
    struct Hand
    {
        double On = 0.;    // How far it has gone to this place.
        V At = V::ZeroVector;
        double Roll = 0.;  // Turns the palm about the forearm.
        double Bend = 0.;  // Fingers up from the line of the forearm.
        double Elbow = 0.; // Lifts the elbow away from the body, in degrees.
    };
    void Cast(UPoseableMeshComponent *Body);
    // Wind moves the coat, and Clock is the second.
    void Pose(const Actor &Now, const Hand &Left, const Hand &Right, double Wind, double Clock);
    // What this hand closes around.
    V Grip(bool Right) const;

  private:
    struct Bone
    {
        FName Name;
        int Parent;
        FTransform Rest; // In the space of the figure.
        FTransform Now;  // Carries rest onto the pose.
    };
    TArray<Bone> Bones;
    UPoseableMeshComponent *Rig = nullptr;
    FTransform Place;
    int Index(const TCHAR *Name) const;
    V Head(int I) const { return Bones[I].Rest.GetLocation(); }
    void Turn(int I, const FQuat &By, V Shift = V::ZeroVector);
    void Limb(const FString &Upper, const FString &Lower, V End, V Pole);
};

// The moments of the scene that finds the Deep which are also heard.
struct DeepCues
{
    TArray<double> Steps, Climb, Floors; // Boots that land, and storeys that the torch passes.
    double Give, Under, Meet, Talk, Drop, Edge;
};
void DeepScore(TArray<int16> &Out, double Seconds, const DeepCues &Cue);
} // namespace Cinema

#pragma once

#include "Cinema.h"

class UPoseableMeshComponent;

// Rock, old masonry and people for scenes under the ground and for land that
// breaks open. Rock goes onto the set as Magma, which can also glow and run.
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

// Hot stone. Arrives is the second, against Reach of the material, at which the
// heat gets there. Heat .5 glows in the cracks and 1 is open lava.
inline Finish Heated(Finish Stone, double Heat, double Arrives)
{
    Stone.Glow = float(Heat);
    Stone.Metal = float(Arrives);
    return Stone;
}

struct Rockface
{
    double Depth = 120.;           // How far the largest forms stand out.
    double Block = 260., Bed = 0.; // Size of its blocks, and height of its level ledges.
    Finish Pale{0x9a8f80, .92, 0., 0.}, Dark{0x3d3a3d, .95, 0., 0.};
    int Seed = 1;
    // Less than one where feet, walls or water need the plain surface.
    TFunction<double(const V &)> Rough;
    // Heat of the cracks, and when it comes. Crack is one in the middle of one.
    TFunction<FVector2D(const V &, double Crack)> Heat;
};
// Rock over any smooth sheet that is given by two numbers from 0 to 1. It faces
// the place Toward.
void Cliff(Mesh &M, int Columns, int Rows, TFunctionRef<V(double, double)> Sheet, const Rockface &Look, V Toward);

// A cut stone that has lost its sharp edges. The three sides are half as long
// as the stone.
void Ashlar(Mesh &M, V Middle, V X, V Y, V Z, Finish Stone, int Seed, int Fine = 5);
// A piece of rock with broken faces all around, to be thrown.
void Rubble(Mesh &M, V Middle, V Size, Finish Stone, int Seed, double Heat = 0., int Fine = 9);
// The four broken sides of a slab. Skin is its face, as seen from Home, by two
// numbers from 0 to 1. Through leads to its back, which is smaller by Narrow.
// Inside, the stone is still hot between its dark plates.
void Breaks(Mesh &M, int Fine, int Rows, TFunctionRef<V(double, double)> Skin, V Home, V Through, double Narrow, double Block, Finish Stone,
            TFunctionRef<double(double Deep)> Arrives);
// The iron setting that surrounds each Power Core, centred on the core.
void CoreCage(Mesh &Cage);
// A chain of real links that hangs through by this much.
void Chain(Mesh &M, V From, V To, double Slack, double Link, Finish Iron);
// A lantern that hangs from the middle of its ring. The flame is a thing apart.
void Lantern(Mesh &Metal, Mesh &Glass);
constexpr double LanternDrop = 34.; // From the ring down to the flame.

// Someone who is not the player's hero. The figure comes from Tools/captain.py.
struct Stance
{
    V Feet = V::ZeroVector;
    double Heading = 0., Walk = 0., Steps = 0.;  // As in Actor.
    double Look = 0., Nod = 0., Tilt = 0.;       // Of the head, in degrees.
    double Lean = 0., Twist = 0., Crouch = 0.;   // Of the body. Crouch is in cm.
    V Sway = V::ZeroVector;                      // The weight moved ahead, to the right and up.
    double Breath = 1.;                          // How hard the chest works.
    double Eyes = .22, Jaw = 0.;                 // One closes the eyes, or opens the mouth.
    double Wind = 0., Clock = 0.;                // What moves the coat, and the second.
    struct Hand
    {
        double On = 0.;     // How far it has gone to this place.
        V At = V::ZeroVector;
        double Roll = 0.;   // Turns the palm about the forearm.
        double Bend = 0.;   // Fingers up from the line of the forearm.
        double Elbow = 0.;  // Lifts the elbow away from the body, in degrees.
    } Left, Right;
};
// Nobody stands like a post. The weight goes from foot to foot, the chest
// breathes and the eyes wander. For the hero and for others, over their pose.
template <class Figure> void Alive(Figure &Who, double T, double Much = 1.)
{
    const double Weight = .62 * sin(.83 * T + .4) + .38 * sin(1.37 * T + 2.1);
    Who.Sway.Y -= Much * 5.5 * Weight;
    Who.Crouch += Much * (1.2 + 1.8 * Weight * Weight);
    Who.Twist += Much * (3. * sin(.61 * T + 1.) + 1.6 * Weight);
    Who.Lean += Much * (1.1 * sin(.52 * T + 2.) - 1.3 * sin(1.9 * T));
    Who.Look += Much * 13. * FMath::PerlinNoise1D(.55 * T + 3.3);
    Who.Nod += Much * 6. * FMath::PerlinNoise1D(.47 * T + 21.7);
}
// On ground that trembles the knees give, and the body looks for its balance.
template <class Figure> void Tremble(Figure &Who, double T, double Power)
{
    Who.Crouch += Power * (7. + 7. * FMath::PerlinNoise1D(5.3 * T) + .8 * sin(T * 37.));
    Who.Sway.Y -= Power * 17. * FMath::PerlinNoise1D(2.9 * T + 5.5);
    Who.Twist += Power * 19. * FMath::PerlinNoise1D(2.3 * T + 9.2);
    Who.Lean += Power * 11. * FMath::PerlinNoise1D(3.1 * T + 14.4);
    Who.Look += Power * 12. * FMath::PerlinNoise1D(1.9 * T + 31.1);
}
// Half a step between two seconds, forward or back. Both feet keep to the
// ground, because the way and the step go together.
inline void HalfStep(Actor &Who, double T, double From, double To, double Way = 1.)
{
    const double On = Ease(T, From, To);
    Who.Feet += FRotator(0., Who.Heading, 0.).Vector() * (Way * On * .5 * Actor::StepLength);
    Who.Steps += Way * .5 * On;
    Who.Walk = FMath::Max(Who.Walk, .92 * sin(UE_DOUBLE_PI * FMath::Clamp((T - From) / (To - From), 0., 1.)));
}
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
// One foot goes to a new place between two seconds, and bears weight again
// from then on. Call it for each step in turn. Lift is in cm, and Heel is how
// much later the heel comes than the toes, in degrees.
inline void Stride(Actor::Foot &Foot, double T, double From, double To, const V &Place, double Lift, double Heel)
{
    const double U = FMath::Clamp((T - From) / (To - From), 0., 1.), Air = sin(UE_DOUBLE_PI * U);
    Foot.At = FMath::Lerp(Foot.At, Place, FMath::SmoothStep(0., 1., U)) + V(0., 0., Lift * Air);
    // Off the toes, and down on heel or toes. A landing on the toes settles.
    Foot.Heel += 26. * Swell(U, 0., .22, .3, .6) + Heel * Ease(U, .5, .95) * (1. - Ease(T, To, To + .10));
}
// Degrees that a look goes down from one height to another, this far away.
inline double Dip(double From, double To, double Away) { return FMath::RadiansToDegrees(FMath::Atan2(From - To, FMath::Max(1., Away))); }

// Someone other than the hero.
class Player
{
  public:
    void Cast(UPoseableMeshComponent *Body);
    void Pose(const Stance &Now);
    // What this hand closes around, and which way a bar in it points.
    V Grip(bool Right) const;
    V Bar(bool Right) const;
    V Eyes() const;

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
    TArray<double> Steps, Climb;
    double Give, Under, Meet, Talk, Drop, Edge;
};
void DeepScore(TArray<int16> &Out, double Seconds, const DeepCues &Cue);
} // namespace Cinema

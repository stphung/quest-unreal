#pragma once

#include "MeadowMesh.h"

namespace Meadow::Angling
{
// Scene space only. The Rust session supplies every catch, including a pair.
// Leave space beside the greave at the bottom of the crouch. The wrist,
// bail and catch all use this same point on the boards.
inline const V Foot(-89., -54., -3.);
inline constexpr double Hinge = 43., Rise = 40., Water = 49., Rim = 56., Bore = 32.;
// The catch rate only affects the performed gesture. Timers, fish and
// rewards are already resolved by Quest when we receive a pair.
inline constexpr float ApproachSeconds = 4.11f, ReturnSeconds = 4.4f, SwiftTempo = 1.22f;
inline constexpr double CastLead = .19;
inline constexpr double Release = .655, PairLag = .153, FinishTime = 1.69;
inline constexpr double PutDown = .657, SetRod = .273, TakePail = .337, LiftPail = .388;
inline constexpr double PoleUp = .779, Rack = .206;
inline const V Pivot(0, 0, Hinge);
inline const V Pool = Foot + V(0, 0, Water);

// The bail folds to the left of the opening so it never cuts through a fish.
struct Carry
{
    double Bend, Weight, Rest;
    FQuat Fold;

    Carry(bool Seen, bool Leaving, double Travel);
    V Handle() const { return Pivot + Fold.RotateVector(V(0, 0, Rise)); }
};

void BuildBucket(Mesh &Pail, Mesh &Bail);
bool InBucket(Mesh &M, const FString &Name);
// One sample per hook. Positions are local to the float, including
// the moving centre of the pail ring after the fish enters the water.
struct Spray
{
    V Float;
    FVector4 Reel{}, Haul{}, Pail{};
    int Glint = 0;
};

struct Hooks
{
    V Jaw[2]{};
    int Count = 0;
};
void DrawLeader(Mesh &M, V Tip, const Hooks &Catch, double Age, double Time);
void Strand(Mesh &M, V Tip, V To, V Slack);
void FloatMarker(Mesh &M, V Center);
} // namespace Meadow::Angling

namespace Meadow
{
Angling::Spray LandFish(Mesh &M, Angling::Hooks &Caught, const FString &Name, const FString &Rarity,
                         double Time, double Age, int Index, int Count);
}

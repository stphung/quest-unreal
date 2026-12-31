#pragma once
#include "Challenges.h"
#include "MeadowMesh.h"

namespace Hearth
{
// Orthographic pins in the same coordinate space as the engraved nameplates.
inline constexpr double Angle = 52.;
inline const Trials::P Plot[] = {{128, 450}, {291, 322}, {449, 227}, {449, 380}, {627, 227},
                                 {627, 380}, {794, 317}, {291, 594}, {449, 545}, {449, 697},
                                 {627, 545}, {627, 697}, {794, 604}, {957, 454}};
inline constexpr int Count = UE_ARRAY_COUNT(Plot);
// One room at the scale of the map, from its id, tier and index. The front
// faces -X. At seven and a half times this size, a door fits the hero.
// The air around it has work to do as well: see Exhale.
struct Vent
{
    enum class EKind : uint8 { Smoke, Steam, Fire, Forge, Wick, Bowl, Logs };
    EKind Kind;
    FVector At;
    double Size;
};
// The transformed source follows the roof throughout a tier change.
struct VentCue
{
    using EKind = Vent::EKind;
    EKind Kind;
    FVector Mouth;
    double Size, Key, Clock, Much;
    VentCue(const Vent &From, const FTransform &Place, double Time, double Strength);
    bool Emits() const { return Kind == EKind::Smoke || Kind == EKind::Steam || Kind == EKind::Fire || Kind == EKind::Forge; }
    double Beat() const;
    void Illuminate(Meadow::Mesh &Light, FVector Wide, FVector Tall) const;
};
// Keep the signed-off discovery sequence on its original finishes.
struct VillageDetails
{
    TArray<FVector> Piles;
    FVector Boat = FVector::ZeroVector, Keel = FVector::ZeroVector;
    void AddWater(UProceduralMeshComponent *Part) const;
};
void Structure(Meadow::Mesh &M, const Trials::View &Data, TArray<Vent> *Vents = nullptr, VillageDetails *Map = nullptr);
// The signed-off scenes use their original cards. The map uses Niagara.
void Exhale(Meadow::Mesh &Smoke, Meadow::Mesh &Light, const Vent &From, const FTransform &Place, double Clock, FVector Wide, FVector Tall,
            double Much = 1.);
#if !UE_BUILD_SHIPPING
// The playtest tools can walk up to one room, at any tier, without the map's
// labels in front of it.
struct Doorstep
{
    int Room = -1, Tier = -1;
    double Heading = 0., Pitch = 12., Reach = 185.;
};
Doorstep &Caller();
#endif
} // namespace Hearth

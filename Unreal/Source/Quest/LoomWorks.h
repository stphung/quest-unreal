#pragma once

#include "Cinema.h"

// The Loom faces -X. Stand at the origin and look up the length of the
// causeway. The cloth hangs 5 m ahead, between the two great bearings.
// For the discovery leave Patterns, Crossings and Open at zero.
namespace Cinema
{
struct LoomWorks
{
    struct Motion
    {
        double Time = 0.;         // Air and loose ends.
        double Crossings = 0.;    // One length of the race per unit.
        double Woven = 0.;        // New cloth off the beam, 0..1.
        double Open = 0.;         // Draw in the two selvages to reveal the land.
        double Tension = 0.;      // How hard the hero pulls on the cord.
        V Handle = V(55., -28., 202.);
    };
    void Draft(int Patterns, uint32 Thread);
    void Raise(Set &Stage);
    void Turn(const Motion &At, const Lens &Camera);
    // With zero patterns the first live thread rises from the hand.
    void Awaken(double SinceTouch, V Touch, const Lens &Camera);
    void Show(bool Visible);

  private:
    Mesh Masonry{false}, Frame{false}, Night{false}, Wheels{false}, Boat{false}, Grip{false};
    Mesh Yarn[6] = {Mesh(false), Mesh(false), Mesh(false), Mesh(false), Mesh(false), Mesh(false)};
    TArray<UProceduralMeshComponent *> Parts;
    UProceduralMeshComponent *Wheel[2]{}, *Spindle[6]{}, *Shuttle{}, *Handle{}, *Silk{}, *Air{};
    UPointLightComponent *Bobbin{}, *Cord{};
    Mesh Cloth{false}, Beam{false};
    UProceduralMeshComponent *Roller{};
    TArray<FVector2D> Stitches, Binding;
    UMaterialInstanceDynamic *Fabric{};
    int Count = 0;
    uint32 Hue = 0;
    uint32 Resource[6]{};
    void Hall();
    void Bearings();
    void Brocade();
    void Weave(const Motion &At, V Needle, const Lens &Camera);
};
} // namespace Cinema

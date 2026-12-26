#pragma once

#include "CoreMinimal.h"
#include "Cloth.h"

class UProceduralMeshComponent;

namespace Meadow
{
class Mesh;
struct Piece;
struct Outfit;

// The measures of a cape and its two scarf ends, on Rowan.
struct CapePattern
{
    static constexpr int Columns = 57, Rows = 45, SilkColumns = 9, SilkRows = 39;
    double Drop, Fan; // Length, and how far the hem opens.
    int Silks;
    explicit CapePattern(const Piece &Armor);
    // Paint is denser at the hem, where the braid is.
    static double Down(int J) { return J < 26 ? J * .028 : .728 + (J - 26) * (.272 / 18.); }
};
// The same dyes and trims, laid flat for the cloth to move.
void FlatMantle(Mesh &M, const Piece &Armor);

// The cape of a hero, as real cloth. The stage hands over where the body is
// once for each picture. See AMeadowHUD::DrapeCloak.
class Cloak
{
  public:
    // Cut the cape for this outfit and measure the armour it must lie on.
    void Tailor(const Outfit &Gear, UProceduralMeshComponent *Cape, const UProceduralMeshComponent *Chest,
                const UProceduralMeshComponent *Legs);
    // Start again from a calm hanging pose at the next picture.
    void Hang() { Fabric.Hang(); }
    // Move the cloth by exactly this long at the next picture, whatever the
    // clock says. For a scene that keeps its own time.
    void StepBy(double Seconds) { Due = Seconds; }

    // Used by the stage.
    // Nape is where long hair leaves the head. It hangs over the cape.
    void Follow(double Clock, const Cloth::Wearer &Body, Cloth::Air Wind, const Cloth::Vec &Nape);
    // The point of the hair this far below the nape.
    Cloth::Vec Lock(double Below) const;
    void Draw(UProceduralMeshComponent *Part) const;
    const Cloth::Fabric &Threads() const { return Fabric; }
#if !UE_BUILD_SHIPPING
    // Watch the cape through a test run, then say in the log how it did. An
    // error there means that it stood still or went through the hero.
    void Examine(const Cloth::Wearer &Body, double Milliseconds);
    void Report() const;
#endif
    static constexpr double Mane = 48.; // How far the hair hangs free.

  private:
    void Pleat(TArray<Cloth::Vec> &Cape, TArray<float> &Shades) const;
    void Crease(TArray<Cloth::Vec> &Silk, TArray<float> &Shades, int Which) const;

    Cloth::Fabric Fabric;
    float Girth = 1, Waist = 0, Hem = 0; // Half the width of the pattern.
#if !UE_BUILD_SHIPPING
    TArray<FVector> Corner;
    double Spent = 0;
    float Deepest = -1e4f;
#endif
    TArray<FColor> Dye;
    TOptional<double> Due;
    double Seen = -1.;
    bool New = true;
    int Hair = -1; // Its panel, for a hero with long hair.
};
} // namespace Meadow

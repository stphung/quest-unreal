#pragma once

#include "MeadowMesh.h"

namespace Meadow
{
// The opening is centred on the spring line. The radius runs to the centre of the blocks.
// Keep the palette with the room so a jade gateway and a furnace can share the same cut.
struct CarvedArch
{
    Finish Stone, Bed, Groove, Band, Trim, Edge;
    bool Chased = false;
    void Build(Mesh &M, V Spring, double Radius, int Bay = 0, bool Broken = false) const;
};
} // namespace Meadow

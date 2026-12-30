#pragma once

#include "Cinema.h"
#include "Highland.h"

// Stormglass as the scenes show it, wherever it turns up.
namespace Cinema
{
// One piece of the glass: a prism with six sides and a slanted point.
struct Shard
{
    V Foot, Way;
    double Long, Thick, Turn, Born;
    int Seed;
};
// How much of it has grown, and how much light it holds.
void Grown(Meadow::Mesh &M, const Shard &S, double Much, double Lit);
} // namespace Cinema

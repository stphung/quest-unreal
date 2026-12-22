#pragma once

#include "MeadowMesh.h"
#include "Challenges.h"

namespace Sanctuary
{
using Meadow::Mesh;
using Meadow::V;
using Trials::List;
using Trials::P;

struct Slide
{
    P Start{}, End{};
    double Since = 0;
    bool Set = false;
    double Elapsed(double Clock) const
    {
        return FMath::Clamp((Clock - Since) / .115, 0., 1.);
    }
    P Position(double Clock) const
    {
        return FMath::Lerp(Start, End, Trials::Smooth(Elapsed(Clock)));
    }
    void Aim(P Goal, double Clock, bool Reset);
};

struct Chamber
{
    bool Open = false;
    int Width = 0, Height = 0, Attempts = -1, Steps = 0;
    double Scale = 1., Bearing = 180., Prior = 180.;
    Slide Walker;
    TArray<Slide> Freight;
    TArray<int> Trims;
    TArray<int> Floor;
    V Position(P Place) const;
    bool IsWall(int Row, int Col) const;
    void Masonry(Mesh &M) const;
    void Reset(const FJsonObject &View);
};

void Warden(Mesh &M);
void Gauntlet(Mesh &M, int Side);
void Boot(Mesh &M);
void Crate(Mesh &M, int Trim);
void Seal(Mesh &M);
} // namespace Sanctuary

#pragma once

#include "MeadowMesh.h"

namespace Meadow::Forging
{
// These finishes stay cool in daylight. A dark step beneath the lip lets
// the cutting edge read against pale sky as well as a crypt wall.
inline const Finish Temper(Grain::WornSteel, 0x577998), Flat(Grain::Steel, 0x88aac5),
    Polish(Grain::Steel, 0xc0d9e3), Oxide(Grain::Iron, 0x182842),
    Brass(Grain::Bronze, 0xba793a), Steel(Grain::Steel, 0x95b5c9),
    BlueSteel(Grain::WornSteel, 0x385572), Gilt(Grain::Gold, 0xe2a046);

struct Course
{
    double Z, Radius, Value;
    Finish Surface;
};

// A lathe profile in the local coordinates of the haft. The spear's
// compressed cross section is normal to its cant, but the stations use
// the original, unnormalised axis so the guide hand still sits on it.
inline void Turn(Mesh &M, V Axis, std::initializer_list<Course> Shape, V Root = V::ZeroVector,
                 double Flute = 0., int Sides = 32)
{
    const V N = Axis.GetSafeNormal();
    const V U = FMath::Abs(N.Y) < .9 ? V::RightVector : V::UpVector;
    const V W = (N ^ U).GetSafeNormal(), Along = W ^ N;
    const int Rows = int(Shape.size());
    if (Flute > 0.)
        Sides = FMath::Max(Sides, 42);
    auto Sample = [&](int I, double A) {
        const Course &C = Shape.begin()[FMath::Clamp(I, 0, Rows - 1)];
        const double Radius = C.Radius * (1. - Flute * (.5 - .5 * cos(6. * A)));
        return Root + Axis * C.Z + (Along * cos(A) + W * sin(A)) * Radius;
    };
    M.Patch(Sides + 1, Rows, [&](int I, int J) {
        const double A = I * 2. * UE_DOUBLE_PI / Sides;
        const Course &C = Shape.begin()[J];
        const V D = Sample(J, A + .012) - Sample(J, A - .012);
        const V Run = Sample(J + 1, A) - Sample(J - 1, A);
        const double Light = .94 + .13 * sin(3. * A + .69) + .12 * cos(6. * A);
        return Mesh::PatchSample{Sample(J, A), C.Radius > 0. ? (D ^ Run).GetSafeNormal() : N, C.Surface.Shade(C.Value * Light)};
    });
    for (int K : {0, Rows - 1})
    {
        const Course &C = Shape.begin()[K];
        const V Center = Root + Axis * C.Z;
        for (int I = 0; I < Sides; ++I)
            M.Tri(Center, Sample(K, I * 2. * UE_DOUBLE_PI / Sides),
                  Sample(K, (I + 1) * 2. * UE_DOUBLE_PI / Sides), C.Surface.Shade(.79), K ? N : -N);
    }
}
} // namespace Meadow::Forging

#pragma once
#include "MeadowMesh.h"

// The Deep as one place. A single shaft drops beside one root, through thirty
// halls, to the Gateway. All places are in centimeters. Tools/deepset has the scenery.
// Quest decides what is cleared, built and lit.
namespace Taproot
{
using Meadow::Finish;
using Meadow::Mesh;
using Meadow::V;

inline constexpr int Deepest = 30;
inline constexpr double Step = 760, Clear = 640, Slab = Step - Clear;
// The hoist hangs in the notch that the cutaway leaves in every floor.
inline const V Hoist(30, 0, 0);
inline constexpr double Bore = 132;
// The Gateway stands beside the root on the last layer, where nothing hides it.
inline const V Portal(530, -262, 318);
inline double Floor(int Layer)
{
    return -Step * Layer;
}

enum class ETier : uint8
{
    Shallows,
    Warrens,
    Hollows,
    Reach,
    Abyss,
    Void
};
ETier TierOf(int Layer);
struct FLook
{
    const TCHAR *Name;
    uint32 Wall, Crest, Stone, Trim, Lamp, Fill, Accent;
    const TCHAR *Keeper; // Which creature bars the way.
    double Front, Span, Lift, Size;
};
const FLook &LookOf(ETier Tier);
// Every seal of the first thirty has a keeper of its own.
FLook KeeperOf(int Layer);

struct FCore
{
    int Layer;
    const TCHAR *Name;
    uint32 Color;
};
TConstArrayView<FCore> Cores();
const FCore *CoreAt(int Layer);

// Where things stand on a floor, measured from the shaft.
V Plot(int Building);
// `Crowded`: the outpost stands already, or the tower beside the bridge is being built as well.
V Work(int Building, int Hand, bool Crowded);
// Layer 24 is a wall of names. One line of it is still blank, 300 wide and 40 high.
constexpr int Nameless = 24;
inline const V Blank(597, -350, 268);

void Cable(Mesh &Rope, double Length);
} // namespace Taproot

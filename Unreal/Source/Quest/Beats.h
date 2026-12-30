#pragma once
#include "CoreMinimal.h"

// What the light does while the Deep tells something. Nothing here knows Unreal's
// components: a scene and a time go in, and strengths come out.
enum class EScene : uint8
{
    None,
    Ride,   // The hoist takes a new squad down.
    Raise,  // The last pieces of a building.
    Break,  // A seal gives way.
    Core,   // The same, where a core lies behind it.
    Gate,   // The Gateway opens.
    Origin, // The last seal. All six cores.
    Return, // An ordinary squad comes home. This one never waits.
    Rank,   // The guild rises. Everybody at the fire celebrates.
    Hold    // A seal or the Gateway does not give way.
};
namespace Beats
{
// When the guardian is beaten, when the seal goes, when the hoist follows it, and when it stands again.
constexpr double Felled = 1.75, Burst = 3., Follow = 4.3, Landed = 6.9;
// Or when it falls shut again.
constexpr double Slam = 3.;
// The fire inside the root starts, and arrives at the camp.
constexpr double Rise(bool Last)
{
    return Last ? 6.4 : 5.6;
}
constexpr double Top(bool Last)
{
    return Last ? 17. : 8.6;
}
// After one of the other five, the camera goes down again and comes to rest one hall deeper.
constexpr double Homebound = 9.8, Rested = 13.6;
// Everybody at the fire cheers for a new rank, and then it is an evening like any other.
constexpr double Praise = 1.1, Settled = 6.4;
// The last scene goes on at the camp, where all six cores answer.
constexpr double Finale = Top(true) + 7.6;
double Ease(double T, double A, double B);
double Pulse(double T, double A, double B, double C, double D);

struct FBeat
{
    double Hall = 1;     // The lamps of the hall that the scene is about,
    double Next = 1;     // of the one that it leads to,
    double Passing = 1;  // and of all that only fly by. Those stay dark, or a long ride would flash.
    double Exposure = 0; // Steps on the camera. A flash pulls it down, as eyes do.
    double Below = 0;    // Light out of the broken seal. 1 is as bright as the key, a man's length away.
    double White = 0;    // How much of its color has burned out.
    double Front = 0;    // The fire that climbs the root.
    double Core = 1;     // The core itself.
    double Gate = 0, Wide = 0; // The light of the other side, and how far the way there is open.
    double Bloom = .22;
    bool Quick = false; // Bounced light has to keep up.
};
// `Steps` are the moments when somebody goes through the Gateway. Calm leaves out every flash.
FBeat At(EScene Kind, double T, double Length, bool Calm, TConstArrayView<double> Steps = {});
} // namespace Beats

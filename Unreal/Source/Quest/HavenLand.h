#pragma once

#include "Cinema.h"
#include "HavenKit.h"
#include "HavenMap.h"
#include "QuestTerrainArt.h"
#include "Scenery.h"

// The valley of the Haven: a clearing in a dark wood with a hearth in its
// middle, and a hill behind it with a place for every room. The scene that
// finds the Haven shows it empty, and the end of Act I with all that was built.
// +X leads from the wood to the hearth at the middle of the set and on up the
// hill.
namespace Cinema
{
namespace Vale
{
namespace Terra = Meadow::Terra;
using Terra::Blend;
inline constexpr double Tau = UE_DOUBLE_PI * 2.;
inline const V Up(0., 0., 1.), Ahead(1., 0., 0.), Side(0., 1., 0.);

// From is the room or rooms that lead to this one, as in the tree of the Haven.
struct Site
{
    const TCHAR *Room;
    double X, Y, Scale;
    int From[2];
};
inline constexpr Site Sites[] = {
    {TEXT("Hearthstone"), 820, -700, 8.6, {-1, -1}}, {TEXT("Armory"), 1530, -1420, 7.6, {0, -1}},
    {TEXT("TrainingYard"), 2360, -2230, 7.6, {1, -1}}, {TEXT("TrophyHall"), 2330, -1130, 7.8, {1, -1}},
    {TEXT("Watchtower"), 3330, -2330, 8.6, {2, -1}}, {TEXT("AlchemyLab"), 3240, -1290, 7.8, {3, -1}},
    {TEXT("WarRoom"), 4230, -1640, 8., {4, 5}},      {TEXT("Bedroom"), 1000, 860, 7.6, {0, -1}},
    {TEXT("Garden"), 1850, 640, 7.8, {7, -1}},       {TEXT("Library"), 1900, 1730, 7.8, {7, -1}},
    {TEXT("FishingDock"), 2830, 860, 7.6, {8, -1}},  {TEXT("Workshop"), 2880, 1960, 7.6, {9, -1}},
    {TEXT("Vault"), 3900, 1420, 8.2, {10, 11}},      {TEXT("StormForge"), 5050, -60, 12.5, {6, 12}}};
inline constexpr int Rooms = UE_ARRAY_COUNT(Sites);

double Height(double X, double Y);
inline V Floor(double X, double Y, double Lift = 0.) { return V(X, Y, Height(X, Y) + Lift); }
// How open the sky is. The wood ends in an uneven edge.
double Clearing(double X, double Y);
} // namespace Vale

struct HavenLand
{
    // Not lit by a sun that is already painted into them.
    Mesh Earth{false}, Grass{false}, Wood{false}, Fringe{false}, Backwood{false}, Rock{false}, Hearth{false};
    // Old marks that shine: around the hearth, and on the standing stones.
    Mesh Ring{false}, Marks{false};
    Mesh Hall[Vale::Rooms] = {Mesh(false), Mesh(false), Mesh(false), Mesh(false), Mesh(false), Mesh(false), Mesh(false),
                              Mesh(false), Mesh(false), Mesh(false), Mesh(false), Mesh(false), Mesh(false), Mesh(false)};
    // How far a light has to run along the ground to each room, in meters.
    double Reached[Vale::Rooms] = {};
    TArray<::Hearth::Vent> Vents[Vale::Rooms]; // Chimneys and fires, in the space of Places.
    FTransform Places[Vale::Rooms];
    TArray<V> Perches; // Spots on the roofs, 26 for each room.

    HavenLand();
    // Each fills meshes of its own, so they can run at once.
    void Ground(FRandomStream Pick);
    void Forest(FRandomStream Pick);
    void Stones(FRandomStream Pick);
    void Buildings(FRandomStream Pick);
    // The fire in the hearth, for a part that is painted as a flame.
    static void Blaze(Mesh &M, double On, const V &Sight);
};
} // namespace Cinema

#pragma once

#include "Cinema.h"

// The ship at the end of Act I, for any scene that needs it. The hull is woven,
// roots become its keel, stones of the Haven its ballast and the Forge its
// engine. A scene says how far each of these has come. Nothing is eased here,
// so the curves of the scene are what one sees, and time may run backward.
namespace Cinema
{
// Lengths are in cm. +X points to the bow, +Y to the right and +Z up.
class Vessel
{
  public:
    static constexpr double Unit = 240.; // One unit of Cinematics/Departure-07.
    static constexpr int Courses = 14;   // Planks on each side, one for every pattern of the Loom.
    struct State
    {
        FTransform Place;     // The whole ship, measured from the middle of the set.
        double Hull = 1.;     // Zero before the first plank. One when all of them are wood.
        double Keel = 1.;     // The roots grow from the stern to the bow, then the ribs rise.
        double Ballast = 1.;  // The stones come in and seat themselves, one by one.
        double Fittings = 1.; // Deck, hall, helm, figurehead and fins, from below.
        double Forge = 1.;    // Zero is 6 m behind the stern, on the axis. One is seated.
        double Locks = 0.;    // The last eighth of a turn, and the claws that hold it.
        double Lever = 0.;    // Zero is ahead. One is pulled all the way.
        double Power = 0.;    // How far the light has run, from the helm to the stern.
        double Iris = 0.;     // Zero is closed.
        double Spin = 0.;     // Degrees that the rings of the engine have turned.
        double Thrust = 0.;   // The burn.
        double Seconds = 0.;  // For flicker and wind.
        bool Shown = true;
    };
    Vessel();
    ~Vessel();
    void Draft(); // Runs beside the game, like the Draft of a film.
    void Raise(Set &Stage);
    void Pose(const State &Now);

    // Places on the ship, before State::Place.
    static FTransform Helm(const Measure &Who);         // The feet of the hero, who faces the bow.
    static V Grip(double Lever, bool Right);            // The middle of each palm on the crossbar.
    static double Deck(double X);                       // Where one walks, on the middle line.
    static V Rail(double X, bool Right);                // The top of the rail.
    static V Thread(int Course, bool Right, double U);  // Where yarn meets the hull. U runs from the stern to the bow.
    static double Front(double Hull, int Course);       // How far along U a course has become wood.
    static V Mouth();                                   // The burn leaves from here, along -X.

  private:
    struct Works;
    TUniquePtr<Works> Made;
};
} // namespace Cinema

#pragma once

#include "Cinema.h"

// The lake and the plumage shared by the ten Ascensions.
namespace Cinema::Ascent
{
inline constexpr double Pi = UE_DOUBLE_PI, Tau = 2. * Pi;
inline const V Up(0., 0., 1.), East(1., 0., 0.), Across(0., 1., 0.);
inline V Round(double A) { return V(cos(A), sin(A), 0.); }

inline constexpr double QuillLength = 36.2, QuillWidth = 5.1, QuillBow = 2.;
V Temple(const Mesh &Headgear, const Meadow::Outfit &Gear);
FQuat QuillAngle(int S);
void FirstQuill(Mesh &M, int S, double Scale, V Root, FQuat Angle);
void Feather(Mesh &M, V Root, V End, V Front, double Half, double Bow, int Seed, double Shine, bool Fine, bool Sunlit = false);

struct Wing
{
    // Single outer primaries, then small overlapping groups of coverts.
    struct Fan
    {
        Mesh Plumes{false};
        UProceduralMeshComponent *Part = nullptr;
        double Break = 0.;
        TArray<V> Beads;
    };
    TArray<Fan> Fans;
    int Side = 0, Bank = 0;

    void Make(int Sign, int Row, int Rank, double Landing);
};

inline const V LakeFeather(70., -48., 9.);
inline const V Moon = Round(4.82) * 32000. + Up * 7570.;

struct NightLake
{
    const bool Short;
    Mesh Sky{false}, Shore{false}, Lake{false}, Stars{false}, Reeds{false};

    explicit NightLake(bool Passing = false) : Short(Passing) {}
    void Horizon(bool WithMoon = true, bool Storm = true);
    void Water(bool Tips = true);
    void PlaceLake(Set &Stage);
    void ShowLake(bool Visible);

  private:
    TArray<UProceduralMeshComponent *> LakeParts;
};

// A single pair of wings with four independently turning feather banks.
// The hinges stay at the same authored scale through a fold or a beat.
struct Flight
{
    Wing Rows[8];
    void Make(int I, int Level);
    void Raise(Set &Stage);
    void Fly(V Root, double Heading, double Fold, double Pitch, double Bank, double Lag) const;
};

void Visage(Mesh &Stone, bool Distant);
void Giant(Mesh &Stone, bool Distant);
void Moonlight(Mood &L);
void Ripple(Mesh &M, V Center, double Age, double Speed, double Width, double Life, Finish Paint);

// Centreline in set space. Travel measures how much rope has paid out,
// in centimetres, so the braid travels with the line through the hands.
void Braid(Mesh &M, TConstArrayView<V> Line, int Strands, double Travel = 0.);
void Seam(Mesh &M, Mesh &Glow, bool Reflection);
void Boats(Mesh &M, double T, TFunctionRef<double(V)> Surface);
} // namespace Cinema::Ascent

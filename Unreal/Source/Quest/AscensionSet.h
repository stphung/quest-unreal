#pragma once

#include "Cinema.h"

// The lake and the plumage shared by the ten Ascensions. Each flight has a file of
// its own, with what the hero lifts in it. Cinematics/Ascensions.md tells all ten.
namespace Cinema::Ascent
{
inline constexpr double Pi = UE_DOUBLE_PI, Tau = 2. * Pi;
inline const V Up(0., 0., 1.), East(1., 0., 0.), Across(0., 1., 0.);
inline V Round(double A) { return V(cos(A), sin(A), 0.); }

// Through every mark in turn without overshooting. It rests only where the
// movement turns round or where two marks are the same.
struct Mark
{
    double At, To;
};
double Along(double T, std::initializer_list<Mark> Marks);

inline constexpr double QuillLength = 36.2, QuillWidth = 5.1, QuillBow = 2.;
V Temple(const Mesh &Headgear, const Meadow::Outfit &Gear);
FQuat QuillAngle(int S);
void FirstQuill(Mesh &M, int S, double Scale, V Root, FQuat Angle);
void Feather(Mesh &M, V Root, V End, V Front, double Half, double Bow, int Seed, double Shine, bool Fine, bool Sunlit = false);

// What every one of the ten flights has: its rank, its sequence and its words. The
// times are those that it was written with. The marks of the sequence move them.
struct Climb : Film
{
    const int Rank;
    Script Lines;
    TArray<Caption> Words, Spoken;
    const double Over, Named;
    Trek Trail;
    Meadow::Outfit Worn, Before; // The feathers of this flight, and the ones that the hero came with.
    const Meadow::Physique *Build = nullptr;
    Measure Fit{Meadow::Figure::Rowan};

    Climb(int Level, TArray<TPair<const TCHAR *, double>> Marks, TArray<Caption> Said, double End, double TitleTime)
        : Rank(Level), Lines(MoveTemp(Marks)), Words(MoveTemp(Said)), Over(End), Named(TitleTime)
    {
        Cast({});
    }
    const TCHAR *Sequence() const override;
    const TCHAR *Title() const override;
    bool Cue(const TMap<FName, double> &Written, const Trek &Walked) override;
    double Length() const override { return Lines.Now(Over); }
    double TitleAt() const override { return Lines.Now(Named); }
    TConstArrayView<Caption> Captions() const override { return Spoken; }
    // The flight brings its own feathers, so a hero with ten who watches the third again wears three.
    void Cast(const Role &Who) override;
    // The hero as the sequence has them at a time of the script.
    Actor At(double T) const
    {
        return Trail.Hero(Lines.Now(T));
    }
    // The steps in the time of the script.
    TArray<double> Footfalls() const;
};
// The middle of the back, where the wings begin.
V Nape(const Meadow::Physique &Body, const Actor &Hero);
// From the rig, with its sword arm on -X and its face to +Y, to a hero who faces +X.
inline V Turned(V P) { return V(P.Y, -P.X, P.Z); }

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
    // The feathers of the first four banks, and where each one begins and ends.
    static int Quills(int Row) { return Row == 0 ? 16 : 12 + Row * 6; }
    static void Quill(int Sign, int Row, int I, V &Start, V &End);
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
    // The same on a back that leans, falls or lies, with a stroke of its own for each
    // side. No fold is wide open and 80 is shut. The tips go up with the pitch.
    struct Stroke
    {
        double Fold, Pitch, Trail = 0.;
    };
    void Carry(const Actor &H, const Meadow::Physique &Body, Stroke Left, Stroke Right) const;
    static FTransform Hinge(const Actor &H, const Meadow::Physique &Body, const Wing &W, Stroke How);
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

// What the fourth flight leaves behind: the slope, its village, and the wave of snow
// over the highest house. The later flights show them again.
namespace Cinema::Avalanche
{
struct House
{
    double X, Y, Size, Lit;
};
TConstArrayView<House> Houses();
double Hill(double X, double Y);
void Mountainside(Mesh &Slope, Mesh &Woods);
void Cabins(Mesh &M);
V Window(const House &H);
// A place on the wave, from its foot at zero over the crest to where it lies on the
// slope at one. Measured from Halted.
V Curl(double A, double Y);
void Breaker(Mesh &Surf, Mesh &Wreck);
V Halted();
} // namespace Cinema::Avalanche

// What the fifth leaves: a sea of cloud under the stars, with a round hole over the lake.
namespace Cinema::StillRain
{
inline constexpr double Ceiling = 8200., Opened = 2050.; // The middle of the cloud, and the hole.
void CloudHole(Mesh &M, double Hole);
void CloudSea(Mesh &M);
} // namespace Cinema::StillRain

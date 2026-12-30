#pragma once

#include "CoreMinimal.h"

// A small orchestra that plays into memory. Every scene writes its own music
// and noises with it, on the thread that builds the set, so there are no sound
// files to license, import or keep in step with the picture.
namespace Cinema
{
class Score
{
  public:
    UE_NONCOPYABLE(Score);
    static constexpr int Rate = 48000;
    explicit Score(double Seconds);
    // Every time below then counts in the script of a scene. Now gives the second at
    // which it is heard, and Story the way back.
    void Follow(TFunction<double(double)> Now, TFunction<double(double)> Story);

    // The pitch of a note, where 69 is the A of 440 Hz.
    static double Pitch(double Note) { return 440. * FMath::Pow(2., (Note - 69.) / 12.); }

    struct Voice
    {
        double From, Until, Level, Pan = 0.;
        double Attack = .8, Release = 1.2, Space = .5;
    };
    // Sustained sections that swell in and fade away. These and the harp and
    // bells take the longest, so they wait for Finish and are played at once.
    void Strings(double Note, Voice V, double Bright = .5);
    void Choir(double Note, Voice V);
    void Flute(double Note, Voice V);
    void Horn(double Note, Voice V);
    // Sounds that are struck once and ring.
    void Harp(double Note, double At, double Level, double Pan = 0.);
    void Bell(double Note, double At, double Level, double Pan = 0., double Ring = 3.);
    void Drum(double At, double Level, double Hz = 54.);
    // Air through leaves, light rushing over ground, or a fire. Low and high
    // are the edges of the band in Hz. The level follows the given curve.
    void Wind(double From, double Until, double Low, double High, TFunctionRef<double(double)> Level, double Pan = 0.,
              double Space = .2, int Seed = 1);
    // The same, but played with the sustained notes. It keeps a copy of the curve.
    void Air(double From, double Until, double Low, double High, TFunction<double(double)> Level, double Pan = 0., double Space = .2,
             int Seed = 1);
    void Bird(double At, double Level, double Pan, int Seed);
    void Step(double At, double Level, double Pan, bool Stone, int Seed);
    void Crackle(double From, double Until, double Level, int Seed);
    // The voice of something very large. Its pitch slides between two in Hz.
    void Growl(double From, double Until, double Low, double High, double Level, int Seed);

    // One cry of a large creature. Body is the size of its throat, where one is a
    // bull's and small ones shriek. Rasp makes the voice break up, and Air is
    // how much of it is only breath.
    struct Throat
    {
        double From, Length, Hz, Level;
        double Body = 1., Rasp = .5, Air = .3, Pan = .3;
    };
    void Cry(const Throat &V, int Seed);

    // Everything drops to this share of its level between two moments, echoes too.
    void Hush(double From, double Until, double Share) { Quiet = {From, Until, Share}; }

    // Adds the room, balances the whole and returns stereo samples. A scene
    // with a few hard blows takes more drive, to be as loud as the others.
    void Finish(TArray<int16> &Out, double Drive = 1.5);
    // The same for a long scene, a few seconds at a time and in order, so that
    // the first of them can be heard while the others are still being played.
    // Nobody knows the loudest moment yet, so the scene gives the gain. Returns
    // the one that Finish would have used. It ends early once Take says no.
    double Stream(double Gain, double Seconds, TFunctionRef<bool(TArray<int16> &&)> Take);

  private:
    static constexpr int TableSize = 2048;
    using Table = TArray<float>;
    // Every hand that helps mixes into its own bus. The buses are added in
    // order, so the same scene always gives the same samples.
    struct Bus
    {
        TArray<float> Dry[2], Wet[2];
        int Start = 0; // Its first sample, counted from the start of the scene.
    };
    static constexpr int Hands = 8;
    static thread_local Bus *Desk;
    int Length;
    TTuple<double, double, double> Quiet{0., 0., 1.};
    TFunction<double(double)> Due = [](double T) { return T; }, Told = Due;
    Bus Main;
    // What is heard, and between which seconds.
    struct Part
    {
        double From, Until;
        TFunction<void()> Play;
    };
    TArray<Part> Parts;
    static void Clear(Bus &B, int Start, int Count);
    void Pour(const Bus &B);
    // The room around the orchestra. It remembers what it heard last.
    struct Hall
    {
        TArray<float> Line[8];
        int At[8] = {};
        double Dull[8] = {}, Slow[2] = {}, Peak = .0001;
        Hall();
        void Ring(Bus &B, int From, int Until);
    };
    void Press(TArray<int16> &Out, int First, int Last, double Gain) const;
    static Table Wave(TFunctionRef<double(int)> Harmonic, int Count);
    static float Read(const Table &T, double Phase);
    void Add(int I, double Value, double Pan, double Space);
    void Sustain(Table T, double Hz, const Voice &V, int Players, double Spread, double Vibrato, double Breath);
};
} // namespace Cinema

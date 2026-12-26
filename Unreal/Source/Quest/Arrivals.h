#pragma once

#include "CoreMinimal.h"
#include "Async/Future.h"
#include "Bestiary.h"
#include "MeadowMesh.h"

class UPoseableMeshComponent;

// What the road does when the last guardian of a zone comes, and when somebody
// sets foot in a land for the first time. Only the ordinary view changes: its
// lens, its light, how things move and what is heard. Quest names the guardian
// while the hero still rests, so all of this fits before the first blow, and
// the fight never waits for it.
namespace Arrival
{
using Meadow::Finish;
using Meadow::Mesh;
using Meadow::V;

// How a guardian enters. Its body decides, so a new one needs no entry anywhere.
enum class EManner : uint8
{
    Tread,  // On feet.
    Crawl,  // Along the ground without any.
    Swoop,  // On wings, from above.
    Gather, // Out of the air.
    Burst   // Up through the ground.
};
struct Guest
{
    EManner Manner = EManner::Tread;
    double Heavy = 1.; // One is the size of a troll.
    double Tall = 200.;
    bool Made = false; // A machine, or something else without a throat.
    TArray<FName> Feet;
};
Guest Meet(UPoseableMeshComponent *Rig, const Bestiary::Form &Shape, double Size);

// What a land gives up when something strikes it.
struct Soil
{
    FLinearColor Dust, Day, Edge;
    double Fire = 0.;
    bool Wet = false;
};
Soil Ground(FIntVector Place, const FString &Name);

// Short sounds, made beside the game when the last part of a zone is reached.
struct Voices
{
    TArray<int16> Omen, Foot, Cry;
};
void Compose(Voices &Out, const Guest &Who, int Zone, int Seed);

// Dust, clods and leaves. They live for a second or two.
struct Speck
{
    V Place, Speed;
    double Born, Life, Size, Grow = 0., Body = .5, Key = 0., Fall = 0.;
    FLinearColor Dye;
    bool Solid = false;
};
struct Weather
{
    TArray<Speck> Specks;
    FRandomStream Pick{4711};
    void Puff(double Now, V Place, V Speed, double Size, double Life, double Body, FLinearColor Dye);
    // A foot or a body comes down here.
    void Strike(double Now, V Place, double Power, const Soil &Earth);
    void Draw(double Now, V Eye, Mesh &Dust, Mesh &Clods);
};

// The approach of the one guardian that is coming or here.
struct Watch
{
    static constexpr double Beats = 4.; // Seconds of the whole approach when nothing hurries it.
    FString Name;
    Guest Who;
    bool Coming = false, Present = false, Seen = false;
    double Began = 0., Due = 0., Beat = 0.;
    double Gloom = 0., Lens = 0., Waved = -10., NamedAt = -10.;
    double RestSince = -1., Rested = 2.1; // How long the hero takes to recover from a fight.
    int Seed = 0, Turn = 0;
    TArray<FVector2D> Heights; // The lowest and the highest that each foot has been.
    double Jolt = 0., JoltAt = -10.;
    bool Cried = false, Struck = false;
    FIntVector Drafted = FIntVector::ZeroValue;
    TSharedPtr<Voices, ESPMode::ThreadSafe> Sounds;
    TFuture<void> Draft;
    // From one far off to zero at its mark.
    double Approach() const;
    // How far it rears up, as the clock of a blow that never falls.
    double Rear() const;
    V Off() const;
    double Brace() const;
    double Shield() const;
};

// The first steps in a land that nobody of this account has walked before.
// moments.rs says which one. The hero comes in past the lens, stops and looks
// out over it, and the ordinary view returns while the first enemy comes.
struct Landfall
{
    int Zone = 0;
    double At = -100.; // The darkest picture between the two lands.
    double Lens = 0.;
    bool Sung = false;
    // Clearing the zone before it always brings a card. It waits until the
    // hero has seen where they are, or until somebody touches a key.
    int Due = 0;
    double Since = -100.;
    bool Quiet = false;
    TSharedPtr<TArray<int16>, ESPMode::ThreadSafe> Theme;
    TFuture<void> Draft;
    // In degrees, and one with a full chest.
    double Look(double Clock) const;
    double Breath(double Clock) const;
    // Its name stands above the horizon at this moment.
    bool Named(double Clock) const { return Clock > At + .3 && Clock < At + 3.3; }
};
// The zone that was just reached for the first time, or zero.
int NewLand(const TSharedPtr<FJsonObject> &Frame);
void Welcome(TArray<int16> &Out, int Zone, const Soil &Earth);
} // namespace Arrival

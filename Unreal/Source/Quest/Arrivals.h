#pragma once

#include "CoreMinimal.h"
#include "Async/Future.h"
#include "Bestiary.h"
#include "MeadowMesh.h"
#include "Reel.h"

class USkeletalMesh;

// What the road does when the last guardian of a zone comes, and when somebody
// sets foot in a land for the first time. Only the ordinary view changes: its
// lens, its light, how things move and what is heard. Quest names the guardian
// while the hero still rests, so all of this fits before the first blow, and
// the fight never waits for it. S_ZoneBoss and S_NewRegion have the camera and
// the time of each. Quest says in moments.rs when one of them is due.
namespace Arrival
{
using Meadow::V;

// The latest of these moments that Quest has told, by its number, and the zone of
// it. For the payout of a Power Core that is the layer of the Core.
struct News
{
    int Number = 0, Zone = 0;
};
News Told(const TSharedPtr<FJsonObject> &Frame, const TCHAR *Moment);

// The marks that each sequence needs, with the times that the arrival was written with.
Cinema::Script WrittenWatch();
Cinema::Script WrittenShore();
inline const TCHAR *const WatchReel = TEXT("/Game/Scenes/S_ZoneBoss.S_ZoneBoss");
inline const TCHAR *const ShoreReel = TEXT("/Game/Scenes/S_NewRegion.S_NewRegion");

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
Guest Meet(const USkeletalMesh &Body, const Bestiary::Form &Shape, double Size);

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

// Dust and clods, wherever something heavy comes down. Niagara draws them, and this
// says when and where. See earth.ush.
enum class EStir : uint8
{
    Strike, // Thrown out in a ring.
    Breath, // Blown past the hero.
    Gather, // Drawn in toward a body that forms.
    Seep    // Light that rises out of the ground.
};
struct Stir
{
    double At = -100.;
    V Place = V::ZeroVector;
    EStir Kind = EStir::Strike;
    double Power = 1., Body = .3;
    int Dust = 0, Clods = 0, Seed = 0;
    FLinearColor Dye = FLinearColor::Black; // How much of the soil burns is in alpha.
};
struct Weather
{
    static constexpr int Room = 12;
    static constexpr double Lasts = 1.7; // Nothing of a stir is left after this.
    Stir All[Room];
    int Next = 0;
    FRandomStream Pick{4711};
    void Add(double Now, EStir Kind, V Place, double Power, int Dust, int Clods, const Soil &Earth, double Body = 0.);
    // A foot or a body comes down here.
    void Strike(double Now, V Place, double Power, const Soil &Earth) { Add(Now, EStir::Strike, Place, Power, int(9 * Power), int(12 * Power), Earth); }
};

// The approach of the one guardian that is coming or here.
struct Watch
{
    static constexpr double Beats = 4.; // The end of the approach, in the time that it was written with.
    FString Name;
    Guest Who;
    bool Coming = false, Present = false, Seen = false;
    int Number = 0, Gone = 0; // Of the news about the one that is here, and about the last to leave.
    // The second of the sequence, and the time in the story that it shows there.
    double Began = 0., Due = 0., Second = 0., Beat = 0.;
    Cinema::Guide Guide{WrittenWatch()};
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
    int Zone = 0, Walked = 0; // The number of the news that the hero has walked into.
    double At = -100.; // The darkest picture between the two lands.
    Cinema::Guide Guide{WrittenShore()};
    double Lens = 0.;
    bool Sung = false;
    // Clearing the zone before it always brings a card. It waits until the
    // hero has seen where they are, or until somebody touches a key.
    int Due = 0; // The number of the news.
    double Since = -100.;
    bool Quiet = false;
    TSharedPtr<TArray<int16>, ESPMode::ThreadSafe> Theme;
    TFuture<void> Draft;
    // In degrees, and one with a full chest.
    double Look(double Clock) const;
    double Breath(double Clock) const;
    double Story(double Clock) const { return Guide.Story(Clock - At); }
    // Its name stands above the horizon at this moment.
    bool Named(double Clock) const { return Story(Clock) > .3 && Story(Clock) < 3.3; }
};
void Welcome(TArray<int16> &Out, int Zone, const Soil &Earth);
} // namespace Arrival

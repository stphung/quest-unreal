#pragma once

#include "CoreMinimal.h"
#include "Debug.h"
#include "MeadowMesh.h"
#include "Physique.h"

class UMaterialInstanceDynamic;
class UPointLightComponent;
class UPoseableMeshComponent;
class UProceduralMeshComponent;

// The biggest moments of Act I play as short scenes on a set of their own,
// with the player's own hero and gear. A scene only shows. Quest decides when
// the moment happens and keeps running underneath from start to finish.
// Theater.cpp plays every scene. Each scene has one file that says what is
// built, where the hero and the camera go, and what is heard.
namespace Cinema
{
using Meadow::Finish;
using Meadow::Mesh;
using Meadow::V;

inline double Ease(double T, double From, double To)
{
    return FMath::SmoothStep(From, To, T);
}
// Rises between the first two times and falls between the last two.
inline double Swell(double T, double A, double B, double C, double D)
{
    return Ease(T, A, B) * (1. - Ease(T, C, D));
}

// Where the camera stands. A focus of zero follows the target.
struct Lens
{
    V Eye = V::ZeroVector, Target = V::ForwardVector;
    double View = 36., Focus = 0., Stop = 2.8, Roll = 0.;
};

// What the hero does. The distance walked drives the feet, so that a boot
// never slides. One step here is a full cycle of both legs.
struct Actor
{
    static constexpr double StepLength = 124.;
    V Feet = V::ZeroVector;
    double Heading = 0.;           // Degrees. Zero faces +X.
    double Walk = 0., Steps = 0.;  // How much of a walk, and how far into it.
    double Stow = 0.;              // One with the weapon on the back or belt.
    double Look = 0., Nod = 0.;    // Turn and tip of the head, in degrees.
    double Lean = 0., Gather = 0.; // Bend from the hips, and feet drawn together.
    double Reach = 0.;             // How far the left palm has gone to this place.
    V Palm = V::ZeroVector;
    FRotator Wrist = FRotator::ZeroRotator;
    double Kneel = 0.;             // Down on the right knee at one.
    double Give = 0.;              // How far the weapon has gone from the right hand's side to this place.
    V Hilt = V::ZeroVector;
    FQuat Steel = FQuat::Identity; // The turn of the weapon there, in the scene.
    bool Bare = false;             // The weapon is no longer with the hero. Give still leads the empty hand.
    // What the body does while it stays in its place. The feet keep theirs.
    V Sway = V::ZeroVector;        // The weight moved ahead, to the right and up.
    double Crouch = 0.;            // Lower on bent knees, in cm.
    // A foot that the scene puts down itself, for a leap, a slide or a stagger.
    // It stays there, whatever the body does, as far as the leg reaches.
    struct Foot
    {
        double On = 0.;            // How far it has gone from the walk to this place.
        V At = V::ZeroVector;      // The ground under the ankle.
        double Turn = 0., Heel = 0.; // To the right of Heading, and the heel lifted, in degrees.
    } LeftFoot, RightFoot;
    double Twist = 0., Bank = 0.;  // The chest turned and tipped to the right, in degrees.
    double Breath = 0.;            // One with a full chest, and minus one when all of it is out.
    double Shrug = 0.;             // The shoulders lifted. Below zero they sink.
    double Tip = 0.;               // The head tipped to the right shoulder, in degrees.
    double Lids = 0.;              // One with the eyes closed.
    FVector2D Eyes = FVector2D::ZeroVector; // To the right and up, as far as they go at one.
    double Spread = 0.;            // Both arms out from the body, to keep the balance.
    V Gust = V::ZeroVector;        // More wind for the cloak and the hair than the open road has.
    // The weapon drawn and held ready at one, and a blow with it. The blow is one
    // of the game's own, this many seconds old, and it lands at BlowLands.
    double Fight = 0., Blow = 100.;
    enum class Stroke : uint8 { Cleave, Rise, Cross, Drive } Move = Stroke::Cross;
    double Aim = 104.;             // How high it lands, in cm.
    double Hurt = 100.;            // Seconds since something hit the hero, with BlowLands for the hit itself.
    static constexpr double BlowLands = .38;
    bool Below = false;            // Upside down under the feet, for an image in still water or glass.
    bool Shaded = true;            // With the soft shadow that boots throw on the ground.
    const Meadow::Outfit *Gear = nullptr; // Clothes for this scene. Nothing leaves them as they were when it began.
};

// Where a figure is seen in a mirror that stands at this place and faces this
// way. The pose stays as it is, because an image is always turned over.
inline Actor Mirrored(Actor Who, const V &At, const V &Face)
{
    const V N = Face.GetSafeNormal();
    auto Over = [&](V &P) { P -= N * (2. * ((P - At) | N)); };
    auto Way = [&](V &P) { P -= N * (2. * (P | N)); };
    for (V *P : {&Who.Feet, &Who.Palm, &Who.Hilt, &Who.LeftFoot.At, &Who.RightFoot.At})
        Over(*P);
    V Ahead = FRotator(0., Who.Heading, 0.).Vector();
    Way(Ahead);
    Way(Who.Gust);
    Who.Heading = Ahead.Rotation().Yaw;
    return Who;
}

struct Mood
{
    double SunYaw = 108., SunPitch = -22., Sun = 5.6;
    FLinearColor SunTint{1.f, .76f, .46f};
    double Sky = .7;
    FLinearColor Air{.45f, .5f, .55f};
    double Veil = 1200., Density = .09, Haze = .4;
    // Lights that fall on the hero alone, turned with the camera.
    double Face = 2., Rim = 4., Bounce = 1., Fill = 1.4;
    FLinearColor RimTint{1.f, .8f, .5f}, BounceTint{1.f, .7f, .4f};
    double Bloom = .3, Vignette = .42, Shadows = 4900.;
};

struct Shot
{
    Lens Camera;
    Actor Hero;
    // The image of the hero, for a film that asked its Set for one. It has a will
    // of its own, and holds in its left hand what the hero holds in the right.
    TOptional<Actor> Image;
    Mood Light;
    double Dark = 0.; // One covers the picture.
    int Cut = 0;      // A new number is a new angle, with nothing carried over.
    int Sky = 0;      // A new number is another sky, which has to light the set anew.
};

// Who plays in it. Before is what the hero wore when the moment came.
struct Role
{
    Meadow::Outfit Before, Now;
    int Rank = 0;       // Prestige.
    bool Again = false; // Watched again. Both outfits are what the hero wears today.
    bool Sequel = false; // This build has a departure to follow this one.
    TSharedPtr<FJsonObject> Book; // The journal of the hero, for a scene that looks back.
};

// How the player's hero differs from the body that the poses and shots were
// first set up with. Players will shape their own heroes, so a scene never asks
// who somebody is. It asks for these measures and moves its marks along.
struct Measure
{
    double Taller = 0.; // The head, in centimeters.
    double Face = 0.;   // The middle of the face, in centimeters.
    double Broad = 1.;  // One at the shoulders of that first body, and zero at slender ones.
    double Reach = 1.;  // The length of the arm.
    explicit Measure(Meadow::Figure Body)
    {
        const Meadow::Physique &Hero = Meadow::Build(Body);
        Taller = Hero.Skull.Z - 201.;
        Face = Hero.Visor.Z - 214.;
        Broad = FMath::Clamp((Hero.GuardArm.X - Hero.SwordArm.X - 36.8) / 17.2, -.6, 1.6);
        Reach = Hero.Reach;
    }
};

// How far in front of the feet a blow of this weapon lands, in cm.
double BlowReach(const Meadow::Piece &Weapon);

struct Caption
{
    double From, To;
    const TCHAR *Text;
};

// What a film leaves to the player at its end.
struct Question
{
    const TCHAR *Say, *Yes, *No;
};

// What a scene may put on its set. Everything it makes is gone afterwards.
struct Set
{
    enum class EPaint : uint8
    {
        Solid,  // The ordinary painted surface.
        Living, // The same, with leaves and grass in the wind.
        Glow,   // Soft light in the air.
        Shade,  // Soft shadow on the ground.
        Smoke,  // Puffs of smoke and dust, lit from one side.
        Flame,  // Fire on cards that face the camera.
        Vision, // A thing that is only imagined, with a look of its own.
        Trail,  // A line of light that runs from one end to the other.
        Magma,  // Rock that can glow in its cracks or run as lava. See Heated in Depths.h.
        Passing, // The same rock, which is gone from the second on that Heated gives.
        Mirror, // The sky of the Mirror Scar, and what gives it back. See Tools/mirror.ush.
        Glass   // A sheet of clear glass that does the same and lets the rest through.
    };
    // Places are measured from the middle of the set.
    TFunction<UProceduralMeshComponent *(Mesh &, EPaint, bool Shadow, FTransform Place)> Put;
    // Only for a part that was painted as a vision, a trail, a flame or magma.
    TFunction<UMaterialInstanceDynamic *(UProceduralMeshComponent *)> Skin;
    TFunction<UPointLightComponent *(V Place, double Radius, FLinearColor Tint, bool Shadow)> Lamp;
    // A second body for the player's own hero, whatever they look like and wear.
    // Shot.Image moves it. See Tools/image.ush for what its surface can do.
    TFunction<UMaterialInstanceDynamic *()> Double;
    // Someone other than the hero, by the name of the model. Player in Depths.h moves them.
    TFunction<UPoseableMeshComponent *(const TCHAR *Name)> Figure;
};

class Film
{
  public:
    virtual ~Film() = default;
    // Comes first of all, for a scene that changes clothes or fits a hand, a
    // look or a camera to the measures of the hero.
    virtual void Cast(const Role &) {}
    // Runs beside the game on another thread. Touch nothing but own data.
    virtual void Draft() = 0;
    // The picture is dark while the finished pieces go onto the set.
    virtual void Raise(Set &Stage) = 0;
    // Below zero the player is away. Hold on a view without the hero, with the
    // seconds that this has lasted as the size of the number.
    virtual void Play(double T, Shot &Out) = 0;
    // The last picture holds from here, moving, for as long as it is needed.
    virtual double Length() const = 0;
    virtual TConstArrayView<Caption> Captions() const = 0;
    virtual const TCHAR *Title() const = 0;
    virtual double TitleAt() const = 0;
    // Only a short transition. It ends by itself, any key ends it sooner, and
    // it never waits for anybody.
    virtual bool Passing() const { return false; }
    // With a question, the last picture stays until the player has answered it. On
    // Yes the departure follows. To skip the film leads to the question.
    virtual const Question *Ask() const { return nullptr; }
    // Up to four numbers of the player's own, for under the title.
    struct Count
    {
        FString Number, Of;
    };
    virtual TConstArrayView<Count> Tally() const { return {}; }
    // Stereo samples, made in Draft.
    TArray<int16> Sound;
};

// A moment of Act I that has a scene. The file of each scene makes one, and
// nothing else has to know about it.
struct Billing
{
    const TCHAR *Moment; // Its name in moments.rs.
    const TCHAR *Again;  // In the list of scenes to watch again.
    const TCHAR *Invite; // Shown when nobody is at the controls.
    TSharedRef<Film, ESPMode::ThreadSafe> (*Make)();
    Billing(const TCHAR *Name, const TCHAR *Label, const TCHAR *Line, TSharedRef<Film, ESPMode::ThreadSafe> (*Making)());
    UE_NONCOPYABLE(Billing);
};
const Billing *Find(const FString &Moment);
// The moment that ends Act I. It may come while the game is closed, so this
// computer remembers which accounts have seen its scene.
inline const TCHAR *const Finale = TEXT("ActOneEnds");
// The departure that Finale offers, once the game can play it by itself. Until a
// scene goes by this name, the rendered film is what follows.
inline const TCHAR *const Voyage = TEXT("Departure");
bool Shown(const TSharedPtr<FJsonObject> &Frame);
void SetShown(const TSharedPtr<FJsonObject> &Frame);
// The moment that the open card tells of, or nothing.
FString CardOn(const TSharedPtr<FJsonObject> &Frame);
// True once this picture has reached the moment with that number.
bool Heard(const TSharedPtr<FJsonObject> &Frame, int Number);
// Is there a moment after that number whose scene has not begun?
bool Awaited(const TSharedPtr<FJsonObject> &Frame, int Number);

inline constexpr int SampleRate = 48000;
// Far from the road and from every other set.
inline const V District(0., 61000., 0.);

// The moments of the Haven scene that are also heard.
struct HavenCues
{
    TArray<double> Steps, Rooms, Sides;
    double Clear, Touch, Spread, Strike, Wane, Kindle;
};
void HavenScore(TArray<int16> &Out, double Seconds, const HavenCues &Cue);

#if QUEST_DEBUG_MENU
// What Tools/playtest.py asks for: a scene by name, one moment of it held
// still, or every picture of it at an even pace.
struct Rehearsal
{
    FString Name, Folder;
    double Hold = -1., From = 0.;
    int Rate = 0, Frame = 0;
};
Rehearsal &Direction();
#endif
} // namespace Cinema

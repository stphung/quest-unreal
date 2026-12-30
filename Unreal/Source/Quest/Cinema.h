#pragma once

#include "CoreMinimal.h"
#include "Bestiary.h"
#include "Debug.h"
#include "Gait.h"
#include "MeadowMesh.h"
#include "Physique.h"

class UMaterialInstanceDynamic;
class UPointLightComponent;
class UMeshComponent;
class UStaticMeshComponent;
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

// A row of poses that flows on through each of them. The ends hold.
template <int N> struct Beat
{
    double At;
    double To[N];
};
template <int N> TStaticArray<double, N> Flow(TConstArrayView<Beat<N>> Row, double T)
{
    TStaticArray<double, N> Out;
    int I = 0;
    while (I + 1 < Row.Num() && Row[I + 1].At <= T)
        ++I;
    const Beat<N> &A = Row[I], &B = Row[FMath::Min(I + 1, Row.Num() - 1)];
    const Beat<N> &Before = Row[FMath::Max(I - 1, 0)], &After = Row[FMath::Min(I + 2, Row.Num() - 1)];
    const double Span = B.At - A.At;
    for (int K = 0; K < N; ++K)
    {
        if (Span <= 0. || T <= A.At)
        {
            Out[K] = A.To[K];
            continue;
        }
        const double Speed = (B.To[K] - A.To[K]) / Span;
        const auto Turn = [](double P, double Q) { return P * Q <= 0. ? 0. : 2. * P * Q / (P + Q); };
        const double Start = I ? Turn((A.To[K] - Before.To[K]) / (A.At - Before.At), Speed) : 0.;
        const double End = I + 2 < Row.Num() ? Turn(Speed, (After.To[K] - B.To[K]) / (After.At - B.At)) : 0.;
        Out[K] = FMath::CubicInterp(A.To[K], Start * Span, B.To[K], End * Span, (T - A.At) / Span);
    }
    return Out;
}

// Where the camera stands. A focus of zero follows the target.
struct Lens
{
    V Eye = V::ZeroVector, Target = V::ForwardVector;
    double View = 36., Focus = 0., Stop = 2.8, Roll = 0.;
    V Jolt = V::ZeroVector; // The sway of a held camera and any shock, on top of the rest.
};

// How far the fingers have gone to a pose, from zero to one. All at zero grips
// what the hand holds, and hangs relaxed when it is empty.
struct Fingers
{
    double Open = 0., Spread = 0., Point = 0., Pinch = 0., Cradle = 0., Fist = 0., Grip = 0.;
    double Relax = 0., Reach = 0.;
};

struct Actor
{
    // The stride of the hero in play. Theater.cpp sets it before a scene is drafted.
    static inline double StepLength = 160.;
    V Feet = V::ZeroVector;
    double Heading = 0.;           // Degrees. Zero faces +X.
    double Dive = 0.;              // The whole body tipped forward in flight, in degrees.
    double Aloft = 0.;             // One with both boots off the ground, so that they go with the body.
    V Lead = V::ZeroVector, Rear = V::ZeroVector; // Each boot moved to the right, ahead and up from where it stands.
    double LeadToe = 0., RearToe = 0.; // The toes of each boot pointed down, in degrees.
    FRotator Deck = FRotator::ZeroRotator; // How the floor lies that carries the hero, such as a boat at sea.
    FQuat Facing() const { return Deck.Quaternion() * FRotator(0., Heading - 90., Dive).Quaternion(); }
    double Walk = 0., Steps = 0.;  // How much of a walk, and how far into it.
    double Stow = 0.;              // One with the weapon on the back or belt.
    // Which leg carries while the hero stands: 1 the lead leg, -1 the rear, and
    // 0 both, as on guard. Draw the feet together with Gather so the free
    // leg can take the first step.
    double Bear = 0.;
    double Look = 0., Nod = 0.;    // Turn and tip of the head, in degrees.
    double Lean = 0., Gather = 0.; // Bend from the hips, and feet drawn together.
    double Reach = 0.;             // How far the left palm has gone to this place.
    V Palm = V::ZeroVector;
    FRotator Wrist = FRotator::ZeroRotator;
    Fingers Left, Right;           // The left hand and the hand that carries the weapon.
    // How high the ground is near a place, for stairs and rough ground. Without
    // it the boots land on the line that the feet follow.
    TFunction<double(const V &)> Ground;
    double Kneel = 0.;             // Down on the right knee at one.
    double Give = 0.;              // How far the weapon has gone from the right hand's side to this place.
    V Hilt = V::ZeroVector;
    double Slide = 0.;             // How far the hands have gone up a shaft, in centimeters.
    FQuat Steel = FQuat::Identity; // The turn of the weapon there, in the scene.
    double Clasp = 0.;             // The hand turned around what it gives, in degrees.
    bool Bare = false;             // The weapon is no longer with the hero. Give still leads the empty hand.
    // What the body does while it stays in its place. The feet keep theirs.
    V Sway = V::ZeroVector;        // The weight moved ahead, to the right and up.
    double Twist = 0., Bank = 0.;  // The chest turned and tipped to the right, in degrees.
    double Breath = 0.;            // One with a full chest, and minus one when all of it is out.
    double Shrug = 0.;             // The shoulders lifted. Below zero they sink.
    double Tip = 0.;               // The head tipped to the right shoulder, in degrees.
    double Lids = 0.;              // One with the eyes closed.
    double Glance = 0., Raise = 0.; // The eyes to the right and up, as far as they go at one.
    double Gale = 1.;              // How much of the open wind reaches the cloak.
    V Gust = V::ZeroVector;        // More wind, in cm a second, as when the hero rides on something fast.
    const Meadow::Outfit *Gear = nullptr; // Clothes for this scene. Nothing leaves them as they are.
};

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
    double Horizon = 0.; // Where the haze ends, so that a painted sky beyond it stays clear. Zero has no end.
    // Whether what is in the picture shows in wet things. It lags, so something
    // bright that moves fast before water leaves a trail.
    double Mirror = 1.;
};

struct Shot
{
    Lens Camera;
    Actor Hero;
    Actor Guest; // Somebody else who plays along. The scene poses them. See Depths.h.
    Meadow::Figure Body = Meadow::Figure::Rowan; // A prop can meet either hero's hand.
    Mood Light;
    double Dark = 0.; // One covers the picture.
    int Cut = 0;      // A new number is a new angle, with nothing carried over.
    int Sky = 0;      // A new number is another sky, which has to light the set anew.
};

// Who plays in it. Before is what the hero wore when the moment came.
struct Role
{
    Meadow::Outfit Before, Now;
    FString Name;
    int Rank = 0;       // Prestige.
    bool Again = false; // Watched again. Both outfits are what the hero wears today.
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
    double Nearer = 0.; // How much closer to stand to lay a hand on the same thing, waist high.
    explicit Measure(Meadow::Figure Body)
    {
        const Meadow::Physique &Hero = Meadow::Build(Body);
        Taller = Hero.Skull.Z - 201.;
        Face = Hero.Visor.Z - 214.;
        Broad = FMath::Clamp((Hero.GuardArm.X - Hero.SwordArm.X - 36.8) / 17.2, -.6, 1.6);
        Reach = Hero.Reach;
        const double Arm = 93.6 * Reach, Drop = Hero.GuardArm.Z - 127.;
        Nearer = FMath::Clamp(90. - FMath::Sqrt(FMath::Max(0., Arm * Arm - Drop * Drop)) - Hero.GuardArm.Y, -30., 30.);
    }
};

struct Caption
{
    double From, To;
    const TCHAR *Text;
};

// What a scene leaves to the player at its end.
struct Question
{
    const TCHAR *Say, *Yes, *No;
    const TCHAR *Next; // The moment whose scene follows on Yes.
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
        Water,  // The open sea. See OpenSea.h.
        Spume,  // Thrown water on cards that face the camera.
        Heaven  // The inside of a dome with clouds, with the radius of SkyRadius.
    };
    // Places are measured from the middle of the set.
    TFunction<UProceduralMeshComponent *(Mesh &, EPaint, bool Shadow, FTransform Place)> Put;
    // A creature from the road, with a pose and a material of its own. Nothing without its mesh.
    TFunction<UPoseableMeshComponent *(const Bestiary::Form &)> Creature;
    // A model of the Deep, by its name in Content/Deep.
    TFunction<UStaticMeshComponent *(const TCHAR *Name, FTransform Place)> Carving;
    // For a creature, a vision, a trail, a flame, water or a sky.
    TFunction<UMaterialInstanceDynamic *(UMeshComponent *)> Skin;
    TFunction<UPointLightComponent *(V Place, double Radius, FLinearColor Tint, bool Shadow)> Lamp;
};

// The times that a scene was written with, and where the marks of its sequence have
// moved them. Everything between two marks moves along.
struct Script
{
    TArray<TPair<const TCHAR *, double>> Lines;
    TArray<double> At;
    explicit Script(TArray<TPair<const TCHAR *, double>> Written);
    // False when a mark is missing or two of them have changed places.
    bool Read(const TMap<FName, double> &Marks);
    double Story(double Now) const; // The time in the script at this second of the sequence.
    double Now(double Story) const;
};

// How far the hero has walked at each moment of a sequence, read before the draft.
struct Trek
{
    static constexpr double Rate = 240.;
    TArray<double> Walk, Far, Full;
    void Measure(TConstArrayView<V> Feet, TConstArrayView<double> Cuts);
    double Steps(double T) const;
    TArray<double> Footfalls() const; // The seconds at which a boot lands in a walk.
    // The hero as the sequence has them at any second, for what looks back or ahead,
    // such as the trail of a blade.
    TFunction<Actor(double)> Hero;
    TSharedPtr<Trek> Guest; // The same for somebody else who plays along.
};

// A scene plays from a Level Sequence, which has its cameras, hero, light and time.
// Sequence names it, and Dress adds what is made in code. See CINEMATICS.md.
class Film
{
  public:
    virtual ~Film() = default;
    virtual const TCHAR *Sequence() const { return nullptr; }
    // The marks of the sequence, by name, and the way that the hero goes. Called
    // before Draft, so that sets, sound and effects keep to the same times. False
    // when a mark that the scene needs is missing.
    virtual bool Cue(const TMap<FName, double> &Marks, const Trek &Way) { return true; }
    // Contact and effects at this moment. Out already holds what the sequence shows.
    // Below zero the player is away, and the number is how long that has lasted.
    virtual void Dress(double T, Shot &Out) {}
    // Comes first of all. Only a scene that changes clothes needs it.
    virtual void Cast(const Role &) {}
    // Runs beside the game on another thread. Touch nothing but own data.
    virtual void Draft() = 0;
    // The picture is dark while the finished pieces go onto the set.
    virtual void Raise(Set &Stage) = 0;
    // Once the head is in place and before the arms are, so that a hand can meet the head.
    // Headgear is where the helmet sits. It, Palm and Hilt count from the middle of the
    // world here, with District in them. The preview in the editor doesn't call this.
    virtual void AtHead(const FTransform &Headgear, Actor &Hero) {}
    // After Dress, once the hero is in place. Effects that hold on to a hand, a boot
    // or the weapon start here. Joint gives a bone of the hero on the set.
    virtual void Posed(TFunctionRef<V(FName)> Joint, const FTransform &Weapon) {}
    // The camera, hero and light of a study without a sequence. SceneImport.cpp turns
    // them into a sequence, with a mark for each of the Times.
    virtual void Play(double T, Shot &Out) {}
    virtual TMap<FString, double> Times() const { return {}; }
    // The last picture holds from here, moving, for as long as it is needed.
    virtual double Length() const = 0;
    virtual TConstArrayView<Caption> Captions() const = 0;
    virtual const TCHAR *Title() const = 0;
    virtual double TitleAt() const = 0;
    // The middle of the title in a picture 1600 wide.
    virtual double TitleX() const { return 1236.; }
    // True when the scene is worth playing by itself for a player who reduced motion.
    // The others give way to their card and wait in Watch Again.
    virtual bool Calm() const { return false; }
    // True for a scene on the road, with zero in its middle. The road keeps its light,
    // and Mood::Sun and Mood::Sky only say how much of it there is. When it ends, the
    // game goes on under the same camera, so the last picture is the ordinary one.
    virtual bool OnRoad() const { return false; }
    // From here on the hero of the running game is in that picture, with whoever they fight.
    virtual bool Live(double T) const { return false; }
    // Set before Draft for a player who reduced motion. The camera already holds
    // still in the hand. Leave out flashes and shocks as well.
    bool Gentle = false;
    // Only a short transition. It ends by itself or at the card that belongs to
    // it, any key ends it sooner, and it never waits for anybody.
    virtual bool Passing() const { return false; }
    // Stereo samples, made in Draft.
    TArray<int16> Sound;
    // A long scene only drafts its beginning, and makes the rest while that
    // plays. The picture and the sound wait at a time that is not ready yet.
    virtual bool Ready(double T) const { return true; }
    // The next samples after Sound, once there are some.
    virtual bool More(TArray<int16> &Next) { return false; }
    // Comes back when nothing is left to make.
    virtual void Settle() {}
    // True until then. Nobody has to wait for a scene that they have left.
    virtual bool Working() const { return false; }
    // With a question, the last picture stays until the player has answered. Yes leads
    // to the scene that it names. To skip this one leads to the question.
    virtual const Question *Ask() const { return nullptr; }
};

class Reel; // Plays a Level Sequence. See Reel.h.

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
TConstArrayView<const Billing *> Bills();
const Billing *Find(const FString &Moment);
// Who shows a moment: a scene here, another part of the game, or nobody yet.
enum class EOwner : uint8
{
    Nobody,
    Theater,
    Elsewhere
};
EOwner Owner(const FString &Moment);
// The moment that the open card tells of, or nothing.
FString CardOn(const TSharedPtr<FJsonObject> &Frame);
// True once this picture has reached the moment with that number.
bool Heard(const TSharedPtr<FJsonObject> &Frame, int Number);
#if WITH_EDITOR
bool ImportScene(const FString &Name);
#endif

inline constexpr int SampleRate = 48000;
// Far from the road and from every other set.
inline const V District(0., 61000., 0.);
// How far away a painted sky stands.
inline constexpr double SkyRadius = 240000.;

// The feathers at the temples of a hero who has ascended.
void AscensionCrest(Meadow::Mesh &Headgear, const Meadow::Outfit &Gear);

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

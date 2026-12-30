#pragma once

#include "Cinema.h"
#include "GameFramework/Actor.h"
#include "SceneCast.generated.h"

// What a Level Sequence moves in a scene besides its cameras. Both are marks
// without a picture of their own: the game reads them and poses the player's
// own hero and its own lights. Reel.cpp plays the sequence.

// Where the hero stands and what they do. The place and heading of the actor are
// those of the hero. Steps and hand contact are worked out in code, because they
// differ from hero to hero.
UCLASS(NotPlaceable)
class AQuestSceneHero : public AActor
{
    GENERATED_BODY()

  public:
    AQuestSceneHero();
    UPROPERTY(EditAnywhere, Interp, Category = "Hero") double Walk = 0.;
    UPROPERTY(EditAnywhere, Interp, Category = "Hero") double Stow = 0.;
    UPROPERTY(EditAnywhere, Interp, Category = "Hero") double Bear = 0.;
    UPROPERTY(EditAnywhere, Interp, Category = "Hero") double Look = 0.;
    UPROPERTY(EditAnywhere, Interp, Category = "Hero") double Nod = 0.;
    UPROPERTY(EditAnywhere, Interp, Category = "Hero") double Lean = 0.;
    UPROPERTY(EditAnywhere, Interp, Category = "Hero") double Gather = 0.;
    UPROPERTY(EditAnywhere, Interp, Category = "Hero") double Reach = 0.;
    // One with the right knee on the ground.
    UPROPERTY(EditAnywhere, Interp, Category = "Hero") double Kneel = 0.;
    // The whole body tipped forward in a leap, and one with both boots off the ground.
    UPROPERTY(EditAnywhere, Interp, Category = "Hero") double Dive = 0.;
    UPROPERTY(EditAnywhere, Interp, Category = "Hero") double Aloft = 0.;
    // Each boot moved to the right, ahead and up from where it stands.
    UPROPERTY(EditAnywhere, Interp, Category = "Hero") FVector Lead = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, Interp, Category = "Hero") FVector Rear = FVector::ZeroVector;
    // The toes of each boot pointed down.
    UPROPERTY(EditAnywhere, Interp, Category = "Hero") double LeadToe = 0.;
    UPROPERTY(EditAnywhere, Interp, Category = "Hero") double RearToe = 0.;
    // What the body does in its place. The feet keep theirs.
    UPROPERTY(EditAnywhere, Interp, Category = "Body") double Twist = 0.;
    UPROPERTY(EditAnywhere, Interp, Category = "Body") double Bank = 0.;
    UPROPERTY(EditAnywhere, Interp, Category = "Body") double Breath = 0.;
    UPROPERTY(EditAnywhere, Interp, Category = "Body") double Shrug = 0.;
    // The weight moved ahead, to the right and up.
    UPROPERTY(EditAnywhere, Interp, Category = "Body") FVector Sway = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, Interp, Category = "Face") double Tip = 0.;
    UPROPERTY(EditAnywhere, Interp, Category = "Face") double Lids = 0.;
    UPROPERTY(EditAnywhere, Interp, Category = "Face") double Glance = 0.;
    UPROPERTY(EditAnywhere, Interp, Category = "Face") double Raise = 0.;
    // The place on the set that the left palm reaches for.
    UPROPERTY(EditAnywhere, Interp, Category = "Hero") FVector Palm = FVector::ZeroVector;
};

// The light and air of the scene, in the numbers of Cinema::Mood.
UCLASS(NotPlaceable)
class AQuestSceneLight : public AActor
{
    GENERATED_BODY()

  public:
    AQuestSceneLight();
    UPROPERTY(EditAnywhere, Interp, Category = "Light") double Sun = 5.6;
    UPROPERTY(EditAnywhere, Interp, Category = "Light") double SunYaw = 108.;
    UPROPERTY(EditAnywhere, Interp, Category = "Light") double SunPitch = -22.;
    UPROPERTY(EditAnywhere, Interp, Category = "Light") double Sky = .7;
    UPROPERTY(EditAnywhere, Interp, Category = "Light") double Shadows = 4900.;
    UPROPERTY(EditAnywhere, Interp, Category = "Light") double Face = 2.;
    UPROPERTY(EditAnywhere, Interp, Category = "Light") double Rim = 4.;
    UPROPERTY(EditAnywhere, Interp, Category = "Light") double Bounce = 1.;
    UPROPERTY(EditAnywhere, Interp, Category = "Light") double Fill = 1.4;
    UPROPERTY(EditAnywhere, Interp, Category = "Air") double Veil = 1200.;
    UPROPERTY(EditAnywhere, Interp, Category = "Air") double Density = .09;
    UPROPERTY(EditAnywhere, Interp, Category = "Air") double Haze = .4;
    UPROPERTY(EditAnywhere, Interp, Category = "Picture") double Bloom = .3;
    UPROPERTY(EditAnywhere, Interp, Category = "Picture") double Vignette = .42;
    UPROPERTY(EditAnywhere, Interp, Category = "Light") FLinearColor SunTint;
    UPROPERTY(EditAnywhere, Interp, Category = "Light") FLinearColor RimTint;
    UPROPERTY(EditAnywhere, Interp, Category = "Light") FLinearColor BounceTint;
    UPROPERTY(EditAnywhere, Interp, Category = "Air") FLinearColor Air;
};

namespace Cinema
{
// One number that a sequence may move, on both sides, and how far a converted
// curve may stray from it.
template <class TMark, class TOwn, class TValue = double> struct Dial
{
    const TCHAR *Name;
    TValue TMark::*On;
    TValue TOwn::*Of;
    double Loose;
};
TConstArrayView<Dial<AQuestSceneHero, Actor>> HeroDials();
TConstArrayView<Dial<AQuestSceneLight, Mood>> LightDials();
TConstArrayView<Dial<AQuestSceneLight, Mood, FLinearColor>> TintDials();
} // namespace Cinema

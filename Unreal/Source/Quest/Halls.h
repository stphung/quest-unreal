#pragma once
#include "CoreMinimal.h"

class AActor;
class UActorComponent;
class ULocalLightComponent;
class UMaterialInstanceDynamic;
class UStaticMesh;
class UStaticMeshComponent;
class UPointLightComponent;
struct FStreamableHandle;

// The Deep's halls as Tools/deep_set.py carves them. Each comes in ten rooms, a
// far view and the root. The far view also knows where every lamp of the hall
// hangs, so that the picture in Blender and the game share one set of lights.
namespace Carved
{
constexpr int Rooms = 10;
// Read from the name of a socket. Kit.Lamp in Tools/deepset writes it.
struct FLamp
{
    FVector At = FVector::ZeroVector, Way = FVector::ForwardVector;
    FLinearColor Color = FLinearColor::White;
    TCHAR Role = 'L'; // L lamp, F flame, K key, W window, A star of the hall, C core, G the hidden card.
    int Kind = 0;     // Point, spot or window.
    double Power = 0, Size = 0, Wide = 0, Tall = 0;
    bool Shadow = true;
};
bool Read(const FString &Socket, FLamp &Out);

struct FMood
{
    // How far this layer is known, what its core gives, and how much the root burns.
    double Known = 1, Core = 0, Heat = 1, Clock = 0;
    double Near = 1; // All of its lamps. A scene dims a hall before it shows something bright.
    // Where the fire inside the root is on its way up, and how strong. It leaves a tail below.
    double Front = 0, Blaze = 0;
    FLinearColor Ember = FLinearColor(1, .27f, .05f);
    FLinearColor Wash = FLinearColor::White; // Over what lies far behind the arches.
};
class FHallSet
{
  public:
    // The components belong to the stage. Parts gets each one, for its owner to keep.
    void Make(AActor *Stage, TArray<TObjectPtr<UActorComponent>> &Parts);
    // True as soon as the hall stands at this place. It is read in the background unless `Now`.
    // `Vista` is what lies behind its arches. It is taller than one floor. `Lit` are the two posts beside the shaft.
    bool Show(int Layer, FVector At, bool Now, bool Vista = true, bool Lit = true);
    void Hide();
    void Light(const FMood &Mood);
    TConstArrayView<FLamp> Sources() const { return Lamps; }
    int Layer() const
    {
        return Shown;
    }

  private:
    AActor *Owner = nullptr;
    TArray<TObjectPtr<UActorComponent>> *Kept = nullptr;
    TArray<UStaticMeshComponent *> Pieces;
    TArray<ULocalLightComponent *> Lights;
    TArray<FLamp> Lamps;
    UMaterialInstanceDynamic *Bark = nullptr, *Stone = nullptr, *Paper = nullptr;
    UStaticMeshComponent *Card = nullptr; // Nobody sees it. It gives light back where the front wall is missing.
    FLinearColor Shine = FLinearColor::Black;
    int Shown = MIN_int32;
    FVector Place = FVector::ZeroVector;
    void Hang();
};
// One model that stands alone: the hoist, a building, a stone of a seal.
struct FProp
{
    UStaticMeshComponent *Body = nullptr;
    UMaterialInstanceDynamic *Skin = nullptr;
    // `Works` is for what goes up part by part, or opens from its middle.
    void Make(AActor *Stage, TArray<TObjectPtr<UActorComponent>> &Parts, const TCHAR *Name = nullptr, bool Works = false);
    // The name of a model in Content/Deep. Nothing takes it away.
    bool Wear(const FString &Name);
    void Put(FVector At, FRotator Turn = FRotator::ZeroRotator, FVector Size = FVector::OneVector);
    // Parts whose turn is over `Part` are not there yet.
    void Stage(double Part);
    void Glow(double Heat, FLinearColor Ember);
    void Sleep(double Part); // From its own colors to grey stone.

  private:
    FString Worn;
};
// Read a model in the background, long before somebody wears it. It stays until Forget.
void Want(const FString &Name);
// The four plots of one floor.
class FYard
{
  public:
    void Make(AActor *Stage, TArray<TObjectPtr<UActorComponent>> &Parts);
    // Bit I: building I stands. Bit I + 4: only pegs show where it could.
    // One of them may be going up, with a scaffold around it.
    void Show(int Tier, FVector Floor, int Works, int Growing, double Growth, double Bright);
    void Hide();

  private:
    FProp Houses[4], Scaffold;
    UPointLightComponent *Lamps[4];
};
// Read a layer before anybody sees it. The last few stay in memory.
void Prepare(int Layer);
bool Exists(int Layer);
bool Ready(int Layer);
void Forget();
} // namespace Carved

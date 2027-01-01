#pragma once
#include "CoreMinimal.h"
#include "GameplayAssets.h"

class AActor;
class UActorComponent;
class ULocalLightComponent;
class UMaterialInstanceDynamic;
class UStaticMesh;
class UStaticMeshComponent;
class UPointLightComponent;
class UMaterialInterface;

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
// One per Deep stage. Components belong to that stage and outlive the
// bindings. A second world never shares the first one's leases or requests.
class FStock
{
  public:
    bool Open();
    bool Streaming() const;
    void Close();
    QuestAssets::EState Prepare(int Layer);
    bool Ready(int Layer);
    void Want(const FString &Name);
    void Apply();
    bool Wear(UStaticMeshComponent *Body, const FString &Name);
    QuestAssets::TRequest<UMaterialInterface> Materials;
    QuestAssets::TRequest<UStaticMesh> Card;

  private:
    friend class FHallSet;
    friend struct FProp;
#if WITH_DEV_AUTOMATION_TESTS
    friend class FQuestStoneRelief;
#endif
    struct FShelf
    {
        QuestAssets::TRequest<UStaticMesh> Room;
        uint64 Used = 0;
    };
    TMap<int, FShelf> Shelves;
    TMap<FString, QuestAssets::TRequest<UStaticMesh>> Props;
    struct FBinding
    {
        FString Name;
        bool Works = false;
    };
    TMap<UStaticMeshComponent *, FBinding> Bound;
    TMap<UStaticMeshComponent *, FString> Pending;
    uint64 Turn = 0;
};

class FHallSet
{
  public:
    // The components belong to the stage. Parts gets each one, for its owner to keep.
    void Make(FStock &Stock, AActor *Stage, TArray<TObjectPtr<UActorComponent>> &Parts);
    // True as soon as the hall stands at this place. A pending or partial room never replaces it.
    // `Vista` is what lies behind its arches. It is taller than one floor. `Lit` are the two posts beside the shaft.
    bool Show(int Layer, FVector At, bool Vista = true, bool Lit = true);
    void Hide();
    void Clear();
    void Light(const FMood &Mood);
    TConstArrayView<FLamp> Sources() const { return Lamps; }
    int Layer() const
    {
        return Shown;
    }

  private:
    FStock *Store = nullptr;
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
    UMaterialInstanceDynamic *Skin() const;
    // `Works` is for what goes up part by part, or opens from its middle.
    void Make(FStock &Stock, AActor *Stage, TArray<TObjectPtr<UActorComponent>> &Parts, const TCHAR *Name = nullptr, bool Works = false);
    // A cinematic brings its own material and mesh.
    void Build(AActor *Stage, TArray<TObjectPtr<UActorComponent>> &Parts, UMaterialInterface *Material);
    // The name of a model in Content/Deep. Nothing takes it away.
    bool Wear(const FString &Name);
    void Put(FVector At, FRotator Turn = FRotator::ZeroRotator, FVector Size = FVector::OneVector);
    // Parts whose turn is over `Part` are not there yet.
    void Stage(double Part);
    void Glow(double Heat, FLinearColor Ember);
    void Sleep(double Part); // From its own colors to grey stone.

  private:
    FStock *Store = nullptr;
};
// The four plots of one floor.
class FYard
{
  public:
    void Make(FStock &Stock, AActor *Stage, TArray<TObjectPtr<UActorComponent>> &Parts);
    // Bit I: building I stands. Bit I + 4: only pegs show where it could.
    // One of them may be going up, with a scaffold around it.
    void Show(int Tier, FVector Floor, int Works, int Growing, double Growth, double Bright);
    void Hide();

  private:
    FProp Houses[4], Scaffold;
    UPointLightComponent *Lamps[4];
};
} // namespace Carved

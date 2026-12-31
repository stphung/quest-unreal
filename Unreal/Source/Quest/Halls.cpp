#include "Halls.h"
#include "Taproot.h"
#include "Components/LocalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Tests/AutomationCommon.h"
#endif

namespace Carved
{
namespace
{
constexpr int Whole = Rooms + 5, Far = Rooms, Trunk = Rooms + 1, Posts = Rooms + 2, Flank = Rooms + 3;
constexpr int Most = 10; // The ride home asks for the halls of five cores and the five around the hoist.
const TCHAR *Tiers[] = {TEXT("Shallows"), TEXT("Warrens"), TEXT("Hollows"), TEXT("Reach"), TEXT("Abyss"), TEXT("Void")};
struct FShelf
{
    TSharedPtr<FStreamableHandle> Handle;
    uint64 Used = 0;
};
TMap<int, FShelf> Shelves;
TMap<FString, TSharedPtr<FStreamableHandle>> Wanted;
uint64 Turn = 0;

FString Named(int Layer, int Index)
{
    if (Index == Trunk)
        return TEXT("/Game/Deep/DeepRoot.DeepRoot");
    if (Index == Posts)
        return TEXT("/Game/Deep/DeepPosts.DeepPosts");
    // The rock on both sides of a hall. All halls of a region share it.
    if (Index >= Flank)
    {
        const TCHAR *Tier = Tiers[Layer < 4 ? 0 : Layer < 8 ? 1 : Layer < 13 ? 2 : Layer < 19 ? 3 : Layer < 26 ? 4 : 5];
        return FString::Printf(TEXT("/Game/Deep/DeepFlank%s.DeepFlank%s"), Tier, Tier);
    }
    FString Name = FString::Printf(TEXT("DeepFar%02d"), Layer);
    if (Index < Rooms)
        Name = FString::Printf(TEXT("DeepHall%02d%s%c"), Layer, Index < Rooms / 2 ? TEXT("Floor") : TEXT("Wall"), 'A' + Index % (Rooms / 2));
    return FString::Printf(TEXT("/Game/Deep/%s.%s"), *Name, *Name);
}
double Strength(const FLamp &Lamp)
{
    return Lamp.Power / (Lamp.Kind == 2 ? UE_DOUBLE_PI : 4 * UE_DOUBLE_PI);
}
double Number(FString Text)
{
    const bool Minus = Text.RemoveFromStart(TEXT("m"), ESearchCase::CaseSensitive);
    return FCString::Atod(*Text) * (Minus ? -1 : 1);
}
} // namespace

bool Read(const FString &Socket, FLamp &Out)
{
    TArray<FString> Part;
    Socket.ParseIntoArray(Part, TEXT("_"));
    // role, kind, number, color, power, size, way (3), width, height, shadow
    if (Part.Num() != 12 || Part[0].Len() != 1)
        return false;
    static const TCHAR *Kinds[] = {TEXT("Lamp"), TEXT("Beam"), TEXT("Pane")};
    Out.Kind = -1;
    for (int I = 0; I < 3; ++I)
        if (Part[1].Equals(Kinds[I], ESearchCase::IgnoreCase))
            Out.Kind = I;
    if (Out.Kind < 0)
        return false;
    Out.Role = FChar::ToUpper(Part[0][0]);
    const uint32 Hue = FParse::HexNumber(*Part[3]);
    Out.Color = FLinearColor::FromSRGBColor(FColor(Hue >> 16, Hue >> 8, Hue, 255));
    Out.Power = Number(Part[4]) / 10;
    Out.Size = Number(Part[5]);
    Out.Way = FVector(Number(Part[6]), Number(Part[7]), Number(Part[8])).GetSafeNormal();
    Out.Wide = Number(Part[9]);
    Out.Tall = Number(Part[10]);
    Out.Shadow = Number(Part[11]) > 0;
    return true;
}

bool Exists(int Layer)
{
    static TMap<int, bool> Known;
    if (const bool *Found = Known.Find(Layer))
        return *Found;
    return Known.Add(Layer, FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(Named(Layer, Far))));
}

bool Ready(int Layer)
{
    const auto *Shelf = Shelves.Find(Layer);
    return !Exists(Layer) || (Shelf && Shelf->Handle && Shelf->Handle->HasLoadCompleted());
}

void Prepare(int Layer)
{
    if (!Exists(Layer))
        return;
    auto &Shelf = Shelves.FindOrAdd(Layer);
    Shelf.Used = ++Turn;
    if (!Shelf.Handle)
    {
        TArray<FSoftObjectPath> Parts;
        for (int I = 0; I < Whole; ++I)
            Parts.Add(FSoftObjectPath(Named(Layer, I)));
        Shelf.Handle = UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(Parts), FStreamableDelegate(), FStreamableManager::AsyncLoadHighPriority);
    }
    while (Shelves.Num() > Most)
    {
        int Oldest = Layer;
        uint64 Least = MAX_uint64;
        for (const auto &Pair : Shelves)
            if (Pair.Value.Used < Least)
            {
                Least = Pair.Value.Used;
                Oldest = Pair.Key;
            }
        Shelves.Remove(Oldest);
    }
}

void Forget()
{
    Shelves.Reset();
    Wanted.Reset();
}

void Want(const FString &Name)
{
    auto &Handle = Wanted.FindOrAdd(Name);
    if (!Handle)
        Handle = UAssetManager::GetStreamableManager().RequestAsyncLoad(FSoftObjectPath(FString::Printf(TEXT("/Game/Deep/%s.%s"), *Name, *Name)));
}

void FProp::Make(AActor *Stage, TArray<TObjectPtr<UActorComponent>> &Parts, const TCHAR *Name, bool Works)
{
    Skin = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, Works ? TEXT("/Game/M_DeepWorks.M_DeepWorks") : TEXT("/Game/M_Deep.M_Deep")), Stage);
    Body = NewObject<UStaticMeshComponent>(Stage);
    Body->SetMobility(EComponentMobility::Movable);
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Body->SetMaterial(0, Skin);
    Body->SetVisibility(false);
    Body->RegisterComponent();
    Parts.Add(Body);
    if (Name)
        Wear(Name);
}

bool FProp::Wear(const FString &Name)
{
    if (Worn != Name)
    {
        Worn = Name;
        auto *Mesh = Name.IsEmpty() ? nullptr : LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Deep/%s.%s"), *Name, *Name));
        if (!Mesh && !Name.IsEmpty())
            UE_LOG(LogTemp, Error, TEXT("The Deep misses %s"), *Name);
        Body->SetStaticMesh(Mesh);
    }
    return Body->GetStaticMesh() != nullptr;
}

void FProp::Put(FVector At, FRotator Way, FVector Size)
{
    Body->SetWorldTransform(FTransform(Way, At, Size));
    Body->SetVisibility(true);
}

void FProp::Stage(double Part)
{
    Skin->SetScalarParameterValue(TEXT("Stage"), Part);
}

void FProp::Glow(double Heat, FLinearColor Ember)
{
    Skin->SetScalarParameterValue(TEXT("Heat"), Heat);
    Skin->SetVectorParameterValue(TEXT("Ember"), Ember);
}

void FProp::Sleep(double Part)
{
    Skin->SetScalarParameterValue(TEXT("Sleep"), Part);
}

void FYard::Make(AActor *Stage, TArray<TObjectPtr<UActorComponent>> &Parts)
{
    for (int I = 0; I < 4; ++I)
    {
        Houses[I].Make(Stage, Parts, nullptr, true);
        auto *Lamp = Lamps[I] = NewObject<UPointLightComponent>(Stage);
        Lamp->SetMobility(EComponentMobility::Movable);
        Lamp->SetIntensityUnits(ELightUnits::Candelas);
        Lamp->SetCastShadows(false);
        Lamp->SetSourceRadius(12);
        Lamp->SetAttenuationRadius(380);
        Lamp->SetVolumetricScatteringIntensity(0);
        Lamp->SetLightingChannels(true, true, false);
        Lamp->SetVisibility(false);
        Lamp->RegisterComponent();
        Parts.Add(Lamp);
    }
    Scaffold.Make(Stage, Parts, nullptr, true);
}

void FYard::Show(int Tier, FVector Floor, int Works, int Growing, double Growth, double Bright)
{
    static const TCHAR *Kinds[] = {TEXT("Outpost"), TEXT("Cache"), TEXT("Watchtower"), TEXT("Bridge")};
    // Where works.py hangs the lantern of each, and the color behind its glass.
    static const FVector Hooks[] = {{-104, 40, 104}, {-84, 64, 112}, {-66, 0, 366}, {-88, 0, 92}};
    static const uint32 Hues[] = {0xffc06a, 0xffd07a, 0xffc890, 0xffd8a0, 0xffd9a8, 0xffe8d0};
    for (int I = 0; I < 4; ++I)
    {
        const bool Up = I == Growing, Stands = Works >> I & 1, Pegs = Works >> (I + 4) & 1;
        const bool There = (Up || Stands || Pegs) &&
                           Houses[I].Wear(FString::Printf(TEXT("Deep%s%s"), Kinds[I], Up || Stands ? Tiers[Tier] : TEXT("Plot")));
        const FVector At = Floor + Taproot::Plot(I);
        Houses[I].Body->SetVisibility(There);
        Houses[I].Body->SetWorldLocation(At);
        Houses[I].Stage(Up ? Growth : 2);
        // The last thing to go up is the lamp.
        const double Shine = There && Bright > 0 ? (Stands && !Up ? 1. : Up ? FMath::SmoothStep(.95, 1., Growth) : 0.) : 0.;
        Lamps[I]->SetVisibility(Shine > 0);
        Lamps[I]->SetWorldLocation(At + Hooks[I]);
        Lamps[I]->SetLightColor(FLinearColor::FromSRGBColor(FColor(Hues[Tier] >> 16, Hues[Tier] >> 8, Hues[Tier])));
        Lamps[I]->SetIntensity(5.5 * Shine * Bright);
    }
    const bool Busy = Growing >= 0 && Growth < 1 && Scaffold.Wear(FString::Printf(TEXT("Deep%sScaffold"), Kinds[Growing]));
    Scaffold.Body->SetVisibility(Busy);
    if (Busy)
    {
        Scaffold.Body->SetWorldLocation(Floor + Taproot::Plot(Growing));
        // It is up when a third of the work is done, and what it holds grows inside it.
        Scaffold.Stage(.03 + Growth / .34);
    }
}

void FYard::Hide()
{
    for (int I = 0; I < 4; ++I)
    {
        Houses[I].Body->SetVisibility(false);
        Lamps[I]->SetVisibility(false);
    }
    Scaffold.Body->SetVisibility(false);
}

void FHallSet::Make(AActor *Stage, TArray<TObjectPtr<UActorComponent>> &Parts)
{
    Owner = Stage;
    Kept = &Parts;
    auto *Skin = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/M_Deep.M_Deep"));
    Stone = UMaterialInstanceDynamic::Create(Skin, Stage);
    Bark = UMaterialInstanceDynamic::Create(Skin, Stage);
    for (int I = 0; I < Whole; ++I)
    {
        auto *Piece = NewObject<UStaticMeshComponent>(Stage);
        Piece->SetMobility(EComponentMobility::Movable);
        Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        // The far view would stand between the key light and the arches.
        Piece->SetCastShadow(I != Far);
        // It was made for the right side. The left one is its mirror image.
        if (I > Flank)
            Piece->SetRelativeScale3D(FVector(1, -1, 1));
        // The override also keeps the material alive.
        Piece->SetMaterial(0, I == Trunk ? Bark : Stone);
        Piece->SetVisibility(false);
        Piece->RegisterComponent();
        // Behind the hall is a place of its own, with one light for all of it.
        Piece->SetLightingChannels(I != Far, false, I == Far);
        Parts.Add(Piece);
        Pieces.Add(Piece);
    }
    Paper = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/M_DeepCard.M_DeepCard")), Stage);
    Card = NewObject<UStaticMeshComponent>(Stage);
    Card->SetMobility(EComponentMobility::Movable);
    Card->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Card->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Deep/DeepCard.DeepCard")));
    Card->SetMaterial(0, Paper);
    Card->SetCastShadow(false);
    Card->SetCastHiddenShadow(false);
    Card->SetHiddenInGame(true);
    Card->SetAffectDynamicIndirectLighting(true);
    Card->SetAffectIndirectLightingWhileHidden(true);
    Card->SetVisibility(false);
    Card->RegisterComponent();
    Parts.Add(Card);
}

bool FHallSet::Show(int Layer, FVector At, bool Now, bool Vista, bool Lit)
{
    if (Shown != Layer)
    {
        Prepare(Layer);
        auto *Shelf = Shelves.Find(Layer);
        if (!Shelf || !Shelf->Handle)
            return false;
        if (!Shelf->Handle->HasLoadCompleted())
        {
            if (!Now)
                return false;
            Shelf->Handle->WaitUntilComplete();
        }
        for (int I = 0; I < Whole; ++I)
        {
            auto *Mesh = LoadObject<UStaticMesh>(nullptr, *Named(Layer, I));
            if (!Mesh)
                UE_LOG(LogTemp, Error, TEXT("The Deep misses %s"), *Named(Layer, I));
            Pieces[I]->SetStaticMesh(Mesh);
            // DeepFar02 has masonry and a wear-free sky. Reset M_Deep's
            // StoneRelief on reuse, including when the next mesh is missing.
            const bool StoneRelief = Mesh && I == Far && Layer == 2;
            Pieces[I]->SetCustomPrimitiveDataFloat(0, StoneRelief ? 1.f : 0.f);
        }
        Shown = Layer;
        Hang();
        Place = At + FVector(1, 0, 0);
    }
    if (Place != At)
    {
        Place = At;
        for (auto *Piece : Pieces)
            Piece->SetWorldLocation(At);
        Card->SetWorldLocation(At);
        for (int I = 0; I < Lights.Num(); ++I)
            Lights[I]->SetWorldLocationAndRotation(At + Lamps[I].At, Lamps[I].Way.Rotation());
    }
    for (int I = 0; I < Whole; ++I)
        Pieces[I]->SetVisibility(I == Far ? Vista : I != Posts || Lit);
    Card->SetVisibility(true);
    return true;
}

void FHallSet::Hide()
{
    for (auto *Piece : Pieces)
        Piece->SetVisibility(false);
    Card->SetVisibility(false);
    for (auto *One : Lights)
        One->SetVisibility(false);
}

void FHallSet::Hang()
{
    for (auto *Old : Lights)
    {
        Kept->Remove(Old);
        Old->DestroyComponent();
    }
    Lights.Reset();
    Lamps.Reset();
    const UStaticMesh *View = Pieces[Far]->GetStaticMesh();
    if (!View)
        return;
    for (const UStaticMeshSocket *Socket : View->Sockets)
    {
        FLamp Lamp;
        if (!Read(Socket->SocketName.ToString(), Lamp))
        {
            UE_LOG(LogTemp, Error, TEXT("Layer %d of the Deep has a lamp that nobody can read: %s"), Shown, *Socket->SocketName.ToString());
            continue;
        }
        Lamp.At = Socket->RelativeLocation;
        if (Lamp.Role == 'G')
        {
            // Lumen brings less of it around the corners than the path tracer in Blender does.
            Shine = Lamp.Color * float(Lamp.Power / 100 * 2.8);
            Paper->SetScalarParameterValue(TEXT("Paint"), Lamp.Size / 1000);
            continue;
        }
        ULocalLightComponent *One;
        if (Lamp.Kind == 2)
        {
            auto *Pane = NewObject<URectLightComponent>(Owner);
            Pane->SetSourceWidth(Lamp.Tall);
            Pane->SetSourceHeight(Lamp.Wide);
            Pane->SetBarnDoorAngle(88);
            One = Pane;
        }
        else
        {
            auto *Bulb = Lamp.Kind == 1 ? NewObject<USpotLightComponent>(Owner) : NewObject<UPointLightComponent>(Owner);
            Bulb->SetSourceRadius(Lamp.Size);
            if (auto *Beam = Cast<USpotLightComponent>(Bulb))
            {
                Beam->SetOuterConeAngle(Lamp.Wide / 2);
                Beam->SetInnerConeAngle(Lamp.Wide / 2 * (1 - Lamp.Tall / 100));
            }
            One = Bulb;
        }
        One->SetMobility(EComponentMobility::Movable);
        One->SetIntensityUnits(ELightUnits::Candelas);
        One->SetLightColor(Lamp.Color);
        One->SetCastShadows(Lamp.Shadow);
        // A lamp makes an island. Only the key reaches through the whole hall.
        const bool Key = Lamp.Role == 'K', Window = Lamp.Role == 'W';
        One->SetAttenuationRadius(Key ? 2400 : FMath::Clamp(100 * FMath::Sqrt(Strength(Lamp) / .25), 200., 1400.));
        One->SetLightingChannels(true, true, false);
        One->SetSpecularScale(Key ? .8f : Window ? .5f : 1.f);
        // Light that changes leaves trails in the air, so only the steady key draws a shaft.
        One->SetVolumetricScatteringIntensity(Key ? 1 : 0);
        One->RegisterComponent();
        Kept->Add(One);
        Lights.Add(One);
        Lamps.Add(Lamp);
    }
}

void FHallSet::Light(const FMood &Mood)
{
    for (int I = 0; I < Lights.Num(); ++I)
    {
        const FLamp &Lamp = Lamps[I];
        const double T = Mood.Clock + I * 1.7;
        double Part = Mood.Near;
        // A small flame flickers four times a second, and wanders with the draft.
        if (Lamp.Role == 'F')
            Part *= (.45 + .55 * Mood.Known) * (1 + .04 * FMath::Sin(T * 27) + .04 * FMath::Sin(T * 6.9) + .02 * FMath::Sin(T * 42));
        else if (Lamp.Role == 'L')
            Part *= .55 + .45 * Mood.Known;
        else if (Lamp.Role == 'C')
            Part *= Mood.Core * (1 + .06 * FMath::Sin(T * 1.7));
        const double Candela = Strength(Lamp) * Part;
        Lights[I]->SetVisibility(Candela > .001);
        Lights[I]->SetIntensity(Candela);
    }
    Paper->SetVectorParameterValue(TEXT("Glow"), Shine * Mood.Wash * float(Mood.Near));
    Bark->SetVectorParameterValue(TEXT("Ember"), Mood.Ember);
    Bark->SetScalarParameterValue(TEXT("Heat"), Mood.Heat);
    Bark->SetScalarParameterValue(TEXT("Front"), Mood.Front);
    Bark->SetScalarParameterValue(TEXT("Blaze"), Mood.Blaze);
    Stone->SetVectorParameterValue(TEXT("Ember"), Mood.Ember);
    Stone->SetScalarParameterValue(TEXT("Heat"), Mood.Core);
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestStoneRelief, "Quest.Environment.StoneRelief",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestStoneRelief::RunTest(const FString &Parameters)
{
    // Exercise the real component pool without evicting the editor's loaded halls.
    TGuardValue<decltype(Shelves)> KeepShelves(Shelves, {});
    TGuardValue<uint64> KeepTurn(Turn, 0);
    FTestWorldWrapper World;
    if (!World.CreateTestWorld(EWorldType::EditorPreview))
    {
        World.ForwardErrorMessages(this);
        return false;
    }
    AActor *Stage = World.GetTestWorld()->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Hall stage"), Stage))
        return false;

    TArray<TObjectPtr<UActorComponent>> Parts;
    FHallSet Hall;
    Hall.Make(Stage, Parts);
    FProp Winch, Outpost;
    Winch.Make(Stage, Parts, TEXT("DeepCampWinch"));
    Outpost.Make(Stage, Parts, TEXT("DeepOutpostShallows"), true);
    UStaticMeshComponent *Backdrop = nullptr;
    for (int Layer : {2, 3, 2})
    {
        const FName Expected(*FString::Printf(TEXT("DeepFar%02d"), Layer));
        if (!TestTrue(Expected.ToString(), Hall.Show(Layer, FVector::ZeroVector, true)))
            return false;
        int32 Views = 0;
        for (UActorComponent *Part : Parts)
        {
            auto *Piece = Cast<UStaticMeshComponent>(Part);
            if (!Piece)
                continue;
            const UStaticMesh *Mesh = Piece->GetStaticMesh();
            if (!TestNotNull(Piece->GetName(), Mesh))
                return false;
            if (Mesh->GetFName() == Expected)
            {
                ++Views;
                if (Backdrop)
                    TestTrue(TEXT("The same component changed halls"), Backdrop == Piece);
                Backdrop = Piece;
            }
            const bool UsesStone = Piece != Outpost.Body && Mesh->GetFName() != TEXT("DeepCard");
            TestEqual(Mesh->GetName() + TEXT(" relief slot"),
                      Piece->GetCustomPrimitiveDataIndexForScalarParameter(TEXT("StoneRelief")), UsesStone ? 0 : INDEX_NONE);
            const auto &Data = Piece->GetCustomPrimitiveData().Data;
            TestEqual(Mesh->GetName() + TEXT(" relief"), Data.IsEmpty() ? 0.f : Data[0],
                      Mesh->GetFName() == TEXT("DeepFar02") ? 1.f : 0.f);
        }
        TestEqual(TEXT("One backdrop per hall"), Views, 1);
    }
    return true;
}
#endif
} // namespace Carved

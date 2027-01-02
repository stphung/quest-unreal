#include "Halls.h"
#include "Taproot.h"
#include "ComponentReregisterContext.h"
#include "Components/LocalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInstanceDynamic.h"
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

bool FStock::Open()
{
    if (Materials.State() == QuestAssets::EState::Absent)
    {
        Materials.Start({FSoftObjectPath(TEXT("/Game/M_Deep.M_Deep")), FSoftObjectPath(TEXT("/Game/M_DeepWorks.M_DeepWorks")),
                         FSoftObjectPath(TEXT("/Game/M_DeepCard.M_DeepCard")), FSoftObjectPath(TEXT("/Game/M_Company.M_Company"))},
                        TEXT("Quest.Deep.Materials"));
        Card.Start(FSoftObjectPath(TEXT("/Game/Deep/DeepCard.DeepCard")));
        for (const auto &Pair : Bound)
            if (!Pair.Value.Name.IsEmpty())
                Wear(Pair.Key, Pair.Value.Name);
    }
    if (Materials.State() != QuestAssets::EState::Ready || Card.State() != QuestAssets::EState::Ready)
        return false;
    // Keep the components across visits, but only hold their materials while open.
    for (const auto &Pair : Bound)
        if (!Pair.Key->GetNumOverrideMaterials())
            Pair.Key->SetMaterial(0, UMaterialInstanceDynamic::Create(Materials.Get(Pair.Value.Works ? 1 : 0), Pair.Key->GetOwner()));
    return true;
}

bool FStock::Streaming() const
{
    using QuestAssets::EState;
    if (Materials.State() == EState::Pending || Card.State() == EState::Pending || !Pending.IsEmpty())
        return true;
    for (const auto &Pair : Shelves)
        if (Pair.Value.Room.State() == EState::Pending)
            return true;
    return false;
}

bool FStock::Ready(int Layer)
{
    const auto State = Prepare(Layer);
    return State == QuestAssets::EState::Absent || State == QuestAssets::EState::Ready;
}

QuestAssets::EState FStock::Prepare(int Layer)
{
    // Only floors carved by deep_set have rooms. A missing far mesh inside
    // this range is a broken room, not a deliberate gap in the shaft.
    if (Layer < 1 || Layer > Taproot::Deepest)
        return QuestAssets::EState::Absent;
    auto &Shelf = Shelves.FindOrAdd(Layer);
    Shelf.Used = ++Turn;
    if (Shelf.Room.State() == QuestAssets::EState::Absent)
    {
        TArray<FSoftObjectPath> Parts;
        for (int I = 0; I < Whole; ++I)
            Parts.Emplace(Named(Layer, I));
        Shelf.Room.Start(MoveTemp(Parts), *FString::Printf(TEXT("Quest.Deep.Hall%02d"), Layer));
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
    return Shelf.Room.State();
}

void FStock::Close()
{
    if (Materials.State() == QuestAssets::EState::Absent)
        return;
    for (const auto &Pair : Bound)
    {
        Pair.Key->SetStaticMesh(nullptr);
        Pair.Key->EmptyOverrideMaterials();
    }
    Pending.Reset();
    Props.Reset();
    Shelves.Reset();
    Materials.Reset();
    Card.Reset();
}

void FStock::Want(const FString &Name)
{
    auto &Request = Props.FindOrAdd(Name);
    if (Request.State() == QuestAssets::EState::Absent)
        Request.Start(FSoftObjectPath(FString::Printf(TEXT("/Game/Deep/%s.%s"), *Name, *Name)));
}

bool FStock::Wear(UStaticMeshComponent *Body, const FString &Name)
{
    auto &Binding = Bound.FindChecked(Body);
    if (Binding.Name != Name)
        Binding.Name = Name;
    if (Name.IsEmpty())
    {
        Pending.Remove(Body);
        Body->SetStaticMesh(nullptr);
        return false;
    }
    Want(Name);
    const auto &Request = Props.FindChecked(Name);
    if (Request.State() == QuestAssets::EState::Pending)
        Pending.Add(Body, Name);
    else
    {
        Pending.Remove(Body);
        if (auto *Mesh = Request.Get())
        {
            if (Mesh != Body->GetStaticMesh())
                Body->SetStaticMesh(Mesh);
            return true;
        }
    }
    return Request.State() == QuestAssets::EState::Pending && Body->GetStaticMesh() != nullptr;
}

void FStock::Apply()
{
    // Even a fixed prop named only at stage creation can finish much later.
    // Rebinding the same component replaces its pending name.
    for (auto It = Pending.CreateIterator(); It; ++It)
    {
        const auto &Request = Props.FindChecked(It.Value());
        if (Request.State() == QuestAssets::EState::Pending)
            continue;
        if (auto *Mesh = Request.Get())
            It.Key()->SetStaticMesh(Mesh);
        It.RemoveCurrent();
    }
}

void FProp::Make(FStock &Stock, AActor *Stage, TArray<TObjectPtr<UActorComponent>> &Parts, const TCHAR *Name, bool Works)
{
    Store = &Stock;
    Build(Stage, Parts, Stock.Materials.Get(Works ? 1 : 0));
    Stock.Bound.Add(Body).Works = Works;
    if (Name)
        Wear(Name);
}

void FProp::Build(AActor *Stage, TArray<TObjectPtr<UActorComponent>> &Parts, UMaterialInterface *Material)
{
    Body = NewObject<UStaticMeshComponent>(Stage);
    Body->SetMobility(EComponentMobility::Movable);
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Body->SetMaterial(0, UMaterialInstanceDynamic::Create(Material, Stage));
    Body->SetVisibility(false);
    Body->RegisterComponent();
    Parts.Add(Body);
}

UMaterialInstanceDynamic *FProp::Skin() const
{
    return CastChecked<UMaterialInstanceDynamic>(Body->GetMaterial(0));
}

bool FProp::Wear(const FString &Name)
{
    return Store->Wear(Body, Name);
}

void FProp::Put(FVector At, FRotator Way, FVector Size)
{
    Body->SetWorldTransform(FTransform(Way, At, Size));
    Body->SetVisibility(true);
}

void FProp::Stage(double Part)
{
    Skin()->SetScalarParameterValue(TEXT("Stage"), Part);
}

void FProp::Glow(double Heat, FLinearColor Ember)
{
    auto *Coat = Skin();
    Coat->SetScalarParameterValue(TEXT("Heat"), Heat);
    Coat->SetVectorParameterValue(TEXT("Ember"), Ember);
}

void FProp::Sleep(double Part)
{
    Skin()->SetScalarParameterValue(TEXT("Sleep"), Part);
}

void FYard::Make(FStock &Stock, AActor *Stage, TArray<TObjectPtr<UActorComponent>> &Parts)
{
    for (int I = 0; I < 4; ++I)
    {
        Houses[I].Make(Stock, Stage, Parts, nullptr, true);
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
    Scaffold.Make(Stock, Stage, Parts, nullptr, true);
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

void FHallSet::Make(FStock &Stock, AActor *Stage, TArray<TObjectPtr<UActorComponent>> &Parts)
{
    Store = &Stock;
    Owner = Stage;
    Kept = &Parts;
    for (int I = 0; I < Whole; ++I)
    {
        auto *Piece = NewObject<UStaticMeshComponent>(Stage);
        Piece->SetMobility(EComponentMobility::Stationary);
        Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        // The far view would stand between the key light and the arches.
        Piece->SetCastShadow(I != Far);
        // It was made for the right side. The left one is its mirror image.
        if (I > Flank)
            Piece->SetRelativeScale3D(FVector(1, -1, 1));
        Piece->SetVisibility(false);
        Piece->RegisterComponent();
        // Behind the hall is a place of its own, with one light for all of it.
        Piece->SetLightingChannels(I != Far, false, I == Far);
        Parts.Add(Piece);
        Pieces.Add(Piece);
    }
    Card = NewObject<UStaticMeshComponent>(Stage);
    Card->SetMobility(EComponentMobility::Movable);
    Card->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Card->SetCastShadow(false);
    Card->SetCastHiddenShadow(false);
    Card->SetHiddenInGame(true);
    Card->SetAffectDynamicIndirectLighting(true);
    Card->SetAffectIndirectLightingWhileHidden(true);
    Card->SetVisibility(false);
    Card->RegisterComponent();
    Parts.Add(Card);
}

bool FHallSet::Show(int Layer, FVector At, bool Vista, bool Lit)
{
    const bool Changed = Shown != Layer;
    if (Changed)
    {
        if (Store->Prepare(Layer) != QuestAssets::EState::Ready)
            return false;
        if (!Stone)
        {
            Stone = UMaterialInstanceDynamic::Create(Store->Materials.Get(0), Owner);
            Bark = UMaterialInstanceDynamic::Create(Store->Materials.Get(0), Owner);
            Paper = UMaterialInstanceDynamic::Create(Store->Materials.Get(2), Owner);
            for (int I = 0; I < Whole; ++I)
                Pieces[I]->SetMaterial(0, I == Trunk ? Bark : Stone);
            Card->SetMaterial(0, Paper);
            Card->SetStaticMesh(Store->Card.Get());
        }
        const auto &Room = Store->Shelves.FindChecked(Layer).Room;
        for (int I = 0; I < Whole; ++I)
        {
            auto *Mesh = Room.Get(I);
            Pieces[I]->SetStaticMesh(Mesh);
            // DeepFar02 has masonry and a wear-free sky. Reset M_Deep's
            // StoneRelief on reuse.
            const bool StoneRelief = I == Far && Layer == 2;
            Pieces[I]->SetCustomPrimitiveDataFloat(0, StoneRelief ? 1.f : 0.f);
        }
        Shown = Layer;
        Hang();
    }
    if (Place != At || Changed)
    {
        // The hall stays rigid while the hoist moves. Unregister it only
        // to change floors so local lamps can reuse its shadow depths.
        if (Place != At)
        {
            Place = At;
            TArray<UActorComponent *> Moving(Pieces);
            FMultiComponentReregisterContext Reposition(Moving);
            for (auto *Piece : Pieces)
                Piece->SetWorldLocation(At);
            Card->SetWorldLocation(At);
        }
        for (int I = 0; I < Lights.Num(); ++I)
            Lights[I]->SetWorldLocationAndRotation(At + Lamps[I].At, Lamps[I].Way.Rotation());
    }
    for (int I = 0; I < Whole; ++I)
        Pieces[I]->SetVisibility(I == Far ? Vista : I != Posts || Lit);
    Card->SetVisibility(true);
    return true;
}

void FHallSet::Clear()
{
    Hide();
    for (auto *Piece : Pieces)
    {
        Piece->SetStaticMesh(nullptr);
        Piece->EmptyOverrideMaterials();
    }
    Card->SetStaticMesh(nullptr);
    Card->EmptyOverrideMaterials();
    Stone = Bark = Paper = nullptr;
    Shown = MIN_int32;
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
    FStock Stock;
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
    Stock.Open();
    Stock.Materials.FinishStartup();
    Stock.Card.FinishStartup();
    if (!TestTrue(TEXT("Deep materials and card"), Stock.Open()))
        return false;
    Hall.Make(Stock, Stage, Parts);
    FProp Winch, Outpost;
    Winch.Make(Stock, Stage, Parts, TEXT("DeepCampWinch"));
    Outpost.Make(Stock, Stage, Parts, TEXT("DeepOutpostShallows"), true);
    UStaticMeshComponent *Backdrop = nullptr, *LightCard = nullptr;
    const FVector Second(120., -80., -1520.);
    for (int Layer : {2, 3, 2})
    {
        Stock.Prepare(Layer);
        Stock.Shelves.FindChecked(Layer).Room.FinishStartup();
        for (auto &Pair : Stock.Props)
            Pair.Value.FinishStartup();
        Stock.Apply();
        const FName Expected(*FString::Printf(TEXT("DeepFar%02d"), Layer));
        const FVector At = Layer == 2 ? Second : FVector(120., -80., -2280.);
        Hall.Hide();
        if (!TestTrue(Expected.ToString(), Hall.Show(Layer, At, true)))
            return false;
        int32 Views = 0, Fixed = 0;
        for (UActorComponent *Part : Parts)
        {
            auto *Piece = Cast<UStaticMeshComponent>(Part);
            if (!Piece)
                continue;
            const UStaticMesh *Mesh = Piece->GetStaticMesh();
            if (!TestNotNull(Piece->GetName(), Mesh))
                return false;
            if (Piece != Winch.Body && Piece != Outpost.Body && Mesh->GetFName() != TEXT("DeepCard"))
            {
                ++Fixed;
                TestTrue(Mesh->GetName() + TEXT(" can reuse fixed shadow depths"), Piece->Mobility == EComponentMobility::Stationary);
                TestTrue(Mesh->GetName() + TEXT(" is visible and registered"), Piece->IsRegistered() && Piece->IsVisible());
                TestEqual(Mesh->GetName() + TEXT(" follows its floor"), Piece->GetComponentLocation(), At);
            }
            if (Mesh->GetFName() == Expected)
            {
                ++Views;
                if (Backdrop)
                    TestTrue(TEXT("The same component changed halls"), Backdrop == Piece);
                Backdrop = Piece;
            }
            const bool UsesStone = Piece != Outpost.Body && Mesh->GetFName() != TEXT("DeepCard");
            if (Mesh->GetFName() == TEXT("DeepCard"))
                LightCard = Piece;
            TestEqual(Mesh->GetName() + TEXT(" relief slot"),
                      Piece->GetCustomPrimitiveDataIndexForScalarParameter(TEXT("StoneRelief")), UsesStone ? 0 : INDEX_NONE);
            const auto &Data = Piece->GetCustomPrimitiveData().Data;
            TestEqual(Mesh->GetName() + TEXT(" relief"), Data.IsEmpty() ? 0.f : Data[0],
                      Mesh->GetFName() == TEXT("DeepFar02") ? 1.f : 0.f);
        }
        TestEqual(TEXT("One backdrop per hall"), Views, 1);
        TestEqual(TEXT("Every part of the hall is present"), Fixed, Whole);
    }
    TestTrue(TEXT("Camp and uncarved layers do not request rooms"),
             Stock.Prepare(0) == QuestAssets::EState::Absent && Stock.Prepare(Taproot::Deepest + 1) == QuestAssets::EState::Absent);
    auto &Broken = Stock.Shelves.FindChecked(3).Room;
    const FSoftObjectPath Missing(TEXT("/Game/Deep/NoSuchQuestTestRoom.NoSuchQuestTestRoom"));
    AddExpectedMessagePlain(Missing.ToString(), ELogVerbosity::Warning);
    Broken.Start({FSoftObjectPath(Named(3, 0)), Missing}, TEXT("Quest.Test.BrokenRoom"));
    Broken.FinishStartup();
    TestFalse(TEXT("A partial room cannot replace the valid hall"), Hall.Show(3, FVector::ZeroVector));
    TestTrue(TEXT("The old backdrop remains"), Hall.Layer() == 2 && Backdrop && Backdrop->GetStaticMesh() && Backdrop->GetStaticMesh()->GetFName() == TEXT("DeepFar02"));
    TestTrue(TEXT("A failed request does not move the current hall"), Backdrop && Backdrop->GetComponentLocation() == Second);
    Winch.Wear(TEXT("DeepRoot"));
    Winch.Wear(TEXT("DeepPosts"));
    for (auto &Pair : Stock.Props)
        Pair.Value.FinishStartup();
    Stock.Apply();
    TestTrue(TEXT("Only the last prop request wins"), Winch.Body->GetStaticMesh() && Winch.Body->GetStaticMesh()->GetFName() == TEXT("DeepPosts"));
    for (int Layer = 4; Layer <= 13; ++Layer)
        Stock.Prepare(Layer);
    TestEqual(TEXT("The return trip has a ten-room budget"), Stock.Shelves.Num(), Most);
    Hall.Clear();
    Stock.Close();
    TestTrue(TEXT("Exit drops requests and room meshes"), Stock.Shelves.IsEmpty() && Stock.Props.IsEmpty() && !Winch.Body->GetStaticMesh());
    if (!TestNotNull(TEXT("Hall light card"), LightCard))
        return false;
    TestNull(TEXT("Exit releases the hidden lighting mesh"), LightCard->GetStaticMesh());
    for (auto *Piece : {Backdrop, LightCard, Winch.Body, Outpost.Body})
        TestEqual(Piece->GetName() + TEXT(" releases material overrides"), Piece->GetNumOverrideMaterials(), 0);
    Stock.Open();
    Stock.Materials.FinishStartup();
    Stock.Card.FinishStartup();
    for (auto &Pair : Stock.Props)
        Pair.Value.FinishStartup();
    Stock.Apply();
    TestTrue(TEXT("A new visit restores the fixed props"), Stock.Open() && Winch.Body->GetStaticMesh() &&
             Winch.Body->GetStaticMesh()->GetFName() == TEXT("DeepPosts"));
    Stock.Prepare(2);
    Stock.Shelves.FindChecked(2).Room.FinishStartup();
    if (!TestTrue(TEXT("The hall returns with its lighting mesh"), Hall.Show(2, FVector::ZeroVector) &&
                  LightCard->GetStaticMesh() == Stock.Card.Get() && LightCard->GetStaticMesh()))
        return false;
    Hall.Light({});
    for (auto *Piece : {Backdrop, LightCard, Winch.Body, Outpost.Body})
    {
        const UMaterialInstanceDynamic *Surface = Cast<UMaterialInstanceDynamic>(Piece->GetMaterial(0));
        TestTrue(Piece->GetName() + TEXT(" restores its material"), Surface &&
                 Surface->Parent == Stock.Materials.Get(Piece == LightCard ? 2 : Piece == Outpost.Body ? 1 : 0));
    }
    return true;
}
#endif
} // namespace Carved

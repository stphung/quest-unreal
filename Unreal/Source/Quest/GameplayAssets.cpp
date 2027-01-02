#include "GameplayAssets.h"
#include "Arrivals.h"
#include "DeepReel.h"
#include "LevelSequence.h"
#include "AssetRegistry/AssetBundleData.h"
#include "Engine/AssetManager.h"
#include "Engine/Font.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
#include "Materials/MaterialInterface.h"
#include "Engine/World.h"
#include "Misc/PackageName.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "Engine/Texture2D.h"
#include "Engine/Texture2DArray.h"
#include "Interfaces/Interface_AsyncCompilation.h"
#endif

namespace QuestAssets
{
FRequest &FRequest::operator=(FRequest &&Other)
{
    if (this != &Other)
    {
        Reset();
        Handle = MoveTemp(Other.Handle);
        Expected = MoveTemp(Other.Expected);
        Required = Other.Required;
        Resolved = MoveTemp(Other.Resolved);
        Status = Other.Status;
        Other.Status = EState::Absent;
    }
    return *this;
}

void FRequest::Reset()
{
    if (Handle && Handle->IsActive())
    {
        if (Handle->HasLoadCompleted())
            Handle->ReleaseHandle();
        else
            Handle->CancelHandle();
    }
    Handle.Reset();
    Expected.Reset();
    Resolved.Reset();
    Status = EState::Absent;
}

void FRequest::Request(TArray<FSoftObjectPath> Paths, UClass *Type, FName Group)
{
    check(IsInGameThread());
    if (Paths == Expected && Required == Type)
        return;
    Reset();
    if (Paths.IsEmpty())
        return;
    Expected = MoveTemp(Paths);
    Required = Type;
    auto &Manager = UAssetManager::Get();
    TArray<FSoftObjectPath> Assets;
    for (const auto &Path : Expected)
        if (Path.IsValid() && FPackageName::DoesPackageExist(Path.GetLongPackageName()))
            Assets.AddUnique(Path);
    if (!Assets.IsEmpty() && !Group.IsNone())
    {
        // Only immutable package names are shared across worlds. Preload
        // returns an independent handle without changing global load state.
        const FPrimaryAssetId Id(FPrimaryAssetType(TEXT("QuestGameplay")), Group);
        const FName BundleName(TEXT("Presentation"));
        FAssetBundleData Data;
        Data.AddBundleAssetsTruncated(BundleName, Assets);
        if (Manager.GetAssetBundleEntry(Id, BundleName) == Data.Bundles[0] || Manager.AddDynamicAsset(Id, {}, Data))
            Handle = Manager.PreloadPrimaryAssets({Id}, {BundleName}, false, FStreamableDelegate(), FStreamableManager::AsyncLoadHighPriority);
    }
    else if (!Assets.IsEmpty())
        Handle = Manager.LoadAssetList(MoveTemp(Assets), FStreamableDelegate(), FStreamableManager::AsyncLoadHighPriority);
    Status = EState::Pending;
}

EState FRequest::State() const
{
    if (Status != EState::Pending || (Handle && Handle->IsActive() && !Handle->HasLoadCompleted()))
        return Status;
    check(IsInGameThread());
    // StreamableManager deduplicates requests. Resolve by package and object,
    // never by the order in which it happened to return a room's parts.
    if (Resolved.IsEmpty() && Handle && Handle->IsActive())
        Handle->ForEachLoadedAsset([&](UObject *Asset) {
            if (Asset && Asset->IsA(Required))
                Resolved.Add(FSoftObjectPath(Asset), Asset);
        });
#if WITH_EDITOR
    // The package may finish before its resources. Binding a compiling mesh
    // can block the game thread and a texture can still show a placeholder.
    for (const auto &Pair : Resolved)
        if (const auto *Asset = Cast<IInterface_AsyncCompilation>(Pair.Value); Asset && Asset->IsCompiling())
            return EState::Pending;
#endif
    Status = EState::Ready;
    for (const auto &Path : Expected)
        if (!Resolved.Contains(Path))
        {
            UE_LOG(LogTemp, Warning, TEXT("Quest could not stream %s as %s"), *Path.ToString(), *Required->GetName());
            Status = EState::Failed;
        }
    return Status;
}

UObject *FRequest::Find(const FSoftObjectPath &Path) const
{
    return State() == EState::Pending ? nullptr : Resolved.FindRef(Path);
}

UObject *FRequest::At(int32 Index) const
{
    return Expected.IsValidIndex(Index) ? Find(Expected[Index]) : nullptr;
}

void FRequest::FinishStartup() const
{
    if (State() == EState::Pending)
        Handle->WaitUntilComplete();
#if WITH_EDITOR
    // Only blocking startup and editor tests use this path. Gameplay polls.
    if (State() == EState::Pending)
    {
        TArray<UObject *> Objects;
        Resolved.GenerateValueArray(Objects);
        FAssetCompilingManager::Get().FinishCompilationForObjects(Objects);
    }
#endif
    State();
}

UObject *StartupObject(UWorld *World, const TCHAR *Path)
{
    const auto *Assets = World ? World->GetSubsystem<UQuestGameplayAssets>() : nullptr;
    return Assets ? Assets->Shared.Find(FSoftObjectPath(Path)) : nullptr;
}
} // namespace QuestAssets

void UQuestGameplayAssets::Deinitialize()
{
    Guides.Reset();
    Shared.Reset();
    Super::Deinitialize();
}

bool UQuestGameplayAssets::Prime()
{
    // The road, hero selection and their reusable material instances exist for
    // every play session. Either rig may be selected on the first frame.
    TArray<FSoftObjectPath> Paths;
    TArray<UClass *> Types;
    auto Add = [&](UClass *Type, const TCHAR *Directory, const TCHAR *Name) {
        Types.Add(Type);
        Paths.Emplace(FString::Printf(TEXT("%s/%s.%s"), Directory, Name, Name));
    };
    for (const TCHAR *Font : {TEXT("DroidSansMono"), TEXT("Roboto")})
        Add(UFont::StaticClass(), TEXT("/Engine/EngineFonts"), Font);
    for (const TCHAR *Surface : {TEXT("M_Boughs"), TEXT("M_Meadow"), TEXT("M_Verge"), TEXT("M_Flame"),
                                 TEXT("M_Haze"), TEXT("M_Contact"), TEXT("M_Defeat"), TEXT("M_Hide"), TEXT("M_Squall"),
                                 TEXT("M_Sea"), TEXT("M_Vision"), TEXT("M_Spume"), TEXT("M_Trail"), TEXT("M_Smoke")})
        Add(UMaterialInterface::StaticClass(), TEXT("/Game"), Surface);
#if WITH_EDITOR
    // M_Verge can render while its finish textures still use checkerboard
    // proxies. Include them in the same startup compilation check as the meshes.
    Add(UTexture2DArray::StaticClass(), TEXT("/Game"), TEXT("T_Grain"));
    Add(UTexture2D::StaticClass(), TEXT("/Game"), TEXT("T_Fieldwork"));
#endif
    for (const TCHAR *Hero : {TEXT("Rowan"), TEXT("Aspen")})
        Add(USkeletalMesh::StaticClass(), TEXT("/Game/Figures"), Hero);
    for (const TCHAR *Action : {TEXT("Guard"), TEXT("Walk"), TEXT("Idle"), TEXT("Cut"), TEXT("Rise"), TEXT("Cross"), TEXT("Thrust")})
        Add(UAnimSequence::StaticClass(), TEXT("/Game/Motion"), *(FString(TEXT("Hero")) + Action));
    for (const TCHAR *Strike : {TEXT("FieldBoarStrike"), TEXT("GrassHareStrike")})
        Add(UAnimSequence::StaticClass(), TEXT("/Game/Motion"), Strike);
    const int32 FirstBody = Paths.Num();
    const TCHAR *Mannequins = TEXT("/Game/Characters/Mannequins/Meshes");
    Add(USkeletalMesh::StaticClass(), Mannequins, TEXT("SKM_Quinn_Simple"));
    Add(USkeletalMesh::StaticClass(), Mannequins, TEXT("SKM_Manny_Simple"));
    Add(USkeletalMesh::StaticClass(), TEXT("/Game/Aspen/Heads"), TEXT("SK_AspenMainHead"));
    Add(USkeletalMesh::StaticClass(), TEXT("/Game/Rowan/Heads"), TEXT("SK_RowanHead"));
    Add(UMaterialInterface::StaticClass(), TEXT("/Game/Aspen/Heads"), TEXT("MI_Quinn_Collar01"));
    Add(UMaterialInterface::StaticClass(), TEXT("/Game/Aspen/Heads"), TEXT("MI_Quinn_Collar02"));
    Add(UMaterialInterface::StaticClass(), TEXT("/Game/Rowan/Heads"), TEXT("MI_Manny_Collar01"));
    Shared.Start(MoveTemp(Paths), TEXT("Quest.HeroesAndSurfaces"));
    // A resumed game can start on any of these six camera cues. They are
    // optional: a missing guide keeps its written timing and ordinary view.
    TArray<FSoftObjectPath> Cameras{FSoftObjectPath(Arrival::WatchReel), FSoftObjectPath(Arrival::ShoreReel)};
    for (auto Kind : {EScene::Core, EScene::Origin, EScene::Gate, EScene::Rank})
        Cameras.Emplace(Descent::FReel::Path(Kind));
    Guides.Start(MoveTemp(Cameras), TEXT("Quest.GameplayCameras"));
    Shared.FinishStartup();
    Guides.FinishStartup();
    if (Shared.State() != QuestAssets::EState::Ready)
        return false;
    for (int32 I = 0; I < Types.Num(); ++I)
        if (!Shared.Get(I)->IsA(Types[I]))
        {
            UE_LOG(LogTemp, Error, TEXT("Expected %s at %s"), *Types[I]->GetName(), *Shared.Get(I)->GetPathName());
            return false;
        }
    // A Leader Pose follower must have a matching bone hierarchy on both heroes.
    for (int32 Pair = 0; Pair < 2; ++Pair)
    {
        const auto *Body = CastChecked<USkeletalMesh>(Shared.Get(FirstBody + Pair));
        const auto *Head = CastChecked<USkeletalMesh>(Shared.Get(FirstBody + Pair + 2));
        const auto &Rig = Body->GetRefSkeleton();
        const auto &Face = Head->GetRefSkeleton();
        if (!Body->GetSkeleton() || Body->GetSkeleton() != Head->GetSkeleton() ||
            Rig.GetRawBoneNum() != 89 || Rig.GetRawBoneNum() != Face.GetRawBoneNum())
        {
            UE_LOG(LogTemp, Error, TEXT("Incompatible mannequin head %s"), *Head->GetName());
            return false;
        }
        for (int32 I = 0; I < Rig.GetRawBoneNum(); ++I)
        {
            const int32 Other = Face.FindRawBoneIndex(Rig.GetBoneName(I));
            if (Other == INDEX_NONE || (I && (Face.GetParentIndex(Other) == INDEX_NONE ||
                Face.GetBoneName(Face.GetParentIndex(Other)) != Rig.GetBoneName(Rig.GetParentIndex(I)))))
            {
                UE_LOG(LogTemp, Error, TEXT("Mismatched mannequin joint %s"), *Rig.GetBoneName(I).ToString());
                return false;
            }
        }
    }
    return true;
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/StaticMesh.h"
#include "Gale.h"
#include "GameplayAssetTests.h"
#include "Misc/AutomationTest.h"
#include "TextureResource.h"

namespace QuestAssets
{
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestStreamingTest, "Quest.Assets.Streaming",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestStreamingTest::RunTest(const FString &Parameters)
{
    const FSoftObjectPath Root(TEXT("/Game/Deep/DeepRoot.DeepRoot")), Posts(TEXT("/Game/Deep/DeepPosts.DeepPosts"));
    TRequest<UStaticMesh> First, Second;
    TestTrue(TEXT("No selection"), First.State() == EState::Absent);

    // Even in a warm editor a stalled real streamable handle remains pending.
    auto Delay = [&]() {
        First.Reset();
        First.Required = UStaticMesh::StaticClass();
        First.Expected = {Root};
        First.Status = EState::Pending;
        First.Handle = UAssetManager::GetStreamableManager().RequestAsyncLoad(
            Root, FStreamableDelegate(), FStreamableManager::DefaultAsyncLoadPriority, false, true);
        return First.Handle;
    };
    auto Abandoned = Delay();
    First = {};
    TestTrue(TEXT("Clearing a containing layer cancels a pending load"), Abandoned && Abandoned->WasCanceled());
    auto Obsolete = Delay();
    TestTrue(TEXT("No early object"), First.State() == EState::Pending && !First.Get());
    First.Start(Posts);
    TestTrue(TEXT("Reversal cancels the old handle"), Obsolete && Obsolete->WasCanceled());
    First.FinishStartup();
    TestTrue(TEXT("Only the new request can win"), FSoftObjectPath(First.Get()) == Posts);
    auto Late = Delay();
    if (!TestTrue(TEXT("Delayed request"), Late.IsValid()))
        return false;
    Late->StartStalledHandle();
    First.FinishStartup();
    TestTrue(TEXT("A late result resolves"), First.State() == EState::Ready && FSoftObjectPath(First.Get()) == Root);

    Second.Start({Posts, Root, Posts}, TEXT("Quest.Test.Shared"));
    Second.FinishStartup();
    TestTrue(TEXT("Repeated slots resolve in expected order"), Second.State() == EState::Ready &&
             First.Get() == Second.Get(1) && Second.Get(0) == Second.Get(2) && Second.Get(0) != Second.Get(1));
    First.Reset();
    TestTrue(TEXT("Closing one owner keeps the other's result"), !Late->IsActive() && Second.Get(1) && !First.Get());
    const FSoftObjectPath Missing(TEXT("/Game/Deep/NoSuchQuestTestPiece.NoSuchQuestTestPiece"));
    AddExpectedMessagePlain(Missing.ToString(), ELogVerbosity::Warning);
    First.Start({Root, Missing}, TEXT("Quest.Test.Partial"));
    First.FinishStartup();
    TestTrue(TEXT("Partial result is not ready"), First.State() == EState::Failed && First.Get() && !First.Get(1));
    const FSoftObjectPath Material(TEXT("/Game/M_Deep.M_Deep"));
    AddExpectedMessagePlain(Material.ToString(), ELogVerbosity::Warning);
    First.Start(Material);
    First.FinishStartup();
    TestTrue(TEXT("Wrong class rejected"), First.State() == EState::Failed && !First.Get());
    First.Start(Root);
    First.FinishStartup();
    TestTrue(TEXT("Re-entry after failure"), First.State() == EState::Ready && First.Get() == Second.Get(1));
    First.Start(FSoftObjectPath());
    TestTrue(TEXT("Empty selection releases"), First.State() == EState::Absent && !First.Get());

#if WITH_EDITOR
    // A streamed texture can have a non-null placeholder while its pixels compile.
    struct FPlaceholder : FTextureResource
    {
        bool IsProxy() const override { return true; }
    };
    auto *Atlas = NewObject<UTexture2D>();
    Atlas->SetResource(new FPlaceholder());
    TRequest<UTexture2D> Icons;
    Icons.Expected = {FSoftObjectPath(Atlas)};
    Icons.Resolved.Add(Icons.Expected[0], Atlas);
    Icons.Status = EState::Pending;
    TestTrue(TEXT("The equipment sheet keeps its slot symbols during compilation"),
             Atlas->IsCompiling() && !Icons.Get() && Icons.State() == EState::Pending);
    Icons.Reset();
    Atlas->ReleaseResource();
    TestTrue(TEXT("Closing the sheet discards the pending atlas"), Icons.State() == EState::Absent && !Icons.Get());
    Icons.Start(FSoftObjectPath(TEXT("/Game/T_Armory.T_Armory")));
    Icons.FinishStartup();
    TestTrue(TEXT("Reopening resolves the real equipment atlas"), Icons.Get() && !Icons.Get()->IsCompiling());

    // A warm texture cache would otherwise hide a missing startup dependency.
    FTestWorldWrapper World;
    if (!PrimeTestWorld(World, *this))
        return false;
    const auto *Grain = Startup<UTexture2DArray>(World.GetTestWorld(), TEXT("/Game/T_Grain.T_Grain"));
    const auto *Fieldwork = Startup<UTexture2D>(World.GetTestWorld(), TEXT("/Game/T_Fieldwork.T_Fieldwork"));
    TestTrue(TEXT("The first field has the compiled finish array"), Grain && !Grain->IsDefaultTexture());
    TestTrue(TEXT("The first field has the compiled painted finish"), Fieldwork && !Fieldwork->IsDefaultTexture());
#endif

    // Exercise the actual shot decision with a stalled handle, even if the
    // creature is already resident from another editor test.
    const FSoftObjectPath Fish(TEXT("/Game/Legends/StormLeviathan.StormLeviathan"));
    TRequest<USkeletalMesh> Storm;
    auto StallStorm = [&]() {
        Storm.Reset();
        Storm.Required = USkeletalMesh::StaticClass();
        Storm.Expected = {Fish};
        Storm.Status = EState::Pending;
        Storm.Handle = UAssetManager::GetStreamableManager().RequestAsyncLoad(
            Fish, FStreamableDelegate(), FStreamableManager::DefaultAsyncLoadPriority, false, true);
        return Storm.Handle;
    };
    auto Miss = StallStorm();
    TestFalse(TEXT("A miss keeps the previous view while loading"), Gale::PrepareShot(0, Storm));
    Storm.Reset();
    TestTrue(TEXT("Exit before the cut cancels the load"), Miss && Miss->WasCanceled());
    auto Breach = StallStorm();
    TestFalse(TEXT("A breach cannot start without its creature"), Gale::PrepareShot(6, Storm));
    TestTrue(TEXT("The shadow needs no mesh"), Gale::PrepareShot(1, Storm) && Storm.State() == EState::Absent &&
             Breach && Breach->WasCanceled());
    auto Return = StallStorm();
    if (!TestTrue(TEXT("Re-entry has a new request"), Return.IsValid()))
        return false;
    Return->StartStalledHandle();
    Storm.FinishStartup();
    TestTrue(TEXT("Re-entry can cut with the resolved mesh"), Gale::PrepareShot(0, Storm) && FSoftObjectPath(Storm.Get()) == Fish);
    Storm.Reset();
    TestFalse(TEXT("Leaving releases the resolved mesh"), Return->IsActive());
    AddExpectedMessagePlain(Missing.ToString(), ELogVerbosity::Warning);
    Storm.Start(Missing);
    TestTrue(TEXT("A missing mesh allows the sea fallback"), Gale::PrepareShot(6, Storm) && Storm.State() == EState::Failed && !Storm.Get());
    return true;
}
} // namespace QuestAssets
#endif

#include "Reel.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Camera/CameraComponent.h"
#include "Editor.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "LevelSequence.h"
#include "MovieSceneMetaData.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "ProceduralMeshComponent.h"
#include "Subsystems/AssetEditorSubsystem.h"

// The sequence of every scene must have the marks, cameras, hero and light that the
// scene needs, show the same picture at a moment whatever came before, keep the feet
// on the ground for any stride, and give the world back when it ends.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestSceneSequenceTest, "Quest.Scenes.Sequencer",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

namespace
{
void Prove(FAutomationTestBase &Test, UWorld *World, const Cinema::Billing &Bill, double Stride)
{
    using namespace Cinema;
    TGuardValue<double> Step(Actor::StepLength, Stride);
    auto Film = Bill.Make();
    if (!Film->Sequence())
        return;
    const auto Named = [&](const TCHAR *What) { return FString::Printf(TEXT("%s at a stride of %.0f: %s"), Bill.Moment, Stride, What); };
    auto Reel = Reel::Open(Film->Sequence());
    if (!Test.TestTrue(Named(TEXT("its sequence loads")), Reel.IsValid()) ||
        !Test.TestTrue(Named(TEXT("it has every mark")), Film->Cue(Reel->Marks, Reel->Way)))
        return;
    // Unreal signs a new or copied sequence with the name of the computer account.
    const auto *Facts = LoadObject<ULevelSequence>(nullptr, Film->Sequence())->FindMetaData<UMovieSceneMetaData>();
    Test.TestEqual(Named(TEXT("its author, which anybody can read")), Facts ? Facts->GetAuthor() : FString(), FString(TEXT("Quest")));
    Test.TestTrue(Named(TEXT("it lasts past the final picture")), Film->Length() > 0. && Film->Length() + 5. < Reel->End());
    Test.TestTrue(Named(TEXT("it has a picture for a player who is away")), Reel->Opening() < -30.);
    auto Count = [World] {
        int Here = 0;
        for (TActorIterator<AActor> It(World); It; ++It)
            ++Here;
        return Here;
    };
    const int Before = Count();
    const FTransform Middle(District);
    if (!Test.TestTrue(Named(TEXT("it starts")), Reel->Start(World, Middle, 0.)))
        return;
    constexpr double Rate = 40.;
    TArray<Shot> Seen;
    auto At = [&](double T) {
        Shot Out;
        Reel->Hold(T);
        Reel->See(Out);
        return Out;
    };
    double Slid = 0., Broken = 0., Fast = 0., Far = 0.;
    for (int I = 0; I <= Film->Length() * Rate; ++I)
    {
        const auto &Now = Seen.Add_GetRef(At(I / Rate));
        if (!Test.TestTrue(Named(TEXT("it always has a camera")), Now.Camera.View > 5. && Now.Camera.View < 120. && !Now.Camera.Eye.ContainsNaN()))
            break;
        if (Now.Hero.Reach > .99)
            Far = FMath::Max(Far, FVector::Dist2D(Now.Hero.Palm, Now.Hero.Feet));
        if (!I || Seen[I - 1].Cut != Now.Cut)
            continue;
        const auto &Last = Seen[I - 1].Hero;
        const double Went = FVector::Dist2D(Now.Hero.Feet, Last.Feet), Stepped = (Now.Hero.Steps - Last.Steps) * Stride;
        Slid = FMath::Max(Slid, FMath::Abs(Went - Stepped));
        Fast = FMath::Max(Fast, Went * Rate);
        // Whoever stands has both feet down.
        if (Went < .001 && Now.Hero.Walk < .01)
            Broken = FMath::Max(Broken, FMath::Abs(Now.Hero.Steps - FMath::RoundToDouble(Now.Hero.Steps)));
    }
    UE_LOG(LogTemp, Display, TEXT("Quest sequence %s, stride %.0f: feet slide %.3f cm, stand %.4f of a step off, %.0f cm/s at most, palm %.0f cm away"),
           Bill.Moment, Stride, Slid, Broken, Fast, Far);
    Test.TestTrue(Named(TEXT("the boots go as far as the hero")), Slid < .2);
    Test.TestTrue(Named(TEXT("a walk ends on a whole step")), Broken < .01);
    Test.TestTrue(Named(TEXT("nobody flies")), Fast < 600.);
    Test.TestTrue(Named(TEXT("the palm is within reach")), Far < 90.);
    double Off = 0.;
    for (int I = 0; I < 200; ++I)
    {
        const int Pick = I * 7919 % Seen.Num();
        const auto Again = At(Pick / Rate);
        const auto &Then = Seen[Pick];
        Off = FMath::Max3(Off, FVector::Dist(Again.Camera.Eye, Then.Camera.Eye), FVector::Dist(Again.Hero.Feet, Then.Hero.Feet));
        Off = FMath::Max3(Off, FMath::Abs(Again.Camera.View - Then.Camera.View), FMath::Abs(Again.Light.Sun - Then.Light.Sun));
        Off = FMath::Max(Off, double(Again.Cut != Then.Cut));
    }
    Test.TestTrue(Named(TEXT("a moment looks the same whatever came before")), Off < 1e-3);

    Reel->Hold(0.);
    Reel->Roll();
    for (int I = 0; I < 60; ++I)
        World->Tick(LEVELTICK_All, 1.f / 60);
    Test.TestEqual(Named(TEXT("it keeps the time of the world")), Reel->Now(), 1., .04);
    Reel->Hold(Reel->Now());
    const double Held = Reel->Now();
    for (int I = 0; I < 30; ++I)
        World->Tick(LEVELTICK_All, 1.f / 60);
    Test.TestEqual(Named(TEXT("it holds still")), Reel->Now(), Held, 1e-3);
    Reel->Stop();
    World->Tick(LEVELTICK_All, 1.f / 60);
    Test.TestEqual(Named(TEXT("nothing of it is left in the world")), Count(), Before);
    Test.TestTrue(Named(TEXT("it starts again")), Reel->Start(World, Middle, 3.) && FMath::IsNearlyEqual(Reel->Now(), 3., 1e-3));
    Reel->Stop();
}
} // namespace

bool FQuestSceneSequenceTest::RunTest(const FString &Parameters)
{
    auto *Game = NewObject<UGameInstance>(GEngine);
    Game->InitializeStandalone(TEXT("SceneSequenceTest"));
    UWorld *World = Game->GetWorld();
    World->InitializeActorsForPlay(FURL());
    World->BeginPlay();
    ON_SCOPE_EXIT
    {
        Game->Shutdown();
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    int Scenes = 0;
    for (const auto *Bill : Cinema::Bills())
    {
        Scenes += Bill->Make()->Sequence() != nullptr;
        for (const double Stride : {160., 148.})
            Prove(*this, World, *Bill, Stride);
    }
    return TestTrue(TEXT("There is a scene to test"), Scenes > 0);
}

// A sequence that is opened in the editor gets its set, and takes it down again.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestScenePreviewTest, "Quest.Scenes.Preview",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

namespace
{
int Standing()
{
    int Parts = 0;
    for (TActorIterator<AActor> It(GEditor->GetEditorWorldContext().World()); It; ++It)
        if (It->HasAnyFlags(RF_Transient))
        {
            TArray<UProceduralMeshComponent *> Here;
            It->GetComponents(Here);
            Parts += Here.Num();
        }
    return Parts;
}
} // namespace

bool FQuestScenePreviewTest::RunTest(const FString &Parameters)
{
    auto *Editors = GEditor->GetEditorSubsystem<UAssetEditorSubsystem>();
    for (const auto *Bill : Cinema::Bills())
        if (const TCHAR *Path = Bill->Make()->Sequence())
        {
            auto *Sequence = LoadObject<ULevelSequence>(nullptr, Path);
            AddCommand(new FFunctionLatentCommand([this, Editors, Sequence] {
                TestTrue(TEXT("Its editor opens"), Editors->OpenEditorForAsset(Sequence));
                return true;
            }));
            AddCommand(new FUntilCommand([] { return Standing() > 5; },
                                         [this, Bill] {
                                             AddError(FString::Printf(TEXT("%s has no set in the editor"), Bill->Moment));
                                             return true;
                                         },
                                         60.f));
            AddCommand(new FFunctionLatentCommand([this, Editors, Sequence] {
                TestFalse(TEXT("The preview leaves the sequence unchanged"), Sequence->GetPackage()->IsDirty());
                Editors->CloseAllEditorsForAsset(Sequence);
                return true;
            }));
            AddCommand(new FUntilCommand([] { return Standing() == 0; },
                                         [this, Bill] {
                                             AddError(FString::Printf(TEXT("%s left its set in the editor"), Bill->Moment));
                                             return true;
                                         },
                                         10.f));
        }
    return true;
}
#endif

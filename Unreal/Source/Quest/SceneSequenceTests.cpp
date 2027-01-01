#include "Reel.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Arrivals.h"
#include "Beats.h"
#include "DeepReel.h"
#include "GameplayAssetTests.h"
#include "Camera/CameraComponent.h"
#include "Editor.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "LevelSequence.h"
#include "MovieSceneMetaData.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "UObject/GarbageCollection.h"

// The sequence of every scene must have the marks, cameras, hero and light that the
// scene needs, show the same picture at a moment whatever came before, keep the feet
// on the ground for any stride, and give the world back when it ends.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestSceneSequenceTest, "Quest.Scenes.Sequencer",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

namespace
{
// The camera that the road always has.
bool Ordinary(const Cinema::Lens &Seen)
{
    const FRotator Aim = (Seen.Target - Seen.Eye).Rotation();
    return Seen.Eye.Equals({-1550., 0., 365.}, 1.) && FMath::Abs(Aim.Pitch + 9.) < .1 && FMath::Abs(Aim.Yaw) < .1 && FMath::Abs(Seen.View - 38.) < .1 &&
           FMath::Abs(Seen.Stop - 3.85) < .05;
}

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
    double Slid = 0., Broken = 0., Fast = 0., Flown = 0., Far = 0.;
    for (int I = 0; I <= Film->Length() * Rate; ++I)
    {
        const auto &Now = Seen.Add_GetRef(At(I / Rate));
        if (!Test.TestTrue(Named(TEXT("it always has a camera")), Now.Camera.View > 5. && Now.Camera.View < 120. && !Now.Camera.Eye.ContainsNaN()))
            break;
        // A scene that works out its hands in Dress has no palm here. Start the game with -QuestHands to see how far they miss.
        if (Now.Hero.Reach > .99 && !Now.Hero.Palm.IsZero())
            Far = FMath::Max(Far, FVector::Dist2D(Now.Hero.Palm, Now.Hero.Feet));
        if (!I || Seen[I - 1].Cut != Now.Cut)
            continue;
        for (Actor Shot::*Who : {&Shot::Hero, &Shot::Guest})
        {
            const auto &Last = Seen[I - 1].*Who, &Here = Now.*Who;
            const double Went = FVector::Dist2D(Here.Feet, Last.Feet), Stepped = (Here.Steps - Last.Steps) * Stride;
            // In a leap the boots swing about the chest, so the chest tells how fast the hero goes.
            const auto Chest = [](const Actor &Hero) { return Hero.Feet + Hero.Facing().RotateVector(V(0., 0., 178.)); };
            double &Pace = Here.Aloft > 1e-4 ? Flown : Fast;
            Pace = FMath::Max(Pace, FVector::Dist2D(Chest(Here), Chest(Last)) * Rate);
            // Whoever has come to a stop has both feet down.
            if (Here.Walk < 1e-4 && Last.Walk > 1e-4)
                Broken = FMath::Max(Broken, FMath::Abs(Here.Steps - FMath::RoundToDouble(Here.Steps)));
            if (Here.Walk < 1e-4 || Last.Walk < 1e-4 || Here.Aloft > 1e-4)
                continue; // Thrown, dragged, in the air or standing.
            Slid = FMath::Max(Slid, FMath::Abs(Went - Stepped));
        }
    }
    Test.TestEqual(Named(TEXT("the story begins with its first camera")), Seen[0].Cut, 1);
    UE_LOG(LogTemp, Display, TEXT("Quest sequence %s, stride %.0f: feet slide %.3f cm, stand %.4f of a step off, %.0f cm/s at most, %.0f in the air, palm %.0f cm away"),
           Bill.Moment, Stride, Slid, Broken, Fast, Flown, Far);
    Test.TestTrue(Named(TEXT("the boots go as far as the hero")), Slid < .2);
    Test.TestTrue(Named(TEXT("a walk ends on a whole step")), Broken < .01);
    Test.TestTrue(Named(TEXT("nobody flies")), Fast < 600.);
    // The falling giant takes the hero down with the blade in its face, and in the Ascensions they
    // have wings. The skiff moves under them, so its sequence has their place on the deck but the
    // palm in the world.
    static const TMap<FString, double> Carried = {{TEXT("StormsEnd"), 2400.}, {TEXT("AscensionIII"), 2400.}, {TEXT("AscensionIV"), 4600.}, {TEXT("AscensionV"), 2400.},
                                               {TEXT("AscensionVI"), 2400.}, {TEXT("AscensionVII"), 4600.}, {TEXT("AscensionVIII"), 2400.}};
    const double *Wings = Carried.Find(Bill.Moment);
    const bool Sails = FCString::Strcmp(Bill.Moment, TEXT("Leviathan")) == 0;
    Test.TestTrue(Named(TEXT("nobody leaps faster than a sprint, unless something carries them")), Flown < (Wings ? *Wings : 1000.));
    Test.TestTrue(Named(TEXT("the palm is within reach")), Sails || Far < 90.);
    if (Film->OnRoad())
    {
        // Nobody should see where it ends and the game goes on.
        const auto Last = At(Film->Length());
        Test.TestTrue(Named(TEXT("it ends in the ordinary picture")), Ordinary(Last.Camera) && Last.Dark < .001 && Last.Light.Sun > .999 && Last.Light.Sky > .999 && Film->Live(Film->Length()));
    }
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

// Every moment that Rust names has a scene or another place that shows it. Without this, a moment nobody shows would pass in silence.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestSceneOwnerTest, "Quest.Scenes.Owners",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestSceneOwnerTest::RunTest(const FString &)
{
    using namespace Cinema;
    FString Text, Rest;
    if (!TestTrue(TEXT("moments.rs opens"), FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / TEXT("Bridge/src/moments.rs")))) ||
        !TestTrue(TEXT("it lists the moments"), Text.Split(TEXT("\nmoments! {"), nullptr, &Rest) && Rest.Split(TEXT("}"), &Text, nullptr)))
        return false;
    TArray<FString> Names;
    Text.ParseIntoArrayWS(Names);
    TestTrue(TEXT("there are the 41 films and the opening"), Names.Num() >= 42);
    for (const FString &Name : Names)
        TestTrue(FString::Printf(TEXT("%s has an owner"), *Name), Owner(Name) != EOwner::Nobody);
    for (const auto *Bill : Bills())
        if (Bill->Make()->Sequence()) // A study shows no moment.
            TestTrue(FString::Printf(TEXT("The scene %s has a moment"), Bill->Moment), Names.Contains(Bill->Moment));
    TestTrue(TEXT("The Deep shows its own regions"), Owner(TEXT("RedFault")) == EOwner::Elsewhere);
    TestTrue(TEXT("A name that nobody knows has no owner"), Owner(TEXT("Nonsense")) == EOwner::Nobody);
    return true;
}

// The scenes that play in the halls of the Deep take their time and camera from a sequence.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestDeepReelTest, "Quest.Scenes.Deep", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestDeepReelTest::RunTest(const FString &)
{
    FTestWorldWrapper Game;
    if (!QuestAssets::PrimeTestWorld(Game, *this))
        return false;
    auto *World = Game.GetTestWorld();
    const FVector Shaft(1000., 2000., 300.);
    Descent::FReel Reel;
    for (const auto &[Kind, Length] : {TPair<EScene, double>{EScene::Core, Beats::Rested}, {EScene::Origin, Beats::Finale}, {EScene::Gate, 13.5}, {EScene::Rank, Beats::Settled}})
    {
        const FString Name = Descent::FReel::Path(Kind);
        Reel.Follow(World, Kind, Shaft);
        for (double T = 0.; T < Length; T += .25)
        {
            Cinema::Lens Seen;
            const double Was = Reel.Story(T), Next = Reel.Story(T + .25);
            if (!TestTrue(Name + TEXT(" has a camera"), Reel.See(T, Seen)) || !TestTrue(Name + TEXT(" only goes forward"), Next > Was))
                break;
            // Within the hall, on the side that is open.
            if (!TestTrue(Name + TEXT(" films from the front"), Seen.Eye.X < 0. && Seen.Eye.Size() < 4000. && Seen.Focus > 300.))
                break;
        }
    }
    Reel.Follow(World, EScene::Ride, Shaft);
    Cinema::Lens Seen;
    TestFalse(TEXT("A ride has no sequence"), Reel.See(1., Seen));
    TestEqual(TEXT("and keeps its own time"), Reel.Story(1.), 1.);
    return true;
}

// The two arrivals on the road take their time and camera from a sequence, and hand
// the ordinary picture back where they took it.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestRoadReelTest, "Quest.Scenes.Road", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestRoadReelTest::RunTest(const FString &)
{
    // A warm editor must not hide a blocking load in an unprimed game world.
    FTestWorldWrapper Game;
    if (!Game.CreateTestWorld(EWorldType::Game))
    {
        Game.ForwardErrorMessages(this);
        return false;
    }
    Cinema::Guide Road(Arrival::WrittenWatch());
    AddExpectedMessagePlain(Arrival::WatchReel, ELogVerbosity::Error);
    TestFalse(TEXT("An unprimed arrival uses its written timing without loading"),
              Road.Open(Game.GetTestWorld(), Arrival::WatchReel, FVector::ZeroVector));
    TestEqual(TEXT("Fallback preserves the clock"), Road.Story(1.), 1.);
    if (!TestTrue(TEXT("Prime the game world"), Game.GetTestWorld()->GetSubsystem<UQuestGameplayAssets>()->Prime()))
        return false;
    TestTrue(TEXT("A primed arrival has its camera"), Road.Open(Game.GetTestWorld(), Arrival::WatchReel, FVector::ZeroVector));

    auto *World = GEditor->GetEditorWorldContext().World();
    auto Prove = [&](const TCHAR *Path, const Cinema::Script &Written, double Last, bool Opens) {
        const FString Name = Path;
        Cinema::Guide Guide(Written);
        if (!TestTrue(Name + TEXT(" opens"), Guide.Open(World, Path, FVector::ZeroVector)))
            return;
        const double End = Guide.Now(Last);
        Cinema::Lens Seen;
        for (double T = 0.; T < End; T += .1)
        {
            if (!TestTrue(Name + TEXT(" has a camera"), Guide.See(T, Seen)) || !TestTrue(Name + TEXT(" only goes forward"), Guide.Story(T + .1) > Guide.Story(T)))
                return;
            // On the open side of the road, above the ground, looking along it.
            if (!TestTrue(Name + TEXT(" films from the front"), Seen.Eye.X < -900. && Seen.Eye.Z > 40. && Seen.Target.X > Seen.Eye.X + 300.))
                return;
        }
        for (const double T : {0., End})
            if (T > 0. || Opens)
            {
                Guide.See(T, Seen);
                TestTrue(Name + TEXT(" meets the ordinary picture"), Ordinary(Seen));
            }
    };
    Prove(Arrival::WatchReel, Arrival::WrittenWatch(), Arrival::Watch::Beats, true);
    // The other one takes over in the dark between two lands.
    Prove(Arrival::ShoreReel, Arrival::WrittenShore(), 4.75, false);
    const auto Lone = MakeShared<FJsonObject>();
    TestEqual(TEXT("A frame without moments has no news"), Arrival::Told(Lone, TEXT("ZoneBoss")).Number, 0);
    return true;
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
// The road of an opening scene is three great pieces. Every other set has more.
int Fewest(const Cinema::Film &Film) { return Film.OnRoad() ? 3 : 6; }
} // namespace

bool FQuestScenePreviewTest::RunTest(const FString &Parameters)
{
    auto *Editors = GEditor->GetEditorSubsystem<UAssetEditorSubsystem>();
    // A closed set's procedural meshes live until the next collection. Release
    // them between sets, after checking that closing Sequencer removed the actors.
    auto ClearSet = [] {
        CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
        return true;
    };
    AddCommand(new FFunctionLatentCommand(ClearSet));
    for (const auto *Bill : Cinema::Bills())
        if (const TCHAR *Path = Bill->Make()->Sequence())
        {
            TStrongObjectPtr<ULevelSequence> Sequence(LoadObject<ULevelSequence>(nullptr, Path));
            AddCommand(new FFunctionLatentCommand([this, Editors, Sequence] {
                TestTrue(TEXT("Its editor opens"), Editors->OpenEditorForAsset(Sequence.Get()));
                return true;
            }));
            AddCommand(new FUntilCommand([Least = Fewest(*Bill->Make())] { return Standing() >= Least; },
                                         [this, Bill] {
                                             AddError(FString::Printf(TEXT("%s has no set in the editor"), Bill->Moment));
                                             return true;
                                         },
                                         60.f));
            AddCommand(new FFunctionLatentCommand([this, Editors, Sequence] {
                TestFalse(TEXT("The preview leaves the sequence unchanged"), Sequence->GetPackage()->IsDirty());
                Editors->CloseAllEditorsForAsset(Sequence.Get());
                return true;
            }));
            AddCommand(new FUntilCommand([] { return Standing() == 0; },
                                         [this, Bill] {
                                             AddError(FString::Printf(TEXT("%s left its set in the editor"), Bill->Moment));
                                             return true;
                                         },
                                         10.f));
            AddCommand(new FFunctionLatentCommand(ClearSet));
        }
    return true;
}
#endif

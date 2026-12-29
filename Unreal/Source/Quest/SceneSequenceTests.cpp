#include "SceneStage.h"
#include "Cinema.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "LevelSequence.h"
#include "LevelSequenceActor.h"
#include "LevelSequencePlayer.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "MovieScene.h"
#include "ProceduralMeshComponent.h"
#include "Sections/MovieSceneDoubleSection.h"
#include "Sections/MovieSceneVectorSection.h"
#include "Tracks/MovieSceneDoubleTrack.h"
#include "Tracks/MovieSceneVectorTrack.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

// Can a Level Sequence play what a scene does today? Turn the camera, hero and
// light of the Haven into tracks, play them through the engine's own player,
// and compare every sample with the C++ scene.
namespace
{
constexpr int Hertz = 120;
constexpr double Loose = 1.; // One keeps the tightest limits below.

struct FLane
{
    const TCHAR *Name;
    double Limit; // How far a curve may stray, in the lane's own unit.
    TFunction<double(const Cinema::Shot &)> Read;
    int Axis = INDEX_NONE;
};
TArray<FLane> Lanes()
{
    using S = Cinema::Shot;
    TArray<FLane> All;
    auto Place = [&](const TCHAR *Name, double Limit, TFunction<FVector(const S &)> Get) {
        for (int I = 0; I < 3; ++I)
            All.Add({Name, Limit, [Get, I](const S &Of) { return Get(Of)[I]; }, I});
    };
    Place(TEXT("Eye"), .1, [](const S &Of) { return Of.Camera.Eye; });
    Place(TEXT("Target"), .1, [](const S &Of) { return Of.Camera.Target; });
    Place(TEXT("Feet"), .1, [](const S &Of) { return Of.Hero.Feet; });
    Place(TEXT("Palm"), .05, [](const S &Of) { return Of.Hero.Palm; });
#define LANE(Field, From, Limit) All.Add({TEXT(#Field), Limit, [](const S &Of) { return double(Of.From.Field); }})
    LANE(View, Camera, .02);
    LANE(Focus, Camera, 1.);
    LANE(Stop, Camera, .02);
    LANE(Heading, Hero, .05);
    LANE(Walk, Hero, .004);
    LANE(Steps, Hero, .001);
    LANE(Stow, Hero, .004);
    LANE(Look, Hero, .05);
    LANE(Nod, Hero, .05);
    LANE(Lean, Hero, .05);
    LANE(Gather, Hero, .004);
    LANE(Reach, Hero, .004);
    LANE(Sun, Light, .02);
    LANE(SunYaw, Light, .05);
    LANE(SunPitch, Light, .05);
    LANE(Sky, Light, .01);
    LANE(Face, Light, .01);
    LANE(Rim, Light, .01);
    LANE(Bloom, Light, .005);
#undef LANE
    All.Add({TEXT("Dark"), .004, [](const S &Of) { return Of.Dark; }});
    return All;
}
double Value(const AQuestSceneStage &Stage, const FLane &Lane)
{
    const FProperty *Field = Stage.GetClass()->FindPropertyByName(Lane.Name);
    return Lane.Axis == INDEX_NONE ? *Field->ContainerPtrToValuePtr<double>(&Stage)
                                   : (*Field->ContainerPtrToValuePtr<FVector>(&Stage))[Lane.Axis];
}

// Put a key wherever the curve through the keys so far strays the most, until
// it strays nowhere. One stretch lies between two cuts of the camera.
int Draw(FMovieSceneDoubleChannel &Curve, const TArray<double> &Y, int From, int To, double Limit, int Ticks)
{
    auto Slope = [&](int I) {
        const int A = FMath::Max(From, I - 1), B = FMath::Min(To, I + 1);
        return B > A ? (Y[B] - Y[A]) / (B - A) : 0.;
    };
    TArray<int> Keys{From};
    if (To > From)
        Keys.Add(To);
    for (int K = 0; K + 1 < Keys.Num();)
    {
        const int A = Keys[K], B = Keys[K + 1];
        double Worst = Limit;
        int At = INDEX_NONE;
        for (int I = A + 1; I < B; ++I)
        {
            const double Off = FMath::Abs(FMath::CubicInterp(Y[A], Slope(A) * (B - A), Y[B], Slope(B) * (B - A), double(I - A) / (B - A)) - Y[I]);
            if (Off > Worst)
                Worst = Off, At = I;
        }
        if (At == INDEX_NONE)
            ++K;
        else
            Keys.Insert(At, K + 1);
    }
    bool Flat = true;
    for (int I = From; I <= To; ++I)
        Flat &= FMath::Abs(Y[I] - Y[From]) <= 1e-9;
    if (Flat)
    {
        Curve.AddConstantKey(FFrameNumber(From * Ticks), Y[From]);
        return 1;
    }
    for (const int I : Keys)
    {
        FMovieSceneTangentData Lean;
        Lean.ArriveTangent = Lean.LeaveTangent = float(Slope(I) / Ticks);
        Curve.AddCubicKey(FFrameNumber(I * Ticks), Y[I], RCTM_User, Lean);
    }
    return Keys.Num();
}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestSceneSequenceTest, "Quest.Scenes.Sequencer",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestSceneSequenceTest::RunTest(const FString &Parameters)
{
    // ── The scene as it is ──────────────────────────────────────────────────
    const auto *Bill = Cinema::Find(TEXT("Haven"));
    if (!TestNotNull(TEXT("Haven has a scene"), Bill))
        return false;
    UWorld *World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("SceneSequenceTest"));
    auto &Context = GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.SetCurrentWorld(World);
    World->InitializeActorsForPlay(FURL());
    World->BeginPlay();
    auto *Rig = World->SpawnActor<AActor>();
    auto Film = Bill->Make();
    Film->Draft();
    Cinema::Set Stock;
    Stock.Put = [&](Cinema::Mesh &, Cinema::Set::EPaint, bool, FTransform) {
        auto *Part = NewObject<UProceduralMeshComponent>(Rig);
        Part->SetMaterial(0, UMaterialInstanceDynamic::Create(UMaterial::GetDefaultMaterial(MD_Surface), Part));
        return Part;
    };
    Stock.Skin = [](UProceduralMeshComponent *Part) { return Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0)); };
    Stock.Lamp = [&](Cinema::V, double, FLinearColor, bool) { return NewObject<UPointLightComponent>(Rig); };
    Film->Raise(Stock);
    const int Last = FMath::FloorToInt(Film->Length() * Hertz);
    TArray<Cinema::Shot> Shots;
    for (int I = 0; I <= Last; ++I)
    {
        Cinema::Shot Shot;
        Film->Play(double(I) / Hertz, Shot);
        Shots.Add(MoveTemp(Shot));
    }

    // ── The same scene as tracks ────────────────────────────────────────────
    UPackage *Package = CreatePackage(TEXT("/Temp/S_Haven"));
    auto *Sequence = NewObject<ULevelSequence>(Package, TEXT("S_Haven"), RF_Public | RF_Standalone);
    Sequence->Initialize();
    UMovieScene *Scene = Sequence->GetMovieScene();
    const int Ticks = FMath::RoundToInt(Scene->GetTickResolution().AsDecimal() / Hertz);
    TestEqual(TEXT("Samples fall on ticks"), Ticks * double(Hertz), Scene->GetTickResolution().AsDecimal());
    Scene->SetPlaybackRange(FFrameNumber(0), Last * Ticks + 1);
    const FGuid Stage = Scene->AddPossessable(TEXT("Stage"), AQuestSceneStage::StaticClass());
    Scene->TagBinding(TEXT("Stage"), UE::MovieScene::FFixedObjectBindingID(Stage, MovieSceneSequenceID::Root));
    TArray<TPair<int, int>> Stretches;
    for (int I = 0, From = 0; I <= Last; ++I)
        if (I == Last || Shots[I + 1].Cut != Shots[I].Cut)
            Stretches.Add({From, I}), From = I + 1;
    const auto All = Lanes();
    int Keys = 0;
    TMap<FName, UMovieScenePropertyTrack *> Tracks;
    TMap<FString, int> PerLane;
    for (const auto &Lane : All)
    {
        TArray<double> Y;
        for (const auto &Shot : Shots)
            Y.Add(Lane.Read(Shot));
        auto *&Track = Tracks.FindOrAdd(Lane.Name);
        const bool Fresh = !Track;
        if (Fresh)
        {
            if (Lane.Axis == INDEX_NONE)
                Track = Scene->AddTrack<UMovieSceneDoubleTrack>(Stage);
            else
            {
                Track = Scene->AddTrack<UMovieSceneDoubleVectorTrack>(Stage);
                CastChecked<UMovieSceneDoubleVectorTrack>(Track)->SetNumChannelsUsed(3);
            }
            Track->SetPropertyNameAndPath(Lane.Name, Lane.Name);
        }
        for (int S = 0; S < Stretches.Num(); ++S)
        {
            const auto [From, To] = Stretches[S];
            if (Fresh)
            {
                auto *Part = Track->CreateNewSection();
                Part->SetRange(TRange<FFrameNumber>(FFrameNumber(From * Ticks), FFrameNumber((To + 1) * Ticks)));
                Part->SetCompletionMode(EMovieSceneCompletionMode::RestoreState);
                Track->AddSection(*Part);
            }
            auto *Part = Track->GetAllSections()[S];
            auto &Curve = *Part->GetChannelProxy().GetChannel<FMovieSceneDoubleChannel>(FMath::Max(0, Lane.Axis));
            const int Made = Draw(Curve, Y, From, To, Lane.Limit * Loose, Ticks);
            Keys += Made;
            PerLane.FindOrAdd(Lane.Name) += Made;
        }
    }

    // ── Played by the engine ────────────────────────────────────────────────
    auto *First = World->SpawnActor<AQuestSceneStage>(), *Second = World->SpawnActor<AQuestSceneStage>();
    const double Before = First->View;
    ALevelSequenceActor *Host = nullptr;
    FMovieSceneSequencePlaybackSettings How;
    How.bPauseAtEnd = true;
    auto *Player = ULevelSequencePlayer::CreateLevelSequencePlayer(World, Sequence, How, Host);
    if (!TestNotNull(TEXT("The engine made a player"), Player))
        return false;
    Host->SetBindingByTag(TEXT("Stage"), {First});
    const FFrameRate Rate = Scene->GetTickResolution(), Shown = Player->GetFrameRate();
    auto Seek = [&](int I) {
        Player->SetPlaybackPosition(FMovieSceneSequencePlaybackParams(FFrameRate::TransformTime(FFrameTime(I * Ticks), Rate, Shown), EUpdatePositionMethod::Scrub));
    };
    TMap<FString, double> Miss;
    int Wrong = 0;
    auto Compare = [&](const AQuestSceneStage &Of, int I) {
        for (const auto &Lane : All)
        {
            const double Off = FMath::Abs(Value(Of, Lane) - Lane.Read(Shots[I]));
            Miss.FindOrAdd(Lane.Name) = FMath::Max(Miss.FindRef(Lane.Name), Off);
            Wrong += Off > Lane.Limit * Loose * 1.02 + 1e-3;
        }
    };
    const double Start = FPlatformTime::Seconds();
    for (int I = 0; I <= Last; ++I)
        Seek(I);
    const double Each = (FPlatformTime::Seconds() - Start) / (Last + 1);
    for (int I = 0; I <= Last; ++I)
        Seek(I), Compare(*First, I);
    TestEqual(TEXT("Forward playback matches the C++ scene"), Wrong, 0);
    Wrong = 0;
    for (int I = Last; I >= 0; I -= 7)
        Seek(I), Compare(*First, I);
    TestEqual(TEXT("Any moment gives the same picture, whatever came before"), Wrong, 0);

    // Another hero steps in while it plays.
    Host->SetBindingByTag(TEXT("Stage"), {Second});
    Wrong = 0;
    Seek(Last / 3), Compare(*Second, Last / 3);
    TestEqual(TEXT("A new binding takes over"), Wrong, 0);
    TestEqual(TEXT("The old one gets its own value back"), First->View, Before);

    // Pause holds the scene while the world goes on.
    Host->SetBindingByTag(TEXT("Stage"), {First});
    Seek(0);
    Player->Play();
    for (int I = 0; I < 60; ++I)
        World->Tick(LEVELTICK_All, 1.f / 60);
    const double Second1 = Player->GetCurrentTime().AsSeconds();
    Player->Pause();
    for (int I = 0; I < 60; ++I)
        World->Tick(LEVELTICK_All, 1.f / 60);
    const double Second2 = Player->GetCurrentTime().AsSeconds();
    TestTrue(FString::Printf(TEXT("Playing moves with the world (%.3f s)"), Second1), FMath::IsNearlyEqual(Second1, 1., .05));
    TestEqual(TEXT("Paused stands still"), Second2, Second1);
    Player->Play();
    Player->GoToEndAndStop();
    TestEqual(TEXT("A skip gives everything back"), First->View, Before);

    // ── What it costs ───────────────────────────────────────────────────────
    const FString File = FPaths::ProjectSavedDir() / TEXT("S_Haven.uasset");
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    TestTrue(TEXT("It saves as an ordinary asset"), UPackage::SavePackage(Package, Sequence, *File, Args));
    UE_LOG(LogTemp, Display, TEXT("Quest sequence Haven %.1f s, %d cuts, %d tracks, %d keys for %d samples, %.1f us a frame, %lld KB"),
           Film->Length(), Stretches.Num(), Tracks.Num(), Keys, Shots.Num() * All.Num(), Each * 1e6, IFileManager::Get().FileSize(*File) / 1024);
    for (const auto &[Name, Off] : Miss)
        UE_LOG(LogTemp, Display, TEXT("Quest sequence lane %-9s %4d keys, off by %.5f at most"), *Name, PerLane[Name], Off);
    GEngine->DestroyWorldContext(World);
    World->DestroyWorld(false);
    return true;
}
#endif

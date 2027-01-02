#include "Reel.h"

#if WITH_EDITOR
#include "SceneCast.h"
#include "Stagecraft.h"
#include "HeroMotion.h"
#include "Physique.h"
#include "Async/Async.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Containers/Ticker.h"
#include "Editor.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "ISequencer.h"
#include "ISequencerModule.h"
#include "LevelSequence.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/DelayedAutoRegister.h"
#include "MovieScene.h"
#include "ProceduralMeshComponent.h"
#include "UObject/GCObject.h"

// Opening the sequence of a scene in the editor puts up its set, its light and a
// hero to stand in, so that nobody has to move a camera through an empty room. All
// of it goes when Sequencer closes, and none of it is ever saved. The stand-in
// walks and turns. Gear, hands and the look of the head only show in the game.
namespace Cinema
{
namespace
{
class FPreview final : public FGCObject
{
    TWeakPtr<ISequencer> Sequencer;
    TSharedPtr<Film, ESPMode::ThreadSafe> Scene;
    TSharedPtr<Reel> Marks;
    TFuture<void> Draft;
    TWeakObjectPtr<AActor> Stage;
    TArray<TObjectPtr<UMeshComponent>> Parts;
    TArray<TObjectPtr<UPointLightComponent>> Lamps;
    TArray<TObjectPtr<UMaterialInstanceDynamic>> Coats;
    TObjectPtr<USkeletalMeshComponent> Hero;
    TObjectPtr<UPostProcessComponent> Look;
    TObjectPtr<UMaterialInstanceDynamic> Leaves;
    Meadow::FBreezeClock Wind;
    Meadow::FSceneWind FilmWind;
    Lights Rig;
    Angles Home;
    int Recapture = 0;
    double Shown = -1e9;
    bool Changed = false;
    FDelegateHandle Edits;

  public:
    static TSharedPtr<FPreview> Of(const TSharedRef<ISequencer> &Now)
    {
        const auto *Root = Now->GetRootMovieSceneSequence();
        for (const auto *Bill : Bills())
        {
            auto Film = Bill->Make();
            if (!Root || !Film->Sequence() || Root->GetPathName() != Film->Sequence())
                continue;
            Film->Cast({});
            auto Marks = Reel::Open(Film->Sequence());
            if (!Marks || !Film->Cue(Marks->Marks, Marks->Way))
            {
                UE_LOG(LogTemp, Error, TEXT("Quest scene %s misses a mark, so its set can't go up"), Bill->Moment);
                return nullptr;
            }
            auto Made = MakeShared<FPreview>();
            Made->Sequencer = Now;
            Made->Scene = Film;
            Made->Marks = Marks;
            Made->Draft = Async(EAsyncExecution::ThreadPool, [Film] { Film->Draft(); });
            Made->Edits = Now->OnMovieSceneDataChanged().AddLambda([Weak = Made.ToWeakPtr()](EMovieSceneDataChangeType) {
                if (const auto Here = Weak.Pin())
                    Here->Changed = true;
            });
            return Made;
        }
        return nullptr;
    }
    virtual ~FPreview() override
    {
        if (Draft.IsValid())
            Draft.Wait();
        if (const auto Now = Sequencer.Pin())
            Now->OnMovieSceneDataChanged().Remove(Edits);
        if (Stage.IsValid())
            Stage->Destroy();
    }
    bool Shows(const TSharedRef<ISequencer> &Now) const { return Sequencer.Pin() == Now; }

    // False once Sequencer or the level is gone.
    bool Tick()
    {
        const auto Now = Sequencer.Pin();
        if (!Now)
            return false;
        if (Draft.IsValid() && !Draft.IsReady())
            return true;
        if (Draft.IsValid())
        {
            Draft = {};
            Raise();
        }
        if (!Stage.IsValid())
            return false;
        const auto *Root = Now->GetRootMovieSceneSequence();
        const UMovieScene &Script = *Root->GetMovieScene();
        const double T = Now->GetGlobalTime().AsSeconds();
        if (Changed)
        {
            // The way may be another. New marks count from the next time it is opened.
            if (const auto Fresh = Reel::Open(Scene->Sequence()))
                Marks = Fresh;
        }
        else if (T == Shown && !Recapture)
        {
            // Retire the last moving velocity even without another Dress.
            Wind.Set(Leaves, T, true);
            FilmWind.Update(true);
            return true;
        }
        const bool Cut = Changed || Now->GetPlaybackStatus() != EMovieScenePlayerStatus::Playing;
        Changed = false;
        Shown = T;
        auto Find = [&]<class TKind>(const FMovieSceneObjectBindingID &Id, TKind *) -> TKind * {
            for (const auto &Bound : Now->FindBoundObjects(Id.GetGuid(), MovieSceneSequenceID::Root))
                if (auto *Actor = Cast<TKind>(Bound.Get()))
                    return Actor;
            return nullptr;
        };
        auto Tagged = [&]<class TKind>(FName Tag, TKind *Kind) -> TKind * {
            const auto *Known = Script.AllTaggedBindings().Find(Tag);
            return Known && Known->IDs.Num() ? Find(Known->IDs[0], Kind) : nullptr;
        };
        const auto *Who = Tagged(TEXT("Hero"), static_cast<AQuestSceneHero *>(nullptr));
        const auto *Glow = Tagged(TEXT("Light"), static_cast<AQuestSceneLight *>(nullptr));
        const auto *Id = Reel::Camera(Script, T);
        const auto *Camera = Id ? Find(*Id, static_cast<AActor *>(nullptr)) : nullptr;
        if (!Who || !Glow || !Camera)
            return true;
        const auto *Eye = Camera->FindComponentByClass<UCameraComponent>();
        Shot Out;
        Marks->See(Out, T, *Who, Tagged(TEXT("Guest"), static_cast<AQuestSceneHero *>(nullptr)), *Glow, Eye, V::ZeroVector);
        Scene->Dress(T < 0. ? -FMath::Max(.001, T - Marks->Opening()) : T, Out);
        if (!Scene->OnRoad())
        {
            Shine(Out.Light, Eye->GetComponentRotation().Yaw, Rig, Home);
            Look->Settings.BloomIntensity = Out.Light.Bloom;
            Look->Settings.VignetteIntensity = Out.Light.Vignette;
        }
        Wind.Set(Leaves, T, Cut);
        FilmWind.Update(Cut);
        FHeroStep Step{FTransform(FRotator(0, Out.Hero.Facing().Rotator().Yaw, 0), Out.Hero.Feet, FVector(UHeroMotion::ScaleFor(false))), float(Out.Hero.Steps), float(Out.Hero.Walk),
                       float(Actor::StepLength), V::ZeroVector, {}};
        CastChecked<UHeroMotion>(Hero->GetAnimInstance())->Advance(Step, T, -1.f, {}, 0., 0.);
        // The stand-in has no weapon. Its place is known all the same.
        Scene->Posed([this](FName Name) { return CastChecked<UHeroMotion>(Hero->GetAnimInstance())->Landmark(Name); }, FTransform(Out.Hero.Steel, Out.Hero.Hilt));
        if (Recapture > 0 && --Recapture == 0)
            Rig.Sky->RecaptureSky();
        GEditor->RedrawLevelEditingViewports();
        return true;
    }
    virtual void AddReferencedObjects(FReferenceCollector &Collector) override
    {
        Collector.AddReferencedObjects(Parts);
        Collector.AddReferencedObjects(Lamps);
        Collector.AddReferencedObjects(Coats);
        Collector.AddReferencedObject(Hero);
        Collector.AddReferencedObject(Look);
        Collector.AddReferencedObject(Leaves);
    }
    virtual FString GetReferencerName() const override { return TEXT("Quest scene preview"); }

  private:
    void Raise()
    {
        FActorSpawnParameters How;
        How.ObjectFlags = RF_Transient;
        How.bTemporaryEditorActor = true;
        How.bHideFromSceneOutliner = true;
        auto *Made = GEditor->GetEditorWorldContext().World()->SpawnActor<AActor>(How);
        if (!Made)
            return;
        Stage = Made;
        Wind = {};
        FilmWind.Samples.Reset();
        auto *Root = NewObject<USceneComponent>(Made);
        Root->SetMobility(EComponentMobility::Movable);
        Made->SetRootComponent(Root);
        Root->RegisterComponent();
        // The sequence counts from the middle of the level here.
        if (!Scene->OnRoad())
            Root->SetWorldLocation(-District);
        Rig = Hang(*Made);
        Home = {Rig.Fill->GetComponentRotation(), Rig.Face->GetComponentRotation(), Rig.Rim->GetComponentRotation(), Rig.Bounce->GetComponentRotation()};
        Rig.Sky->SetWorldLocation(V(0., 0., 420.));
        Leaves = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/M_Verge.M_Verge")), Made);
        auto Kit = Stock(*Made, V::ZeroVector, {Parts, Lamps, Coats, Leaves, nullptr, &FilmWind});
        if (Scene->OnRoad())
        {
            // The game has a road already. Here it is part of the set, in its own light.
            // The glow around the sun follows the camera there, and stays away here.
            Mesh Ground(false), Vista(false), Mist(false), Sun(false);
            Meadow::Backdrop(Ground, Vista, Mist, 1, 1, false, false, 0, FString(), &Sun);
            Kit.Put(Ground, Set::EPaint::Living, true, FTransform::Identity);
            Kit.Put(Vista, Set::EPaint::Living, false, FTransform::Identity);
            Kit.Put(Mist, Set::EPaint::Glow, false, FTransform::Identity);
        }
        Scene->Raise(Kit);
        Look = NewObject<UPostProcessComponent>(Made);
        Picture(Look->Settings);
        // The camera of the sequence has the focus.
        Look->Settings.bOverride_DepthOfFieldEnabled = Look->Settings.bOverride_DepthOfFieldFocalDistance = false;
        Look->Settings.bOverride_DepthOfFieldFstop = Look->Settings.bOverride_DepthOfFieldSensorWidth = false;
        Look->RegisterComponent();
        Hero = NewObject<USkeletalMeshComponent>(Made);
        Hero->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Hero->SetLightingChannels(true, true, false);
        Hero->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
        Hero->RegisterComponent();
        Hero->SetComponentTickEnabled(false);
        Hero->SetSkeletalMesh(LoadObject<USkeletalMesh>(nullptr,
            TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple")));
        Hero->SetAnimInstanceClass(UHeroMotion::StaticClass());
        CastChecked<UHeroMotion>(Hero->GetAnimInstance())->Bind();
        Recapture = 6;
        UE_LOG(LogTemp, Display, TEXT("Quest scene preview is up with %d parts"), Parts.Num());
    }
};

TArray<TSharedPtr<FPreview>> &Open()
{
    static TArray<TSharedPtr<FPreview>> All;
    return All;
}
void Watch(TSharedRef<ISequencer> Now)
{
    // Sequencer has no sequence yet while it is being made.
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Weak = Now.ToWeakPtr()](float) {
        if (const auto Here = Weak.Pin())
            if (auto Made = FPreview::Of(Here.ToSharedRef()))
                Open().Add(Made);
        return false;
    }));
    Now->OnCloseEvent().AddLambda([](TSharedRef<ISequencer> Gone) { Open().RemoveAll([&](const auto &One) { return One->Shows(Gone); }); });
}
FDelayedAutoRegisterHelper Register(EDelayedRegisterRunPhase::EndOfEngineInit, [] {
    if (!GIsEditor || IsRunningCommandlet())
        return;
    FModuleManager::LoadModuleChecked<ISequencerModule>(TEXT("Sequencer")).RegisterOnSequencerCreated(FOnSequencerCreated::FDelegate::CreateStatic(&Watch));
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float) {
        Open().RemoveAll([](const auto &One) { return !One->Tick(); });
        return true;
    }));
    FEditorDelegates::OnEditorPreExit.AddLambda([] { Open().Reset(); });
});
} // namespace
} // namespace Cinema
#endif

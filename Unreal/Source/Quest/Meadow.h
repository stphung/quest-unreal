#pragma once

#include "CoreMinimal.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "QuestSession.h"
#include "CombatNumbers.h"
#include "MeadowMesh.h"
#include "Physique.h"
#include "FishingKit.h"
#include "HavenMap.h"
#include "RowanMotion.h"
#include "Gait.h"
#include "Arrivals.h"
#include "ArmStudy.h"
#include "ArmHarness.h"
#include "Bestiary.h"
#include "Challenges.h"
#include "Chamber.h"
#include "Cinema.h"
#include "Cloak.h"
#include "Controls.h"
#include "Menu.h"
#include "Waypoints.h"
#include "GameplayScore.h"
#include "GameplayAssets.h"
#include "Breeze.h"
#include "Meadow.generated.h"

namespace Meadow { class Handwear; }

namespace QuestCombat
{
struct Impact
{
    Trials::View Before;
    double When, Tempo;
    bool Player, Enemy, Critical;
    Rowan::Phrase Action;
    bool Damaged;
    FName Counter;
    bool Swung = false, Silent = false;
};
// Health belongs to the opponent on screen, including its final reaction.
struct HealthBar
{
    FString Name;
    double Current = 0., Maximum = 0.;
    float Opacity = 1.f;
    bool Defeated = false;
};
struct Reel
{
    Trials::View Before, Result;
    double At, Rate;
    bool Silent = false;
};
struct Catch
{
    double At;
    FString Name, Rarity;
    int Index, Count;
};
struct LineCues
{
    bool Casting = false, Bite = false;
    FName Sample(double Reach, bool InWater);
};
struct EdgeFrame
{
    double At;
    FVector Grip;
    FQuat Aim;
};
enum class ENoticeExit { None, Shore, Chamber };
struct Notice
{
    double At;
    FString Label;
    bool Legendary;
    ENoticeExit Exit;
    FName Sound;
};
}

// Keep text entry and discrete key presses in OS event order. Polling
// one key each render frame can drop letters or reorder rapid commands.
// The pointer and the controller press what the last picture offered, and
// join the same queue.
UCLASS()
class UQuestViewport : public UGameViewportClient
{
    GENERATED_BODY()
  public:
    virtual void Init(FWorldContext &Context, UGameInstance *Game, bool NewAudio) override;
    virtual void Draw(FViewport *Viewport, FCanvas *SceneCanvas) override;
#if PLATFORM_MAC
    virtual bool ProcessScreenShots(FViewport *Target) override;
#endif
    virtual bool InputKey(const FInputKeyEventArgs &Args) override;
    virtual bool InputChar(FViewport *Source, int32 Id, TCHAR Ch) override;
    virtual bool InputAxis(const FInputKeyEventArgs &Args) override;
    virtual EMouseCursor::Type GetCursor(FViewport *Target, int32 X, int32 Y) override;
    virtual void LostFocus(FViewport *Target) override;
    virtual void ReceivedFocus(FViewport *Target) override;
    TArray<FString> Commands;
    QuestControls::FScreen Screen;
#if QUEST_DEBUG_MENU
    friend class FQuestDebug;
    // The key above Tab opens the playtest tools instead of the console.
    bool Playtesting = false;
#endif
    // The next key becomes a shortcut instead of doing anything.
    bool Listening = false;
    void Poll(double Now);
    void Discard();
    void Drain(TArray<FString> &Pending);
    // Rehearsals act through the same events as a person. Once one has moved
    // the pointer, the real one on this computer no longer takes part.
    void TryKey(FKey Key, TCHAR Character, bool WithRepeat = false);
    void TryPoint(FVector2D Place);
    void TryClick(FVector2D Place, FKey Button = EKeys::LeftMouseButton, bool Twice = false);
    // A finger lets go some pictures after it came down. Meanwhile the world moves.
    void TryPress(FVector2D Place, FKey Button = EKeys::LeftMouseButton, bool Twice = false);
    void TryRelease(FKey Button);
    void TryPad(FKey Button);
#if !UE_BUILD_SHIPPING
    bool CheckSliders();
    bool HasSliders() const { return !Sliders.IsEmpty(); }
#endif

  private:
    friend class SQuestSlider;
    friend class AQuestPlayer;
    TSharedPtr<class SCanvas> SliderCanvas;
    TArray<TSharedPtr<class SQuestSlider>> Sliders;
    void SyncSliders();
    bool SliderFocused() const;
    bool TrySlider(FVector2D Place);
    EMouseCursor::Type LastCursor = EMouseCursor::Default;
    bool LargeSword = false;
    void *ActiveSword = nullptr;
    bool Printable = false, Rehearsed = false;
    bool Shift = false, SuppressCharacter = false;
    bool Erasing = false;
    TArray<FKey> Modifiers;
    FKey WakeKey;
    double FocusAt = -1.;
    bool KeyboardKey(const FInputKeyEventArgs &Args);
    void DeviceChanged(EInputDeviceConnectionState State, FPlatformUserId User, FInputDeviceId Device);
    void Follow();
    void Settle(int Before);
    void Emit(FKey Key, EInputEvent Event);
};

UCLASS()
class AMeadowGameMode : public AGameModeBase
{
    GENERATED_BODY()
  public:
    AMeadowGameMode();
};

// The light of the road, kept while a scene has the lamps.
struct FHouseLights
{
    FRotator Key, Fill, Face, Rim, Bounce;
    FVector SkyPlace;
    float Shadows = 0.f, Veil = 0.f, SkyPower = 0.f, FacePower = 0.f, FillPower = 0.f, SkyThreshold = 0.f;
};

// Observe the live session, never the delayed combat picture. A first
// snapshot (including a loaded hero) establishes a baseline silently.
struct FQuestStepCue
{
    FString Hero;
    bool Automatic = false;
    FString PlayerStep;
    double ReadyAt = -1., Since = -10.;

    void Observe(const FString &Current, bool Underway, const FString &Step, double Now)
    {
        if (Hero != Current || PlayerStep != Step)
        {
            // A squad timer can expire just before its report arrives.
            // Let the next frames settle before announcing the current step.
            const bool Continue = Automatic || ReadyAt >= 0.;
            ReadyAt = Continue && Hero == Current && !Current.IsEmpty() && !Step.IsEmpty() ? Now + .35 : -1.;
            Since = -10.;
        }
        Hero = Current;
        Automatic = Underway;
        PlayerStep = Step;
    }

    // An achievement can cover the field on the very tick a squad returns.
    bool Reveal(double Now)
    {
        if (ReadyAt < 0. || Now < ReadyAt)
            return false;
        ReadyAt = -1.;
        Since = Now;
        return true;
    }
};

// Compare the pages that actually reached the screen, including an
// opponent's asynchronous move and any clamped Journey selection.
struct FQuestInterfaceCue
{
    FName Observe(const Trials::Memory &Shown, FIntPoint Sheet, const FString &Warning, bool Visible,
                  bool Unavailable = false, bool Loading = false);

  private:
    Trials::View Last;
    FString LastTag, LastWarning;
    FIntPoint LastSheet{INDEX_NONE, 0};
    bool WasVisible = false, WasUnavailable = false;
};

UCLASS()
class AMeadowHUD : public AHUD
{
    GENERATED_BODY()
  public:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void DrawHUD() override;
    bool BoardCoversWorld() const;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

  private:
    // The end of Act I plays for whoever asks in Journey. Its only link to the
    // session is that page, where the original Rust rules say who may.
    bool CanWatchDeparture() const;

    // The scenes for the biggest moments. See Cinema.h. They only read the
    // page that Quest opened, and hold back its card until the last shot.
    enum class EScreening : uint8
    {
        None,
        Building, // The set is being made on another thread.
        Dimming,  // The game goes dark, and then the set goes up.
        Waiting,  // Nobody is at the controls.
        Rolling,
        Held, // The last shot, behind the card.
        Leaving
    };
    EScreening Screening = EScreening::None;
    TSharedPtr<Cinema::Film, ESPMode::ThreadSafe> Film;
    TFuture<void> FilmDraft;
    TSharedPtr<Cinema::Reel> FilmReel;         // Its Level Sequence, when it has one.
    TWeakObjectPtr<class UCameraComponent> FilmLens;
    TOptional<Cinema::Actor> Staged; // The hero belongs to a scene.
    const Cinema::Billing *FilmBill = nullptr;
    int FilmTold = 0;                           // The number of this moment, or zero when it is from an earlier day.
    TSet<int> FilmsDone;                        // Moments that were dealt with, by number.
    bool FilmEncore = false, FilmCard = false;  // Watched again, or followed by a card.
    bool FilmOnRoad = false, FilmPaused = false; // It waits for a free road, or the player stopped it.
    bool FilmFromDark = false, FilmStalled = false; // It follows another one, or its next part isn't ready.
    FString FilmNext;                            // The scene that the player said yes to.
    TFuture<void> FilmsLeft;                     // Scenes that end their work out of the way.
    bool ReelsOpen = false;
    int ReelPick = 0, ReelTop = 0; // The chosen row and the first on screen.
    double FilmAt = 0., FilmBeat = 0., FilmPrompt = -1., FilmReveal = -10., FilmDark = 0., LastTouched = FPlatformTime::Seconds();
    int FilmCut = 0, FilmRecapture = 0, FilmFrames = 0;
    double FilmStart = 0., FilmWorst = 0., FilmWorstAt = 0.;
    double FilmStood = 0.; // Seconds that scenes were paused. Cloth doesn't move then.
    double Swaying() const { return Clock - FilmStood; }
    int FilmSky = 0;
    // What the hero gave up last. Quest forgets it at once.
    TOptional<Meadow::Outfit> LaidDown;
    bool FilmsClosed() const, FilmAwaited() const;
    bool KeepsClothes() const;
    FHouseLights House;
    UPROPERTY() TObjectPtr<class ACameraActor> FilmCamera;
    UPROPERTY() TArray<TObjectPtr<class UMeshComponent>> FilmParts;
    UPROPERTY() TArray<TObjectPtr<class UPointLightComponent>> FilmLamps;
    Meadow::FBreezeClock RoadWind, HomeWind;
    Meadow::FSceneWind FilmWind;
    // A film changes these while nothing on the set may be wearing them.
    UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> FilmCoats;
    UPROPERTY() TObjectPtr<class UAudioComponent> FilmSound;
    bool RoadBusy() const;
    const Cinema::Billing *FilmDue();
    void SettleFilm(const FString &Name);
    bool FilmHasKeys() const;
    void PauseFilm(bool Stop);
    bool TakeFilmLevel(const FString &Command);
    void DrawFilmControls(Trials::Board &B, bool Stopped, double Y);
    TArray<const Cinema::Billing *> PastScenes() const;
    bool TakeReel(const FString &KeyName);
    void DrawReels(Trials::Board &B);
    bool FilmCovers() const, FilmInDark() const;
    // Dark when the picture before it has already gone.
    void OpenFilm(const FString &Name, bool Encore, bool Dark = false);
    void TickFilm(float Dt);
    bool RaiseFilm();
    void RollFilm();
    void StartFilmSound();
    void FeedFilm();
    void ShootFilm();
    void StrikeFilm(bool Unseen = false); // Unseen when the picture stays as it is.
    void DrawFilmShade();
    void DrawFilm();

    TSharedPtr<FJsonObject> Take;
    TArray<FString> Shots;
    int32 ReviewFrame = 0;
    void FinishAudit();
#if WITH_EDITOR
    bool AdvanceSmoke();
    TFuture<FString> SmokeFallback;
    double SmokeDeadline = 0;
    FString SmokePath;
    int32 SmokeTicks = 0;
    bool StartAudit(FString &TakeName);
    int32 AuditIndex = INDEX_NONE;
    bool MoreAudits = false;
    FDelegateHandle CaptureHandle;
    TFuture<bool> WritingStill;
    FString StillPath;
    void FinishStill();
    void SaveStill(int32 Width, int32 Height, const TArray<FColor> &Pixels);
#endif
    UPROPERTY() TObjectPtr<AActor> Stage;
    UPROPERTY() TObjectPtr<class ACameraActor> RoadCamera;
    float FocusGoal = 0, FocusFrom = 0, FocusAmount = 0;
    double FocusAt = 0;
    UPROPERTY() TObjectPtr<ACameraActor> FlightCamera;
    UPROPERTY() TArray<TObjectPtr<class UProceduralMeshComponent>> FlightParts;
    bool InFlight = false;
    void FlightScene();
    UPROPERTY() TObjectPtr<ACameraActor> ShrineCamera;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> ShrineParts;
    UPROPERTY() TArray<TObjectPtr<class UPointLightComponent>> ShrineLights;
    Sanctuary::Chamber ShrineMotion;
    void VaultScene();
    UPROPERTY() TObjectPtr<ACameraActor> HomeCamera;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> HomeParts;
    UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> HomeCoats;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> HomeFlames;
    UPROPERTY() TObjectPtr<class UNiagaraComponent> HomeAir;
    TArray<FVector2D> HomePages;
    void SampleVents(TConstArrayView<Hearth::VentCue> Sources, FQuat Facing);
    TArray<TArray<Hearth::Vent>> HomeVents;
    UPROPERTY() TObjectPtr<UPointLightComponent> HomeLight;
    TArray<int> HomeTiers;
    TArray<double> HomeTimes;
    bool AtHome = false;
    void HavenScene();
    UPROPERTY() TObjectPtr<ACameraActor> ForgeCamera;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> ForgeParts;
    UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> ForgeLights;
    int ForgeBeat = -1;
    double ForgeTime = 0;
    FString ForgePhase;
    bool AtForge = false;
    void ForgeScene();
    UPROPERTY() TArray<TObjectPtr<class UNiagaraComponent>> BoardEffects;
    TBitArray<> DrawnEffects;
    TArray<FVector4> SampleBoard(Trials::Emitter Kind, int32 Cue, float Age);
    UPROPERTY() TObjectPtr<ACameraActor> GaleCamera;
    UPROPERTY() TObjectPtr<class USkeletalMeshComponent> LeviathanRig;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> GaleParts;
    UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> GaleLights;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> GaleSea;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> GaleHide;
    UPROPERTY() TObjectPtr<class UNiagaraComponent> GaleRain;
    UPROPERTY() TObjectPtr<class UNiagaraComponent> Whitecaps;
    void SampleGale(FVector Origin, const struct FGaleSwell *Sea, FQuat Facing = FQuat::Identity,
                    FLinearColor Light = FLinearColor::White);
    int HuntStage = -1;
    double HuntStart = 0;
    void StormScene();
    UPROPERTY() TObjectPtr<ACameraActor> DeepCamera;
    UPROPERTY() TArray<TObjectPtr<UActorComponent>> DeepParts;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> DeepAsh; // A guardian that burns away.
    TSharedPtr<struct FDeepStage> DeepStage;
    UPROPERTY() TObjectPtr<UNiagaraComponent> ShaftAir;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> CampSmoke;
    void SampleDeepAir(const struct FDeepAir *Cue);
    UPROPERTY() TObjectPtr<UNiagaraComponent> ShaftEvents;
    int DeepEventCount = 0;
    void SampleDeepEvents(FVector Origin, const struct FDeepEvents &Cue);
    UPROPERTY() TObjectPtr<UNiagaraComponent> ShaftBreak;
    UPROPERTY() TObjectPtr<UNiagaraComponent> ShaftRise;
    UPROPERTY() TObjectPtr<UNiagaraComponent> ShaftGate;
    int DeepRiseCount = 0, DeepGateCount = 0;
    void SampleDeepBreak(FVector Origin, const struct FDeepBreak *Cue);
    void SampleDeepGateway(FVector Origin, const struct FDeepGateway &Cue);
    void SampleDeepRise(FVector Origin, const struct FDeepRise &Cue);
    bool AtDeep = false;
    void DeepScene();
    TSharedPtr<struct FDeepErrands> DeepErrands;
    bool ChoosesHero() const; // One of the pages where the account can change is open.
    bool DeepWoke = false; // One of their presses ended a suspension.
    bool TakeDeepKey(FString &KeyName);
    void RunErrands();
    void ReadErrands(struct FDeepSight &Sight) const;
    // The picture that the Deep's interface points into, or null elsewhere.
    const struct FDeepSight *DeepSight() const;
    // True while a scene plays. Any key ends it instead of reaching Quest.
    bool SkipDeepScene();
    // The way back to the camp is over at once. True if there was any left.
    bool RushDeep(const FString &Key);
    // Show again how a core woke, or how the Gateway opened.
    bool RecallDeepScene(bool Gateway);
    TSharedPtr<struct FDeepCall> DeepCall;
    void Herald();
    bool TakeHerald(const FString &KeyName);
    UPROPERTY() TObjectPtr<class UFont> Typeface;
    UPROPERTY() TObjectPtr<UFont> Mono;
    QuestAssets::TRequest<class UTexture2D> EquipmentIcons;
    UPROPERTY() TObjectPtr<UMaterialInterface> Surface;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> LandscapeSurface;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> CanopyShadow;
    bool bProjectedSun = false;
    void BreakLight(float Blend);
    void SwitchSetCamera(ACameraActor *NextCamera);
    void FollowRoad();
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> FishingWater;
    UPROPERTY() TObjectPtr<class UNiagaraComponent> Pollen;
    UPROPERTY() TObjectPtr<class UNiagaraComponent> RoadDrift;
    UPROPERTY() TObjectPtr<class UNiagaraComponent> FloatingCrystals;
    UPROPERTY() TObjectPtr<class UNiagaraComponent> DistantFlock;
    UPROPERTY() TObjectPtr<class UNiagaraComponent> ShoreLights;
    void SampleShore(const FString &Spot, int64 Frame, bool Reduced);
    void SetDrift(Meadow::DriftCue Cue);
    void SampleWeather(FIntVector Place, bool Reduced, float Seconds);
    UProceduralMeshComponent *MakePart(bool Shadow = true);
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Legs;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Arm;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Shoulder;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> GuardShoulder;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> OffHand;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> RightGlove;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> LeftGlove;
    TSharedPtr<Meadow::Handwear> LeftHand, RightHand; // What the two gloves above draw.
    double RightHaft = 4., LeftHaft = 4.;             // How thick the weapon is where each hand closes on it.
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Vambrace;
    UPROPERTY() TObjectPtr<class UPointLightComponent> Impact;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> GroundPart;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> VistaPart;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> MistPart;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> SunPart; // The light around the sun of the first road.
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> PailPart;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> BailPart;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> PailContact;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> PailFish;
    FString PailSpecies;
    double SettledAt = 0;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> RodPart;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> LinePart;
    UPROPERTY() TObjectPtr<UMaterialInterface> Haze;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> WorldFire;
    UPROPERTY() TObjectPtr<class USkyLightComponent> Sky;
    UPROPERTY() TObjectPtr<class UDirectionalLightComponent> KeyLight;
    UPROPERTY() TObjectPtr<UDirectionalLightComponent> RimLight;
    UPROPERTY() TObjectPtr<UDirectionalLightComponent> FillLight;
    UPROPERTY() TObjectPtr<UDirectionalLightComponent> FaceLight;
    UPROPERTY() TObjectPtr<UDirectionalLightComponent> BounceLight;
    UPROPERTY() TObjectPtr<UPointLightComponent> LaneLight;
    UPROPERTY() TObjectPtr<class UExponentialHeightFogComponent> AirVeil;
    void LightJourney(float Blend, float Door);
    void BounceLights();
    UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lamps;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Gate;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> FootShade;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> RearShin;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> LeadShin;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> RearBoot;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> LeadBoot;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> LeadContact;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> RearContact;
    int32 SoleOpacity[2] = {-1, -1};
    bool RaisedBoot[2] = {};
    FIntVector LastScene = FIntVector::ZeroValue;
    FIntVector FromScene = FIntVector::ZeroValue;
    FIntPoint LastRoom = FIntPoint(-1, -1);
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> RoomSet;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Coffer;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> CofferLid;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> CofferGlints;
    double CofferAt = -10;
    float InspectCoffer = 0;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> DoorLeft;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> DoorRight;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Skull;
    double DungeonsOnEntry = 0;
    UPROPERTY() TObjectPtr<UPointLightComponent> RoomLamp;
    int32 RoomStyle = INDEX_NONE;
    double RoomChanged = -10;
    float GateHeight = 0, PreviousHeight = 0;
    void DressChamber(FIntPoint Here, bool Entering, bool Animate);
    void ChamberPose(bool Inside, float Door);
    bool IsGateChained() const;
    static constexpr float ContactTime = Rowan::Contact;
    static constexpr float Recovery = .77f, LongestRoute = 1.031f;
    float ArrivalDuration = 1.096f, ApproachStride = 182.f;
    Rowan::Crossing WalkPath;
    bool OnLocation = false, WaitingRoom = false, AtRoster = false;
    // A run through cleared squares uses a single unbroken walk.
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> AisleStone;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> AisleMist;
    UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> AisleLights;
    double AisleStart = -1, AisleEnd = -1, AisleSteps = 0;
    bool InAisle() const { return AisleStart >= 0; }
    FVector AislePosition() const;
    void AisleView(bool Active);
    float WorldFade = 0;
    void WalkRig();
    double TravelStart = -10, RoomStart = -10;
    float TravelDuration = 1, Travel = 1;
    int Visit = 0;
    FString Destination, Departed, RegionLabel, DepartedLabel;
    void TravelPose();
    Bestiary::Form Shape;
    double BeastPhase = 0;
    double EnemyMark = 162, EnemyFront = 100, GuardZ = 98;
    FVector BootMark[2] = {};
    double BootAt[2] = {};
    void Footfalls(double Walk, const FQuat &Hips, const Rowan::Weight &Action,
                   const class UHeroMotion *Playback, struct FHeroIK &Goals);
    // The walk itself. See Paces.cpp.
    Gait::Body WalkBuild;
    Gait::Walker Walker;
    FVector2D AnkleHome[2]; // Where each ankle stands below the body, for a leap.
    Gait::Pose Paces;
    double PacedAt = 0;
    int PacedCut = -1;
    struct FBootShape
    {
        TArray<FVector> At, Out;
        double Bend = 0;
        void Reset() { At.Reset(); Out.Reset(); Bend = 0; }
    };
    FBootShape BootShape[2];
    void Measure(const Meadow::Outfit &Gear);
    void Whereabouts(FVector &Travelled, FQuat &Facing) const;
    bool Pacing() const;
    double PaceHero(double Cycles, double Walk, double Bear);
    Gait::Trail Bore; // Which leg has carried lately, for the parts that follow later.
    FVector HandsLate = FVector::ZeroVector;
    void StandStill(const FVector Ankles[2], const double Yaws[2]);
    void PlantedBoot(bool Lead, FVector &Ankle, FQuat &Turn) const;
    void BendBoot(bool Lead, double Bend);
    FVector Hanging(bool Lead, const Gait::Limb &Arm, const FQuat &Chest, double &Slant, double Clear = 0) const;
    bool AnimatedReview = false, Studying = false, Forms = false;
    Rowan::StrikePoint BladeTrace, MonsterTrace;
    Rowan::Sequence FootworkSequence;
    Rowan::Phrase Gesture;
    Rowan::GreatswordAim GreatAim;
    TOptional<Meadow::Reaching> LedHands; // Hands that a study leads. Nothing in the game does.
    Rowan::Watch Attention;
    FString Sequence;
    FString PolePhase;
    bool SpellInFlight = false;
    QuestCombat::LineCues LineSounds;
    double PoleStart = -1;
    float PhaseDuration = 1;
    // A quick bite can arrive while the player's hands are still full.
    // Hold only the picture of that reel until the pole is in hand.
    TArray<QuestCombat::Reel> Reels;
    Trials::View InterruptedPier;
    bool KeepHandle = false;
    bool KeptPail = false; // This return began at the lift. Neither hand took the rod.
    TArray<QuestCombat::Catch> Landings;
    double PoleReady = 0., LandingRate = 1.;
    bool SwiftAngler = false;
    double CatchAge() const
    {
        return Landings.IsEmpty() ? Meadow::Angling::FinishTime : (PresentTime - Landings.Last().At) * LandingRate;
    }
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> CatchPart;
    UPROPERTY() TObjectPtr<class UNiagaraComponent> FishingSpray[2];
    void SampleSpray(const Meadow::Angling::Spray (&Cues)[2]);
    int64 ShoreFrame = -1;
    double LastStep = 0, LastRealtime = 0;
    void SetLocation(bool Roster, const Trials::View &Fish, const Trials::View &Maze);
    TOptional<Meadow::Outfit> Appearance;
    Anatomy::Bodice Bodice;
    // The meshes of both heroes stay loaded, so a preview changes at once.
    UPROPERTY() TArray<TObjectPtr<class USkeletalMesh>> HeroMeshes;
    const Meadow::Physique &Hero() const;
    Trials::View RosterPreview;
    UPROPERTY() TObjectPtr<class USkeletalMeshComponent> Mannequin;
    UPROPERTY() TObjectPtr<class USkeletalMeshComponent> HeroHead;
    void FitMannequin(const Meadow::Outfit &Gear);
    void FinishMannequin(const struct FHeroIK &Goals);
#if !UE_BUILD_SHIPPING
    FTransform VisibleSupportGrip() const;
#endif
    void Dress();
    Meadow::Outfit Loadout() const;
    void Wear(const Meadow::Outfit &Gear);
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Headgear;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Body;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Sword;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Scarf;
    Meadow::Cloak Cape;
    TSharedPtr<Meadow::Tunic> Skirt;
    Meadow::ArmHarness SwordSide, GuardSide; // Both arms, and the armor strapped to them.
    Meadow::ArmHarness::Hands Palms; // Where the wrists are. Sculpted hands set it as their fingers move.
    void DrapeCloak(const Cloth::Sling &Strap = Cloth::Sling());
    UPROPERTY() TObjectPtr<class UPoseableMeshComponent> HeroRig;
    UPROPERTY() TObjectPtr<class USkeletalMeshComponent> BeastRig;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> EnemyShade;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> FallenShade;
    UPROPERTY() TObjectPtr<class UNiagaraComponent> Embers;
    void SampleEmbers(bool Disperse, float Age);
    // The last guardian of a zone, and the first steps in a new land. See Arrivals.cpp.
    Arrival::Watch GateGuard;
    Arrival::Landfall Shore;
    Arrival::Weather GuardianDust;
    double GuardianClock = 0., GuardianHurry = -10.;
    double Gusts = 0.; // How far the wind in the leaves has run ahead.
    bool RoadLent = false; // An arrival has the camera or the light of the road.
    QuestAssets::TRequest<USkeletalMesh> GuardianRequest, EncounterRequest, StormRequest;
    UPROPERTY() TObjectPtr<class UNiagaraComponent> EarthStirs[Arrival::Weather::Room];
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> EarthSmoke;
    void AwaitGuardian();
    void GuardianSteps(bool Shown);
    void DrawGuardian();
    void HoldNews();
    bool EntersNewLand(FIntVector Scene) const;
    bool NamesLand() const;
    void ReachLand(FIntVector Scene);
    void SetFoot(double Dt, bool Calm);
    void LendRoad(const Cinema::Lens &Seen, double Part);
    void PlayCue(const TArray<int16> &Samples, float Gain = 1.f, bool Welcome = false);
    void SampleEarth(FLinearColor Lit);
    void SampleStir(UNiagaraComponent *FX, const Arrival::Stir &Stir);
    // The pulse of a Power Core that has paid. See CorePulse.cpp.
    int CoreSeen = 0;
    double CoreDue = -1., CoreBeat = -10.;
    FLinearColor CoreTint = FLinearColor::White;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> CorePart;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> CoreCoat;
    UPROPERTY() TObjectPtr<UPointLightComponent> CoreLamp;
    UPROPERTY() TObjectPtr<class UNiagaraComponent> CoreMotes;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> CoreSmoke;
    void TickCores();
#if WITH_EDITOR
    bool CheckEarth();
#endif
    static constexpr float Dispersal = .65f;
    UPROPERTY() TObjectPtr<USkeletalMeshComponent> FallenRig;
    USkeletalMeshComponent *StrikeTarget() const;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Ashes;
    FTransform FallBase;
    FVector FallShade;
    double FallTime = -10;
    int32 LastEncounter = 0;
    bool Dispersing = false, Retreat = false;
    bool FacingBoss = false, LeftBoss = false;
    static constexpr double EnrageWarning = 10.;
    const TCHAR *BossCard() const;
    Bestiary::Form PastShape;
    Bestiary::Cue PastCue{}, LiveCue{};
    void RetireEnemy(bool Defeated);
    void FadeEnemy();
    QuestCombat::HealthBar EnemyBar;
    void UpdateEnemyBar();
    UPROPERTY() TObjectPtr<UMaterialInterface> ContactShade;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Sparks;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Spell;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> CounterSparks;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> EnemySkin;
    Trials::View ShownFrame, LastGameFrame, PlaceCard;
    Trials::View LensFrame;
    FName Doorway;
    Trials::C PassageHue = Trials::Sun;
    double PassageAt = -10;
    void PassagePose();
    void DrawPassage();
    TArray<QuestCombat::Impact> Blows;
    TArray<QuestCombat::Number> Numbers;
    TArray<QuestCombat::Notice> Messages;
    double SwingRate = 1, PresentTime = 0, NextCriticalAccent = 0;
    double BladeFree = 0, ClawsFree = 0, NextContact = 0;
    bool LegendaryNotice = false;
    QuestCombat::ENoticeExit NoticeExit = QuestCombat::ENoticeExit::None;
    bool ShowNotice() const;
    void CombatPose();
    void DrawInterface(bool &Unavailable);
    void DrawCommands(Trials::Board &B, const Trials::View &Book);
    void CharacterSheet(const Trials::View &Book);
    // This game's own menus. They never hold the clock or change a rule.
    FQuestMenu GameMenu;
    FQuestMenu::EPlace MenuPlace() const;
    void UseMenu(UQuestViewport &Keys);
    bool TakeKey(FString &KeyName);
    bool PauseBoard(TArray<FString> &Pending);
    void DrawMenu();
#if QUEST_DEBUG_MENU
    friend class FQuestDebug;
    FQuestDebug Tester;
    void DrawDebug();
    void LookClose();
    // Where every joint of the hero is, beside the pictures of a recorded scene.
    void NoteJoints();
    TObjectPtr<class ACameraActor> CloseCamera;
    TObjectPtr<UProceduralMeshComponent> MaterialSwatches;
    int SamplePage = -1;
    TObjectPtr<AActor> PlaceCamera;
    bool TakeDebug(const FString &KeyName);
#endif
    FQuestSession Run;
    Trials::Memory Challenge;
    Expedition::Scroll FeedMotion;
    bool Ready = false, Sheet = false, HiddenUI = false, Reviewing = false;
    // A session can last days. Keep absolute presentation times in double
    // until subtraction, even when the frame delta and short effects are floats.
    double Clock = 0;
    float HitTime = 100, HurtTime = 100, NoticeTime = 100;
    float SpawnTime = 0;
    double Strike = 0, Hurt = 0;
    int32 SheetPage = 0;
    // Journey is a local sheet like the other tabs. No Quest cursor moves.
    int32 JourneyNote = 0;
    FString JourneyGoal;
    FQuestStepCue QuestCue;
    FQuestInterfaceCue InterfaceCue;
    bool Critical = false;
    FString Model, Notice;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Sheen;
    TArray<QuestCombat::EdgeFrame> EdgeHistory;
    void EdgeLight(bool Visible);
    UPROPERTY() TObjectPtr<class UNiagaraComponent> CinderTrail;
    UPROPERTY() TObjectPtr<class UNiagaraComponent> CinderPlumes;
    UPROPERTY() TObjectPtr<class UNiagaraComponent> PrismTrail;
    UPROPERTY() TObjectPtr<class UNiagaraComponent> WindTrail;
    UPROPERTY() TObjectPtr<class UNiagaraComponent> LightningTrail;
    UPROPERTY() TObjectPtr<class UNiagaraComponent> OriginTrail;
    UPROPERTY() TObjectPtr<class UNiagaraComponent> Strands;
    void SpellEffects(bool Present);
    void CastSpell(Meadow::Mesh &Ray, FVector Mouth);
    UPROPERTY() TObjectPtr<class UNiagaraComponent> Chips;
    UPROPERTY() TObjectPtr<class UNiagaraComponent> CounterChips;
    bool PrepareImpacts();
#if WITH_EDITOR
    bool CheckEmbers();
    bool CheckPollen();
    bool CheckDrift();
    bool CheckCrystals();
    bool CheckFlock();
    bool CheckShoreLights();
    bool CheckVents();
    bool CheckDeepAir();
    bool CheckDeepEvents();
    bool CheckDeepBreak();
    bool CheckDeepGateway();
    bool CheckGale();
    bool CheckSpray();
#endif
    void StrikeSparks(double Age, bool Player);
    void ReceiveStep(int OldLevel);
    void ForgetExchange();
    void FinishLiveStep(int OldLevel);
    QuestAudio::FScore GameplayScore() const;
    void Pose();
    void Review();
    bool StreamingReview() const;
#if !WITH_EDITOR
    TSharedPtr<FJsonObject> PackageReport, PackageScenes;
    double PackageAt = 0;
    int PackageStep = 0, PackageFrame = 0, PackageScene = 0;
    void CheckPackage(UQuestViewport &Keys);
#endif
#if !UE_BUILD_SHIPPING
    void ReviewControls();
    void TraceJourney(int Frame);
    void TraceStrike(const FString &Name, int Frame);
    void StudyArms(const FString &Shot, int Frame);
    void TraceArms(const FString &Shot, int Frame);
    FString ProbeMode;
    double ProbeTime = 0, ProbeMax = 0, ProbeBegin = 0, ProbeLast = 0;
    int ProbeStep = 0, ProbeCount = 0, ProbeCursor = 0, ProbeAttempts = 0, ProbeFrames = 0;
    TSet<FString> ProbeSeen;
    FString ProbeTarget;
    TArray<double> Timing;
    bool StartProbe();
    int32 GearSections() const;
    void MeasureFrameTimes();
    void Probe();
    TSharedPtr<struct FQuestTrialTour> TrialTour;
    TSharedPtr<struct FQuestFilm> ProbeFilm;
    Trials::View ProbeClaim;
    double ProbeClaimAt = -1.;
    void ProbeTrials(UQuestViewport &Keys, double Time);
#endif
};

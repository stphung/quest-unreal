#include "GameplayAudio.h"
#include "Preferences.h"
#include "AudioDevice.h"
#include "AudioModulationStatics.h"
#include "Components/AudioComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/PackageName.h"
#include "Sound/SoundConcurrency.h"
#include "Sound/SoundWave.h"
#include "SoundControlBus.h"
#include "SoundModulationParameter.h"

namespace
{
enum EFamily { Foot, Weapon, Hit, Danger, Reward, Prompt, Interface, Board, Water, Recovery, LevelUp, Count };
struct FLimit { int Voices; float Interval; };
constexpr FLimit Limits[Count] = {{2,.13f}, {2,.055f}, {4,.025f}, {3,0.f}, {2,.22f},
                                  {2,.06f}, {2,.045f}, {2,.06f}, {2,.09f}, {1,4.f}, {1,4.f}};
struct FCue
{
    FName Name;
    EFamily Family;
    float Level;
    float Variation = 0.f;
};
const FCue Cues[] = {
    {TEXT("Swing"), Weapon, .44f, .07f}, {TEXT("Plate"), Hit, .65f, .055f},
    {TEXT("Hide"), Hit, .62f, .06f}, {TEXT("Critical"), Hit, .78f, .03f},
    {TEXT("Block"), Hit, .62f, .05f}, {TEXT("Spell"), Weapon, .54f, .05f},
    {TEXT("Hurt"), Danger, .72f, .04f}, {TEXT("Dodge"), Weapon, .43f, .04f},
    {TEXT("Growl"), Weapon, .45f, .08f}, {TEXT("Heal"), Recovery, .27f},
    {TEXT("Loot"), Reward, .35f, .05f}, {TEXT("Rare"), Prompt, .57f},
    {TEXT("Level"), LevelUp, .48f}, {TEXT("Retreat"), Danger, .65f},
    {TEXT("Victory"), Prompt, .63f}, {TEXT("Cast"), Water, .48f},
    {TEXT("Bite"), Danger, .78f}, {TEXT("Catch"), Water, .64f, .045f},
    {TEXT("StepGrass"), Foot, .28f, .10f}, {TEXT("StepStone"), Foot, .25f, .09f},
    {TEXT("StepWood"), Foot, .27f, .08f}, {TEXT("Dungeon"), Reward, .5f},
    {TEXT("Milestone"), Prompt, .62f}, {TEXT("UiMove"), Interface, .25f},
    {TEXT("UiAccept"), Interface, .45f}, {TEXT("UiBack"), Interface, .39f},
    {TEXT("UiWarn"), Danger, .67f}, {TEXT("BoardMove"), Board, .54f, .025f},
};

bool AboveField(const FCue &Cue)
{
    // A fight can finish behind a board. Keep its victory and retreat
    // separate from the result that the player is actually looking at.
    return Cue.Family == Interface || Cue.Family == Board ||
           Cue.Name == FName(TEXT("UiWarn")) || Cue.Name == FName(TEXT("Milestone"));
}

FSoftObjectPath PathFor(FName SoundName)
{
    static const bool Light = FParse::Param(FCommandLine::Get(), TEXT("QuestLightBlade"));
    FString Name = SoundName.ToString();
    if (Light && (SoundName == FName(TEXT("Swing")) || SoundName == FName(TEXT("Hide")) || SoundName == FName(TEXT("Plate"))))
        Name += TEXT("Light");
    return FSoftObjectPath(FString::Printf(TEXT("/Game/QuestAudio/%s.%s"), *Name, *Name));
}

bool Tracing()
{
    static const bool Trace = FParse::Param(FCommandLine::Get(), TEXT("QuestAudioTrace"));
    return Trace;
}
}

bool QuestAudio::Enabled(UWorld *World)
{
    return World && World->GetSubsystem<UQuestGameplayAudio>();
}

void QuestAudio::Cue(UWorld *World, FName SoundName)
{
    if (auto *Audio = World ? World->GetSubsystem<UQuestGameplayAudio>() : nullptr)
        Audio->Play(SoundName);
}

bool UQuestGameplayAudio::ShouldCreateSubsystem(UObject *Outer) const
{
    // The private sound library is intentionally absent from packaged builds.
#if WITH_EDITOR
    const UWorld *World = Cast<UWorld>(Outer);
    return Super::ShouldCreateSubsystem(Outer) && World && World->IsGameWorld() && FApp::CanEverRenderAudio() &&
           !FParse::Param(FCommandLine::Get(), TEXT("NoQuestAudio")) &&
           FPackageName::DoesPackageExist(TEXT("/Game/QuestAudio/UiMove"));
#else
    return false;
#endif
}

void UQuestGameplayAudio::OnWorldBeginPlay(UWorld &World)
{
    Super::OnWorldBeginPlay(World);
    // InitializeSubsystems runs before the world sets its playback flag
    // and registers the device. Wait for both before requesting any waves.
    auto Device = World.GetAudioDevice();
    if (!World.AllowAudioPlayback() || !Device)
        return;
    TArray<FSoftObjectPath> ShortSounds;
    for (const auto &Cue : Cues)
    {
        const auto Path = PathFor(Cue.Name);
        if (FPackageName::DoesPackageExist(Path.GetLongPackageName()))
            ShortSounds.Add(Path);
    }
    Effects = UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(ShortSounds));
    for (const auto &Limit : Limits)
    {
        auto *Group = NewObject<USoundConcurrency>(this);
        Group->Concurrency.MaxCount = Limit.Voices;
        Group->Concurrency.RetriggerTime = Limit.Interval;
        Group->Concurrency.ResolutionRule = EMaxConcurrentResolutionRule::StopOldest;
        Groups.Add(Group);
    }
    if (Device->IsModulationPluginEnabled())
    {
        auto *Volume = NewObject<USoundModulationParameterVolume>(this);
        MusicBus = UAudioModulationStatics::CreateBus(this, TEXT("QuestMusic"), Volume);
        EffectsBus = UAudioModulationStatics::CreateBus(this, TEXT("QuestEffects"), Volume);
    }
    UE_LOG(LogTemp, Display, TEXT("Quest gameplay audio ready (%s)"), MusicBus ? TEXT("control buses") : TEXT("component gain"));
}

void UQuestGameplayAudio::Mix()
{
    Voices.RemoveAllSwap([](const FVoice &Voice) { return !Voice.Component.IsValid() || !Voice.Component->IsPlaying(); });
    auto Update = [&](USoundControlBus *Bus, float &Last, float Level, bool IsMusic) {
        if (Last == Level)
            return;
        if (Bus)
            UAudioModulationStatics::SetGlobalBusMixValue(this, Bus, Level, Last < 0 || Level == 0 ? 0.f : .025f);
        else
            for (auto &Voice : Voices)
                if (Voice.IsMusic == IsMusic)
                    Voice.Component->SetVolumeMultiplier(Voice.Gain * Level);
        Last = Level;
        if (Tracing())
            UE_LOG(LogTemp, Display, TEXT("Quest mix %s %.4f"), IsMusic ? TEXT("Music") : TEXT("Effects"), Level);
    };
    Update(MusicBus, LastMusic, QuestPreferences::Volume(QuestPreferences::ESound::Music), true);
    Update(EffectsBus, LastEffects, QuestPreferences::Volume(QuestPreferences::ESound::Effects), false);
}

UAudioComponent *UQuestGameplayAudio::Make(USoundWave *Wave, bool IsMusic, float Gain, float Pitch, USoundConcurrency *Group)
{
    auto *Bus = IsMusic ? MusicBus.Get() : EffectsBus.Get();
    const float Level = Bus ? 1.f : (IsMusic ? LastMusic : LastEffects);
    auto *Sound = UGameplayStatics::CreateSound2D(this, Wave, Gain * Level, Pitch, 0.f, Group);
    if (Sound)
    {
        if (Bus)
            Sound->SetModulationRouting({Bus}, EModulationDestination::Volume, EModulationRouting::Override);
        Voices.Add({Sound, Gain, IsMusic});
    }
    return Sound;
}

void UQuestGameplayAudio::Play(FName SoundName)
{
    if (InScene || !Effects || !Effects->HasLoadCompleted())
        return;
    for (const auto &Cue : Cues)
    {
        if (Cue.Name != SoundName)
            continue;
        if (HiddenField && !AboveField(Cue))
            return;
        auto *Wave = Cast<USoundWave>(PathFor(SoundName).ResolveObject());
        if (!Wave)
            return;
        Mix();
        const float Pitch = 1.f + Variation.FRandRange(-Cue.Variation, Cue.Variation);
        if (auto *Sound = Make(Wave, false, Cue.Level, Pitch, Groups[Cue.Family]))
        {
            Sound->Play();
            if (Tracing())
                UE_LOG(LogTemp, Display, TEXT("Quest cue %s"), *SoundName.ToString());
        }
        return;
    }
}

void UQuestGameplayAudio::Arrival(USoundWave *Wave, float Gain, bool Welcome)
{
    if (InScene)
        return;
    Mix();
    if (auto *Sound = Make(Wave, false, Gain, 1.f))
    {
        if (Welcome)
        {
            if (auto *Previous = WelcomeVoice.Get())
                Previous->FadeOut(.08f, 0.f);
            WelcomeVoice = Sound;
        }
        Sound->Play();
        // Procedural road cues can stay alive waiting for more PCM. Their
        // complete buffer is known, so let the score resume at the real end.
        Sound->StopDelayed(Wave->Duration);
    }
}

bool QuestAudio::FBedState::Select(FName Name)
{
    if (Wanted == Name)
        return false;
    Wanted = Name;
    RestUntil = 0.;
    return true;
}

QuestAudio::FBedState::EAction QuestAudio::FBedState::Next(ELoad Load, bool Running, bool Music, double Now)
{
    if (Wanted.IsNone() || Load == ELoad::Missing)
    {
        if (Playing.IsNone())
            return EAction::Wait;
        Playing = NAME_None;
        return EAction::Retire;
    }
    // An early reversal can keep the old voice, even before the replacement
    // handle for that name becomes ready.
    if (Playing == Wanted)
    {
        if (Running)
            return EAction::Adjust;
        Playing = NAME_None;
        RestUntil = Now + (Music ? 18. : .25);
    }
    return Load == ELoad::Complete && Now >= RestUntil ? EAction::Start : EAction::Wait;
}

void UQuestGameplayAudio::Follow(FLayer &Layer, FName Name, float Gain, float Pitch)
{
    using ELoad = QuestAudio::FBedState::ELoad;
    using EAction = QuestAudio::FBedState::EAction;
    const bool IsMusic = &Layer == &Music;
    const float Fade = IsMusic ? 1.6f : .85f;
    auto &State = Layer.State;
    auto *Voice = Layer.Voice.Get();
    auto Retire = [&]() {
        if (Voice)
            Voice->FadeOut(Name.IsNone() ? .15f : Fade, 0.f);
        Layer.Voice.Reset();
    };
    // Poll only the latest handle. No completion callback can revive the
    // discarded destination after a reversal or cinematic handoff.
    if (State.Select(Name))
    {
        if (Layer.Request)
            Layer.Request->CancelHandle();
        Layer.Request.Reset();
        if (!Name.IsNone())
        {
            const auto Path = PathFor(Name);
            if (FPackageName::DoesPackageExist(Path.GetLongPackageName()))
                Layer.Request = UAssetManager::GetStreamableManager().RequestAsyncLoad(Path);
            if (!Layer.Request)
                UE_LOG(LogTemp, Warning, TEXT("Quest audio missing %s"), *Name.ToString());
        }
    }
    const double Now = GetWorld()->GetRealTimeSeconds();
    const ELoad Load = !Layer.Request || Layer.Request->WasCanceled() ? ELoad::Missing
                      : Layer.Request->HasLoadCompleted() ? ELoad::Complete : ELoad::Pending;
    switch (State.Next(Load, Voice && Voice->IsPlaying(), IsMusic, Now))
    {
    case EAction::Wait:
        return;
    case EAction::Retire:
        Retire();
        return;
    case EAction::Adjust:
        if (Pitch != Layer.Pitch)
            Voice->SetPitchMultiplier(Pitch);
        if (Gain != Layer.Gain)
            Voice->AdjustVolume(.45f, Gain);
        Layer.Gain = Gain;
        Layer.Pitch = Pitch;
        return;
    case EAction::Start:
        break;
    }
    auto *Wave = Cast<USoundWave>(Layer.Request->GetLoadedAsset());
    if (!Wave)
    {
        Retire();
        State.Playing = NAME_None;
        Layer.Request.Reset();
        UE_LOG(LogTemp, Warning, TEXT("Quest audio failed to load %s"), *Name.ToString());
        return;
    }
    if (auto *Sound = Make(Wave, IsMusic, 1.f, Pitch))
    {
        Retire();
        Layer.Voice = Sound;
        State.Playing = Name;
        Layer.Gain = Gain;
        Layer.Pitch = Pitch;
        Sound->FadeIn(Fade, Gain);
        if (Tracing())
            UE_LOG(LogTemp, Display, TEXT("Quest bed %s %.2f %.2f"), *Name.ToString(), Gain, Pitch);
    }
    else
        State.RestUntil = Now + 1.;
}

void UQuestGameplayAudio::Present(const QuestAudio::FScore &Score, bool Covered)
{
    if (!Effects)
        return;
    HiddenField = Covered;
    Mix();
    if (InScene != Score.Cinematic)
    {
        InScene = Score.Cinematic;
        if (InScene)
            Silence();
        if (Tracing())
            UE_LOG(LogTemp, Display, TEXT("Quest cinematic handoff %d"), InScene);
    }
    if (InScene)
        return;
    const bool Welcome = WelcomeVoice.IsValid() && WelcomeVoice->IsPlaying();
    Follow(Music, Welcome ? NAME_None : Score.Music, Score.MusicGain, Score.MusicPitch);
    Follow(Ambience, Welcome ? NAME_None : Score.Ambience, Score.AmbienceGain, Score.AmbiencePitch);
}

void UQuestGameplayAudio::Silence()
{
    for (auto *Layer : {&Music, &Ambience})
    {
        if (Layer->Request)
            Layer->Request->CancelHandle();
        *Layer = {};
    }
    // This includes fading components from a previous crossing, never Films.
    for (const auto &Voice : Voices)
        if (auto *Sound = Voice.Component.Get())
            Sound->Stop();
    Voices.Reset();
    WelcomeVoice.Reset();
}

void UQuestGameplayAudio::Deinitialize()
{
    Silence();
    if (Effects)
        Effects->CancelHandle();
    Effects.Reset();
    for (auto *Bus : {MusicBus.Get(), EffectsBus.Get()})
        if (Bus)
            UAudioModulationStatics::ClearGlobalBusMixValue(this, Bus, 0.f);
    Super::Deinitialize();
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestMixTest, "Quest.Audio.Mix",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FQuestMixTest::RunTest(const FString &Parameters)
{
    TSet<FName> Seen;
    const bool Installed = FPackageName::DoesPackageExist(TEXT("/Game/QuestAudio/UiMove"));
    for (const auto &Cue : Cues)
    {
        TestFalse(TEXT("One treatment per signal"), Seen.Contains(Cue.Name));
        Seen.Add(Cue.Name);
        TestTrue(TEXT("Cue has headroom"), Cue.Level > 0.f && Cue.Level < 1.f);
        if (Installed)
            TestTrue(*Cue.Name.ToString(), FPackageName::DoesPackageExist(PathFor(Cue.Name).GetLongPackageName()));
        if (Cue.Name == FName(TEXT("Bite")) || Cue.Name == FName(TEXT("UiWarn")))
            TestEqual(TEXT("Alerts do not contend with hits or loot"), int(Cue.Family), int(Danger));
        if (Cue.Name == FName(TEXT("Heal")))
            TestTrue(TEXT("Regeneration has room to decay and cannot suppress loot"),
                     Cue.Family == Recovery && Limits[Cue.Family].Interval >= 4.f);
        if (Cue.Name == FName(TEXT("Level")))
            TestTrue(TEXT("Group rapid level gains separately from achievements"),
                     Cue.Family == LevelUp && Limits[Cue.Family].Interval >= 4.f);
        if (Cue.Name == FName(TEXT("Victory")) || Cue.Name == FName(TEXT("Retreat")))
            TestFalse(TEXT("No background combat result over a board"), AboveField(Cue));
        if (Cue.Name == FName(TEXT("Milestone")))
            TestTrue(TEXT("Visible board result remains audible"), AboveField(Cue));
    }
    using FBed = QuestAudio::FBedState;
    using ELoad = FBed::ELoad;
    using EAction = FBed::EAction;
    FBed Bed;
    const FName Meadow(TEXT("Meadow")), Forest(TEXT("Forest"));
    TestTrue(TEXT("Request first destination"), Bed.Select(Meadow));
    TestTrue(TEXT("Start after load"), Bed.Next(ELoad::Complete, false, true, 1.) == EAction::Start);
    Bed.Playing = Meadow;
    TestTrue(TEXT("Request forest"), Bed.Select(Forest));
    TestTrue(TEXT("Keep the meadow while loading"), Bed.Next(ELoad::Pending, true, true, 2.) == EAction::Wait && Bed.Playing == Meadow);
    TestTrue(TEXT("Reverse before the forest arrives"), Bed.Select(Meadow));
    TestTrue(TEXT("Preserve the original phrase"), Bed.Next(ELoad::Pending, true, true, 3.) == EAction::Adjust);
    TestTrue(TEXT("No duplicate start"), Bed.Next(ELoad::Complete, true, true, 4.) == EAction::Adjust);
    TestTrue(TEXT("Natural ending"), Bed.Next(ELoad::Complete, false, true, 5.) == EAction::Wait);
    TestFalse(TEXT("Repeating the same frame never reloads"), Bed.Select(Meadow));
    TestTrue(TEXT("A quiet interval after the music"), Bed.Next(ELoad::Complete, false, true, 22.99) == EAction::Wait);
    TestTrue(TEXT("Resume after eighteen seconds"), Bed.Next(ELoad::Complete, false, true, 23.) == EAction::Start);
    Bed.Playing = Meadow;
    Bed.Select(Forest);
    TestTrue(TEXT("A missing destination retires the previous one"), Bed.Next(ELoad::Missing, true, true, 24.) == EAction::Retire);
    TestFalse(TEXT("No per-frame request for a missing asset"), Bed.Select(Forest));
    Bed.Select(Meadow);
    TestTrue(TEXT("A pending request yields on handoff"), Bed.Select(NAME_None));
    TestTrue(TEXT("No late start under the scene"), Bed.Next(ELoad::Complete, false, true, 25.) == EAction::Wait);
    Bed = {};
    Bed.Select(TEXT("Stream"));
    Bed.Playing = Bed.Wanted;
    TestTrue(TEXT("Short ambience gap"), Bed.Next(ELoad::Complete, false, false, 30.) == EAction::Wait &&
                                       Bed.Next(ELoad::Complete, false, false, 30.25) == EAction::Start);
    Bed.Playing = Bed.Wanted;
    Bed.Next(ELoad::Complete, false, false, 31.);
    Bed.Select(TEXT("Wind"));
    TestTrue(TEXT("New destination cancels the rest"), Bed.Next(ELoad::Complete, false, false, 31.1) == EAction::Start);
    return true;
}
#endif

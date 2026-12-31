#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayAssets.h"
#include "GameplayScore.h"
#include "GameplayAudio.generated.h"

class UAudioComponent;
class USoundWave;
class USoundControlBus;
class USoundConcurrency;

namespace QuestAudio
{
bool Enabled(UWorld *World);
void Cue(UWorld *World, FName SoundName);

// Kept apart from the streaming handle and component so the same decisions
// can run in a silent automation session.
struct FBedState
{
    FName Wanted, Playing;
    double RestUntil = 0.;
    bool Select(FName Name);
    using ELoad = QuestAssets::EState;
    enum class EAction { Wait, Retire, Adjust, Start };
    EAction Next(ELoad Load, bool Running, bool Music, double Now);
};
}

// One listener per game world. A pending request only becomes audible if the
// picture still wants it. Short cues never queue behind a streaming request.
UCLASS()
class UQuestGameplayAudio final : public UWorldSubsystem
{
    GENERATED_BODY()
  public:
    bool ShouldCreateSubsystem(UObject *Outer) const override;
    void OnWorldBeginPlay(UWorld &World) override;
    void Deinitialize() override;
    void Present(const QuestAudio::FScore &Score, bool Covered);
    bool EffectsPending() const { return Effects.State() == QuestAssets::EState::Pending; }
    void Play(FName SoundName);
    void Arrival(USoundWave *Wave, float Gain, bool Welcome);
    void Silence();

  private:
    struct FLayer
    {
        QuestAudio::FBedState State;
        QuestAssets::TRequest<USoundWave> Request;
        TWeakObjectPtr<UAudioComponent> Voice;
        float Gain = 0.f, Pitch = 1.f;
    };
    FLayer Music, Ambience;
    struct FVoice
    {
        TWeakObjectPtr<UAudioComponent> Component;
        float Gain;
        bool IsMusic;
    };
    TArray<FVoice> Voices;
    FRandomStream Variation{917};
    TWeakObjectPtr<UAudioComponent> WelcomeVoice;
    QuestAssets::TRequest<USoundWave> Effects;
    UPROPERTY() TArray<TObjectPtr<USoundConcurrency>> Groups;
    UPROPERTY() TObjectPtr<USoundControlBus> MusicBus;
    UPROPERTY() TObjectPtr<USoundControlBus> EffectsBus;
    float LastMusic = -1.f, LastEffects = -1.f;
    bool InScene = false, HiddenField = true;
    void Mix();
    void Follow(FLayer &Layer, FName Name, float Gain, float Pitch);
    UAudioComponent *Make(USoundWave *Wave, bool IsMusic, float Gain, float Pitch, USoundConcurrency *Group = nullptr);
};

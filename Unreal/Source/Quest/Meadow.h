#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "QuestSession.h"
#include "Meadow.generated.h"

UCLASS()
class AMeadowGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AMeadowGameMode();
};

UCLASS()
class AMeadowHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void DrawHUD() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    int32 ReviewFrame = 0;
    UPROPERTY() TObjectPtr<AActor> Stage;
    UPROPERTY() TObjectPtr<class UFont> Typeface;
    UPROPERTY() TObjectPtr<UMaterialInterface> Surface;
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> Motes;
    UProceduralMeshComponent* MakePart(bool Shadow = true);
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Body;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Sword;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Scarf;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Enemy;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Sparks;
    FQuestSession Run;
    bool Ready = false, Paused = false, Sheet = false, HiddenUI = false, Reviewing = false;
    float Clock = 0, HitTime = 100, HurtTime = 100, RewardTime = 100, NoticeTime = 100;
    float Accumulator = 0, SpawnTime = 0;
    int Strike = 0, Hurt = 0, Award = 0;
    bool Critical = false;
    FString Model, Notice;
    void Advance();
    void Pose();
    void Review();
};

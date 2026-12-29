#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SceneStage.generated.h"

// What a Level Sequence may move in a scene: the camera, the hero's
// performance and the light. The numbers are those of Cinema::Shot, so that
// the hero is still posed by the game with their own body and gear.
UCLASS(NotPlaceable, Transient)
class AQuestSceneStage : public AActor
{
    GENERATED_BODY()

  public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Interp, Category = "Camera") FVector Eye = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Interp, Category = "Camera") FVector Target = FVector::ForwardVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Interp, Category = "Camera") double View = 36.;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Interp, Category = "Camera") double Focus = 0.;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Interp, Category = "Camera") double Stop = 2.8;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Interp, Category = "Camera") double Dark = 0.;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Interp, Category = "Hero") FVector Feet = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Interp, Category = "Hero") FVector Palm = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Interp, Category = "Hero") double Heading = 0.;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Interp, Category = "Hero") double Walk = 0.;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Interp, Category = "Hero") double Steps = 0.;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Interp, Category = "Hero") double Stow = 0.;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Interp, Category = "Hero") double Look = 0.;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Interp, Category = "Hero") double Nod = 0.;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Interp, Category = "Hero") double Lean = 0.;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Interp, Category = "Hero") double Gather = 0.;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Interp, Category = "Hero") double Reach = 0.;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Interp, Category = "Light") double Sun = 5.6;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Interp, Category = "Light") double SunYaw = 108.;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Interp, Category = "Light") double SunPitch = -22.;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Interp, Category = "Light") double Sky = .7;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Interp, Category = "Light") double Face = 2.;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Interp, Category = "Light") double Rim = 4.;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Interp, Category = "Light") double Bloom = .3;
};

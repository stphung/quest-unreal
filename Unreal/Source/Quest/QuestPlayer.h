#pragma once

#include "CoreMinimal.h"
#include "Controls.h"
#include "GameFramework/PlayerController.h"
#include "InputModifiers.h"
#include "InputTriggers.h"
#include "QuestPlayer.generated.h"

class UInputMappingContext;

// The selected heading survives diagonal drift until the stick returns to rest.
UCLASS()
class UQuestCardinal : public UInputModifier
{
    GENERATED_BODY()
    FInputDeviceId Device = INPUTDEVICEID_NONE;
    FVector2D Heading = FVector2D::ZeroVector;
    FInputActionValue ModifyRaw_Implementation(const UEnhancedPlayerInput *Player, FInputActionValue Value, float Delta) override;
};

// Pressed loses a release and second press in one frame. Pulse has only one
// interval and catches up after a stall. Move at most once per picture.
UCLASS()
class UQuestPress : public UInputTrigger
{
    GENERATED_BODY()
  public:
    UPROPERTY()
    FKey Key;
    ETriggerState UpdateState_Implementation(const UEnhancedPlayerInput *Player, FInputActionValue Value, float Delta) override;
  private:
    FInputDeviceId Device = INPUTDEVICEID_NONE;
    double Next = 0.;
};

UCLASS()
class AQuestPlayer : public APlayerController
{
    GENERATED_BODY()
  public:
    void SetupInputComponent() override;
    void EndPlay(const EEndPlayReason::Type Reason) override;
    void Feed(const FInputKeyEventArgs &Event);
    void Disconnect(FInputDeviceId Device);
    bool Repeats(FKey Key);
    void CancelNavigation();
    FInputDeviceId StickDevice() const;

  private:
    friend class UQuestCardinal;
    UPROPERTY(Transient)
    TObjectPtr<UInputMappingContext> Context;
    TMap<FKey, QuestControls::FSource> Sources;
    // Only sticks awaiting a physical release. A focus flush also reports
    // zero in Enhanced Input, but is not a sample from the controller.
    TMap<FInputDeviceId, FVector2D> UntilNeutral;
    void WaitForRest();
    uint64 LastMove = MAX_uint64;
    FKey Held;
    FString Heading;
    void Act(const FInputActionValue &Value, FKey Key, FString Direction);
};

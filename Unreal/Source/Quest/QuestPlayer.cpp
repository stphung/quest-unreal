#include "QuestPlayer.h"
#include "Meadow.h"
#include "Preferences.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "Engine/LocalPlayer.h"
#include "GenericPlatform/InputDeviceRegistry.h"
#include "InputAction.h"
#include "InputMappingContext.h"

namespace
{
double Rest()
{
    return QuestPreferences::Value(QuestPreferences::Option::Stick) * .01;
}
}

FInputActionValue UQuestCardinal::ModifyRaw_Implementation(const UEnhancedPlayerInput *Player, FInputActionValue Value, float)
{
    const FVector2D Axis = Value.Get<FVector2D>();
    const double Strong = Axis.GetAbsMax(), Weak = FMath::Min(FMath::Abs(Axis.X), FMath::Abs(Axis.Y));
    auto *Owner = Player ? Player->GetTypedOuter<AQuestPlayer>() : nullptr;
    if (Owner && Device != Owner->StickDevice())
    {
        Device = Owner->StickDevice();
        Heading = FVector2D::ZeroVector;
    }
    if (Strong < Rest() || (Owner && Owner->UntilNeutral.Contains(Device)))
    {
        if (Owner && Owner->Held == EKeys::Gamepad_Left2D)
            Owner->Held = EKeys::Invalid;
        Heading = FVector2D::ZeroVector;
    }
    else if (Strong >= FMath::Min(Rest() + .2, .9) && Strong > Weak * 1.25)
        Heading = FMath::Abs(Axis.X) > FMath::Abs(Axis.Y) ? FVector2D(FMath::Sign(Axis.X), 0)
                                                           : FVector2D(0, FMath::Sign(Axis.Y));
    return Heading;
}

ETriggerState UQuestPress::UpdateState_Implementation(const UEnhancedPlayerInput *Player, FInputActionValue Value, float)
{
    if (!Player || !IsActuated(Value))
        return ETriggerState::None;
    auto *Owner = Player->GetTypedOuter<AQuestPlayer>();
    bool Pressed = false;
    if (Key == EKeys::Gamepad_Left2D && Owner)
    {
        Pressed = Device != Owner->StickDevice() || Value.Get<FVector2D>() != LastValue.Get<FVector2D>();
        Device = Owner->StickDevice();
    }
    else if (const FKeyState *State = Player->GetKeyState(Key); State && Player->WasJustPressed(Key))
    {
        // Use Unreal's ordered edges. A repeated press without an intervening
        // release must not confirm a prompt that just opened.
        Pressed = !State->bDownPrevious || (Player->WasJustReleased(Key) &&
            State->EventCounts[IE_Released][0] < State->EventCounts[IE_Pressed].Last());
    }
    const double Now = FPlatformTime::Seconds();
    if (Pressed)
    {
        Next = Now + .36;
        return ETriggerState::Triggered;
    }
    if (Owner && Owner->Repeats(Key) && Now >= Next)
    {
        Next = Now + .10;
        return ETriggerState::Triggered;
    }
    return ETriggerState::Ongoing;
}

void AQuestPlayer::SetupInputComponent()
{
    Super::SetupInputComponent();
    auto *Input = CastChecked<UEnhancedInputComponent>(InputComponent);
    auto *Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
    if (!Subsystem || Context)
        return;
    Context = NewObject<UInputMappingContext>(this);
    auto Map = [&](FKey Key, FString Direction = {}) {
        auto *Action = NewObject<UInputAction>(Context, Key.GetFName());
        if (Key == EKeys::Gamepad_Left2D)
        {
            Action->ValueType = EInputActionValueType::Axis2D;
            Action->Modifiers.Add(NewObject<UQuestCardinal>(Action));
        }
        auto *Trigger = NewObject<UQuestPress>(Action);
        Trigger->Key = Key;
        Action->Triggers.Add(Trigger);
        Context->MapKey(Action, Key);
        Input->BindAction(Action, ETriggerEvent::Triggered, this, &AQuestPlayer::Act, Key, Direction);
    };
    Map(EKeys::Gamepad_DPad_Up, TEXT("Up"));
    Map(EKeys::Gamepad_DPad_Down, TEXT("Down"));
    Map(EKeys::Gamepad_DPad_Left, TEXT("Left"));
    Map(EKeys::Gamepad_DPad_Right, TEXT("Right"));
    Map(EKeys::Gamepad_Left2D);
    for (FKey Key : {EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Right,
                     EKeys::Gamepad_FaceButton_Left, EKeys::Gamepad_FaceButton_Top,
                     EKeys::Gamepad_LeftShoulder, EKeys::Gamepad_RightShoulder,
                     EKeys::Gamepad_LeftTrigger, EKeys::Gamepad_RightTrigger,
                     EKeys::Gamepad_Special_Left, EKeys::Gamepad_Special_Right,
                     EKeys::Gamepad_LeftThumbstick, EKeys::Gamepad_RightThumbstick})
        Map(Key);
    Subsystem->AddMappingContext(Context, 0);
    if (auto *Keys = Cast<UQuestViewport>(GetWorld()->GetGameViewport()))
        Keys->Screen.OnCancelNavigation.BindUObject(this, &AQuestPlayer::CancelNavigation);
}

void AQuestPlayer::EndPlay(const EEndPlayReason::Type Reason)
{
    if (auto *Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()); Subsystem && Context)
        Subsystem->RemoveMappingContext(Context);
    Super::EndPlay(Reason);
}

// This single-player viewport accepts more than one physical device. Capture
// its descriptor before the player stack combines the axes or consumes the tap.
void AQuestPlayer::Feed(const FInputKeyEventArgs &Event)
{
    if (Event.Event == IE_Repeat)
        return;
    const bool Stick = Event.Key == EKeys::Gamepad_LeftX || Event.Key == EKeys::Gamepad_LeftY;
    const FKey Key = Stick ? EKeys::Gamepad_Left2D : Event.Key;
    // Ignore the synthetic stick buttons and unmapped axes.
    if (!Context || !Context->GetMappings().ContainsByPredicate([Key](const auto &Mapping) { return Mapping.Key == Key; }))
        return;
    auto &From = Sources.FindOrAdd(Key);
    if (Stick)
    {
        if (auto *Waiting = UntilNeutral.Find(Event.InputDevice))
        {
            (Event.Key == EKeys::Gamepad_LeftX ? Waiting->X : Waiting->Y) = Event.AmountDepressed;
            if (Waiting->GetAbsMax() < Rest())
                UntilNeutral.Remove(Event.InputDevice);
            if (From.Device != Event.InputDevice)
                return;
        }
    }
    if (From.Device != Event.InputDevice)
    {
        if (Event.Event == IE_Released || (Stick && FMath::Abs(Event.AmountDepressed) < FMath::Min(Rest() + .2, .9)))
            return;
        if (Stick && Held == Key)
            CancelNavigation();
        const auto Hardware = FInputDeviceRegistry::FindDescriptor(Event.InputDevice);
        From = {Event.InputDevice, Hardware ? Hardware->InputDeviceName.ToString() + TEXT(" ") +
                                              Hardware->HardwareDeviceIdentifier.ToString() : FString()};
        // The player stack merges identical keys across controllers. There
        // is no second press edge while the first device is still down.
        if (!Stick && Event.Event == IE_Pressed && IsInputKeyDown(Key))
            if (auto *Keys = Cast<UQuestViewport>(GetWorld()->GetGameViewport()))
                Keys->Screen.WakePad(From);
        if (Stick)
        {
            // The paired axis retains its last unsampled component. Never
            // combine one controller's X with the other controller's Y.
            const auto Other = Event.Key == EKeys::Gamepad_LeftX ? EKeys::Gamepad_LeftY : EKeys::Gamepad_LeftX;
            InputKey(FInputKeyEventArgs(Event.Viewport, Event.InputDevice, Other, 0.f, 0.f, 1, FPlatformTime::Cycles64()));
        }
    }
    InputKey(Event);
}

void AQuestPlayer::Disconnect(FInputDeviceId Device)
{
    UntilNeutral.Remove(Device);
    for (auto It = Sources.CreateIterator(); It; ++It)
        if (It.Value().Device == Device)
        {
            // A disconnected controller cannot send its final releases.
            // Leave the other controller and keyboard alone.
            if (It.Key() == EKeys::Gamepad_Left2D)
            {
                for (FKey Axis : {EKeys::Gamepad_LeftX, EKeys::Gamepad_LeftY})
                    InputKey(FInputKeyEventArgs(nullptr, Device, Axis, 0.f, 0.f, 1, FPlatformTime::Cycles64()));
            }
            else if (IsInputKeyDown(It.Key()))
                InputKey(FInputKeyEventArgs(nullptr, Device, It.Key(), IE_Released, FPlatformTime::Cycles64()));
            It.RemoveCurrent();
        }
}

bool AQuestPlayer::Repeats(FKey Key)
{
    if (Key != Held)
        return false;
    auto *Keys = Cast<UQuestViewport>(GetWorld()->GetGameViewport());
    if (!Keys || !Keys->Screen.Controller() || !Keys->Screen.Holds(Heading))
    {
        CancelNavigation();
        return false;
    }
    return Keys->Commands.IsEmpty();
}

FInputDeviceId AQuestPlayer::StickDevice() const
{
    const auto *From = Sources.Find(EKeys::Gamepad_Left2D);
    return From ? From->Device : INPUTDEVICEID_NONE;
}

void AQuestPlayer::WaitForRest()
{
    const FVector2D Axis(PlayerInput->GetRawVectorKeyValue(EKeys::Gamepad_Left2D));
    if (StickDevice().IsValid() && Axis.GetAbsMax() >= Rest())
        UntilNeutral.Add(StickDevice(), Axis);
}

void AQuestPlayer::CancelNavigation()
{
    if (Held == EKeys::Gamepad_Left2D)
        WaitForRest();
    Held = EKeys::Invalid;
}

void AQuestPlayer::Act(const FInputActionValue &Value, FKey Key, FString Direction)
{
    auto *Keys = Cast<UQuestViewport>(GetWorld()->GetGameViewport());
    const auto *Source = Sources.Find(Key);
    if (!Keys || !Source)
        return;
    if (Key == EKeys::Gamepad_Left2D)
    {
        const auto Axis = Value.Get<FVector2D>();
        Direction = Axis.X ? (Axis.X < 0 ? TEXT("Left") : TEXT("Right")) : (Axis.Y < 0 ? TEXT("Down") : TEXT("Up"));
    }
    const int Before = Keys->Commands.Num();
    if (Keys->Screen.WakePad(*Source))
    {
        if (Key == EKeys::Gamepad_Left2D)
            WaitForRest();
        return;
    }
    if (!Direction.IsEmpty())
    {
        if (LastMove == GFrameCounter)
            return;
        LastMove = GFrameCounter;
    }
    if (Held != Key)
        CancelNavigation();
    Held = EKeys::Invalid;
    if (Keys->Screen.Accept(Key, Direction, Keys->Commands))
    {
        Held = Key;
        Heading = Direction;
    }
    Keys->Settle(Before);
}

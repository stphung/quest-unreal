#include "Meadow.h"
#include "Preferences.h"
#include "Engine/Console.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/InputDeviceRegistry.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "UnrealClient.h"

namespace
{
QuestControls::FSource Sender(const FInputKeyEventArgs &Args)
{
    const auto Hardware = FInputDeviceRegistry::FindDescriptor(Args.InputDevice);
    return {Args.InputDevice, Hardware ? Hardware->HardwareDeviceIdentifier.ToString() : FString()};
}
bool IsModifier(FKey K)
{
    for (const FKey &Held : {EKeys::LeftAlt, EKeys::RightAlt, EKeys::LeftControl, EKeys::RightControl,
                             EKeys::LeftCommand, EKeys::RightCommand})
        if (K == Held)
            return true;
    return false;
}
} // namespace

void UQuestViewport::Init(FWorldContext &Context, UGameInstance *Game, bool NewAudio)
{
    Super::Init(Context, Game, NewAudio);
    // The pointer stays visible and free, like in any other window. A press
    // is followed until it is let go, even outside the window.
    SetMouseCaptureMode(EMouseCaptureMode::CaptureDuringMouseDown);
    SetMouseLockMode(EMouseLockMode::DoNotLock);
    SetHideCursorDuringCapture(false);
    IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().AddUObject(this, &UQuestViewport::DeviceChanged);
}

// Full-screen boards never sample the 3D world. Skip submitting it for this
// viewport draw only. The level, camera, poses and simulation keep ticking.
void UQuestViewport::Draw(FViewport *Target, FCanvas *SceneCanvas)
{
    const bool WasDisabled = bDisableWorldRendering;
    if (auto *ActiveWorld = GetWorld())
        if (auto *Owner = ActiveWorld->GetFirstPlayerController())
            if (auto *Game = Cast<AMeadowHUD>(Owner->GetHUD()))
                if (Game->BoardCoversWorld())
                    bDisableWorldRendering = true;
    Super::Draw(Target, SceneCanvas);
    bDisableWorldRendering = WasDisabled;
}

// The character that follows a key belongs to that key alone. Once something
// else is waiting behind it, the character can no longer replace the last one.
void UQuestViewport::Settle(int Before)
{
    if (Commands.Num() != Before)
        Printable = false;
}

void UQuestViewport::Follow()
{
    if (!Rehearsed && Viewport)
        Screen.Point(FVector2D(Viewport->GetMouseX(), Viewport->GetMouseY()));
}

void UQuestViewport::Poll(double Now)
{
    const int Before = Commands.Num();
    if (auto *ActiveWorld = GetWorld())
        if (auto *Owner = ActiveWorld->GetFirstPlayerController(); Owner && !Owner->ShouldShowMouseCursor())
            Owner->SetShowMouseCursor(true);
    Follow();
    if (!Rehearsed && !FApp::IsUnattended())
        Screen.Expect(FSlateApplication::Get().IsGamepadAttached());
    Screen.Tick(Now, Commands);
    Settle(Before);
}

bool UQuestViewport::InputKey(const FInputKeyEventArgs &Args)
{
    if (ViewportConsole && ViewportConsole->ConsoleActive())
        return Super::InputKey(Args);
    const int Before = Commands.Num();
    if (Args.Key == EKeys::MouseScrollUp || Args.Key == EKeys::MouseScrollDown)
        return true; // InputAxis also says how far.
    if (Args.Key.IsMouseButton())
    {
        // The click that brings the window forward is not a press on
        // whatever happens to lie under it.
        if (!Rehearsed && Args.Event == IE_Pressed && FPlatformTime::Seconds() - FocusAt < .1)
            return true;
        Follow();
        Screen.Mouse(Args.Key, Args.Event, Commands);
        Settle(Before);
        return true;
    }
    if (Args.Key.IsGamepadKey())
    {
        Screen.Pad(Args.Key, Args.Event, Sender(Args), Commands);
        Settle(Before);
        return true;
    }
    return KeyboardKey(Args);
}

bool UQuestViewport::KeyboardKey(const FInputKeyEventArgs &Args)
{
    const bool Released = Args.Event == IE_Released;
    if (Args.Key == EKeys::LeftShift || Args.Key == EKeys::RightShift)
        Shift = !Released;
    if (IsModifier(Args.Key))
        Released ? Modifiers.Remove(Args.Key) : Modifiers.AddUnique(Args.Key);
    if (Released)
    {
        SuppressCharacter = false;
        return Super::InputKey(Args);
    }
    // Shortcuts with a modifier belong to the system and the engine.
    if (!Modifiers.IsEmpty())
        return Super::InputKey(Args);
    if (Listening)
    {
        if (Args.Event == IE_Pressed && Args.Key != EKeys::LeftShift && Args.Key != EKeys::RightShift)
            Commands.Add(TEXT("Key:") + Args.Key.ToString());
        Printable = false;
        SuppressCharacter = true;
        return true;
    }
#if QUEST_DEBUG_MENU
    if (Playtesting && Args.Key == EKeys::Tilde)
    {
        if (Args.Event == IE_Pressed)
            Commands.Add(TEXT("Debug:Toggle"));
        Printable = false;
        SuppressCharacter = true;
        return true;
    }
#endif
    // A player can move any action to another key. Names are typed as printed.
    const FKey K = Screen.IsTyping() ? Args.Key : QuestPreferences::Meaning(Args.Key);
    FString Name = K.ToString();
    const bool Arrow = K == EKeys::Left || K == EKeys::Right || K == EKeys::Up || K == EKeys::Down;
    if (Args.Event == IE_Repeat)
    {
        Printable = false;
        SuppressCharacter = true;
        // Holding a direction walks along a list. One step per picture, so
        // that a slow moment never turns into a pile of them.
        if (Arrow && Commands.IsEmpty() && Screen.Holds(Name) && !Screen.Travel(Name, Commands))
            Commands.Add(Name);
        return true;
    }
    SuppressCharacter = K != Args.Key;
    Printable = false;
    Screen.Keyboard();
    if (Arrow || K == EKeys::Enter)
    {
        if (!Screen.Travel(Name, Commands))
            Commands.Add(Name);
        Super::InputKey(Args);
        return true;
    }
    const FKey Digits[] = {EKeys::Zero, EKeys::One, EKeys::Two,   EKeys::Three, EKeys::Four,
                           EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine};
    for (int I = 0; I < 10; I++)
        if (K == Digits[I])
            Name = Shift && I == 1 ? TEXT("!") : FString::FromInt(I);
    if (K == EKeys::Hyphen)
        Name = Shift ? TEXT("_") : TEXT("-");
    if (K == EKeys::Equals)
        Name = Shift ? TEXT("+") : TEXT("=");
    if (K == EKeys::Slash)
        Name = Shift ? TEXT("?") : TEXT("/");
    if (K == EKeys::Period)
        Name = Shift ? TEXT(">") : TEXT(".");
    if (K == EKeys::Comma)
        Name = Shift ? TEXT("<") : TEXT(",");
    if (K == EKeys::Tab && Shift)
        Name = TEXT("BackTab");
    if (K == EKeys::SpaceBar)
        Name = TEXT(" ");
    if (Name.Len() == 1)
    {
        Printable = !SuppressCharacter;
        Commands.Add(TEXT("Text:") + (Shift ? Name.ToUpper() : Name.ToLower()));
    }
    else if (K == EKeys::Escape || K == EKeys::BackSpace || K == EKeys::Tab || K == EKeys::PageUp ||
             K == EKeys::PageDown || K == EKeys::Home || K == EKeys::End || K == EKeys::Delete || K == EKeys::F2)
        Commands.Add(Name);
    else
        return Super::InputKey(Args);
    Super::InputKey(Args);
    return true;
}

bool UQuestViewport::InputChar(FViewport *Source, int32 Id, TCHAR Ch)
{
    if (ViewportConsole && ViewportConsole->ConsoleActive())
        return Super::InputChar(Source, Id, Ch);
    if (Ch >= 32 && Ch != 127 && !(Ch >= 0xf700 && Ch <= 0xf8ff))
    {
        if (SuppressCharacter || Listening || !Modifiers.IsEmpty())
        {
            SuppressCharacter = false;
            return true;
        }
        const FString Typed = TEXT("Text:") + FString::Chr(Ch);
        if (Printable && !Commands.IsEmpty())
            Commands.Last() = Typed;
        else
            Commands.Add(Typed);
        Printable = false;
        return true;
    }
    return Super::InputChar(Source, Id, Ch);
}

bool UQuestViewport::InputAxis(const FInputKeyEventArgs &Args)
{
    if (ViewportConsole && ViewportConsole->ConsoleActive())
        return Super::InputAxis(Args);
    const int Before = Commands.Num();
    if (Args.Key == EKeys::MouseWheelAxis)
    {
        Follow();
        return Screen.Wheel(Args.AmountDepressed);
    }
    if (Args.Key.IsGamepadKey())
    {
        Screen.Stick(Args.Key, Args.AmountDepressed, Sender(Args), Commands);
        Settle(Before);
        return true;
    }
    return Super::InputAxis(Args);
}

EMouseCursor::Type UQuestViewport::GetCursor(FViewport *Target, int32 X, int32 Y)
{
    if (!FSlateApplication::Get().IsActive() || (!Target->HasMouseCapture() && !Target->HasFocus()) ||
        (ViewportConsole && ViewportConsole->ConsoleActive()))
        return EMouseCursor::Default;
    return Screen.Cursor();
}

void UQuestViewport::LostFocus(FViewport *Target)
{
    Super::LostFocus(Target);
    // The releases of these keys go to another window.
    Modifiers.Reset();
    Shift = Printable = false;
    Screen.Release();
    if (!FApp::IsUnattended())
        Commands.Add(TEXT("Menu:Away"));
}

void UQuestViewport::ReceivedFocus(FViewport *Target)
{
    Super::ReceivedFocus(Target);
    FocusAt = FPlatformTime::Seconds();
}

void UQuestViewport::DeviceChanged(EInputDeviceConnectionState State, FPlatformUserId, FInputDeviceId Device)
{
    if (State == EInputDeviceConnectionState::Disconnected && Screen.Lost(Device))
    {
        Printable = false;
        Commands.Add(TEXT("Menu:Lost"));
    }
}

void UQuestViewport::Discard()
{
    Commands.Reset();
    Printable = false;
}

void UQuestViewport::Drain(TArray<FString> &Pending)
{
    // Same FIFO bound as Quest's terminal event loop. Greater pastes stay
    // in order without starving a time-sensitive challenge.
    constexpr int MaxEvents = 32;
    if (Commands.Num() <= MaxEvents)
    {
        Swap(Pending, Commands);
        Printable = false;
    }
    else
    {
        Pending.Append(Commands.GetData(), MaxEvents);
        Commands.RemoveAt(0, MaxEvents, EAllowShrinking::No);
    }
}

void UQuestViewport::Emit(FKey Key, EInputEvent Event)
{
    InputKey(FInputKeyEventArgs(Viewport, FInputDeviceId::CreateFromInternalId(0), Key, Event,
                                FPlatformTime::Cycles64()));
}

void UQuestViewport::TryKey(FKey Key, TCHAR Character, bool WithRepeat)
{
    auto Press = [&](EInputEvent Event) {
        Emit(Key, Event);
        if (Character && Event != IE_Released)
            InputChar(Viewport, 0, Character);
    };
    Press(IE_Pressed);
    if (WithRepeat)
        Press(IE_Repeat);
    Press(IE_Released);
}

void UQuestViewport::TryPoint(FVector2D Place)
{
    Rehearsed = true;
    Screen.Point(Screen.ToPixel(Place), false);
}

void UQuestViewport::TryClick(FVector2D Place, FKey Button, bool Twice)
{
    TryPress(Place, Button, Twice);
    TryRelease(Button);
}

void UQuestViewport::TryPress(FVector2D Place, FKey Button, bool Twice)
{
    TryPoint(Place);
    Emit(Button, Twice ? IE_DoubleClick : IE_Pressed);
}

void UQuestViewport::TryRelease(FKey Button)
{
    Emit(Button, IE_Released);
}

void UQuestViewport::TryPad(FKey Button)
{
    Rehearsed = true;
    Emit(Button, IE_Pressed);
    Emit(Button, IE_Released);
}

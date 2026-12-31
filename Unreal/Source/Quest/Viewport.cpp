#include "Meadow.h"
#include "GameplayAudio.h"
#include "Preferences.h"
#include "QuestPointer.h"
#include "Widgets/SWindow.h"
#include "Engine/Console.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/InputDeviceRegistry.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "UnrealClient.h"

namespace
{
// Use a hardware cursor so even a slow scene cannot hold the pointer back.
// ICursor has no destroy operation. Keep one pair per display scale for the
// process, like Unreal's hardware cursor cache, without replacing Default.
void *Sword(ICursor &Cursor, int Step, bool Over)
{
    static TOptional<void *> Handles[4][2];
    auto &Handle = Handles[Step][Over];
    if (!Handle.IsSet())
    {
        const int Size = 36 + Step * 18;
        TArray<FColor> Pixels;
        Pixels.Reserve(Size * Size);
        for (int Y = 0; Y < Size; ++Y)
            for (int X = 0; X < Size; ++X)
            {
                const unsigned RGB = QuestPointer::Paint((X + .5) * 36 / Size, (Y + .5) * 36 / Size, Over);
                // Mac reads FColor fields. The other backends take packed RGBA
                // bytes, while FColor stores blue first on these desktops.
#if PLATFORM_MAC
                Pixels.Emplace(uint8(RGB >> 16), uint8(RGB >> 8), uint8(RGB), RGB ? 255 : 0);
#else
                Pixels.Emplace(uint8(RGB), uint8(RGB >> 8), uint8(RGB >> 16), RGB ? 255 : 0);
#endif
            }
        Handle = Cursor.CreateCursorFromRGBABuffer(Pixels.GetData(), Size, Size, FVector2D::ZeroVector);
    }
    return Handle.GetValue();
}

QuestControls::FSource Sender(const FInputKeyEventArgs &Args)
{
    const auto Hardware = FInputDeviceRegistry::FindDescriptor(Args.InputDevice);
    // Apple identifies the model in the interface name, with a generic "Gamepad" identifier.
    return {Args.InputDevice, Hardware ? Hardware->InputDeviceName.ToString() + TEXT(" ") +
                                           Hardware->HardwareDeviceIdentifier.ToString() : FString()};
}
bool IsModifier(FKey K)
{
    for (const FKey &Held : {EKeys::LeftAlt, EKeys::RightAlt, EKeys::LeftControl, EKeys::RightControl,
                             EKeys::LeftCommand, EKeys::RightCommand})
        if (K == Held)
            return true;
    return false;
}
bool AllowsText(const TArray<FKey> &Modifiers, QuestControls::FScreen &Screen)
{
    if (Modifiers.IsEmpty())
        return true;
#if PLATFORM_MAC
    // Option can produce a letter. Wait for the Mac's character, since a
    // dead key has none. Command and Control still belong to shortcuts.
    for (const FKey &K : Modifiers)
        if (K != EKeys::LeftAlt && K != EKeys::RightAlt)
            return false;
    return Screen.IsTyping() && !Screen.Keyboard();
#elif PLATFORM_WINDOWS
    // Windows reports AltGr as right Alt, often with synthetic left Ctrl.
    return Screen.IsTyping() && !Screen.Keyboard() && Modifiers.Contains(EKeys::RightAlt) &&
           !Modifiers.ContainsByPredicate([](FKey K) { return K != EKeys::RightAlt && K != EKeys::LeftControl; });
#else
    return false;
#endif
}
} // namespace

#if !UE_BUILD_SHIPPING
bool QuestPointer::CheckShapes()
{
    const auto Cursor = FSlateApplication::Get().GetPlatformCursor();
    const bool Native = Cursor && Cursor->IsCreateCursorFromRGBABufferSupported();
    for (int Step = 0; Step < 4; ++Step)
    {
        const double Tip = .5 * 36 / (36 + Step * 18);
        if (!Paint(Tip, Tip, false) || Paint(Tip, Tip, true) != Paint(Tip, Tip, false) ||
            Paint(28, 10, false) || !Paint(28, 10, true))
            return false;
        if (Native && (!Sword(*Cursor, Step, false) || !Sword(*Cursor, Step, true)))
            return false;
    }
    UE_LOG(LogTemp, Display, TEXT("Quest pointer checked four scales, native handles: %s"), Native ? TEXT("yes") : TEXT("unavailable"));
    return true;
}
#endif

void UQuestViewport::Init(FWorldContext &Context, UGameInstance *Game, bool NewAudio)
{
    Super::Init(Context, Game, NewAudio);
    Screen.OnFocusMoved.BindWeakLambda(this, [this] { QuestAudio::Cue(GetWorld(), TEXT("UiMove")); });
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
#if !UE_BUILD_SHIPPING
    // Match the ordinary HUD screenshot until the render thread has finished.
    // RequestScreenshot saved the previous flag and ProcessScreenShots restores
    // it after readback. A local guard would end before deferred scene drawing.
    if (HasSliders() && FScreenshotRequest::IsScreenshotRequested() && FScreenshotRequest::ShouldShowUI())
        GAreScreenMessagesEnabled = false;
#endif
    Super::Draw(Target, SceneCanvas);
    bDisableWorldRendering = WasDisabled;
    SyncSliders();
    // Hover, controller use and film idle time can change without a mouse event.
    const auto Shape = Screen.Cursor();
    const bool Large = QuestPreferences::Value(QuestPreferences::Option::Pointer) != 0;
    if ((LastCursor != Shape || LargeSword != Large) && !FApp::IsUnattended())
    {
        LargeSword = Large;
        LastCursor = Shape;
        FSlateApplication::Get().QueryCursor();
    }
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
    if (!Screen.IsTyping() || Screen.Controller())
        Erasing = false;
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
    if (Args.Event == IE_Pressed || (Released && Args.Key == EKeys::BackSpace))
        Erasing = false;
    if (Args.Key == EKeys::LeftShift || Args.Key == EKeys::RightShift)
        Shift = !Released;
    if (IsModifier(Args.Key))
        Released ? Modifiers.Remove(Args.Key) : Modifiers.AddUnique(Args.Key);
    if (Released)
    {
        if (Args.Key == WakeKey)
            WakeKey = EKeys::Invalid;
        SuppressCharacter = false;
        return Super::InputKey(Args);
    }
    // Never guess the printed character from a modified key.
    if (!Modifiers.IsEmpty())
    {
        Printable = false;
        SuppressCharacter = Args.Event == IE_Repeat;
        return Super::InputKey(Args);
    }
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
        // As with a direction, erase at most once per picture. Only a
        // Backspace press accepted in the text field can start a hold.
        if (Args.Key == WakeKey || Screen.Controller() || !Commands.IsEmpty())
            return true;
        if ((Erasing && Screen.IsTyping() && Args.Key == EKeys::BackSpace) ||
            (Arrow && Screen.Holds(Name) && !Screen.Travel(Name, Commands)))
            Commands.Add(Name);
        return true;
    }
    SuppressCharacter = K != Args.Key;
    Printable = false;
    if (Screen.Keyboard())
    {
        WakeKey = Args.Key;
        SuppressCharacter = true;
        return true;
    }
    Erasing = Screen.IsTyping() && K == EKeys::BackSpace;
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
        if (SuppressCharacter || Listening || !AllowsText(Modifiers, Screen))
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
    const auto Size = Target->GetSizeXY();
    if (X < 0 || Y < 0 || X >= Size.X || Y >= Size.Y || !FSlateApplication::Get().IsActive() ||
        (!Target->HasMouseCapture() && !Target->HasFocus() && !SliderFocused()) ||
        (ViewportConsole && ViewportConsole->ConsoleActive()))
        return EMouseCursor::Default;
    const auto Shape = Screen.Cursor();
    if (Shape == EMouseCursor::None)
        return Shape;
    const auto Cursor = FSlateApplication::Get().GetPlatformCursor();
    if (!Cursor || !Cursor->IsCreateCursorFromRGBABufferSupported())
        return Shape;
    const auto Window = GetWindow();
    const float Scale = Window ? Window->GetDPIScaleFactor() : 1.f;
    const int Step = FMath::Clamp(FMath::RoundToInt(Scale * 2) - 2, 0, 2) + int(LargeSword);
    void *Handle = Sword(*Cursor, Step, Shape == EMouseCursor::Hand);
    if (!Handle)
        return Shape;
    if (Handle != ActiveSword)
    {
        Cursor->SetTypeShape(EMouseCursor::Custom, Handle);
        ActiveSword = Handle;
    }
    return EMouseCursor::Custom;
}

void UQuestViewport::LostFocus(FViewport *Target)
{
    if (SliderFocused())
        return;
    Super::LostFocus(Target);
    // The releases of these keys go to another window.
    Modifiers.Reset();
    WakeKey = EKeys::Invalid;
    Shift = Printable = Erasing = false;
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
    if (Button == EKeys::LeftMouseButton && TrySlider(Place))
        return;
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

#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "GenericPlatform/ICursor.h"
#include "InputCoreTypes.h"

// One vocabulary for the pointer, the controller and the keyboard.
//
// Quest's rules read key names. Every prompt on the screen already names the
// key behind it, so drawing a prompt also makes it a button: the pointer can
// press it, and a controller gets a button for it. Each device can do exactly
// what the screen shows. Nothing here decides what a press means.
namespace QuestControls
{
inline constexpr TCHAR FilmSliderCommand[] = TEXT("Film:%");

struct FCap
{
    FString Text;  // What the key says.
    FString Press; // The name that the game reads.
    bool Arrow() const;
    bool Digit() const;
};
// The keys behind a label such as "Esc / Tab", "Up/Down" or "1–3". Several
// caps are separate keys. Names for the same action are a single one.
TArray<FCap> Caps(const FString &Label);
// What to press for an action, after any change the player made.
FString Caption(const FCap &Cap);

// How a part of the screen should look under the pointer.
struct FTouch
{
    bool Over = false, Down = false;
};

// A part of the screen that acts as a key, on the 1600 × 900 canvas.
struct FTarget
{
    enum class EKind : uint8
    {
        Button, // Acts when released on the place where it was pressed.
        Quick,  // Acts when pressed, for a game that is measured in moments.
        Steer,  // Gives the direction from the hub when pressed.
        Swipe   // Gives the direction of a swipe, or of a click from the hub.
    };
    FBox2D Area{ForceInit};
    // A line break separates keys that are pressed in turn.
    FString Press, Other, Twice;
    EKind Kind = EKind::Button;
    // A native slider occupies this target. Slate owns pointer capture.
    FName Slider;
    bool SliderSelected = false;
    FVector2D Heading = FVector2D::ZeroVector;
    FVector2D Hub = FVector2D::ZeroVector;
    // One of the places that a focus moves between, for keys and controllers.
    bool Ring = false;
    // Somebody or something in the picture. It moves with its owner and with the camera.
    bool Roams = false;

    bool Is(const FTarget &T) const
    {
        return Press == T.Press && ((Roams && T.Roams) || (Area.Min.Equals(T.Area.Min, 1.) && Area.Max.Equals(T.Area.Max, 1.)));
    }
};

// The controller that an event came from.
struct FSource
{
    FInputDeviceId Device = INPUTDEVICEID_NONE;
    FString Model;
};

// What the last picture offered, and the devices that act on it.
class FScreen
{
  public:
    // The screen that is being drawn, so that shared artwork can register its
    // own targets. Null outside the game's interface.
    static FScreen *Painting();

    // Drawing. A stale picture registers nothing, because its buttons may no
    // longer mean what they say.
    void Begin(FVector2D Size);
    void End();
    void Mute(bool Stale)
    {
        Muted = Stale;
    }
    // Something modal is about to be drawn. What it covers cannot be pressed.
    void Cover();
    FTouch Add(const FTarget &Target);
    // A key that the screen names, so that a controller finds a button for it.
    void Offer(const FString &Press, FKey Always = EKeys::Invalid, const FString &Label = {});
    // Keep all choices, including the ones with no free shortcut.
    struct FAction
    {
        FString Press, Label;
        bool operator==(const FAction &Other) const { return Press == Other.Press && Label == Other.Label; }
    };
    const TArray<FAction> &Actions() const { return Choices; }
    int Selection() const { return Selected; }
    // Only focus that moves locally, without sending a command to Quest.
    FSimpleDelegate OnFocusMoved;
    void DirectPlay() { Direct = true; }
    bool ForfeitSelected() const { return GiveUp; }
    bool AtForfeit() const { return Peril; }
    bool HintShown = false;
    // Digits that a controller chooses with the shoulders and writes with A.
    bool OfferDigits(int First, int Last);
    int Digit() const
    {
        return Chosen;
    }
    // Esc gives something up here, so B must not be the button for it.
    void Perilous()
    {
        Peril = true;
    }
    // The shoulder buttons turn these pages.
    void Turn(const FString &Back = TEXT("Left"), const FString &Ahead = TEXT("Right"))
    {
        PageBack = Back;
        PageNext = Ahead;
    }
    // Holding a direction keeps moving through a list or over a board.
    void Repeat(bool Vertical, bool Horizontal)
    {
        HoldsVertical |= Vertical;
        HoldsHorizontal |= Horizontal;
    }
    void Scroll()
    {
        Scrolls = true;
    }
    // A name is being typed. Letters are letters here, never shortcuts.
    bool PrintedKeys() const { return Typing; }
    void Type()
    {
        Typing = true;
    }
    bool IsTyping() const
    {
        return WasTyping;
    }
    // A picture without an interface. The pointer hides until it is needed.
    void Rest()
    {
        Rests = true;
    }
    // A list follows the pointer only while it moves. A pointer that lies
    // still must not take the selection back from the keys.
    bool Pointing() const
    {
        return HasPointed && !UsesController;
    }
    FKey Button(const FString &Press) const;
    FKey Confirm() const;
    FKey Back() const;
    bool Controller() const
    {
        return UsesController;
    }
    // Before anybody has pressed anything, show what is plugged in.
    void Expect(bool Attached)
    {
        if (SwitchedAt < 0.)
            UsesController = Attached;
    }
    // A pointer needs no focus, so a key has to ask for it.
    bool RingShown() const
    {
        return UsesController || RingMoved;
    }
    // Whether the shoulder buttons already stand for this key.
    bool Turns(const FString &Press) const
    {
        const FString *Back = ByButton.Find(EKeys::Gamepad_LeftShoulder), *Ahead = ByButton.Find(EKeys::Gamepad_RightShoulder);
        return (Back && *Back == Press) || (Ahead && *Ahead == Press);
    }
    bool Focused(const FString &Press) const
    {
        return RingShown() && RingAt.Equals(Press, ESearchCase::CaseSensitive);
    }
    bool PlayStation() const;
    const TArray<FTarget> &Targets() const
    {
        return Live;
    }
    const TMap<FKey, FString> &Presses() const
    {
        return ByButton;
    }
    const TArray<FString> &Offered() const
    {
        return Known;
    }

    // Devices. Each returns true when it used the event.
    bool BeginSlider();
    bool Mouse(FKey Key, EInputEvent Event, TArray<FString> &Out);
    void Point(FVector2D To, bool Real = true);
    bool Wheel(double Amount);
    bool Pad(FKey Key, EInputEvent Event, const FSource &From, TArray<FString> &Out);
    bool Stick(FKey Axis, double Amount, const FSource &From, TArray<FString> &Out);
    // A key that moves the focus instead of reaching Quest.
    bool Travel(const FString &KeyName, TArray<FString> &Out);
    bool Holds(const FString &Heading) const;
    bool Keyboard();
    void Tick(double Now, TArray<FString> &Out);
    void Release();
    bool Lost(FInputDeviceId Device);
    EMouseCursor::Type Cursor() const;
    FVector2D ToPixel(FVector2D Place) const
    {
        return Origin + Place * Scale;
    }

    double SwitchedAt = -1.;

  private:
    TArray<FTarget> Pending, Live;
    TArray<FString> Offers, Known;
    TMap<FString, FString> Labels;
    TArray<FAction> Choices;
    int Selected = INDEX_NONE;
    bool Direct = false, GiveUp = false;
    TMap<FString, FKey> Fixed, ByPress;
    TMap<FKey, FString> ByButton;
    TOptional<FTarget> Hovered, Held;
    FVector2D Origin = FVector2D::ZeroVector, Pixel = {-1, -1}, HeldAt = FVector2D::ZeroVector;
    double Scale = 1., WheelStored = 0., WheelAt = -1., PointedAt = -100.;
    struct FStick
    {
        FVector2D Position = FVector2D::ZeroVector;
        bool UntilNeutral = false;
    };
    TMap<FInputDeviceId, FStick> Sticks;
    TSet<FKey> Pressed;
    FKey RepeatButton;
    double RepeatAt = 0.;
    FString Clicked, StickWay, RepeatWay, RingAt, PageBack, PageNext;
    bool Waking = false, PadBlocked = false;
    FInputDeviceId PadDevice = INPUTDEVICEID_NONE;
    bool Muted = false, Peril = false, Scrolls = false, Typing = false, WasTyping = false, Spent = false;
    bool HoldsVertical = false, HoldsHorizontal = false, CanHoldVertical = false, CanHoldHorizontal = false;
    bool CanScroll = false, UsesController = false, RingMoved = false, HeldTwice = false, HeldOther = false;
    bool SonyPad = false, Rests = false, CanRest = false, HasPointed = false;
    // The last press was a key, and the mouse has not moved since.
    bool Resting = false;
    int DigitFirst = 0, DigitLast = -1, Chosen = 1;

    FVector2D Pointer() const
    {
        return (Pixel - Origin) / FMath::Max(Scale, .001);
    }
    const FTarget *Top() const;
    TArray<const FTarget *> Ring() const;
    void Assign();
    void ListActions();
    void Fire(const FString &Press, TArray<FString> &Out);
    bool Wake(bool ByPad);
    bool WakePad(const FSource &From);
    void Direction(const FString &Heading, FKey Button, TArray<FString> &Out);
    // One press per picture. A pile of presses after a stall would otherwise
    // land on buttons that nobody has seen. A game of moments is exempt.
    bool TooSoon() const;
    void Move(const FString &Heading, TArray<FString> &Out);
};

// Collects the buttons of one picture while it is being drawn.
struct FPainting
{
    FPainting(FScreen *Screen, FVector2D Size);
    ~FPainting();
    FPainting(const FPainting &) = delete;
};
} // namespace QuestControls

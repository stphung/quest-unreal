#include "Controls.h"
#include "Preferences.h"

namespace QuestControls
{
namespace
{
FScreen *Drawing = nullptr;

const FString Up(TEXT("Up")), Down(TEXT("Down")), Left(TEXT("Left")), Right(TEXT("Right")), Enter(TEXT("Enter")),
    Escape(TEXT("Escape")), Space(TEXT("SpaceBar")), Erase(TEXT("BackSpace"));

FString Way(FVector2D Delta)
{
    return FMath::Abs(Delta.X) > FMath::Abs(Delta.Y) ? (Delta.X < 0 ? Left : Right) : (Delta.Y < 0 ? Up : Down);
}
bool IsArrow(const FString &Press)
{
    return Press == Up || Press == Down || Press == Left || Press == Right;
}

// Which button each action likes best. Reading from the top, an action takes
// its first choice that is still free, so the same action keeps its button
// on every screen where nothing more important needs it.
struct FHabit
{
    FString Press;
    TArray<FKey> Likes;
};
const TArray<FHabit> &Habits()
{
    static const TArray<FHabit> List = [] {
        const FKey X = EKeys::Gamepad_FaceButton_Left, Y = EKeys::Gamepad_FaceButton_Top;
        const FKey LT = EKeys::Gamepad_LeftTrigger, RT = EKeys::Gamepad_RightTrigger;
        const FKey View = EKeys::Gamepad_Special_Left;
        return TArray<FHabit>{
            {Space, {X}},              // Choose, while Enter goes ahead
            {TEXT("Text:?"), {View}},  // Help
            {TEXT("Text:r"), {X, Y}},  // Rename, raise, restart, refresh
            {TEXT("Text:f"), {X}},     // Flag, fill, watch the film
            {TEXT("Text:x"), {X}},     // Turn the wall
            {TEXT("Text:u"), {X}},     // Upgrade
            {TEXT("Text:p"), {X, Y}},  // Pass, promote, prestige
            {TEXT("Text:t"), {X}},     // Titles
            {TEXT("Text:i"), {X}},     // Import
            {Erase, {X}},              // Clear
            {TEXT("Text:c"), {X, Y}},  // Copy, create another
            {TEXT("Text:e"), {Y}},     // Open the existing hero
            {TEXT("Text:b"), {Y}},     // Build
            {TEXT("Text:g"), {Y}},     // Rank up
            {TEXT("Text:n"), {Y}},     // New hero
            {TEXT("Text:l"), {Y, LT}}, // Local heroes
            {TEXT("Text:d"), {Y, RT}}, // Delete, decline, demolish
            {TEXT("Tab"), {Y, View}},  // Accounts, the other act
        };
    }();
    return List;
}

// The key behind a name, for the names that a player can move.
FKey KeyNamed(const FString &Press)
{
    static const TMap<FString, FKey> Digits = {
        {TEXT("0"), EKeys::Zero}, {TEXT("1"), EKeys::One}, {TEXT("2"), EKeys::Two},   {TEXT("3"), EKeys::Three},
        {TEXT("4"), EKeys::Four}, {TEXT("5"), EKeys::Five}, {TEXT("6"), EKeys::Six},  {TEXT("7"), EKeys::Seven},
        {TEXT("8"), EKeys::Eight}, {TEXT("9"), EKeys::Nine}};
    FString Letter;
    if (!Press.Split(TEXT("Text:"), nullptr, &Letter))
        return FKey(*Press);
    if (const FKey *Number = Digits.Find(Letter))
        return *Number;
    return Letter.Len() == 1 && FChar::IsAlpha(Letter[0]) ? FKey(*Letter.ToUpper()) : EKeys::Invalid;
}
} // namespace

bool FCap::Arrow() const
{
    return IsArrow(Press);
}
bool FCap::Digit() const
{
    return Text.Len() == 1 && FChar::IsDigit(Text[0]);
}

TArray<FCap> Caps(const FString &Label)
{
    const FString Key = Label.TrimStartAndEnd();
    auto Is = [&Key](std::initializer_list<const TCHAR *> Names) {
        for (const TCHAR *Name : Names)
            if (Key.Equals(Name, ESearchCase::CaseSensitive))
                return true;
        return false;
    };
    const FCap U{TEXT("↑"), Up}, D{TEXT("↓"), Down}, L{TEXT("←"), Left}, R{TEXT("→"), Right};
    if (Is({TEXT("Arrows")}))
        return {L, U, D, R};
    if (Is({TEXT("Up/Down"), TEXT("Up / Down"), TEXT("↑ ↓")}))
        return {U, D};
    if (Is({TEXT("Left/Right"), TEXT("Left / Right"), TEXT("< / >"), TEXT("←  →")}))
        return {L, R};
    if (Is({TEXT("→"), TEXT("Right")}))
        return {R};
    if (Is({TEXT("Left")}))
        return {L};
    if (Is({TEXT("Up")}))
        return {U};
    if (Is({TEXT("Down")}))
        return {D};
    if (Is({TEXT("Enter"), TEXT("Enter / Esc"), TEXT("Enter / Esc / Space"), TEXT("Any key")}))
        return {{TEXT("Enter"), Enter}};
    if (Is({TEXT("Esc"), TEXT("Esc / Tab"), TEXT("N / Esc"), TEXT("Any")}))
        return {{TEXT("Esc"), Escape}};
    if (Is({TEXT("Space"), TEXT("Space / Enter"), TEXT("Space / Up"), TEXT("Any other key")}))
        return {{TEXT("Space"), Space}};
    if (Is({TEXT("Backspace"), TEXT("Backspace / Del")}))
        return {{TEXT("Backspace"), Erase}};
    if (Is({TEXT("Tab"), TEXT("F2")}))
        return {{Key, Key}};
    // A range of digits, written with a hyphen or a dash.
    if (Key.Len() >= 3 && FChar::IsDigit(Key[0]) && FChar::IsDigit(Key[Key.Len() - 1]))
    {
        TArray<FCap> Digits;
        for (TCHAR Digit = Key[0]; Digit <= Key[Key.Len() - 1]; ++Digit)
            Digits.Add({FString::Chr(Digit), TEXT("Text:") + FString::Chr(Digit)});
        return Digits;
    }
    if (Key.Len() == 1)
        return {{Key, TEXT("Text:") + Key.ToLower()}};
    return {};
}

FString Caption(const FCap &Cap)
{
    if (QuestPreferences::StandardKeys())
        return Cap.Text;
    const FKey Usual = KeyNamed(Cap.Press);
    const FKey Moved = QuestPreferences::KeyFor(Usual);
    return Moved == Usual ? Cap.Text : QuestPreferences::Named(Moved);
}

FPainting::FPainting(FScreen *Screen, FVector2D Size)
{
    Drawing = Screen;
    if (Screen)
        Screen->Begin(Size);
}
FPainting::~FPainting()
{
    if (Drawing)
        Drawing->End();
    Drawing = nullptr;
}
FScreen *FScreen::Painting()
{
    return Drawing;
}

void FScreen::Begin(FVector2D Size)
{
    Scale = FMath::Min(Size.X / 1600., Size.Y / 900.);
    Origin = (Size - FVector2D(1600, 900) * Scale) * .5;
    Muted = false;
    Cover();
}

void FScreen::Cover()
{
    Pending.Reset();
    Offers.Reset();
    Fixed.Reset();
    PageBack.Reset();
    PageNext.Reset();
    Peril = Scrolls = Typing = Rests = HoldsVertical = HoldsHorizontal = false;
    DigitLast = -1;
}

void FScreen::End()
{
    Live = MoveTemp(Pending);
    Pending.Reset();
    CanScroll = Scrolls;
    WasTyping = Typing;
    CanRest = Rests;
    HasPointed = false;
    CanHoldVertical = HoldsVertical;
    CanHoldHorizontal = HoldsHorizontal;
    if (!CanScroll)
        WheelStored = 0.;
    Hovered.Reset();
    if (const FTarget *Under = Top(); Under && !UsesController && !Resting)
        Hovered = *Under;
    const auto Places = Ring();
    if (Places.IsEmpty())
        RingMoved = false;
    else if (!Places.ContainsByPredicate([this](const FTarget *T) { return T->Press == RingAt; }))
        RingAt = Places[0]->Press;
    Assign();
    Spent = false;
}

FTouch FScreen::Add(const FTarget &Target)
{
    if (Muted)
        return {};
    Pending.Add(Target);
    const bool Over = Hovered && Hovered->Is(Target);
    return {Over, Over && Held && Held->Is(Target)};
}

void FScreen::Offer(const FString &Press, FKey Always)
{
    if (Muted)
        return;
    Offers.AddUnique(Press);
    if (Always.IsValid())
        Fixed.Add(Press, Always);
}

bool FScreen::OfferDigits(int First, int Last)
{
    if (Muted || Offers.Contains(Enter))
        return false;
    DigitFirst = First;
    DigitLast = Last;
    Chosen = FMath::Clamp(Chosen, First, Last);
    return UsesController;
}

const FTarget *FScreen::Top() const
{
    const FVector2D Place = Pointer();
    for (int I = Live.Num() - 1; I >= 0; --I)
        if (Pixel.X >= 0 && Pixel.Y >= 0 && Live[I].Area.IsInside(Place))
            return &Live[I];
    return nullptr;
}

TArray<const FTarget *> FScreen::Ring() const
{
    TArray<const FTarget *> Places;
    for (const FTarget &T : Live)
        if (T.Ring)
            Places.Add(&T);
    return Places;
}

void FScreen::Assign()
{
    Known = Offers;
    ByPress.Reset();
    ByButton.Reset();
    const bool Swapped = QuestPreferences::Value(QuestPreferences::Option::Confirm) != 0;
    const FKey Yes = Swapped ? EKeys::Gamepad_FaceButton_Right : EKeys::Gamepad_FaceButton_Bottom;
    const FKey No = Swapped ? EKeys::Gamepad_FaceButton_Bottom : EKeys::Gamepad_FaceButton_Right;
    auto Give = [this](const FString &Press, FKey Button) {
        ByPress.Add(Press, Button);
        ByButton.Add(Button, Press);
    };
    if (Peril)
    {
        // Both habits of the thumb go on playing. Giving up takes a third.
        Give(Space, Yes);
        ByButton.Add(No, Space);
        if (Offers.Contains(Escape))
            Give(Escape, EKeys::Gamepad_FaceButton_Top);
        return;
    }
    for (const auto &[Press, Button] : Fixed)
        Give(Press, Button);
    const bool Moves = !Ring().IsEmpty();
    if (Moves)
        ByButton.Add(Yes, RingAt);
    else
        for (const FString &Press : {Enter, FString(TEXT("Text:y")), Space})
            if (Offers.Contains(Press))
            {
                Give(Press, Yes);
                break;
            }
    if (Offers.Contains(Escape))
        Give(Escape, No);
    TArray<FKey> Spare = {EKeys::Gamepad_FaceButton_Left, EKeys::Gamepad_FaceButton_Top, EKeys::Gamepad_RightTrigger,
                          EKeys::Gamepad_LeftTrigger};
    if (DigitLast >= DigitFirst)
    {
        ByButton.Add(EKeys::Gamepad_LeftShoulder, TEXT("Digit:-1"));
        ByButton.Add(EKeys::Gamepad_RightShoulder, TEXT("Digit:1"));
        if (!ByButton.Contains(Yes))
            ByButton.Add(Yes, FString::Printf(TEXT("Text:%d"), Chosen));
    }
    else if (!PageBack.IsEmpty())
    {
        ByButton.Add(EKeys::Gamepad_LeftShoulder, PageBack);
        ByButton.Add(EKeys::Gamepad_RightShoulder, PageNext);
    }
    else
        Spare.Append({EKeys::Gamepad_RightShoulder, EKeys::Gamepad_LeftShoulder});
    auto First = [&](const FString &Press, const TArray<FKey> &Likes) {
        for (const FKey &Button : Likes)
            if (!ByButton.Contains(Button))
            {
                Give(Press, Button);
                return;
            }
    };
    auto Waits = [&](const FString &Press) {
        return Offers.Contains(Press) && !ByPress.Contains(Press) && !IsArrow(Press);
    };
    for (const FHabit &Habit : Habits())
        if (Waits(Habit.Press))
            First(Habit.Press, Habit.Likes);
    for (const FString &Press : Offers)
        if (Waits(Press))
            First(Press, Spare);
    // Going back also closes a page that has nothing else to do.
    if (Offers.Num() == 1 && !ByButton.Contains(No) && ByButton.Contains(Yes))
        ByButton.Add(No, FString(ByButton[Yes]));
}

FKey FScreen::Button(const FString &Press) const
{
    const FKey *Found = ByPress.Find(Press);
    return Found ? *Found : EKeys::Invalid;
}

bool FScreen::PlayStation() const
{
    const int Style = QuestPreferences::Value(QuestPreferences::Option::Buttons);
    return Style ? Style == 2 : SonyPad;
}

bool FScreen::TooSoon() const
{
    return Spent && !Live.ContainsByPredicate([](const FTarget &T) { return T.Kind == FTarget::EKind::Quick; });
}

void FScreen::Fire(const FString &Press, TArray<FString> &Out)
{
    TArray<FString> Keys;
    Press.ParseIntoArray(Keys, TEXT("\n"));
    Out.Append(Keys);
    Spent |= !Keys.IsEmpty();
}

void FScreen::FireSlide(TArray<FString> &Out)
{
    const FBox2D &Track = Held->Area;
    const double Part = (Pointer().X - Track.Min.X) / FMath::Max(1., Track.GetSize().X);
    const int Percent = FMath::RoundToInt(FMath::Clamp(Part, 0., 1.) * 100.);
    if (Percent == Slid)
        return;
    Slid = Percent;
    Fire(Held->Press.Replace(TEXT("%"), *FString::FromInt(Percent)), Out);
}

// True when the press only woke another kind of device. An idle controller
// that is picked up must not confirm something before its prompts appear.
bool FScreen::Wake(bool ByPad)
{
    const bool Changed = UsesController != ByPad;
    if (Changed || SwitchedAt < 0.)
        SwitchedAt = FPlatformTime::Seconds();
    if (!Changed)
        return false;
    UsesController = ByPad;
    Held.Reset();
    Hovered.Reset();
    return true;
}

void FScreen::Keyboard()
{
    // A pointer that only lies there must not mark a second row.
    Resting = true;
    // The names of the keys are printed on them, so the first press counts.
    Wake(false);
}

void FScreen::Point(FVector2D To, bool Real)
{
    // Trackpads and desks tremble. That is not somebody reaching for the mouse.
    if (Real && (UsesController || Resting) && FVector2D::Distance(To, Pixel) < 3.)
        return;
    const bool Moved = !To.Equals(Pixel, .5), Entered = Pixel.X < 0.;
    Pixel = To;
    // A window that opens under the pointer has not been touched yet.
    if (!Moved || To.X < 0. || (Real && Entered))
        return;
    PointedAt = FPlatformTime::Seconds();
    HasPointed = true;
    Resting = false;
    Wake(false);
}

bool FScreen::Mouse(FKey Key, EInputEvent Event, TArray<FString> &Out)
{
    Resting = false;
    if (Key == EKeys::ThumbMouseButton)
    {
        // The back button of a mouse, wherever the screen offers a way back.
        if (Event == IE_Pressed && !Peril && !Wake(false) && ByPress.Contains(Escape) && !TooSoon())
            Fire(Escape, Out);
        return true;
    }
    const bool Other = Key == EKeys::RightMouseButton;
    if (Key != EKeys::LeftMouseButton && !Other)
        return false;
    if (Event == IE_Pressed || Event == IE_DoubleClick)
    {
        Held.Reset();
        const FTarget *Under = Top();
        if (Wake(false) || !Under || TooSoon())
            return true;
        Held = *Under;
        HeldAt = Pointer();
        // A list can scroll under the pointer after the first click. The
        // second one must not then open whatever took its place.
        HeldTwice = Event == IE_DoubleClick && Clicked == Under->Press;
        HeldOther = Other;
        Slid = -1;
        if (Other)
            return true;
        if (Under->Kind == FTarget::EKind::Slide)
            FireSlide(Out);
        else if (Under->Kind == FTarget::EKind::Quick || Under->Kind == FTarget::EKind::Steer)
        {
            Fire(Under->Kind == FTarget::EKind::Quick ? Under->Press : Way(HeldAt - Under->Hub), Out);
            Held.Reset();
        }
    }
    else if (Event == IE_Released && Held && Other == HeldOther)
    {
        const FTarget Was = *Held;
        Held.Reset();
        const FTarget *Under = Top();
        if (Was.Kind == FTarget::EKind::Slide || TooSoon())
            return true;
        if (Was.Kind == FTarget::EKind::Swipe && !Other)
        {
            const FVector2D Swipe = Pointer() - HeldAt;
            Fire(Way(Swipe.Size() > 24. ? Swipe : HeldAt - Was.Hub), Out);
        }
        // Leaving the button, or finding another screen under it, cancels.
        // Somebody in the picture may walk on while the pointer stays.
        else if ((Under && Under->Is(Was)) || (Was.Roams && FVector2D::Distance(Pointer(), HeldAt) < 6. && Live.ContainsByPredicate([&Was](const FTarget &T) { return T.Is(Was); })))
        {
            Clicked = Was.Press;
            Fire(Other ? Was.Other : HeldTwice && !Was.Twice.IsEmpty() ? Was.Twice : Was.Press, Out);
        }
    }
    return true;
}

bool FScreen::Wheel(double Amount)
{
    // The list moves under a pointer that lies still. It must not mark a second row.
    Resting = true;
    if (Wake(false) || !CanScroll)
        return true;
    // A wheel clicks in whole steps and a trackpad glides in small ones.
    if (Amount * WheelStored < 0.)
        WheelStored = 0.;
    WheelStored = FMath::Clamp(WheelStored + Amount, -4., 4.);
    return true;
}

bool FScreen::Holds(const FString &Heading) const
{
    return Heading == Up || Heading == Down ? CanHoldVertical : CanHoldHorizontal;
}

void FScreen::Move(const FString &Heading, TArray<FString> &Out)
{
    const auto Places = Ring();
    const auto *At = Places.FindByPredicate([this](const FTarget *T) { return T->Press == RingAt; });
    if (!At)
    {
        Out.Add(Heading);
        return;
    }
    // The first press shows where the focus is, unless it is on screen already.
    if (!RingShown() && (Heading == Left || Heading == Right))
    {
        RingMoved = true;
        return;
    }
    const FVector2D From = (*At)->Area.GetCenter();
    const FVector2D Ahead = Heading == Up ? FVector2D(0, -1) : Heading == Down ? FVector2D(0, 1)
                            : Heading == Left ? FVector2D(-1, 0) : FVector2D(1, 0);
    const FVector2D Aside(Ahead.Y, Ahead.X);
    const FTarget *Best = nullptr, *Around = nullptr;
    double Nearest = 0., Farthest = 0.;
    for (const FTarget *T : Places)
    {
        const FVector2D Gap = T->Area.GetCenter() - From;
        const double Along = Gap | Ahead, Off = FMath::Abs(Gap | Aside);
        if (Along > 1. && (!Best || Along + Off * 3. < Nearest))
        {
            Best = T;
            Nearest = Along + Off * 3.;
        }
        // Past the end of a row, start again at its other end.
        if (Along < -1. && Off < (*At)->Area.GetSize().Y * .5 && Along < Farthest)
        {
            Around = T;
            Farthest = Along;
        }
    }
    const bool Level = Heading == Left || Heading == Right;
    // Keep to the row while something is left in it.
    if (Level && Best && FMath::Abs((Best->Area.GetCenter() - From).Y) > (*At)->Area.GetSize().Y * .5)
        Best = nullptr;
    if (!Best && Level)
        Best = Around;
    if (!Best)
    {
        if (!Level)
            Out.Add(Heading);
        return;
    }
    RingAt = Best->Press;
    RingMoved = true;
    Assign();
}

bool FScreen::Travel(const FString &KeyName, TArray<FString> &Out)
{
    if (WasTyping || Ring().IsEmpty())
        return false;
    if (KeyName == Left || KeyName == Right || ((KeyName == Up || KeyName == Down) && RingShown()))
    {
        Move(KeyName, Out);
        return true;
    }
    if (KeyName == Enter && RingShown())
    {
        Fire(RingAt, Out);
        return true;
    }
    return false;
}

void FScreen::Know(const FSource &From)
{
    PadDevice = From.Device;
    if (!From.Model.IsEmpty())
        SonyPad = From.Model.Contains(TEXT("PS4")) || From.Model.Contains(TEXT("PS5")) ||
                  From.Model.Contains(TEXT("DualS"));
}

bool FScreen::Pad(FKey Key, EInputEvent Event, const FSource &From, TArray<FString> &Out)
{
    if (!Key.IsGamepadKey())
        return false;
    // The engine turns the stick into buttons at a quarter of its travel.
    // Stick() reads the real position instead.
    for (const FKey &Virtual : {EKeys::Gamepad_LeftStick_Up, EKeys::Gamepad_LeftStick_Down, EKeys::Gamepad_LeftStick_Left,
                                EKeys::Gamepad_LeftStick_Right, EKeys::Gamepad_RightStick_Up, EKeys::Gamepad_RightStick_Down,
                                EKeys::Gamepad_RightStick_Left, EKeys::Gamepad_RightStick_Right})
        if (Key == Virtual)
            return true;
    if (Event != IE_Pressed && Event != IE_Repeat)
        return true;
    Know(From);
    if (Event == IE_Pressed && Wake(true))
        return true;
    const FString Heading = Key == EKeys::Gamepad_DPad_Up      ? Up
                            : Key == EKeys::Gamepad_DPad_Down  ? Down
                            : Key == EKeys::Gamepad_DPad_Left  ? Left
                            : Key == EKeys::Gamepad_DPad_Right ? Right
                                                               : FString();
    if (!Heading.IsEmpty())
    {
        if (Event == IE_Pressed || Holds(Heading))
            Move(Heading, Out);
        return true;
    }
    if (Event != IE_Pressed || TooSoon())
        return true;
    if (const FString *Press = ByButton.Find(Key))
    {
        FString Step;
        if (Press->Split(TEXT("Digit:"), nullptr, &Step))
        {
            const int Count = DigitLast - DigitFirst + 1;
            Chosen = DigitFirst + (Chosen - DigitFirst + FCString::Atoi(*Step) + Count) % Count;
            Assign();
        }
        else
            Fire(FString(*Press), Out);
    }
    else if (Key == EKeys::Gamepad_Special_Right)
        Out.Add(TEXT("Menu:Start"));
    return true;
}

bool FScreen::Stick(FKey Axis, double Amount, const FSource &From, TArray<FString> &Out)
{
    if (Axis == EKeys::Gamepad_LeftX)
        StickX = Amount;
    else if (Axis == EKeys::Gamepad_LeftY)
        StickY = Amount;
    else
        return Axis.IsGamepadKey();
    const double Rest = QuestPreferences::Value(QuestPreferences::Option::Stick) * .01, Reach = FMath::Min(Rest + .2, .9);
    const double Strong = FMath::Max(FMath::Abs(StickX), FMath::Abs(StickY));
    const double Weak = FMath::Min(FMath::Abs(StickX), FMath::Abs(StickY));
    if (Strong < Rest)
        StickWay.Reset();
    // A diagonal keeps the direction it had, so it cannot flicker between two.
    else if (const FString Heading = Way({StickX, -StickY}); Strong >= Reach && Heading != StickWay && Strong > Weak * 1.25)
    {
        Know(From);
        StickWay = Heading;
        StickAt = FPlatformTime::Seconds() + .36;
        if (!Wake(true))
            Move(Heading, Out);
    }
    return true;
}

void FScreen::Tick(double Now, TArray<FString> &Out)
{
    if (!StickWay.IsEmpty() && Now >= StickAt && UsesController)
    {
        StickAt = Now + .1;
        if (Holds(StickWay))
            Move(StickWay, Out);
    }
    if (FMath::Abs(WheelStored) >= 1. && Now - WheelAt >= .035)
    {
        Out.Add(WheelStored > 0. ? Up : Down);
        WheelStored -= FMath::Sign(WheelStored);
        WheelAt = Now;
    }
    if (Held && Held->Kind == FTarget::EKind::Slide && !HeldOther)
        FireSlide(Out);
}

void FScreen::Release()
{
    Held.Reset();
    StickWay.Reset();
    StickX = StickY = WheelStored = 0.;
}

bool FScreen::Lost(FInputDeviceId Device)
{
    if (!UsesController || Device != PadDevice)
        return false;
    Release();
    Wake(false);
    return true;
}

EMouseCursor::Type FScreen::Cursor() const
{
    if (UsesController || (CanRest && FPlatformTime::Seconds() - PointedAt > 2.))
        return EMouseCursor::None;
    return Hovered && !CanRest ? EMouseCursor::Hand : EMouseCursor::Default;
}
} // namespace QuestControls

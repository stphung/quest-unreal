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
    if (Is({TEXT("Digits")}))
        return {{TEXT("Previous"), TEXT("Digit:-1")}, {TEXT("Next"), TEXT("Digit:1")}};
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
    if ((Drawing && Drawing->PrintedKeys()) || QuestPreferences::StandardKeys())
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
    Labels.Reset();
    HintShown = Direct = false;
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
    else if (!Places.ContainsByPredicate([this](const FTarget *T) { return T->Press.Equals(RingAt, ESearchCase::CaseSensitive); }))
        RingAt = Places[0]->Press;
    ListActions();
    Assign();
    Spent = Waking = PadBlocked = false;
    if (!RepeatWay.IsEmpty() && !Holds(RepeatWay))
        RepeatWay.Reset();
}

FTouch FScreen::Add(const FTarget &Target)
{
    if (Muted)
        return {};
    Pending.Add(Target);
    const bool Over = Hovered && Hovered->Is(Target);
    return {Over, Over && Held && Held->Is(Target)};
}

void FScreen::Offer(const FString &Press, FKey Always, const FString &Label)
{
    if (Muted)
        return;
    Offers.AddUnique(Press);
    if (!Label.IsEmpty() && (!Labels.Contains(Press) || Labels[Press].Len() == 1))
        Labels.Add(Press, Label);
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

void FScreen::ListActions()
{
    // The road and name grid already have their own spatial focus. Timed
    // boards must receive the original input without an intervening list.
    TArray<FAction> Next;
    if (!Peril)
        GiveUp = false;
    if (UsesController && !Direct && !Peril && !Typing && Ring().IsEmpty())
    {
        auto Add = [&](const FString &Press, const FString &Label) {
            if (!Next.ContainsByPredicate([&](const FAction &A) { return A.Press == Press; }))
                Next.Add({Press, Label});
        };
        // Default to the old primary action. Never default to a destructive
        // shortcut just because it was the first one drawn.
        for (const FString &Press : {Enter, FString(TEXT("Text:y")), Space})
            if (Offers.Contains(Press))
                Add(Press, Labels.Contains(Press) ? Labels[Press] : TEXT("Choose"));
        if (DigitLast >= DigitFirst)
            for (int I = DigitFirst; I <= DigitLast; ++I)
                Add(FString::Printf(TEXT("Text:%d"), I), FString::Printf(TEXT("Place %d"), I));
        if (!PageBack.IsEmpty())
        {
            Add(PageBack, TEXT("Previous tab"));
            Add(PageNext, TEXT("Next tab"));
        }
        for (const FString &Press : Offers)
            if (!IsArrow(Press) && Press != Escape && !Press.StartsWith(TEXT("Digit:")) && Labels.Contains(Press))
                Add(Press, Labels[Press]);
        if (Next.Num() == 1 && (Next[0].Press == Enter || Next[0].Press == Space || Next[0].Press == TEXT("Text:y")))
            Next.Reset();
    }
    // If the underlying view changes, a queued confirmation must never
    // select the action that happened to replace the highlighted row.
    if (Choices != Next)
    {
        if (Selected != INDEX_NONE)
            RepeatWay.Reset();
        Selected = INDEX_NONE;
        Choices = MoveTemp(Next);
    }
}

FKey FScreen::Confirm() const
{
    return QuestPreferences::Value(QuestPreferences::Option::Confirm) ? EKeys::Gamepad_FaceButton_Right
                                                                    : EKeys::Gamepad_FaceButton_Bottom;
}

FKey FScreen::Back() const
{
    return QuestPreferences::Value(QuestPreferences::Option::Confirm) ? EKeys::Gamepad_FaceButton_Bottom
                                                                    : EKeys::Gamepad_FaceButton_Right;
}

void FScreen::Assign()
{
    Known = Offers;
    ByPress.Reset();
    ByButton.Reset();
    const FKey Yes = Confirm(), No = Back();
    auto Give = [this](const FString &Press, FKey Button) {
        ByPress.Add(Press, Button);
        ByButton.Add(Button, Press);
    };
    if (Peril)
    {
        // Both habits of the thumb go on playing. Giving up takes a third.
        Give(Space, GiveUp ? No : Yes);
        ByButton.Add(No, Space);
        if (Offers.Contains(Escape))
            Give(Escape, GiveUp ? Yes : EKeys::Gamepad_FaceButton_Top);
        if (GiveUp)
            ByButton.Add(EKeys::Gamepad_FaceButton_Top, Escape);
        return;
    }
    for (const auto &[Press, Button] : Fixed)
        Give(Press, Button);
    // Keep the submit button vacant while a name is invalid.
    if (Typing && Offers.Contains(TEXT("Tab")))
        Give(TEXT("Tab"), EKeys::Gamepad_Special_Left);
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
        Give(TEXT("Digit:-1"), EKeys::Gamepad_LeftShoulder);
        Give(TEXT("Digit:1"), EKeys::Gamepad_RightShoulder);
        if (!ByButton.Contains(Yes))
            Give(FString::Printf(TEXT("Text:%d"), Chosen), Yes);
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
        return Offers.Contains(Press) && !ByPress.Contains(Press) && !IsArrow(Press) && !Press.StartsWith(TEXT("QuestPick:"));
    };
    for (const FHabit &Habit : Habits())
        if (Waits(Habit.Press))
            First(Habit.Press, Habit.Likes);
    for (const FString &Press : Offers)
        if (Waits(Press))
            First(Press, Spare);
    if (!Choices.IsEmpty())
    {
        if (const auto *Primary = ByButton.Find(Yes))
            ByPress.Remove(*Primary);
        Give(TEXT("Pad:Actions"), Yes);
        if (Selected != INDEX_NONE)
            ByButton.Add(No, TEXT("Pad:Cancel"));
    }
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
    const double Part = (Pointer().X - Track.Min.X - Held->SlidePadding) /
                        FMath::Max(1., Track.GetSize().X - 2 * Held->SlidePadding);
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
        return Waking;
    Release();
    UsesController = ByPad;
    Waking = true;
    Hovered.Reset();
    return true;
}

bool FScreen::Keyboard()
{
    // A pointer that only lies there must not mark a second row.
    Resting = true;
    return Wake(false);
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
            FVector2D Delta = HeldAt - Under->Hub;
            // A serpent cannot reverse. Turn toward the side of the click,
            // choosing the left turn for an exact tie directly behind it.
            if (Under->Kind == FTarget::EKind::Steer && !Under->Heading.IsNearlyZero() &&
                Way(Delta) == Way(-Under->Heading))
            {
                const FVector2D Side(Under->Heading.Y, -Under->Heading.X);
                Delta = FVector2D::DotProduct(Delta, Side) < 0 ? -Side : Side;
            }
            Fire(Under->Kind == FTarget::EKind::Quick ? Under->Press : Way(Delta), Out);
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
    if (Selected != INDEX_NONE)
        return true;
    return Heading == Up || Heading == Down ? CanHoldVertical : CanHoldHorizontal;
}

void FScreen::Move(const FString &Heading, TArray<FString> &Out)
{
    if (Selected != INDEX_NONE)
    {
        const int Step = Heading == Up || Heading == Left ? -1 : 1;
        Selected = (Selected + Step + Choices.Num()) % Choices.Num();
        if (Choices.Num() > 1)
            OnFocusMoved.ExecuteIfBound();
        return;
    }
    if (Peril && UsesController)
    {
        const bool WasGivingUp = GiveUp;
        GiveUp = Heading == Right || Heading == Down;
        Assign();
        if (GiveUp != WasGivingUp)
            OnFocusMoved.ExecuteIfBound();
        PadBlocked = true;
        return;
    }
    const auto Places = Ring();
    const auto *At = Places.FindByPredicate([this](const FTarget *T) { return T->Press.Equals(RingAt, ESearchCase::CaseSensitive); });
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
    const bool Level = Heading == Left || Heading == Right;
    const FTarget *Best = nullptr, *Around = nullptr;
    double Nearest = 0., Farthest = 0.;
    for (const FTarget *T : Places)
    {
        const FVector2D Gap = T->Area.GetCenter() - From;
        const double Along = Gap | Ahead, Off = FMath::Abs(Gap | Aside);
        // Wider controls below the name grid must stay on their row even
        // when a letter in the row above is closer to the current center.
        if (Level && Off > (*At)->Area.GetSize().Y * .5)
            continue;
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
    if (!Best && Level)
        Best = Around;
    if (!Best)
    {
        if (!Level)
            Out.Add(Heading);
        return;
    }
    const bool Moved = !RingAt.Equals(Best->Press, ESearchCase::CaseSensitive);
    RingAt = Best->Press;
    RingMoved = true;
    Assign();
    if (Moved)
        OnFocusMoved.ExecuteIfBound();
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

bool FScreen::WakePad(const FSource &From)
{
    const bool Changed = PadDevice != From.Device;
    if (Changed && UsesController)
    {
        Release();
        Waking = true;
    }
    PadDevice = From.Device;
    if (Changed || !From.Model.IsEmpty())
        SonyPad = From.Model.Contains(TEXT("PS4")) || From.Model.Contains(TEXT("PS5")) ||
                  From.Model.Contains(TEXT("DualS")) || From.Model.Contains(TEXT("PlayStation"));
    return Wake(true);
}

void FScreen::Direction(const FString &Heading, FKey Button, TArray<FString> &Out)
{
    Move(Heading, Out);
    RepeatButton = Button;
    RepeatWay = Holds(Heading) ? Heading : FString();
    RepeatAt = FPlatformTime::Seconds() + .36;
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
    if (Event == IE_Released && From.Device == PadDevice)
    {
        Pressed.Remove(Key);
        if (Key == RepeatButton)
            RepeatWay.Reset();
    }
    // The D-pad and stick share one repeat clock. Native repeats can
    // arrive after a disconnect or after another device took over.
    if (Event != IE_Pressed)
        return true;
    const bool Woke = WakePad(From);
    if (Pressed.Contains(Key))
        return true;
    Pressed.Add(Key);
    if (Woke || PadBlocked)
        return true;
    const FString Heading = Key == EKeys::Gamepad_DPad_Up      ? Up
                            : Key == EKeys::Gamepad_DPad_Down  ? Down
                            : Key == EKeys::Gamepad_DPad_Left  ? Left
                            : Key == EKeys::Gamepad_DPad_Right ? Right
                                                               : FString();
    if (!Heading.IsEmpty())
    {
        Direction(Heading, Key, Out);
        return true;
    }
    RepeatWay.Reset();
    if (TooSoon())
        return true;
    if (Selected != INDEX_NONE || (!Choices.IsEmpty() && Key == Confirm()))
    {
        PadBlocked = true;
        if (Key == Confirm())
        {
            if (Selected == INDEX_NONE)
            {
                Selected = DigitLast >= DigitFirst ? Chosen - DigitFirst : 0;
                Assign();
                OnFocusMoved.ExecuteIfBound();
                return true;
            }
            Fire(Choices[Selected].Press, Out);
        }
        else if (Key != Back())
            return true;
        else
            OnFocusMoved.ExecuteIfBound();
        Selected = INDEX_NONE;
        Assign();
        return true;
    }
    if (const FString *Press = ByButton.Find(Key))
    {
        FString Step;
        if (Press->Split(TEXT("Digit:"), nullptr, &Step))
        {
            const int Count = DigitLast - DigitFirst + 1;
            Chosen = DigitFirst + (Chosen - DigitFirst + FCString::Atoi(*Step) + Count) % Count;
            Assign();
            if (Count > 1)
                OnFocusMoved.ExecuteIfBound();
        }
        else
        {
            PadBlocked = *Press == Escape || Peril;
            Fire(FString(*Press), Out);
        }
    }
    else if (Key == EKeys::Gamepad_Special_Right)
    {
        PadBlocked = true;
        Fire(TEXT("Menu:Start"), Out);
    }
    return true;
}

bool FScreen::Stick(FKey Axis, double Amount, const FSource &From, TArray<FString> &Out)
{
    if (Axis != EKeys::Gamepad_LeftX && Axis != EKeys::Gamepad_LeftY)
        return Axis.IsGamepadKey();
    FStick &Stick = Sticks.FindOrAdd(From.Device);
    FVector2D &Pos = Stick.Position;
    (Axis == EKeys::Gamepad_LeftX ? Pos.X : Pos.Y) = Amount;
    const double Rest = QuestPreferences::Value(QuestPreferences::Option::Stick) * .01, Reach = FMath::Min(Rest + .2, .9);
    const double Strong = FMath::Max(FMath::Abs(Pos.X), FMath::Abs(Pos.Y));
    const double Weak = FMath::Min(FMath::Abs(Pos.X), FMath::Abs(Pos.Y));
    if (Strong < Rest)
    {
        Stick.UntilNeutral = false;
        if (From.Device == PadDevice)
        {
            StickWay.Reset();
            if (!RepeatButton.IsValid())
                RepeatWay.Reset();
        }
    }
    // A diagonal keeps the direction it had, so it cannot flicker between two.
    else if (!Stick.UntilNeutral && Strong >= Reach && Strong > Weak * 1.25)
    {
        const FString Heading = Way({Pos.X, -Pos.Y});
        if (WakePad(From) || PadBlocked)
            Stick.UntilNeutral = true;
        else if (Heading != StickWay)
        {
            StickWay = Heading;
            Direction(Heading, EKeys::Invalid, Out);
        }
    }
    return true;
}

void FScreen::Tick(double Now, TArray<FString> &Out)
{
    if (!RepeatWay.IsEmpty() && Now >= RepeatAt && UsesController && Out.IsEmpty())
    {
        RepeatAt = Now + .1;
        Move(RepeatWay, Out);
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
    WheelStored = 0.;
    Selected = INDEX_NONE;
    GiveUp = false;
    Assign();
    Pressed.Reset();
    RepeatWay.Reset();
    StickWay.Reset();
    if (auto *Stick = Sticks.Find(PadDevice))
        Stick->UntilNeutral |= Stick->Position.GetAbsMax() >= QuestPreferences::Value(QuestPreferences::Option::Stick) * .01;
}

bool FScreen::Lost(FInputDeviceId Device)
{
    Sticks.Remove(Device);
    if (Device != PadDevice)
        return false;
    PadDevice = INPUTDEVICEID_NONE;
    SonyPad = false;
    if (!UsesController)
        return false;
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

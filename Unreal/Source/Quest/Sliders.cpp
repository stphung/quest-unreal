#include "Meadow.h"
#include "Enamel.h"
#include "Preferences.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "Layout/WidgetPath.h"
#include "Rendering/DrawElements.h"
#include "Widgets/Accessibility/SlateAccessibleWidgets.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SCanvas.h"
#include "Widgets/SViewport.h"

namespace
{
const FSliderStyle &EnamelSlider()
{
    static const FSliderStyle Style = [] {
        FSliderStyle Result = FCoreStyle::Get().GetWidgetStyle<FSliderStyle>("Slider");
        // With IndentHandle, Slate insets each endpoint by one thumb width.
        FSlateBrush Thumb = Result.NormalThumbImage;
        Thumb.ImageSize = FVector2f(12, 24);
        Result.SetNormalThumbImage(Thumb).SetHoveredThumbImage(Thumb).SetDisabledThumbImage(Thumb);
        return Result;
    }();
    return Style;
}
} // namespace

class SQuestSlider : public SSlider
{
  public:
    SLATE_BEGIN_ARGS(SQuestSlider) {}
    SLATE_END_ARGS()

    void Construct(const FArguments &, UQuestViewport *Viewport, const QuestControls::FTarget &Target)
    {
        Owner = Viewport;
        Place = Target;
        const auto &O = QuestPreferences::Find(Place.Slider);
        SSlider::Construct(SSlider::FArguments()
            .Style(&EnamelSlider()).IndentHandle(true).PreventThrottling(true)
            .MinValue(O.Low).MaxValue(O.High).StepSize(O.Step).Value(QuestPreferences::Value(O.Name))
            .RequiresControllerLock(false)
            .OnValueChanged(this, &SQuestSlider::Send));
#if WITH_ACCESSIBILITY
        SetAccessibleBehavior(EAccessibleBehavior::Custom, FText::FromString(O.Label));
#endif
    }

    void Refresh(bool Selected)
    {
        if (Place.SliderSelected != Selected)
        {
            Place.SliderSelected = Selected;
            Invalidate(EInvalidateWidgetReason::Paint);
        }
        const bool Enabled = QuestPreferences::Offered(Place.Slider);
        SetEnabled(Enabled);
        SetLocked(!Enabled);
        // Read resets and changes made by shortcuts, the controller or another page.
        SetValue(QuestPreferences::Value(Place.Slider));
    }

    void Cancel()
    {
        if (HasMouseCapture())
            FSlateApplication::Get().GetCursorUser()->ReleaseCursorCapture();
    }

    // Arrow keys, repeats, remapped shortcuts and the stick bubble to the same
    // SViewport as other rows. The menu already draws the selected row.
    FReply OnKeyDown(const FGeometry &, const FKeyEvent &) override { return FReply::Unhandled(); }
    FReply OnAnalogValueChanged(const FGeometry &, const FAnalogInputEvent &) override { return FReply::Unhandled(); }
    TOptional<bool> OnQueryShowFocus(EFocusCause) const override { return false; }

    FCursorReply OnCursorQuery(const FGeometry &, const FPointerEvent &) const override
    {
        return FCursorReply::Unhandled(); // Keep the viewport's sword during and after capture.
    }

    FReply OnMouseButtonDown(const FGeometry &Geometry, const FPointerEvent &Event) override
    {
        if (Event.GetEffectingButton() != EKeys::LeftMouseButton)
            return FReply::Unhandled();
        auto *Keys = Owner.Get();
        if (!Keys || (!Keys->Rehearsed && FPlatformTime::Seconds() - Keys->FocusAt < .1) || !Keys->Screen.BeginSlider())
            return FReply::Handled();
        const float Before = GetValue();
        FReply Reply = SSlider::OnMouseButtonDown(Geometry, Event);
        if (Before == GetValue() && !Place.SliderSelected && !Film())
            Send(Before); // Clicking the thumb alone still selects this row.
        return Reply;
    }

    FReply OnMouseButtonDoubleClick(const FGeometry &Geometry, const FPointerEvent &Event) override
    {
        return OnMouseButtonDown(Geometry, Event);
    }

    FReply OnFocusReceived(const FGeometry &, const FFocusEvent &Event) override
    {
        if (!Place.SliderSelected && !Film() && Event.GetCause() != EFocusCause::Mouse)
            Send(GetValue());
        return FReply::Handled();
    }

    void OnFocusLost(const FFocusEvent &Event) override
    {
        SSlider::OnFocusLost(Event);
        Cancel();
        if (auto *Keys = Owner.Get(); Keys && !Keys->SliderFocused())
        {
            const auto Game = Keys->GetGameViewportWidget();
            if (!Game || !Game->HasKeyboardFocus())
                Keys->LostFocus(Keys->Viewport);
        }
    }

    void CommitValue(float NewValue) override
    {
        if (!IsLocked() && FMath::IsFinite(NewValue))
        {
            // DPI transforms can put an exact half-step a few ULPs below its tie.
            const float Snapped = FMath::GridSnap(NewValue + UE_KINDA_SMALL_NUMBER, GetStepSize());
            SSlider::CommitValue(FMath::Clamp(Snapped, GetMinValue(), GetMaxValue()));
        }
    }

#if WITH_ACCESSIBILITY
    TSharedRef<FSlateAccessibleWidget> CreateAccessibleWidget() override
    {
        // UE 5.9's default accessible setter calls SetValue, which bypasses
        // CommitValue and its delegate. Edits must follow the same command path.
        struct FAccessibleSlider : FSlateAccessibleSlider
        {
            using FSlateAccessibleSlider::FSlateAccessibleSlider;
            void SetValue(const FString &Text) override
            {
                if (auto Slider = StaticCastSharedPtr<SQuestSlider>(Widget.Pin()); Slider && Text.IsNumeric())
                    Slider->CommitValue(FCString::Atof(*Text));
            }
        };
        return MakeShared<FAccessibleSlider>(SharedThis(this));
    }
#endif

    int32 OnPaint(const FPaintArgs &, const FGeometry &Geometry, const FSlateRect &, FSlateWindowElementList &Elements,
                  int32 Layer, const FWidgetStyle &, bool ParentEnabled) const override
    {
        using namespace Trials;
        const float X = GetThumbImage()->ImageSize.X;
        const float Center = Geometry.GetLocalSize().Y * .5f;
        const float Width = Geometry.GetLocalSize().X - 2 * X;
        const float Fill = Width * GetNormalizedValue();
        const C Hue = Film() || Place.SliderSelected ? Sun : Sea;
        const auto Effects = ShouldBeEnabled(ParentEnabled) ? ESlateDrawEffect::None : ESlateDrawEffect::DisabledEffect;
        auto Strip = [&](float Left, float Y, float W, float H, C Top, C Bottom) {
            FSlateDrawElement::MakeGradient(Elements, Layer++,
                Geometry.ToPaintGeometry(FVector2f(W, H), FSlateLayoutTransform(FVector2f(Left, Y))),
                {{FVector2f(0, 0), Top}, {FVector2f(W, H), Bottom}}, Orient_Horizontal, Effects);
        };
        Strip(X - 2, Center - 6, Width + 4, 12, QuestEnamel::Copper, QuestEnamel::Bronze);
        Strip(X - 1, Center - 5, Width + 2, 10, Coal, Coal);
        Strip(X, Center - 4, Width, 8, Dye(0x0d1825), Dye(0x293346));
        if (Fill > 0)
        {
            Strip(X, Center - 4, Fill, 4, Mix(Hue, Ivory, .6), Mix(Hue, Night, .16));
            Strip(X, Center, Fill, 4, Mix(Hue, Night, .45), Mix(Hue, Night, .19));
        }
        auto Diamond = [&](float R, C Color) {
            FSlateDrawElement::MakeRotatedBox(Elements, Layer++,
                Geometry.ToPaintGeometry(FVector2f(2 * R, 2 * R),
                    FSlateLayoutTransform(FVector2f(X + Fill - R, Center - R))),
                FCoreStyle::Get().GetBrush("WhiteBrush"), Effects, UE_PI * .25f, TOptional<FVector2f>(),
                FSlateDrawElement::RelativeToElement, Color);
        };
        Diamond(8, Coal);
        Diamond(6.5f, Film() ? Ivory : Place.SliderSelected ? Sun : QuestEnamel::Edge);
        return Layer - 1;
    }

    QuestControls::FTarget Place;

  private:
    TWeakObjectPtr<UQuestViewport> Owner;
    bool Film() const { return Place.Press == QuestControls::FilmSliderCommand; }

    void Send(float Level)
    {
        if (auto *Keys = Owner.Get(); Keys && Keys->Screen.Targets().ContainsByPredicate(
                [this](const auto &Target) { return Target.Is(Place); }))
        {
            Keys->Printable = false;
            Keys->Commands.Add(Place.Press.Replace(TEXT("%"), *FString::FromInt(FMath::RoundToInt(Level))));
        }
    }
};

bool UQuestViewport::SliderFocused() const
{
    return Sliders.ContainsByPredicate([](const auto &Slider) { return Slider->HasKeyboardFocus(); });
}

void UQuestViewport::SyncSliders()
{
    if (!FSlateApplication::IsInitialized())
        return;
    const auto Game = GetGameViewportWidget();
    if (!Game)
        return;
    TArray<const QuestControls::FTarget *, TInlineAllocator<4>> Visible;
    if (Screen.Selection() == INDEX_NONE)
        for (const auto &Target : Screen.Targets())
            if (!Target.Slider.IsNone())
                Visible.Add(&Target);
    if (Visible.IsEmpty() && Sliders.IsEmpty())
        return;
    if (!SliderCanvas)
    {
        // The same centered 1600 x 900 design space as Board, before platform DPI.
        AddViewportWidgetContent(SNew(SScaleBox)
            .Visibility(EVisibility::SelfHitTestInvisible).Stretch(EStretch::ScaleToFit)
            [SNew(SBox).Visibility(EVisibility::SelfHitTestInvisible).WidthOverride(1600).HeightOverride(900)
                [SAssignNew(SliderCanvas, SCanvas).Visibility(EVisibility::SelfHitTestInvisible)]]);
    }

    auto &Slate = FSlateApplication::Get();
    // Startup can leave the game viewport itself holding the cursor, even
    // with no button down. Its capture would bypass hit testing of the sliders.
    const auto User = Slate.GetCursorUser();
    if (!Visible.IsEmpty() && User->GetCursorCaptor() == Game && Slate.GetPressedMouseButtons().IsEmpty())
        User->ReleaseCursorCapture();
    // Moving between a row and the viewport does not reactivate the window.
    TGuardValue<double> PreserveFocusTime(FocusAt, FocusAt);
    bool Rebuild = Visible.Num() != Sliders.Num();
    for (int I = 0; !Rebuild && I < Visible.Num(); ++I)
        Rebuild = !Sliders[I]->Place.Is(*Visible[I]);
    if (Rebuild)
    {
        for (const auto &Slider : Sliders)
            Slider->Cancel();
        if (SliderFocused())
            Slate.SetKeyboardFocus(Game);
        SliderCanvas->ClearChildren();
        Sliders.Reset();
        for (const auto *Target : Visible)
        {
            auto Slider = SNew(SQuestSlider, this, *Target);
            SliderCanvas->AddSlot().Position(Target->Area.Min).Size(Target->Area.GetSize())[Slider];
            Sliders.Add(Slider);
        }
    }

    TSharedPtr<SQuestSlider> Selected;
    for (int I = 0; I < Sliders.Num(); ++I)
    {
        if (Screen.Controller())
            Sliders[I]->Cancel();
        Sliders[I]->Refresh(Visible[I]->SliderSelected);
        if (Visible[I]->SliderSelected && Sliders[I]->IsEnabled())
            Selected = Sliders[I];
    }
    if (Selected && !Selected->HasKeyboardFocus() && (Game->HasKeyboardFocus() || SliderFocused()))
        Slate.SetKeyboardFocus(Selected);
    else if (!Selected && SliderFocused() && (Visible.IsEmpty() || Visible[0]->Press != QuestControls::FilmSliderCommand))
        Slate.SetKeyboardFocus(Game);
}

bool UQuestViewport::TrySlider(FVector2D Place)
{
    for (const auto &Slider : Sliders)
        if (Slider->Place.Area.IsInsideOrOn(Place))
        {
            const auto Geometry = FGeometry::MakeRoot(Slider->Place.Area.GetSize(), FSlateLayoutTransform(Slider->Place.Area.Min));
            const TSet<FKey> Buttons{EKeys::LeftMouseButton};
            const FPointerEvent Press(0, Place, Place, Buttons, EKeys::LeftMouseButton, 0, FModifierKeysState());
            Slider->OnMouseButtonDown(Geometry, Press);
            return true;
        }
    return false;
}

#if !UE_BUILD_SHIPPING
bool UQuestViewport::CheckSliders()
{
    using namespace QuestPreferences;
    auto Failure = [](const TCHAR *Reason, FName Option = NAME_None) {
        UE_LOG(LogTemp, Error, TEXT("Quest slider check: %s (%s)"), Reason, *Option.ToString());
        return false;
    };
    if (Sliders.Num() != 4 || Sliders[0]->Place.Slider != Option::Master)
        return Failure(TEXT("expected four Audio sliders starting at Main"));
    for (const auto &O : Options())
    {
        if (O.Kind != EKind::Level)
            continue;
        QuestControls::FTarget Target;
        Target.Slider = O.Name;
        auto Slider = SNew(SQuestSlider, nullptr, Target);
        if (!Slider->SupportsKeyboardFocus() || Slider->GetValue() != Value(O.Name))
            return Failure(TEXT("focus support or initial preference"), O.Name);
#if WITH_ACCESSIBILITY
        const auto Accessible = Slider->CreateAccessibleWidget();
        auto *Property = Accessible->AsProperty();
        if (!Property || Accessible->GetWidgetType() != EAccessibleWidgetType::Slider ||
            Slider->GetAccessibleText().ToString() != O.Label || Property->GetMinimum() != O.Low ||
            Property->GetMaximum() != O.High || Property->GetStepSize() != O.Step)
            return Failure(TEXT("accessible role, label, range or step"), O.Name);
        Slider->SetLocked(true);
        Property->SetValue(FString::FromInt(O.Low));
        if (!Property->IsReadOnly() || Slider->GetValue() != Value(O.Name))
            return Failure(TEXT("accessible lock"), O.Name);
        Slider->SetLocked(false);
        Property->SetValue(FString::FromInt(O.High));
        if (Property->IsReadOnly() || Slider->GetValue() != O.High)
            return Failure(TEXT("accessible write"), O.Name);
#endif
        for (const float DPI : {.8f, 1.f, 1.2f, 1.5f, 2.f})
        {
            const auto Geometry = FGeometry::MakeRoot(FVector2f(244, 52), FSlateLayoutTransform(DPI, FVector2f(117, 75)));
            auto Press = [&](float X, int Expected) {
                const auto Point = Geometry.LocalToAbsolute(FVector2f(X, 26));
                const TSet<FKey> Buttons{EKeys::LeftMouseButton};
                const FPointerEvent Event(0, Point, Point, Buttons, EKeys::LeftMouseButton, 0, FModifierKeysState());
                const auto Reply = Slider->SSlider::OnMouseButtonDown(Geometry, Event);
                const bool Captured = Reply.GetMouseCaptor() == Slider;
                if (!Captured || Slider->GetValue() != Expected)
                    UE_LOG(LogTemp, Error, TEXT("Quest slider %s: scale %.2f, x %.1f, expected %d, got %.3f, capture %d"),
                           *O.Label, DPI, X, Expected, Slider->GetValue(), int(Captured));
                return Captured && Slider->GetValue() == Expected;
            };
            const int Mid = FMath::RoundToInt(float(O.Low + O.High) / (2 * O.Step)) * O.Step;
            if (!Press(12, O.Low) || !Press(122, Mid) || !Press(232, O.High) || !Press(-100, O.Low) ||
                !Press(400, O.High) || !Press(13, O.Low))
                return false;
        }
        Slider->Refresh(false);
        if (Slider->GetValue() != Value(O.Name))
            return Failure(TEXT("preference refresh"), O.Name);
    }

    // Exercise the live Slate path on this disposable Mouse probe. Keep the
    // queued commands out of the player's settings and the chime preview.
    auto &Slate = FSlateApplication::Get();
    const auto User = Slate.GetCursorUser();
    const auto Main = Sliders[0].ToSharedRef();
    FWidgetPath Path;
    if (User->HasCursorCapture())
    {
        const auto Captor = User->GetCursorCaptor();
        return Failure(TEXT("cursor already captured"), Captor ? Captor->GetType() : NAME_None);
    }
    if (!Slate.GeneratePathToWidgetUnchecked(Main, Path))
        return Failure(TEXT("missing live widget path"));
    TGuardValue<TArray<FString>> Restore(Commands, TArray<FString>());
    Slate.SetKeyboardFocus(Main);
    if (!Main->HasKeyboardFocus())
        return Failure(TEXT("Main keyboard focus"));
    const auto Geometry = Path.Widgets.Last().Geometry;
    const TSet<FKey> Buttons{EKeys::LeftMouseButton};
    auto Event = [&](float X) {
        const auto Point = Geometry.LocalToAbsolute(FVector2f(X, 26));
        return FPointerEvent(FSlateApplication::CursorPointerIndex, Point, Point, Buttons,
                             EKeys::LeftMouseButton, 0, FModifierKeysState());
    };
    Main->SetValue(100);
    const auto Reply = Main->OnMouseButtonDown(Geometry, Event(122));
    if (Reply.GetMouseCaptor() != Main || !User->SetCursorCaptor(Main, Path))
        return Failure(TEXT("begin Main capture"));
    for (const float X : {123.f, 400.f, -100.f})
        Main->OnMouseMove(Geometry, Event(X));
    const auto Released = Main->OnMouseButtonUp(Geometry, Event(-100));
    User->ReleaseCursorCapture();
    Main->OnMouseMove(Geometry, Event(232));
    const TArray<FString> Drag{TEXT("Menu:Set:MasterVolume:50"), TEXT("Menu:Set:MasterVolume:100"),
                               TEXT("Menu:Set:MasterVolume:0")};
    if (!Released.ShouldReleaseMouse() || Commands != Drag)
    {
        UE_LOG(LogTemp, Error, TEXT("Quest slider release %d, %d commands, size %s"),
               int(Released.ShouldReleaseMouse()), Commands.Num(), *FVector2D(Geometry.GetLocalSize()).ToString());
        return Failure(TEXT("drag outside, duplicate movement or release"));
    }
    if (!User->SetCursorCaptor(Main, Path))
        return Failure(TEXT("second Main capture"));
    Slate.SetKeyboardFocus(Sliders[1]);
    const bool Moved = !Main->HasMouseCapture() && Sliders[1]->HasKeyboardFocus();
    Slate.SetKeyboardFocus(Main);
    Main->Refresh(true);
    if (!Moved || !Main->HasKeyboardFocus() || Main->GetValue() != Value(Option::Master))
        return Failure(TEXT("capture cancellation and focus return"));
    UE_LOG(LogTemp, Display, TEXT("Quest sliders checked ranges, drag, release and focus, accessibility %d"), WITH_ACCESSIBILITY);
    return true;
}
#endif

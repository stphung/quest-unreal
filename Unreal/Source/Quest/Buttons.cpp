#include "Enamel.h"

namespace QuestEnamel
{
using namespace Trials;
using QuestControls::FCap;
using QuestControls::FScreen;
using QuestControls::FTouch;

namespace
{
// A raised plate with room for words. A keycap is the same casting, smaller.
void Plaque(Board &B, double X, double Y, double W, double H, bool Primary, bool Dim, FTouch Touch)
{
    const C Lit = Dim ? Dye(0x35465a) : Primary || Touch.Over ? High : Edge;
    const C Top = Dim          ? Dye(0x1b2838)
                  : Touch.Down ? Mix(Primary ? Garnet : Dye(0x24384a), Coal, .5)
                  : Primary    ? Mix(Garnet, Ruby, Touch.Over ? .38 : .1)
                  : Touch.Over ? Dye(0x4a6680)
                               : Dye(0x2f4459);
    const C Low = Dim ? Night : Primary ? Dye(0x3c1522) : Dye(0x121c2a);
    auto Plate = [&](double Pad, C Hi, C Lo) {
        const double L = X - Pad, R = X + W + Pad, T = Y - H * .5 - Pad, D = Y + H * .5 + Pad, Cut = 7. + Pad * .5;
        B.Fade(L + Cut, T, R - L - 2 * Cut, D - T, Hi, Lo);
        for (double S : {-1., 1.})
        {
            const double End = S > 0 ? L : R, Seam = End + Cut * S;
            Plane(B, {End, T + Cut}, {Seam, T}, {Seam, D}, {End, D - Cut}, Hi, Lo);
        }
    };
    if (Touch.Over && !Dim)
        B.Light({X + W * .5, Y}, W * .62, H * 1.05, A(Primary ? Ruby : Sun, .2));
    Plate(4, A(Coal, .9), A(Coal, .9));
    Plate(2.4, Lit, Dim ? Night : Bronze);
    Plate(.8, Coal, Coal);
    Plate(0, Top, Low);
    B.Box(X + 8, Y - H * .5 + 1, W - 16, 1.6, A(Ivory, Dim ? .06 : Touch.Down ? .08 : .27));
}

void Badge(Board &B, double X, double Y, double W, double H, const FString &Key, double Size, bool Dim)
{
    B.Fade(X, Y - H * .5, W, H, A(Coal, .74), A(Coal, .5));
    B.Box(X, Y + H * .5 - 1.4, W, 1.4, A(Dim ? Mute : Brass, .6));
    B.Text(Key, X + W * .5, Y, Size, Dim ? A(Mute, .5) : Dye(0xe9c98d), true, true, W - 4);
}
} // namespace

// Drawn, not loaded, so they stay sharp at any size.
void Glyph(Board &B, FKey Button, P Q, double R)
{
    const auto *Screen = FScreen::Painting();
    const bool Sony = Screen && Screen->PlayStation();
    const FKey Faces[] = {EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Right,
                          EKeys::Gamepad_FaceButton_Left, EKeys::Gamepad_FaceButton_Top};
    for (int I = 0; I < 4; ++I)
    {
        if (Button != Faces[I])
            continue;
        const C Xbox[] = {Dye(0x6fd08a), Dye(0xf07a63), Dye(0x6bb4f2), Dye(0xf4cd5b)};
        const C Shapes[] = {Dye(0x92b8f5), Dye(0xf58a86), Dye(0xf0a3d6), Dye(0x7fdcb4)};
        const C Hue = Sony ? Shapes[I] : Xbox[I];
        B.Disc(Q, R + 2.6, Coal, 36);
        Band(B, Q, R + 1.4, 2.2, Edge, 36);
        B.Disc(Q, R - 1, Mix(Hue, Night, .84), 36);
        B.Light(Q - P(0, R * .4), R * .8, R * .5, A(Hue, .22));
        if (!Sony)
        {
            const TCHAR *Names[] = {TEXT("A"), TEXT("B"), TEXT("X"), TEXT("Y")};
            B.Text(Names[I], Q.X, Q.Y, R * 1.3, Hue, true);
        }
        else if (I == 0)
        {
            B.Line(Q.X - R * .42, Q.Y - R * .42, Q.X + R * .42, Q.Y + R * .42, Hue, 2.4);
            B.Line(Q.X + R * .42, Q.Y - R * .42, Q.X - R * .42, Q.Y + R * .42, Hue, 2.4);
        }
        else if (I == 1)
            B.Ring(Q, R * .48, Hue, 2.4, 28);
        else
        {
            TArray<P> Points = I == 2 ? TArray<P>{{-.42, -.42}, {.42, -.42}, {.42, .42}, {-.42, .42}}
                                      : TArray<P>{{0, -.54}, {.52, .36}, {-.52, .36}};
            for (int J = 0; J < Points.Num(); ++J)
                B.Stroke(Q + Points[J] * R, Q + Points[(J + 1) % Points.Num()] * R, Hue, 2.4);
        }
        return;
    }
    if (Button == EKeys::Gamepad_DPad_Up)
    {
        for (int Pass = 0; Pass < 2; ++Pass)
        {
            const double Arm = R * (Pass ? .95 : 1.1), Half = R * (Pass ? .3 : .44);
            const C Ink = Pass ? Dye(0xc9d6de) : Coal;
            B.Box(Q.X - Arm, Q.Y - Half, Arm * 2, Half * 2, Ink);
            B.Box(Q.X - Half, Q.Y - Arm, Half * 2, Arm * 2, Ink);
        }
        B.Disc(Q, R * .2, Iron, 14);
        return;
    }
    FString Name;
    const TPair<FKey, const TCHAR *> Rest[] = {
        {EKeys::Gamepad_LeftShoulder, Sony ? TEXT("L1") : TEXT("LB")}, {EKeys::Gamepad_RightShoulder, Sony ? TEXT("R1") : TEXT("RB")},
        {EKeys::Gamepad_LeftTrigger, Sony ? TEXT("L2") : TEXT("LT")},  {EKeys::Gamepad_RightTrigger, Sony ? TEXT("R2") : TEXT("RT")},
        {EKeys::Gamepad_Special_Left, TEXT("")},                       {EKeys::Gamepad_Special_Right, TEXT("")}};
    for (const auto &Pair : Rest)
        if (Button == Pair.Key)
            Name = Pair.Value;
    const double W = R * 1.25, H = R * .82;
    B.Fade(Q.X - W - 1.6, Q.Y - H - 1.6, 2 * W + 3.2, 2 * H + 3.2, Edge, Bronze);
    B.Fade(Q.X - W, Q.Y - H, 2 * W, 2 * H, Dye(0x35485c), Night);
    if (!Name.IsEmpty())
        B.Text(Name, Q.X, Q.Y, FMath::Max(15., R), Ivory, true, true, 2 * W - 4);
    else if (Sony && Button == EKeys::Gamepad_Special_Left)
        B.Box(Q.X - W * .75, Q.Y - H * .54, W * 1.5, H * 1.08, Dye(0xc9d6de));
    else if (Button == EKeys::Gamepad_Special_Right)
        for (int I = -1; I <= 1; ++I)
            B.Line(Q.X - R * .5, Q.Y + I * R * .34, Q.X + R * .5, Q.Y + I * R * .34, Ivory, 2);
    else
        for (double S : {-.24, .24})
        {
            B.Box(Q.X + (S - .3) * R, Q.Y + (S - .24) * R, R * .6, R * .48, Dye(0xc9d6de));
            B.Box(Q.X + (S - .18) * R, Q.Y + (S - .12) * R, R * .36, R * .24, Iron);
        }
}

void Buttons(Board &B, const TArray<FPrompt> &Items, double X, double Y, double Size, C Ink, bool Center, double Max)
{
    auto *Screen = FScreen::Painting();
    const bool Pad = Screen && Screen->Controller();
    struct FPart
    {
        const FPrompt *From;
        TArray<FCap> Caps;
        TArray<FKey> Symbols;
        bool Small = false; // Keys that move something, beside a plain label.
        double Badge = 0., Label = 0., W = 0.;
    };
    TArray<FPart> Parts;
    const FPrompt Actions{TEXT("Pad:Actions"), TEXT("Actions")};
    const double H = FMath::Clamp(Size * 2.3, 34., 48.), Fine = FMath::Max(15., Size * .8);
    const double Gap = Pad ? 30. : 14.;
    double Total = 0.;
    TArray<const FPrompt *> Row;
    for (const FPrompt &Item : Items)
    {
        if (Pad && !Screen->HintShown && Screen->Button(Actions.Key).IsValid() &&
            (Item.Key == TEXT("Esc") || Item.Key == TEXT("Enter")))
        {
            Row.Add(&Actions);
            Screen->HintShown = true;
        }
        Row.Add(&Item);
    }
    for (const FPrompt *Prompt : Row)
    {
        const FPrompt &Item = *Prompt;
        FPart Part;
        Part.From = &Item;
        if (Prompt == &Actions)
            Part.Caps.Add({Item.Label, Item.Key});
        else
            Part.Caps = QuestControls::Caps(Item.Key);
        Part.Small = Part.Caps.Num() > 1 || (Part.Caps.Num() && Part.Caps[0].Arrow());
        if (Screen && Item.Enabled && Prompt != &Actions)
            for (const FCap &Cap : Part.Caps)
            {
                FString Label = Item.Label.IsEmpty() ? Cap.Text : Item.Label;
                if (Cap.Digit() && Part.Caps.Num() > 1)
                    Label += TEXT(" ") + Cap.Text;
                Screen->Offer(Cap.Press, EKeys::Invalid, Label);
            }
        Part.Label = Item.Label.IsEmpty() ? 0. : B.TextWidth(Item.Label, Size, true);
        if (Pad)
        {
            for (const FCap &Cap : Part.Caps)
            {
                FKey Symbol = Screen->Button(Cap.Press);
                if (Cap.Arrow())
                    Symbol = !Screen->Turns(Cap.Press) ? EKeys::Gamepad_DPad_Up
                             : Cap.Press == TEXT("Left") ? EKeys::Gamepad_LeftShoulder
                                                         : EKeys::Gamepad_RightShoulder;
                if (Symbol.IsValid())
                    Part.Symbols.AddUnique(Symbol);
            }
            // An unavailable action still says that it exists.
            if (Part.Symbols.IsEmpty() && Item.Enabled)
                continue;
            Part.W = Part.Symbols.Num() * 38. + 6. + Part.Label;
        }
        else if (Part.Small)
            Part.W = Part.Caps.Num() * 33. + 6. + Part.Label;
        else
        {
            for (const FCap &Cap : Part.Caps)
                Part.Badge = FMath::Max(H * .56, B.TextWidth(QuestControls::Caption(Cap), Fine, true) + 13.);
            Part.W = Part.Label > 0. ? Part.Badge + Part.Label + 34. : Part.Badge + 14.;
        }
        Total += Part.W + (Parts.IsEmpty() ? 0. : Gap);
        Parts.Add(MoveTemp(Part));
    }
    const double Fit = Max > 0. && Total > Max ? Max / Total : 1.;
    double Left = X - (Center ? Total * Fit * .5 : 0.);
    for (const FPart &Part : Parts)
    {
        const bool Dim = !Part.From->Enabled || Ink.A < .75f;
        const C Words = Dim ? A(Mute, .55) : Ink;
        const double W = Part.W * Fit;
        if (Pad)
        {
            if (Screen->AtForfeit() && !Part.Caps.IsEmpty() && !Part.Caps[0].Arrow() &&
                (Part.Caps[0].Press == TEXT("Escape")) == Screen->ForfeitSelected())
            {
                B.Box(Left - 7, Y - 22, W + 14, 44, Dye(0x63462c));
                B.Box(Left - 7, Y + 20, W + 14, 2, Sun);
            }
            double At = Left + 16 * Fit;
            for (const FKey &Symbol : Part.Symbols)
            {
                Glyph(B, Symbol, {At, Y}, 15 * FMath::Max(.8, Fit));
                At += 38 * Fit;
            }
            B.Text(Part.From->Label, At - 10 * Fit, Y, Size, Words, false, true, Part.Label * Fit + 1);
        }
        else if (Part.Small)
        {
            double At = Left;
            for (const FCap &Cap : Part.Caps)
            {
                const FTouch Touch = Dim ? FTouch() : B.Touch({FBox2D(P(At - 3, Y - 19), P(At + 30 * Fit, Y + 19)), Cap.Press});
                Keycap(B, At + 1, Y + (Touch.Down ? 1.5 : 0.), 27 * Fit, Touch.Over, Dim, .8);
                B.Text(QuestControls::Caption(Cap), At + 1 + 13.5 * Fit, Y, Fine, Dim ? Words : Ivory, true, true, 24 * Fit);
                At += 33 * Fit;
            }
            B.Text(Part.From->Label, At + 4 * Fit, Y, Size, A(Words, Words.A * .85), false, true, Part.Label * Fit + 1);
        }
        else
        {
            FTouch Touch;
            if (Screen && !Dim && Part.Caps.Num())
                Touch = Screen->Add({FBox2D(P(Left - 3, Y - H * .5 - 3), P(Left + W + 3, Y + H * .5 + 3)), Part.Caps[0].Press});
            const double At = Y + (Touch.Down ? 1.5 : 0.);
            Plaque(B, Left, At, W, H, Part.From->Primary && !Dim, Dim, Touch);
            double Text = Left + 15 * Fit;
            if (Part.Caps.Num())
            {
                Badge(B, Left + 7 * Fit, At, Part.Badge * Fit, H - 14, QuestControls::Caption(Part.Caps[0]), Fine, Dim);
                Text = Left + (Part.Badge + 18) * Fit;
            }
            B.Text(Part.From->Label, Text, At, Size, Dim ? Words : Part.From->Primary ? Dye(0xffeec4) : Words, false, true,
                   Part.Label * Fit + 1);
        }
        Left += W + Gap * Fit;
    }
}

// Only authored command strips come here. Player names, chat and other
// content that happens to contain brackets remain ordinary text.
void Prompts(Board &B, const FString &Controls, double X, double Y, double Size, C Ink, bool Center, double Max)
{
    TArray<FPrompt> Items;
    int At = 0;
    while (At < Controls.Len() && Controls[At] == '[')
    {
        const int End = Controls.Find(TEXT("]"), ESearchCase::CaseSensitive, ESearchDir::FromStart, At + 1);
        if (End <= At + 1)
            break;
        const int Next = Controls.Find(TEXT("["), ESearchCase::CaseSensitive, ESearchDir::FromStart, End + 1);
        const FString Key = Controls.Mid(At + 1, End - At - 1);
        At = Next == INDEX_NONE ? Controls.Len() : Next;
        Items.Add({Key, Controls.Mid(End + 1, At - End - 1).TrimStartAndEnd(), Ink.A >= .75f, Key == TEXT("Enter")});
    }
    if (At != Controls.Len() || Items.IsEmpty())
        B.Text(Controls, X, Y, Size, Ink, Center, true, Max);
    else
        Buttons(B, Items, X, Y, Size, Ink, Center, Max);
}
} // namespace QuestEnamel

namespace Trials
{
QuestControls::FTouch Board::Touch(const QuestControls::FTarget &Target)
{
    auto *Screen = QuestControls::FScreen::Painting();
    if (!Screen)
        return {};
    const auto State = Screen->Add(Target);
    if (!Target.Slider.IsNone())
        return State; // The slider paints its own feedback inside the selected ribbon.
    const bool Focused = Target.Ring && Screen->Focused(Target.Press);
    if (State.Over || Focused)
    {
        const P Size = Target.Area.GetSize(), Q = Target.Area.Min;
        Box(Q.X, Q.Y, Size.X, Size.Y, State.Down ? A(Coal, .22) : A(Sun, .07));
        // A dark line outside the gold one keeps it clear on pale wood.
        for (double Side : {0., 1.})
        {
            Box(Q.X - 1.6, Q.Y - 1.6 + Side * (Size.Y + 1.6), Size.X + 3.2, 1.6, A(Coal, .6));
            Box(Q.X - 1.6 + Side * (Size.X + 1.6), Q.Y, 1.6, Size.Y, A(Coal, .6));
        }
        for (double Side : {0., 1.})
        {
            Box(Q.X, Q.Y + Side * (Size.Y - 1.6), Size.X, 1.6, A(Sun, .8));
            Box(Q.X + Side * (Size.X - 1.6), Q.Y, 1.6, Size.Y, A(Sun, .8));
        }
    }
    return State;
}

QuestControls::FTouch Board::Touch(double X, double Y, double W, double H, const FString &Press)
{
    return Touch({FBox2D(P(X, Y), P(X + W, Y + H)), Press});
}

QuestControls::FTouch Board::Pick(const TCHAR *Area, int Row, int Column, double X, double Y, double W, double H,
                                  const FString &Key, const FString &Other, const FString &Twice)
{
    const FString Place = FString::Printf(TEXT("QuestPick:%s:%d,%d"), Area, Row, Column);
    auto With = [&Place](const FString &K) { return Place + TEXT(":") + K; };
    return Touch({FBox2D(P(X, Y), P(X + W, Y + H)), Key.IsEmpty() ? Place : With(Key),
                  Other.IsEmpty() ? FString() : With(Other), Twice.IsEmpty() ? FString() : With(Twice)});
}

void Board::Scrolling()
{
    if (auto *Screen = QuestControls::FScreen::Painting())
    {
        Screen->Repeat(true, false);
        Screen->Scroll();
    }
}

void Board::Cover()
{
    if (auto *Screen = QuestControls::FScreen::Painting())
        Screen->Cover();
}

bool Board::Playable() const
{
    return S(TEXT("outcome")).IsEmpty() && !B(TEXT("forfeit")) && !B(TEXT("waiting")) && !B(TEXT("ai")) &&
           !D.HasField(TEXT("alert"));
}

void Board::Squares(int Rows, int Cols, P Corner, double Step, const FString &Key, const FString &Other)
{
    if (!Playable())
        return;
    if (auto *Screen = QuestControls::FScreen::Painting())
        Screen->Repeat(true, true);
    for (int Row = 0; Row < Rows; ++Row)
        for (int Col = 0; Col < Cols; ++Col)
            Pick(TEXT("square"), Row, Col, Corner.X + Col * Step, Corner.Y + Row * Step, Step, Step, Key, Other);
}

void Board::Field(double X, double Y, double W, double H, QuestControls::FTarget::EKind How, P Hub)
{
    if (!S(TEXT("outcome")).IsEmpty() || B(TEXT("forfeit")) || D.HasField(TEXT("alert")))
        return;
    QuestControls::FTarget Target;
    Target.Area = FBox2D(P(X, Y), P(X + W, Y + H));
    Target.Press = TEXT("SpaceBar");
    Target.Kind = How;
    Target.Hub = Hub;
    if (How == QuestControls::FTarget::EKind::Steer && D.HasField(TEXT("direction")))
        Target.Heading = Pair(TEXT("direction"));
    if (auto *Screen = QuestControls::FScreen::Painting())
        Screen->Add(Target);
}
} // namespace Trials

#include "Challenges.h"
#include "CanvasItem.h"
#include "Engine/Font.h"
#include "GlobalRenderResources.h"
#include "Fonts/SlateFontInfo.h"

namespace Trials
{
class Lettering : public FCanvasTextItem
{
  public:
    using FCanvasTextItem::FCanvasTextItem;
    double Width() const
    {
        return GetTextSize(1.f).X;
    }
};

void Memory::Begin(const View &State, double Time, const FString &Name)
{
    if (Tag != Name || !Last)
    {
        *this = Memory{};
        Start = Time;
        Tag = Name;
        Pulse = -10;
        End = 0;
        State->TryGetNumberField(TEXT("score"), Points);
        State->TryGetNumberField(TEXT("lives"), Stock);
    }
    int Total = Points, Left = Stock;
    State->TryGetNumberField(TEXT("score"), Total);
    State->TryGetNumberField(TEXT("lives"), Left);
    if (Total > Points)
    {
        Gain = Total - Points;
        Pulse = Time;
    }
    if (Left < Stock)
        Lost = Time;
    Points = Total;
    Stock = Left;
    FString Outcome;
    if (State->TryGetStringField(TEXT("outcome"), Outcome) && !Outcome.IsEmpty() && !End)
        End = Time;
    if (Last != State)
        Change = Time;
    Last = State;
}

Board::Board(UCanvas *CanvasIn, UFont *Font, const View &State, Memory &Record, double Clock,
             double TickDuration, const TCHAR *Section)
    : Canvas(CanvasIn), Face(Font), D(*State), History(Record), Now(Clock), TickSeconds(TickDuration),
      Kind(Section ? FString(Section) : D.GetStringField(TEXT("kind"))), Accent(Sea)
{
    Scale = FMath::Min(Canvas->SizeX / 1600., Canvas->SizeY / 900.);
    Origin = {(Canvas->SizeX - 1600 * Scale) * .5, (Canvas->SizeY - 900 * Scale) * .5};
    History.Begin(State, Clock, Kind);
    Batch.Reserve(3500);
}

double Board::N(const TCHAR *K, double Default) const
{
    double V;
    return D.TryGetNumberField(K, V) ? V : Default;
}
bool Board::B(const TCHAR *K) const
{
    bool V = false;
    D.TryGetBoolField(K, V);
    return V;
}
FString Board::S(const TCHAR *K) const
{
    FString V;
    D.TryGetStringField(K, V);
    return V;
}
const List &Board::L(const TCHAR *K) const
{
    const List *V = nullptr;
    static const List Empty;
    return D.TryGetArrayField(K, V) ? *V : Empty;
}
P Board::Pair(const TCHAR *K, P Missing) const
{
    const auto &V = L(K);
    return V.Num() >= 2 ? P(V[0]->AsNumber(), V[1]->AsNumber()) : Missing;
}
void Board::Flush()
{
    if (!Batch.Num())
        return;
    if (Coverage < 1)
        for (auto &T : Batch)
        {
            T.V0_Color.A *= Coverage;
            T.V1_Color.A *= Coverage;
            T.V2_Color.A *= Coverage;
        }
    FCanvasTriangleItem Item(P::ZeroVector, P::ZeroVector, P::ZeroVector, GWhiteTexture);
    Item.BlendMode = SE_BLEND_Translucent;
    Item.TriangleList = MoveTemp(Batch);
    Canvas->DrawItem(Item);
    // FCanvasTriangleItem submits its vertices synchronously. Keep the
    // allocation across layers; text still flushes in exact painter order.
    Batch = MoveTemp(Item.TriangleList);
    Batch.Reset();
}
void Board::Tri(P U, P V, P W, C C0, C C1, C C2)
{
    if (Batch.Num() >= 15000)
        Flush();
    auto &T = Batch.AddDefaulted_GetRef();
    T.V0_Pos = U * Scale + Origin;
    T.V1_Pos = V * Scale + Origin;
    T.V2_Pos = W * Scale + Origin;
    T.V0_Color = C0;
    T.V1_Color = C1;
    T.V2_Color = C2;
    T.V0_UV = T.V1_UV = T.V2_UV = P::ZeroVector;
}
void Board::Fade(double X, double Y, double W, double H, C Top, C Bottom)
{
    if (W <= 0 || H <= 0)
        return;
    Tri({X, Y}, {X + W, Y}, {X + W, Y + H}, Top, Top, Bottom);
    Tri({X, Y}, {X + W, Y + H}, {X, Y + H}, Top, Bottom, Bottom);
}
void Board::Stroke(P U, P V, C Ink, double Width)
{
    const P Dir = (V - U).GetSafeNormal();
    const P F(-Dir.Y * Width * .5, Dir.X * Width * .5);
    U -= Dir * .25;
    V += Dir * .25;
    Quad(U - F, V - F, V + F, U + F, Ink);
}
namespace
{
// Retain the exact winding, including the last point at 2 pi. Each
// resolution occupies one row of N+1 unit vectors in a triangular array.
const P *CircleRays(int Steps)
{
    constexpr int MaxSteps = 128;
    if (Steps < 1 || Steps > MaxSteps)
        return nullptr;
    static const TArray<P> Cache = [] {
        TArray<P> Points;
        Points.Reserve((MaxSteps + 1) * (MaxSteps + 2) / 2);
        Points.Add(P(1, 0)); // unused zero-segment row
        for (int Count = 1; Count <= MaxSteps; ++Count)
            for (int I = 0; I <= Count; ++I)
                Points.Add(Ray(I * Tau / Count));
        return Points;
    }();
    return Cache.GetData() + Steps * (Steps + 1) / 2;
}

void Fan(Board &Art, P Center, P Radii, C Core, C Rim, int Steps)
{
    const P *Points = CircleRays(Steps);
    P U = Center + P(Radii.X, 0);
    for (int I = 1; I <= Steps; ++I)
    {
        const P V = Center + (Points ? Points[I] : Ray(I * Tau / Steps)) * Radii;
        Art.Tri(Center, U, V, Core, Rim, Rim);
        U = V;
    }
}
} // namespace

void Board::Arc(P Center, double R, double Start, double Stop, C Ink, double Width, int Steps)
{
    const P *Points = Start == 0. && Stop == Tau ? CircleRays(Steps) : nullptr;
    P U = Points ? Points[0] : Ray(Start);
    for (int I = 1; I <= Steps; ++I)
    {
        const P V = Points ? Points[I] : Ray(Start + (Stop - Start) * I / Steps);
        Quad(Center + U * (R - Width * .5), Center + U * (R + Width * .5), Center + V * (R + Width * .5),
             Center + V * (R - Width * .5), Ink);
        U = V;
    }
}
void Board::Ellipse(P Center, double Rx, double Ry, C Ink, int Steps)
{
    Fan(*this, Center, {Rx, Ry}, Ink, Ink, Steps);
}
void Board::Light(P Center, double Rx, double Ry, C Ink, int Steps)
{
    Fan(*this, Center, {Rx, Ry}, Ink, A(Ink, 0), Steps);
}
void Board::Gem(P Center, double Width, double Height, C Ink)
{
    const P Dx(Width, 0), Dy(0, Height);
    const P Core = Center - Dx * .15 - Dy * .19;
    // A black socket needs a dim bevel. A white facet would read as
    // a filled pip in a rank track or as part of the selected icon.
    const double Sheen = .56 * Smooth(Ink.GetLuminance() * 9.);
    Tri(Core, Center - Dx, Center - Dy, A(Mix(Ink, Ivory, Sheen), Ink.A));
    Tri(Core, Center - Dy, Center + Dx, Ink);
    Tri(Core, Center + Dx, Center + Dy, A(Mix(Ink, Night, .64), Ink.A));
    Tri(Core, Center + Dy, Center - Dx, A(Mix(Ink, Night, .28), Ink.A));
}
void Board::Star(P Center, double R, C Ink)
{
    for (int I = 0; I < 4; ++I)
    {
        const P T = Ray(I * Tau / 4);
        Tri(Center + T * R, Center + Ray((I + .5) * Tau / 4) * R * .2,
            Center + Ray((I - .5) * Tau / 4) * R * .2, Ink);
    }
    Disc(Center, .18 * R, Ink, 8);
}
void Board::Text(const FString &Message, double X, double Y, double Size, C Ink, bool Center, bool Bold,
                 double Max, int Tracking)
{
    Ink.A *= Coverage;
    if (Message.IsEmpty() || Ink.A < .01)
        return;
    Flush();
    FSlateFontInfo Font(Face, FMath::Max(1, FMath::RoundToInt(Size * .75 * Scale)),
                        Bold ? TEXT("Bold") : TEXT("Regular"));
    Font.LetterSpacing = Tracking;
    Lettering Caption(Origin + P(X, Y) * Scale, FText::FromString(Message), Font, Ink);
    if (Max > 0)
    {
        const double W = Caption.Width();
        if (W > Max * Scale)
            Caption.Scale = P(Max * Scale / W);
    }
    Caption.bCentreX = Center;
    Caption.bCentreY = true;
    Caption.EnableShadow(A(Coal, Ink.A * .83), {0, 1.7 * Scale});
    Canvas->DrawItem(Caption);
}

double Board::TextWidth(const FString &Message, double Size, bool Bold) const
{
    FSlateFontInfo Font(Face, FMath::Max(1, FMath::RoundToInt(Size * .75 * Scale)),
                        Bold ? TEXT("Bold") : TEXT("Regular"));
    return Lettering(P::ZeroVector, FText::FromString(Message), Font, Ivory).Width() / Scale;
}

double Board::Wrap(const FString &Message, double X, double Y, double Size, C Ink, double Width,
                   double Height)
{
    const FSlateFontInfo Font(Face, FMath::Max(1, FMath::RoundToInt(.75 * Size * Scale)), TEXT("Regular"));
    TArray<FString> Words;
    Message.ParseIntoArrayWS(Words);
    FString Row;
    for (const auto &Word : Words)
    {
        const FString Next = Row.IsEmpty() ? Word : Row + TEXT(" ") + Word;
        if (!Row.IsEmpty() &&
            Lettering(P::ZeroVector, FText::FromString(Next), Font, Ink).Width() > Width * Scale)
        {
            Text(Row, X, Y, Size, Ink, false, false, Width);
            Row = Word;
            Y += Height;
        }
        else
            Row = Next;
    }
    if (!Row.IsEmpty())
    {
        Text(Row, X, Y, Size, Ink, false, false, Width);
        Y += Height;
    }
    return Y;
}

void Board::Frame(double X, double Y, double W, double H, C Edge)
{
    for (int I = 0; I < 3; ++I)
    {
        const double E = 10 - 4 * I;
        const C Metal = I == 0 ? Coal : I == 1 ? Edge : Dye(0x422637);
        Box(X - E, Y - E, W + 2 * E, 4, Metal);
        Box(X - E, Y + H + E - 4, W + 2 * E, 4, Metal);
        Box(X - E, Y - E, 4, H + 2 * E, Metal);
        Box(X + W + E - 4, Y - E, 4, H + 2 * E, Metal);
    }
    for (int SX : {-1, 1})
        for (int SY : {-1, 1})
        {
            const P Corner(SX == 1 ? X : X + W, SY == 1 ? Y : Y + H);
            const P U(SX, 0), V(0, SY);
            Tri(Corner - U * 8 - V * 8, Corner + U * 30 - V * 8, Corner - U * 8 + V * 30, Dye(0x533022), Edge,
                Brass);
            Stroke(Corner + U * 39 - V * 6, Corner - U * 6 - V * 6, Sun, 2);
            Stroke(Corner - U * 6 + V * 38, Corner - U * 6 - V * 6, Sun, 2);
            Stroke(Corner + U * 22 - V * 7, Corner - U * 7 + V * 22, Coal, 2);
            Gem(Corner, 9, 9, Night);
            Gem(Corner, 5, 5, Edge);
        }
}
void Board::Gauge(double X, double Y, double W, double H, double Part, C Ink)
{
    Box(X - 2, Y - 2, W + 4, H + 4, Dye(0x594237));
    Box(X - 1, Y - 1, W + 2, H + 2, Coal);
    const double Fill = W * FMath::Clamp(Part, 0., 1.);
    Fade(X, Y, Fill, H, Ink, Mix(Ink, Night, .5));
    if (Fill > 2)
        Box(X, Y, Fill, 1, A(Ivory, .78));
}
void Board::Focus(P Center, double W, double H, C Ink)
{
    for (int I : {-1, 1})
        for (int J : {-1, 1})
        {
            const P Q = Center + P(I * W * .5, J * H * .5);
            for (auto T : {P(-I, 0), P(0, -J)})
            {
                const double S = FMath::Min(W, H) * .32;
                Stroke(Q - T * 2, Q + T * S, Coal, 7);
                Stroke(Q - T * 1.4, Q + T * S, Ink, 3.5);
            }
        }
}
void Board::Medal(P Center, double R, C Ink)
{
    Light(Center, R * 1.55, R * 1.55, A(Ink, .21));
    for (int I = 0; I < 16; ++I)
    {
        double U = I * Tau / 16;
        Tri(Center + Ray(U) * R * (I % 4 == 0 ? 1.23 : 1.07), Center + Ray(U - .16) * R * .86,
            Center + Ray(U + .16) * R * .86, Brass, Sun, Brass);
    }
    Disc(Center, R, Coal, 56);
    Ring(Center, R * .97, Brass, R * .07, 56);
    Arc(Center, R * .97, 3.41, 5.43, Sun, R * .05, 28);
    Disc(Center, R * .84, Mix(Ink, Coal, .87), 48);
    Light(Center + P(0, -R * .5), R * .6, R * .48, A(Ink, .26));
    Ring(Center, R * .8, A(Ink, .36), 1.3, 48);
}
void Board::Rule(double X, double Y, double W)
{
    const P H(X + W * .5, Y);
    Line(X, Y, H.X - 11, Y, A(Brass, .67), 1.4);
    Line(H.X + 11, Y, X + W, Y, A(Brass, .67), 1.4);
    Gem(H, 6, 5, Sun);
}
void Board::Mark(double X, double Y, double W, const FString &Label, const FString &Value, C Ink)
{
    Text(Label.ToUpper(), X, Y, 16, Mute, false, true, W * .53, 72);
    Text(Value, X + W * .787, Y, 23, Ink, true, true, W * .42);
}
void Board::Lives(double X, double Y)
{
    for (int I = 0; I < N(TEXT("maxLives")); ++I)
    {
        const P Q(X + I * 32, Y);
        const bool On = I < N(TEXT("lives"));
        if (On)
            Light(Q, 25, 30, A(Ruby, .26));
        Gem(Q, 14, 19, Brass);
        Gem(Q, 11, 16, Coal);
        if (On)
            Gem(Q, 9, 13, Dye(0xff5930));
    }
}
void Board::Hints()
{
    TArray<TPair<FString, FString>> Choices;
    for (const auto &Hint : L(TEXT("hints")))
    {
        const auto Data = Hint->AsObject();
        Choices.Add({Data->GetStringField(TEXT("key")), Data->GetStringField(TEXT("label"))});
    }
    Keys(Choices);
}

void Board::Keys(const TArray<TPair<FString, FString>> &Items, const TArray<FString> &Unavailable)
{
    if (B(TEXT("forfeit")) || !S(TEXT("outcome")).IsEmpty() || D.HasField(TEXT("alert")))
        return;
    TArray<TPair<FString, FString>> All = Items;
    if (D.HasField(TEXT("outcome")) && !B(TEXT("waiting")) && Kind != TEXT("Menu") &&
        !Items.ContainsByPredicate([](const auto &Item) { return Item.Key == TEXT("Esc"); }))
    {
        // Only the four timed boards expose a launch state. Once
        // launched, the first Esc freezes play until the player chooses.
        All.Add({TEXT("Esc"), D.HasField(TEXT("waiting")) ? TEXT("Pause / forfeit") : TEXT("Forfeit")});
    }
    const double Span = FMath::Min(1390., All.Num() * 276.);
    const double W = Span / FMath::Max(All.Num(), 1);
    for (int I = 0; I < All.Num(); ++I)
    {
        const auto &Prompt = All[I];
        const double Split = 800 - Span * .5 + (I + .5) * W;
        const double KeyW = FMath::Clamp(25. + Prompt.Key.Len() * 11., 46., W * .54);
        const double X = Split - (KeyW + FMath::Min(W * .41, Prompt.Value.Len() * 10.) + 15) * .5, Y = 842;
        const bool Dim = Unavailable.Contains(Prompt.Key);
        const bool Primary = !Dim && (B(TEXT("waiting")) || I == 0);
        const C StrokeColor = Dim ? Dye(0x394359) : Primary ? Sun : Brass;
        Fade(X - 2, Y - 20, KeyW + 4, 42, StrokeColor, Dim ? Night : Dye(0x6a4426));
        Fade(X, Y - 18, KeyW, 36, Dye(0x32465c), Dye(0x101727));
        Box(X + 2, Y - 17, KeyW - 4, 2, A(Ivory, .19));
        Text(Prompt.Key, X + KeyW * .5, Y, 18,
             Dim       ? Dye(0x8e9cac)
             : Primary ? Sun
                       : Ivory,
             true, true, KeyW - 9);
        Text(Prompt.Value, X + KeyW + 13, Y, 19, Dim ? Dye(0x7e92a7) : Mute, false, false, W - KeyW - 19);
    }
}
// Break at an award boundary, never a comma inside a number. Use the
// same font measure as Text so larger or smaller viewports choose the
// same wrapping policy without reducing the whole award to fine print.
void Board::RewardText(const FString &Amount, double X, double Y, double Size, double Width, C Ink)
{
    const int Split = Amount.Find(TEXT(", +"), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
    if (Split != INDEX_NONE)
    {
        const FSlateFontInfo Font(Face, FMath::Max(1, FMath::RoundToInt(Size * .75 * Scale)), TEXT("Bold"));
        const auto Measure = [&](const FString &Part) {
            return Lettering(P::ZeroVector, FText::FromString(Part), Font, Ink).Width();
        };
        if (Measure(Amount) > Width * Scale)
        {
            const int First = Amount.Find(TEXT(", +"));
            // Three-part rewards read best when the two rank gains stay
            // together. If the first award is longer, balance the lines.
            const int Cut = First != Split && Measure(Amount.Left(Split)) > Measure(Amount.Mid(First + 2))
                                ? First
                                : Split;
            const double LineSize = FMath::Min(21., Size);
            Text(Amount.Left(Cut), X, Y - LineSize * .61, LineSize, Ink, true, true, Width);
            Text(Amount.Mid(Cut + 2), X, Y + LineSize * .61, LineSize, Ink, true, true, Width);
            return;
        }
    }
    Text(Amount, X, Y, Size, Ink, true, true, Width);
}

// Quest still owns the controls during this notification. Keep the
// playing field visible and replace the now-unavailable input legend.
void Board::LiveNotice(const FJsonObject &Notice)
{
    const C Tint = Dye(Notice.GetIntegerField(TEXT("color")));
    const auto &Hints = Notice.GetArrayField(TEXT("hints"));
    const FString Key = Hints[0]->AsObject()->GetStringField(TEXT("key"));
    const FString Badge = Notice.GetStringField(TEXT("badge"));
    const FString Sub = Notice.GetStringField(TEXT("sub"));
    FString Title = Notice.GetStringField(TEXT("title"));
    FString OfflineXP;
    if (Notice.TryGetStringField(TEXT("xp"), OfflineXP) && !OfflineXP.IsEmpty())
        Title += TEXT("    ·    +") + OfflineXP + TEXT(" XP");
    const double Pulse = .5 + .5 * sin(5 * Now);
    Fade(68, 793, 1464, 98, Mix(Tint, Dye(0x18243a), .9), Dye(0x0a1120));
    Line(68, 793, 1532, 793, A(Tint, .65), 2);
    Light({130, 841}, 87, 54, A(Tint, .18 + Pulse * .12));
    Medal({130, 841}, 32, Tint);
    Star({130, 841}, 19 + Pulse * 2, Tint);
    Gem({130, 841}, 4, 7, Ivory);
    Text((Sub + (Badge.IsEmpty() ? FString() : TEXT("    ·    ") + Badge)).ToUpper(),
         189, 822, 16, Tint, false, true, 633, 104);
    Text(Title, 188, 860, 26, Ivory, false, true, 672);
    Line(883, 810, 883, 872, A(Tint, .45), 1.4);
    Gem({883, 841}, 5, 8, Tint);
    Fade(921, 821, 249, 42, Tint, Mix(Tint, Coal, .47));
    Fade(923, 823, 245, 38, Dye(0x32465c), Night);
    Text(Key, 1045, 842, 19, Ivory, true, true, 223);
    Text(TEXT("ROUND IN PROGRESS"), 1200, 824, 15, Sun, false, true, 301, 111);
    Text(TEXT("Dismiss to regain control"), 1200, 858, 21, Ivory, false, false, 304);
}
bool DrawsBackdrop(const FString &Kind)
{
    return Kind == TEXT("Snake") || Kind == TEXT("Jezzball") || Kind == TEXT("RunicShift") ||
           Kind == TEXT("ShardFusion") || Kind == TEXT("RunicLights") || Kind == TEXT("Sudoku") ||
           Kind == TEXT("Minesweeper") || Kind == TEXT("Chess") || Kind == TEXT("Go") ||
           Kind == TEXT("Gomoku") || Kind == TEXT("Morris") || Kind == TEXT("Rune");
}

void Board::Header(const FString &Hint)
{
    // The same brass frame as the overworld, lit by the active game.
    if (Kind == TEXT("FlappyBird"))
    {
        Fade(0, 0, 1600, 173, Dye(0x071021), Dye(0x111c2b));
        Fade(0, 729, 1600, 171, Dye(0x111c2b), Dye(0x071021));
    }
    else if (Kind == TEXT("VaultWarden"))
    {
        Fade(0, 0, 1600, 165, Dye(0x071021), Dye(0x101829));
        Fade(0, 747, 1600, 153, Dye(0x101829), Dye(0x071021));
        Box(0, 164, 93, 584, Dye(0x101829));
        Box(984, 164, 616, 584, Dye(0x101829));
    }
    else if (DrawsBackdrop(Kind))
    {
        // Fill any letterbox area too. A low pool of reflected light keeps
        // the playfield legible independently of the region it was found in.
        const P Pad = Origin / FMath::Max(.001, Scale);
        Fade(-Pad.X - 1, -Pad.Y - 1, 1602 + 2 * Pad.X, 902 + 2 * Pad.Y, Dye(0x0b1929), Dye(0x0c111e));
        Light({819, 453}, 880, 588, A(Dye(0x687d99), .095));
    }
    else
        Fade(0, 0, 1600, 900, A(Dye(0x050d19), .93), A(Dye(0x0b0d1a), .955));
    Light({392, 179}, 803, 500, A(Accent, .09));
    Light({1316, 651}, 590, 559, A(Accent, .06));
    for (int I = 0; I < 95; ++I)
    {
        double X = FMath::Fmod(I * 283.73 + 26., 1600.);
        double Y = FMath::Fmod(I * 197.88 + 933. - FMath::Fmod(Now * (2 + I % 7), 900.), 900.);
        Disc({X, Y}, .7 + (I % 4) * .26, A(Sun, .17 + .13 * sin(Now * 1.8 + 9 * I)), 7);
    }
    Box(0, 0, 1600, 4, Brass);
    Box(0, 895, 1600, 5, Brass);
    Line(67, 123, 1533, 123, A(Brass, .68), 1.5);
    Line(67, 788, 1533, 788, A(Brass, .68), 1.5);
    for (int I : {0, 1})
        for (int J : {0, 1})
            Gem({67 + 1466. * I, 123 + 665. * J}, 8, 6, Sun);
    const FString Name = S(TEXT("name"));
    Text(Hint.ToUpper(), 81, 39, 15, Accent, false, true, 756, 174);
    Text(Name, 79, 81, 40, Ivory, false, true, 804);
    // Show the effective prize while playing. The result card breaks down
    // the amount a win would pay at the current level.
    const FString Outcome = S(TEXT("outcome"));
    const FString Cap = Outcome.IsEmpty() ? S(TEXT("rewardCap")) : FString();
    const FString Level = S(TEXT("difficulty")).ToUpper();
    Text(Cap.IsEmpty() ? Level : Level + TEXT("   ·   ") + Cap, 1377, 32, 16, Sun, true, true, 320,
         Cap.IsEmpty() ? 140 : 12);
    const FString Stake = Outcome.IsEmpty() ? S(TEXT("reward"))
                        : Outcome == TEXT("Win") ? TEXT("Reward ready")
                                                 : TEXT("No reward");
    RewardText(Stake, 1377, 77, 21, 320, Outcome.IsEmpty() ? Ivory : Mute);
    Line(1204, 33, 1204, 98, A(Brass, .62), 1.5);
    Gem({1204, 65}, 6, 10, Brass);
}
void Board::Side(const FString &Goal, const FString &Guide)
{
    const double X = 1074.;
    Line(1028, 156, 1028, 752, A(Brass, .62), 1.);
    Gem({1028, 155}, 6, 11, Sun);
    Gem({1028, 753}, 6, 11, Sun);
    Text(TEXT("OBJECTIVE"), X, 181, 16, Accent, false, true, 384, 130);
    const double Y = Wrap(Goal, X, 224, 25, Ivory, 413, 32);
    Rule(X, Y + 9, 413);
    Wrap(Guide, X, Y + 46, 21, Mute, 418, 29);
}

// The bridge emits a short-lived receipt only after the terminal's input
// handler has closed the round. Never award or predict anything here.
void Board::Receipt()
{
    const double Age = N(TEXT("age")), Left = N(TEXT("remaining"));
    if (Left <= 0.)
        return;
    const FString Result = S(TEXT("outcome"));
    const bool Won = Result == TEXT("Win"), Draw = Result == TEXT("Draw");
    const C Edge = Won ? Sun : Draw ? Sea : Ruby;
    const double Opacity = Smooth(Left / .46);
    const double Rise = 1. - Smooth(Age / .4);
    const double Y = 649. + 9. * Rise;
    const FString Label = Won ? TEXT("REWARD CLAIMED")
                           : B(TEXT("forfeit")) ? TEXT("FORFEITED")
                           : Draw ? TEXT("DRAW") : TEXT("DEFEAT");
    const FString Title = Label + TEXT("    /    ") + S(TEXT("name"));
    FString Details = S(TEXT("reward"));
    const FString Story = S(TEXT("message"));
    if (!Won && !Story.IsEmpty() && TextWidth(Details + TEXT("    /    ") + Story, 17, true) <= 550.)
        Details += TEXT("    /    ") + Story;
    const double TextSpan = FMath::Clamp(FMath::Max(TextWidth(Title, 17, true),
                                                    TextWidth(Details, 21, true)) + 10., 367., 550.);
    const double W = TextSpan + 107., X = 800. - W * .5;
    Fade(X - 3, Y - 38, W + 6, 80, A(Coal, Opacity * .39), A(Coal, Opacity * .65));
    Fade(X, Y - 36, W, 72, A(Mix(Night, Edge, .047), Opacity * .98), A(Night, Opacity * .98));
    for (int Sign : {-1, 1})
    {
        const double Rim = Y + Sign * 36.;
        Line(X, Rim, X + W, Rim, A(Brass, Opacity * .88), 1.6);
        for (double EndX : {X, X + W})
            Gem({EndX, Rim}, 4.6, 4.6, A(Edge, Opacity));
    }
    const P Seal(X + 43., Y);
    Light(Seal, 64, 45, A(Edge, (.1 + Rise * .19) * Opacity));
    if (Opacity > .04)
        TrialCrest(S(TEXT("kind")), Seal, (26. + 4. * Rise) * FMath::Sqrt(Opacity), false);
    if (Won && Age < .82)
    {
        const double T = Age / .82;
        for (int I = 0; I < 8; ++I)
            Star(Seal + Ray(I * Tau / 8. + T * .6) * (29. + 19. * Smooth(T)), 4.8 * (1. - T),
                 A(I % 2 ? Sun : Ivory, (1. - T) * Opacity));
    }
    Text(Title, X + 83, Y - 14, 17, A(Edge, Opacity), false, true, TextSpan);
    Text(Details, X + 83, Y + 13, 21, A(Ivory, Opacity), false, true, TextSpan);
}

void Board::Finish()
{
    const FString Result = S(TEXT("outcome"));
    const bool Forfeit = B(TEXT("forfeit")) && (Result.IsEmpty() || Result == TEXT("Loss"));
    const bool Duel = Kind == TEXT("Morris") || Kind == TEXT("Chess");
    if (Result.IsEmpty())
    {
        if (!Forfeit)
            return;
        const bool Paused = D.HasField(TEXT("waiting"));
        if (Duel || Paused)
        {
            // Duels allow moves with a concession pending. Timed games
            // freeze, then consume the resume key without a gameplay action.
            // Both need a clear view of the last position before resuming.
            const bool Thinking = B(TEXT("ai"));
            const bool NoTurn = Kind == TEXT("Chess") && !Thinking && D.HasField(TEXT("turnWhite")) &&
                                B(TEXT("white")) != B(TEXT("turnWhite"));
            Fade(68, 793, 1464, 98, Dye(0x361f2b), Dye(0x110f20));
            Line(68, 793, 1532, 793, Ruby, 2);
            TrialCrest(Kind, {132, 842}, 32, false);
            Text(Paused ? TEXT("Paused    /    Forfeit without a reward?") : TEXT("Forfeit this challenge?"),
                 192, 824, 24, Ivory, false, true, 645);
            Text(Kind == TEXT("Snake") ? TEXT("Space resumes without changing your queued turn.")
                 : Kind == TEXT("FlappyBird") ? TEXT("Space resumes without a flap. Press it again to fly.")
                 : Kind == TEXT("Jezzball") ? TEXT("Space resumes without starting a new wall.")
                 : Kind == TEXT("RunicShift") ? TEXT("Space resumes without swapping the pair.")
                 : Thinking ? TEXT("Wait for your turn to confirm or resume.")
                 : NoTurn ? TEXT("The match will end without a reward.")
                          : TEXT("Arrows and Enter still play. Forfeiting gives no reward."),
                 192, 860, 19, Mute, false, false, 647);
            if (Thinking)
                Text(TEXT("Opponent thinking…"), 1194, 842, 24, Sun, true);
            else
                for (int I : {0, 1})
                {
                    const double KeyX = 918. + I * 298.;
                    const C Edge = I ? Ruby : Sun;
                    Fade(KeyX, 820, 114, 44, Edge, Brass);
                    Fade(KeyX + 2, 822, 110, 40, Dye(0x32465c), Night);
                    Text(I ? TEXT("Esc") : TEXT("Space"), KeyX + 57, 842, 19, Edge, true);
                    Text(I ? TEXT("Forfeit") : TEXT("Resume"), KeyX + 133, 842, 23, Ivory);
                }
            return;
        }
        Box(0, 0, 1600, 900, A(Coal, .63));
        Fade(455, 320, 690, 284, Dye(0x282639), Dye(0x080e1b));
        Frame(455, 320, 690, 284, Ruby);
        TrialCrest(Kind, {800, 320}, 48, false);
        Text(TEXT("Forfeit this challenge?"), 800, 407, 39, Ivory, true);
        Text(TEXT("Your attempt will end without a reward."), 800, 464, 23, Mute, true, false, 609);
        Rule(531, 507, 538);
        Text(TEXT("[Esc]  Confirm       [Any other key]  Resume"), 800, 552, 20, Sun, true, true, 632);
        return;
    }
    const bool Won = Result == TEXT("Win"), Draw = Result == TEXT("Draw");
    const double Age = Now - History.End;
    const double Ms = N(TEXT("closeInMs"), -1);
    // Let the final move land. A key already recorded by Quest takes
    // precedence, including while the last pair of shards is sliding.
    const double Delay = Kind == TEXT("ShardFusion") && Won ? N(TEXT("slideTicks")) * TickSeconds + .17 : .17;
    // A board first seen already complete has no preceding move to play.
    const bool AtRest = History.Start == History.End;
    if (!AtRest && Age < Delay && Ms < 0.)
        return;

    // These are observations from the final board. Quest alone decides
    // the outcome, how much to award and when the next key is accepted.
    auto Number = [&](const TCHAR *Key) { return FString::FromInt(int(N(Key))); };
    auto Fraction = [](int A0, int B0) { return FString::Printf(TEXT("%d / %d"), A0, B0); };
    auto Percent = [&](const TCHAR *Key) { return FString::Printf(TEXT("%.1f%%"), N(Key)); };
    const FString Progress = Fraction(int(N(TEXT("score"))), int(N(TEXT("target"))));
    FString Reason, Note;
    TPair<FString, FString> First, Second;
    if (Kind == TEXT("FlappyBird"))
    {
        Reason = Won ? TEXT("All gates cleared") : TEXT("The clockwork bird crashed");
        First = {TEXT("Gates"), Progress};
        Second = {TEXT("Retries left"), Number(TEXT("lives"))};
    }
    else if (Kind == TEXT("Snake"))
    {
        Reason = Won ? TEXT("The last golden rune is yours") : TEXT("The serpent fell");
        if (!Won && !Forfeit && !L(TEXT("body")).IsEmpty())
        {
            const auto &Head = L(TEXT("body"))[0]->AsArray();
            const P Hit = P(Head[0]->AsNumber(), Head[1]->AsNumber()) + Pair(TEXT("direction"));
            Reason = Hit.X < 0 || Hit.Y < 0 || Hit.X >= N(TEXT("w")) || Hit.Y >= N(TEXT("h"))
                         ? TEXT("The serpent struck the wall")
                         : TEXT("The serpent bit its own body");
        }
        First = {TEXT("Runes"), Progress};
        Second = {TEXT("Length"), FString::FromInt(L(TEXT("body")).Num())};
    }
    else if (Kind == TEXT("Jezzball"))
    {
        Reason = Won ? TEXT("Chamber sealed") : TEXT("A spark shattered the wall");
        First = {TEXT("Sealed"), Percent(TEXT("score"))};
        Second = {TEXT("Target"), Percent(TEXT("target"))};
    }
    else if (Kind == TEXT("RunicShift"))
    {
        const int Above = int(N(TEXT("above")));
        Reason = Won ? TEXT("All sigils below the line")
                     : FString::Printf(TEXT("%d sigil%s above the line"), Above, Above == 1 ? TEXT("") : TEXT("s"));
        First = {TEXT("Sigils cleared"), Number(TEXT("cleared"))};
        Second = {TEXT("Matches"), Number(TEXT("matches"))};
        if (N(TEXT("peak")))
            Note = FString::Printf(TEXT("Best chain   x%.0f"), N(TEXT("peak")));
    }
    else if (Kind == TEXT("ShardFusion"))
    {
        Reason = Won ? TEXT("Target shard forged") : TEXT("No more moves remain");
        First = {TEXT("Highest shard"), Number(TEXT("highest"))};
        Second = {TEXT("Score"), Number(TEXT("score"))};
    }
    else if (Kind == TEXT("RunicLights"))
    {
        Reason = Won ? TEXT("Every rune is dark") : TEXT("Move limit reached");
        First = {TEXT("Moves"), Fraction(int(N(TEXT("moves"))), int(N(TEXT("limit"))))};
        Second = {TEXT("Par"), Number(TEXT("par"))};
        if (Won && N(TEXT("moves")) <= N(TEXT("par")))
            Note = N(TEXT("moves")) == N(TEXT("par")) ? TEXT("On par") : TEXT("Under par");
    }
    else if (Kind == TEXT("VaultWarden"))
    {
        Reason = Won ? TEXT("All crates in place") : TEXT("No restarts left");
        First = {TEXT("Crates secured"), Progress};
        Second = {TEXT("Moves"), Number(TEXT("moves"))};
    }
    else if (Kind == TEXT("Rune"))
    {
        Reason = Won ? TEXT("Sequence deciphered") : TEXT("No guesses left");
        First = {TEXT("Guesses"), Fraction(L(TEXT("guesses")).Num(), int(N(TEXT("limit"))))};
        Second = {TEXT("Rune slots"), Number(TEXT("slots"))};
    }
    else if (Kind == TEXT("Minesweeper"))
    {
        Reason = Won ? TEXT("All safe plates revealed") : TEXT("A trap detonated");
        int Revealed = 0, Total = 0;
        for (const auto &Row : L(TEXT("grid")))
            for (const auto &Cell : Row->AsArray())
            {
                Revealed += Cell->AsNumber() >= 0.;
                ++Total;
            }
        First = {TEXT("Safe plates"), Fraction(Revealed, Total - int(N(TEXT("total"))))};
        Second = {TEXT("Traps"), Number(TEXT("total"))};
    }
    else if (Kind == TEXT("Sudoku"))
    {
        Reason = Won ? TEXT("The sigil matrix is complete") : TEXT("The matrix is unfinished");
        int Given = 0, Slots = 0;
        for (const auto &Row : L(TEXT("given")))
            for (const auto &Cell : Row->AsArray())
                Cell->AsBool() ? ++Given : ++Slots;
        First = {TEXT("Your entries"), Fraction(Slots - int(N(TEXT("open"))), Slots)};
        Second = {TEXT("Fixed sigils"), FString::FromInt(Given)};
    }
    else if (Kind == TEXT("Chess"))
    {
        Reason = Draw ? TEXT("Stalemate") : TEXT("Checkmate");
        First = {TEXT("Half-moves"), Number(TEXT("count"))};
        const auto &Moves = L(TEXT("moves"));
        Second = {TEXT("Last move"), Moves.IsEmpty() ? FString(TEXT("-")) : Moves[0]->AsString()};
    }
    else if (Kind == TEXT("Go"))
    {
        Reason = Draw ? TEXT("Equal scores") : Won ? TEXT("Black leads on points") : TEXT("White leads on points");
        const P Scores = Pair(TEXT("final"));
        First = {TEXT("Black · You"), FString::FromInt(int(Scores.X))};
        Second = {TEXT("White"), FString::FromInt(int(Scores.Y))};
    }
    else if (Kind == TEXT("Gomoku"))
    {
        Reason = Draw ? TEXT("Board full. No winner.") : Won ? TEXT("Five in a row") : TEXT("White made five in a row");
        int Black = 0, White = 0;
        for (const auto &Stone : L(TEXT("pieces")))
        {
            Black += Stone->AsNumber() == 1;
            White += Stone->AsNumber() == 2;
        }
        First = {TEXT("Black stones"), FString::FromInt(Black)};
        Second = {TEXT("White stones"), FString::FromInt(White)};
    }
    else if (Kind == TEXT("Morris"))
    {
        const P OnBoard = Pair(TEXT("played"));
        Reason = Won ? (OnBoard.Y < 3 ? TEXT("The Millkeeper has too few stones") : TEXT("The Millkeeper is blocked"))
                     : (OnBoard.X < 3 ? TEXT("Fewer than three stones left") : TEXT("No legal moves remain"));
        First = {TEXT("Jade stones"), FString::FromInt(int(OnBoard.X))};
        Second = {TEXT("Ember stones"), FString::FromInt(int(OnBoard.Y))};
    }
    if (Forfeit)
        Reason = TEXT("You ended the challenge");

    // Leave the last move and the full puzzle visible. The strategy
    // tables are centered, so their result replaces the opponent panel.
    const bool Centered = Duel || Kind == TEXT("Go") || Kind == TEXT("Gomoku");
    const C Edge = Won ? Sun : Draw ? Sea : Forfeit ? Mute : Ruby;
    const double T = AtRest ? 1. : Smooth((Age - (Ms >= 0. ? 0. : Delay)) / .25);
    const double W = Centered ? 383. : 477., H = 600., X = 1526. - W, Y = 155.;
    const double CX = X + .5 * W;
    const P Crest(CX, Y + 111);
    Box(0, 125, 1600, 660, A(Coal, .13 * T));
    if (Kind != TEXT("FlappyBird"))
        Fade(X - 14, 126, 1600 - X + 14, 659, Dye(0x0d1522), Dye(0x090f1e));
    Fade(X, Y, W, H, Mix(Edge, Dye(0x172638), .92), Dye(0x080e19));
    Fade(X + 9, Y + 9, W - 18, H - 18, Dye(0x15253a), Dye(0x0a0f19));
    Frame(X, Y, W, H, Won ? Sun : Brass);
    Light(Crest, W * .5, 171., A(Edge, .12 + .13 * (1. - T)));
    // A pair of engraved wings opens behind the game's own seal.
    for (int Sign : {-1, 1})
        for (int I = 0; I < 4; ++I)
        {
            const double U = (.40 - I * .049) * W;
            const P Root = Crest + P(Sign * 47., I * 14. - 11.);
            const P Tip = Crest + P(Sign * (U - 30 * (1. - T)), I * 26. - 54. + 31. * (1. - T));
            const P Mid = Tip + P(-Sign * 17., 21.);
            Tri(Root, Tip, Mid, Mix(Edge, Coal, .69), Edge, Brass);
            Tri(Root, Mid, Root + P(0, 18), Coal, Brass, Mix(Edge, Coal, .8));
            Stroke(Root, Tip, A(Ivory, .73), 1.3);
            Stroke(Root + P(0, 18), Mid, Coal, 2.2);
        }
    if (Won)
        for (int I = 0; I < 29; ++I)
        {
            const double U = FMath::Frac(I * .531 + Age * (.35 + .024 * (I % 4)));
            const P Point = Crest + P((I % 2 ? -1. : 1.) * (64 + I * 2.8 + 22 * U), 96 - U * 190);
            Star(Point, (3 + I % 5) * sin(UE_DOUBLE_PI * U), A(I % 3 ? Sun : Ivory, .84 * T));
        }
    TrialCrest(Kind, Crest, 61. + 5. * T, Won);
    Text(Forfeit ? TEXT("Forfeited") : Won ? TEXT("Victory") : Draw ? TEXT("Draw") : TEXT("Defeat"),
         CX, Y + 221, 42, Edge, true, true, W - 60);
    Text(Reason, CX, Y + 267, 22, Ivory, true, false, W - 54);
    Rule(X + 34, Y + 303, W - 68);
    auto Stat = [&](double U, const TPair<FString, FString> &Fact) {
        Text(Fact.Key.ToUpper(), U, Y + 343, 15, Mute, true, true, W * .405, 98);
        Text(Fact.Value, U, Y + 385, 31, Ivory, true, true, W * .4);
    };
    Stat(X + .27 * W, First);
    Stat(X + .73 * W, Second);
    Line(CX, Y + 330, CX, Y + 400, A(Brass, .48), 1.4);
    Gem({CX, Y + 364}, 5, 7, Brass);
    if (!Note.IsEmpty())
    {
        if (Kind == TEXT("RunicLights"))
            for (int Sign : {-1, 1})
                Star({CX + Sign * 70., Y + 426}, 7., Sun);
        Text(Note, CX, Y + 426, 18, Kind == TEXT("RunicLights") ? Sun : Accent, true, true, W - 50);
    }
    Rule(X + 34, Y + 452, W - 68);
    if (Kind == TEXT("Rune") && Result == TEXT("Loss") && L(TEXT("answer")).Num())
    {
        // Quest only publishes an answer after it has generated a code.
        const auto &Answer = L(TEXT("answer"));
        Text(TEXT("THE SEQUENCE"), CX, Y + 485, 15, Sun, true, true, W - 50, 126);
        for (int I = 0; I < Answer.Num(); ++I)
            RuneStone({CX + (I - (Answer.Num() - 1) * .5) * 63, Y + 539}, Answer[I]->AsNumber(), 25);
    }
    else
    {
        const FString Cap = S(TEXT("rewardCap")), Basis = S(TEXT("xpBasis"));
        const FString Detail = Cap.IsEmpty() ? Basis : Basis.IsEmpty() ? Cap : Basis + TEXT("   ·   ") + Cap;
        const bool Explain = Won && !Detail.IsEmpty();
        Text(Won ? TEXT("REWARD READY") : TEXT("CHALLENGE ENDED"), CX, Y + (Explain ? 478 : 491), 16,
             Won ? Sun : Mute, true, true, W - 54, 137);
        if (Won)
            Light({CX, Y + 536}, W * .48, 58., A(Sun, .12));
        RewardText(Won ? S(TEXT("reward")) : TEXT("No reward"), CX, Y + (Explain ? 522 : 547),
                   25, W - 53, Won ? Ivory : Mute);
        if (Explain)
            Text(Detail, CX, Y + 568, 17, Cap.IsEmpty() ? Mute : Sea, true, false, W - 39);
    }

    // The first accepted key starts Quest's own cooldown. A second key
    // can dismiss the challenge only when the bridge reports zero.
    if (Ms > 0.)
    {
        const double Duration = N(TEXT("closeDelayMs"));
        Text(FString::Printf(TEXT("Continue in %.1f s"), FMath::CeilToInt(Ms / 100.) / 10.),
             800, Duration > 0. ? 828 : 842, 21, Ivory, true);
        if (Duration > 0.)
            Gauge(635, 858, 330, 7, 1. - Ms / Duration, Edge);
    }
    else
    {
        const FString Action = Ms < 0. ? TEXT("Acknowledge")
                               : Won   ? TEXT("Claim reward")
                                       : TEXT("Return to the road");
        const double KeyX = Action.Len() > 13 ? 654. : 682.;
        Fade(KeyX, 820, 98, 44, Sun, Brass);
        Fade(KeyX + 2, 822, 94, 40, Dye(0x32465c), Night);
        Text(TEXT("Enter"), KeyX + 49, 842, 20, Sun, true);
        Text(Action, KeyX + 116, 842, 22, Ivory);
    }
}

bool Board::Paint()
{
    if (Kind == TEXT("FlappyBird"))
        Skyward();
    else if (Kind == TEXT("Snake"))
        Serpent();
    else if (Kind == TEXT("Jezzball"))
        Breach();
    else if (Kind == TEXT("RunicShift"))
        Surge();
    else if (Kind == TEXT("ShardFusion"))
        Tiles();
    else if (Kind == TEXT("RunicLights"))
        Lights();
    else if (Kind == TEXT("Sudoku"))
        Matrix();
    else if (Kind == TEXT("Minesweeper"))
        Traps();
    else if (Kind == TEXT("Chess") || Kind == TEXT("Go") || Kind == TEXT("Gomoku") || Kind == TEXT("Morris"))
        Tactics();
    else if (Kind == TEXT("Rune"))
        Runes();
    else if (Kind == TEXT("VaultWarden"))
        Vault();
    else if (Kind == TEXT("Menu"))
        Selection();
    else if (Kind == TEXT("achievements"))
        Honors();
    else if (Kind == TEXT("exchange"))
        Exchange();
    else if (Kind == TEXT("deep"))
        Deep();
    else if (Kind == TEXT("haven"))
        Haven();
    else if (Kind == TEXT("accounts"))
        Accounts();
    else if (Kind == TEXT("forge"))
        Forge();
    else if (Kind == TEXT("decision"))
        Decision();
    else if (Kind == TEXT("loom"))
        Weave();
    else
        return false;
    Finish();
    const View *Notice = nullptr;
    if (D.TryGetObjectField(TEXT("alert"), Notice))
        LiveNotice(**Notice);
    Flush();
    return true;
}
} // namespace Trials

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
    FCanvasTriangleItem Item(P::ZeroVector, P::ZeroVector, P::ZeroVector, GWhiteTexture);
    Item.BlendMode = SE_BLEND_Translucent;
    Item.TriangleList = MoveTemp(Batch);
    Canvas->DrawItem(Item);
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
void Board::Arc(P Center, double R, double Start, double Stop, C Ink, double Width, int Steps)
{
    P U = Ray(Start);
    for (int I = 1; I <= Steps; ++I)
    {
        const P V = Ray(Start + (Stop - Start) * I / Steps);
        Quad(Center + U * (R - Width * .5), Center + U * (R + Width * .5), Center + V * (R + Width * .5),
             Center + V * (R - Width * .5), Ink);
        U = V;
    }
}
void Board::Ellipse(P Center, double Rx, double Ry, C Ink, int Steps)
{
    for (int I = 0; I < Steps; ++I)
        Tri(Center, Center + Ray(I * Tau / Steps) * P(Rx, Ry),
            Center + Ray((I + 1) * Tau / Steps) * P(Rx, Ry), Ink);
}
void Board::Light(P Center, double Rx, double Ry, C Ink, int Steps)
{
    const C Clear = A(Ink, 0);
    for (int I = 0; I < Steps; ++I)
        Tri(Center, Center + Ray(I * Tau / Steps) * P(Rx, Ry),
            Center + Ray((I + 1) * Tau / Steps) * P(Rx, Ry), Ink, Clear, Clear);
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
    if (B(TEXT("forfeit")) || !S(TEXT("outcome")).IsEmpty())
        return;
    TArray<TPair<FString, FString>> All = Items;
    if (D.HasField(TEXT("outcome")) && !B(TEXT("waiting")) && Kind != TEXT("Menu") &&
        !Items.ContainsByPredicate([](const auto &Item) { return Item.Key == TEXT("Esc"); }))
        All.Add({TEXT("Esc"), TEXT("Forfeit")});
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
    Text(S(TEXT("difficulty")).ToUpper(), 1377, 42, 16, Sun, true, true, 255, 140);
    Text(S(TEXT("reward")), 1377, 81, 22, Ivory, true, true, 320);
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

void Board::Finish()
{
    const FString Result = S(TEXT("outcome"));
    if (Result.IsEmpty() && !B(TEXT("forfeit")))
        return;
    const bool Confirm = Result.IsEmpty(), Won = Result == TEXT("Win");
    const C Edge = Won ? Sun : Confirm ? Ruby : Mute;
    const double Age = Now - History.End;
    // Let the move that caused the result land before covering the board.
    // This is visual only. The original cooldown and inputs are unchanged.
    const double Delay =
        (Kind == TEXT("ShardFusion") && Won) ? N(TEXT("slideTicks")) * TickSeconds + .17 : .17;
    const bool Acknowledged = N(TEXT("closeInMs"), -1) >= 0.;
    if (!Confirm && Age < Delay && !Acknowledged)
        return;
    const double T = Confirm ? 1. : Smooth((Age - (Acknowledged ? .06 : Delay)) / .19);
    const double Y = 447 + 28 * (1 - T);
    Box(0, 0, 1600, 900, A(Coal, T * .58));
    if (Won)
        for (int I = 0; I < 38; ++I)
        {
            const double U = FMath::Frac(I * .53 + Age * (.42 + .03 * (I % 4)));
            const double X = 800 + ((I % 2) ? 1 : -1) * (252 + I * 9 + 110 * U);
            if (U > 0)
                Star({X, Y + 260 - 540 * U}, (3 + I % 7) * sin(UE_DOUBLE_PI * U),
                     A(I % 3 ? Sun : Accent, .76));
        }
    Fade(455, Y - 127, 690, 290, Dye(0x1c2c40), Dye(0x080e1b));
    Frame(455, Y - 127, 690, 290, Edge);
    Medal({800, Y - 126}, 42, Edge);
    if (Won)
        Star({800, Y - 126}, 24, Sun);
    else
        Gem({800, Y - 126}, 13, 23, Edge);
    Text(Confirm                  ? TEXT("Forfeit this challenge?")
         : Won                    ? TEXT("Victory")
         : Result == TEXT("Draw") ? TEXT("Draw")
         : B(TEXT("forfeit"))     ? TEXT("Forfeited")
                                  : TEXT("Defeat"),
         800, Y - 43, 41, Edge, true);
    FString Detail = Confirm ? TEXT("Your attempt will end without a reward.")
                     : Won   ? S(TEXT("reward"))
                             : S(TEXT("name"));
    if (!Confirm && Kind == TEXT("Go") && L(TEXT("final")).Num() == 2)
    {
        const auto &Scores = L(TEXT("final"));
        Detail = FString::Printf(TEXT("Black %.0f   /   White %.0f     %s"), Scores[0]->AsNumber(),
                                 Scores[1]->AsNumber(), Won ? *Detail : TEXT(""));
    }
    Text(Detail, 800, Y + 14, 24, Ivory, true, true, 609);
    if (!Confirm && Kind == TEXT("Rune") && L(TEXT("answer")).Num())
    {
        const auto &Answer = L(TEXT("answer"));
        for (int I = 0; I < Answer.Num(); ++I)
            RuneStone({800 + (I - (Answer.Num() - 1) * .5) * 63, Y + 63}, Answer[I]->AsNumber(), 22);
    }
    else
        Rule(531, Y + 64, 538);
    const double Ms = N(TEXT("closeInMs"), -1);
    const bool Strategist = Kind == TEXT("Morris") || Kind == TEXT("Chess");
    const FString Next = Confirm  ? (Strategist ? TEXT("[Esc]  Confirm       [Space]  Resume")
                                                : TEXT("[Esc]  Confirm       [Any other key]  Resume"))
                         : Ms < 0 ? TEXT("[Enter]  Acknowledge")
                         : Ms > 0 ? FString::Printf(TEXT("Returning is available in %.1f s"), Ms / 1000.)
                         : Won    ? TEXT("[Enter]  Claim reward")
                                  : TEXT("[Enter]  Return to the road");
    Text(Next, 800, Y + 112, 20, Mute, true, true, 632);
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
    else if (Kind == TEXT("loom"))
        Weave();
    else
        return false;
    Finish();
    Flush();
    return true;
}
} // namespace Trials

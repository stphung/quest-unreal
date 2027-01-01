#pragma once
#include "CoreMinimal.h"
#include "Engine/Canvas.h"
#include "Dom/JsonObject.h"
#include "Controls.h"

struct FDeepSight;
namespace Trials
{
using C = FLinearColor;
using P = FVector2D;
using List = TArray<TSharedPtr<FJsonValue>>;
using View = TSharedPtr<FJsonObject>;

inline FString Grouped(double Value)
{
    FString S = FString::Printf(TEXT("%.0f"), Value);
    for (int I = S.Len() - 3; I > 0; I -= 3)
        S.InsertAt(I, TEXT(","));
    return S;
}

inline FString CompactCount(double N)
{
    if (N < 100000)
        return Trials::Grouped(N);
    for (const TCHAR *Unit : {TEXT("k"), TEXT("M"), TEXT("B"), TEXT("T"), TEXT("Qa"), TEXT("Qi")})
    {
        N /= 1000;
        if (N < 999.95)
            return FString::Printf(TEXT("%.1f%s"), N, Unit);
    }
    return FString::Printf(TEXT("%.1e"), N * 1e18);
}

inline C Dye(uint32 Hex, double Opacity = 1.)
{
    C Tint = C::FromSRGBColor(FColor(Hex >> 16, Hex >> 8, Hex, 255));
    Tint.A = Opacity;
    return Tint;
}
inline C A(C Color, double Alpha)
{
    Color.A = Alpha;
    return Color;
}
inline C Mix(C L, C R, double T)
{
    return FMath::Lerp(L, R, float(T));
}
inline double Smooth(double T)
{
    return FMath::SmoothStep(0., 1., T);
}
inline P Ray(double Angle)
{
    return P(cos(Angle), sin(Angle));
}
inline constexpr double Tau = 6.283185307179586;
inline const C Ivory = Dye(0xfff2cf), Mute = Dye(0xb9cbd2), Night = Dye(0x081120), Coal = Dye(0x060b12),
               Brass = Dye(0xbe8341), Sun = Dye(0xffd780), Sea = Dye(0x66dfdf), Ruby = Dye(0xff7957),
               Green = Dye(0x66edac);

struct Memory
{
    // Scroll only when selection leaves the visible rows. A second click
    // on a selected invitation must still hit that same invitation.
    struct Window
    {
        int First = 0;
        int Follow(int Cursor, int Count, int Total)
        {
            First = FMath::Clamp(First, Cursor - Count + 1, Cursor);
            First = FMath::Clamp(First, 0, FMath::Max(0, Total - Count));
            return First;
        }
    };
    Window Offers, Titles, Entries;
    View Last;
    double Start = 0, Pulse = 0, End = 0, Change = 0, Lost = -10;
    int Points = 0, Stock = 0, Gain = 0;
    FString Tag;
    TMap<int, double> Ages;
    TMap<int, int> Values;
    // Retain only the last presented board and the observed wall at impact.
    // Rust can reset the chamber before another frame is drawn.
    View PreviousBoard, BrokenWall;
    double BreakTime = -10, SealTime = -10, SealGain = 0;
    P SealOrigin = P::ZeroVector, Pickup = P::ZeroVector;
    TArray<int32> NewlySealed;
    struct Rebound
    {
        P At, Inward;
        double Time;
    };
    TArray<Rebound> Rebounds;
    // A slide updates Quest's score before the crystals visually meet.
    double MergeTime = -10, SpawnTime = -10;
    int SpawnCell = INDEX_NONE, MergedPoints = 0;
    void Begin(const View &State, double Time, const FString &Name);
};

bool DrawsBackdrop(const FString &Kind);
// Quest's story ends with layer 30. A line for the places after it.
FString Uncharted(int Layer);
enum class Emitter
{
    ForgeSparks, ForgeMotes, ForgeStars,
    LanternStars, TrialMotes, VictoryStars, ReceiptStars,
    FusionTrail, FusionSpawn, FusionMerge,
    Count
};
class Board;
void SlotSign(Board &B, P O, int Id, C Ink, double W);
class Board
{
    UCanvas *Canvas;
    UFont *Face;
    P Origin;
    double Scale;
    TArray<FCanvasUVTri> Batch;

  public:
    void Flush();
    void Tile(const FTexture *Texture, P Center, double Width, P TopLeft, P BottomRight);
    const FJsonObject &D;
    Memory &History;
    double Now, TickSeconds;
    // The clock for ornaments. It stands still when the player wants less motion.
    double Idle;
    float Coverage = 1;
    FString Kind;
    C Accent;
    // Where the picture behind the Deep put its people and places.
    const FDeepSight *Sight = nullptr;
    // Niagara supplies geometry at the board's clock. Canvas keeps draw order and clipping.
    TFunction<TArray<FVector4>(Emitter, int32, float)> Particles;
    Board(UCanvas *CanvasIn, UFont *Font, const View &State, Memory &Record, double Clock,
          double TickDuration, const TCHAR *Section = nullptr);
    bool Paint();
    double N(const TCHAR *K, double Default = 0) const;
    bool B(const TCHAR *K) const;
    FString S(const TCHAR *K) const;
    const List &L(const TCHAR *K) const;
    P Pair(const TCHAR *K, P Missing = {-1, -1}) const;
    void Tri(P U, P V, P W, C C0, C C1, C C2);
    void Tri(P U, P V, P W, C Ink)
    {
        Tri(U, V, W, Ink, Ink, Ink);
    }
    void Quad(P U, P V, P W, P Z, C Ink)
    {
        Tri(U, V, W, Ink);
        Tri(U, W, Z, Ink);
    }
    void Fade(double X, double Y, double W, double H, C Top, C Bottom);
    void Box(double X, double Y, double W, double H, C Ink)
    {
        Fade(X, Y, W, H, Ink, Ink);
    }
    void Stroke(P U, P V, C Ink, double Width = 2.);
    void Ellipse(P Center, double Rx, double Ry, C Ink, int Steps = 26);
    void Light(P Center, double Rx, double Ry, C Ink, int Steps = 24);
    void PaintFlame(P Foot, double Width, double Height, C Hot, C Rim, double Seed);
    void Disc(P Center, double R, C Ink, int Steps = 26)
    {
        Ellipse(Center, R, R, Ink, Steps);
    }
    void Arc(P Center, double R, double Start, double Stop, C Ink, double Width = 2, int Steps = 36);
    void Ring(P Center, double R, C Ink, double Width = 2, int Steps = 36)
    {
        Arc(Center, R, 0, Tau, Ink, Width, Steps);
    }
    void Gem(P Center, double Width, double Height, C Ink);
    void Star(P Center, double R, C Ink);
    void Line(double X, double Y, double X2, double Y2, C Ink, double Width = 2)
    {
        Stroke({X, Y}, {X2, Y2}, Ink, Width);
    }
    void Text(const FString &Message, double X, double Y, double Size, C Ink, bool Center = false,
              bool Bold = true, double Max = 0, int Tracking = 0);
    double TextWidth(const FString &Message, double Size, bool Bold) const;
    double Wrap(const FString &Message, double X, double Y, double Size, C Ink, double Width, double Height);
    void Frame(double X, double Y, double Width, double Height, C Edge = Brass);
    void Gauge(double X, double Y, double Width, double Height, double Part, C Ink);
    void Focus(P Center, double W, double H, C Ink);
    void Medal(P Center, double R, C Ink);
    void Lives(double X, double Y);
    void Mark(double X, double Y, double W, const FString &Label, const FString &Value, C Ink = Ivory);
    void Rule(double X, double Y, double Width);
    // Call these after drawing the thing that they make pressable. The light
    // of the pointer goes over the finished artwork.
    QuestControls::FTouch Touch(const QuestControls::FTarget &Target);
    QuestControls::FTouch Touch(double X, double Y, double W, double H, const FString &Press);
    QuestControls::FTouch Pick(const TCHAR *Area, int Row, int Column, double X, double Y, double W, double H,
                               const FString &Key = {}, const FString &Other = {}, const FString &Twice = {});
    // A list that the wheel, a held key and a held button all move through.
    void Scrolling();
    // What was drawn so far can no longer be pressed.
    void Cover();
    // Whether a board is taking moves, rather than waiting, asking or over.
    bool Playable() const;
    // Every square of a board, from its top left corner.
    void Squares(int Rows, int Cols, P Corner, double Step, const FString &Key, const FString &Other = {});
    // The whole playing field acts, without a highlight over the game.
    void Field(double X, double Y, double W, double H, QuestControls::FTarget::EKind How, P Hub = P::ZeroVector);
    void Keys(const TArray<TPair<FString, FString>> &Items, const TArray<FString> &Unavailable = {});
    void Hints();
    void Weave();
    void Honors();
    void Exchange();
    void Deep();
    void Haven();
    void Accounts();
    void OtherAccounts();
    void Forge();
    void Decision();
    void TrialCrest(const FString &ID, P Q, double R, bool Alive);
    void RewardText(const FString &Amount, double X, double Y, double Size, double Width, C Ink);
    void LiveNotice(const FJsonObject &Notice);
    void Header(const FString &Hint);
    void Side(const FString &Goal, const FString &Guide);
    void Finish();
    void Receipt();
    void Skyward();
    void Clockwork(P Center, double S, double Angle, double Flap);
    void Serpent();
    void Breach();
    void Surge();
    void Symbol(P Center, int Type, double Size, C DyeOverride = C::Transparent);
    void Tiles();
    void Traps();
    void Matrix();
    void Runes();
    void RuneStone(P Q, int Id, double R);
    void Lights();
    void Vault();
    void Tactics();
    void Selection();
};
} // namespace Trials

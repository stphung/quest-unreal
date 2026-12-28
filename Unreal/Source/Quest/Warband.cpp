#include "Descent.h"
#include "Enamel.h"
#include "Preferences.h"
#include "Taproot.h"
#include "Wardrobe.h"

namespace Trials
{
namespace
{
const C Inkstone = Dye(0x0a0e18), Cold = Dye(0x162137), Torch = Dye(0xffae52), Steel = Dye(0x818eae);
C Signal(const View &V)
{
    return Mix(Dye(V->GetIntegerField(TEXT("color"))), Ivory, .125);
}
// The metal of a grade, as it is on the armor of the people below.
C Forged(const View &Who)
{
    const FString Grade = Who->GetStringField(TEXT("quality"));
    return Grade == TEXT("Elite") ? Dye(0xffc94f) : Grade == TEXT("Rare") ? Dye(0xa9c4ee) : Grade == TEXT("Uncommon") ? Dye(0xc97f45) : Dye(0x8b8f98);
}
void Portrait(Board &B, P Q, double R, const View &Who)
{
    auto At = [&](double U, double V) { return Q + P(U, V) * R; };
    const FString Role = Who->GetStringField(TEXT("archetype")), Grade = Who->GetStringField(TEXT("quality"));
    const int ID = Who->GetIntegerField(TEXT("id"));
    const bool Guard = Role == TEXT("Vanguard"), Stealth = Role == TEXT("Scout"),
               Wizard = Role == TEXT("Arcanist"), Healer = Role == TEXT("Medic"),
               Traps = Role == TEXT("Saboteur");
    // The cloth is their own, as it is in the picture.
    const C Silk = Mix(Dye(Wardrobe::Of(*Who).Cloth), Ivory, .06);
    const C Bright = Mix(Silk, Ivory, .39), Shadow = Mix(Silk, Inkstone, .77), Under = Dye(0x070a12);
    const C Metal = Forged(Who);
    const bool Fine = Grade == TEXT("Rare") || Grade == TEXT("Elite");
    B.Light(Q, 1.6 * R, 1.7 * R, A(Silk, .25));
    B.Disc(Q, 1.04 * R, Inkstone, 34);
    B.Ring(Q, R, Metal, R * (Fine ? .085 : .052), 36);
    // Better gear has wings, and so has its sign. An Elite has a crown as well.
    if (Fine)
        for (const int S : {-1, 1})
            for (int I = 0; I < (Grade == TEXT("Elite") ? 3 : 2); ++I)
            {
                const P Way = Ray(Tau * .25 * S + S * (.52 - .27 * I)), Side(-Way.Y, Way.X);
                B.Tri(Q + (Way * .98 + Side * .13) * R, Q + (Way * .98 - Side * .13) * R, Q + (Way * (1.34 - .07 * I) - P(0, .10)) * R, Metal, Metal, Mix(Metal, Ivory, .5));
            }
    // Forged masks in the fieldbook use a role-specific crest, gorget and
    // eye cut. ID only varies the fur, rivets, and the light under the hood.
    for (int J : {-1, 1})
    {
        double S = J;
        B.Tri(At(0, .12), At(0, .98), At(S * .83, .55), Metal, Shadow, Silk);
        B.Tri(At(S * .37, .16), At(S * .986, .39), At(S * .61, .824), Metal, Bright, Shadow);
        B.Tri(At(S * .37, .16), At(S * .893, .405), At(S * .479, .71), Metal, Shadow, Under);
        B.Tri(At(S * .74, .4), At(S * .527, .19), At(S * .961, .31), Silk, Bright, Shadow);
        B.Tri(At(0, -.85), At(S * .692, -.26), At(S * .514, .56), Bright, Silk, Shadow);
        B.Tri(At(0, -.84), At(0, .81), At(S * .629, .15), Silk, Under, Shadow);
        B.Tri(At(0, -.53), At(S * .522, -.12), At(0, .66), Under);
        B.Tri(At(S * .514, -.19), At(S * .347, .348), At(0, .52), Under);
        if (Guard || Healer)
        {
            B.Tri(At(0, -.827), At(S * .469, -.739), At(S * .667, -.21), Bright, Metal, Shadow);
            B.Tri(At(0, -.87), At(S * .665, -.21), At(0, -.039), Ivory, Metal, Shadow);
            B.Tri(At(S * .594, -.187), At(S * .516, .417), At(S * .204, .603), Metal, Shadow, Bright);
            B.Tri(At(S * .64, -.198), At(0, -.022), At(S * .211, -.196), Bright, Sun, Metal);
            B.Tri(At(S * .54, -.255), At(S * .767, -.77), At(S * .694, -.066), Brass, Sun, Metal);
        }
        else
        {
            B.Tri(At(0, -.894), At(.746 * S, -.28), At(.571 * S, .082), Silk, Bright, Shadow);
            B.Stroke(At(0, -.49), At(S * .552, -.209), Metal, R * .058);
            B.Tri(At(S * .47, -.24), At(S * .653, .472), At(S * .276, .765), Shadow, Silk, Shadow);
        }
        const C Eye = Wizard ? Sea : Healer ? Green : ID % 2 ? Ivory : Torch;
        B.Tri(At(S * .092, .052), At(S * .381, -.065), At(S * .21, .109), Eye);
        if (Traps)
        {
            B.Disc(At(S * .24, .038), .215 * R, Brass, 16);
            B.Disc(At(S * .24, .038), .17 * R, Under, 16);
            B.Light(At(S * .24, .038), .146 * R, .166 * R, Ruby);
            B.Disc(At(S * .213, -.024), .041 * R, Ivory, 10);
        }
        if (Wizard || Stealth)
        {
            B.Tri(At(0, .13), At(S * .41, .21), At(0, .701), Bright, Shadow, Silk);
            B.Stroke(At(0, .177), At(S * .411, .23), Metal, .056 * R);
        }
        if (Guard)
            B.Tri(At(0, .182), At(S * .314, .281), At(0, .671), Steel, Shadow, Bright);
    }
    if (Guard)
    {
        B.Tri(At(-.134, -.67), At(.055, -1.19), At(.215, -.734), Ruby, Silk, Shadow);
        B.Tri(At(0, -.833), At(-.132, -.621), At(0, .377), Sun, Metal, Brass);
        B.Tri(At(0, -.833), At(.131, -.621), At(0, .377), Metal, Shadow, Brass);
    }
    if (Healer)
    {
        B.Stroke(At(0, -.8), At(0, -.171), Silk, R * .139);
        B.Stroke(At(-.228, -.57), At(.228, -.57), Silk, R * .139);
        B.Gem(At(0, -.577), R * .111, R * .14, Green);
        B.Gem(At(0, .473), R * .349, R * .373, Ivory);
        B.Gem(At(0, .32), R * .189, R * .204, Metal);
    }
    if (Wizard)
    {
        B.Gem(At(0, -.59), .21 * R, .419 * R, Brass);
        B.Gem(At(0, -.59), .156 * R, .315 * R, Sea);
        B.Star(At(0, -.63), R * .151, Ivory);
    }
    if (Stealth)
    {
        B.Tri(At(.476, -.503), At(.918, -.919), At(.485, -.137), Bright, Metal, Silk);
        B.Tri(At(.652, -.225), At(1.04, -.77), At(.472, -.338), Metal, Silk, Bright);
    }
    B.Gem(At(0, .809), R * .113, R * .121, Metal);
}
// Quest's order of infrastructure.
const TCHAR *Works[] = {TEXT("Outpost"), TEXT("Supply Cache"), TEXT("Watchtower"), TEXT("Bridge")};
int WorkOf(const FString &Name)
{
    for (int K = 0; K < UE_ARRAY_COUNT(Works); ++K)
        if (Name.EndsWith(Works[K]))
            return K;
    return INDEX_NONE;
}

void WorkSign(Board &B, P Q, double R, int Kind, C Ink)
{
    auto At = [&](double X, double Y) { return Q + P(X, Y) * R; };
    if (Kind == 0)
    {
        B.Tri(At(0, -.95), At(1, -.1), At(-1, -.1), Ink);
        B.Quad(At(-.72, -.1), At(.72, -.1), At(.72, .86), At(-.72, .86), Mix(Ink, Coal, .3));
        B.Quad(At(-.2, .22), At(.2, .22), At(.2, .86), At(-.2, .86), Coal);
    }
    else if (Kind == 1)
    {
        B.Quad(At(-.85, -.5), At(.85, -.5), At(.85, .8), At(-.85, .8), Mix(Ink, Coal, .25));
        B.Quad(At(-.98, -.72), At(.98, -.72), At(.98, -.34), At(-.98, -.34), Ink);
        B.Stroke(At(-.7, -.2), At(.7, .7), Coal, R * .16);
        B.Stroke(At(.7, -.2), At(-.7, .7), Coal, R * .16);
    }
    else if (Kind == 2)
    {
        B.Tri(At(0, -1.1), At(.62, -.6), At(-.62, -.6), Ink);
        B.Quad(At(-.46, -.6), At(.46, -.6), At(.46, -.05), At(-.46, -.05), Mix(Ink, Coal, .25));
        B.Stroke(At(-.36, -.05), At(-.62, .95), Ink, R * .17);
        B.Stroke(At(.36, -.05), At(.62, .95), Ink, R * .17);
        B.Stroke(At(-.5, .45), At(.5, .45), Ink, R * .12);
    }
    else
    {
        B.Arc(At(0, .95), R * .9, -UE_DOUBLE_PI, 0, Mix(Ink, Coal, .3), R * .2, 14);
        B.Stroke(At(-1.1, .05), At(1.1, .05), Ink, R * .28);
        for (double X : {-.8, 0., .8})
            B.Stroke(At(X, -.5), At(X, .1), Ink, R * .14);
        B.Stroke(At(-1., -.48), At(1., -.48), Ink, R * .1);
    }
}
void Sigil(Board &B, P O, double R, const View &V)
{
    const FString Code = V->GetStringField(TEXT("kind")), Role = V->GetStringField(TEXT("archetype"));
    if (!Role.IsEmpty())
    {
        Portrait(B, O, R, V);
        return;
    }
    auto Q = [&](double X, double Y) { return O + P(X, Y) * R; };
    C Color = Signal(V);
    B.Gem(O, R * .911, R * 1.04, Brass);
    B.Gem(O, R * .822, R * .948, Inkstone);
    if (Code == TEXT("Layer"))
    {
        B.Text(FString::FromInt(V->GetIntegerField(TEXT("layer"))), O.X, O.Y, 18, Color, true, true, 26);
        return;
    }
    if (Code == TEXT("RCN") || Code == TEXT("EXP"))
    {
        B.Ring(O, R * .433, Color, .075 * R, 20);
        for (int I = 0; I < 4; I++)
        {
            P U = Ray(Tau * I * .25);
            B.Tri(O + U * .673 * R, O + P(-U.Y, U.X) * .15 * R, O - P(-U.Y, U.X) * .15 * R,
                  I % 2 ? Color : Ivory);
        }
    }
    else if (const int Work = Code == TEXT("BLD") ? WorkOf(V->GetStringField(TEXT("name"))) : INDEX_NONE; Work != INDEX_NONE)
        WorkSign(B, O, R * .47, Work, Color);
    else if (Code == TEXT("BLD") || Code == TEXT("SUP"))
    {
        B.Quad(Q(-.413, -.244), Q(.413, -.244), Q(.413, .31), Q(-.413, .31), Color);
        B.Stroke(Q(0, -.212), Q(0, .306), Inkstone, R * .121);
        B.Stroke(Q(-.396, .03), Q(.394, .03), Inkstone, R * .112);
        B.Gem(Q(0, -.38), R * .275, R * .195, Color);
    }
    else
    {
        for (int S : {-1, 1})
        {
            B.Stroke(Q(.465 * S, -.453), Q(-.411 * S, .424), Color, R * .13);
            B.Stroke(Q(-.033 * S, .44), Q(-.47 * S, .06), Color, R * .115);
            B.Gem(Q(.355 * S, -.34), R * .126, R * .235, Color);
        }
    }
}

// Use Quest's remaining whole seconds even when the wait exceeds an hour.
FString ResponseTime(int Seconds)
{
    if (Seconds >= 3600)
        return FString::Printf(TEXT("Respond in %dh %02dm %02ds"), Seconds / 3600, Seconds / 60 % 60,
                               Seconds % 60);
    return FString::Printf(TEXT("Respond in %02dm %02ds"), Seconds / 60, Seconds % 60);
}

using QuestControls::FScreen;
using QuestControls::FTouch;
using QuestEnamel::Keycap;

// The picture is the page. Everything here stays at its edges:
//   the header       what the company has, and Quest's five tabs
//   the ledger       the list that Up and Down move through, on the left
//   the card         the one thing that is selected, on the right
//   the company      everybody, along the floor
// People and plots in the picture can be pressed like the lists.
constexpr double Rim = 24, CardX = 1236, CardW = 340, Top = 82, Floor = 858;
constexpr double Column = 330, Rail = 208;

FString First(const FString &Name)
{
    FString Given, Rest;
    return Name.Split(TEXT(" "), &Given, &Rest) ? Given : Name;
}
FString Epithet(const FString &Name)
{
    FString Rest;
    return Name.Split(TEXT(" "), nullptr, &Rest, ESearchCase::IgnoreCase, ESearchDir::FromEnd) ? Rest : FString();
}
FString Whole(double Number)
{
    return FString::Printf(TEXT("%.0f"), Number);
}
// How long an order takes, as Quest writes it.
FString Span(int Seconds)
{
    const int Hours = Seconds / 3600, Minutes = Seconds / 60 % 60;
    return !Hours ? FString::Printf(TEXT("%dm"), Minutes) : !Minutes ? FString::Printf(TEXT("%dh"), Hours) : FString::Printf(TEXT("%dh %dm"), Hours, Minutes);
}
// "Nils", "Nils and Freya", "Nils, Odda and Freya".
FString Everyone(TArray<FString> Names)
{
    if (Names.Num() < 2)
        return Names.Num() ? Names[0] : FString();
    const FString Last = Names.Pop();
    return FString::Join(Names, TEXT(", ")) + TEXT(" and ") + Last;
}
C TierHue(int Layer)
{
    static const uint32 Hues[] = {0x9db4ff, 0xa9c768, 0xb79af0, 0x5fd6c4, 0x6f9fd8, 0xf093d4};
    return Dye(Hues[Layer <= 3 ? 0 : Layer <= 7 ? 1 : Layer <= 12 ? 2 : Layer <= 18 ? 3 : Layer <= 25 ? 4 : 5]);
}
struct FWell
{
    int Layer;
    const TCHAR *Name;
    uint32 Hue;
};
constexpr FWell Wells[] = {{3, TEXT("Red Fault"), 0xe8523f},      {7, TEXT("Mirror Scar"), 0x63cbe0},    {12, TEXT("Black Mouth"), 0xa877e8},
                           {18, TEXT("Hollow Throne"), 0xffc04d}, {25, TEXT("Wailing Reach"), 0x63d9ad}, {30, TEXT("Origin Wound"), 0xf384cb}};
const FWell *WellAt(int Layer)
{
    for (const auto &Well : Wells)
        if (Well.Layer == Layer)
            return &Well;
    return nullptr;
}
// Quest makes a supply run last this long when it costs nothing.
const TCHAR *Unpaid = TEXT("A free run takes at least three hours.");
bool Stretched(const View &Order)
{
    return Order->GetStringField(TEXT("kind")) == TEXT("SUP") && Order->GetIntegerField(TEXT("cost")) < 1 && Order->GetIntegerField(TEXT("duration")) == 3 * 3600;
}
// What the forecast leaves out. Strong people can still come home with half of it.
FString Worst(const FString &Kind, bool Strong)
{
    if (!Strong)
        return TEXT("They may fail. Some may be hurt or lost.");
    return FString(TEXT("At worst: ")) + (Kind == TEXT("BRK") ? TEXT("the seal holds, some hurt, rarely one lost.") : Kind == TEXT("GAT") ? TEXT("the Gateway holds, some hurt, rarely one lost.") : TEXT("fewer marks, some hurt, rarely one lost."));
}
// Go to a row of another of Quest's tabs.
FString Visit(int Tab, int Row = INDEX_NONE)
{
    return FString::Printf(TEXT("QuestPick:tabs:0,%d"), Tab) + (Row == INDEX_NONE ? FString() : FString::Printf(TEXT("\nQuestPick:crew:%d,0"), Row));
}
enum ETab
{
    Layers,
    Active,
    Deploy,
    Roster,
    Recruit
};


// Quest says "Injured 8h 2m". The state is on the screen already.
FString Healing(const View &Who)
{
    return Who->GetStringField(TEXT("wait")).Replace(TEXT("Injured"), TEXT("")).TrimStartAndEnd();
}

// The largest unit is enough where there is little room.
FString Brief(const FString &Time)
{
    FString Large;
    return Time.Split(TEXT(" "), &Large, nullptr) ? Large : Time;
}

// Something waits here: somebody can rise.
void Chevrons(Board &B, P Q)
{
    for (double K : {-4., 4.})
        B.Tri(Q + P(-9, K + 4), Q + P(0, K - 4), Q + P(9, K + 4), Sun);
}

// A plate that says what happens and which key does the same.
void Action(Board &B, double X, double Y, double W, const FString &Label, const FString &Key, const FString &Press, bool Main, bool Enabled = true)
{
    // Below the open guide only pages and rows answer.
    const View *Over = nullptr;
    Enabled &= Press.StartsWith(TEXT("QuestPick:")) || !B.D.TryGetObjectField(TEXT("modal"), Over) || !Over || !*Over || (*Over)->GetStringField(TEXT("kind")) != TEXT("Help");
    auto *Screen = FScreen::Painting();
    constexpr double Tall = 1.24, Half = 17 * Tall;
    FTouch Touch;
    if (Screen && Enabled)
    {
        Touch = Screen->Add({FBox2D(P(X - 3, Y - Half - 4), P(X + W + 3, Y + Half + 4)), Press});
        if (!Key.IsEmpty() || Press.StartsWith(TEXT("QuestPick:")))
            Screen->Offer(Press, EKeys::Invalid, Label);
    }
    if (Touch.Over)
        B.Light({X + W * .5, Y}, W * .6, 46, A(Main ? Ruby : Sun, .22));
    Keycap(B, X, Y + (Touch.Down ? 1.5 : 0), W, Main || Touch.Over, !Enabled, Tall);
    double Left = X + 14, Room = W - 28;
    if (Screen && Screen->Controller() && Enabled)
    {
        const FKey Symbol = Screen->Button(Press);
        if (Symbol.IsValid())
        {
            QuestEnamel::Glyph(B, Symbol, {X + W - 24, Y}, 13);
            Room -= 34;
        }
    }
    else if (!Key.IsEmpty())
    {
        const double Cap = B.TextWidth(Key, 15, true) + 16;
        B.Box(X + W - Cap - 9, Y - 13, Cap, 26, A(Coal, .55));
        B.Text(Key, X + W - 9 - Cap * .5, Y, 15, Enabled ? Dye(0xe9c98d) : A(Mute, .5), true, true, Cap - 6);
        Room -= Cap + 4;
    }
    B.Text(Label, Left + Room * .5, Y, 18, !Enabled ? A(Mute, .6) : Main ? Dye(0xffeec4) : Ivory, true, true, Room);
}

struct FDeepPage
{
    Board &B;
    FString Mode;
    View World, Detail, Modal, Current;
    FString Dialog;
    int Cursor = 0;
    TMap<int, int> RowOf; // Where each person stands in the open list.
    TMap<int, View> People;
    TMap<FString, int> Letters; // What people need besides a first name.
    bool Staging = false, Below = false;

    explicit FDeepPage(Board &Page) : B(Page)
    {
        Mode = B.S(TEXT("mode"));
        World = B.D.GetObjectField(TEXT("world"));
        Detail = B.D.GetObjectField(TEXT("detail"));
        Cursor = int(B.N(TEXT("selected")));
        const View *Open = nullptr;
        if (B.D.TryGetObjectField(TEXT("modal"), Open) && Open && *Open)
        {
            Modal = *Open;
            Dialog = Modal->GetStringField(TEXT("kind"));
        }
        const auto &Rows = B.L(TEXT("rows"));
        if (Rows.IsValidIndex(Cursor))
            Current = Rows[Cursor]->AsObject();
        Staging = Mode == TEXT("Squad");
        Below = Mode == TEXT("Layers") || Mode == TEXT("Active") || Mode == TEXT("Deploy");
        if (Staging || Mode == TEXT("Roster") || Mode == TEXT("Recruit"))
            for (int I = 0; I < Rows.Num(); ++I)
                RowOf.Add(Rows[I]->AsObject()->GetIntegerField(TEXT("id")), I);
        // Somebody at the notice board doesn't rename one of ours, and neither does a lamp.
        TArray<FString> Heard;
        auto Hear = [&](const FString &Name, bool Ours) {
            const FString Rest = Epithet(Name);
            for (const FString &Other : Heard)
            {
                if (First(Other) != First(Name) || Other == Name)
                    continue;
                const FString Theirs = Epithet(Other);
                int Same = 0;
                while (Same < FMath::Min(Rest.Len(), Theirs.Len()) && Rest[Same] == Theirs[Same])
                    ++Same;
                int &Mine = Letters.FindOrAdd(Name);
                Mine = FMath::Max(Mine, Same + 1);
                if (Ours)
                {
                    int &Before = Letters.FindOrAdd(Other);
                    Before = FMath::Max(Before, Same + 1);
                }
            }
            Heard.Add(Name);
        };
        for (const auto &Value : World->GetArrayField(TEXT("mercs")))
            Hear(Value->AsObject()->GetStringField(TEXT("name")), true);
        for (const auto &Value : World->GetArrayField(TEXT("missing")))
            Hear(Value->AsObject()->GetStringField(TEXT("name")), false);
        if (B.Sight)
            for (int I = FMath::Max(0, B.Sight->Lost.Num() - 14); I < B.Sight->Lost.Num(); ++I)
                Hear(B.Sight->Lost[I].Name, false);
        for (const auto &Value : World->GetArrayField(TEXT("recruits")))
            Hear(Value->AsObject()->GetStringField(TEXT("name")), false);
        for (const auto &Value : World->GetArrayField(TEXT("mercs")))
            People.Add(Value->AsObject()->GetIntegerField(TEXT("id")), Value->AsObject());
    }
    // A first name is enough, unless somebody else has it too.
    FString Called(const FString &Name) const
    {
        const FString Rest = Epithet(Name);
        const int *Most = Letters.Find(Name);
        if (!Most || Rest.IsEmpty())
            return First(Name);
        return First(Name) + TEXT(" ") + (*Most < Rest.Len() ? Rest.Left(*Most) + TEXT(".") : Rest);
    }
    int Marks() const
    {
        return int(B.N(TEXT("marks")));
    }
    bool Full() const
    {
        return B.N(TEXT("active")) >= B.N(TEXT("capacity"));
    }
    // A question or a report is open. Only its own buttons answer.
    bool Asks() const
    {
        return (B.Sight && (B.Sight->Rising || B.Sight->Wooed || B.Sight->Daring)) || !(Dialog.IsEmpty() || Dialog == TEXT("Help"));
    }
    // Seconds until the next squad is back, or null.
    TOptional<int> NextBack() const
    {
        TOptional<int> Out;
        for (const auto &Value : World->GetArrayField(TEXT("missions")))
            if (const int Left = Value->AsObject()->GetIntegerField(TEXT("remaining")); !Out || Left < *Out)
                Out = Left;
        return Out;
    }
    // The order that the squad on the screen is chosen for.
    View Planned() const
    {
        for (const auto &Value : World->GetArrayField(TEXT("orders")))
            if (const auto One = Value->AsObject(); One->GetIntegerField(TEXT("layer")) == Detail->GetIntegerField(TEXT("layer")) && One->GetStringField(TEXT("name")) == Detail->GetStringField(TEXT("name")))
                return One;
        return {};
    }
    // When the squad is back that already carries out an order.
    FString Due(const View &Order) const
    {
        int Left = MAX_int32;
        for (const auto &Value : World->GetArrayField(TEXT("missions")))
            if (const auto One = Value->AsObject(); One->GetStringField(TEXT("kind")) == Order->GetStringField(TEXT("kind")) && One->GetStringField(TEXT("build")) == Order->GetStringField(TEXT("build")) &&
                                                    One->GetIntegerField(TEXT("layer")) == Order->GetIntegerField(TEXT("layer")))
                Left = FMath::Min(Left, One->GetIntegerField(TEXT("remaining")));
        return Left == MAX_int32 ? FString(TEXT("soon")) : TEXT("in ") + Wait(Left);
    }
    // What the next guild rank changes, in one line.
    FString Gains(const View &Next) const
    {
        TArray<FString> Parts;
        if (Next->GetIntegerField(TEXT("people")) != int(B.N(TEXT("rosterMax"))))
            Parts.Add(FString::Printf(TEXT("%d people"), Next->GetIntegerField(TEXT("people"))));
        if (Next->GetIntegerField(TEXT("squads")) != int(B.N(TEXT("capacity"))))
            Parts.Add(FString::Printf(TEXT("%d squads"), Next->GetIntegerField(TEXT("squads"))));
        if (const FString Grade = Next->GetStringField(TEXT("promotes")); !Grade.IsEmpty())
            Parts.Add(TEXT("promotion to ") + Grade);
        const FString Rank = FString::Printf(TEXT("Rank %d"), Next->GetIntegerField(TEXT("rank")));
        return Parts.Num() ? Rank + TEXT(": ") + FString::Join(Parts, TEXT(", ")) : Rank;
    }
    // What a press on somebody means depends on what is being asked.
    FString Meet(int Id, bool Recruited) const
    {
        const int *Row = RowOf.Find(Id);
        if (Mode == TEXT("Recruit") != Recruited)
        {
            const auto &All = World->GetArrayField(Recruited ? TEXT("recruits") : TEXT("mercs"));
            for (const auto &Value : All)
                if (Value->AsObject()->GetIntegerField(TEXT("id")) == Id)
                    return Staging ? FString() : Visit(Recruited ? Recruit : Roster, Value->AsObject()->GetIntegerField(TEXT("row")));
            return {};
        }
        if (Row)
            return FString::Printf(TEXT("QuestPick:crew:%d,0"), *Row) + (Staging ? TEXT(":SpaceBar") : TEXT(""));
        if (Staging || Recruited || !People.Contains(Id))
            return {};
        return Visit(Roster, People[Id]->GetIntegerField(TEXT("row")));
    }
    View Goal() const
    {
        return World->GetObjectField(TEXT("goal"));
    }
    // The order for somebody who will not look in for hours. A seal that can go now comes first.
    int Overnight() const
    {
        double Row = INDEX_NONE;
        return Goal()->GetArrayField(TEXT("crew")).IsEmpty() && Goal()->TryGetNumberField(TEXT("night"), Row) ? int(Row) : INDEX_NONE;
    }
    // The order for one job on one layer, if Quest offers it now.
    int Offer(const FString &Kind, int Layer, const FString &Build = {}) const
    {
        for (const auto &Value : World->GetArrayField(TEXT("orders")))
        {
            const auto Order = Value->AsObject();
            if (Order->GetIntegerField(TEXT("layer")) == Layer && Order->GetStringField(TEXT("build")) == Build &&
                (!Build.IsEmpty() || Order->GetStringField(TEXT("kind")) == Kind))
                return Order->GetIntegerField(TEXT("row"));
        }
        return INDEX_NONE;
    }

    bool HasOrders(int Layer) const
    {
        for (const auto &Value : World->GetArrayField(TEXT("orders")))
            if (Value->AsObject()->GetIntegerField(TEXT("layer")) == Layer)
                return true;
        return false;
    }

    void Header();
    void Goalpost();
    TArray<FBox2D> Elbows(const TArray<FDeepSight::FPerson> &Crowd) const;
    void Labels();
    void Plots();
    void Ledger();
    void Gauge();
    void Company();
    void Card();
    void OrderCard(double &Y);
    void Caution(const FString &Say, double X, double &Y, double W);
    void Terms(double X, double &Y, double W, bool Safe, bool Weak);
    void Ascend();
    void Welcome(const View &Who);
    void Dare();
    void Evening();
    void Lanterns();
    // Somebody who is lost, before the report that tells about it is read.
    bool Unheard(const View &Who) const
    {
        const auto &Squads = World->GetArrayField(TEXT("missions"));
        return Dialog != TEXT("Report") || Squads.IsEmpty() || Squads[0]->AsObject()->GetIntegerField(TEXT("id")) != Who->GetIntegerField(TEXT("mission"));
    }
    // "Nils and Freya" for whoever is promised to a run already.
    FString Named(const TSet<int> &Ids) const
    {
        TArray<FString> Names;
        for (const int Id : Ids)
            if (const View *Who = People.Find(Id))
                Names.Add(Called((*Who)->GetStringField(TEXT("name"))));
        return Names.Num() > 2 ? FString::Printf(TEXT("%d people"), Names.Num()) : Everyone(Names);
    }
    double Emblem(int Layer, FString Sub = {});
    void Heart(int Layer, double X, double &Y, double W, bool Awake);
    void Muster(double &Y);
    void MissionCard(double &Y);
    void PersonCard(double &Y);
    void LayerCard(double &Y);
    void Log(double X, double Y, double W, int Most);
    void Report();
    void Event();
    void Promotion();
    void Guide();
    void Footer();
    void Screening();
    void Paint();

    double Stats(const View &From, double X, double Y, double W);
    double Lines(const List &All, double X, double Y, double W, double Step = 25);
    // Numbers end where their column ends.
    void Ends(const FString &Say, double X, double Y, double Size, C Ink, bool Bold = true, double Room = 240)
    {
        B.Text(Say, X - FMath::Min(Room, B.TextWidth(Say, Size, Bold)), Y, Size, Ink, false, Bold, Room);
    }
    double Title(const FString &Name, const FString &Sub, C Hue, const View &Sign);
};

void FDeepPage::Header()
{
    B.Fade(0, 0, 1600, 62, Dye(0x070b16, .94), Dye(0x070b16, .7));
    B.Fade(0, 62, 1600, 84, Dye(0x070b16, .7), Dye(0x070b16, 0));
    B.Medal({50, 33}, 19, Torch);
    B.Tri({38, 43}, {50, 19}, {62, 43}, Torch, Sun, Brass);
    B.Gem({50, 37}, 4, 7, Inkstone);
    B.Text(TEXT("The Deep"), 84, 24, 27, Ivory);
    B.Text(B.S(TEXT("guild")) + FString::Printf(TEXT("  ·  Rank %.0f"), B.N(TEXT("rank"))), 85, 50, 15, Torch, false, true, 190);
    if (Staging)
        B.Text(TEXT("Choose who goes down"), 640, 33, 25, Ivory, true, true, 520);
    else
    {
        const auto &Tabs = B.L(TEXT("tabs"));
        const int Open = int(B.N(TEXT("tab"))), All = Tabs.Num();
        // Left and right walk along the people on some pages, so the shoulders name the page.
        if (auto *Screen = FScreen::Painting(); Screen && All && Dialog.IsEmpty() && !Asks())
            Screen->Turn(Visit((Open + All - 1) % All), Visit((Open + 1) % All));
        for (int I = 0; I < Tabs.Num(); ++I)
        {
            const auto Tab = Tabs[I]->AsObject();
            const bool Here = Open == I;
            const double X = 290 + I * 148., W = 142;
            B.Fade(X, 13, W, 40, Here ? Dye(0x76533a, .96) : Dye(0x1c2838, .8), Here ? Dye(0x3c2725, .96) : Dye(0x101827, .8));
            B.Box(X, 13, W, 1.6, Here ? Sun : A(Steel, .5));
            B.Box(X, 52, W, 1.8, Here ? Sun : A(Brass, .5));
            if (Here)
                B.Gem({X + W * .5, 54}, 9, 6, Sun);
            const int Count = Tab->GetIntegerField(TEXT("count"));
            const bool Calls = I == Active && B.N(TEXT("events")) > 0, Grows = I == Roster && (Rises(B.D) || Promotable(B.D) != INDEX_NONE);
            if (const auto *Screen = FScreen::Painting(); !Screen || !Screen->Controller())
                B.Text(FString::FromInt(I + 1), X + 13, 24, 15, A(Mute, Here ? .8 : .55), true, false);
            B.Text(Tab->GetStringField(TEXT("name")), X + (Count ? 66 : W * .5), 33, 18, Here ? Ivory : Mute, true, true, 88);
            if (Calls)
                B.Star({X + W - 22, 33}, 9, Torch);
            else if (Grows)
                Chevrons(B, {X + W - 20, 33});
            else if (Count && !Asks()) // The count of layers would tell how the next report ends.
                B.Text(FString::FromInt(Count), X + W - 22, 33, 15, Here ? Sun : A(Mute, .8), true, true, 34);
            if (!Asks())
                B.Pick(TEXT("tabs"), 0, I, X, 11, W, 44);
        }
        if (Asks()) // They don't answer now, and they look like it.
            B.Box(286, 10, 148. * All, 50, A(Dye(0x070b16), .66));
    }
    auto Readout = [&](double X, double W, const TCHAR *Name, const FString &Value, C Ink) {
        B.Text(Name, X + W * .5, 20, 15, Mute, true, false, W - 6);
        B.Text(Value, X + W * .5, 43, 19, Ink, true, true, W - 6);
    };
    auto Of = [&](const TCHAR *K, const TCHAR *V) { return Whole(B.N(K)) + TEXT(" / ") + Whole(B.N(V)); };
    Readout(1072, 118, TEXT("Marks"), Whole(Marks()), Sun);
    Readout(1192, 120, TEXT("Squads out"), Of(TEXT("active"), TEXT("capacity")), Full() ? Sea : Ivory);
    // The number says nothing that no report has said yet.
    int Hands = int(B.N(TEXT("rosterCount")));
    for (const auto &Value : World->GetArrayField(TEXT("missing")))
        Hands += Unheard(Value->AsObject());
    Readout(1314, 120, TEXT("Company"), FString::Printf(TEXT("%d / %.0f"), Hands, B.N(TEXT("rosterMax"))), Ivory);
    // Quest counts people whose report nobody has read. That would tell how it went.
    int Hurt = 0, Able = 0;
    for (const auto &Pair : People)
    {
        const FString State = Pair.Value->GetStringField(TEXT("status"));
        Hurt += State == TEXT("Injured");
        Able += State == TEXT("Ready");
    }
    const FString Fit = FString::FromInt(Able), Rest = Hurt ? FString::Printf(TEXT("%d hurt"), Hurt) : FString();
    const double Wide = B.TextWidth(Fit, 19, true), Both = Wide + (Hurt ? B.TextWidth(Rest, 16, true) + 12 : 0);
    Readout(1436, 140, TEXT("Ready"), {}, Green);
    B.Text(Fit, 1506 - Both * .5, 43, 19, Able ? Green : Mute, false, true);
    if (Hurt)
        B.Text(Rest, 1506 - Both * .5 + Wide + 12, 44, 16, Ruby, false, true);
}

// What the whole company is working towards. It never leaves the picture.
void FDeepPage::Goalpost()
{
    const auto Aim = Goal();
    const int Layer = Aim->GetIntegerField(TEXT("layer")), Need = Aim->GetIntegerField(TEXT("need")), Power = Aim->GetIntegerField(TEXT("power"));
    const bool Gate = Aim->GetStringField(TEXT("kind")) == TEXT("GAT"), Under = Aim->GetBoolField(TEXT("underWay"));
    const bool Done = Layer > 30;
    const double Left = Mode == TEXT("Layers") ? 238 : Below ? 372 : 30, W = 716, X = Left + (CardX - 20 - Left - W) * .5, Y = 98;
    const FWell *Well = WellAt(Layer);
    const C Hue = Well ? Dye(Well->Hue) : TierHue(Layer);
    B.Fade(X, Y - 18, W, 38, Dye(0x0b1120, .82), Dye(0x0b1120, .64));
    B.Box(X, Y - 18, 3, 38, Hue);
    const FString Work = Gate ? FString(TEXT("Open the Gateway, then break the last seal"))
                         : Done ? FString::Printf(TEXT("All six cores are awake. Next: layer %d"), Layer)
                         : Well ? FString::Printf(TEXT("Break the seal of layer %d and wake the %s"), Layer, Well->Name)
                                : FString::Printf(TEXT("Break the seal of layer %d"), Layer);
    if (!Done)
        B.Text(TEXT("Next"), X + 16, Y + 1, 15, Hue, false, true, 40);
    B.Text(Work, X + (Done ? 16 : 58), Y + 1, 17, Done ? Sun : Ivory, false, true, Done ? 408 : 366);
    const auto Next = NextStep(B.D);
    // The button goes when its page is open, or when nobody could take the order.
    const bool There = int(B.N(TEXT("tab"))) == Next.Tab && (Next.Row == INDEX_NONE || Next.Row == Cursor), Idle = B.N(TEXT("ready")) > 0 && !Full();
    const bool Sends = Next.Why == EStep::Goal || Next.Why == EStep::Earn || Next.Why == EStep::Train || Next.Why == EStep::Build;
    const bool Leads = !There && (Sends ? Next.Row >= 0 && Idle : Next.Why == EStep::Rank || Next.Row >= 0);
    const double Middle = Leads ? X + 514 : X + 572, Room = Leads ? 160 : 270;
    auto Tell = [&](const FString &Say, C Ink) { B.Text(Say, Middle, Y + 1, 16, Ink, true, true, Room); };
    // It says what is still missing: money first, because any squad can earn it.
    // Then strength, counting everybody who is only out or hurt.
    const int Price = Aim->GetIntegerField(TEXT("cost"));
    const bool Strong = Power >= Need;
    double Left2 = 0, Trips = 0;
    const auto Back = NextBack();
    const View *Better = nullptr;
    if (Aim->GetBoolField(TEXT("unread")))
        Tell(TEXT("The squad is back"), Sea); // How it went is in a report that nobody has read yet.
    else if (Under && Aim->TryGetNumberField(TEXT("back"), Left2))
        Tell(TEXT("Under way  ·  ") + Wait(int(Left2)), Sea);
    else if (Price > Marks())
        Tell(FString::Printf(TEXT("%d of %d"), Marks(), Price) + (!Idle && Back ? TEXT("  ·  back in ") + Wait(*Back) : Aim->TryGetNumberField(TEXT("trips"), Trips) && Trips > 0 ? FString::Printf(TEXT("  ·  %.0f %s"), Trips, Trips > 1 ? TEXT("trips") : TEXT("trip")) : FString(TEXT(" marks"))), Ruby);
    else if (Aim->TryGetObjectField(TEXT("better"), Better) && Better && *Better)
        Tell(FString::Printf(TEXT("%d%% in "), (*Better)->GetIntegerField(TEXT("chance"))) + Wait((*Better)->GetIntegerField(TEXT("wait"))), Sea);
    else if (!Strong && Aim->TryGetNumberField(TEXT("wait"), Left2))
        Tell(TEXT("Strong enough in ") + Wait(int(Left2)), Sea);
    else
    {
        // The power of the squad that would go, as on its order.
        const auto &Offers = World->GetArrayField(TEXT("orders"));
        double Row = -1;
        const int Sent = Aim->TryGetNumberField(TEXT("row"), Row) && Offers.IsValidIndex(int(Row)) ? Offers[int(Row)]->AsObject()->GetIntegerField(TEXT("power")) : 0;
        Tell(FString::Printf(TEXT("%d of %d power"), Strong ? Sent >= Need ? Sent : Power : Aim->GetIntegerField(TEXT("later")), Need), Strong ? Green : Ruby);
    }
    if (Leads)
    {
        const FTouch Touch = Dialog.IsEmpty() ? B.Touch(X + W - 116, Y - 16, 112, 34, TEXT("Text:n")) : FTouch();
        if (auto *Screen = FScreen::Painting(); Screen && Dialog.IsEmpty())
            Screen->Offer(TEXT("Text:n"), EKeys::Invalid, TEXT("Next objective"));
        B.Fade(X + W - 116, Y - 16, 112, 34, Dye(0x76533a, Touch.Over ? 1. : Dialog.IsEmpty() ? .8 : .3), Dye(0x3c2725, Touch.Over ? 1. : Dialog.IsEmpty() ? .8 : .3));
        // It waits below the open guide, like every other button.
        const bool Off = !Dialog.IsEmpty();
        static const TCHAR *Words[] = {TEXT("Go"), TEXT("Earn"), TEXT("Train"), TEXT("Build"), TEXT("Look"), TEXT("Rank up"), TEXT("Promote"), TEXT("Look")};
        B.Text(Words[int(Next.Why)], X + W - 76, Y + 1, 17, Off ? A(Mute, .6) : Touch.Over ? Ivory : Sun, true, true, 72);
        B.Box(X + W - 36, Y - 11, 24, 24, A(Coal, .55));
        if (const auto *Screen = FScreen::Painting(); Screen && Screen->Controller())
        {
            if (const auto Key = Screen->Button(TEXT("Text:n")); Key.IsValid() && !Off)
                QuestEnamel::Glyph(B, Key, {X + W - 24, Y + 1}, 12);
        }
        else
            B.Text(TEXT("N"), X + W - 24, Y + 1, 15, Off ? A(Mute, .5) : Dye(0xe9c98d), true);
    }
}

// Names over heads, and people who answer when they are pressed.
// Where each of them can be pressed. People who stand close share the ground
// between them, and nobody can be pressed through a list or a card.
TArray<FBox2D> FDeepPage::Elbows(const TArray<FDeepSight::FPerson> &Crowd) const
{
    const double Left = Staging || Mode == TEXT("Roster") || Mode == TEXT("Recruit") ? Rim
                        : Mode == TEXT("Layers")                                     ? Rim + Rail
                                                                                     : Rim + Column + 6;
    constexpr double Least = 26;
    TArray<FBox2D> Whole, Share;
    for (const auto &One : Crowd)
    {
        const double Half = 58 * One.Scale, Head = FMath::Max(One.Head.Y, Top + 40);
        const FBox2D Box(P(FMath::Max(One.Feet.X - Half, Left), Head), P(FMath::Min(One.Feet.X + Half, CardX - 6), FMath::Min(One.Feet.Y + 6, Floor - (Below ? 50 : 116))));
        Whole.Add(Box.GetSize().GetMin() < Least ? FBox2D(ForceInit) : Box);
    }
    // Whoever is left with too little is out of it, the furthest first. The line along the floor has everybody.
    for (;;)
    {
        Share = Whole;
        for (int I = 0; I < Whole.Num(); ++I)
            for (int J = 0; J < Whole.Num(); ++J)
                if (I != J && Whole[I].bIsValid && Whole[J].bIsValid && Whole[I].Intersect(Whole[J]))
                {
                    const double Me = Whole[I].GetCenter().X, You = Whole[J].GetCenter().X, Middle = (Me + You) * .5;
                    if (Me < You || (Me == You && I < J))
                        Share[I].Max.X = FMath::Min(Share[I].Max.X, Middle);
                    else
                        Share[I].Min.X = FMath::Max(Share[I].Min.X, Middle);
                }
        const int Thin = Share.IndexOfByPredicate([](const FBox2D &Box) { return Box.bIsValid && Box.Max.X - Box.Min.X < Least; });
        if (Thin == INDEX_NONE)
            return Share;
        Whole[Thin] = FBox2D(ForceInit);
    }
}

void FDeepPage::Labels()
{
    if (!B.Sight || !Dialog.IsEmpty())
        return;
    auto *Screen = FScreen::Painting();
    TArray<FDeepSight::FPerson> Crowd = B.Sight->People;
    Crowd.Sort([](const auto &L, const auto &R) { return L.Scale < R.Scale; });
    // Only the chosen squad has names. Others may be at work around it.
    TSet<int> Focused;
    if (const auto &Squads = World->GetArrayField(TEXT("missions")); Mode == TEXT("Active") && Squads.IsValidIndex(Cursor))
        for (const auto &Value : Squads[Cursor]->AsObject()->GetArrayField(TEXT("squad")))
            Focused.Add(int(Value->AsNumber()));
    TMap<int, View> Hopefuls;
    for (const auto &Value : World->GetArrayField(TEXT("recruits")))
        Hopefuls.Add(Value->AsObject()->GetIntegerField(TEXT("id")), Value->AsObject());
    TArray<TTuple<const FDeepSight::FPerson *, View, int>> Plates;
    const auto Places = Elbows(Crowd);
    for (int I = 0; I < Crowd.Num(); ++I)
    {
        const auto &One = Crowd[I];
        const int Id = One.Recruit ? One.Id - 1000000 : One.Id;
        const View *Who = One.Recruit ? Hopefuls.Find(Id) : People.Find(Id);
        if (!Who)
            continue;
        const FString Press = Meet(Id, One.Recruit);
        FTouch Touch;
        if (Screen && !Press.IsEmpty() && Places[I].bIsValid)
        {
            QuestControls::FTarget Body{Places[I], Press};
            Body.Roams = true;
            Touch = Screen->Add(Body);
        }
        const int *Row = RowOf.Find(Id);
        const bool Here = Row && *Row == Cursor && One.Recruit == (Mode == TEXT("Recruit"));
        const bool Hiring = One.Recruit && Mode == TEXT("Recruit");
        if (Touch.Over || Here || Hiring || Focused.Contains(Id) || (Staging && (Row || (*Who)->GetStringField(TEXT("status")) == TEXT("Injured"))))
            Plates.Add({&One, *Who, Here ? 2 : Touch.Over ? 1 : 0});
    }
    // Whoever is chosen has the name right over the head, and in front of all
    // others. They make room, upwards.
    Plates.StableSort([](const auto &L, const auto &R) { return L.template Get<2>() > R.template Get<2>(); });
    TArray<FBox2D> Taken;
    auto Clear = [this, &Taken](P At, double Half, double High) {
        At.X = FMath::Min(At.X, CardX - 8 - Half); // Nobody's name goes behind the card.
        for (int Try = 0; Try < 5; ++Try)
        {
            const FBox2D Box(At - P(Half, High), At + P(Half, 13));
            const FBox2D *Other = Taken.FindByPredicate([&Box](const FBox2D &Old) { return Old.Intersect(Box); });
            if (!Other)
                break;
            At.Y = Other->Min.Y - 14;
        }
        Taken.Add(FBox2D(At - P(Half, High), At + P(Half, 13)));
        return At;
    };
    // Places are given from the front to the back, and painted the other way round.
    TArray<TFunction<void()>> Signs;
    for (const auto &Plate : Plates)
    {
        const auto *One = Plate.Get<0>();
        const View Who = Plate.Get<1>();
        const bool Bright = Plate.Get<2>() > 0;
        // The list beside or below them has every name and number. Over a crowd there is only room for those that
        // stand clear, and for whoever is pointed at.
        auto Crowded = [&Taken](P At, double Half, double High) {
            return Taken.ContainsByPredicate([Box = FBox2D(At - P(Half, High), At + P(Half, 13))](const FBox2D &Old) { return Old.Intersect(Box); });
        };
        const FString Name = Called(Who->GetStringField(TEXT("name")));
        const C Hue = Signal(Who);
        bool Chosen = false;
        if (Staging)
            if (const int *Row = RowOf.Find(One->Id))
                Chosen = B.L(TEXT("rows"))[*Row]->AsObject()->GetBoolField(TEXT("chosen"));
        P At(One->Head.X, FMath::Max(One->Head.Y - 20, Top + 62));
        if (Staging && !RowOf.Contains(One->Id))
        {
            // Not to be chosen, and this is why.
            const FString Say = TEXT("Hurt ") + Healing(Who);
            const double W = B.TextWidth(Say, 15, true) + 18;
            At = Clear(At, W * .5, 13);
            Signs.Add([this, Say, W, At] {
                B.Fade(At.X - W * .5, At.Y - 12, W, 24, A(Dye(0x3a1216), .86), A(Coal, .7));
                B.Text(Say, At.X, At.Y, 15, Ruby, true);
            });
            continue;
        }
        if (Staging && !Bright)
        {
            if (Chosen && Crowded(At, 18, 18))
                continue;
            At = Clear(At, 18, 18);
            // Power is what matters here.
            Signs.Add([this, Who, Chosen, At] {
                B.Disc(At, 17, A(Coal, .74), 20);
                B.Ring(At, 17, Chosen ? Green : A(Steel, .8), Chosen ? 2.6 : 1.4, 22);
                B.Text(FString::FromInt(Who->GetIntegerField(TEXT("power"))), At.X, At.Y, 15, Chosen ? Green : Ivory, true, true, 30);
            });
            continue;
        }
        const FString Sub = One->Recruit ? FString::Printf(TEXT("%s  ·  %d marks"), *Who->GetStringField(TEXT("archetype")), Who->GetIntegerField(TEXT("cost")))
                                         : FString::Printf(TEXT("%s  ·  %d"), *Who->GetStringField(TEXT("archetype")), Who->GetIntegerField(TEXT("power")));
        const double W = FMath::Max(B.TextWidth(Name, 17, true), Bright ? B.TextWidth(Sub, 15, false) : 0.) + 22, H = Bright ? 42 : 24;
        if (!Bright && !One->Recruit && Plates.Num() > 5 && Crowded(At, W * .5, H - 12))
            continue;
        At = Clear(At, W * .5, H - 12);
        Signs.Add([this, Name, Sub, Hue, Bright, Chosen, W, H, At] {
            B.Fade(At.X - W * .5, At.Y - H + 12, W, H, A(Coal, Bright ? .86 : .58), A(Coal, Bright ? .7 : .4));
            if (Bright)
                B.Box(At.X - W * .5, At.Y + 11, W, 2, Chosen ? Green : Hue);
            B.Text(Name, At.X, At.Y - (Bright ? 18 : 0), 17, Bright ? Ivory : Mix(Ivory, Mute, .4), true);
            if (Bright)
                B.Text(Sub, At.X, At.Y + 1, 15, Hue, true, false);
        });
    }
    for (int I = Signs.Num() - 1; I >= 0; --I)
        Signs[I]();
}

// Each building has its own ground. Press it to have it built.
void FDeepPage::Plots()
{
    if (!B.Sight || !Dialog.IsEmpty() || !Current || (Mode != TEXT("Layers") && Mode != TEXT("Deploy")))
        return;
    const int Layer = Current->GetIntegerField(TEXT("layer"));
    if (B.Sight->Layer != Layer)
        return;
    const auto &Floors = World->GetArrayField(TEXT("layers"));
    if (!Floors.IsValidIndex(Layer - 1))
        return;
    const auto Hall = Floors[Layer - 1]->AsObject();
    if (!Hall->GetBoolField(TEXT("cleared")))
        return;
    const auto &Built = Hall->GetArrayField(TEXT("built"));
    TArray<FBox2D> Boards;
    // Boards keep their place while people walk by, until the picture moves.
    static int Raised[UE_ARRAY_COUNT(Works)] = {}, Seen = 0;
    static P Was = P::ZeroVector;
    const P Now = B.Sight->Plots.Num() ? B.Sight->Plots[0].Foot : Was;
    if (Seen != Layer || (Now - Was).Size() > 1)
        for (int &Way : Raised)
            Way = 0;
    Seen = Layer;
    Was = Now;
    for (const auto &Plot : B.Sight->Plots)
    {
        const bool Stands = Built.IsValidIndex(Plot.Kind) && Built[Plot.Kind]->AsBool();
        const int Row = Offer({}, Layer, Works[Plot.Kind]);
        bool Rising = false;
        for (const auto &Value : World->GetArrayField(TEXT("missions")))
            Rising |= Value->AsObject()->GetIntegerField(TEXT("layer")) == Layer && Value->AsObject()->GetStringField(TEXT("build")) == Works[Plot.Kind];
        const bool Here = Mode == TEXT("Deploy") && Row == Cursor;
        if ((Mode == TEXT("Deploy") && !Here) || (!Stands && !Rising && Row == INDEX_NONE))
            continue;
        const int Cost = Row != INDEX_NONE ? World->GetArrayField(TEXT("orders"))[Row]->AsObject()->GetIntegerField(TEXT("cost")) : 0;
        const bool Dear = Cost > Marks();
        const FString Say = Stands ? FString(Works[Plot.Kind]) : Rising ? FString(TEXT("Being built")) : FString::Printf(TEXT("Build %s  ·  %d"), Works[Plot.Kind], Cost);
        const double W = B.TextWidth(Say, 15, true) + 50;
        P Q(Plot.Foot.X, Stands || Rising ? FMath::Max(Plot.Top.Y - 14, Top + 74) : Plot.Foot.Y - 58);
        if (!Stands && !Rising)
        {
            // The board stands where it covers nobody, as long as it finds such a place.
            static const double Heights[] = {58, 96, 134, -26, 178, 222, 266, 310};
            constexpr int Ways = UE_ARRAY_COUNT(Heights);
            const double West = (Mode == TEXT("Layers") ? Rim + Rail : Rim + Column) + W * .5 + 10, East = CardX - W * .5 - 14;
            auto Spot = [&](int Way) { return P(FMath::Clamp(Plot.Foot.X, West, East), Plot.Foot.Y - Heights[Way]); };
            auto Sign = [&](int Way) { return FBox2D(Spot(Way) - P(W * .5 + 4, 17), Spot(Way) + P(W * .5 + 4, 17)); };
            auto Clashes = [&](int Way) { return Boards.ContainsByPredicate([&](const FBox2D &Old) { return Old.Intersect(Sign(Way)); }); };
            auto Hides = [&](int Way) {
                return Clashes(Way) || B.Sight->People.ContainsByPredicate([&](const FDeepSight::FPerson &One) {
                    const double Half = 42 * One.Scale;
                    return FBox2D(P(One.Feet.X - Half, One.Head.Y), P(One.Feet.X + Half, One.Feet.Y)).Intersect(Sign(Way));
                });
            };
            int &Way = Raised[Plot.Kind];
            for (int Try = 0; Try < Ways && Hides(Way); ++Try)
                Way = (Way + 1) % Ways;
            // In a crowd it may cover a person, but never another board.
            for (int Try = 0; Try < Ways && Clashes(Way); ++Try)
                Way = (Way + 1) % Ways;
            Q = Spot(Way);
        }
        Boards.Add(FBox2D(Q - P(W * .5, 14), Q + P(W * .5, 14)));
        FTouch Touch;
        // Above a crowd, a thin line says which plot the board means, and only the board can be pressed.
        const bool High = !Stands && !Rising && Plot.Foot.Y - Q.Y > 140;
        if (!Stands && !Rising && Row != INDEX_NONE && !Here)
            if (auto *Screen = FScreen::Painting())
            {
                QuestControls::FTarget Ground{High ? Boards.Last().ExpandBy(4) : FBox2D(P(Q.X - 64, FMath::Min(Q.Y, Plot.Foot.Y - 58) - 24), P(Q.X + 64, FMath::Max(Q.Y + 16, Plot.Foot.Y + 4))), Visit(Deploy, Row)};
                Ground.Roams = true;
                Touch = Screen->Add(Ground);
            }
        const C Ink = Stands ? Green : Rising ? Sea : Dear ? Ruby : Touch.Over || Here ? Sun : Mix(Ivory, Mute, .5);
        if (High)
            B.Box(Q.X - .75, Q.Y + 15, 1.5, Plot.Foot.Y - Q.Y - 21, A(Ink, .4));
        B.Fade(Q.X - W * .5, Q.Y - 14, W, 28, A(Coal, Touch.Over || Here ? .88 : .66), A(Coal, .5));
        B.Box(Q.X - W * .5, Q.Y + 13, W, 1.8, A(Ink, .8));
        WorkSign(B, {Q.X - W * .5 + 18, Q.Y}, 9, Plot.Kind, Ink);
        B.Text(Say, Q.X + 14, Q.Y, 15, Touch.Over || Here ? Ivory : Ink, true);
    }
}

void FDeepPage::Log(double X, double Y, double W, int Most)
{
    const auto &Past = B.L(TEXT("history"));
    if (Past.IsEmpty())
        return;
    const int Shown = FMath::Min(Most, Past.Num());
    B.Fade(X - 14, Y - 18, W + 28, 34 + 25 * Shown, Dye(0x0b1120, .8), Dye(0x0b1120, .62));
    B.Text(TEXT("Lately"), X, Y, 15, Torch, false, true);
    B.Box(X + 58, Y, W - 58, 1.2, A(Brass, .5));
    for (int I = 0; I < Shown; ++I)
    {
        const auto One = Past[I]->AsObject();
        Y += 25;
        B.Text(FString::Printf(TEXT("L%d"), One->GetIntegerField(TEXT("layer"))), X, Y, 15, Mute, false, false, 32);
        B.Text(One->GetStringField(TEXT("name")), X + 36, Y, 15, Ivory, false, false, W - 176);
        FString Badge = One->GetStringField(TEXT("badge"));
        if (Badge.StartsWith(TEXT("+0 "))) // Nobody builds for the money.
            Badge = TEXT("Stands");
        B.Text(Badge.IsEmpty() ? One->GetStringField(TEXT("sub")) : Badge, X + W - 66, Y, 15, Signal(One), true, true, 130);
    }
}

// The orders, or the squads that are out.
void FDeepPage::Ledger()
{
    const auto &Rows = B.L(TEXT("rows"));
    const double X = Rim, W = Column, High = 56;
    // The list moves only when the selection would leave it, so a row that was
    // pressed stays under the pointer.
    constexpr int Most = 9;
    static int From = 0;
    static FString Page;
    if (Page != Mode)
        From = Cursor - 4;
    Page = Mode;
    From = FMath::Clamp(FMath::Clamp(From, Cursor - Most + 2, Cursor - 1), 0, FMath::Max(0, Rows.Num() - Most));
    const int Shown = FMath::Min(Most, Rows.Num());
    const bool Out = Mode == TEXT("Active");
    // Quest lists its orders layer by layer. Each layer has a line of its own.
    constexpr double Break = 25;
    auto LayerOf = [&](int I) { return Rows[I]->AsObject()->GetIntegerField(TEXT("layer")); };
    auto Begins = [&](int I) { return !Out && (I == From || LayerOf(I) != LayerOf(I - 1)); };
    double Long = Shown * High;
    for (int I = From; I < From + Shown; ++I)
        Long += Begins(I) ? Break : 0;
    B.Scrolling();
    B.Fade(X - 8, Top, W + 16, 40 + FMath::Max(High, Long) + 8, Dye(0x0b1120, .82), Dye(0x0b1120, .62));
    B.Text(Out ? TEXT("Squads below") : TEXT("Orders"), X + 6, Top + 20, 18, Ivory, false, true, 186);
    const int Spare = FMath::Max(0, int(B.N(TEXT("capacity")) - B.N(TEXT("active"))));
    B.Text(Out ? FString::Printf(TEXT("%d of %.0f"), int(B.N(TEXT("active"))), B.N(TEXT("capacity")))
               : !Spare ? FString(TEXT("Every squad is out")) : B.N(TEXT("ready")) < 1 ? FString(TEXT("Nobody is ready")) : FString::Printf(TEXT("%d %s free"), Spare, Spare > 1 ? TEXT("squads") : TEXT("squad")),
           X + W - 66, Top + 21, 15, Out || (Spare && B.N(TEXT("ready")) > 0) ? Sea : Ruby, true, true, 132);
    if (Rows.IsEmpty())
    {
        B.Text(Out ? TEXT("Nobody is below.") : TEXT("No orders. New ones come soon."), X + W * .5, Top + 66, 16, Mute, true, false, W - 20);
        Log(X + 6, Top + 122, W - 12, 5);
        return;
    }
    const auto Aim = Goal();
    double Pinned = -1;
    if (Out || !Aim->TryGetNumberField(TEXT("row"), Pinned))
        Pinned = -1;
    double Y = Top + 40 - High;
    for (int I = From; I < From + Shown; ++I)
    {
        const auto One = Rows[I]->AsObject();
        Y += High;
        if (Begins(I))
        {
            const int Layer = LayerOf(I);
            const C Rule = TierHue(Layer);
            const FString Say = FString::Printf(TEXT("Layer %d"), Layer);
            const double Wide = B.TextWidth(Say, 15, true);
            B.Text(Say, X + 6, Y + 11, 15, Mix(Rule, Ivory, .25), false, true);
            const bool Shut = Layer == Aim->GetIntegerField(TEXT("layer"));
            if (Shut)
                B.Text(TEXT("sealed"), X + Wide + 14, Y + 11, 15, Ruby);
            const double Rest = X + Wide + (Shut ? 68 : 16);
            B.Box(Rest, Y + 11, X + W - Rest, 1.2, A(Rule, .4));
            Y += Break;
        }
        const bool Here = I == Cursor;
        const C Hue = Signal(One), Deepness = TierHue(One->GetIntegerField(TEXT("layer")));
        B.Fade(X, Y, W, High - 5, Here ? Dye(0x5d4638, .97) : Dye(0x1a2637, .82), Here ? Dye(0x33242f, .97) : Dye(0x0d1524, .82));
        B.Box(X, Y, 3, High - 5, Deepness);
        FString Name = One->GetStringField(TEXT("name"));
        Sigil(B, {X + 27, Y + 25}, 19, One);
        // An order that somebody carries out already is not what comes next.
        const auto &Offers = World->GetArrayField(TEXT("orders"));
        const bool Sent = !Out && Offers.IsValidIndex(I) && Offers[I]->AsObject()->GetBoolField(TEXT("underWay")), Next = I == int(Pinned) && !Sent;
        const bool Night = !Out && !Sent && !Next && I == Overnight(), Tagged = Next || Sent || Night;
        B.Text(Name, X + 54, Y + 16, 17, Here ? Ivory : Mix(Ivory, Mute, .4), false, true, Tagged ? 124 : 174);
        if (Tagged)
        {
            const C Tag = Sent ? Sea : Night ? Dye(0xb9b4ff) : Sun;
            B.Box(X + 184, Y + 7, 42, 18, A(Tag, .16));
            B.Text(Sent ? TEXT("Sent") : Night ? TEXT("Night") : TEXT("Next"), X + 205, Y + 16, 15, Tag, true, true, 40);
        }
        double Fill = One->GetNumberField(TEXT("fill")), Left = 0;
        FString Sub = One->GetStringField(TEXT("sub")), Badge = One->GetStringField(TEXT("badge"));
        One->TryGetStringField(TEXT("terms"), Sub);
        if (Out && One->TryGetNumberField(TEXT("remaining"), Left))
        {
            Sub = FString::Printf(TEXT("Layer %d"), One->GetIntegerField(TEXT("layer")));
            // Two squads can do the same work. The names tell them apart.
            if (const auto &Squads = World->GetArrayField(TEXT("missions")); Squads.IsValidIndex(I))
            {
                TArray<FString> Names;
                for (const auto &Value : Squads[I]->AsObject()->GetArrayField(TEXT("squad")))
                    if (const View *Who = People.Find(int(Value->AsNumber())))
                        Names.Add(Called((*Who)->GetStringField(TEXT("name"))));
                if (Names.Num())
                    Sub += TEXT("  ·  ") + Names[0] + (Names.Num() > 1 ? FString::Printf(TEXT(" +%d"), Names.Num() - 1) : FString());
            }
            Badge = Wait(int(Left));
        }
        B.Text(Sub, X + 54, Y + 36, 15, Mute, false, false, 186);
        const bool Dear = !Out && One->HasField(TEXT("cost")) && One->GetNumberField(TEXT("cost")) > Marks();
        Ends(Badge, X + W - 10, Y + 25, 16, Dear ? Ruby : Out ? Sea : Sun, true, 88);
        if (Out && Fill >= 0)
            B.Box(X + 3, Y + High - 8, (W - 3) * FMath::Clamp(Fill, 0., 1.), 3, Sea);
        bool Calls = false;
        if (Out && One->TryGetBoolField(TEXT("event"), Calls) && Calls)
            B.Star({X + W - 112, Y + 25}, 9, Torch);
        if (Here)
            B.Focus({X + W * .5, Y + (High - 5) * .5}, W, High - 5, Sun);
        if (Dialog.IsEmpty() || Dialog == TEXT("Help"))
            B.Pick(TEXT("crew"), I, 0, X, Y, W, High - 5, {}, {}, TEXT("Enter"));
    }
    if (Rows.Num() > Most)
    {
        const double Tall = Long - 5;
        B.Box(X + W + 3, Top + 40, 3, Tall, A(Steel, .3));
        B.Box(X + W + 3, Top + 40 + Tall * From / Rows.Num(), 3, Tall * Most / Rows.Num(), Torch);
    }
    if (!Out || Rows.Num() > 3 || !Current)
        return;
    // Whoever works on this side of the hall must not stand behind the past.
    const double Under = Top + 40 + Rows.Num() * High;
    // Missions count from one again in every account.
    static TPair<int, double> Hidden;
    const TPair<int, double> Told(Current->GetIntegerField(TEXT("id")), World->GetObjectField(TEXT("chronicle"))->GetNumberField(TEXT("since")));
    if (const auto &Squads = World->GetArrayField(TEXT("missions")); B.Sight && Squads.IsValidIndex(Cursor))
        for (const auto &Value : Squads[Cursor]->AsObject()->GetArrayField(TEXT("squad")))
            if (B.Sight->People.ContainsByPredicate([&](const FDeepSight::FPerson &Who) { return Who.Id == int(Value->AsNumber()) && Who.Feet.X - 58 * Who.Scale < X + W + 8 && Who.Feet.Y > Under && Who.Head.Y < Under + 176; }))
                Hidden = Told;
    if (Hidden != Told)
        Log(X + 6, Under + 34, W - 12, 5);
}

// Thirty layers on one root. Further down, the rail follows whoever goes there.
void FDeepPage::Gauge()
{
    const auto &Floors = World->GetArrayField(TEXT("layers"));
    const auto &Rows = B.L(TEXT("rows"));
    const double X = Rim - 8, W = Rail, Step = 24, Line = X + 60;
    B.Scrolling();
    B.Fade(X, Top - 4, W, Step * 30 + 8, Dye(0x0b1120, .84), Dye(0x0b1120, .7));
    int Cleared = 0;
    for (const auto &Value : Floors)
        if (Value->AsObject()->GetBoolField(TEXT("cleared")))
            Cleared = FMath::Max(Cleared, Value->AsObject()->GetIntegerField(TEXT("layer")));
    const int Now = Rows.IsValidIndex(Cursor) ? Rows[Cursor]->AsObject()->GetIntegerField(TEXT("layer")) : 1;
    const int Last = FMath::Max(30, Cleared + 1), Places = Last > 30 ? 28 : 30, From = FMath::Clamp(Now - Places + 4, 1, Last - Places + 1);
    const double Y0 = Top + (Last > 30 ? Step : 0);
    const double Reach = Y0 + Step * (FMath::Min(Cleared - From + 1, Places) - .5) + 4;
    B.Line(Line, Y0, Line, Y0 + Step * Places, A(Dye(0x6d4c3c), .9), 6);
    B.Line(Line, Y0, Line, FMath::Max(Y0, Reach), Dye(0xffa04a), 2.6);
    TMap<int, int> Squads;
    for (const auto &Value : World->GetArrayField(TEXT("missions")))
        Squads.FindOrAdd(Value->AsObject()->GetIntegerField(TEXT("layer")))++;
    TMap<int, int> RowAt;
    for (int I = 0; I < Rows.Num(); ++I)
        RowAt.Add(Rows[I]->AsObject()->GetIntegerField(TEXT("layer")), I);
    const FString Deeper = (Rows.Num() ? FString::Printf(TEXT("QuestPick:crew:%d,0\n"), Rows.Num() - 1) : FString()) + TEXT("Down");
    for (int L = From; L < From + Places; ++L)
    {
        const double Y = Y0 + Step * (L - From + .5);
        const int *Row = RowAt.Find(L);
        const bool Open = L <= Cleared, Front = L == Cleared + 1, Here = Row && *Row == Cursor;
        const C Hue = TierHue(L);
        const FWell *Well = WellAt(L);
        FTouch Touch;
        if (Row && !Asks())
            B.Pick(TEXT("crew"), *Row, 0, X + 4, Y - Step * .5, W - 8, Step);
        else if (!Row && Dialog.IsEmpty() && !Asks())
            // Nobody has been there. This says why, as the key for the way down does.
            Touch = B.Touch(X + 4, Y - Step * .5, W - 8, Step, Deeper);
        if (Here || Touch.Over)
        {
            B.Fade(X + 4, Y - Step * .5, W - 8, Step, Dye(0x76533a, .95), Dye(0x3c2725, .95));
            B.Box(X + 4, Y - Step * .5, 3, Step, Sun);
        }
        if (Well)
        {
            B.Gem({Line, Y}, 10, 11, Open ? Dye(Well->Hue) : Steel);
            B.Gem({Line, Y}, 7, 8, Open ? Mix(Dye(Well->Hue), Ivory, .35) : Inkstone);
        }
        else
        {
            B.Disc({Line, Y}, 5.4, Open ? Torch : Steel, 12);
            B.Disc({Line, Y}, 3.4, Open ? Sun : Inkstone, 12);
        }
        B.Text(FString::FromInt(L), X + 30, Y, 15, Here ? Ivory : Open ? Mix(Hue, Ivory, .25) : A(Mute, .5), true, Open || Front);
        if (Front)
        {
            B.Light({Line, Y}, 22, 20, A(Ruby, .5));
            B.Gem({Line, Y}, 5, 7, Ruby);
            B.Text(TEXT("Sealed"), X + 80, Y, 15, Ruby, false, true, 60);
        }
        else if (Open && Floors.IsValidIndex(L - 1))
        {
            const auto &Built = Floors[L - 1]->AsObject()->GetArrayField(TEXT("built"));
            for (int K = 0; K < FMath::Min(4, Built.Num()); ++K)
                if (Built[K]->AsBool())
                    WorkSign(B, {X + 88 + K * 21., Y}, 7, K, Here ? Ivory : Mix(Hue, Ivory, .3));
                else
                    B.Disc({X + 88 + K * 21., Y}, 1.6, A(Mute, .4), 6);
        }
        else if (Well)
            B.Text(TEXT("Core"), X + 80, Y, 15, A(Mute, .55), false, false, 80);
        if (const int *Below2 = Squads.Find(L))
            for (int K = 0; K < FMath::Min(3, *Below2); ++K)
            {
                // One lamp for each squad that is down there.
                B.Light({X + W - 16 - K * 13., Y}, 12, 12, A(Sea, .5));
                B.Disc({X + W - 16 - K * 13., Y}, 3.6, Sea, 10);
            }
    }
    if (Last <= Places)
        return;
    // There is more in this direction. A press goes there.
    auto More = [&](double Y, double Way, const FString &Say, int To) {
        FTouch Touch;
        if (const int *Row = RowAt.Find(To); Row && Dialog.IsEmpty())
            Touch = B.Touch(X + 4, Y - Step * .5, W - 8, Step, Visit(Layers, *Row));
        const C Ink = Touch.Over ? Sun : Torch;
        B.Tri({Line - 6, Y - 4 * Way}, {Line + 6, Y - 4 * Way}, {Line, Y + 5 * Way}, Ink);
        B.Text(Say, X + 80, Y, 15, Touch.Over ? Ivory : Mute, false, false, 110);
    };
    if (From > 1)
        More(Y0 - Step * .5, -1, FString::Printf(TEXT("%d more above"), From - 1), FMath::Max(1, From - Places + 4));
    if (From + Places <= Last)
        More(Y0 + Step * (Places + .5), 1, FString::Printf(TEXT("%d more below"), Last - From - Places + 1), Cleared);
}

// Everybody, in one line along the floor.
void FDeepPage::Company()
{
    const bool Hiring = Mode == TEXT("Recruit"), Tall = !Below;
    const auto &Rows = B.L(TEXT("rows"));
    // Whoever is lost keeps the place in the line until the report is closed.
    List Mercs = World->GetArrayField(TEXT("mercs"));
    const int Alive = Mercs.Num();
    Mercs.Append(World->GetArrayField(TEXT("missing")));
    const auto &All = Hiring || Staging ? Rows : Mercs;
    const int Places = Hiring || Staging ? All.Num() : FMath::Max(int(B.N(TEXT("rosterMax"))), All.Num());
    const double High = Tall ? 116 : 50, Y = Floor - High, Full = 1600 - 2 * Rim;
    const double Cell = FMath::Min(Tall ? 122. : 156., Full / FMath::Max(1, Places));
    const double X0 = Tall ? Rim : Rim + (Full - Cell * Places) * .5;
    B.Fade(0, Y - 22, 1600, 22, Dye(0x070b16, 0), Dye(0x070b16, .8));
    B.Fade(0, Y, 1600, 900 - Y, Dye(0x070b16, .8), Dye(0x070b16, .97));
    if (Tall)
    {
        B.Scrolling();
        if (auto *Screen = FScreen::Painting())
            Screen->Repeat(true, true);
    }
    if (!Places)
        B.Text(Hiring ? TEXT("Everybody here has been hired.") : TEXT("Nobody is ready to go down."), 800, Y + High * .5, 17, Mute, true);
    const auto Line = Hiring ? TArray<int>() : Standing(All);
    const bool Tight = !Tall && Cell < 125;
    for (int At = 0; At < Places; ++At)
    {
        const double X = X0 + At * Cell, W = Cell - 5, Mid = X + W * .5;
        const int I = Line.IsValidIndex(At) ? Line[At] : At;
        if (I >= All.Num())
        {
            // Room for one more.
            B.Fade(X, Y, W, High - 4, Dye(0x141d2c, .5), Dye(0x0d1422, .5));
            FTouch Touch;
            if (Dialog.IsEmpty() && !Asks() && I == All.Num())
                Touch = B.Touch(X, Y, W, High - 4, Visit(Recruit));
            const C Ink = Touch.Over ? Sun : A(Mute, I == All.Num() ? .7 : .3);
            const P Q(Tall ? Mid : X + 24, Y + (Tall ? 40 : 23));
            B.Line(Q.X - 9, Q.Y, Q.X + 9, Q.Y, Ink, 2.4);
            B.Line(Q.X, Q.Y - 9, Q.X, Q.Y + 9, Ink, 2.4);
            if (I == All.Num())
                B.Text(TEXT("Hire"), Tall ? Mid : X + 66, Y + (Tall ? 78 : 23), 15, Ink, true, true, W - 8);
            continue;
        }
        const auto Who = All[I]->AsObject();
        const int Id = Who->GetIntegerField(TEXT("id"));
        const View *Known = People.Find(Id);
        const bool Gone = !Hiring && !Staging && I >= Alive, Fallen = Gone && !Unheard(Who);
        const FString State = Hiring ? FString() : Fallen ? FString(TEXT("Lost")) : Gone ? FString(TEXT("Deployed")) : Known ? (*Known)->GetStringField(TEXT("status")) : FString(TEXT("Ready"));
        const bool Chosen = Staging && Who->GetBoolField(TEXT("chosen")), Here = Tall && I == Cursor;
        const bool Dear = Hiring && !Who->GetBoolField(TEXT("available"));
        const bool Away = State == TEXT("Deployed"), Hurt = State == TEXT("Injured");
        const C Hue = Signal(Who), Mood = Chosen ? Green : Away ? Sea : Hurt || Fallen ? Ruby : Hue;
        B.Fade(X, Y, W, High - 4, Here ? Dye(0x5d4638) : Chosen ? Dye(0x1d463c, .95) : Dye(0x1b2738, .9), Here ? Dye(0x33242f) : Dye(0x0e1624, .92));
        B.Box(X, Y, W, 2.2, A(Mood, Here ? 1 : .7));
        FString Note;
        if (Fallen)
            Note = TEXT("Did not return");
        else if (Away)
        {
            for (const auto &Value : World->GetArrayField(TEXT("missions")))
                if (Value->AsObject()->GetIntegerField(TEXT("id")) == Who->GetIntegerField(TEXT("mission")))
                    Note = FString::Printf(TEXT("Layer %d"), Value->AsObject()->GetIntegerField(TEXT("layer")));
        }
        else if (Hurt)
        {
            // The whole time, wherever it can be read.
            const double Space = Tall ? W - 8 : W - (Tight ? 32 : 51);
            Note = Known ? TEXT("Hurt ") + Healing(*Known) : FString(TEXT("Hurt"));
            if (Known && B.TextWidth(Note, 15, Tall) > Space * 1.08)
                Note = TEXT("Hurt ") + Brief(Healing(*Known));
        }
        else if (Tight)
            Note = FString::FromInt(Who->GetIntegerField(TEXT("power")));
        else
            Note = Hiring ? FString::Printf(TEXT("%d marks"), Who->GetIntegerField(TEXT("cost")))
                          : FString::Printf(TEXT("%d power"), Who->GetIntegerField(TEXT("power")));
        const C Said = Dear ? Ruby : Hiring ? Sun : Away || Hurt || Fallen ? Mood : Chosen ? Green : Ivory;
        const FString Name = Called(Who->GetStringField(TEXT("name")));
        if (Tall)
        {
            Portrait(B, {Mid, Y + 39}, 27, Who);
            B.Text(Name, Mid, Y + 80, 16, Here || Chosen ? Ivory : Mix(Ivory, Mute, .4), true, true, W - 8);
            B.Text(Note, Mid, Y + 99, 15, Said, true, true, W - 8);
            if (Chosen)
            {
                B.Disc({X + W - 16, Y + 17}, 10, Coal, 16);
                B.Stroke({X + W - 21, Y + 17}, {X + W - 17, Y + 21}, Green, 3);
                B.Stroke({X + W - 17, Y + 21}, {X + W - 10, Y + 12}, Green, 3);
            }
            else if (!Hiring && !Staging && Known && (*Known)->GetBoolField(TEXT("promotable")))
                Chevrons(B, {X + W - 15, Y + 18});
        }
        else
        {
            const double Face = Tight ? 11 : 15, Text = Tight ? 29 : 48;
            Portrait(B, {X + (Tight ? 15 : 25), Y + 24}, Face, Who);
            B.Text(Name, X + Text, Y + 15, 15, Mix(Ivory, Mute, .3), false, !Tight, W - Text - 3);
            B.Text(Note, X + Text, Y + 33, 15, Said, false, false, W - Text - 3);
        }
        if (Here)
            B.Focus({Mid, Y + (High - 4) * .5}, W, High - 4, Sun);
        if (!Asks() && !Gone)
        {
            if (Tall)
                B.Pick(TEXT("crew"), I, 0, X, Y, W, High - 4, Staging ? TEXT("SpaceBar") : TEXT(""), {}, Hiring ? TEXT("Enter") : TEXT(""));
            else
                B.Touch(X, Y, W, High - 4, Visit(Roster, Who->GetIntegerField(TEXT("row"))));
        }
    }
}

double FDeepPage::Title(const FString &Name, const FString &Sub, C Hue, const View &Sign)
{
    const P Q(CardX + 46, Top + 46);
    B.Light(Q, 90, 74, A(Hue, .16));
    if (Sign)
        Sigil(B, Q, 29, Sign);
    B.Text(Name, CardX + 88, Top + 34, 22, Ivory, false, true, CardW - 104);
    B.Text(Sub, CardX + 88, Top + 61, 16, Hue, false, true, CardW - 104);
    return Top + 92;
}
double FDeepPage::Stats(const View &From, double X, double Y, double W)
{
    const auto &All = From->GetArrayField(TEXT("stats"));
    if (All.IsEmpty())
        return Y;
    const double Span = W / All.Num();
    for (int I = 0; I < All.Num(); ++I)
    {
        const auto One = All[I]->AsObject();
        B.Box(X + I * Span, Y, Span - 4, 52, A(Inkstone, .82));
        B.Text(One->GetStringField(TEXT("label")), X + Span * (I + .5) - 2, Y + 15, 15, Mute, true, false, Span - 12);
        B.Text(One->GetStringField(TEXT("value")), X + Span * (I + .5) - 2, Y + 36, 18, Signal(One), true, true, Span - 10);
    }
    return Y + 62;
}
double FDeepPage::Lines(const List &All, double X, double Y, double W, double Step)
{
    for (const auto &Value : All)
    {
        const auto One = Value->AsObject();
        const FString Label = One->GetStringField(TEXT("label"));
        FString Say = One->GetStringField(TEXT("value"));
        if (Say.Contains(TEXT("[Space]"))) // The terminal has no pointer.
            Say = TEXT("Choose somebody");
        const double Room = FMath::Min(W * .46, B.TextWidth(Label, 15, false) + 10);
        if (B.TextWidth(Say, 16, true) > (W - Room) * 1.12)
        {
            // Too long for one line. It keeps its size and takes another.
            B.Text(Label, X, Y + Step * .5, 15, Mute);
            Y = B.Wrap(Say, X, Y + Step * 1.3, 16, Signal(One), W, 20) - 2;
            B.Box(X, Y - 1, W, 1, A(Steel, .2));
            continue;
        }
        B.Text(Label, X, Y + Step * .5, 15, Mute, false, false, Room);
        const double Wide = FMath::Min(W - Room - 4, B.TextWidth(Say, 16, true));
        B.Text(Say, X + W - Wide, Y + Step * .5, 16, Signal(One), false, true, W - Room - 4);
        B.Box(X, Y + Step - 1, W, 1, A(Steel, .2));
        Y += Step;
    }
    return Y;
}

void FDeepPage::OrderCard(double &Y)
{
    const double X = CardX + 16, W = CardW - 32;
    if (!Current)
    {
        Y = Top + 30;
        B.Text(TEXT("No orders yet"), CardX + CardW * .5, Y, 22, Ivory, true, true, W);
        Y = B.Wrap(TEXT("The company is still reading the rock. New orders come soon."), X, Y + 38, 16, Mix(Ivory, Mute, .25), W, 22);
        return;
    }
    const int Layer = Detail->GetIntegerField(TEXT("layer"));
    Y = Emblem(Layer);
    // Quest tells what lies behind a seal. That belongs to the moment it breaks.
    const FString Kind = Detail->GetStringField(TEXT("kind"));
    const bool Seal = Kind == TEXT("BRK") || Kind == TEXT("GAT");
    FString Story = Detail->GetStringField(TEXT("body"));
    if (Seal)
        Detail->TryGetStringField(TEXT("description"), Story);
    Y = B.Wrap(Story.IsEmpty() ? Uncharted(Layer) : Story, X, Y + 10, 16, Mix(Ivory, Mute, .25), W, 21) + 6;
    const auto &Offers = World->GetArrayField(TEXT("orders"));
    const auto Order = Offers.IsValidIndex(Cursor) ? Offers[Cursor]->AsObject() : View();
    if (!Order)
        return;
    const bool Safe = Order->GetBoolField(TEXT("safe"));
    Terms(X, Y, W, Safe, !Safe && Order->GetArrayField(TEXT("crew")).Num() && Order->GetIntegerField(TEXT("power")) < Order->GetIntegerField(TEXT("need")));
    // Who would go. F sends them, and Enter lets the player choose.
    const int Need = Order->GetIntegerField(TEXT("need")), Best = Order->GetIntegerField(TEXT("power"));
    const auto &Crew = Order->GetArrayField(TEXT("crew"));
    if (Safe)
        B.Text(TEXT("Anyone can do this, and everybody learns."), X, Y + 11, 15, Green, false, false, W);
    else
    {
        // Quest's own odds for the people below.
        const bool Strong = Best >= Need;
        const C Odds = Crew.IsEmpty() ? Mute : Dye(Order->GetIntegerField(TEXT("forecastColor")));
        B.Text(Crew.IsEmpty() ? FString(TEXT("Power")) : Order->GetStringField(TEXT("forecast")), X, Y + 11, 16, Odds, false, true, W - 134);
        Ends(FString::Printf(TEXT("%d of %d power"), Best, Need), X + W, Y + 11, 15, Strong ? Green : Ruby, true, 130);
        QuestEnamel::Meter(B, X, Y + 27, W, 8, double(Best) / FMath::Max(1, Need), Strong ? Green : Ruby);
        Y += 18;
        if (!Crew.IsEmpty())
            Y = B.Wrap(Worst(Kind, Strong), X, Y + 31, 15, Strong ? Mute : Ruby, W, 19) - 13;
    }
    Y += 24;
    if (Crew.IsEmpty())
        B.Text(TEXT("Nobody is ready to go."), X, Y + 14, 16, Ruby);
    for (int I = 0; I < Crew.Num(); ++I)
        if (const View *Who = People.Find(int(Crew[I]->AsNumber())))
        {
            const P Q(X + 26 + I * 63., Y + 22);
            Portrait(B, Q, 19, *Who);
            B.Text(Called((*Who)->GetStringField(TEXT("name"))), Q.X, Q.Y + 32, 15, Mix(Ivory, Mute, .3), true, false, 61);
        }
    Y += Crew.IsEmpty() ? 34 : 70;
    const FString Advice = Order->GetStringField(TEXT("advice"));
    Caution(Advice, X, Y, W);
    if (!Safe && !Crew.IsEmpty() && Best >= Need && Advice.IsEmpty())
    {
        // Whoever is left at the fire did not get lost.
        TSet<int> Rest;
        for (const auto &Pair : People)
            if (Pair.Value->GetStringField(TEXT("status")) == TEXT("Ready"))
                Rest.Add(Pair.Key);
        for (const auto &Value : Crew)
            Rest.Remove(int(Value->AsNumber()));
        if (Rest.Num())
        {
            const FString Stay = Named(Rest) + (Rest.Num() == 1 ? TEXT(" stays") : TEXT(" stay"));
            Y = B.Wrap(Stay + (B.N(TEXT("capacity")) - B.N(TEXT("active")) > 1 ? TEXT(" free for another squad.") : Crew.Num() == 5 ? TEXT(" here. Five are a full squad.") : TEXT(" here. More people would not make it likelier.")), X, Y + 6, 15, Mute, W, 19) + 2;
        }
    }
    const FString Build = Order->GetStringField(TEXT("build"));
    if (!Build.IsEmpty())
    {
        for (const auto &Value : Detail->GetArrayField(TEXT("lines")))
            if (Value->AsObject()->GetStringField(TEXT("label")) == TEXT("Permanent"))
                Y = B.Wrap(Value->AsObject()->GetStringField(TEXT("value")), X, Y + 10, 16, Green, W, 20);
        // Quest has orders for three layers at a time, so a building can come too late.
        Y = B.Wrap(Build == Works[3]   ? FString(TEXT("It shortens the way to every deeper layer."))
                   : Build == Works[2] ? FString::Printf(TEXT("It counts at once, and squads work here until layer %d is open."), Layer + 3)
                                       : FString::Printf(TEXT("Squads work here until layer %d is open. Build it early."), Layer + 3),
                   X, Y + 8, 15, Sun, W, 19);
        return;
    }
    if (Order->GetBoolField(TEXT("underWay")))
        Y = B.Wrap(FString::Printf(TEXT("A squad is there already, back %s. A second one gains nothing if they succeed."), *Due(Order)), X, Y + 8, 16, Sea, W, 20) + 4;
    else if (double Left = 0; Seal && Best < Need && Goal()->TryGetNumberField(TEXT("wait"), Left) && Left > 0)
        Y = B.Wrap(FString::Printf(TEXT("Your best people are out or hurt. In %s the best five have %d power. That is enough."), *Wait(int(Left)), Goal()->GetIntegerField(TEXT("later"))), X, Y + 8, 16, Sea, W, 20) + 4;
    if (Stretched(Order))
        Y = B.Wrap(Unpaid, X, Y + 8, 15, Sun, W, 19) + 4;
    if (Cursor == Overnight())
        Y = B.Wrap(TEXT("Good for the night: nothing else brings more while nobody looks in."), X, Y + 8, 15, Dye(0xb9b4ff), W, 19) + 4;
    if (Kind == TEXT("BRK"))
    {
        Y += 6;
        Heart(Layer, X, Y, W, false);
        if (Layer > 30)
            Y = B.Wrap(TEXT("All six cores are awake. Whoever goes on goes for marks and for the record."), X, Y + 8, 15, Mix(Ivory, Mute, .25), W, 19);
    }
    for (const auto &Value : Detail->GetArrayField(TEXT("lines")))
        if (const FString Label = Value->AsObject()->GetStringField(TEXT("label")); Label != TEXT("Power target") && Label != TEXT("Shortfall"))
            Y = Lines({Value}, X, Y, W);
    Y = B.Wrap(Detail->GetStringField(TEXT("tip")), X, Y + 15, 15, Sun, W, 19);
}

// What speaks against this order at this moment.
void FDeepPage::Caution(const FString &Say, double X, double &Y, double W)
{
    if (Say.IsEmpty())
        return;
    const double Deep = 20. * FMath::CeilToInt(B.TextWidth(Say, 16, false) / ((W - 26) * .94)) + 14;
    B.Box(X, Y + 2, W, Deep, A(Torch, .15));
    B.Box(X, Y + 2, 3, Deep, Torch);
    B.Wrap(Say, X + 14, Y + 19, 16, Torch, W - 26, 20);
    Y += Deep + 8;
}

// What an order costs, how long it takes and what it can do to people.
// Quest rates the job. Whoever is too weak for it is in more danger than that.
void FDeepPage::Terms(double X, double &Y, double W, bool Safe, bool Weak)
{
    const auto &All = Detail->GetArrayField(TEXT("stats"));
    const bool Dear = Detail->GetNumberField(TEXT("cost")) > Marks();
    for (int I = 0; I < All.Num(); ++I)
    {
        const auto One = All[I]->AsObject();
        const FString Label = One->GetStringField(TEXT("label"));
        const double Span = W / All.Num(), Left = X + I * Span;
        const C Ink = Label == TEXT("Cost") ? Dear ? Ruby : Sun : Label == TEXT("Risk") ? Safe ? Green : Weak ? Ruby : Signal(Detail) : Ivory;
        const FString Say = Label == TEXT("Cost") && Detail->GetIntegerField(TEXT("cost")) < 1 ? FString(TEXT("Free")) : One->GetStringField(TEXT("value"));
        B.Box(Left, Y, Span - 4, 52, A(Inkstone, .82));
        B.Text(Label, Left + Span * .5 - 2, Y + 15, 15, Mute, true, false, Span - 12);
        B.Text(Label != TEXT("Risk") ? Say : Safe ? FString(TEXT("None")) : Weak ? FString(TEXT("Very high")) : Say, Left + Span * .5 - 2, Y + 36, 18, Ink, true, true, Span - 10);
    }
    Y += 62;
}

void FDeepPage::Muster(double &Y)
{
    const double X = CardX + 16, W = CardW - 32;
    const int Layer = Detail->GetIntegerField(TEXT("layer")), Power = Detail->GetIntegerField(TEXT("power"));
    int Need = 0;
    Detail->TryGetNumberField(TEXT("minimum"), Need);
    Y = Emblem(Layer) + 2;
    FString Risk;
    Detail->TryGetStringField(TEXT("risk"), Risk);
    const bool Safe = Risk == TEXT("Safe"), Strong = Safe || Power >= Need;
    Terms(X, Y, W, Safe, Power > 0 && !Strong);
    B.Text(TEXT("Squad power"), X, Y + 12, 16, Mute);
    // Quest never asks for power on a safe job, so it is no target there.
    Ends(Safe ? FString::FromInt(Power) : FString::Printf(TEXT("%d of %d"), Power, Need), X + W, Y + 12, 20, Strong && Power ? Green : Power ? Ruby : Mute);
    QuestEnamel::Meter(B, X, Y + 31, W, 11, Safe ? Power > 0 : double(Power) / FMath::Max(1, Need), Strong ? Green : Ruby);
    Y += 58;
    const auto &Party = Detail->GetArrayField(TEXT("rows"));
    for (int I = 0; I < 5; ++I)
    {
        const P Q(X + 28 + I * 63., Y + 26);
        if (!Party.IsValidIndex(I))
        {
            B.Ring(Q, 22, A(Steel, .5), 1.6, 28);
            continue;
        }
        const auto Who = Party[I]->AsObject();
        Portrait(B, Q, 22, Who);
        B.Text(Called(Who->GetStringField(TEXT("name"))), Q.X, Q.Y + 36, 15, Ivory, true, false, 60);
    }
    Y += 78;
    Caution(World->GetStringField(TEXT("advice")), X, Y, W);
    for (const auto &Value : Detail->GetArrayField(TEXT("lines")))
        if (Value->AsObject()->GetStringField(TEXT("label")) != TEXT("Squad power"))
            Y = Lines({Value}, X, Y, W, 27);
    const View Order = Planned();
    if (Order && Order->GetBoolField(TEXT("underWay")))
        Y = B.Wrap(FString::Printf(TEXT("A squad is there already, back %s. A second one gains nothing if they succeed."), *Due(Order)), X, Y + 15, 15, Sea, W, 19) - 6;
    if (Order && Stretched(Order))
        Y = B.Wrap(Unpaid, X, Y + 15, 15, Sun, W, 19) - 6;
    if (!Safe && Power && !Strong)
        Y = B.Wrap(TEXT("They are too weak for this. Some may be hurt, or never come back."), X, Y + 15, 15, Ruby, W, 19);
    else
        Y = B.Wrap(Detail->GetStringField(TEXT("tip")), X, Y + 15, 15, Sun, W, 19);
}

double FDeepPage::Emblem(int Layer, FString Sub)
{
    if (Sub.IsEmpty())
        Sub = FString::Printf(TEXT("Layer %d  ·  %s"), Layer, *Detail->GetStringField(TEXT("tier")));
    const FString Name = Detail->GetStringField(TEXT("name"));
    int Build = INDEX_NONE;
    for (int K = 0; K < 4; ++K)
        if (Name.EndsWith(Works[K]))
            Build = K;
    if (Build == INDEX_NONE)
        return Title(Name, Sub, TierHue(Layer), Detail);
    const P Q(CardX + 46, Top + 46);
    B.Gem(Q, 27, 30, Brass);
    B.Gem(Q, 24, 27, Inkstone);
    WorkSign(B, Q, 14, Build, Sun);
    return Title(Name, Sub, TierHue(Layer), View());
}

// What the core of a layer gives, from the day that it wakes.
void FDeepPage::Heart(int Layer, double X, double &Y, double W, bool Awake)
{
    const FWell *Well = WellAt(Layer);
    for (const auto &Value : World->GetArrayField(TEXT("cores")))
        if (const auto One = Value->AsObject(); Well && One->GetIntegerField(TEXT("layer")) == Layer)
        {
            const C Hue = Dye(Well->Hue);
            B.Box(X, Y, W, 47, A(Hue, .14));
            B.Box(X, Y, 3, 47, Hue);
            B.Text(Awake || Mode == TEXT("Layers") ? FString(Awake ? TEXT("Core awake") : TEXT("Core asleep")) : FString(Well->Name), X + 14, Y + 14, 15, Hue, false, true, 116);
            Ends(FString::Printf(TEXT("+%d prestige a day"), One->GetIntegerField(TEXT("income"))), X + W - 8, Y + 14, 15, Awake ? Ivory : Mute, true, 164);
            B.Text(FString::Printf(TEXT("%s zones %d to %d on the road"), Awake ? TEXT("Opened") : TEXT("Opens"), One->GetIntegerField(TEXT("firstZone")), One->GetIntegerField(TEXT("lastZone"))), X + 14,
                   Y + 33, 15, Mute, false, false, W - 24);
            Y += 54;
        }
}

void FDeepPage::MissionCard(double &Y)
{
    const double X = CardX + 16, W = CardW - 32;
    if (!Current)
    {
        Y = Top + 30;
        B.Text(TEXT("The shaft is quiet"), CardX + CardW * .5, Y, 22, Ivory, true, true, W);
        Y = B.Wrap(TEXT("Nobody is below. Choose an order and send a squad down. They work while you travel, and also while Quest is closed."), X, Y + 38, 16,
                   Mix(Ivory, Mute, .25), W, 22);
        return;
    }
    const int Layer = Detail->GetIntegerField(TEXT("layer"));
    FString Risk;
    Detail->TryGetStringField(TEXT("risk"), Risk);
    const FString Place = FString::Printf(TEXT("Layer %d"), Layer);
    Y = Emblem(Layer, Place);
    // Quest's odds for the squad that went, not for the job in general.
    FString Odds = TEXT("No risk");
    C Mood = Green;
    if (const auto &Squads = World->GetArrayField(TEXT("missions")); Risk != TEXT("Safe") && Squads.IsValidIndex(Cursor))
    {
        Odds = Squads[Cursor]->AsObject()->GetStringField(TEXT("forecast"));
        Mood = Dye(Squads[Cursor]->AsObject()->GetIntegerField(TEXT("forecastColor")));
    }
    const double Beside = CardX + 88 + B.TextWidth(Place, 16, true) + 12;
    B.Text(TEXT("·  ") + Odds, Beside, Top + 61, 16, Mood, false, true, CardX + CardW - 16 - Beside);
    double Left = 0;
    Detail->TryGetNumberField(TEXT("remaining"), Left);
    B.Text(TEXT("Back in"), X, Y + 12, 16, Mute);
    Ends(Wait(int(Left)), X + W, Y + 12, 20, Sea);
    QuestEnamel::Meter(B, X, Y + 31, W, 11, FMath::Max(0., Detail->GetNumberField(TEXT("fill"))), Sea);
    const FString Story = Detail->GetStringField(TEXT("body"));
    Y = B.Wrap(Story.IsEmpty() ? Uncharted(Layer) : Story, X, Y + 66, 16, Mix(Ivory, Mute, .25), W, 21) + 4;
    for (const auto &Value : Detail->GetArrayField(TEXT("rows")))
    {
        const auto Who = Value->AsObject();
        Portrait(B, {X + 17, Y + 18}, 15, Who);
        B.Text(Who->GetStringField(TEXT("name")), X + 42, Y + 18, 16, Ivory, false, true, W - 104);
        Ends(FString::FromInt(Who->GetIntegerField(TEXT("power"))), X + W, Y + 18, 16, Signal(Who));
        Y += 37;
    }
    Y = B.Wrap(Detail->GetStringField(TEXT("tip")), X, Y + 15, 15, Sun, W, 19);
}

void FDeepPage::PersonCard(double &Y)
{
    const double X = CardX + 16, W = CardW - 32;
    const bool Hiring = Mode == TEXT("Recruit");
    if (!Current)
    {
        Y = Top + 30;
        B.Text(Hiring ? TEXT("Nobody new today") : TEXT("The company is gone"), CardX + CardW * .5, Y, 22, Ivory, true, true, W);
        Y = B.Wrap(Hiring ? Detail->GetStringField(TEXT("tip")) : FString(TEXT("Hire somebody before you send another squad down.")), X, Y + 38, 16, Mix(Ivory, Mute, .25), W, 22);
        return;
    }
    const C Hue = Signal(Detail);
    Y = Title(Detail->GetStringField(TEXT("name")), Detail->GetStringField(TEXT("archetype")) + TEXT("  ·  ") + Detail->GetStringField(TEXT("role")), Hue, Detail);
    B.Text(FString::Printf(TEXT("%s  ·  Level %d"), *Detail->GetStringField(TEXT("quality")), Detail->GetIntegerField(TEXT("level"))), X, Y + 10, 16, Hue);
    const View *Known = People.Find(Detail->GetIntegerField(TEXT("id")));
    const FString Status = Hiring ? Detail->GetStringField(TEXT("badge")) : Known ? (*Known)->GetStringField(TEXT("status")) : FString();
    const FString State = Status == TEXT("Injured") ? TEXT("Hurt ") + Healing(*Known) : Status;
    Ends(State, X + W, Y + 10, 16, Status == TEXT("Injured") ? Ruby : Status == TEXT("Deployed") ? Sea : Hiring && !Current->GetBoolField(TEXT("available")) ? Ruby : Green);
    Y = Stats(Detail, X, Y + 28, W);
    Y = B.Wrap(Detail->GetStringField(TEXT("body")), X, Y + 9, 16, Mix(Ivory, Mute, .25), W, 21) + 4;
    // Quest adds its history to this card. The ledger has it already.
    List Own;
    for (const auto &Value : Detail->GetArrayField(TEXT("lines")))
        if (const FString Label = Value->AsObject()->GetStringField(TEXT("label")); !Label.Contains(TEXT("·")) && Label != TEXT("Guild upgrade"))
            Own.Add(Value);
    for (const auto &Value : Own)
    {
        const auto One = Value->AsObject();
        const FString Say = One->GetStringField(TEXT("value"));
        if (B.TextWidth(Say, 16, true) < W * .6)
        {
            Y = Lines({Value}, X, Y, W, 26);
            continue;
        }
        B.Text(One->GetStringField(TEXT("label")), X, Y + 13, 15, Mute);
        Y = B.Wrap(Say, X, Y + 34, 16, Signal(One), W, 20);
    }
    Y = B.Wrap(Detail->GetStringField(TEXT("tip")), X, Y + 15, 15, Sun, W, 19);
}

void FDeepPage::LayerCard(double &Y)
{
    const double X = CardX + 16, W = CardW - 32;
    if (const auto &Squads = World->GetArrayField(TEXT("missions")); !Current && Squads.Num())
    {
        const auto One = Squads[0]->AsObject();
        Y = Top + 30;
        B.Text(TEXT("Somebody is down there"), CardX + CardW * .5, Y, 22, Ivory, true, true, W);
        Y = B.Wrap(FString::Printf(TEXT("Your first squad is on layer %d. They are back in %s, also when Quest is closed."), One->GetIntegerField(TEXT("layer")), *Wait(One->GetIntegerField(TEXT("remaining")))), X, Y + 38, 16,
                   Mix(Ivory, Mute, .25), W, 22);
        Y = B.Wrap(TEXT("They will bring marks and the first map. Then this page shows every layer that somebody has seen."), X, Y + 12, 16, Mix(Ivory, Mute, .25), W, 22);
        return;
    }
    if (!Current)
    {
        Y = Top + 30;
        B.Text(TEXT("The root goes down"), CardX + CardW * .5, Y, 22, Ivory, true, true, W);
        Y = B.Wrap(TEXT("Yggdrasil's root runs through the rock below this camp. Something has sealed every layer of it. Nobody knows where it ends."), X, Y + 38, 16,
                   Mix(Ivory, Mute, .25), W, 22);
        Y = B.Wrap(TEXT("Your company goes down on the hoist while you travel. Earn marks on layer 1, then pay for a breakthrough and break the first seal."), X, Y + 12, 16,
                   Mix(Ivory, Mute, .25), W, 22);
        return;
    }
    const int Layer = Detail->GetIntegerField(TEXT("layer"));
    const FWell *Well = WellAt(Layer);
    const C Hue = TierHue(Layer);
    B.Text(FString::Printf(TEXT("Layer %d"), Layer), X, Top + 32, 27, Ivory, false, true, 180);
    const FString Region = Detail->GetStringField(TEXT("tier"));
    const double Wide = B.TextWidth(Region, 17, true);
    B.Text(Region, X, Top + 60, 17, Hue, false, true, 190);
    // How dangerous it is, unless there is nothing to say or no room to say it.
    const FString Threat = Detail->GetStringField(TEXT("sub")).Replace(TEXT("Threat Level: "), TEXT(""));
    if (const double Space = W - Wide - (Well ? 158 : 12); !Threat.IsEmpty() && B.TextWidth(TEXT("·  ") + Threat, 15, false) < Space * 1.1)
        B.Text(TEXT("·  ") + Threat, X + Wide + 9, Top + 60, 15, Mute, false, false, Space);
    Ends(Detail->GetStringField(TEXT("badge")), X + W, Top + 32, 16, Detail->GetBoolField(TEXT("cleared")) ? Green : Ruby);
    if (Well)
    {
        B.Gem({X + W - 14, Top + 60}, 9, 11, Dye(Well->Hue));
        Ends(Well->Name, X + W - 30, Top + 60, 15, Dye(Well->Hue), true, 110);
    }
    Y = B.Wrap(Detail->GetStringField(TEXT("body")), X, Top + 90, 16, Mix(Ivory, Mute, .25), W, 21);
    const double Known = FMath::Max(0., Detail->GetNumberField(TEXT("fill")));
    const auto &Facts = Detail->GetArrayField(TEXT("stats"));
    B.Text(FString::Printf(TEXT("Familiarity  %.0f%%"), Known * 100) + (Facts.Num() ? TEXT("  ·  ") + Facts[0]->AsObject()->GetStringField(TEXT("value")) : FString()), X, Y + 8, 15, Mute, false, false, 200);
    QuestEnamel::Meter(B, X, Y + 23, W, 7, Known, Hue);
    Y += 44;
    const bool Cleared = Detail->GetBoolField(TEXT("cleared"));
    Heart(Layer, X, Y, W, Cleared);
    // What a company has seen once, it can see again.
    auto Recall = [&](const TCHAR *Say, const TCHAR *Key, const TCHAR *Press) {
        const FTouch Touch = Dialog.IsEmpty() ? B.Touch(X, Y - 5, W, 24, Press) : FTouch();
        if (auto *Screen = FScreen::Painting(); Screen && Dialog.IsEmpty())
            Screen->Offer(Press, EKeys::Invalid, Say);
        const C Ink = Touch.Over ? Ivory : Sun;
        B.Tri({X + 14, Y + 1}, {X + 24, Y + 7}, {X + 14, Y + 13}, Ink);
        B.Text(Say, X + 34, Y + 7, 15, Ink, false, true, W - 70);
        B.Box(X + W - 30, Y - 4, 22, 22, A(Coal, .7));
        if (const auto *Screen = FScreen::Painting(); Screen && Screen->Controller())
        {
            if (const auto Button = Screen->Button(Press); Button.IsValid() && Dialog.IsEmpty())
                QuestEnamel::Glyph(B, Button, {X + W - 19, Y + 7}, 12);
        }
        else
            B.Text(Key, X + W - 19, Y + 7, 15, Dye(0xe9c98d), true);
        Y += 26;
    };
    if (Cleared)
        Recall(Well ? TEXT("See it wake again") : TEXT("See the seal break again"), TEXT("V"), TEXT("Text:v"));
    if (Layer == 30 && World->GetBoolField(TEXT("gateway")))
        Recall(TEXT("See the Gateway open again"), TEXT("B"), TEXT("Text:b"));
    const auto &Floors = World->GetArrayField(TEXT("layers"));
    const List *Built = Floors.IsValidIndex(Layer - 1) ? &Floors[Layer - 1]->AsObject()->GetArrayField(TEXT("built")) : nullptr;
    List Rest;
    const bool Any = HasOrders(Layer); // Quest gives orders for the deepest layers only.
    for (const auto &Value : Detail->GetArrayField(TEXT("lines")))
    {
        const auto One = Value->AsObject();
        const FString Label = One->GetStringField(TEXT("label"));
        int Kind = INDEX_NONE;
        for (int K = 0; K < 4; ++K)
            if (Label == Works[K])
                Kind = K;
        if (Kind == INDEX_NONE)
        {
            // The work that this layer would need, but only while it is possible.
            if (Any && !(Cleared && Label == TEXT("Breakthrough")))
                Rest.Add(Value);
            continue;
        }
        const bool Stands = Built && Built->IsValidIndex(Kind) && (*Built)[Kind]->AsBool();
        const int Row = Stands ? INDEX_NONE : Offer({}, Layer, Label);
        B.Fade(X, Y, W, 47, Stands ? Dye(0x1d463c, .8) : Dye(0x1a2637, .8), Dye(0x0d1524, .8));
        WorkSign(B, {X + 20, Y + 23}, 11, Kind, Stands ? Green : Row != INDEX_NONE ? Sun : Steel);
        B.Text(Label, X + 42, Y + 14, 16, Ivory, false, true, 104);
        B.Text(One->GetStringField(TEXT("value")), X + 42, Y + 33, 15, Mute, false, false, W - 52);
        if (Stands)
            Ends(TEXT("Built"), X + W - 8, Y + 14, 15, Green);
        else if (Row != INDEX_NONE)
        {
            const FTouch Touch = Dialog.IsEmpty() ? B.Touch(X, Y, W, 47, Visit(Deploy, Row)) : FTouch();
            if (auto *Screen = FScreen::Painting(); Screen && Screen->Controller() && Dialog.IsEmpty())
                Screen->Offer(Visit(Deploy, Row), EKeys::Invalid, TEXT("View order   ·   Build ") + Label);
            const int Price = World->GetArrayField(TEXT("orders"))[Row]->AsObject()->GetIntegerField(TEXT("cost"));
            Ends(FString::Printf(TEXT("Build  ·  %d marks"), Price), X + W - 8, Y + 14, 15, Touch.Over ? Ivory : Price > Marks() ? Ruby : Sun, true, 156);
        }
        else if (!Cleared)
            Ends(TEXT("After the seal"), X + W - 8, Y + 14, 15, Mute, false);
        Y += 50;
    }
    Y += 4;
    for (const auto &Value : Rest)
    {
        const auto One = Value->AsObject();
        const FString Label = One->GetStringField(TEXT("label"));
        const TCHAR *Codes[][2] = {{TEXT("Supply Run"), TEXT("SUP")}, {TEXT("Recon"), TEXT("RCN")}, {TEXT("Expedition"), TEXT("EXP")}, {TEXT("Breakthrough"), TEXT("BRK")}};
        int Row = INDEX_NONE;
        for (const auto &Code : Codes)
            if (Label == Code[0])
                Row = Offer(Code[1], Layer);
        const double Line = Y;
        Y = Lines({Value}, X, Y, W, 25);
        if (Row != INDEX_NONE && Dialog.IsEmpty())
        {
            B.Tri({X - 10, Line + 8}, {X - 4, Line + 12.5}, {X - 10, Line + 17}, Sun);
            B.Touch(X - 12, Line, W + 16, 24, Visit(Deploy, Row));
            if (auto *Screen = FScreen::Painting(); Screen && Screen->Controller())
                Screen->Offer(Visit(Deploy, Row), EKeys::Invalid, TEXT("View order   ·   ") + Label);
        }
    }
    int Least = MAX_int32, Most = 0;
    for (const auto &Value : World->GetArrayField(TEXT("orders")))
    {
        Least = FMath::Min(Least, Value->AsObject()->GetIntegerField(TEXT("layer")));
        Most = FMath::Max(Most, Value->AsObject()->GetIntegerField(TEXT("layer")));
    }
    if (Layer == Taproot::Nameless)
        Y = B.Wrap(TEXT("The names above the door are your own people's. Nobody remembers carving them."), X, Y + 14, 15, Mix(Hue, Ivory, .3), W, 19) - 8;
    Y = Any      ? B.Wrap(Detail->GetStringField(TEXT("tip")), X, Y + 14, 15, Sun, W, 19)
        : Most   ? B.Wrap(FString::Printf(TEXT("Out of reach. Squads work on layers %d to %d now. Bridges still help them."), Least, Most), X, Y + 14, 15, Mute, W, 19)
                 : B.Wrap(TEXT("There are no orders yet. New ones come soon."), X, Y + 14, 15, Mute, W, 19);
}

// The card is as tall as its contents. It is measured by the last picture, so
// the frame can be drawn before the words. While a page is open the card only
// grows, because its buttons must stay below a pointer that moves through a list.
void FDeepPage::Card()
{
    const bool Idle = Mode == TEXT("Active") && Current && Full() && B.N(TEXT("events")) < 1;
    const bool Leads = Mode == TEXT("Layers") && Current && HasOrders(Detail->GetIntegerField(TEXT("layer")));
    const double End = Below ? Floor - 62 : Floor - 128,
                 Buttons = Mode == TEXT("Layers") && Current && !Leads ? 0 : Idle ? 8 : Mode == TEXT("Roster") && Current ? 126 : Staging || (Mode == TEXT("Deploy") && Current) ? 104 : 56;
    static double Tall = End - Top;
    static FString Page;
    // A page with nothing on it says something else, and needs less room for it.
    if (const FString Now = Mode + (Current ? TEXT("") : TEXT(" empty")); Page != Now)
    {
        Page = Now;
        Tall = 0;
    }
    B.Box(CardX - 2, Top - 2, CardW + 4, Tall + 6, A(Coal, .5));
    if (Tall > 0)
        QuestEnamel::Card(B, CardX, Top, CardW, Tall, Below && Current ? TierHue(Detail->GetIntegerField(TEXT("layer"))) : Torch);
    double Y = Top;
    if (Mode == TEXT("Layers"))
        LayerCard(Y);
    else if (Mode == TEXT("Active"))
        MissionCard(Y);
    else if (Mode == TEXT("Deploy"))
        OrderCard(Y);
    else if (Staging)
        Muster(Y);
    else
        PersonCard(Y);
    // Buttons stay under the pointer while the selection changes. A card without
    // buttons can fit what it says.
    const double Least = Staging || (Mode == TEXT("Deploy") && Current) ? 640 : Mode == TEXT("Recruit") && Current ? 560 : Mode == TEXT("Roster") && Current ? 620 : 0;
    const double Need = FMath::Max(FMath::Min(Y + 8 + Buttons, End) - Top, Least);
    Tall = Buttons > 0 ? FMath::Max(Tall, Need) : Need;
    const double X = CardX + 16, W = CardW - 32, Row = Top + Tall - 32;
    if (!Dialog.IsEmpty() && Dialog != TEXT("Help"))
        return;
    if (Mode == TEXT("Layers"))
    {
        if (Leads)
            Action(B, X, Row, W, TEXT("See the orders here"), TEXT("Enter"), TEXT("Enter"), false);
        else if (!Current && World->GetArrayField(TEXT("missions")).Num())
            Action(B, X, Row, W, TEXT("Go and see them"), TEXT("2"), TEXT("Text:2"), true);
        else if (!Current)
            Action(B, X, Row, W, TEXT("Send the first squad"), TEXT("Enter"), TEXT("Enter"), true);
    }
    else if (Mode == TEXT("Active"))
    {
        bool Calls = false;
        if (!Current)
            Action(B, X, Row, W, TEXT("Choose an order"), TEXT("Enter"), TEXT("Enter"), true);
        else if (Current->TryGetBoolField(TEXT("event"), Calls) && Calls)
            Action(B, X, Row, W, TEXT("Answer them"), TEXT("Enter"), TEXT("Enter"), true);
        else if (!Full())
        {
            const bool Some = B.N(TEXT("ready")) > 0;
            Action(B, X, Row, W, Some ? TEXT("Send another squad") : TEXT("Nobody is ready"), Some ? TEXT("Enter") : TEXT(""), TEXT("Enter"), false, Some);
        }
    }
    else if (Mode == TEXT("Deploy") && Current)
    {
        const auto &Offers = World->GetArrayField(TEXT("orders"));
        const auto Order = Offers.IsValidIndex(Cursor) ? Offers[Cursor]->AsObject() : View();
        const int Price = Current->GetIntegerField(TEXT("cost")), Crew = Order ? Order->GetArrayField(TEXT("crew")).Num() : 0;
        const bool Dear = Price > Marks(), Can = !Full() && Crew && !Dear;
        const bool Twice = Order && Order->GetBoolField(TEXT("underWay"));
        const bool Good = Order && !Twice && (Order->GetBoolField(TEXT("safe")) || Order->GetIntegerField(TEXT("power")) >= Order->GetIntegerField(TEXT("need")));
        const FString Send = Crew == 1 ? FString(TEXT("Send this one")) : FString::Printf(TEXT("Send these %d"), Crew);
        Action(B, X, Row - 48, W,
               Full()  ? FString(TEXT("Every squad is out"))
               : !Crew ? FString(TEXT("Nobody is ready"))
               : Dear  ? FString::Printf(TEXT("%d marks short"), Price - Marks())
               : Twice ? FString(TEXT("A squad is there already"))
               : !Good ? FString(TEXT("Too weak. Look closer"))
               : Price ? Send + FString::Printf(TEXT("  ·  %d marks"), Price)
                       : Send + TEXT("  ·  free"),
               Can && !Twice ? TEXT("F") : TEXT(""), TEXT("Text:f"), Good, Can && !Twice);
        const bool Picks = Crew && !Full();
        Action(B, X, Row, W, TEXT("Choose the squad"), Picks ? TEXT("Enter") : TEXT(""), TEXT("Enter"), !Good && !Twice && Can, Picks);
    }
    else if (Staging)
    {
        const bool Some = Detail->GetArrayField(TEXT("rows")).Num() > 0, Paid = Detail->GetBoolField(TEXT("affordable"));
        const bool More = World->GetArrayField(TEXT("suggest")).Num() > 0;
        Action(B, X, Row - 48, W, More ? TEXT("Suggest a squad") : TEXT("This is the suggested squad"), More ? TEXT("F") : TEXT(""), TEXT("Text:f"), !Some, More);
        const int Price = Detail->GetIntegerField(TEXT("cost"));
        Action(B, X, Row, W, !Paid ? FString(TEXT("Too few marks")) : !Some ? FString(TEXT("Nobody chosen yet")) : Price ? FString::Printf(TEXT("Send them down  ·  %d marks"), Price) : FString(TEXT("Send them down  ·  free")),
               TEXT("Enter"), TEXT("Enter"), true, Some && Paid);
    }
    else if (Mode == TEXT("Recruit") && Current)
    {
        const bool Room = B.N(TEXT("rosterCount")) < B.N(TEXT("rosterMax"));
        const bool Can = Current->GetBoolField(TEXT("available"));
        const int Price = Current->GetIntegerField(TEXT("cost"));
        Action(B, X, Row, W, Can ? FString::Printf(TEXT("Hire  ·  %d marks"), Price) : Room ? FString::Printf(TEXT("%d marks short"), Price - Marks()) : FString(TEXT("The company is full")), TEXT("Enter"),
               TEXT("Enter"), true, Can);
    }
    else if (Mode == TEXT("Roster"))
    {
        if (!Current)
        {
            Action(B, X, Row, W, TEXT("Meet the recruits"), {}, Visit(Recruit), true);
            return;
        }
        const double Cost = B.N(TEXT("guildCost"));
        const bool Met = B.B(TEXT("guildGateMet"));
        FString Wants;
        Current->TryGetStringField(TEXT("needs"), Wants);
        Action(B, X, Row - 70, W, Wants.IsEmpty() ? FString::Printf(TEXT("Promote  ·  %d marks"), Current->GetIntegerField(TEXT("cost"))) : Wants, Wants.IsEmpty() ? TEXT("P") : TEXT(""), TEXT("Text:p"), true, Wants.IsEmpty());
        const View *Next = nullptr;
        if (World->TryGetObjectField(TEXT("rise"), Next) && Next && *Next)
            B.Text(Gains(*Next), X + W * .5, Row - 34, 15, Met ? Sun : Mute, true, false, W);
        const bool Can = Cost > 0 && Met && Cost <= Marks();
        const FString Say = Cost <= 0 ? FString(TEXT("Highest guild rank"))
                            : !Met    ? FString::Printf(TEXT("First break the seal of layer %.0f"), B.N(TEXT("guildGate")))
                            : Can     ? FString::Printf(TEXT("Raise guild rank  ·  %.0f marks"), Cost)
                                      : FString::Printf(TEXT("Guild rank is %.0f marks short"), Cost - Marks());
        Action(B, X, Row, W, Say, Can ? TEXT("G") : TEXT(""), TEXT("Text:g"), false, Can);
    }
}

// The question before a new guild rank. Quest itself would not ask.
void FDeepPage::Ascend()
{
    const View *Next = nullptr;
    if (!World->TryGetObjectField(TEXT("rise"), Next) || !Next || !*Next)
        return;
    const double W = 420, X = 1576 - W, Inner = W - 40;
    static double Tall = 380;
    B.Box(X - 2, Top - 2, W + 4, Tall + 6, A(Coal, .55));
    QuestEnamel::Card(B, X, Top, W, Tall, Sun);
    B.Medal({X + 50, Top + 52}, 27, Sun);
    B.Text(FString::FromInt((*Next)->GetIntegerField(TEXT("rank"))), X + 50, Top + 52, 26, Sun, true);
    B.Text((*Next)->GetStringField(TEXT("name")), X + 94, Top + 38, 25, Ivory, false, true, W - 112);
    B.Text(FString::Printf(TEXT("Guild rank %d"), (*Next)->GetIntegerField(TEXT("rank"))), X + 94, Top + 68, 16, Mute, false, false, W - 112);
    double Y = B.Wrap(TEXT("Better recruits come to a company with a name. The rank stays, also after a prestige."), X + 20, Top + 112, 17, Ivory, Inner, 23) + 8;
    auto Tell = [&](const TCHAR *Name, const FString &Say, C Ink) {
        B.Text(Name, X + 20, Y + 14, 16, Mute, false, false, 170);
        Ends(Say, X + W - 20, Y + 14, 18, Ink, true, 200);
        B.Box(X + 20, Y + 29, Inner, 1, A(Steel, .2));
        Y += 30;
    };
    // Only what this rank changes.
    auto Gain = [&](const TCHAR *Name, int Was, int Now) {
        if (Was != Now)
            Tell(Name, FString::Printf(TEXT("%d  →  %d"), Was, Now), Green);
    };
    Gain(TEXT("People"), int(B.N(TEXT("rosterMax"))), (*Next)->GetIntegerField(TEXT("people")));
    Gain(TEXT("Squads at once"), int(B.N(TEXT("capacity"))), (*Next)->GetIntegerField(TEXT("squads")));
    if (const FString Grade = (*Next)->GetStringField(TEXT("promotes")); !Grade.IsEmpty())
        Tell(TEXT("Promotions"), TEXT("now also to ") + Grade, Green);
    Tell(TEXT("Marks left"), FString::Printf(TEXT("%d of %d"), Marks() - int(B.N(TEXT("guildCost"))), Marks()), Sun);
    Y += 12;
    Action(B, X + 20, Y + 24, Inner * .62, TEXT("Raise the rank"), TEXT("Enter"), TEXT("Enter"), true);
    Action(B, X + 28 + Inner * .62, Y + 24, Inner * .38 - 8, TEXT("Not now"), TEXT("Esc"), TEXT("Escape"), false);
    Tall = Y + 54 - Top;
}

// The question before somebody is hired. Quest itself would not ask.
void FDeepPage::Welcome(const View &Who)
{
    const double W = 420, X = 1576 - W, Inner = W - 40;
    static double Tall = 380;
    const C Hue = Signal(Who);
    B.Box(X - 2, Top - 2, W + 4, Tall + 6, A(Coal, .55));
    QuestEnamel::Card(B, X, Top, W, Tall, Hue);
    Sigil(B, {X + 52, Top + 52}, 32, Who);
    const FString Name = Who->GetStringField(TEXT("name"));
    B.Text(Name, X + 98, Top + 40, 22, Ivory, false, true, W - 116);
    B.Text(FString::Printf(TEXT("%s  ·  %s"), *Who->GetStringField(TEXT("archetype")), *Who->GetStringField(TEXT("quality"))), X + 98, Top + 68, 15, Mute, false, false, W - 116);
    const int Price = Who->GetIntegerField(TEXT("cost")), Hands = int(B.N(TEXT("rosterCount")));
    double Y = B.Wrap(FString::Printf(TEXT("%s moves into the camp and goes down with your squads."), *First(Name)), X + 20, Top + 112, 17, Ivory, Inner, 23) + 8;
    auto Tell = [&](const TCHAR *Label, const FString &Say, C Ink) {
        B.Text(Label, X + 20, Y + 14, 16, Mute, false, false, 170);
        Ends(Say, X + W - 20, Y + 14, 18, Ink, true, 200);
        B.Box(X + 20, Y + 29, Inner, 1, A(Steel, .2));
        Y += 30;
    };
    Tell(TEXT("Power"), FString::FromInt(Who->GetIntegerField(TEXT("power"))), Ivory);
    Tell(TEXT("Company"), FString::Printf(TEXT("%d  →  %d of %d"), Hands, Hands + 1, int(B.N(TEXT("rosterMax")))), Green);
    Tell(TEXT("Marks left"), FString::Printf(TEXT("%d of %d"), Marks() - Price, Marks()), Sun);
    Y += 12;
    Action(B, X + 20, Y + 24, Inner * .62, FString::Printf(TEXT("Hire  ·  %d marks"), Price), TEXT("Enter"), TEXT("Enter"), true);
    Action(B, X + 28 + Inner * .62, Y + 24, Inner * .38 - 8, TEXT("Not now"), TEXT("Esc"), TEXT("Escape"), false);
    Tall = Y + 54 - Top;
}

// The question before an order that will probably fail, or that takes most of the
// marks. Quest itself would not ask.
void FDeepPage::Dare()
{
    const double W = 420, X = 1576 - W, Inner = W - 40;
    static double Tall = 420;
    double Need = 0;
    FString Risk;
    if (!Detail->TryGetStringField(TEXT("risk"), Risk) || Risk != TEXT("Safe"))
        Detail->TryGetNumberField(TEXT("minimum"), Need);
    const int Layer = Detail->GetIntegerField(TEXT("layer")), Power = Detail->GetIntegerField(TEXT("power")), Price = Detail->GetIntegerField(TEXT("cost"));
    const FString Advice = World->GetStringField(TEXT("advice"));
    const bool Weak = Power < Need, Early = !Advice.IsEmpty(), Dear = Price >= 100 && 2 * Price > Marks();
    const C Hue = Weak ? Ruby : TierHue(Layer);
    B.Box(X - 2, Top - 2, W + 4, Tall + 6, A(Coal, .55));
    QuestEnamel::Card(B, X, Top, W, Tall, Hue);
    Sigil(B, {X + 50, Top + 52}, 29, Detail);
    const FString Kind = Detail->GetStringField(TEXT("kind"));
    B.Text(Weak                    ? TEXT("Send them all the same?")
           : Early                 ? TEXT("Send them now?")
           : Kind == TEXT("BRK")   ? TEXT("Break this seal?")
           : Kind == TEXT("GAT")   ? TEXT("Open the Gateway?")
                                   : TEXT("Pay that much for it?"),
           X + 94, Top + 38, 22, Ivory, false, true, W - 112);
    B.Text(FString::Printf(TEXT("%s  ·  Layer %d"), *Detail->GetStringField(TEXT("name")), Layer), X + 94, Top + 68, 15, Mute, false, false, W - 112);
    TArray<FString> Names;
    for (const auto &Value : Detail->GetArrayField(TEXT("rows")))
        Names.Add(Called(Value->AsObject()->GetStringField(TEXT("name"))));
    const FString Who = Everyone(Names);
    double Y = B.Wrap(Weak ? Who + (Names.Num() == 1 ? TEXT(" is") : TEXT(" are")) + TEXT(" too weak for this. They will probably turn back. Somebody may be hurt, or never come home.")
                           : Who + (Names.Num() == 1 ? TEXT(" is") : TEXT(" are")) + TEXT(" ready to go.") + (Dear ? TEXT(" The order takes most of the marks that the company has.") : TEXT("")),
                      X + 20, Top + 112, 17, Ivory, Inner, 23) + 8;
    Caution(Advice, X + 20, Y, Inner);
    auto Tell = [&](const FString &Label, const FString &Say, C Ink) {
        B.Text(Label, X + 20, Y + 14, 16, Mute, false, false, 150);
        Ends(Say, X + W - 20, Y + 14, 18, Ink, true, 220);
        B.Box(X + 20, Y + 29, Inner, 1, A(Steel, .2));
        Y += 30;
    };
    for (const auto &Value : Detail->GetArrayField(TEXT("lines")))
        if (const auto One = Value->AsObject(); Need > 0 && One->GetStringField(TEXT("label")) == TEXT("Forecast"))
            Tell(TEXT("Forecast"), One->GetStringField(TEXT("value")), Signal(One));
    if (Need > 0)
        Tell(TEXT("Power"), FString::Printf(TEXT("%d of %.0f"), Power, Need), Weak ? Ruby : Green);
    Tell(TEXT("Marks left"), FString::Printf(TEXT("%d of %d"), Marks() - Price, Marks()), Sun);
    for (const auto &Value : Detail->GetArrayField(TEXT("stats")))
        if (const auto One = Value->AsObject(); One->GetStringField(TEXT("label")) == TEXT("Duration"))
            Tell(TEXT("Back in"), One->GetStringField(TEXT("value")), Ivory);
    Y += 12;
    Action(B, X + 20, Y + 24, Inner * .62, Weak || Early ? TEXT("Send them anyway") : TEXT("Send them down"), TEXT("Enter"), TEXT("Enter"), !Weak && !Early);
    Action(B, X + 28 + Inner * .62, Y + 24, Inner * .38 - 8, TEXT("Not now"), TEXT("Esc"), TEXT("Escape"), Weak || Early);
    Tall = Y + 54 - Top;
}

// The evening after the last seal. Nobody has to decide anything on this page.
void FDeepPage::Evening()
{
    const double W = 452, X = 1576 - W, Inner = W - 40;
    static double Tall = 640;
    const auto Tale = World->GetObjectField(TEXT("chronicle"));
    const auto &Hearts = Tale->GetArrayField(TEXT("cores"));
    const C Hue = Dye(Wells[UE_ARRAY_COUNT(Wells) - 1].Hue);
    B.Box(X - 2, Top - 2, W + 4, Tall + 6, A(Coal, .5));
    QuestEnamel::Card(B, X, Top, W, Tall, Hue);
    B.Medal({X + 48, Top + 48}, 25, Hue);
    B.Star({X + 48, Top + 48}, 16, Hue);
    B.Text(TEXT("Thirty layers, one root"), X + 90, Top + 34, 24, Ivory, false, true, W - 108);
    B.Text(B.S(TEXT("guild")) + TEXT("  ·  at the fire"), X + 90, Top + 62, 15, Mute, false, false, W - 108);
    int Days = 0;
    for (const auto &Value : Hearts)
        Days = FMath::Max(Days, Value->AsObject()->GetIntegerField(TEXT("day")));
    double Y = B.Wrap((Days > 1 ? FString::Printf(TEXT("It took %d days from the first hoist to the last seal. "), Days) : FString(TEXT("The last seal is broken. "))) + (World->GetArrayField(TEXT("missions")).IsEmpty() ? TEXT("All six cores burn in the tree now, and nobody goes down tonight.") : TEXT("All six cores burn in the tree now. Whoever is still below can see it from the hoist.")), X + 20, Top + 104, 17, Ivory, Inner, 23) + 6;
    auto Day = [&](const FString &Name, int When, C Ink) {
        B.Gem({X + 28, Y + 11}, 7, 9, Ink);
        B.Text(Name, X + 46, Y + 12, 16, Mix(Ink, Ivory, .35), false, true, Inner - 130);
        if (When > 0)
            Ends(FString::Printf(TEXT("day %d"), When), X + W - 20, Y + 12, 16, Mix(Ivory, Mute, .3), false, 120);
        Y += 25;
    };
    int Gate = 0;
    Tale->TryGetNumberField(TEXT("gatewayDay"), Gate);
    for (const auto &Value : Hearts)
    {
        const auto One = Value->AsObject();
        const FWell *Well = WellAt(One->GetIntegerField(TEXT("layer")));
        // They went through the Gateway before the last seal gave way.
        if (Well == &Wells[UE_ARRAY_COUNT(Wells) - 1] && World->GetBoolField(TEXT("gateway")))
            Day(TEXT("The Gateway"), Gate, Dye(0xffe3c2));
        Day(One->GetStringField(TEXT("name")), One->GetIntegerField(TEXT("day")), Well ? Dye(Well->Hue) : Ivory);
    }
    Y += 6;
    auto Tell = [&](const TCHAR *Label, const FString &Say, C Ink) {
        B.Text(Label, X + 20, Y + 13, 16, Mute, false, false, 220);
        Ends(Say, X + W - 20, Y + 13, 17, Ink, true, 180);
        B.Box(X + 20, Y + 26, Inner, 1, A(Steel, .2));
        Y += 28;
    };
    Tell(TEXT("Squads sent down"), Whole(Tale->GetNumberField(TEXT("squads"))), Ivory);
    Tell(TEXT("Marks brought home"), Whole(Tale->GetNumberField(TEXT("marks"))), Sun);
    TArray<FString> Old, Young, Lost;
    for (const int I : Standing(World->GetArrayField(TEXT("mercs"))))
    {
        const auto Who = World->GetArrayField(TEXT("mercs"))[I]->AsObject();
        (Who->GetBoolField(TEXT("first")) ? Old : Young).Add(Called(Who->GetStringField(TEXT("name"))));
    }
    // The last of them. The page has room for so many.
    if (B.Sight)
        for (int I = FMath::Max(0, B.Sight->Lost.Num() - 8); I < B.Sight->Lost.Num(); ++I)
            Lost.Add(B.Sight->Lost[I].Name);
    auto Roll = [&](const FString &Label, const FString &Say, C Ink) {
        B.Text(Label, X + 20, Y + 15, 15, Mute, false, false, Inner);
        Y = B.Wrap(Say, X + 20, Y + 36, 17, Ink, Inner, 22) - 4;
    };
    if (Old.Num())
        Roll(TEXT("Here since the first day"), Everyone(Old), Torch);
    if (Young.Num())
        Roll(TEXT("Joined on the way"), Everyone(Young), Ivory);
    // Quest counts them. The names are only known on the computer where it was read.
    if (const int All = FMath::Max(Lost.Num(), Tale->GetIntegerField(TEXT("lost"))); !All)
        Roll(TEXT("Did not come home"), TEXT("Nobody. Everybody came home."), Green);
    else
        Roll(TEXT("Did not come home"), Lost.IsEmpty() ? FString::Printf(TEXT("%d of them. Their lamps still burn."), All) : Lost.Num() < All ? FString::Join(Lost, TEXT(", ")) + FString::Printf(TEXT(" and %d more"), All - Lost.Num()) : Everyone(Lost), Dye(0xbcd4ff));
    Y = B.Wrap(TEXT("The root goes on below. Whoever follows it goes for marks, and for the record."), X + 20, Y + 18, 15, Mute, Inner, 19) + 4;
    Action(B, X + 20, Y + 24, Inner, TEXT("Get up, and go on"), TEXT("Enter"), TEXT("Enter"), true);
    if (auto *Screen = FScreen::Painting())
        Screen->Offer(TEXT("Escape"));
    Tall = Y + 54 - Top;
}

// The names under the pale lamps over the camp.
void FDeepPage::Lanterns()
{
    if (!B.Sight || !(B.Sight->Evening || (Mode == TEXT("Roster") && !Asks())))
        return;
    for (const auto &One : B.Sight->Lamps)
        if (One.At.X > Rim && One.At.X < (B.Sight->Evening ? 1110 : CardX - 30))
            B.Text(Called(One.Name), One.At.X, FMath::Max(One.At.Y, 134.), 15, Dye(0xcfe0ff, .92), true, true, 96);
}

// A squad is back. The picture shows them, and this says what it was worth.
// The card keeps its height from one report to the next, so its buttons stay
// where the hand is. People share the room that everything else leaves.
void FDeepPage::Report()
{
    const double W = 452, X = 1576 - W, Inner = W - 40;
    constexpr double Least = 640, Most = 714;
    const auto &Rows = Modal->GetArrayField(TEXT("rows"));
    // Quest puts the squad of the open report first.
    const auto &Squads = World->GetArrayField(TEXT("missions"));
    const View Told = Squads.Num() ? Squads[0]->AsObject() : View();
    const C Hue = Signal(Modal);
    static double Tall = Least;
    static int Open = 0;
    if (const int Id = Told ? Told->GetIntegerField(TEXT("id")) : 0; Open != Id)
    {
        Open = Id;
        Tall = Least;
    }
    B.Box(X - 2, Top - 2, W + 4, Tall + 6, A(Coal, .55));
    QuestEnamel::Card(B, X, Top, W, Tall, Hue);
    B.Medal({X + 48, Top + 48}, 25, Hue);
    B.Star({X + 48, Top + 48}, 16, Hue);
    FString Head = Modal->GetStringField(TEXT("badge"));
    if (Head == TEXT("Success") && Told)
    {
        const FString Kind = Told->GetStringField(TEXT("kind"));
        const bool Opens = Told->GetBoolField(TEXT("opens"));
        Head = Kind == TEXT("BLD") ? TEXT("It stands")
               : !Opens            ? *Head
               : Kind == TEXT("GAT") ? TEXT("The Gateway is open")
               : WellAt(Modal->GetIntegerField(TEXT("layer"))) ? TEXT("The core is awake")
                                                               : TEXT("The seal is broken");
    }
    // Quest calls it a partial success. For whoever stood before it, nothing has moved.
    if (bool Holds = false; Modal->TryGetBoolField(TEXT("holds"), Holds) && Holds && Told)
        Head = Told->GetStringField(TEXT("kind")) == TEXT("GAT") ? TEXT("The Gateway stays shut") : TEXT("The seal holds");
    const bool Final = Crowns(B.D);
    if (Final)
        Head = TEXT("The last core is awake");
    // Quest calls it a failure, and sometimes even a success.
    TArray<FString> Gone, Home;
    for (const auto &Value : Rows)
    {
        const auto Who = Value->AsObject();
        (Who->GetStringField(TEXT("badge")) == TEXT("Lost") ? Gone : Home).Add(Who->GetStringField(TEXT("name")));
    }
    if (Gone.Num())
        Head = Gone.Num() == 1 ? Called(Gone[0]) + TEXT(" did not come home") : FString::Printf(TEXT("%d did not come home"), Gone.Num());
    const int More = int(B.N(TEXT("reports"))) - 1;
    B.Text(Head, X + 90, Top + 34, 24, Hue, false, true, More > 0 ? 270 : W - 108);
    B.Text(Modal->GetStringField(TEXT("sub")), X + 90, Top + 62, 15, Mute, false, false, W - 108);
    if (More > 0)
        B.Text(FString::Printf(TEXT("%d more"), More), X + W - 46, Top + 34, 15, Sun, true, true, 80);
    const bool Lost = Modal->GetStringField(TEXT("badge")) == TEXT("Failure");
    FString Story = Modal->GetStringField(TEXT("body"));
    if (Gone.Num())
    {
        const bool One = Gone.Num() == 1;
        Story = Everyone(Gone) + TEXT(" did not come home. ") +
                (Home.IsEmpty() ? FString(One ? TEXT("The hoist brought up nothing but a lamp.") : TEXT("The hoist brought up nothing but the lamps."))
                                : (Home.Num() > 1 ? FString(TEXT("The others")) : Letters.Contains(Home[0]) ? Home[0] : First(Home[0])) +
                                      (One ? TEXT(" brought the lamp back up.") : TEXT(" brought the lamps back up."))) +
                (One ? TEXT(" It burns beside the hoist until morning. After that it has a place on the line over the fire.") : TEXT(" They burn beside the hoist until morning. After that they have a place on the line over the fire."));
    }
    double Y = B.Wrap(Story.IsEmpty() ? Uncharted(Modal->GetIntegerField(TEXT("layer"))) : Story, X + 20, Top + 104, 17, Ivory, Inner, 23) + 6;
    Y = Stats(Modal, X + 20, Y, Inner + 4);
    if (const auto &Prizes = Modal->GetArrayField(TEXT("lines")); Prizes.Num())
    {
        // What the whole journey was for. It is worth more than the marks.
        const double Step = Prizes.Num() > 3 ? 24 : 28, Deep = Prizes.Num() * Step + 10;
        B.Box(X + 14, Y - 2, Inner + 12, Deep, A(Lost ? Ruby : Torch, .13));
        B.Box(X + 14, Y - 2, 3, Deep, Lost ? Ruby : Torch);
        Y = Lines(Prizes, X + 26, Y + 3, Inner - 12, Step) + 12;
    }

    // What the buttons offer: the same work again without a walk through the
    // orders, and what everybody works for, once it can be done.
    const FDeepBooked Booked = B.Sight ? B.Sight->Booked : FDeepBooked();
    const auto Aim = Goal();
    const int Seal = Aim->GetIntegerField(TEXT("layer"));
    const bool Gate = Aim->GetStringField(TEXT("kind")) == TEXT("GAT"), Near = !Final && Reaches(B.D);
    FDeepErrands::FOrder Next;
    const View Order = Again(B.D, Booked, &Next);
    bool Needed = false;
    FString Send, Hold;
    struct FWord
    {
        FString Say;
        C Ink;
        bool Undo = false; // With a button that takes it back.
    };
    TArray<FWord> Words;
    const FString Where = Gate ? FString(TEXT("the Gateway")) : FString::Printf(TEXT("the seal of layer %d"), Seal), Named2 = TEXT("T") + Where.RightChop(1);
    const int Due2 = Aim->GetIntegerField(TEXT("due"));
    if (Order)
    {
        FDeepBooked Then = Booked;
        Then.People.Append(Next.Crew);
        Then.Marks += Next.Price;
        ++Then.Squads;
        const bool Early = Spoils(B.D, Booked, Next, Order->GetIntegerField(TEXT("duration")));
        Needed = Early || (Reaches(B.D, Booked) && !Reaches(B.D, Then));
        Hold = (Gate ? TEXT("The Gateway needs these ") : TEXT("The seal needs these ")) + FString(Marks() - Booked.Marks - Next.Price < Aim->GetIntegerField(TEXT("cost")) ? TEXT("marks") : TEXT("people")) + (Early && Due2 > 0 ? TEXT(" in ") + Wait(Due2) : FString(TEXT(" now")));
        TArray<int> Were;
        for (const auto &Value : Told->GetArrayField(TEXT("squad")))
            Were.Add(int(Value->AsNumber()));
        const int Count = Next.Crew.Num(), Layer = Order->GetIntegerField(TEXT("layer"));
        const int Same = Next.Crew.FilterByPredicate([&](int Id) { return Were.Contains(Id); }).Num();
        const View *Only = Count == 1 ? People.Find(Next.Crew[0]) : nullptr;
        const FString Who = Only ? First((*Only)->GetStringField(TEXT("name"))) : Same < Count ? FString::Printf(TEXT("a squad of %d"), Count) : Same < Were.Num() ? FString::Printf(TEXT("%d of them"), Count) : FString::FromInt(Count);
        const bool Moved = Layer != Next.Layer;
        Send = TEXT("Collect, and send ") + Who + (Moved ? FString::Printf(TEXT(" to layer %d"), Layer) : FString(Same == Count ? TEXT(" again") : TEXT(""))) + TEXT("  ·  ") + (Next.Price ? FString::Printf(TEXT("%d marks"), Next.Price) : FString(TEXT("free"))) +
               TEXT("  ·  ") + Span(Order->GetIntegerField(TEXT("duration")));
        if (Booked.Squads && More < 1)
        {
            // The last report. Everybody who was promised to a run leaves with these.
            const int Fee = Booked.Marks - Booked.Rank + Next.Price;
            Send = (Booked.Squads > 1 ? FString::Printf(TEXT("Collect, and send all %d squads"), Booked.Squads + 1) : FString(TEXT("Collect, and send both squads"))) + TEXT("  ·  ") + (Fee ? FString::Printf(TEXT("%d marks"), Fee) : FString(TEXT("free")));
        }
        if (Moved)
            Words.Add({FString::Printf(TEXT("Layer %d is out of reach now. The best supply run is on layer %d."), Next.Layer, Layer), Sun});
        if (Stretched(Order))
            Words.Add({Unpaid, Sun});
    }
    if (Booked.Squads)
        Words.Add({Named(Booked.People) + (Booked.People.Num() == 1 ? TEXT(" goes") : TEXT(" go")) + (More > 0 ? TEXT(" down again after the last report.") : TEXT(" down again when you close this report.")), Sea, true});
    if (Booked.Rank)
        Words.Add({More > 0 ? TEXT("The guild can rise after the last report.") : TEXT("The guild can rise when you close this report."), Sun, !Booked.Squads});
    // The dearest thing there is, once it can be paid. The seal still comes first.
    const View *Ladder = nullptr;
    const bool Climbs = !Near && !Final && !Booked.Rank && Rises(B.D, Booked) && World->TryGetObjectField(TEXT("rise"), Ladder) && Ladder && *Ladder;
    // How far the company is from the next seal, whatever it still needs.
    const int Price = Aim->GetIntegerField(TEXT("cost")), Need = Aim->GetIntegerField(TEXT("need")), Strength = FMath::Max(Aim->GetIntegerField(TEXT("power")), Aim->GetIntegerField(TEXT("later")));
    const bool Poor = Price > Marks(), Weak = Strength < Need, Meters = !Near && !Final && !Aim->GetBoolField(TEXT("underWay")) && (Poor || Weak);

    // Paid for, and strong enough. This is what it still waits for.
    if (!Near && !Final && !Poor && !Weak && !Aim->GetBoolField(TEXT("underWay")))
    {
        const View *Better = nullptr;
        double Late = 0;
        if (Aim->TryGetObjectField(TEXT("better"), Better) && Better && *Better)
            Words.Add({FString::Printf(TEXT("Wait %s, and %s is %d%%."), *Wait((*Better)->GetIntegerField(TEXT("wait"))), *Where, (*Better)->GetIntegerField(TEXT("chance"))), Sea});
        else if (Aim->TryGetNumberField(TEXT("wait"), Late) && Late > 0)
            Words.Add({TEXT("Strong enough for ") + Where + TEXT(" in ") + Wait(int(Late)) + TEXT("."), Sea});
        else if (Full())
            Words.Add({Named2 + TEXT(" waits for a free squad."), Sea});
    }

    const auto Depth = [&](const FString &Say, double Off = 0) { return 19. * FMath::CeilToInt(B.TextWidth(Say, 15, false) / ((Inner - Off) * .95)) + 3; };
    constexpr double Undo = 112;
    const auto Takes = [&](const FWord &One) { return One.Undo ? FMath::Max(29., Depth(One.Say, Undo)) : Depth(One.Say); };
    const double Bottom = Top + Tall - 32, Plates = 33 + 48 * ((Order ? 1 : 0) + (Near || Climbs ? 1 : 0));
    double Foot = 0;
    for (const auto &One : Words)
        Foot += Takes(One);
    constexpr double Slim = 29, Wide = 49, Aims = 34;
    const int Hands = Rows.Num();
    const double Room = Bottom - Plates - Foot - Y;
    const bool Measures = Meters && Room - Aims >= Slim * Hands;
    if (Measures)
        Foot += Aims;
    const FString Tip = Modal->GetStringField(TEXT("tip"));
    const bool Tips = !Tip.IsEmpty() && !Measures && Bottom - Plates - Foot - Y - Depth(Tip) - 4 >= FMath::Min(Wide, 40.) * Hands;
    if (Tips)
        Foot += Depth(Tip) + 4;
    const double Row = Hands ? FMath::Clamp((Bottom - Plates - Foot - Y) / Hands, Slim, Wide) : 0;
    const bool Two = Row >= 40;
    for (const auto &Value : Rows)
    {
        const auto Who = Value->AsObject();
        const C Mood = Signal(Who);
        FString Progress, Rest;
        const bool Dead = Who->GetStringField(TEXT("badge")) == TEXT("Lost"), Learns = !Dead && Who->TryGetStringField(TEXT("progressLabel"), Progress);
        const FString Badge = Dead ? FString(TEXT("Did not return")) : Who->TryGetStringField(TEXT("wait"), Rest) && !Rest.IsEmpty() ? TEXT("Hurt ") + Rest : Who->GetStringField(TEXT("badge"));
        const double H = Row - 3, Mid = Y + H * .5;
        B.Fade(X + 18, Y, Inner + 4, H, Dead ? Dye(0x43161c, .92) : Dye(0x1a2637, .8), Dead ? Dye(0x1c0b12, .92) : Dye(0x0d1524, .8));
        if (Dead)
            B.Box(X + 18, Y, 3, H, Ruby);
        Portrait(B, {X + 42, Mid}, Two ? 17 : 11, Who);
        const FString Under = Learns ? Progress : Who->GetStringField(Two ? TEXT("sub") : TEXT("archetype"));
        B.Text(Who->GetStringField(TEXT("name")), X + 70, Two ? Mid - 8 : Mid, 16, Ivory, false, true, Two ? 196 : 158);
        B.Text(Under, X + (Two ? 70 : 234), Two ? Mid + 10 : Mid, 15, Mute, false, false, Two ? 206 : 78);
        B.Text(Badge, X + W - 80, Two && Learns ? Mid - 7 : Mid, 16, Mood, true, true, 116);
        if (Learns && Two)
            QuestEnamel::Meter(B, X + W - 138, Mid + 9, 116, 5, Who->GetNumberField(TEXT("fill")), Who->GetIntegerField(TEXT("gained")) > 0 ? Sun : Sea);
        Y += Row;
    }
    // The rest stands on the buttons, from the bottom to the top.
    double Under = Bottom - Plates - Foot + 2;
    if (Tips)
    {
        B.Wrap(Tip, X + 20, Under + 10, 15, Torch, Inner, 19);
        Under += Depth(Tip) + 4;
    }
    if (Measures)
    {
        const int Have = Poor ? Marks() : Strength, Full2 = Poor ? Price : Need;
        double Trips = 0;
        const FString Far = !Poor || !Aim->TryGetNumberField(TEXT("trips"), Trips) ? FString() : Trips < 1 ? FString(TEXT("  ·  enough is on its way")) : FString::Printf(TEXT("  ·  about %.0f more %s"), Trips, Trips > 1 ? TEXT("trips") : TEXT("trip"));
        B.Text(FString::Printf(TEXT("%d of %d %s for %s"), Have, Full2, Poor ? TEXT("marks") : TEXT("power"), *Where) + Far, X + 20, Under + 10, 15, Mix(Ivory, Mute, .25), false, false, Inner);
        QuestEnamel::Meter(B, X + 20, Under + 24, Inner, 5, double(Have) / FMath::Max(1, Full2), Sun);
        Under += Aims;
    }
    for (const auto &One : Words)
    {
        B.Wrap(One.Say, X + 20, Under + (One.Undo && Depth(One.Say, Undo) < 29 ? 13 : 10), 15, One.Ink, One.Undo ? Inner - Undo : Inner, 19);
        if (One.Undo)
        {
            const double Left = X + W - 20 - 104;
            const FTouch Touch = B.Touch(Left, Under, 104, 25, TEXT("Text:c"));
            if (auto *Screen = FScreen::Painting())
                Screen->Offer(TEXT("Text:c"), EKeys::Invalid, TEXT("Call off"));
            B.Fade(Left, Under, 104, 25, Dye(0x76533a, Touch.Over ? 1. : .8), Dye(0x3c2725, Touch.Over ? 1. : .8));
            B.Text(TEXT("Call off"), Left + 39, Under + 13, 15, Touch.Over ? Ivory : Sun, true, true, 68);
            B.Box(Left + 78, Under + 2, 21, 21, A(Coal, .55));
            if (const auto *Screen = FScreen::Painting(); Screen && Screen->Controller())
            {
                if (const auto Key = Screen->Button(TEXT("Text:c")); Key.IsValid())
                    QuestEnamel::Glyph(B, Key, {Left + 88.5, Under + 13}, 12);
            }
            else
                B.Text(TEXT("C"), Left + 88.5, Under + 13, 15, Dye(0xe9c98d), true);
        }
        Under += Takes(One);
    }
    // One of them is the obvious one: the seal, then the same work, then the rest.
    const bool Works2 = Order && !Needed;
    if (Near)
        Action(B, X + 20, Bottom - (Order ? 96 : 48), Inner, (More > 0 ? FString::Printf(TEXT("Read %d more, then to "), More) : FString(TEXT("Collect, then to "))) + Where, TEXT("N"), TEXT("Text:n"), true);
    if (Climbs)
        Action(B, X + 20, Bottom - (Order ? 96 : 48), Inner, (More > 0 ? FString::Printf(TEXT("Read %d more, then raise the guild to rank %d"), More, (*Ladder)->GetIntegerField(TEXT("rank"))) : FString::Printf(TEXT("Collect, then raise the guild to rank %d"), (*Ladder)->GetIntegerField(TEXT("rank")))), TEXT("N"), TEXT("Text:n"), true);
    if (Order)
        Action(B, X + 20, Bottom - 48, Inner, Needed ? Hold : Send, Needed ? TEXT("") : TEXT("R"), TEXT("Text:r"), Works2 && !Near && !Climbs, Works2);
    // Whoever was promised to another run leaves with the last report, so its button says so.
    const FString Leave = Works2 ? TEXT("Collect, and send only ") + Named(Booked.People) : TEXT("Collect, and send ") + Named(Booked.People);
    Action(B, X + 20, Bottom, Inner, More > 0 ? FString(TEXT("Collect, then the next")) : Booked.Squads ? Leave + (Booked.Marks > Booked.Rank ? FString::Printf(TEXT("  ·  %d marks"), Booked.Marks - Booked.Rank) : FString(TEXT("  ·  free"))) : FString(Final ? TEXT("Collect, and come to the fire") : TEXT("Collect")), TEXT("Enter"), TEXT("Enter"), !Near && !Works2 && !Climbs);
    // More than this only grows it, for a report that has very much to say.
    Tall = FMath::Clamp(Y + Foot + Plates + 32 - Top, Least, Most);
}

void FDeepPage::Event()
{
    const double W = 560, X = 1576 - W, Inner = W - 44;
    const auto &Rows = Modal->GetArrayField(TEXT("rows"));
    const C Hue = Signal(Modal);
    static double Tall = 600;
    B.Scrolling();
    B.Box(X - 2, Top - 2, W + 4, Tall + 6, A(Coal, .55));
    QuestEnamel::Card(B, X, Top, W, Tall, Hue);
    B.Medal({X + 50, Top + 50}, 27, Hue);
    B.Text(TEXT("!"), X + 50, Top + 50, 28, Hue, true);
    B.Text(Modal->GetStringField(TEXT("name")), X + 94, Top + 36, 23, Ivory, false, true, W - 112);
    B.Text(Modal->GetStringField(TEXT("sub")), X + 94, Top + 64, 15, Mute, false, false, 236);
    B.Text(ResponseTime(Modal->GetIntegerField(TEXT("remaining"))), X + W - 116, Top + 64, 16, Hue, true, true, 200);
    double Y = B.Wrap(Modal->GetStringField(TEXT("body")), X + 22, Top + 108, 17, Ivory, Inner, 23) + 6;
    Y = Stats(Modal, X + 22, Y, Inner + 4);
    Y = Lines(Modal->GetArrayField(TEXT("lines")), X + 22, Y, Inner, 26) + 4;
    for (int I = 0; I < Rows.Num(); ++I)
    {
        const auto One = Rows[I]->AsObject();
        const C Ink = Signal(One);
        const bool Here = I == Modal->GetIntegerField(TEXT("selected"));
        B.Fade(X + 20, Y, Inner + 4, 60, Here ? Dye(0x5d4638) : Dye(0x1a2637, .85), Here ? Dye(0x33242f) : Dye(0x0d1524, .85));
        if (I < 3)
            B.Text(FString::FromInt(I + 1), X + 42, Y + 30, 20, Ink, true);
        else
            B.Gem({X + 42, Y + 30}, 6, 9, Ink);
        FString Say = One->GetStringField(TEXT("sub")), State = One->GetStringField(TEXT("badge"));
        const FString Role = One->GetStringField(TEXT("archetype"));
        if (State == TEXT("Safe"))
        {
            if (Say.Equals(State, ESearchCase::IgnoreCase))
                Say.Reset();
            else if (!Role.IsEmpty() && Say == Role + TEXT(" — safe"))
                Say = Role + TEXT(" required");
        }
        // The answer that Quest gives when the time runs out.
        if (One->GetBoolField(TEXT("automatic")))
            Say = (Say.IsEmpty() ? FString() : Say + TEXT("  ·  ")) + TEXT("happens if you wait");
        B.Text(One->GetStringField(TEXT("name")), X + 66, Y + (Say.IsEmpty() ? 30 : 20), 18, Ivory, false, true, Inner - 172);
        B.Text(Say, X + 66, Y + 42, 15, Mute, false, false, Inner - 172);
        B.Text(State, X + W - 78, Y + 30, 16, Ink, true, true, 120);
        if (Here)
            B.Focus({X + W * .5, Y + 30}, Inner + 4, 60, Sun);
        B.Pick(TEXT("answers"), I, 0, X + 20, Y, Inner + 4, 60, {}, {}, TEXT("Enter"));
        Y += 65;
    }
    Y = B.Wrap(Modal->GetStringField(TEXT("tip")), X + 22, Y + 14, 15, Torch, Inner, 19);
    Action(B, X + 22, Y + 24, Inner, TEXT("Tell them"), TEXT("Enter"), TEXT("Enter"), true);
    Tall = Y + 54 - Top;
}

void FDeepPage::Promotion()
{
    const bool Refused = Dialog == TEXT("PromotionUnavailable");
    const double W = 420, X = 1576 - W, Inner = W - 40;
    const C Hue = Signal(Modal);
    static double Tall = 420;
    B.Box(X - 2, Top - 2, W + 4, Tall + 6, A(Coal, .55));
    QuestEnamel::Card(B, X, Top, W, Tall, Hue);
    const View Who = Refused ? Current : Modal;
    if (Who)
        Sigil(B, {X + 52, Top + 52}, 32, Who);
    B.Text(Modal->GetStringField(TEXT("name")), X + 98, Top + 40, 22, Ivory, false, true, W - 116);
    B.Text(Modal->GetStringField(TEXT("sub")), X + 98, Top + 68, 15, Mute, false, false, W - 116);
    double Y = B.Wrap(Modal->GetStringField(TEXT("body")), X + 20, Top + 112, 17, Ivory, Inner, 23) + 4;
    Y = Stats(Modal, X + 20, Y, Inner + 4);
    Y = Lines(Modal->GetArrayField(TEXT("lines")), X + 20, Y, Inner, 28);
    for (const auto &Value : Modal->GetArrayField(TEXT("rows")))
    {
        const auto One = Value->AsObject();
        B.Text(One->GetStringField(TEXT("name")), X + 20, Y + 16, 16, Ivory, false, true, 200);
        B.Text(One->GetStringField(TEXT("badge")), X + W - 90, Y + 16, 16, Signal(One), true, true, 140);
        Y += 30;
    }
    Y = B.Wrap(Modal->GetStringField(TEXT("tip")), X + 20, Y + 16, 15, Torch, Inner, 19);
    if (Refused)
        Action(B, X + 20, Y + 24, Inner, TEXT("Back"), TEXT("Esc"), TEXT("Escape"), false);
    else
    {
        Action(B, X + 20, Y + 24, Inner * .62, TEXT("Promote"), TEXT("Enter"), TEXT("Enter"), true);
        Action(B, X + 28 + Inner * .62, Y + 24, Inner * .38 - 8, TEXT("Not now"), TEXT("Esc"), TEXT("Escape"), false);
    }
    Tall = Y + 54 - Top;
}

// '?' leaves everything live. It only covers the empty part of the picture.
void FDeepPage::Guide()
{
    const double Left = Mode == TEXT("Layers") ? 238 : Below ? 372 : 30, W = 560, X = Left + (CardX - 20 - Left - W) * .5, Inner = W - 48;
    static double Tall = 420;
    B.Box(X - 2, 134, W + 4, Tall + 4, A(Coal, .6));
    QuestEnamel::Card(B, X, 134, W, Tall, Sea);
    B.Text(Modal->GetStringField(TEXT("badge")), X + 24, 162, 22, Ivory, false, true, 260);
    B.Text(Modal->GetStringField(TEXT("name")), X + W - 90, 163, 17, Sea, true, true, 140);
    double Y = B.Wrap(Modal->GetStringField(TEXT("body")), X + 24, 200, 17, Ivory, Inner, 23) + 6;
    Y = Lines(Modal->GetArrayField(TEXT("lines")), X + 24, Y, Inner, 28);
    Y = B.Wrap(TEXT("Press people and building plots in the picture to choose them. A click or any key ends a scene."), X + 24, Y + 20, 15, Sun, Inner, 20);
    static const TCHAR *Short[][2] = {{TEXT("N"), TEXT("Go to what comes next")}, {TEXT("F"), TEXT("Send the suggested squad")},
                                      {TEXT("R"), TEXT("Send a squad out again, on its report")}, {TEXT("Page Up, Page Down"), TEXT("Jump to another layer")}, {TEXT("P, G"), TEXT("Promote somebody, raise the guild rank")}};
    for (const auto &One : Short)
    {
        B.Text(One[0], X + 24, Y + 12, 15, Dye(0xe9c98d), false, true, 160);
        B.Text(One[1], X + 200, Y + 12, 15, Ivory, false, false, Inner - 180);
        Y += 24;
    }
    Y += 10;
    Y = B.Wrap(Modal->GetStringField(TEXT("tip")), X + 24, Y + 4, 15, Mute, Inner, 20);
    Tall = Y - 124;
}

void FDeepPage::Footer()
{
    FString Flash = B.S(TEXT("flash"));
    if (Flash.IsEmpty() && B.Sight)
        Flash = B.Sight->Note;
    // Quest keeps its line while reports are read, and by then it is old.
    const bool Reads = Dialog == TEXT("Report");
    if (Reads)
        Flash = B.Sight ? B.Sight->Note : FString();
    if (!Flash.IsEmpty() && (Reads || Dialog.IsEmpty() || Dialog == TEXT("Help")))
    {
        const double Mid = Reads ? 560 : 640, W = B.TextWidth(Flash, 18, true) + 60, Y = Below ? Floor - 92 : Floor - 158;
        B.Fade(Mid - W * .5, Y - 20, W, 40, Dye(0x3c2725, .95), Dye(0x1c1420, .95));
        B.Box(Mid - W * .5, Y - 20, W, 2, Sun);
        B.Text(Flash, Mid, Y, 18, Sun, true);
    }
    TArray<QuestEnamel::FPrompt> Items;
    const auto &Rows = B.L(TEXT("rows"));
    // What the card already offers as a button is not said twice.
    for (const auto &Hint : B.L(TEXT("hints")))
    {
        const auto One = Hint->AsObject();
        const FString Key = One->GetStringField(TEXT("key"));
        const bool Said = Key == TEXT("P") || Key == TEXT("G") || Key.StartsWith(TEXT("Enter"));
        if (Key == TEXT("Esc") && Dialog == TEXT("Help"))
        {
            // The guide goes first, then the Deep.
            Items.Add({Key, TEXT("Close guide"), true});
            continue;
        }
        // Below the guide only the pages turn.
        if (Dialog == TEXT("Help") && Key != TEXT("Left/Right"))
            continue;
        if (!Said || !(Dialog.IsEmpty() || Dialog == TEXT("Help") || Dialog == TEXT("Report") || Dialog == TEXT("Event") || Dialog.StartsWith(TEXT("Promotion"))))
            Items.Add({Key, One->GetStringField(TEXT("label")), !(Key == TEXT("Up/Down") && Rows.Num() < 2 && Dialog.IsEmpty())});
    }
    // A report and our own questions have buttons of their own.
    if (Dialog != TEXT("Report") && !(B.Sight && (B.Sight->Rising || B.Sight->Wooed || B.Sight->Daring) && Dialog.IsEmpty()))
        QuestEnamel::Buttons(B, Items, 800, 880, 15, Mix(Ivory, Mute, .3), true, 1500);
}

// A scene. The interface waits until it is over, or until it is skipped.
void FDeepPage::Screening()
{
    const auto &Show = *B.Sight;
    if (Show.Dark > .004)
        B.Box(-4000, -4000, 10000, 10000, A(Dye(0x05070c), Show.Dark));
    const double Bar = 92 * Show.Bars;
    B.Box(0, 0, 1600, Bar, Coal);
    B.Box(0, 900 - Bar, 1600, Bar, Coal);
    if (Show.Ink > .01)
    {
        const C Over = A(Mix(Show.Hue, Ivory, .45), Show.Ink), Ink = A(Ivory, Show.Ink), Rule = A(Show.Hue, .8 * Show.Ink);
        if (!Show.Grand)
            B.Fade(0, 560, 1600, 900 - Bar - 560, A(Coal, 0), A(Coal, .84 * Show.Ink));
        if (Show.Grand)
        {
            // Cores are bright. The words need ground of their own.
            B.Fade(0, 552, 1600, 110, A(Coal, 0), A(Coal, .74 * Show.Ink));
            B.Box(0, 662, 1600, 900 - Bar - 662, A(Coal, .74 * Show.Ink));
            const double Y = 734, Tail = B.TextWidth(Show.Title, 56, true) * .5 + 60;
            for (double S : {-1., 1.})
                B.Line(800 + S * 60, Y + 50, 800 + S * FMath::Max(180., Tail), Y + 50, Rule, 1.6);
            B.Gem({800, Y + 50}, 7, 7, Rule);
            B.Text(Show.Over, 800, Y - 48, 21, A(Mix(Show.Hue, Ivory, .62), Show.Ink), true, true, 900, 220);
            B.Text(Show.Title, 800, Y + 2, 56, Ink, true, true, 1300, 90);
        }
        else
        {
            const double X = 92, Y = 722;
            B.Gem({X + 6, Y - 42}, 6, 8, Rule);
            B.Text(Show.Over, X + 24, Y - 42, 18, Over, false, true, 600, 180);
            B.Text(Show.Title, X, Y, 48, Ink, false, true, 760, 60);
            B.Line(X, Y + 38, X + B.TextWidth(Show.Title, 48, true) + 40, Y + 38, Rule, 1.6);
        }
    }
    if (Show.LineInk > .01 && !Show.Line.IsEmpty())
        B.Text(Show.Line, 800, 900 - 46, 20, A(Ivory, Show.LineInk), true, false, 1240);
    if (auto *Screen = FScreen::Painting())
    {
        const FTouch Touch = Screen->Add({FBox2D(P(-4000, -4000), P(6000, 6000)), TEXT("Enter")});
        Screen->Offer(TEXT("Enter"));
        (void)Touch;
    }
    // In the black above the picture, where nothing else is.
    const FString Skip = Show.Nudged ? TEXT("Press again to skip this scene") : Show.Great ? TEXT("Press twice to skip") : TEXT("Press to go on");
    B.Text(Skip, 1576 - B.TextWidth(Skip, 22, true), 46, 22, A(Show.Nudged ? Sun : Mix(Ivory, Sun, .25), Show.Bars), false, true);
}

void FDeepPage::Paint()
{
    if (B.Sight && B.Sight->Playing)
    {
        Screening();
        return;
    }
    const bool Own = B.Sight && (Dialog.IsEmpty() || Dialog == TEXT("Help")), Rising = Own && B.Sight->Rising, Daring = Own && Staging && B.Sight->Daring;
    View Guest;
    if (Own && B.Sight->Wooed)
        for (const auto &Value : World->GetArrayField(TEXT("recruits")))
            if (Value->AsObject()->GetIntegerField(TEXT("id")) == B.Sight->Wooed)
                Guest = Value->AsObject();
    const bool Asking = Rising || Daring || Guest || (!Dialog.IsEmpty() && Dialog != TEXT("Help"));
    if (B.Sight && B.Sight->Dark > .004)
        B.Box(-4000, -4000, 10000, 10000, A(Dye(0x05070c), B.Sight->Dark));
    if (Own && B.Sight->Evening)
    {
        // Only the people, the fire and the tree. Everything else can wait.
        Lanterns();
        B.Cover();
        Evening();
        return;
    }
    Labels();
    Plots();
    Lanterns();
    if (B.Sight && B.Sight->Lintel.X >= 0 && People.Num())
    {
        // The wall of names has a blank line, and it knows the company already.
        TArray<FString> Names;
        for (const auto &Pair : People)
        {
            FString Given = Pair.Value->GetStringField(TEXT("name"));
            Given.Split(TEXT(" "), &Given, nullptr);
            Names.Add(Given.ToUpper());
        }
        const double Beat = B.Idle * .28 + .5, Part = FMath::Frac(Beat);
        const double Ink = FMath::Sin(Part * UE_DOUBLE_PI), W = B.Sight->LintelWidth;
        B.Text(Names[int(Beat) % Names.Num()], B.Sight->Lintel.X, B.Sight->Lintel.Y, W * .098, A(Dye(0x86f0c8), FMath::Clamp((Ink - .4) / .4, 0., 1.)), true, true, W);
    }
    Header();
    if (Dialog == TEXT("Report"))
        ; // The squad on the hoist is the picture now.
    else if (Mode == TEXT("Layers"))
        Gauge();
    else if (Below)
        Ledger();
    if (!Staging && !Asking)
        Goalpost();
    Company();
    if (Dialog == TEXT("Report") && B.Sight && B.Sight->Arriving)
    {
        // The camera is still on its way to them.
        B.Cover();
        return;
    }
    if (Asking)
    {
        B.Cover();
        if (Rising)
            Ascend();
        else if (Daring)
            Dare();
        else if (Guest)
            Welcome(Guest);
        else if (Dialog == TEXT("Report"))
            Report();
        else if (Dialog == TEXT("Event"))
            Event();
        else
            Promotion();
    }
    else
    {
        Card();
        if (Dialog == TEXT("Help"))
            Guide();
    }
    Footer();
}
} // namespace

// Orders count in hours up to three days, so this does too.
FString Wait(int Seconds)
{
    if (Seconds > 72 * 3600)
        return FString::Printf(TEXT("%dd %dh"), Seconds / 86400, Seconds / 3600 % 24);
    if (Seconds >= 3600)
        return FString::Printf(TEXT("%dh %dm"), Seconds / 3600, Seconds / 60 % 60);
    return Seconds >= 60 ? FString::Printf(TEXT("%dm %ds"), Seconds / 60, Seconds % 60) : FString::Printf(TEXT("%ds"), Seconds);
}

FString Uncharted(int Layer)
{
    static const TCHAR *Lines[] = {TEXT("No map has a name for this place. The root goes on."), TEXT("Somebody cut steps into this rock. They lead further down."),
                                   TEXT("The lamps show less each time. The root shows more."), TEXT("The stone is older here, and it is still awake.")};
    return Layer > 30 ? Lines[(Layer - 31) % UE_ARRAY_COUNT(Lines)] : TEXT("");
}

void Board::Deep()
{
    FDeepPage(*this).Paint();
}
} // namespace Trials

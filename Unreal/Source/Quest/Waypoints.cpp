#include "Waypoints.h"
#include "Enamel.h"

namespace Expedition
{
using namespace Trials;

FIntPoint Position(const Trials::View &Dungeon)
{
    if (!Dungeon)
        return {-1, -1};
    const List *Pos = nullptr;
    if (Dungeon->TryGetArrayField(TEXT("player"), Pos) && Pos->Num() == 2)
        return {int((*Pos)[0]->AsNumber()), int((*Pos)[1]->AsNumber())};
    // Older rehearsal snapshots only included the state of each room.
    for (const auto &V : Dungeon->GetArrayField(TEXT("rooms")))
    {
        const auto &Room = V->AsArray();
        if (Room[2]->AsString() == TEXT("Current"))
            return {int(Room[0]->AsNumber()), int(Room[1]->AsNumber())};
    }
    return {-1, -1};
}

static void Border(Board &B, double W, double H, C Highlight)
{
    QuestEnamel::Card(B, 1547 - W, 26, W, H, Highlight);
}

static void Key(Board &B, P Q, C Color)
{
    B.Ring(Q + P(-5, 5), 5.4, Color, 2.6);
    B.Stroke(Q + P(-2, 2), Q + P(9, -9), Color, 3.);
    B.Stroke(Q + P(8, -9), Q + P(13, -4), Color, 3.);
    B.Stroke(Q + P(4, -5), Q + P(7, -2), Color, 3.);
}

void Map(Board &B, const View &Dungeon, const FString &Xp, double TimeSinceEntry)
{
    const int N = FMath::Max(1, int(B.N(TEXT("size"))));
    const auto Here = Position(Dungeon);
    const double Step = 162. / N;
    const P Origin(1364, 43);
    const bool Unlocked = B.B(TEXT("key"));
    Border(B, 468, 196, Sun);
    B.Line(1345, 45, 1345, 201, A(Brass, .47), 1);
    auto Center = [&](int X, int Y) { return Origin + P((X + .5) * Step, (Y + .5) * Step); };
    const auto &Rooms = B.L(TEXT("rooms"));
    // Only connections from the authoritative dungeon grid. The layout
    // and the boss are public; hidden room contents remain unidentified.
    for (const auto &V : Rooms)
    {
        const auto &R = V->AsArray();
        const auto U = Center(R[0]->AsNumber(), R[1]->AsNumber());
        const auto &Exits = R[4]->AsArray();
        if (Exits[1]->AsBool())
            B.Stroke(U, U + P(Step, 0), Dye(0x7a91a1), 2.);
        if (Exits[2]->AsBool())
            B.Stroke(U, U + P(0, Step), Dye(0x7a91a1), 2.);
    }
    for (const auto &V : Rooms)
    {
        const auto &R = V->AsArray();
        const int X = R[0]->AsNumber(), Y = R[1]->AsNumber();
        const auto U = Center(X, Y);
        const bool Boss = R[3]->AsString() == TEXT("Boss");
        const bool Cleared = R[2]->AsString() == TEXT("Cleared");
        const C Tile = Boss ? Ruby : Cleared ? Sea : Dye(0x617991);
        const double Half = FMath::Min(Step * .295, 8.);
        B.Box(U.X - Half - 1, U.Y - Half - 1, 2 * Half + 2, 2 * Half + 2, Coal);
        B.Fade(U.X - Half, U.Y - Half, 2 * Half, 2 * Half, Tile, Mix(Tile, Night, .35));
        B.Tri(U - P(Half, Half), U + P(Half, -Half), U - P(Half * .59, Half * .59),
              Mix(Tile, Ivory, .57), Tile, Tile);
        // The inset distinguishes explored rooms without relying solely
        // on the teal swatch. Hidden room types still share one tile.
        if (Cleared && !Boss)
        {
            const double Side = Half * .55;
            B.Stroke(U - P(Side, 0), U + P(-.2 * Side, Side * .81), Night, Half * .31);
            B.Stroke(U + P(-.2 * Side, Side * .81), U + P(Side, -Side * .69), Night, Half * .31);
        }
        if (Boss)
        {
            B.Gem(U, Half + 2, Half + 2, Ruby);
            B.Gem(U, Half * .6, Half * .6, Night);
        }
    }
    if (Here.X >= 0 && Here.Y >= 0)
    {
        const P Me = Center(Here.X, Here.Y);
        const double Pulse = 1 - Smooth(TimeSinceEntry / .49);
        const double Radius = FMath::Clamp(Step * .47, 6., 13.);
        B.Light(Me, Radius * 2.3, Radius * 2.3, A(Sun, .48));
        B.Ring(Me, Radius + Pulse * 12, A(Sun, Pulse * .9), 1.5);
        B.Disc(Me, Radius + 1, Night);
        B.Ring(Me, Radius, Ivory, 1.6);
        B.Gem(Me, Radius * .75, Radius * .77, Sun);
    }
    B.Rule(1103, 117, 218);
    Key(B, {1112, 146}, Unlocked ? Sun : Mute);
    B.Text(TEXT("ROOMS CLEARED"), 1103, 57, 15, Sun, false, true, 216, 116);
    B.Text(FString::Printf(TEXT("%d / %d"), int(B.N(TEXT("cleared"))), int(B.N(TEXT("count")))), 1102, 91, 29,
           Ivory);
    B.Text(Unlocked ? TEXT("Key found") : TEXT("Searching for key"), 1139, 146, 19, Unlocked ? Sun : Ivory,
           false, true, 184);
    B.Text(Xp + TEXT(" XP earned"), 1102, 184, 18, Mute, false, true, 211);
}

// The paired fins are the hunting pennant. A gold harpoon and ten lit
// stones replace it when Quest's shared achievement is unlocked.
static void Pennant(Board &B, P Q, double Scale, C Edge, bool Won)
{
    const auto At = [&](double X, double Y) { return Q + P(X, Y) * Scale; };
    B.Light(Q, 1.5 * Scale, 1.5 * Scale, A(Edge, .18));
    B.Disc(Q, Scale, Coal);
    B.Ring(Q, Scale, A(Brass, .89), 2);
    B.Disc(Q, .91 * Scale, Dye(0x16374b));
    B.Disc(At(0, -.2), .63 * Scale, Dye(0x145465));
    for (int I : {-1, 1})
    {
        B.Tri(At(0, .055), At(.21 * I, -.22), At(.71 * I, -.51), Edge, Edge, Ivory);
        B.Tri(At(.71 * I, -.51), At(.5 * I, .10), At(0, .31), Ivory, Edge, Mix(Edge, Night, .22));
        B.Tri(At(.71 * I, -.51), At(0, .31), At(0, .055), Ivory, Edge, Edge);
        B.Tri(At(0, .08), At(.37 * I, -.01), At(.19 * I, .132), Night);
        B.Stroke(At(0, .46), At(.44 * I, .33), Sea, Scale * .063);
        B.Stroke(At(.44 * I, .33), At(.67 * I, .42), Sea, Scale * .063);
    }
    if (Won)
    {
        B.Gem(At(0, -.42), Scale * .107, Scale * .4, Sun);
        B.Star(At(0, -.44), Scale * .14, Ivory);
    }
}

void Angler(Board &B)
{
    const int Rank = B.N(TEXT("rank"));
    const bool Max = B.B(TEXT("maxRank"));
    const bool Hunt = B.B(TEXT("leviathanHunt")), Won = Max && B.B(TEXT("leviathanCaught"));
    const bool Dock = !Max && Rank >= B.N(TEXT("catchCap"), 999.);
    const double Need = B.N(TEXT("rankRequired")), Have = B.N(TEXT("rankProgress"));
    const bool Lure = B.B(TEXT("lure"));
    const int Count = Won ? 10 : FMath::Clamp(int(B.N(TEXT("leviathanEncounters"))), 0, 10);
    const C Mark = Won ? Sun : Sea;
    Border(B, 415, Hunt ? 163. : Won ? 138. : Need > 0 ? 131. : 85., Mark);
    if (Hunt || Won)
    {
        Pennant(B, {1179, 72}, 30, Mark, Won);
        const double Step = 369. / 9.;
        B.Line(1155, 115, 1524, 115, A(Sea, .42), 1.);
        for (int I = 0; I < 10; ++I)
        {
            const P Chip(1155 + I * Step, 115);
            B.Gem(Chip, 9, 9, Night);
            B.Gem(Chip, 7.6, 7.6, I < Count ? Mark : Dye(0x778da1));
            if (I >= Count)
                B.Gem(Chip, 6, 6, Night);
            else
            {
                B.Light(Chip, 16, 16, A(Mark, .24));
                B.Gem(Chip, 3.5, 3.5, Ivory);
            }
        }
        if (Hunt && Lure)
        {
            const int Fill = FMath::Clamp(FMath::RoundToInt(B.N(TEXT("lureMissRamp")) / .10 * 7.), 0, 7);
            for (int I = 0; I < 7; ++I)
            {
                const P L(1347 + I * 13, 162);
                B.Quad(L, L + P(9, 0), L + P(13, 12), L + P(4, 12), I < Fill ? Sea : Dye(0x446178));
            }
        }
        B.Text(Won           ? TEXT("Storm Leviathan landed")
               : Count == 10 ? TEXT("Storm Leviathan   /   Landing")
                             : TEXT("Storm Leviathan   /   Hunt"),
               1154, Won ? 144 : 141, 19, Mark, false, true, 291);
        B.Text(FString::Printf(TEXT("%d / 10"), Count), 1492, Won ? 144 : 141, 18, Ivory, true);
        if (Hunt)
        {
            // Quest stops selling the lure once the hunt has all its encounters.
            B.Text(!Lure         ? Count == 10 ? TEXT("No lure needed") : TEXT("No Storm Lure")
                   : Count == 10 ? TEXT("Catch chance")
                                 : TEXT("Tracking bonus"),
                   1154, 169, 17, Mute);
            if (Lure)
                B.Text(B.S(TEXT("lureLabel")), 1489, 169, 18, Sea, true);
        }
    }
    else if (Need > 0)
    {
        if (Dock)
        {
            B.Rule(1154, 94, 367);
            B.Text(TEXT("Catches won’t raise your rank"), 1154, 113, 18, Sun);
            B.Text(TEXT("Upgrade Fishing Dock to tier IV in Haven"), 1154, 138, 17, Ivory, false, true, 366);
        }
        else
        {
            B.Gauge(1155, 98, 367, 8, Have / Need, Sea);
            B.Text(TEXT("Next   /   ") + B.S(TEXT("nextRank")), 1154, 132, 17, Mute, false, true, 212);
            B.Text(FString::Printf(TEXT("%d / %d"), int(Have), int(Need)), 1455, 132, 17, Ivory, true, true,
                   137);
        }
    }
    const double X = Hunt || Won ? 1225. : 1153.;
    B.Text(FString::Printf(TEXT("FISHING    /    RANK  %d"), Rank), X, 50, 15, Sun, false, true, 292, 124);
    B.Text(B.S(TEXT("tier")), X, 79, 26, Ivory, false, true, 1519 - X);
}

// Reserve the central arch for the ward, lock and portcullis. The caption
// sits between the room name and map, just below the save indicator.
void RoomNotice(Board &B, const FString &Message, double Age)
{
    if (Message.IsEmpty())
        return;
    constexpr double Size = 20., Span = 532., X = 762.;
    const double In = Smooth(Age / .16), Alpha = In * (1 - Smooth((Age - 3.5) / .5));
    const double Y = 103 - 5 * (1 - In);
    FString First = Message, Last;
    if (B.TextWidth(Message, Size, true) > Span)
    {
        int Best = 0;
        // Keep both lines balanced, including names with long affixes.
        for (int I = 1; I < Message.Len() - 1; ++I)
            if (Message[I] == ' ' && FMath::Abs(Message.Len() - 2 * I) < FMath::Abs(Message.Len() - 2 * Best))
                Best = I;
        if (Best)
        {
            First = Message.Left(Best).TrimEnd();
            Last = Message.Mid(Best + 1).TrimStart();
        }
    }
    const double Width =
        47 + FMath::Min(Span, FMath::Max(B.TextWidth(First, Size, true), B.TextWidth(Last, Size, true)));
    const double H = Last.IsEmpty() ? 21 : 33;
    B.Fade(X - Width * .5, Y - H, Width, H * 2, Dye(0x0d1726, Alpha * .93), Dye(0x101d2e, Alpha * .85));
    B.Line(X - Width * .5 + 9, Y + H, X + Width * .5 - 9, Y + H, A(Brass, Alpha * .58), 1.);
    for (int S : {-1, 1})
        B.Gem({X + S * (Width * .5 - 8), Y + H}, 2.6, 2.6, A(Sun, Alpha));
    B.Text(First, X, Y - (Last.IsEmpty() ? 0 : 12), Size, A(Sun, Alpha), true, true, Span);
    B.Text(Last, X, Y + 12, Size, A(Sun, Alpha), true, true, Span);
}

void Landed(Board &B, const FString &Notice, double Age)
{
    const double T = Smooth(Age / .32);
    const double Y = 164. - 15 * T;
    QuestEnamel::Card(B, 461, Y - 51, 641, 103, Sun);
    Pennant(B, {512, Y}, 39 + 4 * sin(T * Tau * .5), Sun, true);
    B.Light({512, Y}, 145, 74, A(Sun, .26 * (1 - T)));
    B.Text(TEXT("LEGENDARY CATCH"), 578, Y - 18, 17, Sun, false, true, 495, 165);
    B.Text(Notice, 577, Y + 16, 28, Ivory, false, true, 502);
}

// The source reports integer columns. Reconstruct the fractional movement
// of each visible entry from the same ticker's scroll offset, including
// its acceleration when several rewards are queued. No new gameplay clock.
void Ticker(Board &B, Scroll &State)
{
    const auto &Items = B.L(TEXT("ticker"));
    const double ScrollNow = B.N(TEXT("scroll"), -1);
    if (Items.IsEmpty())
    {
        State = {};
        return;
    }
    if (ScrollNow != State.Last || ScrollNow < 0 || Items.Num() != State.Active.Num())
    {
        const bool Continue =
            State.Last >= 0 && ScrollNow >= State.Last && B.Now - State.When < 2 * B.TickSeconds;
        auto Old = MoveTemp(State.Active);
        State.Active.Reserve(Items.Num());
        for (const auto &V : Items)
        {
            const auto &R = V->AsArray();
            const auto Name = R[0]->AsString();
            double Born = ScrollNow + R[1]->AsNumber();
            if (Continue)
                for (const auto &Prior : Old)
                    if (FMath::Abs(Prior.Origin - Born) < 2. && Prior.Text == Name)
                    {
                        Born = Prior.Origin;
                        break;
                    }
            State.Active.Add({Name, Born});
        }
        State.From = Continue ? State.Last : ScrollNow;
        State.Last = ScrollNow;
        State.When = B.Now;
    }
    const double Offset =
        FMath::Lerp(State.From, ScrollNow, FMath::Clamp((B.Now - State.When) / B.TickSeconds, 0., 1.));
    for (int I = 0; I < Items.Num(); ++I)
    {
        const auto &R = Items[I]->AsArray();
        const double Column = State.Active[I].Origin - Offset;
        const uint32 RGB = R[2]->AsNumber();
        const uint32 Glyph = R.Num() > 3 ? R[3]->AsNumber() : 0;
        const bool Bold = R.Num() > 4 && R[4]->AsBool();
        auto Tint = [](uint32 Code) {
            return Code ? Mix(Dye(Code), Ivory, Code == 0x555555 ? .43 : .31) : Mute;
        };
        const C Ink = Tint(RGB);
        const P Q(88 + 12 * Column, 826);
        // The terminal scroll is in columns. Measure a complete notice
        // in pixels, including its hand-drawn symbols, before it enters
        // the rail. Let the whole notice fade at each edge, so a partial
        // item name or half a reward never looks like a different pickup.
        if (Q.X < 76 || Q.X >= 1525)
            continue;
        struct FPart
        {
            FString Label;
            C Hue;
            double Advance;
            TCHAR Symbol;
        };
        TArray<FPart, TInlineAllocator<8>> Parts;
        double Width = 0.;
        auto Run = [&](FString Text, C Color) {
            Text.ReplaceInline(TEXT("\U0001F528"), TEXT("\x1e"));
            int Start = 0;
            for (int J = 0; J <= Text.Len(); ++J)
            {
                const TCHAR Symbol = J == Text.Len() ? 0 : Text[J];
                if (Symbol && Symbol != 0x26a1 && Symbol != 0x1e)
                    continue;
                if (J > Start)
                {
                    FString Part = Text.Mid(Start, J - Start);
                    const double Advance = B.TextWidth(Part, 16.5, Bold);
                    Width += Advance;
                    Parts.Add({MoveTemp(Part), Color, Advance, 0});
                }
                if (Symbol)
                {
                    Width += 16.;
                    Parts.Add({FString(), Color, 16., Symbol});
                }
                Start = J + 1;
            }
        };
        if (R.Num() > 5 && R[5]->Type == EJson::Array)
            for (const auto &Span : R[5]->AsArray())
            {
                const auto &Piece = Span->AsArray();
                Run(Piece[0]->AsString(), Tint(Piece[1]->AsNumber()));
            }
        else
        {
            FString Label = R[0]->AsString();
            // Retreat reuses the combat log line, including its leading
            // icon. Keep the ticker's own marker and original scroll offset.
            if (Glyph == 0x1f3c3)
                Label.RemoveFromStart(TEXT("\U0001F3C3 "), ESearchCase::CaseSensitive);
            Run(Label, Ink);
        }
        const double StartX = Q.X - 8. + (Glyph ? 24. : 0.);
        const double Fit = Width > 1280. ? 1280. / Width : 1.;
        const double LastX = StartX + Width * Fit;
        const double Opacity = Smooth((Q.X - 76.) / 67.) * Smooth((1528. - LastX) / 67.);
        if (Opacity <= .01)
            continue;
        TGuardValue<float> TickerLayer(B.Coverage, float(B.Coverage * Opacity));
        if (Glyph)
        {
            B.Light(Q, 14, 11, A(Ink, .18));
            switch (Glyph)
            {
            case 0x1f3c3:
                for (double X : {-2., 5.})
                {
                    B.Stroke(Q + P(X, -5), Q + P(X - 5, 0), Ink, 2.3);
                    B.Stroke(Q + P(X - 5, 0), Q + P(X, 5), Ink, 2.3);
                }
                break;
            case 0x1f41f:
            case 0x1f3a3:
                B.Ellipse(Q - P(2, 0), 6, 3.3, Ink);
                B.Tri(Q + P(2, 0), Q + P(7, -4), Q + P(7, 4), Ink);
                B.Disc(Q - P(5, .7), 1, Night, 7);
                break;
            case 0x1f3c6:
            case 0x1f451:
                B.Tri(Q - P(8, 4), Q - P(5, -4), Q, Ink);
                B.Tri(Q + P(8, -4), Q + P(5, 4), Q, Ink);
                B.Tri(Q - P(0, 7), Q + P(-5, 4), Q + P(5, 4), Ink);
                B.Stroke(Q + P(-5, 6), Q + P(5, 6), Ink, 1.6);
                break;
            case 0x1f5dd:
                Key(B, Q + P(-1, 1), Ink);
                break;
            case 0x2694:
            case 0x1f6e1:
                B.Stroke(Q + P(-6, 6), Q + P(6, -6), Ink, 2.7);
                B.Stroke(Q + P(-6, 0), Q + P(0, 6), Ink, 2);
                B.Stroke(Q + P(-6, -6), Q + P(6, 6), Ink, 1.5);
                break;
            default:
                B.Gem(Q, 5, 6, Ink);
                B.Gem(Q, 2.3, 2.7, Coal);
                break;
            }
        }
        double X = StartX;
        for (const FPart &Part : Parts)
        {
            const P O(X + 8. * Fit, 826);
            if (Part.Symbol == 0x26a1)
            {
                B.Tri(O + P(2, -7), O + P(-5, 1), O + P(2, 1), Part.Hue);
                B.Tri(O + P(-2, -1), O + P(5, -1), O + P(-2, 7), Part.Hue);
            }
            else if (Part.Symbol == 0x1e)
            {
                B.Stroke(O + P(-5, 6), O + P(3, -3), Sun, 2.2);
                B.Stroke(O + P(-1, -6), O + P(6, 1), Part.Hue, 5.);
            }
            else
                B.Text(Part.Label, X, 826, 16.5, Part.Hue, false, Bold, Fit < 1. ? Part.Advance * Fit : 0.);
            X += Part.Advance * Fit;
        }
        B.Flush();
    }
}
} // namespace Expedition

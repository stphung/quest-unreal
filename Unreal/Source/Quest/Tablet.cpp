#include "Challenges.h"

namespace Trials
{
namespace
{
C StoneColor(int Id)
{
    static const uint32 Etch[] = {0x48daff, 0xf89147, 0x5fe29c, 0xd395fe,
                                  0xffdc6c, 0x91aaff, 0xff6593, 0xe2f0eb};
    return Dye(Etch[FMath::Clamp(Id, 0, 7)]);
}

void Clue(Board &Art, P Q, int Id, double Scale)
{
    const C Ink = Id == 2 ? Green : Id == 1 ? Sun : Dye(0x7f8899);
    Art.Disc(Q, Scale * 1.22, Coal, 24);
    if (Id == 2)
    {
        Art.Light(Q, Scale * 1.8, Scale * 1.8, A(Ink, .26));
        Art.Disc(Q, Scale * .93, Ink, 22);
        Art.Arc(Q, Scale * .76, 3.9, 5.1, Ivory, Scale * .16, 8);
    }
    else if (Id == 1)
        Art.Ring(Q, Scale * .8, Ink, Scale * .28, 24);
    else
        Art.Disc(Q, Scale * .34, Ink, 14);
}
} // namespace

// The eight cuts follow Quest's RUNE_SYMBOLS order. Explicit paths keep
// them readable on machines without a Runic font.
void Board::RuneStone(P Q, int Id, double R)
{
    const C Ink = StoneColor(Id);
    const C Slate = Mix(Ink, Coal, .88);
    Gem(Q + P(0, R * .1), R * .96, R * 1.15, Coal);
    Gem(Q, R * .94, R * 1.13, Mix(Ink, Night, .27));
    Gem(Q, R * .84, R * 1.02, Slate);
    Light(Q, R * 1., R * .97, A(Ink, .16));
    for (int I : {0, 1})
    {
        auto Cut = [&](double X, double Y, double X2, double Y2) {
            const P Offset = Q + P(0, I ? -.015 : .06) * R;
            Stroke(Offset + P(X, Y) * R, Offset + P(X2, Y2) * R, I ? Ink : Coal, R * (I ? .136 : .2));
        };
        switch (Id)
        {
        case 0:
            Cut(0, -.65, 0, .65);
            Cut(-.40, -.31, .4, .31);
            Cut(-.40, .31, .4, -.31);
            break; // cross
        case 1: // Thorn has a central bowl and a clearly exposed ascender.
            Cut(-.16, -.69, -.16, .67);
            Cut(-.16, -.26, .42, .06);
            Cut(.42, .06, -.16, .39);
            break;
        case 2:
            Cut(0, -.62, .36, -.14);
            Cut(0, -.62, -.36, -.14);
            Cut(-.36, -.14, .28, .53);
            Cut(.36, -.14, -.28, .53);
            break;
        case 3:
            Cut(-.19, -.6, -.19, .57);
            Cut(-.19, -.58, .28, -.27);
            Cut(.28, -.27, -.18, .03);
            Cut(-.18, .03, .28, .52);
            break;
        case 4:
            Cut(.2, -.55, -.3, .06);
            Cut(-.3, .06, .31, -.11);
            Cut(.31, -.11, -.2, .55);
            break;
        case 5: // Wynn carries its pennant at the top of the staff.
            Cut(-.16, -.65, -.16, .67);
            Cut(-.16, -.65, .35, -.31);
            Cut(.35, -.31, -.16, -.01);
            break;
        case 6:
            Cut(0, -.63, 0, .63);
            Cut(0, -.62, -.41, -.14);
            Cut(0, -.62, .41, -.14);
            break;
        case 7:
            Cut(.23, -.5, -.3, 0);
            Cut(-.3, 0, .23, .5);
            break;
        }
    }
}
void Board::Runes()
{
    const auto &Guesses = L(TEXT("guesses")), &Draft = L(TEXT("draft"));
    const int Count = Guesses.Num(), Max = N(TEXT("limit")), Slots = N(TEXT("slots")),
              RunesAvailable = N(TEXT("colors")), Cursor = N(TEXT("cur"));
    const bool Duplicates = B(TEXT("duplicates"));
    const C Iris = Dye(0xdfa6ff), Slate = Dye(0x2b2443);
    Accent = Iris;
    Header(TEXT("The forgotten language"));
    Side(TEXT("Decipher the hidden sequence."),
         Duplicates ? TEXT("Runes can repeat. The marks for each guess are sorted by type. Their order gives "
                           "no clue to the correct slots.")
                    : TEXT("Use each rune only once. The marks are sorted by type. Their order gives no clue "
                           "to the correct slots."));
    Text(TEXT("GUESSES LEFT"), 1057, 40, 15, Mute, true, true, 197, 111);
    Text(FString::Printf(TEXT("%.0f / %d"), N(TEXT("remaining")), Max), 1057, 81, 31, Sun, true);
    Fade(107, 158, 861, 595, Slate, Dye(0x12152a));
    Box(121, 172, 833, 566, Coal);
    // Recessed stone ledger. The feedback is grouped together in its own
    // seal away from the slots so a mark cannot look position-specific.
    Frame(107, 158, 861, 595);
    const double H = 462. / Max;
    const bool Playing = S(TEXT("outcome")).IsEmpty();
    const int Entries = Count + (Playing ? 1 : 0);
    int Occupied = 0, Selected = -1;
    TMap<int, int> Uses;
    for (int I = 0; I < Draft.Num(); ++I)
        if (!Draft[I]->IsNull())
        {
            ++Occupied;
            const int Id = Draft[I]->AsNumber();
            ++Uses.FindOrAdd(Id);
            if (I == Cursor && Playing)
                Selected = Id;
        }
    // Clearing the row empties its slots immediately. Quest retains the last
    // rejection until the next rune is chosen, but it applied to the old draft.
    const FString Warning = Occupied == Slots ? S(TEXT("warning")) : FString();
    bool Highlighted = false;
    const auto MarkX = [&](int Id) { return 803 + (Id - (Slots - 1) * .5) * 42; };
    const auto SlotX = [&](int Id) { return 435 + (Id - (Slots - 1) * .5) * 86; };
    Fade(125, 175, 825, 45, Dye(0x3f365a), Slate);
    Text(TEXT("TRY"), 180, 198, 15, Mute, true, true, 80, 128);
    Text(TEXT("INSCRIPTION"), 435, 198, 15, Mute, true, true, 255, 140);
    Text(TEXT("MARKS"), 803, 198, 15, Mute, true, true, 181, 140);
    Line(125, 220, 949, 220, Brass, 1.2);
    const bool Opening = !History.Values.Contains(-1);
    if (Opening || Count != History.Values.FindRef(-1))
    {
        History.Values.Add(-1, Count);
        History.Ages.Add(-1, Opening ? Now - 10. : Now);
    }
    const double Elapsed = Now - History.Ages.FindRef(-1);
    for (int I = 0; I < Max; ++I)
    {
        const bool Done = I < Count, Active = !Done && I < Entries;
        const double CY = 227 + H * (I + .5);
        const double Radius = H * .365;
        const C Base = Active ? Dye(0x503663) : Done ? Dye(0x262b41) : Dye(0x181930);
        Fade(125, CY - H * .5 + 1, 825, H - 2, Base, Mix(Base, Night, .47));
        if (Done && I == Count - 1 && Elapsed < .38)
        {
            const double Sweep = Smooth(Elapsed / .38);
            Light({259 + 601 * Sweep, CY}, 123, H * .47, A(Sun, .31 * sin(Sweep * UE_DOUBLE_PI)));
        }
        if (Active)
        {
            Box(125, CY - H * .5, 825, 2, Brass);
            Box(125, CY + H * .5 - 2, 825, 2, Brass);
            Tri({125, CY - 14}, {144, CY}, {125, CY + 14}, Sun);
        }
        Text(FString::Printf(TEXT("%02d"), I + 1), 180, CY, 19,
             Active ? Sun
             : Done ? Mute
                    : Dye(0x697089),
             true);
        const auto &RunesInRow = Done ? Guesses[I]->AsArray()[0]->AsArray() : Draft;
        for (int J = 0; J < Slots; ++J)
        {
            const P Position(SlotX(J), CY);
            const bool Filled = (Done || Active) && RunesInRow.IsValidIndex(J) && !RunesInRow[J]->IsNull();
            const int ID = Filled ? RunesInRow[J]->AsNumber() : -1;
            const int Key = I * Slots + J;
            if (Filled && (!History.Values.Contains(Key) || ID != History.Values.FindRef(Key)))
                History.Ages.Add(Key, Opening ? Now - 10. : Now);
            History.Values.Add(Key, ID);
            if (Active && Cursor == J)
                Light(Position, H, H * .7, A(Iris, .21));
            if (Filled)
            {
                // Trace only an identical glyph in a submitted row. The sorted
                // marks remain separate and never take part in this comparison.
                const bool Echo = Done && Selected == ID && Warning.IsEmpty();
                const bool Rejected = Active && !Warning.IsEmpty() && !Duplicates && Uses.FindRef(ID) > 1;
                if (Echo || Rejected)
                {
                    Highlighted = Highlighted || Echo;
                    const C Halo = Rejected ? Ruby : StoneColor(ID);
                    Light(Position, 42, H * .54, A(Halo, .42));
                    for (int Sign : {-1, 1})
                    {
                        const P Pin = Position + P(Sign * (Radius + 7.), 0);
                        Gem(Pin, 5., 7., Coal);
                        Gem(Pin, 3.5, 5., Rejected ? Ruby : Ivory);
                    }
                }
                const double T = 1. - Smooth((Now - History.Ages.FindRef(Key)) / .19);
                RuneStone(Position, ID, Radius * (1. + .13 * T));
            }
            else
            {
                const P U(Radius * .74, 0), V(0, Radius * .84);
                Quad(Position - V, Position + U, Position + V, Position - U, Dye(0x101224));
                for (int Side : {-1, 1})
                {
                    Stroke(Position - V, Position + U * Side, Coal, 1.7);
                    Stroke(Position + V, Position + U * Side, Active ? Dye(0x946cad) : Slate, 1.7);
                }
                if (Active)
                    Box(Position.X - 4, CY, 8, 1.8, Mute);
            }
            if (Active && Cursor == J)
                Focus(Position, 62, H - 4, Sun);
            if (Active && Playable())
                Pick(TEXT("slot"), 0, J, Position.X - 40, CY - H * .5 + 2, 80, H - 4);
        }
        if (Done)
        {
            const auto &Hints = Guesses[I]->AsArray()[1]->AsArray();
            for (int J = 0; J < Hints.Num(); ++J)
            {
                const double Age = (Elapsed - .045 * J) / .25;
                const double Pulse = I == Count - 1 && Age > 0 && Age < 1 ? sin(UE_DOUBLE_PI * Age) : 0.;
                Clue(*this, {MarkX(J), CY}, Hints[J]->AsNumber(), H * (.184 + .05 * Pulse));
            }
        }
        else if (Active)
            Text(TEXT("Your guess"), 803, CY, 18, Iris, true, false);
        else
            Line(769, CY, 837, CY, A(Mute, .12), 1.6);
    }
    for (int J : {228, 664})
        Line(J, 177, J, 691, A(Brass, .52), 1.2);
    const bool Filled = Occupied == Slots;
    if (Playing)
    {
        FString Prompt = !Warning.IsEmpty() ? Warning
                         : Filled           ? TEXT("Ready to submit.")
                         : Selected >= 0    ? TEXT("Choose another slot.")
                                            : TEXT("Choose a rune.");
        if (Highlighted)
            Prompt += TEXT("   Earlier uses of this rune glow.");
        Text(Prompt, 536, 714, 21, !Warning.IsEmpty() ? Ruby : Filled ? Sun : Mute, true, false, 781);
    }
    const TCHAR *Labels[] = {TEXT("No match"), TEXT("Right rune, wrong slot"), TEXT("Right rune and slot")};
    for (int J = 0; J < 3; ++J)
    {
        Clue(*this, {1093, 461. + 52 * J}, 2 - J, 12);
        Text(Labels[2 - J], 1128, 461 + 52 * J, 21, Ivory, false, false);
    }
    Rule(1074, 608, 414);
    Text(TEXT("AVAILABLE RUNES"), 1281, 649, 16, Iris, true, true, 333, 123);
    for (int I = 0; I < RunesAvailable; I++)
    {
        const P Slot(1281 + (I - (RunesAvailable - 1) * .5) * 53., 709);
        if (Selected == I)
            Light(Slot, 51, 54, A(StoneColor(I), .28));
        RuneStone(Slot, I, 21);
        if (Selected == I)
            Focus(Slot, 49, 60, Ivory);
        if (Playable())
            Pick(TEXT("stone"), I, 0, Slot.X - 26, Slot.Y - 30, 52, 60);
    }
    // Duplicate checks belong to the original submit action, including
    // the first submission that generates the code. Only gate empty slots.
    TArray<FString> Inactive;
    if (!Filled)
        Inactive.Add(TEXT("Enter"));
    if (!Occupied && !Cursor)
        Inactive.Add(TEXT("F"));
    Keys({{TEXT("Up / Down"), TEXT("Cycle")},
          {TEXT("Left / Right"), TEXT("Slot")},
          {TEXT("Enter"), TEXT("Submit")},
          {TEXT("F"), TEXT("Clear row")}}, Inactive);
}
} // namespace Trials

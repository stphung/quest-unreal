#include "HavenMap.h"

namespace Trials
{
namespace
{
void Coffer(Board &B, P Q, double Size, int Capacity, int Used)
{
    auto Corner = [&](double X, double Y) { return Q + P(X, Y) * Size; };
    auto Plate = [&](double X, double Y, double W, double H, C Top, C Bottom) {
        B.Fade(Q.X + X * Size, Q.Y + Y * Size, W * Size, H * Size, Top, Bottom);
    };
    const C Wood = Dye(0x834623), Walnut = Dye(0x37191b), Honey = Dye(0xf1ad46), Dark = Dye(0x603421);
    B.Light(Q, Size * 1.35, Size * 1.31, A(Sea, .19));
    B.Ellipse(Corner(0, .72), 1.3 * Size, .18 * Size, A(Coal, .76));
    for (int I : {-1, 1})
        Plate(.73 * I - .105, .48, .21, .26, Honey, Dark);
    B.Quad(Corner(-1, -.26), Corner(-.92, -.74), Corner(.92, -.74), Corner(1, -.26), Dark);
    for (int I = 0; I < 3; ++I)
        Plate(-.91, -.72 + I * .153, 1.82, .14, Wood, Walnut);
    for (int I : {-1, 1})
        for (int J : {-1, 1})
        {
            const double X = .78 * I + (J < 0 ? -.125 : .125);
            B.Stroke(Corner(X, -.74), Corner(X * 1.09, -.28), Honey, .065 * Size);
            B.Disc(Corner(X * 1.05, -.56), .019 * Size, Walnut, 12);
        }
    Plate(-.94, -.76, 1.88, .051, Sun, Brass);
    Plate(-1.01, -.305, 2.02, .116, Sun, Dark);
    Plate(-1., -.19, 2., .82, Walnut, Coal);
    for (int I = 0; I < 4; I++)
        Plate(-.96, -.09 + .17 * I, 1.92, .145, Wood, Walnut);
    for (int I : {-1, 1})
    {
        Plate(.78 * I - .1, -.16, .2, .77, Honey, Dark);
        for (double Y : {-.035, .23, .46})
            B.Gem(Corner(I * .78, Y), Size * .043, Size * .045, Sun);
    }
    Plate(-1., .52, 2., .102, Honey, Dark);
    Plate(-1.025, -.18, 2.05, .081, Honey, Dark);
    if (Used)
    {
        B.Light(Corner(0, -.18), Size * 1.24, Size * .58, A(Sea, .61));
        Plate(-.99, -.205, 1.98, .027, Ivory, Sea);
    }
    for (int I = 0; I < Capacity; I++)
    {
        P At = Corner((I - .5 * (Capacity - 1)) * .399, -.055);
        B.Gem(At, Size * .241, Size * .303, Honey);
        B.Gem(At, Size * .195, Size * .251, Night);
        B.Gem(At, Size * .142, Size * .183, I < Used ? Sea : Dark);
        if (I < Used)
        {
            B.Light(At, Size * .291, Size * .42, A(Sea, .42));
            B.Star(At, Size * .104, Ivory);
        }
    }
}
void Retained(Board &B, const View &Vault)
{
    const auto &Items = Vault->GetArrayField(TEXT("items"));
    const int Capacity = Vault->GetIntegerField(TEXT("capacity")),
              Used = Vault->GetIntegerField(TEXT("used"));
    const bool Confirm = Vault->GetBoolField(TEXT("confirm"));
    const bool RankChanged = B.D.HasField(TEXT("enabled")) && !B.B(TEXT("enabled"));
    B.Fade(0, 0, 1600, 900, A(Night, .954), A(Coal, .98));
    B.Light({362, 196}, 805, 628, Dye(0x265266, .45));
    B.Text(TEXT("HAVEN    /    PRESTIGE"), 92, 57, 16, Sea, false, true, 900, 175);
    B.Text(B.S(TEXT("title")), 90, 104, 39, Ivory);
    B.Text(B.S(TEXT("subtitle")), 93, 150, 21, Mute, false, false);
    B.Rule(91, 184, 938);
    bool CanSwitch = false;
    B.Scrolling();
    for (int I = 0; I < Items.Num(); I++)
    {
        const auto Row = Items[I]->AsObject();
        const double Y = 235 + I * 79.;
        const bool Chosen = Row->GetBoolField(TEXT("checked")), Empty = Row->GetBoolField(TEXT("empty")),
                   Picked = Row->GetBoolField(TEXT("selected"));
        const C Ink = Empty ? Mute : Mix(Dye(Row->GetIntegerField(TEXT("color"))), Ivory, .22);
        if (Picked)
            CanSwitch = Row->GetBoolField(TEXT("enabled"));
        B.Fade(90, Y - 34, 946, 68,
               Picked   ? Dye(0x594134)
               : Chosen ? Dye(0x1d4646)
                        : Dye(0x172336),
               Dye(0x101624));
        if (Picked && !Confirm)
            B.Focus({563, Y}, 950, 72, Sun);
        if (!Confirm && !RankChanged)
            B.Pick(TEXT("vault"), I, 0, 90, Y - 34, 946, 68, TEXT("SpaceBar"));
        B.Gem({126, Y}, 16, 18, Chosen ? Sea : Brass);
        B.Gem({126, Y}, 13, 15, Night);
        if (Chosen)
        {
            B.Stroke({117, Y}, {124, Y + 6}, Sea, 4);
            B.Stroke({124, Y + 6}, {136, Y - 8}, Sea, 4);
        }
        B.Text(Row->GetStringField(TEXT("slot")), 161, Y, 19, Picked ? Sun : Mute, false, true, 140);
        if (Empty)
        {
            B.Text(TEXT("Empty"), 318, Y, 18, Dye(0x8191a7), false, false);
            continue;
        }
        const auto Prefix = Row->GetStringField(TEXT("prefix"));
        B.Text(Prefix, 318, Y - 10, 20, Mix(Dye(Row->GetIntegerField(TEXT("enhancementColor"))), Ivory, .18),
               false, true, 52);
        const double Start = Prefix.IsEmpty() ? 318 : 372;
        B.Text(Row->GetStringField(TEXT("name")), Start, Y - 10, 22, Ink, false, true, 817 - Start);
        B.Text(FString::Printf(TEXT("%s    •    iLvl %d    •    Tier %d    •    Zone %d"),
                               *Row->GetStringField(TEXT("rarity")), Row->GetIntegerField(TEXT("level")),
                               Row->GetIntegerField(TEXT("tier")), Row->GetIntegerField(TEXT("zone"))),
               318, Y + 16, 16, Mute, false, false, 491);
        const int Bonus = Row->GetIntegerField(TEXT("extraPower"));
        B.Text(FString::FromInt(Row->GetIntegerField(TEXT("power"))) +
                   (Bonus ? FString::Printf(TEXT("  +%d"), Bonus) : TEXT("")),
               920, Y - 8, 23, Chosen ? Sea : Ivory, true, true, 159);
        B.Text(TEXT("POWER"), 920, Y + 17, 13, Mute, true, true, 129, 124);
    }
    B.Fade(1096, 80, 422, 669, Dye(0x182f3c), Dye(0x0c101c));
    B.Frame(1096, 80, 422, 669, Confirm || RankChanged ? Ruby : Brass);
    B.Text(TEXT("THE VAULT"), 1307, 134, 16, Sun, true, true, 300, 172);
    Coffer(B, {1307, 295}, 120, Capacity, Used);
    B.Text(FString::Printf(TEXT("%d of %d secured"), Used, Capacity), 1307, 457, 30, Sea, true);
    B.Rule(1139, 507, 336);
    if (RankChanged)
    {
        B.Text(TEXT("Prestige rank increased"), 1307, 549, 23, Ruby, true, true, 355);
        B.Wrap(B.S(TEXT("warning")), 1143, 602, 21, Ivory, 329, 30);
        B.Text(TEXT("Go back. Confirming now can record"), 1307, 682, 17, Sun, true, true, 365);
        B.Text(TEXT("an extra Deep generation."), 1307, 706, 17, Sun, true, true, 365);
    }
    else if (Confirm)
    {
        B.Text(TEXT("Prestige anyway?"), 1307, 552, 24, Ruby, true);
        B.Wrap(B.S(TEXT("warning")), 1144, 609, 21, Ivory, 328, 33);
    }
    else
    {
        B.Wrap(Used == Capacity ? TEXT("All slots are filled. Release an item to make room for another.")
                                : TEXT("Mark the equipment you want to carry into your next life."),
               1143, 566, 21, Ivory, 325, 30);
        B.Text(TEXT("Unmarked items will be lost."), 1307, 698, 19, Ruby, true, true, 357);
    }
    B.Rule(72, 781, 1456);
    if (RankChanged || Confirm || CanSwitch)
        B.Hints();
    else
        B.Keys({{TEXT("Up/Down"), TEXT("Navigate")},
                {TEXT("Space"), TEXT("Toggle")},
                {TEXT("Enter"), TEXT("Confirm Prestige")},
                {TEXT("Esc"), TEXT("Cancel")}},
               {TEXT("Space")});
}
} // namespace
void Board::Haven()
{
    const View *VaultData = nullptr;
    if (D.TryGetObjectField(TEXT("vault"), VaultData))
    {
        Retained(*this, *VaultData);
        return;
    }
#if !UE_BUILD_SHIPPING
    if (Hearth::Caller().Room >= 0)
        return;
#endif
    const auto &Rooms = L(TEXT("rooms"));
    const int Cursor = N(TEXT("cursor"));
    if (!Rooms.IsValidIndex(Cursor))
        return;
    const View Current = Rooms[Cursor]->AsObject();
    const auto Phase = S(TEXT("phase"));
    const bool Inspect = Phase == TEXT("Tree"), ForgeStep = Phase == TEXT("Forge"),
               Cap = Current->GetStringField(TEXT("id")) == TEXT("StormForge");
    const C Edge = ForgeStep ? Sea : Inspect ? Brass : Sun;
    const auto &Storm = D.GetObjectField(TEXT("stormbreaker"));
    const bool Forged = Storm->GetBoolField(TEXT("forged"));
    Fade(0, 0, 1600, 160, Night, A(Night, 0.));
    Fade(0, 716, 1600, 99, A(Night, 0), A(Night, .97));
    Fade(0, 815, 1600, 85, A(Night, .97), Night);
    if (!Inspect)
        Box(0, 0, 1600, 900, A(Night, .29));
    Text(TEXT("HAVEN"), 69, 53, 37, Ivory, false, true, 316, 152);
    Text(FString::Printf(TEXT("%d of %d rooms built"), int(N(TEXT("built"))), Rooms.Num()), 71, 95, 21, Sun,
         false, true, 184);
    const List &Bonuses = L(TEXT("bonuses"));
    if (!Bonuses.IsEmpty())
    {
        // Keep the full source labels legible inside the sky above the first roofline.
        const int Rows = FMath::DivideAndRoundUp(Bonuses.Num(), 3);
        const double Mid = 572., Width = FMath::Min(3, Bonuses.Num()) * 201.;
        const double Height = 38. + Rows * 26., Top = 66. - Height * .5, Left = Mid - Width * .5;
        Fade(Left, Top, Width, Height, A(Dye(0x142a38), .94), A(Night, .9));
        Line(Left, Top + Height, Left + Width, Top + Height, A(Brass, .73), 1.4);
        for (int Sign : {-1, 1})
        {
            const double X = Mid + 84 * Sign;
            Line(X, Top + 17, Mid + (Width * .5 - 9) * Sign, Top + 17, A(Brass, .74), 1.3);
            Gem({X, Top + 17}, 4, 5, Sun);
        }
        Text(TEXT("ACTIVE BONUSES"), Mid, Top + 17, 15, Sea, true, true, 145, 122);
        int Index = 0;
        for (int Row = 0; Row < Rows; ++Row)
        {
            const int Cols = FMath::DivideAndRoundUp(Bonuses.Num() - Index, Rows - Row);
            const double Cell = Width / Cols, Y = Top + 44 + 26 * Row;
            for (int Col = 0; Col < Cols; ++Col)
            {
                const double X = Left + Cell * Col;
                if (Col > 0)
                    Gem({X, Y}, 3, 4.5, Brass);
                Text(Bonuses[Index++]->AsString(), X + Cell * .5, Y, 19.5, Ivory, true, true, Cell - 16);
            }
        }
    }
    Text(TEXT("PRESTIGE"), 960, 40, 15, Mute, true, true, 148, 143);
    Text(Grouped(N(TEXT("prestige"))) + TEXT(" PR"), 960, 78, 30, Sun, true, true, 154);
    for (int I = 0; I < FMath::Min(int(Hearth::Count), Rooms.Num()); I++)
    {
        const auto Room = Rooms[I]->AsObject();
        const bool Selected = I == Cursor, Open = Room->GetBoolField(TEXT("unlocked"));
        const int Tier = Room->GetIntegerField(TEXT("tier")), Max = Room->GetIntegerField(TEXT("maxTier"));
        const P Q = Hearth::Plot[I];
        const C Ink = Selected ? Sun : Tier ? Ivory : Open ? Sea : Mute;
        const double Title = Q.Y + 48.;
        if (Selected)
        {
            double T = sin(Idle * 3.5);
            for (int J : {-1, 1})
            {
                const P At = Q + P(J * (68. + 3 * T), -8);
                Tri(At - P(5 * J, 0), At + P(10 * J, 11), At + P(10 * J, -11), Sun, Brass, Sun);
                Gem(At + P(11 * J, 0), 3, 6, Ivory);
            }
            for (int K = 0; K < 60; K++)
            {
                auto RingPoint = [&](int S) { return Q + Ray(S * Tau / 60.) * P(61, 46); };
                if ((K >= 5 && K < 25) || (K >= 36 && K < 54))
                    continue;
                Stroke(RingPoint(K), RingPoint(K + 1), A(Sun, .88), 2.5);
            }
        }
        else if (!Open)
            Light(Q - P(0, 14), 92, 93, A(Night, .47));
        const double W = FMath::Clamp(15. + Room->GetStringField(TEXT("name")).Len() * 5.18, 51., 73.);
        Box(Q.X - W, Title - 15, W * 2, 31, Selected ? Sun : Tier ? Brass : Dye(0x2b3945));
        Fade(Q.X - W + 1.4, Title - 13.5, W * 2 - 2.8, 28, Selected ? Dye(0x5c3825) : Dye(0x142435), Coal);
        Text(Room->GetStringField(TEXT("name")), Q.X, Title, 18, Ink, true, true, W * 2 - 10);
        if (Inspect)
            Pick(TEXT("rooms"), I, 0, Q.X - 74, Q.Y - 54, 148, 128);
        for (int J = 0; J < Max; J++)
        {
            const P At(Q.X + (J - .5 * (Max - 1)) * 17, Title + 19.);
            Gem(At, 8, 8, Coal);
            Gem(At, 5.8, 5.8, J < Tier ? Sea : Open ? Brass : Dye(0x546374));
            if (J >= Tier)
                Gem(At, 3.9, 3.9, Coal);
        }
    }

    if (Inspect)
        Scrolling();
    Fade(1076, 48, 475, 713, Dye(0x182937), Dye(0x0b101e));
    if (!Inspect)
        Light({1313, 151}, 229, 177, A(Edge, .15));
    Frame(1076, 48, 475, 713, Edge);
    const double X = 1112, W = 402;
    const int Tier = Current->GetIntegerField(TEXT("tier"));
    const int Limit = Current->GetIntegerField(TEXT("maxTier"));
    // Legacy or playtest rooms can exceed the last offered upgrade.
    const bool Complete = Cap ? Forged : Inspect && Tier >= Limit;
    Text(ForgeStep  ? TEXT("STORM FORGE")
         : !Inspect ? TEXT("CONSTRUCTION")
         : Tier > Limit ? TEXT("MAX TIER")
         : Tier ? FString::Printf(TEXT("TIER %d   /   %d"), Tier, Limit)
         : Current->GetBoolField(TEXT("unlocked")) ? TEXT("FOUNDATIONS")
                                                   : TEXT("LOCKED"),
         X, 91, 15, Inspect ? Sea : Sun, false, true, W, 154);
    Text(Inspect ? S(TEXT("subtitle")) : S(TEXT("title")), X, 134, 32, Ivory, false, true, W);
    Rule(X, 170, W);
    if (!Inspect)
        Text(S(TEXT("subtitle")), X, 204, 23, Sea, false, true, W);
    // Leave space for the source's longer lore entry at the summit.
    const int Small = Cap ? 17 : 19;
    const double Y = Wrap(S(TEXT("description")), X, Inspect ? 205 : 249, Small, Mute, W, Small + 6);
    if (Cap && Storm->GetBoolField(TEXT("built")))
    {
        const double First = FMath::Max(507., Y + 6.);
        if (!Forged)
        {
            for (int J = 0; J < 2; J++)
            {
                const bool Met = Storm->GetBoolField(J ? TEXT("prestige") : TEXT("leviathan"));
                const C Ink = Met ? Green : Ruby;
                const double Top = First + 36 * J;
                Gem({X + 9, Top}, 8, 10, Ink);
                if (!Met)
                    Gem({X + 9, Top}, 5, 7, Night);
                Text(J ? FString::Printf(TEXT("%d prestige ranks"), Storm->GetIntegerField(TEXT("cost")))
                       : TEXT("Catch the Storm Leviathan"),
                     X + 30, Top, 19, Ink, false, true, W - 30);
            }
        }
        else
            Text(TEXT("Stormbreaker"), X, First, 25, Sun);
    }
    else
    {
        double First = FMath::Max(Y + 9., 394.);
        for (auto &TierInfo : L(TEXT("tiers")))
        {
            const View Row = TierInfo->AsObject();
            const bool Owned = Row->GetBoolField(TEXT("owned")), Next = Row->GetBoolField(TEXT("next")),
                       Active = Row->GetBoolField(TEXT("active"));
            const C Ink = Active ? Sea : Next ? Sun : Owned ? Mute : Dye(0x899aaf);
            if (Next || Active)
                Box(X - 6, First - 18, W + 12, 36, A(Ink, .075));
            Gem({X + 8, First}, 7, 9, Ink);
            if (!Owned)
                Gem({X + 8, First}, 4, 6, Night);
            Text(FString::Printf(TEXT("T%d"), Row->GetIntegerField(TEXT("tier"))), X + 25, First, 17, Ink);
            Text(Row->GetStringField(TEXT("bonus")), X + 73, First, 19, Ink, false, Active || Next, W - 79);
            First += 40;
        }
        if (!Current->GetBoolField(TEXT("unlocked")))
        {
            FString Need;
            for (auto &Link : Current->GetArrayField(TEXT("parents")))
            {
                const auto Parent = Rooms[int(Link->AsNumber())]->AsObject();
                if (!Parent->GetIntegerField(TEXT("tier")))
                {
                    if (!Need.IsEmpty())
                        Need += TEXT(" + ");
                    Need += Parent->GetStringField(TEXT("name"));
                }
            }
            Text(TEXT("Requires ") + Need, X, 588, 19, Sun, false, true, W);
        }
    }
    Rule(X, 620, W);
    if (D.HasTypedField<EJson::Number>(TEXT("cost")))
    {
        Mark(X, 659, W, Inspect ? TEXT("Cost") : TEXT("Spend"),
             Grouped(N(TEXT("cost"))) + TEXT(" PR"), Sun);
        if (D.HasTypedField<EJson::Number>(TEXT("after")) && N(TEXT("prestige")) >= N(TEXT("cost")))
            Mark(X, 694, W, TEXT("Remaining"), Grouped(N(TEXT("after"))) + TEXT(" PR"), Ivory);
    }
    if (!S(TEXT("warning")).IsEmpty())
        Text(S(TEXT("warning")), 1313, 728, 17,
             Complete ? Sea : B(TEXT("enabled")) ? Mute : Ruby,
             true, true, W);
    Rule(67, 790, 1466);
    if (Inspect && !B(TEXT("enabled")))
        Keys({{TEXT("Up/Down"), TEXT("Navigate")},
              {TEXT("Enter"), TEXT("Build/Forge")},
              {TEXT("Esc"), TEXT("Close")}},
             {TEXT("Enter")});
    else
        Hints();
}
} // namespace Trials

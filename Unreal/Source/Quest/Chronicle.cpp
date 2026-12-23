#include "Meadow.h"

namespace
{
using namespace Trials;
const C Glass = Dye(0x24384a), Plum = Dye(0xc1a7ff), Honey = Dye(0xf8b952);
FString Digits(double Value)
{
    FString S = FString::Printf(TEXT("%.0f"), Value);
    for (int I = S.Len() - 3; I > 0; I -= 3)
        S.InsertAt(I, TEXT(","));
    return S;
}

FString RatioText(double Value, double Max)
{
    return Digits(Value) + TEXT("  /  ") + Digits(Max);
}

// Quest truncates estimates to whole minutes, then hours and days.
FString Estimate(const Board &B, const TCHAR *Key)
{
    const double Value = B.N(Key, -1);
    if (Value < 0)
        return {};
    if (Value < 60)
        return TEXT("~<1m");
    const int64 M = int64(Value / 60), H = M / 60;
    if (M < 60)
        return FString::Printf(TEXT("~%lldm"), M);
    if (H < 24)
        return M % 60 ? FString::Printf(TEXT("~%lldh %lldm"), H, M % 60) : FString::Printf(TEXT("~%lldh"), H);
    return H % 24 ? FString::Printf(TEXT("~%lldd %lldh"), H / 24, H % 24)
                  : FString::Printf(TEXT("~%lldd"), H / 24);
}

void FinePrint(Board &B, double Y, const FString &Left, const FString &Right, C Hue)
{
    B.Text(Left, 735, Y, 17, Hue, false, true, 475, 105);
    B.Text(Right, 1337, Y, 17, Mute, false, true, 212);
}

C RarityHue(const FString &Rarity)
{
    if (Rarity == TEXT("Legendary"))
        return Sun;
    if (Rarity == TEXT("Epic"))
        return Plum;
    if (Rarity == TEXT("Rare"))
        return Dye(0x82c6ff);
    if (Rarity == TEXT("Magic"))
        return Green;
    return Rarity.IsEmpty() ? Dye(0x8699a3) : Ivory;
}

void Crest(Board &B, P At, C Metal, int Index)
{
    B.Light(At, 52, 49, A(Metal, .12));
    B.Gem(At, 36, 36, A(Metal, .45));
    B.Gem(At, 34, 34, Night);
    B.Ring(At, 26, A(Metal, .63), 1.5);
    B.Disc(At, 24, Mix(Night, Metal, .065));
    SlotSign(B, At, Index, Metal, 18);
}

void EquipmentPage(Board &B, const FQuestSession &Run)
{
    const auto &Slots = Run.Frame->GetArrayField(TEXT("equipment"));
    const auto &Forge = B.L(TEXT("enhancements")), &Power = B.L(TEXT("gearPower"));
    const auto &Etchings = B.L(TEXT("sigilSlots"));
    for (int I = 0; I < Slots.Num(); ++I)
    {
        const auto &Row = Slots[I]->AsArray();
        if (Row.Num() < 4)
            continue;
        const double Y = 151 + 96 * I;
        const FString Rarity = Row[3]->AsString();
        const C Hue = RarityHue(Rarity);
        const bool Empty = Rarity.IsEmpty();
        const int Level = Forge.IsValidIndex(I) ? int(Forge[I]->AsNumber()) : 0;
        B.Fade(720, Y - 43, 848, 88, Mix(Glass, Hue, Empty ? .008 : .034), Dye(0x131f2c));
        B.Box(720, Y - 43, 3, 88, A(Hue, Empty ? .23 : .79));
        Crest(B, {771, Y}, Hue, I);
        FString Slot = Row[0]->AsString();
        if (Level)
            Slot += FString::Printf(TEXT("  +%d"), Level);
        if (Empty)
        {
            B.Text(Slot, 827, Y, 23, Mute);
            B.Text(TEXT("Empty"), 1435, Y, 19, Hue, true, false);
            continue;
        }
        B.Text(Row[1]->AsString(), 827, Y - 22, 25, Hue, false, true, 435);
        B.Text(Slot, 1352, Y - 22, 18, Ivory, true, true, 157);
        B.Text(Rarity, 1491, Y - 22, 16, Hue, true, true, 123, 65);
        if (Row.Num() >= 6)
        {
            FString Detail = Row[4]->AsString();
            if (Power.IsValidIndex(I))
            {
                const auto Item = Power[I]->AsObject();
                const double Bonus = Item->GetNumberField(TEXT("bonus"));
                if (Bonus > 0)
                    Detail += FString::Printf(TEXT("   +   %.0f forged   =   %.0f"), Bonus,
                                              Item->GetNumberField(TEXT("base")) + Bonus);
            }
            B.Text(Detail, 827, Y + 5, 17, Mute, false, false, 715);
            B.Text(Row[5]->AsString(), 827, Y + 28, 17, Ivory, false, false, 715);
        }
    }
    const int Count = int(B.N(TEXT("sigilUnlocked")));
    if (Count <= 0)
        return;
    const double Start = 825. - 32 * Count;
    B.Fade(0, Start - 95, 689, 100, A(Night, 0), A(Night, .95));
    B.Box(0, Start + 5, 689, 895 - Start, A(Night, .95));
    B.Text(TEXT("STORM SIGILS"), 51, Start - 14, 17, Sea, false, true, 340, 132);
    B.Text(FString::Printf(TEXT("%d of %d etched"), Etchings.Num(), Count), 481, Start - 14, 17, Mute, false,
           true, 184);
    B.Line(51, Start + 5, 638, Start + 5, A(Sea, .48), 1.);
    for (int I = 1; I <= Count; I++)
    {
        const double Y = Start + 32 * I;
        View Sigil;
        for (const auto &Item : Etchings)
            if (Item->AsObject()->GetIntegerField(TEXT("slot")) == I)
                Sigil = Item->AsObject();
        B.Gem({63, Y}, 9, 10, Sigil ? Sea : Mute);
        B.Gem({63, Y}, 6, 7, Sigil ? Dye(0x137996) : Night);
        B.Text(Sigil ? Sigil->GetStringField(TEXT("name")) : TEXT("Unetched"), 88, Y, 19,
               Sigil ? Ivory : Mute, false, true, 218);
        if (!Sigil)
            continue;
        B.Text(Sigil->GetStringField(TEXT("grade")), 320, Y, 17, Mute, false, false, 118);
        B.Text(Sigil->GetStringField(TEXT("value")), 452, Y, 19, Sea, false, true, 194);
    }
}

void AttributePage(Board &B, const FQuestSession &Run)
{
    FinePrint(B, 125, TEXT("ATTRIBUTES"), TEXT("Cap    ") + Digits(B.N(TEXT("attributeCap"))), Sun);
    const auto &Stats = B.L(TEXT("attributes")), &Mods = B.L(TEXT("attributeModifiers"));
    for (int I = 0; I < Stats.Num(); ++I)
    {
        const auto &Row = Stats[I]->AsArray();
        const double X = 727. + 282. * (I % 3), Y = 187. + (I / 3) * 78.;
        const int Mod = Mods.IsValidIndex(I) ? int(Mods[I]->AsNumber()) : 0;
        const C Hue = I < 3 ? Honey : Sea;
        B.Fade(X, Y - 33, 270, 68, Mix(Glass, Hue, .042), Dye(0x152232));
        B.Box(X, Y - 33, 2, 68, A(Hue, .74));
        B.Text(Row[0]->AsString(), X + 16, Y, 20, Hue, false, true, 54, 82);
        B.Text(Row[1]->AsString(), X + 82, Y - 10, 25, Ivory, false, true, 173);
        B.Text(FString::Printf(TEXT("%+d modifier"), Mod), X + 82, Y + 16, 16, Mute, false, false, 173);
    }
    FinePrint(B, 341, TEXT("BASE STATS WITH EQUIPMENT"), TEXT(""), Sun);
    const auto &Rows = B.L(TEXT("derived"));
    for (int I = 0; I < Rows.Num(); ++I)
    {
        const auto &Row = Rows[I]->AsArray();
        const double X = 735 + (I % 2) * 423., Y = 390 + (I / 2) * 45.;
        if (I < Rows.Num() - 2)
            B.Line(X, Y + 23, X + 393, Y + 23, A(Mute, .16), 1);
        B.Text(Row[0]->AsString(), X, Y, 20, Mute, false, false, 184);
        B.Text(Row[1]->AsString(), X + 200, Y, 22, Ivory, false, true, 192);
    }
    B.Rule(734, 562, 816);
    const double Pr = Run.Number(TEXT("prestige"));
    const double Required = Run.Number(TEXT("required")), Level = Run.Number(TEXT("level"));
    const bool ReadyNow = B.B(TEXT("canPrestige"));
    B.Text(TEXT("Prestige  ") + Digits(Pr) + TEXT("    /    ") + B.S(TEXT("prestigeTier")), 735, 604, 28, Sun,
           false, true, 529);
    B.Text(FString::Printf(TEXT("%.2f×   with CHA"), B.N(TEXT("prestigeMultiplier"))), 1300, 604, 20, Plum,
           false, true, 246);
    B.Text(B.S(TEXT("prestigeBonus")), 735, 644, 19, Ivory, false, false, 538);
    B.Text(FString::Printf(TEXT("%.2f×   base"), B.N(TEXT("prestigeBase"))), 1300, 644, 18, Mute, false,
           false, 246);
    B.Text(TEXT("Level  ") + RatioText(Level, Required) + TEXT("    /    ") + Run.Text(TEXT("tier")) +
               TEXT("   P") + Digits(B.N(TEXT("nextPrestigeRank"), Pr + 1)),
           735, 698, 20, Ivory, false, true, 632);
    B.Text(ReadyNow ? TEXT("[P]   Prestige") : Estimate(B, TEXT("prestigeEta")), 1463, 698, 19,
           ReadyNow ? Green : Plum, true, true, 178);
    B.Gauge(736, 724, 811, 10, Required > 0 ? Level / Required : 0, ReadyNow ? Green : Plum);
    const auto &Opens = B.L(TEXT("nextUnlocks"));
    FString Unlocks;
    for (const auto &Name : Opens)
    {
        if (!Unlocks.IsEmpty())
            Unlocks += TEXT("    /    ");
        Unlocks += Name->AsString();
    }
    B.Text(FString::Printf(TEXT("Next rank    +%.4f×"), B.N(TEXT("nextPrestigeBonus"))), 735, 772, 19, Plum,
           false, true, 288);
    if (!Unlocks.IsEmpty())
        B.Text(TEXT("Unlocks    ") + Unlocks, 1050, 772, 19, Ivory, false, false, 500);
}

void RoutePage(Board &B, const FQuestSession &Run)
{
    const FString Place = Run.Text(TEXT("zone")) + TEXT("    /    ") + Run.Text(TEXT("place"));
    FinePrint(B, 125, FString::Printf(TEXT("ZONE %02d     "), Run.Number(TEXT("zoneId"))) + Place.ToUpper(),
              FString::Printf(TEXT("Area %d of %d"), Run.Number(TEXT("subId")), Run.Number(TEXT("subCount"))),
              Sun);
    const auto &Rows = B.L(TEXT("path"));
    const FString Note = B.S(TEXT("advice"));
    const C Guide = B.B(TEXT("ready")) ? Green : Sun;
    FString Goal = B.S(TEXT("hint"));
    if (Goal.IsEmpty())
        Goal = TEXT("Next boss    /    ") + Run.Text(TEXT("guardian"));
    B.Fade(726, 158, 838, Note.IsEmpty() ? 73 : 99, Mix(Glass, Guide, .065), Glass);
    B.Box(726, 158, 3, Note.IsEmpty() ? 73 : 99, Guide);
    B.Text(Goal, 754, Note.IsEmpty() ? 194 : 187, 25, Guide, false, true, 785);
    B.Text(Note, 754, 226, 18, Ivory, false, false, 785);
    const double Top = Note.IsEmpty() ? 271. : 292.;
    const double Dy = FMath::Min(52., (710. - Top) / FMath::Max(Rows.Num(), 1));
    const bool Alongside = Rows.Num() < 7;
    for (int I = 0; I < Rows.Num(); ++I)
    {
        const auto &Row = Rows[I]->AsArray();
        const double Y = Top + Dy * I;
        const FString Label = Row[0]->AsString();
        const TCHAR *Eta = Label == TEXT("Warband")       ? TEXT("missionEta")
                           : Label == TEXT("Power Cores") ? TEXT("nextCoreEta")
                                                          : nullptr;
        const FString When = Eta ? Estimate(B, Eta) : FString();
        if (I + 1 < Rows.Num())
            B.Line(750, Y, 750, Y + Dy, A(Brass, .56), 1.5);
        B.Gem({750, Y}, 8, 8, Brass);
        B.Gem({750, Y}, 5, 5, Night);
        B.Gem({750, Y}, 3, 3, Sun);
        B.Text(Label, 775, Y, 20, Mute, false, false, 171);
        B.Text(Row[1]->AsString(), 956, Y, 20, Ivory, false, true, When.IsEmpty() ? 588 : 437);
        B.Text(When, 1414, Y, 18, Sea, false, true, 135);
    }
    if (Alongside)
    {
        const double Y = FMath::Min(579., Top + Rows.Num() * Dy + 8);
        B.Rule(735, Y, 809);
        B.Text(TEXT("AREA GUARDIAN"), 735, Y + 42, 16, Sun, false, true, 308, 98);
        B.Text(Run.Text(TEXT("guardian")), 735, Y + 84, 26, Ivory, false, true, 522);
        const double Target = Run.Number(TEXT("target"));
        const double Done = Run.Flag(TEXT("boss")) ? Target : Run.Number(TEXT("kills"));
        B.Text(RatioText(Done, Target) + TEXT("   defeated"), 1308, Y + 84, 18, Sea, false, true, 229);
        B.Gauge(735, Y + 115, 809, 6, Target > 0 ? Done / Target : 0, Sea);
    }
    const TCHAR *Names[] = {TEXT("ACHIEVEMENTS"), TEXT("DUNGEONS"), TEXT("CHALLENGE WINS")};
    const TCHAR *Fields[] = {TEXT("unlocked"), TEXT("dungeons"), TEXT("wins")};
    for (int I = 0; I < 3; I++)
    {
        const double X = 727. + I * 282.;
        B.Fade(X, 716, 270, 82, Glass, Night);
        B.Text(Names[I], X + 135, 741, 16, Sun, true, true, 241, 96);
        B.Text(Digits(B.N(Fields[I])), X + 135, 776, 25, Ivory, true, true, 240);
    }
}

void LogPage(Board &B)
{
    FinePrint(B, 125, TEXT("RECENT ENCOUNTERS"), TEXT("Newest first"), Sun);
    const auto &Rows = B.L(TEXT("log"));
    if (Rows.IsEmpty())
        B.Text(TEXT("Waiting for the first encounter"), 735, 209, 21, Mute);
    for (int I = 0; I < Rows.Num(); I++)
    {
        const auto &Row = Rows[I]->AsArray();
        FString Message = Row[0]->AsString();
        // The terminal prefixes entries with an emoji. Preserve names in
        // non-Latin scripts following that mark.
        if (!Message.IsEmpty() && Message[0] >= 0x2300)
        {
            int32 Space;
            if (Message.FindChar(TEXT(' '), Space) && Space <= 4)
                Message.RightChopInline(Space + 1);
        }
        Message.TrimStartAndEndInline();
        // Quest may clear the defeated actor before formatting its log.
        if (Message.StartsWith(TEXT("defeated!")))
            Message = TEXT("Enemy ") + Message;
        const bool Crit = Row[1]->AsBool(), Own = Row[2]->AsBool();
        const double Y = 189 + 64 * I;
        const C Edge = Crit ? Sun : Own ? Sea : Ruby;
        B.Fade(726, Y - 29, 836, 58, Mix(Glass, Edge, .027), Dye(0x152231));
        B.Disc({763, Y}, 18, Night);
        if (Crit)
            B.Star({763, Y}, 14, Sun);
        else
        {
            const double DX = Own ? 7 : -7;
            B.Line(763 - DX, Y - 9, 763 + DX, Y, Edge, 3);
            B.Line(763 - DX, Y + 9, 763 + DX, Y, Edge, 3);
        }
        B.Text(Message, 800, Y, 20, Crit ? Sun : Ivory, false, Crit, 741);
    }
}
} // namespace

void AMeadowHUD::CharacterSheet(const Trials::View &Book)
{
    using namespace Trials;
    Memory Still;
    Board B(Canvas, Typeface, Book, Still, Clock, Run.Number(TEXT("tickMs")) * .001, TEXT("hero"));
    B.Fade(0, 0, 710, 259, A(Night, .95), A(Night, 0));
    B.Fade(0, 542, 710, 254, A(Night, 0), A(Night, .97));
    B.Box(0, 796, 710, 104, A(Night, .97));
    for (int I = 0; I < 46; ++I)
        B.Box(690 - 3 * I, 0, 3, 900, A(Night, .79 * FMath::Square(1. - I / 46.)));
    B.Fade(690, 0, 910, 900, Dye(0x1c2c3b, .99), Dye(0x091625, .995));
    B.Light({851, 0}, 665, 362, A(Sea, .048));
    B.Box(690, 0, 2, 900, Brass);
    B.Box(696, 0, 1, 900, A(Sun, .34));
    const FString Title = B.S(TEXT("title"));
    B.Text(Run.Text(TEXT("rank")).ToUpper() +
               (Title.IsEmpty() ? FString() : TEXT("    /    ") + Title.ToUpper()),
           54, 56, 19, Sun, false, true, 572, 150);
    B.Text(Run.Text(TEXT("hero")), 51, 111, 48, Ivory, false, true, 574);
    B.Text(TEXT("Level ") + Digits(Run.Number(TEXT("level"))) + TEXT("      /      Power ") +
               Digits(B.N(TEXT("power"))),
           54, 166, 22, Ivory, false, true, 573);
    const bool Sigils = SheetPage == 1 && B.N(TEXT("sigilUnlocked")) > 0;
    if (!Sigils)
    {
        const double CurrentHP = Run.Frame->GetNumberField(TEXT("hp"));
        const double TopHP = Run.Frame->GetNumberField(TEXT("maxHP"));
        const double Points = Run.Frame->GetNumberField(TEXT("xp"));
        const double Goal = Run.Frame->GetNumberField(TEXT("goal"));
        B.Text(TEXT("HP"), 55, 696, 19, Green);
        B.Text(RatioText(CurrentHP, TopHP), 113, 696, 22, Ivory, false, true, 493);
        B.Gauge(55, 719, 563, 10, TopHP > 0 ? CurrentHP / TopHP : 0, Green);
        B.Text(TEXT("XP"), 55, 766, 19, Sea);
        B.Text(RatioText(Points, Goal), 113, 766, 22, Ivory, false, true, 374);
        B.Text(Estimate(B, TEXT("levelEta")), 555, 766, 18, Sea, true, true, 123);
        B.Gauge(55, 791, 563, 9, Goal > 0 ? Points / Goal : 0, Sea);
        const int64 Seconds = int64(B.N(TEXT("time")));
        B.Text(FString::Printf(TEXT("%lldh %02lldm played"), Seconds / 3600, Seconds / 60 % 60), 55, 846, 18,
               Mute, false, false, 225);
        if (B.N(TEXT("xpPerHour"), -1) >= 0)
            B.Text(Digits(B.N(TEXT("xpPerHour"))) + TEXT(" XP / hour"), 296, 846, 18, Sea, false, true, 324);
    }

    const TCHAR *Tabs[] = {TEXT("CHARACTER"), TEXT("EQUIPMENT"), TEXT("JOURNEY"), TEXT("BATTLE LOG")};
    for (int I = 0; I < 4; I++)
    {
        const double X = 826. + I * 213.;
        const bool On = SheetPage == I;
        if (On)
        {
            B.Fade(X - 105, 0, 210, 80, A(Honey, 0), A(Honey, .13));
            B.Line(X - 94, 81, X + 94, 81, Sun, 2);
            B.Gem({X, 81}, 6, 6, Sun);
        }
        B.Text(Tabs[I], X, 46, 18, On ? Sun : Mute, true, true, 185, 100);
    }
    if (SheetPage == 0)
        AttributePage(B, Run);
    else if (SheetPage == 1)
        EquipmentPage(B, Run);
    else if (SheetPage == 2)
        RoutePage(B, Run);
    else
        LogPage(B);
    B.Rule(727, 816, 830);
    B.Text(TEXT("[←  →]  Change page      [W]  Wiki      [!]  Report      [Esc]  Close"), 735, 855, 18, Mute,
           false, true, 604);
    B.Disc({1374, 856}, 4, Green);
    B.Text(TEXT("Play continues"), 1390, 855, 17, Green);
}

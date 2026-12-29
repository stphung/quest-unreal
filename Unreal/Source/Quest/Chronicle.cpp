#include "Meadow.h"
#include "Enamel.h"
#include "Armory.h"
#include "Engine/Texture2D.h"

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
    // Keep the field colors for ordinary drops. The highest rarity
    // uses the same Stormglass as the three fitted relics.
    if (Rarity == TEXT("God"))
        return Dye(0x78f3f3);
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

void EquipmentPage(Board &B, const FQuestSession &Run, const FTexture *Icons)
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
        QuestEnamel::Ribbon(B, 720, Y - 43, 848, 88, Hue, false);
        B.Box(720, Y - 43, 3, 88, A(Hue, Empty ? .23 : .79));
        QuestEnamel::Socket(B, {771, Y}, Hue, !Empty);
        if (Rarity == TEXT("God"))
        {
            // Echo the swept wings on Asprika and Sleipnir outside the
            // portrait so the distinction also reads without color.
            for (double Side : {-1., 1.})
            {
                auto Wing = [&](double X, double Z) { return P(771 + X * Side, Y + Z); };
                for (int Feather = 0; Feather < 2; ++Feather)
                {
                    const P Tip = Wing(41. - 4. * Feather, -23. - 11. * Feather);
                    const P Root = Wing(29. - 6. * Feather, -9. - 10. * Feather);
                    const P Edge = Wing(26. - 7. * Feather, -16. - 9. * Feather);
                    const P Ridge = (Root + Edge) * .5;
                    B.Tri(Root, Ridge, Tip, Brass, Sun, Sun);
                    B.Tri(Ridge, Edge, Tip, Sun, Ivory, Ivory);
                }
            }
            B.Gem({771, Y - 32}, 5., 8., Sun);
            B.Gem({771, Y - 32}, 3., 5., Hue);
        }
        // Rarity lives on the socket. The miniature follows the base item,
        // even when the name includes a prefix or an enchantment.
        const int Column = Empty ? INDEX_NONE : Meadow::Armory::Column(I, Row[2]->AsString());
        if (Icons && Column != INDEX_NONE)
        {
            constexpr double Cell = 1. / Meadow::Armory::Grid;
            const P UV = P(Column, I) * Cell;
            B.Tile(Icons, {771, Y}, I == 0 ? 48. : 52., UV, UV + P(Cell, Cell));
        }
        else
            SlotSign(B, {771, Y}, I, Hue, 18);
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
    QuestEnamel::Prompts(B, ReadyNow ? TEXT("[P]   Prestige") : Estimate(B, TEXT("prestigeEta")), 1463, 698, 19,
           ReadyNow ? Green : Plum, true, 178);
    B.Gauge(736, 724, 811, 10, Required > 0 ? Level / Required : 0, ReadyNow ? Green : Plum);
    const auto &Opens = B.L(TEXT("nextUnlocks"));
    B.Text(FString::Printf(TEXT("Next rank    +%.4f×"), B.N(TEXT("nextPrestigeBonus"))), 735,
           Opens.IsEmpty() ? 772 : 757, 19, Plum, false, true, 254);
    if (!Opens.IsEmpty())
    {
        // A rank can be shared by a whole region, or by several discoveries
        // and zones. The extra gates remain on Journey.
        B.Text(TEXT("Rank thresholds"), 735, 790, 17, Mute, false, false, 244);
        B.Line(978, 751, 978, 799, A(Brass, .73), 1);
        const int Bands = FMath::DivideAndRoundUp(Opens.Num(), 2);
        const double Height = FMath::Min(32., 64. / Bands);
        for (int I = 0; I < Opens.Num(); ++I)
        {
            const double X = 1005 + 280 * (I % 2), Y = 773 + (I / 2 - (Bands - 1) * .5) * Height;
            B.Gem({X, Y}, 4, 5, Sun);
            B.Text(Opens[I]->AsString(), X + 14, Y, 18, Ivory, false, false, 252);
        }
    }
}

// One socket per core in Quest's own order. An empty cage means the Deep
// layer is still locked; the crystal lights on earning the achievement.
void Crystal(Board &B, P At, C Tone, bool Earned, bool Ready)
{
    const C Rim = Earned ? Brass : Dye(0x53616b);
    B.Gem(At, 28, 29, Rim);
    B.Gem(At, 26, 27, Night);
    B.Disc(At, 19, Coal);
    B.Ring(At, 19, Mix(Rim, Night, .29), 1.5);
    if (!Earned)
    {
        B.Arc(At - P(0, 3), 6, Tau * .5, Tau, Mute, 2.8, 12);
        B.Fade(At.X - 9, At.Y - 3, 18, 13, Mute, Mix(Mute, Night, .4));
        B.Disc(At + P(0, 2), 2, Night);
        B.Line(At.X, At.Y + 3, At.X, At.Y + 7, Night, 2.);
        return;
    }
    const double Pulse = Ready ? .72 + .10 * sin(B.Idle * 3.) : .34;
    B.Light(At, 40, 34, A(Tone, Pulse));
    const P Top = At - P(0, 20), Tip = At + P(0, 20), Axis = At - P(2, 3);
    const P L = At - P(12, 2), R = At + P(12, -2);
    const C Gleam = Mix(Tone, Ivory, .74), Center = Mix(Tone, Night, .38);
    B.Tri(Top, Axis, L, Gleam, Tone, Center);
    B.Tri(Top, R, Axis, Tone, Center, Tone);
    B.Tri(Axis, Tip, L, Gleam, Center, Tone);
    B.Tri(Axis, R, Tip, Tone, Mix(Center, Night, .65), Center);
    B.Stroke(L, Top, Gleam, 1.5);
    B.Stroke(Top, Axis, Ivory, 1.3);
    if (Ready)
        B.Star(Top + P(5, 5), 8, Ivory);
}

FString CoreTime(int64 Seconds)
{
    if (Seconds >= 3600)
        return FString::Printf(TEXT("%lldh %02lldm %02llds"), Seconds / 3600, Seconds / 60 % 60, Seconds % 60);
    return FString::Printf(TEXT("%lldm %02llds"), Seconds / 60, Seconds % 60);
}

void DeepPage(Board &B, const FJsonObject &Deep)
{
    const int Available = Deep.GetIntegerField(TEXT("available")), OnDuty = Deep.GetIntegerField(TEXT("onMission")),
              Injured = Deep.GetIntegerField(TEXT("injured")), Active = Deep.GetIntegerField(TEXT("active")),
              Capacity = Deep.GetIntegerField(TEXT("capacity")), CheckIns = Deep.GetIntegerField(TEXT("events")),
              Reports = Deep.GetIntegerField(TEXT("reports"));
    B.Text(Deep.GetStringField(TEXT("guild")), 732, 125, 27, Ivory, false, true, 222);
    B.Text(FString::Printf(TEXT("Frontier   %d    /    Deepest   %d"), Deep.GetIntegerField(TEXT("frontier")),
                           Deep.GetIntegerField(TEXT("deepest"))), 977, 126, 18, Sea, false, true, 274);
    B.Text(Digits(Deep.GetNumberField(TEXT("marks"))) + TEXT(" Warband Marks"), 1268, 126, 18, Sun, false,
           true, 287);

    B.Fade(725, 157, 841, 164, Glass, Dye(0x111c2b));
    B.Box(725, 157, 3, 164, Brass);
    B.Text(TEXT("Roster    ") + RatioText(Available + OnDuty + Injured, Deep.GetIntegerField(TEXT("rosterCapacity"))),
           750, 185, 20, Ivory, false, true, 218);
    B.Text(FString::Printf(TEXT("%d ready"), Available), 1002, 185, 19, Green);
    B.Text(FString::Printf(TEXT("%d deployed"), OnDuty), 1191, 185, 19, Sea);
    B.Text(FString::Printf(TEXT("%d injured"), Injured), 1403, 185, 19, Injured ? Ruby : Mute);
    B.Line(750, 210, 1542, 210, A(Mute, .24), 1);
    B.Text(TEXT("Missions    ") + RatioText(Active, Capacity), 750, 238, 20, Ivory, false, true, 218);
    double Progress = 0;
    const bool Working = Deep.TryGetNumberField(TEXT("missionProgress"), Progress);
    B.Gauge(1004, 234, 357, 9, Progress, Honey);
    B.Text(Working ? Estimate(B, TEXT("missionEta")) : TEXT("Idle"), 1455, 238, 19, Working ? Sun : Mute,
           true, true, 169);
    // Opening The Deep starts at Layers. Waiting reports take precedence
    // over check-ins. The Active tab sorts decisions ahead of other missions.
    const TCHAR *Command = Reports    ? TEXT("[D]   Review mission reports")
                           : CheckIns ? TEXT("[D]   Check in")
                                      : TEXT("[D]   Manage the warband");
    QuestEnamel::Prompts(B, Command, 750, 290, 19, Reports || CheckIns ? Sun : Sea, false, 412);
    B.Text(FString::Printf(TEXT("%d %s    /    %d %s"), CheckIns, CheckIns == 1 ? TEXT("decision") : TEXT("decisions"),
                           Reports, Reports == 1 ? TEXT("report") : TEXT("reports")),
           1190, 290, 18, Reports || CheckIns ? Ivory : Mute, false, false, 351);

    B.Text(TEXT("POWER CORES"), 732, 353, 19, Sun, false, true, 317, 124);
    B.Text(TEXT("Passive prestige"), 1056, 353, 18, Mute, false, false, 249);
    B.Text(TEXT("+") + Digits(Deep.GetNumberField(TEXT("prPerDay"))) + TEXT(" PR / day"), 1455, 353, 20,
           Green, true, true, 185);
    const auto &Cores = Deep.GetArrayField(TEXT("cores"));
    const C Colors[] = {Ruby, Sea, Plum, Honey, Green, Dye(0xf384cb)};
    const double Step = 426. / FMath::Max(1, Cores.Num());
    for (int I = 0; I < Cores.Num(); I++)
    {
        const auto Row = Cores[I]->AsObject();
        const bool Earned = Row->GetBoolField(TEXT("unlocked")), Ready = Row->GetBoolField(TEXT("ready"));
        const C Tone = Colors[I % int(UE_ARRAY_COUNT(Colors))];
        const double Y = 378 + Step * (I + .5);
        const C Band = Earned ? Mix(Glass, Tone, .06) : Dye(0x1d2a39);
        B.Fade(725, Y - Step * .46, 841, Step * .92, Band, Dye(0x101a27));
        Crystal(B, {764, Y}, Tone, Earned, Ready);
        B.Text(Row->GetStringField(TEXT("name")), 811, Y - 11, 22, Earned ? Ivory : Mute, false, true, 233);
        B.Text(FString::Printf(TEXT("+%d PR / day"), Row->GetIntegerField(TEXT("prPerDay"))), 812, Y + 14,
               16, Earned ? Tone : Mute);
        const double Fraction = Row->GetNumberField(TEXT("fill"));
        const C Ink = Ready ? Green : Tone;
        B.Gauge(1058, Y - 4, 302, 9, Fraction, Ink);
        if (Earned && Fraction > 0)
            B.Light({1058 + 302 * Fraction, Y}, 13, 12, A(Ink, .58));
        const FString State = !Earned  ? FString::Printf(TEXT("Locked  /  Layer %d"), Row->GetIntegerField(TEXT("layer")))
                              : Ready ? TEXT("Ready")
                                      : CoreTime(int64(Row->GetNumberField(TEXT("remaining"))));
        B.Text(State, 1460, Y, 18, Ready ? Green : Earned ? Ivory : Mute, true, true, 185);
    }
}

// Up and down turn through the annotations, then the existing record.
// Like Sheet: tabs, these targets change only local presentation state.
bool ObjectivePage(Board &B, const FQuestSession &Run, int32 &Selected, FString &Previous)
{
    const View *Entry = nullptr;
    FString Goal, Status, Step, Why;
    const List *Notes = nullptr;
    if (B.D.TryGetObjectField(TEXT("objective"), Entry))
    {
        (*Entry)->TryGetStringField(TEXT("goal"), Goal);
        (*Entry)->TryGetStringField(TEXT("status"), Status);
        (*Entry)->TryGetStringField(TEXT("step"), Step);
        (*Entry)->TryGetStringField(TEXT("why"), Why);
        (*Entry)->TryGetArrayField(TEXT("notes"), Notes);
    }
    if (Goal.IsEmpty() || Step.IsEmpty() || !Notes || Notes->IsEmpty())
        return false;
    if (Previous != Goal)
    {
        Previous = Goal;
        Selected = 0;
    }
    const int Count = Notes->Num();
    Selected = (Selected % (Count + 1) + Count + 1) % (Count + 1);
    B.Scrolling();
    if (Selected == Count)
        return false;

    B.Text(TEXT("MAIN QUEST"), 737, 126, 18, Sun, false, true, 320, 145);
    B.Gem({1285, 126}, 5, 7, Sun);
    B.Text(Status.ToUpper(), 1422, 126, 18, Sun, true, true, 242, 105);
    B.Text(Goal, 733, 179, 41, Ivory, false, true, 816);
    const FString Zone = Run.Text(TEXT("zone"));
    FString Place = Run.Text(TEXT("place"));
    if (auto Fish = Run.Object(TEXT("fish")))
        Fish->TryGetStringField(TEXT("spot"), Place);
    else if (auto Dungeon = Run.Object(TEXT("dungeon")))
        Dungeon->TryGetStringField(TEXT("name"), Place);
    B.Text(Place == Zone ? Zone : Zone + TEXT("    /    ") + Place, 737, 227, 21, Mute, false, true, 808);

    B.Fade(727, 264, 832, 144, Mix(Glass, Sun, .055), Night);
    B.Box(727, 264, 3, 144, Sun);
    B.Gem({728, 297}, 7, 9, Sun);
    B.Text(Step, 752, 297, 26, Sun, false, true, 780);
    B.Wrap(Why, 753, 339, 20, Ivory, 777, 25);

    B.Text(TEXT("JOURNEY NOTES"), 737, 443, 17, Sun, false, true, 343, 114);
    QuestEnamel::Prompts(B, TEXT("[↑ ↓]   Read notes"), 1430, 443, 18, Mute, true, 236);
    const int First = FMath::Clamp(Selected - 2, 0, FMath::Max(0, Count - 4));
    for (int I = First; I < FMath::Min(First + 4, Count); ++I)
    {
        const auto &Note = (*Notes)[I]->AsObject();
        const double Y = 492 + 43 * (I - First);
        const bool On = Selected == I;
        if (On)
            B.Fade(732, Y - 20, 818, 40, Mix(Glass, Sun, .12), Glass);
        B.Gem({751, Y}, 6, 7, On ? Sun : Brass);
        if (!On)
            B.Gem({751, Y}, 4, 5, Night);
        B.Text(Note->GetStringField(TEXT("label")), 775, Y, 20, On ? Sun : Mute, false, true, 311);
        B.Text(Note->GetStringField(TEXT("value")), 1097, Y, 20, Ivory, false, true, 449);
        B.Touch(732, Y - 20, 818, 40, FString::Printf(TEXT("JourneyNote:%d"), I));
        if (On)
            B.Wrap(Note->GetStringField(TEXT("detail")), 739, 493 + 43 * FMath::Min(Count, 4), 19, Ivory, 800, 24);
    }
    B.Rule(733, 732, 818);
    const FString Position = FString::Printf(TEXT("%d / %d     ·     Journey history"), Selected + 1, Count);
    B.Text(Position, 741, 774, 19, Sun, false, true, 266);
    B.Touch(733, 750, 271, 48, FString::Printf(TEXT("JourneyNote:%d"), Count));
    return true;
}

void RoutePage(Board &B, const FQuestSession &Run, bool HasEntry)
{
    const int Here = Run.Number(TEXT("zoneId"));
    const View *Route = nullptr;
    if (!B.D.TryGetObjectField(TEXT("journey"), Route))
        Route = nullptr; // Replays recorded before Journey carried the gate data.
    const int Visible = Route ? (*Route)->GetIntegerField(TEXT("visible")) : 0;
    const int Access = Route ? (*Route)->GetIntegerField(TEXT("accessible")) : 0;
    const FString Place = Run.Text(TEXT("zone")) + TEXT("    /    ") + Run.Text(TEXT("place"));
    const FString Zone = Visible ? FString::Printf(TEXT("ZONE %02d / %02d     "), Here, Visible)
                                 : FString::Printf(TEXT("ZONE %02d     "), Here);
    B.Text(Zone + Place.ToUpper(), 735, 125, 17, Sun, false, true, 619, 80);
    B.Text(FString::Printf(TEXT("Area %d of %d"), Run.Number(TEXT("subId")), Run.Number(TEXT("subCount"))),
           1404, 125, 17, Mute, false, true, 148);
    const auto &Rows = B.L(TEXT("path"));
    const FString Note = B.S(TEXT("advice"));
    FString Gate;
    if (Route)
        (*Route)->TryGetStringField(TEXT("gate"), Gate);
    const double Height = Note.IsEmpty() ? 59. : 91.;
    B.Fade(726, 152, 838, Height, Mix(Glass, Sun, .065), Glass);
    B.Box(726, 152, 3, Height, Sun);
    B.Text(TEXT("Journey history"), 750, 181, 25, Ivory, false, true, 310);
    if (HasEntry)
    {
        B.Text(TEXT("Main quest"), 1106, 181, 19, Sun, false, true, 157);
        B.Touch(1088, 159, 179, 44, TEXT("JourneyNote:0"));
        QuestEnamel::Prompts(B, TEXT("[↑ ↓]   Read notes"), 1428, 181, 18, Mute, true, 238);
    }
    B.Text(Note, 750, 218, 18, Ivory, false, false, 785);

    double Top = 152 + Height + 31;
    if (Route && Visible)
    {
        const int Cleared = (*Route)->GetIntegerField(TEXT("completed"));
        const FString Era = (*Route)->GetStringField(TEXT("era"));
        const C Trail = Era == TEXT("Loom") ? Plum : Era == TEXT("Fracture") ? Sea : Green;
        B.Text(TEXT("Zones cleared    ") + RatioText(Cleared, Visible), 736, Top, 20, Ivory, false, true, 328);
        const FString Lock = Gate.IsEmpty() ? FString::Printf(TEXT("Furthest unlock    Z%d"), Access)
                                            : TEXT("Account   /   ") + Gate;
        B.Text(Lock, 1259, Top, 19, Gate.IsEmpty() ? Trail : Sun, true, true, 546);
        // As in the original gauge, only zones with every boss defeated
        // contribute to the fill. Unlocked or visited zones do not.
        B.Gauge(736, Top + 23, 811, 10, double(Cleared) / Visible, Trail);
        for (int I = 1; I < Visible; ++I)
            B.Box(735 + I * 811. / Visible, Top + 23, 2, 10, A(Night, .83));
        Top += 65;
        FString Description;
        if ((*Route)->TryGetStringField(TEXT("description"), Description) && !Description.IsEmpty())
            Top = B.Wrap(Description, 736, Top, 18, Mute, 808, 23) + 18;
    }
    const bool Alongside = Rows.Num() < 7;
    const double Dy = FMath::Min(51., ((Alongside ? 548. : 686.) - Top) / FMath::Max(Rows.Num() - 1, 1));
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
        const double Y = FMath::Min(579., Top + (Rows.Num() - 1) * Dy + 37);
        B.Rule(735, Y, 809);
        const bool Boss = Run.Flag(TEXT("boss"));
        const int Target = Run.Number(TEXT("target")), Done = Boss ? Target : Run.Number(TEXT("kills"));
        const FString Progress = Run.Text(TEXT("guardian"));
        B.Text(TEXT("AREA PROGRESS"), 735, Y + 38, 16, Sun, false, true, 308, 98);
        B.Text(Progress, 735, Y + 79, 25, Ivory, false, true, 522);
        B.Text(RatioText(Done, Target) + TEXT("   defeated"), 1308, Y + 79, 18, Sea, false, true, 229);
        B.Gauge(735, Y + 108, 809, 7, Target > 0 ? double(Done) / Target : 0, Sea);
        FString Lore;
        if (Route && Y <= 463 && (*Route)->TryGetStringField(TEXT("region"), Lore))
        {
            B.Text(Run.Text(TEXT("zone")).ToUpper(), 735, Y + 155, 16, Sun, false, true, 808, 96);
            B.Wrap(Lore, 735, Y + 191, 18, Mute, 808, 22);
        }
    }
    const TCHAR *Names[] = {TEXT("ACHIEVEMENTS"), TEXT("DUNGEONS"), TEXT("CHALLENGE WINS")};
    const TCHAR *Fields[] = {TEXT("unlocked"), TEXT("dungeons"), TEXT("wins")};
    for (int I = 0; I < 3; I++)
    {
        const double Y = 720 + I * 32;
        B.Text(Names[I], 735, Y, 15, Mute, false, true, 185, 65);
        B.Text(Digits(B.N(Fields[I])), 958, Y, 18, Ivory, true, true, 83);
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
        // The terminal prefixes entries with an emoji, and catches with two.
        // Preserve names in non-Latin scripts following those marks.
        auto Marked = [&Message] {
            const TCHAR First = Message.IsEmpty() ? 0 : Message[0];
            return (First >= 0x2300 && First < 0x2e80) || (First >= 0xd83c && First <= 0xd83e);
        };
        int32 Space;
        while (Marked() && Message.FindChar(TEXT(' '), Space) && Space <= 4)
            Message.RightChopInline(Space + 1);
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
    QuestEnamel::Page(B, 690, 81, 816);
    const FString Title = B.S(TEXT("title"));
    B.Text(Run.Text(TEXT("rank")).ToUpper() +
               (Title.IsEmpty() ? FString() : TEXT("    /    ") + Title.ToUpper()),
           54, 56, 19, Sun, false, true, 572, 150);
    B.Text(Run.Text(TEXT("hero")), 51, 111, 48, Ivory, false, true, 574);
    FString Heading = TEXT("Level ") + Digits(Run.Number(TEXT("level")));
    // Power is transient and computed on the first combat tick after loading.
    if (B.N(TEXT("power")) > 0)
        Heading += TEXT("      /      Power ") + Digits(B.N(TEXT("power")));
    B.Text(Heading, 54, 166, 22, Ivory, false, true, 573);
    const bool Sigils = SheetPage == 1 && B.N(TEXT("sigilUnlocked")) > 0;
    if (!Sigils)
    {
        const double CurrentHP = Run.Frame->GetNumberField(TEXT("hp"));
        const double TopHP = Run.Frame->GetNumberField(TEXT("maxHP"));
        const double Points = Run.Frame->GetNumberField(TEXT("xp"));
        const double Goal = Run.Frame->GetNumberField(TEXT("goal"));
        B.Text(TEXT("HP"), 55, 696, 19, Green);
        B.Text(RatioText(CurrentHP, TopHP), 113, 696, 22, Ivory, false, true, 493);
        QuestEnamel::Meter(B, 55, 719, 563, 10, TopHP > 0 ? CurrentHP / TopHP : 0, Green, true);
        B.Text(TEXT("XP"), 55, 766, 19, Sea);
        B.Text(RatioText(Points, Goal), 113, 766, 22, Ivory, false, true, 374);
        B.Text(Estimate(B, TEXT("levelEta")), 555, 766, 18, Sea, true, true, 123);
        QuestEnamel::Meter(B, 55, 791, 563, 9, Goal > 0 ? Points / Goal : 0, Sea, true);
        const int64 Seconds = int64(B.N(TEXT("time")));
        B.Text(FString::Printf(TEXT("%lldh %02lldm played"), Seconds / 3600, Seconds / 60 % 60), 55, 846, 18,
               Mute, false, false, 225);
        if (B.N(TEXT("xpPerHour"), -1) >= 0)
            B.Text(Digits(B.N(TEXT("xpPerHour"))) + TEXT(" XP / hour"), 296, 846, 18, Sea, false, true, 324);
    }

    const View *Deep = nullptr;
    const int Pages = Book->TryGetObjectField(TEXT("deep"), Deep) ? 5 : 4;
    const int Page = FMath::Clamp(SheetPage, 0, Pages - 1);
    const TCHAR *Tabs[] = {TEXT("CHARACTER"), TEXT("EQUIPMENT"), TEXT("JOURNEY"), TEXT("BATTLE LOG"), TEXT("THE DEEP")};
    const double Pitch = 852. / Pages;
    for (int I = 0; I < Pages; I++)
    {
        const double X = 719.5 + (I + .5) * Pitch;
        const bool On = Page == I;
        if (On)
            QuestEnamel::Tab(B, X, Pitch);
        B.Touch(X - Pitch * .5 + 6, 0, Pitch - 12, 81, FString::Printf(TEXT("Sheet:%d"), I));
        B.Text(Tabs[I], X, 46, 18, On ? Sun : Mute, true, true, Pitch - 20, 100);
    }
    if (Page == 0)
        AttributePage(B, Run);
    else if (Page == 1)
    {
        if (!EquipmentIcons)
            EquipmentIcons = LoadObject<UTexture2D>(nullptr, TEXT("/Game/T_Armory.T_Armory"));
        EquipmentPage(B, Run, EquipmentIcons ? EquipmentIcons->GetResource() : nullptr);
    }
    else if (Page == 2)
    {
        const bool MainQuest = ObjectivePage(B, Run, JourneyNote, JourneyGoal);
        if (!MainQuest)
            RoutePage(B, Run, Book->HasTypedField<EJson::Object>(TEXT("objective")));
        const double ReplayY = 774;
        // The scenes of past moments can be seen again from here.
        if (!PastScenes().IsEmpty())
            QuestEnamel::Prompts(B, TEXT("[V]   Watch again"), CanWatchDeparture() ? 1131 : 1438, ReplayY, 19, Sun, true, 230);
        if (CanWatchDeparture())
        {
            if (!DepartureInstalled())
                B.Text(TEXT("Departure   /   Film not installed"), 1400, ReplayY, 17, Mute, true, true, 320);
            else if (FPlatformTime::Seconds() < DepartureErrorUntil)
                B.Text(TEXT("Could not play Departure"), 1400, ReplayY, 17, Mute, true, true, 320);
            else
                QuestEnamel::Prompts(B, TEXT("[F]   Watch Departure"), 1406, ReplayY, 19, Sun, true, 270);
        }
    }
    else if (Page == 4 && Deep)
        DeepPage(B, **Deep);
    else
        LogPage(B);
    B.Rule(727, 816, 830);
    QuestEnamel::Prompts(B, TEXT("[←  →]  Change page      [W]  Wiki      [!]  Report      [Esc]  Close"), 735, 855, 18, Mute,
           false, 604);
    B.Disc({1374, 856}, 4, Green);
    B.Text(TEXT("Play continues"), 1390, 855, 17, Green);
    DrawReels(B);
}

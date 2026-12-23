#include "Challenges.h"

namespace Trials
{
namespace
{
void Tome(Board &B, P Q, double R, C Ink, bool Active)
{
    auto At = [&](double X, double Y) { return Q + P(X, Y) * R; };
    B.Light(Q, 2.04 * R, 1.58 * R, A(Ink, Active ? .26 : .07));
    for (int S : {-1, 1})
    {
        B.Quad(At(0, -.53), At(1.17 * S, -.76), At(1.17 * S, .57), At(0, .8), Dye(0x83492b));
        B.Quad(At(0, -.5), At(1.1 * S, -.67), At(1.1 * S, .48), At(0, .68), Active ? Sun : Brass);
        B.Tri(At(0, -.56), At(.94 * S, -.84), At(.99 * S, .315), Mix(Ink, Ivory, .68), Ivory, Ink);
        B.Tri(At(0, -.56), At(.99 * S, .315), At(0, .585), Mix(Ink, Ivory, .68), Ink, Brass);
        for (int J = 0; J < 3; J++)
            B.Stroke(At(.18 * S, -.28 + .23 * J), At(.8 * S, -.47 + .23 * J), Dye(0x633527), R * .065);
    }
    B.Stroke(At(0, -.5), At(0, .65), Night, R * .09);
    B.Gem(At(0, .4), R * .218, R * .32, Active ? Sea : Ruby);
}

FString HeroText(const View &H)
{
    bool Bad = false;
    if (H->TryGetBoolField(TEXT("damaged"), Bad) && Bad)
        return TEXT("Save unreadable");
    FString Rank = FString::Printf(TEXT("Level %d"), H->GetIntegerField(TEXT("level")));
    if (int R = H->GetIntegerField(TEXT("rank")))
        Rank += FString::Printf(TEXT("   ·   Prestige %d"), R);
    if (int Asc = H->GetIntegerField(TEXT("ascension")))
        Rank += FString::Printf(TEXT("   ·   Ascension %d"), Asc);
    return Rank;
}
} // namespace

void Board::Accounts()
{
    const bool Copy = B(TEXT("import")), Confirm = B(TEXT("confirm")), Enabled = B(TEXT("enabled"));
    const auto &Rows = L(TEXT("rows"));
    int Selected = N(TEXT("cursor"));
    const auto &Details = D.GetObjectField(TEXT("details"));
    const auto &Heroes = Details->GetArrayField(TEXT("heroes"));
    const auto &Shared = Details->GetArrayField(TEXT("shared"));
    const auto &Warnings = Details->GetArrayField(TEXT("warnings"));
    const bool SharedOnly = Copy && Enabled && Heroes.IsEmpty() && !Shared.IsEmpty();
    const C Ink = Confirm ? Sun : Sea;
    Fade(0, 0, 1600, 900, A(Dye(0x050d19), .90), A(Dye(0x0b0d1a), .981));
    Light({1352, 255}, 795, 768, Dye(0x1c4659, .42));
    Light({237, 682}, 738, 469, A(Brass, .082));
    Tome(*this, {111, 84}, 31, Sun, true);
    Text(TEXT("QUEST    /    ACCOUNTS"), 184, 56, 16, Sun, false, true, 927, 155);
    Text(TEXT("Your heroes"), 181, 101, 38, Ivory);
    Text(TEXT("ACT I"), 1444, 89, 19, Sun, true, true, 175, 148);
    Rule(75, 157, 1450);
    const int Start = FMath::Min(FMath::Max(0, Selected - 2), FMath::Max(0, Rows.Num() - 5));
    for (int I = Start; I < FMath::Min(Rows.Num(), Start + 5); I++)
    {
        const View Entry = Rows[I]->AsObject();
        const double Y = 244 + (I - Start) * 111.;
        const bool Here = Entry->GetBoolField(TEXT("current")), FocusRow = I == Selected;
        C Edge = FocusRow ? Sun : Here ? Sea : Mute;
        Fade(86, Y - 44, 526, 89, FocusRow ? Dye(0x463930) : Dye(0x192637),
             FocusRow ? Dye(0x2b1c20) : Dye(0x101522));
        if (FocusRow)
            Focus({349, Y}, 532, 95, Sun);
        Tome(*this, {138, Y}, 20, Edge, FocusRow);
        Text(Entry->GetStringField(TEXT("name")), 188, Y - 13, 22, Edge, false, true, 397);
        const int Count = Entry->GetIntegerField(TEXT("count"));
        FString Detail;
        if (I == 0)
            Detail = TEXT("From terminal Quest");
        else if (FocusRow && !Enabled)
            Detail = TEXT("Protected");
        else if (Count == 0)
            Detail = TEXT("No heroes listed");
        else
            Detail = FString::Printf(TEXT("%d %s"), Count, Count == 1 ? TEXT("hero") : TEXT("heroes"));
        if (Here)
            Detail += TEXT("    •    Current account");
        Text(Detail, 188, Y + 19, 17, Here ? Sea : Mute, false, false, 394);
    }
    if (Rows.Num() > 5)
        Text(FString::Printf(TEXT("%d of %d"), Selected + 1, Rows.Num()), 343, 762, 17, Mute, true);

    Fade(663, 205, 841, 550, Dye(0x1b3141), Dye(0x091020));
    Frame(663, 205, 841, 550, Confirm ? Sun : Brass);
    const double X = 707, W = 755;
    Text(Confirm ? TEXT("Create a separate copy?")
         : Copy  ? TEXT("Import a CLI save")
                 : Rows[Selected]->AsObject()->GetStringField(TEXT("name")),
         X, 256, 30, Ivory, false, true, W);
    if (Copy)
    {
        const FString Source = S(TEXT("source"));
        Text(Source.Len() > 91 ? TEXT("…") + Source.Right(90) : Source, X, 295, 17, Mute, false, false, W);
    }
    else
    {
        Text(Enabled ? TEXT("Choose this account to open its hero roster.")
                     : TEXT("Saving is paused to protect this account."),
             X, 295, 19, Mute, false, false, W);
    }
    Rule(X, 326, W);
    if (!Heroes.IsEmpty())
    {
        const bool HasAliases = Copy && Heroes.ContainsByPredicate(
            [](const auto &Hero) { return Hero->AsObject()->HasField(TEXT("sourceName")); });
        if (HasAliases)
            Text(TEXT("Reserved hero names get a number only in this copy."), X, 342, 16, Ink, false, true, W);
        for (int I = 0; I < Heroes.Num() && I < 3; I++)
        {
            const auto Hero = Heroes[I]->AsObject();
            double Y = HasAliases ? 379. + I * 47 : 365. + I * 53;
            Light({X + 7, Y}, 20, 24, A(Ink, .17));
            Gem({X + 8, Y}, 6, 10, Ink);
            FString Previous;
            const bool Renamed = Copy && Hero->TryGetStringField(TEXT("sourceName"), Previous);
            Text(Hero->GetStringField(TEXT("name")), X + 35, Renamed ? Y - 10 : Y, 22, Sun, false, true, 243);
            if (Renamed)
                Text(TEXT("In CLI  /  ") + Previous, X + 35, Y + 12, 15, Mute, false, false, 243);
            Text(HeroText(Hero), X + 302, Y, 19, Ivory, false, true, 317);
            int64 Minutes = int64(Hero->GetNumberField(TEXT("time")) / 60.);
            Text(FString::Printf(TEXT("%lldh %02lldm"), static_cast<long long>(Minutes / 60),
                                 static_cast<long long>(Minutes % 60)),
                 X + 686, Y, 18, Mute, true, false, 135);
        }
    }
    else if (SharedOnly)
    {
        Tome(*this, {760, 410}, 37, Ink, false);
        Text(TEXT("Shared progress only"), X + 130, 378, 26, Sun);
        Wrap(TEXT("There are no heroes in this folder. Create a hero after importing to continue with these unlocks."),
             X + 130, 425, 20, Ivory, W - 155, 29);
    }
    else if (!Copy && Enabled)
        Text(TEXT("No heroes yet"), X, 385, 22, Mute);
    else if (!Copy)
    {
        Tome(*this, {760, 435}, 37, Ruby, false);
        Text(TEXT("Account protected"), X + 130, 408, 26, Sun);
        Wrap(TEXT("Choose a different account or press R to refresh after restoring these files."),
             X + 130, 453, 20, Ivory, W - 155, 29);
    }

    if (Copy && Enabled)
    {
        Text(TEXT("SHARED PROGRESS"), X, 507, 14, Ink, false, true, W, 123);
        TArray<FString> Files;
        for (auto &Item : Shared)
            Files.Add(Item->AsString());
        const List *Missing = nullptr;
        TArray<FString> Absent;
        if (Details->TryGetArrayField(TEXT("missing"), Missing))
            for (const auto &Item : *Missing)
                Absent.Add(Item->AsString());
        Text(Files.IsEmpty() ? TEXT("No shared files found beside the hero save.")
                             : FString::Join(Files, TEXT("   •   ")),
             X, Absent.IsEmpty() ? 548 : 535, 19, Ivory, false, true, W);
        if (!Absent.IsEmpty())
            Text(TEXT("Will start fresh     /     ") + FString::Join(Absent, TEXT("   •   ")), X, 565, 18,
                 Sun, false, true, W);
    }
    else if (Copy)
    {
        Text(TEXT("Choose a Quest folder or character file."), X, 389, 23, Sun, false, true, W);
        Wrap(TEXT("Choose the folder to bring over every hero. A single hero also brings the shared progress "
                  "stored alongside the save."),
             X, 444, 21, Ivory, W, 32);
    }
    Rule(X, 588, W);
    const FString Warning = S(TEXT("warning"));
    if (!Warning.IsEmpty())
        Wrap(Warning, X, 631, 21, Ruby, W, 30);
    else if (Copy)
    {
        if (!Warnings.IsEmpty())
        {
            // Older review recordings have no page fields. They start
            // at the same account-wide warning as a fresh inspection.
            const int Count = Warnings.Num();
            const int First = FMath::Clamp(int(N(TEXT("firstWarning"))), 0, Count - 1);
            const int Limit = FMath::Clamp(int(N(TEXT("warningLimit"), 2)), 1, 2);
            const int End = FMath::Min(Count, First + Limit);
            double Y = 610;
            for (int I = First; I < End; ++I)
                Y = Wrap(Warnings[I]->AsString(), X, Y, 18, Ruby, W, 22) + 3;
            if (Count > Limit)
            {
                const FString Range = End == First + 1 ? FString::FromInt(End)
                                      : FString::Printf(TEXT("%d–%d"), First + 1, End);
                Text(FString::Printf(TEXT("Left / Right     •     Warnings %s of %d"), *Range, Count),
                     X, FMath::Max(Y, 690.), 18, Sun, false, true, W);
            }
        }
        else
            Text(Confirm && !SharedOnly ? TEXT("Choose a hero after copying to apply offline progress.")
                         : TEXT("Each import creates a separate account."),
                 X, 635, 20, Ink, false, true, W);
        Text(TEXT("Your CLI files and existing heroes stay untouched."), X, 730, 19, Ivory, false, false, W);
    }
    else
    {
        Wrap(TEXT("Hero slots and shared unlocks belong to this account. Use Tab on the roster to switch "
                  "accounts whenever you like."),
             X, 634, 21, Mute, W, 31);
    }
    Rule(75, 787, 1450);
    if (Confirm)
        Keys({{TEXT("Enter"), TEXT("Create copy")}, {TEXT("Esc"), TEXT("Go back")}});
    else
    {
        TArray<TPair<FString, FString>> Items = {{TEXT("Up/Down"), TEXT("Select")},
                                                 {TEXT("Enter"), Copy ? TEXT("Review") : TEXT("Open")}};
#if WITH_EDITOR
        if (Copy)
        {
            Items.Add({TEXT("O"), TEXT("Folder")});
            Items.Add({TEXT("F"), TEXT("File")});
        }
#endif
        Items.Add({TEXT("R"), TEXT("Refresh")});
        Items.Add({TEXT("Esc"), TEXT("Back")});
        Keys(Items, Enabled ? TArray<FString>{} : TArray<FString>{TEXT("Enter")});
    }
}
} // namespace Trials

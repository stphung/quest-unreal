#include "Enamel.h"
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
    if (const double R = H->GetNumberField(TEXT("rank")))
        Rank += FString::Printf(TEXT("   ·   Prestige %.0f"), R);
    if (int Asc = H->GetIntegerField(TEXT("ascension")))
        Rank += FString::Printf(TEXT("   ·   Ascension %d"), Asc);
    return Rank;
}

// Keep labels compact enough for the roster and account picker. The
// detail page still shows rank, ascension and play time for every hero.
FString RosterNames(const View &Entry, const Board &B, double Width)
{
    const List *Heroes = nullptr;
    if (!Entry->TryGetArrayField(TEXT("heroes"), Heroes))
        return FString();
    TArray<FString> Names;
    for (const auto &Item : *Heroes)
    {
        const View Hero = Item->AsObject();
        bool Damaged = false;
        if (Hero->TryGetBoolField(TEXT("damaged"), Damaged) && Damaged)
            Names.Add(TEXT("Unreadable save"));
        else
            Names.Add(FString::Printf(TEXT("%s   Lv. %d"), *Hero->GetStringField(TEXT("name")),
                                       Hero->GetIntegerField(TEXT("level"))));
    }
    const FString Line = FString::Join(Names, TEXT("    •    "));
    if (Names.Num() > 1 && B.TextWidth(Line, 16, true) > Width)
        return Names[0] + FString::Printf(TEXT("    +%d more"), Names.Num() - 1);
    return Line;
}
} // namespace

void Board::OtherAccounts()
{
    const auto &Others = L(TEXT("otherAccounts"));
    if (Others.IsEmpty())
        return;
    // Leave the whole silhouette visible, even for a crested helm.
    const double H = 62 + Others.Num() * 38;
    Fade(65, 35, 680, H, Dye(0x101e2e, .97), Dye(0x07101c, .92));
    Frame(65, 35, 680, H, Brass);
    Text(TEXT("OTHER ACCOUNTS"), 93, 60, 16, Sun, false, true, 303, 130);
    const int More = N(TEXT("moreAccounts"));
    Text(More ? FString::Printf(TEXT("View all   (+%d more)"), More) : TEXT("Switch accounts"),
         506, 60, 17, Ivory, false, true, 212);
    Rule(93, 81, 625);
    Touch(65, 35, 680, H, TEXT("Tab"));
    for (int I = 0; I < Others.Num(); ++I)
    {
        const auto Entry = Others[I]->AsObject();
        const bool Local = Entry->GetBoolField(TEXT("local"));
        const double Y = 105 + I * 38;
        Tome(*this, {107, Y}, 13, Local ? Sea : Sun, false);
        const FString Names = RosterNames(Entry, *this, 275);
        Text(Entry->GetBoolField(TEXT("unavailable")) ? TEXT("Check this account")
             : Names.IsEmpty() ? TEXT("No heroes yet") : Names,
             138, Y, 21, Ivory, false, true, 275);
        const bool Shortcut = Local && S(TEXT("page")) == TEXT("heroes");
        Text(Shortcut ? TEXT("Local heroes") : Entry->GetStringField(TEXT("name")),
             431, Y, 16, Local ? Sea : Mute, false, true, 286);
        if (Shortcut)
            Touch(80, Y - 18, 650, 36, TEXT("Text:l"));
    }
}

void Board::Accounts()
{
    const bool Copy = B(TEXT("import")), Confirm = B(TEXT("confirm")), Enabled = B(TEXT("enabled"));
    const bool Created = B(TEXT("copyReady")), Duplicate = B(TEXT("duplicate"));
    const auto &Rows = L(TEXT("rows"));
    int Selected = N(TEXT("cursor"));
    const auto &Details = D.GetObjectField(TEXT("details"));
    const auto &Heroes = Details->GetArrayField(TEXT("heroes"));
    const auto &Shared = Details->GetArrayField(TEXT("shared"));
    const auto &Warnings = Details->GetArrayField(TEXT("warnings"));
    const bool SharedOnly = Copy && Enabled && Heroes.IsEmpty() && !Shared.IsEmpty();
    const C Ink = Confirm ? Sun : Sea;
    FString Current = S(TEXT("currentAccount"));
    FString Keep = TEXT("Stay here");
    const View *Existing = nullptr;
    FString Match;
    if (Duplicate && D.TryGetObjectField(TEXT("existingHero"), Existing))
        Match = FString::Printf(TEXT("%s   Lv. %d"), *(*Existing)->GetStringField(TEXT("name")),
                                (*Existing)->GetIntegerField(TEXT("level")));
    for (const auto &Row : Rows)
    {
        const auto Entry = Row->AsObject();
        if (Entry->GetBoolField(TEXT("current")))
        {
            const FString Names = RosterNames(Entry, *this, 755);
            if (Names.IsEmpty() && Entry->HasField(TEXT("heroes")))
            {
                bool Protected = false;
                Entry->TryGetBoolField(TEXT("protected"), Protected);
                Current = Protected ? TEXT("Account protected") : TEXT("No heroes yet");
            }
            else if (!Names.IsEmpty())
            {
                Current = Names;
                const auto &Originals = Entry->GetArrayField(TEXT("heroes"));
                if (Originals.Num() == 1 && !Originals[0]->AsObject()->GetBoolField(TEXT("damaged")))
                    Keep = TEXT("Stay with ") + Originals[0]->AsObject()->GetStringField(TEXT("name"));
            }
            break;
        }
    }
    Fade(0, 0, 1600, 900, A(Dye(0x050d19), .90), A(Dye(0x0b0d1a), .981));
    Light({1352, 255}, 795, 768, Dye(0x1c4659, .42));
    Light({237, 682}, 738, 469, A(Brass, .082));
    Tome(*this, {111, 84}, 31, Sun, true);
    Text(TEXT("QUEST    /    ACCOUNTS"), 184, 56, 16, Sun, false, true, 927, 155);
    Text(TEXT("Your heroes"), 181, 101, 38, Ivory);
    Text(TEXT("ACT I"), 1444, 89, 19, Sun, true, true, 175, 148);
    Rule(75, 157, 1450);
    Scrolling();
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
        if (!Confirm)
            Pick(TEXT("accounts"), I, 0, 86, Y - 44, 526, 89);
        Tome(*this, {138, Y}, 20, Edge, FocusRow);
        bool NewRow = false, Matching = false, Protected = false;
        Entry->TryGetBoolField(TEXT("new"), NewRow);
        Entry->TryGetBoolField(TEXT("matching"), Matching);
        Entry->TryGetBoolField(TEXT("protected"), Protected);
        const FString Label = Entry->GetStringField(TEXT("name"));
        const FString Tag = Here ? TEXT("CURRENT") : NewRow ? TEXT("NEW") : Matching ? TEXT("MATCH") : TEXT("");
        const FString Names = RosterNames(Entry, *this, Tag.IsEmpty() ? 403 : 303);
        const bool ShowNames = !Names.IsEmpty();
        Text(ShowNames ? Names : Label, 185, Y - 14, 22, FocusRow ? Sun : Ivory, false, true,
             Tag.IsEmpty() ? 403 : 303);
        if (!Tag.IsEmpty())
        {
            const C Badge = Matching ? Sun : Sea;
            Fade(504, Y - 28, 88, 28, A(Badge, .18), A(Badge, .055));
            Text(Tag, 548, Y - 14, 14, Badge, true, true, 81, 50);
        }
        FString Detail;
        if (I == 0)
            Detail = TEXT("Create a separate account");
        else if (Protected || (FocusRow && !Enabled))
            Detail = TEXT("Account protected");
        else if (ShowNames)
            Detail = Label;
        else if (const int Count = Entry->GetIntegerField(TEXT("count")); Count > 0)
            Detail = FString::Printf(TEXT("%d %s"), Count, Count == 1 ? TEXT("hero") : TEXT("heroes"));
        else
            Detail = TEXT("No heroes yet");
        Text(Detail, 185, Y + 18, 17, Here ? Sea : Mute, false, false, 403);
    }
    if (Rows.Num() > 5)
        Text(FString::Printf(TEXT("%d of %d"), Selected + 1, Rows.Num()), 343, 762, 17, Mute, true);

    Fade(663, 205, 841, 550, Dye(0x1b3141), Dye(0x091020));
    Frame(663, 205, 841, 550, Confirm ? Sun : Brass);
    const double X = 707, W = 755;
    Text(Created && Enabled ? TEXT("Your copy is ready")
         : Confirm && Duplicate ? TEXT("Create another copy?")
         : Confirm ? TEXT("Create a separate copy?")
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
        Text(!Enabled ? TEXT("Saving is paused to protect this account.")
             : Created ? Rows[Selected]->AsObject()->GetStringField(TEXT("name"))
             : Rows[Selected]->AsObject()->GetBoolField(TEXT("current")) ? TEXT("This is your current account.")
             : TEXT("Open this roster to choose a hero."),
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
        Text(Created ? TEXT("Shared progress copied. Create a hero when you’re ready.") : TEXT("No heroes yet"),
             X, 385, 22, Mute, false, true, W);
    else if (!Copy)
    {
        Tome(*this, {760, 435}, 37, Ruby, false);
        Text(TEXT("Account protected"), X + 130, 408, 26, Sun);
        Wrap(TEXT("Choose a different account or refresh after restoring these files."),
             X + 130, 453, 20, Ivory, W - 155, 29);
    }

    const FString Warning = S(TEXT("warning"));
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
            Text(TEXT("Fresh in this copy     /     ") + FString::Join(Absent, TEXT("   •   ")), X, 565, 18,
                 Sun, false, true, W);
    }
    else if (Copy)
    {
        // A folder can already be selected and waiting for a writer.
        // Lead with the current status instead of asking for another one.
        Wrap(Warning.IsEmpty() ? TEXT("Choose your Quest folder.") : Warning, X, 389, 23, Sun, W, 34);
    }
    Rule(X, 588, W);
    if (Copy && !Enabled)
        Wrap(TEXT("Quest usually keeps your heroes and shared progress in the .quest folder inside your home folder."),
             X, 631, 21, Ivory, W, 30);
    else if (!Warning.IsEmpty())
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
                QuestEnamel::Prompts(*this, FString::Printf(TEXT("[←  →]  Warnings %s of %d"), *Range, Count),
                                     X, FMath::Max(Y, 690.), 18, Sun, false, W);
            }
        }
        else
            Text(Duplicate ? Match + TEXT("    •    Existing progress stays intact.")
                 : Confirm && !SharedOnly ? TEXT("Offline progress applies when you play the copied hero.")
                 : TEXT("This creates a separate roster. Your current heroes stay saved."),
                 X, 635, 20, Ink, false, true, W);
        if (Duplicate && !Confirm)
            QuestEnamel::Prompts(*this, TEXT("[E]   View existing progress"), X, 725, 18, Sun, false, W);
        else
            Text(Duplicate ? TEXT("You can still create a separate copy from this CLI save.")
                           : TEXT("Your CLI files stay untouched. You choose when to switch."),
                 X, 730, 19, Duplicate ? Sun : Ivory, false, Duplicate, W);
    }
    else if (Created && Enabled)
    {
        Text(TEXT("CURRENT ACCOUNT     /     ") + S(TEXT("currentAccount")).ToUpper(),
             X, 620, 15, Sea, false, true, W, 100);
        Text(Current, X, 657, 25, Ivory, false, true, W);
        Text(TEXT("You can also stay on this roster and open the copy later."),
             X, 708, 20, Mute, false, false, W);
    }
    else
    {
        Wrap(TEXT("Hero slots and shared unlocks belong to this account. Open your accounts from the "
                  "roster to switch whenever you like."),
             X, 634, 21, Mute, W, 31);
    }
    Rule(75, 787, 1450);
    if (Confirm && Duplicate)
        Keys({{TEXT("Enter"), TEXT("View existing")}, {TEXT("C"), TEXT("Create another")},
              {TEXT("Esc"), TEXT("Go back")}});
    else if (Confirm)
        Keys({{TEXT("Enter"), TEXT("Create copy")}, {TEXT("Esc"), TEXT("Go back")}});
    else if (Created && Enabled && Warning.IsEmpty())
        Keys({{TEXT("Enter"), TEXT("Open copy")}, {TEXT("Esc"), Keep}, {TEXT("Up/Down"), TEXT("Select")}});
    else
    {
        TArray<TPair<FString, FString>> Items = {{TEXT("Up/Down"), TEXT("Select")},
                                                 {TEXT("Enter"), Copy ? TEXT("Review") : TEXT("Open")}};
        if (Copy)
        {
            Items.Add({TEXT("O"), TEXT("Folder")});
#if WITH_EDITOR
            Items.Add({TEXT("F"), TEXT("File")});
#endif
        }
        if (!Copy)
        {
            Items.Add({TEXT("I"), TEXT("Import")});
            Items.Add({TEXT("L"), TEXT("Local heroes")});
        }
        Items.Add({TEXT("R"), TEXT("Refresh")});
        Items.Add({TEXT("Esc"), TEXT("Back")});
        Keys(Items, Enabled ? TArray<FString>{} : TArray<FString>{TEXT("Enter")});
    }
}
} // namespace Trials

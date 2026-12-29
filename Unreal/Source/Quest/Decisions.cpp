#include "Challenges.h"

namespace Trials
{
namespace
{
// Engraved seals distinguish account milestones from one-off decisions.
// All ranks, costs, rewards and even the Leviathan gauge come from Quest.
void Seal(Board &B, const FString &Mode, P Q, double R, C Color)
{
    const double T = B.Now;
    auto At = [&](double X, double Y) { return Q + P(X, Y) * R; };
    auto Rule = [&](double X, double Y, double U, double V, C Ink, double W = .07) {
        B.Stroke(At(X, Y), At(U, V), Ink, W * R);
    };
    B.Medal(Q, R, Color);
    if (Mode == TEXT("OfflineWelcome"))
    {
        B.Disc(Q, .62 * R, Night);
        for (int I = 0; I < 12; ++I)
        {
            const P D = Ray(Tau * I / 12);
            B.Stroke(Q + D * R * .51, Q + D * R * .61, I % 3 == 0 ? Sun : Brass, .04 * R);
        }
        B.Stroke(Q, Q + Ray(2.6 + .02 * T) * R * .32, Sun, .085 * R);
        B.Stroke(Q, Q + Ray(-1.5 + .23 * T) * R * .46, Ivory, .064 * R);
        B.Gem(Q, R * .1, R * .1, Sun);
    }
    else if (Mode == TEXT("HavenDiscovery"))
    {
        for (int I : {-1, 0, 1})
        {
            const double DX = I * .374, DY = I == 0 ? -.18 : .06;
            Rule(DX, -.28 + DY, DX, .36, Color, .27);
            B.Tri(At(DX - .22, DY - .24), At(DX, DY - .53), At(DX + .22, DY - .24), Sun, Ivory, Brass);
        }
        Rule(-.54, .36, .54, .36, Sun, .1);
        Rule(0, .43, 0, .09, Night, .16);
        B.Disc(At(0, .09), R * .08, Night);
    }
    else if (Mode == TEXT("SoulforgeDiscovery"))
    {
        B.Tri(At(-.65, .14), At(.47, .14), At(.26, .34), Ivory, Brass, Color);
        Rule(.1, .23, .1, .49, Brass, .28);
        Rule(-.23, .48, .47, .48, Sun, .08);
        Rule(-.52, .04, .31, -.47, Brass, .114);
        Rule(.08, -.63, .46, -.07, Sun, .35);
        B.Gem(At(.26, -.36), R * .12, R * .143, Sea);
        B.Star(At(-.1, .04), R * .22, Ivory);
    }
    else if (Mode == TEXT("DeepDiscovery") || Mode == TEXT("FractureRegionUnlock"))
    {
        for (int I : {-1, 1})
        {
            B.Tri(At(I * .7, .16), At(I * .16, -.55), At(I * .32, .48), Brass, Ivory, Color);
            B.Tri(At(I * .68, .16), At(I * .51, -.25), At(I * .3, .46), Color, Brass, Night);
        }
        B.Gem(At(0, .05), R * .16, R * .48, Color);
        B.Star(At(0, -.12), R * .24, Ivory);
    }
    else if (Mode == TEXT("LoomDiscovery") || Mode == TEXT("PatternMilestoneUnlock"))
    {
        for (int I = 0; I < 6; I++)
        {
            const double U = I * Tau / 6 + T * .13;
            const P Node = Q + Ray(U) * R * .52;
            B.Stroke(Node, Q + Ray(U + Tau / 3) * R * .52, I % 2 ? Sun : Color, .052 * R);
            B.Gem(Node, R * .096, R * .13, Ivory);
        }
        B.Gem(Q, R * .12, R * .18, Color);
    }
    else if (Mode == TEXT("StormglassDiscovery"))
    {
        for (int I = -1; I <= 1; I++)
        {
            B.Gem(At(I * .35, I ? .19 : 0), R * (I ? .142 : .24), R * (I ? .29 : .63), Color);
        }
        B.Star(At(.19, -.14), R * .241, Ivory);
    }
    else if (Mode.StartsWith(TEXT("Leviathan")))
    {
        for (int I : {-1, 1})
        {
            B.Tri(At(0, .42), At(I * .55, -.56), At(I * .48, -.01), Brass, Color, Ivory);
            B.Tri(At(0, -.08), At(I * .55, -.56), At(0, .48), Ivory, Color, Brass);
            B.Gem(At(.18 * I, -.064), R * .068, R * .079, Night);
        }
        for (int I = 0; I < 2; I++)
            for (int J = 0; J < 24; J++)
            {
                auto Wave = [&](int K) { return .29 + I * .151 + sin(K * .46 - T * 2 + I) * .05; };
                Rule((J - 12) * .046, Wave(J), (J - 11) * .046, Wave(J + 1), I ? Sun : Color, .043);
            }
    }
    else if (Mode == TEXT("QuitConfirm"))
    {
        B.Gem(At(0, -.16), R * .138, R * .46, Color);
        B.Gem(At(0, .44), R * .112, R * .112, Ivory);
    }
    else if (Mode == TEXT("AscensionConfirm") || Mode == TEXT("PrestigeConfirm"))
    {
        for (int I : {-1, 1})
            for (int F = 0; F < 3; F++)
            {
                const double Y = -.15 + .25 * F;
                B.Tri(At(I * .18, Y), At(I * (.63 - .08 * F), Y - .22), At(I * .16, Y + .15), Sun, Ivory,
                      Brass);
            }
        B.Gem(Q, R * .194, R * .59, Color);
        B.Gem(Q, R * .081, R * .245, Ivory);
        B.Star(At(0, -.55), R * .237, Ivory);
    }
    else if (Mode == TEXT("AchievementUnlocked"))
    {
        for (int I : {-1, 1})
        {
            Rule(0, .18, .52 * I, .32, Brass, .17);
            B.Tri(At(I * .62, -.35), At(0, .01), At(I * .43, .36), Sun, Brass, Ivory);
            B.Disc(At(I * .62, -.35), R * .074, Sun);
        }
        B.Gem(At(0, -.12), R * .35, R * .55, Sun);
        B.Gem(At(0, -.08), R * .16, R * .236, Dye(0xff7034));
        B.Star(At(0, -.14), R * .146, Ivory);
        Rule(-.43, .44, .43, .44, Sun, .086);
    }
    else
    {
        Rule(-.23, -.42, -.23, .45, Color, .35);
        Rule(.177, -.42, .177, .45, Color, .35);
        for (int I = 0; I < 3; ++I)
            Rule(-.26, I * .19 - .24, .16, I * .19 - .24, Night);
    }
}

struct Invitations
{
    int Total;
    int Columns = Total > 5 ? 2 : 1;
    int Slots = Total > 14 ? 14 : Total;
    int Shown = Total > Slots ? Slots - 1 : Slots;
    double Step = Columns == 2 ? 55. : 77.;
    double Height = 286. + Step * ((Slots + Columns - 1) / Columns);
};

// The frame extends ten pixels beyond the card. Keep it above the button divider,
// including at the column break, a full set of challenges and one extra offer.
constexpr double CardCenter = 428., ButtonRule = 792.;
static_assert([] {
    for (int N = 1; N <= 15; ++N)
    {
        const Invitations Offers{N};
        if (CardCenter + Offers.Height * .5 + 10 >= ButtonRule || Offers.Shown != (N == 15 ? 13 : N))
            return false;
    }
    return true;
}(), "Change hero must show all 14 challenges without covering the controls");

C DecisionColor(const View &V)
{
    return Dye(V->GetIntegerField(TEXT("color")));
}
} // namespace

void Board::Decision()
{
    const FString Mode = S(TEXT("mode")), Badge = S(TEXT("badge")), Body = S(TEXT("body")),
                  Tip = S(TEXT("tip"));
    const bool Region = Mode.EndsWith(TEXT("Unlock")), Hunt = Mode.StartsWith(TEXT("Leviathan")),
               Ascend = Mode == TEXT("AscensionConfirm"), Prestige = Mode == TEXT("PrestigeConfirm"),
               Return = Mode == TEXT("OfflineWelcome"), Quit = Mode == TEXT("QuitConfirm"),
               Report = Mode == TEXT("BugReport"), Discovery = Mode.EndsWith(TEXT("Discovery")),
               Achievement = Mode == TEXT("AchievementUnlocked");
    const List &Rows = L(TEXT("rows")), &Stats = L(TEXT("stats")), &Lines = L(TEXT("lines"));
    const Invitations Offers{Rows.Num()};
    const bool Many = Achievement && !Rows.IsEmpty(), Wide = Many || (Quit && Offers.Columns == 2);
    Accent = Dye(N(TEXT("color")));
    const double W = Wide     ? 1196.
                     : Report ? 930.
                     : Region ? 882.
                     : Hunt   ? 652.
                              : 772.,
                 X = Wide || Report ? 800 - W * .5 : 1522 - W;
    const double H =
        Many          ? 674.
        : Report      ? 655.
        : Region      ? (Lines.IsEmpty() ? (Stats.IsEmpty() ? 442. : 548.) : (Stats.IsEmpty() ? 622. : 670.))
        : Hunt        ? (Tip.IsEmpty() ? (Lines.Num() ? 392. : 336.) : 560.)
        : Ascend      ? (Lines.IsEmpty() ? 416. : 532.)
        : Prestige    ? (Tip.IsEmpty() ? 418. : 472.)
        : Return      ? 385. + 48. * Lines.Num()
        : Quit        ? Offers.Height
        : Discovery   ? (Body.Len() > 200 ? 495. : 408.)
        : Achievement ? 322. + Lines.Num() * 67
                      : 336.;
    const double Y = CardCenter - H * .5, Start = X + 44, End = X + W - 44, Span = End - Start;
    Fade(0, 0, 1600, 720, A(Coal, Hunt ? .06 : .25), A(Coal, Hunt ? .02 : .1));
    Fade(0, 720, 1600, 180, A(Coal, Hunt ? .02 : .1), A(Coal, .96));
    for (int I = 0; I < 5; I++)
        Box(X - 22 + I * 3, Y - 7 + I * 2, W + 44 - I * 6, H + 39 - I * 5, A(Coal, .12));
    Fade(X, Y, W, H, Mix(Night, Accent, .046), Dye(0x080f1b, .976));
    Light({X + 108, Y + 67}, 107, 66, A(Accent, .12));
    Frame(X, Y, W, H, Mix(Brass, Accent, .43));
    Seal(*this, Mode, {X + 91, Y + 83}, 52, Accent);
    Text(FText::FromString(S(TEXT("sub"))).ToUpper().ToString(), X + 177, Y + 49, 17, Accent, false, true, W - 420, 119);
    Text(Badge, End - 108, Y + 49, 21, Accent, true, true, 219);
    Text(S(TEXT("title")), X + 176, Y + 99, Hunt ? 39 : 41, Ivory, false, true, W - 210, 10);
    Rule(Start, Y + 161, Span);
    auto StatRow = [&](const List &Values, double Top) {
        if (!Values.Num())
            return Top;
        const double DX = Span / Values.Num();
        Fade(Start, Top, Span, 83, A(Accent, .069), A(Accent, .013));
        for (int I = 0; I < Values.Num(); ++I)
        {
            auto V = Values[I]->AsObject();
            const double CX = Start + DX * (I + .5);
            if (I)
                Line(CX - DX * .5, Top + 14, CX - DX * .5, Top + 71, A(Brass, .64));
            Text(V->GetStringField(TEXT("label")).ToUpper(), CX, Top + 21, 16, Mute, true, true, DX - 20, 90);
            Text(V->GetStringField(TEXT("value")), CX, Top + 56, 25, DecisionColor(V), true, true, DX - 17);
        }
        return Top + 98.;
    };
    auto Item = [&](const View &V, double CY) {
        const C Ink = DecisionColor(V);
        bool Met = false;
        if (V->TryGetBoolField(TEXT("met"), Met))
        {
            const P Q(Start + 18, CY);
            Gem(Q, 13, 13, Ink);
            if (Met)
            {
                Stroke(Q + P(-6, 0), Q + P(-2, 5), Night, 3);
                Stroke(Q + P(-2, 5), Q + P(6, -5), Night, 3);
            }
            else
                Gem(Q, 8, 8, Night);
        }
        else
            Gem({Start + 18, CY}, 5, 7, Ink);
        Text(V->GetStringField(TEXT("label")), Start + 44, CY, 21, Ivory, false, true, Span * .34);
        Text(V->GetStringField(TEXT("value")), End - Span * .282, CY, 22, Ink, true, true, Span * .55);
    };
    auto Note = [&](double CY, C Ink, double Size = 21.) {
        if (Tip.IsEmpty())
            return;
        Gem({Start + 12, CY}, 7, 10, Ink);
        Wrap(Tip, Start + 39, CY, Size, Ink, Span - 39, 28);
    };
    if (Many)
    {
        const int Count = FMath::Min(14, Rows.Num()), Columns = Count < 6 ? 1 : 2,
                  Per = (Count + Columns - 1) / Columns;
        const double DX = Span / Columns, DY = FMath::Min(84., 443. / Per);
        for (int I = 0; I < Count; I++)
        {
            auto V = Rows[I]->AsObject();
            const double CX = Start + (I / Per) * DX, CY = Y + 398 + (I % Per - (Per - 1) * .5) * DY;
            if (I % Per % 2 == 0)
                Box(CX + 3, CY - DY * .5 + 1, DX - 6, DY - 2, A(Accent, .047));
            Gem({CX + 24, CY}, 9, 12, Sun);
            Text(V->GetStringField(TEXT("name")), CX + 52, CY - 13, 22, Ivory, false, true, DX - 185);
            const FString Title = V->GetStringField(TEXT("title"));
            Text(Title.IsEmpty() ? V->GetStringField(TEXT("sub")) : TEXT("Title   /   ") + Title, CX + 52,
                 CY + 13, 18, Title.IsEmpty() ? Mute : Sea, false, false, DX - 79);
            Text(V->GetStringField(TEXT("badge")), CX + DX - 66, CY - 13, 19, Sun, true, true, 103);
        }
        if (Rows.Num() > Count)
            Text(FString::Printf(TEXT("+%d more    /    Review in Achievements"), Rows.Num() - Count),
                 X + W * .5, Y + 641, 19, Mute, true);
    }
    else if (Report)
    {
        for (int I = 0; I < Lines.Num(); ++I)
        {
            auto V = Lines[I]->AsObject();
            const double CY = Y + 201 + I * 47;
            if (!(I % 2))
                Box(Start, CY - 22, Span, 44, A(Accent, .04));
            Text(V->GetStringField(TEXT("label")), Start + 16, CY, 19, Sun, false, true, 167);
            Text(V->GetStringField(TEXT("value")), Start + 212, CY, 21, Ivory, false, false, Span - 220);
        }
        Rule(Start, Y + 568, Span);
        Note(Y + 598, Tip.StartsWith(TEXT("Could")) ? Ruby : Green, 19);
    }
    else if (Region)
    {
        Wrap(Body, Start, Y + 199, 22, Ivory, Span, 29);
        const double DX = Span / Rows.Num();
        for (int I = 0; I < Rows.Num(); I++)
        {
            const auto V = Rows[I]->AsObject();
            const P Q(Start + (I + .5) * DX, Y + 317);
            if (I)
                Stroke(Q - P(DX - 14, 0), Q - P(14, 0), A(Accent, .62));
            Light(Q, 32, 27, A(Accent, .27));
            Gem(Q, 13, 15, Brass);
            Gem(Q, 10, 12, Accent);
            Text(V->GetStringField(TEXT("badge")).ToUpper(), Q.X, Q.Y + 36, 16, Accent, true, true, DX - 10,
                 60);
            // Balance long destination names over two lines. Short ones
            // retain the same spacing, size and alignment as the map pins.
            const FString Place = V->GetStringField(TEXT("name"));
            int Split = INDEX_NONE;
            if (TextWidth(Place, 20, true) > DX - 14)
            {
                double Best = MAX_dbl;
                for (int Cut = 1; Cut < Place.Len() - 1; ++Cut)
                    if (Place[Cut] == TCHAR(' '))
                    {
                        const double Width = FMath::Max(TextWidth(Place.Left(Cut), 20, true),
                                                        TextWidth(Place.Mid(Cut + 1), 20, true));
                        if (Width < Best)
                        {
                            Best = Width;
                            Split = Cut;
                        }
                    }
            }
            if (Split == INDEX_NONE)
                Text(Place, Q.X, Q.Y + 67, 22, Ivory, true, true, DX - 14);
            else
            {
                Text(Place.Left(Split), Q.X, Q.Y + 57, 20, Ivory, true, true, DX - 14);
                Text(Place.Mid(Split + 1), Q.X, Q.Y + 79, 20, Ivory, true, true, DX - 14);
            }
        }
        double Top = Y + 417;
        if (Stats.Num() || Lines.Num())
        {
            Top = StatRow(Stats, Top);
            if (Stats.IsEmpty())
                Top = StatRow(Lines, Top);
            else if (Lines.Num())
            {
                for (int I = 0; I < Lines.Num(); I++)
                {
                    auto V = Lines[I]->AsObject();
                    Text(V->GetStringField(TEXT("label")) + TEXT("     ") + V->GetStringField(TEXT("value")),
                         Start + (I + .5) * Span / Lines.Num(), Top + 14, 22, DecisionColor(V), true, true,
                         Span / Lines.Num() - 22);
                }
                Top += 46;
            }
        }
        if (!Tip.IsEmpty())
        {
            Rule(Start, Top, Span);
            Note(Top + 33, Accent);
        }
    }
    else if (Hunt)
    {
        Wrap(Body, Start, Y + 202, 24, Ivory, Span, 34);
        if (N(TEXT("fill")) >= 0)
        {
            Text(S(TEXT("status")), Start, Y + 358, 18, Accent, false, true, 206, 123);
            Gauge(Start + 212, Y + 351, Span - 212, 14, N(TEXT("fill")), Accent);
        }
        if (Lines.Num())
            Item(Lines[0]->AsObject(), Y + (Tip.IsEmpty() ? 340. : 417.));
        if (!Tip.IsEmpty())
        {
            Rule(Start, Y + 460, Span);
            Note(Y + 500, Sun);
        }
    }
    else if (Quit)
    {
        Text(Body, Start, Y + 216, 25, Ruby);
        const double Width = (Span - (Wide ? 16. : 0.)) / Offers.Columns;
        const double Half = Wide ? 24. : 33.;
        for (int I = 0; I < Offers.Slots; ++I)
        {
            const double Left = Start + (I % Offers.Columns) * (Width + 16.);
            const double CY = Y + 253 + Half + (I / Offers.Columns) * Offers.Step;
            Fade(Left, CY - Half, Width, Half * 2, A(Sun, .075), A(Sun, .018));
            if (I == Offers.Shown)
            {
                Text(FString::Printf(TEXT("+%d more"), Offers.Total - Offers.Shown), Left + Width * .5, CY,
                     23, Ivory, true, true, Width);
                break;
            }
            const auto V = Rows[I]->AsObject();
            TrialCrest(V->GetStringField(TEXT("id")), {Left + 43, CY}, Half - 4, true);
            Text(V->GetStringField(TEXT("name")), Left + 99, CY, 23, Ivory, false, true, Width - 120);
        }
    }
    else if (Ascend || Prestige || Return)
    {
        double Top = Y + 181;
        if (Ascend)
        {
            const int Total = N(TEXT("max")), Level = N(TEXT("level"));
            const double DX = Span / Total;
            for (int I = 0; I < Total; I++)
            {
                const auto Q = P(Start + (I + .5) * DX, Top + 18);
                if (I)
                    Stroke(Q - P(DX - 12, 0), Q - P(12, 0), I < Level ? Sun : Brass);
                Gem(Q, 14, 17, I < Level ? Sun : Brass);
                if (I >= Level)
                    Gem(Q, 10, 13, Night);
                if (I == Level && B(TEXT("available")))
                    Star(Q, 13, Ivory);
            }
            Top += 52;
        }
        Top = StatRow(Stats, Top);
        if (!Body.IsEmpty())
            Top = Wrap(Body, Start, Top + 17, Prestige ? 23 : 22, Prestige ? Dye(0xffbb95) : Ivory, Span, 31);
        if (Return)
        {
            Text(S(TEXT("xp")) + TEXT(" XP"), X + W * .5, Top + 7, 19, Sea, true, false, Span);
            Top += 41;
        }
        for (int I = 0; I < Lines.Num(); ++I)
            Item(Lines[I]->AsObject(), Top + 28 + I * 48);
        if (!Tip.IsEmpty())
        {
            Rule(Start, Y + H - 83, Span);
            Note(Y + H - 44, Accent);
        }
    }
    else
    {
        const double Top = Wrap(Body, Start, Y + 208, Discovery ? 24 : 25, Ivory, Span, 34);
        for (int I = 0; I < Lines.Num(); I++)
            Item(Lines[I]->AsObject(), Top + 37 + I * 55);
        if (!Tip.IsEmpty())
        {
            Rule(Start, Y + H - 89, Span);
            Note(Y + H - 46, Accent);
        }
    }
    TArray<TPair<FString, FString>> Prompts;
    TArray<FString> Dim;
    for (const auto &Entry : L(TEXT("hints")))
    {
        auto V = Entry->AsObject();
        const auto Key = V->GetStringField(TEXT("key"));
        Prompts.Add({Key, V->GetStringField(TEXT("label"))});
        if (!V->GetBoolField(TEXT("enabled")))
            Dim.Add(Key);
    }
    Rule(333, ButtonRule, 934);
    Keys(Prompts, Dim);
}
} // namespace Trials

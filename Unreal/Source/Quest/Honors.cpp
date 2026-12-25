#include "Challenges.h"

namespace Trials
{
namespace
{
FString Commas(double N)
{
    FString Count = FString::Printf(TEXT("%.0f"), N);
    for (int I = Count.Len() - 3; I > 0; I -= 3)
        Count.InsertAt(I, TEXT(','));
    return Count;
}

C SealColor(const FString &Name)
{
    if (Name == TEXT("Combat"))
        return Ruby;
    if (Name == TEXT("Prestige") || Name == TEXT("Challenges"))
        return Sun;
    if (Name == TEXT("Progression") || Name == TEXT("Exploration"))
        return Green;
    if (Name == TEXT("The Deep"))
        return Dye(0xccadff);
    if (Name == TEXT("Level"))
        return Dye(0x8bbcff);
    return Sea;
}
FString ChallengeName(const FString &Id)
{
    for (auto Pair : {TPair<FString, FString>{TEXT("SigilMatrix"), TEXT("Sudoku")},
                      {TEXT("ContainmentBreach"), TEXT("Jezzball")},
                      {TEXT("Flappy"), TEXT("FlappyBird")},
                      {TEXT("SigilSurge"), TEXT("RunicShift")}})
        if (Id.StartsWith(Pair.Key))
            return Pair.Value;
    for (auto Tag :
         {TEXT("Gomoku"), TEXT("Chess"), TEXT("Morris"), TEXT("Go"), TEXT("Minesweeper"), TEXT("Rune"),
          TEXT("Snake"), TEXT("ShardFusion"), TEXT("RunicLights"), TEXT("VaultWarden")})
        if (Id.StartsWith(Tag))
            return Id.Left(FCString::Strlen(Tag));
    return {};
}
void Seal(Board &B, const FString &Name, P Q, double R, C Color)
{
    auto Cut = [&](double X, double Y) { return Q + P(X, Y) * R; };
    const C Top = Mix(Color, Ivory, .56), Bronze = Mix(Color, Coal, .63);
    if (Name == TEXT("Combat") || Name == TEXT("Level"))
    {
        for (int S : {1, -1})
        {
            if (Name == TEXT("Combat"))
            {
                auto Axis = [&](double X, double Y) { return Cut(S * (X + Y) * .69, (X - Y) * .69); };
                B.Stroke(Axis(0, -1.1), Axis(0, .67), Bronze, .196 * R);
                B.Quad(Axis(-.136, -.47), Axis(-.1, .71), Axis(0, 1.09), Axis(0, -.47), Top);
                B.Quad(Axis(.136, -.47), Axis(.10, .71), Axis(0, 1.09), Axis(0, -.47), Color);
                B.Stroke(Axis(-.35, -.47), Axis(.35, -.47), Sun, .137 * R);
                B.Gem(Axis(0, -.98), .118 * R, .139 * R, Sun);
            }
            else
                for (int I = 0; I < 3; I++)
                {
                    const double Y = -.9 + I * .548;
                    B.Quad(Cut(0, Y), Cut(.74 * S, Y + .512), Cut(.74 * S, Y + .839), Cut(0, Y + .343),
                           I == 0   ? Top
                           : I == 1 ? Color
                                    : Mix(Bronze, Color, .5));
                }
        }
    }
    else if (Name == TEXT("The Deep") || Name == TEXT("Progression"))
    {
        for (int J = -1; J <= 1; J++)
        {
            double H = J ? .21 : .74;
            B.Tri(Cut(J * .57 - .55, .49), Cut(J * .57, -H), Cut(J * .57, .49), Top, Color, Bronze);
            B.Tri(Cut(J * .57 + .55, .49), Cut(J * .57, -H), Cut(J * .57, .49), Bronze);
        }
        if (Name == TEXT("The Deep"))
        {
            B.Tri(Cut(-.47, .25), Cut(.47, .25), Cut(0, .89), Coal);
            B.Gem(Cut(0, .43), R * .17, R * .356, Top);
        }
        else
            B.Star(Cut(.53, -.54), R * .378, Sun);
    }
    else if (Name == TEXT("Exploration"))
    {
        B.Ring(Q, .62 * R, Color, .087 * R, 32);
        for (int I = 0; I < 8; I++)
        {
            P V = Ray(Tau * I / 8), T = P(-V.Y, V.X);
            B.Tri(Q + T * R * .19, Q - T * R * .19, Q + V * R * (I % 2 ? .57 : .99), Bronze, Top, Color);
        }
        B.Gem(Q, .147 * R, .27 * R, Ivory);
    }
    else if (Name == TEXT("Stats"))
    {
        for (int I = -1; I <= 1; I++)
            B.Stroke(Cut(I * .516, .65), Cut(I * .516, -.374 - I * .47), I > 0 ? Top : Color, .29 * R);
        B.Stroke(Cut(-.85, .83), Cut(.85, .83), Color, .1 * R);
    }
    else if (Name == TEXT("Loom"))
    {
        for (int I = 0; I < 6; I++)
            B.Ring(Q + Ray(Tau * I / 6) * .446 * R, .479 * R, I % 2 ? Color : Top, .063 * R, 24);
        B.Star(Q, .46 * R, Ivory);
    }
    else
    {
        for (int S : {-1, 1})
        {
            B.Tri(Cut(S * .9, -.49), Cut(0, .02), Cut(.65 * S, .52), Top, Color, Bronze);
            B.Disc(Cut(S * .9, -.49), R * .106, Top, 10);
            B.Stroke(Cut(0, .699), Cut(.64 * S, .699), Color, R * .13);
        }
        B.Gem(Cut(0, -.19), R * .467, R * .746, Color);
        B.Gem(Cut(0, -.14), R * .178, R * .356, Bronze);
        B.Star(Cut(0, -.14), R * .218, Ivory);
    }
}

void Ribbon(Board &B, double X, double Y, double W, double H, C Color, bool Selected)
{
    if (Selected)
    {
        B.Fade(X, Y, W, H, Mix(Color, Night, .79), Mix(Color, Coal, .922));
        B.Box(X, Y, 3, H, Color);
        B.Line(X, Y, X + W, Y, A(Color, .68), 1.);
        B.Line(X, Y + H, X + W, Y + H, A(Color, .46), 1.);
        B.Gem({X, Y + H * .5}, 6, 8, Color);
    }
    else
        B.Box(X, Y, W, H, Dye(0x0b101c, .62));
}
void Scroll(Board &B, double X, double Y, double H, int First, int Count, int Total, C Ink)
{
    if (Count >= Total)
        return;
    B.Line(X, Y, X, Y + H, A(Brass, .41), 2);
    B.Box(X - 2, Y + H * First / Total, 4, H * Count / Total, Ink);
}
void Trophy(Board &B, const View &Row, P Q, const FString &Category, bool Owned)
{
    C Hue = SealColor(Category), Color = Owned ? Hue : Mix(Hue, Mute, .74);
    for (int S : {-1, 1})
    {
        B.Tri(Q + P(S * 10, 40), Q + P(S * 58, 132), Q + P(S * 66, 43), Dye(0x443744), Dye(0x291a21),
              A(Color, .63));
        B.Tri(Q + P(S * 66, 43), Q + P(S * 88, 111), Q + P(S * 15, 83), A(Color, .82), Dye(0x392539),
              Dye(0x36202c));
        B.Stroke(Q + P(S * 65, 49), Q + P(S * 87, 111), Brass, 1.3);
        // A crease down each cast feather separates the polished ridge
        // from the dark return face while the award is still locked.
        for (int I = 6; I >= 0; --I)
        {
            const P Root = Q + P(S * (80 + 5 * I), -31 + I * 15);
            const P Tip = Root + P(S * (102 - I * 10), -33);
            const P Lower = Root + P(S * (11 - I * .99), 18);
            const P Ridge = FMath::Lerp(Root, Lower, .48);
            B.Tri(Root, Tip, Ridge, Brass, Mix(Color, Ivory, .62), Color);
            B.Tri(Ridge, Tip, Lower, Mix(Color, Dye(0x713b28), .67), Color, Coal);
            B.Stroke(Root, Tip, A(Sun, .85), 1.45);
            B.Stroke(Tip, Lower, A(Coal, .66), 1.2);
        }
    }
    B.Medal(Q, 92, Color);
    const FString Type =
        Category == TEXT("Challenges") ? ChallengeName(Row->GetStringField(TEXT("id"))) : FString();
    if (Type.IsEmpty())
        Seal(B, Category, Q, 59, Color);
    else
        B.TrialCrest(Type, Q, 64, true);
    if (!Owned)
    {
        B.Disc(Q, 77, A(Coal, .27), 53);
        const P L = Q + P(0, 86);
        B.Disc(L, 24, Coal, 28);
        B.Ring(L, 22, Brass, 2);
        B.Arc(L - P(0, 4), 7, Tau * .5, Tau, Mute, 3.5, 14);
        B.Box(L.X - 11, L.Y - 4, 22, 16, Mute);
        B.Disc(L + P(0, 2), 2.8, Night, 9);
    }
    else
        for (int I = 0; I < 16; I++)
        {
            double T = FMath::Frac(I * .451 + .221 * B.Idle);
            P V = Q + Ray(Tau * I / 16.) * (94 + T * 52);
            B.Star(V, 5. * sin(T * Tau * .5), A(Color, .76));
        }
}

void AccountStats(Board &B, const View &Stats)
{
    const auto &Metrics = Stats->GetArrayField(TEXT("metrics"));
    const int First = B.N(TEXT("selected")),
              Count = FMath::Max(1, Metrics.Num() - Stats->GetIntegerField(TEXT("maxScroll")));
    B.Text(TEXT("RECORDS"), 433, 215, 17, Sea, false, true, 359, 140);
    B.Text(FString::Printf(TEXT("%d – %d   /   %d"), First + 1, FMath::Min(First + Count, Metrics.Num()),
                           Metrics.Num()),
           808, 215, 16, Mute, true);
    Scroll(B, 889, 250, 504, First, Count, Metrics.Num(), Sea);
    for (int I = First; I < Metrics.Num() && I < First + Count; ++I)
    {
        auto V = Metrics[I]->AsObject();
        const double Y = 249 + (I - First) * (508. / Count);
        Ribbon(B, 421, Y, 452, 59, Sea, false);
        B.Text(V->GetStringField(TEXT("section")).ToUpper(), 437, Y + 16, 14, Sea, false, true, 246, 115);
        B.Text(V->GetStringField(TEXT("label")), 436, Y + 39, 21, Ivory, false, true, 225);
        B.Text(V->GetStringField(TEXT("value")), 768, Y + 31, 22, Sun, true, true, 195);
    }
    const auto &Badges = Stats->GetArrayField(TEXT("mastery"));
    B.Text(TEXT("CHALLENGE MASTERY"), 941, 210, 16, Sun, false, true, 320, 104);
    for (int I = 0; I < 4; I++)
        B.Text(FString::FromInt(I + 1), 1173 + I * 33, 211, 15, Mute, true);
    int Index = 0;
    for (const auto &Value : Badges)
    {
        const auto V = Value->AsObject();
        const double Y = 254 + Index * 33.8;
        B.Text(V->GetStringField(TEXT("name")), 942, Y, 18.5, Ivory, false, false, 208);
        int I = 0;
        for (auto &Bit : V->GetArrayField(TEXT("tiers")))
        {
            const P Q(1173. + 33. * I++, Y);
            B.Gem(Q, 10, 10, Bit->AsBool() ? Sun : Dye(0x5a6173));
            B.Gem(Q, 7, 7, Bit->AsBool() ? Brass : Night);
            if (Bit->AsBool())
            {
                B.Light(Q, 24, 24, A(Sun, .3));
                B.Star(Q, 8, Ivory);
            }
        }
        ++Index;
    }
    B.Line(1300, 208, 1300, 743, A(Brass, .44), 1.4);
    B.Text(TEXT("ZONES CLEARED"), 1325, 210, 16, Sun, false, true, 194, 75);
    Index = 0;
    for (auto &Value : Stats->GetArrayField(TEXT("zones")))
    {
        auto V = Value->AsObject();
        const double Y = 249 + 26 * Index++;
        B.Gem({1331, Y}, 5, 7, V->GetBoolField(TEXT("cleared")) ? Green : Dye(0x526074));
        B.Text(V->GetStringField(TEXT("name")), 1349, Y, 16, Ivory, false, false, 180);
    }
    B.Text(TEXT("SOULFORGE"), 1325, 534, 16, Sun, false, true, 194, 75);
    Index = 0;
    for (auto &Value : Stats->GetArrayField(TEXT("slots")))
    {
        auto V = Value->AsObject();
        const double Y = 570 + 26 * Index++;
        B.Text(V->GetStringField(TEXT("name")), 1326, Y, 17, Ivory, false, false, 122);
        B.Text(FString::Printf(TEXT("+%d"), V->GetIntegerField(TEXT("level"))), 1497, Y, 18,
               Mix(Dye(V->GetIntegerField(TEXT("color"))), Ivory, .22), true);
    }
}
void Titles(Board &B)
{
    B.Cover();
    B.Box(0, 0, 1600, 792, A(Coal, .76));
    B.Fade(351, 109, 898, 640, Dye(0x20374a), Dye(0x101624));
    B.Frame(351, 109, 898, 640);
    B.Text(TEXT("Titles"), 403, 164, 36, Ivory);
    auto &Rows = B.L(TEXT("titles"));
    const int Cursor = B.N(TEXT("titleSelected")),
              First = FMath::Clamp(Cursor - 5, 0, FMath::Max(Rows.Num() - 10, 0));
    B.Text(FString::Printf(TEXT("%d UNLOCKED"), Rows.Num()), 756, 164, 16, Sun, true, true, 145, 90);
    B.Rule(399, 201, 414);
    if (Rows.IsEmpty())
        B.Wrap(TEXT("Earn a title by unlocking achievements marked with a crown."), 405, 268, 22, Mute, 362,
               31);
    Scroll(B, 831, 225, 474, First, 10, Rows.Num(), Sun);
    for (int I = First; I < First + 10 && I < Rows.Num(); I++)
    {
        auto Row = Rows[I]->AsObject();
        const double Y = 227 + (I - First) * 48;
        Ribbon(B, 397, Y, 415, 44, Sun, Cursor == I);
        B.Pick(TEXT("titles"), I, 0, 397, Y, 415, 44);
        const bool Active = Row->GetBoolField(TEXT("active"));
        Seal(B, TEXT("Prestige"), {428, Y + 21}, 14, Active ? Sun : Mute);
        B.Text(Row->GetStringField(TEXT("name")), 459, Y + 22, 20, Cursor == I ? Ivory : Mute, false, true,
               Active ? 232 : 337);
        if (Active)
            B.Text(TEXT("WORN"), 751, Y + 22, 15, Green, true, true, 92, 130);
    }
    const P Q(1034, 318);
    B.Medal(Q, 76, Sun);
    Seal(B, TEXT("Prestige"), Q, 51, Sun);
    if (Rows.IsValidIndex(Cursor))
    {
        B.Text(B.S(TEXT("hero")), 1034, 472, 32, Ivory, true, true, 320);
        B.Text(Rows[Cursor]->AsObject()->GetStringField(TEXT("name")), 1034, 515, 24, Sun, true, true, 312);
    }
    B.Rule(902, 585, 269);
    B.Text(TEXT("EQUIPPED"), 1034, 626, 15, Mute, true, true, 244, 108);
    B.Text(B.S(TEXT("activeTitle")).IsEmpty() ? TEXT("None") : B.S(TEXT("activeTitle")), 1034, 666, 22, Green,
           true, true, 310);
}
} // namespace

void Board::Honors()
{
    auto &Categories = L(TEXT("categories"));
    const int Current = N(TEXT("category"));
    const FString Section = Categories.IsValidIndex(Current)
                                ? Categories[Current]->AsObject()->GetStringField(TEXT("name"))
                                : TEXT("");
    Accent = SealColor(Section);
    Fade(0, 0, 1600, 900, Dye(0x151d2a, .972), Dye(0x080e1b, .997));
    Light({86, 116}, 600, 520, A(Accent, .075), 42);
    Light({1234, 212}, 600, 620, Dye(0x31596b, .18), 50);
    for (int I = 0; I < 24; ++I)
    {
        Line(810 + I * 32, 0, 694 + I * 32, 183, A(Accent, .021), 16);
        Line(0, 34 + I * 44, 50, 59 + I * 44, A(Accent, .048), 3);
    }
    Medal({87, 83}, 37, Sun);
    Seal(*this, TEXT("Prestige"), {87, 84}, 22, Sun);
    Text(TEXT("Achievements"), 151, 66, 41, Ivory);
    Text(Commas(N(TEXT("score"))) + TEXT(" / ") + Commas(N(TEXT("maxScore"))) + TEXT(" POINTS"), 153, 111, 16,
         Sun, false, true, 370, 102);
    int Index = 0;
    for (const auto &Value : L(TEXT("acts")))
    {
        auto V = Value->AsObject();
        const bool Here = Index == N(TEXT("act")), Dark = V->GetBoolField(TEXT("dark"));
        double X = 621 + Index * 465;
        const C Tint = Here ? Sun : Dark ? Dye(0x8495a2) : Mute;
        Text(V->GetStringField(TEXT("name")), X, 69, 22, Tint, false, true, 299);
        const int Count = V->GetIntegerField(TEXT("unlocked")), Total = V->GetIntegerField(TEXT("total"));
        Text(FString::Printf(TEXT("%d / %d"), Count, Total), X + 349, 70, 19, Tint, true);
        Gauge(X, 102, 411, 6, Count / double(FMath::Max(Total, 1)), Tint);
        if (Here)
            Gem({X - 22, 70}, 7, 12, Tint);
        Pick(TEXT("acts"), 0, Index, X - 36, 44, 459, 74);
        Index++;
    }
    Rule(62, 151, 1476);
    Rule(62, 790, 1476);
    const View *Metrics = nullptr;
    const bool Stats = D.TryGetObjectField(TEXT("stats"), Metrics) && Metrics && *Metrics;
    Fade(920, 185, 611, 570, Dye(0x1b303f), Dye(0x0c111e));
    Frame(920, 185, 611, 570);
    // The section controls retain Quest's left/right order.
    Text(TEXT("SECTIONS"), 81, 209, 17, Sun, false, true, 260, 136);
    for (int I = 0; I < Categories.Num(); I++)
    {
        auto V = Categories[I]->AsObject();
        const FString Title = V->GetStringField(TEXT("name"));
        double Y = 243 + I * 54.8;
        const bool Here = I == Current;
        const int Count = V->GetIntegerField(TEXT("unlocked")), Total = V->GetIntegerField(TEXT("total"));
        C Color = Here ? Accent : Mute;
        Ribbon(*this, 68, Y, 309, 50, Color, Here);
        Pick(TEXT("sections"), 0, I, 68, Y, 309, 50);
        Seal(*this, Title, {99, Y + 25}, 13.5, Here ? Color : Dye(0x9eacbd));
        Text(Title, 128, Y + 25, 20.5, Here ? Ivory : Mute, false, true, 136);
        if (V->GetIntegerField(TEXT("new")) > 0)
            Star({271, Y + 25}, 7, Sun);
        if (Total > 0)
            Text(FString::Printf(TEXT("%d / %d"), Count, Total), 321, Y + 25, 16,
                 Count == Total ? Green : Color, true, true, 77);
    }
    Line(399, 188, 399, 732, A(Brass, .44), 1.2);
    if (Stats)
        AccountStats(*this, *Metrics);
    else
    {
        const int Cursor = N(TEXT("selected"));
        const auto &Rows = L(TEXT("entries"));
        const int First = FMath::Clamp(Cursor - 5, 0, FMath::Max(0, Rows.Num() - 11));
        Text(Section.ToUpper(), 438, 207, 17, Accent, false, true, 264, 117);
        if (!Rows.IsEmpty())
            Text(FString::Printf(TEXT("Entry %d of %d"), Cursor + 1, Rows.Num()), 793, 207, 17, Mute, true,
                 false, 148);
        Scroll(*this, 890, 241, 501, First, 11, Rows.Num(), Accent);
        for (int I = First; I < First + 11 && I < Rows.Num(); I++)
        {
            auto V = Rows[I]->AsObject();
            const bool Owned = V->GetBoolField(TEXT("unlocked")), Here = I == Cursor;
            const bool HasTitle = !V->GetStringField(TEXT("title")).IsEmpty(),
                       Core = !V->GetStringField(TEXT("core")).IsEmpty();
            const double Y = 242 + (I - First) * 46.2;
            Ribbon(*this, 424, Y, 447, 43, Accent, Here);
            Pick(TEXT("entries"), I, 0, 424, Y, 447, 43);
            const P O(454, Y + 21.5);
            Gem(O, 11, 13, Owned ? Sun : Dye(0x637486));
            Gem(O, 8, 10, Night);
            if (Owned)
            {
                Gem(O, 6, 7, Accent);
                Star(O, 5, Ivory);
            }
            if (V->GetBoolField(TEXT("new")))
                Star(O - P(19, 0), 7, Sun);
            Text(V->GetStringField(TEXT("name")), 480, O.Y, 20, Here || Owned ? Ivory : Mute, false,
                 Here || Owned, 264);
            if (HasTitle)
                Seal(*this, TEXT("Prestige"), {761, O.Y}, 10, Sun);
            if (Core)
                Gem({761, O.Y}, 8, 11, Dye(0xb191ff));
            Text(FString::Printf(TEXT("%d pts"), V->GetIntegerField(TEXT("points"))), 822, O.Y, 16,
                 Owned ? Sun : Mute, true);
        }
        const View *Details = nullptr;
        if (Rows.IsValidIndex(Cursor) && D.TryGetObjectField(TEXT("detail"), Details) && Details && *Details)
        {
            const auto V = Rows[Cursor]->AsObject();
            const auto &Info = **Details;
            const bool Owned = V->GetBoolField(TEXT("unlocked"));
            const double X = 968, W = 513;
            Trophy(*this, V, {1225, 321}, Section, Owned);
            Text(V->GetStringField(TEXT("name")), 1225, 480, 31, Ivory, true, true, W);
            Text(FString::Printf(TEXT("%s    /    %d POINTS"), Owned ? TEXT("UNLOCKED") : TEXT("LOCKED"),
                                 V->GetIntegerField(TEXT("points"))),
                 1225, 518, 16, Owned ? Green : Mute, true, true, W, 100);
            Rule(X, 547, W);
            double Y = Wrap(Info.GetStringField(TEXT("description")), X, 578, 20, Ivory, W, 24);
            double Target = Info.GetNumberField(TEXT("target")), Value = Info.GetNumberField(TEXT("current"));
            if (Target > 0)
            {
                Gauge(X, Y + 5, 304, 8, Value / Target, Owned ? Green : Accent);
                Text(Commas(Value) + TEXT(" / ") + Commas(Target), 1378, Y + 9, 17, Owned ? Green : Accent,
                     true, true, 192);
                Y += 37;
            }
            const FString Title = V->GetStringField(TEXT("title")), Core = V->GetStringField(TEXT("core"));
            if (!Title.IsEmpty())
            {
                Seal(*this, TEXT("Prestige"), {X + 13, Y + 7}, 12, Sun);
                Text(TEXT("Title     ") + Title, X + 40, Y + 7, 19, Sun, false, true, W - 43);
            }
            else if (!Core.IsEmpty())
            {
                Gem({X + 13, Y + 7}, 10, 13, Dye(0xd0a9ff));
                Text(FString::Printf(TEXT("%s     /     +%d PR per day"), *Core,
                                     V->GetIntegerField(TEXT("prPerDay"))),
                     X + 40, Y + 7, 19, Dye(0xcca7fa), false, true, W - 43);
            }
            if (Owned)
            {
                FString By = Info.GetStringField(TEXT("who"));
                if (!By.IsEmpty())
                    By += TEXT("    /    ");
                Text(By + Info.GetStringField(TEXT("when")), 1225, 724, 16, Mute, true, false, W);
            }
        }
    }
    if (B(TEXT("titlesOpen")))
        Titles(*this);
    Scrolling();
    Hints();
}
} // namespace Trials

#include "Challenges.h"

namespace Trials
{
namespace
{
const C Inkstone = Dye(0x0a0e18), Cold = Dye(0x162137), Torch = Dye(0xffae52), Steel = Dye(0x818eae);
C Signal(const View &V)
{
    return Mix(Dye(V->GetIntegerField(TEXT("color"))), Ivory, .125);
}
void Portrait(Board &B, P Q, double R, FString Role, int ID)
{
    auto At = [&](double U, double V) { return Q + P(U, V) * R; };
    const bool Guard = Role == TEXT("Vanguard"), Stealth = Role == TEXT("Scout"),
               Wizard = Role == TEXT("Arcanist"), Healer = Role == TEXT("Medic"),
               Traps = Role == TEXT("Saboteur");
    const C Silk = Guard     ? Dye(0xb34836)
                   : Stealth ? Dye(0x387557)
                   : Wizard  ? Dye(0x624699)
                   : Healer  ? Dye(0xf1deac)
                             : Dye(0xbf702d);
    const C Bright = Mix(Silk, Ivory, .39), Shadow = Mix(Silk, Inkstone, .77), Under = Dye(0x070a12);
    const C Metal = Guard     ? Steel
                    : Wizard  ? Dye(0x80ccd4)
                    : Stealth ? Dye(0xa78461)
                    : Healer  ? Dye(0xd9b05f)
                              : Dye(0xd86c28);
    B.Light(Q, 1.6 * R, 1.7 * R, A(Silk, .25));
    B.Disc(Q, 1.04 * R, Inkstone, 34);
    B.Ring(Q, R, Metal, R * .052, 36);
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
void Sigil(Board &B, P O, double R, const View &V)
{
    const FString Code = V->GetStringField(TEXT("kind")), Role = V->GetStringField(TEXT("archetype"));
    if (!Role.IsEmpty())
    {
        Portrait(B, O, R, Role, V->GetIntegerField(TEXT("id")));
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

void Grotto(Board &B)
{
    B.Fade(0, 0, 1600, 900, Dye(0x201c30, .97), Dye(0x070d18, .996));
    B.Light({1190, 334}, 650, 627, Dye(0x813969, .37), 46);
    B.Light({449, 541}, 563, 417, Dye(0x18385a, .52), 47);
    for (int I = 0; I < 44; I++)
    {
        double X = I * 38.;
        double H = 175 + 232. * (.59 + .51 * cos(I * 7.58));
        B.Tri({X - 79, 0}, {X + 80, 0}, {X - 25, H}, Inkstone, A(Cold, .6), A(Cold, .19));
        B.Tri({X - 110, 910}, {X + 99, 910}, {X + 20, 870 - H * .9}, Cold, Inkstone, A(Cold, .47));
    }
    for (int I = 0; I < 95; I++)
    {
        double F = FMath::Frac(.3276 * I + B.Idle * (.051 + .012 * (I % 5)));
        P O(57 + FMath::Frac(.3733 * I) * 1488 + 12. * sin(9 * F), 810. - F * 728.);
        B.Star(O, 2.9 * sin(F * Tau * .5), A(Torch, .37));
    }
    B.Box(0, 790, 1600, 110, A(Inkstone, .95));
    B.Rule(54, 791, 1492);
    B.Medal({97, 76}, 33, Torch);
    for (int I : {-1, 1})
        B.Tri({97 + I * 22., 84}, {97, 54}, {97, 87}, Torch, Sun, Brass);
    B.Gem({97, 81}, 7, 12, Inkstone);
    B.Gem({97, 81}, 3, 6, Sea);
    B.Text(TEXT("The Deep"), 157, 60, 39, Ivory);
    B.Text(B.S(TEXT("guild")) + FString::Printf(TEXT("    /    Rank %.0f"), B.N(TEXT("rank"))), 158, 104, 18,
           Torch);
    auto Readout = [&](double X, FString Name, FString Value, C Tint) {
        B.Text(Name.ToUpper(), X, 50, 14.5, Mute, true, true, 204, 115);
        B.Text(Value, X, 91, 25, Tint, true, true, 197);
    };
    auto Pair = [&](const TCHAR *K, const TCHAR *V) {
        return FString::Printf(TEXT("%.0f / %.0f"), B.N(K), B.N(V));
    };
    Readout(530, TEXT("Warband marks"), FString::Printf(TEXT("%.0f"), B.N(TEXT("marks"))), Sun);
    Readout(740, TEXT("Frontier"), FString::Printf(TEXT("Layer %.0f"), B.N(TEXT("frontier"))), Ivory);
    Readout(941, TEXT("Missions"), Pair(TEXT("active"), TEXT("capacity")), Sea);
    Readout(1145, TEXT("Roster"), Pair(TEXT("rosterCount"), TEXT("rosterMax")), Ivory);
    Readout(1341, TEXT("Ready"), FString::FromInt(B.N(TEXT("ready"))), Green);
    Readout(1482, TEXT("Injured"), FString::FromInt(B.N(TEXT("injured"))),
            B.N(TEXT("injured")) > 0 ? Ruby : Mute);
    const auto &Tabs = B.L(TEXT("tabs"));
    for (int I = 0; I < Tabs.Num(); I++)
    {
        auto V = Tabs[I]->AsObject();
        const bool Here = B.N(TEXT("tab")) == I;
        const double X = 60 + I * 297, Y = 139;
        B.Fade(X, Y, 290, 58, Here ? Dye(0x76533a) : Dye(0x273445), Here ? Dye(0x3c2725) : Dye(0x131b2b));
        B.Line(X, Y, X + 290, Y, Here ? Sun : Steel, 1.6);
        B.Box(X, Y + 58, 290, 2, Here ? Sun : Brass);
        if (Here)
        {
            B.Gem({X + 145, Y + 60}, 12, 9, Sun);
            B.Gem({X + 145, Y + 60}, 6, 4, Inkstone);
        }
        // A squad belongs to the mission that is being staffed.
        if (B.S(TEXT("mode")) != TEXT("Squad"))
            B.Pick(TEXT("tabs"), 0, I, X, Y, 290, 60);
        bool Squad = Here && B.S(TEXT("mode")) == TEXT("Squad");
        B.Text(Squad ? TEXT("Select squad") : V->GetStringField(TEXT("name")), X + 127, Y + 28, 22,
               Here ? Ivory : Mute, true, true, 203);
        if (!Squad)
        {
            B.Text(FString::FromInt(V->GetIntegerField(TEXT("count"))), X + 250, Y + 28, 16,
                   Here ? Sun : Mute, true);
            if (I == 1 && B.N(TEXT("events")) > 0)
                B.Star({X + 225, Y + 28}, 10, Torch);
        }
    }
}
void Company(Board &B)
{
    auto &Orders = B.L(TEXT("rows"));
    const int Cursor = B.N(TEXT("selected")), PerPage = 7,
              First = FMath::Clamp(Cursor - 3, 0, FMath::Max(0, Orders.Num() - PerPage));
    const double X = 62, W = 635;
    B.Scrolling();
    if (Orders.Num() > PerPage)
    {
        B.Box(714, 239, 2, 508, A(Steel, .36));
        B.Box(713, 239 + First * 508. / Orders.Num(), 4, PerPage * 508. / Orders.Num(), Torch);
    }
    if (Orders.IsEmpty())
    {
        B.Text(TEXT("No entries"), 378, 496, 21, Mute, true);
        return;
    }
    for (int I = First; I < First + PerPage && I < Orders.Num(); I++)
    {
        const auto V = Orders[I]->AsObject();
        double Y = 230 + I * 75. - First * 75.;
        const C Hue = Signal(V);
        const bool Checked = V->GetBoolField(TEXT("chosen")), Here = I == Cursor;
        B.Fade(X, Y, W, 68,
               Here      ? Dye(0x594436)
               : Checked ? Dye(0x1f443e)
                         : Dye(0x1c2a3b),
               Here ? Dye(0x302330) : Dye(0x0c1423));
        B.Line(X, Y, X + W, Y, A(Here ? Sun : Hue, Here ? .86 : .25), 1.3);
        if (Here)
        {
            B.Focus({X + W * .5, Y + 34}, W + 2, 68, Sun);
            B.Gem({X - 5, Y + 34}, 7, 12, Sun);
        }
        B.Pick(TEXT("crew"), I, 0, X, Y, W, 68, B.S(TEXT("mode")) == TEXT("Squad") ? TEXT("SpaceBar") : TEXT(""));
        Sigil(B, {X + 43, Y + 34}, 25, V);
        B.Text(V->GetStringField(TEXT("name")), X + 85, Y + 22, 20.4, Here ? Ivory : Mix(Ivory, Mute, .41),
               false, true, 332);
        B.Text(V->GetStringField(TEXT("sub")), X + 85, Y + 48, 16.5, Mute, false, false, 343);
        C Tint = Checked ? Green : Hue;
        if (B.S(TEXT("mode")) == TEXT("Recruit") && !V->GetBoolField(TEXT("available")))
            Tint = Mute;
        B.Text(V->GetStringField(TEXT("badge")), X + 530, Y + 34, 18, Tint, true, true, 170);
        if (Checked)
        {
            B.Gem({X + 620, Y + 34}, 8, 11, Green);
            B.Gem({X + 620, Y + 34}, 4, 7, Inkstone);
        }
        const double F = V->GetNumberField(TEXT("fill"));
        if (F >= 0.)
            B.Box(X + 85, Y + 63, F * (W - 110.), 2.5, Hue);
    }
}
void DeepStats(Board &B, const List &Stats, double X, double Y, double W)
{
    int I = 0;
    double Span = W / FMath::Max(Stats.Num(), 1);
    for (auto &Value : Stats)
    {
        const auto Stat = Value->AsObject();
        B.Box(X + I * Span, Y, Span - 5, 64, A(Inkstone, .91));
        B.Text(Stat->GetStringField(TEXT("label")).ToUpper(), X + Span * (I + .5), Y + 17, 14, Mute, true,
               true, Span - 26, 96);
        B.Text(Stat->GetStringField(TEXT("value")), X + Span * (I + .5), Y + 43, 21, Signal(Stat), true, true,
               Span - 21);
        ++I;
    }
}
void DeepLines(Board &B, const List &Lines, double X, double Y, double Width, double Height)
{
    const double Step = FMath::Min(45., Height / FMath::Max(Lines.Num(), 1));
    for (auto &Value : Lines)
    {
        const auto Line = Value->AsObject();
        B.Line(X, Y, X + Width, Y, A(Steel, .22), 1.1);
        B.Text(Line->GetStringField(TEXT("label")), X + 6, Y + Step * .5, 18, Mute, false, false,
               Width * .34);
        B.Text(Line->GetStringField(TEXT("value")), X + Width * .37, Y + Step * .5, 18.5, Signal(Line), false,
               true, Width * .621);
        Y += Step;
    }
}
View SelectedOrder(Board &B)
{
    const auto &Rows = B.L(TEXT("rows"));
    const int Cursor = B.N(TEXT("selected"));
    return Rows.IsValidIndex(Cursor) ? Rows[Cursor]->AsObject() : View();
}

void DeepCard(Board &B)
{
    const auto V = B.D.GetObjectField(TEXT("detail"));
    const auto &Party = V->GetArrayField(TEXT("rows")), &Lines = V->GetArrayField(TEXT("lines"));
    C Hue = Signal(V);
    double X = 746., Y = 233., W = 786., H = 522.;
    B.Fade(X, Y, W, H, Dye(0x1e3042), Dye(0x0e1220));
    B.Frame(X, Y, W, H);
    const P Q(X + 84, Y + 78);
    B.Light(Q, 204, 176, A(Hue, .12));
    for (int I = 0; I < 15; I++)
    {
        double Z = X + 25 + I * 49.;
        B.Tri({Z - 21, Y + 145}, {Z + 16, Y + 32. * (1 + cos(7.46 * I))}, {Z + 52, Y + 145}, A(Hue, .012),
              A(Hue, .06), A(Hue, .025));
    }
    Sigil(B, Q, 53, V);
    const FString Caption = V->GetStringField(TEXT("name"));
    B.Text(Caption, X + 165, Y + 45, 30, Ivory, false, true, W - 197);
    B.Text(V->GetStringField(TEXT("sub")), X + 165, Y + 86, 19, Mute, false, false, 358);
    const FString Mode = B.S(TEXT("mode"));
    C Badge = Hue;
    if (Mode == TEXT("Squad") && Party.IsEmpty())
        Badge = Mute;
    if (Mode == TEXT("Recruit"))
    {
        const View Candidate = SelectedOrder(B);
        if (Candidate && !Candidate->GetBoolField(TEXT("available")))
            Badge = Ruby;
    }
    B.Text(V->GetStringField(TEXT("badge")), X + 639, Y + 85, 18, Badge, true, true, 225);
    B.Text(V->GetStringField(TEXT("body")), X + 165, Y + 119, 17.5, Ivory, false, false, W - 197);
    if (V->GetNumberField(TEXT("fill")) >= 0.)
        B.Gauge(X + 38, Y + 149, W - 76, 5, V->GetNumberField(TEXT("fill")), Hue);
    DeepStats(B, V->GetArrayField(TEXT("stats")), X + 36, Y + 173, W - 68);
    const bool Squad = Mode == TEXT("Squad"), Bound = Mode == TEXT("Active");
    DeepLines(B, Lines, X + 34, Y + 254, W - 68, Squad ? 131 : Bound ? 158 : 221);
    if (Squad)
    {
        int Index = 0;
        for (auto &Row : Party)
        {
            auto Member = Row->AsObject();
            double Span = (W - 76.) / FMath::Max(1, Party.Num()), Center = X + 36 + Span * ((Index++) + .5);
            Sigil(B, {Center, Y + 418}, 23, Member);
            B.Text(Member->GetStringField(TEXT("name")), Center, Y + 458, 15, Ivory, true, true, Span - 8);
        }
    }
    else if (Bound && !Party.IsEmpty())
    {
        int Index = 0;
        for (auto &Row : Party)
        {
            auto Member = Row->AsObject();
            const double Span = (W - 76.) / Party.Num();
            Sigil(B, {X + 36 + Span * ((Index++) + .5), Y + 445}, 22, Member);
        }
    }
    B.Text(V->GetStringField(TEXT("tip")), X + W * .5, Y + 495, 16.5, Sun, true, false, W - 68);
}

void DeepKeys(Board &B)
{
    const auto &Rows = B.L(TEXT("rows"));
    const View Current = SelectedOrder(B);
    const FString Mode = B.S(TEXT("mode"));
    TArray<FString> Dim;
    if (Rows.Num() < 2)
        Dim.Add(TEXT("Up/Down"));
    if (Mode == TEXT("Squad"))
    {
        const auto &Mission = B.D.GetObjectField(TEXT("detail"));
        if (!Current)
            Dim.Add(TEXT("Space"));
        if (Mission->GetArrayField(TEXT("rows")).IsEmpty() || !Mission->GetBoolField(TEXT("affordable")))
            Dim.Add(TEXT("Enter"));
    }
    else if (Mode == TEXT("Roster"))
    {
        if (!Current || !Current->GetBoolField(TEXT("promotable")))
            Dim.Add(TEXT("P"));
        const double Cost = B.N(TEXT("guildCost"));
        if (Cost <= 0. || !B.B(TEXT("guildGateMet")) || Cost > B.N(TEXT("marks")))
            Dim.Add(TEXT("G"));
    }
    else if (Mode == TEXT("Recruit") && (!Current || !Current->GetBoolField(TEXT("available"))))
        Dim.Add(TEXT("Enter"));
    else if (Mode == TEXT("Active") && (!Current || !Current->GetBoolField(TEXT("event"))))
        Dim.Add(TEXT("Enter"));
    // Opening a squad is allowed with too few marks. Only launch checks the cost.
    else if (Mode == TEXT("Deploy") && (!Current || B.N(TEXT("active")) >= B.N(TEXT("capacity"))))
        Dim.Add(TEXT("Enter"));

    TArray<TPair<FString, FString>> Choices;
    for (const auto &Hint : B.L(TEXT("hints")))
    {
        const auto Data = Hint->AsObject();
        Choices.Add({Data->GetStringField(TEXT("key")), Data->GetStringField(TEXT("label"))});
    }
    B.Keys(Choices, Dim);
}

// '?' leaves the selected order live. Keep the company, prices, controls
// and any feedback in view, reserving full-screen dimming for real decisions.
void FieldGuide(Board &B, const View &Guide)
{
    const double X = 746, Y = 233, W = 786, H = 522;
    const double L = X + 32, Inner = W - 64;
    B.Fade(X, Y, W, H, Dye(0x1b3446), Dye(0x0c101d));
    B.Frame(X, Y, W, H);
    B.Medal({X + 64, Y + 51}, 25, Sea);
    B.Text(TEXT("?"), X + 64, Y + 51, 25, Sea, true);
    B.Text(Guide->GetStringField(TEXT("badge")).ToUpper(), X + 109, Y + 33, 14, Sea, false, true, 169, 95);
    B.Text(Guide->GetStringField(TEXT("name")), X + 109, Y + 63, 24, Ivory, false, true, 181);
    B.Text(Guide->GetStringField(TEXT("tip")), X + 305, Y + 52, 17, Sun, false, false, W - 339);
    B.Rule(L, Y + 95, Inner);
    const double Top = B.Wrap(Guide->GetStringField(TEXT("body")), L, Y + 124, 18, Ivory, Inner, 23) + 7.;
    DeepLines(B, Guide->GetArrayField(TEXT("lines")), L, Top, Inner, Y + 400 - Top);

    // Echo the live choice and any immediate charge below the reference.
    // Promotion still has its own confirmation, but Guild Rank does not.
    const FString Mode = B.S(TEXT("mode"));
    const View Card = B.D.GetObjectField(TEXT("detail")), Row = SelectedOrder(B);
    FString Title = Card->GetStringField(TEXT("name"));
    FString Detail = Card->GetStringField(TEXT("sub"));
    C Action = Ivory;
    if (Mode == TEXT("Recruit") && Row)
    {
        const FString Fee = Row->GetStringField(TEXT("badge"));
        if (Row->GetBoolField(TEXT("available")))
        {
            Detail = TEXT("Hiring this mercenary costs ") + Fee;
            Action = Sun;
        }
        else
        {
            Detail = Fee + TEXT("   /   ") + Card->GetStringField(TEXT("badge"));
            Action = Ruby;
        }
    }
    else if (Mode == TEXT("Roster"))
    {
        const double Cost = B.N(TEXT("guildCost"));
        if (Cost <= 0.)
            Detail = TEXT("Guild at highest rank");
        else if (!B.B(TEXT("guildGateMet")))
            Detail = FString::Printf(TEXT("Guild upgrade requires layer %.0f and %.0f marks"),
                                     B.N(TEXT("guildGate")), Cost);
        else if (Cost > B.N(TEXT("marks")))
            Detail = FString::Printf(TEXT("Guild upgrade requires %.0f marks"), Cost);
        else
        {
            Detail = FString::Printf(TEXT("Upgrading the guild costs %.0f marks at once"), Cost);
            Action = Sun;
        }
    }
    else if (Mode == TEXT("Squad"))
    {
        double Cost = 0.;
        if (Card->TryGetNumberField(TEXT("cost"), Cost))
        {
            const int Count = Card->GetArrayField(TEXT("rows")).Num();
            if (!Count)
                Detail = FString::Printf(TEXT("Select a squad   /   %.0f marks to launch"), Cost);
            else if (!Card->GetBoolField(TEXT("affordable")))
            {
                Detail = FString::Printf(TEXT("%d selected   /   Need %.0f marks to launch"), Count, Cost);
                Action = Ruby;
            }
            else
            {
                Detail = FString::Printf(TEXT("%d selected   /   Launching costs %.0f marks"), Count, Cost);
                Action = Sun;
            }
        }
    }
    B.Fade(L - 3, Y + 416, Inner + 6, 81, Dye(0x292d3e), Inkstone);
    B.Box(L - 3, Y + 416, 3, 81, Action);
    B.Text(TEXT("SELECTED"), L + 24, Y + 440, 14, Mute, false, true, 122, 98);
    B.Text(Title, L + 154, Y + 440, 18, Ivory, false, true, Inner - 176);
    B.Text(Detail, L + 24, Y + 472, 18, Action, false, true, Inner - 46);
}

// Use Quest's remaining whole seconds even when the wait exceeds an hour.
FString ResponseTime(int Seconds)
{
    if (Seconds >= 3600)
        return FString::Printf(TEXT("Respond in %dh %02dm %02ds"), Seconds / 3600, Seconds / 60 % 60,
                               Seconds % 60);
    return FString::Printf(TEXT("Respond in %02dm %02ds"), Seconds / 60, Seconds % 60);
}

void Dispatch(Board &B, const View &V)
{
    const auto &Rows = V->GetArrayField(TEXT("rows")), &Lines = V->GetArrayField(TEXT("lines")),
               &Stats = V->GetArrayField(TEXT("stats"));
    const FString Mode = V->GetStringField(TEXT("kind"));
    const bool Event = Mode == TEXT("Event"), Promotion = Mode == TEXT("Promotion");
    const bool Notice = Mode == TEXT("PromotionUnavailable");
    const double Inset = Notice ? 132. : 0.;
    B.Cover();
    if (Event)
        B.Scrolling();
    B.Box(0, 0, 1600, 789, A(Inkstone, .82));
    B.Fade(317, 75 + Inset, 966, 660 - 2 * Inset, Dye(0x1b3446), Dye(0x0c101d));
    B.Frame(317, 75 + Inset, 966, 660 - 2 * Inset);
    const List *Squad = nullptr;
    const bool Party = Event && V->TryGetArrayField(TEXT("squad"), Squad) && Squad && !Squad->IsEmpty();
    C Hue = Signal(V);
    const P Seal(408, 159 + Inset);
    if (Promotion)
        Sigil(B, Seal, 46, V);
    else
    {
        B.Medal(Seal, 42, Hue);
        if (Event || Notice)
            B.Text(TEXT("!"), Seal.X, Seal.Y, 41, Hue, true);
        else
            B.Star(Seal, 28, Hue);
    }
    FString Badge = V->GetStringField(TEXT("badge")).ToUpper();
    if (Event)
        Badge += TEXT("   /   ") + V->GetStringField(TEXT("callsign"));
    B.Text(Badge, 489, 115 + Inset, 16, Hue, false, true, 710, 99);
    B.Text(V->GetStringField(TEXT("name")), 489, Seal.Y, 32, Ivory, false, true, 732);
    B.Text(V->GetStringField(TEXT("sub")), 489, 202 + Inset, 20, Mute, false, false, Event ? 446 : 698);
    if (Event)
        B.Text(ResponseTime(V->GetIntegerField(TEXT("remaining"))), 1081, 202, 19, Hue, true, true, 262);
    if (V->GetNumberField(TEXT("fill")) >= 0)
        B.Gauge(382, 235 + Inset, 832, 6, V->GetNumberField(TEXT("fill")), Hue);
    else
        B.Rule(378, 235 + Inset, 844);
    double Y = B.Wrap(V->GetStringField(TEXT("body")), 381, 273 + Inset, 20.5, Ivory, 835, 27);
    if (Y > 273 + Inset)
        Y += 11;
    if (Stats.Num())
    {
        DeepStats(B, Stats, 378, Y, 847);
        Y += 86;
    }
    if (Lines.Num())
        DeepLines(B, Lines, 380, Y + 8, 842, 680 - Inset - Y);
    int I = 0;
    const double RowsEnd = Party ? 631. : 670. - Inset;
    const double Height = FMath::Min(Event ? 93. : 68., (RowsEnd - Y) / FMath::Max(1, Rows.Num()));
    if (Event && Rows.Num() < 3)
        Y += (RowsEnd - Y - Height * Rows.Num()) * .4;
    for (const auto &Value : Rows)
    {
        const auto R = Value->AsObject();
        const C Color = Signal(R);
        const bool Focused = Event && I == V->GetIntegerField(TEXT("selected"));
        double Top = Y + I * Height, Mid = Top + Height * .5 - 2;
        B.Box(380, Top, 842, Height - 4, Focused ? Dye(0x4a3841) : Inkstone);
        if (Focused)
            B.Focus({801, Mid}, 842, Height - 4, Sun);
        if (Event)
            B.Pick(TEXT("answers"), I, 0, 380, Top, 842, Height - 4);
        if (Event)
        {
            // Only the first three entries are number-key actions.
            if (I < 3)
                B.Text(FString::FromInt(I + 1), 420, Mid, 22, Color, true);
            else
                B.Gem({420, Mid}, 6, 9, Focused ? Sun : Color);
        }
        else if (!R->GetStringField(TEXT("archetype")).IsEmpty())
            Sigil(B, {420, Mid}, Height * .339, R);
        else
            B.Gem({420, Mid}, 7, 10, Color);
        FString Progress, Detail = R->GetStringField(TEXT("sub")), Status = R->GetStringField(TEXT("badge"));
        if (Event)
        {
            const FString Role = R->GetStringField(TEXT("archetype"));
            if (Status == TEXT("Safe"))
            {
                if (Detail.Equals(Status, ESearchCase::IgnoreCase))
                    Detail.Reset();
                else if (!Role.IsEmpty() && Detail == Role + TEXT(" — safe"))
                    Detail = Role + TEXT(" required");
            }
            // Mark the existing response that Quest will take if time runs out.
            // It may be different from the current highlight.
            if (R->GetBoolField(TEXT("automatic")))
            {
                Status += TEXT("  ·  Auto pick");
                B.Box(1024, Mid - 14, 174, 28, A(Color, .103));
            }
        }
        if (Mode == TEXT("Report") && R->TryGetStringField(TEXT("progressLabel"), Progress))
        {
            const C Advance = R->GetIntegerField(TEXT("gained")) > 0 ? Sun : Sea;
            B.Text(R->GetStringField(TEXT("name")), 464, Mid - 10, 18, Ivory, false, true, 265);
            B.Text(Detail, 464, Mid + 11, 16, Mute, false, false, 265);
            B.Text(Progress, 875, Mid - 8, 16, Advance, true, true, 210);
            B.Gauge(772, Mid + 8, 206, 5, R->GetNumberField(TEXT("fill")), Advance);
        }
        else
        {
            const bool Stacked = Event && Height >= 62.;
            const double NameWidth = Stacked || Detail.IsEmpty() ? 544. : 277.;
            B.Text(R->GetStringField(TEXT("name")), 464, Mid - (Stacked && !Detail.IsEmpty() ? 12 : 0),
                   Stacked ? 21 : 19, Ivory, false, true, NameWidth);
            B.Text(Detail, Stacked ? 464 : 759, Mid + (Stacked ? 16 : 0), 17, Mute, false, false,
                   Stacked ? 526 : 256);
        }
        B.Text(Status, 1111, Mid, 17, Color, true, true, Event ? 168 : 182);
        ++I;
    }
    if (Party)
    {
        B.Rule(380, 645, 842);
        const double Span = 842. / Squad->Num();
        int Member = 0;
        for (const auto &Value : *Squad)
        {
            const View Merc = Value->AsObject();
            const double X = 380 + Span * (Member++ + .5);
            B.Text(Merc->GetStringField(TEXT("name")), X, 672, 17.5, Ivory, true, true, Span - 11);
            B.Text(Merc->GetStringField(TEXT("archetype")), X, 698, 16.5, Signal(Merc), true, true, Span - 11);
        }
    }
    else
        B.Text(V->GetStringField(TEXT("tip")), 800, 701 - Inset, 18, Torch, true, true, 852);
}
} // namespace

void Board::Deep()
{
    Grotto(*this);
    Company(*this);
    const View *Modal = nullptr;
    const bool Open = D.TryGetObjectField(TEXT("modal"), Modal) && Modal && *Modal;
    if (Open && (*Modal)->GetStringField(TEXT("kind")) == TEXT("Help"))
        FieldGuide(*this, *Modal);
    else
    {
        DeepCard(*this);
        if (Open)
        {
            Dispatch(*this, *Modal);
            Hints();
            return;
        }
    }
    if (!S(TEXT("flash")).IsEmpty())
    {
        Box(62, 754, 635, 32, A(Inkstone, .96));
        Text(S(TEXT("flash")), 379, 770, 18, Sun, true, true, 615);
    }
    else if (L(TEXT("rows")).Num() < 6 && L(TEXT("history")).Num())
    {
        double Y = 245 + 75 * L(TEXT("rows")).Num();
        if (L(TEXT("rows")).IsEmpty())
            Y = 561;
        Text(TEXT("WARBAND LOG"), 88, Y, 16, Torch, false, true, 318, 111);
        Rule(262, Y, 400);
        for (auto &Value : L(TEXT("history")))
        {
            Y += 36;
            if (Y > 756)
                break;
            auto Row = Value->AsObject();
            Text(FString::Printf(TEXT("L%d"), Row->GetIntegerField(TEXT("layer"))), 88, Y, 16, Mute);
            Text(Row->GetStringField(TEXT("name")), 151, Y, 17, Ivory, false, true, 212);
            Text(Row->GetStringField(TEXT("sub")), 380, Y, 16, Signal(Row), false, false, 149);
            Text(Row->GetStringField(TEXT("badge")), 610, Y, 17, Sun, true, true, 146);
        }
    }
    DeepKeys(*this);
}
} // namespace Trials

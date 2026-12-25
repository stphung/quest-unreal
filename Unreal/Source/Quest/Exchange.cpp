#include "Challenges.h"

namespace Trials
{
namespace
{
const C Ice = Dye(0x7cf6fc), Indigo = Dye(0x6563cf), Moon = Dye(0xafa0ff), Frost = Dye(0xe6fffb);
const C Abyss = Dye(0x090f1d);

FString Amount(double N)
{
    FString Coins = FString::Printf(TEXT("%.0f"), N);
    for (int I = Coins.Len() - 3; I > 0; I -= 3)
        Coins.InsertAt(I, TEXT(','));
    return Coins;
}
void Crystal(Board &B, P Center, double W, double H, double Angle, C Tint, double T)
{
    const P U = Ray(Angle) * W, V = Ray(Angle + Tau * .25) * H;
    const P N = Center - V, L = Center - U - V * .28, R = Center + U - V * .39, S = Center + V,
            M = Center + V * (.14 + .05 * sin(T)), E = Center - U * .28 - V * .41;
    C A1 = Mix(Tint, Frost, .57), A2 = Mix(Tint, Dye(0x1b225d), .53), D = Mix(Tint, Abyss, .83);
    B.Tri(N, L, E, A1, Tint, Frost);
    B.Tri(N, R, E, A1, D, Tint);
    B.Tri(L, M, E, Tint, A2, Frost);
    B.Tri(L, M, S, D, Tint, A2);
    B.Tri(M, E, R, D, Tint, D);
    B.Tri(M, S, R, Tint, D, A2);
    B.Stroke(N, E, A(Frost, .9), W * .044);
    B.Stroke(L, S, A(Tint, .75), W * .031);
    B.Stroke(L, E, A(Frost, .74), W * .051);
    B.Stroke(M, R, A(Tint, .74), W * .041);
    B.Stroke(N, R, A(Tint, .74), W * .027);
    B.Star(E, W * (.175 + .113 * sin(2. * T)), Frost);
}
void ExchangeGround(Board &B)
{
    const double T = B.Now;
    B.Fade(0, 0, 1600, 900, Dye(0x121f39, .975), Dye(0x050c19, .993));
    B.Light({461, 431}, 930, 548, Dye(0x3448b0, .264), 56);
    B.Light({1268, 211}, 548, 380, Dye(0x235784, .141), 42);
    for (int I = 0; I < 58; I++)
    {
        const double X = FMath::Frac(.428315 * (I + 1)) * 1750. - 70.;
        const double S = 1. + .44 * sin(I * 17.4);
        const C Tint = A(I % 2 ? Indigo : Ice, .085 + .044 * sin(I * 23));
        B.Tri({X - 169 * S, 904}, {X + 27 * S, 904}, {X + 32 * S, 913 - 334 * S}, Tint, A(Ice, .016), Tint);
    }
    B.Box(0, 789, 1600, 111, Dye(0x070f1d, .96));
    for (int I = 0; I < 92; I++)
    {
        double D = FMath::Frac(.123761 * I + T * (.073 + .007 * (I % 6)));
        P Q(16 + FMath::Frac(8.424414 * I) * 1568. + 11. * sin(D * 5 + I), 780 - D * 684.);
        B.Star(Q, (I % 5 ? 2 : 4.4) * sin(D * Tau * .5), A(I % 3 ? Sea : Moon, .61));
    }
    B.Rule(75, 150, 1450);
    B.Rule(75, 792, 1450);
    Crystal(B, {95, 82}, 24, 43, .28, Ice, T);
    B.Text(B.S(TEXT("title")), 156, 62, 39, Ivory, false, true, 990);
    B.Text(B.S(TEXT("subtitle")), 156, 111, 21, Mute, false, false, 1008);
    B.Text(TEXT("STORMGLASS"), 1367, 54, 16, Sea, true, true, 270, 125);
    B.Text(Amount(B.N(TEXT("balance"))), 1367, 101, 34, Frost, true, true, 296);
}
void SpellMark(Board &B, P O, int Id, C Tint, double R)
{
    auto Q = [&](double X, double Y) { return O + P(X, Y) * R; };
    auto Stem = [&](double X, double Y, double X1, double Y1, double W = .144) {
        B.Stroke(Q(X, Y), Q(X1, Y1), Tint, R * W);
    };
    const C Shade = Mix(Tint, Night, .72), Glimmer = Mix(Tint, Ivory, .57);
    B.Light(O, R * 1.36, R * 1.36, A(Tint, .25));
    switch (Id)
    {
    case 0:
        for (int S : {1, -1})
        {
            B.Quad(Q(.045 * S, -.475), Q(S * .9, -.82), Q(.9 * S, .49), Q(.045 * S, .846), Tint);
            for (int I = 0; I < 3; I++)
                B.Stroke(Q(.2 * S, I * .29 - .214), Q(.72 * S, I * .29 - .425), Shade, R * .086);
        }
        break;
    case 1:
        B.Tri(Q(-.62, .49), Q(-.15, -.993), Q(.59, .57), Tint, Glimmer, Shade);
        B.Tri(Q(.84, -.36), Q(-.75, .03), Q(.067, .96), Tint, Tint, Shade);
        B.Gem(Q(.025, .41), R * .326, R * .48, Ivory);
        break;
    case 2:
        for (int S : {-1, 1})
        {
            B.Tri(Q(S * .795, -.576), Q(0, -.94), Q(0, 1.), Tint, Glimmer, Shade);
            B.Tri(Q(S * .795, -.576), Q(0, 1.), Q(.702 * S, .36), Tint, Glimmer, Shade);
        }
        B.Gem(O, R * .41, R * .73, Shade);
        B.Star(O, .39 * R, Tint);
        break;
    case 3:
        B.Ring(O, .71 * R, Tint, .146 * R);
        B.Disc(O, .174 * R, Glimmer);
        for (int I = 0; I < 4; I++)
        {
            P V = Ray(Tau * I / 4);
            B.Stroke(O + V * .46 * R, O + V * R, Glimmer, R * .103);
        }
        break;
    case 4:
        for (int I = 0; I < 4; I++)
            B.Disc(O + Ray(Tau * (I + .5) / 4) * .55 * R, .418 * R, Tint, 18);
        B.Star(O, .54 * R, Glimmer);
        break;
    case 5:
    case 10:
        for (int S : {-1, 1})
        {
            B.Disc(Q(.395 * S, -.296), R * .476, Tint);
            B.Tri(Q(.813 * S, -.072), Q(0, .877), Q(-.084 * S, -.47), Tint, Shade, Tint);
        }
        if (Id == 10)
        {
            B.Stroke(Q(-.36, 0), Q(.36, 0), Ivory, R * .18);
            B.Stroke(Q(0, -.36), Q(0, .36), Ivory, R * .18);
        }
        break;
    case 6:
        for (int S = -1; S <= 1; S++)
            for (int I = -8; I < 8; I++)
                Stem(.105 * I, .52 * S + .171 * sin(I * .43), .105 * (I + 1),
                     .52 * S + .171 * sin((I + 1) * .43), .147);
        break;
    case 7:
        B.Disc(O, .88 * R, Tint);
        B.Disc(Q(.306, -.308), R * .755, Night);
        B.Star(Q(.33, -.276), R * .36, Ivory);
        break;
    case 8:
        for (int S : {-1, 1})
            for (int I = -1; I <= 1; I++)
                Stem(S * .78, .54 * I + .265, 0, .54 * I - .245, .223);
        break;
    case 9:
        for (int S : {-1, 1})
        {
            Stem(.8 * S, -.8, -.8 * S, .8, .189);
            Stem(-.13 * S, .731, -.731 * S, .13, .147);
            B.Tri(Q(.99 * S, -.99), Q(.49 * S, -.823), Q(.817 * S, -.49), Ivory);
        }
        break;
    case 11:
        B.Tri(Q(.46, -1.), Q(-.737, .122), Q(.052, .07), Glimmer);
        B.Tri(Q(.71, -.178), Q(-.39, 1.), Q(-.13, -.175), Tint);
        break;
    case 12:
        for (int S : {-1, 1})
        {
            Stem(-.763, S * .939, .763, S * .939);
            B.Tri(Q(-.632, S * .761), O, Q(.632, S * .761), Shade, Tint, Glimmer);
            B.Stroke(Q(.65 * S, -.84), Q(.65 * S, .84), Tint, R * .061);
        }
        B.Gem(O, .12 * R, .39 * R, Ivory);
        break;
    case 13:
        B.Arc(O, .75 * R, 0, Tau * .5, Tint, .205 * R, 15);
        Stem(.75, -.76, .75, 0, .194);
        B.Ring(Q(.75, -.86), .165 * R, Tint, .106 * R, 16);
        B.Tri(Q(-.732, -.42), Q(-.98, .104), Q(-.38, .041), Glimmer);
        B.Star(Q(-.38, -.51), .27 * R, Ivory);
        break;
    default:
        for (int I = 0; I < 4; I++)
            B.Gem(O + Ray(Tau * I / 4.) * R * .48, R * .29, R * .43, Tint);
        B.Star(O, .58 * R, Frost);
        break;
    }
}

void Orrery(Board &B, P O, double Radius, C Theme)
{
    const double T = B.Now;
    B.Light(O, Radius * 2, Radius * 2, A(Theme, .156), 56);
    B.Disc(O, Radius + 7, Dye(0x090f21, .86), 84);
    B.Ring(O, Radius + 6, Dye(0x52414a), 3, 90);
    B.Ring(O, Radius - 17, A(Theme, .24), 2, 90);
    for (int I = 0; I < 72; I++)
    {
        const P V = Ray(I * Tau / 72. + T * .043);
        B.Stroke(O + V * (Radius - 3), O + V * (Radius - (I % 6 ? 9 : 17)), I % 6 ? A(Theme, .34) : Sun,
                 I % 6 ? 1.3 : 2.65);
    }
    for (int I = 0; I < 8; I++)
    {
        int S = I % 2 ? 1 : -1;
        const P V = Ray(I * Tau / 8. + .19 * T);
        B.Stroke(O + V * (Radius - 18), O + Ray((I + 3) * Tau / 8. + .19 * T) * (Radius - 18), A(Theme, .15),
                 1.24);
        B.Gem(O + V * (Radius - 17), I % 2 ? 5 : 8, I % 2 ? 6 : 10, I % 2 ? Frost : Theme);
        B.Arc(O, Radius - 41 - S * 6, I * Tau / 8. - .23 * T, (I + .75) * Tau / 8. - .23 * T, A(Theme, .5),
              2.6, 15);
    }
    B.Ring(O, Radius, A(Brass, .8), 1.8, 84);
    for (int I = 0; I < 4; I++)
    {
        P V = Ray(Tau * I / 4.);
        B.Gem(O + V * Radius, 12, 17, Brass);
        B.Gem(O + V * Radius, 9, 14, Abyss);
        B.Gem(O + V * Radius, 6, 10, Theme);
    }
}
void Price(Board &B)
{
    double Cost = 0, After = 0;
    bool Paid = B.D.TryGetNumberField(TEXT("cost"), Cost);
    if (Paid)
    {
        const bool Known = B.D.TryGetNumberField(TEXT("after"), After);
        const C Ink = B.B(TEXT("enabled")) ? Ice : Ruby;
        B.Text(TEXT("COST"), 147, 644, 16, Mute, false, true, 160, 123);
        B.Text(Amount(Cost) + TEXT(" SG"), 434, 644, 23, Ink, true, true, 240);
        B.Line(148, 670, 546, 670, A(Brass, .48), 1.2);
        B.Text(TEXT("REMAINING"), 147, 698, 16, Mute, false, true, 160, 123);
        B.Text(Known ? Amount(After) + TEXT(" SG") : TEXT("—"), 434, 698, 23, Known ? Ivory : Ruby, true,
               true, 235);
    }
    else if (B.N(TEXT("slot")) > 0)
        B.Text(FString::Printf(TEXT("SIGIL SLOT   %.0f"), B.N(TEXT("slot"))), 343, 669, 19, Sun, true, true,
               380, 99);
    B.Text(B.S(TEXT("warning")), 342, 748, 19, Mix(Ruby, Ivory, .22), true, true, 493);
}
void Settle(Board &B, const View &V)
{
    const bool Done = B.S(TEXT("phase")) == TEXT("Summary");
    const bool Charge = V->GetBoolField(TEXT("overcharged"));
    const double Fill = V->GetNumberField(TEXT("progress"));
    const C Color = Charge ? Sun : Ice;
    const P Q(475, 450);
    Orrery(B, Q, 211, Color);
    B.Ring(Q, 179, Abyss, 10, 80);
    B.Arc(Q, 179, -Tau * .25, Tau * (Fill - .25), Color, 8.3, 108);
    B.Star(Q + Ray(Tau * (Fill - .25)) * 179, 13, Frost);
    const double Angle = Done ? 0 : B.Idle * .42;
    Crystal(B, Q - P(0, 51), 34, 58, Angle, Color, B.Now);
    B.Text(Done ? V->GetStringField(TEXT("duration")) : FString::Printf(TEXT("%.1f%%"), Fill * 100.), Q.X,
           Q.Y + 49, 44, Frost, true);
    B.Text(Done ? TEXT("TIME GAINED") : V->GetStringField(TEXT("left")) + TEXT(" remaining"), Q.X, Q.Y + 103,
           17, Color, true, true, 206, 98);
    B.Text(V->GetStringField(TEXT("bonus")), Q.X, 723, 22, Sun, true, true, 668);
    B.Fade(813, 235, 540, 447, Dye(0x182c42), Dye(0x091323));
    B.Frame(813, 235, 540, 447);
    B.Text(Done ? TEXT("JOURNEY COMPLETE") : TEXT("SURGE IN PROGRESS"), 1083, 289, 17, Color, true, true, 459,
           135);
    B.Rule(859, 329, 448);
    int I = 0;
    for (auto Pair : {TPair<FString, FString>{TEXT("kills"), TEXT("Enemies defeated")},
                      {TEXT("levels"), TEXT("Levels gained")},
                      {TEXT("equipped"), TEXT("Items equipped")},
                      {TEXT("missions"), TEXT("Missions completed")}})
    {
        const double Y = 387 + I++ * 73;
        B.Text(Pair.Value, 872, Y, 22, Ivory, false, false, 278);
        B.Text(Amount(V->GetNumberField(Pair.Key)), 1239, Y, 29, Color, true, true, 157);
    }
    if (!Done)
        B.Text(FString::Printf(TEXT("%.0fx"), V->GetNumberField(TEXT("speed"))), 1083, 735, 26, Moon, true);
}
void Services(Board &B, bool Slots, bool Time)
{
    auto &Items = B.L(TEXT("items"));
    const int Cursor = B.N(TEXT("cursor"), 0);
    const int Icons[] = {-1, 12, 3, 13};
    C Tints[] = {Sun, Sea, Moon, Green};
    int Focus = Time ? 1 : Slots ? 2 : FMath::Clamp(Cursor, 0, 3);
    C Tint = Tints[Focus];
    const P O(342, 395);
    Orrery(B, O, 189, Tint);
    if (Slots)
    {
        const auto &Pool = B.L(TEXT("pool"));
        B.Text(TEXT("TODAY'S SIGILS"), 342, 313, 15, Sun, true, true, 236, 122);
        int I = 0;
        for (auto &Value : Pool)
        {
            auto V = Value->AsObject();
            double Y = 355 + I++ * 36;
            SpellMark(B, {257, Y}, V->GetIntegerField(TEXT("effectId")), Tint, 13);
            B.Text(V->GetStringField(TEXT("label")), 288, Y, 18, Ivory, false, true, 158);
        }
        int Seconds = B.N(TEXT("rotation"));
        B.Text(FString::Printf(TEXT("Changes in %dh %02dm %02ds"), Seconds / 3600, (Seconds / 60) % 60,
                               Seconds % 60),
               342, 552, 15, Mute, true, true, 224);
    }
    else
    {
        for (int I = 0; I < 6; I++)
        {
            double A1 = I * Tau / 6. - B.Idle * .21;
            Crystal(B, O + Ray(A1) * (126 + 8. * sin(3 * A1)), 10, 21, A1 + Tau * .25, I % 2 ? Moon : Tint,
                    B.Now);
        }
        SpellMark(B, O, Icons[Focus], Tint, 78);
    }
    Price(B);
    B.Scrolling();
    const double Height = Slots ? 104. : 123., X = 654, W = 832;
    for (int I = 0; I < Items.Num(); I++)
    {
        const auto V = Items[I]->AsObject();
        const double Y = (Slots ? 209. : 223.) + Height * I, H = Height - 12., Mid = Y + H * .5;
        const bool Pick = V->GetBoolField(TEXT("selected")), Enabled = V->GetBoolField(TEXT("enabled"));
        const int Index = Slots ? 2 : Time ? 1 : FMath::Min(3, I);
        const C Ink = Enabled ? Tints[Index] : Dye(0x95a4b5);
        B.Fade(X, Y, W, H, Pick ? Mix(Ink, Night, Enabled ? .82 : .91) : Dye(0x1b2c41),
               Pick ? Mix(Ink, Night, .96) : Dye(0x0d1423));
        B.Line(X, Y, X + W, Y, A(Ink, Pick ? .86 : .26), 1.6);
        B.Line(X, Y + H, X + W, Y + H, A(Ink, Pick ? .67 : .22), 1.6);
        if (Pick)
        {
            B.Light({X + 54, Mid}, 132, H * .8, A(Ink, .19));
            B.Focus({X + W * .5, Mid}, W, H, Sun);
            B.Gem({X - 12, Mid}, 9, 14, Sun);
        }
        B.Pick(Slots ? TEXT("sigils") : Time ? TEXT("surges") : TEXT("services"), I, 0, X, Y, W, H);
        P Emblem(X + 62, Mid);
        B.Disc(Emblem, 34, Abyss, 36);
        B.Ring(Emblem, 34, Ink, 1.9, 36);
        int Id = V->GetIntegerField(TEXT("effectId"));
        if (Slots && Id < 0)
            B.Text(FString::FromInt(I + 1), Emblem.X, Emblem.Y, 25, Ink, true);
        else
            SpellMark(B, Emblem, Slots ? Id : Icons[Index], Ink, 22);
        const FString Value = V->GetStringField(TEXT("value")), Reason = V->GetStringField(TEXT("reason"));
        const FString Line = Value.IsEmpty() ? Reason : Value;
        B.Text(V->GetStringField(TEXT("label")), X + 124, Mid - (Line.IsEmpty() ? 0 : 14), Slots ? 22 : 26,
               Enabled ? Ivory : Mute, false, true, 349);
        B.Text(Line, X + 124, Mid + 17, 18, Value.IsEmpty() ? Mix(Ruby, Ivory, .24) : Ink,
               false, false, 348);
        if (Id >= 0)
        {
            B.Gem({X + 481, Mid}, 25, 31, Abyss);
            B.Text(V->GetStringField(TEXT("grade")), X + 481, Mid, 22,
                   Mix(Dye(V->GetIntegerField(TEXT("color"))), Ivory, .33), true);
        }
        if (Slots)
            B.Text(V->GetStringField(TEXT("action")), X + 589, Mid, 18, Pick ? Sun : Mute, true, true, 107);
        double N = 0;
        if (V->TryGetNumberField(TEXT("cost"), N))
            B.Text(Amount(N) + TEXT(" SG"), X + 731, Mid, 20, Pick && Enabled ? Ink : Mute, true, true, 156);
        else if (!Time && !Slots)
            B.Text(TEXT("Choose"), X + 731, Mid, 18, Mute, true);
    }
}

void EmptyLot(Board &B, P At)
{
    B.Light(At, 175, 123, A(Ruby, .13));
    B.Disc(At, 82, Abyss, 72);
    B.Ring(At, 82, Brass, 2, 72);
    Crystal(B, At, 24, 53, .12, Mute, B.Now);
    const P Slash(53, -53);
    B.Stroke(At - Slash, At + Slash, Abyss, 13);
    B.Stroke(At - Slash, At + Slash, Ruby, 5);
    B.Ring(At, 75, Ruby, 4, 72);
}

void Bargain(Board &B, const FString &Phase)
{
    auto &Items = B.L(TEXT("items"));
    const bool Lure = Phase == TEXT("StormLureConfirm");
    const bool Outcome = Phase == TEXT("SigilResult");
    const bool Invoke = Phase == TEXT("InvokeTrialConfirm");
    const bool Undo = Phase == TEXT("SigilRerollConfirm");
    int Id = Lure ? 13 : -1;
    C Tint = Lure ? Green : Invoke ? Ice : Moon;
    const View Item = Items.IsEmpty() ? nullptr : Items[0]->AsObject();
    if (!Lure && Item)
    {
        Id = Item->GetIntegerField(TEXT("effectId"));
        Tint = Mix(Dye(Item->GetIntegerField(TEXT("color"))), Frost, .36);
    }
    const P O(347, 390);
    Orrery(B, O, 192, Tint);
    for (int I = 0; I < 3; I++)
    {
        double Angle = B.Idle * .43 + I * Tau / 3.;
        Crystal(B, O + Ray(Angle) * 126, 14, 29, Angle + Tau * .25, Tint, B.Now + I);
    }
    SpellMark(B, O, Id, Tint, 73);
    Price(B);
    B.Fade(674, 242, 735, 426, Dye(0x132c45), Dye(0x0c1324));
    const bool Alert = Undo || !B.S(TEXT("warning")).IsEmpty();
    B.Frame(674, 242, 735, 426, Alert ? Ruby : Brass);
    const double Slot = B.N(TEXT("slot"));
    FString Heading = Lure       ? TEXT("THE LEVIATHAN")
                      : Slot > 0 ? FString::Printf(TEXT("SIGIL SLOT   %.0f"), Slot)
                                 : TEXT("INVOKE CHALLENGE");
    B.Text(Heading, 1041, 304, 17, Tint, true, true, 605, 161);
    if (Invoke)
    {
        const int Count = int(B.N(TEXT("trialCount"), 3));
        for (int I = 0; I < Count; I++)
        {
            const double Offset = I - (Count - 1) * .5;
            const P Q(1041 + Offset * 167, 446);
            B.Fade(Q.X - 63, Q.Y - 84, 126, 168, Dye(0x2c4665), Abyss);
            B.Frame(Q.X - 63, Q.Y - 84, 126, 168);
            Crystal(B, Q, 24, 53, Offset * .15, Tint, B.Now + Offset);
        }
        if (!Count)
            EmptyLot(B, {1041, 446});
        const FString Offer = Count == 0   ? TEXT("Cancel to keep your Stormglass")
                              : Count == 1 ? TEXT("One trial at full price")
                                           : FString::Printf(TEXT("Choose one of %d trials"), Count);
        B.Text(Offer, 1041, 599, 23, Alert ? Sun : Ivory, true, true, 614);
    }
    else if (Lure)
    {
        if (Alert)
            B.Text(B.S(TEXT("warning")), 1041, 356, 25, Ruby, true, true, 610);
        for (int I = 0; I < Items.Num(); I++)
        {
            const auto Row = Items[I]->AsObject();
            B.Mark(771, (Alert ? 427 : 406) + I * 75, 557, Row->GetStringField(TEXT("label")),
                   Row->GetStringField(TEXT("value")), Alert ? Mute : Green);
        }
        B.Rule(783, 544, 517);
        B.Text(B.S(TEXT("subtitle")), 1041, 609, 20, Ivory, true, true, 621);
    }
    else if (Item)
    {
        B.Text(Item->GetStringField(TEXT("label")), 1041, 383, 33, Ivory, true, true, 614);
        B.Text(Item->GetStringField(TEXT("value")), 1041, 450, 24, Tint, true, true, 609);
        B.Rule(788, 498, 509);
        FString Message = Item->GetStringField(TEXT("grade"));
        if (Outcome && !Item->GetStringField(TEXT("range")).IsEmpty())
            Message += TEXT("    /    ") + Item->GetStringField(TEXT("range"));
        B.Text(Message, 1041, 548, 24, Tint, true, true, 510);
        B.Text(Undo ? TEXT("This will destroy the current sigil.") : TEXT("Etched"), 1041, 608, 21,
               Undo ? Ruby : Green, true, true, 586);
    }
    else
    {
        Crystal(B, {1041, 430}, 58, 89, .1, Tint, B.Now);
        B.Text(B.S(TEXT("title")), 1041, 571, 30, Frost, true);
        B.Text(Amount(B.N(TEXT("cost"))) + TEXT(" Stormglass"), 1041, 622, 20, Sun, true);
    }
}
double CardCenter(int Index, int Count)
{
    return 800. + (Index - (Count - 1) * .5) * 461.;
}

void CardKeys(Board &B)
{
    // The source uses a vertical cursor without wrap, even on this horizontal spread.
    // Show a physical arrow below each reachable card and fade the unavailable keys.
    const auto &Cards = B.L(TEXT("items"));
    const int Cursor = Cards.IndexOfByPredicate(
        [](const auto &Value) { return Value->AsObject()->GetBoolField(TEXT("selected")); });
    TArray<TPair<FString, FString>> Choices;
    TArray<FString> Dim;
    B.Scrolling();
    for (int I = 0; I < Cards.Num(); ++I)
        B.Pick(B.S(TEXT("phase")) == TEXT("SigilPick") ? TEXT("draws") : TEXT("trials"), I, 0,
               CardCenter(I, Cards.Num()) - 195.5, 247, 391, 420);
    auto Direction = [&](int Step, const TCHAR *Key, const TCHAR *Caption) {
        Choices.Add({Key, Caption});
        if (Cursor == INDEX_NONE || !Cards.IsValidIndex(Cursor + Step))
        {
            Dim.Add(Key);
            return;
        }
        const double X = CardCenter(Cursor + Step, Cards.Num()), Y = 722.;
        B.Light({X, Y}, 143, 53, A(Ice, .12));
        B.Fade(X - 88, Y - 23, 176, 46, Dye(0x233c52), Abyss);
        B.Box(X - 88, Y - 23, 176, 1.5, A(Ice, .51));
        B.Box(X - 88, Y + 22, 176, 1.5, Brass);
        const P Arrow(X - (Step < 0 ? 56 : 38), Y), Tip = Arrow + P(0, Step * 11);
        B.Stroke(Arrow - P(0, Step * 10), Tip, Sun, 3.5);
        for (int Side : {-1, 1})
            B.Stroke(Tip + P(-Side, Step), Tip + P(Side * 10, -Step * 10), Sun, 3.5);
        B.Text(Caption, X + 15, Y, 21, Ivory, true, true, 115);
        B.Touch(X - 88, Y - 23, 176, 46, Key);
    };
    for (const auto &Hint : B.L(TEXT("hints")))
    {
        const auto Data = Hint->AsObject();
        const FString Key = Data->GetStringField(TEXT("key"));
        if (Key == TEXT("Up/Down"))
        {
            Direction(-1, TEXT("Up"), TEXT("Previous"));
            Direction(1, TEXT("Down"), TEXT("Next"));
        }
        else
            Choices.Add({Key, Data->GetStringField(TEXT("label"))});
    }
    B.Keys(Choices, Dim);
}

void Fracture(Board &B, const FString &Phase)
{
    const auto &Items = B.L(TEXT("items"));
    const View *Animation = nullptr;
    B.D.TryGetObjectField(TEXT("animation"), Animation);
    const bool Ongoing = Animation && *Animation;
    const bool Sigil = Phase.StartsWith(TEXT("Sigil"));
    const bool Abandon = Phase.Contains(TEXT("Forfeit"));
    const C Ink = Sigil ? Moon : Ice;
    double Progress = Ongoing ? (*Animation)->GetNumberField(TEXT("progress")) : 1.;
    double T = B.Now;
    if (Items.IsEmpty() && !Ongoing && !Abandon && !Sigil)
    {
        EmptyLot(B, {800, 382});
        B.Text(TEXT("No trials available"), 800, 529, 33, Ivory, true);
        B.Text(TEXT("Continue to close the Exchange"), 800, 587, 21, Frost, true);
    }
    else if (Items.IsEmpty() && Ongoing)
    {
        const P O(800, 447);
        Orrery(B, O, 204, Ink);
        for (int I = 0; I < 13; I++)
        {
            double Angle = I * Tau / 13 + T;
            const P Q = O + Ray(Angle) * (156 + 29 * sin(T * 5 + I));
            Crystal(B, Q, 9, 24, Angle + Tau * .25, I % 2 ? Moon : Ink, T + I);
        }
        Crystal(B, O, 58 + 13 * cos(7 * T), 104 + 13 * sin(7 * T), .3 * sin(T * 2.8), Ink, T);
        B.Light(O, 201, 183, A(Frost, .1 + .12 * Progress));
    }
    for (int I = 0; I < Items.Num(); I++)
    {
        const auto Row = Items[I]->AsObject();
        const bool On = !Ongoing && Row->GetBoolField(TEXT("selected"));
        const double Reveal = Row->GetNumberField(TEXT("reveal"));
        const double Grade = Row->GetNumberField(TEXT("gradeReveal"));
        const C Color = Mix(Dye(Row->GetIntegerField(TEXT("color"))), Ivory, .37);
        const double Center = CardCenter(I, Items.Num());
        const double Top = 247 + (On ? -26 : 0) + (1 - Smooth(Reveal)) * 36, W = 391, H = 420;
        const P Mid(Center, Top + 151);
        const double X = Center - W * .5;
        B.Light(Mid, W * .92, H * .89, A(Ink, On ? .28 : .073));
        B.Fade(X, Top, W, H, On ? Dye(0x274560) : Dye(0x19283f), Dye(0x070c1d));
        B.Frame(X, Top, W, H, On ? Sun : Brass);
        B.Light(Mid, W * .54, H * .47, A(Ink, .192));
        B.Text(FString::FromInt(I + 1), Center, Top + 39, 18, On ? Sun : Mute, true);
        FString Name;
        if (!Sigil && Row->TryGetStringField(TEXT("trialKind"), Name) && !Name.IsEmpty())
            B.TrialCrest(Name, Mid, 77, On);
        else if (Sigil && Reveal >= .999)
        {
            B.Medal(Mid, 74, Grade > .9 ? Color : Ink);
            SpellMark(B, Mid, Row->GetIntegerField(TEXT("effectId")), Grade > .9 ? Color : Ink, 45);
        }
        else
        {
            for (int J = 1; J <= 6; J++)
            {
                double A1 = J * Tau / 6. + T * 1.86;
                P Q = Mid + Ray(A1) * 62.;
                Crystal(B, Q, 8, 19, A1, Ink, T + J);
            }
            Crystal(B, Mid, 26, 52, T * .79, Ink, T);
        }
        B.Text(Row->GetStringField(TEXT("label")), Center, Top + 270, 25.5, On ? Ivory : Frost, true, true,
               W - 35);
        B.Rule(X + 41, Top + 303, W - 82);
        if (Sigil)
        {
            B.Text(Row->GetStringField(TEXT("value")), Center, Top + 338, 20, A(Color, Grade), true, true,
                   W - 44);
            B.Text(Row->GetStringField(TEXT("grade")), Center, Top + 381, 25, A(Color, Grade), true);
        }
        else if (On)
            B.Text(TEXT("SELECTED"), Center, Top + 362, 17, Sun, true, true, 247, 138);
        else
            B.Gem({Center, Top + 362}, 9, 15, A(Brass, .74));
        if (On)
        {
            B.Focus({Center, Top + H * .5}, W + 25, H + 25, Sun);
            B.Gem({Center, Top + H + 12}, 22, 20, Sun);
            B.Gem({Center, Top + H + 12}, 18, 16, Abyss);
            B.Star({Center, Top + H + 12}, 14, Sun);
        }
    }
    if (Ongoing)
        B.Gauge(531, 743, 538, 7, Progress, Ink);
    if (Abandon)
    {
        B.Box(0, 154, 1600, 634, A(Coal, .72));
        B.Fade(433, 348, 734, 202, Dye(0x432731), Dye(0x190f1c));
        B.Frame(433, 348, 734, 202, Ruby);
        B.Text(B.S(TEXT("title")), 800, 419, 34, Ruby, true);
        B.Text(B.S(TEXT("warning")), 800, 484, 22, Ivory, true, true, 681);
    }
}
} // namespace

void Board::Exchange()
{
    ExchangeGround(*this);
    const FString Phase = S(TEXT("phase"));
    const View *Report = nullptr, *Change = nullptr;
    if (D.TryGetObjectField(TEXT("surge"), Report) && Report && *Report)
        Settle(*this, *Report);
    else if (Phase == TEXT("Menu") || Phase == TEXT("ChronoSurge") || Phase == TEXT("SigilsList"))
        Services(*this, Phase == TEXT("SigilsList"), Phase == TEXT("ChronoSurge"));
    else if (Phase.EndsWith(TEXT("Rolling")) || Phase.Contains(TEXT("Forfeit")) ||
             Phase == TEXT("SigilPick") || Phase == TEXT("InvokeTrial"))
        Fracture(*this, Phase);
    else
        Bargain(*this, Phase);
    if (D.TryGetObjectField(TEXT("transition"), Change) && Change && *Change)
    {
        const double F = (*Change)->GetNumberField(TEXT("progress"));
        if (F > 0. && F < 1.)
        {
            const bool Push = (*Change)->GetStringField(TEXT("kind")) == TEXT("push");
            double X = Push ? 1600 * (1 - F) : 1600 * F;
            Light({X, 448}, 132, 467, A(Ice, .124 * sin(F * Tau * .5)));
        }
    }
    if (Phase == TEXT("SigilPick") || Phase == TEXT("InvokeTrial"))
        CardKeys(*this);
    else
        Hints();
}
} // namespace Trials

#include "Challenges.h"

namespace Trials
{
namespace
{
const C Furnace = Dye(0xff9139), Ironwork = Dye(0x293344), Fire = Dye(0xff542d);
FString Percent(double Number)
{
    return FString::Printf(TEXT("%.0f%%"), Number);
}
FString Ranks(int Number)
{
    return FString::Printf(TEXT("%d PR"), Number);
}
FString Level(int Number)
{
    return FString::Printf(TEXT("+%d"), Number);
}
} // namespace

void SlotSign(Board &B, P O, int Id, C Ink, double W)
{
    // Each mark is a small relief. Use the same upper-left catchlight
    // and dark cut edge on the character sheet and at the anvil.
    const C Lit = A(Mix(Ink, Ivory, .54), Ink.A), Shadow = A(Mix(Ink, Night, .70), Ink.A);
    auto Pt = [&](double X, double Y) { return O + P(X, Y) * W; };
    auto Bar = [&](double X, double Y, double U, double V, double S) {
        B.Stroke(Pt(X, Y), Pt(U, V), Shadow, S * W);
        B.Stroke(Pt(X - .032, Y - .032), Pt(U - .032, V - .032), Ink, S * W * .74);
    };
    B.Light(O, W * 1.32, W * 1.32, A(Ink, .18));
    switch (Id)
    {
    case 0:
        B.Tri(Pt(-.51, .04), Pt(.965, -.956), Pt(-.33, .205), Ink, Lit, Ivory);
        B.Tri(Pt(-.33, .205), Pt(.965, -.956), Pt(.69, -.125), Shadow, Ink, Ink);
        B.Tri(Pt(-.33, .205), Pt(.69, -.125), Pt(-.17, .37), Shadow, Ink, Shadow);
        B.Stroke(Pt(-.33, .205), Pt(.965, -.956), Lit, W * .069);
        Bar(-.19, .23, -.79, .79, .24);
        Bar(-.78, -.17, .31, .89, .21);
        B.Gem(Pt(-.81, .81), W * .18, W * .23, Ink);
        B.Gem(Pt(-.27, .27), W * .18, W * .22, Lit);
        break;
    case 1:
        for (double S : {-1., 1.})
        {
            const C Face = S < 0 ? Lit : Ink;
            B.Tri(Pt(0, -.34), Pt(.74 * S, -.81), Pt(.56 * S, .34), Face, Lit, Shadow);
            B.Tri(Pt(0, -.34), Pt(.56 * S, .34), Pt(0, .91), Face, Shadow, Ink);
            B.Tri(Pt(S * .75, -.79), Pt(S * 1.13, -.1), Pt(S * .60, -.24), Lit, Ink, Shadow);
            B.Stroke(Pt(S * .04, .28), Pt(S * .48, .09), Shadow, .105 * W);
            B.Stroke(Pt(S * .04, .38), Pt(S * .45, .2), Face, .074 * W);
        }
        B.Gem(O, W * .17, W * .24, Night);
        B.Gem(O, W * .095, W * .15, Lit);
        break;
    case 2:
        B.Disc(Pt(0, -.18), W * .75, Shadow);
        B.Disc(Pt(-.055, -.23), W * .69, Ink);
        B.Light(Pt(-.29, -.57), W * .42, W * .35, Lit, 14);
        for (double S : {-1., 1.})
        {
            B.Tri(Pt(.7 * S, -.42), Pt(.71 * S, .8), Pt(0, .32), Lit, Shadow, Ink);
            B.Stroke(Pt(.68 * S, .69), Pt(.30 * S, .18), Lit, .075 * W);
            B.Stroke(Pt(S * .09, .04), Pt(S * .66, -.16), Night, .18 * W);
        }
        B.Tri(Pt(-.17, -.16), Pt(.17, -.16), Pt(0, .91), Lit, Shadow, Ink);
        B.Gem(Pt(0, -.41), W * .14, W * .39, Lit);
        break;
    case 3:
        for (int I = 0; I < 4; I++)
            Bar(-.51 + I * .33, -.74 - .19 * sin(I * 1.2), -.51 + I * .33, .33, .245);
        B.Tri(Pt(-.96, -.43), Pt(.52, .11), Pt(-.43, .56), Lit, Ink, Shadow);
        B.Tri(Pt(.52, .11), Pt(.48, .56), Pt(-.43, .56), Lit, Ink, Shadow);
        B.Gem(Pt(-.06, .29), W * .18, W * .19, Lit);
        Bar(-.5, .79, .51, .79, .22);
        break;
    case 4:
        B.Tri(Pt(-.74, -.79), Pt(.11, -.69), Pt(-.73, .53), Lit, Ink, Shadow);
        B.Tri(Pt(.11, -.69), Pt(.34, .53), Pt(-.73, .53), Ink, Lit, Shadow);
        B.Tri(Pt(-.55, .48), Pt(.28, .14), Pt(.94, .58), Shadow, Lit, Ink);
        B.Stroke(Pt(-.79, -.78), Pt(.16, -.67), Lit, .165 * W);
        Bar(-.82, .76, .87, .76, .18);
        B.Stroke(Pt(-.68, -.34), Pt(.13, -.21), Night, .13 * W);
        break;
    case 5:
        Bar(-.83, -.82, 0, .02, .158);
        Bar(.83, -.82, 0, .02, .158);
        B.Gem(Pt(0, .35), .61 * W, .7 * W, Ink);
        B.Gem(Pt(0, .35), .44 * W, .53 * W, Night);
        B.Gem(Pt(0, .35), .29 * W, .39 * W, Ink);
        B.Gem(Pt(-.61, -.63), .13 * W, .15 * W, Lit);
        B.Gem(Pt(.61, -.63), .13 * W, .15 * W, Lit);
        break;
    case 6:
        B.Ring(Pt(0, .17), W * .68, Shadow, W * .265);
        B.Ring(Pt(0, .17), W * .71, Ink, W * .164);
        B.Arc(Pt(0, .17), W * .78, 2.4, 3.99, Lit, W * .088, 14);
        B.Gem(Pt(0, -.56), W * .52, W * .51, Ink);
        B.Gem(Pt(0, -.56), W * .33, W * .32, Night);
        B.Gem(Pt(0, -.56), W * .22, W * .21, Ink);
        break;
    }
}

namespace
{
void Firelight(Board &B, const View &Anim, bool Good, bool Bad)
{
    double Shake = Anim->GetNumberField(TEXT("shake"));
    P Q(800 + Shake * 3, 509);
    double TickMs = Anim->GetNumberField(TEXT("tickMs"));
    double Age = FMath::Clamp(1000. * (B.Now - B.History.Change) / TickMs, 0., 1.);
    if (Good || Bad)
    {
        double S =
            (Anim->GetNumberField(TEXT("tick")) + Age) / FMath::Max(1., Anim->GetNumberField(TEXT("total")));
        C Edge = Good ? Sea : Fire;
        const bool Flash = Anim->GetBoolField(TEXT("flash"));
        B.Light(Q, 459, 355, A(Edge, .22 + (Flash ? .18 : .0)));
        for (int I = 0; I < 52; I++)
        {
            double T = FMath::Clamp(S * 1.46 - .008 * I, 0., 1.);
            P At = Q + P((I % 2 ? 1 : -1) * (44 + I % 5 * 47) * T,
                         -T * (165. + (I * 37) % 313) + (Good ? 0. : T * T * 598.));
            B.Star(At, (3 + I % 5) * sin(T * Tau * .5), A(I % 3 ? Edge : Sun, 1. - T));
        }
        return;
    }
    double Tick = Anim->GetNumberField(TEXT("tick"));
    double Glow = Anim->GetNumberField(TEXT("glow"));
    B.Light(Q, 299, 149, A(Furnace, Glow * .49));
    const bool Impact = Anim->GetBoolField(TEXT("impactStart"));
    if (Impact)
        B.Light(Q, 401, 255, A(Ivory, .43 * (1. - .79 * Age)));
    double SparkAge = 0;
    if (!Anim->TryGetNumberField(TEXT("sparkAge"), SparkAge))
        return;
    const double Time = (SparkAge + Age + .33) * TickMs * .001;
    FRandomStream Dice(int(Tick - SparkAge) * 3413);
    for (int I = 0; I < 76; ++I)
    {
        const double Life = Dice.FRandRange(.22, 1.03);
        if (Time > Life)
            continue;
        double D = Dice.FRandRange(.05, 1.57);
        double V = Dice.FRandRange(129., 612.);
        P OriginQ = Q + P(Dice.FRandRange(-52, 52), -11.);
        P Velocity((I % 2 ? 1 : -1) * V * cos(D), -V * sin(D));
        auto Pos = [&](double T) { return OriginQ + Velocity * T + P(0, T * T * 649.); };
        const P At = Pos(Time);
        const double Fade = 1 - Time / Life;
        C Ink = Mix(Fire, Sun, Fade);
        B.Stroke(Pos(FMath::Max(0., Time - .043)), At, A(Ink, Fade), 1.2 + 2.13 * Fade);
        B.Light(At, 14, 14, A(Furnace, .64 * Fade));
        B.Disc(At, 1. + Fade * 1.3, A(Ivory, Fade), 8);
    }
}
} // namespace
void Board::Forge()
{
    const auto &Slots = L(TEXT("slots"));
    const int Current = N(TEXT("cursor"));
    if (!Slots.IsValidIndex(Current))
        return;
    const auto FocusSlot = Slots[Current]->AsObject();
    const FString Phase = S(TEXT("phase"));
    const bool Confirm = Phase == TEXT("Confirming"), Work = Phase == TEXT("Hammering"),
               Good = Phase == TEXT("ResultSuccess"), Bad = Phase == TEXT("ResultFailure"),
               Stopped = Phase == TEXT("Cancelled"), Result = Good || Bad;
    const bool Paid = B(TEXT("tithe")), Max = FocusSlot->GetBoolField(TEXT("maxed"));
    const C Hue = Good ? Green : Bad ? Ruby : Paid && !Stopped ? Sea : Sun;
    const int Old = FocusSlot->GetIntegerField(TEXT("level"));
    double Cost = 0, TithePrice = 0;
    const bool ShowCost = D.TryGetNumberField(TEXT("cost"), Cost);
    const bool Offer = FocusSlot->TryGetNumberField(TEXT("titheCost"), TithePrice);
    const bool TitheAllowed = FocusSlot->GetBoolField(TEXT("canTithe"));
    const View *Anim = nullptr;
    const bool HasMotion = D.TryGetObjectField(TEXT("animation"), Anim);
    Fade(0, 0, 1600, 178, Night, A(Coal, .04));
    Fade(0, 687, 1600, 178, A(Night, 0), Night);
    Box(0, 861, 1600, 39, Night);
    for (int I = 0; I < 77; I++)
    {
        P At(522 + FMath::Fmod(315.47 * I + 14 * sin(Idle * .94 + I), 566.),
             724. - FMath::Fmod(I * 43. + Idle * (13. + I % 9 * 6), 562.));
        Light(At, 7, 9, A(Furnace, .31 + .11 * sin(Idle + I)));
        Disc(At, 1. + I % 2, A(I % 2 ? Sun : Fire, .75), 8);
    }
    Text(TEXT("EQUIPMENT    /    ENHANCEMENT"), 71, 44, 15, Furnace, false, true, 482, 142);
    Text(TEXT("The Soulforge"), 68, 88, 40, Ivory);
    Text(TEXT("PRESTIGE"), 1393, 48, 14, Sun, true, true, 215, 142);
    Text(Ranks(N(TEXT("prestige"))), 1393, 86, 30, Ivory, true, true, 300);
    Rule(65, 127, 1470);

    Fade(76, 172, 409, 561, Dye(0x172333, .97), Dye(0x090f1b, .98));
    Frame(76, 172, 409, 561);
    Text(TEXT("SLOT"), 109, 211, 15, Mute, false, true, 148, 120);
    Text(TEXT("POWER"), 403, 211, 15, Mute, true, true, 130, 120);
    if (!Confirm && !Work && !Result && !Stopped)
        Scrolling();
    for (int I = 0; I < Slots.Num(); I++)
    {
        const auto Item = Slots[I]->AsObject();
        bool Selected = Current == I;
        int LevelNow = Item->GetIntegerField(TEXT("level"));
        double Y = 263. + I * 68.;
        C Ink = Mix(Dye(Item->GetIntegerField(TEXT("color"))), Ivory, .34);
        if (Selected)
        {
            Fade(92, Y - 29, 375, 58, A(Hue, .19), A(Hue, .04));
            Focus({279, Y}, 377, 59, Hue);
        }
        else
            Line(110, Y + 33, 448, Y + 33, A(Brass, .21), 1);
        if (!Confirm && !Work && !Result && !Stopped)
            Pick(TEXT("gear"), I, 0, 92, Y - 29, 375, 58);
        SlotSign(*this, {125, Y}, I, Selected ? Hue : Mute, 16);
        Text(Item->GetStringField(TEXT("name")), 157, Y, 22, Selected ? Ivory : Mute, false, true, 110);
        Text(Level(LevelNow), 300, Y, 22, Ink, true, true, 62);
        Text(TEXT("+") + Percent(Item->GetNumberField(TEXT("bonus"))), 403, Y, 22, Selected ? Ivory : Mute,
             true, true, 92);
    }

    Fade(1115, 172, 411, 561, Dye(0x241f2c, .975), Dye(0x0e1020, .99));
    Frame(1115, 172, 411, 561, Confirm || Result || Stopped ? Hue : Brass);
    const double X = 1145, W = 351;
    const FString Name = FocusSlot->GetStringField(TEXT("name"));
    if (Result)
    {
        const auto &PaidOut = D.GetObjectField(TEXT("result"));
        Text(TEXT("TEMPERING COMPLETE"), X, 222, 15, Hue, false, true, W, 135);
        Text(S(TEXT("title")), X, 275, 36, Hue, false, true, W);
        Wrap(S(TEXT("subtitle")), X, 328, 22, Ivory, W, 29);
        Rule(X, 406, W);
        Mark(X, 450, W, Name, Level(PaidOut->GetIntegerField(TEXT("newLevel"))), Hue);
        Mark(X, 496, W, TEXT("Power"), TEXT("+") + Percent(PaidOut->GetNumberField(TEXT("bonus"))), Ivory);
        Mark(X, 542, W, TEXT("Spent"), Ranks(Cost), Sun);
        Rule(X, 589, W);
        Mark(X, 634, W, TEXT("Attempts"), FString::FromInt(N(TEXT("attempts"))));
        Text(FString::Printf(TEXT("%.0f successful    /    %.0f failed"), N(TEXT("successes")),
                             N(TEXT("failures"))),
             X, 687, 19, Mute, false, false, W);
    }
    else if (Stopped)
    {
        // Quest dropped the whole attempt. A price or a level here would read as a result.
        Text(TEXT("NO CHANGE"), X, 222, 15, Hue, false, true, W, 135);
        Text(S(TEXT("title")), X, 275, 36, Hue, false, true, W);
        Wrap(S(TEXT("subtitle")), X, 328, 22, Ivory, W, 29);
        Rule(X, 406, W);
        Wrap(S(TEXT("warning")), X, 450, 22, Ivory, W, 29);
        Rule(X, 527, W);
        Text(TEXT("Nothing was spent."), X, 572, 22, Green, false, true, W);
    }
    else
    {
        Text(Work      ? TEXT("TEMPERING")
             : Confirm ? TEXT("CONFIRM UPGRADE")
                       : TEXT("PERMANENT SLOT"),
             X, 215, 15, Hue, false, true, W, 128);
        Text(Confirm ? S(TEXT("title")) : Name, X, 264, 29, Ivory, false, true, W);
        if (!Max)
        {
            Text(Level(Old) + TEXT("    →    ") + Level(FocusSlot->GetIntegerField(TEXT("target"))), X, 316,
                 25, Hue);
            Text(TEXT("+") + Percent(FocusSlot->GetNumberField(TEXT("bonus"))) + TEXT("   →   +") +
                     Percent(FocusSlot->GetNumberField(TEXT("nextBonus"))),
                 X + 185, 316, 20, Ivory, false, true, W - 185);
            Rule(X, 357, W);
            if (Offer)
            {
                for (int I = 0; I < 2; I++)
                {
                    const bool Selected = Paid == (I > 0);
                    double Y = 399. + I * 47;
                    const C Ink = Selected ? Hue : I && !TitheAllowed ? Dye(0x8490a0) : Mute;
                    if (Selected)
                        Box(X - 7, Y - 21, W + 14, 42, A(Ink, .114));
                    if (Confirm && (!I || TitheAllowed))
                        Pick(TEXT("tithe"), 0, I, X - 7, Y - 22, W + 14, 44);
                    Gem({X + 8, Y}, 7, 9, Ink);
                    if (!Selected)
                        Gem({X + 8, Y}, 5, 7, Coal);
                    Text(I ? TEXT("Soul Tithe") : TEXT("Standard"), X + 27, Y, 20, Ink, false, true, 156);
                    Text(Ranks(I ? TithePrice : FocusSlot->GetNumberField(TEXT("cost"))), X + 278, Y, 19, Ink,
                         true, true, 135);
                }
            }
            else if (ShowCost)
                Mark(X, 419, W, TEXT("Cost"), Ranks(Cost), Sun);
            Mark(X, 497, W, TEXT("Success"), Percent(N(TEXT("rate")) * 100), Hue);
            Gauge(X, 524, W, 8, N(TEXT("rate")), Hue);
            FString Risk = Paid                   ? TEXT("The tithe guarantees success.")
                           : N(TEXT("rate")) >= 1 ? TEXT("Guaranteed success.")
                           : FocusSlot->GetIntegerField(TEXT("penalty"))
                               ? TEXT("Failure drops the slot to ") +
                                     Level(FocusSlot->GetIntegerField(TEXT("failureLevel"))) + TEXT(".")
                               : TEXT("Failure keeps the current level.");
            Text(Risk, X, 571, 18, Paid || N(TEXT("rate")) >= 1 ? Green : Ruby, false, true, W);
            Rule(X, 609, W);
            if (D.HasTypedField<EJson::Number>(TEXT("after")))
                Mark(X, 650, W, TEXT("Remaining"), Ranks(N(TEXT("after"))), Ivory);
            if (!S(TEXT("warning")).IsEmpty())
                Text(S(TEXT("warning")), X, 690, 18, Ruby, false, true, W);
            else if (Offer && !TitheAllowed)
                Text(TEXT("Not enough PR for Soul Tithe."), X, 690, 17, Mute, false, false, W);
            else if (!Work && Offer && !Confirm)
                Text(TEXT("Choose a mode in the next step."), X, 690, 17, Mute, false, false, W);
        }
        else
        {
            Text(Level(Old), X, 335, 46, Sun);
            Rule(X, 402, W);
            Text(S(TEXT("warning")), X, 452, 22, Green, false, true, W);
            Wrap(TEXT("This bonus applies to every item worn in this slot."), X, 531, 21, Ivory, W, 33);
        }
    }
    if (HasMotion)
        Firelight(*this, *Anim, Good, Bad);
    if (Work && HasMotion)
    {
        const double Span = 398, Left = 800 - Span * .5;
        double Point = (*Anim)->GetNumberField(TEXT("progress"));
        Gauge(Left, 703, Span, 9, Point, Furnace);
        for (auto &K : (*Anim)->GetArrayField(TEXT("strikes")))
        {
            double When = K->AsNumber() / (*Anim)->GetNumberField(TEXT("total"));
            Gem({Left + Span * When, 707}, 9, 14, Point >= When ? Sun : Brass);
            if (Point < When)
                Gem({Left + Span * When, 707}, 6, 9, Coal);
        }
        Text(TEXT("Temper the soul"), 800, 841, 22, Sun, true, true, 650, 68);
    }
    else
    {
        Fade(551, 667, 498, 74, A(Coal, .57), A(Coal, .82));
        Text(Result || Stopped ? S(TEXT("title"))
             : Confirm         ? S(TEXT("subtitle"))
                               : TEXT("PERMANENT POWER"),
             800, 687, 16, Hue, true, true, 449, 135);
        Text(Result || Stopped ? S(TEXT("subtitle"))
             : Confirm         ? Name + TEXT("   /   ") + Ranks(Cost)
                               : TEXT("The slot keeps its bonus when you change gear."),
             800, 720, 18, Ivory, true, false, 466);
        if (Confirm && Offer && !TitheAllowed)
            Keys({{TEXT("Enter"), TEXT("Confirm")},
                  {TEXT("Left/Right"), TEXT("Mode")},
                  {TEXT("Esc"), TEXT("Cancel")}},
                 {TEXT("Left/Right")});
        else if (!Result && !B(TEXT("enabled")))
            Keys({{TEXT("Up/Down"), TEXT("Select")},
                  {TEXT("Enter"), TEXT("Enhance")},
                  {TEXT("Esc"), TEXT("Close")}},
                 {TEXT("Enter")});
        else
            Hints();
    }
    Rule(65, 782, 1470);
}
} // namespace Trials

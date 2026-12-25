#include "Challenges.h"
#include "Enamel.h"

namespace Trials
{
namespace
{
C CrestColor(const FString &ID)
{
    if (ID == TEXT("Snake"))
        return Green;
    if (ID == TEXT("Chess") || ID == TEXT("Go") || ID == TEXT("VaultWarden"))
        return Sea;
    if (ID == TEXT("Gomoku") || ID == TEXT("Morris") || ID == TEXT("Minesweeper"))
        return Dye(0xffb666);
    if (ID == TEXT("RunicLights") || ID == TEXT("FlappyBird"))
        return Sun;
    if (ID == TEXT("Jezzball"))
        return Ruby;
    return Dye(0xd9a6ff);
}

void Crest(Board &B, const FString &ID, P Q, double R, bool Alive)
{
    const C Ink = CrestColor(ID);
    const double T = Alive ? B.Now : 0.;
    auto At = [&](double U, double V) { return Q + P(U, V) * R; };
    QuestEnamel::Stamp(B, Q, R, Ink, Alive);
    if (ID == TEXT("FlappyBird"))
        B.Clockwork(At(.1, .08 * sin(T * 4.)), R / 42, -.11, T);
    else if (ID == TEXT("Chess"))
    {
        for (int I : {-1, 1})
        {
            B.Tri(At(I * .64, -.4), At(0, .16), At(I * .36, .31), Sun, Brass, Ink);
            B.Gem(At(I * .64, -.4), R * .11, R * .16, Ivory);
        }
        B.Gem(At(0, -.16), R * .38, R * .51, Sun);
        B.Disc(At(0, -.57), .14 * R, Ivory);
        B.Stroke(At(-.43, .39), At(.43, .39), Sun, .14 * R);
        B.Stroke(At(-.49, .53), At(.49, .53), Brass, .09 * R);
        B.Gem(At(0, .09), R * .12, R * .2, Sea);
    }
    else if (ID == TEXT("Rune"))
    {
        B.RuneStone(At(0, 0), 3, R * .715);
    }
    else if (ID == TEXT("Sudoku"))
    {
        for (int I = -1; I <= 1; ++I)
            for (int J = -1; J <= 1; ++J)
            {
                const auto Mid = At(.43 * I, .43 * J);
                B.Gem(Mid, R * .18, R * .214, (I + J) % 2 ? Sea : Ink);
            }
    }
    else if (ID == TEXT("RunicShift"))
    {
        for (int I = -1; I <= 1; ++I)
            B.Symbol(At(I * .51, I ? .11 : -.24), I + 2, R * .235);
    }
    else if (ID == TEXT("RunicLights"))
    {
        for (int I = 0; I < 12; ++I)
        {
            double U = I * Tau / 12 + T * .31;
            B.Tri(Q + Ray(U - .33) * R * .38, Q + Ray(U + .33) * R * .38, Q + Ray(U) * R * (I % 2 ? .65 : .8),
                  Sun);
        }
        B.Disc(Q, R * .42, Brass);
        B.Disc(Q, R * .35, Sun);
        B.Star(Q, R * .44, Ivory);
    }
    else if (ID == TEXT("Snake"))
    {
        for (int I = 0; I < 40; ++I)
        {
            const double U = I / 40.;
            const P Mid = At(.293 * sin(8 * U + T * .22), .68 - 1.18 * U);
            B.Disc(Mid, R * (.044 + .12 * U), Mix(Dye(0x127962), Green, U), 14);
            if (I % 6 == 0)
                B.Gem(Mid, R * .061, R * .061, Sun);
        }
        const auto Head = At(.293 * sin(8 + T * .22), -.49);
        B.Gem(Head, R * .28, R * .276, Green);
        B.Disc(Head + P(R * .1, 0), .064 * R, Coal, 10);
        B.Gem(At(.46, .3), R * .17, R * .203, Sun);
    }
    else if (ID == TEXT("Jezzball"))
    {
        B.Stroke(At(-.08, -.83), At(-.08, .83), Brass, .18 * R);
        B.Stroke(At(-.08, -.83), At(-.08, .83), Sun, .055 * R);
        for (int I : {-1, 1})
        {
            auto O = At(.42 * I, .31 * cos(T * 3) * I);
            B.Disc(O, .251 * R, Coal);
            B.Disc(O, .21 * R, Ruby);
            B.Light(O - P(.08 * R), R * .16, R * .16, Ivory);
        }
    }
    else if (ID == TEXT("Minesweeper"))
    {
        B.Stroke(At(-.23, -.68), At(-.23, .57), Sun, R * .104);
        B.Tri(At(-.19, -.55), At(.61, -.3), At(-.19, .15), Ruby, Sun, Ruby);
        B.Gem(At(-.23, -.62), R * .13, R * .153, Sun);
        B.Stroke(At(-.58, .54), At(.22, .54), Brass, R * .12);
    }
    else if (ID == TEXT("Morris") || ID == TEXT("Go") || ID == TEXT("Gomoku"))
    {
        bool Mills = ID == TEXT("Morris");
        if (Mills)
        {
            for (double A0 : {.26, .57})
                for (int I = 0; I < 4; ++I)
                    B.Stroke(Q + Ray((I + .5) * Tau / 4) * R * A0 * 1.4,
                             Q + Ray((I + 1.5) * Tau / 4) * R * A0 * 1.4, Sun, R * .051);
        }
        else
            for (int J = -1; J <= 1; ++J)
            {
                B.Stroke(At(-.67, .44 * J), At(.67, .44 * J), Brass, R * .037);
                B.Stroke(At(.44 * J, -.67), At(.44 * J, .67), Brass, R * .037);
            }
        for (int I = -1; I <= 1; ++I)
        {
            const P Q0 = Mills ? At(I * .56, -.57) : At(I * .44, I * .44);
            B.Disc(Q0, R * .212, Coal);
            B.Disc(Q0, R * .166, Mills ? Sea : ID == TEXT("Go") && I ? Dye(0x24364f) : Ivory);
            B.Light(Q0 - P(.067 * R), R * .1, R * .12, Ivory);
        }
    }
    else if (ID == TEXT("VaultWarden"))
    {
        B.Arc(At(0, -.21), R * .357, UE_DOUBLE_PI, Tau, Sun, R * .152);
        B.Fade(Q.X - R * .51, Q.Y - .24 * R, R * 1.02, R * .79, Sun, Brass);
        B.Disc(At(0, .04), R * .161, Coal);
        B.Gem(At(0, .26), R * .089, R * .196, Night);
    }
    else
    {
        for (int J : {-1, 1})
            B.Gem(At(.405 * J, .057), R * .27, R * .457, Sea);
        B.Gem(At(0, 0), R * .39, R * .81, Ink);
        B.Star(At(-.08, -.29), R * .28, Ivory);
    }
}
} // namespace
void Board::TrialCrest(const FString &ID, P Q, double R, bool Alive)
{
    Crest(*this, ID, Q, R, Alive);
}

void Board::Selection()
{
    const auto &Offers = L(TEXT("offers")), &Tiers = L(TEXT("tiers"));
    const int Index = N(TEXT("index")), Tier = N(TEXT("tier"));
    const bool Detail = B(TEXT("detail"));
    const View Offer = Offers.IsValidIndex(Index) ? Offers[Index]->AsObject() : nullptr;
    const FString ID = Offer ? Offer->GetStringField(TEXT("kind")) : TEXT("");
    Accent = CrestColor(ID);
    Header(Detail ? TEXT("Choose a difficulty") : TEXT("Found along the road"));
    Text(Detail && Offer ? Offer->GetStringField(TEXT("title")) : TEXT("Challenges"), 79, 81, 40, Ivory,
         false, true, 1102);
    Text(TEXT("AVAILABLE"), 1377, 40, 16, Mute, true, true, 232, 135);
    Text(FString::FromInt(Offers.Num()), 1377, 81, 32, Sun, true);
    if (!Offer)
    {
        Text(TEXT("No challenges waiting."), 800, 438, 33, Ivory, true);
        Keys({{TEXT("Esc"), TEXT("Return")}});
        return;
    }
    const int Selected = Index * 10 + (Detail ? Tier + 1 : 0);
    if (!History.Values.Contains(-1) || History.Values.FindRef(-1) != Selected)
    {
        History.Values.Add(-1, Selected);
        History.Ages.Add(-1, Now);
    }
    const double Rise = 1. - Smooth((Now - History.Ages.FindRef(-1)) / .28);
    Scrolling();
    if (!Detail)
    {
        const int Shown = FMath::Min(Offers.Num(), 8),
                  Start = FMath::Clamp(Index - 3, 0, Offers.Num() - Shown);
        const double Step = 73., Y = 456 - (Shown - 1) * Step * .5;
        if (Shown <= 4)
        {
            Rule(103, Y - 72, 491);
            Rule(103, Y + 72 + (Shown - 1) * Step, 491);
        }
        for (int I = 0; I < Shown; ++I)
        {
            const auto &Card = *Offers[I + Start]->AsObject();
            const FString Name = Card.GetStringField(TEXT("kind"));
            const bool On = Index == I + Start;
            const double Cy = Y + I * Step;
            const C Edge = CrestColor(Name);
            Fade(93, Cy - 33, 504, 66, On ? Mix(Edge, Night, .78) : Dye(0x1b283a),
                 On ? Mix(Edge, Night, .91) : Dye(0x0b1322));
            if (On)
            {
                Focus({345, Cy}, 508, 68, Sun);
                Box(92, Cy - 26, 4, 52, Sun);
                Tri({581, Cy - 7}, {592, Cy}, {581, Cy + 7}, Sun);
            }
            Pick(TEXT("offers"), I + Start, 0, 93, Cy - 33, 504, 66, {}, {}, TEXT("Enter"));
            Crest(*this, Name, {134, Cy}, 22., false);
            Text(Card.GetStringField(TEXT("title")), 176, Cy, 21, On ? Ivory : Mute, false, true, 387);
        }
        if (Offers.Num() > Shown)
        {
            const double H = Shown * Step - 6, Heat = H * Shown / Offers.Num();
            Box(614, Y - 33, 3, H, Coal);
            Fade(613, Y - 33 + Start * H / Offers.Num(), 5, Heat, Sun, Brass);
        }
        const P Center(1071, 308 + 8 * Rise);
        Light(Center, 417, 205, A(Accent, .14));
        for (int Sign : {-1, 1})
        {
            for (int J = 0; J < 6; ++J)
            {
                const P Edge = Center + P(Sign * (122. - J * 4), -46 + J * 19);
                const P Tip = Center + P(Sign * (301. - J * 28), -104 + J * 30);
                Tri(Edge, Edge + P(-Sign * 27, 39), Tip, Brass, Night, Mix(Accent, Brass, .38));
                Stroke(Edge, Tip, J == 0 ? Sun : Brass, 2.);
                Stroke(Edge + P(0, 9), FMath::Lerp(Edge, Tip, .84), A(Ivory, .22), 1.4);
            }
        }
        Medal(Center, 119, Accent);
        Crest(*this, ID, Center, 93. + 5 * Rise, true);
        for (int J = 0; J < 22; ++J)
        {
            const double T = FMath::Frac(.317 * J + Idle * .16);
            Star(Center + P((J % 2 ? 1. : -1.) * (143. + J * 7), 115 - T * 221),
                 sin(UE_DOUBLE_PI * T) * (3 + J % 6), Sun);
        }
        Text(Offer->GetStringField(TEXT("title")), 1071, 493, 34, Ivory, true, true, 809);
        const FString Hook = Offer->GetStringField(TEXT("hook"));
        Text(Hook, 1071, 552, 22, Accent, true, false, 824);
        Rule(795, 612, 552);
        Text(TEXT("Inspect the rules and rewards before you accept."), 1071, 671, 21, Mute, true, false);
        Keys({{TEXT("Up / Down"), TEXT("Browse")},
              {TEXT("Enter"), TEXT("Inspect")},
              {TEXT("Esc / Tab"), TEXT("Return")}});
    }
    else
    {
        const P Center(279, 355);
        Medal(Center, 139, Accent);
        Crest(*this, ID, Center, 107, true);
        for (int Sgn : {-1, 1})
        {
            const P Tip = Center + P(0, Sgn * 173);
            Gem(Tip, 12, 23, Brass);
            Gem(Tip, 6, 14, Accent);
        }
        Text(TEXT("ACCEPTING USES THIS OFFER"), 279, 604, 16, Sun, true, true, 355, 93);
        Text(TEXT("Declining removes it."), 279, 643, 20, Mute, true, false);
        const double Top = Wrap(Offer->GetStringField(TEXT("description")), 509, 177, 22, Ivory, 967, 30);
        const double Y = FMath::Max(Top + 19, 352.);
        Rule(509, Y, 967);
        const double Space = (752. - Y) / Tiers.Num();
        for (int I = 0; I < Tiers.Num(); ++I)
        {
            const auto &Option = Tiers[I]->AsObject();
            const bool Active = Tier == I;
            const double Mid = Y + Space * (I + .5);
            const double W = 976;
            const C Hue = Active ? Sun : Mute;
            Fade(505, Mid - Space * .44, W, Space * .88, Active ? Dye(0x56412c) : Dye(0x1e2b40),
                 Active ? Dye(0x242036) : Dye(0x0c1421));
            for (int J = 0; J <= I; ++J)
                Gem({556 + (J - I * .5) * 16, Mid}, 7, 14, Active ? Sun : Brass);
            if (Active)
            {
                Focus({993, Mid}, W + 1, Space * .88, Sun);
                Light({625, Mid}, 191, 45, A(Sun, .08 + Rise * .1));
            }
            Pick(TEXT("tiers"), I, 0, 505, Mid - Space * .44, W, Space * .88);
            FString Extra = Option->GetStringField(TEXT("extra"));
            if (ID == TEXT("FlappyBird") || ID == TEXT("Jezzball"))
                Extra.ReplaceInline(TEXT(" lives"), TEXT(" retries")); // Earlier replay snapshots.
            Text(Option->GetStringField(TEXT("name")), 618, Mid - (Extra.IsEmpty() ? 0 : 14), 24, Hue, false,
                 true, 277);
            Text(Extra, 618, Mid + 16, 17, Mute, false, false, 357);
            FString Cap;
            Option->TryGetStringField(TEXT("rewardCap"), Cap);
            RewardText(Option->GetStringField(TEXT("reward")), 1223, Mid - (Cap.IsEmpty() ? 0 : 13),
                       21, 462, Active ? Ivory : Mute);
            if (!Cap.IsEmpty())
                Text(Cap, 1223, Mid + 26, 17, Sea, true, false, 462);
        }
        Keys({{TEXT("Enter"), TEXT("Accept")},
              {TEXT("Up / Down"), TEXT("Difficulty")},
              {TEXT("D"), TEXT("Decline")},
              {TEXT("Esc / Tab"), TEXT("Back")}});
    }
}
} // namespace Trials

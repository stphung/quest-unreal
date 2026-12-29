#include "Challenges.h"

namespace Trials
{
namespace
{
C Element(int ID)
{
    // Fire, water, earth, light, frost, arcane. Two extra cuts for the tablet.
    static const uint32 Paint[] = {0x173641, 0xff472c, 0x287bf7, 0x42ce65, 0xfbb21c,
                                   0x39efef, 0xbb42ff, 0xff5ca3, 0xd1dceb};
    return Dye(Paint[FMath::Clamp(ID, 0, 8)]);
}
void Bezel(Board &B, P Q, double R, C Ink)
{
    const P Rim[] = {{-.68, -1}, {.68, -1}, {1, -.68}, {1, .68}, {.68, 1}, {-.68, 1}, {-1, .68}, {-1, -.68}};
    const double Shades[] = {.95, .71, .41, .28, .07, .22, .62, .86};
    for (int I = 0; I < 8; ++I)
    {
        const P U = Rim[I] * R, V = Rim[(I + 1) % 8] * R;
        const C Dark = Mix(Ink, Night, .79);
        const C Edge = Mix(Dark, Ink, Shades[I]);
        const C H = Mix(Edge, Ivory, I == 7 || I == 0 ? .42 : I == 1 ? .15 : 0.);
        B.Tri(Q, Q + U, Q + V, Dark, Edge, H);
        B.Quad(Q + U * .77, Q + V * .77, Q + V * .97, Q + U * .97, H);
        B.Stroke(Q + U * .76, Q + V * .76, Mix(Edge, Coal, .4), 1.3);
    }
    B.Light(Q + P(0, R * .46), R * .8, R * .76, A(Ink, .8), 12);
}
} // namespace
// Carved pictograms: the hue, silhouette and cut all identify a sigil.
void Board::Symbol(P Q, int Type, double R, C DyeOverride)
{
    const C Ink = DyeOverride.A > 0 ? DyeOverride : Element(Type);
    Bezel(*this, Q, R, Ink);
    const C Pearl = Mix(Ink, Ivory, .87), Shade = Mix(Ink, Coal, .9);
    for (int Layer = 0; Layer < 2; ++Layer)
    {
        const P M = Q + P(0, (Layer ? -.055 : .043) * R);
        const C Hue = Layer ? Pearl : Shade;
        auto T = [&](double X, double Y) { return M + P(X, Y) * R; };
        auto Tip = [&](P L, P V, P H) { Tri(M + L * R, M + V * R, M + H * R, Hue); };
        switch (Type)
        {
        case 1:
            Disc(T(0, .13), R * .405, Hue, 18);
            Tip({-.32, .12}, {.06, -.66}, {.26, .11});
            Tip({-.38, .23}, {-.45, -.28}, {-.1, 0});
            Tip({.4, .13}, {.41, -.33}, {.1, .1});
            if (Layer)
            {
                Disc(T(.02, .32), R * .19, Mix(Ink, Night, .23), 12);
                Tri(T(-.16, .3), T(-.03, -.12), T(.19, .24), Mix(Ink, Night, .23));
            }
            break;
        case 2:
            Disc(T(0, .18), R * .38, Hue, 20);
            Tip({-.346, .03}, {0, -.59}, {.346, .03});
            if (Layer)
                Arc(T(0, .14), R * .22, .02, 1.62, Ink, R * .11, 10);
            break;
        case 3:
            for (int I = 0; I < 3; I++)
            {
                const P F = Ray(-Tau * .25 + Tau * I / 3), V(-F.Y, F.X);
                Tri(M, M + F * R * .58, M + (F * .175 + V * .243) * R, Hue);
                Tri(M, M + F * R * .58, M + (F * .175 - V * .243) * R, Hue);
                if (Layer)
                    Stroke(M + F * R * .11, M + F * R * .28, Ink, 1.);
            }
            Stroke(M, T(0, .53), Hue, R * .14);
            break;
        case 4:
            for (int I = 0; I < 5; I++)
            {
                double Ang = I * Tau / 5 - Tau / 4;
                Tip(Ray(Ang) * .62, Ray(Ang + .82) * .24, Ray(Ang - .82) * .24);
            }
            Disc(M, R * .225, Hue, 10);
            break;
        case 5:
            for (int I = 0; I < 6; I++)
            {
                double Ang = I * Tau / 6 - Tau / 4;
                const P End = M + Ray(Ang) * R * .4;
                Stroke(M, M + Ray(Ang) * R * .61, Hue, R * .103);
                for (int J : {1, -1})
                    Stroke(End, End + Ray(Ang + J * 1.12) * (.185 * R), Hue, .081 * R);
            }
            break;
        default:
            Ring(M, R * .43, Hue, R * .106, 20);
            Star(M, .34 * R, Hue);
            break;
        }
    }
    Star(Q + P(-.69, -.87) * R, .195 * R, Ivory);
}

void Board::Surge()
{
    const auto &Grid = L(TEXT("grid")), &Clearing = L(TEXT("clearing"));
    const int Rows = Grid.Num(), Cols = Grid[0]->AsArray().Num(), Chain = N(TEXT("chain"));
    const bool Waiting = B(TEXT("waiting")), Danger = B(TEXT("danger"));
    const double Step = 588. / Rows, W = Step * Cols, X = 540 - W * .5, Y = 162.;
    const double RuleY = Y + Step * (N(TEXT("targetRow")) + 1);
    const double Rise = N(TEXT("rise")) / N(TEXT("interval"));
    const double Pulse = .5 + .5 * sin(Idle * 5);
    const C Amethyst = Dye(0xd099ff), Glass = Dye(0x392e52);
    Accent = Danger ? Ruby : Amethyst;
    Header(TEXT("The rising altar"));
    Side(TEXT("Clear every sigil above the gold line."),
         TEXT("Swap the outlined pair, even with one space empty. Match three or more alike across or down."));
    auto Seat = [&](double Row, double Column) { return P(X + (Column + .5) * Step, Y + (Row + .5) * Step); };
    // Concentric astrolabe, with the two counterweights tracking the next rise.
    const P Hub(540, 452);
    Light(Hub, 481, 367, A(Amethyst, .10));
    for (int I = 0; I < 4; ++I)
    {
        const double R = 327 + I * 6;
        for (double Axis : {0., Tau * .5})
            Arc(Hub, R, Axis - 1.2, Axis + 1.2, A(Brass, I == 0 || I == 3 ? .56 : .22), I == 2 ? 2 : 1, 68);
    }
    for (int I = 0; I < 84; I++)
    {
        const double U = Tau * I / 84 + Idle * .026;
        if (FMath::Abs(sin(U)) > .8)
            continue;
        Stroke(Hub + Ray(U) * 328, Hub + Ray(U) * (I % 7 ? 335. : 343.), A(Sun, I % 7 ? .31 : .74),
               I % 7 ? 1.2 : 2.4);
    }
    for (int Sign : {-1, 1})
    {
        const double SideX = 540 + Sign * (W * .5 + 37);
        Fade(SideX - 13, 196, 26, 522, Glass, Coal);
        Box(SideX - 12, 200, 24, 510, Coal);
        for (int J : {-1, 1})
        {
            Line(SideX + J * 14, 182, SideX + J * 14, 724, Brass, 3);
            Line(SideX + J * 11, 182, SideX + J * 11, 724, Mix(Brass, Night, .49), 3);
        }
        Fade(SideX - 8, 709 - Rise * 507, 16, Rise * 507, Accent, Mix(Accent, Glass, .7));
        Gem({SideX, 709 - Rise * 507}, 9, 13, Accent);
        for (int I = 0; I < 2; I++)
        {
            const P End(SideX, 193 + I * 527);
            Medal(End, 24, Glass);
            Gem(End, 10, 16, Accent);
        }
    }
    Fade(X, Y, W, 588, Dye(0x151126), Dye(0x071321));
    for (int I = 0; I < Rows; ++I)
        for (int J = 0; J < Cols; ++J)
        {
            const P Q = Seat(I, J);
            C Ink = I > N(TEXT("targetRow")) ? Dye(0x194142) : Glass;
            const double V = .22 + .07 * ((I + J) % 2);
            Fade(Q.X - Step * .5 + .75, Q.Y - Step * .5 + .75, Step - 1.5, Step - 1.5, A(Ink, V + .28),
                 A(Ink, V));
            Gem(Q, 2, 3, A(Mute, .19));
        }
    if (Danger)
        Fade(X, Y, W, Step * 2, A(Ruby, .23 + Pulse * .17), A(Ruby, 0));
    for (int I = 0; I < Rows; I++)
        for (int J = 0; J < Cols; J++)
        {
            const P Q = Seat(I, J);
            const int Type = Grid[I]->AsArray()[J]->AsNumber();
            const bool Flash = Clearing[I]->AsArray()[J]->AsBool();
            const int ID = I * Cols + J;
            if (Flash && !History.Values.FindRef(ID))
                History.Ages.Add(ID, Now);
            History.Values.Add(ID, Flash);
            if (Type)
            {
                const double T = Flash ? Now - History.Ages.FindRef(ID) : 0.;
                const double Power = .5 + .5 * cos(T * 24);
                Symbol(Q, Type, Step * .454,
                       Flash ? Mix(Element(Type), Ivory, .15 + .56 * Power) : C::Transparent);
                if (Flash)
                {
                    Light(Q, Step * .8, Step * .8, A(Element(Type), .22 + .3 * Power));
                    for (int K = 0; K < 5; K++)
                    {
                        const double U = FMath::Frac(T * 2.3 + K * .237);
                        Star(Q + Ray(K * 1.256 + I + J) * (.28 + U * .57) * Step, (1 - U) * 8,
                             K % 2 ? Ivory : Sun);
                    }
                }
            }
        }
    for (const auto &V : L(TEXT("paths")))
    {
        const auto &Path = V->AsArray();
        const double From = Path[1]->AsNumber(), To = Path[3]->AsNumber();
        const P Begin = Seat(From, Path[2]->AsNumber()), End = Seat(To, Path[4]->AsNumber());
        const double Alpha = N(TEXT("t")), T = From < To ? Alpha * Alpha : Smooth(Alpha);
        P Q = FMath::Lerp(Begin, End, T);
        if (From == To)
            Q.Y += (Begin.X < End.X ? -1 : 1) * sin(Alpha * UE_DOUBLE_PI) * 8;
        if (From >= Rows)
            Q.Y = FMath::Lerp(Y + 588., End.Y, T);
        const int Type = Path[0]->AsNumber();
        Stroke(FMath::Lerp(Q, Begin, .31), Q, A(Element(Type), .31), Step * .65);
        Symbol(Q, Type, Step * .454 * (From >= Rows ? T : 1.));
    }
    Frame(X, Y, W, 588);
    Light({540, RuleY}, 265, 14, A(Sun, .31 + Pulse * .15));
    for (int Sign : {-1, 1})
    {
        const P Q(540 + Sign * (W * .5 + 62), RuleY);
        Tri(Q + P(0, -14), Q - P(25 * Sign, 0), Q + P(0, 14), Brass, Sun, Brass);
        Line(Q.X, RuleY, 540, RuleY, Coal, 6);
        Line(Q.X, RuleY, 540, RuleY, Sun, 2);
    }
    const P Cursor = Pair(TEXT("cursor"));
    const P Q = Seat(Cursor.X, Cursor.Y + .5);
    // Live boards publish the phase and input availability. Older replays
    // have only the path directions and the cells flashing before a clear.
    FString Motion = S(TEXT("motion"));
    if (!D.HasField(TEXT("motion")))
    {
        if (L(TEXT("paths")).Num())
        {
            const auto &Path = L(TEXT("paths"))[0]->AsArray();
            const double From = Path[1]->AsNumber(), To = Path[3]->AsNumber();
            Motion = From == To ? TEXT("Swap") : From < To ? TEXT("Fall") : TEXT("Rise");
        }
        else
            for (const auto &LineCells : Clearing)
                for (const auto &Cell : LineCells->AsArray())
                    if (Cell->AsBool())
                        Motion = TEXT("Clear");
    }
    bool Raise = Motion.IsEmpty();
    D.TryGetBoolField(TEXT("canRaise"), Raise);
    const auto &Row = Grid[int(Cursor.X)]->AsArray();
    const bool HasLeft = Row[int(Cursor.Y)]->AsNumber() != 0;
    const bool HasRight = Row[int(Cursor.Y) + 1]->AsNumber() != 0;
    bool CanSwap = Raise && (HasLeft || HasRight);
    D.TryGetBoolField(TEXT("canSwap"), CanSwap);
    const bool Finished = !S(TEXT("outcome")).IsEmpty();
    const bool Notice = D.HasField(TEXT("alert"));
    const bool LastAttempt = !Finished && N(TEXT("lives")) == 1;
    // Quest warns at row 1. An occupied row 0 is the distinct point at
    // which the next automatic or manual rise costs an attempt. Use only
    // visible, settled sigils, never the destination of an animation.
    const bool Live = !Waiting && !Finished && !B(TEXT("forfeit"));
    const auto &Top = Grid[0]->AsArray();
    const bool AtRim = Live && Raise && Top.ContainsByPredicate([](const auto &Cell) {
        return Cell->AsNumber() > 0;
    });
    if (Live && Raise)
        History.PreviousBoard = History.Last;
    if (AtRim)
    {
        for (int I = 0; I < Top.Num(); ++I)
            if (Top[I]->AsNumber() > 0)
            {
                const P Rim(Seat(0, I).X, Y - 18);
                Light(Rim, 25, 15, A(Ruby, .22 + Pulse * .29));
                Tri(Rim - P(9, 6), Rim + P(9, -6), Rim + P(0, 6), Ruby, Ruby, Sun);
                Stroke(Rim - P(10, 7), Rim + P(10, -7), A(Ivory, .56 + Pulse * .4), 2);
            }
    }
    // The original retry immediately replaces the entire stack. Break
    // the old rim sigils into sparks while the new board is already ready.
    const double Burst = (Now - History.Lost) / .44;
    if ((Waiting || Finished) && History.PreviousBoard && Burst >= 0 && Burst < 1)
    {
        const auto &Previous = History.PreviousBoard->GetArrayField(TEXT("grid"))[0]->AsArray();
        for (int I = 0; I < Previous.Num(); ++I)
        {
            const int KindAtRim = int(Previous[I]->AsNumber());
            if (!KindAtRim)
                continue;
            const P Base(Seat(0, I).X, Y + 3.);
            Light(Base, 47, 48, A(Ruby, .65 * (1. - Burst)));
            for (int K = -2; K <= 2; ++K)
            {
                const P Tip = Base + P(K * 12., -31. + abs(K) * 8.) * sqrt(Burst);
                Stroke(Tip + P(-K * 2.5, 7.) * (1. - Burst), Tip,
                       A(K % 2 ? Ivory : Element(KindAtRim), 1. - Burst), 3.);
            }
        }
    }
    if (!Finished)
    {
        const C Edge = (Waiting || CanSwap) && !Notice ? Ivory : Mute;
        Focus(Q, Step * 2 + 3, Step + 3, Edge);
        // A single arrow points into the vacant space. Two arrows trade
        // places. Keep the badge off the gold line and out of the symbols.
        if (CanSwap && !Waiting && !Notice)
        {
            const double SideY = Cursor.X == N(TEXT("targetRow")) + 1 ? 1. : -1.;
            const P Center = Q + P(0, SideY * Step * .51);
            const double Span = 14. + 2. * Pulse;
            Ellipse(Center, 23., 9., Coal, 20);
            Stroke(Center - P(Span - 4., 0), Center + P(Span - 4., 0), Ivory, 2.5);
            for (int Sign : {-1, 1})
            {
                if (Sign > 0 ? !HasLeft : !HasRight)
                    continue;
                const P Tip = Center + P(Sign * (Span + 1), 0);
                Tri(Tip, Tip - P(Sign * 8, 5.4), Tip - P(Sign * 8, -5.4), Ivory);
            }
        }
    }
    if (History.Values.FindRef(-1) != Chain)
    {
        History.Values.Add(-1, Chain);
        History.Ages.Add(-1, Now);
    }
    const double Pop = Chain > 0 ? 1. - Smooth((Now - History.Ages.FindRef(-1)) / .32) : 0.;
    for (int Sign : {-1, 1})
    {
        const P Badge(540 + Sign * 317, 425);
        const bool Left = Sign < 0;
        const C LightColor = Left ? Sun : Accent;
        Medal(Badge, 78 + (!Left ? Pop * 9 : 0), LightColor);
        if (!Left && Chain > 1)
            for (int J = 0; J < 12; ++J)
            {
                Star(Badge + Ray(J * Tau / 12 + Idle * .47) * (88 + 12 * cos(J + Idle * 6)), 4 + 4 * Pop,
                     Ivory);
            }
        const FString Count = Chain ? FString::Printf(TEXT("x%d"), Chain) : TEXT("-");
        Text(Left ? FString::FromInt(N(TEXT("above"))) : Count, Badge.X, Badge.Y - 10,
             45 + (!Left ? Pop * 10 : 0), LightColor, true);
        Text(Left ? TEXT("ABOVE") : TEXT("CHAIN"), Badge.X, Badge.Y + 28, 14, Mute, true, true, 106, 105);
    }
    Text(LastAttempt ? TEXT("LAST ATTEMPT") : TEXT("ATTEMPTS"), 907, 42, 16,
         LastAttempt ? Ruby : Mute, false, true, 154, 106);
    Lives(929, 82);
    Mark(1074, 424, 404, TEXT("Sigils cleared"), FString::FromInt(N(TEXT("cleared"))), Sun);
    Mark(1074, 465, 404, TEXT("Matches"), FString::FromInt(N(TEXT("matches"))), Ivory);
    Mark(1074, 506, 404, TEXT("Best chain"),
         N(TEXT("peak")) ? FString::Printf(TEXT("x%.0f"), N(TEXT("peak"))) : TEXT("-"), Accent);
    Rule(1074, 541, 411);
    Text(TEXT("NEXT ROW"), 1074, 576, 16, Mute, false, true, 190, 127);
    const double Remaining = FMath::Max(0., (N(TEXT("interval")) - N(TEXT("rise"))) / 1000.);
    const bool Paused = Waiting || !Motion.IsEmpty() || Finished || B(TEXT("forfeit"));
    Text(Paused ? TEXT("Paused") : FString::Printf(TEXT("%.1f s"), Remaining), 1410, 576, 22, Accent, true);
    Gauge(1074, 602, 408, 9, Rise, Accent);
    const auto &Next = L(TEXT("next"));
    for (int I = 0; I < Next.Num(); ++I)
        Symbol({1128. + I * 60, 662}, Next[I]->AsNumber(), 26);
    const bool Restart = N(TEXT("lives")) < N(TEXT("maxLives"));
    // An alert consumes Space before the well sees the key. Leave
    // the actual rise clock visible, but don't invite a swap yet.
    if (!Finished && !Notice && !B(TEXT("forfeit")))
    {
        const FString Activity =
            Waiting && LastAttempt   ? TEXT("Overflow. Space for your last attempt.")
            : Waiting && Restart      ? TEXT("Overflow. Try again.")
            : Waiting                 ? TEXT("Aim before the rows start rising")
            : AtRim && LastAttempt    ? TEXT("The next rise ends the challenge!")
            : AtRim                   ? TEXT("The next rise costs an attempt!")
            : Motion == TEXT("Swap")  ? TEXT("Swapping sigils")
            : Motion == TEXT("Rise")  ? TEXT("A new row rises")
            : Motion == TEXT("Clear") ? (Chain > 1 ? TEXT("Chain reaction!") : TEXT("Clearing sigils"))
            : Motion == TEXT("Fall")  ? TEXT("Sigils falling")
            : Danger                  ? TEXT("Keep the top row clear!")
            : !CanSwap                 ? TEXT("Move onto a sigil")
            : HasLeft != HasRight      ? TEXT("Swap into the empty space")
                                       : TEXT("Ready to swap");
        Text(Activity, 1278, 731, 21, Waiting ? Sun : Accent, true, true, 411);
    }
    if (Waiting)
        Field(X, Y, W, Step * Rows, QuestControls::FTarget::EKind::Button);
    else if (Playable())
    {
        if (auto *Screen = QuestControls::FScreen::Painting())
            Screen->Repeat(true, true);
        // The pair starts at the square under the pointer. The last column
        // belongs to the pair before it.
        for (int Line = 0; Line < Rows; ++Line)
            for (int Col = 0; Col < Cols; ++Col)
            {
                const int First = FMath::Min(Col, Cols - 2);
                const P At = Seat(Line, Col) - P(Step * .5);
                if (Pick(TEXT("square"), Line, First, At.X, At.Y, Step, Step, TEXT("SpaceBar")).Over)
                    Focus(Seat(Line, First + .5), Step * 2, Step, Sun);
            }
    }
    if (Waiting)
        Keys({{TEXT("Space"), Restart ? TEXT("Retry") : TEXT("Start")},
              {TEXT("Arrows"), TEXT("Move")}});
    else
    {
        TArray<FString> Unavailable;
        if (!CanSwap)
            Unavailable.Add(TEXT("Space"));
        if (!Raise)
            Unavailable.Add(TEXT("R"));
        Keys({{TEXT("Space"), TEXT("Swap")},
              {TEXT("Arrows"), TEXT("Move")},
              {TEXT("R"), AtRim ? TEXT("Raise anyway") : TEXT("Raise row")}}, Unavailable);
    }
}
} // namespace Trials

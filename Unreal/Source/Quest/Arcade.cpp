#include "Challenges.h"

namespace Trials
{
void Board::Serpent()
{
    Accent = Green;
    Header(TEXT("Trail of the old gods"));
    Side(TEXT("Collect the golden runes."),
         TEXT("Turn to avoid the walls and your own scales as the serpent grows."));
    const int Cols = N(TEXT("w")), Rows = N(TEXT("h"));
    const double Step = 590. / Rows, X = 539. - Step * Cols * .5, Y = 161.;
    auto Cell = [&](int I, int J) { return P(X + (I + .5) * Step, Y + (J + .5) * Step); };
    const C Tile = Dye(0x173438), Dark = Dye(0x0d2026), Jade = Dye(0x26937a);
    // Carved twin serpents each coil around a burning censer.
    for (int Sign : {-1, 1})
    {
        const P Base(539 + Sign * 385, 628);
        const C Verdigris = Dye(0x24565a);
        auto Twist = [&](double T) { return Base + P(Sign * 36 * sin(T * Tau * 1.4), -315 * T); };
        const double Shine = (.5 + .5 * sin(3 * Idle));
        // Each scale is indexed along the curve, with one common dorsal
        // ridge and dark undercuts on the trailing edge.
        for (int I = 0; I < 75; ++I)
        {
            const double T = I / 75.;
            Stroke(Twist(T), Twist(T + 1. / 75.), Coal, 36.);
            Disc(Twist(T), 18, Coal, 12);
        }
        for (int I = 0; I < 38; ++I)
        {
            const double U = I / 38.;
            P O = Twist(U);
            P T = (Twist(U + .006) - Twist(U - .006)).GetSafeNormal();
            P Across(-T.Y, T.X);
            double R = 15. + 3. * sin(U * 4.2);
            const C Ore = I % 8 == 2 ? Brass : Verdigris;
            const C Ridge = I % 8 == 2 ? Sun : Dye(0x55a08b);
            for (int S : {-1, 1})
            {
                P Spoke = Across * S * R;
                P A0 = O - T * 10, B0 = O + Spoke - T * 2, D0 = O + Spoke + T * 13;
                Tri(A0, B0, O + T * 14, Ore, S < 0 ? Ridge : Mix(Ore, Coal, .39), S < 0 ? Ridge : Ore);
                Tri(B0, D0, O + T * 14, Ore, Mix(Ore, Coal, .52), Ridge);
                Stroke(A0, B0, Coal, 2.2);
                Stroke(A0 + T * 2.1, B0 + T * 2.1, A(Ridge, S < 0 ? .91 : .5), 1.4);
                Stroke(B0, D0, Coal, 1.5);
            }
            if (I % 2 == 1)
                Gem(O, 4, 6, I % 8 == 1 ? Sun : Jade);
        }
        const P Head = Twist(1);
        auto Mask = [&](double U, double V) { return Head + P(Sign * U, V); };
        // Twin cobra hoods face the playfield.
        for (int S : {-1, 1})
        {
            Tri(Mask(4, -82), Mask(S * 44, 22), Mask(-6, 64), Coal);
            for (int J = 0; J < 6; ++J)
            {
                const double BandY = -47. + J * 17.;
                const double W = 47. - abs(3 - J) * 5.;
                P H = Mask(S * W, BandY - 19);
                Tri(Mask(0, BandY + 26), H, Mask(S * (W - 4), BandY + 20),
                    J % 2 ? Verdigris : Mix(Jade, Coal, .43), Brass, Coal);
                Stroke(Mask(0, BandY + 26), H, J % 3 ? Verdigris : Brass, 2.6);
            }
        }
        Tri(Mask(-24, -31), Mask(0, -91), Mask(22, -28), Brass, Sun, Verdigris);
        Gem(Mask(0, -54), 10, 18, Coal);
        Gem(Mask(0, -54), 6, 12, Green);
        Quad(Mask(21, -36), Mask(-15, -48), Mask(-49, -9), Mask(4, 12), Coal);
        Tri(Mask(-47, -16), Mask(-14, -46), Mask(14, -30), Jade, Verdigris, Brass);
        Tri(Mask(-13, -21), Mask(14, -35), Mask(-4, 0), Verdigris, Jade, Coal);
        Tri(Mask(-48, -9), Mask(-17, -20), Mask(-19, -6), Verdigris, Jade, Brass);
        Tri(Mask(-40, -8), Mask(-29, -6), Mask(-35, 11), Ivory, Brass, Ivory);
        Stroke(Mask(-32, 7), Mask(-2, 10), Brass, 3);
        Light(Mask(-13, -26), 21, 19, A(Green, .44 + .22 * Shine));
        Gem(Mask(-13, -26), 11, 8, Coal);
        Gem(Mask(-13, -26), 9, 6, Green);
        Gem(Mask(-13, -26), 2, 4, Coal);
        Star(Mask(-16, -28), 3, Ivory);
        Fade(Base.X - 18, Base.Y - 45, 36, 113, Dye(0x493b34), Night);
        for (int I = 0; I < 3; ++I)
            Box(Base.X - 25 - I * 4, Base.Y + 39 + 10 * I, 50 + I * 8, 6, Dye(0x91613a));
        Quad(Base - P(41, 59), Base + P(41, -59), Base + P(24, -17), Base + P(-24, -17), Brass);
        Box(Base.X - 43, Base.Y - 60, 86, 7, Sun);
        Light(Base + P(0, -82), 99, 136, A(Green, .22 + .2 * Shine));
        for (int I = -2; I <= 2; ++I)
        {
            const P Ember = Base + P(I * 11, -61);
            const P Tip = Ember + P(8 * sin(7 * Idle + I), -75 + I * I * 9 + 9 * sin(I + Idle * 9));
            Tri(Ember - P(11, 0), Ember + P(11, 0), Tip, Ivory, Green, A(Sea, .22));
        }
    }
    Box(X, Y, 590, 590, Coal);
    for (int J = 0; J < Rows; ++J)
        for (int I = 0; I < Cols; ++I)
        {
            const P Q = Cell(I, J) - P(Step * .5 - .5);
            const double V = .14 + .06 * sin(I * 71.94 + J * 13.1) + .16 * ((I + J) % 2);
            Fade(Q.X, Q.Y, Step - 1, Step - 1, Mix(Dark, Tile, V + .26), Mix(Dark, Tile, V));
            if (I % 4 == 1 && J % 4 == 1)
                Gem(Cell(I, J), 1.7, 1.7, A(Jade, .25));
        }
    Frame(X, Y, 590, 590);
    const auto &Target = L(TEXT("food"));
    const P Prize = Cell(Target[0]->AsNumber(), Target[1]->AsNumber());
    const bool Finished = !S(TEXT("outcome")).IsEmpty();
    // Anchor the pickup burst at the rune that disappeared. It should not
    // chase the head through several turns on the faster boards.
    if (History.PreviousBoard != History.Last)
    {
        if (History.PreviousBoard && N(TEXT("score")) > History.PreviousBoard->GetNumberField(TEXT("score")))
        {
            const auto &Taken = History.PreviousBoard->GetArrayField(TEXT("food"));
            // On the last pickup Quest keeps the food at the head.
            // This also locates the burst when a replay cuts to victory.
            History.Pickup =
                S(TEXT("outcome")) == TEXT("Win") ? Prize : Cell(Taken[0]->AsNumber(), Taken[1]->AsNumber());
        }
        History.PreviousBoard = History.Last;
    }
    const double TakenAge = (Now - History.Pulse) / .38;
    if (TakenAge >= 0. && TakenAge < 1.)
    {
        const P Q = History.Pickup;
        const double T = Smooth(TakenAge);
        Ring(Q, 9 + 25 * T, A(Sun, .7 * (1 - T)), 2);
        for (int I = 0; I < 8; ++I)
            Star(Q + Ray(I * Tau / 8. + T * .3) * (13 + T * 32), (I % 2 ? 5 : 8) * (1 - T), Sun);
    }
    if (S(TEXT("outcome")) != TEXT("Win"))
    {
        const double Flash = .5 + .5 * cos(Idle * 5);
        Light(Prize, 52, 52, A(Sun, .31 + Flash * .18));
        Ring(Prize, 12 + Flash * 6, A(Sun, .74 - .54 * Flash), 1.4, 18);
        Gem(Prize, 10, 13, Brass);
        Gem(Prize, 8, 11, Dye(0xff8c24));
        Star(Prize + P(0, -1), 7 + Flash * 2, Ivory);
    }
    const auto &Segments = L(TEXT("body"));
    TArray<P> Chain;
    for (const auto &Segment : Segments)
    {
        const auto &XY = Segment->AsArray();
        Chain.Add(Cell(XY[0]->AsNumber(), XY[1]->AsNumber()));
    }
    // The head is at the authoritative cell immediately. Smooth the tail
    // between the last two occupied cells as the movement clock advances.
    if (Chain.Num() > 1 && !B(TEXT("waiting")) && S(TEXT("outcome")).IsEmpty())
        Chain.Last() = FMath::Lerp(Chain.Last(), Chain[Chain.Num() - 2],
                                   .8 * Smooth(N(TEXT("elapsed")) / N(TEXT("interval"))));
    for (int Pass = 0; Pass < 2; ++Pass)
        for (int I = Chain.Num() - 1; I >= 0; --I)
        {
            const P Q = Chain[I];
            const double U = I / double(Chain.Num());
            const double R = (I == Chain.Num() - 1 ? .22 : .45 - .09 * U) * Step;
            const C Body = Mix(Dye(0x41e998), Dye(0x067c7f), U);
            const C Ink = Pass ? Body : Coal;
            const double Thickness = Pass ? R : R + 2;
            if (I > 0)
                Stroke(Q, Chain[I - 1], Ink, 2 * Thickness);
            Disc(Q, Thickness, Ink, 16);
            if (Pass)
            {
                Light(Q - P(1, 3), R, R, A(Ivory, .58), 12);
                // Only pickups have gold facets. A cool chevron follows
                // the curve of each scale, pointing toward the head.
                if (I > 0)
                {
                    const P F = (Chain[I - 1] - Q).GetSafeNormal(), V(-F.Y, F.X);
                    const C Edge = I % 4 ? Jade : Sea;
                    for (int Sign : {-1, 1})
                    {
                        const P Tip = Q + V * (Sign * R * .78) - F * (.24 * R);
                        Tri(Q + F * (.29 * R), Tip, Q - F * (.45 * R), Edge, A(Jade, .61), A(Coal, .35));
                        Stroke(Tip, Q + F * (.29 * R), A(Green, .67), 1.2);
                    }
                }
            }
        }
    if (Chain.Num())
    {
        const P Head = Chain[0];
        // Turn the eyes and tongue immediately toward an accepted input.
        // The body stays in the exact cells occupied by Quest.
        const P Direction = Pair(TEXT("direction"));
        const P Queued = Pair(TEXT("nextDirection"), Direction);
        const bool Turning = !Finished && !B(TEXT("waiting")) && Queued != Direction;
        const P F = Turning ? (Direction + Queued * .77).GetSafeNormal() : Direction;
        const P SideAxis(-F.Y, F.X);
        const double R = Step * .47;
        const double Fork = sin(Idle * 20.);
        auto Mask = [&](double U, double V) { return Head + (F * U + SideAxis * V) * R; };
        if (!Finished)
            for (int J : {-1, 1})
                Stroke(Mask(.83, 0), Mask(1.46 + .19 * Fork, J * .21), Ruby, 1.8);
        Disc(Head, R * 1.04, Coal, 24);
        Disc(Head, R * .87, Jade, 22);
        Disc(Mask(.42, 0), R * .61, Green, 18);
        for (int J : {-1, 1})
        {
            const P Flare = Mask(-.86, J * .88);
            Tri(Mask(.42, J * .62), Flare, Mask(-.69, 0), Sea, Jade, Green);
            Stroke(Flare, Mask(-.44, J * .35), A(Ivory, .66), R * .12);
            const P Eye = Mask(.28, J * .57);
            Disc(Eye, R * .35, Coal, 14);
            Disc(Eye + F * (R * .08), R * .18, Ivory, 10);
        }
        if (Turning)
        {
            const P Normal(-Queued.Y, Queued.X);
            const P Tip = Head + Queued * (R * 1.39);
            for (int J : {-1, 1})
                Stroke(Tip, Tip - Queued * (R * .34) + Normal * (J * R * .43), Ivory, 2.2);
        }
        if (Finished && S(TEXT("outcome")) == TEXT("Loss") && !B(TEXT("forfeit")))
        {
            // The fatal step changes direction but leaves the head on the
            // previous cell. Mark the actual wall or scale it ran into.
            const P Next = Head + Direction * Step;
            const bool Wall =
                Next.X < X || Next.X >= X + Step * Cols || Next.Y < Y || Next.Y >= Y + Step * Rows;
            const P Hit = Wall ? Head + Direction * (.5 * Step) : Next;
            Light(Hit, 3.4 * R, 3.4 * R, A(Ruby, .65));
            if (Wall)
            {
                Stroke(Hit - SideAxis * Step, Hit + SideAxis * Step, Coal, 8.);
                Stroke(Hit - SideAxis * Step, Hit + SideAxis * Step, Ruby, 5.);
                Gem(Hit, 5., 5., Ivory);
            }
            else
            {
                Ring(Hit, R, Coal, 6.);
                Ring(Hit, R, Ruby, 3.);
                for (int S : {-1, 1})
                {
                    const P Cross = P(1., S) * (R * .42);
                    Stroke(Hit - Cross, Hit + Cross, Coal, 4.);
                    Stroke(Hit - Cross, Hit + Cross, Ivory, 2.);
                }
            }
            const double T = (Now - History.End) / .38;
            if (History.Start != History.End && T >= 0 && T < 1)
                for (int I = -4; I <= 4; ++I)
                {
                    const P Away = -Direction * cos(I * .37) + SideAxis * sin(I * .37);
                    const P Tip = Hit + Away * (R * (1.3 + sqrt(T) * (I % 2 ? 3. : 2.)));
                    Stroke(Tip - Away * (R * (1 - T)), Tip, A(I % 2 ? Sun : Ruby, 1 - T), 2.4);
                }
        }
    }
    Mark(1074, 476, 413, TEXT("Runes"),
         FString::Printf(TEXT("%.0f / %.0f"), N(TEXT("score")), N(TEXT("target"))), Sun);
    Gauge(1075, 509, 408, 11, N(TEXT("score")) / N(TEXT("target")), Green);
    Mark(1074, 579, 413, TEXT("Length"), FString::FromInt(Chain.Num()));
    Mark(1074, 631, 413, TEXT("Step time"), FString::Printf(TEXT("%.0f ms"), N(TEXT("interval"))));
    Rule(1074, 680, 409);
    if (!Finished && !D.HasField(TEXT("alert")) && !B(TEXT("forfeit")))
    {
        if (B(TEXT("waiting")))
        {
            const P Heading = Pair(TEXT("direction"));
            const TCHAR *First = Heading.X > 0 ? TEXT("Starts moving right")
                               : Heading.X < 0 ? TEXT("Starts moving left")
                               : Heading.Y > 0 ? TEXT("Starts moving down") : TEXT("Starts moving up");
            Text(First, 1279, 723, 22, Green, true);
        }
        else
            Text(TEXT("Follow the gold"), 1279, 723, 22, Green, true);
    }
    using EKind = QuestControls::FTarget::EKind;
    const auto &Coils = L(TEXT("body"));
    if (B(TEXT("waiting")))
        Field(X, Y, Cols * Step, Rows * Step, EKind::Button);
    else if (!Coils.IsEmpty())
        // A click turns the serpent towards the pointer.
        Field(X, Y, Cols * Step, Rows * Step, EKind::Steer,
              Cell(Coils[0]->AsArray()[0]->AsNumber(), Coils[0]->AsArray()[1]->AsNumber()));
    if (B(TEXT("waiting")))
        Keys({{TEXT("Space"), TEXT("Start")}});
    else
        Keys({{TEXT("Arrows"), TEXT("Steer")}});
}

namespace
{
// The rail is entirely outside the live collision rectangle. There are
// no covered corner squares, including the smallest Master layout.
void ChamberRail(Board &B, P Upper, P Extent, double Size, int Columns, int Rows, C Flux, double Energy)
{
    const C Iron = Dye(0x394560), Copper = Dye(0xc69154), Soot = Dye(0x120f1c);
    for (int Side = 0; Side < 4; Side++)
    {
        const bool Vertical = Side % 2;
        const P Away = Vertical ? P(Side == 1 ? 1 : -1, 0) : P(0, Side == 2 ? 1 : -1);
        const P Along = Vertical ? P(0, 1) : P(1, 0);
        const int Span = Vertical ? Rows : Columns;
        const double Length = Size * Span;
        const P End = Upper + Extent * P(Side == 1 ? 1. : 0., Side == 2 ? 1. : 0.);
        auto Rail = [&](double D, double U, double V, C Color, double Width) {
            B.Stroke(End + Away * D + Along * U, End + Away * D + Along * V, Color, Width);
        };
        Rail(9., -10., Length + 10., Coal, 18);
        Rail(9., -8., Length + 8., Iron, 14);
        Rail(15., 0., Length, Copper, 1.8);
        Rail(4., 0., Length, Soot, 5);
        Rail(4., 0., Length, A(Flux, .51 + Energy * .4), 1.8);
        Rail(11., 0., Length, A(Mute, .54), 1.);
        for (int K = 1; K < Span; ++K)
        {
            const P Peg = End + Along * (K * Size);
            if (K % 4 != 0)
            {
                B.Stroke(Peg + Away * 8, Peg + Away * 12, A(Night, .78), 2);
                continue;
            }
            Rail(10., K * Size - 6, K * Size + 6, Soot, 12);
            Rail(10., K * Size - 4, K * Size + 4, Copper, 12);
            Rail(7., K * Size - 4, K * Size + 4, Sun, 2.5);
            Rail(12., K * Size - 4, K * Size + 4, Brass, 3.);
            B.Disc(Peg + Away * 10, 2, Night, 8);
        }
    }
    for (int U : {-1, 1})
        for (int V : {-1, 1})
        {
            const P Corner = Upper + Extent * P(U == 1 ? 1. : 0., V == 1 ? 1. : 0.);
            const P Q = Corner + P(U * 10., V * 10.);
            B.Light(Q, 39, 39, A(Flux, .18 + .31 * Energy));
            B.Disc(Q, 14, Coal, 8);
            for (int I = 0; I < 8; I++)
                B.Tri(Q, Q + Ray(I * Tau / 8) * 13, Q + Ray((I + 1) * Tau / 8) * 13, I < 4 ? Brass : Sun);
            B.Disc(Q, 10, Soot, 8);
            B.Gem(Q, 8, 8, Flux);
            B.Star(Q, 4 + 5 * Energy, Ivory);
        }
}
} // namespace

void Board::Breach()
{
    Accent = Dye(0x69dee7);
    Header(TEXT("Arcane quarantine"));
    Side(FString::Printf(TEXT("Seal %.0f%% of the chamber."), N(TEXT("target"))),
         TEXT("Cut off empty space. A spark hitting any part of a growing wall shatters it. Sealed areas "
              "stay safe."));
    const int Cols = N(TEXT("w")), Rows = N(TEXT("h"));
    const double Size = FMath::Min(904. / Cols, 589. / Rows), X = 540 - Cols * Size * .5,
                 Y = 456 - Rows * Size * .5;
    const double W = Size * Cols, H = Size * Rows;
    auto Cell = [&](double I, double J) { return P(X + I * Size, Y + J * Size); };
    const C Steel = Dye(0x344967), Wire = Dye(0x759bb3), Flux = Dye(0x0d293b);
    Fade(X, Y, W, H, Dye(0x071123), Dye(0x0a2135));
    Light({540, 456}, 461, 305, A(Dye(0x195b67), .24));
    for (int I = 0; I < 4; ++I)
        Ring({540, 456}, (I + 1) * 54, A(Sea, .069), 1.8, 96);
    for (int I = 0; I < 24; ++I)
    {
        const P U = Ray(Tau * I / 24 + .03 * Idle);
        Stroke(P(540, 456) + U * 169, P(540, 456) + U * (I % 3 == 0 ? 214 : 186), A(Sea, .052), 3);
    }
    const auto &Map = L(TEXT("blocked"));
    auto Blocked = [&](int I, int J) {
        return I >= 0 && I < Cols && J >= 0 && J < Rows && Map[J]->AsArray()[I]->AsBool();
    };
    // One wire per grid line. Opaque captured plates cover the spans
    // beneath them, with pips only at unsealed intersections.
    for (int I = 0; I < Cols; ++I)
        Stroke(Cell(I, 0), Cell(I, Rows), A(Wire, .15), 1.);
    for (int J = 0; J < Rows; ++J)
        Stroke(Cell(0, J), Cell(Cols, J), A(Wire, .15), 1.);
    for (int I = 0; I < Cols; ++I)
        for (int J = 0; J < Rows; ++J)
        {
            const P Pos = Cell(I, J);
            if (!Blocked(I, J))
            {
                Disc(Pos, 1.39, A(Wire, .32), 7);
                continue;
            }
            Box(Pos.X, Pos.Y, Size, Size, Flux);
            Fade(Pos.X + 1, Pos.Y + 1, Size - 2, Size - 2, Mix(Sea, Steel, .82), Steel);
            for (int K : {-1, 1})
            {
                const double U = K > 0 ? Size - 2. : 1.;
                if (!Blocked(I + K, J))
                    Box(Pos.X + U, Pos.Y, 2, Size, Sea);
                if (!Blocked(I, J + K))
                    Box(Pos.X, Pos.Y + U, Size, 2, Sea);
            }
            if (I % 3 == 0 && J % 3 == 0)
                Gem(Pos + P(Size * .5), 3, 4, Wire);
        }
    const auto &Cur = L(TEXT("cursor"));
    const int Col = Cur[0]->AsNumber(), Row = Cur[1]->AsNumber();
    const bool Horizontal = B(TEXT("horizontal"));
    const auto &Wall = L(TEXT("wall"));
    Text(TEXT("CURSOR"), 962, 42, 15, Mute, true, true, 128, 120);
    Text(FString::Printf(TEXT("%d, %d"), Col, Row), 962, 81, 27, Ivory, true);
    Text(TEXT("SPARKS"), 1113, 42, 15, Mute, true, true, 130, 120);
    Text(FString::FromInt(L(TEXT("balls")).Num()), 1113, 81, 27, Ruby, true);
    // A retry clears the wall and recenters the cursor, but Quest
    // preserves both the sealed territory and the sparks at impact.
    if (History.PreviousBoard != History.Last)
    {
        const auto &Prior = History.PreviousBoard;
        if (Prior && Prior->GetNumberField(TEXT("w")) == Cols && Prior->GetNumberField(TEXT("h")) == Rows)
        {
            const auto &Sparks = L(TEXT("balls")), &OldSparks = Prior->GetArrayField(TEXT("balls"));
            // Read the reversals already resolved by Quest. The flare
            // belongs on the edge of the struck cell, not out in front
            // of a ball that has already changed direction.
            for (int I = 0; I < Sparks.Num() && I < OldSparks.Num(); ++I)
            {
                const auto &Orb = Sparks[I]->AsArray(), &Was = OldSparks[I]->AsArray();
                const double MX = (Orb[0]->AsNumber() + Was[0]->AsNumber()) * .5;
                const double MY = (Orb[1]->AsNumber() + Was[1]->AsNumber()) * .5;
                for (int K = 0; K < 2; K++)
                {
                    const double Before = Was[K + 2]->AsNumber(), After = Orb[K + 2]->AsNumber();
                    if (Before * After >= 0)
                        continue;
                    const double Way = Before < 0 ? -1 : 1;
                    const double Reach = Was[K]->AsNumber() + Way * .33;
                    double Stop = FMath::RoundToDouble(Reach);
                    const double End = K == 0 ? Cols : Rows;
                    if (Stop < 0 || Stop > End)
                        continue;
                    const P Hit = K == 0 ? Cell(Stop, MY) : Cell(MX, Stop);
                    History.Rebounds.Add({Hit, K == 0 ? P(-Way, 0) : P(0, -Way), Now});
                }
            }
            const double Gain = N(TEXT("score")) - Prior->GetNumberField(TEXT("score"));
            const bool LastHit = S(TEXT("outcome")) == TEXT("Loss") && !B(TEXT("forfeit")) &&
                                 Prior->GetStringField(TEXT("outcome")).IsEmpty();
            if (LastHit || Prior->GetNumberField(TEXT("lives")) > N(TEXT("lives")))
            {
                History.BrokenWall = Wall.Num() ? History.Last : Prior;
                History.BreakTime = Now;
                History.SealTime = -10;
                History.NewlySealed.Reset();
            }
            else if (Gain < 0.)
            {
                // A lower sealed percentage starts a different chamber.
                History.SealTime = -10;
                History.NewlySealed.Reset();
            }
            else if (Gain > 0.)
            {
                History.SealTime = Now;
                History.SealGain = Gain;
                const auto &OldMap = Prior->GetArrayField(TEXT("blocked"));
                const auto &Anchor = Prior->GetArrayField(TEXT("cursor"));
                History.SealOrigin = Cell(Anchor[0]->AsNumber() + .5, Anchor[1]->AsNumber() + .5);
                History.NewlySealed.Reset();
                for (int J = 0; J < Rows; ++J)
                    for (int I = 0; I < Cols; ++I)
                        if (Blocked(I, J) && !OldMap[J]->AsArray()[I]->AsBool())
                            History.NewlySealed.Add(J * Cols + I);
            }
        }
        History.PreviousBoard = History.Last;
    }
    const double SealAge = Now - History.SealTime;
    if (SealAge < .58)
        for (int Index : History.NewlySealed)
        {
            const P Q = Cell(Index % Cols, Index / Cols);
            const double Delay = (Q + P(.5 * Size) - History.SealOrigin).Size() * .00024;
            const double T = (SealAge - Delay) / .31;
            if (T < 0. || T > 1.)
                continue;
            const double Energy = 1. - Smooth(T);
            Fade(Q.X + 1, Q.Y + 1, Size - 2, Size - 2, A(Ivory, .68 * Energy), A(Sea, .5 * Energy));
            if (Index % 7 == 0)
                Star(Q + P(Size * .5), Size * .32 * Energy, Ivory);
        }
    const double BreakAge = Now - History.BreakTime;
    const List *Broken = nullptr;
    const bool Stopped = B(TEXT("waiting")) || !S(TEXT("outcome")).IsEmpty();
    if (BreakAge >= .48 || !Stopped)
        History.BrokenWall.Reset();
    // The spark is frozen at impact. Match it to the last known wall
    // and stop the effect as soon as play resumes.
    if (History.BrokenWall && History.BrokenWall->TryGetArrayField(TEXT("wall"), Broken) &&
        Broken->Num() >= 5)
    {
        const auto &Parts = *Broken;
        const P Anchor = Cell(Parts[0]->AsNumber() + .5, Parts[1]->AsNumber() + .5);
        const P Axis = Parts[2]->AsBool() ? P(1, 0) : P(0, 1), Normal(-Axis.Y, Axis.X);
        const double Start = -Parts[3]->AsNumber(), End = Parts[4]->AsNumber();
        double Best = UE_DOUBLE_BIG_NUMBER;
        P Hit = Anchor;
        for (const auto &V : L(TEXT("balls")))
        {
            const auto &Orb = V->AsArray();
            const P Q = Cell(Orb[0]->AsNumber(), Orb[1]->AsNumber());
            const P Local = (Q - Anchor) / Size;
            const double Along = FMath::Clamp(P::DotProduct(Local, Axis), Start - .5, End + .5);
            const double Across = FMath::Clamp(P::DotProduct(Local, Normal), -.5, .5);
            const P Closest = Anchor + (Axis * Along + Normal * Across) * Size;
            const double Distance = (Closest - Q).SizeSquared();
            if (Distance < Best)
            {
                Best = Distance;
                Hit = Q;
            }
        }
        const double T = BreakAge / .48, Energy = 1. - Smooth(T);
        for (int I = int(Start); I <= int(End); ++I)
        {
            const P Q = Anchor + Axis * (I * Size);
            const P U = Axis * (Size * .42), V = Normal * (Size * .34);
            for (int Sign : {-1, 1})
            {
                const P Drift = Normal * (Sign * T * (17. + 12. * sin(I * 6.9)));
                Tri(Q - U + Drift, Q + U + Drift, Q + V * Sign + Drift, A(Ruby, Energy), A(Sun, .83 * Energy),
                    A(Ruby, .4 * Energy));
            }
        }
        Light(Hit, 84, 84, A(Ruby, Energy));
        Ring(Hit, 6 + 39 * Smooth(T), A(Ruby, Energy), 2.3);
        for (int I = 0; I < 11; ++I)
        {
            const P V = Ray(Tau * I / 11.);
            const P Tip = Hit + V * (6 + Smooth(T) * (30 + 11 * (I % 3)));
            Stroke(Tip, Tip - V * (12 * Energy), A(Sun, Energy), 2.5);
        }
    }
    const double Flare = 1 - Smooth(SealAge / .67);
    ChamberRail(*this, {X, Y}, {W, H}, Size, Cols, Rows, Sea, Flare);
    History.Rebounds.RemoveAll([&](const auto &Item) { return Now - Item.Time > .24; });
    for (const auto &Spot : History.Rebounds)
    {
        const double Age = Smooth((Now - Spot.Time) / .24), Glow = 1 - Age;
        const P V = Spot.Inward, Across(-V.Y, V.X);
        Light(Spot.At, 27, 27, A(Sun, .56 * Glow));
        Stroke(Spot.At - Across * 21, Spot.At + Across * 21, A(Ivory, Glow), 2.3);
        for (int I = -2; I < 3; ++I)
        {
            const P Beam = (V + Across * (I * .63)).GetSafeNormal();
            const P End = Spot.At + Beam * ((.19 + .81 * Age) * (35. + 9 * cos(10. * I)));
            Stroke(End - Beam * (7. * Glow), End, A(I % 2 ? Ruby : Sun, Glow), Glow * 2.4);
        }
    }

    if (Wall.IsEmpty() && !History.BrokenWall && S(TEXT("outcome")).IsEmpty())
    {
        const P Pivot = Cell(Col + .5, Row + .5), Axis = Horizontal ? P(1, 0) : P(0, 1);
        const bool Occupied = Blocked(Col, Row);
        const C Pointer = Occupied ? Ruby : Sun;
        if (Occupied)
        {
            for (int I : {-1, 1})
                Stroke(Pivot - P(7, I * 7), Pivot + P(7, I * 7), Pointer, 3);
        }
        else
            for (int I : {-1, 1})
            {
                const P V = Axis * I;
                for (int K = 1; K <= FMath::Max(Rows, Cols); ++K)
                {
                    int U = Col + V.X * K, J = Row + V.Y * K;
                    if (U < 0 || J < 0 || U >= Cols || J >= Rows || Blocked(U, J))
                        break;
                    const P Q = Cell(U + .5, J + .5);
                    Stroke(Q - V * 5, Q + V * 5, A(Pointer, .55), 2);
                }
                const P Tip = Pivot + V * 15;
                const P Dir(-V.Y, V.X);
                Tri(Tip, Pivot + V * 6 + Dir * 5, Pivot + V * 6 - Dir * 5, Pointer);
            }
        Light(Pivot, 42, 42, A(Pointer, .24));
        Focus(Pivot, Size * 1.35, Size * 1.35, Pointer);
        Gem(Pivot, 6, 6, Pointer);
    }
    else if (Wall.Num())
    {
        const P Hub = Cell(Wall[0]->AsNumber() + .5, Wall[1]->AsNumber() + .5);
        const P Axis = Wall[2]->AsBool() ? P(1, 0) : P(0, 1);
        const P Cross(-Axis.Y, Axis.X);
        for (int I : {0, 1})
        {
            const int Cells = int(Wall[I + 3]->AsNumber());
            const P Dir = Axis * (I ? 1 : -1);
            const P End = Hub + Dir * ((Cells + .5) * Size);
            // Lengths change only on real wall steps. Thin gold rails show
            // the vulnerable width. A connected tip cools into a blue rivet.
            const bool Done = Wall[I + 5]->AsBool();
            const C Beam = Done ? Sea : Sun;
            Stroke(Hub, End, Coal, Size);
            Stroke(Hub, End, Brass, Size * .87);
            Stroke(Hub, End, Dye(0x703321), Size * .69);
            Stroke(Hub, End, Beam, Size * .28);
            Stroke(Hub, End, Ivory, 1.4);
            for (int J = 0; J < Cells; J++)
            {
                const P Anchor = Hub + Dir * ((J + .5) * Size);
                Stroke(Anchor - Cross * (.40 * Size), Anchor + Cross * (.40 * Size), Night, 4);
                Stroke(Anchor - Cross * (.38 * Size), Anchor + Cross * (.38 * Size), Brass, 2);
                Gem(Anchor, 3.6, 3.6, Beam);
            }
            if (!Done)
            {
                Light(End, 33, 33, A(Sun, .59));
                Star(End, 12 + 2.7 * cos(20 * Idle), Ivory);
            }
            else
            {
                Light(End, 28, 28, A(Sea, .46));
                Stroke(End - Cross * (.48 * Size), End + Cross * (.48 * Size), Coal, 7);
                Stroke(End - Cross * (.46 * Size), End + Cross * (.46 * Size), Sea, 3.7);
                Disc(End, 5, Coal);
                Gem(End, 4, 5, Ivory);
            }
        }
        Disc(Hub, Size * .48, Coal);
        Ring(Hub, Size * .45, Brass, 2.4);
        Gem(Hub, Size * .32, Size * .32, Sun);
        Star(Hub, Size * .19, Ivory);
    }
    for (const auto &V : L(TEXT("balls")))
    {
        const auto &Orb = V->AsArray();
        const P Q = Cell(Orb[0]->AsNumber(), Orb[1]->AsNumber());
        const P Speed(Orb[2]->AsNumber(), Orb[3]->AsNumber());
        const P Velocity = Speed.GetSafeNormal();
        if (!Stopped)
        {
            const P Normal(-Velocity.Y, Velocity.X);
            const double Radius = Size * .30;
            double Tail = Size * 1.56;
            for (double Travel = Size * .2; Travel < Tail; Travel += Size * .2)
            {
                const P Local = (Q - Velocity * Travel - P(X, Y)) / Size;
                if (Local.X < 0 || Local.Y < 0 || Local.X >= Cols || Local.Y >= Rows ||
                    Blocked(int(Local.X), int(Local.Y)))
                {
                    Tail = Travel - Size * .2;
                    break;
                }
            }
            const P End = Q - Velocity * Tail;
            Tri(End, Q + Normal * Radius, Q - Normal * Radius, A(Ruby, 0), A(Ruby, .74), A(Sun, .63));
            Tri(End, Q + Normal * Radius * .4, Q - Normal * Radius * .4, A(Ruby, 0), A(Ivory, .92),
                A(Sun, .83));
        }
        Light(Q, 48, 48, A(Ruby, .53));
        // Match the original collision radius, retaining only a soft halo outside it.
        const double Radius = Size * .33;
        Disc(Q, Radius + 1, Coal);
        Disc(Q, Radius, Ruby);
        Light(Q + P(-.19, -.22) * Radius, .89 * Radius, Radius, Ivory);
        Arc(Q, Radius - .57, Idle * 7., Idle * 7. + 3.6, Sun, 1.43, 21);
    }
    if (Stopped && BreakAge < .31)
        Box(X, Y, W, H, A(Ruby, .17 * (1. - BreakAge / .31)));
    Mark(1074, 472, 413, TEXT("Sealed"), FString::Printf(TEXT("%.1f%%"), N(TEXT("score"))), Sea);
    Gauge(1075, 502, 410, 12, N(TEXT("score")) / N(TEXT("target")), Sea);
    if (SealAge < 1.35)
        Text(FString::Printf(TEXT("+%.1f%% sealed"), History.SealGain), 1280, 542 - 5 * Smooth(SealAge), 19,
             A(Green, 1. - Smooth((SealAge - .85) / .5)), true);
    Text(TEXT("RETRIES"), 1074, 574, 16, Mute, false, true, 200, 90);
    Lives(1352, 574);
    Mark(1074, 632, 413, TEXT("Wall axis"), Horizontal ? TEXT("Horizontal") : TEXT("Vertical"), Sun);
    Rule(1075, 677, 410);
    const bool Wait = B(TEXT("waiting")), Retry = Wait && N(TEXT("lives")) < N(TEXT("maxLives"));
    if (S(TEXT("outcome")).IsEmpty() && !D.HasField(TEXT("alert")) && !B(TEXT("forfeit")))
        Text(Retry && N(TEXT("lives")) == 0 ? TEXT("Wall shattered. Last attempt.")
             : Retry                        ? TEXT("Wall shattered. Try again.")
             : Wait                         ? TEXT("Aim and turn the wall, then build")
             : Wall.Num()                   ? TEXT("Extending the wall")
             : Blocked(Col, Row)            ? TEXT("Move to open floor")
                                            : TEXT("Choose a starting point"),
             1279, 722, 21, Retry ? Ruby : Accent, true, true, 409);
    if (Wait)
        Field(X, Y, W, H, QuestControls::FTarget::EKind::Button);
    else if (!Wall.Num())
        Squares(Rows, Cols, {X, Y}, Size, TEXT("SpaceBar"), TEXT("Text:x"));
    if (Wait)
        Keys({{TEXT("Space / Enter"), Retry ? TEXT("Retry") : TEXT("Start")}});
    else
    {
        TArray<FString> Disabled;
        if (Wall.Num())
            Disabled = {TEXT("Arrows"), TEXT("X"), TEXT("Space / Enter")};
        else if (Blocked(Col, Row))
            Disabled.Add(TEXT("Space / Enter"));
        Keys({{TEXT("Arrows"), TEXT("Aim")},
              {TEXT("X"), TEXT("Rotate")},
              {TEXT("Space / Enter"), TEXT("Build")}},
             Disabled);
    }
}
} // namespace Trials

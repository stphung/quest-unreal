#include "Challenges.h"

namespace Trials
{
void Board::Serpent()
{
    Accent = Green;
    Header(TEXT("Trail of the old gods"));
    Side(TEXT("Collect the golden runes."),
         TEXT("Turn before you reach the wall. Leave a route around your tail as you grow."));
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
        const double Shine = (.5 + .5 * sin(3 * Now));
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
            const P Tip = Ember + P(8 * sin(7 * Now + I), -75 + I * I * 9 + 9 * sin(I + Now * 9));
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
    const double Flash = .5 + .5 * cos(Now * 5);
    Light(Prize, 52, 52, A(Sun, .31 + Flash * .18));
    Ring(Prize, 12 + Flash * 6, A(Sun, .74 - .54 * Flash), 1.4, 18);
    Gem(Prize, 8, 11, Dye(0xff8c24));
    Star(Prize + P(0, -1), 7, Ivory);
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
                Gem(Q, 4, 5, I % 4 ? Jade : Sun);
            }
        }
    if (Chain.Num())
    {
        const P Head = Chain[0];
        const auto &Dir = L(TEXT("direction"));
        const P F(Dir[0]->AsNumber(), Dir[1]->AsNumber()), SideAxis(-F.Y, F.X);
        const double Fork = sin(Now * 20);
        for (int J : {-1, 1})
        {
            Stroke(Head + F * 9., Head + F * (15 + 2 * Fork) + SideAxis * (J * 2.), Ruby, 1.6);
            Tri(Head + F * 4., Head + SideAxis * (J * 12.), Head - F * 11. + SideAxis * (J * 11.), Sun);
        }
        Disc(Head, 11, Coal, 24);
        Disc(Head, 9, Green, 22);
        Disc(Head + F * 5., 6, Green, 18);
        for (int J : {-1, 1})
        {
            const P Eye = Head + F * 3. + SideAxis * (J * 6.);
            Disc(Eye, 3.5, Coal, 12);
            Disc(Eye + F * .8, 1.9, Sun, 10);
        }
        if (Now - History.Pulse < .34)
        {
            const double T = (Now - History.Pulse) / .34;
            for (int I = 0; I < 7; ++I)
                Star(Head + Ray(I * Tau / 7) * (12 + T * 29), 6 * (1 - T), Sun);
        }
    }
    Mark(1074, 476, 413, TEXT("Runes"),
         FString::Printf(TEXT("%.0f / %.0f"), N(TEXT("score")), N(TEXT("target"))), Sun);
    Gauge(1075, 509, 408, 11, N(TEXT("score")) / N(TEXT("target")), Green);
    Mark(1074, 579, 413, TEXT("Length"), FString::FromInt(Chain.Num()));
    Mark(1074, 631, 413, TEXT("Step time"), FString::Printf(TEXT("%.0f ms"), N(TEXT("interval"))));
    Rule(1074, 680, 409);
    Text(B(TEXT("waiting")) ? TEXT("Waiting to start") : TEXT("Follow the gold"), 1279, 723, 22, Green, true);
    if (B(TEXT("waiting")))
        Keys({{TEXT("Space"), TEXT("Start")}});
    else
        Keys({{TEXT("Arrows"), TEXT("Steer")}});
}

void Board::Breach()
{
    Accent = Dye(0x69dee7);
    Header(TEXT("Arcane quarantine"));
    Side(FString::Printf(TEXT("Seal %.0f%% of the chamber."), N(TEXT("target"))),
         TEXT("Build a wall to cut off empty space. Keep sparks away from the growing ends."));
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
        const P U = Ray(Tau * I / 24 + .03 * Now);
        Stroke(P(540, 456) + U * 169, P(540, 456) + U * (I % 3 == 0 ? 214 : 186), A(Sea, .052), 3);
    }
    const auto &Map = L(TEXT("blocked"));
    auto Blocked = [&](int I, int J) {
        return I >= 0 && I < Cols && J >= 0 && J < Rows && Map[J]->AsArray()[I]->AsBool();
    };
    for (int I = 0; I < Cols; ++I)
        for (int J = 0; J < Rows; ++J)
        {
            const P Pos = Cell(I, J);
            if (!Blocked(I, J))
            {
                Line(Pos.X, Pos.Y, Pos.X + Size, Pos.Y, A(Wire, .15), 1.);
                Line(Pos.X, Pos.Y, Pos.X, Pos.Y + Size, A(Wire, .15), 1.);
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
    Frame(X, Y, W, H);
    const auto &Cur = L(TEXT("cursor"));
    const int Col = Cur[0]->AsNumber(), Row = Cur[1]->AsNumber();
    const bool Horizontal = B(TEXT("horizontal"));
    const auto &Wall = L(TEXT("wall"));
    if (Wall.IsEmpty())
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
    else
    {
        const P Hub = Cell(Wall[0]->AsNumber() + .5, Wall[1]->AsNumber() + .5);
        const P Axis = Wall[2]->AsBool() ? P(1, 0) : P(0, 1);
        for (int I : {0, 1})
        {
            const P End = Hub + Axis * ((I ? 1 : -1) * Size * (Wall[I + 3]->AsNumber() + .45));
            Stroke(Hub, End, Coal, Size);
            Stroke(Hub, End, Brass, Size * .74);
            Stroke(Hub, End, Sun, Size * .28);
            if (!Wall[I + 5]->AsBool())
            {
                Light(End, 36, 36, A(Sun, .78));
                Star(End, 15, Ivory);
            }
        }
        Gem(Hub, 12, 12, Ivory);
    }
    for (const auto &V : L(TEXT("balls")))
    {
        const auto &Orb = V->AsArray();
        const P Q = Cell(Orb[0]->AsNumber(), Orb[1]->AsNumber());
        const P Speed(Orb[2]->AsNumber(), Orb[3]->AsNumber());
        const P Velocity = Speed.GetSafeNormal();
        for (int I = 0; I < 6; ++I)
            Disc(Q - Velocity * I * 6, 9. - I, A(Ruby, .36 - .05 * I), 12);
        Light(Q, 48, 48, A(Ruby, .53));
        // Match the original collision radius, retaining only a soft halo outside it.
        const double Radius = Size * .33;
        Disc(Q, Radius + 1, Coal);
        Disc(Q, Radius, Ruby);
        Light(Q + P(-.19, -.22) * Radius, .89 * Radius, Radius, Ivory);
        Arc(Q, Radius - .57, Now * 7., Now * 7. + 3.6, Sun, 1.43, 21);
    }
    const double Lost = Now - History.Lost;
    if (Lost < .43)
        Box(X, Y, W, H, A(Ruby, .31 * (1. - Lost / .43)));
    Mark(1074, 472, 413, TEXT("Sealed"), FString::Printf(TEXT("%.1f%%"), N(TEXT("score"))), Sea);
    Gauge(1075, 502, 410, 12, N(TEXT("score")) / N(TEXT("target")), Sea);
    Text(TEXT("RETRIES"), 1074, 574, 16, Mute, false, true, 200, 90);
    Lives(1352, 574);
    Mark(1074, 632, 413, TEXT("Wall axis"), Horizontal ? TEXT("Horizontal") : TEXT("Vertical"), Sun);
    Rule(1075, 677, 410);
    Text(B(TEXT("waiting"))  ? TEXT("Sparks contained")
         : Wall.Num()        ? TEXT("Extending the wall")
         : Blocked(Col, Row) ? TEXT("Move to open floor")
                             : TEXT("Choose a starting point"),
         1279, 722, 21, Accent, true);
    if (B(TEXT("waiting")))
        Keys({{TEXT("Space / Enter"), TEXT("Start")}});
    else if (Wall.Num())
        Keys({});
    else
        Keys({{TEXT("Arrows"), TEXT("Aim")},
              {TEXT("X"), TEXT("Rotate")},
              {TEXT("Space / Enter"), TEXT("Build")}},
             Blocked(Col, Row) ? TArray<FString>{TEXT("Space / Enter")} : TArray<FString>{});
}
} // namespace Trials

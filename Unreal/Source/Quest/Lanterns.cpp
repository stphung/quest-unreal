#include "Challenges.h"
namespace Trials
{
namespace
{
void SunLens(Board &B, P Q, double R, bool Lit, bool Touched, double Spark)
{
    const C Amber = Dye(0xff953e), Bronze = Dye(0x865133), Shade = Dye(0x152231);
    const C Edge = Lit ? Sun : Touched ? Sea : Dye(0x6e838a);
    B.Disc(Q + P(1, 3), 1.19 * R, Coal, 40);
    B.Disc(Q, 1.13 * R, Lit ? Bronze : Dye(0x354550), 40);
    B.Ring(Q, 1.1 * R, Edge, R * .04, 40);
    B.Arc(Q, .99 * R, Tau * .55, Tau * .87, Lit ? Ivory : Dye(0x64767c), R * .098, 18);
    B.Disc(Q, .93 * R, Coal, 40);
    B.Disc(Q, .855 * R, Lit ? Dye(0x793413) : Dye(0x0e1827), 40);
    for (int I = 0; I < 12; ++I)
    {
        const double U = I * Tau / 12;
        C Charm = Lit ? Mix(Amber, Sun, I % 3 * .28) : Shade;
        const P A0 = Q + Ray(U - .27) * R * .828, B0 = Q + Ray(U + .27) * R * .828;
        const P Tip = Q + Ray(U) * R * (I % 3 ? .58 : .46);
        B.Tri(A0, B0, Tip, Charm);
        B.Tri(A0, Tip, Q, Lit ? Dye(0xb45220) : Shade, Charm, Lit ? Sun : Night);
        B.Tri(B0, Tip, Q, Charm, Charm, Lit ? Ivory : Night);
        if (I % 3 == 0)
        {
            B.Disc(Q + Ray(U) * R, .074 * R, Coal, 10);
            B.Disc(Q + Ray(U) * R, .049 * R, Edge, 10);
        }
    }
    if (Lit)
    {
        B.Light(Q, R * 1.78, R * 1.78, A(Amber, .30 + Spark * .23));
        for (int I = 0; I < 8; ++I)
        {
            const double U = I * Tau / 8;
            B.Tri(Q + Ray(U) * R * (I % 2 ? .50 : .70), Q + Ray(U - .4) * R * .24, Q + Ray(U + .4) * R * .24,
                  Ivory);
        }
        B.Disc(Q, R * .24, Ivory);
        B.Light(Q, R * .93, R * .86, A(Ivory, .69));
        B.Arc(Q, R * .72, 3.94, 4.79, A(Ivory, .67), .048 * R, 12);
    }
    else
    {
        B.Disc(Q + P(.02, .08) * R, R * .344, Shade);
        B.Disc(Q - P(.087, .074) * R, R * .307, Dye(0x0b1825));
        B.Gem(Q + P(.27, -.28) * R, R * .075, R * .121, Dye(0x374a59));
    }
    if (Spark > 0.)
        B.Ring(Q, R * (1.69 - .85 * Spark), A(Edge, Spark * .76), R * .09 * Spark, 48);
}
} // namespace
void Board::Lights()
{
    const auto &Grid = L(TEXT("grid"));
    const int Count = Grid.Num(), Limit = N(TEXT("limit")), Moves = N(TEXT("moves")), Lit = N(TEXT("lit"));
    const P Cursor = Pair(TEXT("cursor"));
    const bool Playing = S(TEXT("outcome")).IsEmpty();
    auto Affected = [&](int Row, int Col) {
        return Playing && FMath::Abs(Cursor.X - Row) + FMath::Abs(Cursor.Y - Col) <= 1.;
    };
    const double Step = 566. / Count, X = 257., Y = 174.;
    const C Moon = Dye(0x82d8f2), Tile = Dye(0x183541);
    Accent = Moon;
    Header(TEXT("Shrine of the eclipse"));
    Side(TEXT("Extinguish every light before you run out of moves."),
         TEXT("Press a lens to flip its light and its neighbours above, below, left and right."));
    auto Cell = [&](double Row, double Col) { return P(X + (Col + .5) * Step, Y + (Row + .5) * Step); };
    // The clock on the left counts moves. The right tracks the extinguished lenses.
    const double Dark = 1. - Lit / N(TEXT("total"));
    for (int Sgn : {-1, 1})
    {
        const P Seal(540 + Sgn * 388, 459);
        const bool Left = Sgn < 0;
        const C Glow = Left ? Moon : Sun;
        const double Progress = Left ? double(Moves) / Limit : Dark;
        Light(Seal, 151, 317, A(Glow, .09));
        for (int Top : {-1, 1})
        {
            for (int J = 0; J < 4; J++)
            {
                const P Tip = Seal + P(0, Top * (74. + J * 47));
                Gem(Tip, 14 - J * 2, 32, Brass);
                Gem(Tip, 10 - J * 1.6, 28, Night);
                Gem(Tip, 3.5, 7, Glow);
            }
        }
        Medal(Seal, 61, Glow);
        Arc(Seal, 48, -Tau * .25, Tau * (Progress - .25), Glow, 4.5, 66);
        if (Left)
        {
            Disc(Seal, 27, Moon);
            Disc(Seal + P(10, -9), 25, Dye(0x173144));
            Star(Seal + P(10, -7), 12, Sun);
        }
        else
            SunLens(*this, Seal, 27, !FMath::IsNearlyEqual(Dark, 1.), false, 0.);
    }
    Fade(X - 15, Y - 15, 596, 596, Dye(0x5c4839), Dye(0x262436));
    Frame(X - 15, Y - 15, 596, 596);
    Box(X - 6, Y - 6, 578, 578, Coal);
    for (int I = 0; I < Count; ++I)
        for (int J = 0; J < Count; ++J)
        {
            const P Q = Cell(I, J);
            const bool Touch = Affected(I, J);
            C Slate = Touch ? Dye(0x227183) : Tile;
            const double R = Step * .493;
            Fade(Q.X - R, Q.Y - R, R * 2, R * 2, Slate, Mix(Slate, Night, .63));
            for (int K = 0; K < 4; K++)
            {
                const P F = Ray(K * Tau / 4);
                Stroke(Q + F * (Step * .29), Q + F * (Step * .508), Mix(Slate, Coal, .54), Step * .088);
                Stroke(Q + F * (Step * .32), Q + F * (Step * .50), Brass, Step * .035);
            }
        }
    for (int I = 0; I <= Count; ++I)
        for (int J = 0; J <= Count; ++J)
        {
            const P Corner = Cell(I - .5, J - .5);
            Gem(Corner, Step * .11, Step * .11, Brass);
            Gem(Corner, Step * .075, Step * .075, Night);
        }
    const P Aim = Cell(Cursor.X, Cursor.Y);
    const double Radius = Step * .346;
    // One move flips up to five lenses together. Share their Niagara sample
    // for this paint while allowing previous moves to finish independently.
    TMap<float, TArray<FVector4>> Bursts;
    for (int I = 0; I < Count; ++I)
        for (int J = 0; J < Count; ++J)
        {
            const P Q = Cell(I, J);
            const int ID = I * Count + J;
            const bool On = Grid[I]->AsArray()[J]->AsBool();
            const bool Touch = Affected(I, J);
            if (History.Values.Contains(ID) && History.Values.FindRef(ID) != int(On))
                History.Ages.Add(ID, Now);
            History.Values.Add(ID, int(On));
            const double Spark =
                History.Ages.Contains(ID) ? 1. - Smooth((Now - History.Ages.FindRef(ID)) / .34) : 0.;
            if (Touch && Q != Aim)
            {
                const P Mid = (Q + Aim) * .5;
                const P F = (Q - Aim).GetSafeNormal();
                Light(Mid, .21 * Step, .21 * Step, A(Sea, .41));
                Stroke(Mid - F * Step * .115, Mid + F * Step * .115, Moon, Step * .047);
                Gem(Mid, Step * .052, Step * .052, Ivory);
            }
            SunLens(*this, Q, Radius, On, Touch, Spark);
            if (Spark > 0. && Particles)
            {
                const float Age = float(1. - Spark);
                auto &Marks = Bursts.FindOrAdd(Age);
                if (Marks.IsEmpty())
                    Marks = Particles(Emitter::LanternStars, 0, Age);
                for (const auto &Mark : Marks)
                    Star(Q + P(Mark.X, Mark.Y) * Radius, Mark.Z * Radius, On ? Sun : Sea);
            }
        }
    if (Playing)
        Focus(Aim, Step * .989, Step * .989, Ivory);
    Squares(Count, Count, {X, Y}, Step, TEXT("SpaceBar"));
    Text(TEXT("MOVES LEFT"), 979, 39, 15, Mute, true, true, 170, 112);
    Text(FString::FromInt(Limit - Moves), 979, 79, 34, Limit - Moves <= 3 ? Ruby : Sun, true);
    Mark(1074, 461, 414, TEXT("Lights on"), FString::Printf(TEXT("%d / %.0f"), Lit, N(TEXT("total"))), Sun);
    Gauge(1074, 496, 411, 11, 1. - Dark, Sun);
    Mark(1074, 562, 414, TEXT("Moves used"), FString::Printf(TEXT("%d / %d"), Moves, Limit), Moon);
    Gauge(1074, 597, 411, 11, double(Moves) / Limit, Moon);
    Mark(1074, 664, 414, TEXT("Par"), FString::FromInt(N(TEXT("par"))));
    Rule(1074, 703, 412);
    if (Playing)
        Text(TEXT("The blue cross shows what will flip."), 1279, 742, 19, Moon, true, false, 418);
    Keys({{TEXT("Space"), TEXT("Flip lights")}, {TEXT("Arrows"), TEXT("Move")}});
}
} // namespace Trials

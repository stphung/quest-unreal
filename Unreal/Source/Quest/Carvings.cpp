#include "Challenges.h"

namespace Trials
{
namespace Carvings
{
// The board owns no puzzle state. History records only the age of a visible
// change. A newly opened game or replay starts with its present tiles at rest.
double Age(Board &Art, int Id, int Value, double Delay = 0.)
{
    const int *Previous = Art.History.Values.Find(Id);
    if (!Previous || *Previous != Value)
    {
        Art.History.Ages.Add(Id, Previous ? Art.Now + Delay : Art.Now - 10.);
        Art.History.Values.Add(Id, Value);
    }
    return Art.Now - Art.History.Ages.FindRef(Id);
}

void Counter(Board &Art, double X, const FString &Title, const FString &Value, C Ink)
{
    Art.Text(Title, X, 42, 15, Mute, true, true, 130, 105);
    Art.Text(Value, X, 81, 27, Ink, true, true, 134);
}

void Cursor(Board &Art, P Q, int Id, double Step)
{
    const double Arrived = 1. - Smooth(Age(Art, -1, Id) / .19);
    const double Breath = .5 + .5 * sin(4. * Art.Idle);
    const double W = Step * (.88 + .07 * Arrived);
    Art.Light(Q, Step * .87, Step * .87, A(Sun, .11 + .04 * Breath + .15 * Arrived));
    Art.Focus(Q, W, W, Mix(Sun, Ivory, .3 + .45 * Breath));
    for (int I = 0; I < 4; ++I)
    {
        const P Axis = Ray(I * Tau / 4);
        const P Edge = Q + Axis * (.47 * Step);
        const P Along(-Axis.Y, Axis.X);
        Art.Tri(Edge + Along * (.08 * Step), Edge - Along * (.08 * Step), Edge - Axis * (.075 * Step), Sun);
    }
}

// The scout's oil lamps sit beside the corridor, clear of even the widest map.
void Lantern(Board &Art, P Q, double Size, int Sign)
{
    const double T = Art.Idle + Sign * 1.27;
    const double Flame = .55 + .18 * sin(9 * T) + .12 * sin(17 * T);
    const C Iron = Dye(0x38252a), Bronze = Dye(0x895029), Fire = Dye(0xff972b);
    auto At = [&](double X, double Y) { return Q + P(X * Size, Y); };
    Art.Ellipse(Q + P(4, 8), 63 * Size, 269, A(Coal, .31));
    // A faded forked pennant behind the lamp.
    Art.Fade(Q.X - 42 * Size, Q.Y - 234, 84 * Size, 405, Dye(0x622832), Dye(0x331925));
    Art.Tri(At(-42, 171), At(42, 171), At(0, 240), Dye(0x331925), Dye(0x331925), Dye(0x49202a));
    for (int J : {-1, 1})
    {
        Art.Stroke(At(J * 34, -228), At(J * 34, 165), A(Brass, .6), 2);
        Art.Stroke(At(J * 34, 165), At(0, 221), A(Brass, .6), 2);
        Art.Tri(At(J * 36, -218), At(0, -229), At(J * 36, -125), A(Coal, .22));
        Art.Tri(At(J * 42, 138), At(J * 42, 219), At(J * 22, 168), Dye(0x311922));
        Art.Stroke(At(J * 42, -235), At(J * 53, -235), Sun, 7);
        Art.Gem(At(J * 54, -235), 6 * Size, 11, Brass);
    }
    Art.Stroke(At(-46, -235), At(46, -235), Bronze, 10);
    Art.Stroke(At(-46, -239), At(46, -239), Sun, 2);
    for (int I = 0; I < 10; ++I)
    {
        const P Link = At(0, -229 + 13 * I);
        Art.Ellipse(Link, I % 2 ? 6 : 3, 9, Iron, 12);
        Art.Ellipse(Link, I % 2 ? 4 : 2, 8, Brass, 12);
        if (I % 2)
            Art.Ellipse(Link, 2, 5, Coal, 10);
    }
    Art.Ring(At(0, -101), 11, Bronze, 5, 20);
    Art.Arc(At(0, -101), 11, 2.9, 4.9, Sun, 2, 12);
    Art.Light(Q, 139 * Size, 188, A(Fire, .15 + Flame * .14));
    Art.Quad(At(-39, -52), At(39, -52), At(31, 56), At(-31, 56), Iron);
    Art.Fade(Q.X - 31 * Size, Q.Y - 50, 62 * Size, 103, Dye(0x8c351e), Dye(0xe27e29));
    Art.PaintFlame(At(0, 41), 28 * Size, 78, Sun, Fire, Sign * 1.27);
    Art.Light(At(0, 17), 54 * Size, 70, A(Sun, .36 + .5 * Flame));
    for (int J : {-1, 1})
    {
        Art.Tri(At(0, -94), At(J * 51, -49), At(0, -49), Iron, Bronze, Brass);
        Art.Stroke(At(J * 38, -49), At(J * 31, 50), Iron, 10 * Size);
        Art.Stroke(At(J * 33, -46), At(J * 26, 49), Sun, 2 * Size);
        Art.Stroke(At(J * 36, 0), At(0, 39), Bronze, 5 * Size);
        Art.Stroke(At(J * 36, 0), At(0, -39), Bronze, 5 * Size);
        Art.Tri(At(J * 39, 53), At(0, 53), At(0, 91), J < 0 ? Brass : Bronze);
        Art.Stroke(At(J * 46, -49), At(0, -49), Sun, 4);
        Art.Stroke(At(J * 41, 52), At(0, 52), Iron, 10);
        Art.Stroke(At(J * 39, 48), At(0, 48), Sun, 2);
    }
    Art.Gem(At(0, -60), 11 * Size, 16, Bronze);
    Art.Gem(At(0, -60), 6 * Size, 10, Sun);
    Art.Gem(At(0, 103), 9 * Size, 19, Brass);
    Art.Gem(At(0, 154), 13 * Size, 23, A(Brass, .8));
    for (int I = 0; I < 12; ++I)
    {
        const double Rise = FMath::Frac((T + 3) * (.23 + .03 * (I % 4)) + I * .618);
        const P Ember = At((I % 2 ? 1 : -1) * (45 + 13 * sin(7 * Rise + I)), 38 - Rise * 216);
        Art.Star(Ember, (2 + I % 3) * sin(Rise * UE_DOUBLE_PI), A(Sun, .85 - .75 * Rise));
    }
}

void Plate(Board &Art, P Q, double Step, double Wear)
{
    // Cut corners and opposed bevels separate raised slabs from the wells.
    const double R = Step * .465, Inset = Step * .082;
    const P Top = Q - P(R), End = Q + P(R);
    const C Slate = Mix(Dye(0x425467), Dye(0x626565), Wear);
    Art.Fade(Top.X, Top.Y, 2 * R, 2 * R, Mix(Slate, Ivory, .24), Dye(0x17202d));
    Art.Quad(Top, Top + P(Inset), {Top.X + Inset, End.Y - Inset}, {Top.X, End.Y}, Mix(Slate, Mute, .34));
    Art.Quad({End.X, Top.Y}, End, End - P(Inset), {End.X - Inset, Top.Y + Inset}, Dye(0x27303c));
    Art.Fade(Top.X + Inset, Top.Y + Inset, 2 * (R - Inset), 2 * (R - Inset), Mix(Slate, Mute, .17),
             Mix(Slate, Coal, .36));
    Art.Tri(Top, Top + P(Inset, 0), Top + P(0, Inset), Coal);
    Art.Tri(End, End - P(Inset, 0), End - P(0, Inset), Coal);
    const double Rook = .133 * Step;
    for (int J : {-1, 1})
    {
        const P Tip = Q + P(J * Rook, 0);
        Art.Stroke(Tip, Q - P(0, Rook), A(Night, .55), Step * .032);
        Art.Stroke(Tip, Q + P(0, Rook), A(Mute, .39), Step * .032);
    }
}

void Pennant(Board &Art, P Q, double Step, double AgeSeconds)
{
    const double Land = Smooth(AgeSeconds / .14);
    const double Lift = .15 * sin(UE_DOUBLE_PI * Land);
    auto At = [&](double X, double Y) { return Q + P(X, Y - Lift) * Step; };
    const C Red = Dye(0xff4338), Fold = Dye(0x98192d);
    const double Rip = .034 * sin(Art.Idle * 6 + Q.X);
    Art.Ellipse(Q + P(-.04, .294) * Step, .27 * Step, .078 * Step, A(Coal, .81), 12);
    Art.Stroke(At(-.185, .3), At(-.185, -.32), Coal, .1 * Step);
    Art.Stroke(At(-.185, .3), At(-.185, -.32), Sun, .045 * Step);
    Art.Gem(At(-.185, -.324), Step * .064, Step * .085, Ivory);
    Art.Quad(At(-.158, -.266), At(.11, -.309), At(.11, .049), At(-.158, .09), Fold);
    Art.Tri(At(-.158, -.266), At(.11, -.309), At(-.158, .09), Ruby, Red, Red);
    Art.Tri(At(.11, -.309), At(.348, -.223 + Rip), At(.098, -.087), Red);
    Art.Tri(At(.11, .049), At(.34, .128 + Rip), At(.098, -.13), Red, Red, Fold);
    Art.Stroke(At(-.153, -.27), At(.1, -.309), Dye(0xffb178), .029 * Step);
}

void Skull(Board &Art, P Q, double Step)
{
    auto At = [&](double X, double Y) { return Q + P(X, Y) * Step; };
    Art.Light(Q, Step * .8, Step * .8, A(Ruby, .29));
    Art.Ellipse(At(0, -.066), .313 * Step, .261 * Step, Ivory, 16);
    Art.Quad(At(-.22, .035), At(.22, .035), At(.17, .303), At(-.17, .303), Ivory);
    for (int J : {-1, 1})
    {
        Art.Ellipse(At(.137 * J, -.016), .091 * Step, .087 * Step, Coal, 12);
        Art.Disc(At(.137 * J, -.016), .038 * Step, Ruby, 8);
        Art.Stroke(At(.059 * J, .21), At(.059 * J, .31), Coal, .032 * Step);
    }
    Art.Tri(At(-.047, .16), At(.047, .16), At(0, .047), Coal);
}

// A single blast marks the plate actually opened. The other exposed traps
// remain on their own plates as quiet landmarks, even on a crowded board.
void Blast(Board &Art, P Q, double Step, double AgeSeconds)
{
    const double U = FMath::Clamp(AgeSeconds / .42, 0., 1.);
    const double Flash = 1. - U;
    Art.Light(Q, Step, Step, A(Ruby, .64 * Flash));
    if (U < 1)
    {
        const double R = Step * (.35 + .72 * sqrt(U));
        Art.Ring(Q, R, A(Sun, .82 * Flash), 3, 26);
        for (int I = 0; I < 11; ++I)
        {
            const P Direction = Ray((I + .25) * Tau / 11);
            const P Tip = Q + Direction * (R * (I % 2 ? 1.26 : 1.04));
            Art.Stroke(Tip - Direction * (Step * .26 * Flash), Tip, A(I % 2 ? Ivory : Ruby, Flash), 2.5);
        }
    }
    Skull(Art, Q, Step * (1 + .15 * Flash));
    Art.Focus(Q, .91 * Step, .91 * Step, Sun);
}

void Flare(Board &Art, P Q, double Step, double AgeSeconds, C Ink)
{
    if (AgeSeconds < 0. || AgeSeconds >= .36)
        return;
    const double U = AgeSeconds / .36;
    const double R = Step * (.17 + .34 * Smooth(U));
    Art.Ring(Q, R, A(Ink, .72 * (1 - U)), 2.5 - U, 20);
    for (int I = 0; I < 5; ++I)
        Art.Star(Q + Ray(I * Tau / 5 + .6 * U) * R, Step * .089 * (1 - U), A(Ivory, 1 - U));
}

// Twin sparks trace the rim of a newly filled unit. No solution data
// or candidate checks. A conflict or deletion clears the trace at once.
void Trace(Board &Art, int Id, bool Full, P Start, P Size, C Ink)
{
    const double Elapsed = Age(Art, Id, int(Full));
    if (!Full || Elapsed < 0. || Elapsed >= .84)
        return;
    const double Travel = Smooth(Elapsed / .47), Bright = 1. - Smooth((Elapsed - .48) / .36);
    const P Inset(5., 5.);
    Start += Inset;
    Size -= Inset * 2.;
    const P End = Start + Size;
    for (int Side : {0, 1})
    {
        const P Corner = Start + (Side ? P(Size.X, 0.) : P(0., Size.Y));
        const double First = Side ? Size.X : Size.Y;
        const double Distance = (Size.X + Size.Y) * Travel;
        const P Head = Distance < First ? FMath::Lerp(Start, Corner, Distance / First)
                                        : FMath::Lerp(Corner, End, (Distance - First) / (Side ? Size.Y : Size.X));
        auto Trail = [&](P From, P To) {
            Art.Stroke(From, To, A(Ink, .23 * Bright), 8.);
            Art.Stroke(From, To, A(Ink, .91 * Bright), 2.6);
        };
        if (Distance < First)
            Trail(Start, Head);
        else
        {
            Trail(Start, Corner);
            Trail(Corner, Head);
        }
        if (Travel < 1. || !Side)
        {
            Art.Light(Head, 17., 17., A(Ink, .68 * Bright));
            Art.Star(Head, 7. * Bright, A(Ivory, Bright));
        }
    }
}

// The two exposed arcs are parts of one brass astrolabe passing behind
// the inscription. Its moving lights are decorative and never encode digits.
void Astrolabe(Board &Art, P Center, int Sign, C Violet)
{
    const double Phase = Sign < 0 ? Tau * .5 : 0.;
    const double T = Art.Idle * .67 + Sign;
    const double Shine = .5 + .5 * sin(T * 1.84);
    for (double R : {357., 397., 411.})
    {
        Art.Arc(Center, R, Phase - .741, Phase + .741, A(Coal, .88), 6, 48);
        Art.Arc(Center, R, Phase - .741, Phase + .741, A(Brass, .83), R == 397 ? 3 : 1.6, 48);
    }
    for (int I = -16; I <= 16; ++I)
    {
        const P V = Ray(Phase + .045 * I);
        Art.Stroke(Center + V * (I % 4 ? 386 : 370), Center + V * 397, Brass, I % 4 ? 1.4 : 2);
        if (I % 4 == 0)
        {
            Art.Gem(Center + V * 397, 6, 8, Sun);
            Art.Gem(Center + V * 397, 3, 5, Dye(0x4e3086));
        }
    }
    for (int J : {-1, 1})
    {
        const P Sunstone = Center + Ray(Phase + J * (.534 + .095 * sin(T))) * 411;
        Art.Light(Sunstone, 28, 28, A(Violet, .42));
        Art.Star(Sunstone, 11, Ivory);
    }

    const P Site = Center + P(Sign * 388, 0);
    Art.Medal(Site, 58, Violet);
    Art.Light(Site, 104, 187, A(Violet, .15 + .09 * Shine));
    const P Core = Site + P(0, 4.7 * sin(T * 1.7));
    const P North = Core - P(0, 98), South = Core + P(0, 102);
    const C Amethyst = Dye(0x5d37af), Deep = Dye(0x35205a);
    // Lower and upper suspension prongs cradle the floating prism.
    for (int J : {-1, 1})
    {
        const P Root = Site + P(0, 145 * J);
        Art.Gem(Root, 14, 34, Brass);
        Art.Gem(Root, 8, 22, Deep);
        Art.Gem(Root, 5, 12, Violet);
        for (int K : {-1, 1})
        {
            const P Spur = Site + P(K * 35, J * 82);
            Art.Tri(Root, Spur, Spur + P(-16 * K, 12 * J), Brass, Sun, Dye(0x6e4027));
            Art.Stroke(Spur, Spur + P(K * 3, -20 * J), Brass, 3.);
            Art.Gem(Spur, 5, 8, Sun);
        }
    }
    for (int J : {-1, 1})
    {
        const P Shoulder = Core + P(33 * J, -13);
        const P Hip = Core + P(23 * J, 25);
        const P LineEnd = Core + P(14 * J, -21);
        Art.Tri(North, Shoulder, LineEnd, Violet, J < 0 ? Sea : Amethyst, Deep);
        Art.Tri(Shoulder, LineEnd, Hip, J < 0 ? Violet : Amethyst, Deep, Violet);
        Art.Tri(South, LineEnd, Hip, Amethyst, J < 0 ? Violet : Deep, Sea);
        Art.Stroke(North, Shoulder, A(Ivory, .76), 1.5);
        Art.Stroke(Shoulder, Hip, A(Violet, .94), 2.);
        Art.Stroke(Hip, South, A(Sea, .71), 1.6);
    }
    const P Cut = Core + P(0, -21);
    Art.Tri(North, Cut - P(14, 0), Cut + P(14, 0), Ivory, Violet, Deep);
    Art.Tri(South, Cut - P(14, 0), Cut + P(14, 0), Deep, Amethyst, Violet);
    Art.Light(Cut, 33, 57, A(Sea, .2 + .36 * Shine));
    Art.Star(Cut, 8 + 9 * Shine, Ivory);
    // An inclined orbital arc passes in front of the crystal.
    auto Orbit = [&](double U) { return Core + P(59 * cos(U), 14 * sin(U) - Sign * 18 * cos(U)); };
    for (int I = 0; I < 30; ++I)
        Art.Stroke(Orbit(I * .112), Orbit((I + 1) * .112), A(Sun, .92), 1.65);
    const P Satellite = Orbit(1.57 + 1.35 * sin(T * 1.26));
    Art.Light(Satellite, 18, 18, A(Sun, .4));
    Art.Gem(Satellite, 4.5, 7, Sun);
}

struct Letter
{
    P Position;
    int Value;
    double Height;
    C Ink;
};
} // namespace Carvings

void Board::Traps()
{
    const auto &Grid = L(TEXT("grid"));
    if (Grid.IsEmpty() || Grid[0]->AsArray().IsEmpty())
        return;
    const int Rows = Grid.Num(), Cols = Grid[0]->AsArray().Num();
    const P Selected = Pair(TEXT("cursor")); // [row, column]
    const int Row = int(Selected.X), Col = int(Selected.Y);
    if (!Grid.IsValidIndex(Row) || !Grid[Row]->AsArray().IsValidIndex(Col))
        return;
    const double Step = FMath::Min(590. / Rows, 750. / Cols);
    const P Center(539, 456), Extent(Cols * Step * .5, Rows * Step * .5);
    const P Start = Center - Extent;
    auto Cell = [&](int I, int J) { return Start + P(I + .5, J + .5) * Step; };
    Accent = Dye(0xffbc66);
    Header(TEXT("The ruined corridor"));
    Carvings::Counter(*this, 966, TEXT("GRID"), FString::Printf(TEXT("%d x %d"), Cols, Rows), Ivory);
    Carvings::Counter(*this, 1110, TEXT("TRAPS"), FString::FromInt(int(N(TEXT("total")))), Sun);
    Side(TEXT("Reveal every safe plate."),
         TEXT("Numbers count nearby traps, including diagonals. Select a number to trace its neighbors."));

    const double Gap = 474. - Extent.X;
    for (int Sign : {-1, 1})
        Carvings::Lantern(*this, Center + P(Sign * (Extent.X + Gap * .5), 0), FMath::Min(1., Gap / 154.),
                          Sign);

    // Values come exclusively from Quest's visible grid. Plate wear depends
    // on location only. Neither the cursor nor flagging can disclose a trap.
    constexpr int Hidden = -1, Flagged = -2, Triggered = -3;
    const C Tints[] = {Mute, Dye(0x78c1ff), Green, Ruby, Dye(0xd49cff), Sun, Sea, Mute, Ivory};
    Box(Start.X, Start.Y, 2 * Extent.X, 2 * Extent.Y, Coal);
    TArray<Carvings::Letter> Digits;
    Digits.Reserve(Cols * Rows);
    const int Chosen = int(Grid[Row]->AsArray()[Col]->AsNumber());
    const bool Playing = S(TEXT("outcome")).IsEmpty();
    const bool Trace = Playing && Chosen > 0;
    const bool Hit = S(TEXT("outcome")) == TEXT("Loss") && !B(TEXT("forfeit")) && Chosen == Triggered;
    const bool CanPick = Playable();
    if (auto *Screen = QuestControls::FScreen::Painting(); CanPick && Screen)
        Screen->Repeat(true, true);
    int NearbyFlags = 0, NearbyHidden = 0;
    for (int J = 0; J < Rows; ++J)
    {
        const auto &Cells = Grid[J]->AsArray();
        for (int I = 0; I < Cols; ++I)
        {
            const int Value = int(Cells[I]->AsNumber());
            const P Q = Cell(I, J);
            const bool Neighbor = Trace && FMath::Abs(I - Col) <= 1 && FMath::Abs(J - Row) <= 1 &&
                                  (I != Col || J != Row);
            const double Delay = Value < 0 ? 0. : FMath::Min(.19, .019 * P(I - Col, J - Row).Size());
            const double Age = Carvings::Age(*this, J * Cols + I, Value, Delay);
            const double Wear = .5 + .38 * sin(59.4 * J + I * 11.57) + .12 * cos(3.75 * I - J);
            if (Value == Hidden || Value == Flagged)
            {
                Carvings::Plate(*this, Q, Step, Wear);
                if (Neighbor)
                {
                    NearbyFlags += Value == Flagged;
                    NearbyHidden += Value == Hidden;
                    Light(Q, Step * .68, Step * .68, A(Sea, .2));
                }
                if (Value == Flagged)
                    Carvings::Pennant(*this, Q, Step, Age);
            }
            else
            {
                const P Top = Q - P(.5 * Step - .65);
                const double W = Step - 1.3;
                const bool Impact = Hit && I == Col && J == Row;
                const C Well = Impact ? Dye(0xb72f24)
                               : Value == Triggered ? Dye(0x4b2232)
                                                   : Mix(Dye(0x12202c), Dye(0x1d3041), Wear);
                Fade(Top.X, Top.Y, W, W, Mix(Well, Coal, .42), Well);
                Box(Top.X + 1, Top.Y + W - 1, W - 2, 1, A(Mute, .13));
                if (Value == Triggered && !Impact)
                    Carvings::Skull(*this, Q, .76 * Step);
                else if (Value == 0)
                    Disc(Q, Step * .047, A(Mute, .42), 9);
                else if (Value > 0 && Value < int(UE_ARRAY_COUNT(Tints)))
                    Digits.Add(Carvings::Letter{Q, Value, .58 * Step, Tints[Value]});
                // A gold ripple crosses freshly opened plates without
                // delaying the number, cursor or any subsequent action.
                if (Value != Triggered && Age >= 0 && Age < .23)
                {
                    const double T = Smooth(Age / .23);
                    const double H = W * .38 * (1 - T);
                    Fade(Top.X, Top.Y, W, H, A(Sun, .04), A(Sun, .44 * (1 - T)));
                    Fade(Top.X, Top.Y + W - H, W, H, A(Sun, .38 * (1 - T)), A(Sun, .04));
                }
            }
            if (Value != Triggered)
                Carvings::Flare(*this, Q, Step, Age, Value == Flagged ? Ruby : Sun);
            // Keep every plate selectable for tracing. Only a hidden,
            // unflagged plate accepts Reveal, including the opening move.
            if (CanPick)
                Pick(TEXT("square"), J, I, Start.X + I * Step, Start.Y + J * Step, Step, Step,
                     Value == Hidden ? TEXT("Enter") : TEXT(""),
                     Value == Hidden || Value == Flagged ? TEXT("Text:f") : TEXT(""));
        }
    }
    Frame(Start.X, Start.Y, 2 * Extent.X, 2 * Extent.Y);
    if (Trace)
    {
        // Outline the exact visible neighborhood, clipped at the edge. Neither
        // the outline nor its counts assume a player flag is correct.
        const P NW = Cell(FMath::Max(0, Col - 1), FMath::Max(0, Row - 1)) - P(Step * .5 - 3);
        const P SE = Cell(FMath::Min(Cols - 1, Col + 1), FMath::Min(Rows - 1, Row + 1)) + P(Step * .5 - 3);
        const P Corners[] = {NW, P(SE.X, NW.Y), SE, P(NW.X, SE.Y)};
        for (int I = 0; I < 4; ++I)
        {
            const P From = Corners[I], To = Corners[(I + 1) % 4];
            Stroke(From, To, A(Night, .72), 4);
            Stroke(From, To, A(Sea, .84), 2);
        }
    }
    if (Playing)
        Carvings::Cursor(*this, Cell(Col, Row), Row * Cols + Col, Step);
    else if (Hit)
        Carvings::Blast(*this, Cell(Col, Row), Step, Now - History.Ages.FindRef(Row * Cols + Col));
    for (const auto &Digit : Digits)
        Text(FString::FromInt(Digit.Value), Digit.Position.X, Digit.Position.Y, Digit.Height, Digit.Ink,
             true);

    const int Remaining = int(N(TEXT("remaining")));
    Mark(1074, 416, 413, TEXT("Flags placed"), FString::FromInt(int(N(TEXT("flags")))));
    Mark(1074, 466, 413, TEXT("Unmarked estimate"), FString::FromInt(Remaining), Remaining < 0 ? Ruby : Sun);
    Rule(1074, 508, 413);
    Carvings::Plate(*this, {1095, 555}, 41, .3);
    Carvings::Pennant(*this, {1300, 555}, 47, 1.);
    Carvings::Skull(*this, {1095, 617}, 47);
    Disc({1300, 617}, 4, Mute, 10);
    Text(TEXT("Hidden"), 1131, 555, 21, Mute, false, false);
    Text(TEXT("Flagged"), 1334, 555, 21, Mute, false, false);
    Text(TEXT("Trap"), 1131, 617, 21, Mute, false, false);
    Text(TEXT("Empty"), 1334, 617, 21, Mute, false, false);
    Rule(1074, 672, 413);
    FString Status = Chosen == Flagged     ? TEXT("Flagged plate")
                     : !B(TEXT("started")) ? TEXT("Choose a plate to begin")
                     : Chosen == Hidden    ? TEXT("Hidden plate")
                     : Chosen == Triggered ? TEXT("Trap triggered")
                     : Chosen == 0         ? TEXT("Empty plate")
                                           : FString::Printf(TEXT("%d adjacent trap%s"), Chosen,
                                                     Chosen == 1 ? TEXT("") : TEXT("s"));
    Text(Status, 1280, Trace ? 705 : 719, 23, Chosen == Flagged || Hit ? Ruby : Accent, true, true, 407);
    if (Trace)
        Text(FString::Printf(TEXT("%d flag%s    ·    %d hidden"), NearbyFlags,
                             NearbyFlags == 1 ? TEXT("") : TEXT("s"), NearbyHidden),
             1280, 737, 20, Sea, true, false, 407);
    TArray<FString> Inactive;
    if (Chosen != Hidden)
        Inactive.Add(TEXT("Enter"));
    if (Chosen != Hidden && Chosen != Flagged)
        Inactive.Add(TEXT("F"));
    Keys({{TEXT("Arrows"), TEXT("Move")},
          {TEXT("Enter"), TEXT("Reveal")},
          {TEXT("F"), Chosen == Flagged ? TEXT("Unflag") : TEXT("Flag")}}, Inactive);
}

void Board::Matrix()
{
    const auto &Grid = L(TEXT("grid"));
    const auto &Given = L(TEXT("given"));
    const auto &Conflicts = L(TEXT("conflicts"));
    if (Grid.Num() != 9 || Given.Num() != Grid.Num() || Conflicts.Num() != Grid.Num())
        return;
    const P Selected = Pair(TEXT("cursor"));
    const int Row = int(Selected.X), Col = int(Selected.Y);
    const int Count = Grid.Num();
    const int UnderCursor = int(Grid[Row]->AsArray()[Col]->AsNumber());
    const int Open = int(N(TEXT("open"))), Total = Count * Count;
    const double Span = 594, Step = Span / Count;
    const P Center(539, 456), Start = Center - P(Span * .5);
    auto Cell = [&](int I, int J) { return Start + P(I + .5, J + .5) * Step; };
    Accent = Dye(0xc49aff);
    Header(TEXT("The ancient inscription"));
    Side(TEXT("Complete the inscription."),
         TEXT("Use each digit once per row, column and 3×3 square. Duplicates glow red."));
    for (int Sign : {-1, 1})
        Carvings::Astrolabe(*this, Center, Sign, Accent);

    Box(Start.X, Start.Y, Span, Span, Coal);
    TArray<Carvings::Letter> Digits;
    Digits.Reserve(Total);
    int FixedCount = 0, Conflicting = 0;
    int ClearRows[9] = {}, ClearColumns[9] = {}, ClearBoxes[9] = {};
    bool Locked = false, Clash = false, Blank = true;
    for (int J = 0; J < Count; ++J)
    {
        const auto &Cells = Grid[J]->AsArray();
        const auto &Inscribed = Given[J]->AsArray();
        const auto &Faults = Conflicts[J]->AsArray();
        for (int I = 0; I < Count; ++I)
        {
            const int Value = int(Cells[I]->AsNumber());
            const bool Fixed = Inscribed[I]->AsBool(), Warning = Faults[I]->AsBool();
            FixedCount += Fixed;
            Conflicting += Warning;
            if (Value && !Warning)
            {
                ++ClearRows[J];
                ++ClearColumns[I];
                ++ClearBoxes[J / 3 * 3 + I / 3];
            }
            if (J == Row && I == Col)
            {
                Locked = Fixed;
                Clash = Warning;
                Blank = Value == 0;
            }
            // Only the visible entry and Quest's own duplicate flag affect
            // feedback. The bridge never sends solution or candidate data.
            const double Age = Carvings::Age(*this, J * Count + I, Warning ? -Value : Value);
            const double Tap = 1. - Smooth(Age / .28);
            const C Ink = Warning ? Ruby : Fixed ? Ivory : Sea;
            const P Q = Cell(I, J);
            const C Stone = (I / 3 + J / 3) % 2 ? Dye(0x302b4e) : Dye(0x1d2444);
            const C Base = Warning                         ? Dye(0x591f39)
                           : Value && Value == UnderCursor ? Mix(Stone, Accent, .24)
                           : J == Row || I == Col          ? Mix(Stone, Accent, .095)
                           : Fixed                         ? Mix(Stone, Mute, .043)
                                                           : Stone;
            const double R = Step * .5 - 1;
            Fade(Q.X - R, Q.Y - R, R * 2, R * 2, Base, Mix(Base, Night, .51));
            Line(Q.X - R + 1, Q.Y - R, Q.X + R, Q.Y - R, A(Accent, .16), 1.5);
            if (Value == 0)
            {
                // Empty sockets are inset. Keep them dim against the clues.
                Quad(Q - P(5, 0), Q - P(0, 6), Q + P(5, 0), Q + P(0, 6), A(Coal, .89));
                for (int Jot : {-1, 1})
                    Stroke(Q + P(Jot * 5, 0), Q + P(0, 6), A(Accent, .55), 1.5);
            }
            else
            {
                if (!Fixed || Warning)
                {
                    Light(Q, R, R, A(Ink, .19 + .18 * Tap));
                    const P MarkAt = Q + P(0, R * .69);
                    if (Warning)
                    {
                        // Distinguish duplicates even without their color.
                        for (int Sign : {-1, 1})
                            Stroke(MarkAt + P(Sign * 8, -4), MarkAt + P(0, 1), Ruby, 2.5);
                    }
                    else
                        Stroke(MarkAt - P(7, 0), MarkAt + P(7, 0), A(Sea, .78), 2.);
                }
                Digits.Add(Carvings::Letter{Q, Value, Step * (.542 + .052 * Tap), Ink});
            }
            Carvings::Flare(*this, Q, Step, Age, Value == 0 ? Accent : Ink);
        }
    }
    // Broad gilded ribs enclose the nine smaller squares. Fine lines remain
    // free of extra marks so all eighty-one numbers are readable at a glance.
    for (int I = 3; I < Count; I += 3)
    {
        const double X = Start.X + I * Step, Y = Start.Y + I * Step;
        Line(X, Start.Y, X, Start.Y + Span, Coal, 8);
        Line(Start.X, Y, Start.X + Span, Y, Coal, 8);
        Line(X, Start.Y, X, Start.Y + Span, Brass, 4);
        Line(Start.X, Y, Start.X + Span, Y, Brass, 4);
        Line(X - 1, Start.Y, X - 1, Start.Y + Span, A(Sun, .72), 1.);
        Line(Start.X, Y - 1, Start.X + Span, Y - 1, A(Sun, .72), 1.);
    }
    Frame(Start.X, Start.Y, Span, Span);
    for (int I = 0; I <= Count; I += 3)
        for (int J = 0; J <= Count; J += 3)
        {
            const P Join = Start + P(I, J) * Step;
            Gem(Join, 10, 10, Coal);
            Gem(Join, 8, 8, Sun);
            Gem(Join, 5, 5, Dye(0x8450cf));
        }
    // IDs beyond the 81 digit cells keep the completion pulses separate
    // from entry feedback and the cursor. Opening a filled page stays quiet.
    for (int I = 0; I < Count; ++I)
    {
        Carvings::Trace(*this, Total + I, ClearRows[I] == Count,
                        Start + P(0., I * Step), P(Span, Step), Sea);
        Carvings::Trace(*this, Total + Count + I, ClearColumns[I] == Count,
                        Start + P(I * Step, 0.), P(Step, Span), Sea);
        Carvings::Trace(*this, Total + 2 * Count + I, ClearBoxes[I] == Count,
                        Start + P(I % 3, I / 3) * (Step * 3.), P(Step * 3.), Sun);
    }
    if (S(TEXT("outcome")).IsEmpty())
        Carvings::Cursor(*this, Cell(Col, Row), Row * Count + Col, Step);
    for (const auto &Digit : Digits)
        Text(FString::FromInt(Digit.Value), Digit.Position.X, Digit.Position.Y, Digit.Height, Digit.Ink,
             true);

    Squares(Count, Count, Start, Step, {}, TEXT("BackSpace"));
    Carvings::Counter(*this, 966, TEXT("GIVEN"), FString::FromInt(FixedCount), Ivory);
    Carvings::Counter(*this, 1110, TEXT("OPEN"), FString::FromInt(Open), Open == 0 ? Green : Sun);
    Mark(1074, 414, 413, TEXT("Your entries"),
         FString::Printf(TEXT("%d / %d"), Total - FixedCount - Open, Total - FixedCount), Sea);
    Gauge(1075, 448, 409, 10, double(Total - Open - FixedCount) / FMath::Max(1, Total - FixedCount), Sea);
    Mark(1074, 501, 413, TEXT("Cursor"), FString::Printf(TEXT("R%d  C%d"), Row + 1, Col + 1));
    Mark(1074, 548, 413, TEXT("Conflicts"), FString::FromInt(Conflicting), Conflicting ? Ruby : Mute);
    Rule(1074, 583, 413);
    Gem({1086, 627}, 8, 10, Ivory);
    Gem({1282, 627}, 8, 10, Sea);
    Text(TEXT("Fixed sigils"), 1107, 627, 20, Ivory, false, false);
    Text(TEXT("Your sigils"), 1303, 627, 20, Sea, false, false);
    Rule(1074, 672, 413);
    const FString Status = Clash    ? TEXT("Repeated sigil")
                           : Locked ? TEXT("Fixed sigil")
                           : Blank  ? TEXT("Enter a number")
                                    : TEXT("Your sigil");
    Text(Status, 1280, 719, 23, Clash ? Ruby : Locked ? Ivory : Blank ? Accent : Sea, true, true, 408);
    TArray<FString> Inactive;
    if (Locked)
        Inactive.Add(TEXT("1 - 9"));
    if (Locked || Blank)
        Inactive.Add(TEXT("Backspace / Del"));
    if (auto *Screen = QuestControls::FScreen::Painting(); Screen && Screen->Controller() && Playable() &&
        !Locked && Screen->OfferDigits(1, 9))
    {
        Keys({{TEXT("Arrows"), TEXT("Move")}, {TEXT("Digits"), FString::Printf(TEXT("Digit   %d"), Screen->Digit())},
              {FString::FromInt(Screen->Digit()), FString::Printf(TEXT("Place %d"), Screen->Digit())},
              {TEXT("Backspace / Del"), TEXT("Clear")}}, Inactive);
        return;
    }
    Keys({{TEXT("Arrows"), TEXT("Move")},
          {TEXT("1 - 9"), TEXT("Place")},
          {TEXT("Backspace / Del"), TEXT("Clear")}}, Inactive);
}
} // namespace Trials

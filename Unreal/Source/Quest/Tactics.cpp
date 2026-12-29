#include "Challenges.h"

namespace Trials
{
namespace TacticArt
{
// Coordinates in the presentation model are (row, column). The tabletop is
// always viewed from the player's side, including while the other side thinks.
constexpr double CX = 800., CY = 455.;
constexpr int Matrix = 15 * 15;

const C Bronze = Dye(0x76412a), Honey = Dye(0xf8c06f), Marble = Dye(0xffefc8),
        Iron = Dye(0x455776), Lake = Dye(0x137070), CoalBlue = Dye(0x0b1421),
        Jade = Dye(0x64eacd), Garnet = Dye(0xff7350);

static P ReadPoint(const TSharedPtr<FJsonValue> &Value)
{
    const List &Row = Value->AsArray();
    return {Row[0]->AsNumber(), Row[1]->AsNumber()};
}

// A chased brass annulus with a cut, light-catching upper edge.
static void Bezel(Board &Art, P O, double R, double W, C Rim)
{
    Art.Ring(O, R, Coal, W + 2.6, 52);
    Art.Ring(O, R, Mix(Rim, Bronze, .7), W, 52);
    Art.Arc(O, R, 2.92, 5.43, Rim, W, 24);
    Art.Arc(O, R + W * .34, 3.38, 4.7, Ivory, W * .27, 16);
    Art.Arc(O, R - W * .36, .35, 2.2, Rim, W * .24, 16);
}

static void Stone(Board &Art, P Q, double R, bool Pale, C Crest = C::Transparent)
{
    const C Body = Pale ? Dye(0xdac49e) : Dye(0x1b2a3c);
    const C Rim = Pale ? Dye(0x886445) : Dye(0x070e19);
    const C Glow = Pale ? Dye(0xfffbe8) : Dye(0x6689a4);
    const int Steps = R > 19. ? 32 : 20;
    Art.Light(Q + P(.16, .34) * R, R * 1.46, R * 1.35, A(Coal, .8), Steps);
    Art.Ellipse(Q + P(0, R * .13), R * 1.03, R * .96, A(Coal, .81), Steps);
    Art.Disc(Q, R, Rim, Steps);
    Art.Disc(Q - P(0, R * .035), R * .91, Body, Steps);
    Art.Light(Q - P(.24, .34) * R, R * .94, R * .89, A(Glow, .85), Steps);
    Art.Arc(Q, R * .9, 3.47, 5.19, A(Glow, .83), R * .085, 15);
    Art.Arc(Q, R * .9, .42, 1.92, A(Rim, .67), R * .08, 14);
    Art.Ellipse(Q - P(.35, .54) * R, R * .21, R * .069, A(Glow, .75), 12);
    if (Crest.A > 0.)
    {
        Bezel(Art, Q, R * .89, R * .12, Honey);
        Art.Disc(Q, R * .69, Mix(Crest, Coal, .83), Steps);
        Art.Ring(Q, R * .6, A(Crest, .58), 1.35, 24);
        for (int I = 0; I < 4; ++I)
        {
            const P D = Ray(Tau * I / 4.);
            Art.Gem(Q + D * R * .55, 1.75, 1.75, Sun);
        }
        if (Pale)
        {
            Art.Gem(Q, R * .36, R * .48, Honey);
            Art.Gem(Q, R * .27, R * .39, Crest);
        }
        else
        {
            Art.Disc(Q, R * .36, Honey, 16);
            Art.Disc(Q, R * .3, Crest, 16);
            Art.Gem(Q, R * .13, R * .24, Ivory);
        }
    }
}

// Turned ivory and blue-black steel. Each band has the same key light and
// a thin reflected rim. The silhouette carries rank even at a small HUD size.
static void Carving(Board &Art, P O, int Code, double Size)
{
    if (Size <= .01)
        return;
    const bool White = Code > 0;
    const int Rank = FMath::Abs(Code);
    const C Outline = White ? Dye(0x392623) : Dye(0x050b18);
    const C Face = White ? Dye(0xe4c392) : Dye(0x28344d);
    const C High = White ? Dye(0xfffae1) : Dye(0x687fa1);
    const C Shade = White ? Dye(0x90603b) : Dye(0x111529);
    const C Trim = White ? Honey : Dye(0xa9b3dc);
    const C Jewel = White ? Dye(0x29eadb) : Dye(0xff6246);
    auto At = [&](double X, double Y) { return O + P(White ? X : -X, Y) * Size; };
    auto Pen = [&](P Start, P Stop, C Ink, double Width) { Art.Stroke(Start, Stop, Ink, Width * Size); };
    auto Band = [&](double Y, double W, double EndY, double EndW, bool Gilt = false)
    {
        const C Top = Gilt ? Trim : Face, Light = Gilt ? Mix(Trim, Ivory, .59) : High;
        const C Edge = Gilt ? Mix(Trim, Outline, .74) : Shade;
        const double Cuts[] = {-1, -.81, -.47, -.1, .48, .86, 1};
        const C Inks[] = {Edge, Top, Light, Top, Edge, Shade, Top};
        for (int I = 0; I < 6; ++I)
        {
            const P U = At(Cuts[I] * W, Y), V = At(Cuts[I + 1] * W, Y);
            const P S = At(Cuts[I] * EndW, EndY), T = At(Cuts[I + 1] * EndW, EndY);
            Art.Tri(U, V, T, Inks[I], Inks[I + 1], Inks[I + 1]);
            Art.Tri(U, T, S, Inks[I], Inks[I + 1], Inks[I]);
        }
        for (int J : {-1, 1})
            Pen(At(J * W, Y), At(J * EndW, EndY), Outline, 1.9);
    };
    const double Width = Rank == 1 ? 17 : 22;
    Art.Ellipse(At(2, 26), (Width + 2) * Size, 5.5 * Size, A(Coal, .66), 18);
    Art.Ellipse(At(0, 24), Width * Size, Size * 4.5, Outline, 20);
    Band(15, Width - 6, 20, Width - 2);
    Band(20, Width - 2, 24, Width, true);
    Pen(At(-Width, 24), At(Width, 24), Outline, 2);
    Pen(At(-Width + 2, 20), At(Width - 2, 20), Outline, 1.8);
    if (Rank == 2)
    {
        // Swept mane, horse's profile, pointed ear and reins.
        Art.Quad(At(-15, 15), At(-17, -8), At(-5, -24), At(4, -6), Outline);
        Art.Quad(At(-12, 1), At(-2, -13), At(4, -10), At(14, 16), Outline);
        Art.Quad(At(-8, -21), At(5, -22), At(21, -8), At(15, 1), Outline);
        Art.Tri(At(-11, -30), At(2, -19), At(-12, -13), Outline);
        Art.Quad(At(-12, 14), At(-12, 1), At(-2, -16), At(10, 14), Face);
        Art.Tri(At(-12, 12), At(-11, -7), At(1, -19), Shade, High, High);
        Art.Tri(At(-3, -6), At(4, -1), At(10, 14), High, High, Shade);
        for (int I = 0; I < 4; ++I)
        {
            const double X = -11 + I * 1.6, Y = 10 - I * 6;
            Art.Tri(At(X, Y), At(X - 8, Y + 4), At(X + 2, Y - 10), Face, Outline, Trim);
            Pen(At(X - 8, Y + 4), At(X + 2, Y - 10), Outline, 1.1);
        }
        Art.Quad(At(-8, -19), At(4, -20), At(18, -8), At(14, -2), Face);
        Art.Tri(At(-8, -26), At(-1, -19), At(-9, -11), Trim, Face, Shade);
        Art.Tri(At(-3, -17), At(4, -20), At(17, -8), High);
        Art.Tri(At(-5, -9), At(2, -12), At(14, -3), Shade);
        Pen(At(1, -14), At(5, -16), Outline, 3);
        Pen(At(10, -6), At(14, -12), Trim, 2.2);
        Pen(At(-6, -7), At(11, -6), Trim, 1.5);
        Art.Disc(At(3, -15), Size * 1.35, Jewel, 8);
        Art.Gem(At(-5, -6), 3 * Size, 3.8 * Size, Trim);
    }
    else if (Rank == 4)
    {
        Band(-10, 10, 15, 14);
        Band(-15, 16, -8, 11, true);
        Band(-20, 16, -15, 16);
        Pen(At(-16, -20), At(16, -20), Outline, 1.7);
        for (int I : {-1, 0, 1})
        {
            const double X = 12 * I;
            Pen(At(X, -26), At(X, -20), Outline, 9.2);
            Pen(At(X, -25), At(X, -19), I == -1 ? High : Face, 6.5);
            Pen(At(X - 3, -25), At(X + 3, -25), Trim, 1.7);
        }
        Pen(At(0, -3), At(0, 7), Outline, 4);
        Art.Tri(At(-2, -3), At(0, -6), At(2, -3), Outline);
    }
    else
    {
        const double Collar = Rank == 1 ? 2 : -5;
        Band(Collar, 6, 10, 8);
        Band(10, 8, 15, Width - 6);
        Band(Collar - 3, 12, Collar + 1, 8, true);
        Pen(At(-12, Collar - 3), At(12, Collar - 3), Outline, 1.9);
        if (Rank == 1)
        {
            const P Q = At(0, -10);
            Art.Disc(Q, 11.3 * Size, Outline, 24);
            Art.Disc(Q, 9.5 * Size, Shade, 24);
            Art.Disc(At(-1, -11), 8.5 * Size, Face, 24);
            Art.Light(At(-4, -14), 7 * Size, 7 * Size, High, 18);
            Art.Arc(Q, 8.7 * Size, 3.55, 5.01, High, 1.75 * Size, 11);
        }
        else if (Rank == 3)
        {
            Art.Ellipse(At(0, -14), 11 * Size, 9 * Size, Outline, 24);
            Art.Tri(At(-10, -18), At(0, -31), At(10, -18), Outline);
            Art.Ellipse(At(0, -14), 9.2 * Size, 7.3 * Size, Face, 20);
            Art.Tri(At(-9, -16), At(0, -29), At(9, -16), High, High, Shade);
            Pen(At(-1, -13), At(8, -23), Outline, 3.1);
            Art.Gem(At(0, -28), 2.5 * Size, 3.6 * Size, Trim);
        }
        else if (Rank == 5)
        {
            // A lined, shadowed crown stays readable on a pale square.
            Art.Ellipse(At(0, -16), 14.5 * Size, 8.3 * Size, Outline, 24);
            Art.Ellipse(At(0, -16), 12.7 * Size, 6.7 * Size, Mix(Jewel, Night, .81), 22);
            Band(-15, 15, -7, 10);
            for (int J = -2; J <= 2; ++J)
            {
                const double X = J * 8.4, Y = -27 + 2.3 * FMath::Abs(J);
                const P Tip = At(X, Y);
                Pen(Tip, At(J * 5.6, -13), Outline, 5.3);
                Art.Tri(At(J * 5.6 - 5.2, -13), Tip, At(J * 5.6 + 5.2, -13), Outline);
                Art.Tri(At(J * 5.6 - 4.8, -12), Tip, At(J * 5.6 + 4.8, -12), Shade, Trim, High);
                Art.Disc(Tip, 3.65 * Size, Outline, 8);
                Art.Disc(Tip, 2.15 * Size, Trim, 8);
            }
            Pen(At(-14, -10), At(14, -10), Outline, 5.6);
            Pen(At(-13, -10), At(13, -10), Trim, 2.6);
            Art.Gem(At(0, -12), 5 * Size, 6 * Size, Outline);
            Art.Gem(At(0, -12), 3.6 * Size, 4.9 * Size, Jewel);
        }
        else if (Rank == 6)
        {
            Art.Ellipse(At(0, -13), 14 * Size, 7.7 * Size, Outline, 24);
            Art.Ellipse(At(0, -13), 12 * Size, 6.3 * Size, Face, 24);
            for (int Pass : {0, 1})
            {
                const C Ink = Pass ? Trim : Outline;
                const double W = Pass ? 4.4 : 8.1;
                Pen(At(0, -32), At(0, -14), Ink, W);
                Pen(At(-7.7, -25), At(7.7, -25), Ink, W);
            }
            Pen(At(-12, -11), At(12, -11), Trim, 3);
            Art.Gem(At(0, -11), 3 * Size, 4 * Size, Jewel);
        }
    }
    Pen(At(6 - Width, 15), At(Width - 6, 15), Outline, 1.8);
    Pen(At(6 - Width, 16.4), At(5, 16.4), Trim, 1.4);
}


// Paired oath banners. Portraits are metal reliefs on cloth, so the active
// player's light can catch the bevels without obscuring any intersections.
static void Banner(Board &Art, double X, bool Player, C Tint, bool Active)
{
    const double Glow = Active ? .75 + .14 * sin(Art.Idle * 4) : .22;
    const C Cloth = Mix(Tint, CoalBlue, .88), Deep = Mix(Cloth, Coal, .68);
    const C Edge = Mix(Brass, Honey, Glow), Bright = Mix(Tint, Ivory, .29);
    const P O(X, 269);
    auto At = [&](double U, double V) { return O + P(U, V); };
    Art.Light(O, 218, 185, A(Tint, Glow * .24));
    const double Sway = sin(Art.Idle * 1.4 + X) * 2.2;
    for (int I = -10; I < 10; ++I)
    {
        auto Hem = [&](int J)
        {
            return At(J * 9.7 + Sway, 126 - FMath::Abs(J) * 4.8 - 18 * (FMath::Abs(J) == 8));
        };
        auto Fold = [&](int J) { return Mix(Deep, Cloth, .5 + .46 * cos(J * 1.87)); };
        const P T = At(I * 9.7, -100), U = T + P(9.7, 0);
        const P V = Hem(I + 1), W = Hem(I);
        Art.Tri(T, U, V, Fold(I), Fold(I + 1), Mix(Fold(I + 1), Deep, .31));
        Art.Tri(T, V, W, Fold(I), Mix(Fold(I + 1), Deep, .31), Mix(Fold(I), Deep, .31));
        Art.Stroke(W, V, Brass, 2.4);
        Art.Stroke(W - P(0, 7), V - P(0, 7), A(Edge, .68), 1.45);
    }
    for (int J : {-1, 1})
    {
        Art.Stroke(At(J * 95, -100), At(J * 95 + Sway, 78), Bronze, 5);
        Art.Stroke(At(J * 92, -100), At(J * 92 + Sway, 79), Edge, 1.6);
        Art.Gem(At(J * 79 + Sway, 54), 6, 11, Edge);
    }
    Art.Line(X - 129, 165, X + 129, 165, Coal, 14);
    Art.Line(X - 129, 165, X + 129, 165, Bronze, 9);
    Art.Line(X - 129, 162, X + 129, 162, Edge, 2.5);
    for (int J : {-1, 1})
    {
        Art.Gem({X + J * 132., 165}, 16, 10, Honey);
        Art.Gem({X + J * 132., 165}, 8, 6, Tint);
        for (double D : {66., 81.})
        {
            Art.Box(X + J * D - 4, 158, 8, 16, Bronze);
            Art.Box(X + J * D - 2, 158, 3, 16, Sun);
        }
        for (int K = 0; K < 4; ++K)
        {
            const P Tip = At(J * (155 - K * 15), -40 + K * 40 / 2.);
            const P A0 = At(J * 68, -37 + K * 19);
            const P A1 = A0 + P(0, 34);
            Art.Tri(A0, Tip + P(J * 6., -2), A1 + P(0, 4), Coal);
            Art.Tri(A0, Tip, A1, Brass, Edge, Bronze);
            Art.Tri(A0 + P(0, 3), Tip - P(J * 8., -3), A1 - P(0, 8), Deep, Cloth, Night);
            Art.Stroke(Tip, A0, Honey, 1.6);
        }
    }
    Art.Disc(O, 89, Night, 56);
    Bezel(Art, O, 87, 5.5, Edge);
    Bezel(Art, O, 78, 2.2, Edge);
    for (int I = 0; I < 28; ++I)
        Art.Gem(O + Ray(Tau * I / 28.) * 82, 1.8, 2.3, Edge);
    Art.Light(O - P(4, 10), 76, 69, A(Tint, .36 + Glow * .29), 40);
    for (int I = 0; I < 16; ++I)
    {
        const double R = Tau * I / 16;
        Art.Tri(O + Ray(R) * 75, O + Ray(R - .13) * 47, O + Ray(R + .13) * 47, A(Tint, .26));
    }
    if (Player)
    {
        // Closed, winged field helm. Angular face plates converge on the
        // nasal guard, leaving a single dark opening for the visor.
        const C Steel = Dye(0x618093), Cold = Dye(0xbfdad8), Dark = Dye(0x1e3445);
        for (int J : {-1, 1})
        {
            auto Q = [&](double U, double V) { return At(J * U, V); };
            Art.Quad(Q(0, -53), Q(28, -34), Q(34, 26), Q(0, 60), Coal);
            Art.Tri(Q(0, -53), Q(28, -34), Q(0, -6), Cold, J < 0 ? Steel : Dark, Steel);
            Art.Tri(Q(28, -34), Q(32, -5), Q(0, -6), Steel, Dark, Cold);
            Art.Tri(Q(20, -15), Q(56, -49), Q(32, 12), Edge, Honey, Bronze);
            Art.Tri(Q(30, -13), Q(51, -39), Q(34, -4), Cloth);
            Art.Quad(Q(6, 3), Q(32, -4), Q(31, 31), Q(0, 56), Dark);
            Art.Tri(Q(7, 3), Q(27, -2), Q(3, 50), Steel, Cold, Dark);
            Art.Tri(Q(27, -2), Q(23, 23), Q(3, 50), Cold, Dark, Steel);
            Art.Stroke(Q(34, -9), Q(6, -3), Coal, 9);
            Art.Stroke(Q(29, -9), Q(9, -4), Tint, 2.6);
            Art.Stroke(Q(0, -7), Q(34, -15), Edge, 4);
            Art.Stroke(Q(29, 29), Q(2, 57), Honey, 2.8);
            for (int I = 0; I < 3; ++I)
                Art.Stroke(Q(12 + I * 4, 10 - I * 2), Q(10 + I * 4, 23 - I * 3), Coal, 2.3);
        }
        Art.Tri(At(-6, -9), At(0, -67), At(6, -9), Honey, Sun, Bronze);
        Art.Tri(At(-6, -8), At(0, 42), At(6, -8), Sun, Brass, Bronze);
        Art.Gem(At(0, -14), 9, 14, Honey);
        Art.Gem(At(0, -14), 6, 10, Tint);
    }
    else if (Art.Kind == TEXT("Go"))
    {
        // The old master wears a wide, ribbed travelling hat and a silver
        // beard. The brim casts a deep shadow across the eye sockets.
        Art.Ellipse(O, 39, 49, Coal, 40);
        for (int J : {-1, 1})
        {
            auto Q = [&](double U, double V) { return At(J * U, V); };
            Art.Tri(Q(1, 39), Q(62, 21), Q(28, 64), Lake, Brass, Deep);
            Art.Tri(Q(7, 41), Q(54, 29), Q(30, 66), Deep, Lake, Night);
            Art.Tri(Q(0, 58), Q(31, 18), Q(0, 4), Mute, Iron, Ivory);
            Art.Tri(Q(2, 61), Q(16, 17), Q(3, 11), Mute, Iron, Marble);
            Art.Tri(Q(14, 55), Q(33, 11), Q(17, 16), Iron, Mute, Iron);
            Art.Tri(Q(2, 11), Q(29, 18), Q(38, 35), Ivory, Mute, Iron);
            Art.Tri(Q(8, 5), Q(25, 0), Q(15, 7), Sun);
            Art.Tri(Q(7, 2), Q(38, -8), Q(14, -6), Ivory, Mute, Iron);
            Art.Tri(Q(0, -64), Q(67, -6), Q(0, -17), Bronze, Brass, Night);
            for (int I = 0; I < 7; ++I)
            {
                auto Brim = [&](int K) { return Q(K * 9.35, -17 + K * K * .21); };
                Art.Tri(Q(0, -61), Brim(I), Brim(I + 1), Honey,
                        J < 0 ? Brass : Bronze, J < 0 ? Honey : Brass);
                Art.Stroke(Brim(I), Brim(I + 1), Sun, 2.3);
            }
            Art.Stroke(Q(0, -30), Q(45, -26), Bronze, 6);
            Art.Stroke(Q(0, -30), Q(45, -26), Honey, 1.4);
            Art.Stroke(Q(40, -11), Q(42, 17), Honey, 1.5);
            Art.Gem(Q(42, 18), 4, 7, Jade);
        }
        Art.Gem(At(0, -29), 8, 11, Bronze);
        Art.Gem(At(0, -29), 5, 8, Jade);
    }
    else if (Art.Kind == TEXT("Gomoku"))
    {
        // The wandering strategist's lacquered cheek guards, braid and
        // sunburst headband follow the colors of her woven board.
        Art.Ellipse(At(0, -34), 37, 33, Coal, 36);
        Art.Ellipse(O, 40, 57, Coal, 36);
        const C Silk = Dye(0xb63429);
        for (int J : {-1, 1})
        {
            auto Q = [&](double U, double V) { return At(J * U, V); };
            Art.Tri(Q(0, 42), Q(62, 21), Q(26, 63), Silk, Bronze, Coal);
            Art.Stroke(Q(0, 40), Q(56, 24), Brass, 4);
            Art.Tri(Q(0, 12), Q(28, 4), Q(1, 39), Garnet, Silk, Bronze);
            Art.Tri(Q(24, 13), Q(34, 10), Q(17, 35), Honey, Brass, Bronze);
            Art.Tri(Q(5, 0), Q(27, -9), Q(14, 2), Ivory, Tint, Honey);
            Art.Stroke(Q(8, -7), Q(24, -14), Bronze, 2.5);
            Art.Tri(Q(0, -11), Q(49, -39), Q(24, -38), Tint, Silk, Bronze);
            Art.Tri(Q(4, -15), Q(61, -32), Q(34, -19), Honey, Sun, Brass);
            Art.Tri(Q(29, -18), Q(46, -18), Q(51, 27), Bronze, Garnet, Silk);
            Art.Tri(Q(28, -16), Q(40, -9), Q(49, 36), Night, Silk, Coal);
            for (int K = 0; K < 5; ++K)
                Art.Gem(Q(35 + 2.1 * sin(K * 2.), K * 8 + 9), 5, 7, K % 2 ? Iron : Brass);
            Art.Stroke(Q(6, -40), Q(35, -58), Edge, 3.8);
            Art.Gem(Q(34, -58), 4, 4, Garnet);
        }
        Art.Disc(At(0, -29), 15, Bronze);
        Art.Disc(At(0, -29), 12, Honey);
        Art.Disc(At(0, -29), 9, Silk);
        Art.Star(At(0, -29), 10, Ivory);
    }
    else
    {
        const bool Elder = Art.Kind == TEXT("Morris");
        const C Robe = Mix(Tint, Night, .74);
        Art.Ellipse(O, 39, 53, Coal, 32);
        for (int J : {-1, 1})
        {
            auto Q = [&](double U, double V) { return At(J * U, V); };
            if (Elder)
            {
                Art.Tri(Q(30, -9), Q(61, -52), Q(42, 34), Edge, Honey, Bronze);
                Art.Tri(Q(28, -10), Q(57, -41), Q(40, 24), Deep, Cloth, Night);
            }
            Art.Tri(Q(0, -63), Q(39, -32), Q(0, -20), Bright, Robe, Deep);
            Art.Tri(Q(0, -20), Q(39, -32), Q(33, -7), Robe, Deep, Robe);
            Art.Tri(Q(39, -32), Q(54, 29), Q(29, 18), Robe, Robe, Coal);
            Art.Tri(Q(54, 29), Q(20, 61), Q(29, -12), Robe, Deep, Cloth);
            Art.Tri(Q(0, 37), Q(47, 23), Q(16, 64), Deep, Robe, Night);
            Art.Stroke(Q(0, -20), Q(31, -9), Edge, 2.5);
            Art.Stroke(Q(31, -9), Q(36, 22), Brass, 2.8);
            Art.Stroke(Q(0, 48), Q(43, 22), Edge, 3);
            Art.Tri(Q(5, 5), Q(24, 0), Q(13, 8), Bright, Tint, Honey);
            Art.Light(Q(15, 4), 18, 10, A(Tint, .46));
            if (Elder)
            {
                Art.Tri(Q(0, 13), Q(23, 21), Q(0, 65), Ivory, Iron, Mute);
                Art.Tri(Q(0, 15), Q(15, 22), Q(6, 52), Mute, Iron, Dye(0x91a4af));
                Art.Tri(Q(2, 14), Q(30, 20), Q(26, 36), Ivory, Mute, Iron);
            }
            if (!Elder)
            {
                Art.Stroke(Q(0, -59), Q(35, -31), Mix(Tint, Night, .55), 4);
                Art.Tri(Q(12, -26), Q(31, -11), Q(42, 8), Robe, Deep, Night);
                Art.Tri(Q(0, 10), Q(21, 19), Q(0, 37), Deep, Robe, Coal);
                Art.Gem(Q(28, 26), 3, 5, Edge);
            }
        }
        Art.Gem(At(0, -31), 8, 14, Edge);
        Art.Gem(At(0, -31), 5, 10, Tint);
    }
    Art.Gem(At(0, 85), 13, 20, Edge);
    Art.Gem(At(0, 85), 8, 14, Tint);
    if (Active)
    {
        const P Flare = O + Ray(4.2 + .41 * sin(Art.Idle * 1.4)) * 87;
        Art.Light(Flare, 26, 25, A(Honey, .57));
        Art.Star(Flare, 10 + 4 * sin(Art.Idle * 4), Ivory);
    }
}


// The 24 sockets follow Quest's reading order, including the gap in the
// middle rank. Each line below is one straight engraved channel.
constexpr int Mills[][3] = {
    {0,1,2}, {3,4,5}, {6,7,8}, {9,10,11}, {12,13,14}, {15,16,17}, {18,19,20}, {21,22,23},
    {0,9,21}, {3,10,18}, {6,11,15}, {1,4,7}, {16,19,22}, {8,12,17}, {5,13,20}, {2,14,23}
};

struct Table
{
    Board &Art;
    Memory &Record;
    bool Chess, Morris, Go, Thinking, Finished, Taking, NoTurn;
    int Count, Width, Cursor, Picked, Last, StartSquare;
    int Men[Matrix]{}, Totals[2]{};
    bool Legal[Matrix]{};
    double Beat;
    C Friend, Foe;
    explicit Table(Board &In) : Art(In), Record(In.History)
    {
        Chess = Art.Kind == TEXT("Chess");
        Morris = Art.Kind == TEXT("Morris");
        Go = Art.Kind == TEXT("Go");
        Finished = !Art.S(TEXT("outcome")).IsEmpty();
        Thinking = Art.B(TEXT("ai")) && !Finished;
        // In a terminal reply the original AI can stop thinking without
        // handing the turn back. Never announce a turn the player cannot
        // take, nor synthesize a result or play on the opponent's behalf.
        NoTurn = Chess && !Thinking && !Finished && Art.D.HasField(TEXT("turnWhite")) &&
                 Art.B(TEXT("white")) != Art.B(TEXT("turnWhite"));
        Taking = Art.B(TEXT("capture"));
        Width = Chess ? 8 : int(Art.N(TEXT("w")));
        Beat = .5 + .5 * sin(Art.Idle * 4.);
        Friend = Go ? Sea : Morris ? Jade : Dye(0x62dffd);
        Foe = Go ? Honey : Chess ? Dye(0xe680af) : Garnet;
        const auto &Pieces = Art.L(TEXT("pieces"));
        Count = FMath::Min(Pieces.Num(), Matrix);
        Cursor = Morris ? int(Art.N(TEXT("cur"))) : Index(Art.Pair(TEXT("cursor")));
        Picked = Morris ? int(Art.N(TEXT("picked"), -1)) : Index(Art.Pair(TEXT("selected")));
        StartSquare = Last = -1;
        if (Chess)
        {
            const auto &Move = Art.L(TEXT("last"));
            if (Move.Num() == 2)
            {
                StartSquare = Index(ReadPoint(Move[0]));
                Last = Index(ReadPoint(Move[1]));
            }
        }
        else
            Last = Morris ? int(Art.N(TEXT("lastIndex"), -1)) : Index(Art.Pair(TEXT("last")));
        if (!Thinking && !Finished && !Go)
            for (const auto &Value : Art.L(TEXT("legal")))
            {
                const int I = Morris ? int(Value->AsNumber()) : Index(ReadPoint(Value));
                if (I >= 0 && I < Count)
                    Legal[I] = true;
            }
        for (int I = 0; I < Count; ++I)
        {
            Men[I] = int(Pieces[I]->AsNumber());
            if (Men[I])
                Totals[Ours(Men[I]) ? 0 : 1]++;
        }
        Advance();
    }
    bool Ours(int Code) const { return Chess ? Code > 0 : Code == 1; }
    int Index(P RC) const { return RC.X < 0 || RC.Y < 0 ? -1 : int(RC.X) * Width + int(RC.Y); }
    P Point(int I) const
    {
        if (Morris)
        {
            constexpr int X[] = {0,3,6,1,3,5,2,3,4,0,1,2,4,5,6,2,3,4,1,3,5,0,3,6};
            constexpr int Y[] = {0,0,0,1,1,1,2,2,2,3,3,3,3,3,3,4,4,4,5,5,5,6,6,6};
            return P(CX, CY) + P(X[I] - 3, Y[I] - 3) * 82;
        }
        const double Half = (Width - 1) * .5;
        const double Step = Chess ? 70. : (Go ? 488. : 516.) / (Width - 1);
        return P(CX, CY) + P(I % Width - Half, I / Width - Half) * Step;
    }

    // Interpolate consecutive *observed* positions. A capture can clear many
    // stones at once, while castling moves two pieces in a single update.
    static constexpr int From = Matrix, Removed = Matrix * 2, Taken = Matrix * 3;
    void Advance()
    {
        if (!Record.Values.Num())
        {
            for (int I = 0; I < Count; ++I)
                Record.Values.Add(I, Men[I]);
            return;
        }
        bool Leaves[Matrix]{};
        bool Changed = false;
        int Captures = 0;
        const double Now = Art.Now;
        for (int I = 0; I < Count; ++I)
        {
            const int Old = Record.Values.FindRef(I);
            if (!Men[I] || Men[I] == Old)
                continue;
            int Source = -1;
            if (Chess || Morris)
                for (int J = 0; J < Count; ++J)
                    if (!Men[J] && (Record.Values.FindRef(J) == Men[I] || (J == StartSquare && I == Last)))
                    {
                        Source = J;
                        Leaves[J] = true;
                        break;
                    }
            Record.Values.Add(From + I, Source);
            Record.Ages.Add(I, Now);
        }
        for (int I = 0; I < Count; ++I)
        {
            const int Old = Record.Values.FindRef(I);
            if (Old == Men[I])
                continue;
            Changed = true;
            if (Old && !Leaves[I])
            {
                ++Captures;
                Record.Ages.Add(Removed + I, Now + (Men[I] ? .125 : 0.));
                Record.Values.Add(Removed + I, Old);
            }
            Record.Values.Add(I, Men[I]);
        }
        if (Changed)
            Record.Values.Add(Taken, Captures);
    }
    double Age(int I) const
    {
        const double *Time = Record.Ages.Find(I);
        return Time ? Art.Now - *Time : 100.;
    }
    void Surround()
    {
        const P Center(CX, CY);
        Art.Light(Center, 502, 427, A(Brass, .2));
        for (int Sign : {-1, 1})
        {
            const P S(Sign, 0);
            for (int J : {-1, 1})
            {
                const P T(0, J);
                const P Corner = Center + S * 304. + T * 280.;
                Art.Tri(Corner, Corner - T * 121., Corner + S * 30. - T * 31., Brass, Night, Bronze);
                Art.Stroke(Corner, Corner + S * 30. - T * 31., Honey, 2);
                Art.Gem(Corner + S * 12. - T * 32., 5, 9, Brass);
            }
            for (int I = -3; I <= 3; ++I)
            {
                const P O = Center + S * 317. + P(0, I * 22);
                Art.Gem(O, I == 0 ? 9 : 3, I == 0 ? 15 : 5, I ? Brass : Sun);
            }
        }
        Art.Fade(497, 152, 606, 606, Dye(0x643e2e), Dye(0x271b23));
        Art.Frame(497, 152, 606, 606, Brass);
        Art.Fade(501, 156, 598, 598, Dye(0x1e2a35), Dye(0x100f1d));
        Art.Box(517, 172, 566, 566, Honey);
        Art.Box(518, 173, 564, 564, Coal);
        for (int J : {-1, 1})
            for (int K : {-1, 1})
                Art.Gem(Center + P(J, K) * 290., 5, 6, Honey);
    }

    void ChessBoard()
    {
        for (int I = 0; I < 64; ++I)
        {
            const P O = Point(I);
            const bool Pale = (I + I / 8) % 2 == 0;
            const double V = sin(413.4 * I) * .032;
            const C Clay = Pale ? Mix(Dye(0xe2cba4), Dye(0xb58357), .23 + V * 5)
                                : Mix(Dye(0x245664), Night, .36 + V * 6);
            const C Lip = Pale ? Marble : Dye(0x77a1a2);
            Art.Fade(O.X - 34.5, O.Y - 34.5, 69, 69, Mix(Clay, Lip, .1), Mix(Clay, Coal, .22));
            Art.Stroke(O + P(-34, -33), O + P(34, -33), A(Lip, .51), 1.5);
            Art.Stroke(O + P(-33, -32), O + P(-33, 33), A(Lip, .29), 1.2);
            Art.Stroke(O + P(-33, 33), O + P(33, 33), A(Coal, .35), 1.7);
            // Hairline veins in quarried blocks.
            for (int J = 0; J < 3; ++J)
            {
                const double T = sin(56.21 * I + J * 12.713);
                const P M = O + P(19 * sin(I + J), 19 * T);
                const C Vein = A(J == 1 ? Coal : Lip, .084);
                Art.Stroke(O + P(-34, T * 34), M, Vein, .84);
                Art.Stroke(M, O + P(34, T * 21 - 11), Vein, .95);
            }
            const bool Alarm = Art.B(TEXT("inCheck")) && Men[I] == (Art.B(TEXT("turnWhite")) ? 6 : -6);
            if (I == Last || I == StartSquare || I == Picked || Alarm)
            {
                const C Halo = Alarm ? Ruby : I == Picked ? Friend : Sun;
                Art.Box(O.X - 34, O.Y - 34, 68, 68, A(Halo, I == Picked || Alarm ? .37 : .19));
                for (int J = 0; J < 4; ++J)
                {
                    const P N = Ray(J * Tau / 4), D(-N.Y, N.X);
                    Art.Stroke(O + (N + D) * 32., O + (N - D) * 32., A(Halo, .87), 2.5);
                }
            }
        }
        for (int I = 0; I < 8; ++I)
        {
            Art.Text(FString::FromInt(8 - I), 509, Point(I * 8).Y, 14, Honey, true);
            Art.Text(FString::Chr(TCHAR('a' + I)), Point(I).X, 745, 15, Honey, true);
        }
    }

    FString File(int Column) const
    {
        // Traditional Go coordinates omit I.
        return FString::Chr(TCHAR('A' + Column + (Go && Column >= 8)));
    }
    FString Coordinate(int I) const
    {
        return File(I % Width) + FString::FromInt(Width - I / Width);
    }
    void GridBoard()
    {
        // Maple on Go, hand-stitched saffron cloth on Five Stones.
        const C Light = Go ? Dye(0xf1c176) : Dye(0xd8ad7e);
        const C Dark = Go ? Dye(0xc17b3e) : Dye(0xba7951);
        const C Ink = Dye(0x47291e);
        Art.Fade(520, 175, 560, 560, Light, Dark);
        Art.Light({716, 361}, 305, 301, A(Marble, .12));
        for (int I = 0; I < 112; ++I)
        {
            const double Y = 180. + I * 4.9;
            if (!Go)
            {
                Art.Line(520, Y, 1080, Y, A(Ink, .092), 1.);
                const double X = 525. + I * 4.9;
                Art.Line(X, 175, X, 735, A(Ivory, .086), 1.);
                continue;
            }
            auto Grain = [&](int J)
            {
                const double X = 520 + 35 * J;
                const double D = FMath::Square((X - 882.) / 113.) + FMath::Square((Y - 343.) / 61.);
                const double Knot = exp(-D) * FMath::Clamp(Y - 343., -18., 18.) * .56;
                return P(X, Y + Knot + sin(X * .019 + I * .6) * 1.4 + cos(J * .45 + I) * 1.6);
            };
            const C Fiber = I % 3 ? A(Ink, .052) : A(Marble, .14);
            for (int J = 0; J < 16; ++J)
                Art.Stroke(Grain(J), Grain(J + 1), Fiber, .75 + .5 * sin(I * 6.97));
        }
        for (int I = 0; I < Width; ++I)
            for (int Side : {0, 1})
            {
                const P Start = Point(Side ? I * Width : I);
                const P Stop = Point(Side ? I * Width + Width - 1 : I + Width * (Width - 1));
                Art.Stroke(Start + P(1, 1), Stop + P(1, 1), A(Ivory, .43), 1.7);
                Art.Stroke(Start, Stop, Ink, I == 0 || I == Width - 1 ? 2.55 : 1.55);
            }
        const int M = Width / 2, A0 = Go ? 2 : 3;
        for (int I : {A0, M, Width - 1 - A0})
            for (int J : {A0, M, Width - 1 - A0})
                if (!Go || (I == M) == (J == M))
                    Art.Disc(Point(I * Width + J), Go ? 5.4 : 3.8, Ink, 14);
        for (int J = 0; J < 4; ++J)
        {
            const P N = Ray(J * Tau / 4), D(-N.Y, N.X);
            const P O = P(CX, CY) + N * 271.;
            for (int K = -18; K <= 18; ++K)
            {
                const P Q = O + D * (14.4 * K);
                if (Go)
                    Art.Gem(Q, K == 0 ? 4. : 2., K == 0 ? 4. : 2., A(Ink, .54));
                else
                    Art.Stroke(Q - D * 4. - N * 2., Q + D * 4. + N * 2., A(Ink, .47), 1.65);
            }
        }
        for (int I = 0; I < Width; ++I)
        {
            const bool Aim = !Thinking && !Finished && Cursor >= 0;
            const bool Col = Aim && Cursor % Width == I;
            const bool Row = Aim && Cursor / Width == I;
            Art.Text(File(I), Point(I).X, 745, Col ? 17 : 14, Col ? Friend : Honey, true);
            Art.Text(FString::FromInt(Width - I), 509, Point(I * Width).Y, Row ? 17 : 14,
                     Row ? Friend : Honey, true, true, 16);
        }
    }


    void MillBoard()
    {
        const P Mid(CX, CY);
        Art.Fade(520, 175, 560, 560, Dye(0x165152), Dye(0x092331));
        Art.Light(Mid, 301, 310, A(Dye(0x53ccac), .125));
        for (int I = 0; I < 72; ++I)
        {
            const double T = Tau * I / 72.;
            const P D = Ray(T);
            Art.Tri(Mid + D * 64., Mid + D * 241., Mid + Ray(T + .0436) * 136., A(Jade, .045));
            Art.Stroke(Mid + D * 199., Mid + D * (I % 3 ? 207 : 217), A(Brass, .54), 1.5);
        }
        for (double R : {141., 202., 212., 238.})
            Art.Ring(Mid, R, A(Brass, .29), 1.35, 96);
        for (int J : {-1, 1})
            for (int K : {-1, 1})
                for (const double R : {123., 205.})
                {
                    const P O = Mid + P(J, K) * R;
                    Art.Gem(O, 14, 18, Night);
                    Art.Gem(O, 9, 13, Brass);
                    Art.Gem(O, 6, 10, Lake);
                }
        for (const auto &Mill : Mills)
        {
            const P L = Point(Mill[0]), R = Point(Mill[2]);
            Art.Stroke(L, R, A(Coal, .75), 15);
            Art.Stroke(L, R, Bronze, 10);
            Art.Stroke(L - P(1, 1), R - P(1, 1), Honey, 7);
            Art.Stroke(L, R, Coal, 5);
            const int Code = Men[Mill[0]];
            if (Code && Men[Mill[1]] == Code && Men[Mill[2]] == Code)
            {
                const C Tone = Ours(Code) ? Friend : Foe;
                Art.Stroke(L, R, A(Tone, .24), 17);
                Art.Stroke(L, R, Tone, 5);
                Art.Stroke(L, R, A(Ivory, .53 + Beat * .35), 1.9);
                Art.Star(FMath::Lerp(L, R, FMath::Frac(Art.Idle * .44)), 9, Sun);
            }
        }
        Art.Medal(Mid, 43, Taking ? Sun : Jade);
        Art.Star(Mid, 28, Bronze);
        Art.Star(Mid, 22, Honey);
        Art.Gem(Mid, 8, 14, Jade);
        for (int I = 0; I < Count; ++I)
        {
            const P O = Point(I);
            Art.Disc(O, 23.5, Bronze, 24);
            Art.Disc(O, 21., Coal, 24);
            Art.Arc(O, 21., .16, 2.7, Honey, 2.2, 16);
            Art.Ring(O, 15, Dye(0x2c4850), 2, 22);
            Art.Gem(O, 4, 5, Brass);
        }
    }

    void Man(P O, int Code, double Size)
    {
        if (Chess)
            Carving(Art, O, Code, Size);
        else if (Morris)
            Stone(Art, O, 29 * Size, Ours(Code), Ours(Code) ? Friend : Foe);
        else
            Stone(Art, O, (Go ? 28.3 : 16.8) * Size, !Ours(Code));
    }

    struct EnterCue
    {
        const TCHAR *Verb;
        bool Enabled;
        bool Highlight;
    };

    // Label the action that Enter will actually perform. In the two games
    // with selection, pressing on an invalid destination can drop the
    // selection. Such a square is actionable but never a valid move target.
    EnterCue CursorCue() const
    {
        if (Cursor < 0 || Cursor >= Count || Thinking || Finished || NoTurn)
            return {TEXT("Select"), false, false};
        const int Piece = Men[Cursor];
        if (Go)
        {
            if (Art.B(TEXT("legal")))
                return {TEXT("Place"), true, true};
            if (Piece)
                return {TEXT("Occupied"), false, false};
            return {Index(Art.Pair(TEXT("ko"))) == Cursor ? TEXT("Ko") : TEXT("No liberties"), false, false};
        }
        if (Taking)
        {
            if (Legal[Cursor])
                return {TEXT("Capture"), true, true};
            return {Piece && !Ours(Piece) ? TEXT("Protected") : TEXT("Capture"), false, false};
        }
        if (!Chess && (!Morris || Art.S(TEXT("phase")) == TEXT("Placing")))
            return {Piece ? TEXT("Occupied") : TEXT("Place"), !Piece, !Piece};
        if (Picked >= 0 && Legal[Cursor])
            return {Piece ? TEXT("Capture") : TEXT("Move here"), true, true};
        if (Ours(Piece))
        {
            if (Picked == Cursor)
                return {TEXT("Selected"), false, true};
            if (Chess && Art.D.HasField(TEXT("canSelect")) && !Art.B(TEXT("canSelect")))
                return {TEXT("No moves"), false, false};
            return {Picked >= 0 ? TEXT("Reselect") : TEXT("Select"), true, true};
        }
        if (Picked >= 0)
            return {TEXT("Deselect"), true, false};
        return {TEXT("Select"), false, false};
    }

    void Settle()
    {
        const double Reach = Chess ? 29 : Morris ? 33 : Go ? 31 : 18;
        // While Quest asks about a forfeit, any other key only resumes.
        const bool InPlay = !Finished && !Thinking && !Art.B(TEXT("forfeit"));
        const int Ko = Go ? Index(Art.Pair(TEXT("ko"))) : -1;
        if (Ko >= 0 && Ko < Count)
        {
            const P O = Point(Ko);
            Art.Ring(O, 14, Coal, 4, 22);
            Art.Stroke(O - P(11, -11), O + P(11, -11), Ruby, 4);
        }
        for (int I = 0; I < Count; ++I)
        {
            const P O = Point(I);
            if (Morris && ((I == Picked && !Taking) || I == Last))
                Art.Ring(O, Reach, I == Picked ? Friend : Honey, 2.5, 34);
            if (Legal[I] && !Men[I])
            {
                Art.Disc(O, 10, A(Coal, .75), 16);
                Art.Disc(O, 7 + Beat, Friend, 16);
                Art.Disc(O - P(2, 2), 2, Ivory, 8);
            }
            // A taken stone leaves its engraving visible as the chips disperse.
            const double T = Age(Removed + I) / .4;
            if (T < 1.)
            {
                const int Old = Record.Values.FindRef(Removed + I);
                const C Chip = Ours(Old) ? Friend : Foe;
                if (T < .55)
                    Man(O - P(0, 9 * Smooth(T)), Old, 1. - Smooth(T / .55));
                if (T > 0.)
                    for (int K = 0; K < 7; ++K)
                    {
                        const P Shift = Ray(K * Tau / 7. + I) * (Reach * (.57 + .82 * T));
                        Art.Gem(O + Shift - P(0, 20 * T), 4 * (1 - T), 7 * (1 - T), K % 2 ? Chip : Sun);
                    }
            }
        }
        for (int Pass = 0; Pass <= 1; ++Pass)
            for (int I = 0; I < Count; ++I)
            {
                if (!Men[I])
                    continue;
                const double T = FMath::Clamp(Age(I) / .26, 0., 1.);
                if ((Pass == 1) != (T < 1.))
                    continue;
                P O = Point(I);
                double Scale = 1.;
                if (T < 1.)
                {
                    const int Source = Record.Values.FindRef(From + I);
                    const double U = Smooth(T);
                    if (Source >= 0)
                    {
                        O = FMath::Lerp(Point(Source), O, U);
                        O.Y -= sin(T * Tau * .5) * (Chess && FMath::Abs(Men[I]) == 2 ? 29. : 14.);
                    }
                    else
                    {
                        O.Y -= 29 * FMath::Square(1. - T);
                        Scale = .69 + .31 * U + .14 * sin(T * Tau * .5);
                    }
                    Art.Light(O, Reach * 1.63, Reach * 1.37, A(Sun, .55 * (1 - T)));
                }
                if (I == Picked && !Taking)
                    O.Y -= 3. + Beat * 1.6;
                if (Chess)
                    Art.Ellipse(O + P(5, 24), 25, 8, A(Coal, .32), 18);
                Man(O, Men[I], Scale);
            }
        for (int I = 0; I < Count; ++I)
        {
            const P O = Point(I);
            if (Legal[I] && Men[I])
            {
                Art.Ring(O, Reach - 1, Coal, 5, 36);
                Art.Ring(O, Reach - 1, Ruby, 2.8, 36);
                for (int K = 0; K != 4; ++K)
                    Art.Gem(O + Ray(K * Tau / 4 + .6) * (Reach + 1. + Beat * 4), 4, 5, Ruby);
            }
            if (!Chess && !Morris && I == Last && Men[I])
            {
                Art.Ring(O, Reach * .46, Ours(Men[I]) ? Honey : Coal, Go ? 3.4 : 2.1, 24);
                Art.Ring(O, Reach * .34, Ours(Men[I]) ? Ivory : Bronze, 1.2, 20);
            }
            const double Flash = (Age(I) - .17) / .36;
            if (Flash >= 0 && Flash < 1.)
                Art.Ring(O, Reach * (1.03 + .45 * Flash), A(Sun, .85 * (1. - Flash)), 2, 28);
        }
        const auto &Line = Art.L(TEXT("line"));
        if (Line.Num() >= 2)
        {
            const P L = Point(Index(ReadPoint(Line[0]))), R = Point(Index(ReadPoint(Line.Last())));
            Art.Stroke(L, R, A(Coal, .83), 9);
            Art.Stroke(L, R, Honey, 5);
            Art.Stroke(L, R, Ivory, 2);
            for (const auto &Place : Line)
                Art.Ring(Point(Index(ReadPoint(Place))), 17, Sun, 2, 20);
        }
        if (!InPlay || NoTurn || Cursor < 0 || Cursor >= Count)
            return;
        const bool Valid = CursorCue().Highlight;
        const C Ink = Valid ? (Taking ? Ruby : Friend) : Honey;
        const P O = Point(Cursor);
        if (!Men[Cursor] && Valid && !Legal[Cursor])
        {
            Art.Disc(O, Reach * .77, A(CoalBlue, .44 + Beat * .16), 24);
            Art.Ring(O, Reach * .75, A(Ink, .86), 1.9, 24);
        }
        const double W = (Chess || Morris ? 65 : Go ? 57 : 35) + Beat * 1.8;
        if (Chess)
        {
            const C Highlight = A(Valid ? Friend : Sun, .09 + .065 * Beat);
            Art.Box(O.X - 30, O.Y - 30, 60, 60, Highlight);
            if (Valid && !Men[Cursor])
                Art.Ring(O, 15. + 3 * Beat, A(Friend, .8), 2., 26);
        }
        Art.Focus(O, W, W, Ink);
        Art.Gem(O - P(0, W * .5 + 2), 5, 5.5, Ink);
    }


    void Identity(bool Human)
    {
        const double X = Human ? 256. : 1344.;
        const C Tint = Human ? Friend : Foe;
        const bool Active = !Finished && !NoTurn && (Thinking != Human);
        const FString Name = Human ? TEXT("You") : Chess ? TEXT("Hooded Challenger") :
                             Go ? TEXT("Ancient Master") : Morris ? TEXT("Millkeeper") :
                             TEXT("Wandering Strategist");
        Banner(Art, X, Human, Tint, Active);
        Art.Text(Name, X, 425, 28, Active ? Ivory : Mute, true, true, 338);
        const int CountNow = Totals[Human ? 0 : 1];
        const bool White = Chess ? Human : !Human;
        const FString Side = Morris ? (Human ? TEXT("Jade") : TEXT("Ember")) :
                             White ? TEXT("White") : TEXT("Black");
        const FString What = Chess ? (CountNow == 1 ? TEXT("piece") : TEXT("pieces")) :
                                      (CountNow == 1 ? TEXT("stone") : TEXT("stones"));
        if (Chess)
            Carving(Art, {X - 94, 467}, Human ? 1 : -1, .63);
        else
            Stone(Art, {X - 94, 466}, 14., Morris ? Human : White, Morris ? Tint : C::Transparent);
        Art.Text(FString::Printf(TEXT("%s   ·   %d %s"), *Side, CountNow, *What),
                 X + 16, 466, 20, Tint, true, true, 208);
        Art.Rule(X - 149, 502, 298);
    }

    void Turn()
    {
        const FString Match = Art.S(TEXT("outcome"));
        const bool Forfeited = Match == TEXT("Loss") && Art.B(TEXT("forfeit"));
        const bool Check = Chess && Art.B(TEXT("inCheck")) && !Forfeited;
        const bool Passed = Go && Art.N(TEXT("passes")) > 0;
        const FString Action = Finished ? (Forfeited ? TEXT("Forfeited") :
            Match == TEXT("Draw") ? TEXT("Draw") :
            Check ? TEXT("Checkmate") : Match == TEXT("Win") ? TEXT("Victory") : TEXT("Defeat")) :
            NoTurn ? TEXT("No playable turn") :
            Thinking ? (Check ? TEXT("Check") : Taking ? TEXT("Mill formed") :
            Passed ? TEXT("You passed") : TEXT("Thinking")) :
            Check ? TEXT("In check") : Taking ? TEXT("Capture") :
            Passed ? TEXT("White passed") : Picked >= 0 ? TEXT("Choose a target") : TEXT("Your move");
        const C Ink = Finished ? Honey : NoTurn ? Ruby : Thinking ? Foe : Check ? Garnet : Friend;
        const double X = 1032;
        Art.Light({X, 68}, 158, 78, A(Ink, .11));
        Art.Text(Thinking ? TEXT("OPPONENT") : Finished ? TEXT("RESULT") : TEXT("TURN"),
                 X, 42, 15, Mute, true, true, 263, 126);
        Art.Text(Action, X, 81, 26, Ink, true, true, 271);
        if (Art.B(TEXT("forfeit")))
            return; // The concession banner owns the footer.
        if (NoTurn)
        {
            Art.Keys({{TEXT("Esc"), TEXT("Forfeit")}});
            return;
        }
        if (Thinking)
        {
            // Keep the last move in view while the opponent considers it.
            const auto &Moves = Art.L(TEXT("moves"));
            FString Recap;
            if (Chess && Moves.Num())
                Recap = TEXT("You played ") + Moves[0]->AsString();
            else if (Morris)
                Recap = Taking ? TEXT("The Millkeeper formed a mill") :
                    Last >= 0 && !Men[Last] ? TEXT("You took an ember stone") :
                    Art.S(TEXT("phase")) == TEXT("Placing") ? TEXT("You placed a jade stone") :
                    TEXT("You moved a jade stone");
            else if (Passed)
                Recap = TEXT("Waiting for White to pass or play");
            else if (Last >= 0)
                Recap = TEXT("Black played ") + Coordinate(Last);
            else
                Recap = TEXT("Waiting for a reply");
            const int RemovedNow = Record.Values.FindRef(Taken);
            if (Go && RemovedNow && !Passed)
                Recap += FString::Printf(TEXT("    ·    %d captured"), RemovedNow);
            Art.Text(Recap, CX, 841, 22, Ivory, true, true, 417);
            for (int I = 0; I < 3; ++I)
            {
                const double K = .5 + .5 * cos(Art.Now * 5.3 - I * 1.27);
                for (int Sign : {-1, 1})
                    Art.Gem({CX + Sign * (231. + I * 18.), 841}, 4, 5 + K * 4, A(Foe, .41 + .59 * K));
            }
            return;
        }
        if (Finished)
            return;
        const double Across = Morris ? 74. : Chess ? 70. : (Go ? 488. : 516.) / (Width - 1);
        if (Morris && Art.Playable())
            for (int I = 0; I < Count; ++I)
                Art.Pick(TEXT("point"), I, 0, Point(I).X - Across * .5, Point(I).Y - Across * .5, Across, Across,
                         TEXT("Enter"));
        else if (!Morris)
            Art.Squares(Width, Width, Point(0) - P(Across * .5), Across, TEXT("Enter"));
        const EnterCue Cue = CursorCue();
        TArray<TPair<FString, FString>> Actions = {{TEXT("Arrows"), TEXT("Cursor")}, {TEXT("Enter"), Cue.Verb}};
        if (Go)
            Actions.Add({TEXT("P"), Passed ? TEXT("Pass to score") : TEXT("Pass")});
        if (Picked >= 0)
            Actions.Add({TEXT("Esc"), Taking ? TEXT("Deselect") : TEXT("Cancel")});
        TArray<FString> Inactive;
        if (!Cue.Enabled)
            Inactive.Add(TEXT("Enter"));
        Art.Keys(Actions, Inactive);
    }

    void Label(double X, double Y, const FString &Text, C Ink)
    {
        Art.Text(Text.ToUpper(), X, Y, 16, Ink, false, true, 317, 118);
    }
    void Note(double X, double Y, const FString &Text)
    {
        Art.Wrap(Text, X, Y, 20, Mute, 313, 27);
    }
    void ChessNotes()
    {
        if (NoTurn)
        {
            Label(99, 546, TEXT("Turn unavailable"), Ruby);
            Art.Text(TEXT("Black to move"), 99, 597, 26, Ivory);
            Note(99, 648, TEXT("Your opponent did not finish the turn. Press Esc twice to concede this match."));
            MoveLedger(1187.);
            return;
        }
        static const TCHAR *Names[] = {TEXT("Open square"), TEXT("Pawn"), TEXT("Knight"), TEXT("Bishop"),
                                       TEXT("Rook"), TEXT("Queen"), TEXT("King")};
        static const TCHAR *Hints[] = {
            TEXT("Select a white piece to reveal its moves. Press Esc to put it down again."),
            TEXT("Moves straight ahead and captures diagonally. It can advance two squares on its first move."),
            TEXT("Moves two squares in one direction and one across. It can jump over other pieces."),
            TEXT("Moves diagonally across any number of open squares."),
            TEXT("Moves along open rows and columns."),
            TEXT("Moves along open rows, columns and diagonals."),
            TEXT("Moves one square in any direction and must stay out of check.")};
        const int I = Picked >= 0 ? Picked : Cursor;
        const int Rank = FMath::Abs(Men[I]);
        const FString Square = FString::Printf(TEXT("%c%d"), 'a' + I % 8, 8 - I / 8);
        Label(99, 546, Finished || Thinking ? TEXT("Your last move") :
              Picked >= 0 ? TEXT("Selected") : TEXT("Under the cursor"), Friend);
        if (Rank)
            Carving(Art, {121, 597}, Men[I], .86);
        Art.Text(FString::Printf(TEXT("%s   ·   %s"), Names[Rank], *Square),
                 Rank ? 158 : 99, 598, 26, Ivory, false, true, 249);
        if (!Thinking && Ours(Men[Cursor]) && Art.D.HasField(TEXT("canSelect")) && !Art.B(TEXT("canSelect")))
            Note(99, 648, Picked >= 0
                 ? TEXT("The piece under the cursor has no legal moves. Your selection stays in place.")
                 : TEXT("This piece has no legal moves. Choose a different white piece."));
        else if (Picked >= 0)
        {
            const int Choices = Art.L(TEXT("legal")).Num();
            int Targets = 0;
            for (int K = 0; K < Count; ++K)
                if (Legal[K] && Men[K])
                    ++Targets;
            const TCHAR *Guide = Targets == Choices ? TEXT("Choose a red ring to capture.") :
                Targets ? TEXT("Choose a dot to move or a red ring to capture.") :
                          TEXT("Choose a glowing dot to move.");
            Note(99, 653, FString::Printf(TEXT("%d legal %s. %s"), Choices,
                 Choices == 1 ? TEXT("square") : TEXT("squares"), Guide));
        }
        else
            Note(99, 648, Hints[Rank]);
        const auto &Moves = Art.L(TEXT("moves"));
        if (!Moves.Num())
        {
            Label(1187, 546, TEXT("Objective"), Foe);
            Art.Text(TEXT("Checkmate the king"), 1187, 597, 26, Ivory, false, true, 310);
            Note(1187, 648, TEXT("Threaten the enemy king so that no move can save it."));
            return;
        }
        MoveLedger(1187.);
    }
    void MoveLedger(double X)
    {
        const auto &Moves = Art.L(TEXT("moves"));
        if (!Moves.Num())
        {
            Label(X, 546, TEXT("Recent moves"), Friend);
            Art.Text(TEXT("No moves played"), X, 597, 24, Ivory, false, true, 310);
            return;
        }
        Label(X, 546, TEXT("Recent moves"), Finished ? Friend : Foe);
        const int Total = int(Art.N(TEXT("count")));
        Art.Text(TEXT("White"), X + 114, 591, 18, Ivory, true);
        Art.Text(TEXT("Black"), X + 243, 591, 18, Ivory, true);
        const int Newest = (Total + 1) / 2;
        for (int Row = 0; Row < FMath::Min(Newest, 3); ++Row)
        {
            const int Number = Newest - Row;
            const double Y = 632. + Row * 42;
            Art.Box(X - 5, Y - 18, 318, 36, A(Row == 0 ? Foe : Iron, Row == 0 ? .115 : .14));
            Art.Text(FString::FromInt(Number), X + 22, Y, 17, Mute, true);
            for (int Side : {0, 1})
            {
                const int Id = Total - (Number * 2 - 1 + Side);
                if (Moves.IsValidIndex(Id))
                    Art.Text(Moves[Id]->AsString(), X + 114 + Side * 129, Y, 21, Id ? Ivory : Sun, true,
                             true, 113);
            }
        }
    }
    void MillNotes()
    {
        const P Hands = Art.Pair(TEXT("hand"), {0., 0.});
        const bool Placing = Art.S(TEXT("phase")) == TEXT("Placing");
        const bool Blocked = !Taking && !Thinking && Picked >= 0 && Art.L(TEXT("legal")).IsEmpty();
        for (int I : {0, 1})
        {
            const double X = I ? 1187 : 99;
            const int Reserve = int(I ? Hands.Y : Hands.X);
            const C Tint = I ? Foe : Friend;
            if (Placing)
            {
                Art.Mark(X, 546, 313, TEXT("In hand"), FString::FromInt(Reserve), Tint);
                for (int J = 0; J < 9; ++J)
                {
                    const P Q(X + 15 + J * 35., 593);
                    if (J < Reserve)
                        Stone(Art, Q, 13.6, I == 0, Tint);
                    else
                        Art.Ring(Q, 9.5, A(Brass, .59), 1.5, 18);
                }
            }
            else
            {
                const bool Mill = Taking && (Thinking == (I == 1));
                Label(X, 546, Mill ? TEXT("Mill formed") : I ? TEXT("Millkeeper") : TEXT("Movement"), Tint);
                const FString Status = Mill ? TEXT("Take a stone") : Totals[I] == 3 ? TEXT("Free flight") :
                    I ? TEXT("Mill protection") : Blocked ? TEXT("No open path") :
                    Picked >= 0 ? TEXT("Choose a socket") : TEXT("Slide along lines");
                Art.Text(Status, X, 594, 24, Ivory, false, true, 312);
            }
        }
        Note(99, 648, Taking && !Thinking ? TEXT("Mill formed. Capture one of the stones marked with a red ring.") :
             Blocked ? TEXT("This stone is blocked. Select another jade stone or press Esc to cancel.") :
             Placing ? TEXT("Line up three stones along an engraved path to form a mill and take an enemy stone.") :
             Totals[0] == 3 ? TEXT("With three stones you can fly to any vacant socket.") :
             TEXT("Form a mill to capture. Reduce the Millkeeper to two stones or block every move."));
        Note(1187, 648, Taking && Thinking ? TEXT("The Millkeeper formed a mill and gets to capture a stone.") :
             Placing || Totals[1] != 3 ? TEXT("A stone in a mill is safe unless every stone of that color is in a mill.") :
             TEXT("The Millkeeper can fly to any open socket. Take one more stone to win."));
    }
    void GridNotes()
    {
        if (Go)
        {
            Art.Mark(99, 550, 313, TEXT("Captured"), FString::FromInt(int(Art.N(TEXT("black")))), Friend);
            Art.Mark(1187, 550, 313, TEXT("Captured"), FString::FromInt(int(Art.N(TEXT("white")))), Foe);
            const bool Pass = Art.N(TEXT("passes")) > 0 && !Thinking;
            const bool Ko = Index(Art.Pair(TEXT("ko"))) == Cursor;
            const bool Open = Art.B(TEXT("legal"));
            const FString State = Thinking || Finished ? TEXT("Territory") :
                Ko ? TEXT("Ko") : Men[Cursor] ? TEXT("Occupied") : Open ? TEXT("Open point") :
                TEXT("No liberties");
            const FString Place = Thinking || Finished ? State : State + TEXT("   ·   ") + Coordinate(Cursor);
            Art.Text(Place, 99, 601, 25, Ivory, false, true, 313);
            Note(99, 651, Pass ? TEXT("White has passed. Pass now to finish, or place a stone to keep playing.") :
                 !Thinking && Ko ? TEXT("You cannot immediately recapture here. Choose a different point.") :
                 !Thinking && !Open && !Men[Cursor] ? TEXT("Placing here would leave your group without a liberty. Choose a different point.") :
                 TEXT("Take every open point beside a group to capture it. Diagonal stones do not connect."));
            Art.Text(TEXT("Scoring"), 1187, 601, 25, Ivory);
            FString Rules = TEXT("Two passes in a row end play. Count stones and enclosed points. Captures score 0.");
            if (Art.D.HasField(TEXT("whiteHeadStart")))
                Rules += FString::Printf(TEXT(" White starts with %d."), int(Art.N(TEXT("whiteHeadStart"))));
            Note(1187, 651, Rules);
            return;
        }
        Label(99, 546, TEXT("Five in a row"), Friend);
        Label(1187, 546, TEXT("Block a threat"), Foe);
        for (int Side : {0, 1})
        {
            const double X = Side ? 1344 : 256;
            Art.Line(X - 124, 603, X + 124, 603, Brass, 2);
            for (int K = -2; K <= 2; ++K)
            {
                const P Q(X + K * 52, 603);
                Art.Stroke(Q - P(0, 22), Q + P(0, 22), A(Brass, .6), 1.45);
                Stone(Art, Q, 18, Side && K != 2);
                if (Side && K == 2)
                    Art.Ring(Q, 21.7, Friend, 2.2, 28);
            }
        }
        Note(99, 659, TEXT("Connect five black stones in a row, column or diagonal to win."));
        Note(1187, 659, TEXT("If White lines up four, block the open end on your next move."));
    }
    // At game over keep useful facts on the player's side of the board.
    // The opposing banner gives way to the result and award.
    void FinalNotes()
    {
        if (Chess)
        {
            MoveLedger(99.);
            return;
        }
        if (Go)
        {
            Label(99, 546, TEXT("Captures"), Friend);
            for (int Side : {0, 1})
            {
                const double Y = 593. + 43. * Side;
                Stone(Art, {114, Y}, 13., Side != 0);
                const int TakenBySide = int(Art.N(Side ? TEXT("white") : TEXT("black")));
                Art.Mark(143, Y, 270, Side ? TEXT("White") : TEXT("Black"),
                         FString::FromInt(TakenBySide), Side ? Ivory : Friend);
            }
            Note(99, 683, TEXT("Only stones on the board and enclosed points score. Captures score 0."));
            return;
        }
        if (Morris)
        {
            Label(99, 546, TEXT("Stones on the board"), Friend);
            for (int Side : {0, 1})
            {
                const double Y = 595. + 46. * Side;
                const C Tint = Side ? Foe : Friend;
                Art.Text(Side ? TEXT("Ember") : TEXT("Jade"), 99, Y, 18, Tint, false, true, 72);
                for (int I = 0; I < Totals[Side]; ++I)
                    Stone(Art, {189. + I * 26., Y}, 11.6, Side == 0, Tint);
            }
            const P Hands = Art.Pair(TEXT("hand"), {0., 0.});
            if (Hands.X || Hands.Y)
                Note(99, 689, FString::Printf(TEXT("In hand   %.0f jade   /   %.0f ember"), Hands.X, Hands.Y));
            else if (Last >= 0 && Last < Count && !Men[Last])
                Note(99, 689, TEXT("The last move was a capture."));
            return;
        }

        const auto &Winning = Art.L(TEXT("line"));
        if (Winning.Num())
        {
            Label(99, 546, TEXT("Winning line"), Friend);
            const double Step = 273. / FMath::Max(1, Winning.Num() - 1);
            Art.Line(119, 604, 392, 604, Sun, 2);
            for (int I = 0; I < Winning.Num(); ++I)
            {
                const int At = Index(ReadPoint(Winning[I]));
                if (At < 0 || At >= Count)
                    continue;
                const double X = 119. + I * Step;
                Stone(Art, {X, 604}, FMath::Min(18., Step * .41), Men[At] == 2);
                Art.Text(Coordinate(At), X, 655, 18, Ivory, true, true, Step * .91);
            }
        }
        else
        {
            Label(99, 546, TEXT("Final position"), Friend);
            Art.Mark(99, 597, 310, TEXT("Stones placed"), FString::FromInt(int(Art.N(TEXT("count")))), Ivory);
            Note(99, 648, TEXT("Neither side completed a line of five."));
        }
    }
    void Paint()
    {
        Art.Accent = Friend;
        Art.Header(Chess ? TEXT("A duel by candlelight") : Morris ? TEXT("Nine Men’s Morris") :
                   Go ? TEXT("Beneath the ancient tree") : TEXT("The strategist’s challenge"));
        Surround();
        if (Chess)
            ChessBoard();
        else if (Morris)
            MillBoard();
        else
            GridBoard();
        Settle();
        Identity(true);
        if (!Finished)
            Identity(false);
        if (Finished)
            FinalNotes();
        else if (Chess)
            ChessNotes();
        else if (Morris)
            MillNotes();
        else
            GridNotes();
        Turn();
    }
};
} // namespace TacticArt

void Board::Tactics()
{
    TacticArt::Table(*this).Paint();
}
} // namespace Trials

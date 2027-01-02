#include "Chamber.h"
#include "QuestTerrainArt.h"

namespace Sanctuary
{
namespace
{
using Meadow::Finish;
using Meadow::Grain;
const V Up(0, 0, 1), Right(0, 1, 0), Front(1, 0, 0);
const Finish Coal(Grain::Iron, 0x110f1b), Shade(Grain::Stone, 0x202639), Wall(Grain::Stone, 0x4e5368),
    Tile(Grain::Stone, 0x6b6271), Copper(Grain::Bronze, 0x8c4924), Brass(Grain::Bronze, 0xeb9839),
    Gold(Grain::Gold, 0xffcf52), Iron(Grain::Iron, 0x4b637f), Steel(Grain::Steel, 0xaad3de),
    Inlay(Grain::Crystal, 0x15526d), Ruby(Grain::Feather, 0xb71025), Indigo(Grain::WornSteel, 0x183c72),
    Turquoise(Grain::Crystal, 0x00d5b7, -1, -1, .63), Spark(0xffb931, .7, 0, 2.45),
    Cold(Grain::Rune, 0x41ffea, -1, -1, 1.5), Red(Grain::Crystal, 0xdd2226, -1, -1, .33),
    Leather(Grain::Leather, 0x543124);

// Chamfer each course rather than relying on a texture painted over a cube.
void Ashlar(Mesh &M, V Q, double Radius, double HalfHeight, double Bevel, Finish Color)
{
    const double H = Radius - Bevel;
    const V Rims[] = {{-H, -Radius, 0}, {H, -Radius, 0}, {Radius, -H, 0}, {Radius, H, 0},
                      {H, Radius, 0},   {-H, Radius, 0}, {-Radius, H, 0}, {-Radius, -H, 0}};
    for (int I = 0; I < 8; ++I)
    {
        const V U = Rims[I], V0 = Rims[(I + 1) % 8];
        const V U0 = Q + U - Up * HalfHeight, V1 = Q + V0 - Up * HalfHeight;
        const V U1 = Q + U + Up * (HalfHeight - Bevel * .68), V2 = Q + V0 + Up * (HalfHeight - Bevel * .68);
        const V Cap = Q + Up * HalfHeight;
        const V U2 = Cap + U * (1 - Bevel / Radius * .53), V3 = Cap + V0 * (1 - Bevel / Radius * .53);
        M.Quad(U0, U1, V2, V1, Color.Shade(.74), U + V0);
        M.Quad(U1, U2, V3, V2, Color.Shade(1.14), Up);
        M.Tri(Cap, U2, V3, Color, Up);
    }
}
void Sconce(Mesh &M, V Q)
{
    M.Stem(Q, Q + Up * 22., 8., 10, Copper, 10);
    M.Stem(Q + Up * 17, Q + Up * 23, 14., 17., Gold, 12);
    M.Stem(Q + Up * 23, Q + Up * 30, 16., 14., Coal, 12);
    M.Oval(Q + Up * 33, {12, 12, 14}, Spark, 11, true);
    for (int K = 0; K < 6; ++K)
    {
        V Tip = FRotator(0, K * 60, 0).RotateVector(Front);
        M.Stem(Q + Tip * 13. + Up * 29, Q + Tip * 18. + Up * 40., 4., .12, Copper);
        M.Stem(Q + Tip * 6. + Up * 32, Q + Tip * 4. + Up * (50. + (K % 2 ? 11. : 0)), 7., .03,
               K % 2 ? Spark : Gold);
    }
}
} // namespace

void Chamber::Masonry(Mesh &M) const
{
    // The vault is a freestanding diorama, one block per cell in Quest.
    using Meadow::Terra::Blend;
    const Finish Lantern(0xde8f56, .88, .08, .31), Bronze(Grain::Bronze, 0xb37a47, -1, -1, .13);
    const double DX = Height * 50., DY = Width * 50.;
    M.Block({0, 0, -95}, {1120 / Scale, 1830 / Scale, 8}, Finish(Grain::Stone, 0x10121f));
    for (int I = 0; I < 4; ++I)
    {
        const double Rim = 28. - I * 6.;
        M.Block({0, 0, -49. + I * 11}, {DX + Rim, DY + Rim, 6.}, I == 0 ? Copper : I == 2 ? Brass : Shade);
    }
    M.Block({0, 0, -12}, {DX + 4, DY + 4, 9}, Shade);
    FRandomStream StoneType(710 + Width * 37 + Height);
    for (int I = 0; I < Height; ++I)
        for (int J = 0; J < Width; ++J)
        {
            const V Center = ((Height - 1) * .5 - I) * 100. * Front + (J - (Width - 1) * .5) * 100. * Right;
            const double Wear = StoneType.FRandRange(.8, 1.13);
            auto Closed = [&](int R, int C) { return IsWall(I + R, J + C); };
            // Amber bounce follows the actual sconces on the two far posts.
            double Warmth = 0.;
            for (int End : {0, Width - 1})
            {
                const int Side = End ? -1 : 1;
                if (IsWall(0, End) && IsWall(0, End + Side) && IsWall(1, End))
                    Warmth += exp(-.36 * (I * I + FMath::Square(J - End)));
            }
            if (!Closed(0, 0))
            {
                const Finish Flagstone = Blend(Tile.Shade(Wear), Lantern, .17 * Warmth);
                Ashlar(M, Center - Up * 6, 49.45, 6, 3., Flagstone);
                for (int S : {-1, 1})
                    for (int K : {-1, 1})
                    {
                        const V Corner = Center + V(37 * S, 37 * K, .2);
                        M.Block(Corner, {3.6, 3.6, .7}, Bronze, FRotator(0, 45, 0));
                    }
                for (int K = 0; K < 4; ++K)
                {
                    const double Span = StoneType.FRandRange(2., 13.);
                    const V Start =
                        Center + V(StoneType.FRandRange(-34, 34), StoneType.FRandRange(-34, 34), .12);
                    M.Block(Start, {Span, .72, .22}, Tile.Shade(Wear * .69),
                            FRotator(0, StoneType.FRandRange(-41, -26), 0));
                }
                continue;
            }
            const bool Post = (Closed(1, 0) || Closed(-1, 0)) && (Closed(0, 1) || Closed(0, -1));
            Ashlar(M, Center + Up * 4, 49.85, 11, 4.5, Shade);
            Ashlar(M, Center + Up * 24, 48.7, 11, 4.5, Wall.Shade(Wear * .64));
            Ashlar(M, Center + Up * 36, 50, 4, 2.7, Iron.Shade(.74));
            const bool Inner = Closed(0, 1) && Closed(0, -1) && Closed(-1, 0) && Closed(1, 0);
            const Finish Slate = Blend(Wall.Shade(Wear * (Inner ? .76 : 1.)), Lantern, .47 * Warmth);
            Ashlar(M, Center + Up * 44, 49, 5, 4., Slate);
            // Dark central relief and warm iron corner guards separate
            // impassable wall courses from the inset flagstone floor.
            Ashlar(M, Center + Up * 49, 38, 1.2, 3, Shade.Shade(1.16));
            const Finish Inset = Blend(Iron.Shade(Wear * (Inner ? .33 : .59)), Lantern, .32 * Warmth).As(Grain::Iron);
            Ashlar(M, Center + Up * 50, 33.6, 1.7, 4.1, Inset);
            // Chamfered copper spandrels draw a single line around each
            // continuous wall. Nothing projects past a playable edge.
            for (int S : {-1, 1})
                for (int K : {-1, 1})
                {
                    const bool Edge = !Closed(-S, 0) || !Closed(0, K);
                    if (!Edge)
                        continue;
                    const V Toe = Center + V(38. * S, 38. * K, 50.3);
                    M.Tri(Toe, Toe - Front * 19. * S, Toe - Right * 19. * K, Bronze, Up);
                    M.Tri(Toe + Up * .4, Toe - Front * 12. * S, Toe - Right * 12. * K, Slate, Up);
                }
            if (Post)
            {
                // Rivets along the wall leave the turquoise diamonds exclusive to goals.
                M.Stem(Center + Up * 51, Center + Up * 55, 18., 15., Shade, 12);
                M.Stem(Center + Up * 55, Center + Up * 58, 14., 12., Inner ? Iron : Bronze, 12);
                M.Stem(Center + Up * 58, Center + Up * 61, 10., 7., Slate, 12);
                M.Block(Center + Up * 61., {5., 1.4, .43}, Shade, FRotator(0, 34, 0));
                if (I == 0 && (J == 0 || J == Width - 1))
                    Sconce(M, Center + Up * 61);
            }
            else
            {
                for (int S : {-1, 1})
                {
                    const V Edge = (Closed(0, 1) || Closed(0, -1)) ? Right : Front;
                    M.Stem(Center + Up * 52 + Edge * (4 * S), Center + Up * 52 + Edge * (49 * S), 2., 1.8,
                           Bronze, 6);
                    const V Anchor = Center + Up * 52.3 + Edge * (22. * S);
                    M.Block(Anchor, {3.7, 3.7, 1.}, Bronze, FRotator(0, 45., 0));
                }
            }
        }
    for (int S : {-1, 1})
    {
        for (int J : {-1, 1})
        {
            const V Corner = Front * (S * (DX + 2)) + Right * (J * (DY + 2));
            M.Stem(Corner - Up * 43, Corner + Up * 16, 17., 15., Copper, 10);
            M.Stem(Corner + Up * 14, Corner + Up * 20, 14., 19., Brass, 10);
            M.Stem(Corner + Up * 20, Corner + Up * 39, 16., .4, Gold, 10);
        }
        const double Spacing = (DY + 28.);
        for (int I = 0; I < 7; ++I)
        {
            const V End = Front * (DX + 29) + Right * (S * Spacing * .27 + I * 13 * S) - Up * 32;
            M.Block(End, {3, 5, 11}, Brass, FRotator(0, 0, 45));
        }
    }
}

void Crate(Mesh &M, int Trim)
{
    const Finish Edge = Trim == 1 ? Turquoise : Trim == 2 ? Red : Brass;
    const Finish Bead = Trim == 1 ? Cold : Trim == 2 ? Red : Gold;
    M.Block({0, 0, 25}, {36, 36, 22}, Leather);
    const int32 Lid = M.FirstVertex();
    for (int J = -2; J <= 2; ++J)
        M.Block({0, J * 13., 47.}, {32, 6.1, 1.3}, Finish(Grain::Wood, J % 2 ? 0xa34b22 : 0x773622));
    M.AlongTimber(Lid, Front);
    for (int S : {-1, 1})
    {
        M.Block({S * 35., 0, 47}, {4, 39, 4}, Edge);
        M.Block({0, S * 35., 47}, {34, 4, 4}, Edge);
        M.Block({S * 35., 0, 7}, {3, 37, 5}, Copper);
        M.Block({0, S * 35., 7}, {37, 3, 5}, Copper);
        M.Block({0, 0, 50}, {42, 3.7, 2.4}, Edge, FRotator(0, 45 * S, 0));
        // A thin amber inlay keeps the X visible when the brass reflects
        // the dark room. Filled and stuck crates have their own signals.
        if (!Trim)
            M.Block({0, 0, 52.5}, {41, 2.2, .4}, Finish(Grain::Crystal, 0xffbc4a, -1, -1, .45),
                    FRotator(0, 45 * S, 0));
        for (int J : {-1, 1})
        {
            const V At(S * 33., J * 33., 26);
            M.Block(At, {5.5, 5.5, 22}, Iron);
            M.Block(At + Up * 22, {8, 8, 6}, Edge);
            M.Block(At - Up * 17, {7, 7, 6}, Edge);
            M.Oval(At + Up * 29, {3.3, 3.3, 2}, Bead, 7, true);
        }
    }
    if (!Trim)
    {
        M.Block({0, 0, 52}, {12, 12, 2}, Coal, FRotator(0, 45, 0));
        M.Block({0, 0, 54}, {8.7, 8.7, 1}, Copper, FRotator(0, 45, 0));
        const V Tip = Up * 60.;
        for (int S : {-1, 1})
            for (int K : {-1, 1})
                M.Tri(Tip, {11.9 * S, 0., 55.}, {0., 11.9 * K, 55.}, S > 0 ? Bead : Edge, Up);
        return;
    }
    // The stamp remains legible when the trim colors are hard to distinguish.
    M.Stem({0, 0, 52}, {0, 0, 55}, 23, 22, Edge, 20);
    M.Stem({0, 0, 55}, {0, 0, 57}, 20, 20, Coal, 20);
    if (Trim == 1)
    {
        M.Stem({1, -13, 59}, {-10, -3, 59}, 3.9, 4.7, Cold, 10);
        M.Stem({-10, -5, 59}, {11, 12, 59}, 4.5, 3.9, Cold, 10);
    }
    else
    {
        const Finish Alert(Grain::Rune, 0xffdf9a, -1, -1, 1.34);
        M.Stem({-4, 0, 59}, {14, 0, 59}, 3.8, 5.3, Alert, 10);
        M.Oval({-12, 0, 59}, {4.3, 4.3, 3.}, Alert, 10, true);
    }
}

void Seal(Mesh &M)
{
    M.Stem({0, 0, .35}, {0, 0, 1.6}, 41., 41., Copper, 28);
    M.Stem({0, 0, 1.6}, {0, 0, 2.6}, 36., 36., Cold, 28);
    M.Stem({0, 0, 2.6}, {0, 0, 3.1}, 31., 31., Inlay, 28);
    for (int I = 0; I < 4; I++)
    {
        const double A = I * 90.;
        const FRotator Spin(0, A, 0);
        const V Tip = Spin.RotateVector(Front * 34);
        M.Block(Tip + Up * 3.4, {5, 5, 1.8}, Gold, FRotator(0, A + 45, 0));
    }
    M.Block({0, 0, 3.45}, {14, 14, .7}, Cold, FRotator(0, 45, 0));
    M.Block({0, 0, 4.15}, {8.7, 8.7, .4}, Inlay, FRotator(0, 45, 0));
}

void Warden(Mesh &M)
{
    // A small armoured figure, facing along local X. The crest and cloak
    // fan toward the back, so a turn reads from the overhead camera.
    M.Loft({{{-24, 0, 11}, 9, 21}, {{-18, 0, 25}, 8, 18}, {{-9, 0, 42}, 6, 15}},
           Ruby.Woven(Meadow::Grain::MilledWool, .4f), 13, false, .1);
    M.Loft({{{0, 0, 13}, 14, 15}, {{-2, 0, 24}, 11, 13}, {{1, 0, 34}, 15, 20}, {{2, 0, 43}, 13, 16}}, Indigo,
           14);
    M.Stem({0, 0, 17}, {0, 0, 24}, 16, 15, Leather, 16);
    M.Block({14, 0, 21}, {3, 7, 5}, Brass);
    for (int S : {-1, 1})
    {
        M.Oval({0, S * 19., 38}, {14, 10, 12}, Brass, 16, true);
        M.Oval({0, S * 19., 42}, {14, 10.5, 11}, Steel, 16, true);
        M.Oval({0, S * 21., 45}, {10, 8, 9}, Inlay, 14, true);
        M.Oval({0, S * 21., 53}, {5, 5, 4}, Gold, 12, true);
    }
    M.Stem({0, 0, 40}, {2, 0, 45}, 17, 19, Ruby.Woven(Grain::MilledWool, .4f), 16);
    M.Oval({4, 0, 55}, {17, 18, 18}, Steel, 18, true);
    M.Oval({9, 0, 53}, {15, 17, 11}, Coal, 17, true);
    M.Stem({3, 0, 58}, {2, 0, 61}, 19.7, 19.2, Brass, 22);
    M.Oval({2, 0, 61}, {18, 17, 15}, Iron, 17, true);
    M.Block({22, 0, 54}, {3, 3, 10}, Gold);
    for (int S : {-1, 1})
    {
        M.Oval({22, 6. * S, 55}, {2, 4.4, 2.1}, Cold, 12, true);
        M.HornCurve({16, 3. * S, 62}, {16, 17. * S, 63}, {-8, 16. * S, 70}, 2.7, Gold);
    }
    M.HornCurve({17, 0, 63}, {9, 0, 79}, {-15, 0, 69}, 4.5, Brass);
    M.HornCurve({4, 0, 76}, {-14, 0, 92}, {-35, 0, 59}, 8.4, Ruby);
    M.HornCurve({4, 0, 78}, {-15, 0, 94}, {-37, 0, 70}, 5.6, Finish(Grain::Feather, 0xfa3e37, -1, -1, .26));
}
void Gauntlet(Mesh &M, int Side)
{
    M.Stem({0, 0, 0}, {9, Side * 2., -10}, 6., 6.5, Leather, 12);
    M.Stem({8, Side * 2., -9}, {19, 0, -10}, 7., 8., Iron, 12);
    M.Stem({14, 0, -10}, {18, 0, -10}, 8.2, 8., Brass, 13);
    M.Oval({21, 0, -10}, {7.5, 6., 7.}, Steel, 13, true);
}
void Boot(Mesh &M)
{
    M.Stem({0, 0, 2}, {0, 0, 18}, 6., 6.5, Leather, 12);
    M.Stem({0, 0, 13}, {0, 0, 17}, 7., 7., Brass, 12);
    M.Oval({4, 0, 6}, {11, 6, 5.7}, Iron, 14, true);
}
} // namespace Sanctuary

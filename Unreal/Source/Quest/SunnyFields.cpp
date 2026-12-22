#include "MeadowMesh.h"

namespace Meadow
{
namespace
{
const Finish Sandstone(0x90867b), Slate(0x4d5264), Brass(0xffb545, .29, .65), Bark(0x4d3234);
const V Up(0, 0, 1), Right(0, 1, 0), Front(-1, 0, 0);

void Keep(Mesh &M, V Base, double Height, double Width)
{
    const V Top = Base + Up * Height;
    M.Stem(Base, Top, Width, Width * .9, 0x776851, 8);
    M.Stem(Top - Up * 16, Top, Width * .98, Width * 1.13, 0x765341, 8);
    M.Stem(Top, Top + Up * 6, Width * 1.14, Width * 1.14, 0xc99459);
    M.Stem(Top + Up * 6, Top + Up * (Width * 2.7), Width * 1.26, 2, 0x273243, 8);
    for (int I : {-1, 0, 1})
        M.Block(Top + V(-Width * .87, I * Width * .52, -40), V(4, 4, 13), Finish(0xffaa45, 1, 0, 3.2));
    const V Peak = Top + Up * (Width * 2.7);
    M.Stem(Peak, Peak + Up * 32, 2, 1, Brass);
    M.Tri(Peak + Up * 30, Peak + Up * 13, Peak + V(0, -65, 18), 0xc52926, Front);
}

void Horizon(Mesh &M, FRandomStream &Rng)
{
    // Gradient sky, distant cumulus banks, then three successively darker ridges.
    for (int I = 0; I < 96; ++I)
    {
        Finish Sky(0x62b4eb, 1, 0, 1.36);
        Sky.Color = FMath::Lerp(Sky.Color, Finish(0x226ddc).Color, float(I) / 110);
        V P(9000, 0, -380 + I * 22);
        M.Quad(P - Right * 6000, P + Right * 6000, P + Right * 6000 + Up * 23, P - Right * 6000 + Up * 23,
               Sky, Front);
    }
    for (int I = 0; I < 13; I++)
    {
        V P(7960, Rng.FRandRange(-3600, 3600), Rng.FRandRange(480, 1360));
        for (int J = -4; J <= 4; J++)
        {
            M.Oval(P + Right * J * 121, V(156, 265, Rng.FRandRange(55, 200) * (1 - .15 * abs(J))),
                   Finish(0xffefcf, .95, 0, 1.2), 9);
        }
    }
    // Broken ridgelines in successively warmer layers. Keep the valley bright
    // behind the shoulders so the character reads even in the tree shadow.
    for (int I = 0; I < 4; I++)
    {
        const double X = 6800 - I * 1050;
        const uint32 Tints[] = {0x93afbc, 0x7194aa, 0x506893, 0x375878};
        V Last, Foot;
        double D = 0;
        for (int J = -145; J <= 145; J++)
        {
            double Y = J * 29;
            D = .88 * D + Rng.FRandRange(-27, 27);
            double Z =
                270 - I * 112 + 142 * sin(J * .079 + I * 3.28) + 69 * cos(J * .17 + I) + D + abs(Y) * .055;
            V A(X, Y, Z), B(X - 350, Y, -450);
            if (J > -145)
            {
                M.Quad(Last, A, B, Foot, Finish(Tints[I], .88, 0, .21), Front);
                if (I > 1 && J % 2 == 0)
                    M.Stem(A - Up * 44, A + Up * Rng.RandRange(22, 102), 29, 1, Tints[I], 5);
            }
            Last = A;
            Foot = B;
        }
    }
    // The setting sun is emissive and sits beyond the nearer ridges.
    M.Oval(V(6080, 850, 389), V(25, 156, 156), Finish(0xffca68, 1, 0, 24), 44, true);
    V Crag(2870, -231, -185);
    for (int I = 0; I < 32; I++)
    {
        V P = Crag + V(Rng.FRandRange(-260, 260), Rng.FRandRange(-510, 510), -95);
        double H = 331 - .32 * abs(P.Y - Crag.Y) + Rng.RandRange(-48, 38);
        M.Stem(P, P + Up * H, 202, 103, 0x4e6170, 7);
        M.Oval(P + Up * H, V(124, 127, 32), 0x75803f, 8);
    }
    M.Block(Crag + Up * 248, V(80, 160, 59), 0x5f5d57);
    Keep(M, Crag + Up * 218, 240, 48);
    Keep(M, Crag + V(22, -75, 200), 182, 30);
    Keep(M, Crag + V(-67, 76, 195), 167, 40);
    Keep(M, Crag + V(-80, -162, 149), 154, 30);
    Keep(M, Crag + V(-70, 169, 150), 123, 31);
    for (int I = 0; I < 16; I++)
    {
        V A = Crag + V(Rng.RandRange(-130, 50), Rng.RandRange(-215, 225), 108);
        Keep(M, A, Rng.RandRange(65, 150), Rng.RandRange(10, 23));
    }
    Keep(M, Crag + V(70, 65, 218), 304, 37);
    for (int I = 0; I < 10; I++)
    {
        V A = Crag + V(-170, 202 + I * 84, 205 - 10 * I);
        M.Block(A - Up * 142, V(21, 15, 142), 0x625751);
        M.Block(A - Up * 11, V(24, 45, 13), 0x5c5450);
        for (int S : {-1, 1})
            M.Stem(A - Up * 60, A + V(0, S * 43, -13), 13, 10, 0x625751);
    }
    for (int I = -3; I <= 3; I++)
        M.Block(Crag + V(-80, 42 * I, 311), V(9, 11, 14), 0xc8b392);
    for (int I = 0; I < 5; I++)
    {
        V P(1740, 60 + I * 41, 221 + Rng.RandRange(0, 76));
        for (int S : {-1, 1})
            M.Tri(P, P + V(0, 12 * S, 12), P + V(0, 26 * S, 10), 0x344457, Front);
    }
}

double Terrain(double X, double Y)
{
    if (X < 0)
        return -.006 * X + .000032 * X * X + 6 * sin(Y * .022);
    const double Ridge = 45 * sin(Y * .007 + X * .003) + 26 * sin(Y * .013 - X * .006) +
                         18 * cos(Y * .0034 + X * .013) + .048 * abs(Y);
    return FMath::Clamp((X - 130) / 480, 0., 1.) * Ridge;
}

void Fir(Mesh &M, V P, double H, FRandomStream &Rng)
{
    FRandomStream Detail(Rng.RandRange(3, 150000));
    M.Stem(P, P + Up * H, H * .022, H * .003, Bark, 6);
    Finish Needles(Detail.FRand() > .53 ? 0x203e40 : 0x317149);
    for (int I = 0; I < 41; I++)
    {
        double T = .15 + .84 * I / 40.;
        V A = P + Up * H * T;
        double Angle = I * 2.4;
        V Out(cos(Angle), sin(Angle), 0), Side = Out ^ Up;
        double Length = H * (1.08 - T) * Detail.FRandRange(.14, .31);
        V B = A + Out * Length - Up * Length * .48;
        for (int J = -1; J <= 1; J += 2)
        {
            V C = A + (Out * .47 + Side * .47 * J - Up * .8) * Length;
            M.Tri(A + Up * Length * .46, C, B, Needles.Shade(.72 + T * .7), Out + Up);
            M.Tri(A - Up * Length * .15, C, B, Needles.Shade(.53), Out);
            for (int K = 0; K < 4; K++)
            {
                V Tip = FMath::Lerp(B, C, K * .24);
                M.Tri(A + Up * .2 * Length, Tip, Tip + (Out * .3 - Up * .33 + Side * .18 * J) * Length,
                      Needles, Out + Up);
            }
        }
    }
}
void OldOak(Mesh &M, V P, FRandomStream &Rng)
{
    const V Bend = P + V(10, -58, 230), Crown = Bend + V(0, 136, 170);
    M.Stem(P - Up * 42, Bend, 86, 56, Bark, 11);
    M.Stem(Bend, Crown, 57, 33, Bark, 10);
    for (int I = 0; I < 9; ++I)
    {
        double A = I * UE_DOUBLE_PI * 2 / 9;
        V N(cos(A), sin(A), 0);
        M.Stem(P + Up * 94 + N * 45, P + N * 178, 35, 3, Bark, 6);
    }
    for (int I = -3; I <= 3; I++)
    {
        V Start = I > 0 ? Crown : Bend;
        V Fork = Start + V(Rng.RandRange(-90, 100), I * 50, Rng.RandRange(38, 156));
        V Tip = Fork + V(0, I * 19, Rng.RandRange(53, 121));
        M.Stem(Start, Fork, 37, 17, Bark);
        M.Stem(Fork, Tip, 18, 5, Bark);
        for (int J = 0; J < 17; J++)
        {
            V B = Tip + V(Rng.RandRange(-88, 72), Rng.RandRange(-126, 126), Rng.RandRange(-51, 74));
            const uint32 Palette[] = {0x2d7031, 0x429536, 0x7da137, 0x99c842, 0x96b73c};
            M.Oval(B, V(49, 59, 47) * Rng.FRandRange(.55, 1.24), Palette[Rng.RandRange(0, 4)], 7);
        }
    }
    // Break the silhouette into sprays of amber leaves against the sky.
    FRandomStream Leaves(177);
    for (int J = 0; J < 7; J++)
    {
        V Tip = Crown + V(-85, 72 + J * 33, Leaves.FRandRange(-69, 27));
        V BendTip = FMath::Lerp(Crown, Tip, .62) + Up * Leaves.FRandRange(-26, 18);
        M.Stem(Crown, BendTip, 12, 6, Bark);
        M.Stem(BendTip, Tip, 6, 1, Bark);
        for (int I = 0; I < 13; I++)
        {
            V A = FMath::Lerp(BendTip, Tip, I / 13.);
            V B = A + V(Leaves.FRandRange(-18, 18), Leaves.FRandRange(21, 78), Leaves.FRandRange(-55, 29));
            M.Stem(A, B, 1.5, .2, Bark, 4);
            for (int K = 0; K < 17; K++)
            {
                V L =
                    B + V(Leaves.FRandRange(-18, 18), Leaves.FRandRange(-28, 30), Leaves.FRandRange(-13, 13));
                V D(0, Leaves.FRandRange(-13, 21), Leaves.FRandRange(-19, 3)), T = (D ^ Front) * .29;
                M.Quad(L, L + D * .51 + T, L + D, L + D * .46 - T,
                       Finish(K % 3 ? 0x408431 : 0xb5ca36, .8, 0, .18), Front);
            }
        }
    }
}

void Arch(Mesh &M, V P, FRandomStream &Rng)
{
    for (int S : {-1, 1})
    {
        V A = P + Right * (S * 155);
        for (int I = 0; I < 6; I++)
        {
            double R = I == 0 || I == 5 ? 60 : 47;
            M.Block(A + Up * (I * 43 + 20), V(R, R, 20.9), Sandstone.Shade(Rng.FRandRange(.65, 1.1)),
                    FRotator(0, Rng.FRandRange(-3, 3), 0));
        }
        for (int I = 0; I < 24; I++)
        {
            V B = A + V(Rng.RandRange(-92, 92), Rng.RandRange(-87, 84), 10);
            M.Oval(B, V(51, 46, 38) * Rng.FRandRange(.3, 1.2), Slate, 7);
            M.Oval(B + Up * 22, V(43, 37, 18), 0x595836, 6);
        }
    }
    V C = P + Up * 258;
    for (int I = 0; I < 13; I++)
    {
        const double A = UE_DOUBLE_PI * (I + .5) / 13;
        V N(0, cos(A), sin(A));
        M.Block(C + N * 155, V(49, 45, 18), Sandstone.Shade(Rng.FRandRange(.65, 1.1)),
                FRotator(0, 0, -FMath::RadiansToDegrees(A)));
        M.Oval(C + N * 197, V(61, 38, 26), 0x53592e, 7);
        if (I % 2)
        {
            V B = C + N * 199 + Front * 54;
            const int Count = Rng.RandRange(5, 21);
            for (int J = 0; J < Count; J++)
                M.Oval(B + V(0, 7 * sin(J * .6), -J * 6), V(8, 16, 10) * (1. - J * .034), 0x345e23, 5);
        }
    }
    // Taller broken buttresses and the creepers clinging to the old stone.
    for (int S : {-1, 1})
    {
        V Foot = P + V(-56, 155 * S, 0);
        for (int J : {-1, 1})
        {
            V Edge = Foot + Right * 40 * J;
            M.Stem(Edge, Edge + Up * 252, 11, 9, Slate);
            for (int I : {32, 63, 201, 231})
                M.Stem(Edge + Up * I, Edge + Up * (I + 7), 14, 14, Brass.Shade(.51));
        }
        for (int J = 0; J < 20; J++)
        {
            V B = Foot + V(Rng.RandRange(-40, -22), Rng.RandRange(-70, 67), Rng.RandRange(246, 380));
            int Len = Rng.RandRange(4, 28);
            for (int I = 0; I < Len; I++)
            {
                V D = B + V(0, 2 * sin(I * .55), -6);
                M.Stem(B, D, .95, .96, Bark, 4);
                V Sprig = D + V(-2, (I % 2 ? 1 : -1) * Rng.FRandRange(5, 13), -8);
                M.Quad(B, D, Sprig, D + V(-1, (I % 2 ? 6 : -6), 3), I % 3 ? 0x546032 : 0x9b7e35, Front);
                B = D;
            }
        }
    }
    // A split-tail standard on the near pier.
    const V A = P + V(-68, -155, 256);
    M.Stem(A - Right * 56, A + Right * 56, 3, 3, Brass);
    auto Point = [A](double Y, double Z) { return A + V(-5 * sin(Z * .07), Y, -Z); };
    for (int I = 0; I < 12; I++)
    {
        const int Z = I * 10;
        M.Quad(Point(-36, Z), Point(36, Z), Point(36, Z + 10), Point(-36, Z + 10), 0x721b1f, Front);
        for (int S : {-1, 1})
            M.Stem(Point(S * 31, Z) + Front, Point(S * 31, Z + 10) + Front, 1.5, 1.5, Brass, 4);
    }
    for (int S : {-1, 1})
    {
        M.Tri(Point(36 * S, 120), Point(0, 120), Point(36 * S, 162), 0x721b1f, Front);
        for (int T : {-1, 1})
            M.Stem(A + V(-10, 18 * S, -63), A + V(-10, 0, -63 + 33 * T), 2, 2, Brass, 4);
    }
    M.Oval(A + V(-11, 0, -63), V(4, 7, 12), Brass, 6);
    // An iron lantern on the old stone pier.
    V Lamp(226, 412, 178);
    M.Stem(Lamp + Up * 58, Lamp + Up * 22, 1.4, 1.4, Bark);
    M.Stem(Lamp + Up * 58, Lamp + Up * 58 - Front * 72, 3, 3, Bark);
    M.Stem(Lamp - Up * 16, Lamp + Up * 12, 10, 13, Finish(0xffae40, .4, 0, 1.8), 6);
    M.Stem(Lamp + Up * 12, Lamp + Up * 27, 18, 2, Slate, 6);
    M.Stem(Lamp - Up * 23, Lamp - Up * 16, 3, 14, Brass.Shade(.6), 6);
    for (int I = 0; I < 6; I++)
    {
        V N(cos(I * 1.047), sin(I * 1.047), 0);
        M.Stem(Lamp - Up * 16 + N * 11, Lamp + Up * 13 + N * 14, 1.5, 1.55, Bark, 5);
    }
}

void Wildflower(Mesh &M, V P, double Height, Finish Dye, FRandomStream &Rng)
{
    V N(-.78, Rng.FRandRange(-.6, .6), .74);
    N.Normalize();
    V A, B;
    N.FindBestAxisVectors(A, B);
    V Head = P + V(Rng.FRandRange(-5, 5), Rng.FRandRange(-7, 7), Height);
    M.Tri(P - Right, P + Right, Head, 0x5a821c, Front);
    M.Oval(Head, V(2.4, 2.4, 2.4), Finish(0xffa113, .8, 0, .75), 5);
    for (int J = 0; J < 6; J++)
    {
        V U = A * cos(J * 1.047) + B * sin(J * 1.047), W = U ^ N;
        V Tip = Head + U * (Height * .18) + N;
        M.Quad(Head, Tip + W * 2, Tip + U * 1.7, Tip - W * 2, Dye, N);
    }
}
}

void Landscape(Mesh &Ground, Mesh &Vista, Mesh &Pollen)
{
    FRandomStream Rng(103);
    Horizon(Vista, Rng);
    for (int I = 0; I < 132; I++)
    {
        double X = Rng.FRandRange(560, 1980), Y = Rng.FRandRange(-1490, 1490);
        if (abs(Y) < 255 + X * .17)
            continue;
        Fir(Vista, V(X, Y, Terrain(X, Y) - 23), Rng.FRandRange(104, 410), Rng);
    }
    Ground.Hills(Terrain);
    // Preserve the placement stream used by the rest of the meadow.
    for (int I = 0; I < 88 * 84; I++)
        Rng.GetUnsignedInt();
    OldOak(Ground, V(215, -584, -5), Rng);
    Arch(Ground, V(360, 601, -3), Rng);
    for (int I = 0; I < 80; I++)
    {
        V P(Rng.FRandRange(110, 290), Rng.FRandRange(-880, 880), 0);
        if (abs(P.Y) < 315)
            continue;
        Ground.Oval(P, V(53, 58, 46) * Rng.FRandRange(.3, 1.4), Slate.Shade(Rng.FRandRange(.76, 1.6)), 7);
    }
    // Interrupted wheel ruts edged by worn cobbles.
    for (int I = 0; I < 470; I++)
    {
        double X = Rng.FRandRange(-177, 126), Y = Rng.FRandRange(-653, 653);
        double R = Rng.FRandRange(1.5, 8);
        if (abs(X) > 90 && I % 3 == 0)
            R *= 3.8;
        Ground.Oval(V(X, Y, Terrain(X, Y) - 2), V(R * .79, R * 1.24, 1 + R * .29),
                    Finish(I % 3 ? 0xb49b75 : 0x6a5949).Shade(Rng.FRandRange(.69, 1.22)), 6);
    }
    for (int I = 0; I < 14500; I++)
    {
        double X = Rng.FRandRange(-851, 703), Y = Rng.FRandRange(-880, 880);
        if (X > -240 + sin(Y * .028) * 23 && X < 116 + cos(Y * .019) * 32)
            continue;
        V P(X, Y, Terrain(X, Y) - 6);
        const uint32 Colors[] = {0x498f32, 0x63a543, 0x99bb48, 0x89ae3f, 0xc09e3c, 0x42832b};
        Finish Leaf(Colors[Rng.RandRange(0, 5)]);
        double H = Rng.FRandRange(11, 38) * (X < -450 ? 1.42 : (X < 0 ? .71 : 1.));
        if (X < -250)
            Leaf = Leaf.Shade(.38);
        for (int J = -1; J <= 1; J++)
        {
            V B = P + Right * J * 6;
            Ground.Tri(B - Right * 3.5, B + Right * 3.5,
                       B + V(J * 4, J * 10 + sin(Y * .02) * 9 - 7, H * Rng.FRandRange(.56, 1.34)), Leaf,
                       V(-.6, 0, 1));
        }
        if (I % 25 == 0 && X < 354)
        {
            const uint32 Dye[] = {0xfff8cd, 0xffa712, 0xffffff, 0xac75ff, 0xff5325};
            Wildflower(Ground, P, H + 8, Finish(Dye[Rng.RandRange(0, 4)], .82, 0, .58), Rng);
        }
    }
    // A cluster of long seed heads at each edge frames a clear combat lane.
    for (int S : {-1, 1})
        for (int I = 0; I < 165; I++)
        {
            double Y = S * Rng.FRandRange(295, 620), X = Rng.FRandRange(-445, -225);
            V P(X, Y, Terrain(X, Y) - 4), B = P + V(0, -8, Rng.FRandRange(42, 98));
            Ground.Stem(P, B, 1.1, .74, 0x575027, 4);
            Ground.Stem(B, B + V(0, -6, 19), 2.4, .3, 0xac833b, 5);
            for (int J : {-1, 1})
                Ground.Tri(P - Right * 3, P + Right * 4, P + V(0, J * 19, Rng.FRandRange(34, 72)), 0x55521e,
                           Front);
        }
    for (int I = 0; I < 138; I++)
    {
        V P(Rng.FRandRange(-290, 371), Rng.FRandRange(-610, 610), Rng.FRandRange(17, 380));
        const double R = Rng.FRandRange(.18, 1.45);
        Pollen.Oval(P, V(R, R, R), Finish(0xffc55f, 1, 0, 6.4), 4);
    }
}
}

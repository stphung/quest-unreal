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
    M.Stem(Base, Top, Width, Width * .9, 0xb6b0a3, 8);
    M.Stem(Top - Up * 16, Top, Width * .98, Width * 1.13, 0xc19075, 8);
    M.Stem(Top, Top + Up * 6, Width * 1.14, Width * 1.14, 0xf0c395);
    M.Stem(Top + Up * 6, Top + Up * (Width * 2.7), Width * 1.26, 2, 0x465470, 8);
    for (int I : {-1, 0, 1})
        M.Block(Top + V(-Width * .87, I * Width * .52, -40), V(4, 3, 10), 0x384355);
    const V Peak = Top + Up * (Width * 2.7);
    M.Stem(Peak, Peak + Up * 32, 2, 1, Brass);
    M.Tri(Peak + Up * 30, Peak + Up * 13, Peak + V(0, -65, 18), 0xc52926, Front);
}

void Horizon(Mesh &M, FRandomStream &Rng)
{
    // Gradient sky, distant cumulus banks, then three successively darker ridges.
    for (int I = 0; I < 96; ++I)
    {
        Finish Sky(0xffdfa9, 1, 0, 1.35);
        Sky.Color = FMath::Lerp(Sky.Color, Finish(0x439dcc).Color, float(I) / 95);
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
    for (int I = 0; I < 3; I++)
    {
        for (int J = -13; J <= 13; J++)
        {
            V P(6500 - 1200 * I, J * 320 + Rng.RandRange(-80, 80), -540);
            const double H = Rng.FRandRange(745, 1250) - I * 200;
            V Peak = P + V(0, Rng.FRandRange(-260, 260), H);
            M.Stem(P, Peak, 960, 20, Finish(I == 0 ? 0x94b5cd : I == 1 ? 0x6893b0 : 0x4a7992), 7);
            if (H > 1160)
                M.Stem(FMath::Lerp(P, Peak, .81), Peak + Up * 35, 233, 17, 0xffefe1, 7);
        }
    }
    V Crag(2570, 155, -128);
    for (int I = 0; I < 32; I++)
    {
        V P = Crag + V(Rng.FRandRange(-260, 260), Rng.FRandRange(-510, 510), -95);
        double H = 331 - .32 * abs(P.Y - Crag.Y) + Rng.RandRange(-48, 38);
        M.Stem(P, P + Up * H, 202, 103, 0x4e6170, 7);
        M.Oval(P + Up * H, V(124, 127, 32), 0x75803f, 8);
    }
    M.Block(Crag + Up * 248, V(80, 160, 59), 0xa48e80);
    Keep(M, Crag + Up * 218, 240, 48);
    Keep(M, Crag + V(22, -75, 200), 182, 30);
    Keep(M, Crag + V(-67, 76, 195), 167, 40);
    Keep(M, Crag + V(-80, -162, 149), 154, 30);
    Keep(M, Crag + V(-70, 169, 150), 123, 31);
    for (int I = -3; I <= 3; I++)
        M.Block(Crag + V(-80, 42 * I, 311), V(9, 11, 14), 0xc8b392);
    for (int I = 0; I < 5; I++)
    {
        V P(1740, -180 - I * 52, 263 + Rng.RandRange(0, 76));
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
    M.Stem(P, P + Up * (.86 * H), .042 * H, .01 * H, 0x422b31, 5);
    Finish Leaf(Rng.FRand() > .5 ? 0x1d5046 : 0x346448);
    for (int I = 0; I < 4; I++)
        M.Stem(P + Up * (H * (.15 + I * .15)), P + Up * (H * (.55 + I * .15)), H * (.238 - .035 * I), 0,
               Leaf.Shade(.67 + .22 * I), 7);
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
        V Fork = Start + V(Rng.RandRange(-90, 100), I * 85, Rng.RandRange(38, 156));
        V Tip = Fork + V(0, I * 28, Rng.RandRange(53, 121));
        M.Stem(Start, Fork, 37, 17, Bark);
        M.Stem(Fork, Tip, 18, 5, Bark);
        for (int J = 0; J < 17; J++)
        {
            V B = Tip + V(Rng.RandRange(-88, 72), Rng.RandRange(-126, 126), Rng.RandRange(-51, 74));
            const uint32 Palette[] = {0x99392b, 0xdb5129, 0xf78824, 0xffbd25, 0xf26b1a};
            M.Oval(B, V(80, 104, 63) * Rng.FRandRange(.55, 1.24), Palette[Rng.RandRange(0, 4)], 7);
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
            M.Oval(B + Up * 22, V(43, 37, 18), 0x718826, 6);
        }
    }
    V C = P + Up * 258;
    for (int I = 0; I < 13; I++)
    {
        const double A = UE_DOUBLE_PI * (I + .5) / 13;
        V N(0, cos(A), sin(A));
        M.Block(C + N * 155, V(49, 45, 18), Sandstone.Shade(Rng.FRandRange(.65, 1.1)),
                FRotator(0, 0, -FMath::RadiansToDegrees(A)));
        M.Oval(C + N * 197, V(61, 38, 26), 0x77952b, 7);
        if (I % 2)
        {
            V B = C + N * 199 + Front * 54;
            const int Count = Rng.RandRange(5, 21);
            for (int J = 0; J < Count; J++)
                M.Oval(B + V(0, 7 * sin(J * .6), -J * 6), V(8, 16, 10) * (1. - J * .034), 0x345e23, 5);
        }
    }
    // A split-tail standard on the near pier.
    const V A = P + V(-68, -155, 256);
    M.Stem(A - Right * 56, A + Right * 56, 3, 3, Brass);
    auto Point = [A](double Y, double Z) { return A + V(-5 * sin(Z * .07), Y, -Z); };
    for (int I = 0; I < 12; I++)
    {
        const int Z = I * 10;
        M.Quad(Point(-36, Z), Point(36, Z), Point(36, Z + 10), Point(-36, Z + 10), 0x9b1824, Front);
        for (int S : {-1, 1})
            M.Stem(Point(S * 31, Z) + Front, Point(S * 31, Z + 10) + Front, 1.5, 1.5, Brass, 4);
    }
    for (int S : {-1, 1})
    {
        M.Tri(Point(36 * S, 120), Point(0, 120), Point(36 * S, 162), 0x9b1824, Front);
        for (int T : {-1, 1})
            M.Stem(A + V(-10, 18 * S, -63), A + V(-10, 0, -63 + 33 * T), 2, 2, Brass, 4);
    }
    M.Oval(A + V(-11, 0, -63), V(4, 7, 12), Brass, 6);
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
    for (int I = 0; I < 174; I++)
    {
        double X = Rng.FRandRange(560, 1980), Y = Rng.FRandRange(-1490, 1490);
        if (abs(Y) < 160 + X * .14)
            continue;
        Fir(Vista, V(X, Y, Terrain(X, Y) - 23), Rng.FRandRange(85, 364), Rng);
    }
    for (int I = -26; I < 62; I++)
        for (int J = -42; J < 42; J++)
        {
            auto At = [](int A, int B) {
                double X = A * 42, Y = B * 42;
                return V(X, Y, Terrain(X, Y) - 3);
            };
            const double X = 42 * I;
            const Finish Grass(X < -190 ? 0x426624 : X > 510 ? 0x91a539 : 0x99b62d);
            const Finish Paint = X >= -212 && X < 126 ? Finish(0xc09453) : Grass;
            Ground.Quad(At(I, J), At(I + 1, J), At(I + 1, J + 1), At(I, J + 1),
                        Paint.Shade(Rng.FRandRange(.85, 1.04)), Up);
        }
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
                    Finish(I % 3 ? 0xe6b870 : 0x97754a).Shade(Rng.FRandRange(.69, 1.22)), 6);
    }
    for (int I = 0; I < 14500; I++)
    {
        double X = Rng.FRandRange(-851, 703), Y = Rng.FRandRange(-880, 880);
        if (X > -240 + sin(Y * .028) * 23 && X < 116 + cos(Y * .019) * 32)
            continue;
        V P(X, Y, Terrain(X, Y) - 6);
        const uint32 Colors[] = {0x568324, 0x95ac23, 0xcbd632, 0xacb42b, 0xe0bd46, 0x72912b};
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
    for (int I = 0; I < 99; I++)
    {
        V P(Rng.FRandRange(-290, 371), Rng.FRandRange(-610, 610), Rng.FRandRange(17, 380));
        const double R = Rng.FRandRange(.4, 1.65);
        Pollen.Oval(P, V(R, R, R), Finish(0xffcf50, 1, 0, 4.8), 4);
    }
}
}

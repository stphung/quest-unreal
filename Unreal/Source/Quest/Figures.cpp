#include "MeadowMesh.h"

namespace Meadow
{
namespace
{
// Organic surfaces are dielectric. Value and hue carry the shell markings.
const Finish Horn(0x614331, .87), Scale(0x374557, .87), Chitin(0x233145, .82), Ivory(0xffdf9b, .77),
    Ochre(0xf1982d, .81), Ember(0xff7515, .46, 0, 2.4);
const V Front(-1, 0, 0), Up(0, 0, 1), Right(0, 1, 0);

void Tine(Mesh &M, V A, V B, V C, double R, Finish Paint)
{
    M.HornCurve(A, B * 1.45 - (A + C) * .225, C, R, Paint);
}

void Antlers(Mesh &M)
{
    for (int S : {-1, 1})
    {
        V Root(S * 27, -33, 99), Fork(S * 56, -49, 151), B(S * 65, -16, 189), C(S * 70, 27, 211);
        if (S > 0)
        {
            Fork.Y += 21;
            B.Y += 28;
            B.Z -= 23;
            C.Y += 57;
            C.Z -= 19;
        }
        Tine(M, Root, Fork, B + V(0, 14, 6), 23, Horn);
        Tine(M, Fork, B, C + V(0, 19, 8), 14, Finish(0x9c622d));
        Tine(M, C - Right * 13, C + V(0, 18, 16), C + V(0, 25, 46), 9, Ivory);
        Tine(M, Fork, Fork + V(0, -32, 20), Fork + V(0, -52, S > 0 ? 42 : 72), 10, Ivory);
        Tine(M, B - Up * 5, B + V(S * 6, -14, 27), B + V(S * 10, -13, 57), 8, Ivory);
        if (S < 0)
            Tine(M, C - Right * 11, C + V(0, -14, 19), C + V(-4, -12, 42), 6, Ochre);
        M.Stem(Fork - Up * 7, Fork + Up * 4, 15, 14, Ochre);
    }
}

void InsectLegs(Mesh &M, Finish Shell, Finish Edge, bool Airborne, bool Upright = false)
{
    for (int S : {-1, 1})
        for (int I = Upright ? 0 : -1; I <= 1; I++)
        {
            V A(S * 21, 16 + I * 29, 49), B(S * 52, 11 + I * 61 + S * 7, 81 - I * 7),
                C(S * 74, 15 + I * 92 + S * 8, 15), D(S * 81, 25 + I * 107 + S * 8, -1);
            if (I == -1)
                B.Y += 27;
            if (Airborne)
            {
                B.Z -= 39;
                C.Y += 26;
                D.Y += 37;
            }
            if (Upright && I == 0)
            {
                B.Y -= 41;
                C.Y -= 60;
                D.Y -= 68;
            }
            M.Stem(A, B, 12, 9, Chitin);
            M.Stem(B, C, 10, 5, Chitin);
            M.Oval(C, V(5, 6, 6), Horn);
            M.Oval(B, V(12, 12, 13), Shell);
            M.Stem(B, B * .55 + C * .45, 12, 8, Shell);
            M.Stem(B * .58 + C * .42, B * .51 + C * .49, 9, 9, Edge);
            Tine(M, C, D, D - Right * 17, 6, Horn);
            Tine(M, B, B + V(S * 4, 8, 10), B + V(S * 7, 21, 18), 6, Shell);
        }
}

void InsectHead(Mesh &M, V H, Finish Shell, Finish Edge, bool Large)
{
    M.Loft({{H + V(0, -30, -12), 19, 18},
            {H + V(0, -10, -7), 36, 29},
            {H + V(0, 20, 2), 46, 39},
            {H + V(0, 38, 4), 46, 42}},
           Chitin, 16, true);
    for (int S : {-1, 1})
    {
        V A = H + V(S * 15, -20, -21), B = A + V(S * 15, -33, -16);
        Tine(M, A, B, B + V(-S * 19, -23, 20), 13, Horn);
        Tine(M, A, A + V(S * 24, -29, 10), A + V(S * 29, -53, Large ? 46 : 28), 12, Ivory);
        V Cheek = H + V(S * 32, -11, 0);
        M.Oval(Cheek, V(9, 17, 12), Scale, 10, true, .37);
        M.Oval(Cheek + V(7 * S, -2, 1), V(6, 13, 6), Ember, 11, true, .39);
        M.Stem(Cheek + V(S * 5, -17, 2), Cheek + V(S * 10, 23, 20), 5, 12, Shell);
        M.Stem(Cheek + V(S * 8, -14, 6), Cheek + V(S * 12, 19, 22), 2, 3, Edge);
        Tine(M, Cheek + Up * 13, Cheek + V(0, -27, 43), Cheek + V(0, -57, 49), 3.4, Chitin);
    }
}

void Wasp(Mesh &M, Finish Accent)
{
    Finish Gold(0xffad18, .79), Ink(0x302445, .9);
    InsectLegs(M, Gold, Accent, true);
    InsectHead(M, V(0, -54, 66), Gold, Accent, false);
    M.Loft({{{0, -31, 72}, 31, 31},
            {{0, -13, 77}, 42, 42},
            {{0, 18, 75}, 31, 29},
            {{0, 37, 64}, 14, 12},
            {{0, 72, 65}, 19, 18}},
           Ink, 18, true);
    M.Loft({{{0, 40, 63}, 16, 14},
            {{0, 71, 73}, 36, 35},
            {{0, 102, 81}, 33, 32},
            {{0, 130, 75}, 21, 20},
            {{0, 142, 64}, 8, 9}},
           Gold, 18, true);
    M.Loft({{{0, 59, 70}, 33, 30}, {{0, 72, 73}, 37, 37}, {{0, 79, 75}, 37, 37}}, Ink, 16, true);
    M.Loft({{{0, 103, 81}, 34, 33}, {{0, 115, 79}, 31, 29}, {{0, 124, 77}, 27, 23}}, Ink, 16, true);
    Tine(M, V(0, 129, 75), V(0, 151, 45), V(0, 132, 11), 16, Ink);
    // An arched leading edge and a scalloped trailing edge share fine veins.
    for (int S : {-1, 1})
        for (int I = 0; I < 2; I++)
        {
            V Root(S * 18, -6, 104);
            V Out(S * 42, 81 + I * 51 + S * 16, 116 - 64 * I + S * 10), Side = (Out ^ Front).GetSafeNormal();
            auto Vein = [&](double T, double F) {
                double Span =
                    (I ? 21 : 26) * sqrt(FMath::Max(0., 1. - FMath::Square(2 * T - 1))) * (.48 + .77 * T);
                return Root + Out * T + Side * (Span * F - 10 * sin(T * UE_DOUBLE_PI)) +
                       Front * (sin(T * UE_DOUBLE_PI) * (1. - F * F) * 9.);
            };
            for (int J = 0; J < 24; J++)
            {
                double T = J / 24., U = (J + 1) / 24.;
                for (int K = -4; K < 4; K++)
                {
                    double F = K * .25, G = F + .25;
                    M.Quad(Vein(T, F), Vein(U, F), Vein(U, G), Vein(T, G),
                           Finish(S < 0 ? 0xa8e4cd : 0x66afab, .88, 0, .16).Shade(.51 + .58 * T + .06 * K),
                           Front);
                }
                for (double Vn : {-1., .02, 1.})
                    M.Stem(Vein(T, Vn), Vein(U, Vn), Vn < 0 ? 2 : .96, Vn < 0 ? 2 : .96, 0x416576, 5);
            }
            for (double T : {.28, .5, .65})
                M.Stem(Vein(T, 0), Vein(T + .23, 1), 1.2, .42, 0x416576);
        }
}

void Mantis(Mesh &M, Finish Accent)
{
    const Finish Leaf(0x78bf2c), Pine(0x1f633e);
    InsectLegs(M, Pine, Leaf, false, true);
    M.Loft({{{0, -11, 72}, 21, 21}, {{0, 41, 65}, 34, 33}, {{0, 112, 85}, 19, 17}, {{0, 143, 107}, 1, 1}},
           Pine, 14, true);
    M.Loft({{{0, 21, 58}, 26, 23}, {{0, -4, 99}, 18, 18}, {{0, -18, 131}, 23, 22}, {{0, -29, 149}, 19, 16}},
           Leaf);
    InsectHead(M, V(0, -52, 152), Leaf, Accent, false);
    for (int S : {-1, 1})
    {
        V Root(S * 22, -16, 126), B(S * 54, -39, 80), Elbow(S * 65, -103 + S * 17, 136 - S * 23);
        M.Oval(Root, V(18, 17, 20), Pine);
        M.Oval(B, V(12, 12, 13), Leaf);
        M.Stem(Root, B, 13, 9, Pine);
        M.Stem(B, Elbow, 11, 19, Leaf);
        M.Oval(Elbow, V(18, 17, 17), Accent);
        Tine(M, Elbow, Elbow + V(0, -31, -32), Elbow + V(0, -26, -105), 17, Ivory);
    }
}

void Beetle(Mesh &M, bool Royal, Finish Accent)
{
    const Finish Shell(Royal ? 0x177465 : 0x3656af, .79), Edge = Royal ? Ochre : Accent;
    InsectLegs(M, Shell, Edge, false);
    M.Loft({{{0, -55, 63}, 24, 17},
            {{0, -15, 65}, 46, 32},
            {{0, 28, 68}, 49, 36},
            {{0, 79, 68}, 37, 26},
            {{0, 111, 56}, 6, 4}},
           Chitin, 16, true);
    M.Loft({{{0, -15, 78}, 36, 32},
            {{0, 20, 84}, 58, 57},
            {{0, 65, 86}, 51, 48},
            {{0, 101, 79}, 31, 28},
            {{0, 119, 62}, 5, 6}},
           Shell, 18, true);
    M.Loft({{{0, -51, 74}, 30, 36}, {{0, -25, 82}, 55, 52}, {{0, -4, 81}, 61, 56}, {{0, 7, 70}, 55, 43}},
           Shell.Shade(.74), 16, true);
    M.Loft({{{0, -11, 81}, 61, 56}, {{0, -4, 81}, 63, 57}, {{0, -2, 81}, 62, 56}}, Edge, 16, true);
    InsectHead(M, V(0, -58, 65), Shell, Edge, true);
    Tine(M, V(0, -52, 80), V(0, -106, 101), V(0, -130, 144), 20, Shell);
    for (int S : {-1, 1})
    {
        // Painted petal markings follow the flank rather than a row of gems.
        V Bud(S * 56, 48, 98);
        for (int I : {-1, 0, 1})
        {
            V Tip = Bud + V(-11 * S, 28 + 8 * I, 7 + I * 27);
            Tine(M, Bud, FMath::Lerp(Bud, Tip, .5) + Up * 4, Tip, 7, Edge);
        }
        if (Royal)
        {
            Tine(M, V(S * 12, 35, 133), V(S * 21, 54, 151), V(S * 22, 94, 170 - S * 11), 18, Shell);
            Tine(M, V(S * 10, 79, 115), V(S * 19, 98, 126), V(S * 20, 129, 139), 13, Shell);
        }
    }
    if (!Royal)
        return;
    Antlers(M);
    V Mark(-58, -23, 92);
    for (int S : {-1, 1})
        for (int J : {-1, 1})
            M.Stem(Mark + V(0, 15 * S, 0), Mark + V(0, 0, J * 21), 3, 3, Ochre);
    M.Oval(Mark, V(7, 9, 15), Finish(0xff942e, .69, 0, 1.35), 9);
}

void Crawler(Mesh &M, bool Snake, bool Plant, bool Toad)
{
    Finish Hide(Snake ? 0x385962 : Plant ? 0x496434 : Toad ? 0x637041 : 0x705859);
    if (Toad || Plant)
    {
        M.Oval(V(0, 12, 38), V(48, 63, 42), Hide, 14);
        for (int S : {-1, 1})
        {
            M.Oval(V(34 * S, 39, 31), V(27, 43, 31), Hide.Shade(.71), 11);
            M.Stem(V(30 * S, -17, 51), V(40 * S, -34, 6), 11, 6, Hide);
            for (int I : {-1, 0, 1})
                M.Stem(V(40 * S, -34, 6), V((40 + I * 10) * S, -55, 0), 4, 1, Horn);
        }
        if (Plant)
            for (int I = -3; I <= 3; I++)
            {
                V B(0, 14, 66), T(0, 30 + 30 * I, 166 - 8 * abs(I));
                V A = FMath::Lerp(B, T, .65);
                M.Quad(B, A + V(-6, 15, 0), T, A - V(-6, 15, 0), Hide.Shade(1 + .17 * I), Front);
                M.Stem(B, T, 2, 0, Ochre);
            }
    }
    else
    {
        for (int I = 0; I < 12; I++)
        {
            V P(0, 81 - I * 11, 22 + (Snake ? .76 : .26) * I * I);
            M.Oval(P, V(29, 27, 24), Hide.Shade(I % 2 ? 1 : .66), 12);
            M.Stem(P, P + V(0, 15, 35), 7, 0, Horn);
        }
    }
    V H(0, -46, Snake ? 119 : 61);
    M.Loft({{H - Right * 42, 16, 6}, {H - Right * 17, 32, 18}, {H, 35, 24}, {H + Right * 29, 21, 18}}, Hide,
           12, true);
    for (int S : {-1, 1})
    {
        V Eye = H + V(S * 27, -13, 13);
        M.Oval(Eye, V(8, 10, 9), Horn, 9);
        M.Oval(Eye + V(7 * S, -2, 0), V(3, 4, 6), Ember, 9);
        Tine(M, Eye + Up * 5, Eye + V(0, 19, 17), Eye + V(0, 38, 26), 9, Hide);
        M.Stem(H + V(S * 18, -33, 0), H + V(S * 23, -40, -18), 4, 0, Ivory);
    }
}
void Stalker(Mesh &M, Finish Hide, bool Drake, bool Royal)
{
    const Finish Pale(Drake ? 0xe4af61 : 0xcad6e5), Shadow = Hide.Shade(.42);
    M.Loft({{{0, -66, 93}, 19, 29},
            {{0, -38, 97}, 44, 48},
            {{0, 16, 92}, 32, 33},
            {{0, 58, 94}, 36, 37},
            {{0, 87, 86}, 17, 19}},
           Hide, 18, true);
    M.Loft(
        {{{0, -77, 90}, 24, 24}, {{0, -61, 113}, 39, 42}, {{0, -42, 113}, 43, 49}, {{0, -17, 100}, 39, 39}},
        Hide, 15, true);
    V H(0, -76, 127);
    for (int S : {-1, 1})
    {
        for (int J : {-1, 1})
        {
            V C(S * 25, J * 46, 99), K(S * 27, J * 55 + S * 9, 49), A(S * 27, J * 63 + S * 18, 14);
            if (J > 0)
            {
                K.Y -= 18;
                A.Y += 7;
            }
            M.Oval(C, V(19, 26, 32), Hide, 13);
            M.Stem(C, K, 22, 11, Hide, 13);
            M.Oval(K, V(13, 14, 16), Shadow);
            M.Stem(K, A, 12, 8, Shadow, 12);
            M.Oval(A - Right * 9 - Up * 5, V(13, 21, 11), Shadow);
            for (int I = -1; I <= 1; I++)
                M.Stem(A + V(I * 7, -19, -5), A + V(I * 8, -34, -11), 4, 0, Pale);
        }
        for (int I = 0; I < 6; I++)
        {
            V B(S * 27, -56 + I * 9, 129 - I * 5);
            Tine(M, B, B + V(S * 18, 14, 0), B + V(S * 8, 29, -56 + I * 6), 16,
                 (I < 3 ? Pale : Hide).Shade(1 - .1 * I));
        }
        V Ear = H + V(S * 18, 8, 19);
        Tine(M, Ear, Ear + V(S * 9, 14, 27), Ear + V(S * 8, Drake ? 77 : 36, Drake ? 49 : 52), 16,
             Drake ? Ivory : Hide);
        if (!Drake)
            Tine(M, Ear, Ear + V(S * 11, 12, 27), Ear + V(S * 9, 26, 42), 9, Shadow);
    }
    M.Loft({{H + V(0, -57, -13), 11, 9}, {H + V(0, -34, -7), 19, 12}, {H, 31, 28}, {H + V(0, 23, 0), 29, 22}},
           Hide, 16, true);
    M.Oval(H + V(0, -53, -10), V(13, 11, 9), Chitin);
    M.Oval(H + V(0, -20, -22), V(20, 34, 9), Shadow, 13, true, .19);
    for (int S : {-1, 1})
    {
        V Eye = H + V(S * 25, -13, 6);
        M.Oval(Eye, V(6, 11, 5), Ember, 11, true, .32);
        Tine(M, Eye - Right * 12, Eye + V(S * 3, 5, 12), Eye + V(S * 9, 28, 22), 7, Shadow);
        M.Stem(H + V(S * 15, -35, -10), H + V(S * 16, -32, -32), 5, 0, Ivory);
        for (int I = 0; I < 3; I++)
            M.Stem(H + V(S * 17, -27 + I * 6, -9), H + V(S * 19, -29 + I * 6, -23), 3, 0, Pale);
    }
    Tine(M, V(0, 61, 99), V(0, 117, 62), V(0, 165, Drake ? 94 : 31), Drake ? 23 : 31, Hide);
    if (Drake)
    {
        for (int S : {-1, 1})
        {
            V Root(S * 17, 0, 109), Elbow(S * 42, 55, 192), Apex(S * 47, 134 + S * 24, 219 + S * 19);
            M.Stem(Root, Elbow, 17, 11, Shadow);
            M.Stem(Elbow, Apex, 11, 7, Hide);
            Tine(M, Apex, Apex + V(0, 18, 8), Apex + V(0, 38, 3), 7, Ivory);
            V Last = Root;
            for (int J = 0; J <= 4; J++)
            {
                V End = Apex + V(S * 14, 15 + J * 9, -98 + J * 19);
                V Origin = FMath::Lerp(Elbow, Apex, J * .25);
                V Mid = FMath::Lerp(Last, End, .51) + Up * 14;
                V Prev = J ? FMath::Lerp(Elbow, Apex, (J - 1) * .25) : Elbow;
                M.Quad(Prev, Last, Mid, Origin, Finish(S < 0 ? 0xad3650 : 0x502443), Front);
                M.Tri(Origin, Mid, End, Finish(S < 0 ? 0xda5634 : 0x8c2941), Front);
                M.Stem(Origin, End, 5, 1, Shadow);
                Last = End;
            }
        }
    }
    else if (Royal)
    {
        for (int I = 0; I < 6; I++)
        {
            V B(0, -45 + I * 12, 131 - I * 3);
            Tine(M, B, B + V(0, 23, 27), B + V(0, 36, 63 - I * 5), 15, I % 2 ? Pale : Hide);
        }
    }
}

void Widow(Mesh &M, Finish Shell, bool Royal)
{
    Finish Mark(Royal ? 0xf45838 : 0xad41ad, .74, 0, .29);
    M.Oval(V(0, 58, 94), V(59, 71, 63), Shell, 16, true, .29);
    M.Oval(V(0, -27, 74), V(44, 57, 42), Chitin);
    for (int I = -2; I < 2; I++)
        for (int S : {-1, 1})
        {
            const double T = I + .5;
            V A(S * 24, 3 + T * 23, 71), B(S * 59, 4 + T * 74, 133 + S * 13 - 19 * abs(T)),
                C(S * 85, 8 + T * 103, 16);
            M.Stem(A, B, 11, 8, Shell);
            M.Stem(B, C, 11, 3, Chitin);
            M.Stem(B, FMath::Lerp(B, C, .22), 12, 9, Mark);
            M.Oval(B, V(12, 12, 15), Shell);
            Tine(M, B, B + V(8 * S, T * 4, 12), B + V(13 * S, T * 12, 25), 7, Ivory);
            Tine(M, C, C - Up * 11, C - Up * 16 - Right * 14, 5, Horn);
        }
    for (int S : {-1, 1})
    {
        V Fang(S * 16, -70, 68);
        Tine(M, Fang, Fang + V(S * 8, -24, -17), Fang - Right * 9 - Up * 46, 14, Ivory);
        for (int I = 0; I < 3; I++)
            M.Oval(Fang + V(S * (I * 9 + 1), I * 7, 18 + I * 3), V(7, 11, 9 - I * 2), Ember);
        for (int J = -2; J <= 2; J++)
        {
            V A(0, 65 + J * 18, 148 - J * J * 3);
            Tine(M, A, A + V(S * 35, 10, 2), A + V(S * 58, 0, -36), 9, Mark);
            if (Royal)
                Tine(M, A, A + V(14 * S, 6, 13), A + V(S * 28, 21, 53 - 7 * J * J), 12, Horn);
        }
    }
}
void Warden(Mesh &M, Finish Hide, Finish Accent, bool Timber, bool Royal, bool Ghost)
{
    const Finish Dark = Hide.Shade(.39);
    const Finish Rune(0x74ffcf, .65, 0, 1.92);
    const Finish Edge = Royal ? Ochre : Timber ? Finish(0x849732) : Accent;
    M.Loft({{{0, 22, 50}, 28, 24},
            {{0, 13, 82}, 34, 31},
            {{0, 5, 104}, 32, 25},
            {{0, -12, 153}, 53, 47},
            {{0, -19, 180}, 37, 28}},
           Hide, 15, false, .076);
    for (int S : {-1, 1})
    {
        V Hip(S * 19, 14, 73), Knee(S * 25, S * 28 + 9, 42), Foot(S * 27, S * 36 + 15, 6);
        if (!Ghost)
        {
            M.Stem(Hip, Knee, 24, 19, Dark);
            M.Stem(Knee, Foot, 18, 23, Hide);
            M.Oval(Foot - Right * 13, V(22, 36, 12), Dark);
            for (int J = -1; J <= 1; J++)
                Tine(M, Foot + V(J * 12, -16, 8), Foot + V(J * 15, -34, 5), Foot + V(J * 17, -52, -5), 7,
                     Timber ? Hide : Ivory);
        }
        else
            for (int I = -3; I <= 3; I++)
            {
                V A(18 * S, 13 + I * 6, 91), B(S * 34, I * 11, 32);
                Tine(M, A, B, B + V(0, 83, 12 * I), 20, I % 2 ? Hide : Accent);
            }
        V Joint(S * 47, -6, 158), Arm(S * 65, 14 + S * 43, 111), Hand(S * 71, Arm.Y - 44, 71 - S * 12);
        M.Stem(Joint, Arm, 23, 19, Dark);
        M.Stem(Arm, Hand, 25, 17, Hide);
        M.Oval(Arm, V(25, 28, 23), Hide);
        M.Oval(Hand, V(24, 23, 21), Dark);
        for (int J = 0; J < 4; J++)
        {
            V A = Hand + V(S * (13 - 8 * J), J * 6 - 15, 1);
            Tine(M, A, A + V(S * 13, -11, -27), A + V(-7 * S, -22, -42), 9, Timber ? Hide : Ivory);
        }
        M.Oval(Joint, V(34, 39, 31), Dark);
        M.Oval(Joint + Up * 8, V(34, 39, 27), Edge);
        M.Oval(Joint + Up * 14, V(33, 38, 26), Hide);
        for (int J = -1; J <= 1; J++)
        {
            V Base = Joint + V(12 * S, 18 + J * 13, 27 - J * J * 6);
            Tine(M, Base, Base + V(S * 12, 14, 14), Base + V(S * 8, 26, 37 + J * 11), 10, Edge);
        }
        if (Timber)
        {
            V Fork = Joint + V(S * 6, 59, 53);
            Tine(M, Joint, Fork, Fork + V(18 * S, 37, 56), 25, Hide);
            Tine(M, Fork, Fork + V(0, 26, 11), Fork + V(0, 87, 4), 14, Hide);
            M.Oval(Fork + V(S * 17, 26, 28), V(32, 58, 33), Accent.Shade(.78));
            FRandomStream Crown(538 + S);
            for (int J = 0; J < 15; J++)
            {
                double T = 2.4 * J;
                V A = Fork + V(S * Crown.RandRange(8, 46), (J % 3 ? 9 : 59) + 26 * cos(T),
                               (J % 3 ? 42 : 14) + 19 * sin(T));
                M.Oval(A, V(24, 31, 18) * Crown.FRandRange(.72, 1.26), Accent.Shade(.57 + .15 * (J % 6)));
                if (J % 4 == 1)
                    Tine(M, A, A + V(S * 19, -19, -12), A + V(S * 24, -27, -57), 7, Accent);
            }
        }
    }
    V Mask(0, -57, 164);
    M.Loft({{Mask - Right * 27 - Up * 8, 22, 19},
            {Mask - Right * 12, 29, 29},
            {Mask + Right * 11, 36, 38},
            {Mask + Right * 38, 33, 27}},
           Dark, 16, true);
    for (int S : {-1, 1})
    {
        V Eye = Mask + V(S * 25, -15, 8);
        M.Oval(Eye, V(8, 15, 6), Rune, 11, true, .32);
        M.Stem(Eye + V(S * 2, -16, -2), Eye + V(S * 7, 21, 21), 5, 12, Hide);
        Tine(M, Eye + Up * 4, Eye + V(S * 7, 28, 26), Eye + V(S * 8, 18, 64), 11, Edge);
        Tine(M, Mask + V(S * 16, -18, -21), Mask + V(S * 19, -39, -13), Mask + V(S * 20, -42, 4), 7, Ivory);
        for (int J = 0; J < 4; J++)
        {
            V A = Mask + V(S * (10 + 5 * J), 5 + J * 4, -5);
            Tine(M, A, A + V(0, -11, -27), A + V(-S * 9, -14, -51 + 4 * J), 10, Hide);
        }
    }
    if (Royal)
    {
        M.Stem(Mask + Up * 23, Mask + Up * 31, 35, 37, Ochre);
        for (int I = 0; I < 9; I++)
        {
            const double T = I * 2 * UE_DOUBLE_PI / 9;
            V B = Mask + V(cos(T) * 31, sin(T) * 31, 29);
            M.Stem(B, B + V(cos(T) * 8, sin(T) * 8, 22 + 13 * (I % 2)), 10, 0, Ochre);
        }
    }
}
void Maw(Mesh &M, Finish Hide, Finish Edge, bool Shroom, bool Royal)
{
    for (int S : {-1, 1})
        for (int J = -1; J <= 1; J++)
        {
            V Base(0, 10, 81), Knee(S * 51, J * 73 + 11, 78), Foot(S * 67, J * 106 + 18, 4);
            M.Stem(Base, Knee, 23, 17, Hide);
            M.Stem(Knee, Foot, 18, 8, Hide);
            Tine(M, Knee, Knee + V(S * 10, 7, 14), Knee + V(S * 17, 6, 36), 11, Edge);
            Tine(M, Foot, Foot + V(2 * S, -14, 4), Foot - Right * 28 - Up * 4, 9, Horn);
        }
    M.Loft({{{0, 7, 38}, 22, 24}, {{0, 19, 73}, 45, 42}, {{0, 12, 99}, 33, 31}, {{0, -18, 146}, 51, 42}},
           Hide, 16, false, .07);
    V H(0, -37, 143);
    M.Oval(H, V(54, 61, 57), Hide);
    M.Oval(H - Right * 27, V(53, 46, 41), Finish(0x361528));
    for (int S : {-1, 1})
    {
        V Eye = H + V(43 * S, -30, 28);
        M.Oval(Eye, V(8, 18, 9), Ember, 11, true, .26);
        Tine(M, Eye - Right * 15, Eye + V(S * 4, 7, 18), Eye + V(12 * S, 48, 34), 12, Edge);
        for (int J = 0; J < 5; J++)
        {
            V A = H + V(S * 42, -68 + J * 13, 23 - J);
            Tine(M, A, A + V(S * 13, -6, -5), A + V(S * 8, -12, -28 + J * 2), 6, Ivory);
            M.Stem(A - Up * 46, A + V(S * 8, -7, -25), 5, 0, Ivory);
        }
        for (int J = -1; J <= 1; J++)
        {
            V A(26 * S, 32, 81 + J * 22), B(S * 64, 99 + J * 13, 123 + J * 17);
            Tine(M, A, B, B + V(S * 16, -47, 75 + J * 8), 20, Hide);
            Tine(M, B, B + V(0, 28, -5), B + V(0, 39, 48), 10, Edge);
        }
    }
    if (Shroom)
    {
        M.Oval(H + V(0, 17, 45), V(83, 94, 14), Finish(0x55f4db, .87, 0, 1.25));
        M.Loft(
            {{{0, -20, 187}, 87, 98}, {{0, -18, 204}, 82, 91}, {{0, -8, 235}, 43, 53}, {{0, 3, 241}, 5, 8}},
            Edge, 19);
        for (int I = 1; I <= 22; I++)
        {
            double T = I * 2.4, U = .18 + .03 * I;
            M.Oval(V(85 * cos(T) * U, -12 + 97 * sin(T) * U, 243 - 46 * U * U), V(9, 10, 6), Ivory);
        }
    }
    else if (Royal)
        for (int I = -3; I <= 3; I++)
        {
            V A(0, -34 + I * 16, 174);
            Tine(M, A, A + V(0, 14, 44), A + V(0, 11, 86 - 9 * abs(I)), 17, Edge);
        }
}
// Two shuttles and their winding paths frame a single continuous filament.
void Orbital(Mesh &M, int Zone, bool Final)
{
    const Finish Brass(0xe8a649, .53, .53), Ink(0x22263b), IvoryInlay(0xfde1a2, .6, .32);
    const Finish Thread(Final ? 0xffcb4d : 0x8efdef, .57, .17, 1.92);
    const Finish Iris(Final ? 0x91fbff : 0xff8327, .48, .0, 2.36);
    const Finish Mantle(Zone % 2 ? 0x345f70 : 0x44345c);
    const V C(0, 2, 134);
    for (int K = 0; K < 3; K++)
    {
        const double Spin = (K - 1) * .84;
        const double R = 76 + 12 * K;
        V U(cos(Spin) * .39, 1, sin(Spin)), W = V(0, -sin(Spin), 1);
        U.Normalize();
        W.Normalize();
        auto Orbit = [&](double T) {
            return C + (U * cos(T) + W * sin(T)) * R + V(23 * sin(T * 2 + K), 0, 0);
        };
        for (int I = 0; I < 72; I++)
        {
            const double T = I * UE_DOUBLE_PI / 36;
            V B = Orbit(T);
            M.Stem(B, Orbit(T + UE_DOUBLE_PI / 36), K == 1 ? 5 : 1.8, K == 1 ? 5 : 1.8,
                   K == 1 ? Brass : Thread, 8);
            if (K == 1 && I % 9 == 0)
            {
                V N = (B - C).GetSafeNormal();
                M.Oval(B, V(10, 10, 10), IvoryInlay);
                M.Stem(B + N * 4, B + N * (I % 18 ? 36 : 45), 12, 0, Brass, 8);
            }
        }
    }
    M.Oval(C, V(55, 66, 70), Ink, 24);
    for (int S : {-1, 1})
    {
        for (int J = 0; J < 6; J++)
        {
            V A = C + V(-14, -47 + J * 18, S * (38 - 4 * abs(J - 3)));
            V B = A + V(-18, 13, S * 31), D = B + V(17, 53, S * (21 - J * 4));
            Tine(M, A, B, D, 19, J % 2 ? Mantle : Brass);
        }
        V Wing = C + V(0, 53, S * 28);
        for (int J = 0; J < 4; J++)
        {
            V Tip = C + V(-14, 167 - 15 * J, S * (113 - 23 * J));
            Tine(M, Wing, C + V(-36, 117 - 6 * J, S * (14 + 17 * J)), Tip, 14, J % 2 ? Mantle : Brass);
        }
        if (Final)
        {
            V A = C + V(S * 55, 31, 23), B = A + V(24 * S, -19, -54), D = B + V(S * 9, -48, -25);
            M.Stem(A, B, 14, 10, Brass);
            M.Stem(B, D, 23, 12, Mantle);
            M.Oval(B, V(24, 23, 23), Brass);
            M.Oval(B + V(S * 21, 0, 0), V(6, 12, 13), Iris);
            for (int I = -1; I <= 1; I++)
            {
                V P = D + V(S * 7, I * 12, 0);
                Tine(M, P, P + V(S * 7, -18, -16), P + V(0, -39, -5), 9, IvoryInlay);
            }
        }
    }
    V Eye = C + V(-46, -28, 4);
    M.Oval(Eye, V(21, 44, 32), Brass);
    M.Oval(Eye + Front * 6, V(23, 39, 25), Ink);
    M.Oval(Eye + Front * 14, V(21, 35, 19), Iris);
    M.Oval(Eye + Front * 32 - Right * 12, V(7, 6, 17), Chitin);
    M.Oval(Eye + Front * 37 - Right * 6 + Up * 9, V(3, 5, 5), IvoryInlay);
    M.Stem(C - Up * 114, C + Up * 117, 2.7, 2.7, Thread, 9);
    for (int S : {-1, 1})
    {
        V A = C + S * Up * 91;
        M.Stem(A, A + S * Up * 37, 14, 0, Brass);
        M.Oval(A, V(16, 16, 13), Thread);
    }
}
}
void ContactPoints(Mesh &M, const FString &Name, bool Boss)
{
    if (Name.EndsWith(TEXT("Wasp")))
    {
        M.GroundShade(-21, -13, 122, 173, .53);
        return;
    }
    M.GroundShade(0, 6, 111, 157, .76);
    if (Boss || Name.EndsWith(TEXT("Beetle")) || Name.EndsWith(TEXT("Mantis")))
    {
        const bool Upright = Name.EndsWith(TEXT("Mantis"));
        for (int S : {-1, 1})
            for (int I = Upright ? 0 : -1; I <= 1; I++)
                M.GroundShade(S * 81, 19 + I * 107 + S * 8 - (Upright && I == 0 ? 68 : 0), 32, 37, .85);
    }
    else
    {
        for (int S : {-1, 1})
            for (int I : {-1, 1})
                M.GroundShade(S * 24, I * 51, 41, 40, .89);
    }
}

void Creature(Mesh &M, const FString &Name, bool Boss, const FString &Family, int Zone, uint32 Hue)
{
    auto Is = [&](const TCHAR *S) { return Name.EndsWith(S); };
    const Finish Accent(Name.StartsWith(TEXT("Grass "))    ? 0x97d539
                        : Name.StartsWith(TEXT("Flower ")) ? 0xe376b5
                        : Name.StartsWith(TEXT("Sunny "))  ? 0xffd646
                        : Name.StartsWith(TEXT("Field "))  ? 0xf3a836
                                                           : 0x67d1ac);
    auto Kind = [&](const TCHAR *K) { return Family == K; };
    auto Has = [&](const TCHAR *K) { return Name.Contains(K); };
    Finish Dye(Hue);
    if (Zone >= 31)
        Dye = Finish(Zone % 2 ? 0x755ab9 : 0x377e92);
    const Finish Frost(0x428497), Ash(0x573946), Vine(0x4c6a3a), Bark(0x573730);
    const bool Ice = Zone == 6 || Zone == 7 || Kind(TEXT("Crystalline")) || Kind(TEXT("Mirrored"));
    if (Has(TEXT("Origin")) || Has(TEXT("Spindle")) || Has(TEXT("Architect")) || Has(TEXT("Engine")) ||
        Has(TEXT("Weaver")) || Has(TEXT("Shuttle")) || Has(TEXT("Pole Star")) || Kind(TEXT("Automaton")))
        Orbital(M, Zone, Name == TEXT("The Origin"));
    else if (Is(TEXT("Field Guardian")) || Is(TEXT("Beetle")))
        Beetle(M, Boss, Accent);
    else if (Is(TEXT("Wasp")))
        Wasp(M, Accent);
    else if (Is(TEXT("Mantis")))
        Mantis(M, Accent);
    else if (Is(TEXT("Grub")) || Is(TEXT("Sprout")) || Is(TEXT("Toad")))
        Crawler(M, false, Is(TEXT("Sprout")), Is(TEXT("Toad")));
    else if (Has(TEXT("Spider")) || Has(TEXT("Widow")) || Has(TEXT("Arachne")))
        Widow(M, Finish(0x4a2248), Boss);
    else if (Has(TEXT("Sporeling")))
        Maw(M, Finish(0x563e73), Finish(0xb73b61), true, Boss);
    else if (Has(TEXT("Drake")) || Has(TEXT("Wyrm")) || Has(TEXT("Dragon")) || Kind(TEXT("Avian")))
        Stalker(M, Ice ? Frost : Finish(0x34675b), true, Boss);
    else if (Has(TEXT("Treant")) || Kind(TEXT("Plant")) || Has(TEXT("Thorn")))
        Warden(M, Bark, Vine, true, false, false);
    else if (Kind(TEXT("Insect")))
        Beetle(M, Boss, Accent);
    else if (Kind(TEXT("Serpent")) || Kind(TEXT("Aquatic")))
        Crawler(M, true, false, false);
    else if (Kind(TEXT("Abyssal")) || Kind(TEXT("Devouring")) || Kind(TEXT("Molten")) ||
             Has(TEXT("Horror")) || Has(TEXT("Render")) || Has(TEXT("Maw")))
        Maw(M, Zone == 1 && !Name.StartsWith(TEXT("Boss ")) ? Vine : Ash, Zone == 1 ? Finish(0xd48932) : Dye,
            false, Boss);
    else if (Kind(TEXT("Elemental")) || Kind(TEXT("Spectral")) || Kind(TEXT("Resonant")) ||
             Kind(TEXT("Horror")))
        Warden(M, Ice ? Frost : Finish(0x353151), Dye, false, Boss, true);
    else if ((Kind(TEXT("Quadruped")) || Kind(TEXT("Fractured")) || Kind(TEXT("Fossilized"))) &&
             !(Zone >= 31 && Boss))
        Stalker(M, Zone == 2 ? Finish(0x485377) : Dye, false, Boss);
    else if (Zone >= 31 && Boss && Zone % 4 == 0)
        Widow(M, Dye, true);
    else if (Zone >= 31 && Boss && Zone % 4 == 2)
        Warden(M, Finish(0x383955), Dye, false, true, true);
    else
        Warden(M,
               Ice                    ? Frost
               : Kind(TEXT("Titan"))  ? Ash
               : Kind(TEXT("Undead")) ? Scale
                                      : Finish(0x465653),
               Zone <= 2 ? Ochre : Dye, Kind(TEXT("Primordial")), Boss || Kind(TEXT("Regal")), false);
}
}

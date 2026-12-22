#include "MeadowMesh.h"

namespace Meadow
{
namespace
{
const Finish Steel(0xbed8e7, .27, .64, .25), Pewter(0x577595, .36, .54, .21), Iron(0x202f4a, .42, .49, .22),
    Trim(0xffad35, .28, .63, .38), Scarlet(0xd71d25, .7, 0, .31), Garnet(0x7e1327), Shadow(0x131324),
    Light(0xffd370, .3, .15, 3.2);
const V Towards(-1, 0, 0);
}

void Knight(Mesh &Body, Mesh &Sword, Mesh &Scarf)
{
    // Broad stance, greaves over leather boots, scale skirt and belt.
    for (int S : {-1, 1})
    {
        V Boot(S * 11, S * 24, 11);
        Body.Oval(Boot + V(0, 5, 0), V(16, 23, 13), Iron, 12, true);
        Body.Oval(Boot + V(0, 14, 3), V(16, 15, 11), Pewter, 12, true);
        Body.Stem(Boot, Boot + V(0, -S * 8, 35), 12, 16, Pewter, 10);
        Body.Stem(Boot + V(0, -S * 6, 26), Boot + V(0, -S * 7, 30), 17, 17, Trim, 10);
        Body.Oval(Boot + V(0, 1 - S * 5, 24), V(16, 16, 14), Steel, 12, true);
        Body.Stem(Boot + V(0, -S * 7, 29), V(S * 13, S * 11, 62), 13, 15, Iron);
    }
    Body.Stem(V(0, 0, 46), V(0, 0, 84), 38, 26, Iron, 12);
    Body.Stem(V(0, 0, 51), V(0, 0, 68), 39, 32, Pewter, 12);
    Body.Stem(V(0, 0, 49), V(0, 0, 52), 40, 39, Trim, 12);
    Body.Oval(V(0, 1, 88), V(34, 35, 35), Steel, 18, true);
    Body.Stem(V(0, 1, 64), V(0, 1, 76), 36, 35, 0x5a2b1c, 13);
    Body.Block(V(-30, 17, 70), V(5, 10, 8), Trim, FRotator(0, -28, 0));
    Body.Oval(V(-36, 19, 71), V(3, 6, 5), Garnet, 9);
    Body.Stem(V(18, 10, 102), V(19, 47, 77), 16, 12, Pewter);
    Body.Oval(V(13, 40, 80), V(15, 16, 16), Iron, 10, true);
    Body.Stem(V(-24, -2, 102), V(-32, 17, 75), 16, 13, Iron, 9);
    Body.Stem(V(-32, 17, 75), V(-32, 45, 90), 14, 11, Steel, 10);
    Body.Oval(V(-32, 18, 76), V(16, 14, 14), Pewter, 11, true);
    Body.Oval(V(-32, -4, 101), V(22, 26, 20), Pewter, 14, true);
    Body.Oval(V(-32, -4, 105), V(23, 26, 19), Trim, 14, true);
    Body.Oval(V(-32, -4, 109), V(22, 25, 18), Steel, 14, true);
    Body.Oval(V(-51, -4, 111), V(5, 7, 7), Trim, 8);
    Body.Oval(V(-33, 45, 90), V(14, 14, 15), Iron, 12, true);
    Body.Stem(V(0, 0, 113), V(0, 0, 135), 42, 34, Garnet, 15);
    Body.Oval(V(0, -3, 122), V(43, 46, 16), Scarlet, 15, true);

    // Helm, brass cheek hinges and a dark inset visor.
    Body.Oval(V(0, 4, 158), V(44, 48, 42), Pewter, 22, true);
    Body.Oval(V(0, 5, 166), V(45, 48, 37), Steel, 24, true);
    Body.Oval(V(-14, 30, 156), V(36, 31, 22), Shadow, 20, true);
    Body.Oval(V(-11, 19, 173), V(40, 44, 8), Trim, 21, true);
    Body.Oval(V(-10, 18, 177), V(41, 44, 8), Steel, 21, true);
    Body.Oval(V(-41, -2, 155), V(9, 14, 16), Iron, 14, true);
    Body.Oval(V(-47, -2, 155), V(7, 11, 12), Trim, 13, true);
    Body.Oval(V(-53, -2, 155), V(4, 6, 6), Steel, 12, true);
    Body.Oval(V(-47, 29, 157), V(5, 3.1, 8), Light, 10, true);
    Body.Oval(V(-35, 52, 157), V(4, 3, 7), Light, 10, true);
    Body.Oval(V(-15, 29, 139), V(35, 32, 12), Steel, 16, true);
    for (int I = 0; I < 4; I++)
        Body.Oval(V(-50 + I * 2.6, 31 + I * 6, 139), V(2, 1.5, 6), Iron, 7);
    Body.Stem(V(0, -4, 194), V(0, -4, 210), 14, 10, Trim, 12);
    Body.Oval(V(0, -24, 215), V(12, 28, 14), Scarlet, 12, true, -.27);
    Body.Oval(V(0, -55, 208), V(10, 30, 11), Scarlet, 11, true, .46);
    Body.Stem(V(0, -68, 203), V(-2, -89, 178), 10, 0, Garnet);

    // Mantle is anchored to the collar and animated independently.
    for (int I = 0; I < 7; I++)
    {
        auto Fold = [](int A, double T) {
            return V((A - 3.5) * (8 + T * 3) + sin(A * 2.4) * 6, -T * (91 + sin(A * 1.4) * 12) - (A - 3) * 2,
                     -T * (94 - 5 * A) + T * T * 4);
        };
        for (int J = 0; J < 5; J++)
        {
            Body.Quad(Fold(I, J * .2) + V(7, -22, 124), Fold(I + 1, J * .2) + V(7, -22, 124),
                      Fold(I + 1, J * .2 + .2) + V(7, -22, 124), Fold(I, J * .2 + .2) + V(7, -22, 124),
                      I % 2 ? Garnet : Scarlet.Shade(.68), Towards);
        }
    }
    auto Ribbon = [](double T) { return V(-8 * sin(T * 7), -130 * T, 13 * T + 12 * sin(T * 7)); };
    for (int I = 0; I < 16; I++)
    {
        V A = Ribbon(I / 16.), B = Ribbon((I + 1) / 16.), H(0, 0, 20 - I * .53);
        Scarf.Quad(A, B, B + H, A + H, Scarlet, Towards);
    }

    // Longsword modeled about the grip. A raised ridge catches the key light.
    Sword.Stem(V(0, 0, -23), V(0, 0, 23), 5, 5, Iron);
    Sword.Oval(V(0, 0, -23), V(8, 8, 8), Trim, 9);
    Sword.Stem(V(0, -26, 26), V(0, 26, 26), 4, 4, Trim);
    for (int S : {-1, 1})
    {
        Sword.Stem(V(0, 19 * S, 26), V(0, 31 * S, 33), 6, 2, Trim, 6);
        const V A(0, 12 * S, 29), B(0, 9 * S, 117), Tip(0, 0, 144);
        Sword.Quad(V(-6, 0, 26), A, B, Tip, S > 0 ? Steel : Finish(0xecfcff, .18, .45, .86), Towards);
        Sword.Quad(V(6, 0, 26), A, B, Tip, Steel, -Towards);
    }
    Sword.Oval(V(0, 0, 26), V(9, 12, 13), Trim, 8);
    Sword.Oval(V(-7, 0, 26), V(4, 6, 7), 0x18aebf, 7);
}

namespace
{
void Beetle(Mesh &M, bool Royal, bool Wasp, bool Mantis)
{
    const Finish Wing(Royal ? 0x592e96 : Wasp ? 0xff9722 : Mantis ? 0x55a939 : 0x009896, .21, .52, .22);
    const Finish Edge(Royal ? 0xffac31 : 0x45f4c1, .31, .36, .59);
    const Finish Eye(0xff680c, .4, 0, 3);
    for (int S : {1, -1})
    {
        for (int I = -1; I <= 1; I++)
        {
            V Hip(S * 24, 15 + I * 24, 40), Knee(S * 48, 18 + I * 52, 47), Foot(S * 63, 20 + I * 74, 1);
            M.Stem(Hip, Knee, 9, 7, Iron);
            M.Stem(Knee, Foot, 9, 2, Shadow);
            M.Oval(Knee, V(11, 13, 10), Wing, 11, true);
            M.Stem(Knee, Knee * .8 + Foot * .2, 10, 9, Edge);
        }
    }
    M.Oval(V(0, 23, 61), V(56, 75, 50), Iron, 18, true);
    M.Oval(V(0, 31, 75), V(60, 72, 54), Wing, 24, true, -.17);
    M.Oval(V(0, 34, 59), V(62, 73, 19), Edge, 20, true, -.13);
    M.Oval(V(0, 33, 67), V(63, 74, 25), Wing, 20, true, -.15);
    for (int I = 0; I < 3; I++)
    {
        V P(-58 + I * 5, 33 + I * 20, 84 - I * 3);
        M.Oval(P, V(4, 7, 11 - I), Edge, 8, false, .27);
    }
    M.Oval(V(0, -23, 84), V(59, 33, 46), Trim, 18, true, -.25);
    M.Oval(V(0, -30, 82), V(58, 35, 47), Royal ? Wing : Iron, 18, true, -.25);
    M.Oval(V(0, -59, 54), V(43, 42, 37), Shadow, 17, true);
    M.Oval(V(0, -58, 79), V(48, 47, 23), Wing, 18, true, .25);
    M.Oval(V(-38, -79, 57), V(13, 17, 14), Iron, 14, true);
    M.Oval(V(-43, -82, 57), V(11, 11, 9), Eye, 14, true, -.26);
    M.Oval(V(-52, -85, 60), V(3, 4, 4), Light, 10, true);
    for (int S : {-1, 1})
    {
        V Jaw(S * 19, -79, 35), Hook(S * 25, -119, 31);
        M.Stem(Jaw, Hook, 12, 8, Iron);
        M.Stem(Hook, Hook + V(-S * 13, -12, 24), 8, 0, Trim);
        if (Wasp)
            M.Oval(V(S * 20, 63, 147), V(8, 70, 27), Finish(0xade4ff, .26, .5, .56), 13, true, .52);
        if (Mantis)
        {
            V Claw(S * 42, -99, 91);
            M.Stem(Jaw, Claw, 6, 10, Wing);
            M.Stem(Claw, Claw + V(0, -49, -43), 12, 0, Edge);
        }
    }
    V Horn(0, -79, 89), Point(0, -124, 114);
    M.Stem(Horn, Point, 19, 13, Wing, 11);
    M.Stem(Point, Point + V(0, -15, 40), 13, 1, Edge, 9);
    M.Stem(Point, Point + V(0, -28, 17), 10, 1, Edge);
    if (!Royal)
        return;

    for (int S : {-1, 1})
    {
        V A(S * 27, -21, 106), B(S * 46, -6, 161), C(S * 50, 35, 195);
        M.Stem(A, B, 14, 9, Trim);
        M.Stem(B, C, 9, 6, Trim);
        M.Stem(C, C + V(S * 4, 4, 39), 6, 0, Trim);
        M.Stem(B, B + V(S * 3, -23, 47), 8, 0, Trim);
        M.Stem(C, C + V(0, 39, 19), 6, 0, Trim);
        for (int I = 0; I < 4; I++)
        {
            V Spike(S * 35, 24 + 19 * I, 111 - 6 * I);
            M.Stem(Spike, Spike + V(12 * S, 33, 50 - I * 3), 13, 0, Trim, 6);
        }
    }
    M.Oval(V(-58, -27, 90), V(8, 17, 21), Trim, 8);
    M.Oval(V(-64, -27, 90), V(7, 12, 16), Finish(0x1afdda, .16, .3, 1.3), 6);
    M.Stem(V(0, -55, 96), V(0, -55, 120), 24, 29, Trim, 12);
    for (int I = 0; I < 7; I++)
    {
        V P(24 * cos(I * .898), -55 + 24 * sin(I * .898), 120);
        M.Stem(P, P + V(0, 0, (I % 2) ? 19 : 29), 10, 1, Trim, 5);
    }
}
}

void Creature(Mesh &M, const FString &Name, bool Boss)
{
    auto Is = [&](const TCHAR *Type) { return Name.EndsWith(Type); };
    if (Boss || Is(TEXT("Beetle")) || Is(TEXT("Wasp")) || Is(TEXT("Mantis")))
    {
        Beetle(M, Boss, Is(TEXT("Wasp")), Is(TEXT("Mantis")));
        return;
    }
    const bool Bunny = Is(TEXT("Hare")) || Is(TEXT("Rabbit"));
    const bool Boar = Is(TEXT("Boar")), Plant = Is(TEXT("Sprout"));
    const bool Snake = Is(TEXT("Serpent")), Grub = Is(TEXT("Grub"));
    const Finish Hide(Bunny ? 0xe5b798 : Boar ? 0x833c2e : Snake ? 0x477083 : Grub ? 0xb584e3 : 0x7baf36);
    const Finish Cream(0xffe398);
    if (Snake || Grub)
    {
        for (int I = 0; I < 8; ++I)
            M.Oval(V(0, 69 - I * 17, 22 + (Snake ? 1.43 : .72) * I * I), V(34, 32, 28),
                   I % 2 ? Hide : Hide.Shade(.71), 13, true);
    }
    else
    {
        M.Oval(V(0, 21, 59), V(47, 57, 52), Hide, 18, true);
        for (int S : {-1, 1})
            for (int J : {-1, 1})
            {
                M.Oval(V(S * 27, J * 36, 23), V(18, 22, 27), Hide.Shade(.7), 12, true);
                M.Oval(V(S * 27, J * 36 - 6, 11), V(17, 25, 12), Boar ? Iron : Cream, 12, true);
            }
        if (Bunny)
            M.Oval(V(0, 77, 66), V(22, 22, 23), Cream, 13, true);
    }
    V Head(0, -43, Snake ? 111 : Grub ? 63 : 80);
    M.Oval(Head, V(46, 46, 42), Hide, 18, true);
    M.Oval(Head + V(0, -24, -18), V(37, 34, 21), Cream, 16, true);
    for (int S : {-1, 1})
    {
        V Eye = Head + V(35 * S, -27, 7);
        M.Oval(Eye, V(11, 12, 14), Shadow, 12, true);
        M.Oval(Eye + V(8 * S, -6, 5), V(3, 4, 4), Light, 8);
        if (Bunny || Boar || Plant)
        {
            V Ear = Head + V(S * 17, 18 + S * 12, Boar ? 34 : 61);
            double Tilt = S * .36 - .37;
            M.Oval(Ear, V(12, 18, Boar ? 25 : 44), Plant ? Finish(0x408a24) : Hide, 13, true, Tilt);
            M.Oval(Ear + V(-9, 0, 0), V(5, 10, Boar ? 17 : 33), Plant ? Finish(0xc3e337) : Finish(0xcc695a),
                   12, true, Tilt);
        }
        if (Boar || Snake)
            M.Stem(Head + V(S * 24, -43, -20), Head + V(S * 31, -70, 2), 9, 0, Cream);
    }
    if (Boar || Bunny)
        M.Oval(Head + V(0, -54, -10), Boar ? V(26, 16, 19) : V(10, 7, 7), Boar ? Finish(0xd97557) : Iron, 12,
               true);
}
}

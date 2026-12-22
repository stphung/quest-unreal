#include "MeadowMesh.h"

namespace Meadow
{
namespace
{
const Finish Ink(0x191b23), Wool(0x3f5268, .94), Leather(0x81452a, .57), Rawhide(0xa87545, .7),
    Coat(0x294962, .95), Wine(0xbf202a, .93), Under(0x421720), Steel(0x658aac, .55, .52),
    BlueSteel(0x26436c, .56, .47), Silver(0xc5dce9, .38, .63, .07), Bronze(0xd49843, .46, .55),
    Gilt(0xe7a73e, .42, .55, .14);
const V Up(0, 0, 1), Front(-1, 0, 0), Forward(0, 1, 0);

Finish Binding(const Piece &Slot)
{
    if (Slot.Rarity == TEXT("Common"))
        return Silver;
    if (Slot.Rarity == TEXT("Magic"))
        return Finish(0x3b8cff, .38, .45, .24);
    if (Slot.Rarity == TEXT("Rare"))
        return Gilt;
    if (Slot.Rarity == TEXT("Epic"))
        return Finish(0xed56e6, .38, .45, .24);
    if (Slot.Rarity == TEXT("Legendary"))
        return Finish(0xff6551, .38, .45, .24);
    return Gilt;
}

// Riveted bands are separate rings that follow the taper of the limb.
void Band(Mesh &M, V A, V B, double T, double R, double Half, Finish Paint)
{
    V Mid = FMath::Lerp(A, B, T), D = (B - A).GetSafeNormal() * Half;
    M.Stem(Mid - D, Mid + D, R, R, Paint, 14);
}
void Leg(Mesh &BootMesh, Mesh &M, int S, const Piece &Boots)
{
    V Knee(17 * S, S == 1 ? 36 : -14, 62), Ankle(21 * S, S == 1 ? 28 : -34, 13);
    const bool Plated = Boots.Is(TEXT("Greaves")) || Boots.Is(TEXT("Sabatons"));
    const Finish Boot = Plated ? BlueSteel : Boots.Worn() ? Leather : Ink;
    const Finish Edge = Binding(Boots);
    V B = Ankle - Up * 13;
    BootMesh.Loft({{B + Forward * 11, 14, 26},
                   {B + V(0, 11, 4), 14, 27},
                   {B + V(0, 10, 10), 13, 26},
                   {Ankle + Forward * 5, 13, 21},
                   {Ankle + Up * 10, 13, 13}},
                  Boot);
    BootMesh.Loft({{B + Forward * 11, 14, 27}, {B + V(0, 11, 3), 14, 27}}, Ink);

    M.Oval(Knee, V(16, 17, 17), Coat, 12);

    M.Stem(Ankle, FMath::Lerp(Ankle, Knee, .72), 13, 17, Boot, 12);
    for (int I = 0; I < 4; I++)
        Band(M, Ankle, Knee, .14 + I * .105, 14 + I * .6, 1.9, Boots.Worn() ? Boot.Shade(1.2) : Leather);
    Band(M, Ankle, Knee, .65, 18, 4, Boots.Worn() ? Edge : Rawhide.Shade(.53));
    if (!Boots.Worn())
        return;
    for (int I = 0; I < 3; I++)
    {
        V P = B + V(0, 23 - I * 7, 8 + I * 3);
        BootMesh.Loft({{P, 11, 11}, {P + Up * 6, 10, 9}}, Plated ? Steel : Leather, 10);
    }
    V Toe = Ankle + V(-10, 3, 6), Top = Knee + V(-11, 4, 5);
    M.Stem(Toe, Top, 5, 9, Plated ? Steel : Boot.Shade(1.6), 6);
    M.Stem(Toe + Front * 6, Top + Front * 9, 1, 1.6, Edge);
    M.Oval(Knee + V(-6, 4, 0), V(14, 15, 16), Plated ? Steel : BlueSteel, 9);
    M.Oval(Knee + Front * 20, V(2, 4, 4), Edge, 7);
}

void Head(Mesh &M, const Piece &Helmet)
{
    const bool Metal = Helmet.Is(TEXT("Helm"));
    const bool Mail = Helmet.Is(TEXT("Coif"));
    const bool Crown = Helmet.Is(TEXT("Crown"));
    const Finish Hood = Metal ? Steel : Mail ? BlueSteel : Helmet.Is(TEXT("Cap")) ? Leather : Coat;
    const Finish Edge = Binding(Helmet);
    M.Loft({{{0, 8, 192}, 19, 20},
            {{0, 5, 204}, 21, 20},
            {{0, 1, 219}, 22, 20},
            {{0, 2, 231}, 21, 20},
            {{0, 4, 238}, 13, 16},
            {{0, 4, 240}, 4, 5}},
           Hood, 18);
    if (Metal)
        M.Loft({{{0, 21, 207}, 15, 19}, {{0, 20, 218}, 17, 21}, {{0, 19, 222}, 15, 19}}, Ink);
    if (Metal)
        M.Loft(
            {{{0, 14, 193}, 16, 19}, {{0, 22, 199}, 17, 19}, {{0, 23, 207}, 17, 19}, {{0, 24, 209}, 16, 18}},
            Metal ? BlueSteel : Under);
    for (int S : {-1, 1})
    {
        V Ear(S * 18, 19, 218), Temple(S * 19, 24, 222), Cheek(S * 17, 24, 209), Nose(0, 46, 210);
        M.Tri(Ear + V(0, -5, 6), Temple, V(S * 16, 19, 194), Hood, V(S, 0, 0));
        if (Metal)
        {
            M.Quad(Cheek + Up * 3, Nose + Up * 2, V(0, 39, 193), V(15 * S, 20, 198), Steel, V(S, 1, 0));
            M.Stem(Cheek + Up * 3, Nose + Up * 2, 1.4, 1, Edge);
            for (int J = 0; J < 3; J++)
            {
                V A(S * (16 - J * 3.1), 27 + J * 4, 209);
                M.Stem(A, A + V(0, -3, -9 + J), 1.05, .8, Ink, 6);
            }
            M.Oval(V(S * 20, 13, 218), V(3, 5, 5), Edge, 10);
        }
    }
    if (!Metal && !Mail)
    {
        M.Loft({{{0, 10, 220}, 22, 31},
                {{0, 8, 228}, 22, 31},
                {{0, 4, 237}, 18, 26},
                {{0, -2, 243}, 12, 17},
                {{0, -8, 246}, 3, 5}},
               Hood, 18, false, .044);
        M.Loft({{{0, 12, 219}, 22, 30}, {{0, 12, 222}, 23, 31}}, Hood.Shade(1.54));
        for (int S : {-1, 1})
        {
            M.HornCurve(V(S * 20, 17, 221), V(S * 27, 3, 225), V(S * 15, -15, 240), 3.8, Hood.Shade(1.6));
            M.HornCurve(V(S * 17, 18, 198), V(S * 21, -8, 209), V(S * 11, -19, 231), 5, Hood.Shade(.65));
        }
    }
    else
    {
        M.Loft({{{0, 16, 219}, 19, 26},
                {{0, 14, 223}, 19, 26},
                {{0, 11, 236}, 15, 18},
                {{0, 10, 241}, 8, 10},
                {{0, 10, 243}, 2, 2}},
               Steel, 16);
        M.Loft({{{0, 16, 218}, 20, 27}, {{0, 16, 221}, 20, 27}}, Edge);
        M.Stem(V(0, -10, 224), V(0, 9, 245), 2, 3, Edge);
        M.Stem(V(0, 9, 245), V(0, 43, 218), 3, 1, Edge);
        if (Mail)
            for (int I = 0; I < 6; I++)
                M.Stem(V(-18, 2, 198 + I * 3), V(-17, 22, 198 + I * 3), 1.2, 1, Steel);
        if (Metal)
        {
            M.Stem(V(0, 10, 241), V(0, 1, 252), 5, 4, Bronze);
            for (int I = -3; I <= 3; I++)
            {
                V A(0, 1, 249);
                for (int J = 1; J <= 15; J++)
                {
                    double T = J / 15.;
                    V P(I * 2 * sin(2 * T), 1 - (59 + I * 3) * T, 249 + 19 * sin(T * 4) - I * T * 2.7);
                    M.Stem(A, P, 7.2 * (1.08 - T), 7 * (1 - T), I % 3 ? Wine : Under);
                    A = P;
                }
            }
        }
    }
    if (Crown)
    {
        M.Loft({{{0, 16, 222}, 22, 26}, {{0, 15, 228}, 22, 26}}, Gilt, 14);
        for (int I = 0; I < 10; I++)
        {
            double T = I * .6283;
            V P(21 * cos(T), 15 + 25 * sin(T), 226);
            M.Stem(P, P + V(2 * cos(T), 4 * sin(T), I % 2 ? 11 : 17), 5, 0, Gilt, 5);
        }
    }
}

void Mantle(Mesh &M)
{
    // A folded wool cape, narrowing at the shoulder, with a frayed, split hem.
    auto Fold = [](double I, double J) {
        double S = I / 24., T = J / 22., A = I * .59 + .72 * sin(T * 5) + S * T;
        double Tail = T * T * (9 * sin(S * 13) + 6 * cos(S * 16) + 9 * sin(S * 23));
        return V(-24 + S * (44 + 10 * T) + sin(A) * (2 + 6 * T) + 6 * T,
                 -1 - 16 * S - T * (35 + 91 * S) - sin(T * 5) * 14 - Tail * .66,
                 T * (-171 + 55 * S) + 14 * sin(T * 6) * S * S - Tail);
    };
    M.Cloth(Fold, 24, 22, Wine);
    for (int J = 0; J < 24; J++)
    {
        V A = Fold(J, 20) + Front, B = Fold(J + 1, 20) + Front;
        M.Quad(A, B, Fold(J + 1, 20.55) + Front, Fold(J, 20.55) + Front, Rawhide, Front);
    }
    for (int K = 0; K < 2; K++)
    {
        V A(-4, 0, 0), B = A + Up * 12;
        for (int I = 1; I <= 30; I++)
        {
            double T = I / 30.;
            V C(-8 + sin(T * 6) * 4, -T * (128 - 22 * K), sin(T * 8) * 12 + T * (12 - 48 * K));
            V D = C + Up * ((1 - T * T) * 13 + 2 * sin(I));
            M.Quad(A, B, D, C, K ? Under : Wine, Front);
            A = C;
            B = D;
        }
    }
}
void Blade(Mesh &M, const Piece &Weapon)
{
    const bool Great = Weapon.Is(TEXT("Greatsword")), Spear = Weapon.Is(TEXT("Spear"));
    const Finish Edge = Weapon.Worn() ? Binding(Weapon) : Leather;
    const double End = Spear ? 143 : Great ? 157 : Weapon.Is(TEXT("Dagger")) ? 72 : Weapon.Worn() ? 128 : 94;
    M.Stem(V(0, 0, Spear ? -94 : Great ? -36 : -22), V(0, 0, 24), 3.5, 3.5, Leather);
    M.Oval(V(0, 0, Spear ? -95 : Great ? -36 : -22), V(5, 5, 7), Edge, 7);
    if (Weapon.Is(TEXT("Axe")) || Weapon.Is(TEXT("Mace")))
    {
        M.Stem(Up * 18, Up * 98, 5, 4, Leather);
        M.Stem(Up * 63, Up * 116, 10, 8, BlueSteel);
        for (int I = 0; I < (Weapon.Is(TEXT("Axe")) ? 1 : 6); I++)
        {
            V N(sin(I * 1.047), cos(I * 1.047), 0), T = N ^ Up;
            double R = Weapon.Is(TEXT("Axe")) ? 34 : 17;
            for (int S : {-1, 1})
            {
                V A = N * 4 + Up * 98 + T * 5 * S, B = N * 5 + Up * 82 + T * 5 * S, C = N * R + Up * 66,
                  D = N * R + Up * 112;
                M.Quad(A, B, C, D, I % 2 ? Steel : BlueSteel, S * T);
                M.Tri(D, C, N * (R + 5) + Up * 91, Silver, S * T);
            }
            M.Stem(Up * 68, Up * 72, 12, 12, Edge);
        }
        return;
    }
    double H = Spear ? 108 : 21, W = Great ? 18 : Weapon.Worn() ? 13 : 9;
    if (Spear)
        M.Stem(Up * 18, Up * H, 3.5, 3, Rawhide);
    for (int S : {-1, 1})
    {
        if (!Spear)
            M.Stem(Up * H, Up * (H - 4) + Forward * (S * (Great ? 33 : 23)), 6, 3, Edge, 7);
        for (int D : {-1, 1})
        {
            V A(3 * D, 0, H), B(0, W * S, H + 4), C(0, W * .63 * S, End - 20), Tip = Up * End, N(D, S, 0);
            M.Quad(A, B, C, Tip, S < 0 ? Silver : BlueSteel, N);
            M.Quad(B, B + Forward * S * 1.6, C + Forward * S * 1.2, C, Silver, N);
        }
    }
    M.Oval(Up * H, V(8, 9, 10), Edge, 7);
    if (Weapon.Worn())
    {
        M.Stem(V(-3, 0, H + 8), V(-1, 0, End - 25), 1.4, .4, Gilt, 4);
        M.Oval(V(-6, 0, H), V(3, 6, 7), Finish(0x30c3d0, .21, .35, 1), 7);
    }
}
} // namespace

Traveler::Traveler(const Outfit &Gear)
{
    const bool Armored = Gear.Armor.Worn(), Gauntlets = Gear.Gloves.Worn();
    const Finish Plate = Gear.Armor.Is(TEXT("Leather Armor")) ? Leather : Steel;
    const Finish Edge = Binding(Gear.Armor);
    Leg(RearBoot, RearShin, -1, Gear.Boots);
    Leg(LeadBoot, LeadShin, 1, Gear.Boots);
    // The split tunic hangs below the belt and follows the line of the legs.
    for (int I = 0; I < 22; I++)
    {
        auto Skirt = [](int Idx, double T) {
            double A = Idx * UE_DOUBLE_PI / 22, L = 42 + 24 * cos(A) * cos(A) + 9 * sin(A * 3);
            return V(cos(A) * (23 + 11 * T), sin(A) * (22 + 21 * T) - T * 11, 136 - L * T);
        };
        if (I == 5 || I == 6)
            continue;
        V A = Skirt(I, 0), B = Skirt(I + 1, 0), N = A + B - Up * 272;
        Legs.Quad(A, B, Skirt(I + 1, .95), Skirt(I, .95),
                  (I >= 9 && I <= 13 ? Wine : Coat).Shade(I % 3 ? .8 : 1.17), N);
        Legs.Quad(Skirt(I, .95), Skirt(I + 1, .95), Skirt(I + 1, 1), Skirt(I, 1), Leather, N);
    }
    for (int I = 0; I < 3; I++)
        Chest.Loft({{{0, 0, 127 + I * 6}, 25, 23}, {{0, 0, 132 + I * 6}, 25, 23}},
                   I == 1 ? Leather : Leather.Shade(.54));
    Chest.Block(V(-17, 18, 136), V(3, 9, 6), Bronze, FRotator(0, -42, 0));
    Chest.Block(V(-20, 20, 136), V(3, 6, 4), Leather, FRotator(0, -42, 0));
    Chest.Block(V(-24, -11, 125), V(6, 9, 11), Leather, FRotator(0, 14, 7));
    Chest.Block(V(-30, -12, 129), V(2, 10, 6), Rawhide.Shade(.59), FRotator(0, 14, 7));
    Chest.Oval(V(-33, -12, 127), V(2, 2, 2), Bronze, 7);
    if (Armored)
    {
        Chest.Loft({{{0, 1, 141}, 25, 21},
                    {{0, 4, 160}, 32, 26},
                    {{0, 9, 176}, 34, 29},
                    {{0, 7, 184}, 33, 24},
                    {{0, 7, 194}, 23, 18}},
                   Plate, 16);
        for (int I = 0; I < 4; I++)
        {
            V P(0, 2, 145 + I * 5);
            Chest.Loft({{P, 29 + I * 1.7, 25 + I * 1.6}, {P + Up * 5, 28 + I * 1.7, 24 + I * 1.6}},
                       I == 0 ? Edge : BlueSteel);
        }
        if (Gear.Armor.Is(TEXT("Scale Mail")) || Gear.Armor.Is(TEXT("Chain Mail")))
            for (int J = 0; J < 4; J++)
                for (int I = 0; I < 7; I++)
                {
                    double A = .23 * (I + .5 * (J % 2));
                    Chest.Oval(V(-34 * cos(A), 9 + 29 * sin(A), 164 + J * 6), V(4, 5, 5),
                               I % 2 ? BlueSteel : Plate, 6);
                }
        for (int S : {-1, 1})
        {
            // The floating plate is tethered to the collar independently of the sleeve.
            Mesh &Pad = S < 0 ? Shoulder : Chest;
            V P(S * 36, -2, 154);
            if (S < 0)
                P -= V(-29, -3, 178);
            Pad.Loft({{P, 21, 26}, {P + Up * 14, 24, 31}, {P + Up * 29, 20, 27}}, BlueSteel);
            Pad.Loft({{P, 23, 28}, {P + Up * 4, 24, 30}}, Edge);
            P += Up * 13;
            Pad.Loft({{P, 28, 36},
                      {P + Up * 11, 28, 37},
                      {P + Up * 28, 23, 32},
                      {P + Up * 36, 14, 21},
                      {P + Up * 39, 4, 7}},
                     Plate);
            Pad.Loft({{P - Up * 2, 28, 37}, {P + Up * 3, 30, 38}, {P + Up * 7, 29, 38}}, Gilt);
            Pad.Loft({{P + Up * 7, 29, 38}, {P + Up * 10, 28, 38}}, BlueSteel.Shade(.5));
            Pad.Loft({{P + Up * 10, 28.8, 38}, {P + Up * 12, 28.6, 37.8}}, Plate.Shade(1.48));
            // A split sun in enamel on a broad single shoulder plate.
            V Badge = P + V(S * 27, 0, 19);
            Pad.Oval(Badge, V(5, 15, 15), Gilt, 10);
            Pad.Oval(Badge + V(S * 3, 0, 0), V(4, 12, 12), Wine, 10);
            for (int T : {-1, 1})
                for (int U : {-1, 1})
                    Pad.Stem(Badge + V(S * 7, T * 7, 0), Badge + V(S * 7, 0, U * 10), 1.8, 1.7, Gilt);
        }
    }
    else
    {
        Chest.Stem(V(-16, 18, 136), V(-26, -9, 186), 4, 6, Leather, 8);
        Chest.Stem(V(-17, 18, 137), V(-17, 25, 181), 4, 4, Leather);
        Shoulder.Loft(
            {{{-2, 3, -18}, 21, 25}, {{-2, 3, -2}, 22, 26}, {{2, 3, 13}, 14, 17}, {{3, 3, 17}, 5, 7}},
            Leather);
        Shoulder.Loft({{{-2, 3, -17}, 22, 26}, {{-2, 3, -11}, 23, 27}}, Rawhide);
        Shoulder.Loft({{{-2, 3, -11}, 23, 27}, {{-2, 3, -9}, 23, 27}}, Leather.Shade(.4));
        for (int I = -1; I <= 1; I++)
            Shoulder.Oval(V(-23 + I * I * 2, 3 + I * 12, -4), V(2, 2, 2), Bronze);
    }
    // Local to GuardForearm, with its grip placed on the pole when fishing.
    V B = V::ZeroVector, F(-8, 21, 34);
    Finish Glove = Gauntlets ? Steel : Rawhide;

    OffHand.Oval(B, V(12, 13, 13), Wool);
    OffHand.Stem(B, F, 13, 8, Gauntlets ? BlueSteel : Leather);
    Band(OffHand, B, F, .28, 14, 3.5, Gauntlets ? Bronze : Rawhide);
    Band(OffHand, B, F, .67, 11, 3, Glove);
    LeftGlove.Oval(V::ZeroVector, V(10, 11, 12), Gauntlets ? BlueSteel : Leather, 10);
    for (int I = 0; I < 4; I++)
    {
        V Finger = V(-5, 6. - I * 3.8, 4.3 + I * 1.2);
        LeftGlove.Oval(Finger, V(6, 3.1, 6), Glove.Shade(.79 + I * .08));
    }
    LeftGlove.Stem(V(-8, -8, 0), V(-9, 4, 4), 4.5, 4, Glove);
    LeftGlove.Oval(V(-9, 4, 4), V(4, 4, 4), Glove);

    Arm.Oval(-Up * 46, V(13, 13, 13), Armored ? BlueSteel : Wool, 10);
    for (int I = 0; I < 3; I++)
        Band(Arm, V::ZeroVector, -Up * 47, .44 + .12 * I, 16 - I * .4, 2, I == 1 ? Leather : Wool);
    V Hand(0, 48, 0);
    Vambrace.Stem(V::ZeroVector, Hand, 13, 8, Leather, 12);
    for (int I = 0; I < 3; I++)
    {
        Band(Vambrace, V::ZeroVector, Hand, .12 + .2 * I, 17 - I * 2.2, 4.3,
             Gauntlets ? (I == 0 ? Binding(Gear.Gloves) : Steel) : Rawhide.Shade(.67 + .25 * (I % 2)));
    }
    Band(Vambrace, V::ZeroVector, Hand, .04, 18, 1.8, Gauntlets ? Gilt : Leather);
    Band(Vambrace, V::ZeroVector, Hand, .23, 16, 1, Ink);
    Band(Vambrace, V::ZeroVector, Hand, .44, 14, 1, Ink);
    Band(Vambrace, V::ZeroVector, Hand, .63, 13, 2, Gauntlets ? Gilt : Leather);
    RightGlove.Oval(V::ZeroVector, V(11, 13, 11), Gauntlets ? BlueSteel : Leather);
    for (int I = 0; I < 4; I++)
    {
        V P = V(-7, -7 + 5 * I, 0);
        RightGlove.Stem(P - Up * 6, P + Up * 4, 3.3, 3.2, Glove);
        RightGlove.Oval(P + Up * 4, V(4, 3.4, 4), Glove);
    }
    RightGlove.Stem(V(-8, -6, 6), V(-8, 6, 8), 4, 3.5, Glove);
    if (Gear.Ring.Worn())
    {
        Band(RightGlove, -Hand, V::ZeroVector, .82, 9, 2.3, Gilt);
        RightGlove.Oval(Front * 12, V(2, 3.3, 4), Gilt, 7);
        RightGlove.Oval(Front * 14, V(1.5, 2.4, 2.5), Finish(0x3be3cf, .23, .1, 1.9), 6);
    }
    Head(Headgear, Gear.Helmet);
    for (int I = 0; I < 3; I++)
        Chest.Loft({{{0, 8, 182 + I * 6}, 31 - I * 3, 28 - I * 2},
                    {{0, 10, 187 + I * 6}, 33 - I * 3, 29 - I * 2},
                    {{0, 9, 190 + I * 6}, 28 - I * 3, 27 - I * 2}},
                   I == 1 ? Under : Wine, 22, false, .065);
    Chest.Oval(V(-33, 31, 192), V(7, 8, 8), Bronze, 9);
    if (Gear.Amulet.Worn())
    {
        V P(-40, 40, 174);
        Chest.Stem(V(-33, 31, 192), P, 1.6, 1.6, Gilt);
        Chest.Stem(V(0, 36, 193), P, 1.6, 1.6, Gilt);
        Chest.Oval(P, V(5, 8, 12), Gilt, 8);
        Chest.Oval(P + Front * 4, V(3, 5, 8), Finish(0x3ad5ce, .22, .28, 1.5), 6);
    }
    Mantle(Cape);
    Blade(Weapon, Gear.Weapon);
}
} // namespace Meadow

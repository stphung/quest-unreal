#include "MeadowMesh.h"

namespace Meadow
{
namespace
{
// Broad surfaces share Rowan's road-worn palette. Rarity is carried by
// small cabochons and inlays, leaving the silhouette to describe the item.
const Finish Ink(0x181723, .93), Wool(0x394e65, .96), Leather(0x7f4028, .79), Rawhide(0xbe7f48, .77),
    Hide(0x4b251d, .84), Flax(0xcdad79, .94), Coat(0x263e59, .96), Wine(0xbf202a, .94), Under(0x541928, .94),
    Steel(0x7191ac, .56, .46), BlueSteel(0x263c5a, .61, .43), Silver(0xc3dce7, .43, .57, .07),
    Bronze(0xad7037, .54, .45), Gilt(0xe2a046, .47, .53, .105), Teal(0x35757b, .59, .42),
    Midnight(0x1b2543, .56, .46), Frost(0xd1e3ec, .51, .37, .12), Storm(0x48deee, .33, .22, 1.28);
const V Up(0, 0, 1), Front(-1, 0, 0), Forward(0, 1, 0);

bool Masterwork(const Piece &Part)
{
    return Part.Rarity == TEXT("Legendary") || Part.Rarity == TEXT("God");
}
bool Ornate(const Piece &Part)
{
    return Masterwork(Part) || Part.Rarity == TEXT("Epic");
}
Finish Binding(const Piece &Part)
{
    if (Part.Rarity == TEXT("Common"))
        return Steel;
    if (Part.Rarity == TEXT("Magic"))
        return Silver;
    if (Part.Rarity == TEXT("Epic"))
        return Finish(0xc29e76, .49, .51);
    return Part.Worn() ? Gilt : Bronze;
}
Finish Stone(const Piece &Part)
{
    if (Part.Rarity == TEXT("Magic"))
        return Finish(0x459cc9, .39, .26, .45);
    if (Part.Rarity == TEXT("Rare"))
        return Finish(0xf2b442, .39, .33, .3);
    if (Part.Rarity == TEXT("Epic"))
        return Finish(0xb47cd7, .41, .32, .38);
    if (Part.Rarity == TEXT("Legendary"))
        return Finish(0xdb4c22, .42, .33, .42);
    return Part.Rarity == TEXT("God") ? Storm : Steel;
}

struct Cut
{
    double Y, Z;
};

// The camera sees the side of the armor. Hammer each plate out from its
// ridge, turn the lip, then fold the dark outer edge back around the limb.
// Points wind around a central boss, in the local forward / up plane.
void Repousse(Mesh &M, V P, double Depth, Finish Metal, Finish Lip, std::initializer_list<Cut> Outline)
{
    auto Rim = [P](Cut K) { return P + V(0, K.Y, K.Z); };
    V A = Rim(*(Outline.end() - 1));
    for (Cut K : Outline)
    {
        V B = Rim(K), N = (A + B - P * 2).GetSafeNormal();
        V C = FMath::Lerp(P, A, .83) + Front * Depth * .46, D = FMath::Lerp(P, B, .83) + Front * Depth * .46;
        V E = FMath::Lerp(P, A, .95) - Front * Depth, F = FMath::Lerp(P, B, .95) - Front * Depth;
        M.Quad(E, A, B, F, Metal.Shade(.45), N);
        M.Quad(A, C, D, B, Lip.Shade(.96 + .32 * N.Z), Front);
        M.Tri(C, P + Front * Depth, D, Metal.Shade(.88 + .31 * N.Z - .13 * N.Y), Front);
        M.Tri(E, F, P - Front * Depth, Metal.Shade(.46), -Front);
        A = B;
    }
}

void Jewel(Mesh &M, V P, double W, double H, Finish Gem, Finish Rim)
{
    Repousse(M, P, W * .55, Gem, Rim, {{0, H}, {W, 0}, {0, -H}, {-W, 0}});
    M.Tri(P + Front * W * .59, P + V(-W * .41, -W * .53, H * .21), P + V(-W * .37, 0, H * .66),
          Gem.Shade(1.65), Front);
}

void Pin(Mesh &M, V P, Finish Dye, double R = 2.)
{
    M.Oval(P, V(.63 * R, R, R), Dye, 5);
}

void Band(Mesh &M, V A, V B, double T, double R, double Half, Finish Paint)
{
    V Mid = FMath::Lerp(A, B, T), D = (B - A).GetSafeNormal() * Half;
    M.Stem(Mid - D, Mid + D, R, R, Paint, 14);
}

// Long, tapered vanes rise behind the silhouette of the divine fittings.
void Vane(Mesh &M, V Root, V Tip, double Width, Finish Metal, Finish Edge)
{
    V Run = Tip - Root;
    V Lift(0, Run.Z, -Run.Y);
    Lift = Lift.GetSafeNormal() * Width;
    V Ridge = Root + .43 * Run + Front * Width * .8;
    V Bend = Root + .69 * Run;
    for (int S : {-1, 1})
    {
        V A = Root + .24 * Run + Lift * S, B = Bend + Lift * (.68 * S - .24);
        Finish Paint = S > 0 ? Metal : Metal.Shade(.56);
        M.Tri(Root, Ridge, A, Paint, Front);
        M.Tri(A, Ridge, B, Paint, Front);
        M.Tri(B, Ridge, Tip, Paint.Shade(1.18), Front);
        M.Quad(Root, A, B, Tip, Metal.Shade(.35), -Front);
    }
    M.Stem(Ridge, Tip, Width * .19, .14, Edge, 5);
}

void Leg(Mesh &Sole, Mesh &Shin, int S, const Piece &Boots)
{
    const V Knee(17 * S, S == 1 ? 36 : -14, 62), Ankle(21 * S, S == 1 ? 28 : -34, 13);
    const bool Wind = Boots.Is(TEXT("Sleipnir")), Sabaton = Boots.Is(TEXT("Sabatons"));
    const bool Plated = Wind || Sabaton || Boots.Is(TEXT("Greaves"));
    const bool Shoe = Boots.Is(TEXT("Shoes"));
    const Finish Casing = Wind ? Frost : Plated ? Steel : Boots.Worn() ? Leather : Hide;
    const Finish Edge = Binding(Boots);
    V B = Ankle - Up * 13;
    const double Point = Wind ? 5 : Sabaton ? 4 : 0;
    Sole.Loft({{B + Forward * 11, 14, 26 + Point},
               {B + V(0, 11, 4), 14, 27 + Point},
               {B + V(0, 10, 10), 13, 26},
               {Ankle + Forward * 5, 13, 21},
               {Ankle + Up * 10, 13, 13}},
              Plated ? BlueSteel : Casing);
    Sole.Loft({{B + Forward * 11, 14, 27 + Point}, {B + V(0, 11, 3), 14, 27 + Point}}, Ink);
    Shin.Oval(Knee, V(16, 17, 16), Coat, 12);
    Shin.Stem(Ankle, FMath::Lerp(Ankle, Knee, .75), 13, 17,
              Plated                  ? BlueSteel
              : Boots.Worn() && !Shoe ? Casing
                                      : Wool,
              12);
    if (!Plated)
    {
        if (!Boots.Worn() || Shoe)
        {
            for (int I = 0; I < 4; I++)
                Band(Shin, Ankle, Knee, .15 + I * .131, 14.5 + I * .65, 2.4,
                     Shoe ? Flax.Shade(.54 + I * .1) : Leather.Shade(.7 + I * .1));
            if (Shoe)
            {
                Band(Shin, Ankle, Knee, .11, 16, 3, Hide);
                Sole.Loft({{B + V(0, 20, 3), 14, 20}, {B + V(0, 20, 6), 14, 20}, {B + V(0, 20, 10), 13, 17}},
                          Rawhide);
                V Clasp = Ankle + V(-16, 3, 6);
                if (Ornate(Boots))
                {
                    Band(Shin, Ankle, Knee, .2, 16.5, 1.7, Edge);
                    if (Masterwork(Boots))
                        Vane(Shin, Clasp, Clasp + V(-1, -24, 12), 5.5, Leather, Gilt);
                    Jewel(Shin, Clasp + Front, 5.5, 7, Stone(Boots), Edge);
                }
                else
                    Pin(Shin, Clasp, Edge, 3.3);
            }
            return;
        }
        // A folded riding cuff and a broad instep strap.
        Shin.Loft(
            {{Knee + V(0, -3, -22), 18, 18}, {Knee + V(0, -2, -11), 20, 21}, {Knee + V(0, 0, -7), 21, 22}},
            Hide, 11);
        Band(Shin, Ankle, Knee, .78, 21, 2, Rawhide);
        Band(Shin, Ankle, Knee, .15, 16, 3.2, Hide);
        Pin(Shin, Ankle + V(-16, 2, 8), Edge, 3.3);
        Pin(Shin, Knee + V(-20, 3, -12), Edge, 2.6);
        if (Ornate(Boots))
            Jewel(Shin, Knee + V(-21, -4, -12), 4, 6, Stone(Boots), Edge);
        return;
    }
    // Toe lames articulate with the foot. The knee and the upper wing
    // are parented to the calf so the heel can roll under them.
    if (Sabaton || Wind)
    {
        Sole.Loft({{B + V(0, -3, 4), 14, 14}, {B + V(0, -2, 13), 14, 13}, {B + V(0, 0, 18), 14, 12}},
                  Wind ? Frost : Steel, 12);
        Sole.Loft({{B + V(0, 23, 3), 14, 16 + Point},
                   {B + V(0, 22, 7), 14, 17 + Point},
                   {B + V(0, 21, 13), 11, 14}},
                  Casing, 11);
        Sole.Loft({{B + V(0, 23, 3), 14.6, 17 + Point}, {B + V(0, 23, 5), 14.8, 17 + Point}}, Edge, 11);
        for (int I = 0; I < 3; ++I)
        {
            V A = B + V(0, 20 - I * 7, 5 + I * 2.6);
            Sole.Loft({{A, 15, 11}, {A + Up * 9, 14, 8}}, I == 1 ? Casing.Shade(.76) : Casing, 10);
        }
    }
    else
        Band(Shin, Ankle, Knee, .09, 16, 3, Bronze);
    Band(Shin, Ankle, Knee, .52, 17.6, 2.8, Hide);
    V Guard = Ankle + V(-15, 7, 24);
    Repousse(Shin, Guard, 5, Casing, Edge,
             {{-7, 17}, {5, 21}, {14, 17}, {9, -12}, {2, -22}, {-6, -16}, {-11, 7}});
    V Buckle = Knee + V(-18, 2, -2);
    Repousse(Shin, Buckle, 6,
             Wind      ? Midnight
             : Sabaton ? BlueSteel
                       : Steel,
             Edge, {{-17, 4}, {-8, 13}, {8, 16}, {17, 6}, {14, -4}, {1, -16}, {-12, -11}});
    if (Wind)
    {
        // Four swept pinions on either boot for the Eight-Legged.
        for (int I = 0; I < 4; ++I)
        {
            V Root = Guard + V(-7 - I * .55, -3, 6 - I * 4.);
            V Tip = Root + V(1, -43 + 5 * I, 30 - 7 * I);
            Vane(Shin, Root, Tip, 5.7, I % 2 ? Silver : Frost, Gilt);
        }
        Shin.Oval(Guard + V(-9, 0, 5), V(3, 10, 10), Gilt, 9);
        Jewel(Shin, Guard + V(-12, 0, 5), 7, 10, Storm, Midnight);
    }
    else if (Sabaton)
        Vane(Shin, Guard + V(-3, -4, -4), Guard + V(-5, -31, 9), 6, Casing, Edge);
    if (Ornate(Boots))
    {
        for (int I : {-1, 1})
        {
            V A = Buckle + V(-5, 10 * I, 5), Mid = Buckle + V(-7, 0, -3);
            Shin.Quad(A, Mid, Mid - Up * 4, A - Up * 3, Wind ? Frost : Edge, Front);
            Pin(Shin, Buckle + V(-5, 10 * I, -3), Edge, 1.6);
        }
    }
    else
        Pin(Shin, Buckle + Front * 6, Edge, 3.3);
}

// Alternating linked shoulders catch the light on the upper edge of mail.
// At gameplay scale one dark opening reads better than a literal fine mesh.
void MailLink(Mesh &M, V P, double R, Finish Dye)
{
    auto At = [&](double Y, double Z) { return P + V(0, Y * R, Z * R); };
    M.Quad(At(-1, .54), At(-.57, .44), At(0, -.36), At(0, -.91), Dye, Front);
    M.Quad(At(1, .54), At(.57, .44), At(0, -.36), At(0, -.91), Dye.Shade(.6), Front);
}

void Head(Mesh &M, const Piece &Helmet)
{
    const bool Metal = Helmet.Is(TEXT("Helm")), Mail = Helmet.Is(TEXT("Coif"));
    const bool Crown = Helmet.Is(TEXT("Crown")), Cap = Helmet.Is(TEXT("Cap"));
    const Finish Hood = Metal ? BlueSteel : Mail ? Midnight : Cap ? Leather : Coat;
    const Finish Edge = Binding(Helmet);
    M.Loft({{{0, 8, 192}, 19, 20},
            {{0, 5, 204}, 21, 20},
            {{0, 1, 219}, 22, 20},
            {{0, 2, 231}, 21, 20},
            {{0, 4, 238}, 13, 16},
            {{0, 4, 240}, 4, 5}},
           Hood, 18);
    if (Mail)
    {
        M.Loft({{{0, 8, 219}, 23, 34.5},
                {{0, 7, 226}, 22, 34},
                {{0, 5, 235}, 20, 26},
                {{0, 3, 241}, 9, 14},
                {{0, 2, 242}, 3, 7}},
               BlueSteel, 18);
        M.Loft({{{0, 9, 218.7}, 24, 35}, {{0, 9, 223}, 24.5, 34.5}}, Leather, 30);
        M.Loft({{{0, 9, 222}, 24.6, 35}, {{0, 9, 224}, 24, 34}}, Edge, 30);
        Repousse(M, V(-19, 4, 210), 4, Midnight, Steel,
                 {{-19, -10}, {-15, 10}, {-3, 15}, {15, 10}, {19, -12}, {7, -18}, {-9, -16}});
        for (int J = 0; J < 5; ++J)
            for (int I = -1; I <= 1; ++I)
                MailLink(M, V(-24, 4 + 9 * I + 2 * (J % 2), 198 + J * 5), 4.3,
                         J % 2 ? Steel.Shade(.73) : Silver.Shade(.43));
        Pin(M, V(-24, 17, 219), Edge, 3);
        if (Ornate(Helmet))
            Jewel(M, V(-22, 5, 226), 5, 7, Stone(Helmet), Edge);
        return;
    }
    if (Metal)
    {
        // Leave the brow and the forward eye clear from the side, with a
        // peaked visor and a separate flared neck guard below it.
        M.Loft({{{0, 11, 221}, 22, 29},
                {{0, 10, 229}, 22, 28},
                {{0, 5, 239}, 17, 21},
                {{0, 2, 244}, 10, 14},
                {{0, 1, 246}, 3, 6}},
               Steel, 18);
        M.Loft({{{0, 9, 219}, 23, 33}, {{0, 8, 222}, 24, 34}, {{0, 9, 224}, 23, 31}}, Edge, 14);
        M.Loft({{{0, 13, 193}, 22, 24}, {{0, 14, 200}, 22, 23}, {{0, 12, 207}, 21, 21}}, BlueSteel, 14);
        M.Stem(V(0, -9, 243), V(0, 15, 244), 2.5, 3.1, Edge);
        M.Stem(V(0, 15, 244), V(0, 43, 220), 3.1, 1.7, Edge);
        // The visor curves around the real beard and jaw. Its upper
        // edge is cut down beneath the eye socket at y=32, z=214.
        for (int S : {-1, 1})
        {
            V A(S * 23, 13, 219), B(S * 23, 31, 209), C(S * 14, 46, 210), D(0, 49, 209);
            V E(S * 24, 15, 195), F(S * 23, 34, 192), G(S * 14, 47, 190), H(0, 50, 189);
            V N(S, 0, 0);
            M.Quad(A, B, F, E, BlueSteel, N);
            M.Quad(B, C, G, F, Steel.Shade(.76), N);
            M.Quad(C, D, H, G, BlueSteel, Forward);
            M.Stem(A, B, 1.7, 1.3, Edge, 6);
            M.Stem(B, C, 1.3, 1.2, Edge, 6);
            // Turn the lip under the forked beard instead of terminating
            // at the cheek. Leave the bottom of the beard inside the helm.
            V Jowl(S * 17, 35, 186), Chin(0, 42, 183);
            M.Quad(F, G, Chin, Jowl, Midnight, N - Up);
            M.Tri(G, H, Chin, BlueSteel, Forward - Up);
            M.Stem(F, G, 1.5, 1., Steel, 10);
            M.Stem(G, H, 1., .9, Steel, 10);
            for (int J = 0; J < 3; ++J)
            {
                const auto T = .21 + .27 * J;
                V Top = FMath::Lerp(B, C, T) + N + Forward * .45;
                V End = FMath::Lerp(F, G, T - .06) + N + Forward * .45;
                V Dark = FMath::Lerp(Top, End, .21);
                V Low = FMath::Lerp(Top, End, .78);
                M.Stem(Dark, Low, 1.24, .99, Ink, 10);
                M.Stem(Dark + Forward * 1.23, Low + Forward, .46, .26, Steel, 6);
            }
        }
        Repousse(M, V(-21, 3, 212), 4, BlueSteel, Edge,
                 {{-18, 0}, {-12, 10}, {13, 8}, {16, -9}, {11, -19}, {-12, -14}});
        Pin(M, V(-25, 10, 215), Edge, 4.5);
        if (Masterwork(Helmet))
            Pin(M, V(-28, 10, 215), Stone(Helmet), 2.4);
        if (Ornate(Helmet))
        {
            Vane(M, V(-24, 3, 215), V(-22, -30, 236), 6.4, Steel, Edge);
            if (Masterwork(Helmet))
            {
                Vane(M, V(-23, 6, 218), V(-20, -28, 248), 7, Gilt, Silver);
                Vane(M, V(-20, 1, 223), V(-16, -16, 256), 6.6, Silver, Gilt);
            }
        }
        M.Stem(V(0, 4, 242), V(0, -2, 252), 6, 5, Bronze);
        // A continuous swept horsehair plume, thicker at the socket.
        const double Length = Masterwork(Helmet) ? 1.28 : Ornate(Helmet) ? 1.1 : .86;
        auto Crest = [Length](double I, double J) {
            double T = J / 20., A = I * UE_DOUBLE_PI / 8.;
            double R = (1.04 - T) * sin(T * 2.9 + .55);
            return V(6.5 * R * cos(A), -1 - Length * 62 * T + R * 10 * sin(A) * cos(T * 4),
                     250 + Length * 17 * sin(T * 4.2) + R * 16 * sin(A) * sin(T * 4));
        };
        M.Cloth(Crest, 16, 20, Finish(0xda3032, .93));
        M.HornCurve(V(0, -2, 250), V(0, -22, 270), V(-3, -59 * Length, 231), 6.4, Under);
        return;
    }
    if (Cap)
    {
        M.Loft({{{0, 10, 219}, 22, 28},
                {{0, 8, 228}, 23, 29},
                {{0, 7, 236}, 20, 23},
                {{0, 6, 240}, 14, 18},
                {{0, 6, 241}, 4, 5}},
               Leather, 18);
        M.Loft({{{0, 11, 219}, 24, 31}, {{0, 10, 225}, 24, 31}}, Hide, 14);
        M.Loft({{{0, 11, 224}, 24, 31}, {{0, 10, 226}, 24, 31}}, Rawhide, 14);
        Repousse(M, V(-21, 7, 210), 3, Leather, Hide, {{-12, 10}, {12, 11}, {14, -6}, {8, -14}, {-9, -10}});
        M.HornCurve(V(-23, -3, 225), V(-23, -5, 240), V(1, 2, 242), 2.8, Rawhide);
        for (int I = -1; I <= 1; ++I)
            Pin(M, V(-24 + I * I, 10 + 10 * I, 222), Edge, 1.6);
        if (Ornate(Helmet))
            Jewel(M, V(-25, 13, 215), 5, 7, Stone(Helmet), Edge);
        return;
    }
    M.Loft({{{0, 10, 220}, 23, 33},
            {{0, 8, 228}, 23, 33},
            {{0, 4, 237}, 18, 26},
            {{0, -2, 243}, 12, 17},
            {{0, -8, 246}, 3, 5}},
           Hood, 18, false, .044);
    M.Loft({{{0, 12, 218.6}, 24, 32.5}, {{0, 12, 222}, 24, 33}}, Hood.Shade(1.34), 32);
    M.HornCurve(V(-20, 17, 221), V(-27, 3, 225), V(-15, -15, 240), 3.8, Hood.Shade(1.6));
    M.HornCurve(V(-17, 18, 198), V(-21, -8, 209), V(-11, -19, 231), 5, Hood.Shade(.65));
    if (Crown)
    {
        M.Loft({{{0, 12, 220}, 25, 34}, {{0, 11, 227}, 25, 34}}, Gilt, 32);
        M.Loft({{{0, 12, 224}, 25.5, 34.5}, {{0, 11, 227}, 25.5, 34.5}}, Bronze, 32);
        for (int I = 0; I < 8; ++I)
        {
            double T = I * UE_DOUBLE_PI / 4;
            V P(23 * cos(T), 11 + 30 * sin(T), 226);
            V Tip = P + V(4 * cos(T), 6 * sin(T), (I % 2 ? 14. : 24.) + (Masterwork(Helmet) ? 6 : 0));
            M.Stem(P, Tip, 6.6, 0, Gilt, 6);
            Pin(M, Tip, Edge, 2.2);
        }
        Vane(M, V(-23, 1, 222), V(-19, -31, 246), 6.5, Gilt, Silver);
        Jewel(M, V(-25, 10, 226), 6.5, 10, Stone(Helmet), Gilt);
    }
}

void Mantle(Mesh &M, const Piece &Armor)
{
    const bool Divine = Armor.Is(TEXT("Asprika"));
    const bool Worn = Armor.Worn();
    const bool Fine = Ornate(Armor);
    const bool LeatherCoat = Armor.Is(TEXT("Leather Armor"));
    const double Drop = !Worn               ? .46
                        : Divine            ? 1.03
                        : Masterwork(Armor) ? .97
                        : LeatherCoat       ? .63
                        : Fine              ? .9
                                            : .76;
    const double Fan = .32 + .68 * Drop;
    const Finish Dye = !Worn ? Under.Shade(1.9) : Divine ? Finish(0x9d1728, .92) : Wine;

    // Storm-torn wool at the start, a longer lined mantle after the
    // cuirass is fitted. Keep the neck pinned to the animated scarf.
    auto Fold = [Drop, Fan, Worn](double I, double J) {
        double S = I / 24., T = J / 22., A = I * .59 + .72 * sin(T * 5) + S * T;
        double Tail = T * T * (9 * sin(S * 13) + 6 * cos(S * 16) + 9 * sin(S * 23));
        if (!Worn)
            Tail += T * T * T * 7 * sin(S * 62);
        return V(-24 + S * (44 + 10 * T) + sin(A) * (2 + 6 * T) + 6 * T,
                 -1 - 16 * S - Fan * T * (37 + 92 * S) - sin(T * 5) * 14 - Tail * .66,
                 Drop * (T * (-145 + 34 * S) + 14 * sin(T * 6) * S * S - Tail));
    };
    M.Cloth(Fold, 24, 22, Dye);
    auto Hem = [&](double V0, double Width, Finish DyeEdge) {
        for (int J = 0; J < 24; J++)
            M.Quad(Fold(J, V0) + Front, Fold(J + 1, V0) + Front, Fold(J + 1, V0 + Width) + Front,
                   Fold(J, V0 + Width) + Front, DyeEdge, Front);
    };
    if (Worn)
        Hem(20, .49, Fine ? Gilt : Rawhide.Shade(.72));
    if (Masterwork(Armor))
    {
        Hem(18.5, .24, Divine ? Frost : Gilt);
        if (Divine)
        {
            // Interlaced runes along the train, inset between the two hems.
            for (int J = 0; J < 24; J++)
            {
                V A = Fold(J, J % 2 ? 18.5 : 20.) + Front * 1.8;
                V B = Fold(J + 1, J % 2 ? 20. : 18.5) + Front * 1.8;
                M.Quad(A, B, B - Up * 1.5, A - Up * 1.5, Gilt, Front);
            }
        }
    }
    for (int K = 0; K < (Worn ? 2 : 1); K++)
    {
        V A(-4, 0, 0), B = A + Up * 12;
        for (int I = 1; I <= 30; I++)
        {
            double T = I / 30.;
            V C(-8 + sin(T * 6) * 4, -T * (128 - 29 * K) * Fan, sin(T * 8) * 12 + T * (12 - 48 * K));
            V D = C + Up * ((1. - T * T) * (13 + 1.1 * sin(I)));
            M.Quad(A, B, D, C, K ? (Divine ? Frost : Under) : Wine, Front);
            A = C;
            B = D;
        }
    }
}

void Hafted(Mesh &M, const Piece &Weapon)
{
    const bool Axe = Weapon.Is(TEXT("Axe"));
    const Finish Edge = Binding(Weapon);
    M.Stem(Up * 18, Up * 96, 4.6, 4, Leather);
    M.Stem(Up * 62, Up * 116, 9, 7, BlueSteel);
    M.Stem(Up * 65, Up * 71, 10, 10, Edge);
    M.Stem(Up * 109, Up * 115, 9, 10, Edge);
    M.Stem(Up * 115, Up * (Ornate(Weapon) ? 126 : 119), 7, 1, Steel);
    if (Axe)
    {
        // Crescent with a swept beard and a narrow counterweight. The
        // outer grind crosses the existing impact socket at (0,34,95).
        M.Stem(V(0, -20, 92), V(0, 9, 92), 8, 10, BlueSteel);
        M.Stem(V(0, -23, 92), V(0, -18, 92), 9, 9, Steel);
        for (int S : {-1, 1})
        {
            V D(S, 0, 0);
            auto Section = [&](double T, double H) {
                double A = (T - .5) * 1.44;
                V Heel = D * 6 + V(0, 5, 79 + T * 25);
                V Bit(0, 36 - 45 * (1 - cos(A)), 91 + 34 * sin(A) + 8 * (T - .62));
                return FMath::Lerp(Heel, Bit, H);
            };
            for (int I = 0; I < 14; ++I)
            {
                double A = I / 14., B = (I + 1) / 14.;
                M.Quad(Section(A, 0), Section(B, 0), Section(B, .72), Section(A, .72),
                       (Ornate(Weapon) ? BlueSteel : Steel).Shade(.76 + .56 * A), D);
                M.Quad(Section(A, .72), Section(B, .72), Section(B, 1), Section(A, 1), Silver, D);
            }
            if (S < 0)
                for (double T : {0., 1.})
                    M.Tri(Section(T, 0), Section(T, 1), Section(T, 0) - D * 12, Steel, T < .5 ? -Up : Up);
        }
        Jewel(M, V(-10, 0, 92), 8, 11, Stone(Weapon), Edge);
        if (Masterwork(Weapon))
        {
            Vane(M, V(-6, -4, 93), V(-5, -34, 117), 6, Gilt, Silver);
            Vane(M, V(-6, -4, 91), V(-5, -34, 69), 6, Gilt, Silver);
        }
        return;
    }
    for (int I = 0; I < 6; ++I)
    {
        double A = I * UE_DOUBLE_PI / 3;
        V N(sin(A), cos(A), 0), T = N ^ Up;
        double R = Masterwork(Weapon) ? 25 : 21;
        for (int S : {-1, 1})
        {
            V D = T * S;
            V P = N * 6 + Up * 109 + D * 3, Q = N * 6 + Up * 73 + D * 3;
            V U = N * (R - 6) + Up * 110, W = N * R + Up * 96, L = N * (R - 6) + Up * 82;
            M.Quad(P, Q, L, U, I % 2 ? Steel : BlueSteel, D);
            M.Tri(U, L, W, Silver, D);
            if (S < 0)
            {
                M.Tri(P, U, P - D * 6, Edge, Up);
                M.Tri(Q, L, Q - D * 6, BlueSteel, -Up);
            }
        }
        if (Ornate(Weapon))
            M.Stem(N * R + Up * 96, N * (R + 6) + Up * 98, 3, 0, Edge, 5);
    }
}

void Blade(Mesh &M, const Piece &Weapon)
{
    const bool Great = Weapon.Is(TEXT("Greatsword")), Spear = Weapon.Is(TEXT("Spear"));
    const bool Dagger = Weapon.Is(TEXT("Dagger")), Worn = Weapon.Worn();
    const bool Fine = Ornate(Weapon);
    const Finish Edge = Worn ? Binding(Weapon) : Hide;
    // Keep the grip pinned to the hand and cant the lance slightly out
    // of plane so the butt clears the tassets. Preserve the strike depth.
    const V Axis = Spear ? LanceAxis : Up;
    const double End = Spear ? LanceTip : Great ? 157 : Dagger ? 72 : Worn ? 128 : 94;
    const double Pommel = Spear ? -62 : Great ? -36 : -22;
    M.Stem(Axis * Pommel, Axis * 24, 3.8, 3.6, Leather);
    M.Oval(Axis * Pommel, V(5, 5, 7), Edge, 7);
    if (Weapon.Is(TEXT("Axe")) || Weapon.Is(TEXT("Mace")))
    {
        Hafted(M, Weapon);
        return;
    }
    const double H = Spear ? LanceTip - 45 : 21;
    const double W = Spear ? 14 : Great ? 19 : Dagger ? 11 : Worn ? 13 : 7;
    if (Spear)
    {
        M.Stem(Axis * 17, Axis * H, 3.7, 3.4, Rawhide);
        M.Stem(Axis * (Pommel+3), Axis * (Pommel+12), 5., 4., BlueSteel);
        M.Stem(Axis * -28, Axis * -25, 4.4, 4.4, Edge);
        M.Stem(Axis * 19, Axis * 22, 4.4, 4.4, Edge);
        M.Stem(Axis * (H-13), Axis * H, 4.4, 6.8, BlueSteel);
        M.Stem(Axis * (H-7), Axis * (H-3), 6, 6, Edge);
        if (Fine)
        {
            Vane(M, Axis * (H-1) + V(-1, 2, 0), Axis * (H-20) + V(-1, 15, 0), 4, Edge, Silver);
            Vane(M, Axis * (H-1) + V(-1, -2, 0), Axis * (H-20) + V(-1, -15, 0), 4, Edge, Silver);
        }
    }
    for (int S : {-1, 1})
    {
        V Side = Forward * S;
        if (!Spear)
        {
            const double Span = Great ? 34 : Dagger ? 18 : Worn ? 24 : 14;
            V Tip = Axis * (H + (Fine ? 8 : -4)) + Side * Span;
            M.Stem(Axis * H, Tip, Worn ? 5.5 : 3.7, 3.1, Edge, 8);
            if (Fine)
            {
                M.Stem(Tip, Tip + V(0, S * 2, 7), 3.3, .4, Silver, 6);
                Vane(M, Axis * H, Tip + V(0, S * 5, -13), 4.6, BlueSteel, Edge);
            }
        }
        // A raised spine, painted shadow plane and a honed outer edge.
        V Toe = Axis * End;
        V Root = Side * (W * (Worn ? .59 : .85)) + Axis * H;
        V Heel = Side * W + Axis * (H + (Spear ? 10 : 7));
        V Notch = Side * (W * (Dagger ? .72 : .82)) + Axis * (H + (Spear ? 14 : 15));
        V Shoulder = Side * W * (Dagger ? .56 : .71) + Axis * (End - (Dagger || Spear ? 13 : 23));
        for (int D : {-1, 1})
        {
            V N(D, 0, 0);
            V A = N * 3.4 + Axis * H, B = N * 3.6 + Axis * (H + 10), C = N * 2.1 + Axis * Shoulder.Z;
            Finish Flat = Worn ? (S > 0 ? BlueSteel : Steel) : (S > 0 ? Ink : Steel.Shade(.73));
            Finish Grind = Worn ? Silver : Steel;
            V InnerHeel = FMath::Lerp(Heel, B, .2), InnerNotch = FMath::Lerp(Notch, B, .19);
            V InnerShoulder = FMath::Lerp(Shoulder, C, .26);
            M.Quad(A, Root, InnerHeel, B, Flat.Shade(.9), N);
            M.Tri(B, InnerHeel, InnerNotch, Flat, N);
            M.Quad(B, InnerNotch, InnerShoulder, C, Flat, N);
            M.Tri(C, InnerShoulder, Toe, Flat.Shade(1.3), N);
            M.Tri(Root, Heel, InnerHeel, Grind, N);
            M.Quad(Heel, Notch, InnerNotch, InnerHeel, Grind, N);
            M.Quad(Notch, Shoulder, InnerShoulder, InnerNotch, Grind, N);
            M.Tri(Shoulder, Toe, InnerShoulder, Grind, N);
        }
    }
    if (!Worn)
        return;
    M.Oval(Axis * H, V(6, 9, 9), Edge, 7);
    Jewel(M, Axis * H + Front * 6, 5.5, 7.3, Stone(Weapon), Edge);
    if (Fine && !Spear)
    {
        M.Stem(V(-4, 0, H + 6), V(-2.5, 0, End - 23), 1.5, .48, Edge, 5);
        if (Masterwork(Weapon))
            for (int S : {-1, 1})
                Vane(M, V(-4, 0, H + 5), V(-4, S * W * .63, H + (Dagger ? 16 : 29)), 2.6, Gilt, Silver);
    }
}

void Scales(Mesh &M, V P, int Columns, int Rows, double Width, Finish Dye, Finish Edge)
{
    // Lay the lower course first. The offset row above overlaps its lip.
    for (int J = 0; J < Rows; ++J)
    {
        int Count = Columns - (J + Rows + 1) % 2;
        for (int I = 0; I < Count; ++I)
        {
            double Lane = I - (Count - 1) * .5;
            V Q = P + V(Lane * Lane * 1.2 - J * 2.8, Lane * Width * 1.9, J * Width * 1.26 + Lane * 1.6);
            Repousse(M, Q, 3.8, Dye.Shade(.86 + .21 * ((I + J) % 2)), Edge,
                     {{-Width, Width * .92},
                      {Width, Width * .92},
                      {Width, 0},
                      {Width * .67, -Width * .72},
                      {0, -Width * 1.22},
                      {-Width * .74, -Width * .63},
                      {-Width, 0}});
        }
    }
}

void Mantlet(Mesh &Shoulder, Mesh &Chest, const Piece &Armor)
{
    const bool HideArmor = Armor.Is(TEXT("Leather Armor")), Chain = Armor.Is(TEXT("Chain Mail"));
    const bool Scale = Armor.Is(TEXT("Scale Mail")), Divine = Armor.Is(TEXT("Asprika"));
    const bool Fine = Ornate(Armor), High = Masterwork(Armor);
    const Finish Edge = Binding(Armor);
    const V P(-6, -3, 0);
    if (!Armor.Worn())
    {
        // A padded arming coat and a diagonal baldric on the road.
        Shoulder.Loft({{P + V(0, 3, -11), 18, 20},
                       {P + Up * 3, 18, 21},
                       {P + V(3, -4, 11), 13, 16},
                       {P + V(4, -6, 14), 5, 7}},
                      Wool, 12);
        Repousse(Shoulder, P + V(-18, 0, 2), 4.3, Leather, Hide,
                 {{-15, -5}, {-13, 6}, {-5, 11}, {8, 10}, {15, 4}, {8, -3}, {-8, -10}});
        Shoulder.Stem(P + V(-21, -9, -6), P + V(-21, 12, 5), 1.25, 1.1, Rawhide, 5);
        Pin(Shoulder, P + V(-23, -2, 0), Bronze, 2.7);
        return;
    }
    // An arched cap behind the hanging lames. Pull the crest toward the
    // cape to keep the eye visible when the arm comes up for a strike.
    const double W = HideArmor ? 18 : Chain ? 19 : Scale ? 21 : 24;
    const Finish Cap = HideArmor ? Leather : Chain ? Wool : Scale ? Teal : Divine ? Midnight : Steel;
    for (int S : {-1, 1})
    {
        Mesh &Part = S < 0 ? Shoulder : Chest;
        V Q = S < 0 ? P : V(34, -5, 177);
        Part.Loft({{Q + V(0, 4, -19), W * .87, W + 2},
                   {Q + V(0, 1, -10), W, W + 5},
                   {Q + V(0, -1, 3), W, W + 6},
                   {Q + V(0, -6, W * .72), W * .76, W + 2},
                   {Q + V(-S * 4, -10, W - .5), W * .32, W * .65}},
                  Cap, 14);
        Part.Loft({{Q + V(0, 2, -18), W + 1, W + 4}, {Q + V(0, 1, -13), W + 2, W + 6}},
                  HideArmor ? Hide : BlueSteel, 12);
    }
    V Boss = P + Front * W;
    if (HideArmor)
    {
        // Thick folded leather with an overlapping side seam.
        for (int J = 0; J < 2; ++J)
        {
            V A = Boss + V(-4 * J, -5 * J, -14 + 17 * J);
            Repousse(Shoulder, A, 5.4, J ? Leather.Shade(1.34) : Leather, J ? Rawhide : Hide,
                     {{-24, -2},
                      {-20, 10},
                      {-10, 16},
                      {3, 16},
                      {16, 11},
                      {24, 2},
                      {22, -6},
                      {8, -11},
                      {-10, -11},
                      {-21, -9}});
            for (int I : {-1, 1})
                Pin(Shoulder, A + V(-4, 15 * I, -4), Edge, 2.1);
        }
        if (Fine)
            Jewel(Shoulder, Boss + V(-10, -5, 2), 6, 9, Stone(Armor), Bronze);
        return;
    }
    if (Chain)
    {
        Repousse(Shoulder, Boss + V(0, 1, -11), 4, BlueSteel, Steel,
                 {{-22, -9}, {-24, 11}, {-12, 16}, {13, 13}, {23, 5}, {21, -11}, {7, -17}, {-11, -14}});
        for (int J = 0; J < 4; ++J)
            for (int I = -2; I <= 2; ++I)
                MailLink(Shoulder, Boss + V(-5, I * 8 + 2 * (J % 2), -20 + 5 * J - .8 * I), 4.4,
                         J % 2 ? Steel.Shade(.87) : Silver.Shade(.78));
        Repousse(
            Shoulder, Boss + V(-4, -3, 6), 6, BlueSteel, Edge,
            {{-27, -4}, {-24, 9}, {-12, 15}, {4, 15}, {19, 9}, {27, -1}, {26, -7}, {9, -12}, {-14, -10}});
        for (int I : {-1, 1})
            Pin(Shoulder, Boss + V(-9, 14 * I - 3, 5), Edge);
        if (Fine)
            Jewel(Shoulder, Boss + V(-10, -4, 6), 6, 8, Stone(Armor), Edge);
        if (High)
            Vane(Shoulder, Boss + V(-9, -2, 9), Boss + V(-7, -40, 27), 7, Gilt, Silver);
        return;
    }
    if (Scale)
    {
        Scales(Shoulder, Boss + V(0, 0, -20), 4, 3, 8.8, Teal, Bronze);
        Repousse(Shoulder, Boss + V(-9, -5, 12), 6, Teal.Shade(1.33), Edge,
                 {{-36, 3}, {-32, 10}, {-21, 13}, {-6, 12}, {10, 7}, {28, -4}, {22, -8}, {1, -7}, {-19, -5}});
        if (Fine)
            Vane(Shoulder, Boss + V(-12, -11, 12), Boss + V(-9, -40, 32), 8, Teal, Edge);
        if (High)
            Vane(Shoulder, Boss + V(-12, -3, 15), Boss + V(-9, -25, 38), 7, Steel, Gilt);
        Jewel(Shoulder, Boss + V(-15, -4, 17), 5.7, 7.6, Stone(Armor), Edge);
        return;
    }

    // A flared rerebrace and a swept steel shell. A broad, legible
    // heraldic notch replaces the old badge on a round dome.
    Repousse(Shoulder, Boss + V(0, 2, -16), 5, BlueSteel, Edge,
             {{-24, -2}, {-23, 10}, {0, 12}, {21, 10}, {25, -3}, {17, -12}, {-7, -15}});
    Repousse(Shoulder, Boss + V(-4, -3, 2), 8, Divine ? Midnight : BlueSteel, Edge,
             {{-35, 3},
              {-32, 18},
              {-22, 21},
              {-5, 18},
              {13, 14},
              {29, 3},
              {32, -5},
              {25, -10},
              {2, -17},
              {-24, -14}});
    Repousse(Shoulder, Boss + V(-9, -6, 11), 6, Divine ? Frost : Steel, Edge,
             {{-36, 14}, {-19, 15}, {-4, 13}, {9, 9}, {21, 3}, {33, -9}, {22, -6}, {5, -3}, {-22, -4}});
    V Seal = Boss + V(-15, -7, 2);
    if (Divine)
    {
        // Asprika's gilded boughs shelter the central Stormglass.
        for (int I = 0; I < 3; ++I)
        {
            V Root = Seal + V(-I, 0, 4 + I * 3);
            V Tip = Seal + V(7, -58 + I * 11, 19 + I * 14);
            Vane(Shoulder, Root, Tip, 9.3, I == 1 ? Frost : Gilt, I == 1 ? Gilt : Frost);
        }
        Shoulder.Oval(Seal + Front * 2, V(4, 18, 18), Gilt, 12);
        Shoulder.Oval(Seal + Front * 5, V(3, 15, 15), Midnight, 10);
        Jewel(Shoulder, Seal + Front * 8, 7.8, 13, Storm, Gilt);
        for (int S : {-1, 1})
            Vane(Shoulder, Seal + V(-10, 6 * S, -3), Seal + V(-8, 12 * S, 8), 2.6, Gilt, Frost);
    }
    else
    {
        if (Fine)
            Vane(Shoulder, Seal + Up * 3, Seal + V(3, -38, 26), 7, Steel, Edge);
        if (High)
            Vane(Shoulder, Seal + Up * 7, Seal + V(4, -25, 35), 7, Gilt, Silver);
        Repousse(Shoulder, Seal, 5, Wine, Edge, {{-13, 7}, {0, 14}, {13, 7}, {12, -5}, {0, -17}, {-12, -5}});
        Jewel(Shoulder, Seal + Front * 5, 5.8, 9, Fine ? Stone(Armor) : Edge, Gilt);
    }
}

void Tassets(Mesh &Legs, const Piece &Armor)
{
    const bool Chain = Armor.Is(TEXT("Chain Mail")), Scale = Armor.Is(TEXT("Scale Mail"));
    const bool Plate = Armor.Is(TEXT("Plate Mail")), Divine = Armor.Is(TEXT("Asprika"));
    const Finish Edge = Binding(Armor);
    // The coat flares over the upper thighs. Split it at the front of the
    // stance, leaving the knees free through the longest forward step.
    constexpr int Panels = 36;
    auto Skirt = [](int I, double T) {
        double A = I * 2 * UE_DOUBLE_PI / Panels;
        double Fold = 1 + .05 * T * sin(7 * A + .6);
        double Drop = 37 + 20 * cos(A) * cos(A) + 6 * sin(3 * A);
        return V(cos(A) * (27 + 16 * T) * Fold, sin(A) * (26 + 15 * T) * Fold - T * 7, 133 - Drop * T);
    };
    for (int I = 0; I < Panels; ++I)
    {
        if (I == 8 || I == 9)
            continue;
        auto Dye = I > 10 && I < 15 ? Under : Coat;
        V A = Skirt(I, 0), B = Skirt(I + 1, 0), N = A + B - Up * 266;
        Legs.Quad(A, B, Skirt(I + 1, .94), Skirt(I, .94), Dye.Shade(.91 + .16 * sin(1.25 * I)), N);
        Legs.Quad(Skirt(I, .94), Skirt(I + 1, .94), Skirt(I + 1, 1), Skirt(I, 1),
                  Armor.Worn() ? Leather : Coat.Shade(.61), N);
    }
    if (!Armor.Worn())
    {
        // A patched seam on the exposed wool.
        Legs.Stem(V(-39, -12, 103), V(-44, 3, 81), 1.5, 1.3, Coat.Shade(.55), 5);
        for (int I = 0; I < 3; ++I)
        {
            V Q(-41 - I * 2, -9 + I * 4, 99 - I * 6);
            Legs.Stem(Q - Forward * 3, Q + Forward * 2 + Up * 2, .82, .65, Rawhide, 5);
        }
        return;
    }
    V Hip(-40, -5, 103);
    if (Scale)
        Scales(Legs, Hip + V(-5, 0, -15), 3, 4, 7.2, Teal, Bronze);
    else if (Chain)
    {
        Repousse(Legs, Hip + V(-4, 0, -5), 5, BlueSteel, Steel,
                 {{-17, 22}, {12, 20}, {20, 11}, {17, -17}, {4, -22}, {-16, -15}});
        for (int J = 0; J < 6; ++J)
            for (int I = -1; I <= 1; ++I)
                MailLink(Legs, Hip + V(-9, 10 * I - 2 + J % 2 * 4, 6 - J * 5.2 - I), 5,
                         J % 2 ? Silver.Shade(.71) : Steel.Shade(.9));
        Legs.Stem(Hip + V(-9, -14, 1), Hip + V(-9, 17, 9), 2.6, 2.6, Leather);
    }
    else if (Plate || Divine)
    {
        for (int I = 0; I < 3; ++I)
        {
            V A = Hip + V(-4 - 2 * I, 1, 12 * I - 15);
            Repousse(Legs, A, 5,
                     Divine   ? Midnight
                     : I == 2 ? Steel
                              : BlueSteel.Shade(1.42 - .16 * I),
                     Edge,
                     {{-20, -3}, {-17, 11}, {12, 16}, {19, 13}, {22, 0}, {14, -7}, {-2, -13}, {-18, -8}});
        }
        if (Ornate(Armor))
        {
            V Seal = Hip + V(-14, 0, 7);
            Repousse(Legs, Seal, 4, Divine ? Midnight : Under, Edge,
                     {{-11, 10}, {10, 12}, {9, -7}, {0, -18}, {-10, -8}});
            // A forked bough is visible below the arm even in high guard.
            Legs.Stem(Seal + V(-4, 0, -12), Seal + V(-4, 0, 9), 1.2, 1.85, Edge, 5);
            for (int S : {-1, 1})
                Legs.Stem(Seal + V(-5, 0, -4), Seal + V(-3, 6 * S, 4), 1.7, 1.3, Divine ? Frost : Edge, 5);
        }
    }
    else
    {
        Repousse(Legs, Hip + Front * 3, 5, Leather, Hide,
                 {{-15, 18}, {14, 22}, {19, -12}, {7, -22}, {-14, -13}});
        Legs.Stem(Hip + V(-7, -12, -7), Hip + V(-8, 13, -12), 2.5, 2.7, Rawhide, 6);
        for (int I : {-1, 1})
            Pin(Legs, Hip + V(-9, 10 * I, -10 - I * 2), Edge);
    }
}

void Jerkin(Mesh &Chest, const Piece &Armor, const Piece &Ring)
{
    const bool HideArmor = Armor.Is(TEXT("Leather Armor")), Divine = Armor.Is(TEXT("Asprika"));
    const Finish Plate = Divine ? Frost : HideArmor ? Leather : Armor.Is(TEXT("Scale Mail")) ? Teal : Steel;
    if (Armor.Worn())
    {
        Chest.Loft({{{0, 1, 139}, 26, 23},
                    {{0, 4, 160}, 33, 28},
                    {{0, 9, 176}, 38, 31},
                    {{0, 7, 184}, 36, 27},
                    {{0, 7, 194}, 23, 18}},
                   Plate, 16);
        for (int I = 0; I < 3; ++I)
        {
            V P(0, 2, 143 + I * 7);
            Chest.Loft({{P, 29 + I * 2., 26 + I * 2.}, {P + Up * 7, 28 + I * 2., 25 + I * 2.}},
                       I           ? Plate.Shade(.72 + .1 * I)
                       : HideArmor ? Hide
                                   : BlueSteel);
        }
    }
    else
    {
        V A(-36, -8, 182), B(-40, 6, 164), C(-25, 20, 138);
        Chest.Quad(A - Forward * 5, A + Forward * 5, B + Forward * 6, B - Forward * 6, Leather, Front);
        Chest.Quad(B - Forward * 6, B + Forward * 6, C + Forward * 4, C - Forward * 4, Hide, Front);
        Chest.Stem(A + Forward * 4, B + Forward * 5, 1.1, 1.3, Rawhide, 6);
        Chest.Stem(B + Forward * 5, C + Forward * 4, 1.3, 1, Rawhide, 6);
        Pin(Chest, B + Front, Bronze, 2.7);
    }
    Chest.Loft({{{0, 0, 125}, 28, 27}, {{0, 0, 143}, 27, 26}}, Hide, 14);
    Chest.Loft({{{0, 0, 129}, 29, 28}, {{0, 0, 139}, 29, 28}}, Leather, 14);
    Chest.Block(V(-18, 19, 134), V(3, 9, 6), Bronze, FRotator(0, -42, 0));
    Chest.Block(V(-21, 21, 134), V(3, 6, 4), Leather, FRotator(0, -42, 0));
    if (Ring.Is(TEXT("Megingjord")))
    {
        // Quest equips Megingjord as a ring. Echo its giant's-knot
        // signet in the visible belt clasp from the artifact's title.
        V P(-44, -7, 124);
        Chest.Loft({{{0, 0, 122}, 33, 30}, {{0, 0, 143}, 32, 29}}, Midnight, 14);
        Repousse(Chest, P, 5, Bronze, Gilt,
                 {{-23, 8}, {-14, 13}, {16, 13}, {25, 7}, {20, -7}, {0, -13}, {-21, -8}});
        for (int S : {-1, 1})
            Jewel(Chest, P + V(-5, 12 * S, 1), 9, 10, Midnight, Gilt);
        Pin(Chest, P + V(-9, 0, 1), Storm, 5);
    }
    else
    {
        Chest.Block(V(-32, -14, 125), V(7, 9, 10), Hide, FRotator(0, 14, 7));
        Chest.Block(V(-39, -15, 129), V(2, 10, 6), Leather, FRotator(0, 14, 7));
        Pin(Chest, V(-42, -15, 127), Bronze);
    }
}

void Signet(Mesh &M, const Piece &Ring)
{
    if (!Ring.Worn())
        return;
    const bool Mighty = Ring.Is(TEXT("Megingjord"));
    const Finish Edge = Binding(Ring);
    V P(-12, -2, 0);
    Band(M, V(0, -13, 0), V(0, 13, 0), .42, Mighty ? 13 : 11, Ring.Is(TEXT("Band")) ? 3.6 : 2.1, Edge);
    if (Ring.Is(TEXT("Circle")) || Ring.Is(TEXT("Loop")))
    {
        double R = Ring.Is(TEXT("Circle")) ? 5.6 : 4.4;
        Pin(M, P, Edge, R);
        Pin(M, P + Front * 2, Stone(Ring), R * .65);
    }
    else if (Mighty)
    {
        Repousse(M, P, 3.4, Midnight, Gilt, {{-8, 6}, {0, 10}, {8, 6}, {8, -6}, {0, -10}, {-8, -6}});
        Jewel(M, P + Front * 4, 6, 8, Storm, Gilt);
    }
    else
        Jewel(M, P + Front * 1.6, 3.4, 4.8, Stone(Ring), Edge);
}

void Arms(Traveler &Body, const Outfit &Gear)
{
    const Piece &Gloves = Gear.Gloves;
    const bool Hard = Gloves.Is(TEXT("Gauntlets")), Mitts = Gloves.Is(TEXT("Mitts"));
    const bool Wrap = Gloves.Is(TEXT("Handwraps"));
    const Finish Glove = Hard ? Steel : Wrap ? Flax : Mitts ? Hide : Gloves.Worn() ? Leather : Rawhide;
    const Finish Lining = Hard ? BlueSteel : Wrap ? Rawhide : Hide;
    const Finish Edge = Binding(Gloves);

    // Local to GuardForearm, with its grip placed on the pole when fishing.
    V B = V::ZeroVector, F(-8, 21, 34);
    Body.OffHand.Oval(B, V(12, 13, 13), Wool);
    Body.OffHand.Stem(B, F, 13, 8, Lining);
    Band(Body.OffHand, B, F, .28, 14, 3.5, Hard ? Edge : Glove);
    Band(Body.OffHand, B, F, .67, 11, 3, Glove);
    Body.LeftGlove.Oval(B, V(10, 11, 12), Lining, 10);
    for (int I = 0; I < 4; I++)
    {
        V Finger(-5, 6. - I * 3.8, 4.3 + I * 1.2);
        Body.LeftGlove.Oval(Finger, V(6, 3.1, 6), Glove.Shade(.79 + I * .08));
    }
    Body.LeftGlove.Stem(V(-8, -8, 0), V(-9, 4, 4), 4.5, 4, Glove);
    Body.LeftGlove.Oval(V(-9, 4, 4), V(4, 4, 4), Glove);

    Body.Arm.Oval(-Up * 46, V(13, 13, 13), Gear.Armor.Worn() ? BlueSteel : Wool, 10);
    for (int I = 0; I < 3; I++)
        Band(Body.Arm, B, -Up * 47, .44 + .12 * I, 16 - I * .4, 2, I == 1 ? Leather : Wool);
    const V Hand(0, 48, 0);
    Mesh &Cuff = Body.Vambrace;
    Cuff.Stem(B, Hand, 13, 8, Lining, 12);
    if (Hard)
    {
        // Overlapping shell plates flare away from the wrist.
        for (int I = 0; I < 3; ++I)
        {
            double R = 19 - 2.5 * I;
            V Q(0, 9 * I, 0);
            Cuff.Loft({{Q, R, R}, {Q + Forward * 3, R + .5, R + .5}, {Q + Forward * 12, R - 4, R - 4}},
                      I ? Steel : BlueSteel, 12, true);
            Band(Cuff, Q, Q + Forward * 12, .08, R + .9, 1.3, Edge);
        }
        Repousse(Cuff, V(-16, 9, 0), 5, BlueSteel, Edge,
                 {{-17, 5}, {-10, 12}, {5, 9}, {17, 0}, {4, -9}, {-13, -11}});
        if (Ornate(Gloves))
        {
            Pin(Cuff, V(-21, 5, 0), Edge, 4.6);
            Pin(Cuff, V(-24, 5, 0), Stone(Gloves), 2.7);
        }
    }
    else if (Mitts)
    {
        Band(Cuff, B, Hand, .23, 16, 8, Leather);
        Band(Cuff, B, Hand, .45, 16, 6, Flax);
        for (int I = 0; I < 6; ++I)
            Cuff.Oval(V(-14 * cos(I * .6), 22, 14 * sin(I * .6)), V(5, 6, 6), Flax.Shade(.77 + .14 * (I % 2)),
                      6);
        Band(Cuff, B, Hand, .07, 17, 2, Edge);
        Body.RightGlove.Oval(B, V(12, 14, 13), Leather, 10);
    }
    else if (Gloves.Is(TEXT("Gloves")))
    {
        Cuff.Stem(B + Forward * 2, Hand * .66, 17, 11, Leather, 14);
        Band(Cuff, B, Hand, .08, 18, 2, Hide);
        Band(Cuff, B, Hand, .52, 14, 2, Rawhide);
        Repousse(Cuff, V(-14, 11, 0), 3, Leather, Hide, {{-10, -9}, {4, -7}, {12, 0}, {5, 7}, {-9, 10}});
        Pin(Cuff, V(-18, 7, 0), Edge, 2.4);
    }
    else
    {
        for (int I = 0; I < (Wrap ? 5 : 3); I++)
            Band(Cuff, B, Hand, .08 + (Wrap ? .122 : .21) * I, 15 - I * (Wrap ? .82 : 1.6), Wrap ? 2.4 : 3.6,
                 Glove.Shade(.69 + .27 * (I % 2)));
        if (Wrap)
            Cuff.Stem(V(-14, 3, -7), V(-12, 23, 7), 2.3, 2.1, Flax);
    }
    // Higher-grade soft gloves have a worked silver keeper across the
    // wrist. Leave its signet on the hand free for the equipped ring.
    if (!Hard && Ornate(Gloves))
    {
        V Keeper(-13, 27, 0);
        Repousse(Cuff, Keeper, 3.6, BlueSteel, Edge, {{-5, 5}, {0, 8}, {5, 4}, {5, -5}, {0, -8}, {-5, -4}});
        Pin(Cuff, Keeper + Front * 4, Stone(Gloves), 3.4);
        if (Masterwork(Gloves))
            Vane(Cuff, Keeper + V(-1, 0, 3), Keeper + V(-7, -24, 12), 4.2, Gilt, Silver);
    }
    Band(Cuff, B, Hand, .655, 12, 2.1, Gloves.Worn() ? Edge : Hide);
    Body.RightGlove.Oval(B, V(11, 13, 11), Lining);
    for (int I = 0; I < 4; I++)
    {
        V P(-7, -7 + 5 * I, 0);
        Body.RightGlove.Stem(P - Up * 6, P + Up * 4, 3.3, 3.2, Glove);
        Body.RightGlove.Oval(P + Up * 4, V(4, 3.4, 4), Glove);
    }
    Body.RightGlove.Stem(V(-8, -6, 6), V(-8, 6, 8), 4, 3.5, Glove);
    Signet(Body.RightGlove, Gear.Ring);
}

void Collar(Mesh &Chest, const Outfit &Gear)
{
    for (int I = 0; I < 3; I++)
        Chest.Loft({{{0, 8, 181. + I * 6}, 37. - I * 4, 31. - I * 3},
                    {{0, 10, 185. + I * 6}, 38. - I * 4, 32. - I * 3},
                    {{0, 9, 188. + I * 6}, 35. - I * 4, 30. - I * 3}},
                   I == 1 ? Under : Wine, 22, false, .065);
    const Piece &Amulet = Gear.Amulet;
    V Clip(-33, 31, 190);
    Chest.Oval(Clip, V(5, 6, 6), Amulet.Worn() ? Binding(Amulet) : Leather, 8);
    if (!Amulet.Worn())
        return;
    const Finish Edge = Binding(Amulet);
    V P(-37, 37, 174);
    Chest.Stem(Clip, P, 1.6, 1.6, Edge, 6);
    Chest.Stem(V(0, 36, 193), P, 1.6, 1.6, Edge, 6);
    if (Amulet.Is(TEXT("Necklace")))
    {
        for (int I = -1; I <= 1; ++I)
        {
            V Gem = P + V(3 * I, 6 * I, 5 * I * I);
            Pin(Chest, Gem, Edge, 5);
            Pin(Chest, Gem + Front * 3, Stone(Amulet), 3.6);
        }
    }
    else if (Amulet.Is(TEXT("Pendant")))
        Jewel(Chest, P, 6, 12, Stone(Amulet), Edge);
    else if (Amulet.Is(TEXT("Talisman")))
    {
        Chest.HornCurve(P + Up * 7, P + V(-2, 8, -14), P + V(-2, -5, -14), 7, Flax);
        Chest.Stem(P + Up * 4, P + Up * 9, 7, 6, Edge);
        Pin(Chest, P + Front * 6, Stone(Amulet), 3);
    }
    else
    {
        Chest.Oval(P, V(5, 9, 10), Edge, 9);
        Chest.Oval(P + Front * 3, V(4, 7, 8), BlueSteel, 8);
        Chest.Oval(P + Front * 6, V(3, 4.5, 5.7), Stone(Amulet), 8);
    }
}
} // namespace

Traveler::Traveler(const Outfit &Gear)
{
    Leg(RearBoot, RearShin, -1, Gear.Boots);
    Leg(LeadBoot, LeadShin, 1, Gear.Boots);
    Tassets(Legs, Gear.Armor);
    Jerkin(Chest, Gear.Armor, Gear.Ring);
    Mantlet(Shoulder, Chest, Gear.Armor);
    Arms(*this, Gear);
    Head(Headgear, Gear.Helmet);
    Collar(Chest, Gear);
    Mantle(Cape, Gear.Armor);
    Blade(Weapon, Gear.Weapon);
}
} // namespace Meadow

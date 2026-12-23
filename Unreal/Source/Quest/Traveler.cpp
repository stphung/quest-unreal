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

// A rolled edge follows the actual calf axis. Let the pelt dip in front
// of the instep and turn back into the leg at the seam.
void BootFold(Mesh &M, V Center, V Axis, double Radius, double Half, double Slant, Finish Dye, Finish Lip)
{
    const V Along = Front ^ Axis, Out = Axis ^ Along;
    auto Edge = [&](int I, double T, double Extra) {
        const double A = I * UE_DOUBLE_PI / 14;
        const V Radial = Out * cos(A) + Along * sin(A);
        return Center + Radial * (Radius + Extra) +
               Axis * (Slant * sin(A) + Half * (T + .14 * cos(2 * A - .74)));
    };
    for (int I = 0; I < 28; ++I)
    {
        const V N = Edge(I, 0, 0) - Center;
        auto Fold = [&](double T, double R, double Next, double Outer, Finish Paint) {
            M.Quad(Edge(I, T, R), Edge(I + 1, T, R), Edge(I + 1, Next, Outer),
                   Edge(I, Next, Outer), Paint, N);
        };
        Fold(-1, -2, -.64, .55, Dye.Shade(.48));
        Fold(-.64, .55, .63, 1, Dye);
        Fold(.63, 1, 1, .58, Lip);
        Fold(1, .58, 1.02, -3, Dye.Shade(.58));
    }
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
    const V Axis = (Knee - Ankle).GetSafeNormal();
    auto Calf = [&](double T) { return FMath::Lerp(Ankle, Knee, T); };
    const bool Riding = Boots.Worn() && !Plated && !Shoe;
    // The imported trousers already have a rounded knee. Keep a second
    // surface off the joint as it flexes and tuck the gaiter into the boot.
    if (Plated || Riding)
        Shin.Loft({{Calf(.01), 10, 10}, {Calf(.17), 12, 12}, {Calf(.47) - Forward, 15.8, 16},
                   {Calf(.64) - Forward, 16.6, 16.6}, {Calf(.8), 15, 15}, {Calf(.86), 11, 11}},
                  Plated ? BlueSteel : Casing, 14);
    // Turn a thin welt over the sole. The toe and sole stay on the foot
    // while the gaiter and buckle follow the shin.
    Sole.Loft({{B + V(0, 11, 3), 14.45, 27.2 + Point}, {B + V(0, 11, 4.8), 14, 27 + Point}},
              Plated ? BlueSteel : Leather);
    if (!Plated)
    {
        Sole.Loft({{B + V(0, 23, 4), 13.7, 15.6}, {B + V(0, 22, 8), 13.6, 16.2},
                   {B + V(0, 18, 13.8), 11.6, 13}}, Shoe ? Rawhide : Casing.Shade(1.35));
        V Clasp = Calf(.15) + V(-15.4, 1, 0);
        if (Riding)
        {
            BootFold(Shin, Calf(.71), Axis, 18.5, 7.6, 3.3, Hide, Rawhide);
            Repousse(Shin, Calf(.49) + V(-16, -3, 0), 3, Leather, Hide,
                     {{-9, 16}, {8, 11}, {6, -9}, {-1, -14}, {-8, -5}});
            Pin(Shin, Calf(.69) + V(-20, 4, 0), Edge, 2.4);
            if (Ornate(Boots))
                Jewel(Shin, Calf(.72) + V(-20, -4, 0), 4, 5.4, Stone(Boots), Edge);
        }
        else if (Shoe)
        {
            BootFold(Shin, Calf(.32), Axis, 15, 5.9, -4.5, Flax.Shade(.7), Flax);
            BootFold(Shin, Calf(.49), Axis, 16.5, 5.8, 4, Flax.Shade(.89), Flax);
            BootFold(Shin, Calf(.66), Axis, 16.6, 4.4, -2.7, Leather, Rawhide);
        }
        else
        {
            BootFold(Shin, Calf(.28), Axis, 14, 6.6, 3.3, Hide, Leather);
            BootFold(Shin, Calf(.48), Axis, 16, 5.4, -4, Leather, Rawhide.Shade(.75));
            Repousse(Shin, Calf(.41) + V(-16, -3, 0), 2.3, Hide, Leather,
                     {{-6, 7}, {5, 5}, {4, -6}, {-2, -10}, {-6, -4}});
        }
        BootFold(Shin, Calf(.14), Axis, 14.4, 4.4, -1.7, Hide, Boots.Worn() ? Edge : Leather);
        if (Shoe && Masterwork(Boots))
            Vane(Shin, Clasp, Clasp + V(-1, -24, 12), 5.5, Leather, Gilt);
        if (Shoe && Ornate(Boots))
            Jewel(Shin, Clasp + Front, 4.7, 5.8, Stone(Boots), Edge);
        else
            Pin(Shin, Clasp + Front, Boots.Worn() ? Edge : Bronze, Boots.Worn() ? 2.8 : 1.8);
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
    BootFold(Shin, Calf(.13), Axis, 14.8, 4.6, -2, Midnight, Sabaton || Wind ? Edge : Bronze);
    BootFold(Shin, Calf(.56), Axis, 16.8, 3.6, 2.2, Hide, Leather);
    const V Guard = Calf(.48) + V(-15, 3, 0);
    const double Rake = (Knee.Y - Ankle.Y) * .39;
    Repousse(Shin, Guard, 5.5, Casing, Edge,
             {{-12 + Rake, 18}, {4 + Rake, 21}, {14 + Rake, 17}, {10 - Rake, -11},
              {4 - Rake, -21}, {-5 - Rake, -17}, {-10, -1}});
    // The chased arris picks out the forward plane of the greave.
    Shin.Tri(Guard + V(-5.8, 1, 0), Guard + V(-4.7, 6, 6), Guard + V(-2.7, 4 - Rake, -17),
             Wind ? Gilt : Silver.Shade(.79), Front);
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

// Each loop turns into shadow where it ducks behind the row above it.
// The offset courses leave a dark central eye in each link at game scale.
void MailLink(Mesh &M, V P, double R, Finish Dye)
{
    auto At = [&](int I, double Size) {
        const double A = I * UE_DOUBLE_PI / 4;
        return P + V(-.62 * cos(A), R * Size * sin(A), -R * Size * .94 * cos(A));
    };
    for (int I = -3; I < 4; ++I)
    {
        const float Light = I < -1 ? .54f : I <= 0 ? 1.16f : I == 1 ? .81f : .34f;
        M.Quad(At(I, 1.), At(I + 1, 1.), At(I + 1, .53), At(I, .53), Dye.Shade(Light), Front);
    }
}

// A dark, curved foundation carries the short mail curtain. Both the
// scalloped hem and the rings round the same cylinder at the outside edge.
void MailFall(Mesh &M, V P, int Columns, int Rows, double R, double Drape, Finish Edge)
{
    auto Surface = [&](double U, double H) {
        const double Arch = U * U, T = H / (Rows * R);
        return P + V(4.5 * Arch + T * Drape, U * (Columns + .26) * R - T * 1.8, H + Arch * R * .8);
    };
    const double Height = R * (.67 * (Rows - 1) + .97);
    for (int I = 0; I < 8; ++I)
    {
        const double U = I * .25 - 1, W = U + .25;
        auto Strip = [&](double A, double B, Finish Dye) {
            M.Quad(Surface(U, A), Surface(W, A), Surface(W, B), Surface(U, B), Dye, Front);
        };
        Strip(-Height - 1.8, -Height, Edge.Shade(.66));
        Strip(-Height, Height, Midnight.Shade(.61));
    }
    for (int J = 0; J < Rows; ++J)
    {
        const int N = Columns - J % 2;
        for (int I = 0; I < N; ++I)
        {
            const double U = (2. * I - N + 1) / (Columns + .26);
            const V Q = Surface(U, (2. * J + 1 - Rows) * R * .67);
            const float Light = (.84 - .46 * U * U) * (J == Rows - 1 ? .48 : 1.);
            MailLink(M, Q + Front * (1.1 + .32 * (J % 2)), R * 1.06,
                     (J % 2 ? Steel : Silver.Shade(.57)).Shade(Light));
        }
    }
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
        // A chased circlet, with three swept leaves rising out of each
        // temple. Their roots follow the brow rather than standing on it.
        const bool High = Masterwork(Helmet);
        const Finish Pale = High ? Frost : Gilt.Shade(1.42);
        M.Loft({{{0, 12, 219}, 24.5, 33}, {{0, 11, 222}, 25.5, 35},
                {{0, 10, 228}, 25.3, 34.6}, {{0, 10, 231}, 24, 33}}, Bronze, 18);
        M.Loft({{{0, 11, 220}, 25, 34}, {{0, 11, 222.5}, 26, 35.3}}, Gilt, 18);
        M.Loft({{{0, 10, 228}, 25.7, 35}, {{0, 10, 230}, 25, 34}}, Pale, 18);
        for (int S : {-1, 1})
        {
            auto Leaf = [&](V Root, V Bend, V Tip, double Width, double Turn) {
                const V N(S * cos(Turn), sin(Turn), 0), Side(-S * sin(Turn), cos(Turn), 0);
                const V Peak = Bend + N * 4.8, Base = Root + N * 3;
                for (int D : {-1, 1})
                {
                    V A = Root + Side * (D * Width), B = Bend + Side * (D * Width * .57);
                    V C = FMath::Lerp(A, Base, .26), E = FMath::Lerp(B, Peak, .39);
                    Finish Face = D > 0 ? Gilt : Bronze.Shade(.86);
                    M.Quad(A, B, E, C, D > 0 ? Pale : Gilt, N);
                    M.Tri(B, Tip, E, Pale, N);
                    M.Quad(C, E, Peak, Base, Face, N);
                    M.Tri(E, Tip, Peak, Face.Shade(1.22), N);
                    M.Quad(Base - N * 5, A, B, Bend, Bronze.Shade(.48), -N);
                    M.Tri(Bend, B, Tip, Bronze, -N);
                }
            };
            Leaf(V(S * 21, -4, 225), V(S * 23, -19, 230), V(S * 18, -40, 244), 12, -.48);
            Leaf(V(S * 25, 9, 224), V(S * 26, 5, 239), V(S * 23, -15, High ? 266 : 258), 12, 0);
            Leaf(V(S * 18, 34, 223), V(S * 19, 33, 236), V(S * 15, 26, High ? 255 : 250), 13, .77);
        }
        Repousse(M, V(-26, 11, 226), 5, Midnight, Gilt, {{-17, 1}, {-9, 5}, {-4, 14}, {5, 8},
                                                       {15, 3}, {10, -1}, {2, -10}, {-6, -4}});
        Jewel(M, V(-31, 12, 227), 5.1, 8.8, Stone(Helmet), Pale);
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
    const double End = Weapon.BladeEnd();
    const double Pommel = Spear ? -62 : Great ? -36 : -22;
    M.Stem(Axis * Pommel, Axis * 24, 3.8, 3.6, Leather);
    M.Stem(Axis * (Pommel - 7), Axis * (Pommel - 1), 2.6, 5.7, Edge, 6);
    M.Stem(Axis * (Pommel - 1), Axis * (Pommel + 5), 5.7, 4, Worn ? BlueSteel : Hide, 6);
    M.Stem(Axis * (Pommel + 4), Axis * (Pommel + 6), 4.1, 4.2, Edge, 6);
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
            const V Center = Axis * H;
            const double Rise = Fine ? 6. : Dagger ? 2. : -3.;
            // Sweep the upper and lower bevels into a hooked quillon.
            const V Tip = Center + Side * Span + Up * (Rise + (Fine ? 8 : 0));
            const V Elbow = Center + Side * (Span * .68) + Up * Rise * .5;
            for (int D : {-1, 1})
            {
                const V N(D, 0, 0);
                const V Root = Center + N * (Worn ? 5.4 : 4.), Ridge = Elbow + N * 4;
                for (int K : {-1, 1})
                {
                    const V A = Center + Up * (K * (Worn ? 6. : 3.8));
                    const V B = Elbow + Up * (K * (Worn ? 4.2 : 3.2));
                    const V C = Center + Side * (Span - (K > 0 ? 4 : 0)) + Up * (Rise + K * 4);
                    Finish Face = K > 0 ? Edge.Shade(1.28) : (Fine ? BlueSteel : Edge.Shade(.64));
                    M.Quad(A, B, Ridge, Root, Face, N);
                    M.Tri(B, C, Ridge, Face, N);
                    M.Tri(C, Tip, Ridge, K > 0 && Fine ? Silver : Edge, N);
                }
            }
            if (Fine)
                Vane(M, Center, Center + Side * (Span + 3) - Up * 6, 4.3, BlueSteel, Edge);
        }
        // Grind a recessed fuller between the flats while preserving the
        // profile and strike point of the original blade.
        V Toe = Axis * End;
        V Root = Side * (W * (Worn ? .59 : .85)) + Axis * H;
        V Heel = Side * W + Axis * (H + (Spear ? 10 : 7));
        V Notch = Side * (W * (Dagger ? .72 : .82)) + Axis * (H + (Spear ? 14 : 15));
        V Shoulder = Side * W * (Dagger ? .56 : .71) + Axis * (End - (Dagger || Spear ? 13 : 23));
        for (int D : {-1, 1})
        {
            V N(D, 0, 0);
            const Finish Flat = (S > 0 ? Steel.Shade(.65) : Steel.Shade(1.41)).Shade(Worn ? 1 : .62);
            const Finish Grind = Worn ? Silver : Steel;
            const V Profile[] = {Root, Heel, Notch, Shoulder};
            const double Thickness[] = {3.4, 3.6, 3.4, 2.1};
            auto At = [&](int I, double Breadth, double Depth) {
                const V Center = Axis * Profile[I].Z;
                return FMath::Lerp(Center, Profile[I], Breadth) + N * Thickness[I] * Depth;
            };
            auto Strip = [&](double A, double B, double C, double E, Finish Dye) {
                for (int I = 0; I < 3; ++I)
                    M.Quad(At(I, A, B), At(I, C, E), At(I + 1, C, E), At(I + 1, A, B),
                           Dye.Shade(I ? 1. : .74), N);
                M.Tri(At(3, A, B), At(3, C, E), Toe, Dye.Shade(1.12), N);
            };
            Strip(0, .59, .14, .62, Fine ? Midnight : BlueSteel.Shade(.74));
            Strip(.14, .62, .26, 1., Fine ? Edge : S > 0 ? Grind : BlueSteel);
            Strip(.26, 1., .74, .64, Flat);
            Strip(.74, .64, 1., 0., Grind);
        }
    }
    if (!Worn)
        return;
    const V Socket = Axis * H;
    Repousse(M, Socket + Front * 4, 3.4, BlueSteel, Edge,
             {{-10, 2}, {-4, 7}, {0, 10}, {4, 7}, {10, 2}, {6, -5}, {0, -7}, {-6, -5}});
    Jewel(M, Socket + Front * 7.4, 4.4, 5.4, Stone(Weapon), Edge);
    if (Masterwork(Weapon) && !Spear)
        for (int S : {-1, 1})
            Vane(M, V(-4, 0, H + 5), V(-4, S * W * .63, H + (Dagger ? 16 : 29)), 2.6, Gilt, Silver);
}

// Broad, fluted scales. Root each plate in the row above and throw the
// lower point outward over the next course, with a blackened return edge.
void Scales(Mesh &M, V P, bool Shoulder, Finish Lip)
{
    const double H = Shoulder ? 10.1 : 8.85;
    const Finish Glaze(0x48948b, .59, .34), Turn(0x91c0ac, .55, .41);
    for (int J = 0; J < 3; ++J)
    {
        const double W = Shoulder ? H : 7.35 + J * 1.1;
        const int Count = Shoulder && J ? 3 : 2;
        for (int I = 0; I < Count; ++I)
        {
            const double Lane = I - .5 * (Count - 1), Arch = Lane * Lane;
            const double Sweep = Shoulder ? 2.6 : -.8;
            V Q = P + V(2.25 * Arch - J * 2.8, Lane * W * 2.03 - Sweep * J,
                        H * J * 1.38 + 3 * Arch - 1.8 * Lane);
            // Follow the flare of the skirt when viewed on the turn.
            auto At = [&](double X, double Y, double Z) {
                const double Drape = Shoulder ? 0. : .36 * (Q.Z + Z - P.Z);
                return Q + V(X + Drape, Y, Z);
            };
            const V Root = At(1, -.19 * W, .97 * H);
            const V Mid = At(-3.8, .01 * W, -.01 * H);
            const V Bend = At(-4.7, .12 * W, -.72 * H);
            const V Tip = At(-3.5, .18 * W, -1.38 * H);
            for (int S : {-1, 1})
            {
                const V A = Root + V(1, W * S * .83, -.14 * H);
                const V B = At(.8, W * S, .06 * H);
                const V C = At(-1.1, W * (.82 * S + .08), -.74 * H);
                const V D = FMath::Lerp(A, Root, .23) + Front * .65;
                const V E = FMath::Lerp(B, Mid, .18) + Front * .85;
                const V F = FMath::Lerp(C, Bend, .23) + Front * .9;
                Finish Face = (S > 0 ? Teal.Shade(.49) : Glaze).Shade(.88 + .12 * J - .15 * Arch);
                M.Quad(Root, D, E, Mid, Face.Shade(.63), Front);
                M.Quad(Mid, E, F, Bend, Face, Front);
                M.Tri(Bend, F, Tip, Face.Shade(1.26), Front);
                M.Quad(A, D, E, B, Midnight, Front);
                M.Quad(B, E, F, C, S > 0 ? BlueSteel : Turn, Front);
                M.Tri(C, F, Tip, J == 0 ? Lip : Turn.Shade(.77), Front);
                const V Back(2.5, 0, -2.65), N = Forward * S - Up;
                M.Quad(A, B, B + Back, A + Back, Ink, N);
                M.Quad(B, C, C + Back, B + Back, Ink, N);
                M.Quad(C, Tip, Tip + Back, C + Back, Ink, N);
            }
        }
    }
}

void Mantlet(Mesh &Shoulder, const Piece &Armor)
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
    // Both shoulders use this same local cap on their respective arm.
    Shoulder.Loft({{P + V(0, 4, -19), W * .87, W + 2},
                   {P + V(0, 1, -10), W, W + 5},
                   {P + V(0, -1, 3), W, W + 6},
                   {P + V(0, -6, W * .72), W * .76, W + 2},
                   {P + V(4, -10, W - .5), W * .32, W * .65}},
                  Cap, 14);
    Shoulder.Loft({{P + V(0, 2, -18), W + 1, W + 4}, {P + V(0, 1, -13), W + 2, W + 6}},
                  HideArmor ? Hide : BlueSteel, 12);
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
            {
                V Stud = A + V(-4, 15 * I, -4);
                Pin(Shoulder, Stud, Hide, 2.7);
                Pin(Shoulder, Stud + Front, Edge, 1.75);
            }
            // Leave the bottom band dark where the next fold covers it.
            if (J)
                for (int I = -2; I <= 2; ++I)
                {
                    V Stitch = A + V(-4.3 + .21 * I * I, I * 5., -7);
                    Shoulder.Stem(Stitch - Forward * 1.4, Stitch + Forward, .68, .62, Rawhide, 5);
                }
        }
        if (Fine)
            Jewel(Shoulder, Boss + V(-10, -5, 2), 6, 9, Stone(Armor), Bronze);
        return;
    }
    if (Chain)
    {
        MailFall(Shoulder, Boss + V(-4, 0, -14), 5, 4, 4.35, 2, Edge);
        Repousse(
            Shoulder, Boss + V(-5, -3, 6), 6, BlueSteel, Edge,
            {{-28, -3}, {-25, 9}, {-12, 16}, {4, 15}, {19, 9}, {27, -1}, {24, -7}, {6, -14}, {-14, -10}});
        Repousse(Shoulder, Boss + V(-10, -6, 14), 3.6, Steel, Edge,
                 {{-23, 3}, {-13, 8}, {3, 7}, {15, 3}, {24, -4}, {12, -2}, {-6, -3}, {-19, -6}});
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
        Repousse(Shoulder, Boss + V(0, -2, -5), 3, Ink, Midnight,
                 {{-31, 14}, {-21, 22}, {10, 18}, {27, 9}, {25, -11}, {5, -21}, {-17, -19}, {-30, -7}});
        Scales(Shoulder, Boss + V(-3, 2, -18), true, Edge);
        Repousse(Shoulder, Boss + V(-12, -6, 13), 5.4, Teal.Shade(1.35), Edge,
                 {{-35, 3}, {-32, 10}, {-20, 13}, {-6, 12}, {10, 7}, {31, -5}, {18, -8}, {0, -6}, {-21, -8}});
        Shoulder.Tri(Boss + V(-18, -6, 13), Boss + V(-15, -27, 17), Boss + V(-15, -25, 22),
                     Finish(0x77b7a3, .54, .39), Front);
        if (Fine)
            Vane(Shoulder, Boss + V(-12, -11, 12), Boss + V(-9, -40, 32), 8, Teal, Edge);
        if (High)
            Vane(Shoulder, Boss + V(-12, -3, 15), Boss + V(-9, -25, 38), 7, Steel, Gilt);
        Jewel(Shoulder, Boss + V(-18, -5, 14), 5.4, 7.3, Stone(Armor), Edge);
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
    const V PlateTip = Boss + V(-15.4, -6, 11);
    Shoulder.Tri(PlateTip, PlateTip + V(3, -27, 10), PlateTip + V(2.2, -10, 10),
                 Divine ? Gilt : Silver, Front);
    // A turned steel lip and recessed fasteners on the exposed lower lame.
    for (int S : {-1, 1})
        Pin(Shoulder, Boss + V(-4, 15 * S, -21), Edge, 1.8);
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
    const bool Bare = !Armor.Worn();
    auto Skirt = [Bare](double I, double T) {
        const double A = I * 2 * UE_DOUBLE_PI / Panels, X = cos(A), Y = sin(A);
        // Paired riding vents clear the lifted thighs while retaining
        // the long side hems and the split at centre front.
        const double Vent = FMath::Max(0., 1. - .5 * FMath::Abs(FMath::Abs(I - 9.) - 5.5));
        T *= 1. - .64 * Vent;
        const double Fold = 1 + .05 * T * sin(7 * A + .6);
        const double Drop = 37 + 20 * X * X + 6 * sin(3 * A);
        // Keep the rigid fittings on their original seat. Only the
        // exposed wool and the free front split billow over the thigh.
        const double Loose = Bare ? 1. : FMath::SmoothStep(.075, .43, Y);
        const double Ease = Loose * (1 - (1. - T) * (1. - T) * (1. - T));
        const double Drape = Loose * 5.7 * sin(UE_DOUBLE_PI * T);
        // Bow the inner edge of each vent over the raised knee. Taper
        // this out at both the long side seam and the centre front.
        const double Gusset = Ease * FMath::SmoothStep(.55, .70, Y) * (1 - FMath::SmoothStep(.77, .98, Y));
        const double Flare = .48 * Drape + 3.7 * Ease * FMath::Max(0., Y) + 4.4 * Gusset;
        const double Lift = 8.5 * Ease * Vent * (Bare ? 1. : FMath::SmoothStep(.34, .56, Y)) + 7.5 * Gusset;
        return V(X * (27 + 16 * T + Drape + 1.5 * Ease + Lift) * Fold,
                 Y * (26 + 15 * T + Flare) * Fold - T * 7 + 3.5 * Ease, 133 - (Drop - 6 * Gusset) * T);
    };
    for (int K = 0; K < Panels * 2; ++K)
    {
        const int I = K / 2;
        const double First = K * .5, Next = First + .5;
        if (I == 8 || I == 9)
            continue;
        auto Dye = I > 10 && I < 15 ? Under : Coat;
        const V N = Skirt(First, 0) + Skirt(Next, 0) - Up * 266;
        auto Panel = [&](double A, double B) {
            Legs.Quad(Skirt(First, A), Skirt(Next, A), Skirt(Next, B), Skirt(First, B),
                      Dye.Shade(.91 + .16 * sin(1.25 * I)), N);
        };
        Panel(0, .34);
        Panel(.34, .62);
        Panel(.62, .94);
        Legs.Quad(Skirt(First, .94), Skirt(Next, .94), Skirt(Next, 1), Skirt(First, 1),
                  Armor.Worn() ? Leather : Coat.Shade(.61), N);
    }
    if (Bare)
    {
        auto Seam = [&](double T) { return Skirt(19.7 - 2.7 * T, .52 + .375 * T) + Front; };
        Legs.Stem(Seam(0), Seam(.5), 1.4, 1.3, Coat.Shade(.54), 5);
        Legs.Stem(Seam(.5), Seam(1), 1.3, 1.2, Coat.Shade(.54), 5);
        for (int I = 0; I < 3; ++I)
        {
            const V Q = Seam(.22 + .27 * I) + Front * 1.4;
            Legs.Stem(Q - Forward * 3, Q + Forward * 2 + Up * 2, .82, .65, Rawhide, 5);
        }
        return;
    }
    V Hip(-40, -5, 103);
    if (Scale)
    {
        Legs.Quad(Hip + V(-4, -13, -20), Hip + V(-4, 13, -20),
                  Hip + V(7, 19, 20), Hip + V(7, -17, 20), Midnight, Front);
        Scales(Legs, Hip + V(-3.6, -1, -12), false, Edge);
    }
    else if (Chain)
    {
        MailFall(Legs, Hip + V(-3.4, 0, -2), 4, 7, 4.05, 6.2, Edge);
        Repousse(Legs, Hip + V(-1.6, -1, 13), 3, Leather, Hide,
                 {{-17, 2}, {11, 8}, {17, 6}, {16, -1}, {-13, -6}});
        for (int S : {-1, 1})
            Pin(Legs, Hip + V(-4.3, 12 * S, 13 + S * 2), Edge, 1.9);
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
    // A narrow ferrule on the third curled finger, independent of the
    // glove's wrist clasp. The divine knot is echoed on the belt.
    const V P(-10, 1, -2.35);
    const double R = Ring.Is(TEXT("Band")) ? 2.05 : 1.37;
    M.Stem(P + V(3, -R, -.4), P + V(3, R, .4), 3.3, 3.3, Edge, 6);
    if (Ring.Is(TEXT("Circle")) || Ring.Is(TEXT("Loop")))
    {
        const double Radius = Ring.Is(TEXT("Circle")) ? 3.65 : 2.65;
        Pin(M, P, Edge, Radius);
        Pin(M, P + Front * 1.65, Stone(Ring), Radius * .63);
    }
    else if (Mighty)
    {
        Repousse(M, P, 2.5, Midnight, Gilt, {{-6, 4}, {0, 6}, {6, 4}, {6, -4}, {0, -6}, {-6, -4}});
        Jewel(M, P + Front * 2.6, 4, 5, Storm, Gilt);
    }
    else
        Jewel(M, P + Front, 2.6, 3.1, Stone(Ring), Edge);
}

// The hilt and rod run along local Z at the wrist origin. Stack four
// curved fingers across the shaft and close the thumb over the index.
void Fist(Mesh &M, bool Right, bool Hard, bool Mitts, Finish Glove, Finish Lining)
{
    const double S = Right ? -1. : 1.;
    M.Loft({{{0, -4, -10.5}, 6, 6}, {{0, -3, -6}, 8.7, 8.4},
            {{0, -3, 5}, 9, 8.4}, {{0, -3, 10}, 7.4, 7.3}}, Lining, 10);
    if (Mitts)
    {
        M.Loft({{{0, 2, -11}, 6, 6}, {{0, 2, -7}, 10, 9},
                {{0, 3, 6}, 10.4, 9}, {{0, 2, 10.4}, 8, 7}}, Leather, 10);
        M.HornCurve(V(-8, -3, 7), V(-14, 6, -4), V(-6, 9, -8), 1.45, Rawhide);
    }
    else
    {
        for (int I = 0; I < 4; ++I)
        {
            const double Z = 7.2 - 4.8 * I, R = I == 3 ? 2.25 : 2.56;
            const V Root(S * 6.7, -5.2, Z - .45), Knuckle(S * 7.2, 3.6 - I * .46, Z);
            const V Curl(S * 3.7, 8.5 - I * .41, Z + .37);
            const V End = Right ? V(5., 6.1, Z + .25) : V(-7, 4.3 - I * .36, Z + .21);
            Finish Pad = Glove.Shade(.95 - .084 * I);
            M.Stem(Root, Knuckle, R * 1.1, R, Pad, 6);
            M.Stem(Knuckle, Curl, R, R, Pad.Shade(.85), 6);
            M.Oval(Knuckle, V(R * 1.19, R * 1.13, R), Hard ? Silver : Pad, 6);
            M.Stem(Curl, End, R, R * .9, Pad.Shade(.77), 6);
            M.Oval(Curl, V(R, R * 1.15, R), Pad, 6);
            M.Oval(End, V(R, R, R), Pad.Shade(.8), 6);
            if (!Right)
            {
                const V PadTip(-7.5, -.9 - I * .62, Z - .6);
                M.Stem(End, PadTip, R, R * .92, Pad, 6);
                M.Oval(PadTip, V(R, R, R), Pad, 6);
            }
        }
    }
    const V Thumb(-6.3, -7, 5), Joint(-10.1, -.5, 7.6);
    const V Tip = Right ? V(-9, 5.4, 3.7) : V(-9, 3.6, 4.5);
    M.Stem(Thumb, Joint, 4.4, 3.5, Glove, 7);
    M.Oval(Joint, V(3.6, 3.9, 3.6), Glove, 7);
    M.Stem(Joint, Tip, 3.5, 3.1, Glove, 7);
    M.Oval(Tip, V(3.35, 3.15, 3.15), Hard ? Silver : Glove, 7);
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
    Fist(Body.LeftGlove, false, Hard, Mitts, Glove, Lining);

    Body.Arm.Oval(-Up * 46, V(13.9, 13.9, 13.9), Gear.Armor.Worn() ? BlueSteel : Wool, 10);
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
            Jewel(Cuff, V(-21, 6, 0), 3.5, 4.5, Stone(Gloves), Edge);
        }
    }
    else if (Mitts)
    {
        Band(Cuff, B, Hand, .23, 16, 8, Leather);
        Band(Cuff, B, Hand, .45, 16.8, 5.4, Flax.Shade(.69));
        for (int I = 0; I < 16; ++I)
        {
            auto Tuft = [](double A, double Radius, double Length) {
                double Angle = A * UE_DOUBLE_PI / 8;
                return V(-Radius * cos(Angle), Length, Radius * sin(Angle));
            };
            V A = Tuft(I, 17.4, 26), Other = Tuft(I + 1, 17.4, 26);
            V Tip = Tuft(I + .22, 18.2, I % 2 ? 12 : 15), Peak = Tuft(I + .5, 19.5, 22);
            V Out = Peak - Forward * 22;
            Cuff.Tri(A, Other, Peak, Flax, Out);
            Cuff.Tri(A, Peak, Tip, Flax.Shade(.77), Out);
            Cuff.Tri(Other, Peak, Tip, Flax.Shade(1.03), Out);
        }
        Band(Cuff, B, Hand, .07, 17, 2, Edge);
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
        Repousse(Cuff, Keeper, 2.7, BlueSteel, Edge, {{-4, 4}, {0, 6}, {4, 3}, {4, -4}, {0, -6}, {-4, -3}});
        Jewel(Cuff, Keeper + Front * 2.8, 2.4, 3.2, Stone(Gloves), Edge);
        if (Masterwork(Gloves))
            Vane(Cuff, Keeper + V(-1, 0, 3), Keeper + V(-7, -24, 12), 4.2, Gilt, Silver);
    }
    Band(Cuff, B, Hand, .655, 12, 2.1, Gloves.Worn() ? Edge : Hide);
    Fist(Body.RightGlove, true, Hard, Mitts, Glove, Lining);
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
    const V Clip(-34.5, 27, 189);
    const Finish Edge = Amulet.Worn() ? Binding(Amulet) : Bronze;
    Repousse(Chest, Clip, 2.7, Amulet.Worn() ? BlueSteel : Hide, Edge,
             {{-6, 3}, {1, 5}, {6, 3}, {5, -3}, {-1, -6}, {-6, -3}});
    Pin(Chest, Clip + Front * 2.9, Edge, 1.75);
    if (!Amulet.Worn())
        return;
    const V P(-31, 34, 174), Bail = P + Up * 6;
    Chest.Stem(Clip - Up * 3, Bail, 1.48, 1.28, Edge, 6);
    Chest.Stem(V(0, 39, 191), Bail, 1.48, 1.28, Edge, 6);
    Chest.Stem(Bail, P + Up * 9, 2.1, 1.9, Edge, 6);
    if (Amulet.Is(TEXT("Necklace")))
    {
        Repousse(Chest, P + Up * 3, 2.6, Midnight, Edge,
                 {{-11, 4}, {0, 1}, {10, 4}, {9, -1}, {0, -6}, {-9, -1}});
        for (int S : {-1, 1})
            Jewel(Chest, P + V(-2, 7 * S, 4), 2.6, 3.3, Stone(Amulet), Edge);
        Jewel(Chest, P + Front * 3 - Up, 3.6, 6, Stone(Amulet), Edge);
    }
    else if (Amulet.Is(TEXT("Pendant")))
    {
        Repousse(Chest, P, 3, Midnight, Edge, {{0, 9}, {6, 3}, {0, -12}, {-6, 3}});
        Jewel(Chest, P + Front * 3 + Up, 3.6, 6.5, Stone(Amulet), Edge);
    }
    else if (Amulet.Is(TEXT("Talisman")))
    {
        Chest.HornCurve(P + Up * 5, P + V(-2, 9, -10), P + V(-3, -6, -13), 5.8, Flax);
        Chest.Stem(P + Up * 3, P + Up * 7, 6, 4.7, Edge);
        Jewel(Chest, P + V(-5.7, 0, 4), 2.6, 3.6, Stone(Amulet), Edge);
    }
    else
    {
        Repousse(Chest, P, 4, BlueSteel, Edge,
                 {{0, 9}, {7.8, 4}, {7, -4}, {0, -10}, {-7, -4}, {-7.8, 4}});
        Jewel(Chest, P + Front * 4, 4.6, 6.4, Stone(Amulet), Edge);
    }
}
} // namespace

Traveler::Traveler(const Outfit &Gear)
{
    Leg(RearBoot, RearShin, -1, Gear.Boots);
    Leg(LeadBoot, LeadShin, 1, Gear.Boots);
    Tassets(Legs, Gear.Armor);
    Jerkin(Chest, Gear.Armor, Gear.Ring);
    Mantlet(Shoulder, Gear.Armor);
    Arms(*this, Gear);
    Head(Headgear, Gear.Helmet);
    Collar(Chest, Gear);
    Mantle(Cape, Gear.Armor);
    Blade(Weapon, Gear.Weapon);
}
} // namespace Meadow

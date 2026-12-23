#include "MeadowMesh.h"
#include "QuestLandscapeBrush.h"

namespace Meadow
{
namespace
{
const V Up(0, 0, 1), Right(0, 1, 0), Front(-1, 0, 0);
const Finish Mortar(0x343247), Flagstone(0x67586a), Iron(0x364359, .48, .48), Brass(0xc38939, .46, .56);
const Finish Ash(0x453433), Flame(0xff972c, .74, 0, 3), Water(0x156682, .31, .03, .18);

void Archway(Mesh &M, V Center, int R, int H, Finish Paint, bool Gate)
{
    for (int S : {-1, 1})
    {
        V Root = Center + Right * S * R;
        for (int I = 0; I < 6; I++)
            M.Block(Root + Up * (H * (I + .5) / 6.), V(37, I == 0 || I == 5 ? 38 : 28, H / 12. - 1),
                    Paint.Shade(.75 + .15 * (I % 3)));
        for (int Z : {0, H})
            M.Block(Root + Up * Z, V(44, 43, 8), Paint);
    }
    for (int I = 0; I < 17; I++)
    {
        double A = (I + .5) * UE_DOUBLE_PI / 17;
        M.Block(Center + Up * H + V(0, cos(A), sin(A)) * R, V(40, I == 8 ? 47 : 35, R * .094),
                Paint.Shade(I % 2 ? 1.14 : .91), FRotator(0, 0, -FMath::RadiansToDegrees(A)));
    }
    if (Gate)
    {
        for (int I = -6; I <= 6; I++)
        {
            V B = Center + Right * I * R / 7.;
            M.Stem(B, B + Up * (H + R * sqrt(1. - I * I / 49.)), 5, 5, Iron);
        }
        for (int I : {1, 3, 5, 7})
            M.Block(Center + Up * I * H / 6, V(7, R, 7), Iron);
    }
}

// Two distinct depths. The inhabited streets have shell limestone and
// warm anemones. Beyond the salt meridian even the reef has calcified.
void Reef(Mesh &Ground, Mesh &Vista, Mesh &Dust, Mesh &Mist, FRandomStream &Rng, bool Still, int Sub)
{
    const Finish Marble(Still ? 0x586173 : 0x477789), Pearl(Still ? 0xa796a9 : 0x98cdc1);
    const Finish Tide(Still ? 0x3e485f : 0x174963, .81, 0, .44);
    const Finish Sun(Still ? 0x9ea4c1 : 0x54f9e5, 1, 0, .53);
    const Finish Glow(Still ? 0xaaaee3 : 0x5cead6, 1, 0, 2.6);
    // Split shafts lead down from the brighter shallows behind the lane.
    for (int I = 0; I < 16; ++I)
    {
        const double Y = Rng.FRandRange(-947, 810);
        const double W = Rng.FRandRange(19, 112);
        Mist.Glow({Rng.FRandRange(537, 1510), Y, 422}, Right * W, V(0, 224, 711),
                  Finish(Still ? 0x88a8c1 : 0x75ffe9, 1, 0, Rng.FRandRange(.058, .27)));
    }
    Mist.Glow({1910, -48, 481}, Right * 1452, Up * 780, Sun.Shade(1.7));
    Country::Scene Shelf{Ground, Vista, Dust, Mist, Still ? 24 : 8, Sub, Rng};
    for (int I = 0; I < 29; ++I)
    {
        const double Y = Rng.FRandRange(-1380, 1380);
        V P(Rng.FRandRange(952, 1754), Y, -11);
        const double R = Rng.FRandRange(65, 161);
        const double H = Rng.FRandRange(91, 421) + (FMath::Abs(Y) > 536 ? 116 : 0);
        // Tilted reefs cut the shafts of light in the distance.
        const double Lean = Rng.FRandRange(-.68, .57) * R;
        Shelf.Bluff(P - Up * 226., R * 1.34, H + 217., Lean, Tide.Shade(.51), Marble, false);
    }
    if (Still)
    {
        // The reverse side of the sea has no living shoals or current.
        // Salt and dead coral follow the lip of a silent abyss.
        for (int I = -29; I <= 29; ++I)
        {
            if (Sub != 2 && FMath::Abs(I) < 7)
                continue;
            V Foot(533. + Rng.FRandRange(-47., 94.), I * 36., -83.);
            double H = Rng.FRandRange(127., 203.) + (Sub == 2 ? 64. : 0.);
            V Tip = Foot + V(-13., Rng.FRandRange(-22., 29.), H);
            Vista.Stem(Foot, Tip, 34., 21., Marble, 8);
            Vista.Stem(Tip, Tip + Up * 31., 21., .9, Pearl, 8);
        }
        if (Sub >= 4)
            for (int S : {-1, 1})
                for (int J = 0; J < 9; ++J)
                {
                    V P(691. + 37. * J, S * (483. + 31. * J), -131.);
                    V Tip = P + V(11., -S * 217., 334. - J * 17.);
                    Vista.HornCurve(P, P + V(0., 31. * S, 347.), Tip, 44., Marble.Shade(.48));
                }
    }
    if (!Still)
    {
        // Open colonnades leave room for a school of fish to cross behind.
        for (int S : {-1, 1})
        {
            const double Rise = Sub >= 3 ? 203 : 91;
            V P(775., S * 502., -12.);
            Archway(Vista, P, 183, Rise, Marble.Shade(.81), false);
            for (int I = 0; I < 4; ++I)
            {
                V A(430 + I * 129., S * (438 + I * 39.), -16);
                const double H = Sub >= 3 ? 453. : I % 2 ? 93 : 314.;
                Vista.Stem(A, A + Up * H, 50, 31, Marble.Shade(.8), 20);
                for (double Z : {18., 42., H - 28, H - 11})
                    Vista.Stem(A + Up * Z, A + Up * (Z + 12), 54, 55, Z == H - 28 ? Brass : Marble, 20);
            }
        }
        if (Sub == 2 || Sub == 3)
        {
            Archway(Vista, {1196, 11, 0}, 198, Sub == 2 ? 136 : 254, Marble.Shade(.76), false);
            for (int S : {-1, 1})
            {
                V Door(1121, 183 * S, 99);
                Vista.Block(Door, {53, 14, 129}, Marble, FRotator(0, S * 31, 0));
                Vista.Stem(Door - Up * 111, Door + Up * 136, 7, 8, Brass, 12);
            }
        }
        if (Sub == 4)
        {
            for (int I = 0; I < 7; ++I)
                Vista.Block({658, 0, 13. * I}, {291. - I * 24, 322. - I * 26, 8},
                            Marble.Shade(.61 + .04 * I));
            for (int I = -6; I <= 6; ++I)
            {
                V A(729, I * 23., 91), B = A + V(24, I * 4., 271 - 16 * FMath::Abs(I));
                Vista.HornCurve(A, B, B + V(-21, I * 11., 53), 19, Finish(0x211837));
                Vista.Oval(B, {6, 9, 9}, Glow, 12, true);
            }
        }
    }
    for (int S : {-1, 1})
    {
        V At(349, S * 389., 12);
        for (int I = 0; !Still && I < 14; ++I)
        {
            V P(Rng.FRandRange(810, 1066), S * Rng.FRandRange(53, 539), Rng.FRandRange(221, 367));
            const double L = Rng.FRandRange(6, 19);
            Dust.Oval(P, V(.33, 1, .33) * L, Tide, 10, true);
            Dust.Tri(P + Right * S * L * .61, P + V(0, S * 1.68, .51) * L, P + V(0, S * 1.51, -.51) * L, Tide,
                     Front);
        }
        for (int I = 0; I < 19; ++I)
        {
            V A(Rng.FRandRange(-212, 416), S * Rng.FRandRange(365, 637), -11);
            const double W = Rng.FRandRange(19, 69);
            Ground.Oval(A, V(1, 1.34, .73) * W, Marble.Shade(Rng.FRandRange(.44, 1.)), 14, true);
            if (I % 2 == 0)
                for (int J = 0; J < 4; ++J)
                {
                    const V Base = A + Right * (J * 16 - 19);
                    const double H = Rng.FRandRange(41, 186);
                    Ground.Cloth(
                        [=](double X, double Y) {
                            const double T = Y / 15.;
                            return Base + V(6 * sin(T * 4 + J),
                                            25 * sin(T * 6 + J) + (X - 3) * 3 * sin(T * UE_DOUBLE_PI), T * H);
                        },
                        6, 15,
                        Finish(Still   ? 0x505878
                               : J % 2 ? 0x176c73
                                       : 0x26948b));
                }
            if (I < 9)
            {
                Finish Branch(Still ? 0xa78aa9 : I % 2 ? 0xe34a42 : 0xd86c31, .82, 0, .17);
                const double H = Rng.FRandRange(68, 167) * (Sub == 1 ? 1.17 : .81);
                V Top = A + V(9, S * 13, H);
                Ground.Stem(A, Top, 13, 4, Branch, 12);
                for (int J = 0; J < 7; ++J)
                {
                    V Start = FMath::Lerp(A, Top, .27 + J * .097);
                    double Y = (J % 2 ? 1 : -1) * (58 - J * 5);
                    V Tip = Start + V(-7, Y, 21 + H * .18);
                    Ground.HornCurve(Start, Start + V(0, Y, 6), Tip, 7, Branch);
                    Shelf.Shoot(Ground, Start + V(-3, Y * .45, 7), Tip - Right * Y * .42,
                                Tip + V(3, -Y * .3, 12), 5, Branch);
                    Ground.Oval(Tip, V(4, 4, 5), Pearl, 10, true);
                }
            }
        }
        for (int I = 0; I < 13; ++I)
        {
            V Base = At + V(Rng.FRandRange(-213, 60), Rng.FRandRange(-85, 48), 0);
            V Tip = Base + V(0, Rng.FRandRange(-16, 16), Rng.FRandRange(31, 93));
            Ground.Stem(Base, Tip, 6, 15, Marble, 14);
            Ground.Stem(Tip, Tip + Up * 5, 16, 15, Pearl, 14);
            Ground.Oval(Tip + Up * 6, V(11, 11, 2), Glow, 12, true);
            Mist.Glow(Tip + Front * 11, Right * 42, Up * 55, Sun.Shade(.7));
        }
    }
    if (Still)
        return;
    // Bubbles live on a separate layer so the near ones catch the light.
    for (int I = 0; I < 67; ++I)
    {
        V P(Rng.FRandRange(75, 647), Rng.FRandRange(-714, 714), Rng.FRandRange(19, 482));
        const double R = Rng.FRandRange(1, 4);
        Dust.Oval(P, V(1, 1, 1) * R, Finish(0x19638b, .24, 0, .31), 8, true);
        Dust.Oval(P + V(-.6, .4, .45) * R, V(.41, .41, .41) * R, Glow, 6, true);
    }
}

void Torch(Mesh &M, Mesh &Haze, V B, double Height)
{
    V Top = B + Up * Height;
    M.Stem(B, Top, 11, 6, Iron);
    for (int I : {-29, -5, 5})
        M.Stem(Top + Up * I, Top + Up * (I + 5), 13, 13, Brass);
    M.Stem(Top - Up * 9, Top + Up * 15, 9, 24, Iron);
    for (int I = -2; I <= 2; I++)
    {
        V A = Top + Up * 13 + Right * I * 6;
        M.HornCurve(A, A + V(-6, -8, 28), A + V(1, I * 4, 62 - 12 * abs(I)), 11, Flame);
    }
    M.Stem(Top + Up * 10, Top + Up * 16, 25, 25, Brass);
    Haze.Glow(Top + Up * 31 + Front * 17, Right * 85, Up * 115, Finish(0xff862b, 1, 0, .43));
}

void Crypt(Mesh &M, Mesh &Vista, Mesh &Haze, FRandomStream &Rng, Finish Stone, bool Underworld)
{
    // Masonry on two planes. The gaps look through to the torchlit gallery.
    for (int J = 0; J < 13; J++)
        for (int I = -11; I <= 11; I++)
        {
            V P(600, I * 102 + (J % 2) * 51, J * 53 + 24);
            if (abs(P.Y) < 155 && P.Z < 326)
                continue;
            Vista.Block(P, V(31, 50, 25.7), Stone.Shade(Rng.FRandRange(.57, 1.21)));
        }
    for (int I = -1; I <= 1; I++)
    {
        V Portal(494, 497 * I, -3);
        Archway(M, Portal, 174, 208, Stone, I == 0 && !Underworld);
        if (I == 0)
            continue;
        for (int K = 0; K < 14; K++)
        {
            double T = K / 13.;
            V A = Portal + V(-57, 147 * cos(T * UE_DOUBLE_PI), 213 + 66 * sin(T * UE_DOUBLE_PI));
            M.Oval(A, V(3, 8, 13), Brass, 7, false, T * 3);
            if (K % 3 == 1)
                M.HornCurve(A, A - Up * 50, A - Up * (70 + K * 5), 7, Iron);
        }
    }
    for (int I = -1; I <= 1; I += 2)
    {
        for (int J = 0; J < 9; J++)
        {
            V P(243, I * 401, 19 + J * 45);
            double R = J == 0 || J == 6 ? 61 : 48;
            M.Stem(P - Up * 22, P + Up * 22, R, R, Stone.Shade(.78 + .09 * (J % 3)), 12);
            M.Stem(P - Up * 21, P - Up * 16, R + 4, R + 4, J % 3 ? Mortar : Brass);
        }
        Torch(M, Haze, V(159, 458 * I, -3), 145);
        Torch(Vista, Haze, V(880, I * 118, 3), 134);
        for (int J = 0; J < 2; J++)
        {
            V P(207, I * (499 - J * 114), 261);
            V Tail = P - Up * 153;
            M.Quad(P - Right * 33, P + Right * 33, Tail + Right * 33, Tail - Right * 33, 0x5e1734, Front);
            M.Tri(Tail - Right * 33, Tail + Right * 33, Tail - Up * 44, 0x5e1734, Front);
            for (int S : {-1, 1})
            {
                M.Stem(P + Right * S * 30 + Front, Tail + Right * S * 30 + Front, 2, 2, Brass);
                for (int T : {-1, 1})
                    M.Stem(P + Front * 2 + V(0, S * 18, -80), P + Front * 2 + Up * (-80 + T * 35), 2, 2,
                           Brass);
            }
        }
    }
    if (Underworld)
    {
        Haze.Glow(V(800, 0, 176), Right * 610, Up * 360, Finish(0x288ad2, 1, 0, .76));
        for (int K = 0; K < 8; K++)
            M.Block(V(545 + K * 62, 0, K * 12), V(33, 179, 6), Stone);
        Archway(Vista, V(1230, 0, 57), 87, 192, Mortar, false);
    }
}

void Fungus(Mesh &M, Mesh &Haze, V P, double Radius, Finish Cap)
{
    // Match the tessellation to the apparent radius, keeping full rings
    // on close caps. The margin includes the largest shift in travel.
    if (FMath::Abs(P.Y) > (1550. + P.X) * .39 + Radius * 1.91 + 251.)
        return;
    const double Apparent = Radius * 2319. / (1550. + P.X);
    const int Sides = FMath::Clamp(int(FMath::Sqrt(Apparent) * 2.91 + 1.), 12, 32);
    V Tip = P + Up * Radius * 1.7 + Right * (Radius * .19);
    M.Stem(P, Tip, Radius * .29, Radius * .15, Finish(0x9c96ad, .86, 0, .16), 14);
    M.Oval(Tip, V(1, .95, .25) * Radius, Finish(0x71ffec, .84, 0, .72), 14, true);
    M.Oval(Tip + Up * Radius * .23, V(1.03, 1, .47) * Radius, Cap, Sides, true);
    for (int J = 0; J < 10; J++)
    {
        double A = 2.4 * J, T = .28 + .055 * J;
        V Spot = Tip + V(T * cos(A), T * sin(A), .23 + .47 * sqrt(1 - T * T)) * Radius;
        const Finish Freckle(0xffb484, .9, 0, .67);
        if (Apparent < 29.)
        {
            V Across = Right * Radius * .081, B = (Up + Front) * Radius * .049;
            M.Quad(Spot - Across, Spot + B, Spot + Across, Spot - B, Freckle, Front + Up);
        }
        else
            M.Oval(Spot, V(.095, .073, .063) * Radius, Freckle, 7, true);
    }
    Haze.Glow(Tip + Front * Radius * 1.17 - Up * Radius * .12, Right * Radius * 1.84, Up * Radius * 1.06,
              Finish(0x1dceb7, 1, 0, .24));
}

void Web(Mesh &M, V Center, double W, int Side)
{
    const Finish Silk(0x97acc2, .81, .01, .28);
    const auto Node = [&](int I, double T) {
        const double A = 2. * UE_DOUBLE_PI * I / 11. + .194;
        const double Length = W * (1. + .14 * cos(3. * A) + .16 * sin(5. * A));
        return Center + V(12. * cos(A * 3.), Side * Length * cos(A), Length * sin(A) * .81) * T;
    };
    for (int I = 0; I < 11; ++I)
    {
        V End = Node(I, I % 3 ? 1.31 : 1.81);
        M.Stem(Center, End, .91, .74, Silk, 6);
        for (int J = 1; J <= 7; ++J)
        {
            if (I == 1 && J == 7)
                continue;
            const double T = J * .143;
            V A = Node(I, T), B = Node((I + 1) % 11, T);
            V Mid = FMath::Lerp(Center, (A + B) * .5, .89) - Up * (T * 4.);
            M.Stem(A, Mid, .83, .87, Silk, 5);
            M.Stem(Mid, B, .87, .83, Silk, 5);
            if ((I * 5 + J) % 7 == 0)
                M.Oval(Mid, {1.8, 2., 3.1}, Finish(0xcce7ec, .73, .09, .71), 9, true);
        }
    }
}

void Grove(Mesh &M, Mesh &Vista, Mesh &Haze, FRandomStream &Rng, bool Thick, bool Fungi, Finish Leaves,
           bool Silk, bool Twist)
{
    for (int I = 0; I < 52; I++)
    {
        V P(Rng.RandRange(380, 1750), Rng.RandRange(-1300, 1300), -32);
        if (P.X < 950 && abs(P.Y) < 198)
            continue;
        double R = Rng.FRandRange(18, 58);
        V B = P + V(0, Rng.RandRange(-80, 80), 260);
        const Finish Wood = P.X > 1050 ? Finish(0x31455b) : Ash;
        if (Twist)
        {
            V Joint = P + V(12., Rng.FRandRange(-118., 113.), 167.);
            Vista.Loft({{P - Up * 176., R * 1.49, R * 1.64},
                        {P, R * 1.32, R * 1.37},
                        {Joint, R * 1.03, R * 1.18},
                        {B, R * .96, R}},
                       Wood, 11, false, .19);
            Vista.HornCurve(Joint, Joint + V(-36., 110., -31.), Joint + V(0., 192., 111.), R * .63, Wood);
        }
        else
            Vista.Stem(P - Up * 280, B, R * 1.72, R, Wood, 17);
        for (int S : {-1, 1})
        {
            V Tip = B + V(Rng.RandRange(-60, 60), S * R * 2, 208);
            Vista.Stem(B, Tip, R, R * .42, Wood, 10);
            Vista.Oval(Tip, V(3, 4, 2.5) * R, Leaves, 10, true);
        }
        if (Fungi)
            Fungus(Vista, Haze, P, Rng.FRandRange(48, 145), I % 2 ? 0x783677 : 0x3f4395);
    }
    for (int S : {-1, 1})
    {
        V P(197, 437 * S, -4);
        M.Loft({{P - Up * 24., 83., 103.},
                {P + Up * 79., 56., 61.},
                {P + V(27., 13. * S, 217.), 57., 53.},
                {P + V(-22., -38. * S, 361.), 49., 58.},
                {P + Up * 516., 36., 47.}},
               Fungi ? Finish(0x352947) : Ash, 12, false, .094);
        for (int I = -4; I <= 4; ++I)
        {
            V Out(-cos(I * .51), sin(I * .51), 0.);
            V Top = P + Up * Rng.FRandRange(86., 131.) + Out * 27.;
            M.HornCurve(Top, P + Out * 87., P + Out * Rng.FRandRange(117., 211.) - Up * 9., 31.,
                        Fungi ? Finish(0x352947) : Ash.Shade(I % 2 ? .8 : 1.08));
        }
        if (Silk)
        {
            Web(M, P + V(-93., -S * 43., 233. + 23. * S), S < 0 ? 119. : 99., S);
            Web(Vista, {703., S * 537., 281.}, 243., S);
            Haze.Glow(P + V(-92., -S * 37., 237.), Right * 217., Up * 164., Finish(0x4a7cbf, .83, 0, .2));
        }
        if (Fungi)
            for (int I = 0; I < 17; ++I)
            {
                V Top(Rng.FRandRange(541., 917.), S * (47. + 31. * I), 527.);
                V Tip = Top + V(1., Rng.FRandRange(-23., 21.), -Rng.FRandRange(116., 234.));
                Vista.HornCurve(Top, Top + V(-28., 3., -129.), Tip, 58., 0x34224c);
            }
        for (int J = 0; J < 15; J++)
        {
            V B = P + V(0, -S * J * 25, 340 + 38 * sin(J * .4));
            M.Stem(B, B + V(0, -S * 28, 15 * cos(J * .4)), 36, 33, Ash);
            for (int I = 0; I < 6; I++)
            {
                V A = B + V(Rng.RandRange(-50, 50), Rng.RandRange(-30, 35), Rng.RandRange(-35, 65));
                M.Oval(A, V(57, 58, 37), Leaves.Shade(Rng.FRandRange(.43, 1.2)), 15, true);
                if (I == 0)
                    M.HornCurve(A, A + V(0, -22, -49), A + V(0, 17, Rng.RandRange(-153, -87)), 8, Leaves);
            }
        }
        for (int K = 0; K < 10; K++)
        {
            V A = P + V(0, -K * 13 * S, 0);
            if (Fungi)
                Fungus(M, Haze, A + Front * Rng.RandRange(51, 121), Rng.FRandRange(18, 72),
                       K % 3 ? 0xa23777 : 0x3e4fb7);
            else
            {
                V Mid = A + V(-18, S * 49, 110 + K * 16);
                M.HornCurve(A, Mid, A + V(0, -119 * S, 279 + K * 7), 19, Leaves.Shade(.6));
                M.HornCurve(Mid, Mid + V(0, -17 * S, 35), Mid + V(0, -47 * S, 52), 9, 0x7d7150);
            }
        }
    }
    if (Thick || Fungi)
    {
        for (int I = 0; I < 86; I++)
        {
            V A(Rng.RandRange(260, 650), Rng.RandRange(-660, 660), -20);
            if (Fungi)
                Fungus(M, Haze, A, Rng.FRandRange(9, 45), I % 2 ? 0x763c92 : 0xb43a61);
            else
            {
                M.Oval(A, V(53, 67, 54), Leaves.Shade(Rng.FRandRange(.51, 1)), 14, true);
                for (int J = 0; J < 12; ++J)
                {
                    V Leaf = A + V(-40., Rng.FRandRange(-43., 42.), Rng.FRandRange(31., 47.));
                    V Tip = Leaf + V(-17., Rng.FRandRange(-37., 37.), Rng.FRandRange(6., 18.));
                    M.Tri(Leaf - Up * 7., Leaf + Up * 7., Tip, Leaves.Shade(J % 2 ? .49 : 1.21), Front);
                }
            }
        }
    }
}

void Shore(Mesh &M, Mesh &Vista, Mesh &Haze, FRandomStream &Rng)
{
    // Broken wave crests and a reflection path through open water.
    M.Block(V(350, 0, -42), V(1650, 2190, 12), Water);
    for (int I = 0; I < 1600; I++)
    {
        V A(Rng.FRandRange(-435, 1400), Rng.FRandRange(-1090, 1290), -28);
        V L = Right * Rng.FRandRange(7, 81), W = Front * Rng.FRandRange(2, 12);
        bool Silver = abs(A.Y - 148 - A.X * .1) < Rng.FRandRange(7, 164);
        M.Quad(A - L, A + W + Up, A + L, A - W,
               Silver ? Finish(0x70cabf, .42, 0, .62) : Finish(0x288794, .55, 0, .18), Up);
    }
    for (int I = -3; I <= 3; I++)
    {
        V P(41 * I, -351, -12);
        M.Block(P, V(20, 349 + Rng.RandRange(-10, 9), 9), Finish(0x976440).Shade(Rng.FRandRange(.57, 1.08)));
        for (int J : {-1, 1})
            M.Oval(P + Up * 9 + Right * (300 * J), V(3, 3, 2), Iron);
    }
    for (int I : {-1, 1})
        for (int J : {-1, 1})
        {
            V Post(111 * I, -249 + J * 215, -42);
            M.Stem(Post, Post + Up * 84, 16, 15, Ash, 14);
            for (int K : {0, 1, 2})
                M.Stem(Post + Up * (55 + K * 5), Post + Up * (59 + K * 5), 17, 17, 0xb19858, 14);
            M.Stem(Post + Up * 84, Post + Up * 86, 14, 14, 0xaf835b, 14);
        }
    Torch(M, Haze, V(0, -430, -3), 162);
    for (int I = 0; I < 140; I++)
    {
        V P(Rng.FRandRange(680, 1150), Rng.FRandRange(-1800, 1800), -6);
        Vista.Oval(P, V(114, 134, Rng.FRandRange(44, 103)), 0x1b4f54, 15, true);
        if (I % 4 == 0)
            Fungus(Vista, Haze, P + Up * 49, Rng.FRandRange(23, 107), I % 2 ? 0x564995 : 0x4c73bd);
    }
    for (int I = 0; I < 64; I++)
    {
        V P(Rng.FRandRange(-215, 470), Rng.FRandRange(298, 689), -25);
        M.Oval(P, V(22, 29, 3), Finish(0x37845f, .56), 10, true);
        if (I % 6 == 0)
            for (int K = 0; K < 6; K++)
                M.Oval(P + V(6 * cos(K * 1.047), 6 * sin(K * 1.047), 4), V(5, 5, 6),
                       Finish(0xff9ea5, .74, 0, .4), 8, true);
    }
    Haze.Glow(V(745, 172, 103), Right * 621, Up * 314, Finish(0x40cbdc, 1, 0, .42));
}
} // namespace

void Backdrop(Mesh &Ground, Mesh &Vista, Mesh &Dust, Mesh &Mist, int Z, int Sub, bool Fishing, bool Dungeon,
              uint32 Hue, const FString &Destination)
{
    FRandomStream Rng(591 * Z + Sub);
    if (Z == 1 && Sub == 1 && !Fishing && !Dungeon)
    {
        Landscape(Ground, Vista, Dust);
        Mist.Glow({1180, 300, 375}, {0, 437, 0}, {0, 0, 350}, Finish(0xffcd69, 1, 0, .41));
        Mist.Glow({1180, 300, 375}, {0, 171, 0}, {0, 0, 144}, Finish(0xffed9a, 1, 0, .88));
        Mist.Glow({213, 412, 178}, {0, 85, 0}, {0, 0, 116}, Finish(0xff9c32, 1, 0, .18));
        return;
    }
    if (!Fishing && !Dungeon && Country::Build(Ground, Vista, Dust, Mist, Z, Sub))
        return;
    const bool Cave = Z == 1 && Sub == 3, Forest = Z == 2 || (Z == 1 && Sub == 2);
    const bool Sea = !Dungeon && !Fishing && (Z == 8 || Z == 24);
    const uint32 Color = Sea       ? (Z == 24 ? 0x595f7a : 0x126682)
                         : Fishing ? 0x288fb4
                         : Dungeon ? 0x5173b6
                         : Cave    ? 0x65409c
                         : Forest  ? (Z == 1 ? 0x458454 : 0x483c75)
                                   : Hue;
    Finish Rock(Sea ? 0x30516a : Cave ? 0x443b64 : Forest ? 0x2d483f : 0x535168);
    Finish Soil(Sea ? (Z == 24 ? 0x776e91 : 0x759697) : Forest ? 0x69523e : Cave ? 0x464563 : 0x685d6c);
    V P(2250, 0, 0);
    Vista.Quad(P - Right * 2500 - Up * 620, P + Right * 2500 - Up * 620, P + Right * 2500 + Up * 1600,
               P - Right * 2500 + Up * 1600, Finish(Color, .93, 0, 1.27).Shade(.43), Front);
    Mist.Glow(V(1230, 0, 187), Right * 1200, Up * 467, Finish(Color, 1, 0, .61));
    if (Fishing)
        Shore(Ground, Vista, Mist, Rng);
    else
    {
        Ground.Block(V(0, 0, -24), V(678, 1384, 20), Rock);
        for (int I = -7; I <= 7; I++)
            for (int J = -11; J <= 11; J++)
            {
                V A(I * 65, J * 107 + (I % 2) * 51, -15);
                Ground.Block(A, V(32.1, 52.9, 12), Soil.Shade(Rng.FRandRange(.79, 1.09)));
            }
        for (int I = 0; I < 333; I++)
        {
            V B(Rng.FRandRange(-244, 462), Rng.FRandRange(-850, 850), -4);
            double Size = (abs(B.X) < 132 ? 1 : 6) * Rng.FRandRange(1, 9);
            Ground.Oval(B, V(1, 1.44, .6) * Size, Rock.Shade(Rng.FRandRange(.64, 1.38)), Size > 17 ? 13 : 8,
                        true);
        }
    }
    if (Dungeon)
        Crypt(Ground, Vista, Mist, Rng, Finish(0x494764), true);
    else if (Sea)
        Reef(Ground, Vista, Dust, Mist, Rng, Z == 24, Sub);
    else
        Grove(Ground, Vista, Mist, Rng, Forest, Cave && !Fishing,
              Finish(Z == 2 ? 0x245056
                     : Cave ? 0x2d3059
                            : 0x316943),
              !Fishing && Z == 2 && Sub == 3, !Fishing && Forest && Sub == 2);
    if (Sea && Z == 24)
        return;
    for (int I = 0; I < 192; I++)
    {
        V A(Rng.FRandRange(-222, 735), Rng.FRandRange(-645, 645), Rng.FRandRange(4, 395));
        Dust.Oval(A, V(1, 1, 1) * Rng.FRandRange(.38, 2.1),
                  Finish(Fishing || Forest ? 0xf1e267 : 0x71fae6, 1, 0, 2.8), 5, true);
    }
}

void Rod(Mesh &M)
{
    M.Stem(V(0, 0, -28), Up * 27, 3.2, 3.1, Ash);
    M.Stem(Up * 27, Up * 213, 2.7, 1, 0xcc883e);
    M.Oval(V(-4, 0, -15), V(4, 8, 8), Brass);
    for (int I : {24, 48, 116, 171, 208})
        M.Stem(Up * I, Up * (I + 4), 3.1 - I * .008, 3.1 - I * .008, Iron);
}
void CastLine(Mesh &M, V Tip, double Time, bool Reel, double Reach)
{
    double Bob = sin(Time * (Reel ? 16. : 3.));
    V Float(-45, (Reel ? 162 : 205) + 8 * sin(Time * 2), -25 + (Reel ? 7 : 3) * Bob);
    // The float travels out from the pole on cast and back on departure.
    Float = FMath::Lerp(Tip, Float, Reach) + Right * (59 * sin(UE_DOUBLE_PI * Reach));
    V A = Tip;
    for (int I = 1; I <= 22; I++)
    {
        double F = I / 22.;
        V B = FMath::Lerp(Tip, Float, F) + Right * (21 * Reach * sin(F * UE_DOUBLE_PI));
        M.Stem(A, B, .74, .74, Finish(0xeadcb4, .7, 0, .45), 5);
        A = B;
    }
    M.Oval(Float + Up * 6, V(6, 6, 10), 0xc33122, 10, true);
    M.Stem(Float + Up * 7, Float + Up * 12, 6, 5, 0xffda8c);
    if (Reach < 1)
        return;
    for (int J = 0; J < 3; J++)
    {
        double R = 9 + fmod(Time * 26 + J * 25, 75.);
        for (int I = 0; I < 48; I++)
        {
            double T = I * UE_DOUBLE_PI / 24.;
            V P = Float, Q = Float;
            P.Z = Q.Z = -25.4;
            P += V(cos(T), sin(T), 0) * R;
            Q += V(cos(T + .126), sin(T + .126), 0) * R;
            if (I % 9)
                M.Stem(P, Q, 1.35 - .011 * R, 1.35 - .011 * R, Finish(0xbcede0, .62, 0, .44), 4);
        }
    }
    if (Reel)
        for (int J = 0; J < 19; J++)
        {
            V P = Float + V(14 * sin(J), J * 3 - 27, 27 * abs(sin(Time * 6 + J)));
            M.Oval(P, V(1.3, 1.3, 3), Finish(0x99ffff, .34, 0, .26), 6);
        }
}
} // namespace Meadow

namespace Meadow
{
void Portcullis(Mesh &M)
{
    V P(494, 0, -3);
    for (int I = -6; I <= 6; I++)
    {
        V B = P + Right * I * 174. / 7;
        M.Stem(B + Up * 20, B + Up * (208 + 174 * sqrt(1. - I * I / 49.)), 5, 5, Iron);
        M.Stem(B, B + Up * 20, 0, 8, Iron);
    }
    for (int I : {1, 3, 5, 7})
    {
        M.Block(P + Up * I * 208 / 6, V(7, 174, 7), Iron);
        for (int J = -5; J <= 5; J += 2)
            M.Oval(P + Front * 7 + Right * J * 174. / 7 + Up * I * 208 / 6, V(3, 4, 4), Brass);
    }
}

// The path crosses a continuous strip of 3-D paving. The framing prop rises
// behind the traveller. Only plants and small stones pass in front of his feet.
void Threshold(Mesh &M, Mesh &Mist, int Seed, bool Dungeon, bool Pond, bool Forest)
{
    FRandomStream Rng(Seed);
    const Finish Stone(Dungeon ? 0x535165 : Forest ? 0x465a53 : 0x706672);
    for (int I = -7; I <= 3; I++)
    {
        V A(I * 42, 0, -8);
        M.Block(A, V(20, 73 + Rng.RandRange(-7, 9), 9),
                Pond ? Finish(0x79513c) : Stone.Shade(Rng.FRandRange(.64, 1.26)));
        if (abs(I) < 3 && Pond)
            for (int J : {-1, 1})
                M.Oval(A + V(0, J * 54, 10), V(2, 2, 1), Brass);
    }
    V Base(175, 0, 0);
    if (Dungeon)
    {
        for (int I = 0; I < 14; I++)
        {
            V A = Base + Up * (21 + I * 42);
            double R = I % 5 ? 63 : 74;
            M.Block(A, V(R * .76, R, 20.5), Stone.Shade(Rng.FRandRange(.74, 1.25)));
            if (I % 5 == 0)
                M.Block(A + Up * 15, V(R * .81, R + 3, 4), Brass);
        }
        for (int S : {-1, 1})
        {
            V A = Base + V(-61, 39 * S, 321);
            M.Quad(A - Right * 16, A + Right * 16, A + Right * 16 - Up * 158, A - Right * 16 - Up * 158,
                   0x74142c, Front);
            M.Tri(A - Right * 16 - Up * 158, A + Right * 16 - Up * 158, A - Up * 193, 0x74142c, Front);
        }
        Torch(M, Mist, Base + Front * 76, 171);
    }
    else if (Forest || Pond)
    {
        const double Bend = Rng.FRandRange(-30, 30);
        M.Stem(Base - Up * 14, Base + V(0, Bend, 610), 78, 36, Ash, 19);
        for (int S : {-1, 1})
        {
            M.HornCurve(Base + Up * 244, Base + V(-35, S * 133, 325), Base + V(-52, S * 198, 523), 34, Ash);
            for (int I = 0; I < 16; I++)
            {
                V A = Base + V(-51, Rng.RandRange(2, 183) * S, Rng.RandRange(326, 489));
                M.Oval(A, V(64, 84, 54), Finish(Pond ? 0x215343 : 0x406336).Shade(Rng.FRandRange(.38, 1.3)),
                       12, true);
                if (I % 4 == 0)
                    M.HornCurve(A, A + V(-26, 28, 0), A - Up * 123, 10, 0x526724);
            }
            for (int I = 0; I < 5; I++)
            {
                V A = Base + V(-72, 0, 64 * I + 56);
                M.HornCurve(A, A + V(-38, 16 * S, -43), A + V(-11, S * Rng.RandRange(38, 112), -128), 13,
                            0x614132);
            }
        }
        if (Pond)
            Fungus(M, Mist, Base + V(-85, 35, 0), 44, 0x964364);
    }
    else
    {
        for (int I = 0; I < 22; I++)
        {
            V A = Base + V(Rng.RandRange(-20, 20), Rng.RandRange(-56, 56), I * 24);
            M.Oval(A, V(72, 82, 91), Stone.Shade(Rng.FRandRange(.54, 1.31)), 12, true);
        }
        Torch(M, Mist, Base + Front * 105, 128);
    }
    for (int I = 0; I < 52; I++)
    {
        V A(Rng.RandRange(-407, -202), Rng.RandRange(-97, 93), -9);
        double R = Rng.FRandRange(7, 35);
        M.Oval(A, V(1.4, 1, .83) * R, Stone.Shade(Rng.FRandRange(.41, .88)), 10, true);
        if (!Dungeon)
            for (int J = 0; J < 3; J++)
            {
                V B = A + V(0, Rng.RandRange(-46, 46), Rng.RandRange(44, 116));
                M.Stem(A, B, 2, 1, 0x506922, 5);
                M.Stem(B, B + Up * 17, 3, 2, Pond ? 0x90512e : 0xd3ac45, 6);
            }
    }
}
} // namespace Meadow

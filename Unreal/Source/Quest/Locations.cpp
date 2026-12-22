#include "MeadowMesh.h"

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
    const Finish Marble(Still ? 0x434363 : 0x477789), Pearl(Still ? 0xa796a9 : 0x98cdc1);
    const Finish Tide(Still ? 0x312455 : 0x174963, .81, 0, .44);
    const Finish Sun(Still ? 0xa377ef : 0x54f9e5, 1, 0, .53);
    const Finish Glow(Still ? 0x8d75f6 : 0x5cead6, 1, 0, 2.6);
    // Split shafts lead down from the brighter shallows behind the lane.
    for (int I=0; I<16; ++I)
    {
        const double Y = Rng.FRandRange(-947,810);
        const double W = Rng.FRandRange(19,112);
        Mist.Glow({Rng.FRandRange(537,1510),Y,422},Right*W,V(0,224,711),
                  Finish(Still?0x9283ed:0x75ffe9,1,0,Rng.FRandRange(.058,.27)));
    }
    Mist.Glow({1910,-48,481},Right*1452,Up*780,Sun.Shade(1.7));
    for(int I=0; I<29; ++I)
    {
        const double Y=Rng.FRandRange(-1380,1380);
        V P(Rng.FRandRange(952,1754),Y,-11);
        const double R=Rng.FRandRange(65,161);
        const double H=Rng.FRandRange(91,421) + (FMath::Abs(Y)>536 ? 116:0);
        Vista.Stem(P-Up*63,P+Up*H,R*1.31,R*.56,Tide.Shade(Rng.FRandRange(.45,.84)),18);
        Vista.Stem(P+Up*H,P+Up*(H+86),R*.56,4,Tide.Shade(1.32),18);
    }
    if(!Still)
    {
        // Open colonnades leave room for a school of fish to cross behind.
        for(int S : {-1,1})
        {
            const double Rise = Sub>=3 ? 203:91;
            V P(775.,S*502.,-12.);
            Archway(Vista,P,183,Rise,Marble.Shade(.81),false);
            for(int I=0;I<4; ++I)
            {
                V A(430+I*129., S*(438+I*39.),-16);
                const double H = Sub>=3 ? 453. : I%2 ? 93 : 314.;
                Vista.Stem(A,A+Up*H,50,31,Marble.Shade(.8),20);
                for(double Z : {18.,42.,H-28,H-11})
                    Vista.Stem(A+Up*Z,A+Up*(Z+12),54,55,Z==H-28?Brass:Marble,20);
            }
        }
        if (Sub==2 || Sub==3)
        {
            Archway(Vista,{1196,11,0},198,Sub==2?136:254,Marble.Shade(.76),false);
            for(int S:{-1,1})
            {
                V Door(1121,183*S,99);
                Vista.Block(Door,{53,14,129},Marble,FRotator(0,S*31,0));
                Vista.Stem(Door-Up*111,Door+Up*136,7,8,Brass,12);
            }
        }
        if(Sub==4)
        {
            for(int I=0;I<7;++I)
                Vista.Block({658,0,13.*I},{291.-I*24,322.-I*26,8},Marble.Shade(.61+.04*I));
            for(int I=-6;I<=6;++I)
            {
                V A(729,I*23.,91), B=A+V(24,I*4.,271-16*FMath::Abs(I));
                Vista.HornCurve(A,B,B+V(-21,I*11.,53),19,Finish(0x211837));
                Vista.Oval(B,{6,9,9},Glow,12,true);
            }
        }
    }
    for(int S:{-1,1})
    {
        V At(349,S*389.,12);
        for(int I=0; I<14; ++I)
        {
            V P(Rng.FRandRange(810,1066),S*Rng.FRandRange(53,539),Rng.FRandRange(221,367));
            const double L=Rng.FRandRange(6,19);
            Vista.Oval(P,V(.33,1,.33)*L,Tide,10,true);
            Vista.Tri(P+Right*S*L*.61,P+V(0,S*1.68,.51)*L,P+V(0,S*1.51,-.51)*L,Tide,Front);
        }
        for(int I=0; I<19; ++I)
        {
            V A(Rng.FRandRange(-212,416),S*Rng.FRandRange(365,637),-11);
            const double W=Rng.FRandRange(19,69);
            Ground.Oval(A,V(1,1.34,.73)*W,Marble.Shade(Rng.FRandRange(.44,1.)),14,true);
            if (I%2==0)
                for(int J=0;J<4;++J)
                {
                    const V Base=A+Right*(J*16-19);
                    const double H=Rng.FRandRange(41,186);
                    Ground.Cloth([=](double X,double Y) {
                        const double T=Y/15.;
                        return Base+V(6*sin(T*4+J),25*sin(T*6+J)+(X-3)*3*sin(T*UE_DOUBLE_PI),T*H);
                    },6,15,Finish(Still?0x463782:J%2?0x176c73:0x26948b));
                }
            if (I<9)
            {
                Finish Branch(Still?0xa78aa9:I%2?0xe34a42:0xd86c31,.82,0,.17);
                const double H=Rng.FRandRange(68,167)*(Sub==1?1.17:.81);
                V Top=A+V(9,S*13,H);
                Ground.Stem(A,Top,13,4,Branch,12);
                for(int J=0; J<7; ++J)
                {
                    V Start=FMath::Lerp(A,Top,.27+J*.097);
                    double Y=(J%2?1:-1)*(58-J*5);
                    V Tip=Start+V(-7,Y,21+H*.18);
                    Ground.HornCurve(Start,Start+V(0,Y,6),Tip,7,Branch);
                    Ground.HornCurve(Start+V(-3,Y*.45,7),Tip-Right*Y*.42,Tip+V(3,-Y*.3,12),5,Branch);
                    Ground.Oval(Tip,V(4,4,5),Pearl,10,true);
                }
            }
        }
        for(int I=0;I<13; ++I)
        {
            V Base=At+V(Rng.FRandRange(-213,60),Rng.FRandRange(-85,48),0);
            V Tip=Base+V(0,Rng.FRandRange(-16,16),Rng.FRandRange(31,93));
            Ground.Stem(Base,Tip,6,15,Marble,14);
            Ground.Stem(Tip,Tip+Up*5,16,15,Pearl,14);
            Ground.Oval(Tip+Up*6,V(11,11,2),Glow,12,true);
            Mist.Glow(Tip+Front*11,Right*42,Up*55,Sun.Shade(.7));
        }
    }
    // Bubbles live on a separate layer so the near ones catch the light.
    for(int I=0;I<67; ++I)
    {
        V P(Rng.FRandRange(75,647),Rng.FRandRange(-714,714),Rng.FRandRange(19,482));
        const double R=Rng.FRandRange(1,4);
        Dust.Oval(P,V(1,1,1)*R,Finish(0x19638b,.24,0,.31),8,true);
        Dust.Oval(P+V(-.6,.4,.45)*R,V(.41,.41,.41)*R,Glow,6,true);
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
    V Tip = P + Up * Radius * 1.7 + Right * (Radius * .19);
    M.Stem(P, Tip, Radius * .29, Radius * .15, Finish(0x9c96ad, .86, 0, .16), 14);
    M.Oval(Tip, V(1, .95, .25) * Radius, Finish(0x71ffec, .84, 0, .72), 14, true);
    M.Oval(Tip + Up * Radius * .23, V(1.03, 1, .47) * Radius, Cap, 32, true);
    for (int J = 0; J < 10; J++)
    {
        double A = 2.4 * J, T = .28 + .055 * J;
        V Spot = Tip + V(T * cos(A), T * sin(A), .23 + .47 * sqrt(1 - T * T)) * Radius;
        M.Oval(Spot, V(.095, .073, .063) * Radius, Finish(0xffb484, .9, 0, .67), 7);
    }
    Haze.Glow(Tip + Front * Radius * 1.17 - Up * Radius * .12, Right * Radius * 1.84, Up * Radius * 1.06,
              Finish(0x1dceb7, 1, 0, .24));
}

void Grove(Mesh &M, Mesh &Vista, Mesh &Haze, FRandomStream &Rng, bool Thick, bool Fungi, Finish Leaves)
{
    for (int I = 0; I < 52; I++)
    {
        V P(Rng.RandRange(380, 1750), Rng.RandRange(-1300, 1300), -32);
        if (P.X < 950 && abs(P.Y) < 198)
            continue;
        double R = Rng.FRandRange(18, 58);
        V B = P + V(0, Rng.RandRange(-80, 80), 260);
        const Finish Wood = P.X > 1050 ? Finish(0x31455b) : Ash;
        Vista.Stem(P - Up * 280, B, R * 1.72, R, Wood, 13);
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
        M.Stem(P, P + Up * 520, 73, 42, Ash, 16);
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
                M.Oval(A, V(53, 67, 54), Leaves.Shade(Rng.FRandRange(.51, 1)), 9);
        }
    }
}

// Spindles and shuttles hang above a star field. The warp threads cross
// in the distance, leaving open sky behind the silhouettes on the causeway.
void Weaving(Mesh &Ground, Mesh &Vista, Mesh &Mist, FRandomStream &Rng, int Zone, int Sub)
{
    const int Region = (Zone - 31) / 4;
    const uint32 SkyColors[] = {0x262c54, 0x152b44, 0x391b36, 0x132645, 0x17142e};
    const uint32 Threads[] = {0xd77d41, 0x3eb7ba, 0xe65873, 0x549dec, 0xdb994b};
    Finish Thread(Threads[Region], .61, .12, .82), Night(SkyColors[Region], .86, 0, .59);
    Finish Gold(0xb68b47, .58, .42), Tile(0x30354f), Blue(0x71e4eb, .61, .07, 1.64);
    const V Center(2240, 0, 153);
    Vista.Quad(Center - Right * 2500 - Up * 1300, Center + Right * 2500 - Up * 1300,
               Center + Right * 2500 + Up * 1500, Center - Right * 2500 + Up * 1500, Night, Front);
    Mist.Glow(V(1420, -33, 98), Right * 1344, Up * 453, Finish(Region == 2 ? 0x9d4c8f : 0x355cc9, 1, 0, .66));
    for (int I = 0; I < 385; I++)
    {
        V P(1960, Rng.RandRange(-1340, 1340), Rng.RandRange(-345, 868));
        const double R = Rng.FRandRange(.42, 2.7);
        Vista.Oval(P, V(R, R, R), Finish(I % 3 ? 0xcbd9ff : 0xffbf75, 1, 0, 2.3), 6);
        if (I % 13 == 0)
            Mist.Glow(P + Front * 3, Right * 26, Up * 31, Finish(0x87cbee, 1, 0, .87));
    }
    for (int S : {-1, 1})
    {
        for (int I = 0; I < 9; I++)
        {
            const double R = Rng.FRandRange(18, 39);
            V B(Rng.RandRange(678, 1427), S * Rng.RandRange(393, 982), Rng.RandRange(53, 407));
            Vista.Stem(B - Up * 536, B, R * 1.24, R * .59, Tile, 10);
            Vista.Stem(B, B + Up * R * 2, R * .91, 0, Gold, 8);
            Vista.Stem(B + Up * R * 2, B + Up * 931, 1.3, 1.3, Thread, 5);
            for (int J = -2; J <= 0; J++)
                Vista.Stem(B + Up * J * 15, B + Up * (J * 15 + 6), R, R, Gold, 10);
        }
        V B(231, S * 451, -9);
        for (int J = 0; J < 5; J++)
        {
            double H = J * 60;
            Ground.Stem(B + Up * H, B + Up * (H + 59), 49 - J * 5, 42 - J * 5, Tile, 8);
            Ground.Stem(B + Up * H, B + Up * (H + 6), 56 - J * 5, 55 - J * 5, Gold, 8);
        }
        Ground.Stem(B + Up * 295, B + Up * 424, 25, 0, Gold, 9);
        Ground.Stem(B + Up * 421, B + Up * 987, 2, 2, Thread);
        for (int J : {-1, 1})
        {
            V P = B + V(-42, J * 8, 236);
            Ground.Stem(P, P + V(0, J * 27, 58), 4, 3, Gold);
            Ground.Stem(P + V(0, J * 27, 58), P + Up * 103, 3, 1.7, Gold);
        }
        Ground.Oval(B + V(-42, 0, 294), V(11, 13, 26), Blue, 14, true);
        Mist.Glow(B + V(-57, 0, 294), Right * 71, Up * 102, Finish(0x5ae7ff, 1, 0, .77));
        for (int K = 0; K < 7; K++)
        {
            V Prev;
            for (int J = 0; J <= 58; J++)
            {
                double F = J / 58.;
                V P(1020 + S * 151, -1140 + 2280 * F,
                    567 + K * 13 - 289 * sin(F * UE_DOUBLE_PI) + S * 112 * sin(F * 6 + Sub * .38 + K * .14));
                if (J)
                    Vista.Stem(Prev, P, K == 0 ? 3 : 1.2, K == 0 ? 3 : 1.2,
                               (K % 4 ? Thread : Blue).Shade(P.Z > 268 ? .42f : .87f), 6);
                Prev = P;
            }
        }
    }
    if (Zone >= 47)
    {
        const V C(1360, 0, 204);
        for (int Ring = 0; Ring < 3; Ring++)
        {
            double R = 284 + Ring * 37;
            for (int I = 0; I < 112; I++)
            {
                double T = I * 2 * UE_DOUBLE_PI / 112;
                V Axis = V(0, cos(T), sin(T));
                V B = C + Axis * R;
                Vista.Stem(B, C + V(0, cos(T + .057), sin(T + .057)) * R, 5, 5,
                           Ring == 1 ? Thread : Gold.Shade(.71), 8);
                if (Ring == 2 && I % 4 == 0)
                    Vista.Stem(B, B + Axis * (I % 8 ? 15 : 43), 5, 1, Gold);
            }
        }
        Vista.Stem(C - Up * 771, C + Up * 833, 2, 2, Finish(0xe4a851, 1, 0, 1.12));
        Mist.Glow(C + Front * 11, Right * 78, Up * 734, Finish(0xf79526, 1, 0, .29));
    }
    for (int I : {-4, -3, 3, 4})
        Ground.Block({I * 60., 0, -2}, {3, 1100, 1}, Gold);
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
        Vista.Oval(P, V(114, 134, Rng.FRandRange(44, 103)), 0x1b4f54, 9, true);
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
}

void Backdrop(Mesh &Ground, Mesh &Vista, Mesh &Dust, Mesh &Mist, int Z, int Sub, bool Fishing, bool Dungeon,
              uint32 Hue)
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
    const bool Cave = Z == 1 && Sub == 3, Forest = Z == 2 || (Z == 1 && Sub == 2);
    const bool Sea = !Dungeon && !Fishing && (Z == 8 || Z == 24);
    const bool Fire = Z == 5 || (Z >= 12 && Z <= 14) || Z == 30;
    const bool Ice = Z == 6 || Z == 7 || (Z >= 15 && Z <= 17);
    const bool Loom = Z >= 31;
    const uint32 Color = Sea      ? (Z == 24 ? 0x402f77 : 0x126682)
                         : Fishing   ? 0x288fb4
                         : Dungeon ? 0x5173b6
                         : Cave    ? 0x65409c
                         : Forest  ? (Z == 1 ? 0x458454 : 0x483c75)
                         : Fire    ? 0xe04c23
                         : Ice     ? 0x77c9ed
                         : Loom    ? (Z % 2 ? 0x9761ef : 0x41bdd1)
                                   : Hue;
    Finish Rock(Sea ? 0x30516a : Fire ? 0x49343c : Ice ? 0x7299ad : Cave ? 0x443b64 : Forest ? 0x2d483f : 0x535168);
    Finish Soil(Sea ? (Z == 24 ? 0x776e91 : 0x759697) : Fire ? 0x65413c : Ice ? 0x9dacba : Forest ? 0x69523e : Cave ? 0x464563 : 0x685d6c);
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
            Ground.Oval(B, V(1, 1.44, .6) * Size, Rock.Shade(Rng.FRandRange(.64, 1.38)), 7);
        }
    }
    if (Dungeon)
        Crypt(Ground, Vista, Mist, Rng, Finish(0x494764), true);
    else if (Sea)
        Reef(Ground, Vista, Dust, Mist, Rng, Z == 24, Sub);
    else if (Loom && !Fishing)
        Weaving(Ground, Vista, Mist, Rng, Z, Sub);
    else if (Cave || Forest || Fishing)
        Grove(Ground, Vista, Mist, Rng, Forest, Cave && !Fishing,
              Finish(Z == 2 ? 0x245056
                     : Cave ? 0x2d3059
                            : 0x316943));
    else
    {
        // Reuse silhouettes by region. Color, layout and atmospheric effects
        // change with Quest's zone and subzone even in the shared sets.
        bool Ruins = Z == 4 || Z == 10 || (Z >= 21 && Z <= 23);
        if (Ruins)
            Crypt(Ground, Vista, Mist, Rng, Rock, false);
        for (int I = 0; I < 100; I++)
        {
            V B(Rng.FRandRange(530, 1747), Rng.FRandRange(-1260, 1260), -53);
            double R = Rng.FRandRange(20, 147);
            double H = Rng.FRandRange(142, 732);
            if (abs(B.Y) < 178)
                H *= .32;
            V Tip = B + V(R * .35, sin(I) * 91, H);
            if (Ice)
            {
                Vista.Stem(B, Tip, R, R * .42, Finish(Color, .42, .12, .17).Shade(Rng.FRandRange(.28, .73)),
                           6);
                Vista.Stem(Tip, Tip + Up * R, R * .43, 0, Finish(Color, .48, 0, .56), 6);
            }
            else
            {
                Vista.Stem(B, Tip, R * 1.7, R * .57, Rock.Shade(Rng.FRandRange(.31, 1.27)), 10);
                Vista.Oval(Tip, V(.9, 1, .42) * R, Fire ? Finish(0xf2541a, .67, 0, 1.65) : Soil, 8);
            }
            if (I % 5 == 0 && Fire)
                Mist.Glow(Tip + Front * R, Right * R * 2, Up * R * 3, Finish(0xff4523, 1, 0, .53));
        }
        for (int S : {-1, 1})
            for (int J = 0; J < 17; J++)
            {
                V B(Rng.FRandRange(-145, 302), S * Rng.FRandRange(354, 638), -19);
                double R = Rng.FRandRange(17, 68);
                Ground.Oval(B, V(1, 1.1, .8) * R, Rock, 10);
                V End = B + V(0, S * 52, Rng.FRandRange(63, 245));
                Ground.Stem(B, End, R * .44, 0, Finish(Color, .63, 0, .16), 7);
            }
    }
    for (int I = 0; I < 192; I++)
    {
        V A(Rng.FRandRange(-222, 735), Rng.FRandRange(-645, 645), Rng.FRandRange(4, 395));
        Dust.Oval(A, V(1, 1, 1) * Rng.FRandRange(.38, 2.1),
                  Finish(Fishing || Forest ? 0xf1e267
                         : Fire            ? 0xff691b
                                           : 0x71fae6,
                         1, 0, 2.8),
                  5);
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
}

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
}

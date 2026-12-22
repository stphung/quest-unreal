#include "Meadow.h"
#include "HavenMap.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"

namespace Hearth
{
using Meadow::Finish;
using Meadow::Mesh;
using Meadow::V;
const V District(0, -45300, 0), Z(0, 0, 1), East(0, 1, 0), South(-1, 0, 0);
const Finish House(0xcd9452), Beam(0x633223), Brass(0xe39134, .51, .49), Gilt(0xffcf61, .39, .4, .19),
    Shale(0x41465a), Slate(0x62788c), Iron(0x222436, .66, .36), Stone(0x928b82), Char(0x332b35),
    Fir(0x195045), Water(0x13618a, .49, .08, .11), Tile(0x185879), Tide(0x2dc4c7, .57, .16, .31),
    Wine(0xba2635), Window(0xffac25, .72, 0, 1.48), Flame(0xff751d, .62, 0, 2.21),
    Candle(0xffd95d, .75, 0, 3.39);
V Land(Trials::P Pin)
{
    return V((450 - Pin.Y) / sin(FMath::DegreesToRadians(Angle)), Pin.X - 800, 0);
}
void Pine(Mesh &M, V O, double S, int Seed)
{
    M.Stem(O - Z * 3, O + Z * S * .78, S * .073, S * .027, Beam, 9);
    for (int J = 0; J < 4; J++)
    {
        V Base = O + Z * S * (.117 + J * .173);
        V Tip = Base + Z * (S * .494);
        const double Radius = (.344 - J * .052) * S;
        const Finish F = (J == 0   ? Finish(0x0d302c)
                          : J == 1 ? Fir
                          : J == 2 ? Finish(0x1e6453)
                                   : Finish(0x48725a))
                             .Shade(.85 + .18 * sin(Seed * 67.));
        M.Stem(Base, Tip, Radius, .7, F, 13);
        for (int K = 0; K < 6; K++)
        {
            double A = J * .94 + K * Trials::Tau / 6 + Seed;
            const V Sprig = Base + V(cos(A), sin(A), 0) * Radius;
            M.Tri(Sprig - Z * 6 - East * 4, Sprig + East * 6, Sprig * .61 + Tip * .39, F.Shade(.78), Z);
        }
    }
}
void Landscape(Mesh &M, const Trials::List &Rooms)
{
    FRandomStream R(3864);
    M.Block({0, 0, -28}, {766, 1060, 21}, Finish(0x112d33));
    // Uneven grass over a low stone terrace, with slate paths following
    // Quest's own parent links, even where both branches join a single room.
    for (int J = -13; J < 13; J++)
        for (int I = -17; I <= 7; I++)
        {
            V Basis(J * 51., I * 53., 0);
            auto Corner = [&](int X, int Y) {
                const V T = Basis + V(X * 51., Y * 53., 0);
                return T + V(5 * sin(T.Y * .091), 5 * sin(T.X * .071),
                             -2.1 + 2. * cos(T.X * .027) * sin(T.Y * .017));
            };
            M.Turf(Corner(0, 0), Corner(0, 1), Corner(1, 1), Corner(1, 0), [](V Q) {
                const double Light = .43 + .19 * cos(Q.Y * .026) * sin(Q.X * .013) +
                                     .19 * cos(Q.X * .032 + Q.Y * .01) + .13 * sin(Q.Y * .057 + Q.X * .042);
                Finish F(0x204543);
                F.Color = FMath::Lerp(F.Color, Finish(0x80a14c).Color, float(Light * Light));
                return F;
            });
        }
    for (int I = 0; I < Rooms.Num() && I < Count; I++)
    {
        const auto View = Rooms[I]->AsObject();
        const V P = Land(Plot[I]);
        M.Stem(P - Z * 6, P + Z * 2, 66, 57, Finish(0x504642), 36);
        for (auto &Link : View->GetArrayField(TEXT("parents")))
        {
            const int Previous = Link->AsNumber();
            if (Previous < 0 || Previous >= Count)
                continue;
            const V Other = Land(Plot[Previous]), Run = P - Other, Normal = (Run ^ Z).GetSafeNormal();
            const int Steps = FMath::Max(1, FMath::RoundToInt(Run.Size() / 9.));
            V Last = Other;
            for (int K = 1; K <= Steps; K++)
            {
                const double T = K / double(Steps);
                V Next = Other + Run * T + Normal * (sin(Trials::Tau * T) * 5.);
                M.Quad(Last - Normal * 12, Last + Normal * 12, Next + Normal * 12, Next - Normal * 12,
                       Finish(0x805840), Z);
                M.Block(Next + Z + Normal * R.FRandRange(-1.5, 1.5), {3.7, 9.4, 1.32},
                        Stone.Shade(R.FRandRange(.54, 1.1)),
                        FRotator(0, Run.Rotation().Yaw + R.FRandRange(-4., 4.), 0));
                Last = Next;
            }
        }
    }
    for (int I = 0; I < 628; I++)
    {
        const double U = R.FRandRange(-55, 1140), VY = R.FRandRange(-45, 954);
        V O = Land({U, VY});
        double Near = 9999.;
        for (auto &Node : Plot)
            Near = FMath::Min(Near, (O - Land(Node)).Size());
        bool Far = U < 44 || U > 1020 || VY < 110 || VY > 805;
        double Height = Far ? R.FRandRange(65, 149) : R.FRandRange(29, 72);
        if (Far && Near > 143. && I % 3 != 1)
            Pine(M, O - Z * 4, Height, I);
        else if (Near > 108 && I % 5 == 0)
        {
            bool OnRoad = false;
            for (int K = 0; K < Rooms.Num() && K < Count && !OnRoad; K++)
                for (auto &Link : Rooms[K]->AsObject()->GetArrayField(TEXT("parents")))
                {
                    const int Id = Link->AsNumber();
                    if (Id >= 0 && Id < Count &&
                        FMath::PointDistToSegment(O, Land(Plot[K]), Land(Plot[Id])) < 40)
                        OnRoad = true;
                }
            if (!OnRoad)
                Pine(M, O - Z * 3, Height, I);
        }
        else if (Near > 70.)
        {
            double S = R.FRandRange(2, 9);
            M.Oval(O, {S * 1.4, S * 1.16, S * .816}, I % 4 ? Finish(0x3e6739) : Shale, 8, true);
        }
    }
    for (int I = 0; I < 1308; ++I)
    {
        V P(R.FRandRange(-493, 478), R.FRandRange(-817, 284), .3);
        const double S = R.FRandRange(2.5, 8.);
        M.Tri(P - East * 2., P + East * 2., P + V(-2, 3, S), I % 9 ? Finish(0x648149) : Finish(0xe7b05b), Z);
    }
}
struct Hall
{
    Mesh &M;
    const bool Lit;
    const int Tier;
    Finish Wall, Roof, Rim, Oak, Glow, Cloth;
    Hall(Mesh &Out, bool Built, int Level, Finish TileColor)
        : M(Out), Lit(Built), Tier(Level), Wall(Built ? House : Slate), Roof(Built ? TileColor : Shale),
          Rim(Built ? Brass : Iron), Oak(Built ? Beam : Char), Glow(Built ? Window : Iron),
          Cloth(Built ? Wine : Shale)
    {
    }
    void Banner(V P, double H)
    {
        const V Tip = P + Z * H;
        M.Stem(P, Tip, 2, 1.2, Oak);
        M.Oval(Tip, {2.7, 2.7, 3.4}, Rim);
        M.Tri(Tip - Z * 3, Tip + V(3, -27, -8), Tip + V(0, -22, -19), Cloth, South);
        M.Quad(Tip - Z * 3, Tip + V(0, -22, -11), Tip + V(0, -17, -21), Tip - Z * 16, Cloth.Shade(.8), South);
        M.Stem(Tip - Z * 3, Tip + V(3, -27, -8), 1, .45, Rim);
    }
    void HouseAt(V P, double Width, double Height, bool Dormer = true)
    {
        const double D = 23, H = Height + Tier * 2, W = Width;
        V Center = P + Z * H, F = P + South * D;
        M.Block(P + Z * (H / 2), {D, W, H / 2}, Wall);
        M.Block(P + Z * 5, {D + 2, W + 2, 5}, Oak);
        for (int S : {-1, 1})
        {
            for (int Side : {-1, 1})
                M.Block(P + V(Side * D, W * S, H * .5), {3, 3, H * .54}, Oak);
            M.Block(F + V(0, S * W * .7, H * .51), {1.8, 6, 7.8}, Oak);
            M.Block(F + V(-1.8, S * W * .7, H * .51), {1, 4, 5.8}, Glow);
            M.Block(F + V(-3, S * W * .7, H * .51), {.9, .88, 6.1}, Rim);
            M.Block(F + V(-3, S * W * .7, H * .51), {1, 4.4, .83}, Rim);
        }
        M.Block(F + South * 1 + Z * 13, {3, 8, 13}, Oak);
        M.Block(F + South * 4 + Z * 11, {2, 6, 11}, Char);
        M.Oval(F + South * 6 + V(0, 3, 11), {1, 1.4, 1.4}, Rim, 10);
        const double Rise = 29 + Tier * 2;
        M.Tri(Center + East * W + South * D, Center + Z * Rise + South * D, Center - East * W + South * D,
              Wall, South);
        M.Tri(Center + East * W - South * D, Center + Z * Rise - South * D, Center - East * W - South * D,
              Wall, -South);
        for (int S : {-1, 1})
        {
            V Peak = Center + Z * Rise, Side = Center + East * S * (W + 9) - Z * 2;
            for (int K = 0; K < 5; K++)
            {
                V A = FMath::Lerp(Side, Peak, K / 5.) + Z;
                V B = FMath::Lerp(Side, Peak, (K + 1) / 5.) + Z;
                M.Quad(A - South * (D + 7), A + South * (D + 7), B + South * (D + 7), B - South * (D + 7),
                       Roof.Shade(1. + K * .08), Z);
                M.Stem(A - South * (D + 7), A + South * (D + 7), 2, 2, Roof.Shade(.57));
            }
            M.Stem(Side + South * (D + 7), Peak + South * (D + 7), 3.1, 3.1, Rim, 11);
            M.Stem(Side - South * (D + 7), Peak - South * (D + 7), 3., 3., Oak);
            M.Stem(Side + South * (D + 8), Side - South * (D + 8), 2.8, 2.8, Oak);
        }
        M.Stem(Center + Z * (Rise + 1) + South * (D + 10), Center + Z * (Rise + 1) - South * (D + 10), 3.4,
               3.4, Rim, 11);
        if (Dormer)
            M.Block(Center + South * (D + 1) + Z * 11, {2, 6, 6}, Glow, FRotator(0, 0, 45));
        if (Tier >= 2)
            Banner(Center + Z * Rise - South * 9, 29);
    }
    void Spire(V P, double R, double H, bool Tent = false)
    {
        H += Tier * 4;
        const V Top = P + Z * H;
        M.Stem(P, Top, R * 1.11, R, Tent ? Oak : Wall, 16);
        M.Stem(P, P + Z * 8, R * 1.18, R * 1.2, Oak, 16);
        M.Stem(Top - Z * 8, Top, R * 1.1, R * 1.21, Rim, 16);
        for (int I = 0; I < 8; I++)
        {
            const double A = I * Trials::Tau / 8.;
            const V Dir(cos(A), sin(A), 0), Q = Top + Dir * R;
            M.Stem(Q - Z * (.67 * H), Q - Z * 9, 2.6, 2.4, Oak);
            M.Stem(Q - Z * 23 + Dir * 1.2, Q - Z * 13 + Dir * 1.2, 2, 2, Glow);
        }
        const double Cap = Tent ? 1.28 * R : 1.68 * R;
        for (int I = 0; I < 4; ++I)
        {
            double A = I * .25, B = (I + 1) * .25;
            double D = R * (Tent ? 1.56 : 1.42);
            M.Stem(Top + Z * Cap * A, Top + Z * Cap * B, (1 - A) * D + 2, (1 - B) * D + .6,
                   Roof.Shade(.79 + I * .12), 16);
        }
        M.Stem(Top, Top + Z * 4, R * 1.5, R * 1.38, Rim, 16);
        M.Oval(Top + Z * Cap, {3, 3, 6}, Rim, 10);
        if (Tier >= 1)
            Banner(Top + Z * (Cap + 3), 23);
    }
};

void Structure(Mesh &M, const Trials::View &Data)
{
    const int Tier = Data->GetIntegerField(TEXT("tier"));
    const bool Built = Tier > 0;
    FString Key = Data->GetStringField(TEXT("id"));
    const bool Hearthstone = Key == TEXT("Hearthstone"), Forge = Key == TEXT("StormForge");
    const bool SouthSide = Data->GetIntegerField(TEXT("index")) > 6;
    const Finish Roof = Forge ? Finish(0x412d60) : Hearthstone ? Wine : SouthSide ? Finish(0x28796c) : Tile;
    Hall H(M, Built, Tier, Roof);
    const Finish Rim = H.Rim, Glow = H.Glow, Wood = H.Oak;
    const V Start(0, 0, 6);
    M.Stem({0, 0, 0}, Start, 56, 53, Built ? Slate : Finish(0x454650), 32);
    M.Stem(Start, Start + Z * 1.5, 53, 51, Built ? Stone : Shale, 32);
    // All blueprints remain recognizable on an empty save. The walls,
    // pennants and fires take on pigment only when Quest builds the room.
    if (Hearthstone)
    {
        H.HouseAt(Start + V(21, -6, 0), 29, 45);
        M.Block({25, 17, 67}, {7, 7, 26}, Slate);
        M.Block({25, 17, 92}, {9, 9, 4}, Rim);
        M.Block({25, 17, 97}, {6, 6, 1}, Char);
        for (int I = 0; I < 12; I++)
            M.Oval(V(-26, 0, 10) + V(cos(Trials::Tau * I / 12.), sin(Trials::Tau * I / 12.), 0) * 16,
                   {5, 5, 5}, I % 2 ? H.Rim : Slate, 9, true);
        for (int I : {-1, 1})
            M.Stem({-26. - 4 * I, -12, 12}, {-26. + 4 * I, 12, 13}, 3, 3, Wood);
        for (int J = 0; J < 6; J++)
        {
            const V P(-26 + 6 * cos(J), 5 * sin(J), 14);
            M.Stem(P, P + V(1 + cos(J), 5 * cos(J), 19 + 6 * cos(3 * J)), 6, 0,
                   Built ? (J % 2 ? Flame : Candle) : Stone, 11);
        }
        if (Tier >= 2)
            H.Spire({6, -39, 6}, 13, 41);
    }
    if (Key == TEXT("Armory") || Key == TEXT("Workshop"))
    {
        H.HouseAt({9, -6, 6}, 24, 37);
        bool Shop = Key == TEXT("Workshop");
        M.Block({21, 25, 38}, {11, 8, 32}, Stone);
        for (int I = 0; I < 3; I++)
            M.Block({21, 25, 49. + I * 10}, {12, 9, 2.2}, Wood);
        if (Shop)
        {
            V Post(-24, 22, 29);
            M.Stem(Post - South * 16, Post + South * 9, 4, 4, Rim);
            for (int K = 0; K < 12; K++)
            {
                double A = K * Trials::Tau / 12;
                V U(0, cos(A), sin(A)), W(0, cos(A + .524), sin(A + .524));
                M.Stem(Post + U * 21, Post + W * 21, 4, 4, Wood);
                M.Stem(Post + U * 19, Post + U * 25, 3, 3, Rim);
                if (K % 2 == 0)
                    M.Stem(Post, Post + U * 19, 1.6, 2, Wood);
            }
        }
        else
        {
            for (int S : {-1, 1})
            {
                V Hand(-28 + S * 3., -2 + 18. * S, 18);
                V Point = Hand + V(0, -36. * S, 56);
                M.Stem(Hand, Point, 4, .38, Built ? Finish(0xd3e3e7, .32, .58) : Slate);
                M.Stem(Hand + V(0, -12, 3), Hand + V(0, 6, 12), 2.3, 2.3, Rim);
                M.Stem(Hand, Hand + V(0, 2, -9), 2, 3, Wood);
            }
            M.Block({-37, -3, 31}, {3, 13, 13}, H.Cloth, FRotator(0, 0, 45));
            M.Block({-41, -3, 31}, {2, 6, 6}, Rim, FRotator(0, 0, 45));
        }
    }
    if (Key == TEXT("TrainingYard"))
    {
        H.Spire({16, 16, 6}, 19, 31, true);
        for (int K = -1; K <= 1; ++K)
        {
            V P = V(0, -22, 6) + V(17. * K, 10. * K, 0), B = P + Z * (24 + Tier * 3);
            M.Stem(P, B, 3.4, 3., Wood);
            M.Stem(B - South * 4, B + South * 1, 14, 14, Wood, 16);
            M.Stem(B, B + South * 3, 11, 11, Built ? House : Slate, 16);
            M.Stem(B + South * 3, B + South * 4, 7.4, 7.4, H.Cloth, 16);
            M.Stem(B + South * 4, B + South * 5, 3, 3, Glow, 12);
        }
        H.Banner({13, -32, 6}, 79);
    }
    if (Key == TEXT("TrophyHall") || Key == TEXT("Library"))
    {
        H.HouseAt({9, 0, 6}, 34, 43);
        bool Library = Key == TEXT("Library");
        if (Library)
            H.Spire({27, -24, 6}, 15, 59);
        for (int S : {-1, 1})
        {
            V P(-21, 27. * S, 6);
            M.Stem(P, P + Z * 38, 6, 5, Built ? House : Slate, 14);
            M.Stem(P + Z * 37, P + Z * 41, 8, 8, Rim, 14);
            M.Oval(P + Z * 45, {6, 6, 6}, Library ? Glow : H.Cloth, 10, true);
        }
        V Icon(-25, 0, 45);
        if (Library)
        {
            for (int I : {-1, 1})
            {
                M.Block(Icon + East * I * 9, {4, 10, 13}, Wood, FRotator(0, 17 * I, 0));
                M.Block(Icon + East * I * 9 + South * 4, {2, 9, 12}, Built ? Finish(0xf7d97b) : Stone,
                        FRotator(0, 17 * I, 0));
                for (int J = -1; J <= 1; J++)
                    M.Stem(Icon + V(-7, 3. * I, J * 5.), Icon + V(-7, 14. * I, J * 5.), .88, .88, Wood);
            }
        }
        else
        {
            M.Stem(Icon - Z * 14, Icon + Z * 6, 5, 16, Rim, 15);
            M.Stem(Icon - Z * 22, Icon - Z * 14, 12, 5, Rim, 14);
            M.Oval(Icon + Z * 6, {15, 15, 4}, Glow, 14);
            for (int I : {-1, 1})
                M.HornCurve(Icon + East * 10 * I - Z * 8, Icon + East * 34 * I + Z * 4,
                            Icon + East * 12 * I + Z * 7, 4, Rim);
        }
    }
    if (Key == TEXT("Watchtower"))
    {
        H.Spire({0, 0, 6}, 26, 64);
        for (int S : {-1, 1})
            M.Stem({-28, 23. * S, 3}, {-18, 16. * S, 54}, 5, 4, Wood);
        M.Stem({0, 0, 42}, {0, 0, 48}, 38, 39, Wood, 14);
        M.Stem({0, 0, 61}, {0, 0, 66}, 32, 33, Rim, 16);
    }
    if (Key == TEXT("AlchemyLab"))
    {
        H.Spire({10, -9, 6}, 27, 51);
        for (int I = 0; I < 3; I++)
        {
            V P(-22 + I * 14, 4 + I * 15., 25.);
            M.Stem(P - Z * 19, P, 9, 6, Wood);
            M.Oval(P, {11, 11, 14},
                   Built ? (I == 0   ? Tide
                            : I == 1 ? Flame
                                     : Finish(0x9e54dd, .66, .15, .73))
                         : Shale,
                   14, true);
            M.Stem(P + Z * 4, P + Z * 22, 5, 4, Rim);
            M.Stem(P + Z * 20, P + Z * 24, 6, 6, Slate);
        }
    }
    if (Key == TEXT("WarRoom") || Key == TEXT("Bedroom"))
    {
        bool War = Key == TEXT("WarRoom");
        if (War)
        {
            H.Spire({14, -1, 6}, 30, 45, true);
            for (int I : {1, -1})
            {
                H.Banner({-18, I * 36., 6}, 59);
                M.Block({-23, I * 36., 27}, {3, 8, 9}, H.Cloth, FRotator(0, 0, 45));
            }
            M.Stem({-29, 0, 6}, {-29, 0, 21}, 10, 12, Wood);
            M.Stem({-29, 0, 21}, {-29, 0, 24}, 20, 20, Rim, 16);
        }
        else
        {
            H.HouseAt({11, 0, 6}, 31, 34);
            H.HouseAt({-13, -6, 6}, 15, 25);
            for (int I : {1, -1})
                M.Block({-38, I * 14., 11}, {4, 4, 4}, Glow);
        }
    }
    if (Key == TEXT("Garden"))
    {
        M.Stem({8, -8, 6}, {8, -8, 62}, 9, 5, Wood);
        for (int I = 0; I < 13; I++)
        {
            V F(8 + sin(I) * 20, -8 + cos(I) * 19, 48 + I * 2.36);
            M.Stem({8, -8, 23}, F, 3, 2, Wood);
            M.Oval(F, {16, 21, 16.}, Built ? (I % 2 ? Finish(0x80a84b) : Fir) : Shale, 13, true);
            M.Oval(F + South * 12, {3, 4, 4}, I % 3 ? H.Cloth : Glow, 10);
        }
        for (int I = 0; I < 3; I++)
        {
            V Bed(-28 + I * 16, 24., 14);
            M.Block(Bed, {7, 18, 7}, Wood);
            for (int K = -2; K <= 2; K++)
                M.Oval(Bed + East * (K * 7.) + Z * 7, {4, 4, 6}, K < 0 ? Glow : H.Cloth, 9);
        }
    }
    if (Key == TEXT("FishingDock"))
    {
        M.Stem({0, 0, 6}, {0, 0, 12}, 52, 51, Built ? Water : Iron, 34);
        for (int I = -3; I <= 2; ++I)
        {
            M.Block({12., I * 10., 15}, {26, 4.8, 2.}, Wood);
            M.Stem({-17., I * 10., 12}, {-17., I * 10., 22}, 2.5, 2.5, Rim);
        }
        H.HouseAt({19, -12, 16}, 19, 25);
        M.Oval({-26, 17, 16}, {12, 22, 6}, Wood, 18, true);
        M.Oval({-26, 17, 20}, {9, 19, 4}, Char, 18, true);
        M.Stem({-26, 14, 15}, {-26, 14, 60}, 1.7, 1.5, Wood);
        M.Tri({-26, 16, 58}, {-26, 16, 27}, {-30, 37, 30}, Built ? Finish(0xffe6a3) : Slate, South);
    }
    if (Key == TEXT("Vault"))
    {
        for (int I : {-1, 1})
            H.Spire({18, 27. * I, 7}, 15, 43);
        M.Block({1, 0, 27}, {24, 31, 23}, H.Wall);
        M.Block({1, 0, 51}, {29, 35, 6}, Wood);
        M.Stem({-18, 0, 31}, {-28, 0, 31}, 23, 22, Rim, 24);
        M.Stem({-28, 0, 31}, {-31, 0, 31}, 18, 18, Iron, 24);
        for (int K = 0; K < 8; K++)
        {
            double T = K * Trials::Tau / 8;
            M.Stem({-32, 0, 31}, {-32, 17 * cos(T), 31 + 17 * sin(T)}, 1.8, 1.8, Rim);
        }
        M.Oval({-34, 0, 31}, {6, 7, 7}, Glow);
        M.Block({0, 0, 62}, {9, 9, 9}, Rim, FRotator(0, 0, 45));
    }
    if (Forge)
    {
        for (int I : {-1, 1})
        {
            H.Spire({17, 35. * I, 7}, 14, 50);
            M.HornCurve({-4, 36. * I, 8}, {-12, 56. * I, 56}, {-4, 23. * I, 90}, 11, Rim);
        }
        M.Stem({0, 0, 6}, {0, 0, 32}, 33, 31, Iron, 24);
        M.Stem({0, 0, 29}, {0, 0, 37}, 34, 34, Rim, 24);
        M.Oval({0, 0, 38}, {32, 32, 6}, Built ? Finish(0xc74218, .73, 0, .52) : Char, 24, true);
        for (int K = 0; K < 14; K++)
        {
            const double T = K * Trials::Tau / 14.;
            M.Oval({22 * cos(T), 22 * sin(T), 43}, {5, 5, 3}, Built ? Window : Char, 8, true);
        }
        M.Block({-8, 0, 67}, {6, 7, 30}, Iron);
        M.Block({-14, 0, 64}, {2, 3, 21}, Built ? Tide : Slate);
        M.Block({-9, 0, 77}, {8, 22, 5}, Rim);
        M.Block({-5, 0, 93}, {6, 8, 8}, H.Cloth, FRotator(0, 0, 45));
    }
}

} // namespace Hearth

void AMeadowHUD::HavenScene()
{
    using namespace Hearth;
    const auto Panel = Run.Object(TEXT("panel"));
    const Trials::View *State = nullptr;
    const Trials::List *Rooms = nullptr;
    const bool Active = Panel && Panel->TryGetObjectField(TEXT("haven"), State) &&
                        (*State)->TryGetArrayField(TEXT("rooms"), Rooms) && Rooms->Num() == Count;
    if (!Active)
    {
        if (AtHome)
        {
            if (!InFlight && !ShrineMotion.Open)
                PlayerOwner->SetViewTarget(RoadCamera);
            for (auto &Part : HomeParts)
                Part->SetVisibility(false);
            HomeLight->SetVisibility(false);
        }
        AtHome = false;
        return;
    }
    if (!HomeCamera)
    {
        const FRotator Pitch(-Angle, 0, 0);
        HomeCamera = GetWorld()->SpawnActor<ACameraActor>(District - Pitch.Vector() * 1150., Pitch);
        auto *Lens = HomeCamera->GetCameraComponent();
        Lens->SetProjectionMode(ECameraProjectionMode::Orthographic);
        Lens->bConstrainAspectRatio = true;
        Lens->SetAspectRatio(16.f / 9);
        Lens->SetOrthoWidth(1600.f);
        Lens->SetAutoCalculateOrthoPlanes(false);
        Lens->SetOrthoNearClipPlane(8);
        Lens->SetOrthoFarClipPlane(2450);
        Lens->PostProcessSettings = RoadCamera->GetCameraComponent()->PostProcessSettings;
        Lens->PostProcessSettings.DepthOfFieldFocalDistance = 0;
        Lens->PostProcessSettings.BloomIntensity = .29;
        HomeLight = NewObject<UPointLightComponent>(Stage);
        HomeLight->SetMobility(EComponentMobility::Movable);
        HomeLight->SetCastShadows(false);
        HomeLight->SetSourceRadius(42);
        HomeLight->SetAttenuationRadius(218);
        HomeLight->RegisterComponent();
        HomeParts.Add(MakePart(false));
        Mesh Base(false);
        Landscape(Base, *Rooms);
        Base.Apply(HomeParts[0], Surface);
        HomeParts[0]->SetWorldLocation(District);
        HomeTiers.Init(-1, Count);
        HomeTimes.Init(-20.f, Count);
        for (int I = 0; I < Count; ++I)
            HomeParts.Add(MakePart());
    }
    if (!AtHome)
    {
        for (auto &Part : HomeParts)
            Part->SetVisibility(true);
        HomeLight->SetVisibility(true);
        PlayerOwner->SetViewTarget(HomeCamera);
    }
    for (int I = 0; I < Count; ++I)
    {
        const auto Room = (*Rooms)[I]->AsObject();
        const int Tier = Room->GetIntegerField(TEXT("tier"));
        auto *Part = HomeParts[I + 1].Get();
        if (Tier != HomeTiers[I])
        {
            Mesh HallGeometry(false);
            Structure(HallGeometry, Room);
            HallGeometry.Apply(Part, Surface);
            if (AtHome && Tier > HomeTiers[I])
                HomeTimes[I] = Clock;
            HomeTiers[I] = Tier;
        }
        const double T = Trials::Smooth((Clock - HomeTimes[I]) / .48);
        const double Size = Tier > 0 ? 1. : Room->GetBoolField(TEXT("unlocked")) ? .88 : .77;
        const V O = District + Land(Plot[I]);
        Part->SetWorldTransform(FTransform(
            FQuat::Identity, O, V(Size, Size, Size * (.56 + .44 * T + .24 * sin(T * UE_DOUBLE_PI)))));
        if (Room->GetBoolField(TEXT("selected")))
        {
            HomeLight->SetWorldLocation(O + V(-72, -27, 115));
            HomeLight->SetIntensity((I == 13 ? 1870 : 3580) + 120 * sin(Clock * 4) + 5300 * (1 - T));
            HomeLight->SetLightColor(Room->GetBoolField(TEXT("unlocked")) ? FLinearColor(1, .69, .34)
                                                                          : FLinearColor(.46, .73, 1.));
        }
    }
    AtHome = true;
}

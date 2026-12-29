#include "Meadow.h"
#include "Components/PointLightComponent.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include <initializer_list>

namespace QuestRooms
{
using Meadow::Finish;
using Meadow::Mesh;
using Meadow::V;
const V U(0, 0, 1), R(0, 1, 0), F(-1, 0, 0);
const Finish Bronze(0xad7135, .65, .31, .10), Gold(0xeebe60, .59, .29, .18);
const Finish Iron(0x354054, .72, .19), Edge(0x789198, .64, .21, .11), Slate(0x292f49);
const Finish Bone(0xb6a48a, .94, 0, .067), Coal(0x151526), Ember(0xff6934, .72, 0, 2.3);
const Finish Sea(0x5ce3cb, .75, 0, 1.16), Amber(0xffcf61, .68, .05, 1.23);

enum class Hall
{
    Entrance, Vestibule, Gallery, Armory, Return, Locked, Open, Treasure, TreasureReturn, Guardian, Released, Throne
};

// Only use the room the player occupies and the same public boss marker
// and connections as the map. "moving" describes the NEXT path segment.
// A return visit is identified by the current cell still being Cleared.
Hall Read(const FJsonObject &D, FIntPoint Here)
{
    const bool Key = D.GetBoolField(TEXT("key"));
    FString Kind = D.GetStringField(TEXT("room"));
    bool Cleared = false;
    int Exits = 0;
    FIntPoint Boss(-99, -99);
    for (const auto &Cell : D.GetArrayField(TEXT("rooms")))
    {
        const auto &Row = Cell->AsArray();
        if (Row.Num() < 4)
            continue;
        const FIntPoint Pos(int(Row[0]->AsNumber()), int(Row[1]->AsNumber()));
        if (Row[3]->AsString() == TEXT("Boss"))
            Boss = Pos;
        if (Pos != Here)
            continue;
        Cleared = Row[2]->AsString() == TEXT("Cleared");
        if (Row[3]->AsString() == TEXT("Unknown"))
            Kind.Empty();
        if (Row.Num() > 4 && Row[4]->AsArray().Num() == 4)
            for (int I = 0; I < 4; ++I)
                if (Row[4]->AsArray()[I]->AsBool())
                    Exits |= 1 << I;
    }
    if (Kind == TEXT("Entrance"))
        return Cleared ? Hall::Vestibule : Hall::Entrance;
    if (Kind == TEXT("Treasure"))
        return Cleared ? Hall::TreasureReturn : Hall::Treasure;
    if (Kind == TEXT("Elite"))
        return Key ? Hall::Released : Hall::Guardian;
    if (Kind == TEXT("Boss"))
        return Hall::Throne;
    if (Kind == TEXT("Combat"))
    {
        const FIntPoint Offset[] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
        for (int I = 0; I < 4; ++I)
            if ((Exits & (1 << I)) && Here + Offset[I] == Boss)
                return Key ? Hall::Open : Hall::Locked;
        if (Cleared)
            return Hall::Return;
        // Stable on backtracking, independent of Quest's gameplay RNG.
        if ((Here.X * 3 + Here.Y) % 2)
            return Hall::Armory;
    }
    return Hall::Gallery;
}

struct Dressing
{
    uint32 Cloth, Light;
    float Lift, Power;
};

Dressing Palette(Hall H)
{
    switch (H)
    {
    case Hall::Vestibule: return {0x2c4959, 0x7eacc1, 265, 1860};
    case Hall::Entrance: return {0x236161, 0xffce7e, 278, 4900};
    case Hall::Treasure: return {0x713168, 0xffb753, 236, 730};
    case Hall::TreasureReturn: return {0x4e335d, 0x999ada, 236, 870};
    case Hall::Guardian: return {0x184a4c, 0x56ffdf, 0, 2760};
    case Hall::Locked: return {0x663444, 0xff9144, 0, 1830};
    case Hall::Throne: return {0x8c1634, 0xd24232, 0, 1910};
    case Hall::Open: return {0x702338, 0x62dfc2, 285, 2890};
    case Hall::Released: return {0x1d706e, 0x61e8cf, 285, 3950};
    case Hall::Return: return {0x324252, 0x7ba7e9, 223, 1350};
    case Hall::Armory: return {0x6e303d, 0xe49759, 102, 1990};
    default: return {0x344671, 0x90acff, 134, 2530};
    }
}

// Embossed planar ornaments. Raised edges catch the torch light and the
// center ridges stay legible after the stage's depth-of-field pass.
void Jewel(Mesh &M, V P, double W, double Height, Finish Dye)
{
    const V A[] = {P + U * Height, P + R * W, P - U * Height, P - R * W};
    for (int I = 0; I < 4; ++I)
        M.Tri(A[I], A[(I + 1) % 4], P + F * W * .53, Dye.Shade(I == 0 || I == 3 ? 1.22 : .66), F);
}

void Rim(Mesh &M, V P, V A, V B, double Width, Finish Dye, int N = 28)
{
    auto Ring = [&](int I, double Inset) {
        const double T = I * 2. * UE_DOUBLE_PI / N;
        return P + (A - A.GetSafeNormal() * Inset) * cos(T) + (B - B.GetSafeNormal() * Inset) * sin(T);
    };
    for (int I = 0; I < N; ++I)
    {
        V L = Ring(I, 0), H = Ring(I + 1, 0), A1 = Ring(I, Width), B1 = Ring(I + 1, Width);
        V C = (L + A1) * .5 + F * Width * .54, D = (H + B1) * .5 + F * Width * .54;
        M.Quad(L, H, D, C, Dye, F);
        M.Quad(C, D, B1, A1, Dye.Shade(.69), F);
    }
}

void Disk(Mesh &M, V P, double Size, Finish Dye)
{
    M.Stem(P - F * 10, P - F * 4, Size, Size, Iron, 36);
    M.Stem(P - F * 4, P, Size * .98, Size * .89, Bronze, 36);
    M.Stem(P, P + F * 2, Size * .86, Size * .84, Dye, 36);
    Rim(M, P + F * 2, R * Size, U * Size, Size * .08, Gold);
    for (int I = 0; I < 8; ++I)
    {
        double A = I * UE_DOUBLE_PI / 4.;
        M.Oval(P + F * 3 + (R * cos(A) + U * sin(A)) * (Size * .88), V(3, 3, 3), Gold, 8, true);
    }
}

void Chain(Mesh &M, V A, V B, double Drop)
{
    const int N = FMath::Max(2, FMath::RoundToInt((B - A).Length() / 17.));
    auto At = [&](double T) { return FMath::Lerp(A, B, T) - U * (Drop * T * (1. - T) * 4.); };
    for (int I = 0; I < N; ++I)
    {
        const double T = (I + .5) / N;
        const V Along = (At(T + .01) - At(T - .01)).GetSafeNormal();
        Rim(M, At(T), Along * 13, (Along ^ F) * (I % 2 ? 4.9 : 8.), 3.6, I % 2 ? Iron : Edge, 12);
    }
}

void Sun(Mesh &M, V P, double Radius, Finish Light)
{
    for (int I = 0; I < 12; ++I)
    {
        const double A = I * UE_DOUBLE_PI / 6.;
        const V Axis = U * cos(A) + R * sin(A), Side = (Axis ^ F) * (Radius * .082);
        const V Base = P + Axis * Radius * .61;
        M.Tri(Base + Side, Base - Side, P + Axis * Radius * (I % 2 ? .84 : 1.), Light, F);
    }
    Rim(M, P, U * Radius * .54, R * Radius * .54, Radius * .092, Light);
    M.Oval(P, V(.11, .33, .33) * Radius, Light, 28, true);
}

void Drapes(Mesh &M, Hall H, int Side)
{
    const bool Royal = H == Hall::Throne || H == Hall::Open;
    const Finish Silk(Palette(H).Cloth, .95, 0, .14);
    for (int I = 0; I < 2; ++I)
    {
        const V P(201, Side * (I ? 320 : 521), 265);
        const double Half = I ? 34 : 51, Fall = I ? 128 : 183;
        auto At = [&](double X, double Y) {
            const double Q = (X - 9.) / 9., T = Y / 10.;
            const double Point = Royal ? 31 * FMath::Abs(Q) - 15 * cos(Q * 7.) : 42 * (1 - FMath::Abs(Q));
            return P - R * (Half * Q) - U * ((Fall + Point) * T) +
                   F * (6.5 * sin(Q * 6.1 + T) + 6 * T + 3);
        };
        M.Cloth(At, 18, 10, Silk.Woven(Royal ? Meadow::Grain::CutVelvet : Meadow::Grain::Satin).Shade(I ? .66 : 1.));
        for (int K : {1, 17})
        {
            const V Pin = At(K, 0);
            M.Stem(Pin - U * 12, Pin + U * 11, 3, 3, Bronze);
            for (int J = 0; J < 10; ++J)
                M.Stem(At(K, J) + F, At(K, J + 1) + F, 1.45, 1.45, Bronze, 5);
        }
        for (int K = 0; K < 18; ++K)
            M.Stem(At(K, 10) + F, At(K + 1, 10) + F, 1.8, 1.8, Bronze, 5);
        const V Mark = P + F * 16 - U * (I ? 66 : 97);
        const double W = Half * .47;
        if (Royal)
        {
            Jewel(M, Mark, W, W * 1.7, Bronze);
            for (int S : {-1, 1})
                M.HornCurve(Mark + R * (S * W * .55), Mark + R * (S * W * 1.4),
                            Mark + R * (S * W * 1.4) + U * (W * 1.17), 4.2, Gold);
            Jewel(M, Mark + F * W * .49, W * .41, W * .74, Ember);
        }
        else if (H == Hall::Entrance || H == Hall::Vestibule || H == Hall::Released)
            Sun(M, Mark, W * 1.41, Gold);
        else
        {
            Jewel(M, Mark, W, W * 1.6, Bronze);
            Jewel(M, Mark + F * W * .4, W * .62, W * 1.13, Silk);
            Jewel(M, Mark + F * W * .73, W * .26, W * .51, Gold);
        }
    }
}

// Convex reliefs are punched out of the same plate. Give each a rolled
// lip, a slightly crowned face and sharper highlights towards the top.
void Relief(Mesh &M, V P, std::initializer_list<FVector2D> Outline, double Depth, Finish Dye)
{
    V Mid = V::ZeroVector;
    for (auto A : Outline)
        Mid += V(0, A.X, A.Y);
    Mid = P + Mid / double(Outline.size());
    const auto Last = *(Outline.end() - 1);
    V A = P + V(0, Last.X, Last.Y);
    for (auto B : Outline)
    {
        const V End = P + V(0, B.X, B.Y);
        const V C = FMath::Lerp(End, Mid, .16) + F * Depth, D = FMath::Lerp(A, Mid, .16) + F * Depth;
        M.Quad(A, End, C, D, Dye.Shade((A.Z + End.Z) * .5 > Mid.Z ? 1.1 : .49), F);
        M.Tri(C, D, Mid + F * (Depth * 1.26), Dye, F);
        A = End;
    }
}

// A tapered cut, with just one revealed edge catching the light.
void Gouge(Mesh &M, V Start, V Along, V Across, Finish Dye)
{
    M.Tri(Start, Start + Along, Start + Across, Dye.Shade(.25), F);
    M.Tri(Start + Across, Start + Along, Start + Across * 1.57, Dye.Shade(1.35), F);
}

void Seal(Mesh &M, Hall H)
{
    const bool Guard = H == Hall::Guardian, Broken = H == Hall::Released || H == Hall::Open;
    const V Bow(416, -38, 266), End(416, 51, 177);
    const Finish Brass(0xc58b43, .76, .28, .09);
    for (int S : {-1, 1})
    {
        const V Anchor(438, S * 147, 294);
        M.Oval(Anchor, {8, 14, 14}, Bronze, 12, true);
        M.Stem(Anchor, Anchor + F * 12, 8, 5, Iron);
        V To = V(419, S * 39, 222);
        if (Broken)
            To = V(417, S * 135, 174 + S * 29);
        else if (Guard)
            To = S < 0 ? Bow - R * 17 + U * 13 : End + U * 14;
        Chain(M, Anchor + F * 9, To, Broken ? 4 : 16);
    }
    if (Broken)
    {
        // The portcullis has risen, leaving snapped links at either side.
        const V Cap(437, 0, 342);
        Relief(M, Cap, {{-43, 43}, {43, 43}, {28, -19}, {0, -47}, {-28, -19}}, 13, Slate);
        Jewel(M, Cap + F * 16, 18, 34, Bronze);
        Jewel(M, Cap + F * 25, 11, 23, Sea);
        return;
    }
    if (Guard)
    {
        // The bow hangs from its own iron link, against a tapered tabard.
        // Remove the key immediately when Quest records the guardian's fall.
        const Finish Silk(0x0a3940, .94, 0, .099);
        auto At = [](double X, double Y) {
            const double T = 1. - X / 8.;
            return V(460 + 6 * cos(T * 8. + Y * .23), T * 95, 321 - Y * (23 - 6 * FMath::Abs(T)));
        };
        M.Stem({454, -109, 321}, {454, 109, 321}, 5, 5, Bronze);
        M.Cloth(At, 16, 9, Silk.Woven(Meadow::Grain::Satin));
        for (int K : {1, 15})
            for (int I = 0; I < 9; ++I)
                M.Stem(At(K, I) + F, At(K, I + 1) + F, 2, 2, Bronze, 6);
        for (int K = 0; K < 16; ++K)
            M.Stem(At(K, 9) + F, At(K + 1, 9) + F, 2.8, 2.8, Gold, 6);

        const V Stem = (End - Bow).GetSafeNormal(), Cross = (R + U).GetSafeNormal();
        Rim(M, Bow - F * 3, U * 34, R * 34, 15, Brass);
        Rim(M, Bow + F * 4, U * 32, R * 32, 7, Gold);
        M.Stem(Bow + U * 22, Bow - U * 22, 3, 3, Bronze);
        Jewel(M, Bow + F * 3, 9, 14, Sea);
        M.Stem(Bow + Stem * 23, End + Stem * 7, 9, 8, Gold, 12);
        for (int I : {0, 23})
        {
            const V Tooth = End - Stem * I;
            M.Stem(Tooth, Tooth + Cross * (I ? 21 : 29), 6.4, 5.2, Gold);
        }
        for (int I : {34, 44, 87, 96})
            M.Stem(Bow + Stem * I, Bow + Stem * (I + 6), 13, 12, I == 44 ? Amber : Bronze, 10);
        return;
    }

    // The padlock clasps two binding straps across the oak crossbar.
    const V P(417, 0, 209);
    const Finish Oak(0x673733);
    M.Block(P - F * 50, {15, 167, 25}, Oak);
    for (int S : {-1, 1})
    {
        M.Block(P - F * 32 + R * (S * 115), {5, 15, 30}, Iron);
        for (int K : {-1, 1})
        {
            M.Oval(P - F * 27 + V(0, S * 115, K * 17), {4, 5, 5}, Bronze, 8, true);
            Gouge(M, P + V(34, S * 65, K * 13), V(0, S * 37, 2), U * 2, Oak);
        }
        const V Bolt(446, S * 129, 130);
        M.Stem(Bolt, Bolt + F * 12, 11, 8, Bronze);
        Chain(M, Bolt + F * 12, P + V(0, S * 39, -14), 15);
        M.Stem(P + V(9, S * 31, 32), P + V(9, S * 31, 42), 12, 11, Bronze, 12);
    }
    // A continuous bent rod. Joining capped cylinders would leave notches
    // around the outside of the bend, especially against the bright sky.
    M.Patch(17, 35, [&](int I, int J) {
        const double T = FMath::Clamp(J - 1, 0, 32) * (UE_DOUBLE_PI / 32.);
        const double Angle = I * (UE_DOUBLE_PI / 8.);
        const V Radius = R * cos(T) + U * sin(T);
        const V Center = P + V(9, 0, J == 0 || J == 34 ? 25 : 60) + Radius * 31;
        const V Normal = Radius * cos(Angle) + F * sin(Angle);
        return Mesh::PatchSample{Center + Normal * 8, Normal, Edge};
    });
    Relief(M, P, {{-56, 23}, {-43, 38}, {43, 38}, {56, 23}, {48, -28}, {0, -48}, {-48, -28}}, 12, Bronze);
    Relief(M, P + F * 15, {{-37, 25}, {37, 25}, {33, -18}, {0, -35}, {-33, -18}}, 5, Brass);
    for (int S : {-1, 1})
    {
        for (int Z : {-15, 18})
            M.Stem(P + V(-9, S * 41, Z), P + V(-18, S * 41, Z), 5, 4, Gold);
        Gouge(M, P + V(-22, S * 29, -8), V(0, -S * 12, 15), U * 3, Brass);
    }
    const V Hole = P + F * 22 + U * 7;
    M.Stem(Hole, Hole + F * 3, 12, 12, Coal, 20);
    M.Tri(Hole, Hole - U * 28 - R * 10, Hole - U * 28 + R * 10, Coal, F);
}

void DoorPanel(Mesh &M, int S)
{
    M.Block({483, S * 82.5, 175}, {2, 82.5, 175}, 0x200f20);
    for (int K = 0; K < 6; ++K)
    {
        const double Y = S * (15 + K * 27), Top = 204 + sqrt(174 * 174 - Y * Y);
        const Finish Oak(K % 2 ? 0x5a1727 : 0x481626, .94);
        M.Block({475, Y, Top * .5}, {8, 13, Top * .5}, Oak);
        Gouge(M, {466, Y - 6, Top - 18}, {0, 3, -83}, R * 2.3, Oak);
        Gouge(M, {466, Y + 7, 66}, {0, -5, 126}, R * 2.8, Oak);
    }
    for (int Z : {104, 270})
    {
        const V Hinge(460, S * 96, Z);
        M.Block(Hinge, {6, 65, 11}, Iron);
        for (int Y : {-41, 0, 45})
            M.Stem(Hinge + F * 5 + R * Y, Hinge + F * 12 + R * Y, 5, 4, Bronze);
    }
}
void CrownLock(Mesh &M)
{
    const V P(416, 0, 238);
    for (int S : {-1, 1})
    {
        const V Bolt(441, S * 157, 295);
        M.Stem(Bolt, Bolt + F * 12, 12, 8, Bronze);
        Chain(M, Bolt + F * 12, P + R * (S * 53), 26);
    }

    // A horned death mask in beaten steel, with a long animal jaw.
    Relief(M, P, {{-52, 17}, {-37, 47}, {37, 47}, {52, 17}, {40, -15}, {20, -41}, {-20, -41}, {-40, -15}}, 18, Bone);
    for (int S : {-1, 1})
    {
        const V Root = P + V(0, S * 42, 24);
        M.HornCurve(Root, Root + V(8, S * 51, -14), Root + V(-3, S * 69, 59 + S * 9), 19, Bone);
        M.Stem(Root, Root + R * (S * 13), 21, 18, Iron, 14);
        M.Stem(Root + R * (S * 12), Root + R * (S * 19), 19, 16, Bronze, 14);

        const double D = S;
        Relief(M, P + F * 20, {{D * 6, 4}, {D * 43, 17}, {D * 37, -5}, {D * 20, -16}, {D * 8, -8}}, 4, Coal);
        const V Eye = P + F * 27 + R * (S * 20);
        M.Tri(Eye - R * (S * 9) - U, Eye + R * (S * 14) + U * 7, Eye - U * 6, Ember, F);
        Relief(M, P + F * 23, {{D * 5, 5}, {D * 17, 18}, {D * 57, 29}, {D * 43, 13}}, 8, Bronze);
        Relief(M, P + F * 16, {{D * 22, -16}, {D * 47, 2}, {D * 38, -28}, {D * 27, -38}}, 8, Bone.Shade(.68));
        M.HornCurve(P + V(-16, S * 29, -25), P + V(-22, S * 31, -53),
                    P + V(-29, S * 14, -72), 8, Bone);
        for (int K : {0, 1})
        {
            V Jaw = P + V(-15, S * (5 + K * 9), -32);
            M.Stem(Jaw, Jaw + V(-3, -S * 2, K ? -17 : -26), 6, 2.2, Bone, 7);
        }
    }
    Relief(M, P + F * 13, {{-55, 25}, {-34, 53}, {0, 70}, {34, 53}, {55, 25}, {0, 6}}, 11, Iron);
    Jewel(M, P + F * 27 + U * 35, 17, 45, Bronze);
    Jewel(M, P + F * 36 + U * 36, 8, 22, Ember);
    Relief(M, P + F * 24, {{0, -6}, {11, -28}, {-11, -28}}, 3, Coal);
}

// The crown and bands move as one rigid body around the two rear pins.
// Model the concave inside too. It is what the player sees after opening.
const V CofferBase(136, 178, 11);
const V CofferPin = CofferBase - F * 42 + U * 60;

void BuildCrown(Mesh &Top)
{
    const Finish Timber(0x88432a, .81), RimGold(0xbd7332, .64, .38, .08);
    constexpr int Ribs = 24;
    auto Profile = [](int I, double Y, double Offset = 0.) {
        const double A = I * UE_DOUBLE_PI / Ribs;
        return F * (42 - (42 + Offset) * cos(A)) + U * ((48 + Offset) * sin(A)) + R * Y;
    };
    for (int I = 0; I < Ribs; ++I)
    {
        const V Out = (Profile(I, 0) + Profile(I + 1, 0)) * .5 - F * 42;
        const double Grain = .81 + .14 * sin(2.13 * (I / 3));
        auto Panel = [&](double Left, double Right, double Depth, Finish Paint) {
            Top.Quad(Profile(I, Left, Depth), Profile(I, Right, Depth),
                     Profile(I + 1, Right, Depth), Profile(I + 1, Left, Depth),
                     Paint, Depth < 0 ? -Out : Out);
        };
        Panel(-84, 84, 0, Timber.Shade(Grain));
        Panel(-84, 84, -4, Timber.Shade(Grain * .76));
        if (I % 3 == 0 && I)
            for (double D : {0., -4.})
                Top.Stem(Profile(I, -82, D), Profile(I, 82, D), .62, .62, Coal, 5);
        for (int S : {-1, 1})
        {
            const double End = S * 84.;
            Top.Tri(F * 42 + R * End, Profile(I, End), Profile(I + 1, End), Timber, R * S);
            Top.Tri(F * 42 + R * (End - S * 2), Profile(I, End - S * 2, -4),
                    Profile(I + 1, End - S * 2, -4), Timber.Shade(.59), -R * S);
            for (int Y : {S * 52, S * 80})
            {
                Panel(Y - 6, Y + 6, 2.8, RimGold);
                Panel(Y - 5, Y + 5, -5, Bronze);
                for (int J : {-1, 1})
                    Top.Stem(Profile(I, Y + J * 5, 1), Profile(I + 1, Y + J * 5, 1), 2., 2., Gold, 7);
                if (I % 6 == 3)
                {
                    Top.Oval(Profile(I, Y, 3.), {3, 3, 3}, Gold, 10, true);
                    Top.Oval(Profile(I, Y, -5.), {2, 2, 2}, Gold, 8, true);
                }
            }
        }
    }
    for (int S : {-1, 1})
    {
        Top.Block(R * (S * 84) + F * 42 + U * 3., {44, 3, 3}, RimGold);
        Top.Stem(R * (S * 52 - 10), R * (S * 52 + 10), 5., 5., Bronze, 14);
    }
    Top.Block(F * 83 + U * 3, {5, 86, 3}, RimGold);
    Top.Block(F * 87 + U * 6, {3, 11, 9}, Gold);
    Top.Block(F * 91 + U * 6, {1.5, 7, 5}, Bronze);
}

void BuildCoffer(Mesh &M, Mesh &Stars, bool FirstVisit, int Seed)
{
    // process_dungeon_events grants loot on every EnteredRoom, including
    // a cleared cell. Present the real award on both visits.
    FRandomStream Dice(Seed);
    const V P = CofferBase;
    const Finish Oak(0x804027), Inset(0x421f25), Trim(0xac6b32, .74, .32, .082);
    const Finish Rivet(0xdda451, .6, .38, .14);
    // Low flagstones and broken masonry, with a recess around the feet.
    for (int K = -2; K <= 2; ++K)
    {
        const V A = P + V(Dice.FRandRange(-6, 6), K * 49, -8);
        M.Block(A, {61, 24, 8}, Slate.Shade(Dice.FRandRange(.7, 1.2)));
        M.Oval(A + V(-58, 1, 0), {14, 26, 8}, Slate, 10);
    }
    for (int I = 0; I < 19; ++I)
    {
        const double Angle = I * 2.4, Size = Dice.FRandRange(4, 14);
        const V Rubble = P + V(72 * cos(Angle), 120 * sin(Angle), -10);
        M.Oval(Rubble, V(1, 1.49, .72) * Size, Iron.Shade(Dice.FRandRange(.63, 1.43)), 8);
    }
    M.Block(P + U * 29, {41, 83, 29}, Inset);
    for (int I = 0; I < 3; ++I)
    {
        const V Board = P + U * (12 + I * 17);
        M.Block(Board, {42, 84, 8}, Oak.Shade(.72 + I * .11));
        for (int J = 0; J < 7; ++J)
        {
            const V Streak = R * Dice.FRandRange(-74, 34);
            const double Z = Dice.FRandRange(-6, 4), Span = Dice.FRandRange(8, 41);
            Gouge(M, Board + F * 42.3 + Streak + U * Z, R * Span + U, U * 1.8, Oak);
        }
    }
    for (int Z : {5, 56})
        M.Block(P + U * Z, {44, 86, 4}, Trim);
    M.Block(P + U * 58, {37, 78, 1.2}, Coal);
    for (int S : {-1, 1})
    {
        for (int Y : {52, 80})
        {
            const V Band = P + R * (S * Y);
            M.Block(Band + U * 30, {45, 6, 30}, Trim);
            for (int Z : {15, 49})
            {
                M.Oval(Band + F * 46 + U * Z, {2.2, 3, 3}, Rivet, 8, true);
                Gouge(M, Band + F * 45.5 + U * (Z - 7) - R * 5, R * 9 + U * 3, U * 2, Trim);
            }
        }
        for (int J : {-1, 1})
        {
            const V Knuckle = CofferPin + R * (S * 52 + J * 15);
            M.Stem(Knuckle - R * 5, Knuckle + R * 5, 5.2, 5.2, Rivet, 14);
        }
        Rim(M, P + R * (S * 90) + U * 31, R * 11, U * 14, 5, Bronze, 18);
        M.Block(P + R * (S * 90) + U * 42, {15, 6, 5}, Iron);
    }
    const V Clasp = P + F * 45 + U * 42;
    Relief(M, Clasp, {{-19, 14}, {19, 14}, {16, -12}, {0, -23}, {-16, -12}}, 4, Trim);
    Jewel(M, Clasp + F * 6, 9, 13, FirstVisit ? Sea : Amber);
    M.Oval(P + U * 59, {33, 74, 13}, Trim, 28, true);
    for (int I = 0; I < 35; ++I)
    {
        const double T = I * 2.4, D = sqrt((I + .5) / 35.);
        V A = P + V(25. * D * cos(T), 62. * D * sin(T), 74 - D * D * 13);
        const double Width = Dice.FRandRange(6, 10);
        M.Stem(A, A + U * Dice.FRandRange(4, 10), Width, Width, I % 4 == 0 ? Gold : Trim, 12);
    }
    for (int S : {-1, 1})
    {
        const V Gem = P + V(-14, S * 39, 77);
        const uint32 Dye = FirstVisit ? (S > 0 ? 0x3cd7bd : 0xcd2864) : (S > 0 ? 0xa86bed : 0x55a9e8);
        Jewel(M, Gem, 11, 15, Finish(Dye, .72, 0, .63));
        for (int I = 0; I < 3; ++I)
        {
            const V A = P + V(-48. + I * 17., S * (92 + I * 9), -1);
            const int Stack = Dice.RandRange(3, 7);
            for (int J = 0; J < Stack; ++J)
                M.Stem(A + U * J * 3.7, A + U * (J * 3.7 + 3.6), 11, 10, J % 2 ? Gold : Trim, 14);
        }
    }
    for (int I = 0; I < 11; ++I)
    {
        const V A(-26., Dice.FRandRange(-67, 70), Dice.FRandRange(3, 69));
        const double W = Dice.FRandRange(1.1, 2.2);
        Jewel(Stars, A, W, W * 2.46, Finish(0xffed99, 1, 0, 2.2));
    }
}

void Court(Mesh &M, bool Dawn)
{
    // The fanlight sits at the far end of the stair. Keep the gate open
    // beneath its sill, with a cooler reflection on the walk back.
    const V P(662, 0, 154);
    const Finish Day = Dawn ? Amber : Finish(0x8abbd9, .84, 0, .64);
    const Finish Glass = Dawn ? Finish(0x238a87, .62, 0, .47) : Finish(0x2c678b, .69, 0, .32);
    const Finish Ray = Dawn ? Finish(0xf4a042, .65, 0, .64) : Finish(0x6599c8, .67, 0, .46);
    auto Pane = [&](double I, double Radius) {
        const double T = I * UE_DOUBLE_PI / 12.;
        return P + (U * sin(T) + R * cos(T)) * Radius;
    };
    for (int I = 0; I < 12; ++I)
    {
        V A = Pane(I, 38), B = Pane(I + 1, 38), C = Pane(I + 1, 150), D = Pane(I, 150);
        V Tip = Pane(I + .5, I % 2 ? 124 : 87);
        M.Tri(P, A, B, Day, F);
        M.Tri(A, B, Tip, Ray, F);
        M.Tri(B, C, Tip, Glass, F);
        M.Tri(C, D, Tip, Glass.Shade(.47), F);
        M.Tri(D, A, Tip, Glass.Shade(.75), F);
        M.Stem(A, Tip, 2.2, 1.2, Bronze, 6);
        M.Stem(B, Tip, 2.2, 1.2, Bronze, 6);
        M.Stem(A, B, 4.4, 4.4, Bronze);
        M.Stem(A, D, 3.2, 3.2, Iron, 6);
        M.Stem(C, D, 7, 7, Iron);
    }
    M.Block(P, {9, 167, 6}, Bronze);
    for (int S : {-1, 1})
    {
        M.Block(P + V(0, S * 147, -61), {8, 7, 61}, Iron);
        Chain(M, {438, S * 140., 292}, {432, S * 103., 346}, 23);
        // Leaves catch a little of the outside light on the inner lintel.
        for (int K = 0; K < 3; ++K)
        {
            V A(426, S * (129 - 19 * K), 320 + K * 12);
            for (int I = 0; I < 8 - 2 * K; ++I)
            {
                V B = A + V(1, 5 * cos(I + K), -15);
                M.Stem(A, B, 2, 1.75, 0x3a5647, 6);
                V Tip = B + V(-3, (I % 2 ? 13 : -13) * S, -12);
                M.Tri(A, B, Tip, I % 2 ? 0x42825c : 0x70915a, F);
                A = B;
            }
        }
    }
}

void Gallery(Mesh &M, Hall H)
{
    if (H == Hall::Armory)
    {
        for (int S : {-1, 1})
        {
            const V P(155, S * 337, 118);
            for (int J : {-1, 1})
            {
                V Start = P + V(9, J * 37, -74), Tip = P + V(9, -J * 41, 83);
                M.Stem(Start, Tip, 3, 3, Bronze, 8);
                M.Stem(Tip - U * 4, Tip + V(0, -J * 15, 31), 9, 0, Edge, 8);
            }
            Disk(M, P, 43, Finish(0x452134));
            Jewel(M, P + F * 5, 15, 29, Bronze);
        }
    }
    else
    {
        const V P(430, 83, 288);
        for (int S : {-1, 1})
            Chain(M, {441, S * 158., S < 0 ? 337. : 311.}, P + U * 19, S < 0 ? 29. : 11.);
        M.Stem(P - U * 19, P + U * 17, 20, 14, H == Hall::Return ? Iron : Sea, 8);
        M.Stem(P + U * 17, P + U * 29, 21, 4, Bronze);
        M.Stem(P - U * 33, P - U * 18, 5, 23, Bronze);
        for (int I = -1; I <= 1; I++)
            M.Stem(P + V(-14, I * 10, 17), P + V(-17, I * 13, -18), 2, 2, Iron, 6);
    }
}

void Build(Mesh &M, Hall H)
{
    for (int S : {-1, 1})
        Drapes(M, H, S);
    switch (H)
    {
    case Hall::Entrance:
    case Hall::Vestibule: Court(M, H == Hall::Entrance); break;
    case Hall::Treasure:
    case Hall::TreasureReturn: break; // Separate moving platform.
    case Hall::Guardian:
    case Hall::Locked:
    case Hall::Released:
    case Hall::Open: Seal(M, H); break;
    case Hall::Throne: break; // Hinged doors and suspended lock.
    default: Gallery(M, H); break;
    }
}
} // namespace QuestRooms

void AMeadowHUD::DressChamber(FIntPoint Here, bool Entering, bool Animate)
{
    const auto Dungeon = Run.Object(TEXT("dungeon"));
    if (!Dungeon || LastScene.Z != 2)
        return;
    const auto Hall = QuestRooms::Read(*Dungeon, Here);
    if (!Entering && Here == LastRoom && int32(Hall) == RoomStyle)
        return;
    if (!RoomSet)
    {
        RoomSet = MakePart();
        Coffer = MakePart();
        CofferLid = MakePart();
        CofferGlints = MakePart();
        CofferGlints->SetCastShadow(false);
        Meadow::Mesh Top(false);
        QuestRooms::BuildCrown(Top);
        Top.Apply(CofferLid, Surface);
        RoomLamp = NewObject<UPointLightComponent>(Stage);
        RoomLamp->SetMobility(EComponentMobility::Movable);
        RoomLamp->SetCastShadows(false);
        RoomLamp->SetSourceRadius(34);
        RoomLamp->SetAttenuationRadius(267);
        RoomLamp->SetSpecularScale(.16f);
        RoomLamp->RegisterComponent();
    }
    const auto Dye = QuestRooms::Palette(Hall);
    PreviousHeight = Animate && !Entering ? GateHeight : Dye.Lift;
    GateHeight = Dye.Lift;
    RoomStyle = int32(Hall);
    RoomChanged = Animate && !Entering ? Clock : -10;
    Meadow::Mesh Scene(false);
    QuestRooms::Build(Scene, Hall);
    Coffer->ClearAllMeshSections();
    CofferGlints->ClearAllMeshSections();
    if (Hall == QuestRooms::Hall::Treasure || Hall == QuestRooms::Hall::TreasureReturn)
    {
        Meadow::Mesh Loot(false), Glints(false);
        const int Seed = Here.X * 2791 + Here.Y * 467 + Dungeon->GetIntegerField(TEXT("size"));
        QuestRooms::BuildCoffer(Loot, Glints, Hall == QuestRooms::Hall::Treasure, Seed);
        Loot.Apply(Coffer, Surface);
        Glints.Apply(CofferGlints, Surface);
        // A resumed game opens on the settled room. On an actual walk
        // the clasp begins to glow during the last stride, then releases.
        const float UntilPlanted = TravelStart + TravelDuration - Clock;
        if (Animate && Entering && UntilPlanted > 0)
            CofferAt = Clock + FMath::Max(.21f, UntilPlanted * .68f);
        else if (!Animate || Entering || CofferAt < 0)
            CofferAt = Clock - 3;
    }
    else
    {
        CofferAt = -10;
    }
    if (Hall == QuestRooms::Hall::Throne && !DoorLeft)
    {
        Meadow::Mesh Left(false), Right(false), Lock(false);
        QuestRooms::DoorPanel(Left, -1);
        QuestRooms::DoorPanel(Right, 1);
        QuestRooms::CrownLock(Lock);
        DoorLeft = MakePart();
        DoorRight = MakePart();
        Skull = MakePart();
        Left.Apply(DoorLeft, Surface);
        Right.Apply(DoorRight, Surface);
        Lock.Apply(Skull, Surface);
    }
    Scene.Apply(RoomSet, Surface);
    RoomLamp->SetLightColor(Meadow::Finish(Dye.Light).Color);
}

bool AMeadowHUD::IsGateChained() const
{
    const auto Hall = QuestRooms::Hall(RoomStyle);
    return Hall == QuestRooms::Hall::Locked || Hall == QuestRooms::Hall::Guardian;
}

void AMeadowHUD::ChamberPose(bool Inside, float Door)
{
    Gate->SetVisibility(Inside);
    if (!RoomSet)
        return;
    RoomSet->SetVisibility(Inside);
    const auto Hall = QuestRooms::Hall(RoomStyle);
    const bool Cache = Inside && !InAisle() &&
                       (Hall == QuestRooms::Hall::Treasure || Hall == QuestRooms::Hall::TreasureReturn);
    Coffer->SetVisibility(Cache);
    CofferLid->SetVisibility(Cache);
    if (!Cache)
        CofferGlints->SetVisibility(false);
    InspectCoffer = 0;
    RoomLamp->SetVisibility(Inside);
    const bool Throne = Inside && RoomStyle == int32(QuestRooms::Hall::Throne);
    if (DoorLeft)
    {
        DoorLeft->SetVisibility(Throne);
        DoorRight->SetVisibility(Throne);
        Skull->SetVisibility(Throne);
    }
    if (!Inside)
        return;
    // The gate is the exit. Raise it while the traveller approaches and
    // settle the bars behind him as he steps away in the next room.
    const float Phase = FMath::SmoothStep(0., .72, Clock - RoomChanged);
    const float Lift = FMath::Lerp(PreviousHeight, GateHeight, Phase);
    // A sealed passage leads to the boss or holds the key. The hero
    // must use a side corridor until Quest releases the chains.
    const float Opening = IsGateChained() ? 0.f
                          : OnLocation    ? Door
                          : Retreat       ? 0.f
                                          : FMath::SmoothStep(.0f, WalkPath.Cut * .78f, Travel);
    Gate->SetWorldLocation(FVector(0, 0, FMath::Lerp(Lift, 295.f, Opening)));
    const float Torch = QuestRooms::Palette(Hall).Power * (1 + .049f * sin(6.31f * Clock));
    if (Cache)
    {
        const float Age = Clock - CofferAt;
        auto Ease = [Age](float From, float To) { return FMath::SmoothStep(From, To, Age); };
        const float Swing = Ease(0, .48f);
        const float Rock = Ease(.33f, .49f) - Ease(.49f, .67f);
        const float Bounce = Ease(.52f, .67f) - Ease(.67f, .83f);
        const float Angle = 103 * Swing + 5.7f * Rock - 1.6f * Bounce;
        CofferLid->SetWorldLocationAndRotation(QuestRooms::CofferPin, FRotator(-Angle, 0, 0));
        // Light escapes the seam before picking out the gold and gems.
        const float Clasp = Ease(-.21f, .02f) - Ease(.02f, .26f);
        const float Flare = Ease(.04f, .34f) - Ease(.34f, .92f);
        RoomLamp->SetWorldLocation(FVector(56, 178, 72 + 94 * Swing));
        RoomLamp->SetIntensity(Torch * (.23f + .77f * Swing) + 470 * Clasp + 1490 * Flare);
        const float Shine = Ease(.22f, .55f) * (1 - Ease(.84f, 1.57f));
        CofferGlints->SetVisibility(Shine > .005f);
        if (Shine > .005f)
        {
            CofferGlints->SetWorldLocation(QuestRooms::CofferBase + FVector(0, 0, 79 + 43 * Ease(.22f, 1.57f)));
            CofferGlints->SetWorldScale3D(FVector(1, Shine, Shine));
        }
        if (OnLocation)
            InspectCoffer = Ease(-.13f, .31f) * (1 - Ease(.76f, 1.24f));
    }
    else
    {
        RoomLamp->SetWorldLocation(FVector(282, 0, 236));
        RoomLamp->SetIntensity(Torch);
    }
    if (Throne)
    {
        // On a clear, the chained crest rises and the two doors swing on
        // their own jambs. A retreat leaves the lock and both leaves shut.
        const float Elapsed = Clock - TravelStart;
        const bool Victory = !OnLocation && !WalkPath.Room && !Retreat;
        const float Open = Victory ? FMath::SmoothStep(.005f, 1.01f, Elapsed) : 0;
        const float Rise = Victory ? FMath::SmoothStep(-.24f, .52f, Elapsed) : 0;
        Skull->SetWorldLocation({0, 0, 142 * Rise});
        for (int Side : {-1, 1})
        {
            const FVector Jamb(476, Side * 165., 0);
            const FQuat Turn = FRotator(0, Side * 79 * Open, 0).Quaternion();
            (Side < 0 ? DoorLeft : DoorRight)
                ->SetWorldLocationAndRotation(Jamb - Turn.RotateVector(Jamb), Turn);
        }
        RoomLamp->SetLightColor(FMath::Lerp(Meadow::Finish(QuestRooms::Palette(Hall).Light).Color,
                                            FLinearColor(.52f, .75f, 1.f), Open));
        RoomLamp->SetIntensity(QuestRooms::Palette(Hall).Power + Open * 7100);
    }
}

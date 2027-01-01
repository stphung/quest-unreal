#include "Meadow.h"
#include "Forging.h"
#include "Components/PointLightComponent.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include <initializer_list>

namespace QuestRooms
{
using Meadow::Finish;
using Meadow::Grain;
using Meadow::Mesh;
using Meadow::V;
const V U(0, 0, 1), R(0, 1, 0), F(-1, 0, 0);
const Finish Bronze(Grain::Bronze, 0xcb8946, .46), Gold(Grain::Gold, 0xffcc64, .39);
const Finish Link(Grain::WornSteel, 0x98b3c8, .5, .73), Tarnish(Grain::Iron, 0x57667a, .59, .67);
const Finish Filigree(Grain::Gold, 0xffcd68, .43, .86, .14);
const Finish Iron(Grain::Iron, 0x465979), Edge = Meadow::Forging::Steel, Slate(Grain::Stone, 0x292f49);
const Finish Bone(Grain::Bone, 0xb6a48a), Ember(Grain::Crystal, 0xff6934, .27, 0, 2.3);
const Finish Sea(Grain::Crystal, 0x5ce3cb, .27, 0, 1.16), Amber(Grain::Crystal, 0xffcf61, .27, 0, 1.23);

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
    case Hall::Throne: return {0x8c1634, 0xff865d, 0, 2560};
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
        Rim(M, At(T), Along * 13, (Along ^ F) * (I % 2 ? 4.9 : 8.), 3.6, I % 2 ? Tarnish : Link, 12);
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
    M.Oval(P, V(.11, .37, .37) * Radius, Meadow::Forging::BlueSteel, 20, true);
    Jewel(M, P + F * (Radius * .12), Radius * .193, Radius * .275, Sea);
}

// Cut the cloth, piping and appliqué on the same flat pattern. Reshape
// carries their normals into the gathers without stretching the weave.
void Banner(Mesh &M, V P, double Half, double Fall, Hall H, Finish Silk, bool Tabard = false)
{
    const bool Royal = H == Hall::Throne || H == Hall::Open;
    const Finish Thread = Filigree.Woven(Grain::Braid, 1.12f, .55f);
    const Finish Stitch = Filigree.Woven(Grain::Satin).Shade(.72);
    auto Length = [&](double Q) {
        const double Tip = sqrt(Q * Q + .0016);
        return Fall + (Royal ? 31. * Tip - 15. * cos(Q * 7.) : (Tabard ? 54. : 42.) * (1. - Tip));
    };
    // The first few centimetres are gathered onto the rail. Away from
    // the rail the narrow pleats open into deeper, drifting folds.
    auto Pleat = [&](double Q, double T) {
        const double A = Q * 8.9 + .76 * sin(T * 3.1 + Q + P.Y * .01);
        return sin(A) + .31 * sin(2. * A - .76 + T) + .24 * sin(Q * 16. - T * 3.);
    };
    constexpr int Across = 64, Down = 28;
    const int32 First = M.FirstVertex();
    M.Patch(Across + 1, Down + 1, [&](int I, int J) -> Mesh::PatchSample {
        const double Q = 2. * I / Across - 1., T = double(J) / Down;
        const double Dye = .89 + .22 * Pleat(Q, T * Length(Q) / Fall) - .16 * T;
        return {P + R * (Half * Q) - U * (Length(Q) * T), F, Silk.Shade(Dye)};
    });

    // Rounded welts and a fine inner line. Both meet at the mitre
    // even on a forked tail. The two sides are cut on the straight grain.
    auto Welt = [&](double Inset, double Width, Finish Yarn) {
        const double Limit = 1. - Inset / Half;
        for (int Side : {-1, 1})
        {
            const double Q = Side * Limit;
            M.Patch(7, Down + 1, [&](int I, int J) -> Mesh::PatchSample {
                const double A = (I - 3.) * .5;
                const V N = F * cos(A) + R * sin(A);
                const V Edge = P + R * (Half * Q) - U * ((Length(Q) - Inset) * J / Down);
                return {Edge + F * .42 + N * Width, N, Yarn};
            }, [&](int I, int, V Point, Grain) {
                // Run the warp down this open strip. The rounded edge spans
                // three radians and needn't fit a whole repeat across it.
                return V(0., (I - 3.) * .5 * Width, Point.Z - P.Z);
            });
        }
        const int32 Start = M.FirstVertex();
        M.Patch(Across + 1, 7, [&](int I, int J) -> Mesh::PatchSample {
            const double Q = Limit * (2. * I / Across - 1.);
            const double A = (J - 3.) * .5;
            const V N = F * cos(A) - U * sin(A);
            const V Edge = P + R * (Half * Q) - U * (Length(Q) - Inset);
            return {Edge + F * .48 + N * Width, N, Yarn};
        });
        M.WrapGrain(Start, Across + 1, 7);
    };
    Welt(1.2, Tabard ? 2.4 : 1.58, Thread);
    Welt(Half * .16, .76, Stitch);

    if (!Tabard)
    {
        const V Mark = P + F * .66 - U * (Fall * .53);
        const double W = Half * .47;
        const bool Treasure = H == Hall::Treasure || H == Hall::TreasureReturn;
        if (H == Hall::Entrance || H == Hall::Vestibule || H == Hall::Released)
            Sun(M, Mark, W * 1.41, Thread);
        else
        {
            // A padded embroidered lozenge. Subdivide the outline as
            // well as the centre so its edges bend over every pleat.
            const V Corner[] = {U * 1.6, R, -U * 1.6, -R, U * 1.6};
            const Finish Field = Silk.Shade(.31);
            const Finish Eye = (Royal ? Ember : Treasure ? Sea : Filigree).Woven(Grain::Satin);
            M.Patch(49, 10, [&](int I, int J) -> Mesh::PatchSample {
                const int K = FMath::Min(I / 12, 3);
                const V Axis = FMath::Lerp(Corner[K], Corner[K + 1], I / 12. - K);
                constexpr double Radius[] = {1., .95, .89, .81, .75, .69, .48, .42, .32, 0.};
                constexpr double Rise[] = {0., .8, 1.1, .8, .15, .12, .12, .68, .9, 1.4};
                const Finish Yarn = J < 4 || J == 7 ? Thread : J < 7 ? Field : Eye;
                return {Mark + Axis * (W * Radius[J]) + F * Rise[J], F, Yarn.Shade(.74 + Rise[J] * .24)};
            });
            if (Royal)
                for (int S : {-1, 1})
                    M.HornCurve(Mark + R * (S * W * .88), Mark + R * (S * W * 1.4),
                                Mark + R * (S * W * 1.4) + U * (W * 1.17), 2.6, Thread);
        }
        for (double Distance : {-.33, .34})
            Jewel(M, Mark + U * (Distance * Fall), Half * .087, Half * .15, Thread);
    }
    M.Reshape([&](V Point) {
        const double Q = (Point.Y - P.Y) / Half, T = (P.Z - Point.Z) / Fall;
        const double Fold = FMath::Min(Half * .135, 8.) * (.19 + .81 * FMath::SmoothStep(0., .29, T));
        return Point + F * (Fold * Pleat(Q, T) + 5. * T) + R * (2.6 * T * sin(4. * T + Q))
                     - U * (2.2 * (1. + cos(Q * 4. * UE_DOUBLE_PI)) * (1. - T));
    }, First);
    for (int K = -2; K <= 2; ++K)
    {
        const V Pin = P + R * (Half * .45 * K);
        M.Stem(Pin - U * 9., Pin + U * 10., 3., 3., Thread, 12);
        M.Stem(Pin - U * 5., Pin + F * 3. - U * 5., 3.4, 3.15, Bronze, 12, true);
        M.Oval(Pin + F * 3. - U * 5., {1.6, 2.4, 2.4}, Gold, 10, true);
    }
}

void Drapes(Mesh &M, Hall H, int Side)
{
    const bool Royal = H == Hall::Throne || H == Hall::Open;
    const Finish Silk(Royal ? Grain::CutVelvet : Grain::Satin, Palette(H).Cloth, -1, -1, .14);
    Banner(M, {201, Side * 521., 265}, 51, 183, H, Silk);
    Banner(M, {201, Side * 320., 265}, 34, 128, H, Silk.Shade(.66));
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
    const Finish Brass(Grain::Bronze, 0xe9ab60, .49, .88, .06);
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
        M.Stem({454, -109, 321}, {454, 109, 321}, 5, 5, Bronze, 16);
        Banner(M, {454., 0., 316.}, 95., 153., H, Finish(Grain::Satin, 0x0a3940, -1, -1, .099), true);

        const V Stem = (End - Bow).GetSafeNormal(), Cross = (R + U).GetSafeNormal();
        Rim(M, Bow - F * 3, U * 34, R * 34, 15, Brass);
        Rim(M, Bow + F * 4, U * 32, R * 32, 7, Filigree);
        M.Stem(Bow + U * 22, Bow - U * 22, 3, 3, Bronze);
        Jewel(M, Bow + F * 3, 9, 14, Sea);
        M.Stem(Bow + Stem * 23, End + Stem * 7, 9, 8, Filigree, 12);
        for (int I : {0, 23})
        {
            const V Tooth = End - Stem * I;
            M.Stem(Tooth, Tooth + Cross * (I ? 21 : 29), 6.4, 5.2, Filigree);
        }
        for (int I : {34, 44, 87, 96})
            M.Stem(Bow + Stem * I, Bow + Stem * (I + 6), 13, 12, I == 44 ? Amber : Bronze, 10);
        return;
    }

    // The padlock clasps two binding straps across the oak crossbar.
    const V P(417, 0, 209);
    const Finish Oak(Grain::Wood, 0x673733);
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
    M.Stem(Hole, Hole + F * 3, 12, 12, Meadow::Forging::Oxide, 20);
    M.Tri(Hole, Hole - U * 28 - R * 10, Hole - U * 28 + R * 10, Meadow::Forging::Oxide, F);
}

// A hammered strap has a dark return and two narrow burnished edges.
void Strap(Mesh &M, V P, V A, V B, Finish Body, Finish Lip)
{
    const V End = B.GetSafeNormal() * 1.7;
    M.Quad(P - A - B + End, P + A - B + End, P + A + B - End, P - A + B - End, Body, F);
    for (int S : {-1, 1})
    {
        const V Outer = P + B * S - F * 1.6;
        const V Inner = P + (B - End) * S;
        M.Quad(Outer - A, Outer + A, Inner + A, Inner - A, Lip, F);
    }
}

void DoorPanel(Mesh &M, int S)
{
    M.Block({483, S * 82.5, 175}, {2, 82.5, 175}, Finish(Grain::Wood, 0x200f20));
    for (int K = 0; K < 6; ++K)
    {
        const double Y = S * (15 + K * 27), Top = 204 + sqrt(174 * 174 - Y * Y);
        const Finish Oak(Grain::Wood, K % 2 ? 0x9c4733 : 0x713123, .56);
        M.Block({475, Y, Top * .5}, {8, 13, Top * .5}, Oak);
        const V Rail(466.8, Y - 12., 0.);
        M.Quad(Rail, Rail + R * 2.6 + F * 1.8, Rail + R * 2.6 + F * 1.8 + U * Top,
               Rail + U * Top, Oak.Shade(1.47), F);
        Gouge(M, {466, Y - 6, Top - 18}, {0, 3, -83}, R * 2.3, Oak);
        Gouge(M, {466, Y + 7, 66}, {0, -5, 126}, R * 2.8, Oak);
    }
    for (int Z : {104, 270})
    {
        const V Hinge(460, S * 96, Z);
        M.Block(Hinge, {6, 65, 11}, Iron);
        Strap(M, Hinge + F * 7.8, R * 65, U * 10, Tarnish, Edge);
        Jewel(M, Hinge + F * 8 + R * (-S * 63), 12, 13, Filigree);
        for (int Y : {-41, 0, 45})
            M.Stem(Hinge + F * 5 + R * Y, Hinge + F * 12 + R * Y, 5, 3, Filigree);
    }
}

void CrownLock(Mesh &M)
{
    TGuardValue<bool> Keep(M.KeepFacets, true);
    const V P(416, 0, 238);
    for (int S : {-1, 1})
    {
        const V Bolt(441, S * 157, 295);
        M.Stem(Bolt, Bolt + F * 12, 12, 8, Bronze);
        Chain(M, Bolt + F * 12, P + R * (S * 53), 26);
    }

    // Chased steel forehead, cheek guards and gilt bindings on the horned mask.
    const Finish Plate(Grain::WornSteel, 0x586c8b, .38, .86);
    const Finish Ivory(Grain::Horn, 0xffdf9f, .38);
    const Finish Bright(Grain::Steel, 0xafd7f5, .32, .87);
    Relief(M, P, {{-52, 17}, {-37, 47}, {37, 47}, {52, 17}, {40, -15}, {20, -41}, {-20, -41}, {-40, -15}}, 18, Bone.Shade(1.47));
    for (int S : {-1, 1})
    {
        const V Root = P + V(0, S * 42, 24);
        M.HornCurve(Root, Root + V(8, S * 51, -14), Root + V(-3, S * 69, 59 + S * 9), 19, Ivory);
        M.Stem(Root, Root + R * (S * 13), 21, 18, Iron, 14);
        M.Stem(Root + R * (S * 12), Root + R * (S * 19), 19, 16, Filigree, 14);
        M.Stem(Root + R * (S * 20), Root + R * (S * 23), 16, 14, Gold, 14);

        const double D = S;
        Relief(M, P + F * 20, {{D * 6, 4}, {D * 43, 17}, {D * 37, -5}, {D * 20, -16}, {D * 8, -8}}, 4, Bone.Shade(.052));
        const V Eye = P + F * 27 + R * (S * 20);
        M.Tri(Eye - R * (S * 9) - U, Eye + R * (S * 14) + U * 7, Eye - U * 6, Ember, F);
        Relief(M, P + F * 23, {{D * 5, 5}, {D * 17, 18}, {D * 57, 29}, {D * 43, 13}}, 8, Filigree);
        Relief(M, P + F * 16, {{D * 22, -16}, {D * 47, 2}, {D * 38, -28}, {D * 27, -38}}, 8, Plate);
        M.Tri(P + V(-25, D * 24, -15), P + V(-20, D * 46, 1),
              P + V(-24, D * 28, -31), Bright, F);
        M.HornCurve(P + V(-16, S * 29, -25), P + V(-22, S * 31, -53),
                    P + V(-29, S * 14, -72), 8, Bone);
        for (int K : {0, 1})
        {
            V Jaw = P + V(-15, S * (5 + K * 9), -32);
            M.Stem(Jaw, Jaw + V(-3, -S * 2, K ? -17 : -26), 6, 2.2, Bone, 7);
        }
    }
    Relief(M, P + F * 13, {{-55, 25}, {-34, 53}, {0, 70}, {34, 53}, {55, 25}, {0, 6}}, 11, Plate);
    for (int S : {-1, 1})
    {
        const V Point = P + F * 27 + U * 33;
        M.Tri(Point - U * 23, Point + R * (S * 34) + U * 17 - F * 3, Point + F * 5, Bright, F);
    }
    Jewel(M, P + F * 27 + U * 35, 17, 45, Filigree);
    Jewel(M, P + F * 36 + U * 36, 12, 30, Meadow::Forging::Oxide);
    Jewel(M, P + F * 40 + U * 36, 8, 22, Ember);
    Relief(M, P + F * 24, {{0, -6}, {11, -28}, {-11, -28}}, 3, Bone.Shade(.052));
}

// The crown and bands move as one rigid body around the two rear pins.
// Model the concave inside too. It is what the player sees after opening.
const V CofferBase(136, 178, 11);
const V CofferPin = CofferBase - F * 42 + U * 60;

void BuildCrown(Mesh &Top)
{
    TGuardValue<bool> Keep(Top.KeepFacets, true);
    const Finish Timber(Grain::Wood, 0x773a25, .56), RimGold(Grain::Bronze, 0xe49d4c, .46);
    constexpr int Ribs = 64;
    auto Profile = [](int I, double Y, double Offset = 0.) {
        const double A = I * UE_DOUBLE_PI / Ribs;
        return F * (42 - (42 + Offset) * cos(A)) + U * ((48 + Offset) * sin(A)) + R * Y;
    };
    // Ellipse normals run continuously across each bent stave and metal strap.
    auto Panel = [&](int Begin, int Count, double L, double H, double Depth, Finish Paint) {
        Top.Patch(Count + 1, 2, [&](int K, int J) -> Mesh::PatchSample {
            const int I = Begin + K;
            const double A = I * UE_DOUBLE_PI / Ribs;
            const V Out = (U * (42 + Depth) * sin(A) - F * (48 + Depth) * cos(A)).GetSafeNormal();
            return {Profile(I, (Depth < 0) == bool(J) ? H : L, Depth), Depth < 0 ? -Out : Out, Paint};
        });
    };
    const int32 Start = Top.FirstVertex();
    for (int B = 0; B < 8; ++B)
    {
        const double Dye = .89 + .17 * sin(2.13 * B);
        Panel(B * (Ribs / 8), Ribs / 8, -84, 84, 0, Timber.Shade(Dye));
        Panel(B * (Ribs / 8), Ribs / 8, -84, 84, -4, Timber.Shade(Dye * .76));
    }
    Top.AlongTimber(Start, R);
    for (int I = Ribs / 8; I < Ribs; I += Ribs / 8)
        for (double D : {0., -4.})
            Top.Stem(Profile(I, -82, D), Profile(I, 82, D), .54, .54, Timber.Shade(.15), 6);
    for (int S : {-1, 1})
    {
        const double End = S * 84.;
        for (int I = 0; I < Ribs; ++I)
        {
            Top.Tri(F * 42 + R * End, Profile(I, End), Profile(I + 1, End), Timber, R * S);
            Top.Tri(F * 42 + R * (End - S * 2), Profile(I, End - S * 2, -4),
                    Profile(I + 1, End - S * 2, -4), Timber.Shade(.59), -R * S);
        }
        for (int Y : {S * 52, S * 80})
        {
            Panel(0, Ribs, Y - 6, Y + 6, 2.8, RimGold);
            Panel(0, Ribs, Y - 6, Y + 6, -5, Meadow::Forging::BlueSteel);
            for (int Sign : {-1, 1})
                for (int Face : {-1, 1})
                    Top.Patch(Ribs + 1, 3, [&](int I, int J) -> Mesh::PatchSample {
                        const int Step = Sign * Face > 0 ? 2 - J : J;
                        const double A = I * UE_DOUBLE_PI / Ribs;
                        const V Normal = (U * (42 * sin(A)) - F * (48 * cos(A))).GetSafeNormal() * Face;
                        const double Depth = (Face < 0 ? -5.1 : 2.9) + Face * (Step == 1 ? 1.34 : .04);
                        return {Profile(I, Y + Sign * (4. + Step), Depth),
                                (Normal + R * (Sign * (Step - 1) * 1.12)).GetSafeNormal(), Gold};
                    });
            for (int I = 8; I < Ribs; I += 16)
            {
                Top.Oval(Profile(I, Y, 3.), {3, 3, 3}, Gold, 14, true);
                Top.Oval(Profile(I, Y, -6.), {3.1, 3.1, 3.1}, Filigree, 14, true);
            }
        }
    }
    for (int S : {-1, 1})
    {
        Top.Block(R * (S * 84) + F * 42 + U * 3., {44, 3, 3}, RimGold);
        Top.Stem(R * (S * 52 - 10), R * (S * 52 + 10), 5., 5., Bronze, 14);
    }
    // The inside of the lid faces the player after the hinge swings open.
    const V Badge = Profile(42, 0, -6);
    const V Slant = (F * -.5 - U * .866).GetSafeNormal();
    const V Rise = (F * .866 - U * .5).GetSafeNormal();
    const V A[] = {Rise * 17, R * 14, -Rise * 17, -R * 14, Rise * 17};
    for (int I = 0; I < 4; ++I)
    {
        Top.Quad(Badge + A[I], Badge + A[I + 1], Badge + A[I + 1] * .73 + Slant * 3.,
                 Badge + A[I] * .73 + Slant * 3., Filigree, Slant);
        Top.Tri(Badge + A[I] * .73 + Slant * 3., Badge + A[I + 1] * .73 + Slant * 3.,
                Badge + Slant * 8., Finish(Grain::Crystal, 0x0f716e, .25, 0, .36), Slant);
    }
    Top.Block(F * 83 + U * 3, {5, 86, 3}, RimGold);
    Top.Block(F * 87 + U * 6, {3, 11, 9}, Gold);
    Top.Block(F * 91 + U * 6, {1.5, 7, 5}, Bronze);
}

// A rolled edge catches a narrow moving reflection around the recessed face.
void Sovereign(Mesh &M, V Base, V Axis, double Size, double H, double Spin, bool VisibleFace)
{
    const V N = Axis.GetSafeNormal();
    const Finish GoldFace(Grain::Gold, 0xffc759, .29, .99);
    const Finish EdgeGold(Grain::Gold, 0xffda79, .235, .99);
    Meadow::Forging::Turn(M, N, {{0, Size * .92, .66, GoldFace},
                                  {H * .2, Size, .92, EdgeGold},
                                  {H * .72, Size, .95, GoldFace},
                                  {H, Size * .93, 1.15, EdgeGold},
                                  {H, Size * .82, 1., EdgeGold},
                                  {H * .82, Size * .75, .91, GoldFace}}, Base);
    if (!VisibleFace)
        return;
    const V A = (N ^ R).GetSafeNormal(), B = N ^ A;
    const V X = (A * cos(Spin) + B * sin(Spin)) * Size;
    const V Y = N ^ X;
    const V C = Base + N * (H * .82);
    const V Points[] = {Y * .63, X * .48, -Y * .63, -X * .48, Y * .63};
    for (int J = 0; J < 4; ++J)
        M.Tri(C + Points[J], C + Points[J + 1], C + N * .87, EdgeGold, N);
}

void BuildCoffer(Mesh &M, Mesh &Stars, bool FirstVisit, int Seed)
{
    TGuardValue<bool> Keep(M.KeepFacets, true);
    // process_dungeon_events grants loot on every EnteredRoom, including
    // a cleared cell. Present the real award on both visits.
    FRandomStream Dice(Seed);
    const V P = CofferBase;
    const Finish Oak(Grain::Wood, 0xad5b32, .5), Inset(Grain::Wood, 0x421f25), Trim(Grain::Bronze, 0xd49047, .46);
    const Finish Rivet(Grain::Gold, 0xffcf69, .34, .9, .075);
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
        M.Oval(Rubble, V(1, 1.49, .72) * Size, Slate.As(Grain::Rock).Shade(Dice.FRandRange(.63, 1.43)), 8);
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
    for (int Z : {5, 56})
        Strap(M, P + F * 44.8 + U * Z, R * 86, U * 4, Bronze, Rivet);
    M.Block(P + U * 58, {37, 78, 1.2}, Inset.Shade(.28));
    for (int S : {-1, 1})
    {
        for (int Y : {52, 80})
        {
            const V Band = P + R * (S * Y);
            M.Block(Band + U * 30, {45, 6, 30}, Trim);
            Strap(M, Band + U * 30 + F * 46.6, U * 29, R * 6, Link, Rivet);
            for (int Z : {12, 31, 49})
            {
                M.Oval(Band + F * 47.5 + U * Z, {2.7, 2.9, 2.9}, Rivet, 14, true);
                Gouge(M, Band + F * 46.8 + U * (Z - 7) - R * 5, R * 9 + U * 3, U * 2, Trim);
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
    Relief(M, Clasp + F * 5, {{-16, 11}, {16, 11}, {13, -10}, {0, -19}, {-13, -10}}, 2, Tarnish);
    Jewel(M, Clasp + F * 8, 11, 16, Rivet);
    Jewel(M, Clasp + F * 11, 8, 12, FirstVisit ? Sea : Amber);
    M.Oval(P + U * 59, {33, 74, 13}, Bronze.Shade(.67), 36, true);
    for (int I = 0; I < 35; ++I)
    {
        const double T = I * 2.4, D = sqrt((I + .5) / 35.);
        V A = P + V(25. * D * cos(T), 62. * D * sin(T), 74 - D * D * 13);
        const double Width = Dice.FRandRange(6, 10);
        const double Lift = Dice.FRandRange(4, 10);
        const V Axis = U + F * (.29 + .46 * cos(T * 3.)) + R * (.54 * sin(T));
        Sovereign(M, A + U * (Lift - 4.), Axis, Width * 1.12, 3.2, T, true);
    }
    for (int S : {-1, 1})
    {
        const V Gem = P + V(-14, S * 39, 77);
        const uint32 Dye = FirstVisit ? (S > 0 ? 0x3cd7bd : 0xcd2864) : (S > 0 ? 0xa86bed : 0x55a9e8);
        Jewel(M, Gem, 11, 15, Finish(Grain::Crystal, Dye, .26, 0, .63));
        for (int I = 0; I < 3; ++I)
        {
            const V A = P + V(-51. + I * 19., S * (92 + I * 11), -1);
            const int Stack = Dice.RandRange(3, 7);
            for (int J = 0; J < Stack; ++J)
            {
                const double Turn = 2.13 * J + I + S;
                const V Offset = R * (1.35 * sin(Turn)) + F * cos(Turn);
                Sovereign(M, A + U * J * 3.7 + Offset, U, 11., 3.68, Turn, J + 1 == Stack);
            }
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
    const Finish Day = Dawn ? Amber : Finish(Grain::Crystal, 0x8abbd9, .84, 0, .64);
    const Finish Glass = Dawn ? Finish(Grain::Crystal, 0x238a87, .62, 0, .47) : Finish(Grain::Crystal, 0x2c678b, .69, 0, .32);
    const Finish Ray = Dawn ? Finish(Grain::Crystal, 0xf4a042, .65, 0, .64) : Finish(Grain::Crystal, 0x6599c8, .67, 0, .46);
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
                M.Stem(A, B, 2, 1.75, Finish(Grain::Bark, 0x3a5647), 6);
                V Tip = B + V(-3, (I % 2 ? 13 : -13) * S, -12);
                M.Tri(A, B, Tip, Finish(Grain::Leaf, I % 2 ? 0x42825c : 0x70915a), F);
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
            Disk(M, P, 43, Finish(Grain::Leather, 0x452134));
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
    TGuardValue<bool> Keep(M.KeepFacets, true);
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
        RoomLamp->SetSourceRadius(68);
        RoomLamp->SetAttenuationRadius(267);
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
        RoomLamp->SetWorldLocation(Throne ? FVector(297, -42, 298) : FVector(282, 0, 236));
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

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestDungeonSurfaces, "Quest.Environment.DungeonSurfaces",
                                EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestDungeonSurfaces::RunTest(const FString &Parameters)
{
    using namespace Meadow;
    using QuestRooms::Hall;
    Mesh Vista(false);
    auto *Part = NewObject<UProceduralMeshComponent>();
    auto Check = [&](const FString &Name, Mesh &Source, std::initializer_list<Grain> Required) {
        Source.Apply(Part, nullptr);
        const auto *Section = Part->GetProcMeshSection(0);
        if (!TestNotNull(Name, Section))
            return;
        TSet<Grain> Found;
        int32 Wrong = 0, Horizon = 0;
        for (const auto &P : Section->ProcVertexBuffer)
        {
            const Grain Role = Grain(P.Color.A);
            // The background sky quad is the only untextured part of the vista.
            if (&Source == &Vista && Role == Grain::Painted && P.Position.X == 2250. && P.UV1.X > .5)
            {
                ++Horizon;
                continue;
            }
            Found.Add(Role);
            Wrong += Role >= Grain::Count || Role == Grain::Painted || P.UV1.Y >= 0. ||
                     (Profile(Role).Metal > .5f) != (P.UV0.Y > .5);
        }
        if (&Source == &Vista)
            TestEqual(TEXT("Sky quad vertices"), Horizon, 6);
        TestEqual(Name + TEXT(" unassigned or invalid surfaces"), Wrong, 0);
        for (Grain Role : Required)
            TestTrue(FString::Printf(TEXT("%s carries finish %d"), *Name, int32(Role)), Found.Contains(Role));
    };

    // The flat cut keeps its width and drop through the pleats. Inspect
    // each rounded strip on its own, away from the skirt and crest.
    auto CheckBanner = [&](Hall H, double Half, double Fall, bool Tabard) {
        Mesh Banner(false);
        const Grain Fabric = H == Hall::Throne ? Grain::CutVelvet : Grain::Satin;
        QuestRooms::Banner(Banner, {201., 521., 265.}, Half, Fall, H, Finish(Fabric, 0x0a3940), Tabard);
        Banner.Apply(Part, nullptr);
        const auto *Section = Part->GetProcMeshSection(0);
        constexpr int32 Rows = 29, Columns = 65, Strip = 7 * Rows, Border = 2 * Strip + Columns * 7;
        if (!TestNotNull(TEXT("Banner section"), Section) ||
            !TestTrue(TEXT("Banner and two borders"), Section->ProcVertexBuffer.Num() >= Columns * Rows + 2 * Border))
            return;
        const auto *Panel = Section->ProcVertexBuffer.GetData();
        TestTrue(TEXT("The warp follows the drop at the full cut width"),
                 FMath::Abs(Panel[Columns - 1].UV2.Y - Panel[0].UV2.Y - 2. * Half) < .001 &&
                 FMath::Abs(Panel[Columns - 1].UV3.X - Panel[0].UV3.X) < .001 &&
                 Panel[0].UV3.X - Panel[(Rows - 1) * Columns].UV3.X > Fall * .8);
        int32 Wrong = 0;
        for (int Line : {0, 1})
            for (int Side : {0, 1})
            {
                const double Width = Line ? .76 : (Tabard ? 2.4 : 1.58);
                const auto *Start = Panel + Columns * Rows + Line * Border + Side * Strip;
                for (int K = 0; K < Strip; ++K)
                {
                    const auto &P = Start[K];
                    Wrong += Grain(P.Color.A) != (Line ? Grain::Satin : Grain::Braid) || P.UV0.Y != 0. ||
                             FMath::Abs(P.UV1.Y + (Line ? 15. : 11.2)) > .001 ||
                             FMath::Abs(P.UV2.Y - Start[0].UV2.Y - (K % 7) * .5 * Width) > .001 ||
                             FMath::Abs(P.UV3.X - Start[K / 7 * 7].UV3.X) > .001;
                }
                Wrong += FMath::Abs(Start[Strip - 7].UV3.X - Start[0].UV3.X) < Fall * .8;
            }
        TestEqual(TEXT("Upright braid and satin grain, scale and drop"), Wrong, 0);
    };
    CheckBanner(Hall::Entrance, 34., 128., false);
    CheckBanner(Hall::Throne, 51., 183., false);
    CheckBanner(Hall::Guardian, 95., 153., true);

    Mesh Floor(false), Mist(false), Gate(false), Mask(false), Lid(false);
    Backdrop(Floor, Vista, Mist, 20, 1, false, true, 0, FString());
    Check(TEXT("Crypt"), Floor, {Grain::Stone, Grain::Rock, Grain::MilledWool, Grain::Steel, Grain::Bronze});
    Check(TEXT("Distant arches"), Vista, {Grain::Stone, Grain::Iron, Grain::Bronze});
    Portcullis(Gate);
    Check(TEXT("Gate"), Gate, {Grain::Iron, Grain::Steel, Grain::Bronze, Grain::Gold});
    for (int I = int(Hall::Entrance); I <= int(Hall::Throne); ++I)
    {
        const Hall H = Hall(I);
        Mesh Room(false);
        QuestRooms::Build(Room, H);
        const Grain Banner = H == Hall::Open || H == Hall::Throne ? Grain::CutVelvet : Grain::Satin;
        Check(FString::Printf(TEXT("Room %d"), I), Room, {Banner, Grain::Braid, Grain::Gold, Grain::Bronze});
    }
    for (int Side : {-1, 1})
    {
        Mesh Door(false);
        QuestRooms::DoorPanel(Door, Side);
        Check(TEXT("Door"), Door, {Grain::Wood, Grain::Iron, Grain::Steel});
    }
    QuestRooms::CrownLock(Mask);
    Check(TEXT("Mask"), Mask, {Grain::Bone, Grain::Horn, Grain::WornSteel, Grain::Crystal});
    QuestRooms::BuildCrown(Lid);
    Check(TEXT("Lid"), Lid, {Grain::Wood, Grain::Bronze, Grain::WornSteel});
    for (bool First : {true, false})
    {
        Mesh Chest(false), Glints(false);
        QuestRooms::BuildCoffer(Chest, Glints, First, First ? 2791 : 3258);
        Check(TEXT("Chest"), Chest, {Grain::Wood, Grain::Rock, Grain::Gold, Grain::WornSteel, Grain::Crystal});
        // The gold clasps and glowing rivets alone don't prove the coins catch the light.
        bool Face = false, Rim = false;
        const auto *Section = Part->GetProcMeshSection(0);
        if (!Section)
            return false;
        for (const auto &P : Section->ProcVertexBuffer)
            if (Grain(P.Color.A) == Grain::Gold && P.UV0.Y > .95 && P.UV1.X == 0.)
            {
                Face |= P.UV0.X >= .26 && P.UV0.X < .32;
                Rim |= P.UV0.X < .26;
            }
        TestTrue(TEXT("Non-emissive gold coins with polished rims"), Face && Rim);
    }
    return true;
}
#endif

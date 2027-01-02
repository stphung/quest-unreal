#include "Cloak.h"
#include "Tunic.h"
#include "Gloves.h"
#include "MeadowMesh.h"
#include "Harness.h"
#include "Forging.h"
#if !UE_BUILD_SHIPPING
#include "Armory.h"
#include "Serialization/BufferArchive.h"
#endif

namespace Meadow
{
namespace
{
using Forging::BlueSteel;
using Forging::Gilt;
using Forging::Steel;

// Broad surfaces share Rowan's road-worn palette. Rarity is carried by
// small cabochons and inlays, leaving the silhouette to describe the item.
const Finish Ink(Grain::Linen, 0x181723), Wool(Grain::MilledWool, 0x394e65), Leather(Grain::Leather, 0x7f4028), Rawhide(Grain::Rawhide, 0xbe7f48),
    Hide(Grain::Rawhide, 0x4b251d), Flax(Grain::WashedLinen, 0xcdad79), Coat(Grain::MilledWool, 0x263e59), Wine(Grain::Velvet, 0xbf202a), Under(Grain::Velvet, 0x541928),
    Silver(Grain::Steel, 0xc3dce7),
    Bronze(Grain::Bronze, 0xad7037), Teal(Grain::Steel, 0x35757b, .35f),
    Midnight(Grain::Iron, 0x1b2543), Frost(Grain::Steel, 0xd1e3ec), Storm(Grain::Rune, 0x48deee, .27, 0, 1.28);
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
        return Finish(Grain::Gold, 0xc29e76, .28f);
    return Part.Worn() ? Gilt : Bronze;
}
Finish Stone(const Piece &Part)
{
    if (Part.Rarity == TEXT("Magic"))
        return Finish(Grain::Crystal, 0x459cc9, .21f, 0, .45);
    if (Part.Rarity == TEXT("Rare"))
        return Finish(Grain::Crystal, 0xf2b442, .21f, 0, .3);
    if (Part.Rarity == TEXT("Epic"))
        return Finish(Grain::Crystal, 0xb47cd7, .21f, 0, .38);
    if (Part.Rarity == TEXT("Legendary"))
        return Finish(Grain::Crystal, 0xdb4c22, .21f, 0, .42);
    return Part.Rarity == TEXT("God") ? Storm : Steel;
}

// A tapered chased line, with a bright arris and an oxide return. The three
// controls sit on the existing plate, so the groove follows its curvature.
void Chase(Mesh &M, V A, V Bend, V End, V Face, double Width, Finish Inlay)
{
    constexpr int Count = 12;
    V LastL = A, LastR = A, LastPeak = A;
    for (int I = 0; I <= Count; ++I)
    {
        const double T = I / double(Count);
        const V Left = FMath::Lerp(A, Bend, T), Right = FMath::Lerp(Bend, End, T);
        const V P = FMath::Lerp(Left, Right, T);
        const V Across = ((Right - Left) ^ Face).GetSafeNormal();
        const double R = Width * (.04 + .96 * sin(T * UE_DOUBLE_PI));
        const V L = P - Across * R, Peak = P + Face * R * .29, Side = P + Across * R;
        if (I)
        {
            M.Quad(LastL, L, Peak, LastPeak, Inlay.Shade(.83 + .49 * T), Face);
            M.Quad(LastPeak, Peak, Side, LastR, Inlay.Shade(.43 + .24 * T), Face);
        }
        LastL = L;
        LastR = Side;
        LastPeak = Peak;
    }
}

// Recess two dark grooves between the rolled edges of a socket. The turned
// lip fits inside the radius and end planes of the previous straight ferrule.
void Ferrule(Mesh &M, V Bottom, V Top, double R0, double R1, Finish Metal)
{
    constexpr int Around = 36;
    const V Axis = (Top - Bottom).GetSafeNormal();
    V U, Ignore;
    Axis.FindBestAxisVectors(U, Ignore);
    const V W = Axis ^ U;
    struct Course { double T, Inset, Light, Tilt; };
    const Course Profile[] = {{0., 0., .51, -.81}, {.119, 0., 1.21, -.33},
                              {.22, .009, 1.09, .31}, {.29, .066, .46, .19},
                              {.38, .038, .78, -.22}, {.69, .037, 1.04, .14},
                              {.76, .071, .43, .26}, {.86, 0., 1.27, -.35},
                              {.95, 0., 1.04, .32}, {1., 0., .61, .76}};
    auto Radial = [&](int I) {
        const double A = I * 2. * UE_DOUBLE_PI / Around;
        return U * cos(A) + W * sin(A);
    };
    M.Patch(Around + 1, 10, [&](int I, int J) {
        const Course &K = Profile[J];
        const V Out = Radial(I);
        const double Radius = FMath::Lerp(R0, R1, K.T) * (1. - K.Inset);
        const double Grain = .99 + .08 * sin(I * UE_DOUBLE_PI / 4.5) - .06 * cos(I * UE_DOUBLE_PI / 3.);
        return Mesh::PatchSample{FMath::Lerp(Bottom, Top, K.T) + Out * Radius,
                                 (Out + Axis * K.Tilt).GetSafeNormal(), Metal.Shade(K.Light * Grain)};
    });
    for (int I = 0; I < Around; ++I)
    {
        const V A = Radial(I), B = Radial(I + 1);
        M.Tri(Bottom, Bottom + A * R0, Bottom + B * R0, Metal.Shade(.46), -Axis);
        M.Tri(Top, Top + A * R1, Top + B * R1, Metal.Shade(.88), Axis);
    }
}

// Follow the grain along the handle. A few uneven flowing planes read at
// arm's length and break the continuous cylinder under moving light.
void Ashwood(Mesh &M, V A, V B, double R0, double R1, Finish Stain)
{
    const V Axis = (B - A).GetSafeNormal();
    const V Side = (Axis ^ Forward).GetSafeNormal();
    M.Patch(25, 12, [&](int I, int J) {
        const double T = J / 11., Angle = I * UE_DOUBLE_PI / 12.;
        const double Fibre = sin(8. * Angle + 1.22 * sin(7.1 * T)) + .43 * cos(5. * Angle + T);
        const V N = Forward * cos(Angle) + Side * sin(Angle);
        const double R = FMath::Lerp(R0, R1, T) * (.983 + .011 * Fibre);
        const double Burnish = .8 + .14 * Fibre + .22 * sin(UE_DOUBLE_PI * T);
        return Mesh::PatchSample{FMath::Lerp(A, B, T) + N * R, N, Stain.As(Grain::Wood).Shade(Burnish)};
    });
}

struct Cut
{
    double Y, Z;
};

// The raised lip follows the contour of the actual shield. Give the corners
// a small forging radius while keeping each item's characteristic points.
void Repousse(Mesh &M, V P, double Depth, Finish Metal, Finish Lip, std::initializer_list<Cut> Outline)
{
    const int Count = int(Outline.size());
    if (Count < 3)
        return;
    const auto Corner = [&](int I) {
        const Cut &C = Outline.begin()[(I + Count) % Count];
        return V(0., C.Y, C.Z);
    };
    // Always trace clockwise as seen from the warm side of the stage.
    double Area = 0.;
    for (int I = 0; I < Count; ++I)
        Area += (Corner(I) ^ Corner(I + 1)).X;
    const int Winding = Area > 0. ? -1 : 1;
    const int Steps = Depth < 2. ? 3 : 5;
    const int Around = Count * Steps;
    auto Rim = [&](int I) {
        const int Sample = (Around + I) % Around;
        const int Index = (Sample / Steps) * Winding;
        const V Point = Corner(Index);
        const V Prev = Corner(Index - Winding) - Point, Next = Corner(Index + Winding) - Point;
        const double Arc = FMath::Min(.57 * Depth, .21 * FMath::Min(Prev.Size(), Next.Size()));
        const double T = double(Sample % Steps) / (Steps - 1);
        return Point + (Prev.GetSafeNormal() * FMath::Square(1. - T) +
                        Next.GetSafeNormal() * T * T) * Arc;
    };
    // Edge, return, polished binding, inset shadow and the subtly convex field.
    struct Course { double Radius, Height, Tilt, Light; bool Trim; };
    const Course Relief[] = {
        {.86, -.93, -1.6, .39, false}, {.975, -.67, -.47, .54, false},
        {1., -.10, .04, .71, false}, {.993, .069, .43, 1.02, true},
        {.951, .279, 1.1, 1.36, true}, {.882, .414, 2.4, 1.13, true},
        {.829, .44, 3.7, .96, true}, {.797, .445, 1.6, .46, false},
        {.748, .478, 1.4, .65, false}, {.672, .591, 2.3, .94, false},
        {.45, .793, 3.1, 1.08, false}, {.21, .949, 6., 1.12, false}
    };
    Harness::Inlay(M, Harness::StripAxis::Rows, Around,
                   {{3, Metal}, {7, Lip}, {11, Metal}}, [&](int I, int J) {
        const Course &C = Relief[J];
        const V R = Rim(I);
        const V Tangent = (R - Rim(I - 1)).GetSafeNormal() + (Rim(I + 1) - R).GetSafeNormal();
        const V Out = (Tangent ^ Front).GetSafeNormal();
        const V N = (Out + Front * C.Tilt).GetSafeNormal();
        const double Wear = .93 + (.12 + .11 * C.Trim) * Out.Z - .075 * Out.Y;
        const V Position = P + R * C.Radius + Front * (Depth * C.Height);
        return Mesh::PatchSample{Position, N, (C.Trim ? Lip : Metal).Shade(C.Light * Wear)};
    });
    for (int I = 0; I < Around; ++I)
    {
        const V A = Rim(I), B = Rim(I + 1);
        const V FrontSeat = P + Front * (Depth * .949);
        const V BackSeat = P - Front * (Depth * .93);
        M.Tri(FrontSeat + .21 * A, P + Front * Depth, FrontSeat + .21 * B, Metal.Shade(1.06), Front);
        M.Tri(BackSeat + .86 * A, BackSeat + .86 * B, P - Front * Depth, Metal.Shade(.39), -Front);
    }
}

void Jewel(Mesh &M, V P, double W, double H, Finish Gem, Finish Rim)
{
    // Keep the four points of the Stormglass cut. Raised prongs, a shadow
    // under the stone and a small table reflect light independently.
    // The dark seat is a recessed return of the rim. Keep its alloy
    // and dark dye, with less polish and no light from the stone.
    Finish Seat = Rim;
    Seat.Color = Ink.Shade(.71).Color;
    Seat.Roughness = .62f;
    Seat.Glow = 0;
    auto Side = [&](int I, double R, double Depth) {
        const int K = I % 12;
        const double A = K * (UE_DOUBLE_PI / 6.);
        const double Scale = R * (K % 3 ? .753 : 1.);
        return P + V(-W * Depth, W * Scale * sin(A), H * Scale * cos(A));
    };
    auto Strip = [&](int I, double R0, double D0, double R1, double D1, Finish Dye) {
        const V Here = Side(I, R0, D0), Next = Side(I + 1, R0, D0);
        const V Normal = Front + ((Here + Next) * .5 - P).GetSafeNormal() * .36;
        M.Quad(Here, Next, Side(I + 1, R1, D1), Side(I, R1, D1), Dye, Normal);
    };
    for (int I = 0; I < 12; ++I)
    {
        const double Facet = .9 + .25 * cos(I * UE_DOUBLE_PI / 6.) + .12 * sin(I * UE_DOUBLE_PI * .5);
        Strip(I, .96, -.31, 1., .065, Rim.Shade(.54 * Facet));
        Strip(I, 1., .065, .93, .214, Rim.Shade(1.19 * Facet));
        Strip(I, .93, .214, .828, .26, Rim.Shade(1.46 * Facet));
        Strip(I, .828, .26, .764, .197, Seat);
        const V A = Side(I, .764, .197), B = Side(I + 1, .764, .197);
        const V C = Side(I, .388, .58), D = Side(I + 1, .388, .58);
        M.Tri(A, B, C, Gem.Shade(I % 3 == 2 ? .51 : .98 * Facet), Front);
        M.Tri(C, B, D, Gem.Shade(I % 3 == 2 ? 1.46 : .71 * Facet), Front);
        M.Tri(C, D, P + Front * (.59 * W), Gem.Shade(1.11), Front);
        M.Tri(P - Front * (.55 * W), Side(I, .96, -.31), Side(I + 1, .96, -.31), Rim.Shade(.39), -Front);
    }
}

void Pin(Mesh &M, V P, Finish Dye, double R = 2.)
{
    // A peened head sits in a turned washer. Let the dome take a small
    // glint without lighting the whole base as if it were a glowing bead.
    const int Around = R >= 2.6 ? 20 : 14;
    struct Ring { double Rho, D, Bright, Lift; };
    const Ring Rings[] = {{.6, -.54, .39, -.9}, {.978, -.12, .52, -.26},
                          {1., .085, .78, .08}, {.875, .254, 1.09, .84},
                          {.742, .248, .51, .39}, {.61, .46, 1.09, 1.54}, {.339, .59, 1.17, 4.}};
    M.Patch(Around + 1, 7, [&](int I, int J) {
        const double T = I * 2. * UE_DOUBLE_PI / Around;
        const V Radial(0, sin(T), cos(T));
        const Ring &K = Rings[J];
        return Mesh::PatchSample{P + (K.Rho * Radial + K.D * Front) * R,
                                 (Radial + K.Lift * Front).GetSafeNormal(), Dye.Shade(K.Bright)};
    });
    for (int I = 0; I < Around; ++I)
    {
        auto RingPoint = [&](int J) {
            const double T = J * 2. * UE_DOUBLE_PI / Around;
            return V(0., sin(T), cos(T)) * R;
        };
        const V A = RingPoint(I), B = RingPoint(I + 1);
        const V Top = P + Front * (R * .59), Seat = P - Front * (R * .54);
        M.Tri(P + Front * (R * .63), Top + A * .339, Top + B * .339, Dye.Shade(1.1), Front);
        M.Tri(P - Front * (R * .63), Seat + A * .6, Seat + B * .6, Dye.Shade(.5), -Front);
    }
}

void Band(Mesh &M, V A, V B, double T, double R, double Half, Finish Paint)
{
    V Mid = FMath::Lerp(A, B, T), D = (B - A).GetSafeNormal() * Half;
    M.Stem(Mid - D, Mid + D, R, R, Paint, 18);
}

// The vanes on Sleipnir and Asprika have a recurved spine, a dark return
// and an edge that tapers into the central rib. Preserve the authored tips.
void Vane(Mesh &M, V Root, V Tip, double Width, Finish Metal, Finish Edge)
{
    const V Run = Tip - Root;
    const V Lift = V(0., Run.Z, -Run.Y).GetSafeNormal();
    auto Spine = [&](double T) {
        return FMath::Lerp(Root, Tip, T) + Lift * (sin(T * 2. * UE_DOUBLE_PI) * Width * .169);
    };
    auto Radius = [&](double T) {
        return T <= 0. || T >= 1. ? 0. : Width * pow(sin(T * UE_DOUBLE_PI), .738) * (1.49 - T);
    };
    auto Shell = [&](int S, double T, double U) {
        const double R = Radius(T);
        const double Crown = (.757 * (1. - U) + .167 * sin(U * UE_DOUBLE_PI)) * R;
        return Spine(T) + Lift * (S * U * R) + Front * Crown;
    };
    constexpr int Steps = 16;
    for (int S : {-1, 1})
    {
        Harness::Inlay(M, Harness::StripAxis::Rows, Steps, {{5, Metal}, {7, Edge}}, [&](int I, int J) {
            // Reverse one strip at the ridge so both upper surfaces face the lens.
            const double T = (S > 0 ? I : Steps - I) / double(Steps);
            constexpr double Bevel[] = {0., .096, .219, .508, .734, .792, .932, 1.};
            const double U = Bevel[J];
            const V N = (Front + S * Lift * (.97 - .31 * cos(U * UE_DOUBLE_PI))).GetSafeNormal();
            const double Value = (S > 0 ? 1.02 : .73) * (.88 + .24 * T);
            const double Wear[] = {1.24, .82, 1.16, .88, .58, 1.21, 1.07, .63};
            return Mesh::PatchSample{Shell(S, T, U), N, (J >= 5 ? Edge : Metal).Shade(Value * Wear[J])};
        });
        for (int I = 0; I < Steps; ++I)
        {
            const double T = I / double(Steps), Next = (I + 1.) / Steps;
            M.Quad(Spine(T), Shell(S, T, 1.), Shell(S, Next, 1.), Spine(Next), Metal.Shade(.42), -Front);
        }
    }
    Chase(M, Root, FMath::Lerp(Root, Tip, .37) + Front * Width * 1.5, Tip, Front, Width * .103, Edge);
}

// A rolled edge follows the actual calf axis. Let the pelt dip in front
// of the instep and turn back into the leg at the seam.
void BootFold(Mesh &M, V Center, V Axis, double Radius, double Half, double Slant, Finish Dye, Finish Lip)
{
    const V Along = (Front ^ Axis).GetSafeNormal(), Out = Axis ^ Along;
    // Sample a turned hem in section. The worn line breaks over the upper
    // edge, leaving the deep fold in shadow. The seam closes behind the leg.
    struct Roll { double Z, Depth, Light; };
    constexpr Roll Hem[] = {{-1.,-2.,.39}, {-.92,-.76,.51}, {-.78,.12,.71}, {-.62,.51,.8},
                            {-.48,.65,.94}, {-.12,.85,1.04}, {.25,.88,.83}, {.39,.72,.47},
                            {.47,.61,.32}, {.54,.88,.73}, {.63,1.,1.06}, {.79,.96,1.21},
                            {.91,.79,1.18}, {1.,.4,.87}, {1.02,-.74,.64}, {1.,-3.,.45}};
    constexpr int Sides = 48, Rows = sizeof(Hem) / sizeof(Hem[0]);
    const int32 First = M.FirstVertex();
    auto Sample = [&](int I, int J) {
        const Roll K = Hem[J], Last = Hem[FMath::Max(J - 1, 0)], Next = Hem[FMath::Min(J + 1, Rows - 1)];
        const double A = -I * UE_DOUBLE_PI * 2. / Sides;
        const double Flute = .5 + .5 * cos(5. * A - .54 * K.Z + 1.32);
        const double R = Radius + K.Depth - .19 * Flute;
        const double Height = Slant * sin(A) + Half * (K.Z + .14 * cos(2. * A - .74));
        const V N = Out * cos(A) + Along * sin(A);
        const V U = (Along * cos(A) - Out * sin(A)) * R +
                    Axis * (Slant * cos(A) - .28 * Half * sin(2. * A - .74));
        const V W = Axis * (Half * (Next.Z - Last.Z)) + N * (Next.Depth - Last.Depth);
        const double Wear = 1.04 - .19 * Flute + .07 * sin(9. * A + K.Z);
        return Mesh::PatchSample{Center + N * R + Axis * Height, (W ^ U).GetSafeNormal(),
                                 (J >= 9 && J <= 13 ? Lip : Dye).Shade(K.Light * Wear)};
    };
    // Unroll a linen fold as one unbroken period. A leather or alloy
    // return can instead share its grid lines across the material cut.
    if (Dye.Kind == Lip.Kind)
    {
        M.Patch(Sides + 1, Rows, Sample);
        if (Dye.Kind == Grain::WashedLinen)
            M.WrapGrain(First, Sides + 1, Rows);
    }
    else
        Harness::Inlay(M, Harness::StripAxis::Rows, Sides, {{9, Dye}, {14, Lip}, {Rows - 1, Dye}}, Sample);
}

// A shallow ridge of folded metal or embossed leather. Sink both sides
// into the backing, then taper the arris into its point. The darker half
// turns away from the light as the piece moves.
void Fluting(Mesh &M, V Root, V Bend, V Tip, V Face, double Width, double Relief,
             Finish Field, Finish Edge)
{
    constexpr int Cuts = 12;
    // The bright central ridge turns on its fifth column. Place the
    // same metal on both slopes of that ridge.
    Harness::Inlay(M, Harness::StripAxis::Columns, Cuts,
                   {{1, Field}, {2, Edge}, {4, Field}, {6, Edge}, {8, Field}, {9, Edge}, {10, Field}},
                   [&](int I, int J) {
        const double T = J / double(Cuts), U = I * .2 - 1.;
        const V A = FMath::Lerp(Root, Bend, T), B = FMath::Lerp(Bend, Tip, T);
        const V Along = (B - A).GetSafeNormal();
        const V Across = (Along ^ Face).GetSafeNormal(), N = Across ^ Along;
        const double Spread = .026 + sin((.07 + .93 * T) * UE_DOUBLE_PI) * (1.24 - .52 * T);
        const double Camber = .97 - 1.21 * FMath::Abs(U);
        const V P = FMath::Lerp(A, B, T) + Across * (U * Width * Spread) + N * (Camber * Relief * Spread);
        const double Bevel = U < -.01 ? -1. : U > .01 ? 1. : 0.;
        const V Normal = (N * Width + Across * (1.21 * Bevel * Relief) +
                          Along * (Relief * (.42 * T - .17))).GetSafeNormal();
        const Finish Dye = (I == 1 || I == 5 || I == 9) ? Edge : Field;
        const double Gain = (I == 0 || I == 10) ? .42 : .94 + .29 * T - .26 * U;
        return Mesh::PatchSample{P, Normal, Dye.Shade(Gain)};
    });
}

// The welt wraps the whole footprint. Lift its toe toward the forefoot
// while keeping the heel and ball on the existing contact plane.
void BootLast(Mesh &Sole, V Base, double Point, bool Plated, bool Shoe, Finish Casing, Finish Edge)
{
    auto Last = [=](double A, double T) {
        const double C = cos(A), S = sin(A);
        const double Arch = FMath::Max(0., C), Roll = FMath::Max(0., -C);
        const double Outsole = 1. - FMath::SmoothStep(.18, .43, T);
        const double Turn = FMath::SmoothStep(.42, 1., T);
        const double Round = 1. - .92 * pow(T, 5.);
        const double Heel = 13.72 + 1.02 * T;
        const double SoleTurn = 1. - FMath::SmoothStep(0., .074, T);
        const double Channel = .34 * FMath::SmoothStep(.08,.13,T) * (1. - FMath::SmoothStep(.185,.23,T));
        const double Welt = .63 * Outsole - .66 * SoleTurn - Channel;
        const double Width = 13.34 + .61 * sin(A * 3. + 1.46) + Welt - 1.44 * T + 1.91 * Arch;
        const double Reach = 25.64 + Point + Welt + 1.07 * sin(4. * T);
        const double Y = 10.83 + (C > 0. ? Reach : 26.1 - .74 * SoleTurn - Channel) * C;
        const double Ease = 1.46 * Arch * Arch * Arch + .13 * Roll;
        const double Z = Ease + T * (Heel + 10.1 * Turn * (1. - Arch) - 2.9 * Arch)
                        + sin(T * UE_DOUBLE_PI) * (3.06 + 1.49 * Arch);
        const double Bend = Turn * (1. - .58 * Arch);
        return Base + V(-S * Width * Round, FMath::Lerp(Y, Heel * C, Bend) * Round, Z);
    };
    const Finish Tread = Ink.As(Grain::Rawhide);
    constexpr int Sides = 64, Rows = 36;
    auto UpperPoint = [&](int I, int J) {
        const double A = I * UE_DOUBLE_PI * 2. / Sides, T = J / double(Rows);
        const V U = Last(A + .001, T) - Last(A - .001, T);
        const V W = Last(A, T + .001) - Last(A, T - .001);
        const double Scuff = .91 + .09 * cos(6. * A + 3. * T) + .16 * cos(A) + .27 * T;
        Finish Upper = Plated ? (cos(A) > .4 ? BlueSteel : Casing.Shade(.58 + .29 * T))
                               : Casing.Shade(Scuff);
        if (J <= 4)
            Upper = Tread.Shade((J == 0 ? .44 : .76) + .09 * cos(16. * A));
        else if (J <= 7)
            Upper = Plated ? BlueSteel.Shade(.61) : Leather.Shade(.57);
        else if (!Plated && cos(A) > .41)
            Upper = (Shoe ? Rawhide : Casing).Shade(Scuff + .48);
        return Mesh::PatchSample{Last(A, T), (U ^ W).GetSafeNormal(), Upper};
    };
    // The welt begins at .11 of the last and ends at .192. Meet
    // its two edges at the nearest rings. Turn the toe symmetrically.
    Harness::Inlay(Sole, Harness::StripAxis::Rows, Sides,
                   {{4, Tread}, {7, Plated ? BlueSteel : Leather}}, UpperPoint);
    if (Plated || Shoe)
    {
        const Finish Toe = Plated ? BlueSteel : Rawhide;
        Harness::PanelRows(Sole, 7, Rows, {{12, Toe}, {52, Casing}, {Sides, Toe}}, UpperPoint);
    }
    else
        Harness::PanelRows(Sole, 7, Rows, {{Sides, Casing}}, UpperPoint);
    for (int I = 0; I < Sides; ++I)
    {
        const double A = I * UE_DOUBLE_PI * 2. / Sides, Next = (I + 1) * UE_DOUBLE_PI * 2. / Sides;
        Sole.Tri(Last(A, 0.), Last(Next, 0.), Base + Forward * 8., Tread, -Up);
        Sole.Tri(Last(A, 1.), Last(Next, 1.), Base + Up * 20., Casing, Up);
    }
    // Roll the welt out of the leather before turning up over the toe.
    // Keep every added ply above the sole's existing ground contacts.
    const Finish BaseWelt = Plated ? BlueSteel : Hide;
    Harness::Inlay(Sole, Harness::StripAxis::Rows, Sides,
                   {{3, BaseWelt}, {4, Plated ? Edge : Rawhide}, {6, BaseWelt}}, [&](int I, int J) {
        constexpr double Pitch[] = {.11,.119,.132,.148,.164,.18,.192};
        constexpr double Lip[] = {-.04,.19,.33,.36,.35,.26,-.05};
        constexpr double Gain[] = {.31,.41,.94,1.12,.75,.53,.28};
        const double A = I * UE_DOUBLE_PI * 2. / Sides;
        const V N(-sin(A), cos(A), 0.);
        const V P = Last(A, Pitch[J]) + N * Lip[J];
        const Finish Welt = Plated ? (J == 3 ? Edge : BlueSteel) : (J == 3 ? Rawhide : Hide);
        return Mesh::PatchSample{P, (N + Up * ((J - 3.) * .37)).GetSafeNormal(), Welt.Shade(Gain[J])};
    });
    // Seat the pivot in the instep so the padded ankle remains visible
    // behind the closing tongue throughout a heel lift.
    Sole.Loft({{Base + Up * 8., 11., 12.}, {Base + Up * 13., 11.42, 12.},
               {Base + Up * 17., 10.43, 10.36}}, Plated ? Midnight : Hide.Shade(.74), 32);
    // Heel counter. Tuck its raised back seam into the rolled cuff. An
    // angled tongue carries the same leather and metal as the shin above.
    for (int S : {-1, 1})
    {
        auto Counter = [&](double U, double T) {
            const double A = S * (1.44 + 1.49 * U + .22 * T);
            const double High = .47 + .26 * U + .23 * sin(U * 2.73);
            const V Outside(-sin(A), cos(A), .21);
            return Last(A, FMath::Lerp(.237, High, T)) + Outside * (.24 + .37 * sin(3.12 * T));
        };
        const Finish BaseDye = Plated ? BlueSteel : Hide;
        const Finish Lip = Plated ? Edge : Leather;
        auto CounterPoint = [&](int I, int J) {
            const double U = (S > 0 ? I : 20 - I) / 20., T = J / 10.;
            V A = Counter(U + S * .001, T) - Counter(U - S * .001, T);
            V B = Counter(U, T + .001) - Counter(U, T - .001);
            const Finish Dye = I == 0 || I == 20 || J == 10 ? Lip :
                BaseDye.Shade(.64 + .42 * T + .13 * sin(U * 4.7) + .09 * cos(U * 8. - T * 4.));
            return Mesh::PatchSample{Counter(U, T), (A ^ B).GetSafeNormal(), Dye};
        };
        Harness::PanelRows(Sole, 0, 9, {{1, Lip}, {19, BaseDye}, {20, Lip}}, CounterPoint);
        Harness::PanelRows(Sole, 9, 10, {{20, Lip}}, CounterPoint);
        for (int I = 0; I < 5; ++I)
        {
            const double U = .04 + .17 * I;
            Sole.Stem(Counter(U, .81), Counter(U + .093, .81), .26, .23,
                      Plated ? Edge.Shade(.78) : Rawhide, 4);
        }
    }
    // Layer the quarter over the heel. Its pin is two-tone even on a
    // traveller's plain boot, while the rim follows the equipped finish.
    const V Pivot = Base + V(-11.53, -.8, 10.72);
    Fluting(Sole, Pivot + V(.11,-8.,1.9), Pivot + V(-2.46,-.8,-1.45),
            Pivot + V(-.27,12.3,-5.5), Front, 3.94, .89,
            Plated ? BlueSteel : Leather, Plated ? Edge : Rawhide.Shade(.64));
    Pin(Sole, Pivot + Front * 1.73, Plated ? Edge : Bronze, 1.31);
    if (Plated)
    {
        // Nest a set of vaulted lames over the actual upper. The dark
        // return under each edge stays attached to the foot as it rolls.
        for (int Row = 0; Row < 3; ++Row)
        {
            auto Plate = [&](double U, double T) {
                const double A = U * (1.38 + .23 * Row);
                const double Arch = FMath::Abs(U);
                const double Along = .248 + .191 * Row + .235 * T - .031 * U * U +
                                      .021 * (1. - cos(6. * U)) * (1. - T);
                const double Crest = .37 * exp(-64. * U * U) + .21 * cos(10. * Arch);
                const double Lift = .47 + 1.27 * sin(2.7 * T + .37) + .52 * Row +
                                    Crest * sin(UE_DOUBLE_PI * T) + .27 * exp(-83. * (T - .14) * (T - .14)) - .29 * (1. - T);
                const V Out(-sin(A), cos(A), .18 + .57 * Row + .58 * T);
                return Last(A, Along) + Out.GetSafeNormal() * Lift * (1. - .96 * pow(U, 8.));
            };
            Harness::Inlay(Sole, Harness::StripAxis::Rows, 36,
                           {{1, Midnight}, {2, Edge}, {3, BlueSteel}, {10, Casing}}, [&](int I, int J) {
                const double U = I / 18. - 1., T = J / 10.;
                const V A = Plate(U + .001, T) - Plate(U - .001, T);
                const V B = Plate(U, T + .001) - Plate(U, T - .001);
                const double Burnish = .69 + .31 * T + .17 * cos(10. * U - T) + .11 * U;
                const Finish Dye = J == 0 ? Midnight : J == 1 ? Edge : J == 2 ? BlueSteel :
                                    I == 18 ? Silver : Casing.Shade(Burnish);
                return Mesh::PatchSample{Plate(U, T), (A ^ B).GetSafeNormal(), Dye};
            });
        }
        return;
    }
    // Two leather straps follow the curved instep. A narrow linen return
    // and a darker cut line beneath the fold keep the shoe distinct.
    for (int K = 0; K < 2; ++K)
    {
        auto Strap = [&](double U, double T) {
            const double A = U * (1.41 + K * .14);
            const double Run = .48 + .188 * K + .12 * T - U * U * .16 + (K ? -.08 : .077) * U;
            const V Out(-sin(A), cos(A), .57 + K * .74);
            return Last(A, Run) + Out.GetSafeNormal() * (.23 + .47 * sin(T * UE_DOUBLE_PI));
        };
        Harness::ShoeClasp(Sole, Strap, Shoe ? Bronze : Edge);
        Harness::Inlay(Sole, Harness::StripAxis::Rows, 36,
                       {{1, Hide}, {2, Shoe ? Flax : Rawhide}, {7, Shoe ? Leather : Casing}}, [&](int I, int J) {
            const double U = I / 18. - 1., T = J / 7.;
            const V X = Strap(U + .001, T) - Strap(U - .001, T);
            const V Y = Strap(U, T + .001) - Strap(U, T - .001);
            const Finish Dye = J == 0 ? Hide.Shade(.47) : J == 1 ? (Shoe ? Flax : Rawhide.Shade(.63))
                                                                  : (Shoe ? Leather : Casing);
            return Mesh::PatchSample{Strap(U, T), (X ^ Y).GetSafeNormal(1.e-18),
                                     Dye.Shade(.78 + .24 * sin(T * 3.))};
        });
    }
    // Turn the cap seam under the laces as it crosses the instep.
    for (int S : {-1, 1})
    {
        auto Cap = [&](double T) {
            const double A = (1.15 - .94 * T * T) * S;
            return Last(A, .21 + .66 * T) + V(-S * .21, .21, .17);
        };
        for (int I = 0; I < 9; ++I)
            Sole.Stem(Cap(I / 9.), Cap((I + 1) / 9.), .47, .44, Leather, 6);
        for (int I = 0; I < 8; ++I)
        {
            const double A = .19 + I * .32;
            auto Thread = [=](double Angle) {
                return Last(Angle, .179) + V(-.19 * sin(Angle), .19 * cos(Angle), .02);
            };
            Sole.Stem(Thread(S * A), Thread(S * (A + .15)), .22, .20, Rawhide.Shade(.73), 5);
        }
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
    BootLast(Sole, B, Point, Plated, Shoe, Casing, Edge);
    const V Axis = (Knee - Ankle).GetSafeNormal();
    auto Calf = [&](double T) { return FMath::Lerp(Ankle, Knee, T); };
    const bool Riding = Boots.Worn() && !Plated && !Shoe;
    // The imported trousers already have a rounded knee. Keep a second
    // surface off the joint as it flexes and tuck the gaiter into the boot.
    if (Plated || Riding)
        Shin.Loft({{Calf(.01), 10, 10}, {Calf(.17), 12, 12}, {Calf(.47) - Forward, 15.8, 16},
                   {Calf(.64) - Forward, 16.6, 16.6}, {Calf(.8), 15, 15}, {Calf(.86), 11, 11}},
                  Plated ? BlueSteel : Casing, 32);
    if (!Plated)
    {
        if (!Riding)
            Shin.Loft({{Calf(.01), 11.7, 11.7}, {Calf(.19), 13.1, 13.11},
                       {Calf(.316), 14.07, 14.4}, {Calf(.402), 13.88, 13.91},
                       {Calf(.446), 11.1, 11.7}}, Casing.Shade(.86), 32);
        V Clasp = Calf(.15) + V(-15.4, 1, 0);
        if (Riding)
        {
            BootFold(Shin, Calf(.71), Axis, 18.5, 7.6, 3.3, Hide, Rawhide);
            Repousse(Shin, Calf(.49) + V(-16, -3, 0), 3, Leather, Hide,
                     {{-9, 16}, {8, 11}, {6, -9}, {-1, -14}, {-8, -5}});
            for (int J : {-1, 1})
            {
                const V X = Calf(.49) + V(-18.4,-3,0);
                Fluting(Shin, X + V(.6,5.2 * J,5.3), X + V(-1.4,J*3.8,-1.7),
                        X + V(.74,-.7,-9.11), Front, 1.71, .86, Leather, Rawhide.Shade(.83));
            }
            const V Keeper = Calf(.69) + V(-19.84, 4, 0);
            Fluting(Shin, Keeper + V(3.,-13.,2.), Keeper + V(-1.5,0.,-2.4),
                    Keeper + V(4.,10.,1.), Front, 4.1, 1.04, Leather, Rawhide.Shade(.71));
            Pin(Shin, Keeper + Front * .13, Edge, 2.4);
            if (Ornate(Boots))
                Jewel(Shin, Calf(.72) + V(-20, -4, 0), 4, 5.4, Stone(Boots), Edge);
        }
        else if (Shoe)
        {
            BootFold(Shin, Calf(.32), Axis, 15, 5.9, -4.5, Flax.Shade(.7), Flax);
            BootFold(Shin, Calf(.49), Axis, 16.5, 5.8, 4, Flax.Shade(.89), Flax);
            BootFold(Shin, Calf(.66), Axis, 16.6, 4.4, -2.7, Leather, Rawhide);
            // Thread the binding back down the camera-facing side.
            const V Knot = Calf(.49) + V(-16.43, -2.9, -.9);
            Fluting(Shin, Knot + V(2.,-6.,11.), Knot + V(-2.,1.,2.),
                    Knot + V(1.,5.,-11.), Front, 2.2, .98, Leather, Rawhide);
            Pin(Shin, Knot + V(-.82,.71,.42), Edge, 1.83);
        }
        else
        {
            BootFold(Shin, Calf(.28), Axis, 14, 6.6, 3.3, Hide, Leather);
            BootFold(Shin, Calf(.47), Axis, 15.77, 5.88, -3.7, Leather, Rawhide.Shade(.73));
            const V Tab = Calf(.41) + V(-16., -3., 0.);
            Repousse(Shin, Tab, 2.3, Hide, Leather,
                     {{-6, 7}, {5, 5}, {4, -6}, {-2, -10}, {-6, -4}});
            for (int I : {-1, 1})
            {
                const V A = Tab + V(-1.65, 2.87 * I, 3.62);
                const V Loop = Tab + V(-1.81, -2.51 * I,-4.29);
                Fluting(Shin, A, Tab + V(-3.02,.2,.14), Loop, Front, 1.32, .44, Leather, Rawhide);
                Pin(Shin, A, Bronze, 1.06);
            }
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
    BootFold(Shin, Calf(.13), Axis, 14.8, 4.6, -2, Midnight, Sabaton || Wind ? Edge : Bronze);
    BootFold(Shin, Calf(.56), Axis, 16.8, 3.6, 2.2, Hide, Leather);
    const V Guard = Calf(.48) + V(-15, 3, 0);
    const double Rake = (Knee.Y - Ankle.Y) * .39;
    Repousse(Shin, Guard, 5.5, Casing, Edge,
             {{-12 + Rake, 18}, {4 + Rake, 21}, {14 + Rake, 17}, {10 - Rake, -11},
              {4 - Rake, -21}, {-5 - Rake, -17}, {-10, -1}});
    // The knee cap laps over a broad fluted crest. Follow the rake of
    // each calf to keep the crest over the ankle through the step.
    const Finish Rim = Wind ? Gilt : Sabaton ? Binding(Boots) : Silver;
    const V Ridge = Guard + V(-5.5, 1., 0.);
    const V Pointed = Guard + V(-2.65, 3.1 - Rake, -18.1);
    Fluting(Shin, Guard + V(-3.11, Rake * .67, 13.), Ridge + V(-1.33,0.,-1.),
            Pointed, Front, 4.93, 1.37, Wind ? Silver : Casing, Rim);
    for (int I : {-1,1})
    {
        const V Top = Guard + V(-3.32, Rake * .47 + I * 8.9, 10.);
        const V Bend = Guard + V(-5.98, I * 4.4, -1.72);
        const V End = Guard + V(-3.34, 1.6 - Rake * .61, -14.);
        Fluting(Shin, Top, Bend, End, Front, 2.47, 1.26, BlueSteel, Wind ? Gilt : Steel);
    }
    // Fold the contrasting cuff into the back of the plated shin.
    const V Heel = Calf(.48) + V(-13.73, -7.7, 0.);
    Fluting(Shin, Heel + V(2.31, 2.1, 13.8), Heel + V(-1.72, -3.7,-3.1),
            Heel + V(1.13,-3.81 - Rake,-15.), Front, 4.2, 1.3, BlueSteel, Steel);
    Pin(Shin, Heel + V(-1.91,-1.74,3.64), Edge, 1.64);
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
        Ferrule(Shin, Guard + V(-7.3, 0, 5), Guard + V(-11.9, 0, 5), 10., 9.37, Gilt);
        Jewel(Shin, Guard + V(-12, 0, 5), 7, 10, Storm, Midnight);
    }
    else if (Sabaton)
        Vane(Shin, Guard + V(-3, -4, -4), Guard + V(-5, -31, 9), 6, Casing, Edge);
    if (Ornate(Boots))
    {
        for (int I : {-1, 1})
        {
            const V Top = Buckle + V(-4.44, 11.8 * I, 6.12);
            const V Mid = Buckle + V(-6.73, 5.27 * I, .17);
            const V End = Buckle + V(-5.91, -.4 * I,-7.26);
            Fluting(Shin, Top, Mid, End, Front, 3.34, 1.06, Edge, Wind ? Frost : Silver);
            Pin(Shin, Buckle + V(-4.7, 10.17 * I, -3.24), Edge, 1.68);
            Fluting(Shin, Buckle + V(-4., I * 8., 7.3), Buckle + V(-5.73, I * 3.7, 7.4),
                    Buckle + V(-6.18,0.,1.23), Front, 1.68, .73, Steel, Wind ? Gilt : Silver);
        }
    }
    else
    {
        Ferrule(Shin, Buckle + Front * 4.7, Buckle + Front * 6.31, 5.48, 4.52, Midnight);
        Pin(Shin, Buckle + Front * 6.16, Edge, 3.3);
    }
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
        Strip(-Height, Height, Midnight.As(Grain::Mail).Shade(.61));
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

// The hood and scarf are cut from curved strips. Their lower edges ride
// higher at the nape and dip below the jaw. Keep the forehead open to the
// eye line instead of closing each band with a flat horizontal lid.
template <typename Shape, typename Shade>
void Drape(Mesh &M, int Around, int Along, Shape At, Shade Dye,
           std::initializer_list<Harness::Strip> Trim = {})
{
    auto Sample = [&](int I, int J) {
        const double A = 2 * UE_DOUBLE_PI * I / Around;
        const double T = double(J) / Along;
        const V U = At(A + .001, T) - At(A - .001, T);
        const V W = At(A, T + .001) - At(A, T - .001);
        return Mesh::PatchSample{At(A, T), (U ^ W).GetSafeNormal(1.e-18), Dye(A, T)};
    };
    if (Trim.size())
    {
        check((Trim.end() - 1)->Last == Along);
        Harness::Inlay(M, Harness::StripAxis::Rows, Around, Trim, Sample);
    }
    else
        M.Patch(Around + 1, Along + 1, Sample);
}

V RingPoint(double A, double Width, double Depth, double Center, double Height)
{
    return V(-Width * sin(A), Center + Depth * cos(A), Height);
}

void Cowl(Mesh &Chest)
{
    auto Fold = [](double A, double T) {
        const double Arch = .5 - .5 * cos(A);
        const double Gather = 1.9 * sin(A * 5 + T * 3.) + .7 * cos(9 * A - T);
        return RingPoint(A, 22 + 6 * T + 2 * sin(T * UE_DOUBLE_PI) + Gather,
                         13 + 6 * T + Gather, -9 - 3 * T,
                         184 + T * (8 + 8 * Arch) - 5 * cos(A) + 2 * sin(A * 2. - T));
    };
    Drape(Chest, 72, 18, Fold, [](double A, double T) {
        return Coat.Shade((.54 + .37 * T) * (1. + .17 * sin(5 * A + 3 * T)));
    });
    const int32 Band = Chest.FirstVertex();
    Drape(Chest, 72, 7, [&](double A, double T) {
        const double Height = .72 + .104 * T - .064 * sin(2. * A);
        const double Bulge = .12 + .72 * sin(T * UE_DOUBLE_PI);
        return Fold(A, Height) + RingPoint(A, Bulge, Bulge, 0., 0.);
    }, [](double, double T) { return (T < .19 ? Ink : Wool.Shade(.76 + .53 * T)).Woven(Grain::Braid); });
    Chest.WrapGrain(Band, 73, 8);
    Drape(Chest, 72, 9, [&](double A, double T) {
        return Fold(A, 1.) + RingPoint(A, 2.2, 2.2, 0, 0) * sin(T * UE_DOUBLE_PI) + Up * (3.1 * T - 1.);
    }, [](double, double T) { return Wool.Shade(.59 + .61 * T); });
}

void Hood(Mesh &M)
{
    // The long temple darts curve into a peaked hood. Work up from the
    // actual edge, keeping the cloth clear of both the quiff and the nape.
    auto Edge = [](double A) {
        const double C = cos(A), Brow = FMath::SmoothStep(.094, .783, C);
        return 187.6 + 35.9 * Brow + 5.49 * FMath::SmoothStep(-.1, .41, C)
               - 5.32 * FMath::SmoothStep(.77, 1., C) - 1.52 * C * C + 1.16 * sin(A * 2.);
    };
    auto Cut = [&](double A, double T) {
        const double Z = FMath::Lerp(Edge(A), 249.9, T);
        const double Crest = FMath::SmoothStep(220., 250., Z);
        const double Crown = FMath::Clamp((Z - 222.) / 28., 0., 1.);
        const double S = sqrt(FMath::Max(.0001, 1. - Crown * Crown));
        const double Fall = 1. - FMath::SmoothStep(190., 216., Z);
        const double Peak = FMath::SmoothStep(232., 250., Z);
        const double Turn = 5. * A + .21 * Z + .62 * cos(A*2.);
        const double Fold = (1.46 * cos(Turn) + .51 * sin(2. * Turn + .61)) * (1 - .81 * Crest);
        const double Ease = FMath::SmoothStep(.53, .98, cos(A)) * (1. - Peak);
        const double Brow = 2.83 * Ease * (1. - FMath::SmoothStep(.0, .29, T));
        return RingPoint(A, S * (20.3 + 2.79 * Fall + 1.1 * Crest + .71 * Fold),
                         S * (24.0 + Fold + 1.59 * Crest + Brow + 3.3 * Peak),
                         12.4 - 4.7 * Fall - 10.1 * Peak, Z);
    };
    Drape(M, 96, 44, Cut, [&](double A, double T) {
        const double Z = FMath::Lerp(Edge(A), 249.9, T);
        const double Turn = 5. * A + .21 * Z + .62 * cos(A*2.);
        return Coat.Shade(.79 + .24 * cos(Turn) + .34 * T + .09 * sin(2. * Turn + .61));
    });
    // Let the raised seams follow the tucks all the way to the peak.
    // Keep the bottom of the seam inside the rolled edge at the neck.
    for (int Side : {-1, 1})
    {
        auto Dart = [&](double U, double T) {
            const double A = Side * (1.94 + .38 * T - .33 * sin(T * UE_DOUBLE_PI)) + .084 * U;
            const double Z = .054 + .917 * T;
            const double Rise = (.12 + .81 * (1. - U * U)) * (1. - .63 * T);
            return Cut(A, Z) + RingPoint(A, Rise, Rise, 0., 0.);
        };
        M.Patch(9, 31, [&](int I, int J) {
            const double U = I / 4. - 1., T = J / 30.;
            const V Across = Dart(U + .01, T) - Dart(U - .01, T);
            const V Along = Dart(U, T + .001) - Dart(U, T - .001);
            const Finish Dye = I == 0 || I == 8 ? Coat.Shade(.32) : Wool.Shade(.96 + .29 * U * Side);
            return Mesh::PatchSample{Dart(U, T), (Across ^ Along).GetSafeNormal(1.e-16), Dye};
        });
    }
    // Fold the hem back on itself. The shadow under the narrow binding
    // gives the opening thickness and keeps the face forward of the cloth.
    auto Binding = [&](double A, double H, double Lift) {
        return Cut(A, H / (249.9 - Edge(A))) + RingPoint(A, Lift, Lift, 0, 0);
    };
    const int32 Band = M.FirstVertex();
    Drape(M, 96, 10, [&](double A, double T) {
        return Binding(A, 3.84 * T, 1.21 * sin(T * UE_DOUBLE_PI) + .13 - 3.36 * pow(1. - T, 5))
               - Up * (.93 * sin(T * UE_DOUBLE_PI));
    }, [](double A, double T) {
        const Finish Dye = T < .18 ? Ink : T > .91 ? Coat.Shade(.46) : Wool.Shade(.94 + .27 * sin(A * 5 + T));
        return Dye.Woven(Grain::Braid);
    });
    M.WrapGrain(Band, 97, 11);
    // A double woven selvedge and short running stitches go around the
    // face opening. Anchor them to the fold, so the darts cannot cut away.
    Drape(M, 96, 5, [&](double A, double T) {
        return Binding(A, 4.33 + 1.27 * T, .28 + .13 * sin(T * UE_DOUBLE_PI));
    }, [](double, double T) { return Coat.Shade(T < .19 ? .43 : T > .81 ? 1.5 : .79); });
    for (int I = -17; I < 18; ++I)
    {
        const double A = I * .093;
        auto Stitch = [&](double D) { return Binding(A + D, 4.94 + D * 4.6, .53); };
        M.Stem(Stitch(-.023), Stitch(.023), .212, .18, Flax.Woven(Grain::Braid).Shade(.56), 5);
    }
    // Close the small gathering at the top with an actual turned seam.
    const V Top(0, 2.22, 250.14);
    for (int I = 0; I < 96; ++I)
    {
        const double A = I * UE_DOUBLE_PI / 48;
        M.Tri(Cut(A, 1.), Cut(A + UE_DOUBLE_PI / 48, 1.), Top, Coat, Up);
    }
}

// Hammer the plate along a rounded outline. The rolled rim turns back
// underneath the flange. The cool recess separates gilding from enamel
// even in a wide shot, where a narrow line of paint would disappear.
void ArmorPanel(Mesh &M, V P, double Depth, Finish Body, Finish Edge,
                std::initializer_list<Cut> Outline, double Bend = .005, double Slope = 0.)
{
    const int Count = int(Outline.size());
    auto Point = [&](int I) {
        const Cut K = Outline.begin()[(I + Count) % Count];
        return V(0, K.Y, K.Z);
    };
    double Area = 0.;
    for (int I = 0; I < Count; ++I)
        Area += (Point(I) ^ Point(I + 1)).X;
    // The last row is a single shared apex. Wind the outline clockwise
    // so the visible surface faces the near side as the rings contract.
    const int Step = Area < 0 ? 1 : -1;
    constexpr int Fillet = 5;
    auto Rim = [&](int K) {
        K = (K + Count * Fillet) % (Count * Fillet);
        const int I = (K / Fillet) * Step;
        const V B = Point(I);
        const V A = FMath::Lerp(B, Point(I - Step), .26);
        const V C = FMath::Lerp(B, Point(I + Step), .26);
        const double T = (K % Fillet) / double(Fillet - 1);
        return FMath::Lerp(FMath::Lerp(A, B, T), FMath::Lerp(B, C, T), T);
    };
    struct Row { double R, H, Light; };
    constexpr Row Shape[] = {
        {.86, -.97, .36}, {.964, -.75, .37}, {.998, -.29, .43}, {1., .067, .42},
        {.99, .177, .62}, {.96, .319, 1.27}, {.929, .39, 1.12}, {.896, .404, .91},
        {.884, .39, .48}, {.861, .28, .38}, {.824, .31, .59}, {.771, .423, .72},
        {.675, .602, .87}, {.518, .804, 1.06}, {.309, .93, 1.19}, {.14, .985, 1.16}, {0., 1., 1.08}};
    constexpr int Last = 16;
    auto Form = [&](V D, int J) {
        const Row &R = Shape[J];
        D = D * R.R;
        return P + D + Front * (Depth * R.H - Bend * (D.Y * D.Y + .57 * D.Z * D.Z) - Slope * D.Z);
    };
    // Split at the shoulder and the bottom of the recess. Re-evaluate
    // the brush at each corner with that side's own starting polish.
    auto Sample = [&](int K, int J, Finish Material) {
        const V R = Rim(K);
        const V Side = Form(Rim(K + 1), J) - Form(Rim(K - 1), J);
        const V Run = Form(R, FMath::Min(J + 1, Last)) - Form(R, FMath::Max(J - 1, 0));
        const V N = J == Last ? (Front + Up * Slope).GetSafeNormal() : (Side ^ Run).GetSafeNormal(1.e-16);
        const double A = R.Y * Shape[J].R, H = R.Z * Shape[J].R;
        const double Brush = sin(.19 * A + .08 * H) * .063 + cos(.31 * H - .13 * A) * .048;
        const double Light = Shape[J].Light * (.97 + .012 * H - .005 * A + Brush);
        // Keep the original painted line at the transition.
        Finish Paint = Material;
        Paint.Color = (J >= 4 && J <= 8 ? Edge : Body).Color;
        Paint.Roughness = FMath::Clamp(Paint.Roughness + float(.08 * (1. - Shape[J].R) + Brush - .1 * (J == 6)), .35f, .94f);
        return Mesh::PatchSample{Form(R, J), N, Paint.Shade(Light)};
    };
    auto Band = [&](int First, int End, Finish Material) {
        M.Patch(Count * Fillet + 1, End - First + 1, [&](int K, int J) {
            return Sample(K, First + J, Material);
        });
    };
    Band(0, 4, Body);
    Band(4, 9, Edge);
    Band(9, Last, Body);
}

// A turned socket with a burnished lip and a recessed enamel bed.
// Ordinary rivets use the same section at the smaller tooling scale.
void ArmorStud(Mesh &M, V P, double Radius, Finish Edge, Finish Face)
{
    struct Course { double R, H, Light, Tilt; };
    constexpr Course Lathe[] = {{.89,-.59,.42,-.73}, {1.,-.24,.54,-.19}, {1.,.0,.84,.24},
        {.94,.12,1.24,.8}, {.84,.15,1.07,1.35}, {.76,.12,.61,-1.4}, {.71,.07,.49,-2.3},
        {.68,.17,.84,.38}, {.53,.29,1.16,1.45}, {.34,.35,1.14,3.6}, {0.,.39,1.,0.}};
    const int Sides = Radius > 6 ? 42 : Radius > 3 ? 24 : 12;
    M.Patch(Sides + 1, 11, [&](int I, int J) {
        const double A = -2. * UE_DOUBLE_PI * I / Sides;
        const V U = Forward * cos(A) + Up * sin(A);
        const Course &K = Lathe[J];
        const V N = J == 10 ? Front : ((J == 5 || J == 6 ? -U : U) + Front * (J < 2 ? K.Tilt : FMath::Abs(K.Tilt))).GetSafeNormal();
        const Finish Dye = J < 6 ? Edge : Face;
        return Mesh::PatchSample{P + (U * K.R + Front * K.H) * Radius, N,
                                 Dye.Shade(K.Light * (.94 + .23 * U.Z * K.R))};
    });
}

// The fluted vane is closed all the way around, including its underside.
// Shape the ridge, not just the outline, so an angled view catches light.
void ArmorQuill(Mesh &M, V Root, V Bend, V Tip, double Width, Finish Body,
                Finish Edge, V Normal = Front, double RootFraction = .44)
{
    struct Crest { double Side, Rise, Light; };
    constexpr Crest Section[] = {
        {-1.,0.,.57}, {-.962,.118,.89}, {-.87,.19,1.28}, {-.78,.21,.72},
        {-.69,.19,.58}, {-.42,.34,.77}, {-.18,.57,1.09}, {-.076,.68,1.22},
        {.03,.71,1.26}, {.14,.61,.88}, {.35,.34,.61}, {.69,.16,.76},
        {.83,.106,1.2}, {.957,.052,.91}, {1.,-.03,.65}, {.76,-.17,.61},
        {0.,-.37,.51}, {-.74,-.19,.51}};
    constexpr int Count = 18;
    const int Long = Width > 7. ? 16 : 11;
    auto Form = [&](int I, double T) {
        const Crest &C = Section[(I + Count) % Count];
        const V A = FMath::Lerp(Root, Bend, T), B = FMath::Lerp(Bend, Tip, T);
        const V Axis = (B - A).GetSafeNormal();
        const V U = (Axis ^ Normal).GetSafeNormal();
        const V N = U ^ Axis;
        const double W = Width * (.022 + RootFraction * (1. - T) + (1. - RootFraction * .64) * sin(T * UE_DOUBLE_PI));
        return FMath::Lerp(A, B, T) + (U * C.Side + N * C.Rise) * W;
    };
    Harness::Inlay(M, Harness::StripAxis::Columns, Long,
                   {{4, Edge}, {8, Body}, {9, Edge}, {12, Body}, {14, Edge}, {Count, Body}}, [&](int I, int J) {
        const double T = J / double(Long);
        const V U = Form(I + 1, T) - Form(I - 1, T);
        const V W = Form(I, T + .002) - Form(I, T - .002);
        const int K = I % Count;
        const Finish Paint = K <= 3 || K == 8 || K == 12 || K == 13 ? Edge : Body;
        return Mesh::PatchSample{Form(I, T), (U ^ W).GetSafeNormal(1.e-17),
                                 Paint.Shade(Section[K].Light * (.62 + .58 * T + .14 * sin(6.1 * T)))};
    });
}

// An interlinked curtain. The front and rear arcs of adjacent courses
// cross on opposite sides of the backing, so each link sits in its own
// shadow. The narrow top course is tucked into the fastening strip.
void ArmorMail(Mesh &M, V P, int Columns, int Rows, double R, double Drape, Finish Edge)
{
    if (Rows <= 1)
    {
        MailFall(M, P, Columns, Rows, R, Drape, Edge);
        return;
    }
    const double Height = (Rows - 1) * .656 * R;
    auto Lining = [&](double U, double T) {
        return P + V(4.36 * U * U + T * .8 * Drape, U * (Columns + .31) * R - 1.1 * T,
                     T * Height + R * .84 * U * U);
    };
    // Keep the binding on the entire lowest course, including the
    // second triangle beneath each link. Leave the steel rings separate.
    Harness::Inlay(M, Harness::StripAxis::Rows, 22, {{1, Edge}, {7, Midnight}}, [&](int I, int J) {
        const double U = 1. - I / 11., T = (J / 3.5 - 1.) * (1. + 1.1 / (Rows - 1));
        const V Side = Lining(U - .02, T) - Lining(U + .02, T);
        const V Rise = Lining(U, T + .02) - Lining(U, T - .02);
        return Mesh::PatchSample{Lining(U, T), (Side ^ Rise).GetSafeNormal(),
                                 J == 0 ? Edge.Shade(.68) : Midnight.Shade(.46 + .09 * cos(U * 5))};
    });
    for (int J = 0; J < Rows; ++J)
    {
        const int Count = Columns - J % 2;
        for (int I = 0; I < Count; ++I)
        {
            const double U = (2. * I - Count + 1) / (Columns + .31);
            const V C = Lining(U, -1. + J * (2. / (Rows - 1))) + Front * (.69 * R);
            const double Tilt = .62 * (J % 2 ? -1 : 1);
            const V X = (Forward - Front * (.53 * U)).GetSafeNormal();
            const V Y = (Up + Front * Tilt).GetSafeNormal();
            const V Normal = (Y ^ X).GetSafeNormal();
            M.Patch(15, 6, [&](int A, int B) {
                const double T = UE_DOUBLE_PI * A / 7., S = UE_DOUBLE_PI * B * .4;
                const V Out = (Y * sin(T) + X * cos(T)).GetSafeNormal();
                const V N = Out * cos(S) - Normal * sin(S);
                const V Point = C + (X * (.96 * cos(T)) + Y * (1.04 * sin(T)) + N * .243) * R;
                const Finish Metal = J % 2 ? Steel : Silver.Shade(.68);
                return Mesh::PatchSample{Point, N, Metal.Shade(.72 + .18 * Out.Y - .16 * Out.Z - .31 * U * U)};
            });
        }
    }
}


void Circlet(Mesh &M, const Piece &Helmet)
{
    const bool High = Masterwork(Helmet);
    const Finish Edge = High ? Frost : Gilt.Shade(1.35);
    const Finish Fillet(Grain::Gold, 0xc27c32);
    auto BandPoint = [](double A, double T) {
        const double Wave = 2.44 * cos(2. * A) - 1.52 * cos(4 * A);
        const double D = 1.11 * sin(T * UE_DOUBLE_PI) + .42 * sin(3 * T * UE_DOUBLE_PI);
        return RingPoint(A, 17.67 + D, 19.39 + D, 13.68, 221.44 + 6.91 * T + Wave);
    };
    Drape(M, 128, 14, BandPoint, [&](double A, double T) {
        return T < .12 || T > .88 ? Edge : T < .21 || T > .8 ? Bronze.Shade(.36) :
               Fillet.Shade(.84 + .41 * T + .18 * cos(8 * A));
    }, {{2, Edge}, {3, Bronze}, {11, Fillet}, {12, Bronze}, {14, Edge}});
    // The three sets of leaves turn around the hairline, with an open
    // centre above the quiff. The highest pair lean slightly backwards.
    for (int S : {-1, 1})
    {
        const V Side(S, 0, 0);
        ArmorQuill(M, V(S * 13, 4, 223), V(S * 17, -13, 226), V(S * 12, -26, 241),
                   7.52, Bronze, Edge, Side - Forward * .42, .71);
        ArmorQuill(M, V(S * 17, 12, 221), V(S * 19, 8, 243),
                   V(S * 14, -11, High ? 259 : 252), 9.3, Gilt, Edge, Side, .74);
        ArmorQuill(M, V(S * 12.4, 26.1, 224), V(S * 14.2, 29, 237),
                   V(S * 13, 21, High ? 252 : 248), 8.57, Fillet, Edge, Side + Forward * .81, .68);
        ArmorQuill(M, V(S * 16, 12, 223), V(S * 18, 24, 226), V(S * 5, 35, 231),
                   4.32, Gilt, Edge, Side + Forward * .7);
    }
    ArmorPanel(M, V(-19, 13, 224), 3.9, Midnight, Gilt,
               {{-13, 1}, {-8, 5}, {-3, 11}, {4, 8}, {12, 3}, {8, -1}, {2, -9}, {-5, -4}}, .014);
    Jewel(M, V(-22.9, 14, 225), 4.64, 6.7, Stone(Helmet), Edge);
    for (int J : {-1, 1})
        ArmorStud(M, V(-20.3, 13 + J * 8, 225.4), 1.33, Bronze, Edge);
}

// Each segment of the visor follows a single curved shell. Keep the
// gold return above the cheek and the lower edge tucked beneath the chin.
void ArmorVisor(Mesh &M, Finish Edge)
{
    auto Plate = [](double A, double T, double Lift) {
        const double C = cos(A);
        const double Jaw = FMath::SmoothStep(.18, .97, C);
        const double Bottom = 200.7 - 8.47 * C - 1.93 * Jaw;
        const double Top = 219.44 - 7.86 * FMath::SmoothStep(0., .73, C) + .77 * C * C;
        const double R = 1.48 * sin(UE_DOUBLE_PI * T) + .83 * T + Lift;
        const double Keel = (1.12 + .92 * sin(T * UE_DOUBLE_PI)) * pow(FMath::Max(0., C), 23.);
        return RingPoint(A, 17.9 + R, 21.77 + R + Keel, 14.35, FMath::Lerp(Bottom, Top, T));
    };
    auto Surface = [&](int Across, int Along, auto At, auto Paint) {
        M.Patch(Across + 1, Along + 1, [&](int I, int J) {
            const double U = I / double(Across), T = J / double(Along);
            const V A = At(U + .001, T) - At(U - .001, T);
            const V B = At(U, T + .001) - At(U, T - .001);
            return Mesh::PatchSample{At(U, T), (A ^ B).GetSafeNormal(1.e-16), Paint(U, T)};
        });
    };
    const double Half = 1.52;
    // Roll the ventail over the lining. Leave a dark metal return
    // inside the eye slit even when viewed from the far temple.
    Surface(56, 10, [&](double U, double T) {
        return Plate((1. - 2. * U) * Half, T, -1.32);
    }, [](double, double) { return Midnight.Shade(.42); });
    Surface(56, 4, [&](double U, double T) {
        return Plate((2. * U - 1.) * Half, 1. + .026 * sin(UE_DOUBLE_PI * T), -1.32 * T);
    }, [&](double, double T) { return T < .44 ? Edge : BlueSteel; });
    Surface(56, 10, [&](double U, double T) {
        return Plate((2. * U - 1.) * Half, T, -1.26);
    }, [](double, double) { return Midnight.Shade(.13); });
    Harness::Ventail(M, Plate, Steel, BlueSteel);
    for (int J : {-1, 1})
    {
        Surface(48, 7, [&](double U, double T) {
            const double A = (2. * U - 1.) * Half;
            const double Roll = UE_DOUBLE_PI * (T - .5);
            return Plate(A, (J == 1 ? .984 : .029) + .057 * sin(Roll), 1.01 * cos(Roll) - .08);
        }, [&](double U, double T) {
            return (J == 1 ? Edge : BlueSteel).Shade(.79 + .39 * sin(T * UE_DOUBLE_PI) + .16 * (U - .5));
        });
    }
    Surface(36, 7, [&](double U, double T) {
        const double A = (2 * U - 1) * Half;
        const V Lower = Plate(A, 0., -.09);
        const V Chin = RingPoint(A, 9.4, 11.8, 14.35, 188.34 - cos(A));
        return FMath::Lerp(Chin, Lower, T) - Up * (1.51 * sin(UE_DOUBLE_PI * T));
    }, [](double, double T) { return Midnight.Shade(.5 + .43 * T); });
}

// Layer the red horsehair into one broad silhouette instead of two
// intersecting cones. Individual locks turn under at staggered heights.
void ArmorPlume(Mesh &M, double Length)
{
    Ferrule(M, V(0, 12, 242.8), V(0, 10, 250.1), 4.7, 4., Bronze);
    for (int K = 0; K < 4; ++K)
    {
        const double Side = K == 0 ? 1.4 : K == 1 ? -1.6 : K == 2 ? -2.7 : .5;
        const double Spread = K == 0 ? .96 : K == 1 ? .89 : K == 2 ? .58 : .46;
        const double Lift = K == 0 ? 21.1 : K == 1 ? 17.3 : K == 2 ? 14. : 7.;
        auto Hair = [&](double A, double T) {
            const double Wave = (3.72 + .27 * K) * (T + .081 * sin(T * UE_DOUBLE_PI));
            const double R = .035 + Spread * (1. - T) * (.72 + 1.24 * sin(UE_DOUBLE_PI * T));
            const double Tuft = 1 + .12 * sin(5 * A + 2.6 * T + K);
            const double S = sin(A) * R * Tuft;
            return V(Side * (1. - .31 * T) + 4.05 * R * cos(A) * Tuft,
                     10. - Length * (67. - K * 4.93) * T + 5.21 * S * cos(Wave),
                     249.97 + Length * (Lift * sin(Wave) - 3.11 * K * T * T + 2.74 * sin(T * 7.63) * T) + S * 6.43);
        };
        Drape(M, 18, 22, Hair, [&](double A, double T) {
            const double Streak = .19 * sin(5. * A + 2.6 * T + K) + .12 * cos(7. * A + T);
            return (K == 3 ? Under : Wine).Shade(.57 + .46 * T + Streak + .28 * sin(A));
        });
    }
}

void Head(Mesh &M, const Piece &Helmet)
{
    const bool Metal = Helmet.Is(TEXT("Helm")), Mail = Helmet.Is(TEXT("Coif"));
    const bool Cap = Helmet.Is(TEXT("Cap"));
    if (Helmet.Is(TEXT("Crown")))
    {
        Circlet(M, Helmet);
        return;
    }
    if (!Cap && !Mail && !Metal)
    {
        Hood(M);
        return;
    }
    const Finish Edge = Binding(Helmet);
    const Finish Dye = Cap ? Leather : Mail ? BlueSteel.As(Grain::Mail) : Steel;
    const Finish Lining = Cap ? Hide : Midnight;
    // One rising arch per panel, from the brow to a small gathering
    // beneath the button. Shape and colour share the very same flutes.
    auto Shell = [Cap, Mail](double A, double T, double Extra) {
        const double H = T * 1.548, C = cos(H), S = sin(H);
        const double R = C * (1. + .237 * S * S + .087 * S);
        const double Turn = A * 8. + 1.7 * T;
        const double Reed = Cap ? .43 * sin(Turn) : Mail ? .26 * sin(Turn) :
                            .64 * cos(Turn) + .21 * cos(2. * Turn - .73);
        const double Crown = R * (Extra + Reed);
        const double Sweep = .83 * S - .65 * cos(A) * R;
        return RingPoint(A, 19.46 * R + Crown, 22.05 * R + Crown,
                         13.4 + Sweep, 222.28 + S * 22.82 - .62 * R * cos(2 * A));
    };
    Drape(M, 80, 21, [&](double A, double T) { return Shell(A, T, 0.); },
          [&](double A, double T) {
        const double B = A * 8. + 1.7 * T;
        const double Plane = Cap || Mail ? sin(B) : cos(B);
        const double Light = .64 + .31 * T + .19 * Plane + .08 * sin(2. * B + T);
        return Dye.Shade(Light + .15 * sin(UE_DOUBLE_PI * T));
    });
    for (int K = 0; K < (Mail ? 6 : 4); ++K)
    {
        const double Root = (K + (Mail ? .42 : 0.)) * 2. * UE_DOUBLE_PI / (Mail ? 6. : 4.);
        auto Rib = [&](double U, double T) {
            const double Bias = Cap ? -.23 : Mail ? .37 : -.13;
            const double A = Root + .118 * U + Bias * T;
            const double Height = (Metal ? 1.92 : 1.21) * (.09 + .91 * cos(U * UE_DOUBLE_PI * .5));
            return Shell(A, .129 + .851 * T, Height * (.12 + .88 * FMath::SmoothStep(.0, .13, T)));
        };
        const Finish Face = Cap ? Rawhide : Mail ? Steel : Edge;
        Harness::Inlay(M, Harness::StripAxis::Columns, 20, {{1, Lining}, {8, Face}, {9, Lining}}, [&](int I, int J) {
            const double U = (I - 4.5) / 4.5, T = J / 20.;
            const V Side = Rib(U + .01, T) - Rib(U - .01, T);
            const V Rise = Rib(U, T + .01) - Rib(U, T - .01);
            return Mesh::PatchSample{Rib(U, T), (Side ^ Rise).GetSafeNormal(1.e-16),
                                     FMath::Abs(U) > .73 ? Lining : Face.Shade(.93 + .31 * U)};
        });
        if (Cap)
            for (int Side : {-1, 1})
                for (int J = 0; J < 13; ++J)
                {
                    const double H = .084 + .059 * J;
                    M.Stem(Rib(.57 * Side, H), Rib(.59 * Side, H + .037),
                           .134, .129, Flax.Woven(Grain::Braid).Shade(.81), 6);
                }
    }
    if (!Metal)
        Ferrule(M, V(0, 14, 243.6), V(0, 14, 246.54), 3.64, 2.74, Cap ? Hide : Edge);
    auto Brow = [&](double A, double T) {
        const double EdgeRoll = 1.37 * sin(T * UE_DOUBLE_PI) + .38 * sin(3 * T * UE_DOUBLE_PI);
        const double Peak = FMath::SmoothStep(.83, 1., cos(A));
        return RingPoint(A, 19.66 + EdgeRoll, 22.61 + EdgeRoll + Peak * .48, 13.,
                         220.62 + 6.58 * T + .57 * sin(2. * A) + 1.12 * Peak);
    };
    const Finish Rim = Cap ? Rawhide : Edge;
    Drape(M, 76, 14, Brow, [&](double A, double T) {
        return T > .69 ? Rim.Shade(.83 + .36 * sin((T - .69) * 11.)) :
               T < .13 ? Ink : T > .55 ? Lining.Shade(.39) :
               Lining.Shade(.93 + .18 * cos(A * 9.));
    }, {{2, Ink}, {10, Lining}, {14, Rim}});
    // The backing narrows at the temple to avoid cutting into the eye.
    Drape(M, 60, 9, [](double A, double T) {
        const double Z = 199.6 + 23. * FMath::SmoothStep(-.21, .46, cos(A)) + 1.18 * sin(A * 3.);
        return RingPoint(A, 18.08, 20.49, 12.5, FMath::Lerp(Z, 224., T));
    }, [&](double, double T) { return Lining.Shade(.61 + .29 * T); });

    Harness::Brow(M, Helmet, Edge);
    if (Cap)
    {
        M.Pair([&]() {
            ArmorPanel(M, V(-17.6, 10, 212), 3.14, Leather, Hide,
                       {{-13, 11}, {8, 11}, {11, -4}, {6, -11}, {-7, -9}, {-12, -3}}, .021);
            for (int I = -1; I <= 1; ++I)
                ArmorStud(M, V(-20.92 + 1.25 * I * I, 13 + 8 * I, 223), 1.59, Hide, Edge);
            for (int I = -3; I <= 3; ++I)
            {
                const double Y = 2.22 * I;
                V A(-19.86 + .068 * I * I, 9.82 + Y, 205.81 + .26 * I * I);
                M.Stem(A, A + V(0., 1.2, .28 * I), .24, .22, Rawhide, 5);
            }
            if (Ornate(Helmet))
                Jewel(M, V(-21., 12, 215), 4.4, 5.8, Stone(Helmet), Edge);
            else
                ArmorStud(M, V(-20.86, 9, 213.44), 3.17, Hide, Bronze);
        });
        return;
    }
    if (Mail)
    {
        M.Pair([&]() {
            ArmorMail(M, V(-18.75, 9.67, 209.47), 8, 9, 1.74, 1.5, Edge);
            ArmorPanel(M, V(-19.7, 10, 219), 3.73, Midnight, Steel,
                       {{-15, 5}, {6, 5}, {13, 1}, {7, -8}, {-5, -6}, {-12, -2}}, .014);
            ArmorStud(M, V(-23.5, 13, 218), 2.89, Midnight, Edge);
            if (Ornate(Helmet))
                Jewel(M, V(-21., 12, 228), 4.26, 6.1, Stone(Helmet), Edge);
        });
        return;
    }
    // The swept temple folds share the fluting of the skull cap.
    for (int S : {-1, 1})
    {
        auto Fold = [&](double T, double U) {
            const double Width = .007 + .074 * sin(T * UE_DOUBLE_PI);
            const double A = S * (1.35 - T * .927);
            const double H = .163 + .27 * T + S * U * Width;
            const double Emboss = .34 + 1.13 * (1. - U * U) * sin(T * UE_DOUBLE_PI);
            return Shell(A, H, Emboss);
        };
        Harness::Inlay(M, Harness::StripAxis::Columns, 15,
                       {{2, BlueSteel}, {3, Edge}, {5, BlueSteel}, {6, Edge}, {8, BlueSteel}}, [&](int I, int J) {
            const double T = J / 15., U = (I - 4) / 4.;
            const V Side = Fold(T, U + .01) - Fold(T, U - .01);
            const V Rise = Fold(T + .01, U) - Fold(T - .01, U);
            return Mesh::PatchSample{Fold(T, U), (Side ^ Rise).GetSafeNormal(1.e-16),
                                     I == 2 || I == 6 ? Edge : BlueSteel};
        });
    }
    ArmorVisor(M, Edge);
    M.Pair([&]() {
        ArmorPanel(M, V(-18.67, 10, 214), 4.26, BlueSteel, Edge,
                   {{-15, 2}, {-9, 10}, {6, 9}, {12, 2}, {8, -11}, {-4, -14}, {-11, -8}}, .013);
        if (Ornate(Helmet))
        {
            ArmorQuill(M, V(-19, 10, 217), V(-20.4, -13, 222), V(-19, -21, 236), 5.95, Steel, Edge);
            if (Masterwork(Helmet))
            {
                ArmorQuill(M, V(-20.4, 10, 217), V(-19.8, -6, 237), V(-15, -2, 250), 5.4, Gilt, Silver);
                ArmorQuill(M, V(-21.4, 14, 215), V(-22.65, 17, 232), V(-15, 15, 252), 4.6, Silver, Gilt);
            }
        }
        ArmorQuill(M, V(-20.09, .54, 215), V(-24.85, 4.12, 208), V(-21.71, 14, 206.57),
                   1.89, Steel, Edge, Front, .26);
        ArmorStud(M, V(-23.5, 12, 215), 5.14, Edge, Masterwork(Helmet) ? Stone(Helmet) : Steel);
    });
    ArmorPlume(M, Masterwork(Helmet) ? 1.21 : Ornate(Helmet) ? 1.08 : .83);
}


// The dye of the cape at one point of its pattern, with the trims and the
// divine embroidery. Fold is the painted shade of a fold that never moves.
Finish MantleDye(const Piece &Armor, int I, int J, double Fold)
{
    const bool Divine = Armor.Is(TEXT("Asprika")), Worn = Armor.Worn();
    const bool Fine = Ornate(Armor), High = Masterwork(Armor);
    const Finish Dye = !Worn ? Under.Shade(1.9) : Divine ? Finish(Grain::Linen, 0x9d1728) : Wine;
    const Finish Edge = Fine ? Gilt : Rawhide.Shade(.67);
    // Weave the trim directly into the train. The upper and lower courses
    // of the divine embroidery form a broken lozenge between the bindings.
    if (I == 0 || I == CapePattern::Columns - 1 || J == CapePattern::Rows - 1)
        return Under.Shade(.86);
    if (Worn && (J == 40 || (High && J == 32)))
        return Divine && J == 32 ? Frost : Edge;
    if (Divine && J > 32 && J < 40 && FMath::Abs(I % 14 - 7) == J - 33)
        return Gilt;
    if (High && (I == 2 || I == 54))
        return Edge.Shade(.88);
    return Dye.Shade(Fold);
}
Finish SilkDye(const Piece &Armor, int K, int I, double Light)
{
    const Finish Thread = K ? (Armor.Is(TEXT("Asprika")) ? Frost : Under) : Wine;
    const Finish Base = I == 7 && Ornate(Armor) ? Gilt : I == 0 || I == 8 ? Thread.Shade(.46) : Thread;
    return Base.Shade(Light);
}

#if !UE_BUILD_SHIPPING
// The still mantle that the departure film was rendered with. The game wears
// the same pattern as cloth, from FlatMantle.
void Mantle(Mesh &M, const Piece &Armor)
{
    const CapePattern Shape(Armor);
    const double Drop = Shape.Drop, Fan = Shape.Fan;
    // Hang each section from the same scarf pin. Give the gathers a
    // direction perpendicular to the hanging cloth, so the folds open
    // without cutting across one another as the train flares out.
    auto Fall = [&](double S, double T) {
        const double A = S * 14.16 + .72 * sin(T * 5.) + S * T;
        const double Tail = T * T * (6.17 * sin(S * 13.) + 3.76 * cos(S * 16.) + 6.81 * sin(S * 23.));
        const double Sweep = sin(A) * (2.43 + 5.87 * T) + .87 * cos(A * 2.43 - T);
        const V Out = V(-16. - 92. * T * Fan, -44. - 10. * T, 0.).GetSafeNormal();
        const double Lip = sin(T * 11. * UE_DOUBLE_PI) * FMath::SmoothStep(.86, 1., T);
        return V(-24. + S * (44. + 10. * T) + 6. * T,
                 -1. - 16. * S - Fan * T * (37. + 92. * S) - sin(T * 5.) * 14. - Tail * .23,
                 Drop * (T * (-145. + 34. * S) + 14. * sin(T * 6.) * S * S - Tail))
               + Out * (Sweep + .45 * Lip);
    };
    M.Patch(CapePattern::Columns, CapePattern::Rows, [&](int I, int J) {
        const double S = 1. - I / 56., T = CapePattern::Down(J);
        const V Across = Fall(S - .001, T) - Fall(S + .001, T);
        const V Down = Fall(S, T + .001) - Fall(S, T - .001);
        const V N = (Across ^ Down).GetSafeNormal(1.e-15);
        return Mesh::PatchSample{Fall(S, T), N, MantleDye(Armor, I, J, .71 + .18 * cos(14.16 * S + .77 * sin(5. * T)) + .15 * T)};
    });
    for (int K = 0; K < Shape.Silks; ++K)
    {
        auto Silk = [&](double U, double T) {
            const double Wave = sin(T * 7.6 + .2 * K) * (6.1 + 4.1 * T);
            const double Width = .17 + (1. - T * T) * (9.4 + 1.01 * sin(T * 15.));
            const double Curl = 2.19 * sin(T * 5.8) * U + 1.96 * U * (1. - U);
            return V(-9. + sin(T * 6.) * 4. - Curl * (1. - T),
                     -11. - T * (115. - 26. * K) * Fan,
                     -7. + Wave + T * (12. - 37. * K) + Width * (1. - U));
        };
        M.Patch(CapePattern::SilkColumns, CapePattern::SilkRows, [&](int I, int J) {
            const double U = I / 8., T = J / 38.;
            const V A = Silk(U + .01, T) - Silk(U - .01, T);
            const V B = Silk(U, T + .002) - Silk(U, T - .002);
            return Mesh::PatchSample{Silk(U, T), (A ^ B).GetSafeNormal(1.e-15),
                                     SilkDye(Armor, K, I, .86 + .22 * sin(T * 13.) + .12 * sin(U * UE_DOUBLE_PI))};
        });
    }
}
#endif

// A single strip of leather spirals around the fixed shaft. Raised seams
// and ferrules sit outside the palm. Never move the blade or grip sockets.
void BindGrip(Mesh &M, V Axis, double From, double To, double Radius, Finish Dye)
{
    // The heel of each winding tucks under the next, with a burnished
    // raised saddle between. Keep the same shaft, pitch and palm radius.
    const V Away = (Forward ^ Axis).GetSafeNormal();
    const double Turns = (To - From) / 4.47;
    const int Steps = 11 + int(Turns * 28.);
    struct Welt { double U, Lift, Tilt, Light; };
    const Welt Wrap[] = {{0., 0., .46, .48}, {.087, .13, .29, .81}, {.17, .22, .03, 1.31},
                         {.31, .26, .04, 1.09}, {.61, .29, -.02, 1.02}, {.81, .26, -.13, .89},
                         {.94, .17, -.18, .77}, {1., 0., -.58, .56}};
    M.Patch(8, Steps + 1, [&](int I, int J) {
        const Welt &K = Wrap[I];
        const double T = J / double(Steps), A = T * Turns * 2. * UE_DOUBLE_PI;
        const V N = Forward * cos(A) - Away * sin(A);
        const double R = Radius + K.Lift - .19 * FMath::SmoothStep(.94, 1., T);
        const double Scuff = .94 + .18 * sin(A * 1.18) + .091 * cos(2.1 * A + K.U);
        const V P = Axis * (FMath::Lerp(From, To, T) - 4.38 * K.U) + N * R;
        return Mesh::PatchSample{P, (N + Axis * K.Tilt).GetSafeNormal(), Dye.Shade(K.Light * Scuff)};
    });
}

namespace Forge
{
using namespace Forging;
const Finish Saddle(Grain::Leather, 0x723421);

// Rolled steel seat, a dark recess and a clear raised stone. The cushion
// cut is defined by one continuous outline so the small settings on the
// hilt turn with the metal instead of looking like flat painted diamonds.
void Seal(Mesh &M, V P, V Face, double Width, double Height, double Depth,
          Finish Rim, Finish StoneDye, double Cutback, bool Dawn = false)
{
    const V Side = (Up ^ Face).GetSafeNormal(), Rise = Face ^ Side;
    const Course Ring[] = {{-.52, .85, .46, Oxide}, {-.18, .98, .63, Oxide},
                           {0., 1., .72, Rim}, {.12, .963, 1.31, Rim}, {.17, .877, .89, Rim},
                           {.12, .837, .51, Oxide}, {.16, .764, .91, Temper}, {.31, .651, .61, BlueSteel},
                           {.35, .61, 1.25, Rim}, {.43, .56, .54, StoneDye}, {.53, .491, .77, StoneDye},
                           {.91, .16, 1.21, StoneDye}, {1., 0., 1.24, StoneDye}};
    const int Sides = Width > 6. ? 40 : 24;
    auto Radial = [&](double A) {
        const double Ease = 1. - Cutback * (.5 - .5 * cos(4. * A));
        return (Side * (Width * cos(A)) + Rise * (Height * sin(A))) * Ease;
    };
    M.Patch(Sides + 1, 13, [&](int I, int J) {
        const double A = I * 2. * UE_DOUBLE_PI / Sides;
        const Course &C = Ring[J], &After = Ring[FMath::Min(J + 1, 12)], &Before = Ring[FMath::Max(0, J - 1)];
        const V U = Radial(A + .013) - Radial(A - .013);
        const V D = Radial(A) * (After.Radius - Before.Radius) + Face * (Depth * (After.Z - Before.Z));
        const V Normal = J == 12 ? Face : (U ^ D).GetSafeNormal();
        const double Plane = cos(4. * A + (J < 11 ? .27 : -.79));
        const double Glint = J == 10 && I == Sides / 8 ? 1.24 : 0.;
        const double CutLight = J > 8 ? .31 * Plane + .26 * sin(2. * A + .3) : .073 * Plane;
        const double Value = J == 12 ? 1. : .93 + .25 * sin(A) + CutLight + Glint;
        const double Pitch = J == 10 ? .054 * Plane : J == 11 ? .079 * sin(4. * A) : 0.;
        const V StoneNormal = (Normal + Side * (.33 * cos(3. * A)) - Rise * (.33 * sin(3. * A))).GetSafeNormal();
        return Mesh::PatchSample{P + Radial(A) * C.Radius + Face * (Depth * (C.Z + Pitch)),
                                 J == 10 || J == 11 ? StoneNormal : Normal, C.Surface.Shade(Value * C.Value)};
    });
    if (!Dawn)
        return;

    // The split sun of the road. A small brass thread runs around the
    // blue seat, then breaks into two swept leaves and one upright ray.
    // Reliefs end inside the existing socket and blade silhouette.
    auto Sun = [&](double A, double R, double Lift) {
        return P + Radial(A) * R + Face * (Depth * Lift);
    };
    M.Patch(3, 21, [&](int I, int J) {
        const double T = J / 20., U = I - 1.;
        const double A = UE_DOUBLE_PI * (.072 + T * .856);
        const double Ease = .17 + .83 * sin(T * UE_DOUBLE_PI);
        const V N = (Face + Radial(A).GetSafeNormal() * (.21 * U)).GetSafeNormal();
        return Mesh::PatchSample{Sun(A, .754 + .054 * U * Ease, I == 1 ? .419 : .32),
                                 N, Rim.Shade(I == 1 ? 1.54 : .81)};
    });
    for (int S : {-1, 0, 1})
    {
        auto Flare = [&](double T, double U) {
            const double Curve = sin(T * UE_DOUBLE_PI);
            const double A = UE_DOUBLE_PI * (.5 + S * (.212 - .057 * T + .049 * Curve)) +
                             U * (.014 + .081 * (1. - T));
            const double R = .705 + T * (S ? .461 : .681);
            const double Peak = (.42 - T * .31) + .119 * (1. - FMath::Abs(U)) * (1. - .93 * T);
            return Sun(A, R, Peak);
        };
        M.Patch(5, 8, [&](int I, int J) {
            const double T = J / 7., U = (2 - I) * .5;
            const V Across = Flare(T, U - .08) - Flare(T, U + .08);
            const V Run = Flare(T + .01, U) - Flare(T - .01, U);
            const V N = (Across ^ Run).GetSafeNormal();
            return Mesh::PatchSample{Flare(T, U), N, Rim.Shade(.93 + .4 * T + .33 * U)};
        });
    }
}

// A solid swept quillon. At each station the side is carved back into
// two grooves, then rolls over the top. The thin counterguard on ornate
// blades uses the same bevels at a smaller scale.
void Quillon(Mesh &M, V Root, V Axis, double Length, double Rise, double Half,
             double Depth, int S, Finish Rim, Finish Enamel, bool Leaf)
{
    const V Side = Forward * S, Outside = (Side ^ Axis).GetSafeNormal();
    const V Vertical = Outside ^ Side;
    const int Steps = Leaf ? 22 : 30;
    struct Roll { double H, Depth, Value; Finish Dye; };
    const Roll Edge[] = {{1., 0., 1.23, Rim}, {.95, .32, 1.17, Rim}, {.81, .51, .84, Rim},
                         {.7, .57, .56, Oxide}, {.58, .71, .92, Enamel}, {.26, .9, 1.11, Enamel},
                         {.07, 1., 1.17, Enamel}, {-.13, .96, .86, Enamel}, {-.54, .74, .63, Enamel},
                         {-.69, .61, .48, Oxide}, {-.83, .52, .86, Rim}, {-.955, .31, .73, Rim},
                         {-1., 0., .59, Rim}};
    for (int F : {-1, 1})
    {
        const V Out = Outside * F;
        auto Profile = [&](int K, double T) {
            const Roll &R = Edge[FMath::Clamp(K, 0, 12)];
            const double Wave = sin(T * UE_DOUBLE_PI);
            const double Bend = Leaf ? 1.64 : Rise > 10. ? -2.47 : Rise > 0. ? 1.41 : -2.21;
            const double Height = Rise * T * T + Wave * Bend - .73 * sin(2. * UE_DOUBLE_PI * T);
            const double Draw = FMath::SmoothStep(.71, 1., T);
            const double Neck = 1. - .59 * T + .18 * sin(8.4 * T) + .32 * Draw;
            const double Taper = 1. - FMath::SmoothStep(.74, 1., T);
            return Root + Side * (Length * T) + Vertical * (Height + R.H * Half * Neck * Taper) +
                   Out * (Depth * R.Depth * (1. - .47 * T) * Taper);
        };
        Harness::Inlay(M, Harness::StripAxis::Columns, Steps,
                       {{2, Rim}, {3, Oxide}, {9, Enamel}, {10, Oxide}, {12, Rim}}, [&](int I, int J) {
            const double T = J / double(Steps);
            const int K = F > 0 ? I : 12 - I;
            const double T0 = FMath::Min(T, .98);
            const V U = Profile(K + F, T0) - Profile(K - F, T0);
            const V Run = Profile(K, T0 + .002) - Profile(K, T0 - .002);
            const Roll &R = Edge[K];
            const double Shade = .81 + .27 * T + .14 * sin(8.9 * T + .4 * R.H);
            return Mesh::PatchSample{Profile(K, T), (U ^ Run).GetSafeNormal(), R.Dye.Shade(R.Value * Shade)};
        });
    }
}


// Follow the fitted steel from the tang to its exact contact point.
// Retain the old heel, notch and shoulder stations. Cubic tangents turn
// the silhouette through those stations without increasing its width.
void DoubleEdge(Mesh &M, const Piece &Weapon, V Axis, double H, double W, double End)
{
    const bool Great = Weapon.Is(TEXT("Greatsword")), Spear = Weapon.Is(TEXT("Spear"));
    const bool Dagger = Weapon.Is(TEXT("Dagger")), Worn = Weapon.Worn();
    const bool Fine = Ornate(Weapon);
    const double Heel = H + (Spear ? 10. : 7.), Notch = H + (Spear ? 14. : 15.);
    const double Shoulder = End - (Spear || Dagger ? 13. : 23.);
    const double Root = Worn ? .59 : .85, Waist = Dagger ? .72 : .82, Neck = Dagger ? .56 : .71;
    struct Section { double Z, Width, Depth; };
    auto Profile = [&](double Z) -> Section {
        const double Pull = Spear ? -.025 : Dagger ? -.017 : -.0048;
        const double Pitch = -(Spear ? .017 : Dagger ? .011 : .0057);
        if (Z >= End)
            return {End, 0., 0.};
        if (Z < Heel)
        {
            const double T = (Z - H) / (Heel - H);
            return {Z, W * FMath::CubicInterp(Root, .48 * (1. - Root), 1., 0., T),
                    3.4 + .2 * FMath::SmoothStep(0., 1., T)};
        }
        if (Z < Notch)
        {
            const double T = (Z - Heel) / (Notch - Heel);
            return {Z, W * FMath::CubicInterp(1., 0., Waist, Pull * (Notch - Heel), T),
                    3.6 - .2 * FMath::SmoothStep(0., 1., T)};
        }
        if (Z < Shoulder)
        {
            const double Run = Shoulder - Notch, T = (Z - Notch) / Run;
            const double Hollow = Dagger ? .039 : Spear ? .065 : Great ? .014 : .009;
            // The narrower dagger and leaf-shaped spear swell back
            // into the point. Keep the fuller deep at the forte.
            const double Width = FMath::CubicInterp(Waist, Pull * Run, Neck, Pitch * Run, T) -
                                 Hollow * sin(2 * UE_DOUBLE_PI * T) * sin(UE_DOUBLE_PI * T);
            return {Z, Width * W, FMath::CubicInterp(3.4, -.3, 2.1, -1.9, T)};
        }
        const double Run = End - Shoulder, T = (Z - Shoulder) / Run;
        return {Z, W * FMath::CubicInterp(Neck, Pitch * Run, 0., -Neck * 1.035, T),
                FMath::CubicInterp(2.1, -.63, 0., -2.6, T)};
    };
    const Finish Inlay = Fine ? Binding(Weapon) : Spear ? Brass : Worn ? Temper : Brass.Shade(.8);
    const Finish Grind = Worn ? Polish : Polish.Shade(.82);
    const int Belly = Great ? 28 : Spear || Dagger ? 12 : 20;
    const int Steps = 8 + Belly + 10;
    auto Station = [&](int J) {
        if (J < 4)
            return FMath::Lerp(H, Heel, J / 4.);
        if (J < 8)
            return FMath::Lerp(Heel, Notch, (J - 4) / 4.);
        if (J < 8 + Belly)
            return FMath::Lerp(Notch, Shoulder, (J - 8) / double(Belly));
        return J == Steps ? End : FMath::Lerp(Shoulder, End, (J - 8 - Belly) / 10.);
    };
    for (int S : {-1, 1})
    {
        const V Side = Forward * S;
        const Finish Face = Flat.Shade((S > 0 ? .49 : .97) * (Worn ? 1. : .91));
        struct Lane { double U, Lift, Value; Finish Dye; };
        const Lane Grindstone[] = {
            {0., .55, .65, Oxide}, {.061, .556, .85, Oxide}, {.121, .602, 1.14, BlueSteel},
            {.152, .686, .74, Inlay}, {.195, .898, 1.31, Inlay}, {.223, .968, 1.21, Inlay},
            {.28, 1., .98, Face}, {.364, .97, 1.19, Face}, {.53, .899, 1.04, Face},
            {.668, .804, .82, Face}, {.711, .757, .48, Temper}, {.748, .71, .62, BlueSteel},
            {.772, .687, .83, Grind}, {.874, .401, 1.09, Grind}, {.956, .151, 1.24, Grind},
            {1., 0., 1.03, Grind}};
        for (int D : {-1, 1})
        {
            const V Out = (Forward ^ Axis).GetSafeNormal() * D;
            // End the fuller in a rounded scoop before the point. Beyond
            // it, a continuous convex bevel carries the edge to the tip.
            auto Scoop = [&](const Section &Row, double U) {
                const double Run = End - H;
                return FMath::SmoothStep(.66, .84, (Row.Z - H) / Run + .075 * FMath::Square(U / .28));
            };
            auto Point = [&](const Section &Row, int I) {
                const Lane &L = Grindstone[FMath::Clamp(I, 0, 15)];
                const double Crown = L.U < .28 ? FMath::Lerp(L.Lift, 1.07 - .25 * L.U, Scoop(Row, L.U)) : L.Lift;
                return Axis * Row.Z + Side * (Row.Width * L.U) + Out * (Row.Depth * Crown);
            };
            const int Dir = S * D;
            M.Patch(16, Steps + 1, [&](int I, int J) {
                const int K = Dir > 0 ? I : 15 - I;
                const Lane &L = Grindstone[K];
                const double Z = Station(J), T = (Z - H) / (End - H);
                const Section Row = Profile(Z), Guide = Profile(FMath::Min(Z, End - .71));
                const V U = Point(Guide, K + Dir) - Point(Guide, K - Dir);
                const V Run = Point(Profile(Guide.Z + .07), K) - Point(Profile(Guide.Z - .07), K);
                const V Normal = (U ^ Run).GetSafeNormal();
                const double Streak = .8 + .17 * T + .104 * sin(11. * T + S * .8 + L.U) +
                                      .057 * sin(23. * T - L.U * 2.1) + .046 * cos(7.3 * L.U + T * 4.);
                const double Flash = FMath::SmoothStep(.75, .93, T) * .22 +
                                     FMath::SmoothStep(.026, .16, T) * .13;
                const Finish Dye = K < 6 && Scoop(Row, L.U) > .48 ? Face : L.Dye;
                return Mesh::PatchSample{Point(Row, K), Normal, Dye.Shade((Streak + Flash) * L.Value)};
            });

            // A forked climbing leaf near the socket. Trace its two
            // branches over the crown of the fuller, not in a flat plane.
            auto Filigree = [&](double Start, double Stop, double Bow, double Scale, Finish Line) {
                M.Patch(5, 11, [&](int I, int J) {
                    const double T = J / 10., U = (I - 2) * .5 * Dir;
                    const double Spread = sin(T * UE_DOUBLE_PI);
                    const Section Row = Profile(FMath::Lerp(Start, Stop, T));
                    const double Flare = .304 + .14 * T + Bow * Spread;
                    const double X = Flare + Scale * U * (.07 + .93 * Spread);
                    const double Lift = Row.Depth * (1. - .59 * (X - .28)) + .16 +
                                        .18 * Spread * (1. - FMath::Abs(U));
                    const V At = Axis * Row.Z + Side * (Row.Width * X) + Out * Lift;
                    const V N = (Out + Side * (.13 + .24 * U)).GetSafeNormal();
                    return Mesh::PatchSample{At, N, Line.Shade(.96 + .32 * T - .37 * U)};
                });
            };
            const double Run = (Shoulder - Notch) * (Spear ? .93 : Dagger ? .73 : .58);
            const double Start = Notch - (Worn ? 3.1 : 1.);
            const Finish Wire = Fine ? Inlay : Worn ? BlueSteel : Temper;
            Filigree(Start, Start + Run, .204, .083, Wire);
            if (Fine || Spear)
                Filigree(Start + Run * .34, Start + Run * .83, -.027, .061, Inlay);
            if (Masterwork(Weapon))
                Filigree(Start + Run * .56, Start + Run * 1.05, .103, .057, Inlay);
        }
    }
    if (!Worn)
        return;
    // A single seed of enamel set deep in the channel, just above the
    // engraving. The rest of the blade is left clear for moving light.
    const double Base = FMath::Lerp(Notch, Shoulder, Spear ? .49 : .67);
    const double Span = (Shoulder - Notch) * .098;
    for (int D : {-1, 1})
    {
        const V N = (Forward ^ Axis).GetSafeNormal() * D;
        M.Patch(5, 11, [&](int I, int J) {
            const double T = J / 10., U = D * (I - 2) * .5;
            const Section Row = Profile(Base + Span * (T * 2. - 1.));
            const double Facet = sin(T * UE_DOUBLE_PI);
            const double Lift = .606 * Row.Depth + .66 * Facet * (1. - FMath::Abs(U));
            const V At = Axis * Row.Z + Forward * (Row.Width * .108 * U * (.04 + Facet)) + N * Lift;
            return Mesh::PatchSample{At, (N + Forward * (.48 * U)).GetSafeNormal(),
                                     (Fine ? Inlay : Stone(Weapon)).Shade(.96 + .43 * T - .23 * U)};
        });
    }
}


void Crescent(Mesh &M, const Piece &Weapon, Finish Edge)
{
    // Keep the arc through the impact socket (0,34,95). A short
    // hollow grind turns up under the silver edge on the two cheeks.
    Turn(M, Forward, {{-23., 7.4, .91, Temper}, {-22.4, 8.8, 1.1, Steel},
                      {-21., 9., 1.23, Steel}, {-20.5, 8.4, .67, BlueSteel}, {-19.7, 8.53, .75, Edge},
                      {-18., 8.2, 1.11, Edge}, {-17.6, 7.8, .52, Oxide}, {-13., 7.57, .68, Temper},
                      {-8., 8.54, 1.18, Steel}, {0., 9.33, .97, Temper}, {8., 9.78, .78, BlueSteel}},
         Up * 92, .037);
    const Finish FlatDye = Ornate(Weapon) ? BlueSteel : Temper;
    struct Grind { double H, Relief, Value; Finish Dye; };
    const Grind Cuts[] = {
        {0., 0., .41, Oxide}, {.14, .13, .79, BlueSteel}, {.24, .44, 1.16, FlatDye},
        {.38, .39, .93, FlatDye}, {.49, .21, 1.19, FlatDye}, {.54, .04, .83, Temper},
        {.563, -.16, .58, Oxide}, {.594, -.27, .71, Oxide}, {.614, -.19, .89, Edge},
        {.654, .13, 1.19, Edge}, {.68, .15, .73, BlueSteel}, {.72, .18, 1.17, Steel},
        {.75, .16, .74, BlueSteel}, {.79, .16, .95, Flat}, {.84, .14, 1.07, Polish},
        {.95, .08, 1.14, Polish}, {1., 0., 1.27, Polish}};
    for (int S : {-1, 1})
    {
        const V Out(S, 0, 0);
        auto Section = [&](double T, double H, double Lift) {
            const double A = (T - .5) * 1.44;
            const V Heel = Out * 6 + V(0, 5, 79 + T * 25);
            const V Bit(0, 36 - 45 * (1. - cos(A)), 91 + 34 * sin(A) + 8 * (T - .62));
            return FMath::Lerp(Heel, Bit, H) + Out * Lift;
        };
        auto Point = [&](double T, int I) {
            const Grind &G = Cuts[FMath::Clamp(I, 0, 16)];
            return Section(T, G.H, G.Relief);
        };
        M.Patch(17, 29, [&](int I, int J) {
            const double T = (S > 0 ? J : 28 - J) / 28.;
            const Grind &G = Cuts[I];
            const V U = Point(T, I + 1) - Point(T, I - 1);
            const V Run = Point(T + S * .005, I) - Point(T - S * .005, I);
            const double Wear = .81 + .29 * T + .109 * cos(11 * T + G.H * 1.8) -
                                .14 * pow(2. * T - 1., 6.);
            return Mesh::PatchSample{Point(T, I), (U ^ Run).GetSafeNormal(), G.Dye.Shade(G.Value * Wear)};
        });
        // Return each bevel across the thickness of the upper and lower
        // horn. Capping a whole horn with one triangle leaves a visible slit.
        for (double T : {0., 1.})
        {
            V A = Point(T, 0);
            for (int I = 1; I <= 16; ++I)
            {
                const V B = Point(T, I);
                M.Quad(A, B, V(0, B.Y, B.Z), V(0, A.Y, A.Z),
                       Cuts[I].Dye.Shade(T > .5 ? .88 : .54), T > .5 ? Up : -Up);
                A = B;
            }
        }
        // Engraving follows both the sweep and the taper. The brass
        // branches emerge together at the socket and turn back on the bit.
        for (int K : {-1, 1})
        {
            M.Patch(5, 17, [&](int I, int J) {
                const double T = J / 16., U = S * K * (I - 2) * .5;
                const double Fan = sin(T * UE_DOUBLE_PI);
                const double H = .16 + .27 * Fan + U * .049 * (.055 + Fan) + .135 * T;
                const double Sweep = .5 + K * (.42 * T - .063 * Fan);
                const double Rise = .47 + .23 * Fan * (1. - FMath::Abs(U));
                const V N = (Out + Forward * (.22 + .38 * U)).GetSafeNormal();
                return Mesh::PatchSample{Section(Sweep, H, Rise), N, Edge.Shade(.97 - .33 * U)};
            });
            const V Joint = Section(.5 + K * .23, .501, .49);
            Chase(M, Joint, Section(.5 + K * .25, .347, .61),
                  Section(.5 + K * .29, .292, .56), Out, .85, Edge);
        }
        Chase(M, Section(.5, .20, .51), Section(.5, .43, .54), Section(.5, .55, .23), Out, 1.14, Polish);
    }
    Seal(M, V(-9.88, 0, 92), Front, 13., 14.6, 4.84, Edge, Stone(Weapon), .107, Ornate(Weapon));
    Seal(M, V(7.05, 0, 92), -Front, 11., 13., 2.95, Edge, Temper, .12);
    if (Masterwork(Weapon))
        for (int S : {-1, 1})
        {
            const V From(-6, -4, 92 + S), To(-5, -34, S > 0 ? 117 : 69);
            const V Ridge = From + .43 * (To - From) + Front * 4.8;
            Quillon(M, From - Front, Up, 30., To.Z - From.Z, 5.7, 4.2, -1, Edge, Temper, true);
            M.Stem(FMath::Lerp(Ridge, To, .978), To, .35, .14, Edge, 5);
        }
}

void Flanges(Mesh &M, const Piece &Weapon, Finish Edge)
{
    // The six flanges have a recessed enamel flute and a continuous
    // rounded grind. Their heel, heel tip, crest and crown anchors stay
    // fixed. The ornate thorn seats inside the steel rather than hanging
    // from a single tangent point on the crest.
    const bool Rich = Ornate(Weapon);
    const double R = Masterwork(Weapon) ? 25. : 21.;
    const Finish Line = Rich ? Edge : Flat;
    for (int I = 0; I < 6; ++I)
    {
        const double A = I * UE_DOUBLE_PI / 3.;
        const V N(sin(A), cos(A), 0), Across = N ^ Up;
        const Finish Enamel = I % 2 ? Temper : BlueSteel;
        struct Rib { double X, Height, Light; Finish Dye; };
        const Rib Flute[] = {{0., 3., .46, Oxide}, {.12, 3.02, .78, Enamel},
                             {.21, 3.16, 1.12, Enamel}, {.27, 3.12, .89, Enamel},
                             {.34, 2.72, .51, Oxide}, {.39, 2.68, .91, Line},
                             {.45, 2.83, 1.16, Line}, {.49, 2.92, .81, Line},
                             {.56, 2.94, .94, Enamel}, {.68, 2.56, .74, Temper},
                             {.73, 2.41, .73, Oxide}, {.77, 2.32, .88, Flat},
                             {.91, 1.17, 1.17, Polish}, {1., 0., 1.29, Polish}};
        for (int S : {-1, 1})
        {
            const V Face = Across * S;
            auto Section = [&](double T, int J) {
                const Rib &F = Flute[FMath::Clamp(J, 0, 13)];
                const double Swell = sin(T * UE_DOUBLE_PI);
                const double End = R - 6. + 6. * Swell * (.68 + .32 * Swell);
                const double Height = FMath::Lerp(73. + 36. * T, 82. + 28. * T, F.X);
                const double Thickness = FMath::Lerp((1. - F.X) * 3., F.Height, Swell);
                return N * FMath::Lerp(6., End, F.X) + Up * Height + Face * Thickness;
            };
            M.Patch(14, 11, [&](int J, int K) {
                const double T = (S > 0 ? K : 10 - K) / 10.;
                const V X = Section(T, J + 1) - Section(T, J - 1);
                const V Z = Section(T + S * .006, J) - Section(T - S * .006, J);
                const Rib &F = Flute[J];
                const double Light = .67 + .34 * T + .13 * cos(8 * T + F.X);
                return Mesh::PatchSample{Section(T, J), (X ^ Z).GetSafeNormal(), F.Dye.Shade(Light * F.Light)};
            });
        }
        const V Heel = N * 6 + Up * 73, Crown = N * 6 + Up * 109;
        M.Tri(Crown + Across * 3, N * (R - 6) + Up * 110, Crown - Across * 3, Line, Up);
        M.Tri(Heel + Across * 3, N * (R - 6) + Up * 82, Heel - Across * 3, Enamel, -Up);
        if (Rich)
        {
            const V From = N * R + Up * 96;
            Turn(M, N + Up * (1. / 3.), {{-2.7, 1.2, .56, Oxide}, {-1.6, 2.35, .84, Edge},
                 {-.7, 2.91, 1.18, Edge}, {0., 2.97, .71, Oxide}, {.61, 2.42, .84, Edge},
                 {1.54, 1.87, 1.12, Edge}, {4.43, .57, 1.03, Line}, {6., 0., 1.23, Line}}, From);
        }
    }
}
} // namespace Forge


void Hafted(Mesh &M, const Piece &Weapon)
{
    const bool Axe = Weapon.Is(TEXT("Axe"));
    const Finish Edge = Binding(Weapon);
    Ashwood(M, Up * 18, Up * 96, 4.6, 4, Leather);
    BindGrip(M, Up, 22., 43.19, 4.56, Hide.Shade(1.34));
    Ferrule(M, Up * 42.73, Up * 45.1, 4.86, 4.89, Edge);
    Forge::Turn(M, Up, {{59., 5.2, .58, BlueSteel}, {60.4, 5.71, 1.14, Steel}, {62., 8.91, .88, Steel},
                {63., 9., 1.16, Steel}, {64., 8.87, .58, BlueSteel}, {69., 8.44, .71, BlueSteel},
                {73., 8.54, .84, BlueSteel}, {91., 7.97, 1.08, Forge::Temper},
                {108., 7.52, .67, BlueSteel}, {115., 7., .94, BlueSteel}}, V::ZeroVector, .041);
    Ferrule(M, Up * 65, Up * 71, 10., 10., Edge);
    Ferrule(M, Up * 109, Up * 115, 9., 10., Edge);
    const double Reach = Ornate(Weapon) ? 126. : 119.;
    Forge::Turn(M, Up, {{114., 6.7, .67, BlueSteel}, {115.2, 7., 1.12, Steel},
                {116., 6.15, .71, Forge::Temper}, {117., 5.4, .97, Steel},
                {Reach - .79, 1.73, 1.09, Forge::Flat}, {Reach, 1., 1.18, Silver}},
                V::ZeroVector, .072);
    if (Axe)
        Forge::Crescent(M, Weapon, Edge);
    else
        Forge::Flanges(M, Weapon, Edge);
}

void Blade(Mesh &M, const Piece &Weapon, double Palm = 1.)
{
    const bool Great = Weapon.Is(TEXT("Greatsword")), Spear = Weapon.Is(TEXT("Spear"));
    const bool Dagger = Weapon.Is(TEXT("Dagger")), Worn = Weapon.Worn();
    const bool Fine = Ornate(Weapon);
    const Finish Edge = Worn ? Binding(Weapon) : Forge::Brass;
    const Finish Gem = Worn ? Stone(Weapon) : Bronze;
    const V Axis = Spear ? LanceAxis : Up;
    const double End = Weapon.BladeEnd();
    const double Pommel = Spear ? -62 : Great ? GreatswordPommel : SwordPommel;
    // Leave room for the thumb to meet the fingertips across the welt.
    // Smaller hands already scale the whole shaft in Fit. Cut the core
    // and the binding together, before adding any of the metal fittings.
    const double Trim = FMath::Max(0., 3.86 + .29 - 3.5 / Palm);
    if (Palm < 1. && !Spear)
    {
        // Fit scales vertices, so a single long face would bridge the
        // two flares and poke through the winding inside the palm.
        auto Core = [&](double Z) {
            const double R = FMath::Lerp(3.8, 3.6, (Z - Pommel) / (24. - Pommel));
            return Forge::Course{Z, R - Trim, 1., Hide};
        };
        Forge::Turn(M, Axis, {Core(Pommel), Core(-11.), Core(11.), Core(19.), Core(24.)});
    }
    else
        M.Stem(Axis * Pommel, Axis * 24, 3.8 - Trim, 3.6 - Trim, Hide, 28);
    BindGrip(M, Axis, Pommel + 9.83, 15.03, 3.86 - Trim, Worn ? Leather : Forge::Saddle);
    Ferrule(M, Axis * 14.16, Axis * 17.68, 4.45, 4.81, Edge);
    M.Stem(Axis * 17.68, Axis * 19.97, 4.81, 5.21, BlueSteel, 32);
    Forge::Turn(M, Axis, {{-7., 2.6, .86, Edge}, {-6.59, 3.32, 1.13, Edge}, {-4.25, 5., .91, Edge},
                {-3.72, 5.31, .52, BlueSteel}, {-3.15, 5.51, .71, BlueSteel},
                {-1., 5.7, 1.04, Forge::Temper}, {1.9, 5.36, .84, BlueSteel},
                {3.73, 4.27, .62, Midnight}, {4.1, 4.19, .72, Edge},
                {5., 4.2, 1.16, Edge}, {PommelRise, 4., .81, Edge}}, Axis * Pommel);
    // The old domed pin sampled the apex half a facet off centre.
    // Give the new pommel the same palm clearance at that high point.
    const double Hub = Great ? 3.14 : 2.18;
    Forge::Seal(M, Axis * (Pommel - 1) + Front * 5.49, Front, Hub * 1.31, Hub * 1.46,
                Hub * .63 * cos(.45 * UE_DOUBLE_PI / 12.), Edge, Fine ? Gem : Edge, .064);
    if (Weapon.Is(TEXT("Axe")) || Weapon.Is(TEXT("Mace")))
    {
        Harness::Langets(M, Weapon, Edge);
        Hafted(M, Weapon);
        return;
    }

    const double H = Spear ? LanceTip - 45 : 21;
    const double W = Spear ? 14 : Great ? 19 : Dagger ? 11 : Worn ? 13 : 7.48;
    const V Socket = Axis * H;
    if (Spear)
    {
        Harness::Langets(M, Weapon, Edge);
        const int32 Slide = M.FirstVertex();
        Ashwood(M, Axis * 17, Axis * H, 3.7, 3.4, Rawhide.Shade(.78));
        BindGrip(M, Axis, 32, 57, 3.67, Hide.Shade(1.29));
        Ferrule(M, Axis * 56, Axis * 61, 3.82, 3.99, Edge);
        // The guide hand slides over the binding and the upper band.
        // Open back out under the langets, without turning the pole.
        const double Scale = FMath::Min(1., 3.5 / (3.99 * Palm));
        if (Scale < 1.)
            M.Reshape([=](V P) {
                const double T = (P | Axis) / (Axis | Axis);
                const double SlideFit = FMath::SmoothStep(17., 27., T) * (1. - FMath::SmoothStep(61., 87., T));
                return P + (P - Axis * T) * ((Scale - 1.) * SlideFit);
            }, Slide);
        Forge::Turn(M, Axis, {{Pommel + 3., 5., .84, BlueSteel}, {Pommel + 8., 4.67, .73, BlueSteel},
                    {Pommel + 9., 4.78, 1.09, Edge}, {Pommel + 12., 4., .94, Edge}});
        Forge::Turn(M, Axis, {{-28., 4.2, .76, Edge}, {-27.4, 4.4, 1.21, Edge}, {-25., 4.24, .91, Edge}});
        Forge::Turn(M, Axis, {{19., 4.4, .73, Edge}, {21.6, 4.4, 1.19, Edge}, {22., 4.16, .84, Edge}});
        Forge::Turn(M, Axis, {{H - 16., 3.91, .68, BlueSteel}, {H - 12., 4.73, 1.13, Steel},
                    {H - 9., 5.68, .92, BlueSteel}, {H - 6., 5.71, .61, Midnight},
                    {H - 2., 6.2, .89, BlueSteel}, {H, 6.8, .98, Steel}});
        Forge::Turn(M, Axis, {{H - 14., 5.2, .71, Edge}, {H - 13., 5.34, .86, Edge},
                    {H - 11., 5.51, 1.17, Edge}, {H - 10., 5.57, .83, Edge}});
        Ferrule(M, Axis * (H - 7), Axis * (H - 3), 6., 6., Edge);
        for (int S : {-1, 1})
            Forge::Quillon(M, Socket - Axis, Axis, Fine ? 15. : 12.4, Fine ? -19. : -13.4,
                           3.67, 2.89, S, Edge, Forge::Temper, true);
    }
    else
    {
        const double Span = Great ? 34. : Dagger ? 18. : Worn ? 24. : 16.;
        const double Rise = Fine ? 17.88 : Dagger ? 1.52 : -3.78;
        for (int S : {-1, 1})
        {
            Forge::Quillon(M, Socket, Axis, Span + 2.36, Rise, Worn ? 5.74 : 4.12, 4.71, S,
                           Edge, Fine ? BlueSteel : Worn ? Forge::Temper : Bronze, false);
            if (Fine)
                Forge::Quillon(M, Socket, Axis, Span + 3., -6., 4.3, 2.63, S, Edge, BlueSteel, true);
        }
    }
    Forge::DoubleEdge(M, Weapon, Axis, H, W, End);
    const double Breadth = Great ? 12.6 : Spear ? 9.23 : Dagger ? 8.7 : Worn ? 10.2 : 7.22;
    const double Height = Great ? 12.99 : Spear ? 10.4 : Dagger ? 9.3 : Worn ? 10.7 : 6.8;
    Forge::Seal(M, Socket + Front * 4.1, Front, Breadth, Height, Worn ? 5.896 : 3.239,
                Edge, Gem, Worn ? .212 : .079, Fine);
    Forge::Seal(M, Socket - Front * 3.73, -Front, Worn ? 8.8 : 6.4, Worn ? 9.4 : 5.65,
                1.97, Edge, Forge::Temper, .19);
}

// Broad, fluted scales. Root each plate in the row above and throw the
// lower point outward over the next course, with a blackened return edge.
void Scales(Mesh &M, V P, bool Shoulder, Finish Lip)
{
    const double H = Shoulder ? 10.1 : 8.85;
    const Finish Glaze(Grain::Bronze, 0x48948b), Turn(Grain::Bronze, 0x91c0ac);
    for (int J = 0; J < 3; ++J)
    {
        const double W = Shoulder ? H : J == 1 ? 7.32 : 7.56 + J * 1.1;
        const int Count = J == 1 || (Shoulder && J == 2) ? 3 : 2;
        for (int I = 0; I < Count; ++I)
        {
            const double Lane = I - .5 * (Count - 1), Arch = Lane * Lane;
            const double Sweep = Shoulder ? 2.6 : -.8;
            V Q = P + V(2.25 * Arch - J * 2.93, Lane * W * 1.94 - Sweep * J,
                        H * J * 1.14 + 3 * Arch - 1.8 * Lane);
            if (J == 0)
                Q.Z += Shoulder ? 2.3 : .88;
            if (Shoulder && J == 2)
                Q += V(2.44 + 2.48 * Arch, -2.87 - 1.53 * Lane, -1.54 - 1.42 * Lane);
            if (!Shoulder && J == 2)
                Q += V(.64, -1.12, -.32);
            // A raised midrib tapers into the point of each scale. Roll
            // both edges away into the shadow behind the neighbouring row.
            auto At = [&](double U, double T) {
                const double Edge = U * U;
                const double Width = (.73 + .31 * sin(T * UE_DOUBLE_PI)) * (1. - .966 * pow(T, 4.));
                const double Slant = -.11 + .3 * T - .73 * Lane * (1. - T) * (1. - T);
                const double Z = H * (1.02 - 2.47 * T + (.57 * T - .39) * Edge * Width);
                const double Drape = Shoulder ? 7.31 * pow(FMath::Max(0., 1. - T), 2.6) : .33 * (Q.Z + Z - P.Z);
                const double Rise = .63 - 5.86 * sin(T * 2.49) - .97 * T;
                const double Curl = Edge * (.53 + 2.2 * Edge) * Width + .76 * pow(T, 12.);
                const double Shadow = .62 * (1. - FMath::SmoothStep(.18, .66, T));
                const double Ridge = 1.04 * Width * (.81 + .32 * cos(T * 4.)) / (1 + 39 * Edge);
                return Q + V(Drape + Rise + Curl + Shadow - Ridge, W * (U * Width + Slant), Z);
            };
            auto Plate = [&](int K, int L) {
                const double U = K / 7. - 1., T = L / 14.;
                const V A = At(U + .004, T) - At(U - .004, T);
                const V B = At(U, T + .004) - At(U, T - .004);
                const int Side = FMath::Abs(K - 7);
                const Finish Shell = Side == 7 ? Midnight :
                    Side == 6 || L == 13 ? (J == 0 ? Lip : Turn.Shade(.83)) :
                    Side == 0 ? Turn : U <= 0. ? Glaze : Teal;
                const double Light = (.47 + .61 * sin(2.4 * T)) * (.81 + .09 * J - .16 * Arch);
                return Mesh::PatchSample{At(U, T), (A ^ B).GetSafeNormal(1.e-15),
                                          Shell.Shade((L == 14 || Side == 5 ? .58 : 1.) * Light)};
            };
            // The plates roll back at each side. Join the two rims at
            // the tip, keeping the raised center between the two alloys.
            const Finish Bound = J == 0 ? Lip : Turn;
            Harness::Inlay(M, Harness::StripAxis::Columns, 13,
                           {{1, Midnight}, {2, Bound}, {7, Glaze}, {12, Teal}, {13, Bound}, {14, Midnight}}, Plate);
            Harness::Inlay(M, Harness::StripAxis::Columns, 1, {{1, Midnight}, {13, Bound}, {14, Midnight}},
                           [&](int K, int L) { return Plate(K, L + 13); });
        }
    }
}

void Mantlet(Mesh &Shoulder, const Piece &Armor)
{
    const bool HideArmor = Armor.Is(TEXT("Leather Armor")), Chain = Armor.Is(TEXT("Chain Mail"));
    const bool Scale = Armor.Is(TEXT("Scale Mail")), Divine = Armor.Is(TEXT("Asprika"));
    const bool Fine = Ornate(Armor), High = Masterwork(Armor);
    const Finish Edge = Binding(Armor);
    const V P(-3.57, 2.7, .62);
    if (!Armor.Worn())
    {
        // A gathered sleeve, tucked in beneath a stitched saddle of
        // oiled leather. The entire lower lip curves in under the arm.
        auto Sleeve = [&](double A, double T, double Lift) {
            const double Arc = -1.09 + 2.61 * T;
            const double Fold = .69 * sin(5. * A + 2.3 * T) + .45 * sin(3. * A - T);
            const double S = cos(Arc);
            const double Shift = sin(Arc);
            const double R = 19.63 + Fold + Lift;
            return P + RingPoint(A, R * S, (R + 1.18) * S, -.67 - Shift * 1.93,
                                 Shift * (18.11 + Lift) - 1.74 * sin(A) * S)
                   - Front * (1.81 + 2.66 * Shift);
        };
        Drape(Shoulder, 44, 21, [&](double A, double T) {
            return Sleeve(A, T, 0);
        }, [](double A, double T) {
            return Wool.Shade(.58 + .54 * T + .18 * sin(5. * A + 2.3 * T));
        });
        Harness::Stay(Shoulder, [&](double A, double T) { return Sleeve(A, T, 0.); },
                      false, Leather, Bronze);
        // Carry the patch smoothly from the top of the sleeve to the
        // outside of the bicep. The tapered flap hangs clear of the cuff.
        auto Saddle = [&](double U, double T, double Lift) {
            const double A = 1.43 + 1.17 * U + .19 * T;
            const double Bottom = .204 + .119 * U * U + .063 * U;
            const double High = .81 - .186 * U * U;
            return Sleeve(A, FMath::Lerp(Bottom, High, T), Lift + .57 * sin(T * UE_DOUBLE_PI));
        };
        Shoulder.Patch(37, 16, [&](int I, int J) {
            const double U = I / 18. - 1., T = J / 15.;
            const V A = Saddle(U + .001, T, 1.) - Saddle(U - .001, T, 1.);
            const V B = Saddle(U, T + .001, 1.) - Saddle(U, T - .001, 1.);
            const bool EdgeFold = I == 0 || I == 36 || J == 0 || J == 15;
            const double Burnish = .69 + .46 * T + .12 * cos(U * UE_DOUBLE_PI) + .09 * sin(5. * U);
            return Mesh::PatchSample{Saddle(U, T, EdgeFold ? .21 : 1.07), (A ^ B).GetSafeNormal(),
                                     EdgeFold ? Hide : Leather.Shade(Burnish)};
        });
        for (int I = -12; I < 12; ++I)
        {
            const double U = I / 12.;
            Shoulder.Stem(Saddle(U, .057, 1.), Saddle(U + 1. / 12., .057, 1.), .59, .59, Hide, 5);
            if (I % 2)
                Shoulder.Stem(Saddle(U, .127, 1.17), Saddle(U + .091, .127, 1.17),
                              .29, .32, Rawhide.Shade(1.16), 5);
        }
        // Bind the upper arc to the yoke, following the roll of the sleeve.
        Shoulder.Patch(33, 5, [&](int I, int J) {
            const double U = I / 16. - 1., T = .84 + J * .029;
            const V A = Saddle(U + .002, T, 1.) - Saddle(U - .002, T, 1.);
            const V B = Saddle(U, T + .002, 1.) - Saddle(U, T - .002, 1.);
            const double Rise = 1.07 + .42 * sin(J * UE_DOUBLE_PI / 4.);
            return Mesh::PatchSample{Saddle(U, T, Rise), (A ^ B).GetSafeNormal(),
                                     J == 0 || J == 4 ? Hide : Rawhide.Shade(.83)};
        });
        // A stamped forked bough, matching the one on the travelling belt.
        const V Slot = Saddle(.01, .49, 1.29);
        ArmorStud(Shoulder, Slot + Front * .41, 5.78, Bronze, Hide);
        V Stem = Slot + Front * 2.78;
        Shoulder.Stem(Stem - Up * 2.92, Stem + Up * 2.57, .54, .71, Rawhide, 7);
        for (int I : {-1, 1})
        {
            Shoulder.Stem(Stem - Up, Stem + Forward * (I * 2.31) + Up * 1.56, .61, .45, Rawhide, 7);
            Pin(Shoulder, Saddle(I * .62, .33, 1.6), Bronze, 1.46);
        }
        return;
    }
    if (Armor.Is(TEXT("Plate Mail")) || Divine)
    {
        Harness::Pauldron(Shoulder, Armor, Divine ? Midnight : Steel, Edge);
        const V Seal(-38, -4, 3);
        if (Divine)
        {
            for (int I = 0; I < 3; ++I)
            {
                const V Root = Seal + V(-I, 0, 4 + I * 3);
                const V Tip = Seal + V(7, -58 + I * 11, 19 + I * 14);
                const V Bend = FMath::Lerp(Root, Tip, .58) + V(-4.1, -7.3, -6.5);
                ArmorQuill(Shoulder, Root, Bend, Tip, 9.11, I == 1 ? Frost : Gilt, I == 1 ? Gilt : Frost);
            }
            ArmorStud(Shoulder, Seal + Front * 2.24, 15.1, Gilt, Midnight);
            Jewel(Shoulder, Seal + Front * 8., 7.8, 13, Storm, Gilt);
        }
        else
        {
            ArmorQuill(Shoulder, Seal + V(9, 26, -2), Seal + V(-1, 3, 12),
                       Seal + V(10, -39, 19), 7.8, BlueSteel, Edge, Front, .17);
            if (Fine)
                ArmorQuill(Shoulder, Seal + Up * 3, Seal + V(-4, -28, 9),
                           Seal + V(3, -38, 26), 6.1, Steel, Edge);
            if (High)
                ArmorQuill(Shoulder, Seal + Up * 7, Seal + V(-4, -21, 16),
                           Seal + V(4, -25, 35), 6.1, Gilt, Silver);
            ArmorPanel(Shoulder, Seal, 5.11, Under, Edge,
                       {{-13, 7}, {0, 14}, {13, 7}, {12, -5}, {0, -17}, {-12, -5}}, .008);
            Jewel(Shoulder, Seal + Front * 5, 5.8, 9, Fine ? Stone(Armor) : Edge, Gilt);
        }
        return;
    }
    // The raised shoulder is one swept cap. It recedes under the collar
    // toward the rear, leaving Rowan a clear sightline above the guard.
    const double W = HideArmor ? 18. : Chain ? 19. : 21.;
    const Finish Cap = HideArmor ? Leather : Chain ? Wool : Teal;
    auto Dome = [&](double A, double T) {
        const double Arc = -1.16 + 2.717 * T;
        const double Lip = sin(Arc), Rim = cos(Arc);
        const double Glance = .52 * sin(5 * A + .62 * T) + .19 * cos(8 * A + .75);
        const double R = W + Glance + 1.7 * sin(UE_DOUBLE_PI * T);
        return P + RingPoint(A, Rim * R, Rim * (R + 4.), -1.93 - 5.91 * Lip,
                             -1.91 + (W + .84) * Lip + 2.44 * Rim * cos(A))
               - Front * (4. * Lip * Lip);
    };
    Drape(Shoulder, 48, 20, Dome, [&](double A, double T) {
        return Cap.Shade(.56 + .39 * T + .16 * sin(A * 5. - .82 * T));
    });
    Harness::Stay(Shoulder, Dome, true, Leather, Edge);
    const Finish Return = HideArmor ? Hide : BlueSteel;
    Drape(Shoulder, 40, 11, [&](double A, double T) {
        const double Arc = T * 2. * UE_DOUBLE_PI;
        const double Lip = W - 1.71 - 1.87 * cos(Arc);
        return P + RingPoint(A, Lip, Lip + 3.5, 1.3, -13.41 - 3.73 * sin(Arc) + 3.26 * cos(A));
    }, [&](double, double T) {
        return T > .59 && T < .73 ? Edge : Return;
    }, {{6, Return}, {8, Edge}, {11, Return}});
    V Boss = P + Front * W;
    if (HideArmor)
    {
        // Stacked boiled leather. Deep saddle stitches follow the underlap.
        for (int J = 0; J < 2; ++J)
        {
            const V A = Boss + V(-4 * J, -5 * J, -14 + 17 * J);
            ArmorPanel(Shoulder, A, 5.67, J ? Leather.Shade(1.28) : Leather, J ? Rawhide : Hide,
                       {{-25, -2}, {-19, 11}, {-10, 16}, {1, 17}, {14, 13}, {24, 3},
                        {22, -7}, {8, -11}, {-8, -12}, {-22, -9}}, .011);
            for (int I : {-1, 1})
            {
                ArmorStud(Shoulder, A + V(-1.48, 14 * I, -4), 2.61, Hide, Edge);
                ArmorQuill(Shoulder, A + V(-5.48, 0, -3), A + V(-6.68, 6 * I, 5.63),
                           A + V(-2.3, 14 * I, 4.7), 2.34, Hide, J ? Rawhide : Bronze, Front, .19);
            }
            if (J)
                for (int I = -3; I <= 3; ++I)
                {
                    V Stitch = A + V(-4.72 + .25 * I * I, 3.78 * I - 1, -7.67 + .11 * I * I);
                    Shoulder.Stem(Stitch, Stitch + V(.17 * I, 2.08, .13 * I), .43, .4, Rawhide, 6);
                }
        }
        if (Fine)
            Jewel(Shoulder, Boss + V(-10, -5, 2), 5.66, 8.38, Stone(Armor), Bronze);
        return;
    }
    if (Chain)
    {
        ArmorMail(Shoulder, Boss + V(-3.7, 0, -13.85), 9, 8, 2.24, 2, Edge);
        ArmorPanel(Shoulder, Boss + V(-5, -3, 6), 6.26, BlueSteel, Edge,
                   {{-28, -3}, {-25, 9}, {-12, 16}, {4, 15}, {19, 9}, {27, -1}, {24, -7},
                    {6, -14}, {-14, -10}}, .009);
        ArmorQuill(Shoulder, Boss + V(-3, 20, 6), Boss + V(-15.4, -7, 25),
                   Boss + V(-4, -31, 13), 8.1, Steel, Edge, Front, .22);
        for (int I : {-1, 1})
        {
            const V Rivet = Boss + V(-8.62, 14 * I - 3, 4.3);
            ArmorStud(Shoulder, Rivet, 2.21, Midnight, Edge);
            ArmorQuill(Shoulder, Rivet + V(.39, I * 2.76, -2), Rivet + V(-4, -4 * I, -8),
                       Boss + V(-11.2, -3, -.5), 1.69, Steel, Edge, Front, .18);
        }
        if (Fine)
            Jewel(Shoulder, Boss + V(-11, -4, 6), 6, 8, Stone(Armor), Edge);
        if (High)
            ArmorQuill(Shoulder, Boss + V(-9, -2, 9), Boss + V(-11, -24, 13),
                       Boss + V(-7, -40, 27), 7, Gilt, Silver);
        return;
    }
    if (Scale)
    {
        ArmorPanel(Shoulder, Boss + V(0, -2, -5), 3.6, Ink, Midnight,
                   {{-31, 14}, {-21, 22}, {10, 18}, {27, 9}, {25, -11}, {5, -21}, {-17, -19}, {-30, -7}});
        Scales(Shoulder, Boss + V(-3, 2, -18), true, Edge);
        ArmorPanel(Shoulder, Boss + V(-10, -8, 10), 6.67, Teal, Edge,
                   {{-32, 7}, {-26, 16}, {-7, 15}, {10, 12}, {27, 5}, {30, -6},
                    {17, -7}, {-2, -5}, {-21, -7}}, .006);
        ArmorQuill(Shoulder, Boss + V(-7, 22, 4), Boss + V(-20.5, -12, 23),
                   Boss + V(-8, -42, 22), 7.31, Teal.Shade(1.53), Edge, Front, .24);
        if (Fine)
            ArmorQuill(Shoulder, Boss + V(-15, -11, 14), Boss + V(-19, -34, 18),
                       Boss + V(-9, -40, 32), 8, Teal, Edge);
        if (High)
            ArmorQuill(Shoulder, Boss + V(-15, -3, 15), Boss + V(-17, -22, 25),
                       Boss + V(-9, -25, 38), 7, Steel, Gilt);
        Jewel(Shoulder, Boss + V(-19.7, -5, 14), 5.4, 7.3, Stone(Armor), Edge);
        return;
    }
}

// Aspen's travelling coat, in the same pattern coordinates as the other
// outfits. Tailor carries it onto her waist and hips with the rest of the gear.
V RidingTunic(double A, double T)
{
    const double X = cos(A), Y = sin(A);
    // The long centre tab gives way to two short panels. A shallow notch
    // separates the tails at the back. Let the sides clear the swinging leg.
    const double FrontTab = FMath::SmoothStep(.74, .995, Y);
    const double BackVent = FMath::SmoothStep(.94, 1., -Y);
    // Ease the forward panel over the leading thigh in guard. On the
    // sword side leave space for the thumb when the arm hangs at rest.
    const double Ease = FMath::SmoothStep(.22, .56, Y) * (1. - FMath::SmoothStep(.70, .96, Y));
    const double Lead = Ease * FMath::SmoothStep(.1, .55, X);
    const double Sword = FMath::SmoothStep(.52, .93, -X);
    const double Drop = 27. + 7. * Y * Y + 4. * FrontTab - 4. * BackVent + .8 * sin(3. * A)
                        - 3. * Lead - 2. * Sword;
    const double Down = Drop * T;
    const double Hip = FMath::SmoothStep(2., 24., Down);
    const double Fold = 1. + T * (.026 * sin(7. * A + .6 + .31 * T) + .013 * sin(13. * A - .39 * T));
    // The sides round out above the leg. Bring them back in before
    // the hands reach the lower edge of the coat.
    const double Side = FMath::SmoothStep(5., 18., Down) * (1. - FMath::SmoothStep(18., 29., Down));
    const double Width = 24. + 8. * Hip + 2.2 * Side - 2. * FMath::SmoothStep(26., 39., Down)
                         + (4. * Lead - 2. * Sword) * T * T;
    const double Depth = 25. + 10. * Hip + 4. * FMath::Max(0., Y) * T + 6. * Lead * T * T;
    // The front seam ends three courses above the hem. Turn out each
    // corner separately and leave a little more length for the cloth to hang.
    const double Open = FMath::SmoothStep(4. / 7., 1., T) * FMath::SmoothStep(.76, 1., Y);
    const double Corner = (A > -.5 * UE_DOUBLE_PI ? 2.6 : -2.6) * Open;
    const double Fall = T * T * (1.25 + 1.55 * FMath::SmoothStep(.37, .94, FMath::Abs(Y)));
    // Take in the upper side panels. Tailor turns the leading side
    // under the forearm. Leave room there for the moving fold.
    const double Dart = FMath::SmoothStep(.12, .44, T) * (1. - FMath::SmoothStep(.41, .82, T));
    const double Gore = FMath::SmoothStep(.36, .63, T) * (1. - FMath::SmoothStep(.69, .97, T))
                          * FMath::SmoothStep(.75, .98, X);
    const double Grip = FMath::SmoothStep(.50, .73, T) * (1. - FMath::SmoothStep(.78, 1., T))
                        * FMath::SmoothStep(.36, .75, -X) * FMath::SmoothStep(.08, .42, Y);
    const double Tail = FMath::SmoothStep(.10, .44, T) * (1. - FMath::SmoothStep(.60, .94, T))
                        * FMath::SmoothStep(.59, .98, -Y);
    return V(X * (Width * Fold - 1.25 * Dart + 1.4 * Gore - 2.6 * Grip) + Corner,
             Y * (Depth * Fold - .9 * Dart - 2.9 * Grip) - 2. * Hip - 3. * Tail,
             143. - Down - 2. * T - Fall);
}

void Tassets(Mesh &Legs, const Piece &Armor, Tunic *Fitted)
{
    const bool Chain = Armor.Is(TEXT("Chain Mail")), Scale = Armor.Is(TEXT("Scale Mail"));
    const bool Plate = Armor.Is(TEXT("Plate Mail")), Divine = Armor.Is(TEXT("Asprika"));
    const Finish Edge = Binding(Armor);
    // The coat flares over the upper thighs. Split it at the front of the
    // stance, leaving the knees free through the longest forward step.
    constexpr int Panels = 36;
    const bool Bare = !Armor.Worn();
    auto Skirt = [Bare, Fitted](double I, double T) {
        const double A = I * 2 * UE_DOUBLE_PI / Panels, X = cos(A), Y = sin(A);
        if (Fitted)
            return RidingTunic(A, T);
        // Paired riding vents clear the lifted thighs while retaining
        // the long side hems and the split at centre front.
        const double Vent = 1. - FMath::SmoothStep(.11, 2.4, FMath::Abs(FMath::Abs(I - 9.) - 5.5));
        T *= 1. - .53 * Vent;
        const double Fold = 1. + .054 * T * sin(7 * A + .6 + .31 * T)
                            + .029 * T * sin(13 * A - .39 * T);
        const double Drop = 36.5 + 17.23 * X * X + 4.1 * sin(3 * A) + 1.13 * sin(8. * A);
        // Keep the rigid fittings on their original seat. Only the
        // exposed wool and the free front split billow over the thigh.
        const double Loose = Bare ? 1. : FMath::SmoothStep(.075, .43, Y);
        const double Ease = Loose * (1 - (1. - T) * (1. - T) * (1. - T));
        const double Drape = Loose * 5.7 * sin(UE_DOUBLE_PI * T);
        // Bow the inner edge of each vent over the raised knee. Taper
        // this out at both the long side seam and the centre front.
        const double Gusset = Ease * FMath::SmoothStep(.55, .70, Y) * (1 - FMath::SmoothStep(.77, .98, Y));
        const double Flare = .36 * Drape + 3.21 * Ease * FMath::Max(0., Y) + 4.4 * Gusset;
        const double Lift = 8.5 * Ease * Vent * (Bare ? 1. : FMath::SmoothStep(.34, .56, Y)) + 7.5 * Gusset;
        return V(X * (27 + 16 * T + Drape + 1.5 * Ease + Lift) * Fold,
                 Y * (26 + 15 * T + Flare) * Fold - T * 7 + 3.5 * Ease, 133 - (Drop - 6 * Gusset) * T);
    };
    // The riding coat remains continuous beneath the belt. The broad
    // folds open around the knee and roll back into the lining. Reverse
    // the ring direction to keep an outward normal as the seam descends.
    // Start Aspen's two free edges at centre front. Keep the other
    // patterns closed on their original side seam.
    const double First = Fitted ? Panels / 4. : Panels;
    static_assert(Tunic::Width == 4 * Panels + 1 && Tunic::Height == 29);
    constexpr double LooseFacing = 2.58;
    // J sets the fold, Course selects the cloth or one of the two hem strips.
    auto ClothPoint = [&](int K, int J, int Course, bool Lined) {
        const double I = First - K * .25, T = J / 28.;
        const double A = I * 2. * UE_DOUBLE_PI / Panels;
        const V U = Skirt(I - .001, T) - Skirt(I + .001, T);
        const V W = Skirt(I, T + .001) - Skirt(I, T - .001);
        const V N = (U ^ W).GetSafeNormal();
        const double Distance = Fitted ? FMath::Min(K, 4 * Panels - K) * .25 : FMath::Abs(I - 9.);
        const double Facing = Fitted ? .48 : LooseFacing;
        Finish Base = Coat;
        if (Lined && Distance < Facing)
            Base = (Fitted ? Wine.Shade(.51 + .15 * T) : Under.Shade(1.33)).Woven(Grain::CutVelvet);
        else if (Distance < Facing + .39)
            Base = Coat.Shade(.54);
        if (Course == 28)
            Base = Bare ? Coat.Shade(.36) : Hide;
        else if (Course == 27)
            Base = Bare ? Wool.Shade(.71) : Leather;
        // The belt compresses the nap, and the free hem brushes the knees.
        if (Base.Kind == Grain::MilledWool)
        {
            const float Rub = .41 * (1. - FMath::SmoothStep(0., .18, T)) + .33 * FMath::SmoothStep(.85, 1., T);
            Base = Base.Woven(Grain::MilledWool, 1.f, Rub);
        }
        const double Light = .73 + .21 * T + .23 * sin(7 * A + .6 + .31 * T)
                              + .11 * sin(13. * A - .39 * T);
        double Hem = J == 28 ? (Fitted ? -.18 : -.68) : J == 27 ? .36 : 0.;
        if (Fitted)
            Hem *= FMath::SmoothStep(0., .8, Distance);
        return Mesh::PatchSample{Skirt(I, T) + N * Hem, N, Base.Shade(Light)};
    };
    if (Bare)
        Legs.Patch(Tunic::Width, Tunic::Height, [&](int K, int J) { return ClothPoint(K, J, J, true); });
    else
    {
        // Cut the armored coat on grid lines. Each side of a seam shares
        // the fold and normal but keeps its own dye and surface response.
        constexpr int FrontColumn = 3 * Panels, HalfWidth = int(4 * LooseFacing);
        auto CoatStrip = [&](int Left, int Right, bool Lined) {
            Legs.Patch(Right - Left + 1, 27, [&](int K, int J) { return ClothPoint(Left + K, J, J, Lined); });
        };
        CoatStrip(0, FrontColumn - HalfWidth, false);
        CoatStrip(FrontColumn - HalfWidth, FrontColumn + HalfWidth, true);
        CoatStrip(FrontColumn + HalfWidth, 4 * Panels, false);
        for (int Course : {27, 28})
            Legs.Patch(Tunic::Width, 2, [&](int K, int J) { return ClothPoint(K, Course - 1 + J, Course, false); });
    }
    // Carry the contrast binding around the riding vents. This close
    // welt follows the lower edge without drawing a second skirt.
    auto WeltPoint = [&](int K, int J, bool Border) {
        const double I = First - K * .25, T = Fitted ? .917 + .006 * J : .868 + .012 * J;
        if (Fitted)
            Fitted->Tack(Legs.FirstVertex(), K, T, Tunic::Detail::Welt);
        const V U = Skirt(I - .002, T) - Skirt(I + .002, T);
        const V W = Skirt(I, T + .002) - Skirt(I, T - .002);
        const V N = (U ^ W).GetSafeNormal(1.e-15);
        // Press the binding flat on the sides where it passes under
        // the hands. Keep the round cord along the free front edges.
        const double Cord = .29 + .37 * sin(UE_DOUBLE_PI * J / 6.);
        const double Side = FMath::Abs(cos(I * 2. * UE_DOUBLE_PI / Panels));
        const double Lift = Fitted ? FMath::Lerp(Cord, .22 + .017 * J, FMath::SmoothStep(.70, .94, Side)) : Cord;
        const Finish Thread = Fitted ? Rawhide : Bare ? Wool : Ornate(Armor) ? Edge : Rawhide;
        const Finish Welt = Border ? Coat : Thread.Shade(.59 + .039 * J);
        return Mesh::PatchSample{Skirt(I, T) + N * Lift, N, Bare && !Fitted ? Welt.Woven(Grain::Braid) : Welt};
    };
    if (Bare)
        Legs.Patch(Tunic::Width, 7, [&](int K, int J) { return WeltPoint(K, J, J == 0 || J == 6); });
    else
    {
        Legs.Patch(Tunic::Width, 2, [&](int K, int J) { return WeltPoint(K, J, true); });
        Legs.Patch(Tunic::Width, 5, [&](int K, int J) { return WeltPoint(K, J + 1, false); });
        Legs.Patch(Tunic::Width, 2, [&](int K, int J) { return WeltPoint(K, J + 5, true); });
    }
    if (Fitted)
    {
        // Turn each edge back into its own red facing. A single tab stretched
        // across both corners would pull taut and run through the raised leg.
        for (int Side : {1, -1})
        {
            const int Column = Side > 0 ? 0 : 4 * Panels;
            const double EdgeAt = First - Column * .25;
            auto Lining = [&](double U, double T) {
                const double Angle = UE_DOUBLE_PI * (Side > 0 ? 1. - U : U);
                const double Roll = FMath::Square((7. * T - 4.) / 3.);
                return Skirt(EdgeAt, T) + V(-Side * 1.04 * sin(Angle), .69 * (cos(Angle) - 1.), 0.) * Roll;
            };
            Legs.Patch(11, 13, [&](int I, int J) {
                const double U = I * .1, T = (J + 16) / 28.;
                const V A = Lining(U + .001, T) - Lining(U - .001, T);
                const V B = Lining(U, T + .001) - Lining(U, T - .001);
                Fitted->Tack(Legs.FirstVertex(), Column, T, Tunic::Detail::Facing);
                const V N = (A ^ B).GetSafeNormal(1.e-15, Forward);
                return Mesh::PatchSample{Lining(U, T), N, Wine.Woven(Grain::CutVelvet).Shade(.48 + .24 * T)};
            });
        }
    }
    else
    {
        // A smaller underflap connects the riding vents when the stride opens.
        // Keep its lower point high enough to leave the knee visible.
        auto Tab = [&](double U, double T) {
            const double I = 9. - 1.83 * U;
            return Skirt(I, (.82 + .12 * (1. - U * U)) * T) +
                   Forward * (1.14 + 1.14 * sin(T * UE_DOUBLE_PI) + .36 * sin(4.63 * U)
                              - 4.5 * (1. - FMath::SmoothStep(.13, .39, T)));
        };
        auto TabPoint = [&](int I, int J, bool Rim) {
            const double U = I / 11. - 1., T = J / 18.;
            const V A = Tab(U + .001, T) - Tab(U - .001, T);
            const V B = Tab(U, T + .001) - Tab(U, T - .001);
            const Finish Dye = Rim ? (Bare ? Under.Woven(Grain::Braid) : Edge)
                               : Wine.Woven(Grain::CutVelvet).Shade(.48 + .18 * U - .15 * T);
            return Mesh::PatchSample{Tab(U, T), (A ^ B).GetSafeNormal(), Dye};
        };
        // Keep the same 22 by 18 cells. The side bindings end where the
        // bottom strip starts, so the two corners are covered only once.
        Legs.Patch(21, 18, [&](int I, int J) { return TabPoint(I + 1, J, false); });
        for (int Left : {0, 21})
            Legs.Patch(2, 18, [&](int I, int J) { return TabPoint(Left + I, J, true); });
        Legs.Patch(23, 2, [&](int I, int J) { return TabPoint(I, J + 17, true); });
    }
    if (Bare)
    {
        // Keep the repair on the turned fold, above the hanging grip.
        // The artifact's broad belt covers more of the upper coat.
        const bool DeepBelt = Fitted && Fitted->HasClasp();
        const V Out = Fitted ? V(-.6, .8, 0.) : Front;
        auto Seam = [&](double T, double Bias) {
            if (DeepBelt)
                return FVector2D(13.2 - 2.46 * T + Bias, .68 + .155 * T);
            if (Fitted)
                return FVector2D(13.5 - .75 * T + Bias, .49 + .22 * T);
            return FVector2D(19.72 - 2.46 * T + Bias, .51 + .34 * T);
        };
        auto Stitch = [&](FVector2D From, FVector2D To, bool Cross) {
            const int Start = Legs.FirstVertex();
            V A = Skirt(From.X, From.Y) + Out * .46;
            V B = Skirt(To.X, To.Y) + Out * .46;
            if (Cross)
            {
                A += Out * .86;
                B += Out * .86;
                Legs.Stem(A, B, .53, .44, Rawhide, 6);
            }
            else
                Legs.Stem(A, B, .67, .74, Coat.Woven(Grain::Cord).Shade(.46), 5);
            if (!Fitted)
                return;
            // Sew each end through one spot, including its cap. The
            // thickness of the thread stays the same when the coat bends.
            int K = Start;
            for (const V &P : Legs.VerticesSince(Start))
            {
                const FVector2D UV = V::DistSquared(P, A) < V::DistSquared(P, B) ? From : To;
                Fitted->Tack(K++, 4. * (First + Panels - UV.X), UV.Y);
            }
        };
        for (int I = 0; I < 9; ++I)
            Stitch(Seam(I / 9., 0.), Seam((I + 1) / 9., 0.), false);
        for (int I = 0; I < 4; ++I)
        {
            const double T = .17 + .21 * I;
            Stitch(Seam(T - .061, -.38), Seam(T + .041, .39), true);
        }
        return;
    }
    const V Hip(-40, -5, 103);
    if (Scale || Chain)
    {
        if (Scale)
        {
            ArmorPanel(Legs, Hip + V(-.6, -.1, .7), 4., Midnight, BlueSteel,
                       {{-18, 16}, {-10, 21}, {16, 20}, {18, 6}, {13, -16}, {2, -21},
                        {-14, -15}, {-18, 3}}, .012, .31);
            Scales(Legs, Hip + V(-3.6, -1, -12), false, Edge);
        }
        else
        {
            ArmorMail(Legs, Hip + V(-2.32, 0, -2), 9, 12, 2.14, 6.2, Edge);
        }
        const V Yoke = Hip + V(Scale ? -9.12 : -5.13, -1, 13);
        ArmorPanel(Legs, Yoke, 3.42, Scale ? Teal : Leather, Scale ? Edge : Hide,
                   {{-21, 3}, {-16, 9}, {12, 10}, {22, 5}, {19, -2}, {-3, -6}, {-16, -7}}, .01, .24);
        for (int S : {-1, 1})
            ArmorStud(Legs, Yoke + V(-1.23, 11 * S, S * 2), 1.94, Hide, Edge);
    }
    else if (Plate || Divine)
    {
        for (int I = 0; I < 3; ++I)
        {
            const V A = Hip + V(-4.14 - 1.47 * I, 1, 12 * I - 15);
            const Finish Steelwork = Divine ? Midnight : I == 2 ? Steel : BlueSteel.Shade(1.52 - .17 * I);
            ArmorPanel(Legs, A, 5.36, Steelwork, Edge,
                       {{-21, -3}, {-18, 11}, {-5, 13}, {12, 16}, {19, 13},
                        {22, 0}, {14, -7}, {-2, -13}, {-18, -8}}, .011, .278);
            for (int S : {-1, 1})
            {
                const V Stud = A + V(-1.74, S * 14.5, -.31 * S);
                ArmorStud(Legs, Stud, 1.71, BlueSteel, Edge);
            }
        }
        if (Ornate(Armor))
        {
            const V Seal = Hip + V(-13.47, 0, 7);
            ArmorPanel(Legs, Seal, 4.61, Divine ? Midnight : Under, Edge,
                       {{-11, 10}, {10, 12}, {10, -3}, {8, -8}, {0, -18}, {-9, -8}}, .012, .21);
            // A raised bough in place of the straight bars of the old clasp.
            ArmorQuill(Legs, Seal + V(-6.04, 0, -12), Seal + V(-5.17, -.21, -2),
                       Seal + V(-2.46, 0, 9), 1.76, Gilt, Edge, Front, .61);
            for (int S : {-1, 1})
                ArmorQuill(Legs, Seal + V(-5.5, 0, -5.31), Seal + V(-5.5, S * 4.8, -.81),
                           Seal + V(-3.1, 6.7 * S, 4.38), 1.97, Divine ? Frost : Edge, Edge);
        }
    }
    else
    {
        ArmorPanel(Legs, Hip + Front * 2.68, 5.05, Leather, Hide,
                   {{-16, 17}, {3, 21}, {15, 21}, {19, 2}, {17, -11}, {7, -22},
                    {-11, -16}, {-16, -9}}, .014, .23);
        const V Welt = Hip + V(-8.78, 0, -9.76);
        ArmorPanel(Legs, Welt, 2.13, Rawhide.Shade(.79), Hide,
                   {{-15, 6}, {-1, 3}, {14, 2}, {16, -4}, {2, -4}, {-14, 1.}}, .014, .21);
        for (int I : {-1, 1})
            ArmorStud(Legs, Welt + V(-.11, 10.63 * I, -2 * I), 1.93, Hide, Edge);
        for (int I = 0; I < 5; ++I)
        {
            const double T = I / 4.;
            const V A = Hip + V(-5.41 + 2.7 * T, -11.76 + .78 * T, -3.2 + 15.21 * T);
            Legs.Stem(A, A + V(.36, .22, 1.94), .31, .27, Rawhide, 6);
        }
        if (Ornate(Armor))
            ArmorStud(Legs, Hip + V(-7.47, 1.76, 6.21), 4.57, Bronze, Stone(Armor));
    }
}

int32 Jerkin(Mesh &Chest, Mesh &Waist, const Piece &Armor, const Piece &Ring, bool Fitted, bool Aspen)
{
    const bool HideArmor = Armor.Is(TEXT("Leather Armor")), Divine = Armor.Is(TEXT("Asprika"));
    const Finish Plate = Divine ? Frost : HideArmor ? Leather : Armor.Is(TEXT("Scale Mail")) ? Teal : Steel;
    const bool Strong = Ring.Is(TEXT("Megingjord"));
    const Finish Edge = Binding(Armor);
    if (Armor.Is(TEXT("Plate Mail")) || Divine)
        Harness::Cuirass(Chest, Armor, Plate, Edge);
    else if (Armor.Worn())
        Harness::Jack(Chest, Armor, Plate, Edge);
    else
    {
        const int32 Strap = Chest.FirstVertex();
        Harness::Baldric(Chest, Leather, Fitted);
        if (Fitted && !Strong)
            Chest.Reshape([](V P) {
                P.Y -= 4. * (1. - FMath::SmoothStep(136., 144., P.Z));
                return P;
            }, Strap);
    }
    // Round the belt into the skirt. A slight drop at the sword hip
    // follows the line of the baldric underneath the separate ring slot.
    const int32 Band = Waist.FirstVertex();
    Chest.Loft({{{0, 0, 123.2}, 31.3, 29.9}, {{0, 0, 132.4}, 30.2, 28.7},
                {{0, 0, 143.3}, 27.3, 26.3}}, Strong ? Midnight : Hide, 48);
    Harness::Belt(Waist, Strong, Strong ? Midnight : Leather, Strong ? Gilt : Bronze);
    // Shorten the band and lining together about the buckle. Raise its
    // pouch with it. Leave Megingjord on its own seat.
    if (Fitted && !Strong)
        Waist.Reshape([](V P) {
            P.Z = 143.3 + .50 * (P.Z - 133.3);
            P.X *= .86;
            P.Y *= .96;
            return P;
        }, Band);
    const int32 SideBag = Waist.FirstVertex();
    if (Strong)
    {
        // Quest equips Megingjord as a ring. Echo its giant's-knot
        // signet in the visible belt clasp from the artifact's title.
        V P(-44, -7, 124);
        ArmorPanel(Waist, P, 5, Bronze, Gilt,
                 {{-23, 8}, {-14, 13}, {16, 13}, {25, 7}, {20, -7}, {0, -13}, {-21, -8}}, .008);
        for (int S : {-1, 1})
            Jewel(Waist, P + V(-5, 12 * S, 1), 9, 10, Midnight, Gilt);
        ArmorStud(Waist, P + V(-6.71, 0, 1), 6.7, Gilt, Storm);
    }
    else
    {
        // Pleated deerskin belt pouch. Flap, rolled lip and brass press
        // stud all follow the same rounded pattern as the bag underneath.
        const V P(-33., -13.77, Fitted ? 134.42 : 124.42);
        Waist.Loft({{P + V(.1, .7, -11.63), 3.54, 5.71},
                    {P + V(-.6, .3, -9.42), 6.17, 10.42},
                    {P + V(.3, 0, -2.42), 7.59, 11.72},
                    {P + V(1.23, -.3, 6.42), 6.51, 10.48},
                    {P + V(2.12, -.3, 9.47), 5.18, 9.31}}, Hide, 13);
        auto Flap = [P](double U, double T) {
            const double Turn = .18 + 1.17 * T;
            const double Lip = -5.56 + 5.31 * U * U + 1.31 * U;
            return P + V(1.12 + (3.87 * U * U - 10.48) * sin(Turn),
                         U * (10.3 + .83 * T) - .41 * T,
                         11.72 * cos(Turn) + Lip * T * T - 1.25 * U);
        };
        auto FlapPoint = [&](int I, int J) {
            const double U = I * .1 - 1., T = J / 13.;
            const V A = Flap(U + .001, T) - Flap(U - .001, T);
            const V B = Flap(U, T + .001) - Flap(U, T - .001);
            const Finish Face = I == 0 || I == 20 || J == 13 ? Hide : Leather;
            return Mesh::PatchSample{Flap(U, T), (A ^ B).GetSafeNormal(), Face.Shade(1.21 - .38 * T)};
        };
        Harness::PanelRows(Waist, 0, 12, {{1, Hide}, {19, Leather}, {20, Hide}}, FlapPoint);
        Harness::PanelRows(Waist, 12, 13, {{20, Hide}}, FlapPoint);
        for (int I = -7; I < 7; ++I)
        {
            const double U = I / 7.;
            Waist.Stem(Flap(U, 1.), Flap(U + 1. / 7., 1.), .51, .47, Hide.Shade(.71), 6);
            if (I % 2)
                Waist.Stem(Flap(U, .89) + Front * .13, Flap(U + .14, .89) + Front * .13, .24, .25, Rawhide, 5);
        }
        const V Clasp = Flap(.02, .7) + Front * .31;
        ArmorStud(Waist, Clasp + Front * .32, 3.1, Hide, Bronze);
    }
    // Hang the pouch behind Aspen's swinging elbow. Move the clasp,
    // stitching and flap on the same arc as the leather.
    if (Aspen)
        Waist.Reshape([Strong](V P) { return P.RotateAngleAxis(Strong ? 33. : 40., V::UpVector); }, SideBag);
    return Fitted ? SideBag : INDEX_NONE;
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
    Ferrule(M, P + V(3., -R, -.4), P + V(3., R, .4), 3.3, 3.3, Edge);
    if (Ring.Is(TEXT("Circle")) || Ring.Is(TEXT("Loop")))
    {
        const double Radius = Ring.Is(TEXT("Circle")) ? 3.65 : 2.65;
        Ferrule(M, P - Front * .24, P + Front * 1.47, Radius, Radius * .86, Edge);
        Pin(M, P + Front * 1.6, Stone(Ring), Radius * .63);
    }
    else if (Mighty)
    {
        Repousse(M, P, 2.5, Midnight, Gilt, {{-6, 4}, {0, 6}, {6, 4}, {6, -4}, {0, -6}, {-6, -4}});
        for (int S : {-1, 1})
            Fluting(M, P + V(-1.4, S * 4., 3.66), P + V(-3.45, S * 4.84, -.5),
                    P + V(-2., S * 1.32, -5.), Front, 1.18, .52, Gilt, Silver);
        Jewel(M, P + Front * 2.6, 4, 5, Storm, Gilt);
    }
    else
    {
        Repousse(M, P + Front * .21, .87, Ring.Is(TEXT("Band")) ? BlueSteel : Bronze, Edge,
                 {{-3.1, 1.26}, {0., 3.62}, {3.1, 1.26}, {2.91,-1.08}, {0.,-3.41}, {-2.91,-1.08}});
        Jewel(M, P + Front, 2.6, 3.1, Stone(Ring), Edge);
    }
}

#if !UE_BUILD_SHIPPING
// The closed fists of the departure film. Heroes have the hands in Gloves.cpp.
// Turn a continuous, softly squared glove section through the knuckle,
// first curl and fingertip. The stitched sides darken at the folds. Each
// finger follows its own guide around the grip axis with a shorter pinkie.
void Digit(Mesh &M, const V (&Guide)[8], double R, Finish Pad, bool Plated)
{
    auto Path = [&](double T) {
        // Uniform cubic B-spline smooths the interior of a tight curl.
        const double X = FMath::Clamp(T * 7., 0., 7.);
        const int I = FMath::Min(int(X), 6);
        const double U = X - I, W = 1. - U;
        const V A = Guide[FMath::Max(0, I - 1)], B = Guide[I];
        const V C = Guide[I + 1], D = Guide[FMath::Min(7, I + 2)];
        return (A * (W * W * W) + B * (4. - 6. * U * U + 3. * U * U * U) +
                C * (4. - 6. * W * W + 3. * W * W * W) + D * (U * U * U)) / 6.;
    };
    // Sew the leather over the proximal joints, easing it in at the bends.
    auto Radius = [&](double T) {
        auto At = [&](double Position, double Span) {
            const double A = (T - Position) / Span;
            return exp(-A * A);
        };
        const double Joint = .16 * At(.289, .09) + .13 * At(.568, .08);
        const double Wrinkle = .09 * At(.372, .028) + .11 * At(.646, .032);
        return R * (1.12 - .27 * T + Joint - Wrinkle - .83 * pow(T, 20.));
    };
    constexpr int Sides = 18, Rings = 36;
    M.Patch(Sides + 1, Rings + 1, [&](int I, int J) {
        const double A = I * 2. * UE_DOUBLE_PI / Sides, T = double(J) / Rings;
        const V P = Path(T);
        const V Aft = P - Path(T - .038), Ahead = Path(T + .038) - P;
        const V Axis = (Aft + Ahead).GetSafeNormal();
        const V Bend = (Ahead.GetSafeNormal() - Aft.GetSafeNormal()) *
                       (2. / FMath::Max(.1, (Aft + Ahead).Length()));
        const V Side = (Up ^ Axis).GetSafeNormal(), Top = Axis ^ Side;
        const V N = Side * cos(A) + Top * sin(A);
        // Short lames overlap on the back of the fingers. The folds at
        // both hinges remain dark even when the steel catches the sun.
        // Sink the seams into the old section, preserving the grip bore.
        const double Dorsal = N | V(P.X, P.Y, 0.).GetSafeNormal();
        const bool Cover = Plated && Dorsal > -.24;
        const bool Lamina = Cover && ((J >= 6 && J <= 12) || (J >= 14 && J <= 20) ||
                                      (J >= 23 && J <= 27));
        const bool Welt = Lamina && (J == 6 || J == 14 || J == 23);
        const bool Fold = J == 13 || J == 22 || J == 28;
        const double Inset = Fold ? .89 : Welt ? 1. : .986;
        const double Full = (1. - .036 * cos(4. * A)) * Inset;
        // Trim the inside of the final curl before it folds over itself.
        const double Limit = .77 - .16 * FMath::SmoothStep(.72, .82, T);
        const double Depth = FMath::Min(Radius(T) * Full, Limit / FMath::Max(.1, N | Bend));
        const V Surface = P + Depth * (Side * cos(A) + .955 * Top * sin(A));
        // Roll the normal forward only once the finger has curled around the grip.
        const double Tip = 3.9 * pow(T, 24.);
        const V End = N + Axis * (Tip + (Welt ? -.48 : .0));
        const Finish Base = Welt ? Silver : Lamina ? Steel : Plated ? BlueSteel : Pad;
        const double Ridge = Lamina ? .29 * FMath::Max(0., Dorsal) : .0;
        const double Gain = (.86 - .15 * T + .25 * sin(A) + .12 * cos(7. * UE_DOUBLE_PI * T) + Ridge);
        return Mesh::PatchSample{Surface, End.GetSafeNormal(), Base.Shade((Fold ? .48 : 1.) * Gain)};
    });
}

void Fist(Mesh &M, bool Right, bool Hard, bool Mitts, Finish Glove, Finish Lining)
{
    const double S = Right ? -1. : 1.;
    const Finish Back = Hard ? BlueSteel : Glove.Shade(.69);
    M.Loft({{{S * 1.53, -6.1, -10.84}, 3.7, 3.8}, {{S * 1.32, -4.1, -8.2}, 7.21, 6.43},
            {{S * 1.14, -3.62, .7}, 8.87, 8.17}, {{S * 1.73, -3.61, 7.5}, 8.53, 7.38},
            {{S * 1.22, -4.18, 10.7}, 4.83, 5.23}}, Back, 13);
    // The heel of each palm continues into the cuff through wrist roll.
    M.Loft({{{0, -12.7, 0}, 5.53, 6.21}, {{0, -9.38, 0}, 8.17, 8.63},
            {{0, -6.1, .19}, 7.62, 8.41}, {{0, -3., .44}, 6.86, 7.6}},
           Hard ? Lining : Glove.Shade(.56), 12, true);
    if (Mitts)
    {
        M.Loft({{{0, 2, -11}, 6, 6}, {{0, 2, -7}, 10, 9},
                {{0, 3, 6}, 10.4, 9}, {{0, 2, 10.4}, 8, 7}}, Leather, 10);
        const V Face(S,0.,0.);
        for (int J = -1; J <= 1; ++J)
        {
            const double Z = J * 4.62;
            Fluting(M, V(S * 8.13, -3.2, Z + .63), V(S * 11.14, 2.6, Z),
                    V(S * 8.57, 7.51, Z - .74), Face, 2.28, .43, Leather, Rawhide.Shade(.55));
        }
        Fluting(M, V(8.*S, -3., 7.), V(12.7*S, 6., -4.), V(6.*S, 9., -8.),
                Face, 1.14, .68, Leather, Rawhide);
    }
    else
    {
        for (int I = 0; I < 4; ++I)
        {
            const double Z = 7.42 - 4.86 * I, R = I == 3 ? 2.32 : I == 1 ? 2.72 : 2.53;
            const double K = I == 3 ? 1.57 : I == 0 ? .61 : I == 1 ? 0. : .55;
            const double Pull = I == 0 ? -.31 : I == 3 ? .87 : .12;
            const V Guide[8] = {
                V(S * 5.76, -6.41, Z - .04), V(S * (7.46 - .44 * K), -.22, Z + .46),
                V(S * (7.03 - .59 * K), 3.83 - .81 * K, Z + .34),
                V(S * 4.03, 7.86 - K, Z + .19), V(S * .16, 8.63 - K, Z + Pull),
                V(-S * 4.7, 7.4 - .68 * K, Z + Pull), V(-S * 6.76, 3.9 + .12 * K, Z + Pull - .24),
                V(-S * 4.26, 1.18 + .23 * K, Z + Pull - .44)};
            Digit(M, Guide, R, Glove.Shade(1.05 - .057 * I), Hard);
        }
    }
    const V Thumb[8] = {V(-S * 2.78, -7.62, 1.23), V(-S * 5.96, -5.29, 5.61),
                        V(-S * 8.56, -2.81, 7.23), V(-S * 9.11, 1.41, 6.48),
                        V(-S * 8.87, 4.74, 4.28), V(-S * 7.89, 7.12, 2.28),
                        V(-S * 6.29, 8.54, 1.34), V(-S * 4.82, 8.94, .82)};
    Digit(M, Thumb, 3.43, Glove.Shade(1.21), Hard);
    // A leather patch over the back of the hand runs between the wrist
    // and the knuckles. The ring stays on the finger, clear of the patch.
    if (!Mitts)
    {
        auto Panel = [S](double U, double T) {
            const double Arch = .82 * sin(T * UE_DOUBLE_PI);
            const double Width = 10.72 + Arch - 1.71 * U * U - 1.31 * (1. - T) * (1. - T);
            return V(S * Width, -8.82 + 9.59 * T - 1.42 * U * U, U * (7.84 + .51 * T));
        };
        const V Face(S,0.,0.);
        M.Patch(23, 16, [&](int I, int J) {
            const double T = J / 15., U = -S * (I / 11. - 1.);
            const V N = V(S, T * .41 - .22, U * .54).GetSafeNormal();
            const bool Rim = J == 0 || J == 15 || I == 0 || I == 22;
            const bool Edge = J == 1 || J == 14 || I == 1 || I == 21;
            const Finish Base = Rim ? Lining : Edge ? (Hard ? Silver : Rawhide.Shade(.89))
                                                   : Hard ? Steel : Back.Shade(1.26);
            const double Turn = Rim ? 1.71 : Edge ? .32 : 0.;
            const double Shade = .81 + .19 * T + .16 * U + .11 * cos(U * 11. - T * .4);
            return Mesh::PatchSample{Panel(U, T) - Face * Turn, N, Base.Shade(Shade)};
        });
        for (int I = -1; I <= 1; ++I)
        {
            const double U = I * .54;
            const V A = Panel(U * .34, .1), Bend = Panel(U * .92, .48) + Face * .14;
            const V End = Panel(U, .79);
            Fluting(M, A, Bend, End, Face, Hard ? 1.78 : 1.17, Hard ? .47 : .31,
                    Hard ? BlueSteel : Glove.Shade(.69), Hard ? Silver : Glove);
        }
        for (int I = -6; I < 6; ++I)
        {
            const V A = Panel(I / 6., .91), B = Panel((I + 1) / 6., .91);
            M.Stem(A, B, .48, .48, Hard ? BlueSteel : Lining, 6);
            if (I % 2)
                M.Stem(Panel(I / 6., .81), Panel((I + 1) / 6., .81), .19, .21,
                       Hard ? Silver : Rawhide, 5);
        }
    }
}
#endif

// Form a bias wrap on the actual bone axis. The rolled return sits under
// the neighbouring wrap, keeping the wrist covered during pronation.
void WrapBand(Mesh &M, V A, V B, double Location, double Radius, double Height, double Bias,
              double Rise, Finish Dye, Finish Seam)
{
    const V Center = FMath::Lerp(A, B, Location), Axis = (B - A).GetSafeNormal();
    const V Side = (Axis ^ Front).GetSafeNormal(), Out = Side ^ Axis;
    auto At = [&](double Angle, double T) {
        const double R = T * UE_DOUBLE_PI * 2.;
        const double Run = -Height * sin(R) + Bias * sin(Angle + .12) + Rise * cos(Angle + .4);
        const double Ripple = .39 * sin(3. * Angle + .7 * R) + .18 * cos(6. * Angle + 1.22);
        const double Groove = .27 * exp(-227. * (T - .59) * (T - .59));
        const double Width = Radius - 1.66 * cos(R) + Ripple - .096 * Run - Groove;
        return Center + Axis * Run + (Out * cos(Angle) + Side * sin(Angle)) * Width;
    };
    Drape(M, 40, 18, At, [&](double Angle, double T) {
        const double R = T * UE_DOUBLE_PI * 2.;
        const bool Hem = T > .64 && T < .78;
        const double Gather = .09 * sin(3. * Angle + .7 * R) + .071 * cos(7. * Angle + .63 * R);
        const double Lip = T > .59 && T < .64 ? .49 : Hem ? 1.13 : 1.;
        return (Hem ? Seam : Dye).Shade((.77 - .25 * cos(R) + Gather) * Lip);
    });
}

// Locks overlap in the direction the hair lies. Broad curved roots cast
// onto the leather and the pointed tips fall toward the elbow.
void WinterCuff(Mesh &M)
{
    constexpr int Locks = 17;
    for (int I = 0; I < Locks; ++I)
    {
        const double Phase = I * (2. * UE_DOUBLE_PI / Locks);
        const double Sweep = .081 * sin(7. * Phase) + .036;
        const double Length = 11.6 + 2.67 * cos(6. * Phase) + 1.1 * sin(4. * Phase);
        M.Patch(9, 11, [&](int J, int K) {
            const double U = J * .25 - 1., T = K * .1;
            const double A = Phase - U * (.023 + .216 * (1. - pow(T, 1.47))) +
                             Sweep * T + .083 * sin(T * UE_DOUBLE_PI);
            const double Ridge = (1. - U * U) * sin(T * UE_DOUBLE_PI);
            const double R = 16.34 + T * .87 + 1.21 * sin(T * UE_DOUBLE_PI) + .92 * Ridge;
            const V N(-cos(A), 0., sin(A)), Across(sin(A), 0., cos(A));
            const V P = Forward * (26.4 - Length * T) + N * R;
            const V Normal = (N - Across * U * .63 + Forward * (.39 - .68 * T)).GetSafeNormal();
            const double Fibre = .092 * cos(8.4 * U + T * 1.31 + I * 1.74);
            const double Gain = .49 + .31 * T + .27 * Ridge + .11 * sin(I * 2.41) - .14 * U + Fibre;
            return Mesh::PatchSample{P, Normal, Flax.Shade(Gain)};
        });
    }
}

void Arms(Traveler &Body, const Outfit &Gear)
{
    const Piece &Gloves = Gear.Gloves;
    const bool Hard = Gloves.Is(TEXT("Gauntlets")), Mitts = Gloves.Is(TEXT("Mitts"));
    const bool Wrap = Gloves.Is(TEXT("Handwraps"));
    const Finish Glove = Hard ? Steel : Wrap ? Flax : Mitts ? Hide : Leather;
    const Finish Lining = Hard ? BlueSteel : Wrap ? Rawhide : Hide;
    const Finish Edge = Binding(Gloves);

    // Without gloves the sculpted forearms show, which Meadow.cpp hides otherwise. Only the
    // straps on the sleeve are left to wear.
    const bool Covered = Gloves.Worn();
    // Local to GuardForearm, with its grip placed on the pole when fishing.
    V B = V::ZeroVector, F(-10.8, 32.7, 33.4);
    if (Covered)
    {
        Body.OffHand.Oval(B, V(12, 13, 13), Wool);
        Body.OffHand.Stem(B, F, 13, 8, Lining, 21);
        if (!Hard)
        {
            WrapBand(Body.OffHand, B, F, .19, 13.2, 5.62, 2.51, -.74, Glove, Hide);
            WrapBand(Body.OffHand, B, F, .47, 11.84, 5.84, -3.12, 1.02, Glove.Shade(.74), Rawhide);
            WrapBand(Body.OffHand, B, F, .72, 9.88, 4.37, 1.72, -.86, Lining, Glove);
        }
        Harness::Cuff(Body.OffHand, F, Gloves, Glove, Edge);
        if (Hard || Mitts)
        {
            const V Axis = F.GetSafeNormal(), N = (Front - Axis * (Front | Axis)).GetSafeNormal();
            const V Clip = F * .41 + N * 12.64;
            Repousse(Body.OffHand, Clip, 1.24, Hard ? BlueSteel : Leather, Hard ? Edge : Rawhide,
                     {{-5.1, -.22}, {-.84,5.9}, {3.66,6.71}, {5.2,1.4}, {1.1,-5.92}, {-3.6,-5.61}});
            Pin(Body.OffHand, Clip + Front * 1.21, Edge, 1.14);
        }
    }

    if (Covered)
        Body.Arm.Oval(-Up * 46, V(13.9, 13.9, 13.9), Gear.Armor.Worn() ? BlueSteel : Wool, 10);
    // The full rerebrace already binds the sleeve. A second strap at
    // this height would emerge through the moving lower lames.
    if (!Gear.Armor.Is(TEXT("Plate Mail")) && !Gear.Armor.Is(TEXT("Asprika")))
    {
        // Most of an upper arm lies behind its bone.
        const V Flesh = Forward * -3.2;
        WrapBand(Body.Arm, B + Flesh, Flesh - Up * 47, .46, 15.13, 7.98, -3.86, 1.11, Wool.Shade(1.16), Coat);
        WrapBand(Body.Arm, B + Flesh, Flesh - Up * 47, .57, 15.5, 3.53, 2.73, -1.31, Leather, Rawhide.Shade(.72));
        // The strap on the sleeve closes just above the elbow.
        const V Tab = Flesh + V(-15.98, -.76, -25.99);
        Repousse(Body.Arm, Tab, 1.73, Hard ? BlueSteel : Hide, Hard ? Edge : Rawhide.Shade(.65),
                 {{-5.6, 3.1}, {1.,4.17}, {6.,2.12}, {5.48,-2.91}, {-1.,-4.2}, {-6.,-2.1}});
        Pin(Body.Arm, Tab + Front * 1.72, Covered ? Edge : Bronze, 1.98);
    }
    if (!Covered)
        return;
    const V Hand(0, 48, 0);
    Mesh &Cuff = Body.Vambrace;
    Cuff.Stem(B, Hand, 13, 8, Lining, 20);
    if (Hard)
    {
        Repousse(Cuff, V(-16, 9, 0), 5, BlueSteel, Edge,
                 {{-17, 5}, {-10, 12}, {5, 9}, {17, 0}, {4, -9}, {-13, -11}});
        for (int S : {-1,1})
        {
            Fluting(Cuff, V(-19.13, -.62, 7.2 * S), V(-22.29, 7.4, 5.72 * S),
                    V(-18.73,22.13,.04), Front, 2.74, .96, Steel, Silver);
            Fluting(Cuff, V(-18.52,-3.9, 9.1 * S), V(-21.46,-2.1, 5.8 * S),
                    V(-20.43,1.33,-1.2 * S), Front, 1.81, .82, Bronze, Edge);
        }
        if (Ornate(Gloves))
        {
            Repousse(Cuff, V(-20.41, 6., 0.), .79, Midnight, Edge,
                     {{-5.,.0}, {0.,6.1}, {5.6,0.}, {0.,-6.1}});
            Jewel(Cuff, V(-21., 6, 0), 3.5, 4.5, Stone(Gloves), Edge);
        }
    }
    else if (Mitts)
    {
        Ferrule(Cuff, Forward * 3.1, Forward * 19.1, 16.2, 15.93, Leather);
        Ferrule(Cuff, Forward * 16.2, Forward * 27., 16.8, 16.71, Flax.Shade(.69));
        WinterCuff(Cuff);
        Ferrule(Cuff, Forward * 1.34, Forward * 5.36, 17., 16.63, Edge);
    }
    else if (Gloves.Is(TEXT("Gloves")))
    {
        Cuff.Loft({{Forward * 2., 17.,17.}, {Forward * 11., 15.27,15.12},
                   {Forward * 18., 13.89,13.68}, {Hand * .66, 11.,11.}}, Leather, 12, true);
        Ferrule(Cuff, Forward * 1.84, Forward * 5.84, 18., 17.76, Hide);
        Ferrule(Cuff, Forward * 22.96, Forward * 26.96, 14., 13.8, Rawhide);
        Repousse(Cuff, V(-14, 11, 0), 3, Leather, Hide, {{-10, -9}, {4, -7}, {12, 0}, {5, 7}, {-9, 10}});
        for (int S : {-1, 1})
            Fluting(Cuff, V(-16.,5.81,5.8 * S), V(-18.11,11.7,4.5 * S), V(-15.1,19.8,.46 * S),
                    Front, 1.94, .74, Leather, Rawhide);
        Pin(Cuff, V(-17.55, 7, 0), Edge, 2.4);
    }
    else
    {
        // Worn leather over a linen shirt cuff. Offset the second wrap
        // to expose the crossover where the brass keeper catches it.
        WrapBand(Cuff, B, Hand, .13, 13.66, 6.73, -3.72, .73, Wrap ? Flax : Hide, Wrap ? Rawhide : Leather);
        WrapBand(Cuff, B, Hand, .32, 12.89, 6.42, 4.5, -1.38, Wrap ? Flax.Shade(.76) : Glove, Wrap ? Flax : Rawhide);
        WrapBand(Cuff, B, Hand, .54, 11.33, 5.96, -3.71, -.83, Wrap ? Flax : Leather, Wrap ? Leather : Hide);
        if (Wrap)
            WrapBand(Cuff, B, Hand, .42, 13.21, 2.23, 7.06, -.9, Flax, Rawhide);
        else
        {
            Repousse(Cuff, V(-15., 14.36, .71), 2.41, Leather, Hide,
                     {{-11, 5}, {-1, 8}, {10, 4}, {11, -1}, {6, -6}, {-4, -8}, {-9, -4}});
            // Thread the two brass eyelets in a single loop. The short
            // return sits against the leather under the wrist-side eye.
            const V A(-16.31, 7.79, .58), Tip(-16.09, 21.07, .44);
            for (V Eye : {A, Tip})
                Ferrule(Cuff, Eye + Front * .03, Eye + Front * 1.18, 1.51, 1.22, Bronze);
            for (int I : {-1, 1})
            {
                const V Turn(-16.87, 13.86, .28 + I * 4.36);
                const V Bend = Turn + V(-.43, 0., 2.85 * I);
                Cuff.Patch(11, 13, [&](int K, int J) {
                    const double T = J / 12., Angle = K * UE_DOUBLE_PI / 5.;
                    const V L = FMath::Lerp(A + Front, Bend, T), R = FMath::Lerp(Bend, Tip + Front, T);
                    const V Axis = (R - L).GetSafeNormal();
                    const V Across = (Axis ^ Front).GetSafeNormal();
                    const V N = (Across ^ Axis) * cos(Angle) + Across * sin(Angle);
                    const V P = FMath::Lerp(L, R, T) + N * (.66 + .17 * sin(UE_DOUBLE_PI * T));
                    return Mesh::PatchSample{P, N, Rawhide.Shade(.93 + .14 * cos(Angle * 2. + T * 6.))};
                });
            }
            Cuff.Stem(Tip + Front, V(-16.41, 17.94, -2.81), .77, .47, Rawhide, 7);
        }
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
    Harness::Cuff(Cuff, Hand, Gloves, Glove, Edge);
}

// Tiny alternating rings lie on the same suspension points as the old
// cord. The light edge changes sides when the wearer turns.
void NecklaceChain(Mesh &Chest, V From, V To, int Count, Finish Metal)
{
    const V Delta = To - From, Axis = Delta.GetSafeNormal();
    const V Side = (Axis ^ Front).GetSafeNormal(), Normal = Axis ^ Side;
    const double Length = .5 * Delta.Length() / Count + .76;
    for (int Link = 0; Link < Count; ++Link)
    {
        const V Center = From + Delta * ((Link + .5) / Count);
        const V Across = (Side + Normal * (Link % 2 ? -.87 : .87)).GetSafeNormal();
        const V Out = Axis ^ Across;
        Chest.Patch(15, 7, [&](int I, int J) {
            const double A = I * UE_DOUBLE_PI / 7., B = J * UE_DOUBLE_PI / 3.;
            const V Rim = Axis * (Length * cos(A)) + Across * (1.31 * sin(A));
            const V U = (Axis * (1.31 * cos(A)) + Across * (Length * sin(A))).GetSafeNormal();
            const V N = U * cos(B) + Out * sin(B);
            const double Gain = .8 + .26 * cos(B) + .13 * sin(A * 2. + B);
            return Mesh::PatchSample{Center + Rim + N * .52, N, Metal.Shade(Gain)};
        });
    }
}

void CarvedTalisman(Mesh &Chest, V P, Finish Edge)
{
    const V Root = P + Up * 5., Bend = P + V(-2.,9.,-10.), Tip = P + V(-3.,-6.,-13.);
    Chest.Patch(25, 25, [&](int I, int J) {
        const double A = I * UE_DOUBLE_PI / 12., T = J / 24.;
        const V L = FMath::Lerp(Root, Bend, T), R = FMath::Lerp(Bend, Tip, T);
        const V Axis = (R - L).GetSafeNormal();
        const V Side = (Axis ^ Front).GetSafeNormal(), Out = Side ^ Axis;
        const V N = Out * cos(A) + Side * sin(A);
        const double Ridge = .61 * sin(5. * A + 1.12 * T) + .23 * cos(3. * A - 1.7 * T);
        const double Stain = .5 + .5 * cos(T * 25. + A * 2.);
        const double Width = (.16 + 5.38 * (1. - T)) * (1. + .067 * Ridge - .043 * Stain);
        const double Gain = .47 + .68 * T + .24 * Ridge - .11 * Stain;
        const bool Banding = J == 5 || J == 6 || J == 8;
        // The carving borrows the flax dye and keeps its original surface.
        const Finish Grain = Banding ? Edge.Shade(.86) : Flax.As(Grain::Linen).Shade(Gain);
        return Mesh::PatchSample{FMath::Lerp(L, R, T) + N * Width,
                                 (N + Axis * (.12 + .15 * T)).GetSafeNormal(), Grain};
    });
    Ferrule(Chest, P + Up * 3., P + Up * 7., 6., 4.7, Edge);
}

void Pendant(Mesh &Chest, const Piece &Amulet)
{
    const Finish Edge = Binding(Amulet);
    const V Clip(-24.58, 29.23, 184.36);
    const V P(-24.1, 34.2, 170), Bail = P + Up * 6;
    NecklaceChain(Chest, Clip + Front - Up * 3., Bail, 2, Edge);
    const V Knot(-14, 36.68, 178.44);
    NecklaceChain(Chest, V(0, 34, 183), Knot, 5, Edge);
    NecklaceChain(Chest, Knot, Bail, 4, Edge);
    const int32 First = Chest.FirstVertex();
    Ferrule(Chest, Bail, P + Up * 9., 2.1, 1.9, Edge);
    if (Amulet.Is(TEXT("Necklace")))
    {
        Repousse(Chest, P + Up * 3, 2.6, Midnight, Edge,
                 {{-11, 4}, {0, 3.47}, {10, 4}, {9, -1}, {0, -6}, {-9, -1}});
        for (int S : {-1, 1})
        {
            Fluting(Chest, P + V(-1.71, S * 9.8, 5.8), P + V(-3.1, S * 5.4, .2),
                    P + V(-2.3, 0., -3.), Front, 2.8, .86, Bronze, Edge);
            Jewel(Chest, P + V(-2.82, 7 * S, 4), 2.6, 3.3, Stone(Amulet), Edge);
        }
        Jewel(Chest, P + Front * 3 - Up, 3.6, 6, Stone(Amulet), Edge);
    }
    else if (Amulet.Is(TEXT("Pendant")))
    {
        Repousse(Chest, P, 3, Midnight, Edge, {{0, 9}, {6, 3}, {0, -12}, {-6, 3}});
        for (int S : {-1, 1})
            Fluting(Chest, P + V(-1.41, S * 4.6, 3.), P + V(-2.24, S * 3.86, -4.3),
                    P + V(-1.46, 0., -10.7), Front, 1.37, .61, BlueSteel, Edge);
        Jewel(Chest, P + Front * 3 + Up, 3.6, 6.5, Stone(Amulet), Edge);
    }
    else if (Amulet.Is(TEXT("Talisman")))
    {
        CarvedTalisman(Chest, P, Edge);
        Jewel(Chest, P + V(-5.7, 0, 4), 2.6, 3.6, Stone(Amulet), Edge);
    }
    else
    {
        Repousse(Chest, P, 4, BlueSteel, Edge,
                 {{0, 9}, {7.8, 4}, {7, -4}, {0, -10}, {-7, -4}, {-7.8, 4}});
        for (int S : {-1, 1})
        {
            const V Pointed = P + V(-2.31, .23 * S, -8.21);
            Fluting(Chest, P + V(-1.86, S * 5.76, 4.41), P + V(-3.81, S * 7.21, -1.84),
                    Pointed, Front, 1.52, .82, Midnight, Edge);
        }
        Jewel(Chest, P + Front * 4, 4.6, 6.4, Stone(Amulet), Edge);
    }
    // Let the setting lie along the chest instead of standing on edge.
    const FQuat Lay(Up, -.87);
    Chest.Reshape([&](V Point) { return P + Lay.RotateVector(Point - P); }, First);
}

void Collar(Mesh &Chest, const Outfit &Gear)
{
    // An underfold fills the small openings where the three wraps cross.
    Chest.Loft({{{0, 6, 181.2}, 30.4, 25.1},
                {{0, 6, 184.4}, 28.8, 23.},
                {{0, 6, 189.5}, 25.1, 19.1},
                {{0, 6, 193.8}, 16.4, 13.2},
                {{0, 6, 194.9}, 14.2, 11.8}}, Under.Woven(Grain::WashedLinen).Shade(.81), 17);
    Harness::Scarf(Chest, Wine.Woven(Grain::WashedLinen), Under.Woven(Grain::WashedLinen), Gear.Armor.Worn());
    const Piece &Amulet = Gear.Amulet;
    const V Clip(-24.58, 29.23, 184.36);
    const Finish Edge = Amulet.Worn() ? Binding(Amulet) : Bronze;
    Repousse(Chest, Clip, 2.37, Amulet.Worn() ? BlueSteel : Hide, Edge,
             {{-6, 3}, {1, 5}, {6, 3}, {5, -3}, {-1, -6}, {-6, -3}});
    Pin(Chest, Clip + Front * 2.42, Edge, 1.86);
    Pin(Chest, Clip + Front * 3.39, Amulet.Worn() ? Stone(Amulet) : Hide, .81);
    if (Amulet.Worn())
        Pendant(Chest, Amulet);
}
} // namespace

CapePattern::CapePattern(const Piece &Armor)
{
    Drop = !Armor.Worn() ? .46 : Armor.Is(TEXT("Asprika")) ? 1.03 : Masterwork(Armor) ? .97 :
           Armor.Is(TEXT("Leather Armor")) ? .63 : Ornate(Armor) ? .9 : .76;
    Fan = .32 + .68 * Drop;
    Silks = Armor.Worn() ? 2 : 1;
}

// Every point lies at its place on the pattern, so the grain of the wool
// stays with the threads. The cloth places the points and turns their faces.
void FlatMantle(Mesh &M, const Piece &Armor)
{
    const CapePattern Shape(Armor);
    const V Lit = V(-.2, .35, .2).GetSafeNormal();
    M.Patch(CapePattern::Columns, CapePattern::Rows, [&](int I, int J) {
        const double S = 1. - I / 28., T = CapePattern::Down(J);
        // Only the wash of age. The light finds the folds.
        const double Wash = .80 + .15 * T + .035 * sin(S * 9. + 3. * T);
        // A heavier cut across the whole panel, including its painted border.
        const float Rub = .31 * FMath::SmoothStep(.86, 1., T) + .19 * FMath::SmoothStep(.91, 1., FMath::Abs(S));
        const Finish Face = MantleDye(Armor, I, J, Wash).Woven(Grain::MilledWool, 1.12f, Rub);
        return Mesh::PatchSample{V(S * (30. + 34. * T), 0., -145. * Shape.Drop * T), Lit, Face};
    });
    for (int K = 0; K < Shape.Silks; ++K)
        M.Patch(CapePattern::SilkColumns, CapePattern::SilkRows, [&](int I, int J) {
            const double U = I / 8., T = J / 38.;
            const Finish Tail = SilkDye(Armor, K, I, .92 + .1 * sin(U * UE_DOUBLE_PI)).Woven(Grain::WashedLinen);
            return Mesh::PatchSample{V(90. + 10. * U, 0., -115. * T), Lit, Tail};
        });
}

#if !UE_BUILD_SHIPPING
// Dump local geometry only on the explicit studio path. The equipment
// view then needs one small, prelit texture and no live scene captures.
struct Miniature
{
    FBufferArchive Points, Indices;
    uint32 Count = 0;

    void Append(const Mesh &Part, V Offset = V::ZeroVector, bool Folded = false)
    {
        const auto Write = [&](int I, const V &N) {
            const V P = Part.Points[I] + Offset;
            const FColor &C = Part.Colors[I];
            const FVector2D &Finish = Part.Surface[I];
            float Values[] = {float(P.X), float(P.Y), float(P.Z), float(N.X), float(N.Y), float(N.Z),
                              C.R / 255.f, C.G / 255.f, C.B / 255.f, float(Finish.X), float(Finish.Y),
                              float(Part.Emission[I].X)};
            Points.Serialize(Values, sizeof(Values));
        };
        const uint32 Base = Count;
        for (int I = 0; I < Part.Points.Num(); ++I)
            Write(I, Part.Normals[I]);
        Count += Part.Points.Num();
        for (int I = 0; I < Part.Indices.Num(); I += 3)
        {
            const int32 A = Part.Indices[I], B = Part.Indices[I + 1], C = Part.Indices[I + 2];
            // A knuckle or rolled hem can turn through more than a right angle.
            // Split the shading at those creases in the frozen inventory pose.
            if (Folded)
            {
                const V Face = ((Part.Points[C] - Part.Points[A]) ^ (Part.Points[B] - Part.Points[A])).GetSafeNormal(1.e-20);
                if ((Face | (Part.Normals[A] + Part.Normals[B] + Part.Normals[C])) < .15)
                {
                    for (int32 Corner : {A, B, C})
                    {
                        Write(Corner, Face);
                        Indices << Count;
                        ++Count;
                    }
                    continue;
                }
            }
            for (int32 Corner : {A, B, C})
            {
                uint32 Ref = Base + Corner;
                Indices << Ref;
            }
        }
    }

    bool Save(const FString &File)
    {
        uint32 IndicesCount = Indices.Num() / sizeof(uint32);
        if (!Count || !IndicesCount || IndicesCount % 3)
            return false;
        FBufferArchive Data;
        Data << Count << IndicesCount;
        Data.Append(Points);
        Data.Append(Indices);
        return FFileHelper::SaveArrayToFile(Data, *File);
    }
};

bool Armory::Export()
{
    const FString Path = FPaths::ProjectSavedDir() / TEXT("Armory");
    if (!IFileManager::Get().MakeDirectory(*Path, true))
        return false;
    int Saved = 0;
    for (int Slot = 0; Slot < int(UE_ARRAY_COUNT(Models)); ++Slot)
        for (int I = 0; I < Grid && Models[Slot][I]; ++I)
        {
            Outfit Set;
            Piece *Slots[] = {&Set.Weapon, &Set.Armor, &Set.Helmet, &Set.Gloves,
                              &Set.Boots, &Set.Amulet, &Set.Ring};
            static_assert(UE_ARRAY_COUNT(Slots) == UE_ARRAY_COUNT(Models));
            Piece &Item = *Slots[Slot];
            Item.Model = Models[Slot][I];
            Item.Rarity = Item.Is(TEXT("Sleipnir")) || Item.Is(TEXT("Asprika")) || Item.Is(TEXT("Megingjord"))
                              ? TEXT("God") : TEXT("Rare");
            Miniature Model;
            Mesh Part, Shin;
            switch (Slot)
            {
            case 0: Blade(Part, Item); break;
            case 1: Mantlet(Part, Item); break;
            case 2: Head(Part, Item); break;
            case 3:
            {
                const Traveler Clothes(Set);
                Model.Append(Clothes.Vambrace);
                Handwear Hand(Set, true);
                Hand.Pose(4.15, 1., {});
                Hand.Bend(V::RightVector);
                Model.Append(Hand.Still(), V(0, 48, 0), true);
                break;
            }
            case 4:
                Leg(Part, Shin, 1, Item);
                Model.Append(Shin);
                break;
            case 5: Pendant(Part, Item); break;
            case 6: Signet(Part, Item); break;
            }
            Model.Append(Part);
            const FString File = Path / FString::Printf(TEXT("%d-%d.bin"), Slot, I);
            if (!Model.Save(File))
            {
                UE_LOG(LogTemp, Error, TEXT("Could not save equipment study for %s"), *Item.Model);
                return false;
            }
            ++Saved;
        }
    UE_LOG(LogTemp, Display, TEXT("Quest armory exported %d miniature studies"), Saved);
    return true;
}

// Keep the film's study independent of the active roster. This is the same
// Asprika outfit as the remaster fittings, exported in rig-local coordinates.
bool Armory::ExportDepartureParts()
{
    const FString Path = FPaths::ProjectSavedDir() / TEXT("DepartureParts");
    if (!IFileManager::Get().MakeDirectory(*Path, true))
        return false;
    Outfit Set;
    Set.Weapon = {TEXT("Greatsword"), TEXT("Legendary")};
    Set.Armor = {TEXT("Asprika"), TEXT("God")};
    Set.Helmet = {TEXT("Helm"), TEXT("Legendary")};
    Set.Gloves = {TEXT("Gauntlets"), TEXT("Legendary")};
    Set.Boots = {TEXT("Sleipnir"), TEXT("God")};
    Set.Amulet = {TEXT("Amulet"), TEXT("Legendary")};
    Set.Ring = {TEXT("Megingjord"), TEXT("God")};
    const Traveler Study(Set, true);
    Mesh Still;
    Mantle(Still, Set.Armor);
    // The film was cut with these closed fists and builds on their points.
    Mesh Fists[2];
    for (bool Right : {false, true})
        Fist(Fists[Right], Right, true, false, Steel, BlueSteel);
    Signet(Fists[1], Set.Ring);
    const auto Save = [&](const TCHAR *Name, const Mesh &Part) {
        Miniature Model;
        Model.Append(Part);
        return Model.Save(Path / Name);
    };
    return Save(TEXT("Legs.bin"), Study.Legs) &&
           Save(TEXT("Chest.bin"), Study.Chest) &&
           Save(TEXT("Arm.bin"), Study.Arm) &&
           Save(TEXT("Shoulder.bin"), Study.Shoulder) &&
           Save(TEXT("Vambrace.bin"), Study.Vambrace) &&
           Save(TEXT("RightGlove.bin"), Fists[1]) &&
           Save(TEXT("LeftGlove.bin"), Fists[0]) &&
           Save(TEXT("Weapon.bin"), Study.Weapon) &&
           Save(TEXT("Cape.bin"), Still) &&
           Save(TEXT("OffHand.bin"), Study.OffHand) &&
           Save(TEXT("Headgear.bin"), Study.Headgear) &&
           Save(TEXT("RearBoot.bin"), Study.RearBoot) &&
           Save(TEXT("LeadBoot.bin"), Study.LeadBoot) &&
           Save(TEXT("RearShin.bin"), Study.RearShin) &&
           Save(TEXT("LeadShin.bin"), Study.LeadShin);
}
#endif

namespace Bench
{
void Signet(Mesh &M, const Piece &Ring) { Meadow::Signet(M, Ring); }
Finish Binding(const Piece &Part) { return Meadow::Binding(Part); }
Finish Stone(const Piece &Part) { return Meadow::Stone(Part); }
void Jewel(Mesh &M, V P, double W, double H, Finish Gem, Finish Rim) { Meadow::Jewel(M, P, W, H, Gem, Rim); }
} // namespace Bench

void Traveler::FitWeapon(const Piece &Item, double Palm)
{
    Blade(Weapon, Item, Palm);
}

Traveler::Traveler(const Outfit &Gear, bool Filmed)
{
    Leg(RearBoot, RearShin, -1, Gear.Boots);
    Leg(LeadBoot, LeadShin, 1, Gear.Boots);
    const bool Fitted = !Filmed && Gear.Body == Figure::Aspen && !Gear.Armor.Worn();
    if (Fitted)
        Skirt = MakeShared<Tunic>(Gear.Ring.Is(TEXT("Megingjord")));
    Tassets(Legs, Gear.Armor, Skirt.Get());
    // The top of Rowan's riding coat tucks inside the belt. Keep
    // the buckle and pouch with the hips even on a deep forward bend.
    const bool BeltOnHips = Gear.Body == Figure::Rowan && !Filmed;
    if (BeltOnHips)
        Legs.Reshape([](V P) {
            const double Tuck = FMath::SmoothStep(112., 125., P.Z)
                              * (1. - FMath::SmoothStep(28., 41., FMath::Abs(P.X)));
            // Ease the back over the shirt as the pelvis turns under it.
            // Lose the extra cloth inside the belt and before the hip plates.
            const double Back = FMath::SmoothStep(100., 116., P.Z) * (1. - FMath::SmoothStep(128., 133., P.Z))
                              * FMath::SmoothStep(0., 16., -P.Y) * (1. - FMath::SmoothStep(25., 36., FMath::Abs(P.X)));
            return V(P.X * (1. - .057 * Tuck + .12 * Back), P.Y * (1. - .071 * Tuck + .13 * Back), P.Z);
        });
    const int32 BeltStart = Legs.FirstVertex();
    const int32 BeltFitting = Jerkin(Chest, BeltOnHips ? Legs : Chest, Gear.Armor, Gear.Ring, Fitted,
                                     !Filmed && Gear.Body == Figure::Aspen);
    const int32 EndFitting = Chest.FirstVertex();
    Mantlet(Shoulder, Gear.Armor);
    Arms(*this, Gear);
    if (!Gear.Helmet.Worn() && Gear.HoodDown)
        Cowl(Chest);
    else
        Head(Headgear, Gear.Helmet);
    Collar(Chest, Gear);
    FlatMantle(Cape, Gear.Armor);
    if (Filmed)
        Blade(Weapon, Gear.Weapon);
    Fit(Gear, Filmed);
    // Make room for the tucked shirt above the iliac crest. Keep the
    // same course around the hip for the studs, stitching and clasp.
    if (BeltOnHips)
        Legs.Reshape([](V P) {
            const double Top = FMath::SmoothStep(131., 145., P.Z);
            const double Rise = FMath::SmoothStep(128., 144., P.Z);
            return V(P.X * (1.062 + .075 * Top) * (1. + .06 * Rise),
                     (P.Y * (1.061 + .080 * Top) + .23) * (1. + .122 * Rise), P.Z);
        }, BeltStart);
    if (Skirt && !Skirt->HasClasp())
    {
        // The belt turns with the ribs while the coat hangs from the hips.
        // Hang the whole pouch from the fitted belt so the coat can slip
        // behind its flap on a downswing. Keep the clasp and studs rigid.
        const V Loop(-9.3, -17.2, 143.5), Mount(-11.75, -16., 146.75);
        const FQuat Tilt(V(.8, -.6, 0), FMath::DegreesToRadians(-34.));
        Chest.Reshape([&](V P) {
            V Q = Mount + Tilt.RotateVector(P - Loop);
            // Turn the top of the flap under the cape, above the clasp.
            const double Turn = FMath::SmoothStep(153.25, 155.5, Q.Z);
            Q.Y += .95 * Turn;
            Q.Z -= .5 * Turn;
            return Q;
        }, BeltFitting, EndFitting);
    }
    if (!Filmed)
        for (Mesh *Part : {&Legs, &Chest, &Shoulder, &Headgear, &RearShin, &LeadShin})
            Part->FitWeave();
    if (Skirt)
        Skirt->HangBelt(Chest.VerticesSince(BeltFitting).Left(EndFitting - BeltFitting));
}
} // namespace Meadow

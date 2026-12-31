#pragma once

#include "QuestTerrainArt.h"

// The parts that every building of the Haven is made of. A part is laid on a
// surface that maps (across, up, out) in centimeters to a point: a flat wall, a
// round tower, a roof. Across runs to the right for somebody who faces it.
namespace Hearth
{
using Meadow::Finish;
using Meadow::Grain;
using Meadow::Mesh;
using Meadow::V;
namespace Terra = Meadow::Terra;
inline constexpr double Turn = UE_DOUBLE_TWO_PI;
inline const V Z(0, 0, 1), East(0, 1, 0), South(-1, 0, 0);

// The same builders dress the signed-off discovery sequence and the playable map.
struct Palette
{
    bool Village = false;
    Finish Surface(Finish Dye, Grain Kind) const
    {
        return Village ? Dye.As(Kind) : Dye;
    }
};

namespace Hue
{
inline const Finish Plaster(Grain::Stone, 0xe0c69a), Stone(Grain::Stone, 0x978c80), Bluestone(Grain::Stone, 0x747a88), Basalt(Grain::Stone, 0x3d3c52),
    Grout(Grain::Stone, 0x3c3638), Oak(Grain::Wood, 0x6a4128), Timber(Grain::Wood, 0x8c5a34), Pale(Grain::Wood, 0xb98a54), Straw(0xd9ac56, .95),
    Gold(Grain::Gold, 0xd99a3c), Copper(Grain::Bronze, 0x9a5636), Iron(Grain::Iron, 0x343646), Steel(Grain::Steel, 0x8496a6),
    Crimson(Grain::Linen, 0xa8382f), Azure(Grain::Linen, 0x3f6d8e), Teal(Grain::Linen, 0x3b8172), Violet(Grain::Linen, 0x62488c), Cream(Grain::Linen, 0xf0deb4),
    Leafage(0x5d8a3a, .92, 0, .06), Pinewood(0x1d5044, .92), Soil(Grain::Soil, 0x4a3427, .96), Rope(Grain::Cord, 0xb79660);
} // namespace Hue

// Repeatable chance from 0 to 1, and an even spread around zero.
inline double Chance(double Key)
{
    const double S = sin(Key * 12.9898 + 4.1414) * 43758.5453;
    return S - FMath::FloorToDouble(S);
}
inline double Vary(double Key, double Reach)
{
    return (Chance(Key) * 2. - 1.) * Reach;
}
// Slow, painted change over a surface, from about -1 to 1.
inline double Mottle(const V &P)
{
    return .5 * sin(.21 * P.X + .17 * P.Y + .31 * P.Z) + .32 * cos(.13 * P.Y - .27 * P.Z + .1 * P.X) +
           .22 * sin(.53 * P.Y + .47 * P.X - .4 * P.Z);
}
Finish Tint(Finish Dye, double Key, double Reach = .16);

// One flat side with its own directions.
struct Side
{
    V O, Out, Over, Rise;
    Side() : Side(V::ZeroVector)
    {
    }
    explicit Side(V At, V Away = South, V Lift = Z) : O(At), Out(Away), Over(Away ^ Lift), Rise(Lift)
    {
    }
    V operator()(double U, double W, double D = 0.) const
    {
        return O + Over * U + Rise * W + Out * D;
    }
    Side At(double U, double W, double D = 0.) const
    {
        Side Next = *this;
        Next.O = (*this)(U, W, D);
        return Next;
    }
    // Quarter turns give the other walls. Any angle opens a door.
    Side Spin(double Degrees) const
    {
        Side Next = *this;
        const double A = FMath::DegreesToRadians(Degrees);
        Next.Out = Out * cos(A) + Over * sin(A);
        Next.Over = Next.Out ^ Rise;
        return Next;
    }
    // Turned within its own plane, for signs and crossed blades.
    Side Roll(double Degrees) const
    {
        Side Next = *this;
        const double A = FMath::DegreesToRadians(Degrees);
        Next.Rise = Rise * cos(A) + Over * sin(A);
        Next.Over = Out ^ Next.Rise;
        return Next;
    }
    // Leaned back, for a book on a stand or a target.
    Side Lean(double Degrees) const
    {
        Side Next = *this;
        const double A = FMath::DegreesToRadians(Degrees);
        Next.Rise = Rise * cos(A) - Out * sin(A);
        Next.Out = Out * cos(A) + Rise * sin(A);
        return Next;
    }
};

// A round wall that may lean in, bulge out, or end in a point.
struct Drum
{
    Side F;
    double Foot, Head, Tall, Bulge = 0.;
    double Radius(double W) const
    {
        const double T = W / Tall;
        return FMath::Lerp(Foot, Head, T) + Bulge * sin(UE_DOUBLE_PI * FMath::Clamp(T, 0., 1.));
    }
    // Across is measured along the wall at half its height.
    double Mean() const
    {
        return Radius(Tall * .5);
    }
    V operator()(double U, double W, double D = 0.) const
    {
        const double A = U / Mean();
        return F.O + (F.Out * cos(A) + F.Over * sin(A)) * (Radius(W) + D) + F.Rise * W;
    }
    Side At(double U, double W, double D = 0.) const
    {
        const double A = U / Mean();
        return Side((*this)(U, W, D), F.Out * cos(A) + F.Over * sin(A), F.Rise);
    }
};

// Stones around the edge of an arch. Across runs along the arch.
struct Bow
{
    Side F;
    double Radius;
    V operator()(double U, double W, double D = 0.) const
    {
        const double A = U / Radius;
        return F((Radius + W) * sin(A), (Radius + W) * cos(A), D);
    }
};

// Paving seen from above. Up runs toward the middle.
struct Ground
{
    V O;
    double Radius;
    V operator()(double U, double W, double D = 0.) const
    {
        const double A = U / Radius;
        return O + (South * cos(A) + East * sin(A)) * (Radius - W) + Z * D;
    }
};

// One slope of a gable roof. The eaves flare, the ridge sags in the middle.
struct Slope
{
    Side F; // The middle of the ridge line at the height of the walls.
    double Half, Span, Tall, Sag, Flare;
    int Hand;
    V Line(double U, double T) const
    {
        const double End = FMath::Square(U / Half);
        const double Lift = Tall * (T - Flare * sin(UE_DOUBLE_PI * T)) + Sag * End * T + .35 * Sag * End * (1. - T);
        return F.O - F.Out * (U * Hand * (1. + .04 * T)) + F.Over * (Hand * Span * (1. - T)) + F.Rise * Lift;
    }
    V operator()(double U, double T, double D = 0.) const
    {
        const V Along = Line(U + .5, T) - Line(U - .5, T), Climb = Line(U, T + .02) - Line(U, T - .02);
        return Line(U, T) - (Along ^ Climb).GetSafeNormal() * D;
    }
};

// A pointed round roof. The tip may lean, like an old hat.
struct Cone
{
    Side F;
    double Radius, Tall, Flare;
    V Bend = V::ZeroVector;
    double Reach(double T) const
    {
        return FMath::Max(.6, Radius * (1. - T - Flare * sin(UE_DOUBLE_PI * T)));
    }
    V Line(double A, double T) const
    {
        return F.O + (F.Out * cos(A) + F.Over * sin(A)) * Reach(T) + F.Rise * (Tall * T) + Bend * (T * T);
    }
    V operator()(double A, double T, double D = 0.) const
    {
        const V Around = F.Over * cos(A) - F.Out * sin(A), Climb = Line(A, T + .01) - Line(A, T - .01);
        return Line(A, T) - (Around ^ Climb).GetSafeNormal() * D;
    }
};

struct Gap
{
    double West, Right, Low, High;
};
using Gaps = TArray<Gap>;

// A grid over a surface, facing away from it.
template <typename Map, typename Paint>
void Skin(Mesh &M, const Map &At, double West, double Right, double Low, double High, int Across, int Tall, Paint Dye, double Lift = 0.)
{
    const double DU = (Right - West) / Across, DW = (High - Low) / Tall;
    M.Patch(Across + 1, Tall + 1, [&](int I, int J) -> Mesh::PatchSample {
        const double U = Right - DU * I, W = Low + DW * J;
        const V P = At(U, W, Lift);
        const V N = ((At(U, W + DW * .1, Lift) - At(U, W - DW * .1, Lift)) ^ (At(U + DU * .1, W, Lift) - At(U - DU * .1, W, Lift))).GetSafeNormal();
        return {P, N, Dye(P, U, W)};
    });
}

// The base part: a cut stone, board, brick or plate with soft edges. The
// joint around it is dark and its upper edge catches the light.
template <typename Map>
void Block(Mesh &M, const Map &At, double West, double Right, double Low, double High, double Thick, Finish Dye, double Key,
           double Cut = .24, double Lift = 0.)
{
    const double CU = (West + Right) * .5, CW = (Low + High) * .5, A = (Right - West) * .5, B = (High - Low) * .5;
    if (A < .15 || B < .01)
        return;
    const V Mid = At(CU, CW, Lift);
    const V R = (At(CU + A * .5, CW, Lift) - At(CU - A * .5, CW, Lift)) / A, T = (At(CU, CW + B * .5, Lift) - At(CU, CW - B * .5, Lift)) / B;
    const V N = (T ^ R).GetSafeNormal(), X = R.GetSafeNormal(), Y = T.GetSafeNormal();
    const double RealA = A * R.Size(), RealB = B * T.Size(), Least = FMath::Min(RealA, RealB);
    // The corners in turn: along the top, down the right, back and up.
    const int32 FirstBoard = M.FirstVertex();
    constexpr double SX[] = {-1, 1, 1, 1, 1, -1, -1, -1}, SY[] = {1, 1, 1, -1, -1, -1, -1, 1};
    constexpr bool Along[] = {true, true, false, false, true, true, false, false};
    M.Patch(9, 3, [&](int I, int J) -> Mesh::PatchSample {
        const int K = I % 8, Corner = ((K + 1) / 2) % 4;
        const double C = Cut * Least * (.7 + .8 * Chance(Key + Corner * 1.7));
        const double QX = SX[K] * (1. - (Along[K] ? C / RealA : 0.)), QY = SY[K] * (1. - (Along[K] ? 0. : C / RealB));
        if (J == 2)
            return {Mid + N * Thick, N, Dye};
        const double Inset = J ? 1. - FMath::Min(.34, .55 * FMath::Min(Thick, Least) / Least) : 1.;
        const V Edge = (X * (QX * RealB) + Y * (QY * RealA)).GetSafeNormal();
        const V P = At(CU + QX * A * (J ? 1. - (1. - Inset) * Least / RealA : 1.), CW + QY * B * (J ? 1. - (1. - Inset) * Least / RealB : 1.),
                       Lift + (J ? Thick * (.88 + Vary(Key + Corner, .1)) : -.05));
        const double Sun = .72 * Edge.Z + .2 * Edge.Y;
        return {P, (N * (J ? 1. : .42) + Edge * (J ? .42 : 1.)).GetSafeNormal(), Dye.Shade(J ? 1.03 + .24 * Sun : .4 + .1 * Sun)};
    });
    if (Dye.Kind == Grain::Wood)
        M.AlongTimber(FirstBoard, RealA > RealB ? X : Y);
}

// Rough courses of stone between two heights. Nothing is laid in the gaps.
template <typename Map>
void Masonry(Mesh &M, const Map &At, double West, double Right, double Low, double High, double Course, double Long, double Thick, Finish Dye,
             double Key, const Gaps &Openings = {}, double Joint = .24)
{
    const int Rows = FMath::Max(1, FMath::RoundToInt((High - Low) / Course));
    Skin(M, At, West, Right, Low, High, FMath::Max(1, FMath::CeilToInt((Right - West) / 9.)), 2,
         [&](V, double, double) { return Hue::Grout; }, -.15);
    double Foot = Low;
    for (int J = 0; J < Rows; ++J)
    {
        const double Head = J == Rows - 1 ? High : Low + (High - Low) * (J + 1. + Vary(Key + J * 3.1, .2)) / Rows;
        TArray<TPair<double, double>> Runs{{West, Right}};
        for (const Gap &Hole : Openings)
            if (FMath::Min(Head, Hole.High) - FMath::Max(Foot, Hole.Low) > .3 * (Head - Foot))
            {
                TArray<TPair<double, double>> Next;
                for (const auto &Run : Runs)
                {
                    if (Hole.West > Run.Key)
                        Next.Emplace(Run.Key, FMath::Min(Run.Value, Hole.West));
                    if (Hole.Right < Run.Value)
                        Next.Emplace(FMath::Max(Run.Key, Hole.Right), Run.Value);
                }
                Runs = MoveTemp(Next);
            }
        for (const auto &Run : Runs)
        {
            double U = Run.Key;
            for (int I = 0; U < Run.Value - .3 && I < 200; ++I)
            {
                const double Mark = Key + J * 17.3 + I * 1.31 + Run.Key * .07;
                double Wide = Long * (I || J % 2 ? .66 + .72 * Chance(Mark) : .45);
                if (Run.Value - U - Wide < Long * .42)
                    Wide = Run.Value - U;
                Block(M, At, U + Joint, U + Wide - Joint, Foot + Joint, Head - Joint, Thick * (.6 + .7 * Chance(Mark + .5)), Tint(Dye, Mark, .22), Mark, .3);
                U += Wide;
            }
        }
        Foot = Head;
    }
}

// Boards side by side, standing or lying.
template <typename Map>
void Boards(Mesh &M, const Map &At, double West, double Right, double Low, double High, int Total, bool Standing, double Thick, Finish Dye, double Key,
            double Lift = 0.)
{
    for (int I = 0; I < Total; ++I)
    {
        const double A = I / double(Total), B = (I + 1.) / Total, Mark = Key + I * 2.17, Slack = .16;
        const Finish Wood = Tint(Dye.As(Grain::Wood), Mark, .2);
        if (Standing)
            Block(M, At, FMath::Lerp(West, Right, A) + Slack, FMath::Lerp(West, Right, B) - Slack, Low + FMath::Max(0., Vary(Mark, .5)),
                  High + Vary(Mark + 1., .4), Thick * (.8 + .4 * Chance(Mark)), Wood, Mark, .16, Lift);
        else
            Block(M, At, West + Vary(Mark, .5), Right + Vary(Mark + 1., .5), FMath::Lerp(Low, High, A) + Slack, FMath::Lerp(Low, High, B) - Slack,
                  Thick * (.8 + .4 * Chance(Mark)), Wood, Mark, .16, Lift);
    }
}

// Overlapping courses on a roof. Reach gives the two ends of a course, Wide the
// width of one tile there. Heights run from 0 at the eaves to 1 at the top.
struct Tiling
{
    int Rows = 7;
    double Thick = 1.5, Scallop = .4, Loose = .22, Moss = 0.;
};
template <typename Map, typename Ends, typename Size>
void Tiles(Mesh &M, const Map &At, Ends Reach, Size Wide, Tiling How, Finish Dye, double Key)
{
    // Preserve the village's thatch all the way to the outer courses.
    const Finish Cover = M.FinishCuts && Dye.Kind == Grain::Bark ? Dye : Dye.As(Grain::Stone);
    for (int J = 0; J < How.Rows; ++J)
    {
        const double Step = 1. / How.Rows, Low = J * Step;
        const TPair<double, double> Run = Reach(Low + Step * .5);
        const double Each = Wide(Low + Step * .3);
        const int Total = FMath::Max(3, FMath::RoundToInt((Run.Value - Run.Key) / Each));
        const double Pitch = (Run.Value - Run.Key) / Total;
        for (int I = (J % 2 ? -1 : 0); I < Total; ++I)
        {
            const double Shift = J % 2 ? .5 : 0., Mark = Key + J * 23.7 + I * 1.93;
            const double A = FMath::Max(Run.Key, Run.Key + (I + Shift) * Pitch + .04 * Pitch), B = FMath::Min(Run.Value, Run.Key + (I + 1. + Shift) * Pitch - .04 * Pitch);
            if (B - A < Pitch * .2)
                continue;
            const double Slip = Vary(Mark, .14 * Step), High = FMath::Min(1., Low + Step * 1.32);
            const double Tilt = Vary(Mark + .4, How.Loose), Raise = How.Thick * (.85 + .5 * Chance(Mark + .2));
            Finish Slate = Tint(Cover, Mark, .24).Shade(.88 + .2 * Low);
            if (Chance(Mark + 7.) < How.Moss * (1.2 - Low))
                Slate = Terra::Blend(Slate, Hue::Leafage, .55);
            const V N = (At(B, Low + Step * .5, 0.) - At(A, Low + Step * .5, 0.)).GetSafeNormal();
            M.Patch(6, 3, [&](int C, int R) -> Mesh::PatchSample {
                const double S = 1. - C / 5., U = FMath::Lerp(A, B, S), Edge = FMath::Pow(FMath::Abs(2. * S - 1.), 2.6);
                const double Foot = Low + Slip + (How.Scallop * Edge + Tilt * (S - .5)) * Step;
                const double T = R == 2 ? High : Foot;
                const V Face = (At(U, T + .01, 1.) - At(U, T + .01, 0.)).GetSafeNormal();
                const V Down = (At(U, T, 0.) - At(U, T + .02, 0.)).GetSafeNormal();
                const V P = At(U, T, R == 0 ? 0. : R == 1 ? Raise * (1. - .18 * Edge) : .25);
                const V Bent = R == 0 ? (Down + Face * .1) : (Face + Down * (R == 1 ? .38 : 0.) + N * ((S - .5) * .34));
                return {P, Bent.GetSafeNormal(), Slate.Shade(R == 0 ? .3 : R == 1 ? 1.22 : .6)};
            });
        }
    }
}

// Squared wood along a curve. It is a little uneven, as hewn by hand.
using Course = TFunctionRef<V(double)>;
void Beam(Mesh &M, Course Path, int Steps, V Across, double A, double B, Finish Dye, double Key, bool Ends = true);
void Timber(Mesh &M, V From, V To, V Across, double A, double B, Finish Dye, double Key = 0., double Bend = 0.);
// A round pole, thinner at one end, with a pale cut.
void Pole(Mesh &M, V From, V To, double Foot, double Head, Finish Dye, int Sides = 9);
void Line(Mesh &M, V From, V To, double Sag, double Thick, Finish Dye, int Steps = 7);

// A shape turned on a lathe: radius, height and colour of each ring.
struct Ring
{
    double R, H;
    Finish Dye;
};
void Lathe(Mesh &M, V Foot, V Axis, std::initializer_list<Ring> Rings, int Sides = 14, double Stripe = 0.);
// A free block with worn edges.
void Chunk(Mesh &M, const Side &F, double A, double B, double C, Finish Dye, double Key = 0., double Edge = .16);

void Barrel(Mesh &M, V P, double Size, double Key = 0.);
void Crate(Mesh &M, V P, double Size, double Heading, double Key = 0.);
void Sack(Mesh &M, V P, double Size, Finish Dye);
void Logs(Mesh &M, V P, V Along, double Long, int Wide, double Thick);
void Tuft(Mesh &M, V P, double Size, Finish Dye, double Key);
void Bush(Mesh &M, V P, V Size, Finish Dye, Finish Bloom, int Flowers, double Key);
void Lantern(Mesh &M, V Hook, double Size, Finish Glass);
void LampPost(Mesh &M, V Foot, V Arm, double Tall, Palette Colors = {});
void Shield(Mesh &M, const Side &F, double Size, Finish Dye, Finish Sign);
void Sword(Mesh &M, V Hilt, V Point, V Flat, double Size, Finish Blade);
void Spear(Mesh &M, V Foot, V Tip, double Thick);
void Flag(Mesh &M, V Foot, double Tall, Finish Dye, double Size, bool Hemmed);
enum class Crest : uint8 { None, Flame, Sword, Star, Moon, Crown };
void Drape(Mesh &M, const Side &F, double Wide, double Tall, Finish Dye, Crest Sign);
void Emblem(Mesh &M, const Side &F, double Size, Crest Sign, Finish Dye);
void Rune(Mesh &M, const Side &F, double Size, int Kind, Finish Dye);
void Finial(Mesh &M, V P, double Size, Finish Dye);
void Crystal(Mesh &M, V P, V Axis, double Tall, double Wide, Finish Dye);

struct Pane
{
    double Wide = 10., Tall = 15.;
    bool Arch = false, Stone = false, Shutters = false, Flowers = false;
    int Across = 2, Up = 3;
    Finish Trim = Hue::Oak, Shutter = Hue::Azure;
    bool Stained = false;
};
// A window stands proud of the wall. F is the middle of its sill.
void Window(Mesh &M, const Side &F, Pane How, double Key, Palette Colors = {});
void Rose(Mesh &M, const Side &F, double Radius, Finish Trim, double Key, Palette Colors = {});
// An arched door of iron-bound boards inside a stone surround.
void Door(Mesh &M, const Side &F, double Wide, double Tall, Finish Wood, Finish Stone, Finish Trim, double Key, bool Double = false);
void Stairs(Mesh &M, const Side &F, double Wide, int Steps, double Rise, double Tread, Finish Stone, double Key);
void Chimney(Mesh &M, V Foot, double Half, double Low, double High, Finish Stone, double Key, bool Lit = true, Palette Colors = {});

struct Cottage
{
    double Deep = 24., Wide = 26., Wall = 34., Rise = 34., Plinth = 11.;
    double Eave = 7., Porch = 7., Sag = 3.5, Flare = .12;
    Finish Roof = Hue::Azure, Wash = Hue::Plaster, Frame = Hue::Oak, Rock = Hue::Stone, Trim = Hue::Timber;
    bool Stone = false, Thatch = false, Braces = true;
    double Key = 0.;
    Gaps Front, Sides; // Openings in the masonry. Sides holds for both.
};
struct House
{
    Side Face, Right, Left, Back; // The four walls, each with its middle at the foot.
    double RoofTall;
    V Ridge(double Along) const; // From the back, -1, to the front, 1.
    Slope Near, Far;
};
// The gable looks along F.
House Build(Mesh &M, const Side &F, const Cottage &How);

struct Turret
{
    double Foot = 14., Head = 13., Wall = 50., Bulge = 0., Rise = 30., Eave = 5., Flare = .11;
    double Masonry = 1.; // How much of the wall is stone. Timber and plaster above it.
    Finish Rock = Hue::Stone, Roof = Hue::Azure, Wash = Hue::Plaster, Frame = Hue::Oak, Trim = Hue::Gold;
    V Bend = V::ZeroVector;
    int Rows = 7;
    double Key = 0.;
    Gaps Openings;
};
Drum Raise(Mesh &M, const Side &F, const Turret &How);

// A canvas pavilion with a scalloped skirt, poles and stays.
void Pavilion(Mesh &M, V P, double Radius, double Wall, double Rise, Finish Dye, Finish Other, int Bays, double Open, Palette Colors = {});
} // namespace Hearth

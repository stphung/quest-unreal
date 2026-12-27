#include "QuestTerrainArt.h"

namespace Meadow::Terra
{
namespace
{
const V Up(0., 0., 1.);
}

void Outcrop(Mesh &M, V P, V Size, Finish Stone, double Moss)
{
    const double Seed = P.Y * .119 + P.X * .067 + Size.Z * .127;
    const double Pitch = .19 * sin(Seed * 1.44);
    const double Skew = .11 * cos(Seed * .83);
    const int Sides = Size.Y < 11. ? 6 : Size.Y < 34. ? 9 : 13;
    const bool Pebble = Sides == 6;
    const int Rows = Pebble ? 3 : 5;
    constexpr double Width[] = {1.01, 1., .79, .68, 0.};
    constexpr double Height[] = {-.79, .14, .68, .78, .92};
    const Finish Lichen = Blend(Stone, 0x808348, Moss);
    const V Slope = V(-Skew * Size.Z / Size.X, -Pitch * Size.Z / Size.Y, 1.).GetSafeNormal();
    const V Top = P + V(Skew, Pitch, Height[4]) * Size;
    M.Patch(Sides + 1, Rows, [&](int I, int J) -> Mesh::PatchSample {
        const int Layer = Pebble ? J * 2 : J;
        if (Layer == 4)
            return {Top, Slope, Lichen.Shade(1.06)};
        const double A = Seed + (I % Sides) * (UE_DOUBLE_PI * 2. / Sides);
        const double C = cos(A), S = sin(A);
        const double Cut = .112 * sin(A * 3. - Seed) + .086 * cos(A * 5. + Seed);
        const double R = Width[Layer] * (1. + Cut);
        const double Z = Height[Layer] + (Pitch * S + Skew * C) * R + Cut * .41;
        const V Offset = V(C * R + Skew * Z, S * R + Pitch * Z, Z);
        // Chisel the side into groups of facets. Keep a narrow lit bevel and
        // allow the same bedding plane to continue through the moss.
        const double Face = Pebble ? A : Seed + .79 * FMath::RoundToDouble((A - Seed) / .79);
        const V N = V(cos(Face), sin(Face), Layer == 0 ? -.23 : Layer == 1 ? .13 : Layer == 2 ? .61 : 2.7);
        const double Wet = Layer == 0 ? .32 : Layer == 1 ? .63 : Layer == 2 ? .84 : 1.19;
        const double Panel = Layer < 3 ? .12 * sin(Face * 3. + Seed) : .0;
        const double Coat = Layer <= 1 ? 0. : FMath::SmoothStep(-.15, .09, Cut + .05 * sin(A * 2.));
        return {P + Size * Offset, (N / Size).GetSafeNormal(), Blend(Stone, Lichen, Coat).Shade(Wet + Cut * .42 + Panel)};
    });
}

void Paver(Mesh &M, V P, double X, double Y, Finish Dye)
{
    const double Key = P.X * .102 + P.Y * .047;
    const double Bevel = FMath::Min(2.15, X * .13);
    const double Chip = FMath::Min(X, Y) * .12;
    V Corners[8];
    for (int I = 0; I < 4; ++I)
    {
        const double A = 1.63 * I + Key;
        const double DX = Chip * (1.31 + .91 * sin(A));
        const double DY = Chip * (1.55 + 1.14 * cos(2.3 * A));
        const int SX = (I == 0 || I == 3) ? 1 : -1;
        const int SY = I < 2 ? 1 : -1;
        Corners[2 * I + (I % 2)] = V(SX * X, SY * (Y - DY), 0.);
        Corners[2 * I + 1 - (I % 2)] = V(SX * (X - DX), SY * Y, 0.);
    }
    M.Patch(9, 3, [&](int I, int J) -> Mesh::PatchSample {
        const V Corner = Corners[I % 8];
        const double Depth = J == 0 ? -11. : J == 1 ? -Bevel * (1. + .38 * sin(Key + 2.7 * (I % 8))) : 0.;
        const V Inset = J == 2 ? V(Bevel / X, Bevel / Y, 0.) : V::ZeroVector;
        V N = V(Corner.X / X, Corner.Y / Y, J == 0 ? 0. : J == 1 ? .37 : 2.9);
        return {P + Corner - Inset * Corner + Up * Depth, N.GetSafeNormal(),
                Dye.Shade(J == 0 ? .32 : J == 1 ? .63 : 1.23)};
    });
    for (int I = 0; I < 8; ++I)
    {
        const V Scale(1. - Bevel / X, 1. - Bevel / Y, 0.);
        M.Tri(P, P + Corners[I] * Scale, P + Corners[(I + 1) % 8] * Scale, Dye, Up);
    }
    if (cos(Key) > .36)
    {
        // A hairline split tapers away from the impact at the edge.
        V A = P + V(-X + Bevel, Y * .53 * sin(Key), .12);
        V B = A + V(.48 * X, .19 * Y, 0.);
        V C = B + V(.37 * X, -.09 * Y, 0.);
        const V Scar(0., .81, 0.);
        M.Quad(A, A + Scar, B + Scar * .64, B, Dye.Shade(.49), Up);
        M.Tri(B, B + Scar * .64, C, Dye.Shade(.61), Up);
    }
}

// A bank of cumulus painted from the shadow upward. Overlapping lobes
// share one contour and normal field, with a narrow sunlit edge. The
// shallow fold below the crest keeps the shadow attached to the cloud.
void Cloudbank(Mesh &M, V P, double Width, double H, double Key, Finish Shade, Finish Crown)
{
    constexpr double Height[] = {0., .08, .19, .37, .63, .81, .94, .98, 1.};
    constexpr double Light[] = {.09, .22, .14, .32, .53, .65, .81, 1., .91};
    // Separate billows have round shoulders. Blend the overlaps only
    // near their join so the sky reads as broken pockets of vapour.
    constexpr int Columns = 103;
    double Outline[Columns], Base[Columns];
    for (int I = 0; I < Columns; ++I)
    {
        const double T = 1. - I / 51.;
        const double Envelope = FMath::Max(0., 1. - T * T);
        const double U = T + .017 * sin(16. * T + Key);
        const double Main = -.32 * cos(Key);
        auto Billow = [&](double At, double Span) {
            return sqrt(FMath::Max(0., 1. - FMath::Square((U - At) / Span)));
        };
        double Rim = .13 * Envelope;
        auto Add = [&](double At, double Span, double Size) {
            const double Lift = Size * Billow(At, Span);
            const double Joint = FMath::Max(0., .12 - FMath::Abs(Lift - Rim));
            Rim = FMath::Max(Lift, Rim) + Joint * Joint / .48;
        };
        Add(Main, .251, .74);
        Add(Main + .193, .192, .56);
        Add(Main - .244, .167, .41);
        Add(.37, .198, .32 + .073 * cos(Key));
        Add(-.48, .201, .36 + .077 * sin(Key));
        Add(.61, .173, .21);
        Add(-.69, .162, .21);
        const double Frill = .019 * sin(U * 68. + Key) + .022 * cos(U * 41. - Key);
        Outline[I] = FMath::Max(0., (Rim + Frill) * FMath::SmoothStep(.0, .71, Envelope));
        Base[I] = .084 * T * sin(3. * Key) + .041 * cos(T * 11. + Key) +
                  .024 * sin(T * 24.) + .014 * sin(43. * T + Key) - .122 * Outline[I];
    }
    M.Patch(Columns, 9, [&](int I, int J) -> Mesh::PatchSample {
        const double T = 1. - I / 51.;
        const double U = Height[J], Rim = Outline[I];
        const double Billow = .12 * sin(8.7 * T - 4. * U + Key) + .077 * cos(T * 21. - U * 4.);
        const double X = -H * (.22 + Billow) * sin(U * UE_DOUBLE_PI) * Rim;
        const double Z = H * (Base[I] + Rim * U);
        const double Slope = Outline[FMath::Max(0, I - 1)] - Outline[FMath::Min(Columns - 1, I + 1)];
        const V N(-1., Slope * U * 2.17, U - .19);
        Finish Dye = Blend(Shade, Crown, Light[J] * (.89 + Billow - T * .12));
        return {P + V(X, Width * T, Z), N.GetSafeNormal(), Dye};
    });
}

void Limb(Mesh &M, V Root, V Joint, V Tip, double Thick, double Thin, Finish Wood)
{
    const double Key = Root.X * .084 + .066 * Root.Y + .059 * Root.Z;
    V Side = ((Joint - Root) ^ (Tip - Joint)).GetSafeNormal();
    if (Side.IsNearlyZero())
    {
        V Second;
        (Tip - Root).GetSafeNormal().FindBestAxisVectors(Side, Second);
    }
    const int First = M.FirstVertex();
    const int Sides = Thick > 30. ? 24 : Thick > 13. ? 15 : 8;
    const int Rings = Thick > 13. ? 12 : 7;
    const Finish Crease = Blend(Wood, Finish(0x203439, .89, 0., .16), .39);
    const Finish Crest = Blend(Wood, Finish(0x886245, .89, 0., .23), .37);
    M.Patch(Sides + 1, Rings + 1, [&](int I, int J) -> Mesh::PatchSample {
        const double T = J / double(Rings);
        const V A = FMath::Lerp(Root, Joint, T), B = FMath::Lerp(Joint, Tip, T);
        const V Axis = (B - A).GetSafeNormal(), Tangent = Axis ^ Side;
        const double Angle = (I % Sides) * 2. * UE_DOUBLE_PI / Sides + .16 * sin(Key + T * 5.);
        const double Grain = .54 * cos(Angle * 5. - T + Key) + .29 * sin(Angle * 8. + Key * 2. + T);
        const double Radius = FMath::Lerp(Thick, Thin, T) * (1. + .17 * Grain + .092 * cos(T * 6.));
        const V Out = Side * cos(Angle) + Tangent * sin(Angle);
        const double Warm = FMath::SmoothStep(-.61, .82, .66 * Out.Z + .43 * Out.Y + .79 * Grain);
        const double Knot = .091 * sin(3. * Angle + 5. * T + Key) - .046 * cos(8. * Angle - 16. * T);
        const V N = Out + Axis * .12 + (Side * sin(Angle) - Tangent * cos(Angle)) * (.18 * Grain);
        return {FMath::Lerp(A, B, T) + Out * Radius, N.GetSafeNormal(),
                Blend(Crease, Crest, Warm).Shade(.78 + .26 * T + .17 * Grain + Knot)};
    });
    if (Wood.Kind == Grain::Bark)
        M.AlongTimber(First, Tip - Root);
}

// A folded leaf with a broad shoulder and a pinched, curved tip. Use
// these on overhead boughs where a cut diamond reads as a hard shard.
void Broadleaf(Mesh &M, V Root, V Axis, double Width, double Fold, Finish Dye)
{
    const V Face(-1., 0., .24);
    const V Side = (Axis ^ Face).GetSafeNormal();
    const V Normal = (Side ^ Axis).GetSafeNormal();
    M.Patch(3, 5, [&](int I, int J) -> Mesh::PatchSample {
        constexpr double R[] = {.09, .91, 1., .66, .0};
        const double T = J * .25, U = I - 1.;
        const V Vein = Root + Axis * T + Side * (Fold * 4. * T * (1. - T));
        const V Point = Vein + (Side * U + Normal * (I == 1 ? .31 : .0)) * Width * R[J];
        const double Light = .73 + .27 * T + .19 * U + .16 * sin(T * UE_DOUBLE_PI);
        return {Point, (Normal + Side * (.39 * U)).GetSafeNormal(), Dye.Shade(Light)};
    });
}

// A group of overlapping branches forms the crown of a broad-leaf tree.
// The uneven fringe is darker under the bough and catches flecks of
// warm and cool light along each lobed shoulder.
void Canopy(Mesh &M, V P, V Size, Finish Paint, double Tilt, bool Close)
{
    // A leaf bed has a softer, broader reflection than the waxy individual
    // leaves above it. Keep the same material slice on all corners.
    Paint = Paint.As(Grain::Leaf);
    Paint.Roughness = .77f;
    const int Sides = Size.Y < 10. ? 9 : 16;
    constexpr double Reach[] = {0., .71, 1., .87, .59, 0.};
    constexpr double Level[] = {-.78, -.58, -.19, .28, .58, .84};
    const FQuat Rotation(V::ForwardVector, Tilt);
    const double Key = P.X * .321 + P.Y * .127 + P.Z * .071;
    const Finish Shade = Blend(Paint, Finish(0x112f36, .94, 0., .13), .43).Shade(.69);
    // Let a violet or glacial canopy keep its local hue.
    const double Green = FMath::SmoothStep(-.021, .047, double(Paint.Color.G - Paint.Color.B));
    const Finish Crest = Blend(Paint, Finish(0xb2bc50, .95, 0., .23), .24 * Green).Shade(1.24);
    auto Point = [&](int I, int J) {
        const double A = ((I % Sides) + .19 * (J % 2)) * UE_DOUBLE_TWO_PI / Sides;
        const double Lobes = sin(A * 3. + Key) + .53 * cos(A * 7. - Key + .34 * J);
        const double R = Reach[J] * (1. + .16 * Lobes);
        const double T = Level[J] + R * (.28 * cos(3. * A + Key) + .19 * sin(5. * A - Key - .73 * J));
        return V(R * cos(A) + .14 * T, R * sin(A) + .29 * T * sin(Key), T);
    };
    M.Patch(Sides + 1, 6, [&](int I, int J) -> Mesh::PatchSample {
        const V Local = Point(I, J);
        const double TiltLight = .37 * Local.Y - .18 * Local.X;
        const double Light = FMath::SmoothStep(.04, .49, Local.Z + TiltLight);
        Finish Tone = Blend(Shade, Paint, FMath::SmoothStep(-.56, .19, Local.Z + TiltLight));
        Tone = Blend(Tone, Crest, Light).Shade(.91 + .13 * sin(Key + (I % Sides) * 2.32));
        Tone.Glow = .12 + .082 * Light;
        const V N = V(Local.X, Local.Y, J < 2 ? -.76 : J == 2 ? -.11 : J == 3 ? .61 : 1.72);
        return {P + Rotation.RotateVector(Local * Size), Rotation.RotateVector(N.GetSafeNormal()), Tone};
    });
    if (Size.Y < 10.)
        return;
    if (Close)
    {
        // Three related leaves meet on the actual shoulder of each lobe.
        // Stagger them between the rim and the top so a high camera sees
        // overlapping coloured planes as well as a broken outline.
        for (int K = 0; K < 30; ++K)
        {
            const bool Top = K >= 24;
            const int Ring = K < 12 ? 3 : K < 20 || Top ? 4 : 2;
            const int Index = (K * 7 + int(6. + 5. * sin(Key))) % Sides;
            const V Seat = Point(Index, Ring);
            const V Radial = Seat.GetSafeNormal2D(), Across = Up ^ Radial;
            const double A = Key + K * 2.4;
            const V Start = Top ? FMath::Lerp(Seat, Point(Index, 5), .68) : Seat * .93;
            const double Light = FMath::Clamp(.24 + .33 * (Ring - 2) + .24 * sin(A) + .12 * Seat.Y, .0, 1.);
            const Finish Cluster = Blend(Shade, Crest, Light);
            for (int J : {-1, 0, 1})
            {
                const double Turn = .73 * J + .34 * cos(A);
                const V Run = Radial * cos(Turn) + Across * sin(Turn);
                const V Side = Up ^ Run;
                const double Droop = (Ring == 4 ? .16 : Ring == 3 ? -.36 : -.81) + .31 * sin(A + 2. * J);
                const double Length = (J ? .32 : .43) + .074 * cos(A + J);
                const V Axis = (Run + Up * Droop) * Length;
                const V Face = (Up - Run * Droop + Side * (.31 * cos(A + J))).GetSafeNormal();
                Finish LeafPaint = Cluster.Shade(.98 + .22 * cos(4. * A + J));
                LeafPaint.Roughness = .57f + .07f * sin(A + J);
                M.Patch(3, 4, [&](int I, int Row) -> Mesh::PatchSample {
                    constexpr double Span[] = {.04, .97, .82, .02};
                    // The column tangent crossed with the growth direction
                    // must point out of the upper surface on a two-sided leaf.
                    const double T = Row / 3., S = 1. - I;
                    const V Vein = Start + Axis * T + Face * (.16 * T + .086 * Span[Row]);
                    const V Q = Vein + (Side * (S * .30) - Face * (.16 * S * S)) * (Length * Span[Row]);
                    const V N = (Face + Side * (S * .48) + Run * (.62 * T - .19)).GetSafeNormal();
                    return {P + Rotation.RotateVector(Q * Size), Rotation.RotateVector(N),
                            LeafPaint.Shade(.68 + .54 * T + .17 * S + .16 * Span[Row])};
                });
            }
        }
    }
    // Place three smaller planes across the outline, each with a
    // folded spray. They share a shoulder with the parent mass instead of
    // making a halo of loose leaves, even when seen from below.
    for (int K : {1, 7, 12})
    {
        const int Index = (K + int(7. + 6. * sin(Key))) % Sides;
        const V Edge = Point(Index, K == 7 ? 2 : 3);
        const V Out = Edge.GetSafeNormal2D(), Side = Up ^ Out;
        const V Bud = Edge * .8 + Up * (K == 7 ? -.17 : .19);
        const Finish Dye = K == 7 ? Paint : Blend(Paint, Crest, .53 + .41 * sin(Key + K));
        auto World = [&](V Q) { return P + Rotation.RotateVector(Q * Size); };
        M.Patch(8, 4, [&](int I, int J) -> Mesh::PatchSample {
            const double A = (I % 7) * UE_DOUBLE_TWO_PI / 7.;
            const double Radius = J == 1 ? .39 : J == 2 ? .32 : 0.;
            const double Cut = Radius * (1. + .22 * cos(A * 3. + Key));
            const V Fan = Out * cos(A) + Side * sin(A);
            const double LevelOff = -.41 + J * .29 + Cut * .42 * sin(A * 3. + Key + J);
            const V Q = Bud + Fan * Cut + Up * LevelOff;
            const V N = Rotation.RotateVector(Fan * (Radius * 1.7) + Up * LevelOff * 2.);
            const Finish Coat = J <= 1 ? Blend(Shade, Dye, .28 * J) : Dye.Shade(1. + .26 * cos(A + Key));
            return {World(Q), N.GetSafeNormal(), Coat};
        });
        for (int J : {-1, 0, 1})
        {
            const V Axis = Out * (.46 + .1 * cos(Key + J)) + Side * (.32 * J)
                         + Up * (K == 7 ? -.49 : .31 * sin(J + Key) - .13);
            const V Start = Bud + Out * .12;
            const V Rim = Side * .088 + Up * (.12 + .048 * J);
            M.Patch(3, 3, [&](int I, int Row) -> Mesh::PatchSample {
                const double S = 1. - I;
                const V Q = Start + Axis * (.5 * Row) + (Row == 1 ? Rim * S + Up * (.07 * (1. - S * S)) : V::ZeroVector);
                const V N = Rotation.RotateVector(Out + Up * (.67 + .46 * S) - Side * S);
                return {World(Q), N.GetSafeNormal(), Dye.Shade(.69 + .31 * Row + .26 * S)};
            });
        }
    }
}

void Leaf(Mesh &M, V Root, V Axis, double Width, double Bend, Finish Dye)
{
    const V Span = (Axis ^ V(-1., 0., .13)).GetSafeNormal();
    const V Mid = Root + Axis * .46 + Span * Bend;
    const V End = Root + Axis;
    const V Ridge = Mid + V(-.51, 0., .18) * Width;
    for (int S : {-1, 1})
    {
        const V Edge = Mid + Span * (Width * S);
        const V Face(-1., S * .28, .5);
        M.Tri(Root, Edge, Ridge, Dye.Shade(S < 0 ? .53 : .71), Face);
        M.Tri(Ridge, Edge, End, Dye.Shade(S < 0 ? .86 : 1.22), Face);
    }
}
} // namespace Meadow::Terra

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
        const V N = V(C, S, Layer == 0 ? -.23 : Layer == 1 ? .13 : Layer == 2 ? .61 : 2.7);
        const double Wet = Layer == 0 ? .33 : Layer == 1 ? .71 : Layer == 2 ? .93 : 1.13;
        const double Coat = Layer <= 1 ? 0. : FMath::SmoothStep(-.15, .09, Cut + .05 * sin(A * 2.));
        return {P + Size * Offset, (N / Size).GetSafeNormal(), Blend(Stone, Lichen, Coat).Shade(Wet + Cut * .54)};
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
}

// Scalloped boughs turn up towards the crown. Every skirt includes
// darker undersides and a few outer sprays which catch reflected light.
void Conifer(Mesh &M, V P, V Rise, Finish Needles, bool Snow, FRandomStream &Seed, int Tips)
{
    const double H = Rise.Z, Phase = .217 * P.Y + .19 * P.X;
    const int Layers = Tips < 18 ? 4 : Tips < 31 ? 5 : 7;
    const int Arms = H < 102. ? 5 : H < 171. ? 6 : 8;
    const auto First = M.FirstVertex();
    M.Stem(P - Up * 7., P + Rise * .89, H * .037, H * .012, Finish(0x57443c, .88, .0, .13), 8);
    const Finish Depth = Blend(Needles, Finish(0x213954, .89, .0, .18), .31);
    const Finish Sun = Blend(Needles, Finish(Snow ? 0xb0c3c5 : 0x9ba562, .91, .0, .21), Snow ? .23 : .136);
    check(Tips > 0 && Tips <= 64);
    double Spread[64];
    for (int K = 0; K < Tips; ++K)
        Spread[K] = Seed.FRandRange(.81f, 1.16f);
    for (int J = 0; J < Layers; ++J)
    {
        const double U = J / double(Layers);
        const double Radius = H * (.29 - .204 * U);
        const V Root = P + Rise * (.19 + U * .809);
        const double Lift = .137 + 1.21 / Layers - U * .114;
        const V Peak = Root + Rise * Lift;
        const int Spokes = Arms * 3;
        M.Patch(Spokes + 1, 5, [&](int I, int K) -> Mesh::PatchSample {
            if (K == 4)
                return {Peak, Up, Sun.Shade(1.12)};
            const int Slot = I % Spokes, Index = (J * Arms + Slot / 3) % Tips;
            const double A = Phase + J * 2.399 + (Slot + .08 * K) * 2. * UE_DOUBLE_PI / Spokes;
            const V Out(cos(A), sin(A), 0.);
            const bool Twig = Slot % 3 == 1;
            const double T = K == 0 ? -.12 : K == 1 ? .0 : K == 2 ? .28 : .58;
            const double Reach = FMath::Lerp(Twig ? 1.08 : .74, .76, FMath::Max(T, .0));
            const double R = Radius * Spread[Index] * (K == 0 ? .43 : FMath::Square(1. - T)) * Reach;
            const double Fall = (.36 + .17 * cos(A * 3. + J)) * (Twig ? 1.24 : .72) * R;
            const V Point = FMath::Lerp(Root, Peak, T) + Out * R - Up * Fall;
            const double Key = .197 * sin(A * 7. + Phase) + .076 * sin(A * 3. - J);
            const double Light = .39 * U + .27 * Out.Y + .28 * T + Key + (Twig ? .16 : .0);
            Finish Color = Blend(Depth, Sun, Light + .24).Shade(K == 0 ? .51 : .89 + .23 * Light);
            Color.Glow = .129 + .112 * FMath::Clamp(Light, .0, 1.);
            if (Snow)
                Color = Blend(Color, Finish(0xc7def1, .93, 0., .14), K == 2 ? .48 : K == 1 && Twig ? .61 : .07);
            const V N = Out * (K == 1 && Twig ? .59 : .84) + Up * (K == 0 ? -.47 : .28 + .39 * T);
            return {Point, N.GetSafeNormal(), Color};
        });
        if (H > 132.)
            for (int K = 0; K < Arms; ++K)
            {
                const double A = Phase + J * 2.399 + (K + .36) * 2. * UE_DOUBLE_PI / Arms;
                const V Out(cos(A), sin(A), 0.), Side = Out ^ Up;
                const double R = Radius * Spread[(J * Arms + K) % Tips];
                const V A0 = Root + (Out * .32 + Up * .21) * R;
                const V End = Root + (Out * 1.1 - Up * (.39 + .18 * cos(A * 3. + J))) * R;
                for (int Sign : {-1, 1})
                {
                    const V Tip = End - Up * (.14 * R) + Side * (Sign * .17 * R);
                    const V Bend = FMath::Lerp(A0, Tip, .63) + Side * (.31 * Sign * R);
                    const Finish Twig = Blend(Depth, Sun, .53 + .24 * Out.Y + .071 * Sign);
                    M.Tri(A0, Bend, Tip, Twig, Out + Up * .67);
                    M.Tri(A0, End, Tip, Twig.Shade(.86), Out + Up * .56);
                }
            }
    }
    M.Breeze(First, P.Z, H, FMath::Min(Snow ? 4.6 : 7.3, H * .047));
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
void Canopy(Mesh &M, V P, V Size, Finish Paint, double Tilt)
{
    constexpr int Sides = 16, Rows = 7;
    constexpr double Reach[] = {.08, .62, .91, 1., .87, .54, 0.};
    constexpr double Level[] = {-.89, -.71, -.41, -.03, .43, .73, .93};
    const FQuat Rotation(V::ForwardVector, Tilt);
    const double Key = P.X * .321 + P.Y * .127 + P.Z * .071;
    const Finish Shade = Blend(Paint, Finish(0x1d3944, .94, .0, .16), .27);
    const Finish Crest = Blend(Paint, Finish(0x9aac71, .96, .0, .25), .15);
    M.Patch(Sides + 1, Rows, [&](int I, int J) -> Mesh::PatchSample {
        if (J == Rows - 1)
            return {P + Rotation.RotateVector(Up * (Size.Z * .95)), Rotation.RotateVector(Up), Crest.Shade(1.23)};
        const double A = ((I % Sides) + .16 * (J % 2)) * UE_DOUBLE_PI * 2. / Sides;
        const double Lobes = sin(A * 4. + Key) + .47 * cos(A * 7. - Key + .23 * J);
        const double R = Reach[J] * (1. + .133 * Lobes);
        const double T = Level[J] + R * (.19 * cos(A * 3. + Key) + .13 * sin(5. * A - Key - .73 * J));
        const V Local(R * cos(A), R * sin(A), T);
        const V N = Rotation.RotateVector((Local / Size).GetSafeNormal());
        const double Dapple = .94 + .21 * T + .18 * Lobes + .12 * sin(A * 11. + Key);
        const double Glance = FMath::SmoothStep(-.41, .81, T + .31 * R * sin(A) + .17 * Lobes);
        Finish LeafShade = Blend(Shade, Crest, Glance).Shade(Dapple);
        LeafShade.Glow = .123 + .092 * Glance;
        return {P + Rotation.RotateVector(Local * Size), N, LeafShade};
    });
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

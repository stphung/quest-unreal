#include "MeadowMesh.h"

namespace Meadow
{
namespace
{
const V Up(0, 0, 1), Right(0, 1, 0), Face(-1, 0, 0);
const Finish Joint(0x1a192d, .96), Slate(0x454461), Lip(0x797592), Basalt(0x2b2e49), Ink(0x131727);
const Finish Iron(0x343448, .69, .21), Bronze(0xa86a36, .63, .34, .09), Gold(0xe8b462, .56, .39, .13);
const Finish Patina(0x346762, .76, .16), Bone(0xcdb99a, .91, 0, .086), Frost(0x96eafb, .78, 0, .87);

// The corridor runs through the mortared ends of the paving. All variation
// belongs to one course of masonry, never to the length of a bay.
struct Gallery
{
    Mesh &M, &Air;
    int Bay;
    FRandomStream Dye;
    static constexpr double Axis = 53., Radius = 115., Spring = 220., Sill = 87.;

    double Pick(double A, double B)
    {
        return Dye.FRandRange(A, B);
    }

    // Raised lozenges and inlaid spear points use the same chased ridge.
    void Lozenge(V P, V Across, V Along, Finish Color, double Depth)
    {
        const V Apex = P + Face * Depth;
        M.Tri(P + Along, P - Across, Apex, Color.Shade(1.26), Face);
        M.Tri(P + Across, P + Along, Apex, Color, Face);
        M.Tri(P - Across, P - Along, Apex, Color.Shade(.76), Face);
        M.Tri(P - Along, P + Across, Apex, Color.Shade(.48), Face);
    }

    void Ring(V P, V Across, V Along, double Width, Finish Color, int Count = 28)
    {
        const V H = Across.GetSafeNormal() * Width, K = Along.GetSafeNormal() * Width;
        const V Normal = (K ^ H).GetSafeNormal();
        auto Point = [&](int I, double Inset) {
            const double Angle = 2 * UE_DOUBLE_PI * I / Count;
            return P + (Across - H * Inset) * cos(Angle) + (Along - K * Inset) * sin(Angle);
        };
        for (int I = 0; I < Count; ++I)
        {
            const V A = Point(I, 0), B = Point(I + 1, 0), C = Point(I + 1, 1), D = Point(I, 1);
            const V L = (A + D) * .5 + Normal * Width * .39;
            const V R = (B + C) * .5 + Normal * Width * .39;
            M.Quad(A, B, R, L, Color.Shade(A.Z > P.Z ? 1.25 : .73), Normal);
            M.Quad(L, R, C, D, Color.Shade(A.Z > P.Z ? .57 : 1.), Normal);
        }
    }

    // Project the light of the lancets across the procession aisle. The
    // painted wash is periodic, so an adjacent bay can use any stone seed.
    static Finish Paving(V P, Finish Stone)
    {
        const double Angle = (P.Y - Axis - .21 * P.X) * (2 * UE_DOUBLE_PI / 560.);
        const double Moon = FMath::Square(FMath::Max(0., .46 + .54 * cos(Angle)));
        const double Shade = FMath::SmoothStep(120., 362., FMath::Abs(P.X));
        Stone.Color *= FLinearColor(.79 + .12 * Moon, .83 + .38 * Moon, .85 + .61 * Moon);
        return Stone.Shade(1 - .47 * Shade);
    }

    void Flag(double X0, double X1, double Y0, double Y1)
    {
        const V P((X0 + X1) * .5, (Y0 + Y1) * .5, -3);
        const double A = (X1 - X0) * .5 - 2.25, B = (Y1 - Y0) * .5 - 2.25;
        const double C = Pick(2, 8), D = Pick(2, 5), E = Pick(2, 7), F = Pick(2, 6);
        const V Rim[] = {{C - A, -B, 0}, {A - D, -B, 0}, {A, D - B, 0}, {A, B - E, 0},
                         {A - E, B, 0}, {F - A, B, 0}, {-A, B - F, 0}, {-A, C - B, 0}};
        const Finish Tile = Finish(Bay % 3 ? 0x695e6e : 0x635d72, .87, 0, .105).Shade(Pick(.76, 1.1));
        auto Wash = [&](V Pt) { return Paving(Pt, Tile); };
        M.Turf(P + Rim[0], P + Rim[7], P + Rim[2], P + Rim[1], Wash);
        M.Turf(P + Rim[7], P + Rim[6], P + Rim[3], P + Rim[2], Wash);
        M.Turf(P + Rim[6], P + Rim[5], P + Rim[4], P + Rim[3], Wash);
        auto Bevel = [&](V Pt) { return P + Pt * V(1. + 1.92 / A, 1. + 1.92 / B, 0) - Up * 3; };
        for (int K = 0; K < 8; ++K)
        {
            const V L = Rim[K], R = Rim[(K + 1) % 8];
            const double Light = K == 4 || K == 6 ? 1.51 : K == 2 ? .53 : .82;
            M.Quad(P + L, P + R, Bevel(R), Bevel(L), Wash(P + L).Shade(Light), Up);
        }
        if (Pick(0, 1) < .39)
        {
            const V Chip = P + V(Pick(-.45, .12) * A, -B + 1, .13);
            const V Cut = Chip + V(Pick(-.38, .3) * A, B * Pick(.22, .61), 0);
            M.Tri(Chip, Chip + V(3, 1, 0), Cut, Wash(Chip).Shade(.48), Up);
            M.Tri(Chip + V(3, 1, 0), Chip + V(4.4, 1, 0), Cut, Wash(Chip).Shade(1.52), Up);
        }
    }

    void Road()
    {
        // A solid bed spans both ends including the bevels of the last row.
        M.Block({-36.5, 0, -16}, {428.5, 280, 10.25}, Joint);
        // The broad course at the back gives the carried weapon a quiet
        // silhouette. The decorative strip is only on the near side.
        const double Edges[] = {-465., -350., -251., -179., -151., -81., 0.,
                                81., 124., 222., 308., 392.};
        for (int J = 0; J < 11; ++J)
        {
            if (J == 3)
                continue;
            const int Stagger = J >= 8 ? 1 : 0;
            const int Count = 5 + (J + Bay + Stagger) % 2;
            double Start = -280;
            for (int I = 1; I <= Count; ++I)
            {
                const double End = I == Count ? 280 : -280 + I * 560. / Count + Pick(-18, 18);
                Flag(Edges[J], Edges[J + 1], Start, End);
                Start = End;
            }
        }
        // A narrow oxidized bronze border, sunk level with the walking surface.
        M.Block({-165, 0, -6}, {14, 280, 2.37}, Patina.Shade(.5));
        for (int T : {-1, 1})
            M.Block({-165. + 11 * T, 0, -5}, {1.75, 280, 2}, Bronze.Shade(.81));
        for (int I = -3; I <= 3; ++I)
        {
            const V P(-165, 80. * I, -3);
            for (int T : {-1, 1})
            {
                const V L = P + V(0, T * 29, 0);
                M.Tri(P + Face * 8, P, L, Bronze, Up);
                M.Tri(P - Face * 8, P, L, Bronze.Shade(.61), Up);
            }
        }
    }

    void Course(double L, double R, double Bottom, double Top)
    {
        const double H = (Top - Bottom) * .5 - .86, W = (R - L) * .5 - .85;
        const V P(Pick(383., 388.), (L + R) * .5, (Bottom + Top) * .5);
        const Finish DyeStone = Slate.Shade(Pick(.53, 1.08));
        const V A[] = {P - Right * W - Up * H, P + Right * W - Up * H,
                       P + Right * W + Up * H, P - Right * W + Up * H};
        V B[4];
        for (int I = 0; I < 4; ++I)
        {
            const double Chip = Pick(1.4, 4.9);
            B[I] = A[I] + V(-4, I == 1 || I == 2 ? -Chip : Chip, I < 2 ? Chip : -Chip);
        }
        for (int I = 0; I < 4; ++I)
        {
            const int K = (I + 1) % 4;
            M.Quad(A[I], A[K], B[K], B[I], DyeStone.Shade(I == 2 ? 1.63 : .56), Face);
            M.Quad(A[I], A[K], A[K] - Face * 11, A[I] - Face * 11, Joint, (A[I] + A[K]) * .5 - P);
        }
        M.Quad(B[0], B[1], B[2], B[3], DyeStone, Face);
    }

    // A two-centred pointed arch. Identical angle samples on the intrados,
    // reveal and spandrel keep the sky behind the stone at grazing angles.
    static V Arch(double X, int S, double T, double Size, double Offset = 0)
    {
        const double A = T * acos(.32);
        return {X, Axis + Offset + S * Size * (cos(A) - .32) / .68, Spring + Size * sin(A) / .68};
    }

    void Wall()
    {
        auto Bed = [&](double L, double R, double Top) {
            M.Quad({392, L, -6}, {392, R, -6}, {392, R, Top}, {392, L, Top}, Joint, Face);
        };
        Bed(-280, Axis - Radius, 574);
        Bed(Axis + Radius, 280, 574);
        Bed(Axis - Radius, Axis + Radius, Sill);
        for (int I = 0; I < 11; ++I)
        {
            const double Z = I * 52. - 3, Split = I % 2 ? -193 : -147;
            Course(-280, Split, Z, Z + 52);
            Course(Split, Axis - Radius, Z, Z + 52);
            Course(Axis + Radius, 280, Z, Z + 52);
        }
        for (int I : {0, 1})
            for (int J = 0; J < 3; ++J)
            {
                const double Y = Axis - Radius + 2 * J * Radius / 3.;
                Course(Y, Y + 2 * Radius / 3., I * 44. - 3, I * 44. + 41);
            }
        for (int S : {-1, 1})
        {
            const double Y = Axis + Radius * S;
            M.Quad({392, Y, Sill}, {392, Y, Spring}, {468, Y + 28, Spring},
                   {468, Y + 28, Sill}, Slate.Shade(.62), -S * Right);
            for (int I = 0; I < 30; ++I)
            {
                const double T = I / 30., U = (I + 1) / 30.;
                const V A = Arch(392, S, T, Radius), B = Arch(392, S, U, Radius);
                V L = A, R = B;
                L.Z = R.Z = 574.;
                M.Quad(A, B, R, L, Basalt.Shade(.83 + .18 * U), Face);
                M.Quad(A, B, Arch(468, S, U, Radius, 28), Arch(468, S, T, Radius, 28),
                       Slate.Shade(.43 + .37 * T), -S * Right - Up);
            }
        }
        M.Quad({392, Axis - Radius, Sill}, {392, Axis + Radius, Sill},
               {468, Axis + Radius + 28, Sill}, {468, Axis - Radius + 28, Sill}, Lip, Up);
    }

    // Four strata behind each opening. The sky falls away from the light
    // behind the ridge, leaving the upper tracery dark against cold enamel.
    void Beyond()
    {
        M.Patch(11, 13, [&](int I, int J) {
            const double U = I / 10., T = J / 12.;
            Finish Sky(0x1b3266, 1, 0, 1.16);
            const float Glow = FMath::Square(1. - FMath::Abs(T - .39) * 1.35) *
                               (1. - .43 * FMath::Square(2 * U - .86));
            Sky.Color = FMath::Lerp(Sky.Color, Finish(0x8ddefc).Color, Glow);
            return Mesh::PatchSample{V(468, 210 - 250 * U, 70 + 344 * T), Face, Sky};
        });
        for (int I = 0; I < 15; ++I)
        {
            const V Star(466, Pick(-12, 186), Pick(194, 347));
            Lozenge(Star, Right * Pick(.6, 2.), Up * Pick(1, 4.5), Frost, .3);
        }

        for (int K = 0; K < 2; ++K)
        {
            const double X = 461 - 8 * K;
            const Finish Peak(K ? 0x183358 : 0x3875a8, 1, 0, .8);
            V A(X, -40, 185 - 42 * K);
            for (int I = 1; I <= 16; ++I)
            {
                const V B(X, -40 + I * 15.625, 172 - K * 48 + 28 * cos(.75 * I + Bay + K) + Pick(-16, 16));
                M.Quad(A, B, V(X, B.Y, 71), V(X, A.Y, 71), Peak, Face);
                if (B.Z > A.Z)
                    M.Tri(A + Face, B + Face, V(X - 1, B.Y, B.Z - Pick(11, 38)), Peak.Shade(1.59), Face);
                A = B;
            }
        }
        const Finish Keep(0x1d436a, .94, 0, .61);
        const int Towers = Bay % 3 == 0 ? 1 : Bay % 3 == 1 ? 3 : 0;
        for (int I = 0; I < Towers; ++I)
        {
            const double Y = (Bay % 2 ? 33 : 116) + 17 * I;
            const V Peak(457, Y, Pick(151, 177) + (I == 1 || Towers == 1 ? 22 : 0));
            const double Width = I == 1 || Towers == 1 ? 10 : 6;
            M.Quad(Peak - Right * Width, Peak + Right * Width, Peak + Right * Width - Up * 75,
                   Peak - Right * Width - Up * 75, Keep, Face);
            if (Towers == 1)
            {
                for (int Tooth = -1; Tooth < 2; ++Tooth)
                {
                    const V Cap = Peak + Right * Tooth * 8;
                    M.Quad(Cap - Right * 2, Cap + Right * 2, Cap + Right * 2 + Up * 6,
                           Cap - Right * 2 + Up * 6, Keep, Face);
                }
                M.Tri(Peak, Peak + Up * 38, Peak + Right * 1.5, Keep, Face);
                M.Tri(Peak + Up * 37, Peak + Up * 26, Peak + Up * 30 - Right * 28, Keep, Face);
            }
            else
                M.Tri(Peak - Right * (Width + 2), Peak + Right * (Width + 2), Peak + Up * 3.6 * Width,
                      Keep.Shade(.76), Face);
            Lozenge(Peak + Face - Up * 10, Right * 1.45, Up * 4, Frost, .1);
        }
    }

    void Tracery()
    {
        const V Rose(405, Axis + 5, 307);
        Ring(Rose, Right * 39, Up * 39, 7, Patina);
        Ring(Rose + Face * 2, Right * 36, Up * 36, 2, Gold);
        for (int S : {-1, 1})
        {
            // Join the outer cusp to the splayed stone reveal.
            const V Jamb(405, Rose.Y + S * 110, Sill);
            M.Stem(Jamb, Jamb + Up * 138, 6, 6, Iron, 8);
            M.Stem(Jamb + Up * 125, Jamb + Up * 140, 7, 10, Bronze, 8);
            const V Base(405, Rose.Y + S * 54, Sill);
            M.Stem(Base, Base + Up * 140, 4.4, 3.8, Iron);
            M.Stem(Base + Up * 127, Base + Up * 141, 5.5, 7.5, Bronze);
            M.Stem(Base + Up * 141, Base + Up * 207, 3., 2.6, Patina, 6);
            Lozenge(Base + Up * 163 + Face * 3, Right * 6, Up * 13, Bronze, 3);
            for (int Side : {-1, 1})
            {
                auto Cusp = [&](int I, double Size) {
                    return Arch(405, Side, I / 16., Size, S * 54 + 5) + Up * 4;
                };
                for (int I = 0; I < 16; ++I)
                {
                    M.Quad(Cusp(I, 56), Cusp(I + 1, 56), Cusp(I + 1, 49), Cusp(I, 49), Iron, Face);
                    M.Quad(Cusp(I, 51) + Face, Cusp(I + 1, 51) + Face, Cusp(I + 1, 49) + Face,
                           Cusp(I, 49) + Face, Bronze, Face);
                }
            }
            M.Tri(Rose + Right * S * 19 + Up * 26, Rose + Up * 73, Rose + Up * 35, Patina, Face);
        }
        M.Stem(V(405, Rose.Y, 87), V(405, Rose.Y, 271), 5, 4, Iron);
        M.Stem(V(405, Rose.Y - 115, 164), V(405, Rose.Y + 115, 164), 2.7, 2.7, Patina, 6);
        for (int I = 0; I < 8; ++I)
        {
            const double A = I * UE_DOUBLE_PI / 4. + (Bay % 2) * .39;
            const V Ray = Right * cos(A) + Up * sin(A);
            Lozenge(Rose + Ray * 18, (Ray ^ Face) * 4, Ray * 16, Bronze, 4);
        }
        Lozenge(Rose + Face * 4, Right * 10, Up * 16, Gold, 5);
        Lozenge(Rose + Face * 9, Right * 6, Up * 11, Frost, 3);
        Air.Glow({331, 44, 240}, Right * 184, Up * 214, Finish(0x629dfa, 1, 0, .28));
        Air.Glow({242, 7, 192}, Right * 117, V(93, 62, 212), Finish(0x669bfc, 1, 0, .22));
        Air.Glow({244, 18, 191}, Right * 31, V(93, 65, 205), Finish(0x89cfea, 1, 0, .13));
    }

    void Moulding()
    {
        for (int S : {-1, 1})
        {
            for (int I = 0; I < 30; ++I)
            {
                const double T = I / 30., U = (I + 1) / 30.;
                const double Out = (I / 3) % 2 ? 2 : 0;
                const Finish Cut = Slate.Shade(I % 3 == 0 ? .92 : 1.18);
                const double X[] = {392, 349, 342, 336, 337, 342 - Out, 350 - Out, 371, 392};
                const double Width[] = {0, 0, 4, 8, 14, 31, 38, 42, 42};
                const Finish Shape[] = {Basalt, Lip, Bronze, Patina, Cut, Lip, Slate, Joint};
                for (int K = 0; K < 8; ++K)
                {
                    const V N = K == 0 ? -S * Right - Up : K == 7 ? S * Right + Up : Face;
                    auto Point = [&](double At, int J) { return Arch(X[J], S, At, Radius + Width[J]); };
                    M.Quad(Point(T, K), Point(U, K), Point(U, K + 1), Point(T, K + 1), Shape[K], N);
                }
                if (I % 3 == 0)
                {
                    const V A = Arch(334, S, T, Radius + 14), B = Arch(339, S, T, Radius + 34);
                    M.Tri(A, B, Arch(338, S, T + .013, Radius + 34), Basalt, Face);
                }
            }
            const double Y = Axis + S * (Radius + 21);
            for (int I = 0; I < 3; ++I)
            {
                const double Z = Sill + 22.5 + I * 45;
                M.Block({365, Y, Z}, {24, 20, 21.9}, Slate.Shade(Pick(.85, 1.29)));
                M.Block({338, Y, Z}, {3, 17, 21}, Lip.Shade(.76));
            }
            M.Stem({336, Y - S * 11, Sill}, {336, Y - S * 11, Spring}, 7, 7, Patina, 10);
            M.Stem({336, Y, 204}, {336, Y, 216}, 16, 25, Bronze);
            M.Block({359, Y, 220}, {32, 25, 5}, Lip);
        }
        M.Block({356, Axis, 72}, {41, 159, 9}, Basalt);
        M.Block({346, Axis, 81}, {49, 161, 6}, Lip);
        M.Block({301, Axis, 75}, {5, 161, 3}, Bronze);
        Lozenge({335, Axis, 397}, Right * 32, Up * 51, Bronze, 24);
        Lozenge({312, Axis, 397}, Right * 16, Up * 31, Patina, 12);
        Lozenge({301, Axis, 398}, Right * 9, Up * 19, Frost, 6);
    }

    // A pair of storied ivory horns marks each pier. Use a flattened,
    // forward-facing brow with deep, downturned sockets and a narrow muzzle.
    void Guardian(V P)
    {
        const V Ahead(-.84, -.542586, 0), Across(Ahead.Y, -Ahead.X, 0);
        const double Z[] = {-34, -27, -15, -11, -3, 12, 23, 29};
        const double W[] = {9, 13, 15, 25, 29, 27, 21, 0};
        const double D[] = {17, 23, 22, 16, 16, 20, 16, 0};
        M.Patch(21, 8, [&](int I, int J) {
            const double Angle = UE_DOUBLE_PI * (1 - I / 10.);
            const V A = Across * sin(Angle), B = Ahead * cos(Angle);
            const V Normal = J == 7 ? Up : (A + B + Up * (J * .11 - .46)).GetSafeNormal();
            const V Point = P + Up * Z[J] + A * W[J] + B * D[J];
            return Mesh::PatchSample{Point, Normal, Bone.Shade(.55 + J * .117)};
        });

        for (int S : {-1, 1})
        {
            const V L = Across * S;
            auto At = [&](double X, double Y, double H) { return P + Ahead * X + L * Y + Up * H; };
            const V Base = At(0, 21, 8), Bend = At(2, 70, 14);
            const V End = Bay % 3 == 1 ? At(12, 50, 67) : At(-5, 65, 52);
            M.HornCurve(Base, Bend, End, 12.5, Bone);
            M.Stem(Base, At(1, 32, 10), 14, 11, Bronze, 12);
            M.Stem(At(1, 32, 10), At(1, 35, 11), 12, 11, Gold, 12);

            const V Inner = At(20, 4, 0), Outer = At(11, 23, 9);
            M.Quad(Inner, Outer, At(12, 21, -5), At(18, 11, -10), Ink, Ahead);
            M.Tri(Inner, Outer, At(24, 8, 11), Bone.Shade(1.25), Ahead);
            M.Tri(Outer, At(24, 8, 11), At(9, 23, 14), Bone, Ahead);
            M.Tri(At(11, 23, -4), At(18, 11, -10), At(20, 18, -17), Bone, Ahead);
            M.Tri(At(25, 2, -17), At(24, 7, -28), At(25, 1, -26), Ink, Ahead);
            M.Stem(At(16, 11, -23), At(20, 9, -42), 4.7, .4, Bone, 8);
            for (int I = 0; I < 2; ++I)
                M.Stem(At(18, 2 + I * 4, -28), At(19, 2 + I * 4, -37), 2.3, 1.7, Bone, 6);
        }
        Lozenge(P + Ahead * 21 + Up * 12, Across * 7, Up * 13, Bronze, 3.5);
    }

    void Column()
    {
        const V P(306, -174, 0);
        auto Turn = [&](double Z, double Height, double Base, double Cap, Finish Stone) {
            M.Stem(P + Up * Z, P + Up * (Z + Height), Base, Cap, Stone, 12);
        };
        M.Block(P + Up * 4, {77, 80, 9}, Basalt);
        M.Block(P + Up * 15, {74, 77, 5}, Lip);
        Turn(19, 14, 73, 62, Slate);
        Turn(33, 6, 63, 61, Bronze);
        Turn(39, 17, 63, 48, Basalt);
        Turn(54, 6, 51, 51, Patina);
        M.Patch(41, 12, [&](int I, int J) {
            const double T = J / 11., A = I * UE_DOUBLE_PI / 20., Flute = cos(10 * A);
            const V Radial(cos(A), sin(A), 0);
            const V Normal = (Radial + (Up ^ Radial) * (.44 * sin(10 * A))).GetSafeNormal();
            const double Width = 42 + 5 * FMath::Square(2 * T - 1) + 2 * Flute;
            const Finish Tint = Slate.Shade((.82 + .28 * Flute) * (.64 + .27 * sin(T * UE_DOUBLE_PI)));
            return Mesh::PatchSample{P + Radial * Width + Up * (59 + 238 * T), Normal, Tint};
        });
        Turn(293, 9, 51, 54, Patina);
        Turn(301, 16, 53, 65, Slate);
        Turn(317, 9, 65, 67, Bronze);
        Turn(326, 33, 61, 64, Basalt);
        Turn(359, 20, 64, 77, Slate);
        Turn(379, 5, 77, 78, Gold);
        M.Block(P + Up * 396, {80, 82, 12}, Basalt);
        M.Block(P + Up * 412, {84, 87, 5}, Lip);
        M.Block(P + Up * 480, {71, 74, 67}, Slate);
        for (int I = 0; I < 6; ++I)
        {
            const double A = UE_DOUBLE_PI * (.69 + I / 6.);
            const V Radial(cos(A), sin(A), 0);
            const V Leaf = P + Radial * 56 + Up * 67, Side = (Up ^ Radial) * 12;
            const V Root = P + Radial * 54 + Up * 46, Crown = P + Radial * 39 + Up * 105;
            for (int S : {-1, 1})
            {
                const V Edge = P + Radial * 47 + Side * S + Up * 61;
                M.Tri(Leaf, Edge, Crown, S < 0 ? Patina : Bronze, Radial);
                M.Tri(Leaf, Edge, Root, S < 0 ? Patina.Shade(.56) : Bronze.Shade(.69), Radial);
            }
        }
        Guardian(P + V(-47, -29, 341));
    }

    void Lantern()
    {
        const V P(225, -156, 225);
        // Double-braced corbel with a short suspension chain.
        M.Stem({289, -177, 301}, P + Up * 111, 9, 6, Iron);
        M.Stem({301, -177, 340}, P + Up * 111, 11, 8, Bronze);
        for (int I = 0; I < 3; ++I)
            Ring(P + Up * (100 - I * 14), Right * (I % 2 ? 3.5 : 7), Up * 11, 3.1, I % 2 ? Gold : Iron, 12);

        auto Turn = [&](double Z, double Height, double Base, double Cap, Finish Metal) {
            M.Stem(P + Up * Z, P + Up * (Z + Height), Base, Cap, Metal, 8);
        };
        Turn(48, 16, 15, 4, Bronze);
        Turn(30, 20, 37, 13, Patina);
        Turn(28, 5, 37, 38, Gold);
        Turn(-33, 6, 26, 30, Bronze);
        Turn(-49, 17, 7, 28, Iron);
        Turn(-54, 6, 9, 11, Gold);
        Turn(-72, 19, 0, 8, Bronze);

        const double R[] = {25, 27, 31, 33};
        const double H[] = {-29, -16, 17, 30};
        const Finish Glass[] = {Finish(0xff5a12, .69, 0, 1.51), Finish(0xffab31, .61, 0, 2.68),
                                Finish(0xffdf7d, .62, 0, 3.01), Finish(0xff8d18, .67, 0, 2.25)};
        auto Spoke = [](int I) { return V(cos(I * UE_DOUBLE_PI / 4.), sin(I * UE_DOUBLE_PI / 4.), 0); };
        M.Patch(9, 4, [&](int I, int J) {
            const V Out = Spoke(I);
            return Mesh::PatchSample{P + Out * R[J] + Up * H[J], Out, Glass[J]};
        });
        for (int I = 0; I < 8; ++I)
        {
            const V Out = Spoke(I);
            const V A = P + Out * 26 - Up * 29, B = P + Out * 34 + Up * 29;
            const V Wing = (Up ^ Out) * 5;
            M.Stem(A, B, 2.3, 2.8, Iron, 5);
            M.Stem(B, P + Out * 13 + Up * 51, 2.7, 2, Bronze, 5);
            M.Tri(A - Wing, A + Wing, A + Up * 17 + Out * 4, Patina, Out);
            M.Tri(B - Wing * 1.4, B + Wing * 1.4, B - Up * 15, Bronze, Out);
        }
        const V Halo = P + V(-37, -27, 0), Along(-.59, .81, 0);
        Air.Glow(Halo, Along * 143, Up * 157, Finish(0xff681d, 1, 0, .34));
        Air.Glow(Halo, Along * 67, Up * 78, Finish(0xffb13e, 1, 0, .65));
    }

    void Pennant()
    {
        const uint32 Colors[] = {0x287279, 0x833845, 0x454282, 0x265b78, 0x295860, 0x723457, 0x534a82, 0x892e40};
        const Finish Silk(Colors[Bay], .97, 0, .16);
        const V P(316, 231, 366);
        const double Drop = 178 + 19 * (Bay % 4);
        auto At = [&](double I, double J) {
            const double U = 1. - I / 8., T = J / 12.;
            const double Fold = (3.4 + 2 * T) * cos(6 * U + T) + 2.7 * T * sin(10 * U - T) + 13. * T;
            const double Tip = Bay % 2 ? 43 * FMath::Abs(U) : 41 * (1 - FMath::Abs(U));
            return P + Face * Fold + Right * (40 * U - T * 5) - Up * (Drop * T + Tip * T * T);
        };
        M.Stem(P - Right * 48, P + Right * 48, 5, 5, Bronze);
        for (int S : {-1, 1})
        {
            const V End = P + Right * (S * 43);
            M.Stem(End, End - Face * 76, 4, 6, Iron, 6);
            Lozenge(End + Face * 5, Right * 6, Up * 12, Gold, 4);
        }
        M.Cloth(At, 16, 12, Silk.Woven(Grain::Satin));
        auto Band = [&](int I, int J, double W, double H, Finish Embroidery) {
            M.Quad(At(I, J) + Face, At(I + W, J) + Face, At(I + W, J + H) + Face,
                   At(I, J + H) + Face, Embroidery, Face);
        };
        for (int J = 0; J < 12; ++J)
        {
            Band(1, J, .62, 1, Bronze);
            Band(14, J, .62, 1, Bronze);
        }
        for (int I = 0; I < 16; ++I)
        {
            Band(I, 11, 1, .33, Bronze);
            Band(I, 0, 1, .44, Patina);
        }
        // An open sun, a downward spear and a bronze eye alternate between halls.
        const V Seal = P + Face * 14 - Up * 88;
        if (Bay % 3 == 0)
        {
            Ring(Seal, Right * 19, Up * 19, 4, Gold, 20);
            for (int I = 0; I < 8; ++I)
            {
                const double Angle = I * UE_DOUBLE_PI / 4.;
                const V Ray = Right * sin(Angle) + Up * cos(Angle);
                Lozenge(Seal + Ray * 23, (Ray ^ Face) * 3, Ray * (I % 4 == 0 ? 22 : 7), Bronze, 3);
            }
            Lozenge(Seal, Right * 6, Up * 12, Gold, 3);
        }
        else
        {
            Lozenge(Seal, Right * 22, Up * 47, Bronze, 8);
            Lozenge(Seal + Face * 7, Right * 15, Up * 36, Ink, 5);
            if (Bay % 3 == 1)
            {
                Lozenge(Seal + Face * 11, Right * 7, Up * 26, Gold, 5);
                Lozenge(Seal + Face * 14 + Up * 13, Right * 23, Up * 4, Bone, 4);
            }
            else
            {
                Ring(Seal + Face * 13, Right * 26, Up * 13, 3, Gold, 20);
                Lozenge(Seal + Face * 14, Right * 6, Up * 10, Frost, 4);
            }
        }
    }

    void Candle(V P, double H)
    {
        const V Tip = P + Up * H;
        M.Stem(P, Tip, 5, 4.4, Bone, 7);
        M.Stem(Tip - Up * 6, Tip, 5.1, 5.5, Bone.Shade(1.3), 7);
        M.Stem(Tip, Tip + Up * 2.5, .72, .54, Finish(0x442018), 6);
        Air.Burn(Tip + Up * 1.6, Right * 5.7, Up * 17., Mesh::Fuel::Wick, H + P.Y * .071);
        const bool Near = P.X < 0;
        Air.Glow(Tip + Face * 4 + Up * 4, Right * (Near ? 21 : 30), Up * (Near ? 24 : 34),
                 Finish(0xff9138, 1, 0, Near ? .39 : .71));
    }

    void Memorial()
    {
        const V P(296, Axis, 0);
        M.Block(P + Up * 4, {51, 135, 8}, Basalt);
        M.Block(P + Up * 12, {49, 132, 3}, Lip);
        M.Block(P + Up * 36, {40, 126, 22}, Slate);
        M.Block(P + Up * 59, {49, 132, 4}, Patina);
        M.Block(P + Up * 65, {54, 136, 4}, Lip);
        const V Tomb = P + Face * 41 + Up * 36;
        for (int I = -2; I <= 2; ++I)
        {
            const V Here = Tomb + Right * (48 * I);
            M.Block(Here, {1, 21, 16}, Basalt);
            Ring(Here + Face * 2, Right * 13, Up * 14, 3, Bronze, 12);
            Lozenge(Here + Face * 5, Right * 8, Up * 15, Patina, 5);
            if (I == 0)
                Lozenge(Here + Face * 9, Right * 4, Up * 8, Frost, 2);
        }
        const V Slab = P + Up * 68;
        if (Bay % 2)
        {
            // A weathered shield leans against the bier with the spear
            // heads below the main shafts of window light.
            const V Boss = P + V(-69, -42, 51);
            for (int S : {-1, 1})
            {
                const V Foot = Boss + V(22, -43. * S, -54), Head = Boss + V(23, 61. * S, 80);
                const V Along = (Head - Foot).GetSafeNormal();
                M.Stem(Foot, Head, 3.5, 3, Finish(0x613c2a), 6);
                M.Stem(Head - Along * 8, Head, 5, 4, Bronze, 6);
                Lozenge(Head + Along * 13, (Along ^ Face) * 10, Along * 23, Lip, 6);
            }
            M.Stem(Boss - Face * 3, Boss + Face * 6, 54, 50, Iron, 24);
            Ring(Boss + Face * 6, Right * 51, Up * 51, 7, Bronze);
            Ring(Boss + Face * 6, Right * 32, Up * 32, 3, Patina, 20);
            Lozenge(Boss + Face * 7, Right * 15, Up * 40, Gold, 9);
            Lozenge(Boss + Face * 8, Right * 34, Up * 14, Bronze, 13);
            Lozenge(Boss + Face * 20, Right * 7, Up * 10, Frost, 3);
        }
        else
        {
            // A small sentinel of the same order in a round bronze setting.
            const V Crest = Slab + V(-7, -29, 42);
            M.Block(Crest - Face * 14 - Up * 27, {10, 34, 16}, Basalt);
            M.Block(Crest - Face * 7 - Up * 39, {17, 39, 4}, Patina);
            M.Stem(Crest - Face * 6, Crest + Face * 7, 45, 41, Patina, 24);
            Ring(Crest + Face * 8, Right * 42, Up * 42, 5, Bronze);
            for (int I = 0; I < 8; ++I)
            {
                const double A = I * UE_DOUBLE_PI / 4.;
                const V Ray = Up * cos(A) + Right * sin(A);
                Lozenge(Crest + Face * 9 + Ray * 21, (Ray ^ Face) * 8, Ray * 14, Gold, 4);
            }
            Lozenge(Crest + Face * 10, Right * 14, Up * 22, Bronze, 8);
            Lozenge(Crest + Face * 18, Right * 8, Up * 13, Bone, 4);
        }
        for (int I = 0; I < 5; ++I)
        {
            const double Y = I < 3 ? 61 + I * 19 : -120 + (I - 3) * 18;
            Candle(Slab + V(Pick(-34, -8), Y, 0), Pick(14, 39));
        }
    }

    // Low stones and a few offerings, entirely below the walkway sightline.
    void Verge()
    {
        // Extend the stone down below the paving so the near cut still
        // reads as masonry at the bottom of the frame with the HUD hidden.
        M.Block({-452, 0, -106.25}, {9, 280, 80}, Basalt.Shade(.35));
        M.Block({-454, 0, -33.25}, {11, 280, 7}, Patina.Shade(.26));
        M.Block({-398, 0, 0}, {67, 280, 5}, Basalt);
        M.Block({-337, 0, 4}, {5, 280, 4}, Patina);
        for (int I = 0; I < 7; ++I)
        {
            const V P(-401, -240 + I * 80, 5);
            M.Block(P, {58, 39, Pick(5, 13)}, Slate.Shade(Pick(.45, .76)));
        }
        const int Sign = Bay % 2 ? -1 : 1;
        for (int I = 0; I < 13; ++I)
        {
            const V P(Pick(-318, -250), Sign * Pick(-185, 63), -3);
            const double Width = Pick(4, 14);
            M.Stem(P, P + V(Pick(-5, 5), 2, Width * Pick(.52, 1.1)), Width, Width * .61, Slate.Shade(Pick(.42, .89)), 5);
        }
        if (Bay % 3 != 2)
        {
            Candle({-299, 166. * Sign, -3}, 17);
            Candle({-318, 144. * Sign, -3}, 11);
        }
    }
};
} // namespace

void Cloister(Mesh &Stone, Mesh &Mist, int Variant)
{
    const int Bay = (Variant % 8 + 8) % 8;
    Gallery G{Stone, Mist, Bay, FRandomStream(2029 + 913 * Bay)};
    G.Road();
    G.Wall();
    G.Beyond();
    G.Tracery();
    G.Moulding();
    G.Column();
    G.Lantern();
    G.Pennant();
    G.Memorial();
    G.Verge();
}
} // namespace Meadow

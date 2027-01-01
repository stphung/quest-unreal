#pragma once

#include "QuestLandscape.h"
#include "QuestTerrainArt.h"
#include "Forging.h"

namespace Meadow::Country
{
inline constexpr double Circle = UE_DOUBLE_PI * 2.;
inline const V Up(0., 0., 1.), Front(-1., 0., 0.), Right(0., 1., 0.);
inline const Finish Brass(0xc0894a, .61, .34), Steel(0x354055, .57, .26), Bark(0x543637), Bone(0xceab85);
inline const Finish Flame(0xff8426, .86, 0, 1.9), ArcLight(0x8be4ff, .81, 0, 1.18);
inline Finish Mix(Finish A, Finish B, double T)
{
    return Terra::Blend(A, B, T);
}

// The same mineral pairs paint the fixed outcrops and the Niagara meshes.
struct CrystalPaint
{
    Finish Body, Shine;
};
inline const CrystalPaint Minerals[] = {
    {{Grain::Rock, 0x30273f, -1, 0, .035}, {Grain::Crystal, 0xea6182, .18, 0, 1.08}},
    {{Grain::Rock, 0x2b2d50, -1, 0, .035}, {Grain::Crystal, 0x7ce9f7, .18, 0, .94}},
    {{Grain::Rock, 0x3c1e46, -1, 0, .035}, {Grain::Crystal, 0xff4146, .18, 0, 1.43}},
    {{Grain::Rock, 0x40213d}, {Grain::Crystal, 0xc86464, .18, 0, .76}},
    {{Grain::Crystal, 0x5097ae, .22, 0, .097}, {Grain::Crystal, 0x75ece4, .14, 0, .55}},
    {{Grain::Bark, 0x3c2533, -1, 0, .035}, {Grain::Crystal, 0xdf6f36, .18, 0, .81}}};
inline const CrystalPaint &Mineral(CrystalCut Cut)
{
    return Minerals[int32(Cut == CrystalCut::LargeRoot ? CrystalCut::Root : Cut)];
}

inline const Finish ShoalDye(0x174963, .81, 0, .44);

// Three turns of the fold over fifteen pages give five distinct curls.
// The Niagara renderer rotates local +Y along the radius of the ring.
inline void ArchivePage(Mesh &Paper, int Curl)
{
    const double A = Circle * Curl / 15.;
    const Finish Vellum(Grain::Rawhide, 0xe9d6ac, .83, 0., .39), Ink(Grain::Rawhide, 0x655166);
    auto Leaf = [&](double U, double T) {
        return Right * T + Up * U +
               Front * (2.97 * sin(.13 * T + 3. * A) + .27 * U * cos(A * 3.));
    };
    Paper.Patch(3, 8, [&](int J, int K) -> Mesh::PatchSample {
        return {Leaf((J - 1) * 13., (K - 3.5) * 5.), Front,
                Vellum.Shade(.88 + .17 * cos(1.1 * K + 3. * A))};
    });
    for (int J = 0; J < 3; ++J)
    {
        const double Baseline = -8. + J * 4.;
        const double End = J == 2 ? 1.7 : 7.9;
        Paper.Quad(Leaf(-8., Baseline) + Front, Leaf(End, Baseline) + Front,
                  Leaf(End, Baseline + 1.4) + Front, Leaf(-8., Baseline + 1.4) + Front, Ink, Front);
    }
    const V Seal = Leaf(3., 9.) + Front * 2.;
    Paper.Quad(Seal - Right * 4., Seal + Up * 3., Seal + Right * 4., Seal - Up * 3.,
              Finish(Grain::Rawhide, 0x8b3948), Front);
}

struct Scene
{
    Mesh &Ground, &Vista, &Dust, &Mist;
    const int Zone, Sub;
    FRandomStream Rng;
    bool Around = false; // For a scene, with the sky behind the camera too.
    DriftCue *Weather = nullptr;
    double Pick(double Low, double High) const
    {
        return FMath::Lerp(Low, High, double(Rng.FRand()));
    }

    void Light(V P, double W, double H, uint32 Tint, double Strength, double Lean = 0.)
    {
        // Distant glows behind a face or weapon should give the silhouette
        // air without flattening the planes around the actual point of impact.
        const double Central = 1. - FMath::SmoothStep(.05, .19, FMath::Abs(P.Y) / (1550. + P.X));
        const double Recede = FMath::SmoothStep(170., 881., P.X);
        Mist.Glow(P, Right * W, Up * H + Right * Lean,
                  Finish(Tint, 1., 0., Strength * (1. - .32 * Central * Recede)));
    }

    // The stage is 15.5 m from the lens. Rise slightly towards the edges
    // to frame the fighters. Leave a quieter band at eye height.
    void Sky(uint32 Horizon, uint32 Zenith, double Gain = .64, double Depth = 4920., double HalfWidth = 0.)
    {
        // Continuous sky wash with a warm horizon on the key-light side.
        // Shared samples prevent banding across low-contrast cloud layers.
        // A far sky goes on well above the usual picture, for a lens near the ground.
        const int HalfColumns = FMath::Max(9, FMath::CeilToInt(HalfWidth / 431.));
        Vista.Patch(2 * HalfColumns + 1, Depth > 2000. ? 47 : 29, [&](int I, int J) -> Mesh::PatchSample {
            const V P(Depth, (HalfColumns - I) * 431., -1350. + J * 86.);
            const double T = FMath::SmoothStep(-398., 672., P.Z + 54. * sin(P.Y * .0037));
            const double Haze = exp(-FMath::Square((P.Y - 931.) / 1517.) - FMath::Square((P.Z - 154.) / 682.));
            Finish Dye = Mix(Horizon, Zenith, T);
            Dye.Glow = Gain;
            return {P, Front, Dye.Shade(.81 + .24 * Haze + .054 * sin(P.Y * .0016 + P.Z * .003))};
        });
    }

    // Keep some knife-edge peaks on the horizon, but blend the light over
    // their flanks. A separate snow lip gives the cap a sharp lower edge.
    void Ridge(double X, double Height, double Range, Finish Low, Finish High, double IceLine = 1.e5,
               double Shoulder = 0.)
    {
        constexpr int N = 289;
        struct Spur
        {
            double Fold, Summit, Cap;
            V Band[5];
        };
        TArray<Spur> RangeData;
        RangeData.SetNum(N);
        const double Phase = Pick(0., Circle);
        const double Span = (1550. + X) * .45;
        const double Drift = Pick(-1., 1.);
        bool Snow = false;
        for (int I = 0; I < N; ++I)
        {
            const double U = (I - 144.) / 144.;
            const double R = U * (8.7 + Drift) + Phase + .47 * sin(5. * U + Phase);
            Spur &S = RangeData[I];
            S.Fold = sin(R * 1.66) + .4 * cos(R * 3.1) + .22 * sin(R * 5.9 + Phase);
            const double Shelf = .19 * sin(R * 1.43 + Phase) - .17 * cos(.44 * R);
            const double Wave = .62 * cos(R + Drift) + .34 * S.Fold + .052 * sin(11. * R) + Shelf;
            const double Valley = .27 * exp(-FMath::Square((U - .04) * 3.6));
            S.Summit = Height + Range * (Wave + .43 * FMath::Abs(U) - Valley + Pick(-.021, .021));
            // Wind scours the exposed ridges. Narrow tongues of snow
            // reach much farther down the shadowed gullies than the crags.
            const double Hollow = .5 - .5 * cos(R * 6.1 + .92 * sin(R * 4.7));
            const double Gully = FMath::Square(.5 + .5 * sin(12. * R + .71 * sin(9. * R)));
            const double Ice = S.Summit - IceLine + Range * (.17 * sin(R * 5.7) + Pick(-.07, .07));
            const double Lip = .043 + .242 * Hollow + .32 * Gully;
            const double Scour = .8 + .18 * sin(23. * R) + .11 * cos(41. * R);
            S.Cap = FMath::Clamp(Ice * .64, 0., Lip * Range + 4.) * Scour;
            Snow = Snow || S.Cap > 1.;
        }
        auto At = [&](int I) -> const Spur & { return RangeData[FMath::Clamp(I, 0, N - 1)]; };
        for (int I = 0; I < N; ++I)
        {
            Spur &S = RangeData[I];
            // A wide lens can see beyond the battle view. Continue the
            // flanks without moving any peak behind the fighters.
            const double U = (I - 144.) / 144.;
            const double Extra = FMath::Sign(U) * Shoulder * FMath::SmoothStep(.78, 1., FMath::Abs(U));
            const double F = S.Fold, Y = (I - 144.) * Span / 144. + Extra;
            const double Top = .42 * S.Summit + .23 * (At(I - 1).Summit + At(I + 1).Summit) +
                               .06 * (At(I - 2).Summit + At(I + 2).Summit);
            const double Ice = .7 * S.Cap + .15 * (At(I - 1).Cap + At(I + 1).Cap);
            S.Band[0] = V(X + F * 39., Y, Top);
            S.Band[1] = S.Band[0] + V(-32. - Ice * .54, .8 * F + Ice * Drift * .06, -Ice - 5.);
            S.Band[2] = S.Band[1] + V(-55. + F * 12., Drift * 17. - F * 9., -.55 * Range - 64. + F * 14.);
            S.Band[3] = S.Band[2] + V(-144. + F * 28., Drift * 26. + F * 5., -.78 * Range - 79.);
            S.Band[4] = V(S.Band[3].X - 29., S.Band[3].Y, -1024.);
        }
        auto Paint = [&](int I, int J, bool Cap) -> Mesh::PatchSample {
            const Spur &S = At(I);
            const V Along = At(I + 2).Band[J] - At(I - 2).Band[J];
            const V Down = Cap ? S.Band[1] - S.Band[0]
                               : S.Band[FMath::Min(J + 1, 4)] - S.Band[FMath::Max(J - 1, 0)];
            const V Normal = ((Along ^ Down).GetSafeNormal() + Front * .37 + Up * .14).GetSafeNormal();
            // Long troughs of the earth pigment run diagonally down the
            // slope, across several columns rather than a single triangle.
            const double Flank = FMath::Clamp((At(I - 3).Summit - At(I + 3).Summit) / Range, -.31, .31);
            const double Sweep = .084 * sin(.19 * I + .66 * J + Phase) + .056 * cos(.37 * I - J) +
                                 .031 * sin(.78 * I + 1.31 * J);
            Finish Dye = Mix(High, Low, FMath::Clamp(.21 * J + .1 - .13 * S.Fold, .0, .99));
            if (Snow)
                Dye.RepeatScale = .24f;
            if (Cap)
            {
                const double Lit = .69 + .56 * Flank + .081 * cos(.77 * I + .51 * J);
                const double Cover = FMath::SmoothStep(.0, 5., S.Cap);
                Dye = Mix(Dye, Finish(Grain::Snow, 0xe0f4ff, -1, 0., .29), Lit * Cover);
                // Assign only the upper strip. Patch splits the two materials
                // where the snow thins out, keeping the shared silhouette.
                if (Cover > .5)
                    Dye = Dye.As(Grain::Snow);
            }
            else if (Snow && J == 1)
            {
                const double Scree = .5 + .5 * cos(I * 1.73 + Phase);
                const double Gully = .5 - .5 * cos(I * .47 + Phase + .66 * sin(I * .33));
                const double Frost = FMath::Square(Gully * Scree) * FMath::SmoothStep(3., 31., S.Cap);
                Dye = Mix(Dye, 0xc9dfed, .19 * Frost).Shade(.83 + .21 * Gully + .11 * Scree);
            }
            return {S.Band[J], Normal, Dye.Shade(1. + (.63 * Flank + Sweep) * (J > 2 ? .43 : 1.))};
        };
        const int First = Vista.FirstVertex();
        if (Snow)
            Vista.Patch(N, 2, [&](int I, int J) { return Paint(I, J, true); });
        Vista.Patch(N, Snow ? 4 : 5, [&](int I, int J) { return Paint(I, J + int(Snow), false); });
        // Carry the bedding planes across the snow line. The chalk and
        // scree follow the fold in the cliff instead of a vertical grid.
        if (Snow)
            Vista.Pattern(First, [&](int, V P) {
                const double Fold = sin(.021 * P.Y + Phase) + .41 * cos(.047 * P.Y + .013 * P.X);
                return V(P.X, P.Y + .39 * P.Z + 15. * Fold, P.Z - .23 * P.Y + 32. * Fold);
            });
    }

    // Weathered material below the fighting line. Flatter near the centre,
    // then sloped banks, broken edge stones and small flecks of the same rock.
    void Path(Finish Earth, Finish Rock, bool Paved = false, bool Scatter = true)
    {
        Ground.Block({0, 0, -43}, {498, 1490, 35}, Rock.Shade(.65));
        auto Point = [&](int I, int J) {
            const double Rim = FMath::SmoothStep(2., 7., FMath::Abs(double(I)));
            return V(I * 58. + (Paved ? 0. : 9. * sin(1.7 * J + 3.3 * I)),
                     J * 91. + (I % 2 ? 36. : 0.) + (Paved ? 0. : 14. * cos(2.3 * J + I)),
                     -3. + (Paved ? 0. : Rim * (12. + 9. * sin(1.7 * I + .33 * J) + 5. * cos(I + .74 * J))));
        };
        for (int I = -8; I < 8; ++I)
            for (int J = -15; J < 15; ++J)
            {
                V A = Point(I, J), B = Point(I + 1, J), C = Point(I + 1, J + 1), D = Point(I, J + 1);
                const double Edge = FMath::SmoothStep(1.5, 6.5, FMath::Abs(I + .5));
                const double Border = FMath::SmoothStep(231., 592., FMath::Abs(A.Y));
                const double Wear = Pick(Paved ? .85 : .92, 1.048);
                const double Shade = (1. - .28 * Edge - .18 * Border) * Wear;
                const Finish Dye = Mix(Earth, Rock, .72 * Edge).Shade(Shade);
                if (Paved)
                {
                    const V Top(A.X + 29., A.Y + 45.5, -3.);
                    Terra::Paver(Ground, Top, 28.67, 45.08, Dye);
                }
                else
                {
                    // Soil runs across the cell boundaries. Let the visible
                    // track follow a shallow curve where it meets each bank.
                    auto Soil = [&](V P) {
                        const double Width = FMath::Abs(P.X + 12. * sin(.012 * P.Y));
                        const double Margin = FMath::SmoothStep(83., 301., Width);
                        const double Mottle = .94 + .073 * sin(.026 * P.X + P.Y * .017) +
                                              .042 * cos(P.Y * .032 - P.X * .018);
                        const double Side = .18 * FMath::SmoothStep(231., 592., FMath::Abs(P.Y));
                        return Mix(Earth, Rock, Margin * .72).Shade(Mottle * (1. - .31 * Margin - Side));
                    };
                    Ground.Turf(A, D, C, B, Soil);
                }
            }
        for (int I = 0; I < 240; ++I)
        {
            double X = Pick(-249., 316.), Y = Pick(-738., 738.);
            double S = Pick(.9, 4.7) * (FMath::Abs(X) > 152. ? 1.76 : 1.);
            double Z = -2.65 + (Paved ? 0. : FMath::SmoothStep(116., 396., FMath::Abs(X)) * 14.);
            V A(X, Y, Z);
            // Thin, broken strokes in the direction of traffic.
            const V L(0., S * Pick(1.3, 3.6), 0.);
            const Finish Mark = Mix(Earth, Rock, .43).Shade(Pick(.51, 1.19));
            const double Group = sin(.037 * X + .012 * Y) + .46 * cos(.027 * Y);
            if ((Paved && I % 3) || (FMath::Abs(X) < 105. && Group < .26))
                continue;
            if (FMath::Abs(X) < 144.)
                Ground.Quad(A - L, A + V(-S, 0, .11 * S), A + L, A + V(.8 * S, .3 * S, .09 * S), Mark, Up);
            else
                Terra::Outcrop(Ground, A - Up * (.57 * S), V(S, 1.56 * S, .78 * S), Mark);
        }
        if (!Scatter)
            return;
        for (int S : {-1, 1})
        {
            for (int I = 0; I < 25; ++I)
            {
                double Y = Pick(-778, 778), W = Pick(14., 47.);
                if (S < 0 && FMath::Abs(Y) < 308.)
                    W *= .6;
                V At(S * Pick(214., 337.), Y, (Paved ? -12. : 2.) - W * .35);
                Stone(Ground, At, W, Rock.Shade(Pick(.66, 1.17)));
            }
        }
    }

    void Stone(Mesh &M, V P, double W, Finish Paint, double Stretch = 1.)
    {
        Terra::Outcrop(M, P, V(W, W * 1.32, W * Stretch), Paint);
    }

    // Bent rock strata share their contour samples. The slopes can catch a
    // broad wash of light while the ridgeline keeps its hooked silhouette.
    void Bluff(V P, double W, double H, double Lean, Finish Base, Finish Rim, bool Ice)
    {
        constexpr int Sides = 32, Rows = 11;
        constexpr double Level[Rows] = {0., .18, .33, .39, .54, .69, .76, .85, .92, .974, 1.};
        const double Seed = Pick(.2, 6.2);
        // A sloping summit catches the light on one side. Keep the glacial
        // spurs close to the axis of their separate snow cornices.
        const double Pitch = Ice ? .08 : .22 * FMath::SmoothStep(.53, 1.2, H / W);
        const V Peak = V(.37 * W, Lean, H) + V(.31 * W * cos(Seed), W * sin(Seed * 1.33),
                                                .11 * H * (.61 + .39 * sin(Seed))) * Pitch;
        const double Sweep = Ice ? .05 : (.23 + .10 * cos(Seed * 2.)) * FMath::SmoothStep(.45, 1.1, H / W);
        const bool Reef = Zone == 8 || Zone == 24;
        const bool Quiet = Zone == 24;
        // Salt terraces take broad, tilted steps up the wall. Sampling the
        // same rings for the lip and the bluff keeps the shadow tucked in.
        auto Terrace = [&](int J, double A) {
            const double Split = sin(3. * A + Seed + .31 * J);
            const double Chip = .038 * sin(7. * A + .79 * J - Seed);
            const double Shelf = J == 3 || J == 6 ? .088 : J == 4 || J == 7 ? -.071 : 0.;
            return 1. + Shelf * (.79 + .5 * Split) + Chip + .041 * Split;
        };
        V Ring[Rows][Sides];
        double Vein[Sides];
        for (int I = 0; I < Sides; ++I)
        {
            const double A = I * Circle / Sides;
            const double C = cos(A), S = sin(A), Twist = sin(A * 4.);
            const double Cut = .11 * sin(A * 3. + Seed) + .057 * cos(A * 7. - Seed) + .013 * cos(A * 11. + Seed);
            const double Tilt = .27 * sin(A + Seed) + .08 * cos(A * 3. + Seed) + .046 * cos(A * 9.);
            Vein[I] = .56 + .32 * sin(5. * A + Seed * 2.) + .12 * sin(9. * A - Seed);
            for (int J = 0; J < Rows - 1; ++J)
            {
                const double T = Level[J];
                const double Shoulder = 1. - FMath::SmoothStep(.73, 1., T);
                const double Section = 1. - .33 * T - .16 * FMath::SmoothStep(.59, .94, T);
                const double Roof = FMath::Max(0., (T - .85) / .15);
                const double Roll = sqrt(1. - Roof * Roof) * (1. - Sweep * Roof);
                const double Footprint =
                    W * (1. + Cut) * Roll * (Section + .054 * sin(T * 11. + .73 * Twist + Seed));
                const double R = Reef ? Footprint * Terrace(J, A) : Footprint;
                double Z = H * (T + .13 * Tilt * T * Shoulder) + .22 * W * (Cut + Tilt) * sin(T * UE_DOUBLE_PI);
                if (Reef)
                    Z += W * (.15 * S + .061 * sin(2. * A + Seed)) * sin(UE_DOUBLE_PI * T);
                const V Bow = (Peak - V(W * .37, Lean, H)) * FMath::SmoothStep(.47, 1., T);
                Ring[J][I] = P + V(R * C + W * .37 * T, 1.24 * R * S + Lean * T, Z) + Bow;
            }
            Ring[Rows - 1][I] = P + Peak;
        }
        Vista.Patch(Sides + 1, Rows, [&](int Column, int J) -> Mesh::PatchSample {
            const int I = Column % Sides;
            const double T = Level[J];
            V Normal = Up;
            if (J < Rows - 1)
            {
                const V Around = Ring[J][(I + 1) % Sides] - Ring[J][(I + Sides - 1) % Sides];
                const V Rise = Ring[J + 1][I] - Ring[FMath::Max(0, J - 1)][I];
                Normal = ((Around ^ Rise).GetSafeNormal() + Up * (.05 + .12 * T)).GetSafeNormal();
            }
            // Trace two narrow strata, with lighter tips on glacial rock.
            double Coat = (Ice ? .35 : .15) * Vein[I] + T * .23;
            if (J == 3 || J == 6)
                Coat += .075 + Vein[I] * .12;
            if (J == 8 || J == 9)
                Coat += Vein[I] * (J == 8 ? .19 : .11);
            if (Ice && J >= 8)
                Coat = J == 8 ? .61 : .87;
            // A long cut crosses several strata. Keep a single broad
            // shadow down the flank, softening it into the distant air.
            const double Cut = sin(.59 * I + Seed + .18 * J) + .47 * cos(.98 * I - Seed);
            const double Facet = FMath::SmoothStep(-.18, .24, Cut) - .5;
            const double Nearby = 1. - FMath::SmoothStep(610., 1830., P.X);
            const double Wash = ((Vein[I] - .5) * .18 + .28 * Facet * Nearby) * (1. - T * T);
            Finish Rock = Mix(Base, Rim, Coat).Shade(1. + Wash);
            // The highlands keep a matte stone face under a point light.
            // Save sharp reflections for the material in the seams.
            if (Reef)
            {
                const double Fracture = .5 + .5 * sin(I * 6. * Circle / Sides + Seed + .13 * J);
                const double Deposits = Vein[I] * .68 + Fracture * .32;
                const double High = J == 3 || J == 6 ? .25 : J == 8 ? .16 : 0.;
                const double Light = .52 + .32 * T + .21 * Deposits;
                const double Fog = FMath::SmoothStep(896., 1790., P.X);
                Finish VeinColor(Quiet ? 0x7e7798 : 0x48a2a8, .94, 0., Quiet ? .26 : .4);
                Rock = Mix(Rock, VeinColor, .074 + High * Deposits + .14 * Fog);
                Rock = Rock.Shade(Light * (J == 4 || J == 7 ? .83 : 1.));
            }
            if (Base.Kind != Grain::Ice)
                Rock.Roughness = Ice ? .86f : .938f;
            Rock.Metal *= .13f;
            return {Ring[J][I], Normal, Rock};
        });
        if (!Reef)
            return;
        // Mineral seams break into shorter fragments as the wall bends.
        // Keep the middle of the combat lane quieter than its outer edges.
        for (int J : {3, 6, 8})
        {
            const double Exposure = FMath::SmoothStep(116., 799., FMath::Abs(P.Y));
            const double Width = (J == 6 ? 6.7 : 4.8) * (.61 + .44 * Exposure);
            Vista.Patch(19, 4, [&](int K, int Line) -> Mesh::PatchSample {
                const int I = K + 7;
                const V Edge = Ring[J][I];
                const V N = ((Ring[J][I + 1] - Ring[J][I - 1]) ^
                             (Ring[J + 1][I] - Ring[J - 1][I])).GetSafeNormal();
                const double Gap = FMath::SmoothStep(.16, .62, Vein[I]);
                const double T = (Line - 1.6) * Width * (.23 + .77 * Gap);
                const double Carve = Line == 1 || Line == 2 ? 3.3 : -.56;
                const V Bend = Edge + Up * T + N * (Carve * Gap);
                const double Sheen = (Line == 2 ? .67 : Line == 1 ? .23 : .02) * (.45 + Exposure * .55);
                const Finish Lip(Quiet ? 0x9c91b5 : 0x60a6ac, .8, 0., Quiet ? .15 : .27);
                return {Bend, (N + Up * (Line == 2 ? .46 : -.2)).GetSafeNormal(),
                        Mix(Base, Lip, Sheen * Gap)};
            });
        }
    }

    // A narrow, distant shoot needs a curved silhouette but its underside
    // is never seen. Save the fully swept tubes for nearby roots and horns.
    void Shoot(Mesh &M, V Base, V Bend, V End, double Width, Finish Dye)
    {
        auto Center = [&](double T) { return Terra::BendPoint(Base, Bend, End, T); };
        Stroke(M, Center, Dye, Width, 8, true);
    }

    void Flurry(uint32 Tint, int Count, double Glow = .92)
    {
        if (Weather)
        {
            const FLinearColor Paint = DriftCue::Paint(Finish(Tint, 1, 0, Glow));
            if (!Weather->FirstCount)
            {
                Weather->Layer = DriftLayer::Flurry;
                Weather->Seed = Rng.GetCurrentSeed();
                Weather->FirstCount = Count;
                Weather->First = Paint;
            }
            else
            {
                check(!Weather->SecondCount);
                Weather->SecondCount = Count;
                Weather->Second = Paint;
            }
            check(Weather->FirstCount + Weather->SecondCount <= 512);
            // The next brush stroke shares this stream, even for hidden slots.
            for (int I = 0; I < Count * 4; ++I)
                Rng.GetUnsignedInt();
            return;
        }

        // Cinematic sets bake the diamonds into their own scenery.
        for (int I = 0; I < Count; ++I)
        {
            V P(Pick(-140, 1250), Pick(-820, 820), Pick(29., 449.));
            const double Size = Pick(.57, 1.86);
            if (FMath::Abs(P.Y) < 216. && P.Z < 256. && I % 4)
                continue;
            Dust.Quad(P - Right * Size, P + Up * Size, P + Right * Size, P - Up * Size,
                      Finish(Tint, 1., 0., Glow), Front);
        }
    }

    void Halo(Mesh &M, V Center, double Radius, double Gauge, Finish Edge, double Start = 0.,
              double Arc = Circle)
    {
        const int Count = FMath::Max(18, int(Arc * FMath::Sqrt(Radius) * 1.35));
        for (int I = 0; I < Count; ++I)
        {
            double A = Start + Arc * I / Count, B = Start + Arc * (I + 1) / Count;
            V U(0., cos(A), sin(A)), W(0., cos(B), sin(B));
            M.Quad(Center + U * (Radius - Gauge), Center + U * (Radius + Gauge),
                   Center + W * (Radius + Gauge), Center + W * (Radius - Gauge), Edge, Front);
        }
    }

    void Disc(V Center, double R, uint32 Color)
    {
        Vista.Oval(Center, V(.13, 1, 1) * R, Finish(Color, 1, 0, 2.8), 40, true);
        Light(Center + Front * R, R * 5., R * 5., Color, .36);
        Light(Center + Front * R, R * 2., R * 2., Color, .75);
    }

    // Hanging fabric is sampled left to right, top to bottom. Keep the
    // weave on the uncut bolt so a fold bends both the light and the dye.
    template <typename Shape>
    void Drape(Shape Point, int Width, int Height, double Span, double Drop, Finish Dye)
    {
        const int First = Ground.FirstVertex();
        Ground.Patch(Width + 1, Height + 1, [&](int I, int J) -> Mesh::PatchSample {
            const double T = double(I) / Width, U = double(J) / Height;
            const V Across = Point(T + .001, U) - Point(T - .001, U);
            const V Down = Point(T, U + .001) - Point(T, U - .001);
            return {Point(T, U), (Across ^ Down).GetSafeNormal(), Dye};
        });
        Ground.Pattern(First, [&](int K, V) {
            return V(0., Span * (K % (Width + 1)) / Width, -Drop * (K / (Width + 1)) / Height);
        });
    }

    void Standard(V P, double H, Finish Cloth, bool Tattered, Finish Pole = Bark,
                  Finish Trim = Brass, Finish Foot = Steel)
    {
        const double S = H / 184.;
        const V Tip = P + Up * H;
        Ground.Stem(P - Up * 20, Tip, 5 * S, 3 * S, Pole, 14);
        Ground.Stem(Tip - Up * 4 * S, Tip + Up * 13 * S, 7 * S, 5 * S, Trim, 12);
        Ground.HornCurve(Tip + Up * 11 * S, Tip + Up * 28 * S, Tip + Up * 43 * S, 6 * S, Trim);
        auto Fabric = [=](double X, double Y) {
            const double F = Y / 18., C = X / 10.;
            const double Tear = Tattered ? (7 * sin(X * 1.4) - 13 * cos(.7 * X)) : 19 * sin(C * UE_DOUBLE_PI);
            return Tip + V(sin(9 * C + 3 * F) * 4.7 - 2., 1. + 75 * C + 3 * sin(F * 6. + C * 8.),
                           -7. - F * (44. + Tear) + 5 * sin(C * 7.)) * S;
        };
        const Finish Canvas = Cloth.Woven(Grain::Canvas, 1, Tattered ? .6f : .1f).Shade(1.23);
        if (Pole.Kind == Grain::Wood)
        {
            auto Flag = [&](double T, double U) { return Fabric(10. * T, 18. * U); };
            Drape(Flag, 40, 26, 75. * S, 63. * S, Canvas);
            const Finish Braid = Finish(0xffc967, .72, 0., .12).Woven(Grain::Braid);
            if (Zone == 9 || Zone == 10)
                Stroke(Ground, [&](double T) { return Flag(T, .078) + Front; }, Braid, 1.1 * S, 38);
            for (double U : {.899, .965})
                Stroke(Ground, [&](double T) { return Flag(T, U) + Front; }, Braid, .72 * S, 38);
            for (int K : {0, 1})
                Stroke(Ground, [&](double U) { return Flag(.036 + K * .925, U) + Front; }, Braid, S, 28);
        }
        else
            Ground.Cloth(Fabric, 10, 18, Canvas);
        // Woven border and twin chevrons follow the folds. Keep a few
        // missing stitches on flags still standing after a long siege.
        const Finish Gold = Finish(0xd99f48, .84, .12, .18).Woven(Grain::Braid);
        auto Stitch = [&](double X, double Y) { return Fabric(X, Y) + Front * S * 1.67; };
        if (Pole.Kind == Grain::Wood && Zone != 37)
        {
            for (double Y : {4., 7.2})
                for (int Side : {-1, 1})
                    Stroke(Ground, [&](double T) { return Stitch(5. + Side * T * 3., Y + T * 4.); }, Gold, 1.4 * S, 18);
        }
        else
        {
            for (int I = 0; I < 10; ++I)
            {
                if (Tattered && I == 7)
                    continue;
                Ground.Quad(Stitch(I, 1.), Stitch(I + 1, 1.), Stitch(I + 1, 1.93), Stitch(I, 1.93), Gold, Front);
            }
            for (int Side : {-1, 1})
                for (int J = 0; J < 3; ++J)
                {
                    const double X = 5. + Side * J, Y = 4. + 1.33 * J;
                    Ground.Quad(Stitch(X, Y), Stitch(X + Side, Y + 1.33), Stitch(X + Side, Y + 2.62),
                                Stitch(X, Y + 1.29), Gold, Front);
                    if (J < 2)
                        Ground.Quad(Stitch(X, Y + 3.2), Stitch(X + Side, Y + 4.53), Stitch(X + Side, Y + 5.54),
                                    Stitch(X, Y + 4.21), Gold.Shade(.87), Front);
                }
        }
        Ground.Stem(P - Up * 4., P + Up * (13. * S), 9. * S, 6. * S, Foot, 13);
        Ground.Stem(P + Up * (11. * S), P + Up * (15. * S), 7. * S, 7. * S, Trim, 13);
        Ground.Stem(Tip, Tip + Right * 89 * S, 3.8, 2.8, Trim, 12);
        for (int J : {0, 1, 2})
        {
            V At = Tip + Right * S * (6 + 29 * J);
            Ground.Stem(At - Up * 11 * S, At + Up * 4 * S, 3, 3, Trim);
        }
    }

    // The facets on a crystal are intentional. The cutting edge has a thin
    // second plane of luminous mineral, with cold paint under the bevel.
    static void Crystal(Mesh &M, V P, V Tip, double Radius, Finish Body, Finish Shine, bool Mirror = false)
    {
        V Direction = (Tip - P).GetSafeNormal();
        V A = (Direction ^ Front).GetSafeNormal(), B = Direction ^ A;
        const int Sides = Mirror ? 5 : 7;
        const double Twist = .23 + .26 * sin(.072 * P.Y + .047 * P.X);
        auto Out = [&](int K) {
            const double R = Circle * K / Sides + Twist;
            return (A * cos(R) + B * sin(R) * (Mirror ? .41 : .87)) * Radius;
        };
        auto Shoulder = [&](int K) {
            const double R = Circle * K / Sides + Twist;
            return FMath::Lerp(P, Tip, .724 + .049 * cos(3. * R) + .053 * sin(R + P.Z * .02)) + Out(K) * .87;
        };
        for (int I = 0; I < Sides; ++I)
        {
            const V L = Out(I), R = Out(I + 1), Mid = (L + R) * .5;
            const V C = Shoulder(I), D = Shoulder(I + 1);
            const V N = ((R - L) ^ Direction).GetSafeNormal();
            const Finish Face = Mix(Body, Shine, I % 2 ? .027 : .17).Shade(I % 3 ? .81 : 1.18);
            if (Radius > 18. && N.X < .11)
            {
                // Long changes of value inside the face and one cut edge
                // suggest mineral depth without an extra glass material.
                M.Patch(3, 4, [&](int K, int J) -> Mesh::PatchSample {
                    const double T = K == 0 ? 0. : K == 1 ? .13 : 1.;
                    const double Rise = J == 0 ? .0 : J == 1 ? .42 + .19 * T : J == 2 ? .76 + .11 * T : 1.;
                    const V Lower = FMath::Lerp(P + L, P + R, T);
                    const V Upper = FMath::Lerp(C, D, T);
                    const double Lightness = J == 0 ? .43 : J == 1 ? .89 : J == 2 ? .67 : 1.16;
                    const double Tint = (K == 0 ? .19 : .0) + (J == 3 ? .11 : .0);
                    return {FMath::Lerp(Lower, Upper, Rise), N, Mix(Face.Shade(Lightness), Shine, Tint)};
                });
                const V Edge = (D - C) * .061;
                M.Tri(C + N * .48, P + L + N * .53, C + Edge + N * .48, Mix(Face, Shine, .88), N);
                if (I % 2)
                {
                    const V Start = FMath::Lerp(C, P + L, .26) + N;
                    const V End = FMath::Lerp(D, P + R, .43) + N;
                    M.Tri(Start, End, Start - Direction * Radius * .18, Mix(Face, Shine, .28), N);
                    M.Tri(Start + Direction * Radius * .07, End, End + Direction * Radius * .04,
                          Mix(Face, Shine, .49), N);
                }
            }
            else
                M.Quad(P + L, P + R, D, C, Face, Mid);
            M.Tri(C, D, Tip, Mix(Body, Shine, I % 2 ? .63 : .21), Mid + Direction * Radius * .56);
            if (N.X < -.11)
                M.Tri(C + N * .41, C + (D - C) * .08 + N * .41, Tip, Shine, N);
        }
    }

    void Lightning(V P, V End)
    {
        V Last = P, Axis = (End - P).GetSafeNormal(), N = Front ^ Axis;
        for (int I = 1; I <= 13; ++I)
        {
            V Tip = FMath::Lerp(P, End, I / 13.) + N * (I == 13 ? 0. : Pick(-18., 18.));
            Vista.Stem(Last, Tip, 2.4, 1.6, Finish(0xafd9ff, 1, 0, 2.38), 6);
            if (I % 4 == 2)
            {
                V Branch = Tip + N * Pick(-41., 41.) + Axis * 36.;
                Vista.Stem(Tip, Branch, 1.6, .9, ArcLight, 5);
                Vista.Stem(Branch, Branch + Axis * 31., .9, .1, ArcLight, 5);
                Light(Tip + Front * 3., 86., 132., 0x69c4ff, .44);
            }
            Last = Tip;
        }
    }

    void Span(V A, V B, double Sag, bool Deck)
    {
        auto Point = [&](double T) { return FMath::Lerp(A, B, T) - Up * (Sag * sin(T * UE_DOUBLE_PI)); };
        const Finish Timber(Grain::Wood, 0x755041), Cable(Grain::Steel, 0x667389);
        const Finish Post(Grain::Wood, 0x543637), Rail(Grain::Cord, 0xc0894a), Cap(Grain::Bronze, 0xde9954);
        int Boards = FMath::Max(14, int((A - B).Length() / 31.));
        for (int I = 0; I < Boards; ++I)
        {
            V P = Point(double(I) / Boards), Q = Point((I + 1.) / Boards);
            if (Deck)
                Vista.Block((P + Q) * .5, V(43., (Q - P).Length() * .48, 5.),
                            Timber.Shade(Pick(.74, 1.12)),
                            FRotator(0, 0, -FMath::RadiansToDegrees(atan2(Q.Z - P.Z, Q.Y - P.Y))));
            for (int S : {-1, 1})
            {
                V Rise(S * 39., 0., 0.);
                V L = P + Rise, R = Q + Rise;
                Vista.Stem(L, R, 4, 4, Cable, 10, true);
                Vista.Stem(L + Up * 54, R + Up * 54, 2.6, 2.6, Rail, 10, true);
                if (I % 3 == 0)
                {
                    Vista.Stem(L - Up * 5, L + Up * 62, 5., 5., Post, 14, true);
                    for (double Height : {5., 48., 58.})
                        Vista.Stem(L + Up * Height, L + Up * (Height + 3.), 5.8, 5.8, Cap, 14, true);
                }
            }
        }
    }

    void TuftedBack(V Back, Finish Velvet, Finish Gilt, double Scale, double Height, double Slope)
    {
        // The upholstered back is pulled in at each brass tack, with diagonal seams.
        auto Cushion = [&](double Y, double Z) {
            const double A = (Y / 30. + Z / 44.) * UE_DOUBLE_PI;
            const double B = (Y / 30. - Z / 44.) * UE_DOUBLE_PI;
            const double Loft = FMath::Pow(FMath::Abs(sin(A) * sin(B)), .54);
            return Back + V(-3. - 9. * Loft + .00086 * Y * Y, Y, Z) * Scale;
        };
        Vista.Patch(65, 55, [&](int I, int J) -> Mesh::PatchSample {
            const double Y = (I - 32) * 2.5;
            const double Z = J / 54. * (Height - Slope * FMath::Abs(Y));
            const V Q = Cushion(Y, Z);
            const V DY = Cushion(Y + .5, Z) - Cushion(Y - .5, Z);
            const V DZ = Cushion(Y, Z + .5) - Cushion(Y, Z - .5);
            return {Q, (DZ ^ DY).GetSafeNormal(), Velvet.Shade(.21 + .043 * (Back.X - Q.X) / Scale)};
        });
        for (int J = 1; J < 7; ++J)
            for (int I = -4; I <= 4; ++I)
                if ((I + J) % 2 == 0 && 22. * J < Height - 22. - Slope * FMath::Abs(15. * I))
                    Vista.Oval(Cushion(15. * I, 22. * J) + Front * (5. * Scale), V(2. * Scale), Gilt, 8, true);
    }

    // One continuous round section for chain links, generator rims and echo rings.
    void Hoop(V Center, V Across, double Radius, double Gauge, int Steps, Finish Metal)
    {
        const V Axis = Across ^ Up;
        Vista.Patch(Steps + 1, 9, [&](int I, int J) -> Mesh::PatchSample {
            const double A = Circle * (I % Steps) / Steps, B = Circle * (J % 8) / 8.;
            const V Out = Across * cos(A) + Up * sin(A);
            const V N = Out * cos(B) + Axis * sin(B);
            return {Center + Out * Radius + N * Gauge, N, Metal};
        });
    }

    void SetGem(V P, double W, double H, Finish Paint, Finish Rim, Finish Edge, double Depth = 3.)
    {
        const V Corners[] = {Up * H, Right * W, -Up * H, -Right * W, Up * H};
        for (int I = 0; I < 4; ++I)
        {
            const V A = Corners[I], B = Corners[I + 1];
            Vista.Quad(P + A, P + B, P + B * .74 + Front * Depth, P + A * .74 + Front * Depth, I % 2 ? Rim : Edge, Front);
            Vista.Tri(P + A * .74 + Front * Depth, P + B * .74 + Front * Depth, P + Front * (W * .5 + Depth + 1.),
                      Paint.Shade(1. - .17 * I), Front);
        }
    }

    // Paired flutes and stepped collars tie the near ribs to their piers.
    void CarvedPiers(V P, double W, double H, Finish Paint, Finish Trim)
    {
        const double R = W * .115;
        for (int S : {-1, 1})
        {
            const V Axis = P + Right * (W * S);

            for (int I = 0; I < 6; ++I)
            {
                V B = Axis + Up * (H * I / 6.);
                Vista.Stem(B, B + Up * (H / 6. - .62), R * 1.37, R * 1.32, Paint.Shade(Pick(.77, 1.13)), 32, true);
            }
            for (double K : {.033, .124, .91, .974})
                Vista.Stem(Axis + Up * H * K, Axis + Up * (H * K + R * .41), R * 1.72, R * 1.83, Trim, 36, true);
            Vista.Stem(Axis + Front * R * 1.38 + Up * H * .16, Axis + Front * R * 1.38 + Up * H * .86, R * .088,
                       R * .088, Trim, 7);
            for (int K : {-3, -2, -1, 1, 2, 3})
            {
                const V N = Front * cos(K * .38) + Right * sin(K * .38);
                const V Rib = Axis + N * (R * 1.32);
                Vista.Stem(Rib + Up * (.16 * H), Rib + Up * (.91 * H), R * .14, R * .14, Paint.Shade(1.46), 10, true);
            }
            for (double Level : {.16, .88})
            {
                const V B = Axis + Up * (H * Level);
                Vista.Stem(B, B + Up * 4., R * 1.56, R * 1.52, Trim, 36, true);
                const V Lid = B + Up * (Level < .5 ? 4. : -7.);
                Vista.Stem(Lid, Lid + Up * 7., R * 1.57, R * 1.56, Paint.Shade(.56), 36, true);
                for (int K = -3; K <= 3; ++K)
                {
                    const V N = Front * cos(K * .38) + Right * sin(K * .38);
                    Vista.Oval(Lid + N * (R * 1.56) + Up * 3.5, V(2.55), Trim, 6, true);
                }
            }
        }
    }

    void WickFire(V Base, double Height, double Width, Finish Tint, double Draft, bool Candle = false)
    {
        const bool Spirit = Zone == 4 || Zone == 21 || Zone == 23;
        Mist.Burn(Base, Right * (Width * 1.92), Up * (Height * 1.26) + Right * (Width * .31 * cos(Draft)),
                  Candle ? Mesh::Fuel::Wick : Mesh::Fuel::Torch, Draft + Base.X * .017, 1., Spirit ? Tint.Color : FLinearColor::White);
    }

    void Vigil(V P, double Scale, Finish Stone, Finish LightSource, Finish Bowl = Brass)
    {
        V Neck = P + Up * Scale * 114.;
        auto Vary = [&](V L) { return P + L * Scale; };
        Vista.Loft({{P, 31. * Scale, 34. * Scale},
                    {Vary({0, 0, 21}), 31. * Scale, 28. * Scale},
                    {Vary({-5, 0, 72}), 16. * Scale, 21. * Scale},
                    {Vary({-3, 0, 106}), 23. * Scale, 39. * Scale},
                    {Neck, 18. * Scale, 19. * Scale}},
                   Stone, 10, false, .16);
        Vista.Oval(Neck + V(-7., 0., 13.) * Scale, V(19., 19., 25.) * Scale, Stone, 14, true);
        Vista.Oval(Neck + V(-21., 0., 11.) * Scale, V(7., 14., 17.) * Scale, Stone.Shade(.27), 12, true);
        for (int S : {-1, 1})
        {
            V A = Vary({-1., 28. * S, 102}), B = Vary({-14., 33. * S, 73}), C = Vary({-32., S * 9., 83.});
            Vista.Stem(A, B, 14. * Scale, 12. * Scale, Stone, 11);
            Vista.Stem(B, C, 11. * Scale, 9. * Scale, Stone, 11);
        }
        // The carved stole shares the fittings' warm dye. Only the cuffs,
        // pins, plinth band and bowl prongs take a bronze reflection.
        const Finish Border = Mix(Stone, Brass, .48).As(Grain::Stone);
        const Finish Trim = Border.As(Grain::Bronze);
        // Tuck the cuffs under the bowl and follow the stance with a
        // folded stole. The hood and hands turn towards the same light.
        for (int S : {-1, 1})
        {
            const V Fist = Vary({-36., 11. * S, 84.});
            Vista.Oval(Fist, V(7., 8., 8.) * Scale, Stone.Shade(1.34), 8, true);
            Vista.Stem(Fist + V(11., 9. * S, -5.) * Scale, Fist + V(6., 5. * S, -3.) * Scale,
                       11. * Scale, 11.7 * Scale, Trim);
            Vista.Patch(4, 9, [&](int I, int J) -> Mesh::PatchSample {
                const double T = J / 8., U = I / 3.;
                const double Sway = 7. * sin(T * 6.4);
                const V Q = Vary({-34. + 12. * sin(T * 3.47), S * (8. + 11. * U + Sway), 9. + 91. * T});
                const Finish Pigment = I == 0 || I == 3 ? Border : Stone;
                return {Q + Front * (2. * Scale * sin(UE_DOUBLE_PI * U)), Front, Pigment.Shade(.54 + .64 * T)};
            });
            Vista.Stem(Vary({-15., 13. * S, 110.}), Vary({-18., 21. * S, 134.}),
                       4.9 * Scale, 3.1 * Scale, Trim, 6);
        }
        Vista.Stem(Vary({.0, .0, 6.}), Vary({.0, .0, 10.}), 34. * Scale, 33. * Scale, Trim, 16);
        V Cup = Vary({-39., .0, 81.});
        Vista.Stem(Cup, Cup + Up * 14. * Scale, 8 * Scale, 19 * Scale, Bowl, 13);
        Vista.Stem(Cup + Up * 12. * Scale, Cup + Up * 15. * Scale, 21. * Scale, 19. * Scale, Bowl, 13);
        V Wick = Cup + Up * 21. * Scale;
        Light(Wick + Front * (11. * Scale), 71. * Scale, 109. * Scale,
              Zone == 4 ? 0xc5a2ff : Zone == 23 ? 0xe95271 : 0xff722b, Zone == 18 ? .33 : .11);
        const V Hearth = Cup + Up * (15. * Scale);
        Vista.Oval(Hearth, V(17., 16., 2.8) * Scale, LightSource.Shade(.78), 11, true);
        WickFire(Hearth, (33. + 6. * cos(P.Y)) * Scale, 8.7 * Scale, LightSource, .034 * P.Y);
        for (int S : {-1, 1})
        {
            const V A = Cup + V(-5., S * 14., 9.) * Scale;
            Vista.Stem(A, A + V(0., S * 9., 14.) * Scale, 3. * Scale, .31 * Scale, Trim, 6);
        }
    }

    // Ribbons live in the distant scenery. A continuous strip avoids
    // thousands of capped cylinders for very thin celestial threads.
    template <typename Curve>
    void Stroke(Mesh &M, Curve Point, Finish Ink, double Width, int Steps, bool Taper = false)
    {
        V A = Point(0.);
        V Last = ((Point(1. / Steps) - A) ^ Front).GetSafeNormal() * Width;
        for (int I = 1; I <= Steps; ++I)
        {
            const double T = I / double(Steps);
            V B = Point(T);
            V After = I == Steps ? B : Point((I + 1.) / Steps);
            V Shift = ((After - A) ^ Front).GetSafeNormal() * Width * (Taper ? 1. - T * T : 1.);
            M.Quad(A - Last, A + Last, B + Shift, B - Shift, Ink, Front);
            A = B;
            Last = Shift;
        }
    }

    void Star(V P, double Radius, Finish Hue)
    {
        for (int S : {-1, 1})
        {
            V A = Right * Radius, B = Up * Radius;
            Vista.Tri(P - B * .16, P + B * .16, P + A * .84 * S, Hue, Front);
            Vista.Tri(P - A * .16, P + A * .16, P + B * 1.21 * S, Hue, Front);
        }
        Light(P + Front * 3., Radius * 2.6, Radius * 3.8, 0xaacfff, .38);
    }

    void Stars(uint32 Tint, int Count)
    {
        for (int I = 0; I < Count; ++I)
        {
            V B(3630., Pick(-1920., 1920.), Pick(-398., 639.));
            Finish Starlight(I % 11 ? Tint : 0xffca82, 1, 0, Pick(.83, 2.6));
            const double W = Pick(.74, 3.24);
            if (I % 33 == 0)
                Star(B, W * 4.7, Starlight);
            else
                Vista.Quad(B - Right * W, B + Up * W, B + Right * W, B - Up * W, Starlight, Front);
        }
    }

    // A crack has a cold broken lip and a hotter core. The unbroken
    // flat strip of the fighting lane is 2.1 m wide. Keep the cuts inside
    // it and just clear of the soil, even where they branch.
    void Fissure(int Side, double Start, double Depth, double End, Finish Rock, Finish Core)
    {
        constexpr int Steps = 9;
        V Line[Steps];
        double Width[Steps];
        for (int J = 0; J < Steps; ++J)
        {
            const double T = J / double(Steps - 1);
            const double X = Depth + 35. * sin(T * 3.61 + Start) + Pick(-18., 18.);
            const double Y = Side * FMath::Lerp(Start, End, T);
            Line[J] = V(94. * tanh(X / 104.), Y, -2.43 - .0003 * Start);
            Width[J] = Pick(4.7, 9.6) * FMath::Clamp(3.6 * T + .08, .11, 1.) * (1. - T * T);
        }
        const Finish Soot = Rock.Shade(.48);
        Ground.Patch(7, Steps, [&](int I, int J) -> Mesh::PatchSample {
            const V Along = Line[FMath::Min(J + 1, Steps - 1)] - Line[FMath::Max(J - 1, 0)];
            const V Perp = (Along ^ Up).GetSafeNormal();
            constexpr double Cut[] = {-1., -.67, -.25, .04, .29, .53, 1.};
            const int Edge = FMath::Abs(3 - I);
            const double Heat = FMath::SmoothStep(1., 6., Width[J]);
            const Finish Dye = Edge == 3 ? Rock : Edge == 2 ? Soot : Mix(Soot, Core, Heat * (Edge ? .67 : 1.));
            return {Line[J] + Perp * (Width[J] * Cut[I]), Up, Dye};
        });
        for (int J : {3, 5})
        {
            const double K = (J - 4) * Side;
            const V A = Line[J], B = A + V(24. * K, -23. * Side, -.03);
            const V EndPoint = B + V(-8. * K, -34. * Side, -.07);
            const Finish Dye = Mix(Rock, Core, .58);
            Ground.Quad(A - V(2., 0., 0.), B - V(1., 0., 0.), B + V(1., 0., 0.),
                        A + V(2., 0., 0.), Dye, Up);
            Ground.Tri(B - V(1., 0., 0.), B + V(1., 0., 0.), EndPoint, Dye, Up);
        }
    }

    void ShatteredEdge(CrystalCut Cut)
    {
        const auto &[Rock, Seams] = Mineral(Cut);
        for (int S : {-1, 1})
        {
            for (int I = 0; I < 4; ++I)
            {
                V B(134. + 71. * I, S * Pick(394., 591.), -19.);
                const double H = Pick(117., 239.);
                double W = Pick(46., 81.);
                Bluff(B + V(113., S * 31., -27.), W * 1.22, H * 1.13, S * 29., Rock, Mix(Rock, Seams, .47),
                      false);
                Stone(Ground, B, W * .94, Rock, H * .0074);
                for (int J = -1; J <= 1; ++J)
                {
                    V A = B + V(-.35, S * .39 * J, .07) * W;
                    Crystal(Ground, A, A + V(-.16, J * .66, Pick(.71, 1.43)) * W, W * .29,
                            Mix(Rock, Seams, .087).As(Grain::Crystal), Mix(Rock, Seams, .53), true);
                }
                if (Weather)
                {
                    Weather->Crystals.Add(Cut, Rng, B, H, S);
                    continue;
                }
                // The cinematic set still draws its own floating stones.
                for (int J = 0; J < 7; ++J)
                {
                    double Chip = Pick(4., 19.);
                    V A = B + V(Pick(-31., 61.), Pick(-80., 121.), H * .68 + J * Pick(19., 37.));
                    V Tip = A + V(-.13, S * Pick(-1.64, 1.92), Pick(1.19, 2.74)) * Chip;
                    Crystal(Dust, A, Tip, Chip * .49, Mix(Rock, Seams, .16), Seams);
                }
            }
            for (int I = 0; I < 4; ++I)
                Fissure(S, Pick(418., 602.), -95. + I * 71., Pick(192., 321.), Rock, Seams);
        }
    }

    // Follow the same Bézier spine for the bark, knots and glowing fissure,
    // so the light clings to the wood right out to the taper.
    void Tendril(Mesh &M, V Base, V Bend, V Tip, double Width, Finish Wood, Finish Sap)
    {
        auto Branch = [&](double T) {
            return FMath::Lerp(FMath::Lerp(Base, Bend, T), FMath::Lerp(Bend, Tip, T), T);
        };
        M.HornCurve(Base, Bend, Tip, Width, Wood);
        for (int I = -2; I <= 2; ++I)
        {
            auto BarkLine = [&](double T) {
                V Side = ((Branch(T + .01) - Branch(T - .01)) ^ Front).GetSafeNormal();
                double A = .47 * I + .16 * sin(6. * T + I);
                return Branch(T) + (Front * cos(A) + Side * sin(A)) * (Width * (1. - T) * 1.07);
            };
            Stroke(M, BarkLine, I == 0 ? Sap : Wood.Shade(I % 2 ? .61 : 1.31), Width * (I ? .054 : .028), 39,
                   true);
        }
        for (int I : {-1, 1})
        {
            const double T = I < 0 ? .36 : .57;
            V P = Branch(T), N = ((Branch(T + .05) - P) ^ Front).GetSafeNormal() * I;
            M.HornCurve(P, P + N * Width * 1.8, Branch(.91) + N * Width * 1.47, Width * .43, Wood.Shade(.84));
        }
    }

    // The towers of the Storm Citadel, and the iron that carries the storm. Returns where
    // its light is.
    // StormsEnd uses the original painted towers and conductors in its review cut.
    void Watchtower(V P, double H, double W, bool Dressed = false)
    {
        V Top = P + Up * H;
        const Finish Stone = Dressed ? Finish(Grain::Brick, 0x353957) : Finish(0x353957);
        const Finish Edge = Dressed ? Finish(Grain::Stone, 0x738298) : Finish(0x738298);
        const Finish Trim = Dressed ? Forging::Brass : Brass;
        const Finish Roof = Dressed ? Finish(Grain::WornSteel, 0x324266) : Finish(0x222943);
        Vista.Loft({{P, W * 1.13, W * 1.19},
                    {P + Up * H * .39, W * .96, W * .98},
                    {Top - Up * W * .43, W * .77, W * .81},
                    {Top, W * 1.12, W * 1.16}},
                   Stone, 10, false, .09);
        Vista.Loft({{Top, W * 1.24, W * 1.24},
                    {Top + Up * W * .21, W * .92, W * .97},
                    {Top + Up * W * 1.17, W * .63, W * .62},
                    {Top + Up * W * 2.74, 1, 1}},
                   Roof, 13, false, .081);
        for (int I : {-1, 1})
        {
            V EdgePost = Top + V(-.48, I * 1., 0.) * W;
            Vista.Stem(EdgePost - Up * H, EdgePost, W * .23, W * .155, Edge, 10);
            Vista.Stem(EdgePost, EdgePost + Up * W * .89, W * .23, 1., Trim, 10);
            for (int J = 0; J < 3; ++J)
            {
                V Q = Top + V(-.99, I * .34, -1. - J * .91) * W;
                if (Dressed)
                {
                    // Seat the window in the taper, with a deep reveal and a projecting sill.
                    Vista.Block(Q - Front * (.16 * W), V(.24, .14, .37) * W, Edge.Shade(.77));
                    Vista.Block(Q + Front * (.075 * W), V(.02, .098, .31) * W, Forging::Oxide);
                    Vista.Block(Q - Up * (.32 * W), V(.14, .17, .043) * W, Edge);
                }
                else
                    Vista.Block(Q, V(.092, .098, .32) * W, 0x26223a);
                Vista.Block(Q + Front * (.057 * W), V(.052, .052, .22) * W,
                            Dressed ? Finish(Grain::Crystal, 0xffbe66, .34, 0., J == 0 ? .81 : .42) :
                                      Finish(0xffbe66, .91, 0., J == 0 ? .81 : .42));
                Vista.Stem(Q - Up * (W * .31) - Right * (.11 * W), Q - Up * (W * .31) + Right * (.11 * W),
                           .041 * W, .041 * W, Edge);
            }
        }
        for (int I : {-1, 0, 1})
            Vista.Stem(Top + Up * W * .15 * I, Top + Up * W * (.15 * I + .06), W * 1.17, W * 1.19, Trim, 18);
        for (int K = 1; K <= 3; ++K)
        {
            const double T = K * .517, R = W * (1.06 - .34 * T);
            const V A = Top + Up * (W * T);
            Vista.Stem(A, A + Up * (.06 * W), R * 1.07, R, K == 1 ? Edge : Dressed ? Trim : Stone, 17);
        }
        Vista.Stem(Top + Up * 2.53 * W, Top + Up * 3.11 * W, 4, 2, Trim);
        Vista.Oval(Top + Up * 3.11 * W, V(.11, .11, .18) * W, Dressed ? ArcLight.As(Grain::Crystal) : ArcLight, 12, true);
    }

    V Conductor(V Coils, bool Dressed = false)
    {
        for (int I = 0; I < 6; ++I)
        {
            const V Q = Coils + Up * I * 44;
            if (Dressed)
            {
                const double R = 57. - I * 5.;
                const Finish Band = I % 2 ? Forging::Brass : ArcLight.As(Grain::Crystal);
                Forging::Turn(Ground, Up, {{0., R, .78, Forging::Oxide}, {3., R, 1., Forging::Steel},
                              {6., R - 2., 1., Forging::BlueSteel}, {27., R - 5., .89, Forging::BlueSteel},
                              {30., R + 2., .67, Forging::Oxide}, {32., R + 4., 1., Band},
                              {38., R + 4., 1., Band}, {40., R + 2., 1., Forging::Steel},
                              {44., R - 5., .78, Forging::Oxide}}, Q, .027, 48);
                continue;
            }
            Ground.Stem(Q, Q + Up * 43, 57. - I * 5, 51. - I * 5, Steel, 18);
            Ground.Stem(Q + Up * 31, Q + Up * 39, 61. - I * 5, 61. - I * 5, I % 2 ? Brass : ArcLight, 18);
        }
        for (int K : {-1, 1})
            Ground.HornCurve(Coils + Up * 261., Coils + V(0, K * 61, 327), Coils + V(0, K * 13, 377), 19., Dressed ? Forging::Brass : Brass);
        const V Ball = Coils + Up * 321;
        Ground.Oval(Ball, {23, 23, 28}, ArcLight, Dressed ? 40 : 18, true);
        return Ball;
    }
};

bool Fracture(Scene &Location);
bool Weaving(Scene &Location);
} // namespace Meadow::Country

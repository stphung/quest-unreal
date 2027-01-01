#include "Meadow.h"
#include "QuestTerrainArt.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"

namespace
{
using Meadow::Finish;
using Meadow::Grain;
using Meadow::Mesh;
using Meadow::V;
const V Up(0, 0, 1), Right(0, 1, 0), Near(-1, 0, 0), Isles(0, 25100, 125);
const Finish Obsidian(Grain::Iron, 0x141935), Blue(Grain::WornSteel, 0x184d71),
    Enamel(Grain::Crystal, 0x126974), Gold(Grain::Gold, 0xf4ac38), Burnished(Grain::Bronze, 0x92512b),
    Silver(Grain::Steel, 0xc7ddd6), Jade(Grain::Crystal, 0x53fbe2, -1, -1, 2),
    Hot(Grain::Crystal, 0xffc558, -1, -1, 1.7), Wine(Grain::Crystal, 0xb32232), Stone(Grain::Stone, 0x454056);
double Unit(double Depth)
{
    return (1550. + Depth) * tan(19. * UE_DOUBLE_PI / 180.) / 800.;
}
V AtPixel(double U, double Y, double Depth = 0.)
{
    return Isles + V(Depth, (U - 800.) * Unit(Depth), (450. - Y) * Unit(Depth));
}

void Bird(Mesh &M)
{
    // The clockwork kestrel is two cells across, with the beak at its
    // leading edge and a hollow brass wheel at each wing bearing.
    M.Loft({{{0, -23, 1}, 3, 4}, {{0, -13, 1}, 9, 10}, {{0, 1, 0}, 12, 13}, {{0, 14, 0}, 8, 9}}, Blue, 16,
           true);
    M.Oval({0, 1, -4}, {10, 15, 9}, Finish(Grain::Bronze, 0xffac31, -1, -1, .64), 16);
    M.Oval({0, 11, 4}, {11, 11, 11}, Burnished, 14);
    M.Oval({0, 12, 5}, {11.7, 10.4, 9.5}, Finish(Grain::Bronze, 0xffbc4a, -1, -1, .54), 16);
    M.Oval({0, 11, 4}, {12.5, 10, 6}, Obsidian, 14);
    M.Stem({0, 18, 5}, {0, 29, 1}, 6, .5, Gold, 16);
    M.Stem({0, 18, 0}, {0, 26, 0}, 3, .2, Burnished, 15);
    // Pale inlay keeps the leading edge visible even against the spires.
    const Finish Inlay(Grain::Crystal, 0xffedb2, -1, -1, 1.12);
    M.Stem({-6, 17, 8}, {-1, 29, 1}, 1.33, .46, Inlay, 10);
    M.Stem({-8, 13, 12}, {-6, -3, 11}, 1.54, .67, Inlay, 11);
    for (int S : {-1, 1})
    {
        M.Oval({12. * S, 14, 5}, {2.6, 5, 4}, Silver, 12);
        M.Oval({14. * S, 14, 5}, {2, 3.7, 3.6}, Jade, 12);
        M.Stem({10. * S, 19, 8}, {10. * S, 0, 16}, 2.6, .1, Gold, 13);
        M.Stem({12. * S, 19, 9}, {10. * S, 0, 16}, 1.26, .37, Inlay, 10);
        V Axis(12. * S, -1, 0);
        M.Stem(Axis, Axis + V(4. * S, 0, 0), 6, 7, Burnished, 16);
        M.Oval(Axis + V(4. * S, 0, 0), {1, 6, 6}, Gold, 12);
        M.Oval(Axis + V(5. * S, 0, 0), {1, 3, 3}, Hot, 12);
    }
    for (int J = -1; J <= 1; ++J)
    {
        M.Stem({0, -12, 1}, {0, -31. + abs(J) * 4, J * 6.}, 4, 1, J ? Burnished : Hot, 13);
        M.Oval({0, -20, J * 4.}, {5, 6, 2}, Wine, 9);
    }
}
void Pinion(Mesh &M)
{
    M.Stem({0, 0, 0}, {-6, -13, 12}, 4, 3, Gold, 13);
    for (int J = 0; J < 4; ++J)
    {
        const V P(-2 - J * 1.3, -3 - 3. * J, 4 + 2. * J);
        const V Q = P + V(-7, -27 + 5. * J, 5 + 2.2 * J);
        M.Stem(P, Q, 5, .3, Obsidian, 11);
        M.Stem(P + Up * 2, Q + Up, 3, .2, J == 3 ? Hot : J == 0 ? Silver : Enamel, 13);
        M.Stem(P + Near * 3, Q + Near * 1.1, 1.36, .3, Gold, 10);
        M.Stem(P + Near * 3.18 + Up * 2.78, Q + Near * 1.2 + Up, 1.19, .31, Finish(Grain::Crystal, 0xffedbd, -1, -1, 1.02),
               11);
    }
}
void GateSpire(Mesh &M)
{
    // Local zero is the lip of a collision gate. The rest of the tower
    // grows away from it, so the same mesh works above and below the lane.
    M.Loft({{{0, 0, 3}, 21, 37}, {{0, 0, 33}, 21, 38}, {{0, 0, 70}, 18, 34}, {{0, 0, 590}, 18, 34}}, Obsidian,
           18);
    for (int J = 0; J < 10; ++J)
    {
        const double Z = 36 + J * 54;
        const Finish Tile(Grain::Stone, J % 3 == 0 ? 0x383951 : 0x394468);
        M.Loft({{{0, 0, Z}, 20, 37},
                {{0, 0, Z + 5}, 22, 38},
                {{0, 0, Z + 46}, 22, 38},
                {{0, 0, Z + 52}, 20, 37}},
               Tile, 12);
        M.Stem({0, 0, Z}, {0, 0, Z + 3}, 36, 36, Burnished, 18);
        for (int S : {-1, 1})
        {
            M.Block({-17, 22. * S, Z + 24}, {2, 4, 27}, Blue);
            M.Oval({-21, 20. * S, Z + 21}, {2, 2.8, 3.9}, Gold, 10);
        }
        if (J % 2 == 0)
            M.Oval({-25, 0, Z + 27}, {2, 4, 9}, Hot, 12);
    }
    M.Block({-20, 0, 290}, {4, 9, 284}, Burnished);
    M.Block({-24, 0, 290}, {2, 6, 284}, Blue);
    for (int S : {-1, 1})
    {
        M.Stem({-12, 31. * S, 25}, {-12, 31. * S, 574}, 6, 5, Stone, 12);
        M.Stem({-17, 31. * S, 38}, {-17, 31. * S, 571}, 1.7, 2, Gold, 11);
        M.HornCurve({-18, 26. * S, 12}, {-22, 31. * S, 50}, {-22, 36. * S, 82}, 9, Gold);
    }
    M.Loft({{{0, 0, .15}, 21, 42}, {{0, 0, 10}, 23, 42}, {{0, 0, 27}, 23, 41}, {{0, 0, 42}, 17, 34}}, Gold,
           16);
    M.Loft({{{0, 0, 8}, 24, 42}, {{0, 0, 23}, 24, 42}}, Burnished, 16);
    M.Loft({{{0, 0, 10}, 25, 42}, {{0, 0, 20}, 25, 42}}, Obsidian, 16);
    M.Loft({{{0, 0, 0}, 23, 42}, {{0, 0, 4}, 23, 42}}, Hot, 18);
    for (int I = -2; I <= 2; ++I)
        M.Oval({-24 + abs(I) * 2., I * 15., 15}, {3, 3, 3}, Gold, 11);
    M.Block({-26, 0, 23}, {4, 15, 15}, Gold, FRotator(0, 0, 45));
    M.Block({-30, 0, 23}, {3, 11, 11}, Obsidian, FRotator(0, 0, 45));
    M.Block({-33, 0, 23}, {2, 7, 7}, Finish(Grain::Crystal, 0xff5d21, -1, -1, 1.64), FRotator(0, 0, 45));
}

// Paint this distant stage once. Project the long folds and sun disc
// through the same lens as the lane so the negative space around the
// kestrel is deliberate. Nothing here has a flight or collision role.
void Horizon(Mesh &M)
{
    using Meadow::Terra::Blend;
    using Meadow::Terra::Cloudbank;
    auto SkyAt = [](double U, double Y, double Depth) { return AtPixel(U, Y, Depth) - Isles; };
    constexpr double SunX = 1184., SunY = 307.;
    M.Patch(73, 31, [&](int I, int J) -> Mesh::PatchSample {
        const double X = (I - 36.) * 24. + 800., Y = 151. + J * 20.;
        const double D = FMath::Square((X - SunX) / 319.) + FMath::Square((Y - SunY) / 164.);
        const double Wake = sin((X + Y * 1.37) * .011) + .49 * sin(X * .031 - Y * .017);
        Finish Dye = Blend(0x253866, 0x987093, FMath::SmoothStep(161., 407., Y + 4.2 * Wake));
        Dye = Blend(Dye, 0xf49b6b, FMath::SmoothStep(284., 493., Y + 5.1 * Wake));
        Dye = Blend(Dye, 0xffb86e, .67 * exp(-D));
        Dye = Blend(Dye, 0xffeba6, .87 * exp(-D * 7.));
        Dye.Glow = .79 + exp(-D * 6.);
        return {SkyAt(X, Y, 6110.), Near, Dye};
    });
    const double R = Unit(5740.) * 48.;
    M.Oval(SkyAt(SunX, SunY, 5740.), {25., R, R}, Finish(0xffd992, 1., 0., 4.6), 44, true);
    const Finish Dusk(0x695783, .96, 0., .51), Rose(0xffae7d, .96, 0., .92),
        Lavender(0x927998, .95, 0., .54), GoldLight(0xffce83, .97, 0., 1.26);
    Cloudbank(M, SkyAt(189., 300., 5620.), 1247., 385., 3.33, Dusk, Rose);
    Cloudbank(M, SkyAt(690., 282., 5570.), 601., 116., .73, Dusk, Rose);
    Cloudbank(M, SkyAt(892., 384., 5460.), 1107., 334., .85, Lavender, GoldLight);
    Cloudbank(M, SkyAt(1488., 337., 5390.), 1144., 412., 4.21, Dusk, GoldLight);
    Cloudbank(M, SkyAt(478., 401., 5240.), 1352., 148., 1.6, Lavender, Rose);
    Cloudbank(M, SkyAt(1196., 353., 5160.), 670., 83., 3.29, Lavender, GoldLight);

    // Distant granite faces split along long diagonal folds. A narrow
    // band of warm alpenglow follows only the sunward shoulders.
    constexpr uint32 StoneDye[] = {0x9e7a91, 0x665c80, 0x434769, 0x252f51};
    for (int L = 0; L < 4; ++L)
    {
        auto Ridge = [L](double X) {
            const double P = .009 * X + L * 2.47;
            const double Spine = 51. * sin(P) + 26. * sin(P * 2.83) + 13. * cos(P * 6.23);
            const double Scar = 4.7 * sin(P * 12.32) + 2.5 * cos(P * 26.38);
            const double Valley = 105. * exp(-FMath::Square((X - 1174.) / 188.)) +
                                  62. * exp(-FMath::Square((X - 373.) / 155.));
            return 414. + L * 53. - .052 * FMath::Abs(X - 800.) + Spine + Scar + Valley;
        };
        constexpr double Run[] = {0., .024, .08, .19, .36, .63, 1.};
        M.Patch(369, 7, [&](int I, int J) -> Mesh::PatchSample {
            const double X = 800. + 5.6 * (I - 184), T = Run[J];
            const double Crest = Ridge(X);
            const double Fold = .59 * sin(.073 * X + 3. * T + L) + .41 * cos(.15 * X - T * 1.21);
            const double Rise = (Ridge(X + 9.) - Ridge(X - 9.)) / 18.;
            const double Sun = FMath::SmoothStep(-.4, 1.72, Rise + .37 * Fold);
            const double Snow = FMath::SmoothStep(.0, .17, .16 - T + .065 * Fold + .049 * Rise);
            const double Skew = 51. * cos(.005 * X + L) + (L % 2 ? -48. : 45.);
            const V P = SkyAt(X + T * Skew, FMath::Lerp(Crest, 781., T) + 2.4 * Fold,
                              4870. - L * 691. - 201. * T);
            Finish Paint = Blend(StoneDye[L], 0xb18c9a, .43 * T);
            Paint = Blend(Paint, 0xffb880, Snow * Sun * (.54 - .168 * L));
            Paint = Paint.As(Snow > .5 ? Grain::Snow : Grain::Rock);
            Paint.Glow = .42 - .042 * L;
            return {P, V(-1., Rise * .23, .21 + Fold * .09).GetSafeNormal(),
                    Paint.Shade(.84 + (.21 * Sun + .094 * Fold) * (1. - T))};
        });
    }
}

// A clock face under the main eaves ties these keeps to the little
// brass bird. Keep all the distant trim softer than the playable gates.
void SkyKeep(Mesh &M, V P, double R, double H, bool Belfry)
{
    const Finish Wall(Grain::Stone, 0x968191, -1, -1, .26), Tile(Grain::Stone, 0x3a4667, -1, -1, .33),
        Trim(Grain::Bronze, 0xc39a7e, -1, -1, .32), Shadow(Grain::Stone, 0x423a56, -1, -1, .3), Glass(Grain::Crystal, 0xffac65, -1, -1, .68);
    const V Top = P + Up * H;
    M.Stem(P, Top, R * 1.08, R * .91, Wall, 18);
    for (int S : {-1, 1})
    {
        const V Axis(-.58, .8 * S, 0.);
        M.Stem(P + Axis * R, Top + Axis * (.91 * R), .17 * R, .094 * R, Wall.Shade(1.29), 7);
    }
    for (double T : {.29, .51, .93})
    {
        const V Sill = P + Up * (H * T);
        const double Width = R * (1.16 - .16 * T);
        M.Stem(Sill - Up * 4., Sill, Width * .91, Width, Shadow, 16);
        M.Stem(Sill, Sill + Up * 2., Width, Width, Trim, 16);
    }
    for (int J = -1; J <= 1; ++J)
    {
        const double A = J * .54;
        const V N(-cos(A), sin(A), 0.);
        const V Seat = P + Up * H * (Belfry ? .32 : .61) + N * R;
        M.Stem(Seat, Seat + Up * H * .15, R * .128, R * .11, Shadow, 8);
        const V Pane = Seat + N * R * .09;
        M.Stem(Pane, Pane + Up * H * .114, .079 * R, .079 * R, Glass, 7);
        M.Stem(Pane + Up * H * .114, Pane + Up * H * .157, .08 * R, .12, Glass, 7);
    }
    if (Belfry)
    {
        const V Face = P + Up * H * .731 + Near * R;
        M.Stem(Face - Near * 6., Face + Near * 3., R * .54, R * .54, Trim, 24);
        M.Stem(Face + Near * 3., Face + Near * 4., R * .46, R * .45, Shadow, 24);
        const V Pin = Face + Near * 5.;
        for (int J = 0; J < 8; ++J)
        {
            const V N = Up * cos(J * UE_DOUBLE_PI / 4.) + Right * sin(J * UE_DOUBLE_PI / 4.);
            M.Stem(Pin + N * R * .35, Pin + N * R * .42, .98, .98, Trim, 5);
        }
        M.Stem(Pin, Pin + V(0., .21, .29) * R, 1.77, .78, Glass, 7);
        M.Stem(Pin, Pin + V(0., -.26, .12) * R, 1.77, .78, Glass, 7);
    }
    // Undercut the lips to cast a narrow, legible shadow even in haze.
    M.Stem(Top - Up * 7., Top, R, R * 1.29, Trim, 16);
    const double Rise = Belfry ? R * .74 : R * .88;
    constexpr double Width[] = {1.33, .89, .49, .03};
    for (int I = 0; I < 3; ++I)
    {
        const V Rim = Top + Up * (Rise * I);
        const double Skirt = Width[I] * R;
        M.Stem(Rim, Rim + Up * 3., Skirt, Skirt * .985, Shadow, 17);
        M.Stem(Rim + Up * 3., Rim + Up * 5., Skirt, Skirt * .93, I == 0 ? Trim : Tile.Shade(1.81), 17);
        M.Stem(Rim + Up * 5., Rim + Up * Rise, Skirt * .93, R * Width[I + 1] * .81,
               Tile.Shade(.94 + .22 * I), 17);
    }
    const V Peak = Top + Up * (3. * Rise);
    M.Stem(Peak, Peak + Up * 27., 1.93, .94, Trim, 9);
    M.Oval(Peak + Up * 27., {2.7, 2.7, 2.7}, Glass, 9, true);
    if (Belfry)
        M.Cloth([&](double I, double J) {
            const double T = I / 15.;
            return Peak + V(7.2 * sin(T * 6.2), -68. * T, 22. - J * (3.1 - 1.9 * T) + 6. * sin(7.3 * T));
        }, 15, 6, Finish(0xb04344, .91, 0., .23).Woven(Meadow::Grain::WashedLinen));
}
void Archipelago(Mesh &M, int Subject)
{
    using Meadow::Terra::Outcrop;
    FRandomStream Land(963 + Subject);
    const double R = Subject == 1 ? 166. : Subject == 2 ? 128. : 191.;
    const Finish Cliff(Grain::Rock, 0x73627e, -1, -1, .34), Moss(Grain::Leaf, 0x628889, -1, -1, .42),
        Needles(Grain::Needles, 0x446479, -1, -1, .41);
    // Each floating shelf breaks into vertical seams of basalt. Narrow
    // the lower ends inward and let the sun graze their exposed ridges.
    M.Oval({0., 0., -15.}, {76., .82 * R, 65.}, Cliff, 23, true);
    for (int I = 0; I < 22; ++I)
    {
        const double A = I * 2. * UE_DOUBLE_PI / 22.;
        const V P(63. * cos(A), R * .788 * sin(A), -8. + Land.FRandRange(-16., 7.));
        const double Drop = Land.FRandRange(51., 115.) + 41. * cos(A) * cos(A);
        const double Size = Land.FRandRange(26., 48.);
        const Finish StoneHue = Cliff.Shade(.98 + .16 * sin(A) + .21 * cos(A * 7.));
        M.Patch(12, 8, [&](int J, int K) -> Mesh::PatchSample {
            if (K == 7)
                return {P + Up * 24., Up, Moss};
            constexpr double Strata[] = {1., .75, .37, .22, .14, .03, -.14};
            constexpr double Reach[] = {.04, .29, .71, .86, 1., 1.08, .83};
            const double U = Strata[K], B = (J % 11) * 2. * UE_DOUBLE_PI / 11. + A;
            const double Fluting = .5 * (sin(3. * B + A) + cos(5. * B - A));
            const V Out(cos(B), sin(B), 0.);
            const V Core = P * (1. - .51 * U) - Up * (Drop * U);
            const V Q = Core + (Out + Up * (.19 * Fluting + .09 * cos(B))) * (Size * Reach[K]);
            const double Light = .89 + .19 * Fluting + .26 * Out.Y - .29 * U - (K == 3 ? .31 : 0.);
            const Finish Hue = Meadow::Terra::Blend(StoneHue, 0xb08180, .15 * FMath::Max(0., Out.Y));
            return {Q, (Out - Up * (.17 + .59 * U)).GetSafeNormal(), Hue.Shade(Light)};
        });
        Outcrop(M, P + Up * 17., {Size, Size * 1.19, 15.}, Moss.As(Grain::Rock).Shade(1.03 + .27 * sin(A)), .31);
        if (I % 3)
            Meadow::Terra::Canopy(M, P + V(-16., 0., 25.), {17., 26., 14.}, Moss, .28 * cos(A));
    }
    M.Oval({0., 0., 14.}, {89., R * .86, 31.}, Moss, 29, true);
    if (Subject != 2)
    {
        const double Offset = Subject ? 37. : -19.;
        const V Seat(0., Offset, 35.);
        M.Block(Seat + Up * 25., {36., 62., 32.}, Cliff);
        SkyKeep(M, Seat + V(16., 0., 6.), 36., Subject ? 115. : 149., true);
        SkyKeep(M, Seat + V(-15., -56., -7.), 19., 103., false);
        SkyKeep(M, Seat + V(-31., 57., -11.), 17., 76., false);
        SkyKeep(M, Seat + V(42., 36., 9.), 18., 122., false);
        const V Parapet = Seat + V(-48., 0., 13.);
        M.Block(Parapet, {14., 63., 21.}, Cliff);
        M.Block(Parapet + Up * 20., {15., 65., 2.}, Cliff.Shade(1.77));
        const V Door = Parapet + Near * 15.;
        for (int I = 0; I < 2; ++I)
        {
            const Finish Trim = I ? Finish(Grain::Stone, 0x34304b, -1, -1, .22) : Finish(Grain::Stone, 0xc49c86, -1, -1, .29);
            const double W = I ? 10. : 14.;
            const V Axis = Door + Near * I * 3.;
            M.Block(Axis - Up * 8., {2., W, 11.}, Trim);
            M.Oval(Axis + Up * 3., {2., W, W}, Trim, 16, true);
        }
        for (int I : {-1, 1})
        {
            const V Buttress = Door + Right * I * 38.;
            M.Block(Buttress, {5., 4., 22.}, Cliff.Shade(1.21));
            M.Oval(Buttress + Near * 6. + Up * 9., {1., 2., 4.}, Finish(Grain::Crystal, 0xffaf69, -1, -1, .73), 9, true);
        }
        for (int I = -4; I <= 4; ++I)
            M.Block(Parapet + V(-11., I * 14.93, 26.), {4.8, 4.2, 5.}, Cliff.Shade(1.34));
    }
    FRandomStream Boughs(1089 + Subject);
    for (int I = 0; I < 19; ++I)
    {
        const V P(Land.FRandRange(-57., 62.), Land.FRandRange(-R * .865, R * .865), 25.);
        if (Subject != 2 && FMath::Abs(P.Y - (Subject ? 37. : -19.)) < 76.)
            continue;
        // Keep the kestrel's starting silhouette clear of the treetops.
        const double H = Land.FRandRange(47., 102.) * (Subject == 1 && P.Y < 0. ? .59 : 1.);
        const Finish Hue = I % 5 == 1 ? Finish(Grain::Needles, 0x956275, -1, -1, .38) : Needles;
        Meadow::Terra::Conifer(M, P, V(0., -.048 * H, H), Hue.Shade(1. + .19 * sin(I)), false, Boughs, 11);
    }
    // Drifting chips of the same rock under each keep. A split keel
    // and trailing creepers give the underside its own silhouette.
    for (int I = 0; I < 10; ++I)
    {
        const V P(Land.FRandRange(-47, 35), Land.FRandRange(-R * .83, R * .83), Land.FRandRange(-214, -115));
        const double Size = Land.FRandRange(3, 14);
        M.Stem(P, P - Up * Size * 1.9 + Right * Size * .34, Size, .77, Cliff, 8);
        M.Stem(P, P + Up * Size * .53, Size, Size * .5, Finish(Grain::Rock, 0x62576c), 8);
    }
    for (int I : {-1, 1})
    {
        V Bud(-72, I * R * .74, 11);
        for (int J = 0; J < (I > 0 ? 17 : 10); ++J)
        {
            V Stem = Bud + Right * (3.8 * sin(.74 * J)) - Up * 9.;
            M.Stem(Bud, Stem, 2.7, 2.3, Moss, 7);
            M.Stem(Bud, Stem + Right * (J % 2 ? 11 : -12) - Up * 6, 5., .2, J % 3 ? Moss : Moss.Shade(1.25), 8);
            Bud = Stem;
        }
    }
}
} // namespace

void AMeadowHUD::FlightScene()
{
    const auto Panel = Run.Object(TEXT("panel"));
    const Trials::View *View = nullptr;
    const bool Active = Panel && Panel->TryGetObjectField(TEXT("board"), View) &&
                        (*View)->GetStringField(TEXT("kind")) == TEXT("FlappyBird");
    if (!Active)
    {
        if (InFlight)
        {
            SwitchSetCamera(RoadCamera);
            for (auto &Part : FlightParts)
                Part->SetVisibility(false);
        }
        InFlight = false;
        return;
    }
    const auto &Field = **View;
    if (!FlightCamera)
    {
        FlightCamera = GetWorld()->SpawnActor<ACameraActor>(Isles + Near * 1550, FRotator::ZeroRotator);
        auto *Lens = FlightCamera->GetCameraComponent();
        auto *Road = RoadCamera->GetCameraComponent();
        Lens->SetFieldOfView(38);
        Lens->bConstrainAspectRatio = true;
        Lens->SetAspectRatio(16.f / 9);
        Lens->PostProcessSettings = Road->PostProcessSettings;
        Lens->PostProcessSettings.DepthOfFieldFocalDistance = 1550;
        Lens->PostProcessSettings.DepthOfFieldFstop = 3.7;
        Lens->PostProcessSettings.BloomIntensity = .27;
        for (int I = 0; I < 7; ++I)
        {
            auto *Part = MakePart(I < 3);
            Part->SetLightingChannels(true, I < 3, false);
            Mesh Built(I < 3);
            if (I == 0)
                Bird(Built);
            else if (I == 1 || I == 2)
                Pinion(Built);
            else if (I == 3)
                Horizon(Built);
            else
                Archipelago(Built, I - 4);
            Built.Apply(Part, Surface);
            FlightParts.Add(Part);
        }
    }
    if (!InFlight)
    {
        for (auto &Part : FlightParts)
            Part->SetVisibility(true);
        SwitchSetCamera(FlightCamera);
        InFlight = true;
    }
    const double Travelled = Field.GetNumberField(TEXT("scroll"));
    FlightParts[3]->SetWorldLocation(Isles + Right * (-129 * sin(Travelled * .013)));
    for (int I = 0; I < 3; ++I)
    {
        const double X = 1180 - I * 260.;
        const double U = FMath::Fmod(2150. + I * 717. - FMath::Fmod(Travelled * 3.29, 2150.), 2150.) - 280.;
        FlightParts[4 + I]->SetWorldLocation(AtPixel(U, 510 + I * 46 + 16 * sin(Clock * .71 + I), X));
    }

    const double CW = 1420. / Field.GetNumberField(TEXT("w"));
    const double CH = 558. / Field.GetNumberField(TEXT("h"));
    const double X = 90 + (Field.GetNumberField(TEXT("x")) + 1) * CW;
    const double Y = 172 + (Field.GetNumberField(TEXT("y")) + .5) * CH;
    const double Pitch = FMath::Clamp(Field.GetNumberField(TEXT("velocity")) * 54., -26., 22.);
    const FQuat Torso = FRotator(0, 0, Pitch).Quaternion();
    const V BirdPos = AtPixel(X, Y, -4);
    const double ModelScale = Unit(-4) * CW / 28.;
    FlightParts[0]->SetWorldTransform(FTransform(Torso, BirdPos, V(ModelScale)));
    double WingPhase = Field.GetNumberField(TEXT("flap"));
    const double Beat =
        Field.GetBoolField(TEXT("waiting")) ? sin(Clock * 6.) : 1. - 2. * sin(UE_DOUBLE_PI * WingPhase);
    for (int S : {-1, 1})
    {
        auto *Wing = FlightParts[S < 0 ? 1 : 2].Get();
        const V Joint = BirdPos + Torso.RotateVector(V(11 * S, -4., 1.) * ModelScale);
        const FRotator Fold(24 + 12 * S * Beat, 0, -22 + 51 * Beat);
        Wing->SetWorldTransform(FTransform(Torso * Fold.Quaternion(), Joint, V(-S, 1, 1) * ModelScale));
    }
    const auto &Pipes = Field.GetArrayField(TEXT("gates"));
    const int First = 7;
    // Each gate pair has two spires and two small enamel insets. Reuse
    // the meshes when Quest retires a gate. Only the authoritative passed
    // bit turns its amber seals to jade.
    constexpr int PartsPerGate = 4;
    while (FlightParts.Num() < First + Pipes.Num() * PartsPerGate)
    {
        auto *Part = MakePart(true);
        Part->SetLightingChannels(true, true, false);
        Mesh Built;
        if ((FlightParts.Num() - First) % PartsPerGate < 2)
            GateSpire(Built);
        else
        {
            Built.Block({-36, 0, 23}, {1.5, 7.5, 7.5}, Jade, FRotator(0, 0, 45));
            Built.Block({-38, -1.5, 25}, {.8, 3, 3}, Finish(Grain::Crystal, 0xd8fff1, -1, -1, 1.63), FRotator(0, 0, 45));
        }
        Built.Apply(Part, Surface);
        FlightParts.Add(Part);
    }
    for (int I = First; I < FlightParts.Num(); ++I)
    {
        auto *Part = FlightParts[I].Get();
        const int PairIndex = (I - First) / PartsPerGate;
        const bool Inset = (I - First) % PartsPerGate >= 2;
        Part->SetVisibility(Pipes.IsValidIndex(PairIndex) &&
                            (!Inset || Pipes[PairIndex]->AsArray()[3]->AsBool()));
        if (!Part->IsVisible())
            continue;
        const auto &GateState = Pipes[PairIndex]->AsArray();
        const bool Above = (I - First) % 2 == 0;
        const double Position = 90 + CW * GateState[0]->AsNumber();
        const double Lip = 172 + CH * GateState[Above ? 1 : 2]->AsNumber();
        const double TowerScale = Unit(0) * CW * Field.GetNumberField(TEXT("gateWidth")) / 84.;
        Part->SetWorldTransform(
            FTransform(FRotator(0, 0, Above ? 0 : 180), AtPixel(Position, Lip), V(.45, 1., 1.) * TowerScale));
    }
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Chamber.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestChallengeSurfaces, "Quest.Environment.ChallengeSurfaces",
                                EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestChallengeSurfaces::RunTest(const FString &Parameters)
{
    using Meadow::Grain;
    auto *Part = NewObject<UProceduralMeshComponent>();
    auto Check = [&](const FString &Name, auto Build, std::initializer_list<Grain> Required, bool Detail = true,
                     bool Sky = false, bool Flames = false) {
        Mesh Made(Detail);
        Build(Made);
        Made.Apply(Part, nullptr);
        const auto *Section = Part->GetProcMeshSection(0);
        if (!TestNotNull(Name, Section))
            return;
        TSet<Grain> Found;
        int32 Wrong = 0, Mixed = 0;
        const auto &Vertices = Section->ProcVertexBuffer;
        const auto &Faces = Section->ProcIndexBuffer;
        for (const auto &P : Vertices)
        {
            const Grain Kind = Grain(P.Color.A);
            Found.Add(Kind);
            // Only sky, clouds and the moving light at the sconces stay plain.
            if (Kind == Grain::Painted && ((Sky && P.UV1.X >= .5) ||
                                           (Flames && FMath::IsNearlyEqual(P.UV1.X, 2.45, .001))))
                continue;
            Wrong += Kind >= Grain::Count || P.UV1.Y >= 0. ||
                     (Meadow::Profile(Kind).Metal > .5f) != (P.UV0.Y > .5);
        }
        for (int32 I = 0; I < Faces.Num(); I += 3)
        {
            const uint8 Kind = Vertices[Faces[I]].Color.A;
            Mixed += Vertices[Faces[I + 1]].Color.A != Kind || Vertices[Faces[I + 2]].Color.A != Kind;
        }
        TestEqual(Name + TEXT(" valid finishes and metal response"), Wrong, 0);
        TestEqual(Name + TEXT(" triangles crossing finishes"), Mixed, 0);
        for (Grain Kind : Required)
            TestTrue(Name + FString::Printf(TEXT(" finish %d"), int(Kind)), Found.Contains(Kind));
    };
    Check(TEXT("Kestrel"), Bird, {Grain::Bronze, Grain::Gold, Grain::Crystal});
    Check(TEXT("Wing"), Pinion, {Grain::Steel, Grain::Crystal});
    Check(TEXT("Gate"), GateSpire, {Grain::Bronze, Grain::Stone, Grain::Gold, Grain::Crystal});
    Check(TEXT("Sunset"), Horizon, {Grain::Painted, Grain::Rock, Grain::Snow}, false, true);
    for (int I = 0; I < 3; ++I)
    {
        Check(FString::Printf(TEXT("Island %d"), I), [I](Mesh &M) { Archipelago(M, I); },
              {Grain::Rock, Grain::Leaf, Grain::Needles}, false);
        Check(FString::Printf(TEXT("Crate %d"), I), [I](Mesh &M) { Sanctuary::Crate(M, I); },
              {Grain::Leather, Grain::Wood, Grain::Iron, Grain::Bronze, Grain::Crystal}, false);
    }
    Sanctuary::Chamber Room;
    Room.Width = Room.Height = 5;
    Room.Floor.Init(1, 25);
    Room.Floor[12] = 0;
    Check(TEXT("Vault"), [&](Mesh &M) { Room.Masonry(M); }, {Grain::Stone, Grain::Iron, Grain::Bronze}, false, false, true);
    Check(TEXT("Warden"), Sanctuary::Warden,
          {Grain::Leather, Grain::Steel, Grain::MilledWool, Grain::Feather, Grain::Gold});
    Check(TEXT("Seal"), Sanctuary::Seal, {Grain::Rune, Grain::Crystal}, false);
    Check(TEXT("Boot"), Sanctuary::Boot, {Grain::Iron, Grain::Leather});
    for (int Side : {-1, 1})
        Check(TEXT("Gauntlet"), [Side](Mesh &M) { Sanctuary::Gauntlet(M, Side); },
              {Grain::Leather, Grain::Steel, Grain::Bronze});
    return true;
}
#endif

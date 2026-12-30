#include "CarvedArch.h"
#include "QuestTerrainArt.h"

namespace Meadow
{
namespace
{
const Finish Sandstone(Grain::Stone, 0x938773), Slate(Grain::Rock, 0x4c5263), Bark(Grain::Bark, 0x453236);
const Finish Brass(Grain::Bronze, 0xc29457), Iron(Grain::Iron, 0x453236);
const V Up(0, 0, 1), Right(0, 1, 0), Front(-1, 0, 0);

// Tapered stone drum, corbelled parapet and three overlapping skirts of
// weathered slate. The dark overhangs make the roofline read at 25 pixels.
void Keep(Mesh &M, V Base, double Height, double Width, bool Banner)
{
    const V Eave = Base + Up * Height;
    const Finish Wall(Grain::Stone, 0x9b7b59, .88, 0, .11), Tile(Grain::Stone, 0x31445c, .73, .0, .07);
    M.Stem(Base, Eave, Width * 1.07, Width * .93, Wall, 32, true);
    M.Stem(Eave - Up * Width * .44, Eave, Width * .92, Width * 1.16, Wall.Shade(.66), 32, true);
    M.Stem(Eave - Up * Width * .17, Eave, Width * 1.18, Width * 1.18, Wall.Shade(1.34), 32, true);
    M.Stem(Eave, Eave + Up * 7, Width * 1.38, Width * 1.3, Tile.Shade(.49), 32, true);
    for (int I = 0; I < 3; ++I)
    {
        const V A = Eave + Up * (7. + I * Width * .79);
        M.Stem(A, A + Up * Width * .84, Width * (1.39 - I * .44), Width * (.82 - I * .39),
               Tile.Shade(.87 + I * .15), 32, true);
    }
    // Lower buttresses, projecting sill courses and spandrels stand
    // proud of the drum, so its lit face reads under the deep roof.
    const Finish Trim(Grain::Bronze, 0xd1a463, .42, .86, .24), Reveal(Grain::Stone, 0x3a3341, .85, 0., .07);
    for (double Level : {.28, .64, .92})
    {
        const V Sill = Base + Up * (Height * Level);
        const double R = Width * (1.13 - Level * .11);
        M.Stem(Sill - Up * 5., Sill + Up * 2., R * .982, R, Level < .8 ? Wall.Shade(.69) : Trim, 32, true);
        M.Stem(Sill + Up * 2., Sill + Up * 5., R, R, Wall.Shade(1.23), 32, true);
    }
    for (int J : {-1, 1})
    {
        const V N(-.61, .78 * J, 0.);
        const V A = Base + N * Width;
        M.Stem(A, Eave + N * Width - Up * 14., Width * .17, Width * .094, Wall.Shade(1.12), 7);
        M.Stem(A + Up * Height * .36, A + Up * Height * .38, Width * .22, Width * .22, Trim, 7);
    }
    for (int I = 0; I < 3; ++I)
    {
        const V Band = Eave + Up * (8. + I * Width * .79);
        const double R = Width * (1.405 - I * .44);
        M.Stem(Band - Up * 2., Band + Up * 1., .94 * R, R, Tile.Shade(.51), 32, true);
        M.Stem(Band + Up, Band + Up * 3., R, .95 * R, I == 0 ? Trim : Tile.Shade(1.94), 32, true);
    }
    for (int I : {-1, 0, 1})
    {
        const double A = I * .63;
        const V N(-cos(A), sin(A), 0.);
        const V P = Eave + N * (Width * .99) - Up * Width * .88;
        M.Stem(P - Up * Width * .37, P + Up * Width * .28, Width * .131, Width * .111, Reveal, 7);
        M.Stem(P + N * 3. - Up * Width * .24, P + N * 3. + Up * Width * .16, Width * .079, Width * .08,
               Finish(Grain::Crystal, 0xffba65, .87, 0, Banner || I == 0 ? 1.62 : .59), 6);
        M.Stem(P + N * 3. + Up * Width * .16, P + N * 3. + Up * Width * .29,
               Width * .08, .1, Finish(Grain::Crystal, 0xffc47b, .91, 0., .84), 6);
        if (Height > Width * 4.)
        {
            const V Slit = P - Up * Height * .31 + N * 3.;
            M.Stem(Slit - Up * 11., Slit + Up * 9., 4.1, 3.3, Reveal, 6);
        }
    }
    const V Peak = Eave + Up * (7. + Width * 2.42);
    M.Stem(Peak, Peak + Up * 25, 3., .9, Brass);
    if (Banner)
    {
        M.Oval(Peak + Up * 23, V(4, 4, 5), Brass, 8, true);
        M.Cloth([&](double I, double J) {
            const double T = I / 8.;
            return Peak + V(7. * sin(T * 7.), -T * 73., 22. - J * (3.7 - 2.2 * T) + 4. * sin(T * 7.5));
        }, 8, 6, Finish(0x9e3837, .89, 0, .18).Woven(Grain::WashedLinen));
    }
}

void Horizon(Mesh &M, FRandomStream &Rng)
{
    // Continue the sky wash past the original frame. A close look at a
    // long weapon can see above the distant hills and out past both sides.
    M.Patch(29, 40, [&](int I, int J) -> Mesh::PatchSample {
        const double Across = I == 0 ? 21500. : I == 28 ? -21500. : (14. - I) * 407.;
        const V P(8850., Across, J == 39 ? 5200. : -866. + J * 57.);
        const double T = FMath::SmoothStep(-328., 625., P.Z);
        Finish Sky = Terra::Blend(0xfad49a, 0x2864a8, T);
        Sky = Terra::Blend(Sky, 0xfbe2ba, .29 * FMath::Max(0., 1. - FMath::Abs(P.Y - 1280.) / 3480.));
        Sky.Glow = .94;
        return {P, Front, Sky};
    });
    const Finish Pearl(0xffdea9, .98, 0., .88), Indigo(0x626c89, .98, 0., .32);
    Terra::Cloudbank(M, {7190., -951., 131.}, 1527., 373., 1.44, Indigo, Pearl);
    Terra::Cloudbank(M, {7050., 1271., 73.}, 1891., 216., .63, Indigo, Pearl);
    Terra::Cloudbank(M, {6020., -1719., 221.}, 1633., 507., 3.12, Indigo, Pearl);
    Terra::Cloudbank(M, {5671., 1512., 192.}, 749., 301., 2.17, Indigo, Pearl);
    Terra::Cloudbank(M, {5171., 626., 183.}, 523., 69., 1.14, Indigo, Pearl);
    M.Oval(V(6310, 941, 409), V(24, 154, 154), Finish(0xffce82, 1, 0, 6.4), 52, true);
    // Long folds descend from the skyline. Alternating spur directions
    // and asymmetric shoulders leave the keep clear against the light.
    for (int L = 0; L < 4; ++L)
    {
        const double X = 6740. - L * 1050.;
        constexpr uint32 Dye[] = {0x8fa5b4, 0x728c9e, 0x576e84, 0x374f65};
        auto Summit = [L](double Y) {
            const double T = Y * .0023 + L * 1.87;
            return 137. - L * 83. + 103. * sin(T) + 44. * cos(1.77 * T) + 18. * sin(5.9 * T + L) +
                   9. * cos(T * 14.6) + .11 * FMath::Abs(Y) - 105. * exp(-Y * Y * .00000167);
        };
        M.Patch(275, 5, [&](int I, int J) -> Mesh::PatchSample {
            const double Y = (I - 137) * (X + 1550.) * .003;
            const double T = J * .25;
            const double Slope = (Summit(Y - 51.) - Summit(Y + 51.)) / 102.;
            const double Ridge = Summit(Y);
            const V Point(X - 254. * T + 42. * cos(Y * .006), Y + 115. * T,
                          Ridge - T * (817. + Ridge * .54));
            const V N = V(-1., .34 * Slope, .21).GetSafeNormal();
            Finish Rock = Terra::Blend(Dye[L], 0x9db1be, .36 * T);
            Rock = Rock.As(Grain::Rock);
            Rock.Glow = .22;
            return {Point, N, Rock.Shade(1. - .24 * Slope * (1. - T))};
        });
        if (L > 1)
            for (int I = 0; I < 173; ++I)
            {
                const double Y = Rng.FRandRange(-2240., 2240.);
                const V Foot(X + 112., Y, Summit(Y) - 32.);
                const double Height = Rng.FRandRange(40., 121.);
                const double Stand = .57 + .43 * cos(Y * .014 + L);
                if (Stand > .16)
                    Terra::FirTree(M, Foot, V(0., 7. * sin(Y), Height * (.69 + .51 * Stand)),
                                   Finish(Grain::Needles, Dye[L]), Y, Terra::FirDetail::Skyline, .22, false, false);
            }
    }

    // The keep occupies the gap between the HUD panels and the two
    // silhouettes. A diagonal arched causeway leads the eye back to it.
    const V Crag(2820, 68, -216);
    for (int I = 0; I < 16; ++I)
    {
        const double Y = Rng.FRandRange(-321., 262.);
        const V P = Crag + V(Rng.FRandRange(-111., 163.), Y, 131. - FMath::Abs(Y) * .33);
        Terra::Outcrop(M, P, V(164., 139., 201.), Finish(Grain::Rock, 0x596676), .27);
    }
    M.Block(Crag + Up * 257, V(125, 167, 63), Finish(Grain::Stone, 0x7c6956));
    Keep(M, Crag + Up * 234, 252, 54, true);
    Keep(M, Crag + V(28, -96, 180), 210, 37, false);
    Keep(M, Crag + V(-74, 86, 180), 198, 46, true);
    Keep(M, Crag + V(-97, -183, 157), 153, 31, true);
    Keep(M, Crag + V(-100, 169, 149), 128, 34, false);
    Keep(M, Crag + V(-153, -48, 165), 148, 39, false);
    Keep(M, Crag + V(60, 62, 207), 301, 29, false);
    // A curtain wall planted into the rock, a recessed arched entrance
    // and a red standard that repeats the traveler's scarf at a distance.
    const V Gate(2490., 34., -56.);
    const Finish Stone(Grain::Stone, 0x8b755f, .86, 0., .14), Gold(Grain::Gold, 0xe0a854, .32, .99, .32);
    M.Block(Gate, V(31., 169., 113.), Stone.Shade(.84));
    M.Block(Gate + Front * 4. + Up * 97., V(36., 176., 9.), Finish(Grain::Stone, 0x584859));
    M.Block(Gate + Up * 109., V(42., 176., 5.), Stone.Shade(1.28));
    for (int K = -6; K <= 6; ++K)
        M.Block(Gate + V(-29., K * 26., 123.), V(9., 8., 11.), Stone);
    const V Door = Gate + Front * 35. + Up * 26.;
    const Finish Interior(Grain::Wood, 0x292237, .96, 0., .05);
    M.Block(Door - Up * 36., V(5., 36., 41.), Interior);
    M.Oval(Door + Up * 3., V(5., 36., 36.), Interior, 18, true);
    for (int S : {-1, 1})
    {
        const V Frame = Door + Right * (41. * S);
        M.Block(Frame - Up * 39., V(7., 7., 42.), Stone.Shade(1.43));
        const V Wing = Door + V(-11., 136. * S, -99.);
        Keep(M, Wing, S < 0 ? 211. : 184., S < 0 ? 31. : 29., S > 0);
        const V Banner = Door + V(-7., 76. * S, 72.);
        M.Block(Banner - Up * 44., V(3., 13., 45.), Finish(0x923a33).Woven(Grain::Canvas));
        M.Block(Banner, V(4., 18., 3.), Gold);
        M.Tri(Banner + V(-6., 0., -26.), Banner + V(-6., 9., -43.), Banner + V(-6., -9., -43.), Gold, Front);
        M.Stem(Frame + Right * 16. * S - Up * 14., Frame + Right * 16. * S + Up * 4., 4.1, 5.2,
               Finish(Grain::Crystal, 0xffb14f, .9, 0, 1.74), 7);
    }
    for (int K = 0; K < 11; ++K)
    {
        const double A = (K + .5) * UE_DOUBLE_PI / 11.;
        M.Block(Door + V(0., cos(A), sin(A)) * 42., V(8., K == 5 ? 11. : 7., 6.4),
                K == 5 ? Gold : Stone.Shade(1.26), FRotator(0., 0., -FMath::RadiansToDegrees(A)));
    }
    for (int I = 0; I < 6; ++I)
    {
        const V A(2572. - 22. * I, 195. + 101. * I, 131. - 8. * I);
        M.Block(A - Up * 111., V(25., 13., 111.), Finish(Grain::Stone, 0x635658));
        M.Block(A + V(-11., 50., -14.), V(29., 54., 9.), Finish(Grain::Stone, 0x7e6952), FRotator(0., 0., 4.5));
        M.Block(A + V(-15., 50., -2.), V(31., 54., 4.), Gold, FRotator(0., 0., 4.5));
        M.Block(A + Up * 6., V(26., 9., 14.), Stone.Shade(.82));
        for (int K = 0; K < 11; ++K)
        {
            const double T = (K + .5) * UE_DOUBLE_PI / 11.;
            const V Mid = A + V(-11., 50. + 43. * cos(T), -61. + 43. * sin(T));
            M.Block(Mid, V(31., 7.2, 7.4), Stone.Shade(K % 2 ? .78 : 1.21),
                    FRotator(0., 0., -FMath::RadiansToDegrees(T)));
        }
    }
    for (int I = 0; I < 6; ++I)
    {
        const V P(1730, 217 + I * 34, 221 + Rng.RandRange(7, 64));
        for (int S : {-1, 1})
            M.Tri(P, P + V(0, 9 * S, 8), P + V(0, 17 * S, 7 + I % 3), Finish(Grain::Feather, 0x364657), Front);
    }
}

double Terrain(double X, double Y)
{
    if (X < 130.)
        return FMath::SmoothStep(123., 345., -X) * (8. + 4. * sin(Y * .019));
    auto Knoll = [X, Y](double A, double B, double Depth, double Width) {
        const double U = (X - A) / Depth, W = (Y - B + .26 * (X - A)) / Width;
        return exp(-U * U - W * W);
    };
    const double Bank = 22. * Knoll(321., -342., 146., 191.) + 17. * Knoll(476., 392., 162., 269.);
    const double Hillside = 141. * Knoll(1275., -734., 512., 624.) +
                            92. * Knoll(1587., 463., 463., 474.) +
                            119. * Knoll(1197., 1012., 418., 462.) +
                            72. * Knoll(822., -244., 285., 412.) -
                            67. * Knoll(1390., -91., 528., 432.);
    const double Wash = 6. * sin(Y * .009 + X * .016) + 4.2 * sin(Y * .017 - X * .007);
    return FMath::SmoothStep(130., 437., X) * (Bank + Wash + Hillside - 88. * FMath::SmoothStep(1700., 2720., X));
}

// Layer loose sprays of needles over the broad shadow underneath each
// branch. Their silhouette receives most of the detail on nearby trees.
void Fir(Mesh &M, V P, double H, FRandomStream &Rng)
{
    const double Lean = Rng.FRandRange(-.09, .12);
    const double Depth = FMath::SmoothStep(472., 1730., P.X);
    Finish Needles = Terra::Blend(0x193b39, 0x4a7169, Depth + Rng.FRandRange(-.1, .12));
    const int Sprays = H > 204. ? 32 : H < 92. ? 13 : 19;
    Terra::Conifer(M, P, (Up + Right * Lean) * H, Needles.As(Grain::Needles), false, Rng, Sprays);
    // The vista has no shadow pass. Root each stand in a patch of
    // undergrowth that follows the same slope as the grass beneath it.
    if (H > 98.)
    {
        const Finish Fern = Terra::Blend(Needles, 0x55693b, .39);
        for (int S : {-1, 1})
        {
            const double X = P.X - H * .028, Y = P.Y + S * H * .061;
            const double Scale = H * (.91 + .23 * sin(P.Y + S));
            Terra::Canopy(M, V(X, Y, Terrain(X, Y) - 4.), V(.081, .124, .049) * Scale,
                          Fern.Shade(.76 + S * .13), .08 * S);
        }
    }
}

// A mass of leaves is painted in three planes. The sprays share the
// outer contour of the parent bough, so sunlit tips grow out of shade.
void OakCrown(Mesh &M, V P, V Size, double Key, bool Ivy = false)
{
    const Finish Pool(0x19463e, .93, .0, .18), Light(0x91ad45, .93, .0, .28);
    const Finish Shadow(Grain::Leaf, 0x173e42, .91, .0, .19), Gold(0xc6bd5c, .97, 0., .32);
    const double Warm = .26 + .14 * cos(Key * 1.79);
    const auto First = M.FirstVertex();
    Terra::Canopy(M, P, Size, Terra::Blend(Pool, Light, Warm), .27 * sin(Key), true);
    for (int I = 0; I < 4; ++I)
    {
        const double A = I * 1.53 + Key;
        const V Off(-.49 - .14 * sin(A), .67 * cos(A), .61 * sin(A));
        const V Root = P + Off * Size;
        const double Lit = FMath::SmoothStep(-.61, .91, .74 * Off.Z + .39 * Off.Y);
        const Finish Tone = Terra::Blend(Shadow, Light, .073 + .49 * Lit);
        if (I % 2 == 0)
            Terra::Canopy(M, Root, Size * V(.62, .54, .61), Tone, .33 * cos(A));
        const V Limb = Root + Front * (Size.X * .32);
        for (int K = 0; K < 4; ++K)
        {
            const double Angle = Key + K * 1.84 + .31 * I;
            const double Reach = Size.Z * (.47 + .18 * sin(3.1 * Angle));
            const V Foot = Limb + Size * V(-.08, .25 * sin(Angle), .22 * cos(Angle));
            const V End = V(-.42, sin(Angle) + .29 * Off.Y,
                            .69 * cos(Angle) + .57 * Off.Z - (Ivy ? .91 : .34)) * Reach;
            const Finish Pigment = Terra::Blend(Tone, Gold, .24 * Lit * (.5 + .45 * sin(Angle * 3.3)));
            Terra::Broadleaf(M, Foot, End, FMath::Min(6.7, Reach * .46), 2.6 * cos(Angle), Pigment);
        }
    }
    M.Breeze(First, P.Z, -Size.Z * 1.47, Ivy ? 4.3 : 5.6);
    M.Breeze(First, P.Z, Size.Z * 1.23, 4.4);
}

void OldOak(Mesh &M, V P, FRandomStream &Rng)
{
    const V Foot = P - Up * 23., Elbow = P + V(19., -73., 173.), Top = P + V(8., 64., 442.);
    auto Core = [&](double T) { return Terra::BendPoint(Foot, Elbow, Top, T); };
    Terra::Bole(M, Foot, Elbow, Top, 68., Bark, true);
    for (int I = 0; I < 7; ++I)
    {
        const double A = I * UE_DOUBLE_TWO_PI / 7. + .16 * cos(I * 2.3);
        const V N(cos(A), sin(A), 0.);
        const V Toe = P + N * (171. + 43. * cos(2.6 * I)) - Up * 14.;
        Terra::Buttress(M, P, Core(.31 + .081 * sin(2.3 * I)), Toe, 42., Bark, true);
    }
    // Leave a wedge between the long low bough and the rising leader.
    // Keep the hanging ends outside the silhouette of a raised weapon.
    const V Ends[] = {{-26., 183., 277.}, {-73., -102., 294.}, {53., 105., 382.},
                      {-12., 259., 418.}, {-66., -97., 467.}, {8., 66., 476.}};
    for (int I = 0; I < int(UE_ARRAY_COUNT(Ends)); ++I)
    {
        const V Base = Core(.36 + I * .103), Tip = P + Ends[I];
        const V Joint = FMath::Lerp(Base, Tip, .53) + V(-31., 22. * sin(I * 3.7), 37. + 21. * cos(I));
        Terra::Limb(M, Base, Joint, Tip, 31. - I * 2., 8., Bark);
        for (int J = 0; J < 3; ++J)
        {
            const V Bud = Terra::BendPoint(Base, Joint, Tip, .58 + J * .21);
            const V End = Bud + V(Rng.FRandRange(-38., 29.), Rng.FRandRange(-22., 49.), Rng.FRandRange(28., 67.));
            Terra::Limb(M, Bud, Bud + V(0., 18., 17.), End, 12., 3., Bark);
            OakCrown(M, End, V(55., 76., 37.) * Rng.FRandRange(.74, 1.13), I * 2.13 + J * 1.67);
        }
    }
}

double TrailCenter(double X)
{
    const double T = FMath::Max(0., (X - 406.) / 1716.);
    const double Bend = 147. * sin(8.7 * T + .1) + 31. * cos(15.3 * T) - 97. + T * 217.;
    const double Close = -7. - 73. * FMath::SmoothStep(96., 374., X);
    return FMath::Lerp(Close, FMath::Lerp(Bend, 29., FMath::SmoothStep(.76, .99, T)),
                       FMath::SmoothStep(278., 431., X));
}

double HalfTrail(double X)
{
    const double Verge = 57. * (1. - FMath::SmoothStep(73., 438., X));
    const double Rough = 1.7 * sin(X * .032) + 2.1 * sin(X * .016);
    return 34. + Verge - 14. * FMath::SmoothStep(398., 2220., X) + Rough;
}

void FieldRoad(Mesh &M, FRandomStream &Rng)
{
    // The spur turns off the battle lane and winds up towards the keep.
    // Both shoulders follow the actual meadow profile and soften at the
    // fork so there is no raised lip across the walkable path.
    M.Patch(133, 9, [](int I, int J) -> Mesh::PatchSample {
        const double X = 76. + I * 17.;
        const double Y = TrailCenter(X) + (J - 4) * .25 * HalfTrail(X);
        const double Shoulder = FMath::SmoothStep(2., 4.1, FMath::Abs(J - 4.));
        const double Far = FMath::SmoothStep(363., 1575., X);
        const Finish Earth = Terra::Blend(0x957647, 0xc5af7d, .21 + .62 * Far);
        const Finish Sod = Terra::Blend(0x577348, 0x88965d, FMath::SmoothStep(151., 555., X));
        Finish Dye = Terra::Blend(Earth, Sod, Shoulder * .97 + Far * .12);
        Dye = Terra::Blend(0x916f42, Dye, FMath::SmoothStep(72., 153., X));
        const double Rut = .972 + .051 * sin(.076 * X + .14 * Y) + .05 * cos(.021 * X - .067 * Y);
        const V N(Terrain(X - 4., Y) - Terrain(X + 4., Y), Terrain(X, Y - 4.) - Terrain(X, Y + 4.), 8.);
        const double Z = Terrain(X, Y) - 2.46 + .83 * FMath::SmoothStep(113., 407., X);
        return {V(X, Y, Z), N.GetSafeNormal(), Dye.As(Shoulder > .62 ? Grain::Grass : Grain::Soil).Shade(Rut)};
    });
    for (int I = 0; I < 21; ++I)
    {
        const double X = 493. + I * 65.;
        const double Y = TrailCenter(X) +
                         (I % 2 ? -1. : 1.) * Rng.FRandRange(94., 171.);
        if (I % 5 == 1 || FMath::Abs(Y) < 208. + .04 * X)
            continue;
        const V P(X, Y, Terrain(X, Y));
        const double H = Rng.FRandRange(21., 51.);
        Fir(M, P - Up * 12., 1.36 * H, Rng);
        if (I % 2)
            Fir(M, P + Right * 26. - Up * 8., 1.15 * H, Rng);
    }
}

void MeadowVerge(Mesh &M, FRandomStream &Rng)
{
    // Flattened, overlapping shoulder stones with a worn trough between
    // them. Leave the combat floor at z = -3 for the soles and shadow.
    for (int S : {-1, 1})
        for (int I = 0; I < 31; ++I)
        {
            const double Y = (I - 15) * 37. + Rng.FRandRange(-9., 9.);
            const double X = S * (124. + 16. * sin(Y * .018)) - 19. + Rng.FRandRange(-12., 13.);
            if (I % 7 == 2 || (S < 0 && FMath::Abs(Y) < 225.) ||
                (S > 0 && FMath::Abs(Y - TrailCenter(X)) < HalfTrail(X)))
                continue;
            const V P(X, Y, Terrain(X, Y) - 4.);
            const double R = Rng.FRandRange(8., 25.);
            Terra::Outcrop(M, P, V(R * .7, R, R * .43), Terra::Blend(0x826348, 0x5e5860, Rng.FRand()).As(Grain::Rock),
                           S > 0 ? .19 : .07);
        }
    for (int I = 0; I < 87; ++I)
    {
        const double Y = Rng.FRandRange(-550., 555.);
        const double X = Rng.FRandRange(-139., 125.);
        for (int J = 0; J < 4; ++J)
        {
            const double R = Rng.FRandRange(1.1, 5.1);
            const V P(X + Rng.FRandRange(-11., 15.), Y + Rng.FRandRange(-23., 19.), -3.47);
            Terra::Outcrop(M, P, V(R * .61, R, R * .42), Terra::Blend(0x705748, 0xb0925d, Rng.FRand()).As(Grain::Rock));
        }
    }
    for (int I = 0; I < 119; ++I)
    {
        const double Y = Rng.FRandRange(-595., 595.);
        const double X = Rng.FRandRange(-214., 110.);
        const V P(X, Y, Terrain(X, Y) - 2.67);
        const double R = Rng.FRandRange(2., 7.);
        const V Streak(0., Rng.FRandRange(8., 36.), .04);
        if (X > -136.)
            M.Quad(P - Streak, P + V(R, 0., 0.), P + Streak, P + V(-R * .48, 0., .05),
                   Finish(Grain::Soil, I % 3 ? 0x8d714c : 0xc3a56e).Shade(.9), Up);
    }
}

void Arch(Mesh &M, V P, FRandomStream &Rng)
{
    for (int S : {-1, 1})
    {
        V A = P + Right * (S * 155);
        for (int I = 0; I < 6; I++)
        {
            double R = I == 0 || I == 5 ? 60 : 47;
            M.Block(A + Up * (I * 43 + 20), V(R, R, 20.9), Sandstone.Shade(Rng.FRandRange(.65, 1.1)),
                    FRotator(0, Rng.FRandRange(-3, 3), 0));
        }
        for (int I = 0; I < 13; I++)
        {
            V B = A + V(Rng.RandRange(-92, 92), Rng.RandRange(-87, 84), 10);
            Terra::Outcrop(M, B, V(51, 46, 42) * Rng.FRandRange(.46, 1.18), Slate, .61);
        }
    }
    const V C = P + Up * 258;
    const CarvedArch Crown{Sandstone, Slate, Sandstone.Shade(.48), Sandstone.Shade(.76), Brass, Sandstone.Shade(1.24)};
    Crown.Build(M, C + Front * 24., 155.);
    for (int I = 0; I < 13; I++)
    {
        const double A = UE_DOUBLE_PI * (I + .5) / 13;
        V N(0, cos(A), sin(A));
        const double Wear = Rng.FRandRange(.65, 1.1);
        const V Coping = C + N * 185.;
        Terra::Outcrop(M, Coping, V(54, 41, 25), Finish(Grain::Rock, 0x5a674a).Shade(Wear), .61);
        if (I > 6)
            OakCrown(M, Coping + V(-49., -9., 11.), V(29., 46., 31.), 2.3 * I, true);
        if (I % 2)
        {
            V B = C + N * 199 + Front * 54;
            const auto First = M.FirstVertex();
            const int Count = Rng.RandRange(5, 21);
            for (int J = 0; J < Count; ++J)
            {
                const V A0 = B + V(-4., 7. * sin(J * .6), -J * 6.);
                const V Axis(-2., 11. * sin(2.41 * J), -12. - 4. * cos(4.27 * I));
                Terra::Broadleaf(M, A0, Axis, 6.2, 1.86, Finish(Grain::Leaf, 0x5b863a, .94, .0, .22));
            }
            M.Breeze(First, B.Z, -Count * 6., 3.8);
        }
    }
    // Taller broken buttresses and the creepers clinging to the old stone.
    for (int S : {-1, 1})
    {
        V Foot = P + V(-56, 155 * S, 0);
        for (int J : {-1, 1})
        {
            V Edge = Foot + Right * 40 * J;
            M.Stem(Edge, Edge + Up * 252, 11, 9, Slate, 28, true);
            for (int I : {32, 63, 201, 231})
                M.Stem(Edge + Up * I, Edge + Up * (I + 7), 14, 14, Brass.Shade(.51), 28, true);
        }
        for (int J = 0; J < 13; J++)
        {
            V B = Foot + V(Rng.RandRange(-40, -22), Rng.RandRange(-70, 67), Rng.RandRange(246, 380));
            const double RootZ = B.Z;
            const auto First = M.FirstVertex();
            int Len = Rng.RandRange(4, 28);
            for (int I = 0; I < Len; I++)
            {
                V D = B + V(0, 2 * sin(I * .55), -6);
                M.Stem(B, D, .95, .96, Bark, 4);
                V Sprig = D + V(-2, (I % 2 ? 1 : -1) * Rng.FRandRange(5, 13), -8);
                const Finish Paint = Terra::Blend(Finish(Grain::Leaf, 0x2b543b, .92, .0, .19), Finish(0x9da047, .95, .0, .26),
                                                   .46 + .39 * sin(J * 2.64 + I * .71));
                Terra::Broadleaf(M, B, Sprig - B, 5.3, I % 2 ? -1.7 : 1.7, Paint);
                B = D;
            }
            M.Breeze(First, RootZ, -6. * Len, 5.7);
        }
    }
    // A split-tail standard on the near pier.
    const V A = P + V(-68, -155, 256);
    M.Stem(A - Right * 56, A + Right * 56, 3, 3, Brass);
    auto Point = [A](double Y, double Z) {
        return A + V(-3.9 * sin(Z * .054 + Y * .14), Y + 7. * sin(Z * .018), -Z);
    };
    const auto Flag = M.FirstVertex();
    const Finish Cloth = Finish(0x751e2d).Woven(Grain::Canvas);
    const Finish Piping = Finish(0xeac171).Woven(Grain::Satin);
    M.Cloth([&](double I, double J) { return Point(I * 3. - 36., J * 3.); }, 24, 40, Cloth);
    for (int S : {-1, 1})
    {
        M.Cloth([&](double I, double J) {
            const double T = J / 14.;
            const double Y = S < 0 ? -36. + I * 3. : I * 3.;
            return Point(FMath::Lerp(Y, S * 36., T), 120. + T * 42.);
        }, 12, 14, Cloth);
        auto Stitch = [&](double Y, double Z) { return Point(Y, Z) + Front * 1.35; };
        for (int I = 0; I < 40; ++I)
            M.Stem(Stitch(S * 31., I * 3.), Stitch(S * 31., I * 3. + 3.), 1.46, 1.46, Piping, 6, true);
        for (int T : {-1, 1})
            for (int I = 0; I < 12; ++I)
            {
                auto Edge = [&](double U) { return Stitch(S * 18. * (1. - U), 63. + 33. * T * U); };
                M.Stem(Edge(I / 12.), Edge((I + 1.) / 12.), 1.74, 1.74, Piping, 6, true);
            }
    }
    M.Oval(Point(0., 63.) + Front * 1.5, V(2., 7., 12.), Brass, 16, true);
    M.Breeze(Flag, A.Z, -162., 7.3);
    // An iron lantern on the old stone pier.
    V Lamp(226, 412, 178);
    M.Stem(Lamp + Up * 58, Lamp + Up * 22, 1.4, 1.4, Iron);
    M.Stem(Lamp + Up * 58, Lamp + Up * 58 - Front * 72, 3, 3, Iron);
    M.Patch(13, 6, [&](int I, int J) -> Mesh::PatchSample {
        const double U = J / 5., A0 = (I % 12) * UE_DOUBLE_PI / 6.;
        const V N(cos(A0), sin(A0), -.13);
        const double Gleam = sin(UE_DOUBLE_PI * U) * (.81 + .19 * cos(3. * A0));
        const Finish Glass = Terra::Blend(Finish(Grain::Crystal, 0xd96326, .21, 0., .87),
                                          Finish(Grain::Crystal, 0xffdb81, .21, 0., 1.68), Gleam);
        return {Lamp + V(N.X, N.Y, 0.) * (10. + 3. * U) + Up * (28. * U - 16.), N.GetSafeNormal(), Glass};
    });
    M.Stem(Lamp - Up * 17., Lamp - Up * 14., 14., 12., Brass, 24, true);
    M.Stem(Lamp + Up * 11., Lamp + Up * 13., 16., 18., Brass, 24, true);
    M.Stem(Lamp + Up * 12, Lamp + Up * 27, 18, 2, Iron, 24, true);
    M.Stem(Lamp - Up * 23, Lamp - Up * 16, 3, 14, Brass.Shade(.6), 6);
    for (int I = 0; I < 6; I++)
    {
        V N(cos(I * 1.047), sin(I * 1.047), 0);
        M.Stem(Lamp - Up * 16 + N * 11, Lamp + Up * 13 + N * 14, 1.5, 1.55, Iron, 10, true);
    }
}

void Wildflower(Mesh &M, V P, double Height, Finish Dye, FRandomStream &Rng)
{
    const auto First = M.FirstVertex();
    V N(-.78, Rng.FRandRange(-.6, .6), .74);
    N.Normalize();
    V A, B;
    N.FindBestAxisVectors(A, B);
    V Head = P + V(Rng.FRandRange(-5, 5), Rng.FRandRange(-7, 7), Height);
    M.Tri(P - Right, P + Right, Head, Finish(Grain::Leaf, 0x5a821c), Front);
    M.Oval(Head, V(2.4, 2.4, 2.4), Finish(Grain::Leaf, 0xffa113, .8, 0, .75), 5);
    for (int J = 0; J < 6; J++)
    {
        V U = A * cos(J * 1.047) + B * sin(J * 1.047), W = U ^ N;
        V Tip = Head + U * (Height * .157) + N;
        M.Quad(Head, Tip + W * 2, Tip + U * 1.7, Tip - W * 2, Dye, N);
    }
    M.Breeze(First, P.Z, Height, FMath::Min(6.8, Height * .15));
}

// Short stems in separate root clumps lead the eye along the bend. The
// blooms behind the fighting line are smaller and quieter than the ones
// under the arch. Leave the space above them free for blade silhouettes.
void TrailFlowers(Mesh &M)
{
    enum class Kind { Buttercup, Daisy, Lavender };
    struct Clump
    {
        double X, Y, Height;
        Kind Flower;
        int Count;
    };
    const Clump Banks[] = {
        {143., -219., 19., Kind::Buttercup, 5}, {182., -232., 23., Kind::Lavender, 3},
        {247., 32., 15., Kind::Buttercup, 4},   {312., -2., 14., Kind::Daisy, 3},
        {391., 27., 12., Kind::Buttercup, 2},   {458., 79., 11., Kind::Lavender, 3},
        {186., 302., 22., Kind::Daisy, 4},      {154., 338., 24., Kind::Lavender, 5},
        {138., 369., 17., Kind::Buttercup, 3},
    };
    FRandomStream R(786);
    for (const Clump &Bank : Banks)
    {
        const bool Tall = Bank.Flower == Kind::Lavender, Pale = Bank.Flower == Kind::Daisy;
        const Finish Petal(Grain::Leaf, Tall ? 0xada0ed : Pale ? 0xffedc9 : 0xffbf38, .92, 0., .31);
        for (int J = 0; J < Bank.Count; ++J)
        {
            const double X = Bank.X + R.FRandRange(-9., 8.);
            const double Y = Bank.Y + (J - (Bank.Count - 1) * .5) * 9. + R.FRandRange(-2.7, 2.6);
            const double H = Bank.Height * R.FRandRange(.81, 1.26);
            const V Root(X, Y, Terrain(X, Y) - 4.4);
            const V Head = Root + V(-1.7, R.FRandRange(-4., 5.), H);
            const Finish Green = Terra::Blend(0x4e693c, 0x919744, R.FRandRange(.15, .85)).As(Grain::Leaf);
            const auto First = M.FirstVertex();
            M.Tri(Root - Right * .82, Root + Right * .82, Head, Green, Front);
            for (int K = -2; K <= 2; ++K)
            {
                const V Blade(-1.6, K * H * .184, H * R.FRandRange(.35, .72));
                Terra::Leaf(M, Root, Blade, 1.36, K * .41, Green);
            }
            if (Tall)
            {
                for (int K = 0; K < 5; ++K)
                {
                    const V Tip = Head + V(-.3, (K % 2 ? 1. : -1.) * (1.9 - .34 * K), 2.27 * K - 4.);
                    Terra::Leaf(M, Tip - Up * 2.7, Up * 5.1, 1.88, .42, Petal.Shade(.81 + .23 * K));
                }
            }
            else
            {
                const double Radius = H * (Pale ? .276 : .212);
                const V Normal = V(-1., .14 * J, .51).GetSafeNormal();
                V A, B;
                Normal.FindBestAxisVectors(A, B);
                for (int K = 0; K < 6; ++K)
                {
                    const double T = J * .49 + K * UE_DOUBLE_PI / 3.;
                    const V U = (A * cos(T) + B * sin(T)) * Radius;
                    const V Mid = Head + U * .67, Width = (U ^ Normal) * .31;
                    M.Quad(Head, Mid - Width, Head + U + Normal * .7, Mid + Width, Petal, Normal);
                }
                M.Oval(Head + Normal * .74, {1.32, 1.32, 1.32}, Finish(Grain::Leaf, 0xd57a1d, .93, 0., .33), 6, true);
            }
            M.Breeze(First, Root.Z, H, H * .16);
        }
    }
}

}

void Landscape(Mesh &Ground, Mesh &Vista)
{
    // Each layer gets its own repeatable stream. Moving a stone will never
    // change the skyline, the location of a flower, or a gameplay roll.
    FRandomStream SkySeed(103), Woods(312), Road(472), Bank(845), Flora(77);
    Horizon(Vista, SkySeed);
    Ground.Hills(Terrain);
    FieldRoad(Vista, Road);
    for (int I = 0; I < 83; ++I)
    {
        const double X = Woods.FRandRange(693., 2160.);
        const double Y = Woods.FRandRange(-1210., 1210.);
        if (FMath::Abs(Y) < 245. + X * .139 || FMath::Abs(Y) > (X + 1550.) * .41)
            continue;
        Fir(Vista, V(X, Y, Terrain(X, Y) - 21.), Woods.FRandRange(106., 332.), Woods);
    }
    for (int S : {-1, 1})
        for (int I = 0; I < 5; ++I)
        {
            const double X = 434. + I * 91.;
            const double Y = S * (391. + I * 48. + Woods.FRandRange(-19., 63.));
            Fir(Vista, V(X, Y, Terrain(X, Y) - 9.), Woods.FRandRange(200., 359.), Woods);
        }
    OldOak(Ground, V(211, -489, -4), Woods);
    Arch(Ground, V(360, 601, -3), Bank);
    for (int S : {-1, 1})
        for (int I = 0; I < 19; ++I)
        {
            const double X = Bank.FRandRange(107., 387.);
            const double Y = S * Bank.FRandRange(314., 656.);
            const double W = Bank.FRandRange(25., 88.);
            const V P(X, Y, Terrain(X, Y) - 18.);
            Terra::Outcrop(Ground, P, V(W, W * 1.27, W * Bank.FRandRange(.48, 1.33)),
                           Slate.Shade(Bank.FRandRange(.69, 1.2)), Bank.FRandRange(.11, .57));
        }
    MeadowVerge(Ground, Road);
    TrailFlowers(Ground);

    // Group blades by root and pigment. Distant grasses lean into the wind
    // in long, muted bands. The quiet middle leaves room for moving steel.
    for (int I = 0; I < 1184; ++I)
    {
        const double X = I % 4 ? Flora.FRandRange(118., 479.) : Flora.FRandRange(-332., -139.);
        const double Y = Flora.FRandRange(-655., 641.);
        const double Frame = FMath::SmoothStep(149., 362., FMath::Abs(Y));
        const double Along = FMath::Abs(Y - TrailCenter(X));
        // Short, splayed blades in the middle read like detached sprigs.
        // Reserve dense, tall clusters for the banks, clearing both the
        // walking track and the view between blade and opponent.
        if ((X < 0. && Frame < .35) || (X > 0. && Along < HalfTrail(X) + 15.) ||
            Frame < .035 || (Frame < .38 && I % 6))
            continue;
        const double H = Flora.FRandRange(20., 46.) * (.46 + Frame * .71);
        const double Lean = sin(Y * .022 + X * .013) * H * .17;
        const double Warm = .39 + .29 * sin(Y * .033 + X * .019) + Flora.FRandRange(-.11, .12);
        Finish Grass = Terra::Blend(0x315642, 0xb7b650, Warm);
        Grass = Terra::Blend(Grass, 0x869548, .73 * (1. - Frame));
        if (X < 0.)
            Grass = Terra::Blend(0x27362e, 0x736b35, Warm);
        Grass = Grass.As(Grain::Grass);
        for (int J = -3; J <= 3; ++J)
        {
            const double B = Y + J * 2.17 + 3.73 * sin(I * 2.31 + J);
            const double Rise = X + 9.7 * sin(J * 1.62 + .39 * I);
            const V Root(Rise, B, Terrain(Rise, B) - 6.2);
            const V Shoot(Flora.FRandRange(-.18, .12) * H, Lean + J * H * .079, H * Flora.FRandRange(.74, 1.28));
            const auto First = Ground.FirstVertex();
            if (I % 4 == 1 && H > 28.)
                Terra::Leaf(Ground, Root, Shoot + Right * (J * 4.3), 5.8, -J * .89, Grass);
            else
                Ground.Tri(Root - Right * 1.78, Root + Right * 1.78, Root + Shoot,
                           Grass.Shade(Flora.FRandRange(.87, 1.31)), Front + Up);
            Ground.Breeze(First, Root.Z, Shoot.Z, FMath::Min(6.2, Shoot.Z * .17));
        }
        if (I % 17 == 0 && X < 305. && Frame > .31)
        {
            const uint32 Petals[] = {0xf8dd98, 0xefae47, 0xffedcc, 0xb293dd, 0xda5839};
            const Finish Bloom(Grain::Leaf, Petals[Flora.RandRange(0, 4)], .93, 0., .26);
            for (int J = 0; J < 3; ++J)
            {
                const V Root(X, Y + J * 11., Terrain(X, Y) - 3.);
                Wildflower(Ground, Root, H * Flora.FRandRange(.88, 1.14) + 9., Bloom, Flora);
            }
        }
    }
    for (int S : {-1, 1})
        for (int I = 0; I < 39; ++I)
        {
            const double Y = S * Flora.FRandRange(299., 486.);
            const double X = Flora.FRandRange(-344., -216.);
            const V P(X, Y, Terrain(X, Y) - 4.);
            const V B = P + V(0, S * 12., Flora.FRandRange(39., 88.));
            const auto First = Ground.FirstVertex();
            Ground.Stem(P, B, .88, .73, Finish(Grain::Grass, 0x666131), 4);
            Terra::Leaf(Ground, P, V(-5., -S * 22., 51.), 4., S * 5., Finish(Grain::Grass, 0x667039));
            Terra::Leaf(Ground, B, V(0., S * 7., 22.), 2.6, 1., Finish(Grain::Grass, 0xbe9245));
            Ground.Breeze(First, P.Z, B.Z - P.Z + 16., 6.7);
        }
}
} // namespace Meadow

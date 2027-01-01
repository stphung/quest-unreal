#include "QuestTerrainArt.h"

namespace Meadow::Terra
{
namespace
{
const V Up(0., 0., 1.), Right(0., 1., 0.);
constexpr double Circle = 2. * UE_DOUBLE_PI;

// For distant mountain silhouettes one folded face each side is enough.
// Interleave unequal hooks. The broken edge must survive at a few pixels.
void RidgeFir(Mesh &M, V P, V Rise, double Key, double Width, Finish Dye, bool Alpine)
{
    const int Crown = Alpine ? 21 : 12;
    for (int S : {-1, 1})
        M.Patch(3, Crown + 2, [&](int I, int J) -> Mesh::PatchSample {
            const int Tier = J / 3;
            const double U = Tier * (Alpine ? .13 : .22);
            const double Wave = sin(Key + Tier * 2.32 + S * 1.61);
            const double T = J == 0 ? -.024 : J == Crown ? .91
                             : U + (J % 3 == 2 ? .14 : J % 3 == 1 ? .062 : .0) * (Alpine ? .61 : 1.) + (Alpine ? .022 : .042) * Wave;
            const V Axis = P + Rise * T;
            const V Reach = Right * (S * Width * (1. - .88 * U));
            const V Hook = Reach * (J % 3 == 1 ? 1.03 + .23 * Wave : J % 3 ? .36 : .22);
            const V Edge = Axis + Hook - Up * (Width * .14 * (1. - U));
            const V Q = I == 1 ? Axis - V(.24, 0., 0.) * Width : I == (S > 0 ? 0 : 2) ? Edge : Axis - Reach * .12;
            return {J == Crown + 1 ? P + Rise * 1.06 : Q,
                    V(-1., S * .28, .21).GetSafeNormal(),
                    Dye.Shade(.73 + S * .13 + .35 * T + .11 * Wave)};
        });
}

// A bough has a heavy, shaded keel, two broken shoulders and a much
// narrower sun plane. The tip kicks up beyond the sag of the branch.
void Spray(Mesh &M, V Joint, V Out, double Reach, double Drop, double Key, Finish Dye, FirDetail Detail, bool Snow)
{
    const bool Fine = Detail == FirDetail::Specimen;
    const bool Forked = Detail == FirDetail::Forked;
    const V Side = Up ^ Out;
    const Finish Pool = Blend(Dye, Finish(0x112f38, .94, 0., .12), .44).Shade(.68);
    const Finish Light = Blend(Dye, Finish(0x98aa54, .92, 0., .18), .22);
    const Finish Frost(0xd0e5ee, .96, 0., .16);
    const Finish Cap = !Snow ? Light : Dye.Kind == Grain::Needles ? Frost.As(Grain::Snow) : Frost;
    const int Rows = Forked ? 11 : Fine ? 6 : 4;
    M.Patch(5, Rows, [&](int I, int J) -> Mesh::PatchSample {
        const int K = I % 4;
        const double T = J / double(Rows - 1);
        const bool Wing = K == 0 || K == 2;
        const double S = K == 0 ? 1. : K == 2 ? -1. : 0.;
        const double Arc = 4. * T * (1. - T);
        const double Sweep = .19 * sin(Key) * T * T;
        const double Hook = .236 * T * T * T * T;
        const V Axis = Joint + (Out * T + Side * Sweep + Up * (Hook - Drop * T - .12 * Arc)) * Reach;
        const double Bulk = (1. - T) * (.37 + .39 * Arc);
        // Stagger the fans on either side of the ridge. Keep the forward
        // sweep below half a row so the tips don't fold through the keel.
        if (Forked && Wing)
        {
            const bool Tip = (J % 2 == 0) == (K == 2);
            const double Vary = sin(Key + S * 1.8 + J * 1.73);
            const double Width = (Tip ? .88 : .46) + .11 * Vary;
            const double Lead = Tip ? .045 * Arc : 0.;
            const V Rib = (Side * (S * Width) - Up * (.18 + .12 * Vary)) * Bulk + Out * Lead;
            const V Face = (Side * S + Out * (Tip ? .64 : -.11) + Up * (.18 + .36 * Vary)).GetSafeNormal();
            const Finish Edge = Blend(Pool, Dye, .65 + .18 * Vary);
            return {Axis + Rib * Reach, Face, Edge.Shade((Tip ? 1.32 : .72) + .18 * T)};
        }
        const double Cut = Wing && Fine && (I + J + (K == 2 ? 1 : 0)) % 2 ? .68 : 1.;
        const V Rib = (Side * (S * Cut) + Up * (K == 1 ? .65 : K == 3 ? -.49 : -.19)
                        + Out * (Wing ? .56 * Cut * Arc : .0)) * (Reach * Bulk);
        const V N = (Out * .44 + Side * S + Up * (K == 1 ? 1. : K == 3 ? -1. : .08)).GetSafeNormal();
        const Finish Edge = Blend(Pool, Dye, .46 + .26 * S + .24 * T);
        const Finish Paint = K == 1 ? Cap : K == 3 ? Pool : Snow && Cut == 1. ? Blend(Edge, Cap, .39) : Edge;
        return {Axis + Rib, N, Paint.Shade(.84 + .29 * T + .09 * sin(Key + J))};
    });
    if (Fine)
        for (int S : {-1, 1})
        {
            const double T = .53 + .09 * S * sin(Key);
            const V Root = Joint + (Out * T - Up * (T * Drop + .09)) * Reach;
            const V End = Root + (Out * .39 + Side * (.42 * S) + Up * (.08 - Drop * .31)) * Reach;
            const V Fold = Root + (Out * .14 + Side * (.34 * S) - Up * .11) * Reach;
            M.Tri(Root, Fold, End, Dye, Side * S + Up);
            M.Tri(Root - Up * (.12 * Reach), End, Fold, Pool, Side * S - Up);
        }
}
} // namespace

void FirTree(Mesh &M, V Foot, V Rise, Finish Needles, double Seed, FirDetail Detail,
             double Spread, bool Snow, bool Wind)
{
    const int First = M.FirstVertex();
    const double H = Rise.Z, Key = Seed * 2.39996;
    const double Width = H * Spread * (.94 + .13 * sin(Key * 1.37));
    if (Detail == FirDetail::Skyline || Detail == FirDetail::Alpine)
        RidgeFir(M, Foot, Rise, Key, Width, Needles, Detail == FirDetail::Alpine);
    else
    {
        const bool Fine = Detail == FirDetail::Specimen;
        const V Bow = V(.017 * sin(Key), .036 * cos(Key), 0.) * H;
        auto Spine = [&](double T) { return Foot + Rise * T + Bow * (4. * T * (1. - T)); };
        Finish Wood = Blend(Finish(0x4e3430, .91, 0., .09), Needles, .34);
        if (Needles.Kind == Grain::Needles)
            Wood = Wood.As(Grain::Bark);
        // One indexed spine follows the same bow as every joint. The
        // leader widens once more under the last sprays and closes to a point.
        M.Patch(7, 7, [&](int I, int J) -> Mesh::PatchSample {
            constexpr double Station[] = {-.045, .08, .32, .57, .78, .87, 1.035};
            constexpr double Radius[] = {.047, .029, .022, .016, .011, .034, 0.};
            const double A = (I % 6) * Circle / 6. + Key;
            const V N(cos(A), sin(A), 0.);
            const Finish Paint = J < 4 ? Wood : Needles;
            return {Spine(Station[J]) + N * (H * Radius[J]), N, Paint.Shade(.9 + .24 * N.Y)};
        });
        // A spiral, with occasional bare sectors on the exposed side.
        // Shorten the upwind arms of the same tree together.
        const int Arms = Fine ? 32 : 17;
        for (int I = 0; I < Arms; ++I)
        {
            const double T = I / double(Arms - 1);
            const double A = Key + I * 2.39996 + .24 * sin(Key + I * 1.17);
            const V Out(cos(A), sin(A), 0.);
            const double Lee = cos(A - Key * .72);
            if (Lee < -.69 && T > .26 && T < .74 && sin(Key + 9. * T) > -.24)
                continue;
            const double U = .293 + .66 * T + .027 * sin(Key + 14. * T);
            const double Length = Width * (1. - .81 * T) * (1. + .17 * Lee + .14 * sin(I * 3.7 + Key));
            const double Drop = .33 + .23 * T + .13 * sin(A * 3. + T) + (Snow ? .13 : 0.);
            const double Light = .75 + .37 * T + .14 * Out.Y + .09 * sin(3.2 * A);
            Spray(M, Spine(U), Out, Length, Drop, A, Needles.Shade(Light), Detail, Snow);
        }
        const V Fork = (Up + Right * (.29 * sin(Key))) * (.093 * H);
        M.Stem(Spine(.92), Spine(.92) + Fork, .084 * Width, .001 * H, Needles.Shade(.88), 4);
    }
    if (Wind)
        M.Breeze(First, Foot.Z, H, FMath::Min(Snow ? 4.6 : 7.3, H * .042));
}

void Conifer(Mesh &M, V P, V Rise, Finish Needles, bool Snow, FRandomStream &Seed, int Tips)
{
    // The caller's stream also places neighbouring trees and terrain.
    // Retain its historical sample count, independent of mesh detail.
    const double Key = Seed.FRand() * 97.;
    for (int I = 1; I < Tips; ++I)
        Seed.FRand();
    FirTree(M, P, Rise, Needles, Key, Tips >= 18 ? FirDetail::Specimen : FirDetail::Stand, .274, Snow);
}

// Deliberately uneven rings. The two low ones take the force out into the
// roots. Above them a handful of long ridges run up into the fork.
void Bole(Mesh &M, V Foot, V Elbow, V Crown, double Radius, Finish Bark, bool Close)
{
    const double Key = .017 * Foot.X + .113 * Foot.Y;
    const int Sides = Close ? 32 : 14;
    Bark = Bark.As(Grain::Bark);
    const Finish Hollow = Blend(Bark, Finish(0x201e32, .94, 0., .11), .61);
    const Finish Ridge = Blend(Bark, Finish(0xbe753d, .9, 0., .22), Close ? .68 : .31);
    const Finish Moss = Blend(Bark, Finish(0x496046, .95, 0., .11), .46);
    M.Patch(Sides + 1, 11, [&](int I, int J) -> Mesh::PatchSample {
        if (J == 10)
            return {Crown + Up * (.23 * Radius), Up, Ridge};
        constexpr double Levels[] = {0., .046, .095, .17, .29, .43, .58, .71, .88, 1.};
        constexpr double Width[] = {1.53, 1.39, 1.19, 1.05, .94, .88, .92, .72, .55, .29};
        const double T = Levels[J], A = (I % Sides) * Circle / Sides;
        const double Turn = A + .18 * sin(7. * T + Key) + .21 * T;
        const double GrainLine = cos(5. * A + Key + T * 2.2) + .46 * sin(8. * A - T * 3.);
        const double Flute = FMath::SmoothStep(-.42, .78, GrainLine);
        const V Out(cos(Turn), sin(Turn), 0.);
        const double R = Radius * Width[J] * (.9 + .19 * Flute + .072 * sin(3. * A));
        const V Axis = BendPoint(Foot, Elbow, Crown, T);
        const V N = (Out + (Up ^ Out) * (.23 * sin(5. * A + Key + T * 2.2)) + Up * (J < 3 ? .39 : .06)).GetSafeNormal();
        const double Streak = FMath::SmoothStep(.59, .98, GrainLine + .31 * Out.Y + .21 * cos(10. * T + Key));
        Finish Timber = Blend(Hollow, Ridge, .41 * Flute + .59 * Streak);
        Timber = Blend(Timber, Moss, (1. - FMath::SmoothStep(.04, .22, T)) * (.3 + .27 * sin(A * 3.)));
        return {Axis + Out * R, N, Timber.Shade(.82 + .16 * N.Y + .23 * Flute)};
    });
}

void Buttress(Mesh &M, V Foot, V Chest, V End, double Radius, Finish Bark, bool Close)
{
    // The long ridge sits above a broad embedded skirt. A lateral dogleg
    // lets the toe flow around a rock instead of ending in a blunt tube.
    const V Out = (End - Foot).GetSafeNormal2D();
    const V Side = Up ^ Out;
    const double Key = .032 * End.X + .049 * End.Y;
    const Finish Shade = Blend(Bark, 0x251e31, .46).As(Grain::Bark);
    const Finish Light = Blend(Bark, 0xa7683c, .46);
    const int First = M.FirstVertex();
    // Round the shoulders where the roots fill the foreground. Preserve
    // the embedded edge so the toe still disappears into uneven ground.
    const int Half = Close ? 10 : 3;
    M.Patch(2 * Half + 1, 6, [&](int I, int J) -> Mesh::PatchSample {
        constexpr double Run[] = {0., .27, .51, .71, .9, 1.};
        constexpr double Lift[] = {1., .8, .43, .22, .096, 0.};
        constexpr double Girth[] = {1., .94, .86, .64, .4, .11};
        const double T = Run[J], U = (Half - I) / double(Half), W = Girth[J] * Radius;
        const V Base = FMath::Lerp(Foot, End, T) + Side * (Radius * .47 * sin(7. * T) * sin(Key));
        const V Spine = Base + (Chest - Foot) * Lift[J];
        const double Edge = Close ? U * U : FMath::Abs(U);
        const double Rib = Close ? .06 * (1. - Edge) * cos(U * 9. + Key + T * 3.) : 0.;
        const V Q = FMath::Lerp(Spine, Base - Up * (.46 * W), Edge) + (Side * U + Up * Rib) * W;
        const V N = (Side * (1.6 * U) + Up * (.98 - .84 * Edge) + Out * Lift[J]).GetSafeNormal();
        const double Glint = FMath::SmoothStep(-.52, .82, 1. - 2. * Edge + .47 * U + .24 * sin(Key + T * 5.));
        return {Q, N, Blend(Shade, Light, Glint).Shade(.71 + .21 * N.Y + .16 * cos(Key))};
    });
    M.AlongTimber(First, Chest - End);
}
} // namespace Meadow::Terra

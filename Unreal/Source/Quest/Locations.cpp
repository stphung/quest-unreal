#include "MeadowMesh.h"
#include "CarvedArch.h"
#include "FishingKit.h"
#include "Forging.h"
#include "QuestLandscapeBrush.h"
#include "QuestShore.h"

namespace Meadow
{
namespace
{
const V Up(0, 0, 1), Right(0, 1, 0), Front(-1, 0, 0);
const Finish Mortar(Grain::Stone, 0x343247, .88), Iron(Grain::Iron, 0x465979);
const Finish Brass = Forging::Brass;
const Finish Ash(0x453433);

// A cut stop at the crown of a vault or the junction of a pier. The
// recessed bevel, rim and four facets read under either fire or skylight.
void CarveSeal(Mesh &M, V Origin, V Axis, V Across, Finish Setting, Finish Inset)
{
    const V Corner[] = {Axis, Across, -Axis, -Across, Axis};
    const Finish Groove(Grain::Iron, 0x161625, .73);
    for (int I = 0; I < 4; ++I)
    {
        const V A = Corner[I], B = Corner[I + 1];
        const V Lip = Origin + Front * 2.4;
        M.Quad(Origin + A, Origin + B, Lip + B * .78, Lip + A * .78, Groove, Front);
        M.Quad(Lip + A * .78, Lip + B * .78, Lip + B * .58 + Front, Lip + A * .58 + Front,
               Setting.Shade(I == 0 || I == 3 ? 1.26 : .73), Front + A * .024 + B * .024);
        M.Tri(Lip + A * .58 + Front, Lip + B * .58 + Front, Lip + Front * 6.,
              Inset.Shade(.67 + .41 * cos(1.57 * I)), Front);
    }
}

void Archway(Mesh &M, V Center, int R, int H, Finish Paint, bool Gate, bool Dressed = false)
{
    const Finish Reveal(Grain::Stone, 0x7294b2, .77, 0, .19), EdgeMetal(Grain::Bronze, 0x966940, .43);
    const bool Nave = Dressed && FMath::Abs(Center.Y) < 1.;
    const Finish Line(Grain::Bronze, 0xd5965e, .44, .91, .085);
    const Finish Raised(Grain::Gold, 0xf3b557, .37, .95, .16);
    for (int S : {-1, 1})
    {
        V Root = Center + Right * S * R;
        for (int I = 0; I < 6; I++)
            M.Block(Root + Up * (H * (I + .5) / 6.), V(37, I == 0 || I == 5 ? 38 : 28, H / 12. - 1),
                    Paint.Shade(.75 + .15 * (I % 3)));
        for (int Z : {0, H})
            M.Block(Root + Up * Z, V(44, 43, 8), Paint);
        if (Dressed)
        {
            const V Foot = Root + Front * 35.;
            for (int Flute : {-1, 1})
            {
                const V Bottom = Foot + Right * (Flute * 21.);
                M.Stem(Bottom, Bottom + Up * H, 7.4, 6.9, Paint.Shade(1.28), 9);
                M.Stem(Bottom + Up * 8., Bottom + Up * 31., 11., 7., Paint, 9);
                M.Stem(Bottom + Up * (H - 31.), Bottom + Up * (H - 9.), 7., 13., Paint, 9);
            }
            for (double Level : {11., H - 12.})
                M.Block(Root + Up * Level, V(46., 44., 2.5), EdgeMetal.Shade(.72));
            const V Block = Foot + Up * H;
            M.Block(Block, V(13., 37., 12.), Paint.Shade(1.41));
            CarveSeal(M, Block + Front * 13.7, Up * 14., Right * 11., EdgeMetal, Iron);
        }
    }
    const V Spring = Center + Up * H;
    if (Dressed)
    {
        const Finish Stone = Terra::Blend(Paint, Reveal, Nave ? .31 : .084);
        const CarvedArch Arch{Stone.Shade(Nave ? 2.36 : 1.64), Paint.Shade(.47), Iron, EdgeMetal,
                              Nave ? Line : EdgeMetal, Nave ? Raised : Line};
        Arch.Build(M, Spring, R);
    }
    else
    {
        for (int I = 0; I < 19; ++I)
        {
            const double A = UE_DOUBLE_PI * (I + .023) / 19.;
            const double B = UE_DOUBLE_PI * (I + .977) / 19.;
            const V N(0., cos(A), sin(A)), T(0., cos(B), sin(B));
            const bool Key = I == 9;
            const double Outer = R + (Key ? 48. : 36.);
            const double Inner = R - (Key ? 38. : 31.);
            const double Depth = Key ? 49. : 41.;
            const V L = Spring + N * Outer, Q = Spring + T * Outer;
            const V U = Spring + N * Inner, W = Spring + T * Inner;
            const V Edge = Front * Depth;
            Finish Dye = Paint.Shade(.87 + .15 * sin(4.1 * I));
            M.Quad(L + Edge, Q + Edge, W + Edge, U + Edge, Dye, Front);
            M.Quad(L + Edge, Q + Edge, Q - Edge, L - Edge, Dye, N + T);
            M.Quad(U + Edge, W + Edge, W - Edge, U - Edge, Dye.Shade(.61), -N - T);
            M.Quad(U + Edge, W + Edge, W + T * 5. + Edge + Front * 2.,
                   U + N * 5. + Edge + Front * 2., Dye.Shade(1.31), Front);
            M.Quad(L + Edge, Q + Edge, Q - T * 3. + Edge + Front,
                   L - N * 3. + Edge + Front, Dye.Shade(1.22), Front);
        }
    }
    if (Gate)
    {
        for (int I = -6; I <= 6; I++)
        {
            V B = Center + Right * I * R / 7.;
            M.Stem(B, B + Up * (H + R * sqrt(1. - I * I / 49.)), 5, 5, Iron);
        }
        for (int I : {1, 3, 5, 7})
            M.Block(Center + Up * I * H / 6, V(7, R, 7), Iron);
    }
}

// The collar beds into a pair of stone courses. A curved saddle spreads
// the weight of the stone beyond the narrow band, under both pointed ends.
void PierCollar(Mesh &M, V Seat, double Radius)
{
    const Finish Rim = Forging::Gilt.Shade(1.2);
    const Finish Sapphire(Grain::Crystal, 0x4caec6, .2, 0., .29);
    Forging::Turn(M, Up, {
        {-10., Radius - 5., .56, Forging::Oxide}, {-9., Radius - 1., .84, Brass},
        {-7., Radius + 1., 1.2, Rim}, {-5., Radius + .5, .95, Brass},
        {-4., Radius, .59, Forging::BlueSteel}, {4., Radius, 1., Forging::BlueSteel},
        {5., Radius + .5, .92, Brass}, {7., Radius + 1., 1.31, Rim},
        {9., Radius - 1., 1., Brass}, {10., Radius - 5., .65, Forging::Oxide}}, Seat);

    // Lay out the chasing on a flat strip then wrap it onto the turned
    // face. The two rivets, shoulders and bezel share its curvature.
    const int32 First = M.FirstVertex();
    const V Face = Seat + Front * Radius;
    M.Patch(33, 9, [&](int I, int J) -> Mesh::PatchSample {
        const double Q = (I - 16.) / 16.;
        const double Half = 3.1 + 17. * FMath::Pow(1. - FMath::Abs(Q), 2.);
        const double T = (J - 4.) / 4.;
        const V Point = Face + Right * (Q * 35.) - Up * (T * Half);
        const double Bevel = FMath::Abs(T) > .8 ? -1.6 : 1.45 + .6 * cos(T * 3.);
        const V N = Front - Up * (T * T * T) + Right * (.43 * Q);
        return {Point + Front * Bevel, N.GetSafeNormal(), J < 2 || J > 6 ? Brass : Forging::Steel.Shade(.72)};
    });
    for (int S : {-1, 1})
    {
        const V Stud = Face + Right * (S * 31.);
        M.Oval(Stud, {3., 4.6, 4.6}, Forging::Oxide, 14, true);
        M.Oval(Stud + Front * 2., {2.6, 3.1, 3.1}, Rim, 14, true);
    }
    CarveSeal(M, Face + Front * 2.1, Up * 17., Right * 13.5, Rim, Sapphire);
    M.Reshape([&](V Point) {
        const double A = (Point.Y - Seat.Y) / Radius;
        return Seat + (Front * cos(A) + Right * sin(A)) * (Seat.X - Point.X) + Up * (Point.Z - Seat.Z);
    }, First);
}

// The short ruins and the intact piers share a foot. Place the collar
// against the actual neck, clear of the projecting capital.
void ReefPier(Mesh &M, V A, double H, Finish Stone)
{
    const Finish Lip = Stone.Shade(1.26);
    Forging::Turn(M, Up, {{0., 57., .67, Stone}, {18., 57., .96, Stone}, {22., 54., 1., Lip},
                   {26., 54., .88, Stone}, {29., 49., .76, Stone}, {33., 48., 1., Lip},
                   {H - 47., 34., .92, Stone}, {H - 15., 34., 1., Stone},
                   {H - 10., 45., .76, Stone}, {H - 4., 45., 1., Lip}, {H, 42., .9, Stone}}, A, .054, 48);
    PierCollar(M, A + Up * (H - 31.), 37.);
}

void TideThrone(Mesh &M, Finish Stone, Finish Pearl, Finish Glow)
{
    // Seven coursed steps. The coping overhangs the riser and catches
    // the shafts from above, with a brass line below the landing.
    for (int I = 0; I < 7; ++I)
    {
        const V P(658., 0., 13. * I);
        const double X = 291. - I * 24., Y = 322. - I * 26.;
        M.Block(P, {X, Y, 7.}, Stone.Shade(.58 + .04 * I));
        if (I == 6)
            M.Block(P, {X + 1., Y + 1., 2.}, Brass);
        const int Count = 9 - 2 * (I / 3);
        const double W = (Y + 2.) / Count;
        for (int J = 0; J < Count; ++J)
            Terra::Paver(M, P + V(0., (2 * J + 1 - Count) * W, 10.), X + 3., W - .48,
                         Stone.Shade(.91 + .12 * sin(3.5 * J + I)));
    }
    const Finish Fan(Grain::Horn, 0x41385b, .34);
    for (int I = -6; I <= 6; ++I)
    {
        const V A(729, I * 23., 86), B = A + V(24, I * 4., 276 - 16 * FMath::Abs(I));
        const V Tip = B + V(-21, I * 11., 53);
        M.HornCurve(A, B, Tip, 19., Fan.Shade(1.28 + .23 * cos(I * 2.)));
        const V Socket = Terra::BendPoint(A, B, Tip, .74) + Front * 4.;
        M.Stem(A + Front * 17., Socket, 3.7, 1.6, Brass, 10, true);
        M.Oval(Socket, {6, 10, 14}, Brass, 16, true);
        M.Oval(Socket + Front * 4., {5, 6, 9}, (I % 3 ? Pearl : Glow), 16, true);
    }
    const V Seat(650., 0., 88.);
    M.Block(Seat + Up * 29., {76, 99, 29}, Stone);
    M.Block(Seat + Up * 59., {79, 102, 4}, Brass);
    M.Block(Seat + Up * 69., {77, 100, 7}, Stone.Shade(1.25));
    M.Block(Seat + Up * 24. + Front * 75., {5., 88., 20.}, Forging::BlueSteel);
    for (double H : {8., 47.})
        M.Block(Seat + Up * H + Front * 79., {4., 96., 2.8}, Brass);
    // A curved shell inside the ribs, low enough to leave the tips open.
    M.Patch(45, 17, [&](int I, int J) -> Mesh::PatchSample {
        const double U = (I - 22.) / 22., T = J / 16.;
        const double Flute = cos(9. * UE_DOUBLE_PI * U);
        const V P = Seat + V(61. - 24. * U * U + 3. * Flute, U * (84. + T * 23.),
                             70. + T * (144. - 56. * U * U + Flute * 2.));
        const V N = Front + Right * (.56 * sin(9. * UE_DOUBLE_PI * U) - .46 * U);
        return {P, N.GetSafeNormal(), J == 16 ? Brass : Stone.Shade(1.18 + .31 * Flute)};
    });
    for (int S : {-1, 1})
    {
        const V Arm = Seat + Right * (S * 91.);
        M.Block(Arm + Up * 95., {78, 13, 21}, Stone);
        M.Stem(Arm + Up * 115. + Front * 74., Arm + Up * 115. - Front * 74., 14., 17., Brass, 28, true);
        const V Post = Arm + Front * 74.;
        Forging::Turn(M, Up, {{0., 21., .7, Stone}, {11., 21., 1., Brass}, {16., 17., 1., Stone},
                       {89., 13., .91, Stone}, {93., 18., 1., Brass}, {100., 18., 1., Brass}}, Post);
        M.Oval(Post + Up * 115., V(17.), Brass, 24, true);
        M.Oval(Post + Up * 115. + Front * 8., V(12.), Pearl, 20, true);
    }
    CarveSeal(M, Seat + Front * 82. + Up * 27., Up * 21., Right * 29., Brass, Pearl);
}

// Two distinct depths. The inhabited streets have shell limestone and
// warm anemones. Beyond the salt meridian even the reef has calcified.
void Reef(Mesh &Ground, Mesh &Vista, Mesh &Dust, Mesh &Mist, FRandomStream &Rng, bool Still, int Sub,
          FlockCue &Flock)
{
    const Finish Marble(Grain::Stone, Still ? 0x586173 : 0x477789);
    const Finish Pearl(Grain::Crystal, Still ? 0xc9afdb : 0xb8eddf, .26, 0., .21);
    const Finish Tide = (Still ? Finish(0x3e485f, .81, 0, .44) : Country::ShoalDye).As(Grain::Rock);
    const Finish Sun(Still ? 0x9ea4c1 : 0x54f9e5, 1, 0, .53);
    const Finish Glow(Grain::Crystal, Still ? 0xaaaee3 : 0x5cead6, .26, 0, 1.76);
    // Split shafts lead down from the brighter shallows behind the lane.
    for (int I = 0; I < 16; ++I)
    {
        const double Y = Rng.FRandRange(-947, 810);
        const double W = Rng.FRandRange(19, 112);
        Mist.Glow({Rng.FRandRange(537, 1510), Y, 422}, Right * W, V(0, 224, 711),
                  Finish(Still ? 0x88a8c1 : 0x75ffe9, 1, 0, Rng.FRandRange(.058, .27)));
    }
    Mist.Glow({1910, -48, 481}, Right * 1452, Up * 780, Sun.Shade(1.7));
    Country::Scene Shelf{Ground, Vista, Dust, Mist, Still ? 24 : 8, Sub, Rng};
    for (int I = 0; I < 29; ++I)
    {
        const double Y = Rng.FRandRange(-1380, 1380);
        V P(Rng.FRandRange(952, 1754), Y, -11);
        const double R = Rng.FRandRange(65, 161);
        const double H = Rng.FRandRange(91, 421) + (FMath::Abs(Y) > 536 ? 116 : 0);
        // Tilted reefs cut the shafts of light in the distance.
        const double Lean = Rng.FRandRange(-.68, .57) * R;
        Shelf.Bluff(P - Up * 226., R * 1.34, H + 217., Lean, Tide.Shade(.51), Marble, false);
    }
    if (Still)
    {
        // The reverse side of the sea has no living shoals or current.
        // Salt and dead coral follow the lip of a silent abyss.
        for (int I = -29; I <= 29; ++I)
        {
            if (Sub != 2 && FMath::Abs(I) < 7)
                continue;
            V Foot(533. + Rng.FRandRange(-47., 94.), I * 36., -83.);
            double H = Rng.FRandRange(127., 203.) + (Sub == 2 ? 64. : 0.);
            V Tip = Foot + V(-13., Rng.FRandRange(-22., 29.), H);
            // Interlock tilted salt crystals along the fracture. Vary the
            // cleaved faces without advancing the scenery random stream.
            const double Lean = sin(2.37 * I + Sub);
            const Finish Salt = Pearl.Shade(.57 + .22 * Lean);
            Shelf.Crystal(Vista, Foot, Tip + V(11., 29. * Lean, 28.), 38., Tide, Salt);
            Shelf.Crystal(Vista, Foot + Front * 17., Tip + V(-28., -19. * Lean, -H * .21),
                          21., Marble.As(Grain::Rock), Salt);
            if (I % 3)
                Shelf.Crystal(Vista, Foot + Front * 29., Foot + V(-67., 23. * Lean, H * .51), 13., Salt, Pearl);
        }
        if (Sub >= 4)
            for (int S : {-1, 1})
                for (int J = 0; J < 9; ++J)
                {
                    V P(691. + 37. * J, S * (483. + 31. * J), -131.);
                    V Tip = P + V(11., -S * 217., 334. - J * 17.);
                    Vista.HornCurve(P, P + V(0., 31. * S, 347.), Tip, 44., Marble.Shade(.48));
                }
    }
    if (!Still)
    {
        // Open colonnades leave room for a school of fish to cross behind.
        for (int S : {-1, 1})
        {
            const double Rise = Sub >= 3 ? 203 : 91;
            V P(775., S * 502., -12.);
            Archway(Vista, P, 183, Rise, Marble.Shade(.81), false, true);
            for (int I = 0; I < 4; ++I)
            {
                V A(430 + I * 129., S * (438 + I * 39.), -16);
                const double H = Sub >= 3 ? 453. : I % 2 ? 93 : 314.;
                ReefPier(Vista, A, H, Marble);
            }
        }
        if (Sub == 2 || Sub == 3)
        {
            Archway(Vista, {1196, 11, 0}, 198, Sub == 2 ? 136 : 254, Marble.Shade(.76), false, true);
            for (int S : {-1, 1})
            {
                V Door(1121, 183 * S, 99);
                const FRotator Angle(0, S * 31, 0);
                Vista.Block(Door, {53, 14, 129}, Marble, Angle);
                const V Face = Door + Angle.RotateVector(Front) * 53.;
                Vista.Block(Face, {4, 14, 124}, Brass, Angle);
                for (int K : {-1, 0, 1})
                    Vista.Oval(Face + Front * 5. + Up * K * 87., V(8.), Pearl, 14, true);
            }
        }
        if (Sub == 4)
            TideThrone(Vista, Marble, Pearl, Glow);
    }
    for (int S : {-1, 1})
    {
        V At(349, S * 389., 12);
        if (!Still)
        {
            Flock.Kind = FlockKind::Shoal;
            (S < 0 ? Flock.FirstSeed : Flock.SecondSeed) = Rng.GetCurrentSeed();
            for (int I = 0; I < 14 * 4; ++I)
                Rng.GetUnsignedInt();
        }
        for (int I = 0; I < 19; ++I)
        {
            V A(Rng.FRandRange(-212, 416), S * Rng.FRandRange(365, 637), -11);
            const double Radius = Rng.FRandRange(19, 69);
            Ground.Oval(A, V(1, 1.34, .73) * Radius, Marble.As(Grain::Rock).Shade(Rng.FRandRange(.44, 1.)),
                        Radius < 44. ? 16 : 22, true);
            if (I % 2 == 0)
                for (int J = 0; J < 4; ++J)
                {
                    const V Base = A + Right * (J * 16 - 19);
                    const double H = Rng.FRandRange(41, 186);
                    const auto First = Ground.FirstVertex();
                    const Finish Weed(Still ? Grain::Bone : Grain::Leaf, Still ? 0x505878 : J % 2 ? 0x176c73 : 0x26948b);
                    Ground.Sheet(
                        [=](double X, double Y) {
                            const double T = Y / 15.;
                            const double U = (X - 3.) / 3.;
                            const double W = 9. * (.12 + .88 * sin(T * UE_DOUBLE_PI));
                            return Base + V(6 * sin(T * 4 + J) + W * .41 * U * U,
                                            25 * sin(T * 6 + J) + U * W, T * H);
                        },
                        6, 15, Weed);
                    if (!Still)
                        Ground.Breeze(First, Base.Z, H, 6.9);
                }
            if (I < 9)
            {
                const Finish Branch(Grain::Bone, Still ? 0xa78aa9 : I % 2 ? 0xff5747 : 0xf37838, .56, 0., .17);
                const double H = Rng.FRandRange(68, 167) * (Sub == 1 ? 1.17 : .81);
                const V Top = A + V(9, S * 13, H), Elbow = A + V(-5, S * 18, H * .52);
                Terra::Limb(Ground, A, Elbow, Top, 14., 3., Branch);
                Ground.Oval(Top, V(4., 4., 6.), Branch, 12, true);
                for (int J = 0; J < 7; ++J)
                {
                    // Fork on the actual parent curve. Both ends have enough
                    // thickness to sit inside the pearl or the next branch.
                    const V Start = Terra::BendPoint(A, Elbow, Top, .27 + J * .097);
                    const double Curl = sin(3.7 * I + 4.9 * J + S);
                    const double Y = (J % 2 ? 1 : -1) * (58 - J * 5) * (.92 + .23 * Curl);
                    const V Bend = Start + V(0, Y, 6), Tip = Start + V(-7 + 11. * Curl, Y, 21 + H * .18 + 13. * Curl);
                    Terra::Limb(Ground, Start, Bend, Tip, 7., 2.8, Branch);
                    const V Joint = Terra::BendPoint(Start, Bend, Tip, .39);
                    const V Bud = Tip + V(3, -Y * .3, 12);
                    Terra::Limb(Ground, Joint, Tip - Right * Y * .42, Bud, 4.4, 1.95, Branch.Shade(1.17));
                    Ground.Oval(Tip, V(4, 4, 5), Pearl, 12, true);
                    Ground.Oval(Bud, V(2.7, 2.7, 3.6), Branch.Shade(1.58), 8, true);
                }
            }
        }
        for (int I = 0; I < 13; ++I)
        {
            V Base = At + V(Rng.FRandRange(-213, 60), Rng.FRandRange(-85, 48), 0);
            V Tip = Base + V(0, Rng.FRandRange(-16, 16), Rng.FRandRange(31, 93));
            // Grow from below the paving and flare into a translucent lip.
            const V Foot = Base - Up * 21.;
            Terra::Limb(Ground, Foot, Base + Up * 4., Tip, 8., 10., Marble.As(Grain::Bone));
            Forging::Turn(Ground, Up, {{-12., 9., .55, Marble}, {-5., 13., .92, Marble},
                           {0., 16., 1., Pearl}, {4., 16., 1., Pearl}, {6., 13., .89, Pearl}}, Tip, 0., 24);
            Ground.Oval(Tip + Up * 6, V(11, 11, 3), Glow, 20, true);
            Mist.Glow(Tip + Front * 11, Right * 42, Up * 55, Sun.Shade(.7));
        }
    }
}

void Torch(Mesh &M, Mesh &Haze, V B, double Height)
{
    const V Top = B + Up * Height;
    const bool NearTorch = B.X < 390.;
    const double Lean = B.Y < 0. ? -.19 : .11;
    const double Size = NearTorch ? 1. : .64;
    const Finish Rim(Grain::Bronze, 0xb8743d, .41, -1, .12);
    M.Stem(B, Top, 12., 6., Iron, 12);
    if (NearTorch)
    {
        // The foot straddles the plinth edge. The bracket, metal strap
        // and iron prongs are forged around the same tapered shaft.
        const V Foot = B + Up * 18.;
        M.Stem(B - Up, Foot, 29., 23., Iron.Shade(.68), 14);
        M.Stem(Foot, Foot + Up * 3., 25., 23., Rim, 14);
        M.Stem(Foot + Up * 3., Foot + Up * 16., 21., 12., Iron, 14);
        M.Stem(Foot + Up * 16., Foot + Up * 20., 15., 15., Brass, 14);
        for (int Side : {-1, 1})
        {
            const V Heel = B + V(-13., Side * 15., 15.);
            const V Joint = B + V(-10., Side * 4., 61.);
            M.Stem(Heel, Joint, 4.4, 2.4, Iron.Shade(1.31), 7);
            M.HornCurve(Top - Up * 39., Top + V(1., Side * 29., -21.),
                        Top + V(2., Side * 19., 8.), 5.1, Iron);
        }
        CarveSeal(M, Top + V(-12., 0., -31.), Up * 17., Right * 9., Rim, Brass);
    }
    for (int K : {-29, -5, 5})
        M.Stem(Top + Up * K, Top + Up * (K + 5), 13., 13., Brass, 10);
    M.Stem(Top - Up * 9, Top + Up * 15, 8., 22., Forging::BlueSteel, 16);
    if (NearTorch)
    {
        M.Stem(Top - Up * 8, Top + Up * 3, 9., 16., Forging::Gilt, 16);
        M.Stem(B + Up * 44, Top - Up * 43, 11., 7.8, Forging::Steel, 12);
        for (double Z : {39., Height - 45.})
            M.Stem(B + Up * Z, B + Up * (Z + 6.), 13., 10., Rim, 12);
    }
    M.Stem(Top + Up * 11, Top + Up * 16, 24., 23., Rim, 16);
    if (NearTorch)
    {
        for (int K = -2; K <= 2; ++K)
        {
            const double A = K * .61;
            const V Out(-cos(A), sin(A), 0), Across(sin(A), cos(A), 0);
            const V Lip = Top + Out * 24.7 + Up * 15.;
            const V Foot = Top + Out * 10. - Up * 8.;
            const V Peak = Lip + Up * 14. - Out * 2.;
            const V Ridge = Lip + Out * 3.5;
            for (int S : {-1, 1})
            {
                const V Wing = Lip + Across * (5.3 * S);
                M.Tri(Foot, Wing, Ridge, Forging::Steel, Out);
                M.Tri(Ridge, Wing, Peak, Rim, Out);
            }
        }
    }
    M.Oval(Top + Up * 16, V(19, 20, 6), Finish(Grain::Rock, 0xf36520, .78, 0., .77), 12, true);

    const double Gain = NearTorch ? 1. : .61;
    Haze.Burn(Top + Up * 17., Right * (33. * Size), (Up + Right * Lean) * (85. * Size),
              Mesh::Fuel::Torch, B.Y * .013 + B.X * .041, NearTorch ? 1. : .86);
    for (int I : {-1, 1})
    {
        V A = Top + V(-11., I * 14., 4.);
        M.Stem(A, A + V(-3., I * 7., 17.), 3.8, 3., Iron, 7);
        M.Stem(A + V(-3., I * 7., 17.), A + V(-3., I * 5., 28.), 3., .21, Rim, 7);
    }
    Haze.Glow(Top + Up * 39. + Front * 24., Right * (100. * Size), Up * (152. * Size),
              Finish(0xff6b1e, 1., 0., .15 * Gain));
    Haze.Glow(Top + Up * 30. + Front * 17., Right * (46. * Size), Up * (55. * Size),
              Finish(0xffb645, 1., 0., .22 * Gain));
}

void Crypt(Mesh &M, Mesh &Vista, Mesh &Haze, FRandomStream &Rng, Finish Stone, bool Underworld)
{
    // Masonry on two planes. The gaps look through to the torchlit gallery.
    for (int J = 0; J < 13; J++)
        for (int I = -11; I <= 11; I++)
        {
            V P(600, I * 102 + (J % 2) * 51, J * 53 + 24);
            if (abs(P.Y) < 155 && P.Z < 326)
                continue;
            const Finish Dye = Stone.Shade(Rng.FRandRange(.59, 1.05));
            Vista.Block(P, V(31, 50, 25.6), Dye);
            if (P.Z < 398. && FMath::Abs(P.Y) < 826.)
            {
                const V L = P + V(-31.4, -49., 25.7);
                Vista.Quad(L, L + Right * 98., L + Right * 96. - Up * 2.7 + Front * 1.6,
                           L + Right * 3. - Up * 2.3 + Front, Dye.Shade(1.27), Front + Up);
            }
        }
    for (int I = -1; I <= 1; I++)
    {
        V Portal(494, 497 * I, -3);
        Archway(M, Portal, 174, 208, Stone, I == 0 && !Underworld, true);
        if (I == 0)
            continue;
        // Slender openings behind the side standards. A second ring
        // of fitted stone marks the inner wall of the passage.
        const V Sill = Portal + V(40., 0., 82.);
        const Finish Recess(Grain::Stone, 0x212033, .92, 0., .094);
        M.Block(Sill + Up * 61., V(8., 133., 121.), Recess);
        for (int K = -2; K <= 2; ++K)
        {
            const double Rise = 169. + 9. * cos(K);
            const V A = Sill + Right * (48. * K);
            M.Block(A + Up * (Rise * .5), V(12., 9., Rise * .5), Mortar);
            M.Stem(A + Up * Rise, A + Up * (Rise + 29.), 13., 2., Stone, 6);
        }
        for (int K = 0; K < 17; ++K)
        {
            const double A = K * UE_DOUBLE_PI / 17., B = (K + .96) * UE_DOUBLE_PI / 17.;
            const V O = Portal + V(7., 0., 208.);
            const V N(0., cos(A), sin(A)), T(0., cos(B), sin(B));
            M.Quad(O + N * 121., O + T * 121., O + T * 143., O + N * 143., Stone.Shade(.78), Front);
            M.Quad(O + N * 121., O + T * 121., O + T * 124. + Front, O + N * 124. + Front,
                   Stone.Shade(1.51), Front);
        }
    }
    for (int I = -1; I <= 1; I += 2)
    {
        TGuardValue<bool> Turned(M.KeepFacets, false);
        for (int J = 0; J < 9; J++)
        {
            const V P(243, I * 401, 19 + J * 45);
            const double R = J == 0 || J == 6 ? 61 : 48;
            const double Dark = .79 + .09 * (J % 3);
            const Finish Marble = Terra::Blend(Stone, 0x775665, .18 + .13 * cos(I + J * 3.1)).Shade(Dark);
            // The narrow fillets turn back into the drum at each joint.
            Forging::Turn(M, Up, {
                {-22.5, R, .56, Mortar}, {-21., R + 2., .72, Marble}, {-19., R + 3., 1.18, Marble},
                {-17., R + 2.4, .78, Marble}, {-16., R, .59, Marble}, {17., R, .68, Marble},
                {19., R + 2.6, .96, Marble}, {21., R + 2., 1.31, Marble}, {22.5, R, .69, Mortar}}, P);
            M.Patch(97, 7, [&](int K, int L) -> Mesh::PatchSample {
                constexpr double Stop[] = {-17., -15., -10., 2., 12., 17., 19.};
                constexpr double Depth[] = {0., .46, 1., 1., 1., .46, 0.};
                const double T = K / 96.;
                const double A = (.5 - T) * UE_DOUBLE_PI;
                const double Groove = T * UE_DOUBLE_PI * 16.;
                const V Out(-cos(A), sin(A), .0), Tangent(sin(A), cos(A), .0);
                const double Relief = (2.12 + 1.96 * cos(Groove)) * Depth[L];
                const V Point = P + Up * Stop[L] + Out * (R + .24 + Relief);
                const double Slope = L < 2 ? -.38 : L > 4 ? .38 : 0.;
                const V N = Out - Tangent * (.61 * sin(Groove) * Depth[L]) + Up * Slope;
                return {Point, N.GetSafeNormal(), Marble.Shade(.69 + .12 * Relief)};
            });
            if (J && J % 3 == 0)
                PierCollar(M, P - Up * 17., R + 6.);
        }
        const V Plinth(243., I * 401., -3.);
        M.Block(Plinth + Up * 7., V(91., 88., 10.), Mortar);
        M.Block(Plinth + Up * 16., V(88., 85., 1.8), Forging::Steel);
        M.Block(Plinth + Up * 4., V(92., 89., 1.4), Brass);
        M.Block(Plinth + Up * 20., V(84., 81., 3.5), Stone.Shade(1.16));
        for (int Stud = -3; Stud <= 3; ++Stud)
        {
            const V Head = Plinth + V(-92., 22. * Stud, 8.);
            M.Stem(Head - Front, Head + Front * 2., 3.2, 2.1, Iron.Shade(1.74), 6);
        }
        Forging::Turn(M, Up, {
            {23., 79., .65, Mortar}, {25., 79., 1.22, Stone}, {27., 77., 1., Stone},
            {31., 69., .83, Stone}, {35., 67., .61, Mortar}, {36., 71., .7, Iron},
            {39., 72., 1., Forging::BlueSteel}, {41., 70., 1.15, Brass}, {43., 63., .93, Brass}}, Plinth);
        Torch(M, Haze, V(159, 458 * I, -3), I < 0 ? 152 : 142);
        Torch(Vista, Haze, V(935, I * 143, 31), 156);
        // The banner poles are part of the architecture. Fabric, heraldry
        // and relics belong to the current room and move independently.
        M.Stem({202., I * 286., 271}, {202., I * 571., 271}, 5, 5, Iron, 12);
        for (int End : {286, 571})
        {
            V P(202, I * End, 271);
            M.Oval(P, {9, 12, 9}, Brass, 12, true);
            M.Stem(P + Right * (I * (End == 286 ? -9 : 9)), P + Right * (I * (End == 286 ? -27 : 27)),
                   7, 0, Brass, 10);
        }
    }
    if (Underworld)
    {
        // The iron grate travels behind this rounded opening. Cover its
        // raised teeth above the voussoirs, including on an open doorway.
        for (int K = -11; K <= 11; ++K)
        {
            const double Y = K * 16.;
            const double Height = 203. + sqrt(FMath::Max(0., 171. * 171. - Y * Y));
            M.Block({474, Y, (750. + Height) * .5}, {7, 8.05, (750. - Height) * .5}, Mortar);
        }
        Haze.Glow(V(777, 0, 268), Right * 471., Up * 282., Finish(0x4780be, 1, 0, .29));
        Haze.Glow(V(1034, 0, 241), Right * 163., Up * 136., Finish(0x5aa6be, 1, 0, .36));
        // A worn runner leads to the lit gate. Keep the main band
        // dark where it passes behind the weapons in silhouette.
        for (int K = 0; K < 8; K++)
        {
            const V Tread(545 + K * 62, 0, K * 12);
            M.Block(Tread, V(33, 179, 6), Stone.Shade(.83 + .18 * sin(K * 2.91)));
            M.Block(Tread + V(-32., 0., 4.), V(1.5, 179., 1.5), Stone.Shade(1.21));
            M.Block(Tread + V(-33.6, 0., .21), V(.73, 72., 6.1), Finish(0x343553).Woven(Grain::MilledWool, 1.12f, .6f));
            M.Block(Tread + Up * 6.37, V(32.7, 72., .54), Finish(0x424261).Woven(Grain::MilledWool, 1.12f, .6f));
            for (int S : {-1, 1})
            {
                const V Border = Tread + Right * (68. * S);
                M.Block(Border + Up * 6.98, V(32., 2.1, .33), Brass.Shade(.54));
                M.Block(Border + V(-34.72, 0., .43), V(.47, 2.1, 6.1), Brass.Shade(.42));
            }
        }
        Archway(Vista, V(1230, 0, 57), 87, 192, Mortar, false);
    }
}

void Fungus(Mesh &M, Mesh &Haze, V P, double Radius, Finish Cap)
{
    // Match the tessellation to the apparent radius, keeping full rings
    // on close caps. The margin includes the largest shift in travel.
    if (FMath::Abs(P.Y) > (1550. + P.X) * .39 + Radius * 1.91 + 251.)
        return;
    const double Apparent = Radius * 2319. / (1550. + P.X);
    // One continuous profile from the foot, through the gills, to the
    // crown. The raised rim shadows the pleats even on the biggest caps.
    const int Pleats = FMath::Clamp(int(FMath::Sqrt(Apparent) * 2.7), 9, 32);
    const int Sides = 2 * Pleats;
    const double Key = P.Y * .129 + P.X * .051;
    const V Tip = P + (Up * 1.7 + Right * .19) * Radius;
    const Finish Stalk(Grain::Leaf, 0x9c96ad, .83, 0., .16);
    const Finish Gills(Grain::Leaf, 0x71ffec, .75, 0., .56);
    Cap = Cap.As(Grain::Leaf);
    auto Radial = [](double Angle) { return V(cos(Angle), sin(Angle), 0.); };
    auto Rim = [&](double A) { return 1. + .044 * cos(3. * A + Key) + .022 * sin(5. * A - Key); };
    M.Patch(Sides + 1, 15, [&](int I, int J) -> Mesh::PatchSample {
        constexpr double Width[] = {.34, .27, .17, .15, .24, .41, .67, .91, 1., 1.03, .98, .86, .63, .34, 0.};
        constexpr double Level[] = {-1.81, -1.42, -.78, -.41, -.25, -.17, -.12, -.055, .02, .15, .31, .46, .59, .68, .71};
        constexpr double Slope[] = {.22, .15, .088, -.1, -.69, -2.4, -3.9, -2.8, -.53, .05, .46, .96, 1.8, 3.6, 0.};
        const double A = (I % Sides) * UE_DOUBLE_TWO_PI / Sides;
        const V Out = Radial(A);
        const double Fold = I % 2 ? -1. : 1.;
        const bool Stem = J < 5, Gill = J >= 5 && J <= 8;
        const double R = Width[J] * (Stem ? 1. + .038 * cos(A * 7. + Key) : Rim(A));
        const double H = Level[J] + (Gill ? .017 * Fold : 0.);
        const double Lean = FMath::Min(0., Level[J]) * .11;
        const V Normal = J == 14 ? Up : (Out + Up * Slope[J]).GetSafeNormal();
        const Finish Dye = Stem ? Stalk.Shade(.81 + .13 * cos(7. * A + Key) + J * .067)
                         : Gill ? Gills.Shade(.82 + .23 * Fold)
                                : Cap.Shade(1.21 - R * (.32 + .09 * cos(5. * A + Key)));
        return {Tip + (Out * R + Up * H + Right * Lean) * Radius, Normal, Dye};
    });
    const Finish Freckle(Grain::Leaf, 0xffb484, .68, 0., .67);
    for (int J = 0; J < 12; ++J)
    {
        const double A = Key + 2.4 * J, T = .15 + .063 * J;
        const double H = .15 + .56 * sqrt(1. - T * T);
        const V Spot = Tip + (Radial(A) * (Rim(A) * T) + Up * H) * Radius;
        const double W = Radius * (.059 + .028 * cos(A * 3.));
        if (Apparent < 29.)
        {
            const V Across = Right * W, B = (Up + Front) * W * .64;
            M.Quad(Spot - Across, Spot + B, Spot + Across, Spot - B, Freckle, Front + Up);
        }
        else
            M.Oval(Spot, V(1., .86, .73) * W, Freckle, 8, true);
    }
    Haze.Glow(Tip + Front * Radius * 1.17 - Up * Radius * .12, Right * Radius * 1.84, Up * Radius * 1.06,
              Finish(0x1dceb7, 1, 0, .24));
}

void Web(Mesh &M, V Center, double W, int Side)
{
    const Finish Silk(Grain::Satin, 0x9eacc1, .44, 0., W > 172. ? .11 : .21);
    const auto Node = [&](int I, double T) {
        const double A = 2. * UE_DOUBLE_PI * I / 11. + .194;
        const double Length = W * (1. + .14 * cos(3. * A) + .16 * sin(5. * A));
        return Center + V(12. * cos(A * 3.), Side * Length * cos(A), Length * sin(A) * .81) * T;
    };
    for (int I = 0; I < 11; ++I)
    {
        const bool Attached = I < 3 || I > 8;
        const V End = Node(I, Attached ? 1.58 : 1.);
        M.Stem(Center, End, .72, .46, Silk, 8, true);
        for (int J = 1; J <= 7; ++J)
        {
            if (I == 1 && J == 7)
                continue;
            const double T = J * .143;
            V A = Node(I, T), B = Node((I + 1) % 11, T);
            V Mid = FMath::Lerp(Center, (A + B) * .5, .89) - Up * (T * 4.);
            const V Control = Mid * 2. - (A + B) * .5;
            V Last = A;
            for (int K = 1; K <= 6; ++K)
            {
                const V Point = Terra::BendPoint(A, Control, B, K / 6.);
                M.Stem(Last, Point, .58, .58, Silk, 5, true);
                Last = Point;
            }
            if ((I * 5 + J) % 7 == 0)
                M.Oval(Mid, {1.8, 2., 3.1}, Finish(Grain::Water, 0xcce7ec, .14, .0, .53), 12, true);
        }
    }
}

// Pairs of leaflets grow from the same curved stalk. The common height
// weight keeps the joints together as the frond bends.
void Fern(Mesh &M, V Root, V Shoot, Finish Dye)
{
    const V Across = (Up ^ Shoot).GetSafeNormal();
    const V Bend = Root + Shoot * .31 + Up * 22.;
    const auto First = M.FirstVertex();
    V Last = Root;
    for (int J = 1; J <= 8; ++J)
    {
        const double T = J * .125;
        const V P = Terra::BendPoint(Root, Bend, Root + Shoot, T);
        M.Stem(Last, P, .69 - .54 * (T - .125), .69 - .54 * T, Dye.Shade(.72), 5);
        if (J >= 2)
        {
            const V Forward = (P - Last).GetSafeNormal();
            const double W = 2. + 9. * sin(T * UE_DOUBLE_PI);
            for (int S : {-1, 1})
            {
                const V Axis = Forward * 6. + Across * (W * S) + Up * (S * 1.7);
                Terra::Broadleaf(M, P, Axis, 1.15 + W * .093, S * .71, Dye.Shade(.72 + .52 * T + .12 * S));
            }
        }
        Last = P;
    }
    M.Breeze(First, Root.Z + .75, Shoot.Z, 3.6);
}

// A climbing stem crosses the flutes of the trunk. Branch off the same
// curve for each paired leaf so the attachment stays buried in the stem.
void Ivy(Mesh &M, V Foot, V Elbow, V Leader, double Radius, int Side, Finish Dye)
{
    const Finish Vine(Grain::Bark, 0x6c6941, .83, 0., .12);
    auto Point = [&](double T) {
        const double A = T * 7.3 + Side * .41;
        const double R = Radius * (1.10 - .42 * T);
        return Terra::BendPoint(Foot, Elbow, Leader, T) + V(cos(A), Side * sin(A), 0.) * R;
    };
    V Last = Point(.08);
    for (int I = 1; I <= 52; ++I)
    {
        const double T = .08 + I * .015;
        const V P = Point(T);
        M.Stem(Last, P, 2.71 - T, 2.695 - T, Vine, 8, true);
        Last = P;
        if (I % 2)
            continue;
        const double Key = I * 1.91 + Side;
        const V Bud = P + V(-11., 6. * cos(Key), 3.);
        M.Stem(P, Bud, 1.6, .77, Vine, 6, true);
        for (int S : {-1, 1})
        {
            const V Axis(-12., S * (12. + 5. * sin(Key)), -17. + 12. * S * cos(Key));
            Terra::Broadleaf(M, Bud, Axis, 7. + 1.2 * cos(Key), 2. * S, Dye.Shade(1.26 + .28 * sin(Key + S)));
        }
    }
}

void Grove(Mesh &M, Mesh &Vista, Mesh &Haze, FRandomStream &Rng, bool Thick, bool Fungi, Finish Leaves,
           bool Silk, bool Twist)
{
    for (int I = 0; I < 52; I++)
    {
        V P(Rng.RandRange(380, 1750), Rng.RandRange(-1300, 1300), -32);
        if (P.X < 1090. && FMath::Abs(P.Y) < .132 * (1550. + P.X))
            continue;
        if (P.X > 1090. && FMath::Abs(P.Y) < 143.)
            P.Y += P.Y < 0. ? -114. : 114.;
        double R = Rng.FRandRange(18., 58.);
        V B = P + V(0., Rng.RandRange(-80, 80), 263. + 64. * sin(1.43 * I));
        const Finish Wood = Terra::Blend(Ash.As(Grain::Bark), Fungi ? 0x463c69 : 0x375460,
                                         FMath::SmoothStep(447., 1470., P.X));
        const V Foot = P - Up * 121.;
        const V Elbow = Twist ? P + V(12., Rng.FRandRange(-118., 113.), 167.)
                              : FMath::Lerp(P, B, .46) + V(-13., 37. * sin(1.49 * I), 0.);
        const V Bend = Elbow + Right * (Elbow.Y - P.Y);
        const V Fork = Terra::BendPoint(Foot, Bend, B, .63);
        const V Neck = Terra::BendPoint(Foot, Bend, B, .84);
        Terra::Bole(Vista, Foot, Bend, B, R * 1.16, Wood, false);
        if (Twist)
            Terra::Limb(Vista, Fork, Fork + V(-36., 110., -31.), Fork + V(0., 192., 111.), R * .63, 1., Wood);
        else
            Terra::Limb(Vista, Fork, Fork + V(0., -17., 76.), B - Right * (1.86 * R), R * .54, 1., Wood);
        for (int S : {-1, 1})
        {
            const V Tip = B + V(Rng.RandRange(-60, 60), S * R * (2.3 + .86 * sin(I + S)), 187. + 59. * cos(I * 1.69 + S));
            const V Arch = B + V(-14., R * S, 101.);
            const auto First = Vista.FirstVertex();
            Terra::Limb(Vista, Neck, Arch, Tip, R * .93, R * .42, Wood);
            Terra::Canopy(Vista, Tip, V(3, 4, 2.5) * R, Leaves.Shade(.76), .28 * S);
            const V Limb = Terra::BendPoint(Neck, Arch, Tip, .47);
            const V Twig = Limb + V(11., S * R * 2.46, R * 1.71);
            Terra::Limb(Vista, Limb, Limb + V(13., S * R * 1.31, R * .31), Twig, R * .43, 1., Wood);
            if (I % 3 != 1)
                Terra::Canopy(Vista, Twig, V(1.41, 1.66, .83) * R, Leaves.Shade(.81), .32 * S);
            // Wind samples the resting position. The oriented bark UVs on
            // the stationary trunk must give way to a common phase here.
            Vista.Pattern(First, [](int32, V Point) { return Point; });
            Vista.Breeze(First, B.Z, Tip.Z - B.Z + R, 6.5);
        }
        if (Fungi)
            Fungus(Vista, Haze, P, Rng.FRandRange(48, 145), I % 2 ? 0x783677 : 0x3f4395);
    }
    // Pale shafts in the clearing separate the distant trunks from
    // the near silhouettes. Keep a pocket of blue behind the weapons.
    const uint32 Beam = Fungi ? 0x77abdc : Silk ? 0x6e99dd : 0xb2ce93;
    Haze.Glow({819., 173., 242.}, Right * 87., Up * 251. + Right * 163., Finish(Beam, .96, 0., .134));
    Haze.Glow({769., 81., 229.}, Right * 39., Up * 239. + Right * 184., Finish(Beam, .96, 0., .081));
    Haze.Glow({601., -181., 131.}, Right * 427., Up * 147., Finish(Beam, .94, 0., .072));
    for (int S : {-1, 1})
    {
        V P(197, 437 * S, -4);
        const Finish Bark(Grain::Bark, Fungi ? 0x352947 : 0x473740, .89, 0., Fungi ? .127 : .134);
        const V Foot = P - Up * 25.;
        const V Elbow = P + V(31., 62. * S + 17., 192.);
        const V Leader = P + V(-11., -53. * S, 448. + S * 39.);
        Terra::Bole(M, Foot, Elbow, Leader, S < 0 ? 73. : 64., Bark, true);
        for (int I = -4; I <= 4; ++I)
        {
            const double A = I * .56 + .21 * sin(1.76 * I + S);
            const V Out(-cos(A), sin(A), 0.);
            const V Chest = Terra::BendPoint(Foot, Elbow, Leader, Rng.FRandRange(.25, .49));
            const V End = P + Out * Rng.FRandRange(127., 208.) - Up * 14.;
            Terra::Buttress(M, P, Chest, End, 36. + 11. * sin(A * 4.), Bark, true);
        }
        if (!Fungi)
            Ivy(M, Foot, Elbow, Leader, S < 0 ? 73. : 64., S, Terra::Blend(Leaves, 0x94ab47, .44));
        // Fern rosettes in the hollows between the roots. Let the bare
        // earth run under the swords and the full length of the stride.
        if (!Fungi)
        {
            const Finish Moss(Grain::Leaf, 0x88ac47, .64, 0., .27);
            for (int I : {-3, -1, 2, 3})
            {
                const double Arc = I * .527;
                const V Root = P + V(-cos(Arc), S * sin(Arc), 0.) * (137. + 21. * sin(I * 4.37));
                for (int J = 0; J < 9; ++J)
                {
                    const double T = J * 2.38 + I * .38;
                    const V Shoot(-41. * cos(T), 41. * sin(T), 39. + 16. * sin(2.61 * T));
                    const Finish Dye = Terra::Blend(Leaves, Moss, .28 + .22 * cos(3.93 * T));
                    Fern(M, Root, Shoot, Dye.Shade(1.28 + .31 * sin(T)));
                }
            }
        }
        if (Silk)
        {
            Web(M, P + V(-93., -S * 43., 233. + 23. * S), S < 0 ? 119. : 99., S);
            Web(Vista, {703., S * 591., 269.}, 198., S);
            Haze.Glow(P + V(-92., -S * 37., 237.), Right * 217., Up * 164., Finish(0x4a7cbf, .83, 0, .2));
        }
        if (Fungi)
            for (int I = 0; I < 17; ++I)
            {
                V Top(Rng.FRandRange(541., 917.), S * (47. + 31. * I), 527.);
                V Tip = Top + V(1., Rng.FRandRange(-23., 21.), -Rng.FRandRange(116., 234.));
                Vista.HornCurve(Top, Top + V(-28., 3., -129.), Tip, 58., Finish(Grain::Rock, 0x34224c));
            }
        // Long, short and rear arms. The inside edges never meet above
        // the duel. A lower branch on one side offsets a high fork opposite.
        for (int J = 0; J < 4; ++J)
        {
            constexpr double Span[] = {147., 282., 81., 195.};
            const V Joint = Terra::BendPoint(Foot, Elbow, Leader, .42 + .135 * J);
            const V Bend = Joint + V(-24., -S * Span[J] * .41, 106. + 19. * J);
            const V Tip = P + V(J % 2 ? 28. : -61., -S * Span[J], 318. + 38. * J + S * (J == 1 ? 37. : -19.));
            Terra::Limb(M, Joint, Bend, Tip, 32. - J * 3., 7., Bark);
            for (int K = 0; K < 4; ++K)
            {
                const V Bud = Terra::BendPoint(Joint, Bend, Tip, .48 + .17 * K);
                const V End = Bud + V(Rng.FRandRange(-56., 46.), -S * Rng.FRandRange(8., 57.), Rng.FRandRange(19., 86.));
                Terra::Limb(M, Bud, Bud + Up * 39., End, 11., 2., Bark);
                const Finish NewLeaf = Terra::Blend(Leaves, Fungi ? 0x7970a4 : 0x71966c, .11 + .08 * cos(K + J));
                const auto First = M.FirstVertex();
                Terra::Canopy(M, End, V(71., 94., 54.) * Rng.FRandRange(.74, 1.17), NewLeaf, .27 * sin(J + K), true);
                if (K == 1 || K == 3)
                {
                    const V Lip = End + V(-38., -39. * S, -31.);
                    Terra::Canopy(M, Lip, V(49., 59., 31.), NewLeaf.Shade(.79), -.34 * S);
                    for (int I = 0; I < 7; ++I)
                    {
                        const double A = I * 2.4 + J;
                        const V Root = Lip + V(-29., 31. * sin(A), -7.);
                        Terra::Broadleaf(M, Root, V(-22., 28. * sin(A), -33. + 17. * cos(A)), 8., 3. * S, NewLeaf);
                    }
                }
                M.Breeze(First, End.Z, -89., 5.);
                M.Breeze(First, End.Z, 76., 3.);
            }
        }
        if (Fungi)
            for (int K = 0; K < 10; ++K)
                Fungus(M, Haze, P + V(-Rng.RandRange(51, 121), -K * 13 * S, 0), Rng.FRandRange(18, 72),
                       K % 3 ? 0xa23777 : 0x3e4fb7);
    }
    if (Thick || Fungi)
    {
        for (int I = 0; I < 86; I++)
        {
            V A(Rng.RandRange(260, 650), Rng.RandRange(-660, 660), -20);
            if (Fungi)
                Fungus(M, Haze, A, Rng.FRandRange(9, 45), I % 2 ? 0x763c92 : 0xb43a61);
            else
            {
                const auto First = M.FirstVertex();
                Terra::Canopy(M, A, V(53, 67, 49), Leaves.Shade(Rng.FRandRange(.51, 1.06)));
                for (int J = 0; J < 12; ++J)
                {
                    V Leaf = A + V(-40., Rng.FRandRange(-43., 42.), Rng.FRandRange(31., 47.));
                    V Tip = Leaf + V(-17., Rng.FRandRange(-37., 37.), Rng.FRandRange(6., 18.));
                    Terra::Broadleaf(M, Leaf, Tip - Leaf, 7., 2.4, Leaves.Shade(J % 2 ? .88 : 1.36));
                }
                M.Breeze(First, A.Z, 61., 4.7);
            }
        }
    }
}

} // namespace

DriftCue Backdrop(Mesh &Ground, Mesh &Vista, Mesh &Mist, int Z, int Sub, bool Fishing, bool Dungeon,
                  uint32 Hue, const FString &Destination, Mesh *Sun)
{
    // The shared brushes still take a mesh for cinematic sets. Playable
    // roads deliver only Niagara cues, never a floating mesh section.
    Mesh Dust(false);
    if (Fishing)
        return Country::FishingShore(Ground, Vista, Dust, Mist, Z, Sub, Destination);
    FRandomStream Rng(591 * Z + Sub);
    if (Z == 1 && Sub == 1 && !Dungeon)
    {
        Landscape(Ground, Vista);
        Mesh &Air = Sun ? *Sun : Mist;
        Air.Glow({1180, 328, 380}, {0, 437, 0}, {0, 0, 350}, Finish(0xffcd69, 1, 0, .34));
        Air.Glow({1180, 328, 380}, {0, 171, 0}, {0, 0, 144}, Finish(0xffed9a, 1, 0, .56));
        // Narrow sunbeams descend from the break next to the keep.
        // The near branches occlude them, preserving the depth of the air.
        Air.Glow({741., 143., 228.}, Right * 59., Up * 336. + Right * 265., Finish(0xffdc92, 1., 0., .113));
        Air.Glow({981., 227., 214.}, Right * 17., Up * 318. + Right * 192., Finish(0xffdc92, 1., 0., .082));
        Air.Glow({799., 257., 171.}, Right * 53., Up * 344. + Right * 117., Finish(0xffecae, 1., 0., .069));
        Air.Glow({581., -188., 217.}, Right * 106., Up * 381. + Right * 219., Finish(0xffc680, 1., 0., .057));
        Mist.Glow({213, 412, 178}, {0, 85, 0}, {0, 0, 116}, Finish(0xff9c32, 1, 0, .18));
        return {};
    }
    DriftCue Weather;
    if (!Dungeon && Country::Build(Ground, Vista, Dust, Mist, Z, Sub, &Weather))
        return Weather;
    const bool Cave = Z == 1 && Sub == 3, Forest = Z == 2 || (Z == 1 && Sub == 2);
    const bool Sea = !Dungeon && (Z == 8 || Z == 24);
    const uint32 Color = Sea       ? (Z == 24 ? 0x595f7a : 0x126682)
                         : Dungeon ? 0x5173b6
                         : Cave    ? 0x65409c
                         : Forest  ? (Z == 1 ? 0x458454 : 0x483c75)
                                   : Hue;
    const Finish Rock(Grain::Rock, Dungeon ? 0x3f4257 : Sea ? 0x30516a : Cave ? 0x443b64 : Forest ? 0x2d483f : 0x535168);
    const Finish Soil(Dungeon || Sea ? Grain::Stone : Grain::Soil,
                      Dungeon ? 0x746775 : Sea ? (Z == 24 ? 0x776e91 : 0x759697)
                                               : Forest ? 0x795d42 : Cave ? 0x464563 : 0x685d6c);
    const V Horizon(2250, 0, 0);
    Vista.Quad(Horizon - Right * 2500 - Up * 620, Horizon + Right * 2500 - Up * 620, Horizon + Right * 2500 + Up * 1600,
               Horizon - Right * 2500 + Up * 1600, Finish(Color, .93, 0, Dungeon ? .51 : 1.17).Shade(Dungeon ? .28 : .43), Front);
    Mist.Glow(V(1230, 0, 211), Right * 1200, Up * 467, Finish(Color, 1, 0, Dungeon ? .18 : .49));
    // The floor stays on the same plane for every path. The dungeon has
    // dressed, chipped paving. Out in the forest there is exposed earth,
    // with relics of the old road disappearing under the verge.
    {
        Ground.Block(V(0., 0., -22.), V(678., 1384., 16.), Rock.Shade(.41));
        for (int I = -7; I <= 7; ++I)
            for (int J = -11; J <= 11; ++J)
            {
                const V P(I * 65., J * 107. + (I % 2) * 51., -3.);
                const double Wear = Rng.FRandRange(.83, 1.11);
                const double Edge = FMath::SmoothStep(124., 393., FMath::Abs(P.X));
                const double Border = FMath::SmoothStep(209., 547., FMath::Abs(P.Y));
                const Finish Dye = Terra::Blend(Soil, Rock, Edge * .72).Shade(Wear * (1. - .42 * Edge));
                if (Dungeon || Sea)
                {
                    Finish Slab = Terra::Blend(Dye, Dungeon ? 0x865343 : 0x326779, .18 * Border);
                    if (Dungeon)
                    {
                        const double DX = (P.X - 243.) / 181., DY = (FMath::Abs(P.Y) - 401.) / 171.;
                        const double Foot = 1. - FMath::SmoothStep(.03, 1.37, DX * DX + DY * DY);
                        const double GateLight = FMath::SmoothStep(102., 468., P.X) *
                             (1. - FMath::SmoothStep(81., 267., FMath::Abs(P.Y)));
                        Slab = Terra::Blend(Slab, Finish(0x4c6292, .76, .0, .14), .67 * GateLight).Shade(1. - .58 * Foot);
                    }
                    Slab.Roughness = Dungeon ? .48f + .32f * Edge : .72f + .18f * Edge;
                    if (Dungeon)
                    {
                        const double Polish = (1. - Edge) * (1. - Border);
                        Slab = Terra::Blend(Slab, 0x454b66, .38 * Polish).Shade(.95 + .26 * sin(3.31 * J + 4.21 * I));
                        Slab.RepeatScale = 1.48f;
                    }
                    Terra::Paver(Ground, P, 32.07, 53.01, Slab);
                }
                else
                {
                    auto Path = [&](V Q) {
                        const double Bend = Q.X + 35. * sin(.014 * Q.Y);
                        const double Bank = FMath::SmoothStep(87., 267., FMath::Abs(Bend));
                        const double Dapple = sin(Q.X * .021 + Q.Y * .028) + cos(Q.Y * .013 - Q.X * .017);
                        Finish Surface = Terra::Blend(Soil, Rock, Bank).Shade(.97 - .29 * Bank + .094 * Dapple);
                        if (Cave)
                            return Bank > .63 ? Surface.As(Grain::Rock) : Surface;
                        Surface = Terra::Blend(Surface, 0x4d6333, Bank * (.57 + .14 * Dapple));
                        return Bank > .48 ? Surface.As(Grain::Grass) : Surface;
                    };
                    Ground.Turf(P + V(-32.5, -53.5, 0.), P + V(-32.5, 53.5, 0.),
                                P + V(32.5, 53.5, 0.), P + V(32.5, -53.5, 0.), Path);
                }
            }
        for (int I = 0; I < 333; ++I)
        {
            const V P(Rng.FRandRange(-244., 462.), Rng.FRandRange(-850., 850.), -4.);
            const double Radius = Rng.FRandRange(1., 9.);
            const Finish Dye = Rock.Shade(Rng.FRandRange(.64, 1.24));
            const bool Verge = FMath::Abs(P.X) > 158.;
            if (Dungeon && (!Verge || I % 5 || FMath::Abs(P.Y) < 234.))
                continue;
            const double Size = Radius * (Dungeon ? 1.33 : Verge ? 4.7 : .85);
            const double Moss = Forest && !Dungeon && Verge ? .42 : .0;
            Terra::Outcrop(Ground, P, V(1., 1.34, Verge ? .52 : .37) * Size, Dye, Moss);
        }
    }
    if (Dungeon)
    {
        TGuardValue<bool> KeepGround(Ground.KeepFacets, true);
        TGuardValue<bool> KeepVista(Vista.KeepFacets, true);
        Crypt(Ground, Vista, Mist, Rng, Finish(Grain::Stone, 0x494764), true);
    }
    else if (Sea)
        Reef(Ground, Vista, Dust, Mist, Rng, Z == 24, Sub, Weather.Flock);
    else
        Grove(Ground, Vista, Mist, Rng, Forest, Cave,
              Finish(Grain::Leaf, Z == 2 ? 0x245056
                     : Cave ? 0x2d3059
                            : 0x316943),
              Z == 2 && Sub == 3, Forest && Sub == 2);
    // Bubbles and diamonds used the next draws, after all scenery and shoals.
    if (Sea && Z == 24)
        return {};
    Weather.Layer = Dungeon ? DriftLayer::Dungeon : Sea ? DriftLayer::Reef : Forest ? DriftLayer::Forest : DriftLayer::Cave;
    Weather.Seed = Rng.GetCurrentSeed();
    return Weather;
}

V Rod(Mesh &M, double Load, double Crank)
{
    const Finish Timber = Ash.As(Grain::Wood);
    // Keep the handle rigid in the palms. Bend the rest of the blank with
    // increasing curvature and re-use its exact endpoint as the line origin.
    M.Stem(V(0, 0, -28), Up * 27, 3.2, 3.1, Timber, 12);
    M.Stem(-Up * 28, -Up * 25, 4., 4., Brass);
    M.Stem(-Up * 22, -Up * 9, 3.5, 3.5, Finish(Grain::Leather, 0x692e21));
    M.Stem(-Up * 9, Up * 23, 3.6, 3.4, Finish(Grain::Leather, 0xa65e35));
    const V Reel = Front * 5 - Up * 12;
    M.Stem(Reel - Front * 3, Reel + Front * 4, 7.9, 8., Iron, 16);
    M.Stem(Reel + Front * 4, Reel + Front * 6, 8., 7.3, Brass, 16);
    M.Stem(Reel + Front * 6, Reel + Front * 6.6, 5.4, 5.4, Forging::BlueSteel, 16);
    M.Stem(Reel + Front * 6.6, Reel + Front * 7.8, 2.4, 1.9, Forging::Gilt, 10);
    for (int I = 0; I < 6; ++I)
    {
        const double A = Crank + I * UE_DOUBLE_PI / 6.;
        const V Rivet = Reel + Front * 6.6 + (Right * cos(A) + Up * sin(A)) * 4.;
        M.Stem(Rivet, Rivet + Front * .6, .81, .61, Forging::Steel, 6);
    }
    const V Grip = Reel + Front * 7 + Right * (cos(Crank) * 8) + Up * (sin(Crank) * 8);
    M.Stem(Reel + Front * 7, Grip, 1.6, 1.6, Brass);
    const int32 Handle = M.FirstVertex();
    M.Stem(Grip, Grip + Front * 6, 2.4, 2.2, Timber);
    // The grip travels around the reel. Keep the grain fixed to its spindle.
    M.Pattern(Handle, [&](int, V P) {
        const V D = P - Grip;
        return V(D.Y, D.Z, D | Front);
    });
    M.Stem(Up * 23, Up * 28, 3.9, 3.3, Brass);
    constexpr int Pieces = 24;
    V Points[Pieces + 1] = {Up * 27};
    auto Tangent = [Load](double T) {
        const double Angle = Load * .83 * T * T;
        return Up * cos(Angle) + Right * sin(Angle);
    };
    for (int I = 1; I <= Pieces; ++I)
        Points[I] = Points[I-1] + Tangent((I - .5) / Pieces) * (186. / Pieces);
    const int32 Start = M.FirstVertex();
    M.Patch(11, Pieces + 1, [&](int I, int J) {
        const double Angle = I * UE_DOUBLE_PI / 5., T = double(J) / Pieces;
        const V Normal = V(1, 0, 0) * cos(Angle) + (Tangent(T) ^ V(1, 0, 0)) * sin(Angle);
        const Finish Cane = Finish(Grain::Wood, 0xd18e44).Shade(.83 + .19 * cos(Angle * 3 + T));
        return Mesh::PatchSample{Points[J] + Normal * (2.75 - T * 1.69), Normal, Cane};
    });
    // Keep the grain in the unloaded blank as it flexes.
    M.Pattern(Start, [&](int I, V P) {
        const int J = I / 11;
        const V Offset = P - Points[J];
        return V(Offset.X, Offset | (Tangent(double(J) / Pieces) ^ V(1., 0., 0.)), 27. + J * (186. / Pieces));
    });
    for (int J : {3, 11, 18, 23})
    {
        const V D = Tangent(double(J) / Pieces);
        const double R = 3.25 - J * .064;
        M.Stem(Points[J], Points[J] + D * 4, R, R, Iron, 10);
        M.Stem(Points[J] + D * 4, Points[J] + D * 5, R, R, Brass, 10);
    }
    return Points[Pieces];
}

void Angling::Strand(Mesh &M, V Tip, V To, V Slack)
{
    const double Length = FVector::Distance(Tip, To);
    if (Length < 1.)
        return;
    const int Steps = FMath::Clamp(FMath::CeilToInt(Length / 12), 2, 26);
    V A = Tip;
    for (int I = 1; I <= Steps; ++I)
    {
        const double F = double(I) / Steps;
        const V B = FMath::Lerp(Tip, To, F) + Slack * sin(F * UE_DOUBLE_PI);
        // A narrow cool edge lets the strand cross pale water and sky.
        const V Shade(1.65, .29, -.17);
        M.Stem(A + Shade, B + Shade, 1.17, 1.17, Finish(Grain::Cord, 0x172339, .91), 5);
        M.Stem(A, B, .84, .84, Finish(Grain::Cord, 0xffe5b4, .71, 0, .61), 5);
        A = B;
    }
}

void Angling::FloatMarker(Mesh &M, V Center)
{
    M.Oval(Center, V(6, 6, 10), Finish(Grain::Wood, 0xe53622, .31, 0., .16), 20, true);
    M.Stem(Center + Up, Center + Up * 6, 6.3, 5.2, Finish(Grain::Wood, 0xffda8c, .32, 0., .21), 22, true);
}

void Angling::DrawLeader(Mesh &M, V Tip, const Hooks &Catch, double Age, double Time)
{
    if (!Catch.Count)
        return;
    const bool Pair = Catch.Count > 1;
    const double End = Release + (Pair ? PairLag : 0.);
    // The float stays on the main line, above the hook. The second
    // leader peels away from it only when Quest actually gives two fish.
    const double PickUp = FMath::SmoothStep(0., .13, Age);
    const V Surface(-45., 162 + 8 * sin((Time - Age) * 2), -19 + 7 * sin((Time - Age) * 16));
    const V Mouth = Pair ? FMath::Lerp(Catch.Jaw[0], Catch.Jaw[1],
                                       .5 + .5 * FMath::SmoothStep(Release - .15, Release, Age))
                         : Catch.Jaw[0];
    const V Weight = FMath::Lerp(Surface, Mouth + (Tip - Mouth).GetSafeNormal() * (Pair ? 48. : 24.), PickUp);
    const double Retract = FMath::SmoothStep(End, End + .234, Age);
    const V Float = FMath::Lerp(Weight, Tip - Up * 24., Retract) + Right * (14. * sin(Retract * UE_DOUBLE_PI));
    Strand(M, Tip, Float, (Right * 4. - Up * 6.) * (1. - Retract));
    FloatMarker(M, Float);
    for (int J = 0; J < Catch.Count; ++J)
    {
        const double Loose = FMath::SmoothStep(Release + J * PairLag, Release + J * PairLag + .078, Age);
        if (Loose < 1.)
            Strand(M, Float, FMath::Lerp(Catch.Jaw[J], Float, Loose), -Up * (1. + 2. * Loose));
    }
}

void CastLine(Mesh &M, V Tip, double Time, double Tension, double Reach, double Trail)
{
    const double Bob = FMath::Lerp(3. * sin(Time * 3), 7. * sin(Time * 16), Tension);
    V Float(-45, 205 - 43 * Tension + 8 * sin(Time * 2), -25 + Bob);
    const double Arc = sin(UE_DOUBLE_PI * Reach);
    // Keep a short drop below the actual tip even when the pole is on
    // the fork. It trails the wrist on the way up and leads the cast.
    const V Hang = Tip + Right * (23. * sin(Trail)) - Up * (24. * cos(Trail));
    const V Marker = FMath::Lerp(Hang, Float + Up * 6., Reach) + Right * (56 * Arc) + Up * (34 * Arc);
    Angling::Strand(M, Tip, Marker, (Right * (14 - 10 * Tension) - Up * 9) * Reach);
    Angling::FloatMarker(M, Marker);
    if (Reach < 1)
        return;
    for (int J = 0; J < 3; J++)
    {
        // A continuous ribbon around the float. Break it into arcs
        // that thin as they spread, keeping the original 26 cm/s beat.
        const double R = 9 + fmod(Time * 26 + J * 25, 75.);
        const V Center(Float.X, Float.Y, -25.4);
        const Finish Ripple(Grain::Water, 0xbcede0, .34, 0, .44);
        const double Width = (1.35 - .011 * R) * FMath::SmoothStep(9., 13., R) *
                             (1. - FMath::SmoothStep(72., 84., R));
        auto Edge = [&](int I, int Side) {
            const double A = I * UE_DOUBLE_PI / 48.;
            const double Taper = FMath::Clamp(.7 + .85 * sin(5. * A + J) + .17 * cos(9. * A), .0, 1.);
            return Center + V(cos(A), sin(A), 0.) * (R + Side * Width * Taper);
        };
        for (int I = 0; I < 96; ++I)
        {
            const V A = Edge(I, -1), B = Edge(I, 1), C = Edge(I + 1, 1), D = Edge(I + 1, -1);
            if (A != B || C != D)
                M.Quad(A, B, C, D, Ripple, Up);
        }
    }
    if (Tension > .25)
        for (int J = 0; J < 19; J++)
        {
            V P = Float + V(14 * sin(J), J * 3 - 27, 27 * Tension * abs(sin(Time * 6 + J)));
            M.Oval(P, V(1.3, 1.3, 3), Finish(Grain::Water, 0x99ffff, .34, 0, .26), 6);
        }
}
} // namespace Meadow

namespace Meadow
{
void Portcullis(Mesh &M)
{
    const V P(494, 0, -3);
    const Finish Bevel = Forging::Steel, BlueSteel = Forging::BlueSteel;
    const Finish Glint = Forging::Gilt, Patina(Grain::Bronze, 0x684329, .58);
    // All relief travels on the existing gate. Retain the full view of
    // the lock and leave clear negative spaces between the narrow teeth.
    for (int I = -6; I <= 6; ++I)
    {
        const V B = P + Right * I * 174. / 7;
        const double Height = 208 + 174 * sqrt(1. - I * I / 49.);
        M.Stem(B + Up * 18, B + Up * Height, 4.8, 5.1, Iron, 10);
        M.Stem(B + Up * 23 + Front * 4.31, B + Up * Height + Front * 4.31, .94, .63, Bevel, 5);
        const V Face = B + Front * 6.5 + Up * 17;
        const V Flank = B + Up * 18;
        for (int S : {-1, 1})
        {
            const V Edge = Flank + Right * S * 9.;
            M.Tri(B, Face, Edge, S < 0 ? Iron : Bevel, Front);
            M.Tri(B, Edge, Flank - Front * 6., BlueSteel, -Front);
            M.Tri(Edge, Face, B + Up * 25, S < 0 ? BlueSteel : Iron, Front);
        }
        M.Stem(B + Up * 21, B + Up * 26, 7, 7, Patina, 12);
        M.Stem(B + Up * 24, B + Up * 26, 7.2, 7.2, Brass, 12);
    }
    for (int I : {1, 3, 5, 7})
    {
        const V Beam = P + Up * I * 208 / 6;
        M.Block(Beam, V(7, 174, 6.2), BlueSteel);
        M.Block(Beam + Front * 6.8, V(1.2, 174, 3.35), Iron);
        M.Block(Beam + Front * 7.1 + Up * 5.5, V(.83, 174, .68), Bevel);
        for (int J = -6; J <= 6; ++J)
        {
            const V Stud = Beam + Front * 8.15 + Right * J * 174. / 7;
            if ((J + 6) % 3 == 0)
                CarveSeal(M, Stud, Up * 10, Right * 7.7, Patina, Glint);
            else
            {
                M.Stem(Stud, Stud + Front * 2.7, 3.9, 2.3, Brass, 8);
                M.Stem(Stud + Front * 2.7, Stud + Front * 3.2, 2.3, 1.8, Glint, 8);
            }
        }
    }
}

} // namespace Meadow

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestReefSurfaces, "Quest.Environment.ReefSurfaces",
                                EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestReefSurfaces::RunTest(const FString &Parameters)
{
    using namespace Meadow;
    auto *Part = NewObject<UProceduralMeshComponent>();
    for (int Zone : {8, 24})
        for (int Sub = 1; Sub <= (Zone == 8 ? 4 : 5); ++Sub)
        {
            const bool Still = Zone == 24;
            const FString Place = FString::Printf(TEXT("Reef %d.%d"), Zone, Sub);
            Mesh Ground(false), Vista(false), Mist(false);
            const DriftCue Cue = Backdrop(Ground, Vista, Mist, Zone, Sub, false, false, 0, FString());
            TestTrue(Place + TEXT(" reef bubbles"), Cue.Layer == (Still ? DriftLayer::None : DriftLayer::Reef));
            TestEqual(Place + TEXT(" fish"), Cue.Flock.Count(), Still ? 0 : 28);
            if (!Still)
            {
                // Original Niagara stream starts, before the new pier and coral cuts.
                constexpr int32 Seeds[][3] = {{-1005594817, -260659970, 304788521}, {-1161427192, 748891643, -822797206},
                                              {-1317259567, 1758443256, -1950382933}, {-1473091942, -1526972427, 1216998636}};
                TestEqual(Place + TEXT(" left shoal"), Cue.Flock.FirstSeed, Seeds[Sub - 1][0]);
                TestEqual(Place + TEXT(" right shoal"), Cue.Flock.SecondSeed, Seeds[Sub - 1][1]);
                TestEqual(Place + TEXT(" bubbles"), Cue.Seed, Seeds[Sub - 1][2]);
            }
            int32 Faces = 0;
            for (Mesh *Layer : {&Ground, &Vista})
            {
                const bool Far = Layer == &Vista;
                const FString Name = Place + (Far ? TEXT(" vista") : TEXT(" ground"));
                Layer->Apply(Part, nullptr);
                const auto *Section = Part->GetProcMeshSection(0);
                if (!TestNotNull(Name, Section))
                    return false;
                TSet<Grain> Found;
                int32 Wrong = 0, Mixed = 0, Moving = 0;
                bool Root = false, Tip = false;
                const auto &Vertices = Section->ProcVertexBuffer;
                const auto &Indices = Section->ProcIndexBuffer;
                Faces += Indices.Num() / 3;
                for (const auto &P : Vertices)
                {
                    const Grain Kind = Grain(P.Color.A);
                    // The distant wash is a single quad. Light shafts live in Mist.
                    if (Far && Kind == Grain::Painted && P.Position.X == 2250. && P.UV1.X > 1.)
                        continue;
                    Wrong += Kind >= Grain::Count || P.UV1.Y >= 0. || P.Position.ContainsNaN() ||
                             (Profile(Kind).Metal > .5f) != (P.UV0.Y > .5);
                    Found.Add(Kind);
                    if (P.UV3.Y <= -1.)
                    {
                        Moving += Far || Still || Kind != Grain::Leaf;
                        Root |= P.UV3.Y == -1.;
                        Tip |= P.UV3.Y < -1.5;
                    }
                }
                for (int I = 0; I + 2 < Indices.Num(); I += 3)
                {
                    const uint8 Kind = Vertices[Indices[I]].Color.A;
                    Mixed += Vertices[Indices[I + 1]].Color.A != Kind || Vertices[Indices[I + 2]].Color.A != Kind;
                }
                TestEqual(Name + TEXT(" invalid physical vertices"), Wrong, 0);
                TestEqual(Name + TEXT(" triangles crossing finish IDs"), Mixed, 0);
                TestEqual(Name + TEXT(" unexpected current"), Moving, 0);
                TestTrue(Name + TEXT(" rock"), Found.Contains(Grain::Rock));
                if (Far)
                {
                    TestEqual(Name + TEXT(" bronze in the living city"), Found.Contains(Grain::Bronze), !Still);
                    TestTrue(Name + TEXT(" masonry or salt"), Found.Contains(Still ? Grain::Crystal : Grain::Stone));
                    if (!Still)
                    {
                        TestTrue(Name + TEXT(" fitted collars"), Found.Contains(Grain::Gold) && Found.Contains(Grain::Steel));
                        TestEqual(Name + TEXT(" throne ribs"), Found.Contains(Grain::Horn), Sub == 4);
                    }
                }
                else
                {
                    TestTrue(Name + TEXT(" paving and coral"), Found.Contains(Grain::Stone) && Found.Contains(Grain::Bone));
                    TestTrue(Name + TEXT(" pearl buds"), Found.Contains(Grain::Crystal));
                    if (!Still)
                        TestTrue(Name + TEXT(" rooted waterweed"), Root && Tip);
                }
            }
            TestTrue(Place + TEXT(" scenery triangle budget"), Faces < (Still ? 206000 : 230000));
        }
    return true;
}

#endif

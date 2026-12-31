#include "QuestLandscapeBrush.h"
#include "CarvedArch.h"

Meadow::DriftCue Meadow::DriftCue::Reach(FRandomStream &Stream, Finish Stone, Finish Seam)
{
    DriftCue Cue{DriftLayer::Reach, Stream.GetCurrentSeed()};
    Cue.First = Paint(Stone);
    Cue.Second = Paint(Seam);
    Cue.ReachSlots.Reserve(279);
    // The garden and the shattered edge continue this same stream. Only
    // accepted candidates consumed the two size draws. Y was always second.
    for (int32 I = 0; I < 279; ++I)
    {
        Stream.GetUnsignedInt();
        const double Y = FMath::Lerp(-961., 961., double(Stream.FRand()));
        Stream.GetUnsignedInt();
        if (FMath::Abs(Y) < 216.)
            continue;
        Cue.ReachSlots.Add(I);
        Stream.GetUnsignedInt();
        Stream.GetUnsignedInt();
    }
    return Cue;
}

namespace Meadow::Country
{
namespace
{
struct Beyond : Scene
{
    // Keep the original samples in the playing field. Extend distant
    // skies past the crystal banks and trees for oblique close-ups.
    void Backdrop(uint32 Horizon, uint32 Zenith, double Gain, double Depth = 4920.)
    {
        Sky(Horizon, Zenith, Gain, Depth, 1.7 * Depth);
    }

    // Keep the broken spans open. The six courses on each pier use the
    // same scenery draws as the other carved gateways on the road.
    void Gateway(V Foot, double Width, double Height, Finish Stone, Finish Trim, int Bay, bool Broken)
    {
        CarvedPiers(Foot, Width, Height, Stone, Forging::BlueSteel);
        const CarvedArch Arch{Stone.Shade(1.28), Stone.Shade(.34), Forging::Oxide,
                              Forging::BlueSteel, Trim, Forging::Polish, true};
        Arch.Build(Vista, Foot + Up * Height, Width, Bay, Broken);
    }

    // The original descending flight was buried under the fighting lane.
    // Seat the first slabs on its far edge, before the near fold of the throat.
    void MawSteps(Finish Stone)
    {
        for (int I = 0; I < 11; ++I)
        {
            const V Landing(156. + I * 26., 0., 3. + I * 8.);
            const double Half = 312. - I * 11.;
            Vista.Block(Landing - Up * 10., {13., Half, 7.}, Stone.Shade(.43));
            const int Count = 7 + I % 2;
            const double Span = Half / Count;
            for (int J = 0; J < Count; ++J)
            {
                const V Slab = Landing + Right * (Span * (1 + J * 2) - Half);
                Terra::Paver(Vista, Slab, 13.7, Span - .36, Stone.Shade(.83 + .14 * sin(3.2 * J + I)));
            }
            for (int S : {-1, 1})
            {
                const V End = Landing + Right * (S * (Half + 13.));
                Vista.Block(End - Up * 9., {14., 17., 12.}, Stone.Shade(.64));
                Terra::Paver(Vista, End + Up * 9., 14.4, 18., Stone);
                Vista.Block(End + Front * 14., {1.4, 14., 2.}, Forging::Brass);
            }
        }
    }

    void Expanse()
    {
        const bool Storm = Sub == 2, Rift = Sub == 3;
        const auto &[Night, Ether] = Mineral(CrystalCut::Expanse);
        const Finish Slate(Grain::Rock, 0x563f63);
        const uint32 Dawn = Storm ? 0x315a9d : Rift ? 0x922c5c : 0xb45372;
        Backdrop(Dawn, 0x160f37, .57);
        Path(Finish(Grain::Soil, 0x78627c), Night);
        Stars(0xc1d6ff, 789);
        Light({2400, -684, 137}, 1214, 319, 0x7743ce, .31, 611);
        Light({2300, 624, 289}, 937, 477, Dawn, .38, 719);
        V Center(1963., Sub == 1 ? -98. : 61., Sub == 1 ? 218. : 291.);
        // A storm that predates the Citadel, spilling out from a single
        // bright point. The outer turns fan into long tapering ribbons.
        for (int I = 0; I < 19; ++I)
        {
            const double Start = I * .79, Curl = Pick(2.71, 5.36);
            auto Wind = [&](double T) {
                double A = Start + Curl * T, R = 87. + T * T * 1460.;
                return Center + V(11. * I + 113. * sin(A), R * cos(A), R * (.28 * sin(A) + .16 * cos(A)));
            };
            const Finish Ink =
                I % 3 ? Finish(Storm ? 0x779ce9 : 0xb85d93, .9, 0, .51) : Finish(0xffad90, .9, 0, .76);
            Stroke(Vista, Wind, Ink, Pick(1.8, 6.), 88, true);
            for (int J = 1; J < 8; ++J)
            {
                V B = Wind(.115 * J);
                Light(B + Front * 57., 138., 84., I % 3 ? Dawn : 0xff9951, .11, 72.);
            }
        }
        if (Rift)
            Vista.Oval(Center, {127., 91., 197.}, 0x140b23, 34, true);
        else
            Disc(Center + Front * 96., Sub == 4 ? 43. : 71., 0xffbd79);
        for (int S : {-1, 1})
        {
            for (int J = 0; J < 12; ++J)
            {
                V A(Pick(750., 1770.), S * Pick(301., 1173.), Pick(-41., 483.));
                double W = Pick(17., 77.);
                Crystal(Vista, A, A + V(17., S * W * 1.27, W * 1.63), W * .53, Slate.As(Grain::Crystal), Ether, true);
            }
            if (Storm || Rift)
                for (int J = 0; J < 3; ++J)
                    Lightning(Center + Right * S * 17 + Up * J * 14,
                              V(1160., S * (421. + J * 86.), Pick(-97., 516.)));
            if (Sub == 1)
                for (int I = 0; I < 7; ++I)
                    Bluff({761. + I * 146., S * (437. + I * 83.), -137.}, 149., Pick(193., 417.), S * 81.,
                          Night, Slate, false);
        }
        ShatteredEdge(CrystalCut::Expanse);
        Flurry(0xffdbbc, 114);
    }

    void Scorched(V Base, double Height, int Direction)
    {
        const Finish Charcoal(Grain::Bark, 0x302234), Ash(Grain::Bark, 0x826065);
        V Top = Base + V(.11, .18 * Direction, 1.) * Height;
        const V Low = Base + V(.09, -Direction * .073, .23) * Height;
        const V Bend = Base + V(.04, Direction * .038, .53) * Height;
        Vista.Loft({{Base, Height * .115, Height * .137},
                    {Low, Height * .062, Height * .071},
                    {Bend, Height * .041, Height * .043},
                    {Top, Height * .019, Height * .027}},
                   Charcoal, 20, false, .14);
        for (int I = 0; I < 9; ++I)
        {
            double S = I % 2 ? 1. : -1.;
            // Anchor each fork on the bent trunk rather than a chord through empty air.
            const double T = .39 + .061 * I;
            V P = T < .53 ? FMath::Lerp(Low, Bend, (T - .23) / .30)
                          : FMath::Lerp(Bend, Top, (T - .53) / .47);
            V Joint = P + V(.04, S * Pick(.13, .31), Pick(.06, .19)) * Height;
            V End = Joint + V(.01, S * Pick(.04, .11), .157) * Height;
            Vista.Stem(P, Joint, .041 * Height, .024 * Height, Charcoal, 16, true);
            Shoot(Vista, Joint, Joint + Up * Height * .12, End, Height * .026, Charcoal);
            Shoot(Vista, Joint, Joint + Right * S * Height * .113, Joint + V(.01, S * .174, .038) * Height,
                  Height * .023, Mix(Charcoal, Ash, .15));
            if (I % 3 == 1)
                Shoot(Vista, Joint + Front * Height * .02, Joint + V(-.02, .021, .03) * Height, End,
                      Height * .007, Flame);
        }
        for (int J = 0; J < 5; ++J)
            Shoot(Vista, Base + Up * Height * .14, Base + Up * 11,
                  Base + V(-.22, -.47 + .22 * J, -.02) * Height, Height * .067, Charcoal);
    }

    void Verge()
    {
        const bool Statues = Sub == 3, Heavy = Sub == 4;
        const Finish Coal(Grain::Rock, 0x382d40), Ash(Statues ? Grain::Stone : Grain::Soil, 0x8d777a);
        Backdrop(Sub == 2 ? 0x573d6d : 0x907778, 0x353043, .48);
        Disc({3740., -219., 286.}, 121., 0xff9865);
        Ridge(3160., 127., 111., Finish(Grain::Rock, 0x534854), Finish(Grain::Rock, 0x8e7272));
        Ridge(2020., 31., 97., Finish(Grain::Rock, 0x403748), Finish(Grain::Rock, 0x675963));
        Path(Ash, Coal, Statues);
        Terra::Cloudbank(Vista, {2931., -641., 143.}, 977., 281., .77,
                         Finish(0x644c60, .96, 0., .15), Finish(0xbb7764, .94, 0., .36));
        Light({1330, 0, 163}, 1381, 347, Heavy ? 0xb5b1b9 : 0xff7653, Heavy ? .48 : .23);
        for (int S : {-1, 1})
        {
            for (int J = 0; J < 9; ++J)
            {
                V P(Pick(761., 2153.), S * Pick(348., 1261.), -77.);
                Scorched(P, Pick(147., 431.), S);
            }
            if (Statues || Sub == 5)
                for (int I = 0; I < (Statues ? 6 : 2); ++I)
                {
                    V P(574. + I * 233., S * (401. - 19. * I), -23.);
                    Stone(Vista, P, 83., Coal);
                    Vigil(P + Up * 47., Pick(1.36, 1.84), Coal.As(Grain::Stone), Flame, Forging::Brass);
                }
            for (int J = 0; J < 6; ++J)
            {
                V B(Pick(-61., 268.), S * Pick(367., 627.), -11.);
                Stone(Ground, B, Pick(32., 85.), Coal, Pick(.58, 1.74));
                for (int I = 0; I < 12; ++I)
                {
                    V A = B + V(Pick(-63., 14.), Pick(-37., 49.), 6.);
                    Shoot(Ground, A, A + V(2., -13., 23.), A + V(1., -S * Pick(17., 61.), Pick(28., 79.)),
                          Pick(1., 6.), Finish(Grain::Bark, I % 5 ? 0x61424b : 0xde7444));
                }
                Light(B + V(-36., -43., 19.), 136., 93., 0xff631e, .27);
            }
        }
        if (Heavy)
            for (int I = 0; I < 26; ++I)
                Light({919., Pick(-944., 944.), 251.}, Pick(62., 166.), 481., 0xc8aeb1, .113, -97.);
        Flurry(0xcbb8ac, Heavy ? 331 : 127, .59);
        Flurry(0xff872c, 66, 1.54);
    }

    // The Throat is a narrowing tunnel of ridged stone. Each ring turns a
    // little as it recedes. At the Black Mouth, the last ring opens onto
    // nothing and the smaller ridges have become curved fossil teeth.
    void Maw()
    {
        const bool Mouth = Zone == 20;
        const Finish Night(Grain::Rock, Mouth ? 0x241935 : 0x2c1a26);
        const Finish Rim(Grain::Rock, Mouth ? 0x713b91 : 0x8d504e);
        const Finish Tooth(Grain::Bone, Mouth ? 0xb48fb6 : 0xc4967a);
        const Finish Vein(Grain::Rune, Mouth ? 0xb764f1 : 0xff8348, .86, 0, .87);
        const uint32 Hue = Mouth ? 0x9c4ccc : 0xe96a36;
        Backdrop(0x080511, Mouth ? 0x160d23 : 0x301a24, .21, 941.);
        Path(Finish(Grain::Soil, Mouth ? 0x65425e : 0x74525b), Night);
        const V Focus(1371., -32., 258.);
        auto Lip = [&](double T, double A) {
            const double R = (Mouth ? 219. : 91.) + 724. * T * T + 591. * FMath::SmoothStep(.81, 1., T);
            const double Flute = sin(A * 9. + 3. * T) + .43 * cos(19. * A - 6. * T);
            const double Ridge = sin(11. * UE_DOUBLE_PI * T + .53 * Flute);
            const double Wave = R * (1. + .026 * Flute + .12 * cos(3. * A - T)) + 24. * Ridge;
            const V Point = Focus + V(876. - 1492. * T + 21. * Flute, Wave * cos(A), Wave * sin(A) * .89);
            // Bring the receding throat within the fog bank while keeping
            // its concentric silhouette in the fixed stage camera.
            const V Lens(-1550., 0., 365.);
            return Lens + (Point - Lens) * ((1851. + (Point.X - 608.) * .32) / (Point.X + 1550.));
        };
        // Sample the throat once. Broad reflected light now runs over a
        // complete fold instead of breaking on every independent triangle.
        constexpr int Segments = 128, Levels = 51;
        TArray<V> Rings;
        Rings.Reserve((Levels + 1) * Segments);
        for (int J = 0; J <= Levels; ++J)
            for (int I = 0; I < Segments; ++I)
                Rings.Add(Lip(J / double(Levels), Circle * I / Segments));
        auto Sample = [&](int I, int J) {
            return Rings[(I + Segments) % Segments + FMath::Clamp(J, 0, Levels) * Segments];
        };
        Vista.Patch(Segments + 1, Levels + 1, [&](int I, int J) -> Mesh::PatchSample {
            const double T = J / double(Levels), A = Circle * I / Segments;
            V Around = Sample(I + 1, J) - Sample(I - 1, J);
            V Across = Sample(I, J + 1) - Sample(I, J - 1);
            const V Normal = ((Around ^ Across).GetSafeNormal() + Front * .41).GetSafeNormal();
            const double Edge = .24 - .21 * cos(11. * UE_DOUBLE_PI * T - .28 * sin(A * 9.));
            Finish Dye = Mix(Night, Rim, (Edge + .073 * sin(13. * A + 2. * T)) * (1. + .61 * T));
            if (J == 1 || J == 9 || J == 26 || J == 44)
                Dye = Mix(Dye, Vein, Mouth ? .36 : .27);
            return {Sample(I, J), Normal, Dye.Shade(.29 + .69 * T)};
        });
        for (int Ring = 1; Ring < 4; ++Ring)
        {
            const double T = Ring * .234;
            const int Count = Ring * 7 + 14;
            for (int I = 0; I < Count; ++I)
            {
                double A = Circle * I / Count + .071 * Ring;
                V P = Lip(T, A), In(0., -cos(A), -sin(A)), Side = In ^ Front;
                const double H = (28. + 24. * Ring) * Pick(.72, 1.41);
                V Tip = P + In * H + Side * H * .41 - Front * H * .27;
                Finish Shade = Mix(Night, Tooth, (Mouth ? .17 : .06) * Ring).As(Grain::Bone);
                Vista.HornCurve(P - In * 29., P + In * H * .681 + Front * H * .38, Tip, H * .227, Shade);
                if (I % 5 == 1)
                    Light(P + Front * 110., 109., 137., Hue, .18);
            }
        }
        if (!Mouth || Sub == 3)
            for (int I = -11; I <= 11; ++I)
            {
                V B(611. + 31. * cos(I * 1.6), I * 68., 508.);
                V Tip = B + V(-17., Pick(-31., 61.), -Pick(71., 163.) - FMath::Abs(I) * 6.);
                Vista.HornCurve(B, B + V(-53., 13., -96.), Tip, 41., Mix(Night, Rim, .22));
            }
        if (Mouth && Sub == 2)
            for (int I = -7; I <= 7; ++I)
            {
                V B(770. + 13. * I, 79. * I, 421. + Pick(-61., 61.));
                Vista.HornCurve(B, B + V(-31., -14., -147.), B - Up * Pick(167., 391.), 19., Finish(Grain::Rock, 0x31203f));
                Vista.HornCurve(B + Front * 13., B + V(-57., -14., -147.), B - Up * Pick(142., 351.), 3.,
                                Vein);
            }
        // In front of the throat, whose compressed depth starts near X=300.
        if (Sub == 4)
            Gateway({189., 0., -21.}, 375., 170., Rim.As(Grain::Stone), Forging::Brass, 0, true);
        if (!Mouth && Sub == 1)
            MawSteps(Rim.As(Grain::Stone));
        for (int S : {-1, 1})
        {
            for (int I = 0; I < 5; ++I)
            {
                V P(39. + I * 69., S * (414. + 5. * I * I) + (S > 0 ? 37. : 0.), -17.);
                const double H = (I == 2 ? Pick(191., 267.) : Pick(76., 156.)) * (S > 0 ? .79 : 1.);
                const double Curl = Pick(41., 109.);
                V Bend = P + V(47., S * Curl, H * .83), Tip = P + V(8., -S * Pick(24., 73.), H);
                Bluff(P + V(71., 23. * S, 0.), 66., H * .54, -S * 11., Night, Rim, false);
                Ground.HornCurve(P, Bend, Tip, H * .167, Tooth.Shade(Pick(.67, .92)));
                Ground.HornCurve(P + Front * 13., P + V(53., S * (Curl + 23.), H * .49), Tip - Up * 11.,
                                 H * .079, Rim.As(Grain::Bone));
                for (int J = 0; J < 5; ++J)
                {
                    V Shard = P + V(Pick(-59., 12.), Pick(-41., 46.), 0.);
                    V Crest = Shard + V(-6., S * 23., Pick(36., 87.));
                    Ground.HornCurve(Shard, Crest + Right * S * 21., Crest, Pick(7., 14.),
                                     Mix(Night, Rim, .64));
                }
                Light(P + V(-73., 0., 68.), 77., 126., Hue, .21);
            }
        }
        Light({284., 0., 194.}, 827., 322., Hue, Mouth ? .093 : .16);
        Light({279., 328., 91.}, 194., 329., Mouth ? 0x785eb9 : 0x983f48, .11, 59.);
        Flurry(Mouth ? 0xd45cb3 : 0xd4978b, Mouth ? 47 : 187, .85);
    }

    // Resonant stone behaves like an enormous pipe organ. The fractures
    // in its crystal carry the same frequency as the wave in the sky.
    void Resonance()
    {
        const Finish Basalt(Grain::Rock, 0x35324d), Quartz(Grain::Crystal, 0x765b98);
        const Finish Echo(Grain::Crystal, 0x6ae0d4, .18, 0, .81);
        Backdrop(0x438091, 0x301f51, .49);
        Ridge(2310., 47., 138., Finish(Grain::Rock, 0x343252), Finish(Grain::Rock, 0x7f6491));
        Path(Finish(Sub == 3 ? Grain::Stone : Grain::Soil, 0x7b718b), Basalt, Sub == 3);
        const V C(1473., -21., 269.);
        const double F = Sub * 1.51 + 18.;
        for (int J = -3; J <= 3; ++J)
        {
            auto Wave = [&](double T) {
                double A = 2. * T - 1.;
                double Modulation = (.79 + .21 * cos(12. * A));
                return C + V(28. * J, 1160. * A, 7. * J + Modulation * (43. + J * 9.) * sin(A * F + .32 * J));
            };
            Stroke(Vista, Wave, J % 2 ? Finish(0xb062c2, .86, 0, .44) : Echo, J == 0 ? 3. : 1.5, 203);
        }
        for (int J = 0; J < 4; ++J)
            Halo(Vista, C - Up * 23., 84. + J * 46., J == 0 ? 4. : 1.65, J % 2 ? Echo : Quartz);
        for (int S : {-1, 1})
        {
            for (int I = 0; I < 17; ++I)
            {
                V P(668. + I * 39., S * (737. - I * 31.), -147.);
                const double H =
                    302. + 131. * sin(5.3 + I * .27 + S * .11) + Pick(-16., 38.) + (Sub == 2 ? 61. : 0.);
                const double W = Pick(31., 51.);
                V Top = P + Up * H;
                const Finish Tone = Mix(Basalt, Quartz, Pick(.12, .76)).As(Grain::Stone);
                Vista.Stem(P, Top, W * 1.2, W, Tone, 36, true);
                // A rolled socket with a luminous channel between the steel lips.
                Forging::Turn(Vista, Up, {{-53., W * 1.06, .7, Forging::BlueSteel},
                              {-48., W * 1.13, 1., Forging::Polish}, {-42., W * 1.13, .7, Forging::BlueSteel},
                              {-37., W * 1.07, .8, Tone}, {-34., W * 1.08, .8, Echo},
                              {-29., W * 1.08, .8, Echo}, {-26., W * 1.07, .8, Tone},
                              {-21., W * 1.13, .8, Forging::BlueSteel}, {-16., W * 1.13, 1., Forging::Polish},
                              {-12., W * 1.05, .7, Forging::BlueSteel}}, Top);
                V Tip = Top + V(6., S * 11., Pick(42., 149.));
                Crystal(Vista, Top - Up * 37., Tip, W * .97, Tone.As(Grain::Crystal), Echo, true);
                V Crack = Top + Front * W * 1.04 - Up * 49.;
                Vista.HornCurve(Crack, Crack + V(4., S * 13., -73.), Crack + V(-15., 0., -174.), 4.1, Echo);
                if (I % 4 == 2)
                    Light(Top + Front * W, 116., 164., 0x4ce4db, .28);
            }
            for (int J = 0; J < 4; ++J)
            {
                V A(-41. + J * 87., S * (369. + 57. * J), -11.);
                Stone(Ground, A, 55., Basalt, .96);
                for (int K = -2; K <= 2; ++K)
                {
                    V B = A + V(-47., K * 19., 0.);
                    Crystal(Ground, B, B + V(-4., K * 26., Pick(43., 103.)), 17., Quartz.Shade(.58), Echo);
                }
                V Tip = A + Up * (102. + J * 34.);
                for (int K : {-1, 1})
                {
                    V B = A + Right * K * 18.;
                    const V Head = Tip + Right * K * 18.;
                    Ground.Stem(B, Head, 14., 10., Quartz, 32, true);
                    Forging::Turn(Ground, Up, {{-12., 11., .8, Forging::BlueSteel},
                                  {-8., 13., 1., Forging::Polish}, {-4., 13., .8, Forging::BlueSteel},
                                  {-2., 11., .7, Echo}, {7., 11., .83, Echo},
                                  {10., 9., 1., Forging::Polish}, {12., 6., .8, Forging::BlueSteel}}, Head);
                }
                Ground.Stem(Tip - Up * 26. - Right * 18., Tip - Up * 26. + Right * 18.,
                            4., 4., Forging::BlueSteel, 16, true);
                Ground.Oval(Tip - Up * 24., {11., 8., 16.}, Echo.Shade(.74), 24, true);
                Light(Tip + Front * 16., 63., 84., 0x5cfec3, .33);
            }
        }
        if (Sub == 3)
            Span({637., -671., 183.}, {637., 671., 184.}, 71., true);
        if (Sub == 4 || Sub == 5)
        {
            V Base(1021., 0., -116.);
            Bluff(Base, 156., 236., 43., Basalt, Quartz, false);
            Crystal(Vista, Base + Up * 113., Base + V(31., 58., 543.), 71., Quartz, Echo, true);
            Crystal(Vista, Base + Up * 139., Base + V(23., -74., 446.), 56., Quartz, Echo, true);
            Light({873., 0., 227.}, 221., 372., 0x789cff, .31);
        }
        Flurry(0x81edfb, 112);
    }

    void Reach()
    {
        const auto &[Rock, Seam] = Mineral(CrystalCut::Reach);
        const Finish MistStone = Finish(0x665e94).As(Grain::Stone);
        const bool Last = Sub == 4;
        Backdrop(Last ? 0x0f1122 : 0x38559d, 0x170f33, .47, Last ? 777. : 4920.);
        if (!Last)
            Stars(0xb7c1ea, 271);
        Path(Finish(Grain::Stone, 0x6d6585), Rock, true);
        V Center(Last ? 669. : 1521., -29., Last ? 296. : 278.);
        if (!Last)
        {
            // Sections of this corridor skip sideways at the tear.
            for (int J = 0; J < 3; ++J)
                Gateway({861. + J * 371., J % 2 ? -47. : 32., -185.}, 401. - 66. * J, 275.,
                        MistStone, Forging::Temper, J, Sub != 2);
            for (int S : {-1, 1})
            {
                for (int I = 0; I < 11; ++I)
                {
                    V A(746. + I * 74., S * (582. - 22. * I), -129.);
                    const int Count = 6 + int(Pick(-2., 3.));
                    for (int K = 0; K < Count; ++K)
                    {
                        if (K > 1 && Pick(0., 1.) < .26)
                            continue;
                        V B = A + Up * 93. * K + Right * Pick(-24., 21.);
                        const Finish Block = Mix(MistStone, Rock, 1. - Pick(.16, .69));
                        Vista.Block(B - Up * 4., {47., 57., 35.}, Block);
                        Terra::Paver(Vista, B + Up * 39., 48., 58., Block);
                        Vista.Block(B + V(-48., S * 11., -37.), {2., 54., 1.6}, Seam);
                    }
                }
                for (int I = 0; I < 13; ++I)
                {
                    V A(1170., S * Pick(181., 896.), Pick(-31., 490.));
                    V B = A + V(31., -S * 97., Pick(62., 246.));
                    auto Fray = [&](double T) {
                        return FMath::Lerp(A, B, T) + Right * (13. * sin(T * 16 + I));
                    };
                    Stroke(Vista, Fray, I % 3 ? MistStone : Seam, Pick(2., 5.), 21, true);
                }
            }
            Light(Center + Front * 72., 694., 554., 0x7266eb, .23);
            DriftCue Blocks = DriftCue::Reach(Rng, MistStone, Seam);
            if (Weather)
                *Weather = MoveTemp(Blocks);
        }
        Disc(Center, Last ? 17. : 31., 0xcbdfff);
        if (!Last)
            Star(Center + Front * 21., 82., Seam);
        if (Sub == 3 || Sub == 5)
            for (int S : {-1, 1})
                for (int I = 0; I < 23; ++I)
                {
                    V P(Pick(-136., 291.), S * Pick(352., 548.), -4.);
                    const double R = Pick(6., 17.);
                    V Bloom = P + V(-9., S * Pick(-26., 37.), R * Pick(6., 10.));
                    Ground.Stem(P, Bloom, 3., 1., MistStone.As(Grain::Crystal), 16, true);
                    for (int J = 0; J < 5; ++J)
                    {
                        V N(0., cos(Circle * J / 5.), sin(Circle * J / 5.));
                        Crystal(Ground, Bloom, Bloom + N * R * 1.62, R * .39, MistStone.As(Grain::Crystal), Seam);
                    }
                    Ground.Oval(Bloom + Front * 3., V(.38, .38, .38) * R, Seam, 11, true);
                    Light(Bloom + Front * 4., R * 3., R * 3., 0x75dbff, .27);
                }
        else
            ShatteredEdge(CrystalCut::Reach);
    }

    void ScarRoot()
    {
        const Finish Wood(Grain::Bark, 0x66343a);
        const auto &[BarkShade, Sap] = Mineral(CrystalCut::Root);
        Backdrop(0x562a34, 0x23152c, .42);
        Path(Finish(Grain::Soil, 0x795353), BarkShade.As(Grain::Rock));
        Stars(0xe99068, 154);
        Ridge(2270., 93., 164., Finish(Grain::Rock, 0x352039), Finish(Grain::Rock, 0x9e4735));
        const V Core(1531., -13., 289.);
        Light(Core, 713., 514., 0xd85123, .63);
        for (int S : {-1, 1})
        {
            // Ruptured tree vault, counterweighted above and below.
            for (int J = 0; J < 7; ++J)
            {
                V Ceiling(713. + J * 136., S * Pick(463., 1077.), 533.);
                V End(779. + J * 81., S * Pick(231., 602.), Pick(-166., 149.));
                V Bend = FMath::Lerp(Ceiling, End, .56) + V(-127., S * Pick(-324., 253.), -47.);
                Tendril(Vista, Ceiling, Bend, End, Pick(57., 141.), Mix(Wood, BarkShade, Pick(.22, .71)),
                        Sap);
            }
            for (int I = 0; I < 6; ++I)
            {
                V Foot(526. + I * 143., S * (657. - 43. * I), -178.);
                V Tip = Core + V(-162., S * Pick(-83., 147.), Pick(-187., 112.));
                V Bend(481. + I * 121., S * (486. - 45. * I), Pick(341., 643.));
                Tendril(Vista, Foot, Bend, Tip, Pick(81., 143.), Wood.Shade(Pick(.74, 1.14)), Sap);
            }
            for (int I = 0; I < 4; ++I)
            {
                V P(183. - I * 83., S * (617. - I * 37.), -31.);
                V End = P + V(-78., -S * 237., -24.);
                Tendril(Ground, P, P + V(-51., -S * 98., Pick(167., 336.)), End, Pick(51., 73.), Wood, Sap);
                Stone(Ground, P + V(3., -S * 103., 19.), 54., BarkShade.As(Grain::Rock), .82);
            }
            Light({199., S * 391., 77.}, 113., 126., 0xe64c1d, .21);
        }
        if (Sub >= 3)
        {
            for (int I = -2; I <= 2; ++I)
            {
                const V A(1157. + I * 19., I * 86., 558.);
                const double Twist = 79. * sin(I * 2.13);
                const V Bend = A + V(-91., I * 67. + Twist, -243.);
                const V Root(963., -53. * I, -138.);
                Tendril(Vista, A, Bend, Root, Sub == 3 ? 129. : 67., Wood.Shade(.91 + .117 * I),
                        Mix(Wood, Sap, .49));
                Tendril(Vista, A + V(-49., 25., 0.), Bend + V(-43., -87., -121.),
                        Root + V(-51., 168., -63.), 29., BarkShade, Sap.Shade(.49));
            }
            if (Sub == 4 && Weather)
                Weather->Crystals.Add(CrystalCut::Root, Rng, Core + Front * 781., 0., 0);
            Light(Core + Front * 786., 179., 416., 0xff6923, .38);
        }
        Flurry(0xe89e64, 44, .92);
    }

    void Echoes()
    {
        const Finish Slate(Grain::Rock, 0x29243c), MistStone(Grain::Stone, 0x757591);
        const Finish Echo(Grain::Crystal, 0x8374c2, .18, 0, .39);
        Backdrop(0x0b0913, 0x130e24, .32, 891.);
        Path(Finish(Sub == 4 ? Grain::Stone : Grain::Soil, 0x625973), Slate, Sub == 4);
        const V Focus(220., 0., 194.);
        for (int I = 0; I < 9; ++I)
        {
            double W = 421. - 37. * I;
            double D = 1. - I * .09;
            V Base(319. + 61. * I, sin(I * .58) * 16., 242. + I * 3.);
            Finish Edge = Echo.Shade(D * .67);
            Hoop(Base, Right, W, 8. * D, 112 - I * 8, Forging::BlueSteel.Shade(D));
            Halo(Vista, Base + Front * 6., W + 11., 2.7 * D, Edge, 0., UE_DOUBLE_PI);
            Halo(Vista, Base + Front * 4., W - 13., 1.7 * D, Edge, 3.5, 1.61);
            for (int S : {-1, 1})
            {
                V A = Base + Right * W * S;
                V Lower = A - Up * (A.Z + 23.);
                // Seat the rings in a fluted capital. The inlay and its rim share
                // the same axis, even as the piers recede into the distance.
                const Finish Shaft = Mix(MistStone, Slate, .55).Shade(D);
                const double H = A.Z - Lower.Z;
                Forging::Turn(Vista, Up, {{0., 56. * D, .6, Shaft}, {34., 56. * D, 1., Shaft},
                              {38., 57. * D, .8, Forging::BlueSteel}, {43., 55. * D, .9, Forging::Flat},
                              {49., 47. * D, .8, Shaft}, {H - 46., 35. * D, .87, Shaft},
                              {H - 42., 40. * D, .9, Forging::BlueSteel}, {H - 37., 42. * D, .8, Edge},
                              {H - 34., 42. * D, .8, Edge}, {H - 30., 39. * D, .8, Forging::Flat},
                              {H - 26., 37. * D, .74, Shaft}, {H + 19., 37. * D, .8, Shaft},
                              {H + 24., 41. * D, .93, Forging::BlueSteel},
                              {H + 28., 39. * D, 1., Forging::Flat}}, Lower, .065);
                const V Crest = A + Front * (38. * D);
                Forging::Turn(Vista, Front, {{-10. * D, 23. * D, .6, Forging::Oxide},
                              {0., 23. * D, 1., Forging::BlueSteel}, {3. * D, 21. * D, 1., Forging::Polish},
                              {3. * D, 18. * D, .8, Forging::BlueSteel}, {1. * D, 16. * D, .6, Forging::Oxide}},
                              Crest);
                SetGem(Crest + Front * (2. * D), 12. * D, 17. * D, Edge, Forging::Flat, Forging::Polish, 2. * D);
                Light(Crest + Front * 11., W * .31, W * .62, 0x655db3, .234 * D);
            }
            if (Sub == 2 || Sub == 4)
                Halo(Vista, Base + Front * 13., W - 41., 4., Edge, .33 * I, .87);
        }
        Light(Focus, 613., 441., 0x5f51af, .19);
        // Repeated piles march back to the vanishing point.
        for (int S : {-1, 1})
            for (int I = 0; I < 5; ++I)
            {
                V B(71. + 96. * I, S * (457. + 54. * I), -39.);
                Stone(Ground, B, 71., Slate, 1.21);
                V Tip = B + V(-31., -S * 34., Pick(141., 271.) - I * 17.);
                Crystal(Ground, B, Tip, 49., Slate.As(Grain::Crystal), Echo, true);
            }
        Flurry(0x9d88bf, 39, .64);
    }

    void Silence()
    {
        // This is the one stretch with no weather and no stars in Quest.
        // After the repeating echo the horizon is the only remaining line.
        const Finish Slate(Grain::Rock, 0x3a3640), Ash(Grain::Soil, 0x82756e);
        Backdrop(0x0e0b18, Sub <= 2 ? 0x8f8275 : 0x554d53, .32, 471.);
        Path(Mix(Ash, Slate, .296), Slate);
        const V Edge(438., 0., 279.);
        const double Dim = 1.08 - Sub * .141;
        Vista.Quad(Edge - Right * 1921., Edge + Right * 1921., Edge + Right * 1921. + Up * 5.,
                   Edge - Right * 1921. + Up * 5., Finish(0xe4c393, .87, 0, Dim), Front);
        Light(Edge + Front * 31., 1211., 118., 0xe09f5c, Dim * .43);
        Light(Edge + Front * 42., 877., 79., 0xf3d7ab, Dim * .34);
        if (Sub == 4)
            Star(Edge + Front * 17., 24., Finish(0xffbe86, 1, 0, .73));
        for (int S : {-1, 1})
        {
            for (int I = 0; I < 8; ++I)
            {
                V B(53. + I * 61., S * (409. + 19. * I), -29.);
                Stone(Ground, B, Pick(42., 81.), Slate.Shade(Pick(.66, 1.21)), Pick(.41, 1.31));
                if (I % 2)
                    Bluff(B + V(114., S * 41., 0.), 71., Pick(81., 177.), -S * 49., Slate, Ash, false);
            }
            for (int I = 0; I < 51; ++I)
            {
                V B(Pick(-137., 313.), S * Pick(273., 609.), -3.);
                V Tip = B + V(-3., Pick(-14., 42.), Pick(11., 94.));
                Shoot(Ground, B, FMath::Lerp(B, Tip, .48) - Right * 21., Tip, Pick(1., 3.),
                      Mix(Slate, Ash, .41).As(Grain::Grass));
            }
        }
    }

    void OriginWound()
    {
        const auto &[Rift, Torchlight] = Mineral(CrystalCut::Wound);
        const Finish Glass(Grain::Crystal, 0x633257);
        Backdrop(0x281333, 0x160d26, .46, 2830.);
        Path(Finish(Grain::Soil, 0x745367), Rift);
        ShatteredEdge(CrystalCut::Wound);
        Stars(0xd574ac, 237);
        V C(1490., -36., 298.);
        const bool Whole = Sub == 3;
        if (Whole)
            Disc(C, 147., 0xdb7796);
        else
        {
            // Four ragged lips open from the same origin. Large dark plates
            // peel away as the original crack spreads across the field.
            for (int J = 0; J < 4; ++J)
            {
                constexpr double Angle[] = {.77, 2.17, 3.379, 6.098};
                const double A = Angle[J];
                V N(0., cos(A), sin(A)), Across = N ^ Front;
                const double Dim = Sub == 1 ? .35 : 1.;
                V Last = C;
                double Width = Dim * 31.;
                for (int I = 1; I < 28; ++I)
                {
                    const double R = 37. * I;
                    V Next = C + N * R + Across * Pick(-23., 31.);
                    const double W = Dim * Pick(8., 26.) * (1. - I / 32.);
                    for (int S : {-1, 1})
                    {
                        V P = Last + Across * Width * S, Q = Next + Across * W * S;
                        V Point = Q + V(291., 0., 0.) + Across * S * Pick(56., 231.) + N * 63.;
                        Vista.Tri(P, Q, Point, I % 2 ? Glass : Rift, Front);
                        Vista.Stem(P, Q, 2.4, 3.1, Finish(0xff9072, .79, 0., .94), 6);
                        if ((I + J + S) % 5 == 0)
                        {
                            const V Splinter = Q + Across * (S * (31. + I)) + N * 27.;
                            Shoot(Vista, Q, Splinter, Splinter + N * 91., 2.39,
                                  Finish(0xe56066, .86, 0., .69));
                        }
                    }
                    Vista.Quad(Last - Across * Width, Next - Across * W, Next + Across * W,
                               Last + Across * Width, Torchlight, Front);
                    if (I % 3 == 0)
                        Light(Next + Front * 39., 177., 207., 0xfa2737, .29);
                    Width = W;
                    Last = Next;
                }
            }
            const V Wound = C + Front * 112.;
            Vista.Oval(Wound, {34., 78., 79.}, 0x1c0e2b, 32, true);
            Halo(Vista, Wound + Front * 21., 71., 3., Torchlight);
            for (int J = 0; J < 7; ++J)
                Halo(Vista, Wound + Front * 26., 82. + J % 3 * 5., 1.54,
                     Mix(Glass, Torchlight, .67), J * .91, .32 + .14 * (J % 3));
        }
        Light(C + Front * 176., 573., 519., 0xea2045, .22);
        for (int S : {-1, 1})
        {
            for (int I = 0; I < 8; ++I)
            {
                V P(716. + I * 136., S * Pick(549., 971.), -153.);
                double H = Pick(298., 597.);
                Bluff(P, Pick(91., 152.), H, Pick(-81., 79.), Rift, Glass, false);
                if (I % 2 == 0)
                {
                    V Base = P + Front * 161.;
                    V Tip = P + V(-136., -S * 151., H * .97);
                    Crystal(Vista, Base, Tip, 91., Rift.As(Grain::Crystal), Torchlight, true);
                }
            }
            Light({331., 417. * S, 93.}, 141., 231., 0xff375e, .23);
        }
        Flurry(0xff4e61, 74, 1.13);
    }
};
} // namespace

bool Fracture(Scene &Location)
{
    Beyond Paint{Location};
    switch (Location.Zone)
    {
    case 11:
        Paint.Expanse();
        break;
    case 18:
        Paint.Verge();
        break;
    case 19:
    case 20:
        Paint.Maw();
        break;
    case 25:
        Paint.Resonance();
        break;
    case 26:
        Paint.Reach();
        break;
    case 27:
        Paint.ScarRoot();
        break;
    case 28:
        Paint.Echoes();
        break;
    case 29:
        Paint.Silence();
        break;
    case 30:
        Paint.OriginWound();
        break;
    default:
        return false;
    }
    return true;
}
} // namespace Meadow::Country

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestReachStream, "Quest.Environment.ReachStream",
                                EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestReachStream::RunTest(const FString &Parameters)
{
    using namespace Meadow;
    for (int Sub = 1; Sub <= 5; ++Sub)
    {
        const FString Place = FString::Printf(TEXT("Reach 26.%d"), Sub);
        Mesh Ground(false), Vista(false), Dust(false), Mist(false);
        DriftCue Cue;
        if (!TestTrue(Place, Country::Build(Ground, Vista, Dust, Mist, 26, Sub, &Cue)))
            return false;
        const bool Garden = Sub == 3 || Sub == 5;
        TestEqual(Place + TEXT(" no baked particles"), Dust.FirstVertex(), 0);
        TestEqual(Place + TEXT(" edge crystals"), Cue.Crystals.Count, Garden ? 0 : 56);
        if (Sub == 4)
        {
            TestTrue(Place + TEXT(" no corridor"), Cue.Layer == DriftLayer::None && Cue.ReachSlots.IsEmpty());
            continue;
        }
        TestTrue(Place + TEXT(" finishes"), Cue.Layer == DriftLayer::Reach &&
                 Cue.First.A == .035f && Cue.Second.A == .94f);
        FRandomStream Original(Cue.Seed), Road(Cue.Seed);
        TArray<int32> Visible;
        for (int I = 0; I < 279; ++I)
        {
            V P(Original.FRandRange(562, 1512), Original.FRandRange(-961, 961), Original.FRandRange(-83, 457));
            if (FMath::Abs(P.Y) < 216.)
                continue;
            Visible.Add(I);
            Original.FRandRange(2, 24);
            Original.FRandRange(.6, 2.1);
        }
        TestTrue(Place + TEXT(" hero clearance"), Cue.ReachSlots == Visible);
        DriftCue::Reach(Road, 0, 0);
        TestEqual(Place + TEXT(" later scenery draws"), Road.GetCurrentSeed(), Original.GetCurrentSeed());
    }
    return true;
}
#endif

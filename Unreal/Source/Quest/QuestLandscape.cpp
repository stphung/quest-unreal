#include "QuestLandscape.h"
#include "QuestLandscapeBrush.h"

namespace Meadow::Country
{
namespace
{
struct Realm : Scene
{
    void Pine(V P, double H, bool Snow)
    {
        Vista.Stem(P - Up * 8, P + Up * H * .89, H * .037, H * .012, 0x3e3844);
        Finish Tip(Snow ? 0x52858a : 0x42634e), Shade(0x152d3c);
        for (int J = 0; J < 8; ++J)
        {
            const double T = J / 8.;
            V B = P + Up * H * (.12 + T * .83);
            for (int K = 0; K < 6; ++K)
            {
                double A = K * Circle / 6. + J * 2.19;
                V Out(cos(A), sin(A), 0), Side = Up ^ Out;
                double W = H * (1. - .66 * T) * Pick(.135, .29);
                V End = B + (Out - Up * .36) * W;
                V Peak = B + Up * H * .20;
                Finish Sprig = Mix(Shade, Tip, .22 + T * .63);
                Vista.Tri(B + Side * W * .81, End, Peak, Sprig, Out + Up);
                Vista.Tri(End, B - Side * W * .73, Peak, Sprig.Shade(.73), Out + Up);
                if (Snow)
                    Vista.Tri(End + Up * (W * .24), Peak + Out * 1.6, B + Side * (W * .65) + Up * (W * .17),
                              Finish(0xa7c9d5).Shade(.74 + T * .41), Out + Up);
                for (int L : {-1, 1})
                {
                    V Branch = B + (Out * .7 + Side * .43 * L) * W;
                    Vista.Tri(B, Branch - Up * W * .53, Peak - Up * .1 * H, Sprig.Shade(.87), Out + Up);
                }
            }
        }
    }

    void Pass(bool Tundra)
    {
        const bool Snow = Tundra || Sub == 2;
        Sky(Tundra ? 0xf5caa3 : 0xffc78b, Tundra ? 0x3a719d : 0x4882bb);
        Disc({3770., 598., 301.}, Tundra ? 86. : 119., 0xffdea2);
        Ridge(3500., 170., 169., 0x5c7899, 0x94a8be, 139.);
        Ridge(2360., 69., 205., 0x314764, 0x7b92ad, Snow ? -61. : 91.);
        Ridge(1500., -41., 126., 0x1e324a, 0x416c89, Snow ? -93. : 53.);
        Light({1560, 102, -67}, 1560., 288., 0x9bc9ff, .33);
        Finish Earth(Snow ? 0xc1d1d6 : 0x867969), Rock(Snow ? 0x688399 : 0x4f4c56);
        const bool Lake = Tundra && Sub == 3;
        Path(Lake ? Finish(0x5d9eaa, .48, .08, .19) : Earth, Rock);
        for (int S : {-1, 1})
        {
            for (int I = 0; I < 13; ++I)
            {
                V P(Pick(560., 1300.), S * Pick(237., 946.), Pick(-57., 12.));
                double H = Pick(63., 214.) * (Tundra ? .62 : 1.);
                if (!Tundra || Sub == 1 || Sub == 3)
                    Pine(P, H, Snow);
                if (I < 7)
                    Stone(Vista, P - Up * 47, Pick(73., 137.), Rock.Shade(Pick(.61, .92)), Pick(1., 2.1));
            }
            for (int I = 0; I < 6; ++I)
            {
                V P(Pick(68., 428.), S * Pick(407., 690.), -35.);
                double W = Pick(43., 91.);
                if (Tundra && (Sub == 2 || Sub == 4))
                {
                    double H = Pick(127., 271.) + (I == 1 ? 68. : 0.);
                    const double L = Pick(-71., 48.);
                    P += V(127., 61. * S, 0.);
                    W *= .83;
                    Bluff(P, W, H, L, Finish(0x255d81, .68, .02, .18), 0xaed7e2, true);
                    V Top = P + V(.22 * W, L * .92, H * .93);
                    Vista.Loft({{Top - Up * 9, W * .63, W * .73},
                                {Top, W * .59, W * .64},
                                {Top + Up * 21, W * .21, W * .37}},
                               0xc4d9e8, 11, false, .076);
                    for (int J = 0; J < 7; ++J)
                    {
                        V Q = Top + V(-W * .51, Pick(-.52, .51) * W, -3.);
                        Vista.HornCurve(Q, Q + V(-7., 1., -29.), Q + V(-9., S * 3., -Pick(27., 69.)),
                                        Pick(3., 8.), Finish(0x9acddd, .41, .05, .26));
                    }
                    Stone(Ground, P + V(-135., -64. * S, 0.), W * 1.19, 0x71899d, 1.31);
                    Stone(Ground, P + V(-159., -71. * S, .85 * W), W * 1.07, 0xc3dbe5, .35);
                }
                else
                {
                    double Shape = Pick(.69, 1.93);
                    Stone(Ground, P, W, Rock.Shade(Pick(.64, .98)), Shape);
                    if (Snow)
                        Stone(Ground, P + V(.17, -.32, Shape * .71) * W, W * .74, 0xd4e3ee, .41);
                }
            }
            // A forest of dark tips just above the snowline.
            for (int I = 0; I < 135; ++I)
            {
                double Y = S * Pick(61., 934.);
                V B(Pick(850., 1480.), Y, -82. + .069 * FMath::Abs(Y));
                double H = Pick(60., 139.);
                Vista.Tri(B - Right * H * .21, B + Right * H * .21, B + Up * H,
                          Finish(0x213b50).Shade(Pick(.76, 1.25)), Front);
            }
        }
        if (Tundra)
        {
            for (int S : {-1, 1})
                for (int I = 0; I < 14; ++I)
                {
                    V A(Pick(-169., 276.), S * Pick(309., 485.), 4.);
                    Stone(Ground, A, Pick(24., 71.), Finish(0xacccdd).Shade(Pick(.88, 1.15)), Pick(.18, .51));
                    for (int J = 0; J < 8; ++J)
                        Shoot(Ground, A, A + V(Pick(-7., 7.), S * 11., 14.),
                              A + V(3., Pick(-25., 25.), Pick(19., 43.)), 2., I % 3 ? 0x6a818f : 0x7e6758);
                }
            // Curtains of northern light behind the snow-capped ridges.
            for (int I = 0; I < 62; ++I)
            {
                double Y = -2120. + I * 68.;
                double H = 263. + 71. * sin(.0039 * Y) + 22. * cos(.0062 * Y);
                Light({3020, Y, H}, 93., 296., I % 9 ? 0x53f5d6 : 0x9890fd, Pick(.09, .33), -94.);
            }
            if (Sub == 4)
            {
                // A frozen burial portal, with axe-head finials and a royal sigil.
                for (int S : {-1, 1})
                {
                    V B(977., S * 161., -35.);
                    Vista.Loft(
                        {{B, 61, 62}, {B + Up * 254, 42, 47}, {B + Up * 302, 52, 49}, {B + Up * 379, 7, 7}},
                        0x384b69, 12, false, .11);
                    for (int J : {0, 1, 4, 5})
                        Vista.Stem(B + Up * (65. * J), B + Up * (65. * J + 9), 58, 54, Brass, 19);
                    V Cap = B + V(-38, 0, 261);
                    Vista.Stem(Cap, Cap + V(-3., -161. * S, 73.), 21, 31, 0x4c6881, 14);
                    Vista.Stem(B + V(-45, 0, 102), Cap, 4, 5, ArcLight, 7);
                }
                Vista.Block({1010., 0., 100.}, {27., 148., 153.}, 0x1a344e);
                for (int I = 0; I < 3; ++I)
                {
                    V Step(652. + 173. * I, 0., -53. + I * 17.);
                    Vista.Block(Step, {93., 297. - I * 34., 42.}, 0x597d96);
                    Vista.Block(Step + Up * 41., {96., 301. - I * 34., 5.}, 0xb5d0df);
                }
                V Crest(893., 0., 224.);
                Halo(Vista, Crest, 49., 4., Brass);
                for (int S = -1; S <= 1; ++S)
                    Vista.Stem(Crest + Right * S * 17 - Up * 25,
                               Crest + Right * S * 31 + Up * (S ? 19. : 57.), 8, 2, ArcLight);
                Light(Crest + Front * 9., 97., 134., 0x6cd6f8, .32);
            }
            if (Lake)
                for (int I = 0; I < 46; ++I)
                {
                    V B(Pick(-258., 364.), Pick(-720., 720.), -1.5);
                    for (int J = 0; J < 4; ++J)
                    {
                        V T = B + V(Pick(-21., 17.), Pick(21., 54.), 0.);
                        Ground.Tri(B, B + Front * 2, T, Finish(0xacd8e2, .5, 0, .17), Up);
                        B = T;
                    }
                }
            Flurry(0xd7f4ff, 162, 1.11);
        }
        else
        {
            // A trace of the trade route still clings to the cliffs.
            Standard({194., -396., -3.}, 216., 0x90253b, true);
            if (Sub == 1)
            {
                V Hub(271., 421., 59.);
                Halo(Ground, Hub, 61., 7., Bark);
                Halo(Ground, Hub + Front, 66., 1.9, Steel);
                for (int I = 0; I < 9; ++I)
                    Ground.Stem(Hub, Hub + V(0., cos(Circle * I / 9), sin(Circle * I / 9)) * 59., 4, 3,
                                0xa47846);
                Ground.Stem(Hub + Front * 9, Hub - Front * 116, 12, 14, Bark, 13);
                for (int I = -4; I <= 4; ++I)
                    Ground.Block(Hub + V(66., I * 17., 14. - I * 9.), {41, 8, 61},
                                 Finish(0x865339).Shade(Pick(.67, 1.)), FRotator(0, 0, 29.));
            }
            if (Sub == 2)
                for (int I = 0; I < 6; ++I)
                {
                    V B(79., 363. + 29 * I, 19.);
                    Ground.HornCurve(B, B + Up * 136., B + V(-71., -6., 114. - I * 12.), 13, Bone);
                }
            if (Sub == 3)
                for (int I = 0; I < 3; ++I)
                {
                    V A(-164. + I * 21., 246. + I * 27., -1.);
                    Ground.HornCurve(A, A + V(19., 52., 2.), A + V(57., 136., 1.), 5, 0x3d3041);
                }
            Flurry(Snow ? 0xcdeaff : 0xf6b76f, 64);
        }
    }

    void Well(V P, double W, Finish Rock, Finish Lip)
    {
        Vista.Loft({{P - Up * 53, W * 1.34, W * 1.18},
                    {P + Up * 17, W * 1.03, W},
                    {P + Up * 106, .81 * W, .73 * W},
                    {P + Up * 148, .93 * W, .87 * W}},
                   Rock, 15, false, .044);
        Vista.Stem(P + Up * 139, P + Up * 155, .95 * W, .97 * W, Lip, 26);
        Vista.Stem(P + Up * 155, P + Up * 158, .90 * W, .90 * W, Flame, 28);
        Light(P + V(-W, 0., 169.), W * 2.7, W * 1.9, 0xff671c, .53);
    }

    // Trace the pour over the lip, down the rock and across the lower
    // shelf. A single cross section supplies both sides of each join.
    // Cooling crust, orange mantle and the hot vein share its edges.
    void Flow(std::initializer_list<V> Spillway, double W, double Slope)
    {
        constexpr int Samples = 45;
        constexpr double Band[] = {-1.38, -1.05, -.59, -.16, .34, .91, 1.33};
        const Finish Heat[] = {{0x702231, .87, 0, .53}, {0xbd301a, .8, 0, .76}, {0xfa5412, .74, 0, 1.42},
                               {0xffaf34, .72, 0, 2.06}, {0xff7619, .74, 0, 1.68}, {0xed4218, .81, 0, 1.19},
                               {0x862129, .87, 0, .61}};
        const int Last = int(Spillway.size()) - 1;
        auto At = [&](int I) { return Spillway.begin()[FMath::Clamp(I, 0, Last)]; };
        V Bed[Samples];
        double Width[Samples];
        for (int J = 0; J < Samples; ++J)
        {
            const double T = J / double(Samples - 1), U = T * Last;
            const int I = FMath::Min(int(U), Last - 1);
            V A = FMath::CubicInterp(At(I), (At(I + 1) - At(I - 1)) * .39, At(I + 1),
                                     (At(I + 2) - At(I)) * .39, U - I);
            A.Y += Slope * sin(UE_DOUBLE_PI * T) + W * .29 * sin(3 * UE_DOUBLE_PI * T);
            Bed[J] = A;
            Width[J] = W * (1. + .15 * sin(T * 19.) + .07 * cos(T * 36.) + .16 * FMath::SmoothStep(.84, 1., T));
            if (J % 8 == 0)
                Light(A + Front * 6., W * 4.6, W * 8., 0xff4a0e, .31);
        }
        Vista.Patch(7, Samples, [&](int I, int J) -> Mesh::PatchSample {
            const double T = J / double(Samples - 1);
            const V Down = Bed[FMath::Min(J + 1, Samples - 1)] - Bed[FMath::Max(0, J - 1)];
            const double Swell = .071 * sin(27. * T + 1.63 * I) + .042 * cos(46. * T + 3.71 * I);
            const V P = Bed[J] + Right * (Width[J] * (Band[I] + Swell));
            const V N = ((Right ^ Down).GetSafeNormal() + Right * (.21 * Band[I])).GetSafeNormal();
            const double Vein = sin(24. * T - 1.9 * I) + .63 * cos(16. * T + I);
            const double Fissure = (I == 1 || I == 5) ? .23 * sin(37. * T + I) : .0;
            return {P, N, Heat[I].Shade(.93 + .091 * Vein + Fissure)};
        });
    }

    void Canyon(Finish Shale, bool Molten)
    {
        for (int S : {-1, 1})
        {
            for (int I = 0; I < 16; ++I)
            {
                const double W = Pick(107., 185.);
                V A(Pick(559., 2196.), S * Pick(544., 953.), -135.);
                if (I > 10)
                    A.Y *= .78;
                // Preserve the random sequence, but give the vent a clear
                // path in front of the cliffs and loose boulders.
                if (Molten && FMath::Abs(A.Y) < 653. + W)
                    A.X += .64 * FMath::Max(0., 1154. - A.X);
                double H = Pick(319., 721.);
                double Lean = S * Pick(-69., 179.);
                Finish Wall = Shale.Shade(Pick(.92, 1.45));
                Bluff(A, W, H, Lean, Wall, Molten ? 0xb64936 : Zone == 7 ? 0x705395 : 0xbd674e, false);
            }
            for (int I = 0; I < 7; ++I)
            {
                V A(Pick(446., 1336.), S * Pick(409., 822.), -96.);
                if (Molten && FMath::Abs(A.Y) < 819.)
                    A.X += .62 * FMath::Max(0., 1126. - A.X);
                Stone(Vista, A, Pick(73., 177.), Shale.Shade(1.32), Pick(1.1, 2.4));
            }
            if (Molten)
            {
                V B(723., S * (456. + Sub * 12.), -78.);
                double H = 371. + 39 * S;
                Bluff(B, 138., H, S * 27., Shale, 0xcc653e, false);
                V Lip = B + V(-6., S * 18., H * .981);
                // The pouring lip is part of the cliff. The ledge under the
                // falls reaches the waterline rather than stopping at the vent.
                V Basin(247., S * 348., -14.);
                Vista.Loft({{Basin + V(228., S * 36., -13.), 127., 166.},
                            {Basin + V(236., S * 51., 108.), 122., 137.},
                            {Lip + V(-47., -9. * S, -129.), 88., 97.},
                            {Lip + V(-3., 0., -37.), 69., 75.},
                            {Lip, 73., 64.}},
                           Mix(Shale, 0xc64d26, .16), 13, false, .135);
                Vista.Oval(Lip, {77., 45., 7.}, Finish(0xe35124, .87, 0, 1.61), 22, true);
                Flow({Lip + V(-54., 0., 6.), Lip + V(-96., 0., -8.), Lip + V(-151., -19. * S, -112.),
                      Basin + V(180., S * 68., 141. + (S + 1) * 27.), Basin + V(80., S * 31., 126.),
                      Basin + V(44., S * 16., 69.), Basin},
                     Pick(13., 24.), S * 11.);
                Light(Basin + V(-17., 3., 61.), 141., 238., 0xee5027, .33);
                for (int I = -5; I <= 5; ++I)
                {
                    V Droplet = FMath::Lerp(Basin, Lip + Front * 81., Pick(.1, .44));
                    Droplet += V(-7., 13. * I, 0.);
                    Vista.HornCurve(Droplet, Droplet + V(-32., 3. * I, 21.), Droplet + V(-26., 9. * I, -58.),
                                    Pick(2., 5.), Finish(0xf06829, .8, 0, .83));
                }
                Light(Lip + Front * 87., 161., 121., 0xff651f, .41);
            }
        }
    }

    void Furnace()
    {
        const bool Volcano = Zone == 5, Rim = Zone == 12, Kiln = Zone == 13;
        const Finish Coal(0x38283a), Scoria(0x472237), Cinder(0x69423a);
        Sky(Rim ? 0xff9866 : 0xf05d37, Volcano ? 0x5c3d5f : 0x581c35, .74);
        Ridge(3120., 88., 169., 0x4b2636, 0x9c4553);
        Ridge(1930., -63., 118., 0x341e32, 0x723346);
        Light({1530., 22., 113.}, 1281, 511, 0xff6a2d, .34);
        Vista.Block({1160, 0, -102}, {1130, 1779, 58}, Finish(0xe63e18, .87, 0, 1.42));
        for (int J = 0; J < 182; ++J)
        {
            V B(Pick(401., 1786.), Pick(-1220., 1220.), -42.);
            double R = Pick(8., 96.);
            Vista.Quad(B + Front * R * .085, B - Right * R, B - Front * R * .094, B + Right * R,
                       J % 4 ? Flame : 0x9a3223, Up);
        }
        Path(Volcano ? Cinder : 0x65424c, Coal, Kiln);
        if (Volcano)
        {
            // A broad caldera with a split lip and an incandescent river
            // visible in front of the blackened foothills.
            V Foot(2040., Sub % 2 ? 238. : -270., -98.);
            Vista.Loft({{Foot, 729., 972.},
                        {Foot + Up * 167, 444., 576.},
                        {Foot + V(64., -26., 325.), 258., 337.},
                        {Foot + V(92., 7., 392.), 194., 235.}},
                       0x4d2a3c, 18, false, .09);
            V Vent = Foot + V(38., 11., 394.);
            Vista.Oval(Vent, {211., 256., 19.}, Finish(0xe94b26, .82, 0, 2.), 26, true);
            for (int I = -1; I <= 1; ++I)
                Flow({Vent + V(-151., 105. * I, 11.), Vent + V(-219., 136. * I, -9.),
                      Foot + V(-426., 289. * I, 220.), Foot + V(-706., 382. * I, 114.),
                      Foot + V(-897., I * 468., 24.)},
                     I ? 9. : 24., I * 38. + 16.);
            for (int J = 0; J < 24; ++J)
            {
                const double W = Pick(47., 137.);
                V Plume = Vent + V(Pick(-90., 63.), J * 17. + Pick(-68., 68.), J * 9.);
                Vista.Oval(Plume, V(.83, 1.19, .59) * W, Mix(0x783b49, 0x3f324a, J * .054), 14, true);
            }
            Light(Vent + Front * 247, 592, 291, 0xff6317, .71);
            if (Sub == 3)
                for (int S : {-1, 1})
                    for (int J = 0; J < 4; ++J)
                    {
                        V B(803. + 147. * J, S * (277. + 124. * J), -47.);
                        double H = 177. + J * 48. + S * 31.;
                        Vista.Block(B + Up * H * .5, {81., 69., .5 * H}, 0x292237);
                        Vista.Stem(B + Up * H, B + Up * (H + 111), 107, 3, 0x22192e, 8);
                        for (int K : {-1, 0, 1})
                            Vista.Block(B + V(-87., K * 31., H - 61.), {4., 6., 21.}, Flame);
                    }
            if (Sub == 4)
                for (int J = -1; J <= 1; ++J)
                {
                    V B(1321., J * 207., -131.);
                    Well(B, Pick(92., 143.), Coal, Brass);
                    for (int I = -3; I <= 3; ++I)
                    {
                        V A = B + V(0., I * 21., 154.);
                        Vista.HornCurve(A, A + V(-19., I * 3., 31.), A + V(11., I * 17., Pick(39., 98.)), 7.,
                                        Flame);
                    }
                    Light(B + Front * 123. + Up * 149., 276., 132., 0xff631c, .41);
                }
        }
        else if (!Rim)
        {
            if (Kiln)
            {
                for (int S : {-1, 1})
                    for (int J = 0; J < 3; ++J)
                    {
                        V B(870. + J * 230., S * (375. - 86. * J), 87. + J * 63.);
                        Well(B, 82., Coal, Brass);
                        for (int K : {-1, 1})
                            Vista.Stem(B + V(8., 81 * K, 129.), B + V(8., 163 * K, 701.), 7., 7., Steel);
                        Flow({B + V(-50., -37. * S, 158.), B + V(-84., -37. * S, 157.),
                              B + V(-103., -37. * S, 117.), B + V(-121., -39. * S, -19.),
                              B + V(-143., -39. * S, -294.)},
                             9., 5. * S);
                    }
            }
            else
            {
                Disc({1374., 12., 233.}, Sub == 5 ? 121. : 71., 0xff6727);
                for (int I = 0; I < 7; ++I)
                {
                    const double R = 153. + I * 27.;
                    Halo(Vista, {1280., 10., 233.}, R, 3.1, I % 3 ? Scoria : Flame, I * .67,
                         Pick(1.71, 4.92));
                }
            }
        }
        Canyon(Rim ? 0x604047 : Scoria, !Rim);
        if (Rim)
        {
            // The iron survey bridge gives way over a rift.
            for (int S : {-1, 1})
            {
                V B(972., S * 181., -42.);
                Vista.Block(B + Up * 113., {48, 38, 141}, Coal);
                for (int I = 0; I < 5; ++I)
                    Vista.Block(B + V(0., I * 116 * S, 204. - I * 15.), {66., 58., 18.}, Cinder,
                                FRotator(0, 0, S * 7));
                Vista.Stem(B + Up * 219., B + Up * 349., 7, 5, Bark);
                Vista.Stem(B + Up * 277., B + V(0, 259 * S, 239.), 2, 2, Brass);
                Vista.Stem(B + Up * 284., B + V(0, -94 * S, 147.), 2, 2, Bark);
                if (Sub == 3)
                    Vista.Tri(B + V(-65, -21 * S, 206), B + V(-78, 62 * S, 298), B + V(-72, 141 * S, 204),
                              0xbe7547, Front);
            }
            Bluff({1740., 117., -137.}, 263., 327., -31., 0x4c2432, 0xac5b44, false);
            Bluff({1650., -239., -168.}, 227., 343., 132., 0x4c2432, 0x98463a, false);
            Vista.Loft({{{1367., -16., -111.}, 241., 432.},
                        {{1424., 0., -24.}, 179., 279.},
                        {{1548., 53., 92.}, 151., 194.},
                        {{1651., 65., 164.}, 74., 102.}},
                       0x623041, 13, false, .079);
            Flow({{1599., 69., 167.}, {1513., 73., 157.}, {1347., 66., 89.}, {1204., -19., 26.},
                  {1136., -42., -53.}},
                 12., -37.);
            Light({1097., 0., 37.}, 461., 310., 0xff5621, .73);
        }
        for (int S : {-1, 1})
        {
            for (int I = 0; I < 8; ++I)
            {
                V P(Pick(51., 327.), S * Pick(387., 599.), -29.);
                if (!Rim)
                    P.Y += S * .65 * FMath::Max(0., 485. - FMath::Abs(P.Y));
                Stone(Ground, P, Pick(37., 73.), Coal.Shade(Pick(.81, 1.45)), Pick(.98, 1.82));
                if (Rim && Sub >= 4)
                    Crystal(Ground, P, P + V(-53., S * 108., Pick(118., 202.)), 31.,
                            Finish(0x741a31, .59, .12, .12), Finish(0xc92239, .5, 0, .54));
            }
            for (int J = 0; J < 7; ++J)
            {
                V A(Pick(-219., 276.), S * Pick(335., 557.), 1.);
                for (int I = 0; I < 6; ++I)
                {
                    V B = A + V(Pick(21., 43.), Pick(-52., 41.), 0.);
                    Ground.Quad(A - Right * 3, A + Right * 3, B + Right * 2, B - Right * 2, Flame, Up);
                    A = B;
                }
            }
            Light({302., S * 377., 53.}, 316., 174., 0xff5718, .41);
        }
        Flurry(0xff8f3c, 112, 2.4);
        Flurry(0xa68777, 70, .41);
    }

    void Cloud(V P, double W, uint32 Hue, bool Clear)
    {
        for (int I = -3; I <= 3; ++I)
        {
            V N = P + Right * W * .59 * I + Up * (W * .084 * sin(I * 2.7 + P.Y));
            double H = (1. - FMath::Abs(I) * .19) * Pick(.57, 1.03);
            Vista.Oval(N, V(.74, 1., H * (Clear ? .59 : .87)) * W,
                       Finish(Hue, .95, 0, Clear ? .22 : .4).Shade(Pick(.81, 1.09)), 16, true);
        }
        if (Clear)
        {
            for (int I = 0; I < 4; ++I)
            {
                V A = P + V(-.68, Pick(-1.27, 1.02), Pick(.22, .43)) * W;
                Vista.HornCurve(A, A + V(0., 1.31, -.13) * W, A + V(.01, Pick(1.61, 2.54), .27) * W,
                                W * Pick(.025, .08), Finish(0xc8e8f6, .98, 0, .29));
            }
        }
        Light(P + V(-W, 0., .21 * W), W * 3., W, 0xffebce, Clear ? .13 : .26);
    }

    void Isle(V P, double R)
    {
        const Finish Bank(0x635974, .92, 0, .11), Moss(0x729f47, .91, 0, .086);
        const double Skew = Pick(-.51, .51);
        for (int I = 0; I < 6; ++I)
        {
            V Foot = P + V(-.36, Pick(-.82, .82), -.03) * R;
            V Tip = Foot + V(.33, Skew + Pick(-.34, .12), Pick(-1.55, -.55)) * R;
            V Bend = Foot + V(-.14, .11, -.62) * R;
            Finish Edge = Bank.Shade(Pick(.61, 1.07));
            if (R < 88.)
                Shoot(Vista, Foot, Bend, Tip, R * .184, Edge);
            else
                Vista.HornCurve(Foot, Bend, Tip, R * .184, Edge);
        }
        Vista.Loft({{P + V(R * .17, R * Skew, -R * (1.34 + Skew)), R * .07, R * .139},
                    {P + V(0., R * .24, -R * .87), R * .36, R * .54},
                    {P - Up * R * .28, R * .58, R * .91},
                    {P - Up * R * .09, R * .67, R}},
                   Bank, 12, false, .086);
        Vista.Loft({{P - Up * R * .14, R * .66, R * 1.01},
                    {P, R * .72, R * 1.04},
                    {P + Up * .084 * R, R * .47, R * .78},
                    {P + Up * .122 * R, R * .17, R * .39}},
                   Moss, 12, false, .074);
        for (int S : {-1, 1})
        {
            V B = P + V(-.26, S * .68, -.12) * R;
            Vista.HornCurve(B, B + V(-.13, S * .37, -.35) * R, B + V(.21, -S * .31, -.69) * R, R * .29,
                            Bank.Shade(.81));
            for (int I = 0; I < 5; ++I)
            {
                V Q = P + V(-.71, S * Pick(.17, .77), -.075) * R;
                V Bend = Q + V(-.07, .14 * S, -.29) * R;
                V Tip = Q + V(.16, -.05, Pick(-.84, -.39)) * R;
                double W = R * Pick(.018, .055);
                if (R < 88.)
                    Shoot(Vista, Q, Bend, Tip, W, I % 2 ? 0x336047 : 0x457437);
                else
                    Vista.HornCurve(Q, Bend, Tip, W, I % 2 ? 0x336047 : 0x457437);
            }
        }
        if (R > 70)
        {
            for (int I = 0; I < 41; ++I)
            {
                V A = P + V(-.51, Pick(-.89, .89), .021) * R;
                Vista.Tri(A - Right * .021 * R, A + Right * .034 * R, A + V(-.02, -.03, Pick(.025, .092)) * R,
                          I % 2 ? 0x60903e : 0x9ebd52, Front);
            }
            for (double K : {-.78, -.58, .69})
                Pine(P + Right * R * K, R * Pick(.35, .81), false);
        }
    }

    void Watchtower(V P, double H, double W)
    {
        V Top = P + Up * H;
        const Finish Stone(0x353957), Edge(0x738298);
        Vista.Loft({{P, W * 1.13, W * 1.19},
                    {P + Up * H * .39, W * .96, W * .98},
                    {Top - Up * W * .43, W * .77, W * .81},
                    {Top, W * 1.12, W * 1.16}},
                   Stone, 10, false, .09);
        Vista.Loft({{Top, W * 1.24, W * 1.24},
                    {Top + Up * W * .21, W * .92, W * .97},
                    {Top + Up * W * 1.17, W * .63, W * .62},
                    {Top + Up * W * 2.74, 1, 1}},
                   0x222943, 13, false, .081);
        for (int I : {-1, 1})
        {
            V EdgePost = Top + V(-.48, I * 1., 0.) * W;
            Vista.Stem(EdgePost - Up * H, EdgePost, W * .23, W * .155, Edge, 10);
            Vista.Stem(EdgePost, EdgePost + Up * W * .89, W * .23, 1., Brass, 10);
            for (int J = 0; J < 3; ++J)
            {
                V Q = Top + V(-.99, I * .34, -1. - J * .91) * W;
                Vista.Block(Q, V(.094, .059, .251) * W, Finish(0xffb43d, .9, 0, 1.43));
            }
        }
        for (int I : {-1, 0, 1})
            Vista.Stem(Top + Up * W * .15 * I, Top + Up * W * (.15 * I + .06), W * 1.17, W * 1.19, Brass, 18);
        Vista.Stem(Top + Up * 2.53 * W, Top + Up * 3.11 * W, 4, 2, Brass);
        Vista.Oval(Top + Up * 3.11 * W, V(.11, .11, .18) * W, ArcLight, 12, true);
    }

    void Air()
    {
        const bool Storm = Zone == 10 || Sub == 3;
        Sky(Storm ? 0x976d58 : 0x60bddd, Storm ? 0x241d44 : 0x1f4694, Storm ? .68 : .47);
        if (!Storm)
            Disc({3480., 166., 309.}, 73., 0xffdb7a);
        for (int I = -4; I <= 4; ++I)
        {
            V B(Pick(2540., 3420.), 417. * I, Pick(-146., 118.));
            if (!Storm)
                B.Z = -217. + FMath::Abs(I) * 47. + Pick(-26., 58.);
            Cloud(B, Pick(119., 241.), Storm ? 0x836e79 : 0xa5c9e1, !Storm);
            if (Storm)
                Cloud(B + Up * 493, Pick(134., 201.), 0x4a3646, false);
            else if (FMath::Abs(I) >= 2)
                Cloud(B + Up * Pick(209., 376.), Pick(95., 148.), 0x8bb0d7, true);
        }
        Light({1870., -175., 113.}, 1560., 454., Storm ? 0xe48646 : 0xffda83, Storm ? .25 : .083);
        if (Zone == 9)
        {
            Path(0x93755c, 0x635868, Sub == 1);
            for (int S : {-1, 1})
            {
                for (int I = 0; I < 5; ++I)
                {
                    V B(Pick(1587., 2470.), S * Pick(211., 1491.), Pick(-16., 391.));
                    Isle(B, Pick(27., 77.));
                }
                V L(924., S < 0 ? -557. : 467., S < 0 ? 115. : 219.);
                Isle(L, S < 0 ? 207. : 131.);
                if (S > 0 && (Sub == 1 || Sub == 4))
                {
                    Watchtower(L + V(0., 13., 7.), 115., 26.);
                    Watchtower(L + V(13., -54., 4.), 71., 18.);
                    Watchtower(L + V(-17., 64., 1.), 62., 13.);
                }
                if (S < 0)
                {
                    Isle(L + V(145., -162., 91.), 98.);
                    for (int K = 0; K < 7; ++K)
                    {
                        V A = L + V(-138., 52. + K * 25., 8.);
                        Vista.Block(A, {38., 12., 6.}, Bark, FRotator(0., 0., Pick(-7., 7.)));
                        if (K % 3 == 0)
                        {
                            Vista.Stem(A - Up * 34, A + Up * 38, 7., 8., Bark);
                            Vista.Stem(A + Up * 24, A + Up * 34, 9., 9., Brass);
                        }
                    }
                    for (int K = 0; K < 8; ++K)
                        Halo(Vista, L + V(-138., 202., -8. - 19. * K), 13., 2.35, Steel);
                }
                if (Sub == 3)
                    Lightning(L + V(0., S * 61., 246.), L + V(0., 0., 57.));
                if (Sub == 1 || Sub == 2)
                {
                    V Bollard(179., S * 397., -8.);
                    Ground.Stem(Bollard, Bollard + Up * 137, 26, 19, Bark, 17);
                    for (int J : {0, 3, 4, 5})
                        Ground.Stem(Bollard + Up * (J * 21. + 15), Bollard + Up * (J * 21. + 23), 27, 27,
                                    Brass, 17);
                    Ground.Stem(Bollard + Up * 124, Bollard + Up * 136, 29, 30, Steel, 19);
                    Ground.Stem(Bollard + Up * 95, Bollard + V(0, S * 324, 6), 7, 7, Bark, 12);
                }
                else
                    for (int J = 0; J < 3; ++J)
                    {
                        V B(197. + J * 64., S * (436. + J * 59.), -16.);
                        double H = Pick(49., 99.);
                        Stone(Ground, B, 67., 0x625568, H / 62.);
                        Stone(Ground, B + Up * H * .69, 51., 0x537e40, .54);
                        for (int K = 0; K < 14; ++K)
                        {
                            V A = B + V(Pick(-42., 19.), Pick(-51., 32.), H * .72);
                            Shoot(Ground, A, A + V(-5., 4., 21.), A + V(2., 17., Pick(21., 48.)),
                                  Pick(2., 5.), K % 2 ? 0x84a43e : 0x6a8a3b);
                        }
                    }
            }
            for (int I = -14; I <= 14; ++I)
            {
                V A(393., I * 55., -13.);
                Stone(Ground, A, 31., I % 3 ? 0x5e6850 : 0x598149, Pick(.56, 1.24));
            }
            if (Sub < 4)
                Span({905., -435., 118.}, {905., 407., 231.}, Sub == 2 ? 58. : 97., Sub == 2);
            if (Sub == 1)
                Standard({169., -462., -8.}, 252., 0x9a273d, true);
            for (int J = 0; J < 7; ++J)
            {
                V P(Pick(1250., 1683.), Pick(-236., 289.), Pick(243., 347.));
                for (int S : {-1, 1})
                {
                    Dust.Tri(P, P + V(0., 15 * S, 10.), P + V(0., 24 * S, 8.), 0x314459, Front);
                    Dust.Tri(P, P + V(0., 8 * S, 3.), P + V(0., 15 * S, 10.), 0x314459, Front);
                }
            }
        }
        else
        {
            Path(0x6b6472, 0x414160, true);
            for (int I = -11; I <= 11; ++I)
            {
                V A(419., 65. * I, -18.);
                Ground.Block(A, {21., 32., 27.}, Steel);
                if (I % 3 == 0)
                    Ground.Block(A + Up * 39., {23., 26., 16.}, 0x484464);
            }
            for (int S : {-1, 1})
            {
                for (int I = 0; I < 6; ++I)
                {
                    V P(734. + I * 174., S * (512. - 51. * I + 40. * sin(I * 4.)), -93.);
                    Watchtower(P, Pick(194., 359.), Pick(44., 76.));
                }
                // A pair of iron conductors carries the storm above the bridge.
                V Coils(412., S * 438., -3.);
                for (int I = 0; I < 6; ++I)
                {
                    V Q = Coils + Up * I * 44;
                    Ground.Stem(Q, Q + Up * 43, 57. - I * 5, 51. - I * 5, Steel, 18);
                    Ground.Stem(Q + Up * 31, Q + Up * 39, 61. - I * 5, 61. - I * 5, I % 2 ? Brass : ArcLight,
                                18);
                }
                for (int K : {-1, 1})
                    Ground.HornCurve(Coils + Up * 261., Coils + V(0, K * 61, 327), Coils + V(0, K * 13, 377),
                                     19., Brass);
                V Ball = Coils + Up * 321;
                Ground.Oval(Ball, {23, 23, 28}, ArcLight, 18, true);
                Light(Ball + Front * 30., 93., 137., 0x57baff, .62);
                Lightning(Ball - Front * 70., V(1021., 136. * S, Sub == 3 ? 233. : 431.));
                Standard({139., S * 395., -3.}, 191., 0x2f426e, false);
            }
            if (Sub == 3)
            {
                V Core(973., 0., 231.);
                for (int I = 0; I < 4; ++I)
                    Halo(Vista, Core, 121. + I * 21., I % 2 ? 6 : 2, I % 2 ? Brass : ArcLight);
                Disc(Core, 49., 0x618eff);
            }
            if (Sub == 4)
                Watchtower({1623., 6., -67.}, 231., 42.);
        }
        Flurry(Storm ? 0x9ee6ff : 0xffddb6, 73);
    }

    void Prism()
    {
        const bool Cave = Zone == 7, Sun = Zone == 17;
        Finish Veil(Cave ? 0x392451 : Sun ? 0x925b60 : Zone == 16 ? 0x4a356c : 0x383967);
        Finish Body(Cave ? 0x4969b0 : Sun ? 0x7a6392 : Zone == 16 ? 0x9289cb : 0x5097ae, .54, .12, .097);
        Finish Shimmer(Cave ? 0x78e0ff : Sun ? 0xffdd84 : Zone == 16 ? 0xffc3f2 : 0x75ece4, .61, .09, .55);
        Sky(Sun ? 0xffb39a : Cave ? 0x7158b2 : 0x93d8eb, Sun ? 0x673974 : Cave ? 0x17193a : 0x3d448f);
        Path(Sun ? 0x9e8392 : Cave ? 0x675481 : 0x8e9dac, Veil, Zone >= 16);
        Ridge(2310., 117., 179., Veil, Body);
        if (Cave)
        {
            Canyon(0x2e2148, false);
            for (int I = 0; I < 38; ++I)
            {
                V Top(Pick(535., 1421.), Pick(-1050., 1050.), 509.);
                double L = Pick(82., 201.) + (FMath::Abs(Top.Y) > 519. ? 89. : 0.);
                Crystal(Vista, Top, Top + V(7., Pick(-51., 51.), -L), L * .219, Mix(Veil, Body, .23), Body);
            }
            if (Sub == 4)
            {
                V Heart(1231., 0., -6.);
                Bluff(Heart - Up * 192., 231., 231., -19., Veil, Body, false);
                for (int I = 0; I < 18; ++I)
                {
                    V A = Heart + V(Pick(-156., 31.), Pick(-171., 171.), -189.);
                    Crystal(Vista, A, A + V(-9., A.Y * .38, Pick(219., 314.)), 34., Veil, Body);
                }
                Crystal(Vista, Heart, Heart + Up * 377., 146., 0x532781, 0xfca7ff);
                Light(Heart + V(-128., 0., 208.), 391., 552., 0xed70fb, .38);
            }
        }
        if (Sun)
        {
            for (int S = 0; S < (Sub == 5 ? 2 : 1); ++S)
            {
                V B(2210., Sub == 5 ? S * 369. - 178. : 57., S ? 214. : 302.);
                Disc(B, S ? 54. : 83., S ? 0x9ee7ff : 0xffda5c);
                for (double K : {1.31, 1.41, 1.76})
                    Halo(Vista, B, (S ? 57. : 84.) * K, 3., Brass);
                for (int J = 0; J < 24; ++J)
                {
                    V Out(0., cos(Circle * J / 24.), sin(Circle * J / 24.));
                    Vista.Stem(B + Out * 103., B + Out * (J % 2 ? 143. : 191.), 5, 1., Brass);
                }
            }
        }
        Ridge(1600., -61., 96., Veil, Mix(Body, Veil, .57));
        for (int S : {-1, 1})
        {
            for (int I = 0; I < 21; ++I)
            {
                V A(Pick(633., 1822.), S * Pick(287., 1131.), -61.);
                double H = Pick(151., 449.);
                V B = A + V(17., S * Pick(-97., 186.), H);
                Finish Face = Mix(Body, Veil, Pick(.13, .75));
                Crystal(Vista, A, B, Pick(45., 95.), Face, Mix(Body, Shimmer, .56), !Cave);
            }
            for (int J = 0; J < 4; ++J)
            {
                V B(Pick(-29., 241.), S * Pick(411., 582.), -31.);
                Stone(Ground, B, 72., Veil);
                for (int I = -1; I <= 1; ++I)
                {
                    V Tip = B + V(-28., I * 63., Pick(121., 238.) - FMath::Abs(I) * 46.);
                    Finish Tone = I == 0 ? Body : Mix(Body, Veil, .44);
                    Crystal(Ground, B + Right * I * 26., Tip, Pick(23., 38.), Tone, Shimmer, !Cave);
                }
            }
            Light({202., S * 399., 69.}, 187., 261., Sun ? 0xff9c4f : Cave ? 0x9e6afa : 0x57e8e7, .24);
            if (Zone == 16)
                for (int J = 0; J < 3; ++J)
                {
                    V A(960. + J * 204., S * (513. - J * 61.), 22. + J * 183.);
                    for (int I = 0; I < 16; ++I)
                    {
                        V P = A + V(11. * I, -S * 33. * I, I * (J % 2 ? -16. : 16.));
                        Vista.Block(P, {39., 18., 9.}, Mix(Body, Veil, .39));
                        Vista.Block(P + V(-39., 0., 8.), {3, 19, 2}, Shimmer);
                    }
                }
            if (Zone == 15)
                for (int J = 0; J < 15; ++J)
                {
                    V A(Pick(933., 1580.), S * Pick(46., 651.), Pick(47., 418.));
                    Crystal(Dust, A, A + V(0., S * Pick(-43., 17.), Pick(21., 59.)), 12., Body, Shimmer,
                            true);
                }
            if (Cave || Zone == 16)
                for (int J = 0; J < 5; ++J)
                    Light({801., S * (223. + J * 46.), 219.}, Pick(29., 68.), 426.,
                          J % 2 ? 0x7395ff : 0xcf84fe, Pick(.09, .26), S * 163.);
        }
        Flurry(Sun ? 0xffda73 : 0x79f6ff, 132);
    }

    void Tombs()
    {
        const bool Ruin = Zone == 4, Hall = Zone == 21, Books = Zone == 22, Throne = Zone == 23;
        const uint32 Hue = Ruin ? 0xbb93e7 : Hall ? 0xffaa36 : Books ? 0xe3f2df : 0xe3597f;
        const Finish Beacon(Hue, .75, 0, 1.33), Stone(Hall ? 0x774339 : Books ? 0x92909a : 0x4a4357);
        const Finish Metal(Hall ? 0xc78339 : Books ? 0xdcc9a9 : 0xb6803f, .54, .38);
        Sky(Hall ? 0x793d37 : Ruin ? 0x483d70 : 0x3d2c60, 0x1c1a37, .43);
        Path(Hall ? 0x8e6652 : Books ? 0x918d89 : 0x68576b, Stone.Shade(.67), true);
        Light({1180, 5, 203}, 594., 413., Hue, .35);
        // Carry the paved aisle right through the arch to anchor the
        // columns even when the foreground slides away in a transition.
        Vista.Block({1641., 0., -67.}, {1272., 1469., 31.}, Stone.Shade(.74));
        if (!Ruin || Sub != 2)
        {
            for (int I = 0; I < 12; ++I)
                for (int J = -7; J <= 7; ++J)
                {
                    V B(511. + 203. * I, 172. * J + double((I % 2) * 81), -24.);
                    Finish Tile = Mix(Stone, 0xb3a09c, .081).Shade(Pick(.61, .89));
                    Vista.Block(B, {100.6, 85.2, 15.}, Tile);
                }
            for (int S : {-1, 1})
                Vista.Block({1443., S * 126., -8.}, {1002., 3., 1.}, Metal);
        }
        if (Ruin && Sub == 2)
        {
            Vista.Block({929, 0, -31}, {731, 1013, 18}, Finish(0x155672, .37, .04, .15));
            for (int I = 0; I < 127; ++I)
            {
                V P(Pick(508., 1318.), Pick(-868., 868.), -11.);
                Vista.Quad(P - Right * 54, P - Front * 4, P + Right * 31, P + Front * 6,
                           Finish(0x68b68f, .61, .04, .18), Up);
            }
        }
        for (int S : {-1, 1})
        {
            for (int J = 0; J < 5; ++J)
            {
                V P(411. + J * 317., S * (482. - J * 21.), -27.);
                double H = (Ruin && Sub <= 2 ? Pick(123., 378.) : 547.);
                Vista.Loft({{P, 66., 72.},
                            {P + Up * H * .19, 49., 53.},
                            {P + Up * H * .93, 39., 46.},
                            {P + Up * H, 64., 68.}},
                           Stone.Shade(.91), 11, false, .103);
                for (int K : {0, 1, 2})
                    Vista.Stem(P + Up * H * .11 * K, P + Up * (H * .11 * K + 9.), 67., 66., Metal, 18);
                if (Hall)
                {
                    Crystal(Vista, P + V(-81., -37. * S, 17.), P + V(-64., 42. * S, 436.), 84.,
                            Finish(0x8c431b, .61, .21, .29), Beacon);
                    Light(P + V(-113., 0., 203.), 179., 331., Hue, .32);
                }
                if (J < 4 && (Hall || Throne || (Ruin && Sub <= 2)))
                {
                    V A = P + V(-93., -112. * S, 0.);
                    Vigil(A, 1.07 + .16 * J, Stone.Shade(.71), Beacon);
                    Light(A + V(-68., 0., 121. + 13. * J), 93., 142., Hue, .31);
                }
            }
            if (!Books)
            {
                // Retaining galleries frame the processional instead of
                // letting the flagstones meet the distant sky.
                for (int J = 0; J < 7; ++J)
                {
                    V A(628. + J * 229., S * (671. + J * 37.), -13.);
                    Finish Wall = Stone.Shade(Pick(.51, .81));
                    Vista.Block(A + Up * 314., {118., 47., 324.}, Wall);
                    V Edge = A - Right * S * 47.;
                    Vista.Stem(Edge, Edge + Up * 529., 39., 29., Wall.Shade(1.18), 13);
                    for (int K = 0; K < 4; ++K)
                        Vista.Block(A + Up * (61. + K * 129.), {119., 58., 11.}, Wall.Shade(1.43));
                    V Lantern = Edge + V(-48., -58. * S, 189.);
                    Vista.Stem(Edge + Up * 129., Lantern - Up * 14., 9., 13., Metal, 9);
                    Vista.Stem(Edge + Up * 184., Lantern, 7., 9., Metal, 9);
                    Vista.Stem(Lantern - Up * 14., Lantern + Up * 12., 18., 38., Metal, 11);
                    Vista.HornCurve(Lantern + Up * 12., Lantern + V(-7., 4., 61.), Lantern + V(7., -11., 84.),
                                    17., Beacon);
                    Light(Lantern + Front * 18., 97., 127., Hue, .39);
                }
            }
            // Tablet niches follow the curving gallery.
            if (Books)
                for (int J = 0; J < 7; ++J)
                    for (int I = 0; I < 8; ++I)
                    {
                        double Y = S * (249. + 81. * I + 17. * (J % 2));
                        V Q(1210. - I * 69., Y, 41. + J * 79.);
                        Vista.Block(Q, {57., 39., 39.}, 0x1c2036);
                        for (double K : {-1., 1.})
                        {
                            Vista.Block(Q + V(-62., 0., K * 37.), {11., 44., 4.}, Metal);
                            Vista.Block(Q + V(-62., K * 37., 0.), {9., 3., 35.}, Stone);
                        }
                        if ((J * 8 + I + Sub) % 7 != 0)
                        {
                            Finish Tablet = Mix(Stone, Beacon, Pick(.1, .41));
                            Vista.Block(Q + V(-62., 0., 0.), {6., 21., 28.}, Tablet,
                                        FRotator(0, 0, Pick(-6., 6.)));
                            for (int K = 0; K < 3; ++K)
                                Vista.Block(Q + V(-72., 0., K * 11. - 9.), {1., Pick(4., 16.), 1.6}, Beacon);
                        }
                    }
            if (Throne || Books)
            {
                V B(254., S * 472., -4.);
                Ground.Stem(B, B + Up * 488., 37, 41, Stone, 20);
                Ground.Stem(B + Up * 127., B + Up * 143., 52, 48, Metal, 20);
                Ground.Stem(B + Up * 405., B + Up * 424., 53, 57, Metal, 20);
                Ground.Cloth(
                    [=](double X, double Y) {
                        double T = X / 17., U = Y / 29.;
                        return B + V(-61. + 4. * cos(11. * T + 1.4 * U), 97. * (T - .5),
                                     411. - U * (269. + 41. * sin(T * UE_DOUBLE_PI)));
                    },
                    17, 29, Throne ? 0x831f40 : 0x29496a);
                V Crest = B + V(-71., 0., 264.);
                for (int I : {-1, 1})
                    for (int J : {-1, 1})
                        Ground.Stem(Crest + Right * I * 26., Crest + Up * J * 49., 2., 2., Metal, 7);
                Ground.Oval(Crest, {4., 9., 17.}, Beacon, 13, true);
                Light(Crest + Front * 11., 54., 101., Hue, .38);
            }
        }
        for (int J = 0; J < 3; ++J)
        {
            V B(837. + 428. * J, 0., -19.);
            double W = Ruin ? 229. : 308. - J * 33.;
            Portal(Vista, B, W, Ruin ? 151. : 214., Stone, Metal, Ruin && Sub == 1);
        }
        if (Ruin && Sub == 3)
        {
            V Base(1273., 0., -16.);
            Vista.Block(Base + Up * 157., {41., 186., 184.}, 0x202239);
            for (int S : {-1, 1})
            {
                Vista.Block(Base + V(-44., 73. * S, 172.), {4., 67., 168.}, 0x40354e);
                Vista.Stem(Base + V(-59., -146. * S, 43.), Base + V(-59., 133. * S, 309.), 6., 6., Steel);
            }
            V Seal = Base + V(-73., 0., 128.);
            Halo(Vista, Seal, 39., 6., Metal);
            Halo(Vista, Seal, 25., 1.5, Beacon);
            Light(Seal + Front * 17., 88., 109., Hue, .34);
        }
        if (Hall || Throne)
        {
            for (int I = 0; I < 11; ++I)
            {
                V B(481. + I * 39., 0., I * 13.);
                Vista.Block(B, {24., 276. - I * 8., 9.}, Stone);
                Vista.Block(B + V(-25., 0., 3.), {1., 276. - I * 8., 2.}, Metal);
                if (Throne)
                    Vista.Block(B + Up * 6., {27., 84., 4.}, 0x7f2438);
            }
        }
        if (Throne && Sub == 2)
        {
            // The vacant council chamber precedes the royal causeway.
            Vista.Block({1362., 0., 61.}, {472., 321., 66.}, Stone);
            Vista.Block({1362., 0., 128.}, {477., 329., 6.}, Stone.Shade(1.23));
            V Table(1174., 0., 201.);
            Vista.Stem(Table - Up * 81., Table, 43., 57., Stone, 19);
            Vista.Stem(Table - Up * 12., Table + Up * 7., 213., 209., Stone, 37);
            Vista.Stem(Table + Up * 7., Table + Up * 14., 209., 211., Metal, 37);
            for (int I = -3; I <= 3; ++I)
            {
                V Out(cos(I * .482), sin(I * .482), 0.);
                V Chair = Table + Out * 241. - Up * 37.;
                Vista.Stem(Chair - Up * 46., Chair - Up * 9., 35., 27., Stone, 12);
                Vista.Block(Chair, {42., 38., 14.}, Stone);
                V Back = Chair + Out * 31.;
                Vista.Stem(Back, Back + Up * 171., 31., 39., 0x4d273e, 9);
                Vista.Stem(Back + Up * 161., Back + Up * 179., 42., 39., Metal, 11);
                Vista.Oval(Back + V(-36., 0., 123.), {6., 13., 21.}, Beacon, 13, true);
            }
        }
        else if (Throne)
        {
            V Seat(961., 0., 148.);
            Vista.Block(Seat, {73., 97., 13.}, 0x3e2439);
            Vista.Block(Seat + V(39., 0., 87.), {16., 91., 96.}, 0x571d38);
            for (int I = -3; I <= 3; ++I)
            {
                V A = Seat + V(21., 27. * I, 91.);
                double H = 151. - FMath::Abs(I) * 26.;
                Vista.HornCurve(A, A + V(0., I * 9., H * .31), A + Up * H, 17., Metal);
            }
            for (int S : {-1, 1})
            {
                V A = Seat + V(0., S * 83., 33.);
                Vista.Block(A, {68., 17., 31.}, Metal);
                Vista.Oval(A + Front * 68., {23., 21., 27.}, Brass, 14, true);
            }
            Light(Seat + V(-74., 0., 143.), 139., 234., 0xff641e, .36);
        }
        if (Books)
        {
            // Floating pages cluster where knowledge is sealed away.
            V C(967., 0., 298.);
            for (int I = 0; I < 15; ++I)
            {
                const double A = Circle * I / 15.;
                V B = C + V(14. * sin(A * 3.), 152. * cos(A), 117. * sin(A));
                Dust.Block(B, {7., 17., 23.}, Finish(0x6e92ac, .74, .11, .29),
                           FRotator(0, 21. * cos(A), 31. * sin(A)));
                Dust.Block(B + Front * 9., {2., 3., 14.}, Beacon);
            }
            Disc(C, 31., Hue);
        }
        if (Hall || Ruin)
            for (int S : {-1, 1})
                for (int I = 0; I < 9; ++I)
                {
                    V A(Pick(113., 314.), S * Pick(352., 532.), -1.);
                    double H = Pick(27., 127.);
                    Ground.Stem(A, A + Up * H, 8., 9., Bone, 11);
                    Ground.Stem(A + Up * H, A + Up * (H + 8.), 12., 12., Brass, 12);
                    Ground.HornCurve(A + Up * (H + 8.), A + V(-3., 4., H + 24.), A + V(0., -5., H + 32.), 7.,
                                     Beacon);
                    Light(A + Front * 11. + Up * (H + 21.), 44., 67., Hue, .42);
                }
        Flurry(Hue, 86, 1.34);
    }
};
} // namespace

bool Build(Mesh &Ground, Mesh &Vista, Mesh &Dust, Mesh &Mist, int Zone, int Subzone)
{
    Realm Paint{{Ground, Vista, Dust, Mist, Zone, Subzone, FRandomStream(7919 * Zone + 47 * Subzone)}};
    switch (Zone)
    {
    case 3:
    case 6:
        Paint.Pass(Zone == 6);
        break;
    case 5:
    case 12:
    case 13:
    case 14:
        Paint.Furnace();
        break;
    case 7:
    case 15:
    case 16:
    case 17:
        Paint.Prism();
        break;
    case 9:
    case 10:
        Paint.Air();
        break;
    case 4:
    case 21:
    case 22:
    case 23:
        Paint.Tombs();
        break;
    default:
        return Zone >= 31 ? Weaving(Paint) : Fracture(Paint);
    }
    return true;
}
} // namespace Meadow::Country

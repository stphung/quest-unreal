#include "CarvedArch.h"

namespace Meadow
{
void CarvedArch::Build(Mesh &M, V Spring, double Radius, int Bay, bool Broken) const
{
    // The deep reveal and the rolls are continuous. The cut blocks sit proud of
    // the shadow bed, each with its own dressed edge, return and worn arris.
    // Profile coordinates are in cm at the throne room's 308 cm spring radius.
    constexpr double Reference = 308.;
    const double Scale = Radius / Reference;
    auto Radial = [](double T) { return V(0., cos(T), sin(T)); };
    const V Front(-1., 0., 0.);
    constexpr int Blocks = 23;
    // Keep a fallen span open through every layer of the moulding.
    const bool Near = !Broken && Bay == 0 && Radius >= 230.;
    const int Samples = Broken ? 27 : Near ? 113 : 65;
    const double Sweep = UE_DOUBLE_PI * (Broken ? 5. / Blocks : 1.);
    auto Angle = [&](int I) { return I * Sweep / (Samples - 1); };
    for (int SpanIndex = 0; SpanIndex < (Broken ? 2 : 1); ++SpanIndex)
    {
        const double Start = SpanIndex ? UE_DOUBLE_PI - Sweep : 0.;
        auto Profile = [&](double R0, double Z0, double R1, double Z1, Finish Dye) {
            M.Patch(Samples, 2, [&](int I, int J) -> Mesh::PatchSample {
                const V Out = Radial(Start + Angle(I));
                const V P = Out * (Reference + (J ? R1 : R0)) + Front * (J ? Z1 : Z0);
                return {Spring + P * Scale, (Out * (Z0 - Z1) + Front * (R1 - R0)).GetSafeNormal(), Dye};
            });
        };
        auto Roll = [&](double R, double Z, double Width, double Height, Finish Dye) {
            const int Steps = Near ? 11 : 7;
            M.Patch(Samples, Steps, [&](int I, int J) -> Mesh::PatchSample {
                const V Out = Radial(Start + Angle(I));
                double T = J * UE_DOUBLE_PI / (Steps - 1);
                const V P = Out * (Reference + R - Width * cos(T)) + Front * (Z + Height * sin(T));
                const V N = Front * (Width * sin(T)) - Out * (Height * cos(T));
                return {Spring + P * Scale, N.GetSafeNormal(), Dye};
            });
        };
        Profile(-58., -88., -58., 17., Bed);
        if (Chased)
        {
            // Paired fillets on the soffit continue through the archway.
            for (double Depth : {-52., -8.})
                Roll(-58., Depth, 4., 4., Trim);
            Roll(40., 33., 1.6, 3., Band);
        }
        Profile(-58., 17., -52., 23., Stone);
        Profile(-52., 23., -49., 23., Band);
        Profile(-49., 23., -49., 37., Bed);
        Roll(-42., 37., 7., 11., Stone.Shade(.71));
        Profile(-35., 37., -35., 27., Bed);
        Profile(-35., 27., -27., 27., Groove);
        Roll(-31., 28., 2.6, 4., Trim);
        Profile(-27., 27., -27., 39., Bed);
        Profile(-27., 39., 29., 39., Bed);
        Profile(29., 39., 29., 30., Bed);
        Profile(29., 30., 43., 30., Groove);
        Roll(35., 31., 3.8, 6., Edge);
        Profile(43., 30., 43., 49., Bed);
        Roll(52., 49., 9., 15., Stone.Shade(.83));
        Profile(61., 49., 64., 41., Band);
        Profile(64., 41., 68., 41., Stone);
        Profile(68., 41., 68., -88., Bed);
    }
    for (int I = 0; I < Blocks; ++I)
    {
        if (Broken && I >= 5 && I < Blocks - 5)
            continue;
        const double Span = UE_DOUBLE_PI / Blocks, Mid = Span * (I + .5);
        const bool Header = (I + 1) % 4 == 0;
        const double Relief = (Header ? 86. : 67.) + 4.1 * cos(I * 4.63) + 1.9 * sin(I * 1.29);
        const Finish Cut = Stone.Shade(Header ? 1.08 : .71 + .14 * cos(I * 3.67 + Bay));
        auto Corner = [&](int K, double Inset, double Depth) {
            const double T = Mid + ((K == 0 || K == 3) ? -1. : 1.) * (.474 * Span - Inset / Reference);
            return Spring + Scale * (Radial(T) * (K < 2 ? Reference - 27. + Inset : Reference + 29. - Inset) + Front * Depth);
        };
        auto Border = [&](double A, double B, double From, double To, Finish Dye) {
            for (int K = 0; K < 4; ++K)
            {
                const int Next = (K + 1) % 4;
                V Side = Radial(Mid + UE_DOUBLE_PI * (1. - .5 * K));
                M.Quad(Corner(K, A, From), Corner(Next, A, From), Corner(Next, B, To), Corner(K, B, To),
                       Dye, Front * (B - A) + Side * (To - From));
            }
        };
        auto Panel = [&](double Inset, double Depth, Finish Dye) {
            M.Quad(Corner(0, Inset, Depth), Corner(1, Inset, Depth), Corner(2, Inset, Depth),
                   Corner(3, Inset, Depth), Dye, Front);
        };
        Border(0., 0., 32., Relief - 5., Cut.Shade(.52));
        Border(0., 4., Relief - 5., Relief, Cut.Shade(1.21));
        if (Chased)
        {
            const V Out = Radial(Mid);
            const V Center = Spring + (Out * Reference + Front * (Relief - (Header ? 3. : 12.))) * Scale;
            if (Header)
            {
                M.Stem(Center, Center + Front * (4. * Scale), 8. * Scale, 6. * Scale, Band, 18, true);
                M.Oval(Center + Front * (4. * Scale), V(3., 5., 5.) * Scale, Edge, 10, true);
            }
            else
            {
                Border(6., 7.5, Relief + .25, Relief + .65, Trim);
                for (int K : {-1, 1})
                {
                    const V End = Center + Out * (K * 9. * Scale);
                    M.Stem(End, End + Front * (2. * Scale), 2.6 * Scale, 2. * Scale, Band, 8, true);
                }
            }
        }
        if (Header)
        {
            Border(4., 6., Relief, Relief + 2., Band);
            Border(6., 9., Relief + 2., Relief + 2., Trim);
            Border(9., 12., Relief + 2., Relief - 3., Band);
            Panel(12., Relief - 3., Cut.Shade(.86));
            continue;
        }
        Border(4., 8., Relief, Relief, Cut);
        Border(8., 11., Relief, Relief - 12., Cut.Shade(.42));
        Panel(11., Relief - 12., Cut.Shade(.55));
    }
}
} // namespace Meadow

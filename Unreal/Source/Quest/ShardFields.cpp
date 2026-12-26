#include "ShardFields.h"
#include "QuestTerrainArt.h"

namespace Meadow::Terra
{
namespace
{
constexpr double Tau = UE_DOUBLE_PI * 2.;
const V Up(0., 0., 1.);
double Part(int Seed, int K) { return FMath::Frac(sin(Seed * 12.9898 + K * 78.233) * 43758.5453); }
} // namespace

void Quartz(Mesh &M, V Foot, V Tip, double Wide, Finish Dye, int Seed)
{
    const V Way = Tip - Foot, Z = Way.GetSafeNormal();
    const double Tall = Way.Size();
    V X, Y;
    Z.FindBestAxisVectors(X, Y);
    constexpr int Sides = 6;
    double Angle[Sides + 1], High[Sides];
    for (int I = 0; I < Sides; ++I)
    {
        Angle[I] = (I + .55 * (Part(Seed, I) - .5) + Part(Seed, 40)) * Tau / Sides;
        // Each face of the point begins at a height of its own.
        High[I] = 1. - FMath::Clamp(Wide / Tall, .06, .5) * (1.0 + 1.5 * Part(Seed, I + 10));
    }
    Angle[Sides] = Angle[0] + Tau;
    const V Peak = Foot + Way + (X * (Part(Seed, 21) - .5) + Y * (Part(Seed, 22) - .5)) * Wide * .5;
    auto At = [&](int I, double T) {
        const double R = Wide * FMath::Lerp(1.06, .92, T);
        return Foot + Way * T + (X * cos(Angle[I % Sides]) + Y * sin(Angle[I % Sides])) * R;
    };
    constexpr double Bevel = .06;
    for (int I = 0; I < Sides; ++I)
    {
        const int J = (I + 1) % Sides;
        const V A = At(I, 0.), B = At(J, 0.), C = At(J, High[J]), D = At(I, High[I]), Out = (A + B) * .5 - Foot;
        const Finish Face = Dye.Shade(.82f + .36f * float(Part(Seed, I + 30)));
        const V Side = B - A;
        M.Quad(A + Side * Bevel, B - Side * Bevel, C - Side * Bevel, D + Side * Bevel, Face, Out);
        M.Tri(D + Side * Bevel, C - Side * Bevel, Peak, Face.Shade(1.1f), Out + Z * Wide);
        // Every edge is ground off a little, so that it catches the light.
        const V Next = At((J + 1) % Sides, 0.) - B, E = At((J + 1) % Sides, High[(J + 1) % Sides]);
        const V Turn = (B - Foot);
        M.Quad(B - Side * Bevel, B + Next * Bevel, C + Next * Bevel, C - Side * Bevel, Dye.Shade(1.5f), Turn);
        M.Tri(C - Side * Bevel, C + (E - C).GetSafeNormal() * Next.Size() * Bevel, Peak, Dye.Shade(1.5f), Turn + Z * Wide);
    }
}

void Druse(Mesh &M, V Foot, double Size, Finish Dye, int Count, int Seed)
{
    for (int I = 0; I < Count; ++I)
    {
        const int Key = Seed * 31 + I;
        const double A = I * 2.399 + Part(Key, 1), Off = FMath::Sqrt((I + .3) / Count), Tall = Size * FMath::Lerp(1., .28, Off) * (.7 + .5 * Part(Key, 2));
        const V Out(cos(A), sin(A), 0.), Root = Foot + Out * (Size * .34 * Off) - Up * (Size * .10);
        Quartz(M, Root, Root + (Up + Out * (.10 + .75 * Off * Part(Key, 3))).GetSafeNormal() * Tall, Tall * (.10 + .09 * Part(Key, 4)), Dye.Shade(.8f + .4f * float(Part(Key, 5))), Key);
    }
}

void Slab(Mesh &M, double Half, double Tall, Finish Dye, int Seed, bool Glass)
{
    // The outline, from the foot up one side, over the point and down.
    TArray<V> Rim;
    constexpr double Shoulder = 1. - 1. / 3.4;
    for (int S : {-1, 1})
        for (int I = 0; I <= 9; ++I)
        {
            const double T = S < 0 ? I / 9. : 1. - I / 9.;
            const double H = T < .6 ? Shoulder * T / .6 : FMath::Lerp(Shoulder, 1., (T - .6) / .4);
            if (S > 0 && I == 0)
                continue;
            // Chips are missing here and there.
            const double Torn = 1. + .035 * (Part(Seed, I * 2 + (S > 0)) - .3);
            Rim.Add(V(0., S * Half * SlabHalf(H) * Torn, Tall * H * (T > .9 ? Torn : 1.)));
        }
    const double Thick = 3.5 + .035 * Half;
    const V Heart(0., 0., Tall * .42);
    for (int I = 0; I + 1 < Rim.Num(); ++I)
    {
        const V A = Rim[I], B = Rim[I + 1], Out = ((A + B) * .5 - Heart);
        const V InA = A + (Heart - A) * .055, InB = B + (Heart - B) * .055;
        const double Edge = Thick * (.55 + .5 * Part(Seed, I + 50));
        const V Skew = Up * (3. * (Part(Seed, I + 70) - .5));
        for (int S : {-1, 1})
        {
            const V Face(S, 0., 0.);
            // A cut bevel around the glass, then the raw edge.
            M.Quad(InA + Face * Thick, InB + Face * Thick, B + Face * Edge * .4 + Skew, A + Face * Edge * .4 + Skew, Dye.Shade(1.2f + .5f * float(Part(Seed, I + 90))), Face + Out.GetSafeNormal() * .7);
            if (Glass)
                M.Tri(InA + Face * Thick, InB + Face * Thick, Heart + Face * Thick, Dye, Face);
        }
        M.Quad(A + V(Edge * .4, 0., 0.) + Skew, B + V(Edge * .4, 0., 0.) + Skew, B - V(Edge * .4, 0., 0.) + Skew, A - V(Edge * .4, 0., 0.) + Skew, Dye.Shade(.7f + .9f * float(Part(Seed, I + 110))), Out);
    }
    if (Glass)
        for (int S : {-1, 1})
            M.Tri(Rim[0] + (Heart - Rim[0]) * .055 + V(S * Thick, 0., 0.), Rim.Last() + (Heart - Rim.Last()) * .055 + V(S * Thick, 0., 0.), Heart + V(S * Thick, 0., 0.), Dye, V(S, 0., 0.));
    for (int I = 0; I < 14; ++I)
    {
        // It has broken through the ground, and grown at its foot.
        const double Y = Half * (2.3 * (I / 13.) - 1.15), S = I % 2 ? 1. : -1., High = Tall * (.05 + .13 * Part(Seed, I + 130));
        const V Root(S * (Thick + 5. * Part(Seed, I + 150)), Y, -8.);
        Quartz(M, Root, Root + V(S * High * (.3 + .5 * Part(Seed, I + 170)), Y * .18 + High * .5 * (Part(Seed, I + 190) - .5), High + 8.), High * .16, Dye.Shade(1.2f), Seed * 7 + I);
    }
}

void Islet(Mesh &Earth, Mesh &Gems, V Middle, double Size, Finish Soil, Finish Dye, int Seed)
{
    for (int S : {1, -1})
    {
        // The image is a little smaller and leaves a gap in between.
        const double Big = S > 0 ? Size : Size * .82, Gap = S > 0 ? 0. : Size * 1.55;
        const V Here = Middle + Up * Gap;
        auto Out = [&](double A) { return Big * (.72 + .22 * sin(A * 2. + Seed) + .11 * sin(A * 5. + Seed * 2.) + .06 * sin(A * 11. + Seed)); };
        Earth.Patch(49, 17, [&](int I, int J) -> Mesh::PatchSample {
            const double A = -S * (I % 48) * Tau / 48.;
            auto At = [&](double A2, double Row) {
                const V Way(cos(A2), sin(A2), 0.);
                if (Row <= 4.)
                {
                    const double R = Out(A2) * Row / 4.;
                    return Here + Way * R + Up * (S * Big * .05 * sin(A2 * 3. + Row * 2. + Seed) * Row / 4. * (1. - .5 * Row / 4.));
                }
                // The broken root, in ledges.
                const double T = (Row - 4.) / 12., Step = FMath::FloorToDouble(T * 5.) / 5. * .6 + T * .4;
                const double R = Out(A2) * FMath::Pow(1. - T, .75) * (1. + .16 * sin(A2 * 7. + Row * 1.9 + Seed));
                return Here + Way * R - Up * (S * Big * (1.05 * Step + .10 * sin(A2 * 4. + Seed + Row)));
            };
            const double Row = J;
            const V P = At(A, Row), Du = At(A + .05, Row) - At(A - .05, Row), Dv = At(A, FMath::Min(16., Row + .5)) - At(A, FMath::Max(.02, Row - .5));
            V N = (Du ^ Dv).GetSafeNormal(1.e-9, Up * S);
            if ((N | (P - (Here - Up * (S * Big * .3)))) < 0.)
                N = -N;
            const Finish Bed = Soil.Shade(Row <= 4. ? 1.25f : .62f + .3f * float(Part(Seed + J, 3)));
            return {P, N, Bed};
        });
        for (int I = 0; I < 9; ++I)
        {
            const double A = I * 2.399 + Seed, R = Out(A) * (.15 + .6 * Part(Seed, I));
            const double Tall = Big * (.16 + .42 * Part(Seed, I + 20) * (1. - .5 * R / Big));
            const V Root = Here + V(cos(A) * R, sin(A) * R, -S * Big * .03);
            Quartz(Gems, Root, Root + V(cos(A) * Tall * .28, sin(A) * Tall * .28, S * Tall), Tall * .13, Dye.Shade(.8f + .5f * float(Part(Seed, I + 40))), Seed * 17 + I);
        }
        // Veins of crystal run through the root.
        for (int I = 0; I < 7; ++I)
        {
            const double A = I * 2.1 + Seed * .7, R = Out(A) * .55;
            const V Root = Here + V(cos(A) * R, sin(A) * R, -S * Big * (.25 + .3 * Part(Seed, I + 60)));
            Quartz(Gems, Root, Root + V(cos(A) * Big * .3, sin(A) * Big * .3, -S * Big * .24), Big * .035, Dye, Seed * 19 + I);
        }
    }
}

void FoldedStair(Mesh &Stone, Mesh &Gems, V Middle, double Size, int Side, Finish Soil, Finish Dye)
{
    auto Orbit = [&](double T) {
        const double A = 7.41 * T + .167, W = Size * (1. - .27 * T);
        return Middle + V(-Side * W * sin(A), Side * W * cos(A), T * Size * 1.258);
    };
    constexpr int Steps = 52;
    for (int I = 0; I < Steps; ++I)
    {
        const double T = I / (Steps - 1.);
        const V Center = Orbit(T), Way = (Orbit(T + .01) - Orbit(T - .01)).GetSafeNormal2D(), N = Way ^ Up;
        const double Half = (Orbit(T + .01) - Orbit(T - .01)).Size2D() * .49;
        const FRotator Turn = Way.Rotation();
        const Finish Tread = Blend(Soil, Dye, .22 + .31 * T);
        Stone.Block(Center, V(Half, Size * .123, Size * .034), Tread, Turn);
        // The tread is glass, and hangs a little over the step below.
        Gems.Block(Center + Up * (Size * .0355), V(Half + Size * .003, Size * .129, Size * .0035), Dye.Shade(1.2f), Turn);
        if (I % 4 == 0)
            for (int S : {-1, 1})
            {
                const V Post = Center + N * (S * Size * .113);
                Quartz(Gems, Post, Post + Up * (Size * .10), Size * .009, Dye.Shade(1.3f), I * 3 + S);
            }
    }
}
} // namespace Meadow::Terra

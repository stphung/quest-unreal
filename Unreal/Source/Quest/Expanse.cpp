#include "Expanse.h"
#include "Async/ParallelFor.h"
#include "Depths.h"
#include "QuestTerrainArt.h"

namespace Cinema
{
namespace
{
using Meadow::Terra::Blend;
constexpr double Tau = UE_DOUBLE_PI * 2.;
const V Up(0., 0., 1.);
} // namespace

void ExpanseSky(Mesh &Dome, Mesh &Far, double SunAt, double Wheel, int Seed)
{
    const double Sun = FMath::DegreesToRadians(SunAt);
    Dome.Patch(97, 37, [&](int I, int J) -> Mesh::PatchSample {
        const double A = I * Tau / 96., E = FMath::DegreesToRadians(-7. + 97. * FMath::Pow(J / 36., 1.4));
        const V N(cos(A) * cos(E), sin(A) * cos(E), sin(E));
        const double Near2 = FMath::Pow(.5 + .5 * cos(A - Sun), 2.), Low = exp(-FMath::Max(0., sin(E)) * 5.2), Mid = exp(-FMath::Max(0., sin(E)) * 1.9);
        Finish Dye = Blend(Finish(0x1a1033, 1., 0., .50), Finish(0x6b2f63, 1., 0., .52), Mid);
        Dye = Blend(Dye, Finish(0xc05a66, 1., 0., .58), Low * (.45 + .5 * Near2));
        Dye = Blend(Dye, Finish(0xf3a47e, 1., 0., .72), Low * Near2 * .85);
        return {N * 41000., -N, Dye};
    });
    // The sun of the Expanse, and the rings of light that wheel around it.
    const V Hub = V(cos(Sun) * cos(.42), sin(Sun) * cos(.42), sin(.42)) * 39500., Right = (Up ^ Hub).GetSafeNormal(), Rise = (Hub ^ Right).GetSafeNormal();
    const Finish Clear = Blend(Finish(0x6b2f63, 1., 0., .52), Finish(0xf3a47e, 1., 0., .62), .55);
    Dome.Patch(49, 12, [&](int I, int J) -> Mesh::PatchSample {
        const double A = I * Tau / 48., T = J / 11., R = 1250. * Wheel * T;
        return {Hub + Right * (R * cos(A)) + Rise * (R * sin(A)), -Hub.GetSafeNormal(), Blend(Finish(0xffe9c4, 1., 0., 1.9), Clear, FMath::SmoothStep(.62, 1., T))};
    });
    for (int K = 0; K < 15; ++K)
    {
        const double Size = Wheel * (2300. + 720. * K + 260. * sin(K * 2.3)), Lean = .20 + .05 * sin(K * 1.7), From = K * 2.1, Sweep = Tau * (.45 + .4 * FMath::Frac(K * .618));
        V Last;
        for (int I = 0; I <= 110; ++I)
        {
            const double U = I / 110., A = From + Sweep * U;
            const V Flat = Right * (Size * 1.9 * cos(A)) + Rise * (Size * .50 * sin(A));
            const V P = Hub * .995 + Flat * cos(Lean) + (Hub.GetSafeNormal() ^ Flat) * sin(Lean);
            if (I)
            {
                const V Side = ((P - Last) ^ Hub).GetSafeNormal();
                // A line of light that thins out at both ends.
                const double Fade = FMath::Pow(sin(UE_DOUBLE_PI * (U - .5 / 110.)), .7), W = (13. + 9. * FMath::Frac(K * .37)) * (.25 + .75 * Fade);
                Dome.Quad(Last - Side * W, Last + Side * W, P + Side * W, P - Side * W, Finish(0xffc4ae, 1., 0., float(.62 + .75 * Fade * (1. - K / 22.))), -Hub);
            }
            Last = P;
        }
    }
    FRandomStream Pick(Seed);
    for (int I = 0; I < 420; ++I)
    {
        const double A = Pick.FRand() * Tau, E = Pick.FRandRange(.16, 1.5);
        const V N(cos(A) * cos(E), sin(A) * cos(E), sin(E)), X = (Up ^ N).GetSafeNormal(), Y = N ^ X;
        const double S = Pick.FRandRange(16., 52.);
        Dome.Quad(N * 39800. - X * S, N * 39800. + Y * S, N * 39800. + X * S, N * 39800. - Y * S, Finish(0xffe6da, 1., 0., Pick.FRandRange(.7, 2.2)), -N);
    }
    // Table land and needles far away, one range behind the other. Each is a real
    // wall of rock with buttresses, ledges and a slope of rubble at its foot. The
    // low sun and miles of air are painted on, because no lamp reaches that far.
    const V Sunlight(cos(Sun) * cos(.34), sin(Sun) * cos(.34), sin(.34));
    auto Ridge = [](double X, double Y) {
        const double N = 1. - 2. * FMath::Abs(FMath::PerlinNoise2D(FVector2D(X, Y)));
        return N * FMath::Abs(N);
    };
    auto Range = [&](double Radius, double Rise, double Air, int N, int Key) {
        constexpr int Rows = 40, Loose = 12; // The last rows are the rubble.
        auto Crest = [&](double U) {
            double Tall = .15 + .10 * FMath::PerlinNoise1D(U * 1.7);
            for (int K = 0; K < 2; ++K)
            {
                // Steep sides and a nearly level top.
                const double S = FMath::PerlinNoise1D(U * (.62 + .5 * K) + K * 31.7), Cut = .08 + .10 * K;
                Tall += (.52 - .13 * K) * FMath::SmoothStep(Cut, Cut + .05, S) * (1. + .10 * FMath::PerlinNoise1D(U * 9.));
            }
            // Blocks have come off the rim, and towers stand before it.
            const double Tower = FMath::SmoothStep(.52, .60, double(FMath::PerlinNoise1D(U * 3.1 + 77.)));
            return Tall + .30 * Tower + .030 * FMath::PerlinNoise1D(U * 13.) + .016 * FMath::FloorToDouble(3. * FMath::PerlinNoise1D(U * 19.)) + .008 * FMath::PerlinNoise1D(U * 53.);
        };
        TArray<V> At;
        TArray<double> Hollow;
        At.SetNum(N * Rows);
        Hollow.SetNum(N * Rows);
        ParallelFor(N, [&](int I) {
            // The last column meets the first one.
            const double A = Tau * I / (N - 1.), Along = A * Radius, U = Along / 5200. + Key * 7.1;
            const double Close = FMath::SmoothStep(.97, 1., I / (N - 1.));
            const double Top = Rise * FMath::Lerp(Crest(U), Crest(Key * 7.1), Close), Foot = Top * (.30 + .12 * FMath::PerlinNoise1D(U * 2.3));
            const V Out(cos(A), sin(A), 0.);
            for (int J = 0; J < Rows; ++J)
            {
                const bool Rubbled = J >= Rows - Loose;
                const double T = Rubbled ? (J - (Rows - Loose - 1.)) / Loose : J / (Rows - Loose - 1.);
                const double Z = Rubbled ? FMath::Lerp(Foot, -160., T) : FMath::Lerp(Top, Foot, T), Q = Z + 300. * FMath::PerlinNoise2D(FVector2D(U * 1.3, Key));
                // What stands out toward the middle. Cracks run down, ledges run along.
                const double Column = Ridge(Along / 2600. + Key + .07 * FMath::PerlinNoise1D(Z / 1500.), Q / 5200.), Crack = Ridge(Along / 880. + .13 * FMath::PerlinNoise2D(FVector2D(Along / 2100., Z / 600.)), Q / 2100. + Key), Fine = Ridge(Along / 260., Q / 420.);
                const double Bed = FMath::Frac(Q / 430.), Ledge = FMath::FloorToDouble(Q / 430.) + FMath::SmoothStep(.80, 1., Bed);
                double Forward = 1050. * Column + 330. * Crack + 80. * Fine - 150. * Ledge;
                if (Rubbled)
                {
                    const double Fan = Ridge(Along / 1300. + Key * 3., .3) * .5 + .5;
                    Forward = FMath::Lerp(1050. * Column + 330. * Crack - 150. * Foot / 430., 300. * Fan, FMath::SmoothStep(0., .5, T)) + (Foot - Z) * (1.15 + .35 * Fan) + 40. * Fine;
                }
                At[J * N + I] = Out * (Radius - Forward * FMath::Min(1., Rise / 5000. + .15)) + Up * Z;
                Hollow[J * N + I] = FMath::Clamp(.60 + .30 * Column + .28 * Crack + .14 * Fine - .34 * FMath::SmoothStep(.5, .8, Bed) * !Rubbled, .18, 1.1);
            }
        });
        Far.Patch(N, Rows, [&](int I, int J) -> Mesh::PatchSample {
            const V &P = At[J * N + I];
            const int L = J * N + FMath::Max(I - 1, 0), R = J * N + FMath::Min(I + 1, N - 1), T = FMath::Max(J - 1, 0) * N + I, B = FMath::Min(J + 1, Rows - 1) * N + I;
            const V In = -P.GetSafeNormal2D();
            V Face = ((At[R] - At[L]) ^ (At[T] - At[B])).GetSafeNormal(1.e-9, In);
            if ((Face | In) < 0. && Face.Z < .5)
                Face = -Face;
            const double A = atan2(P.Y, P.X), Open = Hollow[J * N + I], Toward = FMath::Pow(.5 + .5 * cos(A - Sun), 2.);
            // Rock in the light of a low sun, of the violet sky and of the plain.
            const double Vein = FMath::PerlinNoise2D(FVector2D(P.Z / 210., A * 9.)) + .5 * FMath::PerlinNoise2D(FVector2D(P.Z / 70., A * 23.));
            const FLinearColor Rock = Blend(Finish(0x93505a, 1., 0., 0.), Finish(0x4f2a45, 1., 0., 0.), FMath::Clamp(.5 + .8 * Vein, 0., 1.)).Color;
            const FLinearColor Light = FLinearColor(1.75f, 1.12f, .74f) * float(FMath::Max(0., Face | Sunlight) * FMath::SmoothStep(.25, .8, Open)) +
                                       FLinearColor(.50f, .30f, .62f) * float((.55 + .45 * Face.Z) * Open) + FLinearColor(.34f, .16f, .17f) * float((.5 - .5 * Face.Z) * Open);
            // Air in front of it, thickest over the ground.
            const FLinearColor Haze = Blend(Blend(Finish(0x6b2f63), Finish(0xb4566a), .10 + .75 * Toward), Finish(0xf3a47e), .55 * Toward).Color * 1.12f;
            const double Thick = 1. - (1. - Air) * (1. - .66 * exp(-FMath::Max(0., P.Z) / (.17 * Rise)));
            Finish Dye(0xffffff, 1., 0., .50f);
            Dye.Color = FMath::Lerp(Rock * Light, Haze, float(Thick));
            return {P, In, Dye};
        });
    };
    Range(31500., 8400., .62, 1500, Seed);
    Range(26000., 6000., .40, 1800, Seed + 3);
    Range(21500., 4200., .16, 2100, Seed + 5);
}

void Crystals(Mesh &Gems, Mesh &Stones, V Foot, double Size, FRandomStream &Pick)
{
    auto Crystal = [&](V Foot, V Way, double Tall, double Wide2, Finish Dye) {
        V X, Y;
        const V Z = Way.GetSafeNormal();
        Z.FindBestAxisVectors(X, Y);
        const int Sides = 6;
        const double Key = Pick.FRand() * Tau;
        auto At = [&](int I, double T) {
            const double A = Key + (I + .25 * sin(I * 2.7 + Key)) * Tau / Sides, R = Wide2 * (T < .1 ? .82 : T < .9 ? 1. : 0.);
            return Foot + Z * (Tall * (T < .1 ? 0. : T < .9 ? .70 + .06 * sin(I * 1.9 + Key) : 1.)) + (X * cos(A) + Y * sin(A)) * R;
        };
        for (int I = 0; I < Sides; ++I)
        {
            const V Out = (At(I, 0.) + At(I + 1, 0.)) * .5 - Foot;
            const float Tone = .78f + .4f * Pick.FRand();
            Gems.Quad(At(I, 0.), At(I + 1, 0.), At(I + 1, .5), At(I, .5), Dye.Shade(Tone), Out);
            Gems.Tri(At(I, .5), At(I + 1, .5), At(I, 1.), Dye.Shade(Tone * 1.25f), Out + Z * Wide2);
        }
    };
    const Finish Rose(0xb0405a, .62, .0, .10), Deep(0x5c1f3e, .66, 0., .04);
    for (int I = 0; I < 9; ++I)
    {
        const double A = Pick.FRand() * Tau, Lean = Pick.FRandRange(.05, .75);
        Crystal(Foot + V(cos(A), sin(A), 0.) * (Size * 26. * Lean), V(cos(A) * Lean, sin(A) * Lean, 1.), Size * Pick.FRandRange(34., 118.) * (1.1 - .7 * Lean), Size * Pick.FRandRange(8., 19.), Blend(Rose, Deep, Pick.FRand()));
    }
    for (int I = 0; I < 5; ++I)
        Rubble(Stones, Foot + V(Pick.FRandRange(-60., 60.), Pick.FRandRange(-60., 60.), 6.) * Size, V(18., 21., 13.) * Size * Pick.FRandRange(.5, 1.2), Finish(0x3d2630, .94, 0., 0.), 1500 + I + int(Foot.X), 0., 10);
}
} // namespace Cinema

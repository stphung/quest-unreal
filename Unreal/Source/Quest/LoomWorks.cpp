#include "LoomWorks.h"
#include "Async/ParallelFor.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "QuestLandscape.h"
#include "QuestTerrainArt.h"

namespace Cinema
{
namespace
{
using Meadow::Terra::Blend;
const V X(1., 0., 0.), Y(0., 1., 0.), Z(0., 0., 1.);
constexpr double Circle = UE_DOUBLE_PI * 2.;
const Finish Slate(0x303552, .55, .21), Ink(0x11192f, .54, .23), Copper(0x985334, .51, .48),
    Brass(0xd7954d, .48, .46), Gold(0xf5c379, .4, .56), Jade(0x24626a, .52, .29);
constexpr int Across = 116, Down = 72;
// Frustum of the film camera, including roll. Only for non-shadowing
// filaments and dust. A segment can extend beyond either end of the view.
struct FilmView
{
    V Eye, Axis, Side, Up;
    double W, H;
    explicit FilmView(const Lens &Camera) : Eye(Camera.Eye)
    {
        FRotator Angle = (Camera.Target - Eye).Rotation();
        Angle.Roll = Camera.Roll;
        Axis = Angle.Vector();
        Side = Angle.RotateVector(Y);
        Up = Angle.RotateVector(Z);
        W = tan(FMath::DegreesToRadians(Camera.View * .5));
        H = W * 9. / 16.;
    }
    bool Sees(V Center, double Radius) const
    {
        const V D = Center - Eye;
        const double Depth = D | Axis;
        const double Margin = Radius * (1. + W);
        return Depth > -Radius && FMath::Abs(D | Side) <= W * Depth + Margin &&
               FMath::Abs(D | Up) <= H * Depth + Margin;
    }
};

V BobbinAt(int I)
{
    return V(226. - 395. * (I / 2), (I % 2 ? 1. : -1.) * (731. + 108. * (I / 2)), 173. + 49. * (I / 2));
}

// A round moulding with a real profile, even looking up the side of a wheel.
void Round(Mesh &M, V P, V A, V B, double Radius, double Width, Finish Dye)
{
    const V Axis = A ^ B;
    const int N = FMath::Clamp(int(10. * sqrt(Radius)), 24, 192);
    M.Patch(N + 1, 9, [&](int I, int J) -> Mesh::PatchSample {
        V Ray = A * cos(Circle * I / N) + B * sin(Circle * I / N);
        V Normal = Ray * cos(Circle * J / 8.) + Axis * sin(Circle * J / 8.);
        return {P + Ray * Radius + Normal * Width, Normal, Dye};
    });
}

void Diamond(Mesh &M, V P, double W, Finish Dye)
{
    M.Patch(5, 3, [&](int I, int J) -> Mesh::PatchSample {
        const double A = I * Circle / 4.;
        V N(0., cos(A), 1.55 * sin(A));
        return {P + (N * (J == 1 ? .81 : J == 0 ? 1. : .05) - X * (.31 * J)) * W,
                (N - X * (J + .4)).GetSafeNormal(), Dye};
    });
}
} // namespace

// The machine stands on a dark stone quay in an immense vault. Thin brass
// inlay continues the four circles from the Loom page under the hero's boots.
void LoomWorks::Hall()
{
    FRandomStream R(709);
    Masonry.Block({-398., 0., -51.}, {960., 1120., 38.}, Ink);
    for (int J = -8; J <= 8; ++J)
        for (int I = -10; I <= 3; ++I)
        {
            const V P(I * 132. + (J % 2) * 53., J * 132., -3.);
            Meadow::Terra::Paver(Masonry, P, 65.6, 65.6, Slate.Shade(R.FRandRange(.44f, .85f)));
        }
    for (int I = 1; I <= 4; ++I)
        Round(Masonry, V(0., 0., -3.), X, Y, I * 93., I == 4 ? 2.3 : 1., Brass);
    for (int I = 0; I < 72; ++I)
    {
        double U = I * Circle / 72.;
        V Radial(cos(U), sin(U), 0.);
        Masonry.Block(Radial * 352. - Z * 2.8, V(I % 3 ? 5. : 13., 1., .44), Gold, Radial.Rotation());
    }
    for (int S : {-1, 1})
    {
        for (double W : {406., 416., 442.})
            Masonry.Block({-450., S * W, -3.}, {908., 1.7, .68}, W == 416. ? Jade : Brass);
        for (int I = -4; I < 2; ++I)
        {
            const V Foot(I * 514., S * (1240. + 83. * sin(I)), -750.);
            Night.Stem(Foot, Foot + Z * 3100., 109., 63., Ink, 14);
            for (int J = 0; J < 7; ++J)
            {
                V Band = Foot + Z * (404. * J);
                Night.Stem(Band, Band + Z * 43., 126., 103., Copper, 18);
                Night.Stem(Band, Band + Z * 6., 128., 129., Finish(Hue, .52, .32, .4), 18);
            }
            for (int K = 1; K < 12; ++K)
            {
                const V A = Foot + X * (K * 40.);
                Night.Stem(A, A + Z * 2640., 1.7, 1.7, Finish(K % 4 ? 0x625472 : Hue, .8, 0., .14), 4);
            }
        }
    }
    if (!Count) return;
    const V High(63., -46., 692.);
    Night.Stem(High, V(472., -46., 710.), 1.65, 1.65, Finish(0xffdaa0, .64, .14, .54), 9);
    Night.Oval(High, V(13., 9., 13.), Brass, 16, true);
    // A river of stars. Inward-facing so that the sun can reach the floor.
    Night.Patch(161, 61, [&](int I, int J) -> Mesh::PatchSample {
        double A = Circle * I / 160., H = (J - 30.) * Circle / 120.;
        V D(cos(A) * cos(H), -sin(A) * cos(H), sin(H));
        double Vein = exp(-FMath::Square(3.8 * (D.Z - .22 * sin(3. * A) - .1 * cos(A * 6.))));
        Finish Dye = Blend(0x090d20, 0x365680, Vein * (.55 + .19 * cos(A * 19. + H * 13.)));
        Dye.Glow = .42;
        return {D * 11500., -D, Dye};
    });
    for (int I = 0; I < 4800; ++I)
    {
        const V D = R.VRand();
        const double W = R.FRandRange(.6f, 4.4f);
        V A, B;
        D.FindBestAxisVectors(A, B);
        Night.Glow(D * 10050., W * A, W * B, Finish(I % 3 ? 0x93cef8 : 0xffcd96, .7, 0., .95));
    }
}

void LoomWorks::Bearings()
{
    const V Hub(873., 0., 349.);
    for (int K = 0; K <= Count / 7; ++K)
    {
        const double R = 752. + K * 68.;
        V Center = Hub + X * (K * 63.);
        Round(Frame, Center, Y, Z, R, 24., Ink);
        Round(Frame, Center - X * 22., Y, Z, R, 5., Brass);
        for (int I = 0; I < 36; ++I)
        {
            double A = Circle * (I + .5 * K) / 36.;
            V D = Y * cos(A) + Z * sin(A);
            Frame.Stem(Center + D * (R - 51.), Center + D * (R + 41.), 7., 2., Gold);
            Diamond(Frame, Center + D * R - X * 25., 11., Finish(Hue, .6, .2, .73));
        }
    }
    for (int S : {-1, 1})
    {
        const V P(530., S * 648., -16.);
        Frame.Loft({{P, 159., 137.}, {P + Z * 96., 119., 93.}, {P + Z * 190., 84., 64.},
                    {P + Z * 560., 71., 59.}, {P + Z * 723., 125., 93.}, {P + Z * 925., 23., 27.}},
                   Jade, 22, false, .1);
        for (double H : {49., 93., 179., 515., 657., 725., 779., 898.})
        {
            const double R = H < 100. ? 154. : H < 600. ? 94. : H > 820. ? 55. : 131.;
            Frame.Stem(P + Z * H, P + Z * (H + 17.), R, R - 6., Copper, 32);
            Round(Frame, P + Z * H, X, Y, R, 5., Gold);
        }
        Frame.Stem(P + Z * 906., P + Z * 1077., 34., .5, Gold, 24);
        for (int K = -4; K <= 4; ++K)
        {
            V Ray(-cos(K * .33), sin(K * .33), 0.);
            Frame.Stem(P + Z * 93. + Ray * 133., P + Z * 191. + Ray * 86., 8., 4., Brass, 11);
            Frame.Stem(P + Z * 191. + Ray * 86., P + Z * 678. + Ray * 89., 5., 8., Brass, 11);
        }
        Diamond(Frame, P + V(-142., 0., 713.), 55., Gold);
        Diamond(Frame, P + V(-155., 0., 713.), 42., Finish(Hue, .3, .23, .9));
        Frame.HornCurve(P + V(36., 0., 510.), P + V(36., 95. * S, 908.), P + V(36., -396. * S, 991.), 61., Copper);
        Frame.Stem(P + V(-231., 0., 376.), P + V(145., 0., 376.), 43., 43., Brass, 32);
    }
    for (double H : {28., 689.})
    {
        V P(523., 0., H);
        Frame.Stem(P - Y * 751., P + Y * 751., 45., 45., Copper, 48);
        for (int I = -41; I <= 41; ++I)
        {
            V A = P + Y * (I * 14.);
            Frame.Stem(A - Y * 6.8, A + Y * 6.8, 46., 46., I % 4 ? Ink : Brass, 24);
            Frame.Oval(A - X * 47., V(4., 5., 5.), Gold, 9, true);
        }
    }
    // A row of twenty-eight sockets, set in the order of the pattern trail.
    Frame.Block({433., 0., 781.}, {31., 642., 43.}, Ink);
    for (int S : {-1, 1})
        Frame.Stem({399., -635., 781. + S * 42.}, {399., 635., 781. + S * 42.}, 5., 5., Brass, 12);
    for (int I = 0; I < 28; ++I)
    {
        V P(395., 41. * (I - 13.5), 781.);
        Diamond(Frame, P, 19., I < Count ? Gold : Slate);
        if (I >= Count) Diamond(Frame, P - X * 8., 13., Ink);
    }
    for (int I = 0; I < 6; ++I)
    {
        V P = BobbinAt(I);
        Frame.Stem(V(P.X, P.Y, -14.), P - Z * 34., 109., 45., Ink, 24);
        Frame.Stem(P - Z * 38., P + Z * 4., 42., 63., Brass, 24);
        Round(Frame, P - Z * 69., X, Y, 65., 6., Brass);
    }
    if (!Count) return;
    // Carved ends and a wrapped grip on the pull cord.
    Grip.Stem(-Z * 17., Z * 16., 3.1, 3.1, Copper, 24);
    for (int I = -6; I <= 6; ++I)
        Round(Grip, Z * (I * 2.), X, Y, 3.14, .68, I % 3 ? Ink : Brass);
    for (int S : {-1, 1})
    {
        Grip.Stem(Z * S * 13., Z * S * 16., 5., 6., Gold, 18);
        Grip.Oval(Z * S * 19., V(5., 5., 7.), Finish(Hue, .28, .15, 1.4), 20, true);
    }
}

// Lay out the design for the weaver once. Steps in the outline are individual
// stitches. The warp takes the colour with it as the cloth gathers.
void LoomWorks::Brocade()
{
    const Finish Body(Hue, .83, .05, .13), Light(0xf6be76, .63, .28, .24);
    TArray<Finish> Pattern;
    TArray<FVector2D> Knot;
    if (Count == 16)
        for (int K = 0; K < 256; ++K)
        {
            const double A = K * Circle / 256.;
            Knot.Emplace(.148 * (sin(A) + 2. * sin(2. * A)), .51 - .118 * (cos(A) - 2. * cos(2. * A)));
        }
    for (int J = 0; J <= Down; ++J)
        for (int I = 0; I <= Across; ++I)
        {
            const double U = double(I) / Across, H = double(J) / Down;
            const double A = atan2(H - .5, U), R = sqrt(U * U + FMath::Square(H - .5));
            const double Ray = cos((Count < 8 ? 16. : Count) * A);
            double Mark = 1. - Ease(R, .112, .123);
            const double Dune = .55 + .074 * sin(U * 9.4) + .046 * sin(18. * U);
            if (Count == 4 && H > Dune)
                Mark = .16 + .44 * FMath::Pow(.5 + .5 * cos((H - Dune) * 66.), 4.);
            else if (R > .16 && R < .34 && Ray > (R - .23) * 8.)
                Mark = .39 + .33 * cos(93. * R);
            if (FMath::Abs(R - .36) < .009 || FMath::Abs(R - .394) < .007)
                Mark = .88;
            if (Count == 8)
            {
                // Three nested arches point through the gate.
                const double Arch = FMath::Max(0., .53 - H) * 1.55;
                const double D = sqrt(Arch * Arch + U * U);
                Mark = .08 + .75 * FMath::Pow(.5 + .5 * cos(D * 26.1), 7.);
                if (D > .85) Mark *= .2;
            }
            if (Count == 16)
            {
                double Line = 1.;
                for (const auto &Stitch : Knot)
                    Line = FMath::Min(Line, (Stitch - FVector2D(U, H)).SizeSquared());
                Mark = .14 + .77 * (1. - Ease(Line, .00029, .0012));
                Mark += .08 * sin(U * 36. - H * 13.);
            }
            if (Count == 22)
            {
                const double Star = .052 + .34 * FMath::Pow(.5 + .5 * cos(4. * A), 8.);
                if (R < Star) Mark = .92;
                if (R > .4) Mark = (I * 123 + J * 71) % 87 == 0 ? 1. : .04;
            }
            if (Count == 28)
            {
                // The crossed stitches along the seam. The two sets
                // turn together as the brocade falls away.
                const double Stitch = FMath::Abs(sin(42. * H + U * 13.));
                const double Return = FMath::Abs(sin(42. * H - U * 13.));
                if (U < .13) Mark = FMath::Min(Stitch, Return) < .33 ? .91 : .09;
                if (U > .46) Mark = .1 + .48 * FMath::Pow(.5 + .5 * cos(52. * H + 3. * cos(U * 12.)), 4.);
            }
            const double Edge = FMath::Min3(H, 1. - H, 1. - U);
            if (Edge < .086)
                Mark = Edge < .02 || Edge > .073 || FMath::Abs(cos((I + J) * .63)) > .85 ? .89 : .11;
            const double Course = .88 + .073 * cos(3.14 * J) + .084 * sin(I * 2.71 + J * .18);
            Finish Dye = Blend(0x142446, Body, .032 + .033 * sin(32. * R + Ray) + .31 * Mark);
            Pattern.Add(Blend(Dye, Light, FMath::Square(Mark)).Shade(Course));
        }

    const Finish Strand(Hue, .72, .09, .51), Pale(0xffdaa0, .64, .14, .54);
    for (int S : {-1, 1})
    {
        // Store integer column and row in UV2 so the left and right
        // selvages are distinct even at the closed seam. UV3 names the
        // surface (0), selvage (1), hem (2), or pin along the warp (3..5).
        auto KnotAt = [&](int I, int J, int Kind, int Edge, V Offset, Finish Dye) -> Mesh::PatchSample {
            Stitches.Emplace(S * (I + 1), J);
            Binding.Emplace(Kind, Edge);
            return {V(482., S * (574. * I / Across), 672. - 588. * J / Down) + Offset, -X, Dye};
        };
        Cloth.Patch(Across + 1, Down + 1, [&](int Column, int J) {
            const int I = S > 0 ? Column : Across - Column;
            Finish Dye = Pattern[J * (Across + 1) + I];
            if (Count == 28 && S > 0)
                Dye = Blend(Dye, Finish(0x694fb6, .62, .21, .24), .41);
            return KnotAt(I, J, 0, 0, V::ZeroVector, Dye);
        });
        Cloth.Patch(2, Down + 1, [&](int Column, int J) {
            int Side = S > 0 ? Column : 1 - Column;
            return KnotAt(0, J, 1, Side, V(-3., S * Side * 4., 0.), Pale);
        });
        Cloth.Patch(Across + 1, 2, [&](int Column, int J) {
            const int I = S > 0 ? Column : Across - Column;
            return KnotAt(I, Down, 2, J, J ? -Z * 5. : -X * 5., Strand);
        });
        for (int I = 0; I < Across; I += 2)
            Cloth.Patch(2, 3, [&](int Column, int J) {
                int Side = Column * 2 - 1;
                return KnotAt(I, Down, 3 + J, Side, V(-2. * J, Side * (I % 8 ? 1.48 : 2.16), -23. * J),
                              I % 8 ? Strand.Shade(.55) : Pale);
            });
    }
}

void LoomWorks::Draft(int Patterns, uint32 Thread)
{
    Count = Patterns;
    Hue = Thread;
    ParallelFor(11, [&](int I) {
        if (I == 0) Hall();
        else if (I == 1) Bearings();
        else if (I == 2) { if (Count) Brocade(); }
        else if (I == 3) Meadow::Country::LoomWheel(Wheels, Hue);
        else if (I == 4) { if (Count) Meadow::Country::LoomShuttle(Boat, Hue); }
        else Resource[I - 5] = Meadow::Country::LoomSpindle(Yarn[I - 5], I - 5);
    });
    if (!Count)
    {
        // Bare metal. The other five spindles are still cold when Ember starts.
        auto Cold = [](V, FLinearColor &, float &Glow) { Glow = 0.f; };
        Frame.Retouch(0, Cold);
        Night.Retouch(0, Cold);
        Wheels.Retouch(0, Cold);
        for (auto &Spool : Yarn)
            Spool.Retouch(0, [](V, FLinearColor &Dye, float &Glow) {
                Glow = 0.f;
                Dye = FMath::Lerp(Dye, FLinearColor(Dye.GetLuminance(), Dye.GetLuminance(), Dye.GetLuminance()), .53f);
            });
        // Ember fills the frame when the hero comes close. Wind one
        // continuous strand around the spool, with a cross laid over it.
        for (int Course : {-1, 1})
            Yarn[0].Patch(64 * 37 + 1, 5, [Course](int I, int J) -> Mesh::PatchSample {
                const double T = I / (64. * 37.), A = 37. * Circle * T * Course, B = Course * J * Circle / 4.;
                V Out(cos(A), sin(A), 0.);
                V Normal = Out * cos(B) + Z * sin(B);
                const double Radius = 70. + 9. * sin(UE_DOUBLE_PI * T) + .82 * cos(97. * T) + Course;
                V P = Out * Radius + Z * (9. + 157. * T) + Normal * 1.81;
                Finish Dye(0xbf6235, .69, .12, 0.);
                return {P, Normal, Dye.Shade(.62 + .22 * sin(14. * T + 4. * Course) + .13 * sin(267. * T))};
            });
    }
    Masonry.Append(Frame);
    Frame = Mesh(false);
}

void LoomWorks::Raise(Set &Stage)
{
    using Paint = Set::EPaint;
    auto Put = [&](Mesh &M, bool Shadow = true, Paint Coat = Set::EPaint::Solid) {
        auto *Part = Stage.Put(M, Coat, Shadow, FTransform::Identity);
        Parts.Add(Part);
        return Part;
    };
    Put(Night, false);
    Put(Masonry);
    for (auto &Part : Wheel)
        Part = Put(Wheels);
    for (int I = 0; I < 6; ++I)
        Spindle[I] = Put(Yarn[I], false);
    Mesh Empty(false);
    if (Count)
    {
        Shuttle = Put(Boat);
        Handle = Put(Grip);
        auto *Panels = Put(Cloth, false);
        TArray<V> Rest;
        Rest.Append(Cloth.VerticesSince(0).GetData(), Cloth.FirstVertex());
        Panels->UpdateMeshSection(0, Rest, {}, {}, {}, Stitches, Binding, {}, {});
        Panels->SetBoundsScale(1.25f);
        auto *Surface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/M_Silk.M_Silk"));
        Fabric = UMaterialInstanceDynamic::Create(Surface, Panels);
        Panels->SetMaterial(0, Fabric);
        Fabric->SetScalarParameterValue(TEXT("Columns"), Across);
        Fabric->SetScalarParameterValue(TEXT("Rows"), Down);
        Fabric->SetScalarParameterValue(TEXT("Torn"), Count == 16 ? 1.f : 0.f);
    }
    Silk = Put(Empty, false);
    Air = Put(Empty, false, Paint::Glow);
    Bobbin = Stage.Lamp(V::ZeroVector, 615., Finish(Hue).Color, false);
    Cord = Stage.Lamp(V::ZeroVector, 268., Finish(Hue).Color, true);
    Cord->SetSourceRadius(6.);
}

void LoomWorks::Show(bool Visible)
{
    for (auto *Part : Parts)
        Part->SetVisibility(Visible);
    Bobbin->SetVisibility(Visible);
    Cord->SetVisibility(Visible);
}

// Time is in seconds from the first touch. Only Ember can pay out yet.
// The bearings engage in turn, then the slack is taken up across the
// width of the warp. No shuttle has been built and no cloth is woven.
void LoomWorks::Awaken(double T, V Touch, const Lens &Camera)
{
    const auto Spin = [](double U) {
        // Integrate a linear run up to speed. Neither wheel jumps at engagement.
        return U <= 0. ? 0. : U < 2. ? U * U * .25 : U - 1.;
    };
    const double Ember = Ease(T, 0., .49), All = Ease(T, 4., 10.);
    const double Catch = Swell(T, 0., .33, .58, 1.6);
    const double Fly = Spin(T - .36);
    for (int I = 0; I < 2; ++I)
    {
        const double Angle = Spin(T - 2.95 - 1.67 * I);
        Wheel[I]->SetWorldLocationAndRotation(District + V(341., (2 * I - 1) * 648., 360.),
            FQuat(X, (2 * I - 1) * .68 * Angle));
    }
    for (int I = 0; I < 6; ++I)
        Spindle[I]->SetWorldLocationAndRotation(District + BobbinAt(I), FQuat(Z, I ? 0. : -Fly * 1.77));

    Mesh M(false), Shine(false);
    const FilmView LensAt(Camera);
    const V Peak = BobbinAt(0) + V(-15., 0., 178.);
    const V First(340., -648., 360.), Second(340., 648., 360.);
    const V Crown(377., -617., 698.), Far(377., 617., 698.);
    const V Track[] = {Touch, Peak, First - X * 19., Crown, Far, Second - X * 19.};
    constexpr double Arrive[] = {0., 1.42, 2.95, 3.66, 4.2, 4.62};
    V Tip = Touch;
    const Finish Dusty(0x766859, .83, .15, 0.), Fire(0xff930f, .54, .17, 1.34);
    for (int K = 0; K < 5; ++K)
    {
        V From = Track[K], To = Track[K + 1], Last = From;
        const double Lit = Ease(T, Arrive[K], Arrive[K + 1]);
        auto At = [&](double U) {
            const double Slack = sin(U * UE_DOUBLE_PI);
            return FMath::Lerp(From, To, U) + Slack * V(-18. - 12. * sin(U * 5. + Fly * 3.),
                -11. * sin(U * 3. + 4. * Fly), -(1. - Lit) * (K == 3 ? 84. : 26.));
        };
        if (T >= Arrive[K]) Tip = At(Lit);
        for (int I = 1; I <= 22; ++I)
        {
            const double U = I / 22.;
            V Next = At(U);
            const double Hot = Ease(Lit, U - .044, U + .005);
            if (LensAt.Sees((Next + Last) * .5, .5 * (Next - Last).Size() + 5.))
            {
                const V Span = ((Next - Last) ^ (Camera.Eye - Next)).GetSafeNormal() * (K ? 2.4 : 1.6);
                M.Quad(Last - Span, Next - Span, Next + Span, Last + Span, Blend(Dusty, Fire, Hot), -X);
                if (Hot > 0.)
                    Shine.Glow((Last + Next) * .5, (Next - Last) * .93, Span * 8., Finish(Hue, 1., 0., .24 * Hot));
            }
            Last = Next;
        }
    }
    // Six banks of thread. From the first spool to the empty bearing,
    // the disturbance moves across the reed and down to the stone.
    const Finish Pale(0xffdf9e, .77, .1, .57);
    for (int I = -36; I <= 36; ++I)
    {
        const double Off = I * 15.68, Start = 4.6 + (I + 36.) * .066;
        const double Taut = Ease(T, Start, Start + 1.27);
        const double Age = FMath::Max(0., T - Start);
        const double Pluck = Taut * (14. * exp(-.61 * Age) + 2.8);
        const V Top(465., Off, 675.), Foot(465., Off, 39.);
        if (!LensAt.Sees((Top + Foot) * .5, 380.)) continue;
        const double PaleAt = .5 + .37 * FMath::Square(cos(.23 * I)) + .13 * sin(2.3 * Age + I);
        M.Patch(3, 22, [&](int Edge, int J) -> Mesh::PatchSample {
            const double U = J / 21., Bow = sin(U * UE_DOUBLE_PI);
            const double Ripple = sin(8. * Age + 8. * U);
            const double Slack = (1. - Taut) * (35. + 53. * FMath::Square(sin(I * .43)));
            const V Bend = Bow * V(-Slack + Pluck * Ripple, .32 * Slack * sin(3. * U + I * .31) +
                                   Pluck * cos(12. * U + Age * 8.), 0.);
            const double Side = Edge - 1.;
            const V Normal = (-X + Y * (1.42 * Side)).GetSafeNormal();
            V P = FMath::Lerp(Top, Foot, U) + Bend + Normal * (I % 6 ? 3.37 : 4.72);
            double Lit = Ease(Age, U * 1.8, U * 1.8 + .36);
            Finish Dye = Blend(Dusty, I % 6 ? Fire : Pale, Lit);
            const double Crest = exp(-FMath::Square((Age - U * 1.8 - .33) * 1.94));
            Dye.Glow *= PaleAt * (.27 + .32 * Crest) * (Edge == 1 ? 1. : .51);
            return {P, Normal, Dye.Shade(Edge == 1 ? 1. : .63)};
        });
    }
    // Follow the narrow grooves let into the faces of the two wheels.
    // The two fronts meet under the axle and leave it warm.
    for (int S : {-1, 1})
    {
        const V Pin(320., S * 648., 360.);
        double U = T - (S < 0 ? 2.95 : 4.62);
        if (U <= 0. || !LensAt.Sees(Pin, 210.)) continue;
        for (int D : {-1, 1})
            M.Patch(53, 2, [&](int I, int J) -> Mesh::PatchSample {
                const double A = D * UE_DOUBLE_PI * I / 52.;
                const double Passed = U - 1.54 * I / 52.;
                const double On = Ease(Passed, 0., .31);
                V P = Pin + V(0., sin(A), cos(A)) * (176. + J * 6.);
                return {P, -X, Finish(0xffad48, .41, .4, On * (.52 + .65 * exp(-FMath::Square(Passed - .27) * 8.)))};
            });
    }
    M.Apply(Silk, Silk->GetMaterial(0));
    const double Spark = Swell(T, 0., .17, 4.69, 5.42);
    Shine.Glow(Tip - X * 5., LensAt.Side * 37., LensAt.Up * 37., Finish(0xffbd55, .9, 0., Spark * .17));
    Shine.Glow(Tip - X * 5., LensAt.Side * 8., LensAt.Up * 8., Finish(0xffecb6, .9, 0., Spark * .94));
    Air->SetVisibility(Spark > 0.);
    if (Spark > 0.) Shine.Apply(Air, Air->GetMaterial(0));
    Cord->SetWorldLocation(District + Touch - X * 19.);
    Cord->SetIntensity(144. * Ember + 94. * Catch);
    Bobbin->SetWorldLocation(District + FMath::Lerp(Tip - X * 30., V(278., -51., 327.), All));
    Bobbin->SetIntensity(11740. * Spark * Ease(T, .67, 1.87) + 39100. * All);
}

void LoomWorks::Weave(const Motion &At, V Needle, const Lens &Camera)
{
    const FilmView Frustum(Camera);
    Fabric->SetScalarParameterValue(TEXT("Seconds"), At.Time);
    Fabric->SetScalarParameterValue(TEXT("Opened"), At.Open);
    Fabric->SetScalarParameterValue(TEXT("Woven"), At.Woven);
    Fabric->SetScalarParameterValue(TEXT("Crossings"), At.Crossings);
    Fabric->SetScalarParameterValue(TEXT("Snag"), Count == 16 ? Swell(At.Crossings, 3.3, 4.8, 4.93, 5.) : 0.);
    Mesh M(false);
    const double T = At.Time;
    const Finish Strand(Hue, .72, .09, .51), Pale(0xffdaa0, .64, .14, .54);
    const double Hem = 316. - 232. * At.Woven;
    // Completed sockets hold a little light, even before the shuttle moves.
    // At the end of the trail the charge passes through all twenty-eight.
    for (int I = 0; I < Count; ++I)
    {
        const double Front = Count == 28 ? 28. + (At.Woven - 1.) * 72. : Count + (At.Woven - 1.) * 13.;
        const double Lit = Ease(Front, I, I + 1.);
        const double Glint = Lit * (1. - Ease(Front, I + 1., I + 3.));
        const V P(380., 41. * (I - 13.5), 781.);
        const Finish Before = I == Count - 1 ? Ink : Finish(0xa16a49, .53, .33, .26);
        if (Frustum.Sees(P, 24.))
            Diamond(M, P, 13., Blend(Before, Finish(0xffdb83, .45, .21, 1.2 + Glint), Lit));
    }
    // Each bobbin pays out its own colour to a guide above the bearing.
    for (int I = 0; I < 6; ++I)
    {
        const double Sign = I % 2 ? 1. : -1.;
        const V Start = BobbinAt(I) + V(-39., Sign * 37., 152.);
        const V Fairlead(482., Sign * (669. + 24. * (I / 2)), 863.);
        V Last = Start;
        for (int K = 1; K <= 22; ++K)
        {
            const double U = K / 22., Moving = sin(UE_DOUBLE_PI * U);
            V Next = FMath::Lerp(Start, Fairlead, U) + Moving * V(-77., Sign * (78. + I * 7.),
                     -69. + 18. * sin(7. * U + T * 2.) + 42. * At.Tension);
            const double Blink = .46 + .43 * cos(14. * U - 5. * At.Crossings + I);
            if (Frustum.Sees((Last + Next) * .5, (Last - Next).Size() * .5 + 2.))
            {
                // Each length butts against its neighbour. Share the five
                // corners along the thread instead of capping every cut.
                V A, B;
                (Next - Last).GetSafeNormal().FindBestAxisVectors(A, B);
                M.Patch(6, 2, [&](int Corner, int End) -> Mesh::PatchSample {
                    const V N = A * cos(Corner * Circle / 5.) + B * sin(Corner * Circle / 5.);
                    return {(End ? Next : Last) + N * 1.56, N, Finish(Resource[I], .55, .24, Blink)};
                });
            }
            Last = Next;
        }
    }
    // The throw leaves a taut pick behind it.
    const int From = int(At.Crossings) % 2 ? 1 : -1;
    V Tip = Needle + V(-30., 0., 0.);
    V Edge(480., From * 571., Hem - 4.);
    M.Stem(Edge, Tip, 2., 2., Pale, 6);
    V Pull = At.Handle + Z * 18.;
    V High(63., -46., 692.);
    M.Stem(Pull, High, 1.65, 1.65, Strand, 9);

    M.Apply(Silk, Silk->GetMaterial(0));
}

void LoomWorks::Turn(const Motion &At, const Lens &Camera)
{
    double T = At.Time;
    const double W = At.Crossings * UE_DOUBLE_PI;
    constexpr double Throw = 364.;
    const V Needle(400., -Throw * cos(W), 273. - 232. * At.Woven + 7. * sin(W * 2.));
    for (int I = 0; I < 2; ++I)
        Wheel[I]->SetWorldLocationAndRotation(District + V(341., (2 * I - 1) * 648., 360.),
                                             FQuat(X, (2 * I - 1) * (.023 * T + W * .24)));
    for (int I = 0; I < 6; ++I)
        Spindle[I]->SetWorldLocationAndRotation(District + BobbinAt(I), FQuat(Z, (I % 2 ? -1. : 1.) * (W + T * .16)));
    Shuttle->SetWorldLocationAndRotation(District + Needle, FQuat(X, -.084 * sin(W)));
    Handle->SetWorldLocation(District + At.Handle);
    Bobbin->SetWorldLocation(District + Needle - X * 35.);
    Bobbin->SetIntensity(4600. + 7700. * sin(W) * sin(W));
    Cord->SetWorldLocation(District + At.Handle + Z * 20.);
    Cord->SetIntensity(520. + 1030. * At.Tension);
    Weave(At, Needle, Camera);
    const FilmView Frustum(Camera);
    Mesh M(false);
    const FRotator View = (Camera.Target - Camera.Eye).Rotation();
    const V Side = View.RotateVector(Y), Up = View.RotateVector(Z);
    FRandomStream R(83);
    for (int I = 0; I < 640; ++I)
    {
        V P = R.VRand() * R.FRandRange(71.f, 1240.f) + V(170., 0., 270.);
        P += V(26. * sin(T * .56 + I), 59. * cos(T * .32 + I), 41. * sin(T * .44 - I));
        if (!Frustum.Sees(P, 2.)) continue;
        double Size = .48 + .43 * sin(I + T * 1.9);
        M.Glow(P, Side * Size, Up * Size, Finish(I % 3 ? 0xffcd7b : Hue, 1., 0., 1.5));
    }
    M.Glow(At.Handle + Z * 19., Side * 24., Up * 34., Finish(Hue, 1., 0., .26));
    M.Glow(Needle - X * 47., Side * 163., Up * 61., Finish(Hue, 1., 0., .33));
    // Individual fibres catch on the eye, then fan out in its wake.
    const double Flight = Ease(At.Crossings, 0., .19) * (1. - Ease(At.Open, 0., .21));
    for (int I = 0; I < 187 && Flight > .001; ++I)
    {
        const double Age = R.FRand(), Previous = W - Age * 1.06;
        const V P = Needle + V(-43. - 22. * Age, Throw * (cos(W) - cos(Previous)),
                               Age * (R.FRandRange(-36.f, 67.f) + 21. * sin(T * 4. + I)));
        if (!Frustum.Sees(P, 17.)) continue;
        M.Glow(P, Side * (1. + 14. * FMath::Abs(sin(Previous))), Up * 1.6,
               Finish(I % 4 ? Hue : 0xffdda4, 1., 0., Flight * (1. - Age)));
    }
    M.Apply(Air, Air->GetMaterial(0));
}
} // namespace Cinema

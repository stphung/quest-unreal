#include "HavenKit.h"
#include "HavenMap.h"

namespace Hearth
{
Finish Tint(Finish Dye, double Key, double Reach)
{
    const double Warmth = Chance(Key + .37);
    Dye = Dye.Shade(1. + Vary(Key, Reach));
    // Neighbours lean toward warm clay or toward cool slate.
    Dye.Color.R *= FMath::Lerp(.9f, 1.1f, float(Warmth));
    Dye.Color.B *= FMath::Lerp(1.12f, .88f, float(Warmth));
    return Dye;
}

void Beam(Mesh &M, Course Path, int Steps, V Across, double A, double B, Finish Dye, double Key, bool Ends)
{
    const double C = .3 * FMath::Min(A, B);
    const double X[] = {A, A, A - C, -A + C, -A, -A, -A + C, A - C}, Y[] = {-B + C, B - C, B, B, B - C, -B + C, -B, -B};
    auto Frame = [&](double T, V &P, V &S, V &N, V &Along) {
        P = Path(T);
        Along = (Path(FMath::Min(1., T + .02)) - Path(FMath::Max(0., T - .02))).GetSafeNormal();
        N = (Along ^ Across).GetSafeNormal();
        S = (N ^ Along).GetSafeNormal();
    };
    const int32 First = M.FirstVertex();
    M.Patch(9, Steps + 1, [&](int I, int J) -> Mesh::PatchSample {
        const int K = I % 8;
        const double T = J / double(Steps);
        V P, S, N, Along;
        Frame(T, P, S, N, Along);
        const double Hewn = 1. + Vary(Key + J * 2.3, .05);
        const V Flat = K < 2 ? S : K < 4 ? N : K < 6 ? -S : -N;
        const V Next = K == 1 ? N : K == 3 ? -S : K == 5 ? -N : K == 7 ? S : K == 0 ? -N : K == 2 ? S : K == 4 ? N : -S;
        const V Out = (Flat + Next * .34).GetSafeNormal();
        const double Grain = .9 + .16 * Chance(Key + K * 3.7) + .1 * sin(T * 9. + Key + K);
        const double Sun = .16 * Out.Z + .05 * Out.Y;
        return {P + S * (X[K] * Hewn) + N * (Y[K] * Hewn), Out, Dye.Shade(Grain + Sun)};
    });
    // The discovery sequence keeps its original cuts. In the village the
    // two ends and shaft share a single grain direction.
    if (Dye.Kind == Grain::Wood && (!Ends || !M.FinishCuts))
        M.AlongTimber(First, Path(1.) - Path(0.));
    if (!Ends)
        return;
    const Finish EndGrain = M.FinishCuts && Dye.Metal > .5f ? Dye : Terra::Blend(Dye, Hue::Pale, .5);
    for (int End : {0, 1})
    {
        V P, S, N, Along;
        Frame(End, P, S, N, Along);
        const V Out = End ? Along : -Along;
        const double Hewn = 1. + Vary(Key + End * Steps * 2.3, .05);
        M.Patch(9, 3, [&](int I, int J) -> Mesh::PatchSample {
            const int K = End ? I % 8 : (8 - I) % 8;
            const double R = J == 0 ? 1. : J == 1 ? .58 : 0.;
            return {P + (S * X[K] + N * Y[K]) * (R * Hewn) + Out * (J ? .12 : 0.), Out, EndGrain.Shade(J == 0 ? .72 : J == 1 ? 1.1 : .66)};
        });
    }
    if (M.FinishCuts && Dye.Kind == Grain::Wood)
        M.AlongTimber(First, Path(1.) - Path(0.));
}
void Timber(Mesh &M, V From, V To, V Across, double A, double B, Finish Dye, double Key, double Bend)
{
    const V Dir = (To - From).GetSafeNormal();
    if (Dir.IsZero())
        return;
    const V Out = (Dir ^ Across).GetSafeNormal();
    Beam(M, [&](double T) { return FMath::Lerp(From, To, T) + Out * (Bend * sin(UE_DOUBLE_PI * T)); }, Bend == 0. ? 2 : 6, Across, A, B, Dye,
         Key + From.X * .31 + From.Y * .17 + To.Z * .23);
}
void Lathe(Mesh &M, V Foot, V Axis, std::initializer_list<Ring> Rings, int Sides, double Stripe)
{
    Axis = Axis.GetSafeNormal();
    V X, Spare;
    Axis.FindBestAxisVectors(X, Spare);
    const V Y = Axis ^ X;
    const TArray<Ring> List(Rings);
    auto Lean = [&](int I) {
        const double DR = List[I + 1].R - List[I].R, DH = List[I + 1].H - List[I].H;
        return FVector2D(DH, -DR).GetSafeNormal();
    };
    for (int S = 0; S + 1 < List.Num(); ++S)
    {
        const FVector2D Own = Lean(S);
        auto Sample = [&](int I, int J) -> Mesh::PatchSample {
            const Ring &At = List[S + J];
            FVector2D Slant = Own;
            const int Other = J ? S + 1 : S - 1;
            if (Other >= 0 && Other + 1 < List.Num())
            {
                const FVector2D Near = Lean(Other);
                if ((Near | Own) > .45)
                    Slant = (Near + Own).GetSafeNormal();
            }
            const double A = (I % Sides) * Turn / Sides;
            const V N = X * cos(A) + Y * sin(A);
            const V Face = (N * Slant.X + Axis * Slant.Y).GetSafeNormal();
            const double Tone = 1. + (Stripe > 0. ? Vary((I % Sides) * 3.3 + Foot.X, Stripe) : 0.) + .1 * Face.Z;
            return {Foot + N * At.R + Axis * At.H, Face, At.Dye.Shade(Tone)};
        };
        if (!M.FinishCuts || List[S].Dye.Kind == List[S + 1].Dye.Kind)
        {
            M.Patch(Sides + 1, 2, Sample);
            continue;
        }
        // Split a change of material around the whole circumference. Keep
        // the slope continuous, with separate dyes and glow on the two lips.
        for (int Half : {0, 1})
            M.Patch(Sides + 1, 2, [&](int I, int J) -> Mesh::PatchSample {
                auto Edge = Sample(I, Half);
                if (J != Half)
                {
                    const auto Other = Sample(I, 1 - Half);
                    Edge.Position = (Edge.Position + Other.Position) * .5;
                    Edge.Normal = (Edge.Normal + Other.Normal).GetSafeNormal();
                }
                return Edge;
            });
    }
}
void Pole(Mesh &M, V From, V To, double Foot, double Head, Finish Dye, int Sides)
{
    const int32 First = M.FirstVertex();
    const double Tall = (To - From).Size();
    const Finish Cut = M.FinishCuts && Dye.Metal > .5f ? Dye : Terra::Blend(Dye, Hue::Pale, .45);
    Lathe(M, From, To - From, {{Foot, 0., Dye.Shade(.72)}, {FMath::Lerp(Foot, Head, .5), Tall * .5, Dye}, {Head, Tall, Dye.Shade(1.1)}, {Head * .6, Tall + .15, Cut}, {0., Tall + .15, Cut.Shade(.8)}},
          Sides, .12);
    if (M.FinishCuts && Dye.Kind == Grain::Wood)
        M.AlongTimber(First, To - From);
}
void Line(Mesh &M, V From, V To, double Sag, double Thick, Finish Dye, int Steps)
{
    V Last = From;
    for (int I = 1; I <= Steps; ++I)
    {
        const double T = I / double(Steps);
        const V P = FMath::Lerp(From, To, T) - Z * (Sag * 4. * T * (1. - T));
        M.Stem(Last, P, Thick, Thick, Dye, 5);
        Last = P;
    }
}
void Chunk(Mesh &M, const Side &F, double A, double B, double C, Finish Dye, double Key, double Edge)
{
    const int32 First = M.FirstVertex();
    const V Axis[] = {F.Over * A, F.Rise * B, F.Out * C};
    const double Least = FMath::Min3(A, B, C);
    for (int I = 0; I < 3; ++I)
        for (int S : {-1, 1})
        {
            Side Face = F;
            Face.Out = Axis[I].GetSafeNormal() * S;
            Face.Rise = I == 1 ? F.Out : F.Rise;
            Face.Over = Face.Out ^ Face.Rise;
            const double Deep = Axis[I].Size(), Wide = I == 0 ? C : A, Tall = I == 1 ? C : B, Lip = Least * Edge;
            Face.O = F.O + Face.Out * (Deep - Lip);
            Block(M, Face, -Wide, Wide, -Tall, Tall, Lip, Dye.Shade(.94 + .12 * Face.Out.Z + Vary(Key + I * 3. + S, .05)), Key + I * 5. + S, .12);
        }
    // Close the box behind the soft faces.
    M.Block(F.O, V(0.), Dye);
    // Choose the longest dimension of the whole piece, including its end faces.
    if (M.FinishCuts && Dye.Kind == Grain::Wood)
        M.AlongTimber(First, Axis[A > B && A > C ? 0 : B > C ? 1 : 2]);
}
void Barrel(Mesh &M, V P, double S, double Key)
{
    const Finish Stave = Tint(Finish(Grain::Wood, 0xa06a3c), Key, .14), Hoop = Hue::Iron, Dark = Stave.Shade(.4);
    Lathe(M, P, Z, {{.76 * S, 0., Dark}, {.86 * S, .24 * S, Stave.Shade(.8)}, {.9 * S, .3 * S, Hoop}, {.95 * S, .46 * S, Hoop.Shade(1.3)}, {.93 * S, .48 * S, Stave},
                    {1. * S, .8 * S, Stave.Shade(1.1)}, {.94 * S, 1.12 * S, Stave}, {.97 * S, 1.14 * S, Hoop}, {.91 * S, 1.3 * S, Hoop.Shade(1.3)}, {.88 * S, 1.32 * S, Stave},
                    {.8 * S, 1.6 * S, Stave.Shade(1.25)}, {.7 * S, 1.6 * S, Stave.Shade(1.3)}, {.68 * S, 1.5 * S, Dark}, {0., 1.52 * S, Stave.Shade(.95)}},
          14, .2);
}
void Crate(Mesh &M, V P, double S, double Heading, double Key)
{
    const Side Base = Side(P + Z * S).Spin(Heading);
    M.Block(P + Z * S, V(S * .9), Hue::Grout, FRotator(0., -Heading, 0.));
    for (int I = 0; I < 4; ++I)
    {
        const Side F = Base.Spin(I * 90.).At(0., 0., S * .92);
        Boards(M, F, -S, S, -S, S, 4, false, S * .09, Hue::Pale.Shade(.86), Key + I * 7.);
        for (int E : {-1, 1})
            Block(M, F, E * S * .84 - S * .17, E * S * .84 + S * .17, -S, S, S * .2, Hue::Timber, Key + I + E, .2);
    }
    const Side Lid = Base.Lean(90.);
    Side Top = Base;
    Top.Out = Z;
    Top.Rise = Base.Out * -1.;
    Top.Over = Top.Out ^ Top.Rise;
    Top.O = P + Z * (S * 1.92);
    Boards(M, Top, -S, S, -S, S, 4, true, S * .1, Hue::Pale, Key + 31.);
}
void Sack(Mesh &M, V P, double S, Finish Dye)
{
    Dye = Dye.Woven(Grain::Canvas, 1.3f, .4f);
    Lathe(M, P, Z + East * Vary(P.X, .1), {{.7 * S, 0., Dye.Shade(.5)}, {1. * S, .3 * S, Dye.Shade(.86)}, {.92 * S, .8 * S, Dye}, {.55 * S, 1.2 * S, Dye.Shade(1.1)}, {.24 * S, 1.32 * S, Hue::Rope.Shade(.7)},
                                          {.42 * S, 1.62 * S, Dye.Shade(1.2)}, {.1 * S, 1.5 * S, Dye.Shade(.6)}},
          10, .1);
}
void Logs(Mesh &M, V P, V Along, double Long, int Wide, double Thick)
{
    Along = Along.GetSafeNormal();
    const V Over = (Z ^ Along).GetSafeNormal();
    for (int J = 0; J < Wide; ++J)
        for (int I = 0; I < Wide - J; ++I)
        {
            const double Key = I * 3.1 + J * 7.7 + P.X;
            const V At = P + Over * ((I - (Wide - J - 1) * .5) * Thick * 1.96) + Z * (Thick * (1. + J * 1.72)) + Along * Vary(Key, Thick * .5);
            const double R = Thick * (.86 + .16 * Chance(Key));
            const Finish Bark = Tint(Finish(Grain::Bark, 0x5f4430), Key, .18), Cut = Tint(Finish(Grain::Wood, 0xd2a566), Key, .1);
            for (int S : {-1, 1})
                Lathe(M, At, Along * S, {{R, 0., Bark}, {R, Long, Bark.Shade(1.1)}, {R * .86, Long + .1, Cut.Shade(.7)}, {R * .5, Long + .15, Cut}, {R * .45, Long + .15, Cut.Shade(.78)}, {0., Long + .2, Cut.Shade(1.1)}}, 8, .2);
        }
}
void Tuft(Mesh &M, V P, double Size, Finish Dye, double Key)
{
    for (int K = 0; K < 5; ++K)
    {
        const double A = Key * 5. + K * 2.4, H = Size * (.7 + .6 * Chance(Key + K));
        const V Out(cos(A), sin(A), 0.), Over = (Out ^ Z) * (H * .13);
        const V Knee = P + Out * (.24 * H) + Z * (.6 * H), Tip = P + Out * (.62 * H) + Z * (.92 * H);
        M.Tri(P - Over, P + Over, Knee, Dye.Shade(.62), Z);
        M.Tri(Knee - Over * .7, Knee + Over * .7, Tip, Dye.Shade(1.2), Z);
    }
}
void Bush(Mesh &M, V P, V Size, Finish Dye, Finish Bloom, int Flowers, double Key)
{
    const int32 First = M.FirstVertex();
    for (int I = 0; I < 3; ++I)
    {
        const double A = Key + I * 2.1;
        Terra::Canopy(M, P + V(cos(A) * Size.X * .4, sin(A) * Size.Y * .45, Size.Z * (.5 + .2 * I)), Size * (.75 - .1 * I), Tint(Dye, Key + I, .14), Vary(Key + I, .3));
    }
    for (int I = 0; I < Flowers; ++I)
    {
        const double A = Key + I * 2.4, E = .15 + 1.1 * Chance(Key + I * 1.3);
        const V N(cos(A) * cos(E), sin(A) * cos(E), sin(E));
        const V At = P + Z * (Size.Z * .6) + N * Size * 1.02;
        const double R = Size.GetMin() * .17;
        M.Oval(At, V(R), Tint(Bloom, Key + I, .14), 6, true);
        M.Oval(At + N * (R * .8), V(R * .42), Bloom.Kind == Grain::Leaf ? Finish(Grain::Leaf, 0xffd35a, -1, -1, .3) : Finish(0xffd35a, .8, 0., .3), 5, true);
    }
    M.Stir(First, Mesh::EStir::Leaves, [&](const V &Q) { return .05 * FMath::Max(0., Q.Z - P.Z); });
}
void Lantern(Mesh &M, V Hook, double S, Finish Glass)
{
    const V Foot = Hook - Z * (3.1 * S);
    const int32 First = M.FirstVertex();
    M.Stem(Hook, Hook - Z * (.7 * S), .12 * S, .12 * S, Hue::Iron, 5);
    Lathe(M, Foot, Z, {{.2 * S, -.3 * S, Hue::Iron}, {.72 * S, 0., Hue::Iron.Shade(1.2)}, {.72 * S, .2 * S, Hue::Iron}, {.56 * S, .22 * S, Glass.Shade(.7)}, {.66 * S, .9 * S, Glass.Shade(1.25)}, {.56 * S, 1.6 * S, Glass.Shade(.75)},
                      {.95 * S, 1.6 * S, Hue::Iron}, {.7 * S, 2. * S, Hue::Iron.Shade(1.5)}, {.12 * S, 2.45 * S, Hue::Iron}},
          6);
    for (int I = 0; I < 6; ++I)
    {
        const double A = I * Turn / 6.;
        const V N(cos(A), sin(A), 0.);
        M.Stem(Foot + N * (.72 * S) + Z * (.1 * S), Foot + N * (.76 * S) + Z * (1.7 * S), .09 * S, .09 * S, Hue::Iron, 4);
    }
    M.Stir(First, Mesh::EStir::Hanging, [&](const V &P) { return .11 * (Hook.Z - P.Z); });
}
void LampPost(Mesh &M, V Foot, V Arm, double Tall, Palette Colors)
{
    const V Head = Foot + Z * Tall;
    Timber(M, Foot, Head, Arm, 1.5, 1.5, Hue::Oak, 3.);
    Timber(M, Head - Z * 3. - Arm * 2., Head - Z * 3. + Arm * 9., Arm ^ Z, 1., 1., Hue::Oak, 5.);
    Timber(M, Head - Z * 10., Head - Z * 3.6 + Arm * 6., Arm ^ Z, .7, .7, Hue::Oak, 6.);
    M.Stem(Foot - Z, Foot + Z * 2.4, 3.2, 2.2, Hue::Stone, 7);
    Lantern(M, Head - Z * 4. + Arm * 7.4, 2.7, Colors.Surface(Finish(0xffb545, .7, 0., 1.35), Grain::Crystal));
}
void Shield(Mesh &M, const Side &F, double S, Finish Dye, Finish Sign)
{
    auto Edge = [&](double A, double R) {
        const double C = cos(A), N = sin(A);
        const double Tall = N > 0. ? .86 * FMath::Min(1., N * 1.7) : -1.25 * FMath::Pow(-N, 1.25);
        return F(-C * R * S * (N < 0. ? 1. - .22 * N * N : 1.), Tall * R * S, (1. - R * R) * S * .32);
    };
    constexpr double R[] = {1.05, 1.07, .9, .86, .5, 0.};
    constexpr double Lift[] = {-.12, .1, .12, .02, .02, .02};
    M.Patch(25, 6, [&](int I, int J) -> Mesh::PatchSample {
        const double A = (I % 24) * Turn / 24.;
        const V P = Edge(A, R[J]) + F.Out * (Lift[J] * S);
        const V Away = (P - F.O).GetSafeNormal();
        const bool Quarter = (cos(A) > 0.) == (sin(A) > 0.);
        const Finish Field = Quarter ? Dye : Terra::Blend(Dye, Hue::Cream, .55);
        return {P, (F.Out + Away * (J < 3 ? .7 : .25)).GetSafeNormal(), J < 3 ? Sign.Shade(J == 1 ? 1.2 : .8) : Field.Shade(.8 + .06 * J)};
    });
    Lathe(M, F(0., 0., .3 * S), F.Out, {{.26 * S, 0., Sign}, {.2 * S, .14 * S, Sign.Shade(1.2)}, {0., .2 * S, Sign.Shade(1.3)}}, 10);
}
void Sword(Mesh &M, V Hilt, V Point, V Flat, double S, Finish Blade)
{
    const V Down = (Point - Hilt).GetSafeNormal(), Over = (Down ^ Flat).GetSafeNormal(), Face = (Over ^ Down).GetSafeNormal();
    const double Long = (Point - Hilt).Size();
    for (int Up : {-1, 1})
        for (int E : {-1, 1})
        {
            // Two bevels and a groove on each side of the blade.
            const V N = Face * Up, Edge = Over * (E * S), Rib = N * (S * .3);
            const V A = Hilt, B = Hilt + Down * (Long * .82);
            M.Quad(A + Rib, B + Rib * .8, B + Edge * .86, A + Edge, Blade.Shade(E > 0 ? 1.18 : .8), N + Edge * .1);
            M.Tri(B + Rib * .8, Point, B + Edge * .86, Blade.Shade(E > 0 ? 1.3 : .9), N);
            M.Quad(A + Rib * 1.06 - Edge * .16, B + Rib * .86 - Edge * .12, B + Rib * .86 + Edge * .12, A + Rib * 1.06 + Edge * .16, Blade.Shade(.55), N);
        }
    Timber(M, Hilt - Over * (S * 2.7), Hilt + Over * (S * 2.7), Face, S * .5, S * .42, Hue::Gold, 1.);
    for (int E : {-1, 1})
        M.Oval(Hilt + Over * (E * S * 2.8), V(S * .62), Hue::Gold, 8, true);
    const V Grip = Hilt - Down * (S * 3.8);
    for (int I = 0; I < 5; ++I)
        M.Stem(Hilt - Down * (S * (.3 + I * .7)), Hilt - Down * (S * (.95 + I * .7)), S * .46, S * .38, Finish(Grain::Leather, I % 2 ? 0x7a2f2b : 0x5a2422, .9), 8);
    M.Oval(Grip, V(S * .75), Hue::Gold, 9, true);
}
void Spear(Mesh &M, V Foot, V Tip, double Thick)
{
    const V Along = (Tip - Foot).GetSafeNormal();
    M.Stem(Foot, Tip - Along * (Thick * 5.), Thick, Thick * .85, Hue::Timber, 7);
    Lathe(M, Tip - Along * (Thick * 7.), Along, {{Thick * 1.2, 0., Hue::Gold}, {Thick * 1.2, Thick, Hue::Gold}, {Thick * .9, Thick * 1.4, Hue::Steel.Shade(.7)}, {Thick * 2.2, Thick * 3., Hue::Steel}, {0., Thick * 8., Hue::Steel.Shade(1.3)}}, 6);
}
void Emblem(Mesh &M, const Side &F, double S, Crest Sign, Finish Dye)
{
    auto Fan = [&](std::initializer_list<FVector2D> Outline) {
        const TArray<FVector2D> P(Outline);
        for (int I = 0; I < P.Num(); ++I)
        {
            const FVector2D A = P[I], B = P[(I + 1) % P.Num()];
            M.Tri(F(0., 0., .3), F(A.X * S, A.Y * S, .12), F(B.X * S, B.Y * S, .12), Dye.Shade(1. + .12 * sin(I * 2.)), F.Out);
        }
    };
    if (Sign == Crest::Flame)
        Fan({{0, 1.15}, {.35, .45}, {.62, .6}, {.72, -.2}, {.35, -.85}, {-.35, -.85}, {-.72, -.2}, {-.5, .25}, {-.25, .1}});
    if (Sign == Crest::Sword)
    {
        Fan({{0, -1.2}, {.17, -.9}, {.17, .3}, {.62, .3}, {.62, .5}, {.15, .5}, {.15, 1.}, {-.15, 1.}, {-.15, .5}, {-.62, .5}, {-.62, .3}, {-.17, .3}, {-.17, -.9}});
    }
    if (Sign == Crest::Star)
        Fan({{0, 1}, {.22, .3}, {.95, .31}, {.36, -.12}, {.59, -.81}, {0, -.38}, {-.59, -.81}, {-.36, -.12}, {-.95, .31}, {-.22, .3}});
    if (Sign == Crest::Crown)
        Fan({{-.8, -.6}, {-.9, .55}, {-.42, .05}, {0, .8}, {.42, .05}, {.9, .55}, {.8, -.6}});
    if (Sign == Crest::Moon)
        for (int I = 0; I < 14; ++I)
        {
            // Two circles that meet in the horns.
            auto At = [&](int K, bool Inner) {
                const double T = K / 14., A = Inner ? FMath::Lerp(1.272, Turn - 1.272, T) : FMath::Lerp(.9007, Turn - .9007, T);
                return Inner ? F((.38 + .82 * cos(A)) * S, .82 * sin(A) * S, .3) : F(cos(A) * S, sin(A) * S, .3);
            };
            M.Quad(At(I, false), At(I + 1, false), At(I + 1, true), At(I, true), Dye.Shade(1.05 + .15 * sin(I * .45)), F.Out);
        }
}
void Rune(Mesh &M, const Side &F, double S, int Kind, Finish Dye)
{
    // Staves and twigs, cut as light into stone or steel.
    static const TArray<TArray<FVector2D>> All = {
        {{0, -1}, {0, 1}, {.6, .5}}, {{-.5, -1}, {-.5, 1}, {.5, .2}, {.5, -1}}, {{0, -1}, {0, 1}, {-.6, .4}, {0, 1}, {.6, .4}},
        {{-.5, 1}, {.4, .3}, {-.4, -.3}, {.5, -1}}, {{-.5, -1}, {-.5, 1}, {.5, -1}, {.5, 1}}, {{0, -1}, {0, 1}, {.6, .4}, {0, -.1}},
        {{-.5, 1}, {0, .3}, {.5, 1}, {0, .3}, {0, -1}}};
    const auto &Path = All[Kind % All.Num()];
    for (int I = 1; I < Path.Num(); ++I)
        M.Stem(F(Path[I - 1].X * S, Path[I - 1].Y * S, 0.), F(Path[I].X * S, Path[I].Y * S, 0.), S * .13, S * .13, Dye, 4);
}
void Drape(Mesh &M, const Side &F, double Wide, double Tall, Finish Dye, Crest Sign)
{
    Dye = Dye.Woven(Grain::Satin);
    auto Fold = [&](double U, double T) { return F(U * Wide * .5 * (1. - .06 * T), -T * Tall, .8 + 1.1 * sin(U * 4.2 + T * 2.) * T + .9 * T); };
    const Finish Trim = Hue::Gold;
    const int32 First = M.FirstVertex();
    if (M.FinishCuts)
    {
        // Cut the border and lining from a single pattern. Separate seam
        // vertices let the braid keep its own weave right around the fork.
        const Finish Binding = Trim.Woven(Grain::Braid);
        auto Panel = [&](int Left, int Right, int Top, int Bottom, Finish Fabric) {
            M.Patch(Right - Left + 1, Bottom - Top + 1, [&](int I, int J) -> Mesh::PatchSample {
                const double U = (Left + I) / 8. - 1., T = (Top + J) / 16.;
                // Keep the final rows below one another at the notch.
                const double Fork = .5 * (1. - FMath::Abs(U)) * FMath::Max(0., T - .6);
                const double Light = 1. + .22 * cos(U * 4.2 + T * 2.) - .16 * T;
                return {F(U * Wide * .5, -Tall * (T - Fork)), F.Out, Fabric.Shade(Light)};
            });
        };
        Panel(0, 1, 0, 15, Binding);
        Panel(1, 15, 0, 15, Dye);
        Panel(15, 16, 0, 15, Binding);
        Panel(0, 16, 15, 16, Binding);
        if (Sign != Crest::None)
            Emblem(M, F.At(0., -Tall * .43, 0.), Wide * .3, Sign, Binding);
        M.Reshape([&](V P) {
            const V Offset = P - F.O;
            return Fold(2. * (Offset | F.Over) / Wide, -(Offset | F.Rise) / Tall) + F.Out * (Offset | F.Out);
        }, First);
    }
    else
        M.Patch(9, 9, [&](int I, int J) -> Mesh::PatchSample {
            const double U = I / 4. - 1., T0 = J / 8.;
            // Swallowtail at the foot.
            const double T = T0 * (1. - .2 * (1. - FMath::Abs(U)) * (T0 > .8 ? (T0 - .8) * 5. : 0.));
            const V DU = Fold(U + .05, T) - Fold(U - .05, T), DT = Fold(U, T - .02) - Fold(U, T + .02);
            const bool Rim = I == 0 || I == 8 || J == 8;
            const double Light = 1. + .22 * cos(U * 4.2 + T * 2.) - .16 * T;
            return {Fold(U, T), (DT ^ DU).GetSafeNormal(), Rim ? Trim.Shade(Light) : Dye.Shade(Light)};
        });
    Timber(M, F(-Wide * .62, .4, .8), F(Wide * .62, .4, .8), F.Out, .8, .8, Hue::Oak, 2.);
    for (int S : {-1, 1})
        M.Oval(F(S * Wide * .66, .4, .8), V(1.15), Trim, 7, true);
    if (!M.FinishCuts && Sign != Crest::None)
        Emblem(M, F.At(0., -Tall * .43, 1.9), Wide * .3, Sign, Trim);
    M.Stir(First, Mesh::EStir::Drape, [&](const V &P) { return 2.6 * FMath::Max(0., (F.O - P) | F.Rise) / Tall; });
}
void Flag(Mesh &M, V Foot, double Tall, Finish Dye, double Size, bool Hemmed)
{
    Dye = Dye.Woven(Grain::WashedLinen);
    const V Tip = Foot + Z * Tall;
    const V Fly = -East, Face = Fly ^ Z;
    Pole(M, Foot, Tip, 1.3 * Size, .8 * Size, Hue::Oak, 7);
    Lathe(M, Tip, Z, {{.9 * Size, 0., Hue::Gold}, {1.9 * Size, 1.6 * Size, Hue::Gold.Shade(1.2)}, {.9 * Size, 3.2 * Size, Hue::Gold}, {0., 5.4 * Size, Hue::Gold.Shade(1.3)}}, 8);
    auto Wave = [&](double U, double T) {
        const double Bow = sin(6.4 * U + .8 * T);
        const double Half = 1. - .42 * U;
        return Tip + Fly * (24. * U * Size) + Face * (2.4 * Bow * U * Size) - Z * ((1.6 + 6. + (T - .5) * 12. * Half + 2.4 * U + 1.5 * Bow * U) * Size);
    };
    const int32 First = M.FirstVertex();
    for (int Hand : {-1, 1})
    {
        auto Strip = [&](double Top, double Bottom, int Rows, Finish Fabric) {
            const int Steps = Hemmed ? 24 : 14;
            M.Patch(Steps + 1, Rows + 1, [&](int I, int J) -> Mesh::PatchSample {
                const double T = FMath::Lerp(Top, Bottom, J / double(Rows));
                const int Along = Hand > 0 ? Steps - I : I;
                const double S = Along / double(Steps);
                // The old notch reversed the last cells at mid-height. Taper
                // the whole panel there, keeping the weave and binding aligned.
                const double Taper = Hemmed ? 1. : FMath::Max(0., Along - 11.) / 3.;
                const double U = S * (1. - .26 * sin(UE_DOUBLE_PI * T) * Taper);
                const V N = ((Wave(U, T + .05) - Wave(U, T - .05)) ^ (Wave(U + .05, T) - Wave(U - .05, T))).GetSafeNormal() * Hand;
                const double Light = 1. + .08 * cos(6.4 * U + .8 * T);
                const Finish Paint = !Hemmed && (J == 0 || J == Rows) ? Hue::Gold : Fabric;
                return {Wave(U, T) + N * .12, N, Paint.Shade(Light)};
            });
        };
        if (Hemmed)
        {
            // Duplicate both seams so no triangle mixes the two material IDs.
            const Finish Braid = Hue::Gold.Woven(Grain::Braid);
            Strip(0., .08, 1, Braid);
            Strip(.08, .92, 8, Dye.Shade(1.25f));
            Strip(.92, 1., 1, Braid);
        }
        else
            Strip(0., 1., 6, Dye.Shade(1.25f));
    }
    M.Stir(First, Mesh::EStir::Flag, [&](const V &P) { return .42 * FMath::Max(0., (P - Tip) | Fly); });
}
void Finial(Mesh &M, V P, double S, Finish Dye)
{
    Lathe(M, P, Z, {{1.1 * S, -.6 * S, Dye.Shade(.7)}, {1.3 * S, .3 * S, Dye}, {.55 * S, .9 * S, Dye.Shade(.7)}, {.55 * S, 1.4 * S, Dye}, {1.15 * S, 2.3 * S, Dye.Shade(1.15)}, {.7 * S, 3.4 * S, Dye}, {.2 * S, 4.8 * S, Dye.Shade(1.1)}, {0., 6.4 * S, Dye.Shade(1.3)}},
          9);
}

void Window(Mesh &M, const Side &F, Pane How, double Key, Palette Colors)
{
    // The same dyes dress flags. Shutter battens and the painted window
    // frame must take the same finish as the boards beneath them.
    How.Shutter = Colors.Surface(How.Shutter, Grain::Wood);
    if (How.Trim.Kind == Grain::Linen)
        How.Trim = Colors.Surface(How.Trim, How.Stone ? Grain::Stone : Grain::Wood);
    const double A = How.Wide * .5, B = How.Tall;
    auto Head = [&](double U) { return How.Arch ? B - A * .9 + A * .9 * FMath::Sqrt(FMath::Max(0., 1. - FMath::Square(U / A))) : B; };
    // A dark reveal, then lamplight behind lead. It is brightest near the lamp.
    Block(M, F, -A - .5, A + .5, -.4, How.Arch ? B - A * .4 : B + .4, .4, Hue::Oak.Shade(.35), Key);
    const Finish Bright(0xffd98a, .7, 0., 1.35), Warm(0xff9f2e, .7, 0., 1.1), Dim(0xb9521a, .7, 0., .75);
    const Finish Jewels[] = {Finish(0x3fa6e0, .6, 0., 1.1), Finish(0xe04a52, .6, 0., 1.05), Finish(0x48c08a, .6, 0., 1.), Finish(0xa463e0, .6, 0., 1.1)};
    for (int J = 0; J < How.Up; ++J)
        for (int I = 0; I < How.Across; ++I)
        {
            const double West = -A + How.Wide * I / How.Across + .32, Right = -A + How.Wide * (I + 1) / How.Across - .32;
            const double Low = B * J / How.Up + .32, High = B * (J + 1) / How.Up - .32;
            auto Lamp = [&](double U, double W) {
                const double D = FMath::Sqrt(FMath::Square(U / (A * 1.25)) + FMath::Square((W - B * .42) / (B * .62)));
                Finish Light = D < .5 ? Terra::Blend(Bright, Warm, D * 2.) : Terra::Blend(Warm, Dim, (D - .5) * 1.7);
                if (How.Stained)
                    Light = Terra::Blend(Light, Jewels[(I * 2 + J * 3 + int(Chance(Key + I + J * 5.) * 2.)) % 4], .72);
                return Colors.Surface(Light, Grain::Crystal).Shade(1. + Vary(Key + I * 3.1 + J * 7.3, .13));
            };
            M.Patch(3, 3, [&](int C, int R) -> Mesh::PatchSample {
                const double U = FMath::Lerp(Right, West, C * .5), W = FMath::Min(FMath::Lerp(Low, High, R * .5), Head(U) - .3);
                return {F(U, FMath::Max(W, Low * .999), .62 + Vary(Key + I + J, .1)), F.Out, Lamp(U, W)};
            });
        }
    if (How.Stone)
    {
        // Dressed stones down both sides and around the head.
        const double Foot = How.Arch ? B - A * .9 : B;
        const int Rows = FMath::Max(2, FMath::RoundToInt(Foot / 4.4));
        for (int S : {-1, 1})
            for (int J = 0; J < Rows; ++J)
            {
                const double Out = J % 2 ? 3. : 2.1;
                Block(M, F, S > 0 ? A : -A - Out, S > 0 ? A + Out : -A, Foot * J / Rows + .15, Foot * (J + 1) / Rows - .15, 2.2, Tint(How.Trim, Key + J * 2. + S, .14), Key + J + S * 9.);
            }
        if (How.Arch)
        {
            const Bow Arc{F.At(0., Foot), A};
            for (int I = 0; I < 7; ++I)
            {
                const double Long = UE_DOUBLE_PI * A / 7., U = (I - 3.5) * Long;
                Block(M, Arc, U + .12, U + Long - .12, 0., I == 3 ? 4. : 2.8, I == 3 ? 2.9 : 2.3, Tint(How.Trim, Key + I * 2.9, .14), Key + I * 1.9);
            }
        }
        else
            Block(M, F, -A - 3.2, A + 3.2, B, B + 3.4, 2.6, How.Trim.Shade(1.05), Key + 3.);
    }
    else
    {
        const double Thick = 1.15;
        if (How.Arch)
        {
            const double Foot = B - A * .9;
            for (int S : {-1, 1})
                Timber(M, F(S * (A + .7), -.6, 1.2), F(S * (A + .7), Foot, 1.2), F.Over, Thick, 1.5, How.Trim, Key);
            Beam(M, [&](double T) { const double C = UE_DOUBLE_PI * (T - .5); return F(sin(C) * (A + .7), Foot + cos(C) * (A * .9 + .7), 1.2); }, 9, F.Out, 1.5, Thick, How.Trim, Key);
        }
        else
        {
            for (int S : {-1, 1})
                Timber(M, F(S * (A + .7), -.6, 1.2), F(S * (A + .7), B + .6, 1.2), F.Over, Thick, 1.5, How.Trim, Key);
            Timber(M, F(-A - 2.4, B + 1., 1.4), F(A + 2.4, B + 1., 1.4), F.Rise, 1.35, 1.9, How.Trim.Shade(1.1), Key + 1.);
        }
    }
    for (int I = 1; I < How.Across; ++I)
    {
        const double U = -A + How.Wide * I / How.Across;
        Timber(M, F(U, 0., 1.), F(U, Head(U), 1.), F.Over, .42, .6, How.Stone ? Hue::Iron : How.Trim, Key + I);
    }
    for (int J = 1; J < How.Up; ++J)
    {
        const double W = B * J / How.Up, Wide = How.Arch && W > B - A * .9 ? A * FMath::Sqrt(FMath::Max(0., 1. - FMath::Square((W - B + A * .9) / (A * .9)))) : A;
        Timber(M, F(-Wide, W, .95), F(Wide, W, .95), F.Rise, .38, .55, How.Stone ? Hue::Iron : How.Trim, Key + J);
    }
    Block(M, F, -A - 2.8, A + 2.8, -2.6, -.3, 3.4, How.Stone ? How.Trim : How.Trim.Shade(1.15), Key + 11.);
    if (How.Shutters)
        for (int S : {-1, 1})
        {
            const Side Leaf = F.At(S * (A + 1.7), 0., 1.6).Spin(S * -14.);
            const double West = S > 0 ? .2 : -A - .6, Right = S > 0 ? A + .6 : -.2;
            Boards(M, Leaf, West, Right, .2, B - .2, 3, true, .9, How.Shutter, Key + S * 5.);
            for (double W : {.2, .8})
                Block(M, Leaf, West + .3, Right - .3, B * W - .9, B * W + .9, 1.6, How.Shutter.Shade(.72), Key + W + S);
        }
    if (How.Flowers)
    {
        Boards(M, F.At(0., -5.6, 3.2), -A - 1.6, A + 1.6, 0., 3.4, 2, false, .7, How.Trim.Shade(1.2), Key + 21.);
        for (int I = 0; I < 5; ++I)
        {
            const V P = F(FMath::Lerp(-A, A, I / 4.), -1.9 + Vary(Key + I, .4), 2.7);
            Terra::Canopy(M, P, V(1.9, 1.9, 1.8), Tint(Colors.Surface(Hue::Leafage, Grain::Leaf), Key + I, .2));
            const Finish Petal(I % 3 == 0 ? 0xf2b5d4 : I % 3 == 1 ? 0xf05a5a : 0xffe08a, .85, 0., .12);
            for (int K = 0; K < 3; ++K)
                M.Oval(P + F.Out * (1.1 + .4 * K) + Z * (1.2 - .5 * K) + F.Over * Vary(Key + I * 3. + K, 1.6), V(.75), Colors.Surface(Petal, Grain::Leaf), 5, true);
        }
    }
}
void Rose(Mesh &M, const Side &F, double R, Finish Trim, double Key, Palette Colors)
{
    const Finish Bright(0xffdc92, .7, 0., 1.35), Warm(0xff9c2c, .7, 0., 1.05);
    M.Patch(25, 3, [&](int I, int J) -> Mesh::PatchSample {
        const double A = -(I % 24) * Turn / 24., T = J == 0 ? 1. : J == 1 ? .5 : 0.;
        return {F(cos(A) * R * T, sin(A) * R * T, .6), F.Out, Colors.Surface(Terra::Blend(Bright, Warm, T), Grain::Crystal).Shade(1. - .3 * T)};
    });
    const Bow Arc{F, R};
    for (int I = 0; I < 12; ++I)
        Block(M, Arc, I * Turn * R / 12. + .1, (I + 1) * Turn * R / 12. - .1, 0., R * .32, 2.2, Tint(Trim, Key + I, .12), Key + I);
    for (int I = 0; I < 3; ++I)
    {
        const Side S = F.Roll(I * 60.);
        Timber(M, S(-R, 0., 1.), S(R, 0., 1.), S.Rise, R * .06, .6, Hue::Oak, Key + I);
    }
    M.Oval(F(0., 0., 1.2), V(R * .16), Hue::Gold, 8, true);
}
void Door(Mesh &M, const Side &F, double Wide, double Tall, Finish Wood, Finish Stone, Finish Trim, double Key, bool Double)
{
    if (M.FinishCuts && Wood.Kind != Grain::Wood)
        Wood = Wood.As(Grain::Wood);
    const double A = Wide * .5, Foot = Tall - A;
    Skin(M, F, -A - 1., A + 1., 0., Foot, 1, 1, [](V, double, double) { return Hue::Grout; }, .15);
    const int Total = Double ? 8 : 5;
    for (int I = 0; I < Total; ++I)
    {
        const double West = -A + Wide * I / Total, Right = -A + Wide * (I + 1) / Total, U = (West + Right) * .5;
        const double Head = Foot + FMath::Sqrt(FMath::Max(0., A * A - U * U));
        const double Seam = Double && (I == 3 || I == 4) ? .3 : .12;
        Block(M, F, West + (I == 4 ? Seam : .12), Right - (I == 3 ? Seam : .12), .2, Head + .5, 1.2 + .3 * Chance(Key + I), Tint(Wood, Key + I * 1.7, .2), Key + I, .1);
    }
    for (int S : {-1, 1})
        for (double W : {.24, .72})
        {
            const double End = Double ? S * .9 : S * A * -.35;
            Block(M, F, FMath::Min(S * A * .98, End), FMath::Max(S * A * .98, End), Foot * W * 1.15 - .8, Foot * W * 1.15 + .8, 2., Hue::Iron, Key + W + S, .3);
            for (int K = 0; K < 3; ++K)
                M.Oval(F(S * A * (.86 - .26 * K), Foot * W * 1.15, 2.1), V(.5), Hue::Iron.Shade(1.7), 5, true);
            if (!Double && S > 0)
                break;
        }
    for (int S : Double ? std::initializer_list<int>{-1, 1} : std::initializer_list<int>{1})
        for (int I = 0; I < 8; ++I)
        {
            const double B0 = I * Turn / 8., B1 = (I + 1) * Turn / 8., U = Double ? S * 2. : A * .55, W = Foot * .56;
            M.Stem(F(U + cos(B0) * 1.3, W + sin(B0) * 1.3, 2.3), F(U + cos(B1) * 1.3, W + sin(B1) * 1.3, 2.3), .32, .32, Trim, 5);
        }
    const int Rows = FMath::Max(2, FMath::RoundToInt(Foot / 4.6));
    for (int S : {-1, 1})
        for (int J = 0; J < Rows; ++J)
        {
            const double Out = J % 2 ? 4.4 : 3.2;
            Block(M, F, S > 0 ? A : -A - Out, S > 0 ? A + Out : -A, Foot * J / Rows + .15, Foot * (J + 1) / Rows - .15, 3.2, Tint(Stone, Key + J * 2. + S, .16), Key + J + S * 9.);
        }
    if (Wood.Kind == Grain::Wood)
    {
        // A raised bronze bead inside the arch, with feet let into the jambs.
        const V Centre = F(0., Foot, 3.4);
        Beam(M, [&](double T) {
            const double A0 = T * UE_DOUBLE_PI;
            return Centre + (F.Over * cos(A0) + F.Rise * sin(A0)) * (A + .58);
        }, 24, F.Out, .48, .49, Trim, Key, false);
        for (int S : {-1, 1})
        {
            const double U = S * (A + .58);
            Pole(M, F(U, .45, 3.4), F(U, Foot, 3.4), .6, .49, Trim, 10);
            for (double Y : {1., Foot - .85})
                Block(M, F, U - 1.35, U + 1.35, Y - .78, Y + .78, 4., Stone.Shade(1.22), Key + Y);
        }
    }
    const Bow Arc{F.At(0., Foot), A};
    const int Wedges = FMath::Max(7, 2 * FMath::RoundToInt(Wide * .32) + 1);
    for (int I = 0; I < Wedges; ++I)
    {
        const double Long = UE_DOUBLE_PI * A / Wedges, U = (I - Wedges * .5) * Long;
        const bool Keystone = I == Wedges / 2;
        Block(M, Arc, U + .12, U + Long - .12, 0., Keystone ? 5.6 : 4., Keystone ? 4.4 : 3.3, Tint(Stone, Key + I * 2.9, .16), Key + I * 1.9);
    }
}
void Stairs(Mesh &M, const Side &F, double Wide, int Steps, double Rise, double Tread, Finish Stone, double Key)
{
    for (int J = 0; J < Steps; ++J)
    {
        const double Top = Rise * (Steps - J), Far = Tread * (J + 1);
        const int Total = FMath::Max(2, FMath::RoundToInt(Wide / 8.));
        for (int I = 0; I < Total; ++I)
        {
            const double Mark = Key + J * 5. + I * 1.3, U = -Wide * .5 + Wide * (I + .5) / Total;
            Chunk(M, F.At(U, Top * .5, Far * .5), Wide * .5 / Total - .12, Top * .5, Far * .5 + Vary(Mark, .4), Tint(Stone, Mark, .16), Mark, .2);
        }
    }
}
void Chimney(Mesh &M, V Foot, double Half, double Low, double High, Finish Stone, double Key, bool Lit, Palette Colors)
{
    for (int I = 0; I < 4; ++I)
    {
        const Side F(Foot, Side(Foot).Spin(I * 90.).Out);
        // It narrows on its way up.
        auto Face = [&](double U, double W, double D = 0.) {
            const double S = FMath::Lerp(1.16, .92, (W - Low) / (High - Low));
            return F(U * S, W, Half * S + D);
        };
        Masonry(M, Face, -Half, Half, Low, High, 5., 7.4, 1.1, Stone, Key + I * 13.);
        Block(M, Face, -Half - 1.6, Half + 1.6, High - .5, High + 3.2, 1.8, Stone.Shade(1.12), Key + I);
    }
    M.Block(Foot + Z * (High + 1.6), {Half + .6, Half + .6, 1.8}, Stone.Shade(.8));
    M.Block(Foot + Z * (High + 3.5), {Half * .66, Half * .66, .3}, Lit ? Colors.Surface(Finish(0xff8a2c, .8, 0., .9), Grain::Rock) : Hue::Grout);
    for (int S : {-1, 1})
        Lathe(M, Foot + V(0., S * Half * .42, High + 3.), Z, {{Half * .34, 0., Hue::Copper.Shade(.6)}, {Half * .3, 4.2, Hue::Copper}, {Half * .4, 4.4, Hue::Copper.Shade(1.2)}, {Half * .4, 5.4, Hue::Copper}, {Half * .24, 5.4, Hue::Grout}, {0., 4.6, Hue::Grout}}, 9);
}

V House::Ridge(double Along) const
{
    return Far.Line(-Along * Far.Half, 1.);
}
House Build(Mesh &M, const Side &F, const Cottage &How)
{
    const double D = How.Deep, W = How.Wide, H = How.Wall, Key = How.Key;
    House Home{F.At(0., 0., D), F.Spin(90.).At(0., 0., W), F.Spin(-90.).At(0., 0., W), F.Spin(180.).At(0., 0., D), How.Rise, {}, {}};
    const double Slant = How.Rise / W;
    const double Drop = How.Eave * Slant * .72;
    auto Roof = [&](int Hand) { return Slope{F.At(0., H - Drop), D + How.Porch, W + How.Eave, How.Rise + Drop, How.Sag, How.Flare, Hand}; };
    Home.Far = Roof(1);
    Home.Near = Roof(-1);
    // The top of the gable wall follows the underside of the roof.
    auto Under = [&](double U) {
        const double Want = 1. - FMath::Abs(U) / (W + How.Eave);
        return (Home.Far.Line(-D, Want) - F.O | F.Rise) - .8;
    };
    const Side *Walls[] = {&Home.Face, &Home.Back, &Home.Right, &Home.Left};
    for (int I = 0; I < 4; ++I)
    {
        const Side &Wall = *Walls[I];
        const bool Ends = I < 2;
        const double Half = Ends ? W : D;
        const Gaps &Holes = I == 0 ? How.Front : I > 1 ? How.Sides : Gaps();
        if (How.Stone)
            Masonry(M, Wall, -Half, Half, 0., H, 6.2, 9.4, 1.5, How.Rock, Key + I * 31., Holes);
        else
        {
            Masonry(M, Wall.At(0., 0., .9), -Half - .9, Half + .9, 0., How.Plinth, 5.5, 9., 1.6, How.Rock, Key + I * 31., Holes);
            Skin(M, Wall, -Half, Half, How.Plinth - 1., H, 10, 6, [&](V P, double U, double T) {
                const double Low = FMath::SmoothStep(How.Plinth, How.Plinth + 6., T), Top = 1. - .42 * FMath::SmoothStep(H - 9., H, T);
                const double Corner = 1. - .2 * FMath::SmoothStep(Half - 6., Half, FMath::Abs(U));
                return Terra::Blend(How.Wash, Hue::Soil, .1 + .1 * Mottle(P)).Shade((.74 + .26 * Low) * Top * Corner * (1. + .09 * Mottle(P * 1.7)));
            });
        }
        if (Ends)
        {
            // Plaster above the tie beam, up to the ridge.
            M.Patch(17, 5, [&](int C, int R) -> Mesh::PatchSample {
                const double U = W * (1. - C / 8.), T = FMath::Lerp(H - .5, FMath::Max(H - .4, Under(U)), R / 4.);
                const V P = Wall(U, T);
                const double Shade = 1. - .45 * FMath::SmoothStep(.45, 1., R / 4.);
                return {P, Wall.Out, (How.Stone ? Terra::Blend(How.Wash, How.Rock, .35) : How.Wash).Shade(Shade * (1. + .08 * Mottle(P * 1.7)))};
            });
        }
    }
    const Finish Oak = How.Frame;
    const double Post = 2.5;
    if (!How.Stone)
        for (int X : {-1, 1})
            for (int Y : {-1, 1})
                Timber(M, F(Y * W, How.Plinth - .5, X * D), F(Y * W, H, X * D), F.Over, Post, Post, Oak, Key + X + Y * 3.);
    else
        // Large stones bind the corners.
        for (int X : {-1, 1})
            for (int Y : {-1, 1})
                for (int J = 0; J < int(H / 6.2); ++J)
                    Chunk(M, F.At(Y * (W - .3 + (J % 2 ? 0. : .5)), 6.2 * J + 3.1, X * (D - .3 + (J % 2 ? .5 : 0.))), J % 2 ? 3. : 4.4, 2.9, J % 2 ? 4.4 : 3., Tint(How.Rock.Shade(1.1), Key + J * 3. + X + Y * 2., .16), Key + J, .24);
    for (const Side *Wall : {&Home.Face, &Home.Back})
    {
        Timber(M, (*Wall)(-W - 3.4, H, .9), (*Wall)(W + 3.4, H, .9), Z, 2.3, 2.1, Oak, Key + 9.);
        if (!How.Stone)
            Timber(M, (*Wall)(-W, How.Plinth + .6, 1.1), (*Wall)(W, How.Plinth + .6, 1.1), Z, 1.5, 1.7, Oak, Key + 8.);
        if (!How.Braces)
            continue;
        const double Peak = Under(0.);
        Timber(M, (*Wall)(0., H, .8), (*Wall)(0., Peak, .8), F.Over, 1.7, 1.5, Oak, Key + 4.);
        for (int S : {-1, 1})
        {
            Timber(M, (*Wall)(S * W * .62, H, .7), (*Wall)(S * W * .1, H + (Peak - H) * .62, .7), F.Out, 1.4, 1.4, Oak, Key + S, S * 2.4);
            Timber(M, (*Wall)(S * W * .5, H + 1., .7), (*Wall)(S * W * .5, Under(W * .5), .7), F.Over, 1.2, 1.3, Oak, Key + S * 2.);
        }
    }
    if (!How.Stone)
        for (const Side *Wall : {&Home.Right, &Home.Left})
        {
            Timber(M, (*Wall)(-D, How.Plinth + .6, 1.1), (*Wall)(D, How.Plinth + .6, 1.1), Z, 1.5, 1.7, Oak, Key + 5.);
            const int Bays = FMath::Max(2, FMath::RoundToInt(D / 9.));
            for (int I = 1; I < Bays; ++I)
            {
                const double U = -D + 2. * D * I / Bays;
                Timber(M, (*Wall)(U, How.Plinth, .7), (*Wall)(U, H, .7), Wall->Over, 1.4, 1.3, Oak, Key + I * 3.);
            }
            for (int S : {-1, 1})
                Timber(M, (*Wall)(S * (D - 1.), How.Plinth + (H - How.Plinth) * .36, .6), (*Wall)(S * (D - 2. * D / Bays), H - 1., .6), Wall->Out, 1.3, 1.1, Oak, Key + S * 6., S * 1.8);
        }
    // The roof: a dark deck, rafters under the eaves, then the tiles.
    for (int Hand : {-1, 1})
    {
        const Slope &Deck = Hand > 0 ? Home.Far : Home.Near;
        const double Half = Deck.Half, Run = FMath::Sqrt(FMath::Square(Deck.Span) + FMath::Square(Deck.Tall));
        Skin(M, Deck, -Half, Half, 0., 1., 14, 14, [&](V, double, double) { return How.Roof.Shade(.22); }, -.8);
        const int Rafters = FMath::Max(3, FMath::RoundToInt(Half / 6.));
        for (int I = 0; I <= Rafters; ++I)
        {
            const double U = FMath::Lerp(-Half + 3., Half - 3., I / double(Rafters));
            Timber(M, Deck(U, .015, -2.6), Deck(U, .2, -2.9), F.Out, 1., 1.2, Oak.Shade(1.1), Key + I * 2.);
        }
        Tiling Lay;
        Lay.Rows = FMath::Max(4, FMath::RoundToInt(Run / (How.Thatch ? 9.5 : 6.3)));
        if (How.Thatch)
        {
            Lay.Thick = 2.8;
            Lay.Scallop = .5;
            Lay.Loose = .5;
        }
        Tiles(M, Deck, [&](double) { return TPair<double, double>(-Half, Half); }, [&](double) { return How.Thatch ? 3.1 : 6.6; }, Lay, How.Roof, Key + Hand * 41.);
        if (How.Roof.Kind == Grain::Stone || How.Roof.Kind == Grain::Bark)
        {
            // Shadow line along the eaves and a row of pegged rafter tails.
            Timber(M, Deck(-Half, .01, -1.5), Deck(Half, .01, -1.5), Z, 1.1, .8, Oak, Key);
            for (int I = 0; I <= Rafters; ++I)
            {
                const double U = FMath::Lerp(-Half + 3., Half - 3., I / double(Rafters));
                const V Seat = Deck(U, .015, -2.6);
                M.Stem(Seat, Seat + F.Over * (1.48 * Hand), .71, .53, Hue::Copper, 9, true);
            }
            for (int E : {-1, 1})
            {
                const V Out = -F.Out * (Hand * E);
                auto Edge = [&](double T) { return Deck(E * (Half + 2.), T, -.1); };
                Beam(M, Edge, 16, Out, .35, .42, Hue::Pale, Key + E, false);
                for (double T : {.09, .48, .88})
                {
                    const V At = Edge(T);
                    Block(M, Side(At, Out), -1.24, 1.24, -1.48, 1.48, .52, Hue::Iron, Key + T);
                    M.Stem(At + Out * .49, At + Out * .95, .73, .48, Hue::Copper, 10, true);
                }
            }
        }
        // Boards along the edges of the roof, crossed at the top.
        for (int E : {-1, 1})
        {
            const bool Gilded = How.Trim.Metal > .3;
            Beam(M, [&](double T) { return Deck(E * (Half + .8), T * 1.03 - .03, -.1); }, 11, F.Out, 1.1, 2.1, Gilded ? Oak.Shade(1.25) : How.Trim, Key + E);
            if (!Gilded)
                continue;
            // A thin gilded edge, with a scroll where it ends.
            Beam(M, [&](double T) { return Deck(E * (Half + .9), T * 1.03 - .03, 2.2); }, 11, F.Out, 1.5, .55, How.Trim, Key + E, false);
            V Last = Deck(E * (Half + .9), -.03, 2.2);
            const V Away = F.Over * Hand;
            for (int I = 1; I <= 9; ++I)
            {
                const double A = 2.2 - I * .72, R = 2.7 - I * .24;
                const V Next = Deck(E * (Half + .9), -.03, 2.2) + Away * (1.6 + R * cos(A)) + Z * (R * sin(A) + .9);
                M.Stem(Last, Next, .85, .8, How.Trim, 6);
                Last = Next;
            }
        }
        Beam(M, [&](double T) { return Deck(FMath::Lerp(-Half, Half, T), .01, -1.8); }, 12, Z, 1.4, .8, Oak, Key + 7.);
    }
    const int Caps = FMath::Max(4, FMath::RoundToInt((D + How.Porch) / 4.4));
    for (int I = 0; I < Caps; ++I)
    {
        const double A = -1. + 2. * I / Caps, B = -1. + 2. * (I + 1.) / Caps;
        const V P = Home.Ridge(A) + Z * .9, Q = Home.Ridge(B) + Z * 1.3;
        Timber(M, P - (Q - P) * .06, Q, F.Over, How.Thatch ? 3.6 : 3., 1.9, Tint(How.Trim.Metal > .3 && (I % 3 == 0 || I == Caps - 1) ? How.Trim : How.Roof.Shade(.8), Key + I, .14), Key + I);
    }
    for (double E : {-1., 1.})
        for (double T : {.5, .9})
            for (int S : {-1, 1})
            {
                const Slope &Deck = S > 0 ? Home.Far : Home.Near;
                const V P = Deck(E * S * -(D - 2.), T, -3.4), Q = Deck(E * S * -(D + How.Porch + 1.4), T, -3.4);
                Timber(M, P, Q, Z, 1.4, 1.4, Oak, Key + T);
            }
    return Home;
}

Drum Raise(Mesh &M, const Side &F, const Turret &How)
{
    Drum Wall{F, How.Foot, How.Head, How.Wall, How.Bulge};
    const double Girth = Turn * Wall.Mean(), Stonework = How.Wall * How.Masonry, Key = How.Key;
    Masonry(M, Wall, 0., Girth, 0., Stonework, 6., 8.6, 1.3, How.Rock, Key, How.Openings);
    if (How.Masonry < .98)
    {
        Skin(M, Wall, 0., Girth, Stonework - .5, How.Wall, 28, 6, [&](V P, double, double W) {
            return How.Wash.Shade((1. - .42 * FMath::SmoothStep(How.Wall - 10., How.Wall, W)) * (1. + .09 * Mottle(P * 1.7)));
        });
        const int Posts = FMath::Max(6, FMath::RoundToInt(Girth / 13.));
        for (int I = 0; I < Posts; ++I)
        {
            const double U = Girth * (I + .5) / Posts;
            Beam(M, [&](double T) { return Wall(U, FMath::Lerp(Stonework, How.Wall, T), .5); }, 4, Wall.At(U, Stonework).Over, 1.4, 1.3, How.Frame, Key + I);
        }
        for (double W : {Stonework, How.Wall - 1.6})
            Beam(M, [&](double T) { return Wall(Girth * T, W, .8); }, 28, Z, 1.6, 1.5, How.Frame, Key + W, false);
    }
    else
        // A course of dressed stone carries the roof.
        for (int I = 0; I < 18; ++I)
            Block(M, Wall, Girth * I / 18. + .15, Girth * (I + 1.) / 18. - .15, How.Wall - 5., How.Wall, 2.6, Tint(How.Rock.Shade(1.14), Key + I * 1.3, .12), Key + I);
    const Cone Cap{F.At(0., How.Wall - 1.), How.Head + How.Eave, How.Rise, How.Flare, How.Bend};
    M.Patch(29, 9, [&](int I, int J) -> Mesh::PatchSample {
        const double A = (I % 28) * Turn / 28., T = J / 8.;
        return {Cap.Line(-A, T) - (F.Out * cos(A) - F.Over * sin(A)) * .4, F.Out * cos(A) - F.Over * sin(A), How.Roof.Shade(.22)};
    });
    // The soffit, seen from below.
    M.Patch(29, 2, [&](int I, int J) -> Mesh::PatchSample {
        const double A = (I % 28) * Turn / 28.;
        const V N = F.Out * cos(A) + F.Over * sin(A);
        return {Cap.F.O + N * (J ? How.Head - 1. : How.Head + How.Eave) - Z * .2, -Z, How.Frame.Shade(J ? .4 : .7)};
    });
    for (int I = 0; I < 14; ++I)
    {
        const double A = I * Turn / 14.;
        const V N = F.Out * cos(A) + F.Over * sin(A);
        Timber(M, Cap.F.O + N * (How.Head - 1.) - Z * 1.3, Cap.F.O + N * (How.Head + How.Eave - .8) - Z * 1.3, Z, 1., .9, How.Frame, Key + I);
    }
    Tiling Lay;
    Lay.Rows = How.Rows;
    Lay.Thick = 1.3;
    Tiles(M, Cap, [](double) { return TPair<double, double>(0., Turn); }, [&](double T) { return 5.8 / FMath::Max(3.4, Cap.Reach(T)); }, Lay, How.Roof, Key + 3.);
    const V Tip = Cap.Line(0., 1.) - F.Out * .6;
    Lathe(M, Tip - Z * 4., Z + How.Bend * .02, {{3.1, 0., How.Trim.Shade(.7)}, {2.9, 1.2, How.Trim.Shade(1.2)}, {1.5, 4.4, How.Trim}, {1., 5.5, How.Trim}}, 10);
    Finial(M, Tip + Z * 2., 1.25, How.Trim);
    return Wall;
}
void Pavilion(Mesh &M, V P, double Radius, double Wall, double Rise, Finish Dye, Finish Other, int Bays, double Open, Palette Colors)
{
    const V Top = P + Z * Wall;
    const int Sides = Bays * 4;
    // Canvas sags between the poles and is pinched where they hold it.
    auto Ridge = [&](double A) { return FMath::Abs(cos(A * Bays * .5)); };
    auto Canvas = [&](double A, double T) {
        const double R = Radius * (1. - T - .12 * sin(UE_DOUBLE_PI * T)) * (1. - .085 * (1. - Ridge(A)) * (1. - T)) + 1.4 * T;
        return Top + V(-cos(A), sin(A), 0.) * R + Z * (Rise * T - 2.4 * (1. - Ridge(A)) * (1. - T) * (.3 + T));
    };
    // Neighbouring dyes belong to one continuous bolt of canvas.
    auto Stripe = [&](int Cell) { return (Cell % 2 ? Dye : Other).Woven(Grain::Canvas); };
    const int Width = Colors.Village ? 7 : 3, Rows = Colors.Village ? 14 : 8;
    for (int Bay = 0; Bay < Bays * 2; ++Bay)
        M.Patch(Width + 1, Rows + 1, [&](int I, int J) -> Mesh::PatchSample {
            const double A = Turn * (Bay + 1. - I / double(Width)) / (Bays * 2.), T = J / double(Rows);
            const V N = ((Canvas(A, T + .02) - Canvas(A, T - .02)) ^ (Canvas(A + .02, T) - Canvas(A - .02, T))).GetSafeNormal();
            return {Canvas(A, T), N, Stripe(Bay).Shade(.82 + .34 * T + .14 * Ridge(A) + .05 * Mottle(Canvas(A, T)))};
        });
    if (Colors.Village)
        for (int I = 0; I < Bays * 2; ++I)
        {
            const double A = Turn * I / (Bays * 2.);
            const V N(-cos(A), sin(A), 0.);
            Beam(M, [&](double T) { return Canvas(A, .03 + T * .9) + N * .14; }, 12, N ^ Z,
                 .27, .19, Hue::Pale.Woven(Grain::Braid), I, false);
        }
    for (int I = 0; I < Bays; ++I)
    {
        // Poles stand on the bay lines; stays run out to pegs.
        const double A = Turn * I / Bays;
        const V N(-cos(A), sin(A), 0.);
        const V Foot = P + N * (Radius * .93), Head = Canvas(A, 0.) - N * (Radius * .05);
        Pole(M, Foot, Head, 1.5, 1.2, Hue::Timber, 7);
        Finial(M, Canvas(A, 0.) + Z * .6, .7, Hue::Gold);
        if (cos(A) < .8)
        {
            const V Peg = P + N * (Radius * 1.27) - Z * 1.;
            Line(M, Canvas(A, .02), Peg, .8, .3, Hue::Rope, 5);
            M.Stem(Peg + Z * 2.6 + N * .8, Peg - Z, .7, .3, Hue::Oak, 5);
        }
    }
    // The skirt hangs in tongues with gold hems.
    for (int I = 0; I < Sides; ++I)
    {
        const double A0 = Turn * I / Sides, A1 = Turn * (I + 1.) / Sides;
        M.Patch(6, 4, [&](int C, int R) -> Mesh::PatchSample {
            const double U = 1. - C / 5., A = FMath::Lerp(A0, A1, U), T = R / 3.;
            const V N(-cos(A), sin(A), 0.);
            const double Hang = (1. - T) * (3.6 + 3.8 * sin(UE_DOUBLE_PI * U));
            return {Canvas(A, 0.) + N * (.5 + .8 * (1. - T)) - Z * Hang, (N + Z * .15).GetSafeNormal(), R == 0 ? Colors.Surface(Hue::Gold, Grain::Canvas) : Stripe(I / 2 + 1).Shade(.75 + .3 * T)};
        });
    }
    // Side curtains, drawn back on both sides of the entrance.
    const int Folds = Colors.Village ? 96 : 60;
    for (int I = 0; I < Folds; ++I)
    {
        const double A0 = -UE_DOUBLE_PI + Turn * I / Folds, A1 = A0 + Turn / Folds;
        if (FMath::Abs((A0 + A1) * .5) < Open)
            continue;
        M.Patch(3, 5, [&](int C, int R) -> Mesh::PatchSample {
            const double A = FMath::Lerp(A1, A0, C * .5), T = R / 4., Near = FMath::SmoothStep(.35, .0, FMath::Abs(A) - Open);
            const double Tie = Near * (.5 - .5 * cos(T * Turn));
            const V N(-cos(A), sin(A), 0.);
            const double Pleat = cos(A * 34.);
            const double Swing = Tie * .3 * FMath::Sign(A);
            const V Q(-cos(A + Swing), sin(A + Swing), 0.);
            const int Cell = FMath::FloorToInt((A + Turn) * Bays / UE_DOUBLE_PI);
            return {P + Q * (Radius * .9 + .9 * Pleat) + Z * (T * (Wall + .4)), (N + V(sin(A), cos(A), 0.) * (.5 * sin(A * 34.))).GetSafeNormal(),
                    Stripe(Cell).Shade((.6 + .4 * T) * (1. - .35 * FMath::SmoothStep(.78, 1., T)) * (1. + .2 * Pleat))};
        });
    }
    M.Patch(25, 2, [&](int I, int J) -> Mesh::PatchSample {
        const double A = -(I % 24) * Turn / 24.;
        return {P + V(-cos(A), -sin(A), 0.) * (J ? 0. : Radius * .92) + Z * .5, Z, Hue::Soil.Shade(J ? .5 : .9)};
    });
    Lathe(M, Top + Z * (Rise - 3.), Z, {{3., 0., Hue::Gold.Shade(.7)}, {2.6, 2., Hue::Gold.Shade(1.2)}, {1.6, 5., Hue::Gold}}, 10);
}

VentCue::VentCue(const Vent &From, const FTransform &Place, double Time, double Strength)
    : Kind(From.Kind), Mouth(Place.TransformPosition(From.At)), Size(From.Size * Place.GetScale3D().X),
      Key(From.At.X * .37 + From.At.Y * .71), Clock(Time), Much(Strength)
{
}

double VentCue::Beat() const
{
    const double Rate = Kind == EKind::Steam ? 2.2 : Kind == EKind::Smoke ? 1.5 : Kind == EKind::Forge ? 13. : 7.;
    return Clock * Rate + Key;
}

void VentCue::Illuminate(Mesh &Light, V Wide, V Tall) const
{
    if (Much < .01)
        return;
    const double S = Size;
    if (!Emits())
    {
        const bool Wick = Kind == EKind::Wick;
        const auto Fuel = Wick ? Mesh::Fuel::Wick : Kind == EKind::Logs ? Mesh::Fuel::Wood : Mesh::Fuel::Torch;
        // Keep the foot planted as the map tilts and a room comes into view.
        Light.Burn(Mouth, Wide * (S * (Wick ? .74 : 1.28)), (Z + Tall * .22) * (S * 2.02), Fuel, Key, Much);
    }
    else if (Kind == EKind::Forge || Kind == EKind::Fire)
    {
        const double Pulse = 1. + .09 * sin(Clock * 11. + Key) + .06 * sin(Clock * 17.3 + Key * 2.);
        Light.Glow(Mouth + Z * (S * .5), Wide * (S * 2.7), Tall * (S * 2.7),
                   Finish(Kind == EKind::Forge ? 0xffa548 : 0xff8a32, 1., 0., .34 * Pulse * Much));
    }
}

void Exhale(Mesh &Smoke, Mesh &Light, const Vent &From, const FTransform &Place, double Clock, V Wide, V Tall, double Much)
{
    using EKind = Vent::EKind;
    const VentCue Cue(From, Place, Clock, Much);
    if (!Cue.Emits())
        return Cue.Illuminate(Light, Wide, Tall);
    if (Much < .01)
        return;
    const V Mouth = Cue.Mouth;
    const double S = Cue.Size, Key = Cue.Key;
    // Each breath is told by its number, so that it keeps its shape from one
    // picture to the next.
    auto Breaths = [&](double Rate, double Life, auto Draw) {
        const double Now = Clock * Rate + Key;
        for (int I = FMath::FloorToInt(Now); I > Now - Life * Rate; --I)
            Draw(FMath::Clamp((Now - I) / (Life * Rate), 0., 1.), I * 1.618 + Key);
    };
    auto Turned = [&](double A) { return TPair<V, V>(Wide * cos(A) + Tall * sin(A), Tall * cos(A) - Wide * sin(A)); };
    if (From.Kind == EKind::Smoke || From.Kind == EKind::Steam)
    {
        const bool Steam = From.Kind == EKind::Steam;
        const FLinearColor Thick = Steam ? FLinearColor(.3f, .85f, .55f) : FLinearColor(.2f, .19f, .215f);
        const FLinearColor Thin = Steam ? FLinearColor(.5f, .75f, .62f) : FLinearColor(.62f, .55f, .52f);
        Breaths(Steam ? 2.2 : 1.5, Steam ? 2.6 : 6.4, [&](double U, double Mark) {
            // It leaves hot and straight, then leans with the evening wind.
            const double Rise = S * (Steam ? 7. : 21.) * (1.25 * U - .25 * U * U), Lean = S * (Steam ? 1.5 : 12.) * U * U;
            const V At = Mouth + V(Lean * .35 + Vary(Mark, S * .5 * U), -Lean + Vary(Mark + .3, S * 1.6 * U), Rise);
            const double R = S * (Steam ? .9 + 2.1 * U : .85 + 4.6 * FMath::Pow(U, .75)) * (.85 + .3 * Chance(Mark + .7));
            const auto Axes = Turned(Vary(Mark + .5, .7) + U * Vary(Mark + .9, .9));
            const double Body = (Steam ? .34 : .72) * FMath::SmoothStep(0., .08, U) * FMath::Pow(1. - U, 1.3);
            Smoke.Puff(At, Axes.Key * R, Axes.Value * R, FMath::Lerp(Thick, Thin, float(U)), Body * Much, Chance(Mark) * 7.);
        });
        return;
    }
    const bool Forge = From.Kind == EKind::Forge;
    Breaths(Forge ? 13. : 7., Forge ? 2.1 : 1.6, [&](double U, double Mark) {
        const double A = Chance(Mark) * Turn, Out = S * (Forge ? .9 : .5) * Chance(Mark + .2);
        const V Swing(cos(A + U * 5.) * S * .5 * U, sin(A * 1.7 + U * 6.) * S * .6 * U - S * U * U, 0.);
        const V At = Mouth + V(cos(A) * Out, sin(A) * Out, 0.) + Swing + Z * (S * (Forge ? 6. : 4.6) * U * (.6 + .7 * Chance(Mark + .4)));
        const double R = S * (.055 + .05 * Chance(Mark + .6)) * (1. - .6 * U);
        Light.Glow(At, Wide * R, Tall * R, Finish(U < .4 ? 0xffd27a : 0xff8a32, 1., 0., 4. * (1. - U) * Much));
    });
    Cue.Illuminate(Light, Wide, Tall);
}

void Crystal(Mesh &M, V P, V Axis, double Tall, double Wide, Finish Dye)
{
    Lathe(M, P, Axis, {{Wide * .7, 0., Dye.Shade(.5)}, {Wide, Tall * .3, Dye}, {Wide * .8, Tall * .66, Dye.Shade(1.25)}, {0., Tall, Dye.Shade(1.7)}}, 6, .22);
}
} // namespace Hearth

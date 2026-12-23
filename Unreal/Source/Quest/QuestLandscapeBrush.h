#pragma once

#include "QuestLandscape.h"

namespace Meadow::Country
{
inline constexpr double Circle = UE_DOUBLE_PI * 2.;
inline const V Up(0., 0., 1.), Front(-1., 0., 0.), Right(0., 1., 0.);
inline const Finish Brass(0xc0894a, .61, .34), Steel(0x354055, .57, .26), Bark(0x543637), Bone(0xceab85);
inline const Finish Flame(0xff8426, .86, 0, 1.9), ArcLight(0x8be4ff, .81, 0, 1.18);
inline Finish Mix(Finish A, Finish B, double T)
{
    float U = FMath::Clamp(float(T), 0.f, 1.f);
    A.Color = FMath::Lerp(A.Color, B.Color, U);
    A.Roughness = FMath::Lerp(A.Roughness, B.Roughness, U);
    A.Metal = FMath::Lerp(A.Metal, B.Metal, U);
    A.Glow = FMath::Lerp(A.Glow, B.Glow, U);
    return A;
}

struct Scene
{
    Mesh &Ground, &Vista, &Dust, &Mist;
    const int Zone, Sub;
    FRandomStream Rng;
    double Pick(double Low, double High) const
    {
        return FMath::Lerp(Low, High, double(Rng.FRand()));
    }

    void Light(V P, double W, double H, uint32 Tint, double Strength, double Lean = 0.)
    {
        Mist.Glow(P, Right * W, Up * H + Right * Lean, Finish(Tint, 1., 0., Strength));
    }

    // The stage is 15.5 m from the lens. Rise slightly towards the edges
    // to frame the fighters. Leave a quieter band at eye height.
    void Sky(uint32 Horizon, uint32 Zenith, double Gain = .64, double Depth = 4920.)
    {
        for (int I = 0; I < 112; ++I)
        {
            V A(Depth, 0., -1350. + I * 20.);
            Finish Dye = Mix(Horizon, Zenith, FMath::SmoothStep(-410., 580., A.Z));
            Dye.Glow = Gain;
            Vista.Quad(A - Right * 3600, A + Right * 3600, A + Right * 3600 + Up * 20,
                       A - Right * 3600 + Up * 20, Dye, Front);
        }
    }

    // Keep some knife-edge peaks on the horizon, but blend the light over
    // their flanks. A separate snow lip gives the cap a sharp lower edge.
    void Ridge(double X, double Height, double Range, Finish Low, Finish High, double IceLine = 1.e5)
    {
        constexpr int N = 289;
        struct Spur
        {
            double Fold, Summit, Cap;
            V Band[5];
        };
        TArray<Spur> RangeData;
        RangeData.SetNum(N);
        const double Phase = Pick(0., Circle);
        const double Span = (1550. + X) * .45;
        const double Drift = Pick(-1., 1.);
        bool Snow = false;
        for (int I = 0; I < N; ++I)
        {
            const double U = (I - 144.) / 144., R = U * 11. + Phase;
            Spur &S = RangeData[I];
            S.Fold = sin(R * 1.66) + .4 * cos(R * 3.1) + .22 * sin(R * 5.9 + Phase);
            const double Wave = .74 * cos(R + Drift) + .31 * S.Fold + .063 * sin(15. * R);
            S.Summit = Height + Range * (Wave + .37 * FMath::Abs(U) + Pick(-.034, .034));
            const double Ice = S.Summit - IceLine + Range * (.16 * sin(R * 5.7) + Pick(-.07, .07));
            S.Cap = FMath::Clamp(Ice * .69, 0., .39 * Range + 9.);
            Snow = Snow || S.Cap > 1.;
        }
        auto At = [&](int I) -> const Spur & { return RangeData[FMath::Clamp(I, 0, N - 1)]; };
        for (int I = 0; I < N; ++I)
        {
            Spur &S = RangeData[I];
            const double F = S.Fold, Y = (I - 144.) * Span / 144.;
            const double Top = .54 * S.Summit + .23 * (At(I - 1).Summit + At(I + 1).Summit);
            const double Ice = .7 * S.Cap + .15 * (At(I - 1).Cap + At(I + 1).Cap);
            S.Band[0] = V(X + F * 39., Y, Top);
            S.Band[1] = S.Band[0] + V(-32. - Ice * .54, .8 * F + Ice * Drift * .06, -Ice - 5.);
            S.Band[2] = S.Band[1] + V(-55. + F * 12., Drift * 17. - F * 9., -.55 * Range - 64. + F * 14.);
            S.Band[3] = S.Band[2] + V(-144. + F * 28., Drift * 26. + F * 5., -.78 * Range - 79.);
            S.Band[4] = V(S.Band[3].X - 29., S.Band[3].Y, -1024.);
        }
        auto Paint = [&](int I, int J, bool Cap) -> Mesh::PatchSample {
            const Spur &S = At(I);
            const V Along = At(I + 2).Band[J] - At(I - 2).Band[J];
            const V Down = Cap ? S.Band[1] - S.Band[0]
                               : S.Band[FMath::Min(J + 1, 4)] - S.Band[FMath::Max(J - 1, 0)];
            const V Normal = ((Along ^ Down).GetSafeNormal() + Front * .37 + Up * .14).GetSafeNormal();
            // Long troughs of the earth pigment run diagonally down the
            // slope, across several columns rather than a single triangle.
            const double Flank = FMath::Clamp((At(I - 3).Summit - At(I + 3).Summit) / Range, -.31, .31);
            const double Sweep = .08 * sin(.28 * I + .54 * J + Phase) + .04 * cos(.47 * I - J);
            Finish Dye = Mix(High, Low, FMath::Clamp(.21 * J + .1 - .13 * S.Fold, .0, .99));
            if (Cap)
                Dye = Mix(Dye, Finish(0xe0f4ff, .92, 0, .29), .81 * FMath::SmoothStep(.0, 5., S.Cap));
            return {S.Band[J], Normal, Dye.Shade(1. + (.63 * Flank + Sweep) * (J > 2 ? .43 : 1.))};
        };
        if (Snow)
            Vista.Patch(N, 2, [&](int I, int J) { return Paint(I, J, true); });
        Vista.Patch(N, Snow ? 4 : 5, [&](int I, int J) { return Paint(I, J + int(Snow), false); });
    }

    // Weathered material below the fighting line. Flatter near the centre,
    // then sloped banks, broken edge stones and small flecks of the same rock.
    void Path(Finish Earth, Finish Rock, bool Paved = false, bool Scatter = true)
    {
        Ground.Block({0, 0, -43}, {498, 1490, 35}, Rock.Shade(.65));
        auto Point = [&](int I, int J) {
            const double Rim = FMath::SmoothStep(2., 7., FMath::Abs(double(I)));
            return V(I * 58. + (Paved ? 0. : 9. * sin(1.7 * J + 3.3 * I)),
                     J * 91. + (I % 2 ? 36. : 0.) + (Paved ? 0. : 14. * cos(2.3 * J + I)),
                     -3. + (Paved ? 0. : Rim * (12. + 9. * sin(1.7 * I + .33 * J) + 5. * cos(I + .74 * J))));
        };
        for (int I = -8; I < 8; ++I)
            for (int J = -15; J < 15; ++J)
            {
                V A = Point(I, J), B = Point(I + 1, J), C = Point(I + 1, J + 1), D = Point(I, J + 1);
                double Edge = FMath::SmoothStep(1.5, 6.5, FMath::Abs(I + .5));
                Finish Dye = Mix(Earth, Rock, .75 * Edge).Shade(Pick(Paved ? .84 : .91, 1.032));
                if (Paved)
                {
                    V Mid = (A + C) * .5;
                    Ground.Block({A.X + 29., Mid.Y, -13.}, {28.62, 44.98, 10.}, Dye);
                }
                else
                    Ground.Quad(A, B, C, D, Dye, Up);
            }
        for (int I = 0; I < 240; ++I)
        {
            double X = Pick(-249., 316.), Y = Pick(-738., 738.);
            double S = Pick(.9, 4.7) * (FMath::Abs(X) > 152. ? 1.76 : 1.);
            double Z = -2.65 + (Paved ? 0. : FMath::SmoothStep(116., 396., FMath::Abs(X)) * 14.);
            V A(X, Y, Z);
            // Thin, broken strokes in the direction of traffic.
            const V L(0., S * Pick(1.3, 3.6), 0.);
            Ground.Quad(A - L, A + V(-S, 0, .4 * S), A + L, A + V(.8 * S, .3 * S, .22 * S),
                        Mix(Earth, Rock, .43).Shade(Pick(.53, 1.51)), Up);
        }
        if (!Scatter)
            return;
        for (int S : {-1, 1})
        {
            for (int I = 0; I < 25; ++I)
            {
                double Y = Pick(-778, 778), W = Pick(14., 47.);
                if (S < 0 && FMath::Abs(Y) < 308.)
                    W *= .6;
                V At(S * Pick(214., 337.), Y, (Paved ? -12. : 2.) - W * .35);
                Stone(Ground, At, W, Rock.Shade(Pick(.66, 1.17)));
            }
        }
    }

    // Flared skirts and pitched crests avoid the ball-bearing look of
    // detached ellipsoids. The lopsided profile catches the rim light.
    void Stone(Mesh &M, V P, double W, Finish Paint, double Stretch = 1.)
    {
        const double H = W * Stretch;
        if (W < 31.)
        {
            M.Oval(P + Up * .14 * H, V(W, W * 1.34, H * .73), Paint, 15, true);
            return;
        }
        const double Lean = sin(P.X * .063 + P.Y * .117);
        const double Skew = .12 * cos(P.X * .113 - P.Y * .163);
        M.Loft({{P - Up * H * .38, W * .99, W * 1.34},
                {P + Up * H * .12, W, W * 1.39},
                {P + V((.08 + Skew) * W, .19 * Lean * W, .57 * H), W * .71, W * .96},
                {P + V(.17 * W, .43 * Lean * W, .81 * H), W * .39, W * .56},
                {P + V(.19 * W, .49 * Lean * W, .90 * H), W * .14, W * .21}},
               Paint, 10, false, .063);
    }

    // Bent rock strata share their contour samples. The slopes can catch a
    // broad wash of light while the ridgeline keeps its hooked silhouette.
    void Bluff(V P, double W, double H, double Lean, Finish Base, Finish Rim, bool Ice)
    {
        constexpr int Sides = 32, Rows = 11;
        constexpr double Level[Rows] = {0., .18, .33, .39, .54, .69, .76, .85, .92, .974, 1.};
        const double Seed = Pick(.2, 6.2);
        // A sloping summit catches the light on one side. Keep the glacial
        // spurs close to the axis of their separate snow cornices.
        const double Pitch = Ice ? .08 : .22 * FMath::SmoothStep(.53, 1.2, H / W);
        const V Peak = V(.37 * W, Lean, H) + V(.31 * W * cos(Seed), W * sin(Seed * 1.33),
                                                .11 * H * (.61 + .39 * sin(Seed))) * Pitch;
        const double Sweep = Ice ? .05 : (.23 + .10 * cos(Seed * 2.)) * FMath::SmoothStep(.45, 1.1, H / W);
        V Ring[Rows][Sides];
        double Vein[Sides];
        for (int I = 0; I < Sides; ++I)
        {
            const double A = I * Circle / Sides;
            const double C = cos(A), S = sin(A), Twist = sin(A * 4.);
            const double Cut = .11 * sin(A * 3. + Seed) + .057 * cos(A * 7. - Seed) + .013 * cos(A * 11. + Seed);
            const double Tilt = .27 * sin(A + Seed) + .08 * cos(A * 3. + Seed) + .046 * cos(A * 9.);
            Vein[I] = .56 + .32 * sin(5. * A + Seed * 2.) + .12 * sin(9. * A - Seed);
            for (int J = 0; J < Rows - 1; ++J)
            {
                const double T = Level[J];
                const double Shoulder = 1. - FMath::SmoothStep(.73, 1., T);
                const double Section = 1. - .33 * T - .16 * FMath::SmoothStep(.59, .94, T);
                const double Roof = FMath::Max(0., (T - .85) / .15);
                const double Roll = sqrt(1. - Roof * Roof) * (1. - Sweep * Roof);
                const double R = W * (1. + Cut) * Roll * (Section + .054 * sin(T * 11. + .73 * Twist + Seed));
                const double Z = H * (T + .13 * Tilt * T * Shoulder) + .22 * W * (Cut + Tilt) * sin(T * UE_DOUBLE_PI);
                const V Bow = (Peak - V(W * .37, Lean, H)) * FMath::SmoothStep(.47, 1., T);
                Ring[J][I] = P + V(R * C + W * .37 * T, 1.24 * R * S + Lean * T, Z) + Bow;
            }
            Ring[Rows - 1][I] = P + Peak;
        }
        Vista.Patch(Sides + 1, Rows, [&](int Column, int J) -> Mesh::PatchSample {
            const int I = Column % Sides;
            const double T = Level[J];
            V Normal = Up;
            if (J < Rows - 1)
            {
                const V Around = Ring[J][(I + 1) % Sides] - Ring[J][(I + Sides - 1) % Sides];
                const V Rise = Ring[J + 1][I] - Ring[FMath::Max(0, J - 1)][I];
                Normal = ((Around ^ Rise).GetSafeNormal() + Up * (.05 + .12 * T)).GetSafeNormal();
            }
            // Trace two narrow strata, with lighter tips on glacial rock.
            double Coat = (Ice ? .35 : .15) * Vein[I] + T * .23;
            if (J == 3 || J == 6)
                Coat += .075 + Vein[I] * .12;
            if (J == 8 || J == 9)
                Coat += Vein[I] * (J == 8 ? .19 : .11);
            if (Ice && J >= 8)
                Coat = J == 8 ? .61 : .87;
            const double Wash = (Vein[I] - .5) * .26 * (1. - T * T);
            return {Ring[J][I], Normal, Mix(Base, Rim, Coat).Shade(1. + Wash)};
        });
    }

    // A narrow, distant shoot needs a curved silhouette but its underside
    // is never seen. Save the fully swept tubes for nearby roots and horns.
    void Shoot(Mesh &M, V Base, V Bend, V End, double Width, Finish Dye)
    {
        auto Center = [&](double T) {
            return FMath::Lerp(FMath::Lerp(Base, Bend, T), FMath::Lerp(Bend, End, T), T);
        };
        Stroke(M, Center, Dye, Width, 8, true);
    }

    void Flurry(uint32 Tint, int Count, double Glow = .92)
    {
        for (int I = 0; I < Count; ++I)
        {
            V P(Pick(-140, 1250), Pick(-820, 820), Pick(29., 449.));
            const double Size = Pick(.57, 1.86);
            Dust.Oval(P, V(.9, 1., 1.1) * Size, Finish(Tint, 1., 0., Glow), 6, true);
        }
    }

    void Halo(Mesh &M, V Center, double Radius, double Gauge, Finish Edge, double Start = 0.,
              double Arc = Circle)
    {
        const int Count = FMath::Max(18, int(Arc * FMath::Sqrt(Radius) * 1.35));
        for (int I = 0; I < Count; ++I)
        {
            double A = Start + Arc * I / Count, B = Start + Arc * (I + 1) / Count;
            V U(0., cos(A), sin(A)), W(0., cos(B), sin(B));
            M.Quad(Center + U * (Radius - Gauge), Center + U * (Radius + Gauge),
                   Center + W * (Radius + Gauge), Center + W * (Radius - Gauge), Edge, Front);
        }
    }

    void Disc(V Center, double R, uint32 Color)
    {
        Vista.Oval(Center, V(.13, 1, 1) * R, Finish(Color, 1, 0, 2.8), 40, true);
        Light(Center + Front * R, R * 5., R * 5., Color, .36);
        Light(Center + Front * R, R * 2., R * 2., Color, .75);
    }

    void Standard(V P, double H, Finish Cloth, bool Tattered)
    {
        const double S = H / 184.;
        const V Tip = P + Up * H;
        Ground.Stem(P - Up * 20, Tip, 5 * S, 3 * S, Bark, 14);
        Ground.Stem(Tip - Up * 4 * S, Tip + Up * 13 * S, 7 * S, 5 * S, Brass, 12);
        Ground.HornCurve(Tip + Up * 11 * S, Tip + Up * 28 * S, Tip + Up * 43 * S, 6 * S, Brass);
        Ground.Cloth(
            [=](double X, double Y) {
                double F = Y / 18.;
                double C = X / 10.;
                double Tear = Tattered ? (7 * sin(X * 1.4) - 13 * cos(.7 * X)) : 19 * sin(C * UE_DOUBLE_PI);
                return Tip + V(sin(9 * C + 3 * F) * 4.7 - 2., 1. + 75 * C + 3 * sin(F * 6. + C * 8.),
                               -7. - F * (44. + Tear) + 5 * sin(C * 7.)) *
                                 S;
            },
            10, 18, Cloth);
        Ground.Stem(Tip, Tip + Right * 89 * S, 3.8, 2.8, Brass, 12);
        for (int J : {0, 1, 2})
        {
            V At = Tip + Right * S * (6 + 29 * J);
            Ground.Stem(At - Up * 11 * S, At + Up * 4 * S, 3, 3, Brass);
        }
    }

    // The facets on a crystal are intentional. The cutting edge has a thin
    // second plane of luminous mineral, with cold paint under the bevel.
    void Crystal(Mesh &M, V P, V Tip, double Radius, Finish Body, Finish Shine, bool Mirror = false)
    {
        V Direction = (Tip - P).GetSafeNormal();
        V A = (Direction ^ Front).GetSafeNormal(), B = Direction ^ A;
        const int Sides = Mirror ? 5 : 7;
        const V Crown = FMath::Lerp(P, Tip, .77);
        for (int I = 0; I < Sides; ++I)
        {
            auto Out = [&](double T) {
                double R = Circle * T / Sides + .18;
                return (A * cos(R) + B * sin(R) * (Mirror ? .41 : .87)) * Radius;
            };
            V L = Out(I), R = Out(I + 1), Mid = (L + R) * .5;
            V C = Crown + L * .82, D = Crown + R * .82;
            Finish Face = Mix(Body, Shine, I % 2 ? .04 : .19);
            M.Quad(P + L, P + R, D, C, Face.Shade(I % 3 ? .83 : 1.28), Mid);
            M.Tri(C, D, Tip, Mix(Body, Shine, I % 2 ? .67 : .28), Mid + Up);
            if (I == 3 || I == 4)
            {
                M.Tri(C + L * .022, C + R * .10, Tip, Shine, Front);
                M.Tri(C + L * .023, P + L * 1.026, C + (R - L) * .08 + L * .026, Shine, Front);
                V E = FMath::Lerp(C, P + L, .49), F = FMath::Lerp(D, P + R, .57);
                M.Quad(E + Mid * .03, F + Mid * .03, F + Mid * .03 - Direction * 4.,
                       E + Mid * .03 - Direction * 2., Mix(Body, Shine, .38), Front);
            }
        }
    }

    void Lightning(V P, V End)
    {
        V Last = P, Axis = (End - P).GetSafeNormal(), N = Front ^ Axis;
        for (int I = 1; I <= 13; ++I)
        {
            V Tip = FMath::Lerp(P, End, I / 13.) + N * (I == 13 ? 0. : Pick(-18., 18.));
            Vista.Stem(Last, Tip, 2.4, 1.6, Finish(0xafd9ff, 1, 0, 2.38), 6);
            if (I % 4 == 2)
            {
                V Branch = Tip + N * Pick(-41., 41.) + Axis * 36.;
                Vista.Stem(Tip, Branch, 1.6, .9, ArcLight, 5);
                Vista.Stem(Branch, Branch + Axis * 31., .9, .1, ArcLight, 5);
                Light(Tip + Front * 3., 86., 132., 0x69c4ff, .44);
            }
            Last = Tip;
        }
    }

    void Span(V A, V B, double Sag, bool Deck)
    {
        auto Point = [&](double T) { return FMath::Lerp(A, B, T) - Up * (Sag * sin(T * UE_DOUBLE_PI)); };
        int Boards = FMath::Max(14, int((A - B).Length() / 31.));
        for (int I = 0; I < Boards; ++I)
        {
            V P = Point(double(I) / Boards), Q = Point((I + 1.) / Boards);
            if (Deck)
                Vista.Block((P + Q) * .5, V(43., (Q - P).Length() * .48, 5.),
                            Finish(0x755041).Shade(Pick(.74, 1.12)),
                            FRotator(0, 0, -FMath::RadiansToDegrees(atan2(Q.Z - P.Z, Q.Y - P.Y))));
            for (int S : {-1, 1})
            {
                V Rise(S * 39., 0., 0.);
                V L = P + Rise, R = Q + Rise;
                Vista.Stem(L, R, 4, 4, Steel);
                Vista.Stem(L + Up * 54, R + Up * 54, 2.6, 2.6, Brass);
                if (I % 3 == 0)
                    Vista.Stem(L - Up * 5, L + Up * 62, 5, 5, Bark);
            }
        }
    }

    // Stone ribs are raised on a separate radial grid, so each successive
    // arch can be seen through the open door during a scene transition.
    void Portal(Mesh &M, V P, double W, double H, Finish Paint, Finish Trim, bool Broken = false)
    {
        double R = W * .115;
        for (int S : {-1, 1})
        {
            V A = P + Right * W * S;
            for (int I = 0; I < 6; ++I)
            {
                V B = A + Up * (H * I / 6.);
                M.Stem(B, B + Up * (H / 6. - .62), R * 1.37, R * 1.32, Paint.Shade(Pick(.77, 1.13)), 15);
            }
            for (double K : {.033, .124, .91, .974})
                M.Stem(A + Up * H * K, A + Up * (H * K + R * .41), R * 1.72, R * 1.83, Trim, 14);
            M.Stem(A + Front * R * 1.38 + Up * H * .16, A + Front * R * 1.38 + Up * H * .86, R * .088,
                   R * .088, Trim, 7);
        }
        for (int I = 0; I < 25; ++I)
        {
            if (Broken && ((I > 5 && I < 12) || I == 17))
                continue;
            double A = (I + .5) * UE_DOUBLE_PI / 25.;
            V N(0., cos(A), sin(A));
            V B = P + Up * H + N * W;
            FRotator Turn(0, 0, -FMath::RadiansToDegrees(A));
            M.Block(B, V(R * 1.32, R * 1.23, W * .065), Paint.Shade(I % 3 ? .91 : 1.11), Turn);
            for (double K : {-1., 1.})
                M.Block(B + N * R * K + Front * R * 1.32, V(.19 * R, .15 * R, .072 * W), Trim, Turn);
        }
    }

    void Vigil(V P, double Scale, Finish Stone, Finish LightSource)
    {
        V Neck = P + Up * Scale * 114.;
        auto Vary = [&](V L) { return P + L * Scale; };
        Vista.Loft({{P, 31. * Scale, 34. * Scale},
                    {Vary({0, 0, 21}), 31. * Scale, 28. * Scale},
                    {Vary({-5, 0, 72}), 16. * Scale, 21. * Scale},
                    {Vary({-3, 0, 106}), 23. * Scale, 39. * Scale},
                    {Neck, 18. * Scale, 19. * Scale}},
                   Stone, 10, false, .16);
        Vista.Oval(Neck + V(-7., 0., 13.) * Scale, V(19., 19., 25.) * Scale, Stone, 14, true);
        Vista.Oval(Neck + V(-21., 0., 11.) * Scale, V(7., 14., 17.) * Scale, Stone.Shade(.27), 12, true);
        for (int S : {-1, 1})
        {
            V A = Vary({-1., 28. * S, 102}), B = Vary({-14., 33. * S, 73}), C = Vary({-32., S * 9., 83.});
            Vista.Stem(A, B, 14. * Scale, 12. * Scale, Stone, 11);
            Vista.Stem(B, C, 11. * Scale, 9. * Scale, Stone, 11);
        }
        V Cup = Vary({-33, 0, 81});
        Vista.Stem(Cup, Cup + Up * 14. * Scale, 8 * Scale, 19 * Scale, Brass, 13);
        V Wick = Cup + Up * 21. * Scale;
        Vista.Oval(Wick, V(9., 8., 11.) * Scale, LightSource, 12, true);
        Vista.HornCurve(Wick, Wick + V(-7., -8., 14.) * Scale, Wick + V(6., 8., 27.) * Scale, 8. * Scale,
                        LightSource);
    }

    // Ribbons live in the distant scenery. A continuous strip avoids
    // thousands of capped cylinders for very thin celestial threads.
    template <typename Curve>
    void Stroke(Mesh &M, Curve Point, Finish Ink, double Width, int Steps, bool Taper = false)
    {
        V A = Point(0.);
        V Last = ((Point(1. / Steps) - A) ^ Front).GetSafeNormal() * Width;
        for (int I = 1; I <= Steps; ++I)
        {
            const double T = I / double(Steps);
            V B = Point(T);
            V After = I == Steps ? B : Point((I + 1.) / Steps);
            V Shift = ((After - A) ^ Front).GetSafeNormal() * Width * (Taper ? 1. - T * T : 1.);
            M.Quad(A - Last, A + Last, B + Shift, B - Shift, Ink, Front);
            A = B;
            Last = Shift;
        }
    }

    void Star(V P, double Radius, Finish Hue)
    {
        for (int S : {-1, 1})
        {
            V A = Right * Radius, B = Up * Radius;
            Vista.Tri(P - B * .16, P + B * .16, P + A * .84 * S, Hue, Front);
            Vista.Tri(P - A * .16, P + A * .16, P + B * 1.21 * S, Hue, Front);
        }
        Light(P + Front * 3., Radius * 2.6, Radius * 3.8, 0xaacfff, .38);
    }

    void Stars(uint32 Tint, int Count)
    {
        for (int I = 0; I < Count; ++I)
        {
            V B(3630., Pick(-1920., 1920.), Pick(-398., 639.));
            Finish Starlight(I % 11 ? Tint : 0xffca82, 1, 0, Pick(.83, 2.6));
            const double W = Pick(.74, 3.24);
            if (I % 33 == 0)
                Star(B, W * 4.7, Starlight);
            else
                Vista.Quad(B - Right * W, B + Up * W, B + Right * W, B - Up * W, Starlight, Front);
        }
    }

    void ShatteredEdge(Finish Rock, Finish Seams)
    {
        for (int S : {-1, 1})
        {
            for (int I = 0; I < 4; ++I)
            {
                V B(134. + 71. * I, S * Pick(394., 591.), -19.);
                const double H = Pick(117., 239.);
                double W = Pick(46., 81.);
                Bluff(B + V(113., S * 31., -27.), W * 1.22, H * 1.13, S * 29., Rock, Mix(Rock, Seams, .47),
                      false);
                Stone(Ground, B, W * .94, Rock, H * .0074);
                for (int J = -1; J <= 1; ++J)
                {
                    V A = B + V(-.35, S * .39 * J, .07) * W;
                    Crystal(Ground, A, A + V(-.16, J * .66, Pick(.71, 1.43)) * W, W * .29,
                            Mix(Rock, Seams, .087), Mix(Rock, Seams, .53), true);
                }
                for (int J = 0; J < 7; ++J)
                {
                    double Chip = Pick(4., 19.);
                    V A = B + V(Pick(-31., 61.), Pick(-80., 121.), H * .68 + J * Pick(19., 37.));
                    V Tip = A + V(-.13, S * Pick(-1.64, 1.92), Pick(1.19, 2.74)) * Chip;
                    Crystal(Dust, A, Tip, Chip * .49, Mix(Rock, Seams, .16), Seams);
                }
            }
            for (int I = 0; I < 4; ++I)
            {
                V A(Pick(-169., 261.), S * Pick(324., 511.), 2.);
                for (int J = 0; J < 7; ++J)
                {
                    V B = A + V(Pick(-19., 41.), -S * Pick(13., 41.), Pick(-.3, .3));
                    Ground.Stem(A, B, J % 2 ? 1.6 : .78, .94, Seams, 5);
                    A = B;
                }
            }
        }
    }

    // Follow the same Bézier spine for the bark, knots and glowing fissure,
    // so the light clings to the wood right out to the taper.
    void Tendril(Mesh &M, V Base, V Bend, V Tip, double Width, Finish Wood, Finish Sap)
    {
        auto Branch = [&](double T) {
            return FMath::Lerp(FMath::Lerp(Base, Bend, T), FMath::Lerp(Bend, Tip, T), T);
        };
        M.HornCurve(Base, Bend, Tip, Width, Wood);
        for (int I = -2; I <= 2; ++I)
        {
            auto BarkLine = [&](double T) {
                V Side = ((Branch(T + .01) - Branch(T - .01)) ^ Front).GetSafeNormal();
                double A = .47 * I + .16 * sin(6. * T + I);
                return Branch(T) + (Front * cos(A) + Side * sin(A)) * (Width * (1. - T) * 1.07);
            };
            Stroke(M, BarkLine, I == 0 ? Sap : Wood.Shade(I % 2 ? .61 : 1.31), Width * (I ? .054 : .028), 39,
                   true);
        }
        for (int I : {-1, 1})
        {
            const double T = I < 0 ? .36 : .57;
            V P = Branch(T), N = ((Branch(T + .05) - P) ^ Front).GetSafeNormal() * I;
            M.HornCurve(P, P + N * Width * 1.8, Branch(.91) + N * Width * 1.47, Width * .43, Wood.Shade(.84));
        }
    }
};

bool Fracture(Scene &Location);
bool Weaving(Scene &Location);
} // namespace Meadow::Country

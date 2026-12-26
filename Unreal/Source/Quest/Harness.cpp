#include "Harness.h"

namespace Meadow::Harness
{
namespace
{
const V Up(0, 0, 1), Out(-1, 0, 0), Ahead(0, 1, 0);
constexpr double Pi = UE_DOUBLE_PI, Turn = 2. * Pi;
const Finish Black(Grain::Steel, 0x172236, .43f), Blued(Grain::Steel, 0x304766, .32f),
    Bright(Grain::Steel, 0xb7d0dc), Brass(Grain::Gold, 0xc48b49, .31f),
    Hide(Grain::Leather, 0x522b20), Thread(Grain::Linen, 0xd4ab74), Quilt(Grain::Linen, 0x323a4b);

int Grade(const Piece &Part)
{
    return Part.Rarity == TEXT("God") || Part.Rarity == TEXT("Legendary") ? 4 :
           Part.Rarity == TEXT("Epic") ? 3 : Part.Rarity == TEXT("Rare") ? 2 :
           Part.Rarity == TEXT("Magic") ? 1 : 0;
}

V Radial(double A)
{
    return V(-sin(A), cos(A), 0);
}

// Roll a wire along a marked line on a pattern. Project the rest normal
// into each section so the join on a closed loop meets without twisting.
template <typename Path>
void Cord(Mesh &M, Path At, V Guide, int Segments, double R, Finish Dye, int Sides = 6)
{
    V P, X, Y;
    M.Patch(Sides + 1, Segments + 1, [&](int I, int J) {
        if (!I)
        {
            const double T = double(J) / Segments;
            P = At(T);
            const V Axis = (At(T + .001) - At(T - .001)).GetSafeNormal();
            X = (Guide ^ Axis).GetSafeNormal();
            Y = Axis ^ X;
        }
        const double A = Turn * I / Sides;
        const V N = X * cos(A) + Y * sin(A);
        return Mesh::PatchSample{P + N * R, N, Dye};
    });
}

// A peened dome and the shadow line where its washer bites into a plate.
void Rivet(Mesh &M, V P, V Axis, double R, Finish Metal)
{
    V X, Y;
    Axis.FindBestAxisVectors(X, Y);
    Y = Axis ^ X;
    const int Sides = R > 1.3 ? 16 : 10;
    M.Patch(Sides + 1, 6, [&](int I, int J) {
        constexpr double Size[] = {1., 1., .81, .72, .46, 0.};
        constexpr double Rise[] = {-.32, .03, .11, .28, .48, .56};
        constexpr double Tilt[] = {0., .75, 1.3, .68, 1.4, 0.};
        const double A = Turn * I / Sides;
        const V Side = X * cos(A) + Y * sin(A);
        const V N = J == 5 ? Axis : (Side + Axis * Tilt[J]).GetSafeNormal();
        const V Q = P + (Side * Size[J] + Axis * Rise[J]) * R;
        return Mesh::PatchSample{Q, N, J < 2 ? Black : Metal};
    });
}

// The same relief follows a shoulder, a breast or a helmet. Terminate
// each stem in a narrow point where it sinks into the steel.
template <typename Surface>
void Chase(Mesh &M, Surface At, Finish Metal, int Length = 18)
{
    M.Patch(7, Length + 1, [&](int I, int J) {
        const double T = double(J) / Length;
        auto Point = [&](double U, double Along) {
            const double Swell = .04 + .96 * sin(Pi * Along);
            return At(U * Swell, Along, (.13 + .31 * (1 - U * U)) * Swell);
        };
        const double U = I / 3. - 1.;
        const V Across = Point(U + .001, T) - Point(U - .001, T);
        const V Run = Point(U, T + .001) - Point(U, T - .001);
        return Mesh::PatchSample{Point(U, T), (Across ^ Run).GetSafeNormal(1.e-24),
                                 I == 0 || I == 6 ? Black : Metal.Shade(I == 2 ? 1.23 : .94)};
    });
}
} // namespace

// A split bell fits either forearm in the local frame of the elbow. The
// lacing and the two flanges follow the taper together under pronation.
void Cuff(Mesh &M, V Wrist, const Piece &Gloves, Finish Metal, Finish Edge)
{
    const bool Hard = Gloves.Is(TEXT("Gauntlets"));
    const bool Soft = Gloves.Is(TEXT("Gloves"));
    const V Axis = Wrist.GetSafeNormal(), Across = (Axis ^ Out).GetSafeNormal(), Face = Across ^ Axis;
    const double Length = Wrist.Size();
    auto Normal = [&](double A) { return Face * cos(A) + Across * sin(A); };
    // The wrist remains small enough to enter the bell while flexing.
    auto Glove = [&](double A, double T, double Lift) {
        const double H = .56 + .24 * T + .021 * cos(A);
        const double Bell = 10.1 + 2.9 * FMath::Square(1. - T);
        return Wrist * H + Normal(A) * (Bell + .17 * cos(8. * A) + Lift);
    };
    auto Shell = [&](auto Shape, int Sides, int Rows, Finish Paint) {
        M.Patch(Sides + 1, Rows + 1, [&](int I, int J) {
            const double A = Turn * I / Sides, T = double(J) / Rows;
            const V X = Shape(A + .001, T) - Shape(A - .001, T);
            const V Z = Shape(A, T + .001) - Shape(A, T - .001);
            return Mesh::PatchSample{Shape(A, T), (X ^ Z).GetSafeNormal(), Paint};
        });
    };
    Shell([&](double A, double T) { return Glove(A, T, 0.); }, 48, 8, Hard ? Blued : Hide);
    for (double T : {.04, .91})
        Cord(M, [&](double P) { return Glove(Turn * P, T, .04); }, Axis, 48, .71, Hard ? Edge : Hide);
    for (int I = 0; I < 14; ++I)
    {
        const double A = Turn * I / 14.;
        if (Hard)
            Rivet(M, Glove(A, .29, .06), Normal(A), .67, Edge);
        else
            for (int K = 0; K < 2; ++K)
                Cord(M, [&](double T) {
                    return Glove(A + .215 * (K + .69 * T), .74, -.07 + .23 * sin(Pi * T));
                }, Axis, 3, .15, Thread, 5);
    }
    if (!Soft && !Hard)
        return;

    // Narrow inner plate with a bound split and crossed cords. Two rows
    // of domed eyelets sit over the seam on the underside of the arm.
    auto Seam = [&](double U, double T, double Lift) {
        const double A = 2.16 + .31 * U, Z = .07 + T * .5;
        const double R = (Hard ? 18.4 : 16.9) - T * 4.8;
        return Wrist * Z + Normal(A) * (R + Lift);
    };
    M.Patch(13, 13, [&](int I, int J) {
        const double U = I / 6. - 1., T = J / 12.;
        const V X = Seam(U + .001, T, 0.) - Seam(U - .001, T, 0.);
        const V Z = Seam(U, T + .001, 0.) - Seam(U, T - .001, 0.);
        const bool Bound = I == 0 || I == 12;
        return Mesh::PatchSample{Seam(U, T, Bound ? -.7 : 1.1), (X ^ Z).GetSafeNormal(),
                                 Bound || I == 6 ? Black : Hide};
    });
    for (int S : {-1, 1})
        for (int J = 0; J < 5; ++J)
        {
            const double Base = .11 + J * .19;
            Rivet(M, Seam(.55 * S, Base, 1.21), Normal(2.16 + .17 * S), .91, Brass);
            if (J < 4)
                Cord(M, [&](double T) {
                    return Seam(S * (.55 - 1.1 * T), Base + .19 * T, 1.55 + (.64 + .37 * S) * sin(Pi * T));
                }, Face, 6, .31, Thread);
        }
    if (!Hard)
        return;
    for (int I = 0; I < 3; ++I)
    {
        const double Reach = I * .185;
        const double Radius = 19. - 2.5 * I;
        auto Scale = [&](double A, double T, double Lift) {
            const double Slide = .043 * cos(A) + .019 * cos(3. * A);
            return Axis * (Length * (Reach + .238 * T + Slide) + 1.) +
                   Normal(A) * (Radius + .42 * cos(8. * A) - 3.21 * T + Lift);
        };
        Shell([&](double A, double T) { return Scale(A, T, 0.); }, 56, 9, I ? Metal : Blued);
        Shell([&](double A, double T) { return Scale(A, 1. - T, -1.23); }, 56, 3, Black);
        Cord(M, [&](double T) { return Scale(Turn * T, .02, -.32); }, Axis, 64, .94, Edge, 8);
        Cord(M, [&](double T) { return Scale(Turn * T, .155, .08); }, Axis, 64, .24, Black);
        for (double A : {-.86, .86, 3.14, 4.13})
            Rivet(M, Scale(A, .34, .12), Normal(A), .84, Edge);
        if (Grade(Gloves) >= 2)
            for (int S : {-1, 1})
                Chase(M, [&](double U, double T, double H) {
                    return Scale(S * (1.21 - .69 * T), .23 + .32 * T + U * S * .072, H);
                }, Edge, 11);
    }
}

// An oval roller buckle over a skived, doubled strap. The free end
// emerges under the frame and is tucked through a keeper above it.
void Baldric(Mesh &M, Finish Leather)
{
    auto Strap = [](double U, double T, double Lift) {
        const double Z = 136.1 + 48.7 * T - 1.9 * U;
        const double X = 16.83 - 39.12 * T - 5.82 * U;
        const double Open = FMath::SmoothStep(135., 173., Z);
        const double Width = 24.3 + 10.61 * Open;
        const double Arc = sqrt(FMath::Max(.21, 1. - X * X / (Width * Width)));
        const double Y = 2.24 + 5.21 * Open + (21.16 + 5.66 * Open) * Arc;
        return V(X, Y + Lift + .56 * (1. - U * U), Z);
    };
    auto Ply = [&](double Start, double End, double Lift, double Width) {
        M.Patch(17, 32, [&](int I, int J) {
            const double U = Width * (I / 8. - 1.), T = FMath::Lerp(Start, End, J / 31.);
            const double Drop = I == 0 || I == 16 ? 1.04 : I == 1 || I == 15 ? .13 : 0.;
            const V X = Strap(U + .002, T, 0.) - Strap(U - .002, T, 0.);
            const V Z = Strap(U, T + .002, 0.) - Strap(U, T - .002, 0.);
            return Mesh::PatchSample{Strap(U, T, Lift - Drop), (X ^ Z).GetSafeNormal(),
                                     Drop > 0. ? Hide : Leather};
        });
        const int Count = FMath::RoundToInt(33 * (End - Start));
        for (int S : {-1, 1})
            for (int I = 0; I < Count; ++I)
                Cord(M, [&](double T) {
                    return Strap(S * Width * (.72 + .04 * T), FMath::Lerp(Start, End, (I + .68 * T) / Count),
                                 Lift - .12 + .19 * sin(Pi * T));
                }, Ahead, 3, .151, Thread, 5);
    };
    Ply(0., 1., .79, 1.);
    Ply(.47, .81, 1.74, .94);
    for (int I = 0; I < 5; ++I)
        Rivet(M, Strap(0., .2 + .064 * I, .81), Ahead, .57, Black);
    auto Corner = [](double X) { return 1.018 * X / pow(.061 + X * X, .31); };
    Cord(M, [&](double T) {
        return Strap(1.12 * Corner(cos(T * Turn)), .56 + .104 * Corner(sin(T * Turn)), 2.18);
    }, Ahead, 64, .72, Brass, 10);
    Cord(M, [&](double T) { return Strap(.03, .672 - .22 * T, 2.6 + .5 * sin(Pi * T)); }, Ahead, 10, .45, Brass);
    Cord(M, [&](double T) { return Strap(2. * T - 1., .74, 1.99); }, Ahead, 14, 1.06, Hide, 8);
    for (int S : {-1, 1})
        Rivet(M, Strap(.76 * S, .74, 2.95), Ahead, .61, Brass);
}

// Saddle stitching on the curved belt, a folded keeper and a pierced
// tongue caught under a rounded frame. The buckle spans the centre seam.
void Belt(Mesh &M, bool Strong, Finish Leather, Finish Trim)
{
    auto At = [Strong](double A, double T, double Lift) {
        const double Bulge = (Strong ? 1.14 : 0.) + 1.14 * sin(T * Pi) + .42 * sin(T * Pi * 3.);
        return V(-(32.31 - 3.22 * T + Bulge + Lift) * sin(A), (30.57 - 2.81 * T + Bulge + Lift) * cos(A),
                 (Strong ? 122.4 + 18.1 * T : 126.32 + 13.96 * T) - 1.21 * sin(A + .53));
    };
    M.Patch(97, 17, [&](int I, int J) {
        const double A = Turn * I / 96., T = J / 16.;
        const V X = At(A + .001, T, 0.) - At(A - .001, T, 0.);
        const V Z = At(A, T + .001, 0.) - At(A, T - .001, 0.);
        return Mesh::PatchSample{At(A, T, 0.), (X ^ Z).GetSafeNormal(),
                                 J < 2 || J > 14 ? (Strong ? Trim : Hide) :
                                 Leather.Shade(.81 + .27 * T + .11 * sin(6. * A - .3))};
    });
    for (double H : {.17, .82})
        for (int I = -24; I < 24; ++I)
            Cord(M, [&](double T) { return At((I + T * .67) * .067, H + .011 * T, -.11 + .24 * sin(Pi * T)); },
                 Up, 3, .15, Strong ? Trim : Thread, 5);
    for (int I = 0; I < 4; ++I)
    {
        const double A = .93 + .15 * I;
        Rivet(M, At(A, .54, .04), Radial(A), 1.04, Trim);
        Rivet(M, At(A, .54, .53), Radial(A), .47, Black);
    }
    auto Corner = [](double X) { return 1.02 * X / pow(.06 + X * X, .31); };
    Cord(M, [&](double T) {
        return At(.35 + .29 * Corner(cos(Turn * T)), .52 + .375 * Corner(sin(Turn * T)), 1.04);
    }, Ahead, 72, 1.04, Trim, 10);
    Cord(M, [&](double T) { return At(.045 + .61 * T, .53, 1.27 + .73 * sin(Pi * T)); }, Up, 20, .67, Trim, 8);
    Cord(M, [&](double T) { return At(.64, .26 + .53 * T, 1.04); }, Ahead, 12, 1.34, Trim, 12);
    for (double A : {-.09, .79})
    {
        Cord(M, [&](double T) { return At(A, T, .04); }, Ahead, 16, 1.33, Hide, 10);
        for (double H : {.18, .83})
            Rivet(M, At(A, H, 1.29), Radial(A), .74, Trim);
    }
}

// Three nested lames, a padded lining and a fluted skull. Keep the inside
// short to clear the neck when the arm rises. Only the outside fans out.
void Pauldron(Mesh &M, const Piece &Armor, Finish Field, Finish Edge)
{
    const int Rank = Grade(Armor);
    auto Shape = [](double A, double T, double Extra) {
        const double C = cos(A), S = sin(A), Outside = .5 + .5 * S;
        const double Dip = 2. - 10. * Outside - 2.8 * C + 1.4 * cos(3. * A);
        const double H = 1.56 * T;
        const double Shoulder = 19.5 + 9.5 * Outside + 3.2 * Outside * Outside;
        const double Flutes = (.44 + .42 * Outside) * cos(12. * A + .68 * T);
        const double Radius = (Shoulder + Extra + Flutes) * cos(H);
        return V(-2.7 - S * Radius, -1.1 - 6. * sin(H) + C * (Radius + 4. * cos(H)),
                 Dip + (24. - Dip) * sin(H) + Extra * sin(H));
    };
    auto Panel = [&](auto At, auto Paint, int Rows) {
        M.Patch(73, Rows + 1, [&](int I, int J) {
            const double A = Turn * I / 72., T = double(J) / Rows;
            const V U = At(A + .001, T) - At(A - .001, T);
            const V W = At(A, T + .001) - At(A, T - .001);
            return Mesh::PatchSample{At(A, T), (U ^ W).GetSafeNormal(1.e-18), Paint(A, T)};
        });
    };
    auto Skirt = [&](double A, double T, int K, double Extra) {
        const double Fan = .53 + .47 * sin(A);
        const double R = 4.1 * K + 2.7 * T;
        return Shape(A, 0., Extra - R - 1.8) - Up * ((K + .73 - T) * (4.9 + 4.7 * Fan));
    };
    for (int K = 2; K >= 0; --K)
    {
        const Finish Dye = K == 2 ? Quilt : K ? Blued : Field;
        Panel([&](double A, double T) {
            const double Roll = -.89 * (1. - FMath::SmoothStep(0., .16, T));
            return Skirt(A, T, K, Roll + .23 * cos(24. * A) * (K == 2));
        }, [&](double, double T) {
            return Dye.Shade(.51 + .62 * sin(Pi * T));
        }, 8);
        Cord(M, [&](double T) { return Skirt(T * Turn, .08, K, -.21); }, Up, 72,
             K == 2 ? .68 : .86, K == 2 ? Hide : Edge);
        for (double A : {.32, .69, 2.45, 2.82})
            Rivet(M, Skirt(A, .37, K, 0.), Radial(A), .99, K == 2 ? Brass : Edge);
    }
    Panel([&](double A, double T) {
        return Shape(A, T, -.78 * (1. - FMath::SmoothStep(0., .08, T)));
    }, [&](double, double T) { return T < .035 ? Black : Field; }, 24);
    Cord(M, [&](double T) { return Shape(T * Turn, .014, -.42); }, Up, 96, 1.24, Edge, 10);
    Cord(M, [&](double T) { return Shape(T * Turn, .078, .06); }, Up, 96, .34, Black);
    if (Rank >= 1)
        Cord(M, [&](double T) { return Shape(T * Turn, .101, .12); }, Up, 96, .24, Edge);
    for (int K = 0; K < 16; ++K)
    {
        const double A = Turn * (K + .5) / 16.;
        Rivet(M, Shape(A, .143, .09), (Radial(A) + Up * .23).GetSafeNormal(), 1.01, Edge);
    }
    for (int K = -1; K <= 7; ++K)
    {
        const double A = K * Pi / 6.;
        Chase(M, [&](double U, double T, double H) {
            return Shape(A - .056 * T + U * .094, .18 + .71 * T, H * 2.);
        }, K % 3 == 0 && Rank >= 2 ? Edge : Bright.Shade(.72));
    }
    if (Rank >= 2)
        for (int S : {-1, 1})
            for (int I = 0; I < Rank; ++I)
                Chase(M, [&](double U, double T, double H) {
                    const double A = Pi / 2 + S * (.23 + .22 * I + .62 * T);
                    return Shape(A, .19 + .23 * T + .13 * sin(Pi * T) - .028 * S * U, H + .11);
                }, Edge);
    // The lining returns underneath the rim. Looking up under the arm
    // shows the dark reverse of each plate and a leather binding.
    Panel([&](double A, double T) { return Shape(A, .98 * (1. - T), -1.27); },
          [&](double, double) { return Black; }, 10);
    for (int K = 0; K < 3; ++K)
        Panel([&](double A, double T) { return Skirt(A, 1. - T, K, -1.31); },
              [&](double, double) { return K == 2 ? Hide : Black; }, 3);

    // A broad leather tab under a three-knuckle brass hinge at the neck.
    // Both leaves travel with the cap, leaving the arm free inside it.
    auto Tab = [&](double U, double T, double Lift) {
        return Shape(-.46 + .31 * U, .28 + .43 * T, Lift);
    };
    M.Patch(13, 19, [&](int I, int J) {
        const double U = I / 6. - 1., T = J / 18.;
        const V X = Tab(U + .001, T, 1.) - Tab(U - .001, T, 1.);
        const V Z = Tab(U, T + .001, 1.) - Tab(U, T - .001, 1.);
        const bool Border = I == 0 || I == 12 || J == 0 || J == 18;
        const Finish Dye = J < 5 ? Blued : Hide;
        return Mesh::PatchSample{Tab(U, T, Border ? -.14 : 1.11), (X ^ Z).GetSafeNormal(),
                                 Border ? Black : Dye};
    });
    for (int S : {-1, 1})
    {
        Rivet(M, Tab(S * .58, .11, 1.07), (Ahead + Up * .67 - Out * .42).GetSafeNormal(), 1.12, Edge);
        for (int J = 0; J < 6; ++J)
            Cord(M, [&](double T) { return Tab(S * .71, .41 + .086 * (J + .69 * T), 1.16); },
                 Ahead, 2, .15, Thread, 5);
    }
    const V Pin = Tab(0., .30, 1.36);
    const V Along = (Tab(.2, .30, 1.36) - Tab(-.2, .30, 1.36)).GetSafeNormal();
    M.Stem(Pin - Along * 5.8, Pin + Along * 5.8, .68, .68, Black, 8);
    for (int K = -1; K <= 1; ++K)
        M.Stem(Pin + Along * (K * 3.62 - 1.67), Pin + Along * (K * 3.62 + 1.67),
               1.31, 1.31, K ? Edge : Bright, 11);
}

// A pair of iron cheeks pinned through the wood, tucked under the lower
// socket. Follow the actual canted spear axis, including the transverse bore.
void Langets(Mesh &M, const Piece &Weapon, Finish Edge)
{
    const bool Pike = Weapon.Is(TEXT("Spear"));
    const V Axis = Pike ? LanceAxis : Up;
    const V Side = (Axis ^ Ahead).GetSafeNormal();
    const double Base = Pike ? 87. : 45.2, End = Pike ? 117. : 63.;
    for (int S : {-1, 1})
    {
        const V Face = Side * S;
        auto At = [&](double U, double T) {
            const double R = Pike ? 3.55 - .095 * T : 4.39 - .14 * T;
            const double W = .52 * FMath::SmoothStep(-.19, .28, T) * (.87 + .13 * cos(7. * T));
            const double A = U * W;
            const V Across = Face * cos(A) - Ahead * (S * sin(A));
            const double Bevel = FMath::SmoothStep(.65, 1., FMath::Abs(U));
            return Axis * FMath::Lerp(Base, End, T) + Across * (R + .67 - .91 * Bevel - .13 * cos(Pi * U));
        };
        M.Patch(13, 18, [&](int I, int J) {
            const double U = I / 6. - 1., T = J / 17.;
            const V Across = At(U + .001, T) - At(U - .001, T);
            const V Run = At(U, T + .001) - At(U, T - .001);
            return Mesh::PatchSample{At(U, T), (Across ^ Run).GetSafeNormal(1.e-20),
                                     I == 1 || I == 11 ? Edge : FMath::Abs(U) < .22 ? Black : Blued};
        });
        for (double T : {.21, .68})
            Rivet(M, At(0., T), Face, .83, Edge);
    }
}

void Brow(Mesh &M, const Piece &Helmet, Finish Edge)
{
    auto Band = [](double A, double T, double Lift) {
        const double Peak = FMath::SmoothStep(.83, 1., cos(A));
        const double Roll = 1.37 * sin(Pi * T) + .38 * sin(3. * Pi * T) + Lift;
        return V(-(19.66 + Roll) * sin(A), 13. + (22.61 + Roll + .48 * Peak) * cos(A),
                 220.62 + 6.58 * T + .57 * sin(2. * A) + 1.12 * Peak);
    };
    for (double Level : {.16, .68})
        Cord(M, [&](double T) { return Band(T * Turn, Level, .09); }, Up, 96, .36, Edge);
    for (int I = 0; I < 24; ++I)
    {
        const double A = Turn * I / 24.;
        Rivet(M, Band(A, .39, .16), Radial(A), I % 3 ? .57 : .88, Edge);
    }
    if (Grade(Helmet) >= 2)
        for (int I = 0; I < 24; ++I)
            Chase(M, [&](double U, double T, double H) {
                const double A = Turn * (I + .23 + T * .54) / 24.;
                return Band(A, .41 - .117 * U + .05 * sin(Turn * T), H);
            }, Edge, 7);
}

// Fit each course to the same padded jack. The close-set links run
// under the yoke. Scales hang from their top edge, overlapping the row
// below. The leather version has a reinforced, cross-laced opening.
void Jack(Mesh &M, const Piece &Armor, Finish Field, Finish Edge)
{
    const bool Mail = Armor.Is(TEXT("Chain Mail")), Scale = Armor.Is(TEXT("Scale Mail"));
    const int Rank = Grade(Armor);
    auto At = [](double A, double T, double H) {
        const double Rise = FMath::SmoothStep(-.14, .73, T), Neck = FMath::SmoothStep(.72, 1.04, T);
        const double X = 28.7 + 9.2 * Rise - 19.2 * Neck;
        const double Y = 25.4 + 6.1 * Rise - 16.2 * Neck;
        return V(-(X + H) * sin(A), 2.3 + 3.6 * Rise + (Y + H) * cos(A),
                 138.3 + 52.2 * T - (1.7 * cos(A) + 1.8 * cos(2. * A)) * sin(Pi * T));
    };
    const Finish Backing = Mail ? Blued.Shade(.51) : Scale ? Field.Shade(.39) : Field;
    auto QuiltAt = [&](double A, double T) {
        const double Seam = cos(20. * A) + cos(12. * Pi * T);
        const double Puff = Mail || Scale ? 0. : .61 * sqrt(.023 + Seam * Seam);
        return At(A, T, Puff);
    };
    const int Columns = Scale || Mail ? 80 : 160, Rows = Scale || Mail ? 16 : 48;
    M.Patch(Columns + 1, Rows + 1, [&](int I, int J) {
        const double A = Turn * I / Columns, T = double(J) / Rows;
        const V X = QuiltAt(A + .001, T) - QuiltAt(A - .001, T);
        const V Z = QuiltAt(A, T + .001) - QuiltAt(A, T - .001);
        const double Light = .73 + .27 * T + .17 * (QuiltAt(A, T) - At(A, T, 0.)).Size();
        return Mesh::PatchSample{QuiltAt(A, T), (X ^ Z).GetSafeNormal(1.e-18), Backing.Shade(Light)};
    });

    if (Mail)
    {
        // Alternate the lean of neighbouring courses. Change the pitch
        // at the ribs so the holes stay open even over the waist.
        for (int J = 0; J < 14; ++J)
        {
            const double T = .073 + .047 * J;
            const int Count = FMath::RoundToInt(23. + 5. * FMath::SmoothStep(.1, .63, T));
            for (int I = 0; I < Count; ++I)
            {
                const double A = (I + (J % 2) * .5 - Count * .5) * 3.16 / Count;
                const V X = (At(A + .003, T, 0.) - At(A - .003, T, 0.)).GetSafeNormal(1.e-18);
                const V Z = (At(A, T + .003, 0.) - At(A, T - .003, 0.)).GetSafeNormal(1.e-18);
                const V N = (X ^ Z).GetSafeNormal(1.e-18);
                const V Y = ((N ^ X) + N * (J % 2 ? .57 : -.57)).GetSafeNormal(1.e-18);
                const V C = At(A, T, 1.43);
                const Finish Metal = J < Rank && !(J % 3) ? Edge : J % 2 ? Field : Bright.Shade(.69);
                Cord(M, [&](double U) { return C + X * (1.77 * cos(Turn * U)) + Y * (2.02 * sin(Turn * U)); },
                     X ^ Y, 11, .38, Metal, 5);
            }
        }
    }
    else if (Scale)
    {
        for (int J = 0; J < 6; ++J)
            for (int I = -6; I <= 6; ++I)
            {
                const double Center = .244 * (I + .5 * (J % 2));
                auto Shingle = [&](double U, double T, double H) {
                    const double Corner = .063 * U * U * (1. - .8 * T);
                    const double Bow = 1.29 * (1. - U * U) + .48 * cos(2. * Pi * U);
                    const double Bevel = FMath::SmoothStep(.81, 1.06, FMath::Abs(U)) + 1. - FMath::SmoothStep(-.04, .14, T);
                    const double Lift = 2.01 - 2.7 * T + Bow + H - .62 * Bevel;
                    return At(Center + .119 * U, .02 + J * .112 + .175 * T + Corner, Lift);
                };
                M.Patch(13, 9, [&](int K, int L) {
                    const double U = K / 6. - 1., T = L / 8.;
                    const V D = Shingle(U + .001, T, 0.) - Shingle(U - .001, T, 0.);
                    const V Z = Shingle(U, T + .001, 0.) - Shingle(U, T - .001, 0.);
                    const bool Bevel = !K || K == 12 || !L;
                    const Finish Color = Bevel ? Blued : K == 6 ? Field.Shade(1.49) : Field;
                    return Mesh::PatchSample{Shingle(U, T, 0.), (D ^ Z).GetSafeNormal(1.e-18),
                                             Color.Shade(1.08 - .53 * T)};
                });
                if (J <= Rank && J % 2 == 0)
                    Cord(M, [&](double T) { return Shingle(T * 1.81 - .905, .098, .03); },
                         Up, 12, .19, Edge, 5);
            }
    }
    else
    {
        for (int S : {-1, 1})
        {
            auto Seam = [&](double U, double T, double H) {
                return At(.18 * S + .114 * U, T, 1.36 + H);
            };
            M.Patch(9, 29, [&](int I, int J) {
                const double U = I / 4. - 1., T = J / 36.;
                const V X = Seam(U + .002, T, 0.) - Seam(U - .002, T, 0.);
                const V Z = Seam(U, T + .002, 0.) - Seam(U, T - .002, 0.);
                const bool Lip = !I || I == 8;
                return Mesh::PatchSample{Seam(U, T, Lip ? -1.14 : .41), (X ^ Z).GetSafeNormal(1.e-18),
                                         Lip ? Hide : Field.Shade(.72)};
            });
            for (int I = 0; I < 19; ++I)
                Cord(M, [&](double T) { return Seam(.56 * S, .058 + .032 * (I + T * .67), .31 + .21 * sin(Pi * T)); },
                     Ahead, 3, .16, Thread, 5);
            for (int J = 0; J < 6; ++J)
            {
                const double Base = .107 + J * .091;
                Rivet(M, Seam(-.23 * S, Base, .44), Radial(.15 * S), 1.31, Rank ? Edge : Brass);
                if (J < 5)
                    Cord(M, [&](double T) {
                        return At(S * .155 * (1. - 2. * T), Base + .091 * T, 2.16 + (.86 + S * .48) * sin(T * Pi));
                    }, Ahead, 8, .4, Hide, 7);
            }
        }
    }
    // Scalloped leather facing conceals the riveted top course.
    for (int S : {-1, 1})
    {
        auto Yoke = [&](double U, double T, double H) {
            return At(S * (.012 + 1.62 * T), .68 + .076 * T - .087 * U * S + .043 * sin(T * Turn),
                      3.12 + .77 * (1. - U * U) + H);
        };
        M.Patch(11, 37, [&](int I, int J) {
            const double U = I / 5. - 1., T = J / 36.;
            const V X = Yoke(U + .001, T, 0.) - Yoke(U - .001, T, 0.);
            const V Z = Yoke(U, T + .001, 0.) - Yoke(U, T - .001, 0.);
            const bool Lip = !I || I == 10 || !J || J == 36;
            return Mesh::PatchSample{Yoke(U, T, Lip ? -2.96 : 0.), (X ^ Z).GetSafeNormal(1.e-18),
                                     Lip ? Black : I == 1 || I == 9 ? Edge : Scale || Mail ? Blued : Hide};
        });
        for (int I = 0; I < 6; ++I)
            Rivet(M, Yoke(0., .09 + .16 * I, .02), Radial(S * (.16 + .26 * I)), .92, Edge);
        for (int I = 0; I < Rank; ++I)
            Chase(M, [&](double U, double T, double H) {
                return Yoke(.35 * U + .24 * sin(T * Turn), .112 + .117 * T + I * .16, H);
            }, Edge, 9);
    }
}

// The articulated waist already stands well clear of the underlying
// doublet. Let the upper breast overlap its top edge, returning under it
// at the centre rather than closing the shell with a flat lid.
void Cuirass(Mesh &M, const Piece &Armor, Finish Field, Finish Edge)
{
    const int Rank = Grade(Armor);
    const bool Divine = Armor.Is(TEXT("Asprika"));
    // Each lame curls under the one above it. The return and bottom
    // bevel have their own normals. Broad flat lands between them catch
    // long reflections across the width of the breast.
    for (int K = 0; K < 3; ++K)
    {
        auto Waist = [K](double A, double T, double Lift) {
            const double Z = 140.2 + K * 7.05 + 10.1 * T;
            const double Point = 1.7 * cos(A) + 2.3 * cos(2. * A) + .41 * cos(4. * A);
            const double Radius = Lift + .88 * T + .25 * cos(8. * A);
            return V(-(31.7 + 2.65 * K + Radius) * sin(A),
                     2.3 + K * 1.29 + (28.2 + K * 1.94 + Radius) * cos(A), Z - Point);
        };
        const Finish Plate = K == 0 ? Blued : Field.Shade(.86 + .07 * K);
        M.Patch(81, 11, [&](int I, int J) {
            constexpr double Step[] = {.095, .01, -.01, .01, .054, .11, .14, .19, .31, .69, 1.};
            constexpr double Roll[] = {-3., -1., -.36, .02, .15, .14, -.04, -.1, 0., 0., -.16};
            const double A = Turn * I / 80.;
            const V U = Waist(A + .002, Step[J], Roll[J]) - Waist(A - .002, Step[J], Roll[J]);
            const int B = FMath::Min(10, J + 1), C = FMath::Max(0, J - 1);
            const V W = Waist(A, Step[B], Roll[B]) - Waist(A, Step[C], Roll[C]);
            const Finish Dye = J < 3 || J == 7 ? Black : J <= 5 ? Edge : Plate;
            return Mesh::PatchSample{Waist(A, Step[J], Roll[J]), (U ^ W).GetSafeNormal(), Dye};
        });
        for (int S : {-1, 1})
            for (double A : {.36, .93, 1.21})
                Rivet(M, Waist(A * S, .38, .04), Radial(A * S), .83, Edge);
        if (Rank >= 2)
            for (int S : {-1, 1})
                Chase(M, [&](double U, double T, double H) {
                    return Waist(S * (.04 + .82 * T), .31 + .16 * sin(Pi * T) - S * U * .059, H * .75);
                }, Edge);
    }
    auto Breast = [](double A, double T, double Lift) {
        const double Front = FMath::Max(0., cos(A)), S = sin(A);
        const double Vee = 5. * pow(Front, 6.) + 1.8 * cos(2. * A);
        const double Neck = FMath::SmoothStep(.56, 1.03, T);
        const double Height = 163. - Vee + T * (27. + Vee);
        const double Dome = sin(Pi * (.12 + .86 * T));
        const double Keel = 3.6 * pow(Front, 26.) + .49 * cos(A * 16.) * Front;
        const double X = 36. + 2.5 * Dome - 17.7 * Neck;
        const double Y = 30.3 + (2.3 + Keel) * Dome - 16.2 * Neck;
        return V(-(X + Lift) * S, 5.4 + (Y + Lift) * cos(A), Height);
    };
    M.Patch(97, 21, [&](int I, int J) {
        const double A = Turn * I / 96., T = J / 20.;
        const V U = Breast(A + .001, T, 0.) - Breast(A - .001, T, 0.);
        const V W = Breast(A, T + .001, 0.) - Breast(A, T - .001, 0.);
        return Mesh::PatchSample{Breast(A, T, 0.), (U ^ W).GetSafeNormal(), Field.Shade(.83 + .18 * T)};
    });
    M.Patch(97, 6, [&](int I, int J) {
        constexpr double Lip[] = {-3.7, -2.2, -.78, .06, .32, .0};
        constexpr double Height[] = {.032, -.014, -.019, .0, .027, .063};
        const double A = Turn * I / 96.;
        const V Start = Breast(A, Height[J], Lip[J]);
        const V U = Breast(A + .001, Height[J], Lip[J]) - Start;
        const int K = FMath::Min(5, J + 1), L = FMath::Max(0, J - 1);
        const V W = Breast(A, Height[K], Lip[K]) - Breast(A, Height[L], Lip[L]);
        return Mesh::PatchSample{Start, (U ^ W).GetSafeNormal(), J < 2 ? Black : Edge};
    });
    Cord(M, [&](double T) { return Breast(T * Turn, .088, .02); }, Up, 112, .29, Black);
    for (int I = -5; I <= 5; ++I)
    {
        const double A = I * .27;
        Rivet(M, Breast(A, .142, .04), Radial(A), .91, Edge);
    }
    // The forked bough of the travelling belt, forged into the breast.
    // Shorter leaves lie inside the arc of the taller outside feather.
    for (int S : {-1, 1})
    {
        for (int K = 0; K < 3; ++K)
        {
            auto Leaf = [&](double U, double T, double H) {
                const double A = S * (.012 + T * (1.12 - .26 * K));
                const double Height = .21 + K * .075 + .54 * T - .09 * sin(Pi * T) - .047 * U * S;
                return Breast(A, Height, H * 3.);
            };
            Chase(M, Leaf, Divine ? Blued : K == 1 ? Bright : Blued, 28);
            if (Rank > K)
                Chase(M, [&](double U, double T, double H) {
                    return Leaf(.18 * U, T, .16 * H + .148 * sin(Pi * T));
                }, Edge, 28);
        }
        if (Rank >= 3)
            for (int I = 0; I < Rank; ++I)
                Chase(M, [&](double U, double T, double H) {
                    const double A = S * (.04 + .13 * I + .22 * T + .031 * U);
                    return Breast(A, .51 + I * .068 + .173 * T, H);
                }, Edge);
    }
}
} // namespace Meadow::Harness

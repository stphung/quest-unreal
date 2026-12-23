#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "Bestiary.h"

namespace Meadow
{
using V = FVector;
// The guide hand, binding, and contact tracer all use this local spear axis.
inline const V LanceAxis(.29,0,1);
inline constexpr double LanceTip = 175;

struct Finish
{
    FLinearColor Color;
    float Roughness, Metal, Glow;

    Finish(uint32 RGB, float Rough = .82, float Metallic = 0, float Emission = .035)
        : Color(FLinearColor::FromSRGBColor(FColor(RGB >> 16, RGB >> 8, RGB, 255))), Roughness(Rough),
          Metal(Metallic), Glow(Emission)
    {
    }

    Finish Shade(float Factor) const
    {
        Finish Copy = *this;
        Copy.Color *= Factor;
        return Copy;
    }
};

// Build in centimeters. +X recedes into the scene and +Y goes screen right.
// Flat normals on scenery, smooth normals where the armor and shells catch light.
class Mesh
{
    bool Detailed;
    TArray<V> Points, Normals;
    TArray<int32> Indices;
    TArray<FVector2D> Surface, Emission, LocalXY, LocalZ;
    TArray<FColor> Colors;
    TArray<FProcMeshTangent> Tangents;

    void Vertex(V Point, V Normal, Finish Paint)
    {
        Points.Add(Point);
        Normals.Add(Normal);
        Surface.Emplace(Paint.Roughness, Paint.Metal);
        // Soft organic surfaces have a subdued, broad highlight. Keep sharp
        // reflections on bevels and polished metal.
        Emission.Emplace(Paint.Glow,
                         FMath::Lerp(.47f, .12f, FMath::Clamp((Paint.Roughness - .38f) * 2.f, 0.f, 1.f)));
        LocalXY.Emplace(Point.X, Point.Y);
        LocalZ.Emplace(Point.Z, Paint.Glow > .5 ? 0. : (Detailed ? 1. : .56) - .18 * Paint.Metal);
        if (Detailed && Paint.Glow < .5)
        {
            // Paint the cool undersides and the sun-facing edges into the
            // local albedo. The response to the stage lights stays dynamic.
            double Facing = Normal.Z * .88 + Normal.Y * .31 - Normal.X * .18;
            float Light = FMath::SmoothStep(-.12, .11, Facing);
            float Crest = FMath::SmoothStep(.48, .64, Facing);
            Paint.Color *= FMath::Lerp(FLinearColor(.49, .55, .79), FLinearColor(1.04, 1.04, 1), Light);
            Paint.Color *= 1 + (.26f + .36f * Paint.Metal) * Crest;
        }
        Colors.Add(Paint.Color.ToFColor(false));
        V Tangent, Axis;
        Normal.FindBestAxisVectors(Tangent, Axis);
        Tangents.Emplace(Tangent, false);
    }

  public:
    explicit Mesh(bool HighDetail = true) : Detailed(HighDetail)
    {
    }

    void Tri(V A, V B, V C, Finish Paint, V Face = V::ZeroVector)
    {
        V N = ((C - A) ^ (B - A)).GetSafeNormal();
        if (N.IsNearlyZero())
            return;
        if ((Face | N) < 0)
        {
            Swap(B, C);
            N = -N;
        }
        const int I = Points.Num();
        Vertex(A, N, Paint);
        Vertex(B, N, Paint);
        Vertex(C, N, Paint);
        Indices.Append({I, I + 1, I + 2});
    }

    void Quad(V A, V B, V C, V D, Finish Paint, V Face = V::ZeroVector)
    {
        Tri(A, B, C, Paint, Face);
        Tri(A, C, D, Paint, Face);
    }

    // A,D follow +X and A,B follow +Y. Adjacent patches share
    // normals and edge colors, including across two different soils.
    template <typename ColorAt> void Turf(V A, V B, V C, V D, ColorAt Paint)
    {
        const int Base = Points.Num();
        for (V P : {A, B, C, D})
            Vertex(P, V::UpVector, Paint(P));
        Indices.Append({Base, Base+1, Base+2, Base, Base+2, Base+3});
    }

    // A depth-tested plane for soft lights or contact occlusion.
    void Glow(V P, V U, V W, Finish Paint)
    {
        int Base = Points.Num();
        for (int J : {-1, 1})
            for (int I : {-1, 1})
            {
                Vertex(P + U * I + W * J, V(-1, 0, 0), Paint);
                Surface.Last() = FVector2D(I, J);
            }
        Indices.Append({Base, Base + 1, Base + 2, Base + 2, Base + 1, Base + 3});
    }

    // Four vertices across a fading band. The outside lands on the
    // moving tip. The narrow bright edge tapers into a cool inner wash.
    void TrailRow(V Outer, V Width, float Gain, bool Start)
    {
        const int Base = Points.Num();
        auto Band = [&](double T, uint32 Color, double Factor) {
            Vertex(Outer - Width * T, V(-1, 0, 0), Finish(Color, 1, 0, Factor * Gain));
            Surface.Last() = FVector2D::ZeroVector;
        };
        Band(0, 0xc8f2ff, 0);
        Band(.047, 0xb6e1ff, 1.75);
        Band(.18, 0x85ceff, .69);
        Band(1, 0x446fac, 0);
        if (!Start)
            for (int I = Base; I < Base + 3; ++I)
                Indices.Append({I-4, I-3, I, I, I-3, I+1});
    }

    // Clip a moving object against a contained pool by guiding only the
    // parts under its lip into the opening. Submerged points stay under the
    // opaque water, clear of the planks and sides even on a long tail.
    int32 FirstVertex() const { return Points.Num(); }
#if !UE_BUILD_SHIPPING
    TConstArrayView<V> VerticesSince(int32 Start) const
    {
        return TConstArrayView<V>(Points).RightChop(Start);
    }
#endif
    void Immerse(int32 Start, V Pool, double Radius)
    {
        for (int32 I = Start; I < Points.Num(); ++I)
        {
            V &Point = Points[I];
            const double Height = Point.Z - Pool.Z;
            if (Height > 27.)
                continue;
            const V Radial(Point.X - Pool.X, Point.Y - Pool.Y, 0.);
            const double Span = Radius + 48. * FMath::SmoothStep(7., 27., Height);
            if (Radial.SizeSquared() > Span * Span)
                Point = Pool + Radial.GetSafeNormal() * Span + V(0, 0, Height);
            Point.Z = FMath::Max(Point.Z, Pool.Z - 12.);
        }
    }

    void GroundShade(double X, double Y, double Width, double Depth, float Opacity)
    {
        Glow(V(X, Y, 0), V(Width, 0, 0), V(0, Depth, 0), Finish(0x100d1d, 1, 0, Opacity));
    }

    // One indexed surface for scenery with both a painted colour field and
    // smooth normals. U cross V gives the outward normal. A row may end in
    // one apex, so omit the collapsed triangles along that edge.
    struct PatchSample
    {
        V Position, Normal;
        Finish Paint;
    };
    template <typename SampleAt> void Patch(int Columns, int Rows, SampleAt Sample)
    {
        for (int J = 0; J < Rows; ++J)
            for (int I = 0; I < Columns; ++I)
            {
                const PatchSample S = Sample(I, J);
                Vertex(S.Position, S.Normal, S.Paint);
                if (I && J)
                {
                    const int D = Points.Num() - 1, C = D - 1, B = D - Columns, A = B - 1;
                    Indices.Append({A, C, B});
                    if (Points[C] != Points[D])
                        Indices.Append({C, D, B});
                }
            }
    }

    // A continuous normal field keeps the folds rounded through the hem.
    template <typename Shape> void Cloth(Shape Point, int Width, int Height, Finish Dye)
    {
        int Base = Points.Num();
        for (int J = 0; J <= Height; J++)
            for (int I = 0; I <= Width; I++)
            {
                auto U = Point(I + .1, J) - Point(I - .1, J);
                auto W = Point(I, J + .1) - Point(I, J - .1);
                auto N = (W ^ U).GetSafeNormal();
                Vertex(Point(I, J), (N + V(-.55, 0, 0)).GetSafeNormal(),
                       Dye.Shade((.66 + .39 * cos(I * .59 + .7 * sin(J * .23))) * (1 - .24 * J / Height)));
                if (I && J)
                {
                    int D = Points.Num() - 1, C = D - 1, B = D - Width - 1, A = B - 1;
                    Indices.Append({A, B, C, B, D, C});
                }
            }
    }

    // Share the curved surface's vertices between strips. The caps have their
    // own normals, preserving the crisp cut edge of a cuff or helmet brim.
    struct Section
    {
        V Center;
        double Width, Depth;
    };
    void Loft(std::initializer_list<Section> Sections, Finish Paint, int Sides = 14, bool AlongY = false,
              double Pleat = 0)
    {
        const int Count = Sections.size();
        const int Steps = Count == 2 ? 1 : 5;
        Sides = FMath::Max(32, 3 * Sides);
        auto At = [&](int Idx) { return Sections.begin()[FMath::Clamp(Idx, 0, Count - 1)]; };
        auto Profile = [&](double T) {
            int I = FMath::Clamp(int(T), 0, Count - 2);
            Section A = At(I - 1), B = At(I), C = At(I + 1), D = At(I + 2);
            auto Smooth = [T, I](auto P, auto Q, auto R, auto S) {
                return FMath::CubicInterp(Q, (R - P) * .42, R, (S - Q) * .42, T - I);
            };
            return Section{Smooth(A.Center, B.Center, C.Center, D.Center),
                           Smooth(A.Width, B.Width, C.Width, D.Width),
                           Smooth(A.Depth, B.Depth, C.Depth, D.Depth)};
        };
        auto Ring = [&](const Section &S, double A) {
            double Radius = 1 + Pleat * cos(5 * A);
            double X = S.Width * Radius * cos(A), Y = S.Depth * Radius * sin(A);
            return S.Center + (AlongY ? V(X, 0, Y) : V(X, Y, 0));
        };
        for (int J = 0; J <= (Count - 1) * Steps; J++)
        {
            double T = double(J) / Steps;
            Section Mid = Profile(T), Before = Profile(T - .002), After = Profile(T + .002);
            int Start = Points.Num();
            for (int I = 0; I < Sides; I++)
            {
                double Angle = UE_DOUBLE_PI * 2 * I / Sides;
                V U = Ring(Mid, Angle + .002) - Ring(Mid, Angle - .002);
                V W = Ring(After, Angle) - Ring(Before, Angle);
                V Normal = (U ^ W).GetSafeNormal();
                Vertex(Ring(Mid, Angle), AlongY ? -Normal : Normal, Paint);
                if (J)
                {
                    int C = Start + I, D = Start + (I + 1) % Sides, A = C - Sides, B = D - Sides;
                    if (AlongY)
                        Indices.Append({A, B, C, C, B, D});
                    else
                        Indices.Append({A, C, B, C, D, B});
                }
            }
        }
        for (int I = 0; I < Sides; I++)
        {
            V N = AlongY ? V(0, 1, 0) : V(0, 0, 1);
            double Angle = UE_DOUBLE_PI * 2 * I / Sides, Next = UE_DOUBLE_PI * 2 * (I + 1) / Sides;
            Section Start = At(0), End = At(Count - 1);
            Tri(Start.Center, Ring(Start, Angle), Ring(Start, Next), Paint, -N);
            Tri(End.Center, Ring(End, Angle), Ring(End, Next), Paint, N);
        }
    }

    template <typename Height> void Hills(Height Z)
    {
        // Keep every road boundary on the grid, and use the actual height
        // gradient at each vertex for a smooth horizon and grazing shadows.
        constexpr int Density = 4, Columns = 84 * Density + 1;
        constexpr double Cell = 42. / Density;
        for (int I = -26 * Density; I <= 62 * Density; I++)
        {
            double X = Cell * I;
            for (int J = -42 * Density; J <= 42 * Density; J++)
            {
                double Y = Cell * J;
                V N(Z(X - 1, Y) - Z(X + 1, Y), Z(X, Y - 1) - Z(X, Y + 1), 2);
                Finish Grass(X < -190 ? 0x40782e : X > 510 ? 0x4c9839 : 0x60903b);
                Finish Paint = X >= -212 && X < 126 ? Finish(0x927352) : Grass;
                Vertex(V(X, Y, Z(X, Y) - 3), N.GetSafeNormal(),
                       Paint.Shade(.96 + .044 * sin(X * .03 + Y * .021) + .032 * cos(Y * .06)));
                if (I > -26 * Density && J > -42 * Density)
                {
                    int D = Points.Num() - 1, C = D - 1, B = D - Columns, A = B - 1;
                    Indices.Append({A, B, C, C, B, D});
                }
            }
        }
    }

    void Block(V P, V R, Finish Paint, FRotator Rotation = FRotator::ZeroRotator)
    {
        V Axis[] = {Rotation.RotateVector(V(R.X, 0, 0)), Rotation.RotateVector(V(0, R.Y, 0)),
                    Rotation.RotateVector(V(0, 0, R.Z))};
        for (int I = 0; I < 3; I++)
        {
            V U = Axis[(I + 1) % 3], W = Axis[(I + 2) % 3];
            for (int S : {-1, 1})
            {
                V N = S * Axis[I], A = P + N;
                Quad(A - U - W, A + U - W, A + U + W, A - U + W, Paint, N);
            }
        }
    }

    // Tapered quadratic swept around a constant binormal for horns and claws.
    void HornCurve(V A, V Bend, V End, double Radius, Finish Dye)
    {
        V Side = ((Bend - A) ^ (End - Bend)).GetSafeNormal();
        if (Side.IsNearlyZero())
        {
            Stem(A, End, Radius, 0, Dye);
            return;
        }
        constexpr int Rings = 14, Sides = 20;
        int Base = Points.Num();
        for (int J = 0; J <= Rings; J++)
        {
            double T = double(J) / Rings;
            V P = FMath::Lerp(A, Bend, T), Q = FMath::Lerp(Bend, End, T);
            V Mid = FMath::Lerp(P, Q, T), Axis = (Q - P).GetSafeNormal(), W = Axis ^ Side;
            for (int I = 0; I < Sides; I++)
            {
                double Angle = UE_DOUBLE_PI * 2 * I / Sides;
                V Out = Side * cos(Angle) + W * sin(Angle);
                Vertex(Mid + Out * Radius * (1 - T),
                       (Out + Axis * (Radius / (End - A).Length())).GetSafeNormal(),
                       Dye.Shade(.69 + .97 * T));
                if (J)
                {
                    int C = Base + J * Sides + I, D = Base + J * Sides + (I + 1) % Sides;
                    Indices.Append({C - Sides, C, D - Sides, D - Sides, C, D});
                }
            }
        }
    }

    void Stem(V A, V B, double R, double Tip, Finish Paint, int Sides = 8)
    {
        const V N = (B - A).GetSafeNormal();
        if (N.IsZero())
            return;
        V U, W;
        N.FindBestAxisVectors(U, W);
        if (Detailed)
        {
            // Analytic normals follow the taper of the limb.
            Sides = FMath::Max(Sides * 2, FMath::Clamp(int(FMath::Max(R, Tip) * 2), 10, 36));
            int Base = Points.Num();
            for (int I = 0; I < Sides; I++)
            {
                double Angle = 2 * UE_DOUBLE_PI * I / Sides;
                V Radial = U * cos(Angle) + W * sin(Angle);
                V Normal = (Radial + N * ((R - Tip) / (B - A).Length())).GetSafeNormal();
                Vertex(A + Radial * R, Normal, Paint);
                Vertex(B + Radial * Tip, Normal, Paint);
                int L = Base + I * 2, Next = Base + ((I + 1) % Sides) * 2;
                if (((U ^ W) | N) > 0)
                    Indices.Append({L, L + 1, Next, Next, L + 1, Next + 1});
                else
                    Indices.Append({L, Next, L + 1, Next, Next + 1, L + 1});
            }
            for (int I = 0; I < Sides; I++)
            {
                int L = Base + I * 2, Next = Base + ((I + 1) % Sides) * 2;
                Tri(A, Points[L], Points[Next], Paint, -N);
                Tri(B, Points[L + 1], Points[Next + 1], Paint, N);
            }
            return;
        }
        V Last = U;
        for (int I = 1; I <= Sides; I++)
        {
            double T = 2 * UE_DOUBLE_PI * I / Sides;
            const V Next = U * cos(T) + W * sin(T);
            Quad(A + Last * R, B + Last * Tip, B + Next * Tip, A + Next * R, Paint, Last + Next);
            Tri(A, A + Last * R, A + Next * R, Paint, -N);
            Tri(B, B + Last * Tip, B + Next * Tip, Paint, N);
            Last = Next;
        }
    }

    void Oval(V P, V R, Finish Paint, int Sides = 9, bool Smooth = false, double Tilt = 0)
    {
        if (Detailed)
        {
            Smooth = true;
            Sides = FMath::Max(Sides * 2, FMath::Clamp(int(R.GetMax() * 1.65), 12, 40));
        }
        const int Rings = (Sides + 1) / 2;
        const FQuat Rot(V::ForwardVector, Tilt);
        auto Unit = [&](int I, int J) {
            const double A = UE_DOUBLE_PI * (2. * I + (J % 2 ? .45 : 0)) / Sides;
            const double B = UE_DOUBLE_PI * (double(J) / Rings - .5);
            return V(cos(A) * cos(B), sin(A) * cos(B), sin(B));
        };
        if (Smooth && Sides > 0)
        {
            // Each smooth corner depends only on its latitude and longitude.
            // Keep the closing longitude and pole samples for identical
            // tangent frames, even when two positions appear to coincide.
            const int Start = Points.Num();
            const int Stride = Sides + 1;
            for (int J = 0; J <= Rings; ++J)
                for (int I = 0; I <= Sides; ++I)
                {
                    const V U = Unit(I, J);
                    Vertex(P + Rot.RotateVector(U * R), Rot.RotateVector((U / R).GetSafeNormal()), Paint);
                    if (J && I)
                    {
                        const int A = Start + (J - 1) * Stride + I - 1;
                        Indices.Append({A, A + Stride + 1, A + 1, A, A + Stride, A + Stride + 1});
                    }
                }
            return;
        }
        // Flat faces need separate per-triangle normals.
        for (int J = 0; J < Rings; J++)
            for (int I = 0; I < Sides; I++)
            {
                const V Coords[] = {Unit(I, J), Unit(I + 1, J), Unit(I + 1, J + 1), Unit(I, J + 1)};
                V Q[4];
                for (int K = 0; K < 4; K++)
                    Q[K] = P + Rot.RotateVector(Coords[K] * R);
                Quad(Q[0], Q[1], Q[2], Q[3], Paint, Q[0] + Q[2] - 2 * P);
            }
    }

    void Apply(UProceduralMeshComponent *Component, UMaterialInterface *Material)
    {
        Component->CreateMeshSection(0, Points, Indices, Normals, Surface, Emission, LocalXY, LocalZ, Colors,
                                     Tangents, false);
        Component->SetMaterial(0, Material);
    }
};

void Backdrop(Mesh &Ground, Mesh &Vista, Mesh &Dust, Mesh &Mist, int Z, int Sub, bool Fishing, bool Dungeon,
              uint32 Hue, const FString &Destination);
void Portcullis(Mesh &M);
void Cloister(Mesh &Stone, Mesh &Mist, int Variant);
// Both the upright on the dock and Rowan's hand use this resting pole.
inline const V RodSocket(-32, -80, 113);
inline const FQuat DockAngle = FRotator(0., 0., 112.).Quaternion();
V Rod(Mesh &M, double Load = 0, double Crank = 0);
void CastLine(Mesh &M, V Tip, double Time, double Tension, double Reach, double Trail);
void Landscape(Mesh &Ground, Mesh &Vista, Mesh &Pollen);
struct Piece
{
    FString Model, Rarity;
    bool operator==(const Piece &) const = default;
    double BladeEnd() const
    {
        return Is(TEXT("Spear")) ? LanceTip : Is(TEXT("Greatsword")) ? 157
               : Is(TEXT("Dagger")) ? 72 : Worn() ? 128 : 94;
    }
    bool Worn() const
    {
        return !Model.IsEmpty();
    }
    bool Is(const TCHAR *Type) const
    {
        return Model == Type;
    }
};
struct Outfit
{
    Piece Weapon, Armor, Helmet, Gloves, Boots, Amulet, Ring;
    bool operator==(const Outfit &) const = default;
};
struct Traveler
{
    Mesh Legs, Chest, Arm, Shoulder, Vambrace, RightGlove, LeftGlove, Weapon, Cape, OffHand, Headgear,
        RearBoot, LeadBoot, RearShin, LeadShin;
    explicit Traveler(const Outfit &Gear);
};
void ContactPoints(Mesh &M, const Bestiary::Form &Shape, UPoseableMeshComponent *Rig);
} // namespace Meadow

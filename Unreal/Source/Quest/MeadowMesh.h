#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "Bestiary.h"
#include "Grain.h"

namespace Meadow
{
using V = FVector;
// The guide hand, binding, and contact tracer all use this local spear axis.
inline const V LanceAxis(.29,0,1);
inline constexpr double LanceTip = 175;
// Palm centres in cm. Leave room for the rear gauntlet to turn on the grip.
inline constexpr double SwordPommel = -22.;
inline constexpr double GreatswordPommel = -37.;
inline constexpr double PommelRise = 6.;
inline constexpr double GreatswordLip = GreatswordPommel + PommelRise;
inline constexpr double GreatswordSpacing = 21.;
inline constexpr double MinGreatswordSpacing = 18.;

struct Finish
{
    FLinearColor Color;
    float Roughness, Metal, Glow;
    Grain Kind = Grain::Painted;
    float RepeatScale = 1;

    Finish(uint32 RGB, float Rough = .82, float Metallic = 0, float Emission = .035)
        : Color(FLinearColor::FromSRGBColor(FColor(RGB >> 16, RGB >> 8, RGB, 255))), Roughness(Rough),
          Metal(Metallic), Glow(Emission)
    {
    }

    Finish(Grain Material, uint32 RGB, float Rough = -1, float Metallic = -1, float Emission = 0)
        : Finish(RGB, Rough < 0 ? Profile(Material).Roughness : Rough,
                 Metallic < 0 ? Profile(Material).Metal : Metallic, Emission)
    {
        Kind = Material;
    }

    Finish As(Grain Material) const
    {
        Finish Copy = *this;
        Copy.Kind = Material;
        Copy.Roughness = Profile(Material).Roughness;
        Copy.Metal = Profile(Material).Metal;
        Copy.RepeatScale = 1;
        return Copy;
    }

    // Keep the original dye and glow. Pressure rubs the nap smooth, without
    // changing the colour of a border or the shape of the underlying panel.
    Finish Woven(Grain Material, float Scale = 1, float Wear = 0) const
    {
        checkf(Profile(Material).Nap > 0, TEXT("Expected a named textile finish"));
        check(FMath::IsFinite(Scale) && Scale > 0 && Wear >= 0 && Wear <= 1);
        Finish Copy = As(Material);
        Copy.RepeatScale = Scale;
        Copy.Roughness -= .10f * Wear;
        return Copy;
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
#if !UE_BUILD_SHIPPING
    friend struct Miniature;
#endif
    friend class Handwear;
  public:
    // Keep these in step with flame.ush. Torch is also the default for Puff.
    enum class Fuel : uint8 { Torch, Wick, Wood };

  private:
    struct Flame
    {
        V Root, HalfWidth, Rise;
        Fuel Kind;
        float Seed, Strength;
        FLinearColor Dye;
    };
    struct BiasStrip
    {
        int32 First, Columns, Rows;
        bool Closed;
    };
    TArray<BiasStrip> Strips;
    TArray<Flame> Flames;
    bool Detailed;
    TArray<V> Points, Normals;
    TArray<int32> Indices;
    TArray<FVector2D> Surface, Emission, LocalXY, LocalZ;
    TArray<FColor> Colors;
    TArray<FProcMeshTangent> Tangents;

    int32 CopyVertex(const Mesh &From, int32 I)
    {
        Normals.Add(From.Normals[I]);
        Surface.Add(From.Surface[I]);
        Emission.Add(From.Emission[I]);
        LocalXY.Add(From.LocalXY[I]);
        LocalZ.Add(From.LocalZ[I]);
        Colors.Add(From.Colors[I]);
        Tangents.Add(From.Tangents[I]);
        return Points.Add(From.Points[I]);
    }

    void Vertex(V Point, V Normal, Finish Paint)
    {
        Points.Add(Point);
        Normals.Add(Normal);
        Surface.Emplace(Paint.Roughness, Paint.Metal);
        // UV1.y is a negative tile width for a named material. Positive
        // values remain the authored specular level on older meshes.
        const bool Named = Paint.Kind != Grain::Painted;
        Emission.Emplace(Paint.Glow, Named ? -Profile(Paint.Kind).RepeatCm * Paint.RepeatScale :
                         FMath::Lerp(.47f, .12f, FMath::Clamp((Paint.Roughness - .38f) * 2.f, 0.f, 1.f)));
        LocalXY.Emplace(Point.X, Point.Y);
        LocalZ.Emplace(Point.Z, Named ? 1. : Paint.Glow > .5 ? 0. : (Detailed ? 1. : .56) - .18 * Paint.Metal);
        if (Detailed && Sunlit && Paint.Glow < .5)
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
        Colors.Last().A = uint8(Paint.Kind);
        V Tangent, Axis;
        Normal.FindBestAxisVectors(Tangent, Axis);
        Tangents.Emplace(Tangent, false);
    }

  public:
    // What turns every way, such as a hand, takes no painted light.
    bool Sunlit = true;
    // Keep the specified stem sides on faceted scenery, even for stone and metal.
    bool KeepFacets = false;
    // Playable scenery carries metal and wood grain onto the cut faces.
    // The discovery sequence retains its original end treatment.
    bool FinishCuts = false;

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
        // Keep the dye blend continuous, the array slice constant.
        const Finish Underfoot = Paint(A);
        Vertex(A, V::UpVector, Underfoot);
        for (V P : {B, C, D})
        {
            Finish Corner = Paint(P);
            Corner.Kind = Underfoot.Kind;
            Vertex(P, V::UpVector, Corner);
        }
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

    // One puff of smoke or dust, as thick as Body.
    void Puff(V P, V U, V W, FLinearColor Dye, float Body, float Key, Fuel Kind = Fuel::Torch, bool Tinted = false)
    {
        Finish Paint(0xffffff, 1.f, 0.f, Body);
        Paint.Color = Dye;
        const int Base = Points.Num();
        Glow(P, U, W, Paint);
        for (int32 I = Base; I < Points.Num(); ++I)
        {
            Emission[I].Y = Key;
            LocalXY[I] = FVector2D(static_cast<uint8>(Kind), Tinted ? 1. : 0.);
        }
    }

    // Collect the translucent cards separately from the coals, metal or
    // haze they travel with. Root is the fuel surface, Rise includes tip
    // clearance, and HalfWidth includes the space for the flame to lean.
    void Burn(V Root, V HalfWidth, V Rise, Fuel Kind, float Seed, float Strength = 1.f, FLinearColor Dye = FLinearColor::White)
    {
        Flames.Add({Root, HalfWidth, Rise, Kind, Seed, Strength, Dye});
    }

    // One leaf of thrown water on any four corners, each with a place on the pattern
    // and a thickness of its own. The third and fourth lie beyond the first two.
    void Veil(const V (&P)[4], const FVector2D (&Coord)[4], const float (&Body)[4], FLinearColor Dye, float Key)
    {
        const int Base = Points.Num();
        for (int I = 0; I < 4; ++I)
        {
            Finish Paint(0xffffff, 1.f, 0.f, Body[I]);
            Paint.Color = Dye;
            Vertex(P[I], V(-1, 0, 0), Paint);
            Surface.Last() = Coord[I];
            Emission.Last().Y = Key;
        }
        Indices.Append({Base, Base + 1, Base + 2, Base + 2, Base + 1, Base + 3});
    }

    // A strip that a shader can light from one end to the other. The first
    // coordinate is the distance along the whole line and the second runs
    // from edge to edge.
    void Ribbon(V A, V B, V SideA, V SideB, double From, double To, Finish Paint)
    {
        const int Base = Points.Num();
        for (int J : {0, 1})
            for (int I : {-1, 1})
            {
                Vertex(J ? B + SideB * I : A + SideA * I, V::UpVector, Paint);
                Surface.Last() = FVector2D(J ? To : From, I);
            }
        Indices.Append({Base, Base + 1, Base + 2, Base + 2, Base + 1, Base + 3});
    }

    // The moving parts and lamps of a finished room, which alone still need the
    // Haven material. Whole triangles, with any fixed corners. The rest stays here.
    Mesh TakeAnimated()
    {
        return TakeTriangles([&](int32 I) { return LocalZ[I].Y <= -100. || Emission[I].X > .5; });
    }

    // Keep complete triangles in each section. Shared edge points appear in
    // both, and the optional source indices let a deforming mesh refit them.
    template <typename Select> Mesh TakeTriangles(Select Selected, TArray<int32> *Source = nullptr)
    {
        Mesh Still(Detailed), Moving(Detailed);
        TArray<int32> Fixed, Live;
        Fixed.Init(INDEX_NONE, Points.Num());
        Live.Init(INDEX_NONE, Points.Num());
        if (Source)
        {
            Source[0].Reset();
            Source[1].Reset();
        }
        for (int32 I = 0; I + 2 < Indices.Num(); I += 3)
        {
            const bool Moves = Selected(Indices[I]) || Selected(Indices[I + 1]) || Selected(Indices[I + 2]);
            Mesh &Part = Moves ? Moving : Still;
            for (int32 K = I; K < I + 3; ++K)
            {
                int32 &New = (Moves ? Live : Fixed)[Indices[K]];
                if (New == INDEX_NONE)
                {
                    New = Part.CopyVertex(*this, Indices[K]);
                    if (Source)
                        Source[Moves ? 1 : 0].Add(Indices[K]);
                }
                Part.Indices.Add(New);
            }
        }
        *this = MoveTemp(Still);
        return Moving;
    }

    // One piece of a surface that light washes over, from one distance to the
    // next.
    void Shell(V A, V B, V C, V D, double From, double To, Finish Paint)
    {
        const int Base = Points.Num();
        for (const auto &[P, Far] : {TPair<V, double>{A, From}, {B, From}, {C, To}, {D, To}})
        {
            Vertex(P, V::UpVector, Paint);
            Surface.Last() = FVector2D(Far, 0.);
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
    TConstArrayView<int32> Triangles() const { return Indices; }
    int32 FirstVertex() const { return Points.Num(); }
    TConstArrayView<V> VerticesSince(int32 Start) const
    {
        return TConstArrayView<V>(Points).RightChop(Start);
    }
    // Haven buildings are modelled small enough to fit on a table.
    void ScaleFinish(int32 First, double Scale)
    {
        for (int32 I = First; I < Points.Num(); ++I)
            if (Emission[I].Y < 0.)
                Emission[I].Y *= Scale;
    }

    void AlongTimber(int32 First, V Axis)
    {
        AlongGrain(First, Axis);
    }

    // Orient the rest coordinates, never the vertices. Use on static panels
    // and bindings. Wind-driven sheets retain their original phase coordinates.
    void AlongGrain(int32 First, V Axis)
    {
        Axis.Normalize();
        V U, W;
        Axis.FindBestAxisVectors(U, W);
        Pattern(First, [&](int32, V P) { return V(P | U, P | W, P | Axis); });
    }

    // A sheet can be rebuilt from a different pose each frame. Project
    // the grain on its unbent pattern and retain any wind or stir weight.
    template <typename RestAt> void Pattern(int32 First, RestAt RestPoint)
    {
        for (int32 I = First; I < Points.Num(); ++I)
        {
            const V P = RestPoint(I - First, Points[I]);
            LocalXY[I] = FVector2D(P.X, P.Y);
            LocalZ[I].X = P.Z;
        }
    }

    // Lay a bias strip out flat. Average arc lengths across the whole patch
    // so a tuck doesn't pinch one row of yarn into the next. The ends meet
    // on a whole repeat. No extra corner or change to the skinning order.
    void WrapGrain(int32 First, int Columns, int Rows, bool ClosedRoll = false)
    {
        check(Points.Num() - First == Columns * Rows && Columns > 1 && Rows > 1);
        Strips.Add({First, Columns, Rows, ClosedRoll});
        Unroll(Strips.Last());
    }

    // Cut the panels to the dressed size once, before animation. The
    // shoulder and calf fittings can halve their circumference. A later
    // bend must carry this pattern with it, just like the imported shirt.
    void FitWeave()
    {
        for (int32 I = 0; I < Points.Num(); ++I)
        {
            const Grain Kind = Grain(Colors[I].A);
            if (Kind == Grain::MilledWool || Kind == Grain::CutVelvet)
            {
                LocalXY[I] = FVector2D(Points[I]);
                LocalZ[I].X = Points[I].Z;
            }
        }
        for (const BiasStrip &Strip : Strips)
            Unroll(Strip);
    }

  private:
    void Unroll(const BiasStrip &Strip)
    {
        const auto [First, Columns, Rows, ClosedRoll] = Strip;
        const double Tile = -Emission[First].Y;
        check(Tile > 0. && Profile(Grain(Colors[First].A)).Nap > 0);
        using Lengths = TArray<double, TInlineAllocator<100>>;
        Lengths Around, Across;
        Around.SetNumZeroed(Columns);
        Across.SetNumZeroed(Rows);
        for (int J = 0; J < Rows; ++J)
            for (int I = 0; I < Columns; ++I)
            {
                const int K = First + J * Columns + I;
                if (I)
                    Around[I] += V::Distance(Points[K], Points[K - 1]) / Rows;
                if (J)
                    Across[J] += V::Distance(Points[K], Points[K - Columns]) / Columns;
            }
        auto Measure = [Tile](Lengths &LengthsCm, bool Loop) {
            for (int I = 1; I < LengthsCm.Num(); ++I)
                LengthsCm[I] += LengthsCm[I - 1];
            if (Loop && LengthsCm.Last() > 0.)
            {
                const double Scale = Tile * FMath::Max(1, FMath::RoundToInt(LengthsCm.Last() / Tile)) / LengthsCm.Last();
                for (double &Length : LengthsCm)
                    Length *= Scale;
            }
        };
        Measure(Around, true);
        Measure(Across, ClosedRoll);
        for (int K = 0; K < Columns * Rows; ++K)
        {
            LocalXY[First + K] = FVector2D(0., Across[K / Columns]);
            LocalZ[First + K].X = Around[K % Columns];
        }
    }

  public:

    // Only explicitly weighted vegetation responds to wind. Use the spare
    // negative range of the local paint amount on the landscape material.
    // Overlapping strokes share the strongest bend at their junction.
    void Breeze(int32 First, double RootZ, double Height, double AmplitudeCm = 5.)
    {
        if (FMath::IsNearlyZero(Height) || AmplitudeCm <= 0.)
            return;
        for (int32 I = First; I < Points.Num(); ++I)
        {
            const double T = FMath::Clamp((Points[I].Z - RootZ) / Height, 0., 1.);
            LocalZ[I].Y = FMath::Min(LocalZ[I].Y, -1. - AmplitudeCm * T * T);
        }
    }

    // How a part of a building moves. Reach tells how far each point may go, up
    // to 24 cm. Only the material of the Haven knows these. See Tools/stir.ush.
    enum class EStir : uint8 { Flag = 1, Drape, Fire, Leaves, Hanging, Pulse, Lightning };
    template <typename Far> void Stir(int32 First, EStir Kind, Far Reach)
    {
        for (int32 I = First; I < Points.Num(); ++I)
            LocalZ[I].Y = -100. * int(Kind) - 4. * FMath::Clamp(double(Reach(Points[I])), 0., 24.);
    }

    // Take the movement out again.
    void Rest(int32 First)
    {
        for (int32 I = First; I < Points.Num(); ++I)
            if (LocalZ[I].Y <= -100.)
                LocalZ[I].Y = .56;
    }

    // Change the colour and the light of finished work, by place.
    template <typename Tone> void Retouch(int32 First, Tone Change)
    {
        for (int32 I = First; I < Points.Num(); ++I)
        {
            FLinearColor Dye = Colors[I].ReinterpretAsLinear();
            float Glow = Emission[I].X;
            Change(Points[I], Dye, Glow);
            Dye.A = Colors[I].A / 255.f;
            Colors[I] = Dye.ToFColor(false);
            Emission[I].X = Glow;
        }
    }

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

    // Forge both temple fittings from the same pattern. Reverse winding
    // on the far side and keep the grain in the die's local coordinates.
    template <typename Pattern> void Pair(Pattern Draw)
    {
        Draw();
        const int32 First = Points.Num(), Start = Indices.Num();
        Draw();
        for (int32 I = First; I < Points.Num(); ++I)
        {
            Points[I].X *= -1;
            Normals[I].X *= -1;
            V Tangent, Axis;
            Normals[I].FindBestAxisVectors(Tangent, Axis);
            Tangents[I] = FProcMeshTangent(Tangent, false);
        }
        for (int32 I = Start; I < Indices.Num(); I += 3)
            Swap(Indices[I + 1], Indices[I + 2]);
    }

    // Carry finished work onto another figure. The warp moves each point and
    // its local slope turns the normal and tangent with the surface. Paint and
    // rest coordinates stay behind, so the grain keeps its place in the cloth.
    template <typename Warp> void Reshape(Warp Fit, int32 First = 0, int32 End = MAX_int32)
    {
        constexpr double Step = .04;
        const int32 Stop = FMath::Min(End, Points.Num());
        for (int32 I = First; I < Stop; ++I)
        {
            const V P = Points[I], Q = Fit(P), N = Normals[I];
            const V U = Fit(P + V(Step, 0, 0)) - Q, W = Fit(P + V(0, Step, 0)) - Q, H = Fit(P + V(0, 0, Step)) - Q;
            const V Turned = (W ^ H) * N.X + (H ^ U) * N.Y + (U ^ W) * N.Z;
            Points[I] = Q;
            Normals[I] = Turned.GetSafeNormal(1.e-24);
            V Tangent, Axis;
            Normals[I].FindBestAxisVectors(Tangent, Axis);
            Tangents[I] = FProcMeshTangent(Tangent, false);
        }
    }

    // Only what lies between two heights, for something that is made piece by piece.
    Mesh Between(double Low, double High) const
    {
        Mesh Out = *this;
        Out.Indices.Reset();
        for (int32 I = 0; I + 2 < Indices.Num(); I += 3)
            if (const double Z = (Points[Indices[I]].Z + Points[Indices[I + 1]].Z + Points[Indices[I + 2]].Z) / 3.; Z >= Low && Z < High)
                Out.Indices.Append({Indices[I], Indices[I + 1], Indices[I + 2]});
        return Out;
    }
    // Add finished work to this mesh, so that both take one draw.
    void Append(const Mesh &Other)
    {
        const int32 Base = Points.Num();
        for (auto Strip : Other.Strips)
        {
            Strip.First += Base;
            Strips.Add(Strip);
        }
        Flames.Append(Other.Flames);
        Points.Append(Other.Points);
        Normals.Append(Other.Normals);
        Surface.Append(Other.Surface);
        Emission.Append(Other.Emission);
        LocalXY.Append(Other.LocalXY);
        LocalZ.Append(Other.LocalZ);
        Colors.Append(Other.Colors);
        Tangents.Append(Other.Tangents);
        Indices.Reserve(Indices.Num() + Other.Indices.Num());
        for (int32 Index : Other.Indices)
            Indices.Add(Base + Index);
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
    template <typename SampleAt, typename RestAt = std::nullptr_t>
    void Patch(int Columns, int Rows, SampleAt Sample, RestAt Rest = nullptr)
    {
        const int Start = Indices.Num();
        const int First = Points.Num();
        // Keep the original grid coordinates at a seam, including corners
        // duplicated below for a different finish on the same surface.
        auto MapCorner = [&](int Source) {
            if constexpr (!std::is_same_v<RestAt, std::nullptr_t>)
            {
                const V P = Rest(Source % Columns, Source / Columns, Points.Last(), Grain(Colors.Last().A));
                LocalXY.Last() = FVector2D(P.X, P.Y);
                LocalZ.Last().X = P.Z;
            }
        };
        bool Mixed = false;
        for (int J = 0; J < Rows; ++J)
            for (int I = 0; I < Columns; ++I)
            {
                const PatchSample S = Sample(I, J);
                Vertex(S.Position, S.Normal, S.Paint);
                MapCorner(Points.Num() - 1 - First);
                Mixed |= Colors.Last().A != Colors[First].A;
                if (I && J)
                {
                    const int D = Points.Num() - 1, C = D - 1, B = D - Columns, A = B - 1;
                    // A scallop or vane may close along either axis.
                    if (Points[A] != Points[B] && Points[A] != Points[C] && Points[B] != Points[C])
                        Indices.Append({A, C, B});
                    if (Points[C] != Points[D] && Points[B] != Points[D] && Points[B] != Points[C])
                        Indices.Append({C, D, B});
                }
            }
        if (!Mixed)
            return;
        // A band of gold bordering steel can share normals and colour,
        // but never interpolate through unrelated texture slices. Split
        // just the minority corner at a material boundary.
        for (int I = Start; I < Indices.Num(); I += 3)
        {
            const int A = Indices[I], B = Indices[I + 1], C = Indices[I + 2];
            const int Use = Colors[B].A == Colors[C].A ? B : A;
            for (int J = I; J < I + 3; ++J)
            {
                const int K = Indices[J];
                if (Colors[K].A == Colors[Use].A)
                    continue;
                Indices[J] = Points.Num();
                Points.Add(V(Points[K]));
                Normals.Add(V(Normals[K]));
                Tangents.Add(FProcMeshTangent(Tangents[K]));
                Colors.Add(FColor(Colors[K]));
                Colors.Last().A = Colors[Use].A;
                // A smooth leather panel and a raw edge can share their dye.
                // Keep each finish's local polish on its own side of the seam.
                const Grain Source = Grain(Colors[K].A), Target = Grain(Colors[Use].A);
                const auto From = Profile(Source), To = Profile(Target);
                const bool Hide = (Source == Grain::Leather || Source == Grain::Rawhide) &&
                                  (Target == Grain::Leather || Target == Grain::Rawhide);
                const bool Boundary = Hide || From.Nap > 0 || To.Nap > 0 || From.Metal > .5f || To.Metal > .5f;
                Surface.Add(FVector2D(Boundary ? Surface[Use] : Surface[K]));
                Emission.Add(FVector2D(Emission[K].X, Emission[Use].Y));
                LocalXY.Add(FVector2D(LocalXY[K]));
                LocalZ.Add(FVector2D(LocalZ[K]));
                MapCorner(K - First);
            }
        }
    }

    // A continuous normal field keeps the folds rounded through the hem.
    template <typename Shape> void Cloth(Shape Point, int Width, int Height, Finish Dye)
    {
        checkf(Profile(Dye.Kind).Nap > 0, TEXT("Cloth cannot fall back to paint or a non-textile finish"));
        Sheet(Point, Width, Height, Dye);
    }

    template <typename Shape> void Sheet(Shape Point, int Width, int Height, Finish Dye)
    {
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
                // The last rings on a glove seam or visor taper to a
                // fraction of a centimeter. Keep the tiny cross product.
                V Normal = (U ^ W).GetSafeNormal(1.e-18);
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

    // Adaptive meadow grid. Keep the worn road dense and widen the
    // spacing as the hills recede. Adjacent slopes share smooth normals.
    template <typename Height> void Hills(Height Z)
    {
        const Finish Wheel(Grain::Soil, 0x967148), Road(0xb39868), Clay(0x826139), Grass(0x697f40),
                     Sunward(0x9fa755), Hollow(0x375f49), Heather(0x627d6b);
        // Sample each knoll just once on arrival. Reuse the adjacent
        // elevations for normals, accounting for the change in cell size.
        // The opening camera pulls back past the near bank. Keep the road
        // grid in place and extend the level grass towards it in wider cells.
        constexpr int Foreground = 6, Width = 172 + Foreground, Rows = 193;
        auto Depth = [](int I) {
            I -= Foreground;
            if (I < 0)
                return I * 48. - 384.;
            return I <= 85 ? I * 12. - 384. : 636. + (I - 85) * 24.;
        };
        auto Lateral = [](int J) { return (J - 96) * 16.8; };
        TArray<double> Elevation;
        Elevation.Reserve(Width * Rows);
        for (int J = 0; J < Rows; ++J)
            for (int I = 0; I < Width; ++I)
                Elevation.Add(Z(Depth(I), Lateral(J)));
        auto At = [&](int I, int J) { return Elevation[J * Width + I]; };
        Patch(Width, Rows, [&](int I, int J) -> PatchSample {
            const double X = Depth(I), Y = Lateral(J), H = At(I, J);
            const int L = FMath::Max(I - 1, 0), R = FMath::Min(I + 1, Width - 1);
            const int A = FMath::Max(J - 1, 0), B = FMath::Min(J + 1, Rows - 1);
            const V N((At(L, J) - At(R, J)) / (Depth(R) - Depth(L)),
                      (At(I, A) - At(I, B)) / (Lateral(B) - Lateral(A)), 1.);
            const double Bend = X + 9. * sin(.013 * Y) + 11. * cos(.024 * Y + X * .01);
            const double Verge = FMath::SmoothStep(92., 158., FMath::Abs(Bend + 23.));
            const double Track = FMath::SmoothStep(1., 22., FMath::Abs(FMath::Abs(Bend + 11.) - 58.));
            const double Light = .46 + .17 * sin(.006 * X + .011 * Y + .014 * H) +
                                 .19 * cos(.012 * X - .004 * Y) + .11 * sin(.026 * X + .003 * Y);
            Finish Dye = Wheel;
            auto Fade = [&](Finish To, double T) {
                Dye.Color = FMath::Lerp(Dye.Color, To.Color, float(FMath::Clamp(T, 0., 1.)));
            };
            Fade(Road, Track * (.56 + Light * .39));
            Fade(Clay, FMath::SmoothStep(62., 133., FMath::Abs(Bend + 22.)));
            Fade(Grass, Verge);
            // Keep wheel ruts and the exposed shoulder on the earth layer.
            if (Verge > .62)
                Dye = Dye.As(Grain::Grass);
            Fade(Hollow, Verge * (1. - Light) * .84);
            Fade(Sunward, Verge * Light * FMath::SmoothStep(168., 584., X) * .81);
            Fade(Heather, .76 * FMath::SmoothStep(1150., 2520., X));
            const double Dapple = .93 + .05 * sin(.013 * X + Y * .031) + .043 * cos(.024 * Y - .026 * X);
            const double Frame = 1. - .46 * FMath::SmoothStep(115., 261., -X)
                                     - .24 * FMath::SmoothStep(274., 558., FMath::Abs(Y)) *
                                               (1. - FMath::SmoothStep(123., 490., X));
            return {V(X, Y, H - 3.), N.GetSafeNormal(), Dye.Shade(Dapple * Frame)};
        });
    }

    void Block(V P, V R, Finish Paint, FRotator Rotation = FRotator::ZeroRotator)
    {
        const int32 First = FirstVertex();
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
        if (Paint.Kind == Grain::Wood)
            AlongTimber(First, Axis[R.X > R.Y && R.X > R.Z ? 0 : R.Y > R.Z ? 1 : 2]);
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

    void Stem(V A, V B, double R, double Tip, Finish Paint, int Sides = 8, bool Smooth = false)
    {
        const V N = (B - A).GetSafeNormal();
        if (N.IsZero())
            return;
        V U, W;
        N.FindBestAxisVectors(U, W);
        const int32 First = FirstVertex();
        const bool Axial = Paint.Kind == Grain::Cord || Paint.Kind == Grain::Braid ||
                           (FinishCuts && Paint.Kind == Grain::Wood);
        const bool Turned = !KeepFacets && Sides >= 8 && FMath::Max(R, Tip) >= 11. &&
            (Paint.Kind == Grain::Stone || Paint.Kind == Grain::Steel || Paint.Kind == Grain::Iron ||
             Paint.Kind == Grain::Bronze || Paint.Kind == Grain::Gold || Paint.Kind == Grain::WornSteel);
        if (Detailed || Turned || Smooth)
        {
            // Static scenery can share the analytic normals without increasing
            // the specified silhouette cost of every pin, rod and collar.
            if (Turned)
                Sides = FMath::Max(Sides, 44);
            else if (Detailed)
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
            if (Axial)
                AlongGrain(First, N);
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
        if (Axial)
            AlongGrain(First, N);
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
            // Keep the longitude seam and tangent samples. Only one half
            // of a quad has area at the poles of a rivet or rounded cuff.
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
                        if (J > 1)
                            Indices.Append({A, A + Stride + 1, A + 1});
                        if (J < Rings)
                            Indices.Append({A, A + Stride, A + Stride + 1});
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

    void Apply(UProceduralMeshComponent *Component, UMaterialInterface *Material, UMaterialInterface *Fire = nullptr)
    {
        ApplySection(Component, Material, 0);
        if (!Flames.IsEmpty() && Fire)
        {
            Mesh Cards(false);
            for (const Flame &F : Flames)
                Cards.Puff(F.Root + F.Rise * .46, F.HalfWidth, F.Rise * .5, F.Dye, F.Strength, F.Seed, F.Kind, F.Dye != FLinearColor::White);
            Cards.ApplySection(Component, Fire, 1);
        }
        else if (Component->GetNumSections() > 1 && !Component->GetProcMeshSection(1)->ProcVertexBuffer.IsEmpty())
            Component->ClearMeshSection(1);
    }

  private:
    void ApplySection(UProceduralMeshComponent *Component, UMaterialInterface *Material, int32 Section)
    {
        Component->CreateMeshSection(Section, Points, Indices, Normals, Surface, Emission, LocalXY, LocalZ, Colors,
                                     Tangents, false);
        Component->SetMaterial(Section, Material);
    }
};

// Mesh order in NS_Crystals. The last mesh is the detailed cut for large roots.
enum class CrystalCut : uint8 { Expanse, Reach, Wound, Unravel, Mirror, Root, LargeRoot };
struct CrystalField
{
    CrystalCut Cut = CrystalCut::Expanse;
    TArray<FVector4> Sources;
    int32 Count = 0;

    void Add(CrystalCut Kind, FRandomStream &Stream, V Base, double Height, int Side)
    {
        check(!Count || Cut == Kind);
        Cut = Kind;
        const int32 Pieces = Cut == CrystalCut::Root ? 51 : Cut == CrystalCut::Mirror ? 15 : 7;
        const int32 Draws = Cut == CrystalCut::Root ? 3 : Cut == CrystalCut::Mirror ? 5 : 6;
        const uint32 Seed = Stream.GetCurrentSeed();
        // Niagara's float array keeps both halves of the seed exact.
        Sources.Emplace(Base, Height);
        Sources.Emplace(Seed & 65535, Seed >> 16, Side, 0.);
        Count += Pieces;
        for (int32 I = 0; I < Pieces * Draws; ++I)
            Stream.GetUnsignedInt();
    }
};

// One school, flock or ring can share the scene with weather. The banks
// have separate seeds because the reef between them uses the same stream.
enum class FlockKind : uint8 { None, Birds, Shoal, Pages };
struct FlockCue
{
    FlockKind Kind = FlockKind::None;
    int32 FirstSeed = 0, SecondSeed = 0;
    int32 Count() const
    {
        return Kind == FlockKind::Birds ? 7 : Kind == FlockKind::Shoal ? 28 : Kind == FlockKind::Pages ? 15 : 0;
    }
};

// The scenery seed at the first particle starts Niagara. Values match drift.ush.
enum class DriftLayer : uint8 { Cave, Forest, Dungeon, Reef, Flurry, Loom, Reach, None };
struct DriftCue
{
    DriftLayer Layer = DriftLayer::None;
    int32 Seed = 0;
    // The second layer is another flurry or the Loom's long glints.
    int32 FirstCount = 0, SecondCount = 0;
    FLinearColor First = FLinearColor::White, Second = FLinearColor::White;
    int32 Shards = 0;
    V Shuttle = V::ZeroVector;
    FLinearColor ShardColor = FLinearColor::White;
    TArray<int32> ReachSlots = {};
    CrystalField Crystals = {};
    FlockCue Flock = {};
    int32 ShoreCount = 0;
    FLinearColor Firefly = FLinearColor::White;

    static DriftCue Reach(FRandomStream &Stream, Finish Stone, Finish Seam);

    static FLinearColor Paint(Finish Dye)
    {
        // Match the scenery's linear vertex bytes. The opaque particle
        // material uses alpha for the strength of its emitted light.
        FLinearColor Color = Dye.Color.ToFColor(false).ReinterpretAsLinear();
        Color.A = Dye.Glow;
        return Color;
    }
};
// The light around the sun goes into Sun when there is one. It hangs much nearer than
// the sun does, so another camera has to move it.
DriftCue Backdrop(Mesh &Ground, Mesh &Vista, Mesh &Mist, int Z, int Sub, bool Fishing, bool Dungeon,
                  uint32 Hue, const FString &Destination, Mesh *Sun = nullptr);
void Portcullis(Mesh &M);
void Cloister(Mesh &Stone, Mesh &Mist, int Variant);
// Both the upright on the dock and Rowan's hand use this resting pole.
inline const V RodSocket(-32, -80, 113);
inline const FQuat DockAngle = FRotator(0., 0., 112.).Quaternion();
V Rod(Mesh &M, double Load = 0, double Crank = 0);
void CastLine(Mesh &M, V Tip, double Time, double Tension, double Reach, double Trail);
void Landscape(Mesh &Ground, Mesh &Vista);
struct Piece
{
    FString Model, Rarity;
    bool operator==(const Piece &) const = default;
    bool OneHandedBlade() const
    {
        return !Worn() || Is(TEXT("Dagger")) || Is(TEXT("Sword"));
    }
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
// The two heroes a player can choose. Every piece of equipment is cut on
// Rowan and then fitted to the figure that wears it.
enum class Figure : uint8 { Rowan, Aspen };
struct Outfit
{
    Piece Weapon, Armor, Helmet, Gloves, Boots, Amulet, Ring;
    bool HoodDown = false; // A resting cloth pose with the head uncovered.
    Figure Body = Figure::Rowan;
    int Ascension = 0; // Feathers at each temple, one for every Ascension.
    bool operator==(const Outfit &) const = default;
};
class Tunic;
struct Traveler
{
    Mesh Legs, Chest, Arm, Shoulder, Vambrace, Weapon, Cape, OffHand, Headgear,
        RearBoot, LeadBoot, RearShin, LeadShin;
    TSharedPtr<Tunic> Skirt;
    // The departure film keeps the long sleeves that its own fists close.
    explicit Traveler(const Outfit &Gear, bool Filmed = false);

  private:
    void Fit(const Outfit &Gear, bool Filmed);
    void FitWeapon(const Piece &Item, double Palm);
};
void ContactPoints(Mesh &M, const Bestiary::Form &Shape, USkeletalMeshComponent *Rig);
} // namespace Meadow

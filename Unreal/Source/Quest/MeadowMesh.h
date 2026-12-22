#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"

namespace Meadow
{
using V = FVector;

struct Finish
{
    FLinearColor Color;
    float Roughness, Metal, Glow;

    Finish(uint32 RGB, float Rough = .82, float Metallic = 0, float Emission = .24)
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
    TArray<V> Points, Normals;
    TArray<int32> Indices;
    TArray<FVector2D> Surface, Emission;
    TArray<FColor> Colors;
    TArray<FProcMeshTangent> Tangents;

    void Vertex(V Point, V Normal, Finish Paint)
    {
        Points.Add(Point);
        Normals.Add(Normal);
        Surface.Emplace(Paint.Roughness, Paint.Metal);
        Emission.Emplace(Paint.Glow, 0);
        Colors.Add(Paint.Color.ToFColor(false));
        V Tangent, Axis;
        Normal.FindBestAxisVectors(Tangent, Axis);
        Tangents.Emplace(Tangent, false);
    }

  public:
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

    void Stem(V A, V B, double R, double Tip, Finish Paint, int Sides = 8)
    {
        const V N = (B - A).GetSafeNormal();
        if (N.IsZero())
            return;
        V U, W;
        N.FindBestAxisVectors(U, W);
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
        const int Rings = (Sides + 1) / 2;
        const FQuat Rot(V::ForwardVector, Tilt);
        auto Unit = [&](int I, int J) {
            const double A = UE_DOUBLE_PI * (2. * I + (J % 2 ? .45 : 0)) / Sides;
            const double B = UE_DOUBLE_PI * (double(J) / Rings - .5);
            return V(cos(A) * cos(B), sin(A) * cos(B), sin(B));
        };
        for (int J = 0; J < Rings; J++)
            for (int I = 0; I < Sides; I++)
            {
                const V Coords[] = {Unit(I, J), Unit(I + 1, J), Unit(I + 1, J + 1), Unit(I, J + 1)};
                if (!Smooth)
                {
                    V Q[4];
                    for (int K = 0; K < 4; K++)
                        Q[K] = P + Rot.RotateVector(Coords[K] * R);
                    Quad(Q[0], Q[1], Q[2], Q[3], Paint, Q[0] + Q[2] - 2 * P);
                }
                else
                {
                    int Base = Points.Num();
                    for (V U : Coords)
                        Vertex(P + Rot.RotateVector(U * R), Rot.RotateVector((U / R).GetSafeNormal()), Paint);
                    Indices.Append({Base, Base + 2, Base + 1, Base, Base + 3, Base + 2});
                }
            }
    }

    void Apply(UProceduralMeshComponent *Component, UMaterialInterface *Material)
    {
        Component->CreateMeshSection(0, Points, Indices, Normals, Surface, Emission, {}, {}, Colors, Tangents,
                                     false);
        Component->SetMaterial(0, Material);
    }
};

void Landscape(Mesh &Ground, Mesh &Vista, Mesh &Pollen);
void Knight(Mesh &Body, Mesh &Sword, Mesh &Scarf);
void Creature(Mesh &M, const FString &Name, bool Boss);
}

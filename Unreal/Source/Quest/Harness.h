#pragma once

#include "MeadowMesh.h"

namespace Meadow::Harness
{
// All dimensions are in the same rest space as the underlying garment.
// Apply the entire assembly to the wearer's pattern in Traveler::Fit.
void Scarf(Mesh &M, Finish Wine, Finish Shadow, bool Armored);
void Cuff(Mesh &M, V Wrist, const Piece &Gloves, Finish Metal, Finish Edge);
void Stay(Mesh &M, TFunctionRef<V(double, double)> Sleeve, bool Padded, Finish Leather, Finish Trim);
void ShoeClasp(Mesh &M, TFunctionRef<V(double, double)> Strap, Finish Trim);
void Belt(Mesh &M, bool Strong, Finish Leather, Finish Trim);
void Baldric(Mesh &M, Finish Leather, bool Fitted);
void Pauldron(Mesh &M, const Piece &Armor, Finish Field, Finish Edge);
void Jack(Mesh &M, const Piece &Armor, Finish Field, Finish Edge);
void Cuirass(Mesh &M, const Piece &Armor, Finish Field, Finish Edge);

// Last is the grid line shared with the next band. Keep the original
// tint and normal on both sides but let each alloy keep its own polish.
enum class StripAxis { Rows, Columns };
struct Strip
{
    int Last;
    Finish Surface;
};

template <typename SampleAt>
void Inlay(Mesh &M, StripAxis Direction, int Length, std::initializer_list<Strip> Pattern, SampleAt Sample)
{
    const bool Rows = Direction == StripAxis::Rows;
    int Start = 0;
    for (const Strip &Band : Pattern)
    {
        const int Width = Band.Last - Start;
        check(Width > 0);
        M.Patch(1 + (Rows ? Length : Width), 1 + (Rows ? Width : Length), [&](int I, int J) {
            auto S = Sample(I + (Rows ? 0 : Start), J + (Rows ? Start : 0));
            const auto Dye = S.Paint.Color;
            S.Paint = Band.Surface;
            S.Paint.Color = Dye;
            return S;
        });
        Start = Band.Last;
    }
}

// A binding may close across the end of a panel. Keep each column
// in the original rest grid even when the two ends differ.
template <typename SampleAt>
void PanelRows(Mesh &M, int First, int Last, std::initializer_list<Strip> Pattern, SampleAt Sample)
{
    check(Last > First);
    Inlay(M, StripAxis::Columns, Last - First, Pattern, [&](int I, int J) { return Sample(I, J + First); });
}

void Ventail(Mesh &M, TFunctionRef<V(double, double, double)> Plate, Finish Steel, Finish Dark);
void Brow(Mesh &M, const Piece &Helmet, Finish Edge);
void Langets(Mesh &M, const Piece &Weapon, Finish Edge);
} // namespace Meadow::Harness

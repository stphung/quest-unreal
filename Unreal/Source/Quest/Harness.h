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
void Ventail(Mesh &M, TFunctionRef<V(double, double, double)> Plate, Finish Steel, Finish Dark);
void Brow(Mesh &M, const Piece &Helmet, Finish Edge);
void Langets(Mesh &M, const Piece &Weapon, Finish Edge);
} // namespace Meadow::Harness

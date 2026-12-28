#pragma once

// A small sword along the diagonal. Both poses start at pixel (0, 0).
// Distances along and across the blade are in the same 36-unit drawing.
namespace QuestPointer
{
#if !UE_BUILD_SHIPPING
bool CheckShapes();
#endif

inline unsigned Paint(double X, double Y, bool Over)
{
    constexpr unsigned Ink = 0x111421, Light = 0xfffbe3, Gold = 0xffc558, Bronze = 0x9c5225;
    const double Along = X + Y, Across = X > Y ? X - Y : Y - X;
    const bool Lit = X > Y;

    // A cut stone in the guard. Its four points open out on a target.
    const double DX = X > 21 ? X - 21 : 21 - X, DY = Y > 21 ? Y - 21 : 21 - Y;
    const double Stone = DX + DY;
    if (Stone <= (Over ? 10 : 7))
    {
        if (Stone > (Over ? 7.5 : 5))
            return Ink;
        if (Stone > (Over ? 5.5 : 3))
            return Gold;
        return Y < 20 ? Light : Over ? 0x2bf7dd : 0x3995ba;
    }
    if (Along > 42)
    {
        // Wrapped grip and diamond pommel.
        const double End = Along > 59 ? Along - 59 : 59 - Along;
        if (End <= 6 && Across <= 6)
            return End > 3 || Across > 3 ? Ink : Lit ? Light : Gold;
        if (Along < 57 && Across <= 5)
            return Across > 2.5 ? Ink : Along < 51 ? Bronze : Gold;
    }
    const double Span = Over ? 21 : 16;
    if (Across < Span && Along >= 32 - Across * .22 && Along <= 43 - Across * .22)
    {
        const double Band = Along + Across * .22;
        return Across > Span - 2.5 || Band < 34 || Band > 41 ? Ink : Band < 36 ? Light : Band < 39 ? Gold : Bronze;
    }
    if (Along > 36 || Across > 9 || Across > Along * .46 + 1)
        return 0;
    if (Across > 6.5 || Across > Along * .46 - 1.8)
        return Ink;
    if (Across > 5 || Across < 1)
        return Light;
    return Over ? (Lit ? 0xaffff3 : 0x10acb4) : (Lit ? 0xffedaf : 0xc98937);
}
} // namespace QuestPointer

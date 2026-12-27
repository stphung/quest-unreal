#pragma once

#include <cmath>
#include <limits>

namespace Meadow::ArmStudy
{
// Keep the first invalid sample and its frame, even if the next pose is sound.
inline bool Worse(double Now, double Previous)
{
    return std::isfinite(Previous) && (!std::isfinite(Now) || Now > Previous);
}

// The worst of one measure over the whole exercise, and when it was.
struct Worst
{
    double Value = 0.;
    int Frame = 0;
    void Take(double Now, int At)
    {
        if (Worse(Now, Value))
        {
            Value = Now;
            Frame = At;
        }
    }
};

inline double RibDepth(double X, double Y, double Z, double Size)
{
    if (!std::isfinite(X) || !std::isfinite(Y) || !std::isfinite(Z) || !std::isfinite(Size) || Size <= 0.)
        return std::numeric_limits<double>::quiet_NaN();
    if (Z >= 178.)
        return 0.;
    const double Across = X / (26. * Size);
    const double Ahead = (Y - 3.) / (20. * Size);
    return 26. * Size * (1. - std::sqrt(Across * Across + Ahead * Ahead));
}
} // namespace Meadow::ArmStudy

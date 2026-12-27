#pragma once

#include "Anatomy.h"
#include <limits>

namespace Meadow::ArmStudy
{
// The forearm twist bone sits at the wrist. A bent hand can move the grip
// well off that line without changing the plane of the elbow.
template <class Arm, class Position>
double Wrung(const Arm &A, const Position &At, const Anatomy::Vec &Skin)
{
    using namespace Anatomy;
    const Vec Elbow = At(A.Lower), Upper = Elbow - At(A.Upper), Forearm = At(A.Twist) - Elbow;
    const double ArmLength = Length(Upper), ForeLength = Length(Forearm), SkinLength = Length(Skin);
    if (!std::isfinite(ArmLength) || !std::isfinite(ForeLength) || !std::isfinite(SkinLength) || !std::isfinite(A.Fold))
        return std::numeric_limits<double>::quiet_NaN();
    if (ArmLength < .01 || ForeLength < .01 || SkinLength < .01)
        return 180.;
    const Vec Way = Unit(Upper), Bend = Cross(Way, Unit(Forearm));
    // A nearly straight arm has no reliable plane to compare.
    return Length(Bend) > .35 ? Between(About(Way, A.Fold * Pi / 180.)(Skin), Bend) * 180. / Pi : 0.;
}
} // namespace Meadow::ArmStudy

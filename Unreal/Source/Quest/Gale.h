#pragma once
#include "CoreMinimal.h"
#include "GameplayAssets.h"

class USkeletalMesh;
namespace Gale
{
bool PrepareShot(int Chapter, QuestAssets::TRequest<USkeletalMesh> &Creature);
}

// Shared by the playable encounter's water mesh, boat and Niagara spray.
struct FGaleSwell
{
    double T;
    double Size;
    double Center;
    double Leap;
    int Chapter;
    double Aside = 0., Torn = 0.; // Where the body is, and how much it tears the water up.
    // Two crossing swells with shorter ripples. Particles, the skiff
    // and the bow wave all sample this same moving waterline.
    double Tide(double X, double Y) const
    {
        const double Sea =
            sin(.0187 * X + .0068 * Y + T * 1.93) + .58 * sin(.0112 * X - .015 * Y + T * 1.57) +
            .33 * cos(.041 * X + .026 * Y + 4.71 * T) + .18 * sin(.091 * X + .012 * Y + T * 3.25);
        const double D = FMath::Sqrt(X * X + FMath::Square(.63 * (Y - Center)));
        const double Wake = Leap * FMath::Max(.0, 1. - D / 663) * sin(D * .047 - T * 8.);
        return Size * Sea + Wake * 21;
    }
};

#pragma once

#include "Beats.h"
#include "Reel.h"

// The five cores, the last one, the Gateway and a new rank of the guild play in the
// halls themselves, with the people that they are about. A Level Sequence has the camera and the time of each,
// and Descent.cpp plays the rest along with it.
namespace Descent
{
class FReel
{
  public:
    // Gets the sequence of this scene ready and lets go of any other. Zero of the
    // sequence is the shaft, on the floor of the hall that the scene begins in.
    void Follow(UWorld *World, EScene Kind, const FVector &Shaft);
    // The time that the scene was written with, at this second. The same without a sequence.
    double Story(double Now) const { return Guide.Story(Now); }
    // The camera at this second. False when there is no sequence for it.
    bool See(double Now, Cinema::Lens &Out) const { return Guide.See(Now, Out); }
    // Where the sequence of a scene is, or nothing when the scene has none.
    static const TCHAR *Path(EScene Kind);
    // The marks that a scene needs, with the times that it was written with.
    static Cinema::Script Written(EScene Kind);

  private:
    EScene Shown = EScene::None;
    Cinema::Guide Guide{Written(EScene::None)};
};
} // namespace Descent

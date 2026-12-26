#pragma once

#include "RegionOpens.h"
#include "ProceduralMeshComponent.h"
#include "QuestLandscape.h"

namespace Cinema::Far
{
// Keep each room in the same coordinates as the playable landscape. All the
// pieces are built once. Cuts only choose which of them to show.
struct Room
{
    Mesh Ground{false}, Vista{false}, Dust{false}, Mist{false};
    TArray<UProceduralMeshComponent *> Parts;

    void Draft(int Zone, int Sub, Meadow::Country::MovingParts *Moving = nullptr)
    {
        if (!Meadow::Country::Build(Ground, Vista, Dust, Mist, Zone, Sub, Moving))
            Meadow::Backdrop(Ground, Vista, Dust, Mist, Zone, Sub, false, false, 0, TEXT(""));
    }
    void Raise(Set &Stage)
    {
        using Paint = Set::EPaint;
        Parts.Add(Stage.Put(Ground, Paint::Solid, true, FTransform::Identity));
        Parts.Add(Stage.Put(Vista, Paint::Solid, false, FTransform::Identity));
        Parts.Add(Stage.Put(Dust, Paint::Living, false, FTransform::Identity));
        Parts.Add(Stage.Put(Mist, Paint::Glow, false, FTransform::Identity));
    }
    void Show(bool On)
    {
        for (auto *Part : Parts)
            Part->SetVisibility(On);
    }
};

constexpr double StepAt = 16.84, Tread = .415;
constexpr double FirstNote = 10.54, Beat = .325, Quiet = 16.08, Return = 17.28;
void Procession(TArray<int16> &Out, double Seconds);
void Lament(TArray<int16> &Out, double Seconds);
} // namespace Cinema::Far

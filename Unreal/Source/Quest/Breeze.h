#pragma once

#include "CoreMinimal.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace Meadow
{
// Wind follows the presentation clock, which can stop, jump, or run
// ahead of game time during a gust. Retain the last submitted sample.
struct FBreezeClock
{
    float Earlier = 0.f, Latest = 0.f;
    uint64 Frame = MAX_uint64;
    bool Continuous = false;

    float Previous(float Seconds, bool Cut = false, uint64 Now = GFrameCounter)
    {
        if (Now != Frame)
        {
            Continuous = Frame != MAX_uint64 && Now == Frame + 1;
            Earlier = Latest;
            Frame = Now;
        }
        Latest = Seconds;
        // Repeated evaluations during the same frame keep the same origin.
        // Treat a rewind or a long skip as a cut, never as a gust.
        Continuous &= !Cut && Seconds >= Earlier && Seconds - Earlier <= .5f;
        return Continuous ? Earlier : Seconds;
    }

    void Set(UMaterialInstanceDynamic *Coat, float Seconds, bool Cut = false)
    {
        Coat->SetScalarParameterValue(TEXT("PreviousBreezeSeconds"), Previous(Seconds, Cut));
        Coat->SetScalarParameterValue(TEXT("BreezeSeconds"), Seconds);
    }
};

// A film can sample different clocks for growing scenery, fire and
// streamers. Only watch Vision instances, after the scene dresses them.
struct FSceneWind
{
    struct FSample
    {
        TWeakObjectPtr<UMaterialInstanceDynamic> Coat;
        FBreezeClock Clock;
    };
    TArray<FSample> Samples;

    void Update(bool Cut = false)
    {
        for (auto &Sample : Samples)
            if (auto *Coat = Sample.Coat.Get())
            {
                const float Seconds = Coat->K2_GetScalarParameterValue(TEXT("BreezeSeconds"));
                Coat->SetScalarParameterValue(TEXT("PreviousBreezeSeconds"), Sample.Clock.Previous(Seconds, Cut));
            }
    }
};
}

#pragma once

#include "CoreMinimal.h"
#include "Features/IModularFeatures.h"
#include "Misc/ScopeLock.h"

// Only the project-local UE adapter registers this interface. A missing
// plugin or unsuccessful initialization leaves the regular TSR path intact.
struct FQuestXeSS : IModularFeature
{
    static FName Name() { return TEXT("QuestXeSS"); }

    static FQuestXeSS *Find()
    {
        auto &Features = IModularFeatures::Get();
        return Features.GetModularFeatureImplementationCount(Name()) == 1 ?
            static_cast<FQuestXeSS *>(Features.GetModularFeatureImplementation(Name(), 0)) : nullptr;
    }

    // Populated from the SDK before registration on the game thread.
    float Fractions[7]{};

    float ScreenPercentage(int Mode) const
    {
        if (Mode < 0 || Mode >= int(UE_ARRAY_COUNT(Fractions)))
            return 0.f;
        const float Ratio = Fractions[Mode];
        return FMath::IsFinite(Ratio) && Ratio > 0.f && Ratio <= 1.f ? Ratio * 100.f : 0.f;
    }

    struct FExecution
    {
        FIntPoint Input = FIntPoint::ZeroValue;
        FIntPoint Output = FIntPoint::ZeroValue;
        uint64 Completed = 0, Failed = 0, Resets = 0;
        int Mode = INDEX_NONE;
    };

    FExecution Read()
    {
        FScopeLock Lock(&Guard);
        return State;
    }

    // Called in the Intel UE adapter when the SDK returns, on the RHI thread.
    void Record(bool Success, int Mode, FIntPoint Input, FIntPoint Output, bool CameraCut)
    {
        FScopeLock Lock(&Guard);
        if (!Success)
        {
            ++State.Failed;
            return;
        }
        State.Input = Input;
        State.Output = Output;
        State.Mode = Mode;
        if (CameraCut)
            ++State.Resets;
        ++State.Completed;
    }

private:
    FCriticalSection Guard;
    FExecution State;
};

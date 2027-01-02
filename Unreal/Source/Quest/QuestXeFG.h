#pragma once

#include "CoreMinimal.h"
#include "Features/IModularFeatures.h"

// Optional UE adapter. A loaded library alone doesn't identify the swap
// chain used by this game window or prove that it submitted a frame.
struct FQuestXeFG : IModularFeature
{
    static FName Name() { return TEXT("QuestXeFG"); }
    static FQuestXeFG *Find()
    {
        auto &Features = IModularFeatures::Get();
        return Features.GetModularFeatureImplementationCount(Name()) == 1 ?
            static_cast<FQuestXeFG *>(Features.GetModularFeatureImplementation(Name(), 0)) : nullptr;
    }

    struct FCounts
    {
        uint64 Submitted = 0, Presented = 0, Generated = 0;
        uint64 Failed = 0, Missing = 0, Duplicate = 0, Disabled = 0;
    };

    virtual bool Ready() const = 0;
    virtual bool Active() const = 0;
    virtual bool Enable(bool On) = 0;
    virtual FCounts Read() const = 0;
};

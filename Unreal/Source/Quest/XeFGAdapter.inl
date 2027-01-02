// Included only by the optional Intel UE adapter, inside XeFGModule.cpp.
#include "QuestXeFG.h"

static struct FIntelQuestFrames final : FQuestXeFG
{
    static bool Match(const TCHAR *Name, int Expected)
    {
        static TMap<FName, IConsoleVariable *> Variables;
        auto *&C = Variables.FindOrAdd(FName(Name));
        if (!C)
            C = IConsoleManager::Get().FindConsoleVariable(Name);
        return C && C->GetInt() == Expected;
    }

    bool Ready() const override
    {
        return (CVarXeFGEnabled->GetFlags() & ECVF_SetByMask) <= ECVF_SetByGameOverride &&
               XeFGRHI && XeFGRHI->IsXeFGAvailable() && XeFGRHI->QuestConfigured() &&
               XeLLModule && XeLLModule->IsXeLLAvailable() &&
               Match(TEXT("r.XeFG.ClearSceneColorAlpha"), 1) && Match(TEXT("r.XeFG.TagUI"), 1) &&
               Match(TEXT("r.XeFG.UICompositionState"), 1) && Match(TEXT("r.XeFG.UIMode"), 5) &&
               Match(TEXT("r.XeFG.MaxInterpolatedFrames"), 1);
    }

    bool Active() const override
    {
        return XeFGRHI && XeFGRHI->IsXeFGEnabled() && XeLLModule && XeLLModule->IsQuestLatencyActive();
    }

    bool Enable(bool On) override
    {
        if (!XeFGRHI || !XeLLModule || (On && !Ready()))
            return false;
        // Drain outstanding tags before changing the latency handlers or
        // the proxy. This runs only on a transition, never per present.
        FlushRenderingCommands();
        static const FName Tag(TEXT("QuestXeFG"));
        XeFGRHI->RequestQuestFrames(On);
        if (On)
            CVarXeFGEnabled->Set(1, ECVF_SetByGameOverride, Tag);
        else
            CVarXeFGEnabled->Unset(ECVF_SetByGameOverride, Tag);
        if (On && Active() && XeFGRHI->QuestEnabled())
            return true;
        if (On)
        {
            XeFGRHI->RequestQuestFrames(false);
            CVarXeFGEnabled->Unset(ECVF_SetByGameOverride, Tag);
        }
        if (XeFGRHI->QuestEnabled())
            return false;
        const bool Released = XeLLModule->SetQuestLatency(false);
        return !On && Released && !XeFGRHI->IsXeFGEnabled();
    }

    FCounts Read() const override
    {
        if (!XeFGRHI)
            return {};
        const auto C = XeFGRHI->ReadQuestPresents();
        return {C.Submitted, C.Presented, C.Generated, C.Failed, C.Missing, C.Duplicate, C.Disabled};
    }
} QuestFrames;

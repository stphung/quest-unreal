#pragma once

#include "GameplayAssets.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"

namespace QuestAssets
{
// Mesh builders normally run after the HUD primes this world's dependencies.
// Use a disposable game world without starting play or opening a session.
inline bool PrimeTestWorld(FTestWorldWrapper &World, FAutomationTestBase &Test)
{
    if (!World.CreateTestWorld(EWorldType::Game))
    {
        World.ForwardErrorMessages(&Test);
        return false;
    }
    auto *Assets = World.GetTestWorld()->GetSubsystem<UQuestGameplayAssets>();
    return Test.TestNotNull(TEXT("Gameplay asset subsystem"), Assets) &&
           Test.TestTrue(TEXT("Gameplay asset startup"), Assets->Prime());
}
} // namespace QuestAssets

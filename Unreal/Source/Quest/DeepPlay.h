#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR
class FQuestSession;
class UQuestViewport;

// -QuestProbe=Deep. Tools/deep_play.py opens the game this way on a throwaway
// account, with a private library whose hours can be skipped. A person gets
// one more key, and a program can play through the pointer and the keyboard.
namespace QuestDeepPlay
{
// At the start of every tick. False once the library has stopped.
bool Tick(FQuestSession &Run, UQuestViewport &Keys);
} // namespace QuestDeepPlay
#endif

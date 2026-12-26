// Written by Unreal/Tools/contract.py accept. Do not edit.
#pragma once

#include "CoreMinimal.h"

// The frame.contract that these C++ readers were checked against. The library
// carries its own, and FQuestSession refuses one that differs.
inline constexpr uint64 QuestContract = 0x0350f92db22be03e;

// The exports of Unreal/Bridge/src/lib.rs.
using FQuestContract = uint64 (*)();
using FQuestError = const char *(*)();
using FQuestStart = void *(*)();
using FQuestStep = const char *(*)(void *);
using FQuestInput = const char *(*)(void *, const char *, uint64);
using FQuestPoll = const char *(*)(void *, const char *, uint64);
using FQuestStop = void (*)(void *);

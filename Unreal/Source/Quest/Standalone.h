#pragma once

#include "CoreMinimal.h"

// What play.sh does for the editor, for a package that a player opens by itself.
namespace QuestStandalone
{
// The Rust library, in Cargo's folder or beside the packaged executable.
FString Library(const FString &Profile);
// Ask the player for a folder. False if they closed the window.
bool ChooseFolder(const FString &Title, const FString &Start, FString &Picked);

#if !WITH_EDITOR
// Name the save folder before the library reads it. Returns why it could not.
FString ChooseSaves();
void ApplyQuality();
// A player has no log to read, so say what went wrong and close.
void Refuse(const FString &Reason);
#endif
} // namespace QuestStandalone

#pragma once

#include "Challenges.h"

// The playtest tools. Rust owns the menu, and this draws it and passes keys on.
//
// A package is never compiled with the editor, so a game that players get has
// no trace of these. The editor shows them only when the Rust library was built
// for ./Unreal/play.sh --debug, because no other library sends the menu.
#define QUEST_DEBUG_MENU WITH_EDITOR

#if QUEST_DEBUG_MENU
class UQuestViewport;
class AMeadowHUD;

class FQuestDebug
{
  public:
    // The menu's part of a frame, or nothing in an ordinary game.
    static Trials::View In(const Trials::View &Frame);
    static bool IsOpen(const Trials::View &Frame);
    void DrawPage(Trials::Board &B, const FJsonObject &Tools);
    // A small reminder that this is a test, with what the tools last did.
    void DrawStatus(Trials::Board &B, const FJsonObject &Tools, bool Paged, bool OnSheet);
    // Follow Tools/playtest.py, through the same events as a person.
    void Follow(UQuestViewport &Keys, const AMeadowHUD &HUD);
    // Where a close camera stands around the hero's head: degrees from the
    // face, distance, height above the eyes and field of view.
    TArray<double> Look;
    // The bone to stand beside instead of the head, for a close view of a hand.
    FName Beside;
    int Materials = -1;

  private:
    double Top = 0., NoteAt = -100.;
    FString LastNote;

    FString Folder, Waiting;
    TArray<FString> Orders;
    int Batch = 0;
    bool Busy = false, RecordingMix = false, WaitingForScene = false;
    double Until = 0.;
    // Write which finish each face carries, on the screen or in every imported model.
    static void Survey(const AMeadowHUD &HUD, const FString &File, const FString &Verb);
    // Returns what was wrong with the order, or nothing.
    FString Obey(const FString &Order, UQuestViewport &Keys, const AMeadowHUD &HUD);
};
#endif

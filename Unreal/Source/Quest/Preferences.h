#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

// How this computer shows and plays the game. These settings stay on the
// device. They never reach Quest, its clock, a hero or a save.
namespace QuestPreferences
{
enum class EPage : uint8
{
    Display,
    Graphics,
    Audio,
    Controls,
    Comfort,
    Count
};
enum class EKind : uint8
{
    Choice, // One of a few named values.
    Level,  // A percentage.
    Action  // A button.
};
struct FOption
{
    FName Name;
    EPage Page;
    EKind Kind;
    FString Label, Help;
    int Default = 0;
    TArray<TPair<int, FString>> Choices;
    int Low = 0, High = 100, Step = 5;
};

namespace Option
{
inline const FName Window(TEXT("Window")), Size(TEXT("WindowSize")), Sync(TEXT("VSync")),
    Frames(TEXT("FrameLimit")), Away(TEXT("BackgroundFrameLimit")), Brightness(TEXT("Brightness")),
    Counter(TEXT("ShowFrameRate")), HDR(TEXT("HDROutput")), Peak(TEXT("HDRPeak")), White(TEXT("PaperWhite"));
inline const FName CheckSystem(TEXT("CheckSystem")), Quality(TEXT("Quality")), Compare(TEXT("Compare")),
    Resolution(TEXT("ResolutionScale")), Target(TEXT("DynamicTarget")), Smoothing(TEXT("AntiAliasing")),
    XeSSMode(TEXT("XeSSQuality")),
    Generation(TEXT("FrameGeneration")), Lighting(TEXT("Lighting")), Hardware(TEXT("HardwareLumen")), Lamps(TEXT("MegaLights")),
    Shadows(TEXT("Shadows")), Reflections(TEXT("Reflections")),
    Focus(TEXT("DepthOfField")), Sharpness(TEXT("Sharpening"));
inline const FName Master(TEXT("MasterVolume")), Music(TEXT("MusicVolume")), Effects(TEXT("EffectsVolume")),
    Film(TEXT("FilmVolume")), Hush(TEXT("MuteInBackground")), Chime(TEXT("TestSound"));
inline const FName Buttons(TEXT("ControllerButtons")), Confirm(TEXT("ConfirmButton")), Stick(TEXT("StickDeadZone")),
    Keys(TEXT("Keyboard"));
inline const FName Vision(TEXT("ColorVision")), Strength(TEXT("FilterStrength")), Contrast(TEXT("MenuContrast")),
    Pointer(TEXT("SwordPointer"));
inline const FName Text(TEXT("TextSize")), Still(TEXT("ReduceMotion")), Numbers(TEXT("CombatNumbers"));
} // namespace Option

const TArray<FOption> &Options();
const FOption &Find(FName Name);

// Read the player's file and apply it. A test, a capture or a review neither
// reads nor writes that file unless it names a file of its own. Unreal's own
// settings hold the window, the frame limits and VSync. See QuestUserSettings.h.
void Start();
int Value(FName Name);
// The words or number for the present value.
FString Shown(const FOption &Option);
// Take effect at once and save. A value outside the option's range is ignored.
void Change(FName Name, int To);
// The next or previous value. Returns false at the end of a level.
int NextValue(FName Name, int By);
bool Nudge(FName Name, int By);

// Check without applying anything. A failed check leaves the last recommendation alone.
int CheckSystem(double MeasuredFPS = 0., double SlowFrameMS = 0.);
int RenderTarget();
int LiveScale();
FString ScreenSummary();
int Recommended();
FString CustomBadge();
FString PresetName(int Choice);
// A live comparison never writes a preset until the player accepts it.
FOption ComparisonChoices();
void PreviewPreset(int Choice);
void EndComparison(bool Keep);
bool ReplacesCustom(FName Name, int To);
bool Supported(FName Name, int To);
// What the row says in place of its choices when it is not offered.
FString Unavailable(FName Name);
int Selected(const FOption &O);
FString Help(const FOption &O);
void Reset(EPage Page);
// False while something else decides, such as the size of a full screen.
bool Offered(FName Name);

// What else this computer remembers for the player, line by line. A test without a
// file of its own forgets it at the end.
TArray<FString> Remembered(const FString &Subject);
void Remember(const FString &Subject, const FString &Line);
void Rewrite(const FString &Subject, const TArray<FString> &Lines);

// A new window can turn out unusable, so it goes back unless it is kept.
double TrialLeft();
void KeepWindow();
void RestoreWindow();

// Once per frame: the limit for a window in the background, and the end of a trial.
void Tick();
void FollowPlay(bool InField);
int GeneratedFPS();
FString FrameCounts();

enum class ESound : uint8
{
    Music,
    Effects,
    Film
};
// The loudness for a kind of sound, with the main level included.
float Volume(ESound Kind);
void PlayQuestUpdate(UWorld *World);
void PlayChime(UWorld *World, FName For);

// Text below this height on the 1600 × 900 canvas is drawn at this height.
double SmallestText();
bool ReducedMotion();

// The keyboard is a rearrangement of the standard one, so that no two
// actions can ever share a key and none can be left without one.
FKey Meaning(FKey Pressed);
FKey KeyFor(FKey Action);
// The short name that is printed on a key.
FString Named(FKey Key);
void Swap(FKey Action, FKey Pressed);
bool StandardKeys();
void ResetKeys();
} // namespace QuestPreferences

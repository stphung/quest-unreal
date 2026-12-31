#pragma once

#include "CoreMinimal.h"

namespace QuestAudio
{
// The two beds wanted by the current picture. A missing name means silence on
// that bus. Changing only the mix should leave the playing phrase in place.
struct FScore
{
    FName Music, Ambience;
    float MusicGain = 1.f, AmbienceGain = 1.f;
    float MusicPitch = 1.f, AmbiencePitch = 1.f;
    bool Cinematic = false;
};
} // namespace QuestAudio

#pragma once

#include "Challenges.h"
#include "Fonts/SlateFontInfo.h"

// Decorative layers use the same 1600 × 900 canvas and batch as the
// original game interface. No textures or fonts are resolved per frame.
namespace QuestEnamel
{
FSlateFontInfo Typeface(UFont *Fallback, const FString &Text, float Size, bool Bold, bool Heading);

void Field(Trials::Board &B);
void Dawn(Trials::Board &B, Trials::P Center);
void Rank(Trials::Board &B, Trials::P Center);
void Progress(Trials::Board &B, int Goal, int Defeated, bool Boss);
void Meter(Trials::Board &B, double X, double Y, double W, double H, double Part, Trials::C Hue, bool Caps = false);
void LabelWings(Trials::Board &B);
void Card(Trials::Board &B, double X, double Y, double W, double H, Trials::C Accent);

void Page(Trials::Board &B, double Binding, double Header, double Footer);
void Wordmark(Trials::Board &B);
void Ribbon(Trials::Board &B, double X, double Y, double W, double H, Trials::C Hue, bool Selected);
void Socket(Trials::Board &B, Trials::P Center, Trials::C Hue, bool Active);
void Tab(Trials::Board &B, double Center, double Width);
void Keycap(Trials::Board &B, double X, double Y, double Width, bool Primary, bool Dim, double Scale = 1.);
void Prompts(Trials::Board &B, const FString &Controls, double X, double Y, double Size, Trials::C Ink,
             bool Center = false, double Max = 0.);
void Stamp(Trials::Board &B, Trials::P Center, double Radius, Trials::C Hue, bool Active);
void TrialRails(Trials::Board &B);
} // namespace QuestEnamel

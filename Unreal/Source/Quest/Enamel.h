#pragma once

#include "Challenges.h"
#include "Fonts/SlateFontInfo.h"

// Decorative layers use the same 1600 × 900 canvas and batch as the
// original game interface. No textures or fonts are resolved per frame.
namespace QuestEnamel
{
inline const Trials::C Copper = Trials::Dye(0x965635), Bronze = Trials::Dye(0x6e442e), High = Trials::Dye(0xffdf92),
                       Edge = Trials::Dye(0xd8964e), Patina = Trials::Dye(0x372433), Glass = Trials::Dye(0x1e4356),
                       Garnet = Trials::Dye(0x982e36), Iron = Trials::Dye(0x273747);
void Plane(Trials::Board &B, Trials::P A0, Trials::P A1, Trials::P B1, Trials::P B0, Trials::C Top, Trials::C Bottom);
void Beam(Trials::Board &B, Trials::P Start, Trials::P End, double Width, Trials::C From, Trials::C To);
void Spear(Trials::Board &B, Trials::P Root, Trials::P End, double Width, Trials::C Metal);
void Band(Trials::Board &B, Trials::P Center, double Radius, double Width, Trials::C Metal, int Count = 48);
void JourneyMark(Trials::Board &B, Trials::P Mark, bool Automatic);
void Pin(Trials::Board &B, Trials::P Q, double R, Trials::C Hue);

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
void DigitMark(Trials::Board &B, Trials::P Q, bool Repeated, Trials::C Ink);
void Ribbon(Trials::Board &B, double X, double Y, double W, double H, Trials::C Hue, bool Selected);
void Socket(Trials::Board &B, Trials::P Center, Trials::C Hue, bool Active);
void Tab(Trials::Board &B, double Center, double Width);
void Keycap(Trials::Board &B, double X, double Y, double Width, bool Primary, bool Dim, double Scale = 1.);
// One thing to do, with the key that does it. The pointer presses its button
// and a controller shows its own symbol, so none of them needs the keyboard.
struct FPrompt
{
    FString Key, Label;
    bool Enabled = true, Primary = false;
};
void Buttons(Trials::Board &B, const TArray<FPrompt> &Items, double X, double Y, double Size, Trials::C Ink,
             bool Center = false, double Max = 0.);
void Glyph(Trials::Board &B, FKey Button, Trials::P Center, double Radius);
void Prompts(Trials::Board &B, const FString &Controls, double X, double Y, double Size, Trials::C Ink,
             bool Center = false, double Max = 0.);
void Stamp(Trials::Board &B, Trials::P Center, double Radius, Trials::C Hue, bool Active);
void TrialRails(Trials::Board &B);
} // namespace QuestEnamel

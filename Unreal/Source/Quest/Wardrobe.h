#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"

// The people of the Deep share twenty bodies in armor. Their hair and the dye of their cloth are
// their own. M_Company paints both, and the icons in the lists wear the same dye.
namespace Wardrobe
{
struct FOwn
{
    uint32 Hair = 0x4a2f22, Cloth = 0x808080; // As they appear.
};
// Everybody who is hired, on offer or missing chooses once. Nobody takes the dye of
// somebody else of the same class while there is another one, or the hair of whoever has the same face.
void Choose(const FJsonObject &World);
FOwn Of(const FJsonObject &Who);
} // namespace Wardrobe

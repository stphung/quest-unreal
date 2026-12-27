#pragma once
#include "MeadowMesh.h"

namespace Meadow
{
// Where the joints of each hero rest, in centimeters from the foot of the
// rig. X is lateral with the sword arm negative, Y is forward and Z is up.
// The generators in rowan.py and aspen.py build their skeletons on the same
// marks. Attacks, strides and carries are authored once, on Rowan.
struct Physique
{
    const TCHAR *Mesh;
    FVector Ribs, Skull, Cape;       // Pivots of the breastplate, helmet and cloth.
    FVector SwordArm, GuardArm;      // Shoulder sockets.
    double Reach;                    // Length of the arm beside Rowan's.
    FVector RearKnee, LeadKnee, RearAnkle, LeadAnkle;
    double Foot;                     // Length of the sole beside Rowan's.
    double Lid;                      // Travel of the upper eyelid.
    bool LongHair, Contrapposto;
    FVector Visor, Iris;             // The near rim of a helm, and the near eye from Focus.
    double Girth;                    // How wide a cloak and the limbs under it are beside Rowan's.

    const FVector &Knee(bool Lead) const { return Lead ? LeadKnee : RearKnee; }
    const FVector &Ankle(bool Lead) const { return Lead ? LeadAnkle : RearAnkle; }
    // Keep the bend of the elbow in an authored pose on a shorter arm.
    FVector Hand(const FVector &Target, bool Right) const;
};
const Physique &Build(Figure Body);

// The surface of a hero with the bare forearms and hands. sculpt.py puts them there.
inline constexpr int32 BareHands = 1;
}

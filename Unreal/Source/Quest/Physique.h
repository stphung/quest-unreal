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

// The skin between an elbow and the fist it holds out. Points are in the world. The turns lead
// there from the rest pose. EASE and SHARE in company/road.py sculpt it in the same way.
struct Forearm
{
    FQuat Hand, Radius, Ulna;
    FVector Wrist;
};
// How far the skin of an upper arm turns about the bone, so that the elbow folds where it was made
// to. U and V are the upper arm and the forearm before Swing takes the upper arm to Way, and Along
// is the forearm then. Crook becomes the side to which the skin folds.
FQuat Rotate(bool Right, const FVector &U, const FVector &V, const FQuat &Swing, const FVector &Way,
             const FVector &Along, FVector &Crook);
// U and V are the upper arm and the forearm at rest. Heel leads from the middle of the grip to the
// wrist, and Rest did when the skin was made. Holds is how firmly the hand has hold of something.
Forearm Pronate(bool Right, const FVector &U, const FVector &V, const FVector &Rest, const FVector &Heel,
                const FVector &Crook, const FVector &Elbow, const FVector &Fist, FQuat Hand, const FVector &Handle,
                double Holds);
}

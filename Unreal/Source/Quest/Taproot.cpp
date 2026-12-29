#include "Taproot.h"

namespace Taproot
{
namespace
{
const FLook Looks[] = {
    {TEXT("The Shallows"), 0x3f4766, 0x7885ab, 0x4f5877, 0x747d99, 0xffa24a, 0x8ea6e6, 0x9db4ff,
     TEXT("BoneGuard"), 68, 122, 0, 1.2},
    {TEXT("The Warrens"), 0x5b463a, 0x8f8d5c, 0x6a5641, 0x988358, 0xffbe70, 0xe6d9bc, 0x57ffd0,
     TEXT("CreepingRoot"), 104, 155, 0, 1.15},
    {TEXT("The Hollows"), 0x43455c, 0x8b82a8, 0x4a4d68, 0x8680a4, 0xffbf86, 0xcdc8ea, 0xb074ff,
     TEXT("EchoWarden"), 91, 140, 0, 1.2},
    {TEXT("The Sunken Reach"), 0x3a5659, 0x7fa199, 0x415f61, 0x889f92, 0xffd59a, 0xc3dcd6, 0x5affe4,
     TEXT("DrownedGuard"), 70, 126, 0, 1.25},
    {TEXT("The Abyss"), 0x26273a, 0x5c5f85, 0x2f3148, 0x646a8c, 0x7be8b8, 0x7f93c9, 0x63d9ad,
     TEXT("UnlitColossus"), 112, 178, 0, 1.05},
    {TEXT("The Void"), 0x4a3f60, 0xa693c0, 0x564a6e, 0xa793bc, 0xffc3e6, 0xdccff2, 0xf384cb,
     TEXT("VoidSentinel"), 137, 174, 0, .95},
};

const FCore Wells[] = {
    {3, TEXT("Red Fault"), 0xe8523f},
    {7, TEXT("Mirror Scar"), 0x63cbe0},
    {12, TEXT("Black Mouth"), 0xa877e8},
    {18, TEXT("Hollow Throne"), 0xffc04d},
    {25, TEXT("Wailing Reach"), 0x63d9ad},
    {30, TEXT("Origin Wound"), 0xf384cb},
};

} // namespace

ETier TierOf(int Layer)
{
    return Layer <= 3    ? ETier::Shallows
           : Layer <= 7  ? ETier::Warrens
           : Layer <= 12 ? ETier::Hollows
           : Layer <= 18 ? ETier::Reach
           : Layer <= 25 ? ETier::Abyss
                         : ETier::Void;
}
const FLook &LookOf(ETier Tier)
{
    return Looks[int(Tier)];
}
FLook KeeperOf(int Layer)
{
    // Who bars the way, after what Quest's squads write home about each seal.
    struct FKeeper
    {
        int Layer;
        const TCHAR *Name;
        double Depth, Span, Lift, Size;
    };
    static const FKeeper Keepers[] = {
        {1, TEXT("BoneGuard"), 68, 122, 0, 1.2},          // A garrison that was locked in.
        {2, TEXT("TombWalker"), 67, 127, 0, 1.25},        // Something died on this side of the gate.
        {3, TEXT("CoreWarden"), 110, 165, 0, 1.15},
        {4, TEXT("CreepingRoot"), 104, 155, 0, 1.15},     // The passage is alive with roots.
        {5, TEXT("StoneTroll"), 89, 145, 0, 1.2},         // It knows these tunnels better than anybody.
        {6, TEXT("CrawlFather"), 124, 165, 0, 1.05},      // It moved a whole section of tunnel.
        {7, TEXT("TwinMirror"), 107, 164, 0, 1.15},
        {8, TEXT("NightLurker"), 137, 167, 11, 1},        // It moves toward noise.
        {9, TEXT("EchoWarden"), 91, 140, 0, 1.2},         // It did not attack. It recorded.
        {10, TEXT("CrystalColossus"), 118, 184, 0, 1},    // Its shards track movement.
        {11, TEXT("Fabricant"), 88, 127, 0, 1.25},        // Hands that were made for something else.
        {12, TEXT("UnendingMouth"), 147, 184, 0, 1.05},
        {13, TEXT("DrownedGuard"), 70, 126, 0, 1.25},     // It has held a drowned post for centuries.
        {14, TEXT("ReefWarlord"), 78, 127, 0, 1.25},      // The outer barrier.
        {15, TEXT("PressureBeast"), 134, 161, 9, 1.05},   // The middle lock, under pressure.
        {16, TEXT("DrownedAdmiral"), 84, 127, 0, 1.3},    // The guard of the throne room.
        {17, TEXT("TideNaga"), 80, 127, 0, 1.3},          // It held something in, not out.
        {18, TEXT("DrownedKing"), 69, 131, 17, 1.45},
        {19, TEXT("UnlitColossus"), 112, 178, 0, 1.05},   // It said a name before it fell.
        {20, TEXT("GhostKnight"), 77, 128, 23, 1.3},      // It carries the company's own gear.
        {21, TEXT("Soundshadow"), 133, 153, 0, 1.1},      // It gives the orders back.
        {22, TEXT("NightForger"), 86, 127, 0, 1.3},       // It waited until they were set.
        {23, TEXT("TimeEcho"), 104, 155, 33, 1.1},        // When it fell, every wound was undone.
        {24, TEXT("GateColossus"), 111, 173, 0, 1.05},    // It blocked what lies beyond.
        {25, TEXT("LostBanshee"), 68, 135, 23, 1.5},
        {26, TEXT("VoidSentinel"), 137, 174, 0, .95},     // Made of doubt.
        {27, TEXT("RiftTear"), 134, 172, 0, 1},           // It steps aside like a door.
        {28, TEXT("ManyWitness"), 113, 148, 58, 1.1},     // It studies them, and takes notes.
        {29, TEXT("HorizonEater"), 149, 187, 17, .95},    // Something in the deep exhales.
        {30, TEXT("OriginWatcher"), 69, 148, 57, 1.4}};
    FLook Look = LookOf(TierOf(Layer));
    for (const auto &One : Keepers)
        if (One.Layer == Layer)
        {
            Look.Keeper = One.Name;
            Look.Front = One.Depth;
            Look.Span = One.Span;
            Look.Lift = One.Lift;
            Look.Size = One.Size;
        }
    return Look;
}
TConstArrayView<FCore> Cores()
{
    return Wells;
}
const FCore *CoreAt(int Layer)
{
    for (const auto &Core : Wells)
        if (Core.Layer == Layer)
            return &Core;
    return nullptr;
}

// Quest's order: outpost, supply cache, watchtower, bridge.
V Plot(int Building)
{
    static const V Places[] = {{170, -395, 0}, {236, -216, 0}, {250, 262, 0}, {70, 416, 0}};
    return Places[FMath::Clamp(Building, 0, 3)];
}
V Work(int Building, int Hand, bool Crowded)
{
    // Both sides first, so that the work itself stays in view. The second and the fifth carry boards most of the time. Nobody stands
    // in the shaft or on the crevasse, and nobody inside a house that stands already.
    static const V Stand[4][5] = {
        {{110, -566, 0}, {-70, -214, 0}, {104, -238, 0}, {-60, -310, 0}, {-96, -486, 0}},
        {{178, -372, 0}, {70, -396, 0}, {150, -134, 0}, {66, -300, 0}, {-30, -300, 0}},
        {{150, 340, 0}, {66, 330, 0}, {60, 180, 0}, {-44, 338, 0}, {-50, 268, 0}},
        {{60, 312, 0}, {126, 290, 0}, {12, 540, 0}, {104, 616, 0}, {-60, 214, 0}}};
    // The cache goes up right beside the outpost.
    static const V Tight[] = {{86, -266, 0}, {24, -352, 0}, {150, -134, 0}, {40, -206, 0}, {-46, -294, 0}};
    if (Building == 1 && Crowded)
        return Tight[Hand % 5];
    // The bridge has two ends.
    static const V Across[] = {{44, 550, 0}, {-60, 560, 0}, {-126, 498, 0}, {126, 652, 0}, {-128, 620, 0}};
    if (Building == 3 && Crowded)
        return Across[Hand % 5];
    return Stand[FMath::Clamp(Building, 0, 3)][Hand % 5];
}

void Cable(Mesh &Rope, double Length)
{
    Rope.Stem({0, 0, 300}, {0, 0, 300 + Length}, 3.6, 3.6, Finish(0x5d554b).Woven(Meadow::Grain::Cord, 1.4f, .6f), 6);
}
} // namespace Taproot

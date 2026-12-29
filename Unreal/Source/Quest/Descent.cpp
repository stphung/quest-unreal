#include "Descent.h"
#include "Beats.h"
#include "Halls.h"
#include "Meadow.h"
#include "Preferences.h"
#include "QuestTerrainArt.h"
#include "Taproot.h"
#include "Wardrobe.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

// The Deep, built from Quest's own snapshot. Tabs, orders and people keep the
// rules they have in the terminal. This only decides where the camera stands,
// where everybody is and which moment deserves a scene of its own.
namespace Descent
{
using namespace Beats;
using namespace Taproot;
using Trials::List;
using Trials::View;
const V Shaft(0, 120000, 0), Up(0, 0, 1), East(0, 1, 0);
constexpr double Lens = 34, Rides = 5;

// The two banks in deepset/camp.py occlude the feet of the trees.
// Keep the village and the moon road open between the groves.
void Lakeside(Meadow::Mesh &M)
{
    using Meadow::Terra::FirDetail;
    using Meadow::Terra::FirTree;
    FRandomStream Trees(7321);
    for (int I = 0; I < 106; ++I)
    {
        const double Y = Trees.FRandRange(-1940., 1940.);
        if ((Y > -655. && Y < -415.) || sin(.012 * Y) + .38 * sin(.031 * Y) < -.62)
            continue;
        const double H = Trees.FRandRange(61., 122.);
        const V Foot(1290., Y, 89. + 60. * sin(.0021 * Y + 2.));
        FirTree(M, Foot, V(0., H * .06 * sin(Y), H), Meadow::Finish(0x2d405c, .96, 0., .2), I,
                FirDetail::Skyline, .26, false, false);
    }
    constexpr double Stands[][2] = {{-1100, 140}, {-905, 150}, {-868, 118}, {-830, 168}, {-300, 96}, {-262, 128},
                                    {212, 112}, {742, 134}, {786, 176}, {828, 122}, {990, 150}};
    for (const auto &Tree : Stands)
    {
        const double Y = Tree[0], H = Tree[1];
        const V Foot(1157., Y, -21. + 14. * cos(.0029 * Y + .6));
        FirTree(M, Foot, V(0., H * .09 * sin(Y), H), Meadow::Finish(0x192e40, .94, 0., .14), Y,
                FirDetail::Specimen, .216, false, false);
    }
}

// Quest has no last layer. Below the Origin Wound the Void repeats, so every
// deeper layer borrows one of its halls and keeps its own number and buildings.
int Seat(int Layer)
{
    return Layer <= Deepest ? Layer : 26 + (Layer - Deepest - 1) % 4;
}
FLinearColor Tint(uint32 RGB)
{
    return FLinearColor::FromSRGBColor(FColor(RGB >> 16, RGB >> 8, RGB, 255));
}

// Below the last core the root has drunk from all six. Every layer there grows a small one again, in turn.
const FCore *Beneath(int Real)
{
    return Real > Deepest ? &Cores()[(Real - Deepest - 1) % Cores().Num()] : nullptr;
}

struct FView
{
    V Target = V::ZeroVector;
    double Distance = 2600, Pitch = -9, Yaw = 0;
    FView Toward(const FView &Other, double T) const
    {
        return {FMath::Lerp(Target, Other.Target, T), FMath::Lerp(Distance, Other.Distance, T), FMath::Lerp(Pitch, Other.Pitch, T),
                FMath::Lerp(Yaw, Other.Yaw, T)};
    }
};

struct FScene
{
    EScene Kind = EScene::None;
    int Layer = 0, Build = -1;
    TArray<int> Squad;
    double At = 0, Length = 0;
    FString Line;
    int Real = 0; // The layer in Quest. Below thirty it borrows a hall.
    FString Trip; // The report that it belongs to, and the seal that breaks in it.
    int Seal = INDEX_NONE;
    // The hall behind the seal. The hoist only goes down, never back up to a borrowed one.
    int Below() const
    {
        return FMath::Max(Layer, Seat(Real + 1));
    }
    bool Blocks() const
    {
        return Kind != EScene::None && Kind != EScene::Return;
    }
    bool Great() const
    {
        return Kind == EScene::Core || Kind == EScene::Gate || Kind == EScene::Origin;
    }
};
struct FHand
{
    UPoseableMeshComponent *Rig = nullptr;
    FString Model, Name;
    V At = V::ZeroVector;
    V Boards = V::ZeroVector; // How far they still are from their place on the hoist when it leaves.
    double Yaw = 0, Phase = 0;
    int Place = MIN_int32; // Which floor this person is on.
    bool Used = false, Leaves = false; // Leaves: on the way off the hoist.
    bool Walks = false;
    double Knelt = 0, Worn = 0, Guard = 0; // From 0 to 1, how far down on one knee, how tired, and how ready for a blow.
    double Rests = 0;                  // From 0 to 1, how much time they have for themselves.
    double Raised = -100;              // When this person was promoted.
    V Crown = V::ZeroVector;           // From the feet to the head. A name hangs above it.
};
struct FHall
{
    int Layer = MIN_int32;
    bool Dug = false;
    int Veil = 0; // For how many more pictures the rock stays in front of a hall that has just opened.
    uint64 Seen = 0;
    Carved::FHallSet Set;
    Carved::FYard Yard;
    Carved::FProp Crust, Core; // The rock while nobody has opened it, and what burns in the root.
};
// What belongs to no hall: two edges on people, the light on the far rooms, and
// the air. Tools/deepset/rig.py has the lamps of the same regions.
struct FAir
{
    uint32 Face, Rim, Far, Fog;
    double FaceLux, RimLux, FarLux, Thick; // Fog of .83 hides a fifth of the first room behind the hall.
    double Side;                           // The key comes from the left with 1, and from the right with -1.
};
const FAir &AirOf(int Layer)
{
    static const FAir Camp{0xffc79a, 0x9db6ff, 0x9db6ff, 0x3e3a66, .5, 1.6, 1.2, .83, 1};
    static const FAir Airs[] = {{0xb9c6ff, 0xffb672, 0xd3e0ff, 0x566590, .5, 4.5, 1.75, .83, 1}, {0xe3ffd7, 0xa8dccb, 0xffc27a, 0x6e5e38, .3, 3.5, 1.75, .83, -1},
                                {0xa7b0ff, 0x4fd0ff, 0xbfb0ff, 0x5a55b5, .9, 5.6, 1.75, .83, -1}, {0xa5f3ff, 0xffd2a0, 0xc4f0e0, 0x2f7470, .4, 3.6, 1.75, .83, 1},
                                {0xbac8ff, 0xc8daff, 0xa9bce4, 0x1e2a3e, 1.0, 5.0, .5, .35, 1},   {0xbfb3ff, 0xffe3fa, 0xf5b4de, 0x35163f, 1.6, 4.2, .4, .20, -1}};
    return Layer < 1 ? Camp : Airs[int(TierOf(Layer))];
}

enum class EAct : uint8
{
    Stand,
    Fight,
    Build,
    Cheer,
    Haul,
    Hurt, // Worn out, but on their feet.
    Down  // Injured: on one knee.
};
} // namespace Descent

struct FDeepStage
{
    using V = FVector;
    using FHand = Descent::FHand;
    using FHall = Descent::FHall;
    TArray<FHall> Halls;
    UProceduralMeshComponent *Rope, *Air, *Smoke, *Marks, *Pines;
    Carved::FProp Deck, Gate, Way; // The hoist, the ring at the bottom, and what lies behind it.
    TArray<Carved::FProp> Camp, Gems, Lamps, Pale, Wakes, Vigils, Crates, Planks, Mallets, Seal, Flues, Roots;
    TArray<UPointLightComponent *> Lights;
    UDirectionalLightComponent *Face, *Rim; // For people only.
    UDirectionalLightComponent *Beyond;     // For the rooms behind a hall.
    UDirectionalLightComponent *Moon, *Night; // For the camp under the sky.
    USpotLightComponent *Below;               // Shines up through a seal that gives way.
    URectLightComponent *Pane, *Bounce;       // The open Gateway, and what the missing front wall gives back.
    UExponentialHeightFogComponent *Veil;
    TMap<int, FHand> Hands;
    TArray<FHand> Spare; // Figures of people who have left.
    FHand Keeper, Foes[2];
    Descent::FView View, From;
    bool Placed = false;
    double Nudged = -100; // When somebody pressed a key during a great scene.
    double Moved = -10, Hoist = 0, LastClock = 0;
    FLinearColor Wash = FLinearColor::White; // Over the light from behind, below the last core.
    int Focus = 0, Came = -1; // The hall that the camera looks at, and the one that it left for it. The camp is 0.
    int Chimney = 0; // Between two halls that lie far apart: 1 on the way down, -1 on the way up.
    double Run = 0;  // How far the chimney has moved.
    double Opened = -100, Woke = -100; // When somebody came to look, and when there was something to see.
    int Frames = 0;
    bool Warm = false; // Whether this game has shown the Deep before.
    double Waited = 0; // In the dark, for a hall that is still being read.
    int Stop = MIN_int32, Rank = 0;
    Descent::FScene Scene;
    bool Reading = false; // A report is on the screen, and since when.
    double ReadFrom = -100;
    double Seated = -100; // Since when everybody sits at the fire, on the last evening.
    bool Busy = false, Torn = false; // Something was being decided, and a report came in between.
    double Slack = -1; // How long the rope is that was drawn last.
    TSet<int> Known, Broken; // Missions, and layers whose seal has had its scene.
    TSet<FString> Told;
    FString Shown; // The report in the last picture.
    int MarkKey = -1;
    uint64 Turn = 0;
    FDeepSight Sight;
};

namespace Descent
{
// Put a posed figure anywhere. Its own rig always performs on the road.
void Perform(FHand &Hand, const Bestiary::Form &Form, const Bestiary::Cue &Cue, V At, double Yaw)
{
    Bestiary::Animate(Hand.Rig, Form, Cue);
    FTransform Pose = Hand.Rig->GetComponentTransform();
    const V Local = Pose.GetLocation() - V(0, Cue.Mark + 566 * Cue.Approach, 0);
    const FQuat Heading = FRotator(0, Yaw + 90, 0).Quaternion();
    Pose.SetRotation(Heading * Pose.GetRotation());
    Pose.SetLocation(Shaft + At + Heading.RotateVector(Local));
    Hand.Rig->SetWorldTransform(Pose);
    Hand.Rig->RefreshBoneTransforms();
}

// A round of blows takes this long. It runs a little slower than the clock.
constexpr double Bout = 1.62, Tempo = .82;
// Where somebody is in it after `T` seconds of a scene, if one of their blows has to land at `Goal`. They change
// their pace a little from the start instead of breaking off. After that blow they are done.
double LastBlow(double T, double From, double Goal, double Lands, double Lap = Bout, double Pace = Tempo)
{
    From = FMath::Fmod(From, Lap);
    const double End = Lands + Lap * FMath::Max(1, FMath::RoundToInt((From + Pace * Goal - Lands) / Lap));
    const double At = T < Goal ? From + (End - From) * T / Goal : End + T - Goal;
    return At < End - Lands + Lap ? FMath::Fmod(At, Lap) : 100.;
}
// When a blow of theirs arrives. An arrow and a flask have to get there first.
double Lands(const FString &Role)
{
    return Role == TEXT("Vanguard") ? .39 : Role == TEXT("Scout") ? .74 : Role == TEXT("Arcanist") ? .82 : Role == TEXT("Saboteur") ? .88 : .60;
}
// The last blows of a squad fall one after the other, and the one in front has the final word.
double Early(int Place)
{
    static const double Before[] = {0, .34, .17, .50, .26};
    return Before[Place % UE_ARRAY_COUNT(Before)];
}

// A seal is eight stones: one in the middle and seven around it. relics.py cuts them.
constexpr int Stones = 8;
V Stone(int Index)
{
    const double A = UE_DOUBLE_PI + 2 * UE_DOUBLE_PI * (Index - 1) / (Stones - 1);
    return Taproot::Hoist + (Index ? V(84 * cos(A), 84 * sin(A), -50) : V(0, 0, -50));
}
// Where the root is at some height. deepset/root.py draws the same line.
V Heart(double Z)
{
    const double A = 2 * UE_DOUBLE_PI * Z / Step;
    return {330 + 20 * sin(A + .6), 62 + 34 * sin(A + 2.1), Z};
}
// The middle of a core, from the floor of its hall.
const V Nest(208, 29, 350);
// Where each of the six answers in the bark of the tree. camp.py keeps a place for it.
V Knot(int Index)
{
    static const V Knots[] = {{168, 238, 146}, {166, 174, 214}, {172, 226, 286}, {174, 144, 350}, {180, 204, 416}, {190, 138, 488}};
    return Knots[Index % UE_ARRAY_COUNT(Knots)];
}
const TCHAR *Region(int Layer)
{
    static const TCHAR *Names[] = {TEXT("Shallows"), TEXT("Warrens"), TEXT("Hollows"), TEXT("Reach"), TEXT("Abyss"), TEXT("Void")};
    return Names[int(TierOf(Layer))];
}

// Two rows round the fire, filled from the middle. Whoever stands behind looks out between two others.
constexpr int Few = 7;
constexpr int Party = 5; // As many as Quest lets into a squad.
V Camped(int Row, int Count)
{
    static const V Small[] = {{96, -298, 0}, {84, -462, 0}, {-74, -590, 0}, {-52, -190, 0}, {92, -700, 0}, {-98, -768, 0}, {60, -528, 0}},
                   Large[] = {{96, -304, 0},  {-74, -582, 0}, {-64, -262, 0}, {104, -446, 0}, {100, -636, 0}, {-60, -692, 0},  {-76, -172, 0}, {110, -746, 0},
                              {-92, -800, 0}, {70, -526, 0},  {104, -852, 0}, {-96, -906, 0}, {84, -234, 0},  {104, -958, 0}, {-92, -1010, 0}};
    // From left to right, as the strip at the bottom of the screen has them.
    TArray<V, TInlineAllocator<15>> Line;
    if (Count <= Few)
        Line.Append(Small, FMath::Max(1, Count));
    else
        Line.Append(Large, FMath::Min(Count, int(UE_ARRAY_COUNT(Large))));
    Line.Sort([](const V &L, const V &R) { return L.Y < R.Y; });
    return Line[Row % Line.Num()];
}
// Whoever the player looks at takes a few steps to the front, and from behind the fire a few more to walk round it.
// A log and the block stay where they are. Tools/check_ground.py knows these places too.
V Ahead(V At)
{
    const bool Fire = At.Y > -468 && At.Y < -292, Things = At.Y > -690 && At.Y < -450;
    return Fire ? V(-150, -236, At.Z) : V(Things ? -78 : -150, At.Y, At.Z);
}
V Riding(int Index)
{
    // Two in front, two at the rail, and the last one on a step between them, before the chain that hangs there.
    static const V Spots[] = {{-66, -50, 12}, {-66, 50, 12}, {22, -97, 12}, {22, 97, 12}, {8, 0, 34}};
    return Spots[Index % UE_ARRAY_COUNT(Spots)];
}
// Before they leave, two of a large squad still wait on the rim, so that everybody can be seen.
// If the player looks at somebody behind the others, the two in front make room.
V Boarded(int Index, int Chosen, int Count)
{
    const bool Rim = Count > 3, Behind = Chosen >= (Rim ? 4 : 2);
    if (Rim && (Index == 2 || Index == 3))
        return {-34, Index == 2 ? -154. : 154., 12};
    if (Behind && Index == Chosen)
        return {-96, 0, 12};
    return Behind && Index < 2 ? V(-34, Index ? 74 : -74, 12) : Riding(Index);
}
// Who rides where. Whoever is broad stands at the rail, whoever is slim in front of them, and everybody on the side
// that they come from.
TArray<int> Seats(const TArray<FString> &Roles, TFunctionRef<V(int)> From)
{
    static const TCHAR *Broad[] = {TEXT("Vanguard"), TEXT("Saboteur"), TEXT("Arcanist"), TEXT("Scout"), TEXT("Medic")};
    static const int Rows[][2] = {{2, 3}, {4, 4}, {0, 1}};
    TArray<int> Line, Out;
    for (const TCHAR *Role : Broad)
        for (int I = 0; I < Roles.Num(); ++I)
            if (Roles[I] == Role)
                Line.Add(I);
    for (int I = 0; I < Roles.Num(); ++I)
        Line.AddUnique(I);
    Out.SetNumZeroed(Roles.Num());
    int Next = 0;
    for (const auto &[Left, Right] : Rows)
    {
        const bool Two = Right != Left && Right < Roles.Num();
        if (Left >= Roles.Num() || Next >= Line.Num())
            continue;
        int A = Line[Next++];
        if (Two)
        {
            int B = Line[Next++];
            if (From(B).Y < From(A).Y)
                Swap(A, B);
            Out[B] = Right;
        }
        Out[A] = Left;
    }
    return Out;
}
// The lamp of somebody who is lost stands beside the hoist until morning.
V Vigil(int Index)
{
    const double A = FMath::DegreesToRadians(212. + 12 * Index);
    return Taproot::Hoist + V(205 * cos(A), 205 * sin(A), 0);
}
double Outward(int Index)
{
    return 180 - Riding(Index).Y * .17;
}
// Home again, they step off so that everybody can be seen.
V Returned(int Index)
{
    static const V Spots[] = {{-34, -46, 12}, {-34, 50, 12}, {-84, -206, 0}, {-88, 204, 0}, {-44, 322, 0}};
    return Spots[Index % UE_ARRAY_COUNT(Spots)];
}
// At the very end the five are on the hoist, below the cores. The rest of the company makes an arc on both sides.
V Honored(int Index)
{
    static const V Spots[] = {{-112, -214, 0}, {-108, 214, 0}, {-168, -292, 0}, {-60, 470, 0},  {-196, -470, 0},
                              {-104, 556, 0},  {-142, -556, 0}, {-150, 642, 0}, {-60, -640, 0}, {-180, 734, 0}};
    return Spots[Index % UE_ARRAY_COUNT(Spots)];
}
// In front of the Gateway, clear of the shaft.
V Waiting(int Index)
{
    return {-176. + 76 * (Index % 2), -306. + (Index - 2) * 76, 2};
}
// How they go through the Gateway: one after the other, and the last one stops halfway to look back.
constexpr double March = 190, Halfway = .46, Pause = 1.7;
double Setting(int Index)
{
    return 6.2 + Index * .5;
}
double Gone(int Index, int Count)
{
    return Setting(Index) + (V(Taproot::Portal.X + 10, Taproot::Portal.Y + (Index - 2) * 12, 2) - Waiting(Index)).Size2D() / March + (Index && Index == Count - 1 ? Pause : 0);
}
// The scene ends when all of them are through and its name has been read.
double Crossing(int Count)
{
    return Gone(FMath::Max(1, Count) - 1, Count) + 3.3;
}
// Every floor is open in front of the shaft. Whoever walked there would stand in
// the air, in front of the hoist, so all of this keeps to both sides of it.
// Where a squad fights: the first two on both sides of the enemy, an arm's length from it. The next two
// shoot from the hoist, and the last one guards the other side.
V Fighting(int Index)
{
    static const V Spots[] = {{-150, 202, 0}, {-154, 340, 0}, {-24, 52, 12}, {-34, -58, 12}, {-150, -224, 0}};
    return Spots[Index % UE_ARRAY_COUNT(Spots)];
}
// A second squad at the same seal, ready to step in.
V Reserve(int Index)
{
    static const V Spots[] = {{-120, -400, 0}, {-10, -430, 0}, {-196, -470, 0}, {-70, -530, 0}, {60, -520, 0}};
    return Spots[Index % UE_ARRAY_COUNT(Spots)];
}
const V Facing(-58, 252, 0), Aside(236, 262, 0); // In a fight, and while nobody troubles it.
// An expedition hunts on the left, around whatever it has found. A second one does the same
// on the right. While others fight at the seal of the same floor, it moves out of their way.
enum class EHunt : uint8
{
    Left,
    Right,
    Aside,
    Astray // No room is left. They look for something behind the crevasse.
};
struct FHunt
{
    V Prey, Spots[5];
};
struct FLane
{
    V A, B;
};
// The way that somebody walks up and down while they still look for it. It ends before the crevasse.
FLane Tracking(V At)
{
    return {At - V(0, 58, 0), V(At.X, FMath::Max(At.Y, FMath::Min(At.Y + 58, At.Y < 358 ? 340. : 9999.)), At.Z)};
}
const FHunt &Hunting(EHunt Where)
{
    static const FHunt Hunts[] = {{{-40, -556, 0}, {{-104, -420, 0}, {-84, -694, 0}, {34, -338, 0}, {-190, -252, 0}, {-34, -194, 0}}},
                                  {{-58, 262, 0}, {{-150, 202, 0}, {-156, 338, 0}, {-24, 52, 12}, {-236, 190, 0}, {84, 190, 0}}},
                                  {{-60, -458, 0}, {{-112, -590, 0}, {38, -640, 0}, {-206, -684, 0}, {4, -742, 0}, {-150, -794, 0}}}};
    return Hunts[FMath::Min(int(Where), 2)];
}
// The strong ones stand in front. This is the place of each of a squad.
TArray<int> Ranks(const TArray<FString> &Roles)
{
    static const TCHAR *Front[] = {TEXT("Vanguard"), TEXT("Saboteur"), TEXT("Scout"), TEXT("Medic"), TEXT("Arcanist")};
    auto Worth = [&](int Index) {
        for (int I = 0; I < 5; ++I)
            if (Roles[Index] == Front[I])
                return I * 10 + Index;
        return 90 + Index;
    };
    TArray<int> Out;
    for (int I = 0; I < Roles.Num(); ++I)
    {
        int Before = 0;
        for (int J = 0; J < Roles.Num(); ++J)
            Before += Worth(J) < Worth(I);
        Out.Add(Before);
    }
    return Out;
}
// Lanes that stay clear of the shaft and the crevasse, by turns on the left and
// on the right. Each has a row of its own, so that they pass without a touch.
FLane Hauling(int Index)
{
    static const FLane Lanes[] = {{{-206, -590, 0}, {-196, -222, 0}}, {{-190, 344, 0}, {-196, 204, 0}}, {{-64, -210, 0}, {-60, -520, 0}},
                                  {{-52, 206, 0}, {-40, 340, 0}}, {{84, -540, 0}, {80, -250, 0}}};
    return Lanes[Index % UE_ARRAY_COUNT(Lanes)];
}
FLane Searching(int Index)
{
    static const FLane Lanes[] = {{{-196, -250, 0}, {-186, -520, 0}}, {{-196, 206, 0}, {-176, 338, 0}}, {{-54, -470, 0}, {-46, -222, 0}},
                                  {{-46, 336, 0}, {-54, 210, 0}}, {{90, -270, 0}, {96, -540, 0}}};
    return Lanes[Index % UE_ARRAY_COUNT(Lanes)];
}
// The way of the boards, from their pile to the site.
FLane Fetching(int Building, int Index)
{
    static const FLane Lanes[4][2] = {{{{-196, -196, 0}, {-150, -452, 0}}, {{-232, -640, 0}, {-196, -470, 0}}},
                                      {{{-176, -590, 0}, {-120, -352, 0}}, {{-226, -190, 0}, {-190, -336, 0}}},
                                      {{{-232, 256, 0}, {-84, 256, 0}}, {{-236, 184, 0}, {-100, 184, 0}}},
                                      {{{-232, 184, 0}, {-200, 270, 0}}, {{-190, 640, 0}, {-96, 520, 0}}}};
    return Lanes[FMath::Clamp(Building, 0, 3)][Index % 2];
}
// Whoever shares a floor gets ground of their own. The lanes are the best of many thousand that
// were tried: four people hide each other a fifth as often as on short ones beside each other.
enum class EGround : uint8
{
    Middle,
    Left,
    Right,
    Far // Beyond the crevasse.
};
FLane Elsewhere(EGround Ground, int Index)
{
    static const FLane Lanes[][5] = {{{{-158, -676, 0}, {-158, -826, 0}}, {{78, -624, 0}, {79, -745, 0}}, {{-242, -690, 0}, {-240, -838, 0}},
                                      {{-4, -684, 0}, {-5, -812, 0}}, {{-86, -640, 0}, {-83, -770, 0}}},
                                     {{{-168, 223, 0}, {-167, 346, 0}}, {{78, 204, 0}, {78, 327, 0}}, {{-236, 224, 0}, {-236, 340, 0}},
                                      {{-4, 204, 0}, {-1, 324, 0}}, {{-86, 321, 0}, {-90, 204, 0}}},
                                     {{{-250, 700, 0}, {-243, 860, 0}}, {{78, 500, 0}, {72, 620, 0}}, {{-168, 840, 0}, {-169, 675, 0}},
                                      {{-4, 825, 0}, {0, 660, 0}}, {{-86, 500, 0}, {-78, 626, 0}}}};
    return Lanes[int(Ground) - 1][Index % 5];
}
double Toward(V From, V To)
{
    return FMath::RadiansToDegrees(atan2(To.Y - From.Y, To.X - From.X));
}
// To work on something behind them, seen from the camera. A shoulder turns back to it, never the whole back.
double Beside(V From, V To)
{
    const double Yaw = Toward(From, To);
    return (To.Y < From.Y ? -1 : 1) * FMath::Max(FMath::Abs(Yaw), 74.);
}
double Bearing(V From)
{
    return Toward(From, Facing);
}
V Hiring(int Index, int Count)
{
    return {20. + 70 * (Index % 2), 560 + (Index - (Count - 1) * .5) * FMath::Min(150., 620. / FMath::Max(1, Count - 1)), 0};
}
int Kind(const FString &Name)
{
    return Name == TEXT("Outpost") ? 0 : Name == TEXT("Supply Cache") ? 1 : Name == TEXT("Watchtower") ? 2 : Name == TEXT("Bridge") ? 3 : -1;
}

// A long way through the Deep. Nobody can look at ten floors in a second, and they would not all be
// there in time. So a floor from here the way enters a chimney in the rock, and leaves it a floor from there.
struct FFlight
{
    double Z, Dark = 0;
    bool Blind = false; // The time to wait for a hall that is still being read.
    int Chimney = 0;    // 1 on the way down, -1 on the way up.
};
// The chimney flies by at a pace that the eye can follow.
constexpr double Dive = .30, Emerge = .68, Rush = 1700;
FFlight Fly(double A, double B, double U, double Floors = 2.6)
{
    U = FMath::Clamp(U, 0., 1.);
    if (FMath::Abs(B - A) <= Floors * Step)
        return {FMath::Lerp(A, B, Ease(U, 0, 1))};
    const double Way = 1.2 * Step * FMath::Sign(B - A);
    // The lamps go out for a blink at both ends.
    auto Blink = [U](double At) { return Pulse(U, At - .05, At - .012, At + .012, At + .06); };
    return {U < Dive ? A + Way * FMath::Square(U / Dive) : B - Way * FMath::Square(1 - FMath::Max(0., U - Emerge) / (1 - Emerge)), FMath::Max(Blink(Dive), Blink(Emerge)), U > Dive + .07 && U < Emerge - .05,
            U < Dive || U >= Emerge ? 0 : B < A ? 1 : -1};
}
// The number counts all floors on the way.
int Counted(int Layer, double U)
{
    return FMath::RoundToInt(FMath::Lerp(1.6, Layer - 1.4, FMath::Clamp((U - Dive) / (Emerge - Dive), 0., 1.)));
}
// The last way home stops the light at every core that they have woken.
FFlight Homeward(double T)
{
    constexpr double Off = 1.2, Each = 1.64, In = Beats::Top(true) - Beats::Rise(true) - Off - 5 * Each;
    static const int Woken[] = {25, 18, 12, 7, 3};
    T -= Beats::Rise(true);
    if (T < Off)
        return {Floor(Deepest) + 1.1 * Step * FMath::Square(FMath::Max(0., T) / Off), Ease(T, Off - .3, Off - .05)};
    if (const int Which = int((T - Off) / Each); Which < 5)
    {
        const double U = (T - Off) / Each - Which;
        return {Floor(Woken[Which]) + Step * (U - .62), 1 - Pulse(U, .06, .24, .86, .98), U < .06};
    }
    const double U = FMath::Min(1., (T - Off - 5 * Each) / In);
    return {-1.1 * Step * FMath::Square(1 - U), 1 - Ease(U, .04, .3), U < .04};
}

struct FLeg
{
    V At;
    double Yaw, Left; // Centimeters to go. Zero while standing.
    bool Back;
};
// The way to a mark for somebody who walks around the well or the fire of the camp.
V Past(V Middle, double Round, V At, V Goal)
{
    const V Off = (Middle - At) * V(1, 1, 0), Ahead = (Goal - At) * V(1, 1, 0);
    const double Far = Off.Size(), Way = Ahead.Size();
    // Whoever steps off the hoist has the well behind them already.
    if ((Off | Ahead) <= 0)
        return Ahead.GetSafeNormal();
    const V Near = FMath::ClosestPointOnSegment(Middle, At * V(1, 1, 0), Goal * V(1, 1, 0));
    if (Way < 1 || Far < Round * .9 || (Goal - Middle).Size2D() < Round || (Near - Middle * V(1, 1, 0)).Size2D() > Round - 1)
        return Ahead.GetSafeNormal();
    // Along the circle, or toward the place where the way meets it.
    const double Turn = FMath::RadiansToDegrees(asin(FMath::Min(1., Round / Far)));
    return Off.RotateAngleAxis(At.Y > Goal.Y ? -Turn : Turn, V(0, 0, 1)).GetSafeNormal();
}
// In the camp there are two things that nobody walks through: the well and the fire.
const V Fireside(-50, -372, 0);
V Around(V At, V Goal)
{
    const V Straight = ((Goal - At) * V(1, 1, 0)).GetSafeNormal(), Way = Past(Taproot::Hoist, 205, At, Goal);
    return Way.Equals(Straight, 1e-3) ? Past(Fireside, 96, At, Goal) : Way;
}
// Walk between two marks for ever, resting at each end. Each of a squad is at another part of the round.
FLeg Pace(V A, V B, double Time, double Speed, double Rest, int Index)
{
    static const double Parts[] = {0, .5, .25, .75, .4};
    const double Way = FMath::Max(1., (B - A).Size2D()), Walk = Way / Speed, Lap = 2 * (Walk + Rest);
    double T = FMath::Fmod(Time + Parts[Index % 5] * Lap, Lap);
    const bool Back = T >= Walk + Rest;
    if (Back)
    {
        T -= Walk + Rest;
        Swap(A, B);
    }
    const double Part = FMath::Min(1., T / Walk);
    return {FMath::Lerp(A, B, Part), FMath::RadiansToDegrees(atan2(B.Y - A.Y, B.X - A.X)), Way * (1 - Part), Back};
}
} // namespace Descent

// Missions count from one again in every account, so a number is no name.
static FString Ticket(const FJsonObject &Mission)
{
    FString Name = FString::Printf(TEXT("%d %s %d %s"), Mission.GetIntegerField(TEXT("id")), *Mission.GetStringField(TEXT("kind")), Mission.GetIntegerField(TEXT("layer")), *Mission.GetStringField(TEXT("build")));
    for (const auto &Value : Mission.GetArrayField(TEXT("squad")))
        Name += FString::Printf(TEXT(" %d"), int(Value->AsNumber()));
    return Name;
}

void AMeadowHUD::DeepScene()
{
    using namespace Descent;
    const auto Panel = Run.Object(TEXT("panel"));
    const View *Found = nullptr, *Here = nullptr;
    const bool Active = Panel && Panel->TryGetObjectField(TEXT("deep"), Found) && (*Found)->TryGetObjectField(TEXT("world"), Here);
    // Nothing from the road reaches down here.
    auto Daylight = [&](bool On) {
        for (USceneComponent *Part : {(USceneComponent *)KeyLight, (USceneComponent *)FillLight, (USceneComponent *)FaceLight,
                                      (USceneComponent *)RimLight, (USceneComponent *)BounceLight, (USceneComponent *)Sky, (USceneComponent *)AirVeil})
            Part->SetVisibility(On);
    };
    if (!Active)
    {
        if (DeepStage && ChoosesHero())
        {
            // Another account may come back. What this one has seen says nothing about it.
            DeepStage->Told.Reset();
            DeepStage->Broken.Reset();
        }
        if (AtDeep)
        {
            for (auto &Part : DeepParts)
                Cast<USceneComponent>(Part)->SetVisibility(false);
            Daylight(true);
            if (!InFlight && !ShrineMotion.Open && !AtHome && !AtForge && HuntStage < 0)
                SwitchSetCamera(RoadCamera);
            // A scene that was cut short, because the computer slept, is told again.
            if (const auto &Cut = DeepStage->Scene; Cut.Blocks())
            {
                DeepStage->Told.Remove(Cut.Trip);
                DeepStage->Broken.Remove(Cut.Seal);
            }
            DeepStage->Scene = {};
            DeepStage->Reading = false;
            DeepStage->Shown.Reset();
            DeepStage->Placed = false;
            DeepStage->Stop = MIN_int32;
            DeepStage->Sight = {};
            Carved::Forget();
        }
        AtDeep = false;
        return;
    }
    const View Deep = *Found, World = *Here;
    if (!DeepStage)
    {
        DeepStage = MakeShared<FDeepStage>();
        auto &S = *DeepStage;
        DeepCamera = GetWorld()->SpawnActor<ACameraActor>(Shaft, FRotator::ZeroRotator);
        auto *Eye = DeepCamera->GetCameraComponent();
        Eye->SetFieldOfView(Lens);
        Eye->bConstrainAspectRatio = true;
        Eye->SetAspectRatio(16.f / 9);
        Eye->PostProcessSettings = RoadCamera->GetCameraComponent()->PostProcessSettings;
        auto &Optics = Eye->PostProcessSettings;
        Optics.BloomIntensity = .22;
        Optics.VignetteIntensity = .20;
        Optics.ColorSaturation = FVector4(.98, .98, .98, 1);
        // Bright openings and dark corners share one picture.
        Optics.bOverride_LocalExposureHighlightContrastScale = Optics.bOverride_LocalExposureShadowContrastScale = true;
        Optics.LocalExposureHighlightContrastScale = .8;
        Optics.LocalExposureShadowContrastScale = .9;
        auto Part = [&](bool Solid = true) {
            auto *Made = MakePart(Solid);
            DeepParts.Add(Made);
            Made->SetWorldLocation(Shaft);
            return Made;
        };
        S.Halls.SetNum(7);
        for (auto &Hall : S.Halls)
        {
            Hall.Set.Make(Stage, DeepParts);
            Hall.Yard.Make(Stage, DeepParts);
            Hall.Crust.Make(Stage, DeepParts);
            Hall.Core.Make(Stage, DeepParts);
        }
        S.Rope = Part();
        for (auto **Slot : {&S.Air, &S.Smoke, &S.Marks})
            *Slot = Part(false);
        S.Smoke->SetMaterial(0, UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/M_Smoke.M_Smoke")), this));
        S.Deck.Make(Stage, DeepParts, TEXT("DeepDeck"));
        S.Gate.Make(Stage, DeepParts);
        S.Way.Make(Stage, DeepParts, nullptr, true);
        S.Way.Skin->SetScalarParameterValue(TEXT("Drop"), 0);
        S.Way.Body->SetCastShadow(false);
        for (const TCHAR *Name : {TEXT("DeepCampFar"), TEXT("DeepCampTree"), TEXT("DeepCampGround"), TEXT("DeepCampWinch"), TEXT("DeepCampHearth"), TEXT("DeepCampBooth")})
            S.Camp.AddDefaulted_GetRef().Make(Stage, DeepParts, Name);
        // The sky has a light of its own, and never stands in the way of another.
        S.Camp[0].Body->SetLightingChannels(false, false, true);
        S.Camp[0].Body->SetCastShadow(false);
        S.Pines = Part(false);
        S.Pines->SetLightingChannels(false, false, true);
        Meadow::Mesh Forest(false);
        Lakeside(Forest);
        Forest.Apply(S.Pines, Surface);
        auto Several = [&](TArray<Carved::FProp> &Row2, int Count, const TCHAR *Name) {
            for (int I = 0; I < Count; ++I)
                Row2.AddDefaulted_GetRef().Make(Stage, DeepParts, Name);
        };
        Several(S.Lamps, 15, TEXT("DeepLamp"));
        Several(S.Pale, 14, TEXT("DeepLamp"));
        Several(S.Wakes, 5, TEXT("DeepWake"));
        Several(S.Vigils, 3, TEXT("DeepWake"));
        Several(S.Crates, 10, TEXT("DeepCrate"));
        Several(S.Planks, 4, TEXT("DeepPlank"));
        Several(S.Mallets, 5, TEXT("DeepMallet"));
        Several(S.Flues, 3, TEXT("DeepChimney"));
        Several(S.Roots, 3, TEXT("DeepRoot"));
        Several(S.Seal, Stones, nullptr);
        Several(S.Gems, Cores().Num(), nullptr);
        for (int I = 0; I < S.Gems.Num(); ++I)
            S.Gems[I].Wear(FString::Printf(TEXT("DeepGem%02d"), Cores()[I].Layer));
        // 0 to 5 are the camp and halls without lamps of their own, 6 a site, 7 the
        // lantern under the hoist, 8 the fire in the root, and 9 the people on the hoist.
        for (int I = 0; I < 10; ++I)
        {
            auto *Lamp = NewObject<UPointLightComponent>(Stage);
            Lamp->SetMobility(EComponentMobility::Movable);
            Lamp->SetCastShadows(I == 0 || I == 3 || I == 7);
            Lamp->SetSourceRadius(I < 3 ? 25 : 14);
            Lamp->SetAttenuationRadius(I < 3 ? 1500 : I == 7 ? 520 : I == 8 ? 900 : I == 9 ? 400 : 760);
            Lamp->SetIndirectLightingIntensity(I < 7 ? 1 : 0);
            Lamp->SetVolumetricScatteringIntensity(0);
            Lamp->SetLightingChannels(true, true, false);
            Lamp->RegisterComponent();
            DeepParts.Add(Lamp);
            S.Lights.Add(Lamp);
        }
        auto Distant = [&](float Specular, bool Things, bool People, bool Beyond, bool Shadow = false) {
            auto *Sun = NewObject<UDirectionalLightComponent>(Stage);
            Sun->SetMobility(EComponentMobility::Movable);
            Sun->SetCastShadows(Shadow);
            Sun->SetSpecularScale(Specular);
            Sun->SetIndirectLightingIntensity(Shadow ? 1 : 0);
            Sun->SetVolumetricScatteringIntensity(0);
            Sun->SetLightingChannels(Things, People, Beyond);
            Sun->RegisterComponent();
            DeepParts.Add(Sun);
            return Sun;
        };
        S.Face = Distant(.30f, false, true, false);
        S.Rim = Distant(.45f, false, true, false);
        S.Beyond = Distant(0, false, false, true);
        S.Beyond->SetWorldRotation(FRotator(-35, 150, 0));
        S.Moon = Distant(.45f, true, true, false, true);
        S.Moon->SetWorldRotation(FRotator(-27, -131, 0));
        S.Night = Distant(0, true, true, false);
        S.Night->SetWorldRotation(FRotator(-40, 20, 0));
        S.Below = NewObject<USpotLightComponent>(Stage);
        S.Below->SetOuterConeAngle(60);
        S.Below->SetInnerConeAngle(25);
        S.Below->SetSourceRadius(20);
        S.Pane = NewObject<URectLightComponent>(Stage);
        S.Pane->SetBarnDoorAngle(88);
        S.Bounce = NewObject<URectLightComponent>(Stage);
        S.Bounce->SetSourceWidth(1200);
        S.Bounce->SetSourceHeight(600);
        S.Bounce->SetBarnDoorAngle(88);
        for (ULocalLightComponent *Lamp : {(ULocalLightComponent *)S.Below, (ULocalLightComponent *)S.Pane, (ULocalLightComponent *)S.Bounce})
        {
            Lamp->SetMobility(EComponentMobility::Movable);
            Lamp->SetIntensityUnits(ELightUnits::Candelas);
            Lamp->SetAttenuationRadius(1700);
            Lamp->SetCastShadows(Lamp != S.Bounce);
            Lamp->SetIndirectLightingIntensity(0);
            Lamp->SetVolumetricScatteringIntensity(0);
            Lamp->SetSpecularScale(Lamp == S.Bounce ? 0 : 1);
            Lamp->SetLightingChannels(true, true, false);
            Lamp->SetVisibility(false);
            Lamp->RegisterComponent();
            DeepParts.Add(Lamp);
        }
        S.Veil = NewObject<UExponentialHeightFogComponent>(Stage);
        S.Veil->SetMobility(EComponentMobility::Movable);
        S.Veil->SetFogHeightFalloff(.001f);
        S.Veil->SetFogCutoffDistance(0);
        S.Veil->RegisterComponent();
        DeepParts.Add(S.Veil);
    }
    auto &S = *DeepStage;
    ++S.Turn;
    const bool Still = Reviewing && !AnimatedReview, Calm = QuestPreferences::ReducedMotion();
    const double Draft = (Still || Calm) ? 0. : Clock;
    const bool Opening = !AtDeep;
    if (Opening)
    {
        AtDeep = true;
        Daylight(false);
        SwitchSetCamera(DeepCamera);
        S.LastClock = Clock;
        S.Known.Reset();
        S.Frames = 0;
        S.Opened = Clock;
    }
    // Light gathers over a few frames, and in the first ones not everything has been read. Nobody has to watch that.
    const bool Blind = !Still && ++S.Frames < (S.Warm ? 4 : 16) && Clock - S.Opened < 3;
    if (Blind)
        S.Woke = S.Moved = Clock;
    else
        S.Warm = true;
    const double Dt = FMath::Clamp(Clock - S.LastClock, 0., .1);
    S.LastClock = Clock;

    // ── What Quest says ────────────────────────────────────────────────────
    const auto &Rows = World->GetArrayField(TEXT("layers"));
    // Quest's order changes with every hire. Nobody at the fire should move for that.
    List Mercs;
    for (const int Index : Trials::Standing(World->GetArrayField(TEXT("mercs"))))
        Mercs.Add(World->GetArrayField(TEXT("mercs"))[Index]);
    Wardrobe::Choose(*World);
    const auto &Pool = World->GetArrayField(TEXT("recruits"));
    const auto &Missions = World->GetArrayField(TEXT("missions"));
    // Lost, and nobody at the fire knows it before the report is read.
    const auto &Missing = World->GetArrayField(TEXT("missing"));
    const auto &Orders = World->GetArrayField(TEXT("orders"));
    const FString Mode = Deep->GetStringField(TEXT("mode"));
    const int Cursor = Deep->GetIntegerField(TEXT("selected"));
    const int Rank = int(Deep->GetNumberField(TEXT("rank")));
    const bool Gateway = World->GetBoolField(TEXT("gateway"));
    int Cleared = 0, Frontier = 1;
    for (const auto &Value : Rows)
    {
        const auto Row = Value->AsObject();
        if (Row->GetBoolField(TEXT("cleared")))
            Cleared = FMath::Max(Cleared, Row->GetIntegerField(TEXT("layer")));
    }
    Frontier = Cleared + 1;
    const View *Modal = nullptr;
    const bool Dialog = Deep->TryGetObjectField(TEXT("modal"), Modal) && Modal && *Modal;
    const bool Report = Dialog && (*Modal)->GetStringField(TEXT("kind")) == TEXT("Report");
    const View Told = Report && Missions.Num() ? Missions[0]->AsObject() : nullptr;
    const bool Setback = Report && (*Modal)->GetStringField(TEXT("badge")) == TEXT("Failure");
    const bool Evening = !Dialog && DeepErrands && DeepErrands->Evening;
    const int64 Now = int64(World->GetNumberField(TEXT("now")));
    auto Squad = [](const View &Mission) {
        TArray<int> Out;
        for (const auto &Value : Mission->GetArrayField(TEXT("squad")))
            Out.Add(int(Value->AsNumber()));
        return Out;
    };

    if (Report && !Still)
        Trials::Mourn(*Deep);
    S.Sight.Lost = Trials::Memorial(*Deep);

    // ── Which moment deserves a scene ──────────────────────────────────────
    auto Begin = [&](EScene Kind, int Real, const TArray<int> &Crew, double Length, const FString &Line = {}, int Build = -1) {
        S.Scene = {Kind, Seat(Real), Build, Crew, Clock, Length, Line, Real};
        S.From = S.View;
        S.Nudged = -100;
        S.Waited = 0;
    };
    if (S.Scene.Kind != EScene::None && Clock - S.Scene.At >= S.Scene.Length)
    {
        // A successful Gateway expedition now opens the way and wakes the
        // final core in one report. Replays have no trip and stay independent.
        if (S.Scene.Kind == EScene::Gate && !S.Scene.Trip.IsEmpty() && Told && S.Scene.Trip == Ticket(*Told) && !S.Broken.Contains(Deepest))
        {
            const FString Trip = S.Scene.Trip;
            Begin(EScene::Origin, Deepest, Squad(Told), Finale, (*Modal)->GetStringField(TEXT("body")));
            S.Scene.Trip = Trip;
            S.Scene.Seal = 0;
            if (DeepCall)
                ++DeepCall->Watched;
        }
        else
        {
            S.Scene = {};
            S.From = S.View;
            S.Moved = Clock;
        }
    }
    if (Opening && !Report)
        S.Told.Reset();
    const FString Trip = Told ? Ticket(*Told) : FString();
    for (auto Seal = S.Broken.CreateIterator(); Seal; ++Seal)
        if (*Seal ? *Seal > Cleared : !Gateway)
            Seal.RemoveCurrent(); // Another account.
    if (Told && !S.Told.Contains(Trip) && !S.Scene.Blocks())
    {
        S.Told.Add(Trip);
        if (S.Reading) // The next report lies under the finger that closed the last one.
            S.Reading = S.Busy = false;
        const FString Type = Told->GetStringField(TEXT("kind"));
        const int Layer = Told->GetIntegerField(TEXT("layer")), Build = Kind(Told->GetStringField(TEXT("build")));
        const bool Won = (*Modal)->GetStringField(TEXT("badge")) == TEXT("Success");
        // Quest lets a second squad go to the same seal. It opens only once.
        const bool Beyond = Type == TEXT("GAT"), First = Told->GetBoolField(TEXT("opens")) && !S.Broken.Contains(Beyond ? 0 : Layer);
        if (First)
            S.Broken.Add(Beyond ? 0 : Layer);
        FString Line = (*Modal)->GetStringField(TEXT("body"));
        if (Line.IsEmpty())
            Line = Trials::Uncharted(Layer);
        const auto Crew = Squad(Told);
        if (First && !Beyond)
        {
            const bool Last = Layer == Deepest, Well = CoreAt(Layer) != nullptr;
            if (Well && DeepCall)
                ++DeepCall->Watched;
            Begin(Last ? EScene::Origin : Well ? EScene::Core : EScene::Break, Layer, Crew, Last ? Finale : Well ? 13.6 : 8.4, Line);
        }
        else if (First)
            Begin(EScene::Gate, Deepest, Crew, Crossing(Crew.Num()), Line);
        else if (Type == TEXT("BLD") && Won && Build >= 0)
            Begin(EScene::Raise, Layer, Crew, 4.4, Line, Build);
        else if (Beyond ? !Gateway : Type == TEXT("BRK") && Layer == Frontier)
        {
            // The first sentence of the report. There is another one for each time that it holds.
            if (const int Stop = Line.Find(TEXT(". ")); Stop != INDEX_NONE)
                Line.LeftInline(Stop + 1);
            Begin(EScene::Hold, Layer, Crew, 6.6, Line, Beyond ? 1 : -1);
        }
        else
            Begin(EScene::Return, Layer, Crew, 2.6);
        S.Scene.Trip = Trip;
        S.Scene.Seal = First ? Beyond ? 0 : Layer : INDEX_NONE;
    }
    for (const auto &Value : Missions)
    {
        const auto Mission = Value->AsObject();
        const int Id = Mission->GetIntegerField(TEXT("id"));
        if (S.Known.Contains(Id))
            continue;
        S.Known.Add(Id);
        if (!Opening && !Report && !Still && !S.Scene.Blocks())
        {
            const int Layer = Mission->GetIntegerField(TEXT("layer"));
            Begin(EScene::Ride, Layer, Squad(Mission), Layer > 4 ? FMath::Min(5.6, 2.9 + .1 * Layer) : 2.5 + .1 * Layer);
        }
    }
    if (!Opening && !Still && Rank > S.Rank && !S.Scene.Blocks())
        Begin(EScene::Rank, 0, {}, 6.4, FString::Printf(TEXT("Room for %.0f people, and for %.0f squads at once"), Deep->GetNumberField(TEXT("rosterMax")), Deep->GetNumberField(TEXT("capacity"))));
    S.Rank = Rank;
    // A still or a rehearsal can ask for one moment of a scene.
    const View *Posed = nullptr;
    if (Reviewing && Run.Frame->TryGetObjectField(TEXT("deepScene"), Posed))
    {
        const int Which = (*Posed)->GetIntegerField(TEXT("kind"));
        const double At = (*Posed)->GetNumberField(TEXT("at"));
        TArray<int> Crew;
        for (const auto &Value : (*Posed)->GetArrayField(TEXT("squad")))
            Crew.Add(int(Value->AsNumber()));
        S.Scene = {EScene(Which), (*Posed)->GetIntegerField(TEXT("layer")), (*Posed)->GetIntegerField(TEXT("build")), Crew, Clock - At, 60,
                   (*Posed)->GetStringField(TEXT("line")), (*Posed)->GetIntegerField(TEXT("layer"))};
        S.Scene.Layer = Seat(S.Scene.Real);
        (*Posed)->TryGetNumberField(TEXT("length"), S.Scene.Length);
    }
    else if (Still)
        S.Scene = {};
    // A scene waits until there is something to see.
    if (Blind && !Posed && S.Scene.Kind != EScene::None)
        S.Scene.At = Clock;
    const auto &Scene = S.Scene;
    const double T = Clock - Scene.At;
    const bool Breaking = Scene.Kind == EScene::Break || Scene.Kind == EScene::Core || Scene.Kind == EScene::Origin;
    // A seal that falls shut again, or the Gateway, which has a building's place in the scene.
    const bool Holding = Scene.Kind == EScene::Hold, Shutting = Holding && Scene.Build < 0, Feeble = Holding && Told && Told->GetBoolField(TEXT("weak"));
    // The picture holds back what a scene is about to show.
    const int Lit = Breaking && T < Burst + .5 ? FMath::Min(Cleared, Scene.Real - 1) : Cleared;

    // Several squads can work on one floor. A fight takes its ground first.
    struct FPost
    {
        EGround Ground = EGround::Middle;
        EHunt Hunt = EHunt::Left;
        bool Second = false;
    };
    TMap<int, FPost> Posts;
    {
        TArray<View> All;
        for (const auto &Value : Missions)
            All.Add(Value->AsObject());
        All.Sort([](const View &L, const View &R) { return L->GetIntegerField(TEXT("id")) < R->GetIntegerField(TEXT("id")); });
        TMap<int, int> Taken, Sites, Hunts, Hunted, Fights;
        TSet<int> Seals, Gates;
        auto Bit = [](EGround Ground) { return 1 << int(Ground); };
        auto Hunt = [&](int Layer, int Before) {
            return Seals.Contains(Layer) ? Before || Gates.Contains(Layer) ? EHunt::Astray : EHunt::Aside
                   : Gates.Contains(Layer) ? Before ? EHunt::Astray : EHunt::Right
                   // Not where somebody carries boards.
                   : Before + bool(Sites.FindRef(Layer)) > 1  ? EHunt::Astray
                   : Sites.FindRef(Layer) & Bit(EGround::Left) ? EHunt::Right
                   : Sites.FindRef(Layer)                     ? EHunt::Left
                                                              : EHunt(Before);
        };
        for (const auto &One : All)
        {
            const int Layer = One->GetIntegerField(TEXT("layer"));
            const FString Type = One->GetStringField(TEXT("kind"));
            if (Type == TEXT("BRK") || Type == TEXT("GAT"))
            {
                Taken.FindOrAdd(Layer) |= Bit(EGround::Middle) | Bit(Type == TEXT("GAT") ? EGround::Left : EGround::Right);
                (Type == TEXT("GAT") ? Gates : Seals).Add(Layer);
            }
            // Whoever builds needs the room around the site.
            else if (const int Building = Kind(One->GetStringField(TEXT("build"))); Building >= 0)
            {
                const int Side = Building > 1 ? Bit(EGround::Right) : Bit(EGround::Left);
                Sites.FindOrAdd(Layer) |= Side;
                Taken.FindOrAdd(Layer) |= Bit(EGround::Middle) | Side | (Building == 3 ? Bit(EGround::Far) : 0);
            }
        }
        for (const auto &One : All)
            if (const int Layer = One->GetIntegerField(TEXT("layer")); One->GetStringField(TEXT("kind")) == TEXT("EXP"))
            {
                const EHunt Where = Hunt(Layer, Hunts.FindOrAdd(Layer)++);
                Taken.FindOrAdd(Layer) |= Bit(EGround::Middle) | Bit(Where == EHunt::Astray ? EGround::Far : Where == EHunt::Right ? EGround::Right : EGround::Left);
            }
        for (const auto &One : All)
        {
            const int Layer = One->GetIntegerField(TEXT("layer"));
            const FString Type = One->GetStringField(TEXT("kind"));
            FPost &Berth = Posts.Add(One->GetIntegerField(TEXT("id")));
            if (Type == TEXT("BRK") || Type == TEXT("GAT"))
                Berth.Second = Fights.FindOrAdd(Layer)++ > 0;
            else if (Type == TEXT("EXP"))
            {
                Berth.Hunt = Hunt(Layer, Hunted.FindOrAdd(Layer)++);
                Berth.Ground = EGround::Far;
            }
            else if (Type == TEXT("SUP") || Type == TEXT("RCN"))
                // Beyond the crevasse they are clear of the first squad and of the ledger. On the near side of it there is the least room.
                for (const EGround Ground : {EGround::Middle, EGround::Far, EGround::Left, EGround::Right})
                    if (int &Bits = Taken.FindOrAdd(Layer); !(Bits & Bit(Ground)) || Ground == EGround::Right)
                    {
                        Bits |= Bit(Ground) | (Ground == EGround::Middle ? Bit(EGround::Right) : 0);
                        Berth.Ground = Ground;
                        break;
                    }
        }
    }
    TSet<int> Towers; // Where one is being built. Whoever builds a bridge there works from its other end.
    for (const auto &Value : Missions)
        if (Kind(Value->AsObject()->GetStringField(TEXT("build"))) == 2)
            Towers.Add(Value->AsObject()->GetIntegerField(TEXT("layer")));
    // The middle of the ground that a squad has taken, from left to right.
    auto Midst = [&](const View &One) {
        const FPost Berth = Posts.FindRef(One->GetIntegerField(TEXT("id")));
        const FString Type = One->GetStringField(TEXT("kind"));
        if (const int Building = Kind(One->GetStringField(TEXT("build"))); Building >= 0)
            return (Building == 3 && Towers.Contains(One->GetIntegerField(TEXT("layer"))) ? 1. : .6) * Taproot::Plot(Building).Y;
        if (Type == TEXT("EXP"))
            return Berth.Hunt == EHunt::Left ? -420. : Berth.Hunt == EHunt::Right ? 160. : Berth.Hunt == EHunt::Aside ? -640. : 670.;
        if (Type == TEXT("BRK") || Type == TEXT("GAT"))
            return Berth.Second ? -450. : Type == TEXT("GAT") ? -180. : 60.;
        return Berth.Ground == EGround::Left ? -780. : Berth.Ground == EGround::Right ? 275. : Berth.Ground == EGround::Far ? 670. : 0.;
    };

    // ── Where the camera stands ────────────────────────────────────────────
    int Focus = 0;
    View Mission, Order;
    if (Mode == TEXT("Active") && Missions.IsValidIndex(Cursor))
    {
        Mission = Missions[Cursor]->AsObject();
        Focus = Seat(Mission->GetIntegerField(TEXT("layer")));
    }
    else if (Mode == TEXT("Active"))
        Focus = 0;
    else if (Mode == TEXT("Deploy") && Orders.IsValidIndex(Cursor))
    {
        Order = Orders[Cursor]->AsObject();
        Focus = Seat(Order->GetIntegerField(TEXT("layer")));
    }
    else if (Mode == TEXT("Layers") && Rows.IsValidIndex(Cursor))
        Focus = Seat(Rows[Cursor]->AsObject()->GetIntegerField(TEXT("layer")));
    else if (Mode == TEXT("Roster") && Deep->GetArrayField(TEXT("rows")).IsValidIndex(Cursor))
    {
        // Whoever is away is worth a look at their work.
        const int Id = Deep->GetArrayField(TEXT("rows"))[Cursor]->AsObject()->GetIntegerField(TEXT("id"));
        for (const auto &Value : Missions)
            if (const auto One = Value->AsObject(); Squad(One).Contains(Id))
            {
                Mission = One;
                Focus = Seat(One->GetIntegerField(TEXT("layer")));
            }
    }
    if (Report || Evening)
        Focus = 0;
    Focus = FMath::Clamp(Focus, 0, Deepest);
    const int Truly = !Focus ? 0
                      : Mission ? Mission->GetIntegerField(TEXT("layer"))
                      : Order   ? Order->GetIntegerField(TEXT("layer"))
                                : Rows[Cursor]->AsObject()->GetIntegerField(TEXT("layer"));
    // The layer in Quest that a hall stands for in this picture.
    auto Truth = [&](int Hall) {
        return Scene.Blocks() && Hall == Scene.Layer        ? Scene.Real
               : Breaking && Hall == Scene.Below()          ? Scene.Real + 1
               : Focus && Hall == Focus && !Scene.Blocks() ? Truly
                                                            : Hall;
    };
    const bool Crowd = Mercs.Num() > Few;
    // Hours at a seal are long. Each quarter of them has a picture of its own.
    const FString Work2 = Focus > 0 && Mission && !Posts.FindRef(Mission->GetIntegerField(TEXT("id"))).Second ? Mission->GetStringField(TEXT("kind")) : FString();
    const EHunt Trail = Mission ? Posts.FindRef(Mission->GetIntegerField(TEXT("id"))).Hunt : EHunt::Astray;
    const bool Vigil2 = Work2 == TEXT("GAT"), Chase = Work2 == TEXT("EXP") && Trail != EHunt::Astray, Siege = Vigil2 || Chase || Work2 == TEXT("BRK");
    const int Watch2 = Siege ? FMath::Clamp(int(4 * Mission->GetNumberField(TEXT("fill"))), 0, 3) : 0;
    bool Leftmost = false;
    if (Focus > 0 && Mode == TEXT("Layers"))
        for (const auto &Value : Missions)
            Leftmost |= Value->AsObject()->GetIntegerField(TEXT("layer")) == Truly && Midst(Value->AsObject()) < -350;
    TArray<int> Picked;
    if (Mode == TEXT("Squad") && !Evening)
        for (const auto &Value : Deep->GetObjectField(TEXT("detail"))->GetArrayField(TEXT("rows")))
            Picked.Add(Value->AsObject()->GetIntegerField(TEXT("id")));
    const auto &Picks2 = Deep->GetArrayField(TEXT("rows"));
    const int Looked = (Mode == TEXT("Roster") || Mode == TEXT("Squad")) && !Scene.Blocks() && !Report && !Evening && Picks2.IsValidIndex(Cursor) ? Picks2[Cursor]->AsObject()->GetIntegerField(TEXT("id")) : INDEX_NONE;
    // Nobody else can come along: closer to those who go. Whoever is looked at in the camp brings the camp back.
    const bool Full = Picked.Contains(Looked) && (Picked.Num() == Picks2.Num() || Picked.Num() == Party);
    FView Goal;
    if (Evening)
        // The fire, everybody around it, and the tree with all six.
        Goal = {V(20, -72, 300), 2800, -4, 0};
    else if (Watch2)
    {
        // Closer to the enemy, then down to the cracks, then back until the last blow.
        static const FView Sieges[] = {{V(10, 66, 214), 2360, -8, 7}, {V(30, 62, 140), 2360, -11.5, -6}, {V(20, 60, 176), 2560, -7, -9}};
        // At the Gateway: closer to whoever asks, then up to the stars in the ring, then back, into the wind.
        static const FView Vigils[] = {{V(160, -176, 262), 2360, -8, 7}, {V(240, -170, 330), 2240, -3, -5}, {V(60, -120, 236), 2700, -6, -9}};
        // On a hunt: closer when it has found them, then low and around it, then back when they have what they came for.
        static const FView Hunts[] = {{V(-20, 0, 196), 2320, -8, 8}, {V(0, 0, 150), 2380, -11, -7}, {V(-20, 0, 180), 2560, -7, 6}};
        Goal = (Vigil2 ? Vigils : Chase ? Hunts : Sieges)[Watch2 - 1];
        if (Chase)
            Goal.Target.Y = Trail == EHunt::Left ? -400 : Trail == EHunt::Right ? 130 : -470;
        Goal.Target.Z += Floor(Focus);
    }
    else if (Focus > 0)
    {
        // The ledger and the card leave the middle of the picture alone.
        const bool Gauge = Mode == TEXT("Layers");
        const int Site = Order ? Kind(Order->GetStringField(TEXT("build"))) : -1;
        const double Shift = Mission ? FMath::Clamp(.75 * Midst(Mission), -380., 380.) : Site >= 0 ? .45 * Taproot::Plot(Site).Y : Order && Focus == Deepest ? -140 : Gauge ? -12 : 0;
        // A squad that hunts on the left would fight behind the list of the layers.
        Goal = {V(60, 22 + Shift - 80 * Leftmost, Floor(Focus) + 262), 2960. + 300 * Leftmost, -9.5, 0};
    }
    else if (Report)
        Goal = {V(0, 196, 176), 1960, -9, 0};
    else if (Mode == TEXT("Recruit"))
        Goal = {V(40, 580, 176), 2060, -8.5, 0};
    else if (Full)
        Goal = {V(0, 104, 168), 1720, -8.5, 0};
    else if (Mode == TEXT("Squad"))
        Goal = {V(0, Mercs.Num() > 12 ? -255. : Crowd ? -200. : Mercs.Num() > 4 ? -180. : -120., 176), Crowd ? 2720. : Mercs.Num() > 4 ? 2300. : 2140., -9, 0};
    else
        Goal = {V(0, Crowd ? -370. : -240., 178), Crowd ? 2520. : 2040., -8.5, 0};
    const int Stop = Focus * 10 + 10000 * FMath::RoundToInt(Focus && !(Mode == TEXT("Layers")) ? Goal.Target.Y : 0) + (Focus ? Mode == TEXT("Layers") : Report ? 1 : Mode == TEXT("Recruit") ? 2 : Mode == TEXT("Squad") ? 3 : 4) + 5000 * Crowd * !Focus + 1000000 * (Watch2 + 4 * Vigil2 + 8 * Chase) + 700 * Leftmost + 2500 * Evening + 1250 * (Mode == TEXT("Squad") && Mercs.Num() > 4) + 600 * Full;
    if (Stop != S.Stop)
    {
        S.From = S.View;
        S.Moved = Clock;
        S.Stop = Stop;
        S.Came = S.Focus == Focus ? -1 : S.Focus;
        S.MarkKey = -1;
    }
    if (!S.Placed || Still)
    {
        // Come in along the root, from above.
        S.From = Goal;
        S.From.Target += V(0, 0, Still ? 0 : 420);
        S.From.Distance *= Still ? 1 : 1.12;
        S.View = Still ? Goal : S.From;
        S.Moved = Still ? -100 : Clock;
        S.Placed = true;
        S.Came = -1;
    }
    S.Focus = Focus;
    const double Far = FMath::Abs(Goal.Target.Z - S.From.Target.Z);
    // Nobody can look at ten floors in a second, and they would not all be there in time. The light
    // goes out one floor from here, and comes back one floor from there, as soon as that hall stands.
    const bool Leaps = Far > 2.6 * Step;
    const double Glide = Leaps ? 1.7 : FMath::Clamp(.62 + .24 * FMath::Loge(1 + Far / 300), .6, 1.9);
    S.Sight.Dark = 0;
    S.Chimney = 0;
    if (constexpr double Cut = .45; Leaps && Clock - S.Moved < Glide)
    {
        double U = (Clock - S.Moved) / Glide;
        if (U < Cut)
            S.Waited = 0;
        else if (U < Cut + .1 && Focus && !Carved::Ready(Focus) && S.Waited < 4)
        {
            S.Waited += Dt;
            S.Moved = Clock - Cut * Glide;
            U = Cut;
        }
        const double Way = 1.1 * Step * FMath::Sign(Goal.Target.Z - S.From.Target.Z);
        S.View = U < Cut ? S.From : Goal;
        S.View.Target.Z += U < Cut ? Way * FMath::Square(U / Cut) : -Way * FMath::Square(1 - (U - Cut) / (1 - Cut));
        S.Sight.Dark = Pulse(U, .16, Cut - .04, Cut + .03, .84);
    }
    else
    {
        S.View = S.From.Toward(Goal, Ease(Clock - S.Moved, 0, Glide));
    }
    S.Sight.Arriving = Report && !Scene.Blocks() && !Still && Far > 400 && Clock - S.Moved < Glide * .8;
    if (!Evening || Scene.Blocks())
        S.Seated = Clock;
    if (Evening && Scene.Blocks())
        DeepErrands->ReadAt = Clock; // The press that ends the scene does not end the evening as well.
    const double Sat = Still ? 100 : Clock - S.Seated;
    const bool Reading = Report && !Scene.Blocks();
    if (Reading && !S.Reading)
    {
        S.ReadFrom = Still ? -100 : Clock;
        S.Torn = S.Busy;
    }
    S.Reading = Reading;
    S.Shown = Reading ? Trip : FString();
    if (!Report)
        S.Busy = Dialog || Mode == TEXT("Squad") || (DeepErrands && (DeepErrands->Rising || DeepErrands->Wooed || DeepErrands->Daring));
    double Shake = 0;
    if (Scene.Blocks())
    {
        const V Site(60, 0, Floor(Scene.Layer) + 250);
        auto &Eye = S.View;
        // In the dark, the whole scene waits for the hall where the light comes back.
        auto Through2 = [&](const FFlight &Way, double Goal2) {
            S.Sight.Dark = Way.Dark;
            S.Chimney = Way.Chimney;
            const int There = FMath::RoundToInt(-Goal2 / Step);
            if (Way.Blind && There > 0 && !Still && S.Waited < 6 && !(Carved::Ready(There) && Carved::Ready(FMath::Max(1, There - 1))))
            {
                S.Waited += Dt;
                S.Scene.At += Dt;
            }
            return Way.Z;
        };
        if (Scene.Kind == EScene::Ride)
        {
            S.Hoist = Through2(Fly(0, Floor(Scene.Layer), (T - .5) / (Scene.Length - .8), 4.6), Floor(Scene.Layer));
            const FView Above{V(10, 0, S.Hoist + 170), 1650, -11, 0}, Rest{V(60, 0, Floor(Scene.Layer) + 268), 2560, -9.5, 0};
            Eye = S.From.Toward(Above, Ease(T, 0, .55)).Toward(Rest, Ease(T, Scene.Length - .9, Scene.Length));
        }
        else if (Scene.Kind == EScene::Raise)
        {
            const bool Tower = Scene.Build == 2;
            const V Plot = Taproot::Plot(Scene.Build) + V(-10, 0, Floor(Scene.Layer) + (Tower ? 236 : 128));
            Eye = S.From.Toward({Plot, (Tower ? 2050. : 1640.) - 40 * T, Tower ? -10. : -14., FMath::Lerp(8., -4., Ease(T, 0, 4.4))}, FMath::Abs(Plot.Z - S.From.Target.Z) > 900 ? 1 : Ease(T, 0, .7));
        }
        else if (Scene.Kind == EScene::Rank)
            // Along the fire, close to the people that it is about.
            Eye = S.From.Toward({V(20, FMath::Lerp(-620., -300., Ease(T, .2, 6.2)), 150), FMath::Lerp(1500., 1880., Ease(T, .2, 6.2)), -5, FMath::Lerp(-9., 5., Ease(T, .2, 6.2))}, Ease(T, 0, .9));
        else if (Scene.Kind == EScene::Gate)
        {
            // Past the squad and the root, until the way in fills the picture. The hoist goes back up, out of its way.
            S.Hoist = Floor(Deepest) + 1000 * FMath::Square(Ease(T, .4, 5.4));
            const V Way = Taproot::Portal + V(-150, 40, Floor(Deepest) - 36);
            Eye = {FMath::Lerp(V(120, -40, Floor(Deepest) + 290), Way, Ease(T, .2, 6.)), FMath::Lerp(2900., 1720., Ease(T, .2, 12.)), FMath::Lerp(-9., -2., Ease(T, 0, 9)),
                   FMath::Lerp(6., -7., Ease(T, 0, 13.))};
        }
        else if (Scene.Kind == EScene::Hold && Scene.Build > 0)
        {
            // Toward the ring, as if it were about to open. It is not.
            S.Hoist = Floor(Deepest) + 1000;
            const FView Wide2{V(110, -60, Floor(Deepest) + 280), 2760, -9, 5}, Ring{Taproot::Portal + V(-150, -20, Floor(Deepest) - 20), 2160, -5, -3};
            // In the end the people stand above the words.
            const FView Before{V(110, -60, Floor(Deepest) + 172), 2700, -8, 3};
            Eye = Wide2.Toward(Ring, Ease(T, .3, 2.9)).Toward(Before, Ease(T, Slam + .3, Slam + 2.2));
            Shake = .5 * Pulse(T, Slam - .04, Slam, Slam + .1, Slam + .9);
        }
        else if (Scene.Kind == EScene::Hold)
        {
            // It begins like the scene of a seal that breaks.
            S.Hoist = Floor(Scene.Layer);
            const FView Fight{Site + V(-20, 0, -126), 1960 - 80 * FMath::Min(T, 3.), -12, FMath::Lerp(7., -5., Ease(T, 0, 3.4))};
            Eye = Fight.Toward({Site + V(-20, 50, -66), 2260, -11, -8}, Ease(T, Slam + .4, Scene.Length));
            Shake = .9 * Pulse(T, Slam - .04, Slam, Slam + .1, Slam + 1.);
        }
        else
        {
            // Low enough that the seal shows below the hoist.
            const FView Fight{Site + V(-20, 0, -126), 1960 - 80 * FMath::Min(T, 3.), -12, FMath::Lerp(7., -5., Ease(T, 0, 3.4))};
            const int Below = Scene.Below();
            const FView Next{V(60, 0, Floor(Below) + 268), 2560, -9.5, 0};
            Shake = Pulse(T, Burst - .1, Burst, Burst + .1, Burst + 1.2);
            Eye = Fight;
            if (Scene.Kind == EScene::Break)
            {
                S.Hoist = FMath::Lerp(Floor(Scene.Layer), Floor(Below), Ease(T, Follow, Landed));
                Eye = Fight.Toward({V(20, 0, S.Hoist + 190), 1900, -10, 0}, Ease(T, Burst + .3, Follow + .8)).Toward(Next, Ease(T, Landed - .6, 8.2));
            }
            else
            {
                // First the core, then its light all the way up, then home.
                // From the side, so that the rope of the hoist hangs clear of it.
                const FView Close{V(190, 40, Floor(Scene.Layer) + 345), 900, -3, -27};
                const bool Last = Scene.Kind == EScene::Origin;
                const double Rise = Beats::Rise(Last), Top = Beats::Top(Last);
                FView Above{V(150, 62, 345), FMath::Lerp(900., 1700., Ease(T, Rise, Top)), -5, 0};
                if (!Last && T < 9.8)
                    Above.Target.Z = Through2(Fly(Floor(Scene.Layer) + 345, 345, (T - Rise) / (Top - Rise)), 0);
                if (Last)
                {
                    // The last time, everybody rides home in front of it.
                    const FFlight Way = Homeward(T);
                    S.Hoist = Through2(Way, Way.Z);
                    // Straight on, so that every floor parts in front of them.
                    Above = {V(60, 0, S.Hoist + 196), FMath::Lerp(1500., 1900., Ease(T, Rise, Top)), -5, 0};
                }
                Eye = Fight.Toward(Close, Ease(T, Burst + .8, Burst + 1.9)).Toward(Above, Ease(T, Rise - .1, Rise + (Last ? .9 : .5)));
                if (Last) // Past the hoist, so that all six can be seen at once.
                    Eye = Eye.Toward({V(140, 110, 176), 2560 - 34 * FMath::Max(0., T - Top), .5, -31}, Ease(T, Top - .9, Top + 1.3));
                if (!Last)
                {
                    S.Hoist = FMath::Lerp(Floor(Scene.Layer), Floor(Below), Ease(T, 10.4, 12.4));
                    if (T > 9.8)
                    {
                        FView Down = Next;
                        Down.Target.Z = Through2(Fly(345, Next.Target.Z, (T - 9.8) / 2.6), Floor(Below));
                        Eye = Eye.Toward(Down, Ease(T, 9.8, 11.));
                        Eye.Target.Z = Down.Target.Z;
                    }
                }
                Shake += .4 * Pulse(T, Burst + 1.3, Burst + 1.7, Rise, Rise + .8);
            }
        }
    }
    if (!Still)
        S.Sight.Dark = FMath::Max(S.Sight.Dark, 1 - Ease(Clock - S.Woke, 0, .45));
    const FView &Eye = S.View;
    const V Jolt = Still || Calm ? V::ZeroVector : V(0, sin(Clock * 61), cos(Clock * 53)) * 15 * Shake;
    const FRotator Aim(Eye.Pitch, Eye.Yaw, 0);
    const V Post = Shaft + Eye.Target - Aim.Vector() * Eye.Distance + Jolt;
    DeepCamera->SetActorLocationAndRotation(Post, Aim);
    DeepCamera->GetCameraComponent()->PostProcessSettings.DepthOfFieldFocalDistance = Eye.Distance;
    const double Level = FMath::Clamp((268 - Eye.Target.Z) / Step, 0., double(Deepest));
    const int Near = FMath::RoundToInt(Level);

    // ── The chimney between two halls that lie far apart ───────────────────
    S.Run = S.Chimney ? S.Run + Rush * Dt * S.Chimney : 0;
    const int Flue = FMath::FloorToInt((Eye.Target.Z - S.Run) / Step);
    for (int I = Flue - 1; I <= Flue + 1; ++I)
    {
        // Each piece keeps its place until it is out of the picture.
        const int Slot = ((I % 3) + 3) % 3;
        for (auto *One : {&S.Flues[Slot], &S.Roots[Slot]})
        {
            One->Body->SetVisibility(S.Chimney != 0);
            if (S.Chimney)
                One->Body->SetWorldLocation(Shaft + Up * (S.Run + I * Step));
        }
    }

    // ── The halls that the camera can see ──────────────────────────────────
    const int Dug = FMath::Min(Deepest, FMath::Max(Frontier, 1));
    int Budget = Opening || Still ? 9 : 1;
    auto Request = [&](int Layer) {
        if (Layer < 1 || Layer > Deepest + 1)
            return;
        const bool Open = Layer <= Dug;
        FHall *Slot = S.Halls.FindByPredicate([&](const FHall &One) { return One.Layer == Layer; });
        // A broken seal turns the rock below it into a hall, in the same place.
        const bool Stale = Slot && Slot->Dug != Open;
        if (!Slot || Stale)
        {
            if (Budget <= 0 && !Stale)
                return;
            --Budget;
            for (auto &One : S.Halls)
                if (!Slot || (!Stale && One.Seen < Slot->Seen))
                    Slot = &One;
            Slot->Layer = Layer;
            Slot->Dug = Open;
            // Nobody looks through a seal into nothing while the hall below it is still being read.
            const bool Veiled = Open && (Stale || (Breaking && Layer == Scene.Below() && !Carved::Ready(Layer)));
            Slot->Veil = Veiled ? 3 : 0;
            const V Place = Shaft + Up * Floor(Layer);
            if (!Open || Veiled)
                Slot->Crust.Wear(FString::Printf(TEXT("DeepBedrock%s"), Region(FMath::Min(Layer, Deepest))));
            Slot->Crust.Body->SetWorldLocation(Place);
            if (CoreAt(Layer))
                Slot->Core.Wear(FString::Printf(TEXT("DeepCore%02d"), Layer));
            Slot->Core.Body->SetWorldScale3D(V(1));
            Slot->Core.Body->SetWorldLocation(Place + Nest);
        }
        Slot->Seen = S.Turn;
    };
    if (Scene.Kind == EScene::Origin)
        for (const auto &One : Cores())
            if (One.Layer < Deepest && Floor(One.Layer) > S.Hoist - Step)
                Carved::Prepare(One.Layer);
    if (Scene.Kind == EScene::Ride || Scene.Kind == EScene::Core)
        for (const int Layer : {Scene.Layer - 1, Scene.Below()})
            if (Layer >= 1 && Layer <= Dug)
                Carved::Prepare(Layer);
    // Read what the camera reaches next, long before it does.
    for (const int Layer : {Near, Near + 1, Near - 1, Near + 2, Scene.Blocks() ? Scene.Layer : Focus, Near + 3})
        if (Layer >= 1 && Layer <= Dug)
        {
            Carved::Prepare(Layer);
            for (const TCHAR *Name : {TEXT("Outpost"), TEXT("Cache"), TEXT("Watchtower"), TEXT("Bridge")})
                Carved::Want(FString::Printf(TEXT("Deep%s%s"), Name, Region(Layer)));
            Carved::Want(FString::Printf(TEXT("DeepHaul%s"), Region(Layer)));
            if (const auto *Next = CoreAt(Layer) ? CoreAt(Layer) : Beneath(Truth(Layer)))
                Carved::Want(FString::Printf(TEXT("DeepCore%02d"), Next->Layer));
        }
    // What lies next to a borrowed hall belongs to other layers. It is only there on the way from one to the other.
    const bool Alone = Truly > Deepest && !Scene.Blocks() && !(S.Came >= 0 && Clock - S.Moved < Glide);
    auto InView = [&](const FHall &One) { return !S.Chimney && One.Layer >= 1 && FMath::Abs(One.Layer - Level) < 1.6 && !(Alone && One.Layer != Focus); };
    for (int Layer : {Near, Near + 1, Near - 1})
        Request(Layer);
    // A hall that is still in view can go stale as well.
    for (int I = 0; I < S.Halls.Num(); ++I)
        if (InView(S.Halls[I]))
            Request(S.Halls[I].Layer);
    if (Budget > 0 && !Still)
        for (int Layer : {Scene.Blocks() ? FMath::Min(Scene.Layer + 1, Dug) : FMath::Min(Dug, Near + 2), Near - 2})
            Request(Layer);
    // A core or a building can change while everybody is looking at it.
    auto Row = [&](int Layer) {
        const int Real = Truth(Layer);
        return Rows.IsValidIndex(Real - 1) ? Rows[Real - 1]->AsObject() : View();
    };
    auto Stands = [&](int Layer, int Building) {
        const auto One = Row(Layer);
        return One && One->GetArrayField(TEXT("built"))[Building]->AsBool();
    };
    int Growing = -1, GrowKind = -1;
    double Growth = 0;
    if (Scene.Kind == EScene::Raise)
    {
        Growing = Scene.Layer;
        GrowKind = Scene.Build;
        Growth = FMath::Lerp(.72, 1., Ease(T, .5, 3.));
    }
    else
        for (const auto &Value : Missions)
        {
            const auto One = Value->AsObject();
            const int Building = Kind(One->GetStringField(TEXT("build"))), Real = One->GetIntegerField(TEXT("layer")), Hall = Seat(Real);
            if (Building < 0 || Truth(Hall) != Real || FMath::Abs(Hall - Near) > 1 || One->GetIntegerField(TEXT("remaining")) <= 0)
                continue;
            if (Growing >= 0 && FMath::Abs(Growing - Near) < FMath::Abs(Hall - Near))
                continue;
            Growing = Hall;
            GrowKind = Building;
            Growth = FMath::Clamp(.04 + .94 * One->GetNumberField(TEXT("fill")), .04, .98);
        }
    // When somebody goes through the Gateway, it takes a breath.
    TArray<double> Leaving;
    if (Scene.Kind == EScene::Gate)
        for (int I = 0; I < Scene.Squad.Num(); ++I)
            Leaving.Add(Gone(I, Scene.Squad.Num()));
    const auto Beat = Beats::At(Scene.Kind, T, Scene.Length, Calm, Leaving);
    const bool Last = Scene.Kind == EScene::Origin, Waking = Scene.Kind == EScene::Core || Last;
    const uint32 Hue = Waking && CoreAt(Scene.Layer) ? CoreAt(Scene.Layer)->Color : LookOf(TierOf(FMath::Min(Deepest, FMath::Max(1, Frontier + 1)))).Accent;
    // The head of the fire that runs up the root.
    const double Climb = !Waking ? 0
                         : Last  ? S.Hoist + FMath::Lerp(Nest.Z, 430., Ease(T, Beats::Rise(Last), Beats::Top(Last)))
                                 : Fly(Floor(Scene.Layer) + Nest.Z, 430, (T - Beats::Rise(Last)) / (Beats::Top(Last) - Beats::Rise(Last))).Z;
    // On the last ride it takes up the color of every core that it passes.
    FLinearColor Fire = Tint(Hue);
    for (int I = Cores().Num() - 2; Last && I >= 0; --I)
        Fire = FMath::Lerp(Fire, Tint(Cores()[I].Color), float(Ease(Climb - Floor(Cores()[I].Layer) - Nest.Z, -160, 260)));
    auto Dimmed = [&](int Layer) {
        return !Scene.Blocks() ? 1. : Layer == Scene.Layer ? Beat.Hall : Breaking && Layer == Scene.Below() ? Beat.Next : Beat.Passing;
    };
    // The arches of a floor are in the picture. If not, its view would hang into the arches of the next one,
    // as it would when the camera has come to rest on that one.
    auto Through = [&](double Ground) {
        if (FMath::Abs(-Ground / Step - Level) > .97)
            return false;
        const double Reach = 1.25 * (540 - Post.X + Shaft.X) / cos(FMath::DegreesToRadians(Eye.Yaw)), Half = Lens * .34;
        auto Edge = [&](double Side) { return Post.Z - Shaft.Z + Reach * tan(FMath::DegreesToRadians(Eye.Pitch + Side)); };
        return Ground < Edge(Half) && Ground + Clear > Edge(-Half);
    };
    Mesh Air(false);
    for (auto &Hall : S.Halls)
    {
        const bool Seen = InView(Hall);
        // contract.py replay breaks a seal between two frames to see this.
        if (Seen && Hall.Dug != (Hall.Layer <= Dug))
            UE_LOG(LogTemp, Error, TEXT("Layer %d of the Deep is drawn %s, but Quest has it %s"), Hall.Layer, Hall.Dug ? TEXT("open") : TEXT("as rock"), Hall.Dug ? TEXT("sealed") : TEXT("open"));
        const auto *Well2 = CoreAt(Hall.Layer);
        Hall.Crust.Body->SetVisibility(Seen && (!Hall.Dug || Hall.Veil > 0));
        Hall.Core.Body->SetVisibility(Seen && Hall.Dug && Well2);
        if (!Seen || !Hall.Dug)
            Hall.Set.Hide();
        if (!Seen || !Hall.Dug)
            Hall.Yard.Hide();
        if (!Seen)
            continue;
        const bool Hot = Truth(Hall.Layer) <= Lit;
        double Core = Hot ? 1 : 0;
        if (Waking && Hall.Layer == Scene.Layer)
            Core = T < Burst ? 0 : Ease(T, Burst + .06, Burst + .16) * Beat.Core;
        else if (Last && Well2)
            Core += 1.6 * Ease(-FMath::Abs(Climb - Floor(Hall.Layer) - Nest.Z), -520, 0); // It greets the fire that goes by.
        // Awake, it has a pulse: a quick rise every other second, and a slow fall.
        const double Throb = FMath::Fmod(Clock + Hall.Layer * .37, 2.4);
        const double Beating = Calm || Still ? 1 : 1 + .2 * Ease(Throb, 0, .25) * (1 - Ease(Throb, .25, 1.15));
        // A lamp in the next hall is only worth its light when the camera is on its way there.
        const double Bright = (1 - FMath::SmoothStep(.55, 1.05, FMath::Abs(Hall.Layer - Level))) * Dimmed(Hall.Layer);
        // A borrowed hall burns in the color of the core that grows there.
        const int Real = Truth(Hall.Layer);
        const FCore *Drunk = Beneath(Real);
        if (Well2)
        {
            Hall.Core.Glow((.03 + .79 * Core) * Beating, Tint(Well2->Color));
            // Its color comes when everybody looks.
            Hall.Core.Sleep(Waking && Hall.Layer == Scene.Layer ? 1 - Ease(T, Burst + 1.3, Burst + 2.2) : Hot ? 0 : 1);
        }
        if (Hall.Dug && Hall.Set.Show(Hall.Layer, Shaft + Up * Floor(Hall.Layer), Opening || Still || Hall.Layer == Near, Through(Floor(Hall.Layer)), Scene.Kind != EScene::Gate))
        {
            Hall.Veil = FMath::Max(0, Hall.Veil - 1);
            const auto Here2 = Row(Hall.Layer);
            Carved::FMood Mood;
            Mood.Clock = Draft;
            Mood.Known = !Here2 ? .3 : Hot ? .6 + .4 * Here2->GetNumberField(TEXT("familiarity")) / 100 : .4;
            Mood.Core = (.12 + .88 * Core) * Beating;
            Mood.Heat = Hot ? 2.3 : .85;
            Mood.Near = Bright;
            Mood.Front = Climb;
            Mood.Blaze = 7 * Beat.Front;
            if (Waking && Beat.Front > 0)
                Mood.Ember = Fire;
            else if (Well2 && Core > 0)
                Mood.Ember = FMath::Lerp(Mood.Ember, Tint(Well2->Color), .6f * float(FMath::Min(1., Core)));
            if (Drunk && !Waking)
            {
                Mood.Ember = Tint(Drunk->Color);
                Mood.Heat = 3.4;
                Mood.Core = .8 * Beating;
                Mood.Wash = S.Wash;
            }
            Hall.Set.Light(Mood);
            // Only the Shallows hang iron baskets under their flame sockets.
            if (Hall.Layer >= 1 && Hall.Layer <= 3)
                for (const auto &Lamp : Hall.Set.Sources())
                    if (Lamp.Role == 'F')
                        Air.Burn(Lamp.At + V(8, 0, Floor(Hall.Layer) - 12), East * 31, Up * 80,
                                 Mesh::Fuel::Torch, Lamp.At.Y * .13 + Hall.Layer);
        }
        const auto Data = Hall.Dug ? Row(Hall.Layer) : View();
        if (Data)
        {
            int Works = 0;
            const auto &Built = Data->GetArrayField(TEXT("built"));
            const bool Rising = Hall.Layer == Growing;
            for (int I = 0; I < FMath::Min(4, Built.Num()); ++I)
                Works |= Built[I]->AsBool() ? 1 << I
                         : (Order && Hall.Layer == Focus && Kind(Order->GetStringField(TEXT("build"))) == I) ||
                                 (Mode == TEXT("Layers") && Hall.Layer == Focus && Truly <= Cleared)
                             ? 1 << (I + 4)
                             : 0;
            Hall.Yard.Show(int(TierOf(Hall.Layer)), Shaft + V(0, 0, 1) * Floor(Hall.Layer), Works, Rising ? GrowKind : -1, Growth, Bright);
        }
    }

    // ── The seal in the frontier, and what is left of it ───────────────────
    // Below thirty the seal is only there while its own layer is in the picture.
    const bool Shut = Frontier <= Deepest || Truly == Frontier || Shutting;
    const int Barred = Breaking ? Scene.Layer : Seat(Frontier);
    const bool Sealed = Breaking ? T < Burst : Shut;
    // It gives way over all the hours that a squad works on it, so that every look at it shows how far they are.
    // Whoever is too weak for it leaves hardly a mark.
    double Strain = Breaking ? .6 + .4 * Ease(T, .3, Burst) : 0, Pressed = 0;
    for (const auto &Value : Missions)
        if (const auto One = Value->AsObject(); !Breaking && !Holding && One != Told && One->GetStringField(TEXT("kind")) == TEXT("BRK") && One->GetIntegerField(TEXT("layer")) == Frontier)
        {
            const double Way = One->GetNumberField(TEXT("fill"));
            const bool Weak = One->GetBoolField(TEXT("weak"));
            Strain = FMath::Max(Strain, Weak ? .10 + .12 * Way : .15 + .8 * Way);
            // The guardian gives ground, or it takes some.
            Pressed = Weak ? FMath::Min(Pressed, -Way) : FMath::Max(Pressed, Way);
        }
    if (Shutting)
        Strain = (Feeble ? .42 : 1.) * (.5 + .3 * Ease(T, 0, 2.) + .2 * Ease(T, 2., 2.7)) * (1 - Ease(T, Slam - .09, Slam)) + .03;
    const bool Falling = Breaking && T >= Burst && T < Burst + 2.4, Plugged = Sealed && !S.Chimney && FMath::Abs(Barred - Level) < 1.6;
    const FLinearColor Seam = Tint(CoreAt(Barred) ? CoreAt(Barred)->Color : LookOf(TierOf(FMath::Min(Deepest, Barred + 1))).Accent);
    for (int I = 0; I < S.Seal.Num(); ++I)
    {
        auto &Piece = S.Seal[I];
        const V Home = Stone(I), Out = I ? (Home - Taproot::Hoist).GetSafeNormal2D() : V::ZeroVector, Foot = Shaft + Up * Floor(Barred) + Home;
        if (!Falling && !Plugged)
        {
            Piece.Body->SetVisibility(false);
            continue;
        }
        Piece.Wear(FString::Printf(TEXT("DeepSeal%s%d"), Region(Barred), I));
        Piece.Glow(.35 + .9 * Strain + 1.5 * Strain * Strain, Seam);
        if (Falling)
        {
            // The stones in front leap out at the viewer. Those below the hoist can only fall.
            const double Age = FMath::Max(0., T - Burst - .02 * I), Spin = 90 + 37 * I, Free = FMath::Clamp(.25 - Out.X, 0., 1.);
            Piece.Put(Foot + (Out * (50 + 210 * Free) - V(150 * Free, 0, 0)) * Age + Up * ((60 + (330 + 26 * I) * Free) * Age - 490 * Age * Age), FRotator(Spin * Age, .7 * Spin * Age, -Spin * Age));
        }
        else
        {
            // Every blow loosens it a little, and light finds the gaps.
            const double Loose = Strain * Strain, Rattle = Breaking || (Shutting && T < Slam) ? 1.6 * Strain : Shutting ? 2.4 * Pulse(T, Slam - .02, Slam + .02, Slam + .05, Slam + .6) : 0;
            const double Shiver = Calm ? 0 : Rattle * sin(Clock * (47 + 5 * I) + I);
            Piece.Put(Foot + Out * (12 * Loose + .5 * Shiver) + Up * (Loose * (I ? 5 * (I % 3) - 12 : 6) + .6 * Shiver), FRotator(Loose * 11 * sin(I * 2.4), Loose * 6 * cos(I * 1.7), Loose * 11 * cos(I * 2.4)));
        }
    }
    if (Shut && FMath::Abs(Barred - Level) < 3)
        for (int I = 0; I < Stones; ++I)
            Carved::Want(FString::Printf(TEXT("DeepSeal%s%d"), Region(Barred), I));

    // ── The Gateway ────────────────────────────────────────────────────────
    const bool Ringed = !S.Chimney && Level > Deepest - 1.6 && Dug >= Deepest;
    const double Wide = Scene.Kind == EScene::Gate ? Beat.Wide : Gateway ? 1 : 0;
    // It answers them once, and thinks better of it.
    const double Answer = Holding && !Shutting ? (Feeble ? .5 : 1.) * Pulse(T, .8, Slam - .3, Slam - .1, Slam) : 0;
    // Three days are long. The ring wakes stone by stone while a squad asks it to open.
    // For whoever is too weak, two of them only flicker.
    double Asking = Scene.Kind == EScene::Gate || Gateway ? 1 : Holding && !Shutting ? .9 * (1 - Ease(T, Slam - .1, Slam + .15)) : 0;
    bool Vain = Holding && Feeble;
    for (const auto &Value : Missions)
        if (const auto One = Value->AsObject(); !Asking && !Scene.Blocks() && One != Told && One->GetStringField(TEXT("kind")) == TEXT("GAT"))
        {
            Asking = FMath::Max(.02, One->GetNumberField(TEXT("fill")));
            Vain = One->GetBoolField(TEXT("weak"));
        }
    S.Gate.Body->SetVisibility(Ringed && S.Gate.Wear(TEXT("DeepGate")));
    S.Way.Body->SetVisibility(Ringed && Wide > 0 && S.Way.Wear(TEXT("DeepGateWay")));
    if (Ringed)
    {
        const V Middle = Shaft + Up * Floor(Deepest) + Taproot::Portal;
        S.Gate.Body->SetWorldLocation(Middle);
        S.Gate.Glow(.12 + (Vain ? .1 : .5) * Asking * (1 - Wide) + 1.1 * Wide + 1.5 * Answer - .1 * (Holding && T > Slam) + (Calm || Still ? 0 : .08 * sin(Clock * 1.3)), Tint(0xff8ad8));
        S.Way.Body->SetWorldLocation(Middle);
        S.Way.Stage(Wide * 1.02);
        S.Way.Glow(1, Tint(0xffd0f0));
        S.Way.Skin->SetScalarParameterValue(TEXT("Rim"), Wide < 1 ? 6 : 0);
    }

    // ── The camp ───────────────────────────────────────────────────────────
    const bool Home = !S.Chimney && Level < 1.4;
    S.Pines->SetVisibility(Home);
    for (auto &Part : S.Camp)
    {
        Part.Body->SetVisibility(Home);
        if (Home)
            Part.Body->SetWorldLocation(Shaft);
    }
    TArray<TPair<FString, V>> Hanging;
    for (auto *Row2 : {&S.Gems, &S.Lamps, &S.Pale, &S.Wakes, &S.Vigils})
        for (auto &One : *Row2)
            One.Body->SetVisibility(false);
    const bool Asleep = (Scene.Kind == EScene::Core && T < 8.4) || (Scene.Kind == EScene::Origin && T < Beats::Top(true) - .2);
    int Woken = 0;
    // One that woke while the game was closed waits for its own scene.
    auto Untold = [&](int Layer) {
        return !S.Broken.Contains(Layer) && Missions.ContainsByPredicate([&](const auto &Value) {
            const auto One = Value->AsObject();
            const bool Beyond = One->GetStringField(TEXT("kind")) == TEXT("GAT");
            return One->GetBoolField(TEXT("opens")) && One->GetIntegerField(TEXT("layer")) == Layer && (!Beyond || !S.Broken.Contains(0) || Scene.Kind == EScene::Gate);
        });
    };
    for (const auto &Core : Cores())
        Woken += Core.Layer <= (Asleep ? FMath::Min(Cleared, Scene.Layer - 1) : Cleared) && !Untold(Core.Layer);
    if (Home)
    {
        for (int I = 0; I < S.Gems.Num(); ++I)
        {
            constexpr double End = Beats::Top(true);
            const double Mine = End - .2 + .4 * I; // At the very end, one after the other.
            // On the evening after it they go on doing that, slowly.
            const double Turn = FMath::Fmod(Sat + 3, 9.) - .5 * I;
            const double Flare = Last ? Pulse(T, Mine, Mine + .12, Mine + .2, Mine + 1.1) + .8 * Pulse(T, End + 2.6, End + 3.5, End + 3.7, End + 5.3)
                                 : Evening && !Calm ? .55 * Pulse(Turn, 0, .6, .8, 2.4) : 0;
            const double Throb = Calm || Still ? 0 : .12 * sin(Clock * 1.5 - I * .7);
            S.Gems[I].Put(Shaft + Knot(I), FRotator::ZeroRotator, V(.40));
            const bool Awake = I < Woken || (Last && T > Mine);
            S.Gems[I].Sleep(Awake ? 0 : 1);
            S.Gems[I].Glow(Awake ? .75 + Throb + 1.6 * Flare : .015, Tint(Cores()[I].Color));
        }
        auto &Tree = S.Camp[1];
        Tree.Glow(.35 + .32 * Woken, Woken ? Tint(Cores()[Woken - 1].Color) * .6f + FLinearColor(.4f, .11f, .02f) : FLinearColor(1, .27f, .05f));
        Tree.Skin->SetScalarParameterValue(TEXT("Front"), Climb);
        Tree.Skin->SetScalarParameterValue(TEXT("Blaze"), 7 * Beat.Front);
        if (Waking && Beat.Front > 0)
            Tree.Glow(.35 + .32 * Woken, Fire);
        // One lantern for every place in the company. Its color is its owner's.
        const int Places = FMath::Min(S.Lamps.Num(), int(Deep->GetNumberField(TEXT("rosterMax"))));
        const V A(150, -930, 402), B(60, -112, 396);
        auto Cord = [&](double Place) {
            const double P = 1 - (Place + .7) / (Places + .4);
            return FMath::Lerp(A, B, P) - Up * 66 * sin(P * UE_DOUBLE_PI);
        };
        List Owners = Mercs;
        for (const auto &Value : Missing)
            if (!Report || Value->AsObject()->GetIntegerField(TEXT("mission")) != Told->GetIntegerField(TEXT("id")))
                Owners.Add(Value);
        Owners.StableSort([](const auto &L, const auto &R) { return L->AsObject()->GetIntegerField(TEXT("id")) < R->AsObject()->GetIntegerField(TEXT("id")); });
        for (int I = 0; I < Places; ++I)
        {
            const V Hook = Cord(I);
            FString State = I < Owners.Num() ? Owners[I]->AsObject()->GetStringField(TEXT("status")) : FString();
            if (State == TEXT("Lost"))
                State = TEXT("Deployed");
            const double Swing = Calm || Still ? 0 : 3.4 * sin(Clock * 1.3 + I * 1.1);
            const FRotator Lean(0, 0, Swing);
            S.Lamps[I].Put(Shaft + Hook - Lean.RotateVector(Up * 27), Lean);
            // Keep the state hue and the dark, unassigned lamps distinct.
            const double Wick = 1.5 + .065 * sin(Draft * 5.3 + I * 1.7) + .04 * sin(Draft * 8.9 + I);
            S.Lamps[I].Glow(State.IsEmpty() ? .01 : Wick, Tint(State == TEXT("Ready") ? 0xffa040 : State == TEXT("Deployed") ? 0x38d8c4 : 0xe03a2c));
        }
        // Between them hang the lamps of those who were lost. They burn pale, and for good.
        const auto &Lost = S.Sight.Lost;
        // Quest counts them, also those whose names are on another computer.
        const int Counted = FMath::Max(Lost.Num(), World->GetObjectField(TEXT("chronicle"))->GetIntegerField(TEXT("lost")) - Missing.Num());
        const int Hung = FMath::Clamp(Counted, 0, FMath::Min(Places - 2, S.Pale.Num()));
        for (int I = 0; I < Hung; ++I)
        {
            const double Swing = Calm || Still ? 0 : 2.6 * sin(Clock * 1.1 + I * 1.7);
            const FRotator Lean(0, 0, Swing);
            // From the middle of the line outward, wherever there is a gap.
            const int Middle = (Places - 1) / 2, Off = (I + 1) / 2 * (I % 2 ? 1 : -1);
            const V Hook = Cord(FMath::Clamp(Middle + Off, 0, Places - 2) + .5);
            S.Pale[I].Put(Shaft + Hook - Lean.RotateVector(Up * 27), Lean);
            S.Pale[I].Glow(1.3 + (Calm || Still ? 0 : .12 * sin(Clock * 2.1 + I)), Tint(0xbcd4ff));
            if (const int Who = Lost.Num() - Hung + I; Who >= 0)
                Hanging.Add({Lost[Who].Name, Hook - Up * 62});
        }
        int Watch = 0;
        for (const auto &One : Lost)
            if (Now - One.At < 12 * 3600 && Watch < 3 && !(Report && Told && !Scene.Blocks() && Missing.ContainsByPredicate([&](const auto &Value) { return Value->AsObject()->GetIntegerField(TEXT("id")) == One.Id && Value->AsObject()->GetIntegerField(TEXT("mission")) == Told->GetIntegerField(TEXT("id")); })))
            {
                S.Vigils[Watch].Put(Shaft + Vigil(Watch));
                ++Watch;
            }
        // Whoever does not come home leaves a lamp where they would have stood.
        if (Report && Told && !Scene.Blocks())
        {
            const auto Crew = Squad(Told);
            for (int I = 0; I < FMath::Min(Crew.Num(), S.Wakes.Num()); ++I)
                if (!Mercs.ContainsByPredicate([&](const auto &Value) { return Value->AsObject()->GetIntegerField(TEXT("id")) == Crew[I]; }))
                    S.Wakes[I].Put(Shaft + Taproot::Hoist + Returned(I));
        }
    }

    // ── The hoist ──────────────────────────────────────────────────────────
    if (Scene.Kind == EScene::Return)
        S.Hoist = -640 * (1 - Ease(T, 0, 1.9));
    else if (!Scene.Blocks())
    {
        // It waits wherever the player is looking.
        const double Rest = Focus > 0 ? Floor(FMath::Min(Focus, Dug)) : 0;
        S.Hoist = Still || FMath::Abs(Rest - S.Hoist) < 1 ? Rest : FMath::Lerp(S.Hoist, Rest, 1 - FMath::Exp(-4.5 * Dt));
    }
    S.Deck.Put(Shaft + Taproot::Hoist + Up * (S.Hoist + (Sealed && FMath::Abs(S.Hoist - Floor(Barred)) < 90 ? 8 : 0)));
    S.Rope->SetVisibility(true);
    if (const double Slack = FMath::Clamp(474 - S.Hoist - 300, 20., 2400.); FMath::Abs(Slack - S.Slack) > .5)
    {
        Mesh Rope;
        Cable(Rope, Slack);
        Rope.Apply(S.Rope, Surface);
        S.Slack = Slack;
    }
    S.Rope->SetWorldLocation(Shaft + Taproot::Hoist + Up * S.Hoist);

    // ── People ─────────────────────────────────────────────────────────────
    {
        TSet<int> Around;
        for (const auto &Value : Mercs)
            Around.Add(Value->AsObject()->GetIntegerField(TEXT("id")));
        for (const auto &Value : Missing)
            Around.Add(Value->AsObject()->GetIntegerField(TEXT("id")));
        for (const auto &Value : Pool)
            Around.Add(1000000 + Value->AsObject()->GetIntegerField(TEXT("id")));
        // Quest gives a new number to whoever is hired. They walk over from the board.
        for (const auto &Value : Mercs)
        {
            const int Id = Value->AsObject()->GetIntegerField(TEXT("id"));
            const FString Name = Value->AsObject()->GetStringField(TEXT("name"));
            const int *Before = nullptr;
            if (!S.Hands.Contains(Id))
                for (const auto &Pair : S.Hands)
                    if (!Around.Contains(Pair.Key) && Pair.Value.Name == Name)
                        Before = &Pair.Key;
            if (Before)
            {
                const FHand Hired = S.Hands.FindAndRemoveChecked(int(*Before));
                S.Hands.Add(Id, Hired);
            }
        }
        for (auto It = S.Hands.CreateIterator(); It; ++It)
            if (!Around.Contains(It->Key))
            {
                if (It->Value.Rig)
                {
                    It->Value.Rig->SetVisibility(false);
                    S.Spare.Add(It->Value);
                }
                It.RemoveCurrent();
            }
    }
    for (auto &Pair : S.Hands)
        Pair.Value.Used = false;
    S.Sight.People.Reset();
    S.Sight.Plots.Reset();
    const double Wide2 = 800 / FMath::Tan(FMath::DegreesToRadians(Lens * .5));
    auto Project = [&](V Local, Trials::P &Out, double &Scale) {
        const V Rel = Aim.UnrotateVector(Shaft + Local - Post);
        if (Rel.X < 60)
            return false;
        Scale = Wide2 / Rel.X;
        Out = {800 + Rel.Y * Scale, 450 - Rel.Z * Scale};
        return true;
    };
    auto Dress = [&](FHand &Hand, const FString &Name, const View &Who = {}) {
        if (!Hand.Rig && S.Spare.Num())
        {
            const FHand Old = S.Spare.Pop();
            Hand.Rig = Old.Rig;
            Hand.Model = Old.Model;
        }
        if (!Hand.Rig)
        {
            Hand.Rig = NewObject<UPoseableMeshComponent>(Stage);
            Hand.Rig->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Hand.Rig->SetLightingChannels(true, true, false);
            Hand.Rig->SetCastShadow(true);
            Hand.Rig->RegisterComponent();
            DeepParts.Add(Hand.Rig);
        }
        if (Hand.Model != Name)
        {
            Hand.Model = Name;
            const FString Path = FString::Printf(TEXT("/Game/Figures/%s.%s"), *Name, *Name);
            if (auto *Figure = LoadObject<USkeletalMesh>(nullptr, *Path))
            {
                Hand.Rig->SetSkinnedAssetAndUpdate(Figure);
                static TWeakObjectPtr<UMaterialInterface> Person;
                if (Who && !Person.IsValid())
                    Person = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/M_Company.M_Company"));
                for (int32 Slot = 0; Slot < Hand.Rig->GetNumMaterials(); ++Slot)
                    Hand.Rig->SetMaterial(Slot, Who && Person.IsValid() ? Person.Get() : Surface.Get());
            }
        }
        if (Who)
        {
            // Nothing is sent again while it stays the same.
            const auto Own = Wardrobe::Of(*Who);
            Hand.Rig->SetCustomPrimitiveDataVector4(0, FVector4(Tint(Own.Hair)));
            Hand.Rig->SetCustomPrimitiveDataVector4(4, FVector4(Tint(Own.Cloth)));
        }
        return Hand.Rig->GetSkinnedAsset() != nullptr;
    };
    // For the next one who is sent somewhere: what they feel, and where they are in their blow.
    Bestiary::Feeling Feel;
    TOptional<double> Swing2;
    int MalletIndex = 0;
    TMap<FString, int> Alike; // How many of a kind stand in one place already.
    for (auto *Row2 : {&S.Crates, &S.Planks, &S.Mallets})
        for (auto &One : *Row2)
            One.Body->SetVisibility(false);
    // Send somebody to a mark. They walk there if it is on the same floor.
    auto Send = [&](int Id, const View &Who, V Goal2, double Yaw, EAct Act, double Beat2, int Place, bool Glued = false, double Left = 0, bool Recruit = false) {
        const FString Name = Who->GetStringField(TEXT("name"));
        Bestiary::Feeling Felt = Feel;
        const TOptional<double> Blow = Swing2;
        Feel = {};
        Swing2.Reset();
        Felt.Kin = Alike.FindOrAdd(FString::Printf(TEXT("%d %s"), Place, *Who->GetStringField(TEXT("archetype"))))++;
        // The second of a kind stands a little more open to the viewer.
        if (Felt.Kin % 2 && Act == EAct::Fight)
            Yaw += .2 * FMath::FindDeltaAngleDegrees(Yaw, 180);
        FHand &Hand = S.Hands.FindOrAdd(Id);
        Hand.Used = true;
        const double Faced = Hand.Yaw;
        if (Hand.Name != Name)
            Hand.Model.Reset(); // Somebody else, in another account. Nobody was promoted.
        Hand.Name = Name;
        const V Goal3 = Goal2;
        // Stepping off the hoist at the camp is a walk, too.
        const bool Landed2 = Place != 900 && Hand.Place == 900 && FMath::Abs(Hand.At.Z - Goal3.Z) < 60;
        Hand.Leaves |= Landed2;
        // Nobody takes a short cut through the shaft.
        const V Path = FMath::ClosestPointOnSegment(Taproot::Hoist, Hand.At * V(1, 1, 0), Goal3 * V(1, 1, 0));
        const bool Falls = Place > 0 && !Hand.Leaves && (Path - Taproot::Hoist).Size2D() < 120;
        const bool Same = (Hand.Place == Place || Landed2) && !Glued && !Still && !Opening && !Falls;
        const bool Seen = FMath::Abs((-Goal3.Z / Step) - Level) < 1.35;
        double Remaining = Left;
        if (Same)
        {
            const V Gap = (Goal3 - Hand.At) * V(1, 1, 0);
            const double Way = Gap.Size(), Pace = 250 * Dt;
            if (Way > Pace && Way > 3)
            {
                const V Along = Place ? Gap / Way : Around(Hand.At, Goal3);
                Hand.At += Along * Pace;
                Hand.At.Z = Goal3.Z;
                Yaw = FMath::RadiansToDegrees(atan2(Along.Y, Along.X));
                Remaining = Way - Pace;
                Act = Act == EAct::Haul ? Act : Act == EAct::Hurt || Act == EAct::Down ? EAct::Hurt : EAct::Stand;
            }
            else
            {
                Hand.At = Goal3;
                Hand.Leaves = false;
            }
            Hand.Yaw += FMath::FindDeltaAngleDegrees(Hand.Yaw, Yaw) * (1 - FMath::Exp(-9 * Dt));
        }
        else
        {
            Hand.At = Goal3;
            Hand.Yaw = Yaw;
            Hand.Leaves = false;
        }
        Hand.Place = Place;
        if (!Seen)
            return;
        const FString Model2 = Trials::Figure(*Who);
        // The same person in better gear: somebody has just been promoted.
        if (Hand.Rig && !Hand.Model.IsEmpty() && Hand.Model != Model2 && !Opening && !Still && !Recruit)
            Hand.Raised = Clock;
        if (!Dress(Hand, Model2, Who))
            return;
        if (Clock - Hand.Raised < 2.3 && Act == EAct::Stand && Remaining <= 0)
        {
            Act = EAct::Cheer;
            Beat2 = Hand.Raised * -.82;
        }
        Hand.Rig->SetVisibility(true);
        Hand.Walks = Remaining > 0;
        // No two of them are quite as tall.
        Bestiary::Cue Cue{Clock, 100, 100, Remaining / 566, 168, Id * 1.37, 0, .955 + .085 * FMath::Frac(GetTypeHash(Name) % 997 * .618)};
        Cue.Hands = Act == EAct::Build ? Bestiary::Deed::Toil : Act == EAct::Cheer ? Bestiary::Deed::Cheer : Act == EAct::Haul ? Bestiary::Deed::Haul : Act == EAct::Hurt || Act == EAct::Down ? Bestiary::Deed::Weary : Bestiary::Deed::Strike;
        // Nobody drops onto a knee in one frame.
        const double Low = Act == EAct::Down;
        Hand.Knelt = Still || Opening ? Low : FMath::Lerp(Low, Hand.Knelt, FMath::Exp(-7 * Dt));
        Cue.Kneel = Hand.Knelt < .01 ? 0 : Hand.Knelt;
        const double Tired = Act == EAct::Hurt || Act == EAct::Down;
        Hand.Worn = Still || Opening ? Tired : FMath::Lerp(Tired, Hand.Worn, FMath::Exp(-4 * Dt));
        Cue.Worn = Hand.Worn;
        if (Blow)
            Cue.HurtTime = *Blow;
        else if (Act == EAct::Fight || Act == EAct::Build || Act == EAct::Cheer)
            Cue.HurtTime = FMath::Fmod(Clock * Tempo + Beat2, Bout);
        const double Free = Act == EAct::Stand && Remaining <= 0 && !Scene.Blocks();
        Cue.Idle = Hand.Rests = Still || Opening ? Free : FMath::Lerp(Free, Hand.Rests, FMath::Exp(-4 * Dt));
        // Nobody turns on the spot like a figure on a music box.
        if (!Still && !Opening && Remaining <= 0 && Dt > 0)
            Felt.Shuffle = FMath::Max(Felt.Shuffle, FMath::Clamp((FMath::Abs(FMath::FindDeltaAngleDegrees(Faced, Hand.Yaw)) / Dt - 25) / 60, 0., 1.));
        if (Calm)
            Felt.Force *= .5, Felt.Jar *= .5;
        // Between two blows of a fight nobody lowers their arms. After the last one they may.
        const double Wary = Act == EAct::Fight && (Cue.HurtTime < 50 || Felt.Ready > 0);
        Felt.Ready = Hand.Guard = Still || Opening ? Wary : FMath::Lerp(Wary, Hand.Guard, FMath::Exp(-7 * Dt));
        Cue.Feels = Felt;
        Perform(Hand, {*Hand.Model, 70, 124, 0}, Cue, Hand.At, Hand.Yaw);
        if (const FString Role = Who->GetStringField(TEXT("archetype")); Act == EAct::Build && Role != TEXT("Vanguard") && Role != TEXT("Saboteur") && MalletIndex < S.Mallets.Num())
        {
            const FTransform Grip = Bestiary::Held(Hand.Rig, TEXT("HandNear"), TEXT("Tool"));
            S.Mallets[MalletIndex++].Put(Grip.GetLocation(), Grip.Rotator());
        }
        if (FMath::Abs((-Goal3.Z / Step) - Level) > .6)
            return;
        FDeepSight::FPerson Mark;
        Mark.Id = Id;
        Mark.Recruit = Recruit;
        double Size;
        // A name follows the head, but not every nod.
        const bool Headed = Hand.Rig->GetBoneIndex(TEXT("Head")) != INDEX_NONE;
        const V Crown = Headed ? Bestiary::Joint(Hand.Rig, TEXT("Head")).GetLocation() - Shaft - Hand.At : V(0, 0, 156);
        Hand.Crown = Still || Hand.Crown.IsZero() ? Crown : FMath::Lerp(Hand.Crown, Crown, 1 - FMath::Exp(-5 * Dt));
        if (Project(Hand.At, Mark.Feet, Size) && Project(Hand.At + Hand.Crown + Up * 40, Mark.Head, Mark.Scale))
            S.Sight.People.Add(Mark);
    };
    TMap<int, View> Roster;
    for (const auto &Value : Mercs)
        Roster.Add(Value->AsObject()->GetIntegerField(TEXT("id")), Value->AsObject());
    TSet<int> Busy;
    constexpr double ToCamera = 180;
    int LoadIndex = 0, PlankIndex = 0;
    // In their hands, wherever they are. On a slow computer that is a little behind their mark.
    auto Bring = [&](Carved::FProp &Load, int Id, int Index) {
        const FHand &Bearer = S.Hands[Id];
        const double Bob = Bearer.Walks ? 2 * sin(Clock * 9 + Index) : 0;
        Load.Put(Shaft + Bearer.At + FRotator(0, Bearer.Yaw, 0).Vector() * 44 + Up * (92 + Bob), FRotator(0, Bearer.Yaw + 180, 0));
    };
    // A crate is open, with what its region is good for on top, unless that would hide a face.
    auto Loaded = [&](int Layer = 0) -> Carved::FProp & {
        auto &Crate = S.Crates[LoadIndex++];
        if (!Layer || !Crate.Wear(FString::Printf(TEXT("DeepHaul%s"), Region(Layer))))
            Crate.Wear(TEXT("DeepCrate"));
        return Crate;
    };
    // What nobody could carry stands on the deck behind them.
    auto Stack = [&](V Deck) {
        const int From = Told->GetIntegerField(TEXT("layer"));
        Loaded().Put(Deck + V(45, -20.5, 12), FRotator(0, -7, 0));
        Loaded().Put(Deck + V(48, 21, 12), FRotator(0, 5, 0));
        Loaded(From).Put(Deck + V(46, 1, 48), FRotator(0, 14, 0));
    };
    auto Kinds = [&](const TArray<int> &Crew) {
        TArray<FString> Roles;
        for (const int Id : Crew)
        {
            const View *Who = Roster.Find(Id);
            Roles.Add(Who ? (*Who)->GetStringField(TEXT("archetype")) : FString());
        }
        return Roles;
    };
    auto Placed = [&](const TArray<int> &Crew) { return Ranks(Kinds(Crew)); };
    auto Injured = [](const View &Who) { return Who->GetStringField(TEXT("status")) == TEXT("Injured"); };
    // First the scene, then the squad that has just come home, then the rest.
    const FString Trade = Report && !Setback && Told ? Told->GetStringField(TEXT("kind")) : FString();
    const bool Supplied = Trade == TEXT("SUP"), Rich = Trade == TEXT("EXP") || Trade == TEXT("BRK");
    // From a supply run two of them carry a crate. From an expedition the first who can brings what they went for.
    auto Laden2 = [&](const TArray<int> &Crew) {
        TArray<int> Out;
        for (int I = 0; I < Crew.Num() && Out.Num() < (Supplied ? 2 : Rich ? 1 : 0); ++I)
            if (const View *Who = Roster.Find(Crew[I]); Who && !Injured(*Who))
                Out.Add(I);
        return Out;
    };
    auto Fetch = [&](int Id, int Index) {
        Bring(Loaded(Rich ? Told->GetIntegerField(TEXT("layer")) : 0), Id, Index);
    };
    auto Aboard = [&](const TArray<int> &Crew) {
        const bool Back = Scene.Kind == EScene::Return;
        const auto Spots = Seats(Kinds(Crew), [&](int I) { return Back ? Returned(I) : Boarded(I, INDEX_NONE, Crew.Num()); });
        const auto Bearers = Laden2(Crew);
        for (int I = 0; I < Crew.Num(); ++I)
            if (const View *Who = Roster.Find(Crew[I]))
            {
                Busy.Add(Crew[I]);
                const bool Worn = Injured(*Who), Laden = Back && Bearers.Contains(I);
                // It starts with a jerk and stops with a bump. On the way everybody looks at something else.
                static const double Looks[] = {-.75, .30, -.35, .65, -.15};
                const bool Up2 = Scene.Kind == EScene::Return;
                const double Start = Up2 ? -1 : .55, Stop = Up2 ? 1.85 : Scene.Length - .42, Under = Pulse(T, Start + .2, Start + .9, Stop - .6, Stop + .1);
                Feel.Jar = 6 * Pulse(T, Start, Start + .14, Start + .2, Start + .75) + 10 * Pulse(T, Stop - .05, Stop + .09, Stop + .14, Stop + .7);
                Feel.Gaze = (Up2 ? FMath::Abs(Looks[I % 5]) : Looks[I % 5]) * Under;
                Feel.Aside = 24 * sin(T * 1.1 + I * 2.1) * Under;
                // Whoever is not on their place yet steps over to it while the hoist takes up the load.
                FHand &Hand = S.Hands.FindOrAdd(Crew[I]);
                const V Mark = Taproot::Hoist + Riding(Spots[I]) + Up * S.Hoist;
                if (Hand.Place != 900)
                    Hand.Boards = !Up2 && !Hand.Place && !Still && (Hand.At - Taproot::Hoist).Size2D() < 240 ? (Hand.At - Mark) * V(1, 1, 0) : V::ZeroVector;
                const V Rest = Hand.Boards * (1 - Ease(T, 0, .6));
                Send(Crew[I], *Who, Mark + Rest, Outward(Spots[I]), Worn ? EAct::Down : Laden ? EAct::Haul : EAct::Stand, 0, 900, true, Rest.Size() > 2 ? Rest.Size() : 0);
                if (Laden)
                    Fetch(Crew[I], I);
            }
        if (Supplied && Scene.Kind == EScene::Return && Crew.Num() < 5)
            Stack(Shaft + Taproot::Hoist + Up * S.Hoist);
    };
    if (Scene.Kind == EScene::Ride || Scene.Kind == EScene::Return)
        Aboard(Scene.Squad);
    else if (Report && !Scene.Blocks())
    {
        const auto Crew = Squad(Told);
        const auto Bearers = Laden2(Crew);
        // It went well, and some of them show it. After an expedition that is two, after a walk with crates one.
        const double Since = Still ? 1.5 : Clock - S.ReadFrom - .5;
        int Glad = Setback ? 0 : Rich ? 2 : 1;
        for (int I = 0; I < Crew.Num(); ++I)
            if (const View *Who = Roster.Find(Crew[I]))
            {
                Busy.Add(Crew[I]);
                const bool Worn = Injured(*Who), Laden = Bearers.Contains(I);
                const double Mine = Since - .35 * Glad;
                const bool Cheers = !Worn && !Laden && Glad-- > 0 && Mine > 0 && Mine < 2 * Bout / Tempo;
                if (Cheers)
                    Swing2 = FMath::Fmod(Mine * Tempo, Bout);
                Send(Crew[I], *Who, Taproot::Hoist + Returned(I), ToCamera - Returned(I).Y * .04, Worn ? EAct::Down : Setback ? EAct::Hurt : Laden ? EAct::Haul : Cheers ? EAct::Cheer : EAct::Stand, 0, 0);
                if (Laden)
                    Fetch(Crew[I], I);
            }
        if (Supplied)
            Stack(Shaft + Taproot::Hoist);
    }
    else if (Scene.Kind == EScene::Raise || Scene.Kind == EScene::Gate || Breaking || Holding)
    {
        TSet<int> Fallen;
        if (Holding)
            for (const auto &Value : Missing)
            {
                Fallen.Add(Value->AsObject()->GetIntegerField(TEXT("id")));
                Roster.Add(Value->AsObject()->GetIntegerField(TEXT("id")), Value->AsObject());
            }
        const auto Places = Placed(Scene.Squad);
        const auto Spots = Seats(Kinds(Scene.Squad), [&](int I) { return Fighting(Places[I]); });
        for (int I = 0; I < Scene.Squad.Num(); ++I)
        {
            const View *Who = Roster.Find(Scene.Squad[I]);
            if (!Who)
                continue;
            Busy.Add(Scene.Squad[I]);
            const double Z = Floor(Scene.Layer);
            if (Scene.Kind == EScene::Raise)
            {
                // They stand back on both sides, so that the work itself can be seen.
                static const double Half[] = {190, 150, 120, 200};
                const V To = Taproot::Plot(Scene.Build);
                const double Side = I % 2 ? 1 : -1;
                V At = To + V(-120 - 70 * (I / 2), Side * (Half[FMath::Clamp(Scene.Build, 0, 3)] + 26 * (I / 2)), Z);
                // On that side a neighbor may stand already. They work in front of it.
                if (Scene.Build == 1 && Side < 0 && Stands(Scene.Layer, 0))
                    At.X -= 70;
                // Between the lamp on the left of the tower and the bridge on the right of it.
                static const V Tower[] = {{118, 236, 0}, {132, 326, 0}, {30, 262, 0}, {44, 340, 0}, {-44, 226, 0}};
                if (Scene.Build == 2)
                    At = Tower[I % 5] + Up * Z;
                // The last blow, a step back, and a look at what they have made. The first one lifts the hammer.
                const double Done = 2.7 + .12 * I, Lift = 3.15;
                const bool Proud = I == 0 && T > Lift;
                Swing2 = Proud ? FMath::Min(1.5, (T - Lift) * 1.1) : LastBlow(T, (Clock - T) * Tempo + I * .43, Done, .39);
                Feel.Gaze = (Scene.Build == 2 ? .8 : .35) * Ease(T, Done + .4, Done + 1.1);
                Feel.Aside = Side * 16 * Ease(T, Done + .7, Done + 1.4) * (I % 2);
                Send(Scene.Squad[I], *Who, At, Beside(At, To), Proud ? EAct::Cheer : EAct::Build, I * .43, 800, true);
            }
            else if (Scene.Kind == EScene::Gate)
            {
                // One after the other, they go in.
                const int Many = Scene.Squad.Num(), Lead = (Many - 1) / 2;
                const V From = Waiting(I), Door(Taproot::Portal.X + 10, Taproot::Portal.Y + (I - 2) * 12, 2);
                const double Whole = (Door - From).Size2D(), Off = (T - Setting(I)) * March;
                // The last one stops halfway and looks back once at where they came from.
                const bool Final = I == Many - 1 && I > 0;
                const double Halt = Halfway * Whole, Wait = Final ? Pause * March : 0, Way = FMath::Clamp(Off < Halt ? Off : FMath::Max(Halt, Off - Wait), 0., Whole);
                if (Way >= Whole)
                    continue;
                const double Rest = Final && Off > Halt ? FMath::Clamp((Off - Halt) / Wait, 0., 1.) : 0, Back = Pulse(Rest, .05, .32, .62, .95);
                // One of them walks up to the ring and lifts what they carry to it. The others watch. That is what opens it.
                constexpr double Near2 = 150, Sets = .5, Stops = 2.1;
                const bool Asks = I == Lead;
                const double Nearer = Asks ? Near2 * FMath::Clamp((T - Sets) / (Stops - Sets), 0., 1.) : 0;
                // First a line that is too bright, then the blow when it tears, and then the wind from the other side.
                // Whoever stands closest is thrown the farthest.
                const double Hit = T - 3.42 - .05 * FMath::Abs(I - Lead), Late = .22 * ((I * 3) % 5), Sets2 = Setting(I);
                Feel.Struck = Hit;
                Feel.Force = Asks ? 3.2 : .85;
                Feel.Shade = .9 * Pulse(T, (Asks ? 3.42 : 3.05) + .04 * I, Asks ? 3.7 : 3.4, 4.5 + Late, 5.3 + Late);
                Feel.Gaze = .55 * Pulse(T, 4.8 + Late, 5.6 + Late, Sets2 + .2, Sets2 + .8) - (Asks ? -.35 : .15) * Pulse(T, .4, 1.2, 2.2, 2.9);
                Feel.Aside = Asks ? 0 : (I < Lead ? 1 : -1) * (24 * Pulse(T, .7 + .12 * I, 1.3 + .12 * I, 2.6 + .1 * I, 3.1) + 32 * Pulse(T, 3.9 + .1 * I, 4.3 + .1 * I, 4.9 + .1 * I, 5.4 + .1 * I));
                Feel.Gust = Pulse(T, 3.42, 3.6, 4.6, 7.5) + .32 * Ease(T, 4.6, 7.);
                Feel.Shuffle = Back > 0 && Back < 1 ? .8 : 0;
                // The arm goes up and stays there until the blow takes it down.
                const bool Lifts = Asks && T > Stops - .2 && Hit < .25;
                if (Lifts)
                    Swing2 = .42 * Ease(T, Stops - .2, Stops + .5);
                const V Ahead = (Door - From).GetSafeNormal2D();
                const double Away = (Nearer - Bestiary::Thrown(Hit, Feel.Force * (Calm ? .5 : 1))) * (1 - Ease(Way, 0, 90));
                const double Stay = Way > 0 && (Rest <= 0 || Rest >= 1) ? Whole - Way : Asks && T > Sets && T < Stops ? Near2 - Nearer : 0;
                Send(Scene.Squad[I], *Who, FMath::Lerp(From, Door, Way / Whole) + Up * Z + Ahead * Away, Toward(From, Door) + 118 * Back, Lifts ? EAct::Cheer : EAct::Stand, 0, 801, true, Stay);
            }
            else if (Holding)
            {
                const V Post3 = Shutting ? Fighting(Places[I]) : Waiting(I);
                // The light comes back, and somebody is not there any more.
                if (T > Slam && Fallen.Contains(Scene.Squad[I]))
                {
                    if (I < S.Wakes.Num())
                        S.Wakes[I].Put(Shaft + Post3 + Up * Z);
                    continue;
                }
                // Their last blow is spent on it when it falls shut and throws them back. Then they feel how tired they are.
                const EAct Before = Shutting ? EAct::Fight : EAct::Stand, After = Injured(*Who) ? EAct::Down : EAct::Hurt;
                const double Turned = Shutting ? Bearing(Post3) : Toward(Post3, Taproot::Portal), Hit = T - Slam - .03 * I;
                if (Shutting && T < Slam + .95)
                    Swing2 = LastBlow(T, (Clock - T) * Tempo + I * .37, Slam - .16 - Early(Places[I]), Lands((*Who)->GetStringField(TEXT("archetype"))));
                Feel.Struck = Hit < 1.8 ? Hit : -1;
                Feel.Force = 1.1;
                if (!Shutting)
                {
                    // It answers, and they lean toward it.
                    const double Hope = Pulse(T, .8 + .1 * I, 1.6 + .1 * I, Slam - .2, Slam);
                    Feel.Shade = .55 * Hope * (I % 2);
                    Feel.Gaze = .5 * Hope;
                    Feel.Gust = .5 * Hope;
                }
                Feel.Aside = (I % 2 ? 22 : -22) * Pulse(T, Slam + 1.7 + .2 * I, Slam + 2.2 + .2 * I, 5.6, 6.2);
                Send(Scene.Squad[I], *Who, Post3 + Up * Z - FRotator(0, Turned, 0).Vector() * Bestiary::Thrown(Hit, Feel.Force * (Calm ? .5 : 1)), Turned, T < Slam + .95 ? Before : After, I * .37, 802, true);
            }
            else if (Scene.Kind == EScene::Break || T < (Scene.Kind == EScene::Origin ? 5.2 : 8.4))
            {
                // One last round of blows. The light swells out of the guardian, and they brace. The blast
                // throws them back. Then they see what they have opened.
                const int Seat2 = Places[I];
                const V From = Fighting(Seat2);
                const bool Stays = From.Z > 0; // On the hoist already.
                const double Turned = Bearing(From), Hit = T - Burst - .035 * Seat2, Push = Bestiary::Thrown(Hit, Calm ? .5 : 1);
                V At = From - FRotator(0, Turned, 0).Vector() * Push + Up * Z;
                double Yaw = Turned, Left = 0;
                Swing2 = T < Burst + 1.3 ? LastBlow(T, (Clock - T) * Tempo + I * .37, Felled - .02 - Early(Seat2), Lands((*Who)->GetStringField(TEXT("archetype")))) : 100;
                const double See2 = Felled + .4 + .07 * Seat2, Brace = Pulse(T, See2, See2 + .4, Burst - .04, Burst + .06);
                At -= FRotator(0, Turned, 0).Vector() * 15 * Ease(T, See2, See2 + .4);
                Feel.Struck = Hit < 1.8 ? Hit : -1;
                Feel.Gust = .4 * Brace + .8 * Pulse(T, Burst, Burst + .12, Burst + .5, Burst + 1.6);
                Feel.Shade = .8 * Brace * (Seat2 % 2);
                Feel.Shuffle = Pulse(T, See2, See2 + .1, See2 + .3, See2 + .4);
                if (Scene.Kind == EScene::Break)
                {
                    // They run for the hoist before it goes down, and jump the last bit.
                    const V Deck = Taproot::Hoist + Riding(Spots[I]) + Up * S.Hoist;
                    const double Leave = Burst + .62 + .05 * Seat2, There = Stays ? Leave + .55 : Follow - .12 + .03 * Seat2, U = FMath::Clamp((T - Leave) / (There - Leave), 0., 1.);
                    if (T > Leave)
                    {
                        Feel.Struck = -1;
                        const V Dash = Deck - At;
                        Left = Dash.Size2D() * (1 - U);
                        const double Heading = FMath::RadiansToDegrees(atan2(Dash.Y, Dash.X));
                        Yaw = FMath::Lerp(Turned, Turned + FMath::FindDeltaAngleDegrees(Turned, Stays ? Outward(Spots[I]) : Heading), Ease(T, Leave, Leave + .22));
                        At = FMath::Lerp(At, Deck, U) + Up * (Stays ? 0 : 34 * sin(UE_DOUBLE_PI * Ease(U, .52, 1.)));
                        if (U >= 1)
                            Yaw = Heading + FMath::FindDeltaAngleDegrees(Heading, Outward(Spots[I])) * Ease(T, There, There + .4);
                        if (U >= 1 || Stays)
                            Left = 0;
                    }
                    // Down into it: some look below, and some at the walls. At the bottom they look round.
                    static const double Looks[] = {-.8, -.55, .5, -.3, .2};
                    const double Under = Pulse(T, Follow, Follow + .5, Landed - .7, Landed);
                    Feel.Gaze = Looks[Seat2 % 5] * Under + .4 * Ease(T, Landed + .2, Landed + .8);
                    Feel.Aside = 26 * sin(T * 1.2 + Seat2 * 2.1) * (Under + Ease(T, Landed + .2, Landed + .8));
                    Feel.Jar = 9 * Pulse(T, There, There + .08, There + .12, There + .5) * !Stays + 6 * Pulse(T, Follow, Follow + .14, Follow + .2, Follow + .7) + 10 * Pulse(T, Landed - .12, Landed, Landed + .05, Landed + .6);
                }
                else
                {
                    // The core opens its eye above them. They turn to it, and need a hand against the light.
                    const double See = Ease(T, Burst + .95 + .1 * Seat2, Burst + 1.75 + .1 * Seat2);
                    Yaw += FMath::FindDeltaAngleDegrees(Turned, Toward(From, Nest)) * See;
                    Feel.Gaze = .85 * See;
                    Feel.Shade = FMath::Max(Feel.Shade, .75 * See * (Seat2 % 2) * (1 - Ease(T, Burst + 2.2, Burst + 3.)));
                    Feel.Shuffle = FMath::Max(Feel.Shuffle, Pulse(See, 0, .1, .9, 1));
                }
                Send(Scene.Squad[I], *Who, At, Yaw, T < Burst + 1.3 && Left <= 0 ? EAct::Fight : EAct::Stand, I * .37, 802, true, Left);
            }
            else
            {
                // Home at the end, they watch the cores wake. Then they turn round and cheer.
                constexpr double End = Beats::Top(true);
                const bool Watch = Last && T > End - .4 && T < End + 2.4 + I * .13, Cheer = Last && T > End + 3. + I * .21;
                FHand &Hand = S.Hands.FindOrAdd(Scene.Squad[I]);
                const double Want = Watch ? 11 + (I - 2) * 9. : Last && T > End - .4 ? 149 - Riding(Spots[I]).Y * .17 : Outward(Spots[I]);
                const double Yaw = Hand.Place == 900 ? Hand.Yaw + FMath::FindDeltaAngleDegrees(Hand.Yaw, Want) * (1 - FMath::Exp(-6 * Dt)) : Want;
                if (Last)
                {
                    // Every core that they have woken shines on them once more. They look for it, and at each other.
                    const double Way2 = Pulse(T, Beats::Rise(true) + .3, Beats::Rise(true) + 1.2, End - 1.2, End - .3);
                    Feel.Gaze = Way2 * (.30 + .42 * sin(T * 1.35 + I * 1.7)) + (Watch ? .75 : 0) * Pulse(T, End - .3, End + .5, End + 2.2 + I * .13, End + 2.8 + I * .13);
                    Feel.Aside = Way2 * 27 * sin(T * 1.05 + I * 2.1);
                    Feel.Gust = .3 * Way2;
                    Feel.Jar = 6 * Pulse(T, Beats::Rise(true), Beats::Rise(true) + .15, Beats::Rise(true) + .25, Beats::Rise(true) + .8) + 9 * Pulse(T, End - .15, End, End + .05, End + .6);
                }
                Send(Scene.Squad[I], *Who, Taproot::Hoist + Riding(Spots[I]) + Up * S.Hoist, Still ? Want : Yaw, Cheer ? EAct::Cheer : EAct::Stand, I * .29, 900, true);
            }
        }
    }
    bool KeeperFights = false;
    V Site = V::ZeroVector;
    struct FPrey
    {
        V At;
        double Yaw;
        bool Lurks; // It circles them, and nobody has struck yet.
    };
    TOptional<FPrey> Prey[2]; // What each of two expeditions has found, and where it looks.
    double SiteGlow = 0;
    for (const auto &Value : Missions)
    {
        const auto One = Value->AsObject();
        if (Report && One == Told)
            continue;
        const FString Type = One->GetStringField(TEXT("kind"));
        const int Real = One->GetIntegerField(TEXT("layer")), Layer = Seat(Real), Build = Kind(One->GetStringField(TEXT("build")));
        const auto Crew = Squad(One);
        if (Truth(Layer) != Real)
        {
            // Their own layer borrows this hall, and is not in the picture.
            Busy.Append(Crew);
            continue;
        }
        const FPost Berth = Posts.FindRef(One->GetIntegerField(TEXT("id")));
        const V Base = Up * Floor(Layer);
        const bool Seen = FMath::Abs(Layer - Level) < 1.3;
        if (Scene.Blocks() && Scene.Kind != EScene::Ride && Layer == Scene.Layer)
        {
            // The stage belongs to the squad that did it.
            Busy.Append(Crew);
            continue;
        }
        if (Seen && FMath::Abs(Layer - Level) < .6)
        {
            Site = Base + (Build >= 0 ? Taproot::Plot(Build) + V(-330, 40, 250) : V(-330, -60, 260));
            SiteGlow = 1;
        }
        const auto Places = Placed(Crew);
        for (int I = 0; I < Crew.Num(); ++I)
        {
            const View *Who = Roster.Find(Crew[I]);
            if (!Who || Busy.Contains(Crew[I]))
                continue;
            Busy.Add(Crew[I]);
            const double Stride = Clock + One->GetIntegerField(TEXT("id")) * 1.9;
            if (Build >= 0)
            {
                const bool Across = Build == 3 && Towers.Contains(Real);
                const V At = Work(Build, I, Across || (Build == 1 && Stands(Layer, 0))), To = Taproot::Plot(Build);
                if (I % 3 != 1)
                    Send(Crew[I], *Who, Base + At, Beside(At, To), EAct::Build, I * .43, Layer, true);
                else
                {
                    // Somebody has to bring the boards.
                    const FLane Lane = Across && I < 3 ? FLane{{-196, 770, 0}, {-150, 606, 0}} : Fetching(Build, Across ? 0 : I / 3);
                    const auto Leg = Pace(Lane.A, Lane.B, Stride, 96, 1.2, I / 3);
                    const bool Laden = !Leg.Back;
                    Send(Crew[I], *Who, Base + Leg.At, Leg.Left > 0 ? Leg.Yaw : Toward(Lane.A, Lane.B), Laden ? EAct::Haul : EAct::Stand, 0, Layer, false, Leg.Left);
                    if (Seen && Laden && PlankIndex < S.Planks.Num())
                        Bring(S.Planks[PlankIndex++], Crew[I], I);
                }
            }
            else if (Type == TEXT("SUP"))
            {
                const FLane Lane = Berth.Ground == EGround::Middle ? Hauling(I) : Elsewhere(Berth.Ground, I);
                const auto Leg = Pace(Lane.A, Lane.B, Stride, 104, 1.5, I);
                Send(Crew[I], *Who, Base + Leg.At, Leg.Left > 0 ? Leg.Yaw : ToCamera, Leg.Back && Leg.Left > 0 ? EAct::Haul : EAct::Stand, 0, Layer, false, Leg.Left);
                if (Seen && LoadIndex < S.Crates.Num() && Leg.Back && Leg.Left > 0)
                    Bring(Loaded(Layer), Crew[I], I);
            }
            else if (Type == TEXT("RCN") || (Type == TEXT("EXP") && Berth.Hunt == EHunt::Astray))
            {
                const FLane Lane = Berth.Ground == EGround::Middle ? Searching(I) : Elsewhere(Berth.Ground, I);
                const auto Leg = Pace(Lane.A, Lane.B, Stride, 86, 2.4, I);
                Send(Crew[I], *Who, Base + Leg.At, Leg.Left > 0 ? Leg.Yaw : ToCamera + (I % 2 ? 62. : -62.), EAct::Stand, 0, Layer, false, Leg.Left);
            }
            else if (Type == TEXT("GAT"))
            {
                // One of them goes up to the ring and asks it, again and again. The others watch, and look up when it answers.
                const double Way = One->GetNumberField(TEXT("fill"));
                const bool Weak = One->GetBoolField(TEXT("weak")), Asks = !Berth.Second && I == (Crew.Num() - 1) / 2 && Way >= .25;
                V At = Berth.Second ? Reserve(I) : Waiting(I);
                double Lifted = 0;
                if (Asks)
                {
                    At += (Taproot::Portal - At).GetSafeNormal2D() * 120;
                    const double Round = FMath::Fmod(Clock, 12.5);
                    Lifted = Round < 7.6 ? .42 * Ease(Round, 0, .6) + 1.08 * Ease(Round, 6.7, 7.6) : 0;
                }
                else if (Way >= .25)
                    Feel.Aside = (I < (Crew.Num() - 1) / 2 ? 20 : -20) * Pulse(FMath::Fmod(Clock + .3 * I, 12.5), .4, 1.1, 3.6, 4.6);
                const double Stars = Weak ? 0 : Ease(Way, .5, .55), Wind = Weak ? 0 : Ease(Way, .75, .8);
                Feel.Gaze = .5 * Stars * Pulse(FMath::Fmod(Clock + 1.7 * I, 9.), 1., 2.2, 5., 6.4);
                Feel.Gust = Wind * (.34 + .14 * sin(Clock * 1.3 + I));
                Feel.Shade = Asks ? 0 : .8 * Wind * Pulse(FMath::Fmod(Clock + 2.9 * I, 13.), 3., 3.5, 5.6, 6.4);
                if (Lifted > 0)
                    Swing2 = Lifted;
                Send(Crew[I], *Who, Base + At, Toward(At, Taproot::Portal), Lifted > 0 ? EAct::Cheer : EAct::Stand, 0, Layer);
            }
            else if (Type == TEXT("BRK"))
            {
                KeeperFights |= Seen;
                const V At = Berth.Second ? Reserve(Places[I]) : Fighting(Places[I]);
                if (!Berth.Second && Places[I] == 0)
                {
                    // Whoever stands in front takes the blows of the guardian, and hits back in between.
                    const double Blow = FMath::Fmod(Clock * Tempo + .1, Bout);
                    Swing2 = FMath::Fmod(Blow + Bout * .5, Bout);
                    Feel.Shade = .8 * Pulse(Blow, .14, .30, .46, .70);
                    Feel.Struck = Blow > .36 ? Blow - .36 : -1;
                    Feel.Force = .3;
                }
                Send(Crew[I], *Who, Base + At, Bearing(At), Berth.Second ? EAct::Stand : EAct::Fight, I * .37, Layer);
            }
            else
            {
                // Each quarter of it is something else, as errands.rs tells it: they look for it, it finds them, they
                // fight, and then they fight their way home with what they came for.
                const int Part = FMath::Clamp(int(4 * One->GetNumberField(TEXT("fill"))), 0, 3);
                const auto &Hunt = Hunting(Berth.Hunt);
                // On the way home the last of them has the load, in front, where it can be seen.
                const bool Loads = Part == 3 && Crew.Num() > 2 && Places[I] == Crew.Num() - 1;
                V At = Hunt.Spots[Loads ? 3 : Part == 3 && Crew.Num() > 4 && Places[I] == 3 ? 4 : Places[I] % 5], Beast = Hunt.Prey;
                const bool Raised = At.Z > 5; // On the hoist nobody walks up and down.
                if (Part == 1)
                    Beast += V(26 * sin(Clock * .47), 58 * sin(Clock * .31), 0);
                if (Seen && Part > 0)
                    Prey[Berth.Hunt == EHunt::Right].Emplace(FPrey{Base + Beast, Toward(Beast, Hunt.Spots[0]), Part == 1});
                if (Part == 0)
                {
                    const FLane Lane = Tracking(At);
                    const auto Leg = Pace(Lane.A, Lane.B, Stride, 74, 2.8, I);
                    const bool Walks2 = !Raised && Leg.Left > 0;
                    if (!Walks2)
                    {
                        Feel.Shade = .8 * Pulse(FMath::Fmod(Clock + 2.7 * I, 8.), .4, 1.1, 3.4, 4.2);
                        Feel.Aside = 30 * sin(Clock * .7 + 2.1 * I);
                    }
                    Send(Crew[I], *Who, Base + (Raised ? At : Leg.At), Walks2 ? Leg.Yaw : Raised ? Toward(At, Beast) : ToCamera + (I % 2 ? 58. : -58.), EAct::Stand, 0, Layer, false, Raised ? 0 : Leg.Left);
                }
                else if (Part == 1)
                {
                    // Nobody strikes yet. They keep their weapons between it and them, and give a step or take one.
                    const V Way = (Beast - At).GetSafeNormal2D();
                    Feel.Ready = 1;
                    Feel.Shuffle = .5 * Pulse(FMath::Fmod(Clock + 1.3 * I, 4.4), .3, .6, 1.5, 1.9);
                    if (!Raised)
                        At += Way * 15 * sin(Clock * .8 + 1.7 * I);
                    Swing2 = 100;
                    Send(Crew[I], *Who, Base + At, Toward(At, Beast), EAct::Fight, 0, Layer);
                }
                else if (Loads)
                {
                    Feel.Aside = 40 * Pulse(FMath::Fmod(Clock, 5.), .4, 1., 2.6, 3.3);
                    Send(Crew[I], *Who, Base + At, ToCamera + .3 * FMath::FindDeltaAngleDegrees(ToCamera, Toward(At, Beast)), EAct::Haul, 0, Layer);
                    if (Seen && LoadIndex < S.Crates.Num())
                        Bring(Loaded(Layer), Crew[I], I);
                }
                else
                    Send(Crew[I], *Who, Base + At, Toward(At, Beast), EAct::Fight, I * .37, Layer);
            }
        }
    }
    int Spot = 0, Present = 0;
    for (const auto &Value : Mercs)
        Present += !Busy.Contains(Value->AsObject()->GetIntegerField(TEXT("id")));
    int Guest = 0;
    // Every now and then somebody at the fire has a story, and the others listen.
    TArray<TPair<int, V>> Circle;
    if (Home && !Scene.Blocks() && !Report && !Evening && Mode != TEXT("Squad"))
        for (const auto &Value : Mercs)
        {
            const auto Who = Value->AsObject();
            const int Id = Who->GetIntegerField(TEXT("id"));
            if (Busy.Contains(Id))
                continue;
            const V Mark = Camped(Circle.Num(), Present);
            Circle.Emplace(Injured(Who) ? INDEX_NONE : Id, Id == Looked ? Ahead(Mark) : Mark);
        }
    constexpr double Telling = 15;
    const double Told2 = FMath::Fmod(Clock, Telling);
    // Seven is far from its neighbors in any round of up to fifteen. Nobody tells two in a row.
    const int Teller = Circle.Num() > 1 ? int(FMath::Fmod(floor(Clock / Telling) * 7, double(Circle.Num()))) : INDEX_NONE;
    const bool Tale = Teller != INDEX_NONE && Circle[Teller].Key != INDEX_NONE;
    for (const auto &Value : Mercs)
    {
        const auto Who = Value->AsObject();
        const int Id = Who->GetIntegerField(TEXT("id"));
        if (Busy.Contains(Id))
            continue;
        const V Mark = Camped(Spot++, Present), At = Id == Looked ? Ahead(Mark) : Mark; // Theirs, also while they are on the hoist.
        const int Seat = Picked.Find(Id);
        if (Seat != INDEX_NONE)
        {
            Send(Id, Who, Taproot::Hoist + Boarded(Seat, Picked.Find(Looked), Picked.Num()), Outward(Seat), EAct::Stand, 0, 0);
            continue;
        }
        if (Scene.Kind == EScene::Origin && T > 5)
        {
            // They wait for the five, watch the cores wake with them, and cheer.
            const int Place = Guest++;
            const V Yard = Honored(Place);
            const bool Cheer = T > Beats::Top(true) + 3.2 + .13 * Place;
            Feel.Gaze = .7 * Pulse(T, Beats::Top(true) - .4 + .1 * Place, Beats::Top(true) + .5 + .1 * Place, Beats::Top(true) + 2.2 + .1 * Place, Beats::Top(true) + 2.8 + .1 * Place);
            Send(Id, Who, Yard, T < Beats::Top(true) + 2.2 + .1 * Place ? Toward(Yard, V(230, 62, 0)) : 149, Cheer ? EAct::Cheer : EAct::Stand, Place * .31, 0);
            continue;
        }
        const double Inward = FMath::RadiansToDegrees(atan2(Fireside.Y - At.Y, Fireside.X - At.X));
        // Turn to the viewer with one shoulder to the fire.
        const double Yaw = ToCamera + .34 * FMath::FindDeltaAngleDegrees(ToCamera, Inward);
        // On the last evening it goes round the fire, again and again.
        const bool Cheers = (Scene.Kind == EScene::Rank && T > 1.1 + .17 * (Spot % 6)) || (Evening && !Scene.Blocks() && Sat > 1. && FMath::Fmod(Sat - 1. - .5 * (Spot % 6), 16.) < 5.5);
        if (Scene.Kind == EScene::Core)
            Feel.Gaze = .7 * Pulse(T, Beats::Top(false) - .2 + .07 * (Spot % 6), Beats::Top(false) + .6 + .07 * (Spot % 6), 9.8, 10.4);
        bool Tells = false;
        if (Tale)
        {
            // It ends well: they laugh.
            const int Mine = Spot - 1;
            const double Late = .13 * (Mine % 5), Laugh = Pulse(Told2, 8.2 + Late, 8.6 + Late, 10. + Late, 10.8 + Late);
            Tells = Mine == Teller && Told2 > 1 && Told2 < 8.4;
            if (Tells)
                Swing2 = .13 * Pulse(Told2, 1.2, 1.7, 2.3, 2.9) + .10 * Pulse(Told2, 3.4, 3.8, 4.2, 4.7) + .26 * Pulse(Told2, 5.9, 6.4, 7.4, 8.2);
            if (Mine == Teller)
                Feel.Aside = 34 * sin(Told2 * .9 + 1) * Pulse(Told2, .8, 1.5, 8., 8.8);
            else
                Feel.Aside = FMath::Clamp(FMath::FindDeltaAngleDegrees(Yaw, Toward(At, Circle[Teller].Value)), -54., 54.) * Pulse(Told2, 1. + 2 * Late, 1.7 + 2 * Late, 8.4 + Late, 9.6 + Late);
            Feel.Jar = 1.9 * Laugh * (1 + sin(Told2 * 21 + Mine));
            Feel.Gaze = .3 * Laugh;
        }
        Send(Id, Who, At, Cheers ? ToCamera + .12 * FMath::FindDeltaAngleDegrees(ToCamera, Inward) : Yaw, Injured(Who) ? EAct::Down : Cheers || Tells ? EAct::Cheer : EAct::Stand, Spot * .31, 0);
    }
    // Hopefuls come in when the player opens the hiring page, from the right. The evening belongs to the company.
    const bool Hiring2 = Home && !Report && !Evening && (Mode == TEXT("Recruit") || (!Focus && !Scene.Blocks() && Mode != TEXT("Roster")));
    if (Hiring2)
        for (int I = 0; I < Pool.Num(); ++I)
        {
            const auto Who = Pool[I]->AsObject();
            // Whoever the player looks at comes forward.
            const V Forward(Mode == TEXT("Recruit") && I == Cursor ? -78 : 0, 0, 0);
            Send(1000000 + Who->GetIntegerField(TEXT("id")), Who, Hiring(I, Pool.Num()) + Forward, ToCamera + (I - (Pool.Num() - 1) * .5) * -7, EAct::Stand, 0, 0, false, 0, true);
        }
    for (auto &Pair : S.Hands)
        if (Pair.Value.Rig && !Pair.Value.Used)
        {
            Pair.Value.Rig->SetVisibility(false);
            Pair.Value.Place = MIN_int32;
        }
        else if (Pair.Value.Rig && FMath::Abs((-Pair.Value.At.Z / Step) - Level) >= 1.35)
            Pair.Value.Rig->SetVisibility(false);
        else if (Pair.Value.Rig && Pair.Value.Rig->IsVisible() && Pair.Value.Rig->GetBoneIndex(TEXT("Spark")) != INDEX_NONE)
        {
            // The saboteur already carries an animated spark on the fuse.
            // A tiny halo follows that exact joint, including during a swing.
            const V Fuse = Bestiary::Joint(Pair.Value.Rig, TEXT("Spark")).GetLocation() - Shaft;
            Air.Glow(Fuse, East * 9, Up * 11, Meadow::Finish(0xff802a, 1., 0., .53 + .13 * sin(Draft * 16. + Pair.Key)));
        }
    // Whoever keeps the seal, and whatever an expedition ran into.
    V Dying = V::ZeroVector; // The heart of the guardian, in the scene that beats it.
    // Its strength goes out of it, and there is a breath of silence before the seal bursts.
    const double Swell = Breaking ? Ease(T, Felled + .1, 2.75) * (1 - Ease(T, 2.8, 2.88)) : 0;
    {
        const FLook Keep = KeeperOf(Barred);
        const bool Seen = FMath::Abs(Barred - Level) < 1.3 && (Breaking ? T < Burst + 1.25 : Shut && (Barred < Deepest || Gateway) && Scene.Kind != EScene::Gate);
        if (Seen && Dress(S.Keeper, Keep.Keeper))
        {
            const bool Fight = KeeperFights || Breaking || Shutting;
            Bestiary::Cue Cue{Clock, Fight ? FMath::Fmod(Clock * .7, 2.1) : 100, Fight ? FMath::Fmod(Clock * .82 + .1, 1.62) : 100, 0, 168, 1, 0, Keep.Size};
            if (Breaking)
            {
                // It ends its last blow before theirs fells it. Then it reels, until nothing holds it together.
                Cue.HurtTime = T < Felled - .2 ? LastBlow(T, (Clock - T) * Tempo + .1, Felled - .2, 0) : 100;
                Cue.HitTime = T < Felled - .2 ? LastBlow(T, (Clock - T) * .7, Felled - .2, 0, 2.1, .7) : 100;
                if (T > Felled)
                    Cue.Fall = T < Burst ? FMath::Min(.14, T - Felled) + (Calm ? 0 : .012 * Swell * sin(Clock * 43)) : .14 + .45 * (T - Burst);
            }
            else if (Shutting)
                // Its last blow is the one that shuts the seal.
                Cue.HurtTime = LastBlow(T, (Clock - T) * Tempo + .1, Slam, .36), Cue.HitTime = T < Slam ? Cue.HitTime : 100;
            // The blast throws it back, away from everybody who fought it. Alone, it waits
            // in the dark behind a squad that only carries crates.
            const double Thrown = Breaking ? FMath::Sqrt(Ease(T, Burst - .02, Burst + .9)) : 0, Reel = Breaking ? Ease(T, Felled, Felled + .22) : 0;
            // It gives ground to a strong squad, hour by hour. A weak one has to give some itself.
            const double Ground = Shutting ? 26 - 50 * Ease(T, Slam + .2, Slam + 1.5) : 40 * Pressed;
            const V Post2 = Fight ? Facing + V(20 * Reel + 150 * Thrown + .4 * Ground, 30 * Reel + 60 * Thrown + Ground, 26 * Swell - 36 * Thrown) : SiteGlow ? V(330, 300, 0) : Aside;
            S.Keeper.Rig->SetVisibility(true);
            Perform(S.Keeper, {Keep.Keeper, Keep.Front, Keep.Span, Keep.Lift}, Cue, Post2 + Up * Floor(Barred),
                    Fight ? Toward(Facing, Fighting(0)) : ToCamera + 12 + (SiteGlow ? 34 * sin(Clock * .31) : 0));
            // On the road, whatever is beaten burns away from its feet up. So does this. It wears that skin from the start
            // of the scene, because it is gray for a moment when it is new, and at the start the picture is still dark.
            const bool Ash = Breaking;
            if (Ash && !DeepAsh)
                DeepAsh = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/M_Defeat.M_Defeat")), this);
            UMaterialInterface *Skin2 = Ash ? static_cast<UMaterialInterface *>(DeepAsh.Get()) : Surface.Get();
            for (int32 Slot = 0; Slot < S.Keeper.Rig->GetNumMaterials(); ++Slot)
                if (S.Keeper.Rig->GetMaterial(Slot) != Skin2)
                    S.Keeper.Rig->SetMaterial(Slot, Skin2);
            if (Ash)
            {
                const double Foot = Shaft.Z + Floor(Barred) + Post2.Z + Keep.Lift - 34, Head2 = Foot + 60 + 250 * Keep.Size;
                DeepAsh->SetScalarParameterValue(TEXT("Height"), T < Felled ? Foot - 400 : FMath::Lerp(Foot, Head2, .16 * Ease(T, Felled + .3, Burst) + .84 * Ease(T, Burst + .1, Burst + 1.25)));
            }
            if (Ash && T > Felled)
                Dying = Post2 + Up * (Floor(Barred) + Keep.Lift + 105 * Keep.Size);
        }
        else if (S.Keeper.Rig)
            S.Keeper.Rig->SetVisibility(false);
        static const TCHAR *Prowlers[] = {TEXT("BoneGuard"), TEXT("GrottoSpinner"), TEXT("CavePrism"), TEXT("BrineWanderer"), TEXT("DuskyTerror"), TEXT("FadeWalker")};
        const int Which = int(TierOf(FMath::Max(1, Near)));
        for (int I = 0; I < 2; ++I)
        {
            FHand &Foe = S.Foes[I];
            // Two in one hall are not of one kind.
            const TCHAR *Name = Prowlers[(Which + I) % UE_ARRAY_COUNT(Prowlers)];
            if (Prey[I] && !Scene.Blocks() && Dress(Foe, Name))
            {
                Foe.Rig->SetVisibility(true);
                // While it circles them it only makes a pass at them now and then.
                const double Pass = FMath::Fmod(Clock * .7 + I, 4.6), Hurts = Prey[I]->Lurks ? 100 : FMath::Fmod(Clock * .82 + .1 + .7 * I, 1.62);
                Perform(Foe, {Name, 100, 130, 0}, {Clock, Prey[I]->Lurks ? Pass : FMath::Fmod(Clock * .7 + .8 + I, 2.6), Hurts, 0, 168, 2. + I, 0, .92}, Prey[I]->At, Prey[I]->Yaw);
            }
            else if (Foe.Rig)
                Foe.Rig->SetVisibility(false);
        }
    }

    // ── Light ──────────────────────────────────────────────────────────────
    const FLook &Look = LookOf(TierOf(FMath::Clamp(Near, 1, Deepest)));
    constexpr double Candela = 625; // Unreal's plain unit for a lamp.
    auto Throw = [&](int Index, V At, FLinearColor Color, double Power) {
        S.Lights[Index]->SetVisibility(Power > .5);
        S.Lights[Index]->SetWorldLocation(Shaft + At);
        S.Lights[Index]->SetLightColor(Color);
        S.Lights[Index]->SetIntensity(Power);
    };
    auto Shine = [&](int Index, V At, uint32 Color, double Power) { Throw(Index, At, Tint(Color), Power); };
    // What a scene asks for is as bright in every color: 1 is the key of a hall, a man's length away.
    auto Even = [](FLinearColor Color, double Strength) { return 11.25 * Strength / FMath::Max(.06f, Color.GetLuminance()); };
    const auto Hall = Row(Near);
    const double FirePulse = 1. + .065 * sin(Draft * 6.7) + .04 * sin(Draft * 11.9 + 1.3) + .025 * sin(Draft * 3.4 + 4.);
    const double Rally = Scene.Kind == EScene::Rank ? Pulse(T, .8, 1.6, 5., 6.2) : 0.;
    const double Struck = Waking ? Pulse(T, Beats::Top(Last) - .1, Beats::Top(Last) + .2, Beats::Top(Last) + .6, Beats::Top(Last) + 2.4) : 0.;
    const V Coals(-50, -372, 12);
    const double Lap = sin(Draft * 6.3) * .5 + sin(Draft * 9.1 + 1) * .5;
    if (Near == 0)
    {
        // Nobody celebrates a squad that had to turn back. A core that wakes makes the fire leap.
        const double Mood = Setback ? .42 : 1 + .5 * Rally;
        Throw(0, Coals + V(-38., 4. * sin(Draft * 5.3), 53. * FirePulse), FMath::Lerp(Tint(0xff923e), Tint(Hue), float(.5 * Struck)),
              Candela * 9.5 * FirePulse * Mood * (1 + .6 * Struck));
        Shine(1, V::ZeroVector, 0, 0);
        Shine(2, V::ZeroVector, 0, 0);
        Shine(3, V(120, 452, 210), 0xffb866, Candela * 8 * Mood);
        Shine(4, V(60, 62, 330), Woken ? Cores()[Woken - 1].Color : 0xff8a4a, Candela * (Woken ? 9 : 3));
        // Somebody new should have a face.
        Shine(5, V(-260, 560, 330), 0xffd0a0, Candela * 14);
    }
    else
        for (int I = S.Chimney ? 4 : 0; I < 6; ++I) // A hall brings its own lamps.
            Shine(I, V::ZeroVector, 0, 0);
    if (S.Chimney)
    {
        // The lanterns that fly by have the light of the region that they hang in. Tools/deepset/works.py has their places.
        static const V Lanterns[] = {{40, -318, 236}, {40, 322, 616}};
        FLinearColor Glow = Tint(0xffb866);
        if (Scene.Kind == EScene::Ride)
        {
            const FLook &Region2 = LookOf(TierOf(FMath::Clamp(Counted(Scene.Layer, (T - .5) / (Scene.Length - .8)), 1, Deepest)));
            Glow = FMath::Lerp(Tint(Region2.Lamp), Tint(Region2.Accent), .45f);
        }
        for (int Side = 0; Side < 2; ++Side)
        {
            const int First = FMath::FloorToInt((Eye.Target.Z - S.Run - Lanterns[Side].Z) / Step);
            for (int I : {First, First + 1})
                Throw(2 * Side + (I & 1), Lanterns[Side] + V(-20, 0, S.Run + I * Step), Glow, Candela * 11);
        }
        for (auto &One : S.Roots)
        {
            One.Glow(1.4, Beat.Front > 0 ? Fire : FLinearColor(1, .27f, .05f));
            One.Skin->SetScalarParameterValue(TEXT("Front"), Climb);
            One.Skin->SetScalarParameterValue(TEXT("Blaze"), 7 * Beat.Front);
        }
    }
    Shine(6, Site, 0xffc27a, Candela * 9 * SiteGlow * (1 + .06 * Lap));
    // The lamp under the hoist reaches the next floor before the people do.
    {
        const bool Shown = FMath::Abs(S.Hoist - Eye.Target.Z) < 1100;
        const double Swing = Calm || Still ? 0 : sin(Clock * UE_DOUBLE_PI) * 3;
        Shine(7, Taproot::Hoist + V(-104, Swing, S.Hoist - 44), 0xffb866, Shown ? Candela * 6.6 * (1 + .02 * Lap) : 0);
        Shine(9, Taproot::Hoist + V(-60, 0, S.Hoist + 250), 0xffb866, Shown && Scene.Blocks() ? Candela * 1.3 : 0);
    }
    {
        // Between two regions the air changes with the way.
        const FAir &A = AirOf(int(Level)), &B = AirOf(FMath::Min(Deepest, int(Level) + 1));
        const double Part = FMath::Frac(Level);
        FLinearColor Wash = FLinearColor::White;
        if (const auto *Bud = Beneath(Truth(Near)))
        {
            const FLinearColor Color = Tint(Bud->Color);
            Wash = FMath::Lerp(Wash, Color * (1.2f / FMath::Max(.05f, Color.GetMax())), .85f);
        }
        S.Wash = Still || Opening ? Wash : FMath::Lerp(Wash, S.Wash, float(FMath::Exp(-5 * Dt)));
        auto Set = [&](UDirectionalLightComponent *Sun, uint32 FAir::*Tone, double FAir::*Lux) {
            Sun->SetVisibility(true);
            Sun->SetLightColor(FMath::Lerp(Tint(A.*Tone), Tint(B.*Tone), float(Part)) * (Tone == &FAir::Face ? FLinearColor::White : S.Wash));
            Sun->SetIntensity(FMath::Lerp(A.*Lux, B.*Lux, Part));
        };
        Set(S.Face, &FAir::Face, &FAir::FaceLux);
        Set(S.Rim, &FAir::Rim, &FAir::RimLux);
        Set(S.Beyond, &FAir::Far, &FAir::FarLux);
        // The face light comes from the key's side, and the rim from behind on the other.
        const double Side = FMath::Lerp(A.Side, B.Side, Part);
        S.Face->SetWorldRotation(FRotator(-30, 24 * Side, 0));
        S.Rim->SetWorldRotation(FRotator(-17, 180 + 49 * Side, 0));
        // Under the open sky the moon draws the edges.
        const double Sky2 = 1 - FMath::SmoothStep(.2, .9, Level);
        S.Moon->SetVisibility(Sky2 > 0);
        S.Moon->SetLightColor(Tint(0x9db6ff));
        S.Moon->SetIntensity(3.6 * Sky2);
        S.Night->SetVisibility(Sky2 > 0);
        S.Night->SetLightColor(Tint(0xb2c0ff));
        S.Night->SetIntensity(1.9 * Sky2);
        S.Veil->SetVisibility(true);
        S.Veil->SetWorldLocation(Shaft + V(0, 0, Eye.Target.Z));
        // Fog begins behind the back wall, wherever the camera stands.
        S.Veil->SetStartDistance(FMath::Max(0., 560 - (DeepCamera->GetActorLocation().X - Shaft.X)));
        S.Veil->SetFogDensity(FMath::Lerp(A.Thick, B.Thick, Part));
        S.Veil->SetFogMaxOpacity(.60);
        // Only the nearest hall has a view behind its arches. Between two halls the haze would show instead.
        const double Between = FMath::SmoothStep(.30, .46, FMath::Abs(Level - Near));
        S.Veil->SetFogInscatteringColor(FMath::Lerp(Tint(A.Fog), Tint(B.Fog), float(Part)) * S.Wash * float(1 - .8 * Between));
    }
    {
        // A scene brings its own lights. Bounced light would arrive after the flash is
        // over, so one wide and soft light stands in for it.
        auto Beam = [&](ULocalLightComponent *Lamp, V At, FRotator Way, FLinearColor Color, double Candelas) {
            Lamp->SetVisibility(Candelas > .02);
            Lamp->SetWorldLocationAndRotation(Shaft + At, Way);
            Lamp->SetLightColor(Color);
            Lamp->SetIntensity(Candelas);
        };
        // Out of the shaft, below whatever still closes it.
        const FLinearColor Broken = FMath::Lerp(Seam, Tint(0xfff4ea), float(Beat.White));
        const double Below = Breaking ? Beat.Below : Plugged ? .04 + .3 * Strain + .55 * Strain * Strain * (1 + .15 * sin(Clock * 1.7)) : 0;
        Beam(S.Below, Taproot::Hoist + Up * (Floor(Barred) - 125), FRotator(90, 0, 0), Broken, Even(Broken, Below));
        // The fire that runs up the root.
        if (Beat.Front > 0)
            Throw(8, Heart(Climb) - V(190, 0, 0), Fire, Candela * Even(Fire, Beat.Front));
        else if (Scene.Kind == EScene::Raise) // The dust lights up where a building lands.
            Shine(8, Taproot::Plot(Scene.Build) + V(-140, 0, Floor(Scene.Layer) + 60), 0xffc27a, Candela * 6 * Pulse(T, 2.98, 3.03, 3.08, 3.34));
        else if (!Dying.IsZero()) // What goes out of the guardian lights the hall.
            Throw(8, Dying - V(170, 60, 0), Seam, Candela * Even(Seam, .9 * Swell + (Calm ? .5 : 2.2) * Pulse(T, Burst - .02, Burst + .05, Burst + .12, Burst + 1.)));
        else
            Shine(8, V::ZeroVector, 0, 0);
        // Daylight from the other side.
        const FLinearColor Morning = Tint(0xfff1d8);
        const double Shining = !Ringed ? 0 : Scene.Kind == EScene::Gate ? Beat.Gate : Gateway ? .9 : FMath::Max(.8 * Answer, Vain ? 0. : .4 * Ease(Asking, .45, 1.));
        S.Pane->SetSourceWidth(FMath::Max(12., 400 * Wide));
        S.Pane->SetSourceHeight(400);
        Beam(S.Pane, Taproot::Portal + V(-24, 0, Floor(Deepest)), FRotator(-8, 180, 0), Morning, 7 * Even(Morning, Shining));
        const bool Flying = Beat.Front > 0;
        const FLinearColor Back = Flying ? Fire : Scene.Kind == EScene::Gate ? Morning : Broken;
        const double Returned2 = Flying ? Beat.Front : Scene.Kind == EScene::Gate ? Beat.Gate : Breaking ? Beat.Below : 0;
        Beam(S.Bounce, V(-500, 0, 350 + (Flying ? Climb - Nest.Z : Floor(Scene.Layer))), FRotator::ZeroRotator, Back, Returned2 > .1 ? 2.8 * Even(Back, Returned2) : 0);

        auto &Optics = DeepCamera->GetCameraComponent()->PostProcessSettings;
        Optics.bOverride_AutoExposureBias = true;
        // Eyes get used to the dark. The camp has a fire and a sky and needs less of that.
        const double Dark = FMath::Clamp(Level, 0., 1.);
        Optics.AutoExposureBias = RoadCamera->GetCameraComponent()->PostProcessSettings.AutoExposureBias + Beat.Exposure + .06 + .16 * Dark;
        Optics.bOverride_ColorGamma = true;
        Optics.ColorGamma = FVector4(1, 1, 1, 1.08 + .24 * Dark);
        Optics.BloomIntensity = Beat.Bloom;
    }

    // ── Air: dust, embers and the light that climbs ────────────────────────
    Mesh Smoke(false);
    {
        const V Middle(0, 0, Eye.Target.Z);
        const FLinearColor Mote = Tint(Near == 0 ? 0xffb266 : Look.Accent);
        const uint32 Dust = Near == 0 ? 0xffb266 : Look.Accent;
        // Three steps that never fall into a row, so that no line shows in the dust.
        for (int I = 0; I < 64 && !Calm; ++I)
        {
            const double Life = FMath::Frac(.8191725134 * I + Clock * (.019 + .004 * (I % 5)));
            const double Way = Near == 5 ? 1 : TierOf(FMath::Max(1, Near)) == ETier::Reach ? -1 : 1;
            const V At(-330 + 760 * FMath::Frac(.6710436067 * I), -900 + FMath::Frac(.5497004779 * I) * 1800 + 30 * sin(Clock * .4 + I), Way * (Life - .5) * 860);
            const double Size = 1.1 + .55 * (I % 4);
            Air.Glow(Middle + At, East * Size, Up * Size, Meadow::Finish(Dust, 1, 0, 1.1 * sin(Life * UE_DOUBLE_PI) / FMath::Max(.35f, Mote.GetLuminance())));
        }
        if (Home)
        {
            const double Strength = (Setback ? .64 : Evening ? 1.13 : 1. + .18 * Rally) * (1. + .23 * Struck);
            // Thread the wood fire between the spokes. A low flame curls
            // in front of the logs and the tall one rises behind them.
            const V AcrossFire = (Up ^ Aim.Vector()).GetSafeNormal();
            Air.Burn(Coals + V(8, 1, 7), AcrossFire * 59., Up * (131. * Strength * FirePulse), Mesh::Fuel::Wood, 8.7);
            Air.Burn(Coals + V(-9, -21, 2), AcrossFire * 24., Up * (74. * Strength) - AcrossFire * 10., Mesh::Fuel::Torch, 4.2, .84);
            Air.Burn(Coals + V(-19, 16, 1), AcrossFire * 22., Up * (63. * Strength) + AcrossFire * 6., Mesh::Fuel::Torch, 1.2, .78);
            Air.Glow(Coals + V(-31, 0, 26), AcrossFire * 92, Up * 71, Meadow::Finish(0xff7022, 1, 0, .14 * FirePulse * Strength));
            for (int I = 0; I < 11 && !Calm; ++I)
            {
                const double Life = FMath::Frac(.8191725134 * I + Draft * (.47 + .054 * (I % 4)));
                const double Drift = (17 + Life * 31) * sin(I * 2.2 + Life * 1.7) + 22 * Life * Life;
                const V At = Coals + V(-22 + 19 * sin(I * 1.3), Drift, 32 + (106 + 15 * (I % 5)) * Life);
                Air.Glow(At, AcrossFire * (1.8 - Life), Up * (3.3 - Life * 2), Meadow::Finish(I % 3 ? 0xff8926 : 0xffce72, 1, 0, 2.4 * (1 - Life) * Strength));
            }
            for (int I = 0; I < 5 && !Calm; ++I)
            {
                const double U = FMath::Frac(I * .2 + Draft * .27), Radius = 19. + 49. * U;
                const V At = Coals + V(18, 14 * sin(7 * U + I) + 84 * U * U, 72 + 206 * U);
                Smoke.Puff(At, AcrossFire * Radius, Up * Radius * 1.37, FLinearColor(.28, .24, .23), .13 * sin(U * UE_DOUBLE_PI), I);
            }
        }
        if (Plugged && !Breaking && Strain > 0)
        {
            // What waits below shines through every gap that they have opened. The stones hide the rest of it.
            const uint32 Color = Seam.GetClamped().ToFColorSRGB().ToPackedARGB() & 0xffffff;
            const V Under = Taproot::Hoist + Up * (Floor(Barred) - 50);
            const double Leak = Strain * Strain * (1 + .12 * sin(Clock * 1.7));
            for (const double Deep2 : {-74., -34.})
                Air.Glow(Under + V(Deep2, 0, 0), East * 170, Up * 74, Meadow::Finish(Color, 1, 0, 1.5 * Leak));
            Air.Glow(Under + V(-60, 0, 78), East * 190, Up * 96, Meadow::Finish(Color, 1, 0, .11 * Leak));
            for (int I = 0; I < 16 && !Calm; ++I)
            {
                const double Life = FMath::Frac(.8191725134 * I + Clock * (.16 + .02 * (I % 4))), A = I * 2.399;
                Air.Glow(Under + V(-104 + 12 * sin(A), 128 * sin(A * 1.7) + 7 * sin(Clock + A), 10 + 170 * Life), East * (2.2 - Life), Up * (2.8 - 1.2 * Life), Meadow::Finish(Color, 1, 0, 3.2 * Leak * sin(Life * UE_DOUBLE_PI)));
            }
        }
        if (Shutting && T > Slam - .05 && T < Slam + 2.4)
        {
            // Eight stones fall into place at once. Dust comes out from between them.
            const double Age = T - Slam + .05;
            const uint32 Color = FMath::Lerp(Tint(0x9c8b74), Tint(LookOf(TierOf(Scene.Layer)).Accent), .35f).ToFColorSRGB().ToPackedARGB() & 0xffffff;
            const V Ring2 = Taproot::Hoist + Up * Floor(Scene.Layer);
            for (int I = 0; I < 56; ++I)
            {
                // Every puff has a place, a size and a height of its own, or they add up to one white band.
                const double Side = 2 * FMath::Frac(.6180339887 * I) - 1, Luck = FMath::Frac(.7548776662 * I), Depth = FMath::Frac(.5698402910 * I);
                const double Out = FMath::Sqrt(Age), Grown = (9 + 17 * Luck) * (1 + 1.7 * Out);
                const V Puff(-150 + 120 * Depth, Side * (128 + 150 * Out * (.4 + Luck)), -8 + (24 + 130 * Depth) * Out * (1 - .5 * FMath::Abs(Side)));
                Air.Glow(Ring2 + Puff, East * Grown, Up * (.8 * Grown), Meadow::Finish(Color, 1, 0, (.03 + .05 * Luck) * FMath::Square(1 - Age / 2.45)));
            }
            for (int I = 0; I < 26 && !Calm; ++I)
            {
                // Splinters jump and fall back.
                const double Side = 2 * FMath::Frac(.6180339887 * I + .3) - 1, Luck = FMath::Frac(.7548776662 * I + .5), Fly = 190 + 170 * Luck;
                const double Rise = Fly * Age - 490 * Age * Age;
                if (Rise > -20)
                    Air.Glow(Ring2 + V(-140 + 40 * Luck, Side * (130 + 120 * Age), Rise), East * (1.4 + Luck), Up * (1.4 + Luck), Meadow::Finish(Color, 1, 0, 1.6 * (1 - Age / 2.45)));
            }
        }
        if (Breaking)
        {
            const uint32 Color = CoreAt(Scene.Layer) ? CoreAt(Scene.Layer)->Color : LookOf(TierOf(Scene.Below())).Accent;
            const V Mouth = Taproot::Hoist + V(-150, 0, Floor(Scene.Layer) + 10);
            const double Blast = Calm ? 0 : Pulse(T, Burst - .02, Burst + .04, Burst + .08, Burst + .7), Column = Pulse(T, Burst, Burst + .2, Burst + .5, Burst + 2.4);
            Air.Glow(Mouth, East * (240 + 460 * Ease(T, Burst, Burst + .4)), Up * (150 + 300 * Ease(T, Burst, Burst + .4)), Meadow::Finish(Color, 1, 0, .8 * Blast));
            Air.Glow(Mouth, East * 150, Up * 110, Meadow::Finish(0xffffff, 1, 0, .9 * Blast));
            if (!Dying.IsZero())
            {
                const V Heart2 = Dying - V(130, 0, 0);
                const double Star = Calm ? 0 : Pulse(T, Burst - .02, Burst + .04, Burst + .1, Burst + .6);
                Air.Glow(Heart2, East * (40 + 130 * Swell + 330 * Star), Up * (40 + 130 * Swell + 330 * Star), Meadow::Finish(Color, 1, 0, .55 * Swell + .9 * Star));
                Air.Glow(Heart2, East * (14 + 40 * Swell + 90 * Star), Up * (14 + 40 * Swell + 90 * Star), Meadow::Finish(0xffffff, 1, 0, .8 * Swell + Star));
                // It breaks out of it, one ray after another.
                for (int I = 0; I < 9; ++I)
                {
                    const double Open = Ease(T, Felled + .12 * I + .1, Felled + .12 * I + .22) * (1 - Ease(T, 2.8, 2.88)) + .8 * Star, A = 2.399 * I + .5 + (Calm ? 0 : .07 * sin(Clock * 2.3 + I));
                    const V Way = East * cos(A) + Up * sin(A), Across = East * -sin(A) + Up * cos(A);
                    const double Reach = (110 + 34 * (I % 4)) * Open;
                    Air.Glow(Heart2 + Way * Reach * .8, Way * Reach, Across * (5 + 3 * (I % 3)) * Open, Meadow::Finish(I % 3 ? Color : 0xffffff, 1, 0, 1.1 * Open));
                }
                // This is what kept the seal shut. It runs back into the stones, and they cannot hold it.
                for (int I = 0; I < 40 && T < Burst; ++I)
                {
                    const double Life = FMath::Frac(.6180339887 * I + .95 * T), Flow = Pulse(T, Felled + .3, Felled + .7, 2.78, 2.9), Luck = FMath::Frac(.7548776662 * I);
                    const V On = FMath::Lerp(Heart2, Mouth, Life * Life) + Up * (70 * sin(UE_DOUBLE_PI * Life) + 26 * (Luck - .5)) + East * 18 * sin(I * 2.4 + 6 * Life);
                    Air.Glow(On, East * (2.4 + 3 * Luck), Up * (2.4 + 3 * Luck), Meadow::Finish(I % 4 ? Color : 0xffffff, 1, 0, 1.7 * Flow * sin(UE_DOUBLE_PI * Life)));
                }
            }
            // What is left of it: embers that fly up and go out.
            const V Ember2 = Facing + V(-20, 90, Floor(Scene.Layer) + 130);
            for (int I = 0; I < 90 && T > Burst && T < Burst + 2.1; ++I)
            {
                const double Luck = FMath::Frac(.7548776662 * I + .5), Start = .8 * FMath::Frac(.5698402910 * I), Age = T - Burst - Start;
                if (Age <= 0 || Age > 1.3)
                    continue;
                const double A = I * 2.399, Speed = 60 + 210 * Luck * (1 - Start);
                const V Spark = Ember2 + V(60 * sin(I * 1.7), 70 * cos(I * 3.1), -90 + 220 * Start);
                Air.Glow(Spark + V(0, cos(A) * Speed * Age + 14 * sin(5 * Age + I), (sin(A) * Speed * .7 + 90) * Age), East * (3.4 - 2 * Age), Up * (3.4 - 2 * Age), Meadow::Finish(I % 3 ? 0xff9a3c : Color, 1, 0, 2.2 * (1 - Age / 1.3)));
            }
            // Dust hangs in the shaft, lit from below.
            for (int I = 0; I < 5; ++I)
                Air.Glow(Mouth + Up * (40 + 92 * I), East * (118 - 9 * I), Up * 120, Meadow::Finish(Color, 1, 0, .17 * Column * (1 - .16 * I)));
            for (int I = 0; I < 34 && T > Burst && T < Burst + 2.2; ++I)
            {
                const double Age = T - Burst, A = I * 2.399, Speed = 170 + 60 * (I % 5);
                const V Out = Mouth + V(-40, cos(A) * Speed * Age, (260 + 40 * (I % 6)) * Age - 330 * Age * Age + 20 * sin(A));
                Air.Glow(Out, East * (12 + 34 * Age), Up * (12 + 34 * Age), Meadow::Finish(I % 3 ? 0x8d8494 : Color, 1, 0, .2 * (1 - Age / 2.2)));
            }
            if (Beat.Front > 0 && !Calm)
            {
                // The root itself burns. Around the head of the fire the air glows, and sparks fall behind.
                const FLinearColor Lit2 = Fire / FMath::Max(.2f, Fire.GetLuminance() * 2);
                const uint32 Ink = Lit2.GetClamped().ToFColorSRGB().ToPackedARGB() & 0xffffff;
                const V Head = Heart(Climb) - V(150, 0, 0);
                Air.Glow(Head, East * 190, Up * 230, Meadow::Finish(Ink, 1, 0, .16 * Beat.Front));
                Air.Glow(Head, East * 46, Up * 80, Meadow::Finish(0xfff4dd, 1, 0, .34 * Beat.Front));
                for (int I = 0; I < 26; ++I)
                {
                    const double Life = FMath::Frac(.8191725134 * I + Clock * (.7 + .1 * (I % 3))), A = I * 2.399;
                    Air.Glow(Heart(Climb - 420 * Life) + V(-140, cos(A) * (24 + 130 * Life), 30 * sin(A)), East * 3.4, Up * (3.4 + 9 * (1 - Life)), Meadow::Finish(Ink, 1, 0, 1.5 * Beat.Front * (1 - Life)));
                }
            }
            if (Last)
            {
                // Home: every core answers in its turn, then all of them together.
                constexpr double End = Beats::Top(true);
                const double Together = Pulse(T, End + 2.6, End + 3.5, End + 3.7, End + 5.3);
                for (int Index = 0; Index < Cores().Num(); ++Index)
                {
                    const double Mine = End - .2 + .4 * Index, Age = FMath::Max(0., T - Mine), Flare = Pulse(T, Mine, Mine + .12, Mine + .2, Mine + 1.1);
                    const V At = Knot(Index) - V(60, 0, 0);
                    Air.Glow(At, East * (60 + 70 * Flare + 50 * Together), Up * (60 + 70 * Flare + 50 * Together), Meadow::Finish(Cores()[Index].Color, 1, 0, .5 * Flare + .35 * Together));
                    for (int I = 0; I < 12 && T > Mine; ++I)
                    {
                        const double Life = FMath::Frac(Age * .23 + .8191725134 * I), A = I * 2.399 + Index;
                        Air.Glow(At + V(-30, cos(A) * (40 + 330 * Life), 30 + 420 * Life + 30 * sin(A)), East * 4.5, Up * 4.5,
                                 Meadow::Finish(Cores()[Index].Color, 1, 0, 2.2 * sin(Life * UE_DOUBLE_PI) * Ease(Age, 0, .6)));
                    }
                }
            }
        }
        else if (Scene.Kind == EScene::Gate)
        {
            const V Mid = Taproot::Portal + Up * Floor(Deepest);
            for (int I = 0; I < 40; ++I)
            {
                // Light falls in towards the ring, then stops falling.
                const double Life = FMath::Frac(.8191725134 * I + T * .34), A = I * 2.399, Q = FMath::Lerp(720., 120., Life);
                Air.Glow(Mid + V(-150 * Life, cos(A) * Q, sin(A) * Q * .7), East * 5, Up * 5, Meadow::Finish(I % 2 ? 0xffc4ee : 0xf384cb, 1, 0, 2 * sin(Life * UE_DOUBLE_PI) * Ease(T, .6, 3.)));
            }
            // And from whoever asks it to open, two threads of light run up to the ring and around each other.
            const double Asked = Pulse(T, 2.5, 3., 3.4, 3.5);
            if (Asked > 0 && Scene.Squad.Num())
            {
                const int Lead = (Scene.Squad.Num() - 1) / 2;
                const V Tip = Waiting(Lead) + (Taproot::Portal - Waiting(Lead)).GetSafeNormal2D() * 150 + Up * (Floor(Deepest) + 200);
                Air.Glow(Tip, East * 46, Up * 46, Meadow::Finish(0xffc4ee, 1, 0, .7 * Asked));
                Shine(9, Tip - V(60, 0, 0), 0xffa8e4, Candela * 12 * Asked);
                for (int I = 0; I < 64; ++I)
                {
                    const double Life = FMath::Frac(.6180339887 * I + T * 1.3), Swirl = Life * 11 - T * 4 + (I % 2) * UE_DOUBLE_PI, Loose3 = 30 * sin(Life * UE_DOUBLE_PI);
                    const double Big = 3 + 4 * FMath::Frac(I * .7548776662);
                    Air.Glow(FMath::Lerp(Tip, Mid, Life) + V(0, cos(Swirl) * Loose3, sin(Swirl) * Loose3), East * Big, Up * Big, Meadow::Finish(I % 3 ? 0xffc4ee : 0xfff0c8, 1, 0, 2.6 * Asked * (.4 + .6 * Life)));
                }
            }
            // It breathes in once for everybody who goes through.
            double Taken = 0;
            for (const double Step2 : Leaving)
                Taken += Pulse(T, Step2 - .15, Step2 + .05, Step2 + .1, Step2 + .8);
            Air.Glow(Mid - V(140, 0, 0), East * (180 + 220 * Wide), Up * (180 + 220 * Wide), Meadow::Finish(0xffd9e8, 1, 0, .004 * FMath::Min(1.6, Beat.Gate) + .10 * Taken));
        }
        if (Ringed && Asking > 0)
        {
            const V Mid = Taproot::Portal + Up * Floor(Deepest);
            const double Open = Scene.Kind == EScene::Gate ? 1 - Wide : Gateway ? 0. : 1.;
            for (int I = 0; I < Cores().Num(); ++I)
            {
                // Six stones, one for every core, from the first to the last.
                const double A = UE_DOUBLE_PI * (1. / 3 - I / 3.), Flicker = .55 + .45 * sin(Clock * 7.3 + I * 2) * sin(Clock * 3.1 + I);
                const double Burns = Vain ? (I < 2 ? Ease(Asking * 6, I + .3, I + .8) * Flicker : 0) : Ease(Asking * 6.6, I + .2, I + 1.) * (.86 + .14 * sin(Clock * 1.9 - I));
                if (Burns < .01)
                    continue;
                const V Stone(-62, cos(A) * 272, sin(A) * 272);
                const uint32 Tone = Cores()[I].Color;
                Air.Glow(Mid + Stone, East * 74, Up * 74, Meadow::Finish(Tone, 1, 0, .5 * Burns));
                Air.Glow(Mid + Stone, East * 26, Up * 26, Meadow::Finish(0xfff4e4, 1, 0, .75 * Burns));
                // What it gives goes to the middle.
                for (int K = 0; K < 9 && Open > .1; ++K)
                {
                    const double Life = FMath::Frac(.6180339887 * K + Clock * .16 + I * .29);
                    const V At = FMath::Lerp(Stone, V(-20, 0, 0), Life) + V(0, -sin(A), cos(A)) * 26 * sin(Life * 5 + Clock * .8 + I);
                    Air.Glow(Mid + At, East * 4.5, Up * 4.5, Meadow::Finish(Tone, 1, 0, 2.4 * Burns * Open * sin(Life * UE_DOUBLE_PI)));
                }
            }
            // There are stars in it now, and they are not ours.
            const double Stars = Vain || Gateway ? 0 : Ease(Asking, .5, .62) * Open, Wind = Vain || Gateway ? 0 : Ease(Asking, .75, .85) * Open;
            for (int I = 0; I < 60 && Stars > 0; ++I)
            {
                const double Q = 226 * FMath::Sqrt((I + .5) / 60), A = I * 2.39996 + Clock * .02, Size = 2.4 + 4.2 * FMath::Square(FMath::Frac(I * .7548776662));
                Air.Glow(Mid + V(6, cos(A) * Q, sin(A) * Q), East * Size, Up * Size, Meadow::Finish(I % 4 ? 0xfff0dc : 0xbfe4ff, 1, 0, Stars * (1.6 + 1.2 * sin(Clock * (1.1 + .13 * (I % 7)) + I))));
            }
            if (Stars > 0)
                Air.Glow(Mid, East * 210, Up * 210, Meadow::Finish(0xffc4ee, 1, 0, (.10 + .16 * Wind) * Stars * (1 + .25 * sin(Clock * 1.1))));
            // And wind out of it, toward them and past them.
            for (int I = 0; I < 56 && Wind > 0 && !Calm; ++I)
            {
                const double Life = FMath::Frac(.8191725134 * I + Clock * (.22 + .05 * (I % 3))), A = I * 2.399, Q = 40 + 150 * FMath::Frac(I * .57) + 330 * Life;
                Air.Glow(Mid + V(-820 * Life, cos(A) * Q, sin(A) * Q * .6 - 110 * Life), East * (3 + 15 * Life), Up * 2.6, Meadow::Finish(I % 3 ? 0xffd9f2 : 0xe8f4c0, 1, 0, 1.7 * Wind * sin(Life * UE_DOUBLE_PI)));
            }
        }
        // New gear, and everybody can see it: a column of gold around whoever was promoted.
        for (const auto &Pair : S.Hands)
        {
            const double Age = Clock - Pair.Value.Raised;
            if (!Pair.Value.Used || Age > 2.4)
                continue;
            const double Shines = Pulse(Age, 0, .18, .8, 2.3);
            const V Foot = Pair.Value.At - V(40, 0, 0);
            Shine(9, Pair.Value.At + V(-120, 0, 170), 0xffd27a, Candela * 14 * Shines);
            Air.Glow(Foot + Up * 90, East * 74, Up * 150, Meadow::Finish(0xffc45a, 1, 0, .26 * Shines));
            for (int I = 0; I < 24 && !Calm; ++I)
            {
                const double Life = FMath::Frac(.8191725134 * I + Age * .7), A = I * 2.399 + 2.2 * Age;
                Air.Glow(Foot + V(24 * cos(A), 52 * sin(A), 8 + 240 * Life), East * 2.6, Up * (4 + 5 * (1 - Life)), Meadow::Finish(0xffd98a, 1, 0, 2.4 * Shines * sin(Life * UE_DOUBLE_PI)));
            }
        }
        if (Scene.Kind == EScene::Raise)
        {
            const V Foot = Taproot::Plot(Scene.Build) + V(-130, 0, Floor(Scene.Layer) + 20);
            const double Age = FMath::Max(0., T - 3.), Puff = Pulse(T, 2.95, 3.05, 3.1, 4.2);
            for (int I = 0; I < 14; ++I)
                Air.Glow(Foot + V(0, (I - 6.5) * (24 + 34 * Age), 14 * sin(I * 1.9) + 30 * Age), East * (40 + 60 * Age), Up * (26 + 40 * Age), Meadow::Finish(0xcdbda6, 1, 0, .2 * Puff));
        }
    }
    S.Smoke->SetVisibility(Home && !Calm);
    if (Home && !Calm)
    {
        auto *Billow = CastChecked<UMaterialInstanceDynamic>(S.Smoke->GetMaterial(0));
        Billow->SetScalarParameterValue(TEXT("BreezeSeconds"), Draft);
        Smoke.Apply(S.Smoke, Billow);
    }
    Air.Apply(S.Air, Haze, WorldFire);
    S.Air->SetVisibility(true);

    // ── Rings on the ground: who is chosen, and what the pointer means ─────
    {
        Mesh Marks(false);
        // Open in the middle: light on the ground there would lie over their boots.
        auto Ring = [&](V At, double R, uint32 Color, double Gain) {
            for (int I = 0; I < 28; ++I)
            {
                const double A = 2 * UE_DOUBLE_PI * I / 28;
                const V Bead = At + V(cos(A) * R * .74, sin(A) * R * .74, 3);
                Marks.Glow(Bead, V(R * .3, 0, 0), East * R * .3, Meadow::Finish(Color, 1, 0, Gain * .55));
                Marks.Glow(Bead + V(0, 0, 1), V(9, 0, 0), East * 9, Meadow::Finish(Color, 1, 0, Gain * 1.6));
            }
        };
        const bool People = Mode == TEXT("Roster") || Mode == TEXT("Recruit") || Mode == TEXT("Squad");
        const auto &Picks = Deep->GetArrayField(TEXT("rows"));
        int Chosen = MIN_int32;
        if (People && (!Focus || Mode == TEXT("Roster")) && !Scene.Blocks() && !Report && !Evening && Picks.IsValidIndex(Cursor))
        {
            Chosen = Picks[Cursor]->AsObject()->GetIntegerField(TEXT("id")) + (Mode == TEXT("Recruit") ? 1000000 : 0);
            if (const FHand *Hand = S.Hands.Find(Chosen); Hand && Hand->Used)
                Ring(Hand->At, 66, 0xffcf6a, .5 + .07 * sin(Clock * 3));
        }
        // The squad that the ledger has chosen, also when others share its floor.
        if (Mission && !Scene.Blocks() && !Report && !Evening)
            for (const int Id : Squad(Mission))
                if (const FHand *Hand = S.Hands.Find(Id); Hand && Hand->Used && Id != Chosen)
                    Ring(Hand->At, 58, 0x6fe6ff, .34 + .05 * sin(Clock * 3));
        Marks.Apply(S.Marks, Haze);
        S.Marks->SetVisibility(true);
    }

    // ── What the interface may point at ────────────────────────────────────
    auto &Sight = S.Sight;
    Sight.Layer = Near == Focus ? Truly : Near;
    Sight.Playing = Scene.Blocks();
    Sight.Great = Scene.Great();
    Sight.Nudged = Sight.Great && Clock - S.Nudged < 5;
    ReadErrands(Sight);
    Sight.Evening &= Evening;
    Sight.Title.Reset();
    Sight.Over.Reset();
    Sight.Line.Reset();
    Sight.Ink = Sight.LineInk = 0;
    Sight.Grand = false;
    const double Tail = Scene.Length - T;
    Sight.Bars = Scene.Blocks() ? Ease(T, 0, .4) * (Reviewing ? 1 : Ease(Tail, 0, .4)) : 0;
    double Scale = 1;
    if (Focus > 0 && !Scene.Blocks())
        for (int I = 0; I < 4; ++I)
        {
            FDeepSight::FSpot Mark;
            static const double Tall[] = {270, 160, 455, 105};
            Mark.Kind = I;
            const V Foot = Taproot::Plot(I) + Up * Floor(Focus);
            if (Project(Foot, Mark.Foot, Mark.Scale) && Project(Foot + Up * Tall[I], Mark.Top, Mark.Scale))
                Sight.Plots.Add(Mark);
        }
    Sight.Lamps.Reset();
    if (!Scene.Blocks())
        for (const auto &[Name, At] : Hanging)
        {
            FDeepSight::FLamp Mark{Name};
            if (Project(At, Mark.At, Scale))
                Sight.Lamps.Add(Mark);
        }
    Sight.Lintel = {-1, -1};
    if (Near == Taproot::Nameless && FMath::Abs(Level - Near) < .04 && !Scene.Blocks())
    {
        Project(Taproot::Blank + Up * Floor(Near), Sight.Lintel, Scale);
        Sight.LintelWidth = 290 * Scale;
    }
    if (Scene.Blocks())
    {
        auto Named = [&](const FString &Over, const FString &Title, uint32 Color, double Ink) {
            Sight.Over = Over;
            Sight.Title = Title;
            Sight.Hue = Trials::Dye(Color);
            Sight.Ink = Ink;
        };
        const int Below = Scene.Below();
        const FLook &Next = LookOf(TierOf(Below));
        const FString Floor2 = FString::Printf(TEXT("LAYER %d"), Scene.Real + 1), Region = FString(Next.Name).ToUpper();
        Sight.Line = Scene.Line;
        if (Scene.Kind == EScene::Rank)
        {
            Named(FString::Printf(TEXT("GUILD RANK %d"), Rank), Deep->GetStringField(TEXT("guild")).ToUpper(), 0xffc04d, Pulse(T, 1., 1.7, 5.4, 6.2));
            Sight.Grand = true;
            Sight.LineInk = Pulse(T, 1.8, 2.5, 5.4, 6.2);
        }
        else if (Scene.Kind == EScene::Ride)
        {
            // It counts the floors that go by, each with the name of its region.
            const int Passed = FMath::Clamp(S.Chimney ? Counted(Scene.Layer, (T - .5) / (Scene.Length - .8)) : FMath::RoundToInt(-S.Hoist / Step), 1, Scene.Layer);
            const FLook &There = LookOf(TierOf(Passed));
            // Below the last core the halls stand for deeper layers. Everything above them has its own number.
            const int Truly2 = TierOf(Passed) == TierOf(Scene.Layer) ? FMath::Max(Passed, Passed + Scene.Real - Scene.Layer) : Passed;
            Named(FString(There.Name).ToUpper(), FString::Printf(TEXT("LAYER %d"), Truly2), There.Accent, Pulse(T, .7, 1.2, Scene.Length - .6, Scene.Length - .1));
        }
        else if (Scene.Kind == EScene::Raise)
        {
            static const TCHAR *Names[] = {TEXT("OUTPOST"), TEXT("SUPPLY CACHE"), TEXT("WATCHTOWER"), TEXT("BRIDGE")};
            Named(FString::Printf(TEXT("LAYER %d   ·   IT STANDS"), Scene.Real), Names[FMath::Clamp(Scene.Build, 0, 3)], Look.Lamp, Pulse(T, 2.7, 3.1, 4., 4.35));
            Sight.LineInk = Pulse(T, .3, .8, 3.9, 4.3);
        }
        else if (Scene.Kind == EScene::Gate)
        {
            // Its name waits until the last of them is through.
            const double Through2 = Scene.Length - 3.3;
            Named(TEXT("LAYER 30"), TEXT("THE GATEWAY OPENS"), 0xf384cb, Pulse(T, Through2 + .1, Through2 + .9, Scene.Length - .8, Scene.Length - .1));
            Sight.Grand = true;
            Sight.LineInk = Pulse(T, 6.4, 7.4, Through2 - .6, Through2);
        }
        else if (Holding)
        {
            Named(FString::Printf(TEXT("LAYER %d"), Scene.Real), Shutting ? TEXT("THE SEAL HOLDS") : TEXT("THE GATEWAY STAYS SHUT"), 0xd8644e, Pulse(T, Slam + .5, Slam + 1.1, 5.7, 6.4));
            Sight.LineInk = Pulse(T, Slam + 1., Slam + 1.6, 5.7, 6.4);
        }
        else if (Scene.Kind == EScene::Break)
        {
            const bool NewTier = TierOf(Below) != TierOf(Scene.Layer);
            Named(NewTier ? Floor2 : Region, NewTier ? Region : Floor2, Next.Accent, Pulse(T, 5.8, 6.4, 7.7, 8.3));
            Sight.LineInk = Pulse(T, Burst + .3, Burst + .8, 7.5, 8.2);
        }
        else if (const auto *Core = CoreAt(Scene.Layer))
        {
            constexpr double End = Beats::Top(true);
            Sight.LineInk = Last ? Pulse(T, End + .4, End + 1.2, End + 6.2, End + 7.2) : Pulse(T, Burst + .4, Burst + 1., 8.2, 9.);
            if (Last && T > Beats::Rise(true) && T < End - .2)
            {
                // Each core is named while the hoist passes it.
                for (const auto &One : Cores())
                {
                    const double Close = Ease(-FMath::Abs(S.Hoist - Floor(One.Layer)), -640, -250);
                    if (Close > Sight.Ink && One.Layer < Deepest)
                        Named(FString::Printf(TEXT("LAYER %d"), One.Layer), FString(One.Name).ToUpper(), One.Color, Close);
                }
            }
            else if (!Last && T > 9.4)
                Named(Floor2, Region, Next.Accent, Pulse(T, 11., 11.6, 12.9, 13.5));
            else
            {
                // Quest's own headline for the region, and what the core is worth.
                FString Wakes = FString(Core->Name).ToUpper(), Worth;
                for (const auto &Value : World->GetArrayField(TEXT("cores")))
                    if (const auto Well = Value->AsObject(); Well->GetIntegerField(TEXT("layer")) == Core->Layer)
                    {
                        Wakes = Well->GetStringField(TEXT("headline"));
                        Worth = FString::Printf(TEXT("+%d PRESTIGE A DAY"), Well->GetIntegerField(TEXT("income")));
                    }
                if (Last && T > End + 2.6)
                    Named(TEXT("THIRTY LAYERS   ·   ONE ROOT"), TEXT("ALL SIX CORES ARE AWAKE"), Core->Color, Pulse(T, End + 2.8, End + 3.5, End + 6.2, End + 7.2));
                else
                    Named(Worth, Wakes, Core->Color, Last ? Pulse(T, End + .2, End + .8, End + 2., End + 2.6) : Pulse(T, 4.4, 5.2, 8.4, 9.2));
                Sight.Grand = true;
            }
        }
    }
}

const FDeepSight *AMeadowHUD::DeepSight() const
{
    return AtDeep && DeepStage ? &DeepStage->Sight : nullptr;
}

bool AMeadowHUD::SkipDeepScene()
{
    if (!AtDeep || !DeepStage || !DeepStage->Scene.Blocks())
        return false;
    if (DeepStage->Scene.Great())
    {
        // Whoever taps through the cards on the road goes on tapping. It takes a
        // pause and a second press to miss what a company has worked for so long.
        const double Since = Clock - DeepStage->Nudged;
        if (Since < .7 || Since > 5)
        {
            DeepStage->Nudged = Clock;
            return true;
        }
    }
    DeepStage->Nudged = -100;
    // Finish the scene. Its last picture is where the camera was going.
    DeepStage->Scene = {};
    DeepStage->From = DeepStage->View;
    DeepStage->Moved = Clock;
    return true;
}

bool AMeadowHUD::RushDeep(const FString &Key)
{
    using namespace Descent;
    // Two keys can fall into one picture. The second must not close a report that nobody has seen.
    const View *Deep = nullptr;
    const View Panel = Run.Object(TEXT("panel"));
    if (Key != TEXT("Escape") && Panel && Panel->TryGetObjectField(TEXT("deep"), Deep))
        if (const auto &Missions = (*Deep)->GetObjectField(TEXT("world"))->GetArrayField(TEXT("missions"));
            Missions.Num() && (!DeepStage || DeepStage->Shown != Ticket(*Missions[0]->AsObject())))
            return true;
    if (!AtDeep || !DeepStage)
        return false;
    // The key was meant for what the report has just covered. Whoever was about to
    // decide something needs longer to see that it is not there any more.
    if (Key != TEXT("Escape") && Clock - DeepStage->ReadFrom < (DeepStage->Torn ? 1.6 : .7))
        return true;
    if (!DeepStage->Sight.Arriving)
        return false;
    DeepStage->Moved = -100;
    DeepStage->Sight.Arriving = false;
    return true;
}

bool AMeadowHUD::RecallDeepScene(bool Gateway)
{
    using namespace Descent;
    const View *Deep = nullptr;
    const View Panel = Run.Object(TEXT("panel"));
    if (!AtDeep || !DeepStage || DeepStage->Scene.Blocks() || !Panel || !Panel->TryGetObjectField(TEXT("deep"), Deep))
        return false;
    const View World = (*Deep)->GetObjectField(TEXT("world"));
    const auto &Rows = World->GetArrayField(TEXT("layers"));
    const int Cursor = (*Deep)->GetIntegerField(TEXT("selected"));
    if (!Rows.IsValidIndex(Cursor))
        return false;
    const View Row = Rows[Cursor]->AsObject();
    const int Layer = Row->GetIntegerField(TEXT("layer"));
    const FCore *Core = Taproot::CoreAt(Layer);
    if (Gateway ? Layer != Deepest || !World->GetBoolField(TEXT("gateway")) : !Row->GetBoolField(TEXT("cleared")))
        return false;
    FString Line = Gateway ? World->GetStringField(TEXT("beyond")) : FString::Printf(TEXT("The seal of layer %d, as the company remembers it."), Layer);
    if (!Gateway)
        for (const auto &Value : World->GetArrayField(TEXT("cores")))
            if (Value->AsObject()->GetIntegerField(TEXT("layer")) == Layer)
                Line = Value->AsObject()->GetStringField(TEXT("story"));
    // Whoever was there may be gone. The strongest of today stand in for them.
    TArray<View> People;
    for (const auto &Value : World->GetArrayField(TEXT("mercs")))
        People.Add(Value->AsObject());
    People.StableSort([](const View &L, const View &R) { return L->GetIntegerField(TEXT("power")) > R->GetIntegerField(TEXT("power")); });
    TArray<int> Crew;
    for (int I = 0; I < FMath::Min(5, People.Num()); ++I)
        Crew.Add(People[I]->GetIntegerField(TEXT("id")));
    auto &S = *DeepStage;
    const bool Last = Layer == Deepest;
    S.Scene = {Gateway ? EScene::Gate : Last ? EScene::Origin : Core ? EScene::Core : EScene::Break, Seat(Layer), -1, Crew, Clock, Gateway ? Crossing(Crew.Num()) : Last ? Finale : Core ? 13.6 : 8.4, Line, Layer};
    S.From = S.View;
    S.Nudged = -100;
    S.Waited = 0;
    // Whoever wants to see that again wants to sit at the fire afterwards.
    if (Last && !Gateway && DeepErrands)
        DeepErrands->Evening = true;
    return true;
}

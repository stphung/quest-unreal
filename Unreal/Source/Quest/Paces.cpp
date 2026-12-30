#include "Meadow.h"
#include "Camera/CameraActor.h"
#include "Components/PoseableMeshComponent.h"
#include "ProceduralMeshComponent.h"

// Every step that the hero takes on the road, through rooms and in scenes.
// Gait.h says how a person walks. This file tells it who walks and where, and
// hands the boots back to Footfalls. WALKING.md explains the numbers.
namespace
{
const FVector RigMark(0, -131, -3); // Where the rig stands. All poses are solved here.
constexpr int Held = -4;            // Not a cut: the boots are where a fight left them.

Gait::Spot From(const FVector &V) { return {V.X, V.Y, V.Z}; }
FVector To(const Gait::Spot &S) { return FVector(S.X, S.Y, S.Z); }

double Burden(const Meadow::Outfit &Gear)
{
    const auto &Coat = Gear.Armor, &Arms = Gear.Weapon, &Boots = Gear.Boots;
    double Load = 0;
    if (Coat.Is(TEXT("Plate Mail")) || Coat.Is(TEXT("Asprika")))
        Load += .45;
    else if (Coat.Is(TEXT("Chain Mail")) || Coat.Is(TEXT("Scale Mail")))
        Load += .3;
    if (Boots.Is(TEXT("Sabatons")) || Boots.Is(TEXT("Greaves")))
        Load += .15;
    if (Gear.Helmet.Is(TEXT("Helm")) || Gear.Helmet.Is(TEXT("Crown")))
        Load += .08;
    if (Arms.Is(TEXT("Greatsword")) || Arms.Is(TEXT("Mace")) || Arms.Is(TEXT("Axe")))
        Load += .3;
    else if (Arms.Is(TEXT("Spear")))
        Load += .15;
    return FMath::Min(Load, 1.);
}
} // namespace

// Measure the hero from the skeleton and the boots that are worn, so that any
// body that comes later walks at its own size.
void AMeadowHUD::Measure(const Meadow::Outfit &Gear)
{
    WalkBuild = Gait::Body();
    WalkBuild.Load = Burden(Gear);
    const auto Space = EBoneSpaces::WorldSpace;
    const auto Bone = [&](const TCHAR *Name) { return HeroRig->GetBoneLocationByName(Name, Space); };
    double Thigh = 0, Calf = 0;
    for (const FString &Side : {FString(TEXT("Lead")), FString(TEXT("Rear"))})
    {
        const FVector Hip = Bone(*(Side + TEXT("Thigh"))), Knee = Bone(*(Side + TEXT("Calf"))), Ankle = Bone(*(Side + TEXT("Foot")));
        Thigh += .5 * FVector::Distance(Hip, Knee);
        Calf += .5 * FVector::Distance(Knee, Ankle);
    }
    WalkBuild.Thigh = Thigh;
    WalkBuild.Calf = Calf;
    WalkBuild.Hip = .5 * FMath::Abs(Bone(TEXT("LeadThigh")).X - Bone(TEXT("RearThigh")).X);
    WalkBuild.Shoulder = .5 * FMath::Abs(Bone(TEXT("GuardArm")).X - Bone(TEXT("SwordArm")).X);
    WalkBuild.Stand = Bone(TEXT("LeadThigh")).Z - HeroRig->GetComponentLocation().Z;
    const FVector Ankle = Hero().Ankle(true);
    WalkBuild.Ankle = Ankle.Z;
    const double Size = Hero().Foot;
    WalkBuild.Heel = 12 * Size;
    WalkBuild.Toe = 33 * Size;
    WalkBuild.Half = 13 * Size;
    BootShape[0].Reset();
    BootShape[1].Reset();
    if (const auto *Sole = LeadBoot->GetProcMeshSection(0); Sole && Sole->ProcVertexBuffer.Num() > 50)
    {
        double Wide = 0, Fore = 0, Aft = 0;
        for (const auto &Vertex : Sole->ProcVertexBuffer)
            if (Vertex.Position.Z < 5.)
            {
                Wide = FMath::Max(Wide, FMath::Abs(Vertex.Position.X - Ankle.X));
                Fore = FMath::Max(Fore, Vertex.Position.Y - Ankle.Y);
                Aft = FMath::Max(Aft, Ankle.Y - Vertex.Position.Y);
            }
        if (Wide > 2. && Fore > 5. && Aft > 2.)
        {
            WalkBuild.Half = Wide;
            WalkBuild.Toe = Fore;
            WalkBuild.Heel = Aft;
        }
    }
    WalkBuild.Ball = .48 * WalkBuild.Toe;
    Walker.Forget();
    Bore.Reset();
}

// Where the hero has got to, and which way the whole rig faces.
void AMeadowHUD::Whereabouts(FVector &Travelled, FQuat &Facing) const
{
    if (Staged.IsSet())
    {
        Travelled = Staged->Feet - RigMark;
        Facing = FRotator(0, Staged->Heading - 90., 0).Quaternion();
    }
    else if (InAisle())
    {
        Travelled = AislePosition() - RigMark;
        Facing = FQuat::Identity;
    }
    else
    {
        // Open the silhouette toward the player while choosing an adventurer.
        // The transition back to the road is covered by the roster fade.
        Travelled = WalkPath.Offset(Travel);
        Facing = FRotator(0, AtRoster ? 26. : WalkPath.Angle(Travel), 0).Quaternion();
    }
}

bool AMeadowHUD::Pacing() const
{
    return !AtRoster && (Staged.IsSet() || InAisle() || (WalkPath.Strides > 0 && WalkPath.Progress(Travel) > 0 && Travel < 1));
}

// One moment of the walk, or of standing. The boots, hips and chest follow from
// the distance and from the leg that carries. Returns the cycles that were used.
double AMeadowHUD::PaceHero(double Cycles, double Walk, double Bear)
{
    const bool Acting = Staged.IsSet();
    const double Now = Acting ? FilmAt : Clock;
    const double Dt = FMath::Clamp(Now - PacedAt, 0., .1);
    PacedAt = Now;
    // A cut in a scene, or the fade halfway along a road, is another place.
    const int Cut = Acting ? FilmCut : InAisle() ? -3 : Travel >= WalkPath.Cut ? -2 : -1;
    const bool Paced = Pacing();
    if (Paced && Cut != PacedCut && (Acting || PacedCut != Held))
    {
        Walker.Forget();
        Bore.Reset();
    }
    if (Paced)
        PacedCut = Cut;
    // The chest and the hands hear of it later than the hips.
    Bore.Note(Now, Bear);
    const double Ribs = Gait::After(Bore, Now, Gait::Part::Chest), Hands = Gait::After(Bore, Now, Gait::Part::Hands);
    const double HeadTurn = .4 * (Gait::After(Bore, Now, Gait::Part::Head) - Ribs) * (1. - Walk);
    const bool Close = Acting && Appearance && Appearance->Body == Meadow::Figure::Aspen;
    const double Drawn = Acting ? 1. - (Close ? .71 : .62) * Staged->Gather : 1.;
    // When the feet come level, leave the off leg a little farther out.
    // Feed those marks to the walker before planting either boot so the
    // weight can change sides without sliding a sole.
    const double Open = Close ? Staged->Gather : 0.;
    const Gait::Spot Rest[2] = {{Hero().RearAnkle.X - 6.1 * Open, -3 - 31 * Drawn, 0},
                                {Hero().LeadAnkle.X + 1.3 * Open, -3 + 31 * Drawn, 0}};
    for (int S = 0; S < 2; ++S)
        AnkleHome[S] = {Rest[S].X, Rest[S].Y};
    const auto Drag = Gait::Stood(WalkBuild, Hands, Hands, Rest), Stood = Gait::Stood(WalkBuild, Bear, Ribs, Rest);
    HandsLate = FVector(Drag.Sway - Stood.Sway, Drag.Ahead - Stood.Ahead, 0) * (1. - Walk);
    if (!Paced)
    {
        Paces = Walker.Rest(Dt);
        Paces.Bear = Bear;
        Paces.Look += HeadTurn;
        Paces.Body.Sway += Stood.Sway;
        Paces.Body.HipRoll += Stood.HipRoll;
        Paces.Body.HipYaw += Stood.HipYaw;
        Paces.Body.ChestRoll += Stood.ChestRoll;
        Paces.Body.ChestYaw += Stood.ChestYaw;
        Paces.Ahead += Stood.Ahead;
        Paces.Rise += Stood.Rise;
        return Cycles;
    }
    Cycles += Walker.Swapped(Cycles, Walk, Acting ? Bear : 0., Rest, WalkBuild.Leg());
    FVector Travelled;
    FQuat Facing;
    Whereabouts(Travelled, Facing);
    Gait::Moment M;
    M.Dt = Dt;
    M.Cycles = Cycles;
    M.Walk = Walk;
    M.Now = {From(RigMark + Travelled), Facing.Rotator().Yaw};
    M.Rest[0] = Rest[0];
    M.Rest[1] = Rest[1];
    M.Bear = Bear;
    M.Ribs = Ribs;
    if (Acting)
    {
        M.Stride = Cinema::Actor::StepLength;
        if (Staged->Ground)
            M.Ground = [Floor = Staged->Ground](double X, double Y, double Z) {
                return Cinema::District.Z + Floor(FVector(X, Y, Z) - Cinema::District);
            };
    }
    else
    {
        M.Stride = WalkPath.Far / FMath::Max(1.f, WalkPath.Strides);
        if (!InAisle())
        {
            M.End = WalkPath.Strides;
            M.Route = [this](double At) {
                double Yaw;
                const FVector Along = WalkPath.Where(At, Travel >= WalkPath.Cut, Yaw);
                return Gait::Place{From(RigMark + Along), Yaw};
            };
        }
    }
    if (Acting && Staged->Aloft >= 1.)
    {
        // In the air the boots belong to the body, and come down below it.
        const Gait::Spot Under[2] = {M.Now.At + Gait::Turned({Rest[0].X, Rest[0].Y, 0}, M.Now.Yaw), M.Now.At + Gait::Turned({Rest[1].X, Rest[1].Y, 0}, M.Now.Yaw)};
        const double Ahead[2] = {M.Now.Yaw, M.Now.Yaw};
        Walker.Hold(M.Now, Under, Ahead);
        M.Walk = 0;
    }
    Paces = Walker.Step(WalkBuild, M);
    Paces.Look += HeadTurn;
    return Cycles;
}

// Between walks the feet belong to the fight. Remember where it left them.
void AMeadowHUD::StandStill(const FVector Ankles[2], const double Yaws[2])
{
    FVector Travelled;
    FQuat Facing;
    Whereabouts(Travelled, Facing);
    Gait::Spot At[2];
    double Yaw[2];
    for (int S = 0; S < 2; ++S)
    {
        At[S] = From(RigMark + Travelled + Facing.RotateVector(Ankles[S] - RigMark));
        At[S].Z = RigMark.Z;
        Yaw[S] = Facing.Rotator().Yaw + Yaws[S];
    }
    PacedCut = Held;
    Walker.Hold({From(RigMark + Travelled), Facing.Rotator().Yaw}, At, Yaw);
}

// The boot that Gait.h has placed, in the space where the rig is posed.
void AMeadowHUD::PlantedBoot(bool Lead, FVector &Ankle, FQuat &Turn) const
{
    FVector Travelled;
    FQuat Facing;
    Whereabouts(Travelled, Facing);
    const auto &Boot = Paces.Feet[Lead ? 1 : 0];
    Ankle = RigMark + Facing.UnrotateVector(To(Boot.At) - RigMark - Travelled);
    Turn = Facing.Inverse() * FRotator(0, Boot.Yaw, 0).Quaternion() * FRotator(0, 0, -Boot.Pitch).Quaternion();
    if (Staged.IsSet() && Staged->Aloft > 0. && Staged->Aloft < 1.)
    {
        const FVector Below = RigMark + FVector(AnkleHome[Lead ? 1 : 0], WalkBuild.Ankle);
        Ankle = FMath::Lerp(Ankle, Below, Staged->Aloft);
        Turn = FQuat::Slerp(Turn, FQuat::Identity, Staged->Aloft);
    }
}

// The toes stay on the ground while the heel rises. Bend the boot at the ball.
void AMeadowHUD::BendBoot(bool Lead, double Bend)
{
    auto *Boot = Lead ? LeadBoot.Get() : RearBoot.Get();
    auto *Section = Boot->GetProcMeshSection(0);
    if (!Section || !Section->ProcVertexBuffer.Num())
        return;
    auto &Sewn = BootShape[Lead ? 1 : 0];
    if (Sewn.At.Num() != Section->ProcVertexBuffer.Num())
    {
        if (Bend < .5)
            return;
        Sewn.At.Reset(Section->ProcVertexBuffer.Num());
        Sewn.Out.Reset(Section->ProcVertexBuffer.Num());
        for (const auto &Vertex : Section->ProcVertexBuffer)
        {
            Sewn.At.Add(Vertex.Position);
            Sewn.Out.Add(Vertex.Normal);
        }
        Sewn.Bend = 0;
    }
    if (FMath::Abs(Bend - Sewn.Bend) < .4 && (Bend > .4 || Sewn.Bend == 0))
        return;
    Sewn.Bend = Bend < .4 ? 0 : Bend;
    const double Ball = Hero().Ankle(Lead).Y + WalkBuild.Ball, Soft = .16 * WalkBuild.Toe;
    TArray<FVector> At = Sewn.At, Out = Sewn.Out;
    if (Sewn.Bend > 0)
        for (int I = 0; I < At.Num(); ++I)
        {
            // The sole creases at the ball. Leather above it folds over more length.
            const double Past = At[I].Y - Ball + Soft;
            if (Past <= 0)
                continue;
            const double Angle = FMath::DegreesToRadians(Sewn.Bend * FMath::Min(1., Past / (2 * Soft)));
            const double C = cos(Angle), S = sin(Angle), Y = At[I].Y - Ball, Z = At[I].Z;
            At[I].Y = Ball + Y * C - Z * S;
            At[I].Z = Y * S + Z * C;
            Out[I] = FVector(Out[I].X, Out[I].Y * C - Out[I].Z * S, Out[I].Y * S + Out[I].Z * C);
        }
    Boot->UpdateMeshSection(0, At, Out, {}, {}, {}, {}, TArray<FColor>(), {});
}

// Where a hanging hand is, from the bend of its shoulder and elbow. Clear holds
// it off whatever hangs at the hip.
FVector AMeadowHUD::Hanging(bool Lead, const Gait::Limb &Bent, const FQuat &Chest, double &Slant, double Clear) const
{
    const auto Space = EBoneSpaces::WorldSpace;
    const FVector Pivot = HeroRig->GetBoneLocationByName(Lead ? TEXT("GuardArm") : TEXT("SwordArm"), Space);
    const FVector Elbow = HeroRig->GetBoneLocationByName(Lead ? TEXT("GuardForearm") : TEXT("Forearm"), Space);
    const FVector Palm = HeroRig->GetBoneLocationByName(Lead ? TEXT("GuardGrip") : TEXT("Grip"), Space);
    const double Side = Lead ? 1 : -1, Out = FMath::DegreesToRadians(Bent.Out + Clear), In = FMath::DegreesToRadians(.7 * Bent.Out + Clear);
    const double A = FMath::DegreesToRadians(Bent.Swing), B = FMath::DegreesToRadians(Bent.Swing + Bent.Elbow);
    Slant = Bent.Swing + Bent.Elbow;
    // The arm hangs from the shoulders, and swings ahead as they face.
    const FQuat Ahead = FRotator(0, .6 * Chest.Rotator().Yaw, 0).Quaternion();
    const FVector Upper(Side * sin(Out), sin(A) * cos(Out), -cos(A) * cos(Out));
    const FVector Lower(Side * sin(In), sin(B) * cos(In), -cos(B) * cos(In));
    return Pivot + Ahead.RotateVector(Upper * FVector::Distance(Pivot, Elbow) + Lower * (FVector::Distance(Elbow, Palm) - .5));
}

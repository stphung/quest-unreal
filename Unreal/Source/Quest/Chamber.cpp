#include "Chamber.h"
#include "Meadow.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"

namespace Sanctuary
{
namespace
{
const V Shrine(0, 36800, 156);
const V FloorOrigin = Shrine + V(-16, -261, 0);
// The heading stays on the flagstone during a step, clear of the helmet and
// cloak. Its broad point follows the warden's turn independently of his lean.
void Heading(Mesh &M)
{
    const V Normal(0, 0, 1);
    for (int Layer : {0, 1})
    {
        const Meadow::Finish Ink = Layer ? Meadow::Finish(0xffedab, .8, 0, 1.35)
                                         : Meadow::Finish(0x321b13);
        const double Z = Layer ? 6.8 : 6.;
        const double Width = Layer ? 2. : 4.4;
        auto At = [Z](double A, double R) { return V(cos(A) * R, sin(A) * R, Z); };
        for (int S : {-1, 1})
            for (int I = 0; I < 20; ++I)
            {
                const double A = S * (.42 + I * .119);
                const double B = A + S * .119;
                M.Quad(At(A, 40 - Width), At(B, 40 - Width), At(B, 40 + Width),
                       At(A, 40 + Width), Ink, Normal);
            }
        const double Tip = Layer ? 47. : 50.;
        const double Wing = Layer ? 12. : 16.;
        const double Base = Layer ? 32. : 29.;
        M.Quad({Tip, 0, Z}, {Base, Wing, Z}, {Base + 3, 0, Z}, {Base, -Wing, Z}, Ink, Normal);
    }
}
P ReadTile(const List &Coordinates)
{
    return {Coordinates[0]->AsNumber(), Coordinates[1]->AsNumber()};
}
bool Contains(const List &Items, P Target)
{
    for (const auto &Item : Items)
        if (ReadTile(Item->AsArray()) == Target)
            return true;
    return false;
}
} // namespace
void Slide::Aim(P Goal, double Clock, bool Reset)
{
    if (Reset || !Set)
    {
        Start = End = Goal;
        Since = Clock - 1.;
        Set = true;
    }
    else if (End != Goal)
    {
        Start = Position(Clock);
        End = Goal;
        Since = Clock;
    }
}
bool Chamber::IsWall(int Row, int Col) const
{
    return Row >= 0 && Row < Height && Col >= 0 && Col < Width && Floor[Row * Width + Col];
}
V Chamber::Position(P Place) const
{
    return FloorOrigin +
           V(((Height - 1) * .5 - Place.X) * 100., (Place.Y - (Width - 1) * .5) * 100., 0.) * Scale;
}
void Chamber::Reset(const FJsonObject &View)
{
    *this = Chamber{};
    Open = true;
    auto &Grid = View.GetArrayField(TEXT("walls"));
    Height = Grid.Num();
    Width = Grid[0]->AsArray().Num();
    for (const auto &Row : Grid)
        for (const auto &Cell : Row->AsArray())
            Floor.Add(Cell->AsBool());
    Scale = FMath::Min(1.5, FMath::Min(850. / (Width * 100. + 61.), 563. / (Height * 89. + 83.)));
    Freight.SetNum(View.GetArrayField(TEXT("boxes")).Num());
    Trims.Init(-1, Freight.Num());
}
} // namespace Sanctuary
void AMeadowHUD::VaultScene()
{
    using namespace Sanctuary;
    const auto Panel = Run.Object(TEXT("panel"));
    const Trials::View *State = nullptr;
    const bool Active = Panel && Panel->TryGetObjectField(TEXT("board"), State) &&
                        (*State)->GetStringField(TEXT("kind")) == TEXT("VaultWarden");
    if (!Active)
    {
        if (ShrineMotion.Open)
        {
            if (!InFlight)
                PlayerOwner->SetViewTarget(RoadCamera);
            for (auto &Part : ShrineParts)
                Part->SetVisibility(false);
            for (auto &Lamp : ShrineLights)
                Lamp->SetVisibility(false);
        }
        ShrineMotion.Open = false;
        return;
    }
    const auto &Field = **State;
    const auto &Goals = Field.GetArrayField(TEXT("goals"));
    const auto &Freight = Field.GetArrayField(TEXT("boxes"));
    const auto &Stuck = Field.GetArrayField(TEXT("stuck"));
    auto &Rig = ShrineMotion;
    const int Attempts = Field.GetIntegerField(TEXT("attempts"));
    const int Steps = Field.GetIntegerField(TEXT("moves"));
    if (!ShrineCamera)
    {
        const FRotator Pitch(-63, 0, 0);
        ShrineCamera = GetWorld()->SpawnActor<ACameraActor>(Shrine - Pitch.Vector() * 1150., Pitch);
        auto *Lens = ShrineCamera->GetCameraComponent();
        Lens->SetProjectionMode(ECameraProjectionMode::Orthographic);
        Lens->bConstrainAspectRatio = true;
        Lens->SetAspectRatio(16.f / 9);
        Lens->SetOrthoWidth(1600.f);
        Lens->SetAutoCalculateOrthoPlanes(false);
        Lens->SetOrthoNearClipPlane(8);
        Lens->SetOrthoFarClipPlane(2450);
        Lens->PostProcessSettings = RoadCamera->GetCameraComponent()->PostProcessSettings;
        Lens->PostProcessSettings.DepthOfFieldFocalDistance = 0;
        Lens->PostProcessSettings.BloomIntensity = .27;
        for (int Side : {-1, 1})
        {
            auto *Lamp = NewObject<UPointLightComponent>(Stage);
            Lamp->SetMobility(EComponentMobility::Movable);
            Lamp->SetCastShadows(false);
            Lamp->SetLightColor(Side < 0 ? FLinearColor(1, .53, .26) : FLinearColor(.24, .67, 1));
            Lamp->SetSourceRadius(42);
            Lamp->SetAttenuationRadius(624);
            Lamp->SetIntensity(Side < 0 ? 12600 : 8660);
            Lamp->SetWorldLocation(FloorOrigin + V(Side * 123., Side * 293., 241));
            Lamp->RegisterComponent();
            ShrineLights.Add(Lamp);
        }
    }
    // Reuse the dungeon, warden and heading plus one part per seal and crate.
    constexpr int HeadingIndex = 6, GoalFirst = HeadingIndex + 1;
    const int BoxFirst = GoalFirst + Goals.Num();
    if (!Rig.Open || !Rig.Width || Rig.Freight.Num() != Freight.Num())
    {
        Rig.Reset(Field);
        const int Total = BoxFirst + Freight.Num();
        while (ShrineParts.Num() < Total)
            ShrineParts.Add(MakePart());
        for (int I = 0; I < ShrineParts.Num(); ++I)
        {
            auto *Part = ShrineParts[I].Get();
            Part->SetVisibility(I < Total);
            if (I >= Total)
                continue;
            const bool Figure = I > 0 && I < HeadingIndex;
            Part->SetLightingChannels(true, Figure, false);
            Part->SetCastShadow(I < HeadingIndex || I >= BoxFirst);
            if (I >= BoxFirst)
                continue;
            Mesh Geometry(Figure);
            switch (I)
            {
            case 0:
                Rig.Masonry(Geometry);
                break;
            case 1:
                Warden(Geometry);
                break;
            case 2:
            case 3:
                Gauntlet(Geometry, I == 2 ? -1 : 1);
                break;
            case 4:
            case 5:
                Boot(Geometry);
                break;
            case HeadingIndex:
                Heading(Geometry);
                break;
            default:
                Seal(Geometry);
                break;
            }
            Geometry.Apply(Part, Surface);
            const V Seat =
                I < GoalFirst ? FloorOrigin : Rig.Position(ReadTile(Goals[I - GoalFirst]->AsArray()));
            Part->SetWorldTransform(FTransform(FQuat::Identity, Seat, V(Rig.Scale)));
        }
        for (auto &Lamp : ShrineLights)
            Lamp->SetVisibility(true);
        PlayerOwner->SetViewTarget(ShrineCamera);
    }
    const bool Reset = Attempts != Rig.Attempts || Steps < Rig.Steps;
    const P Hero = ReadTile(Field.GetArrayField(TEXT("hero")));
    if (Reset)
        Rig.Prior = Rig.Bearing = 180.;
    else if (Rig.Walker.End != Hero)
    {
        const P Delta = Hero - Rig.Walker.End;
        Rig.Prior = Rig.Bearing;
        Rig.Bearing = FMath::RadiansToDegrees(atan2(Delta.Y, -Delta.X));
    }
    Rig.Steps = Steps;
    Rig.Attempts = Attempts;
    Rig.Walker.Aim(Hero, Clock, Reset);
    const double Stride = Rig.Walker.Elapsed(Clock);
    bool Pushing = false;
    for (int I = 0; I < Freight.Num(); ++I)
    {
        const P Tile = ReadTile(Freight[I]->AsArray());
        auto &Track = Rig.Freight[I];
        Track.Aim(Tile, Clock, Reset);
        if (Track.Elapsed(Clock) < 1)
            Pushing = true;
        auto *Part = ShrineParts[I + BoxFirst].Get();
        // The trim changes at contact instead of flashing on the outgoing cell.
        const P At = Track.Elapsed(Clock) < .69 ? Track.Start : Tile;
        const int Trim = Contains(Goals, At) ? 1 : Contains(Stuck, At) ? 2 : 0;
        if (Trim != Rig.Trims[I])
        {
            Mesh Box;
            Crate(Box, Trim);
            Box.Apply(Part, Surface);
            Rig.Trims[I] = Trim;
        }
        // A short weighty settle accents contact only on a newly filled seal.
        const double Bob = sin(Track.Elapsed(Clock) * UE_DOUBLE_PI);
        const double SettlePhase = FMath::Clamp((Clock - Track.Since - .08) / .24, 0., 1.);
        const double Settle = Trim == 1 && At == Tile && Track.Start != Tile
                                  ? sin(UE_DOUBLE_PI * SettlePhase)
                                  : 0.;
        const V Size(1 + .04 * Settle, 1 + .04 * Settle, 1 - .085 * Settle);
        Part->SetWorldTransform(
            FTransform(FRotator(1.6 * Bob, 0., 0.),
                       Rig.Position(Track.Position(Clock)) + V(0, 0, 2.5 * Bob * Rig.Scale), Size * Rig.Scale));
    }
    const double Bearing =
        Rig.Prior + FMath::FindDeltaAngleDegrees(Rig.Prior, Rig.Bearing) * Trials::Smooth(Stride * 2.);
    const double Lift = sin(Stride * UE_DOUBLE_PI), Reach = Pushing ? Lift : 0.;
    const V Floor = Rig.Position(Rig.Walker.Position(Clock));
    const FQuat Root = FRotator(0, Bearing, 0).Quaternion();
    ShrineParts[HeadingIndex]->SetWorldTransform(FTransform(Root, Floor, V(Rig.Scale)));
    const double FigureScale = Rig.Scale * 1.08;
    auto Place = [&](int Index, V Offset, FRotator Turn) {
        ShrineParts[Index]->SetWorldTransform(FTransform(
            Root * Turn.Quaternion(), Floor + Root.RotateVector(Offset) * FigureScale, V(FigureScale)));
    };
    Place(1, {5 * Reach, 0, 4 * Lift + 1.1 * sin(Clock * 4)},
          FRotator(-12 * Reach, 0, 3 * Lift * (Steps % 2 ? 1 : -1)));
    for (int I = 0; I < 2; ++I)
    {
        const int S = I ? 1 : -1;
        const double Swing = (Steps % 2 ? S : -S) * Lift;
        Place(4 + I, {Swing * 13, 9. * S, FMath::Max(0., Swing) * 6.}, FRotator(7 * Swing, 0, 0));
        Place(2 + I, {5 + 12 * Reach - Swing * 4, 20. * S, 34. + 4 * Lift},
              FRotator(Pushing ? 18 * Lift : -24 - 26 * Swing, 0, 0));
    }
}

void Trials::Board::Vault()
{
    const int Attempts = N(TEXT("attempts")), Max = N(TEXT("maxAttempts"));
    const bool Jam = L(TEXT("stuck")).Num() > 0;
    Accent = Sea;
    Header(TEXT("The sealed hall"));
    Frame(91, 163, 895, 586);
    Text(TEXT("MOVES"), 1011, 39, 15, Mute, true, true, 147, 117);
    Text(FString::FromInt(N(TEXT("moves"))), 1011, 80, 31, Sun, true);
    Side(TEXT("Push a crate onto each glowing seal."),
         TEXT("Walk into a crate to push it one space. You cannot pull crates or push two at once."));
    Mark(1074, 454, 413, TEXT("Seals filled"),
         FString::Printf(TEXT("%.0f / %.0f"), N(TEXT("score")), N(TEXT("target"))), Sea);
    const double Filled = N(TEXT("score")) / N(TEXT("target"));
    Gauge(1074, 491, 410, 12, Filled, Sea);
    const double Arrival = (Now - History.Pulse - .08) / .46;
    if (Filled > 0 && Arrival > 0 && Arrival < 1)
    {
        const P Tip(1074 + 410 * Filled, 497);
        Light(Tip, 37, 30, A(Sea, .7 * (1 - Arrival)));
        Star(Tip, 19 * sin(UE_DOUBLE_PI * sqrt(Arrival)), Ivory);
    }
    Mark(1074, 553, 413, TEXT("Restarts"), FString::Printf(TEXT("%d / %d"), Attempts, Max),
         Attempts ? Sun : Ruby);
    for (int I = 0; I < Max; ++I)
    {
        const P Spot(1088. + I * 34, 596);
        Gem(Spot, 13, 17, Brass);
        Gem(Spot, 10, 14, Night);
        if (I < Attempts)
            Gem(Spot, 8, 11, Sun);
    }
    Rule(1074, 640, 410);
    if (!Attempts)
        Wrap(TEXT("No restarts left. Restarting now ends this attempt in defeat."), 1074, 689, 21, Ruby, 409,
             28);
    else if (Jam)
        Wrap(TEXT("A red crate is stuck. Use a restart to try a different route."), 1074, 689, 21, Ruby, 409,
             28);
    else
        Wrap(TEXT("A check marks a filled seal. A red crate with an exclamation mark is stuck."), 1074,
             689, 21, Mute, 409, 28);
    // The camera looks straight across the hall, one unit to a unit of the
    // canvas. A click walks one space towards the pointer.
    Sanctuary::Chamber Hall;
    Hall.Reset(D);
    const auto &Hero = L(TEXT("hero"));
    const double Steep = sin(FMath::DegreesToRadians(63.));
    const FVector Spot = Hall.Position({Hero[0]->AsNumber(), Hero[1]->AsNumber()}) - Sanctuary::Shrine;
    Field(91, 163, 895, 586, QuestControls::FTarget::EKind::Steer, {800. + Spot.Y, 450. - Spot.X * Steep});
    Keys({{TEXT("Arrows"), TEXT("Walk / push")},
          {TEXT("R"), Attempts ? TEXT("Restart") : TEXT("End attempt")}});
}

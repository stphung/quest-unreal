#include "Meadow.h"
#include "GameplayAudio.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Waypoints.h"
#include "QuestShore.h"
#include "Preferences.h"
#include "Components/SkyLightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
FLinearColor Lanterns(FIntVector Place)
{
    if (Place.Z == 2)
        return {9200, 2852, 598};
    if (Place.Z == 0 && Place.X == 8)
        return {1120, 6000, 7300};
    if (Place.Z == 0 && Place.X == 24)
        return {4800, 2600, 7600};
    float Gain = Place.Z == 1 ? 4100 : (Place.X == 1 && Place.Y == 3) ? 6700 : 0;
    return FLinearColor(.12, .63, 1) * Gain;
}

// is_traveling names the next edge, which may have changed since
// entering the room. Only already-visited cells stay marked Cleared.
bool Revisited(const Trials::View &Maze, FIntPoint Here)
{
    for (const auto &Cell : Maze->GetArrayField(TEXT("rooms")))
    {
        const auto &Row = Cell->AsArray();
        if (Row.Num() >= 3 && Row[0]->AsNumber() == Here.X && Row[1]->AsNumber() == Here.Y)
            return Row[2]->AsString() == TEXT("Cleared");
    }
    return false;
}
} // namespace

const TCHAR *AMeadowHUD::BossCard() const
{
    if (LeftBoss && !OnLocation)
        return Retreat ? TEXT("RETREAT") : TEXT("BOSS DEFEATED");
    return TEXT("BOSS ENCOUNTER");
}

void AMeadowHUD::SetLocation(bool Roster, const Trials::View &Fish, const Trials::View &Maze)
{
    const bool Fishing = Fish.IsValid(), Dungeon = Maze.IsValid();
    // Return to the opening meadow, even if Quest still holds a dungeon or pond.
    const FIntVector Scene = Roster ? FIntVector(1, 1, 0)
                                    : FIntVector(Run.Number(TEXT("zoneId")), Run.Number(TEXT("subId")),
                                                 Fishing ? 1 : Dungeon ? 2 : 0);
    const FIntPoint Room = Expedition::Position(Maze);
    const FString FishingSpot = Fishing ? Fish->GetStringField(TEXT("spot")) : FString();
    const bool Live = (!Reviewing || AnimatedReview) && !Studying && LastScene.X > 0 && !Roster && !AtRoster;
    // Use the same snapshot as the impact and the outgoing creature.
    // Death and enrage leave the encounter number alone, even when
    // the safe place is the same first subzone the hero is standing in.
    const bool Boss = Run.Flag(TEXT("boss"));
    const bool LeavingBoss = Live && OnLocation && FacingBoss && !Boss;
    int32 Encounter = LastEncounter;
    Run.Frame->TryGetNumberField(TEXT("encounter"), Encounter);
    const bool Lost = LeavingBoss && Encounter == LastEncounter && !Fishing && !Dungeon;
    if (LeavingBoss && Encounter != LastEncounter && LastScene.Z == 0)
        QuestAudio::Cue(GetWorld(), TEXT("Victory"));
    FacingBoss = Boss && !Roster;
    const bool Switching = AtRoster != Roster;
    // PassagePose can hold the old road for several frames after the lobby
    // arrives. Stop the departing hero once, at the visible cut.
    if (Switching && Roster)
        if (auto *Audio = GetWorld()->GetSubsystem<UQuestGameplayAudio>())
            Audio->Silence();
    const bool Different = Switching || Lost || Scene != LastScene || (Fishing && FishingSpot != Destination) ||
                           (Dungeon && Maze->GetStringField(TEXT("name")) != Destination);
    const bool NextRoom = !Different && Dungeon && Room != LastRoom;
    AtRoster = Roster;
    if (Switching)
        PlaceCard.Reset();
    const bool Returning = NextRoom && Revisited(Maze, Room);
    const bool InStride = Live && Clock < TravelStart + TravelDuration;
    // Only the first previously unseen room is a destination. The map
    // stops saying "moving" on the last cleared cell because the NEXT
    // edge uses a different interval. Keep walking through that cell.
    const bool Continue = NextRoom && (InAisle() || (Returning && WalkPath.Backtrack && InStride && !OnLocation));
    // A quick return from a dead end can arrive while the previous
    // stride is still landing. Finish it instead of resetting the pelvis
    // to its standing mark or swapping the room behind the traveller.
    WaitingRoom = NextRoom && InStride && !Continue && !InAisle();
    if (WaitingRoom)
    {
        TravelPose();
        return;
    }
    if (Different || NextRoom)
    {
        // Choose a route once. Its variations never consult the gameplay RNG.
        FRandomStream Pace(++Visit * 157 + Scene.X * 991 + Scene.Y * 337 + LastScene.X * 7 + LastScene.Z);
        // An award is visible for one tick. Its blow may be in flight for
        // longer than that. The persistent completion count survives both
        // the impact delay and a save/reload on the threshold.
        double Completed = 0;
        if (const auto Journal = Run.Object(TEXT("journal")))
            Journal->TryGetNumberField(TEXT("dungeons"), Completed);
        const bool Retreating = Lost || (Different && LastScene.Z == 2 && Completed <= DungeonsOnEntry);
        if (Live && Different)
        {
            if (Retreating)
                QuestAudio::Cue(GetWorld(), TEXT("Retreat"));
            else if (LastScene.Z == 2)
                QuestAudio::Cue(GetWorld(), TEXT("Victory"));
        }
        if (Different && Dungeon)
            DungeonsOnEntry = Completed;
        // Follow the bonus the current Rust session actually uses. Older
        // review tapes exposed the boot model but not the cached modifier.
        bool Swift = false;
        if (Maze && !Maze->TryGetBoolField(TEXT("swift"), Swift))
            Swift = Appearance && Appearance->Boots.Is(TEXT("Sleipnir"));
        const bool Reroute = Live && !OnLocation && Different && !InAisle();
        if (!Reroute)
        {
            FromScene = Live ? LastScene : Scene;
            Departed = Destination;
            DepartedLabel = RegionLabel;
        }
        LastScene = Scene;
        LastRoom = Room;
        if (Roster)
        {
            RegionLabel.Reset();
            Destination.Reset();
        }
        else if (Different)
        {
            RegionLabel =
                FString::Printf(TEXT("ZONE  %02d     /     %s     /     %d OF %d"), Scene.X,
                                *Run.Text(TEXT("zone")).ToUpper(), Scene.Y, Run.Number(TEXT("subCount")));
            Destination = Fishing   ? FishingSpot
                          : Dungeon ? Maze->GetStringField(TEXT("name"))
                                    : Run.Text(TEXT("place"));
            if (Fishing)
            {
                if (!Fish->TryGetBoolField(TEXT("swift"), SwiftAngler))
                    SwiftAngler = Appearance && Appearance->Boots.Is(TEXT("Sleipnir"));
            }
            RoomStart = -10;
        }
        else
            RoomStart = Clock;
        if (Reroute)
            WalkPath.Room = WalkPath.Backtrack = false;
        if (Continue)
            WalkPath.Backtrack = Returning;
        if (!Continue && !Reroute)
        {
            if (InAisle())
            {
                AisleStart = -1;
                AisleView(false);
            }
            WalkPath = {};
            TravelDuration = 1;
            const bool NewLand = Live && EntersNewLand(Scene);
            if (Live)
            {
                // Strides run through the edit. A direction is the yaw from
                // the combat line. Minus ninety looks into the distance.
                const float Bend = Pace.FRandRange(-7.f, 4.f);
                if (NextRoom)
                {
                    WalkPath = {0, 1, .5, -47.f + Bend, 29.f - Bend, 2, true, Returning};
                    TravelDuration = Swift ? 1.1f : 1.43f;
                }
                else if (FromScene.Z == 1)
                {
                    // Lower the line onto its rest, pivot in two steps, then
                    // walk down the pier. Reach the lane from the near bank.
                    WalkPath = {.596f, 1, .808f, 180, 31.f + Bend, SwiftAngler ? 2.f : 3.f, false, false, .145f};
                    TravelDuration = Meadow::Angling::ReturnSeconds / (SwiftAngler ? Meadow::Angling::SwiftTempo : 1.f);
                }
                else if (Fishing)
                {
                    // Keep the walk's cadence. Plant, crouch and set down
                    // the bucket before taking the pole off its supports.
                    WalkPath = {0, .54f, .267f, -8.f + Bend, 0, SwiftAngler ? 2.f : 3.f};
                    TravelDuration = Meadow::Angling::ApproachSeconds / (SwiftAngler ? Meadow::Angling::SwiftTempo : 1.f);
                }
                else if (Retreating || FromScene.Z == 2)
                {
                    // A survivor blocks the right side. Escape to the left.
                    // On a clear, turn upstage towards the raised portcullis.
                    WalkPath = Retreating ? Rowan::Crossing{.23f, 1, .63f, -180, 4.f + Bend, 2}
                                          : Rowan::Crossing{0, 1, .549f, -51.f + Bend, 7.f + Bend, 3};
                    TravelDuration = Retreating ? 2.18f : 2.47f;
                }
                else if (Dungeon)
                {
                    WalkPath = {0, 1, .49f, -14.f + Bend, 26.f - Bend, Swift ? 1.f : 2.f};
                    TravelDuration = Swift ? .89f : 1.55f;
                }
                else if (NewLand)
                {
                    // In past the lens and away from it, with the whole land
                    // ahead. Be there before the first blow can fall.
                    const double Free = GateGuard.Rested + Run.Frame->GetNumberField(TEXT("swingSeconds")) - .3;
                    WalkPath = {0, 1, .23f, Bend, -71.f - Bend, 4};
                    TravelDuration = float(FMath::Clamp(Free, 2.5, 3.1));
                }
                else
                {
                    WalkPath = {0, 1, .50f, Bend, float(Pace.FRandRange(-6.f, 8.f)), 3};
                    TravelDuration = 2.37f;
                }
                if (!NewLand)
                    TravelDuration *= Pace.FRandRange(.977f, LongestRoute);
                WalkPath.Far = 124 * WalkPath.Strides;
                WalkPath.Fit(TravelDuration, WalkBuild.Leg());
            }
            const float Recover = Retreating ? .64f : Recovery;
            TravelStart =
                !Live ? Clock - 10 : Clock + FMath::Max(0.f, Recover - FMath::Min(HitTime, HurtTime));
            if (Live && FromScene.Z == 1 && !Landings.IsEmpty())
            {
                // Even the shortest procedural route needs a settled frame
                // after the splash before the bucket leaves the boards.
                using namespace Meadow::Angling;
                const double Dry = Clock + (FinishTime - CatchAge()) / LandingRate + .05;
                TravelStart = FMath::Max(TravelStart, Dry - float(LiftPail) * TravelDuration);
            }
            KeptPail = InterruptedPier && !Fishing && KeepHandle && Live && FromScene.Z == 1;
            if (InterruptedPier && !Fishing)
            {
                if (KeptPail)
                    TravelStart -= Meadow::Angling::LiftPail * TravelDuration;
                InterruptedPier.Reset();
            }
            OnLocation = false;
            Retreat = Retreating;
            LeftBoss = LeavingBoss && (Lost || Encounter != LastEncounter);
            if (NewLand)
                ReachLand(Scene);
        }
    }
    TravelPose();
}

void AMeadowHUD::TravelPose()
{
    Travel = FMath::Clamp((Clock - TravelStart) / TravelDuration, 0., 1.);
    const bool Across = WalkPath.Backtrack && LastScene.Z == 2;
    const double Midpoint = TravelStart + WalkPath.Cut * TravelDuration;
    if (!InAisle() && !OnLocation && Across && Travel >= WalkPath.Cut)
    {
        AisleStart = Midpoint;
        AisleEnd = -1;
    }
    // An arbitrarily long sequence of cleared rooms needs exactly two
    // edits. Walk through an arch, follow the character down the gallery,
    // then walk away from the arch at the destination. Let Quest decide
    // when this ends; never plan a route or advance a game tick here.
    if (InAisle())
    {
        const double Period = TravelDuration * .425;
        if (!Across && AisleEnd < 0)
        {
            const double Laps = FMath::Max(2.0, FMath::CeilToDouble((Clock - AisleStart + .3) / Period));
            AisleEnd = AisleStart + Laps * Period;
            // Publish the landing time now. A fast strike can arrive in
            // the fade, while the gallery is still the visible scene.
            TravelStart = AisleEnd - WalkPath.Cut * TravelDuration;
        }
        AisleSteps = WalkPath.Strides * .5 + (Clock - AisleStart) * WalkPath.Strides / (TravelDuration * .85);
        Travel = WalkPath.Cut;
        if (AisleEnd >= 0 && Clock >= AisleEnd)
        {
            AisleStart = -1;
            AisleView(false);
            Travel = FMath::Clamp((Clock - TravelStart) / TravelDuration, double(WalkPath.Cut), 1.);
        }
        else
            AisleView(true);
    }
    const bool Change = !InAisle() && !OnLocation && Travel >= WalkPath.Cut;
    const float Age = (Travel - WalkPath.Cut) * TravelDuration;
    const float Half = WalkPath.Room ? FMath::Min(.23f, .36f * TravelDuration) : .328f;
    const float Mix = FMath::SmoothStep(-Half * .68f, Half * .68f, Age);
    const float Edge =
        InAisle() ? FMath::Min(Clock - AisleStart, AisleEnd >= 0 ? AisleEnd - Clock : 1.) : FMath::Abs(Age);
    WorldFade = Travel >= 1 ? 0 : 1 - FMath::SmoothStep(.046f, Half, Edge);
    if (Change)
    {
        // Swap the whole view at the darkest point. One stationary set of
        // surfaces, shadows, lights and effects. No travelling edge or cut
        // through scenery. The original session has been running throughout.
        OnLocation = true;
        if (LastScene.Z == 2 && !WalkPath.Backtrack && TravelStart + TravelDuration > Clock)
            QuestAudio::Cue(GetWorld(), TEXT("Dungeon"));
        if (!WalkPath.Room)
        {
            Meadow::Mesh Ground(false), Vista(false), Mist(false), Sun(false);
            SetDrift(Meadow::Backdrop(Ground, Vista, Mist, LastScene.X, LastScene.Y, LastScene.Z == 1,
                                      LastScene.Z == 2, Run.Number(TEXT("sceneColor")), Destination, &Sun));
            if (FromScene.Z == 1 && LastScene.Z == 0)
                Meadow::Country::TrailLanding(Ground, Mist, Departed);
            Ground.Apply(GroundPart, LandscapeSurface);
            // Let screen-space reflections sample the rough water under the
            // boat. Keep the player's reflection method and scalability cap.
            auto &Look = RoadCamera->GetCameraComponent()->PostProcessSettings;
            Look.bOverride_ScreenSpaceReflectionQuality = LastScene.Z == 1;
            Look.ScreenSpaceReflectionQuality = 60.f;
            if (LastScene.Z == 1)
                Meadow::Country::FishingGrid::Install(GroundPart, Destination);
            else if (FromScene.Z == 1)
                GroundPart->SetMaterial(1, nullptr);
            Vista.Apply(VistaPart, LandscapeSurface);
            Mist.Apply(MistPart, Haze, WorldFire);
            Sun.Apply(SunPart, Haze);
            if (FromScene.Z == 1)
                FishingWater->ClearAllMeshSections();
            PolePhase.Reset();
            ShoreFrame = -1;
        }
    }
    const FIntVector Here = OnLocation ? LastScene : FromScene;
    // Follow the visible backdrop through the cut, including returns from fishing.
    SampleWeather(Here, QuestPreferences::ReducedMotion(), Clock);
    if (LandscapeSurface)
        LandscapeSurface->SetScalarParameterValue(TEXT("BreezeSeconds"), Clock + Gusts);
    const bool Sea = Here.Z == 0 && (Here.X == 8 || Here.X == 24);
    const float Current = Sea ? .085f * sin(Clock * 2.65f) + .036f * sin(Clock * 5.73f) : 0.f;
    if (Here.Z == 1)
    {
        if (auto *Pond = Cast<UMaterialInstanceDynamic>(GroundPart->GetMaterial(1)))
            Pond->SetScalarParameterValue(TEXT("BreezeSeconds"), QuestPreferences::ReducedMotion() ? 0.f : Clock);
        const int64 Sample = FMath::FloorToInt64(Clock * 30. + .0001);
        SampleShore(Sample, QuestPreferences::ReducedMotion());
        if (Sample != ShoreFrame)
        {
            ShoreFrame = Sample;
            Meadow::Mesh Water(false);
            Meadow::Country::FishingSurface(Water, OnLocation ? Destination : Departed, Sample / 30.);
            Water.Apply(FishingWater, Surface);
        }
    }
    if (Here.Z == 2 && OnLocation && !WaitingRoom)
        DressChamber(LastRoom, Change, !Reviewing || AnimatedReview);
    const float Door = Here.Z != 2 || Travel >= 1 ? 0 : FMath::Square(FMath::Sin(UE_PI * Travel));
    ChamberPose(Here.Z == 2, Door);
    LightJourney(Mix, Door);
    BreakLight(Mix);
    const auto Light = FMath::Lerp(Lanterns(FromScene), Lanterns(LastScene), Mix);
    const float Power = FMath::Max3(Light.R, Light.G, Light.B);
    // The same two movable lights rake the carvings. Move them at the cut and
    // restore the foreground positions before the next shore or dungeon appears.
    const bool Court = Here.Z == 0 && Here.X == 23;
    const bool Hall = Here.Z == 0 && Here.X == 21;
    const bool PatternGate = Here.Z == 0 && Here.X == 37;
    const bool Vault = Here == FIntVector(43, 3, 0);
    const bool Arcade = Court || Hall || PatternGate || Vault;
    for (int I = 0; I < Lamps.Num(); ++I)
    {
        auto *Lamp = Lamps[I].Get();
        if (Change)
        {
            const double Side = I ? 1. : -1.;
            const FVector Position = PatternGate ? FVector(604., Side * 246., 163.)
                                   : Vault ? FVector(862., Side * 242., 201.)
                                   : Arcade ? FVector(720., Side * 204., 246.)
                                            : FVector(135., Side * 365., 174.);
            Lamp->SetWorldLocation(Position);
            Lamp->SetAttenuationRadius(Arcade ? 525.f : 401.f);
            Lamp->SetSourceRadius(Arcade ? 56.f : 30.f);
        }
        if (Arcade)
        {
            const FLinearColor Warm = I ? FLinearColor(1., .41, .17) : FLinearColor(1., .73, .48);
            const FLinearColor Cool = PatternGate ? FLinearColor(.41, .95, 1.) : FLinearColor(.57, .74, 1.);
            Lamp->SetLightColor(PatternGate || Vault ? Cool : Warm);
            Lamp->SetIntensity((I ? 5200.f : 9500.f) * (Court ? 1.f : Hall ? .52f : .74f));
            continue;
        }
        Lamp->SetIntensity(Power * (1 + .15f * Door + Current));
        if (Power > 0)
            Lamp->SetLightColor({Light.R / Power, Light.G / Power, Light.B / Power});
    }
    if (Change && !WalkPath.Room)
        Sky->RecaptureSky();
}

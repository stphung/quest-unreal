#include "Meadow.h"
#include "Waypoints.h"
#include "QuestShore.h"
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
}

void AMeadowHUD::SetLocation(bool Fishing, bool Dungeon)
{
    const FIntVector Scene(Run.Number(TEXT("zoneId")), Run.Number(TEXT("subId")),
                           Fishing   ? 1
                           : Dungeon ? 2
                                     : 0);
    const FIntPoint Room = Expedition::Position(Run.Object(TEXT("dungeon")));
    const FString FishingSpot = Fishing ? Run.Object(TEXT("fish"))->GetStringField(TEXT("spot")) : FString();
    const bool Live = !Reviewing || AnimatedReview;
    if (Scene == LastScene && (!Fishing || FishingSpot == Destination))
    {
        if (Dungeon)
        {
            DressChamber(Room, false, Live && Travel >= 1);
            if (Room != LastRoom && Live)
                RoomStart = Clock;
            LastRoom = Room;
        }
        TravelPose();
        return;
    }
    LastRoom = Room;
    RoomStart = -10;
    const bool Move = Live && LastScene.X > 0;
    FromScene = Move ? LastScene : Scene;
    LastScene = Scene;
    if (Move)
    {
        // Reuse the old surfaces for the outgoing section, even if Rust has
        // already moved onto a new encounter. No gameplay ticks are retained.
        Swap(GroundPart, OtherGround);
        Swap(VistaPart, OtherVista);
        Swap(MistPart, OtherMist);
        Swap(ShoreLights, DepartedShoreLights);
        Swap(Motes, OtherMotes);
        OtherGround->SetMaterial(0, Departing);
        OtherVista->SetMaterial(0, Departing);
        OtherMotes->SetMaterial(0, Departing);
        const bool Door = Scene.Z == 2 || FromScene.Z == 2;
        const bool Pond = Scene.Z == 1 || FromScene.Z == 1;
        FRandomStream Rng(++Visit * 157 + Scene.X * 991 + Scene.Y * 337 + FromScene.X * 7 + FromScene.Z);
        Meadow::Mesh Landing(false), Glow(false);
        Meadow::Threshold(Landing, Glow, Rng.RandRange(1, 9999), Door, Pond,
                          Scene.X <= 2 || FromScene.X <= 2);
        Landing.Apply(Sill, Surface);
        Glow.Apply(TrailGlow, Haze);
        // Rust can already have an opponent waiting outside on a failed
        // dungeon run. Leave in two quick strides with the weapon drawn.
        Contested = !Fishing && !Run.Text(TEXT("enemy")).IsEmpty();
        StrideCount = Contested ? 1 : 2;
        const float Pace = Contested ? 1.12f : Door ? 1.11f : Pond ? 1.20f : .97f;
        TravelDuration = StrideCount * Pace * Rng.FRandRange(.98f, 1.05f);
        // Finish the strike in the outgoing location. Only the walk is
        // delayed, the session continues to receive the original ticks.
        const float Recover = Contested ? .25f : .58f;
        TravelStart = Clock + FMath::Max(0.f, Recover - FMath::Min(HitTime, HurtTime));
        // Let the last catch break the water before the pier starts sliding.
        if (FromScene.Z == 1 && !Contested && !Landings.IsEmpty())
            TravelStart = FMath::Max(TravelStart, float(Landings.Last().At + .38));
    }
    else
    {
        TravelStart = Clock - 10;
    }
    Departed = Destination;
    DepartedLabel = RegionLabel;
    RegionLabel = FString::Printf(TEXT("ZONE  %02d     /     %s     /     %d OF %d"), Scene.X,
                                  *Run.Text(TEXT("zone")).ToUpper(), Scene.Y, Run.Number(TEXT("subCount")));
    Destination = Fishing   ? FishingSpot
                  : Dungeon ? Run.Object(TEXT("dungeon"))->GetStringField(TEXT("name"))
                            : Run.Text(TEXT("place"));
    Meadow::Mesh Ground(false), Vista(false), Dust(false), Mist(false);
    Meadow::Backdrop(Ground, Vista, Dust, Mist, Scene.X, Scene.Y, Fishing, Dungeon,
                     Run.Number(TEXT("sceneColor")), Destination);
    for (auto Part : {GroundPart, VistaPart, MistPart, Motes})
        Part->SetVisibility(true);
    Ground.Apply(GroundPart, Arriving);
    Vista.Apply(VistaPart, Arriving);
    Mist.Apply(MistPart, Haze);
    ShoreLights.Reset();
    if (Fishing)
        if (const auto *Section = MistPart->GetProcMeshSection(0))
            ShoreLights = Section->ProcVertexBuffer;
    Dust.Apply(Motes, Arriving);
    DressChamber(Room, true, false);
    PolePhase.Reset();
    ShoreFrame = -1;
    TravelPose();
    if (!Move)
        Sky->RecaptureSky();
}

float AMeadowHUD::WalkingPhase() const
{
    // Leave time at the pier to cast from a planted stance. On the
    // way out, reel in the float before the first step off the dock.
    if (LastScene.Z == 1)
        return FMath::Min(1.f, Travel / .83f);
    if (FromScene.Z == 1)
        return FMath::Max(0.f, (Travel - .14f) / .86f);
    return Travel;
}

void AMeadowHUD::TravelPose()
{
    const bool WasMoving = Travel < 1;
    Travel = FMath::Clamp((Clock - TravelStart) / TravelDuration, 0.f, 1.f);
    const bool Moving = Travel < 1;
    const float P = Rowan::Road(WalkingPhase());
    // Leave the pond by retracing the walk along the pier.
    const float Direction = FromScene.Z == 1 ? -1 : 1;
    const float Distance = StrideCount * 124.f * Direction;
    const float Edge = (Moving ? 811 * (1 - 2 * P) : -1000) * Direction;
    const FVector To(0, Distance * (1 - P), 0), From(0, -Distance * P, 0);
    const float RoomT = (Clock - RoomStart) / .78f;
    const float RoomWave = RoomT < 1 ? FMath::Square(sin(UE_PI * RoomT)) : 0;
    Arriving->SetScalarParameterValue(TEXT("Boundary"), Edge);
    Arriving->SetScalarParameterValue(TEXT("Direction"), Direction);
    GroundPart->SetWorldLocation(To);
    VistaPart->SetWorldLocation(To * .58);
    const bool OnWater = LastScene.Z == 1;
    const bool LeavingWater = Moving && FromScene.Z == 1;
    if (OnWater)
    {
        MistPart->SetWorldLocation(FVector::ZeroVector);
        if (Moving || WasMoving)
            Meadow::Country::CrossShore(MistPart, ShoreLights, To.Y, Edge, Moving ? Direction : 0.);
    }
    else
        MistPart->SetWorldLocation(
            To + FVector(0, Direction * 1350 * (1 - FMath::SmoothStep(.52f, .92f, Travel)), RoomWave * 28));
    MistPart->SetWorldScale3D(FVector(1, 1 + .29 * RoomWave, 1 + .25 * RoomWave));
    const bool Sea = LastScene.Z == 0 && (LastScene.X == 8 || LastScene.X == 24);
    const float Current = Sea ? .085f * sin(Clock * 2.65f) + .036f * sin(Clock * 5.73f) : 0.f;
    if (OnWater || LeavingWater)
    {
        // Reuse the existing moving layer on both sides of a crossing.
        // Let the boat keep sailing while its shoreline leaves the frame.
        const int64 Sample = FMath::FloorToInt64(Clock * 30. + .0001);
        if (Sample != ShoreFrame)
        {
            ShoreFrame = Sample;
            auto Ripples = [&](const FString &Place, UProceduralMeshComponent *Part, UMaterialInterface *Finish) {
                Meadow::Mesh Water(false);
                Meadow::Country::FishingSurface(Water, Place, Sample / 30.);
                Water.Apply(Part, Finish);
            };
            if (OnWater)
                Ripples(Destination, Motes, Arriving);
            if (LeavingWater)
                Ripples(Departed, OtherMotes, Departing);
        }
    }
    // Keep spray attached to the falls and use the same parallax on departure.
    Motes->SetWorldLocation(OnWater ? To * .58
                                    : To + FVector(0, 30 * sin(Clock * .47), (Sea ? 48 : 17) * sin(Clock * .82)));
    ChamberPose(To, From, RoomWave, Moving);
    for (auto Part : {OtherGround, OtherVista, OtherMist, OtherMotes, Sill, TrailGlow})
        Part->SetVisibility(Moving);
    if (Moving)
    {
        Departing->SetScalarParameterValue(TEXT("Boundary"), Edge);
        Departing->SetScalarParameterValue(TEXT("Direction"), -Direction);
        OtherGround->SetWorldLocation(From);
        OtherVista->SetWorldLocation(From * .58);
        if (LeavingWater)
        {
            OtherMist->SetWorldLocation(FVector::ZeroVector);
            Meadow::Country::CrossShore(OtherMist, DepartedShoreLights, From.Y, Edge, -Direction);
        }
        else
            OtherMist->SetWorldLocation(From -
                                        FVector(0, Direction * 1350 * FMath::SmoothStep(.08f, .47f, Travel), 0));
        OtherMotes->SetWorldLocation(LeavingWater ? From * .58 : From);
        Sill->SetWorldLocation({0, Edge * 1.073, 0});
        TrailGlow->SetWorldLocation(Sill->GetComponentLocation());
    }
    else if (WasMoving)
    {
        for (auto Part : {OtherGround, OtherVista, OtherMist, OtherMotes, Sill, TrailGlow})
            Part->ClearAllMeshSections();
        Sky->RecaptureSky();
    }
    LightJourney(P, RoomWave);
    const auto Light = FMath::Lerp(Lanterns(FromScene), Lanterns(LastScene), P);
    const float Power = FMath::Max3(Light.R, Light.G, Light.B);
    for (auto &Lamp : Lamps)
    {
        Lamp->SetIntensity(Power * (1 + .15f * RoomWave + P * Current));
        if (Power > 0)
            Lamp->SetLightColor({Light.R / Power, Light.G / Power, Light.B / Power});
    }
}

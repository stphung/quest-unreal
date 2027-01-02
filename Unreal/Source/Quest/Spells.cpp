#include "Meadow.h"
#include "Gale.h"
#include "GameplayAudio.h"
#include "Preferences.h"
#include "QuestShore.h"
#include "HavenKit.h"
#include "Descent.h"
#include "Camera/CameraActor.h"
#include "NiagaraComponent.h"
#include "NiagaraDataInterfaceArrayFunctionLibrary.h"
#include "NiagaraSystem.h"
#if WITH_EDITOR
#include "NiagaraSimCache.h"
#include "QuestLandscape.h"
#endif
#include "Components/SkeletalMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

static constexpr double MinSpellSpan = .002;
static void SampleTrail(UNiagaraComponent *FX, FVector Origin, FVector Other, FVector4 Cue, bool WarmOnCharge = false,
                        const FVector4 *StrandShape = nullptr);
static void SamplePlumes(UNiagaraComponent *FX, FVector Vortex, FVector NearRoot, FVector FarRoot, float Size);

void AMeadowHUD::SpellEffects(bool Present)
{
    using namespace Meadow;
    const bool Casting = Present && HurtTime > .13 && HurtTime < .57 && BeastRig->GetBoneIndex(TEXT("Gem")) != INDEX_NONE &&
                         BeastRig->GetBoneIndex(TEXT("Channel")) != INDEX_NONE;
    if (Casting && !SpellInFlight && HurtTime < ContactTime)
        QuestAudio::Cue(GetWorld(), TEXT("Spell"));
    SpellInFlight = Casting;
    // Inferno Heart and Last Pyre cast from a swirling body. The back
    // plumes move on their own bones, well away from the casting hand.
    const bool Cinder = Present && Shape.Cast == Bestiary::Casting::Cinder;
    const bool Plumes = Cinder && BeastRig->GetBoneIndex(TEXT("Smoke3Near")) != INDEX_NONE;
    using Kind = Bestiary::Casting;
    auto StopOther = [&](UNiagaraComponent *FX, bool Selected)
    {
        if ((!Casting || !Selected) && FX->IsActive())
            FX->DeactivateImmediate();
    };
    StopOther(CinderTrail, Cinder);
    StopOther(PrismTrail, Shape.Cast == Kind::Prism);
    StopOther(WindTrail, Shape.Cast == Kind::Wind);
    StopOther(LightningTrail, Shape.Cast == Kind::Lightning);
    StopOther(OriginTrail, Shape.Cast == Kind::Origin);
    StopOther(Strands, Shape.Cast == Kind::Beam || Shape.Cast == Kind::Thread || Shape.Cast == Kind::Void);
    if (Plumes)
        SamplePlumes(CinderPlumes, Bestiary::Joint(BeastRig, TEXT("Vortex")).GetLocation(),
                     Bestiary::Joint(BeastRig, TEXT("Smoke3Near")).GetLocation(),
                     Bestiary::Joint(BeastRig, TEXT("Smoke3Far")).GetLocation(), LiveCue.Size);
    else if (CinderPlumes->IsActive())
        CinderPlumes->DeactivateImmediate();
    if (!Casting)
        return;
    Mesh Ray(false);
    CastSpell(Ray, BeastRig->GetBoneLocation(TEXT("Gem")));
    Ray.Apply(Spell, Surface);
    Spell->SetVisibility(true);
}

// Twist, rise, drop below the guard and outer paint index for NS_Strands.
static FVector4 StrandProfile(Bestiary::Casting Art, bool Sever)
{
    if (Art == Bestiary::Casting::Thread)
        return FVector4(18, 23, 0, 1);
    if (Art == Bestiary::Casting::Void)
        return FVector4(9, 17, Sever ? 66 : 0, 2);
    return FVector4(9, 17, 0, 0);
}

// Each effect starts from this frame's hand or focus. All heads reach the
// guard on the same contact frame. The simulation has already resolved it.
void AMeadowHUD::CastSpell(Meadow::Mesh &Ray, FVector Mouth)
{
    using namespace Meadow;
    using Kind = Bestiary::Casting;
    const Kind Art = Shape.Cast;
    const bool Flame = Art == Kind::Cinder, Crystal = Art == Kind::Prism;
    const bool AirWave = Art == Kind::Wind, Static = Art == Kind::Lightning;
    const bool Dark = Art == Kind::Void, Strand = Art == Kind::Thread;
    const uint32 Tint = Flame ? 0xff4c0e : Crystal ? 0xce64ff : AirWave ? 0x4af0af :
                        Static ? 0x507bff : Dark ? 0x7f28ff : Strand ? 0xf4902e : 0x32cdd6;
    const Finish Glow(Tint, .87, 0, 2.48);
    const Finish Core(Flame ? 0xffe163 : Strand ? 0xffe2ab : 0xceffff,.89,0,4.21);
    const Finish Trace(Tint,.76,0,.76);
    const V End(-53,-82,131);
    const double T = HurtTime;
    auto Ease = [T](double Low, double High){return FMath::SmoothStep(Low,High,T);};
    const double Charge = Ease(.101,.246)*(1-Ease(.285,.397));
    const double Flyer = Ease(.211,ContactTime);
    const double Tail = Ease(.314,.558);
    const double Hot = Ease(.142,.258)*(1-Tail);
    const V Across(0,1,0), Up(0,0,1), Depth(1,0,0);
    const double Flight = sin(Flyer*UE_DOUBLE_PI);
    const V Tip = FMath::Lerp(Mouth, End, Flyer);

    // Rings form perpendicular to the cast, while the tip stays in the
    // camera plane to keep the trajectory clear of the hand and the face.
    auto Ring = [&](V Base, V U, V W, double Angle, double Arc, double Radius, Finish Dye) {
        V Prev = Base + U*cos(Angle) + W*sin(Angle);
        for (int J=1;J<=23;++J)
        {
            const double A = Angle + Arc*J/23;
            const V B = Base + U*cos(A) + W*sin(A);
            Ray.Stem(Prev,B,Radius*(1-(J-1)/24.),Radius*(1-J/24.),Dye,6);
            Prev=B;
        }
    };
    if (Charge>.001)
    {
        Ray.Oval(Mouth,V(17,17,21)*Charge,Glow,14,true);
        if (AirWave || Dark || Static || Strand)
            for (int S : {-1,1})
                Ring(Mouth, Across*Charge*34, Up*Charge*31, Clock*18+(S<0?0:UE_DOUBLE_PI),
                     2.37,2.4,S<0?Core:Trace);
    }
    if (Crystal || AirWave || Static)
    {
        // Anchor the component at the guard so movement of the hand does
        // not give every point on the rail the hand's screen velocity.
        auto *Trail = Crystal ? PrismTrail.Get() : AirWave ? WindTrail.Get() : LightningTrail.Get();
        SampleTrail(Trail, End, Mouth, FVector4(T, Flyer, Tail, Hot), AirWave || Static);
        return;
    }
    if (Art == Kind::Origin)
    {
        // Send a bounded phase so long sessions retain the twist even when
        // the float cast age is held. The straight strike stays on its path.
        const double Phase = FMath::Fmod(Clock * 27., 2. * UE_DOUBLE_PI);
        SampleTrail(OriginTrail, End, Mouth, FVector4(T, Flyer, Tail, Phase), true);
        if (Flyer - Tail > MinSpellSpan)
            Ray.Stem(FMath::Lerp(Mouth, End, Tail), Tip, 4 * Hot, 6 * Hot, Finish(0xffedaa, .7, 0, 4.3), 8);
        return;
    }
    if (Flame)
    {
        const double Size = FMath::Max(.14, Hot);
        SampleTrail(CinderTrail, Mouth, End, FVector4(T, Flyer, Tail, Size));
        if (Flyer - Tail > MinSpellSpan)
        {
            const V FlameTip = Tip + Up * (31 * Flight);
            Ray.Oval(FlameTip, V(17, 22, 18) * Size, Glow, 14, true);
            Ray.Oval(FlameTip - Depth * (13 * Size), V(8, 13, 12) * Size, Core, 12, true);
        }
        return;
    }

    // The Unmaker's dark head and all three strands follow the same low arc.
    const bool Sever = Dark && Shape.Mesh && FCString::Strcmp(Shape.Mesh, TEXT("TheUnmaker")) == 0;
    const FVector4 Profile = StrandProfile(Art, Sever);
    const double Phase = FMath::Fmod(Clock * 21., 2. * UE_DOUBLE_PI);
    SampleTrail(Strands, End, Mouth, FVector4(T, Flyer, Tail, Phase), true, &Profile);
    if (Dark && Flyer - Tail > MinSpellSpan)
    {
        const V Head = Tip - Up * (Profile.Z * Flight);
        Ring(Head, Across * 30 * Hot, Up * 31 * Hot, T * 26, 5.78, 6 * Hot, Glow);
        Ray.Oval(Head, V(19, 23, 22) * Hot, Finish(0x1d0537, .83, 0, .35), 18, true);
    }
}

// Evaluate one Niagara sample at the authoritative presentation time. The
// solo component never advances with the world tick, even on a replay seek.
static void AdvanceBurst(UNiagaraComponent *FX, bool Rewind)
{
    // Reactivating a live emitter on rewind can append a second burst.
    // Clear its slots first, just as when leaving the contact window.
    if (Rewind)
        FX->DeactivateImmediate();
    if (!FX->IsActive())
    {
        FX->Activate(true);
        FX->SetComponentTickEnabled(false);
    }
    // One positive step runs the graph even at contact time zero.
    // Each module reads its own cue age directly, without integrating.
    FX->AdvanceSimulation(1, 1.f / 120);
    FX->MarkRenderDynamicDataDirty();
}

// Hearth's Chance() hashes a double through sin and a large multiplier.
// VectorVM uses floats (and an approximate sine on ARM), so even rounding
// the key changes the pattern. Keep the original random stream in pages.
// Niagara decides which births are visible and how they move.
void AMeadowHUD::SampleVents(TConstArrayView<Hearth::VentCue> Sources, FQuat Facing)
{
    if (Sources.IsEmpty())
    {
        if (HomeAir->IsActive())
            HomeAir->DeactivateImmediate();
        HomePages.Reset();
        return;
    }
    if (HomePages.Num() != Sources.Num())
    {
        if (HomeAir->IsActive())
            HomeAir->DeactivateImmediate();
        HomeAir->SetVariableInt(TEXT("User.VentCount"), Sources.Num() * 28);
    }
    TArray<FVector4> Mouths;
    TArray<FVector2D> Pages;
    for (const auto &Source : Sources)
    {
        const double Now = Source.Beat();
        const double Birth = FMath::FloorToDouble(Now), Page = FMath::FloorToDouble(Birth / 32.) * 32.;
        Pages.Emplace(Source.Key, Page);
        Mouths.Emplace(Source.Mouth, Source.Size);
        Mouths.Emplace(double(Source.Kind), Source.Much, Now - Birth, Birth - Page);
    }
    using Arrays = UNiagaraDataInterfaceArrayFunctionLibrary;
    if (Pages != HomePages)
    {
        TArray<FVector4> Marks;
        Marks.Reserve(Pages.Num() * 128);
        for (const auto &Page : Pages)
            for (int I = -32; I < 32; ++I)
            {
                using Hearth::Chance;
                const double Mark = (Page.Y + I) * 1.618 + Page.X;
                Marks.Emplace(Chance(Mark), Chance(Mark + .2), Chance(Mark + .4), Chance(Mark + .6));
                Marks.Emplace(Chance(Mark + .3), Chance(Mark + .5), Chance(Mark + .7), Chance(Mark + .9));
            }
        Arrays::SetNiagaraArrayVector4(HomeAir, TEXT("User.VentMarks"), Marks);
        HomePages = MoveTemp(Pages);
    }
    Arrays::SetNiagaraArrayVector4(HomeAir, TEXT("User.Vents"), Mouths);
    HomeAir->SetVariableQuat(TEXT("User.VentFacing"), Facing);
    AdvanceBurst(HomeAir, false);
}

// The motion rates are whole thousandths of a cycle per second. Reduce
// them before converting to Niagara floats, separately from the wind
// angles and the material clock. A late replay must still move smoothly.
void AMeadowHUD::SampleDeepAir(const FDeepAir *Cue)
{
    if (!Cue)
    {
        if (ShaftAir->IsActive())
            ShaftAir->DeactivateImmediate();
        return;
    }
    ShaftAir->SetWorldLocation(Cue->Origin);
    const double Seconds = Cue->Seconds;
    ShaftAir->SetVariableVec4(TEXT("User.AirTime"), FVector4(
        FMath::Fmod(Seconds, 1000.), FMath::Fmod(Cue->Draft, 1000.),
        FMath::Fmod(.4 * Seconds, 2. * UE_DOUBLE_PI), FMath::Fmod(Seconds, 2. * UE_DOUBLE_PI)));
    ShaftAir->SetVariableVec4(TEXT("User.AirDust"), Cue->Dust);
    ShaftAir->SetVariableVec4(TEXT("User.AirTint"), Cue->Tint);
    ShaftAir->SetVariableVec4(TEXT("User.AirSeal"), Cue->Seal);
    ShaftAir->SetVariableVec4(TEXT("User.AirFire"), Cue->Fire);
    ShaftAir->SetVariableQuat(TEXT("User.AirFacing"), Cue->Facing);
    if (Cue->Fire.W > 0.)
        CampSmoke->SetScalarParameterValue(TEXT("BreezeSeconds"), Cue->Draft);
    AdvanceBurst(ShaftAir, false);
}

void FDeepSources::Add(FVector Point, double Age, uint32 Color, double Strength)
{
    const auto Paint = Meadow::Finish(Color).Color.ToFColor(false).ReinterpretAsLinear();
    Sources.Emplace(Point, Age);
    Sources.Emplace(Paint.R, Paint.G, Paint.B, Strength);
}

void AMeadowHUD::SampleDeepBreak(FVector Origin, const FDeepBreak *Cue)
{
    if (!Cue)
    {
        if (ShaftBreak->IsActive())
            ShaftBreak->DeactivateImmediate();
        return;
    }
    ShaftBreak->SetWorldLocation(Origin);
    ShaftBreak->SetVariableVec4(TEXT("User.BreakHeart"), Cue->Heart);
    ShaftBreak->SetVariableVec4(TEXT("User.BreakMouth"), Cue->Mouth);
    ShaftBreak->SetVariableVec4(TEXT("User.BreakAsh"), Cue->Ash);
    ShaftBreak->SetVariableLinearColor(TEXT("User.BreakTint"), Cue->Tint);
    AdvanceBurst(ShaftBreak, false);
}

// Restart only when the number of slots changes. A held frame or
// backward seek can update all sources without appending a second burst.
static bool SetDeepSources(UNiagaraComponent *FX, FVector Origin, const FDeepSources &Cue, int Count, int &Previous)
{
    if (Previous != Count)
    {
        if (FX->IsActive())
            FX->DeactivateImmediate();
        Previous = Count;
        FX->SetVariableInt(TEXT("User.EventCount"), Count);
    }
    if (!Count)
        return false;
    FX->SetWorldLocation(Origin);
    UNiagaraDataInterfaceArrayFunctionLibrary::SetNiagaraArrayVector4(FX, TEXT("User.DeepSources"), Cue.Sources);
    return true;
}

void AMeadowHUD::SampleGale(FVector Origin, const FGaleSwell *Sea, FQuat Facing, FLinearColor Light)
{
    // Keep the encounter clock independent of the creature's changing
    // pace. Separate whole blocks so a long pause on a card retains motion.
    const double Age = Sea ? Sea->T : 0.;
    const FVector2D Time(FMath::Fmod(Age, 256.), FMath::FloorToDouble(Age / 256.));
    auto BeginLayer = [&](UNiagaraComponent *FX, bool Visible)
    {
        if (!Visible)
        {
            if (FX->IsActive())
                FX->DeactivateImmediate();
            return false;
        }
        FX->SetWorldLocation(Origin);
        FX->SetVariableVec2(TEXT("User.GaleTime"), Time);
        return true;
    };
    if (BeginLayer(GaleRain, Sea && Sea->Chapter < 8))
        AdvanceBurst(GaleRain, false);
    if (!BeginLayer(Whitecaps, Sea && Sea->Chapter != 1))
        return;
    auto Phase = [Age](double Rate) { return FMath::Fmod(Age * Rate, 2. * UE_DOUBLE_PI); };
    Whitecaps->SetVariableVec4(TEXT("User.GaleBody"), FVector4(Sea->Aside, Sea->Center, Sea->Leap, Sea->Torn));
    Whitecaps->SetVariableVec4(TEXT("User.GalePhase"), FVector4(Phase(1.93), Phase(1.57), Phase(4.71), Phase(3.25)));
    Whitecaps->SetVariableVec2(TEXT("User.GaleSea"), FVector2D(Sea->Size, Phase(8.)));
    Whitecaps->SetVariableQuat(TEXT("User.GaleFacing"), Facing);
    Whitecaps->SetVariableLinearColor(TEXT("User.GaleLight"), Light);
    AdvanceBurst(Whitecaps, false);
}

void AMeadowHUD::SampleDeepGateway(FVector Origin, const FDeepGateway &Cue)
{
    const bool Opening = Cue.Report >= 0.;
    const int Motes = 9 * (Cue.Sources.Num() / 2 - (Opening ? 1 : 0));
    const int Count = (Opening ? 40 + 64 : 0) + Motes + (Cue.Stars > 0. ? 60 : 0) + (Cue.Wind > 0. ? 56 : 0);
    if (!SetDeepSources(ShaftGate, Origin, Cue, Count, DeepGateCount))
        return;
    // All linear rates repeat after 100 seconds. Wrap each angular rate
    // separately before converting to floats, including the twinkle step.
    const double Seconds = Cue.Seconds;
    ShaftGate->SetVariableVec4(TEXT("User.GateTime"), FVector4(Cue.Report, Cue.Inward, FMath::Fmod(Seconds, 100.), Motes));
    ShaftGate->SetVariableVec4(TEXT("User.GateAngles"), FVector4(
        FMath::Fmod(.8 * Seconds, 2. * UE_DOUBLE_PI), FMath::Fmod(.02 * Seconds, 2. * UE_DOUBLE_PI),
        FMath::Fmod(1.1 * Seconds, 2. * UE_DOUBLE_PI), FMath::Fmod(.13 * Seconds, 2. * UE_DOUBLE_PI)));
    ShaftGate->SetVariableVec2(TEXT("User.GateSky"), FVector2D(Cue.Stars, Cue.Wind));
    AdvanceBurst(ShaftGate, false);
}

void AMeadowHUD::SampleDeepRise(FVector Origin, const FDeepRise &Cue)
{
    const int Sources = Cue.Sources.Num() / 2;
    const int Count = Sources ? 26 + 12 * (Sources - 1) : 0;
    if (!SetDeepSources(ShaftRise, Origin, Cue, Count, DeepRiseCount))
        return;
    ShaftRise->SetVariableVec2(TEXT("User.RootArc"), Cue.Arc);
    AdvanceBurst(ShaftRise, false);
}

void AMeadowHUD::SampleDeepEvents(FVector Origin, const FDeepEvents &Cue)
{
    const int Hands = Cue.Sources.Num() / 2 - int(Cue.Landing > 0);
    if (!SetDeepSources(ShaftEvents, Origin, Cue, Cue.Landing + 24 * Hands, DeepEventCount))
        return;
    ShaftEvents->SetVariableInt(TEXT("User.LandingCount"), Cue.Landing);
    AdvanceBurst(ShaftEvents, false);
}

void AMeadowHUD::SetDrift(Meadow::DriftCue Cue)
{
    using Layer = Meadow::DriftLayer;
    // A cut can change the burst size even with the clock held.
    if (ShoreLights->IsActive())
        ShoreLights->DeactivateImmediate();
    ShoreLights->SetVariableInt(TEXT("User.ShoreCount"), Cue.ShoreCount);
    if (Cue.ShoreCount)
        ShoreLights->SetVariableLinearColor(TEXT("User.Firefly"), Cue.Firefly);
    if (RoadDrift->IsActive())
        RoadDrift->DeactivateImmediate();
    if (FloatingCrystals->IsActive())
        FloatingCrystals->DeactivateImmediate();
    if (DistantFlock->IsActive())
        DistantFlock->DeactivateImmediate();
    DistantFlock->SetVariableInt(TEXT("User.FlockCount"), Cue.Flock.Count());
    if (Cue.Flock.Count())
    {
        DistantFlock->SetVariableInt(TEXT("User.FlockKind"), int32(Cue.Flock.Kind));
        DistantFlock->SetVariableInt(TEXT("User.FirstSeed"), Cue.Flock.FirstSeed);
        DistantFlock->SetVariableInt(TEXT("User.SecondSeed"), Cue.Flock.SecondSeed);
    }
    const auto &Field = Cue.Crystals;
    FloatingCrystals->SetVariableInt(TEXT("User.CrystalCount"), Field.Count);
    if (Field.Count)
    {
        FloatingCrystals->SetVariableInt(TEXT("User.CrystalCut"), int32(Field.Cut));
        UNiagaraDataInterfaceArrayFunctionLibrary::SetNiagaraArrayVector4(
            FloatingCrystals, TEXT("User.CrystalSources"), Field.Sources);
    }
    const bool Flurry = Cue.Layer == Layer::Flurry || Cue.Layer == Layer::Loom;
    const bool Reach = Cue.Layer == Layer::Reach;
    const int Count = Reach ? Cue.ReachSlots.Num() : Flurry ? Cue.Shards + Cue.FirstCount + Cue.SecondCount :
                      Cue.Layer == Layer::None ? 0 : Cue.Layer == Layer::Dungeon ? 64 :
                      Cue.Layer == Layer::Reef ? 67 + 192 : 192;
    if (Cue.Layer == Layer::Loom)
    {
        RoadDrift->SetVariableVec4(TEXT("User.Shuttle"), FVector4(Cue.Shuttle, double(Cue.Shards)));
        RoadDrift->SetVariableLinearColor(TEXT("User.ShardColor"), Cue.ShardColor);
    }
    if (Reach)
        UNiagaraDataInterfaceArrayFunctionLibrary::SetNiagaraArrayInt32(RoadDrift, TEXT("User.ReachSlots"), Cue.ReachSlots);
    if (Flurry || Reach)
    {
        RoadDrift->SetVariableInt(TEXT("User.FlurrySplit"), Cue.FirstCount);
        RoadDrift->SetVariableLinearColor(TEXT("User.FlurryFirst"), Cue.First);
        RoadDrift->SetVariableLinearColor(TEXT("User.FlurrySecond"), Cue.Second);
    }
    RoadDrift->SetVariableInt(TEXT("User.DriftCount"), Count);
    RoadDrift->SetVariableInt(TEXT("User.DriftSeed"), Cue.Seed);
    RoadDrift->SetVariableInt(TEXT("User.DriftLayer"), int32(Cue.Layer));
}

static const FLinearColor FallingWater = Meadow::DriftCue::Paint(Meadow::Finish(0xbdfdfa, .79, 0., .54));
static const FLinearColor BasinFoam = Meadow::DriftCue::Paint(Meadow::Finish(0x9adcd6, .86, 0., .44));

void AMeadowHUD::SampleShore(const FString &Spot, int64 Frame, bool Reduced)
{
    // Set visibility before the view is submitted. Keep the last built
    // sample while the glints, wake and boat are hidden.
    FishingWater->SetVisibility(!Reduced);
    if (Reduced)
    {
        if (ShoreLights->IsActive())
            ShoreLights->DeactivateImmediate();
        return;
    }
    // Share the water's 30 Hz sample. Resume even if the clock is held.
    if (!ShoreLights->IsActive() || Frame != ShoreFrame)
    {
        constexpr int64 Block = 256 * 30;
        ShoreLights->SetVariableVec2(TEXT("User.ShoreTime"), FVector2D((Frame % Block) / 30., Frame / Block));
        AdvanceBurst(ShoreLights, false);
    }
    if (Frame != ShoreFrame)
    {
        ShoreFrame = Frame;
        Meadow::Mesh Water(false);
        Meadow::Country::FishingSurface(Water, Spot, Frame / 30.);
        Water.Apply(FishingWater, Surface);
    }
}

void AMeadowHUD::SampleWeather(FIntVector Place, bool Reduced, float Seconds)
{
    auto Sample = [&](UNiagaraComponent *FX, bool Visible, float Time)
    {
        if (!Visible || Reduced)
        {
            if (FX->IsActive())
                FX->DeactivateImmediate();
            return;
        }
        bool Valid = false;
        if (FX->IsActive() && FX->GetVariableFloat(TEXT("User.BreezeSeconds"), Valid) == Time && Valid)
            return;
        FX->SetVariableFloat(TEXT("User.BreezeSeconds"), Time);
        AdvanceBurst(FX, false);
    };
    Sample(Pollen, Place == FIntVector(1, 1, 0), Seconds);
    bool Valid = false;
    Sample(RoadDrift, RoadDrift->GetVariableInt(TEXT("User.DriftCount"), Valid) > 0 && Valid, Seconds);
    Sample(DistantFlock, DistantFlock->GetVariableInt(TEXT("User.FlockCount"), Valid) > 0 && Valid, Seconds + Gusts);
    Sample(FloatingCrystals, FloatingCrystals->GetVariableInt(TEXT("User.CrystalCount"), Valid) > 0 && Valid,
           Seconds + Gusts);
}

static void SamplePlumes(UNiagaraComponent *FX, FVector Vortex, FVector NearRoot, FVector FarRoot, float Size)
{
    FX->SetWorldLocation(Vortex);
    FX->SetVariableVec3(TEXT("User.PlumeNear"), NearRoot - Vortex);
    FX->SetVariableVec3(TEXT("User.PlumeFar"), FarRoot - Vortex);
    FX->SetVariableFloat(TEXT("User.PlumeSize"), Size);
    AdvanceBurst(FX, false);
}

static void SampleTrail(UNiagaraComponent *FX, FVector Origin, FVector Other, FVector4 Cue, bool WarmOnCharge,
                        const FVector4 *StrandShape)
{
    // The last channel holds size or twist phase. A held cast can still
    // move the hand or change the phase without advancing flight.
    // As with fishing spray, start hidden so the first arcs have their paint.
    if (WarmOnCharge && Cue.Y <= MinSpellSpan)
        Cue.Y = Cue.W = 0.;
    else if (Cue.Y - Cue.Z <= MinSpellSpan)
    {
        if (FX->IsActive())
            FX->DeactivateImmediate();
        return;
    }
    const FVector Span = Other - Origin;
    bool Valid = false;
    const FVector4 Previous = FX->GetVariableVec4(TEXT("User.SpellCue"), Valid);
    // A different caster can reuse this system on the same held frame.
    if (FX->IsActive() && Valid && FVector4f(Previous) == FVector4f(Cue) && FX->GetComponentLocation() == Origin &&
        FVector3f(FX->GetVariableVec3(TEXT("User.SpellSpan"), Valid)) == FVector3f(Span) &&
        (!StrandShape || FX->GetVariableVec4(TEXT("User.StrandShape"), Valid) == *StrandShape))
        return;
    if (StrandShape)
        FX->SetVariableVec4(TEXT("User.StrandShape"), *StrandShape);
    FX->SetWorldLocation(Origin);
    FX->SetVariableVec3(TEXT("User.SpellSpan"), Span);
    FX->SetVariableVec4(TEXT("User.SpellCue"), Cue);
    AdvanceBurst(FX, FX->IsActive() && Cue.X < Previous.X);
}

void AMeadowHUD::SampleSpray(const Meadow::Angling::Spray (&Cues)[2])
{
    for (int I = 0; I < 2; ++I)
    {
        const auto &Cue = Cues[I];
        auto *FX = FishingSpray[I].Get();
        // Start at hook contact. During the .014 s lead-in Niagara draws
        // zero-size slots so the first visible spray already has its paint.
        if (!Cue.Glint || Cue.Pail.W >= .492)
        {
            if (FX->IsActive())
                FX->DeactivateImmediate();
            continue;
        }
        bool Valid = false;
        const FVector4 Previous = FX->GetVariableVec4(TEXT("User.Reel"), Valid);
        if (FX->IsActive() && Valid && FVector4f(Previous) == FVector4f(Cue.Reel) &&
            FX->GetComponentLocation() == Cue.Float && FX->GetVariableInt(TEXT("User.Glint"), Valid) == Cue.Glint &&
            FVector4f(FX->GetVariableVec4(TEXT("User.Haul"), Valid)) == FVector4f(Cue.Haul) &&
            FVector4f(FX->GetVariableVec4(TEXT("User.Pail"), Valid)) == FVector4f(Cue.Pail))
            continue;
        FX->SetWorldLocation(Cue.Float);
        FX->SetVariableVec4(TEXT("User.Reel"), Cue.Reel);
        FX->SetVariableVec4(TEXT("User.Haul"), Cue.Haul);
        FX->SetVariableVec4(TEXT("User.Pail"), Cue.Pail);
        FX->SetVariableInt(TEXT("User.Glint"), Cue.Glint);
        AdvanceBurst(FX, FX->IsActive() && Cue.Reel.X < Previous.X);
    }
}

static void SampleImpact(UNiagaraComponent *FX, float Age, float Angle, int Paint, int Seed)
{
    bool Valid = false;
    const float Previous = FX->IsActive() ? FX->GetVariableFloat(TEXT("User.ImpactAge"), Valid) : 0.f;
    if (Valid && Age == Previous)
    {
        // A held sample must not age the emitter. A new strike can start
        // at the same instant with a different direction, paint or seed.
        const float LastAngle = FX->GetVariableFloat(TEXT("User.ImpactAngle"), Valid);
        const int LastPaint = FX->GetVariableInt(TEXT("User.ImpactPaint"), Valid);
        const int LastSeed = FX->GetVariableInt(TEXT("User.ImpactSeed"), Valid);
        if (Angle == LastAngle && Paint == LastPaint && Seed == LastSeed)
            return;
    }
    FX->SetVariableFloat(TEXT("User.ImpactAge"), Age);
    FX->SetVariableFloat(TEXT("User.ImpactAngle"), Angle);
    FX->SetVariableInt(TEXT("User.ImpactPaint"), Paint);
    FX->SetVariableInt(TEXT("User.ImpactSeed"), Seed);
    AdvanceBurst(FX, Age < Previous);
}

void AMeadowHUD::SampleEmbers(bool Disperse, float Age)
{
    if (!Disperse || Age <= 0 || Age >= Dispersal)
    {
        if (Embers->IsActive())
            Embers->DeactivateImmediate();
        return;
    }
    bool Valid = false;
    const float Previous = Embers->IsActive() ? Embers->GetVariableFloat(TEXT("User.EmberAge"), Valid) : 0.f;
    if (Valid && Previous == Age)
        return;
    Embers->SetVariableFloat(TEXT("User.EmberAge"), Age);
    AdvanceBurst(Embers, Age < Previous);
}

// Dust and clods at the feet of a guardian. Each stir has a component of its own.
void AMeadowHUD::SampleEarth(FLinearColor Lit)
{
    EarthSmoke->SetVectorParameterValue(TEXT("Lit"), Lit);
    EarthSmoke->SetScalarParameterValue(TEXT("BreezeSeconds"), QuestPreferences::ReducedMotion() ? 0.f : float(Clock));
    for (int I = 0; I < Arrival::Weather::Room; ++I)
        SampleStir(EarthStirs[I], GuardianDust.All[I]);
}

void AMeadowHUD::SampleStir(UNiagaraComponent *FX, const Arrival::Stir &Stir)
{
    const double Age = Clock - Stir.At;
    if (Age < 0. || Age >= (Stir.Kind == Arrival::EStir::Seep ? 2.1 : Arrival::Weather::Lasts))
    {
        if (FX->IsActive())
            FX->DeactivateImmediate();
        return;
    }
    bool Valid = false;
    const float Previous = FX->IsActive() ? FX->GetVariableFloat(TEXT("User.EarthAge"), Valid) : -1.f;
    // The lens can move while the clock stands, and every puff faces it.
    const FVector Eye = RoadCamera->GetActorLocation() - Stir.Place;
    const FVector4 Cue(double(Stir.Kind), Stir.Power, Stir.Dust, Stir.Clods);
    const FVector4 Dye(Stir.Dye.R, Stir.Dye.G, Stir.Dye.B, Stir.Dye.A);
    // At the same replay time the slot can hold another strike on different soil.
    if (Valid && Previous == float(Age) && FX->GetComponentLocation() == Stir.Place &&
        FVector3f(FX->GetVariableVec3(TEXT("User.EarthEye"), Valid)) == FVector3f(Eye) &&
        FX->GetVariableInt(TEXT("User.EarthSeed"), Valid) == Stir.Seed &&
        FX->GetVariableFloat(TEXT("User.EarthBody"), Valid) == float(Stir.Body) &&
        FVector4f(FX->GetVariableVec4(TEXT("User.EarthCue"), Valid)) == FVector4f(Cue) &&
        FVector4f(FX->GetVariableVec4(TEXT("User.EarthDye"), Valid)) == FVector4f(Dye))
        return;
    FX->SetWorldLocation(Stir.Place);
    FX->SetVariableFloat(TEXT("User.EarthAge"), float(Age));
    FX->SetVariableFloat(TEXT("User.EarthBody"), float(Stir.Body));
    FX->SetVariableInt(TEXT("User.EarthSeed"), Stir.Seed);
    FX->SetVariableVec3(TEXT("User.EarthEye"), Eye);
    FX->SetVariableVec4(TEXT("User.EarthCue"), Cue);
    FX->SetVariableVec4(TEXT("User.EarthDye"), Dye);
    AdvanceBurst(FX, float(Age) < Previous);
}

#if WITH_EDITOR
// Exercise the generated bindings in the editor smoke test. A valid package
// can still have an unbound input, a bad dye index or a second spawn.
static bool ReadBurst(UNiagaraComponent *FX, TArray<FVector> &Positions, TArray<FVector> &Scale, TArray<int32> &Dye,
                      TArray<FQuat> *Rotations = nullptr, TArray<FLinearColor> *Colors = nullptr,
                      TArray<FVector4> *Dynamic = nullptr)
{
    auto *Cache = NewObject<UNiagaraSimCache>();
    FNiagaraSimCacheCreateParameters Args;
    Args.bAllowDataInterfaceCaching = false;
    if (!Cache->BeginWrite(Args, FX) || !Cache->WriteFrame(FX) || !Cache->EndWrite() ||
        Cache->GetEmitterNames().Num() != 1)
        return false;
    const FName Emitter = Cache->GetEmitterNames()[0];
    // SimCache appends to each output. Repeated reads must describe
    // only the current frame, including after a burst changes size.
    Positions.Reset();
    Scale.Reset();
    Dye.Reset();
    Cache->ReadPositionAttribute(Positions, TEXT("Position"), Emitter, false);
    Cache->ReadVectorAttribute(Scale, TEXT("Scale"), Emitter);
    Cache->ReadIntAttribute(Dye, TEXT("MeshIndex"), Emitter);
    if (Rotations)
    {
        Rotations->Reset();
        Cache->ReadQuatAttribute(*Rotations, TEXT("MeshOrientation"), Emitter, false);
    }
    if (Colors)
    {
        Colors->Reset();
        Cache->ReadColorAttribute(*Colors, TEXT("Color"), Emitter);
    }
    if (Dynamic)
    {
        Dynamic->Reset();
        Cache->ReadVector4Attribute(*Dynamic, TEXT("DynamicMaterialParameter"), Emitter);
    }
    return true;
}

static bool CheckImpacts(UNiagaraComponent *Hero, UNiagaraComponent *Foe)
{
    auto Check = [](UNiagaraComponent *FX, int Paint, float Age, int Count, TArray<FVector> &Positions)
    {
        SampleImpact(FX, Age, -.9f, Paint, 965);
        TArray<FVector> Scale;
        TArray<int32> Dye;
        if (!ReadBurst(FX, Positions, Scale, Dye))
            return false;
        if (Scale.Num() != 22 || Dye.Num() != 22 || Positions.Num() != 22)
        {
            UE_LOG(LogTemp, Error, TEXT("Impact paint %d at %.3f s expected 22 slots, got %d scales, %d dyes, %d positions"),
                   Paint, Age, Scale.Num(), Dye.Num(), Positions.Num());
            return false;
        }
        for (int I = 0; I < Scale.Num(); ++I)
        {
            if (Scale[I].ContainsNaN() || Positions[I].ContainsNaN() || (Scale[I].X > 0) != (I < Count))
                return false;
            if (I < Count && Dye[I] != (I % 4 == 0 ? 0 : Paint))
                return false;
        }
        return true;
    };
    TArray<FVector> First, Again, Other, End;
    const bool Ok = Check(Hero, 2, 0, 22, First) && Check(Foe, 3, 0, 15, Other) &&
                    Check(Hero, 2, 0, 22, Again) && First == Again &&
                    Check(Hero, 2, .239f, 0, End) && Check(Hero, 2, 0, 22, Again) && First == Again &&
                    Check(Hero, 1, 0, 15, Other);
    Hero->DeactivateImmediate();
    Foe->DeactivateImmediate();
    return Ok;
}

bool AMeadowHUD::CheckPollen()
{
    const FIntVector Field(1, 1, 0);
    auto Check = [&](float Seconds)
    {
        SampleWeather(Field, false, Seconds);
        TArray<FVector> Positions, Scale;
        TArray<int32> Dye;
        if (!ReadBurst(Pollen, Positions, Scale, Dye))
            return false;
        // Compare every center with the original scene stream and material wind.
        FRandomStream Stream(113);
        int Slot = 0;
        for (int I = 0; I < 91; ++I)
        {
            const FVector P(Stream.FRandRange(-182., 664.), Stream.FRandRange(-740., 740.), Stream.FRandRange(31., 371.));
            if (FMath::Abs(P.Y) < 210. && P.Z < 251.)
                continue;
            const double R = Stream.FRandRange(.31, 1.48);
            const double Drift = P.Y * .0037 + P.Z * .0031 + P.X * .0029;
            const double T = Seconds * .82 + Drift * 3.4, S = Seconds * .62 - Drift * 1.24;
            const FVector Lift(9 * sin(.4 * T), 26 * sin(S) + 9 * cos(.73 * T), 14 * sin(T) + 6 * cos(1.51 * S));
            if (!Positions.IsValidIndex(Slot) || !Scale.IsValidIndex(Slot) || !Dye.IsValidIndex(Slot) ||
                !Positions[Slot].Equals(P + Lift, .07) || !Scale[Slot].Equals(FVector(R), .001) || Dye[Slot] != 0)
            {
                UE_LOG(LogTemp, Error, TEXT("Unexpected pollen slot %d of %d at %.3f"), Slot, Positions.Num(), Seconds);
                return false;
            }
            ++Slot;
        }
        return Slot == Positions.Num() && Slot == Scale.Num() && Slot == Dye.Num();
    };
    auto Clear = [&](FIntVector Scene, bool Reduced = false)
    {
        SampleWeather(Scene, Reduced, 1.f);
        return !Pollen->IsActive();
    };
    if (!Check(0) || !Check(0))
        return false;
    Pollen->AdvanceSimulation(720, 1.f / 60);
    return Check(120) && Check(.5f) && Clear(Field, true) && Check(.5f) && Clear({1, 1, 1}) &&
           Check(3) && Clear({8, 1, 0}) && Check(4) && Clear({1, 2, 0}) && Check(0) && Clear({1, 1, 2});
}

bool AMeadowHUD::CheckDrift()
{
    using Layer = Meadow::DriftLayer;
    auto Check = [&](const Meadow::DriftCue &Cue, float Seconds)
    {
        const bool Sea = Cue.Layer == Layer::Reef, Crypt = Cue.Layer == Layer::Dungeon;
        const bool Loom = Cue.Layer == Layer::Loom, Flurry = Loom || Cue.Layer == Layer::Flurry;
        const bool Reach = Cue.Layer == Layer::Reach;
        const int Count = Reach ? Cue.ReachSlots.Num() : Flurry ? Cue.Shards + Cue.FirstCount + Cue.SecondCount :
                          Sea ? 259 : Crypt ? 64 : 192;
        SampleWeather(Sea ? FIntVector(8, 1, 0) : FIntVector(1, 2, Crypt ? 2 : 0), false, Seconds);
        TArray<FVector> Positions, Scale;
        TArray<int32> Dye;
        TArray<FLinearColor> Colors;
        TArray<FVector4> Dynamic;
        if (Pollen->IsActive() || !ReadBurst(RoadDrift, Positions, Scale, Dye, nullptr, &Colors, &Dynamic) ||
            Positions.Num() != Count || Scale.Num() != Count || Dye.Num() != Count || Colors.Num() != Count ||
            Dynamic.Num() != Count)
        {
            UE_LOG(LogTemp, Error, TEXT("Expected %d drift slots, got %d"), Count, Positions.Num());
            return false;
        }
        // Replay the original sequential stream independently of Niagara's
        // per-slot jumps. Hidden diamonds and glints still consume draws.
        FRandomStream Rng(Cue.Seed);
        int Slot = 0;
        const int Candidates = Reach ? 279 : Flurry ? Cue.FirstCount + Cue.SecondCount : 192;
        for (int I = Sea ? -67 : -Cue.Shards; I < Candidates; ++I)
        {
            const bool Bubble = Sea && I < 0;
            FVector P, Size;
            double Lean = 0;
            int Paint;
            bool Hidden;
            FLinearColor Color = FLinearColor::White;
            if (Reach)
            {
                P = FVector(Rng.FRandRange(562, 1512), Rng.FRandRange(-961, 961), Rng.FRandRange(-83, 457));
                if (FMath::Abs(P.Y) < 216.)
                    continue;
                if (!Cue.ReachSlots.IsValidIndex(Slot) || Cue.ReachSlots[Slot] != I)
                    return false;
                Size = FVector{2., Rng.FRandRange(2, 24), Rng.FRandRange(.6, 2.1)};
                Paint = I % 3 ? 7 : 8;
                Color = I % 3 ? Cue.First : Cue.Second;
                Hidden = false;
            }
            else if (Loom && I < 0)
            {
                P = Cue.Shuttle + FVector(0., Rng.FRandRange(9, 146), Rng.FRandRange(-116, 139));
                Size = FVector::OneVector;
                Hidden = false;
                Paint = 6;
                Color = Cue.ShardColor;
            }
            else if (Loom && I >= Cue.FirstCount)
            {
                P = FVector(Rng.FRandRange(227, 899), Rng.FRandRange(-811, 811), Rng.FRandRange(41, 462));
                const FVector Tip(0., Rng.FRandRange(-7, 9), Rng.FRandRange(4, 11));
                Hidden = FMath::Abs(P.Y) <= 293. && P.Z <= 276.;
                Size = FVector(1., 1.3, Tip.Z);
                Lean = Hidden ? 0. : Tip.Y;
                Paint = 5;
                Color = Cue.Second;
            }
            else if (Flurry)
            {
                P = FVector(Rng.FRandRange(-140, 1250), Rng.FRandRange(-820, 820), Rng.FRandRange(29, 449));
                Size = FVector(Rng.FRandRange(.57, 1.86));
                const int Local = I < Cue.FirstCount ? I : I - Cue.FirstCount;
                Hidden = FMath::Abs(P.Y) < 216. && P.Z < 256. && Local % 4;
                Paint = 4;
                Color = I < Cue.FirstCount ? Cue.First : Cue.Second;
            }
            else
            {
                P = Bubble ? FVector(Rng.FRandRange(75, 647), Rng.FRandRange(-714, 714), Rng.FRandRange(19, 482))
                           : FVector(Rng.FRandRange(-222, 735), Rng.FRandRange(-645, 645), Rng.FRandRange(4, 395));
                Size = FVector(Bubble ? Rng.FRandRange(1, 4) : Rng.FRandRange(.38, 1.68));
                if (Crypt && I % 3)
                    continue;
                Hidden = !Bubble && FMath::Abs(P.Y) < 223. && P.Z < 263.;
                Paint = Bubble ? 3 : Crypt ? 2 : Cue.Layer == Layer::Forest ? 1 : 0;
            }
            const double Phase = P.Y * .0037 + P.Z * .0031 + P.X * .0029;
            const double T = Seconds * .82 + Phase * 3.4, S = Seconds * .62 - Phase * 1.24;
            FVector Lift(9 * sin(.4 * T), 26 * sin(S) + 9 * cos(.73 * T), 14 * sin(T) + 6 * cos(1.51 * S));
            if (Sea)
                Lift *= FVector(1, 1.16, 1.87);
            // Compare the tilted ends with the original per-vertex wind.
            // The linear approximation varies most at the longest span.
            const auto &SlotData = Dynamic[Slot];
            if (Reach)
                for (int Side : {-1, 1})
                {
                    const double Delta = Side * Size.Y * .0037;
                    const double U = T + 3.4 * Delta, W = S - 1.24 * Delta;
                    const FVector End(9 * sin(.4 * U), 26 * sin(W) + 9 * cos(.73 * U), 14 * sin(U) + 6 * cos(1.51 * W));
                    if (!(Lift + FVector(SlotData.Y, SlotData.Z, SlotData.W) * Side).Equals(End, .8))
                        return false;
                }
            if (!Positions[Slot].Equals(P + Lift, .09) || !Scale[Slot].Equals(Hidden ? FVector::ZeroVector : Size, .001) ||
                (Reach ? SlotData.X != 0. : !SlotData.Equals(FVector4(Lean, 0., 0., 0.), .001)) ||
                Dye[Slot] != Paint || !Colors[Slot].Equals(Color, .001f))
            {
                UE_LOG(LogTemp, Error, TEXT("Drift slot %d at %.3f expected %s mesh %d %s, got %s mesh %d %s"),
                       Slot, Seconds, *(P + Lift).ToString(), Paint, *Color.ToString(),
                       *Positions[Slot].ToString(), Dye[Slot], *Colors[Slot].ToString());
                return false;
            }
            ++Slot;
        }
        return Slot == Count;
    };
    FRandomStream Corridor(-3521), Garden(281);
    const Meadow::DriftCue Cases[] = {
        Meadow::DriftCue::Reach(Corridor, 0x665e94, {0x7ce9f7, .89, 0, .94}),
        Meadow::DriftCue::Reach(Garden, 0x665e94, {0x7ce9f7, .89, 0, .94}),
        {Layer::Loom, -840, 88, 47, {1, .5f, .04f, 1.22f}, {1, .5f, .04f, 1.12f},
         71, {920, 544, 287}, {1, .7f, .12f, .76f}},
        {Layer::Loom, 621, 88, 47, {.2f, .3f, .4f, 1.22f}, {.2f, .3f, .4f, 1.12f}},
        {Layer::Forest, 1277}, {Layer::Cave, -332}, {Layer::Reef, 345},
        {Layer::Flurry, -157, 331, 66, {.6f, .5f, .4f, .59f}, {1, .24f, .03f, 1.54f}},
        {Layer::Flurry, 432, 88, 0, {.3f, .2f, .8f, 1.22f}},
        {Layer::Dungeon, 7519}, {Layer::Reef, -156}};
    for (const auto &Cue : Cases)
    {
        SetDrift(Cue);
        if (!Check(Cue, 0) || !Check(Cue, 0) || !Check(Cue, 120) || !Check(Cue, .5f))
            return false;
        SampleWeather({1, 2, 0}, true, .5f);
        if (RoadDrift->IsActive() || !Check(Cue, .5f))
            return false;
    }
    SetDrift({});
    SampleWeather({1, 1, 1}, false, 2);
    return !RoadDrift->IsActive() && !Pollen->IsActive();
}

// Niagara's sine is exact on x86. On ARM, UE 5.9 approximates it with an error
// of up to .0011 (VectorSin in UnrealMathNeon.h). It grows with the radius that
// the sine is multiplied by.
constexpr double SineError = PLATFORM_CPU_ARM_FAMILY ? .0011 : 0.;

bool AMeadowHUD::CheckGale()
{
    const FVector Origin(0., -65100., 0.);
    const FQuat Facing = FRotator(-14., 0., 0.).Quaternion();
    TArray<FVector> Points, Scale;
    TArray<int32> Meshes;
    TArray<FQuat> Turns;
    TArray<FLinearColor> Colors;
    TArray<FVector4> Params;
    auto Read = [&](UNiagaraComponent *FX, int Count)
    {
        if (!ReadBurst(FX, Points, Scale, Meshes, &Turns, &Colors, &Params) || Points.Num() != Count ||
            Scale.Num() != Count || Meshes.Num() != Count || Turns.Num() != Count ||
            Colors.Num() != Count || Params.Num() != Count)
            return false;
        for (int I = 0; I < Count; ++I)
            if (Meshes[I] || Points[I].ContainsNaN() || Scale[I].ContainsNaN() || !Turns[I].IsNormalized() ||
                !FMath::IsFinite(Colors[I].R) || !FMath::IsFinite(Params[I].X))
                return false;
        return true;
    };
    // Check the first throw against the actual wave mesh, including
    // the projected direction of travel through a hold and a rewind.
    FRandomStream Foam(467);
    const double Phase = Foam.FRand(), Rate = Foam.FRandRange(.62, 1.1), Along = Foam.FRandRange(-300, 290);
    const double Height = Foam.FRandRange(.1, 1.2), Late = Foam.FRand();
    const double Carry = Foam.FRandRange(-110, 110), Side = Foam.FRandRange(-120, 60), Out = Foam.FRandRange(-90, 40);
    for (double Age : {0., 1.056, 1.056, 256.25, .3})
    {
        const FGaleSwell Sea{Age, 19., -415., 1.3, 6, -132., .9};
        SampleGale(Origin, &Sea, Facing, FLinearColor(.5f, .42f, .42f));
        if (!Read(Whitecaps, 460))
            return false;
        const double U = FMath::Frac(Phase + Age * Rate);
        auto At = [&](double T)
        {
            const double X = Sea.Aside + Side + Out * T, Y = Sea.Center + 50. + Along + Carry * T;
            return FVector(X, Y, Sea.Tide(X, Y) + 4. * T * (1. - T) * (14. + Sea.Leap * 215.) * Height);
        };
        const FVector Projected = FVector::VectorPlaneProject(At(U + .02) - At(U), Facing.GetAxisX());
        const double Drop = (6. + 27. * U) * (.5 + .9 * Late);
        const double Opacity = FMath::Min(1., U * 12.) * (1. - U * U);
        if (!Points[0].Equals(At(U), .04 + 68. * SineError) ||
            !Turns[0].GetAxisZ().Equals(Projected.GetSafeNormal(), .01 + 160. * SineError) ||
            !Scale[0].Equals(FVector(1., Drop, Drop * 1.5), .003) ||
            !FMath::IsNearlyEqual(Params[0].X, Opacity, .001) || !FMath::IsNearlyEqual(Params[0].Y, 9. * Late, .001) ||
            Params[1].Y < 16. || !FMath::IsNearlyEqual(double(Colors[0].R), .5 * (.6 + .5 * Late), .003))
            return false;
    }
    // Rain alone, both on a miss, spray alone at dawn, then exit.
    FGaleSwell Sea{1.056, 13., -374., 0., 1};
    SampleGale(Origin, &Sea, Facing);
    if (Whitecaps->IsActive() || !Read(GaleRain, 304))
        return false;
    FRandomStream Rain(442);
    for (int I = 0; I < 304; ++I)
    {
        const double X = Rain.FRandRange(-747, 427), Speed = Rain.FRandRange(.81, 1.11);
        const double F = FMath::Frac(Sea.T * Speed + Rain.FRand());
        const FVector P(X, Rain.FRandRange(-1301, 852) + 376. * F, 770. - 846. * F);
        const double Length = Rain.FRandRange(11, 40);
        const auto Color = Meadow::Finish(I % 7 ? 0x315770 : 0x7a94ac).Color.ToFColor(false).ReinterpretAsLinear();
        if (!Points[I].Equals(P, .005) || !FMath::IsNearlyEqual(Scale[I].Z, P.Z < 0. ? 0. : Length, .001) ||
            !FMath::IsNearlyEqual(Params[I].X, -.45 * Scale[I].Z, .001) || !FMath::IsNearlyEqual(Colors[I].R, Color.R, .001f))
            return false;
    }
    Sea.Chapter = 0;
    SampleGale(Origin, &Sea, Facing);
    if (!Read(Whitecaps, 460) || !Read(GaleRain, 304))
        return false;
    Sea.Chapter = 8;
    SampleGale(Origin, &Sea, Facing);
    if (!Read(Whitecaps, 460) || GaleRain->IsActive())
        return false;
    SampleGale(Origin, nullptr);
    return !Whitecaps->IsActive() && !GaleRain->IsActive();
}

bool AMeadowHUD::CheckDeepGateway()
{
    const FVector Origin(0., 120000., -22000.);
    TArray<FVector> Points, Scale;
    TArray<int32> Meshes;
    TArray<FLinearColor> Colors;
    auto Read = [&](const FDeepGateway &Cue, int Count)
    {
        SampleDeepGateway(Origin, Cue);
        if (!ReadBurst(ShaftGate, Points, Scale, Meshes, nullptr, &Colors) || Points.Num() != Count ||
            Scale.Num() != Count || Meshes.Num() != Count || Colors.Num() != Count)
            return false;
        for (int I = 0; I < Count; ++I)
            if (Meshes[I] || Points[I].ContainsNaN() || Scale[I].ContainsNaN() || !FMath::IsFinite(Colors[I].R))
                return false;
        return true;
    };
    // Keep the leader's place when the squad is empty. Hold and rewind
    // the report without advancing the scene clock or adding particles.
    for (double Age : {1., 3.1, 3.1, 4., 3.1, 1.})
    {
        FDeepGateway Cue;
        Cue.Report = Age;
        Cue.Inward = .75;
        Cue.Add(FVector(-500., 60., 10.), 0., 0xffc4ee, Age == 3.1 ? 1. : 0.);
        if (!Read(Cue, 104) ||
            !FMath::IsNearlyEqual(Points[0].X, -150. * FMath::Frac(.34 * Age), .02) ||
            !FMath::IsNearlyEqual(Points[40].X, -500. * (1. - FMath::Frac(1.3 * Age)), .02) ||
            (Scale[40].Y > 0.) != (Age == 3.1) || (Colors[40].R > 0.) != (Age == 3.1))
            return false;
    }
    {
        FDeepGateway Cue;
        Cue.Report = 1.;
        Cue.Add(FVector::ZeroVector, 0., 0xffc4ee, 0.);
        Cue.Add(FVector(-62., 272., 0.), 1., 0xffffff);
        if (!Read(Cue, 113) || !FMath::IsNearlyEqual(Points[104].Y, 272. * (1. - .29), .02))
            return false;
    }
    // A missing stone must not shift the phase of the next one. Check
    // the stars with and without wind, even after two weeks of play.
    for (double Seconds : {3.25, 1209603.25, 3.25})
    {
        FDeepGateway Cue;
        Cue.Seconds = Seconds;
        Cue.Add(FVector(-62., 272., 0.), 0., 0xffffff);
        Cue.Add(FVector(-62., -272., 0.), 3., 0xffffff, .5);
        if (!Read(Cue, 18))
            return false;
        const double Life = FMath::Frac(.16 * Seconds + 3. * .29);
        if (!FMath::IsNearlyEqual(Points[9].Z, -26. * sin(Life * 5. + Seconds * .8 + 3.), .02 + 26. * SineError) ||
            !FMath::IsNearlyEqual(double(Colors[9].R), 1.2 * sin(Life * UE_DOUBLE_PI), .001 + 1.2 * SineError))
            return false;
        Cue.Stars = 1.;
        for (double Wind : {1., 0., 1.})
        {
            Cue.Wind = Wind;
            if (!Read(Cue, Wind > 0. ? 134 : 78) ||
                !FMath::IsNearlyEqual(Points[18].Z, 226. * sqrt(.5 / 60.) * sin(Seconds * .02), .02 + 21. * SineError) ||
                !FMath::IsNearlyEqual(double(Colors[24].R), 1.6 + 1.2 * sin(Seconds * (1.1 + 6. * .13) + 6.), .001 + 1.2 * SineError) ||
                (Wind > 0. && (!FMath::IsNearlyEqual(Points[78].X, -820. * FMath::Frac(Seconds * .22), .04) ||
                              !FMath::IsNearlyEqual(Scale[78].Z, 2.6, .001))))
                return false;
        }
    }
    SampleDeepGateway(Origin, {});
    return !ShaftGate->IsActive();
}

bool AMeadowHUD::CheckDeepBreak()
{
    const FVector Origin(0., 120000., -22000.);
    TArray<FVector> Points, Scale;
    TArray<int32> Meshes;
    TArray<FLinearColor> Colors;
    auto Mismatch = [&](const TCHAR *Case, double Time, int Slot)
    {
        UE_LOG(LogTemp, Error, TEXT("Deep %s at %.3f, slot %d: %s scale %s color %s"),
               Case, Time, Slot, *Points[Slot].ToString(), *Scale[Slot].ToString(), *Colors[Slot].ToString());
        return false;
    };
    auto Read = [&](UNiagaraComponent *FX, int Count)
    {
        if (!ReadBurst(FX, Points, Scale, Meshes, nullptr, &Colors) || Points.Num() != Count ||
            Scale.Num() != Count || Meshes.Num() != Count || Colors.Num() != Count)
        {
            UE_LOG(LogTemp, Error, TEXT("Deep burst expected %d slots, read %d positions, %d scales, %d meshes, %d colors"),
                   Count, Points.Num(), Scale.Num(), Meshes.Num(), Colors.Num());
            return false;
        }
        for (int I = 0; I < Count; ++I)
            if (Meshes[I] || Points[I].ContainsNaN() || Scale[I].ContainsNaN() || !FMath::IsFinite(Colors[I].R))
                return Mismatch(TEXT("invalid particle"), Count, I);
        return true;
    };
    // Flow, first contact, staggered births and extinction. Rewind
    // through the same sequence without accumulating a second burst.
    for (double Age : {-.5, 0., .25, .25, 1.6, 2.15, .25, -.5})
    {
        const FDeepBreak Cue{FVector4(-120., 0., -100., Age), FVector4(80., 220., 80., Age < 0. ? .8 : 0.),
                             FVector4(190., 310., 30., .5), FLinearColor(.6f, .4f, .2f)};
        SampleDeepBreak(Origin, &Cue);
        if (!Read(ShaftBreak, 164))
            return false;
        for (int I = 0; I < 164; ++I)
        {
            const double Life = Age - .8 * FMath::Frac(.5698402910 * (I - 40));
            const bool Live = I < 40 ? Age < 0. : I < 130 ? Life > 0. && Life <= 1.3 : Age > 0.;
            if ((Scale[I].Y > 0.) != Live || (Scale[I].Z > 0.) != Live || (!Live && !Colors[I].IsAlmostBlack()))
                return Mismatch(TEXT("lifetime"), Age, I);
        }
        if (Age < 0. && (!FMath::IsNearlyEqual(Points[0].Z, 92., .01 + 70. * SineError) ||
                         !FMath::IsNearlyEqual(Colors[0].R, 1.36f, .003f)))
            return Mismatch(TEXT("transfer"), Age, 0);
        if (Age == .25 && (!FMath::IsNearlyEqual(Points[40].Z, -60. + 90. * Age, .01) ||
                           !FMath::IsNearlyEqual(Points[130].Y, 170. * Age, .01) ||
                           !FMath::IsNearlyEqual(double(Colors[130].G), .08 * (1. - Age / 2.2), .001)))
            return Mismatch(TEXT("embers and dust"), Age, 130);
    }
    SampleDeepBreak(Origin, nullptr);
    // The root can go dark with all six cores still answering at camp.
    for (int Count : {0, 1, 6, -6, 1, 0})
    {
        FDeepRise Cue;
        Cue.Arc = FVector2D(.75, 420. * 2. * UE_DOUBLE_PI / 760.);
        Cue.Add(FVector(190., 62., 300.), .5, 0xffffff, Count < 0 ? 0. : 2.);
        for (int I = 0; I < FMath::Abs(Count); ++I)
            Cue.Add(FVector(100., 110., I * 60.), 3. - .4 * I, 0xffffff, .5);
        SampleDeepRise(Origin, Cue);
        if (!Read(ShaftRise, 26 + 12 * FMath::Abs(Count)))
            return false;
        for (int I = 0; I < Points.Num(); ++I)
            if ((Scale[I].Y > 0.) != (I >= 26 || Count >= 0))
                return Mismatch(TEXT("root visibility"), Count, I);
        if (!Points[0].Equals(FVector(190. + 20. * sin(.75 - Cue.Arc.Y * .35 + .6),
                                     62. + 34. * sin(.75 - Cue.Arc.Y * .35 + 2.1) + 24. + 130. * .35,
                                     300. - 420. * .35), .02 + 105. * SineError))
            return Mismatch(TEXT("root"), Count, 0);
        for (int I = 0; I < FMath::Abs(Count); ++I)
        {
            const double Life = .23 * (3. - .4 * I);
            if (!FMath::IsNearlyEqual(Points[26 + 12 * I].Z, I * 60. + 30. + 420. * Life + 30. * sin(I), .02 + 30. * SineError) ||
                !FMath::IsNearlyEqual(double(Colors[26 + 12 * I].R), 1.1 * sin(Life * UE_DOUBLE_PI), .003))
                return Mismatch(TEXT("answer"), Count, 26 + 12 * I);
        }
    }
    SampleDeepRise(Origin, {});
    return !ShaftBreak->IsActive() && !ShaftRise->IsActive();
}

bool AMeadowHUD::CheckDeepEvents()
{
    const FVector Origin(0., 120000., -15200.);
    // Hold, let the chips fall, rewind, suppress them, then cut to a build.
    // Two promotions overlap the landing and finish separately.
    auto Check = [&](int Landing, double Age, int Hands)
    {
        FDeepEvents Cue;
        Cue.Landing = Landing;
        if (Landing)
            Cue.Add(FVector(30., 0., -240.), Age, 0xffffff, Age > 0. ? 1. : 0.);
        for (int I = 0; I < Hands; ++I)
            Cue.Add(FVector(0., I * 90., -180.), Age + I * .1, 0xffd98a, .5);
        SampleDeepEvents(Origin, Cue);
        TArray<FVector> Points, Scale;
        TArray<int32> Meshes;
        TArray<FLinearColor> Colors;
        const int Count = Landing + 24 * Hands;
        if (!ReadBurst(ShaftEvents, Points, Scale, Meshes, nullptr, &Colors) ||
            Points.Num() != Count || Scale.Num() != Count || Meshes.Num() != Count || Colors.Num() != Count)
            return false;
        for (int I = 0; I < Count; ++I)
        {
            const bool Visible = I < 56 || I >= Landing || Age < 1.;
            if (Meshes[I] != 0 || Points[I].ContainsNaN() || !FMath::IsFinite(Colors[I].R) || Scale[I].ContainsNaN() ||
                (Scale[I].Y > 0.) != Visible || (Scale[I].Z > 0.) != Visible)
                return false;
        }
        if (Age == 0.)
        {
            for (const auto &Tint : Colors)
                if (!Tint.IsAlmostBlack())
                    return false;
        }
        else if (Landing == 14)
        {
            if (!Points[0].Equals(FVector(30., -6.5 * (24. + 34. * Age), -240. + 30. * Age), .01) ||
                !FMath::IsNearlyEqual(Colors[0].R, .2f, .001f))
                return false;
        }
        else if (Landing)
        {
            if (!FMath::IsNearlyEqual(Points[0].Z, -248. + 12. * sqrt(Age), .01) ||
                !FMath::IsNearlyEqual(double(Colors[0].R), .03 * FMath::Square(1. - Age / 2.45), .001) ||
                (Landing == 82 && !FMath::IsNearlyEqual(Points[56].Z, -240. + 275. * Age - 490. * Age * Age, .01)))
                return false;
        }
        for (int I = 0; I < Hands; ++I)
        {
            const int Slot = Landing + 24 * I;
            const double Life = FMath::Frac(.7 * (Age + I * .1));
            if (!FMath::IsNearlyEqual(Points[Slot].Z, -172. + 240. * Life, .01) ||
                !FMath::IsNearlyEqual(double(Colors[Slot].R), 1.2 * sin(Life * UE_DOUBLE_PI), .001 + 1.2 * SineError))
                return false;
        }
        return true;
    };
    if (!Check(82, 0., 0) || !Check(82, .25, 0) || !Check(82, .25, 0) || !Check(82, 1., 0) ||
        !Check(82, .1, 0) || !Check(56, 0., 0) || !Check(56, .1, 0) || !Check(14, 0., 0) ||
        !Check(14, .1, 0) || !Check(14, .25, 2) || !Check(0, .5, 2) || !Check(0, .75, 1))
        return false;
    SampleDeepEvents(Origin, {});
    return !ShaftEvents->IsActive();
}

bool AMeadowHUD::CheckDeepAir()
{
    // Exercise actual renderer slots at camp, in the Reach, on replay
    // and after a period with Reduce Motion enabled.
    FDeepAir Cue;
    const FQuat Turn = FRotator(0., -12., 0.).Quaternion();
    for (double Time : {0., 1.25, 1209600.25, .25, .25, 3.})
    {
        const bool Camp = Time < 1., Leaking = Time > 0.;
        Cue.Seconds = Cue.Draft = Time;
        Cue.Origin = FVector(0, 120000, Camp ? 180 : -9610);
        Cue.Dust = FVector4(.75, .4, .2, Camp ? 1. : -1.);
        Cue.Fire = FVector4(-50, -372, -168, Camp ? 1. : 0.);
        Cue.Facing = Turn;
        Cue.Seal = FVector4(30, 0, -320, Leaking ? 1.6 : 0.);
        Cue.Tint = FVector4(.8, .2, .4, 0.);
        SampleDeepAir(&Cue);
        TArray<FVector> Points, Scale;
        TArray<int32> Meshes;
        TArray<FQuat> Turns;
        TArray<FLinearColor> Colors;
        TArray<FVector4> Parameters;
        if (!ReadBurst(ShaftAir, Points, Scale, Meshes, &Turns, &Colors, &Parameters) ||
            Points.Num() != 96 || Scale.Num() != 96 || Meshes.Num() != 96 ||
            Turns.Num() != 96 || Colors.Num() != 96 || Parameters.Num() != 96)
            return false;
        for (int I = 0; I < 96; ++I)
        {
            const bool Live = I < 64 || (I < 80 ? Leaking : Camp);
            if (Points[I].ContainsNaN() || Scale[I].ContainsNaN() || Meshes[I] != int(I >= 91) ||
                (Scale[I].Y > 0.) != Live || (Scale[I].Z > 0.) != Live ||
                !Turns[I].Equals(I < 80 ? FQuat::Identity : Turn, .001))
                return false;
        }
        const double Life = FMath::Frac(Time * .019), Wave = sin(Life * UE_DOUBLE_PI);
        const double U = FMath::Frac(.4 + Time * .27);
        if (!Points[0].Equals(FVector(-330, -900 + 30 * sin(Time * .4), Cue.Dust.W * (Life - .5) * 860), .05 + 30 * SineError) ||
            !FMath::IsNearlyEqual(double(Colors[0].R), .75 * Wave, .002) ||
            !FMath::IsNearlyEqual(Points[64].Z, -310. + 170. * FMath::Frac(Time * .16), .01) ||
            !FMath::IsNearlyEqual(Points[80].Z, -136. + 106. * FMath::Frac(Time * .47), .01) ||
            !FMath::IsNearlyEqual(Points[93].Z, -96. + 206. * U, .01) ||
            !FMath::IsNearlyEqual(Parameters[93].X, .13 * sin(U * UE_DOUBLE_PI), .001) || Colors[93].R != 2.f)
            return false;
        if (Time == 1.25)
        {
            SampleDeepAir(nullptr);
            if (ShaftAir->IsActive())
                return false;
        }
    }
    SampleDeepAir(nullptr);
    return !ShaftAir->IsActive();
}

bool AMeadowHUD::CheckVents()
{
    using namespace Meadow;
    using Kind = Hearth::Vent::EKind;
    // Compare Niagara's actual corners, opacity and paint with the held
    // scene cards, including an upgrade and a seek across random pages.
    const Hearth::Vent Fixtures[] = {{Kind::Smoke, {-11, 3, 83}, 5.4}, {Kind::Steam, {6, -34, 13}, 5.},
                                     {Kind::Fire, {21, 0, 28}, 9.}, {Kind::Forge, {-1, 0, 16}, 11.}};
    auto *Card = NewObject<UProceduralMeshComponent>();
    for (double Time : {0., .19, 31., 31., 7200.25, .04})
    {
        const bool Calm = Time == .04;
        const FQuat Facing = FRotator(-Hearth::Angle, Calm ? 33. : 0., 0.).Quaternion();
        const FTransform Place(FQuat::Identity, V(-160, 108, 0), V(1, 1, Time == .19 ? .72 : 1.));
        const double Fade = Time == .19 ? .45 : 1.;
        TArray<Hearth::VentCue> Sources;
        const int Count = Time == 0. ? 1 : 4;
        for (int I = 0; I < Count; ++I)
            Sources.Emplace(Fixtures[I], Place, Calm && I >= 2 ? 0. : Time, Fade);
        SampleVents(Sources, Facing);
        TArray<V> Points, Scale;
        TArray<int32> Meshes;
        TArray<FQuat> Turns;
        TArray<FLinearColor> Colors;
        TArray<FVector4> Parameters;
        const int N = Count * 28;
        if (!ReadBurst(HomeAir, Points, Scale, Meshes, &Turns, &Colors, &Parameters) ||
            Points.Num() != N || Scale.Num() != N || Meshes.Num() != N || Turns.Num() != N ||
            Colors.Num() != N || Parameters.Num() != N)
            return false;
        for (int I = 0; I < Count; ++I)
        {
            const bool Spark = I >= 2;
            Mesh Smoke(false), Light(false);
            Hearth::Exhale(Smoke, Light, Fixtures[I], Place, Sources[I].Clock, Facing.GetAxisY(), Facing.GetAxisZ(), Fade);
            (Spark ? Light : Smoke).Apply(Card, nullptr);
            const auto *Section = Card->GetProcMeshSection(0);
            if (!Section || Section->ProcVertexBuffer.Num() % 4 != 0)
                return false;
            const auto &Vertices = Section->ProcVertexBuffer;
            const int Live = Vertices.Num() / 4 - int(Spark); // exclude the fixed fire glow
            if (Live <= 0 || Live > 28)
                return false;
            for (int J = 0; J < 28; ++J)
            {
                const int K = I * 28 + J;
                if (J >= Live)
                {
                    if (Scale[K].Y != 0. || Scale[K].Z != 0.)
                        return false;
                    continue;
                }
                const V U = Turns[K].GetAxisY() * Scale[K].Y, W = Turns[K].GetAxisZ() * Scale[K].Z;
                const auto &A = Vertices[J * 4];
                const FLinearColor Tint = A.Color.ReinterpretAsLinear();
                const FVector4 Gain(A.UV1.X, Tint.R, Tint.G, Tint.B);
                const bool Painted = Spark ? V(Colors[K]).Equals(V(Tint) * A.UV1.X, .001)
                                           : Parameters[K].Equals(Gain, .004) &&
                                             FMath::IsNearlyEqual(double(Colors[K].R), A.UV1.Y, .001);
                if (!Painted || Meshes[K] != int(Spark) ||
                    !(Points[K] - U - W).Equals(A.Position, .1) ||
                    !(Points[K] + U - W).Equals(Vertices[J * 4 + 1].Position, .1) ||
                    !(Points[K] + U + W).Equals(Vertices[J * 4 + 3].Position, .1))
                {
                    UE_LOG(LogTemp, Error, TEXT("Haven vent %d slot %d at %.3f got %s expected %s tint %s gain %s"),
                           I, J, Time, *(Points[K] - U - W).ToString(), *A.Position.ToString(),
                           *Colors[K].ToString(), *Parameters[K].ToString());
                    return false;
                }
            }
        }
    }
    SampleVents({}, FQuat::Identity);
    return !HomeAir->IsActive() && HomePages.IsEmpty();
}

bool AMeadowHUD::CheckShoreLights()
{
    using namespace Meadow;
    TGuardValue<int64> Restore(ShoreFrame, -1);
    for (const TCHAR *Spot : {TEXT("Whispering Falls"), TEXT("Moonlit Bay"), TEXT("Misty Pond")})
    {
        Mesh Ground(false), Vista(false), Mist(false);
        const auto Cue = Backdrop(Ground, Vista, Mist, 10, 1, true, false, 0, Spot);
        const int Count = FString(Spot) == TEXT("Whispering Falls") ? 309 : 61;
        SetDrift(Cue);
        ShoreFrame = -1;
        SampleShore(Spot, 0, true);
        if (ShoreFrame != -1 || FishingWater->GetNumSections() || FishingWater->IsVisible() || ShoreLights->IsActive())
        {
            UE_LOG(LogTemp, Error, TEXT("Shore %s built or displayed the disabled fishing surface"), Spot);
            return false;
        }
        for (int Frame : {0, 0, 3600, 7681, 15})
        {
            SampleShore(Spot, Frame, false);
            const auto *Water = FishingWater->GetProcMeshSection(0);
            if (ShoreFrame != Frame || !FishingWater->IsVisible() || !Water || Water->ProcIndexBuffer.IsEmpty())
                return false;
            TArray<V> Points, Scale;
            TArray<int32> Indices;
            TArray<FQuat> Turns;
            TArray<FLinearColor> Colors;
            TArray<FVector4> Lean;
            if (!ReadBurst(ShoreLights, Points, Scale, Indices, &Turns, &Colors, &Lean) ||
                Points.Num() != Count || Scale.Num() != Count || Indices.Num() != Count ||
                Turns.Num() != Count || Colors.Num() != Count || Lean.Num() != Count)
                return false;
            const double Time = Frame / 30.;
            for (int I = 0; I < Count; ++I)
            {
                const bool Streak = I >= 61 && (I - 61) % 62 < 29;
                bool Match = Indices[I] == int32(Streak);
                if (I < 61)
                {
                    const double Phase = 1.514 * I + .64 * Time;
                    const V P(822 + 422 * cos(7. * I), 827 * sin(5.11 * I) + 21 * cos(Phase),
                              145 + 129 * sin(I) + 21 * sin(Phase));
                    const bool Hidden = P.Y > -240. && P.Y < 360. && P.Z < 254.;
                    // The widest swing combines 827 cm across the bank with 21 cm of drift.
                    Match &= Points[I].Equals(P, .05 + (827. + 21.) * SineError) && Colors[I].Equals(Cue.Firefly, .001f) &&
                             Scale[I].Equals(V(Hidden ? 0. : 1.03 + .71 * sin(Phase * 2.46)), .001);
                }
                else
                {
                    Match &= Colors[I].Equals(Streak ? FallingWater : BasinFoam, .001f) &&
                             Country::CheckCascade(I - 61, Time, Points[I], Scale[I], Turns[I], Lean[I]);
                }
                if (!Match)
                {
                    UE_LOG(LogTemp, Error, TEXT("Shore %s frame %d slot %d at %s, scale %s"),
                           Spot, Frame, I, *Points[I].ToString(), *Scale[I].ToString());
                    return false;
                }
            }
        }
        // A held frame needs its lights back. A moving clock needs one fresh
        // surface when motion returns. Never advance the mesh while hidden.
        for (int Frame : {15, 16})
        {
            SampleShore(Spot, Frame, true);
            if (ShoreFrame != 15 || FishingWater->IsVisible() || ShoreLights->IsActive())
                return false;
            SampleShore(Spot, Frame, false);
            const auto *Water = FishingWater->GetProcMeshSection(0);
            if (ShoreFrame != Frame || !FishingWater->IsVisible() || !ShoreLights->IsActive() ||
                !Water || Water->ProcIndexBuffer.IsEmpty())
                return false;
        }
        FishingWater->ClearAllMeshSections();
    }
    SetDrift({});
    return !ShoreLights->IsActive();
}

bool AMeadowHUD::CheckFlock()
{
    using namespace Meadow;
    for (const int Zone : {8, 9, 22, 24})
    {
        Mesh Ground(false), Vista(false), Mist(false);
        const auto Cue = Backdrop(Ground, Vista, Mist, Zone, 1, false, false, 0, FString());
        const FIntVector Place(Zone, 1, 0);
        SetDrift(Cue);
        if (Zone == 24)
        {
            SampleWeather(Place, false, .5f);
            return !DistantFlock->IsActive() && !RoadDrift->IsActive();
        }
        const int Count = Zone == 8 ? 28 : Zone == 9 ? 7 : 15;
        for (float Seconds : {0.f, 0.f, 120.f, .5f})
        {
            SampleWeather(Place, false, Seconds);
            TArray<V> Positions, Scale;
            TArray<int32> Indices;
            TArray<FQuat> Turns;
            if (!RoadDrift->IsActive() || !ReadBurst(DistantFlock, Positions, Scale, Indices, &Turns) ||
                Positions.Num() != Count || Scale.Num() != Count || Turns.Num() != Count || Indices.Num() != Count)
                return false;
            FRandomStream Stream(Cue.Flock.FirstSeed);
            for (int I = 0; I < Count; ++I)
            {
                V P;
                int Index = 0;
                double Size = 1., Angle = 0.;
                if (Zone == 8)
                {
                    if (I == 14)
                        Stream.Initialize(Cue.Flock.SecondSeed);
                    Index = I < 14 ? 1 : 2;
                    P = V(Stream.FRandRange(810, 1066), (I < 14 ? -1 : 1) * Stream.FRandRange(53, 539),
                          Stream.FRandRange(221, 367));
                    Size = Stream.FRandRange(6, 19);
                }
                else if (Zone == 9)
                    P = V(Stream.FRandRange(1250, 1683), Stream.FRandRange(-236, 289), Stream.FRandRange(243, 347));
                else
                {
                    Index = 3 + I % 5;
                    Angle = UE_DOUBLE_TWO_PI * I / 15.;
                    P = V(967. + 28. * sin(3. * Angle), 134. * cos(Angle), 378. + 101. * sin(Angle));
                }
                auto Moved = [&](V Point)
                {
                    const double Phase = Point.Y * .0037 + Point.Z * .0031 + Point.X * .0029;
                    const double T = (Seconds + Gusts) * .82 + Phase * 3.4, S = (Seconds + Gusts) * .62 - Phase * 1.24;
                    const V Lift(9 * sin(.4 * T), 26 * sin(S) + 9 * cos(.73 * T), 14 * sin(T) + 6 * cos(1.51 * S));
                    return Point + (Zone == 8 ? Lift * V(1., 1.16, 1.87) : Lift);
                };
                // A short chord through the original current gives the projected tangent.
                const V Axis(0., cos(Angle), sin(Angle));
                const V Span = (Moved(P + Axis) - Moved(P - Axis)) * (.5 * Size);
                const V Along = Turns[I].GetAxisY() * Scale[I].Y;
                // The pages form a ring of 134 by 101. A turn takes a sine and a cosine.
                const double Ring = Zone == 22 ? 134. : 0.;
                if (!Positions[I].Equals(Moved(P), .1 + Ring * SineError) || Indices[I] != Index || Scale[I].Z <= 0. ||
                    !Along.Equals(V(0., Span.Y, Span.Z), .03 + 2. * Size * SineError) || !FMath::IsNearlyEqual(Scale[I].X, Size, .001))
                {
                    UE_LOG(LogTemp, Error, TEXT("Flock %d slot %d at %.2f expected %s along %s, got %s along %s"),
                           Zone, I, Seconds, *Moved(P).ToString(), *Span.ToString(), *Positions[I].ToString(), *Along.ToString());
                    return false;
                }
            }
        }
        SampleWeather(Place, true, .5f);
        if (DistantFlock->IsActive() || RoadDrift->IsActive())
            return false;
        SampleWeather(Place, false, .5f);
        if (!DistantFlock->IsActive())
            return false;
    }
    return false;
}

bool AMeadowHUD::CheckCrystals()
{
    using namespace Meadow;
    struct Site { int Zone, Sub, Count; CrystalCut Cut; };
    const Site Sites[] = {{11, 1, 56, CrystalCut::Expanse}, {15, 3, 30, CrystalCut::Mirror},
                          {26, 1, 56, CrystalCut::Reach}, {26, 4, 56, CrystalCut::Reach},
                          {27, 4, 51, CrystalCut::Root}, {30, 3, 56, CrystalCut::Wound},
                          {42, 3, 56, CrystalCut::Unravel}};
    for (const Site &SiteData : Sites)
    {
        Mesh Ground(false), Vista(false), Dust(false), Mist(false);
        DriftCue Cue;
        const auto &Field = Cue.Crystals;
        if (!Country::Build(Ground, Vista, Dust, Mist, SiteData.Zone, SiteData.Sub, &Cue) ||
            Dust.FirstVertex() || Field.Count != SiteData.Count || Field.Cut != SiteData.Cut)
            return false;
        SetDrift(Cue);
        const FIntVector Place(SiteData.Zone, SiteData.Sub, 0);
        for (float Seconds : {0.f, 0.f, 120.f, .5f})
        {
            SampleWeather(Place, false, Seconds);
            TArray<V> Positions, Scale;
            TArray<int32> Dye;
            TArray<FQuat> Turns;
            if (!ReadBurst(FloatingCrystals, Positions, Scale, Dye, &Turns) || Positions.Num() != Field.Count ||
                Scale.Num() != Field.Count || Turns.Num() != Field.Count || Dye.Num() != Field.Count)
                return false;
            auto Moved = [&](V P)
            {
                const double Phase = P.Y * .0037 + P.Z * .0031 + P.X * .0029;
                const double T = (Seconds + Gusts) * .82 + Phase * 3.4, S = (Seconds + Gusts) * .62 - Phase * 1.24;
                return P + V(9 * sin(.4 * T), 26 * sin(S) + 9 * cos(.73 * T), 14 * sin(T) + 6 * cos(1.51 * S));
            };
            const bool Mirror = Field.Cut == CrystalCut::Mirror, Root = Field.Cut == CrystalCut::Root;
            const int Pieces = Root ? 51 : Mirror ? 15 : 7;
            if (Field.Sources.Num() * Pieces != Field.Count * 2)
                return false;
            int Slot = 0;
            for (int B = 0; B < Field.Sources.Num(); B += 2)
            {
                const auto Source = Field.Sources[B], Seed = Field.Sources[B + 1];
                FRandomStream Rng(int32(uint32(Seed.X) | (uint32(Seed.Y) << 16)));
                auto Pick = [&](double L, double H) { return FMath::Lerp(L, H, double(Rng.FRand())); };
                for (int I = 0; I < Pieces; ++I, ++Slot)
                {
                    V P, Tip;
                    double Radius;
                    if (Root)
                    {
                        const double Angle = UE_DOUBLE_TWO_PI * I / 51.;
                        const V Ray(0., cos(Angle), sin(Angle));
                        P = V(Source) + Ray * Pick(77., 316.);
                        auto Measure = [&](V End, double R) { Tip = End; Radius = R; };
                        Measure(P + Ray * Pick(21., 108.), Pick(11., 23.));
                    }
                    else if (Mirror)
                    {
                        P = V(Pick(933., 1580.), Seed.Z * Pick(46., 651.), Pick(47., 418.));
                        Tip = P + V(0., Seed.Z * Pick(-43., 17.), Pick(21., 59.));
                        Radius = 12.;
                    }
                    else
                    {
                        const double Chip = Pick(4., 19.);
                        P = V(Source) + V(Pick(-31., 61.), Pick(-80., 121.), Source.W * .68 + I * Pick(19., 37.));
                        Tip = P + V(-.13, Seed.Z * Pick(-1.64, 1.92), Pick(1.19, 2.74)) * Chip;
                        Radius = Chip * .49;
                    }
                    const V End = Positions[Slot] + Turns[Slot].GetAxisZ() * Scale[Slot].Z * (Root ? 60. : Mirror ? 40. : 30.);
                    const double Width = Radius / (Root ? (Radius > 18. ? 21. : 15.) : Mirror ? 12. : 6.);
                    // Roots stand in a ring around their source.
                    const double Near = Root ? (P - V(Source)).Size() * SineError : 0.;
                    const double Far = Root ? (Tip - V(Source)).Size() * SineError : 0.;
                    if (!Positions[Slot].Equals(Moved(P), .1 + Near) || !End.Equals(Moved(Tip), .1 + Far) ||
                        !FMath::IsNearlyEqual(Scale[Slot].X, Width, .001) || Scale[Slot].X != Scale[Slot].Y ||
                        Dye[Slot] != int32(Radius > 18. ? CrystalCut::LargeRoot : Field.Cut))
                    {
                        UE_LOG(LogTemp, Error, TEXT("Crystal %d.%d slot %d expected %s to %s, got %s to %s"),
                               Place.X, Place.Y, Slot, *Moved(P).ToString(), *Moved(Tip).ToString(),
                               *Positions[Slot].ToString(), *End.ToString());
                        return false;
                    }
                }
            }
        }
        SampleWeather(Place, true, .5f);
        if (FloatingCrystals->IsActive())
            return false;
        SampleWeather(Place, false, .5f);
        if (!FloatingCrystals->IsActive())
            return false;
    }
    SetDrift({});
    SampleWeather({1, 1, 1}, false, 2);
    return !FloatingCrystals->IsActive();
}

bool AMeadowHUD::CheckEmbers()
{
    auto Check = [&](float Age, FVector First, double LastSize)
    {
        SampleEmbers(true, Age);
        TArray<FVector> Positions, Scale;
        TArray<int32> Dye;
        if (!ReadBurst(Embers, Positions, Scale, Dye) || Positions.Num() != 74 || Scale.Num() != 74 || Dye.Num() != 74)
        {
            UE_LOG(LogTemp, Error, TEXT("Embers at %.3f s expected 74 slots, got %d positions, %d scales, %d dyes"),
                   Age, Positions.Num(), Scale.Num(), Dye.Num());
            return false;
        }
        for (int I = 0; I < 74; ++I)
            if (Positions[I].ContainsNaN() || Scale[I].ContainsNaN() || Scale[I].X <= 0 || Dye[I] != (I % 3 ? 1 : 0))
                return false;
        // Reference points from the seeded cloud in the outgoing rig's frame.
        return Positions[0].Equals(First, .01) && FMath::IsNearlyEqual(Scale.Last().X, LastSize, .001);
    };
    auto Start = [&]() { return Check(1.f / 30, {-2.314, 1.101, -19.208}, .12362); };
    auto Clear = [&](bool Disperse, float Age)
    {
        SampleEmbers(Disperse, Age);
        return !Embers->IsActive();
    };
    // Hold, rewind a live burst, interrupt with a guardian exit, then repeat.
    return Clear(true, 0) && Start() && Start() && Check(.325f, {-18.828, 28.671, 99.910}, 1.00602) &&
           Start() && Clear(false, .12f) && Clear(false, .24f) && Start() &&
           Check(.59f, {-.903, 44.217, 257.079}, .04827) && Clear(true, Dispersal) && Start() && Clear(true, 0);
}

static bool CheckPlumes(UNiagaraComponent *FX, UMaterialInterface *Fire)
{
    auto Check = [&](FVector Vortex, FVector A, FVector B, float Size)
    {
        SamplePlumes(FX, Vortex, A, B, Size);
        TArray<FVector> Positions, Scale;
        TArray<int32> Dye;
        TArray<FQuat> Turns;
        if (!ReadBurst(FX, Positions, Scale, Dye, &Turns) || Positions.Num() != 2 || Scale.Num() != 2 ||
            Turns.Num() != 2 || Dye.Num() != 2 || !FX->GetComponentLocation().Equals(Vortex))
            return false;
        for (int I = 0; I < 2; ++I)
        {
            // Check the original card in world space, including its skew.
            const FVector Root = I ? B : A;
            const FVector Back = (Root - Vortex).GetSafeNormal2D();
            const FVector Rise = (Back * 27. + FVector(0, 0, 51)) * Size;
            const FVector Wide = Turns[I].RotateVector(Scale[I] * FVector(0, 19, -19));
            const double Half = FVector(27, 0, 51).Size() * .5;
            const FVector Tall = Turns[I].RotateVector(Scale[I] * FVector(0, Half, Half));
            if (Dye[I] != I || !Turns[I].IsNormalized() || !Wide.Equals(FVector(0, 19 * Size, 0), .01) ||
                !(Tall * 2.).Equals(Rise, .01) ||
                !(Vortex + Positions[I] - Tall * .92).Equals(Root + Back * (8. * Size), .01))
                return false;
        }
        TArray<UMaterialInterface *> Used;
        FX->GetUsedMaterials(Used);
        return Used.Contains(Fire);
    };
    auto Start = [&]() { return Check({120, 160, 77}, {88, 127, 106}, {139, 194, 114}, .85f); };
    if (!Start())
        return false;
    // Stay on the same caster beyond a cast, move both shoulders, seek back
    // and return after a different enemy. Neither plume should double up.
    FX->AdvanceSimulation(240, 1.f / 120);
    if (!Check({120, 218, 86}, {150, 168, 122}, {124, 258, 97}, 1.3f) || !Start())
        return false;
    FX->DeactivateImmediate();
    const bool Restarted = Start();
    FX->DeactivateImmediate();
    return Restarted && !FX->IsActive();
}

static bool CheckArcPlayback(UNiagaraComponent *FX, FVector Guard, FVector Mouth, int Count,
                             TFunctionRef<bool(FVector, FVector4)> Check)
{
    auto Charge = [&]()
    {
        SampleTrail(FX, Guard, Mouth, FVector4(.18, 0, 0, .25), true);
        TArray<FVector> Positions, Scale;
        TArray<int32> Dye;
        if (!FX->IsActive() || !ReadBurst(FX, Positions, Scale, Dye) || Scale.Num() != Count ||
            Scale.ContainsByPredicate([](FVector S) { return !S.IsZero(); }))
        {
            UE_LOG(LogTemp, Error, TEXT("%s must have %d hidden slots before the first visible arc"),
                   *GetNameSafe(FX->GetAsset()), Count);
            return false;
        }
        return true;
    };
    auto Clear = [&]()
    {
        SampleTrail(FX, Guard, Mouth, FVector4(.56, 1, 1, 0), true);
        return !FX->IsActive();
    };
    const FVector4 Early(.25, .14, 0, .99);
    return Charge() && Check(Mouth, Early) && Check(Mouth, Early) && Check({15, 180, 219}, Early) &&
           Check(Mouth, FVector4(.295, .5, 0, 1)) && Check(Mouth, FVector4(.39, 1, .23, .77)) &&
           Check(Mouth, Early) && Check(Mouth, FVector4(.55, 1, .997, .003)) && Clear() &&
           Charge() && Clear() && Check(Mouth, Early) && Clear();
}

static bool CheckStrands(UNiagaraComponent *FX)
{
    using Kind = Bestiary::Casting;
    const FVector Mouth(-3, 198, 161), Guard(-53, -82, 131);
    auto Check = [&](FVector From, FVector4 Cue, Kind Art, bool Sever)
    {
        const FVector4 Profile = StrandProfile(Art, Sever);
        SampleTrail(FX, Guard, From, Cue, true, &Profile);
        TArray<FVector> Positions, Scale;
        TArray<int32> Dye;
        TArray<FQuat> Turns;
        if (!ReadBurst(FX, Positions, Scale, Dye, &Turns) || Positions.Num() != 60 || Scale.Num() != 60 ||
            Turns.Num() != 60 || Dye.Num() != 60 || !FX->GetComponentLocation().Equals(Guard))
            return false;

        // Compare with the original cast. Allow for VectorVM's ARM sine
        // approximation on the low path but require tight joins throughout.
        const bool Thread = Art == Kind::Thread;
        const int Outer = Thread ? 1 : Art == Kind::Void ? 2 : 0;
        for (int Lane = -1; Lane <= 1; ++Lane)
        {
            const int Paint = Lane ? Outer : Thread ? 4 : 3;
            FVector Start = FMath::Lerp(From, Guard, Cue.Z);
            if (Sever)
                Start.Z -= 66. * sin(Cue.Z * UE_DOUBLE_PI);
            for (int Part = 1; Part <= 20; ++Part)
            {
                const int I = (Lane + 1) * 20 + Part - 1;
                const double U = FMath::Lerp(Cue.Z, Cue.Y, Part / 20.);
                const double A = Cue.W + U * (Thread ? 18. : 9.);
                const double Arc = sin(U * UE_DOUBLE_PI);
                FVector End = FMath::Lerp(From, Guard, U);
                if (Sever)
                    End.Z -= 66. * Arc;
                End += FVector(cos(A) * Lane, 0, .63 + sin(A) * Lane) * ((Thread ? 23. : 17.) * Arc);
                const FVector P = Positions[I] + Guard;
                const FVector Tip = P + Turns[I].GetAxisX() * Scale[I].X;
                if (Dye[I] != Paint || !Turns[I].IsNormalized() || Scale[I].X <= 0 ||
                    Scale[I].Y != 1. || Scale[I].Z != 1. || !P.Equals(Start, Part == 1 && Sever ? .08 : .01) ||
                    !Tip.Equals(End, .12) || (Part == 20 && Cue.Y == 1. && !Tip.Equals(Guard, .001)))
                    return false;
                Start = Tip;
            }
        }
        return true;
    };
    // Identical times and endpoints must still pick up a new spell and path.
    const FVector4 Held(.295, .5, 0, 0);
    if (!Check(Mouth, Held, Kind::Beam, false) || !Check(Mouth, Held, Kind::Thread, false) ||
        !Check(Mouth, Held, Kind::Void, false) || !Check(Mouth, Held, Kind::Void, true) ||
        !Check(Mouth, FVector4(.39, 1, .23, 6.27), Kind::Thread, false) ||
        !Check(Mouth, FVector4(.39, 1, .23, 0.), Kind::Thread, false))
        return false;
    for (Kind Art : {Kind::Beam, Kind::Thread, Kind::Void})
        if (!CheckArcPlayback(FX, Guard, Mouth, 60, [&](FVector From, FVector4 Cue)
            { return Check(From, Cue, Art, Art == Kind::Void); }))
            return false;
    return true;
}

static bool CheckOrigin(UNiagaraComponent *FX)
{
    const FVector Mouth(-3, 198, 161), Guard(-53, -82, 131);
    auto Check = [&](FVector From, FVector4 Cue)
    {
        SampleTrail(FX, Guard, From, Cue, true);
        TArray<FVector> Positions, Scale;
        TArray<int32> Dye;
        TArray<FQuat> Turns;
        if (!ReadBurst(FX, Positions, Scale, Dye, &Turns) || Positions.Num() != 114 || Scale.Num() != 114 ||
            Turns.Num() != 114 || Dye.Num() != 114 || !FX->GetComponentLocation().Equals(Guard))
            return false;
        for (int Strand = 0; Strand < 6; ++Strand)
        {
            FVector Start = FMath::Lerp(From, Guard, Cue.Z);
            for (int Part = 1; Part <= 19; ++Part)
            {
                const int I = Strand * 19 + Part - 1;
                const double U = FMath::Lerp(Cue.Z, Cue.Y, Part / 19.);
                const double A = U * 8.4 + Cue.W + Strand * UE_DOUBLE_PI / 3.;
                // ARM VectorVM approximates both the radius and rotation.
                // Check the VM endpoints and independently bound the error
                // from the painted curve, including the clipped tail.
                const auto Angle = VectorSetFloat1(float(A));
                const auto Arc = VectorSetFloat1(float(FMath::Min(U, 1. - U) * UE_DOUBLE_PI));
                const FVector Radial(VectorGetComponent(VectorCos(Angle), 0), 0, VectorGetComponent(VectorSin(Angle), 0));
                const FVector Core = FMath::Lerp(From, Guard, U);
                const FVector End = Core + Radial * (51 * VectorGetComponent(VectorSin(Arc), 0));
                const FVector Original = Core + FVector(cos(A), 0, sin(A)) * (51 * sin(U * UE_DOUBLE_PI));
                const FVector P = Positions[I] + Guard;
                const FVector Tip = P + Turns[I].GetAxisX() * Scale[I].X;
                if (Dye[I] != Strand || !Turns[I].IsNormalized() || Scale[I].X <= 0 ||
                    Scale[I].Y != 1. || Scale[I].Z != 1. || !P.Equals(Start, .025) ||
                    !Tip.Equals(End, .025) || !Tip.Equals(Original, .08))
                    return false;
                Start = End;
            }
        }
        return true;
    };
    // Advance only the twist, then cross its wrap. Zero phase is visible.
    return Check(Mouth, FVector4(.39, 1, .23, 6.27)) && Check(Mouth, FVector4(.39, 1, .23, 0.)) &&
           CheckArcPlayback(FX, Guard, Mouth, 114, Check);
}

static bool CheckLightning(UNiagaraComponent *FX)
{
    const FVector Mouth(-3, 198, 161), Guard(-53, -82, 131);
    auto Check = [&](FVector From, FVector4 Cue)
    {
        SampleTrail(FX, Guard, From, Cue, true);
        TArray<FVector> Positions, Scale;
        TArray<int32> Dye;
        TArray<FQuat> Turns;
        if (!ReadBurst(FX, Positions, Scale, Dye, &Turns) || Positions.Num() != 36 || Scale.Num() != 36 ||
            Turns.Num() != 36 || Dye.Num() != 36 || !FX->GetComponentLocation().Equals(Guard))
            return false;
        const FVector K = (Guard - From).GetSafeNormal(), Side = (FVector::ForwardVector ^ K).GetSafeNormal();
        const FVector Tip = FMath::Lerp(From, Guard, Cue.Y);
        auto Stroke = [&](int I, FVector A, FVector B, double Width, int Paint)
        {
            const FVector Start = Positions[I] + Guard;
            return Dye[I] == Paint && Turns[I].IsNormalized() && Start.Equals(A, .025) &&
                   (Start + Turns[I].GetAxisX() * Scale[I].X).Equals(B, .025) &&
                   FMath::IsNearlyEqual(Scale[I].Y, Width, .001) && FMath::IsNearlyEqual(Scale[I].Z, Width, .001);
        };
        for (int Sign : {-1, 1})
        {
            const int Base = Sign < 0 ? 0 : 18;
            int Fork = Base + 12;
            FVector A = From;
            for (int J = 1; J <= 12; ++J)
            {
                const double U = J / 12.;
                // Niagara's CPU VM uses VectorSin. On ARM the two sine errors
                // can compound past the segment tolerance even on a correct bolt.
                auto VMSin = [](float Angle) { return VectorGetComponent(VectorSin(VectorSetFloat1(Angle)), 0); };
                const double Phase = J * 11.1 + Cue.X * 142 + Sign;
                const double Offset = (17 * VMSin(float(Phase)) + 9 * Sign) * VMSin(float(U * UE_DOUBLE_PI));
                // Also bound the displacement from the original analytic curve.
                const double Original = (17 * sin(Phase) + 9 * Sign) * sin(U * UE_DOUBLE_PI);
                if (FMath::Abs(Offset - Original) > .05)
                    return false;
                const FVector B = FMath::Lerp(From, Tip, U) + Side * Offset;
                if (!Stroke(Base + J - 1, A, B, Cue.W, Sign > 0))
                    return false;
                if (J % 5 == 2)
                {
                    const FVector C = B + Side * (27 * Sign) + K * 8;
                    if (!Stroke(Fork, B, C, 1., 2) || !Stroke(Fork + 1, C, C + K * 14 + Side * (16 * Sign), 1., 3))
                        return false;
                    Fork += 2;
                }
                A = B;
            }
        }
        return true;
    };
    return CheckArcPlayback(FX, Guard, Mouth, 36, Check);
}

static bool CheckWind(UNiagaraComponent *FX)
{
    const FVector Mouth(-3, 198, 161), Guard(-53, -82, 131);
    auto Check = [&](FVector From, FVector4 Cue)
    {
        SampleTrail(FX, Guard, From, Cue, true);
        TArray<FVector> Positions, Scale;
        TArray<int32> Dye;
        TArray<FQuat> Turns;
        if (!ReadBurst(FX, Positions, Scale, Dye, &Turns) || Positions.Num() != 138 || Scale.Num() != 138 ||
            Turns.Num() != 138 || Dye.Num() != 138 || !FX->GetComponentLocation().Equals(Guard))
            return false;
        const FVector Span = Guard - From, K = Span.GetSafeNormal();
        const FVector Side = (FVector::ForwardVector ^ K).GetSafeNormal();
        for (int I = 0; I < 138; ++I)
        {
            const int Wave = I / 46, Sign = I % 46 < 23 ? -1 : 1, Part = I % 23;
            if (!Turns[I].IsNormalized() || Scale[I].GetMin() <= 0 || Dye[I] < 0 || Dye[I] >= 6 ||
                Dye[I] % 2 != (Wave != 0))
                return false;
            // Compare the ends of every segment with the original ellipse.
            const double U = FMath::Lerp(Cue.Y, Cue.Z, Wave * .34);
            const double R = (33. + 47. * sin(Cue.Y * UE_DOUBLE_PI)) * (1. - .25 * Wave);
            auto Point = [&](int Step)
            {
                const double A = Sign * 1.96 * Step / 23.;
                return Span * (U - 1.) + K * (.44 * R * (cos(A) - 1.)) + Side * (R * sin(A));
            };
            const FVector End = Positions[I] + Turns[I].GetAxisX() * Scale[I].X;
            if (!Positions[I].Equals(Point(Part), .15) || !End.Equals(Point(Part + 1), .15) ||
                (Part < 22 && !End.Equals(Positions[I + 1], .01)) ||
                (I == 0 && Cue.Y == 1. && !Positions[I].IsNearlyZero(.001)))
                return false;
            constexpr double Midpoints[] = {17., 7., 2.5};
            const double Slope = .5 / Midpoints[Dye[I] / 2], Width = Cue.W * (6 - Wave) / 24.;
            if (!FMath::IsNearlyEqual(Scale[I].Y, Scale[I].Z, .001) ||
                !FMath::IsNearlyEqual(Scale[I].Y * (1. + Slope), Width * (24 - Part), .051) ||
                !FMath::IsNearlyEqual(Scale[I].Y * (1. - Slope), Width * (23 - Part), .051))
                return false;
        }
        return true;
    };
    return CheckArcPlayback(FX, Guard, Mouth, 138, Check);
}

static bool CheckPrism(UNiagaraComponent *FX)
{
    const FVector Mouth(-3, 198, 161), Guard(-53, -82, 131);
    auto Check = [&](FVector From, FVector4 Cue)
    {
        SampleTrail(FX, Guard, From, Cue);
        TArray<FVector> Positions, Scale;
        TArray<int32> Dye;
        TArray<FQuat> Turns;
        if (!ReadBurst(FX, Positions, Scale, Dye, &Turns) || Positions.Num() != 42 || Scale.Num() != 42 ||
            Turns.Num() != 42 || Dye.Num() != 42 || !FX->GetComponentLocation().Equals(Guard))
            return false;
        const FVector Span = Guard - From, K = Span.GetSafeNormal();
        const FVector Side = (FVector::ForwardVector ^ K).GetSafeNormal();
        for (int I = 0; I < 42; ++I)
        {
            const int J = I / 14 - 1, Part = I % 14;
            const bool Shard = Part == 13;
            if (!Turns[I].IsNormalized() || Scale[I].GetMin() <= 0 || Dye[I] != (Shard ? 2 : 0) + (J == 0))
                return false;
            // Compare each end of the clipped trail to the original rail.
            // Niagara's vector sine can differ by a fraction of a millimetre.
            const double U = FMath::Lerp(Cue.Z, Cue.Y, Part / 13.);
            const FVector Point = Span * (U - 1.) + Side * (J * 59. * sin(UE_DOUBLE_PI * U));
            const FVector Axis = Turns[I].GetAxisX();
            if (!Positions[I].Equals(Point, .09))
                return false;
            if (!Shard)
            {
                if (!(Positions[I] + Axis * Scale[I].X).Equals(Positions[I + 1], .01) ||
                    !FMath::IsNearlyEqual(Scale[I].Y, 1., .001) || !FMath::IsNearlyEqual(Scale[I].Z, 1., .001))
                    return false;
            }
            else
            {
                const FVector Aim = (K + Side * (J * .65 * cos(UE_DOUBLE_PI * Cue.Y))).GetSafeNormal();
                if (!Axis.Equals(Aim, .003) || !Scale[I].Equals(FVector(Cue.W), .001) ||
                    (Cue.Y == 1. && !Positions[I].IsNearlyZero(.001)))
                    return false;
            }
        }
        return true;
    };
    auto Clear = [&]()
    {
        SampleTrail(FX, Guard, Mouth, FVector4(.56, 1, 1, 0));
        return !FX->IsActive();
    };
    // Hold, move the hand, step over contact, rewind, clip and restart.
    const FVector4 Early(.25, .14, 0, .99);
    return Check(Mouth, Early) && Check(Mouth, Early) && Check({15, 180, 219}, Early) &&
           Check(Mouth, FVector4(.39, 1, .23, .77)) && Check(Mouth, Early) && Check(Mouth, FVector4(.55, 1, .997, .003)) &&
           Clear() && Check(Mouth, Early) && Clear();
}

static bool CheckCinder(UNiagaraComponent *FX, UMaterialInterface *Fire)
{
    const FVector Mouth(-3, 198, 161), End(-53, -82, 131);
    auto Check = [&](FVector From, FVector4 Cue, FVector First, double LastSize)
    {
        SampleTrail(FX, From, End, Cue);
        TArray<FVector> Positions, Scale;
        TArray<int32> Dye;
        TArray<FQuat> Turns;
        if (!ReadBurst(FX, Positions, Scale, Dye, &Turns) || Positions.Num() != 7 || Scale.Num() != 7 || Dye.Num() != 7 ||
            Turns.Num() != 7)
            return false;
        for (int I = 0; I < 7; ++I)
            if (Positions[I].ContainsNaN() || Scale[I].ContainsNaN() || Scale[I].GetMin() <= 0 ||
                !Turns[I].IsNormalized() || Dye[I] != FMath::Max(0, I - 4))
                return false;
        // Each tongue is rooted at the head and ends where its wake does. Its
        // width stays within seven degrees of the original painted card.
        auto Arc = [&](double U) { return (End - From) * U + FVector(0, 0, 31 * sin(UE_DOUBLE_PI * U)); };
        for (int J = 0; J < 2; ++J)
        {
            const FVector Head = Arc(Cue.Y), Wake = Arc(FMath::Lerp(Cue.Y, Cue.Z, J ? .63 : 1.)) - Head;
            const FVector Across = (FVector::ForwardVector ^ Wake).GetSafeNormal();
            const FVector Foot = Head + Across * ((J ? 8 : -4) * Cue.W);
            const FVector Rise = Wake + FVector(0, 0, (J ? -4 : 9) * sin(UE_DOUBLE_PI * Cue.Y));
            const FVector Wide = Turns[5 + J].RotateVector(FVector(0, Scale[5 + J].Y, 0));
            const FVector Tall = Turns[5 + J].RotateVector(FVector(0, 0, Scale[5 + J].Z));
            if (!(Positions[5 + J] - Tall * .92).Equals(Foot, .1) || !(Positions[5 + J] + Tall * 1.08).Equals(Foot + Rise, .1) ||
                !FMath::IsNearlyEqual(Wide.Size(), (J ? 25 : 37) * Cue.W, .01) ||
                (Wide.GetSafeNormal() | Across) < FMath::Cos(FMath::DegreesToRadians(7.)))
                return false;
        }
        TArray<UMaterialInterface *> Used;
        FX->GetUsedMaterials(Used);
        if (!Used.Contains(Fire))
            return false;
        // Niagara's vector sine approximates the vertical lift.
        const FVector Error = (Positions[0] - First).GetAbs();
        return FX->GetComponentLocation().Equals(From) && Error.X < .001 && Error.Y < .001 && Error.Z < .05 &&
               Scale[4].Equals(FVector(LastSize), .001);
    };
    auto Clear = [&]()
    {
        SampleTrail(FX, Mouth, End, FVector4(.56, 1, 1, .14));
        return !FX->IsActive();
    };
    // Reference samples from the original cast, in focus-local space.
    const FVector4 Early(.25, .14, 0, .99);
    auto Start = [&]() { return Check(Mouth, Early, {-1.75, -9.8, 33.852}, 2.39837); };
    return Start() && Start() && Check(Mouth + FVector(0, 20, 0), Early, {-1.75, -10.5, 33.852}, 2.39837) &&
           Check(Mouth, FVector4(.38, 1, .18, .82), {-44.26, -247.856, -9.737}, 1.44287) &&
           Start() && Check(Mouth, FVector4(.54, 1, .984, .14), {-49.504, -277.222, -2.696}, .37010) &&
           Clear() && Start() && Clear();
}

bool AMeadowHUD::CheckEarth()
{
    TGuardValue<double> Time(Clock, 100.);
    Arrival::Soil Ground{};
    auto *FX = EarthStirs[0].Get();
    using Arrival::EStir;
    auto Check = [&](EStir Kind, double Age, int Puffs, int Lumps, bool Burning = false)
    {
        GuardianDust = {};
        Ground.Fire = Burning ? 1. : 0.;
        GuardianDust.Add(Clock - Age, Kind, {30, 120, 0}, 1.2, 10, Kind == EStir::Strike ? 12 : 0, Ground);
        SampleEarth(FLinearColor::White);
        TArray<FVector> Positions, Scale;
        TArray<int32> Dye;
        TArray<FQuat> Turns;
        if (!ReadBurst(FX, Positions, Scale, Dye, &Turns) || Positions.Num() != 40 || Scale.Num() != 40 || Turns.Num() != 40 || Dye.Num() != 40)
            return false;
        int Dust = 0, Clods = 0, Hot = 0;
        const FVector Eye = RoadCamera->GetActorLocation() - FX->GetComponentLocation();
        for (int I = 0; I < 40; ++I)
        {
            const bool Clod = I >= 26;
            if (Positions[I].ContainsNaN() || Scale[I].ContainsNaN() || Scale[I].GetMin() < 0. || !Turns[I].IsNormalized() || (Clod ? Dye[I] != 0 && Dye[I] != 1 : Dye[I] != 2))
                return false;
            if (Scale[I].IsZero())
                continue;
            ++(Clod ? Clods : Dust);
            Hot += Dye[I] == 1;
            // Every puff turns its flat side to the lens and stands upright.
            if (!Clod && (!Turns[I].GetAxisX().Equals((Positions[I] - Eye).GetSafeNormal(), .01) || Turns[I].GetAxisZ().Z < .7))
                return false;
            if (Positions[I].Z < -2.01 || Positions[I].Size() > (Kind == EStir::Breath ? 700. : 400.))
                return false;
        }
        if (Dust != Puffs || Clods != Lumps)
        {
            UE_LOG(LogTemp, Error, TEXT("Earth %d at %.2f s shows %d puffs and %d clods, not %d and %d"), int(Kind), Age, Dust, Clods, Puffs, Lumps);
            return false;
        }
        const bool CorrectHeat = Burning && Lumps ? Hot > 0 && Hot < Lumps : Hot == 0;
        if (!CorrectHeat)
        {
            UE_LOG(LogTemp, Error, TEXT("Earth strike on %s ground produced %d hot clods of %d"),
                   Burning ? TEXT("burning") : TEXT("cold"), Hot, Lumps);
            return false;
        }
        return true;
    };
    // Replay the same instant on cold soil, then rewind onto burning ground.
    const bool Ok = Check(EStir::Strike, .2, 10, 12, true) && Check(EStir::Strike, .2, 10, 12) &&
                    Check(EStir::Strike, .05, 10, 12, true) && Check(EStir::Breath, .5, 10, 0) &&
                    Check(EStir::Gather, .5, 10, 0) && Check(EStir::Seep, .9, 10, 0) && Check(EStir::Strike, 1.6, 0, 0);
    GuardianDust = {};
    SampleEarth(FLinearColor::White);
    return Ok && !FX->IsActive();
}

bool AMeadowHUD::CheckSpray()
{
    using namespace Meadow;
    // Sample the original paired haul in float-local centimetres. Check a
    // landmark in each phase as well as the visible and hidden mesh slots.
    auto Check = [&](int Hook, int Lake, int Tail, int Pail, int Sheets, int Slot, FVector Expected)
    {
        TArray<FVector> Positions, Scale;
        TArray<int32> Dye;
        TArray<FQuat> Rotations;
        if (!ReadBurst(FishingSpray[Hook], Positions, Scale, Dye, &Rotations) || Positions.Num() != 99 ||
            Scale.Num() != 99 || Dye.Num() != 99 || Rotations.Num() != 99 || !Positions[Slot].Equals(Expected, .1))
            return false;
        for (int I = 0; I < Scale.Num(); ++I)
        {
            if (Positions[I].ContainsNaN() || Scale[I].ContainsNaN() || !Rotations[I].IsNormalized() ||
                Dye[I] < 0 || Dye[I] >= 12)
                return false;
            if (Scale[I].IsZero())
                continue;
            if (Scale[I].GetMin() <= 0)
                return false;
            if (I < 13)
                --Lake;
            else if (I < 31)
                --Pail;
            else if (I < 37)
                --Tail;
            else
                --Sheets;
        }
        return !Lake && !Tail && !Pail && !Sheets && Dye[0] == (Hook ? 3 : 2) && Dye[1] == 0 &&
               Dye[13] == 8 && Dye[14] == 7 && Dye[31] == 6 && Dye[37] == 9 && Dye[63] == 11 && Dye[65] == 10;
    };
    auto Pair = [&](double Age)
    {
        Mesh Landing;
        Angling::Hooks Hooks;
        const Angling::Spray Cues[] = {
            LandFish(Landing, Hooks, TEXT("Trout"), TEXT("Magic"), Age, Age, 0, 2),
            LandFish(Landing, Hooks, TEXT("Pike"), TEXT("Rare"), Age, Age, 1, 2)};
        SampleSpray(Cues);
    };
    auto Start = [&]()
    {
        Pair(.114);
        return Check(0, 13, 0, 0, 26, 0, {17.33, 0., 13.06}) && !FishingSpray[1]->IsActive();
    };
    auto Clear = [&]()
    {
        SampleSpray({});
        return !FishingSpray[0]->IsActive() && !FishingSpray[1]->IsActive();
    };
    Pair(0.);
    if (!FishingSpray[0]->IsActive() || !Check(0, 0, 0, 0, 0, 0, {4., 0., 0.}) ||
        FishingSpray[1]->IsActive() || !Start() || !Start())
        return false;
    Pair(.27);
    if (!Check(0, 13, 6, 0, 0, 31, {-4.71, -9.42, 4.17}) ||
        !Check(1, 13, 0, 0, 26, 0, {17.73, 0., 13.21}))
        return false;
    Pair(1.06);
    if (!Check(0, 0, 0, 18, 36, 13, {-32.71, -211.09, 77.32}) ||
        !Check(1, 0, 0, 0, 0, 0, {40., 0., 0.}))
        return false;
    Pair(1.16);
    if (!Check(0, 0, 0, 18, 36, 13, {-21.38, -208.50, 88.85}) ||
        !Check(1, 0, 0, 18, 36, 13, {-19.36, -215.76, 86.76}) || !Start() || !Clear() || !Start())
        return false;
    Pair(1.61);
    return !FishingSpray[0]->IsActive() && !FishingSpray[1]->IsActive();
}
#endif

TArray<FVector4> AMeadowHUD::SampleBoard(Trials::Emitter Kind, int32 Cue, float Age)
{
    const int32 Index = int32(Kind);
    DrawnEffects[Index] = true;
    auto *FX = BoardEffects[Index].Get();
    bool HasAge = false, HasCue = false;
    const float Previous = FX->GetVariableFloat(TEXT("User.BoardAge"), HasAge);
    const int32 PreviousCue = FX->GetVariableInt(TEXT("User.BoardCue"), HasCue);
    if (!FX->IsActive() || !HasAge || !HasCue || Previous != Age || PreviousCue != Cue)
    {
        FX->SetVariableInt(TEXT("User.BoardCue"), Cue);
        FX->SetVariableFloat(TEXT("User.BoardAge"), Age);
        AdvanceBurst(FX, HasAge && Age < Previous);
    }
    return UNiagaraDataInterfaceArrayFunctionLibrary::GetNiagaraArrayVector4(FX, TEXT("User.CanvasMarks"));
}

bool AMeadowHUD::PrepareImpacts()
{
    // These systems are bound to the HUD before its first playable frame.
    QuestAssets::TRequest<UNiagaraSystem> Impacts;
    TArray<FSoftObjectPath> Paths;
    using Trials::Emitter;
    struct FBoardAsset
    {
        Emitter Kind;
        const TCHAR *Path;
        int32 Marks;
    };
    static constexpr FBoardAsset Boards[] = {
        {Emitter::ForgeSparks, TEXT("/Game/Impacts/NS_ForgeSparks.NS_ForgeSparks"), 76 * 2},
        {Emitter::ForgeMotes, TEXT("/Game/Impacts/NS_ForgeMotes.NS_ForgeMotes"), 77},
        {Emitter::ForgeStars, TEXT("/Game/Impacts/NS_ForgeStars.NS_ForgeStars"), 52},
        {Emitter::LanternStars, TEXT("/Game/Impacts/NS_LanternStars.NS_LanternStars"), 9},
        {Emitter::TrialMotes, TEXT("/Game/Impacts/NS_TrialMotes.NS_TrialMotes"), 95},
        {Emitter::VictoryStars, TEXT("/Game/Impacts/NS_VictoryStars.NS_VictoryStars"), 29},
        {Emitter::ReceiptStars, TEXT("/Game/Impacts/NS_ReceiptStars.NS_ReceiptStars"), 8},
        {Emitter::FusionTrail, TEXT("/Game/Impacts/NS_FusionTrail.NS_FusionTrail"), 1},
        {Emitter::FusionSpawn, TEXT("/Game/Impacts/NS_FusionSpawn.NS_FusionSpawn"), 4},
        {Emitter::FusionMerge, TEXT("/Game/Impacts/NS_FusionMerge.NS_FusionMerge"), 12},
    };
    static_assert(UE_ARRAY_COUNT(Boards) == int32(Emitter::Count));
    const int32 BoardStart = Paths.Num();
    for (const auto &Board : Boards)
        Paths.Emplace(Board.Path);
    const int32 SystemIndex = Paths.Emplace(TEXT("/Game/Impacts/NS_Impact.NS_Impact"));
    const int32 DefeatIndex = Paths.Emplace(TEXT("/Game/Impacts/NS_Embers.NS_Embers"));
    const int32 CinderIndex = Paths.Emplace(TEXT("/Game/Impacts/NS_Cinder.NS_Cinder"));
    const int32 PlumesIndex = Paths.Emplace(TEXT("/Game/Impacts/NS_Plumes.NS_Plumes"));
    const int32 PrismIndex = Paths.Emplace(TEXT("/Game/Impacts/NS_Prism.NS_Prism"));
    const int32 WindIndex = Paths.Emplace(TEXT("/Game/Impacts/NS_Wind.NS_Wind"));
    const int32 LightningIndex = Paths.Emplace(TEXT("/Game/Impacts/NS_Lightning.NS_Lightning"));
    const int32 OriginIndex = Paths.Emplace(TEXT("/Game/Impacts/NS_Origin.NS_Origin"));
    const int32 ThreadsIndex = Paths.Emplace(TEXT("/Game/Impacts/NS_Strands.NS_Strands"));
    const int32 FieldIndex = Paths.Emplace(TEXT("/Game/Impacts/NS_Pollen.NS_Pollen"));
    const int32 DriftingIndex = Paths.Emplace(TEXT("/Game/Impacts/NS_Drift.NS_Drift"));
    const int32 ShoreSystemIndex = Paths.Emplace(TEXT("/Game/Impacts/NS_Shore.NS_Shore"));
    const int32 RainIndex = Paths.Emplace(TEXT("/Game/Impacts/NS_GaleRain.NS_GaleRain"));
    const int32 FoamIndex = Paths.Emplace(TEXT("/Game/Impacts/NS_Whitecaps.NS_Whitecaps"));
    const int32 VentsIndex = Paths.Emplace(TEXT("/Game/Impacts/NS_Vents.NS_Vents"));
    const int32 FractureIndex = Paths.Emplace(TEXT("/Game/Impacts/NS_DeepBreak.NS_DeepBreak"));
    const int32 GateLightsIndex = Paths.Emplace(TEXT("/Game/Impacts/NS_DeepGateway.NS_DeepGateway"));
    const int32 ClimbingIndex = Paths.Emplace(TEXT("/Game/Impacts/NS_DeepRise.NS_DeepRise"));
    const int32 EventsIndex = Paths.Emplace(TEXT("/Game/Impacts/NS_DeepEvents.NS_DeepEvents"));
    const int32 BelowIndex = Paths.Emplace(TEXT("/Game/Impacts/NS_DeepAir.NS_DeepAir"));
    const int32 FlockIndex = Paths.Emplace(TEXT("/Game/Impacts/NS_Flock.NS_Flock"));
    const int32 CrystalsIndex = Paths.Emplace(TEXT("/Game/Impacts/NS_Crystals.NS_Crystals"));
    const int32 SprayIndex = Paths.Emplace(TEXT("/Game/Impacts/NS_Spray.NS_Spray"));
    const int32 EarthIndex = Paths.Emplace(TEXT("/Game/Impacts/NS_Earth.NS_Earth"));
    Impacts.Start(MoveTemp(Paths), TEXT("Quest.Impacts"));
    Impacts.FinishStartup();
    for (int32 I = 0; I < int32(Emitter::Count); ++I)
    {
        auto *Asset = Impacts.Get(BoardStart + I);
        if (!Asset)
        {
            UE_LOG(LogTemp, Error, TEXT("Missing board effect %s. Rebuild Quest art."), Boards[I].Path);
            return false;
        }
#if WITH_EDITOR
        Asset->WaitForCompilationComplete();
#endif
    }
    auto *System = Impacts.Get(SystemIndex);
    auto *Defeat = Impacts.Get(DefeatIndex);
    auto *Cinder = Impacts.Get(CinderIndex);
    auto *Plumes = Impacts.Get(PlumesIndex);
    auto *Prism = Impacts.Get(PrismIndex);
    auto *Wind = Impacts.Get(WindIndex);
    auto *Lightning = Impacts.Get(LightningIndex);
    auto *Origin = Impacts.Get(OriginIndex);
    auto *Threads = Impacts.Get(ThreadsIndex);
    auto *Field = Impacts.Get(FieldIndex);
    auto *Drifting = Impacts.Get(DriftingIndex);
    auto *ShoreSystem = Impacts.Get(ShoreSystemIndex);
    auto *Streaks = Impacts.Get(RainIndex);
    auto *Foam = Impacts.Get(FoamIndex);
    auto *Vents = Impacts.Get(VentsIndex);
    auto *Fracture = Impacts.Get(FractureIndex);
    auto *GateLights = Impacts.Get(GateLightsIndex);
    auto *Climbing = Impacts.Get(ClimbingIndex);
    auto *Events = Impacts.Get(EventsIndex);
    auto *Below = Impacts.Get(BelowIndex);
    auto *Flock = Impacts.Get(FlockIndex);
    auto *Crystals = Impacts.Get(CrystalsIndex);
    auto *Spray = Impacts.Get(SprayIndex);
    auto *Earth = Impacts.Get(EarthIndex);
    auto *Smoke = QuestAssets::Startup<UMaterialInterface>(GetWorld(), TEXT("/Game/M_Smoke.M_Smoke"));
    if (!Earth || !Smoke || !System || !Defeat || !Cinder || !Plumes || !Prism ||
        !Wind || !Lightning || !Origin || !Threads || !Field || !Drifting || !ShoreSystem || !Vents || !Streaks || !Foam ||
        !Below || !Events || !Fracture || !Climbing || !GateLights || !Flock || !Crystals || !Spray)
    {
        UE_LOG(LogTemp, Error, TEXT("Missing Niagara particles. Rebuild Quest art."));
        return false;
    }
#if WITH_EDITOR
    System->WaitForCompilationComplete();
    Defeat->WaitForCompilationComplete();
    Cinder->WaitForCompilationComplete();
    Plumes->WaitForCompilationComplete();
    Prism->WaitForCompilationComplete();
    Wind->WaitForCompilationComplete();
    Lightning->WaitForCompilationComplete();
    Origin->WaitForCompilationComplete();
    Threads->WaitForCompilationComplete();
    Field->WaitForCompilationComplete();
    Drifting->WaitForCompilationComplete();
    ShoreSystem->WaitForCompilationComplete();
    Streaks->WaitForCompilationComplete();
    Foam->WaitForCompilationComplete();
    Vents->WaitForCompilationComplete();
    Below->WaitForCompilationComplete();
    Events->WaitForCompilationComplete();
    Fracture->WaitForCompilationComplete();
    Climbing->WaitForCompilationComplete();
    GateLights->WaitForCompilationComplete();
    Flock->WaitForCompilationComplete();
    Crystals->WaitForCompilationComplete();
    Spray->WaitForCompilationComplete();
    Earth->WaitForCompilationComplete();
#endif
    auto Prepare = [&](UNiagaraSystem *Asset, USceneComponent *Contact, double Extent)
    {
        auto *FX = NewObject<UNiagaraComponent>(Stage);
        if (Contact)
            FX->SetupAttachment(Contact);
        FX->SetAutoActivate(false);
        FX->SetAutoDestroy(false);
        FX->SetForceSolo(true);
        FX->SetCastShadow(false);
        // Keep the transient, unshadowed bursts out of the ray tracing scene.
        FX->SetVisibleInRayTracing(false);
        FX->SetAsset(Asset);
        FX->SetSystemFixedBounds(FBox(FVector(-Extent), FVector(Extent)));
        FX->RegisterComponent();
        FX->PrecachePSOs();
        return FX;
    };
    BoardEffects.SetNum(int32(Emitter::Count));
    DrawnEffects.Init(false, BoardEffects.Num());
    for (int32 I = 0; I < BoardEffects.Num(); ++I)
    {
        const auto &Board = Boards[I];
        auto *FX = Prepare(Impacts.Get(BoardStart + I), nullptr, 1000);
        TArray<FVector4> Marks;
        Marks.SetNumZeroed(Board.Marks);
        UNiagaraDataInterfaceArrayFunctionLibrary::SetNiagaraArrayVector4(FX, TEXT("User.CanvasMarks"), Marks);
        BoardEffects[int32(Board.Kind)] = FX;
    }
    Chips = Prepare(System, Sparks, 220);
    CounterChips = Prepare(System, CounterSparks, 220);
    CinderTrail = Prepare(Cinder, nullptr, 1000);
    CinderTrail->SetVariableMaterial(TEXT("User.CinderFire"), WorldFire);
    CinderPlumes = Prepare(Plumes, nullptr, 300);
    CinderPlumes->SetVariableMaterial(TEXT("User.CinderFire"), WorldFire);
    PrismTrail = Prepare(Prism, nullptr, 1000);
    WindTrail = Prepare(Wind, nullptr, 1000);
    LightningTrail = Prepare(Lightning, nullptr, 1000);
    OriginTrail = Prepare(Origin, nullptr, 1000);
    Strands = Prepare(Threads, nullptr, 1000);
    Pollen = Prepare(Field, nullptr, 800);
    RoadDrift = Prepare(Drifting, nullptr, 1550); // Reach blocks extend to X=1512 before wind.
    ShoreLights = Prepare(ShoreSystem, nullptr, 1300);
    GaleRain = Prepare(Streaks, nullptr, 1400);
    Whitecaps = Prepare(Foam, nullptr, 1400);
    HomeAir = Prepare(Vents, nullptr, 950);
    ShaftBreak = Prepare(Fracture, nullptr, 2700); // Dust can fall over 10 metres below the mouth.
    ShaftBreak->SetVariableLinearColor(TEXT("User.AshTint"), Meadow::DriftCue::Paint(Meadow::Finish(0xff9a3c)));
    ShaftBreak->SetVariableLinearColor(TEXT("User.DustTint"), Meadow::DriftCue::Paint(Meadow::Finish(0x8d8494)));
    ShaftRise = Prepare(Climbing, nullptr, 1800);
    ShaftGate = Prepare(GateLights, nullptr, 1100);
    ShaftEvents = Prepare(Events, nullptr, 1800);
    ShaftAir = Prepare(Below, nullptr, 1800); // Seal within 1.6 floors of the camera, plus the lens offset.
    CampSmoke = UMaterialInstanceDynamic::Create(Smoke, this);
    ShaftAir->SetVariableMaterial(TEXT("User.AirSmoke"), CampSmoke);
    UNiagaraDataInterfaceArrayFunctionLibrary::SetNiagaraArrayVector4(
        ShoreLights, TEXT("User.Cascades"), Meadow::Country::CascadeSources());
    ShoreLights->SetVariableLinearColor(TEXT("User.Falling"), FallingWater);
    ShoreLights->SetVariableLinearColor(TEXT("User.Foam"), BasinFoam);
    DistantFlock = Prepare(Flock, nullptr, 1750); // Birds reach X=1683 before the breeze.
    FloatingCrystals = Prepare(Crystals, nullptr, 1650);
    for (auto &Hook : FishingSpray)
        Hook = Prepare(Spray, nullptr, 400);
    EarthSmoke = UMaterialInstanceDynamic::Create(Smoke, this);
    EarthSmoke->SetVectorParameterValue(TEXT("Sun"), FLinearColor(.75f, .55f, 0.f, 0.f));
    for (auto &Stir : EarthStirs)
    {
        Stir = Prepare(Earth, nullptr, 700);
        Stir->SetVariableMaterial(TEXT("User.EarthSmoke"), EarthSmoke);
    }
    CoreSmoke = UMaterialInstanceDynamic::Create(Smoke, this);
    CoreMotes = Prepare(Earth, nullptr, 700);
    CoreMotes->SetVariableMaterial(TEXT("User.EarthSmoke"), CoreSmoke);
    Embers = Prepare(Defeat, nullptr, 300);
    Embers->SetVariableInt(TEXT("User.EmberSeed"), 762);
#if WITH_EDITOR
    if (FParse::Param(FCommandLine::Get(), TEXT("QuestCheck")))
    {
        // Reference samples from the original seeded hammer burst. By the
        // fourth tick slot zero has expired, changing every subsequent draw.
        auto Live = [](const TArray<FVector4> &Marks)
        {
            if (Marks.Num() != 152)
                return -1;
            int Count = 0;
            for (int I = 0; I < Marks.Num(); I += 2)
            {
                if (Marks[I].ContainsNaN() || Marks[I + 1].ContainsNaN())
                    return -1;
                Count += Marks[I + 1].X > 0.;
            }
            return Count;
        };
        auto *ForgeSparks = BoardEffects[int32(Emitter::ForgeSparks)].Get();
        const auto First = SampleBoard(Emitter::ForgeSparks, 14 * 3413, .033f);
        const auto Later = SampleBoard(Emitter::ForgeSparks, 14 * 3413, .433f);
        const auto Second = SampleBoard(Emitter::ForgeSparks, 30 * 3413, .433f);
        const auto Clear = SampleBoard(Emitter::ForgeSparks, 30 * 3413, 1.033f);
        const auto Again = SampleBoard(Emitter::ForgeSparks, 14 * 3413, .033f);
        ForgeSparks->DeactivateImmediate();
        const auto Reopened = SampleBoard(Emitter::ForgeSparks, 14 * 3413, .033f);
        ForgeSparks->DeactivateImmediate();
        if (Live(First) != 76 || Live(Later) != 50 || Live(Second) != 57 || Live(Clear) != 0 ||
            !First[0].Equals(FVector4(-47.614, -11., -50.247, -16.959), .02) ||
            !Later[2].Equals(FVector4(17.503, 68.970, 23.585, 89.871), .02) ||
            FMath::Abs(Later[3].X - .478265) > .001 || First != Again || First != Reopened ||
            ForgeSparks->IsActive())
        {
            UE_LOG(LogTemp, Error, TEXT("Forge spark mismatch at strike, fade, second strike or expiry (%d, %d, %d, %d). ")
                   TEXT("Strike %s, later %s, fade %f, repeated %d, reopened %d, active %d"),
                   Live(First), Live(Later), Live(Second), Live(Clear),
                   First.IsValidIndex(0) ? *First[0].ToString() : TEXT("missing"),
                   Later.IsValidIndex(2) ? *Later[2].ToString() : TEXT("missing"),
                   Later.IsValidIndex(3) ? Later[3].X : -1., First == Again, First == Reopened, ForgeSparks->IsActive());
            return false;
        }

        // The idle clock can freeze independently of the outcome. Check both
        // arcs at the same progress, then seek back and clear the last star.
        const auto Still = SampleBoard(Emitter::ForgeMotes, 0, 0.f);
        const auto Drift = SampleBoard(Emitter::ForgeMotes, 0, 4.f);
        // A small sine error here sends slot 70 to X=1088 instead of 522.
        const auto Wrapped = SampleBoard(Emitter::ForgeMotes, 0, 51.8f);
        const auto Frozen = SampleBoard(Emitter::ForgeMotes, 0, 0.f);
        const auto Rise = SampleBoard(Emitter::ForgeStars, 1, .25f);
        const auto Fall = SampleBoard(Emitter::ForgeStars, 0, .25f);
        const auto End = SampleBoard(Emitter::ForgeStars, 0, 1.f);
        const auto Replay = SampleBoard(Emitter::ForgeStars, 1, .25f);
        BoardEffects[int32(Emitter::ForgeMotes)]->DeactivateImmediate();
        BoardEffects[int32(Emitter::ForgeStars)]->DeactivateImmediate();
        if (Still.Num() != 77 || Drift.Num() != 77 || Still != Frozen ||
            !Still[76].Equals(FVector4(733.646, 266., 1., .37227), .02) ||
            !Drift[0].Equals(FVector4(513.884, 672., 1., .22675), .02) ||
            Wrapped.Num() != 77 || FMath::Abs(Wrapped[70].X - 522.00446) > .02 ||
            Rise.Num() != 52 || Fall.Num() != 52 || End.Num() != 52 || Rise != Replay ||
            !Rise[0].Equals(FVector4(-16.06, -60.225, 2.7342, .635), .002) ||
            !Fall[0].Equals(FVector4(-16.06, 19.44355, 2.7342, .635), .002) ||
            End.ContainsByPredicate([](const FVector4 &Mark) { return Mark.ContainsNaN() || Mark.W != 0.; }))
        {
            UE_LOG(LogTemp, Error, TEXT("Forge mote drift, reduced motion or result star trajectory mismatch"));
            return false;
        }

        const auto Flip = SampleBoard(Emitter::LanternStars, 0, 0.f);
        const auto Half = SampleBoard(Emitter::LanternStars, 0, .5f);
        const auto Gone = SampleBoard(Emitter::LanternStars, 0, 1.f);
        const auto Repeat = SampleBoard(Emitter::LanternStars, 0, 0.f);
        BoardEffects[int32(Emitter::LanternStars)]->DeactivateImmediate();
        if (Flip.Num() != 9 || Half.Num() != 9 || Gone.Num() != 9 || Flip != Repeat ||
            !Flip[0].Equals(FVector4(1.03, 0., .185, 1.), .0001) ||
            !Half[1].Equals(FVector4(.93074, .78099, .0925, 1.), .0001) ||
            !Half[7].Equals(FVector4(.21098, -1.19654, .0925, 1.), .0001) ||
            Gone.ContainsByPredicate([](const FVector4 &Mark) { return Mark.ContainsNaN() || Mark.Z != 0.; }))
        {
            UE_LOG(LogTemp, Error, TEXT("Runic Lights star trajectory, clearance or rewind mismatch"));
            return false;
        }

        const auto Trail = SampleBoard(Emitter::FusionTrail, 0, .5f);
        const auto Spawn = SampleBoard(Emitter::FusionSpawn, 0, .5f);
        const auto SpawnEnd = SampleBoard(Emitter::FusionSpawn, 0, 1.f);
        const auto FirstMerge = SampleBoard(Emitter::FusionMerge, 4, .5f);
        const auto NextMerge = SampleBoard(Emitter::FusionMerge, 8, .5f);
        const auto MergeEnd = SampleBoard(Emitter::FusionMerge, 8, 1.f);
        const auto ReplayMerge = SampleBoard(Emitter::FusionMerge, 4, .5f);
        for (Emitter Kind : {Emitter::FusionTrail, Emitter::FusionSpawn, Emitter::FusionMerge})
            BoardEffects[int32(Kind)]->DeactivateImmediate();
        auto VisibleStar = [](const FVector4 &Mark) { return Mark.ContainsNaN() || Mark.Z != 0.; };
        if (Trail.Num() != 1 || !Trail[0].Equals(FVector4(.38, .5, .74, .36), .0001) ||
            Spawn.Num() != 4 || !Spawn[2].Equals(FVector4(-.33234, -.33234, 4., 1.), .0001) ||
            SpawnEnd.Num() != 4 || SpawnEnd.ContainsByPredicate(VisibleStar) ||
            FirstMerge.Num() != 12 || NextMerge.Num() != 12 || FirstMerge != ReplayMerge ||
            !FirstMerge[1].Equals(FVector4(-24.94856, -61.60444, 4., 1.), .001) ||
            !NextMerge[11].Equals(FVector4(46.89266, 62.94710, 4.5, 1.), .001) ||
            MergeEnd.Num() != 12 || MergeEnd.ContainsByPredicate(VisibleStar))
        {
            UE_LOG(LogTemp, Error, TEXT("Shard Fusion trail, spawn, simultaneous merges or rewind mismatch"));
            return false;
        }

        const auto Rest = SampleBoard(Emitter::TrialMotes, 0, 0.f);
        const auto Lift = SampleBoard(Emitter::TrialMotes, 0, 17.f);
        const auto LongIdle = SampleBoard(Emitter::TrialMotes, 1344, 17.f);
        const auto Reduced = SampleBoard(Emitter::TrialMotes, 0, 0.f);
        const auto Victory = SampleBoard(Emitter::VictoryStars, 0, .5f);
        const auto Claim = SampleBoard(Emitter::ReceiptStars, 0, .5f);
        const auto Spent = SampleBoard(Emitter::ReceiptStars, 0, 1.f);
        const auto Rewind = SampleBoard(Emitter::ReceiptStars, 0, .5f);
        for (Emitter Kind : {Emitter::TrialMotes, Emitter::VictoryStars, Emitter::ReceiptStars})
            BoardEffects[int32(Kind)]->DeactivateImmediate();
        if (Rest.Num() != 95 || Lift.Num() != 95 || LongIdle.Num() != 95 || Rest != Reduced ||
            !Rest[94].Equals(FVector4(1096.62, 633.72, 1.22, .06724), .001) ||
            !Lift[0].Equals(FVector4(26., 899., .7, .07531), .001) ||
            !LongIdle[70].Equals(FVector4(687.1, 350.6, 1.22, .18), .001) ||
            Victory.Num() != 29 || !Victory[1].Equals(FVector4(-82.596, -40.42, 3.098, .84), .001) ||
            Claim.Num() != 8 || Claim != Rewind || !Claim[0].Equals(FVector4(36.78045, 11.37753, 2.4, .5), .001) ||
            Spent.Num() != 8 || Spent.ContainsByPredicate([](const FVector4 &Mark)
            {
                return Mark.ContainsNaN() || Mark.Z != 0. || Mark.W != 0.;
            }))
        {
            UE_LOG(LogTemp, Error, TEXT("Challenge backdrop, victory or claim particle mismatch"));
            return false;
        }
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("QuestCheck")) && !CheckImpacts(Chips, CounterChips))
    {
        UE_LOG(LogTemp, Error, TEXT("Niagara impact smoke test failed"));
        return false;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("QuestCheck")) && !CheckCinder(CinderTrail, WorldFire))
    {
        UE_LOG(LogTemp, Error, TEXT("Niagara Cinder smoke test failed"));
        return false;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("QuestCheck")) && !CheckPlumes(CinderPlumes, WorldFire))
    {
        UE_LOG(LogTemp, Error, TEXT("Niagara Cinder plume smoke test failed"));
        return false;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("QuestCheck")) && !CheckPrism(PrismTrail))
    {
        UE_LOG(LogTemp, Error, TEXT("Niagara Prism smoke test failed"));
        return false;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("QuestCheck")) && !CheckWind(WindTrail))
    {
        UE_LOG(LogTemp, Error, TEXT("Niagara wind smoke test failed"));
        return false;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("QuestCheck")) && !CheckLightning(LightningTrail))
    {
        UE_LOG(LogTemp, Error, TEXT("Niagara lightning smoke test failed"));
        return false;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("QuestCheck")) && !CheckOrigin(OriginTrail))
    {
        UE_LOG(LogTemp, Error, TEXT("Niagara Origin smoke test failed"));
        return false;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("QuestCheck")) && !CheckStrands(Strands))
    {
        UE_LOG(LogTemp, Error, TEXT("Niagara spell strand smoke test failed"));
        return false;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("QuestCheck")) && !CheckPollen())
    {
        UE_LOG(LogTemp, Error, TEXT("Niagara Sunny Fields pollen smoke test failed"));
        return false;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("QuestCheck")) && !CheckDrift())
    {
        UE_LOG(LogTemp, Error, TEXT("Niagara drift smoke test failed"));
        return false;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("QuestCheck")) && !CheckGale())
    {
        UE_LOG(LogTemp, Error, TEXT("Niagara Leviathan weather smoke test failed"));
        return false;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("QuestCheck")) && !CheckDeepGateway())
    {
        UE_LOG(LogTemp, Error, TEXT("Niagara Deep Gateway smoke test failed"));
        return false;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("QuestCheck")) && !CheckDeepBreak())
    {
        UE_LOG(LogTemp, Error, TEXT("Niagara Deep fracture smoke test failed"));
        return false;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("QuestCheck")) && !CheckDeepEvents())
    {
        UE_LOG(LogTemp, Error, TEXT("Niagara Deep event smoke test failed"));
        return false;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("QuestCheck")) && !CheckDeepAir())
    {
        UE_LOG(LogTemp, Error, TEXT("Niagara Deep air smoke test failed"));
        return false;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("QuestCheck")) && !CheckVents())
    {
        UE_LOG(LogTemp, Error, TEXT("Niagara Haven vent smoke test failed"));
        return false;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("QuestCheck")) && !CheckShoreLights())
    {
        UE_LOG(LogTemp, Error, TEXT("Niagara shore smoke test failed"));
        return false;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("QuestCheck")) && !CheckFlock())
    {
        UE_LOG(LogTemp, Error, TEXT("Niagara flock smoke test failed"));
        return false;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("QuestCheck")) && !CheckCrystals())
    {
        UE_LOG(LogTemp, Error, TEXT("Niagara crystal smoke test failed"));
        return false;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("QuestCheck")) && !CheckSpray())
    {
        UE_LOG(LogTemp, Error, TEXT("Niagara fishing spray smoke test failed"));
        return false;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("QuestCheck")) && !CheckEarth())
    {
        UE_LOG(LogTemp, Error, TEXT("Niagara dust smoke test failed"));
        return false;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("QuestCheck")) && !CheckEmbers())
    {
        UE_LOG(LogTemp, Error, TEXT("Niagara defeat ember smoke test failed"));
        return false;
    }
#endif
    return true;
}

// A brief glint stays on the weapon edge. Chips leave it in the direction
// the bone was travelling, losing speed and falling independently of the
// hands. A held screenshot and a running scene sample the same curve.
void AMeadowHUD::StrikeSparks(double Age, bool Player)
{
    using namespace Meadow;
    const bool Strong = Player && Critical;
    const auto &Direction = Player ? BladeTrace.Direction : MonsterTrace.Direction;
    const double Angle = Direction.IsNearlyZero() ? (Player ? -.9 : 3.47) : atan2(Direction.Z, Direction.Y);
    const double Scale = Strong ? 1.25 : 1.;
    auto Ray = [](double A) {return V(0, cos(A), sin(A));};
    const int Seed = 924 + LastEncounter % 163 + int(Player) * 41;
    Mesh Burst(false);
    const Finish Light(0xfff4cc,.74,0,7.2);
    const Finish Hot(Strong ? 0xffc13a : Player ? 0xff9d33 : 0xff6c29,.65,0,3.9);
    const double K = 1-FMath::SmoothStep(.022,.115,Age);
    const double Lance = Scale*(.76+.24*sin(Age*42))*K;
    if(Lance>.001){
        Burst.Oval(V::ZeroVector,V(4.8,8.4,8.4)*Lance,Light,10,true);
        const V Out = Ray(Angle), Up = Ray(Angle+UE_DOUBLE_PI*.5);
        Burst.Stem(V::ZeroVector,Out*(48*Lance),3.2*Lance,.02,Light,6);
        Burst.Stem(V::ZeroVector,-Out*(33*Lance),1.9*Lance,.02,Hot,6);
        for(int S:{-1,1})
            Burst.Stem(V::ZeroVector,Up*(24*Lance*S),2.28*Lance,.02,Light,5);
    }
    Burst.Apply(Player ? Sparks : CounterSparks, Surface);
    SampleImpact(Player ? Chips.Get() : CounterChips.Get(), Age, Angle, Strong ? 2 : Player ? 1 : 3, Seed);
}

#include "Reel.h"
#include "GameplayAssets.h"
#include "SceneCast.h"
#include "Camera/CameraComponent.h"
#include "Channels/MovieSceneChannelProxy.h"
#include "Channels/MovieSceneDoubleChannel.h"
#include "CineCameraComponent.h"
#include "DefaultLevelSequenceInstanceData.h"
#include "LevelSequence.h"
#include "LevelSequenceActor.h"
#include "LevelSequencePlayer.h"
#include "MovieScene.h"
#include "Sections/MovieScene3DTransformSection.h"
#include "Sections/MovieSceneCameraCutSection.h"
#include "Sections/MovieSceneDoubleSection.h"
#include "Tracks/MovieScene3DTransformTrack.h"
#include "Tracks/MovieSceneCameraCutTrack.h"
#include "Tracks/MovieSceneDoubleTrack.h"
#include "Tracks/MovieSceneVectorTrack.h"

AQuestSceneHero::AQuestSceneHero()
{
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Feet"));
}
AQuestSceneLight::AQuestSceneLight()
{
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Middle"));
    const Cinema::Mood Usual;
    for (const auto &Dial : Cinema::TintDials())
        this->*Dial.On = Usual.*Dial.Of;
}

namespace Cinema
{
#define DIAL(Mark, Own, Name, Loose) {TEXT(#Name), &Mark::Name, &Own::Name, Loose}
TConstArrayView<Dial<AQuestSceneHero, Actor>> HeroDials()
{
    static const Dial<AQuestSceneHero, Actor> All[] = {
        DIAL(AQuestSceneHero, Actor, Walk, .01), DIAL(AQuestSceneHero, Actor, Stow, .01),   DIAL(AQuestSceneHero, Actor, Bear, .01),
        DIAL(AQuestSceneHero, Actor, Look, .2),  DIAL(AQuestSceneHero, Actor, Nod, .2),     DIAL(AQuestSceneHero, Actor, Lean, .2),
        DIAL(AQuestSceneHero, Actor, Gather, .01), DIAL(AQuestSceneHero, Actor, Reach, .01),
        DIAL(AQuestSceneHero, Actor, Kneel, .005), DIAL(AQuestSceneHero, Actor, Dive, .2),   DIAL(AQuestSceneHero, Actor, Aloft, .005),
        DIAL(AQuestSceneHero, Actor, LeadToe, .3), DIAL(AQuestSceneHero, Actor, RearToe, .3),
        DIAL(AQuestSceneHero, Actor, Twist, .2),   DIAL(AQuestSceneHero, Actor, Bank, .2),
        DIAL(AQuestSceneHero, Actor, Breath, .02), DIAL(AQuestSceneHero, Actor, Shrug, .1),  DIAL(AQuestSceneHero, Actor, Tip, .2),
        DIAL(AQuestSceneHero, Actor, Lids, .02),   DIAL(AQuestSceneHero, Actor, Glance, .03), DIAL(AQuestSceneHero, Actor, Raise, .03)};
    return All;
}
TConstArrayView<Dial<AQuestSceneLight, Mood>> LightDials()
{
    static const Dial<AQuestSceneLight, Mood> All[] = {
        DIAL(AQuestSceneLight, Mood, Sun, .03),   DIAL(AQuestSceneLight, Mood, SunYaw, .05),  DIAL(AQuestSceneLight, Mood, SunPitch, .05),
        DIAL(AQuestSceneLight, Mood, Sky, .02),   DIAL(AQuestSceneLight, Mood, Shadows, 1.),  DIAL(AQuestSceneLight, Mood, Face, .02),
        DIAL(AQuestSceneLight, Mood, Rim, .02),   DIAL(AQuestSceneLight, Mood, Bounce, .02),  DIAL(AQuestSceneLight, Mood, Fill, .02),
        DIAL(AQuestSceneLight, Mood, Veil, 1.),   DIAL(AQuestSceneLight, Mood, Density, .001), DIAL(AQuestSceneLight, Mood, Haze, .004),
        DIAL(AQuestSceneLight, Mood, Bloom, .01), DIAL(AQuestSceneLight, Mood, Vignette, .004)};
    return All;
}
TConstArrayView<Dial<AQuestSceneLight, Mood, FLinearColor>> TintDials()
{
    static const Dial<AQuestSceneLight, Mood, FLinearColor> All[] = {
        DIAL(AQuestSceneLight, Mood, SunTint, .002), DIAL(AQuestSceneLight, Mood, RimTint, .002),
        DIAL(AQuestSceneLight, Mood, BounceTint, .002), DIAL(AQuestSceneLight, Mood, Air, .002)};
    return All;
}
#undef DIAL

namespace
{
FGuid Tagged(const UMovieScene &Scene, FName Tag)
{
    const auto *Found = Scene.AllTaggedBindings().Find(Tag);
    return Found && Found->IDs.Num() ? Found->IDs[0].GetGuid() : FGuid();
}
template <class T> T *Bound(ULevelSequencePlayer &Player, const UMovieScene &Scene, FName Tag)
{
    const auto *Found = Scene.AllTaggedBindings().Find(Tag);
    if (Found && Found->IDs.Num())
        for (UObject *Object : Player.GetBoundObjects(Found->IDs[0]))
            if (T *Cast = ::Cast<T>(Object))
                return Cast;
    return nullptr;
}
// What the track says at this time, apart from anything laid on top of it.
double Said(const UMovieSceneTrack *Track, int Channel, FFrameTime Time)
{
    double Value = 0.;
    if (Track)
        for (const UMovieSceneSection *Part : Track->GetAllSections())
        {
            const auto Blend = Part->GetBlendType();
            if ((Blend.IsValid() && Blend.Get() != EMovieSceneBlendType::Absolute) || !Part->GetRange().Contains(Time.FrameNumber))
                continue;
            const auto Curves = Part->GetChannelProxy().GetChannels<FMovieSceneDoubleChannel>();
            if (Curves.IsValidIndex(Channel))
                Curves[Channel]->Evaluate(Time, Value);
        }
    return Value;
}
} // namespace

Script::Script(TArray<TPair<const TCHAR *, double>> Written) : Lines(MoveTemp(Written))
{
    for (const auto &Line : Lines)
        At.Add(Line.Value);
}
bool Script::Read(const TMap<FName, double> &Marks)
{
    for (int I = 0; I < Lines.Num(); ++I)
    {
        const double *Found = Marks.Find(Lines[I].Key);
        if (!Found || (I && *Found <= At[I - 1]))
            return false;
        At[I] = *Found;
    }
    return true;
}
namespace
{
// From one row of times to the other. Outside the marks both run at the same pace.
double Across(double T, int Num, TFunctionRef<double(int)> From, TFunctionRef<double(int)> To)
{
    if (!Num || T >= From(Num - 1))
        return Num ? T - From(Num - 1) + To(Num - 1) : T;
    if (T <= 0.)
        return T;
    int I = 0;
    while (T > From(I))
        ++I;
    const double A = I ? From(I - 1) : 0., B = I ? To(I - 1) : 0.;
    return B + (T - A) * (To(I) - B) / (From(I) - A);
}
} // namespace
double Script::Story(double T) const
{
    return Across(T, At.Num(), [this](int I) { return At[I]; }, [this](int I) { return Lines[I].Value; });
}
double Script::Now(double T) const
{
    return Across(T, At.Num(), [this](int I) { return Lines[I].Value; }, [this](int I) { return At[I]; });
}

// The steps follow from the way that the hero goes, for the stride of whoever is
// playing. A walk that ends before the cut ends on a full step. Whoever moves
// without walking is thrown, dragged or in the air, and takes no steps.
void Trek::Measure(TConstArrayView<V> Feet, TConstArrayView<double> Cuts)
{
    Far.SetNumZeroed(Feet.Num());
    Full.SetNumZeroed(Feet.Num());
    const auto Walks = [this](int I) { return Walk.IsValidIndex(I) && Walk[I] > 1e-4; };
    // The next walk gets its own count a moment before it starts, while both boots are down.
    constexpr int Early = Rate * .1;
    const auto Anew = [&](int I) {
        if (I < 1 || Walks(I) || !Walks(I + Early))
            return false;
        for (int J = I; J < I + Early; ++J)
            if (Walks(J))
                return false;
        return true;
    };
    for (int I = 0, From = 0; I < Feet.Num(); ++I)
    {
        const double T = I / Rate;
        const bool Fresh = I && (Anew(I) || Cuts.ContainsByPredicate([&](double Cut) { return Cut > T - 1. / Rate + 1e-6 && Cut <= T + 1e-6; }));
        if (Fresh)
            From = I;
        else if (I)
            Far[I] = Far[I - 1] + (Walks(I) || Walks(I - 1) ? FVector::Dist2D(Feet[I], Feet[I - 1]) : 0.);
        const bool Over = I + 1 == Feet.Num() || Anew(I + 1) || Cuts.ContainsByPredicate([&](double Cut) { return Cut > T + 1e-6 && Cut <= T + 1. / Rate + 1e-6; });
        if (!Over)
            continue;
        int Stop = I;
        while (Stop > From && Far[Stop] - Far[Stop - 1] < 2. / Rate)
            --Stop;
        const bool Stops = I - Stop > Rate * .05;
        const double Whole = Stops ? Far[Stop] : 0.;
        for (int J = From; J <= I; ++J)
        {
            Far[J] -= Whole;
            Full[J] = Stops ? 100. : 0.;
        }
    }
}
double Trek::Steps(double T) const
{
    if (Far.IsEmpty())
        return 0.;
    const double At = FMath::Clamp(T * Rate, 0., Far.Num() - 1.);
    const int I = FMath::FloorToInt(At + 1e-6), J = FMath::Min(I + 1, Far.Num() - 1);
    // Never blend across a cut, where the hero is somewhere else.
    const bool Same = Full[I] == Full[J] && FMath::Abs(Far[J] - Far[I]) < 20.;
    return Full[I] + (Same ? FMath::Lerp(Far[I], Far[J], At - I) : Far[I]) / Actor::StepLength;
}
// Half a step after one boot comes the other.
TArray<double> Trek::Footfalls() const
{
    TArray<double> Heard;
    for (int I = 1; I < Far.Num(); ++I)
    {
        const double T = I / Rate, Now = Steps(T) * 2., Was = Steps(T - 1. / Rate) * 2.;
        if (Walk[I] > .02 && FMath::FloorToInt(Now) > FMath::FloorToInt(Was) && Now - Was < .2)
            Heard.Add(T);
    }
    return Heard;
}

TSharedPtr<Reel> Reel::Open(const TCHAR *Path)
{
    return FromSequence(LoadObject<ULevelSequence>(nullptr, Path));
}

TSharedPtr<Reel> Reel::FromSequence(ULevelSequence *Found)
{
    if (!Found || !Found->GetMovieScene())
        return nullptr;
    auto Made = MakeShared<Reel>();
    Made->Sequence.Reset(Found);
    const UMovieScene &Scene = *Found->GetMovieScene();
    const FFrameRate Ticks = Scene.GetTickResolution();
    for (const auto &Mark : Scene.GetMarkedFrames())
        Made->Marks.Add(*Mark.Label, Ticks.AsSeconds(Mark.GetStartFrame()));
    Made->First = Ticks.AsSeconds(Scene.GetPlaybackRange().GetLowerBoundValue());
    Made->Last = Ticks.AsSeconds(Scene.GetPlaybackRange().GetUpperBoundValue() - 1);
    if (const auto *Cutting = Cast<UMovieSceneCameraCutTrack>(Scene.GetCameraCutTrack()))
        for (const UMovieSceneSection *Part : Cutting->GetAllSections())
            Made->Cuts.Add(Ticks.AsSeconds(Part->GetInclusiveStartFrame()));
    Made->Cuts.Sort();
    const auto Follow = [&](const FGuid &Who, Trek &Way) {
        if (!Who.IsValid())
            return; // Nobody of this name. Some sequences only have a camera.
        const auto *Feet = Scene.FindTrack<UMovieScene3DTransformTrack>(Who);
        const auto *Walk = Scene.FindTrack<UMovieSceneDoubleTrack>(Who, TEXT("Walk"));
        TArray<V> Places;
        for (int I = 0; I <= FMath::FloorToInt(Made->Last * Trek::Rate); ++I)
        {
            const FFrameTime Time = Ticks.AsFrameTime(I / Trek::Rate);
            Places.Add(V(Said(Feet, 0, Time), Said(Feet, 1, Time), Said(Feet, 2, Time)));
            Way.Walk.Add(Said(Walk, 0, Time));
        }
        Way.Measure(Places, Made->Cuts);
        TArray<TPair<const UMovieSceneTrack *, double Actor::*>> Turns;
        for (const auto &Dial : HeroDials())
            if (const auto *Track = Scene.FindTrack<UMovieSceneDoubleTrack>(Who, Dial.Name))
                Turns.Emplace(Track, Dial.Of);
        TArray<TPair<const UMovieSceneTrack *, V Actor::*>> Shifts = {{Feet, &Actor::Feet}};
        for (const auto &[Name, Of] : {TPair<const TCHAR *, V Actor::*>{TEXT("Palm"), &Actor::Palm}, {TEXT("Sway"), &Actor::Sway}, {TEXT("Lead"), &Actor::Lead}, {TEXT("Rear"), &Actor::Rear}})
            if (const auto *Track = Scene.FindTrack<UMovieSceneDoubleVectorTrack>(Who, Name))
                Shifts.Emplace(Track, Of);
        Way.Hero = [Kept = TStrongObjectPtr<ULevelSequence>(Found), Ticks, Feet, Turns, Shifts](double T) {
            const FFrameTime Time = Ticks.AsFrameTime(T);
            Actor Then;
            Then.Heading = Said(Feet, 5, Time);
            for (const auto &[Track, Of] : Turns)
                Then.*Of = Said(Track, 0, Time);
            for (const auto &[Track, Of] : Shifts)
                Then.*Of = V(Said(Track, 0, Time), Said(Track, 1, Time), Said(Track, 2, Time));
            return Then;
        };
    };
    Follow(Tagged(Scene, TEXT("Hero")), Made->Way);
    if (const FGuid Other = Tagged(Scene, TEXT("Guest")); Other.IsValid())
        Follow(Other, *(Made->Way.Guest = MakeShared<Trek>()));
    return Made;
}

// What a camera of the sequence shows, seen from the middle of the set.
static void Read(const UCameraComponent &Eye, const V &Middle, Lens &Out)
{
    Out.Eye = Eye.GetComponentLocation() - Middle;
    Out.Roll = Eye.GetComponentRotation().Roll;
    Out.View = Eye.FieldOfView;
    if (const auto *Cine = Cast<UCineCameraComponent>(&Eye))
    {
        Out.Focus = Cine->FocusSettings.ManualFocusDistance;
        Out.Stop = Cine->CurrentAperture;
    }
    Out.Target = Out.Eye + Eye.GetForwardVector() * FMath::Max(1., Out.Focus);
}

Reel::~Reel()
{
    Stop();
}

bool Reel::Seat(UWorld *World, const FTransform &Origin, double From, bool Cut)
{
    ALevelSequenceActor *Made = nullptr;
    FMovieSceneSequencePlaybackSettings How;
    How.bPauseAtEnd = true;
    // However it ends, the game gets back what the scene took.
    How.FinishCompletionStateOverride = EMovieSceneCompletionModeOverride::ForceRestoreState;
    How.bDisableCameraCuts = !Cut;
    Player = ULevelSequencePlayer::CreateLevelSequencePlayer(World, Sequence.Get(), How, Made);
    Host = Made;
    if (!Player.IsValid() || !Made)
        return false;
    // The set stands far from the road. The sequence counts from its middle.
    Made->bOverrideInstanceData = true;
    if (auto *Data = Cast<UDefaultLevelSequenceInstanceData>(Made->DefaultInstanceData))
        Data->TransformOrigin = Origin;
    Hold(From);
    return true;
}

bool Reel::Lead(UWorld *World, const FTransform &Origin)
{
    return Seat(World, Origin, First, false) && Lens();
}

bool Reel::Look(double T, Cinema::Lens &Out)
{
    Hold(T);
    const auto *Eye = Lens();
    if (Eye)
        Read(*Eye, CastChecked<UDefaultLevelSequenceInstanceData>(Host->DefaultInstanceData)->TransformOrigin.GetLocation(), Out);
    return Eye != nullptr;
}

bool Reel::Start(UWorld *World, const FTransform &Origin, double From)
{
    if (!Seat(World, Origin, From, true))
        return false;
    const UMovieScene &Scene = *Sequence->GetMovieScene();
    Hero = Bound<AQuestSceneHero>(*Player, Scene, TEXT("Hero"));
    Guest = Bound<AQuestSceneHero>(*Player, Scene, TEXT("Guest"));
    Light = Bound<AQuestSceneLight>(*Player, Scene, TEXT("Light"));
    const bool Whole = Hero.IsValid() && Light.IsValid() && Lens();
    if (!Whole)
        UE_LOG(LogTemp, Error, TEXT("Quest sequence %s: hero %d, light %d, camera %d"), *Sequence->GetName(), Hero.IsValid(), Light.IsValid(), Lens() != nullptr);
    return Whole;
}

void Reel::Roll()
{
    if (Player.IsValid())
        Player->Play();
}

void Reel::Hold(double T)
{
    if (!Player.IsValid())
        return;
    if (Player->IsPlaying())
        Player->Pause();
    const FFrameRate Shown = Player->GetFrameRate();
    Player->SetPlaybackPosition(FMovieSceneSequencePlaybackParams(Shown.AsFrameTime(FMath::Clamp(T, First, Last)), EUpdatePositionMethod::Jump));
}

bool Reel::Rolling() const
{
    return Player.IsValid() && Player->IsPlaying();
}
double Reel::Now() const
{
    return Player.IsValid() ? Player->GetCurrentTime().AsSeconds() : 0.;
}
UCameraComponent *Reel::Lens() const
{
    if (!Player.IsValid())
        return nullptr;
    if (auto *Shown = Player->GetActiveCameraComponent())
        return Shown;
    // Nobody looks through it, as in a test. Ask the cut.
    if (const auto *Id = Camera(*Sequence->GetMovieScene(), Now()))
        for (UObject *Found : Player->GetBoundObjects(*Id))
            if (const auto *Actor = Cast<AActor>(Found))
                return Actor->FindComponentByClass<UCameraComponent>();
    return nullptr;
}
const FMovieSceneObjectBindingID *Reel::Camera(const UMovieScene &Scene, double T)
{
    const FFrameNumber At = Scene.GetTickResolution().AsFrameTime(T).RoundToFrame();
    if (const auto *Cutting = Cast<UMovieSceneCameraCutTrack>(Scene.GetCameraCutTrack()))
        for (const UMovieSceneSection *Part : Cutting->GetAllSections())
            if (Part->GetRange().Contains(At))
                return &CastChecked<UMovieSceneCameraCutSection>(Part)->GetCameraBindingID();
    return nullptr;
}
int Reel::Angle(double T) const
{
    // The first camera is the one for a player who is away. It gets the last
    // number, so that the story starts at one.
    const int Shown = Cuts.FindLastByPredicate([T](double Cut) { return Cut <= T + 1e-6; });
    return Shown > 0 ? Shown : Cuts.Num();
}

#if QUEST_DEBUG_MENU
FString Reel::BoundHero() const
{
    return GetNameSafe(Hero.Get());
}
#endif

void Reel::See(Shot &Out) const
{
    if (Hero.IsValid() && Light.IsValid() && Host.IsValid())
        See(Out, Now(), *Hero, Guest.Get(), *Light, Lens(), CastChecked<UDefaultLevelSequenceInstanceData>(Host->DefaultInstanceData)->TransformOrigin.GetLocation());
}
void Reel::See(Shot &Out, double T, const AQuestSceneHero &Who, const AQuestSceneHero *Other, const AQuestSceneLight &Glow, const UCameraComponent *Eye, const V &Middle) const
{
    Out.Cut = Angle(T);
    const auto Copy = [&](const AQuestSceneHero &Mark, const Trek &Walked, Actor &Own) {
        Own.Feet = Mark.GetActorLocation() - Middle;
        Own.Heading = Mark.GetActorRotation().Yaw;
        Own.Palm = Mark.Palm;
        Own.Sway = Mark.Sway;
        Own.Lead = Mark.Lead;
        Own.Rear = Mark.Rear;
        Own.Steps = Walked.Steps(T);
        for (const auto &Dial : HeroDials())
            Own.*Dial.Of = Mark.*Dial.On;
    };
    Copy(Who, Way, Out.Hero);
    if (Other && Way.Guest)
        Copy(*Other, *Way.Guest, Out.Guest);
    for (const auto &Dial : LightDials())
        Out.Light.*Dial.Of = Glow.*Dial.On;
    for (const auto &Dial : TintDials())
        Out.Light.*Dial.Of = Glow.*Dial.On;
    if (Eye)
        Read(*Eye, Middle, Out.Camera);
}

void Reel::Steady(Shot &Out) const
{
    if (!Player.IsValid())
        return;
    const UMovieScene &Scene = *Sequence->GetMovieScene();
    const auto *Id = Camera(Scene, Now());
    const auto *Track = Id ? Scene.FindTrack<UMovieScene3DTransformTrack>(Id->GetGuid()) : nullptr;
    if (!Track)
        return;
    const FFrameTime Time = Scene.GetTickResolution().AsFrameTime(Now());
    auto &View = Out.Camera;
    const double Far = (View.Target - View.Eye).Size();
    View.Eye = V(Said(Track, 0, Time), Said(Track, 1, Time), Said(Track, 2, Time));
    View.Roll = Said(Track, 3, Time);
    View.Target = View.Eye + FRotator(Said(Track, 4, Time), Said(Track, 5, Time), 0.).Vector() * Far;
}

void Reel::Stop()
{
    if (Player.IsValid())
        Player->Stop();
    if (Host.IsValid())
        Host->Destroy();
    Player.Reset();
    Host.Reset();
    Hero.Reset();
    Guest.Reset();
    Light.Reset();
}

bool Guide::Open(UWorld *World, const TCHAR *Path, const V &Origin)
{
    Read = Written;
    if (World->IsGameWorld())
    {
        const auto *Assets = World->GetSubsystem<UQuestGameplayAssets>();
        Shown = Reel::FromSequence(Assets ? Cast<ULevelSequence>(Assets->Guides.Find(FSoftObjectPath(Path))) : nullptr);
    }
    else
        Shown = Reel::Open(Path);
    if (Shown && Read.Read(Shown->Marks) && Shown->Lead(World, FTransform(Origin)))
        return true;
    UE_LOG(LogTemp, Error, TEXT("Quest: %s is missing or lacks a mark or a camera. The scene plays without it"), Path);
    Shown.Reset();
    Read = Written;
    return false;
}
} // namespace Cinema

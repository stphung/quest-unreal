#include "Arrivals.h"
#include "Enamel.h"
#include "Meadow.h"
#include "GameplayAudio.h"
#include "Preferences.h"
#include "Stagecraft.h"
#include "Score.h"
#include "Async/Async.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundWaveProcedural.h"
#include "Kismet/GameplayStatics.h"
#include "UnrealClient.h"

namespace Arrival
{
namespace
{
double Ease(double T, double A, double B) { return FMath::SmoothStep(A, B, T); }
double Swell(double T, double A, double B, double C, double D) { return Ease(T, A, B) * (1. - Ease(T, C, D)); }
} // namespace

News Told(const TSharedPtr<FJsonObject> &Frame, const TCHAR *Moment)
{
    const TSharedPtr<FJsonObject> *Now = nullptr;
    News Last;
    if (Frame && Frame->TryGetObjectField(TEXT("moments"), Now))
        for (const auto &Entry : (*Now)->GetArrayField(TEXT("told")))
            if (const auto &Row = Entry->AsArray(); Row[1]->AsString().Equals(Moment))
                Last = {int(Row[0]->AsNumber()), int(Row[4]->AsNumber())};
    return Last;
}

Cinema::Script WrittenWatch()
{
    return Cinema::Script({{TEXT("Down"), 1.45}, {TEXT("Stand"), 2.5}, {TEXT("Cry"), 2.72}, {TEXT("Fight"), Watch::Beats}});
}

Cinema::Script WrittenShore()
{
    return Cinema::Script({{TEXT("Name"), .4}, {TEXT("Look"), 1.1}, {TEXT("Home"), 2.35}, {TEXT("Rest"), 4.75}});
}

Guest Meet(const USkeletalMesh &Body, const Bestiary::Form &Shape, double Size)
{
    const auto &Bones = Body.GetRefSkeleton();
    auto Has = [&](const TCHAR *Bone) { return Bones.FindBoneIndex(Bone) != INDEX_NONE; };
    Guest Who;
    const bool Wings = Has(TEXT("FlightNear")) || Has(TEXT("WingNear"));
    Who.Manner = Has(TEXT("Stem0"))         ? EManner::Burst
                 : Shape.Lift > 0. && Wings ? EManner::Swoop
                 : Shape.Lift > 0.          ? EManner::Gather
                 : Has(TEXT("Coil0")) || Has(TEXT("Ring5")) || Has(TEXT("Snake0")) ? EManner::Crawl
                                            : EManner::Tread;
    Who.Heavy = FMath::Clamp((Shape.Span - 70.) / 85., .7, 1.5);
    const FBoxSphereBounds Frame = Body.GetBounds();
    Who.Tall = FMath::Clamp((Frame.Origin.Z + Frame.BoxExtent.Z) * Size, 120., 380.);
    for (const TCHAR *Part : {TEXT("Axle"), TEXT("Pulley"), TEXT("Heddle"), TEXT("Dial0"), TEXT("Lens"), TEXT("Vortex")})
        Who.Made |= Has(Part);
    for (int I = 0; I < Bones.GetNum(); ++I)
        if (Bones.GetBoneName(I).ToString().EndsWith(TEXT("Foot")))
            Who.Feet.Add(Bones.GetBoneName(I));
    return Who;
}

void Compose(Voices &Out, const Guest &Who, int Zone, int Seed)
{
    using Cinema::Score;
    FRandomStream Pick(Seed * 31 + Zone * 977);
    const double Root = 33. + (Zone * 5) % 9, Big = Who.Heavy;
    {
        // The land holds its breath, and something under it does not.
        Score S(5.2);
        S.Strings(Root, {.1, 3.2, .5, -.2, 1.9, 1.3, .7}, .2);
        S.Strings(Root + 1., {.9, 3.3, .3, .3, 1.8, 1.1, .8}, .3);
        S.Choir(Root + 12. + (Zone % 2 ? 0. : 1.), {1.2, 3.4, .16, 0., 1.6, 1., 1.});
        S.Wind(0., 4.6, 120., 700., [](double T) { return .34 * Swell(T, .1, 2.6, 3.2, 4.6) * (1. + .3 * sin(T * 3.1)); }, .1, .4, Seed + 3);
        if (Who.Manner == EManner::Swoop)
            S.Wind(.4, 2.9, 300., 1900., [](double T) { return .8 * Swell(T, .5, .85, .95, 1.5) + .7 * Swell(T, 1.6, 2.3, 2.45, 2.9); }, .5, .5, Seed + 5);
        if (Who.Manner == EManner::Burst || Who.Manner == EManner::Crawl)
            S.Wind(.3, 3., 30., 160., [&](double T) { return 1.7 * Swell(T, .4, 1.8, 2.2, 2.9) * (.6 + .4 * sin(T * 41. + 3. * sin(T * 13.))); }, .2, .3, Seed + 7);
        if (Who.Manner == EManner::Gather)
            for (int I = 0; I < 5; ++I)
                S.Bell(Root + 36. + 7. * (I % 3) + (I > 2 ? 1. : 0.), .8 + .33 * I, .06, .8 - .3 * I, 2.4);
        S.Horn(Root + 12., {2.5, 3.2, .34, .2, .25, 1.1, .6});
        S.Horn(Root + 19., {2.5, 3.2, .22, -.1, .25, 1.1, .6});
        S.Drum(2.52, .5, 41.);
        S.Finish(Out.Omen);
    }
    {
        Score S(1.8);
        S.Drum(.01, .9, 52. - 13. * Big);
        S.Step(.0, .7, .1, false, Seed);
        S.Crackle(.02, .5, .3, Seed + 9);
        S.Finish(Out.Foot);
    }
    {
        Score S(3.4);
        if (Who.Made)
        {
            // Metal and stone take up a load.
            S.Wind(.0, 1.7, 90., 900., [](double T) { return 1.2 * Swell(T, 0., .3, 1., 1.7) * FMath::Square(sin(T * 38. + 5. * sin(T * 7.))); }, .3, .5, Seed);
            S.Bell(Root + 5., .12, .5, .3, 3.4);
            S.Bell(Root + 11., .3, .34, .1, 2.6);
            S.Cry({.05, 1.9, 38. / Big, .8, 1.5 * Big, .95, .4, .3}, Seed);
        }
        else if (Who.Manner == EManner::Gather)
        {
            S.Cry({.0, 2.3, 118., .55, 1.05, .35, .72, .3}, Seed);
            S.Cry({.08, 2.3, 171., .3, .86, .3, .8, -.4}, Seed + 1);
            for (double Note : {24., 25., 30.})
                S.Choir(Root + Note, {.0, 1.1, .3, .2, .3, 1.5, 1.2});
        }
        else if (Who.Manner == EManner::Swoop)
        {
            S.Cry({.0, 1.7, 236. / Big, .8, .62, .7, .3, .35}, Seed);
            S.Cry({.03, 1.9, 74. / Big, .55, 1.2, .8, .35, .25}, Seed + 1);
        }
        else if (Who.Manner == EManner::Burst)
        {
            S.Cry({.0, 1.9, 66. / Big, .8, 1.35, 1., .5, .3}, Seed);
            S.Crackle(.0, 1.3, .9, Seed + 2);
        }
        else
        {
            S.Cry({.0, 1.6 + .5 * Big, Pick.FRandRange(72.f, 96.f) / Big, .9, .95 * Big, .72, .28, .3}, Seed);
            S.Cry({.02, 1.5 + .4 * Big, Pick.FRandRange(40.f, 48.f) / Big, .6, 1.4 * Big, .9, .3, .2}, Seed + 1);
        }
        S.Finish(Out.Cry);
    }
}

void Weather::Add(double Now, EStir Kind, V Place, double Power, int Dust, int Clods, const Soil &Earth, double Body)
{
    FLinearColor Dye = Earth.Dust;
    Dye.A = float(Earth.Fire);
    const double Thick = Body > 0. ? Body : Earth.Wet ? .2 : .34;
    All[Next++ % Room] = {Now, Place, Kind, Power, Thick, FMath::Min(Dust, 26), FMath::Min(Clods, 14), Pick.RandRange(1, 180), Dye};
}

double Watch::Approach() const
{
    switch (Who.Manner)
    {
    case EManner::Gather:
    case EManner::Burst:
        return 0.;
    case EManner::Swoop:
        return FMath::Square(1. - Ease(Beat, .7, 2.55));
    default:
        break;
    }
    const bool Feet = Who.Manner == EManner::Tread;
    double P = FMath::Clamp((Beat - (Feet ? .15 : .45)) / (Feet ? 2.4 : 2.1), 0., 1.);
    P = P < .8 ? P / .9 : 1. - FMath::Square(1. - P) / .36;
    // Each step carries the weight over, and then takes it.
    if (Feet)
        P -= .052 * sin(P * UE_DOUBLE_TWO_PI * 5.) * (1. - P);
    return 1. - P;
}

double Watch::Rear() const
{
    const double Up = Swell(Beat, 2.52, 2.86, 3.12, 3.42);
    return Up > .002 ? .212 * Up + .006 * Up * sin(Beat * 71.) : 100.;
}

V Watch::Off() const
{
    if (Who.Manner == EManner::Swoop)
    {
        const double Down = 1. - Ease(Beat, .9, 2.5);
        return V(170. * Down * (Seed & 1 ? 1. : .4), 0., 330. * Down * Down + 60. * Down);
    }
    if (Who.Manner == EManner::Burst)
    {
        const double T = FMath::Clamp((Beat - 1.62) / .55, 0., 1.), Over = 1. + 1.9 * FMath::Pow(T - 1., 3.) + .9 * FMath::Square(T - 1.);
        return V(0., 0., -(Who.Tall + 40.) * (1. - Over));
    }
    if (Who.Manner == EManner::Gather)
        return V(60. * (1. - Ease(Beat, 1.2, 2.6)), 0., 46. * (1. - Ease(Beat, 1.4, 2.7)));
    return V::ZeroVector;
}

double Landfall::Look(double Clock) const
{
    // Out to the far side first, and slowly along the horizon.
    const double T = Story(Clock);
    return -46. * Swell(T, 1.1, 1.9, 2.3, 3.1) - 15. * Swell(T, 2.1, 2.8, 3.1, 3.7);
}
double Landfall::Breath(double Clock) const { return Swell(Story(Clock), 1.9, 2.75, 3., 3.7); }

// A few bars for a land. Warm ones open upward, and hot or wild ones stay low.
void Welcome(TArray<int16> &Out, int Zone, const Soil &Earth)
{
    using Cinema::Score;
    Score S(7.6);
    const bool Dark = Earth.Fire > .2 || Earth.Day.B > Earth.Day.R * 1.25f;
    const double Root = 38. + (Zone * 7) % 12 - (Dark ? 5. : 0.), Third = Dark ? 3. : 4., Lift = Dark ? 8. : 9.;
    S.Wind(0., 7., 160., 1500., [](double T) { return .42 * Swell(T, .1, 1.1, 2.4, 6.6) * (1. + .25 * sin(T * 1.9)); }, -.1, .5, Zone * 3 + 1);
    for (double Note : {0., 7., 12., 12. + Third})
        S.Strings(Root + Note, {.1, 4.4, .34, -.3 + .05 * Note, 1.2, 1.9, .7}, .42);
    for (double Note : {Lift - 12., Third + Lift, 12. + (Dark ? 3. : 4.)})
        S.Strings(Root + Note, {2.6, 6.1, .3, .3 - .04 * Note, 1.1, 2.2, .8}, .5);
    S.Choir(Root + 24., {1., 5.6, .17, 0., 1.5, 2., 1.});
    S.Choir(Root + 24. + Third, {1.6, 5.6, .13, .3, 1.5, 2., 1.});
    // Three notes that climb, and one that stays.
    const double Tune[] = {12., 19., 24., 24. + Third};
    const double When[] = {.7, 1.25, 1.8, 2.75};
    for (int I = 0; I < 4; ++I)
        S.Horn(Root + Tune[I], {When[I], I < 3 ? When[I + 1] + .1 : 5.4, .4, .1, .16, I < 3 ? .35 : 1.7, .7});
    for (int I = 0; I < 5; ++I)
        S.Harp(Root + 24. + (I % 3 == 0 ? 0. : I % 3 == 1 ? Third : 7.) + 12. * (I / 3), 1.7 + .16 * I, .16, .5 - .2 * I);
    S.Drum(.62, .34, 46.);
    S.Drum(1.74, .42, 44.);
    S.Finish(Out);
}

double Watch::Brace() const { return Coming ? Swell(Beat, .25, 1.3, 3.35, 3.75) : 0.; }
double Watch::Shield() const { return Coming ? Swell(Beat, 2.66, 2.92, 3.1, 3.45) : 0.; }
} // namespace Arrival


// Short sounds of the road. The player's level for effects applies.
void AMeadowHUD::PlayCue(const TArray<int16> &Samples, float Gain, bool Welcome)
{
    using namespace Arrival;
    if (Samples.IsEmpty() || !GetWorld()->AllowAudioPlayback())
        return;
    auto *Wave = NewObject<USoundWaveProcedural>();
    Wave->SetSampleRate(Cinema::SampleRate);
    Wave->NumChannels = 2;
    Wave->Duration = Samples.Num() / 2. / Cinema::SampleRate;
    Wave->bLooping = false;
    Wave->QueueAudio(reinterpret_cast<const uint8 *>(Samples.GetData()), Samples.Num() * sizeof(int16));
    if (auto *Audio = GetWorld()->GetSubsystem<UQuestGameplayAudio>())
        Audio->Arrival(Wave, Gain, Welcome);
    else
        UGameplayStatics::PlaySound2D(this, Wave, Gain * QuestPreferences::Volume(QuestPreferences::ESound::Effects));
}

// Give the road's camera to a sequence by this much. Both begin and end with the
// ordinary picture, so all of it can always go back at once.
void AMeadowHUD::LendRoad(const Cinema::Lens &Seen, double Part)
{
    using namespace Arrival;
    auto *Glass = RoadCamera->GetCameraComponent();
    auto &Look = Glass->PostProcessSettings;
    const FQuat Turn = FQuat::Slerp(RoadCamera->GetActorQuat(), (Seen.Target - Seen.Eye).Rotation().Quaternion(), Part);
    RoadCamera->SetActorLocationAndRotation(FMath::Lerp(RoadCamera->GetActorLocation(), Seen.Eye, Part), Turn);
    Glass->SetFieldOfView(float(FMath::Lerp(double(Glass->FieldOfView), Seen.View, Part)));
    Look.DepthOfFieldFocalDistance = float(FMath::Lerp(double(Look.DepthOfFieldFocalDistance), Seen.Focus, Part));
    Look.DepthOfFieldFstop = float(FMath::Lerp(double(Look.DepthOfFieldFstop), Seen.Stop, Part));
    RoadLent = true;
}

// Runs once the road is set, on the picture that is being shown.
void AMeadowHUD::AwaitGuardian()
{
    using namespace Arrival;
    auto &G = GateGuard;
    auto *Glass = RoadCamera->GetCameraComponent();
    auto &Look = Glass->PostProcessSettings;
    if (RoadLent)
    {
        RoadCamera->SetActorRotation(FRotator(-9, 0, 0));
        Glass->SetFieldOfView(38);
        Look.DepthOfFieldFstop = 3.85f;
        Look.AutoExposureBias = 0.f;
        Look.VignetteIntensity = .28f;
        FaceLight->SetIntensity(2.02f);
        RoadLent = false;
    }
    const bool Away = Staged.IsSet() || AtDeep || AtRoster || Reviewing || BoardCoversWorld() || FilmsClosed();
    const bool Road = !Away && !Film && LastScene.Z == 0 && OnLocation && Travel >= 1.f;
    const FString Foe = Run.Text(TEXT("enemy"));
    const bool Met = !Foe.IsEmpty();
    const auto News = Told(Run.Frame, TEXT("ZoneBoss"));
    // The one before it is still named for as long as it falls. A number that has
    // left belongs to an earlier try, whatever other boss is up now.
    const bool Boss = Run.Flag(TEXT("boss")) && LastScene.Z == 0 && News.Zone == LastScene.X && News.Number > G.Gone &&
                      (!Met || Foe == Run.Text(TEXT("guardian")));

    // The fights before it tell how long this hero rests.
    if (Met && G.RestSince >= 0.)
        G.Rested = FMath::Clamp(Clock - G.RestSince, .1, 4.), G.RestSince = -1.;
    else if (!Met && G.RestSince < 0.)
        G.RestSince = Clock;

    if (Road && Run.Number(TEXT("subId")) == Run.Number(TEXT("subCount")) && G.Drafted != LastScene && !G.Draft.IsValid())
    {
        // Have the body, the voice and the camera ready before anybody needs them.
        const auto Form = Bestiary::Identify(Run.Text(TEXT("guardian")), FString(), true, LastScene.X);
        GuardianRequest.Start(Cinema::BodyPath(Form));
        if (GuardianRequest.State() != QuestAssets::EState::Pending)
        {
            G.Drafted = LastScene;
            G.Guide.Open(GetWorld(), WatchReel, V::ZeroVector);
        }
        if (auto *GuardianMesh = GuardianRequest.Get())
        {
            G.Who = Meet(*GuardianMesh, Form, 1.13);
            G.Seed = ++G.Turn * 7 + LastScene.X;
            G.Sounds = MakeShared<Voices, ESPMode::ThreadSafe>();
            G.Draft = Async(EAsyncExecution::ThreadPool, [Out = G.Sounds, Who = G.Who, Zone = LastScene.X, Seed = G.Seed]() { Compose(*Out, Who, Zone, Seed); });
        }
    }
    else
        GuardianRequest.Reset();

    if (G.Present && !Boss)
    {
        G.Waved = Clock;
        // Its name goes with it.
        G.NamedAt = FMath::Min(G.NamedAt, Clock - 2.);
        G.Gone = G.Number;
        G.Coming = G.Present = false;
    }
    if (Boss && G.Number != News.Number)
    {
        // Whoever looks at something else now misses it. The fight goes on.
        G.Number = News.Number;
        G.Present = true;
        G.Coming = Road;
        G.Lens = 1.;
        G.Name = Run.Text(TEXT("guardian"));
        G.Began = Clock;
        G.Beat = G.Second = 0.;
        G.Cried = G.Struck = G.Seen = false;
        G.Heights.Reset();
        G.Seed = ++G.Turn * 7 + LastScene.X;
        if (G.Coming && G.Draft.IsValid() && G.Draft.IsReady() && !Met)
            PlayCue(G.Sounds->Omen, .8f);
    }
    if (G.Draft.IsValid() && G.Draft.IsReady() && G.Drafted != LastScene)
        G.Draft = {};

    const double Dt = FMath::Clamp(double(Clock - GuardianClock), 0., .1);
    GuardianClock = Clock;
    G.Coming &= Road;
    if (G.Coming)
    {
        // Quest alone decides when the first blow falls. Always run toward it.
        const double Swing = FMath::Clamp(Run.Frame->GetNumberField(TEXT("swingSeconds")), .1, 1.5);
        if (Met && !G.Seen)
            G.Seen = true, G.Due = Clock + Swing + ContactTime;
        else if (!Met)
            G.Due = FMath::Max(G.Began + G.Rested, double(Clock) + .05) + Swing + ContactTime;
        if (G.Seen && !Blows.IsEmpty())
            G.Due = Blows[0].When;
        const double Left = FMath::Max(G.Due - Clock, .001), Whole = G.Guide.Now(Watch::Beats);
        G.Second = FMath::Min(Whole, G.Second + Dt * (Whole - G.Second) / Left);
        G.Beat = G.Guide.Story(G.Second);
        if (G.Beat >= Watch::Beats - .02 || (G.Seen && Blows.IsEmpty() && FMath::Min(HitTime / SwingRate, HurtTime) < SpawnTime && Clock - G.Began > .5))
            G.Coming = false;
    }
    if (Away)
    {
        G.Gloom = 0.;
        return;
    }

    // The light goes out of the land, and comes back when the guardian falls.
    const double Goal = !G.Present ? 0. : G.Coming ? Ease(G.Beat, .1, 1.9) : .42;
    G.Gloom = FMath::Lerp(Goal, G.Gloom, exp(-Dt * (G.Present ? 5. : 1.7)));
    if (G.Gloom > .001)
    {
        const double Dim = G.Gloom, Break = Swell(Clock - G.Waved, .1, .7, .9, 2.2) * .25;
        KeyLight->SetIntensity(KeyLight->Intensity * (1. - .52 * Dim + Break));
        Sky->SetIntensity(Sky->Intensity * (1. - .36 * Dim));
        LaneLight->SetIntensity(LaneLight->Intensity * (1. - .7 * Dim));
        FaceLight->SetIntensity(2.02 * (1. - .2 * Dim));
        RimLight->SetIntensity(RimLight->Intensity * (1. + 1. * Dim));
        AirVeil->SetFogInscatteringColor(FLinearColor(AirVeil->FogInscatteringLuminance) * (1. - .5 * Dim));
        AirVeil->SetFogDensity(AirVeil->FogDensity * (1. + .8 * Dim));
        Look.AutoExposureBias = -.32 * Dim;
        Look.VignetteIntensity = .28 + .2 * Dim;
        RoadLent = true;
    }
    if (!QuestPreferences::ReducedMotion() && G.Coming)
        Gusts += Dt * (.8 * Ease(G.Beat, .2, 2.) + 2.6 * G.Shield());

    // Down to the ground beside the hero, looking up at what comes. A key sends the
    // camera home at once, and it stays there.
    const bool Calm = QuestPreferences::ReducedMotion() || (!Shore.Quiet && Run.Object(TEXT("panel")).IsValid());
    const bool Free = G.Coming && !Calm && GuardianHurry < G.Began;
    if (!Free)
        G.Lens *= exp(-Dt * 16.);
    Cinema::Lens Seen;
    const double Part = G.Lens * (1. - FocusAmount);
    if (G.Present && Part > .0005 && G.Guide.See(G.Second, Seen))
    {
        // How far down it is tells how much the size of this one and the side count.
        const double Down = FMath::Clamp((365. - Seen.Eye.Z) / 291., 0., 1.);
        Seen.Eye.Y += (G.Seed % 3 - 1) * 60. * Down;
        Seen.Target.Z += (.2 * (G.Who.Tall - 200.) + (G.Who.Manner == EManner::Gather ? 20. * Swell(G.Beat, 2.4, 3.1, 3.3, 3.9) : 0.)) * Down;
        LendRoad(Seen, Part);
    }
    else
        SetFoot(Dt, Calm);
    const double Since = Clock - G.JoltAt, Shake = Calm ? 0. : G.Jolt * exp(-7.5 * Since) * sin(Since * 58.);
    if (FMath::Abs(Shake) > .01)
        RoadCamera->AddActorWorldOffset(RoadCamera->GetActorQuat().RotateVector(V(0., .4 * Shake, Shake)));
}

// Runs before Quest gets its keys, because the first one belongs to the card
// that nobody has seen yet.
void AMeadowHUD::HoldNews()
{
    using namespace Arrival;
    auto &L = Shore;
    const auto Land = Told(Run.Frame, TEXT("NewRegion"));
    if (Land.Number != L.Due)
    {
        L.Due = Land.Number;
        L.Since = Clock;
    }
    const TSharedPtr<FJsonObject> *Story = nullptr;
    const auto Panel = Run.Object(TEXT("panel"));
    const bool Honor = Panel && Panel->TryGetObjectField(TEXT("decision"), Story) && (*Story)->GetStringField(TEXT("mode")).Equals(TEXT("AchievementUnlocked"));
    const double Until = L.Walked == Land.Number && L.At > L.Since ? L.At + L.Guide.Now(4.6) : L.Since + 5.;
    // The menu lies over all of this. Whatever is chosen there must get through.
    L.Quiet = Land.Number && Honor && Clock < Until && GuardianHurry < L.Since && !GameMenu.IsOpen() && !Film && !FilmsClosed() && !QuestPreferences::ReducedMotion();
    auto *Keys = Cast<UQuestViewport>(GetWorld()->GetGameViewport());
    if (!L.Quiet || !Keys)
        return;
    for (const FString &Command : TArray<FString>(MoveTemp(Keys->Commands)))
        if (Command.StartsWith(TEXT("Debug:")))
            Keys->Commands.Add(Command);
        else
            GuardianHurry = Clock, L.Quiet = false;
}

// Is this the first walk into a land that nobody of this account has seen? Only
// while it is news. A retreat and another visit later are ordinary walks.
bool AMeadowHUD::EntersNewLand(FIntVector Scene) const
{
    using namespace Arrival;
    const auto Land = Told(Run.Frame, TEXT("NewRegion"));
    return Land.Number && Land.Zone == Scene.X && Land.Number != Shore.Walked && Scene.Z == 0 && FromScene.Z == 0 && FromScene.X != Scene.X &&
           (Land.Number != Shore.Due || Clock - Shore.Since < 8.) && !Film && !FilmsClosed() && !QuestPreferences::ReducedMotion();
}

void AMeadowHUD::ReachLand(FIntVector Scene)
{
    using namespace Arrival;
    auto &L = Shore;
    L.Zone = Scene.X;
    L.Walked = Told(Run.Frame, TEXT("NewRegion")).Number;
    L.At = TravelStart + WalkPath.Cut * TravelDuration;
    L.Sung = false;
    L.Guide.Open(GetWorld(), ShoreReel, V::ZeroVector);
    L.Theme = MakeShared<TArray<int16>, ESPMode::ThreadSafe>();
    L.Draft = Async(EAsyncExecution::ThreadPool, [Out = L.Theme, Zone = Scene.X, Earth = Ground(Scene, Destination)]() { Welcome(*Out, Zone, Earth); });
}

// The first steps in a new land.
void AMeadowHUD::SetFoot(double Dt, bool Calm)
{
    using namespace Arrival;
    auto &L = Shore;
    const double Second = Clock - L.At, T = L.Story(Clock);
    if (Second < -3. || T > 9. || L.Zone != LastScene.X || LastScene.Z != 0)
    {
        L.Lens = 0.;
        return;
    }
    if (!L.Sung && Second > -.3 && L.Draft.IsValid() && L.Draft.IsReady())
    {
        L.Sung = true;
        PlayCue(*L.Theme, .8f, true);
    }
    if (!OnLocation)
        return;
    // The sun comes out over it.
    const double Open = Ease(T, .15, 1.7), Glory = Swell(T, .7, 1.8, 2.6, 5.);
    KeyLight->SetIntensity(KeyLight->Intensity * (.4 + .6 * Open + .22 * Glory));
    Sky->SetIntensity(Sky->Intensity * (.62 + .38 * Open));
    if (!QuestPreferences::ReducedMotion())
        Gusts += Dt * 1.1 * Swell(T, .3, 1.4, 2.6, 4.4);
    // It starts there in the dark, and a key sends it home at once.
    const bool Free = !Calm && GuardianHurry < L.At && Second < L.Guide.Now(4.75);
    if (Second < .05)
        L.Lens = Free ? 1. : 0.;
    else if (!Free)
        L.Lens *= exp(-Dt * 9.);
    Cinema::Lens Seen;
    if (const double Part = L.Lens * (1. - FocusAmount); Part > .0005 && L.Guide.See(FMath::Max(Second, 0.), Seen))
        LendRoad(Seen, Part);
}

// Runs once the guardian stands in its pose for this picture.
void AMeadowHUD::GuardianSteps(bool Shown)
{
    using namespace Arrival;
    auto &G = GateGuard;
    const bool Calm = QuestPreferences::ReducedMotion();
    const bool Heard = G.Draft.IsValid() && G.Draft.IsReady();
    const Soil Earth = Ground(LastScene, Destination);
    auto Shake = [&](double Power) {
        G.Jolt = Power * 3.1;
        G.JoltAt = Clock;
    };
    if (G.Coming && Shown)
    {
        const double B = G.Beat;
        const V At = BeastRig->GetComponentLocation(), Floor(At.X, At.Y, 0.);
        FRandomStream &Pick = GuardianDust.Pick;
        if (!G.Who.Feet.IsEmpty())
        {
            const bool First = G.Heights.Num() != G.Who.Feet.Num();
            if (First)
                G.Heights.Init(FVector2D(1e9, -1e9), G.Who.Feet.Num());
            double Loudest = 0.;
            for (int I = 0; I < G.Who.Feet.Num(); ++I)
            {
                const V Foot = BeastRig->GetBoneLocation(G.Who.Feet[I]);
                // Down again after it was up.
                double &Rest = G.Heights[I].X, &Peak = G.Heights[I].Y;
                Rest = FMath::Min(Rest, Foot.Z);
                Peak = FMath::Max(Peak, Foot.Z);
                if (!First && Peak > Rest + 6. && Foot.Z < Rest + 2.5 && G.Who.Manner == EManner::Tread && B < 2.7)
                {
                    const double Power = G.Who.Heavy * (G.Who.Feet.Num() > 2 ? .55 : 1.);
                    GuardianDust.Strike(Clock, V(Foot.X, Foot.Y - 6., 0.), Power, Earth);
                    Loudest = FMath::Max(Loudest, Power);
                    Peak = Foot.Z;
                }
            }
            if (Loudest > 0. && Clock - G.JoltAt > .16)
            {
                Shake(Loudest * (.5 + .5 * (1. - LiveCue.Approach)));
                if (Heard)
                    PlayCue(G.Sounds->Foot, float(FMath::Min(1., .3 + .5 * Loudest * (1. - .6 * LiveCue.Approach))));
            }
        }
        if (Clock - G.Waved > .135)
        {
            G.Waved = Clock;
            if (G.Who.Manner == EManner::Crawl && B > .4 && B < 2.6)
                GuardianDust.Add(Clock, EStir::Strike, Floor, .75, 4, 1, Earth, .3);
            // The wings press the air down, and it runs out along the ground.
            if (G.Who.Manner == EManner::Swoop && At.Z < 210. && B < 2.95)
                GuardianDust.Add(Clock, EStir::Strike, Floor, 2.1, 7, 0, Earth, .22);
            if (G.Who.Manner == EManner::Gather && B > .5 && B < 2.5)
                GuardianDust.Add(Clock, EStir::Gather, Floor, 1., 5, 0, Earth, .3);
            if (G.Who.Manner == EManner::Burst && B > .5 && B < 1.62)
            {
                const double A = Pick.FRand() * UE_DOUBLE_TWO_PI, R = 60. * Pick.FRand();
                GuardianDust.Add(Clock, EStir::Strike, V(R * cos(A), EnemyMark + R * sin(A), 0.), .5, 2, 3, Earth, .3 * B);
            }
        }
        if (G.Who.Manner == EManner::Burst && !G.Struck && B > 1.66)
        {
            G.Struck = true;
            GuardianDust.Strike(Clock, V(0., EnemyMark, 0.), 2.3 * G.Who.Heavy, Earth);
            Shake(1.7);
            if (Heard)
                PlayCue(G.Sounds->Foot, 1.f);
        }
        if (!G.Cried && B > 2.72)
        {
            G.Cried = true;
            G.NamedAt = Clock;
            Shake(1.5 * G.Who.Heavy);
            if (Heard)
                PlayCue(G.Sounds->Cry, .85f);
            // Its breath goes over the hero and takes the dust along.
            if (!Calm)
                GuardianDust.Add(Clock, EStir::Breath, V(0., EnemyMark - 40., 0.), 1., 26, 0, Earth, .22);
        }
    }
    SampleEarth(Earth.Day * float(1.35 * (1. - .5 * G.Gloom)));
}

bool AMeadowHUD::NamesLand() const
{
    const double T = Shore.Story(Clock);
    return Shore.Zone == LastScene.X && LastScene.Z == 0 && OnLocation && T > 0. && T < 3.3;
}

// The name of a guardian, low between the two of them, for as long as it takes to
// read. A new land has its own above the horizon.
void AMeadowHUD::DrawGuardian()
{
    using namespace Arrival;
    using namespace Trials;
    // A window that takes its size at the start is drawn before the first frame.
    if (!Run.Frame || HiddenUI || Run.Object(TEXT("panel")).IsValid() || LastScene.Z != 0 || !OnLocation || Staged.IsSet() || AtDeep || AtRoster)
        return;
    static const View None = MakeShared<FJsonObject>();
    Memory Quiet;
    Board B(Canvas, Typeface, None, Quiet, Clock, .1, TEXT("film"));
    if (const double T = Shore.Story(Clock); T > .3 && T < 4.8 && Shore.Zone == LastScene.X)
    {
        const double Lit = Swell(T, .4, 1.1, 2.6, 3.3) * (1. - FocusAmount), Y = 264;
        const FString Name = Run.Text(TEXT("zone")).ToUpper();
        const double Wide = FMath::Min(430., B.TextWidth(Name, 74, true) * .42);
        B.Light({800, Y + 18}, 560, 170, A(Coal, .34 * Lit));
        B.Text(Name, 800, Y, 74, A(Dye(0xffe3a6), Lit), true, true, 1100, 150 - int(60 * Smooth(T / 2.2)));
        for (int S : {-1, 1})
            B.Line(800 + S * 24, Y + 58, 800 + S * (24 + Wide * Smooth((T - .8) / 1.3)), Y + 58, A(Brass, .9 * Lit), 2);
        B.Gem({800, Y + 58}, 8, 12, A(Trials::Sun, Lit));
    }
    const double Age = Clock - GateGuard.NamedAt, Bright = Swell(Age, 0., .5, 1.9, 2.6) * (1. - FocusAmount);
    if (Bright > .003)
    {
        const double X = 800, Y = 628, Wide = B.TextWidth(GateGuard.Name, 60, true) * .5 + 40., Out = Smooth(Age / .8);
        B.Light({X, Y}, Wide + 190, 92, A(Coal, .5 * Bright));
        B.Text(GateGuard.Name, X, Y, 60, A(Dye(0xffe3a6), Bright), true, true, 900);
        for (int S : {-1, 1})
        {
            B.Line(X + S * Wide, Y + 2, X + S * (Wide + 130. * Out), Y + 2, A(Brass, .85 * Bright), 2);
            B.Gem({X + S * (Wide - 6), Y + 2}, 5, 8, A(Trials::Sun, Bright));
        }
    }
    B.Flush();
}

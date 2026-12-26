#include "Arrivals.h"
#include "Meadow.h"
#include "Enamel.h"
#include "Preferences.h"
#include "Score.h"
#include "Async/Async.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace Arrival
{
namespace
{
double Ease(double T, double A, double B) { return FMath::SmoothStep(A, B, T); }
double Swell(double T, double A, double B, double C, double D) { return Ease(T, A, B) * (1. - Ease(T, C, D)); }
bool Has(UPoseableMeshComponent *Rig, const TCHAR *Bone) { return Rig->GetBoneIndex(Bone) != INDEX_NONE; }
} // namespace

Guest Meet(UPoseableMeshComponent *Rig, const Bestiary::Form &Shape, double Size)
{
    Guest Who;
    const bool Wings = Has(Rig, TEXT("FlightNear")) || Has(Rig, TEXT("WingNear"));
    Who.Manner = Has(Rig, TEXT("Stem0"))       ? EManner::Burst
                 : Shape.Lift > 0. && Wings    ? EManner::Swoop
                 : Shape.Lift > 0.             ? EManner::Gather
                 : Has(Rig, TEXT("Coil0")) || Has(Rig, TEXT("Ring5")) || Has(Rig, TEXT("Snake0")) ? EManner::Crawl
                                               : EManner::Tread;
    Who.Heavy = FMath::Clamp((Shape.Span - 70.) / 85., .7, 1.5);
    const FBoxSphereBounds Body = Rig->GetSkinnedAsset()->GetBounds();
    Who.Tall = FMath::Clamp((Body.Origin.Z + Body.BoxExtent.Z) * Rig->GetComponentScale().Z, 120., 380.);
    for (const TCHAR *Part : {TEXT("Axle"), TEXT("Pulley"), TEXT("Heddle"), TEXT("Dial0"), TEXT("Lens"), TEXT("Vortex")})
        Who.Made |= Has(Rig, Part);
    const auto &Bones = Rig->GetSkinnedAsset()->GetRefSkeleton();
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

void Weather::Puff(double Now, V Place, V Speed, double Size, double Life, double Body, FLinearColor Dye)
{
    if (Specks.Num() < 260)
        Specks.Add({Place, Speed, Now, Life, Size, Size * 1.7, Body, Pick.FRand() * 7., 0., Dye * Pick.FRandRange(.82f, 1.14f)});
}

void Weather::Strike(double Now, V Place, double Power, const Soil &Earth)
{
    const int Count = int(9 * Power);
    for (int I = 0; I < Count; ++I)
    {
        const double A = UE_DOUBLE_TWO_PI * (I + Pick.FRand()) / Count;
        const V Out(cos(A), sin(A), 0.);
        Puff(Now, Place + Out * 14. * Power + V(0, 0, 5), Out * Pick.FRandRange(70.f, 165.f) * Power + V(0, 0, Pick.FRandRange(12.f, 46.f)),
             Pick.FRandRange(13.f, 25.f) * FMath::Sqrt(Power), Pick.FRandRange(.7f, 1.35f), Earth.Wet ? .2 : .34, Earth.Dust);
    }
    for (int I = 0; I < int(12 * Power); ++I)
    {
        const double A = Pick.FRand() * UE_DOUBLE_TWO_PI;
        const bool Spark = Pick.FRand() < Earth.Fire * .5;
        Specks.Add({Place + V(cos(A), sin(A), .2) * 12., V(cos(A) * Pick.FRandRange(30.f, 150.f), sin(A) * Pick.FRandRange(30.f, 150.f), Pick.FRandRange(110.f, 290.f)) * FMath::Sqrt(Power),
                    Now, Pick.FRandRange(.5f, .95f), Pick.FRandRange(1.1f, 3.3f) * FMath::Sqrt(Power), 0., Spark ? 5. : .02, Pick.FRand() * 6., 690.,
                    Spark ? FLinearColor(1.f, .3f, .05f) : Earth.Dust * Pick.FRandRange(.3f, .62f), true});
    }
}

void Weather::Draw(double Now, V Eye, Mesh &Dust, Mesh &Clods)
{
    Specks.RemoveAll([Now](const Speck &S) { return Now - S.Born > S.Life; });
    struct Card
    {
        double Far;
        V Place, U, W;
        const Speck *Of;
        double Body;
    };
    TArray<Card> Cards;
    for (const Speck &S : Specks)
    {
        const double Age = Now - S.Born, Part = Age / S.Life;
        if (S.Solid)
        {
            V P = S.Place + S.Speed * Age - V(0, 0, .5 * S.Fall * Age * Age);
            P.Z = FMath::Max(P.Z, -2.);
            const FQuat Turn = FRotator(300. * Age + 57. * S.Key, 90. * S.Key, 410. * Age).Quaternion();
            const Finish Paint = [&] {
                Finish F(0xffffff, .94f, 0.f, float(S.Body));
                F.Color = S.Dye;
                return F;
            }();
            const double R = S.Size * (1. - Ease(Part, .8, 1.));
            const V Corner[] = {Turn.RotateVector({R, 0, -.5 * R}), Turn.RotateVector({-.6 * R, .8 * R, -.4 * R}), Turn.RotateVector({-.5 * R, -.9 * R, -.3 * R}), Turn.RotateVector({0, 0, .8 * R})};
            for (const auto &F : {FIntVector(0, 1, 2), FIntVector(0, 1, 3), FIntVector(1, 2, 3), FIntVector(2, 0, 3)})
                Clods.Tri(P + Corner[F.X], P + Corner[F.Y], P + Corner[F.Z], Paint, Corner[F.X] + Corner[F.Y] + Corner[F.Z]);
            continue;
        }
        // Dust is thrown out fast and then hangs.
        const double Gone = (1. - exp(-3.4 * Age)) / 3.4;
        const V P = S.Place + V(S.Speed.X, S.Speed.Y, 0.) * Gone + V(0, 0, S.Speed.Z * (.45 * Gone + .55 * Age));
        const double R = S.Size + S.Grow * (1. - exp(-2.6 * Age));
        const V Sight = (P - Eye).GetSafeNormal(), Side = (V::UpVector ^ Sight).GetSafeNormal(), Up = Sight ^ Side;
        Cards.Add({(P - Eye).SizeSquared(), P, Side * R, Up * R * .82, &S, S.Body * Ease(Part, 0., .1) * FMath::Square(1. - Part)});
    }
    Cards.Sort([](const Card &A, const Card &B) { return A.Far > B.Far; });
    for (const Card &C : Cards)
        Dust.Puff(C.Place, C.U, C.W, C.Of->Dye, float(C.Body), float(C.Of->Key));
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

int NewLand(const TSharedPtr<FJsonObject> &Frame)
{
    const TSharedPtr<FJsonObject> *Now = nullptr;
    int Zone = 0;
    if (Frame && Frame->TryGetObjectField(TEXT("moments"), Now))
        (*Now)->TryGetNumberField(TEXT("land"), Zone);
    return Zone;
}

double Landfall::Look(double Clock) const
{
    // Out to the far side first, and slowly along the horizon.
    const double T = Clock - At;
    return -46. * Swell(T, 1.1, 1.9, 2.3, 3.1) - 15. * Swell(T, 2.1, 2.8, 3.1, 3.7);
}
double Landfall::Breath(double Clock) const { return Swell(Clock - At, 1.9, 2.75, 3., 3.7); }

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

using namespace Arrival;

// Runs once the road is set, on the picture that is being shown.
void AMeadowHUD::AwaitGuardian()
{
    auto &G = Guardian;
    const bool Road = LastScene.Z == 0 && OnLocation && Travel >= 1.f && !AtRoster && !Reviewing && !Staged.IsSet() && FilmsClosed() == false;
    const bool Last = Run.Number(TEXT("subId")) == Run.Number(TEXT("subCount")) && LastScene.Z == 0;
    const FString Foe = Run.Text(TEXT("enemy"));
    const bool Met = !Foe.IsEmpty();
    // The one before it is still named for as long as it falls.
    const bool Boss = Run.Flag(TEXT("boss")) && Last && (!Met || Foe == Run.Text(TEXT("guardian")));

    // The fights before it tell how long this hero rests.
    if (Met && G.RestSince >= 0.)
        G.Rested = FMath::Clamp(Clock - G.RestSince, .1, 4.), G.RestSince = -1.;
    else if (!Met && G.RestSince < 0.)
        G.RestSince = Clock;

    if (Last && Road && G.Drafted != LastScene && !G.Draft.IsValid())
    {
        // Have the body and the voice ready before anybody needs them.
        G.Drafted = LastScene;
        const auto Form = Bestiary::Identify(Run.Text(TEXT("guardian")), FString(), true, LastScene.X);
        auto *Figure = Form.Mesh ? LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/Figures/%s.%s"), Form.Mesh, Form.Mesh)) : nullptr;
        GuardianMesh = Figure;
        if (Figure)
        {
            auto *Probe = NewObject<UPoseableMeshComponent>(Stage);
            Probe->SetSkinnedAssetAndUpdate(Figure);
            G.Who = Meet(Probe, Form, 1.13);
            G.Seed = ++G.Turn * 7 + LastScene.X;
            G.Sounds = MakeShared<Voices, ESPMode::ThreadSafe>();
            G.Draft = Async(EAsyncExecution::ThreadPool, [Out = G.Sounds, Who = G.Who, Zone = LastScene.X, Seed = G.Seed]() { Compose(*Out, Who, Zone, Seed); });
        }
    }

    if (!Boss || !Road)
    {
        if (G.Present && !Boss)
        {
            G.Waved = Clock;
            // Its name goes with it.
            G.NamedAt = FMath::Min(G.NamedAt, Clock - 2.);
        }
        G.Coming = G.Present = false;
    }
    else if (!G.Present)
    {
        G.Present = G.Coming = true;
        G.Name = Run.Text(TEXT("guardian"));
        G.Began = Clock;
        G.Beat = 0.;
        G.Cried = G.Struck = G.Seen = false;
        G.Heights.Reset();
        G.Seed = ++G.Turn * 7 + LastScene.X;
        if (G.Draft.IsValid() && G.Draft.IsReady() && !Met)
            Sound(G.Sounds->Omen, .8f);
    }
    if (G.Draft.IsValid() && G.Draft.IsReady() && G.Drafted != LastScene)
        G.Draft = {};

    const double Dt = FMath::Clamp(double(Clock - GuardianClock), 0., .1);
    GuardianClock = Clock;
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
        const double Left = FMath::Max(G.Due - Clock, .001);
        G.Beat = FMath::Min(Watch::Beats, G.Beat + Dt * (Watch::Beats - G.Beat) / Left);
        if (G.Beat >= Watch::Beats - .02 || (G.Seen && Blows.IsEmpty() && FMath::Min(HitTime / SwingRate, HurtTime) < SpawnTime && Clock - G.Began > .5))
            G.Coming = false;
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
    }
    else
        FaceLight->SetIntensity(2.02);

    if (!QuestPreferences::ReducedMotion() && G.Coming)
        Breeze += Dt * (.8 * Ease(G.Beat, .2, 2.) + 2.6 * G.Shield());
    auto *Glass = RoadCamera->GetCameraComponent();
    auto &Look = Glass->PostProcessSettings;
    Look.AutoExposureBias = -.32 * G.Gloom;
    Look.VignetteIntensity = .28 + .2 * G.Gloom;

    // Down to the ground beside the hero, looking up at what comes.
    const bool Calm = QuestPreferences::ReducedMotion() || (!Shore.Quiet && Run.Object(TEXT("panel")).IsValid());
    const double Low = G.Coming && !Calm && Clock > GuardianHurry + .3 ? Swell(G.Beat, .2, 1.45, 3.2, 3.94) : 0.;
    G.Lens = FMath::Lerp(Low, G.Lens, Low < G.Lens ? exp(-Dt * 16.) : 0.) * (1. - FocusAmount);
    const double Since = Clock - G.JoltAt;
    const double Shake = Calm ? 0. : G.Jolt * exp(-7.5 * Since) * sin(Since * 58.);
    if (G.Lens < .0005 && FMath::Abs(Shake) < .01)
    {
        if (SetFoot(Dt, Calm))
            GuardianLens = true;
        else if (GuardianLens)
        {
            RoadCamera->SetActorRotation(FRotator(-9, 0, 0));
            Glass->SetFieldOfView(38);
            Look.DepthOfFieldFstop = 3.85;
            GuardianLens = false;
        }
        return;
    }
    GuardianLens = true;
    const double Side = (G.Seed % 3 - 1) * 60., Close = Swell(G.Beat, 2.4, 3.1, 3.3, 3.9);
    const V Aim(0., 34. + 26. * Close, 112. + .2 * (G.Who.Tall - 200.) + (G.Who.Manner == EManner::Gather ? 30. : 10.) * Close);
    V Eye(-1095. + 85. * Close, -60. + Side, 74.);
    const V Home = RoadCamera->GetActorLocation();
    const FQuat Turn = FQuat::Slerp(FRotator(-9, 0, 0).Quaternion(), (Aim - Eye).Rotation().Quaternion(), G.Lens);
    RoadCamera->SetActorLocationAndRotation(FMath::Lerp(Home, Eye, G.Lens) + Turn.RotateVector(V(0., .4 * Shake, Shake)), Turn);
    Glass->SetFieldOfView(FMath::Lerp(38., 43., G.Lens));
    Look.DepthOfFieldFocalDistance = FMath::Lerp(double(Look.DepthOfFieldFocalDistance), (Aim - Eye).Size(), G.Lens);
    Look.DepthOfFieldFstop = FMath::Lerp(3.85, 2.6, G.Lens);
}

// Runs before Quest gets its keys, because the first one belongs to the card
// that nobody has seen yet.
void AMeadowHUD::HoldNews()
{
    auto &L = Shore;
    const int Land = NewLand(Run.Frame);
    if (Land != L.Due)
    {
        L.Due = Land;
        L.Since = Clock;
    }
    const TSharedPtr<FJsonObject> *News = nullptr;
    const auto Panel = Run.Object(TEXT("panel"));
    const bool Honor = Panel && Panel->TryGetObjectField(TEXT("decision"), News) && (*News)->GetStringField(TEXT("mode")) == TEXT("AchievementUnlocked");
    const double Until = L.Zone == Land && L.At > L.Since ? L.At + 4.6 : L.Since + 5.;
    L.Quiet = Land && Honor && Clock < Until && GuardianHurry < L.Since && !Film && !FilmsClosed() && !QuestPreferences::ReducedMotion();
    auto *Keys = Cast<UQuestViewport>(GetWorld()->GetGameViewport());
    if (!L.Quiet || !Keys)
        return;
    for (const FString &Command : TArray<FString>(MoveTemp(Keys->Commands)))
        if (Command.StartsWith(TEXT("Debug:")))
            Keys->Commands.Add(Command);
        else
            GuardianHurry = Clock, L.Quiet = false;
}

// The first steps in a new land. True while its own view is not quite gone.
bool AMeadowHUD::SetFoot(double Dt, bool Calm)
{
    auto &L = Shore;
    const double T = Clock - L.At;
    if (T < -3. || T > 9. || L.Zone != LastScene.X || LastScene.Z != 0 || Staged.IsSet() || AtRoster)
        return L.Lens = 0., false;
    if (!L.Sung && T > -.3 && L.Draft.IsValid() && L.Draft.IsReady())
    {
        L.Sung = true;
        Sound(*L.Theme, .8f);
    }
    if (!OnLocation)
        return false;
    // The sun comes out over it.
    const double Open = Ease(T, .15, 1.7), Glory = Swell(T, .7, 1.8, 2.6, 5.);
    KeyLight->SetIntensity(KeyLight->Intensity * (.4 + .6 * Open + .22 * Glory));
    Sky->SetIntensity(Sky->Intensity * (.62 + .38 * Open));
    if (!QuestPreferences::ReducedMotion())
        Breeze += Dt * 1.1 * Swell(T, .3, 1.4, 2.6, 4.4);
    const double Far = !Calm && GuardianHurry < L.At ? 1. - Ease(T, 2.35, 4.75) : 0.;
    // It starts there in the dark, and a key sends it home at once.
    L.Lens = T < .05 ? Far : FMath::Lerp(Far, L.Lens, Far < L.Lens - .02 ? exp(-Dt * 9.) : 0.) * (1. - FocusAmount);
    if (L.Lens < .0005)
        return false;
    const double Drift = Ease(T, 0., 4.4);
    const V Eye(-985. - 60. * Drift, 6. - 6. * Drift, 116. + 58. * Drift), Aim(600., -14. + 14. * Drift, 214. - 24. * Drift);
    const V Home = RoadCamera->GetActorLocation();
    const FQuat Turn = FQuat::Slerp(FRotator(-9, 0, 0).Quaternion(), (Aim - Eye).Rotation().Quaternion(), L.Lens);
    auto *Glass = RoadCamera->GetCameraComponent();
    auto &Look = Glass->PostProcessSettings;
    RoadCamera->SetActorLocationAndRotation(FMath::Lerp(Home, Eye, L.Lens), Turn);
    Glass->SetFieldOfView(FMath::Lerp(38., 52., L.Lens));
    // Everything is clear, near and far.
    Look.DepthOfFieldFstop = FMath::Lerp(3.85, 11., L.Lens);
    return true;
}

// Runs once the guardian stands in its pose for this picture.
void AMeadowHUD::GuardianSteps(bool Shown)
{
    auto &G = Guardian;
    const bool Calm = QuestPreferences::ReducedMotion();
    const Soil Earth = Ground(LastScene, Destination);
    auto Shake = [&](double Power) {
        G.Jolt = Power * 3.1;
        G.JoltAt = Clock;
    };
    const bool Ready = G.Draft.IsValid() && G.Draft.IsReady();
    if (G.Coming && Shown)
    {
        const double B = G.Beat;
        const V At = BeastRig->GetComponentLocation();
        FRandomStream &Pick = GuardianDust.Pick;
        if (G.Who.Manner == EManner::Tread || G.Who.Feet.Num())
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
                if (Ready)
                    Sound(G.Sounds->Foot, float(FMath::Min(1., .3 + .5 * Loudest * (1. - .6 * LiveCue.Approach))));
            }
        }
        const bool Tick = Clock - G.Waved > .045;
        if (Tick)
        {
            G.Waved = Clock;
            const auto Out = [&](double R) {
                const double A = Pick.FRand() * UE_DOUBLE_TWO_PI;
                return V(cos(A), sin(A), 0.) * R;
            };
            if (G.Who.Manner == EManner::Crawl && B > .4 && B < 2.6)
                GuardianDust.Puff(Clock, V(At.X, At.Y, 4.) + Out(46.), Out(50.) + V(0, 40, 26), 20., 1.1, .3, Earth.Dust);
            if (G.Who.Manner == EManner::Swoop && At.Z < 210. && B < 2.95)
                for (int I = 0; I < 2; ++I)
                {
                    // The wings press the air down, and it runs out along the ground.
                    const V Ray = Out(1.);
                    GuardianDust.Puff(Clock, V(At.X, At.Y, 3.) + Ray * 40., Ray * Pick.FRandRange(190.f, 330.f) + V(0, 0, 14), 17., .9, .26, Earth.Dust);
                }
            if (G.Who.Manner == EManner::Gather && B > .5 && B < 2.5)
            {
                const V Ray = Out(Pick.FRandRange(150.f, 260.f));
                const V From = V(At.X, At.Y, Pick.FRandRange(10.f, 230.f)) + Ray;
                GuardianDust.Specks.Add({From, -Ray * 2.6, Clock, 1.05, 11., 10., .3, Pick.FRand() * 7., 0., FMath::Lerp(Earth.Edge, Earth.Dust, .4f) * .5f});
            }
            if (G.Who.Manner == EManner::Burst && B > .5 && B < 1.62)
                GuardianDust.Puff(Clock, V(0., EnemyMark, 2.) + Out(70. * Pick.FRand()), V(0, 0, 60) + Out(20.), 9., .7, .3 * B, Earth.Dust);
        }
        if (G.Who.Manner == EManner::Burst && !G.Struck && B > 1.66)
        {
            G.Struck = true;
            GuardianDust.Strike(Clock, V(0., EnemyMark, 0.), 2.3 * G.Who.Heavy, Earth);
            Shake(1.7);
            if (Ready)
                Sound(G.Sounds->Foot, 1.f);
        }
        if (!G.Cried && B > 2.72)
        {
            G.Cried = true;
            G.NamedAt = Clock;
            Shake(1.5 * G.Who.Heavy);
            if (Ready)
                Sound(G.Sounds->Cry, .85f);
            if (!Calm)
                for (int I = 0; I < 26; ++I)
                {
                    // Its breath goes over the hero and takes the dust along.
                    const V From(Pick.FRandRange(-90.f, 90.f), EnemyMark - 40., Pick.FRandRange(4.f, 40.f));
                    GuardianDust.Puff(Clock + .012 * I, From, V(Pick.FRandRange(-60.f, 60.f), Pick.FRandRange(-620.f, -330.f), Pick.FRandRange(4.f, 40.f)), 16., 1.05, .22, Earth.Dust);
                }
        }
    }
    if (GuardianDust.Specks.IsEmpty() && !GuardianAir)
        return;
    if (!GuardianAir)
    {
        GuardianAir = MakePart(false);
        GuardianClods = MakePart();
        auto *Smoke = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/M_Smoke.M_Smoke"));
        GuardianSmoke = UMaterialInstanceDynamic::Create(Smoke, this);
    }
    const bool Any = !GuardianDust.Specks.IsEmpty();
    GuardianAir->SetVisibility(Any);
    GuardianClods->SetVisibility(Any);
    if (!Any)
        return;
    const double Lit = 1. - .5 * G.Gloom;
    GuardianSmoke->SetVectorParameterValue(TEXT("Sun"), FLinearColor(.75f, .55f, 0.f, 0.f));
    GuardianSmoke->SetVectorParameterValue(TEXT("Lit"), Earth.Day * float(1.35 * Lit));
    GuardianSmoke->SetScalarParameterValue(TEXT("BreezeSeconds"), Clock);
    Mesh Dust(false), Clods(false);
    GuardianDust.Draw(Clock, RoadCamera->GetActorLocation(), Dust, Clods);
    Dust.Apply(GuardianAir, GuardianSmoke);
    Clods.Apply(GuardianClods, Surface);
}

// Its name, low between the two of them, for as long as it takes to read. A
// new land has its own above the horizon.
void AMeadowHUD::DrawGuardian()
{
    if (const double T = Clock - Shore.At; T > .3 && T < 4.8 && Shore.Zone == LastScene.X && LastScene.Z == 0 && OnLocation && !HiddenUI &&
                                          !Run.Object(TEXT("panel")).IsValid() && !Staged.IsSet())
    {
        using namespace Trials;
        static const View None = MakeShared<FJsonObject>();
        Memory Quiet;
        Board B(Canvas, Typeface, None, Quiet, Clock, .1, TEXT("film"));
        const double Lit = Swell(T, .4, 1.1, 2.6, 3.3) * (1. - FocusAmount), Y = 264;
        const FString Name = Run.Text(TEXT("zone")).ToUpper();
        const double Wide = FMath::Min(430., B.TextWidth(Name, 74, true) * .42);
        B.Light({800, Y + 18}, 560, 170, A(Coal, .34 * Lit));
        B.Text(Name, 800, Y, 74, A(Dye(0xffe3a6), Lit), true, true, 1100, 150 - int(60 * Smooth(T / 2.2)));
        for (int S : {-1, 1})
            B.Line(800 + S * 24, Y + 58, 800 + S * (24 + Wide * Smooth((T - .8) / 1.3)), Y + 58, A(Brass, .9 * Lit), 2);
        B.Gem({800, Y + 58}, 8, 12, A(Trials::Sun, Lit));
        B.Flush();
    }
    const auto &G = Guardian;
    const double Age = Clock - G.NamedAt;
    const double Lit = Swell(Age, 0., .5, 1.9, 2.6) * (1. - FocusAmount);
    if (Lit < .003 || HiddenUI || Run.Object(TEXT("panel")).IsValid() || LastScene.Z != 0 || !OnLocation)
        return;
    using namespace Trials;
    static const View Blank = MakeShared<FJsonObject>();
    Memory Still;
    Board B(Canvas, Typeface, Blank, Still, Clock, .1, TEXT("film"));
    const double X = 800, Y = 628, Wide = B.TextWidth(G.Name, 60, true) * .5 + 40., Out = Smooth(Age / .8);
    B.Light({X, Y}, Wide + 190, 92, A(Coal, .5 * Lit));
    B.Text(G.Name, X, Y, 60, A(Dye(0xffe3a6), Lit), true, true, 900);
    for (int S : {-1, 1})
    {
        B.Line(X + S * Wide, Y + 2, X + S * (Wide + 130. * Out), Y + 2, A(Brass, .85 * Lit), 2);
        B.Gem({X + S * (Wide - 6), Y + 2}, 5, 8, A(Trials::Sun, Lit));
    }
    B.Flush();
}

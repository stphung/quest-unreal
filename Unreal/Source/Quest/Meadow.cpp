#include "Meadow.h"
#include "MeadowMesh.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/World.h"
#include "Engine/Font.h"
#include "Materials/MaterialInterface.h"
#include "UnrealClient.h"

AMeadowGameMode::AMeadowGameMode()
{
    HUDClass = AMeadowHUD::StaticClass();
    DefaultPawnClass = nullptr;
}

UProceduralMeshComponent *AMeadowHUD::MakePart(bool Shadow)
{
    auto *Part = NewObject<UProceduralMeshComponent>(Stage);
    Part->SetCastShadow(Shadow);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->RegisterComponent();
    return Part;
}

void AMeadowHUD::BeginPlay()
{
    Super::BeginPlay();
    UWorld *World = GetWorld();
    Stage = World->SpawnActor<AActor>();
    Typeface = LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/Roboto.Roboto"));
    auto *Camera = World->SpawnActor<ACameraActor>(FVector(-1550, 0, 365), FRotator(-9.0, 0, 0));
    auto *Lens = Camera->GetCameraComponent();
    Lens->SetFieldOfView(40);
    Lens->bConstrainAspectRatio = true;
    Lens->SetAspectRatio(16.f / 9);
    auto &Settings = Lens->PostProcessSettings;
    Settings.bOverride_AutoExposureMethod = true;
    Settings.AutoExposureMethod = AEM_Manual;
    Settings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    Settings.AutoExposureApplyPhysicalCameraExposure = false;
    Settings.bOverride_AutoExposureBias = true;
    Settings.AutoExposureBias = 0;
    Settings.bOverride_VignetteIntensity = true;
    Settings.VignetteIntensity = .41;
    Settings.bOverride_DepthOfFieldEnabled = true;
    Settings.DepthOfFieldEnabled = true;
    Settings.bOverride_DepthOfFieldFocalDistance = true;
    Settings.DepthOfFieldFocalDistance = 1576;
    Settings.bOverride_DepthOfFieldFstop = true;
    Settings.DepthOfFieldFstop = 1.2;
    Settings.bOverride_DepthOfFieldSensorWidth = true;
    Settings.DepthOfFieldSensorWidth = 96;
    PlayerOwner->bAutoManageActiveCameraTarget = false;
    PlayerOwner->SetViewTarget(Camera);

    auto Light = [&](FRotator Angle, float Lux, FLinearColor Tint, bool Shadow) {
        auto *Sun = NewObject<UDirectionalLightComponent>(Stage);
        Sun->SetMobility(EComponentMobility::Movable);
        Sun->SetWorldRotation(Angle);
        Sun->SetIntensity(Lux);
        Sun->SetLightColor(Tint);
        Sun->SetCastShadows(Shadow);
        Sun->SetLightSourceAngle(4);
        Sun->SetDynamicShadowDistanceMovableLight(4900);
        Sun->SetDynamicShadowCascades(3);
        Sun->RegisterComponent();
    };
    Light(FRotator(-43, 132, 0), 5.8, {1, .79, .5}, true);
    Light(FRotator(-28, -24, 0), 1.75, {.55, .78, 1}, false);
    Light(FRotator(-12, -153, 0), 1.3, {1, .65, .31}, false);
    auto *Fog = World->SpawnActor<AExponentialHeightFog>()->GetComponent();
    Fog->SetMobility(EComponentMobility::Movable);
    Fog->SetFogDensity(.21);
    Fog->SetFogHeightFalloff(.11);
    Fog->SetStartDistance(1690);
    Fog->SetFogMaxOpacity(.66);
    Fog->SetFogCutoffDistance(0);
    Fog->SetFogInscatteringColor({.65, .83, .98});

    Surface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/M_Meadow.M_Meadow"));
    Meadow::Mesh Ground, Distance, Dust;
    Meadow::Landscape(Ground, Distance, Dust);
    Ground.Apply(MakePart(), Surface);
    Distance.Apply(MakePart(false), Surface);
    Motes = MakePart(false);
    Dust.Apply(Motes, Surface);
    Meadow::Mesh Man, Blade, Cloth, Flash;
    Meadow::Knight(Man, Blade, Cloth);
    Body = MakePart();
    Sword = MakePart();
    Scarf = MakePart();
    Enemy = MakePart();
    Sparks = MakePart(false);
    Man.Apply(Body, Surface);
    Blade.Apply(Sword, Surface);
    Cloth.Apply(Scarf, Surface);
    for (int I = 0; I < 13; ++I)
    {
        const float A = I * 2.4;
        FVector Ray(0, cos(A), sin(A));
        Flash.Stem(Ray * 13, Ray * (26 + I * 3), 2.8, 0, Meadow::Finish(0xffbf3f, .2, .3, 6), 5);
    }
    Flash.Apply(Sparks, Surface);
    Reviewing = FParse::Param(FCommandLine::Get(), TEXT("QuestReview"));
    Ready = Run.Open();
    if (Ready)
        Pose();
    else
        UE_LOG(LogTemp, Error, TEXT("Quest bridge missing. Run Unreal/play.sh to build the Rust session."));
}

void AMeadowHUD::Advance()
{
    const int OldLevel = Run.Number(TEXT("level"));
    Ready = Run.Advance();
    if (!Ready)
        return;
    if (int Damage = Run.Number(TEXT("strike")))
    {
        Strike = Damage;
        Critical = Run.Flag(TEXT("critical"));
        HitTime = 0;
    }
    if (int Damage = Run.Number(TEXT("hurt")))
    {
        Hurt = Damage;
        HurtTime = 0;
    }
    if (int XP = Run.Number(TEXT("reward")))
    {
        Award = XP;
        RewardTime = 0;
    }
    FString Message = Run.Text(TEXT("notice"));
    if (OldLevel != Run.Number(TEXT("level")))
    {
        FString Up = FString::Printf(TEXT("Level %d"), OldLevel + 1);
        Message = Message.IsEmpty() ? Up : Up + TEXT("     /     ") + Message;
    }
    if (!Message.IsEmpty())
    {
        Notice = Message;
        NoticeTime = 0;
    }
}

void AMeadowHUD::Pose()
{
    if (Run.Flag(TEXT("cleared")))
        HitTime = HurtTime = 1;
    const bool Boss = Run.Flag(TEXT("boss"));
    const FString Name = Run.Text(TEXT("enemy"));
    if (Name != Model)
    {
        Model = Name;
        if (!Model.IsEmpty())
        {
            Meadow::Mesh Opponent;
            Meadow::Creature(Opponent, Model, Boss);
            Opponent.Apply(Enemy, Surface);
            SpawnTime = 0;
        }
    }
    auto Pulse = [](float Time, float Duration) {
        return FMath::Square(FMath::Max(0.f, 1 - Time / Duration));
    };
    const float Swing = Pulse(HitTime, .42), Lunge = Pulse(HurtTime, .48);
    const float Idle = sin(Clock * 3.8);
    const FVector Base(0, -146 + 115 * Swing - 15 * Lunge, -4 + 11 * Swing);
    const FRotator Lean(0, 0, 9 * Swing - 5 * Lunge);
    Body->SetWorldLocationAndRotation(Base, Lean);
    Body->SetWorldScale3D(FVector(1, 1, 1 + .009 * Idle));
    Sword->SetWorldLocationAndRotation(Base + Lean.RotateVector(FVector(-33, 45, 90 + Idle * 2)),
                                       FRotator(0, 0, 38 + 3 * Idle + 66 * Swing));
    Scarf->SetWorldLocationAndRotation(Base + Lean.RotateVector(FVector(-22, -31, 114 + Idle)),
                                       FRotator(0, 0, 4 * sin(Clock * 4.7) + 16 * Swing));
    Motes->SetWorldLocation(FVector(0, 30 * sin(Clock * .47), 17 * sin(Clock * .82)));
    const float Size = Boss ? 1.13 : 1.;
    const float Fly = Name.EndsWith(TEXT("Wasp")) ? 46 + 9 * Idle : 0;
    Enemy->SetVisibility(!Name.IsEmpty());
    Enemy->SetWorldLocationAndRotation(FVector(0,
                                               172 + 25 * Swing - 138 * Lunge + 300 * Pulse(SpawnTime, .45),
                                               Fly + 15 * Lunge + 8 * Swing - 3),
                                       FRotator(0, 0, 8 * Swing - 6 * Lunge));
    Enemy->SetWorldScale3D(FVector(Size, Size, Size * (1 - .018 * Idle)));
    const bool PlayerHit = HitTime <= HurtTime;
    const float Flash = FMath::Min(HitTime, HurtTime);
    Sparks->SetVisibility(Flash < .24);
    Sparks->SetWorldLocation(FVector(-74, PlayerHit ? 105 : -102, 95));
    Sparks->SetWorldScale3D(FVector(.2 + 1.1 * sin(UE_PI * FMath::Min(1.f, Flash / .24f))));
}

// Automated screenshots use only real ticks. Hold the pose to let TAA converge.
void AMeadowHUD::Review()
{
    ++ReviewFrame;
    if (ReviewFrame == 60)
    {
        for (int I = 0; I < 120 && Ready && HitTime > 1 && !Run.Flag(TEXT("cleared")); I++)
            Advance();
        HitTime = .045;
        Pose();
    }
    if (ReviewFrame == 96)
        FScreenshotRequest::RequestScreenshot(TEXT("Strike.png"), false, false);
    if (ReviewFrame == 104)
    {
        for (int I = 0; I < 600 && Ready && Run.Number(TEXT("kills")) < 5; I++)
            Advance();
        for (int I = 0; I < 90 && Ready && Run.Number(TEXT("life")) == 0; I++)
            Advance();
        HitTime = HurtTime = RewardTime = 3;
        Sheet = true;
        Pose();
        SpawnTime = 1;
        Pose();
    }
    if (ReviewFrame == 129)
        FScreenshotRequest::RequestScreenshot(TEXT("Character.png"), false, false);
    if (ReviewFrame == 136)
    {
        Sheet = false;
        for (int I = 0; I < 1500 && Ready && !(Run.Flag(TEXT("boss")) && Run.Number(TEXT("life")) > 0); I++)
            Advance();
        Pose();
        SpawnTime = HitTime = HurtTime = 1;
        RewardTime = NoticeTime = 20;
        Pose();
    }
    if (ReviewFrame == 170)
        FScreenshotRequest::RequestScreenshot(TEXT("Guardian.png"), false, false);
    if (ReviewFrame == 178)
    {
        for (int I = 0; I < 1000 && Ready && !Run.Flag(TEXT("cleared")); I++)
            Advance();
        HitTime = HurtTime = 1;
        Pose();
    }
    if (ReviewFrame == 200)
        FScreenshotRequest::RequestScreenshot(TEXT("Complete.png"), false, false);
    if (ReviewFrame == 210)
        FPlatformMisc::RequestExit(false);
}

void AMeadowHUD::Tick(float Dt)
{
    Super::Tick(Dt);
    if (!Ready)
    {
        if (Reviewing)
            FPlatformMisc::RequestExit(false);
        return;
    }
    if (Reviewing)
    {
        if (ReviewFrame < 60)
        {
            SpawnTime += .02;
            Pose();
        }
        if (ReviewFrame == 51)
            FScreenshotRequest::RequestScreenshot(TEXT("SunnyFields.png"), false, false);
        Review();
        return;
    }
    auto Press = [&](const FKey &Key) { return PlayerOwner->WasInputKeyJustPressed(Key); };
    if (Press(EKeys::C))
    {
        Sheet = !Sheet;
        HiddenUI = false;
    }
    if (Press(EKeys::H))
    {
        HiddenUI = !HiddenUI;
        Sheet = false;
    }
    if (!Run.Flag(TEXT("cleared")) && Press(EKeys::SpaceBar))
    {
        Paused = !Paused;
        HiddenUI = false;
    }
    if (Press(EKeys::Escape))
    {
        if (Sheet || HiddenUI)
            Sheet = HiddenUI = false;
        else
            PlayerOwner->ConsoleCommand(TEXT("quit"));
    }
    if (Run.Flag(TEXT("cleared")))
    {
        HiddenUI = false;
        if (!Press(EKeys::R))
            return;
        Ready = Run.Reset();
        if (!Ready)
            return;
        Accumulator = Clock = 0;
        HitTime = HurtTime = RewardTime = NoticeTime = 100;
        Sheet = Paused = false;
    }
    if (Paused)
        return;
    Clock += Dt;
    HitTime += Dt;
    HurtTime += Dt;
    SpawnTime += Dt;
    RewardTime += Dt;
    NoticeTime += Dt;
    Accumulator += Dt;
    while (Accumulator >= .1f && Ready && !Run.Flag(TEXT("cleared")))
    {
        Advance();
        Accumulator -= .1f;
    }
    if (Ready)
        Pose();
}

void AMeadowHUD::EndPlay(const EEndPlayReason::Type Reason)
{
    if (Stage)
        Stage->Destroy();
    Super::EndPlay(Reason);
}

#include "Meadow.h"
#include "Cinema.h"
#include "Enamel.h"
#include "Preferences.h"
#include "Async/Async.h"
#include "AudioDevice.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/Canvas.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Sound/SoundWaveProcedural.h"
#include "UnrealClient.h"

// Plays the scenes of Cinema.h. The set is built while the game goes on, goes
// up behind a dark picture, and is taken down again after the last shot. The
// session never waits for any of it. Only the card with the news does.
namespace
{
constexpr double DimSeconds = .42, LeaveSeconds = .3, RevealSeconds = .5, PromptSeconds = 2.6, AwaySeconds = 150.;

#if QUEST_DEBUG_MENU
void SaveSound(const TArray<int16> &Samples, const FString &Path)
{
    TArray<uint8> Wave;
    SerializeWaveFile(Wave, reinterpret_cast<const uint8 *>(Samples.GetData()), Samples.Num() * sizeof(int16), 2, Cinema::SampleRate);
    FFileHelper::SaveArrayToFile(Wave, *Path);
}
#endif
} // namespace

#if QUEST_DEBUG_MENU
Cinema::Rehearsal &Cinema::Direction()
{
    static Rehearsal Now;
    return Now;
}
#endif

double Cinema::Seconds()
{
#if QUEST_DEBUG_MENU
    const auto &Order = Direction();
    if (Order.Left > 0)
        return Order.Began + double(Order.Frame) / Order.Rate;
#endif
    return FPlatformTime::Seconds();
}

// Short sounds of the road. The player's level for effects applies.
void AMeadowHUD::Sound(const TArray<int16> &Samples, float Gain)
{
    if (Samples.IsEmpty())
        return;
#if QUEST_DEBUG_MENU
    if (auto &Order = Cinema::Direction(); Order.Left > 0)
        Order.Heard.Add({double(Order.Frame) / Order.Rate, Gain, Samples});
#endif
    if (!GetWorld()->AllowAudioPlayback())
        return;
    auto *Wave = NewObject<USoundWaveProcedural>();
    Wave->SetSampleRate(Cinema::SampleRate);
    Wave->NumChannels = 2;
    Wave->Duration = Samples.Num() / 2. / Cinema::SampleRate;
    Wave->bLooping = false;
    Wave->QueueAudio(reinterpret_cast<const uint8 *>(Samples.GetData()), Samples.Num() * sizeof(int16));
    UGameplayStatics::PlaySound2D(this, Wave, Gain * QuestPreferences::Volume(QuestPreferences::ESound::Effects));
}

#if QUEST_DEBUG_MENU
// Keep this picture of the road, and all that was heard once it is over.
void AMeadowHUD::RollRoad()
{
    auto &Order = Cinema::Direction();
    if (Order.Left <= 0)
        return;
    FScreenshotRequest::RequestScreenshot(Order.Folder / FString::Printf(TEXT("frame-%05d.png"), Order.Frame++), true, false);
    if (--Order.Left > 0)
        return;
    TArray<float> Mix;
    Mix.SetNumZeroed(2 * int(int64(Order.Frame) * Cinema::SampleRate / Order.Rate));
    for (const auto &Noise : Order.Heard)
    {
        const int First = 2 * int(Noise.At * Cinema::SampleRate);
        for (int I = 0; I < Noise.Samples.Num() && First + I < Mix.Num(); ++I)
            Mix[First + I] += Noise.Gain * Noise.Samples[I];
    }
    TArray<int16> Out;
    for (const float Value : Mix)
        Out.Add(int16(32000. * FMath::Tanh(Value / 32000.)));
    SaveSound(Out, Order.Folder / TEXT("sound.wav"));
    Order.Heard.Reset();
    Order.Rate = 0;
    FFileHelper::SaveStringToFile(TEXT("done"), *(Order.Folder / TEXT("done")));
}
#endif

// True while the scene has the whole picture, without the card.
bool AMeadowHUD::FilmCovers() const
{
    return Film && (Screening == EScreening::Waiting || Screening == EScreening::Rolling || Screening == EScreening::Leaving ||
                    (Screening == EScreening::Held && !FilmCard));
}

void AMeadowHUD::OpenFilm(const FString &Name, bool Encore)
{
    FilmBill = Cinema::Find(Name);
    if (!FilmBill)
        return;
    Film = FilmBill->Make();
    if (Film->Passing() && !Encore && QuestPreferences::ReducedMotion())
    {
        // Without its movement there is nothing left of it.
        Film.Reset();
        return;
    }
    Cinema::Role Hero;
    Hero.Now = Loadout();
    Hero.Before = Appearance.Get(Hero.Now);
    Hero.Rank = Run.Number(TEXT("prestige"));
    Hero.Again = Encore;
    Hero.Away = Cinema::Away(Run.Frame);
    if (!Encore && !(Hero.Before == Hero.Now))
        LaidDown = Hero.Before;
    if (Encore && !Hero.Now.Armor.Worn() && !Hero.Now.Weapon.Worn() && LaidDown && LaidDown->Body == Hero.Now.Body)
        Hero.Before = *LaidDown;
    Film->Cast(Hero);
    FilmEncore = Encore;
    FilmCard &= !Encore;
    FilmAt = 0.;
    FilmCut = FilmSky = 0;
    FilmBeat = Clock;
    FilmPrompt = -1.;
    Screening = EScreening::Building;
    FilmDraft = Async(EAsyncExecution::ThreadPool, [Work = Film, Name]() {
        const double Start = FPlatformTime::Seconds();
        Work->Draft();
        UE_LOG(LogTemp, Display, TEXT("Quest scene %s made in %.2f s"), *Name, FPlatformTime::Seconds() - Start);
    });
}

// A test of something else goes straight to the card.
bool AMeadowHUD::FilmsClosed() const
{
#if !UE_BUILD_SHIPPING
    if (Reviewing || !ProbeMode.IsEmpty() || FParse::Param(FCommandLine::Get(), TEXT("QuestCheck")) ||
        FParse::Param(FCommandLine::Get(), TEXT("QuestPackageCheck")))
        return true;
#endif
    return PreviewDeparture || DeparturePlayer;
}

// A prestige takes everything off at once. While its scene is on the way, the
// hero on the road still wears it.
bool AMeadowHUD::KeepsClothes() const
{
    if (!Appearance || FilmsClosed())
        return false;
    if (Film)
        return !FilmEncore && (Screening == EScreening::Building || Screening == EScreening::Dimming);
    return Cinema::Awaited(Run.Frame, FilmTold);
}

// Take the keys before they reach Quest. While the scene plays, the card that
// they would close has not been shown yet.
void AMeadowHUD::TickFilm(float Dt)
{
    auto *Keys = Cast<UQuestViewport>(GetWorld()->GetGameViewport());
    const double Now = FPlatformTime::Seconds();
    if (Keys && (Keys->Screen.Pointing() ||
                 Keys->Commands.ContainsByPredicate([](const FString &Command) { return !Command.StartsWith(TEXT("Debug:")); })))
        LastTouched = Now;
#if QUEST_DEBUG_MENU
    auto &Order = Cinema::Direction();
    if (!Order.Name.IsEmpty() && Film && Order.Hold < 0.)
        StrikeFilm();
    if (!Order.Name.IsEmpty() && !Film)
        OpenFilm(Order.Name, true);
    else if (!Order.Name.IsEmpty() && Order.Hold >= 0. && Screening != EScreening::Building && Screening != EScreening::Dimming)
        FilmAt = Order.Hold, Screening = EScreening::Rolling;
    Order.Name.Reset();
#endif
    if (!Film)
    {
        if (FilmsClosed())
            return;
        const auto *Due = FilmDue();
        if (!Due)
            return;
        OpenFilm(Due->Moment, false);
        if (!Film)
            return;
    }
    // Once the card is up, its own keys count again. Without a card, the game
    // keeps its keys until the picture goes dark.
    const bool Mine = FilmCard ? Screening != EScreening::Held : FilmEncore || Screening != EScreening::Building;
    bool Skip = false, Touched = false;
    if (Keys && Mine)
    {
        for (const FString &Command : TArray<FString>(MoveTemp(Keys->Commands)))
        {
            if (Command.StartsWith(TEXT("Debug:")))
                Keys->Commands.Add(Command);
            else
                (Command == TEXT("Escape") ? Skip : Touched) = true;
        }
        if (Film->Brisk())
            Skip |= Touched;
        else if (Keys->Screen.Pointing() || Touched)
            FilmPrompt = Now + PromptSeconds;
    }
    switch (Screening)
    {
    case EScreening::Building:
        // The blow that led here lands first, and its last picture stays up.
        if (FilmDraft.IsReady() && (FilmEncore || Cinema::Heard(ShownFrame, FilmTold)))
        {
            Screening = EScreening::Dimming;
            FilmBeat = Clock;
        }
        break;
    case EScreening::Dimming:
        if (Skip && Film->Passing())
        {
            StrikeFilm();
            FilmReveal = Clock;
            return;
        }
        if (Clock - FilmBeat < (Film->Passing() ? LeaveSeconds : DimSeconds))
            break;
    {
        const double Start = FPlatformTime::Seconds();
        RaiseFilm();
        FilmStart = FPlatformTime::Seconds();
        FilmFrames = 0;
        FilmWorst = 0.;
        UE_LOG(LogTemp, Display, TEXT("Quest scene %s set up in %.0f ms"), FilmBill->Moment, (FilmStart - Start) * 1000.);
    }
        FilmBeat = Clock;
        Screening = EScreening::Rolling;
        // Somebody should be there to see it.
        if (!FilmEncore && !FApp::IsBenchmarking() && !Film->Passing() && Now - LastTouched > AwaySeconds)
            Screening = EScreening::Waiting;
        else if (QuestPreferences::ReducedMotion())
            Skip = true;
        else
            StartFilmSound();
#if QUEST_DEBUG_MENU
        if (Order.Hold >= 0.)
            FilmAt = Order.Hold;
        if (Order.Left > 0)
            Order.Heard.Add({double(Order.Frame) / Order.Rate, 1.f, Film->Sound});
        else if (Order.Rate > 0)
        {
            SaveSound(Film->Sound, Order.Folder / TEXT("sound.wav"));
            GAreScreenMessagesEnabled = false;
            Order.Frame = 0;
        }
#endif
        break;
    case EScreening::Waiting:
        if (Touched || Skip)
        {
            Skip = false;
            Screening = EScreening::Rolling;
            FilmPrompt = -1.;
            FilmBeat = Clock;
            StartFilmSound();
        }
        break;
    case EScreening::Rolling:
    case EScreening::Held:
#if QUEST_DEBUG_MENU
        if (Order.Hold < 0.)
#endif
            FilmAt += Dt;
        // The first pictures of a new place are slow behind the dark.
        if (++FilmFrames > 12)
            FilmWorst = FMath::Max(FilmWorst, Dt);
        if (Screening == EScreening::Rolling && FilmAt >= Film->Length())
        {
            UE_LOG(LogTemp, Display, TEXT("Quest scene %s: %.1f fps, %.0f ms longest frame"), FilmBill->Moment,
                   FilmFrames / (FPlatformTime::Seconds() - FilmStart), FilmWorst * 1000.);
            Screening = Film->Passing() && !FilmCard ? EScreening::Leaving : EScreening::Held;
            FilmBeat = Clock;
        }
        break;
    case EScreening::Leaving:
        if (Clock - FilmBeat >= LeaveSeconds)
        {
            StrikeFilm();
            return;
        }
        break;
    default:
        break;
    }
    if (Skip && Screening == EScreening::Rolling)
    {
        // Leave the story, not the news.
        if (FilmSound)
            FilmSound->FadeOut(.35f, 0.f);
        FilmAt = Film->Length();
        FilmBeat = Clock;
        Screening = FilmCard ? EScreening::Held : EScreening::Leaving;
    }
    else if (Screening == EScreening::Held)
    {
        const bool Over = FilmCard ? Cinema::CardOn(Run.Frame) != FilmBill->Moment : Skip || Touched || Clock - FilmBeat > 3.4;
        if (Over)
        {
            if (FilmSound)
                FilmSound->FadeOut(LeaveSeconds, 0.f);
            Screening = EScreening::Leaving;
            FilmBeat = Clock;
        }
    }
#if QUEST_DEBUG_MENU
    const bool Gone = Film->Passing() && Screening == EScreening::Leaving;
    if (Order.Rate > 0 && Order.Left <= 0 && (Screening == EScreening::Rolling || Screening == EScreening::Held || Gone))
    {
        FScreenshotRequest::RequestScreenshot(Order.Folder / FString::Printf(TEXT("frame-%05d.png"), Order.Frame++), true, false);
        if (Gone || FilmAt > Film->Length() + 3.3)
        {
            Order.Rate = 0;
            FFileHelper::SaveStringToFile(TEXT("done"), *(Order.Folder / TEXT("done")));
        }
    }
#endif
}

void AMeadowHUD::RaiseFilm()
{
    FilmClothes = Loadout();
    UWorld *World = GetWorld();
    if (!FilmCamera)
    {
        FilmCamera = World->SpawnActor<ACameraActor>();
        auto *Lens = FilmCamera->GetCameraComponent();
        Lens->bConstrainAspectRatio = true;
        Lens->SetAspectRatio(16.f / 9);
        Lens->PostProcessSettings = RoadCamera->GetCameraComponent()->PostProcessSettings;
        VisionSurface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/M_Vision.M_Vision"));
        TrailSurface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/M_Trail.M_Trail"));
        FlameSurface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/M_Flame.M_Flame"));
        SmokeSurface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/M_Smoke.M_Smoke"));
    }
    using namespace Cinema;
    Set Stock;
    Stock.Put = [this](Mesh &Made, Set::EPaint Paint, bool Shadow, FTransform Place) {
        auto *Part = MakePart(Shadow);
        UMaterialInterface *Coat = Paint == Set::EPaint::Living  ? LandscapeSurface.Get()
                                   : Paint == Set::EPaint::Glow  ? Haze.Get()
                                   : Paint == Set::EPaint::Shade ? ContactShade.Get()
                                   : Paint == Set::EPaint::Smoke ? SmokeSurface.Get()
                                                                 : Surface.Get();
        if (Paint == Set::EPaint::Vision || Paint == Set::EPaint::Trail || Paint == Set::EPaint::Flame)
        {
            auto *Own = UMaterialInstanceDynamic::Create(Paint == Set::EPaint::Vision ? VisionSurface : Paint == Set::EPaint::Trail ? TrailSurface : FlameSurface, this);
            const V Home = Cinema::District + Place.GetLocation();
            Own->SetVectorParameterValue(TEXT("Origin"), FLinearColor(Home.X, Home.Y, Home.Z));
            Coat = Own;
            FilmCoats.Add(Own);
        }
        Made.Apply(Part, Coat);
        Place.AddToTranslation(Cinema::District);
        Part->SetWorldTransform(Place);
        FilmParts.Add(Part);
        return Part;
    };
    Stock.Skin = [](UProceduralMeshComponent *Part) { return Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0)); };
    Stock.Lamp = [this](V Place, double Radius, FLinearColor Tint, bool Shadow) {
        auto *Lamp = NewObject<UPointLightComponent>(Stage);
        Lamp->SetMobility(EComponentMobility::Movable);
        Lamp->SetCastShadows(Shadow);
        Lamp->SetSourceRadius(14);
        Lamp->SetAttenuationRadius(Radius);
        Lamp->SetLightColor(Tint);
        Lamp->SetIntensity(0);
        Lamp->SetWorldLocation(Cinema::District + Place);
        Lamp->RegisterComponent();
        FilmLamps.Add(Lamp);
        return Lamp;
    };
    Film->Raise(Stock);
    // Light belongs to the place that the camera is in. Keep what was there.
    House = {KeyLight->GetComponentRotation(), FillLight->GetComponentRotation(), FaceLight->GetComponentRotation(),
             RimLight->GetComponentRotation(), BounceLight->GetComponentRotation(), Sky->GetComponentLocation(),
             KeyLight->DynamicShadowDistanceMovableLight, AirVeil->StartDistance, Sky->Intensity, FaceLight->Intensity,
             FillLight->Intensity, Sky->SkyDistanceThreshold};
    KeyLight->SetLightFunctionMaterial(nullptr);
    bProjectedSun = false;
    Sky->SetWorldLocation(Cinema::District + V(0., 0., 420.));
    FilmRecapture = 3;
    PlayerOwner->SetViewTarget(FilmCamera);
}

void AMeadowHUD::StartFilmSound()
{
    if (!GetWorld()->AllowAudioPlayback() || Film->Sound.IsEmpty())
        return;
    auto *Wave = NewObject<USoundWaveProcedural>();
    Wave->SetSampleRate(Cinema::SampleRate);
    Wave->NumChannels = 2;
    Wave->Duration = Film->Sound.Num() / 2. / Cinema::SampleRate;
    Wave->bLooping = false;
    Wave->QueueAudio(reinterpret_cast<const uint8 *>(Film->Sound.GetData()), Film->Sound.Num() * sizeof(int16));
    FilmSound = UGameplayStatics::CreateSound2D(this, Wave, QuestPreferences::Volume(QuestPreferences::ESound::Film));
    if (FilmSound)
        FilmSound->Play();
}

// Called with the hero's pose, after the road has set its own light.
void AMeadowHUD::ShootFilm()
{
    Staged.Reset();
    if (!Film || Screening == EScreening::None || Screening == EScreening::Building || Screening == EScreening::Dimming)
        return;
    Cinema::Shot Shot;
    Film->Play(Screening == EScreening::Waiting ? -FMath::Max(.001, double(Clock - FilmBeat)) : FilmAt, Shot);
    const TOptional<Cinema::Actor> Was = Staged;
    Staged = Shot.Hero;
    Staged->Feet += Cinema::District;
    Staged->Palm += Cinema::District;
    Staged->Hilt += Cinema::District;
    Staged->Left.At += Cinema::District;
    Staged->Right.At += Cinema::District;
    FilmDark = Shot.Dark;
    const auto &View = Shot.Camera;
    const FVector Eye = Cinema::District + View.Eye, Aim = Cinema::District + View.Target;
    FRotator Turn = (Aim - Eye).Rotation();
    const double Yaw = Turn.Yaw;
    Turn.Roll = View.Roll;
    FilmCamera->SetActorLocationAndRotation(Eye, Turn);
    auto *Lens = FilmCamera->GetCameraComponent();
    Lens->SetFieldOfView(View.View);
    auto &Look = Lens->PostProcessSettings;
    Look.DepthOfFieldFocalDistance = View.Focus > 0. ? View.Focus : (Aim - Eye).Size();
    Look.DepthOfFieldFstop = View.Stop;
    Look.DepthOfFieldSensorWidth = 85;
    const auto &Mood = Shot.Light;
    Look.BloomIntensity = Mood.Bloom;
    Look.VignetteIntensity = Mood.Vignette;
    if (Shot.Sky != FilmSky)
    {
        FilmSky = Shot.Sky;
        FilmRecapture = FMath::Max(FilmRecapture, 2);
    }
    if (Shot.Cut != FilmCut)
    {
        FilmCut = Shot.Cut;
        PlayerOwner->PlayerCameraManager->SetGameCameraCutThisFrame();
        // The cloak of a hero who only goes on goes on too.
        const auto &Is = *Staged;
        if (!Was || !Was->Feet.Equals(Is.Feet, 25.) || FMath::Abs(FMath::FindDeltaAngleDegrees(Was->Heading, Is.Heading)) > 20. ||
            FMath::Abs(Was->Lean - Is.Lean) > 15. || FMath::Abs(Was->Kneel - Is.Kneel) > .3)
            Cape.Hang();
    }
    KeyLight->SetWorldRotation(FRotator(Mood.SunPitch, Mood.SunYaw, 0));
    KeyLight->SetIntensity(Mood.Sun);
    KeyLight->SetLightColor(Mood.SunTint);
    KeyLight->SetDynamicShadowDistanceMovableLight(Mood.Shadows);
    // The hero's own lights keep their angle to the lens, as on the road.
    auto Follow = [Yaw](UDirectionalLightComponent *Light, const FRotator &Home, double Power) {
        Light->SetWorldRotation(FRotator(Home.Pitch, Home.Yaw + Yaw, 0));
        Light->SetIntensity(Power);
    };
    Follow(FaceLight, House.Face, Mood.Face);
    Follow(RimLight, House.Rim, Mood.Rim);
    Follow(FillLight, House.Fill, Mood.Fill);
    Follow(BounceLight, House.Bounce, Mood.Bounce);
    RimLight->SetLightColor(Mood.RimTint);
    BounceLight->SetLightColor(Mood.BounceTint);
    Sky->SetIntensity(Mood.Sky);
    AirVeil->SetFogInscatteringColor(Mood.Air);
    AirVeil->SetStartDistance(Mood.Veil);
    AirVeil->SetFogDensity(Mood.Density);
    AirVeil->SetFogMaxOpacity(Mood.Haze);
    // The new surfaces need a frame on screen before the sky can see them.
    if (FilmRecapture > 0 && --FilmRecapture == 0)
        Sky->RecaptureSky();
}

void AMeadowHUD::StrikeFilm()
{
    const bool Raised = Screening != EScreening::Building && Screening != EScreening::Dimming;
    if (FilmDraft.IsValid())
        FilmDraft.Wait();
    FilmDraft = {};
    if (FilmSound)
        FilmSound->Stop();
    FilmSound = nullptr;
    for (auto &Part : FilmParts)
        Part->DestroyComponent();
    for (auto &Lamp : FilmLamps)
        Lamp->DestroyComponent();
    FilmParts.Reset();
    FilmLamps.Reset();
    FilmCoats.Reset();
    Film.Reset();
    Staged.Reset();
    if (Raised && Screening != EScreening::None)
    {
        KeyLight->SetWorldRotation(House.Key);
        KeyLight->SetDynamicShadowDistanceMovableLight(House.Shadows);
        FillLight->SetWorldRotation(House.Fill);
        FaceLight->SetWorldRotation(House.Face);
        RimLight->SetWorldRotation(House.Rim);
        BounceLight->SetWorldRotation(House.Bounce);
        FaceLight->SetIntensity(House.FacePower);
        FillLight->SetIntensity(House.FillPower);
        AirVeil->SetStartDistance(House.Veil);
        Sky->SetIntensity(House.SkyPower);
        Sky->SetWorldLocation(House.SkyPlace);
        Sky->RecaptureSky();
        PlayerOwner->SetViewTarget(RoadCamera);
        PlayerOwner->PlayerCameraManager->SetGameCameraCutThisFrame();
        FilmReveal = Clock;
    }
    Screening = EScreening::None;
#if QUEST_DEBUG_MENU
    Cinema::Direction().Hold = -1.;
#endif
}

// The game's picture goes dark before the scene and comes back out of it.
void AMeadowHUD::DrawFilmShade()
{
    double Shade = 1. - Trials::Smooth((Clock - FilmReveal) / RevealSeconds);
    if (Screening == EScreening::Dimming)
        Shade = Trials::Smooth((Clock - FilmBeat) / (Film->Passing() ? LeaveSeconds : DimSeconds));
    else if (Screening == EScreening::Leaving)
        Shade = Trials::Smooth((Clock - FilmBeat) / LeaveSeconds);
    else if (Screening == EScreening::Waiting)
        Shade = 1. - Trials::Smooth((Clock - FilmBeat) / 1.2);
    else if (Film && Screening != EScreening::Building)
        Shade = FilmDark;
    if (Shade > .001)
        DrawRect({.0012f, .002f, .004f, float(Shade)}, 0, 0, Canvas->SizeX, Canvas->SizeY);
}

void AMeadowHUD::DrawFilm()
{
    using namespace Trials;
    static const View Blank = MakeShared<FJsonObject>();
    Memory Still;
    Board B(Canvas, Typeface, Blank, Still, Clock, .1, TEXT("film"));
    const bool Card = Screening == EScreening::Held && FilmCard;
    // Bars that say that this is a film. They leave when the card comes.
    const double In = Screening == EScreening::Waiting ? Smooth((Clock - FilmBeat) / 1.2) : 1.;
    const double Bar = (Film->Passing() ? 0. : 74.) * In * (Card ? 1. - Smooth((Clock - FilmBeat) / .5) : 1.);
    if (Bar > .1)
    {
        const double Extra = Canvas->SizeY;
        const FLinearColor Black(.0004f, .0006f, .001f);
        B.Box(-4000, -Extra, 10000, Extra + Bar, Black);
        B.Box(-4000, 900 - Bar, 10000, Extra + Bar, Black);
    }
    auto Name = [&](double Left) {
        const double T = FilmAt - Film->TitleAt();
        const double Lit = Left * Smooth(T / 1.1);
        if (Lit > .003)
        {
            // A long one moves in from the edge.
            const double X = FMath::Min(1236., 1550. - .57 * B.TextWidth(Film->Title(), 86, true)), Y = 150;
            B.Light({X, Y + 40}, 620, 260, A(Coal, .26 * Lit));
            const double Wide = 250. * Smooth((T - .25) / 1.2);
            for (int S : {-1, 1})
            {
                B.Line(X + S * 26, Y + 68, X + S * (26 + Wide), Y + 68, A(Brass, .9 * Lit), 2);
                B.Gem({X + S * (32 + Wide), Y + 68}, 4, 6, A(Trials::Sun, Lit));
            }
            B.Gem({X, Y + 68}, 9, 13, A(Trials::Sun, Lit));
            B.Text(Film->Title(), X, Y, 86, A(Dye(0xffe3a6), Lit), true, true, 900, 150 - int(60 * Lit));
        }
    };
    if (Card)
    {
        // The card says what the title said.
        Name(1. - Smooth((Clock - FilmBeat) / .4));
        B.Flush();
        return;
    }
    auto Spoken = [&](const FString &Text, double Alpha) {
        if (Alpha > .003)
            B.Text(Text, 800, 863, 30, A(Ivory, Alpha), true, false, 1300, 26);
    };
    if (Screening == EScreening::Waiting)
    {
        B.Fade(0, 640, 1600, 186, A(Coal, 0), A(Coal, .8));
        const double Seen = Smooth((Clock - FilmBeat - 1.) / 1.);
        Spoken(FilmBill->Invite, Seen);
        B.Text(TEXT("Press any key to follow it"), 800, 790, 23, A(Sun, Seen * (.72 + .28 * sin(Clock * 2.4))), true, true, 900, 40);
    }
    else
    {
        for (const auto &Line : Film->Captions())
            Spoken(Line.Text, Cinema::Swell(FilmAt, Line.From, Line.From + .7, Line.To - .6, Line.To));
        Name(1.);
    }
    B.Flush();
    auto *Screen = QuestControls::FScreen::Painting();
    const double Left = FilmPrompt - FPlatformTime::Seconds();
    if (Screen)
    {
        if (Left <= 0. && Screening != EScreening::Waiting)
            Screen->Rest();
        Screen->Offer(TEXT("Escape"));
        Screen->Offer(TEXT("Enter"));
        Screen->Add({FBox2D(FVector2D(-4000, -4000), FVector2D(6000, 6000)), TEXT("Enter")});
    }
    if (Left > 0. && Screening == EScreening::Rolling)
        QuestEnamel::Buttons(B, {{TEXT("Esc"), TEXT("Skip")}}, 72, 862, 20, Ivory);
    B.Flush();
}

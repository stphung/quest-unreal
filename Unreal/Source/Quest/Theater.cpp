#include "Meadow.h"
#include "Cinema.h"
#include "Enamel.h"
#include "Preferences.h"
#include "Reel.h"
#include "Stagecraft.h"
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

// True while the scene has the whole picture, without the card. One on the road
// begins in the dark, so that nobody sees the fight before they are introduced.
bool AMeadowHUD::FilmCovers() const
{
    return Film && (FilmInDark() || Screening == EScreening::Waiting || Screening == EScreening::Rolling || Screening == EScreening::Leaving ||
                    (Screening == EScreening::Held && !FilmCard));
}

bool AMeadowHUD::FilmInDark() const
{
    return Film && (FilmFromDark || (Film->OnRoad() && !FilmEncore)) && (Screening == EScreening::Building || Screening == EScreening::Dimming);
}

// Once the card is up, its own keys count again. Without a card, the game keeps
// its keys until the picture goes dark.
bool AMeadowHUD::FilmHasKeys() const
{
    return Film && (FilmCard ? Screening != EScreening::Held : FilmEncore || Screening != EScreening::Building);
}

void AMeadowHUD::OpenFilm(const FString &Name, bool Encore, bool Dark)
{
    FilmBill = Cinema::Find(Name);
    if (!FilmBill)
        return;
    FilmPaused = false;
    Cinema::Actor::StepLength = WalkBuild.Stride();
    Film = FilmBill->Make();
    if (Film->Passing() && !Encore && QuestPreferences::ReducedMotion())
    {
        // Without its movement there is nothing left of it.
        Film.Reset();
        FilmCard = false;
        SettleFilm(Name);
        return;
    }
    Cinema::Role Hero;
    Hero.Now = Loadout();
    Hero.Before = Appearance.Get(Hero.Now);
    Hero.Name = Run.Text(TEXT("hero"));
    Hero.Rank = Run.Frame->GetNumberField(TEXT("prestige"));
    Hero.Again = Encore;
    if (!Encore && !(Hero.Before == Hero.Now))
        LaidDown = Hero.Before;
    if (Encore && !Hero.Now.Armor.Worn() && !Hero.Now.Weapon.Worn() && LaidDown && LaidDown->Body == Hero.Now.Body)
        Hero.Before = *LaidDown;
    Film->Cast(Hero);
    FilmReel.Reset();
    if (const TCHAR *Path = Film->Sequence())
    {
        FilmReel = Cinema::Reel::Open(Path);
        if (!FilmReel || !Film->Cue(FilmReel->Marks, FilmReel->Way))
        {
            // The card must still come.
            UE_LOG(LogTemp, Error, TEXT("Quest scene %s has no sequence at %s, or a mark is missing"), *Name, Path);
            FilmReel.Reset();
            Film.Reset();
            FilmCard = false;
            SettleFilm(Name);
            return;
        }
    }
    Film->Gentle = QuestPreferences::ReducedMotion();
    FilmEncore = Encore;
    FilmCard &= !Encore;
    FilmOnRoad &= !Encore;
    FilmFromDark = Dark;
    FilmStalled = false;
    FilmNext.Reset();
    FilmAt = 0.;
    FilmCut = FilmSky = 0;
    FilmBeat = Clock;
    FilmPrompt = -1.;
    Screening = EScreening::Building;
    FilmDraft = Async(EAsyncExecution::ThreadPool, [Work = Film, Name]() {
        const double Start = FPlatformTime::Seconds();
        Work->Draft();
        UE_LOG(LogTemp, Display, TEXT("Quest scene %s made in %.2f s with %d audio samples"), *Name,
               FPlatformTime::Seconds() - Start, Work->Sound.Num());
    });
}

// A test of something else goes straight to the card.
bool AMeadowHUD::FilmsClosed() const
{
#if !UE_BUILD_SHIPPING
    if (!ProbeMode.IsEmpty() || FParse::Param(FCommandLine::Get(), TEXT("QuestCheck")) ||
        FParse::Param(FCommandLine::Get(), TEXT("QuestPackageCheck")))
        return true;
#endif
    return false;
}

// A prestige takes everything off at once. While its scene is on the way, the
// hero on the road still wears it.
bool AMeadowHUD::KeepsClothes() const
{
    if (!Appearance || RosterPreview || FilmsClosed())
        return false;
#if !UE_BUILD_SHIPPING
    if (Reviewing)
        return false;
#endif
    if (Film)
        return !FilmEncore && (Screening == EScreening::Building || Screening == EScreening::Dimming);
    return FilmAwaited();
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
    {
        for (auto &Sample : FilmWind.Samples)
            Sample.Clock = {};
        FilmAt = Order.Hold, Screening = EScreening::Rolling;
        RollFilm(); // A scene that plays stops there.
    }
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
    bool Skip = false, Touched = false, Yes = false;
    if (Keys && FilmHasKeys())
    {
        for (const FString &Command : TArray<FString>(MoveTemp(Keys->Commands)))
        {
            if (Command.StartsWith(TEXT("Debug:")))
            {
                Keys->Commands.Add(Command);
                continue;
            }
            if (Film->Passing())
            {
                Skip = true;
                continue;
            }
            const bool Stop = Command == TEXT("SpaceBar") || Command == TEXT("Text: ") || Command == TEXT("Menu:Start");
            if (Stop && Screening == EScreening::Rolling)
                PauseFilm(!FilmPaused);
            else if (Screening == EScreening::Rolling)
                TakeFilmLevel(Command);
            (Command == TEXT("Escape") ? Skip : Touched) = true;
            Yes |= Command == TEXT("Enter") || Command == TEXT("SpaceBar") || Command == TEXT("Text: ");
        }
        if (Keys->Screen.Pointing() || Touched)
            FilmPrompt = Now + PromptSeconds;
    }
    if (FilmSound)
        FilmSound->SetVolumeMultiplier(QuestPreferences::Volume(QuestPreferences::ESound::Film));
    // A scene on the first road has nothing to show when the hero has gone somewhere else.
    const bool Astray = Film->OnRoad() && LastScene != FIntVector(1, 1, 0);
    Skip |= Astray;
    switch (Screening)
    {
    case EScreening::Building:
        // Somebody else is playing now, or the player opened something first.
        if (!FilmEncore && !Cinema::Heard(Run.Frame, FilmTold))
        {
            StrikeFilm();
            return;
        }
        if (Skip && FilmFromDark)
        {
            StrikeFilm();
            FilmReveal = Clock;
            return;
        }
        if (GameMenu.IsOpen() || (FilmOnRoad && RoadBusy()))
            break;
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
            SettleFilm(FilmBill->Moment);
            StrikeFilm();
            FilmReveal = Clock;
            return;
        }
        if (!FilmInDark() && Clock - FilmBeat < (Film->Passing() ? LeaveSeconds : DimSeconds))
            break;
        if (Astray)
        {
            SettleFilm(FilmBill->Moment);
            StrikeFilm();
            return;
        }
    {
        const double Start = FPlatformTime::Seconds();
        if (!RaiseFilm())
        {
            Screening = EScreening::Leaving;
            StrikeFilm();
            return;
        }
        FilmStart = FPlatformTime::Seconds();
        FilmFrames = 0;
        FilmWorst = 0.;
        UE_LOG(LogTemp, Display, TEXT("Quest scene %s set up in %.0f ms"), FilmBill->Moment, (FilmStart - Start) * 1000.);
    }
        FilmBeat = Clock;
        Screening = EScreening::Rolling;
        RollFilm();
        // Somebody should be there to see it.
        if (!FilmEncore && !FApp::IsBenchmarking() && !Film->Passing() && Now - LastTouched > AwaySeconds)
            Screening = EScreening::Waiting;
        // Whoever asks for a scene gets it. By itself, most of them give way to the card.
        else if (Film->Gentle && !FilmEncore && !Film->Calm())
            Skip = true;
        else
            StartFilmSound();
#if QUEST_DEBUG_MENU
        if (Order.Hold >= 0.)
            FilmAt = Order.Hold;
        if (Order.Rate > 0)
        {
            Film->Settle();
            TArray<int16> Next;
            while (Film->More(Next))
                Film->Sound.Append(Next);
            SaveSound(Film->Sound, Order.Folder / TEXT("sound.wav"));
            GAreScreenMessagesEnabled = false;
            Order.Frame = 0;
        }
#endif
        break;
    case EScreening::Waiting:
        if (Touched || Skip)
        {
            Skip = Touched = false;
            Screening = EScreening::Rolling;
            FilmPrompt = -1.;
            FilmBeat = Clock;
            RollFilm();
            StartFilmSound();
        }
        break;
    case EScreening::Rolling:
    case EScreening::Held:
#if QUEST_DEBUG_MENU
        if (Order.Hold < 0.)
#endif
        {
            // The picture waits for a part that is still being made.
            if (const bool Late = !Film->Ready(FilmAt + .1); Late != FilmStalled)
            {
                FilmStalled = Late;
                if (FilmSound)
                    FilmSound->SetPaused(Late || FilmPaused);
                if (Late && FilmReel)
                    FilmReel->Hold(FilmAt);
                else if (!FilmPaused)
                    RollFilm();
            }
            // The sequence has the time. After its last picture the fire burns on.
            const bool Led = FilmReel && FilmReel->Rolling();
            FilmAt = Led ? FilmReel->Now() : FilmPaused || FilmStalled ? FilmAt : FilmAt + Dt;
            FeedFilm();
        }
        // The first pictures of a new place are slow behind the dark.
        if (!FilmPaused && ++FilmFrames > 12 && Dt > FilmWorst)
        {
            FilmWorst = Dt;
            FilmWorstAt = FilmAt;
        }
        if (Screening == EScreening::Rolling && FilmAt >= Film->Length())
        {
            UE_LOG(LogTemp, Display, TEXT("Quest scene %s: %.1f fps, %.0f ms longest frame at %.1f s"), FilmBill->Moment,
                   FilmFrames / (FPlatformTime::Seconds() - FilmStart), FilmWorst * 1000., FilmWorstAt);
            Screening = Film->Passing() && !FilmCard ? EScreening::Leaving : EScreening::Held;
            FilmBeat = Clock;
            SettleFilm(FilmBill->Moment);
            bool Kept = false;
#if QUEST_DEBUG_MENU
            Kept = Order.Rate > 0; // A review saves its last pictures first.
#endif
            if (Film->OnRoad() && !Kept)
            {
                // The road already stands there. Nobody should see where one ends.
                StrikeFilm(true);
                return;
            }
        }
        break;
    case EScreening::Leaving:
        if (Clock - FilmBeat >= LeaveSeconds)
        {
            const FString Next = FilmNext;
            StrikeFilm();
            if (!Next.IsEmpty())
                OpenFilm(Next, true, true);
            return;
        }
        break;
    default:
        break;
    }
    if (Skip && Screening == EScreening::Rolling)
    {
        // Leave the story, not the news.
        SettleFilm(FilmBill->Moment);
        PauseFilm(false);
        if (FilmSound)
            FilmSound->FadeOut(.35f, 0.f);
        FilmBeat = Clock;
        bool Stays = FilmCard || Film->Ask();
#if QUEST_DEBUG_MENU
        Stays &= Order.Hold < 0.; // Nobody answers a picture that is only looked at.
#endif
        Screening = Stays ? EScreening::Held : EScreening::Leaving;
        // What comes up lies over the last picture. Without it, this one goes dark.
        if (Screening == EScreening::Held)
        {
            FilmAt = Film->Length();
            RollFilm();
        }
    }
    else if (Screening == EScreening::Held)
    {
        // A key that was meant for the scene must not answer its question.
        const auto *Asks = Film->Ask();
        const bool Heard = Asks && Clock - FilmBeat > .6;
        const bool Over = FilmCard ? Cinema::CardOn(Run.Frame) != FilmBill->Moment : Asks ? Heard && (Skip || Yes) : Skip || Touched || Clock - FilmBeat > 3.4;
        if (Over)
        {
            if (!FilmCard && Asks && !Skip)
                FilmNext = Asks->Next;
            if (FilmSound)
                FilmSound->FadeOut(LeaveSeconds, 0.f);
            Screening = EScreening::Leaving;
            FilmBeat = Clock;
        }
    }
#if QUEST_DEBUG_MENU
    const bool Gone = Film->Passing() && Screening == EScreening::Leaving;
    if (Order.Rate > 0 && (Screening == EScreening::Rolling || Screening == EScreening::Held || Gone))
    {
        FScreenshotRequest::RequestScreenshot(Order.Folder / FString::Printf(TEXT("frame-%05d.png"), Order.Frame++), true, false);
        if (Gone || FilmAt > Film->Length() + 3.3)
        {
            Order.Rate = 0;
            FFileHelper::SaveStringToFile(TEXT("done"), *(Order.Folder / TEXT("done")));
            // Nobody answers the question of a scene that is only filmed.
            if (Screening == EScreening::Held && Film->Ask())
            {
                Screening = EScreening::Leaving;
                FilmBeat = Clock;
            }
        }
    }
#endif
}

// Stops the picture and the sound. Quest never stops.
void AMeadowHUD::PauseFilm(bool Stop)
{
    if (FilmPaused == Stop)
        return;
    FilmPaused = Stop;
    UE_LOG(LogTemp, Display, TEXT("Quest scene %s %s at %.2f s"), FilmBill->Moment, Stop ? TEXT("paused") : TEXT("went on"), FilmAt);
    if (FilmSound)
        FilmSound->SetPaused(Stop || FilmStalled);
    if (!Stop && !FilmStalled)
        RollFilm();
    else if (FilmReel)
        FilmReel->Hold(FilmAt);
}

// True when the key changed how loud films are.
bool AMeadowHUD::TakeFilmLevel(const FString &Command)
{
    using namespace QuestPreferences;
    FString Level;
    if (Command == TEXT("Left") || Command == TEXT("Right"))
        Nudge(Option::Film, Command == TEXT("Left") ? -1 : 1);
    else if (Command.Split(TEXT("Film:"), nullptr, &Level))
        Change(Option::Film, FCString::Atoi(*Level));
    else
        return false;
    return true;
}

// Lets the sequence run from this moment. A rehearsal moves it picture by picture.
void AMeadowHUD::RollFilm()
{
    if (!FilmReel)
        return;
    FilmReel->Hold(FilmAt);
#if QUEST_DEBUG_MENU
    if (Cinema::Direction().Hold >= 0. || Cinema::Direction().Rate > 0)
        return;
#endif
    FilmReel->Roll();
}

bool AMeadowHUD::RaiseFilm()
{
    UWorld *World = GetWorld();
    if (!FilmCamera)
    {
        FilmCamera = World->SpawnActor<ACameraActor>();
        auto *Lens = FilmCamera->GetCameraComponent();
        Lens->bConstrainAspectRatio = true;
        Lens->SetAspectRatio(16.f / 9);
        Lens->PostProcessSettings = RoadCamera->GetCameraComponent()->PostProcessSettings;
    }
    const FVector Middle = Film->OnRoad() ? FVector::ZeroVector : Cinema::District;
    auto Stock = Cinema::Stock(*Stage, Middle, {FilmParts, FilmLamps, FilmCoats, LandscapeSurface, WorldFire, &FilmWind});
    Film->Raise(Stock);
    // Light belongs to the place that the camera is in. Keep what was there.
    House = {KeyLight->GetComponentRotation(), FillLight->GetComponentRotation(), FaceLight->GetComponentRotation(),
             RimLight->GetComponentRotation(), BounceLight->GetComponentRotation(), Sky->GetComponentLocation(),
             KeyLight->DynamicShadowDistanceMovableLight, AirVeil->StartDistance, Sky->Intensity, FaceLight->Intensity,
             FillLight->Intensity, Sky->SkyDistanceThreshold};
    if (!Film->OnRoad())
    {
        KeyLight->SetLightFunctionMaterial(nullptr);
        bProjectedSun = false;
        Sky->SetWorldLocation(Cinema::District + FVector(0., 0., 420.));
        FilmRecapture = 3;
    }
    FilmLens.Reset();
    // The sequence takes over from this camera and gives the view back to it.
    SwitchSetCamera(FilmCamera);
    if (FilmReel && !FilmReel->Start(World, FTransform(Middle), 0.))
    {
        UE_LOG(LogTemp, Error, TEXT("Quest scene %s could not start its sequence"), FilmBill->Moment);
        return false;
    }
    return true;
}

// A long scene goes on writing its music while it plays.
void AMeadowHUD::FeedFilm()
{
    auto *Wave = FilmSound ? Cast<USoundWaveProcedural>(FilmSound->Sound) : nullptr;
    TArray<int16> Next;
    while (Wave && Film->More(Next))
        Wave->QueueAudio(reinterpret_cast<const uint8 *>(Next.GetData()), Next.Num() * sizeof(int16));
}

void AMeadowHUD::StartFilmSound()
{
    if (!GetWorld()->AllowAudioPlayback() || Film->Sound.IsEmpty())
        return;
    auto *Wave = NewObject<USoundWaveProcedural>();
    Wave->SetSampleRate(Cinema::SampleRate);
    Wave->NumChannels = 2;
    Wave->Duration = FMath::Max(Film->Sound.Num() / 2. / Cinema::SampleRate, Film->Working() ? Film->Length() + 3.3 : 0.);
    Wave->bLooping = false;
    // Somebody may turn it up halfway through.
    Wave->VirtualizationMode = EVirtualizationMode::PlayWhenSilent;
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
    if (Appearance)
        Shot.Body = Appearance->Body;
    const bool Alone = Screening == EScreening::Waiting;
    const double At = Alone ? -FMath::Max(.001, double(Clock - FilmBeat)) : FilmAt;
    bool Moved = false, Zoomed = false; // The camera is no longer where the sequence has it.
    if (FilmReel)
    {
        // The picture while nobody is there lies before the start.
        if (Alone)
            FilmReel->Hold(FMath::Min(FilmReel->Opening() - At, -.05));
        // PauseFilm already sought this frame. Repeating the jump every
        // tick signals a camera cut and discards temporal history.
        else if (!FilmPaused && !FilmReel->Rolling())
            FilmReel->Hold(FilmAt);
        FilmReel->See(Shot);
        if (Film->Gentle)
            FilmReel->Steady(Shot);
        const Cinema::V Eye = Shot.Camera.Eye, Aim = Shot.Camera.Target;
        const double Wide = Shot.Camera.View;
        Film->Dress(At, Shot);
        Moved = Film->Gentle || Shot.Camera.Eye != Eye || Shot.Camera.Target != Aim;
        Zoomed = Shot.Camera.View != Wide;
    }
    else
        Film->Play(At, Shot);
    FilmWind.Update(Shot.Cut != FilmCut);
    const bool Road = Film->OnRoad();
    const FVector Middle = Road ? FVector::ZeroVector : Cinema::District;
    if (!Road || !Film->Live(At))
    {
        Staged = Shot.Hero;
        Staged->Feet += Middle;
        Staged->Palm += Middle;
        Staged->Hilt += Middle;
    }
    FilmDark = Shot.Dark;
    const auto &View = Shot.Camera;
    const FVector Eye = Middle + View.Eye + View.Jolt, Aim = Middle + View.Target;
    FRotator Turn = (Aim - Eye).Rotation();
    const double Yaw = Turn.Yaw;
    Turn.Roll = View.Roll;
    UCameraComponent *Lens = FilmReel ? FilmReel->Lens() : FilmCamera->GetCameraComponent();
    if (!Lens)
        return;
    if (FilmReel)
    {
        // Every camera of the sequence sees with the settings of the game.
        if (FilmLens != Lens)
            Lens->PostProcessSettings = RoadCamera->GetCameraComponent()->PostProcessSettings;
        FilmLens = Lens;
        if (Moved)
            Lens->GetOwner()->SetActorLocationAndRotation(Eye, Turn);
        if (Zoomed)
            Lens->SetFieldOfView(View.View);
    }
    else
    {
        FilmCamera->SetActorLocationAndRotation(Eye, Turn);
        Lens->SetFieldOfView(View.View);
    }
    auto &Look = Lens->PostProcessSettings;
    Look.DepthOfFieldFocalDistance = View.Focus > 0. ? View.Focus : (Aim - Eye).Size();
    Look.DepthOfFieldFstop = View.Stop;
    Look.DepthOfFieldSensorWidth = 85;
    const auto &Mood = Shot.Light;
    if (Shot.Cut != FilmCut)
    {
        FilmCut = Shot.Cut;
        PlayerOwner->PlayerCameraManager->SetGameCameraCutThisFrame();
        Cape.Hang();
    }
    if (Road)
    {
        // It is in its place again when the camera is.
        SunPart->SetRelativeLocation((Eye - RoadCamera->GetActorLocation()) * .67);
        KeyLight->SetIntensity(KeyLight->Intensity * Mood.Sun);
        Sky->SetIntensity(Sky->Intensity * Mood.Sky);
        return;
    }
    Look.BloomIntensity = Mood.Bloom;
    Look.VignetteIntensity = Mood.Vignette;
    Look.bOverride_ScreenSpaceReflectionIntensity = true;
    Look.ScreenSpaceReflectionIntensity = 100. * Mood.Mirror;
    if (Shot.Sky != FilmSky)
    {
        FilmSky = Shot.Sky;
        FilmRecapture = FMath::Max(FilmRecapture, 2);
    }
    // Over an open sea the camera sees as far as the road, which goes on without it.
    PlayerOwner->HiddenPrimitiveComponents.Reset();
    Stage->ForEachComponent<UPrimitiveComponent>(false, [&](UPrimitiveComponent *Part) {
        if (FVector::Dist2D(Part->Bounds.Origin, Cinema::District) > Cinema::District.Size() * .5)
            PlayerOwner->HiddenPrimitiveComponents.Add(Part);
    });
    Cinema::Shine(Mood, Yaw, {KeyLight, FillLight, FaceLight, RimLight, BounceLight, Sky, AirVeil}, {House.Fill, House.Face, House.Rim, House.Bounce});
    // The new surfaces need a frame on screen before the sky can see them.
    if (FilmRecapture > 0 && --FilmRecapture == 0)
        Sky->RecaptureSky();
}

void AMeadowHUD::StrikeFilm(bool Unseen)
{
    const bool Road = Film && Film->OnRoad();
    const bool Raised = Screening != EScreening::Building && Screening != EScreening::Dimming;
    // A scene can go before it is finished. Another thread waits for that, not the game.
    if (Film && (Film->Working() || (FilmDraft.IsValid() && !FilmDraft.IsReady())))
        FilmsLeft = Async(EAsyncExecution::Thread, [Gone = MoveTemp(Film), Draft = MoveTemp(FilmDraft), Before = MoveTemp(FilmsLeft)]() mutable {
            if (Before.IsValid())
                Before.Wait();
            if (Draft.IsValid())
                Draft.Wait();
            Gone.Reset();
        });
    FilmDraft = {};
    // The last chord goes on under a picture that does.
    if (FilmSound && Unseen)
        FilmSound->FadeOut(1.8f, 0.f);
    else if (FilmSound)
    {
        FilmSound->Stop();
        FilmSound = nullptr;
    }
    for (auto &Part : FilmParts)
        Part->DestroyComponent();
    for (auto &Lamp : FilmLamps)
        Lamp->DestroyComponent();
    FilmParts.Reset();
    FilmLamps.Reset();
    FilmWind.Samples.Reset();
    FilmCoats.Reset();
    FilmReel.Reset();
    Film.Reset();
    FilmPaused = false;
    Staged.Reset();
    if (Raised && Screening != EScreening::None)
    {
        if (Road)
            SunPart->SetRelativeLocation(FVector::ZeroVector);
        else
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
            AirVeil->SetFogCutoffDistance(0.f);
            Sky->SetIntensity(House.SkyPower);
            Sky->SetWorldLocation(House.SkyPlace);
            Sky->RecaptureSky();
        }
        PlayerOwner->HiddenPrimitiveComponents.Reset();
        SwitchSetCamera(RoadCamera);
        if (!Unseen)
        {
            PlayerOwner->PlayerCameraManager->SetGameCameraCutThisFrame();
            FilmReveal = Clock;
        }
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
    if (FilmInDark())
        Shade = 1.;
    else if (Screening == EScreening::Dimming)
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
    // On the road the bars and the name are gone before the game goes on.
    const double Stay = Film->OnRoad() ? 1. - Smooth((FilmAt - Film->Length() + 1.7) / 1.) : 1.;
    const double Bar = (Film->Passing() ? 0. : 74.) * In * Stay * (Card ? 1. - Smooth((Clock - FilmBeat) / .5) : 1.);
    const double Low = !Film->OnRoad() ? Bar : In * FMath::Lerp(74., 132., Film->Gentle ? Film->Live(FilmAt) : Smooth((FilmAt - Film->Length() + 3.) / 1.5));
    if (FMath::Max(Bar, Low) > .1)
    {
        const double Extra = Canvas->SizeY;
        const FLinearColor Black(.0004f, .0006f, .001f);
        B.Box(-4000, -Extra, 10000, Extra + Bar, Black);
        // On the road the lower one grows to where the panel of the hero will be.
        B.Box(-4000, 900 - Low, 10000, Extra + Low, Black);
    }
    auto Name = [&](double Left) {
        const double T = FilmAt - Film->TitleAt();
        const double Lit = Left * Smooth(T / 1.1);
        if (Lit > .003)
        {
            constexpr double Y = 150;
            const double X = Film->TitleX(), Width = 2. * (1600. - X - 52.);
            B.Light({X, Y + 40}, 620, 260, A(Coal, .26 * Lit));
            const double Wide = 250. * Smooth((T - .25) / 1.2);
            for (int S : {-1, 1})
            {
                B.Line(X + S * 26, Y + 68, X + S * (26 + Wide), Y + 68, A(Brass, .9 * Lit), 2);
                B.Gem({X + S * (32 + Wide), Y + 68}, 4, 6, A(Trials::Sun, Lit));
            }
            B.Gem({X, Y + 68}, 9, 13, A(Trials::Sun, Lit));
            B.Text(Film->Title(), X, Y, 86, A(Dye(0xffe3a6), Lit), true, true, Width, 150 - int(60 * Lit));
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
        Name(Stay);
    }
    if (const auto *Asks = Screening == EScreening::Held ? Film->Ask() : nullptr)
    {
        const double On = Smooth((Clock - FilmBeat) / .5);
        B.Fade(0, 620, 1600, 206, A(Coal, 0), A(Coal, .78 * On));
        Spoken(Asks->Say, On);
        if (On > .8)
            QuestEnamel::Buttons(B, {{TEXT("Enter"), Asks->Yes, true, true}, {TEXT("Esc"), Asks->No}}, 800, 776, 25, Ivory, true);
        B.Flush();
        return;
    }
    B.Flush();
    auto *Screen = QuestControls::FScreen::Painting();
    const double Left = FilmPaused ? 1. : FilmPrompt - FPlatformTime::Seconds();
    if (Screen)
    {
        if (Left <= 0. && Screening != EScreening::Waiting)
            Screen->Rest();
        Screen->Offer(TEXT("Escape"));
        // Anywhere else Confirm pauses, without a list of actions first.
        if (Screening == EScreening::Waiting)
            Screen->Offer(TEXT("Enter"));
        if (Screening == EScreening::Rolling)
        {
            Screen->Offer(TEXT("SpaceBar"));
            if (Screen->Controller())
                Screen->Repeat(false, true);
        }
        Screen->Add({FBox2D(FVector2D(-4000, -4000), FVector2D(6000, 6000)), TEXT("Enter")});
    }
    if (Left > 0. && Screening == EScreening::Rolling)
    {
        B.Fade(0, 696, 1600, 130, A(Coal, 0), A(Coal, .8));
        DrawFilmControls(B, FilmPaused, 786);
    }
    B.Flush();
}

// Pause, skip and the volume, over the foot of the picture.
void AMeadowHUD::DrawFilmControls(Trials::Board &B, bool Stopped, double Y)
{
    using namespace Trials;
    auto *Screen = QuestControls::FScreen::Painting();
    QuestEnamel::Buttons(B, {{TEXT("Space"), Stopped ? TEXT("Resume") : TEXT("Pause"), true, true},
                             {TEXT("Esc"), TEXT("Skip")}}, 72, Y, 21, Ivory);
    const int Level = QuestPreferences::Value(QuestPreferences::Option::Film);
    constexpr double X = 1180, W = 280;
    if (Screen && Screen->Controller())
        QuestEnamel::Glyph(B, EKeys::Gamepad_DPad_Up, {1036, Y}, 15);
    B.Text(TEXT("Volume"), 1070, Y, 20, Mute);
    B.Text(FString::Printf(TEXT("%d%%"), Level), 1504, Y, 20, Ivory, true);
    if (!Screen)
        return;
    QuestControls::FTarget Slide;
    // Include the whole knob at either end without shortening the track.
    constexpr double Pad = 12.;
    Slide.Area = FBox2D(P(X - Pad, Y - 22), P(X + W + Pad, Y + 22));
    Slide.Slider = QuestPreferences::Option::Film;
    Slide.Press = QuestControls::FilmSliderCommand;
    B.Touch(Slide);
}

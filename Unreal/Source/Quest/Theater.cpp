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
#include "Components/PoseableMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/Canvas.h"
#include "Engine/SkeletalMesh.h"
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

// The marks that Stand in Meadow.cpp brings every edge to.
double Cinema::BlowReach(const Meadow::Piece &Weapon)
{
    constexpr double Rig = 131.;
    return Rig + (Weapon.Is(TEXT("Spear")) || Weapon.Is(TEXT("Greatsword")) ? 95. : Weapon.Is(TEXT("Axe")) || Weapon.Is(TEXT("Mace")) || !Weapon.Worn() ? 68. : Weapon.Is(TEXT("Dagger")) ? 51. : 79.);
}

#if QUEST_DEBUG_MENU
Cinema::Rehearsal &Cinema::Direction()
{
    static Rehearsal Now;
    return Now;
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
    Hero.Sequel = DepartureInstalled();
    Hero.Book = Run.Object(TEXT("journal"));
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
    if (!Order.Name.IsEmpty() && Film && (Order.Hold < 0. || Order.Name != FilmBill->Moment))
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
    bool Skip = false, Touched = false, Yes = false;
    if (Keys && Mine)
    {
        for (const FString &Command : TArray<FString>(MoveTemp(Keys->Commands)))
        {
            if (Command.StartsWith(TEXT("Debug:")))
                Keys->Commands.Add(Command);
            else
                (Command == TEXT("Escape") ? Skip : Touched) = true;
            Yes |= Command == TEXT("Enter") || Command == TEXT("SpaceBar") || Command == TEXT("Text: ");
        }
        if (Film->Passing())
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
        FilmFollowed = false;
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
        if (Order.Rate > 0)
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
        if (!FilmFrames && FString(FilmBill->Moment) == Cinema::Finale)
            Cinema::SetShown(Run.Frame);
        // The first pictures of a new place are slow behind the dark.
        if (++FilmFrames > 12)
        {
            FilmWorst = FMath::Max(FilmWorst, Dt);
            if (Dt > .05)
                UE_LOG(LogTemp, Display, TEXT("Quest scene %s: slow frame, %.0f ms at %.1f s"), FilmBill->Moment, Dt * 1000., FilmAt);
        }
        if (Screening == EScreening::Rolling && FilmAt >= Film->Length())
        {
            UE_LOG(LogTemp, Display, TEXT("Quest scene %s: %.1f fps, %.0f ms longest frame"), FilmBill->Moment,
                   FilmFrames / (FPlatformTime::Seconds() - FilmStart), FilmWorst * 1000.);
            Screening = Film->Passing() ? EScreening::Leaving : EScreening::Held;
            FilmBeat = Clock;
        }
        break;
    case EScreening::Leaving:
        if (Clock - FilmBeat >= LeaveSeconds)
        {
            const bool Next = FilmFollowed;
            StrikeFilm();
            if (Next)
                OpenDeparture(true);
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
        const bool Still = QuestPreferences::ReducedMotion() && !Film->Tally().IsEmpty();
        Screening = FilmCard || Film->Ask() || Still ? EScreening::Held : EScreening::Leaving;
    }
    else if (Screening == EScreening::Held)
    {
        // A key that was meant for the film must not answer its question.
        const bool Asked = Film->Ask() && Clock - FilmBeat > .6;
        const bool Over = FilmCard      ? Cinema::CardOn(Run.Frame) != FilmBill->Moment
                          : Film->Ask() ? Asked && (Skip || Yes)
                                        : Skip || Touched || Clock - FilmBeat > (Film->Tally().IsEmpty() ? 3.4 : 9.);
        if (Over)
        {
            FilmFollowed = Film->Ask() && !Skip;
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
        MagmaSurface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/M_Magma.M_Magma"));
        PassingSurface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/M_Passing.M_Passing"));
        ImageSurface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/M_Image.M_Image"));
        MirrorSurface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/M_Mirror.M_Mirror"));
        GlassSurface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/M_Glass.M_Glass"));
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
        // These have a look of their own on every part.
        if (UMaterialInterface *Kind = Paint == Set::EPaint::Vision    ? VisionSurface
                                       : Paint == Set::EPaint::Trail   ? TrailSurface
                                       : Paint == Set::EPaint::Flame   ? FlameSurface
                                       : Paint == Set::EPaint::Magma   ? MagmaSurface
                                       : Paint == Set::EPaint::Passing ? PassingSurface
                                       : Paint == Set::EPaint::Mirror  ? MirrorSurface
                                       : Paint == Set::EPaint::Glass   ? GlassSurface
                                                                       : nullptr)
        {
            auto *Own = UMaterialInstanceDynamic::Create(Kind, this);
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
    Stock.Double = [this]() {
        auto *Own = UMaterialInstanceDynamic::Create(ImageSurface, this);
        FilmCoats.Add(Own);
        Image = MakeUnique<FImage>();
        Image->Coat = Own;
        Image->Rig = MakeRig();
        FilmCast.Add(Image->Rig);
        for (auto *Part : Suit())
        {
            const bool Soft = Part == &LeadContact || Part == &RearContact || Part == &FootShade;
            auto *Own2 = MakePart(!Soft);
            if (!Soft)
                Own2->SetLightingChannels(true, true, false);
            FilmParts.Add(Own2);
            Image->Parts.Add(Own2);
        }
        return Own;
    };
    Stock.Figure = [this](const TCHAR *Name) {
        auto *Rig = NewObject<UPoseableMeshComponent>(Stage);
        Rig->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        // The hero's own lights fall on everybody who is made like a hero.
        Rig->SetLightingChannels(true, true, false);
        Rig->SetCastShadow(true);
        Rig->SetCastContactShadow(true);
        Rig->SetSkinnedAssetAndUpdate(LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/Figures/%s.%s"), Name, Name)));
        Rig->SetMaterial(0, Surface);
        Rig->SetWorldLocation(Cinema::District);
        Rig->RegisterComponent();
        FilmCast.Add(Rig);
        return Rig;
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
    // A lamp that is out still draws its shadows, so take it off the set.
    for (auto &Lamp : FilmLamps)
        if (const bool Lit = Lamp->Intensity > 0.f; Lit != bool(Lamp->bAffectsWorld))
        {
            Lamp->bAffectsWorld = Lit;
            Lamp->MarkRenderStateDirty();
        }
    Staged = Shot.Hero;
    Staged->Feet += Cinema::District;
    Staged->Palm += Cinema::District;
    Staged->Hilt += Cinema::District;
    Staged->LeftFoot.At += Cinema::District;
    Staged->RightFoot.At += Cinema::District;
    Imaged = Shot.Image;
    if (Imaged)
        for (FVector *P : {&Imaged->Feet, &Imaged->Palm, &Imaged->Hilt, &Imaged->LeftFoot.At, &Imaged->RightFoot.At})
            *P += Cinema::District;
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
        Cape.Hang();
        if (Image)
            Image->Cape.Hang();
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
    for (auto &Rig : FilmCast)
        Rig->DestroyComponent();
    FilmParts.Reset();
    FilmLamps.Reset();
    FilmCast.Reset();
    Image.Reset();
    Imaged.Reset();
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
            const double X = 1236, Y = 150;
            B.Light({X, Y + 40}, 620, 260, A(Coal, .26 * Lit));
            const double Wide = 250. * Smooth((T - .25) / 1.2);
            for (int S : {-1, 1})
            {
                B.Line(X + S * 26, Y + 68, X + S * (26 + Wide), Y + 68, A(Brass, .9 * Lit), 2);
                B.Gem({X + S * (32 + Wide), Y + 68}, 4, 6, A(Trials::Sun, Lit));
            }
            B.Gem({X, Y + 68}, 9, 13, A(Trials::Sun, Lit));
            B.Text(Film->Title(), X, Y, 86, A(Dye(0xffe3a6), Lit), true, true, 680, 150 - int(60 * Lit));
            // One after the other, as if somebody counted.
            const auto Tally = Film->Tally();
            for (int I = 0; I < Tally.Num(); ++I)
            {
                const double On = Left * Smooth((T - 1.3 - .45 * I) / .7), Pitch = 158., At = X + (I - (Tally.Num() - 1) * .5) * Pitch;
                if (On < .003)
                    continue;
                B.Text(Tally[I].Number, At, Y + 116, 38, A(Ivory, On), true, true, Pitch - 12);
                B.Text(Tally[I].Of, At, Y + 150, 19, A(Dye(0xffe3a6), .85 * On), true, true, Pitch - 12);
            }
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
    if (const auto *Asks = Screening == EScreening::Held ? Film->Ask() : nullptr)
    {
        const double On = Smooth((Clock - FilmBeat) / .5);
        B.Fade(0, 660, 1600, 166, A(Coal, 0), A(Coal, .72 * On));
        Spoken(Asks->Say, On);
        if (On > .8)
            QuestEnamel::Buttons(B, {{TEXT("Enter"), Asks->Yes, true, true}, {TEXT("Esc"), Asks->No}}, 800, 776, 25, Ivory, true);
        B.Flush();
        return;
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

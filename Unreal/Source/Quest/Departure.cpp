#include "Meadow.h"
#include "Cinema.h"
#include "Enamel.h"
#include "Preferences.h"
#include "Engine/Canvas.h"
#include "MediaPlayer.h"
#include "MediaSoundComponent.h"
#include "MediaTexture.h"

namespace
{
constexpr double DimSeconds = .29, SkipSeconds = .18, RevealSeconds = .36;

FString DepartureFile()
{
#if !UE_BUILD_SHIPPING
    // The test harness can screen a short excerpt before the master exists.
    FString Override;
    if (FParse::Value(FCommandLine::Get(), TEXT("QuestDepartureFile="), Override))
        return FPaths::ConvertRelativePathToFull(Override);
#endif
    const TCHAR *Film = TEXT("Quest-Departure-07.mp4");
#if WITH_EDITOR
    const FString Local = FPaths::ConvertRelativePathToFull(
        FPaths::ProjectDir() / TEXT("../Cinematics/Departure-07") / Film);
    if (FPaths::FileExists(Local))
        return Local;
#endif
    return FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Movies") / Film);
}
}

bool AMeadowHUD::CanWatchDeparture() const
{
    if (!Ready || !Sheet || SheetPage != 2 || HiddenUI || Reviewing || !Run.Frame || Run.Object(TEXT("panel")))
        return false;
    const auto Book = Run.Object(TEXT("journal"));
    bool Eligible = false;
    return Book && Book->TryGetBoolField(TEXT("ready"), Eligible) && Eligible;
}

// A departure that the game plays by itself takes the place of the rendered film
// everywhere, as soon as a scene with this name is there.
bool AMeadowHUD::DepartureInstalled()
{
    if (Cinema::Find(Cinema::Voyage))
        return true;
    // Discover a newly rendered film without querying the disk every frame.
    const double Now = FPlatformTime::Seconds();
    if (Now >= DepartureCheckAt)
    {
        HasDepartureFile = FPaths::FileExists(DepartureFile());
        DepartureCheckAt = Now + 1.;
    }
    return HasDepartureFile && !DepartureBroken;
}

// The end of Act I, whatever this build has of it: the rendered film, or the
// scene that the game plays by itself.
void AMeadowHUD::WatchDeparture()
{
    if (DepartureInstalled())
        OpenDeparture();
    else if (!Film)
        OpenFilm(Cinema::Finale, true);
}

// Dark if the picture before it has already gone.
void AMeadowHUD::OpenDeparture(bool Dark)
{
    if (Cinema::Find(Cinema::Voyage))
    {
        if (!Film)
            OpenFilm(Cinema::Voyage, true);
        return;
    }
    const FString File = DepartureFile();
    if (!FPaths::FileExists(File))
    {
        UE_LOG(LogTemp, Warning, TEXT("Quest Departure film not installed. Render the film in Cinematics/Departure-07."));
        CloseDeparture(true);
        return;
    }

    DepartureOver = DepartureHeld = false;
    DepartureShown = 0.;
    DeparturePosition = FTimespan::Zero();
    DepartureProgress = FPlatformTime::Seconds();
    DepartureFadeAt = DepartureProgress - (Dark ? DimSeconds : 0.);
    DeparturePlayer = NewObject<UMediaPlayer>(this);
    DeparturePlayer->PlayOnOpen = false;
#if PLATFORM_MAC || PLATFORM_WINDOWS
    // The desktop local-file decoder keeps the picture on the audio clock.
    DeparturePlayer->SetDesiredPlayerName(TEXT("ElectraProtron"));
#endif
    DeparturePlayer->OnEndReached.AddDynamic(this, &AMeadowHUD::DepartureEnded);
    DeparturePicture = NewObject<UMediaTexture>(this);
    DeparturePicture->NewStyleOutput = true;
    DeparturePicture->SetMediaPlayer(DeparturePlayer);
    DeparturePicture->UpdateResource();
    if (GetWorld()->AllowAudioPlayback())
    {
        DepartureSound = NewObject<UMediaSoundComponent>(this);
        DepartureSound->bAllowSpatialization = false;
        DepartureSound->bIsUISound = true;
        DepartureSound->SetMediaPlayer(DeparturePlayer);
        DepartureSound->RegisterComponent();
        DepartureSound->Start();
#if !UE_BUILD_SHIPPING
        if (!ProbeMode.IsEmpty())
        {
            // Exercise the real decoder and inspect the waveform without
            // playing the film through the tester's speakers.
            DepartureSound->SetVolumeMultiplier(0.f);
            DepartureSound->SetEnableEnvelopeFollowing(true);
        }
#endif
    }
    if (!DeparturePlayer->OpenFile(File))
        CloseDeparture(true);
}

void AMeadowHUD::DepartureEnded()
{
    // Close on Tick, outside the decoder's event dispatch.
    DepartureOver = true;
}

void AMeadowHUD::TickDeparture()
{
    if (!DeparturePlayer)
        return;
    bool Skip = false;
    const double Now = FPlatformTime::Seconds();
    if (auto *Keys = Cast<UQuestViewport>(GetWorld()->GetGameViewport()))
    {
        // The standalone screening has no game to collect the input.
        if (PreviewDeparture)
            Keys->Poll(Now);
        if (Keys->Screen.Pointing() || !Keys->Commands.IsEmpty())
            DepartureShown = Now + 2.6;
        for (const FString &Command : Keys->Commands)
        {
            using namespace QuestPreferences;
            FString Level;
            if (Command == TEXT("Escape"))
                Skip = true;
            else if ((Command == TEXT("SpaceBar") || Command == TEXT("Text: ") || Command == TEXT("Menu:Start")) &&
                     DepartureVisible && DepartureExitAt == 0.)
            {
                DepartureHeld = !DepartureHeld;
                DepartureHeld ? DeparturePlayer->Pause() : DeparturePlayer->Play();
            }
            else if (Command == TEXT("Left") || Command == TEXT("Right"))
                Nudge(Option::Film, Command == TEXT("Left") ? -1 : 1);
            else if (Command.Split(TEXT("Film:"), nullptr, &Level))
                Change(Option::Film, FCString::Atoi(*Level));
        }
        Keys->Discard();
    }
    if (DepartureHeld)
        DepartureProgress = Now; // A paused film has not stalled.
#if !UE_BUILD_SHIPPING
    if (ProbeMode.IsEmpty())
#endif
        if (DepartureSound && DepartureExitAt == 0.)
            DepartureSound->SetVolumeMultiplier(QuestPreferences::Volume(QuestPreferences::ESound::Film));

    // Prepare the decoder while the Journey card fades away. Play from the
    // first frame, including the whole opening cue, even on a slower disk.
    if (!Skip && !DepartureVisible && DepartureExitAt == 0. && DeparturePlayer->IsReady() &&
        (PreviewDeparture || Now - DepartureFadeAt >= DimSeconds))
    {
        if (!DeparturePlayer->Play())
        {
            CloseDeparture(true);
            return;
        }
        DepartureVisible = true;
        DepartureProgress = Now;
#if !UE_BUILD_SHIPPING
        if (!ProbeMode.IsEmpty())
            ProbeBegin = Now;
#endif
    }
    const FTimespan Position = DeparturePlayer->GetTime();
    if (Position > DeparturePosition)
    {
        DeparturePosition = Position;
        DepartureProgress = Now;
    }
#if !UE_BUILD_SHIPPING
    if (PreviewDeparture && ProbeMode == TEXT("DeparturePreview"))
        ProbeDeparture();
#endif
    if ((Skip || DepartureOver) && DepartureExitAt == 0.)
    {
        // The end event can precede the last buffered samples. Keep the
        // sinks alive through that short tail and dissolve the final frame.
        const double Tail = (DeparturePlayer->GetDuration() - DeparturePosition).GetTotalSeconds();
        DepartureExitAt = Now;
        DepartureExitSeconds = Skip ? SkipSeconds : FMath::Clamp(Tail, 0., RevealSeconds);
        if (Skip && DepartureSound)
            DepartureSound->FadeOut(SkipSeconds, 0.f);
    }
    // A missing decoder or damaged file must never trap the player.
    if (DepartureExitAt > 0. && Now - DepartureExitAt >= DepartureExitSeconds)
        CloseDeparture();
    else if (DeparturePlayer->HasError() || Now - DepartureProgress > 12.)
        CloseDeparture(true);
}

void AMeadowHUD::CloseDeparture(bool Failed)
{
    if (Failed)
    {
        // It would fail again. The game has an end of its own to show instead.
        DepartureBroken = true;
        UE_LOG(LogTemp, Warning, TEXT("Quest Departure playback unavailable"));
    }
    if (DepartureSound)
    {
        DepartureSound->Stop();
        DepartureSound->SetMediaPlayer(nullptr);
        DepartureSound->DestroyComponent();
        DepartureSound = nullptr;
    }
    if (DeparturePicture)
    {
        DeparturePicture->SetMediaPlayer(nullptr);
        DeparturePicture = nullptr;
    }
    if (DeparturePlayer)
    {
        DeparturePlayer->OnEndReached.RemoveDynamic(this, &AMeadowHUD::DepartureEnded);
        DeparturePlayer->Close();
        DeparturePlayer = nullptr;
        DepartureVisible = false;
        DepartureExitAt = 0.;
        DepartureFadeAt = FPlatformTime::Seconds();
    }
    if (Failed && !PreviewDeparture)
        WatchDeparture();
    if (PreviewDeparture)
    {
#if !UE_BUILD_SHIPPING
        if (ProbeMode == TEXT("DeparturePreview"))
        {
            Failed |= !DepartureOver || !ProbeCount || ProbeMax <= 0. || Run.Frame.IsValid();
            UE_LOG(LogTemp, Display, TEXT("Quest probe %s DeparturePreview %.3fs, peak %.6f"),
                   Failed ? TEXT("failed") : TEXT("passed"), DepartureFadeAt - ProbeBegin, ProbeMax);
        }
#endif
        FPlatformMisc::RequestExitWithStatus(false, Failed ? 1 : 0);
    }
}

void AMeadowHUD::DrawDepartureFade()
{
    const double Elapsed = FPlatformTime::Seconds() - DepartureFadeAt;
    if (!DeparturePlayer && Elapsed >= RevealSeconds)
        return;
    const float Alpha = DeparturePlayer ? FMath::SmoothStep(0., DimSeconds, Elapsed)
                                        : 1. - FMath::SmoothStep(0., RevealSeconds, Elapsed);
    DrawRect({0, 0, 0, Alpha}, 0, 0, Canvas->SizeX, Canvas->SizeY);
}

void AMeadowHUD::DrawDeparture()
{
    const float Width = Canvas->SizeX, Height = Canvas->SizeY;
    DrawRect(FLinearColor::Black, 0, 0, Width, Height);
    if (!DepartureVisible || !DeparturePicture || !DeparturePicture->GetResource())
        return;
    const float Aspect = DeparturePicture->GetAspectRatio();
    if (Aspect <= 0)
        return;
    const float W = FMath::Min(Width, Height * Aspect), H = W / Aspect;
    DrawTexture(DeparturePicture, (Width - W) * .5f, (Height - H) * .5f,
                W, H, 0, 0, 1, 1, FLinearColor::White, BLEND_Opaque);
    if (DepartureExitAt > 0.)
    {
        const float Alpha = FMath::SmoothStep(0., DepartureExitSeconds, FPlatformTime::Seconds() - DepartureExitAt);
        DrawRect({0, 0, 0, Alpha}, 0, 0, Width, Height);
    }
    else
        DrawDepartureControls();
}

void AMeadowHUD::DrawDepartureControls()
{
    using namespace Trials;
    auto *Screen = QuestControls::FScreen::Painting();
    const double Left = DepartureHeld ? 1. : DepartureShown - FPlatformTime::Seconds();
    if (Screen)
    {
        if (Left <= 0.)
            Screen->Rest();
        Screen->Offer(TEXT("Escape"));
        Screen->Offer(TEXT("SpaceBar"), EKeys::Gamepad_FaceButton_Bottom);
    }
    if (Left <= 0.)
        return;
    static const View Blank = MakeShared<FJsonObject>();
    Memory Still;
    Board B(Canvas, Typeface, Blank, Still, Clock, .1, TEXT("film"));
    B.Fade(0, 760, 1600, 140, A(Coal, 0), A(Coal, .86));
    QuestEnamel::Buttons(B, {{TEXT("Space"), DepartureHeld ? TEXT("Resume") : TEXT("Pause"), true, true},
                             {TEXT("Esc"), TEXT("Skip")}}, 72, 846, 21, Ivory);
    const int Level = QuestPreferences::Value(QuestPreferences::Option::Film);
    constexpr double X = 1180, W = 280, Y = 846;
    B.Text(TEXT("Volume"), 1070, Y, 20, Mute);
    B.Gauge(X, Y - 5, W, 10, Level * .01, Sun);
    B.Gem({X + W * Level * .01, Y}, 9, 13, Ivory);
    B.Text(FString::Printf(TEXT("%d%%"), Level), 1504, Y, 20, Ivory, true);
    if (Screen)
    {
        QuestControls::FTarget Slide;
        Slide.Area = FBox2D(P(X, Y - 22), P(X + W, Y + 22));
        Slide.Press = TEXT("Film:%");
        Slide.Kind = QuestControls::FTarget::EKind::Slide;
        Screen->Add(Slide);
    }
    B.Flush();
}

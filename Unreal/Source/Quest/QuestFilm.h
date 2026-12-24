#pragma once

#if !UE_BUILD_SHIPPING
#include "CoreMinimal.h"
#include "Engine/GameViewportClient.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "UnrealClient.h"

// Draws from the running viewport. Timestamps keep the movie at game
// speed across expensive AI turns, scene changes and uneven readbacks.
struct FQuestFilm
{
    FDelegateHandle Handle;
    double Last = -1., Started = -1., PausedAt = -1.;

    void Start()
    {
        if (Handle.IsValid() || !FParse::Param(FCommandLine::Get(), TEXT("QuestFilm")))
            return;
        // StartProbe already confined this path to an isolated test account.
        const auto Profiles = FPlatformMisc::GetEnvironmentVariable(TEXT("QUEST_DIR"));
        const auto Folder = FPaths::GetPath(Profiles) / TEXT("Frames");
        Started = FPlatformTime::Seconds();
        PausedAt = -1.;
        Handle = UGameViewportClient::OnScreenshotCaptured().AddLambda(
            [this, Folder](int32 W, int32 H, const TArray<FColor> &Pixels) {
                const auto Stamp = FMath::RoundToInt64((FPlatformTime::Seconds() - Started) * 1000000.);
                const auto Path = Folder / FString::Printf(TEXT("view-%012lld.jpg"), static_cast<long long>(Stamp));
                TArray64<uint8> Bytes;
                if (!FImageUtils::CompressImage(Bytes, TEXT("jpg"), FImageView(Pixels.GetData(), W, H), 95) ||
                    !FFileHelper::SaveArrayToFile(Bytes, *Path))
                {
                    UE_LOG(LogTemp, Error, TEXT("Quest film failed to save a viewport frame"));
                    FPlatformMisc::RequestExitWithStatus(false, 3);
                }
            });
    }
    // Omit a stretch of the recording without seeking the running game or
    // saving thousands of frames for a section already in the full film.
    void Sample(double Time, bool Omit = false)
    {
        if (Omit)
        {
            if (PausedAt < 0.)
                PausedAt = Time;
            return;
        }
        if (PausedAt >= 0.)
        {
            Started += Time - PausedAt;
            PausedAt = -1.;
        }
        if (Handle.IsValid() && Time - Last >= 1. / 32. && !FScreenshotRequest::IsScreenshotRequested())
        {
            Last = Time;
            FScreenshotRequest::RequestScreenshot(false);
        }
    }
    void Mark(const TCHAR *Name, double Timestamp) const
    {
        if (Handle.IsValid())
        {
            UE_LOG(LogTemp, Display, TEXT("Quest film marker %s %.6f"), Name, Timestamp - Started);
        }
    }
    void Stop()
    {
        if (Handle.IsValid())
        {
            UGameViewportClient::OnScreenshotCaptured().Remove(Handle);
            Handle.Reset();
        }
    }
    ~FQuestFilm() { Stop(); }
};
#endif

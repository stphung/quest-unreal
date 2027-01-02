#pragma once

#include "GameFramework/GameUserSettings.h"
#include "QuestUserSettings.generated.h"

// Unreal owns the window, the frame rate and VSync, and remembers the last mode
// that was accepted beside the present one. Left alone it accepts a window as
// soon as it changes size, and saves the present mode with any other setting or
// on the way out. A preview must do neither until the player keeps it.
UCLASS(config = GameUserSettings, configdonotcheckdefaults)
class UQuestUserSettings : public UGameUserSettings
{
    GENERATED_BODY()
  public:
    static UQuestUserSettings &Get();
    // Only the player's own game, or a test that names a file, reads and writes settings.
    static bool Persists();

    bool IsFullScreen() const { return GetFullscreenMode() != EWindowMode::Windowed; }
    // The window, or the one that full screen will return to.
    FIntPoint GetWindowSize() const { return IsFullScreen() ? WindowSize : GetScreenResolution(); }

    // Show a window now. It goes back by itself unless the player keeps it in time.
    static constexpr double PreviewSeconds = 15.;
    void Preview(bool Full, FIntPoint Size);
    // Show a window that the player has already accepted.
    void Open(bool Full, FIntPoint Size);
    bool IsPreviewing() const { return PreviewEnds > 0.; }
    double PreviewLeft() const;
    bool CanUseHDR();
    void PreviewHDR(bool Enable);
    bool TestingHDR() const { return HDRTrial; }
    bool HDRReady() const;
#if PLATFORM_WINDOWS && WITH_EDITOR
    void LogOutput(const FString &Label);
#endif
    void FollowHDR();
    void Keep();
    void Revert();

    // Apply the limit for the background, or lift it, once another app comes or goes.
    static constexpr int MatchDisplay = -1;
    void FollowFocus(float RenderLimit);
    int RefreshRate();
    // Discard a performance sample if the game changes outputs mid-check.
    uint32 DisplayRevision();
    int ForegroundLimit();
    UPROPERTY(config)
    int32 BackgroundFrameLimit = 0;

    virtual void SetToDefaults() override;
    virtual void ConfirmVideoMode() override;
    virtual void LoadSettings(bool bForceReload = false) override;
    virtual void SaveSettings() override;

  protected:
    // On a new version Unreal deletes this whole file, and with it the player's
    // other settings and the names that Quest remembers.
    virtual bool IsVersionValid() override { return true; }
    virtual float GetEffectiveFrameRateLimit() override;

  private:
    // Unreal keeps one size, and full screen replaces it with the display's.
    UPROPERTY(config)
    FIntPoint WindowSize = FIntPoint::ZeroValue;
    UPROPERTY(config)
    FIntPoint LastConfirmedWindowSize = FIntPoint::ZeroValue;

    FIntPoint Fit(FIntPoint Size) const;
    void Show(bool Full, FIntPoint Size);
    double PreviewEnds = 0.;
    double ProbeAfter = 0., OutputDeadline = 0.;
    void *LastScreen = nullptr, *HDRScreen = nullptr;
    bool HasHeadroom = false, ActiveHeadroom = false, HDRTrial = false;
#if PLATFORM_WINDOWS
    TSharedPtr<struct FQuestWindowsOutput> WindowsOutput;
#endif
    int LastHz = 0, AppliedHz = 0;
    void *RateScreen = nullptr;
    uint32 RateRevision = 0;
    double RefreshAfter = 0.;
    float InterpolationLimit = 0.f;
    bool Front = true; // What the present frame rate was chosen for.
};

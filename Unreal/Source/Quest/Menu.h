#pragma once

#include "Challenges.h"
#include "Debug.h"
#include "Preferences.h"

// The menus that belong to this game and not to Quest's rules. They open over
// any screen, and the hero keeps fighting behind them.
class FQuestMenu
{
  public:
    enum class EPage : uint8
    {
        Closed,
        Game,
        Settings,
        Checking,
        Comparing,
        ConfirmGraphics,
        Keyboard,
        Quit
    };
    // What the menu was opened over decides what it can offer.
    enum class EPlace : uint8
    {
        Field,
        Roster,
        Entry, // Naming the first hero, or an account that cannot be saved.
        Panel
    };
    EPlace Place = EPlace::Field;
    FString Warning;      // Why the last save failed.
    int PendingChallenges = 0;
    bool Contest = false; // A challenge would be lost.
#if QUEST_DEBUG_MENU
    bool Playtesting = false;
    bool HasMeasurement() const { return Page == EPage::ConfirmGraphics && !Measurement.IsEmpty(); }
    int SettingsRow() const { return Row; }
#endif

    bool IsOpen() const
    {
        return Page != EPage::Closed;
    }
    bool ShowsSettings() const
    {
        return Page == EPage::Settings;
    }
    bool IsListening() const
    {
        return Page == EPage::Keyboard && Listening;
    }
    void Open(EPage First = EPage::Game);
    void Close();
    void ShowSettings(QuestPreferences::EPage Section, int At = 0);
    // Adds what the rest of the game has to do, such as "Leave" or "Quit".
    void Take(const FString &Command, UWorld *World, TArray<FString> &Out);
    bool ConsumeQuit();
    ~FQuestMenu();
    void CheckAfterDrawing();
    void CancelCheck();
    void Draw(Trials::Board &B);
    static void DrawTrial(Trials::Board &B);

  private:
    enum class EItem : uint8
    {
        Resume,
        Settings,
        Checking,
        ConfirmGraphics,
        Playtest,
        Heroes,
        Wiki,
        Report,
        Quit
    };
    enum class EQuit : uint8
    {
        Hidden,
        Shown,
        Confirmed
    };
    EPage Page = EPage::Closed;
    EQuit Quit = EQuit::Hidden;
    QuestPreferences::EPage Section = QuestPreferences::EPage::Display;
    int Item = 0, Row = 0, Key = 0;
    bool Listening = false;
    FString Refused;
    FName PendingOption;
    int PendingValue = 0;
    bool Comparing() const { return Page == EPage::Comparing; }
    double CompareUntil = 0.;
    FString OriginalPreset;
    double NextSliderTick = 0.;
    bool Monochrome = false, CheckReady = false;

    TSharedPtr<class FQuestSceneCheck> Sample;
    FString Measurement;
    void StartSample();
    void StopSample();

    TArray<EItem> Items() const;
    TArray<const QuestPreferences::FOption *> Rows() const;
    void Turn(int By);
    void Perform(EItem Chosen, TArray<FString> &Out);
    void Bind(const FString &Name);
    void DrawGame(Trials::Board &B);
    void DrawSettings(Trials::Board &B);
    void DrawConfirmation(Trials::Board &B);
    void DrawKeyboard(Trials::Board &B);
    void DrawQuit(Trials::Board &B);
};

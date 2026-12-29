#include "Meadow.h"

#if QUEST_DEBUG_MENU && WITH_DEV_AUTOMATION_TESTS
#include "Engine/Engine.h"
#include "Misc/AutomationTest.h"
#include "Preferences.h"

// Run on a fresh offscreen playtest account with check_name_entry.py.
// These are viewport events, including the character supplied by the OS.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestNameEntryTest, "Quest.Input.NameEntry",
                                 EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FQuestNameEntryTest::RunTest(const FString &Parameters)
{
    TestEqual(TEXT("Thousands"), Trials::CompactCount(999949), FString(TEXT("999.9k")));
    TestEqual(TEXT("Round to millions"), Trials::CompactCount(999950), FString(TEXT("1.0M")));
    TestEqual(TEXT("Accented capitals"), FText::FromString(TEXT("Zoë")).ToUpper().ToString(), FString(TEXT("ZOË")));
    auto *Keys = Cast<UQuestViewport>(GEngine->GameViewport);
    if (!TestTrue(TEXT("Disposable name screen"), FApp::IsUnattended() && Keys && Keys->Playtesting &&
                                                     Keys->Screen.IsTyping() && QuestPreferences::StandardKeys()))
        return false;

    auto Key = [Keys](FKey Code, EInputEvent Event) {
        Keys->InputKey(FInputKeyEventArgs(Keys->Viewport, FInputDeviceId::CreateFromInternalId(0), Code, Event,
                                         FPlatformTime::Cycles64()));
    };
    auto Expect = [&](const TCHAR *Case, const TCHAR *Commands) {
        TArray<FString> Pending;
        Keys->Drain(Pending);
        TestEqual(Case, FString::Join(Pending, TEXT("|")), FString(Commands));
    };
    auto Draw = [&](bool Typing) {
        Keys->Screen.Begin({1600, 900});
        if (Typing)
            Keys->Screen.Type();
        Keys->Screen.End();
    };

    Keys->TryKey(EKeys::N, 'N', true);
    Keys->TryKey(EKeys::E, TEXT('é'));
    Expect(TEXT("Ordinary and composed text once"), TEXT("Text:N|Text:é"));
#if PLATFORM_MAC
    Key(EKeys::LeftAlt, IE_Pressed);
    Keys->TryKey(EKeys::O, TEXT('ø'), true);
    Key(EKeys::LeftAlt, IE_Released);
    Expect(TEXT("Left Option once"), TEXT("Text:ø"));
    Key(EKeys::RightAlt, IE_Pressed);
    Keys->TryKey(EKeys::E, 0);
    Keys->TryKey(EKeys::A, TEXT('å'));
    Key(EKeys::RightAlt, IE_Released);
    Expect(TEXT("No fallback for a dead key, then right Option"), TEXT("Text:å"));
#endif
#if PLATFORM_WINDOWS
    Key(EKeys::LeftControl, IE_Pressed);
    Key(EKeys::RightAlt, IE_Pressed);
    Keys->TryKey(EKeys::E, TEXT('é'), true);
    Key(EKeys::RightAlt, IE_Released);
    Key(EKeys::LeftControl, IE_Released);
    Expect(TEXT("AltGr once"), TEXT("Text:é"));
#endif
    for (FKey Shortcut : {EKeys::LeftCommand, EKeys::RightControl})
    {
        Key(Shortcut, IE_Pressed);
        Keys->TryKey(EKeys::C, 'c');
        Key(EKeys::LeftAlt, IE_Pressed);
        Keys->TryKey(EKeys::O, TEXT('ø'));
        Key(EKeys::LeftAlt, IE_Released);
        Key(Shortcut, IE_Released);
    }
    Expect(TEXT("Shortcuts stay with the system"), TEXT(""));

    Key(EKeys::BackSpace, IE_Pressed);
    Key(EKeys::BackSpace, IE_Repeat);
    Expect(TEXT("One erase per frame"), TEXT("BackSpace"));
    Key(EKeys::BackSpace, IE_Repeat);
    Expect(TEXT("Held erase"), TEXT("BackSpace"));
    Key(EKeys::BackSpace, IE_Repeat);
    Expect(TEXT("Still held"), TEXT("BackSpace"));
    Key(EKeys::BackSpace, IE_Released);
    Key(EKeys::BackSpace, IE_Repeat);
    Expect(TEXT("Released erase"), TEXT(""));

    QuestPreferences::Swap(EKeys::BackSpace, EKeys::B);
    {
        QuestControls::FPainting Paint(&Keys->Screen, {1600, 900});
        Keys->Screen.Type();
        TestEqual(TEXT("Printed caption while naming"),
                  QuestControls::Caption({TEXT("Backspace"), TEXT("BackSpace")}), FString(TEXT("Backspace")));
    }
    Keys->TryKey(EKeys::B, 'b');
    Expect(TEXT("Printed key while naming"), TEXT("Text:b"));
    Key(EKeys::BackSpace, IE_Pressed);
    Expect(TEXT("Printed Backspace while naming"), TEXT("BackSpace"));
    Draw(false);
    Keys->Poll(FPlatformTime::Seconds());
    Draw(true);
    Key(EKeys::BackSpace, IE_Repeat);
    Key(EKeys::BackSpace, IE_Released);
    Expect(TEXT("An old hold cannot erase in a new field"), TEXT(""));
    Draw(false);
    Keys->TryKey(EKeys::B, 'b', true);
    Expect(TEXT("Remapped erase outside names"), TEXT("BackSpace"));
    QuestPreferences::ResetKeys();
    Key(EKeys::LeftAlt, IE_Pressed);
    Keys->TryKey(EKeys::O, TEXT('ø'));
    Key(EKeys::LeftAlt, IE_Released);
    Key(EKeys::BackSpace, IE_Repeat);
    Expect(TEXT("No Option text or held erase outside names"), TEXT(""));

    Draw(true);
    Keys->TryPad(EKeys::Gamepad_FaceButton_Bottom);
    Draw(true);
    Key(EKeys::BackSpace, IE_Pressed);
    Draw(true);
    Key(EKeys::BackSpace, IE_Repeat);
    Key(EKeys::BackSpace, IE_Released);
    Expect(TEXT("A wake press cannot erase"), TEXT(""));
#if PLATFORM_MAC
    Keys->TryPad(EKeys::Gamepad_FaceButton_Bottom);
    Draw(true);
    Key(EKeys::LeftAlt, IE_Pressed);
    Keys->TryKey(EKeys::O, TEXT('ø'));
    Key(EKeys::LeftAlt, IE_Released);
    Expect(TEXT("Option wakes the keyboard without typing"), TEXT(""));
    TestFalse(TEXT("Keyboard active"), Keys->Screen.Controller());
    Draw(true);
#endif
    Keys->TryKey(EKeys::Escape, 0, true);
    Expect(TEXT("Cancel once"), TEXT("Escape"));

    // Let the game consume these and check the resulting name from the live frame.
#if PLATFORM_MAC
    Key(EKeys::LeftShift, IE_Pressed);
    Key(EKeys::LeftAlt, IE_Pressed);
    Keys->TryKey(EKeys::A, TEXT('Å'));
    Key(EKeys::LeftAlt, IE_Released);
    Key(EKeys::LeftShift, IE_Released);
#else
    Keys->TryKey(EKeys::A, TEXT('Å'));
#endif
    Keys->TryKey(EKeys::N, 'n');
    Keys->TryKey(EKeys::E, TEXT('é'));
    Keys->TryKey(EKeys::X, 'x');
    Keys->TryKey(EKeys::Y, 'y');
    Key(EKeys::BackSpace, IE_Pressed);
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Key]() {
        Key(EKeys::BackSpace, IE_Repeat);
        Key(EKeys::BackSpace, IE_Released);
        return true;
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Key]() {
        Key(EKeys::BackSpace, IE_Repeat);
        return true;
    }));
    return true;
}
#endif

#include "Meadow.h"

namespace QuestInterfaceAudio
{
using Trials::View;

// Each publication is a fresh JSON tree, even if nothing moved. Only
// compare the fields that a particular board exposes to the player.
struct FChange
{
    View Before, After;

    bool Changed(const TCHAR *Field) const
    {
        const auto A = Before ? Before->TryGetField(Field) : nullptr;
        const auto B = After ? After->TryGetField(Field) : nullptr;
        return A && B ? !FJsonValue::CompareEqual(*A, *B) : A != B;
    }

    FString S(const TCHAR *Field) const
    {
        FString Value;
        if (After)
            After->TryGetStringField(Field, Value);
        return Value;
    }

    bool Flag(const TCHAR *Field) const
    {
        bool Value = false;
        return After && After->TryGetBoolField(Field, Value) && Value;
    }

    bool Increased(const TCHAR *Field) const
    {
        double Was, Now;
        return Before && After && Before->TryGetNumberField(Field, Was) && After->TryGetNumberField(Field, Now) && Now > Was;
    }

    FChange Object(const TCHAR *Field) const
    {
        auto Get = [Field](const View &Parent) -> View {
            const View *Found = nullptr;
            return Parent && Parent->TryGetObjectField(Field, Found) ? *Found : nullptr;
        };
        return {Get(Before), Get(After)};
    }
};

const FName UiMove(TEXT("UiMove")), UiAccept(TEXT("UiAccept")), UiBack(TEXT("UiBack")), UiWarn(TEXT("UiWarn")),
    BoardMove(TEXT("BoardMove")), Milestone(TEXT("Milestone"));

FName Decision(const FChange &Page)
{
    const FString Mode = Page.S(TEXT("mode"));
    if (Mode == TEXT("QuitConfirm") || Mode == TEXT("LeviathanCatchMiss") ||
        (Page.After->HasField(TEXT("available")) && !Page.Flag(TEXT("available"))))
        return UiWarn;
    if (Mode == TEXT("AchievementUnlocked") || Mode == TEXT("OfflineWelcome") ||
        Mode == TEXT("PatternMilestoneUnlock") || Mode == TEXT("FractureRegionUnlock"))
        return Milestone;
    return UiAccept;
}

FName Board(const FChange &Page, const FString &Kind)
{
    // Never replay movement that happened underneath a blocking card.
    const FChange Alert = Page.Object(TEXT("alert"));
    if (Alert.After)
        return !Alert.Before || Alert.Changed(TEXT("id")) ? Decision(Alert) : NAME_None;
    if (Alert.Before)
        return UiBack;
    const FString Outcome = Page.S(TEXT("outcome"));
    if (!Outcome.IsEmpty())
    {
        if (!Page.Changed(TEXT("outcome")))
            return NAME_None; // Close countdown, reward preview.
        return Outcome == TEXT("Win") ? Milestone : Outcome == TEXT("Loss") ? UiWarn : UiAccept;
    }
    if (Page.Changed(TEXT("forfeit")))
        return Page.Flag(TEXT("forfeit")) ? UiWarn : UiBack;
    if (Page.Changed(TEXT("waiting")))
        return Page.Flag(TEXT("waiting")) ? UiWarn : UiAccept;
    if (Page.Changed(TEXT("lives")) || Page.Changed(TEXT("attempts")) ||
        (Page.Changed(TEXT("danger")) && Page.Flag(TEXT("danger"))) ||
        (Page.Changed(TEXT("warning")) && !Page.S(TEXT("warning")).IsEmpty()))
        return UiWarn;

    // No ticks for elapsed time, falling pieces, scrolling gates, advancing
    // balls or the snake's body. Use one sound for a whole cascade or reveal.
    if (Page.Increased(TEXT("score")) || Page.Increased(TEXT("cleared")) ||
        (Kind == TEXT("FlappyBird") && Page.Increased(TEXT("flap"))) ||
        (Kind == TEXT("Jezzball") && Page.After->HasTypedField<EJson::Array>(TEXT("wall")) &&
         !Page.Before->HasTypedField<EJson::Array>(TEXT("wall"))) ||
        (Kind == TEXT("RunicShift") && Page.Changed(TEXT("motion")) && Page.S(TEXT("motion")) == TEXT("Swap")) ||
        (Kind == TEXT("ShardFusion") && Page.Increased(TEXT("sliding"))) ||
        (Kind == TEXT("Rune") && (Page.Changed(TEXT("draft")) || Page.Changed(TEXT("remaining")))) ||
        ((Kind == TEXT("Sudoku") || Kind == TEXT("Minesweeper")) && Page.Changed(TEXT("grid"))) ||
        Page.Changed(TEXT("moves")) || Page.Changed(TEXT("pieces")) || Page.Changed(TEXT("passes")))
        return BoardMove;
    if (Page.Changed(TEXT("cursor")) || Page.Changed(TEXT("cur")) || Page.Changed(TEXT("selected")) ||
        Page.Changed(TEXT("picked")) || Page.Changed(TEXT("horizontal")) || Page.Changed(TEXT("nextDirection")))
        return UiMove;
    return NAME_None;
}

FName Panel(const FChange &Page, const FString &Tag, const FString &Previous)
{
    if (!Page.After)
        return Page.Before ? (Previous == TEXT("lobby") ? UiAccept : UiBack) : NAME_None;
    if (Tag == TEXT("decision"))
    {
        if (Tag != Previous || Page.Changed(TEXT("id")) || Page.Changed(TEXT("mode")) || Page.Changed(TEXT("available")))
            return Decision(Page);
        // BrowserLink only adds a tip on failure. The report uses the same
        // field for success and failure, so give it a neutral update.
        if (Page.Changed(TEXT("tip")))
        {
            if (Page.S(TEXT("mode")) == TEXT("BrowserLink") && !Page.S(TEXT("tip")).IsEmpty())
                return UiWarn;
            if (Page.S(TEXT("mode")) == TEXT("BugReport"))
                return UiMove;
        }
        return NAME_None;
    }
    if ((Tag == TEXT("lobby") || Tag == TEXT("accounts")) &&
        Page.Changed(TEXT("warning")) && !Page.S(TEXT("warning")).IsEmpty())
        return UiWarn;
    if (!Page.Before || Tag != Previous)
        return UiAccept;
    if (Page.After->HasField(TEXT("outcome")))
        return Board(Page, Tag);
    if (Tag == TEXT("lobby") && Page.Changed(TEXT("page")))
        return Page.S(TEXT("page")) == TEXT("delete") ? UiWarn : UiAccept;
    if (Tag == TEXT("Menu") && Page.Changed(TEXT("detail")))
        return Page.Flag(TEXT("detail")) ? UiAccept : UiBack;
    if (Tag == TEXT("forge") && Page.Changed(TEXT("phase")))
    {
        const FChange Result = Page.Object(TEXT("result"));
        if (Result.After)
            return Result.Flag(TEXT("success")) ? Milestone : UiWarn;
    }
    const FChange Modal = Page.Object(TEXT("modal"));
    if (Modal.Before && !Modal.After)
        return UiBack;
    if (Modal.After && Modal.Changed(TEXT("kind")))
        return UiAccept;
    if (Page.Changed(TEXT("phase")) || Page.Changed(TEXT("mode")))
        return Page.S(TEXT("mode")) == TEXT("blocked") || !Page.S(TEXT("warning")).IsEmpty() ? UiWarn : UiAccept;
    if (Page.Changed(TEXT("confirm")) || Page.Changed(TEXT("copyReady")) || Page.Changed(TEXT("tithe")) ||
        Page.Changed(TEXT("activeTitle")) || Page.Changed(TEXT("titlesOpen")) ||
        Page.Object(TEXT("vault")).Changed(TEXT("used")) || Page.Object(TEXT("build")).Changed(TEXT("chosenA")) ||
        Page.Object(TEXT("build")).Changed(TEXT("chosenB")))
        return UiAccept;
    if (Page.Changed(TEXT("cursor")) || Page.Changed(TEXT("figure")) || Page.Changed(TEXT("index")) ||
        Page.Changed(TEXT("tier")) || Page.Changed(TEXT("firstWarning")) || Page.Changed(TEXT("selected")) ||
        Page.Changed(TEXT("category")) || Page.Changed(TEXT("titleSelected")) || Page.Changed(TEXT("tab")) ||
        Modal.Changed(TEXT("selected")) || Page.Object(TEXT("build")).Changed(TEXT("cursor")))
        return UiMove;
    return NAME_None;
}
} // namespace QuestInterfaceAudio

FName FQuestInterfaceCue::Observe(const Trials::Memory &Shown, FIntPoint Sheet, const FString &Warning, bool Visible)
{
    using namespace QuestInterfaceAudio;
    FName Sound;
    // A rejected save stays visible even on the quit confirmation or
    // over a hidden HUD. The audio subsystem silences everything in films.
    if (!Warning.IsEmpty() && Warning != LastWarning)
        Sound = UiWarn;
    else if (Visible && WasVisible)
    {
        if (Shown.Last != Last)
            Sound = Panel({Last, Shown.Last}, Shown.Tag, LastTag);
        else if (Sheet != LastSheet)
            Sound = Sheet.X == INDEX_NONE ? UiBack : LastSheet.X == INDEX_NONE ? UiAccept : UiMove;
    }
    Last = Shown.Last;
    LastTag = Shown.Tag;
    LastSheet = Sheet;
    LastWarning = Warning;
    WasVisible = Visible;
    return Sound;
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Serialization/JsonSerializer.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestInterfaceCueTest, "Quest.Audio.Interface",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestInterfaceCueTest::RunTest(const FString &Parameters)
{
    FQuestInterfaceCue Cue;
    Trials::Memory Shown;
    auto Show = [&](const TCHAR *Page, const FString &Json, bool Visible = true) {
        Shown.Tag = Page;
        Shown.Last.Reset();
        if (!Json.IsEmpty())
            TestTrue(TEXT("Read UI sample"), FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Shown.Last));
        return Cue.Observe(Shown, {INDEX_NONE, 0}, {}, Visible);
    };
    using namespace QuestInterfaceAudio;
    const FName Quiet(NAME_None);
    TestEqual(TEXT("Load silently"), Show(TEXT("lobby"), TEXT(R"({"page":"heroes","cursor":0})")), Quiet);
    TestEqual(TEXT("Roster navigation"), Show(TEXT("lobby"), TEXT(R"({"page":"heroes","cursor":1})")), UiMove);
    TestEqual(TEXT("Delete warning"), Show(TEXT("lobby"), TEXT(R"({"page":"delete","cursor":1})")), UiWarn);
    TestEqual(TEXT("No cue per character"), Show(TEXT("lobby"), TEXT(R"({"page":"delete","cursor":1,"name":"A"})")), Quiet);
    TestEqual(TEXT("No hidden card"), Show(TEXT("decision"), TEXT(R"({"mode":"OfflineWelcome"})"), false), Quiet);
    TestEqual(TEXT("No delayed playback on return"), Show(TEXT(""), {}), Quiet);
    TestEqual(TEXT("Grouped achievements"), Show(TEXT("decision"), TEXT(R"({"mode":"AchievementUnlocked","count":4})")), Milestone);
    TestEqual(TEXT("One card only"), Show(TEXT("decision"), TEXT(R"({"mode":"AchievementUnlocked","count":4})")), Quiet);
    TestEqual(TEXT("Close"), Show(TEXT(""), {}), UiBack);
    Show(TEXT("decision"), TEXT(R"({"mode":"BrowserLink","tip":""})"));
    TestEqual(TEXT("Browser could not open"), Show(TEXT("decision"), TEXT(R"({"mode":"BrowserLink","tip":"message"})")), UiWarn);
    Show(TEXT("decision"), TEXT(R"({"mode":"BugReport","tip":"first"})"));
    TestEqual(TEXT("Report feedback is neutral"), Show(TEXT("decision"), TEXT(R"({"mode":"BugReport","tip":"second"})")), UiMove);
    Show(TEXT(""), {});
    TestEqual(TEXT("Journey opens"), Cue.Observe(Shown, {2, 0}, {}, true), UiAccept);
    TestEqual(TEXT("Journey selection"), Cue.Observe(Shown, {2, 1}, {}, true), UiMove);
    TestEqual(TEXT("Write warning"), Cue.Observe(Shown, {2, 1}, TEXT("save"), true), UiWarn);
    TestEqual(TEXT("Persistent warning"), Cue.Observe(Shown, {2, 1}, TEXT("save"), true), Quiet);
    TestEqual(TEXT("Rejected save at quit"), Cue.Observe(Shown, {2, 1}, TEXT("save error"), false), UiWarn);

    struct FBoardAction
    {
        const TCHAR *Kind, *Field, *Before, *After;
    };
    for (const FBoardAction Action : {
             FBoardAction{TEXT("Chess"), TEXT("pieces"), TEXT("[0,1]"), TEXT("[1,0]")},
             {TEXT("Gomoku"), TEXT("pieces"), TEXT("[0]"), TEXT("[1]")},
             {TEXT("Go"), TEXT("passes"), TEXT("0"), TEXT("1")},
             {TEXT("Morris"), TEXT("pieces"), TEXT("[0]"), TEXT("[2]")},
             {TEXT("Sudoku"), TEXT("grid"), TEXT("[[0]]"), TEXT("[[2]]")},
             {TEXT("Minesweeper"), TEXT("grid"), TEXT("[[-1]]"), TEXT("[[-2]]")},
             {TEXT("Rune"), TEXT("draft"), TEXT("[null]"), TEXT("[1]")},
             {TEXT("VaultWarden"), TEXT("moves"), TEXT("0"), TEXT("1")},
             {TEXT("RunicLights"), TEXT("moves"), TEXT("1"), TEXT("2")},
             {TEXT("ShardFusion"), TEXT("sliding"), TEXT("0"), TEXT("1")},
             {TEXT("Snake"), TEXT("score"), TEXT("0"), TEXT("1")},
             {TEXT("FlappyBird"), TEXT("flap"), TEXT("0"), TEXT("0.8")},
             {TEXT("Jezzball"), TEXT("wall"), TEXT("null"), TEXT("[1,1,true,0,0]")},
             {TEXT("RunicShift"), TEXT("motion"), TEXT("\"\""), TEXT("\"Swap\"")}})
    {
        auto ShowBoard = [&](const TCHAR *Value) {
            return Show(Action.Kind, FString::Printf(TEXT(R"({"outcome":"","%s":%s})"), Action.Field, Value));
        };
        ShowBoard(Action.Before);
        TestEqual(Action.Kind, ShowBoard(Action.After), BoardMove);
        TestEqual(TEXT("No repeat on identical snapshot"), ShowBoard(Action.After), Quiet);
    }
    Show(TEXT("Snake"), TEXT(R"({"outcome":"","elapsed":0})"));
    TestEqual(TEXT("No action on timer"), Show(TEXT("Snake"), TEXT(R"({"outcome":"","elapsed":80})")), Quiet);
    TestEqual(TEXT("Pause for forfeit"), Show(TEXT("Snake"), TEXT(R"({"outcome":"","forfeit":true})")), UiWarn);
    TestEqual(TEXT("Loss wins over move"), Show(TEXT("Snake"), TEXT(R"({"outcome":"Loss","score":2})")), UiWarn);
    TestEqual(TEXT("Result countdown"), Show(TEXT("Snake"), TEXT(R"({"outcome":"Loss","closeInMs":100})")), Quiet);

    // Moving the local focus must never synthesize a second command.
    QuestControls::FScreen Screen;
    int Focus = 0;
    Screen.OnFocusMoved.BindLambda([&Focus] { ++Focus; });
    Screen.Begin({1600, 900});
    for (int I = 0; I < 2; ++I)
    {
        QuestControls::FTarget Target;
        Target.Ring = true;
        Target.Press = I == 0 ? TEXT("Text:c") : TEXT("Text:j");
        Target.Area = FBox2D({I * 100., 0.}, {I * 100. + 90., 50.});
        Screen.Add(Target);
    }
    Screen.End();
    TArray<FString> Commands;
    Screen.Travel(TEXT("Right"), Commands);
    TestEqual(TEXT("Reveal focus silently"), Focus, 0);
    Screen.Travel(TEXT("Right"), Commands);
    TestEqual(TEXT("Move focus once"), Focus, 1);
    TestTrue(TEXT("No simulated action"), Commands.IsEmpty());
    Screen.Travel(TEXT("Enter"), Commands);
    TestEqual(TEXT("One confirmed action"), FString::Join(Commands, TEXT("|")), FString(TEXT("Text:j")));
    TestEqual(TEXT("No focus cue on confirmation"), Focus, 1);
    return true;
}
#endif

#include "DeepPlay.h"
#if WITH_EDITOR
#include "HAL/PlatformFileManager.h"
#include "Meadow.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"
#include "Styling/CoreStyle.h"
#include "UnrealClient.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
// The key that skips ahead. Quest has no use for it.
const TCHAR *Ahead = TEXT("Text:]");

// One request of deep_play.py at a time, in files beside the account.
struct FDesk
{
    // The folder of this run, which holds Saved/QuestProfiles.
    FString Folder = FPaths::ConvertRelativePathToFull(
        FPlatformMisc::GetEnvironmentVariable(TEXT("QUEST_DIR")) / TEXT("../.."));
    FString Number, Answer;
    // A request is over once its effect has been on the screen.
    int Pictures = -1;
    double Until = 0, Heard = FPlatformTime::Seconds();
    bool Leaving = false;
    // The button that is held, since when, and the commands there were before.
    FKey Held = EKeys::Invalid;
    double Since = 0;
    int Before = 0;
    TWeakPtr<STextBlock> Hint; // The viewport owns it.
};

// The key that a person would press for this name or character.
void Press(UQuestViewport &Keys, const FString &Name)
{
    if (Name.Len() != 1)
        return Keys.TryKey(FKey(*Name), 0);
    const TCHAR Ch = Name[0];
    const TCHAR *Digits[] = {TEXT("Zero"), TEXT("One"), TEXT("Two"),   TEXT("Three"), TEXT("Four"),
                             TEXT("Five"), TEXT("Six"), TEXT("Seven"), TEXT("Eight"), TEXT("Nine")};
    if (FChar::IsDigit(Ch))
        Keys.TryKey(FKey(Digits[Ch - '0']), Ch);
    else if (FChar::IsAlpha(Ch))
        Keys.TryKey(FKey(*Name.ToUpper()), Ch);
    else
        // Only the character matters for the rest.
        Keys.TryKey(EKeys::Slash, Ch);
}

// Say what the screen made of the press. A click can also hit nothing.
void Hear(FDesk &Desk, const UQuestViewport &Keys)
{
    const int From = FMath::Min(Desk.Before, Keys.Commands.Num());
    // Some things act on the press, others on the release.
    for (int I = From; I < Keys.Commands.Num(); ++I)
        Desk.Answer += (Desk.Answer.IsEmpty() ? TEXT("") : TEXT(" ")) + Keys.Commands[I];
}

// Apply one request. Its answer is sent after the next few pictures.
bool Begin(FDesk &Desk, FQuestSession &Run, UQuestViewport &Keys, const TArray<FString> &Line)
{
    const FString Verb = Line[1];
    auto Word = [&](int Index) { return Line.IsValidIndex(Index) ? Line[Index] : FString(); };
    const FVector2D Place(FCString::Atod(*Word(2)), FCString::Atod(*Word(3)));
    Desk.Before = Keys.Commands.Num();
    Desk.Pictures = 0;
    Desk.Until = 0;
    // A person holds a button for a tenth of a second. The picture moves on under it.
    auto Down = [&](FKey Button, bool Twice) {
        Keys.TryPress(Place, Button, Twice);
        Desk.Held = Button;
        Desk.Since = FPlatformTime::Seconds();
    };
    if (Verb == TEXT("click"))
        Down(EKeys::LeftMouseButton, false);
    else if (Verb == TEXT("doubleclick"))
        Down(EKeys::LeftMouseButton, true);
    else if (Verb == TEXT("rightclick"))
        Down(EKeys::RightMouseButton, false);
    else if (Verb == TEXT("move"))
        Keys.TryPoint(Place);
    else if (Verb == TEXT("wheel"))
        Keys.InputAxis(FInputKeyEventArgs(Keys.Viewport, FInputDeviceId::CreateFromInternalId(0), EKeys::MouseWheelAxis,
                                          float(FCString::Atod(*Word(2))), FApp::GetDeltaTime(), 1,
                                          FPlatformTime::Cycles64()));
    else if (Verb == TEXT("key"))
        // Several fall into one picture, as they do when the computer is slow.
        for (int I = 2; I < Line.Num(); ++I)
            Press(Keys, Line[I]);
    else if (Verb == TEXT("wait"))
        Desk.Until = FPlatformTime::Seconds() + FCString::Atod(*Word(2));
    else if (Verb == TEXT("skip"))
        // Not a press, so no menu or scene can take it for one.
        return Run.Send(TEXT("PlayClock:") + Word(2));
    else if (Verb == TEXT("shot"))
        // The hint is no part of the picture that the game draws.
        FScreenshotRequest::RequestScreenshot(Word(2), Desk.Hint.IsValid() || Keys.HasSliders(), false);
    else if (Verb == TEXT("stop"))
        Desk.Leaving = true;
    Hear(Desk, Keys);
    return true;
}

void Finish(FDesk &Desk, const FQuestSession &Run, const UQuestViewport &Keys)
{
    // Quest's own frame, whole. deep_play.py reads the panel out of it.
    FString Text;
    FJsonSerializer::Serialize(Run.Frame.ToSharedRef(),
                               TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text));
    const auto Utf8 = FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM;
    FFileHelper::SaveStringToFile(Text, *(Desk.Folder / TEXT("frame.json")), Utf8);
    // Never let the other side read half an answer.
    const FString Reply = Desk.Folder / TEXT("reply");
    // With what the press became, and every place that the pointer can press now.
    FString Told = Desk.Number + TEXT("\t") + Desk.Answer;
    // A cinematic covers the overscan too. Report a click inside the 1600 x 900 playtest.
    const FBox2D Picture(FVector2D(0, 0), FVector2D(1600, 900));
    for (const auto &Target : Keys.Screen.Targets())
    {
        const FBox2D Visible = Picture.Overlap(Target.Area);
        if (!Visible.bIsValid || Visible.GetArea() <= 0.)
            continue;
        const FVector2D Middle = Visible.GetCenter();
        Told += FString::Printf(TEXT("\n%.0f\t%.0f\t%s"), Middle.X, Middle.Y, *Target.Press.Replace(TEXT("\n"), TEXT(" ")));
    }
    FFileHelper::SaveStringToFile(Told, *(Reply + TEXT(".new")), Utf8);
    FPlatformFileManager::Get().GetPlatformFile().MoveFile(*Reply, *(Reply + TEXT(".new")));
    Desk.Pictures = -1;
    if (Desk.Leaving)
        FPlatformMisc::RequestExit(false);
}

FString Help(const TSharedPtr<FJsonObject> &Staged)
{
    FString Text;
    Staged->TryGetStringField(TEXT("hint"), Text);
    return Text;
}

// A line in the corner that no interface of the game knows about.
void ShowHint(FDesk &Desk, const FQuestSession &Run, UQuestViewport &Keys)
{
    auto Line = Desk.Hint.Pin();
    if (!Line)
    {
        Desk.Hint = Line = SNew(STextBlock)
                               .ColorAndOpacity(FLinearColor(1, .82, .5, .9))
                               .Font(FCoreStyle::GetDefaultFontStyle("Regular", 11));
        Keys.AddViewportWidgetContent(SNew(SBox)
                                          .HAlign(HAlign_Left)
                                          .VAlign(VAlign_Bottom)
                                          .Padding(8)
                                          .Visibility(EVisibility::HitTestInvisible)[SNew(SBorder)
                                                          .BorderBackgroundColor(FLinearColor(0, 0, 0, .6))
                                                          .Padding(FMargin(8, 3))[Line.ToSharedRef()]],
                                      1000);
    }
    // Only the private library sends this object, with its line of help.
    const auto &Staged = Run.Frame;
    const TSharedPtr<FJsonObject> *Time = nullptr;
    if (Staged->TryGetObjectField(TEXT("playClock"), Time))
        Line->SetText(FText::FromString(Help(*Time)));
}

// Take up a request, or finish the one before.
bool Serve(FDesk &Desk, FQuestSession &Run, UQuestViewport &Keys, bool Person)
{
    const double Now = FPlatformTime::Seconds();
    if (Desk.Held.IsValid())
    {
        if (++Desk.Pictures > 2 && Now - Desk.Since > .09)
        {
            Desk.Before = Keys.Commands.Num();
            Keys.TryRelease(Desk.Held);
            Hear(Desk, Keys);
            Desk.Held = EKeys::Invalid;
            Desk.Pictures = 0;
        }
        return true;
    }
    if (Desk.Pictures >= 0)
    {
        // The press reaches Quest in this tick. Then it has to be drawn.
        if (++Desk.Pictures > 4 && Now >= Desk.Until && Keys.Commands.IsEmpty())
            Finish(Desk, Run, Keys);
        return true;
    }
    const FString Request = Desk.Folder / TEXT("request");
    FString Text;
    if (IFileManager::Get().FileExists(*Request) && FFileHelper::LoadFileToString(Text, *Request))
    {
        IFileManager::Get().Delete(*Request);
        TArray<FString> Line;
        Text.TrimEnd().ParseIntoArray(Line, TEXT("\t"));
        Desk.Heard = Now;
        if (Line.Num() >= 2)
        {
            Desk.Number = Line[0];
            Desk.Answer.Reset();
            return Begin(Desk, Run, Keys, Line);
        }
    }
    // Nobody is left to stop a game that runs without a window.
    if (!Person && Now - Desk.Heard > 3600.)
    {
        UE_LOG(LogTemp, Display, TEXT("Quest closes after an hour without a request"));
        Desk.Heard = Now;
        FPlatformMisc::RequestExit(false);
    }
    return true;
}
} // namespace

bool QuestDeepPlay::Tick(FQuestSession &Run, UQuestViewport &Keys)
{
    // Never destroyed. At the end of the process the engine is gone already.
    static FDesk &Desk = *new FDesk;
    static const bool Person = FParse::Param(FCommandLine::Get(), TEXT("QuestDeepHint"));
    if (Person)
        ShowHint(Desk, Run, Keys);
    // The library may still be thinking about an opponent's move.
    if (Run.Waiting())
        return true;
    const bool Serves = Serve(Desk, Run, Keys, Person);
    return Serves && (!Keys.Commands.Remove(Ahead) || Run.Send(TEXT("PlayClock:next")));
}
#endif

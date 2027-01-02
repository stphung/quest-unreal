#include "Debug.h"
#include "HeroMotion.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"

#if QUEST_DEBUG_MENU
#include "Algo/AnyOf.h"
#include "AudioMixerBlueprintLibrary.h"
#include "AudioDevice.h"
#include "Containers/Ticker.h"
#include "Enamel.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/FileManager.h"
#include "GenericPlatform/InputDeviceRegistry.h"
#include "HavenMap.h"
#include "Meadow.h"
#include "QuestUserSettings.h"
#include "QuestXeSS.h"
#include "QuestXeFG.h"
#include "RHICommandList.h"
#include "RenderTargetPool.h"
#include "RenderUtils.h"
#include "Misc/StringOutputDevice.h"
#include "Reel.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UnrealClient.h"
#include "Widgets/SWindow.h"

extern ENGINE_API float GAverageFPS;
extern ENGINE_API float GAverageMS;

using namespace Trials;
using QuestControls::FScreen;
using QuestControls::FTarget;

namespace
{
// The rows, right of the sections.
constexpr double Left = 1026., Width = 550., Roof = 92., Floor = 694., Step = 34., Title = 40.;

FTarget Zone(double X, double Y, double W, double H, const FString &Press)
{
    FTarget T;
    T.Area = FBox2D(P(X, Y), P(X + W, Y + H));
    T.Press = Press;
    return T;
}

void Chevron(Board &B, P Q, double Way, C Ink)
{
    B.Stroke(Q + P(-4 * Way, -7), Q + P(4 * Way, 0), Ink, 2.8);
    B.Stroke(Q + P(-4 * Way, 7), Q + P(4 * Way, 0), Ink, 2.8);
}
} // namespace

View FQuestDebug::In(const View &Frame)
{
    const View *Tools = nullptr;
    return Frame && Frame->TryGetObjectField(TEXT("debug"), Tools) ? *Tools : nullptr;
}

bool FQuestDebug::IsOpen(const View &Frame)
{
    const auto Tools = In(Frame);
    return Tools && Tools->GetBoolField(TEXT("open"));
}

void FQuestDebug::DrawPage(Board &B, const FJsonObject &Tools)
{
    auto *Screen = FScreen::Painting();
    const FString Filter = Tools.GetStringField(TEXT("filter")), Entry = Tools.GetStringField(TEXT("entry"));
    const FString Undo = Tools.GetStringField(TEXT("undo")), Cheats = Tools.GetStringField(TEXT("cheats"));
    const int Section = Tools.GetIntegerField(TEXT("tab")), Cursor = Tools.GetIntegerField(TEXT("cursor"));
    B.Box(832, 0, 768, 900, Night);
    QuestEnamel::Page(B, 832, 81, 806);
    if (Screen)
    {
        Screen->Type();
        Screen->Turn(TEXT("Debug:Page:-1"), TEXT("Debug:Page:1"));
        Screen->Repeat(true, true);
        Screen->Scroll();
    }

    B.Text(TEXT("Playtest"), 862, 41, 31, Ivory, false, true, 155);
    const bool Searching = !Filter.IsEmpty();
    B.Fade(Left, 23, 316, 37, A(Coal, .8), A(Coal, .55));
    B.Fade(Left, 58, 316, 2, Searching ? Sun : Brass, Searching ? Sun : Brass);
    B.Text(Searching ? Filter + TEXT("|") : TEXT("Type to search everything"), Left + 14, 42, 18,
           Searching ? Ivory : Mute, false, Searching, 290);
    const FString Speed = Tools.GetStringField(TEXT("speed"));
    FString State = Speed == TEXT("Paused") ? Speed : Speed + TEXT(" speed");
    if (!Cheats.IsEmpty())
        State += TEXT(", ") + Cheats.ToLower();
    B.Text(State, 1468, 42, 16, Sea, true, true, 224);

    const auto &Sections = Tools.GetArrayField(TEXT("tabs"));
    for (int I = 0; I < Sections.Num(); ++I)
    {
        const double Y = Roof + I * 59.;
        const bool Here = I == Section && !Searching;
        QuestEnamel::Ribbon(B, 850, Y, 162, 51, Here ? Sun : Mute, Here);
        B.Text(Sections[I]->AsString(), 868, Y + 26, 18, Here ? Ivory : Mute, false, true, 136);
        B.Touch(Zone(850, Y, 162, 51, FString::Printf(TEXT("Debug:Tab:%d"), I)));
    }

    // Keep the selected row, and one more on either side of it, in sight.
    const auto &Rows = Tools.GetArrayField(TEXT("rows"));
    double Height = 0., Low = 0.;
    int Index = 0;
    for (const auto &Value : Rows)
    {
        const bool Head = Value->AsObject()->GetStringField(TEXT("kind")) == TEXT("head");
        if (!Head && Index++ == Cursor)
            Low = Height;
        Height += Head ? Title : Step;
    }
    constexpr double Room = Floor - Roof;
    Top = FMath::Clamp(Top, Low + Step * 2. - Room, FMath::Max(0., Low - Step - Title));
    Top = FMath::Clamp(Top, 0., FMath::Max(0., Height - Room));

    double Y = Roof - Top;
    Index = 0;
    for (const auto &Value : Rows)
    {
        const auto &Row = *Value->AsObject();
        const FString Kind = Row.GetStringField(TEXT("kind")), Name = Row.GetStringField(TEXT("label"));
        const bool Head = Kind == TEXT("head");
        const double At = Y, H = Head ? Title : Step;
        const int I = Head ? INDEX_NONE : Index++;
        Y += H;
        // Whole rows only, because nothing here clips.
        if (At < Roof - 1. || At + H > Floor + 1.)
            continue;
        if (Head)
        {
            B.Text(Name.ToUpper(), Left + 4, At + 24, 15, Sun, false, true, Width - 10, 70);
            continue;
        }
        const double Mid = At + Step * .5 - 1.;
        const bool Here = I == Cursor, Adjusts = Row.GetBoolField(TEXT("adjusts"));
        const bool Runs = Kind == TEXT("do") || Kind == TEXT("go") || Kind == TEXT("pick");
        FString Shown = Row.GetStringField(TEXT("value"));
        if (Here)
            QuestEnamel::Ribbon(B, Left, At, Width, Step - 3, Sun, true);
        const auto Touch = B.Touch(Zone(Left, At, Width, Step - 3, FString::Printf(TEXT("Debug:Row:%d"), I)));
        const C Ink = Here || Touch.Over ? Ivory : Mute;
        B.Text(Name, Left + 18, Mid, 18, Ink, false, true, Adjusts || !Shown.IsEmpty() ? 290 : 480);
        if (Runs)
            B.Gem({Left + 7, Mid}, 4, 5, Kind == TEXT("go") ? Sun : Sea);
        if (Adjusts)
        {
            const double Center = Left + 425;
            const bool Typing = Here && !Entry.IsEmpty();
            B.Text(Typing ? Entry + TEXT("|") : Shown, Center, Mid, 18, Typing ? Sun : Ink, true, true, 176);
            for (int Side : {-1, 1})
            {
                if (!Row.GetBoolField(Side < 0 ? TEXT("less") : TEXT("more")))
                    continue;
                const double X = Center + Side * 106;
                const auto Arrow = B.Touch(Zone(X - 18, At, 36, Step - 3, FString::Printf(TEXT("Debug:Nudge:%d:%d"), I, Side)));
                Chevron(B, {X, Mid}, Side, Arrow.Over ? Ivory : Here ? Sun : Mute);
            }
        }
        else if (Kind == TEXT("switch"))
            B.Text(Shown, Left + 425, Mid, 18, Shown == TEXT("Off") ? A(Mute, .7) : Green, true, true, 176);
        else if (!Shown.IsEmpty())
            B.Text(Shown, Left + 425, Mid, 17, A(Ink, .8), true, false, 230);
    }
    if (Rows.IsEmpty())
        B.Text(TEXT("Nothing matches. Press Esc to clear the search."), Left + 16, Roof + 30, 18, Mute, false, false, Width);
    if (Height > Room)
    {
        B.Fade(1584, Roof, 4, Room, A(Coal, .7), A(Coal, .7));
        B.Fade(1584, Roof + Room * Top / Height, 4, Room * Room / Height, Brass, Brass);
    }

    B.Rule(858, 706, 718);
    double Done = 0.;
    if (Tools.TryGetNumberField(TEXT("skipped"), Done))
    {
        B.Text(FString::Printf(TEXT("Playing ahead, %d%% done"), int(Done * 100.)), 862, 732, 18, Ivory, false, true, 400);
        QuestEnamel::Meter(B, 862, 750, 712, 8, Done, Sun);
    }
    else
        B.Wrap(Tools.GetStringField(TEXT("hint")), 862, 728, 18, Mute, 712, 23);
    B.Wrap(Tools.GetStringField(TEXT("note")), 862, 779, 17, Green, Undo.IsEmpty() ? 712 : 450, 21);
    if (!Undo.IsEmpty())
    {
        B.Text(TEXT("Undo: ") + Undo, 1450, 787, 17, Sun, true, true, 240);
        B.Touch(Zone(1325, 770, 252, 33, TEXT("Debug:Do:undo")));
    }
    QuestEnamel::Prompts(B, TEXT("[↑ ↓]  Select      [←  →]  Change      [Enter]  Do it      [Tab]  Section      [Esc]  Close"), 862,
                         850, 18, Ivory, false, 716);
    B.Flush();
}

void FQuestDebug::DrawStatus(Board &B, const FJsonObject &Tools, bool Paged, bool OnSheet)
{
    FString State = TEXT("Playtest");
    const FString Speed = Tools.GetStringField(TEXT("speed")), Cheats = Tools.GetStringField(TEXT("cheats"));
    if (Speed != TEXT("Normal"))
        State += TEXT("   ") + Speed;
    if (!Cheats.IsEmpty())
        State += TEXT("   ") + Cheats;
    double Done = 0.;
    const bool Skips = Tools.TryGetNumberField(TEXT("skipped"), Done);
    if (Skips)
        State = FString::Printf(TEXT("Playing ahead, %d%% done"), int(Done * 100.));
    const double W = B.TextWidth(State, 16, true) + 58.;
    // Stay left of the hero sheet tabs, even during a long fast-forward.
    const double Start = (OnSheet ? 670. : 812.) - W;
    B.Fade(Start, 6, W, 27, A(Coal, .78), A(Coal, .62));
    QuestEnamel::Keycap(B, Start + 5, 20, 24, false, false, .7);
    B.Text(TEXT("`"), Start + 17, 24, 18, Sun, true, true, 20);
    B.Text(State, Start + 38, 20, 16, Skips || Speed != TEXT("Normal") ? Sun : Mute, false, true, W - 40);
    if (Skips)
        QuestEnamel::Meter(B, Start, 33, W, 4, Done, Sun);
    B.Touch(Zone(Start, 4, W, 31, TEXT("Debug:Toggle")));

    const FString Note = Tools.GetStringField(TEXT("note"));
    const double Now = FPlatformTime::Seconds();
    if (Note != LastNote)
        NoteAt = Now;
    LastNote = Note;
    const double Fades = FMath::Clamp((NoteAt + 8. - Now) * 2., 0., 1.);
    if (!Note.IsEmpty() && Fades > 0. && !Skips)
    {
        // Leave the quest and its notes readable while testing a jump.
        const double X = OnSheet ? 345. : 800.;
        const double Y = Paged ? 58. : 228., Room = Paged ? 1000. : 620.;
        TArray<FString> Lines, Words;
        Note.ParseIntoArrayWS(Words);
        double Long = 0.;
        for (const FString &Word : Words)
        {
            const FString Longer = Lines.Num() ? Lines.Last() + TEXT(" ") + Word : Word;
            if (Lines.IsEmpty() || B.TextWidth(Longer, 18, true) > Room)
                Lines.Add(Word);
            else
                Lines.Last() = Longer;
            Long = FMath::Max(Long, B.TextWidth(Lines.Last(), 18, true));
        }
        B.Fade(X - 22 - Long * .5, Y - 17, Long + 44, 10 + 24 * Lines.Num(), A(Coal, .86 * Fades), A(Coal, .74 * Fades));
        for (int I = 0; I < Lines.Num(); ++I)
            B.Text(Lines[I], X, Y + I * 24, 18, A(Green, Fades), true, true, Room + 40);
    }
    B.Flush();
}

// Tools/playtest.py writes numbered lists of orders into a folder. The answer
// to each list says that all of it was done.
void FQuestDebug::Follow(UQuestViewport &Keys, const AMeadowHUD &HUD)
{
    static const bool Driven = FParse::Value(FCommandLine::Get(), TEXT("QuestDrive="), Folder);
    if (!Driven || !In(HUD.Run.Frame) || FPlatformTime::Seconds() < Until)
        return;
    FString Fault;
    if (!Busy)
    {
        if (!FFileHelper::LoadFileToStringArray(Orders, *(Folder / FString::Printf(TEXT("%d.in"), Batch))))
            return;
        Orders.RemoveAll([](const FString &Order) { return Order.TrimStartAndEnd().IsEmpty(); });
        Busy = true;
    }
    // Escape starts a fade. The next order needs the camera back on the road.
    if (WaitingForScene && HUD.Film)
        return;
    WaitingForScene = false;
    // A picture is on its way to disk.
    if (!Waiting.IsEmpty() && IFileManager::Get().FileSize(*Waiting) <= 0)
        return;
    Waiting.Reset();
    // One order to a frame, so that each acts on what the last one showed.
    if (Orders.Num())
    {
        auto Gamepad = [](const FString &Order) { return Order.StartsWith(TEXT("pad ")) || Order.StartsWith(TEXT("input ")); };
        const bool Pad = Gamepad(Orders[0]);
        Fault = Obey(Orders[0], Keys, HUD);
        if (!Fault.IsEmpty())
            Fault = Orders[0] + TEXT(": ") + Fault;
        Orders.RemoveAt(0);
        // The local player consumes pad input next tick, just before this
        // driver runs. Let the HUD apply it before inspecting or disconnecting.
        // Consecutive pad samples still reach consecutive input ticks.
        if (Pad && Fault.IsEmpty() && (Orders.IsEmpty() || !Gamepad(Orders[0])))
            Orders.Insert(TEXT("wait 0"), 0);
    }
    if (!Fault.IsEmpty())
        Orders.Reset();
    if (Orders.IsEmpty() && Waiting.IsEmpty() && !WaitingForScene && FPlatformTime::Seconds() >= Until)
    {
        Busy = false;
        const FString Answer = Folder / FString::Printf(TEXT("%d.out"), Batch++);
        FFileHelper::SaveStringToFile(Fault, *(Answer + TEXT(".part")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
        IFileManager::Get().Move(*Answer, *(Answer + TEXT(".part")));
    }
}

FString FQuestDebug::Obey(const FString &Order, UQuestViewport &Keys, const AMeadowHUD &HUD)
{
    FString Verb, Rest;
    if (!Order.Split(TEXT(" "), &Verb, &Rest))
        Verb = Order;
    TArray<FString> Words;
    Rest.ParseIntoArrayWS(Words);
    auto Number = [&Words](int I) { return Words.IsValidIndex(I) ? FCString::Atod(*Words[I]) : 0.; };
    auto Place = [&]() { return FVector2D(Number(0), Number(1)); };
    if (Verb == TEXT("send"))
        Keys.Commands.Add(Rest);
    else if (Verb == TEXT("wait-scene"))
        WaitingForScene = true;
    else if (Verb == TEXT("wait"))
        Until = FPlatformTime::Seconds() + Number(0);
    else if (Verb == TEXT("key") || Verb == TEXT("pad"))
    {
        const FKey Key(*Rest);
        if (!Key.IsValid())
            return TEXT("Unreal has no such key");
        if (Verb == TEXT("pad"))
            Keys.TryPad(Key);
        else
            Keys.TryKey(Key, Rest.Len() == 1 ? FChar::ToLower(Rest[0]) : 0);
    }
    else if (Verb == TEXT("disconnect"))
        Keys.DeviceChanged(EInputDeviceConnectionState::Disconnected, PLATFORMUSERID_NONE,
                           FInputDeviceId::CreateFromInternalId(int(Number(0))));
    else if (Verb == TEXT("minimize"))
    {
        const auto Window = Keys.GetWindow();
        if (!Window || !FApp::HasFocus() || Window->IsWindowMinimized())
            return TEXT("expected a foreground game window");
        // A minimized game need not draw another HUD frame to receive a command.
        Window->Minimize();
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Weak = Window.ToWeakPtr()](float) {
            if (const auto Game = Weak.Pin())
            {
                UE_LOG(LogTemp, Display, TEXT("Quest window minimized %d focus %d"),
                       int(Game->IsWindowMinimized()), int(FApp::HasFocus()));
                Game->Restore();
            }
            return false;
        }), 1.5f);
    }
    else if (Verb == TEXT("refocus"))
    {
        Keys.LostFocus(Keys.Viewport);
        Keys.ReceivedFocus(Keys.Viewport);
    }
    else if (Verb == TEXT("input") && Words.Num() >= 4 && Words.Num() % 2 == 0)
    {
        // Give the viewport the same generic hardware ID and specific
        // interface name that Apple's controller driver reports.
        FInputDeviceDescriptor Source;
        Source.HardwareDeviceHandle = FInputDeviceId::CreateFromInternalId(int(Number(0)));
        Source.InputDeviceName = FName(*Words[1]);
        Source.HardwareDeviceIdentifier = TEXT("Gamepad");
        const auto Device = Source.HardwareDeviceHandle;
        static const TMap<FString, EInputEvent> Events = {
            {TEXT("press"), IE_Pressed}, {TEXT("repeat"), IE_Repeat}, {TEXT("release"), IE_Released}};
        // Multiple key/value pairs in one order reach the same input tick.
        for (int I = 2; I < Words.Num(); I += 2)
        {
            const FKey Key(*Words[I]);
            if (!Key.IsGamepadKey())
                return TEXT("Expected a controller key");
            const auto *Event = Events.Find(Words[I + 1]);
            if (!Event && !Words[I + 1].IsNumeric())
                return TEXT("Expected press, release, repeat or an axis value");
            FInputDeviceRegistry::SetSimulatedDescriptor(Device, Source);
            if (!Event)
                Keys.InputAxis(FInputKeyEventArgs(Keys.Viewport, Device, Key, float(Number(I + 1)), 0.f, 1, FPlatformTime::Cycles64()));
            else
                Keys.InputKey(FInputKeyEventArgs(Keys.Viewport, Device, Key, *Event, FPlatformTime::Cycles64()));
            FInputDeviceRegistry::ClearSimulatedDescriptor(Device);
        }
    }
    else if (Verb == TEXT("buttons"))
    {
        TArray<FString> Lines;
        Lines.Add(!Keys.Screen.Controller() ? TEXT("style Keyboard")
                  : Keys.Screen.PlayStation() ? TEXT("style PlayStation") : TEXT("style Xbox"));
        if (HUD.GameMenu.ShowsSettings())
        {
            Lines.Add(FString::Printf(TEXT("settingsRow %d"), HUD.GameMenu.SettingsRow()));
            Lines.Add(FString::Printf(TEXT("masterVolume %d"), QuestPreferences::Value(QuestPreferences::Option::Master)));
        }
        for (const auto &[Button, Press] : Keys.Screen.Presses())
            Lines.Add(Button.ToString() + TEXT(" ") + Press.Replace(TEXT("\n"), TEXT(" + ")));
        int Index = 0;
        for (const auto &Action : Keys.Screen.Actions())
        {
            const FString Press = Action.Press.Replace(TEXT("\n"), TEXT(" + "));
            if (Index == Keys.Screen.Selection())
                Lines.Add(TEXT("focus ") + Press);
            Lines.Add(FString::Printf(TEXT("action%d %s"), Index++, *Press));
        }
        FFileHelper::SaveStringArrayToFile(Lines, *Rest, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    }
    else if (Verb == TEXT("type"))
        for (const TCHAR Letter : Rest)
            Keys.InputChar(Keys.Viewport, 0, Letter);
    else if (Verb == TEXT("point"))
        Keys.TryPoint(Place());
    else if (Verb == TEXT("click"))
        Keys.TryClick(Place());
    else if (Verb == TEXT("press"))
    {
        const auto *Target = Keys.Screen.Targets().FindByPredicate([&](const FTarget &T) { return T.Press == Rest; });
        if (!Target)
            return TEXT("Nothing on the screen does this");
        Keys.TryClick(Target->Area.GetCenter());
    }
    else if (Verb == TEXT("shot"))
    {
        IFileManager::Get().Delete(*Rest, false, false, true);
        FScreenshotRequest::RequestScreenshot(Rest, Keys.HasSliders(), false, false, FIntRect(), true);
        Waiting = Rest;
    }
    else if (Verb == TEXT("film") && Words.Num())
    {
        // A cinematic scene by name, or one moment of it held still.
        auto &Scene = Cinema::Direction();
        Scene.Name = Words[0];
        Scene.Hold = Words.Num() > 1 ? Number(1) : -1.;
    }
    else if (Verb == TEXT("visit"))
    {
        // One building of the open Haven map from close by.
        const Hearth::Doorstep Usual;
        auto &Now = Hearth::Caller();
        Now.Room = Words.Num() > 0 ? int(Number(0)) : -1;
        Now.Tier = Words.Num() > 1 ? int(Number(1)) : -1;
        Now.Heading = Words.Num() > 2 ? Number(2) : Usual.Heading;
        Now.Pitch = Words.Num() > 3 ? Number(3) : Usual.Pitch;
        Now.Reach = Words.Num() > 4 ? Number(4) : Usual.Reach;
    }
    else if (Verb == TEXT("mix"))
    {
        // Record the master submix of this disposable game only. Output stays
        // in Saved/BouncedWavFiles, including in the non-realtime renderer.
        if (!HUD.GetWorld()->GetAudioDevice())
            return TEXT("Start the playtest with --audio or --window");
        if (Rest == TEXT("start") && !RecordingMix)
        {
            UAudioMixerBlueprintLibrary::StartRecordingOutput(&HUD, 30.f);
            RecordingMix = true;
        }
        else if (RecordingMix && Words.Num() == 2 && Words[0] == TEXT("stop"))
        {
            const FString &Name = Words[1];
            if (Name.IsEmpty() || Name.Len() > 64 ||
                Algo::AnyOf(Name, [](TCHAR C) { return !FChar::IsAlnum(C) && C != '-' && C != '_'; }))
                return TEXT("Use a simple recording name");
            const FString File = FPaths::ProjectSavedDir() / TEXT("BouncedWavFiles") / (Name + TEXT(".wav"));
            if (IFileManager::Get().FileExists(*File))
                return TEXT("A recording with this name exists");
            UAudioMixerBlueprintLibrary::StopRecordingOutput(&HUD, EAudioRecordingExportType::WavFile, Name, FString());
            RecordingMix = false;
        }
        else
            return TEXT("Use mix start followed by mix stop NAME");
    }
    else if (Verb == TEXT("record") && Words.Num() > 1)
    {
        // Every picture of the next scene, at an even pace, into a folder.
        auto &Scene = Cinema::Direction();
        Scene.Rate = Number(0);
        Scene.Folder = Rest.RightChop(Words[0].Len()).TrimStart();
    }
    else if (Verb == TEXT("frame"))
    {
        FString Text;
        FJsonSerializer::Serialize(HUD.Run.Frame.ToSharedRef(), TJsonWriterFactory<>::Create(&Text));
        FFileHelper::SaveStringToFile(Text, *Rest, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    }
    else if (Verb == TEXT("scene"))
    {
        // The previous picture can differ from the live Quest frame during a transition.
        const auto Here = HUD.OnLocation ? HUD.LastScene : HUD.FromScene;
        const auto Retained = [](const USkeletalMeshComponent *Rig) {
            return Rig->GetSkinnedAsset() || Rig->GetAnimInstance() || Rig->GetNumOverrideMaterials();
        };
        TArray<FString> Lines = {
            FString::Printf(TEXT("%d %d %d"), Here.X, Here.Y, Here.Z),
            GetNameSafe(HUD.HeroRig->GetSkinnedAsset()),
            HUD.BeastRig->IsVisible() || HUD.FallenRig->IsVisible() ? TEXT("enemy") :
            Retained(HUD.BeastRig) || Retained(HUD.FallenRig) ? TEXT("retained") : TEXT("clear"),
            HUD.OnLocation ? HUD.Destination : HUD.Departed};
        if (HUD.HeroRig->GetSkinnedAsset())
        {
            // The roster turns the whole hero towards the camera. Measure
            // forward in the hips' frame, independent of that turn and the gaze.
            const auto *Motion = CastChecked<UHeroMotion>(HUD.Mannequin->GetAnimInstance());
            const FVector Hips = Motion->Landmark(TEXT("pelvis"));
            const FVector Ahead = FVector::VectorPlaneProject(HUD.Legs->GetRightVector(), FVector::UpVector).GetSafeNormal();
            const auto Offset = [&](FName Joint) { return Ahead | (Motion->Landmark(Joint) - Hips); };
            if (FParse::Param(FCommandLine::Get(), TEXT("QuestSceneAudit")) && HUD.Appearance)
            {
                const auto &Kit = HUD.Appearance.GetValue();
                const bool Playing = HUD.Film && HUD.FilmBill;
                const FString Who = HUD.FilmReel ? HUD.FilmReel->BoundHero() : TEXT("-");
                Lines.Add(FString::Printf(TEXT("role %s %.4f %.4f %d %s %d %d"),
                                          Playing ? HUD.FilmBill->Moment : TEXT("-"),
                                          Playing ? HUD.FilmAt : 0., Playing ? HUD.Film->Length() : 0.,
                                          int(Playing && HUD.Film->Sequence()), *Who, int(HUD.Staged.IsSet()), int(HUD.FilmEncore)));
                Lines.Add(FString::Printf(TEXT("gear %s|%s|%s|%s|%s|%s|%s"), *Kit.Weapon.Model, *Kit.Armor.Model,
                                          *Kit.Helmet.Model, *Kit.Gloves.Model, *Kit.Boots.Model, *Kit.Amulet.Model, *Kit.Ring.Model));
                for (const TCHAR *Name : {TEXT("Pelvis"), TEXT("Chest"), TEXT("Head"), TEXT("Grip"),
                                          TEXT("GuardGrip"), TEXT("LeadFoot"), TEXT("RearFoot")})
                {
                    const FVector P = Motion->Landmark(Name);
                    Lines.Add(FString::Printf(TEXT("joint %s %.3f %.3f %.3f"), Name, P.X, P.Y, P.Z));
                }
            }
            Lines.Add(FString::Printf(TEXT("posture %.3f %.3f"), Offset(TEXT("Neck")), Offset(TEXT("Head"))));
        }
        FFileHelper::SaveStringArrayToFile(Lines, *Rest, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    }
    else if (Verb == TEXT("targets"))
    {
        TArray<FString> Lines;
        for (const FTarget &T : Keys.Screen.Targets())
            Lines.Add(FString::Printf(TEXT("%.0f %.0f %s"), T.Area.GetCenter().X, T.Area.GetCenter().Y, *T.Press));
        FFileHelper::SaveStringArrayToFile(Lines, *Rest, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    }
    else if (Verb == TEXT("survey") || Verb == TEXT("bindings") || Verb == TEXT("library"))
        Survey(HUD, Rest, Verb);
    else if (Verb == TEXT("tune") && Words.Num() > 1)
    {
        // One of Unreal's console variables, until the game ends.
        auto *Found = IConsoleManager::Get().FindConsoleVariable(*Words[0]);
        if (!Found)
            return TEXT("Unreal has no such console variable");
        Found->Set(*Words[1], ECVF_SetByConsole);
    }
    else if (Verb == TEXT("look"))
    {
        Look.Reset();
        Beside = Rest.StartsWith(TEXT("left")) ? FName(TEXT("GuardGrip"))
               : Rest.StartsWith(TEXT("right")) ? FName(TEXT("Grip")) : NAME_None;
        Materials = Words.Num() && Words[0].Equals(TEXT("materials")) ? FMath::Clamp(int(Number(1)), 0, 9) : -1;
        if (Rest != TEXT("away"))
            for (int I = Beside.IsNone() ? 0 : 1; I < Words.Num(); ++I)
                Look.Add(Number(I));
        // A hand is smaller than a head, so stand nearer unless told otherwise.
        if (!Beside.IsNone() && Look.IsEmpty())
            Look = {0., 90., 12., 24.};
        // Cut away whatever stands before a hand, such as the hero's own hip.
        const double Near = Look.IsValidIndex(5) ? Look[5] : 10.;
        GEngine->Exec(nullptr, *FString::Printf(TEXT("r.SetNearClipPlane %.1f"), Near));
    }
    else if (Verb == TEXT("pace"))
    {
        UE_LOG(LogTemp, Display, TEXT("Quest pace %s: %.1f fps"), *Rest, GAverageFPS);
    }
    else if (Verb == TEXT("timing"))
    {
        // Read one game frame without a screenshot. Input cycles are the
        // RHI's latest matched flip and can be absent or stale offscreen.
        using namespace QuestPreferences;
        auto &CVars = IConsoleManager::Get();
        const auto *Sharpness = CVars.FindConsoleVariable(TEXT("r.Tonemapper.Sharpen"));
        UE_LOG(LogTemp, Display,
               TEXT("Quest timing %s %" UINT64_FMT " %.7f %.2f %.3f %.3f %d %.3f %d %d %d %.6f"),
               *Rest, GFrameCounter, FPlatformTime::Seconds(), GAverageFPS, GAverageMS,
               FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()), LiveScale(), Sharpness ? Sharpness->GetFloat() : -1.f,
               int(FApp::HasFocus()), RenderTarget(), Value(Option::Counter),
               FPlatformTime::ToMilliseconds64(GInputLatencyTime.load()));
    }
#if PLATFORM_WINDOWS
    else if (Verb == TEXT("output"))
    {
        UQuestUserSettings::Get().LogOutput(Rest);
    }
    else if (Verb == TEXT("xefg"))
    {
        using namespace QuestPreferences;
        auto *Provider = FQuestXeFG::Find();
        const auto R = Provider ? Provider->Read() : FQuestXeFG::FCounts{};
        UE_LOG(LogTemp, Display,
               TEXT("Quest xefg %s %d %d %d %d %d %" UINT64_FMT " %" UINT64_FMT " %" UINT64_FMT
                    " %" UINT64_FMT " %" UINT64_FMT " %" UINT64_FMT " %" UINT64_FMT),
               *Rest, int(Provider != nullptr), int(Provider && Provider->Ready()), int(Provider && Provider->Active()),
               int(FApp::HasFocus()), Value(Option::Generation), R.Submitted, R.Presented, R.Generated, R.Failed,
               R.Missing, R.Duplicate, R.Disabled);
    }
    else if (Verb == TEXT("xess"))
    {
        using namespace QuestPreferences;
        auto *Provider = FQuestXeSS::Find();
        const auto Result = Provider ? Provider->Read() : FQuestXeSS::FExecution{};
        const auto Variable = [](const TCHAR *Name) {
            const auto *CVar = IConsoleManager::Get().FindConsoleVariable(Name);
            return CVar ? CVar->GetFloat() : -1.f;
        };
        const auto *Scale = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"));
        UE_LOG(LogTemp, Display,
               TEXT("Quest xess %s %d %d %d %d %.3f %.3f %.3f %.3f %.3f %d %d %d %d %d %" UINT64_FMT " %" UINT64_FMT " %" UINT64_FMT),
               *Rest, int(Provider != nullptr), int(Supported(Option::Smoothing, 7)), Value(Option::Smoothing),
               Value(Option::XeSSMode), Variable(TEXT("r.XeSS.Enabled")), Variable(TEXT("r.XeSS.Quality")),
               Variable(TEXT("r.XeSS.OptimalScreenPercentage")), Scale ? Scale->GetFloat() : -1.f,
               Variable(TEXT("r.Tonemapper.Sharpen")), Result.Mode, Result.Input.X, Result.Input.Y,
               Result.Output.X, Result.Output.Y, Result.Completed, Result.Failed, Result.Resets);
    }
#endif
    else if (Verb == TEXT("resources"))
    {
        // Capture the renderer's effective capabilities separately from
        // the requested settings and the instrumented GPU frame.
        using namespace QuestPreferences;
        FStringOutputDevice Out;
        Out.SetAutoEmitLineTerminator(true);
        Out.Logf(TEXT("dx12 %d"), int(RHIGetInterfaceType() == ERHIInterfaceType::D3D12));
        Out.Logf(TEXT("rays_allowed %d"), int(IsRayTracingAllowed()));
        Out.Logf(TEXT("rays_enabled %d"), int(IsRayTracingEnabled(GMaxRHIShaderPlatform)));
        Out.Logf(TEXT("hardware %d"), int(Offered(Option::Hardware)));
        Out.Logf(TEXT("lumen %d"), int(DoesPlatformSupportLumenGI(GMaxRHIShaderPlatform)));
        Out.Logf(TEXT("virtual_supported %d"), int(Supported(Option::Shadows, 2)));
        Out.Logf(TEXT("virtual_enabled %d"), int(UseVirtualShadowMaps(GMaxRHIShaderPlatform)));
        Out.Logf(TEXT("csm %d"), IConsoleManager::Get().FindConsoleVariable(TEXT("r.Shadow.MaxCSMResolution"))->GetInt());
        GRenderTargetPool.DumpMemoryUsage(Out);
        FFileHelper::SaveStringToFile(Out, *Rest, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    }
    else if (Verb == TEXT("display"))
    {
        // What the window does, what Unreal would restore and what the menu says.
        using namespace QuestPreferences;
        const auto *Kept = GEngine->GetGameUserSettings();
        auto Setting = [](const TCHAR *Name) { return IConsoleManager::Get().FindConsoleVariable(Name)->GetInt(); };
        FDynamicResolutionStateInfos Info;
        GEngine->GetDynamicResolutionCurrentStateInfos(Info);
        const TArray<FString> Lines = {
            FString::Printf(TEXT("dynamic %d %d %d %d"), int(Offered(Option::Target)), Value(Option::Target),
                            int(Info.Status == EDynamicResolutionStatus::Enabled), FMath::RoundToInt32(IConsoleManager::Get().FindConsoleVariable(TEXT("r.DynamicRes.MaxScreenPercentage"))->GetFloat())),
            FString::Printf(TEXT("screen %d %d"), LiveScale(), UQuestUserSettings::Get().RefreshRate()),
            FString::Printf(TEXT("smoothing %d"), Value(Option::Smoothing)),
#if PLATFORM_MAC || PLATFORM_WINDOWS
            FString::Printf(TEXT("generation %d %d %d"), int(Offered(Option::Generation)),
                            Value(Option::Generation), GeneratedFPS()),
#endif
            FString::Printf(TEXT("preset %d %d"), Value(Option::Quality), Value(Option::Reflections)),
            FString::Printf(TEXT("render %d %d %d %d"), Setting(TEXT("r.RayTracing.Enable")),
                            IConsoleManager::Get().FindConsoleVariable(TEXT("r.Shadow.Virtual.Enable"))->GetInt(),
                            IConsoleManager::Get().FindConsoleVariable(TEXT("r.ReflectionMethod"))->GetInt(),
                            int(Keys.Viewport->GetDisplayOutputFormat())),
            FString::Printf(TEXT("hdr %d %d %d"), int(Offered(Option::HDR)), Value(Option::HDR),
                            int(Keys.Viewport->GetSceneHDREnabled())),
            FString::Printf(TEXT("window %d %d %d"), int(Keys.Viewport->GetWindowMode()), Keys.Viewport->GetSizeXY().X,
                            Keys.Viewport->GetSizeXY().Y),
            FString::Printf(TEXT("current %d %d %d"), int(Kept->GetFullscreenMode()), Kept->GetScreenResolution().X,
                            Kept->GetScreenResolution().Y),
            FString::Printf(TEXT("confirmed %d %d %d"), int(Kept->GetLastConfirmedFullscreenMode()),
                            Kept->GetLastConfirmedScreenResolution().X, Kept->GetLastConfirmedScreenResolution().Y),
            FString::Printf(TEXT("menu %d %d %d"), Value(Option::Window), Value(Option::Size) / 10000, Value(Option::Size) % 10000),
            FString::Printf(TEXT("frames %d %d %d"), Setting(TEXT("t.MaxFPS")), FMath::RoundToInt(Kept->GetFrameRateLimit()),
                            Value(Option::Frames)),
            FString::Printf(TEXT("sync %d %d %d"), Setting(TEXT("r.VSync")), int(Kept->IsVSyncEnabled()), Value(Option::Sync)),
            FString::Printf(TEXT("trial %d"), FMath::CeilToInt32(TrialLeft()))};
        FFileHelper::SaveStringArrayToFile(Lines, *Rest, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    }
    else if (Verb == TEXT("quit"))
        FPlatformMisc::RequestExit(false);
    else
        return TEXT("There is no such order");
    return FString();
}

// Stand beside the hero to judge a face, hair or a buckle. The hero goes on
// walking and fighting, and the scene keeps its own light.
void AMeadowHUD::LookClose()
{
    static bool Asked = false;
    FString Given;
    if (!Asked && FParse::Value(FCommandLine::Get(), TEXT("QuestLook="), Given, false))
    {
        TArray<FString> Words;
        Given.ParseIntoArray(Words, TEXT(","));
        for (const FString &Word : Words)
            Tester.Look.Add(FCString::Atod(*Word));
    }
    Asked = true;
    if (MaterialSwatches && Tester.Materials != SamplePage)
    {
        MaterialSwatches->DestroyComponent();
        MaterialSwatches = nullptr;
    }
    if (Tester.Look.IsEmpty())
    {
        if (CloseCamera)
        {
            PlayerOwner->SetViewTarget(PlaceCamera);
            CloseCamera->Destroy();
            CloseCamera = nullptr;
            HiddenUI = false;
        }
        return;
    }
    const auto Pick = [&](int I, double Usual) { return Tester.Look.IsValidIndex(I) ? Tester.Look[I] : Usual; };
    if (!CloseCamera)
    {
        PlaceCamera = PlayerOwner->GetViewTarget();
        CloseCamera = GetWorld()->SpawnActor<ACameraActor>();
        CloseCamera->GetCameraComponent()->SetAspectRatio(16.f / 9);
        CloseCamera->GetCameraComponent()->bConstrainAspectRatio = true;
    }
    if (AActor *Now = PlayerOwner->GetViewTarget(); Now != CloseCamera)
        PlaceCamera = Now;
    auto *Lens = CloseCamera->GetCameraComponent();
    Lens->PostProcessSettings = RoadCamera->GetCameraComponent()->PostProcessSettings;
    Lens->PostProcessSettings.DepthOfFieldEnabled = false;
    // Equal-sized curved samples lit together on the road. A neutral
    // second page tests whether colour alone is doing the work.
    if (Tester.Materials >= 0)
    {
        using Meadow::Grain;
        using Meadow::Finish;
        using Meadow::Mesh;
        using Meadow::V;
        const V Center(-170, -100, 159);
        if (!MaterialSwatches)
        {
            SamplePage = Tester.Materials;
            MaterialSwatches = MakePart();
            const Finish Dyes[] = {
                {Grain::Steel, 0xa0b4c5}, {Grain::Mail, 0x94a0ac}, {Grain::Leather, 0x924d2d}, {Grain::Linen, 0xc45146},
                {Grain::Fur, 0xb38962}, {Grain::Skin, 0xe2a580}, {Grain::Wood, 0xb27440}, {Grain::Stone, 0x9b958b},
                {Grain::Gold, 0xf3ae45}, {Grain::WornSteel, 0x8199a8}, {Grain::Iron, 0x514d55}, {Grain::Bronze, 0xb67641},
                {Grain::Rawhide, 0xb8754a}, {Grain::Wool, 0x4071a7}, {Grain::Velvet, 0x9a183e}, {Grain::Bark, 0x794926},
                {Grain::Brick, 0xb2593a}, {Grain::Rock, 0x88837d}, {Grain::Ice, 0x8dd6eb}, {Grain::Crystal, 0x728ce0},
                {Grain::Bone, 0xfdd8a1}, {Grain::Horn, 0x7c4f30}, {Grain::Rune, 0x3ceee7}, {Grain::Soil, 0x96623d},
                {Grain::Grass, 0x658b36}, {Grain::Leaf, 0x66a040}, {Grain::Needles, 0x33633b}, {Grain::Snow, 0xdee7f4},
                {Grain::Water, 0x25668d}, {Grain::Scales, 0x368597}, {Grain::Chitin, 0x325162}, {Grain::Feather, 0x987750},
                {Grain::WashedLinen, 0xbf202a}, {Grain::MilledWool, 0x4071a7}, {Grain::CutVelvet, 0x663a73}, {Grain::Canvas, 0xcdb27c},
                {Grain::Satin, 0x377a89}, {Grain::Cord, 0xb79660}, {Grain::Braid, 0xdb9647},
                Finish(0x514452, .82, 0, 0).Woven(Grain::Canvas, .82f, .75f)
            };
            static_assert(UE_ARRAY_COUNT(Dyes) == 5 * 8);
            Mesh Study(false);
            Study.Block({6,0,0}, {1,52,31}, Finish(0x171922));
            for (int I = 0; I < 8; ++I)
            {
                Finish Coating = Dyes[SamplePage / 2 * 8 + I];
                if (SamplePage % 2)
                    Coating.Color = FLinearColor(.31, .31, .31);
                const int32 First = Study.FirstVertex();
                Study.Patch(49, 49, [&](int X, int Y) -> Mesh::PatchSample {
                    const double U = (X-24)/24., W = (24-Y)/24.;
                    const V P(3.7*U*U + 1.6*W*W, (I%4-1.5)*21 + 10*U, (I<4 ? 11 : -11) + 10*W);
                    return {P, V(-1., .74*U, .32*W).GetSafeNormal(), Coating};
                });
                if (SamplePage >= 8 && I == 7)
                    Study.AlongGrain(First, V(0, 1, 0));
            }
            Study.Apply(MaterialSwatches, Surface);
            MaterialSwatches->SetWorldLocation(Center);
        }
        Lens->SetFieldOfView(31.f);
        CloseCamera->SetActorLocationAndRotation(Center - V(155,0,0), FRotator::ZeroRotator);
        PlayerOwner->SetViewTarget(CloseCamera);
        HiddenUI = true;
        return;
    }
    Lens->SetFieldOfView(Pick(3, 20.));
    const bool Hand = !Tester.Beside.IsNone();
    const FVector Aim = HeroRig->GetBoneLocationByName(Hand ? Tester.Beside : FName(TEXT("Head")), EBoneSpaces::WorldSpace) +
                        FVector(0, 0, Pick(4, Hand ? 0. : 13.));
    const FVector Ahead = FVector::VectorPlaneProject(Headgear->GetRightVector(), FVector::UpVector).GetSafeNormal();
    const FVector Eye = Aim + Ahead.RotateAngleAxis(Pick(0, 0.), FVector::UpVector) * Pick(1, 170.) + FVector(0, 0, Pick(2, 6.));
    CloseCamera->SetActorLocationAndRotation(Eye, (Aim - Eye).Rotation());
    PlayerOwner->SetViewTarget(CloseCamera);
    HiddenUI = true;
}

void AMeadowHUD::NoteJoints()
{
    const auto &Order = Cinema::Direction();
    if (!Staged || Order.Rate <= 0 || Order.Folder.IsEmpty() || !Film || FilmAt <= 0.)
        return;
    static const TCHAR *Joints[] = {TEXT("Pelvis"), TEXT("Chest"), TEXT("Neck"), TEXT("Head"), TEXT("LeadThigh"), TEXT("LeadCalf"),
                                    TEXT("LeadFoot"), TEXT("RearThigh"), TEXT("RearCalf"), TEXT("RearFoot"), TEXT("SwordArm"),
                                    TEXT("Forearm"), TEXT("Grip"), TEXT("GuardArm"), TEXT("GuardForearm"), TEXT("GuardGrip")};
    const TPair<const TCHAR *, const USceneComponent *> Parts[] = {{TEXT("Hips"), Legs}, {TEXT("Ribs"), Body}, {TEXT("Look"), Headgear},
                                                                  {TEXT("LeadSole"), LeadBoot}, {TEXT("RearSole"), RearBoot}};
    const FString Path = Order.Folder / TEXT("joints.tsv");
    FString Row;
    if (!IFileManager::Get().FileExists(*Path))
    {
        Row = TEXT("time\tcut\twalk\tsteps\theading\tFeet.x\tFeet.y\tFeet.z");
        for (const TCHAR *Name : Joints)
            Row += FString::Printf(TEXT("\t%s.x\t%s.y\t%s.z"), Name, Name, Name);
        for (const auto &Part : Parts)
            Row += FString::Printf(TEXT("\t%s.qx\t%s.qy\t%s.qz\t%s.qw"), Part.Key, Part.Key, Part.Key, Part.Key);
        Row += TEXT("\tRearBend\tLeadBend\tHeel\tBall\tToe\tSole");
        if (Staged->Ground)
            Row += TEXT("\tAspen\tHelm\tCrown\tCap\tCoif\tLeadDown\tLeadBottom\tLeadIndex\tLeadX\tLeadY\tRearDown\tRearBottom\tRearIndex\tRearX\tRearY");
        Row += TEXT("\n");
    }
    const auto &S = *Staged;
    Row += FString::Printf(TEXT("%.4f\t%d\t%.4f\t%.5f\t%.3f\t%.3f\t%.3f\t%.3f"), FilmAt, FilmCut, S.Walk, S.Steps, S.Heading, S.Feet.X,
                           S.Feet.Y, S.Feet.Z);
    for (const TCHAR *Name : Joints)
    {
        const FVector P = HeroRig->GetBoneLocationByName(Name, EBoneSpaces::WorldSpace);
        Row += FString::Printf(TEXT("\t%.3f\t%.3f\t%.3f"), P.X, P.Y, P.Z);
    }
    for (const auto &Part : Parts)
    {
        const FQuat Q = Part.Value->GetComponentQuat();
        Row += FString::Printf(TEXT("\t%.6f\t%.6f\t%.6f\t%.6f"), Q.X, Q.Y, Q.Z, Q.W);
    }
    Row += FString::Printf(TEXT("\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f"), Paces.Feet[0].Bend, Paces.Feet[1].Bend, WalkBuild.Heel, WalkBuild.Ball,
                           WalkBuild.Toe, WalkBuild.Ankle);
    if (S.Ground)
    {
        // In the Walk study a boot can span two treads. Use the ground under
        // each fitted vertex, including the bent toe, instead of the hip line.
        Row += FString::Printf(TEXT("\t%d\t%d\t%d\t%d\t%d"), int(Appearance->Body == Meadow::Figure::Aspen),
                               int(Appearance->Helmet.Is(TEXT("Helm"))), int(Appearance->Helmet.Is(TEXT("Crown"))),
                               int(Appearance->Helmet.Is(TEXT("Cap"))), int(Appearance->Helmet.Is(TEXT("Coif"))));
        for (bool Lead : {true, false})
        {
            auto *Boot = Lead ? LeadBoot.Get() : RearBoot.Get();
            const auto *Section = Boot->GetProcMeshSection(0);
            if (!Section || Section->ProcVertexBuffer.IsEmpty())
                return;
            const auto &Vertices = Section->ProcVertexBuffer;
            const auto &World = Boot->GetComponentTransform();
            double Bottom = TNumericLimits<double>::Max();
            int Index = INDEX_NONE;
            FVector Contact = FVector::ZeroVector;
            for (int I = 0; I < Vertices.Num(); ++I)
            {
                const FVector Point = World.TransformPosition(Vertices[I].Position) - Cinema::District;
                const double Gap = Point.Z - S.Ground(Point);
                // Coplanar vertices can trade places on a rounding error
                // when a wardrobe refresh rebuilds the same boot.
                if (Gap < Bottom - UE_SMALL_NUMBER)
                {
                    Bottom = Gap;
                    Contact = Point;
                    Index = I;
                }
            }
            Row += FString::Printf(TEXT("\t%d\t%.3f\t%d\t%.3f\t%.3f"), int(Paces.Feet[Lead].Down), Bottom, Index, Contact.X, Contact.Y);
        }
    }
    FFileHelper::SaveStringToFile(Row + TEXT("\n"), *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
}

void AMeadowHUD::DrawDebug()
{
    const auto Tools = Ready && Canvas ? FQuestDebug::In(Run.Frame) : nullptr;
    if (!Tools || ((HiddenUI || FilmCovers()) && !FQuestDebug::IsOpen(Run.Frame)))
        return;
    Memory Still;
    Board B(Canvas, Typeface, Tools, Still, Clock, .1, TEXT("menu"));
    if (FQuestDebug::IsOpen(Run.Frame))
    {
        if (auto *Screen = FScreen::Painting())
        {
            Screen->Mute(false);
            Screen->Cover();
        }
        Tester.DrawPage(B, *Tools);
    }
    else
        Tester.DrawStatus(B, *Tools, Run.Object(TEXT("panel")).IsValid(), Sheet);
}

// While the page is open every key belongs to it, whatever lies underneath.
bool AMeadowHUD::TakeDebug(const FString &KeyName)
{
    const bool Own = KeyName.StartsWith(TEXT("Debug:"));
    if (!Ready || !FQuestDebug::In(Run.Frame))
        return Own;
    if (!Own && !FQuestDebug::IsOpen(Run.Frame))
        return false;
    int32 Before = 0, After = 0;
    Run.Frame->TryGetNumberField(TEXT("encounter"), Before);
    Ready = Run.Send(KeyName);
    if (!Ready)
        return true;
    // A jump cuts to the new place, instead of ending the old fight first.
    Run.Frame->TryGetNumberField(TEXT("encounter"), After);
    if (Before != After)
    {
        ForgetExchange();
        LastGameFrame.Reset();
        Sheet = HiddenUI = false;
    }
    if (Run.Flag(TEXT("resumed")))
        LastStep = LastRealtime = FPlatformTime::Seconds();
    if (Run.Object(TEXT("panel")))
        Sheet = HiddenUI = false;
    return true;
}
#endif

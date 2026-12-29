#include "Descent.h"
#include "Meadow.h"
#include "Preferences.h"

// The Deep's shortcuts. A company sends hundreds of squads down, so the work
// that repeats must not cost a dozen presses each time. Nothing here changes
// Quest: an errand presses Quest's own keys in turn, and reads the answer after
// each one.
namespace
{
using Trials::List;
using Trials::View;
using FOrder = FDeepErrands::FOrder;
enum ETab
{
    Layers,
    Active,
    Deploy,
    Roster,
    Recruit
};

FString Row(int Index)
{
    return FString::Printf(TEXT("QuestPick:crew:%d,0"), Index);
}
FString Tab(int Index)
{
    return FString::Printf(TEXT("QuestPick:tabs:0,%d"), Index);
}
View Opened(const View &Panel)
{
    const View *Deep = nullptr;
    return Panel && Panel->TryGetObjectField(TEXT("deep"), Deep) ? *Deep : View();
}
FString Dialog(const FJsonObject &Deep)
{
    const View *Modal = nullptr;
    return Deep.TryGetObjectField(TEXT("modal"), Modal) && Modal && *Modal ? (*Modal)->GetStringField(TEXT("kind")) : FString();
}
int Cursor(const FJsonObject &Deep)
{
    return Deep.GetIntegerField(TEXT("selected"));
}
const List &Orders(const FJsonObject &Deep)
{
    return Deep.GetObjectField(TEXT("world"))->GetArrayField(TEXT("orders"));
}
int Spare(const FJsonObject &Deep)
{
    return Deep.GetIntegerField(TEXT("capacity")) - Deep.GetIntegerField(TEXT("active"));
}
bool Fits(const View &Order, const FOrder &Wanted)
{
    return Order->GetStringField(TEXT("kind")) == Wanted.Kind && Order->GetIntegerField(TEXT("layer")) == Wanted.Layer && Order->GetStringField(TEXT("build")) == Wanted.Build;
}
TArray<int> Ids(const List &All)
{
    TArray<int> Out;
    for (const auto &Value : All)
        Out.Add(int(Value->AsNumber()));
    return Out;
}
// Quest takes any squad. An errand never sends one that will probably fail.
bool Sound(const View &Order, int Power)
{
    return Order->GetBoolField(TEXT("safe")) || Power >= Order->GetIntegerField(TEXT("need"));
}
View Find(const FJsonObject &Deep, const FOrder &Wanted)
{
    const auto &All = Orders(Deep);
    for (const auto &Value : All)
        if (Fits(Value->AsObject(), Wanted))
            return Value->AsObject();
    // A supply run is the same work on any layer. Take the one that pays best.
    View Best;
    if (Wanted.Kind == TEXT("SUP"))
        for (const auto &Value : All)
            if (const auto One = Value->AsObject(); One->GetStringField(TEXT("kind")) == Wanted.Kind && One->GetIntegerField(TEXT("cost")) <= Deep.GetIntegerField(TEXT("marks")) &&
                                                    (!Best || One->GetIntegerField(TEXT("hourly")) > Best->GetIntegerField(TEXT("hourly"))))
                Best = One;
    return Best;
}
// Everybody in the company, the strongest first.
TArray<View> Ranked(const FJsonObject &Deep)
{
    TArray<View> Out;
    for (const auto &Value : Deep.GetObjectField(TEXT("world"))->GetArrayField(TEXT("mercs")))
        Out.Add(Value->AsObject());
    Out.StableSort([](const View &L, const View &R) { return L->GetIntegerField(TEXT("power")) > R->GetIntegerField(TEXT("power")); });
    return Out;
}
bool IsReady(const View &Who, const TSet<int> &Taken)
{
    return Who->GetStringField(TEXT("status")) == TEXT("Ready") && !Taken.Contains(Who->GetIntegerField(TEXT("id")));
}
constexpr int Most = 5; // Quest's largest squad.
// The same people, as far as they are ready. Others only if nobody is, and only for safe work.
TArray<int> Willing(const FJsonObject &Deep, const View &Order, const TArray<int> &Crew, const TSet<int> &Taken)
{
    TArray<int> Out;
    int Power = 0;
    for (const auto &Who : Ranked(Deep))
        if (IsReady(Who, Taken) && Crew.Contains(Who->GetIntegerField(TEXT("id"))))
        {
            Out.Add(Who->GetIntegerField(TEXT("id")));
            Power += Who->GetIntegerField(TEXT("power"));
        }
    if (Out.Num() && Sound(Order, Power))
        return Out;
    Out.Reset();
    if (Order->GetBoolField(TEXT("safe")))
        for (const int Id : Ids(Order->GetArrayField(TEXT("crew"))))
            if (!Taken.Contains(Id))
                Out.Add(Id);
    return Out;
}
FDeepBooked Reserve(const TArray<FOrder> &All)
{
    FDeepBooked Out;
    for (const auto &One : All)
    {
        Out.People.Append(One.Crew);
        Out.Marks += One.Price;
        ++Out.Squads;
    }
    return Out;
}
// Everything that was promised while the reports are read.
FDeepBooked Promised(const FDeepErrands &E, const FJsonObject &Deep)
{
    FDeepBooked Out = Reserve(E.Again);
    if (E.Onward == FDeepErrands::EOnward::Rank)
        Out.Marks += Out.Rank = Deep.GetIntegerField(TEXT("guildCost"));
    return Out;
}
// What the squad of the open report did. Quest puts that squad first.
FOrder Reported(const FJsonObject &Deep)
{
    const auto &Missions = Deep.GetObjectField(TEXT("world"))->GetArrayField(TEXT("missions"));
    if (Missions.IsEmpty())
        return {};
    const auto Told = Missions[0]->AsObject();
    return {Told->GetStringField(TEXT("kind")), Told->GetStringField(TEXT("build")), Told->GetIntegerField(TEXT("layer")), Ids(Told->GetArrayField(TEXT("squad")))};
}
// Why nobody goes out again, when Trials::Again finds nothing.
const TCHAR *Refusal(const FJsonObject &Deep, const FDeepBooked &Booked)
{
    if (Spare(Deep) <= Booked.Squads)
        return TEXT("No squad is free for that");
    const FOrder Told = Reported(Deep);
    const View Order = Find(Deep, Told);
    if (!Order && Told.Kind == TEXT("BLD"))
        return TEXT("It stands. There is nothing more to build there");
    if (!Order && Told.Kind == TEXT("GAT"))
        return TEXT("The Gateway is open");
    if (!Order && Told.Kind == TEXT("BRK"))
        return TEXT("That seal is broken. There is nothing left to do there");
    if (!Order)
        return TEXT("There is no such order now");
    if (Order->GetIntegerField(TEXT("cost")) > Deep.GetIntegerField(TEXT("marks")) - Booked.Marks)
        return TEXT("Too few marks to send them again");
    return Order->GetBoolField(TEXT("safe")) ? TEXT("Nobody is ready to go") : TEXT("The same people are too weak for it, or not ready");
}
} // namespace

View Trials::Again(const FJsonObject &Deep, const FDeepBooked &Booked, FDeepErrands::FOrder *Out)
{
    if (Dialog(Deep) != TEXT("Report") || Spare(Deep) - Booked.Squads < 1)
        return {};
    FOrder Wanted = Reported(Deep);
    const View Order = Find(Deep, Wanted);
    if (!Order || Order->GetIntegerField(TEXT("cost")) > Deep.GetIntegerField(TEXT("marks")) - Booked.Marks)
        return {};
    Wanted.Price = Order->GetIntegerField(TEXT("cost"));
    Wanted.Crew = Willing(Deep, Order, Wanted.Crew, Booked.People);
    if (Wanted.Crew.IsEmpty())
        return {};
    // Everybody who comes along on safe work learns. Beginners who would only
    // sit at the fire go with the last free squad. No seal waits for them.
    if (Order->GetBoolField(TEXT("safe")) && Spare(Deep) - Booked.Squads == 1)
    {
        const auto All = Ranked(Deep);
        for (int I = Most; I < All.Num() && Wanted.Crew.Num() < Most; ++I)
            if (IsReady(All[I], Booked.People))
                Wanted.Crew.AddUnique(All[I]->GetIntegerField(TEXT("id")));
    }
    if (Out)
        *Out = Wanted;
    return Order;
}

Trials::FStep Trials::NextStep(const FJsonObject &Deep)
{
    const auto World = Deep.GetObjectField(TEXT("world")), Aim = World->GetObjectField(TEXT("goal"));
    double Next = -1, Paid = -1, Span = -1, Wait = 0;
    Aim->TryGetNumberField(TEXT("row"), Next);
    const bool Earns = Aim->TryGetNumberField(TEXT("earn"), Paid) && Paid >= 0;
    if (Aim->GetBoolField(TEXT("underWay")))
    {
        // The seal has its squad. Whatever else helps can be done meanwhile.
        if (Earns && Spare(Deep) > 0 && Deep.GetIntegerField(TEXT("ready")) > 0)
            return {EStep::Earn, Deploy, int(Paid)};
        if (Rises(Deep))
            return {EStep::Rank, Roster};
        if (const int Who = Promotable(Deep); Who != INDEX_NONE)
            return {EStep::Promote, Roster, Who};
        FStep Out{EStep::Watch, Active};
        double Back = -1;
        Aim->TryGetNumberField(TEXT("back"), Back);
        for (const auto &Value : World->GetArrayField(TEXT("missions")))
            if (const auto One = Value->AsObject(); One->GetIntegerField(TEXT("layer")) == Aim->GetIntegerField(TEXT("layer")) && One->GetStringField(TEXT("kind")) == Aim->GetStringField(TEXT("kind")) &&
                                                    (Out.Row == INDEX_NONE || One->GetIntegerField(TEXT("remaining")) == int(Back)))
                Out.Row = One->GetIntegerField(TEXT("row"));
        return Out;
    }
    const int Marks = Deep.GetIntegerField(TEXT("marks")), Price = Aim->GetIntegerField(TEXT("cost"));
    const bool Poor = Price > Marks, Weak = Aim->GetIntegerField(TEXT("power")) < Aim->GetIntegerField(TEXT("need"));
    // Somebody who is home soon can be worth more than the hour that it takes.
    const bool Better = Aim->HasTypedField<EJson::Object>(TEXT("better"));
    const bool Later = Better || (Weak && Aim->TryGetNumberField(TEXT("wait"), Wait));
    if (!Poor && !Weak && !Better)
        return {EStep::Goal, Deploy, int(Next)};
    // Too weak, even with everybody at home, and rich: a bridge helps for good.
    if (!Poor && !Later && Marks > 6 * Price && Aim->TryGetNumberField(TEXT("bridge"), Span) && Span >= 0)
        return {EStep::Build, Deploy, int(Span)};
    // An order that nobody can take leads nowhere. Any squad earns, and learns.
    if (Earns)
        return {Poor || Later ? EStep::Earn : EStep::Train, Deploy, int(Paid)};
    return {Later ? EStep::Wait : EStep::Goal, Deploy, int(Next)};
}

bool Trials::Reaches(const FJsonObject &Deep, const FDeepBooked &Booked)
{
    const auto Aim = Deep.GetObjectField(TEXT("world"))->GetObjectField(TEXT("goal"));
    double Row = -1;
    if (Aim->GetBoolField(TEXT("underWay")) || Aim->HasTypedField<EJson::Object>(TEXT("better")) || !Aim->TryGetNumberField(TEXT("row"), Row) || Aim->GetIntegerField(TEXT("cost")) > Deep.GetIntegerField(TEXT("marks")) - Booked.Marks || Spare(Deep) <= Booked.Squads)
        return false;
    if (Booked.People.IsEmpty())
        return Aim->GetIntegerField(TEXT("power")) >= Aim->GetIntegerField(TEXT("need"));
    int Power = 0;
    Finest(Deep, Booked, &Power);
    return Power >= Aim->GetIntegerField(TEXT("need"));
}

bool Trials::Spoils(const FJsonObject &Deep, const FDeepBooked &Booked, const FDeepErrands::FOrder &Next, int Duration)
{
    const auto Aim = Deep.GetObjectField(TEXT("world"))->GetObjectField(TEXT("goal"));
    const auto Needed = Ids(Aim->GetArrayField(TEXT("crew")));
    const int Left = Deep.GetIntegerField(TEXT("marks")) - Booked.Marks - Aim->GetIntegerField(TEXT("cost"));
    if (Needed.IsEmpty() || Left < 0 || Duration <= Aim->GetIntegerField(TEXT("due")) + Aim->GetIntegerField(TEXT("slack")))
        return false;
    return Next.Price > Left || Next.Crew.ContainsByPredicate([&Needed](int Id) { return Needed.Contains(Id); });
}

TArray<int> Trials::Finest(const FJsonObject &Deep, const FDeepBooked &Booked, int *Power)
{
    TArray<int> Out;
    for (const auto &Who : Ranked(Deep))
        if (Out.Num() < Most && IsReady(Who, Booked.People))
        {
            Out.Add(Who->GetIntegerField(TEXT("id")));
            if (Power)
                *Power += Who->GetIntegerField(TEXT("power"));
        }
    return Out;
}

bool Trials::Rises(const FJsonObject &Deep, const FDeepBooked &Booked)
{
    const double Cost = Deep.GetNumberField(TEXT("guildCost"));
    return Cost > 0 && Deep.GetBoolField(TEXT("guildGateMet")) && Cost <= Deep.GetNumberField(TEXT("marks")) - Booked.Marks;
}

int Trials::Promotable(const FJsonObject &Deep)
{
    // Marks that make a beginner a little stronger are missing at the next seal.
    const auto All = Ranked(Deep);
    for (int I = 0; I < FMath::Min(Most, All.Num()); ++I)
        if (All[I]->GetBoolField(TEXT("promotable")))
            return All[I]->GetIntegerField(TEXT("row"));
    return INDEX_NONE;
}

// Quest's date for the first hoist tells one company from another.
FString Trials::Company(const FJsonObject &World)
{
    return FString::Printf(TEXT("%.0f"), World.GetObjectField(TEXT("chronicle"))->GetNumberField(TEXT("since")));
}
static FString Mourners(const FJsonObject &Deep)
{
    return Trials::Company(*Deep.GetObjectField(TEXT("world")));
}

TArray<FDeepLost> Trials::Memorial(const FJsonObject &Deep)
{
    TArray<FDeepLost> Out;
    const auto &Living = Deep.GetObjectField(TEXT("world"))->GetArrayField(TEXT("mercs"));
    for (const FString &Line : QuestPreferences::Remembered(Mourners(Deep)))
    {
        TArray<FString> Parts;
        if (Line.ParseIntoArray(Parts, TEXT("/"), false) != 5)
            continue;
        // Two copies of one account share their first day. In the other one this person may still be alive.
        const int Id = FCString::Atoi(*Parts[2]);
        if (!Living.ContainsByPredicate([&](const auto &Value) { return Value->AsObject()->GetIntegerField(TEXT("id")) == Id && Value->AsObject()->GetStringField(TEXT("name")) == Parts[0]; }))
            Out.Add({Parts[0], Parts[1], Id, FCString::Atoi(*Parts[3]), FCString::Atoi64(*Parts[4])});
    }
    return Out;
}

void Trials::Mourn(const FJsonObject &Deep)
{
    const auto World = Deep.GetObjectField(TEXT("world"));
    const auto &Squads = World->GetArrayField(TEXT("missions"));
    if (Squads.IsEmpty())
        return;
    const int Told = Squads[0]->AsObject()->GetIntegerField(TEXT("id"));
    for (const auto &Value : World->GetArrayField(TEXT("missing")))
    {
        const auto Who = Value->AsObject();
        if (Who->GetIntegerField(TEXT("mission")) != Told)
            continue;
        const int Id = Who->GetIntegerField(TEXT("id"));
        const FString Name = Who->GetStringField(TEXT("name"));
        if (!Memorial(Deep).ContainsByPredicate([&](const FDeepLost &One) { return One.Id == Id && One.Name == Name; }))
            QuestPreferences::Remember(Mourners(Deep), FString::Printf(TEXT("%s/%s/%d/%d/%.0f"), *Name, *Who->GetStringField(TEXT("archetype")), Id, Who->GetIntegerField(TEXT("layer")), World->GetNumberField(TEXT("now"))));
    }
}

TArray<int> Trials::Standing(const List &People)
{
    TArray<int> Out;
    for (int I = 0; I < People.Num(); ++I)
        Out.Add(I);
    Out.StableSort([&](int L, int R) { return People[L]->AsObject()->GetIntegerField(TEXT("id")) < People[R]->AsObject()->GetIntegerField(TEXT("id")); });
    return Out;
}

// Whether the report that is read tells of a seal that broke.
static bool Opens(const FJsonObject &Deep)
{
    const auto &Squads = Deep.GetObjectField(TEXT("world"))->GetArrayField(TEXT("missions"));
    return Squads.Num() && Squads[0]->AsObject()->GetBoolField(TEXT("opens"));
}

bool Trials::Crowns(const FJsonObject &Deep)
{
    return Dialog(Deep) == TEXT("Report") && Opens(Deep) && Reported(Deep).Layer == 30;
}

// Whether the squad on the screen is a long shot, takes most of the marks along, or leaves
// at the wrong moment. Quest sends them without a word.
static bool Dares(const FJsonObject &Deep)
{
    const auto Page = Deep.GetObjectField(TEXT("detail"));
    // Nothing goes wrong on safe work, whoever does it.
    double Need = 0;
    FString Risk;
    if (!Page->TryGetStringField(TEXT("risk"), Risk) || Risk != TEXT("Safe"))
        Page->TryGetNumberField(TEXT("minimum"), Need);
    const int Price = Page->GetIntegerField(TEXT("cost"));
    const bool Early = !Deep.GetObjectField(TEXT("world"))->GetStringField(TEXT("advice")).IsEmpty();
    return Page->GetBoolField(TEXT("affordable")) && (Early || Page->GetIntegerField(TEXT("power")) < Need || (Price >= 100 && 2 * Price > Deep.GetIntegerField(TEXT("marks"))));
}

bool AMeadowHUD::ChoosesHero() const
{
    const View Panel = Run.Object(TEXT("panel"));
    return Panel && (Panel->HasField(TEXT("lobby")) || Panel->HasField(TEXT("accounts")));
}

// True when the key was an errand. Otherwise Quest reads it, perhaps changed.
bool AMeadowHUD::TakeDeepKey(FString &KeyName)
{
    View Deep = Opened(Run.Object(TEXT("panel")));
    if (!Deep)
    {
        // Quest may put a page of its own over the Deep for a moment.
        if (!Run.Object(TEXT("panel")))
            DeepErrands.Reset();
        return false;
    }
    if (!DeepErrands)
        DeepErrands = MakeShared<FDeepErrands>();
    auto &E = *DeepErrands;
    E.Note.Reset();
    auto Press = [&](const FString &Key) {
        Ready = Run.Send(Key);
        DeepWoke |= Ready && Run.Flag(TEXT("resumed"));
        if (const View Now = Ready ? Opened(Run.Object(TEXT("panel"))) : View())
            Deep = Now;
    };
    auto Say = [&](const FString &Line) {
        E.Note = Line;
        E.NoteAt = Clock;
    };
    auto Is = [&](const TCHAR *Name) { return KeyName.Equals(Name, ESearchCase::IgnoreCase); };
    // Quest keeps a check-in open after its mission has ended. Nobody can see it any
    // more, and it would take the next key for itself.
    if (Deep->GetBoolField(TEXT("lapsed")))
        Press(TEXT("Escape"));
    const FString Mode = Deep->GetStringField(TEXT("mode")), Kind = Dialog(*Deep);
    if (E.Evening && (Kind.IsEmpty() || Kind == TEXT("Help")))
    {
        // Whoever has just closed the last report did not mean this page.
        if ((Is(TEXT("Enter")) || Is(TEXT("Escape")) || Is(TEXT("SpaceBar"))) && Clock - E.ReadAt > 1.2)
            E.Evening = false;
        return true;
    }
    const bool Goes = E.Daring && Mode == TEXT("Squad") && (Kind.IsEmpty() || Kind == TEXT("Help"));
    if (Goes && Is(TEXT("Enter")) && Clock - E.DaredAt < .4)
        return true; // The press that opened the question, a second time.
    E.Daring = false;
    if (Goes && !Is(TEXT("Enter")))
        return true;
    // A report can arrive while the question is open. The key is for the report.
    const bool Asked = E.Rising && (Kind.IsEmpty() || Kind == TEXT("Help"));
    E.Rising = false;
    if (Asked)
    {
        if (Is(TEXT("Enter")) || Is(TEXT("Text:g")))
            Press(TEXT("Text:g"));
        return true;
    }
    if (const int Wooed = E.Wooed; Wooed && (Kind.IsEmpty() || Kind == TEXT("Help")))
    {
        E.Wooed = 0;
        if (!Is(TEXT("Enter")))
            return true;
        const auto &Pool = Deep->GetObjectField(TEXT("world"))->GetArrayField(TEXT("recruits"));
        const auto *Who = Pool.FindByPredicate([Wooed](const auto &Value) { return Value->AsObject()->GetIntegerField(TEXT("id")) == Wooed; });
        if (!Who)
        {
            Say(TEXT("That recruit has moved on"));
            return true;
        }
        const FString Name = (*Who)->AsObject()->GetStringField(TEXT("name"));
        const int Before = Deep->GetIntegerField(TEXT("rosterCount"));
        Press(Row((*Who)->AsObject()->GetIntegerField(TEXT("row"))) + TEXT(":Enter"));
        E.HiredAt = Clock;
        if (Deep->GetIntegerField(TEXT("rosterCount")) > Before)
            Say(Name + TEXT(" joins the company"));
        return true;
    }
    E.Wooed = 0;
    // Quest would close the whole Deep. What was opened last closes first.
    if (Kind == TEXT("Help") && KeyName == TEXT("Escape"))
        KeyName = TEXT("Text:?");
    // A report opens when the camera has arrived. Until then nobody can read it.
    if (Kind == TEXT("Report") && RushDeep(KeyName))
        return true;
    if (Mode == TEXT("Layers") && Kind.IsEmpty() && (Is(TEXT("Text:v")) || Is(TEXT("Text:b"))))
        return RecallDeepScene(Is(TEXT("Text:b")));
    if (Kind == TEXT("Report"))
    {
        E.ReadAt = Clock;
        FOrder Order;
        const int More = Deep->GetIntegerField(TEXT("reports")) - 1;
        if (Is(TEXT("Text:r")))
        {
            const FDeepBooked Before = Promised(E, *Deep);
            const View Errand = Trials::Again(*Deep, Before, &Order);
            if (!Errand)
            {
                Say(Refusal(*Deep, Before));
                return true;
            }
            const auto Aim = Deep->GetObjectField(TEXT("world"))->GetObjectField(TEXT("goal"));
            if (const int Due = Aim->GetIntegerField(TEXT("due")); Due > 0 && Trials::Spoils(*Deep, Before, Order, Errand->GetIntegerField(TEXT("duration"))))
            {
                Say((Aim->GetStringField(TEXT("kind")) == TEXT("GAT") ? FString(TEXT("The Gateway")) : FString::Printf(TEXT("The seal of layer %d"), Aim->GetIntegerField(TEXT("layer")))) + TEXT(" needs them in ") + Trials::Wait(Due));
                return true;
            }
            E.Again.Add(Order);
            if (Trials::Reaches(*Deep, Before) && !Trials::Reaches(*Deep, Promised(E, *Deep)))
            {
                // Everybody works for the seal. It comes before another run.
                E.Again.Pop();
                Say(TEXT("The seal comes first. Press N to go there"));
                return true;
            }
            if (More > 0)
                Say(E.Again.Num() > 1 ? FString::Printf(TEXT("%d squads go down after the last report"), E.Again.Num()) : FString(TEXT("They go down again after the last report")));
            KeyName = TEXT("Enter");
        }
        else if (Is(TEXT("Text:c")))
        {
            // Nothing is paid until they leave, so a promise can be taken back.
            if (E.Again.Num())
                Say(E.Again.Num() > 1 ? TEXT("Called off. Nobody goes down again") : TEXT("Called off. They stay"));
            else if (E.Onward == FDeepErrands::EOnward::Rank)
                Say(TEXT("Called off. The guild keeps its rank for now"));
            E.Again.Reset();
            E.Onward = FDeepErrands::EOnward::Stay;
            return true;
        }
        else if (Is(TEXT("Text:n")) && Trials::Crowns(*Deep))
            KeyName = TEXT("Enter"); // There is only one way to go now.
        else if (Is(TEXT("Text:n")))
        {
            const bool Seal = Trials::Reaches(*Deep);
            if (!Seal && (E.Onward == FDeepErrands::EOnward::Rank || !Trials::Rises(*Deep, Reserve(E.Again))))
            {
                if (E.Onward != FDeepErrands::EOnward::Rank && Trials::Rises(*Deep))
                    Say(TEXT("Those marks pay the squads that go down again"));
                return true;
            }
            if (Seal)
            {
                // Whoever makes the seal squad stronger stays for it, promised or not.
                const auto Best = Trials::Finest(*Deep);
                const auto Before = Reserve(E.Again).People;
                E.Again.RemoveAll([&Best](const FOrder &One) { return One.Crew.ContainsByPredicate([&Best](int Id) { return Best.Contains(Id); }); });
                while (E.Again.Num() && !Trials::Reaches(*Deep, Reserve(E.Again)))
                    E.Again.Pop();
                // The page has just said that they would go. So it says who does not.
                const auto Stay = Before.Difference(Reserve(E.Again).People);
                TArray<FString> Names;
                for (const auto &Who : Ranked(*Deep))
                    if (FString Given, Rest; Stay.Contains(Who->GetIntegerField(TEXT("id"))))
                        Names.Add(Who->GetStringField(TEXT("name")).Split(TEXT(" "), &Given, &Rest) ? Given : Who->GetStringField(TEXT("name")));
                if (Names.Num() > 3)
                    Say(FString::Printf(TEXT("%d people stay for the seal"), Names.Num()));
                else if (Names.Num())
                {
                    const FString Last = Names.Pop();
                    Say((Names.Num() ? FString::Join(Names, TEXT(", ")) + TEXT(" and ") + Last + TEXT(" stay") : Last + TEXT(" stays")) + TEXT(" for the seal"));
                }
            }
            E.Onward = Seal ? FDeepErrands::EOnward::Next : FDeepErrands::EOnward::Rank;
            KeyName = TEXT("Enter");
        }
        else if (Is(TEXT("Enter")) && Opens(*Deep) && !Trials::Crowns(*Deep) && E.Onward != FDeepErrands::EOnward::Rank)
            E.Onward = FDeepErrands::EOnward::Seal; // They opened a layer. Look at it.
        else if (!Is(TEXT("Enter")))
        {
            Say(TEXT("This report comes first. Enter collects it"));
            return true;
        }
        if (KeyName == TEXT("Enter") && Trials::Crowns(*Deep))
            E.Homeward = true;
        return false;
    }
    // Whoever taps through the reports may tap once too often. What comes up behind
    // them can be a question, and nobody has read it yet.
    if (KeyName == TEXT("Enter") && Clock - E.ReadAt < .5)
        return true;
    if (!Kind.IsEmpty() && Kind != TEXT("Help"))
        return false;
    // The guide lies on the page and tells about it. It goes along to other pages,
    // but nobody would see what else a key did below it.
    const bool Turns = KeyName.StartsWith(TEXT("QuestPick:")) || (KeyName.Len() == 6 && KeyName[5] >= '1' && KeyName[5] <= '5') || ((Is(TEXT("Left")) || Is(TEXT("Right"))) && Mode != TEXT("Squad"));
    if (Kind == TEXT("Help") && !Is(TEXT("Text:?")) && !Turns)
    {
        if (Is(TEXT("Enter")) || Is(TEXT("SpaceBar")))
            Press(TEXT("Text:?"));
        return true;
    }
    // A double click on a row does the same as Enter.
    const bool Chosen = KeyName == TEXT("Enter") || (KeyName.StartsWith(TEXT("QuestPick:")) && KeyName.EndsWith(TEXT(":Enter")));
    if (Mode == TEXT("Recruit") && Chosen)
    {
        // The next one steps up under the same button. One press hires one.
        if (Clock - E.HiredAt < .9)
            return true;
        // A double click chooses the person first.
        FString Whom;
        if (KeyName != TEXT("Enter") && KeyName.Split(TEXT(":Enter"), &Whom, nullptr, ESearchCase::CaseSensitive, ESearchDir::FromEnd))
            Press(Whom);
        // It costs marks and a bed for good, so it is worth a question.
        const auto &Pool = Deep->GetArrayField(TEXT("rows"));
        if (const auto Next = Pool.IsValidIndex(Cursor(*Deep)) ? Pool[Cursor(*Deep)]->AsObject() : View(); Next && Next->GetBoolField(TEXT("available")))
            E.Wooed = Next->GetIntegerField(TEXT("id"));
        else
            Press(TEXT("Enter")); // Quest says why not.
        return true;
    }
    // Quest would open an empty page to choose from.
    if (Chosen && (Mode == TEXT("Deploy") || (Mode == TEXT("Active") && Spare(*Deep) > 0 && Deep->GetIntegerField(TEXT("events")) < 1)) && Orders(*Deep).Num() && Deep->GetIntegerField(TEXT("ready")) < 1)
    {
        Say(TEXT("Nobody is ready to go down"));
        return true;
    }
    if (Chosen && Mode == TEXT("Deploy"))
    {
        Press(KeyName);
        if (const auto &Hands = Deep->GetArrayField(TEXT("rows")); Deep->GetStringField(TEXT("mode")) == TEXT("Squad") && Hands.Num())
            Press(Row(Trials::Standing(Hands)[0]));
        return true;
    }

    // The order that the squad on the screen is chosen for.
    auto Plan = [&] {
        const auto Page = Deep->GetObjectField(TEXT("detail"));
        FOrder Out;
        Out.Kind = Page->GetStringField(TEXT("kind"));
        Out.Layer = Page->GetIntegerField(TEXT("layer"));
        for (const auto &Value : Orders(*Deep))
            if (const auto One = Value->AsObject(); One->GetIntegerField(TEXT("layer")) == Out.Layer && One->GetStringField(TEXT("name")) == Page->GetStringField(TEXT("name")))
                Out.Build = One->GetStringField(TEXT("build"));
        return Out;
    };
    auto Ask = [&] {
        E.Daring = true;
        E.DaredAt = Clock;
    };
    // The squad on the screen leaves. Then the picture follows it.
    auto Launch = [&] {
        const FOrder Sent = Plan();
        TSet<int> Before;
        for (const auto &Value : Deep->GetObjectField(TEXT("world"))->GetArrayField(TEXT("missions")))
            Before.Add(Value->AsObject()->GetIntegerField(TEXT("id")));
        Press(TEXT("Enter"));
        if (Deep->GetStringField(TEXT("mode")) != TEXT("Active"))
            return false;
        E.Last = Sent;
        for (const auto &Value : Deep->GetObjectField(TEXT("world"))->GetArrayField(TEXT("missions")))
            if (const auto One = Value->AsObject(); !Before.Contains(One->GetIntegerField(TEXT("id"))))
            {
                Press(Row(One->GetIntegerField(TEXT("row"))));
                break;
            }
        return true;
    };
    // In Quest's squad screen, one press for everybody who leaves or joins.
    auto Follow = [&] {
        const auto Presses = Ids(Deep->GetObjectField(TEXT("world"))->GetArrayField(TEXT("suggest")));
        for (const int Index : Presses)
            Press(Row(Index) + TEXT(":SpaceBar"));
    };
    auto Pick = [&](int Page, int Index) {
        Press(Tab(Page));
        if (Index >= 0)
            Press(Row(Index));
    };
    // The orders open where the last one came from, not at the top.
    auto Resume = [&] {
        if (Deep->GetStringField(TEXT("mode")) != TEXT("Deploy") || E.Last.Kind.IsEmpty())
            return;
        const auto Order = Find(*Deep, E.Last);
        if (Order && Order->GetIntegerField(TEXT("row")) != Cursor(*Deep))
            Press(Row(Order->GetIntegerField(TEXT("row"))));
    };
    if (Goes)
    {
        Launch();
        return true;
    }
    if (Kind == TEXT("Help") && Mode != TEXT("Squad"))
    {
        // The guide goes along to another page, and tells about that one.
        int To = INDEX_NONE;
        if (FString Index; KeyName.Split(TEXT("QuestPick:tabs:0,"), nullptr, &Index))
            To = FCString::Atoi(*Index);
        else if (KeyName.StartsWith(TEXT("Text:")) && KeyName.Len() == 6 && KeyName[5] >= '1' && KeyName[5] <= '5')
            To = KeyName[5] - '1';
        else if (Is(TEXT("Left")) || Is(TEXT("Right")))
            To = (Deep->GetIntegerField(TEXT("tab")) + (Is(TEXT("Left")) ? 4 : 1)) % 5;
        if (To != INDEX_NONE)
        {
            Press(TEXT("Text:?"));
            Press(Tab(To));
            Resume();
            if (Dialog(*Deep).IsEmpty())
                Press(TEXT("Text:?"));
            return true;
        }
    }
    const auto World = Deep->GetObjectField(TEXT("world"));
    const int Rows = Deep->GetArrayField(TEXT("rows")).Num(), At = Cursor(*Deep);

    // People stand in a line on the screen, in the order in which they joined.
    if (Rows && (Mode == TEXT("Roster") || Mode == TEXT("Recruit") || Mode == TEXT("Squad")))
    {
        const int Way = Is(TEXT("Up")) || Is(TEXT("Left")) ? -1 : Is(TEXT("Down")) || Is(TEXT("Right")) ? 1 : Is(TEXT("PageUp")) ? -5 : Is(TEXT("PageDown")) ? 5 : Is(TEXT("Home")) ? -Rows : Is(TEXT("End")) ? Rows : 0;
        TArray<int> Line;
        if (Mode == TEXT("Recruit"))
            for (int I = 0; I < Rows; ++I)
                Line.Add(I);
        else
            Line = Trials::Standing(Deep->GetArrayField(TEXT("rows")));
        const int From = FMath::Max(0, Line.Find(At)), Straight = From + Way;
        if (Way)
        {
            const bool Step = FMath::Abs(Way) == 1;
            // Beyond the first and the last person lies the next page.
            if (Step && Mode != TEXT("Squad") && !Line.IsValidIndex(Straight) && (Is(TEXT("Left")) || (Is(TEXT("Right")) && Mode != TEXT("Recruit"))))
            {
                Press(Tab(Deep->GetIntegerField(TEXT("tab")) + Way));
                Resume();
                return true;
            }
            const int To = Line[Step ? (Straight + Rows) % Rows : FMath::Clamp(Straight, 0, Rows - 1)];
            if (To != At)
                Press(Row(To));
            return true;
        }
    }
    if (Mode == TEXT("Layers") && Is(TEXT("Down")) && At >= Rows - 1)
    {
        const auto Aim = World->GetObjectField(TEXT("goal"));
        const int Layer = Aim->GetIntegerField(TEXT("layer"));
        FString Line = Aim->GetStringField(TEXT("kind")) == TEXT("GAT") ? FString(TEXT("The Gateway keeps the way down shut")) : FString::Printf(TEXT("The seal of layer %d keeps the way down shut"), Layer);
        for (const auto &Value : World->GetArrayField(TEXT("cores")))
            if (const int Core = Value->AsObject()->GetIntegerField(TEXT("layer")); Core >= Layer)
            {
                Line += Core == Layer ? FString(TEXT(". A core sleeps right behind it")) : FString::Printf(TEXT(". The next core sleeps on layer %d"), Core);
                break;
            }
        Say(Line);
        return true;
    }

    if (Is(TEXT("PageUp")) || Is(TEXT("PageDown")) || Is(TEXT("Home")) || Is(TEXT("End")))
    {
        const int Way = Is(TEXT("PageUp")) || Is(TEXT("Home")) ? -1 : 1;
        int To = FMath::Clamp(At + 5 * Way, 0, FMath::Max(0, Rows - 1));
        if (Is(TEXT("Home")) || Is(TEXT("End")))
            To = Way < 0 ? 0 : FMath::Max(0, Rows - 1);
        else if (Mode == TEXT("Deploy") && Orders(*Deep).IsValidIndex(At))
        {
            // From one layer to the next.
            const auto &All = Orders(*Deep);
            auto Layer = [&](int Index) { return All[Index]->AsObject()->GetIntegerField(TEXT("layer")); };
            To = At;
            while (All.IsValidIndex(To + Way) && Layer(To) == Layer(At))
                To += Way;
            while (Way < 0 && All.IsValidIndex(To - 1) && Layer(To - 1) == Layer(To))
                --To;
        }
        if (Rows && To != At)
            Press(Row(To));
        return true;
    }
    if (Mode == TEXT("Squad"))
    {
        if (Is(TEXT("Text:f")))
            Follow();
        else if (KeyName == TEXT("Enter") && Deep->GetObjectField(TEXT("detail"))->GetArrayField(TEXT("rows")).Num())
        {
            if (!Deep->GetObjectField(TEXT("detail"))->GetBoolField(TEXT("affordable")))
                Say(TEXT("Too few marks for this order"));
            else if (!E.Sure && Dares(*Deep))
                Ask();
            else
                Launch();
        }
        else if (KeyName == TEXT("Escape"))
        {
            // Back to the order that was looked at. Quest would go to the first one.
            E.Last = Plan();
            Press(KeyName);
            Resume();
        }
        else
            return false;
        return true;
    }
    for (int I = 0; I < 5; ++I)
        if (KeyName == FString::Printf(TEXT("Text:%d"), I + 1))
        {
            Press(Tab(I));
            Resume();
            return true;
        }
    if (KeyName == TEXT("Left") || KeyName == TEXT("Right") || KeyName.StartsWith(TEXT("QuestPick:tabs:")))
    {
        Press(KeyName);
        Resume();
        return true;
    }
    if (Is(TEXT("Text:n")))
    {
        // The next seal, or what stands between the company and it.
        const auto Next = Trials::NextStep(*Deep);
        Pick(Next.Tab, Next.Row);
        return true;
    }
    if (Mode == TEXT("Deploy") && Is(TEXT("Text:f")) && Orders(*Deep).IsValidIndex(At))
    {
        const auto Order = Orders(*Deep)[At]->AsObject();
        if (Order->GetBoolField(TEXT("underWay")))
            Say(TEXT("A squad is there already. A second one gains nothing if they succeed"));
        else if (Spare(*Deep) < 1 || Order->GetArrayField(TEXT("crew")).IsEmpty() || Order->GetIntegerField(TEXT("cost")) > Deep->GetIntegerField(TEXT("marks")))
            Say(Spare(*Deep) < 1 ? TEXT("Every squad is out") : Order->GetArrayField(TEXT("crew")).IsEmpty() ? TEXT("Nobody is ready") : TEXT("Too few marks for this order"));
        else
        {
            Press(TEXT("Enter"));
            if (Deep->GetStringField(TEXT("mode")) == TEXT("Squad"))
            {
                Follow();
                if (Sound(Order, Order->GetIntegerField(TEXT("power"))))
                {
                    if (Dares(*Deep))
                        Ask();
                    else
                        Launch();
                }
                else
                    Say(TEXT("Your best squad is too weak for this. Send them anyway, or go back"));
            }
        }
        return true;
    }
    // The keys that are printed on other pages answer here as well.
    if (Is(TEXT("Text:f")) || Is(TEXT("Text:r")))
    {
        Say(Is(TEXT("Text:f")) ? TEXT("F sends a squad from the orders. Press 3 to see them") : TEXT("R sends a squad out again while its report is open"));
        return true;
    }
    if (KeyName != TEXT("Enter") && !(Mode == TEXT("Roster") && Is(TEXT("Text:g"))))
        return false;
    // Enter does the obvious thing on the pages where Quest has no use for it.
    if (Mode == TEXT("Layers"))
    {
        const auto &All = Orders(*Deep);
        const auto &Floors = Deep->GetArrayField(TEXT("rows"));
        const bool Been = Floors.IsValidIndex(At);
        const int Layer = Been ? Floors[At]->AsObject()->GetIntegerField(TEXT("layer")) : 1;
        double Next = -1;
        const auto Aim = World->GetObjectField(TEXT("goal"));
        if (!Been) // The first squad of all. It has to earn the price of a seal.
            Next = Trials::NextStep(*Deep).Row;
        else if (Aim->GetIntegerField(TEXT("layer")) == Layer)
            Aim->TryGetNumberField(TEXT("row"), Next);
        for (int I = 0; I < All.Num() && Next < 0; ++I)
            if (All[I]->AsObject()->GetIntegerField(TEXT("layer")) == Layer)
                Next = I;
        if (Next < 0 && All.Num())
            Say(FString::Printf(TEXT("There are no orders for layer %d. Squads work on the deepest layers."), Layer));
        else
            Pick(Deploy, int(Next));
        return true;
    }
    if (Mode == TEXT("Active"))
    {
        const auto &Squads = World->GetArrayField(TEXT("missions"));
        if ((Squads.IsValidIndex(At) && Squads[At]->AsObject()->GetBoolField(TEXT("event"))) || Spare(*Deep) < 1)
            return false;
        Press(Tab(Deploy));
        Resume();
        return true;
    }
    if (Mode == TEXT("Roster"))
    {
        if (KeyName == TEXT("Enter"))
        {
            KeyName = TEXT("Text:p");
            return false;
        }
        // A rank costs more than anything else, so it is worth a question.
        E.Rising = Trials::Rises(*Deep);
        return E.Rising;
    }
    return false;
}

// Once every report is read, send out whoever is wanted again, and go on.
void AMeadowHUD::RunErrands()
{
    using EOnward = FDeepErrands::EOnward;
    // Quest's cursor stays where it was when a list gets shorter, and then it points at nobody.
    if (const View Short = Ready && !Reviewing ? Opened(Run.Object(TEXT("panel"))) : View(); Short && Dialog(*Short).IsEmpty())
    {
        const FString Mode = Short->GetStringField(TEXT("mode"));
        const int Rows = Short->GetArrayField(TEXT("rows")).Num();
        if (Rows && Cursor(*Short) >= Rows && (Mode == TEXT("Roster") || Mode == TEXT("Recruit") || Mode == TEXT("Deploy")))
            Ready = Run.Send(Row(Rows - 1));
    }
    if (!DeepErrands || !Ready || (DeepErrands->Again.IsEmpty() && DeepErrands->Onward == EOnward::Stay && !DeepErrands->Homeward))
        return;
    View Deep = Opened(Run.Object(TEXT("panel")));
    if (!Deep)
    {
        if (!Run.Object(TEXT("panel")))
        {
            DeepErrands->Again.Reset();
            DeepErrands->Onward = EOnward::Stay;
            DeepErrands->Homeward = false;
        }
        return;
    }
    if (!Dialog(*Deep).IsEmpty())
        return;
    if (DeepErrands->Again.IsEmpty() && DeepErrands->Homeward)
    {
        // Whatever comes next can wait for one evening.
        DeepErrands->Homeward = false;
        DeepErrands->Onward = EOnward::Stay;
        if (FString Camp = Tab(Roster); !TakeDeepKey(Camp))
            Ready = Run.Send(Camp);
        if (DeepErrands)
        {
            DeepErrands->Evening = true;
            DeepErrands->ReadAt = Clock;
        }
        return;
    }
    // Whoever gives an order has got up from the fire.
    DeepErrands->Evening = false;
    if (DeepErrands->Again.IsEmpty())
    {
        double Seal = -1;
        const bool Look = DeepErrands->Onward == EOnward::Seal && Deep->GetObjectField(TEXT("world"))->GetObjectField(TEXT("goal"))->TryGetNumberField(TEXT("row"), Seal);
        const bool Rank = DeepErrands->Onward == EOnward::Rank;
        DeepErrands->Onward = EOnward::Stay;
        TArray<FString> Keys;
        if (Rank)
            Keys = {Tab(Roster), TEXT("Text:g")};
        else if (Look)
            Keys = {Tab(Deploy), Row(int(Seal))};
        else
            Keys = {TEXT("Text:n")};
        // Nobody pressed these keys, so what was said last stays on the screen.
        const FString Said = DeepErrands->Note;
        for (FString &Key : Keys)
            if (!TakeDeepKey(Key))
                Ready = Run.Send(Key);
        if (DeepErrands && DeepErrands->Note.IsEmpty())
            DeepErrands->Note = Said;
        return;
    }
    // Quest answers some twelve keys for each squad, so one squad leaves in each frame.
    const auto Wanted = DeepErrands->Again[0];
    DeepErrands->Again.RemoveAt(0);
    ++DeepErrands->Asked;
    DeepErrands->ReadAt = -100; // These presses are meant.
    DeepErrands->Sure = true;
    const FString Said = DeepErrands->Note;
    auto Press = [&](FString Key) {
        // Through the errands above, which know how to launch a squad.
        if (!TakeDeepKey(Key))
        {
            Ready = Run.Send(Key);
            DeepWoke |= Ready && Run.Flag(TEXT("resumed"));
        }
        if (const View Now = Ready ? Opened(Run.Object(TEXT("panel"))) : View())
            Deep = Now;
        return Ready && Deep;
    };
    if (Deep->GetStringField(TEXT("mode")) == TEXT("Squad"))
        Press(TEXT("Escape")); // The orders may have changed under it.
    auto Send = [&] {
        const auto Order = Find(*Deep, Wanted);
        // Another order may stand in for the one that is gone, but it never costs more than was promised.
        if (!Order || Spare(*Deep) < 1 || Order->GetIntegerField(TEXT("cost")) > FMath::Min(Wanted.Price, Deep->GetIntegerField(TEXT("marks"))))
            return false;
        const auto Crew = Willing(*Deep, Order, Wanted.Crew, Reserve(DeepErrands->Again).People);
        if (Crew.IsEmpty() || !Press(Tab(Deploy)) || !Press(Row(Order->GetIntegerField(TEXT("row")))) || !Press(TEXT("Enter")) || Deep->GetStringField(TEXT("mode")) != TEXT("Squad"))
            return false;
        const List Ready2 = Deep->GetArrayField(TEXT("rows"));
        for (int I = 0; I < Ready2.Num(); ++I)
            if (Crew.Contains(Ready2[I]->AsObject()->GetIntegerField(TEXT("id"))))
                Press(Row(I) + TEXT(":SpaceBar"));
        Press(TEXT("Enter"));
        if (Deep->GetStringField(TEXT("mode")) == TEXT("Active"))
            return true;
        Press(TEXT("Escape"));
        return false;
    };
    const bool Left = Send();
    if (!DeepErrands)
        return;
    DeepErrands->Sure = false;
    if (DeepErrands->Note.IsEmpty())
        DeepErrands->Note = Said;
    DeepErrands->Sent += Left;
    if (DeepErrands->Again.Num())
        return;
    const int Sent = DeepErrands->Sent, Asked = DeepErrands->Asked;
    DeepErrands->Sent = DeepErrands->Asked = 0;
    if (Sent == Asked && Sent < 2)
        return;
    DeepErrands->Note = Sent == Asked ? FString::Printf(TEXT("%d squads are on their way again"), Sent)
                        : Sent        ? FString::Printf(TEXT("%d of %d squads are on their way again"), Sent, Asked)
                                      : FString(TEXT("There is no such order now, or too little to pay for it"));
    DeepErrands->NoteAt = Clock;
}

namespace
{
// A card on the road that only wants to be read.
View Award(const View &Panel)
{
    const View *Card = nullptr;
    if (!Panel || !Panel->TryGetObjectField(TEXT("decision"), Card))
        return {};
    const FString Mode = (*Card)->GetStringField(TEXT("mode"));
    const bool Reads = Mode == TEXT("AchievementUnlocked") || Mode == TEXT("FractureRegionUnlock") || Mode == TEXT("PatternMilestoneUnlock") || Mode == TEXT("LoomDiscovery");
    return Reads ? *Card : View();
}
} // namespace

// Quest's clock and its road go on behind these cards, as behind its own.
void AMeadowHUD::Herald()
{
    if (Reviewing || !Run.Frame)
        return;
    if (!DeepCall)
        DeepCall = MakeShared<FDeepCall>();
    auto &C = *DeepCall;
    const View Panel = Run.Object(TEXT("panel"));
    if (C.Shown && Panel == C.Shown)
        return;
    C.Shown = C.Under = {};
    if (ChoosesHero())
    {
        C = {};
        return;
    }
    // Whoever has just seen a core wake needs no card that says so.
    auto Known = [&C](const View &Card) { return C.Watched > 0 && Card && Card->GetStringField(TEXT("mode")) == TEXT("FractureRegionUnlock"); };
    if (Known(Award(Panel)))
    {
        --C.Watched;
        Ready = Run.Send(TEXT("Enter"));
        return;
    }
    while (!Panel && C.Held.Num() && Known(C.Held[0]))
    {
        --C.Watched;
        C.Held.RemoveAt(0);
    }
    if ((Panel && !Award(Panel)) || Sheet || HiddenUI || DeparturePlayer)
        return;
    const View Journal = Run.Object(TEXT("journal"));
    const View *Below = nullptr, *Word = nullptr;
    View Card;
    C.Calls = Journal && Journal->TryGetObjectField(TEXT("deep"), Below) && Below && *Below && (*Below)->TryGetObjectField(TEXT("call"), Word) && Word && *Word &&
              (*Word)->GetStringField(TEXT("id")) != C.Answered;
    if (C.Calls)
    {
        C.News = (*Word)->GetStringField(TEXT("id"));
        Card = MakeShared<FJsonObject>(**Word);
        for (const TCHAR *Empty : {TEXT("stats"), TEXT("lines"), TEXT("rows")})
            Card->SetArrayField(Empty, {});
    }
    else if (!Panel && C.Held.Num())
        Card = C.Held[0];
    if (!Card)
        return;
    C.Under = Panel;
    C.Shown = MakeShared<FJsonObject>();
    C.Shown->SetObjectField(TEXT("decision"), Card);
    Run.Frame->SetObjectField(TEXT("panel"), C.Shown);
}

bool AMeadowHUD::TakeHerald(const FString &KeyName)
{
    if (!DeepCall || !DeepCall->Shown || !Run.Frame || Run.Object(TEXT("panel")) != DeepCall->Shown)
        return false;
    auto &C = *DeepCall;
    const bool Goes = KeyName == TEXT("Enter") || (C.Calls && KeyName.Equals(TEXT("Text:d"), ESearchCase::IgnoreCase));
    if (!Goes && KeyName != TEXT("Escape") && KeyName != TEXT("SpaceBar"))
        return true;
    // Quest's own page comes back before anything else reads the frame.
    if (C.Under)
        Run.Frame->SetObjectField(TEXT("panel"), C.Under);
    else
        Run.Frame->SetField(TEXT("panel"), MakeShared<FJsonValueNull>());
    C.Shown = C.Under = {};
    if (!C.Calls)
    {
        C.Held.RemoveAt(0);
        return true;
    }
    C.Answered = C.News;
    if (!Goes)
        return true;
    auto Press = [&](const TCHAR *Key) {
        Ready = Run.Send(Key);
        DeepWoke |= Ready && Run.Flag(TEXT("resumed"));
    };
    for (int I = 0; I < 24 && Ready; ++I)
    {
        const View Card = Award(Run.Object(TEXT("panel")));
        if (!Card)
            break;
        C.Held.Add(Card);
        Press(TEXT("Enter"));
    }
    if (Ready && !Run.Object(TEXT("panel")))
        Press(TEXT("Text:d"));
    return true;
}

void AMeadowHUD::ReadErrands(FDeepSight &Sight) const
{
    Sight.Note = DeepErrands && Clock - DeepErrands->NoteAt < 5 ? DeepErrands->Note : FString();
    Sight.Rising = DeepErrands && DeepErrands->Rising;
    Sight.Wooed = DeepErrands ? DeepErrands->Wooed : 0;
    Sight.Daring = DeepErrands && DeepErrands->Daring;
    Sight.Evening = DeepErrands && DeepErrands->Evening;
    const View Deep = Opened(Run.Object(TEXT("panel")));
    Sight.Booked = DeepErrands && Deep ? Promised(*DeepErrands, *Deep) : FDeepBooked();
}

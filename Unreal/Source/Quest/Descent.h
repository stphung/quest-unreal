#pragma once
#include "Challenges.h"

// One cue for the air surrounding the current Deep camera target.
// Fire and seal use local xyz plus strength. Dust w sets the rise direction.
struct FDeepAir
{
    FVector Origin;
    double Seconds, Draft;
    FVector4 Dust, Fire = FVector4(0, 0, 0, 0), Seal = FVector4(0, 0, 0, 0), Tint = FVector4(0, 0, 0, 0);
    FQuat Facing = FQuat::Identity;
};

// Local point and age, then linear color and gain for each source.
struct FDeepSources
{
    TArray<FVector4> Sources;
    void Add(FVector Point, double Age, uint32 Color, double Strength = 1.);
};

// A seal or building can land while several people are being promoted.
// Landing comes first. Every other source is one hand, with its own age.
struct FDeepEvents : FDeepSources
{
    int Landing = 0;
};

struct FDeepBreak
{
    FVector4 Mouth, Heart, Ash; // w holds time from impact, transfer strength and transfer phase.
    FLinearColor Tint;
};

struct FDeepRise : FDeepSources
{
    FVector2D Arc = FVector2D::ZeroVector; // Angle at the fire and angle swept by a spark.
};

// An opening report reserves the first source for the leader's light,
// even when the squad is empty. Each lit stone carries its ring index.
struct FDeepGateway : FDeepSources
{
    double Report = -1., Inward = 0., Seconds = 0., Stars = 0., Wind = 0.;
};

// What is spoken for before Quest knows of it: the squads that go out again as
// soon as every report is read, and the guild's next rank.
struct FDeepBooked
{
    TSet<int> People;
    int Marks = 0, Squads = 0;
    int Rank = 0; // What the rank costs. The marks above have it already.
};

// Somebody who did not come home. Quest forgets their names as soon as their
// report is closed, so this computer keeps them, for each company.
struct FDeepLost
{
    FString Name, Role;
    int Id = 0, Layer = 0;
    int64 At = 0; // When the company heard of it, on Quest's clock.
};

// Where the picture of the Deep put things, for the interface to point at.
// Coordinates belong to the 1600 by 900 board.
struct FDeepSight
{
    struct FPerson
    {
        int Id = 0;
        bool Recruit = false;
        Trials::P Head = Trials::P::ZeroVector, Feet = Trials::P::ZeroVector;
        double Scale = 1; // Pixels in one centimeter.
    };
    struct FSpot
    {
        int Kind = 0; // Quest's infrastructure order.
        Trials::P Foot = Trials::P::ZeroVector, Top = Trials::P::ZeroVector;
        double Scale = 1;
    };
    // A lamp over the camp for somebody who was lost, and the place for the name.
    struct FLamp
    {
        FString Name;
        Trials::P At = Trials::P::ZeroVector;
    };
    TArray<FPerson> People;
    TArray<FSpot> Plots;
    TArray<FLamp> Lamps;
    TArray<FDeepLost> Lost;
    Trials::P Lintel = Trials::P(-1, -1);
    double LintelWidth = 0;
    // What the last press did, when Quest itself says nothing about it.
    FString Note;
    // Whoever is promised to an order already, while reports are still read.
    FDeepBooked Booked;
    // The company is asked whether it wants the next guild rank, or this recruit,
    // or whether this squad really goes.
    bool Rising = false, Daring = false;
    int Wooed = 0;
    // The last seal is broken, and everybody sits at the fire.
    bool Evening = false;
    // The layer in the middle of the picture. Zero is the camp.
    int Layer = 0;
    // The camera can still be crossing the shaft on its way to this destination.
    bool HeadingToCamp = true;
    // A scene that holds the interface back until it ends or is skipped.
    bool Playing = false;
    // A great scene comes once, so a stray key doesn't end it.
    bool Great = false, Nudged = false;
    // The camera is still on its way to the squad of an open report.
    bool Arriving = false;
    // The light goes out on a long way through the shaft.
    double Dark = 0;
    double Bars = 0;
    FString Title, Over, Line;
    double Ink = 0, LineInk = 0;
    // A place is named in the corner. A great moment is named in the middle.
    bool Grand = false;
    Trials::C Hue = Trials::Ivory;
};

// One press for work that takes Quest several. Every step is a key that the
// player could have pressed, so Quest checks and pays for each of them.
struct FDeepErrands
{
    struct FOrder
    {
        FString Kind, Build;
        int Layer = 0;
        TArray<int> Crew;
        int Price = 0;
    };
    TArray<FOrder> Again; // To be sent out as soon as every report is read.
    int Asked = 0, Sent = 0;
    FOrder Last;          // Where the orders open the next time.
    FString Note;
    double NoteAt = -100;
    double ReadAt = -100; // When the last report was closed.
    double HiredAt = -100;
    int Wooed = 0; // The recruit of an open question.
    // Where to go when every report is read.
    enum class EOnward : uint8
    {
        Stay,
        Next,
        Seal,
        Rank
    } Onward = EOnward::Stay;
    bool Rising = false, Daring = false;
    double DaredAt = -100;
    bool Sure = false;      // The player has seen the price of these orders already.
    bool Homeward = false;  // The report of the last seal is closed. Everybody goes to the fire,
    bool Evening = false;   // and sits there until the player gets up.
};

// Quest tells on the road what a squad has won, even when nobody has seen it
// yet. A word from below comes first. Whoever follows it reads Quest's own
// cards afterwards, unchanged.
struct FDeepCall
{
    FString News, Answered;    // What is on the page, and what was followed or put off.
    TArray<Trials::View> Held; // Quest's cards, for the way back.
    Trials::View Shown, Under; // Our page on the road, and Quest's below it.
    bool Calls = false;
    int Watched = 0; // Cores that woke before everybody's eyes. Quest's card would tell of each again.
};
namespace Trials
{
// The two largest units of a time to come.
FString Wait(int Seconds);
// The order that would send the squad of the open report out again, or null.
// `Crew` is who would go: the same people, or others when they are too few.
View Again(const FJsonObject &Deep, const FDeepBooked &Booked, FDeepErrands::FOrder *Out = nullptr);
// Where the company should look next, and why it is not the goal itself.
enum class EStep : uint8
{
    Goal,
    Earn,
    Train,
    Build,
    Wait,
    Rank,
    Promote,
    Watch
};
struct FStep
{
    EStep Why = EStep::Goal;
    int Tab = 0, Row = INDEX_NONE; // Of Quest's pages.
};
FStep NextStep(const FJsonObject &Deep);
// Whether the company could break the next seal at this moment, without
// whoever is booked for something else, and would gain nothing by waiting.
bool Reaches(const FJsonObject &Deep, const FDeepBooked &Booked = {});
// Whether an order would take the people or the marks away that the next seal needs before it ends.
bool Spoils(const FJsonObject &Deep, const FDeepBooked &Booked, const FDeepErrands::FOrder &Next, int Duration);
// The strongest squad that could leave at this moment, without whoever is booked.
TArray<int> Finest(const FJsonObject &Deep, const FDeepBooked &Booked = {}, int *Power = nullptr);
// Whether the guild has the marks and the way for its next rank, without what is booked.
bool Rises(const FJsonObject &Deep, const FDeepBooked &Booked = {});
// One of the five strongest who can be promoted now, as a row of the roster.
int Promotable(const FJsonObject &Deep);
// Whether the report that is read tells of the last seal of all.
bool Crowns(const FJsonObject &Deep);
// Everybody whom the company has lost, the first one first. The open report adds its own.
// Tells one company from another, on this computer.
FString Company(const FJsonObject &World);
TArray<FDeepLost> Memorial(const FJsonObject &Deep);
void Mourn(const FJsonObject &Deep);
// Quest's own order of people changes whenever somebody is hired. This is the
// order in which they joined, as places in that list.
TArray<int> Standing(const List &People);
// The model of a person. Whoever is promoted gets better gear and keeps the face.
// The first two faces are women's, the other two are men's.
constexpr const TCHAR *Faces[] = {TEXT("One"), TEXT("Two"), TEXT("Three"), TEXT("Four")};
// Quest's names for women. Its other names are men's.
constexpr const TCHAR *Women[] = {TEXT("Brynn"), TEXT("Cira"), TEXT("Dagna"), TEXT("Elsa"), TEXT("Freya"), TEXT("Groa"), TEXT("Hilde"), TEXT("Isla"),
                                  TEXT("Jora"), TEXT("Kira"), TEXT("Lyra"), TEXT("Maren"), TEXT("Mora"), TEXT("Nessa"), TEXT("Odda"), TEXT("Petra"),
                                  TEXT("Runa"), TEXT("Tilda"), TEXT("Vera"), TEXT("Xena"), TEXT("Yrsa"), TEXT("Zora")};
inline int Face(const FString &Name)
{
    // Quest gives people a new number when they join, so only the name lasts.
    FString Given;
    if (!Name.Split(TEXT(" "), &Given, nullptr))
        Given = Name;
    int Sum = 0;
    for (const TCHAR Letter : Name)
        Sum += Letter;
    bool Woman = false;
    for (const TCHAR *One : Women)
        Woman |= Given == One;
    return (Woman ? 0 : 2) + Sum % 2;
}
inline FString Figure(const FJsonObject &Who)
{
    return TEXT("Merc") + Who.GetStringField(TEXT("archetype")) + Who.GetStringField(TEXT("quality")) + Faces[Face(Who.GetStringField(TEXT("name")))];
}
} // namespace Trials

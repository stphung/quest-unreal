#include "GameplayScore.h"
#include "Meadow.h"
#include "Descent.h"
#include "Components/AudioComponent.h"

namespace QuestAudio
{
namespace
{
// Keep related stretches in one key so a crossing can change the environment
// under the phrase already in progress. Reprises elsewhere can move a semitone.
constexpr float Lower = .9438743f, Higher = 1.0594631f;
const FScore &Landscape(int Zone)
{
    // QuestCore/src/zones/data.rs order. The soundtrack follows the place on
    // camera, never the current kill count, encounter number or subzone.
    static const FScore Zones[] = {
        {TEXT("Meadow"),  TEXT("Stream"),   .86f, .80f},                //  1 Meadow
        {TEXT("Forest"),  TEXT("Wind"),     .83f, .69f, 1.f, .83f},    //  2 Dark Forest
        {TEXT("Summit"),  TEXT("Wind"),     .80f, .94f},                //  3 Mountain Pass
        {TEXT("Ruins"),   TEXT("Cavern"),   .79f, .67f},                //  4 Ancient Ruins
        {TEXT("Cinders"), TEXT("Fire"),     .77f, .84f},                //  5 Volcanic Wastes
        {TEXT("Frost"),   TEXT("Wind"),     .74f, .86f, 1.f, 1.09f},   //  6 Frozen Tundra
        {TEXT("Crystal"), TEXT("Cavern"),   .77f, .62f, 1.f, 1.12f},   //  7 Crystal Caverns
        {TEXT("Depths"),  TEXT("Stream"),   .74f, .72f, 1.f, .76f},    //  8 Sunken Kingdom
        {TEXT("Sky"),     TEXT("Wind"),     .81f, .63f, 1.f, 1.04f},   //  9 Floating Isles
        {TEXT("Citadel"), TEXT("Rain"),     .82f, .77f},                // 10 Storm Citadel
        {TEXT("Sky"),     TEXT("Wind"),     .64f, .84f, Lower, .78f},  // 11 The Expanse

        {TEXT("Rift"),    TEXT("Wind"),     .73f, .78f, 1.f, .89f},    // 12 Splintered Rim
        {TEXT("Rift"),    TEXT("Fire"),     .82f, .72f, 1.f, 1.08f},   // 13 Ember Ravine
        {TEXT("Rift"),    TEXT("Cavern"),   .91f, .87f, 1.f, .79f},    // 14 Heart of the Fault
        {TEXT("Crystal"), TEXT("Wind"),     .72f, .62f, Higher, 1.1f}, // 15 Shard Fields
        {TEXT("Crystal"), TEXT("Cavern"),   .82f, .54f, Higher, 1.2f}, // 16 Refraction Steps
        {TEXT("Crystal"), TEXT("Fire"),     .89f, .55f, Higher, .82f}, // 17 Hall of Second Suns
        {TEXT("Cinders"), TEXT("Wind"),     .75f, .88f, Lower, .92f},  // 18 Ashen Verge
        {TEXT("Cinders"), TEXT("Fire"),     .84f, .82f, Lower, .86f},  // 19 Throat of the World
        {TEXT("Cinders"), TEXT("Cavern"),   .72f, .95f, Lower, .74f},  // 20 The Black Mouth
        {TEXT("Hall"),    TEXT("Stream"),   .74f, .68f, 1.f, .82f},    // 21 Sunken Processional
        {TEXT("Hall"),    TEXT("Cavern"),   .67f, .56f, 1.f, 1.03f},   // 22 The Pale Archive
        {TEXT("Hall"),    TEXT("Cavern"),   .86f, .83f, 1.f, .77f},    // 23 The Hollow Throne
        {TEXT("Tide"),    TEXT("Stream"),   .71f, .57f, 1.f, .7f},     // 24 The Stillborn Sea
        {TEXT("Tide"),    TEXT("Cavern"),   .78f, .79f, 1.f, .85f},    // 25 Resonance Fault
        {TEXT("Tide"),    TEXT("Wind"),     .85f, .93f, 1.f, 1.16f},   // 26 The Wailing Reach
        {TEXT("Depths"),  TEXT("Cavern"),   .72f, .72f, Lower, .9f},   // 27 The Scar Root
        {TEXT("Depths"),  TEXT("Wind"),     .57f, .66f, Lower, .72f},  // 28 Echoing Abyss
        {NAME_None,       TEXT("Cavern"),   0.f,  .23f, 1.f, .71f},    // 29 Threshold of Silence
        {TEXT("Origin"),  TEXT("Cavern"),   .88f, .87f, Lower, .84f},  // 30 The Origin Wound

        {TEXT("Thread"),  TEXT("Wind"),     .67f, .74f},                // 31 Threadbare Wastes
        {TEXT("Thread"),  TEXT("Workshop"), .75f, .58f, 1.f, .84f},    // 32 Spindle Hollow
        {TEXT("Thread"),  TEXT("Wind"),     .81f, .58f, 1.f, 1.13f},   // 33 The Weft Expanse
        {TEXT("Thread"),  TEXT("Workshop"), .88f, .73f, 1.f, 1.05f},   // 34 Heart of the Thread Wilds
        {TEXT("Forge"),   TEXT("Wind"),     .71f, .67f, 1.f, .96f},    // 35 Loom's Edge
        {TEXT("Forge"),   TEXT("Workshop"), .77f, .72f, 1.f, 1.14f},   // 36 Shuttle Run
        {TEXT("Forge"),   TEXT("Cavern"),   .84f, .60f, 1.f, 1.06f},   // 37 The Pattern Gate
        {TEXT("Forge"),   TEXT("Workshop"), .90f, .78f, 1.f, .93f},    // 38 Heart of the Woven Frontier
        {TEXT("Rift"),    TEXT("Wind"),     .73f, .71f, Lower, .85f},  // 39 Frayed Reaches
        {TEXT("Rift"),    TEXT("Workshop"), .64f, .66f, Lower, .78f},  // 40 The Loose Ends
        {TEXT("Rift"),    TEXT("Cavern"),   .81f, .76f, Lower, .92f},  // 41 Tangle of Fates
        {TEXT("Rift"),    TEXT("Wind"),     .89f, .85f, Lower, 1.06f}, // 42 Heart of the Unraveling
        {TEXT("Stars"),   TEXT("Cavern"),   .73f, .59f, 1.f, 1.18f},   // 43 The Blueprint Halls
        {TEXT("Stars"),   TEXT("Workshop"), .80f, .66f, 1.f, .89f},    // 44 Architect's Loom
        {TEXT("Stars"),   TEXT("Wind"),     .84f, .56f, 1.f, 1.18f},   // 45 Tapestry of Stars
        {TEXT("Stars"),   TEXT("Cavern"),   .92f, .75f, 1.f, .94f},    // 46 Heart of the Grand Design
        {TEXT("Thread"),  TEXT("Workshop"), .68f, .82f, Lower, .79f},  // 47 The Last Shuttle
        {TEXT("Thread"),  TEXT("Wind"),     .61f, .69f, Lower, .75f},  // 48 Reality's Seam
        {TEXT("Origin"),  TEXT("Workshop"), .80f, .70f},                // 49 The World Loom
        {TEXT("Origin"),  TEXT("Cavern"),   .93f, .54f, 1.f, .72f},    // 50 The Origin Thread
    };
    static_assert(UE_ARRAY_COUNT(Zones) == 50);
    static const FScore Quiet;
    return Zone > 0 && Zone <= int32(UE_ARRAY_COUNT(Zones)) ? Zones[Zone - 1] : Quiet;
}

enum class EVisit
{
    Road, Roster, Haven, Forge, Camp, Deep, Loom, Storm, Board, Flight, Shrine, Arrival, Film
};

EVisit DeepDestination(const FDeepSight &Sight)
{
    // On the way back from a guild promotion the camera starts at the
    // fire even when the player has a cavern selected. Start one ambience.
    return Sight.HeadingToCamp ? EVisit::Camp : EVisit::Deep;
}

FScore Route(EVisit Visit, FIntVector Place, bool Boss)
{
    // Detours take precedence over an unrelated battle still advancing in
    // the background. On return follow the destination that actually won.
    switch (Visit)
    {
    case EVisit::Film:    return {NAME_None, NAME_None, 0.f, 0.f, 1.f, 1.f, true};
    case EVisit::Arrival: return {};
    case EVisit::Roster:  return {TEXT("Meadow"), TEXT("Stream"), .63f, .53f};
    case EVisit::Haven:   return {TEXT("Forest"), TEXT("Fire"), .62f, .66f};
    case EVisit::Forge:   return {TEXT("Forge"), TEXT("Fire"), .70f, .78f};
    case EVisit::Camp:    return {TEXT("Depths"), TEXT("Fire"), .60f, .72f};
    case EVisit::Deep:    return {TEXT("Depths"), TEXT("Cavern"), .64f, .80f};
    case EVisit::Loom:    return {TEXT("Thread"), TEXT("Workshop"), .67f, .65f};
    case EVisit::Storm:   return {TEXT("Tide"), TEXT("Rain"), .73f, .76f};
    case EVisit::Board:   return {TEXT("Thread"), TEXT("Workshop"), .42f, .32f};
    case EVisit::Flight:  return {TEXT("Sky"), TEXT("Wind"), .46f, .43f};
    case EVisit::Shrine:  return {TEXT("Ruins"), TEXT("Cavern"), .43f, .38f};
    case EVisit::Road:    break;
    }
    if (Place.Z == 2)
        return {TEXT("Ruins"), TEXT("Cavern"), .68f, .79f, Lower, .88f};
    FScore Here = Landscape(Place.X);
    if (Place.Z == 1)
    {
        // Keep the musical phrase, leaving the line and the water in front.
        Here.MusicGain *= .5f;
        Here.Ambience = TEXT("Stream");
        Here.AmbienceGain = .83f;
        Here.AmbiencePitch = 1.f;
    }
    else if (Boss && !Here.Music.IsNone())
    {
        Here.Music = TEXT("Citadel");
        Here.MusicGain = .96f;
        Here.MusicPitch = 1.f;
        Here.AmbienceGain *= .73f;
    }
    return Here;
}
} // namespace
} // namespace QuestAudio

QuestAudio::FScore AMeadowHUD::GameplayScore() const
{
    using namespace QuestAudio;
    const FDeepSight *Sight = DeepSight();
    // Theater can release the film while its last chord is still fading.
    // Descent owns its own scenes without a Theater film.
    const auto CurrentVisit = [&]() {
        if (Film || (IsValid(FilmSound.Get()) && FilmSound->IsPlaying()) || (Sight && Sight->Playing))
            return EVisit::Film;
        if (AtRoster)
            return EVisit::Roster;
        if (Sight)
            return DeepDestination(*Sight);
        if (AtHome)
            return EVisit::Haven;
        if (AtForge)
            return EVisit::Forge;
        if (HuntStage >= 0)
            return EVisit::Storm;
        if (InFlight)
            return EVisit::Flight;
        if (ShrineMotion.Open)
            return EVisit::Shrine;
        if (BoardCoversWorld())
            return EVisit::Board;
        const Trials::View *Panel = nullptr;
        if (ShownFrame && ShownFrame->TryGetObjectField(TEXT("panel"), Panel) && (*Panel)->HasTypedField<EJson::Object>(TEXT("loom")))
            return EVisit::Loom;
        if (GateGuard.Coming)
            return EVisit::Arrival;
        return EVisit::Road;
    };
    // Use the same cut as Journey.cpp, including early reversals. The live
    // welcome sound has priority over both beds for its actual playback.
    auto Result = Route(CurrentVisit(), OnLocation ? LastScene : FromScene, OnLocation ? FacingBoss : LeftBoss);
    if (GameMenu.IsOpen() || Sheet || ReelsOpen)
    {
        Result.MusicGain *= .62f;
        Result.AmbienceGain *= .55f;
    }
    return Result;
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestScoreTest, "Quest.Audio.Score",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestScoreTest::RunTest(const FString &Parameters)
{
    using namespace QuestAudio;
    TSet<FName> Themes;
    for (int Zone = 1; Zone <= 50; ++Zone)
    {
        const auto Field = Route(EVisit::Road, {Zone, 1, 0}, false);
        const auto Next = Route(EVisit::Road, {Zone, 2, 0}, false);
        TestEqual(TEXT("Only the Threshold has no score"), Field.Music.IsNone(), Zone == 29);
        TestEqual(TEXT("Subzones keep their phrase"), Next.Music, Field.Music);
        TestFalse(TEXT("Every zone has room tone"), Field.Ambience.IsNone());
        TestTrue(TEXT("Zone balance"), Field.MusicGain >= 0.f && Field.MusicGain <= 1.f &&
                                     Field.AmbienceGain > 0.f && Field.AmbienceGain <= 1.f);
        if (!Field.Music.IsNone())
            Themes.Add(Field.Music);
    }
    TestEqual(TEXT("Regional themes"), Themes.Num(), 17);
    TestTrue(TEXT("Unknown land stays quiet"), Landscape(51).Music.IsNone() && Landscape(0).Ambience.IsNone());
    const FIntVector Field(2, 1, 0);
    const auto Forest = Route(EVisit::Road, Field, false);
    TestTrue(TEXT("Meadow changes at the forest edge"), Landscape(1).Music != Forest.Music);
    const auto Fishing = Route(EVisit::Road, {2, 1, 1}, true);
    TestTrue(TEXT("Fishing leaves room for the bite"), Fishing.Music == Forest.Music && Fishing.MusicGain < Forest.MusicGain);
    TestEqual(TEXT("Dungeon wins over field combat"), Route(EVisit::Road, {2, 1, 2}, true).Music, FName(TEXT("Ruins")));
    TestEqual(TEXT("Boss after arrival"), Route(EVisit::Road, Field, true).Music, FName(TEXT("Citadel")));
    TestTrue(TEXT("Threshold stays unscored through combat"), Route(EVisit::Road, {29, 1, 0}, true).Music.IsNone());
    FDeepSight Sight;
    Sight.Layer = 0;
    Sight.HeadingToCamp = false;
    TestEqual(TEXT("Promotion returns directly to the selected cavern"),
              Route(DeepDestination(Sight), Field, false).Ambience, FName(TEXT("Cavern")));
    Sight.Layer = 3;
    Sight.HeadingToCamp = true;
    TestEqual(TEXT("Recruiting returns directly to the fire"),
              Route(DeepDestination(Sight), Field, false).Ambience, FName(TEXT("Fire")));
    for (const auto Visit : {EVisit::Roster, EVisit::Haven, EVisit::Forge, EVisit::Camp, EVisit::Deep, EVisit::Loom,
                             EVisit::Storm, EVisit::Board, EVisit::Flight, EVisit::Shrine})
    {
        const auto Away = Route(Visit, Field, true);
        TestFalse(TEXT("Hidden battle cannot take the music"), Away.Music.IsNone() || Away.Music == TEXT("Citadel"));
    }
    for (const auto Visit : {EVisit::Film, EVisit::Arrival})
    {
        const auto Away = Route(Visit, Field, true);
        TestTrue(TEXT("Yield both beds"), Away.Music.IsNone() && Away.Ambience.IsNone());
        TestEqual(TEXT("Keep arrival cues outside Films"), Away.Cinematic, Visit == EVisit::Film);
    }
    TestEqual(TEXT("Return after docking"), Route(EVisit::Roster, Field, true).Music, Landscape(1).Music);
    return true;
}
#endif

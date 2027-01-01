//! The words that Unreal compares, such as a phase or the kind of a board.
//!
//! The type of these fields never changes, so only the words show a rename.
//! Each list is exhaustive. An upstream change to one of the enums stops the
//! build here, and a word outside its list fails the test that renders it.
use quest::{
    challenges::{menu::ChallengeType, morris::types::MorrisPhase},
    deep::{
        types::{Infrastructure, MercArchetype, MissionType},
        MercQuality,
    },
    dungeon::types::{RoomState, RoomType},
    enemy_sprites::SpriteArchetype,
    enhancement::types::SoulforgePhase,
    fishing::types::FishingPhase,
    haven::HavenRoomId,
    stormglass::types::ExchangePhase,
};

use std::sync::LazyLock;

type Words = &'static [&'static str];

macro_rules! variants {
    ($($list:ident: $type:ty { $($name:ident)* })*) => {$(
        const $list: Words = {
            type Listed = $type;
            const EXHAUSTIVE: fn(&Listed) = |value| match value {
                $(Listed::$name { .. } => (),)*
            };
            let _ = EXHAUSTIVE;
            &[$(stringify!($name)),*]
        };
    )*};
}
variants! {
    CREATURE: SpriteArchetype {
        Insect Quadruped Serpent Humanoid Avian Elemental Titan Horror Undead Aquatic Plant
        Fractured Molten Crystalline Mirrored Abyssal Devouring Regal Automaton Spectral Resonant
        Primordial Fossilized
    }
    EXCHANGE: ExchangePhase {
        Menu InvokeTrialConfirm InvokeTrialRolling InvokeTrial InvokeTrialForfeitConfirm
        ChronoSurge SigilsList SigilUnlockConfirm SigilEtchConfirm SigilRerollConfirm SigilRolling
        SigilPick SigilForfeitConfirm SigilResult StormLureConfirm
    }
    FISHING: FishingPhase { Casting Waiting Reeling }
    FORGE: SoulforgePhase { Menu Confirming Hammering ResultSuccess ResultFailure Cancelled }
    HAVEN_ROOM: HavenRoomId {
        Hearthstone Armory TrainingYard TrophyHall Watchtower AlchemyLab WarRoom Bedroom Garden
        Library FishingDock Workshop Vault StormForge
    }
    GRADE: MercQuality { Common Uncommon Rare Elite }
    MERC: MercArchetype { Vanguard Scout Arcanist Medic Saboteur }
    MORRIS: MorrisPhase { Placing Moving }
    ROOM: RoomType { Entrance Combat Treasure Elite Boss }
    ROOM_STATE: RoomState { Hidden Revealed Current Cleared }
    TRIAL: ChallengeType {
        Chess FlappyBird RunicShift Jezzball Morris Gomoku Minesweeper Rune Go Snake Sudoku
        ShardFusion RunicLights VaultWarden
    }
}
/// Sent when the field does not apply, as with no enemy in sight.
const NONE: Words = &[""];

/// Every word a field can hold, or nothing for ordinary text. `path` names a
/// position only in rows that mix several kinds, as in `dungeon.rooms[][3]`.
pub fn of(path: &str) -> Option<Vec<&'static str>> {
    // Replay asks about every string in every frame, including ordinary text.
    // Only the Deep needs these lists, which are constant for the whole run.
    static MISSIONS: LazyLock<[&str; 6]> = LazyLock::new(|| {
        [
            MissionType::SupplyRun,
            MissionType::Recon,
            MissionType::Expedition,
            MissionType::Breakthrough,
            MissionType::GatewayExpedition,
            MissionType::Construction(Infrastructure::ALL[0]),
        ]
        .map(crate::deep_view::MISSION_CODE)
    });
    static BUILDINGS: LazyLock<Vec<&str>> = LazyLock::new(|| {
        Infrastructure::ALL
            .iter()
            .map(|i| i.display_name())
            .collect()
    });
    let lists: &[&[&'static str]] = match path {
        "activity" => &[&["Exploring", "Fishing", "Recovering"]],
        "archetype" => &[CREATURE, NONE],
        "debug.rows[].kind" => &[&["do", "go", "head", "pick", "set", "switch"]],
        "dungeon.room" => &[ROOM, NONE],
        "dungeon.rooms[][2]" => &[ROOM_STATE],
        "dungeon.rooms[][3]" => &[ROOM, &["Unknown"]],
        "figure" | "panel.lobby.figure" | "panel.lobby.heroes[].figure" => &[&["female", "male"]],
        "fish.phase" => &[FISHING],
        "journal.era" => &[&["Expanse", "Fracture", "Loom"]],
        "moments.card" => &[crate::moments::NAMES, NONE],
        "moments.earned[]" | "moments.told[][1]" => &[crate::moments::NAMES],
        "panel.board.offers[].kind" | "receipt.kind" => &[TRIAL],
        "panel.board.motion" => &[&["Clear", "Fall", "Rise", "Swap"], NONE],
        "panel.board.outcome" => &[&["Draw", "Loss", "Win"], NONE],
        "panel.board.phase" => &[MORRIS],
        "panel.decision.mode" => &[&[
            "AchievementUnlocked",
            "AscensionConfirm",
            "BrowserLink",
            "BugReport",
            "DeepDiscovery",
            "FractureRegionUnlock",
            "HavenDiscovery",
            "LeviathanCatchMiss",
            "LeviathanEncounter",
            "LoomDiscovery",
            "OfflineWelcome",
            "PatternMilestoneUnlock",
            "PrestigeConfirm",
            "QuitConfirm",
            "SoulforgeDiscovery",
            "StormglassDiscovery",
        ]],
        "panel.deep.mode" => &[&["Active", "Deploy", "Layers", "Recruit", "Roster", "Squad"]],
        "panel.exchange.items[].trialKind" => &[TRIAL],
        "panel.exchange.phase" => &[EXCHANGE, &["Summary", "Surge"]],
        "panel.exchange.transition.kind" => &[&["push", "wipe"]],
        "panel.forge.phase" => &[FORGE],
        "panel.haven.phase" => &[&["Build", "Forge", "Tree", "Vault", "VaultConfirm"]],
        "panel.haven.rooms[].id" => &[HAVEN_ROOM],
        "panel.lobby.page" => &[&["create", "delete", "heroes", "rename"]],
        "panel.loom.mode" => &[&[
            "blocked",
            "confirm",
            "demolish",
            "eternal",
            "extractor",
            "idle",
            "pattern",
            "recipe",
            "shuttle",
            "sourceA",
            "sourceB",
        ]],
        "panel.loom.nodes[].highlight" => &[&["A", "B", "dimA", "dimB"], NONE],
        "panel.loom.nodes[].kind" => &[&["extractor", "pattern", "shuttle"]],
        "receipt.outcome" => &[&["Draw", "Loss", "Win"]],
        // The people and jobs of The Deep that Unreal builds. A class and a
        // grade name a model. The lost are never sent, so they have no status.
        "panel.deep.world.goal.kind" => &[&["BRK", "GAT"]],
        "panel.deep.world.missions[].kind" | "panel.deep.world.orders[].kind" => &[&*MISSIONS],
        "panel.deep.world.missions[].build" | "panel.deep.world.orders[].build" => {
            &[&BUILDINGS, NONE]
        }
        "panel.deep.world.mercs[].archetype" | "panel.deep.world.recruits[].archetype" => &[MERC],
        "panel.deep.world.mercs[].quality" | "panel.deep.world.recruits[].quality" => &[GRADE],
        "panel.deep.world.mercs[].status" => &[&["Deployed", "Injured", "Ready"]],
        "panel.deep.world.recruits[].status" => &[&["Ready"]],
        // Rows, details and dialogs of The Deep share one card.
        deep if deep.starts_with("panel.deep.") && deep.ends_with(".archetype") => &[MERC, NONE],
        deep if deep.starts_with("panel.deep.") && deep.ends_with(".kind") => &[
            &*MISSIONS,
            &["Choice", "Event", "Help", "Layer", "Merc", "Promotion"],
            &["PromotionUnavailable", "Report"],
            NONE,
        ],
        _ => return None,
    };
    Some(lists.concat())
}

//! Compile the same source modules as the Quest binary, exposing its input,
//! overlay and event dispatch for use by the Unreal bridge.
pub use chess_engine;
pub use ratatui;
#[path = "../../../QuestCore/src/achievements/mod.rs"]
pub mod achievements;
#[path = "../../../QuestCore/src/ascension/mod.rs"]
pub mod ascension;
#[path = "../../../QuestCore/src/challenges/mod.rs"]
pub mod challenges;
#[path = "../../../QuestCore/src/character/mod.rs"]
pub mod character;
#[path = "../../../QuestCore/src/combat/mod.rs"]
pub mod combat;
#[path = "../../../QuestCore/src/core/mod.rs"]
mod quest_core;
pub mod save_file;
pub mod core {
    pub use crate::quest_core::*;
    pub use crate::save_file;

    /// Quest's account stores all resolve their paths here. Keep the override
    /// local to a single call on the owning Unreal world’s game thread.
    /// In particular, never mutate process-wide environment variables to
    /// switch accounts, or allow a read from the original CLI save.
    pub mod paths {
        pub use crate::quest_core::paths::QUEST_DIR_ENV;
        use std::{
            cell::RefCell,
            io,
            path::{Path, PathBuf},
        };

        thread_local! {
            static DIRECTORY: RefCell<Option<PathBuf>> = const { RefCell::new(None) };
        }

        pub fn get_quest_dir() -> io::Result<PathBuf> {
            DIRECTORY.with(|current| match current.borrow().as_ref() {
                Some(dir) => Ok(dir.clone()),
                None => crate::quest_core::paths::get_quest_dir(),
            })
        }

        pub fn with_staged_save_dir<T>(path: &Path, callback: impl FnOnce() -> T) -> T {
            super::save_file::staged(path, || with_save_dir(path, callback))
        }

        pub fn with_save_dir<T>(path: &Path, callback: impl FnOnce() -> T) -> T {
            struct Restore(Option<PathBuf>);
            impl Drop for Restore {
                fn drop(&mut self) {
                    DIRECTORY.set(self.0.take());
                }
            }
            let _restore = Restore(DIRECTORY.replace(Some(path.to_owned())));
            callback()
        }
    }
}
#[path = "../../../QuestCore/src/deep/mod.rs"]
pub mod deep;
#[path = "../../../QuestCore/src/dungeon/mod.rs"]
pub mod dungeon;
#[path = "../../../QuestCore/src/enhancement/mod.rs"]
pub mod enhancement;
#[path = "../../../QuestCore/src/fishing/mod.rs"]
pub mod fishing;
#[path = "../../../QuestCore/src/fixtures.rs"]
pub mod fixtures;
#[path = "../../../QuestCore/src/god_items/mod.rs"]
pub mod god_items;
#[path = "../../../QuestCore/src/haven/mod.rs"]
pub mod haven;
#[path = "../../../QuestCore/src/history/mod.rs"]
pub mod history;
#[path = "../../../QuestCore/src/input/mod.rs"]
pub mod input;
#[path = "../../../QuestCore/src/items/mod.rs"]
pub mod items;
#[path = "../../../QuestCore/src/loom/mod.rs"]
pub mod loom;
#[path = "../../../QuestCore/src/main_helpers/mod.rs"]
pub mod main_helpers;
#[path = "../../../QuestCore/src/power_cores/mod.rs"]
pub mod power_cores;
#[path = "../../../QuestCore/src/stormglass/mod.rs"]
pub mod stormglass;
#[path = "../../../QuestCore/src/tick_events.rs"]
pub mod tick_events;
#[path = "../../../QuestCore/src/ui/mod.rs"]
pub mod ui;
#[path = "../../../QuestCore/src/utils/mod.rs"]
pub mod utils;
#[path = "../../../QuestCore/src/vessel/mod.rs"]
pub mod vessel;
#[path = "../../../QuestCore/src/zones/mod.rs"]
pub mod zones;

// Re-export commonly used types at crate root for convenience
pub use achievements::{AchievementCategory, AchievementId, Achievements};
pub use challenges::{
    ActiveMinigame, ChessDifficulty, ChessGame, ChessResult, FlappyBirdDifficulty, FlappyBirdGame,
    FlappyBirdResult, GoDifficulty, GoGame, GoResult, GomokuDifficulty, GomokuGame, GomokuResult,
    JezzballDifficulty, JezzballGame, JezzballResult, MinesweeperDifficulty, MinesweeperGame,
    MinesweeperResult, MorrisDifficulty, MorrisGame, MorrisPhase, MorrisResult, RuneDifficulty,
    RuneGame, RuneResult, RunicShiftDifficulty, RunicShiftGame, RunicShiftResult, SudokuDifficulty,
    SudokuGame, SudokuResult,
};
pub use character::{Attributes, DerivedStats, PrestigeTier};
pub use combat::{CombatState, Enemy};
pub use core::{GameState, TickEvent, TickResult, TICK_INTERVAL_MS};
pub use dungeon::{Dungeon, Room, RoomType};
pub use enhancement::EnhancementProgress;
pub use fishing::{FishRarity, FishingSession};
pub use haven::{Haven, HavenBonusType, HavenBonuses, HavenRoomId};
pub use items::{Equipment, EquipmentSlot, Item, Rarity};

// The terminal's sprite selector supplies the original monster archetype.
#[path = "../../../QuestCore/src/ui/enemy_sprite_data.rs"]
mod enemy_sprite_data;
#[path = "../../../QuestCore/src/ui/enemy_sprites.rs"]
pub mod enemy_sprites;
#[path = "../../../QuestCore/src/ui/fracture_sprites_1.rs"]
mod fracture_sprites_1;
#[path = "../../../QuestCore/src/ui/fracture_sprites_2.rs"]
mod fracture_sprites_2;

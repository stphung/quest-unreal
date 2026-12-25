//! Named moments that a tester can come back to, on this or a later day.
//!
//! A point is an ordinary Quest save in a folder beside the test account, so
//! Quest's own code writes and reads it.
use super::Session;
use quest::{
    character::manager::CharacterManager, chrono::Utc, core::paths::with_save_dir,
    main_helpers::persistence::save_files,
};
use serde_json::{json, Value};
use std::{
    fs,
    path::{Path, PathBuf},
};

const CARD: &str = "point.txt";
const LISTED: usize = 12;

#[derive(Clone)]
pub(super) struct Point {
    pub name: String,
    pub label: String,
    pub when: String,
    at: i64,
}

#[derive(Default)]
pub(super) struct Shelf {
    root: Option<PathBuf>,
    pub list: Vec<Point>,
}

impl Shelf {
    pub fn beside(saves: &Path) -> Self {
        let mut shelf = Self {
            root: saves.parent().map(|dir| dir.join("Points")),
            list: Vec::new(),
        };
        shelf.read();
        shelf
    }

    fn read(&mut self) {
        let Some(entries) = self.root.as_ref().and_then(|root| fs::read_dir(root).ok()) else {
            return;
        };
        self.list = entries
            .filter_map(|entry| {
                let entry = entry.ok()?;
                let card = fs::read_to_string(entry.path().join(CARD)).ok()?;
                let card: Value = serde_json::from_str(&card).ok()?;
                Some(Point {
                    name: entry.file_name().into_string().ok()?,
                    label: card["label"].as_str()?.into(),
                    when: card["when"].as_str()?.into(),
                    at: card["at"].as_i64()?,
                })
            })
            .collect();
        self.list.sort_by_key(|point| std::cmp::Reverse(point.at));
        self.list.truncate(LISTED);
    }
}

impl Session {
    pub(super) fn save_point(&mut self) -> Result<String, String> {
        let Some(root) = self.debug.points.root.clone() else {
            return Err("There is no folder to keep this in".into());
        };
        let hero = &self.state;
        let zone = &hero.zone_progression;
        let label = format!(
            "Zone {}-{}, level {}, prestige {}",
            zone.current_zone_id, zone.current_subzone_id, hero.character_level, hero.prestige_rank
        );
        let now = quest::chrono::Local::now();
        let name = now.format("%Y%m%d-%H%M%S%3f").to_string();
        let dir = root.join(&name);
        let failed = |e: std::io::Error| format!("Could not keep this moment: {e}");
        fs::create_dir_all(&dir).map_err(failed)?;
        with_save_dir(&dir, || {
            let manager = CharacterManager::new()?;
            save_files(
                &manager,
                &self.state,
                &self.achievements,
                &self.haven,
                &self.enhancement,
                &self.deep,
                &self.loom,
            );
            // save_files reports nothing, so check that a hero came of it.
            manager
                .list_characters()?
                .first()
                .ok_or(std::io::Error::other("nothing was written"))
                .map(|_| ())
        })
        .map_err(failed)?;
        let when = now.format("%b %-d, %-I:%M %p").to_string();
        let card = json!({"label":label, "when":when, "at":now.timestamp_millis()});
        fs::write(dir.join(CARD), card.to_string()).map_err(failed)?;
        self.debug.points.read();
        Ok(format!("Saved this moment: {label}"))
    }

    pub(super) fn load_point(&mut self, index: usize) -> Result<String, String> {
        let shelf = &self.debug.points;
        let point = shelf.list.get(index).ok_or("That moment is gone")?.clone();
        let dir = shelf.root.as_ref().unwrap().join(&point.name);
        let (id, name) = (
            self.state.character_id.clone(),
            self.state.character_name.clone(),
        );
        let loaded = with_save_dir(&dir, || {
            let manager = CharacterManager::new().ok()?;
            let hero = manager.list_characters().ok()?.into_iter().next()?;
            let state = manager.load_character(&hero.filename).ok()?;
            self.load_account();
            Some(state)
        });
        let mut state = loaded.ok_or("That moment could not be read")?;
        // The same hero carries on, so the roster keeps a single card.
        state.character_id = id;
        state.character_name = name;
        let now = Utc::now().timestamp();
        let age = now - point.at / 1000;
        state.last_save_time = now;
        self.state = state;
        self.tick = 0;
        self.close_screens();
        // Missions carry on from where they stood, not from hours later.
        self.rewind(-age.max(0) * 1000);
        self.hush();
        self.settle();
        Ok(format!("Back to {}", point.label))
    }
}

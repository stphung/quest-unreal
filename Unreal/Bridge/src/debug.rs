//! The playtest menu: jump to any point in Act I, change the hero and the
//! account, control time, and undo all of it.
//!
//! None of this is in a build that players get. The module compiles only for
//! the tests and for `./Unreal/play.sh --debug`, which asks for the `playtest`
//! feature. Unreal/Tools/check_session.py fails any other library that has it.
//! Even then it stays off unless `QUEST_DEBUG` is set, and it never runs on the
//! heroes saved beside the project.
//!
//! Rust owns the whole menu, so that a key, a click and `Debug:Do:<row>` from
//! Unreal/Tools/playtest.py do exactly the same thing.
mod acts;
mod jump;
mod points;
mod rows;
#[cfg(test)]
mod tests;
mod time;

use crate::{controls::Screens, Session};
use quest::{
    chrono::Utc, deep::DeepState, loom::LoomState, Achievements, EnhancementProgress, GameState,
    Haven,
};
use rows::{Kind, Row, TABS};
use serde_json::{json, Value};

const PREFIX: &str = "Debug:";
const UNDO_STEPS: usize = 25;

/// Marks a library that has the tools, so that no other may ship with them.
/// Short text would not do. The compiler can turn that into plain numbers.
#[cfg(feature = "playtest")]
#[no_mangle]
pub extern "C" fn quest_playtest_tools() {}

/// Choices that a later action uses.
#[derive(Clone, Copy)]
struct Picks {
    zone: i64,
    rarity: i64,
    item_level: i64,
    dungeon: i64,
    tier: i64,
}

struct Snap {
    label: String,
    state: GameState,
    haven: Haven,
    enhancement: EnhancementProgress,
    deep: DeepState,
    achievements: Achievements,
    loom: LoomState,
    tick: u32,
}

#[derive(Default)]
struct Cheats {
    immortal: bool,
    one_hit: bool,
}

pub(crate) struct Tools {
    on: bool,
    open: bool,
    tab: usize,
    cursor: usize,
    filter: String,
    entry: String,
    note: String,
    undo: Vec<Snap>,
    /// Repeated steps on one row undo together.
    last_edit: String,
    picks: Picks,
    cheats: Cheats,
    clock: time::Clock,
    points: points::Shelf,
}

impl Default for Tools {
    fn default() -> Self {
        Self {
            on: false,
            open: false,
            tab: 0,
            cursor: 0,
            filter: String::new(),
            entry: String::new(),
            note: String::new(),
            undo: Vec::new(),
            last_edit: String::new(),
            picks: Picks {
                zone: 1,
                rarity: 4,
                item_level: 0,
                dungeon: 1,
                tier: 1,
            },
            cheats: Cheats::default(),
            clock: time::Clock::default(),
            points: points::Shelf::default(),
        }
    }
}

impl Tools {
    pub(crate) fn enabled(&self) -> bool {
        self.on
    }

    // The driver and its shelf belong to the test run. Undo, cheats and
    // pending skips belong to the old account.
    pub(crate) fn next_account(&mut self) -> Self {
        Self {
            on: self.on,
            points: std::mem::take(&mut self.points),
            ..Self::default()
        }
    }

    /// Only for an account made for testing.
    pub(crate) fn started() -> Self {
        let given = |name| std::env::var(name).as_deref() == Ok("1");
        let mut tools = Self {
            on: given("QUEST_DEBUG") && !given("QUEST_PERSONAL_SAVE"),
            ..Self::default()
        };
        if let Some(saves) = std::env::var_os("QUEST_DIR").filter(|_| tools.on) {
            tools.points = points::Shelf::beside(saves.as_ref());
        }
        tools
    }
}

impl Session {
    /// True when the key belonged to the menu and the game must not see it.
    pub(crate) fn debug_input(&mut self, key: &str) -> bool {
        if !self.debug.on {
            return key.starts_with(PREFIX);
        }
        if let Some(command) = key.strip_prefix(PREFIX) {
            self.debug_command(command);
            return true;
        }
        if !self.debug.open {
            return false;
        }
        match key {
            "Escape" if !self.debug.entry.is_empty() => self.debug.entry.clear(),
            "Escape" if !self.debug.filter.is_empty() => self.search(String::new()),
            "Escape" => self.debug.open = false,
            "Up" => self.move_cursor(-1),
            "Down" => self.move_cursor(1),
            "Home" => self.debug.cursor = 0,
            "End" => self.move_cursor(isize::MAX),
            "Tab" | "PageDown" => self.turn(1),
            "BackTab" | "PageUp" => self.turn(-1),
            "Left" => self.nudge(self.debug.cursor, -1),
            "Right" => self.nudge(self.debug.cursor, 1),
            "Enter" => self.enter(),
            "SpaceBar" if self.debug.filter.is_empty() => self.enter(),
            "BackSpace" if self.debug.entry.pop().is_none() => {
                let mut filter = self.debug.filter.clone();
                filter.pop();
                self.search(filter);
            }
            _ => {
                let typed = match key {
                    "SpaceBar" => Some(' '),
                    text if text.starts_with("Text:") => text[5..].chars().next(),
                    text if text.len() == 1 => text.chars().next(),
                    _ => None,
                };
                if let Some(c) = typed.filter(|c| c.is_ascii_alphanumeric() || *c == ' ') {
                    self.type_into(c.to_ascii_lowercase());
                }
            }
        }
        true
    }

    fn debug_command(&mut self, command: &str) {
        let (name, rest) = command.split_once(':').unwrap_or((command, ""));
        let (first, second) = rest.split_once(':').unwrap_or((rest, ""));
        let number = |text: &str| text.parse::<isize>().ok();
        match name {
            "Toggle" => {
                self.debug.open = !self.debug.open;
                self.debug.entry.clear();
            }
            "Open" => self.debug.open = true,
            "Close" => self.debug.open = false,
            "Tab" => {
                if let Some(tab) = number(first).filter(|t| (0..TABS.len() as isize).contains(t)) {
                    self.debug.tab = tab as usize;
                    self.search(String::new());
                }
            }
            "Page" => self.turn(number(first).unwrap_or(1)),
            "Row" => {
                if let Some(row) = number(first).filter(|&r| self.row(r as usize).is_some()) {
                    self.debug.cursor = row as usize;
                    self.debug.entry.clear();
                    self.enter();
                }
            }
            "Nudge" => {
                let row = number(first).filter(|&r| self.row(r as usize).is_some());
                if let (Some(row), Some(by)) = (row, number(second)) {
                    self.debug.cursor = row as usize;
                    self.nudge(row as usize, by);
                }
            }
            "Do" => {
                self.debug.note.clear();
                let all = rows::all(self);
                let Some(row) = all.into_iter().find(|row| row.id == first) else {
                    self.debug.note = format!("There is no action named {first}");
                    return;
                };
                match second.parse::<i64>() {
                    Ok(value) if !row.stops.is_empty() => {
                        self.change(&row, value);
                        // One order both chooses the zone and starts there.
                        if row.kind == Kind::Pick {
                            self.press(&row);
                        }
                    }
                    _ => self.press(&row),
                }
            }
            _ => self.debug.note = format!("There is no command named {name}"),
        }
    }

    /// The rows on show, without the headings, which the cursor skips.
    fn shown(&self) -> Vec<Row> {
        if self.debug.filter.is_empty() {
            return rows::tab(self, self.debug.tab);
        }
        let words: Vec<_> = self.debug.filter.split_whitespace().collect();
        let mut found = Vec::new();
        for (index, name) in TABS.iter().enumerate() {
            let matching: Vec<_> = rows::tab(self, index)
                .into_iter()
                .filter(|row| {
                    let text = format!("{name} {} {}", row.label, row.hint).to_lowercase();
                    row.kind != Kind::Head && words.iter().all(|word| text.contains(word))
                })
                .collect();
            if !matching.is_empty() {
                found.push(Row::head(name));
                found.extend(matching);
            }
        }
        found
    }

    fn row(&self, cursor: usize) -> Option<Row> {
        let rows = self.shown().into_iter();
        rows.filter(|row| row.kind != Kind::Head).nth(cursor)
    }

    fn move_cursor(&mut self, by: isize) {
        let rows = self.shown();
        let last = rows.iter().filter(|r| r.kind != Kind::Head).count();
        let last = last.saturating_sub(1) as isize;
        let now = self.debug.cursor as isize;
        // Wrap at the ends, as the game's own lists do.
        self.debug.cursor = match by {
            isize::MAX => last,
            _ if now + by < 0 => last,
            _ if now + by > last => 0,
            _ => now + by,
        } as usize;
        self.debug.entry.clear();
    }

    fn turn(&mut self, by: isize) {
        let count = TABS.len() as isize;
        self.debug.tab = (self.debug.tab as isize + by).rem_euclid(count) as usize;
        self.search(String::new());
    }

    fn search(&mut self, filter: String) {
        self.debug.filter = filter;
        self.debug.entry.clear();
        self.debug.cursor = 0;
    }

    fn type_into(&mut self, c: char) {
        let takes_number = self.debug.filter.is_empty()
            && c.is_ascii_digit()
            && self.row(self.debug.cursor).is_some_and(|row| row.typed);
        if takes_number {
            if self.debug.entry.len() < 9 {
                self.debug.entry.push(c);
            }
        } else if self.debug.filter.len() < 24 {
            let filter = format!("{}{c}", self.debug.filter);
            self.search(filter);
        }
    }

    fn enter(&mut self) {
        let Some(row) = self.row(self.debug.cursor) else {
            return;
        };
        let typed = std::mem::take(&mut self.debug.entry);
        match typed.parse::<i64>() {
            Ok(value) if row.typed => self.change(&row, value),
            _ => self.press(&row),
        }
    }

    /// Left and right move between useful values. Typing reaches the others.
    fn nudge(&mut self, cursor: usize, by: isize) {
        self.debug.entry.clear();
        let Some(row) = self.row(cursor) else {
            return;
        };
        let next = if by < 0 {
            row.stops.iter().rev().find(|&&stop| stop < row.now)
        } else {
            row.stops.iter().find(|&&stop| stop > row.now)
        };
        if row.kind == Kind::Switch {
            self.press(&row);
        } else if let Some(&value) = next {
            self.change(&row, value);
        }
    }

    fn change(&mut self, row: &Row, value: i64) {
        let (Some(&low), Some(&high)) = (row.stops.first(), row.stops.last()) else {
            return;
        };
        self.perform(row, Some(value.clamp(low, high)));
    }

    fn press(&mut self, row: &Row) {
        if row.kind == Kind::Set {
            self.debug.note = "Use left and right, or type a number".into();
        } else {
            self.perform(row, None);
        }
    }

    fn perform(&mut self, row: &Row, value: Option<i64>) {
        if row.hero && !self.debug_hero() {
            self.debug.note = "This needs a hero, and none could be opened".into();
            return;
        }
        self.debug.note.clear();
        let edit = format!("{}{}", row.id, value.is_some());
        let again = value.is_some() && self.debug.last_edit == edit;
        // Choosing where to start has changed nothing yet.
        let undo = row.undo && (row.kind != Kind::Pick || value.is_none());
        let snap = (undo && !again).then(|| self.snap(&row.label));
        let done = match value {
            Some(value) => self.debug_set(&row.id, value),
            None => self.debug_press(&row.id),
        };
        match done {
            Ok(note) => {
                // Another hero, or a card to look at. Anything else, such as
                // landing a fish, leads to moments of the game itself.
                let kind = row.id.split('.').next().unwrap_or_default();
                if ["jump", "undo", "point", "popup"].contains(&kind) {
                    self.moments.forget();
                }
                self.debug.undo.extend(snap);
                let extra = self.debug.undo.len().saturating_sub(UNDO_STEPS);
                self.debug.undo.drain(..extra);
                if !note.is_empty() {
                    self.debug.note = note;
                }
                if undo {
                    self.debug.last_edit = edit;
                    self.save();
                }
                // Whatever was started can be seen only without the page.
                if row.kind == Kind::Go || (row.kind == Kind::Pick && value.is_none()) {
                    self.debug.open = false;
                }
            }
            Err(reason) => {
                // Put back anything that a half finished change touched. The
                // page or board on show stays, because nothing happened.
                if let Some(snap) = snap {
                    self.put_back(snap);
                }
                self.debug.note = reason;
            }
        }
    }

    /// From the roster, open the highlighted hero, or make one.
    fn debug_hero(&mut self) -> bool {
        if self.ui.profiles.lobby.is_none() {
            return true;
        }
        if self.has_game_panel() || self.library.as_ref().is_some_and(|l| l.cursor().is_some()) {
            return false;
        }
        let open = std::mem::take(&mut self.debug.open);
        for _ in 0..3 {
            let Some(lobby) = &self.ui.profiles.lobby else {
                break;
            };
            // Enter can confirm rename or deletion. Only type into a blank
            // creation form and only open a hero from the selector.
            if lobby.blank_creation() {
                for c in "Tester".chars() {
                    self.input(&format!("Text:{c}"));
                }
            } else if !lobby.selecting() {
                break;
            }
            self.input("Enter");
        }
        self.debug.open = open;
        self.ui.profiles.lobby.is_none()
    }

    fn snap(&self, label: &str) -> Snap {
        Snap {
            label: label.into(),
            state: self.state.clone(),
            haven: self.haven.clone(),
            enhancement: self.enhancement.clone(),
            deep: self.deep.clone(),
            achievements: self.achievements.clone(),
            loom: self.loom.clone(),
            tick: self.tick,
        }
    }

    fn put_back(&mut self, snap: Snap) {
        self.state = snap.state;
        self.haven = snap.haven;
        self.enhancement = snap.enhancement;
        self.deep = snap.deep;
        self.achievements = snap.achievements;
        self.loom = snap.loom;
        self.tick = snap.tick;
    }

    fn undo(&mut self) -> Result<String, String> {
        // Another hero may have been opened from the roster since.
        let hero = self.state.character_id.clone();
        let undo = &mut self.debug.undo;
        while undo.last().is_some_and(|s| s.state.character_id != hero) {
            undo.pop();
        }
        let snap = undo.pop().ok_or("There is nothing to undo")?;
        let label = snap.label.clone();
        self.put_back(snap);
        self.state.last_save_time = Utc::now().timestamp();
        self.stop_skip();
        self.close_screens();
        self.settle();
        self.debug.last_edit.clear();
        self.save();
        Ok(format!("Undid: {label}"))
    }

    /// Back to the hero in the world, with no page or popup over it.
    fn close_screens(&mut self) {
        let profiles = std::mem::take(&mut self.ui.profiles);
        self.ui = Screens::new();
        self.ui.profiles = profiles;
        // New screens also start a new wait for the next automatic save. Mark
        // the time, or Quest would take the longer wait for a sleeping computer.
        self.state.last_save_time = Utc::now().timestamp();
        self.state.challenge_menu.close();
        self.state.active_minigame = None;
        self.state.game_over_shown_at = None;
        self.state.chrono_surge_active = false;
        self.debug.clock.promise = None;
        self.encounter = self.encounter.wrapping_add(1);
    }

    /// Bring every value that Quest works out from the others up to date.
    fn settle(&mut self) {
        let hero = &mut self.state;
        hero.bonuses_dirty = true;
        hero.recalculate_prestige_bonuses();
        hero.recalculate_derived_stats(&self.enhancement.levels);
        let patterns = self.loom.persistent.completed_pattern_count();
        hero.cached_fracture_zone_cap = self.deep.persistent.fracture_zone_cap;
        hero.cached_loom_zone_cap = quest::loom::loom_zone_cap_for_patterns(patterns);
        let beaten = self
            .achievements
            .is_unlocked(quest::achievements::AchievementId::StormsEnd);
        quest::zones::sync_account_zone_unlocks(
            &mut hero.zone_progression,
            beaten,
            hero.cached_fracture_zone_cap,
            hero.prestige_rank,
            hero.cached_loom_zone_cap,
            hero.ascension_level,
        );
        hero.consecutive_deaths = 0;
        self.debug.clock.heal = true;
    }

    pub(crate) fn debug_view(&self) -> Value {
        let tools = &self.debug;
        if !tools.on {
            return Value::Null;
        }
        let shown = if tools.open { self.shown() } else { Vec::new() };
        let selected = self.row(tools.cursor).filter(|_| tools.open);
        let rows: Vec<_> = shown
            .iter()
            .map(|row| {
                let adjusts = !row.stops.is_empty();
                json!({"id":row.id, "label":row.label, "value":row.value, "kind":row.kind.word(), "adjusts":adjusts,
                    "less":adjusts && row.stops.first().is_some_and(|&low| low < row.now),
                    "more":adjusts && row.stops.last().is_some_and(|&high| high > row.now)})
            })
            .collect();
        let mut cheats = Vec::new();
        if tools.cheats.immortal {
            cheats.push("Can't die");
        }
        if tools.cheats.one_hit {
            cheats.push("One hit kills");
        }
        json!({
            "open":tools.open, "tabs":TABS, "tab":tools.tab, "rows":rows, "cursor":tools.cursor,
            "hint":selected.map(|row| row.hint).unwrap_or_default(),
            "entry":tools.entry, "filter":tools.filter, "note":tools.note,
            "undo":tools.undo.last().map_or("", |snap| snap.label.as_str()),
            "speed":tools.clock.label(), "skipped":tools.clock.progress(),
            "cheats":cheats.join(", ")
        })
    }
}

//! Fast forward, skip ahead and time away.
//!
//! Every tick is Quest's own. Some of Quest reads the clock on the wall
//! instead: missions, injuries, power cores and the Loom. Before each extra
//! tick, those moments move a tenth of a second into the past, so that the
//! whole game agrees on how much time went by.
use super::Session;
use quest::{
    character::manager::CharacterManager,
    core::clock::{SignedDuration, UtcTime},
    core::paths::get_quest_dir,
    deep::MercStatus,
    input::GameOverlay,
    TickEvent, TICK_INTERVAL_MS,
};
use serde_json::Value;
use std::{fs, time::Instant};

/// The first is a pause. The last is as fast as the computer allows.
pub(super) const SPEEDS: &[(usize, &str)] = &[
    (0, "Paused"),
    (1, "Normal"),
    (2, "2x"),
    (5, "5x"),
    (10, "10x"),
    (25, "25x"),
    (100, "100x"),
    (usize::MAX, "Fastest"),
];
/// How long one frame may spend on extra ticks. Unreal asks ten times a second.
const BUDGET: std::time::Duration = std::time::Duration::from_millis(45);
const SAVE_GAP: std::time::Duration = std::time::Duration::from_secs(5);

struct Skip {
    /// Stop at the next discovery instead of at the end.
    find: bool,
    left: u64,
    total: u64,
    before: Standing,
}

/// What a tester wants to know after a skip.
struct Standing {
    level: u32,
    prestige: u64,
    zone: u32,
    bosses: usize,
    kills: u64,
    popups: u32,
}

pub(super) struct Clock {
    pub speed: usize,
    pub close_popups: bool,
    /// Fill the health bar once the next tick has worked out how long it is.
    pub heal: bool,
    /// The layer that a chapter said the company is about to break.
    pub promise: Option<u32>,
    skip: Option<Skip>,
    /// Part of a second that whole second timestamps have not moved yet.
    owed_ms: i64,
    /// Saves wait while many ticks run at once.
    pub holding: bool,
    owed_save: bool,
    saved: Option<Instant>,
}

impl Default for Clock {
    fn default() -> Self {
        Self {
            speed: 1,
            close_popups: false,
            heal: false,
            promise: None,
            skip: None,
            owed_ms: 0,
            holding: false,
            owed_save: false,
            saved: None,
        }
    }
}

impl Clock {
    pub fn label(&self) -> &'static str {
        SPEEDS[self.speed].1
    }
    /// How much of a skip is done, or nothing when none is running.
    pub fn progress(&self) -> Option<f64> {
        let skip = self.skip.as_ref()?;
        Some(1. - skip.left as f64 / skip.total as f64)
    }
}

/// The player can only read and close these. Anything with a choice stays.
fn popup(overlay: &GameOverlay) -> bool {
    use GameOverlay::*;
    matches!(
        overlay,
        HavenDiscovery
            | SoulforgeDiscovery
            | StormglassDiscovery
            | DeepDiscovery
            | LoomDiscovery
            | FractureRegionUnlock { .. }
            | PatternMilestoneUnlock { .. }
            | AchievementUnlocked { .. }
            | OfflineWelcome { .. }
            | LeviathanEncounter { .. }
            | LeviathanCatchMiss { .. }
    )
}

/// Swings from earlier ticks would all be drawn in one frame.
fn momentary(event: &TickEvent) -> bool {
    use TickEvent::*;
    matches!(
        event,
        PlayerAttack { .. }
            | EnemyAttack { .. }
            | DamageReflected { .. }
            | RegenComplete { .. }
            | PlayerAttackBlocked { .. }
            | FishCaught { .. }
    )
}

impl Session {
    /// The game's part of a frame, at the chosen speed.
    pub(crate) fn play(&mut self) -> Vec<TickEvent> {
        if !self.debug.on {
            return self.tick_game();
        }
        let started = Instant::now();
        let (speed, _) = SPEEDS[self.debug.clock.speed];
        let mut events = Vec::new();
        let mut done = 0_u64;
        self.debug.clock.holding = true;
        loop {
            let skipping = self.debug.clock.skip.is_some();
            let wanted = if skipping { usize::MAX } else { speed };
            if done as usize >= wanted || (done > 0 && started.elapsed() >= BUDGET) {
                break;
            }
            // A blocking popup stops Quest. So does the end of a hero's visit.
            if self.ui.blocking() {
                break;
            }
            if done > 0 || skipping {
                self.rewind(TICK_INTERVAL_MS as i64);
            }
            events.retain(|event| !momentary(event));
            self.cheat();
            events.extend(self.tick_game());
            self.keep_promise();
            self.clear_popups();
            if std::mem::take(&mut self.debug.clock.heal) {
                let fight = &mut self.state.combat_state;
                fight.player_current_hp = fight.player_max_hp;
            }
            done += 1;
            if let Some(skip) = &mut self.debug.clock.skip {
                skip.left -= 1;
                if skip.left == 0 {
                    self.arrive_later();
                }
            }
        }
        let clock = &mut self.debug.clock;
        clock.holding = false;
        let due = clock.saved.is_none_or(|at| at.elapsed() >= SAVE_GAP);
        // At normal speed, keep Quest's own moments for saving.
        if clock.owed_save && (due || done <= 1) {
            clock.owed_save = false;
            clock.saved = Some(Instant::now());
            self.save();
        }
        events
    }

    /// Hundreds of milestones a second would write hundreds of saves.
    pub(crate) fn holds_save(&mut self) -> bool {
        let clock = &mut self.debug.clock;
        clock.owed_save |= clock.holding;
        clock.holding
    }

    /// Popups that stop Quest have to go before a tick, not during it.
    pub(crate) fn clear_popups(&mut self) {
        let clock = &self.debug.clock;
        let find = clock.skip.as_ref().map(|skip| skip.find);
        if find.is_none() && !clock.close_popups {
            return;
        }
        while popup(&self.ui.overlay) {
            let routine = matches!(self.ui.overlay, GameOverlay::AchievementUnlocked { .. });
            if find == Some(true) && !routine {
                self.arrive_later();
                self.debug.open = false;
                return;
            }
            if let Some(skip) = &mut self.debug.clock.skip {
                skip.before.popups += 1;
            }
            self.ui.overlay = self.ui.next_overlay();
        }
    }

    fn cheat(&mut self) {
        let fight = &mut self.state.combat_state;
        if self.debug.cheats.immortal {
            fight.player_current_hp = fight.player_max_hp;
            let limit = (fight.player_max_hp / 10).max(1);
            if let Some(foe) = &mut fight.current_enemy {
                foe.damage = foe.damage.min(limit);
            }
        }
        if self.debug.cheats.one_hit {
            if let Some(foe) = &mut fight.current_enemy {
                foe.current_hp = foe.current_hp.min(1);
            }
        }
    }

    /// Move everything that Quest times by the wall clock into the past.
    pub(super) fn rewind(&mut self, ms: i64) {
        let by = SignedDuration::from_millis(ms);
        let company = &mut self.deep.session;
        for mission in company
            .active_missions
            .iter_mut()
            .chain(&mut company.pending_results)
        {
            mission.started_at -= by;
            mission.ends_at -= by;
            for event in &mut mission.events {
                event.fired_at -= by;
            }
        }
        for merc in company.roster.values_mut() {
            if let MercStatus::Injured { recover_at } = &mut merc.status {
                *recover_at -= by;
            }
        }
        company.recruit_pool.refreshed_at -= by;
        if let Some(at) = &mut company.pool_refreshed_at {
            *at -= by;
        }
        // A skip can start immediately after a jump, before the first tick.
        // Let Quest start a discovered Loom's clock before moving it back.
        if ms > 0 && self.loom.persistent.discovered && self.loom.persistent.advanced_to_ms == 0 {
            quest::loom::advance_to(&mut self.loom, UtcTime::now().as_millis());
        }
        let loom = &mut self.loom.persistent;
        if loom.advanced_to_ms != 0 {
            loom.advanced_to_ms -= ms;
        }
        let clock = &mut self.debug.clock;
        clock.owed_ms += ms;
        let seconds = clock.owed_ms / 1000;
        clock.owed_ms %= 1000;
        if seconds != 0 {
            let kept = &mut self.deep.persistent;
            for at in kept.power_core_last_granted.values_mut() {
                *at -= seconds;
            }
            let at = &mut loom.wr_pr_last_granted_at;
            if *at > 0 {
                *at -= seconds;
            }
        }
    }

    fn standing(&self) -> Standing {
        Standing {
            level: self.state.character_level,
            prestige: self.state.prestige_rank,
            zone: self.state.zone_progression.current_zone_id,
            bosses: self.state.zone_progression.defeated_bosses.len(),
            kills: self.state.session_kills,
            popups: 0,
        }
    }

    pub(super) fn skip(&mut self, seconds: u64, find: bool) -> String {
        let ticks = seconds * 1000 / TICK_INTERVAL_MS;
        self.debug.clock.skip = Some(Skip {
            find,
            left: ticks,
            total: ticks,
            before: self.standing(),
        });
        if find {
            return "Looking for the next discovery".into();
        }
        format!("Playing through {}", span(seconds))
    }

    pub(super) fn stop_skip(&mut self) -> bool {
        self.debug.clock.skip.take().is_some()
    }

    fn arrive_later(&mut self) {
        let Some(skip) = self.debug.clock.skip.take() else {
            return;
        };
        let (old, new) = (skip.before, self.standing());
        let mut facts = vec![several(new.kills.saturating_sub(old.kills), "kill")];
        for (name, before, after) in [
            ("level", u64::from(old.level), u64::from(new.level)),
            ("prestige", old.prestige, new.prestige),
            ("zone", u64::from(old.zone), u64::from(new.zone)),
        ] {
            if before != after {
                facts.push(format!("{name} {before} to {after}"));
            }
        }
        if new.bosses > old.bosses {
            let beaten = several((new.bosses - old.bosses) as u64, "new boss");
            facts.push(format!("{beaten} beaten"));
        }
        if old.popups > 0 {
            facts.push(format!("{} closed", several(old.popups.into(), "popup")));
        }
        let seconds = (skip.total - skip.left) * TICK_INTERVAL_MS / 1000;
        self.debug.note = match seconds {
            0 => String::new(),
            _ => format!("Played {}: {}", span(seconds), facts.join(", ")),
        };
        self.save();
    }

    /// Quit, wait and open the hero again, through Quest's own path.
    pub(super) fn come_back_after(&mut self, seconds: i64) -> Result<String, String> {
        if self.ui.profiles.manager.is_none() {
            return Err("Time away needs a saved hero".into());
        }
        self.rewind(seconds * 1000);
        self.close_screens();
        self.save();
        let name = quest::character::manager::sanitize_name(&self.state.character_name);
        let file = format!("{name}.json");
        // Quest stamps every save with the time now. Date this one back.
        let left = UtcTime::now().as_secs() - seconds;
        let date_back = |manager: &CharacterManager| {
            let path = get_quest_dir().map(|dir| dir.join(&file));
            let edit = || -> Option<()> {
                manager.save_character(&self.state).ok()?;
                let path = path.ok()?;
                let mut hero: Value = serde_json::from_slice(&fs::read(&path).ok()?).ok()?;
                hero["last_save_time"] = left.into();
                fs::write(&path, hero.to_string()).ok()
            };
            edit().is_some()
        };
        let files = self.ui.profiles.files.as_mut();
        let files = files.ok_or("Time away needs a saved hero")?;
        if !files.change(None, std::slice::from_ref(&file), date_back)? {
            return Err("The save could not be dated back".into());
        }
        self.open_profile(&file)
            .ok_or("The hero could not be opened again")?;
        self.settle();
        self.debug.clock.heal = false;
        Ok(format!("Came back after {}", span(seconds as u64)))
    }
}

pub(super) fn span(seconds: u64) -> String {
    let (count, unit) = match seconds {
        0..60 => (seconds, "second"),
        60..3600 => (seconds / 60, "minute"),
        3600..86400 => (seconds / 3600, "hour"),
        _ => (seconds / 86400, "day"),
    };
    several(count, unit)
}

fn several(count: u64, thing: &str) -> String {
    let more = match thing {
        _ if count == 1 => "",
        _ if thing.ends_with('s') => "es",
        _ => "s",
    };
    format!("{count} {thing}{more}")
}

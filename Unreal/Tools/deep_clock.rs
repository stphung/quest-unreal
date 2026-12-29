//! The clock of the Deep playtest. deep_play.py adds these modules to its
//! private copy of the bridge. No library that people play contains them.

// PRESENTATION: becomes quest::playclock.
/// Real time, plus the milliseconds in the file that QUEST_PLAYCLOCK names.
/// Adding to that file skips time.
pub mod playclock {
    use crate::core::clock::UtcTime;
    use std::{
        path::PathBuf,
        sync::atomic::{AtomicI64, Ordering},
        time::{Duration, SystemTime},
    };
    const UNREAD: i64 = i64::MIN;
    static OFFSET: AtomicI64 = AtomicI64::new(UNREAD);

    fn file() -> Option<PathBuf> {
        std::env::var_os("QUEST_PLAYCLOCK").map(PathBuf::from)
    }
    fn read() -> Option<i64> {
        std::fs::read_to_string(file()?).ok()?.trim().parse().ok()
    }
    /// Without a clock of its own this library must not open any save.
    pub fn ready() -> bool {
        read().is_some()
    }
    fn offset() -> i64 {
        match OFFSET.load(Ordering::Relaxed) {
            UNREAD => {
                let first = read().unwrap_or(0);
                OFFSET.store(first, Ordering::Relaxed);
                first
            }
            known => known,
        }
    }
    pub fn system() -> SystemTime {
        let by = Duration::from_millis(offset().unsigned_abs());
        if offset() < 0 {
            SystemTime::now() - by
        } else {
            SystemTime::now() + by
        }
    }
    pub fn utc() -> UtcTime {
        UtcTime::from_system(system()).expect("private time outside Quest's calendar")
    }
    /// Take up what the file says now, and return the whole seconds skipped since
    /// the last call. Time moves only here, so no rule can see it jump halfway.
    pub fn follow() -> i64 {
        let before = offset();
        let now = read().unwrap_or(before);
        OFFSET.store(now, Ordering::Relaxed);
        now.div_euclid(1000) - before.div_euclid(1000)
    }
    pub fn skip(ms: i64) -> std::io::Result<()> {
        let path = file().ok_or(std::io::ErrorKind::NotFound)?;
        let next = path.with_extension("next");
        std::fs::write(&next, (offset() + ms).to_string())?;
        std::fs::rename(next, path)
    }
}

// BRIDGE: becomes the module `skipping` of the bridge.
/// Skips the hours that a mission takes, one event at a time.
///
/// Every mission, recovery and new set of offers still gets a tick at its own
/// moment, in the order in which waiting would bring them.
use super::Session;
use quest::{
    core::clock::{SignedDuration, UtcTime},
    deep::{MercStatus, POOL_REFRESH_INTERVAL_SECS},
    playclock,
};
use serde_json::{json, Value};
use std::cell::Cell;

thread_local! {
    static GOAL: Cell<Option<UtcTime>> = const { Cell::new(None) };
}

impl Session {
    /// What will happen in the Deep without the player, and when.
    fn deep_events(&self) -> Vec<(UtcTime, &'static str)> {
        let deep = &self.deep.session;
        if !self.deep.persistent.discovered {
            return Vec::new();
        }
        let missions = deep.active_missions.iter().map(|m| (m.ends_at, "Mission"));
        let healed = deep.roster.values().filter_map(|m| match m.status {
            MercStatus::Injured { recover_at } => Some((recover_at, "Recovery")),
            _ => None,
        });
        let offers = deep.pool_refreshed_at.map(|at| {
            let next = at + SignedDuration::from_secs(POOL_REFRESH_INTERVAL_SECS);
            (next, "Offers")
        });
        let recruits = deep.recruit_pool.refreshed_at + SignedDuration::from_hours(24);
        missions
            .chain(healed)
            .chain(offers)
            .chain([(recruits, "Recruits")])
            .collect()
    }

    /// The end of the shortest mission. With nothing under way, whatever else
    /// can give the player something to do.
    fn next_event(&self) -> Option<(UtcTime, &'static str)> {
        let all = self.deep_events();
        let first = |mission: bool| {
            let of_kind = all.iter().filter(|(_, k)| (*k == "Mission") == mission);
            of_kind.min_by_key(|(at, _)| *at).copied()
        };
        first(true).or_else(|| first(false))
    }

    /// `PlayClock:next`, `PlayClock:<seconds>`, `PlayClock:sleep` or `PlayClock:discover`.
    pub(super) fn play_clock(&mut self, request: &str) {
        match request {
            "next" => GOAL.set(self.next_event().map(|(at, _)| at)),
            "discover" => {
                self.deep = Default::default();
                quest::deep::complete_discovery(&mut self.deep, &mut rand::rng());
                self.save();
            }
            // As if the lid of the computer had been closed for a night.
            "sleep" => {
                if playclock::skip(8 * 3_600_000).is_ok() {
                    playclock::follow();
                }
            }
            seconds => {
                if let Ok(seconds) = seconds.parse::<u32>() {
                    GOAL.set(Some(playclock::utc() + SignedDuration::from_secs(seconds.into())));
                }
            }
        }
    }

    /// Called before every tick, and before Quest asks how long it was away.
    pub(super) fn follow_clock(&mut self) {
        // A game that is running saves every half minute. After skipped time the
        // last save is as old as it was before, so Quest does not see a sleep.
        self.state.last_save_time += playclock::follow();
        let Some(goal) = GOAL.get() else {
            return;
        };
        // Quest settles the Deep after the hero has finished fishing. The skipped
        // hours hold more than enough time for that.
        for _ in 0..6000 {
            if self.state.active_fishing.is_none() || self.ui.blocking() {
                break;
            }
            self.tick_game();
        }
        let now = playclock::utc();
        let events = self.deep_events();
        // The next tick settles these. Do not run past them.
        if events.iter().any(|(at, _)| *at <= now) {
            return;
        }
        let next = events.iter().map(|(at, _)| *at).min();
        let to = next.map_or(goal, |at| at.min(goal));
        let ahead = to.as_millis() - now.as_millis() + 1;
        if to >= goal {
            GOAL.set(None);
        }
        if ahead > 1 && playclock::skip(ahead).is_ok() {
            self.state.last_save_time += playclock::follow();
        }
    }

    pub(super) fn clock_view(&self) -> Value {
        let now = playclock::utc();
        let skipping = GOAL.get().is_some();
        let next = self
            .next_event()
            .map(|(at, kind)| (kind, (at - now).as_secs().max(0)));
        // For the corner of the screen when a person plays.
        let hint = match next {
            _ if skipping => "Test account    Time flies...".to_string(),
            None => "Test account    Nothing to wait for".to_string(),
            Some((kind, seconds)) => {
                let what = match kind {
                    "Mission" => "the next report",
                    "Recovery" => "the next recovery",
                    "Offers" => "new orders",
                    _ => "new recruits",
                };
                let minutes = (seconds + 59) / 60;
                let (h, m) = (minutes / 60, minutes % 60);
                format!("Test account    Press ] to skip {h} h {m:02} m to {what}")
            }
        };
        let next = next.map(|(kind, seconds)| json!({"kind":kind,"seconds":seconds}));
        json!({"now":now.as_millis(),"skipping":skipping,"next":next,"hint":hint})
    }
}

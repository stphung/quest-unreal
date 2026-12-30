//! The big moments of Act I, which Unreal shows as scenes.
//!
//! A moment is announced once, on the frame where Quest made it happen. Unreal
//! remembers how far it has shown, so a scene may wait for a better time.
//! Nothing here changes the game. Playbill.cpp says who shows each of these names.
use crate::Session;
use quest::{
    achievements::{AchievementId, Achievements},
    input::GameOverlay,
    loom::{loom_zone_cap_for_patterns, PatternMilestone},
    power_cores::ALL_POWER_CORES,
    vessel,
    zones::FractureRegion,
    TickEvent,
};
use serde_json::{json, Value};
use std::sync::OnceLock;

/// After this many seconds a return is a long one.
const LONG_RETURN: i64 = 4 * 3600;

macro_rules! moments {
    ($($name:ident)*) => {
        #[derive(Clone, Copy, PartialEq, Eq, Debug)]
        pub(crate) enum Moment { $($name),* }
        /// In the order that a player meets them.
        const ALL: &[Moment] = &[$(Moment::$name),*];
        #[cfg(test)]
        pub(crate) const NAMES: &[&str] = &[$(stringify!($name)),*];
    };
}
moments! {
    Opening NewRegion ZoneBoss ShortReturn LongReturn FirstPrestige NextPrestige Haven Soulforge
    Stormglass ChronoSurge Leviathan Stormbreaker StormsEnd Deep GuildRank FirstLoss RedFault
    CorePayout MirrorScar BlackMouth HollowThrone WailingReach Gateway FirstAscension AscensionII
    AscensionIII AscensionIV AscensionV AscensionVI AscensionVII AscensionVIII AscensionIX
    AscensionX ThreadWilds WovenFrontier Unraveling GrandDesign FinalWeave LastBoss ActOneEnds
    Departure
}

fn region(r: FractureRegion) -> Moment {
    match r {
        FractureRegion::RedFault => Moment::RedFault,
        FractureRegion::MirrorScar => Moment::MirrorScar,
        FractureRegion::BlackMouth => Moment::BlackMouth,
        FractureRegion::HollowThrone => Moment::HollowThrone,
        FractureRegion::WailingReach => Moment::WailingReach,
        FractureRegion::OriginWound => Moment::Gateway,
    }
}

fn milestone(p: PatternMilestone) -> Moment {
    match p {
        PatternMilestone::ThreadWilds => Moment::ThreadWilds,
        PatternMilestone::WovenFrontier => Moment::WovenFrontier,
        PatternMilestone::TheUnraveling => Moment::Unraveling,
        PatternMilestone::GrandDesign => Moment::GrandDesign,
        PatternMilestone::FinalWeave => Moment::FinalWeave,
    }
}

impl Moment {
    /// The moment that a card of Quest tells of. Layer 30 has two cards.
    fn on(card: &GameOverlay) -> Option<Self> {
        Some(match card {
            GameOverlay::OfflineWelcome { report } if report.elapsed_seconds >= LONG_RETURN => {
                Self::LongReturn
            }
            GameOverlay::OfflineWelcome { .. } => Self::ShortReturn,
            GameOverlay::HavenDiscovery => Self::Haven,
            GameOverlay::SoulforgeDiscovery => Self::Soulforge,
            GameOverlay::StormglassDiscovery => Self::Stormglass,
            GameOverlay::DeepDiscovery => Self::Deep,
            GameOverlay::LoomDiscovery => Self::Gateway,
            GameOverlay::FractureRegionUnlock { region: r } => region(*r),
            GameOverlay::PatternMilestoneUnlock { milestone: p } => milestone(*p),
            _ => return None,
        })
    }

    /// Has this account been through it? Then it can be watched again. What
    /// comes again and again, or belongs to one hero, is not worth looking for.
    fn earned(self, s: &Session) -> bool {
        let honor = |id| s.achievements.is_unlocked(id);
        let layer = |r: FractureRegion| s.deep.persistent.deepest_layer_reached >= r.unlock_layer();
        let woven =
            |p: PatternMilestone| s.loom.persistent.completed_pattern_count() >= p.pattern_count();
        match self {
            Self::Opening
            | Self::NewRegion
            | Self::ZoneBoss
            | Self::ShortReturn
            | Self::LongReturn
            | Self::NextPrestige
            | Self::ChronoSurge
            | Self::GuildRank
            | Self::CorePayout => false,
            Self::FirstPrestige => honor(AchievementId::FirstPrestige),
            Self::Haven => s.haven.discovered,
            Self::Soulforge => s.enhancement.discovered,
            Self::Stormglass => s.state.stormglass_discovered,
            Self::Leviathan => honor(AchievementId::StormLeviathan),
            Self::Stormbreaker => honor(AchievementId::TheStormbreaker),
            Self::StormsEnd => honor(AchievementId::StormsEnd),
            Self::Deep => s.deep.persistent.discovered,
            Self::FirstLoss => s.deep.session.total_mercs_lost > 0,
            Self::RedFault => layer(FractureRegion::RedFault),
            Self::MirrorScar => layer(FractureRegion::MirrorScar),
            Self::BlackMouth => layer(FractureRegion::BlackMouth),
            Self::HollowThrone => layer(FractureRegion::HollowThrone),
            Self::WailingReach => layer(FractureRegion::WailingReach),
            Self::Gateway => s.loom.persistent.discovered,
            Self::FirstAscension => honor(AchievementId::AscensionI),
            Self::AscensionII => honor(AchievementId::AscensionII),
            Self::AscensionIII => honor(AchievementId::AscensionIII),
            Self::AscensionIV => honor(AchievementId::AscensionIV),
            Self::AscensionV => honor(AchievementId::AscensionV),
            Self::AscensionVI => honor(AchievementId::AscensionVI),
            Self::AscensionVII => honor(AchievementId::AscensionVII),
            Self::AscensionVIII => honor(AchievementId::AscensionVIII),
            Self::AscensionIX => honor(AchievementId::AscensionIX),
            Self::AscensionX => honor(AchievementId::AscensionX),
            Self::ThreadWilds => woven(PatternMilestone::ThreadWilds),
            Self::WovenFrontier => woven(PatternMilestone::WovenFrontier),
            Self::Unraveling => woven(PatternMilestone::TheUnraveling),
            Self::GrandDesign => woven(PatternMilestone::GrandDesign),
            Self::FinalWeave => woven(PatternMilestone::FinalWeave),
            Self::LastBoss => s.state.vessel_signal_discovered,
            Self::ActOneEnds | Self::Departure => {
                vessel::can_launch(&s.state, s.loom.persistent.completed_pattern_count())
            }
        }
    }

    /// Quest shows a card for it. Without one, only what it changed tells of it.
    fn carded(self) -> bool {
        matches!(
            self,
            Self::ShortReturn
                | Self::LongReturn
                | Self::Haven
                | Self::Soulforge
                | Self::Stormglass
                | Self::Deep
                | Self::RedFault
                | Self::MirrorScar
                | Self::BlackMouth
                | Self::HollowThrone
                | Self::WailingReach
                | Self::Gateway
                | Self::ThreadWilds
                | Self::WovenFrontier
                | Self::Unraveling
                | Self::GrandDesign
                | Self::FinalWeave
        )
    }

    /// The player pressed a key for it, perhaps in a menu, and is watching.
    fn by_hand(self) -> bool {
        self.ascends()
            || matches!(
                self,
                Self::Opening
                    | Self::FirstPrestige
                    | Self::NextPrestige
                    | Self::Stormbreaker
                    | Self::ChronoSurge
                    | Self::Departure
            )
    }

    fn ascends(self) -> bool {
        matches!(
            self,
            Self::FirstAscension
                | Self::AscensionII
                | Self::AscensionIII
                | Self::AscensionIV
                | Self::AscensionV
                | Self::AscensionVI
                | Self::AscensionVII
                | Self::AscensionVIII
                | Self::AscensionIX
                | Self::AscensionX
        )
    }

    /// The number that a scene may need: a rank, a level, a zone or the seconds
    /// away. A scene can start late, when Quest has already moved on.
    fn fact(self, s: &Session) -> u64 {
        match self {
            Self::FirstPrestige | Self::NextPrestige => s.state.prestige_rank,
            Self::NewRegion | Self::ZoneBoss => s.state.zone_progression.current_zone_id.into(),
            Self::GuildRank => s.deep.persistent.guild_rank.0.into(),
            Self::ShortReturn | Self::LongReturn => match &s.ui.overlay {
                GameOverlay::OfflineWelcome { report } => report.elapsed_seconds.max(0) as u64,
                _ => 0,
            },
            Self::ChronoSurge => s.ui.surge.as_ref().map_or(0, |surge| surge.ticks_total),
            _ if self.ascends() => s.state.ascension_level.into(),
            _ => 0,
        }
    }
}

/// The honor for clearing a zone, asked of Quest once. The lands of the Loom have none.
fn honor(zone: u32) -> Option<AchievementId> {
    static ALL: OnceLock<Vec<Option<AchievementId>>> = OnceLock::new();
    let all = ALL.get_or_init(|| {
        let of = |zone| {
            let mut book = Achievements::default();
            book.on_zone_fully_cleared(zone, None);
            book.unlocked.into_keys().next()
        };
        (0..=50).map(of).collect()
    });
    all.get(zone as usize).copied().flatten()
}

/// How far this account is known to have walked. Quest keeps no such number. A
/// zone that was entered and never cleared may count as new once more.
fn farthest(s: &Session) -> u32 {
    let cleared = (1..=50)
        .rev()
        .find(|zone| honor(*zone).is_some_and(|id| s.achievements.is_unlocked(id)));
    let beaten = s.state.zone_progression.defeated_bosses.last();
    // A pattern is woven with what the lands of the Loom gave, so those before
    // the last to open have been walked.
    let patterns = s.loom.persistent.completed_pattern_count();
    let open = loom_zone_cap_for_patterns(patterns);
    let woven = (0..=patterns)
        .map(loom_zone_cap_for_patterns)
        .filter(|cap| *cap < open)
        .max();
    let known = [cleared, beaten.map(|(zone, _)| *zone), woven];
    known.into_iter().flatten().max().unwrap_or(1)
}

/// What the last frame showed. A change in it is a moment.
struct Seen {
    hero: String,
    earned: Vec<Moment>,
    card: Option<Moment>,
    /// How often this hero has prestiged. Rank alone also grows from a Core.
    resets: u64,
    guild: u8,
    surge: bool,
    /// The zone whose last boss is up, or zero.
    boss: u32,
    zone: u32,
}

#[derive(Clone, Copy)]
struct Told {
    number: u32,
    moment: Moment,
    fact: u64,
}

#[derive(Default)]
pub(crate) struct Watch {
    before: Option<Seen>,
    told: Vec<Told>,
    count: u32,
    farthest: u32,
    /// The playtest tools set this hero up, so the honors prove nothing.
    staged: bool,
}

impl Watch {
    /// The playtest tools changed the hero. That was no moment of the game,
    /// and whatever comes next may be seen again.
    #[cfg(any(test, feature = "playtest"))]
    pub fn forget(&mut self) {
        self.before = None;
        self.told.clear();
        self.farthest = 0;
        self.staged = true;
    }

    /// Only the last of those that come more than once counts.
    fn tell(&mut self, moment: Moment, fact: u64) {
        self.told.retain(|known| known.moment != moment);
        self.count += 1;
        self.told.push(Told {
            number: self.count,
            moment,
            fact,
        });
    }

    fn knows(&self, moment: Moment) -> bool {
        self.told.iter().any(|known| known.moment == moment)
    }
}

impl Session {
    fn seen(&self) -> Seen {
        let z = &self.state.zone_progression;
        let zone = z.current_zone_id;
        // Nothing follows the last part of a zone.
        let last = quest::zones::get_zone(zone)
            .and_then(|all| all.subzones.last())
            .is_some_and(|sub| sub.id == z.current_subzone_id);
        Seen {
            hero: self.state.character_id.clone(),
            earned: ALL.iter().copied().filter(|m| m.earned(self)).collect(),
            card: Moment::on(&self.ui.overlay),
            resets: self.state.total_prestige_count,
            guild: self.deep.persistent.guild_rank.0,
            surge: self.ui.surge.is_some(),
            boss: if last && self.state.is_fighting_subzone_boss() {
                zone
            } else {
                0
            },
            zone,
        }
    }

    /// Nobody has played this hero yet, here or in the terminal.
    fn newborn(&self) -> bool {
        let s = &self.state;
        s.play_time_seconds == 0
            && s.character_level == 1
            && s.character_xp == 0
            && s.total_prestige_count == 0
    }

    pub(crate) fn moments_view(&mut self, events: &[TickEvent]) -> Value {
        // The hero behind the list of heroes is not in play.
        let playing = self.ui.profiles.lobby.is_none();
        let now = self.seen();
        let mut news = Vec::new();
        match &self.moments.before {
            Some(before) if before.hero == now.hero => {
                let fresh = now.earned.iter().filter(|m| {
                    !m.carded() && !before.earned.contains(m) && !self.moments.knows(**m)
                });
                // The player asks for the departure. It never comes by itself.
                news.extend(fresh.copied().filter(|m| *m != Moment::Departure));
                if now.resets > before.resets && !news.contains(&Moment::FirstPrestige) {
                    news.push(Moment::NextPrestige);
                }
                if now.guild > before.guild {
                    news.push(Moment::GuildRank);
                }
                if now.surge && !before.surge {
                    news.push(Moment::ChronoSurge);
                }
                if now.boss > 0 && now.boss != before.boss {
                    news.push(Moment::ZoneBoss);
                }
                if now.zone != before.zone && now.zone > self.moments.farthest {
                    news.push(Moment::NewRegion);
                }
                if let Some(card) = now.card.filter(|card| {
                    // Layer 30 has two cards for one moment.
                    before.card != Some(*card) && (!card.earned(self) || !self.moments.knows(*card))
                }) {
                    news.push(card);
                }
            }
            other => {
                // Somebody else. Their account may be another one too.
                if other.is_some() {
                    self.moments.farthest = 0;
                    self.moments.staged = false;
                }
                self.moments.told.clear();
                if playing && self.newborn() {
                    news.push(Moment::Opening);
                }
                news.extend(now.card);
            }
        }
        for moment in news {
            let fact = moment.fact(self);
            self.moments.tell(moment, fact);
        }
        // Several Cores that pay at once, as after a long sleep, are one moment.
        let paid = events.iter().rev().find_map(|event| match event {
            TickEvent::PowerCoreGranted { core_name } => {
                ALL_POWER_CORES.iter().find(|core| core.name == *core_name)
            }
            _ => None,
        });
        if let Some(core) = paid {
            self.moments
                .tell(Moment::CorePayout, core.required_layer.into());
        }
        let known = if self.moments.staged {
            now.zone
        } else {
            farthest(self).max(now.zone)
        };
        self.moments.farthest = self.moments.farthest.max(known);
        let names = |all: &[Moment]| all.iter().map(|m| format!("{m:?}")).collect::<Vec<_>>();
        let view = json!({
            "card": now.card.map(|m| format!("{m:?}")).unwrap_or_default(),
            "told": self.moments.told.iter()
                .map(|t| json!([t.number, format!("{:?}", t.moment), t.moment.carded(), t.moment.by_hand(), t.fact]))
                .collect::<Vec<_>>(),
            "earned": names(&now.earned),
            "account": self.library.as_ref().map(|l| l.id()).unwrap_or_default(),
        });
        self.moments.before = Some(now);
        view
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use quest::core::offline::OfflineReport;

    /// A hero who has been on the road for a while.
    fn session() -> Session {
        let mut s = Session::new();
        s.state.play_time_seconds = 60;
        s
    }
    fn frame_with(s: &mut Session, events: Vec<TickEvent>) -> Value {
        s.render(events);
        let all: Value = serde_json::from_str(s.frame.to_str().unwrap()).unwrap();
        all["moments"].clone()
    }
    fn frame(s: &mut Session) -> Value {
        frame_with(s, Vec::new())
    }
    fn told(view: &Value) -> Vec<&str> {
        let rows = view["told"].as_array().unwrap();
        rows.iter().map(|row| row[1].as_str().unwrap()).collect()
    }

    #[test]
    fn a_moment_is_told_once_and_stays_earned() {
        let mut s = session();
        assert_eq!(frame(&mut s)["earned"], json!([]));
        s.achievements.unlock(AchievementId::StormLeviathan, None);
        let now = frame(&mut s);
        assert_eq!(now["told"], json!([[1, "Leviathan", false, false, 0]]));
        assert_eq!(now["earned"], json!(["Leviathan"]));
        assert_eq!(frame(&mut s)["told"], now["told"]);
    }

    #[test]
    fn each_hero_brings_down_the_origin_for_themselves() {
        let mut s = session();
        frame(&mut s);
        s.state.vessel_signal_discovered = true;
        let first = frame(&mut s);
        assert_eq!(told(&first), ["LastBoss"]);
        assert_eq!(first["earned"], json!(["LastBoss"]));
        assert_eq!(
            told(&frame(&mut s)),
            ["LastBoss"],
            "a second win is no news"
        );
        // Quest saves the victory with the hero. Another one has it all ahead.
        s.state.character_id = "somebody else".into();
        s.state.vessel_signal_discovered = false;
        let other = frame(&mut s);
        assert_eq!((told(&other).len(), &other["earned"]), (0, &json!([])));
        s.state.vessel_signal_discovered = true;
        assert_eq!(told(&frame(&mut s)), ["LastBoss"]);
    }

    #[test]
    fn layer_thirty_has_two_cards_and_one_moment() {
        let mut s = session();
        frame(&mut s);
        s.loom.persistent.discovered = true;
        s.ui.overlay = GameOverlay::LoomDiscovery;
        assert_eq!(frame(&mut s)["card"], "Gateway");
        s.ui.overlay = GameOverlay::None;
        assert_eq!(frame(&mut s)["card"], "");
        s.ui.overlay = GameOverlay::FractureRegionUnlock {
            region: FractureRegion::OriginWound,
        };
        let now = frame(&mut s);
        assert_eq!(now["card"], "Gateway");
        assert_eq!(now["told"], json!([[1, "Gateway", true, false, 0]]));
    }

    #[test]
    fn an_account_that_arrives_with_its_past_is_told_nothing() {
        let mut s = session();
        frame(&mut s);
        s.state.character_id = "somebody else".into();
        s.achievements.unlock(AchievementId::StormLeviathan, None);
        let now = frame(&mut s);
        assert!(told(&now).is_empty());
        assert_eq!(now["earned"], json!(["Leviathan"]));
    }

    #[test]
    fn a_change_by_the_playtest_tools_is_no_moment() {
        let mut s = session();
        frame(&mut s);
        s.achievements.unlock(AchievementId::AscensionI, None);
        s.moments.forget();
        assert!(told(&frame(&mut s)).is_empty());
    }

    #[test]
    fn only_a_hero_who_never_played_gets_the_opening() {
        let mut s = Session::new();
        assert_eq!(
            frame(&mut s)["told"],
            json!([[1, "Opening", false, true, 0]])
        );
        assert_eq!(told(&frame(&mut s)), ["Opening"]);
        // A second new hero gets one too, and a hero with a past does not.
        s.state.character_id = "second".into();
        assert_eq!(frame(&mut s)["told"][0][0], 2);
        s.state.character_id = "third".into();
        s.state.play_time_seconds = 1;
        assert!(told(&frame(&mut s)).is_empty());
    }

    #[test]
    fn every_later_prestige_is_told_again() {
        let mut s = session();
        frame(&mut s);
        let prestige = |s: &mut Session| {
            s.state.character_level = 10_000;
            quest::character::prestige::perform_prestige(&mut s.state);
            s.achievements.unlock(AchievementId::FirstPrestige, None);
            frame(s)["told"].clone()
        };
        let first = json!([1, "FirstPrestige", false, true, 1]);
        assert_eq!(prestige(&mut s), json!([first]));
        let second = json!([2, "NextPrestige", false, true, 2]);
        assert_eq!(prestige(&mut s), json!([first, second]));
        let third = json!([3, "NextPrestige", false, true, 3]);
        assert_eq!(prestige(&mut s), json!([first, third]));
        // Rank that a Core or the Loom pays out is no prestige.
        s.state.prestige_rank += 5;
        assert_eq!(frame(&mut s)["told"], json!([first, third]));
    }

    #[test]
    fn each_ascension_has_a_name_of_its_own() {
        let mut s = session();
        frame(&mut s);
        for (level, name) in [
            (1, "FirstAscension"),
            (2, "AscensionII"),
            (10, "AscensionX"),
        ] {
            s.state.ascension_level = level;
            s.achievements.on_ascended(level, None);
            let now = frame(&mut s);
            let last = now["told"].as_array().unwrap().last().unwrap();
            assert_eq!(last[1], name);
            assert_eq!(last[3], true);
            assert_eq!(last[4], level);
        }
        let all = ALL.iter().filter(|m| m.ascends()).count();
        assert_eq!(all, 10);
    }

    #[test]
    fn coming_back_is_told_each_time_with_the_seconds_away() {
        let mut s = session();
        frame(&mut s);
        for (number, seconds, name) in [
            (1, 3600, "ShortReturn"),
            (2, 7200, "ShortReturn"),
            (3, LONG_RETURN, "LongReturn"),
        ] {
            let report = OfflineReport {
                elapsed_seconds: seconds,
                ..Default::default()
            };
            s.ui.overlay = GameOverlay::OfflineWelcome { report };
            let now = frame(&mut s);
            assert_eq!(now["card"], name);
            let row = json!([number, name, true, false, seconds]);
            assert_eq!(*now["told"].as_array().unwrap().last().unwrap(), row);
            assert_eq!(frame(&mut s)["told"], now["told"]);
            s.ui.overlay = GameOverlay::None;
            frame(&mut s);
        }
    }

    fn stand(s: &mut Session, zone: u32) -> bool {
        let before = s.moments.count;
        s.state.zone_progression.current_zone_id = zone;
        s.state.zone_progression.current_subzone_id = 1;
        let now = frame(s);
        let fresh = s.moments.count > before;
        if fresh {
            let row = now["told"].as_array().unwrap().last().unwrap().clone();
            assert_eq!((&row[1], &row[4]), (&json!("NewRegion"), &json!(zone)));
        }
        fresh
    }

    #[test]
    fn a_land_is_new_once() {
        let mut s = session();
        assert!(!stand(&mut s, 1), "the hero already stood there");
        s.achievements.on_zone_fully_cleared(1, None);
        assert!(stand(&mut s, 2));
        assert!(!stand(&mut s, 2));
        assert!(!stand(&mut s, 1), "a retreat");
        assert!(!stand(&mut s, 2), "the same land again");
        // A gate held the hero back after clearing it.
        s.achievements.on_zone_fully_cleared(2, None);
        assert!(!stand(&mut s, 1));
        assert!(stand(&mut s, 3), "the gate opened");
    }

    #[test]
    fn a_new_life_walks_through_lands_that_the_account_knows() {
        let mut s = session();
        for zone in 1..=3 {
            s.achievements.on_zone_fully_cleared(zone, None);
        }
        stand(&mut s, 1);
        assert!(!stand(&mut s, 2));
        assert!(!stand(&mut s, 3));
        assert!(stand(&mut s, 4));
    }

    #[test]
    fn quest_says_how_far_an_account_has_walked() {
        let mut s = session();
        assert_eq!(farthest(&s), 1);
        for zone in [10, 11, 14, 30] {
            s.achievements.on_zone_fully_cleared(zone, None);
            assert_eq!(farthest(&s), zone);
        }
        quest::loom::complete_discovery(&mut s.loom);
        for pattern in s.loom.persistent.patterns.iter_mut().take(8) {
            pattern.completed = true;
        }
        assert_eq!(farthest(&s), 34);
        // The hero stopped inside a zone that has no honor yet.
        s.state.zone_progression.defeated_bosses.insert((36, 1));
        assert_eq!(farthest(&s), 36);
    }

    #[test]
    fn the_last_boss_of_a_zone_is_told_each_time_it_comes() {
        let mut s = session();
        frame(&mut s);
        for zone in quest::zones::get_all_zones() {
            for sub in &zone.subzones {
                let z = &mut s.state.zone_progression;
                (z.current_zone_id, z.current_subzone_id) = (zone.id, sub.id);
                z.fighting_boss = false;
                frame(&mut s);
                let before = s.moments.count;
                s.state.zone_progression.fighting_boss = true;
                let now = frame(&mut s);
                assert_eq!(
                    s.moments.count > before,
                    sub.boss.is_zone_boss,
                    "{}",
                    sub.name
                );
                if sub.boss.is_zone_boss {
                    let row = now["told"].as_array().unwrap().last().unwrap();
                    assert_eq!((&row[1], &row[4]), (&json!("ZoneBoss"), &json!(zone.id)));
                }
            }
        }
    }

    #[test]
    fn cores_that_pay_together_are_one_moment() {
        let mut s = session();
        let pay = |core: usize| TickEvent::PowerCoreGranted {
            core_name: ALL_POWER_CORES[core].name,
        };
        frame(&mut s);
        let one = json!([[1, "CorePayout", false, false, 3]]);
        assert_eq!(frame_with(&mut s, vec![pay(0)])["told"], one);
        assert_eq!(frame(&mut s)["told"], one);
        let now = frame_with(&mut s, vec![pay(0), pay(0), pay(1)]);
        assert_eq!(now["told"], json!([[2, "CorePayout", false, false, 7]]));
    }

    #[test]
    fn the_guild_is_told_of_each_rank_and_of_the_first_loss() {
        let mut s = session();
        frame(&mut s);
        for rank in 2..=3 {
            s.deep.persistent.guild_rank.0 = rank;
            let now = frame(&mut s);
            let row = json!([[rank - 1, "GuildRank", false, false, rank]]);
            assert_eq!(now["told"], row);
        }
        for lost in 1..=2 {
            s.deep.session.total_mercs_lost = lost;
            assert_eq!(told(&frame(&mut s)), ["GuildRank", "FirstLoss"]);
            assert_eq!(s.moments.count, 3);
        }
    }

    #[test]
    fn the_end_of_act_one_is_offered_and_the_departure_waits_to_be_asked() {
        let mut s = session();
        quest::loom::complete_discovery(&mut s.loom);
        for pattern in s.loom.persistent.patterns.iter_mut() {
            pattern.completed = true;
        }
        s.state.ascension_level = vessel::LAUNCH_REQUIRED_ASCENSION;
        s.state.prestige_rank = vessel::LAUNCH_PR_COST - 1;
        s.state.vessel_signal_discovered = true;
        // The last boss is down, but one goal is still open.
        assert!(told(&frame(&mut s)).is_empty());
        s.state.prestige_rank += 1;
        let now = frame(&mut s);
        assert_eq!(told(&now), ["ActOneEnds"]);
        let earned = now["earned"].to_string();
        assert!(earned.contains("Departure"), "{earned}");
        // Rank that is spent and won back does not make it news again.
        s.state.prestige_rank -= 5;
        assert!(!frame(&mut s)["earned"].to_string().contains("ActOneEnds"));
        s.state.prestige_rank += 5;
        assert_eq!(frame(&mut s)["told"], now["told"]);
    }
}

//! The big moments of Act I, which Unreal shows as scenes.
//!
//! A moment is announced once, on the frame where Quest made it happen. Unreal
//! remembers how far it has shown, so a scene may wait for a better time.
//! Nothing here changes the game. Cinema.h lists the scenes by these names.
use crate::Session;
use quest::{
    achievements::{AchievementId, Achievements},
    input::GameOverlay,
    loom::{loom_zone_cap_for_patterns, PatternMilestone},
    zones::FractureRegion,
};
use serde_json::{json, Value};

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
    Return FirstPrestige Haven Soulforge Stormglass Leviathan Stormbreaker StormsEnd Deep RedFault MirrorScar BlackMouth
    HollowThrone WailingReach Gateway FirstAscension ThreadWilds WovenFrontier Unraveling
    GrandDesign FinalWeave LastBoss NextPrestige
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
            GameOverlay::OfflineWelcome { .. } => Self::Return,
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

    /// Has this account been through it? Then it can be watched again.
    fn earned(self, s: &Session) -> bool {
        let honor = |id| s.achievements.is_unlocked(id);
        let layer = |r: FractureRegion| s.deep.persistent.deepest_layer_reached >= r.unlock_layer();
        let woven =
            |p: PatternMilestone| s.loom.persistent.completed_pattern_count() >= p.pattern_count();
        match self {
            Self::FirstPrestige => honor(AchievementId::FirstPrestige),
            Self::Haven => s.haven.discovered,
            Self::Soulforge => s.enhancement.discovered,
            Self::Stormglass => s.state.stormglass_discovered,
            Self::Leviathan => honor(AchievementId::StormLeviathan),
            Self::Stormbreaker => honor(AchievementId::TheStormbreaker),
            Self::StormsEnd => honor(AchievementId::StormsEnd),
            Self::Deep => s.deep.persistent.discovered,
            Self::RedFault => layer(FractureRegion::RedFault),
            Self::MirrorScar => layer(FractureRegion::MirrorScar),
            Self::BlackMouth => layer(FractureRegion::BlackMouth),
            Self::HollowThrone => layer(FractureRegion::HollowThrone),
            Self::WailingReach => layer(FractureRegion::WailingReach),
            Self::Gateway => s.loom.persistent.discovered,
            Self::FirstAscension => honor(AchievementId::AscensionI),
            Self::ThreadWilds => woven(PatternMilestone::ThreadWilds),
            Self::WovenFrontier => woven(PatternMilestone::WovenFrontier),
            Self::Unraveling => woven(PatternMilestone::TheUnraveling),
            Self::GrandDesign => woven(PatternMilestone::GrandDesign),
            Self::FinalWeave => woven(PatternMilestone::FinalWeave),
            Self::LastBoss => s.state.vessel_signal_discovered,
            // They come again and again, so nobody has to look for them.
            Self::Return | Self::NextPrestige => false,
        }
    }

    /// Without a card, the moment is known only by what it changed.
    fn carded(self) -> bool {
        !matches!(
            self,
            Self::FirstPrestige
                | Self::Leviathan
                | Self::Stormbreaker
                | Self::StormsEnd
                | Self::FirstAscension
                | Self::LastBoss
                | Self::NextPrestige
        )
    }

    /// The player pressed a key for it, perhaps in a menu, and is watching.
    fn by_hand(self) -> bool {
        matches!(
            self,
            Self::FirstPrestige | Self::Stormbreaker | Self::FirstAscension | Self::NextPrestige
        )
    }
}

/// How far this account is known to have walked, by what it has cleared. Quest
/// keeps no such number. A zone that nothing leads out of yet says nothing of
/// the one behind it, so that land still counts as new when its gate opens.
fn farthest(honors: &Achievements, patterns: usize) -> u32 {
    use AchievementId as A;
    let clear = |zone: u32| match zone {
        1 => Some(A::Zone1Complete),
        2 => Some(A::Zone2Complete),
        3 => Some(A::Zone3Complete),
        4 => Some(A::Zone4Complete),
        5 => Some(A::Zone5Complete),
        6 => Some(A::Zone6Complete),
        7 => Some(A::Zone7Complete),
        8 => Some(A::Zone8Complete),
        9 => Some(A::Zone9Complete),
        10 => Some(A::StormsEnd),
        11 => Some(A::BeyondInfinity),
        12 => Some(A::FractureZone12),
        13 => Some(A::FractureZone13),
        14 => Some(A::FractureZone14),
        15 => Some(A::FractureZone15),
        16 => Some(A::FractureZone16),
        17 => Some(A::FractureZone17),
        18 => Some(A::FractureZone18),
        19 => Some(A::FractureZone19),
        20 => Some(A::FractureZone20),
        21 => Some(A::FractureZone21),
        22 => Some(A::FractureZone22),
        23 => Some(A::FractureZone23),
        24 => Some(A::FractureZone24),
        25 => Some(A::FractureZone25),
        26 => Some(A::FractureZone26),
        27 => Some(A::FractureZone27),
        28 => Some(A::FractureZone28),
        29 => Some(A::FractureZone29),
        30 => Some(A::FractureZone30),
        _ => None,
    };
    let gate = |zone: u32| {
        use FractureRegion as R;
        let regions = [
            R::RedFault,
            R::MirrorScar,
            R::BlackMouth,
            R::HollowThrone,
            R::WailingReach,
            R::OriginWound,
        ];
        zone == 11 || regions.iter().any(|r| r.end_zone_id() == zone)
    };
    let walked = (1..=30)
        .filter(|zone| clear(*zone).is_some_and(|id| honors.is_unlocked(id)))
        .map(|zone| if gate(zone) { zone } else { zone + 1 })
        .max();
    // The lands of the Loom have no honors. A pattern is woven with what they
    // gave, so the ones before the last to open have been walked.
    let open = loom_zone_cap_for_patterns(patterns);
    let woven = (0..=patterns)
        .map(loom_zone_cap_for_patterns)
        .filter(|cap| *cap < open)
        .max();
    walked.unwrap_or(1).max(woven.unwrap_or(0))
}

#[derive(Default)]
pub(crate) struct Watch {
    /// The hero of the last frame, and what the account had reached by then.
    before: Option<(String, Vec<Moment>)>,
    /// How often that hero had prestiged. Rank alone also grows from a Core.
    resets: u64,
    told: Vec<(u32, Moment)>,
    count: u32,
    /// The zone of the last frame, and the farthest one until then.
    zone: u32,
    farthest: u32,
    /// The zone that the hero has just set foot in for the first time. It stays
    /// for as long as they do, because a frame may be shown late.
    land: u32,
    /// The playtest tools set this hero up, so the honors prove nothing.
    staged: bool,
    /// The card of the last frame.
    card: Option<Moment>,
}

impl Watch {
    /// The playtest tools changed the hero. That was no moment of the game,
    /// and whatever comes next may be seen again.
    #[cfg(any(test, feature = "playtest"))]
    pub fn forget(&mut self) {
        self.before = None;
        self.told.clear();
        // The lands that the tools have opened were not walked either.
        self.farthest = 0;
        self.staged = true;
        self.zone = 0;
        self.land = 0;
        self.card = None;
    }

    fn tell(&mut self, moment: Moment) {
        if !self.told.iter().any(|(_, known)| *known == moment) {
            self.count += 1;
            self.told.push((self.count, moment));
        }
    }

    /// For a moment that comes more than once. Only the last one counts.
    fn tell_again(&mut self, moment: Moment) {
        self.told.retain(|(_, known)| *known != moment);
        self.tell(moment);
    }

    fn walk(&mut self, zone: u32) {
        if zone != self.zone {
            let walked = self.zone > 0 && zone > self.farthest;
            self.land = if walked { zone } else { 0 };
            self.zone = zone;
        }
        self.farthest = self.farthest.max(zone);
    }
}

impl Session {
    pub(crate) fn moments_view(&mut self) -> Value {
        let earned: Vec<_> = ALL.iter().copied().filter(|m| m.earned(self)).collect();
        let hero = &self.state.character_id;
        match &self.moments.before {
            Some((before, known)) if before == hero => {
                let fresh: Vec<_> = earned
                    .iter()
                    .copied()
                    .filter(|m| !m.carded() && !known.contains(m))
                    .collect();
                let first = fresh.contains(&Moment::FirstPrestige);
                for moment in fresh {
                    self.moments.tell(moment);
                }
                if self.state.total_prestige_count > self.moments.resets && !first {
                    self.moments.tell_again(Moment::NextPrestige);
                }
            }
            Some(_) => {
                // Somebody else. Their account may be another one too.
                self.moments.told.clear();
                self.moments.zone = 0;
                self.moments.farthest = 0;
                self.moments.staged = false;
            }
            None => self.moments.told.clear(),
        }
        let patterns = self.loom.persistent.completed_pattern_count();
        let zone = self.state.current_zone_id();
        // What this frame has cleared leads into the land that it opens.
        self.moments.walk(zone);
        if self.moments.land == 0 && !self.moments.staged {
            let known = farthest(&self.achievements, patterns);
            self.moments.farthest = self.moments.farthest.max(known);
        }
        let card = Moment::on(&self.ui.overlay);
        if let Some(moment) = card {
            if moment == Moment::Return && self.moments.card != card {
                self.moments.tell_again(moment);
            }
            self.moments.tell(moment);
        }
        self.moments.card = card;
        let away = match &self.ui.overlay {
            GameOverlay::OfflineWelcome { report } => report.elapsed_seconds.max(0),
            _ => 0,
        };
        let names = |all: &[Moment]| all.iter().map(|m| format!("{m:?}")).collect::<Vec<_>>();
        let view = json!({
            "card": card.map(|m| format!("{m:?}")).unwrap_or_default(),
            "told": self.moments.told.iter()
                .map(|(n, m)| json!([n, format!("{m:?}"), m.carded(), m.by_hand()]))
                .collect::<Vec<_>>(),
            "earned": names(&earned),
            "land": self.moments.land,
            "away": away,
        });
        self.moments.before = Some((self.state.character_id.clone(), earned));
        self.moments.resets = self.state.total_prestige_count;
        view
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn frame(s: &mut Session) -> Value {
        s.render(Vec::new());
        let all: Value = serde_json::from_str(s.frame.to_str().unwrap()).unwrap();
        all["moments"].clone()
    }
    fn told(view: &Value) -> Vec<&str> {
        let rows = view["told"].as_array().unwrap();
        rows.iter().map(|row| row[1].as_str().unwrap()).collect()
    }

    #[test]
    fn a_moment_is_told_once_and_stays_earned() {
        let mut s = Session::new();
        assert_eq!(frame(&mut s)["earned"], json!([]));
        s.achievements.unlock(AchievementId::FirstPrestige, None);
        let now = frame(&mut s);
        assert_eq!(now["told"], json!([[1, "FirstPrestige", false, true]]));
        assert_eq!(now["earned"], json!(["FirstPrestige"]));
        assert_eq!(frame(&mut s)["told"], now["told"]);
    }

    #[test]
    fn every_later_prestige_is_told_again() {
        let mut s = Session::new();
        frame(&mut s);
        let prestige = |s: &mut Session| {
            s.state.character_level = 10_000;
            quest::character::perform_prestige(&mut s.state);
            s.achievements.unlock(AchievementId::FirstPrestige, None);
            frame(s)["told"].clone()
        };
        let first = json!([1, "FirstPrestige", false, true]);
        assert_eq!(prestige(&mut s), json!([first]));
        assert_eq!(
            prestige(&mut s),
            json!([first, [2, "NextPrestige", false, true]])
        );
        assert_eq!(
            prestige(&mut s),
            json!([first, [3, "NextPrestige", false, true]])
        );
        // Rank that a Core or the Loom pays out is no prestige.
        s.state.prestige_rank += 5;
        let now = frame(&mut s);
        assert_eq!(told(&now), ["FirstPrestige", "NextPrestige"]);
        assert_eq!(now["told"][1][0], 3);
        assert_eq!(now["earned"], json!(["FirstPrestige"]));
    }

    #[test]
    fn layer_thirty_has_two_cards_and_one_moment() {
        let mut s = Session::new();
        frame(&mut s);
        s.ui.overlay = GameOverlay::LoomDiscovery;
        assert_eq!(frame(&mut s)["card"], "Gateway");
        s.ui.overlay = GameOverlay::None;
        assert_eq!(frame(&mut s)["card"], "");
        s.ui.overlay = GameOverlay::FractureRegionUnlock {
            region: FractureRegion::OriginWound,
        };
        let now = frame(&mut s);
        assert_eq!(now["card"], "Gateway");
        assert_eq!(told(&now), ["Gateway"]);
    }

    #[test]
    fn an_account_that_arrives_with_its_past_is_told_nothing() {
        let mut s = Session::new();
        frame(&mut s);
        s.state.character_id = "somebody else".into();
        s.achievements.unlock(AchievementId::StormLeviathan, None);
        let now = frame(&mut s);
        assert!(told(&now).is_empty());
        assert_eq!(now["earned"], json!(["Leviathan"]));
    }

    #[test]
    fn coming_back_is_told_each_time_with_the_seconds_away() {
        let mut s = Session::new();
        assert_eq!(frame(&mut s)["away"], 0);
        for (number, seconds) in [(1, 3600), (2, 90_000)] {
            let report = quest::core::offline::OfflineReport {
                elapsed_seconds: seconds,
                ..Default::default()
            };
            s.ui.overlay = GameOverlay::OfflineWelcome { report };
            let now = frame(&mut s);
            assert_eq!(now["told"], json!([[number, "Return", true, false]]));
            assert_eq!(now["away"], seconds);
            assert_eq!(frame(&mut s)["told"], now["told"]);
            s.ui.overlay = GameOverlay::None;
            assert_eq!(frame(&mut s)["away"], 0);
        }
    }

    fn stand(s: &mut Session, zone: u32) -> u64 {
        s.state.zone_progression.current_zone_id = zone;
        s.state.zone_progression.current_subzone_id = 1;
        frame(s)["land"].as_u64().unwrap()
    }

    #[test]
    fn a_land_is_new_once() {
        let mut s = Session::new();
        assert_eq!(stand(&mut s, 1), 0, "the hero already stood there");
        s.achievements.unlock(AchievementId::Zone1Complete, None);
        assert_eq!(stand(&mut s, 2), 2);
        assert_eq!(stand(&mut s, 2), 2, "a late frame still tells of it");
        assert_eq!(stand(&mut s, 1), 0, "a retreat");
        assert_eq!(stand(&mut s, 2), 0, "the same land again");
        s.achievements.unlock(AchievementId::Zone2Complete, None);
        assert_eq!(stand(&mut s, 3), 3);
    }

    #[test]
    fn a_new_life_walks_through_lands_that_the_account_knows() {
        let mut s = Session::new();
        for id in [AchievementId::Zone1Complete, AchievementId::Zone2Complete] {
            s.achievements.unlock(id, None);
        }
        stand(&mut s, 1);
        assert_eq!(stand(&mut s, 2), 0);
        assert_eq!(stand(&mut s, 3), 0);
        assert_eq!(stand(&mut s, 4), 4);
    }

    #[test]
    fn a_land_behind_a_gate_is_new_when_the_gate_opens() {
        // Its own honor is long earned, because the zone before it repeats.
        for (honor, patterns, gate) in [
            (AchievementId::BeyondInfinity, 0, 11),
            (AchievementId::FractureZone14, 0, 14),
            (AchievementId::FractureZone30, 4, 30),
        ] {
            assert_eq!(farthest_with(honor, patterns), gate);
        }
        assert_eq!(farthest_with(AchievementId::FractureZone30, 8), 34);
        assert_eq!(farthest_with(AchievementId::FractureZone30, 28), 46);
        assert_eq!(farthest_with(AchievementId::StormsEnd, 0), 11);
    }
    fn farthest_with(honor: AchievementId, patterns: usize) -> u32 {
        let mut honors = Achievements::default();
        honors.unlock(honor, None);
        farthest(&honors, patterns)
    }

    #[test]
    fn the_last_boss_of_every_zone_comes_by_the_name_of_its_guardian() {
        // Arrivals.cpp tells the boss from the foe that falls before it by this.
        let mut s = Session::new();
        for zone in quest::zones::get_all_zones() {
            let last = zone.subzones.last().unwrap();
            let z = &mut s.state.zone_progression;
            z.current_zone_id = zone.id;
            z.current_subzone_id = last.id;
            z.fighting_boss = true;
            s.state.combat_state.current_enemy = None;
            s.state.combat_state.is_regenerating = false;
            quest::core::enemy_spawning::spawn_enemy_if_needed(&mut s.state);
            s.render(Vec::new());
            let all: Value = serde_json::from_str(s.frame.to_str().unwrap()).unwrap();
            assert!(last.boss.is_zone_boss, "zone {}", zone.id);
            assert_eq!(all["boss"], true, "zone {}", zone.id);
            assert_eq!(all["subId"], all["subCount"], "zone {}", zone.id);
            assert_eq!(all["enemy"], all["guardian"], "zone {}", zone.id);
        }
    }

    #[test]
    fn a_change_by_the_playtest_tools_is_no_moment() {
        let mut s = Session::new();
        frame(&mut s);
        s.achievements.unlock(AchievementId::AscensionI, None);
        s.moments.forget();
        assert!(told(&frame(&mut s)).is_empty());
    }
}

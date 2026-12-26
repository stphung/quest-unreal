//! The big moments of Act I, which Unreal shows as scenes.
//!
//! A moment is announced once, on the frame where Quest made it happen. Unreal
//! remembers how far it has shown, so a scene may wait for a better time.
//! Nothing here changes the game. Cinema.h lists the scenes by these names.
use crate::Session;
use quest::{
    achievements::AchievementId, input::GameOverlay, loom::PatternMilestone, zones::FractureRegion,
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
    FirstPrestige Haven Leviathan Stormbreaker StormsEnd Deep RedFault MirrorScar BlackMouth
    HollowThrone WailingReach Gateway FirstAscension ThreadWilds WovenFrontier Unraveling
    GrandDesign FinalWeave LastBoss NextPrestige NextAscension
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
            GameOverlay::HavenDiscovery => Self::Haven,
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
            // It comes again and again, so nobody has to look for it.
            Self::NextPrestige | Self::NextAscension => false,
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
                | Self::NextAscension
        )
    }

    /// The player pressed a key for it, perhaps in a menu, and is watching.
    fn by_hand(self) -> bool {
        matches!(
            self,
            Self::FirstPrestige
                | Self::Stormbreaker
                | Self::FirstAscension
                | Self::NextPrestige
                | Self::NextAscension
        )
    }
}

#[derive(Default)]
pub(crate) struct Watch {
    /// The hero of the last frame, and what the account had reached by then.
    before: Option<(String, Vec<Moment>)>,
    /// How often that hero had prestiged. Rank alone also grows from a Core.
    resets: u64,
    /// This hero's level. The first Ascension honor belongs to the account.
    ascension: u32,
    told: Vec<(u32, Moment)>,
    count: u32,
}

impl Watch {
    /// The playtest tools changed the hero. That was no moment of the game,
    /// and whatever comes next may be seen again.
    #[cfg(any(test, feature = "playtest"))]
    pub fn forget(&mut self) {
        self.before = None;
        self.told.clear();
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
                let first_ascent = fresh.contains(&Moment::FirstAscension);
                for moment in fresh {
                    self.moments.tell(moment);
                }
                if self.state.total_prestige_count > self.moments.resets && !first {
                    self.moments.tell_again(Moment::NextPrestige);
                }
                if self.state.ascension_level > self.moments.ascension && !first_ascent {
                    self.moments.tell_again(Moment::NextAscension);
                }
            }
            _ => self.moments.told.clear(),
        }
        let card = Moment::on(&self.ui.overlay);
        if let Some(moment) = card {
            self.moments.tell(moment);
        }
        let names = |all: &[Moment]| all.iter().map(|m| format!("{m:?}")).collect::<Vec<_>>();
        let view = json!({
            "card": card.map(|m| format!("{m:?}")).unwrap_or_default(),
            "told": self.moments.told.iter()
                .map(|(n, m)| json!([n, format!("{m:?}"), m.carded(), m.by_hand()]))
                .collect::<Vec<_>>(),
            "earned": names(&earned),
        });
        self.moments.before = Some((self.state.character_id.clone(), earned));
        self.moments.resets = self.state.total_prestige_count;
        self.moments.ascension = self.state.ascension_level;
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
    fn only_the_accounts_first_ascension_gets_the_long_scene() {
        let mut s = Session::new();
        s.moments_view();
        let ascend = |s: &mut Session| {
            s.state.prestige_rank = 100_000;
            let level = s.state.ascension_level;
            quest::ascension::ascend(&mut s.state, 30, 28);
            assert_eq!(s.state.ascension_level, level + 1);
            assert_eq!(
                s.journal()["ascensionMultiplier"],
                quest::ascension::ascension_combat_multiplier(level + 1)
            );
            s.achievements.on_ascended(level + 1, None);
            s.moments_view()
        };
        let first = json!([1, "FirstAscension", false, true]);
        assert_eq!(ascend(&mut s)["told"], json!([first]));
        for level in 2..=10 {
            let now = ascend(&mut s);
            assert_eq!(
                now["told"],
                json!([first, [level, "NextAscension", false, true]])
            );
            assert_eq!(now["earned"], json!(["FirstAscension"]));
            assert_eq!(s.moments_view(), now);
        }

        // Loading a hero is quiet. Their first purchase still gets the echo.
        s.state.character_id = "another hero".into();
        s.state.ascension_level = 0;
        assert!(told(&s.moments_view()).is_empty());
        assert_eq!(told(&ascend(&mut s)), ["NextAscension"]);
        s.state.character_id = "returning hero".into();
        s.state.ascension_level = 10;
        assert!(told(&s.moments_view()).is_empty());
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
    fn a_change_by_the_playtest_tools_is_no_moment() {
        let mut s = Session::new();
        frame(&mut s);
        s.achievements.unlock(AchievementId::AscensionI, None);
        s.moments.forget();
        assert!(told(&frame(&mut s)).is_empty());
    }
}

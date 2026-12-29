//! A real prestige cancels the current reel, but keeps fish already caught.
use super::*;
use quest::{
    character::prestige::{can_prestige, get_next_prestige_tier},
    fishing::FishingPhase,
};

const SECOND: usize = TICKS_PER_SECOND as usize;

fn press(s: &mut Session, key: &str) {
    s.process_input(Some(key), 0, false);
    s.process_input(None, 0, true);
}

#[derive(Clone, Copy, PartialEq, Eq)]
enum Moment {
    Setup,
    SecondReel,
}

fn pier(seed: u64, moment: Moment) -> Option<Shots> {
    let mut s = swift_fishing::angler();
    // Set up only the pre-combat character, at the real level gate. The
    // first battle, pond discovery, any bites and reset all run in Quest.
    let target = get_next_prestige_tier(s.state.prestige_rank);
    s.state.character_level = u32::try_from(target.required_level).unwrap();
    fixtures::sync_hp(&mut s.state);
    assert!(can_prestige(&s.state));
    assert_eq!(s.haven.vault_tier(), 0);
    let mut rng = StdRng::seed_from_u64(seed);
    let mut frames = Vec::new();
    let mut arrival = None;
    let mut pair = None;
    let mut opened = None;
    let mut reset = None;
    let initial = json!(s.state.fishing);
    let account_fish = s.achievements.total_fish_caught;
    let mut saved = Value::Null;
    for tick in 0..60 * SECOND {
        // Swift approach includes the finishing blow's recovery. Press P
        // while walking onto the pier and Y as the pail is lowered. On the
        // second-reel route, open just after the first pair was credited.
        let open_at = match moment {
            Moment::Setup => arrival.map(|at| at + 22),
            Moment::SecondReel => pair.map(|at| at + 1),
        };
        if open_at == Some(tick) {
            assert!(s.state.active_fishing.is_some() && can_prestige(&s.state));
            saved = json!(s.state.fishing);
            press(&mut s, "Text:p");
            assert!(matches!(s.ui.overlay, GameOverlay::PrestigeConfirm));
            opened = Some(tick);
        } else if opened.is_some() && reset.is_none() {
            let spot = s.state.active_fishing.as_ref()?;
            let confirm = match moment {
                Moment::Setup => {
                    // Select a naturally slower spot where the first bite
                    // has not arrived. Never alter the generated timer.
                    if spot.phase != FishingPhase::Waiting {
                        return None;
                    }
                    tick == arrival.unwrap() + 28
                }
                Moment::SecondReel => {
                    // The second bite must arrive while the first double
                    // is still landing, before any further catch.
                    let age = tick - pair.unwrap();
                    if age as u64 * quest::TICK_INTERVAL_MS >= 1400 {
                        return None;
                    }
                    age > SECOND / 2 && spot.phase == FishingPhase::Reeling
                }
            };
            if confirm {
                let count = s.state.total_prestige_count;
                let expected = if moment == Moment::Setup { 0 } else { 2 };
                assert_eq!(spot.fish_caught.len(), expected);
                assert_eq!(saved, json!(s.state.fishing));
                press(&mut s, "Text:y");
                assert!(!s.has_game_panel() && s.state.active_fishing.is_none());
                assert_eq!(s.state.prestige_rank, target.rank);
                assert_eq!(s.state.total_prestige_count, count + 1);
                assert_eq!((s.state.character_level, s.state.character_xp), (1, 0));
                assert_eq!(
                    (
                        s.state.zone_progression.current_zone_id,
                        s.state.zone_progression.current_subzone_id
                    ),
                    (1, 1)
                );
                assert_eq!(s.state.equipment.iter_equipped().count(), 0);
                assert_eq!(saved, json!(s.state.fishing));
                reset = Some(tick);
            }
        }
        assert!(!s.ui.blocking());
        let events = seeded_tick(&mut s, &mut rng);
        if s.state.active_dungeon.is_some() || (reset.is_some() && s.state.active_fishing.is_some())
        {
            return None;
        }
        if events
            .iter()
            .any(|ev| matches!(ev, TickEvent::FishingSpotDiscovered { .. }))
        {
            if tick < 2 * SECOND || arrival.is_some() {
                return None;
            }
            assert!(events
                .iter()
                .any(|ev| matches!(ev, TickEvent::EnemyDefeated { .. })));
            arrival = Some(tick);
        }
        let confirming = opened.is_some() && reset.is_none();
        if !confirming {
            dismiss(&mut s);
        }
        let hud = frame(&mut s, events);
        if confirming {
            assert_eq!(hud["panel"]["decision"]["mode"], "PrestigeConfirm");
            assert_eq!(hud["panel"]["decision"]["available"], true);
        } else {
            assert!(hud["panel"].is_null());
        }
        let catches = hud["catches"].as_array().unwrap();
        if s.state.active_fishing.is_some() {
            assert_eq!(hud["fish"]["swift"], true);
        }
        if moment == Moment::Setup {
            if reset.is_none() && !catches.is_empty() {
                return None;
            }
            assert_eq!(initial, json!(s.state.fishing));
            assert_eq!(account_fish, s.achievements.total_fish_caught);
        }
        if reset.is_some() {
            assert!(catches.is_empty() && hud["fish"].is_null());
            assert_eq!(saved, json!(s.state.fishing));
            assert_eq!(hud["prestige"], target.rank);
        } else if !catches.is_empty() {
            if pair.is_some() || tick - arrival.unwrap() >= 2 * SECOND {
                return None;
            }
            assert_eq!(catches.len(), 2);
            assert_eq!(hud["fish"]["caught"], 2);
            assert_eq!(s.state.fishing.total_fish_caught, 2);
            pair = Some(tick);
        }
        frames.push(hud);
        if let Some(at) = reset {
            if tick == at + 10 * SECOND {
                let start = arrival.unwrap() - 2 * SECOND;
                if !frames[at..]
                    .iter()
                    .any(|f| f["strike"].as_u64().unwrap() > 0)
                {
                    return None;
                }
                let first = pair.map(|at| at - start);
                eprintln!("seed {seed}, {}, level {}, pair {first:?}, P {}, Y {}, P{}, rank {}, fish {}, progress {}, end {}",
                    frames[start+2*SECOND]["fish"]["spot"], target.required_level,
                    opened.unwrap() - start, at - start, target.rank, saved["rank"], saved["total_fish_caught"],
                    saved["fish_toward_next_rank"], tick-start);
                return Some(
                    frames
                        .into_iter()
                        .skip(start)
                        .enumerate()
                        .map(|(i, f)| (format!("{i:05}"), f))
                        .collect(),
                );
            }
        }
    }
    None
}

fn capture(name: &str, moment: Moment) {
    let tape = (0..4096)
        .find_map(|seed| pier(seed, moment))
        .expect("prestige during the requested fishing phase");
    if std::env::var("QUEST_CAPTURE_FIXTURES").as_deref() == Ok("1") {
        let out = std::path::Path::new("../Saved/ArtReview");
        fs::create_dir_all(out).unwrap();
        fs::write(
            out.join(format!("{name}.json")),
            serde_json::to_vec(&tape).unwrap(),
        )
        .unwrap();
    }
}

#[test]
#[ignore = "find an early double followed by prestige during the next reel"]
fn prestige_pier_keeps_the_first_double_without_awarding_the_interrupted_reel() {
    capture("PrestigePier", Moment::SecondReel);
}

#[test]
#[ignore = "prestige during pier setup while still waiting for the first bite"]
fn prestige_setup_resets_before_the_first_catch() {
    capture("PrestigeSetup", Moment::Setup);
}

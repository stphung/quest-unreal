//! The first kill on the return trip can uncover another pond before
//! Rowan is off the pier. Keep both walks and every real catch in one take.
use super::*;

const SECOND: usize = TICKS_PER_SECOND as usize;
const LEAD: usize = 2 * SECOND;
const TRAIL: usize = 12 * SECOND;

fn consecutive_spots(seed: u64) -> Option<Shots> {
    let mut s = swift_fishing::angler();
    let mut rng = StdRng::seed_from_u64(seed);
    let mut frames = Vec::new();
    let mut spots = Vec::new();
    let mut ends = Vec::new();
    let mut reels = Vec::new();

    for tick in 0..60 * SECOND {
        let previous = s.state.fishing.total_fish_caught;
        let events = seeded_tick(&mut s, &mut rng);
        if s.state.active_dungeon.is_some() {
            return None;
        }
        let kill = events
            .iter()
            .any(|e| matches!(e, TickEvent::EnemyDefeated { .. }));
        let discovered = events
            .iter()
            .any(|e| matches!(e, TickEvent::FishingSpotDiscovered { .. }));
        if spots.len() == 1 && !ends.is_empty() {
            // Select a genuine first-kill discovery during the outbound turn.
            if tick - ends[0] > 2 * SECOND || (kill && !discovered) {
                return None;
            }
        }
        if discovered {
            assert!(kill);
            let spot = s.state.active_fishing.as_ref().unwrap();
            if tick < LEAD || spots.len() == 2 {
                return None;
            }
            spots.push((tick, spot.spot_name.clone()));
            if spots.len() == 2 && spots[0].1 == spots[1].1 {
                return None;
            }
        }
        dismiss(&mut s);
        let hud = frame(&mut s, events);
        assert!(hud["panel"].is_null());
        let caught = s.state.fishing.total_fish_caught - previous;
        assert_eq!(hud["catches"].as_array().unwrap().len(), caught as usize);
        if s.state.active_fishing.is_some() {
            assert_eq!(hud["fish"]["swift"], true);
        }
        if caught > 0 {
            assert_eq!(caught, 2);
            let start = spots.last().unwrap().0;
            // Include an early bite at the second pond, while the previous
            // walk and the incoming cast would otherwise compete for the pole.
            if spots.len() == 2 && reels.last() == ends.first() && tick - start > 2 * SECOND {
                return None;
            }
            reels.push(tick);
            if s.state.active_fishing.is_none() {
                assert!(hud["fish"].is_null());
                ends.push(tick);
                if ends.len() == 1 && tick - start < 6 * SECOND {
                    return None;
                }
            }
        }
        frames.push(hud);
        if ends.len() == 2 && tick == ends[1] + TRAIL {
            let first = spots[0].0 - LEAD;
            let combat = |f: &Value| f["life"].as_u64().is_some_and(|hp| hp > 0);
            if !frames[first..spots[0].0].iter().any(combat)
                || !frames[ends[0] + 1..spots[1].0].iter().any(combat)
                || !frames[ends[1] + 1..].iter().any(combat)
            {
                return None;
            }
            for ((at, name), end) in spots.iter().zip(ends) {
                let pairs: Vec<_> = reels
                    .iter()
                    .filter(|&&i| i > *at && i <= end)
                    .map(|i| i - first)
                    .collect();
                eprintln!("seed {seed}, {name}, discovery {}, double reels {pairs:?}, depleted {}, last tick {}", at - first, end - first, tick - first);
            }
            return Some(
                frames
                    .into_iter()
                    .skip(first)
                    .enumerate()
                    .map(|(i, f)| (format!("{i:05}"), f))
                    .collect(),
            );
        }
    }
    None
}

#[test]
#[ignore = "search for two real ponds separated by a single field kill"]
fn first_kill_after_fishing_discovers_another_pond() {
    // Enemy generation also uses thread-local rolls. Pick by events and
    // timing rather than assuming one seed always produces the same foes.
    let tape = (0..4096)
        .find_map(consecutive_spots)
        .expect("two consecutive fishing encounters");
    if std::env::var("QUEST_CAPTURE_FIXTURES").as_deref() == Ok("1") {
        let out = Path::new("../Saved/ArtReview");
        fs::create_dir_all(out).unwrap();
        fs::write(
            out.join("TwoPonds.json"),
            serde_json::to_vec(&tape).unwrap(),
        )
        .unwrap();
    }
}

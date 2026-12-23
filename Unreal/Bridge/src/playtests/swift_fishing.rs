//! Fast fishing transitions must retain both fish, including the pair that
//! depletes the spot. Select whole encounters, never alter a generated spot.
use super::*;
use quest::god_items::{equipped_god_item_fishing_reduction_percent, GodItemId};

const LEAD: usize = 2 * TICKS_PER_SECOND as usize;
const TRAIL: usize = 10 * TICKS_PER_SECOND as usize;

fn angler() -> Session {
    use HavenRoomId::*;
    let mut s = veteran();
    fixtures::advance_to_zone(&mut s.state, 10, 1);
    s.haven.discovered = true;
    for room in [Hearthstone, Bedroom] {
        s.haven.build_room(room).unwrap();
    }
    for room in [Garden, FishingDock] {
        for tier in 1..=room.max_tier() {
            assert_eq!(s.haven.build_room(room), Some(tier));
        }
    }
    fixtures::equip_god_item(&mut s.state, GodItemId::Sleipnir);
    s.state.invalidate_derived_stats();
    s
}

// Enemy generation also uses thread-local rolls. Select by the actual tick
// sequence, not a particular enemy name or the exact duration of a fight.
fn encounter(seed: u64, quick_exit: bool) -> Option<Shots> {
    let mut s = angler();
    let mut rng = StdRng::seed_from_u64(seed);
    let mut frames = Vec::new();
    let mut discovered = None;
    let mut reels = Vec::new();
    let mut depleted = None;
    for tick in 0..60 * TICKS_PER_SECOND as usize {
        let previous = s.state.fishing.total_fish_caught;
        let events = seeded_tick(&mut s, &mut rng);
        if s.state.is_in_dungeon() {
            return None;
        }
        if events
            .iter()
            .any(|e| matches!(e, TickEvent::FishingSpotDiscovered { .. }))
        {
            if discovered.is_some() || tick < LEAD {
                return None;
            }
            assert!(events
                .iter()
                .any(|e| matches!(e, TickEvent::EnemyDefeated { .. })));
            let spot = s.state.active_fishing.as_ref().unwrap();
            if (spot.total_fish <= 4) != quick_exit {
                return None;
            }
            let bonus = equipped_god_item_fishing_reduction_percent(&s.state.equipment);
            assert!(bonus > 0.);
            assert_eq!(
                s.state.cached_god_item_bonuses.fishing_reduction_percent,
                bonus
            );
            discovered = Some(tick);
        }
        // Acknowledge ordinary trophies through the same Enter control used
        // during gameplay. No ticks, pauses or animation frames are inserted.
        dismiss(&mut s);
        let hud = frame(&mut s, events);
        assert!(hud["panel"].is_null());
        if s.state.is_fishing() {
            assert_eq!(hud["fish"]["swift"], true);
        }
        let caught = s.state.fishing.total_fish_caught - previous;
        assert_eq!(hud["catches"].as_array().unwrap().len(), caught as usize);
        if caught > 0 {
            let start = discovered.expect("catch before discovery");
            assert_eq!(caught, 2);
            if let Some(active) = &s.state.active_fishing {
                for (i, fish) in active
                    .fish_caught
                    .last_chunk::<2>()
                    .unwrap()
                    .iter()
                    .enumerate()
                {
                    assert_eq!(hud["catches"][i][0], fish.name);
                }
            }
            reels.push(tick - start + LEAD);
            if quick_exit {
                if (reels.len() == 1 && tick - start >= 2 * TICKS_PER_SECOND as usize)
                    || tick - start > 4 * TICKS_PER_SECOND as usize
                {
                    return None;
                }
            } else if reels.len() == 2 {
                if (reels[1] - reels[0]) as u64 * quest::TICK_INTERVAL_MS >= 1400 {
                    return None;
                }
                assert!(s.state.is_fishing(), "rapid second reel must recast");
            }
            if !s.state.is_fishing() {
                assert_eq!(reels.len() == 2, quick_exit);
                assert!(hud["fish"].is_null());
                depleted = Some(tick);
            }
        }
        frames.push(hud);
        if let Some(end) = depleted {
            if tick == end + TRAIL {
                let start = discovered.unwrap() - LEAD;
                let combat = |f: &Value| f["life"].as_u64().is_some_and(|hp| hp > 0);
                if !frames[start..start + LEAD].iter().any(combat)
                    || !frames[end + 1..].iter().any(combat)
                {
                    return None;
                }
                let spot = &frames[start + LEAD]["fish"];
                eprintln!(
                    "seed {seed}, {} ({} fish), discovery {LEAD}, double reels {reels:?}, end {}",
                    spot["spot"],
                    spot["total"],
                    tick - start
                );
                return Some(
                    frames
                        .into_iter()
                        .skip(start)
                        .enumerate()
                        .map(|(i, hud)| (format!("{i:05}"), hud))
                        .collect(),
                );
            }
        }
    }
    None
}

#[test]
#[ignore = "search seeded field battles for very quick real fishing encounters"]
fn swift_fishing_keeps_pairs_through_arrival_recast_and_departure() {
    for (name, quick_exit) in [("SwiftPond", true), ("SwiftReels", false)] {
        let tape = (0..4096)
            .find_map(|seed| encounter(seed, quick_exit))
            .unwrap_or_else(|| panic!("no complete encounter for {name}"));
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
}

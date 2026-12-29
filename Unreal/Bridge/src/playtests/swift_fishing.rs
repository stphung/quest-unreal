//! Fast fishing transitions must retain both fish, including the pair that
//! depletes the spot. Select whole encounters, never alter a generated spot.
use super::*;
use quest::god_items::{equipped_god_item_fishing_reduction_percent, GodItemId};

const LEAD: usize = 2 * TICKS_PER_SECOND as usize;
const TRAIL: usize = 10 * TICKS_PER_SECOND as usize;

pub(super) fn angler() -> Session {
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
    record(seed, quick_exit, None)
}

fn record(seed: u64, quick_exit: bool, book: Option<std::ops::Range<usize>>) -> Option<Shots> {
    let mut s = angler();
    let mut rng = StdRng::seed_from_u64(seed);
    let mut frames = Vec::new();
    let mut discovered = None;
    let mut reels = Vec::new();
    let mut depleted = None;
    for tick in 0..60 * TICKS_PER_SECOND as usize {
        let previous = s.state.fishing.total_fish_caught;
        let clock = |s: &Session| {
            s.state.play_time_seconds * u64::from(TICKS_PER_SECOND) + u64::from(s.tick)
        };
        let before = clock(&s);
        let mut reading = false;
        let mut closing = false;
        if let (Some(range), Some(arrival)) = (book.as_ref(), discovered) {
            let index = tick - arrival + LEAD;
            reading = range.contains(&index);
            closing = index == range.end;
            if index == range.start || closing {
                // The live viewport dispatches the press and ends its input
                // poll before the next Rust tick. Record no extra time here.
                s.process_input(Some(if closing { "Escape" } else { "Text:a" }), 0, false);
                s.process_input(None, 0, true);
                assert_eq!(clock(&s), before);
                assert_eq!(s.has_game_panel(), reading);
            }
        }
        assert!(!s.ui.blocking(), "a blocking overlay cannot be stepped");
        let events = seeded_tick(&mut s, &mut rng);
        assert_eq!(clock(&s), before + 1);
        if s.state.active_dungeon.is_some() {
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
        if !reading && !closing {
            dismiss(&mut s);
        }
        let hud = frame(&mut s, events);
        if reading {
            assert!(hud["panel"]["achievements"].is_object());
        } else {
            assert!(hud["panel"].is_null());
        }
        if s.state.active_fishing.is_some() {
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
                assert!(
                    s.state.active_fishing.is_some(),
                    "rapid second reel must recast"
                );
            }
            if s.state.active_fishing.is_none() {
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

// Reproduce closing the book in the same poll as the first killing blow
// after fishing. The baseline is a new isolated run, never a saved tape.
#[test]
#[ignore = "play a complete fast pond twice and compare live awards with the book open"]
fn angler_book_closes_immediately_before_the_first_trail_blow() {
    let (seed, plain) = (0..10_000)
        .find_map(|seed| Some((seed, encounter(seed, true)?)))
        .expect("a quick two-reel pond");
    let final_pair = plain
        .values()
        .rposition(|f| !f["catches"].as_array().unwrap().is_empty())
        .unwrap();
    let blow = plain
        .values()
        .enumerate()
        .skip(final_pair + 1)
        .find(|(_, f)| f["strike"].as_u64().unwrap() > 0)
        .map(|(i, _)| i)
        .unwrap();
    let open = final_pair - 2;
    let tape = record(seed, true, Some(open..blow)).expect("repeat the same pond while reading");
    assert_eq!(plain.len(), tape.len());
    for (i, (a, b)) in plain.values().zip(tape.values()).enumerate() {
        // The engine chooses the exact enemy name and base health with
        // thread-local randomness. Compare earned outcomes, not identities.
        for key in [
            "tickMs",
            "xp",
            "level",
            "prestige",
            "kills",
            "reward",
            "fish",
            "catches",
            "equipment",
            "zoneId",
            "subId",
        ] {
            assert_eq!(a[key], b[key], "{key} at tick {i}");
        }
        for key in ["time", "sg", "unlocked", "path"] {
            assert_eq!(
                a["journal"][key], b["journal"][key],
                "journal.{key} at tick {i}"
            );
        }
        assert_eq!(
            b["panel"]["achievements"].is_object(),
            (open..blow).contains(&i)
        );
    }
    let frame = |i: usize| &tape[&format!("{i:05}")];
    assert_eq!(frame(final_pair)["catches"].as_array().unwrap().len(), 2);
    assert!(frame(final_pair)["fish"].is_null());
    let before = frame(blow - 1);
    let hit = frame(blow);
    assert!(before["life"].as_u64().unwrap() > 0 && before["panel"]["achievements"].is_object());
    assert!(hit["panel"].is_null() && hit["strike"].as_u64().unwrap() > 0);
    assert!(hit["reward"].as_u64().unwrap() > 0 && hit["life"] == 0);
    eprintln!("AnglerBook: A {open}, final pair {final_pair}, Escape before strike {blow}, +{} XP, {} ticks",hit["reward"],tape.len());
    if std::env::var("QUEST_CAPTURE_FIXTURES").as_deref() == Ok("1") {
        let out = std::path::Path::new("../Saved/ArtReview");
        fs::create_dir_all(out).unwrap();
        fs::write(
            out.join("AnglerBook.json"),
            serde_json::to_vec(&tape).unwrap(),
        )
        .unwrap();
    }
}

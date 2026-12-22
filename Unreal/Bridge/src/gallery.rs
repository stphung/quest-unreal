//! Exercise Quest's fixture builders and enemy generators in memory. This module
//! compiles only into the Rust test harness, never the playable dynamic library.
use super::*;
use quest::{combat::enemy_generation::generate_subzone_boss, fixtures, zones::get_all_zones};
use serde_json::{Map, Value};
use std::path::Path;

fn snapshot(s: &mut Session) -> Value {
    s.render(Vec::new());
    serde_json::from_slice(s.frame.as_bytes()).unwrap()
}

#[test]
fn region_and_boss_coverage() {
    let mut run = Session::new();
    let mut frames = Map::new();
    run.state = fixtures::endgame("Rowan", run.state.last_save_time, &mut rand::rng());
    for zone in get_all_zones() {
        if zone.id > quest::core::constants::LAST_LOOM_ZONE_ID {
            continue;
        }
        for sub in &zone.subzones {
            fixtures::advance_to_zone(&mut run.state, zone.id, sub.id);
            run.state.zone_progression.fighting_boss = true;
            run.state.combat_state.current_enemy = Some(generate_subzone_boss(zone, sub));
            let f = snapshot(&mut run);
            assert_eq!(f["enemy"], sub.boss.name);
            assert_eq!(f["zone"], zone.name);
            assert_eq!(f["place"], sub.name);
            assert!(f["archetype"].as_str().is_some_and(|s| !s.is_empty()));
            if sub.id as usize == zone.subzones.len() {
                frames.insert(format!("Region{:02}", zone.id), f);
            }
        }
    }
    assert_eq!(
        frames.len() as u32,
        quest::core::constants::LAST_LOOM_ZONE_ID
    );
    if std::env::var_os("QUEST_CAPTURE_FIXTURES").is_some() {
        let dir = Path::new("../Saved/ArtReview");
        std::fs::create_dir_all(dir).unwrap();
        std::fs::write(dir.join("Regions.json"), Value::Object(frames).to_string()).unwrap();
    }
}

#[test]
fn inputs_and_modal_screens_use_game_state() {
    let mut run = Session::new();
    run.input("A");
    assert!(snapshot(&mut run)["panel"].is_object());
    run.input("Escape");
    run.input("P");
    assert!(snapshot(&mut run)["panel"].is_null());
    run.state = fixtures::midgame("Rowan", run.state.last_save_time, &mut rand::rng());
    run.haven = fixtures::haven_built();
    run.deep = fixtures::deep_state_active(quest::chrono::Utc::now());
    run.loom = fixtures::loom_state_with_shuttle();
    run.enhancement.discovered = true;
    let mut frames = Map::new();
    for (key, name) in [
        ("H", "Haven"),
        ("G", "Stormglass"),
        ("S", "Soulforge"),
        ("D", "Deep"),
        ("L", "Loom"),
    ] {
        run.input(key);
        let f = snapshot(&mut run);
        assert!(
            f["panel"]["runs"].as_array().is_some_and(|r| !r.is_empty()),
            "{name} must open"
        );
        frames.insert(name.into(), f);
        run.input("Escape");
        assert!(snapshot(&mut run)["panel"].is_null(), "{name} must close");
    }
    for (name, challenge) in fixtures::all_challenges(&mut rand::rng()) {
        run.state.active_minigame = Some(challenge);
        let f = snapshot(&mut run);
        assert!(f["panel"]["runs"].as_array().is_some_and(|r| !r.is_empty()));
        frames.insert(name.into(), f);
    }
    if std::env::var_os("QUEST_CAPTURE_FIXTURES").is_some() {
        let dir = Path::new("../Saved/ArtReview");
        std::fs::create_dir_all(dir).unwrap();
        std::fs::write(dir.join("Screens.json"), Value::Object(frames).to_string()).unwrap();
    }
}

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
        if key == "G" && std::env::var_os("QUEST_CAPTURE_FIXTURES").is_some() {
            std::thread::sleep(std::time::Duration::from_millis(220));
        }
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

// The same enemies can be assembled under several prefixes. Keep the entire
// name pool for the Unreal rig audit, with one art fixture per distinct form.
include!(concat!(env!("OUT_DIR"), "/roster.rs"));
#[test]
fn bestiary() {
    use quest::combat::enemy_generation::generate_zone_enemy;
    use quest::enemy_sprites::get_archetype_for_enemy;
    let mut run = Session::new();
    let mut book = Map::new();
    let mut names = Vec::new();
    let mut bosses = 0;
    let mut mobs = 0;
    run.state = fixtures::midgame("Rowan", run.state.last_save_time, &mut rand::rng());
    let (prefixes, roots, suffixes) = dungeon_words();
    for zone in get_all_zones()
        .iter()
        .filter(|z| z.id <= quest::core::constants::LAST_LOOM_ZONE_ID)
    {
        let mut variants = vec![];
        let z = zone.id;
        for sub in &zone.subzones {
            fixtures::advance_to_zone(&mut run.state, z, sub.id);
            run.state.zone_progression.fighting_boss = true;
            run.state.combat_state.current_enemy = Some(generate_subzone_boss(zone, sub));
            let f = snapshot(&mut run);
            let name = sub.boss.name;
            variants.push(json!([name, f["archetype"], true]));
            book.insert(format!("{z:02}-{}", name), f);
            bosses += 1;
        }
        fixtures::advance_to_zone(&mut run.state, z, 1);
        run.state.zone_progression.fighting_boss = false;
        for suffix in get_zone_enemy_suffixes(z) {
            let mut foe = generate_zone_enemy(zone, &zone.subzones[0]);
            for prefix in get_zone_enemy_prefixes(z) {
                foe.name = format!("{prefix} {suffix}");
                variants.push(json!([
                    foe.name,
                    format!("{:?}", get_archetype_for_enemy(&foe.name, z)),
                    false
                ]));
                mobs += 1;
            }
            run.state.combat_state.current_enemy = Some(foe);
            book.insert(format!("{z:02}-{suffix}"), snapshot(&mut run));
        }
        for suffix in &suffixes {
            for tier in ["", "Elite ", "Boss "] {
                // In the dungeon, the two random syllables only affect the label.
                let name = format!("{tier}{}{} {suffix}", prefixes[0], roots[0]);
                variants.push(json!([
                    name,
                    format!("{:?}", get_archetype_for_enemy(&name, z)),
                    tier == "Boss "
                ]));
            }
        }
        names.push(json!([z, variants]));
    }
    assert_eq!(book.len(), bosses + mobs / 5);
    if std::env::var_os("QUEST_CAPTURE_FIXTURES").is_some() {
        let dir = Path::new("../Saved/ArtReview");
        std::fs::create_dir_all(dir).unwrap();
        std::fs::write(dir.join("Book.json"), Value::Object(book).to_string()).unwrap();
        std::fs::write(dir.join("Roster.json"), json!({"zones":names}).to_string()).unwrap();
        println!(
            "Bestiary covers {mobs} mob names, {bosses} authored bosses, {} dungeon names per tier",
            prefixes.len() * roots.len() * suffixes.len()
        );
    }
}

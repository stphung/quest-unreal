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
        assert!(f["panel"]["board"]["kind"].is_string());
        assert!(f["panel"].get("runs").is_none());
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
        // Every generated name goes through the original classifier. Include
        // rich fixtures only in the explicit Unreal content audit.
        if std::env::var_os("QUEST_CAPTURE_FIXTURES").is_some() {
            for suffix in &suffixes {
                for tier in ["", "Elite ", "Boss "] {
                    for prefix in &prefixes {
                        for root in &roots {
                            let name = format!("{tier}{prefix}{root} {suffix}");
                            variants.push(json!([
                                name,
                                format!("{:?}", get_archetype_for_enemy(&name, z)),
                                tier == "Boss "
                            ]));
                        }
                    }
                }
            }
        }
        names.push(json!([z, variants]));
    }
    assert_eq!(book.len(), bosses + mobs / 5);
    if std::env::var_os("QUEST_CAPTURE_FIXTURES").is_some() {
        let dir = Path::new("../Saved/ArtReview");
        std::fs::create_dir_all(dir).unwrap();
        // A staged shot for each generator suffix. The Rust dungeon fixture
        // supplies the actual room, map and exploration HUD for these shots.
        let z = 4;
        fixtures::advance_to_zone(&mut run.state, z, 1);
        run.state.zone_progression.fighting_boss = false;
        run.state.active_dungeon = Some(fixtures::dungeon_in_progress(z));
        for (i, suffix) in suffixes.iter().enumerate() {
            let mut foe = quest::combat::enemy_generation::generate_dungeon_enemy(z);
            let name = format!(
                "{}{} {suffix}",
                prefixes[i % prefixes.len()],
                roots[i % roots.len()]
            );
            foe.name = name.clone();
            run.state.combat_state.current_enemy = Some(foe);
            let frame = snapshot(&mut run);
            assert_eq!(frame["enemy"], name);
            assert_eq!(frame["dungeon"]["room"], "Combat");
            book.insert(format!("Dungeon-{suffix}"), frame);
        }
        std::fs::write(dir.join("Book.json"), Value::Object(book).to_string()).unwrap();
        std::fs::write(dir.join("Roster.json"), json!({"zones":names}).to_string()).unwrap();
        println!(
            "Bestiary covers {mobs} mob names, {bosses} authored bosses, {} dungeon names per tier",
            prefixes.len() * roots.len() * suffixes.len()
        );
    }
}

#[test]
fn accept_play_and_dismiss_every_challenge() {
    use quest::challenges::{create_challenge, ChallengeType::*};
    let scenarios: &[(_, &[&str])] = &[
        (Chess, &["Right", "Up", "Enter"]),
        (FlappyBird, &["SpaceBar", "Up"]),
        (RunicShift, &["Left", "Down", "SpaceBar", "R"]),
        (Jezzball, &["Enter", "Up", "X", "Enter"]),
        (Morris, &["Right", "Enter"]),
        (Gomoku, &["Down", "Enter"]),
        (Minesweeper, &["Down", "F", "Right"]),
        (Rune, &["Up", "Right", "Down"]),
        (Go, &["Left", "Enter"]),
        (Snake, &["SpaceBar", "Up"]),
        (Sudoku, &["Down", "Right", "1"]),
        (ShardFusion, &["Left", "Up", "Right", "Down"]),
        (RunicLights, &["Right", "SpaceBar"]),
        (VaultWarden, &["Right", "Left", "Down", "Up"]),
    ];
    let mut captures = Map::new();
    let mut pending = Vec::new();
    for (kind, keys) in scenarios {
        let mut s = Session::new();
        s.state.challenge_menu.add_challenge(create_challenge(kind));
        s.input("Tab");
        assert!(s.state.challenge_menu.is_open);
        s.input("Enter");
        assert!(s.state.challenge_menu.viewing_detail);
        s.input("Down");
        assert_eq!(s.state.challenge_menu.selected_difficulty, 1);
        s.input("Up");
        s.input("Enter");
        assert!(s.state.challenge_menu.challenges.is_empty());
        let mut changed = false;
        for key in *keys {
            let before = format!("{:?}", s.state.active_minigame);
            s.input(key);
            s.realtime(40);
            changed |= before != format!("{:?}", s.state.active_minigame);
        }
        assert!(changed, "{kind:?} must react to gameplay input");
        let frame = snapshot(&mut s);
        assert_eq!(frame["panel"]["board"]["kind"], format!("{kind:?}"));
        assert!(frame["panel"].get("runs").is_none());
        captures.insert(format!("Play{kind:?}"), frame);
        let finished = |s: &Session| s.state.active_minigame.as_ref().unwrap().has_game_result();
        // Quest ignores input during the computer's turn. Let it complete
        // through the same ticks that drive the main viewport.
        use quest::challenges::ActiveMinigame as Game;
        let thinking = |s: &Session| match s.state.active_minigame.as_ref().unwrap() {
            Game::Morris(g) => g.ai_thinking,
            Game::Go(g) => g.ai_thinking,
            Game::Gomoku(g) => g.ai_thinking,
            Game::Chess(g) => g.ai_thinking,
            _ => false,
        };
        for _ in 0..180 {
            if !thinking(&s) {
                break;
            }
            s.tick_game();
        }
        assert!(!thinking(&s), "{kind:?} AI did not move");
        // A ball can touch the new wall at once. The round then waits to start
        // again, and Quest hears no Escape until it does.
        if matches!(s.state.active_minigame.as_ref().unwrap(), Game::Jezzball(g) if g.waiting_to_start)
        {
            s.input("SpaceBar");
        }
        if !finished(&s) {
            s.input("Escape");
            assert!(!finished(&s), "{kind:?} should ask before forfeiting");
            s.input("Escape");
            // The first Escape can also deselect a piece.
            if !finished(&s) {
                s.input("Escape");
            }
        }
        assert!(finished(&s), "{kind:?} should finish after confirmation");
        s.input("Enter");
        assert!(s.state.game_over_shown_at.is_some());
        s.input("Enter");
        assert!(finished(&s), "{kind:?} result cooldown");
        pending.push((kind, s));
    }
    // Run the original two-second cooldown concurrently for all challenges.
    std::thread::sleep(std::time::Duration::from_secs(2));
    for (kind, mut s) in pending {
        s.input("Enter");
        assert!(
            s.state.active_minigame.is_none(),
            "{kind:?} result did not close"
        );
        assert!(s.state.game_over_shown_at.is_none());
        assert!(s.state.last_minigame_win.is_none());
        assert!(!s.has_panel());
    }
    if std::env::var_os("QUEST_CAPTURE_FIXTURES").is_some() {
        let dir = Path::new("../Saved/ArtReview");
        std::fs::create_dir_all(dir).unwrap();
        std::fs::write(dir.join("Play.json"), Value::Object(captures).to_string()).unwrap();
    }
}

#[test]
fn every_road_and_offer_uses_quest_content() {
    use quest::challenges::{create_challenge, ChallengeType::*};
    use quest::combat::enemy_generation::generate_zone_enemy;
    let mut run = Session::new();
    let mut camps = Map::new();
    let mut trials = Map::new();
    run.state = fixtures::midgame("Rowan", run.state.last_save_time, &mut rand::rng());
    for zone in get_all_zones()
        .iter()
        .filter(|z| z.id <= quest::core::constants::LAST_LOOM_ZONE_ID)
    {
        for sub in &zone.subzones {
            fixtures::advance_to_zone(&mut run.state, zone.id, sub.id);
            run.state.zone_progression.fighting_boss = false;
            run.state.combat_state.current_enemy = Some(generate_zone_enemy(zone, sub));
            let frame = snapshot(&mut run);
            assert_eq!(frame["place"], sub.name);
            assert_eq!(frame["zoneId"], zone.id);
            assert_eq!(frame["subId"], sub.id);
            camps.insert(format!("Camp{:02}-{}", zone.id, sub.id), frame);
        }
    }
    let mut run = Session::new();
    run.state.stormglass_discovered = true;
    for kind in [
        Chess,
        Rune,
        FlappyBird,
        Minesweeper,
        Go,
        RunicLights,
        ShardFusion,
        Snake,
        VaultWarden,
        Sudoku,
        Morris,
        Gomoku,
        Jezzball,
        RunicShift,
    ] {
        run.state
            .challenge_menu
            .add_challenge(create_challenge(&kind));
    }
    run.input("Tab");
    let count = run.state.challenge_menu.challenges.len();
    for i in 0..count {
        let frame = snapshot(&mut run);
        assert_eq!(frame["panel"]["board"]["index"], i);
        assert_eq!(frame["panel"]["board"]["detail"], false);
        trials.insert(format!("Offer{i:02}"), frame);
        run.input("Enter");
        for _ in 0..3 {
            run.input("Down");
        }
        let frame = snapshot(&mut run);
        let board = &frame["panel"]["board"];
        assert_eq!(board["tier"], 3);
        assert_eq!(board["detail"], true);
        assert_eq!(board["tiers"].as_array().unwrap().len(), 4);
        trials.insert(format!("Choice{i:02}"), frame);
        run.input("Escape");
        run.input("Down");
    }
    if std::env::var_os("QUEST_CAPTURE_FIXTURES").is_some() {
        let dir = Path::new("../Saved/ArtReview");
        std::fs::create_dir_all(dir).unwrap();
        for (id, map) in [("Camps", camps), ("Trials", trials)] {
            std::fs::write(
                dir.join(format!("{id}.json")),
                Value::Object(map).to_string(),
            )
            .unwrap();
        }
    }
}

use super::{
    jump::{self, LAST_ZONE},
    rows::{self, Kind, TABS},
    *,
};
use quest::{input::GameOverlay, TickEvent};

const BRIEFLY: std::time::Duration = std::time::Duration::from_secs(5);

fn tester() -> Session {
    let mut s = Session::new();
    s.debug.on = true;
    s
}

fn send(s: &mut Session, keys: &[&str]) -> Value {
    for key in keys {
        s.input(key);
        s.render(Vec::new());
    }
    serde_json::from_slice(s.frame.as_bytes()).unwrap()
}

fn act(s: &mut Session, id: &str) -> Value {
    send(s, &[&format!("Debug:Do:{id}")])
}

fn note(frame: &Value) -> &str {
    frame["debug"]["note"].as_str().unwrap()
}

#[test]
fn players_never_reach_the_menu() {
    let mut s = Session::new();
    let before = s.state.character_level;
    let frame = send(&mut s, &["Debug:Toggle", "Debug:Do:level:500", "Tab"]);
    assert!(frame["debug"].is_null());
    assert_eq!(s.state.character_level, before);
}

#[test]
fn every_row_is_named_once_and_works_with_a_cold_start() {
    let names: Vec<_> = rows::all(&tester())
        .into_iter()
        .filter(|row| row.kind != Kind::Head)
        .map(|row| row.id)
        .collect();
    let mut unique = names.clone();
    unique.sort();
    unique.dedup();
    assert_eq!(unique.len(), names.len());
    // On a new hero and on one who has everything. An action may refuse, but
    // it always says why and leaves a game that goes on.
    for start in ["jump.start", "jump.vessel"] {
        for name in &names {
            let mut s = tester();
            act(&mut s, start);
            let row = rows::all(&s).into_iter().find(|row| row.id == *name);
            let row = row.unwrap();
            let mut commands = vec![name.clone()];
            if let (Some(low), Some(high)) = (row.stops.first(), row.stops.last()) {
                commands = vec![format!("{name}:{low}"), format!("{name}:{high}")];
            }
            for command in commands {
                let frame = act(&mut s, &command);
                assert!(!note(&frame).contains("There is no action"), "{command}");
                for _ in 0..3 {
                    s.step();
                }
            }
        }
    }
}

#[test]
fn the_hero_menu_keeps_large_ranks_and_attributes() {
    let mut s = tester();
    s.state.prestige_rank = u64::MAX;
    quest::fixtures::set_attributes(&mut s.state, u64::MAX);
    let rows = rows::tab(&s, 1);
    for id in ["prestige", "attributes"] {
        let row = rows.iter().find(|r| r.id == id).unwrap();
        assert_eq!(row.value, "18,446,744,073,709,551,615");
    }
    let before = s.state.character_level;
    assert!(s.debug_press("ready").is_err());
    assert_eq!(s.state.character_level, before);
    s.debug_set("attributes", 5_000_000_000).unwrap();
    assert_eq!(
        s.state
            .attributes
            .get(quest::character::AttributeType::Strength),
        5_000_000_000
    );
}

#[test]
fn a_hero_can_start_in_every_zone() {
    let mut s = tester();
    for zone in 1..=LAST_ZONE {
        s.input(&format!("Debug:Do:jump.zone:{zone}"));
        let place = &s.state.zone_progression;
        assert_eq!(place.current_zone_id, zone);
        assert!(place.is_zone_unlocked(zone));
        assert_eq!(jump::missing(&s, zone), "");
        assert_eq!(s.state.character_level, jump::mark(zone).level);
        assert!(s.achievements.modal_queue.is_empty());
        s.step();
        let fight = &s.state.combat_state;
        assert_eq!(fight.player_current_hp, fight.player_max_hp, "Zone {zone}");
    }
}

/// The point of a jump is an honest look at the zone. A hero who keeps dying,
/// or who can't win, shows a tester nothing.
#[test]
fn heroes_hold_their_own_where_they_land() {
    let try_out = |zone: u32| {
        let (mut kills, mut deaths) = (0, 0);
        for _ in 0..5 {
            let mut s = tester();
            s.input(&format!("Debug:Do:jump.zone:{zone}"));
            for _ in 0..1000 {
                for event in s.tick_game() {
                    match event {
                        TickEvent::EnemyDefeated { .. } => kills += 1,
                        TickEvent::PlayerDied => deaths += 1,
                        _ => (),
                    }
                }
                s.ui.overlay = GameOverlay::None;
                s.state.active_fishing = None;
                s.state.active_dungeon = None;
            }
        }
        // Luck with items decides a few fights. Losing every other one is not luck.
        (kills < 40 || deaths * 2 > kills).then_some((zone, kills, deaths))
    };
    // Five sets of bad items happen once in a long while, but not twice running.
    let poor: Vec<_> = (1..=LAST_ZONE)
        .filter_map(|zone| try_out(zone).and_then(|_| try_out(zone)))
        .collect();
    assert!(poor.is_empty(), "Zone, kills and deaths: {poor:?}");
}

/// Skip ahead from a chapter and return the popup that stopped the skip.
fn next_moment(s: &mut Session) -> GameOverlay {
    s.debug.cheats.immortal = true;
    s.debug.cheats.one_hit = true;
    act(s, "skip.find");
    while s.debug.clock.progress().is_some() {
        s.step();
    }
    assert!(!s.debug.open, "{}", s.debug.note);
    std::mem::replace(&mut s.ui.overlay, GameOverlay::None)
}

fn moment(chapter: &str, wanted: fn(&GameOverlay) -> bool) {
    let mut s = tester();
    act(&mut s, &format!("jump.{chapter}"));
    assert!(!s.debug.open);
    // Something else can come first, such as a Leviathan on the line.
    let found = (0..6).any(|_| wanted(&next_moment(&mut s)));
    assert!(found, "{chapter} never showed its moment");
}

#[test]
fn chapters_lead_to_the_moment_they_promise() {
    use GameOverlay::*;
    type Wanted = fn(&GameOverlay) -> bool;
    let region: Wanted = |o| matches!(o, FractureRegionUnlock { .. });
    let pattern: Wanted = |o| matches!(o, PatternMilestoneUnlock { .. });
    let mut all: Vec<(&str, Wanted)> = vec![
        ("haven", |o| matches!(o, HavenDiscovery)),
        ("soulforge", |o| matches!(o, SoulforgeDiscovery)),
        ("soulforge", |o| matches!(o, StormglassDiscovery)),
        ("expanse", |o| matches!(o, DeepDiscovery)),
        ("wound", |o| matches!(o, LoomDiscovery)),
    ];
    all.extend(["fault", "mirror", "mouth", "throne", "reach"].map(|name| (name, region)));
    all.extend(["wilds", "frontier", "unravel", "design", "final"].map(|name| (name, pattern)));
    std::thread::scope(|scope| {
        for (chapter, wanted) in all {
            scope.spawn(move || moment(chapter, wanted));
        }
    });
}

/// Unreal shows a scene for each of these, by this name.
#[test]
fn the_big_moments_are_told_to_unreal() {
    fn told(s: &Session, name: &str) -> bool {
        let frame: Value = serde_json::from_slice(s.frame.as_bytes()).unwrap();
        let told = frame["moments"]["told"].as_array().unwrap();
        told.iter().any(|row| row[1] == name)
    }
    fn playing(chapter: &str) -> Session {
        let mut s = tester();
        act(&mut s, &format!("jump.{chapter}"));
        s.debug.cheats.one_hit = true;
        s.debug.cheats.immortal = true;
        s
    }
    let mut s = playing("prestige");
    send(&mut s, &["Text:p"]);
    assert!(!told(&s, "FirstPrestige"));
    send(&mut s, &["Text:y"]);
    assert!(told(&s, "FirstPrestige"));
    let mut s = playing("ascend");
    send(&mut s, &["Text:u"]);
    assert!(!told(&s, "FirstAscension"));
    send(&mut s, &["Text:y"]);
    assert!(told(&s, "FirstAscension"));
    for (chapter, name) in [("citadel", "StormsEnd"), ("last", "LastBoss")] {
        let mut s = playing(chapter);
        let found = (0..20_000).any(|_| {
            s.step();
            s.ui.overlay = GameOverlay::None;
            told(&s, name)
        });
        assert!(found, "{chapter} never told of {name}");
    }
}

#[test]
fn a_squad_that_fails_is_sent_again() {
    for chapter in ["mouth", "wound"] {
        let mut s = tester();
        act(&mut s, &format!("jump.{chapter}"));
        s.deep.session.active_missions.clear();
        s.step();
        assert_eq!(s.deep.session.active_missions.len(), 1, "{chapter}");
        // Any other start is not about that mission.
        act(&mut s, "jump.zone3");
        (0..3).for_each(|_| s.step());
        assert!(s.deep.session.active_missions.is_empty(), "{chapter}");
    }
}

/// The hero can wander into a dungeon or stop to fish on the way.
fn play_until(s: &mut Session, done: fn(&Session) -> bool) {
    for _ in 0..20_000 {
        if done(s) {
            return;
        }
        s.step();
        s.ui.overlay = GameOverlay::None;
    }
    panic!("It never happened");
}

fn boss_fight(chapter: &str, zone: u32, part: u32) -> (bool, usize) {
    let mut s = tester();
    act(&mut s, &format!("jump.{chapter}"));
    assert!(!s.has_panel() && s.debug.note.contains("boss"));
    assert!(
        s.achievements.total_bosses_defeated > 30,
        "not a first boss"
    );
    let mut stood = 0;
    for _ in 0..3000 {
        let foe = s.state.combat_state.current_enemy.is_some();
        stood += usize::from(foe && s.state.zone_progression.fighting_boss);
        s.tick_game();
        s.ui.overlay = GameOverlay::None;
        if s.state.zone_progression.is_boss_defeated(zone, part) {
            return (true, stood);
        }
        if s.state.consecutive_deaths > 0 {
            break;
        }
    }
    (false, stood)
}

/// No cheats here. A tester should see these fights as a player does.
#[test]
fn the_great_bosses_can_be_beaten() {
    const FIGHTS: usize = 12;
    let cpus = std::thread::available_parallelism().map_or(1, usize::from);
    let workers = std::env::var("RUST_TEST_THREADS")
        .ok()
        .and_then(|n| n.parse::<usize>().ok())
        .unwrap_or(cpus)
        .clamp(1, cpus.min(FIGHTS));
    for (chapter, zone, part) in [("citadel", 10, 4), ("last", 50, 5)] {
        // Rolling suitable gear takes a variable number of practice fights.
        // Claim one result at a time, then run the whole hero on that thread.
        let mut fights = [None; FIGHTS];
        let pending = std::sync::Mutex::new(fights.iter_mut());
        std::thread::scope(|scope| {
            for _ in 0..workers {
                scope.spawn(|| {
                    for result in std::iter::from_fn(|| pending.lock().unwrap().next()) {
                        *result = Some(boss_fight(chapter, zone, part));
                    }
                });
            }
        });
        let fights = fights.map(|fight| fight.expect("every hero must fight"));
        let wins = fights.iter().filter(|(won, _)| *won).count();
        let stood: usize = fights.iter().map(|(_, ticks)| ticks).sum();
        assert!(wins >= 8, "{chapter}: {wins} of {FIGHTS}");
        // Long enough to see it, on average.
        assert!(
            stood >= FIGHTS * 30,
            "{chapter}: {stood} ticks in {FIGHTS} fights"
        );
    }
}

#[test]
fn the_other_chapters_stop_where_they_say() {
    let mut s = tester();
    act(&mut s, "jump.prestige");
    assert!(quest::character::prestige::can_prestige(&s.state));
    act(&mut s, "jump.forge");
    let (caught, rank, ready) =
        quest::haven::can_forge_stormbreaker(&s.achievements, s.state.prestige_rank);
    assert!(caught && rank && ready && s.haven.has_storm_forge());
    act(&mut s, "jump.citadel");
    assert!(!s.state.zone_progression.is_zone_unlocked(11));
    s.debug.cheats.one_hit = true;
    s.debug.cheats.immortal = true;
    play_until(&mut s, |s| s.state.zone_progression.is_boss_defeated(10, 4));
    act(&mut s, "jump.last");
    assert!(!s.state.vessel_signal_discovered);
    play_until(&mut s, |s| s.state.vessel_signal_discovered);
    act(&mut s, "jump.vessel");
    assert!(quest::vessel::can_launch(&s.state, 28));
    act(&mut s, "jump.leviathan");
    assert!(s.state.active_fishing.is_some());
    assert_eq!(s.state.fishing.rank, 40);
    act(&mut s, "jump.start");
    assert_eq!(s.state.character_level, 1);
    assert!(!s.haven.discovered && !s.loom.persistent.discovered);
    assert!(s.achievements.unlocked.is_empty());
}

#[test]
fn undo_returns_everything_in_order() {
    let mut s = tester();
    act(&mut s, "jump.zone3");
    let level = s.state.character_level;
    act(&mut s, "jump.vessel");
    act(&mut s, "level:500");
    act(&mut s, "level:750");
    let frame = act(&mut s, "undo");
    // Two steps on one row are one change.
    assert_eq!(s.state.character_level, jump::mark(50).level);
    assert!(note(&frame).contains("Level"));
    act(&mut s, "undo");
    assert_eq!(s.state.character_level, level);
    assert!(!s.loom.persistent.discovered);
    act(&mut s, "undo");
    assert_eq!(s.state.character_level, 1);
    assert_eq!(note(&act(&mut s, "undo")), "There is nothing to undo");
    // Only starting in a zone is a change. Looking for one is not.
    s.input("Debug:Open");
    s.input("Debug:Tab:0");
    let frame = send(&mut s, &["Debug:Nudge:0:1"]);
    assert_eq!(s.debug.picks.zone, 2);
    assert_eq!(frame["debug"]["undo"], "");
}

#[test]
fn a_refused_change_leaves_no_trace() {
    let mut s = tester();
    let frame = act(&mut s, "loom.finish");
    assert_eq!(note(&frame), "The Loom has not been found");
    assert_eq!(frame["debug"]["undo"], "");
    assert_eq!(note(&act(&mut s, "win")), "There is no fight right now");
}

#[test]
fn speed_plays_every_moment_in_between() {
    let mut s = tester();
    act(&mut s, "jump.zone3");
    // Quest counts ten ticks to a second of play.
    let mut seconds_in_ten_frames = |speed: usize| {
        act(&mut s, &format!("speed:{speed}"));
        let before = s.state.play_time_seconds;
        (0..10).for_each(|_| s.step());
        s.state.play_time_seconds - before
    };
    assert_eq!(seconds_in_ten_frames(1), 1);
    assert_eq!(seconds_in_ten_frames(4), 10);
    assert_eq!(seconds_in_ten_frames(0), 0);
}

#[test]
fn rewinding_moves_only_running_loom_clocks() {
    let mut s = tester();
    s.rewind(1000);
    assert_eq!(s.loom.persistent.advanced_to_ms, 0);
    quest::loom::complete_discovery(&mut s.loom);
    let before = UtcTime::now().as_millis();
    s.rewind(1000);
    let start = s.loom.persistent.advanced_to_ms;
    assert!((before..=UtcTime::now().as_millis()).contains(&(start + 1000)));
    s.loom.persistent.wr_pr_last_granted_at = start / 1000;
    s.rewind(1250);
    assert_eq!(s.loom.persistent.advanced_to_ms, start - 1250);
    assert_eq!(s.loom.persistent.wr_pr_last_granted_at, start / 1000 - 1);
    s.rewind(-1250);
    assert_eq!(s.loom.persistent.advanced_to_ms, start);
    assert_eq!(s.loom.persistent.wr_pr_last_granted_at, start / 1000);
}

#[test]
fn skipping_time_moves_the_clocks_on_the_wall() {
    let mut s = tester();
    act(&mut s, "jump.vessel");
    act(&mut s, "deep.finish");
    jump::refresh_missions(&mut s.deep);
    let now = UtcTime::now();
    let core = quest::achievements::AchievementId::PowerCoreI;
    let granted = s.deep.persistent.power_core_last_granted[&core];
    let pool = s.deep.session.recruit_pool.refreshed_at;
    act(&mut s, "skip.600");
    assert!(s.debug_view()["skipped"].is_number());
    let mut steps = 0;
    while s.debug.clock.progress().is_some() {
        s.step();
        steps += 1;
        assert!(steps < 2000, "the skip never ended");
    }
    let moved = granted - s.deep.persistent.power_core_last_granted[&core];
    assert!((595..=605).contains(&moved), "{moved}");
    let moved = (pool - s.deep.session.recruit_pool.refreshed_at).as_secs();
    assert!((595..=605).contains(&moved), "{moved}");
    assert!(
        (now.as_millis()..=UtcTime::now().as_millis()).contains(&s.loom.persistent.advanced_to_ms)
    );
    assert!(
        s.debug.note.starts_with("Played 10 minutes"),
        "{}",
        s.debug.note
    );
}

#[test]
fn popups_close_themselves_only_when_asked() {
    let mut s = tester();
    act(&mut s, "popup.9");
    (0..20).for_each(|_| s.step());
    assert_eq!(s.state.play_time_seconds, 0);
    act(&mut s, "popups");
    (0..20).for_each(|_| s.step());
    assert_eq!(s.state.play_time_seconds, 2);
    assert!(matches!(s.ui.overlay, GameOverlay::None));
    // A question still waits for its answer.
    act(&mut s, "popup.11");
    s.step();
    assert!(matches!(s.ui.overlay, GameOverlay::PrestigeConfirm));
}

#[test]
fn keys_and_clicks_drive_the_same_menu() {
    let mut s = tester();
    let frame = send(&mut s, &["Debug:Toggle"]);
    assert_eq!(frame["debug"]["open"], true);
    assert_eq!(frame["debug"]["tabs"].as_array().unwrap().len(), TABS.len());
    // Search finds a row on another page, and a typed number is exact.
    let mut frame = Value::Null;
    for key in ["Text:l", "Text:e", "Text:v", "Text:e", "Text:l"] {
        frame = send(&mut s, &[key]);
    }
    assert_eq!(frame["debug"]["filter"], "level");
    send(&mut s, &["Escape"]);
    send(
        &mut s,
        &["Debug:Tab:1", "Text:1", "Text:2", "Text:3", "Enter"],
    );
    assert_eq!(s.state.character_level, 123);
    send(&mut s, &["Right"]);
    assert_eq!(s.state.character_level, 150);
    send(&mut s, &["Debug:Nudge:0:-1"]);
    assert_eq!(s.state.character_level, 100);
    // A page, a popup and the game itself never see a key meant for the menu.
    send(&mut s, &["Text:p", "Escape", "Escape"]);
    assert!(!s.debug.open && !s.has_panel());
    // Starting something shows it.
    let frame = act(&mut s, "play.0");
    assert_eq!(frame["debug"]["open"], false);
    assert!(frame["panel"]["board"].is_object());
}

#[test]
fn every_challenge_starts_and_ends() {
    for tier in [0, 3] {
        for index in 0..rows::TRIALS.len() {
            for ending in ["win", "lose", "draw"] {
                let mut s = tester();
                act(&mut s, &format!("tier:{tier}"));
                act(&mut s, &format!("play.{index}"));
                assert!(s.state.active_minigame.is_some(), "{index}");
                let frame = act(&mut s, &format!("game.{ending}"));
                let over = s.state.active_minigame.as_ref().unwrap().has_game_result();
                assert_eq!(over, note(&frame).is_empty(), "{index} {ending}");
                assert!(over || ending == "draw");
                if over {
                    // Quest ignores the key that was meant for the board.
                    let shown = std::time::Instant::now().checked_sub(BRIEFLY);
                    s.state.game_over_shown_at = shown;
                    send(&mut s, &["Enter"]);
                    assert!(s.state.active_minigame.is_none(), "{index} {ending}");
                }
            }
        }
    }
}

#[test]
fn every_model_can_be_worn() {
    let mut s = tester();
    act(&mut s, "jump.zone3");
    for slot in 0..crate::GEAR_SLOTS.len() {
        for (index, name) in rows::models(slot).iter().enumerate() {
            let frame = act(&mut s, &format!("gear.slot.{slot}:{index}"));
            let shown = frame["equipment"][slot][2].as_str().unwrap();
            assert_eq!(shown, if index == 0 { "" } else { name });
        }
    }
}

#[test]
fn dungeons_of_every_size_lead_to_their_boss() {
    for size in 0..rows::DUNGEONS.len() {
        let mut s = tester();
        act(&mut s, "jump.zone:12");
        act(&mut s, &format!("dungeon:{size}"));
        act(&mut s, "dungeon");
        assert_eq!(
            s.state.active_dungeon.as_ref().unwrap().size,
            rows::DUNGEONS[size]
        );
        act(&mut s, "dungeon.boss");
        s.debug.cheats.one_hit = true;
        s.debug.cheats.immortal = true;
        for _ in 0..300 {
            s.step();
            s.ui.overlay = GameOverlay::None;
            // The next kill can already lead to another dungeon.
            if s.achievements.total_dungeons_completed == 1 {
                break;
            }
        }
        assert_eq!(s.achievements.total_dungeons_completed, 1, "size {size}");
    }
}

#[test]
fn a_busy_tester_never_seems_to_have_been_away() {
    let (mut s, root) = stored("busy");
    s.with_files(|s| {
        act(s, "jump.zone3");
        for action in ["popup.0", "play.4", "jump.zone3", "popups"].repeat(3) {
            // Quest marks the time when it saves by itself, every half minute.
            s.state.last_save_time -= 25;
            act(s, action);
            s.step();
            let shown = &s.ui.overlay;
            assert!(
                !matches!(shown, GameOverlay::OfflineWelcome { .. }),
                "{action}"
            );
        }
    });
    let _ = std::fs::remove_dir_all(root);
}

/// A saved account in its own folder, opened from the roster as a player would.
fn stored(name: &str) -> (Session, std::path::PathBuf) {
    let root = std::env::temp_dir().join(format!("quest-debug-{name}-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&root);
    let saves = root.join("Saved/QuestProfiles");
    std::fs::create_dir_all(&saves).unwrap();
    let mut s = tester();
    s.start_synced_roster(&saves, root.join("nowhere"), false, None)
        .unwrap();
    s.debug.points = points::Shelf::beside(&saves);
    (s, root)
}

#[test]
fn the_menu_makes_a_hero_and_keeps_moments() {
    let (mut s, root) = stored("points");
    assert!(s.ui.profiles.lobby.is_some());
    s.with_files(|s| {
        act(s, "jump.wound");
        assert!(s.ui.profiles.lobby.is_none());
        assert_eq!(s.state.character_name, "Tester");
        let kept = s.deep.session.active_missions[0].ends_at;
        let frame = act(s, "point");
        assert!(
            note(&frame).starts_with("Saved this moment"),
            "{}",
            note(&frame)
        );
        act(s, "jump.start");
        assert!(!s.deep.persistent.discovered);
        let frame = act(s, "point.0");
        assert!(note(&frame).starts_with("Back to"), "{}", note(&frame));
        assert_eq!(s.state.zone_progression.current_zone_id, 26);
        assert_eq!(s.state.character_name, "Tester");
        let now = s.deep.session.active_missions[0].ends_at;
        assert!((now - kept).as_secs().abs() <= 2);
        // Undo covers a loaded moment as well.
        act(s, "undo");
        assert_eq!(s.state.zone_progression.current_zone_id, 1);
    });
    // Only one hero exists, whatever was loaded.
    let heroes = s.ui.profiles.manager.as_ref().unwrap().list_characters();
    assert_eq!(heroes.unwrap().len(), 1);
    std::fs::remove_dir_all(root).unwrap();
}

#[test]
fn time_away_pays_out_like_a_real_absence() {
    let (mut s, root) = stored("away");
    s.with_files(|s| {
        act(s, "jump.vessel");
        s.step();
        let rank = s.state.prestige_rank;
        let frame = act(s, "away.28800");
        assert!(note(&frame).starts_with("Came back"), "{}", note(&frame));
        assert!(matches!(s.ui.overlay, GameOverlay::OfflineWelcome { .. }));
        assert!(s.state.prestige_rank > rank, "the power cores paid nothing");
        s.step();
        assert!(matches!(s.ui.overlay, GameOverlay::OfflineWelcome { .. }));
    });
    std::fs::remove_dir_all(root).unwrap();
}

#[test]
fn orders_never_confirm_deletion() {
    protected_edit("delete", &["D"]);
}

#[test]
fn orders_never_confirm_rename() {
    protected_edit("rename", &["R"]);
}

#[test]
fn orders_leave_unfinished_names_alone() {
    protected_edit("create", &["N", "Text:I"]);
}

fn protected_edit(page: &str, keys: &[&str]) {
    let (mut s, root) = stored(page);
    s.with_files(|s| {
        act(s, "jump.start");
        s.to_select();
        let before = send(s, keys);
        assert_eq!(before["panel"]["lobby"]["page"], page);
        let after = act(s, "level:100");
        assert_eq!(before["panel"]["lobby"], after["panel"]["lobby"]);
        let heroes =
            s.ui.profiles
                .manager
                .as_ref()
                .unwrap()
                .list_characters()
                .unwrap();
        assert_eq!(heroes.len(), 1);
        assert_eq!(heroes[0].character_name, "Tester");
    });
    std::fs::remove_dir_all(root).unwrap();
}

#[test]
fn requested_boss_is_the_next_opponent() {
    for action in ["boss", "boss.last"] {
        let mut s = tester();
        s.step();
        s.state.combat_state.boss_fight_timer = 25.;
        act(&mut s, action);
        s.step();
        assert!(s.state.is_fighting_subzone_boss());
        assert!(s.state.combat_state.boss_fight_timer < 1.);
        let part = if action == "boss" {
            1
        } else {
            quest::zones::get_zone(1).unwrap().subzones.len() as u32
        };
        assert_eq!(s.state.zone_progression.current_subzone_id, part);
        let boss = quest::combat::enemy_generation::generate_boss_for_current_zone(
            1,
            part,
            &mut rand::rng(),
        );
        assert_eq!(s.state.combat_state.current_enemy.unwrap().name, boss.name);
    }
}

#[test]
fn lose_gives_the_enemy_the_next_blow() {
    let mut s = tester();
    s.step();
    act(&mut s, "immortal");
    act(&mut s, "heal");
    s.state.combat_state.player_attack_timer = 4.;
    act(&mut s, "lose");
    assert!(s.play().iter().any(|e| matches!(e, TickEvent::PlayerDied)));
}

#[test]
fn restarting_after_a_jump_keeps_earlier_progress() {
    let (mut s, root) = stored("restart");
    s.with_files(|s| {
        act(s, "jump.vessel");
        act(s, "jump.start");
        assert!(s.save_warning().is_empty());
    });
    drop(s);
    let mut s = tester();
    s.start_synced_roster(
        &root.join("Saved/QuestProfiles"),
        root.join("nowhere"),
        false,
        None,
    )
    .unwrap();
    s.with_files(|s| {
        send(s, &["Enter"]);
        assert!(s.ui.profiles.lobby.is_none());
        assert!(!s.haven.discovered && !s.enhancement.discovered);
        assert!(!s.deep.persistent.discovered && !s.loom.persistent.discovered);
    });
    std::fs::remove_dir_all(root).unwrap();
}

#[test]
fn fresh_board_has_its_own_cooldown() {
    let mut s = tester();
    act(&mut s, "play.0");
    act(&mut s, "game.lose");
    s.state.game_over_shown_at = Some(std::time::Instant::now());
    act(&mut s, "play.1");
    assert!(s.state.active_minigame.is_some());
    assert!(s.state.game_over_shown_at.is_none());
}

#[test]
fn extractor_stores_follow_upgrades_and_downgrades() {
    let mut s = tester();
    for action in ["jump.vessel", "loom.level:20", "loom.level:1"] {
        act(&mut s, action);
        for node in &s.loom.persistent.nodes {
            assert_eq!(
                node.buffer_capacity,
                node.base_rate * quest::loom::logic::node_level_multiplier(node.level) * 10.
            );
            assert!(node.buffer <= node.buffer_capacity);
        }
        act(&mut s, "loom.fill");
    }
}

#[test]
fn vessel_loadout_beats_the_last_road_without_relying_on_reflection() {
    use quest::core::constants::{
        ENEMY_STAT_VARIANCE_MAX, ENEMY_STAT_VARIANCE_MIN, ZONE_ENEMY_STATS,
    };

    let mut s = tester();
    act(&mut s, "jump.vessel");
    let gear = s.state.equipment.clone();
    let zone = quest::zones::get_zone(LAST_ZONE).unwrap();
    let part = zone.subzones.last().unwrap();
    let depth = u64::from(part.depth - 1);
    let (hp, hp_step, damage, damage_step, ..) = ZONE_ENEMY_STATS[LAST_ZONE as usize - 1];
    let max_hp = ((hp + hp_step * depth) as f64 * ENEMY_STAT_VARIANCE_MAX) as u64;

    // Low damage is the adverse roll for a hero relying on reflection.
    // Test both ends against the upper HP bound with the real combat tick.
    for variance in [ENEMY_STAT_VARIANCE_MIN, ENEMY_STAT_VARIANCE_MAX] {
        act(&mut s, "jump.vessel");
        assert!(
            s.state.equipment == gear,
            "Vessel gear changed on a fresh jump"
        );
        assert!(quest::vessel::can_launch(
            &s.state,
            s.loom.persistent.completed_pattern_count()
        ));
        assert_eq!(s.state.zone_progression.current_zone_id, LAST_ZONE);
        assert_eq!(s.state.zone_progression.current_subzone_id, part.id);
        assert!(s
            .state
            .zone_progression
            .is_boss_defeated(LAST_ZONE, part.id));
        assert!(!s.state.is_fighting_subzone_boss());
        quest::core::enemy_spawning::spawn_enemy_if_needed(&mut s.state, &mut rand::rng());
        let enemy = s.state.combat_state.current_enemy.as_mut().unwrap();
        enemy.max_hp = max_hp;
        enemy.current_hp = max_hp;
        enemy.damage = ((damage + damage_step * depth) as f64 * variance) as u64;
        let mut won = false;
        for _ in 0..600 {
            for event in s.tick_game() {
                match event {
                    TickEvent::EnemyDefeated { .. } => won = true,
                    TickEvent::EnemyAttack { .. }
                    | TickEvent::PlayerDied
                    | TickEvent::CombatRetreat { .. } => {
                        panic!("Vessel hero failed to win before the enemy struck at {variance}")
                    }
                    _ => (),
                }
            }
            if won {
                break;
            }
        }
        assert!(won);
    }
}

#[test]
fn vessel_gear_can_win_a_real_fight() {
    for _ in 0..64 {
        let mut s = tester();
        act(&mut s, "jump.vessel");
        assert!(s.state.vessel_signal_discovered);
        assert!((0..600).any(|_| s
            .tick_game()
            .iter()
            .any(|e| matches!(e, TickEvent::EnemyDefeated { .. }))));
    }
}

#[test]
fn switching_accounts_keeps_playtest_tools() {
    let (mut s, root) = stored("switch");
    let source = root.join("nowhere");
    std::fs::create_dir_all(&source).unwrap();
    let manager = quest::character::manager::CharacterManager::with_dir(source).unwrap();
    manager
        .save_character(&quest::fixtures::fresh("Iris", 0))
        .unwrap();
    for key in ["Tab", "Text:i", "Enter", "Enter", "Enter"] {
        s.with_files(|s| s.input(key));
    }
    let frame = send(&mut s, &["Debug:Open"]);
    assert_eq!(frame["panel"]["lobby"]["local"], false);
    assert_eq!(frame["debug"]["open"], true);
    std::fs::remove_dir_all(root).unwrap();
}

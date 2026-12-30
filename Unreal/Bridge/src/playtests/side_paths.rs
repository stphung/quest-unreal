//! Act I edge cases through the playable bridge. Only scenario setup uses
//! fixtures. Purchases, movement, combat, reports and challenge results go
//! through Quest's tick pipeline and the same controls as a live session.
use super::*;
use quest::{
    challenges::{DifficultyInfo, RuneDifficulty, RuneResult},
    character::manager::CharacterManager,
    core::clock::UtcTime,
    core::{
        constants::{BASE_MAX_FISHING_RANK, DUNGEON_FIGHT_TIMEOUT_SECONDS, TICKS_PER_SECOND},
        paths::with_save_dir,
    },
    dungeon::RoomType,
    enhancement::enhancement_cost,
    fishing::{generation::LEVIATHAN_REQUIRED_ENCOUNTERS, FishingState},
    fixtures,
    haven::{tier_cost, HavenRoomId},
    input::GameOverlay,
    stormglass::types::{CHRONO_SURGE_OPTIONS, INVOKE_TRIAL_COST, STORM_LURE_COST},
    TickEvent,
};
use rand::{rngs::StdRng, SeedableRng};
use serde_json::{json, Value};
use std::{collections::BTreeMap, fs, path::PathBuf};

#[path = "chained_fishing.rs"]
mod chained_fishing;
#[path = "fishing_prestige.rs"]
mod fishing_prestige;
#[path = "swift_fishing.rs"]
mod swift_fishing;

fn keys(s: &mut Session, sequence: &str) {
    s.with_files(|s| {
        for key in sequence.split_ascii_whitespace() {
            s.input(key);
        }
    })
}

fn frame(s: &mut Session, events: Vec<TickEvent>) -> Value {
    s.render(events);
    serde_json::from_slice(s.frame.as_bytes()).unwrap()
}

fn panel(s: &mut Session) -> Value {
    frame(s, vec![])["panel"].take()
}

fn dismiss(s: &mut Session) {
    for _ in 0..32 {
        if matches!(s.ui.overlay, GameOverlay::None) {
            return;
        }
        keys(s, "Enter");
    }
    panic!("Could not acknowledge queued notices");
}

fn veteran() -> Session {
    let mut s = Session::new();
    s.state = fixtures::endgame(
        "Aster",
        UtcTime::now().as_secs(),
        &mut StdRng::seed_from_u64(17),
    );
    s.enhancement.discovered = true;
    s
}

// No environment changes, home-directory discovery or access to the user's
// roster. Save through the real writer, select through the real lobby.
struct Account(PathBuf);
impl Account {
    fn new(s: &Session) -> Self {
        let tmp =
            std::env::temp_dir().join(format!("quest-branch-{:032x}", rand::random::<u128>()));
        crate::disk::private_dir(&tmp);
        let home = Self(tmp);
        let dir = home.dir();
        fs::create_dir_all(&dir).unwrap();
        with_save_dir(&dir, || {
            quest::main_helpers::persistence::save_files(
                &CharacterManager::new().unwrap(),
                &s.state,
                &s.achievements,
                &s.haven,
                &s.enhancement,
                &s.deep,
                &s.loom,
            );
        });
        home
    }
    fn dir(&self) -> PathBuf {
        self.0.join("Saved/QuestProfiles")
    }
    fn open(&self) -> Session {
        let mut s = Session::new();
        s.start_roster_from(&self.dir(), self.0.join("CLI"), false)
            .unwrap();
        keys(&mut s, "Enter");
        assert_eq!(s.state.character_name, "Aster");
        dismiss(&mut s);
        s
    }
}

impl Drop for Account {
    fn drop(&mut self) {
        let _ = fs::remove_dir_all(&self.0);
    }
}

fn close(s: Session) {
    // SAFETY: transfer sole ownership to the normal UE shutdown endpoint.
    unsafe { crate::quest_stop(Box::into_raw(Box::new(s))) }
}

#[test]
fn save_badge_waits_for_a_verified_write_and_disappears_on_a_conflict() {
    let mut ephemeral = veteran();
    ephemeral.save();
    assert_eq!(ephemeral.ui.save_badge(), ("", false));
    let account = Account::new(&ephemeral);
    let mut stale = account.open();
    let before = stale.state.last_save_time;
    stale.with_files(Session::save);
    let shown = frame(&mut stale, vec![]);
    assert!(shown["lastSaved"].as_str().unwrap().contains(':'));
    assert_eq!(shown["justSaved"], true);
    assert_eq!(stale.state.last_save_time, before);
    let mut current = account.open();
    current.with_files(Session::save);
    assert!(current.ui.profiles.save_warning.is_empty());
    stale.with_files(Session::save);
    let blocked = frame(&mut stale, vec![]);
    assert_eq!(blocked["lastSaved"], "");
    assert_eq!(blocked["justSaved"], false);
    assert!(!blocked["saveWarning"].as_str().unwrap().is_empty());
}

#[test]
fn closing_during_hammering_spends_nothing_until_the_blow_lands() {
    let account = Account::new(&veteran());
    let mut s = account.open();
    let start = s.state.prestige_rank;
    let cost = enhancement_cost(1);
    keys(&mut s, "S Enter Enter Escape");
    s.with_files(Session::step);
    assert_eq!(panel(&mut s)["forge"]["phase"], "Hammering");
    assert_eq!(s.state.prestige_rank, start);
    assert_eq!(s.enhancement.total_attempts, 0);
    close(s);
    let mut s = account.open();
    assert_eq!(
        (s.state.prestige_rank, s.enhancement.total_attempts),
        (start, 0)
    );
    assert_eq!(s.enhancement.levels[0], 0);
    keys(&mut s, "S Enter Enter");
    for _ in 1..quest::main_helpers::soulforge::HAMMER_TICKS {
        s.with_files(Session::step);
        assert_eq!(s.enhancement.total_attempts, 0);
    }
    s.with_files(Session::step);
    // The first level is guaranteed by the source game.
    assert_eq!(s.enhancement.levels[0], 1);
    assert_eq!(s.enhancement.total_attempts, 1);
    assert_eq!(s.state.prestige_rank, start - cost);
    // Skip the shutdown save so only the hammer tick can have written the result.
    drop(s);
    let s = account.open();
    assert_eq!(s.enhancement.levels[0], 1);
    assert_eq!(s.enhancement.total_attempts, 1);
    assert_eq!(s.state.prestige_rank, start - cost);
}

#[test]
fn the_worker_can_see_a_go_search_behind_an_overlay() {
    let mut p = Play::enter(&Kind::Go, 0);
    p.key("Enter");
    assert_eq!(frame(&mut p.s, vec![])["opponentThinking"], true);
    p.s.ui.overlay = GameOverlay::HavenDiscovery;
    let shown = frame(&mut p.s, vec![]);
    assert_eq!(shown["panel"]["decision"]["mode"], "HavenDiscovery");
    assert_eq!(shown["opponentThinking"], true);
    assert_eq!(p.s.tick, 0);
}

#[test]
fn quitting_a_paid_trial_does_not_create_a_win_or_duplicate_invitation() {
    let account = Account::new(&veteran());
    let mut s = account.open();
    let before = s.state.stormglass;
    keys(&mut s, "G Enter Y");
    assert_eq!(s.state.stormglass, before - INVOKE_TRIAL_COST);
    assert_eq!(panel(&mut s)["exchange"]["phase"], "InvokeTrialRolling");
    close(s);
    let mut s = account.open();
    assert_eq!(s.state.stormglass, before - INVOKE_TRIAL_COST);
    assert_eq!(s.achievements.total_minigame_wins, 0);
    assert!(s.state.challenge_menu.challenges.is_empty());
    assert!(s.state.active_minigame.is_none());
    assert!(panel(&mut s).is_null());
}

#[derive(Debug, Clone, Copy)]
enum Exit {
    Normal,
    Skip,
    Menu,
    Shutdown,
}

fn surge(exit: Exit) {
    let account = Account::new(&veteran());
    let mut s = account.open();
    let (ticks, cost, _) = CHRONO_SURGE_OPTIONS[0];
    let seconds = ticks / u64::from(TICKS_PER_SECOND);
    let started = s.state.play_time_seconds;
    let funds = s.state.stormglass;
    keys(&mut s, "G Down Enter Enter");
    assert!(s.state.chrono_surge_active);
    assert_eq!(s.state.stormglass, funds - cost);
    s.with_files(Session::step);
    let partial = s.state.play_time_seconds - started;
    assert!(partial > 0 && partial < seconds);
    match exit {
        Exit::Normal => {
            for _ in 0..ticks {
                if !s.state.chrono_surge_active {
                    break;
                }
                s.with_files(Session::step);
            }
        }
        Exit::Skip => keys(&mut s, "Escape"),
        Exit::Menu => {
            keys(&mut s, "Quit");
            assert!(s.ui.quit);
        }
        Exit::Shutdown => {}
    }
    if !matches!(exit, Exit::Shutdown) {
        assert!(!s.state.chrono_surge_active);
        assert_eq!(panel(&mut s)["exchange"]["phase"], "Summary");
        assert_eq!(s.state.play_time_seconds - started, seconds);
    }
    close(s);
    let s = account.open();
    let elapsed = s.state.play_time_seconds - started;
    eprintln!(
        "{exit:?}: first batch {partial}s, reloaded {elapsed}/{seconds}s, paid {} SG",
        funds - s.state.stormglass
    );
    assert_eq!(s.state.stormglass, funds - cost);
    assert!(!s.state.chrono_surge_active);
    assert_eq!(
        elapsed, seconds,
        "closing the game lost unplayed paid surge time"
    );
    close(s);
    assert_eq!(account.open().state.play_time_seconds - started, seconds);
}

#[test]
fn completed_and_skipped_surges_save_all_ticks_once() {
    surge(Exit::Normal);
    surge(Exit::Skip);
}

#[test]
fn shutdown_during_a_paid_surge_preserves_the_remaining_time() {
    surge(Exit::Shutdown);
    surge(Exit::Menu);
}

fn maze_start() -> Session {
    let mut init = veteran();
    fixtures::advance_to_zone(&mut init.state, 1, 1);
    init.state.active_dungeon = Some(quest::dungeon::generation::generate_dungeon(
        init.state.character_level,
        init.state.prestige_rank,
        init.state.zone_progression.current_zone_id,
        &mut rand::rng(),
    ));
    init
}

#[test]
fn dungeon_navigation_keeps_the_key_across_resume_and_clears_only_after_the_boss() {
    let init = maze_start();
    let account = Account::new(&init);
    let mut s = account.open();
    let mut moves = 0;
    let mut key = false;
    let mut boss = false;
    let mut treasure = 0;
    let capture = std::env::var("QUEST_CAPTURE_FIXTURES").as_deref() == Ok("1");
    let mut recording = Shots::new();
    for _ in 0..30_000 {
        let maze = s
            .state
            .active_dungeon
            .as_ref()
            .expect("dungeon unexpectedly closed");
        let (x, y) = maze.player_position;
        let exits = maze.get_connected_neighbors(x, y);
        let xp = maze.xp_earned;
        let items = maze.collected_items.len();
        let events = s.with_files(Session::tick_game);
        if capture {
            recording.insert(
                format!("Walk{:05}", recording.len()),
                frame(&mut s, events.clone()),
            );
        }
        for event in &events {
            match event {
                TickEvent::DungeonRoomEntered { room_type, .. } => {
                    let dungeon = s.state.active_dungeon.as_ref().unwrap();
                    let to = dungeon.player_position;
                    assert!(
                        exits.contains(&to),
                        "walked through a wall: {x},{y} to {to:?}"
                    );
                    assert_eq!(dungeon.current_room().unwrap().room_type, *room_type);
                    assert!(dungeon.rooms_cleared as usize <= dungeon.room_count());
                    moves += 1;
                    if *room_type == RoomType::Boss {
                        assert!(dungeon.has_key && key);
                        boss = true;
                    }
                    let hud = frame(&mut s, vec![]);
                    assert_eq!(hud["dungeon"]["player"], json!(to));
                    assert_eq!(hud["dungeon"]["room"], format!("{room_type:?}"));
                }
                TickEvent::DungeonTreasureFound { .. } => treasure += 1,
                TickEvent::DungeonKeyFound => {
                    assert!(!key && !boss);
                    assert!(events
                        .iter()
                        .any(|e| matches!(e, TickEvent::DungeonEliteDefeated { .. })));
                    key = true;
                    let here = s.state.active_dungeon.as_ref().unwrap().player_position;
                    close(s);
                    s = account.open();
                    let d = s.state.active_dungeon.as_ref().unwrap();
                    assert_eq!(d.player_position, here);
                    assert!(d.has_key && d.current_room_cleared);
                    assert_eq!(frame(&mut s, vec![])["dungeon"]["key"], true);
                }
                TickEvent::DungeonBossDefeated {
                    xp_gained,
                    bonus_xp,
                    total_xp,
                    items_collected,
                    ..
                } => {
                    assert!(key && boss && moves > 0);
                    assert_eq!(*total_xp, xp + xp_gained + bonus_xp);
                    assert_eq!(*items_collected, items);
                    assert_eq!(s.achievements.total_dungeons_completed, 1);
                    assert!(s.state.active_dungeon.is_none());
                    assert!(frame(&mut s, vec![])["dungeon"].is_null());
                    close(s);
                    let mut reopened = account.open();
                    assert!(reopened.state.active_dungeon.is_none());
                    assert_eq!(reopened.achievements.total_dungeons_completed, 1);
                    if capture {
                        fs::create_dir_all("../Saved/ArtReview").unwrap();
                        fs::write(
                            "../Saved/ArtReview/MazeWalk.json",
                            serde_json::to_vec(&recording).unwrap(),
                        )
                        .unwrap();
                        let mut exit: Shots = recording.into_iter().rev().take(18).collect();
                        let last = exit.len();
                        let fought = exit.values().last().unwrap()["encounter"].as_u64().unwrap();
                        for i in 0..55 {
                            dismiss(&mut reopened);
                            let events = reopened.with_files(Session::tick_game);
                            let mut shot = frame(&mut reopened, events);
                            // Opening the save starts this count over. Unreal would
                            // take the same number for the same, surviving boss.
                            let count = shot["encounter"].as_u64().unwrap();
                            shot["encounter"] = json!(fought + count);
                            exit.insert(format!("Y{:05}", last + i), shot);
                        }
                        fs::write(
                            "../Saved/ArtReview/VictoryRoad.json",
                            serde_json::to_vec(&exit).unwrap(),
                        )
                        .unwrap();
                    }
                    eprintln!("Dungeon cleared after {moves} connected room changes, {treasure} treasures and one reload with the key");
                    return;
                }
                TickEvent::PlayerDiedInDungeon | TickEvent::DungeonFailed => {
                    panic!("unexpected loss")
                }
                _ => {}
            }
        }
        dismiss(&mut s);
    }
    panic!("Dungeon failed to resolve");
}

#[test]
fn sleipnir_traverses_consecutive_cleared_rooms_and_defeats_the_boss() {
    use quest::{
        dungeon::{RoomState, ROOM_MOVE_INTERVAL, ROOM_TRAVEL_INTERVAL},
        god_items::{equipped_god_item_dungeon_speed_percent, GodItemId},
    };
    use std::collections::HashSet;

    let capture = std::env::var("QUEST_CAPTURE_FIXTURES").as_deref() == Ok("1");
    // A linear floor can lead directly to the boss. Play entire generated
    // floors until one contains a run of quick returns, without stitching
    // scenes together, changing the map or steering the auto-explorer.
    for attempt in 1..=32 {
        let mut s = maze_start();
        fixtures::equip_god_item(&mut s.state, GodItemId::Sleipnir);
        s.state.invalidate_derived_stats();
        let speed = equipped_god_item_dungeon_speed_percent(&s.state.equipment);
        assert!(speed > 0.);
        let ticks = |seconds: f64| {
            let interval = seconds * (1. - speed / 100.);
            (interval * 1000. / quest::TICK_INTERVAL_MS as f64).ceil() as usize
        };
        let (explore, retrace) = (ticks(ROOM_MOVE_INTERVAL), ticks(ROOM_TRAVEL_INTERVAL));
        assert!(retrace < explore);
        let entrance = s.state.active_dungeon.as_ref().unwrap().entrance_position;
        let mut visited = HashSet::from([entrance]);
        let mut walk = Shots::new();
        let (mut walking, mut last_entry, mut streak, mut longest) = (0, 0, 0, 0);
        let (mut key, mut boss) = (false, false);
        let mut returns = Vec::new();
        for tick in 0..30_000 {
            let d = s.state.active_dungeon.as_ref().expect("unexpected exit");
            let (x, y) = d.player_position;
            let exits = d.get_connected_neighbors(x, y);
            let (xp, items) = (d.xp_earned, d.collected_items.len());
            // Combat occupies real simulation ticks, but movement starts
            // only on the tick after a room has been cleared.
            walking += usize::from(d.current_room_cleared);
            let events = s.tick_game();
            assert_eq!(s.state.cached_god_item_bonuses.dungeon_speed_percent, speed);
            let entered = events.iter().find_map(|e| match e {
                TickEvent::DungeonRoomEntered { room_type, .. } => Some(*room_type),
                _ => None,
            });
            if let Some(d) = s.state.active_dungeon.as_ref() {
                assert_eq!(d.player_position != (x, y), entered.is_some());
            }
            if let Some(kind) = entered {
                let d = s.state.active_dungeon.as_ref().unwrap();
                let here = d.player_position;
                let room = d.current_room().unwrap();
                assert!(exits.contains(&here));
                assert_eq!(room.room_type, kind);
                let returning = !visited.insert(here);
                assert_eq!(returning, room.state == RoomState::Cleared);
                assert_eq!(d.is_traveling, returning);
                assert_eq!(
                    d.rooms_cleared as usize + usize::from(!returning),
                    visited.len()
                );
                assert_eq!(walking, if returning { retrace } else { explore });
                if returning {
                    assert!(d.current_room_cleared && s.state.combat_state.current_enemy.is_none());
                    if streak > 0 {
                        assert_eq!(tick - last_entry, retrace);
                    }
                    returns.push(tick);
                    streak += 1;
                    longest = longest.max(streak);
                } else {
                    streak = 0;
                }
                if kind == RoomType::Boss {
                    assert!(key && d.has_key && !boss);
                    boss = true;
                }
                last_entry = tick;
                walking = 0;
                let hud = frame(&mut s, vec![]);
                assert_eq!(hud["dungeon"]["player"], json!(here));
                assert_eq!(hud["dungeon"]["moving"], returning);
                assert_eq!(hud["dungeon"]["swift"], speed > 0.);
                assert!(hud["equipment"]
                    .as_array()
                    .unwrap()
                    .iter()
                    .any(|slot| slot[2] == "Sleipnir"));
            }
            if events
                .iter()
                .any(|e| matches!(e, TickEvent::DungeonKeyFound))
            {
                assert!(!key && !boss);
                assert!(events
                    .iter()
                    .any(|e| matches!(e, TickEvent::DungeonEliteDefeated { .. })));
                key = true;
            }
            if capture {
                walk.insert(format!("Walk{tick:05}"), frame(&mut s, events.clone()));
            }
            if let Some(TickEvent::DungeonBossDefeated {
                xp_gained,
                bonus_xp,
                total_xp,
                items_collected,
                ..
            }) = events
                .iter()
                .find(|e| matches!(e, TickEvent::DungeonBossDefeated { .. }))
            {
                assert!(boss && key && s.state.active_dungeon.is_none());
                assert_eq!(*total_xp, xp + xp_gained + bonus_xp);
                assert_eq!(*items_collected, items);
                assert_eq!(s.achievements.total_dungeons_completed, 1);
                if longest < 3 {
                    break;
                }
                eprintln!("Sleipnir floor {attempt}, victory at tick {tick}, {} distinct rooms, {longest} consecutive returns, {explore}/{retrace} movement ticks. Return ticks {returns:?}", visited.len());
                if capture {
                    // Leave enough real post-victory ticks for the exit animation.
                    for _ in 0..4 * TICKS_PER_SECOND {
                        dismiss(&mut s);
                        let events = s.tick_game();
                        if s.state.active_dungeon.is_some() || s.state.active_fishing.is_some() {
                            break;
                        }
                        walk.insert(format!("Walk{:05}", walk.len()), frame(&mut s, events));
                    }
                    fs::create_dir_all("../Saved/ArtReview").unwrap();
                    fs::write(
                        "../Saved/ArtReview/QuickMaze.json",
                        serde_json::to_vec(&walk).unwrap(),
                    )
                    .unwrap();
                }
                return;
            }
            dismiss(&mut s);
        }
        assert_eq!(
            s.achievements.total_dungeons_completed, 1,
            "floor never resolved"
        );
    }
    panic!("no generated route contained three consecutive returns");
}

#[test]
fn dungeon_death_and_stalemate_are_distinct_safe_exits() {
    for retreat in [false, true] {
        let mut s = Session::new();
        fixtures::advance_to_zone(&mut s.state, 8, 1);
        fixtures::engage_enemy(&mut s.state);
        s.state.active_dungeon = Some(fixtures::dungeon_in_progress(8));
        s.state.prestige_rank = 1;
        if retreat {
            // A low damage, high defence foe forces a full-length fight.
            // Do not manipulate the clock, attack timers or exit conditions.
            s.state.combat_state.current_enemy.as_mut().unwrap().damage = 1;
        }
        let timeout = (DUNGEON_FIGHT_TIMEOUT_SECONDS * f64::from(TICKS_PER_SECOND)) as usize;
        let mut elapsed = 0;
        loop {
            elapsed += 1;
            let events = s.tick_game();
            assert!(elapsed <= timeout + 1, "never left the dungeon");
            if s.state.active_dungeon.is_some() {
                dismiss(&mut s);
                continue;
            }
            assert_eq!(s.state.prestige_rank, 1);
            assert_eq!(s.achievements.total_dungeons_completed, 0);
            assert_eq!(
                s.state.combat_state.player_current_hp,
                s.state.combat_state.player_max_hp
            );
            assert_eq!(
                events
                    .iter()
                    .any(|e| matches!(e, TickEvent::PlayerDiedInDungeon)),
                !retreat
            );
            assert_eq!(
                events.iter().any(|e| matches!(e, TickEvent::DungeonFailed)),
                retreat
            );
            assert_eq!(
                events
                    .iter()
                    .any(|e| matches!(e, TickEvent::CombatRetreat { .. })),
                retreat
            );
            assert_eq!(
                s.state.zone_progression.current_zone_id,
                if retreat { 7 } else { 8 }
            );
            assert_eq!(elapsed >= timeout, retreat);
            let hud = frame(&mut s, events);
            assert!(hud["dungeon"].is_null());
            let notice = hud["notice"].as_str().unwrap();
            assert!(
                notice.contains(if retreat { "Retreat" } else { "Fallen" }),
                "{notice}"
            );
            eprintln!("{notice} after {elapsed} ticks");
            break;
        }
    }
}

// Use the same tick orchestration as Session::tick_game, with a repeatable
// random stream for mission casualty rolls and rare catches.
fn seeded_tick(s: &mut Session, rng: &mut StdRng) -> Vec<TickEvent> {
    let mut result = crate::game_tick_with_context(
        &mut crate::TickContext {
            state: &mut s.state,
            tick_counter: &mut s.tick,
            haven: &mut s.haven,
            enhancement: &mut s.enhancement,
            deep: &mut s.deep,
            achievements: &mut s.achievements,
            loom: &mut s.loom,
            debug_mode: false,
        },
        rng,
    );
    s.finish_tick(&mut result);
    s.forge_tick();
    result.events
}

#[test]
fn lost_crew_stay_until_the_last_report_and_injured_crew_remain() {
    use quest::deep::{generate_mercenary, MercArchetype, MercQuality, MercStatus, MissionType};
    // Two squads due back at the same instant. The first attempted a
    // dangerous breakthrough, and the second ran supplies. The game itself
    // determines the outcomes and casualties.
    let init = (0..256)
        .find_map(|seed| {
            let mut rng = StdRng::seed_from_u64(seed);
            let mut s = veteran();
            s.deep = fixtures::deep_state_active(
                UtcTime::now() - quest::core::clock::SignedDuration::from_hours(3),
            );
            let p = &mut s.deep.session;
            let mut supplies = p.active_missions[0].clone();
            supplies.id += 1;
            supplies.mission_type = MissionType::SupplyRun;
            supplies.layer = 1;
            p.active_missions[0].mission_type = MissionType::Breakthrough;
            p.active_missions.push(supplies);
            for id in 1..=4 {
                let mut merc =
                    generate_mercenary(id, MercArchetype::Scout, MercQuality::Common, &mut rng);
                let mission = &mut p.active_missions[usize::from(id == 4)];
                merc.status = MercStatus::OnMission(mission.id);
                mission.squad.push(id);
                p.roster.insert(id, merc);
            }
            seeded_tick(&mut s, &mut rng);
            let p = &s.deep.session;
            assert_eq!(p.pending_results.len(), 2);
            let report = p.pending_results[0].result.as_ref().unwrap();
            (!report.lost_mercs.is_empty() && !report.injured_mercs.is_empty()).then_some(s)
        })
        .expect("a failed mission with both loss and injury");
    let report = init.deep.session.pending_results[0]
        .result
        .as_ref()
        .unwrap();
    let lost = &report.lost_mercs;
    let injured = &report.injured_mercs;
    eprintln!(
        "First expedition {:?}: lost {lost:?}, injured {injured:?}",
        report.outcome
    );
    let account = Account::new(&init);
    let mut s = account.open();
    let mut xp = s.state.character_xp;
    let marks = s.deep.session.warband_marks;
    for remaining in [2, 1] {
        keys(&mut s, "D Escape");
        let deep = &panel(&mut s)["deep"];
        assert_eq!(deep["reports"], remaining);
        assert_eq!(deep["modal"]["kind"], "Report");
        let p = &s.deep.session;
        for id in lost {
            assert_eq!(p.roster[id].status, MercStatus::Lost);
        }
        xp += p.pending_results[0].result.as_ref().unwrap().xp_earned as u64;
        keys(&mut s, "Enter");
        assert_eq!(s.state.character_xp, xp);
        close(s);
        s = account.open();
        assert_eq!(s.deep.session.pending_results.len(), remaining - 1);
        assert_eq!(s.state.character_xp, xp);
        assert_eq!(s.deep.session.warband_marks, marks);
    }
    let p = &s.deep.session;
    for id in lost {
        assert!(!p.roster.contains_key(id));
    }
    for id in injured {
        assert!(matches!(p.roster[id].status, MercStatus::Injured { .. }));
    }
    keys(&mut s, "D Escape");
    assert!(panel(&mut s).is_null());
    assert_eq!(s.state.character_xp, xp);
}

type Shots = BTreeMap<String, Value>;

fn fisher(rank: u32) -> Session {
    let mut s = veteran();
    // A pre-Stormbreaker angler on the last catch before a rank-up.
    fixtures::advance_to_zone(&mut s.state, 10, 1);
    fixtures::active_fishing_session(&mut s.state);
    let f = &mut s.state.fishing;
    f.rank = rank;
    f.fish_toward_next_rank = if rank == MAX_FISHING_RANK {
        0
    } else {
        FishingState::fish_required_for_rank(rank) - 1
    };
    f.total_fish_caught = (1..rank)
        .map(FishingState::fish_required_for_rank)
        .sum::<u32>()
        + f.fish_toward_next_rank;
    s.haven.discovered = true;
    s.haven.build_room(HavenRoomId::Hearthstone).unwrap();
    if rank > BASE_MAX_FISHING_RANK {
        use HavenRoomId::*;
        for room in [
            Bedroom,
            Garden,
            FishingDock,
            FishingDock,
            FishingDock,
            FishingDock,
        ] {
            s.haven.build_room(room).unwrap();
        }
    }
    s
}

// Fish until the next tick lands the line.
fn reel(s: &mut Session, rng: &mut StdRng) {
    use quest::fishing::FishingPhase;
    for _ in 0..200 {
        let spot = s.state.active_fishing.as_ref().unwrap();
        if spot.phase == FishingPhase::Reeling && spot.ticks_remaining == 1 {
            return;
        }
        seeded_tick(s, rng);
        dismiss(s);
    }
    panic!("fishing failed to reach a bite");
}

fn next_catch(s: &mut Session) -> Vec<TickEvent> {
    let before = s.state.fishing.total_fish_caught;
    for _ in 0..200 {
        let events = s.tick_game();
        dismiss(s);
        if s.state.fishing.total_fish_caught > before {
            return events;
        }
    }
    panic!("fishing failed to advance");
}

fn dock(shots: &mut Shots) {
    use HavenRoomId::*;
    let mut s = fisher(BASE_MAX_FISHING_RANK - 1);
    let ranked = next_catch(&mut s);
    assert!(ranked
        .iter()
        .any(|e| matches!(e, TickEvent::FishingRankUp { .. })));
    assert_eq!(s.state.fishing.rank, BASE_MAX_FISHING_RANK);
    assert_eq!(s.achievements.highest_fishing_rank, BASE_MAX_FISHING_RANK);
    let capped = next_catch(&mut s);
    assert_eq!(s.state.fishing.fish_toward_next_rank, 0);
    assert_eq!(s.state.fishing.rank, BASE_MAX_FISHING_RANK);
    shots.insert("BaseCap".into(), frame(&mut s, capped));

    // Build the whole branch by paying the normal prices. The fourth
    // upgrade alone raises the cap on rank progress from natural catches.
    keys(&mut s, "H");
    let mut cursor = 0;
    for room in [
        Bedroom,
        Garden,
        FishingDock,
        FishingDock,
        FishingDock,
        FishingDock,
    ] {
        while HavenRoomId::ALL[cursor] != room {
            keys(&mut s, "Down");
            cursor += 1;
        }
        let tier = s.haven.next_tier(room).unwrap();
        let price = tier_cost(room, tier);
        let before = s.state.prestige_rank;
        keys(&mut s, "Enter");
        let offer = frame(&mut s, vec![]);
        let h = &offer["panel"]["haven"];
        assert_eq!(h["phase"], "Build");
        assert_eq!(h["cost"], price);
        assert_eq!(h["cursor"], cursor);
        if room == FishingDock && tier == room.max_tier() {
            assert_eq!(s.haven.fishing_rank_bonus(), 0);
            shots.insert("DockOffer".into(), offer);
            keys(&mut s, "Escape");
            assert_eq!(s.state.prestige_rank, before);
            assert_eq!(s.haven.fishing_rank_bonus(), 0);
            keys(&mut s, "Enter");
        }
        keys(&mut s, "Enter");
        assert_eq!(s.haven.room_tier(room), tier);
        assert_eq!(s.state.prestige_rank, before - price);
    }
    assert_eq!(
        s.haven.fishing_rank_bonus(),
        MAX_FISHING_RANK - BASE_MAX_FISHING_RANK
    );
    keys(&mut s, "Escape");
    let total = s.state.fishing.total_fish_caught;
    let earned = next_catch(&mut s);
    let caught = s.state.fishing.total_fish_caught - total;
    assert!(caught > 0);
    assert_eq!(s.state.fishing.fish_toward_next_rank, caught);
    shots.insert("CapRaised".into(), frame(&mut s, earned));
}

#[test]
fn fishing_progress_stops_until_the_fourth_dock_upgrade() {
    let mut story = Shots::new();
    dock(&mut story);
    assert_eq!(story["BaseCap"]["fish"]["catchCap"], BASE_MAX_FISHING_RANK);
    assert_eq!(story["CapRaised"]["fish"]["catchCap"], MAX_FISHING_RANK);
}

// These seed the normal game tick at a bite during the last encounters. No
// catch, rarity, encounter roll or prize is assigned by a test.
const ESCAPE: u64 = 4631;
const MISS: u64 = 50;
const CATCH: u64 = 84;

fn no_more_lures(s: &mut Session) -> Value {
    let funds = s.state.stormglass;
    assert!(funds >= STORM_LURE_COST);
    keys(s, "G Down Down Down Enter");
    let refused = frame(s, vec![]);
    let offer = &refused["panel"]["exchange"];
    assert_eq!(offer["phase"], "Menu");
    assert_eq!(offer["enabled"], false);
    assert_eq!(offer["warning"], "All 10 encounters complete");
    keys(s, "Escape");
    assert_eq!(s.state.stormglass, funds);
    assert!(!s.state.fishing.storm_lure_active);
    refused
}

fn buy_lure(s: &mut Session, shots: &mut Shots) {
    let funds = s.state.stormglass;
    assert!(funds >= STORM_LURE_COST);
    keys(s, "G Down Down Down Enter");
    let offer = frame(s, vec![]);
    assert_eq!(offer["panel"]["exchange"]["phase"], "StormLureConfirm");
    assert_eq!(offer["panel"]["exchange"]["cost"], STORM_LURE_COST);
    if !shots.contains_key("LureOffer") {
        shots.insert("LureOffer".into(), offer);
        keys(s, "N");
        assert_eq!(s.state.stormglass, funds);
        assert!(!s.state.fishing.storm_lure_active);
        keys(s, "Enter");
    }
    keys(s, "Y");
    assert_eq!(s.state.stormglass, funds - STORM_LURE_COST);
    assert!(s.state.fishing.storm_lure_active);
    assert!(panel(s).is_null());
}

// Quest stops selling the lure once the hunt has had all its encounters. The
// lines are fished with real ticks, so the last one can arrive at any prompt.
#[test]
fn live_lure_confirm_retires_when_the_hunt_moves_on_before_payment() {
    let mut s = fisher(MAX_FISHING_RANK);
    s.state.stormglass = STORM_LURE_COST;
    s.state.fishing.leviathan_encounters = LEVIATHAN_REQUIRED_ENCOUNTERS - 1;
    keys(&mut s, "G Down Down Down Enter");
    let initial = frame(&mut s, vec![]);
    let offer = &initial["panel"]["exchange"];
    assert_eq!(offer["phase"], "StormLureConfirm");
    assert_eq!(offer["enabled"], true);
    assert_eq!(offer["after"], 0);
    assert!(!s.ui.blocking());

    // The fishing clock keeps advancing while the confirmation is visible,
    // and no payment has been made yet. First comes the last escape, then a
    // genuine unassisted catch.
    let mut rng = StdRng::seed_from_u64(5);
    let mut retired = Vec::new();
    for (seed, reason) in [
        (ESCAPE, "All 10 encounters complete"),
        (CATCH, "Leviathan already caught"),
    ] {
        reel(&mut s, &mut rng);
        let events = seeded_tick(&mut s, &mut StdRng::seed_from_u64(seed));
        let landed = frame(&mut s, events);
        dismiss(&mut s);
        let funds = s.state.stormglass;
        assert!(funds >= STORM_LURE_COST);
        let offer = panel(&mut s)["exchange"].take();
        assert_eq!(offer["phase"], "StormLureConfirm");
        assert_eq!(offer["enabled"], false);
        assert_eq!(offer["warning"], reason);
        assert_eq!(offer["after"], Value::Null);
        assert_eq!(offer["hints"].as_array().unwrap().len(), 1);
        assert_eq!(offer["hints"][0]["key"], "N / Esc");
        retired.push(landed);
    }
    assert_eq!(
        s.state.fishing.leviathan_encounters,
        LEVIATHAN_REQUIRED_ENCOUNTERS
    );
    assert!(s.state.fishing.leviathan_caught);
    let retired = retired.pop().unwrap();
    assert_eq!(retired["landed"], true);
    let funds = s.state.stormglass;
    keys(&mut s, "Y");
    let restricted = panel(&mut s);
    assert_eq!(restricted["exchange"]["phase"], "Menu");
    assert_eq!(restricted["exchange"]["enabled"], false);
    assert_eq!(
        restricted["exchange"]["warning"],
        "Leviathan already caught"
    );
    keys(&mut s, "Enter");
    assert_eq!(panel(&mut s)["exchange"]["phase"], "Menu");
    assert!(!s.state.fishing.storm_lure_active);
    assert_eq!(s.state.stormglass, funds);

    if std::env::var("QUEST_CAPTURE_FIXTURES").as_deref() == Ok("1") {
        let dir = Path::new("../Saved/ArtReview");
        fs::create_dir_all(dir).unwrap();
        fs::write(
            dir.join("LiveLure.json"),
            json!({"LureOpen": initial, "LureCaught": retired}).to_string(),
        )
        .unwrap();
    }
}

#[test]
fn stormglass_purchases_are_on_disk_as_soon_as_they_are_paid_for() {
    use quest::stormglass::sigils::{ETCH_COST, SLOT_UNLOCK_COSTS};
    type Kept = fn(&quest::GameState) -> bool;
    let whole: Kept = |s| {
        let sigils = &s.storm_sigils;
        sigils.slots_unlocked == 1 && sigils.sigils[0].is_some() && !s.fishing.storm_lure_active
    };
    let unlocked: Kept = |s| s.storm_sigils.slots_unlocked == 2;
    let shattered: Kept = |s| s.storm_sigils.sigils[0].is_none();
    let lured: Kept = |s| s.fishing.storm_lure_active;
    let mut start = fisher(MAX_FISHING_RANK);
    start.state.stormglass = STORM_LURE_COST + SLOT_UNLOCK_COSTS[1];
    start.state.storm_sigils = Default::default();
    start.state.storm_sigils.slots_unlocked = 1;
    start.state.storm_sigils.sigils[0] = Some(quest::stormglass::sigils::Sigil {
        effect: quest::stormglass::sigils::SigilEffectType::DamagePercent,
        value: 5.0,
        grade: quest::stormglass::sigils::SigilGrade::from_percentile(0.5),
    });
    // Leave the game without its closing save, as in a crash. Backing out
    // must leave the file alone as well.
    for (script, answer, cost, kept) in [
        ("G Enter", "Y", INVOKE_TRIAL_COST, whole),
        (
            "G Down Down Enter Down Enter",
            "Y",
            SLOT_UNLOCK_COSTS[1],
            unlocked,
        ),
        ("G Down Down Enter Enter", "Y", ETCH_COST, shattered),
        ("G Down Down Down Enter", "Y", STORM_LURE_COST, lured),
        ("G Enter", "N", 0, whole),
        ("G Down Down Enter Down Enter", "N", 0, whole),
        ("G Down Down Enter Enter", "N", 0, whole),
        ("G Down Down Down Enter", "N", 0, whole),
    ] {
        let account = Account::new(&start);
        let mut s = account.open();
        let funds = s.state.stormglass;
        let file = account.dir().join("aster.json");
        let before = fs::read(&file).unwrap();
        keys(&mut s, script);
        assert_eq!(fs::read(&file).unwrap(), before, "{script}");
        keys(&mut s, answer);
        drop(s);
        let paid = fs::read(&file).unwrap() != before;
        assert_eq!(paid, cost > 0, "{script} {answer}");
        let s = account.open();
        assert_eq!(s.state.stormglass, funds - cost, "{script} {answer}");
        assert!(kept(&s.state), "{script} {answer}");
    }

    // The chosen sigil has its own save. Leaving before that keeps the slot
    // empty, so an unwanted roll cannot be undone.
    let account = Account::new(&start);
    let mut s = account.open();
    keys(&mut s, "G Down Down Enter Enter Y");
    std::thread::sleep(Duration::from_millis(250));
    keys(&mut s, "SpaceBar");
    assert_eq!(panel(&mut s)["exchange"]["phase"], "SigilPick");
    assert!(shattered(&account.open().state));
    let mut s = account.open();
    keys(&mut s, "G Down Down Enter Enter Y");
    std::thread::sleep(Duration::from_millis(250));
    keys(&mut s, "SpaceBar Enter");
    let picked = s.state.storm_sigils.sigils[0].take().unwrap();
    drop(s);
    let s = account.open();
    let saved = s.state.storm_sigils.sigils[0].as_ref().unwrap();
    assert_eq!((saved.effect, saved.value), (picked.effect, picked.value));
    assert_eq!(s.state.stormglass, start.state.stormglass - 2 * ETCH_COST);
}

#[test]
fn paid_lure_persists_but_cannot_be_bought_twice() {
    let mut s = fisher(MAX_FISHING_RANK - 1);
    s.state.stormglass = STORM_LURE_COST * 2;
    keys(&mut s, "G Down Down Down Enter");
    let locked = panel(&mut s);
    assert_eq!(locked["exchange"]["phase"], "Menu");
    assert_eq!(locked["exchange"]["enabled"], false);
    keys(&mut s, "Escape");
    next_catch(&mut s);
    assert_eq!(s.state.fishing.rank, MAX_FISHING_RANK);
    // Quest salvages an item from the catch when the hero has better.
    let funds = s.state.stormglass;
    let account = Account::new(&s);
    let mut s = account.open();
    buy_lure(&mut s, &mut Shots::new());
    close(s);
    let mut s = account.open();
    assert!(s.state.fishing.storm_lure_active);
    keys(&mut s, "G Down Down Down Enter");
    let locked = panel(&mut s);
    assert_eq!(locked["exchange"]["phase"], "Menu");
    assert_eq!(locked["exchange"]["enabled"], false);
    assert_eq!(s.state.stormglass, funds - STORM_LURE_COST);
}

#[test]
#[ignore = "Play through the full random ten-encounter Storm Leviathan hunt"]
fn leviathan_hunt() {
    let mut shots = Shots::new();
    dock(&mut shots);
    let mut s = fisher(MAX_FISHING_RANK - 1);
    // Budget only. All lure purchases must go through Exchange confirmation.
    s.state.stormglass = STORM_LURE_COST * 32;
    shots.insert("FinalReel".into(), frame(&mut s, vec![]));
    let events = next_catch(&mut s);
    assert_eq!(s.state.fishing.rank, MAX_FISHING_RANK);
    let progress = s.state.fishing.fish_toward_next_rank;
    let unlocked = frame(&mut s, events);
    assert_eq!(unlocked["fish"]["maxRank"], true);
    assert_eq!(unlocked["fish"]["leviathanHunt"], true);
    shots.insert("HuntBegins".into(), unlocked);
    let started = s.state.fishing.total_fish_caught;
    let mut purchases = 0;
    let mut encounters = 0;
    for step in 0..10_000_000 {
        if encounters == LEVIATHAN_REQUIRED_ENCOUNTERS {
            shots
                .entry("LureUnneeded".into())
                .or_insert_with(|| no_more_lures(&mut s));
        } else if !s.state.fishing.storm_lure_active && s.state.active_fishing.is_some() {
            buy_lure(&mut s, &mut shots);
            purchases += 1;
            let live = frame(&mut s, vec![]);
            assert_eq!(live["fish"]["lure"], true);
            shots.insert("ActiveLure".into(), live);
        }
        let track = s.state.fishing.lure_tracking_bonus;
        let ramp = s.state.fishing.lure_miss_ramp;
        let events = s.tick_game();
        let fish = &s.state.fishing;
        assert_eq!(fish.rank, MAX_FISHING_RANK);
        assert_eq!(fish.fish_toward_next_rank, progress);
        if fish.leviathan_caught {
            encounters = fish.leviathan_encounters;
            assert_eq!(encounters, LEVIATHAN_REQUIRED_ENCOUNTERS);
            assert!(events
                .iter()
                .any(|e| matches!(e, TickEvent::StormLeviathanCaught)));
            assert!(!fish.storm_lure_active);
            assert_eq!(fish.lure_miss_ramp, 0.);
            assert!(s.achievements.is_unlocked(AchievementId::StormLeviathan));
            eprintln!("Caught after {step} ticks: {} fish, {encounters} encounters, {purchases} paid lures", fish.total_fish_caught-started);
            let landing = frame(&mut s, events);
            assert_eq!(landing["landed"], true);
            assert!(landing["notice"]
                .as_str()
                .unwrap()
                .contains(quest::fishing::STORM_LEVIATHAN));
            shots.insert("Landed".into(), landing);
            dismiss(&mut s);
            break;
        }
        if fish.leviathan_encounters > encounters {
            // Both catches can advance the hunt on the same tick.
            encounters = fish.leviathan_encounters;
            assert!(fish.lure_tracking_bonus > track);
            assert!(!fish.storm_lure_active);
            assert_eq!(fish.lure_miss_ramp, 0.);
            eprintln!(
                "Encounter {encounters} after {step} ticks and {} fish",
                fish.total_fish_caught - started
            );
            let notice = frame(&mut s, events);
            assert_eq!(notice["panel"]["decision"]["mode"], "LeviathanEncounter");
            assert_eq!(notice["panel"]["decision"]["level"], encounters);
            assert_eq!(notice["panel"]["decision"]["lure"], true);
            shots.insert(format!("Encounter{encounters:02}"), notice);
        } else if fish.lure_miss_ramp > ramp
            && fish.storm_lure_active
            && s.state.active_fishing.is_some()
        {
            let chasing = frame(&mut s, events);
            assert_eq!(chasing["fish"]["lure"], true);
            shots.insert("Tracking".into(), chasing);
        }
        if s.ui.blocking() {
            let before = (s.tick, s.state.fishing.total_fish_caught);
            keys(&mut s, "Escape");
            assert!(s.ui.blocking());
            s.step();
            assert_eq!((s.tick, s.state.fishing.total_fish_caught), before);
        }
        dismiss(&mut s);
    }
    assert!(s.state.fishing.leviathan_caught);
    let funds = s.state.stormglass;
    keys(&mut s, "G Down Down Down Enter");
    let locked = frame(&mut s, vec![]);
    assert_eq!(locked["panel"]["exchange"]["enabled"], false);
    assert_eq!(s.state.stormglass, funds);
    shots.insert("LureRetired".into(), locked);
    keys(&mut s, "Escape");
    // Check the permanent trophy at a later pond, away from the catch itself.
    let mut left = s.state.active_fishing.is_none();
    for _ in 0..100_000 {
        if left && s.state.active_fishing.is_some() {
            break;
        }
        s.tick_game();
        dismiss(&mut s);
        left |= s.state.active_fishing.is_none();
    }
    let trophy = frame(&mut s, vec![]);
    assert_eq!(trophy["landed"], false);
    assert_eq!(trophy["fish"]["leviathanCaught"], true);
    assert_eq!(trophy["fish"]["leviathanHunt"], false);
    shots.insert("Trophy".into(), trophy);
    let account = Account::new(&s);
    let reloaded = account.open();
    assert!(reloaded.state.fishing.leviathan_caught);
    assert!(reloaded
        .achievements
        .is_unlocked(AchievementId::StormLeviathan));
    last_three_casts(&mut shots);
    if std::env::var("QUEST_CAPTURE_FIXTURES").as_deref() == Ok("1") {
        let out = Path::new("../Saved/ArtReview");
        fs::create_dir_all(out).unwrap();
        fs::write(
            out.join("FishingEnd.json"),
            serde_json::to_vec(&shots).unwrap(),
        )
        .unwrap();
    }
}

// The same Master puzzle is played against fresh, game-written profiles at
// three boundaries. No hidden answer is supplied. The existing tablet player
// works exclusively from the feedback visible after each guess.
#[test]
#[ignore = "Play three Master wins and one loss, including Quest's result cooldown"]
fn late_master_prizes_respect_the_heros_fishing_cap() {
    for (rank, want_win) in [
        (BASE_MAX_FISHING_RANK, true),
        (MAX_FISHING_RANK - 1, true),
        (MAX_FISHING_RANK, true),
        (MAX_FISHING_RANK, false),
    ] {
        let mut passed = false;
        for _ in 0..8 {
            let account = Account::new(&fisher(rank));
            let mut s = account.open();
            assert!(s.state.stormglass_discovered);
            assert_eq!(s.state.fishing.rank, rank);
            if rank == BASE_MAX_FISHING_RANK {
                assert_eq!(s.haven.fishing_rank_bonus(), 0);
            }
            // A pending discovery is the only challenge setup.
            s.state
                .challenge_menu
                .add_challenge(create_challenge(&Kind::Rune));
            keys(&mut s, "Tab Enter");
            let tier = RuneDifficulty::ALL
                .iter()
                .position(|d| *d == RuneDifficulty::Master)
                .unwrap();
            for _ in 0..tier {
                keys(&mut s, "Down");
            }
            let menu = panel(&mut s);
            let displayed = menu["board"]["tiers"][tier]["reward"].as_str().unwrap();
            assert!(displayed.contains("Stormglass") && !displayed.contains("level XP"));
            keys(&mut s, "Enter");
            assert_eq!(panel(&mut s)["board"]["reward"], displayed);
            let mut play = Play {
                s,
                elapsed: 0,
                frame: 0,
                presses: 0,
                tape: None,
            };
            with_save_dir(&account.dir(), || {
                if want_win {
                    super::puzzles::tablet(&mut play);
                } else {
                    // Exhaust guesses through real submissions. If this happens
                    // to solve a board, verify the prize and try a fresh one.
                    while !play.done() {
                        for i in 0..RuneDifficulty::Master.num_slots() {
                            if i > 0 {
                                play.key("Right");
                            }
                            play.key("Up");
                        }
                        play.key("Enter");
                    }
                }
            });
            play.acknowledge();
            let Game::Rune(game) = play.game() else {
                unreachable!()
            };
            assert_eq!(game.difficulty, RuneDifficulty::Master);
            let won = game.game_result.unwrap() == RuneResult::Win;
            let reward = if won {
                game.difficulty.reward()
            } else {
                Default::default()
            };
            let mut s = play.s;
            let xp = s.state.character_xp;
            let funds = s.state.stormglass;
            let prestige = s.state.prestige_rank;
            let cap = quest::fishing::get_max_fishing_rank(s.haven.fishing_rank_bonus());
            let reward = reward.within_fishing_limit(rank, cap);
            let expected_rank = rank + reward.fishing_ranks;
            keys(&mut s, "Enter Enter");
            assert_eq!(s.achievements.total_minigame_wins, 0);
            assert_eq!(s.state.stormglass, funds);
            let wait = panel(&mut s)["board"]["closeInMs"].as_u64().unwrap();
            std::thread::sleep(Duration::from_millis(wait + 5));
            keys(&mut s, "Enter");
            assert!(s.state.active_minigame.is_none() && s.state.last_minigame_win.is_none());
            assert_eq!(
                s.state.character_xp, xp,
                "Stormglass replaces the XP fallback"
            );
            assert_eq!(s.state.stormglass, funds + reward.stormglass);
            assert_eq!(s.state.prestige_rank, prestige + reward.prestige_ranks);
            assert_eq!(s.state.fishing.rank, expected_rank);
            assert_eq!(s.achievements.total_minigame_wins, u64::from(won));
            assert_eq!(s.achievements.is_unlocked(AchievementId::RuneMaster), won);
            if expected_rank > rank {
                assert_eq!(s.achievements.highest_fishing_rank, expected_rank);
            }
            close(s);
            let resumed = account.open();
            assert_eq!(resumed.achievements.total_minigame_wins, u64::from(won));
            assert_eq!(resumed.state.stormglass, funds + reward.stormglass);
            assert_eq!(
                resumed.state.prestige_rank,
                prestige + reward.prestige_ranks
            );
            assert_eq!(resumed.state.fishing.rank, expected_rank);
            eprintln!(
                "Master tablet won={won}: rank {rank} to {expected_rank}, +{} SG, +{} prestige",
                reward.stormglass, reward.prestige_ranks
            );
            if won == want_win {
                passed = true;
                break;
            }
        }
        assert!(passed, "No Master tablet win={want_win} for rank {rank}");
    }
}

// Reproduce the last escape, a failed landing and a double catch, even in
// the short suite. Quest no longer sells a lure for the last two, but a save
// from before that can still hold one.
fn last_three_casts(shots: &mut Shots) {
    use quest::fishing::{generate_fishing_session, STORM_LEVIATHAN};
    let mut s = fisher(MAX_FISHING_RANK);
    s.state.stormglass = STORM_LURE_COST * 3;
    s.state.fishing.leviathan_encounters = 9;
    let mut rng = StdRng::seed_from_u64(5);
    s.state.active_fishing = std::iter::repeat_with(|| generate_fishing_session(&mut rng))
        .take(64)
        .find(|spot| spot.total_fish > 6);
    for (stage, seed) in [ESCAPE, MISS, CATCH].into_iter().enumerate() {
        if stage == 0 {
            buy_lure(&mut s, shots);
        } else {
            no_more_lures(&mut s);
            s.state.fishing.storm_lure_active = true;
        }
        reel(&mut s, &mut rng);
        let events = seeded_tick(&mut s, &mut StdRng::seed_from_u64(seed));
        let f = frame(&mut s, events);
        assert!(!s.state.fishing.storm_lure_active);
        assert_eq!(
            s.state.fishing.leviathan_encounters,
            LEVIATHAN_REQUIRED_ENCOUNTERS
        );
        match stage {
            0 => {
                assert_eq!(f["panel"]["decision"]["mode"], "LeviathanEncounter");
                assert!(s.state.fishing.lure_tracking_bonus > 0.);
            }
            1 => {
                assert_eq!(f["panel"]["decision"]["mode"], "LeviathanCatchMiss");
                assert_eq!(f["landed"], false);
                assert!(s.state.fishing.lure_miss_ramp > 0.);
                shots.entry("CatchMiss".into()).or_insert_with(|| f.clone());
                shots.insert("DoubleMiss".into(), f);
            }
            _ => {
                assert!(s.state.fishing.leviathan_caught);
                assert!(s.achievements.is_unlocked(AchievementId::StormLeviathan));
                assert_eq!(s.state.fishing.lure_miss_ramp, 0.);
                let reel = &s.state.active_fishing.as_ref().unwrap().fish_caught;
                assert_eq!(reel[reel.len() - 2].name, STORM_LEVIATHAN);
                assert_ne!(reel.last().unwrap().name, STORM_LEVIATHAN);
                assert_eq!(f["landed"], true);
                let notice = f["notice"].as_str().unwrap();
                assert!(
                    notice.contains(STORM_LEVIATHAN) && notice.contains("XP"),
                    "{notice}"
                );
                eprintln!(
                    "Double catch: {}, then {}. HUD: {notice}",
                    STORM_LEVIATHAN,
                    reel.last().unwrap().name
                );
                shots.insert("DoubleLanding".into(), f);
            }
        }
        dismiss(&mut s);
    }
}

#[test]
fn lure_escape_miss_and_double_landing() {
    last_three_casts(&mut Shots::new());
}

#[test]
fn generated_fishing_spots_keep_their_names_in_unreal() {
    use quest::fishing::{generate_fishing_session, SPOT_NAMES};
    // Use Quest's seeded generator, including its own duration and catch count.
    let mut rng = StdRng::seed_from_u64(730);
    let mut s = fisher(BASE_MAX_FISHING_RANK - 1);
    let mut frames = Shots::new();
    for _ in 0..256 {
        let session = generate_fishing_session(&mut rng);
        let index = SPOT_NAMES
            .iter()
            .position(|name| *name == session.spot_name)
            .unwrap();
        let spot = session.spot_name.clone();
        let duration = session.ticks_remaining;
        let catches = session.total_fish;
        s.state.active_fishing = Some(session);
        let scene = frame(&mut s, vec![]);
        assert_eq!(scene["fish"]["spot"], spot);
        let stored = s.state.active_fishing.as_ref().unwrap();
        assert_eq!(
            (stored.ticks_remaining, stored.total_fish),
            (duration, catches)
        );
        frames.insert(format!("Shore{index:02}"), scene);
        if frames.len() == SPOT_NAMES.len() {
            break;
        }
    }
    assert_eq!(frames.len(), SPOT_NAMES.len());
    if std::env::var_os("QUEST_CAPTURE_FIXTURES").is_some() {
        let out = std::path::Path::new("../Saved/ArtReview");
        fs::create_dir_all(out).unwrap();
        fs::write(
            out.join("Shores.json"),
            serde_json::to_vec(&frames).unwrap(),
        )
        .unwrap();
    }
}

// Exercise the ordinary catches as real double-reel events. Only the
// pre-existing angler and completed Dock are fixtures. No forced fish,
// fabricated countdown, reward, catch message or rig-specific game state.
#[test]
#[ignore = "full species coverage through the seeded Rust fishing loop"]
fn every_species_survives_a_double_reel_in_order() {
    use quest::fishing::{
        generate_fishing_session, FishingPhase, FISH_NAMES_COMMON, FISH_NAMES_EPIC,
        FISH_NAMES_LEGENDARY, FISH_NAMES_RARE, FISH_NAMES_UNCOMMON,
    };
    use std::collections::BTreeSet;
    let mut missing: BTreeSet<_> = [
        FISH_NAMES_COMMON,
        FISH_NAMES_UNCOMMON,
        FISH_NAMES_RARE,
        FISH_NAMES_EPIC,
        FISH_NAMES_LEGENDARY,
    ]
    .into_iter()
    .flatten()
    .collect();
    assert_eq!(missing.len(), 25);
    let capture = std::env::var_os("QUEST_CAPTURE_FIXTURES").is_some();
    let mut rng = StdRng::seed_from_u64(536);
    let mut reels = 0;
    for _ in 0..2048 {
        let mut s = fisher(BASE_MAX_FISHING_RANK + 1);
        s.state.active_fishing = Some(generate_fishing_session(&mut rng));
        let mut previous_events = Vec::new();
        for _ in 0..200 {
            let current = s.state.active_fishing.as_ref().unwrap();
            if current.phase == FishingPhase::Reeling && current.ticks_remaining == 1 {
                break;
            }
            previous_events = seeded_tick(&mut s, &mut rng);
            dismiss(&mut s);
        }
        let before = frame(&mut s, previous_events);
        assert_eq!(before["fish"]["phase"], "Reeling");
        assert_eq!(before["fish"]["ticksLeft"], 1);
        assert!(before["catches"].as_array().unwrap().is_empty());
        let events = seeded_tick(&mut s, &mut rng);
        let landed = frame(&mut s, events);
        let actual = &s.state.active_fishing.as_ref().unwrap().fish_caught;
        assert_eq!(actual.len(), 2);
        assert_eq!(landed["fish"]["phase"], "Casting");
        assert_eq!(landed["fish"]["caught"], 2);
        assert_eq!(landed["catches"].as_array().unwrap().len(), 2);
        reels += 1;
        let mut new_names = vec![];
        for (idx, fish) in actual.iter().enumerate() {
            assert_eq!(landed["catches"][idx][0], fish.name);
            if missing.remove(fish.name.as_str()) {
                new_names.push(fish.name.clone());
            }
        }
        if !new_names.is_empty() {
            let landed_at = s.state.play_time_seconds;
            let mut take = Shots::from([("00000".into(), before), ("00001".into(), landed)]);
            // Keep the same simulation and random stream through the next
            // cast, even if another fish bites during the landing animation.
            for index in 2..2 + 2 * TICKS_PER_SECOND {
                dismiss(&mut s);
                let events = seeded_tick(&mut s, &mut rng);
                take.insert(format!("{index:05}"), frame(&mut s, events));
            }
            assert_eq!(s.state.play_time_seconds, landed_at + 2);
            assert_eq!(take.len(), 2 + 2 * TICKS_PER_SECOND as usize);
            assert!(take
                .values()
                .all(|f| f["tickMs"] == quest::TICK_INTERVAL_MS));
            if capture {
                let out = std::path::Path::new("../Saved/ArtReview");
                fs::create_dir_all(out).unwrap();
                for name in new_names {
                    let id: String = name
                        .chars()
                        .filter(|ch| ch.is_ascii_alphanumeric())
                        .collect();
                    fs::write(
                        out.join(format!("Reel{id}.json")),
                        serde_json::to_vec(&take).unwrap(),
                    )
                    .unwrap();
                }
            }
        }
        if missing.is_empty() {
            break;
        }
    }
    assert!(missing.is_empty(), "Missing {missing:?}");
    eprintln!("Replayed {reels} double catches with all 25 ordinary species");
}

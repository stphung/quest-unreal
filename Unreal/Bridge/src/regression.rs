//! Presentation regressions using Quest's original fixtures and event types.
use super::*;
use quest::{
    core::clock::{SignedDuration, UtcTime},
    core::constants::*,
    dungeon::{RoomState, RoomType},
    fixtures,
    god_items::GodItemId,
    input::GameOverlay,
    AchievementId,
};
use serde_json::Value;
use std::time::{Duration, Instant};

fn frame(run: &Session) -> Value {
    serde_json::from_slice(run.frame.as_bytes()).unwrap()
}

fn preview(run: &mut Session) -> Value {
    run.render(Vec::new());
    frame(run)
}

#[test]
fn combat_reports_ordered_strikes_reflection_healing_and_block_once() {
    let mut run = Session::new();
    run.state = fixtures::boss("Rowan", run.state.last_save_time, &mut rand::rng());
    let hp = run.state.combat_state.player_current_hp;
    run.render(vec![
        TickEvent::PlayerAttack {
            damage: 127,
            was_crit: true,
        },
        TickEvent::PlayerAttack {
            damage: 45,
            was_crit: false,
        },
        TickEvent::EnemyAttack {
            enemy_name: "Guard".into(),
            damage: 19,
        },
        TickEvent::DamageReflected { damage: 7 },
        TickEvent::RegenComplete { healed: 33 },
    ]);
    let hit = frame(&run);
    assert_eq!(
        hit["hits"],
        json!([{"damage":127, "critical":true},{"damage":45, "critical":false}])
    );
    assert_eq!(hit["strike"], 172);
    assert_eq!(hit["critical"], true);
    assert_eq!(hit["hurt"], 19);
    assert_eq!(hit["reflected"], 7);
    assert_eq!(hit["healed"], 33);
    assert_eq!(run.state.combat_state.player_current_hp, hp);
    run.render(vec![TickEvent::PlayerAttackBlocked {
        weapon_needed: "Stormbreaker".into(),
    }]);
    let blocked = frame(&run);
    assert_eq!(blocked["blocked"], "Stormbreaker");
    assert_eq!(blocked["hits"], json!([]));
    assert_eq!(blocked["reflected"], 0);
    assert_eq!(blocked["healed"], 0);
    assert_eq!(preview(&mut run)["blocked"], "");
}

/// Gear can reflect more than it takes, so late blows pass 32 bits. Without this
/// the contract calls them small, and a random fight fails about 1 run in 75.
#[test]
fn late_reflected_damage_needs_more_than_32_bits() {
    let mut run = Session::new();
    let damage = i32::MAX as u64 + 1;
    run.render(vec![TickEvent::DamageReflected { damage }]);
    assert_eq!(frame(&run)["reflected"], damage);
}

#[test]
fn map_preserves_backtracking_and_hides_unexplored_contents() {
    let mut run = Session::new();
    let mut dungeon = fixtures::dungeon_in_progress(run.state.zone_progression.current_zone_id);
    dungeon.player_position = dungeon.entrance_position;
    dungeon.is_traveling = true;
    dungeon.get_room_mut(1, 0).unwrap().state = RoomState::Cleared;
    dungeon.grid[1][0] = Some(quest::Room::new(RoomType::Elite, (0, 1)));
    dungeon.grid[1][1] = Some(quest::Room::new(RoomType::Boss, (1, 1)));
    dungeon.boss_position = (1, 1);
    let count = dungeon.room_count();
    run.state.active_dungeon = Some(dungeon);
    let view = &preview(&mut run)["dungeon"];
    assert_eq!(view["rooms"].as_array().unwrap().len(), count);
    assert_eq!(view["player"], json!([0, 0]));
    assert_eq!(view["moving"], true);
    assert_eq!(view["swift"], false);
    assert_eq!(view["rooms"][0][2], "Cleared");
    assert_eq!(view["rooms"][0][4], json!([false, true, false, false]));
    assert_eq!(view["rooms"][2][2], "Revealed");
    assert_eq!(view["rooms"][2][3], "Unknown");
    assert_eq!(view["rooms"][3][2], "Hidden");
    assert_eq!(view["rooms"][3][3], "Unknown");
    assert_eq!(view["rooms"][4][3], "Boss");
}

#[test]
fn fish_rank_hunt_and_account_trophy_follow_terminal_header() {
    use quest::fishing::{FishingState, RANK_NAMES};
    let mut run = Session::new();
    fixtures::active_fishing_session(&mut run.state);
    let view = &preview(&mut run)["fish"];
    assert_eq!(
        view["rankProgress"],
        run.state.fishing.fish_toward_next_rank
    );
    assert_eq!(
        view["rankRequired"],
        FishingState::fish_required_for_rank(run.state.fishing.rank)
    );
    assert_eq!(
        view["nextRank"],
        RANK_NAMES[run.state.fishing.rank as usize]
    );
    assert_eq!(view["last"], "Perch");
    assert_eq!(view["maxRank"], false);
    run.state.fishing.rank = MAX_FISHING_RANK;
    run.state.fishing.leviathan_encounters = 9;
    run.state.fishing.lure_tracking_bonus = 0.135;
    run.state.fishing.lure_miss_ramp = 0.005;
    let idle = preview(&mut run);
    assert_eq!(idle["fish"]["leviathanHunt"], true);
    assert_eq!(idle["fish"]["nextRank"], "");
    assert_eq!(idle["fish"]["lureLabel"], "--");
    run.state.fishing.storm_lure_active = true;
    assert_eq!(preview(&mut run)["fish"]["lureLabel"], "+14.0%");
    run.state.fishing.leviathan_encounters = 10;
    assert_eq!(preview(&mut run)["fish"]["lureLabel"], "39.0%");
    // A second hero on this account has never encountered the Leviathan.
    run.state.fishing.leviathan_encounters = 0;
    run.achievements.unlock(AchievementId::StormLeviathan, None);
    let trophy = preview(&mut run);
    assert_eq!(trophy["fish"]["leviathanCaught"], true);
    assert_eq!(trophy["fish"]["leviathanHunt"], false);
    assert!(trophy["journal"]["path"]
        .as_array()
        .unwrap()
        .contains(&json!(["Leviathan", "Caught"])));
    assert!(!run.state.fishing.leviathan_caught);
}

#[test]
fn gear_shows_mythics_enhancement_power_and_noncontiguous_sigils() {
    let mut run = Session::new();
    run.state = fixtures::endgame("Rowan", run.state.last_save_time, &mut rand::rng());
    fixtures::unlock_storm_sigils(&mut run.state);
    run.state.storm_sigils.sigils.swap(1, 2);
    let gods = [
        GodItemId::Asprika,
        GodItemId::Sleipnir,
        GodItemId::Megingjord,
    ];
    for id in gods {
        fixtures::equip_god_item(&mut run.state, id);
    }
    run.enhancement.levels = [1, 2, 3, 4, 5, 6, 7];
    let view = preview(&mut run);
    for (i, slot) in GEAR_SLOTS.iter().enumerate() {
        let item = run.state.equipment.get(*slot).as_ref().unwrap();
        let multiplier = quest::enhancement::enhancement_multiplier(run.enhancement.levels[i]);
        let enhanced = (item.power() as f64 * multiplier).round() as u32;
        let row = &view["journal"]["gearPower"][i];
        assert_eq!(row["base"], item.power());
        assert_eq!(row["bonus"], enhanced - item.power());
        if let Some(id) = item.god_item_id {
            assert_eq!(
                view["equipment"][i][2],
                quest::god_items::get_god_item_definition(id).name
            );
            assert_eq!(view["equipment"][i][3], "God");
        }
    }
    assert_eq!(view["journal"]["sigilUnlocked"], 3);
    assert_eq!(view["journal"]["sigilSlots"][0]["value"], "+15.0% Kill XP");
    assert_eq!(view["journal"]["sigilSlots"][0]["grade"], "A");
    assert_eq!(view["journal"]["sigilSlots"][1]["slot"], 3);
}

#[test]
fn prestige_eta_tracks_spending_and_requirements_past_32_bits() {
    let mut run = Session::new();
    for (rank, level, per_second) in [
        (5, 45, 100),
        (u64::from(u32::MAX) + 1, 300_000, 1_000_000_000_000),
        (1, 24, 100),
        (0, 10, 100),
    ] {
        run.state.prestige_rank = rank;
        run.state.character_level = level;
        run.state.xp_rate_samples = [per_second; 10].into();
        let required = get_next_prestige_tier(rank).required_level;
        let view = run.journal();
        assert_eq!(view["nextPrestigeRank"], rank + 1);
        if u64::from(level) >= required {
            assert_eq!(view["prestigeEta"], Value::Null);
            continue;
        }
        let xp = xp_for_next_level(level) as f64
            + quest::core::xp::xp_between_levels(u64::from(level) + 1, required);
        let seconds = (xp / run.state.xp_per_hour().unwrap() as f64 * 3600.) as u64;
        assert_eq!(view["prestigeEta"], seconds);
    }
}

#[test]
fn progression_and_deep_timers_use_character_and_account_state() {
    let mut run = Session::new();
    let blank = run.journal();
    for key in [
        "xpPerHour",
        "levelEta",
        "prestigeEta",
        "missionEta",
        "nextCoreEta",
    ] {
        assert_eq!(blank.get(key), Some(&Value::Null), "{key}");
    }
    let now = UtcTime::now();
    run.state = fixtures::midgame("Rowan", now.as_secs(), &mut rand::rng());
    run.state.prestige_rank = SOULFORGE_MIN_PRESTIGE_RANK - 1;
    run.state.equipment.amulet.as_mut().unwrap().attributes.cha = 8;
    run.state.recalculate_derived_stats(&run.enhancement.levels);
    run.state.xp_rate_samples.extend([1; 10]);
    run.state.character_xp = 70;
    run.state.cached_power_rating = 5432.9;
    run.deep = fixtures::deep_state_active(now);
    fixtures::unlock_power_cores(&mut run.achievements, 2, now.as_secs());
    let next = get_next_prestige_tier(run.state.prestige_rank);
    let remaining = xp_for_next_level(run.state.character_level) - run.state.character_xp;
    let total = remaining as f64
        + quest::core::xp::xp_between_levels(
            u64::from(run.state.character_level) + 1,
            next.required_level,
        );
    let view = &preview(&mut run)["journal"];
    assert_eq!(view["power"], 5432);
    assert_eq!(view["xpPerHour"], 3600);
    // The terminal converts to hours first and truncates fractional seconds.
    let eta = |xp: f64| (xp / run.state.xp_per_hour().unwrap() as f64 * 3600.) as u64;
    assert_eq!(view["levelEta"], eta(remaining as f64));
    assert_eq!(view["prestigeEta"], eta(total));
    let mult = quest::core::xp::prestige_multiplier(
        run.state.prestige_rank,
        run.state.cached_derived_stats.charisma_modifier,
    );
    assert!((view["prestigeMultiplier"].as_f64().unwrap() - mult).abs() < 1e-9);
    let unlocks = view["nextUnlocks"].as_array().unwrap();
    assert!(unlocks.contains(&json!("Soulforge")) && unlocks.contains(&json!("Stormglass")));
    // Fixture has a mission ending in 2h, one ready core and one still filling.
    let elapsed = (UtcTime::now() - now).as_secs() + 1;
    assert!((7200 - elapsed..=7200).contains(&view["missionEta"].as_i64().unwrap()));
    assert!((21600 - elapsed..=21600).contains(&view["nextCoreEta"].as_i64().unwrap()));
    run.state.character_level = next.required_level.try_into().unwrap();
    assert_eq!(run.journal()["prestigeEta"], Value::Null);
    run.state.prestige_rank = HAVEN_MIN_PRESTIGE_RANK - 1;
    assert!(run.journal()["nextUnlocks"]
        .as_array()
        .unwrap()
        .contains(&json!("Haven")));
}

/// A full playtest of Act I ends near level 300,000. Quick tests stay small, so
/// this tells the contract that no C++ may read these as 32-bit integers.
#[test]
fn late_experience_needs_more_than_32_bits() {
    let mut run = Session::new();
    run.state = fixtures::midgame("Rowan", UtcTime::now().as_secs(), &mut rand::rng());
    run.state.character_level = 300_000;
    let goal = xp_for_next_level(run.state.character_level);
    run.state.character_xp = goal - 1;
    run.state.xp_rate_samples.extend([2_000_000; 10]);
    let mut dungeon = fixtures::dungeon_in_progress(11);
    dungeon.xp_earned = goal;
    run.state.active_dungeon = Some(dungeon);
    let view = preview(&mut run);
    assert!(goal > i32::MAX as u64);
    assert_eq!(view["dungeon"]["xp"], goal);
    assert_eq!(view["goal"], goal);
    assert_eq!(view["xp"], goal - 1);
    assert_eq!(view["journal"]["xpPerHour"], 7_200_000_000_u64);
}

#[test]
fn frontier_follows_explicit_region_unlocks_after_spending_prestige() {
    let mut run = Session::new();
    fixtures::advance_to_zone(&mut run.state, FINAL_ZONE_ID, 1);
    assert!(run.journal()["hint"]
        .as_str()
        .unwrap()
        .contains("Stormbreaker"));
    run.achievements
        .unlock(AchievementId::TheStormbreaker, None);
    assert_eq!(run.journal()["hint"], "");
    for start in [FIRST_FRACTURE_ZONE_ID, FIRST_LOOM_ZONE_ID] {
        fixtures::advance_to_zone(&mut run.state, start - 1, 1);
        run.deep.persistent.fracture_zone_cap = LAST_FRACTURE_ZONE_ID;
        run.state.zone_progression.unlock_zone(start);
        assert_eq!(run.journal()["hint"], "");
    }
}

#[test]
fn deep_page_reports_live_mission_crew_and_each_power_core() {
    use quest::deep::{self, MercArchetype, MercQuality, MercStatus, MissionStatus};
    use quest::power_cores::ALL_POWER_CORES;
    let mut run = Session::new();
    assert_eq!(run.journal().get("deep"), Some(&Value::Null));
    let now = UtcTime::now();
    run.deep = fixtures::deep_state_active(now);
    fixtures::unlock_power_cores(&mut run.achievements, 2, now.as_secs());
    let states = [
        MercStatus::Available,
        MercStatus::OnMission(1),
        MercStatus::Injured {
            recover_at: now + SignedDuration::from_hours(1),
        },
        MercStatus::Lost,
    ];
    for (id, status) in (1..).zip(states) {
        let mut merc = deep::generate_mercenary(
            id,
            MercArchetype::Scout,
            MercQuality::Common,
            &mut rand::rng(),
        );
        merc.status = status;
        run.deep.session.roster.insert(id, merc);
    }
    let view = run.journal();
    let panel = &view["deep"];
    let p = &run.deep.persistent;
    assert_eq!(panel["guild"], p.guild_rank.display_name());
    assert_eq!(
        panel["capacity"],
        deep::effective_concurrent_missions(p.guild_rank, p.deepest_layer_reached)
    );
    assert_eq!(panel["frontier"], p.frontier_layer());
    assert_eq!(panel["marks"], run.deep.session.warband_marks);
    assert_eq!(panel["rosterCapacity"], p.guild_rank.max_roster());
    for key in ["active", "available", "onMission", "injured"] {
        assert_eq!(panel[key], 1, "{key}");
    }
    assert_eq!(panel["events"], 0);
    assert_eq!(panel["reports"], 0);
    // The fixture's five-hour mission started three hours ago.
    assert!((0.60..0.61).contains(&panel["missionProgress"].as_f64().unwrap()));
    let cores = panel["cores"].as_array().unwrap();
    assert_eq!(cores.len(), ALL_POWER_CORES.len());
    for (i, (badge, def)) in cores.iter().zip(ALL_POWER_CORES).enumerate() {
        assert_eq!(badge["name"], def.name);
        assert_eq!(badge["layer"], def.required_layer);
        assert_eq!(badge["prPerDay"], def.pr_per_day);
        assert_eq!(badge["unlocked"], i < 2);
        assert_eq!(badge["ready"], i == 1);
        assert_eq!(badge["remaining"].is_null(), i >= 2);
    }
    assert_eq!(
        panel["prPerDay"],
        ALL_POWER_CORES[0].pr_per_day + ALL_POWER_CORES[1].pr_per_day
    );
    assert!((0.5..0.51).contains(&cores[0]["fill"].as_f64().unwrap()));
    assert_eq!(cores[0]["remaining"], view["nextCoreEta"]);
    assert_eq!(cores[1]["remaining"], 0);
    assert_eq!(cores[1]["fill"], 1.);
    assert_eq!(cores[2]["fill"], 0.);
    run.deep.session.active_missions[0].status = MissionStatus::EventPending;
    assert_eq!(run.journal()["deep"]["events"], 1);
    run.deep.session.active_missions.clear();
    let idle = run.journal();
    assert_eq!(idle["missionEta"], Value::Null);
    assert_eq!(idle["deep"]["missionProgress"], Value::Null);
}

#[test]
fn character_page_preserves_signed_modifiers_and_hides_the_unreleased_act() {
    let mut run = Session::new();
    run.state
        .attributes
        .set(AttributeType::Strength, BASE_ATTRIBUTE_VALUE + 6);
    run.state
        .attributes
        .set(AttributeType::Wisdom, BASE_ATTRIBUTE_VALUE - 4);
    let page = run.journal();
    assert_eq!(page["attributeCap"], run.state.get_attribute_cap());
    for attr in AttributeType::all() {
        assert_eq!(page["attributes"][attr.index()][0], attr.abbrev());
        assert_eq!(
            page["attributeModifiers"][attr.index()],
            run.state.attributes.modifier(attr)
        );
    }
    assert_eq!(page["ready"], false);
    run.state.vessel_signal_discovered = true;
    let done = run.journal();
    assert_eq!(done["lastZoneCleared"], true);
    assert_eq!(done["ready"], false);
    assert_eq!(done["hint"], page["hint"]);
    assert_eq!(
        done["path"].as_array().unwrap().last().unwrap()[1],
        format!("Zone {LAST_LOOM_ZONE_ID} cleared")
    );
    let hidden = |page: &Value| {
        let text = page.to_string().to_ascii_lowercase();
        for hidden in ["vessel", "signal", "launch", "reserve", "beacon"] {
            assert!(!text.contains(hidden), "{hidden}");
        }
    };
    hidden(&done);
    run.finish_tick(&mut quest::TickResult {
        events: vec![
            TickEvent::VesselSignalDiscovered,
            TickEvent::VesselWhisper {
                message: quest::vessel::whisper_message(1),
            },
            TickEvent::VesselWhisper {
                message: quest::vessel::whisper_message(4),
            },
        ],
        ..Default::default()
    });
    hidden(&run.journal());
    run.input("V");
    assert!(run.state.vessel_signal_discovered);
    assert!(!run.state.vessel_departure_seen);
    assert!(!run.has_game_panel());
}

pub(crate) fn isolated_profile(test_name: &str) -> Option<std::path::PathBuf> {
    // QUEST_DIR is process-global. Isolate the real on-disk save/load test
    // from the terminal game, editor captures and every other unit test.
    use std::{env, fs, process::Command};
    const CHILD: &str = "QUEST_BRIDGE_TEST_SAVE_ROOT";
    let Some(root) = env::var_os(CHILD) else {
        let id = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .unwrap()
            .as_nanos();
        let dir = env::temp_dir().join(format!("quest-bridge-{id}"));
        fs::create_dir(&dir).unwrap();
        let result = Command::new(env::current_exe().unwrap())
            .args(["--exact", test_name])
            .env(CHILD, &dir)
            .env("QUEST_DIR", dir.join("Saved/QuestProfiles"))
            .env("QUEST_UNREAL_SAVE", "1")
            .env("QUEST_UNREAL_ROSTER", "1")
            .env_remove("QUEST_IMPORT_REVIEW")
            .env("QUEST_CLI_DIR", dir.join("terminal"))
            .output()
            .unwrap();
        fs::remove_dir_all(dir).unwrap();
        assert!(
            result.status.success(),
            "{}\n{}",
            String::from_utf8_lossy(&result.stdout),
            String::from_utf8_lossy(&result.stderr)
        );
        assert!(String::from_utf8_lossy(&result.stdout).contains("1 passed"));
        return None;
    };
    let dir = std::path::PathBuf::from(root).join("Saved/QuestProfiles");
    assert_eq!(quest::core::paths::get_quest_dir().unwrap(), dir);
    assert!(!dir.exists());
    Some(dir)
}

#[test]
fn original_keys_create_save_resume_and_leave_the_roster() {
    use quest::challenges::{create_challenge, ChallengeType};
    let Some(_) =
        isolated_profile("regression::original_keys_create_save_resume_and_leave_the_roster")
    else {
        return;
    };
    // Exercise the same UTF-8 commands and lifetime as UE. The child has a
    // completely empty, disposable account. No seeded saves or debug inputs.
    let open = || {
        let session = quest_start();
        assert!(!session.is_null());
        unsafe { Box::from_raw(session) }
    };
    let close = |session| unsafe { quest_stop(Box::into_raw(session)) };
    let key = |session: &mut Session, name: &str| {
        let command = CString::new(name).unwrap();
        unsafe { quest_input(session, command.as_ptr(), 0) };
        frame(session)
    };
    let type_name = |session: &mut Session, name: &str| {
        for letter in name.chars() {
            key(session, &format!("Text:{letter}"));
        }
    };
    let mut first = open();
    let initial = key(&mut first, "Enter");
    let page = &initial["panel"]["lobby"];
    assert_eq!(page["page"], "create");
    assert_eq!(page["firstLaunch"], true);
    assert_eq!(page["heroes"], json!([]));
    for hidden in ["rooms", "totalRooms", "deepest", "enhancements"] {
        assert_eq!(page.get(hidden), Some(&Value::Null));
    }
    type_name(&mut first, "Unfinished");
    assert_eq!(key(&mut first, "Escape")["quit"], true);
    close(first);

    let mut game = open();
    type_name(&mut game, "Nia");
    let created = key(&mut game, "Enter");
    let roster = &created["panel"]["lobby"];
    assert_eq!(roster["firstLaunch"], false);
    assert_eq!(roster["heroes"][0]["name"], "Nia");
    for (command, editor) in [("N", "create"), ("R", "rename"), ("D", "delete")] {
        assert_eq!(key(&mut game, command)["panel"]["lobby"]["page"], editor);
        if editor == "delete" {
            type_name(&mut game, "nia");
            let declined = key(&mut game, "Enter");
            assert!(!declined["panel"]["lobby"]["warning"]
                .as_str()
                .unwrap()
                .is_empty());
        }
        let back = key(&mut game, "Escape");
        assert_eq!(back["quit"], false);
        assert_eq!(back["panel"]["lobby"]["heroes"][0]["name"], "Nia");
    }
    // The hero behind the list is not in play. Choosing a new one opens the story.
    assert_eq!(created["moments"]["told"], json!([]));
    let begun = key(&mut game, "Enter");
    assert_eq!(begun["hero"], "Nia");
    assert_eq!(begun["moments"]["told"][0][1], "Opening");
    for _ in 0..10 {
        unsafe { quest_step(&mut *game) };
    }
    let played = frame(&game);
    assert_eq!(played["journal"]["time"], 1);
    if game.state.challenge_menu.challenges.is_empty() {
        let home = key(&mut game, "Escape");
        assert_eq!(home["panel"]["lobby"]["heroes"][0]["time"], 1);
    } else {
        key(&mut game, "Escape");
        key(&mut game, "Enter");
    }
    close(game);
    let mut loaded = open();
    let restored = key(&mut loaded, "Enter");
    assert_eq!(restored["moments"]["told"], json!([]));
    for field in ["hero", "xp", "level", "equipment", "zoneId", "subId"] {
        assert_eq!(restored[field], played[field], "{field}");
    }
    assert_eq!(restored["journal"]["time"], 1);
    assert_eq!(
        restored["journal"]["objective"],
        played["journal"]["objective"]
    );
    // Pending challenges require an additional confirmation. Cancel once.
    loaded
        .state
        .challenge_menu
        .add_challenge(create_challenge(&ChallengeType::Rune));
    key(&mut loaded, "Escape");
    assert!(matches!(loaded.ui.overlay, GameOverlay::QuitConfirm));
    assert_eq!(key(&mut loaded, "Escape")["panel"], Value::Null);
    key(&mut loaded, "Escape");
    assert_eq!(
        key(&mut loaded, "Enter")["panel"]["lobby"]["page"],
        "heroes"
    );
    key(&mut loaded, "D");
    type_name(&mut loaded, "Nia");
    assert_eq!(
        key(&mut loaded, "Enter")["panel"]["lobby"]["heroes"],
        json!([])
    );
    // After deleting the last hero, N still opens an optional editor.
    let editor = key(&mut loaded, "N");
    assert_eq!(editor["panel"]["lobby"]["page"], "create");
    assert_eq!(editor["panel"]["lobby"]["firstLaunch"], false);
    let home = key(&mut loaded, "Escape");
    assert_eq!(home["panel"]["lobby"]["page"], "heroes");
    assert_eq!(home["quit"], false);
    assert_eq!(key(&mut loaded, "Escape")["quit"], true);
    close(loaded);
    let manager = quest::character::manager::CharacterManager::new().unwrap();
    assert!(manager.list_characters().unwrap().is_empty());
}

#[test]
fn roster_titles_and_suspension_round_trip_an_isolated_save() {
    use std::fs;
    let Some(dir) =
        isolated_profile("regression::roster_titles_and_suspension_round_trip_an_isolated_save")
    else {
        return;
    };
    let manager = quest::character::manager::CharacterManager::new().unwrap();
    let original = fixtures::fresh("Orin", UtcTime::now().as_secs());
    manager.save_character(&original).unwrap();
    let mut saved = quest::Achievements::default();
    saved.unlock(AchievementId::Level100, None);
    quest::achievements::save_achievements(&saved).unwrap();
    let filename = manager.list_characters().unwrap().remove(0).filename;
    let before = fs::read(dir.join(&filename)).unwrap();

    let mut run = Session::new();
    run.resume().unwrap();
    run.state.last_save_time -= 3600;
    run.step();
    assert_eq!(frame(&run)["resumed"], false);
    assert_eq!(frame(&run)["panel"]["lobby"]["heroes"][0]["name"], "Orin");
    run.input("T");
    assert!(!run.has_game_panel());
    assert_eq!(preview(&mut run)["panel"]["lobby"]["page"], "heroes");
    run.input("!");
    assert!(
        matches!(&run.ui.overlay, GameOverlay::BrowserLink {url} if url.ends_with("/issues/new"))
    );
    run.input("Escape");
    // A debug-only unlock must not follow the selected title onto disk.
    run.achievements.unlock(AchievementId::Level250, None);
    run.input("A");
    let category = |s: &Session| match &s.ui.overlay {
        GameOverlay::Achievements { browser, .. } => browser.selected_category,
        _ => panic!("expected the startup achievements browser"),
    };
    let initial = category(&run);
    for (next, prev) in [("Period", "Comma"), ("Text:>", "Text:<")] {
        run.input(next);
        assert_ne!(category(&run), initial);
        run.input(prev);
        assert_eq!(category(&run), initial);
    }
    run.input("T");
    run.input("Period");
    assert_eq!(category(&run), initial);
    run.input("Enter");
    let saved = quest::achievements::load_achievements();
    assert_eq!(saved.selected_title, Some(AchievementId::Level100));
    assert!(saved.is_unlocked(AchievementId::Level100));
    assert!(!saved.is_unlocked(AchievementId::Level250));
    assert_eq!(fs::read(dir.join(&filename)).unwrap(), before);
    run.input("Escape");
    let lobby = &preview(&mut run)["panel"]["lobby"];
    assert_eq!(lobby["title"], run.title());
    assert!(!run.title().is_empty());
    assert_eq!(lobby["heroes"][0]["name"], "Orin");
    assert_eq!(lobby["score"], run.achievements.achievement_score());
    run.input("Enter");
    assert_eq!(run.state.character_name, "Orin");
    assert_eq!(preview(&mut run)["resumed"], true);
    assert_eq!(preview(&mut run)["resumed"], false);
    run.input("T");
    assert!(!run.has_panel());
    assert!(!dir.join(".git").exists());
    assert!(!dir.join(".cloud.json").exists());

    run.ui.overlay = GameOverlay::LeviathanCatchMiss {
        lure_consumed: true,
    };
    run.state.play_time_seconds += 1;
    run.state.last_save_time -= AUTOSAVE_INTERVAL_SECONDS as i64;
    run.step();
    assert_eq!(run.tick, 0);
    run.autosave_if_due(Instant::now() + Duration::from_secs(AUTOSAVE_INTERVAL_SECONDS));
    assert_eq!(
        manager.load_character(&filename).unwrap().play_time_seconds,
        1
    );
    assert!(UtcTime::now().as_secs() - run.state.last_save_time < 5);

    run.state.last_save_time -= 3600;
    run.step();
    assert_eq!(run.tick, 0, "no extra combat on the resume frame");
    assert_eq!(frame(&run)["resumed"], true);
    let GameOverlay::OfflineWelcome { report } = &run.ui.overlay else {
        panic!("expected Quest's offline report");
    };
    let stats = quest::DerivedStats::calculate_derived_stats(
        &original.attributes,
        &original.equipment,
        &original.cached_enhancement_levels,
    );
    let rate = quest::core::xp::xp_gain_per_tick(
        original.prestige_rank,
        stats.xp_multiplier,
        stats.charisma_modifier,
    );
    let xp = quest::core::offline::calculate_offline_xp(report.elapsed_seconds, rate, 0.);
    assert_eq!(report.xp_gained, xp as u64);
    let loaded = manager.load_character(&filename).unwrap();
    assert_eq!(loaded.character_level, run.state.character_level);
    assert_eq!(loaded.character_xp, run.state.character_xp);
    assert_eq!(
        quest::achievements::load_achievements().highest_level,
        loaded.character_level
    );
    assert_eq!(preview(&mut run)["resumed"], false);
    // Sleep again with the first report open. An intervening autosave
    // must not swallow either interval or credit the first one twice.
    for _ in 0..2 {
        run.state.last_save_time -= 3600;
        assert!(!run.resume_from_sleep());
        run.autosave_if_due(Instant::now() + Duration::from_secs(AUTOSAVE_INTERVAL_SECONDS));
        assert_eq!(run.state.character_level, loaded.character_level);
        assert_eq!(run.state.character_xp, loaded.character_xp);
    }
    run.input("Enter");
    run.step();
    let GameOverlay::OfflineWelcome { report } = &run.ui.overlay else {
        panic!("expected the deferred report");
    };
    assert!((7200..7260).contains(&report.elapsed_seconds));
    assert_eq!(run.tick, 0);
    run.input("Enter");
    run.step();
    assert_eq!(frame(&run)["resumed"], false);
    assert_eq!(run.tick, 1);

    // A single OS poll can contain several queued keys. The fresh
    // report must survive all of them. No extra tick or second credit.
    run.state.last_save_time -= 3600;
    for key in [c"Left", c"Right"] {
        unsafe { quest_poll(&mut run, key.as_ptr(), 0) };
        assert_eq!(frame(&run)["resumed"], false);
        assert!(!matches!(
            run.ui.overlay,
            GameOverlay::OfflineWelcome { .. }
        ));
    }
    unsafe { quest_poll(&mut run, std::ptr::null(), 0) };
    assert!(matches!(run.ui.overlay, GameOverlay::OfflineWelcome { .. }));
    assert_eq!(frame(&run)["resumed"], true);
    assert_eq!(run.tick, 1);
    run.input("Enter");

    // The first callback after waking can also be a real-time frame.
    run.state.last_save_time -= 3600;
    unsafe { quest_input(&mut run, c"".as_ptr(), 3_600_000) };
    assert_eq!(frame(&run)["resumed"], true);
    unsafe { quest_input(&mut run, c"Enter".as_ptr(), 0) };
    assert_eq!(frame(&run)["resumed"], false);
    assert_eq!(run.tick, 1);

    run.achievements.unlock(AchievementId::BossHunterI, None);
    run.achievements.clear_pending_notifications();
    assert!(run
        .achievements
        .is_recently_unlocked(AchievementId::BossHunterI));
    run.to_select();
    assert!(run
        .achievements
        .is_recently_unlocked(AchievementId::BossHunterI));
    run.haven = fixtures::haven_built();
    run.deep = fixtures::deep_state_active(UtcTime::now());
    run.enhancement.discovered = true;
    run.enhancement.levels = [5, 2, 1, 0, 1, 2, 3];
    let lobby = &preview(&mut run)["panel"]["lobby"];
    assert_eq!(lobby["rooms"], run.haven.rooms_built());
    assert_eq!(lobby["totalRooms"], run.haven.total_rooms());
    assert_eq!(lobby["deepest"], run.deep.persistent.deepest_layer_reached);
    assert_eq!(lobby["enhancements"], json!(run.enhancement.levels));
}

#[test]
fn corrupt_character_slots_allow_exact_confirmation_without_deleting_shared_files() {
    let Some(root) = isolated_profile("regression::corrupt_character_slots_allow_exact_confirmation_without_deleting_shared_files") else {return};
    std::fs::create_dir_all(&root).unwrap();
    let open = || {
        let mut s = Session::new();
        s.resume().unwrap();
        s
    };
    {
        let file = "raven.json";
        std::fs::write(root.join(file), b"bad character").unwrap();
        let mut s = open();
        s.input("Enter");
        assert!(s.ui.profiles.lobby.is_some());
        let heroes = &s.panel()["lobby"]["heroes"];
        assert_eq!(heroes.as_array().unwrap().len(), 1);
        assert_eq!(heroes[0]["file"], file);
        assert_eq!(heroes[0]["damaged"], true);
        s.input("D");
        assert_eq!(s.panel()["lobby"]["page"], "delete");
        s.input("Enter");
        assert!(root.join(file).exists());
        for ch in "[CORRUPTED]".chars() {
            s.input(&format!("Text:{ch}"));
        }
        s.input("Enter");
        assert!(!root.join(file).exists());
    }
    let mut s = open();
    std::fs::write(root.join("haven.json"), b"bad account").unwrap();
    s.to_select();
    s.input("D");
    assert_eq!(s.panel()["lobby"]["page"], "heroes");
    assert!(s.panel()["lobby"]["warning"]
        .as_str()
        .unwrap()
        .contains("shared"));
    assert_eq!(
        std::fs::read(root.join("haven.json")).unwrap(),
        b"bad account"
    );
}

// Windows reserves these names for devices, even with an extension.
#[test]
fn heroes_named_like_a_windows_device_are_still_there_next_time() {
    let Some(root) = isolated_profile(
        "regression::heroes_named_like_a_windows_device_are_still_there_next_time",
    ) else {
        return;
    };
    let open = || {
        let mut run = Session::new();
        run.start_roster_from(&root, root.join("unused-test-source"), false)
            .unwrap();
        run
    };
    let mut run = open();
    for (index, name) in ["Nul", "Con"].iter().enumerate() {
        run.with_files(|s| {
            if index > 0 {
                s.input("N");
            }
            for c in name.chars() {
                s.input(&format!("Text:{c}"));
            }
            s.input("Enter");
        });
    }
    drop(run);
    let mut run = open();
    let lobby = run.with_files(|s| s.panel())["lobby"].clone();
    let mut names: Vec<_> = lobby["heroes"]
        .as_array()
        .unwrap()
        .iter()
        .map(|hero| hero["name"].as_str().unwrap())
        .collect();
    names.sort();
    assert_eq!(names, ["Con", "Nul"], "{lobby}");
    assert!(root.read_dir().unwrap().count() >= 2);
}

#[test]
fn roster_follows_the_played_hero_and_keeps_its_own_achievement_section() {
    let Some(root) = isolated_profile(
        "regression::roster_follows_the_played_hero_and_keeps_its_own_achievement_section",
    ) else {
        return;
    };
    // Make the order deterministic even when all writes take one second.
    // Playing the second hero must move that hero to the top.
    let manager = quest::character::manager::CharacterManager::new().unwrap();
    let now = UtcTime::now().as_secs();
    for (name, age) in [("Ash", 10), ("Birch", 20)] {
        manager.save_character(&fixtures::fresh(name, now)).unwrap();
        let path = root.join(format!("{}.json", name.to_lowercase()));
        let mut hero: Value = serde_json::from_slice(&std::fs::read(&path).unwrap()).unwrap();
        hero["last_save_time"] = json!(now - age);
        std::fs::write(path, hero.to_string()).unwrap();
    }
    let mut run = Session::new();
    run.start_roster_from(&root, root.join("unused-test-source"), false)
        .unwrap();
    let mut key = |input: &str| {
        run.with_files(|s| {
            s.input(input);
            s.panel()
        })
    };
    assert_eq!(key("Down")["lobby"]["cursor"], 1);
    assert_eq!(key("A")["achievements"]["category"], 0);
    let second = key("Right")["achievements"]["category"].clone();
    assert_eq!(second, 1);
    assert_eq!(key("Down")["achievements"]["selected"], 1);
    assert_eq!(key("Escape")["lobby"]["cursor"], 1);
    let reopened = key("A");
    assert_eq!(reopened["achievements"]["category"], second);
    assert_eq!(reopened["achievements"]["selected"], 0);
    key("T");
    assert_eq!(key("Escape")["achievements"]["category"], second);
    assert_eq!(key("A")["lobby"]["cursor"], 1);

    assert_eq!(key("R")["lobby"]["page"], "rename");
    assert_eq!(key("Escape")["lobby"]["cursor"], 1);
    key("R");
    for c in "Wren".chars() {
        key(&format!("Text:{c}"));
    }
    let renamed = key("Enter");
    assert_eq!(renamed["lobby"]["cursor"], 1);
    assert_eq!(renamed["lobby"]["heroes"][1]["name"], "Wren");
    key("Enter");
    // Inside the game A always starts on the first category.
    assert_eq!(key("A")["achievements"]["category"], 0);
    key("Right");
    key("Right");
    key("Escape");
    let returned = key("Escape");
    let lobby = &returned["lobby"];
    assert_eq!(lobby["cursor"], 0);
    assert_eq!(lobby["heroes"][0]["name"], "Wren");
    assert_eq!(key("A")["achievements"]["category"], second);
    key("A");
    key("D");
    assert_eq!(key("Escape")["lobby"]["cursor"], 0);
    key("Down");
    key("N");
    assert_eq!(key("Escape")["lobby"]["cursor"], 0);
}

#[test]
fn loom_frontier_distinguishes_account_ascension_from_boss_advancement() {
    use quest::{
        loom::{self, PatternMilestone},
        zones::{self, BossDefeatResult},
    };
    for milestone in [
        PatternMilestone::WovenFrontier,
        PatternMilestone::TheUnraveling,
        PatternMilestone::GrandDesign,
        PatternMilestone::FinalWeave,
    ] {
        let next = milestone.start_zone_id();
        let current = next - 1;
        let boss = zones::get_zone(current).unwrap().subzones.len() as u32;
        let prestige = zones::get_zone(next).unwrap().prestige_requirement;
        let ascension = milestone.ascension_level_unlocked().unwrap();
        let mut run = Session::new();
        fixtures::advance_to_zone(&mut run.state, current, boss);
        run.state.ascension_level = ascension - 1;
        run.state.prestige_rank = prestige - 1;
        run.deep.persistent.fracture_zone_cap = LAST_FRACTURE_ZONE_ID;
        loom::complete_discovery(&mut run.loom);
        let patterns = milestone.pattern_count();
        for p in run.loom.persistent.patterns.iter_mut().take(patterns - 1) {
            p.completed = true;
        }
        assert!(run.journal()["hint"].as_str().unwrap().contains("Weave"));
        run.loom.persistent.patterns[patterns - 1].completed = true;
        assert!(run.journal()["hint"]
            .as_str()
            .unwrap()
            .contains(&format!("Requires P{prestige}")));
        run.state.prestige_rank = prestige;
        let cap = loom::loom_zone_cap_for_patterns(run.loom.persistent.completed_pattern_count());
        zones::sync_account_zone_unlocks(
            &mut run.state.zone_progression,
            true,
            LAST_FRACTURE_ZONE_ID,
            prestige,
            cap,
            run.state.ascension_level,
        );
        assert!(!run.state.zone_progression.is_zone_unlocked(next));
        assert_eq!(
            run.journal()["hint"],
            format!("Zone {next}  /  Requires Ascension {ascension}")
        );
        // Verify the same production path called by combat::damage. Without
        // the level the boss sends the hero back around the same zone, even
        // if an older version of Quest had already opened the next one.
        run.state.zone_progression.unlock_zone(next);
        assert_eq!(
            run.journal()["hint"],
            format!("Zone {next}  /  Requires Ascension {ascension}")
        );
        let held = run.state.zone_progression.on_boss_defeated_with_cap(
            prestige,
            &mut run.achievements,
            LAST_FRACTURE_ZONE_ID,
            cap,
            run.state.ascension_level,
        );
        assert!(matches!(held, BossDefeatResult::LoomZoneCycle { zone_id } if zone_id == current));
        assert_eq!(run.state.zone_progression.current_zone_id, current);
        run.state.ascension_level = ascension;
        fixtures::advance_to_zone(&mut run.state, current, boss);
        assert_eq!(run.journal()["hint"], "");
        let outcome = run.state.zone_progression.on_boss_defeated_with_cap(
            prestige,
            &mut run.achievements,
            LAST_FRACTURE_ZONE_ID,
            cap,
            run.state.ascension_level,
        );
        assert!(
            matches!(outcome,BossDefeatResult::ZoneComplete{new_zone_id,..} if new_zone_id==next)
        );
        assert_eq!(run.state.zone_progression.current_zone_id, next);
    }
}

#[test]
fn ticker_keeps_native_item_colors_glyphs_and_fractional_scroll() {
    let mut run = Session::new();
    run.state.ticker.viewport_width = 120;
    let drop = |equipped| TickEvent::ItemDropped {
        item_name: "Windblade".into(),
        rarity: quest::Rarity::Epic,
        tier: 4,
        ilvl: 75,
        power: 343,
        equipped,
        slot: "Weapon".into(),
        stats: String::new(),
        from_boss: false,
    };
    quest::tick_events::apply_tick_events(&mut run.state, &[drop(true), drop(false)]);
    run.state.ticker.tick();
    let shown = preview(&mut run);
    assert_eq!(
        shown["journal"]["scroll"].as_f64(),
        Some(run.state.ticker.scroll_offset)
    );
    assert_ne!(run.state.ticker.scroll_offset.fract(), 0.);
    let note = &shown["journal"]["ticker"][0];
    assert_eq!(note[0], "Epic T4 Windblade Z7 ⚡343 🔨");
    assert_eq!(note[1], run.state.ticker.visible_entries(120)[0].1);
    assert_eq!(note[3], '⚔' as u32);
    assert_eq!(note[4], true);
    assert_eq!(note[5][3], json!([" Z7", 0x555555]));
    assert_eq!(note[5][4], json!([" ⚡343", 0x00aaaa]));
    assert_eq!(note[5][5], json!([" 🔨", note[2]]));
    for _ in 0..95 {
        run.state.ticker.tick();
    }
    let after = preview(&mut run);
    assert_eq!(
        after["journal"]["ticker"][1][0],
        "Epic T4 Windblade Z7 ⚡343"
    );
    if std::env::var_os("QUEST_CAPTURE_FIXTURES").is_some() {
        let mut frames = serde_json::Map::new();
        for i in 0..65 {
            run.state.ticker.tick();
            frames.insert(format!("{i:05}"), preview(&mut run));
        }
        let dir = std::path::Path::new("../Saved/ArtReview");
        std::fs::create_dir_all(dir).unwrap();
        std::fs::write(
            dir.join("TickerMoves.json"),
            Value::Object(frames).to_string(),
        )
        .unwrap();
    }
}

#[test]
fn reels_project_every_catch_in_order_even_when_the_session_ends() {
    let mut run = Session::new();
    run.state.active_fishing = Some(quest::fishing::generate_fishing_session(&mut rand::rng()));
    let mut observed = vec![];
    let mut frames = Vec::new();
    let first = preview(&mut run);
    let n = first["fish"]["total"].as_u64().unwrap();
    assert_eq!(
        first["fish"]["ticksLeft"],
        run.state.active_fishing.as_ref().unwrap().ticks_remaining
    );
    frames.push(first);
    use quest::fishing::{CASTING_TICKS_MAX, REELING_TICKS_MAX, WAITING_TICKS_MAX};
    let limit = 2 + n * u64::from(CASTING_TICKS_MAX + WAITING_TICKS_MAX + REELING_TICKS_MAX);
    let mut end = None;
    for _ in 0..limit {
        let events = run.tick_game();
        let reported: Vec<Value> = events
            .iter()
            .filter_map(|event| match event {
                TickEvent::FishCaught {
                    fish_name, rarity, ..
                } if !fish_name.contains(" fish at ") => Some(json!([fish_name, rarity.name()])),
                _ => None,
            })
            .collect();
        run.render(events);
        let next = frame(&run);
        assert_eq!(next["catches"], json!(reported));
        if run.state.active_fishing.is_some() {
            assert_eq!(next["fish"]["swift"], false);
        }
        observed.extend(reported);
        let done = next["fish"].is_null();
        frames.push(next);
        if done {
            end = Some(frames.len() - 1);
            break;
        }
    }
    assert_eq!(observed.len() as u64, n);
    let last = end.expect("game never finished the session");
    assert_eq!(frames[last]["catches"][0], observed.last().unwrap().clone());
    assert_eq!(run.state.fishing.total_fish_caught as u64, n);
    assert_eq!(preview(&mut run)["catches"], json!([]));
    if std::env::var_os("QUEST_CAPTURE_FIXTURES").is_some() {
        for _ in 0..64 {
            let events = run.tick_game();
            run.render(events);
            frames.push(frame(&run));
        }
        let first_hit = frames
            .iter()
            .position(|v| v["catches"][0].is_array())
            .unwrap();
        let dir = std::path::Path::new("../Saved/ArtReview");
        std::fs::create_dir_all(dir).unwrap();
        for (name, lo, hi) in [
            ("CastAgain", first_hit.saturating_sub(34), first_hit + 30),
            ("LastReel", last.saturating_sub(29), last + 32),
            ("DryLand", last.saturating_sub(12), last + 64),
        ] {
            let take = frames[lo..=hi]
                .iter()
                .enumerate()
                .map(|(i, s)| (format!("{i:05}"), s.clone()))
                .collect();
            std::fs::write(
                dir.join(format!("{name}.json")),
                Value::Object(take).to_string(),
            )
            .unwrap();
        }
    }
}

#[test]
fn double_reels_do_not_drop_the_first_fish_or_invent_a_legendary() {
    let mut run = Session::new();
    run.render(vec![
        TickEvent::FishCaught {
            fish_name: "Perch".into(),
            rarity: quest::Rarity::Common,
            message: "Caught Perch [Common]! +5 XP".into(),
        },
        TickEvent::FishCaught {
            fish_name: "Trout".into(),
            rarity: quest::Rarity::Magic,
            message: "Caught Trout [Uncommon]! +20 XP (DOUBLE!)".into(),
        },
    ]);
    let v = frame(&run);
    assert_eq!(
        v["catches"],
        json!([["Perch", "Common"], ["Trout", "Magic"]])
    );
    assert_eq!(v["landed"], false);
    assert_eq!(v["notice"], "Caught Trout [Uncommon]! +20 XP (DOUBLE!)");
    assert_eq!(preview(&mut run)["catches"], json!([]));
}

#[test]
fn action_poll_caps_motion_and_holds_the_welcome_until_the_round_closes() {
    use quest::challenges::{
        flappy::{FlappyBirdDifficulty, FlappyBirdGame},
        ActiveMinigame,
    };
    let Some(_root) = isolated_profile(
        "regression::action_poll_caps_motion_and_holds_the_welcome_until_the_round_closes",
    ) else {
        return;
    };
    let manager = quest::character::manager::CharacterManager::new().unwrap();
    manager
        .save_character(&fixtures::fresh("Orin", UtcTime::now().as_secs()))
        .unwrap();
    let mut run = Session::new();
    run.resume().unwrap();
    run.input("Enter");
    preview(&mut run);
    let mut direct = Session::new();
    for s in [&mut direct, &mut run] {
        s.state.active_minigame = Some(ActiveMinigame::FlappyBird(FlappyBirdGame::new(
            FlappyBirdDifficulty::Novice,
        )));
    }
    let motion = |s: &Session| {
        let Some(ActiveMinigame::FlappyBird(g)) = &s.state.active_minigame else {
            panic!("expected the active board")
        };
        (g.waiting_to_start, g.bird_y, g.bird_velocity, g.flap_timer)
    };
    run.state.last_save_time -= 3600;
    for key in [c"SpaceBar", c"SpaceBar"] {
        direct.input(key.to_str().unwrap());
        unsafe { quest_poll(&mut run, key.as_ptr(), 0) };
        assert_eq!(motion(&run), motion(&direct));
        assert_eq!(frame(&run)["resumed"], false);
    }
    assert!(!motion(&run).0);
    let launched = motion(&run);
    direct.realtime(3_600_000);
    unsafe { quest_poll(&mut run, std::ptr::null(), 3_600_000) };
    assert_ne!(launched, motion(&run));
    assert_eq!(motion(&run), motion(&direct));
    assert_eq!(frame(&run)["resumed"], true);
    assert!(frame(&run)["panel"]["board"].get("alert").is_none());
    assert_eq!(run.tick, 0);
    unsafe {
        quest_poll(&mut run, c"Escape".as_ptr(), 0);
        quest_poll(&mut run, std::ptr::null(), 0);
    }
    assert_eq!(motion(&run), motion(&direct));
    assert_eq!(frame(&run)["resumed"], false);
    assert_eq!(frame(&run)["panel"]["board"]["forfeit"], true);
    run.input("Escape");
    run.state.game_over_shown_at = Some(Instant::now() - Duration::from_secs(3));
    run.input("Enter");
    assert!(run.state.active_minigame.is_none());
    run.step();
    assert_eq!(frame(&run)["panel"]["decision"]["mode"], "OfflineWelcome");
    run.input("Enter");
    run.step();
    assert!(!matches!(
        run.ui.overlay,
        GameOverlay::OfflineWelcome { .. }
    ));
}

#[test]
fn quit_credits_sleep_waiting_behind_a_welcome() {
    let Some(_) = isolated_profile("regression::quit_credits_sleep_waiting_behind_a_welcome")
    else {
        return;
    };
    let manager = quest::character::manager::CharacterManager::new().unwrap();
    manager
        .save_character(&fixtures::fresh("Orin", UtcTime::now().as_secs()))
        .unwrap();
    let mut run = Session::new();
    run.resume().unwrap();
    run.input("Enter");
    run.state.last_save_time -= 3600;
    assert!(run.resume_from_sleep());
    let before = (run.state.character_level, run.state.character_xp);
    run.state.last_save_time -= 3600;
    assert!(!run.resume_from_sleep());
    run.input("Quit");
    assert!(run.ui.quit);
    let saved = manager.load_character("orin.json").unwrap();
    let after = (saved.character_level, saved.character_xp);
    assert!(after > before);
    assert_eq!(after, (run.state.character_level, run.state.character_xp));
}

/// A retreat and a kill both replace the opponent. Only the kill advances
/// encounter. Keep the actual sequence so Unreal can test its outgoing card,
/// the direction of the first stride and the surviving enemy together.
#[test]
fn boss_and_dungeon_departures() {
    for name in [
        "BossDeath",
        "BossEnrage",
        "BossVictory",
        "DungeonDeath",
        "MeadowDeath",
    ] {
        let mut run = Session::new();
        if name == "DungeonDeath" {
            run.state.active_dungeon = Some(fixtures::dungeon_in_progress(1));
        } else {
            let part = if name == "MeadowDeath" { 1 } else { 2 };
            fixtures::advance_to_zone(&mut run.state, 1, part);
            run.state.zone_progression.kills_in_subzone = KILLS_FOR_BOSS;
            run.state.zone_progression.fighting_boss = true;
        }
        quest::core::enemy_spawning::spawn_enemy_if_needed(&mut run.state, &mut rand::rng());
        let fight = &mut run.state.combat_state;
        match name {
            "BossVictory" => fight.current_enemy.as_mut().unwrap().current_hp = 1,
            "BossEnrage" => fight.boss_fight_timer = BOSS_ENRAGE_SECONDS - 1.,
            _ => {
                fight.player_current_hp = 1;
                fight.enemy_attack_timer = 1.;
            }
        }
        let mut shots = std::collections::BTreeMap::new();
        shots.insert("T000".to_string(), preview(&mut run));
        let first = run.encounter;
        let mut outcome = false;
        for i in 1..=52 {
            let events = run.tick_game();
            let resolved = !outcome
                && events.iter().any(|event| {
                    matches!(
                        (name, event),
                        ("BossVictory", TickEvent::SubzoneBossDefeated { .. })
                            | ("BossEnrage", TickEvent::BossEnrage { .. })
                            | ("BossDeath" | "MeadowDeath", TickEvent::CombatRetreat { .. })
                            | ("DungeonDeath", TickEvent::PlayerDiedInDungeon)
                    )
                });
            run.render(events);
            if resolved {
                outcome = true;
                assert_eq!(
                    run.state.zone_progression.current_subzone_id,
                    if name == "BossVictory" { 3 } else { 1 },
                    "{name}"
                );
                assert!(run.state.active_dungeon.is_none());
                assert!(!run.state.is_fighting_subzone_boss());
                assert_eq!(
                    run.encounter,
                    first + u32::from(name == "BossVictory"),
                    "{name}"
                );
            }
            shots.insert(format!("T{i:03}"), frame(&run));
        }
        assert!(outcome, "{name}");
        if std::env::var_os("QUEST_CAPTURE_FIXTURES").is_some() {
            std::fs::create_dir_all("../Saved/ArtReview").unwrap();
            std::fs::write(
                format!("../Saved/ArtReview/{name}.json"),
                serde_json::to_vec(&shots).unwrap(),
            )
            .unwrap();
        }
    }
}

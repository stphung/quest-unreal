//! Cross-check the native Journey and Deep readouts against Quest's own
//! prestige reset, zone masks and mission dispatcher. All sessions are in memory.
use super::*;
use quest::{
    combat::orchestration::resolve_combat_retreat,
    core::clock::UtcTime,
    deep::{self, GuildRank, MercArchetype, MercQuality, MercStatus, MissionType},
    fixtures,
    power_cores::ALL_POWER_CORES,
};
use rand::{rngs::StdRng, SeedableRng};

fn frame(run: &mut Session) -> Value {
    run.render(Vec::new());
    serde_json::from_slice(run.frame.as_bytes()).unwrap()
}

fn prestige(run: &mut Session) {
    let rank = run.state.prestige_rank;
    run.state.character_level = u32::try_from(get_next_prestige_tier(rank).required_level).unwrap();
    run.input("Text:p");
    run.input("Text:y");
    assert_eq!(run.state.prestige_rank, rank + 1);
    assert_eq!(run.state.zone_progression.current_zone_id, 1);
}

#[test]
fn journey_reads_completed_boss_sets_and_eligibility_across_resets() {
    let mut run = Session::new();
    let start = frame(&mut run);
    let route = &start["journal"]["journey"];
    assert_eq!(route["visible"], EXPANSE_ZONE_ID);
    assert_eq!(
        route["description"],
        get_subzone(1, 1).unwrap().1.description
    );
    assert_eq!(route["accessible"], 2);
    assert_eq!(route["completed"], 0);
    assert_eq!(route["gate"], "Z3 locked — need P5");
    assert_eq!(start["journal"]["deep"], Value::Null);

    fixtures::advance_to_zone(&mut run.state, 2, 2);
    run.state.prestige_rank = get_zone(3).unwrap().prestige_requirement - 1;
    assert_eq!(run.journal()["journey"]["completed"], 1);
    prestige(&mut run);
    let after = run.journal();
    assert_eq!(after["journey"]["completed"], 0);
    assert_eq!(after["journey"]["accessible"], 4);
    assert_eq!(after["journey"]["gate"], "Z5 locked — need P10");
    assert_eq!(after["hint"], ""); // Local route is open, further gate is not.
}

fn gateway(run: &mut Session, patterns: usize) {
    run.deep.persistent.discovered = true;
    run.deep.persistent.fracture_zone_cap = LAST_FRACTURE_ZONE_ID;
    run.state.cached_fracture_zone_cap = run.deep.persistent.fracture_zone_cap;
    run.deep.persistent.deepest_layer_reached = deep::GATEWAY_LAYER;
    run.deep.persistent.gateway_opened = true;
    quest::loom::complete_discovery(&mut run.loom);
    let l = &mut run.loom.persistent;
    for pattern in l.patterns.iter_mut().take(patterns) {
        pattern.completed = true;
    }
    l.active_pattern = patterns;
    run.state.cached_loom_zone_cap =
        quest::loom::loom_zone_cap_for_patterns(l.completed_pattern_count());
}

#[test]
fn journey_distinguishes_the_last_clear_from_meeting_all_act_one_goals() {
    let mut run = Session::new();
    gateway(&mut run, vessel::LAUNCH_REQUIRED_PATTERNS);
    fixtures::advance_to_zone(&mut run.state, LAST_LOOM_ZONE_ID, 1);
    run.state.ascension_level = vessel::LAUNCH_REQUIRED_ASCENSION;
    run.state.prestige_rank = vessel::LAUNCH_PR_COST;
    assert_eq!(run.journal()["ready"], false);
    run.state.vessel_signal_discovered = true;
    run.state.prestige_rank -= 1;
    let before = frame(&mut run);
    let journal = &before["journal"];
    assert_eq!(journal["lastZoneCleared"], true);
    assert_eq!(journal["ready"], false);
    assert_eq!(journal["hint"], format!("Zone {LAST_LOOM_ZONE_ID} cleared"));

    run.state.prestige_rank += 1;
    let end = frame(&mut run);
    let journal = &end["journal"];
    assert_eq!(journal["ready"], true);
    assert_eq!(journal["hint"], "Act I complete");
    assert_eq!(run.state.prestige_rank, vessel::LAUNCH_PR_COST);
    for hidden in ["vessel", "signal", "launch", "reserve"] {
        assert!(!journal.to_string().to_lowercase().contains(hidden));
    }
    run.state.ascension_level -= 1;
    assert_eq!(run.journal()["ready"], false);
    run.state.ascension_level += 1;
    run.loom.persistent.patterns[0].completed = false;
    assert_eq!(run.journal()["ready"], false);
    run.loom.persistent.patterns[0].completed = true;
    prestige(&mut run);
    let reset = run.journal();
    assert_eq!(reset["hint"], "");
    assert_eq!(reset["lastZoneCleared"], true);
    assert_eq!(
        reset["path"].as_array().unwrap().last().unwrap()[1],
        "Act I complete"
    );
}

#[test]
fn final_conquest_has_one_ordinary_notice_without_an_act_two_prompt() {
    let mut run = Session::new();
    let boss = || TickEvent::SubzoneBossDefeated {
        xp_gained: 0,
        result: quest::zones::BossDefeatResult::LoomZoneCycle {
            zone_id: LAST_LOOM_ZONE_ID,
        },
    };
    run.render(vec![boss(), TickEvent::VesselSignalDiscovered]);
    let view: Value = serde_json::from_slice(run.frame.as_bytes()).unwrap();
    let name = get_zone(LAST_LOOM_ZONE_ID).unwrap().name;
    assert_eq!(view["notice"], format!("{name} conquered"));
    assert!(view["panel"].is_null());
    run.render(vec![boss()]);
    let cycle: Value = serde_json::from_slice(run.frame.as_bytes()).unwrap();
    assert_eq!(cycle["notice"], "");
    assert_eq!(frame(&mut run)["notice"], "");
}

fn clear_zone_boss(run: &mut Session) {
    let zone = get_zone(run.state.zone_progression.current_zone_id).unwrap();
    let progress = &mut run.state.zone_progression;
    progress.current_subzone_id = zone.subzones.len() as u32;
    progress.fighting_boss = true;
    progress.on_boss_defeated_with_cap(
        run.state.prestige_rank,
        &mut run.achievements,
        run.deep.persistent.fracture_zone_cap,
        run.state.cached_loom_zone_cap,
        run.state.ascension_level,
    );
}

#[test]
fn regrouping_counts_only_blocked_advances_from_the_prior_zone() {
    let mut run = Session::new();
    fixtures::advance_to_zone(&mut run.state, 2, 1);
    for retreats in 1..=2 {
        resolve_combat_retreat(&mut run.state, true);
        assert_eq!(run.state.zone_progression.current_zone_id, 1);
        if retreats == 2 {
            assert_eq!(run.journal()["hint"], "Regrouping  /  2 boss cycles left");
            clear_zone_boss(&mut run);
        }
        assert_eq!(run.journal()["hint"], "Regrouping  /  1 boss cycle left");
        clear_zone_boss(&mut run);
        assert_eq!(run.state.zone_progression.current_zone_id, 1);
        assert_eq!(run.journal()["hint"], "");
        clear_zone_boss(&mut run);
        assert_eq!(run.state.zone_progression.current_zone_id, 2);
    }
}

#[test]
fn regrouping_does_not_hide_the_next_gate_after_a_same_zone_retreat() {
    let mut run = Session::new();
    fixtures::advance_to_zone(&mut run.state, 2, 2);
    let gate = run.journal()["hint"].clone();
    assert_eq!(gate, "Zone 3  /  Requires P5");
    resolve_combat_retreat(&mut run.state, true);
    resolve_combat_retreat(&mut run.state, true);
    assert_eq!(run.state.zone_progression.current_zone_id, 2);
    assert_eq!(run.state.zone_progression.current_subzone_id, 1);
    assert_eq!(run.state.zone_progression.frontier_cooldown_cycles, 2);
    assert_eq!(run.journal()["hint"], gate);
    // The first area boss clears the retreat memory without an extra cycle.
    run.state.zone_progression.on_boss_defeated_with_cap(
        run.state.prestige_rank,
        &mut run.achievements,
        run.deep.persistent.fracture_zone_cap,
        run.state.cached_loom_zone_cap,
        run.state.ascension_level,
    );
    assert_eq!(run.state.zone_progression.current_subzone_id, 2);
    assert_eq!(run.state.zone_progression.frontier_cooldown_cycles, 0);
}

#[test]
fn regrouping_also_delays_the_storms_end_crossing_to_the_expanse() {
    let mut run = Session::new();
    run.achievements
        .unlock(AchievementId::TheStormbreaker, None);
    fixtures::advance_to_zone(&mut run.state, EXPANSE_ZONE_ID, 1);
    resolve_combat_retreat(&mut run.state, true);
    assert_eq!(run.state.zone_progression.current_zone_id, FINAL_ZONE_ID);
    assert!(run
        .state
        .zone_progression
        .frontier_backoff_blocks(EXPANSE_ZONE_ID));
    while run
        .state
        .zone_progression
        .frontier_backoff_blocks(EXPANSE_ZONE_ID)
    {
        let hint = run.journal()["hint"].clone();
        assert!(hint.as_str().unwrap().starts_with("Regrouping"), "{hint}");
        clear_zone_boss(&mut run);
        assert_eq!(run.state.zone_progression.current_zone_id, FINAL_ZONE_ID);
    }
    assert_eq!(run.journal()["hint"], "");
    clear_zone_boss(&mut run);
    assert_eq!(run.state.zone_progression.current_zone_id, EXPANSE_ZONE_ID);
    assert_eq!(
        run.journal()["hint"],
        "Explore the Expanse to discover the Deep"
    );
}

#[test]
fn visible_caps_follow_the_terminal_through_each_loom_milestone() {
    let mut run = Session::new();
    run.state.cached_fracture_zone_cap = FractureRegion::from_layer(3).unwrap().end_zone_id();
    fixtures::advance_to_zone(&mut run.state, FIRST_FRACTURE_ZONE_ID, 1);
    let frontier = &run.journal()["journey"];
    assert_eq!(frontier["visible"], run.state.cached_fracture_zone_cap);
    assert_eq!(frontier["era"], "Fracture");
    assert_eq!(frontier["completed"], EXPANSE_ZONE_ID);

    for milestone in (1..=vessel::LAUNCH_REQUIRED_PATTERNS).filter_map(PatternMilestone::from_count)
    {
        gateway(&mut run, milestone.pattern_count());
        let end = milestone.end_zone_id();
        fixtures::advance_to_zone(&mut run.state, end, 1);
        let route = &run.journal()["journey"];
        assert_eq!(route["visible"], end);
        assert_eq!(route["era"], "Loom");
        assert_eq!(route["completed"], end - 1);
        assert_eq!(route["gate"], Value::Null);
    }
}

// Quest only computes the transient power rating when combat ticks. Use
// its own seeded first tick so the review frames include the actual value.
fn prime(run: &mut Session) {
    run.state.recalculate_prestige_bonuses();
    run.state.recalculate_derived_stats(&run.enhancement.levels);
    game_tick_with_context(
        &mut TickContext {
            state: &mut run.state,
            tick_counter: &mut run.tick,
            haven: &mut run.haven,
            enhancement: &mut run.enhancement,
            deep: &mut run.deep,
            achievements: &mut run.achievements,
            loom: &mut run.loom,
            debug_mode: false,
        },
        &mut StdRng::seed_from_u64(135),
    );
    assert!(run.state.cached_power_rating > 0.);
}

#[test]
fn journey_preserves_combined_loom_gates_and_core_status_after_prestige() {
    let mut run = Session::new();
    let mut shots = serde_json::Map::new();
    prime(&mut run);
    shots.insert("SheetPathFresh".into(), frame(&mut run));
    let now = UtcTime::now();
    let mut rng = StdRng::seed_from_u64(135);
    run.state = fixtures::endgame("Rowan", now.as_secs(), &mut rng);
    run.deep.persistent.discovered = true;
    prime(&mut run);
    let locked = frame(&mut run);
    assert_eq!(locked["journal"]["deep"]["prPerDay"], 0);
    assert_eq!(locked["journal"]["deep"]["missionProgress"], Value::Null);
    assert!(locked["journal"]["deep"]["cores"]
        .as_array()
        .unwrap()
        .iter()
        .all(|row| row["unlocked"] == false));
    shots.insert("SheetDeepLocked".into(), locked);

    run.deep = fixtures::deep_state_active(now);
    run.deep.persistent.guild_rank = GuildRank(3);
    fixtures::unlock_power_cores(&mut run.achievements, 2, now.as_secs());
    let team = &mut run.deep.session;
    let m = &mut team.active_missions[0];
    m.mission_type = MissionType::Recon;
    m.layer = 1;
    for (i, &role) in MercArchetype::ALL.iter().enumerate() {
        let id = run.deep.persistent.next_merc_id();
        let mut merc = deep::generate_mercenary(id, role, MercQuality::Common, &mut rng);
        merc.status = match i {
            0 => MercStatus::Available,
            1 => MercStatus::Injured {
                recover_at: now + quest::core::clock::SignedDuration::from_hours(1),
            },
            _ => {
                m.squad.push(id);
                MercStatus::OnMission(m.id)
            }
        };
        team.roster.insert(id, merc);
    }
    let roles: Vec<_> = m.squad.iter().map(|id| team.roster[id].archetype).collect();
    m.events = deep::generate_mission_events(m.mission_type, m.layer, &roles, &mut rng);
    deep::tick_mission_events(m, &roles, now, &mut rng);
    assert!(m.has_pending_event());
    assert_eq!(run.deep_label(), "[D] Decision");
    let active = frame(&mut run);
    assert_eq!(active["journal"]["deep"]["events"], 1);
    assert_eq!(active["journal"]["deep"]["cores"][1]["ready"], true);
    shots.insert("SheetDeepCrew".into(), active);

    // The shortcut opens Layers first. A pending event is first on the Active tab.
    run.input("Text:d");
    assert_eq!(frame(&mut run)["panel"]["deep"]["mode"], "Layers");
    run.input("Right");
    run.input("Enter");
    assert_eq!(frame(&mut run)["panel"]["deep"]["modal"]["kind"], "Event");
    run.input("Escape");
    run.input("Escape");

    // A completed mission is always collected before a pending decision.
    let mut report = fixtures::deep_state_active(now)
        .session
        .active_missions
        .pop()
        .unwrap();
    report.id = 2;
    let end = report.ends_at;
    let d = &mut run.deep;
    deep::missions::resolve_mission(
        &mut report,
        &mut d.session,
        &mut d.persistent,
        end,
        &mut rng,
    );
    d.session.pending_results.push(report);
    assert_eq!(run.deep_label(), "[D] Results");
    run.input("Text:d");
    assert_eq!(frame(&mut run)["panel"]["deep"]["modal"]["kind"], "Report");
    run.input("Enter");
    run.input("Escape");
    assert_eq!(run.deep_label(), "[D] Decision");

    run.deep = DeepState::default();
    let chapter = PatternMilestone::WovenFrontier;
    gateway(&mut run, chapter.pattern_count());
    run.haven.discovered = true;
    run.state.ascension_level = chapter.ascension_level_unlocked().unwrap() - 1;
    run.state.prestige_rank = get_zone(FIRST_LOOM_ZONE_ID).unwrap().prestige_requirement - 1;
    fixtures::advance_to_zone(&mut run.state, LAST_FRACTURE_ZONE_ID, 1);
    prestige(&mut run);
    prime(&mut run);
    let reset = frame(&mut run);
    let route = &reset["journal"]["journey"];
    assert_eq!(reset["zoneId"], 1);
    assert_eq!(route["visible"], chapter.end_zone_id());
    assert_eq!(route["accessible"], chapter.start_zone_id() - 1);
    assert_eq!(route["completed"], 0);
    assert_eq!(route["gate"], "Z35 locked — need P5000, Asc VII");
    shots.insert("SheetPathReset".into(), reset);

    fixtures::unlock_power_cores(&mut run.achievements, ALL_POWER_CORES.len(), now.as_secs());
    run.deep.persistent.guild_rank = GuildRank::MAX;
    run.state = fixtures::endgame("Rowan", now.as_secs(), &mut rng);
    run.state.prestige_rank = get_zone(chapter.start_zone_id())
        .unwrap()
        .prestige_requirement;
    run.state.ascension_level = chapter.ascension_level_unlocked().unwrap() - 1;
    gateway(&mut run, chapter.pattern_count());
    fixtures::advance_to_zone(&mut run.state, chapter.start_zone_id() - 1, 2);
    prime(&mut run);
    for (i, core) in ALL_POWER_CORES.iter().enumerate() {
        let period = power_cores::fill_duration_secs(core.pr_per_day);
        run.deep.persistent.power_core_last_granted.insert(
            core.achievement_id,
            now.as_secs() - period * (i as i64 + 1) / ALL_POWER_CORES.len() as i64,
        );
    }
    let late = frame(&mut run);
    assert_eq!(
        late["journal"]["journey"]["gate"],
        "Z35 locked — need Asc VII"
    );
    let total: u64 = ALL_POWER_CORES.iter().map(|c| c.pr_per_day).sum();
    assert_eq!(late["journal"]["deep"]["prPerDay"], total);
    shots.insert("SheetPathLate".into(), late.clone());
    shots.insert("SheetDeepFull".into(), late);

    let mut first = Session::new();
    first.state = fixtures::midgame("Rowan", now.as_secs(), &mut rng);
    first.state.prestige_rank = SOULFORGE_MIN_PRESTIGE_RANK - 1;
    prime(&mut first);
    let near = frame(&mut first);
    assert!(near["journal"]["prestigeBonus"]
        .as_str()
        .unwrap()
        .ends_with(&format!(
            "+{:.1}% crit",
            first.state.cached_prestige_bonuses.crit_chance
        )));
    let entries = near["journal"]["nextUnlocks"].as_array().unwrap();
    assert!(entries.contains(&json!("Stormglass")) && entries.contains(&json!("Soulforge")));
    shots.insert("SheetThresholds".into(), near);

    let future = PatternMilestone::GrandDesign;
    gateway(&mut run, future.pattern_count());
    let boundary = future.start_zone_id();
    run.state.prestige_rank = get_zone(boundary).unwrap().prestige_requirement - 1;
    run.state.ascension_level = future.ascension_level_unlocked().unwrap() - 1;
    fixtures::advance_to_zone(&mut run.state, boundary - 1, 1);
    run.deep.persistent.power_core_last_granted.clear();
    prime(&mut run);
    let advanced = frame(&mut run);
    assert!(advanced["journal"]["prestigeBonus"]
        .as_str()
        .unwrap()
        .ends_with(&format!(
            "+{:.1}% crit",
            run.state.cached_prestige_bonuses.crit_chance
        )));
    let names: Vec<_> = (boundary..=future.end_zone_id())
        .map(|zone| get_zone(zone).unwrap().name)
        .collect();
    assert_eq!(advanced["journal"]["nextUnlocks"], json!(names));
    shots.insert("SheetThresholdsLate".into(), advanced);
    if std::env::var("QUEST_CAPTURE_FIXTURES").as_deref() == Ok("1") {
        let dir = std::path::Path::new("../Saved/ArtReview");
        std::fs::create_dir_all(dir).unwrap();
        std::fs::write(dir.join("Journey.json"), Value::Object(shots).to_string()).unwrap();
    }
}

fn core_due_at_prestige(vault: bool) -> Session {
    let mut run = Session::new();
    let now = UtcTime::now().as_secs();
    run.state = fixtures::endgame("Rowan", now, &mut StdRng::seed_from_u64(732));
    run.deep.persistent.discovered = true;
    run.enhancement.discovered = true;
    run.haven = fixtures::haven_built();
    if vault {
        run.haven.rooms.insert(quest::HavenRoomId::Vault, 2);
    } else {
        run.haven.rooms.remove(&quest::HavenRoomId::Vault);
    }
    let rank = run.state.prestige_rank;
    let required = u32::try_from(get_next_prestige_tier(rank).required_level).unwrap();
    run.state.character_level = required;
    let core = &ALL_POWER_CORES[0];
    run.deep.persistent.deepest_layer_reached = core.required_layer;
    fixtures::unlock_power_cores(&mut run.achievements, 1, now);
    let period = power_cores::fill_duration_secs(core.pr_per_day);
    let due = now - period;
    run.deep
        .persistent
        .power_core_last_granted
        .insert(core.achievement_id, due);
    run
}

#[test]
fn stale_prestige_cannot_record_a_generation_without_gaining_a_rank() {
    for vault in [false, true] {
        let mut run = core_due_at_prestige(vault);
        let mut rng = StdRng::seed_from_u64(732);
        let id = run.deep.persistent.next_merc_id();
        let merc =
            deep::generate_mercenary(id, MercArchetype::ALL[0], MercQuality::Common, &mut rng);
        run.deep.session.roster.insert(id, merc);
        let before = run.state.prestige_rank;
        run.input("Text:p");
        if vault {
            run.input("Text:y");
            run.input("Enter");
        }
        run.step();
        assert_eq!(run.state.prestige_rank, before + 1);
        let roster = serde_json::to_value(&run.deep.session.roster).unwrap();
        let panel = run.panel();
        if vault {
            assert_eq!(panel["haven"]["phase"], "VaultConfirm");
            assert_eq!(panel["haven"]["enabled"], false);
        } else {
            assert_eq!(panel["decision"]["available"], false);
            assert!(panel["decision"]["tip"]
                .as_str()
                .unwrap()
                .contains("level requirement"));
        }
        assert_eq!(run.deep.persistent.generation_counter, 0);
        run.input(if vault { "Enter" } else { "Text:y" });
        assert_eq!(run.state.prestige_rank, before + 1);
        assert_eq!(run.deep.persistent.generation_counter, 0);
        assert!(run.deep.persistent.generation_records.is_empty());
        assert_eq!(
            serde_json::to_value(&run.deep.session.roster).unwrap(),
            roster
        );
    }
}

#[test]
fn passive_prestige_rechecks_both_prompts_and_the_underfilled_vault_confirmation() {
    let mut shots = serde_json::Map::new();
    for (phase, keys) in [
        ("Prestige", &["Text:p"][..]),
        ("Vault", &["Text:p", "Text:y"][..]),
        ("VaultConfirm", &["Text:p", "Text:y", "Enter"][..]),
    ] {
        let mut run = core_due_at_prestige(phase != "Prestige");
        let rank = run.state.prestige_rank;
        let required = u32::try_from(get_next_prestige_tier(rank).required_level).unwrap();
        let core = &ALL_POWER_CORES[0];
        let period = power_cores::fill_duration_secs(core.pr_per_day);
        let due = run.deep.persistent.power_core_last_granted[&core.achievement_id];
        let (page, available) = if phase == "Prestige" {
            ("decision", "available")
        } else {
            ("haven", "enabled")
        };
        for key in keys {
            run.input(key);
        }
        assert_eq!(frame(&mut run)["panel"][page][available], true, "{phase}");
        // One real game tick pays the completed core cycle while the original
        // overlay stays open. Rendering it again cannot pay or spend more.
        run.step();
        assert_eq!(run.state.prestige_rank, rank + 1);
        assert_eq!(
            run.deep.persistent.power_core_last_granted[&core.achievement_id],
            due + period
        );
        assert_eq!(run.state.character_level, required);
        let next = get_next_prestige_tier(run.state.prestige_rank);
        let shown = frame(&mut run);
        let dialog = &shown["panel"][page];
        assert_eq!(dialog[available], false, "{phase}");
        let warning = if phase == "Prestige" {
            assert_eq!(dialog["mode"], "PrestigeConfirm");
            assert_eq!(dialog["badge"], format!("Now P{}", rank + 1));
            &dialog["body"]
        } else {
            assert_eq!(dialog["phase"], phase);
            &dialog["warning"]
        };
        assert!(warning
            .as_str()
            .unwrap()
            .contains(&format!("level {}", next.required_level)));
        assert!(dialog["hints"][0]["key"].as_str().unwrap().contains("Esc"));
        assert_eq!(run.state.prestige_rank, rank + 1);
        shots.insert(format!("Changed{phase}"), shown);
        if phase == "VaultConfirm" {
            run.input("Escape");
            assert_eq!(frame(&mut run)["panel"]["haven"]["phase"], "Vault");
        }
        run.input("Escape");
        assert_eq!(run.state.character_level, required);
        assert_eq!(run.deep.persistent.generation_counter, 0);
        assert_eq!(run.state.prestige_rank, rank + 1);
        // At the next real threshold the normal confirm actions are back.
        run.state.character_level = u32::try_from(next.required_level).unwrap();
        for key in keys {
            run.input(key);
        }
        assert_eq!(frame(&mut run)["panel"][page][available], true);
    }
    if std::env::var("QUEST_CAPTURE_FIXTURES").as_deref() == Ok("1") {
        let dir = std::path::Path::new("../Saved/ArtReview");
        std::fs::create_dir_all(dir).unwrap();
        std::fs::write(
            dir.join("RankAlerts.json"),
            Value::Object(shots).to_string(),
        )
        .unwrap();
    }
}

#[test]
fn rank_mask_cannot_hide_the_first_fracture_breakthrough() {
    use quest::zones::BossDefeatResult;

    fn clear_zone(run: &mut Session) -> BossDefeatResult {
        let area = get_zone(run.state.zone_progression.current_zone_id).unwrap();
        let z = &mut run.state.zone_progression;
        let mut result = None;
        for subzone in &area.subzones {
            assert_eq!(z.current_subzone_id, subzone.id);
            for _ in 0..KILLS_FOR_BOSS {
                z.record_kill();
            }
            assert!(z.fighting_boss);
            result = Some(z.on_boss_defeated_with_cap(
                run.state.prestige_rank,
                &mut run.achievements,
                run.deep.persistent.fracture_zone_cap,
                run.state.cached_loom_zone_cap,
                run.state.ascension_level,
            ));
        }
        result.unwrap()
    }

    let mut run = Session::new();
    run.achievements
        .unlock(AchievementId::TheStormbreaker, None);
    run.state.prestige_rank = get_zone(FIRST_FRACTURE_ZONE_ID)
        .unwrap()
        .prestige_requirement
        - 1;
    prestige(&mut run);
    assert!(run
        .state
        .zone_progression
        .is_zone_unlocked(FIRST_FRACTURE_ZONE_ID));
    for _ in 1..EXPANSE_ZONE_ID {
        clear_zone(&mut run);
    }
    assert_eq!(run.state.zone_progression.current_zone_id, EXPANSE_ZONE_ID);
    assert!(run.journal()["hint"]
        .as_str()
        .unwrap()
        .contains("discover the Deep"));
    assert!(matches!(
        clear_zone(&mut run),
        BossDefeatResult::ExpanseCycle
    ));

    deep::complete_discovery(&mut run.deep, &mut StdRng::seed_from_u64(408));
    let region = FractureRegion::RedFault;
    assert_eq!(
        run.journal()["hint"],
        format!(
            "Zone {}  /  Deep layer {} breakthrough",
            region.start_zone_id(),
            region.unlock_layer()
        )
    );
    assert!(matches!(
        clear_zone(&mut run),
        BossDefeatResult::ExpanseCycle
    ));

    run.deep.persistent.fracture_zone_cap = region.end_zone_id();
    assert_eq!(run.journal()["hint"], "");
    assert!(matches!(
        clear_zone(&mut run),
        BossDefeatResult::ZoneComplete { .. }
    ));
    assert_eq!(
        run.state.zone_progression.current_zone_id,
        FIRST_FRACTURE_ZONE_ID
    );
}

#[test]
fn meadow_objective_leads_with_the_road_even_when_the_account_gate_is_distant() {
    let run = Session::new();
    let page = run.journal();
    assert_eq!(page["objective"]["goal"], "Reach the Dark Forest");
    assert_eq!(page["objective"]["status"], "Automatic");
    let route = page["objective"]["why"].as_str().unwrap();
    assert!(route.contains("Overgrown Thicket") && route.contains("Mushroom Caves"));
    assert!(!page["objective"].to_string().contains("P5"));
}

#[test]
fn a_place_quest_does_not_know_has_no_objective() {
    let mut run = Session::new();
    run.state.zone_progression.current_subzone_id = 0;
    assert!(run.journal()["objective"].is_null());
}

fn objective(run: &Session) -> Value {
    run.journal()["objective"].clone()
}

#[test]
fn objective_survives_fights_detours_retreat_and_prestige() {
    let mut run = Session::new();
    let goal = objective(&run)["goal"].clone();
    for remaining in (1..=KILLS_FOR_BOSS).rev() {
        let entry = objective(&run);
        assert_eq!(entry["automatic"], true);
        assert_eq!(
            entry["step"],
            if remaining > 2 {
                "Exploring Sunny Fields"
            } else {
                "The Field Guardian draws near"
            }
        );
        run.state.zone_progression.record_kill();
    }
    assert_eq!(objective(&run)["goal"], goal);
    assert_eq!(objective(&run)["step"], "Facing the Field Guardian");
    fixtures::active_fishing_session(&mut run.state);
    assert_eq!(objective(&run)["goal"], goal);
    assert_eq!(objective(&run)["status"], "Automatic");
    assert_eq!(
        objective(&run)["step"],
        format!(
            "Fishing at {}",
            run.state.active_fishing.as_ref().unwrap().spot_name
        )
    );
    assert!(objective(&run)["why"]
        .as_str()
        .unwrap()
        .contains("automatically"));
    assert_eq!(objective(&run)["playerStep"], false);
    run.state.active_fishing = None;
    run.state.active_dungeon = Some(fixtures::dungeon_in_progress(1));
    assert_eq!(objective(&run)["goal"], goal);
    assert_eq!(objective(&run)["status"], "Automatic");
    assert_eq!(
        objective(&run)["step"],
        format!(
            "Exploring the {}",
            frame(&mut run)["dungeon"]["name"].as_str().unwrap()
        )
    );
    assert_eq!(objective(&run)["playerStep"], false);
    run.state.active_dungeon = None;
    assert_eq!(objective(&run)["status"], "Automatic");
    clear_zone_boss(&mut run);
    let pass = objective(&run)["goal"].clone();
    assert_ne!(pass, goal);
    resolve_combat_retreat(&mut run.state, true);
    assert_eq!(objective(&run)["goal"], pass);
    assert!(objective(&run)["step"]
        .as_str()
        .unwrap()
        .contains("Regaining strength in the Meadow"));
    clear_zone_boss(&mut run);
    clear_zone_boss(&mut run);
    let rank = get_zone(run.state.zone_progression.current_zone_id + 1)
        .unwrap()
        .prestige_requirement;
    run.state.prestige_rank = rank - 1;
    run.state.character_level =
        u32::try_from(get_next_prestige_tier(rank - 1).required_level - 1).unwrap();
    assert_eq!(objective(&run)["status"], "Automatic");
    assert_eq!(objective(&run)["step"], "Growing stronger for Prestige");
    run.state.character_level += 1;
    assert_eq!(objective(&run)["status"], "Next step");
    assert_eq!(objective(&run)["step"], "One last Prestige opens the way");
    prestige(&mut run);
    assert_eq!(objective(&run)["goal"], goal);
    assert_eq!(objective(&run)["status"], "Automatic");
}

#[test]
fn objective_checks_each_ordinary_crossing_against_the_boss_result() {
    for zone in quest::zones::get_all_zones()
        .iter()
        .take(FINAL_ZONE_ID as usize)
        .skip(1)
    {
        let required = zone.prestige_requirement;
        for rank in required.saturating_sub(1)..=required + 1 {
            let mut run = Session::new();
            fixtures::advance_to_zone(&mut run.state, zone.id - 1, 1);
            run.state.prestige_rank = rank;
            let entry = objective(&run);
            assert!(entry["goal"].as_str().unwrap().contains(zone.name));
            let gated = entry["step"].as_str().unwrap().contains("Prestige");
            clear_zone_boss(&mut run);
            assert_eq!(gated, run.state.zone_progression.current_zone_id != zone.id);
        }
    }
}

#[test]
fn storm_objective_follows_actual_parents_costs_and_account_achievements() {
    use quest::fishing::generation::{LEVIATHAN_MIN_RANK, LEVIATHAN_REQUIRED_ENCOUNTERS};
    use quest::haven::{self, HavenRoomId::*};
    let mut run = Session::new();
    fixtures::advance_to_zone(&mut run.state, FINAL_ZONE_ID, 1);
    run.state.prestige_rank = HAVEN_MIN_PRESTIGE_RANK;
    assert!(objective(&run)["step"]
        .as_str()
        .unwrap()
        .contains("shelter"));
    run.haven.discovered = true;
    let step = |run: &Session| objective(run)["step"].as_str().unwrap().to_owned();
    for room in [
        Hearthstone,
        Bedroom,
        Garden,
        FishingDock,
        FishingDock,
        FishingDock,
        FishingDock,
    ] {
        let cost = haven::tier_cost(room, run.haven.next_tier(room).unwrap());
        run.state.prestige_rank = cost - 1;
        assert!(objective(&run)["why"]
            .as_str()
            .unwrap()
            .contains(room.name()));
        run.state.prestige_rank += 1;
        assert!(step(&run).contains(room.name()));
        haven::try_build_room(room, &mut run.haven, &mut run.state.prestige_rank).unwrap();
    }
    fixtures::active_fishing_session(&mut run.state);
    run.state.fishing.rank = LEVIATHAN_MIN_RANK - 1;
    assert!(step(&run).contains("Fishing to rank"));
    run.state.fishing.rank += 1;
    run.state.fishing.leviathan_encounters = LEVIATHAN_REQUIRED_ENCOUNTERS - 1;
    assert!(step(&run).contains("draw it out"));
    run.state.fishing.leviathan_encounters += 1;
    assert!(step(&run).contains("land it"));
    assert_eq!(objective(&run)["status"], "Automatic");
    run.state.active_fishing = None;
    run.state.fishing = Default::default();
    run.achievements.unlock(AchievementId::StormLeviathan, None);
    for room in [
        Armory,
        TrainingYard,
        Watchtower,
        TrophyHall,
        AlchemyLab,
        WarRoom,
        Library,
        Workshop,
        Vault,
        StormForge,
    ] {
        run.state.prestige_rank = haven::tier_cost(room, 1);
        assert!(step(&run).contains(room.name()), "{room:?} {}", step(&run));
        haven::try_build_room(room, &mut run.haven, &mut run.state.prestige_rank).unwrap();
    }
    run.state.prestige_rank = STORMBREAKER_PRESTIGE_REQUIREMENT - 1;
    assert!(step(&run).contains("Prestige"));
    run.state.prestige_rank += 1;
    assert!(step(&run).contains("Storm Forge"));
    run.achievements
        .unlock(AchievementId::TheStormbreaker, None);
    run.state.prestige_rank = 0;
    assert_eq!(objective(&run)["goal"], "Break the storm");
    clear_zone_boss(&mut run);
    assert_eq!(run.state.zone_progression.current_zone_id, EXPANSE_ZONE_ID);
    assert!(step(&run).contains("Prestige"));
    run.state.prestige_rank = deep::DEEP_MIN_PRESTIGE_RANK;
    assert!(objective(&run)["why"]
        .as_str()
        .unwrap()
        .contains("Expanse cycle"));
}

#[test]
fn forge_first_keeps_the_hunt_through_recovery_and_skips_a_second_build() {
    use quest::fishing::generation::LEVIATHAN_MIN_RANK;
    use quest::haven::{self, HavenRoomId::*};
    let mut run = Session::new();
    fixtures::advance_to_zone(&mut run.state, FINAL_ZONE_ID, 1);
    run.haven.discovered = true;
    run.state.prestige_rank = 1000;
    for room in [
        Hearthstone,
        Bedroom,
        Garden,
        FishingDock,
        Armory,
        TrainingYard,
        Watchtower,
        TrophyHall,
        AlchemyLab,
        WarRoom,
        Library,
        Workshop,
        Vault,
        StormForge,
    ] {
        haven::try_build_room(room, &mut run.haven, &mut run.state.prestige_rank).unwrap();
    }
    assert_eq!(objective(&run)["goal"], "Prepare for Stormbreaker");
    for _ in 1..FishingDock.max_tier() {
        haven::try_build_room(FishingDock, &mut run.haven, &mut run.state.prestige_rank).unwrap();
    }
    run.state.fishing.rank = LEVIATHAN_MIN_RANK;
    let hunt = objective(&run)["goal"].clone();
    assert_eq!(hunt, "Land the Storm Leviathan");
    resolve_combat_retreat(&mut run.state, true);
    assert_eq!(objective(&run)["goal"], hunt);
    clear_zone_boss(&mut run);
    assert_eq!(objective(&run)["goal"], hunt);
    clear_zone_boss(&mut run);
    assert_eq!(objective(&run)["goal"], hunt);
    run.achievements.unlock(AchievementId::StormLeviathan, None);
    assert!(objective(&run)["step"]
        .as_str()
        .unwrap()
        .starts_with("Use the Storm Forge"));
}

#[test]
fn objective_waits_for_the_actual_order_and_a_viable_squad() {
    for layer in [3, deep::GATEWAY_LAYER] {
        let mut run = crate::deep_view::world_tests::company(layer);
        let zone = FractureRegion::from_layer(layer).unwrap().start_zone_id();
        fixtures::advance_to_zone(&mut run.state, zone - 1, 1);
        let (kind, _) = crate::deep_view::progression(&run.deep.persistent);
        let goal = objective(&run)["goal"].clone();
        let orders = &mut run.deep.session.available_missions;
        let index = orders
            .iter()
            .position(|m| m.mission_type == kind && m.layer == layer)
            .unwrap();
        let mut order = orders.remove(index);
        order.recommended_archetype = None;
        let missing = objective(&run);
        assert_eq!(missing["status"], "Automatic", "{missing}");
        assert!(missing["step"].as_str().unwrap().contains("order"));
        run.deep.session.available_missions.push(order);

        // Only five can leave. A sixth mercenary must not tip the forecast.
        let minimum = (3 * deep::mission_power_threshold(layer, kind)).div_ceil(4);
        let roster = &mut run.deep.session.roster;
        let lead = *roster.keys().next().unwrap();
        for hand in roster.values_mut() {
            hand.level = 1;
            hand.power = 1;
        }
        for power in minimum - 1..=minimum + 1 {
            run.deep.session.roster.get_mut(&lead).unwrap().power = power - 4;
            let entry = objective(&run);
            assert_eq!(entry["goal"], goal);
            assert_eq!(entry["status"], "Next step");
            assert_eq!(
                entry["step"].as_str().unwrap().starts_with("Send"),
                power >= minimum,
                "{entry}"
            );
        }
        // A recommended class can turn the same below-threshold squad into a viable one.
        let class = run.deep.session.roster[&lead].archetype;
        run.deep.session.roster.get_mut(&lead).unwrap().power = minimum - 5;
        run.deep
            .session
            .available_missions
            .last_mut()
            .unwrap()
            .recommended_archetype = Some(class);
        assert!(objective(&run)["step"]
            .as_str()
            .unwrap()
            .starts_with("Send"));
        run.deep.session.roster.get_mut(&lead).unwrap().status = MercStatus::Injured {
            recover_at: UtcTime::now() + quest::core::clock::SignedDuration::from_hours(2),
        };
        let waiting = objective(&run);
        assert_eq!(waiting["goal"], goal);
        assert_eq!(waiting["status"], "Automatic", "{waiting}");
        assert!(waiting["step"].as_str().unwrap().contains("squad"));
        run.deep.session.roster.get_mut(&lead).unwrap().status = MercStatus::Lost;
        assert!(!objective(&run)["step"]
            .as_str()
            .unwrap()
            .starts_with("Send"));
    }
}

#[test]
fn gateway_order_changes_from_funding_to_dispatch_to_remaining_time() {
    use crate::deep_view::world_tests::{company, launch, press};
    let mut run = company(deep::GATEWAY_LAYER);
    let region = FractureRegion::from_layer(deep::GATEWAY_LAYER).unwrap();
    fixtures::advance_to_zone(&mut run.state, region.start_zone_id() - 1, 1);
    let order = run
        .deep
        .session
        .available_missions
        .iter()
        .find(|m| m.mission_type == MissionType::GatewayExpedition)
        .unwrap();
    let cost = order.marks_cost;
    run.deep.session.warband_marks = cost - 1;
    let entry = objective(&run);
    assert_eq!(entry["status"], "Next step");
    assert!(entry["step"].as_str().unwrap().contains("Gateway"));
    run.deep.session.warband_marks = cost;
    assert!(objective(&run)["step"].as_str().unwrap().contains("squad"));
    let board = press(&mut run, "Text:d");
    launch(&mut run, &board["world"]["goal"]["row"], 5);
    let sailing = objective(&run);
    assert_eq!(sailing["goal"], entry["goal"]);
    assert_eq!(sailing["status"], "Automatic");
    assert_eq!(sailing["automatic"], true);
    assert_eq!(sailing["playerStep"], false);
    assert_eq!(entry["playerStep"], true);
    assert_eq!(entry["automatic"], false);
    assert!(sailing["step"].as_str().unwrap().contains("left"));
}

#[test]
fn each_fracture_pairs_the_account_seal_with_this_heros_rank() {
    for region in (1..=deep::GATEWAY_LAYER).filter_map(FractureRegion::from_layer) {
        let layer = region.unlock_layer();
        let zone = region.start_zone_id();
        let required = get_zone(zone).unwrap().prestige_requirement;
        let mut run = crate::deep_view::world_tests::company(layer);
        run.deep.persistent.fracture_zone_cap = zone - 1;
        fixtures::advance_to_zone(&mut run.state, zone - 1, 1);
        run.state.prestige_rank = required - 1;
        let before = objective(&run);
        assert!(before.to_string().contains(&format!("P{required}")));
        assert!(
            before["step"].as_str().unwrap().contains("squad"),
            "{before}"
        );
        if layer == deep::GATEWAY_LAYER {
            assert!(before["step"].as_str().unwrap().contains("Gateway"));
            run.deep.persistent.gateway_opened = true;
            assert!(objective(&run)["step"]
                .as_str()
                .unwrap()
                .contains("breakthrough"));
        }
        let region_goal = objective(&run)["goal"].clone();
        if layer == deep::GATEWAY_LAYER {
            assert_eq!(before["goal"], "Open the Loom");
            assert_ne!(region_goal, before["goal"]);
        }
        deep::mark_layer_cleared(&mut run.deep.persistent, layer);
        run.deep.persistent.fracture_zone_cap = region.end_zone_id();
        for rank in required - 1..=required + 1 {
            fixtures::advance_to_zone(&mut run.state, zone - 1, 1);
            run.state.prestige_rank = rank;
            let now = objective(&run);
            assert_eq!(now["goal"], region_goal);
            assert_eq!(
                now["step"].as_str().unwrap().contains("Prestige"),
                rank < required
            );
            clear_zone_boss(&mut run);
            assert_eq!(
                run.state.zone_progression.current_zone_id == zone,
                rank >= required
            );
        }
    }
}

#[test]
fn woven_objective_checks_simultaneous_rates_first_ascension_and_remaining_balance() {
    for mark in (1..=vessel::LAUNCH_REQUIRED_PATTERNS).filter_map(PatternMilestone::from_count) {
        let id = mark.start_zone_id();
        let rank = get_zone(id).unwrap().prestige_requirement;
        let level = quest::zones::access::required_ascension(id);
        let count = mark.pattern_count();
        let mut run = Session::new();
        gateway(&mut run, count - 1);
        fixtures::advance_to_zone(&mut run.state, id - 1, 1);
        run.state.prestige_rank = rank;
        let waiting = objective(&run);
        assert_eq!(waiting["status"], "Next step", "{waiting}");
        assert!(waiting["step"]
            .as_str()
            .unwrap()
            .starts_with("The Loom needs more "));
        assert!(waiting["why"].as_str().unwrap().contains("/h"));
        assert_eq!(waiting["playerStep"], true);
        // Calibrate with Quest's tracker instead of copying its ticks-per-hour constant.
        let mut unit = quest::loom::types::RateTracker::new();
        unit.push(1., 1.);
        let requirements = &run.loom.persistent.patterns[count - 1].requirements;
        for (i, r) in requirements.iter().enumerate() {
            assert_eq!(objective(&run)["status"], "Next step", "{i}");
            run.loom
                .rate_trackers
                .entry(r.resource)
                .or_default()
                .push((r.required_rate / unit.rate_per_hour()).next_up(), 1.);
        }
        let weaving = objective(&run);
        assert_eq!(weaving["status"], "Automatic");
        assert_eq!(weaving["goal"], waiting["goal"]);
        assert_eq!(
            weaving["step"],
            format!("Weaving {}", run.loom.persistent.patterns[count - 1].name)
        );
        assert!(weaving["why"].as_str().unwrap().contains("left"));
        let rates = run
            .loom
            .rate_trackers
            .iter()
            .map(|(r, t)| (*r, t.rate_per_hour()))
            .collect();
        let duration = requirements
            .iter()
            .map(|r| r.sustain_duration_secs)
            .fold(0., f64::max);
        assert!(quest::loom::tick_pattern_sustain(
            &mut run.loom.persistent,
            &rates,
            duration
        ));
        run.state.cached_loom_zone_cap = quest::loom::loom_zone_cap_for_patterns(count);
        for next in 1..=level {
            let cost = ascension::types::ascension_cost(next);
            run.state.prestige_rank = rank + cost - 1;
            let before = objective(&run);
            assert_eq!(before["goal"], waiting["goal"]);
            assert_eq!(
                before["step"],
                format!("Ascension {} awaits", to_roman(next))
            );
            assert!(before["why"].as_str().unwrap().contains("1 short"));
            run.input("Text:u");
            assert!(run.panel()["decision"]["tip"]
                .as_str()
                .unwrap()
                .contains("1 short"));
            run.input("Text:n");
            run.state.prestige_rank += 1;
            run.input("Text:u");
            assert_eq!(
                run.panel()["decision"]["tip"],
                "Ascension survives prestige."
            );
            run.input("Text:n");
            run.state.prestige_rank -= 1;
            assert!(matches!(
                ascension::ascend(
                    &mut run.state,
                    run.deep.persistent.deepest_layer_reached,
                    count
                ),
                ascension::AscendResult::Success { .. }
            ));
            assert_eq!(run.state.prestige_rank, rank - 1);
        }
        for pr in rank - 1..=rank + 1 {
            fixtures::advance_to_zone(&mut run.state, id - 1, 1);
            run.state.prestige_rank = pr;
            let entry = objective(&run);
            // The last pattern leaves the Loom paying ranks by itself.
            let earns = if count == vessel::LAUNCH_REQUIRED_PATTERNS {
                "The Loom is weaving prestige ranks"
            } else {
                "Prestige"
            };
            assert_eq!(
                entry["step"].as_str().unwrap().contains(earns),
                pr < rank,
                "{entry}"
            );
            clear_zone_boss(&mut run);
            assert_eq!(run.state.zone_progression.current_zone_id == id, pr >= rank);
        }
    }
}

/// The cores alone would take years to reach the launch. The Loom pays many
/// times as much, so the goal must name the Loom.
#[test]
fn a_rank_goal_says_what_earns_the_ranks_and_how_fast() {
    use quest::loom::Resource::WovenReality;
    let mut run = Session::new();
    gateway(&mut run, vessel::LAUNCH_REQUIRED_PATTERNS - 1);
    run.state.ascension_level = vessel::LAUNCH_REQUIRED_ASCENSION;
    for core in ALL_POWER_CORES {
        run.achievements.unlock(core.achievement_id, None);
    }
    let daily: u64 = ALL_POWER_CORES.iter().map(|core| core.pr_per_day).sum();
    let zone = FractureRegion::WailingReach.start_zone_id();
    fixtures::advance_to_zone(&mut run.state, zone - 1, 1);
    let need = get_zone(zone).unwrap().prestige_requirement;
    run.state.prestige_rank = need - 1;
    let slow = objective(&run);
    assert_eq!(slow["step"], "Your Power Cores are gathering strength");
    let why = slow["why"].as_str().unwrap();
    assert!(why.contains(&format!("{daily} prestige ranks a day")));
    assert!(why.contains("the Loom earns"));
    run.loom.persistent.discovered = false;
    assert!(!objective(&run).to_string().contains("the Loom earns"));

    gateway(&mut run, vessel::LAUNCH_REQUIRED_PATTERNS);
    fixtures::advance_to_zone(&mut run.state, LAST_LOOM_ZONE_ID, 1);
    run.state.vessel_signal_discovered = true;
    run.state.prestige_rank = vessel::LAUNCH_PR_COST - 200_000;

    let idle = objective(&run);
    assert_eq!(idle["status"], "Next step", "{idle}");
    assert_eq!(idle["playerStep"], true);
    assert_eq!(idle["step"], "The Loom needs Woven Reality");

    run.loom
        .rate_trackers
        .entry(WovenReality)
        .or_default()
        .push(135. / 3600., 1.);
    let output = run.loom.rate_trackers[&WovenReality].rate_per_hour();
    let paid = quest::loom::wr_pr_paid_per_hour(output);
    assert!(paid > 48, "{paid} an hour from {output} Woven Reality");
    let paying = objective(&run);
    assert_eq!(paying["status"], "Automatic", "{paying}");
    assert_eq!(paying["step"], "The Loom is weaving prestige ranks");
    assert!(paying["notes"].to_string().contains("200000 more"));
    assert!(paying["why"]
        .as_str()
        .unwrap()
        .contains(&format!("{paid} prestige ranks an hour")));
}

#[test]
fn final_objective_remains_read_only_across_resets_and_repeated_frames() {
    let mut run = Session::new();
    gateway(&mut run, vessel::LAUNCH_REQUIRED_PATTERNS);
    fixtures::advance_to_zone(&mut run.state, LAST_LOOM_ZONE_ID, 1);
    run.state.ascension_level = vessel::LAUNCH_REQUIRED_ASCENSION;
    run.state.prestige_rank = vessel::LAUNCH_PR_COST;
    assert!(!objective(&run).to_string().contains("Departure"));
    run.state.vessel_signal_discovered = true;
    for rank in vessel::LAUNCH_PR_COST - 1..=vessel::LAUNCH_PR_COST + 1 {
        run.state.prestige_rank = rank;
        let entry = objective(&run);
        let ready = vessel::can_launch(&run.state, run.loom.persistent.completed_pattern_count());
        assert_eq!(entry["status"] == "Complete", ready);
        if !ready {
            assert!(entry["why"]
                .as_str()
                .unwrap()
                .contains("1 more prestige rank"));
        }
        assert_eq!(entry, objective(&run));
        assert_eq!(run.state.prestige_rank, rank);
    }
    prestige(&mut run);
    assert_eq!(objective(&run)["status"], "Complete");
    run.state.prestige_rank -= 3;
    assert_eq!(objective(&run)["goal"], "Prepare for Departure");
}

/// Every zone that asks for a rank or an Ascension level: one short stops the
/// hero, enough lets them through, and leaving the game changes neither.
/// The seals and patterns that also open zones have their own tests above.
#[test]
fn every_gate_holds_and_opens_the_same_after_a_reload() {
    let Some(_) = crate::regression::isolated_profile(
        "journal::tests::every_gate_holds_and_opens_the_same_after_a_reload",
    ) else {
        return;
    };
    fn reload(run: Session) -> Session {
        let mut run = run;
        assert_eq!(run.save_warning(), "");
        run.save();
        drop(run);
        let mut run = Session::new();
        run.resume().unwrap();
        run.input("Enter");
        assert_eq!(run.state.character_name, "Orin");
        run.step(); // The first tick reads what the Deep and the Loom have opened.
        run
    }
    let manager = quest::character::manager::CharacterManager::new().unwrap();
    manager
        .save_character(&fixtures::fresh("Orin", UtcTime::now().as_secs()))
        .unwrap();
    let mut run = Session::new();
    run.resume().unwrap();
    run.input("Enter");
    gateway(&mut run, vessel::LAUNCH_REQUIRED_PATTERNS);
    run.achievements
        .unlock(AchievementId::TheStormbreaker, None);

    let (mut gates, mut last) = (0, (0, 0));
    for zone in quest::zones::get_all_zones() {
        let rank = zone.prestige_requirement;
        let level = quest::zones::access::required_ascension(zone.id);
        // A save waits for the disk. Leave only where the requirement is new.
        let leaves = std::mem::replace(&mut last, (rank, level)) != last;
        let mut tries = vec![];
        if rank > 0 && zone.id != EXPANSE_ZONE_ID {
            tries.push((rank - 1, level, false));
        }
        if level > 0 {
            tries.push((rank, level - 1, false));
        }
        if tries.is_empty() {
            continue;
        }
        gates += 1;
        tries.push((rank, level, true));
        for (rank, level, opens) in tries {
            let what = format!("Zone {} at P{rank}, Ascension {level}", zone.id);
            fixtures::advance_to_zone(&mut run.state, zone.id - 1, 1);
            run.state.prestige_rank = rank;
            run.state.ascension_level = level;
            let gate = |run: &Session| {
                run.state
                    .zone_progression
                    .next_closed_gate(
                        run.state.prestige_rank,
                        run.state.ascension_level,
                        run.deep.persistent.fracture_zone_cap,
                        run.state.cached_loom_zone_cap,
                    )
                    .map(|gate| gate.zone_id)
            };
            assert_eq!(gate(&run) == Some(zone.id), !opens, "{what}");
            // Twice: a closed gate must not open to somebody who keeps trying.
            for _ in 0..if opens { 1 } else { 2 } {
                clear_zone_boss(&mut run);
            }
            let at = |run: &Session| run.state.zone_progression.current_zone_id;
            assert_eq!(
                at(&run),
                if opens { zone.id } else { zone.id - 1 },
                "{what}"
            );
            let before = (at(&run), gate(&run));
            if leaves {
                run = reload(run);
            }
            assert_eq!((at(&run), gate(&run)), before, "{what}, reloaded");
            assert_eq!(run.state.prestige_rank, rank, "{what} costs nothing");
        }
    }
    // Zones 3 to 10 and 12 to 50.
    assert_eq!(gates, 47);
}

#[test]
fn prestige_uses_the_next_rank_and_keeps_passive_gains_automatic() {
    let mut run = Session::new();
    fixtures::advance_to_zone(&mut run.state, 2, 1);
    run.state.character_level = get_next_prestige_tier(0).required_level as u32;
    let ready = objective(&run);
    assert_eq!(ready["step"], "Prestige awaits");
    assert!(ready["notes"]
        .to_string()
        .contains("All gear lost on reset"));
    fixtures::unlock_power_cores(&mut run.achievements, 2, UtcTime::now().as_secs());
    let passive = objective(&run);
    assert_eq!(passive["step"], "Your Power Cores are gathering strength");
    assert_eq!(passive["automatic"], true);
    assert!(passive["notes"]
        .to_string()
        .contains("5 more prestige ranks"));
}

#[test]
fn named_guardians_keep_one_article_and_the_loom_keeps_its_clock() {
    let mut run = Session::new();
    let zone = get_zone(6).unwrap();
    let last = zone.subzones.last().unwrap();
    fixtures::advance_to_zone(&mut run.state, zone.id, last.id);
    run.state.prestige_rank = get_zone(zone.id + 1).unwrap().prestige_requirement;
    run.state.zone_progression.kills_in_subzone = KILLS_FOR_BOSS - 1;
    assert_eq!(objective(&run)["step"], "The Frozen One draws near");
    run.state.zone_progression.record_kill();
    assert_eq!(objective(&run)["step"], "Facing the Frozen One");

    gateway(&mut run, 0);
    fixtures::advance_to_zone(&mut run.state, FIRST_LOOM_ZONE_ID - 1, 1);
    let stalled = objective(&run);
    assert_eq!(stalled["step"], "The Loom needs more Ember");
    assert!(stalled["why"].as_str().unwrap().contains("25/h"));
    let mut tracker = quest::loom::types::RateTracker::new();
    tracker.push(1., 1.);
    let resource = run.loom.persistent.patterns[0].requirements[0].resource;
    run.loom.rate_trackers.insert(resource, tracker);
    let weaving = objective(&run);
    assert_eq!(weaving["step"], "Weaving the First Thread");
    assert!(weaving["why"].as_str().unwrap().contains("left"));
}

#[test]
fn optional_ascension_warns_before_spending_an_open_crossings_rank() {
    let mut run = Session::new();
    gateway(&mut run, 4);
    fixtures::advance_to_zone(&mut run.state, FIRST_LOOM_ZONE_ID - 1, 1);
    run.state.prestige_rank = get_zone(FIRST_LOOM_ZONE_ID).unwrap().prestige_requirement;
    assert_eq!(objective(&run)["step"], "Exploring The First Crack");
    run.input("Text:u");
    assert!(run.panel()["decision"]["tip"]
        .as_str()
        .unwrap()
        .contains("35 short"));
    run.input("Text:n");
    run.state.zone_progression.unlock_zone(FIRST_LOOM_ZONE_ID);
    run.input("Text:u");
    assert_eq!(
        run.panel()["decision"]["tip"],
        "Ascension survives prestige."
    );
}

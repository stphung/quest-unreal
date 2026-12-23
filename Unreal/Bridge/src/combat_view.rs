//! Presentation timing only. The player timer is reset in
//! resolve_player_attack, so long animations must fit inside this window.
use quest::{core::constants::ATTACK_INTERVAL_SECONDS, GameState};

// Mirror the two terminal rows in ui/mod.rs (draw_status_strip_combat
// and draw_status_strip_table). This is Quest's displayed DPS estimate:
// haste shortens the gauge, but does not enter the DPS calculation. The
// actual swing animation below also accounts for item and sigil bonuses.
pub(crate) fn strip(state: &GameState) -> serde_json::Value {
    use quest::{
        combat::logic::effective_enemy_attack_interval, core::constants::BOSS_ENRAGE_SECONDS,
    };
    use serde_json::{json, Value};

    if state.is_fishing() {
        return Value::Null;
    }
    let hp = &state.combat_state;
    let derived = state.cached_derived_stats;
    let base_dps = derived.total_damage() as f64 / ATTACK_INTERVAL_SECONDS;
    let player_dps = base_dps
        * (1.0 + (derived.crit_chance_percent as f64 / 100.0) * (derived.crit_multiplier - 1.0));
    let gauge = |interval: f64, elapsed: f64| {
        let next = (interval - elapsed).max(0.0);
        (next, (1.0 - next / interval).clamp(0.0, 1.0))
    };
    let player_interval = ATTACK_INTERVAL_SECONDS / derived.attack_speed_multiplier;
    let active = hp.current_enemy.is_some();
    let (next, fill) = if active {
        gauge(player_interval, hp.player_attack_timer)
    } else {
        (player_interval, 0.0)
    };
    let enemy = hp.current_enemy.as_ref().map(|foe| {
        let seconds = effective_enemy_attack_interval(state);
        let (next, fill) = gauge(seconds, hp.enemy_attack_timer);
        (foe.damage as f64 / seconds, next, fill)
    });
    // The wide scene shows both enemy timing and the enrage clock. Only
    // the overworld boss flag enables enrage, never a dungeon room name.
    let enrage = (active && state.zone_progression.fighting_boss)
        .then(|| (BOSS_ENRAGE_SECONDS - hp.boss_fight_timer).max(0.0));
    json!({
        "active":active, "playerDps":player_dps, "playerNext":next, "playerFill":fill,
        "enemyDps":enemy.map(|e|e.0), "enemyNext":enemy.map(|e|e.1),
        "enemyFill":enemy.map(|e|e.2), "enrage":enrage
    })
}

pub(crate) fn interval(state: &GameState) -> f64 {
    // Use the same tick caches as core::tick_stages::run_combat. The HUD
    // cannot infer Windborne or etched sigils from base attack speed.
    let speed = state.cached_derived_stats.attack_speed_multiplier
        + (state.cached_god_item_bonuses.attack_speed_percent
            + state.cached_sigil_bonuses.attack_speed_percent)
            / 100.;
    if speed > 0. {
        ATTACK_INTERVAL_SECONDS / speed
    } else {
        ATTACK_INTERVAL_SECONDS
    }
}

#[cfg(test)]
mod tests {
    use crate::{Session, GEAR_SLOTS};
    use quest::{
        core::constants::TICK_INTERVAL_MS,
        enhancement::MAX_ENHANCEMENT_LEVEL,
        fixtures,
        items::{generate_item_with_rng, ilvl_for_zone, AffixType, Rarity},
    };
    use rand::{rngs::StdRng, SeedableRng};
    use serde_json::Value;
    use std::{collections::BTreeMap, fs, path::Path};

    fn hud(s: &mut Session) -> Value {
        s.render(Vec::new());
        let mut data: Value = serde_json::from_slice(s.frame.as_bytes()).unwrap();
        data["combat"].take()
    }

    // Check the numeric projection against the terminal's actual status
    // rows instead of verifying it with another copy of the DPS formula.
    fn original(s: &Session) -> String {
        use quest::ratatui::{backend::TestBackend, Terminal};
        let mut term = Terminal::new(TestBackend::new(200, 48)).unwrap();
        term.draw(|f| {
            quest::ui::draw_ui_with_update(
                f,
                &s.state,
                None,
                true,
                false,
                s.haven.discovered,
                s.enhancement.discovered,
                s.state.stormglass_discovered,
                &s.deep,
                s.loom.persistent.discovered,
                &s.achievements,
                &s.enhancement.levels,
                &s.deep,
            );
        })
        .unwrap();
        format!("{:?}", term.backend().buffer())
    }

    #[test]
    fn terminal_windups_and_dps_follow_the_real_combat_clocks() {
        use quest::{core::constants::ENEMY_ATTACK_INTERVAL_SECONDS, god_items::GodItemId};
        let mut s = Session::new();
        s.state = fixtures::midgame("Rowan", 0, &mut StdRng::seed_from_u64(991));
        fixtures::equip_god_item(&mut s.state, GodItemId::Sleipnir);
        fixtures::engage_enemy(&mut s.state);
        s.state.invalidate_derived_stats();
        s.state.invalidate_bonuses();
        s.step();
        let clocks = (
            s.state.combat_state.player_attack_timer,
            s.state.combat_state.enemy_attack_timer,
        );
        let view = hud(&mut s);
        assert_eq!(view["active"], true);
        let terminal = original(&s);
        for (key, title) in [("playerDps", "You:"), ("enemyDps", "Foe:")] {
            let dps = view[key].as_f64().unwrap();
            assert!(terminal
                .lines()
                .any(|row| row.contains(title) && row.contains(&format!("DPS:{dps:.0}"))));
        }
        let interval =
            super::ATTACK_INTERVAL_SECONDS / s.state.cached_derived_stats.attack_speed_multiplier;
        assert!(super::interval(&s.state) < interval);
        for (side, title, elapsed, period) in [
            ("player", "You", clocks.0, interval),
            ("enemy", "Foe", clocks.1, ENEMY_ATTACK_INTERVAL_SECONDS),
        ] {
            let next = view[format!("{side}Next")].as_f64().unwrap();
            let fill = view[format!("{side}Fill")].as_f64().unwrap();
            assert!(terminal.contains(&format!("{title}:{next:.1}s")));
            assert!(elapsed > 0. && (period - elapsed - next).abs() < 1e-10);
            assert!((elapsed / period - fill).abs() < 1e-10);
        }
        assert_eq!(view, hud(&mut s));
        assert_eq!(
            clocks,
            (
                s.state.combat_state.player_attack_timer,
                s.state.combat_state.enemy_attack_timer
            )
        );
    }

    #[test]
    fn idle_and_fishing_have_no_stale_opponent_countdown() {
        let mut s = Session::new();
        let idle = hud(&mut s);
        assert_eq!(idle["active"], false);
        assert_eq!(idle["playerFill"], 0.);
        assert_eq!(idle["playerNext"], super::ATTACK_INTERVAL_SECONDS);
        for key in ["enemyDps", "enemyNext", "enemyFill", "enrage"] {
            assert!(idle.get(key).unwrap().is_null());
        }
        fixtures::engage_enemy(&mut s.state);
        fixtures::active_fishing_session(&mut s.state);
        assert!(hud(&mut s).is_null());
    }

    #[test]
    fn only_overworld_bosses_show_enrage_and_all_gauges_stop_at_zero() {
        use quest::{
            combat::enemy_generation::generate_boss_for_current_zone, core::constants::*,
            dungeon::RoomType,
        };
        let mut s = Session::new();
        let zone = 8;
        let last = quest::zones::get_zone(zone).unwrap().subzones.len() as u32;
        for (sub, interval) in [
            (1, ENEMY_BOSS_ATTACK_INTERVAL_SECONDS),
            (last, ENEMY_ZONE_BOSS_ATTACK_INTERVAL_SECONDS),
        ] {
            fixtures::advance_to_zone(&mut s.state, zone, sub);
            s.state.zone_progression.fighting_boss = true;
            s.state.combat_state.current_enemy = Some(generate_boss_for_current_zone(zone, sub));
            s.state.combat_state.boss_fight_timer = BOSS_ENRAGE_SECONDS - 4.;
            let boss = hud(&mut s);
            assert_eq!(boss["enemyNext"], interval);
            assert_eq!(boss["enrage"], 4.);
            assert!(original(&s).contains("Enrage:4s"));
        }
        s.state.combat_state.boss_fight_timer = BOSS_ENRAGE_SECONDS + 1.;
        s.state.combat_state.player_attack_timer = BOSS_ENRAGE_SECONDS;
        s.state.combat_state.enemy_attack_timer = BOSS_ENRAGE_SECONDS;
        let late = hud(&mut s);
        for key in ["playerNext", "enemyNext", "enrage"] {
            assert_eq!(late[key], 0.);
        }
        assert_eq!(late["playerFill"], 1.);
        assert_eq!(late["enemyFill"], 1.);

        let mut s = Session::new();
        fixtures::engage_enemy(&mut s.state);
        for (room, interval) in [
            (RoomType::Elite, ENEMY_DUNGEON_ELITE_ATTACK_INTERVAL_SECONDS),
            (RoomType::Boss, ENEMY_DUNGEON_BOSS_ATTACK_INTERVAL_SECONDS),
        ] {
            let mut dungeon = fixtures::dungeon_in_progress(zone);
            dungeon.current_room_mut().unwrap().room_type = room;
            s.state.active_dungeon = Some(dungeon);
            let view = hud(&mut s);
            assert!(view["enrage"].is_null());
            assert_eq!(view["enemyNext"], interval);
            assert_eq!(
                view["enemyDps"],
                s.state.combat_state.current_enemy.as_ref().unwrap().damage as f64 / interval
            );
        }
    }

    #[test]
    fn quick_blows_land_inside_the_original_tick_window() {
        // Stress test with real generated drops rolled for haste. This is
        // an isolated equipment fixture, separate from the campaign runs.
        let mut run = Session::new();
        let mut rng = StdRng::seed_from_u64(374);
        run.state = fixtures::endgame("Rowan", run.state.last_save_time, &mut rng);
        let zone = 50;
        fixtures::advance_to_zone(&mut run.state, zone, 1);
        run.state.combat_state.current_enemy =
            Some(quest::combat::enemy_generation::generate_boss_for_current_zone(zone, 1));
        run.state.zone_progression.fighting_boss = true;
        for slot in GEAR_SLOTS {
            let piece = (0..500)
                .map(|_| {
                    generate_item_with_rng(
                        slot,
                        Rarity::Legendary,
                        ilvl_for_zone(zone as usize),
                        &mut rng,
                    )
                })
                .find(|p| {
                    p.affixes
                        .iter()
                        .any(|a| a.affix_type == AffixType::AttackSpeed)
                })
                .unwrap();
            run.state.equipment.set(slot, Some(piece));
        }
        run.enhancement.levels.fill(MAX_ENHANCEMENT_LEVEL);
        run.state.derived_stats_dirty = true;
        run.state.bonuses_dirty = true;
        let mut times = Vec::new();
        let mut frames = BTreeMap::new();
        for t in 1..=14 {
            run.step();
            let d: Value = serde_json::from_slice(run.frame.as_bytes()).unwrap();
            if d["strike"] != 0 {
                assert!(!d["hits"].as_array().unwrap().is_empty());
                times.push(t);
            }
            frames.insert(format!("{t:03}"), d);
        }
        let interval = frames["001"]["swingSeconds"].as_f64().unwrap();
        let ticks = (interval * 1000. / TICK_INTERVAL_MS as f64).ceil() as i32;
        eprintln!("Haste {:.3}s, struck at {times:?}", interval);
        assert!(interval < 0.38 && times.len() >= 3);
        assert!(times.windows(2).all(|pair| pair[1] - pair[0] == ticks));
        if std::env::var("QUEST_CAPTURE_FIXTURES").as_deref() == Ok("1") {
            let dir = Path::new("../Saved/ArtReview");
            fs::create_dir_all(dir).unwrap();
            fs::write(dir.join("Haste.json"), serde_json::to_vec(&frames).unwrap()).unwrap();
        }
    }
}

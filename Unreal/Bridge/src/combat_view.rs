//! Presentation timing only. The player timer is reset in
//! resolve_player_attack, so long animations must fit inside this window.
use quest::{core::constants::ATTACK_INTERVAL_SECONDS, GameState};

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

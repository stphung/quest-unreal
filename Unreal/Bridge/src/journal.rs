//! Read-only view of the active character. No routing, RNG or game mutation.
use super::*;
use quest::{
    achievements::{get_title_text, AchievementId},
    ascension,
    character::{calculation::calculate_derived_stats, get_prestige_tier, prestige::can_prestige},
    core::constants::*,
    loom::PatternMilestone,
    power_cores, vessel,
    zones::{get_zone, FractureRegion},
};
use serde_json::Value;

impl Session {
    pub(crate) fn title(&self) -> &'static str {
        self.achievements
            .selected_title
            .filter(|&t| self.achievements.is_unlocked(t))
            .and_then(get_title_text)
            .unwrap_or_default()
    }
    pub(crate) fn deep_label(&self) -> &'static str {
        let p = &self.deep.prestige;
        if p.has_any_pending_event() {
            "[D] Decision"
        } else if !p.pending_results.is_empty() {
            "[D] Results"
        } else if !p.active_missions.is_empty() {
            "[D] Mission"
        } else {
            "[D] Deep"
        }
    }

    // Derive a hint from the current frontier, including account unlocks.
    // Passive PR does not by itself run the original account sync at Z30.
    fn frontier(&self) -> String {
        let s = &self.state;
        let z = &s.zone_progression;
        if let Some(weapon) = z.boss_weapon_blocked(&self.achievements) {
            return format!("Blocked  /  Forge {weapon} in Haven");
        }
        if z.frontier_cooldown_cycles > 0 {
            return format!(
                "Regrouping  /  {} boss cycles left",
                z.frontier_cooldown_cycles
            );
        }
        if s.vessel_signal_discovered {
            return "Act I complete  /  Signal received".into();
        }
        let id = s.current_zone_id();
        if id == LAST_LOOM_ZONE_ID {
            return get_zone(id)
                .and_then(|zone| zone.subzones.last())
                .map(|last| format!("Defeat {}", last.boss.name))
                .unwrap_or_default();
        }
        let next = id + 1;
        let Some(zone) = get_zone(next) else {
            return String::new();
        };
        if id == FINAL_ZONE_ID
            && !self
                .achievements
                .is_unlocked(AchievementId::TheStormbreaker)
        {
            return "Stormbreaker required  /  Storm Forge".into();
        }
        if (FIRST_FRACTURE_ZONE_ID..=LAST_FRACTURE_ZONE_ID).contains(&next)
            && self.deep.persistent.fracture_zone_cap < next
        {
            if !self.deep.persistent.discovered {
                return "Explore the Expanse to discover the Deep".into();
            }
            if let Some(region) = (1..=quest::deep::GATEWAY_LAYER)
                .filter_map(FractureRegion::from_layer)
                .find(|r| r.start_zone_id() <= next && r.end_zone_id() >= next)
            {
                return format!(
                    "Zone {next}  /  Deep layer {} breakthrough",
                    region.unlock_layer()
                );
            }
        }
        if next >= FIRST_LOOM_ZONE_ID {
            if !self.loom.persistent.discovered {
                return "The Deep  /  Complete the Gateway expedition".into();
            }
            if let Some(m) = (1..=vessel::LAUNCH_REQUIRED_PATTERNS)
                .filter_map(PatternMilestone::from_count)
                .find(|m| m.start_zone_id() <= next && m.end_zone_id() >= next)
            {
                let total = self.loom.persistent.completed_pattern_count();
                if total < m.pattern_count() {
                    return format!(
                        "Zone {next}  /  Weave {total} of {} patterns",
                        m.pattern_count()
                    );
                }
                if let Some(needed) = m.ascension_level_unlocked() {
                    if s.ascension_level < needed {
                        return format!("Zone {next}  /  Ascension {needed}");
                    }
                }
            }
        }
        if zone.prestige_requirement > s.prestige_rank {
            return format!("Zone {next}  /  Requires P{}", zone.prestige_requirement);
        }
        if next == FIRST_LOOM_ZONE_ID && !z.is_zone_unlocked(next) {
            return if can_prestige(s) {
                "Prestige to refresh Loom access".to_string()
            } else {
                format!(
                    "Loom access  /  Prestige at level {}",
                    get_next_prestige_tier(s.prestige_rank).required_level
                )
            };
        }
        String::new()
    }

    pub(crate) fn journal(&self) -> Value {
        let s = &self.state;
        let p = &self.deep.persistent;
        let party = &self.deep.prestige;
        let l = &self.loom.persistent;
        let d = calculate_derived_stats(&s.attributes, &s.equipment, &self.enhancement.levels);
        let cores = power_cores::get_unlocked_cores(&self.achievements);
        let rate: u32 = cores.iter().map(|c| c.pr_per_day).sum();
        let mut path = Vec::new();
        let mut add = |label: &str, value: String| path.push(json!([label, value]));
        add(
            "Prestige",
            format!(
                "P{}   /   {} resets",
                s.prestige_rank, s.total_prestige_count
            ),
        );
        add(
            "Fishing",
            format!(
                "{}   /   {} fish",
                s.fishing.rank_name(),
                s.fishing.total_fish_caught
            ),
        );
        if s.fishing.leviathan_encounters > 0 {
            add(
                "Leviathan",
                if s.fishing.leviathan_caught {
                    "Caught".into()
                } else {
                    format!("{} encounters", s.fishing.leviathan_encounters)
                },
            );
        }
        if self.haven.discovered {
            let rooms = quest::haven::HavenRoomId::ALL
                .iter()
                .filter(|&&r| self.haven.room_tier(r) > 0)
                .count();
            add("Haven", format!("{rooms} rooms"));
        }
        if self
            .achievements
            .is_unlocked(AchievementId::TheStormbreaker)
        {
            add("Stormbreaker", "Forged".into())
        }
        if s.stormglass_discovered {
            add(
                "Stormglass",
                format!(
                    "{} SG   /   {} sigils",
                    s.stormglass,
                    s.storm_sigils.sigils.iter().flatten().count()
                ),
            )
        }
        if p.discovered {
            add(
                "The Deep",
                format!(
                    "Layer {}   /   Guild {}   /   {} marks",
                    p.deepest_layer_reached, p.guild_rank.0, party.warband_marks
                ),
            );
            add(
                "Warband",
                format!(
                    "{} in field   /   {} reports",
                    party.active_missions.len(),
                    party.pending_results.len()
                ),
            );
            if !cores.is_empty() {
                add(
                    "Power Cores",
                    format!("{} active   /   +{rate} PR per day", cores.len()),
                )
            }
            add(
                "Ascension",
                format!(
                    "{}   /   {:.1}x combat",
                    s.ascension_level,
                    ascension::ascension_combat_multiplier(s.ascension_level)
                ),
            );
        }
        if l.discovered {
            add(
                "Loom",
                format!(
                    "{} of {} patterns",
                    l.completed_pattern_count(),
                    l.woven_pattern_count()
                ),
            );
        }
        if s.vessel_signal_discovered {
            add(
                "Vessel signal",
                if vessel::can_launch(s, l.completed_pattern_count()) {
                    "Ready   /   Act I complete".into()
                } else {
                    format!("Received   /   P{} reserve", vessel::LAUNCH_PR_COST)
                },
            );
        }
        let logs: Vec<_> = s
            .combat_state
            .combat_log
            .iter()
            .rev()
            .take(10)
            .map(|e| json!([e.message, e.is_crit, e.is_player_action]))
            .collect();
        let notes: Vec<_> = s
            .ticker
            .visible_entries(120)
            .iter()
            .map(|(e, x)| {
                let text = e.segments.as_ref().map_or_else(
                    || e.text.clone(),
                    |v| v.iter().map(|s| s.text.as_str()).collect(),
                );
                let (r, g, b) = quest::enemy_sprites::ansi_to_rgb(e.color);
                json!([text, x, u32::from_be_bytes([0, r, g, b])])
            })
            .collect();
        let mut advice = String::new();
        if l.discovered
            && s.ascension_level + 1 == ascension::types::MAX_ASCENSION_LEVEL
            && !s.zone_progression.is_zone_unlocked(FIRST_LOOM_ZONE_ID)
        {
            if let Some(first) = get_zone(FIRST_LOOM_ZONE_ID) {
                let cost = ascension::ascension_cost(s.ascension_level + 1);
                advice = format!(
                    "Keep P{} after ascending to open Zone {}. The cost is P{}.",
                    first.prestige_requirement, first.id, cost
                );
            }
        }
        let boss = s.zone_progression.fighting_boss
            && s.active_dungeon.is_none()
            && s.active_fishing.is_none();
        let bonuses = &s.cached_prestige_bonuses;
        json!({
            "title":self.title(),"prestigeTier":get_prestige_tier(s.prestige_rank).name,
            "hint":self.frontier(),"advice":advice,"time":s.play_time_seconds,
            "canPrestige":can_prestige(s),"ready":s.vessel_signal_discovered,
            "challenges":s.challenge_menu.challenges.len(),"pending":self.achievements.pending_notifications.len(),
            "unlocked":self.achievements.unlocked.len(),"wins":self.achievements.total_minigame_wins,
            "dungeons":self.achievements.total_dungeons_completed,
            "ascension":s.ascension_level,"sg":s.stormglass_discovered.then_some(s.stormglass),
            "enrage":boss.then_some((BOSS_ENRAGE_SECONDS-s.combat_state.boss_fight_timer).max(0.)),
            "weapon":s.zone_progression.boss_weapon_blocked(&self.achievements).unwrap_or_default(),
            "path":path,"log":logs,"ticker":notes,"enhancements":self.enhancement.levels,
            "attributes":AttributeType::all().map(|k|[k.abbrev().to_string(),s.attributes.get(k).to_string()]),
            "derived":[["Physical",d.physical_damage.to_string()],["Magic",d.magic_damage.to_string()],
                ["Defense",d.defense.to_string()],["Crit chance",format!("{}%",d.crit_chance_percent)],
                ["Crit power",format!("{:.2}x",d.crit_multiplier)],["Attack speed",format!("{:.2}x",d.attack_speed_multiplier)],
                ["HP recovery",format!("{:.2}x",d.hp_regen_multiplier)],["XP",format!("{:.2}x",d.xp_multiplier)]],
            "prestigeBonus":format!("+{} HP     +{} damage     +{} defense",bonuses.flat_hp,bonuses.flat_damage,bonuses.flat_defense),
            "sigils":s.storm_sigils.sigils.iter().flatten().map(|v|format!("{}   {}",v.effect.sigil_name(),v.effect.format_value(v.value))).collect::<Vec<_>>()
        })
    }
}

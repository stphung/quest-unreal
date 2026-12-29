//! Read-only view of the active character. No routing, RNG or game mutation.
use super::*;
use quest::ui::game_common::format_number;

fn counted(n: u64, noun: &str) -> String {
    format!(
        "{} {noun}{}",
        format_number(n),
        if n == 1 { "" } else { "s" }
    )
}

#[test]
fn journal_counts() {
    for noun in ["reset", "room", "sigil", "report"] {
        assert_eq!(counted(1, noun), format!("1 {noun}"));
        assert_eq!(counted(0, noun), format!("0 {noun}s"));
        assert_eq!(counted(12345, noun), format!("12,345 {noun}s"));
    }
}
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

include!(concat!(env!("OUT_DIR"), "/journey_ui.rs"));

#[path = "objective.rs"]
mod objective;
use objective::{fracture, woven_region, Frontier};

#[cfg(test)]
#[path = "journey_tests.rs"]
mod tests;

// Visible zones and completed boss sets belong to this prestige cycle.
// The immediate combat hint is separate from the furthest visible gate.
fn journey(state: &GameState) -> Value {
    let (visible, completed, accessible) = zone_counts(state);
    let gate = if accessible < visible {
        zone_gate_hint(accessible + 1, state.prestige_rank, state.ascension_level)
    } else {
        None
    };
    let era = match state.current_zone_id() {
        FIRST_LOOM_ZONE_ID.. => "Loom",
        FIRST_FRACTURE_ZONE_ID.. => "Fracture",
        _ => "Expanse",
    };
    let (region, description) = get_subzone(state.current_zone_id(), state.current_subzone_id())
        .map(|(zone, sub)| (zone.description, sub.description))
        .unwrap_or_default();
    json!({"visible":visible, "completed":completed, "accessible":accessible,
           "gate":gate, "era":era, "region":region, "description":description})
}

// At high PR the next prestige can be millions of levels away. Sum the
// original, individually rounded level costs once, then update only the
// portions that changed as a hero levels, spends PR or changes characters.
#[derive(Clone, Copy)]
struct LevelSpan {
    first: u32,
    end: u32,
    xp: u128,
}

#[derive(Default)]
pub(super) struct PrestigeXp(std::cell::Cell<Option<LevelSpan>>);

impl PrestigeXp {
    // Warm the display cache in small slices while the game is collecting
    // its initial XP samples. No ETA is shown until the original rate exists.
    pub(super) fn warm(&self, first: u32, end: u32) {
        let ready = self
            .0
            .get()
            .filter(|span| span.first <= first && first < span.end)
            .map_or(first, |span| span.end);
        if ready < end {
            let slice = (end - first).div_ceil(64);
            self.between(first, ready.saturating_add(slice).min(end));
        }
    }

    pub(super) fn between(&self, first: u32, end: u32) -> u64 {
        fn sum(from: u32, to: u32) -> u128 {
            (from..to).map(|lv| u128::from(xp_for_next_level(lv))).sum()
        }
        let xp = match self.0.get() {
            Some(old)
                if first
                    .abs_diff(old.first)
                    .saturating_add(end.abs_diff(old.end))
                    < end - first =>
            {
                old.xp + sum(first, old.first) + sum(old.end, end)
                    - sum(old.first, first)
                    - sum(end, old.end)
            }
            _ => sum(first, end),
        };
        self.0.set(Some(LevelSpan { first, end, xp }));
        xp.try_into().unwrap_or(u64::MAX)
    }
}

// Same order as the terminal hero sheet: zone data first, discoveries last.
fn prestige_unlocks(rank: u32) -> Vec<&'static str> {
    let mut names: Vec<_> = quest::zones::get_all_zones()
        .iter()
        .filter(|zone| zone.prestige_requirement == rank && rank > 0)
        .map(|zone| zone.name)
        .collect();
    for (requirement, name) in [
        (HAVEN_MIN_PRESTIGE_RANK, "Haven"),
        (SOULFORGE_MIN_PRESTIGE_RANK, "Soulforge"),
        (STORMGLASS_MIN_PRESTIGE_RANK, "Stormglass"),
    ] {
        if rank == requirement {
            names.push(name);
        }
    }
    names
}

impl Session {
    pub(crate) fn title(&self) -> &'static str {
        self.achievements
            .selected_title
            .filter(|&t| self.achievements.is_unlocked(t))
            .and_then(get_title_text)
            .unwrap_or_default()
    }
    pub(crate) fn deep_label(&self) -> &'static str {
        let p = &self.deep.session;
        // Quest collects waiting reports before accepting a check-in.
        if !p.pending_results.is_empty() {
            "[D] Results"
        } else if p.has_any_pending_event() {
            "[D] Decision"
        } else if p.active_mission_count() > 0 {
            "[D] Mission"
        } else {
            "[D] Deep"
        }
    }

    // Derive a hint from the current frontier, including account unlocks.
    // Passive PR does not by itself run the original account sync at Z30.
    fn frontier(&self) -> Frontier {
        use Frontier::*;
        let s = &self.state;
        let z = &s.zone_progression;
        let id = s.current_zone_id();
        if get_zone(id).is_none() {
            return Unknown;
        }
        if id == LAST_LOOM_ZONE_ID {
            return Last;
        }
        let next = id + 1;
        let Some(zone) = get_zone(next) else {
            return Unknown;
        };
        let armed = self
            .achievements
            .is_unlocked(AchievementId::TheStormbreaker);
        if id == FINAL_ZONE_ID && !armed {
            return Storm;
        }
        // A retreat can land in the same zone, where the first boss clears
        // the counter. The crossing to the Expanse waits for it as well.
        if z.frontier_backoff_blocks(next) {
            return Regroup;
        }
        // Storm's End unlocks the Expanse directly, even if spending PR
        // has put this character below the account unlock threshold.
        if id == FINAL_ZONE_ID {
            return Road;
        }
        // A prestige reset can set the Z12 mask on rank alone. Quest still
        // cycles the Expanse until the first Deep breakthrough lifts its cap.
        if (FIRST_FRACTURE_ZONE_ID..=LAST_FRACTURE_ZONE_ID).contains(&next)
            && self.deep.persistent.fracture_zone_cap < next
        {
            if !self.deep.persistent.discovered {
                return Explore;
            }
            return fracture(next).map_or(Unknown, |r| Layer(r.unlock_layer()));
        }
        // Once the regional cap permits passage, the saved unlock itself
        // controls entry even if the player has since spent prestige ranks.
        let region_entry = matches!(next, FIRST_FRACTURE_ZONE_ID | FIRST_LOOM_ZONE_ID);
        if region_entry && z.is_zone_unlocked(next) {
            return Saved;
        }
        if next >= FIRST_LOOM_ZONE_ID {
            if !self.loom.persistent.discovered {
                return Gateway;
            }
            let Some(m) = woven_region(next) else {
                return Unknown;
            };
            if self.loom.persistent.completed_pattern_count() < m.pattern_count() {
                return Patterns(m.pattern_count());
            }
        }
        if zone.prestige_requirement > s.prestige_rank {
            return Rank(zone.prestige_requirement);
        }
        // Quest asks for the Ascension level at the boss, even when the next
        // zone was opened before. Without it, the hero cycles this zone.
        let needed = quest::zones::access::required_ascension(next);
        if s.ascension_level < needed {
            return Ascend(needed);
        }
        // The boss before a region opens it once the gates above are met.
        Road
    }

    // Old recordings and the Ascent replay tool use this short crossing label.
    // Both views consume the same decision, never each other's prose.
    fn crossing_label(&self, gate: Frontier, finale: Option<&str>) -> String {
        use Frontier::*;
        let s = &self.state;
        let next = s.current_zone_id().saturating_add(1);
        match gate {
            Road | Saved | Unknown => String::new(),
            Last => finale
                .map(str::to_owned)
                .or_else(|| {
                    get_zone(s.current_zone_id())?
                        .subzones
                        .last()
                        .map(|last| format!("Defeat {}", last.boss.name))
                })
                .unwrap_or_default(),
            Storm => match s.zone_progression.boss_weapon_blocked(&self.achievements) {
                Some(weapon) => format!("Blocked  /  Forge {weapon} in Haven"),
                None => "Stormbreaker required  /  Storm Forge".into(),
            },
            Regroup => match s.zone_progression.frontier_cooldown_cycles {
                1 => "Regrouping  /  1 boss cycle left".into(),
                n => format!("Regrouping  /  {n} boss cycles left"),
            },
            Explore => "Explore the Expanse to discover the Deep".into(),
            Layer(layer) => format!("Zone {next}  /  Deep layer {layer} breakthrough"),
            Gateway => "The Deep  /  Complete the Gateway expedition".into(),
            Patterns(need) => format!(
                "Zone {next}  /  Weave {} of {need} patterns",
                self.loom.persistent.completed_pattern_count()
            ),
            Rank(rank) => format!("Zone {next}  /  Requires P{rank}"),
            Ascend(level) => format!("Zone {next}  /  Requires Ascension {level}"),
        }
    }

    pub(super) fn fishing_view(&self, session: &quest::FishingSession) -> Value {
        use quest::fishing::{
            generation::LEVIATHAN_REQUIRED_ENCOUNTERS, FishingState, LEVIATHAN_CATCH_CHANCE,
            RANK_NAMES,
        };
        let fishing = &self.state.fishing;
        let max = fishing.rank as usize >= RANK_NAMES.len();
        let caught = self.achievements.is_unlocked(AchievementId::StormLeviathan);
        let bonus = fishing.lure_tracking_bonus + fishing.lure_miss_ramp;
        // Match the ten-pip hunt tracker in ui/stats_prestige.rs. The
        // percentage switches from bonus to total chance at the last pip.
        let lure_label = if !fishing.storm_lure_active {
            "--".to_string()
        } else if fishing.leviathan_encounters >= LEVIATHAN_REQUIRED_ENCOUNTERS {
            format!("{:.1}%", (LEVIATHAN_CATCH_CHANCE + bonus) * 100.)
        } else {
            format!("+{:.1}%", bonus * 100.)
        };
        json!({
            "spot":session.spot_name,"phase":format!("{:?}",session.phase),"ticksLeft":session.ticks_remaining,
            "total":session.total_fish,"caught":session.fish_caught.len(),
            "swift":self.state.cached_god_item_bonuses.fishing_reduction_percent > 0.0,
            "last":session.fish_caught.last().map(|a|a.name.as_str()).unwrap_or_default(),
            "rank":fishing.rank, "tier":fishing.rank_name(), "maxRank":max,
            "catchCap":quest::fishing::get_max_fishing_rank(self.haven.fishing_rank_bonus()),
            "rankProgress":fishing.fish_toward_next_rank,
            "rankRequired":FishingState::fish_required_for_rank(fishing.rank),
            "nextRank":RANK_NAMES.get(fishing.rank as usize).copied().unwrap_or_default(),
            "leviathanHunt":max && fishing.rank >= MAX_FISHING_RANK && !caught,
            "leviathanCaught":caught, "leviathanEncounters":fishing.leviathan_encounters,
            "lure":fishing.storm_lure_active, "lureBonus":bonus, "lureLabel":lure_label,
            "lureMissRamp":fishing.lure_miss_ramp
        })
    }

    pub(crate) fn journal(&self) -> Value {
        let s = &self.state;
        let p = &self.deep.persistent;
        let party = &self.deep.session;
        let l = &self.loom.persistent;
        // Clearing the last boss can precede the remaining requirements.
        // Keep the terminal release gate closed and don't disclose Act II.
        let ready = vessel::can_launch(s, l.completed_pattern_count());
        let finale = s.vessel_signal_discovered.then(|| {
            if ready {
                "Act I complete".to_owned()
            } else {
                format!("Zone {LAST_LOOM_ZONE_ID} cleared")
            }
        });
        let d = calculate_derived_stats(&s.attributes, &s.equipment, &self.enhancement.levels);
        let cores = power_cores::get_unlocked_cores(&self.achievements);
        let rate: u32 = cores.iter().map(|c| c.pr_per_day).sum();
        let mut path = Vec::new();
        let mut add = |label: &str, value: String| path.push(json!([label, value]));
        add(
            "Prestige",
            format!(
                "P{}   /   {}",
                format_number(s.prestige_rank.into()),
                counted(s.total_prestige_count, "reset")
            ),
        );
        add(
            "Fishing",
            format!(
                "{}   /   {} fish",
                s.fishing.rank_name(),
                format_number(s.fishing.total_fish_caught.into())
            ),
        );
        let leviathan = self.achievements.is_unlocked(AchievementId::StormLeviathan);
        if leviathan || s.fishing.leviathan_encounters > 0 {
            add(
                "Leviathan",
                if leviathan {
                    "Caught".into()
                } else {
                    counted(s.fishing.leviathan_encounters.into(), "encounter")
                },
            );
        }
        if self.haven.discovered {
            let rooms = quest::haven::HavenRoomId::ALL
                .iter()
                .filter(|&&r| self.haven.room_tier(r) > 0)
                .count();
            add("Haven", counted(rooms as u64, "room"));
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
                    "{} SG   /   {}",
                    format_number(s.stormglass),
                    counted(
                        s.storm_sigils.sigils.iter().flatten().count() as u64,
                        "sigil"
                    )
                ),
            )
        }
        if p.discovered {
            add(
                "The Deep",
                format!(
                    "Layer {}   /   Guild {}   /   {}",
                    p.deepest_layer_reached,
                    p.guild_rank.0,
                    counted(party.warband_marks.into(), "mark")
                ),
            );
            add(
                "Warband",
                format!(
                    "{} in field   /   {}",
                    party.active_mission_count(),
                    counted(party.pending_results.len() as u64, "report")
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
        // A prestige reset keeps the last clear but restarts this route.
        // Leave the local frontier hint free to explain the active gate.
        if s.current_zone_id() != LAST_LOOM_ZONE_ID {
            if let Some(status) = &finale {
                add("Milestone", status.clone());
            }
        }
        if s.vessel_signal_discovered && vessel::act2_enabled() {
            add(
                "Vessel signal",
                if ready {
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
                let rgb = |color| {
                    let (r, g, b) = quest::enemy_sprites::ansi_to_rgb(color);
                    u32::from_be_bytes([0, r, g, b])
                };
                let parts = e.segments.as_ref().map(|segments| {
                    segments
                        .iter()
                        .map(|part| json!([part.text, rgb(part.color)]))
                        .collect::<Vec<_>>()
                });
                json!([
                    text,
                    x,
                    rgb(e.color),
                    e.icon.chars().next().map_or(0, |c| c as u32),
                    e.bold,
                    parts
                ])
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
        let boss = s.is_fighting_subzone_boss() && s.active_fishing.is_none();
        let bonuses = &s.cached_prestige_bonuses;
        let tier = get_prestige_tier(s.prestige_rank);
        let next = get_next_prestige_tier(s.prestige_rank);
        let xp_rate = s.xp_per_hour();
        let remaining = xp_for_next_level(s.player_level()).saturating_sub(s.player_xp());
        let eta = |xp: u64| {
            xp_rate
                .filter(|&rate| rate > 0)
                .map(|rate| (xp as f64 / rate as f64 * 3600.) as u64)
        };
        let prestige_eta = if s.player_level() >= next.required_level {
            None
        } else if xp_rate.is_some_and(|r| r > 0) {
            let future = self
                .prestige_xp
                .between(s.player_level() + 1, next.required_level);
            eta(remaining.saturating_add(future))
        } else {
            self.prestige_xp
                .warm(s.player_level() + 1, next.required_level);
            None
        };
        let now = quest::chrono::Utc::now();
        let frontier = self.frontier();
        let nearest = party
            .active_missions
            .iter()
            .filter(|m| {
                matches!(
                    m.status,
                    quest::deep::MissionStatus::Active | quest::deep::MissionStatus::EventPending
                )
            })
            .min_by_key(|m| m.ends_at);
        let mission_eta = nearest.map(|m| (m.ends_at - now).num_seconds().max(0));
        // Resolve the nearest ETA and the individual gauges from the same
        // wall-clock sample. An absent grant timestamp is ready, as in Quest.
        let core_times = |core: &power_cores::PowerCoreDef| {
            let last = p
                .power_core_last_granted
                .get(&core.achievement_id)
                .copied()
                .unwrap_or(0);
            let elapsed = now.timestamp().saturating_sub(last).max(0);
            let period = power_cores::fill_duration_secs(core.pr_per_day);
            (
                power_cores::fill_ratio(elapsed, period),
                (period - elapsed).max(0),
            )
        };
        let next_core_eta = cores
            .iter()
            .map(|core| core_times(core).1)
            .filter(|&seconds| seconds > 0)
            .min();
        let deep = p.discovered.then(|| {
            use quest::deep::MercStatus;
            let (mut available, mut deployed, mut injured) = (0, 0, 0);
            for merc in party.roster.values() {
                match merc.status {
                    MercStatus::Available => available += 1,
                    MercStatus::OnMission(_) => deployed += 1,
                    MercStatus::Injured { .. } => injured += 1,
                    MercStatus::Lost => (),
                }
            }
            let gauges: Vec<_> = power_cores::ALL_POWER_CORES
                .iter()
                .map(|core| {
                    let unlocked = self.achievements.is_unlocked(core.achievement_id);
                    let (fill, remaining) = if unlocked { core_times(core) } else { (0., 0) };
                    json!({
                        "name":core.name, "layer":core.required_layer, "prPerDay":core.pr_per_day,
                        "unlocked":unlocked, "ready":fill >= 1., "fill":fill,
                        "remaining":unlocked.then_some(remaining)
                    })
                })
                .collect();
            json!({
                "guild":p.guild_rank.display_name(), "marks":party.warband_marks,
                "frontier":p.frontier_layer(), "deepest":p.deepest_layer_reached,
                "active":party.active_mission_count(),
                "capacity":quest::deep::effective_concurrent_missions(p.guild_rank,p.deepest_layer_reached),
                "events":party.active_missions.iter().filter(|m| m.has_pending_event()).count(),
                "reports":party.pending_results.len(), "missionProgress":nearest.map(|m| m.progress(now)),
                "call":crate::deep_view::call(&self.deep),
                "available":available, "onMission":deployed, "injured":injured,
                "rosterCapacity":p.guild_rank.max_roster(), "prPerDay":rate, "cores":gauges
            })
        });
        let gear_power = GEAR_SLOTS
            .iter()
            .zip(self.enhancement.levels)
            .map(|(&slot, level)| {
                let base = s.equipment.get(slot).as_ref().map_or(0, quest::Item::power);
                let multiplier = quest::enhancement::enhancement_multiplier(level);
                let bonus = (base as f64 * multiplier).round() as u32 - base;
                json!({"base":base,"bonus":bonus})
            })
            .collect::<Vec<_>>();
        let sigil_slots =
            s.storm_sigils
                .sigils
                .iter()
                .enumerate()
                .filter_map(|(index, slot)| {
                    slot.as_ref().map(|sigil| json!({
                "slot":index + 1, "name":sigil.effect.short_name(),
                "grade":sigil.grade.label(), "value":sigil.effect.format_value(sigil.value)
            }))
                })
                .collect::<Vec<_>>();
        json!({
            "title":self.title(),"prestigeTier":tier.name,
            "power":s.cached_power_rating as u64,"xpPerHour":xp_rate,"levelEta":eta(remaining),
            "prestigeEta":prestige_eta,"prestigeBase":tier.multiplier,"nextPrestigeRank":next.rank,
            "prestigeMultiplier":quest::DerivedStats::prestige_multiplier(tier.multiplier, &s.attributes),
            "nextPrestigeBonus":next.multiplier - tier.multiplier,"nextUnlocks":prestige_unlocks(next.rank),
            "deep":deep, "missionEta":mission_eta, "nextCoreEta":next_core_eta, "gearPower":gear_power,
            "sigilSlots":sigil_slots, "sigilUnlocked":s.storm_sigils.slots_unlocked,
            "journey":journey(s),"objective":self.objective(frontier,ready,now),
            "hint":self.crossing_label(frontier,finale.as_deref()),"advice":advice,"time":s.play_time_seconds,
            "canPrestige":can_prestige(s),"ready":ready,"lastZoneCleared":s.vessel_signal_discovered,
            "challenges":s.challenge_menu.challenges.len(),"pending":self.achievements.pending_notifications.len(),
            "unlocked":self.achievements.unlocked.len(),"wins":self.achievements.total_minigame_wins,
            "dungeons":self.achievements.total_dungeons_completed,
            "ascension":s.ascension_level,"sg":s.stormglass_discovered.then_some(s.stormglass),
            "enrage":boss.then_some((BOSS_ENRAGE_SECONDS-s.combat_state.boss_fight_timer).max(0.)),
            "weapon":s.zone_progression.boss_weapon_blocked(&self.achievements).unwrap_or_default(),
            "path":path,"log":logs,"ticker":notes,"scroll":s.ticker.scroll_offset,"enhancements":self.enhancement.levels,
            "attributeCap":s.get_attribute_cap(),
            "attributeModifiers":AttributeType::all().map(|k|s.attributes.modifier(k)),
            "attributes":AttributeType::all().map(|k|[k.abbrev().to_string(),format_number(s.attributes.get(k).into())]),
            "derived":[["Physical",format_number(d.physical_damage)],["Magic",format_number(d.magic_damage)],
                ["Defense",format_number(d.defense)],["Crit chance",format!("{}%",d.crit_chance_percent)],
                ["Crit power",format!("{:.2}x",d.crit_multiplier)],["Attack speed",format!("{:.2}x",d.attack_speed_multiplier)],
                ["HP recovery",format!("{:.2}x",d.hp_regen_multiplier)],["XP",format!("{:.2}x",d.xp_multiplier)]],
            "prestigeBonus":format!("+{} HP   +{} damage   +{} defense   +{:.1}% crit",
                format_number(bonuses.flat_hp),format_number(bonuses.flat_damage),format_number(bonuses.flat_defense),bonuses.crit_chance),
            "sigils":s.storm_sigils.sigils.iter().flatten().map(|v|format!("{}   {}",v.effect.short_name(),v.effect.format_value(v.value))).collect::<Vec<_>>()
        })
    }
}

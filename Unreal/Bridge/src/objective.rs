//! One read-only Journal entry for the road and the hero sheet. A frontier
//! describes the crossing. The work that makes it possible can be elsewhere.
use super::*;
use quest::{
    core::clock::UtcTime,
    deep::{self, MissionType},
    fishing::generation::{LEVIATHAN_MIN_RANK, LEVIATHAN_REQUIRED_ENCOUNTERS},
    haven::{self, HavenRoomId},
    ui::loom_graph::format_duration,
    zones::access::required_ascension,
};

#[derive(Clone, Copy)]
pub(super) enum Frontier {
    Road,
    Saved,
    Storm,
    Regroup,
    Explore,
    Layer(u32),
    Gateway,
    Patterns(usize),
    Rank(u64),
    Ascend(u32),
    Last,
    Unknown,
}

const AUTO: &str = "Automatic";
const ACTION: &str = "Next step";

#[derive(Default)]
struct Entry {
    goal: String,
    status: &'static str,
    step: String,
    why: String,
    notes: Vec<Value>,
    // Only these steps stop when the hero leaves the road. Squads,
    // Power Cores and the Loom can keep working during a detour.
    road: bool,
    fishing: bool,
}

impl Entry {
    fn next(&mut self, status: &'static str, step: impl Into<String>, why: impl Into<String>) {
        self.status = status;
        self.step = step.into();
        self.why = why.into();
    }

    fn note(&mut self, name: &str, value: impl ToString, detail: impl ToString) {
        self.notes
            .push(json!({"label":name,"value":value.to_string(),"detail":detail.to_string()}));
    }

    fn view(self) -> Value {
        json!({
            "goal":self.goal, "status":self.status, "step":self.step, "why":self.why,
            "notes":self.notes, "automatic":self.status == AUTO,
            "playerStep":self.status == ACTION
        })
    }
}

// Only the chapter at this crossing, never the full progression list.
fn destination(id: u32) -> Option<String> {
    let name = get_zone(id)?.name;
    if let Some(region) = fracture(id).filter(|r| r.start_zone_id() == id) {
        let chapter = match region {
            FractureRegion::RedFault => "Red Fault",
            FractureRegion::MirrorScar => "Mirror Scar",
            FractureRegion::BlackMouth => "Black Mouth",
            FractureRegion::HollowThrone => "Hollow Throne",
            FractureRegion::WailingReach => "Wailing Reach",
            FractureRegion::OriginWound => "Origin Wound",
        };
        return Some(format!("Reach the {chapter}"));
    }
    if let Some(mark) = woven_region(id).filter(|m| m.start_zone_id() == id) {
        let chapter = match mark {
            PatternMilestone::ThreadWilds => "Thread Wilds",
            PatternMilestone::WovenFrontier => "Woven Frontier",
            PatternMilestone::TheUnraveling => "Unraveling",
            PatternMilestone::GrandDesign => "Grand Design",
            PatternMilestone::FinalWeave => "Final Weave",
        };
        return Some(format!("Reach the {chapter}"));
    }
    Some(match name {
        "Dark Forest" | "Ancient Ruins" | "Volcanic Wastes" | "Frozen Tundra"
        | "Crystal Caverns" | "Sunken Kingdom" | "Floating Isles" | "Storm Citadel" => {
            format!("Reach the {name}")
        }
        _ => format!("Reach {name}"),
    })
}

fn first_room(haven: &haven::Haven, room: HavenRoomId) -> Option<HavenRoomId> {
    if haven.can_build(room) {
        return Some(room);
    }
    room.parents()
        .iter()
        .find(|&&r| haven.room_tier(r) == 0)
        .and_then(|&parent| first_room(haven, parent))
}

impl Session {
    fn ranks(&self, e: &mut Entry, need: u64) {
        let s = &self.state;
        let rank = s.prestige_rank;
        let tier = get_next_prestige_tier(rank);
        let short = need.saturating_sub(rank);
        let unit = if short == 1 { "rank" } else { "ranks" };
        let why = format!(
            "Reach P{need} with {short} more prestige {unit}. Prestige restarts the road and keeps your fishing rank."
        );
        let cores: u64 = power_cores::get_unlocked_cores(&self.achievements)
            .iter()
            .map(|core| core.pr_per_day)
            .sum();
        // The finished Loom pays far more than all the Power Cores together.
        let woven = quest::loom::all_patterns_complete(&self.loom.persistent);
        let output = crate::loom_view::rate(&self.loom, quest::loom::Resource::WovenReality);
        let paid = if woven {
            quest::loom::wr_pr_paid_per_hour(output)
        } else {
            0
        };
        let earned = if paid > 0 {
            e.next(
                AUTO,
                "The Loom is weaving prestige ranks",
                format!("Woven Reality brings {paid} prestige ranks an hour. You can reach P{need} without resetting your hero."),
            );
            "The Loom"
        } else if woven && cores > 0 {
            e.next(
                ACTION,
                "The Loom needs Woven Reality",
                "The finished Loom turns Woven Reality into prestige ranks. None is being made right now.",
            );
            "The Loom"
        } else if cores > 0 {
            let loom = if self.loom.persistent.discovered {
                "Once every pattern is woven, the Loom earns far more."
            } else {
                "You can wait for them, or Prestige when you are ready."
            };
            e.next(
                AUTO,
                "Your Power Cores are gathering strength",
                format!("Your cores grant {cores} prestige ranks a day without resetting your hero. {loom}"),
            );
            "Power Cores"
        } else {
            ""
        };
        if !earned.is_empty() {
            e.note(
                earned,
                format!("P{rank} / P{need}"),
                format!("{short} more prestige {unit} to go."),
            );
            return;
        }
        if can_prestige(s) {
            e.next(
                ACTION,
                if tier.rank == need {
                    "One last Prestige opens the way"
                } else {
                    "Prestige awaits"
                },
                why,
            );
        } else {
            e.road = true;
            e.next(AUTO, "Growing stronger for Prestige", why);
        }
        e.note(
            "Next prestige",
            format!(
                "P{} · Level {} / {}",
                tier.rank, s.character_level, tier.required_level
            ),
            "Review Prestige before deciding. Level, XP, attributes and dungeon progress reset.",
        );
        let slots = self.haven.get_bonus(quest::HavenBonusType::VaultSlots) as usize;
        if slots == 0 {
            e.note(
                "Equipment",
                "All gear lost on reset",
                "There is no space to keep equipped items through prestige.",
            );
        } else {
            e.note(
                "Vault capacity",
                slots,
                "Choose gear to keep when you prestige. Unselected equipment is lost.",
            );
        }
    }

    fn room(&self, e: &mut Entry, target: HavenRoomId) -> Option<()> {
        use HavenRoomId::*;
        let room = first_room(&self.haven, target)?;
        let tier = self.haven.next_tier(room)?;
        let cost = haven::tier_cost(room, tier);
        let name = format!("{} {}", room.name(), to_roman(tier.into()));
        let path = if target == FishingDock {
            format!(
                "{} {} raises the fishing limit to rank {LEVIATHAN_MIN_RANK}.",
                target.name(),
                to_roman(target.max_tier().into())
            )
        } else {
            format!(
                "{} and {} open the {}. Forging the weapon costs another P{STORMBREAKER_PRESTIGE_REQUIREMENT}.",
                WarRoom.name(), Vault.name(), target.name()
            )
        };
        e.note("Haven", format!("{name} · P{cost}"), &path);
        if haven::can_afford(room, &self.haven, self.state.prestige_rank) {
            e.next(ACTION, format!("Build {name} in Haven · P{cost}"), path);
        } else {
            self.ranks(e, cost);
            e.why = format!("{name} costs P{cost}. {path}");
        }
        Some(())
    }

    fn needs_dock(&self) -> bool {
        let cap = quest::fishing::get_max_fishing_rank(self.haven.fishing_rank_bonus());
        self.state.fishing.rank < LEVIATHAN_MIN_RANK && cap < LEVIATHAN_MIN_RANK
    }

    // Also used throughout a retreat from the Citadel, when the immediate
    // task is to make it back through the previous zone.
    fn storm_goal(&self) -> &'static str {
        if self
            .achievements
            .is_unlocked(AchievementId::TheStormbreaker)
        {
            "Break the storm"
        } else if self.achievements.is_unlocked(AchievementId::StormLeviathan) {
            "Forge Stormbreaker"
        } else if !self.haven.discovered || self.needs_dock() {
            "Prepare for Stormbreaker"
        } else {
            "Land the Storm Leviathan"
        }
    }

    fn storm(&self, e: &mut Entry) -> Option<()> {
        let s = &self.state;
        let rank = s.prestige_rank;
        let (caught, _, forge) = haven::can_forge_stormbreaker(&self.achievements, rank);
        e.note(
            "Storm Citadel",
            "Stormbreaker required",
            "The final guardian cannot fall until this account has forged Stormbreaker.",
        );
        if !self.haven.discovered {
            if rank < HAVEN_MIN_PRESTIGE_RANK {
                self.ranks(e, HAVEN_MIN_PRESTIGE_RANK);
            } else {
                e.road = true;
                e.next(
                    AUTO,
                    "Searching the road for shelter",
                    "A refuge can appear between side trips. It holds the tools to forge the weapon.",
                );
            }
            return Some(());
        }
        let f = &s.fishing;
        if !caught && self.needs_dock() {
            let cap = quest::fishing::get_max_fishing_rank(self.haven.fishing_rank_bonus());
            e.note(
                "Fishing limit",
                format!("Rank {} / {cap}", f.rank),
                "Raise the limit before the hunt. Catches at the limit cannot raise your rank.",
            );
            return self.room(e, HavenRoomId::FishingDock);
        }
        if !caught {
            e.fishing = true;
            let seen = f.leviathan_encounters;
            let fishing = s.active_fishing.is_some();
            let step = if f.rank < LEVIATHAN_MIN_RANK {
                format!("Fishing to rank {LEVIATHAN_MIN_RANK} for legendary sightings")
            } else if seen < LEVIATHAN_REQUIRED_ENCOUNTERS {
                "Fishing for legendary catches to draw it out".into()
            } else {
                "Fishing for a legendary catch to land it".into()
            };
            let action = if fishing {
                step
            } else {
                format!("At the next spot · {step}")
            };
            e.next(
                AUTO,
                action,
                "Fishing starts on its own. Legendary catches can bring sightings. Only landing the Leviathan counts for the forge.",
            );
            e.note(
                "Fishing rank",
                format!("{} / {LEVIATHAN_MIN_RANK}", f.rank),
                "Your rank survives prestige. The hunt begins at the target rank.",
            );
            e.note(
                "Sightings",
                format!("{seen} / {LEVIATHAN_REQUIRED_ENCOUNTERS}"),
                "After the last sighting, another legendary catch can land it. Escapes never count as a catch.",
            );
            e.note(
                "Storm Forge",
                if self.haven.has_storm_forge() {
                    "Built"
                } else {
                    "Unbuilt"
                },
                "You can build the forge while hunting. The weapon needs the catch as well.",
            );
        } else {
            e.note(
                "Storm Leviathan",
                "Landed",
                "The catch belongs to the account. This hero can skip the hunt.",
            );
            if !self.haven.has_storm_forge() {
                return self.room(e, HavenRoomId::StormForge);
            }
            if forge {
                e.next(
                    ACTION,
                    format!("Use the Storm Forge in Haven · P{STORMBREAKER_PRESTIGE_REQUIREMENT}"),
                    "Forging unlocks the victory for every hero. There is nothing to equip.",
                );
            } else {
                self.ranks(e, STORMBREAKER_PRESTIGE_REQUIREMENT);
                e.why = format!("The forge is built. Forging the weapon itself costs P{STORMBREAKER_PRESTIGE_REQUIREMENT}.");
            }
        }
        Some(())
    }

    fn squad(&self, e: &mut Entry, now: UtcTime) {
        let (kind, layer) = crate::deep_view::progression(&self.deep.persistent);
        let team = &self.deep.session;
        let gateway = kind == MissionType::GatewayExpedition;
        let mission = if gateway {
            let days = kind.duration_range_secs().0 / 86400;
            e.note(
                "Gateway",
                format!("{days} days"),
                "A successful expedition clears Layer 30 and opens the Loom.",
            );
            "Gateway Expedition".into()
        } else {
            format!("Layer {layer} breakthrough")
        };
        let why = if gateway {
            "The Gateway Expedition is the final mission on Layer 30."
        } else {
            "A successful breakthrough opens the next layer. Use the Deep’s orders to check your squad and cost."
        };
        let order = team
            .available_missions
            .iter()
            .find(|m| (m.mission_type, m.layer) == (kind, layer));
        if !team.pending_results.is_empty() {
            e.next(
                ACTION,
                "Read the new reports in the Deep",
                "Collect the waiting results to see which order can go next.",
            );
        } else if team.has_any_pending_event() {
            e.next(
                ACTION,
                "Check the active squads in the Deep",
                "A squad has a decision waiting. Review it before sending another team.",
            );
        } else if let Some(seconds) = crate::deep_view::back(&self.deep, kind, layer, now) {
            e.next(
                AUTO,
                format!("{mission} · {} left", format_duration(seconds as f64)),
                why,
            );
        } else if let Some(order) = order {
            if order.marks_cost > team.warband_marks {
                let short = order.marks_cost - team.warband_marks;
                let unit = if short == 1 { "mark" } else { "marks" };
                return e.next(
                    ACTION,
                    format!("Earn {short} more {unit} for the {mission}"),
                    format!(
                        "The squad needs {} marks. Choose a paying order in the Deep first.",
                        order.marks_cost
                    ),
                );
            }
            if team.active_mission_count()
                >= deep::effective_concurrent_missions(
                    self.deep.persistent.guild_rank,
                    self.deep.persistent.deepest_layer_reached,
                ) as usize
            {
                return e.next(
                    AUTO,
                    "Your squads are on expedition",
                    format!("All orders are in use. Next up is the {mission}."),
                );
            }
            match crate::deep_view::squad_wait(&self.deep, now, order) {
                Some(0) => e.next(ACTION, format!("Send a squad · {mission}"), why),
                Some(seconds) => e.next(
                    AUTO,
                    format!("Waiting for a stronger squad · {}", format_duration(seconds as f64)),
                    format!("Check the {mission} again when mercenaries return or recover. Only a full success counts."),
                ),
                None => e.next(
                    ACTION,
                    "Strengthen your squad in the Deep",
                    format!("No available squad can complete the {mission}. Train on easier orders or recruit stronger mercenaries."),
                ),
            }
        } else {
            e.next(
                AUTO,
                format!("Waiting for the {mission} order"),
                "The Deep refreshes its orders automatically.",
            );
        }
    }

    fn weave(&self, e: &mut Entry) -> Option<()> {
        use crate::loom_view::{met, pattern_clock, rate, reading, resource_label};
        let l = &self.loom.persistent;
        let pattern = l
            .patterns
            .get(l.active_pattern)
            .filter(|p| !p.completed && !p.eternal)?;
        let (running, _, clock) = pattern_clock(&self.loom, pattern);
        let mut missing = None;
        for req in pattern.requirements.iter().filter(|r| !r.completed) {
            let name = resource_label(&req.resource);
            let current = rate(&self.loom, req.resource);
            if !current.is_finite()
                || !req.required_rate.is_finite()
                || !req.sustained_secs.is_finite()
            {
                return None;
            }
            let left = format_duration((req.sustain_duration_secs - req.sustained_secs).ceil());
            let value = format!("{} per hour", reading(current, req.required_rate));
            if !met(current, req) {
                let gap = req.required_rate - current;
                let short = if gap < 0.01 {
                    "<0.01".into()
                } else {
                    crate::loom_view::quantity(gap)
                };
                missing.get_or_insert((name, short));
            }
            e.note(
                name,
                value,
                format!(
                    "{left} left at the required rate. All unfinished rates must hold together."
                ),
            );
        }
        let title = match pattern.name.as_str() {
            "First Thread" => "the First Thread",
            "First Weave" => "the First Weave",
            name => name,
        };
        if running {
            e.next(
                AUTO,
                format!("Weaving {title}"),
                format!("{clock}. Keep every required rate up together. Falling short pauses unfinished timers without losing time earned."),
            );
        } else {
            let (name, short) = missing?;
            e.next(
                ACTION,
                format!("The Loom needs more {name}"),
                format!("Raise {name} production by {short}/h to weave {title}. All unfinished rates must hold together."),
            );
        }
        Some(())
    }

    // The next purchase and its arithmetic only. Never run ascend on a copy.
    fn ascend_step(&self, e: &mut Entry, reserve: u64, now: UtcTime) -> Option<()> {
        let s = &self.state;
        let rank = s.prestige_rank;
        let level = s.ascension_level + 1;
        let cost = ascension::types::ascension_cost(level);
        let name = format!("Ascension {}", to_roman(level));
        let deepest = self.deep.persistent.deepest_layer_reached;
        let count = self.loom.persistent.completed_pattern_count();
        if let Some(layer) =
            ascension::types::ascension_deep_gate(level).filter(|&gate| deepest < gate)
        {
            e.note(
                &name,
                format!("Layer {deepest} / {layer}"),
                "Break this seal in the Deep to unlock the next Ascension.",
            );
            self.squad(e, now);
        } else if ascension::types::ascension_pattern_gate(level).is_some_and(|gate| count < gate) {
            self.weave(e)?;
        } else if ascension::can_ascend(s.ascension_level, rank, deepest, count) {
            let left = rank - cost;
            let short = reserve.saturating_sub(left);
            let why = if short > 0 {
                format!("{name} costs P{cost}. You would have P{left} left, {short} short of P{reserve}.")
            } else {
                format!("This costs P{cost} and leaves P{left}. You must still hold P{reserve} after ascending.")
            };
            e.next(ACTION, format!("{name} awaits"), &why);
            e.note("After ascending", format!("P{left} / P{reserve}"), why);
        } else {
            self.ranks(e, cost);
            e.why =
                format!("{name} costs P{cost}. You must still hold P{reserve} after ascending.");
        }
        Some(())
    }

    fn woven(
        &self,
        e: &mut Entry,
        patterns: usize,
        level: u32,
        rank: u64,
        now: UtcTime,
    ) -> Option<()> {
        let s = &self.state;
        let l = &self.loom.persistent;
        let count = l.completed_pattern_count();
        if !l.discovered {
            return None;
        }
        e.note(
            "Woven patterns",
            format!("{count} / {patterns}"),
            "The account keeps completed patterns across heroes and prestige.",
        );
        if level > 0 {
            e.note(
                "Ascension",
                format!("{} / {}", to_roman(s.ascension_level), to_roman(level)),
                "The hero must reach this level. Each step costs prestige ranks.",
            );
        }
        e.note(
            "Prestige",
            format!("P{} / P{rank}", s.prestige_rank),
            "This hero must hold enough ranks after spending.",
        );
        if count < patterns {
            self.weave(e)?;
        } else if s.ascension_level < level {
            self.ascend_step(e, rank, now)?;
        } else if s.prestige_rank < rank {
            self.ranks(e, rank);
        }
        Some(())
    }

    fn road(&self, e: &mut Entry) -> Option<()> {
        let s = &self.state;
        let (zone, sub) = get_subzone(
            s.zone_progression.current_zone_id,
            s.zone_progression.current_subzone_id,
        )?;
        let z = &s.zone_progression;
        e.road = true;
        let boss = sub.boss.name;
        let why = if sub.boss.is_zone_boss {
            "This is the final guardian. Defeat it to clear the zone.".to_owned()
        } else {
            let next = zone.subzones.get(sub.id as usize)?;
            let last = zone.subzones.last()?;
            if last.id == next.id {
                format!(
                    "Beat the guardian to enter {}. Its guardian clears the zone.",
                    next.name
                )
            } else {
                format!(
                    "Beat the guardian to enter {}. Only the guardian in {} clears the zone.",
                    next.name, last.name
                )
            }
        };
        let guardian = boss.strip_prefix("The ").unwrap_or(boss);
        let step = if z.fighting_boss {
            format!("Facing the {guardian}")
        } else if z.kills_until_boss() <= 2 {
            format!("The {guardian} draws near")
        } else {
            format!("Exploring {}", sub.name)
        };
        e.next(AUTO, step, why);
        e.note(
            "Local victories",
            format!(
                "{} / {KILLS_FOR_BOSS}",
                if z.fighting_boss {
                    KILLS_FOR_BOSS
                } else {
                    z.kills_in_subzone
                }
            ),
            "Fights run automatically. Defeating enough enemies calls this area's guardian.",
        );
        e.note(
            "Guardian",
            boss,
            "Your hero fights the guardian automatically when it appears.",
        );
        e.note(
            zone.name,
            format!("Area {} of {}", sub.id, zone.subzones.len()),
            sub.description,
        );
        Some(())
    }

    fn crossing_requirements(&self, e: &mut Entry, gate: Frontier, now: UtcTime) -> Option<()> {
        let next = self.state.zone_progression.current_zone_id + 1;
        let rank = get_zone(next)?.prestige_requirement;
        if let Some(region) = fracture(next) {
            let p = &self.deep.persistent;
            if !p.discovered {
                return None;
            }
            if region.start_zone_id() == next || matches!(gate, Frontier::Layer(_)) {
                let layer = region.unlock_layer();
                e.note(
                    "Deep breakthrough",
                    format!("Layer {} / {layer}", p.deepest_layer_reached),
                    "The breakthrough opens this region for the account. Each hero still travels there.",
                );
                if matches!(gate, Frontier::Layer(_)) {
                    self.squad(e, now);
                }
            }
        }
        if let Some(mark) = woven_region(next) {
            self.woven(e, mark.pattern_count(), required_ascension(next), rank, now)?;
        } else if rank > 0 {
            e.note(
                "Hero prestige",
                format!("P{} / P{rank}", self.state.prestige_rank),
                "Hold this rank when the final guardian falls to cross into the next zone.",
            );
            if matches!(gate, Frontier::Rank(_)) {
                self.ranks(e, rank);
            }
        }
        Some(())
    }

    pub(super) fn objective(&self, gate: Frontier, ready: bool, now: UtcTime) -> Option<Value> {
        use Frontier::*;
        let s = &self.state;
        let z = &s.zone_progression;
        let id = s.zone_progression.current_zone_id;
        get_subzone(id, s.zone_progression.current_subzone_id)?;
        let p = &self.deep.persistent;
        let mut e = Entry::default();
        if matches!(gate, Unknown) {
            return None;
        }
        if ready {
            e.goal = "Act I complete".into();
            e.next(
                "Complete",
                "View Departure options in Journey",
                "The ship stays docked. Watching the departure spends nothing, however often you do.",
            );
            e.note(
                "Final zone",
                "Cleared",
                "You can keep playing and revisit Journey at any time.",
            );
        } else if s.vessel_signal_discovered {
            e.goal = "Prepare for Departure".into();
            e.note(
                "Final zone",
                "Cleared",
                "The last victory revealed the ship. It stays docked while you meet the remaining requirements.",
            );
            self.woven(
                &mut e,
                vessel::LAUNCH_REQUIRED_PATTERNS,
                vessel::LAUNCH_REQUIRED_ASCENSION,
                vessel::LAUNCH_PR_COST,
                now,
            )?;
        } else {
            let retreat = z.death_retreat_zone.filter(|&away| away > id);
            let frontier = retreat.unwrap_or(id);
            get_zone(frontier)?;
            e.goal = match frontier {
                FINAL_ZONE_ID => self.storm_goal().into(),
                EXPANSE_ZONE_ID if !p.discovered => "Explore the Expanse".into(),
                LAST_LOOM_ZONE_ID => format!("Clear {}", get_zone(frontier)?.name),
                LAST_FRACTURE_ZONE_ID if !self.loom.persistent.discovered => "Open the Loom".into(),
                _ if matches!(gate, Layer(_))
                    && crate::deep_view::progression(p).0 == MissionType::GatewayExpedition =>
                {
                    "Open the Loom".into()
                }
                _ => destination(frontier + 1)?,
            };
            match gate {
                Storm => self.storm(&mut e)?,
                Regroup => {
                    e.road = true;
                    e.next(
                        AUTO,
                        match get_zone(id)?.name {
                            "Meadow" => "Regaining strength in the Meadow".into(),
                            name => format!("Regaining strength in {name}"),
                        },
                        "After a retreat, the hero fights through the safer zone before returning to the frontier.",
                    );
                    e.note(
                        "Recovery",
                        format!("Boss cycles left · {}", z.frontier_cooldown_cycles),
                        "Each final guardian victory removes one cycle. The next clear after recovery allows passage.",
                    );
                }
                Explore => {
                    let rank = deep::DEEP_MIN_PRESTIGE_RANK;
                    e.note(
                        "Expanse cycle",
                        format!("P{} / P{rank}", s.prestige_rank),
                        "Hold this rank when defeating the final guardian to discover what lies below.",
                    );
                    if s.prestige_rank < rank {
                        self.ranks(&mut e, rank)
                    } else {
                        self.road(&mut e)?;
                        e.why = format!("Finish an Expanse cycle at P{rank} or above to discover what lies below.");
                    }
                }
                Gateway => {
                    if !p.discovered {
                        return None;
                    }
                    self.squad(&mut e, now);
                }
                Layer(_) | Patterns(_) | Rank(_) | Ascend(_) | Road | Saved | Last => {
                    if id != FINAL_ZONE_ID && id != LAST_LOOM_ZONE_ID && !matches!(gate, Saved) {
                        self.crossing_requirements(&mut e, gate, now)?;
                    }
                    if e.step.is_empty() {
                        self.road(&mut e)?;
                        if id == FINAL_ZONE_ID {
                            e.note(
                                "Stormbreaker",
                                "Forged",
                                "The account has forged the weapon. Defeat the final guardian here to break the storm.",
                            );
                        }
                    }
                }
                Unknown => return None,
            }
        }
        let detour = match (&s.active_fishing, &s.active_dungeon) {
            (Some(fish), _) if e.road => Some(format!("Fishing at {}", fish.spot_name)),
            (_, Some(dungeon)) if e.road || e.fishing => {
                Some(format!("Exploring the {}", dungeon_name(dungeon)))
            }
            _ => None,
        };
        if let Some(activity) = detour {
            let step = std::mem::take(&mut e.step);
            let why = std::mem::take(&mut e.why);
            e.note("After the detour", &step, why);
            e.next(
                AUTO,
                activity,
                format!("Your hero returns to the road automatically. Up next · {step}"),
            );
        }
        (!e.step.is_empty()).then(|| e.view())
    }
}

pub(super) fn fracture(zone: u32) -> Option<FractureRegion> {
    (1..=deep::GATEWAY_LAYER)
        .filter_map(FractureRegion::from_layer)
        .find(|r| (r.start_zone_id()..=r.end_zone_id()).contains(&zone))
}

pub(super) fn woven_region(zone: u32) -> Option<PatternMilestone> {
    (1..=vessel::LAUNCH_REQUIRED_PATTERNS)
        .filter_map(PatternMilestone::from_count)
        .find(|m| (m.start_zone_id()..=m.end_zone_id()).contains(&zone))
}

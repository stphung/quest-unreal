//! Read-only projections of the small Act I overlays. The existing event
//! queue, modal priority, key handlers and save paths stay in Quest.
use super::Session;
use quest::{
    achievements::{get_achievement_def, get_title_text, AchievementId},
    ascension::{
        ascension_combat_multiplier, can_ascend,
        types::MAX_ASCENSION_LEVEL,
        types::{ascension_cost, ascension_deep_gate, ascension_pattern_gate},
    },
    character::prestige::{can_prestige, get_next_prestige_tier, get_prestige_tier},
    core::{constants::ATTRIBUTE_CAP_PER_PRESTIGE, offline::OfflineReport},
    input::GameOverlay,
    loom::PatternMilestone,
    power_cores::{get_power_core_def, ALL_POWER_CORES},
    ui::game_common::format_number_short,
    utils::format::format_number,
    zones::{get_zone, FractureRegion},
    HavenBonusType,
};
use serde_json::{json, Value};

include!(concat!(env!("OUT_DIR"), "/decision_ui.rs"));

const GOLD: u32 = 0xffcf75;
const TEAL: u32 = 0x63d9ad;
const ICE: u32 = 0x77daf5;
const ROSE: u32 = 0xff8d76;
const VIOLET: u32 = 0xd2a1ff;
const IVORY: u32 = 0xe4edf5;

fn hint(key: &str, label: &str, enabled: bool) -> Value {
    json!({"key":key,"label":label,"enabled":enabled})
}

fn line(label: &str, value: impl ToString, color: u32) -> Value {
    json!({"label":label,"value":value.to_string(),"color":color})
}

// IDs are stable strings for art lookup. The row name and all player-facing
// text can change without reassigning a region, achievement or challenge.
fn card(mode: &str, title: &str, sub: &str, color: u32) -> Value {
    json!({
        "mode":mode,"id":mode,"title":title,"sub":sub,"color":color,"available":true,
        "body":"","tip":"","badge":"","fill":-1.0,"stats":[],"lines":[],"rows":[],
        "hints":[hint("Enter / Esc","Dismiss",true)]
    })
}

/// A card of our own in front of Quest's, for a squad that waits with news.
pub(super) fn word_from_below(id: &str, place: &str, layer: u32) -> Value {
    let mut d = card(
        "DeepDiscovery",
        "The hoist is coming up",
        "Word from the Deep",
        VIOLET,
    );
    d["id"] = json!(id);
    d["badge"] = json!(format!("Deep layer {layer}"));
    d["body"] = json!(format!(
        "Your squad is back from {place}. The lamps along the root burn brighter than they did this morning, and nobody at the camp will say why."
    ));
    d["tip"] = json!("Go down and see it for yourself.");
    d["hints"] = json!([hint("Enter", "Go down", true), hint("Esc", "Later", true)]);
    // Unreal adds these empty again. An empty list has no shape to agree on.
    for list in ["stats", "lines", "rows"] {
        d.as_object_mut().unwrap().remove(list);
    }
    d
}

fn discovery(
    mode: &str,
    title: &str,
    body: &str,
    key: &str,
    destination: &str,
    color: u32,
) -> Value {
    let mut d = card(mode, title, "New system unlocked", color);
    d["body"] = json!(body);
    d["hints"] = json!([
        hint(key, &format!("Visit {destination}"), true),
        hint("Enter / Esc", "Dismiss", true)
    ]);
    d["visitKey"] = json!(key);
    d
}

// Core and Loom income can raise PR with either prestige dialog open.
// Always check Quest's current eligibility rather than the level on entry.
pub(super) fn prestige_warning(state: &quest::GameState) -> Option<String> {
    (!can_prestige(state)).then(|| {
        let next = get_next_prestige_tier(state.prestige_rank);
        format!(
            "You are now P{}. Reach level {} to prestige to P{}.",
            format_number(state.prestige_rank),
            format_number(next.required_level),
            format_number(next.rank)
        )
    })
}

fn prestige(s: &Session) -> Value {
    let current = get_prestige_tier(s.state.prestige_rank);
    let next = get_next_prestige_tier(s.state.prestige_rank);
    let cap = s.state.get_attribute_cap();
    let has_vault = s.haven.vault_tier() > 0;
    let warning = prestige_warning(&s.state);
    let eligible = warning.is_none();
    let mut d = card(
        "PrestigeConfirm",
        "Confirm prestige",
        &s.state.character_name,
        GOLD,
    );
    d["id"] = json!(next.rank.to_string());
    d["badge"] = json!(format!(
        "P{} → P{}",
        format_number(current.rank),
        format_number(next.rank)
    ));
    d["available"] = json!(eligible);
    d["stats"] = json!([
        line(
            "Prestige",
            format!("{} → {}", current.name, next.name),
            GOLD
        ),
        line(
            "XP multiplier",
            format!("×{:.2} → ×{:.2}", current.multiplier, next.multiplier),
            ICE
        ),
        line(
            "Attribute cap",
            format!(
                "{} → {}",
                format_number(cap),
                format_number(cap.saturating_add(ATTRIBUTE_CAP_PER_PRESTIGE))
            ),
            TEAL
        )
    ]);
    let action = if has_vault {
        let slots = s.haven.get_bonus(HavenBonusType::VaultSlots) as usize;
        d["vaultSlots"] = json!(slots);
        d["body"]=json!("Prestige resets your level, XP, attributes and dungeon progress. Equipped items outside the Haven Vault will be lost.");
        d["tip"] = json!(format!(
            "Choose up to {slots} {} to keep in the next step.",
            if slots == 1 { "item" } else { "items" }
        ));
        "Choose items"
    } else {
        d["vaultSlots"] = json!(0);
        d["body"]=json!("Prestige resets your level, XP, attributes and dungeon progress. All equipped items will be lost.");
        "Prestige"
    };
    if let Some(warning) = warning {
        d["title"] = json!("Prestige rank increased");
        d["badge"] = json!(format!("Now P{}", format_number(current.rank)));
        d["body"] = json!(warning);
        d["color"] = json!(ROSE);
        d["tip"] = json!("Return to the field to reach the new level requirement.");
        d["hints"] = json!([hint("N / Esc", "Cancel", true)]);
    } else {
        d["hints"] = json!([hint("Y", action, true), hint("N / Esc", "Cancel", true)]);
    }
    d
}

fn gate(label: &str, have: impl ToString, need: impl ToString, met: bool) -> Value {
    let (have, need) = (have.to_string(), need.to_string());
    let mut gate = line(
        label,
        format!("{have} / {need}"),
        if met { TEAL } else { ROSE },
    );
    gate["met"] = json!(met);
    gate["have"] = json!(have);
    gate["need"] = json!(need);
    gate
}

fn ascend(s: &Session) -> Value {
    let level = s.state.ascension_level;
    let current = ascension_combat_multiplier(level);
    let mut d = card(
        "AscensionConfirm",
        "Ascension",
        &s.state.character_name,
        GOLD,
    );
    d["id"] = json!(level.to_string());
    d["level"] = json!(level);
    d["max"] = json!(MAX_ASCENSION_LEVEL);
    d["fill"] = json!(level as f64 / MAX_ASCENSION_LEVEL as f64);
    let summary = if level == 0 {
        "Not yet Ascended".into()
    } else {
        format!("Ascension {}", to_roman(level))
    };
    d["badge"] = json!(summary);
    if level >= MAX_ASCENSION_LEVEL {
        d["body"] = json!("Maximum Ascension reached.");
        d["stats"] = json!([line("Power", format!("×{current:.1}"), ICE)]);
        d["available"] = json!(false);
        d["hints"] = json!([hint("Esc", "Close", true)]);
        return d;
    }
    let next = level + 1;
    let cost = ascension_cost(next);
    let rank = s.state.prestige_rank;
    let deepest = s.deep.persistent.deepest_layer_reached;
    let patterns = s.loom.persistent.completed_pattern_count();
    let eligible = can_ascend(level, rank, deepest, patterns);
    d["cost"] = json!(cost);
    d["available"] = json!(eligible);
    d["stats"] = json!([
        line("Next", format!("Ascension {}", to_roman(next)), GOLD),
        line(
            "Power",
            format!("×{current:.1} → ×{:.1}", ascension_combat_multiplier(next)),
            ICE
        ),
        line(
            "Cost",
            format!("{cost} PR"),
            if rank >= cost { GOLD } else { ROSE }
        )
    ]);
    let mut gates = vec![gate("Prestige ranks", rank, cost, rank >= cost)];
    if let Some(need) = ascension_deep_gate(next) {
        gates.push(gate("Deep layer", deepest, need, deepest >= need));
    }
    if let Some(need) = ascension_pattern_gate(next) {
        gates.push(gate("Woven Patterns", patterns, need, patterns >= need));
    }
    if gates.len() == 1 {
        d["body"] = json!("Only Prestige Ranks are required.");
    }
    d["lines"] = json!(gates);
    d["tip"] = json!("Ascension survives prestige.");
    if eligible {
        let left = rank - cost;
        if let Some(need) = s.ascension_reserve().filter(|&need| left < need) {
            d["tip"] = json!(format!(
                "P{left} would remain, {} short of P{need} for your main quest.",
                need - left
            ));
        }
    }
    d["hints"] = json!([
        hint("Y", "Ascend", eligible),
        hint("N / Esc", "Cancel", true)
    ]);
    d
}

fn offline(r: &OfflineReport) -> Value {
    let hours = r.elapsed_seconds / 3600;
    let minutes = (r.elapsed_seconds % 3600) / 60;
    let elapsed = if hours > 0 {
        format!("{hours}h {minutes}m")
    } else {
        format!("{minutes}m")
    };
    let mut d = card(
        "OfflineWelcome",
        "Your quest continues",
        "Welcome back",
        GOLD,
    );
    d["badge"] = json!(format!("Away for {elapsed}"));
    let mut stats = vec![line("XP gained", format_number_short(r.xp_gained), ICE)];
    if r.level_before < r.level_after {
        stats.push(line(
            "Levels",
            format!(
                "+{}  ({} → {})",
                r.level_after - r.level_before,
                r.level_before,
                r.level_after
            ),
            TEAL,
        ));
    }
    if r.power_core_pr > 0 {
        stats.push(line(
            "Power Cores",
            format!("+{} PR", r.power_core_pr),
            GOLD,
        ));
    }
    let mut lines = Vec::new();
    let cap = quest::core::constants::MAX_OFFLINE_SECONDS;
    if r.elapsed_seconds > cap {
        lines.push(line(
            "Offline XP cap",
            format!("{} days", cap / 86400),
            IVORY,
        ));
    }
    if r.haven_bonus_percent > 0.0 {
        lines.push(line(
            "Haven bonus",
            format!("+{:.0}%", r.haven_bonus_percent),
            TEAL,
        ));
    }
    d["stats"] = json!(stats);
    d["lines"] = json!(lines);
    d["xp"] = json!(format_number(r.xp_gained));
    d["hints"] = json!([hint("Any key", "Continue", true)]);
    d
}

fn zones(first: u32, last: u32, color: u32) -> Value {
    (first..=last).map(|id|{
        let name=get_zone(id).map_or("???",|z|z.name);
        json!({"id":id.to_string(),"name":name,"badge":format!("Zone {id}"),"sub":"","color":color})
    }).collect()
}

// Show the newly unlocked tier as Quest does, even when the hero still
// needs to buy an earlier one. Only [U] opens the actual purchase screen.
fn next_ascension(d: &mut Value, level: u32, narrative: &str) {
    let mult = ascension_combat_multiplier(level);
    let cost = ascension_cost(level);
    let name = format!("Ascension {}", to_roman(level));
    d["lines"] = json!([
        line(&name, format!("×{mult:.1} power"), GOLD),
        line("Cost", format!("{cost} PR"), GOLD)
    ]);
    d["tip"] = json!(format!(
        "{narrative} Press U after closing to view Ascension."
    ));
}

fn region(r: FractureRegion, level: u32) -> Value {
    let mut d = card(
        "FractureRegionUnlock",
        r.unlock_headline(),
        "New region unlocked",
        VIOLET,
    );
    d["id"] = json!(r);
    d["badge"] = json!(format!("Deep layer {}", r.unlock_layer()));
    d["body"] = json!(format!(
        "{} {}",
        r.unlock_atmospheric(),
        r.power_core_narrative()
    ));
    if let Some(core) = ALL_POWER_CORES
        .iter()
        .find(|c| c.required_layer == r.unlock_layer())
    {
        d["stats"] = json!([
            line("Power Core", core.name, ICE),
            line("Income", format!("{} PR/day", core.pr_per_day), GOLD)
        ]);
    }
    d["rows"] = zones(r.start_zone_id(), r.end_zone_id(), VIOLET);
    if level < r.ascension_level_unlocked() {
        next_ascension(
            &mut d,
            r.ascension_level_unlocked(),
            r.ascension_narrative(),
        );
    }
    d
}

fn pattern(p: PatternMilestone, level: u32, total: usize) -> Value {
    let mut d = card(
        "PatternMilestoneUnlock",
        p.unlock_headline(),
        "Woven Patterns",
        ICE,
    );
    d["id"] = json!(p);
    let count = p.pattern_count();
    d["badge"] = json!(format!("{count}/{total} Woven Patterns"));
    // The cloth shows the land before the hero can necessarily enter it.
    let first = p.start_zone_id();
    let zone = get_zone(first).expect("each Loom milestone names a zone");
    let tier = quest::zones::access::required_ascension(first);
    let mut gate = format!("P{}", zone.prestige_requirement);
    if tier > 0 {
        gate.push_str(&format!(" and Ascension {}", to_roman(tier)));
    }
    d["body"] = json!(format!(
        "{} Zones {first}–{} require {gate}.",
        p.unlock_atmospheric(),
        p.end_zone_id()
    ));
    d["rows"] = zones(p.start_zone_id(), p.end_zone_id(), ICE);
    if let Some(next) = p.ascension_level_unlocked().filter(|next| *next > level) {
        next_ascension(&mut d, next, p.ascension_narrative());
    }
    if let Some(narrative) = p.wr_pr_narrative() {
        d["body"] = json!(format!(
            "{} {narrative}",
            d["body"].as_str().unwrap_or_default()
        ));
    }
    d
}

fn honors(ids: &[AchievementId]) -> Option<Value> {
    let defs: Vec<_> = ids
        .iter()
        .filter_map(|&id| get_achievement_def(id))
        .collect();
    let first = defs.first()?;
    let points = defs.iter().map(|def| def.points).sum::<u32>();
    let mut d = if defs.len() == 1 {
        let mut d = card(
            "AchievementUnlocked",
            first.name,
            "Achievement unlocked",
            GOLD,
        );
        d["id"] = json!(first.id);
        d["body"] = json!(first.description);
        let mut rewards = vec![];
        if let Some(title) = get_title_text(first.id) {
            rewards.push(line("Title", title, VIOLET));
        }
        if let Some(core) = get_power_core_def(first.id) {
            rewards.push(line(
                "Power Core",
                format!("{}  +{} PR/day", core.name, core.pr_per_day),
                TEAL,
            ));
        }
        d["lines"] = json!(rewards);
        d
    } else {
        let mut d = card(
            "AchievementUnlocked",
            &format!("{} achievements unlocked", defs.len()),
            "Achievements",
            GOLD,
        );
        // Preserve the full batch, even if the renderer shows a summary.
        d["rows"]=defs.iter().map(|def|json!({
            "id":def.id,"name":def.name,"sub":def.description,"badge":format!("+{} pts",def.points),"color":GOLD,
            "category":def.category.name(),"icon":def.icon,"title":get_title_text(def.id).unwrap_or_default()
        })).collect();
        d
    };
    d["count"] = json!(defs.len());
    d["points"] = json!(points);
    d["badge"] = json!(format!("+{points} pts"));
    d["hints"] = json!([
        hint("Enter / Esc / Space", "Continue", true),
        hint("A", "Achievements", true)
    ]);
    Some(d)
}

fn hunt(stage: Option<u8>, lure: bool) -> Option<Value> {
    let (mut d, lure_text) = if let Some(n) = stage {
        let stage = LEVIATHAN_ENCOUNTERS.get(usize::from(n.checked_sub(1)?))?;
        let total = LEVIATHAN_ENCOUNTERS.len();
        let mut d = card("LeviathanEncounter", stage.title, "Storm Leviathan", ICE);
        let blocks = stage.health_bar.chars().count();
        let filled = stage.health_bar.chars().filter(|&c| c == '█').count();
        d["id"] = json!(n.to_string());
        d["level"] = json!(n);
        d["max"] = json!(total);
        d["fill"] = json!(filled as f64 / blocks as f64);
        d["body"] = json!(stage.flavor);
        d["badge"] = json!(format!("{n}/{total}"));
        d["status"] = json!(stage.status);
        d["tip"] = json!(if usize::from(n) < total {
            "“The beast learns. Each escape makes it warier...”"
        } else {
            "“This is your moment. The hunt ends now.”"
        });
        (d, stage.lure_line.trim_start_matches('⚡').trim())
    } else {
        let mut d = card(
            "LeviathanCatchMiss",
            "The beast eludes you",
            "Storm Leviathan",
            ICE,
        );
        d["body"]=json!("The Leviathan surfaces, thrashing against your line... but breaks free at the last moment!");
        (d, "Lure dragged into the abyss")
    };
    d["lure"] = json!(lure);
    if lure {
        d["lines"] = json!([line("Storm Lure", lure_text, ICE)]);
    }
    d["hints"] = json!([hint("Enter", "Continue", true)]);
    Some(d)
}

fn leaving(s: &Session) -> Value {
    let pending = &s.state.challenge_menu.challenges;
    let count = pending.len();
    let mut d = card(
        "QuitConfirm",
        "Unsaved challenges",
        "Leave this adventure?",
        ROSE,
    );
    let noun = if count == 1 {
        "challenge"
    } else {
        "challenges"
    };
    d["body"] = json!(format!("{count} pending {noun} will be lost."));
    d["rows"]=pending.iter().map(|p|json!({
        "id":format!("{:?}",p.challenge_type),"name":p.title,"sub":"","badge":"","color":GOLD
    })).collect();
    d["hints"] = json!([hint("Enter", "Leave", true), hint("Esc", "Stay", true)]);
    d
}

fn report(summary: &str, ready: bool, error: Option<&str>) -> Value {
    let mut d = card("BugReport", "Bug report", "Quest", GOLD);
    d["lines"] = summary
        .lines()
        .map(|text| {
            let (label, value) = text.split_once(": ").unwrap_or(("", text));
            line(label, value, IVORY)
        })
        .collect();
    if let Some(error) = error {
        d["tip"] = json!(format!("Could not copy the save data. {error}"));
    } else if ready {
        d["tip"] =
            json!("Save data copied to your clipboard. Paste it only if you want to share it.");
    } else {
        d["tip"] = json!("The GitHub draft includes this summary. Your save stays on this device.");
    }
    d["hints"] = json!([
        hint("Enter", "Open draft", true),
        hint("C", "Copy save data", true),
        hint("Esc", "Cancel", true)
    ]);
    d
}

pub(super) fn view(s: &Session) -> Option<Value> {
    use GameOverlay::{
        AchievementUnlocked, AscensionConfirm, BrowserLink, BugReport, DeepDiscovery,
        FractureRegionUnlock, HavenDiscovery, LeviathanCatchMiss, LeviathanEncounter,
        LoomDiscovery, OfflineWelcome, PatternMilestoneUnlock, PrestigeConfirm, QuitConfirm,
        SoulforgeDiscovery, StormglassDiscovery,
    };
    let d=match &s.ui.overlay {
        HavenDiscovery=>discovery("HavenDiscovery","You discovered a Haven!",
            "Through the trees, a clearing opens up. Ancient stones hum with quiet power. This place could become a stronghold.",
            "H","the Haven",TEAL),
        SoulforgeDiscovery=>discovery("SoulforgeDiscovery","An ancient Soulforge",
            "Ancient power courses through the forge, ready to enhance all that you wield.",
            "S","the Soulforge",GOLD),
        StormglassDiscovery=>discovery("StormglassDiscovery","Stormglass",
            "Your unwanted gear crystallized into Stormglass! Salvaged gear now generates Stormglass. Spend it at the Stormglass Exchange.",
            "G","the Stormglass Exchange",ICE),
        DeepDiscovery=>discovery("DeepDiscovery","The Deep",
            "A scarred mercenary captain approaches, maps of underground passages in hand. “The Deep goes further than you know.” Send mercenaries on hour-long expeditions. Earn Warband Marks, items, and Prestige Rank fragments. Infrastructure you build here survives prestige.",
            "D","the Deep",VIOLET),
        LoomDiscovery=>discovery("LoomDiscovery","The Loom of Worlds awakens!",
            "A vast pipeline network hums with potential. Six nodes await your command.",
            "L","the Loom",ICE),
        PrestigeConfirm=>prestige(s),
        AscensionConfirm=>ascend(s),
        OfflineWelcome{report:r}=>offline(r),
        FractureRegionUnlock{region:r}=>region(*r,s.state.ascension_level),
        PatternMilestoneUnlock{milestone}=>pattern(*milestone,s.state.ascension_level,PatternMilestone::FinalWeave.pattern_count()),
        AchievementUnlocked{achievements}=>honors(achievements)?,
        LeviathanEncounter{encounter_number,lure_consumed}=>hunt(Some(*encounter_number),*lure_consumed)?,
        LeviathanCatchMiss{lure_consumed}=>hunt(None,*lure_consumed)?,
        QuitConfirm=>leaving(s),
        BrowserLink{url}=>{
            let mut d=card("BrowserLink","Open in your browser","Quest",ICE);
            d["body"]=json!(url);
            if s.ui.profiles.browser_failed {
                d["tip"]=json!("Could not open your browser. Visit the address above.");
            }
            d["hints"]=json!([hint("Enter","Open in browser",true),hint("Esc","Close",true)]);
            d
        }
        BugReport{summary,clipboard_ready,error}=>report(summary,*clipboard_ready,error.as_deref()),
        _=>return None,
    };
    Some(d)
}

#[cfg(test)]
mod tests {
    use super::*;
    use quest::{
        achievements::data::ALL_ACHIEVEMENTS,
        challenges::{create_challenge, ChallengeType},
        fixtures, TickEvent, TickResult,
    };
    use rand::{rngs::StdRng, SeedableRng};
    use std::{collections::BTreeMap, fs, path::Path};
    type Frames = BTreeMap<String, Value>;

    #[test]
    fn prestige_preview_keeps_the_saturated_attribute_cap() {
        let mut s = Session::new();
        s.state.prestige_rank = u64::MAX;
        let cap = format_number(s.state.get_attribute_cap());
        assert_eq!(prestige(&s)["stats"][2]["value"], format!("{cap} → {cap}"));
    }

    // The optional captures below use controlled event payloads and exercise
    // Quest's real queue and key routing. The independently played prestige and
    // ascension decisions are added separately from the campaign recordings.
    fn shot(s: &mut Session, frames: &mut Frames, name: &str, mode: &str) -> Value {
        s.render(vec![]);
        let frame: Value = serde_json::from_slice(s.frame.as_bytes()).unwrap();
        let d = frame["panel"]["decision"].clone();
        assert_eq!(d["mode"], mode, "missing decision for {name}");
        assert!(d["hints"]
            .as_array()
            .unwrap()
            .iter()
            .any(|h| h["enabled"] == true));
        assert!(frames.insert(name.to_string(), frame).is_none());
        d
    }

    fn fixture() -> Session {
        let mut s = Session::new();
        s.state = fixtures::midgame(
            "Rowan",
            s.state.last_save_time,
            &mut StdRng::seed_from_u64(759),
        );
        s
    }

    fn discoveries(frames: &mut Frames) {
        let mut s = fixture();
        s.finish_tick(&mut TickResult {
            // Deliberately unordered. Quest decides precedence.
            events: vec![
                TickEvent::LoomDiscovered,
                TickEvent::SoulforgeDiscovered,
                TickEvent::DeepDiscovered,
                TickEvent::HavenDiscovered,
                TickEvent::StormglassDiscovered,
            ],
            ..Default::default()
        });
        s.haven.discovered = true;
        s.enhancement.discovered = true;
        s.state.stormglass_discovered = true;
        s.deep.persistent.discovered = true;
        quest::loom::complete_discovery(&mut s.loom);
        for (mode, destination) in [
            ("HavenDiscovery", "haven"),
            ("SoulforgeDiscovery", "forge"),
            ("StormglassDiscovery", "exchange"),
            ("DeepDiscovery", "deep"),
            ("LoomDiscovery", "loom"),
        ] {
            let d = shot(&mut s, frames, mode, mode);
            s.input(&format!(
                "Text:{}",
                d["visitKey"].as_str().unwrap().to_lowercase()
            ));
            assert!(s.panel()[destination].is_object(), "{mode}");
            s.input("Escape");
            assert!(view(&s).is_none());
            s.finish_tick(&mut TickResult::default());
        }
        assert!(s.panel().is_null());
    }

    fn leviathan(frames: &mut Frames) {
        let mut s = fixture();
        fixtures::active_fishing_session(&mut s.state);
        let mut previous = f64::INFINITY;
        for (i, expected) in LEVIATHAN_ENCOUNTERS.iter().enumerate() {
            let n = (i + 1) as u8;
            let lure = i % 2 == 1;
            s.finish_tick(&mut TickResult {
                leviathan_encounter: Some(n),
                leviathan_lure_consumed: lure,
                ..Default::default()
            });
            let data = shot(
                &mut s,
                frames,
                &format!("Leviathan{n:02}"),
                "LeviathanEncounter",
            );
            assert_eq!(data["title"], expected.title);
            assert_eq!(data["status"], expected.status);
            assert_eq!(data["lines"].as_array().unwrap().len(), usize::from(lure));
            let bar = data["fill"].as_f64().unwrap();
            assert!(bar <= previous && (0.0..=1.0).contains(&bar));
            previous = bar;
            s.input("Escape");
            assert!(s.ui.blocking(), "Leviathan only closes on Enter");
            s.input("Enter");
            assert!(!s.ui.blocking() && view(&s).is_none());
        }
        for lure in [false, true] {
            s.finish_tick(&mut TickResult {
                leviathan_catch_miss: true,
                leviathan_lure_consumed: lure,
                ..Default::default()
            });
            let d = shot(
                &mut s,
                frames,
                if lure {
                    "LeviathanMissLure"
                } else {
                    "LeviathanMiss"
                },
                "LeviathanCatchMiss",
            );
            assert_eq!(d["lure"], lure);
            s.input("Text: ");
            assert!(s.ui.blocking());
            s.input("Enter");
            assert!(!s.ui.blocking());
        }
    }

    fn regions(frames: &mut Frames) {
        let mut s = fixture();
        let mut ids = vec![];
        for layer in 1..=FractureRegion::OriginWound.unlock_layer() {
            let Some(region) = FractureRegion::from_layer(layer) else {
                continue;
            };
            s.finish_tick(&mut TickResult {
                events: vec![TickEvent::FractureRegionUnlocked {
                    region,
                    message: region.unlock_log_line().into(),
                }],
                ..Default::default()
            });
            let d = shot(
                &mut s,
                frames,
                &format!("{region:?}"),
                "FractureRegionUnlock",
            );
            let core = ALL_POWER_CORES
                .iter()
                .find(|core| core.required_layer == layer)
                .unwrap();
            assert_eq!(d["stats"][0]["value"], core.name);
            assert_eq!(
                d["stats"][1]["value"],
                format!("{} PR/day", core.pr_per_day)
            );
            assert_eq!(
                d["lines"][1]["value"],
                format!("{} PR", ascension_cost(region.ascension_level_unlocked()))
            );
            for row in d["rows"].as_array().unwrap() {
                ids.push(row["id"].as_str().unwrap().parse::<u32>().unwrap());
                assert_ne!(row["name"], "???");
            }
            s.input("Escape");
            assert!(view(&s).is_none());
        }
        for count in 1..=PatternMilestone::FinalWeave.pattern_count() {
            let Some(milestone) = PatternMilestone::from_count(count) else {
                continue;
            };
            s.finish_tick(&mut TickResult {
                events: vec![TickEvent::PatternMilestoneReached {
                    milestone,
                    message: milestone.unlock_log_line().into(),
                }],
                ..Default::default()
            });
            let d = shot(
                &mut s,
                frames,
                &format!("{milestone:?}"),
                "PatternMilestoneUnlock",
            );
            assert_eq!(
                d["lines"].as_array().unwrap().is_empty(),
                milestone.ascension_level_unlocked().is_none()
            );
            if let Some(extra) = milestone.wr_pr_narrative() {
                assert!(d["body"].as_str().unwrap().contains(extra));
            }
            for row in d["rows"].as_array().unwrap() {
                ids.push(row["id"].as_str().unwrap().parse::<u32>().unwrap());
                assert_ne!(row["name"], "???");
            }
            s.input("Enter");
            assert!(view(&s).is_none());
        }
        assert_eq!(
            ids,
            (FractureRegion::RedFault.start_zone_id()..=PatternMilestone::FinalWeave.end_zone_id())
                .collect::<Vec<_>>()
        );
        let capped = MAX_ASCENSION_LEVEL;
        assert_eq!(region(FractureRegion::RedFault, capped)["lines"], json!([]));
        assert_eq!(
            pattern(
                PatternMilestone::FinalWeave,
                capped,
                PatternMilestone::FinalWeave.pattern_count()
            )["lines"],
            json!([])
        );
    }

    #[test]
    fn weaving_a_land_does_not_promise_entry() {
        let total = PatternMilestone::FinalWeave.pattern_count();
        for milestone in (1..=total).filter_map(PatternMilestone::from_count) {
            let zone = milestone.start_zone_id();
            let rank = get_zone(zone).unwrap().prestige_requirement;
            let tier = quest::zones::access::required_ascension(zone);
            for level in [0, MAX_ASCENSION_LEVEL] {
                let d = pattern(milestone, level, total);
                let body = d["body"].as_str().unwrap();
                assert!(body.contains(&format!("P{rank}")), "{body}");
                if tier > 0 {
                    assert!(body.contains(&format!("Ascension {}", to_roman(tier))));
                }
                assert!(!body.contains("now reachable"));
                assert_ne!(d["sub"], "New zones unlocked");
            }
        }
    }

    fn achievements(frames: &mut Frames) {
        let mut s = fixture();
        let first = ALL_POWER_CORES[0].achievement_id;
        s.finish_tick(&mut TickResult {
            achievement_modal_ready: vec![first],
            ..Default::default()
        });
        let d = shot(&mut s, frames, "AchievementCore", "AchievementUnlocked");
        assert_eq!(d["title"], get_achievement_def(first).unwrap().name);
        assert!(d["lines"]
            .as_array()
            .unwrap()
            .iter()
            .any(|r| r["label"] == "Power Core"));
        // Queue two more batches behind the blocking panel. They must appear
        // together with all their points, not as one screen per achievement.
        let batch = &ALL_ACHIEVEMENTS[..14];
        for group in batch.chunks(7) {
            s.finish_tick(&mut TickResult {
                achievement_modal_ready: group.iter().map(|def| def.id).collect(),
                ..Default::default()
            });
        }
        s.input("Text:a");
        assert!(s.panel()["achievements"].is_object());
        s.input("Escape");
        s.finish_tick(&mut TickResult::default());
        let many = shot(&mut s, frames, "AchievementBatch", "AchievementUnlocked");
        assert_eq!(many["rows"].as_array().unwrap().len(), batch.len());
        assert_eq!(many["points"], batch.iter().map(|d| d.points).sum::<u32>());
        s.input("Escape");
        s.finish_tick(&mut TickResult::default());
        assert!(s.panel().is_null());
    }

    fn welcome_and_exit(frames: &mut Frames) {
        let mut s = fixture();
        s.haven.discovered = true;
        for key in ["Text:h", "Enter", "Enter", "Escape"] {
            s.input(key);
        }
        assert_eq!(s.haven.room_tier(quest::HavenRoomId::Hearthstone), 1);
        // Let Quest price the full interval (one core cycle and a partial
        // hour), including the Haven bonus and any levels actually earned.
        let core = &ALL_POWER_CORES[0];
        let elapsed = quest::power_cores::fill_duration_secs(core.pr_per_day) + 29 * 60;
        let then = quest::core::clock::UtcTime::now().as_secs() - elapsed;
        s.state.last_save_time = then;
        fixtures::unlock_power_cores(&mut s.achievements, 1, then);
        s.deep
            .persistent
            .power_core_last_granted
            .insert(core.achievement_id, then);
        let mut offline = quest::main_helpers::offline::apply_offline_xp(
            &mut s.state,
            &s.haven,
            &mut s.achievements,
        )
        .unwrap();
        offline.power_core_pr = quest::power_cores::apply_offline_power_cores(
            &mut s.state,
            &mut s.deep,
            &s.achievements,
        );
        let welcome_bonus = format!("+{:.0}%", offline.haven_bonus_percent);
        let experience = format_number(offline.xp_gained);
        s.ui.overlay = GameOverlay::OfflineWelcome { report: offline };
        let d = shot(&mut s, frames, "Offline", "OfflineWelcome");
        assert_eq!(d["xp"], experience);
        assert_eq!(
            d["stats"].as_array().unwrap().last().unwrap()["value"],
            "+1 PR"
        );
        assert_eq!(d["lines"][0]["value"], welcome_bonus);
        s.input("Text:a");
        assert!(s.panel().is_null(), "key should only dismiss the welcome");
        if can_prestige(&s.state) {
            s.input("Text:p");
            assert_eq!(
                shot(&mut s, frames, "PrestigeDirect", "PrestigeConfirm")["vaultSlots"],
                0
            );
            s.input("Text:n");
        }
        s.finish_tick(&mut TickResult {
            achievement_modal_ready: vec![AchievementId::Level100],
            ..Default::default()
        });
        let title = shot(&mut s, frames, "AchievementTitle", "AchievementUnlocked");
        assert_eq!(
            title["lines"][0]["value"],
            get_title_text(AchievementId::Level100).unwrap()
        );
        s.input("Enter");
        s.input("Text:w");
        let help = shot(&mut s, frames, "HelpLink", "BrowserLink");
        assert_eq!(help["body"], quest::core::constants::wiki_url_for_browser());
        s.input("Enter");
        assert!(view(&s).unwrap()["tip"]
            .as_str()
            .unwrap()
            .contains("Could not open"));
        s.input("Escape");
        // Never launch a browser or touch the user's clipboard during tests.
        let report = quest::utils::bug_report::generate_bug_report(
            &s.state,
            &s.haven,
            &s.enhancement,
            &s.achievements,
        );
        s.input("Text:!");
        let preview = shot(&mut s, frames, "ReportPreview", "BugReport");
        assert!(preview["tip"]
            .as_str()
            .unwrap()
            .contains("stays on this device"));
        s.input("Text:c");
        let bug = shot(&mut s, frames, "Report", "BugReport");
        assert_eq!(
            bug["lines"].as_array().unwrap().len(),
            report.summary.lines().count()
        );
        assert!(bug["tip"]
            .as_str()
            .unwrap()
            .contains("Clipboard unavailable"));
        s.input("Escape");
        for (i, kind) in [
            ChallengeType::Chess,
            ChallengeType::ShardFusion,
            ChallengeType::RunicShift,
        ]
        .into_iter()
        .enumerate()
        {
            s.state
                .challenge_menu
                .add_challenge(create_challenge(&kind));
            s.input("Escape");
            let d = shot(&mut s, frames, &format!("Leave{}", i + 1), "QuitConfirm");
            assert_eq!(d["rows"].as_array().unwrap().len(), i + 1);
            assert_eq!(
                d["rows"][i]["name"],
                s.state.challenge_menu.challenges[i].title
            );
            s.input(if i == 0 { "Escape" } else { "Text:n" });
            assert!(s.panel().is_null());
            assert_eq!(s.state.challenge_menu.challenges.len(), i + 1);
        }
    }

    fn pattern_requirement(frames: &mut Frames) {
        let mut s = Session::new();
        s.deep.persistent.discovered = true;
        let target = PatternMilestone::WovenFrontier
            .ascension_level_unlocked()
            .unwrap();
        s.state.ascension_level = target - 1;
        s.state.prestige_rank = ascension_cost(target);
        quest::loom::complete_discovery(&mut s.loom);
        let count = PatternMilestone::ThreadWilds.pattern_count();
        for p in s
            .loom
            .persistent
            .patterns
            .iter_mut()
            .filter(|p| !p.eternal)
            .take(count)
        {
            p.completed = true;
        }
        s.input("Text:u");
        let d = shot(&mut s, frames, "AscensionPattern", "AscensionConfirm");
        assert_eq!(d["available"], false);
        assert_eq!(d["lines"][0]["met"], true);
        assert_eq!(d["lines"][1]["met"], false);
        assert_eq!(d["lines"][1]["have"], count.to_string());
        assert_eq!(
            d["lines"][1]["need"],
            ascension_pattern_gate(target).unwrap().to_string()
        );
    }

    #[test]
    fn original_events_and_key_routing_cover_act_one_prompts() {
        let mut frames = Frames::new();
        discoveries(&mut frames);
        regions(&mut frames);
        leviathan(&mut frames);
        achievements(&mut frames);
        welcome_and_exit(&mut frames);
        pattern_requirement(&mut frames);
        if std::env::var("QUEST_CAPTURE_FIXTURES").as_deref() == Ok("1") {
            let dir = Path::new("../Saved/ArtReview");
            fs::create_dir_all(dir).unwrap();
            if let Ok(raw) = fs::read(dir.join("LatePanels.json")) {
                let late: Frames = serde_json::from_slice(&raw).unwrap();
                frames.extend(
                    late.into_iter()
                        .filter(|(_, v)| v["panel"]["decision"].is_object()),
                );
            }
            eprintln!(
                "Decisions.json captures: {}",
                frames.keys().cloned().collect::<Vec<_>>().join(", ")
            );
            fs::write(
                dir.join("Decisions.json"),
                serde_json::to_vec(&frames).unwrap(),
            )
            .unwrap();
        }
    }

    #[test]
    fn prestige_preview_agrees_with_the_next_input() {
        let mut s = Session::new();
        s.input("Text:p");
        assert!(s.panel().is_null());
        let next = get_next_prestige_tier(s.state.prestige_rank);
        s.state.character_level = u32::try_from(next.required_level).unwrap();
        s.input("Text:p");
        let d = s.panel()["decision"].clone();
        assert_eq!(d["mode"], "PrestigeConfirm");
        assert_eq!(d["vaultSlots"], 0);
        assert_eq!(d["hints"][0]["label"], "Prestige");
        s.input("Text:n");
        assert_eq!(u64::from(s.state.character_level), next.required_level);
        s.input("Text:p");
        s.input("Text:y");
        assert_eq!(s.state.prestige_rank, next.rank);
        assert!(d["stats"][2]["value"]
            .as_str()
            .unwrap()
            .ends_with(&format_number(s.state.get_attribute_cap())));
        s.haven.discovered = true;
        s.haven.rooms.insert(quest::HavenRoomId::Vault, 1);
        s.state.character_level =
            u32::try_from(get_next_prestige_tier(s.state.prestige_rank).required_level).unwrap();
        s.input("Text:p");
        let d = s.panel()["decision"].clone();
        assert_eq!(
            d["vaultSlots"],
            s.haven.get_bonus(HavenBonusType::VaultSlots) as usize
        );
        assert_eq!(d["hints"][0]["label"], "Choose items");
        s.input("Text:y");
        assert!(matches!(s.ui.overlay, GameOverlay::VaultSelection { .. }));
        assert!(view(&s).is_none());
        assert_eq!(s.state.prestige_rank, next.rank);
    }

    #[test]
    fn original_ascension_keys_match_all_deep_and_loom_requirements() {
        let mut s = Session::new();
        // Controlled threshold fixture. No saved character is loaded or saved.
        // The campaign branch tests independently cover earned checkpoints.
        s.deep.persistent.discovered = true;
        quest::loom::complete_discovery(&mut s.loom);
        s.state.prestige_rank = (1..=MAX_ASCENSION_LEVEL).map(ascension_cost).sum();
        for next in 1..=MAX_ASCENSION_LEVEL {
            let rank = s.state.prestige_rank;
            let cost = ascension_cost(next);
            s.input("Text:u");
            if next == 1 {
                // Before the first breakthrough Quest itself hides this dialog.
                assert!(s.panel().is_null());
            } else {
                let d = s.panel()["decision"].clone();
                assert_eq!(d["available"], false);
                assert_eq!(d["lines"][1]["met"], false);
                s.input("Text:y");
                assert_eq!(s.state.prestige_rank, rank);
                assert_eq!(s.state.ascension_level, next - 1);
                s.input("Escape");
            }
            if let Some(layer) = ascension_deep_gate(next) {
                s.deep.persistent.deepest_layer_reached = layer;
            }
            if let Some(target) = ascension_pattern_gate(next) {
                for p in s
                    .loom
                    .persistent
                    .patterns
                    .iter_mut()
                    .filter(|p| !p.eternal)
                    .take(target)
                {
                    p.completed = true;
                }
            }
            s.input("Text:u");
            let d = s.panel()["decision"].clone();
            assert_eq!(d["level"], next - 1);
            assert_eq!(d["cost"], cost);
            assert_eq!(d["available"], true);
            assert_eq!(d["lines"][1]["met"], true);
            assert_eq!(d["hints"][0]["enabled"], true);
            s.input("Text:n");
            assert_eq!(s.state.prestige_rank, rank);
            s.input("Text:u");
            s.input("Text:y");
            assert_eq!(s.state.prestige_rank, rank - cost);
            assert_eq!(s.state.ascension_level, next);
        }
        s.input("Text:u");
        let max = s.panel()["decision"].clone();
        assert_eq!(max["available"], false);
        assert_eq!(max["hints"][0]["key"], "Esc");
        s.input("Text:y");
        assert_eq!(s.state.ascension_level, MAX_ASCENSION_LEVEL);
    }

    #[test]
    fn surge_summary_has_input_priority_over_a_queued_achievement() {
        let mut s = fixture();
        s.state.stormglass = quest::stormglass::types::CHRONO_SURGE_OPTIONS[0].1;
        for key in ["Text:g", "Down", "Enter", "Enter"] {
            s.input(key);
        }
        assert_eq!(s.panel()["exchange"]["phase"], "Surge");
        s.input("Escape");
        assert_eq!(s.panel()["exchange"]["phase"], "Summary");
        let award = ALL_ACHIEVEMENTS[0].id;
        s.finish_tick(&mut TickResult {
            achievement_modal_ready: vec![award],
            ..Default::default()
        });
        assert!(matches!(
            s.ui.overlay,
            GameOverlay::AchievementUnlocked { .. }
        ));
        let p = s.panel();
        assert_eq!(p["exchange"]["phase"], "Summary");
        assert!(p.get("decision").is_none());
        s.input("Enter");
        assert_eq!(s.panel()["decision"]["id"], json!(award));
        s.input("Enter");
        assert!(s.panel().is_null());
    }

    #[test]
    fn the_terminals_signal_and_whispers_stay_silent() {
        let mut s = Session::new();
        s.finish_tick(&mut TickResult {
            events: vec![
                TickEvent::VesselSignalDiscovered,
                TickEvent::VesselWhisper {
                    message: quest::vessel::whisper_message(1),
                },
            ],
            ..Default::default()
        });
        assert!(s.panel().is_null());
        assert!(view(&s).is_none());
        assert!(s.state.ticker.visible_entries(120).is_empty());
    }
}

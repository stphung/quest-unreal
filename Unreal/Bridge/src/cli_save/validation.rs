//! Validate with Quest's own schema, including its defaults and aliases for
//! older saves. Reject out-of-range indices before any live game sees them.
use super::shared_name;
use quest::{
    character::{
        manager::{sanitize_name, validate_name},
        name_validation::RESERVED_NAMES,
    },
    chrono::{DateTime, Duration, Utc},
    core::constants,
    deep::{DeepState, GuildRank},
    loom::{LoomState, NodeId},
    zones::{get_subzone, get_zone},
};
use serde_json::{json, Value};

const DAMAGED: &str = "The save is incomplete or damaged.";
const NEWER: &str = "This save needs a newer version of Quest.";

pub(super) struct Hero {
    pub id: String,
    pub filename: String,
    pub saved: i64,
    pub summary: Value,
}

fn valid_dungeon(d: &quest::Dungeon) -> bool {
    let n = d.size.grid_size();
    get_zone(d.zone_id).is_some()
        && d.grid.len() == n
        && d.grid.iter().enumerate().all(|(y, row)| {
            row.len() == n
                && row
                    .iter()
                    .enumerate()
                    .all(|(x, room)| room.as_ref().is_none_or(|r| r.position == (x, y)))
        })
        && [d.player_position, d.entrance_position, d.boss_position]
            .iter()
            .all(|&(x, y)| d.get_room(x, y).is_some())
}

// Quest can reserve a name that a hero already has. That hero keeps it here
// and still plays, unless its file is one that this game shares. Quest itself
// refuses the name for a new hero or a rename.
fn playable(name: &str) -> bool {
    let plain = name.trim().to_lowercase();
    // The original single-character migration assigned this literal
    // name. Existing heroes may load it even though new names are shorter.
    name == "Imported Character"
        || validate_name(name).is_ok()
        || RESERVED_NAMES.contains(&plain.as_str())
            && shared_name(format!("{plain}.json").as_ref()).is_none()
}

pub(super) fn hero(bytes: &[u8]) -> Result<Option<Hero>, &'static str> {
    let raw: Value = serde_json::from_slice(bytes).map_err(|_| DAMAGED)?;
    if raw.get("character_name").is_none() {
        // Account files (including the separate voyage and colony) have
        // no character_name. A partial character should still be flagged.
        if raw.get("character_level").is_some() || raw.get("character_xp").is_some() {
            return Err(DAMAGED);
        }
        return Ok(None);
    }
    match raw["version"].as_u64() {
        None | Some(0) => return Err(DAMAGED),
        Some(v) if v > u64::from(constants::SAVE_FILE_VERSION) => return Err(NEWER),
        _ => {}
    }
    drop(raw);
    // The portable GameState decoder has the same persistent fields as
    // CharacterSaveData except for the mandatory version checked above.
    let s: quest::GameState = serde_json::from_slice(bytes).map_err(|_| DAMAGED)?;
    if s.vessel_launched
        || s.vessel_arrived
        || s.last_crossing_complete
        || s.vessel_transition_played
    {
        return Err("Act II heroes cannot be imported yet.");
    }
    let name = &s.character_name;
    let stem = sanitize_name(name);
    if !playable(name)
        || name.chars().any(char::is_control)
        || stem.is_empty()
        || s.character_id.trim().is_empty()
        || s.character_id.chars().any(char::is_control)
    {
        return Err("The hero name or ID is invalid or conflicts with shared progress.");
    }
    let z = &s.zone_progression;
    let sigils = &s.storm_sigils;
    // The next prestige tier and attribute cap are calculated immediately
    // by the UI. Guard their integer operations without changing the values.
    let next_rank = s.prestige_rank.saturating_add(1);
    if s.character_level == 0
        || s.character_level == u32::MAX
        || s.character_xp
            .checked_add(quest::core::xp::xp_for_next_level(s.character_level))
            .is_none()
        || next_rank
            .saturating_sub(constants::PRESTIGE_HIGH_RANK_THRESHOLD)
            .checked_mul(constants::PRESTIGE_HIGH_RANK_LEVEL_STEP)
            .and_then(|n| n.checked_add(constants::PRESTIGE_HIGH_RANK_BASE_LEVEL))
            .is_none()
        || s.prestige_rank
            .checked_mul(constants::ATTRIBUTE_CAP_PER_PRESTIGE)
            .and_then(|n| n.checked_add(constants::BASE_ATTRIBUTE_CAP))
            .is_none()
        || s.ascension_level > quest::ascension::types::MAX_ASCENSION_LEVEL
        || s.fishing.rank > constants::MAX_FISHING_RANK
        || get_subzone(z.current_zone_id, z.current_subzone_id).is_none()
        || sigils.sigils.len() != quest::stormglass::sigils::MAX_SIGIL_SLOTS
        || usize::from(sigils.slots_unlocked) > sigils.sigils.len()
        || DateTime::from_timestamp(s.last_save_time, 0).is_none()
        || s.active_dungeon.as_ref().is_some_and(|d| !valid_dungeon(d))
    {
        return Err(DAMAGED);
    }
    Ok(Some(Hero {
        id: s.character_id,
        filename: format!("{stem}.json"),
        saved: s.last_save_time,
        summary: json!({"name":name,"level":s.character_level,"rank":s.prestige_rank,
            "ascension":s.ascension_level,"time":s.play_time_seconds}),
    }))
}

// The original legacy injury deserializer adds six hours per remaining
// mission to Utc::now(). Check for chrono overflow before invoking it.
fn safe_dates(raw: &Value) -> bool {
    match raw {
        Value::Object(obj) => {
            if let Some(count) = obj.get("missions_remaining").and_then(Value::as_u64) {
                if i64::try_from(count)
                    .ok()
                    .and_then(|n| n.checked_mul(6))
                    .and_then(Duration::try_hours)
                    .and_then(|dt| Utc::now().checked_add_signed(dt))
                    .is_none()
                {
                    return false;
                }
            }
            obj.values().all(safe_dates)
        }
        Value::Array(values) => values.iter().all(safe_dates),
        _ => true,
    }
}

fn valid_deep(raw: &Value, bytes: &[u8]) -> Result<(), &'static str> {
    if !safe_dates(raw) {
        return Err(DAMAGED);
    }
    let deep: DeepState = serde_json::from_slice(bytes).map_err(|_| DAMAGED)?;
    let p = &deep.persistent;
    let run = &deep.session;
    // Resolving a mission can grow layers to its saved target index. Bound
    // that implied allocation too, even if the actual JSON is tiny.
    let layer_limit = super::FILE_LIMIT as usize / std::mem::size_of::<quest::deep::LayerRecord>();
    let layer_ok = |layer: u32| (1..=layer_limit).contains(&(layer as usize));
    if !(GuildRank::MIN.0..=GuildRank::MAX.0).contains(&p.guild_rank.0)
        // sync_account_zone_unlocks iterates up to this saved upper bound.
        || p.fracture_zone_cap > constants::LAST_FRACTURE_ZONE_ID
        || p.deepest_layer_reached as usize >= layer_limit
        || run.recruit_pool.candidates.len() != run.recruit_pool.recruit_costs.len()
        || p.layers
            .iter()
            .enumerate()
            .any(|(i, l)| l.index as usize != i + 1)
        || raw["prestige"]["roster"]
            .as_array()
            .is_none_or(|entries| entries.len() != run.roster.len())
        || run
            .active_missions
            .iter()
            .chain(&run.pending_results)
            .any(|m| {
                !layer_ok(m.layer)
                    || m.pending_event_index > m.events.len()
                    || m.events.iter().any(|e| {
                        e.auto_resolve_choice >= e.choices.len()
                            || e.resolved_choice.is_some_and(|i| i >= e.choices.len())
                    })
            })
        || run.pending_results.iter().any(|m| m.result.is_none())
        || run.available_missions.iter().any(|m| !layer_ok(m.layer))
    {
        return Err(DAMAGED);
    }
    Ok(())
}

fn loom(bytes: &[u8]) -> Result<Option<&'static str>, &'static str> {
    let loom: LoomState = serde_json::from_slice(bytes).map_err(|_| DAMAGED)?;
    let p = loom.persistent;
    let supported = quest::loom::types::LOOM_SAVE_VERSION;
    if p.version < supported {
        // Match the original load_loom_from_path policy. Never rewrite the
        // older file during import or imply that its patterns will resume.
        return Ok(Some(
            "Quest resets legacy Loom progress when this account opens.",
        ));
    }
    if p.version > supported {
        return Err(NEWER);
    }
    if p.nodes.len() != NodeId::ALL.len()
        || p.shuttles.len() > quest::loom::MAX_SHUTTLES
        || p.nodes
            .iter()
            .zip(NodeId::ALL)
            .any(|(node, id)| node.id != id || node.level > quest::loom::MAX_NODE_LEVEL)
    {
        return Err(DAMAGED);
    }
    Ok(None)
}

pub(super) fn shared(filename: &str, bytes: &[u8]) -> Result<Option<&'static str>, &'static str> {
    let raw: Value = serde_json::from_slice(bytes).map_err(|_| DAMAGED)?;
    if !raw.is_object() || raw.get("character_name").is_some() {
        return Err(DAMAGED);
    }
    match filename {
        "achievements.json" => {
            serde_json::from_slice::<quest::Achievements>(bytes).map_err(|_| DAMAGED)?;
        }
        "haven.json" => {
            let h: quest::Haven = serde_json::from_slice(bytes).map_err(|_| DAMAGED)?;
            if h.rooms
                .iter()
                .any(|(room, &tier)| usize::from(tier) > room.bonus().values.len())
            {
                return Err(DAMAGED);
            }
        }
        "enhancement.json" => {
            let e: quest::EnhancementProgress =
                serde_json::from_slice(bytes).map_err(|_| DAMAGED)?;
            if e.levels
                .iter()
                .any(|&level| level > quest::enhancement::MAX_ENHANCEMENT_LEVEL)
            {
                return Err(DAMAGED);
            }
        }
        "deep.json" => valid_deep(&raw, bytes)?,
        "loom.json" => return loom(bytes),
        _ => return Err(DAMAGED),
    }
    Ok(None)
}

//! One in-memory Quest session per Unreal world. Only UTF-8 JSON crosses the ABI.
use quest::{
    character::{get_adventurer_rank, get_next_prestige_tier, AttributeType},
    core::{
        tick::game_tick_with_spawn_rng, tick_context::TickContext, xp_for_next_level,
        KILLS_FOR_BOSS,
    },
    deep::DeepState,
    loom::LoomState,
    zones::get_subzone,
    Achievements, EnhancementProgress,
    EquipmentSlot::*,
    GameState, Haven, TickEvent,
};
use rand::{rngs::StdRng, SeedableRng};
use serde_json::json;
use std::ffi::{c_char, CString};

// Use a repeatable opening for art reviews. Spawns draw from a separate stream.
const PREVIEW_SEED: u64 = 42;

pub struct Session {
    state: GameState,
    tick: u32,
    haven: Haven,
    enhancement: EnhancementProgress,
    deep: DeepState,
    achievements: Achievements,
    loom: LoomState,
    rng: StdRng,
    spawns: StdRng,
    frame: CString,
}

impl Session {
    fn new() -> Self {
        Self {
            state: GameState::new("Rowan".into(), 0),
            tick: 0,
            haven: Haven::new(),
            enhancement: EnhancementProgress::new(),
            deep: DeepState::default(),
            achievements: Achievements::default(),
            loom: LoomState::default(),
            rng: StdRng::seed_from_u64(PREVIEW_SEED),
            spawns: StdRng::seed_from_u64(1),
            frame: CString::default(),
        }
    }

    fn step(&mut self) {
        if self.state.current_subzone_id() != 1 {
            return;
        }
        let first = self.frame.is_empty();
        let result = game_tick_with_spawn_rng(
            &mut TickContext {
                state: &mut self.state,
                tick_counter: &mut self.tick,
                haven: &mut self.haven,
                enhancement: &mut self.enhancement,
                deep: &mut self.deep,
                achievements: &mut self.achievements,
                loom: &mut self.loom,
                debug_mode: false,
            },
            &mut self.rng,
            &mut self.spawns,
        );
        let s = &mut self.state;
        if first {
            // Fix only the first cosmetic roll for screenshot comparisons.
            if let Some(e) = s.combat_state.current_enemy.as_mut() {
                e.name = "Meadow Beetle".into();
            }
        }
        let (mut strike, mut hurt, mut crit, mut award) = (0, 0, false, 0);
        let mut notice = String::new();
        for event in result.events {
            match event {
                TickEvent::PlayerAttack { damage, was_crit } => {
                    strike = damage;
                    crit = was_crit;
                }
                TickEvent::EnemyAttack { damage, .. } => hurt = damage,
                TickEvent::EnemyDefeated { xp_gained, .. }
                | TickEvent::SubzoneBossDefeated { xp_gained, .. } => award = xp_gained,
                TickEvent::PlayerDied => notice = "Fallen   /   Regrouping".into(),
                TickEvent::ItemDropped {
                    item_name,
                    equipped,
                    ..
                } => {
                    notice = format!(
                        "{}   /   {item_name}",
                        if equipped { "Equipped" } else { "Found" }
                    );
                }
                _ => {}
            }
        }

        let c = &s.combat_state;
        let e = c.current_enemy.as_ref();
        let z = &s.zone_progression;
        let (zone, sub) = get_subzone(1, 1).unwrap();
        let stats =
            AttributeType::all().map(|a| format!("{}   {}", a.abbrev(), s.attributes.get(a)));
        let equipment = [Weapon, Armor, Helmet, Gloves, Boots, Amulet, Ring].map(|slot| {
            json!([
                slot.name(),
                s.equipment
                    .get(slot)
                    .as_ref()
                    .map_or("Empty", |i| i.display_name.as_str())
            ])
        });
        let tier = get_next_prestige_tier(s.prestige_rank);
        let frame = json!({
            "hero": s.player_name(), "level": s.player_level(), "xp": s.player_xp(),
            "rank": get_adventurer_rank(s.player_level()), "tier": tier.name, "required": tier.required_level,
            "goal": xp_for_next_level(s.player_level()), "prestige": s.prestige_rank,
            "stats": stats, "equipment": equipment,
            "hp": c.player_current_hp, "maxHP": c.player_max_hp,
            "enemy": e.map_or("", |v| v.name.as_str()),
            "life": e.map_or(0, |v| v.current_hp), "maxLife": e.map_or(0, |v| v.max_hp),
            "boss": z.fighting_boss, "kills": z.kills_in_subzone, "target": KILLS_FOR_BOSS,
            "zone": zone.name, "place": sub.name, "guardian": sub.boss.name,
            "next": zone.subzones[1].name, "cleared": z.current_subzone_id != sub.id,
            "strike": strike, "hurt": hurt, "critical": crit, "reward": award, "notice": notice,
            "activity": if s.is_fishing() { "Fishing" } else if s.is_in_dungeon() { "Exploring" } else { "Recovering" }
        });
        self.frame = CString::new(frame.to_string()).unwrap();
    }
}

#[no_mangle]
pub extern "C" fn quest_start() -> *mut Session {
    Box::into_raw(Box::new(Session::new()))
}

/// # Safety
/// Pass a live handle from quest_start on its owning game thread. Copy the
/// returned string before the next step or before destroying the session.
#[no_mangle]
pub unsafe extern "C" fn quest_step(session: *mut Session) -> *const c_char {
    let session = unsafe { &mut *session };
    session.step();
    session.frame.as_ptr()
}

/// # Safety
/// Call once for each successfully created session after its final step.
#[no_mangle]
pub unsafe extern "C" fn quest_stop(session: *mut Session) {
    unsafe { drop(Box::from_raw(session)) }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn bridge_replays_the_same_opening() {
        use std::ffi::CStr;
        let a = quest_start();
        let b = quest_start();
        // Both handles remain exclusively owned here. Compare the serialized
        // frames before either pointer is invalidated by another step.
        unsafe {
            for t in 1..=1200 {
                let left = CStr::from_ptr(quest_step(a));
                let right = CStr::from_ptr(quest_step(b));
                assert_eq!(left, right, "diverged at tick {t}");
                if t == 1 {
                    let frame: serde_json::Value = serde_json::from_slice(left.to_bytes()).unwrap();
                    assert_eq!(frame["enemy"], "Meadow Beetle");
                    assert_eq!(frame["stats"].as_array().unwrap().len(), 6);
                    assert_eq!(frame["equipment"].as_array().unwrap().len(), 7);
                }
            }
            quest_stop(a);
            quest_stop(b);
        }
    }

    #[test]
    fn run_sunny_fields() {
        let mut session = Session::new();
        let mut boss_seen = false;
        for t in 1..=10000 {
            session.step();
            let s = &session.state;
            assert!(!s.is_fishing() && !s.is_in_dungeon(), "side trip at {t}");
            if t == 1 {
                assert_eq!(s.player_level(), 1);
                assert_eq!(s.player_xp(), 0);
            }
            if s.zone_progression.fighting_boss && s.is_fighting() && !boss_seen {
                assert_eq!(s.zone_progression.kills_in_subzone, KILLS_FOR_BOSS);
                assert_eq!(
                    s.combat_state.current_enemy.as_ref().unwrap().name,
                    "Field Guardian"
                );
                boss_seen = true;
            }
            if s.current_subzone_id() == 2 {
                assert!(boss_seen && s.player_level() > 1);
                let last = session.frame.clone();
                assert!(s.equipment.iter_equipped().next().is_some());
                session.step();
                assert_eq!(last, session.frame);
                return;
            }
        }
        panic!("preview never reached the thicket")
    }
}

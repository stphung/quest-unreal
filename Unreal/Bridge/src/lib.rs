//! One in-memory Quest session per Unreal world. Only UTF-8 JSON crosses the ABI.
#![recursion_limit = "256"]
mod accounts;
mod achievements_view;
#[cfg(test)]
mod ascent;
mod boards;
mod cli_save;
mod combat_view;
#[cfg(test)]
mod contract;
mod controls;
#[cfg(any(test, feature = "playtest"))]
mod debug;
mod decision_view;
mod deep_view;
#[cfg(test)]
mod disk;
mod exchange_view;
mod failure;
mod figures;
mod forge_view;
#[cfg(test)]
mod gallery;
#[cfg(test)]
mod golden;
mod haven_view;
mod journal;
mod loom_view;
mod moments;
#[cfg(test)]
mod playtests;
mod pointer;
mod profiles;
mod receipt;
#[cfg(test)]
mod regression;
#[cfg(test)]
mod upstream;
#[cfg(feature = "viewport-tests")]
mod viewport;
use quest::{
    character::{
        prestige::{get_adventurer_rank, get_next_prestige_tier},
        AttributeType,
    },
    core::{
        tick::game_tick_with_context, tick_context::TickContext, xp::xp_for_next_level,
        KILLS_FOR_BOSS,
    },
    deep::DeepState,
    loom::LoomState,
    zones::get_subzone,
    Achievements, EnhancementProgress,
    EquipmentSlot::*,
    GameState, Haven, TickEvent,
};
use serde_json::json;
use std::ffi::{c_char, CString};
use std::time::{SystemTime, UNIX_EPOCH};

/// The written half of the interface. See contract.rs for its notation.
const FRAME_CONTRACT: &str = include_str!("../frame.contract");

const GEAR_SLOTS: [quest::EquipmentSlot; 7] = [Weapon, Armor, Helmet, Gloves, Boots, Amulet, Ring];

fn dungeon_name(d: &quest::dungeon::types::Dungeon) -> String {
    format!("{:?} Dungeon", d.size)
}

/// The live hero and roster previews use the same slot order and model identities.
fn equipment_view(gear: &quest::items::Equipment) -> [serde_json::Value; 7] {
    GEAR_SLOTS.map(|slot| {
        let item = gear.get(slot).as_ref();
        // Quest stores decorated names. Match the longest type within this slot.
        let model = item.and_then(|i| {
            if let Some(id) = i.god_item_id {
                return Some(quest::god_items::get_god_item_definition(id).name);
            }
            quest::items::names::get_base_name(slot)
                .iter()
                .filter(|name| i.base_name.contains(**name))
                .max_by_key(|name| name.len())
                .copied()
        });
        json!([
            slot.name(),
            item.map_or("Empty", |i| i.display_name.as_str()),
            model.unwrap_or(""),
            item.map(|i| i.rarity.name()).unwrap_or(""),
            item.map(|i| format!(
                "iLv {}   /   Tier {}   /   {} power",
                i.ilvl,
                i.tier,
                i.power()
            ))
            .unwrap_or_default(),
            item.map(|i| i.stat_summary()).unwrap_or_default()
        ])
    })
}

pub struct Session {
    state: GameState,
    tick: u32,
    encounter: u32,
    haven: Haven,
    enhancement: EnhancementProgress,
    deep: DeepState,
    achievements: Achievements,
    loom: LoomState,
    frame: CString,
    encounters: std::collections::VecDeque<(String, bool, bool)>,
    encounter_hero: String,
    ui: controls::Screens,
    moments: moments::Watch,
    library: Option<accounts::Library>,
    /// Set by a panic. The state may be half changed, so never save it.
    broken: bool,
    #[cfg(any(test, feature = "playtest"))]
    debug: debug::Tools,
    #[cfg(feature = "viewport-tests")]
    probe: Option<viewport::Driver>,
}

impl Session {
    fn new() -> Self {
        Self {
            state: GameState::new(
                "Rowan".into(),
                SystemTime::now()
                    .duration_since(UNIX_EPOCH)
                    .unwrap_or_default()
                    .as_secs() as i64,
            ),
            tick: 0,
            encounter: 0,
            haven: Haven::new(),
            enhancement: EnhancementProgress::new(),
            deep: DeepState::default(),
            achievements: Achievements::default(),
            loom: LoomState::default(),
            frame: CString::default(),
            encounters: Default::default(),
            encounter_hero: String::new(),
            ui: controls::Screens::new(),
            moments: moments::Watch::default(),
            library: None,
            broken: false,
            #[cfg(any(test, feature = "playtest"))]
            debug: debug::Tools::default(),
            #[cfg(feature = "viewport-tests")]
            probe: None,
        }
    }

    // The CLI polls all queued keys first, then one elapsed action frame,
    // then checks wall time for suspend. Checking on each key instead
    // allowed a second buffered key to dismiss a brand new wake report.
    fn process_input(&mut self, key: Option<&str>, ms: u64, end_of_poll: bool) {
        self.with_files(|s| {
            if let Some(name) = key {
                s.input(name);
            }
            if end_of_poll {
                if ms > 0 {
                    s.realtime(ms);
                }
                s.resume_from_sleep();
            }
            s.render(Vec::new());
        });
    }

    fn step(&mut self) {
        self.retry_import(std::time::Instant::now());
        #[cfg(any(test, feature = "playtest"))]
        self.clear_popups();
        let events = if self.resume_from_sleep() || self.ui.blocking() || self.advance_surge() {
            Vec::new()
        } else {
            #[cfg(any(test, feature = "playtest"))]
            let events = self.play();
            #[cfg(not(any(test, feature = "playtest")))]
            let events = self.tick_game();
            events
        };
        self.autosave_if_due(std::time::Instant::now());
        self.render(events);
    }

    // The long playtest uses this same step without rasterizing every frame.
    fn tick_game(&mut self) -> Vec<TickEvent> {
        let mut result = game_tick_with_context(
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
            &mut rand::rng(),
        );
        self.finish_tick(&mut result);
        self.forge_tick();
        result.events
    }
    fn render(&mut self, events: Vec<TickEvent>) {
        if self.encounter_hero != self.state.character_id {
            self.encounters.clear();
            self.encounter_hero.clone_from(&self.state.character_id);
        }
        let panel = self.panel();
        let moments = self.moments_view(&events);
        #[cfg(feature = "viewport-tests")]
        if let Some(probe) = &mut self.probe {
            probe.observe(
                self.state.active_minigame.as_ref(),
                &self.ui.overlay,
                &panel,
            );
        }
        let resumed = std::mem::take(&mut self.ui.resumed);
        let s = &self.state;
        let (mut strike, mut hurt, mut crit, mut award) = (0_u64, 0, false, 0);
        let mut hits = Vec::new();
        let mut enemy_swing = false;
        let (mut reflected, mut healed) = (0, 0);
        let mut blocked = String::new();
        let mut notice = String::new();
        let mut progress = String::new();
        // The actual landing uses FishingMessage (upper-case CAUGHT), and the
        // second fish in a double reel can be the last FishCaught in the tick.
        let landed = events
            .iter()
            .any(|event| matches!(event, TickEvent::StormLeviathanCaught));
        // Quest emits the discovery event only alongside the first clear.
        // Show the ordinary conquest once without exposing the next act.
        let first_clear = events
            .iter()
            .any(|event| matches!(event, TickEvent::VesselSignalDiscovered));
        let mut landing_reward = String::new();
        let mut catches = Vec::new();
        let mut drop_rarity: Option<quest::Rarity> = None;
        let mut fallen = false;
        for event in events {
            // The visible notice can be superseded by another event in the
            // same tick. Keep the strongest item even when it was salvaged.
            match &event {
                TickEvent::ItemDropped { rarity, .. }
                | TickEvent::DungeonTreasureFound { rarity, .. } => {
                    drop_rarity = drop_rarity.max(Some(*rarity));
                }
                TickEvent::PlayerDied | TickEvent::PlayerDiedInDungeon => fallen = true,
                _ => {}
            }
            // Recent encounters belong to this session. Keep only the ten rows on screen.
            if let Some(entry) = journal::encounter(&event) {
                self.encounters.push_front(entry);
                self.encounters.truncate(10);
            }
            if let TickEvent::SubzoneBossDefeated { result, .. } = &event {
                use quest::zones::BossDefeatResult::*;
                progress = match result {
                    ZoneCompleteButGated {
                        required_prestige, ..
                    } => format!("Next zone requires P{required_prestige}"),
                    WeaponRequired { weapon_name } => format!("{weapon_name} required"),
                    FrontierBackoff {
                        blocked_zone_id, ..
                    } => format!("Regrouping before Zone {blocked_zone_id}"),
                    StormsEnd => "Storm’s End   /   The Expanse opens".into(),
                    ZoneComplete { old_zone, .. } => format!("{old_zone} cleared"),
                    LoomZoneCycle { zone_id } if first_clear => quest::zones::get_zone(*zone_id)
                        .map(|zone| format!("{} conquered", zone.name))
                        .unwrap_or(progress),
                    _ => progress,
                }
            }
            match event {
                TickEvent::PlayerAttack { damage, was_crit } => {
                    hits.push(json!({"damage":damage,"critical":was_crit}));
                    strike = strike.saturating_add(damage);
                    crit |= was_crit;
                }
                TickEvent::EnemyAttack { damage, .. } => {
                    enemy_swing = true;
                    hurt = damage;
                }
                TickEvent::DamageReflected { damage } => reflected = damage,
                TickEvent::RegenComplete { healed: hp } => healed = hp,
                TickEvent::EnemyDefeated { xp_gained, .. }
                | TickEvent::DungeonBossDefeated { xp_gained, .. }
                | TickEvent::DungeonEliteDefeated { xp_gained, .. }
                | TickEvent::SubzoneBossDefeated { xp_gained, .. } => {
                    self.encounter = self.encounter.wrapping_add(1);
                    award = xp_gained;
                }
                TickEvent::PlayerDied => notice = "Fallen   /   Regrouping".into(),
                TickEvent::PlayerDiedInDungeon => notice = "Fallen   /   Leaving dungeon".into(),
                TickEvent::CombatRetreat { zone_name, .. } => {
                    progress = format!("Retreating to {zone_name}")
                }
                TickEvent::BossEnrage { message } => progress = message,
                TickEvent::PlayerAttackBlocked { weapon_needed } => {
                    progress = format!("Blocked   /   {weapon_needed} required");
                    blocked = weapon_needed;
                }
                TickEvent::FractureRegionUnlocked { message, .. }
                | TickEvent::PatternMilestoneReached { message, .. } => progress = message,
                TickEvent::DungeonTreasureFound { item_name, .. } => {
                    notice = format!("Treasure   /   {item_name}")
                }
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
                TickEvent::FishingMessage { message } if landed && message.contains("CAUGHT") => {
                    if let Some((_, reward)) = message.split_once(']') {
                        landing_reward = reward.to_owned();
                    }
                }
                // The last fish ends the session in the same tick. Double
                // catches and rank ups can also supersede the notice.
                TickEvent::FishCaught {
                    fish_name,
                    rarity,
                    message,
                } => {
                    // Quest also categorizes the "Caught N fish at ..." summary as
                    // FishCaught. Preserve the event, including the terminal's counters,
                    // but only draw a fish for individual catches with a rarity tag.
                    if message.contains(" [") {
                        catches.push(json!([fish_name, rarity.name()]));
                    }
                    notice = message;
                }
                TickEvent::FishingRankUp { message }
                | TickEvent::DungeonRoomEntered { message, .. }
                | TickEvent::FishingItemFound { message, .. } => notice = message,
                TickEvent::DungeonKeyFound => notice = "Dungeon key found".into(),
                TickEvent::DungeonBossUnlocked => notice = "Boss room unlocked".into(),
                TickEvent::DungeonFailed => notice = "Dungeon failed".into(),
                _ => {}
            }
        }

        if !progress.is_empty() {
            notice = progress
        }
        if landed {
            notice = format!(
                "Landed {}!{}",
                quest::fishing::STORM_LEVIATHAN,
                landing_reward
            );
        }
        // Monochrome text on the in-world rail, with the full event retained
        // in the Rust combat log and ticker.
        notice.retain(|c| !matches!(c as u32, 0x1f000..|0xfe0f| 0x2600..=0x27ff));
        let c = &s.combat_state;
        let e = c.current_enemy.as_ref();
        let z = &s.zone_progression;
        let (zone, sub) = get_subzone(
            s.zone_progression.current_zone_id,
            s.zone_progression.current_subzone_id,
        )
        .expect("Rust zone");
        let palette = quest::enemy_sprites::zone_palette(zone.id);
        let (r, g, b) = quest::enemy_sprites::ansi_to_rgb(palette.primary);
        let fish = s.active_fishing.as_ref().map(|f| self.fishing_view(f));
        let dungeon = s.active_dungeon.as_ref().map(|d| {
            use quest::dungeon::types::{RoomState, RoomType};
            let mut rooms = vec![];
            for room in d.grid.iter().flatten().flatten() {
                // The terminal shows the entire maze and the boss, keeping
                // other room contents secret until the player visits them.
                let kind = match (room.state, room.room_type) {
                    (RoomState::Hidden | RoomState::Revealed, ty) if ty != RoomType::Boss => {
                        "Unknown".to_string()
                    }
                    (_, ty) => format!("{ty:?}"),
                };
                rooms.push(json!([
                    room.position.0,
                    room.position.1,
                    format!("{:?}", room.state),
                    kind,
                    room.connections
                ]));
            }
            json!({"name":dungeon_name(d),"rooms":rooms,"size":d.size.grid_size(),
                "cleared":d.rooms_cleared,"count":d.room_count(),"key":d.has_key,"xp":d.xp_earned,
                "room":d.current_room().map(|a|format!("{:?}",a.room_type)).unwrap_or_default(),
                "moving":d.is_traveling,"player":d.player_position,
                "swift":s.cached_god_item_bonuses.dungeon_speed_percent > 0.0})
        });
        let mut actions = vec!["[A] Achievements"];
        if !s.challenge_menu.challenges.is_empty() {
            actions.push("[Tab] Challenges")
        }
        if quest::character::prestige::can_prestige(s) {
            actions.push("[P] Prestige")
        }
        if self.haven.discovered {
            actions.push("[H] Haven")
        }
        if self.enhancement.discovered {
            actions.push("[S] Soulforge")
        }
        if s.stormglass_discovered {
            actions.push("[G] Stormglass")
        }
        if self.deep.persistent.discovered {
            actions.push(self.deep_label());
            if s.ascension_level > 0
                || quest::ascension::types::ascension_deep_gate(s.ascension_level + 1)
                    .is_none_or(|gate| self.deep.persistent.deepest_layer_reached >= gate)
            {
                actions.push("[U] Ascension")
            }
        }
        if self.loom.persistent.discovered {
            actions.push("[L] Loom")
        }
        let stats =
            AttributeType::all().map(|a| format!("{}   {}", a.abbrev(), s.attributes.get(a)));
        let equipment = equipment_view(&s.equipment);
        let tier = get_next_prestige_tier(s.prestige_rank);
        let receipt = receipt::visible(&mut self.ui, s, panel.is_null()).cloned();
        let (last_saved, just_saved) = self.ui.save_badge();
        #[cfg(any(test, feature = "playtest"))]
        let debug = self.debug_view();
        #[cfg(not(any(test, feature = "playtest")))]
        let debug = serde_json::Value::Null;
        let frame = json!({
            "debug":debug,
            "receipt":receipt,
            "moments":moments,
            "lastSaved":last_saved, "justSaved":just_saved, "opponentThinking":boards::thinking(s),
            "tickMs": quest::TICK_INTERVAL_MS, "zoneId": zone.id, "subId": sub.id, "subCount": zone.subzones.len(),
            "figure": self.ui.profiles.figures.of(&s.character_id).name(),
            "hero": s.character_name, "level": s.character_level, "xp": s.character_xp,
            "rank": get_adventurer_rank(s.character_level), "tier": tier.name, "required": tier.required_level,
            "goal": xp_for_next_level(s.character_level), "prestige": s.prestige_rank,
            "stats": stats, "equipment": equipment,"journal":self.journal(),
            "hp": c.player_current_hp, "maxHP": c.player_max_hp,
            "encounter":self.encounter, "enemy": e.map_or("", |v| v.name.as_str()),
            "life": e.map_or(0, |v| v.current_hp), "maxLife": e.map_or(0, |v| v.max_hp),
            "boss": s.is_fighting_subzone_boss(), "kills": z.kills_in_subzone, "target": KILLS_FOR_BOSS,
            "zone": zone.name, "place": sub.name, "guardian": sub.boss.name,
            "next":zone.subzones.get(sub.id as usize).map(|next|next.name).unwrap_or(""),
            "sceneColor":u32::from_be_bytes([0,r,g,b]),"fish":fish,"catches":catches,"dungeon":dungeon,"panel":panel,
            "archetype":e.map(|v|format!("{:?}",quest::enemy_sprites::get_archetype_for_enemy(&v.name,zone.id))).unwrap_or_default(),
            "saveWarning":self.save_warning(),
            "resumed":resumed,"quit":self.ui.quit,"actions":actions.join("     "),"realtime":quest::main_helpers::scene::is_realtime_minigame(s),
            "frameMs":quest::core::constants::REALTIME_FRAME_MS,"description":sub.description,
            "dropRarity": drop_rarity.map_or("", |rarity| rarity.name()), "fallen": fallen,
            "strike": strike, "hurt": hurt, "critical": crit, "reward": award, "notice": notice.trim(), "landed":landed,
            "combat":combat_view::strip(s),
            "swingSeconds":combat_view::interval(s),"enemySwing":enemy_swing,
            "hits":hits,"reflected":reflected,"healed":healed,"blocked":blocked,
            "activity": if s.active_fishing.is_some() { "Fishing" } else if s.active_dungeon.is_some() { "Exploring" } else { "Recovering" }
        });
        #[cfg(test)]
        contract::observe(&frame);
        #[cfg(feature = "viewport-tests")]
        let frame = {
            let mut frame = frame;
            if let Some(key) = self.probe.as_mut().and_then(viewport::Driver::recommend) {
                frame["testInput"] = key;
            }
            frame
        };
        self.frame = CString::new(frame.to_string()).unwrap();
    }
}

/// Unreal compares this with the contract its readers were compiled against,
/// because the library and the game module are built and loaded separately.
#[no_mangle]
pub extern "C" fn quest_contract() -> u64 {
    // FNV-1a. Tools/contract.py writes the same value into the C++ header.
    let bytes = FRAME_CONTRACT.bytes();
    bytes.fold(0xcbf2_9ce4_8422_2325, |hash, byte| {
        (hash ^ u64::from(byte)).wrapping_mul(0x0100_0000_01b3)
    })
}

/// Why the last call on this thread returned null. Empty if none has.
/// Copy the text before the next call.
#[no_mangle]
pub extern "C" fn quest_error() -> *const c_char {
    failure::text()
}

#[no_mangle]
pub extern "C" fn quest_start() -> *mut Session {
    failure::watch();
    let start = || {
        let mut s = Session::new();
        #[cfg(any(test, feature = "playtest"))]
        {
            s.debug = debug::Tools::started();
        }
        // Unit tests exercise the ordinary ABI in isolated folders. The separate
        // viewport library must validate its probe before opening any account.
        #[cfg(feature = "viewport-tests")]
        if !cfg!(test) {
            s.probe = Some(viewport::Driver::isolated()?);
        }
        s.resume()?;
        Some(Box::into_raw(Box::new(s)))
    };
    match failure::catch(start) {
        Some(Some(session)) => session,
        Some(None) => {
            failure::set_if_unknown("Quest could not read an account in the save folder.");
            std::ptr::null_mut()
        }
        None => std::ptr::null_mut(),
    }
}

/// A panic must not cross into C++, where it would abort the whole editor.
/// Report it as a missing frame and leave the last good save alone.
fn guarded(session: &mut Session, call: impl FnOnce(&mut Session)) -> *const c_char {
    if session.broken {
        return std::ptr::null();
    }
    session.broken = failure::catch(|| call(session)).is_none();
    if session.broken {
        return std::ptr::null();
    }
    session.frame.as_ptr()
}

/// # Safety
/// Pass a live handle from quest_start on its owning game thread. Copy the
/// returned string before the next step or before destroying the session.
#[no_mangle]
pub unsafe extern "C" fn quest_step(session: *mut Session) -> *const c_char {
    guarded(unsafe { &mut *session }, |s| s.with_files(Session::step))
}

/// # Safety
/// The caller must pass a live session and a NUL terminated UTF-8 key name.
/// The key is not read, and can be null, when time has passed.
#[no_mangle]
pub unsafe extern "C" fn quest_input(
    session: *mut Session,
    key: *const c_char,
    ms: u64,
) -> *const c_char {
    guarded(unsafe { &mut *session }, |session| {
        if ms > 0 || key.is_null() {
            session.process_input(None, ms, true);
        } else {
            let name = unsafe { std::ffi::CStr::from_ptr(key) }.to_string_lossy();
            session.process_input(Some(&name), 0, true);
        }
    })
}

/// Send one of the viewport's ordered presses. A null key ends the poll,
/// with the elapsed real-time interval if an action game was active.
/// Keep quest_input above for one-shot test and recording clients.
///
/// # Safety
/// A live session on its owning worker. Supply either null or a NUL-terminated
/// UTF-8 key. Copy the returned snapshot before the next call.
#[no_mangle]
pub unsafe extern "C" fn quest_poll(
    session: *mut Session,
    key: *const c_char,
    ms: u64,
) -> *const c_char {
    guarded(unsafe { &mut *session }, |session| {
        if key.is_null() {
            session.process_input(None, ms, true);
        } else {
            let name = unsafe { std::ffi::CStr::from_ptr(key) }.to_string_lossy();
            #[cfg(feature = "viewport-tests")]
            if let Some(probe) = &mut session.probe {
                probe.pressed(&name);
            }
            session.process_input(Some(&name), 0, false);
        }
    })
}

/// # Safety
/// Call once for each successfully created session after its final step.
#[no_mangle]
pub unsafe extern "C" fn quest_stop(session: *mut Session) {
    let mut session = unsafe { Box::from_raw(session) };
    guarded(&mut session, |session| {
        // A confirmed menu exit already completed this save on the session thread.
        if !session.ui.quit {
            session.with_files(Session::save_for_exit);
        }
    });
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn snapshot_matches_live_quest_state() {
        let mut session = Session::new();
        for _ in 0..1500 {
            session.step();
            let s = &session.state;
            let f: serde_json::Value = serde_json::from_slice(session.frame.as_bytes()).unwrap();
            assert_eq!(f["level"], s.character_level);
            assert_eq!(f["xp"], s.character_xp);
            assert_eq!(f["hp"], s.combat_state.player_current_hp);
            assert_eq!(f["kills"], s.zone_progression.kills_in_subzone);
            assert_eq!(
                f["enemy"],
                s.combat_state
                    .current_enemy
                    .as_ref()
                    .map_or("", |e| e.name.as_str())
            );
            for (index, slot) in [Weapon, Armor, Helmet, Gloves, Boots, Amulet, Ring]
                .iter()
                .enumerate()
            {
                let item = s.equipment.get(*slot).as_ref();
                let row = &f["equipment"][index];
                assert_eq!(row[0], slot.name());
                assert_eq!(row[1], item.map_or("Empty", |i| i.display_name.as_str()));
                assert_eq!(row[2].as_str().unwrap().is_empty(), item.is_none());
            }
            assert_eq!(f["zoneId"], s.zone_progression.current_zone_id);
            assert_eq!(f["subId"], s.zone_progression.current_subzone_id);
        }
    }

    #[test]
    fn identical_foes_and_retreats_have_distinct_presentation_events() {
        let mut session = Session::new();
        session.step();
        let enemy = session
            .state
            .combat_state
            .current_enemy
            .as_ref()
            .expect("first encounter")
            .name
            .clone();
        let before = session.encounter;
        let xp = session.state.character_xp;
        // Keep the enemy name and reward constant. Only the real event kind
        // should start a new visual encounter, including zero-XP defeats.
        for n in 1..=2 {
            session.render(vec![TickEvent::EnemyDefeated {
                xp_gained: 0,
                enemy_name: enemy.clone(),
            }]);
            let f: serde_json::Value = serde_json::from_slice(session.frame.as_bytes()).unwrap();
            assert_eq!(f["enemy"], enemy);
            assert_eq!(f["encounter"], before + n);
        }
        session.render(vec![TickEvent::DungeonFailed, TickEvent::PlayerDied]);
        let f: serde_json::Value = serde_json::from_slice(session.frame.as_bytes()).unwrap();
        assert_eq!(f["encounter"], before + 2);
        assert_eq!(f["reward"], 0);
        assert_eq!(session.state.character_xp, xp);
    }

    #[test]
    fn equipment_handles_decorated_names_and_removal() {
        let mut session = Session::new();
        let mut item = quest::items::generation::generate_item_with_rng(
            Weapon,
            quest::Rarity::Rare,
            10,
            &mut rand::rng(),
        );
        item.base_name = "Swift Greatsword of Haste".into();
        session.state.equipment.weapon = Some(item);
        session.step();
        let frame: serde_json::Value = serde_json::from_slice(session.frame.as_bytes()).unwrap();
        assert_eq!(frame["equipment"][0][2], "Greatsword");
        assert_eq!(frame["equipment"][0][3], "Rare");
        session.state.equipment.weapon = None;
        session.step();
        let empty: serde_json::Value = serde_json::from_slice(session.frame.as_bytes()).unwrap();
        assert_eq!(empty["equipment"][0][2], "");
    }
}

//! Native Haven and prestige storage views. Quest's input handler alone builds
//! rooms, forges Stormbreaker and decides which equipment survives prestige.
use crate::GEAR_SLOTS;
use quest::{
    core::constants::STORMBREAKER_PRESTIGE_REQUIREMENT,
    enhancement::{enhancement_color_rgb, enhancement_prefix},
    haven::{can_afford, can_forge_stormbreaker, tier_cost},
    input::{GameOverlay, HavenConfirmation, HavenUiState},
    ratatui::style::Color,
    ui::{rarity_color, tier_color},
    AchievementId, Achievements, EnhancementProgress, EquipmentSlot, GameState, Haven,
    HavenBonusType, HavenRoomId,
};
use serde_json::{json, Value};

include!(concat!(env!("OUT_DIR"), "/haven_ui.rs"));

pub(super) fn hints(controls: &[(&str, &str)]) -> Vec<Value> {
    controls
        .iter()
        .map(|(key, label)| json!({"key":key,"label":label}))
        .collect()
}

fn color(c: Color) -> u32 {
    let (r, g, b) = match c {
        Color::Rgb(r, g, b) => (r, g, b),
        other => quest::enemy_sprites::ansi_to_rgb(other),
    };
    u32::from_be_bytes([0, r, g, b])
}

pub(super) fn enhancement_color(level: u8) -> u32 {
    let (r, g, b) = enhancement_color_rgb(level);
    u32::from_be_bytes([0, r, g, b])
}

fn vault(
    state: &GameState,
    haven: &Haven,
    enhancement: &EnhancementProgress,
    cursor: usize,
    selected: &[EquipmentSlot],
    confirm: bool,
) -> Value {
    let capacity = haven.get_bonus(HavenBonusType::VaultSlots) as usize;
    let used = selected.len();
    let items:Vec<_> = GEAR_SLOTS.iter().enumerate().map(|(i,&slot)| {
        let item = state.equipment.get(slot).as_ref();
        let checked = selected.contains(&slot);
        let level = enhancement.level(i);
        // This is the Vault's base power and separately rounded enhancement
        // delta. The normal equipment sheet also has other modifiers.
        let power = item.map_or(0, |item| item.power());
        json!({
            "index":i,"slot":slot.name(),"id":format!("{slot:?}"),"selected":cursor==i,
            "checked":checked,"empty":item.is_none(),"enabled":item.is_some() && (checked || used<capacity),
            "name":item.map_or("[Empty]", |item| item.display_name.as_str()),
            "rarity":item.map_or("", |item| item.rarity.name()),"level":item.map(|item| item.ilvl),
            "tier":item.map(|item| item.tier),"zone":item.map(|item| item.ilvl/10),
            "power":power,"extraPower":vault_bonus(power,&enhancement.levels,i),"enhancement":level,
            "prefix":if item.is_some(){enhancement_prefix(level)}else{String::new()},
            "color":color(item.map_or(Color::DarkGray, |item| rarity_color(item.rarity))),
            "tierColor":color(item.map_or(Color::DarkGray, |item| tier_color(item.tier))),
            "enhancementColor":enhancement_color(level)
        })
    }).collect();
    let plural = if capacity == 1 { "" } else { "s" };
    let changed = super::decision_view::prestige_warning(state);
    let eligible = changed.is_none();
    let warning = if let Some(message) = changed {
        message
    } else if confirm {
        format!(
            "Only {used} of {capacity} vault slot{plural} used. Remaining equipment will be lost."
        )
    } else {
        String::new()
    };
    let actions = if !eligible {
        hints(&[("Esc", if confirm { "Go Back" } else { "Cancel" })])
    } else if confirm {
        hints(&[("Enter", "Prestige"), ("Esc", "Go Back")])
    } else {
        hints(&[
            ("Up/Down", "Navigate"),
            ("Space", "Toggle"),
            ("Enter", "Confirm Prestige"),
            ("Esc", "Cancel"),
        ])
    };
    json!({
        "phase":if confirm {"VaultConfirm"}else{"Vault"},
        "title":format!("Vault — Preserve {capacity} Item{plural}"),
        "subtitle":format!("Select items to keep through prestige. ({used}/{capacity} selected)"),
        "warning":warning,"prestige":state.prestige_rank,"cursor":cursor,"cost":null,
        "after":null,"enabled":eligible,"hints":actions,
        "vault":{"capacity":capacity,"used":used,"confirm":confirm,"items":items}
    })
}

fn room_row(haven: &Haven, room: HavenRoomId, i: usize, selected: usize, prestige: u64) -> Value {
    let parents: Vec<_> = room
        .parents()
        .iter()
        .map(|parent| {
            HavenRoomId::ALL
                .iter()
                .position(|other| other == parent)
                .expect("Haven parent in tree")
        })
        .collect();
    let tier = haven.room_tier(room);
    let next = haven.next_tier(room);
    let can_build = haven.can_build(room);
    json!({
        "index":i,"id":format!("{room:?}"),"name":room.name(),"depth":room.depth(),
        "tier":tier,"maxTier":room.max_tier(),"parents":parents,"capstone":room.is_capstone(),
        "selected":selected==i,"unlocked":haven.is_room_unlocked(room),"canBuild":can_build,
        "affordable":can_afford(room,haven,prestige),
        "cost":next.filter(|_|can_build).map(|tier|tier_cost(room,tier)),
        "bonus":room.format_bonus(tier),"nextBonus":next.map(|t|room.format_bonus(t)).unwrap_or_default()
    })
}

fn tree(
    haven: &Haven,
    ui: &HavenUiState,
    achievements: &Achievements,
    prestige: u64,
) -> Option<Value> {
    let cursor = ui.selected_room;
    let room = *HavenRoomId::ALL.get(cursor)?;
    let rooms: Vec<_> = HavenRoomId::ALL
        .into_iter()
        .enumerate()
        .map(|(i, room)| room_row(haven, room, i, cursor, prestige))
        .collect();
    let tier = haven.room_tier(room);
    let next = haven.next_tier(room);
    let tiers:Vec<_> = (1..=room.max_tier()).map(|t|json!({
        "tier":t,"bonus":room.format_bonus(t),"owned":t<=tier,"active":t==tier,"next":Some(t)==next
    })).collect();
    let (leviathan, has_prestige, can_forge) = can_forge_stormbreaker(achievements, prestige);
    let forged = achievements.is_unlocked(AchievementId::TheStormbreaker);
    let forge = room == HavenRoomId::StormForge && haven.has_storm_forge();
    let cost = if forge && !forged {
        Some(STORMBREAKER_PRESTIGE_REQUIREMENT)
    } else {
        next.filter(|_| haven.can_build(room))
            .map(|t| tier_cost(room, t))
    };
    let affordable = can_afford(room, haven, prestige);
    let (phase, title, subtitle, warning, enabled, actions) = match ui.confirmation {
        HavenConfirmation::None => {
            let warning = if !haven.is_room_unlocked(room) {
                "Locked. Build all required rooms first".to_owned()
            } else if forge {
                if forged {
                    "Stormbreaker forged! Zone 10 boss accessible".to_owned()
                } else {
                    format!("Requires Storm Leviathan + {STORMBREAKER_PRESTIGE_REQUIREMENT} PR")
                }
            } else if next.is_none() {
                "Max tier reached".to_owned()
            } else if !affordable {
                "Insufficient resources".to_owned()
            } else {
                String::new()
            };
            // Enter still inspects the forge when its requirements are unmet.
            let enabled = if forge {
                !forged
            } else {
                haven.can_build(room) && affordable
            };
            (
                "Tree",
                "Haven".to_owned(),
                room.name().to_owned(),
                warning,
                enabled,
                hints(&[
                    ("Up/Down", "Navigate"),
                    ("Enter", "Build/Forge"),
                    ("Esc", "Close"),
                ]),
            )
        }
        HavenConfirmation::Build => {
            let t = next?;
            let title = if tier == 0 {
                format!("Build {}?", room.name())
            } else {
                format!("Upgrade {} to T{t}?", room.name())
            };
            let warning = if affordable {
                ""
            } else {
                "Insufficient resources"
            };
            (
                "Build",
                title,
                room.format_bonus(t),
                warning.to_owned(),
                haven.can_build(room) && affordable,
                hints(&[("Enter", "Confirm"), ("Esc", "Cancel")]),
            )
        }
        HavenConfirmation::Forge => {
            let (warning, actions) = if can_forge {
                ("", hints(&[("Enter", "Forge"), ("Esc", "Cancel")]))
            } else {
                ("Requirements not met", hints(&[("Esc", "Cancel")]))
            };
            (
                "Forge",
                "Forge Stormbreaker?".to_owned(),
                "Grants access to Zone 10's final boss".to_owned(),
                warning.to_owned(),
                can_forge,
                actions,
            )
        }
    };
    let mut description = room.description().to_owned();
    if let Some(note) = room.bonus_note() {
        description.push(' ');
        description.push_str(note);
    }
    Some(json!({
        "phase":phase,"title":title,"subtitle":subtitle,"warning":warning,"cursor":cursor,
        "prestige":prestige,"cost":cost,"after":cost.map(|cost|prestige.saturating_sub(cost)),
        "enabled":enabled,"hints":actions,"built":haven.rooms_built(),"total":haven.total_rooms(),
        "badge":highest_haven_badge(achievements).unwrap_or_default(),"openMs":ui.open_elapsed_ms(),
        "openDurationMs":OPEN_FX_MS,"bonuses":summary(haven),"description":description,
        "rooms":rooms,"tiers":tiers,
        "stormbreaker":{"built":haven.has_storm_forge(),"leviathan":leviathan,"prestige":has_prestige,
            "ready":can_forge && haven.has_storm_forge() && !forged,
            "forged":forged,"cost":STORMBREAKER_PRESTIGE_REQUIREMENT}
    }))
}

pub(super) fn view(
    state: &GameState,
    haven: &Haven,
    ui: &HavenUiState,
    achievements: &Achievements,
    enhancement: &EnhancementProgress,
    overlay: &GameOverlay,
) -> Option<Value> {
    match overlay {
        GameOverlay::VaultSelection {
            selected_index,
            selected_slots,
            confirm_pending,
        } => Some(vault(
            state,
            haven,
            enhancement,
            *selected_index,
            selected_slots,
            *confirm_pending,
        )),
        GameOverlay::None if ui.showing => tree(haven, ui, achievements, state.prestige_rank),
        _ => None,
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::Session;
    use quest::{
        character::tiers::get_next_prestige_tier,
        core::clock,
        enhancement::{
            enhancement_cost, enhancement_multiplier, fail_penalty, soul_tithe_cost, success_rate,
            MAX_ENHANCEMENT_LEVEL,
        },
        fixtures,
        stormglass::earning::soulforge_consolation,
    };
    use serde_json::Map;
    use std::{env, fs, path::Path};

    fn session() -> Session {
        // No profile manager or save directory. These are in-memory game sessions.
        let mut s = Session::new();
        s.state = fixtures::midgame("Rowan", clock::now_secs(), &mut rand::rng());
        s.haven.discovered = true;
        s.enhancement.discovered = true;
        s
    }

    fn keys(s: &mut Session, input: &[&str]) {
        for key in input {
            s.input(key)
        }
    }

    #[derive(Default)]
    struct Gallery(Map<String, Value>);

    impl Gallery {
        fn record(
            &mut self,
            s: &mut Session,
            label: &str,
            input: &[&str],
            panel: &str,
            phase: &str,
        ) -> Value {
            keys(s, input);
            s.render(Vec::new());
            let frame: Value = serde_json::from_slice(s.frame.as_bytes()).unwrap();
            let data = frame["panel"][panel].clone();
            assert_eq!(data["phase"], phase, "{label}");
            if env::var_os("QUEST_CAPTURE_HAVEN").is_some() {
                self.0.insert(label.to_owned(), frame);
            }
            data
        }
        fn haven(&mut self, s: &mut Session, label: &str, input: &[&str], phase: &str) -> Value {
            self.record(s, label, input, "haven", phase)
        }
        fn forge(&mut self, s: &mut Session, label: &str, input: &[&str], phase: &str) -> Value {
            self.record(s, label, input, "forge", phase)
        }
    }

    #[test]
    fn haven_and_forge_quotes_keep_prestige_above_u32() {
        let mut s = session();
        let prestige = u64::from(u32::MAX) + 100;
        s.state.prestige_rank = prestige;
        keys(&mut s, &["H", "Enter"]);
        let room = &s.panel()["haven"];
        assert_eq!(room["prestige"], prestige);
        assert_eq!(
            room["after"],
            prestige - tier_cost(HavenRoomId::Hearthstone, 1)
        );
        keys(&mut s, &["Escape", "Escape", "S", "Enter"]);
        let forge = &s.panel()["forge"];
        assert_eq!(forge["prestige"], prestige);
        assert_eq!(forge["after"], prestige - enhancement_cost(1));
    }

    #[test]
    fn unfunded_undiscovered_and_interrupted_screens_keep_quest_input_priority() {
        let mut s = Session::new();
        keys(&mut s, &["H", "S"]);
        assert!(s.panel().is_null());
        s.haven.discovered = true;
        s.enhancement.discovered = true;
        keys(&mut s, &["H", "Enter"]);
        let tree = s.panel();
        assert_eq!(tree["haven"]["phase"], "Tree");
        assert_eq!(tree["haven"]["enabled"], false);
        s.ui.overlay = GameOverlay::HavenDiscovery;
        s.input("H");
        assert_eq!(s.panel()["haven"]["phase"], "Tree");
        keys(&mut s, &["Escape", "S", "Enter"]);
        assert_eq!(s.panel()["forge"]["phase"], "Menu");
        assert_eq!(s.panel()["forge"]["enabled"], false);
        s.ui.overlay = GameOverlay::SoulforgeDiscovery;
        s.input("S");
        assert_eq!(s.panel()["forge"]["phase"], "Menu");
        s.input("Escape");
        assert!(s.panel().is_null());
    }

    fn build_haven(g: &mut Gallery) -> Session {
        use HavenRoomId::*;
        let mut s = session();
        let target = |room: HavenRoomId| match room {
            FishingDock => room.max_tier(),
            Hearthstone | Vault | Armory | Garden => 2,
            _ => 1,
        };
        let budget: u64 = HavenRoomId::ALL
            .into_iter()
            .map(|room| {
                (1..=target(room))
                    .map(|tier| tier_cost(room, tier))
                    .sum::<u64>()
            })
            .sum();
        s.state.prestige_rank = budget + STORMBREAKER_PRESTIGE_REQUIREMENT;
        let first = g.haven(&mut s, "Haven", &["H"], "Tree");
        assert_eq!(first["total"], HavenRoomId::ALL.len());
        assert_eq!(first["built"], 0);
        let locked = g.haven(&mut s, "HavenLocked", &["Down", "Enter"], "Tree");
        assert_eq!(locked["enabled"], false);
        assert_eq!(locked["cursor"], 1);
        assert_eq!(locked["rooms"][1]["parents"], json!([0]));
        let offer = g.haven(&mut s, "HavenBuild", &["Up", "Enter"], "Build");
        assert_eq!(offer["cost"], tier_cost(Hearthstone, 1));
        s.input("Escape");
        assert_eq!(s.haven.rooms_built(), 0);

        for (i, room) in HavenRoomId::ALL.into_iter().enumerate() {
            if i > 0 {
                s.input("Down")
            }
            let tree = s.panel();
            let data = &tree["haven"];
            assert_eq!(data["cursor"], i);
            let description = data["description"].as_str().unwrap();
            assert!(description.starts_with(room.description()));
            if let Some(note) = room.bonus_note() {
                assert!(description.contains(note));
            }
            assert_eq!(data["rooms"][i]["name"], room.name());
            assert_eq!(data["rooms"][i]["unlocked"], true);
            let parents: Vec<_> = room
                .parents()
                .iter()
                .map(|p| HavenRoomId::ALL.iter().position(|r| r == p).unwrap())
                .collect();
            assert_eq!(data["rooms"][i]["parents"], json!(parents));
            for tier in 1..=target(room) {
                if matches!(
                    (room, tier),
                    (WarRoom, 1) | (Vault, 1) | (FishingDock, 4) | (StormForge, 1)
                ) {
                    let detail = g.haven(&mut s, &format!("Haven{room:?}"), &[], "Tree");
                    assert_eq!(detail["tiers"][tier as usize - 1]["next"], true);
                    assert_eq!(
                        detail["tiers"][tier as usize - 1]["bonus"],
                        room.format_bonus(tier)
                    );
                }
                let before = s.state.prestige_rank;
                s.input("Enter");
                if (room, tier) == (FishingDock, 4) {
                    let upgrade = g.haven(&mut s, "HavenUpgrade", &[], "Build");
                    assert_eq!(upgrade["subtitle"], room.format_bonus(tier));
                }
                assert_eq!(s.state.prestige_rank, before);
                s.input("Enter");
                assert_eq!(s.state.prestige_rank, before - tier_cost(room, tier));
                assert_eq!(s.haven.room_tier(room), tier);
            }
        }
        assert_eq!(s.state.prestige_rank, STORMBREAKER_PRESTIGE_REQUIREMENT);
        let missing = g.haven(&mut s, "StormMissing", &["Enter"], "Forge");
        assert_eq!(missing["stormbreaker"]["leviathan"], false);
        assert_eq!(missing["enabled"], false);
        s.input("Enter");
        assert_eq!(s.state.prestige_rank, STORMBREAKER_PRESTIGE_REQUIREMENT);
        assert!(!s.achievements.is_unlocked(AchievementId::TheStormbreaker));
        s.achievements.unlock(
            AchievementId::StormLeviathan,
            Some(s.state.character_name.clone()),
        );
        let ready = g.haven(&mut s, "StormReady", &["Enter"], "Forge");
        assert_eq!(ready["stormbreaker"]["ready"], true);
        assert_eq!(ready["after"], 0);
        let built = g.haven(&mut s, "StormForged", &["Enter", "Enter"], "Tree");
        assert_eq!(built["stormbreaker"]["forged"], true);
        assert_eq!(built["enabled"], false);
        assert_eq!(built["built"], HavenRoomId::ALL.len());
        assert!(built["bonuses"].to_string().contains("% Kill XP"));
        assert_eq!(s.state.prestige_rank, 0);
        assert!(s.achievements.is_unlocked(AchievementId::TheStormbreaker));
        s.input("Escape");
        s
    }

    fn preserve_equipment(mut s: Session, g: &mut Gallery) {
        use EquipmentSlot::*;
        s.state.character_level = get_next_prestige_tier(s.state.prestige_rank)
            .required_level
            .try_into()
            .unwrap();
        s.enhancement.levels = [7, 0, 4, 1, 5, 8, 2];
        s.state.equipment.set(Armor, None);
        s.haven.last_vault_selections = vec![Armor, Weapon];
        let original = s.state.equipment.clone();
        let menu = g.haven(&mut s, "Vault", &["P", "Y"], "Vault");
        let vault = &menu["vault"];
        let capacity = s.haven.get_bonus(HavenBonusType::VaultSlots) as usize;
        assert_eq!(vault["capacity"], capacity);
        assert_eq!(vault["used"], 1);
        for (i, slot) in GEAR_SLOTS.iter().enumerate() {
            let row = &vault["items"][i];
            assert_eq!(row["slot"], slot.name());
            assert_eq!(row["checked"], *slot == Weapon);
            if let Some(item) = original.get(*slot) {
                let base = item.power();
                let enhanced =
                    (base as f64 * enhancement_multiplier(s.enhancement.level(i))).round() as u32;
                assert_eq!(row["name"], item.display_name);
                assert_eq!(row["zone"], item.ilvl / 10);
                assert_eq!(row["power"], base);
                assert_eq!(row["extraPower"], enhanced - base);
            } else {
                assert_eq!(row["empty"], true);
                assert_eq!(row["enabled"], false);
            }
        }
        let empty = g.haven(&mut s, "VaultEmpty", &["Down", "SpaceBar"], "Vault");
        assert_eq!(empty["vault"]["used"], 1);
        let warning = g.haven(&mut s, "VaultWarning", &["Enter"], "VaultConfirm");
        assert!(warning["warning"]
            .as_str()
            .unwrap()
            .contains("will be lost"));
        let back = g.haven(
            &mut s,
            "VaultSelected",
            &["Escape", "Down", "SpaceBar"],
            "Vault",
        );
        assert_eq!(back["vault"]["used"], 2);
        let full = g.haven(
            &mut s,
            "VaultFull",
            &["Down", "SpaceBar", "Down", "SpaceBar"],
            "Vault",
        );
        assert_eq!(full["vault"]["used"], capacity);
        assert_eq!(full["vault"]["items"][4]["checked"], false);
        assert_eq!(s.state.equipment, original);
        s.input("Enter");
        assert_eq!(s.haven.last_vault_selections, vec![Weapon, Helmet, Gloves]);
        for slot in GEAR_SLOTS {
            let kept = s.haven.last_vault_selections.contains(&slot);
            assert_eq!(s.state.equipment.get(slot).is_some(), kept);
            if kept {
                assert_eq!(s.state.equipment.get(slot), original.get(slot));
            }
        }
        let prestige = s.state.prestige_rank;
        s.state.character_level = get_next_prestige_tier(prestige)
            .required_level
            .try_into()
            .unwrap();
        keys(&mut s, &["P", "Y"]);
        assert_eq!(s.panel()["haven"]["vault"]["used"], capacity);
        keys(&mut s, &["SpaceBar", "Enter", "Enter"]);
        assert_eq!(s.state.prestige_rank, prestige + 1);
        assert!(s.state.equipment.get(Weapon).is_none());
        assert_eq!(s.haven.last_vault_selections, vec![Helmet, Gloves]);
    }

    fn pay_tithe(g: &mut Gallery) {
        let mut s = session();
        s.enhancement.levels = [
            7,
            MAX_ENHANCEMENT_LEVEL,
            0,
            4,
            8,
            2,
            MAX_ENHANCEMENT_LEVEL - 1,
        ];
        let start = s.enhancement.level(0);
        let target = start + 1;
        let price = soul_tithe_cost(target).unwrap();
        s.state.prestige_rank = price;
        let menu = g.forge(&mut s, "ForgeMenu", &["S"], "Menu");
        assert_eq!(menu["slots"][0]["titheCost"], price);
        let max = g.forge(&mut s, "ForgeMax", &["Down", "Enter"], "Menu");
        assert_eq!(max["enabled"], false);
        assert_eq!(max["cost"], Value::Null);
        let safe = g.forge(
            &mut s,
            "ForgeSafe",
            &["Down", "Enter", "Left"],
            "Confirming",
        );
        assert!(!safe["tithe"].as_bool().unwrap());
        assert_eq!(safe["slots"][2]["titheCost"], Value::Null);
        assert_eq!(safe["hints"].as_array().unwrap().len(), 2);
        let standard = g.forge(
            &mut s,
            "ForgeStandard",
            &["Escape", "Up", "Up", "Enter"],
            "Confirming",
        );
        assert_eq!(standard["cost"], enhancement_cost(target));
        assert_eq!(standard["rate"], success_rate(target));
        assert_eq!(
            standard["slots"][0]["failureLevel"],
            start - fail_penalty(target)
        );
        let tithe = g.forge(&mut s, "ForgeTithe", &["Right"], "Confirming");
        assert_eq!(tithe["cost"], price);
        assert_eq!(tithe["after"], 0);
        assert_eq!(tithe["rate"], 1.);
        let start_frame = g.forge(
            &mut s,
            "ForgeRaised",
            &["Enter", "Escape", "Down", "Enter"],
            "Hammering",
        );
        let animation = &start_frame["animation"];
        let total = animation["total"].as_u64().unwrap();
        assert_eq!(animation["tickMs"], quest::TICK_INTERVAL_MS);
        let mut impacts = vec![];
        for tick in 0..total {
            let panel = s.panel();
            let f = &panel["forge"];
            assert_eq!(f["phase"], "Hammering");
            assert_eq!(f["animation"]["tick"], tick);
            assert_eq!(f["result"], Value::Null);
            assert_eq!(f["enabled"], false);
            assert_eq!(f["hints"], json!([]));
            assert_eq!(s.state.prestige_rank, price);
            assert_eq!(s.enhancement.level(0), start);
            assert_eq!(s.enhancement.total_attempts, 0);
            if f["animation"]["impactStart"] == true {
                impacts.push(tick);
                assert_eq!(f["animation"]["glow"], 1.0);
                assert_eq!(f["animation"]["sparkAge"], 0);
                g.forge(
                    &mut s,
                    &format!("ForgeStrike{}", impacts.len()),
                    &[],
                    "Hammering",
                );
            }
            if f["animation"]["sparkAge"] == 4 && impacts.len() == 1 {
                g.forge(&mut s, "ForgeSparks", &[], "Hammering");
            }
            s.forge_tick();
        }
        assert_eq!(json!(impacts), animation["strikes"]);
        let settled = g.forge(&mut s, "ForgeSuccess", &[], "ResultSuccess");
        assert_eq!(settled["result"]["oldLevel"], start);
        assert_eq!(settled["result"]["newLevel"], target);
        assert_eq!(settled["result"]["cost"], price);
        assert_eq!(s.state.prestige_rank, 0);
        assert_eq!(s.enhancement.level(0), target);
        assert_eq!(s.enhancement.total_attempts, 1);
        assert_eq!(s.enhancement.total_successes, 1);
        for _ in 0..total {
            s.forge_tick();
        }
        let after = s.panel();
        let animation = &after["forge"]["animation"];
        assert_eq!(animation["tick"], animation["total"]);
        assert_eq!(s.enhancement.total_attempts, 1);
        let menu = g.forge(&mut s, "ForgeSettled", &["Z"], "Menu");
        assert_eq!(menu["tithe"], false);
        assert_eq!(menu["result"], Value::Null);
        assert_eq!(menu["enabled"], false);
    }

    fn roll_standard(g: &mut Gallery) -> bool {
        let mut s = session();
        let target = MAX_ENHANCEMENT_LEVEL;
        let start = target - 1;
        // A slot can be enhanced even with no equipped item.
        s.state.equipment.set(EquipmentSlot::Weapon, None);
        s.enhancement.set_level(0, start);
        let price = enhancement_cost(target);
        s.state.prestige_rank = price;
        let glass = s.state.stormglass;
        let standard = g.forge(&mut s, "ForgeRisk", &["S", "Enter", "Right"], "Confirming");
        assert_eq!(standard["tithe"], false);
        assert_eq!(standard["slots"][0]["canTithe"], false);
        assert!(!standard["hints"].to_string().contains("Left/Right"));
        assert_eq!(
            standard["slots"][0]["titheCost"],
            soul_tithe_cost(target).unwrap()
        );
        assert_eq!(standard["cost"], price);
        let start_frame = g.forge(&mut s, "ForgeRiskRaised", &["Enter"], "Hammering");
        assert_eq!(start_frame["result"], Value::Null);
        for _ in 0..start_frame["animation"]["total"].as_u64().unwrap() {
            s.forge_tick();
        }
        assert_eq!(s.state.prestige_rank, 0);
        assert_eq!(s.enhancement.total_attempts, 1);
        let failed = s.enhancement.total_failures == 1;
        let (name, phase, level, recovered) = if failed {
            (
                "ForgeFailure",
                "ResultFailure",
                start - fail_penalty(target),
                soulforge_consolation(target),
            )
        } else {
            ("ForgeMaxSuccess", "ResultSuccess", target, 0)
        };
        let result = g.forge(&mut s, name, &[], phase);
        assert_eq!(result["result"]["newLevel"], level);
        assert_eq!(result["result"]["success"], !failed);
        assert_eq!(s.enhancement.level(0), level);
        assert_eq!(s.state.stormglass, glass + recovered);
        if failed {
            assert!(result["subtitle"]
                .as_str()
                .unwrap()
                .contains(&format!("+{recovered} Stormglass")));
        }
        failed
    }

    // The save can change below a raised hammer. Quest then drops the attempt.
    fn drop_stale_attempts(g: &mut Gallery) {
        type Change = fn(&mut Session);
        let changes: [(&str, Change, &str); 3] = [
            (
                "ForgeUnpaid",
                |s| s.state.prestige_rank = 1,
                "Prestige Ranks needed: 4. You have 1.",
            ),
            (
                "ForgeMoved",
                |s| s.enhancement.set_level(0, 9),
                "This slot is now +9, not +7.",
            ),
            (
                "ForgeLost",
                |s| s.enhancement.discovered = false,
                "This save has not found the Soulforge yet.",
            ),
        ];
        for (label, change, why) in changes {
            let mut s = session();
            s.enhancement.set_level(0, 7);
            s.state.prestige_rank = enhancement_cost(8);
            let raised = g.forge(&mut s, "ForgeStale", &["S", "Enter", "Enter"], "Hammering");
            change(&mut s);
            let (prestige, levels) = (s.state.prestige_rank, s.enhancement.levels);
            for _ in 0..raised["animation"]["total"].as_u64().unwrap() {
                s.forge_tick();
            }
            let stopped = g.forge(&mut s, label, &[], "Cancelled");
            assert_eq!(stopped["title"], "Enhancement cancelled");
            assert_eq!(stopped["warning"], why);
            // Nothing that could pass for a result, a price or a payment.
            for field in ["result", "animation", "cost", "after", "rate"] {
                assert_eq!(stopped[field], Value::Null, "{label} {field}");
            }
            assert_eq!(s.state.prestige_rank, prestige);
            assert_eq!(s.enhancement.levels, levels);
            assert_eq!(s.enhancement.total_attempts, 0);
            let menu = g.forge(&mut s, "ForgeStaleMenu", &["Z"], "Menu");
            assert_ne!(menu["warning"], why);
        }
    }

    #[test]
    #[ignore = "record original time-stepped upgrade frames for Unreal"]
    fn soulforge_in_motion() {
        let mut s = session();
        let start = MAX_ENHANCEMENT_LEVEL - 3;
        s.enhancement.set_level(0, start);
        let price = soul_tithe_cost(start + 1).unwrap();
        s.state.prestige_rank = price;
        let mut tape = Map::new();
        for input in [&["S"][..], &["Enter"], &["Right"], &["Enter"]] {
            keys(&mut s, input);
            let panel = s.panel();
            let chosen = panel["forge"]["phase"] == "Hammering";
            let duration = if chosen {
                panel["forge"]["animation"]["total"].as_u64().unwrap()
            } else {
                1000 / quest::TICK_INTERVAL_MS
            };
            for _ in 0..duration {
                s.render(vec![]);
                let frame: Value = serde_json::from_slice(s.frame.as_bytes()).unwrap();
                assert_eq!(frame["panel"]["forge"]["result"], Value::Null);
                tape.insert(format!("{:04}", tape.len()), frame);
                s.forge_tick();
            }
        }
        let panel = s.panel();
        assert_eq!(panel["forge"]["result"]["newLevel"], start + 1);
        for _ in 0..panel["forge"]["animation"]["total"].as_u64().unwrap()
            + 1000 / quest::TICK_INTERVAL_MS
        {
            s.render(vec![]);
            let frame: Value = serde_json::from_slice(s.frame.as_bytes()).unwrap();
            tape.insert(format!("{:04}", tape.len()), frame);
            s.forge_tick();
        }
        assert_eq!(s.state.prestige_rank, 0);
        assert_eq!(s.enhancement.total_successes, 1);
        if env::var_os("QUEST_CAPTURE_HAVEN").is_some() {
            let dir = Path::new("../Saved/ArtReview");
            fs::create_dir_all(dir).unwrap();
            fs::write(
                dir.join("Smithing.json"),
                serde_json::to_vec(&tape).unwrap(),
            )
            .unwrap();
        }
    }

    #[test]
    fn full_haven_prestige_vault_and_soulforge_paths() {
        let mut gallery = Gallery::default();
        let s = build_haven(&mut gallery);
        preserve_equipment(s, &mut gallery);
        pay_tithe(&mut gallery);
        drop_stale_attempts(&mut gallery);
        let failed = roll_standard(&mut gallery);
        if env::var_os("QUEST_CAPTURE_HAVEN").is_some() {
            // An illustration of failure should be a real roll. No random
            // outcome is required for the test to pass.
            if !failed {
                for _ in 0..8 {
                    if roll_standard(&mut gallery) {
                        break;
                    }
                }
            }
            let dir = Path::new("../Saved/ArtReview");
            fs::create_dir_all(dir).unwrap();
            fs::write(
                dir.join("HavenForge.json"),
                Value::Object(gallery.0).to_string(),
            )
            .unwrap();
        }
    }
}

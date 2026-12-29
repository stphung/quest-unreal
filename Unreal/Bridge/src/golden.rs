//! Quest's numbers and save formats as facts that a person can read. The lock
//! says which code changed. These files say what a player would notice, even if
//! the bridge still compiles and passes. An agent may adapt code to a new Quest
//! revision alone, but a person decides on a new balance or save format.
//!
//! Use only `quest`, `rand` and `serde_json` here. `upstream.py trial` runs this
//! file on its own, so it can report while the bridge does not compile yet.
use quest::{
    core::clock::UtcTime,
    core::{constants::*, paths::with_save_dir},
    fixtures,
    god_items::{get_god_item_definition, GodItemId},
    items::{generation::generate_item_with_rng, scoring::auto_equip_if_better, Item, Rarity},
    EquipmentSlot, HavenRoomId,
};
use rand::{rngs::StdRng, RngExt, SeedableRng};
use serde_json::Value;
use std::{collections::BTreeSet, fmt::Write, fs};

/// Accepting one file never accepts the other, or the lock.
fn compare(name: &str, about: &str, review: &str, facts: &str) {
    let file = format!("{name}.golden");
    let accept = format!(
        "QUEST_BLESS={name} cargo test --locked --manifest-path Unreal/Bridge/Cargo.toml golden"
    );
    let actual = format!(
        "# {about}\n# Do not edit. A person reviews every difference before it is accepted with\n\
         # {accept}\n{facts}"
    );
    let saved = fs::read_to_string(&file).unwrap_or_default();
    if saved == actual {
        return;
    }
    if std::env::var("QUEST_BLESS").is_ok_and(|names| names.split(',').any(|n| n == name)) {
        fs::write(&file, actual).unwrap();
        return;
    }
    let (old, new): (BTreeSet<_>, BTreeSet<_>) =
        (saved.lines().collect(), actual.lines().collect());
    let mut found = String::new();
    for line in saved.lines().filter(|l| !new.contains(l)) {
        writeln!(found, "- {line}").unwrap();
    }
    for line in actual.lines().filter(|l| !old.contains(l)) {
        writeln!(found, "+ {line}").unwrap();
    }
    if found.is_empty() {
        found.push_str("Only the order of the lines changed\n");
    }
    panic!(
        "\nNEEDS A PERSON. {review}\n\n{found}\n\
         Do not accept this on your own. Show it to a person first. Once they agree, run\n  {accept}\n"
    );
}

fn describe(item: &Item) -> String {
    let a = &item.attributes;
    let mut line = format!(
        "ilvl {} tier {} power {} \"{}\" attributes {}/{}/{}/{}/{}/{}",
        item.ilvl,
        item.tier,
        item.power(),
        item.display_name,
        a.str,
        a.dex,
        a.con,
        a.int,
        a.wis,
        a.cha
    );
    for affix in &item.affixes {
        write!(line, " {:?} {:.2}", affix.affix_type, affix.value).unwrap();
    }
    line
}

#[test]
fn rules_are_the_accepted_ones() {
    let mut out = String::new();
    macro_rules! fact { ($($part:tt)*) => { writeln!(out, $($part)*).unwrap() }; }

    fact!("\n# Seconds, unless stated otherwise");
    fact!("tick {TICK_INTERVAL_MS} ms");
    fact!("autosave {AUTOSAVE_INTERVAL_SECONDS}");
    fact!("attack hero {ATTACK_INTERVAL_SECONDS}");
    fact!("attack enemy {ENEMY_ATTACK_INTERVAL_SECONDS}");
    fact!("attack subzone boss {ENEMY_BOSS_ATTACK_INTERVAL_SECONDS}");
    fact!("attack zone boss {ENEMY_ZONE_BOSS_ATTACK_INTERVAL_SECONDS}");
    fact!("attack dungeon elite {ENEMY_DUNGEON_ELITE_ATTACK_INTERVAL_SECONDS}");
    fact!("attack dungeon boss {ENEMY_DUNGEON_BOSS_ATTACK_INTERVAL_SECONDS}");
    fact!("boss enrage {BOSS_ENRAGE_SECONDS}");
    fact!("regeneration {HP_REGEN_DURATION_SECONDS}");

    fact!("\n# XP to the next level");
    for level in [1, 2, 5, 10, 25, 50, 100, 200, 400] {
        fact!(
            "level {level} xp {}",
            quest::core::xp::xp_for_next_level(level)
        );
    }

    fact!("\n# Prestige tiers");
    for rank in [0, 1, 2, 3, 5, 10, 15, 20, 30, 50, 100, 300] {
        let t = quest::character::prestige::get_prestige_tier(rank);
        fact!(
            "prestige {rank} {} level {} multiplier {:.4}",
            t.name,
            t.required_level,
            t.multiplier
        );
    }

    fact!("\n# Soulforge");
    for level in 1..=quest::enhancement::MAX_ENHANCEMENT_LEVEL {
        use quest::enhancement::*;
        fact!(
            "enhancement {level} success {:.2} cost {} tithe {} loses {} multiplier {:.2}",
            success_rate(level),
            enhancement_cost(level),
            soul_tithe_cost(level).map_or("none".into(), |n| n.to_string()),
            fail_penalty(level),
            enhancement_multiplier(level)
        );
    }

    fact!("\n# Haven, prestige ranks for each tier");
    for room in HavenRoomId::ALL {
        let costs: Vec<_> = (1..=room.max_tier())
            .map(|tier| quest::haven::tier_cost(room, tier).to_string())
            .collect();
        fact!("haven {} {}", room.name(), costs.join(" "));
    }

    // Quest rolls live enemies on its own thread-local generator, so these are
    // the figures that it rolls from.
    fact!("\n# Enemies, base and increase per subzone");
    for zone in [1, 5, 10, 11, 12, 20, 30, 31, 40, 50] {
        let (hp, hp_step, damage, damage_step, defense, defense_step) = ZONE_ENEMY_STATS[zone - 1];
        fact!("zone {zone} hp {hp}+{hp_step} damage {damage}+{damage_step} defense {defense}+{defense_step}");
    }
    fact!("variance {ENEMY_STAT_VARIANCE_MIN} to {ENEMY_STAT_VARIANCE_MAX}");
    for (name, (hp, damage, defense)) in [
        ("subzone boss", SUBZONE_BOSS_MULTIPLIERS),
        ("zone boss", ZONE_BOSS_MULTIPLIERS),
        ("dungeon elite", DUNGEON_ELITE_MULTIPLIERS),
        ("dungeon boss", DUNGEON_BOSS_MULTIPLIERS),
    ] {
        fact!("{name} hp x{hp} damage x{damage} defense x{defense}");
    }

    use EquipmentSlot::*;
    let mut rng = StdRng::seed_from_u64(7);
    let drops = [
        (Rarity::Common, 10),
        (Rarity::Magic, 50),
        (Rarity::Rare, 100),
        (Rarity::Epic, 300),
        (Rarity::Legendary, 500),
    ];
    fact!("\n# Items rolled from a fixed seed. Attributes are str/dex/con/int/wis/cha");
    for (rarity, ilvl) in drops {
        for slot in [Weapon, Armor, Helmet, Gloves, Boots, Amulet, Ring] {
            let item = generate_item_with_rng(slot, rarity, ilvl, &mut rng);
            fact!("{} {} {}", rarity.name(), slot.name(), describe(&item));
        }
    }
    for id in [
        GodItemId::Asprika,
        GodItemId::Sleipnir,
        GodItemId::Megingjord,
    ] {
        let item = get_god_item_definition(id).to_item();
        fact!(
            "{} {} {}",
            item.rarity.name(),
            item.slot.name(),
            describe(&item)
        );
    }

    fact!("\n# What one hero puts on as weapons drop");
    let mut hero = fixtures::fresh("Golden", 0);
    for n in 1..=16 {
        let rarity = drops[rng.random_range(0..drops.len())].0;
        let item = generate_item_with_rng(Weapon, rarity, 10 * rng.random_range(1..=6), &mut rng);
        let worn = hero.equipment.get(Weapon).as_ref().map_or(0, |i| i.power());
        let line = format!(
            "{} ilvl {} tier {} power {}",
            rarity.name(),
            item.ilvl,
            item.tier,
            item.power()
        );
        let choice = if auto_equip_if_better(item, &mut hero) {
            "wears"
        } else {
            "leaves"
        };
        fact!("drop {n} {choice} {line}, had {worn}");
    }

    compare(
        "rules",
        "Quest's balance as last accepted. A difference means that the rules changed.",
        "Quest's balance changed. These differences reach every player.",
        &out,
    );
}

#[test]
fn save_files_are_the_accepted_ones() {
    let mut out = String::new();
    macro_rules! fact { ($($part:tt)*) => { writeln!(out, $($part)*).unwrap() }; }

    fact!("\n# Names that a new hero cannot have. An existing hero keeps its name if Unreal does not use the file");
    let reserved: BTreeSet<_> = quest::character::name_validation::RESERVED_NAMES
        .iter()
        .collect();
    for name in reserved {
        fact!("reserved {name}");
    }

    fact!("\n# Versions written to the files");
    fact!("version hero {SAVE_FILE_VERSION}");
    fact!("version loom {}", quest::loom::types::LOOM_SAVE_VERSION);

    // Quest writes every file itself, in a folder that belongs to this test.
    let dir = std::env::temp_dir().join(format!("quest-golden-{:032x}", rand::random::<u128>()));
    fs::create_dir(&dir).unwrap();
    let mut hero = fixtures::endgame("Golden Hero", 0, &mut StdRng::seed_from_u64(7));
    fixtures::unlock_storm_sigils(&mut hero);
    hero.active_dungeon = Some(fixtures::dungeon_in_progress(11));
    hero.vessel_signal_discovered = true;
    let mut forge = quest::EnhancementProgress::new();
    forge.discovered = true;
    with_save_dir(&dir, || {
        assert!(quest::main_helpers::persistence::save_files(
            &quest::character::manager::CharacterManager::new().unwrap(),
            &hero,
            &quest::Achievements::default(),
            &fixtures::haven_built(),
            &forge,
            &fixtures::deep_state_active(UtcTime::now()),
            &fixtures::loom_state_with_shuttle(),
        ));
    });
    let mut files: Vec<_> = fs::read_dir(&dir)
        .unwrap()
        .map(|e| e.unwrap().path())
        .collect();
    files.sort();
    let saves: Vec<(_, Value)> = files
        .iter()
        .map(|path| {
            (
                path,
                serde_json::from_slice(&fs::read(path).unwrap()).unwrap(),
            )
        })
        .collect();
    // Act II files are now per hero. Exercise Quest's own filename encoder
    // with a stable ID without passing the files to the Act I importer.
    use quest::vessel::{colony::ColonyState, persistence, voyage::VoyageState};
    let crossing = dir.join("crossing");
    fs::create_dir(&crossing).unwrap();
    let id = "00000000-0000-4000-8000-000000000001";
    persistence::save_voyage_in(&crossing, &VoyageState::begin(id.into(), 7, UtcTime::now()))
        .unwrap();
    persistence::save_colony_in(&crossing, &ColonyState::found(id.into())).unwrap();
    let mut separate: Vec<_> = fs::read_dir(crossing)
        .unwrap()
        .map(|e| e.unwrap().path())
        .collect();
    separate.sort();
    fs::remove_dir_all(&dir).unwrap();

    fact!("\n# Files next to the hero. Unreal leaves the Act II ones out");
    for path in files.iter().chain(&separate) {
        fact!("file {}", path.file_name().unwrap().to_str().unwrap());
    }

    fact!("\n# What each file stores");
    for (path, save) in &saves {
        let name = path.file_stem().unwrap().to_str().unwrap();
        for (key, value) in save.as_object().unwrap() {
            fact!("{name} {key}");
            // Deep and Loom only wrap their state, so the names are one level down.
            if ["deep", "loom"].contains(&name) {
                for (inner, _) in value.as_object().into_iter().flatten() {
                    fact!("{name} {key}.{inner}");
                }
            }
        }
    }

    compare(
        "saves",
        "What Quest writes to disk, as last accepted. A difference can lock players out of a save.",
        "Quest's save files changed. Check that every existing save still opens, here and in the terminal.",
        &out,
    );
}

//! All paths are synthetic. Only the read-only, versioned compatibility
//! corpus is read from outside the test's private directory.
use super::*;
use quest::{chrono::Utc, core::paths::with_save_dir, fixtures};
use rand::{rngs::StdRng, SeedableRng};
use std::{
    collections::BTreeMap,
    fs::DirBuilder,
    os::unix::fs::{symlink, DirBuilderExt, MetadataExt},
};

struct Homes {
    tmp: PathBuf,
    cli: PathBuf,
    root: PathBuf,
}
impl Homes {
    fn new() -> Self {
        let tmp = std::env::temp_dir().join(format!("quest-copy-{:032x}", rand::random::<u128>()));
        DirBuilder::new().mode(0o700).create(&tmp).unwrap();
        let cli = tmp.join("CLI saves");
        let root = tmp.join("QuestProfiles");
        fs::create_dir(&cli).unwrap();
        fs::create_dir(&root).unwrap();
        Self { tmp, cli, root }
    }
    fn save(&self, name: &str) -> PathBuf {
        with_save_dir(&self.cli, || {
            let m = CharacterManager::new().unwrap();
            m.save_character(&fixtures::fresh(name, 0)).unwrap();
        });
        self.cli.join(format!(
            "{}.json",
            quest::character::manager::sanitize_name(name)
        ))
    }
    fn campaign(&self) -> PathBuf {
        let mut state = fixtures::endgame("Iris Frost", 0, &mut StdRng::seed_from_u64(77));
        fixtures::unlock_storm_sigils(&mut state);
        state.active_dungeon = Some(fixtures::dungeon_in_progress(11));
        state.vessel_signal_discovered = true; // Still an Act I character.
        let a = quest::Achievements {
            total_kills: 986,
            ..Default::default()
        };
        let mut e = quest::EnhancementProgress::new();
        e.discovered = true;
        e.levels[1] = 8;
        with_save_dir(&self.cli, || {
            let m = CharacterManager::new().unwrap();
            quest::main_helpers::persistence::save_files(
                &m,
                &state,
                &a,
                &fixtures::haven_built(),
                &e,
                &fixtures::deep_state_active(Utc::now()),
                &fixtures::loom_state_with_shuttle(),
            );
        });
        self.cli.join("iris_frost.json")
    }
    fn publish(&self, snapshot: &Snapshot) -> PathBuf {
        let name = snapshot.publish(&self.root).unwrap();
        let suffix = name.strip_prefix("import-").unwrap();
        assert!(!suffix.is_empty() && suffix.bytes().all(|b| b.is_ascii_digit()));
        self.root.join(name)
    }
}
impl Drop for Homes {
    fn drop(&mut self) {
        let _ = fs::remove_dir_all(&self.tmp);
    }
}

fn edit(path: &Path, modify: impl FnOnce(&mut Value)) {
    let mut data: Value = serde_json::from_slice(&fs::read(path).unwrap()).unwrap();
    modify(&mut data);
    fs::write(path, serde_json::to_vec_pretty(&data).unwrap()).unwrap();
}

fn contents(path: &Path) -> BTreeMap<OsString, (Stamp, Vec<u8>)> {
    let dir = Folder::open(path).unwrap();
    dir.names()
        .unwrap()
        .into_iter()
        .map(|n| {
            let data = dir.read(&n, FILE_LIMIT).unwrap();
            (n, data)
        })
        .collect()
}

fn corpus(name: &str) -> Vec<u8> {
    let path = Path::new(env!("CARGO_MANIFEST_DIR"))
        .join("../../tests/fixtures/saves/v1")
        .join(name);
    fs::read(path).unwrap()
}

#[test]
fn real_cli_account_keeps_exact_bytes_timers_and_all_shared_progress() {
    let homes = Homes::new();
    let older = homes.save("Scout");
    let hero = homes.campaign();
    // Production save_character uses Utc::now(). Set a known offline age.
    edit(&older, |v| v["last_save_time"] = json!(1_700_000_000_i64));
    edit(&hero, |v| v["last_save_time"] = json!(1_700_086_400_i64));
    let before = contents(&homes.cli);
    assert_eq!(before.len(), 7);
    let snapshot = inspect(&homes.cli).unwrap();
    let v = snapshot.preview();
    assert_eq!(
        v["heroes"][0],
        json!({"name":"Iris Frost","level":80,"rank":25,"ascension":3,"time":1440000})
    );
    assert_eq!(v["heroes"][1]["name"], "Scout");
    assert_eq!(
        v["shared"],
        json!([
            "Achievements",
            "Haven",
            "Soulforge",
            "The Deep",
            "Loom of Worlds"
        ])
    );
    assert_eq!(v["warnings"], json!([]));
    assert!(!v.to_string().contains("character_id"));
    assert_eq!(fs::read_dir(&homes.root).unwrap().count(), 0);
    let path = homes.publish(&snapshot);
    assert_eq!(fs::metadata(&path).unwrap().mode() & 0o777, 0o700);
    let copy = contents(&path);
    assert_eq!(before.len(), copy.len());
    for (name, (source, original)) in &before {
        let (dest, copied) = &copy[name];
        assert_eq!(original, copied);
        assert_ne!(source.id, dest.id);
        assert_eq!(fs::metadata(path.join(name)).unwrap().mode() & 0o777, 0o600);
    }
    with_save_dir(&path, || {
        let m = CharacterManager::new().unwrap();
        assert_eq!(m.list_characters().unwrap().len(), 2);
        let mut s = m.load_character("iris_frost.json").unwrap();
        assert_eq!(s.last_save_time, 1_700_086_400);
        assert!(s.active_dungeon.is_some());
        assert!(s.vessel_signal_discovered);
        assert_eq!(quest::achievements::load_achievements().total_kills, 986);
        assert_eq!(quest::enhancement::load_enhancement().levels[1], 8);
        assert!(quest::haven::load_haven().discovered);
        assert_eq!(quest::deep::load_deep().prestige.active_missions.len(), 1);
        assert_eq!(quest::loom::load_loom().persistent.shuttles.len(), 1);
        s.character_level += 1;
        m.save_character(&s).unwrap();
    });
    assert_ne!(copy, contents(&path));
    assert_eq!(before, contents(&homes.cli));
}

#[test]
fn selected_export_keeps_quest_filename_rules_and_excludes_other_characters() {
    let homes = Homes::new();
    homes.campaign();
    let path = homes.save("Hérö 2-Mage_3");
    let selected = homes.cli.join("my backup.JSON");
    fs::rename(path, &selected).unwrap();
    fs::write(homes.cli.join("broken.json"), b"{").unwrap();
    let snapshot = inspect(&selected).unwrap();
    assert_eq!(snapshot.preview()["warnings"], json!([]));
    assert_eq!(snapshot.preview()["shared"].as_array().unwrap().len(), 5);
    let published = homes.publish(&snapshot);
    let m = CharacterManager::with_dir(published.clone()).unwrap();
    let state = m.load_character("hérö_2-mage_3.json").unwrap();
    assert_eq!(state.character_name, "Hérö 2-Mage_3");
    assert!(!published.join("iris_frost.json").exists());
    m.save_character(&state).unwrap();
    assert_eq!(m.list_characters().unwrap().len(), 1);
    assert_eq!(contents(&published).len(), 6);
}

#[test]
fn frozen_real_saves_and_compatibility_defaults_round_trip() {
    let homes = Homes::new();
    for (file, _) in SHARED {
        fs::write(homes.cli.join(file), corpus(file)).unwrap();
    }
    for name in [
        "fresh.json",
        "midgame.json",
        "endgame.json",
        "boss.json",
        "act1systems.json",
    ] {
        let path = homes.cli.join(name);
        let bytes = corpus(name);
        fs::write(&path, &bytes).unwrap();
        let s = inspect(&path).unwrap_or_else(|why| panic!("{name} failed. {why}"));
        let imported = homes.publish(&s);
        assert_eq!(fs::read(imported.join(name)).unwrap(), bytes);
    }
    let path = homes.cli.join("fresh.json");
    edit(&path, |v| {
        v["version"] = json!(1);
        for field in [
            "active_dungeon",
            "fishing",
            "storm_sigils",
            "zone_progression",
            "ascension_level",
        ] {
            v.as_object_mut().unwrap().remove(field);
        }
    });
    let loom = corpus("loom_legacy_v1.json");
    fs::write(homes.cli.join("loom.json"), &loom).unwrap();
    let s = inspect(&path).unwrap();
    assert!(s.preview()["warnings"][0]
        .as_str()
        .unwrap()
        .contains("legacy Loom"));
    let p = homes.publish(&s);
    assert_eq!(fs::read(p.join("loom.json")).unwrap(), loom);
    assert_eq!(
        fs::read(p.join("fresh.json")).unwrap(),
        fs::read(path).unwrap()
    );
}

#[test]
fn only_playable_act_one_data_is_imported_and_skips_are_disclosed() {
    let homes = Homes::new();
    homes.save("Scout");
    let act_two = homes.save("Sailor");
    edit(&act_two, |v| v["vessel_launched"] = json!(true));
    let broken = homes.cli.join("broken.json");
    fs::write(&broken, b"{not-json").unwrap();
    fs::write(homes.cli.join("metadata.json"), br#"{"settings":true}"#).unwrap();
    for name in ["colony.json", "voyage.json"] {
        fs::write(homes.cli.join(name), corpus(name)).unwrap();
    }
    fs::create_dir(homes.cli.join(".git")).unwrap();
    fs::write(homes.cli.join(".git/hidden.json"), b"irrelevant").unwrap();
    fs::write(homes.cli.join("spare.json.bak"), b"irrelevant").unwrap();
    assert!(inspect(&act_two).is_err());
    assert!(inspect(&broken).is_err());
    let s = inspect(&homes.cli).unwrap();
    let v = s.preview();
    assert_eq!(v["heroes"].as_array().unwrap().len(), 1);
    assert_eq!(v["warnings"].as_array().unwrap().len(), 2);
    assert!(v["warnings"].to_string().contains("broken.json"));
    assert!(v["warnings"].to_string().contains("Act II"));
    let path = homes.publish(&s);
    assert_eq!(fs::read_dir(path).unwrap().count(), 1);
}

#[test]
fn broken_shared_progress_is_never_silently_reset() {
    let homes = Homes::new();
    let hero = homes.campaign();
    for (file, label) in SHARED {
        let path = homes.cli.join(file);
        let original = fs::read(&path).unwrap();
        for damaged in [b"{".as_slice(), b"{}", br#"{"character_name":"Hero"}"#] {
            fs::write(&path, damaged).unwrap();
            for selected in [&homes.cli, &hero] {
                assert!(
                    inspect(selected)
                        .err()
                        .is_some_and(|err| err.contains(label)),
                    "{file}"
                );
            }
        }
        fs::write(&path, original).unwrap();
        assert!(inspect(&path).is_err());
    }
    assert_eq!(fs::read_dir(&homes.root).unwrap().count(), 0);
}

#[test]
fn invalid_hero_progress_cannot_reach_the_game() {
    let homes = Homes::new();
    let hero = homes.campaign();
    let bytes = fs::read(&hero).unwrap();
    for (field, bad) in [
        ("/version", json!(999)),
        ("/character_name", json!("../clobber")),
        ("/character_name", json!("LOOM")),
        ("/character_id", json!("")),
        ("/character_level", json!(0)),
        ("/character_xp", json!(u64::MAX)),
        ("/prestige_rank", json!(u32::MAX)),
        ("/last_save_time", json!(i64::MIN)),
        ("/zone_progression/current_zone_id", json!(0)),
        ("/active_dungeon/grid", json!([])),
        ("/active_dungeon/player_position", json!([99, 99])),
        ("/ascension_level", json!(999)),
        ("/fishing/rank", json!(999)),
        ("/storm_sigils/sigils", json!([])),
    ] {
        edit(&hero, |v| *v.pointer_mut(field).unwrap() = bad);
        assert!(inspect(&hero).is_err(), "{field}");
        fs::write(&hero, &bytes).unwrap();
    }
}

#[test]
fn shared_indices_and_legacy_dates_are_bounded_before_deserialization() {
    let homes = Homes::new();
    homes.campaign();
    for (file, field, bad) in [
        ("deep.json", "/persistent/guild_rank", json!(0)),
        (
            "deep.json",
            "/persistent/fracture_zone_cap",
            json!(u32::MAX),
        ),
        (
            "deep.json",
            "/persistent/deepest_layer_reached",
            json!(u32::MAX),
        ),
        (
            "deep.json",
            "/prestige/active_missions/0/layer",
            json!(u32::MAX),
        ),
        (
            "deep.json",
            "/prestige/active_missions/0/pending_event_index",
            json!(42),
        ),
        (
            "deep.json",
            "/prestige/roster",
            json!([{"status":{"Injured":{"missions_remaining":u32::MAX}}}]),
        ),
        ("loom.json", "/persistent/version", json!(300)),
        ("loom.json", "/persistent/nodes", json!([])),
        ("enhancement.json", "/levels/0", json!(99)),
    ] {
        let p = homes.cli.join(file);
        let original = fs::read(&p).unwrap();
        edit(&p, |v| *v.pointer_mut(field).unwrap() = bad);
        assert!(inspect(&homes.cli).is_err(), "{field}");
        fs::write(&p, original).unwrap();
    }
}

#[test]
fn duplicate_heroes_do_not_merge_and_single_file_still_works() {
    let homes = Homes::new();
    let a = homes.save("Ash Vale");
    let b = homes.save("Rowan");
    let raw = fs::read(&b).unwrap();
    edit(&b, |v| v["character_name"] = json!("ash_vale"));
    assert!(inspect(&homes.cli).is_err());
    assert!(inspect(&a).is_ok());
    let one: Value = serde_json::from_slice(&fs::read(&a).unwrap()).unwrap();
    fs::write(&b, raw).unwrap();
    edit(&b, |v| v["character_id"] = one["character_id"].clone());
    assert!(inspect(&homes.cli).is_err());
    assert!(inspect(&b).is_ok());
    homes.save("Rowan");
    homes.save("Zephyr");
    assert!(inspect(&homes.cli).is_ok());
    homes.save("Gale");
    assert!(inspect(&homes.cli).is_err());
    assert!(inspect(&a).is_ok());
}

#[test]
fn changed_files_or_new_shared_progress_require_a_new_preview() {
    let homes = Homes::new();
    let p = homes.save("Ember");
    let frozen = inspect(&p).unwrap();
    let bytes = fs::read(&p).unwrap();
    edit(&p, |v| v["character_level"] = json!(5));
    assert_eq!(frozen.publish(&homes.root), Err(CHANGED.into()));
    fs::write(&p, bytes).unwrap();
    let frozen = inspect(&p).unwrap();
    fs::write(homes.cli.join("haven.json"), corpus("haven.json")).unwrap();
    assert_eq!(frozen.publish(&homes.root), Err(CHANGED.into()));
    let frozen = inspect(&homes.cli).unwrap();
    fs::remove_file(p).unwrap();
    assert_eq!(frozen.publish(&homes.root), Err(CHANGED.into()));
    assert_eq!(fs::read_dir(&homes.root).unwrap().count(), 0);
}

#[test]
fn refuses_overlapping_paths_and_linked_files_without_modifying_either_account() {
    let homes = Homes::new();
    let hero = homes.save("Wren");
    let original = contents(&homes.cli);
    let link = homes.tmp.join("alias");
    symlink(&homes.cli, &link).unwrap();
    assert!(inspect(&link).is_err());
    assert!(inspect(&link.join("wren.json")).is_err());
    assert!(inspect(&link.join("")).is_err());
    let alias = homes.tmp.join("parent-link");
    symlink(&homes.tmp, &alias).unwrap();
    assert!(inspect(&alias.join("CLI saves")).is_err());
    let s = inspect(&homes.cli).unwrap();
    let nested = homes.cli.join("nested");
    fs::create_dir(&nested).unwrap();
    assert!(s.publish(&alias.join("QuestProfiles")).is_err());
    for dest in [&homes.cli, &nested, &homes.tmp, &link] {
        assert!(s.publish(dest).is_err());
    }
    let file_link = homes.cli.join("alias.json");
    symlink(&hero, &file_link).unwrap();
    assert!(inspect(&file_link).is_err());
    assert!(inspect(&homes.cli).is_err());
    assert!(s.publish(&homes.root).is_err());
    fs::remove_file(file_link).unwrap();
    let shared_link = homes.cli.join("haven.json");
    symlink(&hero, &shared_link).unwrap();
    assert!(inspect(&hero).is_err());
    fs::remove_file(shared_link).unwrap();
    let hard = homes.tmp.join("hard.json");
    fs::hard_link(&hero, &hard).unwrap();
    assert!(inspect(&hero).is_err());
    fs::remove_file(hard).unwrap();
    assert_eq!(
        contents(&homes.cli).values().next().unwrap().1,
        original.values().next().unwrap().1
    );
    assert_eq!(fs::read_dir(&homes.root).unwrap().count(), 0);
}

#[test]
fn private_staging_rollback_exclusive_publish_and_repeated_copies() {
    let homes = Homes::new();
    homes.save("Lake");
    let s = inspect(&homes.cli).unwrap();
    let root = Folder::open(&homes.root).unwrap();
    fs::create_dir(homes.root.join("import-1")).unwrap();
    let existing = fs::metadata(homes.root.join("import-1")).unwrap().ino();
    let mut stage = Staging::new(&root).unwrap();
    stage.write("lake.json", b"initial").unwrap();
    assert!(stage.write("lake.json", b"replacement").is_err());
    assert!(stage.write("../escape.json", b"escape").is_err());
    assert!(stage.finish("import-1").is_err());
    assert_eq!(
        fs::metadata(homes.root.join("import-1")).unwrap().ino(),
        existing
    );
    assert_eq!(fs::read_dir(&homes.root).unwrap().count(), 1);
    let a = homes.publish(&s);
    let b = homes.publish(&s);
    assert_ne!(a, b);
    assert_eq!(fs::read_dir(&homes.root).unwrap().count(), 3);
    assert_eq!(
        fs::read(a.join("lake.json")).unwrap(),
        fs::read(b.join("lake.json")).unwrap()
    );
}

#[test]
fn no_device_reads_or_oversized_allocations() {
    let homes = Homes::new();
    homes.save("Lark");
    let odd = homes.cli.join("odd.json");
    fs::create_dir(&odd).unwrap();
    assert!(inspect(&homes.cli).is_err());
    fs::remove_dir(&odd).unwrap();
    let f = fs::File::create(&odd).unwrap();
    f.set_len(FILE_LIMIT + 1).unwrap();
    assert!(inspect(&homes.cli).is_err());
    assert!(inspect(&odd).is_err());
    assert!(inspect(&homes.cli.join("lark.json")).is_ok());
    assert!(inspect(&homes.tmp.join("missing")).is_err());
    assert!(!homes.tmp.join("missing").exists());
}

fn press(session: &mut crate::Session, key: &str) -> Value {
    session.with_files(|s| s.input(key));
    session.with_files(|s| {
        s.render(Vec::new());
        serde_json::from_slice(s.frame.as_bytes()).unwrap()
    })
}

#[test]
fn unreal_roster_continues_cli_once_without_touching_same_named_local_hero() {
    use quest::{
        character::AttributeType,
        core::{offline::calculate_offline_xp, xp::xp_for_next_level},
        input::GameOverlay,
    };
    let homes = Homes::new();
    let filename = "ember_vale.json";
    let setup = |path: &Path, kills: u64| {
        with_save_dir(path, || {
            let manager = CharacterManager::new().unwrap();
            let s = fixtures::fresh("Ember Vale", 0);
            manager.save_character(&s).unwrap();
            let account = quest::Achievements {
                total_kills: kills,
                ..Default::default()
            };
            quest::achievements::save_achievements(&account).unwrap();
            s
        })
    };
    let cli_hero = setup(&homes.cli, 986);
    let local_hero = setup(&homes.root, 12);
    assert_ne!(cli_hero.character_id, local_hero.character_id);
    // A long absence exercises the original offline cap. Only edit the
    // synthetic source, before the first preview has captured its bytes.
    let saved = Utc::now().timestamp() - 8 * 24 * 3600;
    edit(&homes.cli.join(filename), |v| {
        v["last_save_time"] = json!(saved)
    });
    let cli_before = contents(&homes.cli);
    let local_before = contents(&homes.root);
    let open = || {
        let mut s = crate::Session::new();
        s.start_roster_from(&homes.root, homes.cli.clone(), false)
            .unwrap();
        s
    };
    let mut s = open();
    assert_eq!(s.achievements.total_kills, 12);
    let picker = press(&mut s, "Tab");
    let row = &picker["panel"]["accounts"];
    assert_eq!(row["details"]["heroes"][0]["name"], "Ember Vale");
    assert_eq!(row["details"]["shared"], json!(["Achievements"]));
    assert_eq!(row["enabled"], true);
    assert_eq!(press(&mut s, "Enter")["panel"]["accounts"]["confirm"], true);
    assert_eq!(fs::read_dir(&homes.root).unwrap().count(), 2);
    assert_eq!(
        press(&mut s, "Escape")["panel"]["accounts"]["confirm"],
        false
    );
    assert_eq!(contents(&homes.root), local_before);
    press(&mut s, "Enter");
    let lobby = press(&mut s, "Enter");
    assert_eq!(lobby["panel"]["lobby"]["heroes"][0]["level"], 1);
    assert_eq!(s.achievements.total_kills, 986);
    let copied = s.with_files(|_| quest::core::paths::get_quest_dir().unwrap());
    assert_eq!(copied.parent(), Some(homes.root.as_path()));
    let read_copy = || {
        CharacterManager::with_dir(copied.clone())
            .unwrap()
            .load_character(filename)
            .unwrap()
    };
    let pre = read_copy();
    assert_eq!(pre.character_id, cli_hero.character_id);
    assert_eq!(pre.last_save_time, saved);
    assert_eq!(pre.character_xp, cli_hero.character_xp);
    // Neither the preview nor confirming the import awards offline XP.
    assert_eq!(
        fs::read(copied.join(filename)).unwrap(),
        fs::read(homes.cli.join(filename)).unwrap()
    );
    let first = press(&mut s, "Enter");
    assert_eq!(first["panel"]["decision"]["mode"], "OfflineWelcome");
    let GameOverlay::OfflineWelcome { report } = &s.ui.overlay else {
        panic!("No offline report")
    };
    let expected = calculate_offline_xp(
        report.elapsed_seconds,
        pre.prestige_rank,
        pre.attributes.modifier(AttributeType::Wisdom),
        pre.attributes.modifier(AttributeType::Charisma),
        0.0,
    ) as u64;
    assert!(report.elapsed_seconds >= 8 * 24 * 3600);
    assert_eq!(report.xp_gained, expected);
    assert!(report.level_after > report.level_before);
    let credited = read_copy();
    let spent: u64 = (pre.character_level..credited.character_level)
        .map(xp_for_next_level)
        .sum();
    assert_eq!(spent + credited.character_xp, pre.character_xp + expected);
    assert!(credited.last_save_time > saved);
    // Even closing during the welcome screen cannot replay the same credit.
    drop(s);
    let mut resumed = open();
    assert_eq!(resumed.achievements.total_kills, 986);
    let next = press(&mut resumed, "Enter");
    assert_ne!(next["panel"]["decision"]["mode"], "OfflineWelcome");
    assert!(resumed.ui.profiles.lobby.is_none());
    assert_eq!(resumed.state.character_id, cli_hero.character_id);
    assert_eq!(resumed.state.character_level, credited.character_level);
    assert_eq!(resumed.state.character_xp, credited.character_xp);
    drop(resumed);
    let mut switch = open();
    press(&mut switch, "Tab");
    press(&mut switch, "Down");
    let local = press(&mut switch, "Enter");
    assert_eq!(local["panel"]["lobby"]["heroes"][0]["level"], 1);
    assert_eq!(switch.achievements.total_kills, 12);
    assert_eq!(
        switch.with_files(|_| quest::core::paths::get_quest_dir().unwrap()),
        homes.root
    );
    assert_eq!(contents(&homes.root), local_before);
    assert_eq!(contents(&homes.cli), cli_before);
}

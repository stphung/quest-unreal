//! All paths are synthetic. Only the read-only, versioned compatibility
//! corpus is read from outside the test's private directory.
use super::{storage::identity, *};
use crate::disk::{allow_writes, assert_mode, private_dir, symlink, unlink_dir};
use quest::{
    core::{
        clock::{self, UtcTime},
        paths::with_save_dir,
    },
    fixtures,
};
use rand::{rngs::StdRng, SeedableRng};
use std::collections::BTreeMap;

struct Homes {
    tmp: PathBuf,
    cli: PathBuf,
    root: PathBuf,
}
impl Homes {
    fn new() -> Self {
        let tmp = std::env::temp_dir().join(format!("quest-copy-{:032x}", rand::random::<u128>()));
        private_dir(&tmp);
        // The roster opens the full path there. Compare with the same one.
        #[cfg(windows)]
        let tmp = tmp.canonicalize().unwrap();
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
            assert!(quest::main_helpers::persistence::save_files(
                &m,
                &state,
                &a,
                &fixtures::haven_built(),
                &e,
                &fixtures::deep_state_active(UtcTime::now()),
                &fixtures::loom_state_with_shuttle(),
            ));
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
        .join("../../QuestCore/tests/fixtures/saves/v1")
        .join(name);
    fs::read(path).unwrap()
}

#[test]
fn real_cli_account_keeps_exact_bytes_timers_and_all_shared_progress() {
    let homes = Homes::new();
    let older = homes.save("Scout");
    let hero = homes.campaign();
    // Production save_character uses clock::now_secs(). Set a known offline age.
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
    assert_mode(&path, 0o700);
    let copy = contents(&path);
    assert_eq!(before.len(), copy.len());
    for (name, (source, original)) in &before {
        let (dest, copied) = &copy[name];
        assert_eq!(original, copied);
        assert_ne!(source.id, dest.id);
        assert_mode(&path.join(name), 0o600);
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
        assert_eq!(quest::deep::load_deep().session.active_missions.len(), 1);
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
fn legacy_loom_import_keeps_the_timestamp_before_a_later_hero_rename() {
    let homes = Homes::new();
    let hero = homes.campaign();
    let loom = homes.cli.join("loom.json");
    edit(&hero, |v| v["last_save_time"] = json!(1_700_003_600_i64));
    edit(&loom, |v| {
        v["persistent"]
            .as_object_mut()
            .unwrap()
            .remove("advanced_to_ms");
    });
    fs::File::options()
        .write(true)
        .open(&loom)
        .unwrap()
        .set_modified(UNIX_EPOCH + std::time::Duration::from_secs(1_700_000_000))
        .unwrap();
    let original = inventory(&homes.cli);
    for source in [&hero, &homes.cli] {
        let copy = homes.publish(&inspect(source).unwrap());
        assert_eq!(
            fs::read(copy.join("loom.json")).unwrap(),
            fs::read(&loom).unwrap()
        );
        let loaded = with_save_dir(&copy, quest::loom::load_loom);
        assert_eq!(loaded.persistent.advanced_to_ms, 1_700_000_000_000);
    }
    assert_eq!(inventory(&homes.cli), original);
}

#[test]
fn imported_prestige_and_attributes_keep_all_64_bits() {
    let homes = Homes::new();
    let path = homes.save("Oak");
    for rank in [u64::from(u32::MAX), 5_000_000_000, u64::MAX] {
        edit(&path, |v| {
            v["prestige_rank"] = json!(rank);
            v["attributes"]["values"][0] = json!(5_000_000_000_u64);
        });
        let original = fs::read(&path).unwrap();
        let snapshot = inspect(&path).unwrap();
        assert_eq!(snapshot.preview()["heroes"][0]["rank"], rank);
        let copy = homes.publish(&snapshot);
        let files = Writable::open(&copy).unwrap();
        assert_eq!(files.heroes().unwrap()[0].prestige_rank, rank);
        assert_eq!(fs::read(copy.join("oak.json")).unwrap(), original);
    }
}

#[test]
fn invalid_hero_progress_cannot_reach_the_game() {
    let homes = Homes::new();
    let hero = homes.campaign();
    let bytes = fs::read(&hero).unwrap();
    for (field, bad) in [
        ("/version", json!(999)),
        ("/character_name", json!("../clobber")),
        ("/character_name", json!("Loo/m")),
        ("/character_id", json!("")),
        ("/character_level", json!(0)),
        ("/character_xp", json!(u64::MAX)),
        ("/prestige_rank", json!(-1)),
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
        ("loom.json", "/persistent/advanced_to_ms", json!(i64::MIN)),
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
    let existing = identity(&homes.root.join("import-1"));
    let mut stage = Staging::new(&root).unwrap();
    stage.write("lake.json", b"initial").unwrap();
    assert!(stage.write("lake.json", b"replacement").is_err());
    assert!(stage.write("../escape.json", b"escape").is_err());
    assert!(stage.finish("import-1").is_err());
    assert_eq!(identity(&homes.root.join("import-1")), existing);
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

fn roster(homes: &Homes) -> crate::Session {
    let mut game = crate::Session::new();
    game.start_roster_from(&homes.root, homes.cli.clone(), false)
        .unwrap();
    game
}

fn import(game: &mut crate::Session) -> PathBuf {
    press(game, "Tab");
    press(game, "Text:i");
    let review = press(game, "Enter");
    assert_eq!(review["panel"]["accounts"]["confirm"], true);
    let create = if review["panel"]["accounts"]["duplicate"] == true {
        "Text:c"
    } else {
        "Enter"
    };
    assert_eq!(press(game, create)["panel"]["accounts"]["copyReady"], true);
    let ready = press(game, "Enter");
    assert_eq!(ready["panel"]["lobby"]["readOnly"], false);
    game.with_files(|_| quest::core::paths::get_quest_dir().unwrap())
}

#[test]
fn shared_only_cli_account_survives_import_creation_and_reopen() {
    let homes = Homes::new();
    homes.campaign();
    let manager = CharacterManager::with_dir(homes.cli.clone()).unwrap();
    manager.delete_character("iris_frost.json").unwrap();
    assert!(manager.list_characters().unwrap().is_empty());
    let original = contents(&homes.cli);
    assert_eq!(original.len(), SHARED.len());

    // Give the local account the same name as the future new hero.
    let local = CharacterManager::with_dir(homes.root.clone()).unwrap();
    local.save_character(&fixtures::fresh("Rowan", 0)).unwrap();
    let existing = contents(&homes.root);
    let mut game = roster(&homes);
    let preview = press(&mut game, "Tab");
    let row = &preview["panel"]["accounts"];
    assert_eq!(row["enabled"], true);
    assert_eq!(row["details"]["sharedOnly"], true);
    assert_eq!(row["details"]["heroes"], json!([]));
    assert_eq!(row["details"]["missing"], json!([]));
    assert_eq!(row["details"]["warnings"], json!([]));
    assert_eq!(
        row["details"]["shared"].as_array().unwrap().len(),
        SHARED.len()
    );
    let confirm = press(&mut game, "Enter");
    assert_eq!(confirm["panel"]["accounts"]["confirm"], true);
    assert_eq!(contents(&homes.root), existing);
    assert_eq!(fs::read_dir(&homes.root).unwrap().count(), existing.len());

    assert_eq!(
        press(&mut game, "Enter")["panel"]["accounts"]["copyReady"],
        true
    );
    assert!(!homes.root.join(".active-account").exists());
    let opened = press(&mut game, "Enter");
    let lobby = &opened["panel"]["lobby"];
    assert_eq!(lobby["page"], "create");
    assert_eq!(lobby["firstLaunch"], true);
    assert_eq!(lobby["canSwitch"], true);
    assert_eq!(lobby["readOnly"], false);
    assert_eq!(lobby["enhancements"][1], 8);
    assert!(lobby["notice"].as_str().unwrap().contains("Create a hero"));
    let dir = game.with_files(|_| quest::core::paths::get_quest_dir().unwrap());
    assert_eq!(dir.parent(), Some(homes.root.as_path()));
    assert_mode(&dir, 0o700);
    let imported = contents(&dir);
    assert_eq!(imported.len(), original.len());
    for (name, (stamp, data)) in &original {
        let (copy, bytes) = &imported[name];
        assert_ne!(copy.id, stamp.id);
        assert_eq!(bytes, data);
        assert_mode(&dir.join(name), 0o600);
    }

    for c in "Rowan".chars() {
        press(&mut game, &format!("Text:{c}"));
    }
    let named = press(&mut game, "Enter");
    assert_eq!(named["panel"]["lobby"]["heroes"][0]["name"], "Rowan");
    let mut created = contents(&dir);
    assert!(created.remove(OsStr::new("rowan.json")).is_some());
    assert_eq!(created, imported, "creating a hero touched shared files");
    let first = press(&mut game, "Enter");
    assert_eq!(first["hero"], "Rowan");
    assert_eq!(first["level"], 1);
    assert_eq!(first["saveWarning"], "");
    assert_ne!(
        game.state.character_id,
        local.load_character("rowan.json").unwrap().character_id
    );
    drop(game);

    let mut game = roster(&homes);
    assert_eq!(press(&mut game, "Enter")["hero"], "Rowan");
    assert_eq!(game.achievements.total_kills, 986);
    assert!(game.haven.discovered);
    assert_eq!(game.enhancement.levels[1], 8);
    assert_eq!(game.deep.session.active_missions.len(), 1);
    assert_eq!(game.loom.persistent.shuttles.len(), 1);
    assert_eq!(contents(&homes.cli), original);
    assert_eq!(contents(&homes.root), existing);
    if std::env::var("QUEST_CAPTURE_FIXTURES").as_deref() == Ok("1") {
        let out = Path::new("../Saved/ArtReview");
        fs::create_dir_all(out).unwrap();
        let mut frames = json!({"SharedPreview":preview,"SharedConfirm":confirm,
            "SharedCreate":opened,"SharedHero":named});
        for label in ["SharedPreview", "SharedConfirm"] {
            frames[label]["panel"]["accounts"]["source"] = json!("~/.quest");
        }
        fs::write(out.join("SharedAccount.json"), frames.to_string()).unwrap();
    }
}

#[test]
fn shared_only_requires_valid_account_data_and_no_skipped_heroes() {
    let homes = Homes::new();
    assert!(inspect(&homes.cli).is_err());
    let shared = homes.cli.join("achievements.json");
    fs::write(&shared, b"{").unwrap();
    assert!(inspect(&homes.cli).is_err());
    fs::write(&shared, corpus("achievements.json")).unwrap();
    assert!(
        inspect(&shared).is_err(),
        "a shared file alone is not a hero"
    );
    let clean = inspect(&homes.cli).unwrap();
    assert_eq!(clean.preview()["shared"], json!(["Achievements"]));
    assert!(clean.shared_only());
    fs::write(homes.cli.join(".cloud.json"), b"ignored private settings").unwrap();
    assert!(inspect(&homes.cli).unwrap().shared_only());
    let hidden = homes.cli.join(".scout.json");
    fs::write(&hidden, corpus("fresh.json")).unwrap();
    assert!(inspect(&homes.cli).is_err(), "hidden hero");
    fs::remove_file(hidden).unwrap();
    let hero = homes.save("Scout");
    assert!(
        clean.publish(&homes.root).is_err(),
        "new hero since preview"
    );
    assert_eq!(inspect(&homes.cli).unwrap().preview()["sharedOnly"], false);
    edit(&hero, |v| v["vessel_launched"] = json!(true));
    assert!(inspect(&homes.cli).is_err(), "unsupported hero");
    for bad in [
        b"{".as_slice(),
        b"{}",
        br#"{"character_id":"truncated"}"#,
        br#"{"character_name":"Scout"}"#,
    ] {
        fs::write(&hero, bad).unwrap();
        let before = contents(&homes.cli);
        assert!(inspect(&homes.cli).is_err());
        let mut game = roster(&homes);
        assert_eq!(
            press(&mut game, "Tab")["panel"]["accounts"]["enabled"],
            false
        );
        press(&mut game, "Enter");
        press(&mut game, "Enter");
        assert_eq!(contents(&homes.cli), before);
        assert_eq!(fs::read_dir(&homes.root).unwrap().count(), 0);
    }
}

#[test]
fn unsafe_roots_and_ancestors_are_never_created_or_opened_for_play() {
    let homes = Homes::new();
    let hero = homes.save("Rowan");
    let before = contents(&homes.cli);
    let link = homes.tmp.join("redirect");
    symlink(&homes.cli, &link).unwrap();
    let nested = homes.cli.join("Saved/QuestProfiles");
    for destination in [
        &homes.cli,
        &nested,
        &link,
        &link.join("Saved/QuestProfiles"),
    ] {
        let mut s = crate::Session::new();
        assert!(s
            .start_roster_from(destination, homes.cli.clone(), false)
            .is_err());
    }
    assert!(prepare_root(&homes.cli, &hero).is_err());
    assert!(prepare_root(&nested, &hero).is_err());
    assert!(prepare_root(&nested, &link.join("rowan.json")).is_err());
    assert!(prepare_root(&homes.tmp.join(".quest/Saved/QuestProfiles"), &homes.cli).is_err());
    assert!(!homes.tmp.join(".quest").exists());
    assert!(!homes.cli.join("Saved").exists());
    assert_eq!(before, contents(&homes.cli));
}

#[test]
fn standalone_export_accepts_an_unrelated_downloads_or_workspace_folder() {
    let homes = Homes::new();
    let hero = homes.save("Scout");
    for (folder, repeated) in [("Downloads", false), ("workspace", true)] {
        let source = homes.tmp.join(folder);
        fs::create_dir(&source).unwrap();
        let file = source.join("My character.json");
        fs::copy(&hero, &file).unwrap();
        fs::write(source.join("unrelated.json"), b"not a profile").unwrap();
        let before = contents(&source);
        let base = homes.tmp.join("game/Saved/QuestProfiles");
        let mut game = crate::Session::new();
        game.start_roster_from(&base, file, true).unwrap();
        let preview = press(&mut game, "");
        let details = &preview["panel"]["accounts"]["details"];
        assert_eq!(details["heroes"][0]["name"], "Scout");
        assert_eq!(details["warnings"], json!([]));
        assert_eq!(
            press(&mut game, "Enter")["panel"]["accounts"]["confirm"],
            true
        );
        assert_eq!(preview["panel"]["accounts"]["duplicate"], repeated);
        let approve = if repeated { "Text:c" } else { "Enter" };
        assert_eq!(
            press(&mut game, approve)["panel"]["accounts"]["copyReady"],
            true
        );
        let copied = press(&mut game, "Enter");
        assert_eq!(copied["panel"]["lobby"]["heroes"][0]["name"], "Scout");
        assert_eq!(contents(&source), before);
    }
}

#[test]
fn loose_hero_above_the_project_is_distinct_from_importing_its_folder() {
    let homes = Homes::new();
    let hero = homes.save("Scout");
    let home = homes.tmp.join("Home");
    let workspace = home.join("workspace");
    let project = workspace.join("quest-unreal/Unreal");
    fs::create_dir_all(&project).unwrap();
    let base = project.join("Saved/QuestProfiles");
    for (folder, repeated) in [(&home, false), (&workspace, true)] {
        let export = folder.join("Quest export.json");
        fs::copy(&hero, &export).unwrap();
        fs::write(
            folder.join("achievements.json"),
            corpus("achievements.json"),
        )
        .unwrap();
        fs::write(folder.join("unrelated.json"), b"not a profile").unwrap();
        let original = contents(folder);
        let mut game = crate::Session::new();
        game.start_roster_from(&base, export.clone(), true).unwrap();
        let preview = press(&mut game, "");
        let details = &preview["panel"]["accounts"]["details"];
        assert_eq!(details["heroes"][0]["name"], "Scout");
        assert_eq!(details["shared"], json!(["Achievements"]));
        assert_eq!(details["missing"].as_array().unwrap().len(), 4);
        assert_eq!(details["warnings"], json!([]));

        // Whole-folder selection is still disallowed in either direction.
        assert!(prepare_root(&base, folder).is_err());
        assert!(inspect(folder).unwrap().publish(&base).is_err());
        let blocked = press(&mut game, &format!("QuestImport:{}", folder.display()));
        assert_eq!(blocked["panel"]["accounts"]["enabled"], false);
        press(&mut game, &format!("QuestImport:{}", export.display()));
        assert_eq!(
            press(&mut game, "Enter")["panel"]["accounts"]["confirm"],
            true
        );
        assert_eq!(preview["panel"]["accounts"]["duplicate"], repeated);
        let approve = if repeated { "Text:c" } else { "Enter" };
        assert_eq!(
            press(&mut game, approve)["panel"]["accounts"]["copyReady"],
            true
        );
        let ready = press(&mut game, "Enter");
        assert_eq!(ready["panel"]["lobby"]["heroes"][0]["name"], "Scout");
        let copied = game.with_files(|_| quest::core::paths::get_quest_dir().unwrap());
        assert_eq!(copied.parent(), Some(base.as_path()));
        assert_eq!(
            fs::read(copied.join("scout.json")).unwrap(),
            fs::read(&hero).unwrap()
        );
        assert_eq!(
            fs::read(copied.join("achievements.json")).unwrap(),
            corpus("achievements.json")
        );
        assert_eq!(contents(&copied).len(), 2);
        press(&mut game, "Tab");
        let nested = press(
            &mut game,
            &format!("QuestImport:{}/scout.json", copied.display()),
        );
        assert_eq!(nested["panel"]["accounts"]["enabled"], false);
        assert_eq!(contents(folder), original);
    }
}

#[test]
fn moved_or_malformed_export_stays_in_the_picker_until_reselected() {
    let homes = Homes::new();
    let hero = homes.save("Scout");
    let export = homes.tmp.join("backup.json");
    let moved = homes.tmp.join("renamed.json");
    let project = homes.tmp.join("game");
    fs::create_dir(&project).unwrap();
    let base = project.join("Saved/QuestProfiles");
    let mut game = crate::Session::new();
    game.start_roster_from(&base, export.clone(), true).unwrap();
    let missing = press(&mut game, "");
    let pane = &missing["panel"]["accounts"];
    assert_eq!(pane["enabled"], false);
    assert!(pane["warning"].as_str().unwrap().contains("Cannot find"));
    fs::write(&export, b"{incomplete").unwrap();
    assert_eq!(press(&mut game, "R")["panel"]["accounts"]["enabled"], false);
    fs::copy(&hero, &export).unwrap();
    assert_eq!(press(&mut game, "R")["panel"]["accounts"]["enabled"], true);
    assert_eq!(
        press(&mut game, "Enter")["panel"]["accounts"]["confirm"],
        true
    );
    fs::rename(&export, &moved).unwrap();
    let stale = press(&mut game, "Enter");
    assert_eq!(stale["panel"]["accounts"]["warning"], CHANGED);
    assert_eq!(stale["panel"]["accounts"]["enabled"], false);
    assert_eq!(fs::read_dir(&base).unwrap().count(), 0);
    let retry = press(&mut game, &format!("QuestImport:{}", moved.display()));
    assert_eq!(retry["panel"]["accounts"]["enabled"], true);
    assert_eq!(retry["panel"]["accounts"]["confirm"], false);
    assert_eq!(fs::read(&moved).unwrap(), fs::read(&hero).unwrap());
}

#[test]
fn terminal_roots_remain_protected_when_reviewing_another_export() {
    // Test actual boot flags in a child so environment changes never leak
    // to a concurrent session. Both the home and the project are disposable.
    const CHILD: &str = "QUEST_TEST_IMPORT_ROOT";
    if let Ok(scenario) = std::env::var(CHILD) {
        // Windows reports the short form of the folder it was given.
        let temp = std::env::current_dir().unwrap().canonicalize().unwrap();
        assert_eq!(
            temp.parent(),
            Some(std::env::temp_dir().canonicalize().unwrap().as_path())
        );
        assert!(temp
            .file_name()
            .unwrap()
            .to_str()
            .unwrap()
            .strip_prefix("quest-copy-")
            .is_some_and(|id| id.len() == 32 && id.bytes().all(|b| b.is_ascii_hexdigit())));
        let workspace = temp.join("workspace");
        let base = workspace.join("game/Unreal/Saved/QuestProfiles");
        assert_eq!(quest::core::paths::get_quest_dir().unwrap(), base);
        assert_eq!(configured_source(), temp.join("CLI saves/scout.json"));
        let mut game = crate::Session::new();
        game.resume().unwrap();
        if scenario == "redirect" {
            // The terminal root moves after preview and before confirmation.
            assert_eq!(
                press(&mut game, "Enter")["panel"]["accounts"]["confirm"],
                true
            );
            let alias = temp.join("moving");
            unlink_dir(&alias);
            symlink(&workspace, &alias).unwrap();
            let blocked = press(&mut game, "Enter");
            let pane = &blocked["panel"]["accounts"];
            assert_eq!(pane["enabled"], false);
            assert!(pane["warning"].as_str().unwrap().contains("terminal"));
            assert!(game.ui.profiles.files.as_ref().unwrap().check().is_err());
            assert!(Writable::open(&base).is_err());
            assert!(remember(&base, ".active-account", "local").is_err());
            press(&mut game, "Down");
            assert!(press(&mut game, "Enter")["panel"]["accounts"]["warning"]
                .as_str()
                .unwrap()
                .contains("terminal"));
            assert_eq!(fs::read_dir(base).unwrap().count(), 0);
            return;
        }
        for key in ["", "Tab", "N", "Enter"] {
            let frame = press(&mut game, key);
            let lobby = &frame["panel"]["lobby"];
            assert_eq!(lobby["readOnly"], true);
            assert_eq!(lobby["canSwitch"], false);
            assert_eq!(lobby["canCreate"], false);
            assert!(frame["saveWarning"].as_str().unwrap().contains("terminal"));
        }
        assert!(game.library.is_none() && game.ui.profiles.files.is_none());
        press(&mut game, "Escape");
        assert!(game.ui.quit);
        game.save();
        assert!(!base.parent().unwrap().exists());
        return;
    }
    let homes = Homes::new();
    let hero = homes.save("Scout");
    let original = contents(&homes.cli);
    let temp = homes.tmp.canonicalize().unwrap();
    let workspace = temp.join("workspace");
    let project = workspace.join("game/Unreal");
    fs::create_dir_all(&project).unwrap();
    symlink(&workspace, temp.join("alias")).unwrap();
    symlink(&homes.cli, temp.join("moving")).unwrap();
    for (scenario, terminal, configured) in [
        ("custom", "workspace", "CLI saves"),
        ("alias", "alias", "CLI saves"),
        (
            "alias with missing suffix",
            "alias/game/Unreal/Saved",
            "CLI saves",
        ),
        ("override", "CLI saves", "alias"),
        ("redirect", "moving", "CLI saves"),
    ] {
        let result = std::process::Command::new(std::env::current_exe().unwrap())
            .args([
                "--exact",
                "cli_save::tests::terminal_roots_remain_protected_when_reviewing_another_export",
            ])
            .current_dir(&temp)
            .env(CHILD, scenario)
            .env("HOME", &temp)
            .env("USERPROFILE", &temp)
            .env("QUEST_DIR", project.join("Saved/QuestProfiles"))
            .env("QUEST_UNREAL_SAVE", "1")
            .env("QUEST_UNREAL_ROSTER", "1")
            .env("QUEST_IMPORT_REVIEW", "1")
            .env("QUEST_IMPORT_SOURCE", hero.canonicalize().unwrap())
            .env("QUEST_TERMINAL_ROOT", temp.join(terminal))
            .env("QUEST_CLI_DIR", temp.join(configured))
            .output()
            .unwrap();
        let out = String::from_utf8_lossy(&result.stdout);
        assert!(
            result.status.success() && out.contains("1 passed"),
            "{scenario}: {out} {}",
            String::from_utf8_lossy(&result.stderr)
        );
        assert_eq!(original, contents(&homes.cli));
    }
}

#[test]
fn malformed_shared_files_protect_valid_siblings_and_still_allow_switch_or_import() {
    let homes = Homes::new();
    homes.save("Aurora");
    let original = CharacterManager::with_dir(homes.root.clone()).unwrap();
    original
        .save_character(&fixtures::fresh("Briar", 0))
        .unwrap();
    let broken = homes.root.join("achievements.json");
    fs::write(&broken, b"{incomplete").unwrap();
    let before = contents(&homes.root);
    let mut s = roster(&homes);
    for key in ["Enter", "N", "R", "D", "A", "Enter"] {
        let page = press(&mut s, key);
        assert_eq!(page["panel"]["lobby"]["readOnly"], true);
        assert!(page["saveWarning"].as_str().unwrap().contains("shared"));
    }
    let dest = import(&mut s);
    assert_eq!(dest.parent(), Some(homes.root.as_path()));
    assert_eq!(press(&mut s, "Enter")["hero"], "Aurora");
    assert_eq!(before, contents(&homes.root));

    // A damaged imported copy must not endanger the repaired local account.
    fs::write(&broken, corpus("achievements.json")).unwrap();
    fs::write(dest.join("haven.json"), b"bad account").unwrap();
    let damaged = contents(&dest);
    let mut switched = roster(&homes);
    let local = press(&mut switched, "");
    assert_eq!(local["panel"]["lobby"]["heroes"][0]["name"], "Briar");
    assert_eq!(local["panel"]["lobby"]["readOnly"], false);
    press(&mut switched, "Tab");
    assert_eq!(
        press(&mut switched, "Down")["panel"]["accounts"]["enabled"],
        false
    );
    assert!(
        press(&mut switched, "Enter")["panel"]["accounts"]["warning"]
            .as_str()
            .unwrap()
            .contains("shared")
    );
    press(&mut switched, "Escape");
    assert_eq!(press(&mut switched, "Enter")["hero"], "Briar");
    assert_eq!(contents(&dest), damaged);
}

#[test]
fn links_in_existing_accounts_and_after_selection_never_redirect_writes() {
    let homes = Homes::new();
    let source = homes.save("Scout");
    let raw = fs::read(&source).unwrap();
    let target = homes.root.join("scout.json");
    for hard in [false, true] {
        if hard {
            fs::hard_link(&source, &target).unwrap()
        } else {
            symlink(&source, &target).unwrap()
        }
        let mut s = roster(&homes);
        let page = press(&mut s, "Enter");
        assert_eq!(page["panel"]["lobby"]["readOnly"], true);
        assert_eq!(raw, fs::read(&source).unwrap());
        fs::remove_file(&target).unwrap();
    }
    let mut s = roster(&homes);
    let copy = import(&mut s);
    let original = contents(&homes.cli);
    press(&mut s, "Enter");
    let seen = fs::read(copy.join("scout.json")).unwrap();
    let achievements = copy.join("achievements.json");
    fs::remove_file(&achievements).unwrap();
    symlink(&source, &achievements).unwrap();
    s.state.character_level += 2;
    s.with_files(crate::Session::save);
    assert!(!s.ui.profiles.save_warning.is_empty());
    assert!(achievements.is_symlink());
    assert_eq!(seen, fs::read(copy.join("scout.json")).unwrap());
    assert_eq!(original, contents(&homes.cli));
}

#[test]
fn mismatched_names_and_incomplete_writes_leave_every_existing_file_intact() {
    let homes = Homes::new();
    let source = homes.save("Oak");
    for name in ["oak.json", "other.json"] {
        fs::copy(&source, homes.root.join(name)).unwrap();
    }
    let before = contents(&homes.root);
    assert!(Writable::open(&homes.root).is_err());
    assert_eq!(before, contents(&homes.root));
    fs::remove_file(homes.root.join("other.json")).unwrap();
    let mut files = Writable::open(&homes.root).unwrap();
    let before = contents(&homes.root);
    let outputs = ["oak.json".into(), "achievements.json".into()];
    for incomplete in [false, true] {
        let result = files.change(None, &outputs, |manager| {
            manager.save_character(&fixtures::fresh("Oak", 0)).unwrap();
            if incomplete {
                fs::write(
                    quest::core::paths::get_quest_dir()
                        .unwrap()
                        .join("achievements.json"),
                    b"{",
                )
                .unwrap();
            }
            true
        });
        assert!(result.is_err());
        assert_eq!(before, contents(&homes.root));
        assert_eq!(fs::read_dir(&homes.root).unwrap().count(), 1);
    }
}

#[test]
fn stale_session_cannot_replace_a_newer_save_and_can_reopen_with_tab() {
    let homes = Homes::new();
    let target = homes.root.join("oak.json");
    fs::copy(homes.save("Oak"), &target).unwrap();
    let mut old = roster(&homes);
    let mut newer = roster(&homes);
    press(&mut newer, "Enter");
    newer.state.character_level = 23;
    newer.with_files(crate::Session::save);
    let before = contents(&homes.root);
    assert_eq!(press(&mut old, "Enter")["panel"]["lobby"]["readOnly"], true);
    assert_eq!(before, contents(&homes.root));
    press(&mut old, "Tab");
    press(&mut old, "Down");
    assert_eq!(
        press(&mut old, "Enter")["panel"]["lobby"]["readOnly"],
        false
    );
    assert_eq!(press(&mut old, "Enter")["level"], 23);
}

#[test]
fn reloading_an_active_hero_hands_future_saves_to_the_new_session_only() {
    let homes = Homes::new();
    homes.campaign();
    let source = contents(&homes.cli);
    let mut first = roster(&homes);
    let copy = import(&mut first);
    assert_eq!(press(&mut first, "Enter")["hero"], "Iris Frost");
    let mut resumed = roster(&homes);
    assert_eq!(press(&mut resumed, "Enter")["hero"], "Iris Frost");
    let latest = contents(&copy);
    first.with_files(crate::Session::save);
    assert!(first.ui.profiles.save_warning.contains("changed"));
    assert_eq!(contents(&copy), latest);
    resumed.with_files(crate::Session::save);
    assert!(resumed.ui.profiles.save_warning.is_empty());
    assert_ne!(contents(&copy), latest);
    assert_eq!(contents(&homes.cli), source);
}

#[test]
fn two_heroes_keep_independent_timestamps_and_share_only_the_imported_account() {
    let homes = Homes::new();
    let first = homes.save("Hérö 2");
    let second = homes.save("Iris");
    let now = clock::now_secs();
    edit(&first, |v| v["last_save_time"] = json!(now - 300));
    edit(&second, |v| {
        v["last_save_time"] = json!(now - 600);
        let mut hero = fixtures::fresh("Iris", now);
        fixtures::advance_to_zone(&mut hero, 2, 1);
        v["zone_progression"] = json!(hero.zone_progression);
    });
    let original = contents(&homes.cli);
    let mut game = roster(&homes);
    let imported = import(&mut game);
    let first_path = imported.join(first.file_name().unwrap());
    let second_path = imported.join(second.file_name().unwrap());
    let rename = press(&mut game, "R");
    assert!(rename["panel"]["lobby"].get("renameOffline").is_none());
    for c in "Rowan".chars() {
        press(&mut game, &format!("Text:{c}"));
    }
    press(&mut game, "Enter");
    assert!(!first_path.exists());
    let first_path = imported.join("rowan.json");
    let renamed: Value = serde_json::from_slice(&fs::read(&first_path).unwrap()).unwrap();
    assert_eq!(renamed["last_save_time"], now - 300);
    let f = press(&mut game, "Enter");
    assert_eq!(f["hero"], "Rowan");
    assert_eq!(f["journal"]["objective"]["goal"], "Reach the Dark Forest");
    assert_eq!(f["panel"]["decision"]["mode"], "OfflineWelcome");
    game.achievements.total_kills = 841;
    game.with_files(crate::Session::save);
    assert_eq!(fs::read(&second_path).unwrap(), fs::read(&second).unwrap());
    let credited = fs::read(&first_path).unwrap();
    drop(game);
    let mut other = roster(&homes);
    assert_eq!(other.achievements.total_kills, 841);
    assert_eq!(press(&mut other, "R")["panel"]["lobby"]["page"], "rename");
    press(&mut other, "Escape");
    press(&mut other, "Down");
    let g = press(&mut other, "Enter");
    assert_eq!(g["hero"], "Iris");
    assert_eq!(g["journal"]["objective"]["goal"], "Reach Mountain Pass");
    assert_eq!(g["panel"]["decision"]["mode"], "OfflineWelcome");
    assert_eq!(fs::read(&first_path).unwrap(), credited);
    assert_ne!(fs::read(&second_path).unwrap(), fs::read(&second).unwrap());
    assert_eq!(original, contents(&homes.cli));
    assert!(contents(&homes.root).is_empty());
}

#[test]
fn playing_the_import_reserializes_all_five_shared_files_in_the_copy_only() {
    let homes = Homes::new();
    homes.campaign();
    let original = contents(&homes.cli);
    let mut game = roster(&homes);
    let copied = import(&mut game);
    let frame = press(&mut game, "Enter");
    assert_eq!(frame["hero"], "Iris Frost");
    assert_eq!(frame["saveWarning"], "");
    game.achievements.total_kills += 1;
    game.with_files(crate::Session::save);
    assert!(game.ui.profiles.save_warning.is_empty());
    assert_eq!(contents(&copied).len(), 6);
    with_save_dir(&copied, || {
        assert_eq!(quest::achievements::load_achievements().total_kills, 987);
        assert_eq!(quest::enhancement::load_enhancement().levels[1], 8);
        assert!(quest::haven::load_haven().discovered);
        assert!(quest::deep::load_deep().persistent.discovered);
        assert_eq!(quest::loom::load_loom().persistent.shuttles.len(), 1);
    });
    for path in fs::read_dir(copied).unwrap() {
        assert_mode(&path.unwrap().path(), 0o600);
    }
    assert_eq!(original, contents(&homes.cli));
    assert!(contents(&homes.root).is_empty());
}

#[test]
fn accented_names_use_the_full_character_limit_and_reopen() {
    let homes = Homes::new();
    let name = "É".repeat(quest::core::constants::CHARACTER_NAME_MAX_LENGTH);
    let mut game = roster(&homes);
    for c in name.chars() {
        press(&mut game, &format!("Text:{c}"));
    }
    let named = press(&mut game, "Enter");
    assert_eq!(named["panel"]["lobby"]["heroes"][0]["name"], name);
    drop(game);
    let mut reopened = roster(&homes);
    assert_eq!(press(&mut reopened, "Enter")["hero"], name);
}

#[test]
fn legacy_defaults_unicode_and_case_only_renames_use_the_original_hero_id() {
    let homes = Homes::new();
    let source = homes.save("Ivy É");
    edit(&source, |v| {
        v["version"] = json!(1);
        for key in [
            "zone_progression",
            "storm_sigils",
            "fishing",
            "ascension_level",
        ] {
            v.as_object_mut().unwrap().remove(key);
        }
    });
    let id = serde_json::from_slice::<Value>(&fs::read(&source).unwrap()).unwrap()["character_id"]
        .clone();
    let mut game = roster(&homes);
    let copied = import(&mut game);
    let before = contents(&copied);
    for attempt in ["Loom", "Haven", "IVY É"] {
        press(&mut game, "R");
        for c in attempt.chars() {
            press(&mut game, &format!("Text:{c}"));
        }
        let frame = press(&mut game, "Enter");
        if attempt == "IVY É" {
            assert_eq!(frame["panel"]["lobby"]["heroes"][0]["name"], attempt);
            break;
        }
        assert_eq!(frame["panel"]["lobby"]["page"], "rename");
        assert_eq!(contents(&copied), before);
        press(&mut game, "Escape");
    }
    let saved = CharacterManager::with_dir(copied)
        .unwrap()
        .load_character("ivy_é.json")
        .unwrap();
    assert_eq!(saved.character_id, id);
    assert_eq!(saved.character_name, "IVY É");
    assert_eq!(saved.zone_progression.current_zone_id, 1);
    assert_eq!(saved.ascension_level, 0);
    assert_eq!(press(&mut game, "Enter")["hero"], "IVY É");
}

#[test]
fn lobby_warning_snapshots_keep_the_private_source_untouched() {
    let homes = Homes::new();
    let now = clock::now_secs();
    let campaign = homes.campaign();
    let manager = CharacterManager::with_dir(homes.cli.clone()).unwrap();
    let mut iris = manager.load_character("iris_frost.json").unwrap();
    use quest::god_items::GodItemId::{Asprika, Megingjord, Sleipnir};
    for id in [Asprika, Sleipnir, Megingjord] {
        fixtures::equip_god_item(&mut iris, id);
    }
    manager.save_character(&iris).unwrap();
    let mut ash = fixtures::midgame("Ash Vale", 0, &mut StdRng::seed_from_u64(45));
    ash.equipment.weapon.as_mut().unwrap().base_name = "Swift Greatsword of Haste".into();
    manager.save_character(&ash).unwrap();
    for (file, age) in [
        (campaign, 3600),
        (homes.cli.join("ash_vale.json"), 7200),
        (homes.save("Bryn"), 10800),
    ] {
        edit(&file, |v| v["last_save_time"] = json!(now - age));
    }
    for name in ["Old Knight backup.json", "Partial.json", "Unfinished.json"] {
        fs::write(homes.cli.join(name), b"{").unwrap();
    }
    fs::write(homes.cli.join("loom.json"), corpus("loom_legacy_v1.json")).unwrap();
    let original = contents(&homes.cli);
    let mut frames = BTreeMap::new();
    let mut game = roster(&homes);
    frames.insert("LobbyCreate", press(&mut game, ""));
    frames.insert("ImportWarnings", press(&mut game, "Tab"));
    let initial = &frames["ImportWarnings"]["panel"]["accounts"];
    assert_eq!(initial["firstWarning"], 0);
    assert_eq!(initial["warningLimit"], 2);
    frames.insert("ImportRemaining", press(&mut game, "Right"));
    assert_eq!(
        frames["ImportRemaining"]["panel"]["accounts"]["firstWarning"],
        2
    );
    frames.insert("ImportConfirm", press(&mut game, "Enter"));
    let confirm = &frames["ImportConfirm"]["panel"]["accounts"];
    assert_eq!(confirm["confirm"], true);
    let flags = confirm["details"]["warnings"].as_array().unwrap();
    assert_eq!(flags.len(), 4);
    assert!(flags[0].as_str().unwrap().contains("legacy Loom"));
    assert_eq!(confirm["firstWarning"], 0);
    let reset_notice = flags[0].clone();
    let remaining = press(&mut game, "Left");
    let review = &remaining["panel"]["accounts"];
    assert_eq!(review["firstWarning"], 2);
    assert_eq!(review["confirm"], true);
    assert_eq!(review["details"], confirm["details"]);
    assert_eq!(
        press(&mut game, "Right")["panel"]["accounts"]["firstWarning"],
        0
    );
    assert_eq!(contents(&homes.cli), original);
    frames.insert("ImportCreated", press(&mut game, "Enter"));
    assert_eq!(
        frames["ImportCreated"]["panel"]["accounts"]["copyReady"],
        true
    );
    frames.insert("LobbyCopied", press(&mut game, "Enter"));
    let copied = &frames["LobbyCopied"]["panel"]["lobby"];
    assert_eq!(copied["readOnly"], false);
    assert!(!copied["notice"].as_str().unwrap().is_empty());
    assert_eq!(copied["warning"], reset_notice);
    let hero = &copied["heroes"][0];
    assert_eq!(hero["name"], "Iris Frost");
    assert_eq!(hero["level"], 80);
    assert_eq!(hero["rank"], 25);
    assert_eq!(hero["ascension"], 3);
    assert_eq!(hero["sigils"], 2);
    assert_eq!(hero["equipped"], 7);
    assert!(!hero["saved"].as_str().unwrap().is_empty());
    let preview = &hero["equipment"];
    assert_eq!(preview.as_array().unwrap().len(), crate::GEAR_SLOTS.len());
    for id in [Asprika, Sleipnir, Megingjord] {
        let god = quest::god_items::get_god_item_definition(id);
        let index = crate::GEAR_SLOTS
            .iter()
            .position(|slot| *slot == god.slot)
            .unwrap();
        assert_eq!(preview[index][2], god.name);
        assert_eq!(preview[index][3], "God");
    }
    // Open an independent synthetic save so browsing never changes our import.
    let reference = Homes::new();
    CharacterManager::with_dir(reference.root.clone())
        .unwrap()
        .save_character(&iris)
        .unwrap();
    let play = press(&mut roster(&reference), "Enter");
    assert_eq!(*preview, play["equipment"]);
    let copy_dir = game.with_files(|_| quest::core::paths::get_quest_dir().unwrap());
    let imported = contents(&copy_dir);
    frames.insert("LobbyVeteran", press(&mut game, "Down"));
    let middle = &frames["LobbyVeteran"]["panel"]["lobby"];
    assert_eq!(middle["cursor"], 1);
    assert_eq!(middle["heroes"][1]["equipment"][0][2], "Greatsword");
    frames.insert("LobbyNovice", press(&mut game, "Down"));
    let fresh = &frames["LobbyNovice"]["panel"]["lobby"];
    assert_eq!(fresh["cursor"], 2);
    let unequipped = fresh["heroes"][2]["equipment"].clone();
    assert!(unequipped
        .as_array()
        .unwrap()
        .iter()
        .all(|slot| slot[2] == "" && slot[3] == ""));
    press(&mut game, "Up");
    frames.insert("LobbyReady", press(&mut game, "Up"));
    assert_eq!(
        frames["LobbyReady"]["panel"]["lobby"]["warning"],
        reset_notice
    );
    press(&mut game, "R");
    for k in ["Text:I", "Text:r", "Text:i"] {
        press(&mut game, k);
    }
    frames.insert("LobbyRenameOffline", press(&mut game, "Text:s"));
    let rename = &frames["LobbyRenameOffline"]["panel"]["lobby"];
    assert!(rename.get("renameOffline").is_none());
    assert_eq!(rename["canSubmit"], true);
    press(&mut game, "Escape");
    frames.insert("LobbyDelete", press(&mut game, "D"));
    assert_eq!(frames["LobbyDelete"]["panel"]["lobby"]["canSubmit"], false);
    press(&mut game, "Escape");
    frames.insert("ImportRoster", press(&mut game, "Tab"));
    assert_eq!(contents(&copy_dir), imported);
    assert_eq!(contents(&homes.cli), original);

    let mut reopened = roster(&homes);
    let resumed = press(&mut reopened, "");
    assert_eq!(resumed["panel"]["lobby"]["warning"], reset_notice);
    assert_eq!(contents(&copy_dir), imported);

    let local = Homes::new();
    fs::copy(local.save("Juniper"), local.root.join("juniper.json")).unwrap();
    fs::write(local.root.join("chipped.json"), b"{").unwrap();
    let mut home = roster(&local);
    frames.insert("LobbyLocal", press(&mut home, ""));
    assert_eq!(frames["LobbyLocal"]["panel"]["lobby"]["warning"], "");
    frames.insert("LobbyDamaged", press(&mut home, "Down"));
    frames.insert("LobbyDeleteCorrupt", press(&mut home, "D"));
    let deletion = &frames["LobbyDeleteCorrupt"]["panel"]["lobby"];
    assert_eq!(deletion["page"], "delete");
    assert_eq!(deletion["heroes"][1]["damaged"], true);
    assert_eq!(deletion["heroes"][1]["saved"], "");
    assert_eq!(deletion["heroes"][1]["equipment"], unequipped);
    press(&mut home, "Escape");
    drop(home);

    fs::write(local.root.join("achievements.json"), b"{").unwrap();
    let protected = contents(&local.root);
    let mut blocked = roster(&local);
    frames.insert("LobbyReadOnly", press(&mut blocked, ""));
    let lobby = &frames["LobbyReadOnly"]["panel"]["lobby"];
    assert_eq!(lobby["readOnly"], true);
    assert_eq!(lobby["canCreate"], false);
    assert_eq!(lobby["canSwitch"], true);
    assert!(lobby["warning"].as_str().unwrap().contains("shared"));
    press(&mut blocked, "Tab");
    frames.insert("ImportProtected", press(&mut blocked, "Down"));
    assert_eq!(
        frames["ImportProtected"]["panel"]["accounts"]["enabled"],
        false
    );
    assert_eq!(contents(&local.root), protected);

    if std::env::var("QUEST_CAPTURE_FIXTURES").as_deref() == Ok("1") {
        let dir = Path::new("../Saved/ArtReview");
        fs::create_dir_all(dir).unwrap();
        fs::write(
            dir.join("LobbyWarnings.json"),
            serde_json::to_vec(&frames).unwrap(),
        )
        .unwrap();
    }
}

#[test]
fn local_loom_notice_lasts_until_a_current_loom_is_saved() {
    let homes = Homes::new();
    fs::write(homes.root.join("loom.json"), corpus("loom_legacy_v1.json")).unwrap();
    let original = contents(&homes.root);
    let mut game = roster(&homes);
    let first = press(&mut game, "");
    let warning = &first["panel"]["lobby"]["warning"];
    assert!(warning.as_str().unwrap().contains("legacy Loom"));
    assert_eq!(contents(&homes.root), original);
    for ch in "Ember".chars() {
        press(&mut game, &format!("Text:{ch}"));
    }
    let ready = press(&mut game, "Enter");
    assert_eq!(ready["panel"]["lobby"]["page"], "heroes");
    assert_eq!(ready["panel"]["lobby"]["warning"], *warning);
    assert_eq!(
        fs::read(homes.root.join("loom.json")).unwrap(),
        corpus("loom_legacy_v1.json")
    );
    let files = game.ui.profiles.files.as_mut().unwrap();
    let save =
        |_: &CharacterManager| quest::loom::save_loom(&fixtures::loom_state_with_shuttle()).is_ok();
    assert!(!files
        .change(None, &["loom.json".into()], |m| {
            assert!(save(m));
            false
        })
        .unwrap());
    assert!(files.loom_notice.is_some());
    assert!(files.change(None, &["loom.json".into()], save).unwrap());
    assert_eq!(press(&mut game, "")["panel"]["lobby"]["warning"], "");
}

#[test]
fn legacy_loom_disclosure_precedes_multiple_skipped_exports() {
    let homes = Homes::new();
    homes.save("Glimmer");
    for name in ["ash.json", "bark.json"] {
        fs::write(homes.cli.join(name), b"{").unwrap();
    }
    fs::write(homes.cli.join("loom.json"), corpus("loom_legacy_v1.json")).unwrap();
    let preview = inspect(&homes.cli).unwrap().preview();
    assert_eq!(preview["warnings"].as_array().unwrap().len(), 3);
    assert!(preview["warnings"][0]
        .as_str()
        .unwrap()
        .contains("legacy Loom"));
}

#[test]
fn skipped_exports_page_through_an_odd_list_without_publishing() {
    let homes = Homes::new();
    homes.save("Glimmer");
    for name in [
        "ash.json",
        "bark.json",
        "coal.json",
        "dawn.json",
        "elm.json",
    ] {
        fs::write(homes.cli.join(name), b"{").unwrap();
    }
    let source = contents(&homes.cli);
    let mut game = roster(&homes);
    let original = contents(&homes.root);
    for (key, offset) in [
        ("Tab", 0),
        ("Left", 4),
        ("Right", 0),
        ("Right", 2),
        ("Right", 4),
        ("Enter", 0),
        ("Right", 2),
        ("Escape", 2),
        ("Down", 0),
        ("Up", 0),
        ("Left", 4),
        ("R", 0),
    ] {
        let frame = press(&mut game, key);
        let page = &frame["panel"]["accounts"];
        assert_eq!(page["firstWarning"], offset, "{key}");
        if page["import"] == true {
            assert_eq!(page["details"]["warnings"].as_array().unwrap().len(), 5);
        }
    }
    assert_eq!(contents(&homes.cli), source);
    assert_eq!(contents(&homes.root), original);
}

#[test]
fn missing_last_copy_explains_the_empty_editor_and_reopens_when_restored() {
    let homes = Homes::new();
    homes.save("Gale");
    let original = contents(&homes.cli);
    let mut game = roster(&homes);
    let first = press(&mut game, "");
    assert_eq!(first["panel"]["lobby"]["firstLaunch"], true);
    assert_eq!(first["panel"]["lobby"]["warning"], "");
    let copy = import(&mut game);
    drop(game);
    let marker = homes.root.join(".active-account");
    let remembered = fs::read(&marker).unwrap();
    let moved = homes.tmp.join("temporarily unavailable");
    fs::rename(&copy, &moved).unwrap();
    let mut fallback = roster(&homes);
    let page = press(&mut fallback, "");
    let lobby = &page["panel"]["lobby"];
    assert_eq!(lobby["account"], "Local heroes");
    assert_eq!(lobby["firstLaunch"], true);
    assert_eq!(lobby["canSwitch"], true);
    assert!(lobby["warning"].as_str().unwrap().contains("previous copy"));
    assert!(press(&mut fallback, "Tab")["panel"]["accounts"].is_object());
    press(&mut fallback, "Down");
    let cancelled = press(&mut fallback, "Escape");
    assert_eq!(cancelled["panel"]["lobby"]["warning"], lobby["warning"]);
    drop(fallback);
    assert_eq!(fs::read(&marker).unwrap(), remembered);
    assert!(!copy.exists());
    assert!(contents(&homes.root).is_empty());
    fs::rename(&moved, &copy).unwrap();
    let page = press(&mut roster(&homes), "");
    assert_eq!(page["panel"]["lobby"]["heroes"][0]["name"], "Gale");
    assert_eq!(page["panel"]["lobby"]["warning"], "");
    assert_eq!(contents(&homes.cli), original);
}

#[test]
fn missing_last_copy_explicit_local_choice_survives_restoring_the_copy() {
    let homes = Homes::new();
    homes.save("Gale");
    let original = contents(&homes.cli);
    let copy = import(&mut roster(&homes));
    let moved = homes.tmp.join("temporarily unavailable");
    fs::rename(&copy, &moved).unwrap();
    let mut fallback = roster(&homes);
    let first = press(&mut fallback, "");
    assert!(first["panel"]["lobby"]["warning"]
        .as_str()
        .unwrap()
        .contains("previous copy"));

    press(&mut fallback, "Tab");
    press(&mut fallback, "Down");
    let chosen = press(&mut fallback, "Enter");
    assert_eq!(chosen["panel"]["lobby"]["account"], "Local heroes");
    assert_eq!(chosen["panel"]["lobby"]["warning"], "");
    assert_eq!(
        fs::read(homes.root.join(".active-account")).unwrap(),
        b"local"
    );
    drop(fallback);

    fs::rename(&moved, &copy).unwrap();
    let mut reopened = roster(&homes);
    let page = press(&mut reopened, "");
    assert_eq!(page["panel"]["lobby"]["account"], "Local heroes");
    assert_eq!(page["panel"]["lobby"]["warning"], "");
    // The restored copy remains selectable and the source stays untouched.
    press(&mut reopened, "Tab");
    press(&mut reopened, "Down");
    let restored = press(&mut reopened, "Enter");
    assert_eq!(restored["panel"]["lobby"]["heroes"][0]["name"], "Gale");
    assert_eq!(contents(&homes.cli), original);
}

#[test]
fn invalid_last_choice_warns_without_masking_local_account_damage() {
    let homes = Homes::new();
    let manager = CharacterManager::with_dir(homes.root.clone()).unwrap();
    manager
        .save_character(&fixtures::fresh("Briar", 0))
        .unwrap();
    let local = contents(&homes.root);
    let marker = homes.root.join(".active-account");
    for invalid in [
        b"import-123".as_slice(),
        b"../CLI saves",
        b"\xff",
        &[b'0'; 65],
    ] {
        fs::write(&marker, invalid).unwrap();
        let page = press(&mut roster(&homes), "");
        let lobby = &page["panel"]["lobby"];
        assert_eq!(lobby["heroes"][0]["name"], "Briar");
        assert_eq!(lobby["readOnly"], false);
        assert!(lobby["warning"].as_str().unwrap().contains("previous copy"));
        assert_eq!(fs::read(&marker).unwrap(), invalid);
        assert_eq!(contents(&homes.root), local);
    }
    fs::write(&marker, b"local").unwrap();
    assert_eq!(
        press(&mut roster(&homes), "")["panel"]["lobby"]["warning"],
        ""
    );
    fs::write(&marker, b"import-123").unwrap();
    fs::write(homes.root.join("haven.json"), b"damaged").unwrap();
    let page = press(&mut roster(&homes), "");
    let lobby = &page["panel"]["lobby"];
    assert_eq!(lobby["readOnly"], true);
    assert!(lobby["warning"].as_str().unwrap().contains("Haven"));
}

#[test]
fn linked_selection_marker_is_neither_read_nor_replaced() {
    let homes = Homes::new();
    homes.save("Helm");
    let from = homes.cli.join("marker");
    let to = homes.root.join(".active-account");
    fs::write(&from, b"import-1").unwrap();
    fs::create_dir(homes.root.join("import-1")).unwrap();
    for hard in [true, false] {
        if hard {
            fs::hard_link(&from, &to).unwrap()
        } else {
            symlink(&from, &to).unwrap()
        }
        let mut s = roster(&homes);
        assert_eq!(
            s.with_files(|_| quest::core::paths::get_quest_dir().unwrap()),
            homes.root
        );
        assert!(press(&mut s, "")["panel"]["lobby"]["warning"]
            .as_str()
            .unwrap()
            .contains("previous copy"));
        let before = identity(&to);
        let copied = import(&mut s);
        assert!(copied.join("helm.json").exists());
        assert_eq!(identity(&to), before);
        assert_eq!(fs::read(&from).unwrap(), b"import-1");
        fs::remove_file(&to).unwrap();
    }
}

fn expected_offline_xp(hero: &quest::GameState, elapsed: i64) -> u64 {
    let stats = quest::DerivedStats::calculate_derived_stats(
        &hero.attributes,
        &hero.equipment,
        &hero.cached_enhancement_levels,
    );
    let rate = quest::core::xp::xp_gain_per_tick(
        hero.prestige_rank,
        stats.xp_multiplier,
        stats.charisma_modifier,
    );
    quest::core::offline::calculate_offline_xp(elapsed, rate, 0.0) as u64
}

#[test]
fn unreal_roster_continues_cli_once_without_touching_same_named_local_hero() {
    use quest::{core::xp::xp_for_next_level, input::GameOverlay};
    let homes = Homes::new();
    let filename = "ember_vale.json";
    let setup = |path: &Path, kills: u64| {
        with_save_dir(path, || {
            let manager = CharacterManager::new().unwrap();
            let mut s = fixtures::fresh("Ember Vale", 0);
            // Quest includes equipment in the offline rate. A bare hero
            // would also pass with the old attribute-only calculation.
            let gear = fixtures::midgame("Gear", 0, &mut StdRng::seed_from_u64(17));
            s.equipment.weapon = gear.equipment.weapon;
            s.equipment.weapon.as_mut().unwrap().attributes.wis = 12;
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
    let saved = clock::now_secs() - 8 * 24 * 3600;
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
    let created = press(&mut s, "Enter");
    let panel = &created["panel"]["accounts"];
    assert_eq!(panel["copyReady"], true);
    assert_eq!(panel["rows"][1]["current"], true);
    assert_eq!(s.achievements.total_kills, 12);
    assert!(!homes.root.join(".active-account").exists());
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
    let expected = expected_offline_xp(&pre, report.elapsed_seconds);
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
    assert_eq!(press(&mut switch, "Tab")["panel"]["accounts"]["cursor"], 2);
    press(&mut switch, "Up");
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

// Exercise the real install path in a child. process::exit omits Rust Drop
// cleanup and the kernel releases the lock, like an abruptly closed editor.
const CUT_ENV: &str = "QUEST_TEST_PRIVATE_SAVE_INTERRUPTION";
const PENDING: &str = ".quest-pending-v1";
fn interrupt(root: &Path, operation: &str, writes: usize) {
    let result = std::process::Command::new(std::env::current_exe().unwrap())
        .current_dir(root)
        .args([
            "--exact",
            "cli_save::tests::interrupted_save_recovers_each_cut",
            "--nocapture",
        ])
        .env(CUT_ENV, format!("{operation}:{writes}"))
        .output()
        .unwrap();
    assert_eq!(
        result.status.code(),
        Some(73),
        "{operation} after {writes}: {} {}",
        String::from_utf8_lossy(&result.stdout),
        String::from_utf8_lossy(&result.stderr)
    );
}

fn interrupted_child(cut: &str) -> ! {
    let root = std::env::current_dir().unwrap().canonicalize().unwrap();
    let private = root
        .strip_prefix(std::env::temp_dir().canonicalize().unwrap())
        .unwrap();
    let name = private.iter().next().unwrap().to_str().unwrap();
    assert!(name
        .strip_prefix("quest-copy-")
        .is_some_and(|v| v.len() == 32 && v.bytes().all(|b| b.is_ascii_hexdigit())));
    assert!(private.starts_with(Path::new(name).join("QuestProfiles")));
    let (operation, n) = cut.split_once(':').unwrap();
    let (operation, file) = operation
        .split_once(' ')
        .unwrap_or((operation, "iris_frost.json"));
    writable::cut_after(n.parse().unwrap());
    let mut files = Writable::open(&root).unwrap();
    match operation {
        "purchase" => {
            let mut game = crate::Session::new();
            game.state = CharacterManager::with_dir(root.clone())
                .unwrap()
                .load_character("oak.json")
                .unwrap();
            game.ui.profiles.files = Some(files);
            with_save_dir(&root, || {
                game.load_account();
                buy_hearthstone(&mut game);
            });
        }
        "save" => {
            let mut game = crate::Session::new();
            game.state = CharacterManager::with_dir(root.clone())
                .unwrap()
                .load_character(file)
                .unwrap();
            game.state.character_level += 7;
            game.achievements.total_kills = 1501;
            game.haven = fixtures::haven_built();
            game.enhancement.discovered = true;
            game.enhancement.levels[1] = 5;
            game.deep = fixtures::deep_state_active(UtcTime::now());
            game.loom = fixtures::loom_state_with_shuttle();
            game.ui.profiles.files = Some(files);
            with_save_dir(&root, || game.save());
            panic!("Save returned: {}", game.ui.profiles.save_warning);
        }
        "rename" => {
            files
                .change(Some(file), &["river.json".into()], |m| {
                    m.rename_character(file, "River".into()).is_ok()
                })
                .unwrap();
        }
        "recover" => (),
        _ => panic!("Unexpected interruption kind"),
    }
    panic!("Missed cut point {cut}")
}
fn no_remnants(root: &Path) {
    for e in fs::read_dir(root).unwrap() {
        let e = e.unwrap();
        assert!(
            e.file_type().unwrap().is_file() && e.path().extension().unwrap() == "json",
            "{:?}",
            e.path()
        );
    }
}

#[test]
fn interrupted_save_recovers_each_cut() {
    if let Ok(cut) = std::env::var(CUT_ENV) {
        interrupted_child(&cut)
    }
    for writes in 0..=6 {
        let homes = Homes::new();
        let primary = homes.campaign();
        homes.save("Fern");
        let original = contents(&homes.cli);
        let root = if writes % 2 == 0 {
            homes.publish(&inspect(&homes.cli).unwrap())
        } else {
            fs::copy(primary, homes.root.join("iris_frost.json")).unwrap();
            homes.root.clone() // first creation of all five shared files
        };
        let stale = Writable::open(&root).unwrap();
        let m = CharacterManager::with_dir(root.clone()).unwrap();
        let start = m.load_character("iris_frost.json").unwrap();
        interrupt(&root, "save", writes);
        assert!(stale.check().is_err()); // even before the first install
        assert_mode(&root.join(PENDING), 0o600);
        if writes == 2 {
            interrupt(&root, "recover", 1); // an interrupted recovery is repeatable
        }
        let destination = Homes::new();
        let original_source = inventory(&root);
        assert!(cloud::gather(&root).is_err());
        let whole = destination.publish(&inspect(&root).unwrap());
        let single = destination.publish(&inspect(&root.join("iris_frost.json")).unwrap());
        assert_eq!(inventory(&root), original_source);
        let files = Writable::open(&root).unwrap();
        files.check().unwrap();
        let exported = cloud::gather(&root).unwrap();
        for (path, (_, bytes)) in contents(&root) {
            assert_eq!(exported[path.to_str().unwrap()].as_bytes(), bytes);
            assert_eq!(fs::read(whole.join(&path)).unwrap(), bytes);
            if path != "fern.json" {
                assert_eq!(fs::read(single.join(&path)).unwrap(), bytes);
            }
        }
        assert!(!single.join("fern.json").exists());
        let resumed = m.load_character("iris_frost.json").unwrap();
        assert_eq!(resumed.character_id, start.character_id);
        assert_eq!(resumed.character_level, start.character_level + 7);
        with_save_dir(&root, || {
            assert_eq!(quest::achievements::load_achievements().total_kills, 1501);
            assert_eq!(quest::enhancement::load_enhancement().levels[1], 5);
            assert!(quest::haven::load_haven().discovered);
            assert!(quest::deep::load_deep().persistent.discovered);
            assert_eq!(quest::loom::load_loom().persistent.shuttles.len(), 1);
        });
        no_remnants(&root);
        let final_files = contents(&root);
        assert_eq!(final_files.len(), if writes % 2 == 0 { 7 } else { 6 });
        Writable::open(&root).unwrap();
        assert_eq!(final_files, contents(&root));
        assert_eq!(original, contents(&homes.cli));
    }
}

// Seconds after the last attempt, without waiting for them.
fn later(game: &mut crate::Session, seconds: u64) {
    let now = std::time::Instant::now() + std::time::Duration::from_secs(seconds);
    game.with_files(|s| s.autosave_if_due(now));
}
fn level(path: &Path) -> u64 {
    let saved: Value = serde_json::from_slice(&fs::read(path).unwrap()).unwrap();
    saved["character_level"].as_u64().unwrap()
}

#[test]
fn menu_quit_keeps_the_hero_until_the_final_save_succeeds() {
    let homes = Homes::new();
    let hero = homes.root.join("oak.json");
    fs::copy(homes.save("Oak"), &hero).unwrap();
    let mut game = roster(&homes);
    press(&mut game, "Enter");
    game.state.character_level = 11;
    allow_writes(&homes.root, false);
    let blocked = press(&mut game, "Quit");
    allow_writes(&homes.root, true);
    assert_eq!(blocked["quit"], false);
    assert!(!blocked["saveWarning"].as_str().unwrap().is_empty());
    assert_eq!(level(&hero), 1);
    assert_eq!(blocked["level"], 11);
    assert_eq!(press(&mut game, "Quit")["quit"], true);
    assert_eq!(level(&hero), 11);
    assert_eq!(press(&mut roster(&homes), "Quit")["quit"], true);
    assert_eq!(level(&hero), 11);
}

#[test]
fn a_failed_save_warns_and_retries_until_it_reaches_the_disk() {
    let homes = Homes::new();
    let hero = homes.root.join("oak.json");
    fs::copy(homes.save("Oak"), &hero).unwrap();
    let mut game = roster(&homes);
    press(&mut game, "Enter");
    game.state.character_level = 11;
    allow_writes(&homes.root, false);
    game.with_files(crate::Session::save);
    let frame = press(&mut game, "");
    let warning = frame["saveWarning"].as_str().unwrap();
    assert!(warning.contains("Trying again"), "{warning}");
    assert_eq!(frame["lastSaved"], "");
    // The roster would drop this hero. Stay for as long as it is unsaved.
    press(&mut game, "Escape");
    assert!(!game.ui.quit && game.ui.profiles.lobby.is_none());
    later(&mut game, 6);
    assert_eq!(press(&mut game, "")["saveWarning"], warning);
    assert_eq!(level(&hero), 1);

    allow_writes(&homes.root, true);
    later(&mut game, 1);
    assert_eq!(level(&hero), 1, "one attempt every few seconds");
    later(&mut game, 6);
    assert_eq!(level(&hero), 11);
    let frame = press(&mut game, "");
    assert_eq!(frame["saveWarning"], "");
    assert_eq!(frame["justSaved"], true);
    no_remnants(&homes.root);
    press(&mut game, "Escape");
    assert!(game.ui.quit);
}

#[test]
fn a_save_that_stops_part_way_is_finished_and_then_brought_up_to_date() {
    // Before the first of six files, after each one, and after the last.
    for writes in 0..=6 {
        let homes = Homes::new();
        homes.campaign();
        let mut game = roster(&homes);
        let root = import(&mut game);
        press(&mut game, "Enter");
        let start = game.state.character_level;
        game.state.character_level = start + 1;
        writable::fail_after(writes);
        game.with_files(crate::Session::save);
        assert!(root.join(PENDING).exists());
        assert!(game.ui.profiles.save_warning.contains("Trying again"));
        game.state.character_level = start + 2;
        later(&mut game, 6);
        assert_eq!(game.ui.profiles.save_warning, "", "after {writes} files");
        assert_eq!(level(&root.join("iris_frost.json")), u64::from(start) + 2);
        no_remnants(&root);
        Writable::open(&root).unwrap();
    }
}

#[test]
fn a_retry_never_replaces_progress_that_another_session_saved() {
    for writes in [None, Some(0), Some(1), Some(6)] {
        let homes = Homes::new();
        homes.campaign();
        let mut old = roster(&homes);
        let root = import(&mut old);
        press(&mut old, "Enter");
        match writes {
            Some(writes) => writable::fail_after(writes),
            None => allow_writes(&root, false),
        }
        old.with_files(crate::Session::save);
        allow_writes(&root, true);
        assert!(old.ui.profiles.save_warning.contains("Trying again"));

        // Opening the account finishes the other save, then moves on from it.
        let mut newer = roster(&homes);
        press(&mut newer, "Enter");
        newer.state.character_level += 5;
        newer.with_files(crate::Session::save);
        assert_eq!(newer.ui.profiles.save_warning, "");
        let latest = contents(&root);
        for seconds in [6, 12, 60] {
            later(&mut old, seconds);
            assert!(old.ui.profiles.save_warning.contains("changed"));
            assert_eq!(latest, contents(&root));
        }
        // Nothing here can still be saved, so the player may leave.
        press(&mut old, "Escape");
        assert!(old.ui.quit);
        assert_eq!(latest, contents(&root));
    }
}

#[test]
fn interrupted_rename_leaves_one_identity_then_allows_normal_delete() {
    for writes in 0..=2 {
        let homes = Homes::new();
        homes.campaign();
        let original = contents(&homes.cli);
        let root = homes.publish(&inspect(&homes.cli).unwrap());
        let m = CharacterManager::with_dir(root.clone()).unwrap();
        let hero = m.load_character("iris_frost.json").unwrap();
        interrupt(&root, "rename", writes);
        assert_eq!(root.join("iris_frost.json").exists(), writes < 2);
        assert_eq!(root.join("river.json").exists(), writes > 0);
        let destination = Homes::new();
        let chosen = if writes < 2 {
            "iris_frost.json"
        } else {
            "river.json"
        };
        assert!(cloud::gather(&root).is_err());
        for path in [&root, &root.join(chosen)] {
            let copy = destination.publish(&inspect(path).unwrap());
            assert!(copy.join("river.json").exists());
            assert!(!copy.join("iris_frost.json").exists());
        }
        let mut guard = Writable::open(&root).unwrap();
        assert_eq!(guard.heroes().unwrap().len(), 1);
        let renamed = m.load_character("river.json").unwrap();
        assert_eq!(renamed.character_id, hero.character_id);
        assert_eq!(renamed.character_name, "River");
        assert!(!root.join("iris_frost.json").exists());
        no_remnants(&root);
        guard
            .change(Some("river.json"), &[], |m| {
                m.delete_character("river.json").is_ok()
            })
            .unwrap();
        assert!(guard.heroes().unwrap().is_empty());
        no_remnants(&root);
        assert_eq!(original, contents(&homes.cli));
    }
}

#[test]
fn interrupted_saves_refuse_conflicts_before_any_further_install() {
    for conflict in [
        "other hero",
        "installed",
        "unwritten",
        "stage",
        "extra",
        "link",
        "directory",
        "marker",
        "escape",
        "account",
        "replaced",
        "hardlink",
    ] {
        let homes = Homes::new();
        homes.campaign();
        homes.save("Fern");
        let root = homes.publish(&inspect(&homes.cli).unwrap());
        interrupt(&root, "save", 1);
        let marker = root.join(PENDING);
        let plan: Value = serde_json::from_slice(&fs::read(&marker).unwrap()).unwrap();
        let scratch = root.join(plan[2].as_str().unwrap());
        match conflict {
            "other hero" => edit(&root.join("fern.json"), |v| {
                v["character_level"] = json!(38)
            }),
            "installed" => edit(&root.join("iris_frost.json"), |v| {
                v["character_level"] = json!(37)
            }),
            "unwritten" => edit(&root.join("loom.json"), |v| v["other"] = json!(2)),
            "stage" => edit(&scratch.join("deep.json"), |v| v["other"] = json!(3)),
            "extra" => fs::write(scratch.join("unexpected"), b"x").unwrap(),
            "link" | "hardlink" => {
                let target = scratch.join("loom.json");
                fs::remove_file(&target).unwrap();
                let src = homes.cli.join("loom.json");
                if conflict == "link" {
                    symlink(src, target).unwrap()
                } else {
                    fs::hard_link(src, target).unwrap()
                }
            }
            "directory" => {
                fs::rename(&scratch, root.join("other")).unwrap();
                private_dir(&scratch);
            }
            "marker" => fs::write(&marker, b"{").unwrap(),
            "escape" => edit(&marker, |v| v[4][1][0] = json!("../achievements.json")),
            "account" => edit(&marker, |v| v[0][1] = json!(1)),
            "replaced" => edit(&marker, |v| {
                v[2] = json!(".quest-copy-0123456789abcdef0123456789abcdef")
            }),
            _ => unreachable!(),
        }
        let original = fs::read(homes.cli.join("loom.json")).unwrap();
        let before = contents(&root);
        let intent = fs::read(&marker).unwrap();
        for source in [&root, &root.join("iris_frost.json"), &scratch] {
            assert!(inspect(source).is_err(), "{conflict}");
        }
        assert!(cloud::gather(&root).is_err(), "{conflict}");
        assert!(Writable::open(&root).is_err(), "{conflict}");
        assert_eq!(contents(&root), before, "{conflict}");
        assert_eq!(intent, fs::read(&marker).unwrap());
        assert_eq!(original, fs::read(homes.cli.join("loom.json")).unwrap());
    }
}

#[test]
fn interrupted_stage_without_a_marker_is_never_adopted_or_removed() {
    let homes = Homes::new();
    let path = homes
        .root
        .join(".quest-save-00000000000000000000000000000000");
    private_dir(&path);
    fs::copy(homes.save("Fern"), path.join("fern.json")).unwrap();
    let before = contents(&path);
    assert!(Writable::open(&homes.root)
        .unwrap()
        .heroes()
        .unwrap()
        .is_empty());
    assert_eq!(before, contents(&path));
    assert!(contents(&homes.root).is_empty());
}

#[test]
fn reopening_the_active_account_keeps_a_live_draft_but_reloads_changed_files() {
    let homes = Homes::new();
    let mut game = roster(&homes);
    press(&mut game, "Text:J");
    press(&mut game, "Tab");
    press(&mut game, "Down");
    assert_eq!(press(&mut game, "Enter")["panel"]["lobby"]["name"], "J");
    // Another game created the first local hero while that draft was open.
    fs::copy(homes.save("Juniper"), homes.root.join("juniper.json")).unwrap();
    let disk = contents(&homes.root);
    press(&mut game, "Tab");
    press(&mut game, "Down");
    let lobby = &press(&mut game, "Enter")["panel"]["lobby"];
    assert_eq!(lobby["readOnly"], false);
    assert_eq!(lobby["page"], "heroes");
    assert_eq!(lobby["heroes"][0]["name"], "Juniper");
    assert_eq!(disk, contents(&homes.root));
}

#[test]
fn reopening_the_active_copy_after_recovery_uses_its_new_roster_immediately() {
    let homes = Homes::new();
    homes.campaign();
    let original = contents(&homes.cli);
    let mut game = roster(&homes);
    let root = import(&mut game);
    let level = CharacterManager::with_dir(root.clone())
        .unwrap()
        .load_character("iris_frost.json")
        .unwrap()
        .character_level;
    interrupt(&root, "save", 1);
    press(&mut game, "Tab"); // browsing opens each account under the writer lock
    assert!(!root.join(PENDING).exists());
    let disk = contents(&root);
    let lobby = &press(&mut game, "Enter")["panel"]["lobby"];
    assert_eq!(lobby["readOnly"], false);
    assert_eq!(lobby["heroes"][0]["level"], level + 7);
    assert_eq!(disk, contents(&root)); // a roster refresh does not award time
    assert_eq!(press(&mut game, "Enter")["level"], level + 7);
    assert_eq!(original, contents(&homes.cli));
}

#[test]
fn shutdown_before_the_first_wake_frame_awards_original_offline_xp_once() {
    use quest::core::xp::xp_for_next_level;
    let shutdown = |game: crate::Session| {
        // SAFETY: hand the actual UE shutdown callback sole ownership.
        unsafe { crate::quest_stop(Box::into_raw(Box::new(game))) }
    };
    let week_away = 8 * 24 * 3600;
    for (away, menu) in [(0, false), (week_away, false), (week_away, true)] {
        let homes = Homes::new();
        homes.save("Ash");
        let original = contents(&homes.cli);
        let mut game = roster(&homes);
        let root = import(&mut game);
        let manager = CharacterManager::with_dir(root.clone()).unwrap();
        assert_eq!(press(&mut game, "Enter")["hero"], "Ash");
        let prior = manager.load_character("ash.json").unwrap();
        let now = clock::now_secs();
        game.state.last_save_time = now - away;
        if menu {
            assert_eq!(press(&mut game, "Quit")["quit"], true);
        }
        shutdown(game); // no intervening realtime frame or ordinary tick
        let saved = manager.load_character("ash.json").unwrap();
        let spent: u64 = (prior.character_level..saved.character_level)
            .map(xp_for_next_level)
            .sum();
        let expected = expected_offline_xp(&prior, away);
        assert_eq!(spent + saved.character_xp, prior.character_xp + expected);
        assert_eq!(saved.play_time_seconds, prior.play_time_seconds);
        assert!(saved.last_save_time >= now);
        assert_eq!(saved.character_id, prior.character_id);
        let stable = contents(&root);
        let mut lobby = roster(&homes);
        lobby.state.last_save_time = now - away;
        shutdown(lobby);
        assert_eq!(stable, contents(&root));
        let mut again = roster(&homes);
        let next = press(&mut again, "Enter");
        assert_ne!(next["panel"]["decision"]["mode"], "OfflineWelcome");
        assert_eq!(next["level"], saved.character_level);
        assert_eq!(next["xp"], saved.character_xp);
        shutdown(again);
        assert_eq!(original, contents(&homes.cli));
    }
}

#[test]
fn historical_names_are_disclosed_and_only_the_new_name_changes() {
    for name in ["LoOm", "Deep", "Haven", "Achievements", "Enhancement"] {
        let homes = Homes::new();
        let path = homes.save(name);
        let other = homes.save(&format!("{name} 2"));
        edit(&path, |v| {
            v["last_save_time"] = json!(1_700_000_000);
            v["extra"] = json!({"character_name": name, "counter": u64::MAX});
        });
        let before = contents(&homes.cli);
        let one = inspect(&path).unwrap();
        assert!(!one.shared_only());
        let alias = format!("{name} 2");
        assert_eq!(one.preview()["heroes"][0]["name"], alias);
        assert_eq!(one.preview()["heroes"][0]["sourceName"], name);
        assert_eq!(one.preview()["sharedOnly"], false);
        let regular = inspect(&other).unwrap();
        assert_eq!(regular.preview()["heroes"].as_array().unwrap().len(), 1);
        assert_eq!(regular.preview()["heroes"][0]["name"], alias);
        assert!(regular.preview()["heroes"][0]["sourceName"].is_null());
        assert_eq!(regular.warning_count(), 1);

        let mut game = roster(&homes);
        let preview = press(&mut game, "Tab");
        let details = &preview["panel"]["accounts"]["details"];
        assert_eq!(details["heroes"][1]["sourceName"], name);
        assert_eq!(details["heroes"][1]["name"], format!("{name} 3"));
        assert_eq!(
            press(&mut game, "Enter")["panel"]["accounts"]["confirm"],
            true
        );
        assert!(contents(&homes.root).is_empty());
        assert_eq!(
            press(&mut game, "Enter")["panel"]["accounts"]["copyReady"],
            true
        );
        press(&mut game, "Enter");
        let copied = game.with_files(|_| quest::core::paths::get_quest_dir().unwrap());
        let slot = format!("{}_3.json", name.to_lowercase());
        let expected = fs::read_to_string(&path).unwrap().replacen(
            &format!(r#""character_name": "{name}""#),
            &format!(r#""character_name": "{name} 3""#),
            1,
        );
        assert_eq!(fs::read(copied.join(&slot)).unwrap(), expected.as_bytes());
        let manager = CharacterManager::with_dir(copied).unwrap();
        let imported = manager.load_character(&slot).unwrap();
        assert_eq!(imported.last_save_time, 1_700_000_000);
        assert_eq!(imported.character_name, format!("{name} 3"));
        assert_eq!(manager.list_characters().unwrap().len(), 2);
        assert_eq!(before, contents(&homes.cli));
    }
}

// Names that Quest reserved for files of its own that this game never reads
// or writes. A hero may have had one of them for a long time.
fn reserved_elsewhere() -> Vec<(String, String)> {
    let names: Vec<_> = quest::character::name_validation::RESERVED_NAMES
        .iter()
        .map(|stem| (format!("{stem}.json"), stem))
        .filter(|(file, _)| shared_name(file.as_ref()).is_none())
        .map(|(file, stem)| (format!("{}{}", stem[..1].to_uppercase(), &stem[1..]), file))
        .collect();
    assert!(names.iter().any(|(name, _)| name == "Colony"));
    assert!(names.iter().any(|(name, _)| name == "Voyage"));
    names
}

#[test]
fn a_hero_whose_name_quest_later_reserved_still_plays_beside_the_others() {
    for (name, file) in reserved_elsewhere() {
        let homes = Homes::new();
        for hero in [&*name, "Fern"] {
            let path = homes.save(hero);
            fs::copy(&path, homes.root.join(path.file_name().unwrap())).unwrap();
        }
        let start = contents(&homes.root);
        let fern = &start[OsStr::new("fern.json")];
        let id = |file: &str| {
            let hero: Value =
                serde_json::from_slice(&fs::read(homes.root.join(file)).unwrap()).unwrap();
            hero["character_id"].clone()
        };
        let original = id(&file);

        // Looking at the roster changes nothing, here or in the account list.
        assert_eq!(peek_heroes(&homes.root).unwrap().len(), 2);
        let mut game = roster(&homes);
        let lobby = press(&mut game, "Up")["panel"]["lobby"].clone();
        assert_eq!(lobby["heroes"].as_array().unwrap().len(), 2, "{name}");
        assert_eq!(lobby["warning"], "");
        assert_eq!(lobby["readOnly"], false);
        assert_eq!(contents(&homes.root), start);

        let row = |lobby: &Value, name: &str| {
            let heroes = lobby["heroes"].as_array().unwrap();
            heroes.iter().position(|h| h["name"] == name).unwrap()
        };
        let choose = |game: &mut crate::Session, name: &str| {
            let lobby = press(game, "Up")["panel"]["lobby"].clone();
            let (from, to) = (lobby["cursor"].as_u64().unwrap(), row(&lobby, name) as u64);
            for _ in from..to {
                press(game, "Down");
            }
        };
        choose(&mut game, &name);
        assert_eq!(press(&mut game, "Enter")["hero"], *name);
        game.state.character_level += 3;
        game.with_files(|s| s.save());
        assert_eq!(game.ui.profiles.save_warning, "");
        assert_eq!(id(&file), original);
        assert_eq!(contents(&homes.root)[OsStr::new("fern.json")], *fern);

        // Closing in the middle of a save must not lose the account either.
        drop(game);
        interrupt(&homes.root, &format!("save {file}"), 1);
        let mut game = roster(&homes);
        let manager = CharacterManager::with_dir(homes.root.clone()).unwrap();
        assert_eq!(manager.load_character(&file).unwrap().character_level, 11);
        assert_eq!(contents(&homes.root)[OsStr::new("fern.json")], *fern);

        // The player can give the hero another name but never take this one.
        let rename = |game: &mut crate::Session, to: &str| {
            press(game, "R");
            for c in to.chars() {
                press(game, &format!("Text:{c}"));
            }
            press(game, "Enter")["panel"]["lobby"].clone()
        };
        choose(&mut game, "Fern");
        let refused = rename(&mut game, &name);
        assert_eq!(refused["page"], "rename");
        assert_eq!(id(&file), original);
        assert_eq!(contents(&homes.root)[OsStr::new("fern.json")], *fern);
        press(&mut game, "Escape");
        choose(&mut game, &name);
        let renamed = rename(&mut game, "River");
        assert_eq!(renamed["page"], "heroes");
        assert_eq!(id("river.json"), original);
        assert!(!homes.root.join(&file).exists());
        assert_eq!(contents(&homes.root)[OsStr::new("fern.json")], *fern);
        // Free again, and still refused to a new hero.
        press(&mut game, "N");
        for c in name.chars() {
            press(&mut game, &format!("Text:{c}"));
        }
        let refused = press(&mut game, "Enter")["panel"]["lobby"].clone();
        assert_eq!(refused["page"], "create");
        assert_eq!(refused["warning"], format!("Name '{name}' is reserved"));
        assert!(!homes.root.join(&file).exists());
    }
}

#[test]
fn a_hero_whose_name_quest_later_reserved_is_imported_unchanged() {
    for (name, file) in reserved_elsewhere() {
        let homes = Homes::new();
        let path = homes.save(&name);
        homes.save("Fern");
        let original = contents(&homes.cli);
        for (source, heroes) in [(&homes.cli, 2), (&path, 1)] {
            let found = inspect(source).unwrap();
            let preview = found.preview();
            let list = preview["heroes"].as_array().unwrap();
            assert_eq!(list.len(), heroes);
            assert!(list.iter().any(|h| h["name"] == *name));
            assert!(list.iter().all(|h| h["sourceName"].is_null()));
            assert_eq!(found.warning_count(), 0);
            let copy = homes.publish(&found);
            assert_eq!(
                fs::read(copy.join(&file)).unwrap(),
                fs::read(&path).unwrap()
            );
            assert_eq!(
                Writable::open(&copy).unwrap().heroes().unwrap().len(),
                heroes
            );
        }
        assert_eq!(contents(&homes.cli), original);
    }
}

#[test]
fn renamed_exports_keep_shared_progress_and_recheck_the_original_bytes() {
    let homes = Homes::new();
    homes.campaign();
    let file = homes.save("Past");
    edit(&file, |v| v["character_name"] = json!("LOOM"));
    let one = inspect(&file).unwrap();
    assert_eq!(one.preview()["shared"].as_array().unwrap().len(), 5);
    assert_eq!(one.preview()["heroes"][0]["name"], "LOOM 2");
    let path = homes.publish(&one);
    assert_eq!(
        fs::read(path.join("loom.json")).unwrap(),
        fs::read(homes.cli.join("loom.json")).unwrap()
    );
    assert!(path.join("loom_2.json").is_file());
    edit(&file, |v| v["last_save_time"] = json!(1_700_000_000));
    assert_eq!(one.publish(&homes.root), Err(CHANGED.into()));
    let shared = homes.cli.join("loom.json");
    assert!(inspect(&shared).is_err());
    fs::write(shared, br#"{"character_name":"Loom"}"#).unwrap();
    assert!(inspect(&homes.cli)
        .err()
        .unwrap()
        .contains("Loom of Worlds"));
}

#[test]
fn previous_migration_label_and_old_combat_timer_survive_import_and_reopen() {
    // The terminal migration in f54c32e assigned this exact 18-byte name.
    let homes = Homes::new();
    let path = homes.save("Imported Character");
    edit(&path, |v| {
        v["checksum"] = json!("legacy");
        for key in [
            "active_dungeon",
            "fishing",
            "stormglass",
            "stormglass_discovered",
            "storm_sigils",
            "zone_progression",
            "ascension_level",
        ] {
            v.as_object_mut().unwrap().remove(key);
        }
        let combat = v["combat_state"].as_object_mut().unwrap();
        combat.remove("player_attack_timer");
        combat.remove("enemy_attack_timer");
        combat.insert("attack_timer".into(), json!(0.25));
    });
    let before = contents(&homes.cli);
    let mut game = roster(&homes);
    let copied = import(&mut game);
    assert_eq!(
        fs::read(copied.join("imported_character.json")).unwrap(),
        fs::read(&path).unwrap()
    );
    let manager = CharacterManager::with_dir(copied).unwrap();
    let loaded = manager.load_character("imported_character.json").unwrap();
    assert_eq!(loaded.combat_state.player_attack_timer, 0.25);
    assert_eq!(press(&mut game, "Enter")["hero"], "Imported Character");
    assert_eq!(game.state.character_id, loaded.character_id);
    press(&mut game, "Escape");
    drop(game);
    let mut resumed = roster(&homes);
    assert_eq!(press(&mut resumed, "Enter")["hero"], "Imported Character");
    assert_eq!(resumed.state.character_id, loaded.character_id);
    assert_eq!(before, contents(&homes.cli));
    edit(&path, |v| {
        v["character_name"] = json!("Imported Character 2")
    });
    assert!(inspect(&path).is_err());
}

#[test]
fn legacy_roster_preview_shows_every_new_name_before_confirmation() {
    let homes = Homes::new();
    for name in ["Achievements", "Enhancement", "LoOm"] {
        homes.save(name);
    }
    let before = contents(&homes.cli);
    let mut game = roster(&homes);
    let mut frames = BTreeMap::new();
    frames.insert("First", press(&mut game, "Tab"));
    frames.insert("Confirm", press(&mut game, "Enter"));
    for frame in frames.values_mut() {
        let panel = &mut frame["panel"]["accounts"];
        assert_eq!(panel["enabled"], true);
        assert_eq!(panel["details"]["heroes"].as_array().unwrap().len(), 3);
        assert_eq!(panel["details"]["sharedOnly"], false);
        panel["source"] = json!("Older Quest account");
    }
    assert_eq!(frames["Confirm"]["panel"]["accounts"]["confirm"], true);
    press(&mut game, "Escape");
    assert!(contents(&homes.root).is_empty());
    assert_eq!(before, contents(&homes.cli));
    if std::env::var_os("QUEST_CAPTURE_LEGACY").is_some() {
        let out = Path::new("../Saved/ArtReview");
        fs::create_dir_all(out).unwrap();
        fs::write(
            out.join("EarlierNames.json"),
            serde_json::to_vec(&frames).unwrap(),
        )
        .unwrap();
    }
}

#[test]
fn old_achievements_hero_earns_offline_xp_once_and_coexists_with_the_shared_file() {
    use quest::{core::xp::xp_for_next_level, input::GameOverlay};
    let homes = Homes::new();
    let file = homes.save("Achievements");
    let saved = clock::now_secs() - 8 * 24 * 3600;
    edit(&file, |v| v["last_save_time"] = json!(saved));
    let original = contents(&homes.cli);
    let mut game = roster(&homes);
    let copied = import(&mut game);
    let manager = CharacterManager::with_dir(copied.clone()).unwrap();
    let hero = || manager.load_character("achievements_2.json").unwrap();
    let before = hero();
    assert_eq!(before.last_save_time, saved);
    assert!(!copied.join("achievements.json").exists());
    let first = press(&mut game, "Enter");
    assert_eq!(first["hero"], "Achievements 2");
    let GameOverlay::OfflineWelcome { report } = &game.ui.overlay else {
        panic!("Expected the original offline report")
    };
    let expected = expected_offline_xp(&before, report.elapsed_seconds);
    let credited = hero();
    let spent: u64 = (before.character_level..credited.character_level)
        .map(xp_for_next_level)
        .sum();
    assert!(expected > 0 && credited.last_save_time > saved);
    assert_eq!(
        spent + credited.character_xp,
        before.character_xp + expected
    );
    assert_eq!(credited.character_id, before.character_id);

    assert_eq!(
        validation::shared(
            "achievements.json",
            &fs::read(copied.join("achievements.json")).unwrap()
        ),
        Ok(None)
    );
    assert_eq!(manager.list_characters().unwrap().len(), 1);
    drop(game);
    let mut reopened = roster(&homes);
    let second = press(&mut reopened, "Enter");
    assert_ne!(second["panel"]["decision"]["mode"], "OfflineWelcome");
    assert_eq!(reopened.state.character_level, credited.character_level);
    assert_eq!(reopened.state.character_xp, credited.character_xp);
    assert_eq!(reopened.state.character_id, before.character_id);
    press(&mut reopened, "Escape");
    assert_eq!(hero().character_id, before.character_id);
    assert_eq!(original, contents(&homes.cli));
}

#[test]
fn import_stays_on_original_until_chosen_and_exposes_both_versions_on_restart() {
    let homes = Homes::new();
    let marker = homes.root.join(".active-account");
    let local = CharacterManager::with_dir(homes.root.clone()).unwrap();
    let mut nia = fixtures::fresh("Nia", 0);
    nia.character_level = 16;
    local.save_character(&nia).unwrap();
    let source = homes.save("Rowan");
    edit(&source, |v| v["character_level"] = json!(42));
    let cli = contents(&homes.cli);
    let existing = contents(&homes.root);
    let mut frames = BTreeMap::new();
    let mut game = roster(&homes);
    press(&mut game, "Tab");
    press(&mut game, "Enter");
    frames.insert("Choose", press(&mut game, "Enter"));
    let ready = &frames["Choose"]["panel"]["accounts"];
    assert_eq!(ready["currentAccount"], "Local heroes");
    assert_eq!(ready["rows"][1]["heroes"][0]["name"], "Nia");
    assert_eq!(ready["rows"][2]["new"], true);
    let first_name = ready["rows"][2]["name"].clone();
    assert_eq!(ready["copyReady"], true);
    assert_eq!(ready["cursor"], 2);
    assert!(!marker.exists());
    drop(game); // Quit immediately after publication without choosing it.

    let mut game = roster(&homes);
    let home = press(&mut game, "");
    let lobby = &home["panel"]["lobby"];
    assert_eq!(lobby["heroes"][0]["name"], "Nia");
    assert_eq!(lobby["otherAccounts"][0]["heroes"][0]["name"], "Rowan");
    assert_eq!(press(&mut game, "Tab")["panel"]["accounts"]["cursor"], 1);
    press(&mut game, "Down");
    assert_eq!(
        press(&mut game, "Enter")["panel"]["lobby"]["heroes"][0]["level"],
        42
    );
    let id = fs::read_to_string(&marker).unwrap();
    let first = homes.root.join(&id);
    drop(game);
    // Simulate subsequent play on just the first independent copy.
    edit(&first.join("rowan.json"), |v| {
        v["character_level"] = json!(86)
    });
    let advanced = contents(&first);

    let mut game = roster(&homes);
    let active = press(&mut game, "Tab");
    assert_eq!(active["panel"]["accounts"]["cursor"], 2);
    assert_eq!(active["panel"]["accounts"]["import"], false);
    let review = press(&mut game, "Text:i");
    assert_eq!(review["panel"]["accounts"]["duplicate"], true);
    assert_eq!(review["panel"]["accounts"]["rows"][2]["matching"], true);
    let mut confirm = press(&mut game, "Enter");
    assert_eq!(confirm["panel"]["accounts"]["duplicate"], true);
    confirm["panel"]["accounts"]["source"] = json!("Terminal Quest");
    frames.insert("Repeat", confirm);
    assert_eq!(review["panel"]["accounts"]["existingHero"]["level"], 86);
    let resume = press(&mut game, "Enter");
    assert_eq!(resume["panel"]["accounts"]["confirm"], false);
    assert_eq!(
        resume["panel"]["accounts"]["details"]["heroes"][0]["level"],
        86
    );
    assert_eq!(
        resume["panel"]["accounts"]["rows"]
            .as_array()
            .unwrap()
            .len(),
        3
    );
    press(&mut game, "Text:i");
    press(&mut game, "Enter");
    frames.insert("Second", press(&mut game, "Text:c"));
    let rows = &frames["Second"]["panel"]["accounts"]["rows"];
    assert!(rows[2]["name"].as_str().unwrap().starts_with("CLI copy 2"));
    assert!(rows[3]["name"].as_str().unwrap().starts_with("CLI copy 1"));
    assert_eq!(rows[3]["name"], first_name);
    assert_eq!(frames["Second"]["panel"]["accounts"]["copyReady"], true);
    assert_eq!(fs::read_to_string(&marker).unwrap(), id);
    assert_eq!(
        press(&mut game, "R")["panel"]["accounts"]["copyReady"],
        true
    );
    let stayed = press(&mut game, "Escape");
    assert_eq!(stayed["panel"]["lobby"]["heroes"][0]["level"], 86);
    assert_eq!(fs::read_to_string(&marker).unwrap(), id);
    drop(game);

    let mut game = roster(&homes);
    frames.insert("Reopened", press(&mut game, ""));
    let lobby = &frames["Reopened"]["panel"]["lobby"];
    assert_eq!(lobby["heroes"][0]["level"], 86);
    assert_eq!(lobby["otherAccounts"][0]["heroes"][0]["name"], "Nia");
    assert_eq!(lobby["otherAccounts"][1]["heroes"][0]["level"], 42);
    frames.insert("Accounts", press(&mut game, "Tab"));
    assert_eq!(frames["Accounts"]["panel"]["accounts"]["cursor"], 3);
    press(&mut game, "Up");
    assert_eq!(
        press(&mut game, "Enter")["panel"]["lobby"]["heroes"][0]["level"],
        42
    );
    let second = homes.root.join(fs::read_to_string(&marker).unwrap());
    assert_ne!(first, second);
    assert_eq!(
        fs::read(second.join("rowan.json")).unwrap(),
        fs::read(source).unwrap()
    );
    frames.insert("Local", press(&mut game, "Text:l"));
    assert_eq!(frames["Local"]["panel"]["accounts"]["cursor"], 1);
    assert_eq!(
        press(&mut game, "Enter")["panel"]["lobby"]["heroes"][0]["name"],
        "Nia"
    );
    drop(game);
    let mut game = roster(&homes);
    frames.insert("Home", press(&mut game, ""));
    assert_eq!(frames["Home"]["panel"]["lobby"]["heroes"][0]["level"], 16);
    assert_eq!(contents(&first), advanced);
    assert_eq!(contents(&homes.root), existing);
    assert_eq!(contents(&homes.cli), cli);
    if std::env::var("QUEST_CAPTURE_FIXTURES").as_deref() == Ok("1") {
        let out = Path::new("../Saved/ArtReview");
        fs::create_dir_all(out).unwrap();
        fs::write(
            out.join("AccountChoice.json"),
            serde_json::to_vec(&frames).unwrap(),
        )
        .unwrap();
    }
}

#[test]
fn import_cancel_keeps_a_draft_and_duplicate_follows_saved_identity_not_name() {
    let homes = Homes::new();
    homes.save("Rowan");
    let mut game = roster(&homes);
    for c in "Lily".chars() {
        press(&mut game, &format!("Text:{c}"));
    }
    press(&mut game, "Tab");
    press(&mut game, "Enter");
    press(&mut game, "Enter");
    assert_eq!(press(&mut game, "Escape")["panel"]["lobby"]["name"], "Lily");
    assert!(!homes.root.join(".active-account").exists());
    press(&mut game, "Enter");
    let local = contents(&homes.root);
    let picker = press(&mut game, "Tab");
    assert_eq!(
        picker["panel"]["accounts"]["rows"]
            .as_array()
            .unwrap()
            .len(),
        3
    );
    press(&mut game, "Down");
    press(&mut game, "Enter");
    press(&mut game, "R");
    for c in "Lily".chars() {
        press(&mut game, &format!("Text:{c}"));
    }
    assert_eq!(
        press(&mut game, "Enter")["panel"]["lobby"]["heroes"][0]["name"],
        "Lily"
    );
    press(&mut game, "Tab");
    let repeat = press(&mut game, "Text:i");
    let rows = &repeat["panel"]["accounts"]["rows"];
    assert_eq!(rows[1]["matching"], false);
    assert_eq!(rows[2]["matching"], true);
    assert_eq!(press(&mut game, "Text:e")["panel"]["accounts"]["cursor"], 2);
    assert_eq!(contents(&homes.root), local);
}

#[test]
fn local_play_after_a_missing_copy_is_an_explicit_choice_but_browsing_is_not() {
    for create in [false, true] {
        let homes = Homes::new();
        homes.save("Rowan");
        if !create {
            CharacterManager::with_dir(homes.root.clone())
                .unwrap()
                .save_character(&fixtures::fresh("Nia", 0))
                .unwrap();
        }
        let copy = import(&mut roster(&homes));
        let moved = homes.tmp.join("missing");
        fs::rename(&copy, &moved).unwrap();
        let marker = homes.root.join(".active-account");
        let mut game = roster(&homes);
        let first = press(&mut game, if create { "Text:N" } else { "Up" });
        assert!(first["panel"]["lobby"]["warning"]
            .as_str()
            .unwrap()
            .contains("previous copy"));
        assert_ne!(fs::read(&marker).unwrap(), b"local");
        if create {
            press(&mut game, "Text:i");
            press(&mut game, "Text:a");
        }
        press(&mut game, "Enter");
        assert_eq!(fs::read(&marker).unwrap(), b"local");
        drop(game);
        fs::rename(&moved, &copy).unwrap();
        let reopened = press(&mut roster(&homes), "");
        assert_eq!(reopened["panel"]["lobby"]["heroes"][0]["name"], "Nia");
        assert_eq!(
            reopened["panel"]["lobby"]["otherAccounts"][0]["heroes"][0]["name"],
            "Rowan"
        );
    }
}

#[test]
fn the_roster_hint_never_replays_a_pending_save_or_follows_links() {
    let homes = Homes::new();
    homes.campaign();
    let copy = homes.publish(&inspect(&homes.cli).unwrap());
    interrupt(&copy, "save", 1);
    let pending = contents(&copy);
    assert!(copy.join(PENDING).exists());
    symlink(&homes.cli, homes.root.join("import-2")).unwrap();
    let first = press(&mut roster(&homes), "");
    assert_eq!(
        first["panel"]["lobby"]["otherAccounts"]
            .as_array()
            .unwrap()
            .len(),
        1
    );
    assert_eq!(
        first["panel"]["lobby"]["otherAccounts"][0]["unavailable"],
        true
    );
    assert!(copy.join(PENDING).exists());
    assert_eq!(contents(&copy), pending);
    let link = homes.root.join("import-3");
    fs::create_dir(&link).unwrap();
    symlink(
        homes.cli.join("iris_frost.json"),
        link.join("iris_frost.json"),
    )
    .unwrap();
    assert!(peek_heroes(&link).is_err());
}

#[test]
fn failed_preference_survives_play_until_the_player_can_reselect() {
    let homes = Homes::new();
    CharacterManager::with_dir(homes.root.clone())
        .unwrap()
        .save_character(&fixtures::fresh("Briar", 0))
        .unwrap();
    let marker = homes.root.join(".active-account");
    let invalid = vec![b'x'; 65];
    fs::write(&marker, &invalid).unwrap();
    let mut game = roster(&homes);
    assert_eq!(press(&mut game, "Enter")["hero"], "Briar");
    // The viewport sets QUEST_UNREAL_ROSTER to take this branch on Esc.
    // Avoid changing process-wide flags while other unit tests are running.
    game.with_files(crate::Session::to_select);
    let page = press(&mut game, "");
    assert!(page["panel"]["lobby"]["warning"]
        .as_str()
        .unwrap()
        .contains("next launch"));
    assert_eq!(fs::read(&marker).unwrap(), invalid);
    fs::write(&marker, b"import-123").unwrap();
    press(&mut game, "Tab");
    press(&mut game, "Text:l");
    let selected = press(&mut game, "Enter");
    assert_eq!(selected["panel"]["lobby"]["warning"], "");
    assert_eq!(fs::read(&marker).unwrap(), b"local");
}

fn player() -> Homes {
    let mut homes = Homes::new();
    homes.root = homes.root.join("Saved/QuestProfiles");
    fs::create_dir_all(&homes.root).unwrap();
    homes
}

fn buy_hearthstone(game: &mut crate::Session) {
    use quest::haven::{try_build_room, HavenRoomId::Hearthstone};
    assert_eq!(
        try_build_room(Hearthstone, &mut game.haven, &mut game.state.prestige_rank),
        Some((1, 1))
    );
    game.save();
}

fn purchase(homes: &Homes, cut: Option<usize>) -> Vec<u8> {
    let path = homes.root.join("oak.json");
    fs::copy(homes.save("Oak"), &path).unwrap();
    edit(&path, |v| v["prestige_rank"] = json!(10));
    let mut game = roster(homes);
    press(&mut game, "Enter");
    game.haven.discovered = true;
    game.with_files(crate::Session::save);
    let mut cloud = Cloud::beside(&homes.root).unwrap();
    cloud.arrive().unwrap(); // daily backup of the unspent balance
    cloud.send();
    let good = fs::read(homes.tmp.join("QuestProfiles/Cloud/heroes.json")).unwrap();
    if let Some(n) = cut {
        interrupt(&homes.root, "purchase", n);
    } else {
        game.with_files(buy_hearthstone);
    }
    assert_eq!(homes.root.join(PENDING).exists(), cut.is_some());
    good
}

fn balance(path: &Path) -> (u64, u8) {
    let hero = CharacterManager::with_dir(path.to_owned())
        .unwrap()
        .load_character("oak.json")
        .unwrap();
    (
        hero.prestige_rank,
        with_save_dir(path, || {
            quest::haven::load_haven().room_tier(quest::haven::HavenRoomId::Hearthstone)
        }),
    )
}

#[test]
fn terminal_rollback_blocks_preview_confirmation_and_cloud_without_replaying() {
    use quest::core::save_file::JOURNAL;

    let homes = player();
    let hero = homes.save("Oak");
    edit(&hero, |v| v["prestige_rank"] = json!(10));
    let folder = inspect_for(&homes.cli, &homes.root).unwrap();
    let mut cloud = Cloud::beside(&homes.root).unwrap();
    let copy = homes.publish(&folder);
    cloud.send();
    let pack = homes.tmp.join("QuestProfiles/Cloud/heroes.json");
    let good = fs::read(&pack).unwrap();

    // Even if the visible files haven't changed since preview, only the
    // terminal can tell whether it has finished rolling back.
    let folder = inspect_for(&homes.cli, &homes.root).unwrap();
    let single = inspect_for(&hero, &homes.root).unwrap();
    fs::write(homes.cli.join(JOURNAL), b"incomplete").unwrap();
    assert_eq!(folder.publish(&homes.root).unwrap_err(), CLI_INTERRUPTED);
    #[cfg(unix)]
    {
        // Exercise Quest's actual directory lock and rollback journal.
        fs::remove_file(homes.cli.join(JOURNAL)).unwrap();
        quest::core::save_file::save_group(
            &homes.cli,
            "oak".into(),
            [true, false, false, false],
            || {
                assert_eq!(inspect(&hero).err().as_deref(), Some(BUSY));
                edit(&hero, |v| v["prestige_rank"] = json!(9));
                Err(io::Error::other("interrupted before the room was saved"))
            },
        )
        .unwrap_err();
        assert!(homes.cli.join(JOURNAL).is_file());
    }
    #[cfg(windows)]
    edit(&hero, |v| v["prestige_rank"] = json!(9));
    let before = inventory(&homes.tmp);
    for source in [&homes.cli, &hero] {
        assert_eq!(
            inspect_for(source, &homes.root).err().as_deref(),
            Some(CLI_INTERRUPTED)
        );
    }
    assert_eq!(single.publish(&homes.root).unwrap_err(), CLI_INTERRUPTED);
    assert_eq!(inventory(&homes.tmp), before);

    // A copied journal in an inactive roster must not be read, recovered
    // or packaged as though the charge and purchase had both arrived.
    fs::write(copy.join(JOURNAL), b"incomplete").unwrap();
    edit(&copy.join("oak.json"), |v| v["prestige_rank"] = json!(9));
    let before = inventory(&homes.tmp);
    assert!(peek_heroes(&copy).is_err());
    assert!(Writable::open(&copy).is_err());
    let mut cloud = Cloud::beside(&homes.root).unwrap();
    cloud.send();
    assert!(cloud.unsent());
    assert_eq!(fs::read(&pack).unwrap(), good);
    assert_eq!(inventory(&homes.tmp), before);
}

#[test]
fn interrupted_purchase_import_matches_reopen() {
    for cut in [None, Some(1), Some(0), Some(2), Some(3)] {
        let source = player();
        let good = purchase(&source, cut);
        let pack = source.tmp.join("QuestProfiles/Cloud/heroes.json");
        let before = inventory(&source.tmp);
        let mut cloud = Cloud::beside(&source.root).unwrap();
        if cut.is_some() {
            cloud.send();
            assert!(cloud.unsent());
            assert_eq!(fs::read(&pack).unwrap(), good);
        }
        let dest = Homes::new();
        let folder = dest.publish(&inspect(&source.root).unwrap());
        let single = dest.publish(&inspect(&source.root.join("oak.json")).unwrap());
        assert_eq!(inventory(&source.tmp), before);
        Writable::open(&source.root).unwrap();
        cloud.wait(std::time::Duration::from_secs(6));
        cloud.send();
        assert!(!cloud.unsent());
        let published: Value = serde_json::from_slice(&fs::read(&pack).unwrap()).unwrap();
        for (name, (_, bytes)) in contents(&source.root) {
            assert_eq!(
                published["files"][name.to_str().unwrap()]
                    .as_str()
                    .unwrap()
                    .as_bytes(),
                bytes
            );
        }
        let expected = balance(&source.root);
        assert_eq!(expected, (9, 1));
        assert_eq!(
            (balance(&folder), balance(&single)),
            (expected, expected),
            "cut {cut:?}"
        );
    }
}

// Include marker, scratch, backups, Cloud and private notes, with file IDs,
// modification times, lengths and exact bytes.
fn inventory(path: &Path) -> BTreeMap<PathBuf, (Stamp, Vec<u8>)> {
    let dir = Folder::open(path).unwrap();
    let mut all = BTreeMap::new();
    for entry in fs::read_dir(path).unwrap() {
        let entry = entry.unwrap();
        if entry.file_type().unwrap().is_dir() {
            all.extend(inventory(&entry.path()));
        } else {
            all.insert(
                entry.path(),
                dir.read(&entry.file_name(), FILE_LIMIT).unwrap(),
            );
        }
    }
    all
}

fn picker(dest: &Homes, source: &Path) -> crate::Session {
    let mut game = crate::Session::new();
    game.start_roster_from(&dest.root, source.to_owned(), true)
        .unwrap();
    game
}

fn copies(dest: &Homes) -> Vec<PathBuf> {
    fs::read_dir(&dest.root)
        .unwrap()
        .flatten()
        .filter(|e| crate::accounts::valid_id(&e.file_name().to_string_lossy()))
        .map(|e| e.path())
        .collect()
}

fn scratch(root: &Path) -> PathBuf {
    let plan: Value = serde_json::from_slice(&fs::read(root.join(PENDING)).unwrap()).unwrap();
    root.join(plan[2].as_str().unwrap())
}

#[test]
fn busy_purchase_can_be_cancelled_or_retried_exactly_once() {
    use std::time::{Duration, Instant};
    let source = player();
    purchase(&source, Some(1));
    let dest = Homes::new();
    fs::copy(dest.save("Oak"), dest.root.join("oak.json")).unwrap();
    let original = contents(&dest.root);
    let folder = Folder::open(&source.root).unwrap();
    let lock = folder.lock().unwrap();
    let mut game = picker(&dest, &source.root);
    let now = Instant::now();
    let waiting = game.accounts_view().unwrap();
    assert!(waiting["warning"]
        .as_str()
        .unwrap()
        .contains("automatically"));
    assert_eq!(waiting["enabled"], false);
    for ms in [200, 550, 1200, 2450, 4900] {
        game.retry_import(now + Duration::from_millis(ms));
    }
    assert_eq!(game.accounts_view().unwrap()["warning"], BUSY);
    drop(lock);
    game.retry_import(now + Duration::from_secs(10));
    assert_eq!(game.accounts_view().unwrap()["enabled"], false);
    press(&mut game, "R");
    for cancel in [true, false] {
        let review = press(&mut game, "Enter");
        assert_eq!(review["panel"]["accounts"]["confirm"], true);
        let lock = folder.lock().unwrap();
        press(&mut game, "Enter");
        assert!(copies(&dest).is_empty());
        if cancel {
            press(&mut game, "Escape");
        }
        drop(lock);
        game.retry_import(Instant::now() + Duration::from_millis(300));
        if cancel {
            assert!(copies(&dest).is_empty());
            let held = folder.lock().unwrap();
            // Rendering the Tab frame can itself take longer than the first
            // retry delay. Measure the early tick from before the request.
            let opening = Instant::now();
            press(&mut game, "Tab");
            drop(held);
            game.retry_import(opening + Duration::from_millis(50));
            assert_eq!(game.accounts_view().unwrap()["enabled"], false);
            game.retry_import(Instant::now() + Duration::from_millis(300));
        }
    }
    assert_eq!(game.accounts_view().unwrap()["copyReady"], true);
    game.retry_import(Instant::now() + Duration::from_secs(10));
    let mut again = picker(&dest, &source.root);
    assert_eq!(again.accounts_view().unwrap()["duplicate"], true);
    press(&mut again, "Enter");
    press(&mut again, "Enter");
    assert_eq!(copies(&dest).len(), 1);
    assert_eq!(balance(&copies(&dest)[0]), (9, 1));
    assert_eq!(contents(&dest.root), original);
}

#[test]
fn changing_pending_source_requires_fresh_review_and_backup_is_explicit() {
    for single in [false, true] {
        let source = player();
        purchase(&source, Some(1));
        let dest = Homes::new();
        let selected = if single {
            source.root.join("oak.json")
        } else {
            source.root.clone()
        };
        let mut game = picker(&dest, &selected);
        press(&mut game, "Enter");
        let staged = scratch(&source.root).join("haven.json");
        fs::remove_file(&staged).unwrap();
        let original = inventory(&source.tmp);
        press(&mut game, "Enter");
        assert!(copies(&dest).is_empty());
        game.retry_import(std::time::Instant::now() + std::time::Duration::from_millis(300));
        let pane = game.accounts_view().unwrap();
        assert_eq!(pane["enabled"], true);
        assert_eq!(pane["confirm"], false);
        assert!(pane["warning"].as_str().unwrap().contains("Backup from"));
        assert_eq!(pane["details"]["heroes"][0]["rank"], 10);
        assert_eq!(
            press(&mut game, "Enter")["panel"]["accounts"]["confirm"],
            true
        );
        press(&mut game, "Escape");
        assert!(copies(&dest).is_empty());
        press(&mut game, "Enter");
        press(&mut game, "Enter");
        assert_eq!(copies(&dest).len(), 1);
        assert_eq!(balance(&copies(&dest)[0]), (10, 0));
        assert_eq!(inventory(&source.tmp), original);
        let frozen = inspect_for(&selected, &dest.root).unwrap();
        let hero = frozen.directory.join("oak.json");
        edit(&hero, |v| v["character_id"] = json!("unrelated"));
        assert!(frozen.publish(&dest.root).is_err());
        assert!(inspect_for(&selected, &dest.root).is_err());
        assert_eq!(copies(&dest).len(), 1);
    }
}

#[test]
fn losing_the_marker_between_preview_and_confirmation_cannot_export_a_charge_alone() {
    let source = player();
    let good = purchase(&source, Some(1));
    let dest = Homes::new();
    let preview = inspect_for(&source.root, &dest.root).unwrap();
    fs::remove_file(source.root.join(PENDING)).unwrap();
    let before = inventory(&source.tmp);
    assert!(preview.publish(&dest.root).is_err());
    for selection in [&source.root, &source.root.join("oak.json")] {
        assert!(matches!(inspect_for(selection, &dest.root), Err(e) if e == CONFLICT));
    }
    assert!(cloud::gather(&source.root).is_err());
    assert_eq!(
        fs::read(source.tmp.join("QuestProfiles/Cloud/heroes.json")).unwrap(),
        good
    );
    assert!(copies(&dest).is_empty());
    assert_eq!(inventory(&source.tmp), before);
}

#[test]
fn invalid_recovery_waits_for_changed_metadata_and_never_uses_the_visible_prefix() {
    let source = player();
    purchase(&source, Some(1));
    let dest = Homes::new();
    let stage = scratch(&source.root);
    let away = source.tmp.join("unavailable");
    fs::rename(&stage, &away).unwrap();
    fs::rename(
        source.tmp.join("QuestProfiles/Backups"),
        source.tmp.join("elsewhere"),
    )
    .unwrap();
    let mut game = picker(&dest, &source.root);
    let now = std::time::Instant::now();
    game.retry_import(now + std::time::Duration::from_millis(200));
    assert_eq!(game.accounts_view().unwrap()["enabled"], false);
    fs::rename(away, stage).unwrap();
    game.retry_import(now + std::time::Duration::from_millis(550));
    let pane = game.accounts_view().unwrap();
    assert_eq!(pane["enabled"], true);
    assert_eq!(pane["confirm"], false);
    assert!(copies(&dest).is_empty());
    press(&mut game, "Enter");
    press(&mut game, "Enter");
    assert_eq!(balance(&copies(&dest)[0]), (9, 1));
}

thread_local! {
    pub(super) static FAIL_WRITE: Cell<Option<io::ErrorKind>> = const { Cell::new(None) };
}

#[test]
fn failed_import_cleans_only_its_own_stage_and_cannot_duplicate_another_window() {
    let source = player();
    purchase(&source, Some(1));
    let dest = Homes::new();
    let orphan = dest
        .root
        .join(".quest-copy-0123456789abcdef0123456789abcdef");
    private_dir(&orphan);
    fs::write(orphan.join("oak.json"), b"partial").unwrap();
    let original = inventory(&dest.root);
    let before = inventory(&source.tmp);
    let mut game = picker(&dest, &source.root);
    for (kind, warning) in [
        (io::ErrorKind::StorageFull, FULL),
        (io::ErrorKind::PermissionDenied, DENIED),
    ] {
        press(&mut game, "Enter");
        FAIL_WRITE.set(Some(kind));
        press(&mut game, "Enter");
        assert_eq!(game.accounts_view().unwrap()["warning"], warning);
        assert_eq!(inventory(&dest.root), original);
        assert_eq!(fs::read_dir(&dest.root).unwrap().count(), 1);
        assert_eq!(inventory(&source.tmp), before);
        press(&mut game, "R");
    }
    let other = inspect_for(&source.root, &dest.root).unwrap();
    press(&mut game, "Enter");
    FAIL_WRITE.set(Some(io::ErrorKind::WouldBlock));
    press(&mut game, "Enter");
    assert!(copies(&dest).is_empty());
    dest.publish(&other);
    game.retry_import(std::time::Instant::now() + std::time::Duration::from_millis(300));
    assert_eq!(copies(&dest).len(), 1);
    assert_eq!(balance(&copies(&dest)[0]), (9, 1));
    assert_eq!(inventory(&source.tmp), before);
}

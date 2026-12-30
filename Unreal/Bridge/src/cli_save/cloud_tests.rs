//! Several computers and a stand-in for Steam. It moves one whole file, before
//! a game starts and after it closes, and asks when both sides have changed.
use super::*;
use crate::{
    disk::{block_replacement, private_dir},
    Session,
};
use quest::{character::manager::CharacterManager, core::paths::with_save_dir, fixtures};
use rand::{rngs::StdRng, RngExt, SeedableRng};

struct World(PathBuf);
impl World {
    fn new() -> Self {
        let root =
            std::env::temp_dir().join(format!("quest-steam-{:032x}", rand::random::<u128>()));
        private_dir(&root);
        #[cfg(windows)]
        let root = root.canonicalize().unwrap();
        Self(root)
    }
    fn computer(&self, name: &str) -> Computer {
        let player = self.0.join(name);
        fs::create_dir(&player).unwrap();
        Computer {
            terminal: self.0.join("terminal"),
            player,
            synced: None,
        }
    }
    /// A terminal account with a long campaign.
    fn terminal(&self) -> PathBuf {
        let cli = self.0.join("terminal");
        fs::create_dir(&cli).unwrap();
        let mut hero = fixtures::endgame("Iris Frost", 0, &mut StdRng::seed_from_u64(77));
        fixtures::unlock_storm_sigils(&mut hero);
        hero.active_dungeon = Some(fixtures::dungeon_in_progress(11));
        let mut forge = quest::EnhancementProgress::new();
        forge.discovered = true;
        with_save_dir(&cli, || {
            assert!(quest::main_helpers::persistence::save_files(
                &CharacterManager::new().unwrap(),
                &hero,
                &quest::Achievements::default(),
                &fixtures::haven_built(),
                &forge,
                &fixtures::deep_state_active(UtcTime::now()),
                &fixtures::loom_state_with_shuttle(),
            ));
        });
        cli
    }
}
impl Drop for World {
    fn drop(&mut self) {
        let _ = fs::remove_dir_all(&self.0);
    }
}

struct Computer {
    player: PathBuf,
    terminal: PathBuf,
    synced: Option<Vec<u8>>,
}
impl Computer {
    fn live(&self) -> PathBuf {
        self.player.join("Saved/QuestProfiles")
    }
    fn pack(&self) -> PathBuf {
        self.player.join("Cloud").join(PACK)
    }
    fn local(&self) -> Option<Vec<u8>> {
        fs::read(self.pack()).ok()
    }
    fn place(&self, bytes: &[u8]) {
        fs::create_dir_all(self.pack().parent().unwrap()).unwrap();
        // Steam makes a new file, with permissions of its own.
        let _ = fs::remove_file(self.pack());
        fs::write(self.pack(), bytes).unwrap();
    }
    /// What Steam does before the game starts. `keep` answers its question.
    fn download(&mut self, steam: &mut Option<Vec<u8>>, keep: bool) {
        let (local, before) = (self.local(), self.synced.clone());
        if local == *steam {
            // Nothing to move.
        } else if *steam != before && (local == before || !keep) {
            self.place(steam.as_ref().unwrap());
        } else if local != before {
            *steam = local;
        }
        self.synced = self.local();
    }
    /// What Steam does after the game closes. A conflict waits for the next start.
    fn upload(&mut self, steam: &mut Option<Vec<u8>>) {
        if *steam == self.synced {
            *steam = self.local();
            self.synced = self.local();
        }
    }
    fn try_open(&self) -> Result<Session, String> {
        let mut game = Session::new();
        let cloud = Cloud::beside(&self.live());
        game.start_synced_roster(&self.live(), self.terminal.clone(), false, cloud)?;
        Ok(game)
    }
    fn open(&self) -> Session {
        self.try_open().unwrap()
    }
    fn files(&self) -> Files {
        gather(&self.live()).unwrap()
    }
    fn sent(&self) -> Files {
        decode(&self.local().expect("a file for Steam"))
            .unwrap()
            .unwrap()
            .0
    }
    fn backups(&self) -> Vec<Files> {
        let folder = Folder::open(&self.player.join("Backups")).unwrap();
        backup_names(&folder)
            .iter()
            .map(|name| gather(&folder.path.join(name)).unwrap())
            .collect()
    }
}

fn press(game: &mut Session, key: &str) -> Value {
    game.process_input(Some(key), 0, true);
    serde_json::from_slice(game.frame.as_bytes()).unwrap()
}
fn enter(game: &mut Session, text: &str) -> Value {
    for letter in text.chars() {
        press(game, &format!("Text:{letter}"));
    }
    press(game, "Enter")
}
fn lobby(game: &mut Session) -> Value {
    press(game, "")["panel"]["lobby"].clone()
}
/// Stormglass stands for progress: each number is one evening's play.
fn play(game: &mut Session, evening: u64) {
    press(game, "Enter");
    assert!(game.ui.profiles.lobby.is_none(), "a hero is in the field");
    game.state.stormglass = evening;
    game.state.play_time_seconds += 600;
    game.with_files(Session::save);
    assert_eq!(game.save_warning(), "");
}
fn evenings(files: &Files) -> Vec<u64> {
    files
        .values()
        .filter_map(|text| serde_json::from_str::<Value>(text).ok()?["stormglass"].as_u64())
        .collect()
}
fn edited(files: &Files, path: &str, edit: impl FnOnce(&mut Value)) -> Files {
    let mut files = files.clone();
    let mut save = serde_json::from_str(&files[path]).unwrap();
    edit(&mut save);
    files.insert(path.into(), save.to_string());
    files
}
fn written_by(quest: &str, files: &Files) -> Vec<u8> {
    json!({"format":FORMAT, "quest":quest, "files":files})
        .to_string()
        .into_bytes()
}

#[test]
fn heroes_shared_progress_and_the_open_roster_reach_another_computer() {
    let world = World::new();
    let cli = world.terminal();
    let original: BTreeMap<_, _> = fs::read_dir(&cli)
        .unwrap()
        .map(|e| e.unwrap().path())
        .map(|path| (path.clone(), fs::read(path).unwrap()))
        .collect();
    let (mut home, mut laptop, mut steam) =
        (world.computer("home"), world.computer("laptop"), None);

    // Point at the terminal's folder once, and play.
    let mut game = home.open();
    press(&mut game, "Tab");
    for _ in 0..3 {
        press(&mut game, "Enter");
    }
    play(&mut game, 7);
    drop(game);
    assert_eq!(home.files(), home.sent());
    assert!(home
        .files()
        .keys()
        .any(|path| path.ends_with("/haven.json")));
    home.upload(&mut steam);

    laptop.download(&mut steam, true);
    let mut game = laptop.open();
    assert_eq!(laptop.files(), home.files(), "every byte arrives");
    let shown = lobby(&mut game);
    assert_eq!(shown["notice"], "Continuing from your other computer.");
    assert_eq!(shown["heroes"][0]["name"], "Iris Frost");
    assert_eq!(shown["rooms"], home.open().haven.rooms_built());
    assert_eq!(
        shown["local"], false,
        "the imported roster is open here too"
    );
    play(&mut game, 8);
    drop(game);
    laptop.upload(&mut steam);

    // Back home, the older folder is kept, and nothing warns about it.
    home.download(&mut steam, true);
    let mut game = home.open();
    assert_eq!(evenings(&home.files()), [8]);
    assert!(home.backups().iter().any(|files| evenings(files) == [7]));
    assert_eq!(
        lobby(&mut game)["notice"],
        "Continuing from your other computer."
    );
    assert_eq!(lobby(&mut game)["warning"], "");
    for (path, bytes) in original {
        assert_eq!(fs::read(path).unwrap(), bytes, "the terminal's own files");
    }
}

#[test]
fn the_figure_of_each_hero_reaches_another_computer() {
    let world = World::new();
    let (mut home, mut laptop, mut steam) =
        (world.computer("home"), world.computer("laptop"), None);
    let mut game = home.open();
    press(&mut game, "Right");
    enter(&mut game, "Iris");
    drop(game);
    assert_eq!(home.files(), home.sent());
    home.upload(&mut steam);
    laptop.download(&mut steam, true);
    let mut game = laptop.open();
    assert_eq!(lobby(&mut game)["heroes"][0]["figure"], "female");
    assert_eq!(laptop.files(), home.files());
    press(&mut game, "Left");
    assert_eq!(lobby(&mut game)["heroes"][0]["figure"], "male");
    assert_eq!(laptop.files(), laptop.sent(), "a new look is sent at once");
    drop(game);

    // One that is too long or cannot be read never holds the heroes back.
    let mut files = home.files();
    files.insert(FIGURES.into(), "x".repeat(LIMIT as usize + 1));
    laptop.place(&written_by(revision(), &files));
    let mut game = laptop.open();
    assert_eq!(lobby(&mut game)["heroes"][0]["name"], "Iris");
    assert_eq!(lobby(&mut game)["heroes"][0]["figure"], "male");
    fs::create_dir(laptop.live().join(FIGURES)).unwrap();
    play(&mut game, 1);
    assert!(!laptop.sent().contains_key(FIGURES));
    assert_eq!(evenings(&laptop.sent()), [1]);
}

#[test]
fn opening_the_game_without_playing_gives_steam_nothing_new() {
    let world = World::new();
    let home = world.computer("home");
    let mut game = home.open();
    lobby(&mut game);
    assert!(
        home.local().is_none(),
        "an empty file would compete with the real one"
    );
    enter(&mut game, "Rowan");
    drop(game);
    let before = (
        home.local().unwrap(),
        fs::metadata(home.pack()).unwrap().modified().unwrap(),
    );
    let mut game = home.open();
    assert_eq!(lobby(&mut game)["notice"], "");
    press(&mut game, "Down");
    drop(game);
    assert_eq!(
        before,
        (
            home.local().unwrap(),
            fs::metadata(home.pack()).unwrap().modified().unwrap()
        )
    );
}

#[test]
fn every_change_in_the_menus_reaches_the_file() {
    let world = World::new();
    world.terminal();
    let home = world.computer("home");
    let mut game = home.open();
    enter(&mut game, "Rowan");
    assert!(home.sent().contains_key("rowan.json"));
    press(&mut game, "Text:r");
    enter(&mut game, "Wren");
    assert!(home.sent().contains_key("wren.json") && !home.sent().contains_key("rowan.json"));
    press(&mut game, "Tab");
    press(&mut game, "Text:i");
    press(&mut game, "Enter");
    press(&mut game, "Enter");
    assert!(home
        .sent()
        .keys()
        .any(|path| path.ends_with("/iris_frost.json")));
    assert!(!home.sent().contains_key(CHOICE));
    press(&mut game, "Enter");
    assert!(home.sent()[CHOICE].starts_with("import-"));
    press(&mut game, "Text:l");
    press(&mut game, "Enter");
    assert_eq!(home.sent()[CHOICE], "local");
    press(&mut game, "Text:d");
    enter(&mut game, "Wren");
    assert!(!home.sent().contains_key("wren.json"));
    assert_eq!(home.files(), home.sent());
}

// In parts, because each one plays and saves for real and they can run together.
#[test]
fn no_mix_of_computers_crashes_and_answers_loses_an_evening() {
    evenings_survive(0..3);
}
#[test]
fn no_mix_of_computers_loses_an_evening_part_2() {
    evenings_survive(3..6);
}
#[test]
fn no_mix_of_computers_loses_an_evening_part_3() {
    evenings_survive(6..9);
}
#[test]
fn no_mix_of_computers_loses_an_evening_part_4() {
    evenings_survive(9..12);
}

fn evenings_survive(seeds: std::ops::Range<u64>) {
    for seed in seeds {
        let world = World::new();
        let mut rng = StdRng::seed_from_u64(seed);
        let mut computers = [
            world.computer("a"),
            world.computer("b"),
            world.computer("c"),
        ];
        let mut steam = None;
        // The evening that each one continued from. Zero is a new hero.
        let mut after = BTreeMap::new();
        let mut last = [0; 3];
        for evening in 1..=16 {
            let which = rng.random_range(0..3);
            let computer = &mut computers[which];
            let had = computer.local();
            if rng.random_bool(0.85) {
                computer.download(&mut steam, rng.random_bool(0.5));
            } // Otherwise Steam is offline.
            let mut game = computer.open();
            if computer.files().is_empty() {
                enter(&mut game, "Rowan");
            }
            let found = evenings(&computer.files())[0];
            if computer.local() == had && had.is_some() {
                // Steam brought nothing, so a crash must not take this back.
                assert_eq!(found, last[which], "seed {seed} evening {evening}");
            }
            last[which] = evening;
            let marker = computer.live().join(MARKER);
            let before = (computer.local(), fs::read(&marker).ok());
            play(&mut game, evening);
            drop(game);
            assert_eq!(evenings(&computer.files()), [evening], "seed {seed}");
            after.insert(evening, found);
            match (rng.random_range(0..6), before) {
                // The game stopped after the save and before Steam's copy.
                (0, (Some(pack), Some(sum))) => {
                    computer.place(&pack);
                    fs::write(marker, sum).unwrap();
                }
                // It stopped before the marker.
                (1, (_, Some(sum))) => fs::write(marker, sum).unwrap(),
                _ => (),
            }
            if rng.random_bool(0.85) {
                computer.upload(&mut steam);
            }
            // The latest play of each line must still be somewhere.
            let mut kept: Vec<_> = steam
                .iter()
                .flat_map(|pack| evenings(&decode(pack).unwrap().unwrap().0))
                .collect();
            for computer in &computers {
                if computer.live().exists() {
                    kept.extend(evenings(&computer.files()));
                    kept.extend(computer.backups().iter().flat_map(evenings));
                }
            }
            for last in after
                .keys()
                .filter(|e| !after.values().any(|from| from == *e))
            {
                assert!(
                    kept.contains(last),
                    "seed {seed} lost evening {last} of {evening}"
                );
            }
        }
    }
}

#[test]
fn a_move_that_stopped_half_way_finishes_at_the_next_start() {
    let world = World::new();
    let (mut home, mut laptop, mut steam) =
        (world.computer("home"), world.computer("laptop"), None);
    let mut game = home.open();
    enter(&mut game, "Rowan");
    play(&mut game, 1);
    drop(game);
    home.upload(&mut steam);
    laptop.download(&mut steam, true);
    drop(laptop.open());
    let whole = laptop.files();
    // The old folder has left and the new one was still being written.
    let scratch = laptop.player.join(format!("Saved/.quest-copy-{:032x}", 7));
    fs::rename(
        laptop.live(),
        laptop.player.join("Backups/2026-01-01 00.00.00"),
    )
    .unwrap();
    fs::create_dir(&scratch).unwrap();
    fs::write(scratch.join("rowan.json"), "{").unwrap();
    drop(laptop.open());
    assert_eq!(laptop.files(), whole);
    assert!(!scratch.exists());
}

#[test]
fn a_newer_quest_is_never_opened_and_loses_nothing() {
    let world = World::new();
    world.terminal();
    let home = world.computer("home");
    let mut game = home.open();
    press(&mut game, "Tab");
    for _ in 0..3 {
        press(&mut game, "Enter");
    }
    play(&mut game, 1);
    drop(game);
    let files = home.files();
    let path = |name: &str| files.keys().find(|p| p.ends_with(name)).unwrap().clone();
    // The same files from another revision open. No field is new to this one.
    home.place(&written_by("another", &files));
    drop(home.open());
    type Change = fn(&mut Value);
    let changes: [(&str, Change); 7] = [
        ("iris_frost.json", |save| save["new"] = json!(1)),
        ("iris_frost.json", |save| {
            save["version"] = json!(SAVE_FILE_VERSION + 1)
        }),
        ("iris_frost.json", |save| {
            save["combat_state"]["new"] = json!([])
        }),
        ("iris_frost.json", |save| {
            save["equipment"]["weapon"]["new"] = json!(false)
        }),
        ("haven.json", |save| save["new"] = json!({})),
        ("deep.json", |save| save["persistent"]["new"] = json!(1)),
        ("loom.json", |save| {
            save["persistent"]["version"] = json!(LOOM_SAVE_VERSION + 1)
        }),
    ];
    for (name, change) in changes {
        let pack = written_by("another", &edited(&files, &path(name), change));
        home.place(&pack);
        // On this computer too, if an older build comes back.
        for marker in [None, Some(format!("{:016x}", checksum(&pack)))] {
            if let Some(sum) = marker {
                fs::write(home.live().join(MARKER), sum).unwrap();
            }
            assert_eq!(home.try_open().err().as_deref(), Some(NEWER), "{name}");
            assert_eq!(
                (home.files(), home.local().unwrap()),
                (files.clone(), pack.clone())
            );
        }
    }
    home.place(&json!({"format":FORMAT + 1}).to_string().into_bytes());
    assert_eq!(home.try_open().err().as_deref(), Some(NEWER));
}

#[test]
fn old_deep_rosters_compare_by_mercenary_and_validate_legacy_injuries() {
    let mut deep = json!(fixtures::deep_state_active(UtcTime::now()));
    let merc = |id: u64, status: Value| {
        json!({
            "id":id, "name":"Briar", "archetype":"Scout", "power":2,
            "resilience":3, "expertise":4, "level":1, "missions_completed":0, "status":status
        })
    };
    deep["prestige"]["roster"] = json!([
        merc(2, json!({"OnMission":1})),
        merc(1, json!({"Injured":{"missions_remaining":2}}))
    ]);
    assert!(understood("deep.json", &deep.to_string()));
    let injury = "/prestige/roster/1/status/Injured";
    deep.pointer_mut(injury).unwrap()["future"] = json!(true);
    assert!(!understood("deep.json", &deep.to_string()));
    *deep.pointer_mut(injury).unwrap() = json!({"missions_remaining":u32::MAX});
    assert!(!understood("deep.json", &deep.to_string()));
}

#[test]
fn fields_that_quest_dropped_are_not_taken_for_a_newer_quest() {
    let corpus =
        Path::new(env!("CARGO_MANIFEST_DIR")).join("../../QuestCore/tests/fixtures/saves/v1");
    let mut hero: Value =
        serde_json::from_slice(&fs::read(corpus.join("fresh.json")).unwrap()).unwrap();
    assert!(understood("fresh.json", &hero.to_string()));
    for flag in [
        "vessel_launched",
        "vessel_arrived",
        "last_crossing_complete",
        "vessel_transition_played",
    ] {
        hero[flag] = json!(false);
    }
    assert!(understood("fresh.json", &hero.to_string()));
    hero["a_flag_from_a_newer_quest"] = json!(false);
    assert!(!understood("fresh.json", &hero.to_string()));

    let mut account = json!(quest::Achievements::default());
    for total in [
        "total_souls_delivered",
        "souls_lost_lifetime",
        "waypoints_docked_mask",
        "pilgrims_hailed_mask",
    ] {
        account[total] = json!(0);
    }
    assert!(understood("achievements.json", &account.to_string()));
    account["a_total_from_a_newer_quest"] = json!(0);
    assert!(!understood("achievements.json", &account.to_string()));
}

#[test]
fn every_save_that_quest_supports_counts_as_understood() {
    let corpus =
        Path::new(env!("CARGO_MANIFEST_DIR")).join("../../QuestCore/tests/fixtures/saves/v1");
    let mut seen = 0;
    for entry in fs::read_dir(corpus).unwrap() {
        let path = entry.unwrap().path();
        let name = path.file_name().unwrap().to_str().unwrap();
        let text = fs::read_to_string(&path).unwrap();
        assert!(understood(name, &text), "{name}");
        seen += 1;
    }
    assert!(seen > 10);
    assert!(
        understood("rowan.json", "not a save"),
        "damage is not a newer version"
    );
}

#[test]
fn a_damaged_or_hostile_file_leaves_this_computers_heroes_alone() {
    let world = World::new();
    let home = world.computer("home");
    let mut game = home.open();
    enter(&mut game, "Rowan");
    drop(game);
    let files = home.files();
    let named = |path: &str| {
        written_by(
            revision(),
            &Files::from([(path.to_owned(), "{}".to_owned())]),
        )
    };
    for bytes in [
        b"".to_vec(),
        b"{\"format\":1".to_vec(),
        b"{\"format\":1,\"files\":{\"rowan.json\":4}}".to_vec(),
        named("../rowan.json"),
        named("/rowan.json"),
        named("import-1/../../rowan.json"),
        named("elsewhere/rowan.json"),
        named("import-1\\rowan.json"),
        named(".cloud.json"),
        named("rowan.sh"),
        named("C:rowan.json"),
    ] {
        home.place(&bytes);
        let mut game = home.open();
        assert_eq!(lobby(&mut game)["warning"], DAMAGED);
        press(&mut game, "Down");
        drop(game);
        assert_eq!(home.files(), files);
        assert_eq!(
            home.local().unwrap(),
            bytes,
            "kept until there is progress to write"
        );
    }
    let mut game = home.open();
    play(&mut game, 1);
    assert_eq!(home.files(), home.sent());
}

#[test]
fn progress_that_steam_did_not_keep_is_two_keys_away() {
    let world = World::new();
    let (mut home, mut laptop, mut steam) =
        (world.computer("home"), world.computer("laptop"), None);
    let mut game = home.open();
    enter(&mut game, "Rowan");
    play(&mut game, 1);
    drop(game);
    home.upload(&mut steam);
    laptop.download(&mut steam, true);
    let mut game = laptop.open();
    for evening in 2..5 {
        game.with_files(Session::to_select);
        play(&mut game, evening);
    }
    drop(game);
    // Home changes too, and the player picks Steam's copy on the laptop.
    let mut game = home.open();
    play(&mut game, 9);
    drop(game);
    home.upload(&mut steam);
    laptop.download(&mut steam, false);
    let mut game = laptop.open();
    assert_eq!(evenings(&laptop.files()), [9]);
    assert!(lobby(&mut game)["notice"]
        .as_str()
        .unwrap()
        .contains("press Tab, then I"));
    press(&mut game, "Tab");
    let review = press(&mut game, "Text:i")["panel"]["accounts"].clone();
    assert_eq!(
        (&review["import"], &review["enabled"]),
        (&json!(true), &json!(true))
    );
    assert!(review["source"].as_str().unwrap().contains("Backups"));
    press(&mut game, "Enter");
    press(&mut game, "Text:c");
    press(&mut game, "Enter");
    let mut found = evenings(&laptop.files());
    found.sort();
    assert_eq!(found, [4, 9], "both, in separate rosters");
}

#[test]
fn a_failed_copy_warns_retries_and_never_blocks_the_save() {
    let world = World::new();
    let home = world.computer("home");
    let mut game = home.open();
    enter(&mut game, "Rowan");
    play(&mut game, 1);
    let before = home.local().unwrap();
    let release = block_replacement(&home.pack());
    game.state.stormglass = 2;
    game.with_files(Session::save);
    assert_eq!(press(&mut game, "")["saveWarning"], UNSENT);
    let local = CharacterManager::with_dir(home.live()).unwrap();
    assert_eq!(local.load_character("rowan.json").unwrap().stormglass, 2);
    assert_eq!(home.local().unwrap(), before);
    release();
    let retry = |game: &mut Session| {
        game.with_files(|_| ());
    };
    retry(&mut game);
    assert_eq!(evenings(&home.sent()), [1], "not on every frame");
    assert_eq!(game.save_warning(), UNSENT);
    game.library.as_mut().unwrap().wait_for_steam(RETRY);
    retry(&mut game);
    assert_eq!(evenings(&home.sent()), [2]);
    assert_eq!(home.sent(), home.files());
    assert_eq!(press(&mut game, "")["saveWarning"], "");
}

#[test]
fn backups_are_daily_and_old_ones_go_unless_they_hold_something_else() {
    let world = World::new();
    let home = world.computer("home");
    let mut game = home.open();
    enter(&mut game, "Rowan");
    drop(game);
    drop(home.open());
    drop(home.open());
    assert_eq!(home.backups(), [home.files()]);
    let folder = home.player.join("Backups");
    for day in 1..=28 {
        let old = folder.join(format!("2025-01-{day:02} 10.00.00"));
        fs::create_dir_all(old.join("import-5")).unwrap();
        fs::write(old.join("import-5/iris.json"), "{}").unwrap();
    }
    fs::write(
        folder.join("2025-01-02 10.00.00/import-5/notes.txt"),
        "mine",
    )
    .unwrap();
    fs::create_dir(folder.join("My own copy")).unwrap();
    drop(home.open());
    let names = backup_names(&Folder::open(&folder).unwrap());
    assert_eq!(names.len(), KEEP + 1, "{names:?}");
    assert_eq!(names[0], "2025-01-02 10.00.00");
    assert!(folder
        .join("2025-01-02 10.00.00/import-5/iris.json")
        .exists());
    assert!(folder.join("My own copy").exists());
}

#[test]
fn pointing_at_the_home_folder_finds_the_hidden_one() {
    let world = World::new();
    let hidden = world.0.join(".quest");
    assert_eq!(terminal_folder(world.0.clone()), world.0);
    fs::create_dir(&hidden).unwrap();
    assert_eq!(terminal_folder(world.0.clone()), hidden);
    assert_eq!(terminal_folder(hidden.clone()), hidden);
    fs::write(world.0.join("oak.json"), b"{}").unwrap();
    assert_eq!(terminal_folder(world.0.clone()), world.0);
}

//! The seam to upstream Quest. The build script uses this file to cut blocks
//! out of the terminal's source. The tests compare those blocks, and the ones
//! the bridge repeats by hand, with the text last reviewed in upstream.lock.
//! Unreal/Tools/upstream.py reads the same lock without compiling anything.
use std::{fmt, fs, ops::Deref};

/// The build script and the tests both start in Unreal/Bridge.
pub const QUEST: &str = "../../QuestCore/";

/// An anchor has to be unique, so a new earlier match can never take the place
/// of the reviewed one. Taking the last of several has to be a deliberate choice.
#[derive(Clone, Copy, PartialEq)]
pub enum Pick {
    Only,
    #[allow(dead_code)] // No anchor repeats at the moment.
    Last,
}

/// Upstream text, the anchors that found it and the bridge code relying on it.
pub struct Source {
    at: String,
    text: String,
    user: String,
}

impl Source {
    pub fn read(file: &str, user: &str) -> Result<Self, String> {
        let text = fs::read_to_string(format!("{QUEST}{file}"))
            .map_err(|e| format!("Quest moved {file} ({e})"))?;
        Ok(Self {
            at: file.into(),
            text,
            user: user.into(),
        })
    }

    /// The block runs up to the nearest end after its start. A closer end can
    /// only shorten it, which changes the hash.
    pub fn cut(&self, pick: Pick, start: &str, end: &str) -> Result<Self, String> {
        let at = &self.at;
        let found = self.text.matches(start).count();
        let pos = match pick {
            Pick::Last => self.text.rfind(start),
            Pick::Only => self.text.find(start),
        }
        .ok_or_else(|| format!("Quest moved {start:?} in {at}"))?;
        if pick == Pick::Only && found > 1 {
            return Err(format!("Quest has {found} matches for {start:?} in {at}"));
        }
        let (text, _) = self.text[pos..]
            .split_once(end)
            .ok_or_else(|| format!("Quest moved {end:?} after {start:?} in {at}"))?;
        let nested = if at.contains(" .. ") { " >" } else { "" };
        let pick = match pick {
            Pick::Only => "",
            Pick::Last => "last ",
        };
        Ok(Self {
            at: format!("{at}{nested} {pick}{start:?} .. {end:?}"),
            text: text.trim().into(),
            user: self.user.clone(),
        })
    }

    pub fn entry(&self, kind: &str) -> String {
        format!("{kind} {} {} => {}", hash(&self.text), self.at, self.user)
    }
}

impl Deref for Source {
    type Target = str;
    fn deref(&self) -> &str {
        &self.text
    }
}

impl fmt::Display for Source {
    fn fmt(&self, f: &mut fmt::Formatter) -> fmt::Result {
        f.write_str(&self.text)
    }
}

/// FNV-1a over the words alone. Reindenting a block is not a change to it.
fn hash(text: &str) -> String {
    let mut hash = 0xcbf2_9ce4_8422_2325_u64;
    for word in text.split_whitespace() {
        for byte in word.bytes().chain(*b" ") {
            hash = (hash ^ u64::from(byte)).wrapping_mul(0x0100_0000_01b3);
        }
    }
    format!("{hash:016x}")
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::{
        collections::{BTreeMap, BTreeSet},
        path::Path,
        process::Command,
    };

    const LOCK: &str = "upstream.lock";
    const ACCEPT: &str =
        "QUEST_BLESS=1 cargo test --locked --manifest-path Unreal/Bridge/Cargo.toml upstream";

    /// Rules, orders, numbers and file lists that the bridge repeats because
    /// the terminal keeps them inside its own loop, screens or private
    /// functions. The compiler cannot see these going stale. Wording and
    /// layout that Unreal presents in its own way are not mirrors.
    #[rustfmt::skip]
    const MIRRORS: &[(&str, &str, &str, &str)] = &[
        // Startup and selection between screens, including an empty roster.
        ("src/main.rs", "// Load account-level Haven state", "// Screen state variables",
            "src/profiles.rs Session::load_account"),
        ("src/main.rs", "StartupSplashResult::GoToCreation => {", "StartupSplashResult::LoadCharacter {",
            "src/profiles.rs Session::edit_name"),
        // The game loop. Each block ends where the next one starts, so moving
        // a stage ahead of another changes a hash as well.
        ("src/main.rs", "let mut game_ctx = main_helpers::game_context::GameContext {", "draw_game_overlays(",
            "src/controls.rs Session::context, src/controls.rs Session::panel"),
        ("src/main.rs", "// Drain available events.", "// Chrono Surge summary: any key dismisses",
            "src/lib.rs Session::process_input"),
        ("src/main.rs", "// Chrono Surge summary: any key dismisses", "// Track prestige/fishing rank before input to detect changes",
            "src/controls.rs Session::input"),
        ("src/main.rs", "// Track prestige/fishing rank before input to detect changes", "let route_action = {",
            "src/controls.rs Session::input"),
        ("src/main_helpers/input_routing.rs", "pub fn route_game_input(", "\n}",
            "src/controls.rs Session::input"),
        ("src/input/mod.rs", "// 2. Haven screen (blocks other input when open)", "handle_base_game(",
            "src/pointer.rs Session::cursors"),
        ("src/main.rs", "// Real-time minigame tick", "// The computer slept, or the program was suspended.",
            "src/controls.rs Session::realtime, src/lib.rs Session::process_input"),
        ("src/main.rs", "// The computer slept, or the program was suspended.", "// ── Chrono Surge: batched tick execution",
            "src/controls.rs Session::resume_from_sleep"),
        ("src/main.rs", "// ── Chrono Surge: batched tick execution", "// Game tick every 100ms",
            "src/controls.rs Session::advance_surge, src/lib.rs Session::step"),
        ("src/main.rs", "// Game tick every 100ms", "// Queue discovery/encounter overlays",
            "src/lib.rs Session::step, src/lib.rs Session::tick_game, src/controls.rs Session::finish_tick, src/controls.rs Screens::blocking"),
        ("src/main.rs", "let settled = main_helpers::soulforge::advance(", "// Auto-save every 30 seconds",
            "src/controls.rs Session::forge_tick"),
        ("src/main.rs", "// Auto-save every 30 seconds", "// Periodic update check",
            "src/controls.rs Session::autosave_if_due"),
        // Character select and the screens it opens.
        ("src/main_helpers/update.rs", "fn startup_key_action(", "\n}",
            "src/profiles.rs Session::profile_input, src/profiles.rs Session::select_input"),
        ("src/main_helpers/update.rs", "// Achievement browser blocks other input", "// Normal key dispatch",
            "src/profiles.rs Session::profile_input"),
        ("src/main_helpers/update.rs", "// Normal key dispatch", "StartupKeyAction::Ignore => {}",
            "src/profiles.rs Session::select_input, src/profiles.rs Session::profile_input"),
        ("src/main_helpers/character_screens.rs", "pub fn handle_creation_frame(", "\n}",
            "src/profiles.rs editing, src/profiles.rs Lobby::edit"),
        ("src/main_helpers/character_screens.rs", "pub fn handle_delete_frame(", "\n}",
            "src/profiles.rs editing, src/profiles.rs Lobby::edit"),
        ("src/main_helpers/character_screens.rs", "pub fn handle_rename_frame(", "\n}",
            "src/profiles.rs editing, src/profiles.rs Lobby::edit"),
        ("src/input/mod.rs", "fn handle_bug_report_overlay(", "\n}",
            "src/profiles.rs Session::profile_input"),
        ("src/input/mod.rs", "KeyCode::Char('w') | KeyCode::Char('W') => {", "_ => InputResult::Continue,",
            "src/profiles.rs Session::profile_input, src/profiles.rs Session::show_report"),
        // Which files make up an account, where they live and how they load.
        ("src/core/save_file/recovery.rs", "const JOURNAL:", ";", "Presentation/save_file.rs JOURNAL"),
        ("src/core/save_file/recovery.rs", "pub fn complete_save(", "\n}", "Presentation/save_file.rs complete_save"),
        ("src/core/save_file/recovery.rs", "pub fn recover(", "\n}", "Presentation/save_file.rs recover"),
        ("src/core/save_file/recovery.rs", "pub fn save_group(", "\n}", "Presentation/save_file.rs save_group"),
        ("src/main_helpers/persistence.rs", "pub fn save_files(", "\n}",
            "src/controls.rs Session::save, src/cli_save.rs SHARED"),
        ("src/achievements/persistence.rs", "pub fn achievements_save_path(", "\n}",
            "src/controls.rs Session::save, src/cli_save.rs SHARED"),
        ("src/haven/logic.rs", "pub fn haven_save_path(", "\n}",
            "src/controls.rs Session::save, src/cli_save.rs SHARED"),
        ("src/enhancement/persistence.rs", "pub fn enhancement_save_path(", "\n}",
            "src/controls.rs Session::save, src/cli_save.rs SHARED"),
        ("src/deep/persistence.rs", "pub fn deep_save_path(", "\n}",
            "src/controls.rs Session::save, src/cli_save.rs SHARED"),
        ("src/loom/persistence.rs", "pub fn loom_save_path(", "\n}",
            "src/controls.rs Session::save, src/cli_save.rs SHARED"),
        ("src/loom/persistence.rs", "pub fn load_loom_from_path(", "\n}",
            "src/cli_save/validation.rs loom"),
        ("src/character/manager.rs", "pub(super) struct CharacterSaveData {", "\n}",
            "src/cli_save/validation.rs hero"),
        ("src/character/persistence.rs", "pub(super) fn load_character_header(", "\n    }",
            "src/cli_save/validation.rs hero"),
        ("src/core/paths.rs", "pub fn get_quest_dir(", "\n}",
            "Presentation/lib.rs get_quest_dir, src/cli_save/writable.rs default_cli"),
        ("build.rs", "fn main() {", "\n}", "Presentation/build.rs main"),
        // Figures and gates that the native panels work out for themselves.
        ("src/ui/mod.rs", "fn draw_status_strip_combat(", "\n}", "src/combat_view.rs strip"),
        ("src/ui/mod.rs", "fn draw_status_strip_table(", "\n}", "src/combat_view.rs strip"),
        ("src/zones/boss_defeat.rs", "pub fn on_boss_defeated_with_cap(", "\n    }", "src/journal.rs Session::frontier"),
        ("src/zones/access.rs", "pub fn sync_account_zone_unlocks(", "\n}", "src/journal.rs Session::frontier"),
        ("src/ui/stats_panel.rs", "fn prestige_unlock_names(", "\n}", "src/journal.rs prestige_unlocks"),
        ("src/ui/stats_prestige.rs", "fn build_leviathan_tracker_line(", "\n}", "src/journal.rs Session::fishing_view"),
        ("src/fishing/logic.rs", "// Special message for Storm Leviathan", "// Start casting again for next fish",
            "src/lib.rs Session::render"),
        ("src/ui/stats_equipment.rs", "let slot_order = [", "];", "src/lib.rs GEAR_SLOTS"),
        ("src/ui/achievement_details.rs", "fn build_stats_left_lines(", "\n}", "src/achievements_view.rs statistics"),
        ("src/ui/achievement_details.rs", "fn build_stats_right_lines(", "\n}",
            "src/achievements_view.rs ZONES, src/achievements_view.rs GAMES, src/achievements_view.rs stats_max_scroll"),
        ("src/challenges/mod.rs", "pub fn apply_challenge_rewards(", "\n}",
            "src/boards.rs prize, src/receipt.rs Pending::settled"),
        ("src/input/minigame_input.rs", "match state.game_over_shown_at {", "if let Some(ref mut minigame)",
            "src/receipt.rs Pending::before"),
        ("src/challenges/flappy/logic.rs", "let half_gap = game.pipe_gap", "handle_collision(game);", "src/boards.rs view"),
        ("src/input/stormglass_input.rs", "fn handle_invoke_trial_confirm(", "\n}", "src/exchange_view.rs trial_offer"),
        ("src/input/stormglass_input.rs", "fn handle_storm_lure_confirm(", "\n}", "src/exchange_view.rs exchange_page"),
        ("src/input/deep_input.rs", "// ── Promotion confirmation mode ──", "deep_ui.promotion_pending = false;",
            "src/deep_view.rs roster, src/deep_view.rs promotion_panel"),
        ("src/input/deep_input.rs", "fn map_hub_selection(", "\n}",
            "src/deep_view.rs active, src/deep_view/world.rs world"),
        ("src/input/deep_input.rs", "// Cap squad size at 5.", "}", "src/deep_view/world.rs SQUAD"),
        ("src/deep/missions.rs", "fn progression_candidate(", "\n}", "src/deep_view/world.rs aim"),
        ("src/deep/mercenaries.rs", "const MERC_FIRST_NAMES", "];", "../Source/Quest/Descent.h Women"),
        ("src/ui/deep_scene.rs", "// Help panel overlay ([?] toggle)", "\n}", "src/deep_view.rs view"),
        ("src/ui/deep_results.rs", "// Progress bar toward next level", "let bar_width", "src/deep_view.rs report"),
        ("src/ui/loom_scene.rs", "let build_active = ui.build.is_some();", "// Refresh graph data before rendering.",
            "src/loom_view.rs recipe_bounds"),
        ("src/loom/logic.rs", "fn deduct_from_resource_buffer(", "\n}", "src/loom_view.rs largest_buffer"),
        ("src/loom/logic.rs", "pub fn try_upgrade_node(", "\n}", "src/loom_view.rs extractor"),
        ("src/input/loom_input.rs", "fn handle_build_input(", "\n}", "src/loom_view.rs can_advance"),
        ("src/challenges/minesweeper/logic.rs", "pub fn handle_first_click<", "\n}",
            "../Source/Quest/Carvings.cpp Traps"),
    ];

    fn revision() -> String {
        let out = Command::new("git")
            .args(["-C", QUEST, "rev-parse", "--show-prefix", "HEAD"])
            .output()
            .expect("Git is needed to read the QuestCore revision");
        let text = String::from_utf8_lossy(&out.stdout);
        // An empty prefix means that QuestCore is a checkout of its own. In a
        // plain folder Git would report the revision of this repository.
        text.strip_prefix('\n')
            .filter(|_| out.status.success())
            .expect("Run git submodule update --init QuestCore")
            .trim()
            .into()
    }

    fn mirror(&(file, start, end, users): &(&str, &str, &str, &str)) -> Result<String, String> {
        for user in users.split(", ") {
            let (path, name) = user.split_once(' ').unwrap();
            let name = name.rsplit("::").next().unwrap();
            let code = fs::read_to_string(path).unwrap_or_default();
            if ![
                "fn {}(",
                "fn {}<",
                "const {}:",
                "macro_rules! {} ",
                " *{}[] = {",
                "void Board::{}(",
            ]
            .iter()
            .any(|form| code.contains(&form.replace("{}", name)))
            {
                return Err(format!(
                    "The bridge no longer has {user}. Correct its MIRRORS entry"
                ));
            }
        }
        let source = Source::read(file, users)?;
        Ok(source.cut(Pick::Only, start, end)?.entry("mirror"))
    }

    /// The hash is the only part of an entry that can change on its own.
    fn entries(lock: &str) -> BTreeMap<String, &str> {
        lock.lines()
            .filter(|l| l.starts_with("compile ") || l.starts_with("mirror "))
            .map(|l| {
                let mut parts = l.splitn(3, ' ');
                let (kind, hash) = (parts.next().unwrap(), parts.next().unwrap());
                (format!("{kind} {}", parts.next().unwrap_or_default()), hash)
            })
            .collect()
    }

    fn differences(old: &str, new: &str) -> Vec<String> {
        let rev = |lock: &str| {
            lock.lines()
                .find_map(|l| l.strip_prefix("revision "))
                .unwrap_or("none")
                .to_owned()
        };
        let (was, now) = (rev(old), rev(new));
        let mut found = Vec::new();
        if was != now {
            found.push(format!(
                "The lock was reviewed at {was}. QuestCore is at {now}"
            ));
        }
        let range = if was == now {
            String::new()
        } else {
            format!("{was} {now} ")
        };
        let (old, new) = (entries(old), entries(new));
        for (key, hash) in &new {
            let (block, user) = key.rsplit_once(" => ").unwrap();
            let file = block.split(' ').nth(1).unwrap();
            match old.get(key) {
                Some(before) if before == hash => {}
                Some(_) => found.push(format!(
                    "Changed: {block}\n  Review {user}\n  See git -C QuestCore diff {range}-- {file}"
                )),
                None => found.push(format!("Not in the lock: {block}\n  Review {user}")),
            }
        }
        for key in old.keys().filter(|key| !new.contains_key(*key)) {
            found.push(format!("No longer used: {key}"));
        }
        found
    }

    #[test]
    fn lock_matches_the_sources() {
        let mut lines = BTreeSet::new();
        let mut broken = Vec::new();
        for entry in MIRRORS {
            match mirror(entry) {
                Ok(line) => _ = lines.insert(line),
                Err(why) => broken.push(why),
            }
        }
        assert!(
            broken.is_empty(),
            "\n{}\nCorrect the anchors in MIRRORS (Unreal/Bridge/src/upstream.rs) and review the mirrored code.\n",
            broken.join("\n")
        );
        let compiled = include_str!(concat!(env!("OUT_DIR"), "/upstream.txt"));
        lines.extend(compiled.lines().map(str::to_owned));
        let mut lines: Vec<_> = lines.into_iter().collect();
        // Sort on the source file and anchor so that a new hash stays in place.
        lines.sort_by_key(|l| {
            let mut parts = l.splitn(3, ' ');
            (
                parts.next().map(str::to_owned),
                parts.nth(1).map(str::to_owned),
            )
        });
        let actual = format!(
            "# Upstream Quest source that the bridge compiles or mirrors by hand, as last reviewed.\n\
             # Do not edit. Review what changed, then accept it with\n\
             # {ACCEPT}\n\
             revision {}\n{}\n",
            revision(),
            lines.join("\n")
        );
        let saved = fs::read_to_string(LOCK).unwrap_or_default();
        if saved == actual {
            return;
        }
        if std::env::var("QUEST_BLESS").as_deref() == Ok("1") {
            fs::write(Path::new(LOCK), actual).unwrap();
            return;
        }
        let mut found = differences(&saved, &actual);
        if found.is_empty() {
            found.push("The layout of the lock changed".into());
        }
        panic!(
            "\nUnreal/Bridge/upstream.lock does not match the sources.\n\n{}\n\nAfter the review, accept with\n  {ACCEPT}\n",
            found.join("\n")
        );
    }

    /// Unreal sends key names. Session::input has to know every key that a
    /// Quest screen waits for, otherwise that action is out of reach.
    #[test]
    fn every_terminal_key_reaches_quest() {
        fn keys(code: &str) -> BTreeSet<&str> {
            code.split("KeyCode::")
                .skip(1)
                .filter_map(|s| s.split(|c: char| !c.is_alphanumeric()).next())
                .filter(|s| !s.is_empty())
                .collect()
        }
        let sent = fs::read_to_string("src/controls.rs").unwrap();
        let sent = keys(&sent);
        let mut files = vec![format!("{QUEST}src/main_helpers/update.rs")];
        for entry in fs::read_dir(format!("{QUEST}src/input")).unwrap() {
            files.push(entry.unwrap().path().to_string_lossy().into_owned());
        }
        for file in files.iter().filter(|f| f.ends_with(".rs")) {
            let code = fs::read_to_string(file).unwrap();
            let missing: Vec<_> = keys(&code).difference(&sent).copied().collect();
            assert!(
                missing.is_empty(),
                "{file} reads KeyCode {missing:?}. Map it in Session::input (Unreal/Bridge/src/controls.rs) and send it from Unreal."
            );
        }
    }

    /// Quest keeps a save of every format it ever wrote. Those are what players
    /// have on disk, so the bridge's own validation must open each of them too.
    #[test]
    fn every_save_in_quests_corpus_opens() {
        let mut opened = 0;
        let corpus = format!("{QUEST}tests/fixtures/saves");
        for generation in fs::read_dir(&corpus).expect("Quest moved its save corpus") {
            let generation = generation.unwrap().path();
            if !generation.is_dir() {
                continue;
            }
            let (mut heroes, mut account, mut variants) = (vec![], BTreeMap::new(), vec![]);
            for file in fs::read_dir(&generation).unwrap() {
                let file = file.unwrap().path();
                let name = file.file_name().unwrap().to_str().unwrap().to_owned();
                let bytes = fs::read(&file).unwrap();
                let save: serde_json::Value = serde_json::from_slice(&bytes).unwrap();
                if save.get("character_name").is_some() {
                    heroes.push((name, bytes));
                } else if let Some((shared, _)) = name.split_once('_') {
                    // An older format of a shared file, such as loom_legacy_v1.json.
                    variants.push((format!("{shared}.json"), bytes));
                } else {
                    account.insert(name, bytes);
                }
            }
            let mut accounts = vec![account.clone()];
            accounts.extend(variants.into_iter().map(|(name, bytes)| {
                let mut older = account.clone();
                older.insert(name, bytes);
                older
            }));
            for (name, hero) in &heroes {
                for account in &accounts {
                    let id = rand::random::<u128>();
                    let dir = std::env::temp_dir().join(format!("quest-corpus-{id:032x}"));
                    fs::create_dir(&dir).unwrap();
                    for (file, bytes) in account.iter().chain([(name, hero)]) {
                        fs::write(dir.join(file), bytes).unwrap();
                    }
                    let result = crate::cli_save::inspect(&dir.join(name));
                    fs::remove_dir_all(&dir).unwrap();
                    match result {
                        Ok(_) => opened += 1,
                        // Not compatible yet by design, and players are told so.
                        Err(why) if why.contains("Act II") => {}
                        Err(why) => panic!(
                            "\nNEEDS A PERSON. An existing save no longer opens in Unreal.\n\n{}/{name}\n  {why}\n\n\
                             Compare Unreal/Bridge/src/cli_save/validation.rs with Quest's own loading code.\n",
                            generation.display()
                        ),
                    }
                }
            }
        }
        assert!(
            opened > 0,
            "Quest's save corpus has no hero that opens here"
        );
    }

    #[test]
    fn anchors_must_be_unique_unless_a_repeat_is_chosen() {
        let source = Source {
            at: "a.rs".into(),
            text: "fn a( 1 } fn b( 2 } fn b( 3 }".into(),
            user: "b.rs".into(),
        };
        let cut = |pick, start| source.cut(pick, start, "}");
        assert!(cut(Pick::Only, "fn c(").is_err_and(|e| e.contains("moved")));
        assert!(cut(Pick::Only, "fn b(").is_err_and(|e| e.contains("2 matches")));
        let last = cut(Pick::Last, "fn b(").unwrap();
        assert_eq!(
            last.cut(Pick::Only, "3", "").unwrap().entry("compile"),
            format!(
                "compile {} a.rs last \"fn b(\" .. \"}}\" > \"3\" .. \"\" => b.rs",
                hash("")
            )
        );
        assert_eq!(hash("a  b\n"), hash("a b"));
        // test_upstream.py expects the same value from its copy of the hash.
        assert_eq!(hash("fn a() {\n    \"é\"\n}"), "77b7c9a21016a891");
        assert_ne!(hash("ab"), hash("a b"));
    }
}

//! Which of the two figures each hero wears. Quest has no such idea, so this
//! is a cosmetic choice of the Unreal game. It lives beside the saves of an
//! account and never touches a hero's own file, stats or random draws.
use super::cli_save;
use std::{collections::HashSet, path::Path};

pub(crate) const FILE: &str = ".hero-figures";
// Roughly ninety heroes. The oldest choices make room for new ones.
pub(crate) const LIMIT: u64 = 4096;

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub(crate) enum Figure {
    // Every hero made before the choice existed, and every import.
    #[default]
    Male,
    Female,
}

impl Figure {
    pub(crate) fn name(self) -> &'static str {
        match self {
            Self::Male => "male",
            Self::Female => "female",
        }
    }

    pub(crate) fn other(self) -> Self {
        match self {
            Self::Male => Self::Female,
            Self::Female => Self::Male,
        }
    }
}

/// One line for each hero, with the private ID that survives a new name and a
/// prestige. A word from a later version is kept, and drawn as the default.
#[derive(Default)]
pub(crate) struct Figures(Vec<(String, String)>);

impl Figures {
    // A missing or damaged file only loses the look. It never blocks a hero.
    pub(crate) fn load(dir: &Path) -> Self {
        let text = Self::whole(dir).unwrap_or_default();
        Self(
            text.lines()
                .filter_map(|line| line.split_once(' '))
                .map(|(id, figure)| (id.to_owned(), figure.trim().to_owned()))
                .collect(),
        )
    }

    /// The whole file, for a computer that keeps the same heroes.
    pub(crate) fn whole(dir: &Path) -> Option<String> {
        cli_save::read_note(dir, FILE, LIMIT).ok()
    }

    /// The part that belongs in a copy of these heroes. None if they all wear
    /// the default, as in every folder of the terminal game.
    pub(crate) fn copy_for(dir: &Path, heroes: &HashSet<String>) -> Option<String> {
        let mut known = Self::load(dir);
        known.0.retain(|(id, _)| heroes.contains(id));
        (!known.0.is_empty()).then(|| known.text())
    }

    pub(crate) fn of(&self, id: &str) -> Figure {
        let female =
            |(hero, figure): &(String, String)| hero == id && figure == Figure::Female.name();
        if self.0.iter().any(female) {
            Figure::Female
        } else {
            Figure::Male
        }
    }

    /// Set the look for this session even if the disk refuses it.
    pub(crate) fn choose(&mut self, dir: &Path, id: &str, figure: Figure) -> Result<(), String> {
        // Another window may have added a hero since this account was opened.
        // Keep what this one knows too, in case the file cannot be read now.
        let mut latest = Self::load(dir);
        for known in &self.0 {
            if !latest.0.iter().any(|(hero, _)| *hero == known.0) {
                latest.0.push(known.clone());
            }
        }
        if latest.of(id) == figure && self.of(id) == figure {
            return Ok(());
        }
        latest.0.retain(|(hero, _)| hero != id);
        if figure != Figure::default() {
            latest.0.push((id.to_owned(), figure.name().to_owned()));
        }
        while latest.text().len() as u64 > LIMIT {
            latest.0.remove(0);
        }
        *self = latest;
        cli_save::write_note(dir, FILE, &self.text(), LIMIT)
    }

    fn text(&self) -> String {
        self.0
            .iter()
            .map(|(id, figure)| format!("{id} {figure}\n"))
            .collect()
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::Session;
    use quest::character::manager::CharacterManager;
    use serde_json::Value;
    use std::{collections::BTreeMap, fs, path::PathBuf};

    struct Home(PathBuf);
    impl Home {
        fn new() -> Self {
            let root =
                std::env::temp_dir().join(format!("quest-figure-{:032x}", rand::random::<u128>()));
            fs::create_dir_all(root.join("QuestProfiles")).unwrap();
            Self(root)
        }
        fn saves(&self) -> PathBuf {
            self.0.join("QuestProfiles")
        }
        fn open(&self) -> Session {
            let mut game = Session::new();
            game.start_roster_from(&self.saves(), self.0.join("terminal"), false)
                .unwrap();
            game
        }
        fn files(&self) -> BTreeMap<String, Vec<u8>> {
            fs::read_dir(self.saves())
                .unwrap()
                .map(|entry| entry.unwrap())
                .map(|entry| {
                    let name = entry.file_name().into_string().unwrap();
                    (name, fs::read(entry.path()).unwrap())
                })
                .collect()
        }
    }
    impl Drop for Home {
        fn drop(&mut self) {
            let _ = fs::remove_dir_all(&self.0);
        }
    }

    fn press(game: &mut Session, keys: &[&str]) -> Value {
        for key in keys {
            game.process_input(Some(key), 0, true);
        }
        game.process_input(None, 0, true);
        serde_json::from_slice(game.frame.as_bytes()).unwrap()
    }

    fn enter(game: &mut Session, name: &str) -> Value {
        let keys: Vec<_> = name.chars().map(|c| format!("Text:{c}")).collect();
        press(game, &keys.iter().map(String::as_str).collect::<Vec<_>>())
    }

    fn figures(frame: &Value) -> BTreeMap<String, String> {
        frame["panel"]["lobby"]["heroes"]
            .as_array()
            .unwrap()
            .iter()
            .map(|hero| {
                let text = |key: &str| hero[key].as_str().unwrap().to_owned();
                (text("name"), text("figure"))
            })
            .collect()
    }

    fn pairs(list: &[(&str, &str)]) -> BTreeMap<String, String> {
        list.iter()
            .map(|(name, figure)| (name.to_string(), figure.to_string()))
            .collect()
    }

    #[test]
    fn a_choice_follows_each_hero_through_rename_play_and_restart() {
        let home = Home::new();
        let mut game = home.open();
        let page = enter(&mut game, "Rowan");
        assert_eq!(page["panel"]["lobby"]["figure"], "male");
        assert_eq!(
            figures(&press(&mut game, &["Enter"])),
            pairs(&[("Rowan", "male")])
        );
        // The default needs no file at all, like every hero made before this.
        assert_eq!(home.files().len(), 1);

        press(&mut game, &["N", "Right"]);
        let page = enter(&mut game, "Iris");
        assert_eq!(page["panel"]["lobby"]["figure"], "female");
        // Browse back and forth. Letters and a refused name keep the choice.
        let page = press(&mut game, &["Left", "Right", "Text:!", "Enter"]);
        assert_eq!(page["panel"]["lobby"]["page"], "create");
        assert_eq!(page["panel"]["lobby"]["figure"], "female");
        let both = pairs(&[("Iris", "female"), ("Rowan", "male")]);
        assert_eq!(figures(&press(&mut game, &["BackSpace", "Enter"])), both);

        press(&mut game, &["R"]);
        enter(&mut game, "x");
        let renamed = figures(&press(&mut game, &["Enter"]));
        assert_eq!(renamed.len(), 2);
        assert_eq!(renamed.values().filter(|f| *f == "female").count(), 1);

        let mut game = home.open();
        assert_eq!(figures(&press(&mut game, &[])), renamed);
        for _ in 0..2 {
            let roster = press(&mut game, &[]);
            let cursor = roster["panel"]["lobby"]["cursor"].as_u64().unwrap() as usize;
            let chosen = roster["panel"]["lobby"]["heroes"][cursor]["figure"].clone();
            assert_eq!(press(&mut game, &["Enter"])["figure"], chosen);
            game.with_files(Session::to_select);
            press(&mut game, &["Down"]);
        }
    }

    #[test]
    fn cancelling_writes_nothing_and_the_next_page_starts_over() {
        let home = Home::new();
        let mut game = home.open();
        enter(&mut game, "Rowan");
        press(&mut game, &["Enter"]);
        let before = home.files();
        press(&mut game, &["N", "Right"]);
        enter(&mut game, "Iris");
        assert_eq!(
            figures(&press(&mut game, &["Escape"])),
            pairs(&[("Rowan", "male")])
        );
        assert_eq!(home.files(), before);
        assert_eq!(press(&mut game, &["N"])["panel"]["lobby"]["figure"], "male");
    }

    /// The look is never part of the hero that Quest loads, trains and saves.
    #[test]
    fn both_figures_start_from_the_same_hero() {
        let hero = |keys: &[&str]| {
            let home = Home::new();
            let mut game = home.open();
            press(&mut game, keys);
            enter(&mut game, "Twin");
            press(&mut game, &["Enter"]);
            let mut save: Value = serde_json::from_slice(&home.files()["twin.json"]).unwrap();
            for own in ["character_id", "last_save_time"] {
                assert!(save.as_object_mut().unwrap().remove(own).is_some(), "{own}");
            }
            save
        };
        assert_eq!(hero(&[]), hero(&["Right"]));
    }

    #[test]
    fn a_damaged_or_newer_file_never_blocks_a_hero() {
        let home = Home::new();
        let mut game = home.open();
        press(&mut game, &["Right"]);
        enter(&mut game, "Iris");
        press(&mut game, &["Enter"]);
        let note = home.saves().join(FILE);
        let id = CharacterManager::with_dir(home.saves())
            .unwrap()
            .list_characters()
            .unwrap()[0]
            .character_id
            .clone();
        assert_eq!(fs::read_to_string(&note).unwrap(), format!("{id} female\n"));
        for (text, figure) in [
            (format!("another giant\n{id} female\n"), "female"),
            (format!("{id} giant\n"), "male"),
            ("\u{1}".into(), "male"),
            ("x".repeat(LIMIT as usize + 1), "male"),
        ] {
            fs::write(&note, text).unwrap();
            let mut game = home.open();
            assert_eq!(figures(&press(&mut game, &[])), pairs(&[("Iris", figure)]));
            assert_eq!(press(&mut game, &["Enter"])["figure"], figure);
        }
        // A word this version does not know survives a new choice.
        fs::write(&note, "another giant\n").unwrap();
        let mut known = Figures::load(&home.saves());
        known.choose(&home.saves(), &id, Figure::Female).unwrap();
        assert_eq!(
            fs::read_to_string(&note).unwrap(),
            format!("another giant\n{id} female\n")
        );
        known.choose(&home.saves(), &id, Figure::Male).unwrap();
        assert_eq!(fs::read_to_string(&note).unwrap(), "another giant\n");
    }

    #[test]
    fn a_hero_from_before_the_choice_changes_look_and_nothing_else() {
        let home = Home::new();
        let mut game = home.open();
        enter(&mut game, "Rowan");
        press(&mut game, &["Enter", "N"]);
        enter(&mut game, "Oak");
        press(&mut game, &["Enter"]);
        let before = home.files();
        assert!(!before.contains_key(FILE));

        // The first arrow only touches the hero under the cursor.
        let roster = press(&mut game, &["Right"]);
        let cursor = roster["panel"]["lobby"]["cursor"].as_u64().unwrap() as usize;
        let chosen = roster["panel"]["lobby"]["heroes"][cursor]["name"].clone();
        let looks = figures(&roster);
        assert_eq!(looks[chosen.as_str().unwrap()], "female");
        assert_eq!(looks.values().filter(|look| *look == "male").count(), 1);
        let mut after = home.files();
        assert!(after.remove(FILE).is_some());
        assert_eq!(after, before, "every save keeps its bytes");
        assert_eq!(figures(&press(&mut home.open(), &[])), looks);
        assert_eq!(press(&mut game, &["Enter"])["figure"], "female");
        game.with_files(Session::to_select);

        // Back again, and nothing at all on the row for a new hero.
        let back = press(&mut game, &["Left"]);
        assert!(figures(&back).values().all(|look| look == "male"));
        let note = home.files()[FILE].clone();
        press(&mut game, &["Down", "Down", "Right"]);
        assert_eq!(home.files()[FILE], note);
        assert_eq!(note, b"");
    }

    /// A backup of this game is a folder like the terminal's, and keeps the look.
    #[test]
    fn an_import_brings_the_look_of_the_heroes_that_it_copies() {
        let (old, new) = (Home::new(), Home::new());
        let mut game = old.open();
        press(&mut game, &["Right"]);
        enter(&mut game, "Iris");
        press(&mut game, &["Enter", "N"]);
        enter(&mut game, "Rowan");
        press(&mut game, &["Enter"]);
        let note = old.saves().join(FILE);
        let own = fs::read_to_string(&note).unwrap();
        fs::write(&note, format!("stranger female\n{own}")).unwrap();
        let before = old.files();

        let mut game = Session::new();
        game.start_roster_from(&new.saves(), old.saves(), false)
            .unwrap();
        let roster = press(&mut game, &["Tab", "Enter", "Enter", "Enter"]);
        assert_eq!(
            figures(&roster),
            pairs(&[("Iris", "female"), ("Rowan", "male")])
        );
        assert_eq!(old.files(), before);
        let copy = fs::read_dir(new.saves())
            .unwrap()
            .map(|entry| entry.unwrap().path())
            .find(|path| path.is_dir())
            .unwrap();
        assert_eq!(fs::read_to_string(copy.join(FILE)).unwrap(), own);
    }

    #[test]
    fn the_file_stays_small_and_a_refused_write_keeps_the_hero_and_look() {
        let home = Home::new();
        let mut known = Figures::default();
        for hero in 0..200 {
            let id = format!("{hero:036}");
            known.choose(&home.saves(), &id, Figure::Female).unwrap();
        }
        assert!(fs::metadata(home.saves().join(FILE)).unwrap().len() <= LIMIT);
        assert_eq!(known.of(&format!("{:036}", 199)), Figure::Female);
        assert_eq!(known.of(&format!("{:036}", 0)), Figure::Male);

        let home = Home::new();
        // A folder in its place cannot be read or replaced.
        fs::create_dir(home.saves().join(FILE)).unwrap();
        let mut game = Session::new();
        game.start_roster_from(&home.saves(), home.0.join("terminal"), false)
            .unwrap();
        press(&mut game, &["Right"]);
        enter(&mut game, "Iris");
        let roster = press(&mut game, &["Enter"]);
        assert_eq!(figures(&roster), pairs(&[("Iris", "female")]));
        let warning = roster["panel"]["lobby"]["warning"].as_str().unwrap();
        assert!(warning.starts_with("Hero created."), "{warning}");
        assert_eq!(press(&mut game, &["Enter"])["figure"], "female");
    }
}

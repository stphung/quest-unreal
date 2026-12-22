//! Import only from the roster. Each CLI snapshot becomes a separate playable
//! account. Neither merging characters nor recalculating timers on import is
//! safe: Quest awards offline credit when a character is first opened.
use super::{cli_save, Session};
use quest::{
    character::manager::{CharacterInfo, CharacterManager},
    core::paths::with_save_dir,
};
use serde_json::{json, Value};
use std::{
    fs,
    io::{Read, Write},
    path::{Path, PathBuf},
};

const CHOICE: &str = ".active-account";
const LOCAL: &str = "local";

struct Row {
    id: String,
    label: String,
    heroes: Vec<Value>,
}

struct Picker {
    rows: Vec<Row>,
    cursor: usize,
    preview: Option<cli_save::Snapshot>,
    warning: String,
    confirm: bool,
}

pub(crate) struct Library {
    base: PathBuf,
    active: String,
    source: PathBuf,
    picker: Option<Picker>,
}

fn valid_id(id: &str) -> bool {
    id.strip_prefix("import-").is_some_and(|number| {
        !number.is_empty() && number.len() <= 39 && number.bytes().all(|b| b.is_ascii_digit())
    })
}

fn label(id: &str) -> String {
    if id == LOCAL {
        return "Local heroes".into();
    }
    let suffix = id.strip_prefix("import-").unwrap_or(id);
    let time = suffix.parse::<u128>().ok().and_then(|n| {
        let seconds = if suffix.len() >= 18 {
            n / 1_000_000_000
        } else if suffix.len() >= 13 {
            n / 1000
        } else {
            n
        };
        i64::try_from(seconds)
            .ok()
            .and_then(|s| quest::chrono::DateTime::from_timestamp(s, 0))
    });
    match time {
        Some(stamp) => format!(
            "CLI copy  ·  {}",
            stamp
                .with_timezone(&quest::chrono::Local)
                .format("%b %e, %Y   %H:%M:%S")
        ),
        None => format!("CLI copy  ·  {suffix}"),
    }
}

fn hero_row(hero: &CharacterInfo) -> Value {
    json!({"name":hero.character_name,"level":hero.character_level,"rank":hero.prestige_rank,
        "ascension":hero.ascension_level,"time":hero.play_time_seconds,"damaged":hero.is_corrupted})
}

fn directory(base: &Path, id: &str) -> Option<PathBuf> {
    let path = if id == LOCAL {
        base.to_owned()
    } else if valid_id(id) {
        base.join(id)
    } else {
        return None;
    };
    if !path.symlink_metadata().ok()?.is_dir() {
        return None;
    }
    Some(path)
}

// Avoid following a linked copy or reading a marker from an unrelated location.
fn last_account(base: &Path) -> Option<String> {
    let marker = base.join(CHOICE);
    let meta = marker.symlink_metadata().ok()?;
    if !meta.is_file() || meta.len() > 64 {
        return None;
    }
    let mut id = String::new();
    fs::File::open(marker)
        .ok()?
        .take(65)
        .read_to_string(&mut id)
        .ok()?;
    let id = id.trim();
    directory(base, id).map(|_| id.to_owned())
}

fn remember(base: &Path, id: &str) -> std::io::Result<()> {
    let tmp = base.join(format!(".selection-{:016x}", rand::random::<u64>()));
    let mut file = fs::File::create_new(&tmp)?;
    let result = (|| {
        file.write_all(id.as_bytes())?;
        file.sync_all()?;
        fs::rename(&tmp, base.join(CHOICE))
    })();
    if result.is_err() {
        let _ = fs::remove_file(tmp);
    }
    result
}

impl Library {
    pub(crate) fn current(&self) -> String {
        label(&self.active)
    }
    fn dir(&self) -> PathBuf {
        if self.active == LOCAL {
            self.base.clone()
        } else {
            self.base.join(&self.active)
        }
    }

    fn browse(&mut self) {
        let mut ids = vec![];
        if let Ok(entries) = fs::read_dir(&self.base) {
            for entry in entries.flatten() {
                let id = entry.file_name().to_string_lossy().to_string();
                if valid_id(&id) && entry.file_type().is_ok_and(|t| t.is_dir()) {
                    ids.push(id);
                }
            }
        }
        ids.sort_unstable_by(|a, b| b.cmp(a));
        ids.insert(0, LOCAL.into());
        let mut rows = vec![Row {
            id: String::new(),
            label: "Import a CLI save".into(),
            heroes: vec![],
        }];
        for id in ids {
            let Some(path) = directory(&self.base, &id) else {
                continue;
            };
            let Ok(heroes) =
                CharacterManager::with_dir(path).and_then(|manager| manager.list_characters())
            else {
                continue;
            };
            rows.push(Row {
                label: label(&id),
                id,
                heroes: heroes.iter().map(hero_row).collect(),
            });
        }
        let mut picker = Picker {
            rows,
            cursor: 0,
            preview: None,
            warning: String::new(),
            confirm: false,
        };
        picker.inspect(&self.source);
        self.picker = Some(picker);
    }

    fn view(&self) -> Option<Value> {
        let picker = self.picker.as_ref()?;
        let rows:Vec<_>=picker.rows.iter().map(|row|{
            json!({"name":row.label,"current":self.active==row.id,"count":row.heroes.len()})
        }).collect();
        let importing = picker.cursor == 0;
        let details = if importing {
            picker
                .preview
                .as_ref()
                .map(cli_save::Snapshot::preview)
                .unwrap_or_else(|| json!({"heroes":[],"shared":[],"warnings":[]}))
        } else {
            json!({"heroes":picker.rows[picker.cursor].heroes,"shared":[],"warnings":[]})
        };
        Some(
            json!({"cursor":picker.cursor,"rows":rows,"import":importing,
            "source":if importing{self.source.to_string_lossy().into_owned()}else{String::new()},
            "confirm":picker.confirm,"enabled":!importing||picker.preview.is_some(),
            "warning":picker.warning,"details":details}),
        )
    }
}

impl Picker {
    fn inspect(&mut self, source: &Path) {
        self.confirm = false;
        self.warning.clear();
        self.preview = match cli_save::inspect(source) {
            Ok(snapshot) => Some(snapshot),
            Err(message) => {
                self.warning = message;
                None
            }
        };
    }
}
impl Session {
    // Scope every operation, including the terminal's own milestone saves, to
    // the account selected for this particular session. Tests, editor renders
    // and ordinary in-memory games never install an override.
    pub(crate) fn with_files<T>(&mut self, callback: impl FnOnce(&mut Self) -> T) -> T {
        if let Some(library) = self.library.as_ref() {
            with_save_dir(&library.dir(), || callback(self))
        } else {
            callback(self)
        }
    }

    pub(crate) fn start_roster(&mut self, base: &Path) -> Option<()> {
        let source = std::env::var_os("QUEST_CLI_DIR")
            .filter(|x| !x.is_empty())
            .map(PathBuf::from)
            .or_else(|| std::env::home_dir().map(|h| h.join(".quest")))
            .unwrap_or_default();
        self.start_roster_from(
            base,
            source,
            std::env::var("QUEST_IMPORT_REVIEW").as_deref() == Ok("1"),
        )
    }
    pub(crate) fn start_roster_from(
        &mut self,
        base: &Path,
        source: PathBuf,
        preview: bool,
    ) -> Option<()> {
        fs::create_dir_all(base).ok()?;
        directory(base, LOCAL)?;
        let mut library = Library {
            base: base.to_owned(),
            active: last_account(base).unwrap_or_else(|| LOCAL.to_owned()),
            source,
            picker: None,
        };
        if self.open_roster(&library.dir()).is_none() {
            if library.active == LOCAL {
                return None;
            }
            library.active = LOCAL.to_owned();
            self.open_roster(base)?;
            self.ui.profiles.lobby.as_mut()?.warning =
                "Could not open the previous copy. Showing local heroes.".into();
        }
        if preview {
            library.browse();
        }
        self.library = Some(library);
        Some(())
    }

    fn open_roster(&mut self, dir: &Path) -> Option<()> {
        with_save_dir(dir, || {
            self.ui.profiles.manager = Some(CharacterManager::new().ok()?);
            self.load_account();
            self.to_select();
            self.ui.profiles.lobby.as_ref()?;
            Some(())
        })
    }

    pub(crate) fn accounts_view(&self) -> Option<Value> {
        self.library.as_ref()?.view()
    }

    pub(crate) fn accounts_input(&mut self, key: &str) -> bool {
        if self.ui.profiles.lobby.is_none() || self.has_game_panel() {
            return false;
        }
        let Some(library) = self.library.as_mut() else {
            return false;
        };
        let Some(picker) = &mut library.picker else {
            if key == "Tab"
                && self
                    .ui
                    .profiles
                    .lobby
                    .as_ref()
                    .is_some_and(|page| page.can_switch())
            {
                library.browse();
                return true;
            }
            return false;
        };
        if key == "Escape" || key == "Tab" {
            if picker.confirm {
                picker.confirm = false;
            } else {
                library.picker = None;
            }
            return true;
        }
        if !picker.confirm {
            if key == "Up" || key == "Down" {
                let length = picker.rows.len();
                picker.cursor = (picker.cursor + if key == "Up" { length - 1 } else { 1 }) % length;
                picker.warning.clear();
                if picker.cursor == 0 {
                    picker.inspect(&library.source);
                }
                return true;
            }
            if let Some(path) = key.strip_prefix("QuestImport:").filter(|p| !p.is_empty()) {
                library.source = PathBuf::from(path);
                picker.cursor = 0;
                picker.inspect(&library.source);
                return true;
            }
            if matches!(key, "R" | "Text:r" | "Text:R") {
                library.browse();
                return true;
            }
        }
        if key != "Enter" {
            return true;
        }
        let id = if picker.cursor == 0 {
            let Some(snapshot) = picker.preview.as_ref() else {
                return true;
            };
            if !picker.confirm {
                picker.confirm = true;
                return true;
            }
            picker.confirm = false;
            match snapshot.publish(&library.base) {
                Ok(id) => id,
                Err(e) => {
                    picker.warning = e;
                    picker.preview = None;
                    return true;
                }
            }
        } else {
            picker.rows[picker.cursor].id.clone()
        };
        if id == library.active {
            library.picker = None;
            return true;
        }
        let mut next = Session::new();
        if directory(&library.base, &id)
            .and_then(|dir| next.open_roster(&dir))
            .is_none()
        {
            picker.warning =
                "Could not open that account. Your current heroes are unchanged.".into();
            return true;
        }
        let copied = picker.cursor == 0;
        let persisted = remember(&library.base, &id).is_ok();
        if let Some(lobby) = &mut next.ui.profiles.lobby {
            if !persisted {
                lobby.warning = "Account opened. Choose it again next launch with Tab.".into();
            } else if copied {
                lobby.notice = "CLI copy ready. Choose a hero to continue.".into();
            }
        }
        library.picker = None;
        library.active = id;
        next.library = self.library.take();
        *self = next;
        true
    }
}

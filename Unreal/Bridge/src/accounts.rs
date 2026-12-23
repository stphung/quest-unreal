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
    path::{Path, PathBuf},
};

const CHOICE: &str = ".active-account";
const LOCAL: &str = "local";
const UNAVAILABLE: &str =
    "Could not open the previous copy. Showing local heroes. Press Tab for accounts.";
const SESSION_ONLY: &str = "Account opened. Choose it again next launch with Tab.";
const WARNINGS_PER_PAGE: usize = 2;

struct Row {
    id: String,
    label: String,
    heroes: Vec<Value>,
    warning: String,
}

struct Picker {
    rows: Vec<Row>,
    cursor: usize,
    preview: Option<cli_save::Snapshot>,
    warning_page: usize,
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

// No marker is a normal first launch. A marker that cannot safely be read
// or points to a missing account should explain why the roster changed.
fn last_account(base: &Path) -> Option<String> {
    match cli_save::read_marker(base, CHOICE) {
        Ok(id) => directory(base, id.trim()).map(|_| id.trim().to_owned()),
        Err(e) if e.kind() == std::io::ErrorKind::NotFound => Some(LOCAL.to_owned()),
        Err(_) => None,
    }
}

// Enter is an explicit selection even when a missing copy led us to the
// local roster. Browsing or cancelling leaves the original choice intact.
fn remember_selection(base: &Path, id: &str, lobby: &mut crate::profiles::Lobby) -> bool {
    if last_account(base).as_deref() != Some(id) && cli_save::remember(base, CHOICE, id).is_err() {
        lobby.warning = SESSION_ONLY.into();
        return false;
    }
    if matches!(lobby.warning.as_str(), UNAVAILABLE | SESSION_ONLY) {
        lobby.warning.clear();
    }
    true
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
            warning: String::new(),
        }];
        for id in ids {
            let Some(path) = directory(&self.base, &id) else {
                continue;
            };
            let (heroes, warning) =
                match cli_save::Writable::open(&path).and_then(|files| files.heroes()) {
                    Ok(list) => (list.iter().map(hero_row).collect(), String::new()),
                    Err(e) => (vec![], e),
                };
            rows.push(Row {
                label: label(&id),
                id,
                heroes,
                warning,
            });
        }
        let mut picker = Picker {
            rows,
            cursor: 0,
            preview: None,
            warning_page: 0,
            warning: String::new(),
            confirm: false,
        };
        picker.inspect(&self.source, &self.base);
        self.picker = Some(picker);
    }

    fn view(&self) -> Option<Value> {
        let picker = self.picker.as_ref()?;
        let rows:Vec<_>=picker.rows.iter().map(|row|{
            json!({"name":row.label,"current":self.active==row.id,"count":row.heroes.len()})
        }).collect();
        let importing = picker.cursor == 0;
        let row_warning = &picker.rows[picker.cursor].warning;
        let details = if importing {
            picker
                .preview
                .as_ref()
                .map(cli_save::Snapshot::preview)
                .unwrap_or_else(
                    || json!({"heroes":[],"shared":[],"sharedOnly":false,"warnings":[]}),
                )
        } else {
            json!({"heroes":picker.rows[picker.cursor].heroes,"shared":[],"sharedOnly":false,"warnings":[]})
        };
        Some(
            json!({"cursor":picker.cursor,"rows":rows,"import":importing,
            "source":if importing{self.source.to_string_lossy().into_owned()}else{String::new()},
            "firstWarning":picker.warning_page * WARNINGS_PER_PAGE,"warningLimit":WARNINGS_PER_PAGE,
            "confirm":picker.confirm,"enabled":row_warning.is_empty()&&(!importing||picker.preview.is_some()),
            "warning":if picker.warning.is_empty(){row_warning}else{&picker.warning},"details":details}),
        )
    }
}

impl Picker {
    fn inspect(&mut self, source: &Path, root: &Path) {
        self.confirm = false;
        self.warning_page = 0;
        self.warning.clear();
        self.preview = match cli_save::inspect_for(source, root) {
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
        if let Err(reason) = self.start_roster_from(
            base,
            cli_save::configured_source(),
            std::env::var("QUEST_IMPORT_REVIEW").as_deref() == Ok("1"),
        ) {
            // Keep the bridge alive to display the actual boot failure. An
            // untrusted base has no picker, manager or writable game state.
            self.library = None;
            self.protect_roster(reason);
        }
        Some(())
    }
    pub(crate) fn start_roster_from(
        &mut self,
        base: &Path,
        source: PathBuf,
        preview: bool,
    ) -> Result<(), String> {
        cli_save::prepare_root(base, &source)?;
        directory(base, LOCAL).ok_or("Cannot open Unreal profiles. Check folder permissions.")?;
        let previous = last_account(base);
        let mut unavailable = previous.is_none();
        let mut library = Library {
            base: base.to_owned(),
            active: previous.unwrap_or_else(|| LOCAL.to_owned()),
            source,
            picker: None,
        };
        let mut opened = self.open_roster(&library.dir());
        if opened.is_err() && library.active != LOCAL {
            unavailable = true;
            library.active = LOCAL.to_owned();
            opened = self.open_roster(base);
        }
        if let Err(reason) = opened {
            self.protect_roster(reason);
        } else if unavailable {
            // Keep the selection marker intact so a restored copy reopens.
            self.ui
                .profiles
                .lobby
                .as_mut()
                .ok_or("Cannot open local heroes.")?
                .warning = UNAVAILABLE.into();
        }
        if preview {
            library.browse();
        }
        self.library = Some(library);
        Ok(())
    }

    fn open_roster(&mut self, dir: &Path) -> Result<(), String> {
        let files = cli_save::Writable::open(dir)?;
        with_save_dir(dir, || {
            self.ui.profiles.manager =
                Some(CharacterManager::new().map_err(|_| "Cannot open this account.")?);
            self.ui.profiles.files = Some(files);
            self.load_account();
            self.to_select();
            if self.ui.profiles.lobby.is_none() || !self.ui.profiles.save_warning.is_empty() {
                return Err("Could not read the hero roster.".into());
            }
            Ok(())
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
        // Both the preview and confirmation refer to the same inspected
        // bytes. Browsing warnings cannot refresh or publish that copy.
        if picker.cursor == 0 && matches!(key, "Left" | "Right") {
            if let Some(snapshot) = &picker.preview {
                let pages = snapshot.warning_count().div_ceil(WARNINGS_PER_PAGE);
                if pages > 1 {
                    let step = if key == "Left" { pages - 1 } else { 1 };
                    picker.warning_page = (picker.warning_page + step) % pages;
                }
            }
            return true;
        }
        if !picker.confirm {
            if key == "Up" || key == "Down" {
                let length = picker.rows.len();
                picker.cursor = (picker.cursor + if key == "Up" { length - 1 } else { 1 }) % length;
                picker.warning.clear();
                picker.warning_page = 0;
                if picker.cursor == 0 {
                    picker.inspect(&library.source, &library.base);
                }
                return true;
            }
            if let Some(path) = key.strip_prefix("QuestImport:").filter(|p| !p.is_empty()) {
                library.source = PathBuf::from(path);
                picker.cursor = 0;
                picker.inspect(&library.source, &library.base);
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
                // Lead with shared consequences again before copying.
                picker.warning_page = 0;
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
        // Browsing may have recovered a pending save, or a different session
        // may have advanced this account. Keep a first-launch name draft only
        // while the current roster still owns the exact files shown.
        if id == library.active
            && self.ui.profiles.save_warning.is_empty()
            && self
                .ui
                .profiles
                .files
                .as_ref()
                .is_some_and(|files| files.check().is_ok())
        {
            if let Some(lobby) = &mut self.ui.profiles.lobby {
                remember_selection(&library.base, &id, lobby);
            }
            library.picker = None;
            return true;
        }
        let mut next = Session::new();
        if let Err(error) = directory(&library.base, &id)
            .ok_or_else(|| "This account is unavailable. Refresh and choose again.".to_owned())
            .and_then(|dir| next.open_roster(&dir))
        {
            picker.warning = error;
            return true;
        }
        let copied = picker.cursor == 0;
        if let Some(lobby) = &mut next.ui.profiles.lobby {
            if remember_selection(&library.base, &id, lobby) && copied {
                lobby.notice = if picker
                    .preview
                    .as_ref()
                    .is_some_and(cli_save::Snapshot::shared_only)
                {
                    "CLI progress copied. Create a hero to continue."
                } else {
                    "CLI copy ready. Choose a hero to continue."
                }
                .into();
            }
        }
        library.picker = None;
        library.active = id;
        next.library = self.library.take();
        *self = next;
        true
    }
}

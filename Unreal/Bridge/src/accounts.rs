//! Import only from the roster. Each CLI snapshot becomes a separate playable
//! account. Neither merging characters nor recalculating timers on import is
//! safe: Quest awards offline credit when a character is first opened.
use super::{cli_save, figures::Figures, Session};
use quest::{
    character::manager::{CharacterInfo, CharacterManager},
    core::paths::with_save_dir,
};
use serde_json::{json, Value};
use std::{
    fs,
    path::{Path, PathBuf},
    time::{Duration, Instant},
};

pub(crate) const CHOICE: &str = ".active-account";
const LOCAL: &str = "local";
const UNAVAILABLE: &str =
    "Could not open the previous copy. Showing local heroes. Press Tab for accounts.";
const SESSION_ONLY: &str = "Account opened. Choose it again next launch with Tab.";
const WARNINGS_PER_PAGE: usize = 2;

struct Row {
    id: String,
    label: String,
    heroes: Vec<CharacterInfo>,
    warning: String,
}

// The existing session tick drives retries. Never sleep on an input or
// retain a confirmed operation after leaving the import row.
struct Retry {
    at: Instant,
    deadline: Instant,
    attempts: u32,
    reason: String,
    unchanged: Option<cli_save::Pending>,
    confirmed: Option<cli_save::Snapshot>,
}

struct Picker {
    rows: Vec<Row>,
    cursor: usize,
    preview: Option<cli_save::Snapshot>,
    retry: Option<Retry>,
    warning_page: usize,
    warning: String,
    confirm: bool,
    // Creating a copy and choosing where to play are separate decisions.
    created: Option<(String, bool)>, // folder and whether it was shared-only
}

pub(crate) struct Library {
    base: PathBuf,
    active: String,
    active_label: String,
    source: PathBuf,
    picker: Option<Picker>,
    // Cached only on roster entry / account changes, never per frame.
    pub(crate) others: Vec<Value>,
    pub(crate) more_accounts: usize,
    pub(crate) selection_warning: Option<&'static str>,
    // Only a game that knows its Steam player has one.
    cloud: Option<cli_save::Cloud>,
}

pub(crate) fn valid_id(id: &str) -> bool {
    id.strip_prefix("import-").is_some_and(|number| {
        !number.is_empty() && number.len() <= 39 && number.bytes().all(|b| b.is_ascii_digit())
    })
}

fn label(id: &str, number: usize) -> String {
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
            .and_then(quest::core::clock::UtcTime::from_secs)
    });
    match time {
        Some(stamp) => format!(
            "CLI copy {number}  ·  {}",
            stamp.format_local("%b %e, %Y   %H:%M:%S")
        ),
        None => format!("CLI copy {number}  ·  {suffix}"),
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

impl Library {
    pub(crate) fn current(&self) -> &str {
        &self.active_label
    }
    /// The same for as long as the collection exists, unlike its name on screen.
    pub(crate) fn id(&self) -> &str {
        &self.active
    }
    /// Some while the list is open. It holds the highlighted row, unless a
    /// confirmation has the keys.
    pub(crate) fn cursor(&self) -> Option<Option<usize>> {
        let picker = self.picker.as_ref()?;
        Some((!picker.confirm).then_some(picker.cursor))
    }
    #[cfg(test)]
    pub(crate) fn wait_for_steam(&mut self, time: std::time::Duration) {
        self.cloud.as_mut().unwrap().wait(time);
    }
    fn dir(&self) -> PathBuf {
        if self.active == LOCAL {
            self.base.clone()
        } else {
            self.base.join(&self.active)
        }
    }

    fn catalog(&mut self) -> Vec<(String, String)> {
        let mut ids = vec![];
        if let Ok(entries) = fs::read_dir(&self.base) {
            for entry in entries.flatten() {
                let id = entry.file_name().to_string_lossy().to_string();
                if valid_id(&id) && entry.file_type().is_ok_and(|t| t.is_dir()) {
                    ids.push(id);
                }
            }
        }
        // Number from the oldest copy so new imports don't relabel old
        // ones. Only the real directory ID is ever used to select a save.
        ids.sort_unstable_by(|a, b| a.len().cmp(&b.len()).then(a.cmp(b)));
        let mut catalog = vec![(LOCAL.to_owned(), label(LOCAL, 0))];
        catalog.extend(ids.into_iter().enumerate().rev().map(|(i, id)| {
            let name = label(&id, i + 1);
            (id, name)
        }));
        self.active_label = catalog
            .iter()
            .find(|(id, _)| id == &self.active)
            .map(|(_, name)| name.clone())
            .unwrap_or_else(|| "CLI copy unavailable".into());
        catalog
    }

    pub(crate) fn is_local(&self) -> bool {
        self.active == LOCAL
    }

    fn remember_selection(&mut self) {
        // The lobby is dropped on play. Keep a failed preference on the
        // library so it is still visible after returning from the field.
        self.selection_warning = (last_account(&self.base).as_deref() != Some(&self.active)
            && cli_save::remember(&self.base, CHOICE, &self.active).is_err())
        .then_some(SESSION_ONLY);
    }

    // Playing or creating a local hero after a fallback is a selection.
    // Browsing and cancellation must preserve the original marker.
    pub(crate) fn playing(&mut self) {
        if self.selection_warning.is_some() {
            self.remember_selection();
        }
    }

    fn refresh_others(&mut self) {
        let mut others = self.catalog();
        others.retain(|(id, _)| id != &self.active);
        self.more_accounts = others.len().saturating_sub(2);
        self.others = others
            .into_iter()
            .take(2)
            .map(|(id, name)| {
                let heroes =
                    directory(&self.base, &id).and_then(|path| cli_save::peek_heroes(&path).ok());
                json!({"name":name, "local":id == LOCAL, "unavailable":heroes.is_none(),
                "heroes":heroes.unwrap_or_default()})
            })
            .collect();
    }

    fn close_picker(&mut self) {
        self.picker = None;
        self.refresh_others();
    }

    // None opens the active account if there are already copies. The
    // empty ID is the explicit import action, including --import-cli.
    fn browse(&mut self, focus: Option<&str>) {
        let mut rows = vec![Row {
            id: String::new(),
            label: "Import a CLI save".into(),
            heroes: vec![],
            warning: String::new(),
        }];
        for (id, label) in self.catalog() {
            let Some(path) = directory(&self.base, &id) else {
                continue;
            };
            let (heroes, warning) =
                match cli_save::Writable::open(&path).and_then(|files| files.heroes()) {
                    Ok(list) => (list, String::new()),
                    Err(e) => (vec![], e),
                };
            rows.push(Row {
                label,
                id,
                heroes,
                warning,
            });
        }
        let initial = focus.unwrap_or(if rows.len() > 2 { &self.active } else { "" });
        let cursor = rows
            .iter()
            .position(|r| r.id == initial)
            .or_else(|| rows.iter().position(|r| r.id == self.active))
            .unwrap_or(0);
        let mut picker = Picker {
            rows,
            cursor,
            preview: None,
            retry: None,
            warning_page: 0,
            warning: String::new(),
            confirm: false,
            created: None,
        };
        if cursor == 0 {
            picker.inspect(&self.source, &self.base);
        }
        self.picker = Some(picker);
    }

    fn publish(&mut self, snapshot: cli_save::Snapshot, now: Instant) {
        match snapshot.publish(&self.base) {
            Ok(id) => {
                let shared_only = snapshot.shared_only();
                self.browse(Some(&id));
                let next = self.picker.as_mut().unwrap();
                if next.rows[next.cursor].id == id {
                    next.created = Some((id, shared_only));
                } else {
                    next.warning =
                        "Copy created but unavailable. Press R to refresh accounts.".into();
                }
            }
            Err(e) => {
                let picker = self.picker.as_mut().unwrap();
                picker.failed(e, &self.source, Some(snapshot), now);
            }
        }
    }

    fn view(&self) -> Option<Value> {
        let picker = self.picker.as_ref()?;
        let importing = picker.cursor == 0;
        let existing = picker.existing(&self.active);
        let rows: Vec<_> = picker
            .rows
            .iter()
            .map(|row| {
                json!({"name":row.label, "current":self.active == row.id, "count":row.heroes.len(),
                "heroes":row.heroes.iter().map(hero_row).collect::<Vec<_>>(), "protected":!row.warning.is_empty(),
                "new":picker.is_new(row), "matching":importing && picker.matching_hero(row).is_some()})
            })
            .collect();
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
            json!({"heroes":rows[picker.cursor]["heroes"],"shared":[],"sharedOnly":false,"warnings":[]})
        };
        Some(
            json!({"cursor":picker.cursor,"rows":rows,"import":importing,
            "copyReady":picker.is_new(&picker.rows[picker.cursor]), "currentAccount":self.current(),
            "duplicate":existing.is_some(), "existingHero":existing.map(|(_, h)|hero_row(h)),
            "source":if importing{self.source.to_string_lossy().into_owned()}else{String::new()},
            "firstWarning":picker.warning_page * WARNINGS_PER_PAGE,"warningLimit":WARNINGS_PER_PAGE,
            "confirm":picker.confirm,"enabled":row_warning.is_empty()&&(!importing||picker.preview.is_some()),
            "warning":if picker.warning.is_empty(){row_warning}else{&picker.warning},"details":details}),
        )
    }
}

impl Picker {
    fn is_new(&self, row: &Row) -> bool {
        self.created.as_ref().is_some_and(|(id, _)| id == &row.id)
    }

    fn matching_hero<'a>(&self, row: &'a Row) -> Option<&'a CharacterInfo> {
        let snapshot = self.preview.as_ref()?;
        row.heroes
            .iter()
            .find(|h| !h.is_corrupted && snapshot.contains_hero(&h.character_id))
    }

    // Prefer the current roster, then a recently saved match. A lower
    // level after prestige does not mean a hero has made less progress.
    fn existing(&self, active: &str) -> Option<(usize, &CharacterInfo)> {
        self.preview.as_ref()?;
        self.rows
            .iter()
            .enumerate()
            .filter_map(|(i, row)| self.matching_hero(row).map(|hero| (i, hero)))
            .max_by_key(|(i, hero)| {
                (
                    self.rows[*i].id == active,
                    hero.last_save_time,
                    hero.play_time_seconds,
                    std::cmp::Reverse(*i),
                )
            })
    }

    fn select(&mut self, cursor: usize) {
        self.retry = None;
        self.cursor = cursor;
        self.warning.clear();
        self.warning_page = 0;
        self.confirm = false;
        self.preview = None;
    }

    fn inspect(&mut self, source: &Path, root: &Path) {
        self.retry = None;
        self.preview(source, root, Instant::now());
    }

    fn preview(&mut self, source: &Path, root: &Path, now: Instant) {
        self.confirm = false;
        self.warning_page = 0;
        self.preview = None;
        match cli_save::inspect_for(source, root) {
            Ok(snapshot) => {
                self.retry = None;
                self.warning = snapshot.notice();
                self.preview = Some(snapshot);
            }
            Err(e) => self.failed(e, source, None, now),
        }
    }

    fn failed(
        &mut self,
        message: String,
        source: &Path,
        confirmed: Option<cli_save::Snapshot>,
        now: Instant,
    ) {
        let mut retry = self.retry.take().unwrap_or(Retry {
            at: now,
            deadline: now + Duration::from_secs(6),
            attempts: 0,
            reason: String::new(),
            unchanged: None,
            confirmed: None,
        });
        retry.unchanged = None;
        retry.confirmed = None;
        self.warning = message;
        let status = match self.warning.as_str() {
            cli_save::BUSY => {
                retry.confirmed = confirmed;
                "Save busy."
            }
            cli_save::CHANGED if source.exists() => "Save changed. Checking for a new preview.",
            // A conflict first detected on confirmation needs a new
            // preview, including a chance to offer a verified backup.
            cli_save::CONFLICT if confirmed.is_some() => "Save interrupted. Checking for a backup.",
            cli_save::CONFLICT => {
                let Some(state) = cli_save::Pending::at(source) else {
                    return;
                };
                retry.unchanged = Some(state);
                "Recovery files are missing or conflict."
            }
            _ => return,
        };
        if retry.attempts >= 5 || now >= retry.deadline {
            return;
        }
        retry.at = now + Duration::from_millis(150 << retry.attempts);
        retry.attempts += 1;
        retry.reason = std::mem::take(&mut self.warning);
        self.warning = format!("{status} Retrying automatically. Esc cancels.");
        self.retry = Some(retry);
    }
}

impl Session {
    pub(crate) fn retry_import(&mut self, now: Instant) {
        let Some(library) = self.library.as_mut() else {
            return;
        };
        let Some(picker) = library.picker.as_mut() else {
            return;
        };
        let Some(retry) = picker.retry.as_mut() else {
            return;
        };
        if now >= retry.deadline {
            picker.warning = std::mem::take(&mut retry.reason);
            picker.retry = None;
            return;
        }
        if now < retry.at {
            return;
        }
        if let Some(snapshot) = retry.confirmed.take() {
            library.publish(snapshot, now);
            return;
        }
        if let Some(invalid) = &retry.unchanged {
            match cli_save::Pending::at(&library.source) {
                Some(current) if current != *invalid => (),
                Some(_) => {
                    picker.failed(cli_save::CONFLICT.into(), &library.source, None, now);
                    return;
                }
                None => {
                    // Losing the marker alone does not prove recovery.
                    picker.warning = cli_save::CONFLICT.into();
                    picker.retry = None;
                    return;
                }
            }
        }
        picker.preview(&library.source, &library.base, now);
    }

    // Scope every operation, including the terminal's own milestone saves, to
    // the account selected for this particular session. Tests, editor renders
    // and ordinary in-memory games never install an override.
    pub(crate) fn with_files<T>(&mut self, callback: impl FnOnce(&mut Self) -> T) -> T {
        let Some(library) = self.library.as_ref() else {
            return callback(self);
        };
        let result = with_save_dir(&library.dir(), || callback(self));
        if let Some(cloud) = self.library.as_mut().and_then(|l| l.cloud.as_mut()) {
            cloud.send();
        }
        result
    }

    /// A save that failed, or one that only Steam's copy is missing.
    pub(crate) fn save_warning(&self) -> &str {
        let warning = &self.ui.profiles.save_warning;
        let cloud = self.library.as_ref().and_then(|l| l.cloud.as_ref());
        if warning.is_empty() && cloud.is_some_and(cli_save::Cloud::unsent) {
            return cli_save::UNSENT;
        }
        warning
    }

    pub(crate) fn start_roster(&mut self, base: &Path) -> Option<()> {
        let given = |name| std::env::var(name).as_deref() == Ok("1");
        // The heroes beside the project stay on this computer.
        let synced = given("QUEST_CLOUD") && !given("QUEST_PERSONAL_SAVE");
        if let Err(reason) = self.start_synced_roster(
            base,
            cli_save::configured_source(),
            given("QUEST_IMPORT_REVIEW"),
            synced.then(|| cli_save::Cloud::beside(base)).flatten(),
        ) {
            // Keep the bridge alive to display the actual boot failure. An
            // untrusted base has no picker, manager or writable game state.
            self.library = None;
            self.protect_roster(reason);
        }
        Some(())
    }

    /// Bring in what Steam carried here first, then open the roster as usual.
    pub(crate) fn start_synced_roster(
        &mut self,
        base: &Path,
        source: PathBuf,
        preview: bool,
        cloud: Option<cli_save::Cloud>,
    ) -> Result<(), String> {
        let Some(mut cloud) = cloud else {
            return self.start_roster_from(base, source, preview);
        };
        cli_save::prepare_root(base, &source)?;
        let arrival = cloud.arrive()?;
        self.start_roster_from(base, source, preview)?;
        let Some(library) = &mut self.library else {
            return Ok(());
        };
        library.cloud = Some(cloud);
        let notice = match arrival {
            cli_save::Arrival::Nothing => return Ok(()),
            cli_save::Arrival::Damaged => {
                library.selection_warning = Some(cli_save::DAMAGED);
                return Ok(());
            }
            cli_save::Arrival::Opened(None) => "Continuing from your other computer.",
            cli_save::Arrival::Opened(Some(backup)) => {
                // The import already points at what the new version lacks.
                library.source = backup;
                "Steam’s version is missing progress from this computer. To get it back, press Tab, then I."
            }
        };
        if let Some(lobby) = &mut self.ui.profiles.lobby {
            lobby.notice = notice.into();
        }
        Ok(())
    }

    pub(crate) fn start_roster_from(
        &mut self,
        base: &Path,
        source: PathBuf,
        preview: bool,
    ) -> Result<(), String> {
        cli_save::prepare_root(base, &source)?;
        // Windows gives a few file names to devices, such as nul.json, and what
        // is saved there is lost. In a full path they are ordinary names.
        #[cfg(windows)]
        let base = &base
            .canonicalize()
            .map_err(|_| "Cannot open Unreal profiles. Check folder permissions.")?;
        directory(base, LOCAL).ok_or("Cannot open Unreal profiles. Check folder permissions.")?;
        let previous = last_account(base);
        let mut unavailable = previous.is_none();
        let mut library = Library {
            base: base.to_owned(),
            active: previous.unwrap_or_else(|| LOCAL.to_owned()),
            active_label: String::new(),
            source,
            picker: None,
            others: vec![],
            more_accounts: 0,
            selection_warning: None,
            cloud: None,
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
            library.selection_warning = Some(UNAVAILABLE);
        }
        if preview {
            library.browse(Some(""));
        } else {
            library.refresh_others();
        }
        self.library = Some(library);
        Ok(())
    }

    fn open_roster(&mut self, dir: &Path) -> Result<(), String> {
        let files = cli_save::Writable::open(dir)?;
        with_save_dir(dir, || {
            self.ui.profiles.manager =
                Some(CharacterManager::new().map_err(|_| "Cannot open this account.")?);
            self.ui.profiles.figures = Figures::load(dir);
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
            let lobby = self.ui.profiles.lobby.as_ref().unwrap();
            if lobby.can_switch() {
                if key == "Tab" {
                    library.browse(None);
                    return true;
                }
                if !library.is_local()
                    && lobby.selecting()
                    && matches!(key, "L" | "Text:l" | "Text:L")
                {
                    library.browse(Some(LOCAL));
                    return true;
                }
            }
            return false;
        };
        if key == "Escape" || key == "Tab" {
            if picker.confirm {
                picker.confirm = false;
            } else {
                library.close_picker();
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
                picker.select((picker.cursor + if key == "Up" { length - 1 } else { 1 }) % length);
                if picker.cursor == 0 {
                    picker.inspect(&library.source, &library.base);
                }
                return true;
            }
            if matches!(key, "L" | "Text:l" | "Text:L") {
                if let Some(row) = picker.rows.iter().position(|r| r.id == LOCAL) {
                    picker.select(row);
                }
                return true;
            }
            if matches!(key, "I" | "Text:i" | "Text:I") && picker.cursor != 0 {
                picker.select(0);
                picker.inspect(&library.source, &library.base);
                return true;
            }
            if let Some(path) = key.strip_prefix("QuestImport:").filter(|p| !p.is_empty()) {
                library.source = cli_save::terminal_folder(PathBuf::from(path));
                picker.cursor = 0;
                picker.inspect(&library.source, &library.base);
                return true;
            }
            if matches!(key, "R" | "Text:r" | "Text:R") {
                let focus = picker.rows[picker.cursor].id.clone();
                let created = picker.created.take();
                library.browse(Some(&focus));
                library.picker.as_mut().unwrap().created = created;
                return true;
            }
        }
        // Consecutive Enter presses should never fork an existing hero.
        // Reviewing a match defaults to the existing roster. A separate
        // copy needs an explicit C on the confirmation screen.
        let mut create_another = false;
        if let Some((row, _)) = picker.existing(&library.active) {
            if matches!(key, "E" | "Text:e" | "Text:E") || (picker.confirm && key == "Enter") {
                picker.select(row);
                return true;
            }
            create_another = picker.confirm && matches!(key, "C" | "Text:c" | "Text:C");
        }
        if key != "Enter" && !create_another {
            return true;
        }
        if picker.cursor == 0 {
            if picker.preview.is_none() {
                return true;
            }
            if !picker.confirm {
                // Lead with shared consequences again before copying.
                picker.warning_page = 0;
                picker.confirm = true;
                return true;
            }
            picker.confirm = false;
            let snapshot = picker.preview.take().unwrap();
            library.publish(snapshot, Instant::now());
            return true;
        }
        let id = picker.rows[picker.cursor].id.clone();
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
            library.remember_selection();
            library.close_picker();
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
        let created = picker
            .created
            .as_ref()
            .filter(|(copy, _)| copy == &id)
            .map(|(_, shared)| *shared);
        library.active = id;
        library.remember_selection();
        if let (Some(lobby), Some(shared_only)) = (&mut next.ui.profiles.lobby, created) {
            lobby.notice = if shared_only {
                "CLI progress copied. Create a hero to continue."
            } else {
                "CLI copy ready. Choose a hero to continue."
            }
            .into();
        }
        library.close_picker();
        next.library = self.library.take();
        #[cfg(any(test, feature = "playtest"))]
        {
            next.debug = self.debug.next_account();
        }
        *self = next;
        true
    }
}

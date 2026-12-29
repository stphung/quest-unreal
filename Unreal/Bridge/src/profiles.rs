//! Local character selection and name entry. Only play.sh opts into these
//! screens. Rendering a fixture cannot create, advance or overwrite a profile.
use super::{
    cli_save::{shared_name, Writable},
    controls::Screens,
    figures::{Figure, Figures},
    Session,
};
use quest::utils::bug_report;

#[test]
fn roster_and_achievements_use_local_time() {
    let instant = quest::chrono::DateTime::from_timestamp(1_700_000_000, 0).unwrap();
    let here = instant.with_timezone(&quest::chrono::Local);
    assert_eq!(
        local_stamp(instant.timestamp()).unwrap(),
        here.format("%b %-d, %Y  %H:%M").to_string()
    );
    assert_eq!(local_stamp(i64::MAX), None);
}

pub(super) fn local_stamp(seconds: i64) -> Option<String> {
    quest::chrono::DateTime::from_timestamp(seconds, 0).map(|dt| {
        dt.with_timezone(&quest::chrono::Local)
            .format("%b %-d, %Y  %H:%M")
            .to_string()
    })
}
use quest::{
    achievements,
    character::{
        self,
        input::*,
        manager::{CharacterInfo, CharacterManager},
    },
    enhancement, haven,
    input::GameOverlay,
    ratatui::crossterm::event::{KeyCode, KeyEvent},
    ui::{
        achievement_browser_scene::AchievementBrowserState,
        character_creation::CharacterCreationScreen, character_delete::CharacterDeleteScreen,
        character_rename::CharacterRenameScreen, character_select::CharacterSelectScreen,
    },
};
use serde_json::{json, Value};
const UNKEPT: &str = "Hero created. Their figure could not be saved for the next launch.";
const UNCHANGED: &str = "This look could not be saved for the next launch.";
const ISSUES: &str = "https://github.com/stphung/quest/issues/new";

// Keep actual browser launches and clipboard writes out of automated play.
// The report summary is the only value shared on opening an issue draft.
#[cfg(not(test))]
use bug_report::{copy_to_clipboard, open_browser};
#[cfg(test)]
fn open_browser(_: &str) -> Result<(), String> {
    Err("No browser in tests".into())
}
#[cfg(test)]
fn copy_to_clipboard(_: &str) -> Result<(), String> {
    Err("Clipboard unavailable".into())
}

enum Page {
    Heroes,
    Create(CharacterCreationScreen),
    Rename(CharacterRenameScreen),
    Delete(CharacterDeleteScreen),
}

pub(crate) struct Lobby {
    select: CharacterSelectScreen,
    heroes: Vec<CharacterInfo>,
    // Rebuild only when the stock selector refreshes the roster. In particular,
    // avoid formatting dates or opening additional save files each frame.
    cards: Vec<Value>,
    page: Page,
    // The choice on the creation page. Nothing is written until Submit.
    figure: Figure,
    // Only the mandatory first-launch editor exits the game on Escape. The
    // terminal opens its start screen there instead, to offer a cloud restore.
    // Opening the editor later from the roster returns to that roster.
    first_launch: bool,
    pub(crate) warning: String,
    pub(crate) notice: String,
}

impl Lobby {
    fn new(manager: &CharacterManager, figures: &Figures, index: usize) -> Option<Self> {
        let heroes = manager.list_characters().ok()?;
        let cards = heroes.iter().map(|h| {
            // Quest's list carries only the header. The preview also needs the gear.
            let kit = (!h.is_corrupted).then(|| manager.load_character(&h.filename).ok()).flatten();
            let (gear, sigils) = kit.map(|s| (s.equipment, s.storm_sigils)).unwrap_or_default();
            let saved = local_stamp(h.last_save_time)
                .filter(|_| h.last_save_time > 0 && !h.is_corrupted)
                .unwrap_or_default();
            json!({
                "name":h.character_name,"file":h.filename, "level":h.character_level,"rank":h.prestige_rank,
                "ascension":h.ascension_level, "time":h.play_time_seconds,"damaged":h.is_corrupted,
                "class":character::get_adventurer_rank(h.character_level),
                "equipment":crate::equipment_view(&gear),
                "figure":figures.of(&h.character_id).name(),
                "saved":saved, "equipped":gear.iter_equipped().count(),
                "sigils":sigils.sigils.iter().flatten().count()
            })
        }).collect();
        let mut select = CharacterSelectScreen::new();
        // Like the startup screen, keep the row even if save times reorder
        // the heroes. A slot removed outside the game cannot stay selected.
        select.selected_index = index.min(heroes.len().saturating_sub(1));
        Some(Self {
            select,
            heroes,
            cards,
            page: Page::Heroes,
            figure: Figure::default(),
            first_launch: false,
            warning: String::new(),
            notice: String::new(),
        })
    }

    #[cfg(any(test, feature = "playtest"))]
    pub(crate) fn blank_creation(&self) -> bool {
        matches!(&self.page, Page::Create(page) if page.name_input.is_empty())
    }

    pub(crate) fn selecting(&self) -> bool {
        matches!(self.page, Page::Heroes)
    }

    /// The highlighted row, while the arrow keys move it.
    pub(crate) fn cursor(&self) -> Option<usize> {
        self.selecting().then_some(self.select.selected_index)
    }

    /// The chosen figure, from the left, while the creation page shows both.
    pub(crate) fn figure(&self) -> Option<usize> {
        matches!(self.page, Page::Create(_)).then_some(usize::from(self.figure == Figure::Female))
    }

    pub(crate) fn can_switch(&self) -> bool {
        matches!(&self.page, Page::Heroes)
            || (self.first_launch && matches!(&self.page, Page::Create(_)))
    }

    pub fn view(&self, session: &Session) -> Value {
        let (page, text, warning) = match &self.page {
            Page::Heroes => ("heroes", "", None),
            Page::Create(s) => (
                "create",
                s.name_input.as_str(),
                s.validation_error.as_deref(),
            ),
            Page::Rename(s) => (
                "rename",
                s.new_name_input.as_str(),
                s.validation_error.as_deref(),
            ),
            Page::Delete(s) => ("delete", s.confirmation_input.as_str(), None),
        };
        let warning = warning.unwrap_or(&self.warning);
        let warning = if warning.is_empty() && self.can_switch() {
            session
                .library
                .as_ref()
                .and_then(|l| l.selection_warning)
                .or_else(|| {
                    session
                        .ui
                        .profiles
                        .files
                        .as_ref()
                        .and_then(|f| f.loom_notice)
                })
                .unwrap_or_default()
        } else {
            warning
        };
        let can_submit = match &self.page {
            Page::Heroes => false,
            Page::Create(s) => s.is_valid(),
            Page::Rename(s) => s.is_valid(),
            Page::Delete(s) => self
                .heroes
                .get(self.select.selected_index)
                .is_some_and(|h| s.is_confirmed(&h.character_name)),
        };
        let deep = &session.deep.persistent;
        let forge = &session.enhancement;
        let haven = &session.haven;
        json!({
            "notice":self.notice,"account":session.library.as_ref().map(|l|l.current()),
            "otherAccounts":session.library.as_ref().map(|l|&l.others),
            "moreAccounts":session.library.as_ref().map_or(0, |l|l.more_accounts),
            "local":session.library.as_ref().is_none_or(|l|l.is_local()),
            "readOnly":!session.ui.profiles.save_warning.is_empty(),
            "renameOffline":matches!(self.page,Page::Rename(_)) && self.heroes.get(self.select.selected_index)
                .is_some_and(|h|quest::chrono::Utc::now().timestamp().saturating_sub(h.last_save_time)>60),
            "canSwitch":self.can_switch() && session.library.is_some(),
            "page":page, "heroes":self.cards, "cursor":self.select.selected_index, "canSubmit":can_submit,
            "name":text, "figure":self.figure.name(), "warning":warning,
            "canCreate":session.ui.profiles.save_warning.is_empty() && self.can_create(), "firstLaunch":self.first_launch,
            "title":session.title(), "achievements":session.achievements.unlocked.len(),
            "score":session.achievements.achievement_score(),
            "enhancements":forge.discovered.then_some(forge.levels),
            "rooms":haven.discovered.then(|| haven.rooms_built()),
            "totalRooms":haven.discovered.then(|| haven.total_rooms()),
            "deepest":deep.discovered.then_some(deep.deepest_layer_reached)
        })
    }

    // The included line is Quest's own binding, kept verbatim.
    #[allow(clippy::let_and_return)]
    fn can_create(&self) -> bool {
        let characters = &self.heroes;
        include!(concat!(env!("OUT_DIR"), "/slots.rs"))
    }
}

#[derive(Default)]
pub(crate) struct Profiles {
    pub manager: Option<CharacterManager>,
    pub(crate) save_warning: String,
    pub(crate) browser_failed: bool,
    pub(crate) files: Option<Writable>,
    pub(crate) figures: Figures,
    pub lobby: Option<Lobby>,
    // The terminal owns these across trips from the roster into a game.
    selected_row: usize,
    startup_browser: AchievementBrowserState,
}

macro_rules! editing {
    ($code:expr,$kind:ident) => {
        match $code {
            KeyCode::Char(c) => $kind::Char(c),
            KeyCode::Enter => $kind::Submit,
            KeyCode::Esc => $kind::Cancel,
            KeyCode::Backspace => $kind::Backspace,
            _ => $kind::Other,
        }
    };
}

impl Session {
    pub(crate) fn load_account(&mut self) {
        self.haven = haven::load_haven();
        self.enhancement = enhancement::load_enhancement();
        self.deep = quest::deep::load_deep();
        self.loom = quest::loom::load_loom();
        self.achievements = achievements::load_achievements();
        achievements::titles::validate_selected_title(&mut self.achievements);
        self.achievements.refresh_progress();
    }

    /// A damaged or externally changed account stays reachable for recovery
    /// through Tab. Do not let a fallback GameState overwrite its contents.
    pub(crate) fn protect_roster(&mut self, reason: String) {
        self.ui = Screens::new();
        self.ui.profiles.save_warning = reason.clone();
        self.ui.profiles.lobby = Some(Lobby {
            select: CharacterSelectScreen::new(),
            heroes: vec![],
            cards: Vec::new(),
            page: Page::Heroes,
            figure: Figure::default(),
            first_launch: false,
            warning: reason,
            notice: String::new(),
        });
    }

    fn roster_safe(&mut self) -> bool {
        if !self.ui.profiles.save_warning.is_empty() {
            self.protect_roster(self.ui.profiles.save_warning.clone());
            return false;
        }
        if let Some(files) = &self.ui.profiles.files {
            if let Err(reason) = files.check() {
                self.protect_roster(reason);
                return false;
            }
        }
        true
    }

    // Moves to the character select. It isn't a conversion.
    #[allow(clippy::wrong_self_convention)]
    pub(crate) fn to_select(&mut self) {
        if !self.roster_safe() {
            return;
        }
        let Some(manager) = &self.ui.profiles.manager else {
            self.ui.quit = true;
            return;
        };
        let profiles = &self.ui.profiles;
        let Some(mut lobby) = Lobby::new(manager, &profiles.figures, profiles.selected_row) else {
            self.ui.quit = true;
            return;
        };
        if lobby.heroes.is_empty() {
            lobby.page = Page::Create(CharacterCreationScreen::new());
            lobby.first_launch = true;
        }
        let mut profiles = std::mem::take(&mut self.ui.profiles);
        profiles.lobby = Some(lobby);
        self.ui = Screens::new();
        self.ui.profiles = profiles;
        self.tick = 0;
        self.encounter = self.encounter.wrapping_add(1);
        // Quest keeps its account and unsaved notification queues across hero switches.
    }

    // Overlay commands for both the homepage and an active character.
    pub(crate) fn profile_input(&mut self, key: KeyEvent) -> bool {
        let selecting = self.ui.profiles.lobby.is_some();
        if selecting && !self.ui.profiles.save_warning.is_empty() {
            // The account picker handles Tab before profile_input.
            self.ui.quit |= key.code == KeyCode::Esc;
            return true;
        }
        if let GameOverlay::BrowserLink { url } = &self.ui.overlay {
            match key.code {
                KeyCode::Enter => {
                    let known =
                        url == ISSUES || *url == quest::core::constants::wiki_url_for_browser();
                    self.ui.profiles.browser_failed = !known || open_browser(url).is_err();
                    if !self.ui.profiles.browser_failed {
                        self.ui.overlay = GameOverlay::None;
                    }
                }
                KeyCode::Esc => {
                    self.ui.overlay = GameOverlay::None;
                    self.ui.profiles.browser_failed = false;
                }
                _ => (),
            }
            return true;
        }
        if let GameOverlay::BugReport { summary, .. } = &self.ui.overlay {
            match key.code {
                KeyCode::Char('c' | 'C') => self.show_report(true),
                KeyCode::Enter => {
                    self.ui.overlay = if open_browser(&bug_report::build_issue_url(summary)).is_ok()
                    {
                        GameOverlay::None
                    } else {
                        self.ui.profiles.browser_failed = true;
                        GameOverlay::BrowserLink { url: ISSUES.into() }
                    };
                }
                KeyCode::Esc => self.ui.overlay = GameOverlay::None,
                _ => (),
            }
            return true;
        }
        if selecting && key.code == KeyCode::Enter && !self.roster_safe() {
            return true;
        }
        if selecting {
            // The startup browser also accepts punctuation shortcuts. Leave
            // the in-game browser and nested title selector to their handlers.
            if let GameOverlay::Achievements {
                browser,
                title_browser,
            } = &mut self.ui.overlay
            {
                if !title_browser.showing {
                    match key.code {
                        KeyCode::Char(',' | '<') => browser.prev_category(),
                        KeyCode::Char('.' | '>') => browser.next_category(),
                        KeyCode::Esc | KeyCode::Char('a' | 'A') => {
                            self.achievements.clear_recently_unlocked();
                            browser.close();
                            self.ui.profiles.startup_browser = std::mem::take(browser);
                            self.ui.overlay = GameOverlay::None;
                        }
                        _ => return false,
                    }
                    return true;
                }
            }
        }
        if self.has_game_panel() {
            return false;
        }
        if selecting && !matches!(self.ui.profiles.lobby.as_ref().unwrap().page, Page::Heroes) {
            self.edit_name(key.code);
            return true;
        }
        match key.code {
            KeyCode::Char('w' | 'W') => {
                self.ui.overlay = GameOverlay::BrowserLink {
                    url: quest::core::constants::wiki_url_for_browser(),
                };
                true
            }
            KeyCode::Char('!') if selecting => {
                // A local link prompt only, never a report for a previous hero.
                self.ui.overlay = GameOverlay::BrowserLink { url: ISSUES.into() };
                true
            }
            KeyCode::Char('a' | 'A') if selecting => {
                self.achievements.clear_pending_notifications();
                let mut browser = std::mem::take(&mut self.ui.profiles.startup_browser);
                browser.open();
                self.ui.overlay = GameOverlay::Achievements {
                    browser,
                    title_browser: Default::default(),
                };
                true
            }
            KeyCode::Char('t' | 'T') => true,
            KeyCode::Char('!') => {
                self.show_report(false);
                true
            }
            KeyCode::Char('a' | 'A') => false,
            _ if selecting => {
                self.select_input(key.code);
                true
            }
            _ => false,
        }
    }

    fn show_report(&mut self, copy: bool) {
        let report = bug_report::generate_bug_report(
            &self.state,
            &self.haven,
            &self.enhancement,
            &self.achievements,
        );
        let error = if copy {
            copy_to_clipboard(&report.clipboard_content).err()
        } else {
            None
        };
        self.ui.overlay = GameOverlay::BugReport {
            summary: report.summary,
            clipboard_ready: copy && error.is_none(),
            error,
        };
    }

    fn select_input(&mut self, code: KeyCode) {
        let profiles = &mut self.ui.profiles;
        let lobby = profiles.lobby.as_mut().unwrap();
        lobby.warning.clear();
        lobby.notice.clear();
        let index = lobby.select.selected_index;
        let create = matches!(code, KeyCode::Char('n' | 'N'))
            || code == KeyCode::Enter && index == lobby.heroes.len();
        if create && lobby.can_create() {
            lobby.page = Page::Create(CharacterCreationScreen::new());
            lobby.figure = Figure::default();
            return;
        }
        // The look is ours, so the arrows never reach Quest or the save.
        if matches!(code, KeyCode::Left | KeyCode::Right) && index < lobby.heroes.len() {
            let (hero, card) = (&lobby.heroes[index], &mut lobby.cards[index]);
            if let Some(files) = profiles.files.as_ref().filter(|_| !hero.is_corrupted) {
                let figure = profiles.figures.of(&hero.character_id).other();
                let kept = profiles
                    .figures
                    .choose(files.path(), &hero.character_id, figure);
                card["figure"] = figure.name().into();
                if kept.is_err() {
                    lobby.warning = UNCHANGED.into();
                }
            }
            return;
        }
        let command = match code {
            KeyCode::Esc => {
                self.ui.quit = true;
                return;
            }
            KeyCode::Up => SelectInput::Up,
            KeyCode::Down => SelectInput::Down,
            _ if index >= lobby.heroes.len() => return,
            KeyCode::Char('d' | 'D') => SelectInput::Delete,
            KeyCode::Char('r' | 'R') => SelectInput::Rename,
            KeyCode::Enter => SelectInput::Select,
            _ => return,
        };
        if command == SelectInput::Up {
            lobby.select.move_up(&lobby.heroes);
            return;
        }
        // The startup loop allows clearing a corrupt character slot with
        // exact name confirmation. A malformed shared file can also appear
        // in that list and is never a deletable character.
        if let Some(hero) = lobby.heroes.get(index) {
            if hero.is_corrupted {
                if command == SelectInput::Delete {
                    if shared_name(hero.filename.as_ref()).is_some() {
                        lobby.warning =
                            "This is shared account data. Restore it from a backup.".into();
                    } else {
                        lobby.page = Page::Delete(CharacterDeleteScreen::new());
                    }
                    return;
                }
                if command == SelectInput::Select || command == SelectInput::Rename {
                    lobby.warning = "This save is unreadable. Try another copy.".into();
                    return;
                }
            }
        }
        match process_select_input(&mut lobby.select, command, &lobby.heroes) {
            SelectResult::LoadCharacter(file) => {
                if self.open_profile(&file).is_none() {
                    self.ui.profiles.lobby.as_mut().unwrap().warning =
                        "Unable to read this save.".into();
                } else {
                    if let Some(library) = &mut self.library {
                        library.playing();
                    }
                    self.ui.profiles.selected_row = index;
                    self.ui.profiles.lobby = None;
                    // Quest initializes both play clocks after the hero loads.
                    // Do not charge this session for time spent on the roster.
                    self.ui.resumed = true;
                    self.save();
                }
            }
            SelectResult::GoToDelete => lobby.page = Page::Delete(CharacterDeleteScreen::new()),
            SelectResult::GoToRename => lobby.page = Page::Rename(CharacterRenameScreen::new()),
            _ => (),
        }
    }

    fn edit_name(&mut self, code: KeyCode) {
        let profiles = &mut self.ui.profiles;
        let manager = profiles.manager.as_ref().unwrap();
        let lobby = profiles.lobby.as_mut().unwrap();
        let index = lobby.select.selected_index;
        lobby.warning.clear();
        // Two figures, so either arrow shows the other one.
        if matches!(code, KeyCode::Left | KeyCode::Right) && matches!(lobby.page, Page::Create(_)) {
            lobby.figure = lobby.figure.other();
            return;
        }
        let figure = lobby.figure;
        let row = if matches!(lobby.page, Page::Rename(_)) {
            index
        } else {
            0
        };
        let creating = code == KeyCode::Enter && matches!(lobby.page, Page::Create(_));
        let mut made = None;
        let changed = if code == KeyCode::Enter {
            let Some(files) = profiles.files.as_mut() else {
                return;
            };
            let (old, output) = match &lobby.page {
                Page::Create(page) if page.is_valid() => (None, Some(page.get_name())),
                Page::Rename(page) if page.is_valid() => (
                    Some(lobby.heroes[index].filename.clone()),
                    Some(page.get_name()),
                ),
                Page::Delete(_) => (Some(lobby.heroes[index].filename.clone()), None),
                _ => return,
            };
            let outputs: Vec<_> = output
                .into_iter()
                .map(|name| format!("{}.json", character::manager::sanitize_name(&name)))
                .collect();
            if outputs
                .first()
                .is_some_and(|name| Some(name) != old.as_ref() && files.name_taken(name))
            {
                let warning = Some("Choose a different name. This save already exists.".into());
                match &mut lobby.page {
                    Page::Create(page) => page.validation_error = warning,
                    Page::Rename(page) => page.validation_error = warning,
                    _ => {}
                }
                return;
            }
            match files.change(old.as_deref(), &outputs, |staged| {
                lobby.edit(code, staged, &mut self.ui.quit)
            }) {
                Ok(changed) => {
                    if creating && changed {
                        made = outputs.into_iter().next();
                    }
                    changed
                }
                Err(reason) => {
                    self.protect_roster(reason);
                    return;
                }
            }
        } else {
            lobby.edit(code, manager, &mut self.ui.quit)
        };
        if !changed {
            return;
        }
        // The hero is safe on disk before its look is written beside it. A
        // failure here costs the figure at the next launch, never the hero.
        let mut unkept = false;
        if let (Some(file), Some(files)) = (made, &profiles.files) {
            let id = manager
                .list_characters()
                .ok()
                .and_then(|list| list.into_iter().find(|hero| hero.filename == file))
                .map(|hero| hero.character_id);
            unkept =
                id.is_none_or(|id| profiles.figures.choose(files.path(), &id, figure).is_err());
        }
        // New and Delete reset selection in the terminal. Rename preserves it.
        if let Some(fresh) = Lobby::new(manager, &profiles.figures, row) {
            *lobby = fresh;
            if unkept {
                lobby.warning = UNKEPT.into();
            }
            if creating && !lobby.heroes.is_empty() {
                if let Some(library) = &mut self.library {
                    library.playing();
                }
            }
        }
    }
}

impl Lobby {
    // Only Submit can write. On that key the caller supplies a private
    // staging manager, never an existing account or a CLI save directory.
    fn edit(&mut self, code: KeyCode, manager: &CharacterManager, quit: &mut bool) -> bool {
        let index = self.select.selected_index;
        match &mut self.page {
            Page::Create(page) => {
                match process_creation_input(page, editing!(code, CreationInput), manager) {
                    CreationResult::Cancelled if self.first_launch => {
                        *quit = true;
                        false
                    }
                    CreationResult::Created | CreationResult::Cancelled => true,
                    _ => false,
                }
            }
            Page::Rename(page) => matches!(
                process_rename_input(
                    page,
                    editing!(code, RenameInput),
                    manager,
                    &self.heroes[index]
                ),
                RenameResult::Renamed | RenameResult::Cancelled
            ),
            Page::Delete(page) => match process_delete_input(
                page,
                editing!(code, DeleteInput),
                manager,
                &self.heroes[index],
            ) {
                DeleteResult::Deleted | DeleteResult::Cancelled => true,
                DeleteResult::DeleteFailed(e) => {
                    self.warning = e;
                    false
                }
                DeleteResult::Continue if code == KeyCode::Enter => {
                    self.warning =
                        "Enter the hero’s name exactly, including capital letters.".into();
                    false
                }
                _ => false,
            },
            Page::Heroes => false,
        }
    }
}

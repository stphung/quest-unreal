//! Local character selection and name entry. Only play.sh opts into these
//! screens. Rendering a fixture cannot create, advance or overwrite a profile.
use super::{controls::Screens, Session};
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
enum Page {
    Heroes,
    Create(CharacterCreationScreen),
    Rename(CharacterRenameScreen),
    Delete(CharacterDeleteScreen),
}

pub(crate) struct Lobby {
    select: CharacterSelectScreen,
    heroes: Vec<CharacterInfo>,
    page: Page,
    // Only the mandatory first-launch editor exits the game on Escape.
    // Opening it later from the roster (even after deleting the last
    // character) returns to that roster, like the original startup loop.
    first_launch: bool,
    pub(crate) warning: String,
    pub(crate) notice: String,
}

impl Lobby {
    fn new(manager: &CharacterManager, index: usize) -> Option<Self> {
        let heroes = manager.list_characters().ok()?;
        let mut select = CharacterSelectScreen::new();
        // Like the startup screen, keep the row even if save times reorder
        // the heroes. A slot removed outside the game cannot stay selected.
        select.selected_index = index.min(heroes.len().saturating_sub(1));
        Some(Self {
            select,
            heroes,
            page: Page::Heroes,
            first_launch: false,
            warning: String::new(),
            notice: String::new(),
        })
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
        let heroes:Vec<_>=self.heroes.iter().map(|h|json!({
            "name":h.character_name,"file":h.filename, "level":h.character_level,"rank":h.prestige_rank,
            "ascension":h.ascension_level, "time":h.play_time_seconds,"damaged":h.is_corrupted,
            "class":character::get_adventurer_rank(h.character_level)
        })).collect();
        let deep = &session.deep.persistent;
        let forge = &session.enhancement;
        let haven = &session.haven;
        json!({
            "notice":self.notice,"account":session.library.as_ref().map(|l|l.current()),
            "canSwitch":self.can_switch() && session.library.is_some(),
            "page":page, "heroes":heroes, "cursor":self.select.selected_index,
            "name":text, "warning":warning.unwrap_or(&self.warning),
            "canCreate":self.can_create(), "firstLaunch":self.first_launch,
            "title":session.title(), "achievements":session.achievements.unlocked.len(),
            "score":session.achievements.achievement_score(),
            "enhancements":forge.discovered.then_some(forge.levels),
            "rooms":haven.discovered.then(|| haven.rooms_built()),
            "totalRooms":haven.discovered.then(|| haven.total_rooms()),
            "deepest":deep.discovered.then_some(deep.deepest_layer_reached)
        })
    }

    fn can_create(&self) -> bool {
        let characters = &self.heroes;
        include!(concat!(env!("OUT_DIR"), "/slots.rs"))
    }
}

#[derive(Default)]
pub(crate) struct Profiles {
    pub manager: Option<CharacterManager>,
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

    pub(crate) fn to_select(&mut self) {
        let Some(manager) = &self.ui.profiles.manager else {
            self.ui.quit = true;
            return;
        };
        let Some(mut lobby) = Lobby::new(manager, self.ui.profiles.selected_row) else {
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
                self.ui.overlay = GameOverlay::BrowserLink {
                    url: "https://github.com/stphung/quest/issues/new".into(),
                };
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
            KeyCode::Char('a' | 'A' | '!') => false,
            _ if selecting => {
                self.select_input(key.code);
                true
            }
            _ => false,
        }
    }

    fn select_input(&mut self, code: KeyCode) {
        let lobby = self.ui.profiles.lobby.as_mut().unwrap();
        lobby.warning.clear();
        lobby.notice.clear();
        let index = lobby.select.selected_index;
        let create = matches!(code, KeyCode::Char('n' | 'N'))
            || code == KeyCode::Enter && index == lobby.heroes.len();
        if create && lobby.can_create() {
            let mut page = CharacterCreationScreen::new();
            page.has_existing_characters = !lobby.heroes.is_empty();
            lobby.page = Page::Create(page);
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
                let stem = hero.filename.trim_end_matches(".json").to_lowercase();
                if command == SelectInput::Delete {
                    if stem == "loom"
                        || character::name_validation::RESERVED_NAMES.contains(&stem.as_str())
                    {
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
                    self.ui.profiles.selected_row = index;
                    self.ui.profiles.lobby = None;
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
        let submitting = code == KeyCode::Enter;
        let name_taken = |name: &str| {
            // A failed header parse must never make an existing file writable
            // through character creation. Account JSON shares this directory.
            let stem = character::manager::sanitize_name(name);
            stem == "loom"
                || quest::core::paths::get_quest_dir()
                    .is_ok_and(|p| p.join(format!("{stem}.json")).exists())
        };
        lobby.warning.clear();
        match &mut lobby.page {
            Page::Create(page) => {
                if submitting && name_taken(&page.get_name()) {
                    page.validation_error =
                        Some("Choose a different name. This save already exists.".into());
                    return;
                }
                match process_creation_input(
                    page,
                    editing!(code, CreationInput),
                    manager,
                    !lobby.heroes.is_empty(),
                ) {
                    CreationResult::Quit if lobby.first_launch => {
                        self.ui.quit = true;
                        return;
                    }
                    CreationResult::Created | CreationResult::Cancelled | CreationResult::Quit => {}
                    _ => return,
                }
            }
            Page::Rename(page) => {
                let hero = &lobby.heroes[index];
                if submitting
                    && name_taken(&page.get_name())
                    && character::manager::sanitize_name(&page.get_name())
                        != character::manager::sanitize_name(&hero.character_name)
                {
                    page.validation_error =
                        Some("Choose a different name. This save already exists.".into());
                    return;
                }
                match process_rename_input(page, editing!(code, RenameInput), manager, hero) {
                    RenameResult::Renamed | RenameResult::Cancelled => (),
                    _ => return,
                }
            }
            Page::Delete(page) => {
                let hero = &lobby.heroes[index];
                match process_delete_input(page, editing!(code, DeleteInput), manager, hero) {
                    DeleteResult::Deleted | DeleteResult::Cancelled => (),
                    DeleteResult::DeleteFailed(e) => {
                        lobby.warning = e;
                        return;
                    }
                    DeleteResult::Continue if submitting => {
                        lobby.warning =
                            "Enter the hero’s name exactly, including capital letters.".into();
                        return;
                    }
                    _ => return,
                }
            }
            _ => return,
        };
        // New and Delete reset selection in the terminal. Rename preserves it.
        let row = if matches!(&lobby.page, Page::Rename(_)) {
            index
        } else {
            0
        };
        if let Some(fresh) = Lobby::new(manager, row) {
            *lobby = fresh;
        }
    }
}

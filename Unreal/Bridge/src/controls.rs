//! In-memory adaptation of Quest's screens. The original input handlers decide
//! what a key means, including inside a challenge or a prestige confirmation.
use super::{cli_save, failure, figures::Figures, profiles::Profiles, Session};
use quest::{
    achievements, challenges,
    character::manager::CharacterManager,
    core::{
        self,
        clock::{self, UtcTime},
    },
    deep::DeepUiState,
    enhancement, haven,
    input::{self, GameOverlay, HavenUiState, InputResult, SoulforgeUiState},
    loom::{self, LoomUiState},
    main_helpers::{
        self,
        achievements::{clear_synced_achievements, track_input_achievements},
        game_context::GameContext,
        messages::open_next_message,
        offline::{apply_offline_xp, TimeAsleep},
        persistence::{extract_save_event, save_files},
    },
    ratatui::{
        backend::TestBackend,
        crossterm::event::{KeyCode, KeyEvent, KeyModifiers},
        style::Color,
        Terminal,
    },
    stormglass::types::{ChronoSurgeState, ChronoSurgeSummary, ExchangeUiState},
    ui,
    utils::debug_menu::DebugMenu,
    ActiveMinigame, GameState, TickResult,
};
use serde_json::{json, Value};
use std::{
    collections::VecDeque,
    path::Path,
    time::{Duration, Instant},
};

include!(concat!(env!("OUT_DIR"), "/load.rs"));

pub struct Screens {
    pub overlay: GameOverlay,
    queue: VecDeque<GameOverlay>,
    pub(super) haven: HavenUiState,
    pub(super) forge: SoulforgeUiState,
    pub(super) market: ExchangeUiState,
    pub(super) deep: DeepUiState,
    pub(super) loom: LoomUiState,
    debug: DebugMenu,
    pub(super) surge: Option<ChronoSurgeState>,
    pub(super) summary: Option<ChronoSurgeSummary>,
    pub(crate) profiles: Profiles,
    time_asleep: TimeAsleep,
    last_autosave: Instant,
    last_written: Option<(Instant, String)>,
    // The latest attempt, while progress is still only in memory.
    save_failed: Option<Instant>,
    pub(super) resumed: bool,
    pub(super) receipt: Option<super::receipt::Receipt>,
    pub quit: bool,
}
const RETRY_SAVE: Duration = Duration::from_secs(5);
const UNSAVED: &str =
    "Could not save. Trying again every few seconds. Check free space and permissions before you leave.";
impl Screens {
    pub fn new() -> Self {
        Self {
            overlay: GameOverlay::None,
            queue: VecDeque::new(),
            haven: HavenUiState::new(),
            forge: SoulforgeUiState::new(),
            market: ExchangeUiState::new(),
            deep: DeepUiState::new(),
            loom: LoomUiState::new(),
            debug: DebugMenu::new(),
            surge: None,
            summary: None,
            profiles: Profiles::default(),
            time_asleep: TimeAsleep::default(),
            last_autosave: Instant::now(),
            last_written: None,
            save_failed: None,
            resumed: false,
            receipt: None,
            quit: false,
        }
    }
    // This is a display clock only. It never changes Quest's save cadence
    // or the timestamp used to work out time away from the game.
    pub fn save_badge(&self) -> (&str, bool) {
        if !self.profiles.save_warning.is_empty() {
            return ("", false);
        }
        match &self.last_written {
            Some((at, text)) => (text, at.elapsed() < Duration::from_secs(1)),
            None => ("", false),
        }
    }
    #[cfg(any(test, feature = "playtest"))]
    pub(super) fn next_overlay(&mut self) -> GameOverlay {
        self.queue.pop_front().unwrap_or(GameOverlay::None)
    }
    pub fn blocking(&self) -> bool {
        self.profiles.lobby.is_some()
            || matches!(
                self.overlay,
                GameOverlay::LeviathanEncounter { .. } | GameOverlay::LeviathanCatchMiss { .. }
            )
    }
}

/// Why this folder must not be opened. Tests and tools use a copy in another
/// place. Only the play command may open the heroes saved beside the project.
fn refusal(dir: &Path, personal: bool) -> Option<&'static str> {
    if !dir.ends_with("Saved/QuestProfiles") {
        return Some("QUEST_DIR must end in Saved/QuestProfiles.");
    }
    // The folder may not exist yet, or be a link to the real one.
    let beside_project = |dir: &Path| {
        let root = dir.ancestors().nth(2);
        root.is_some_and(|root| root.join("Quest.uproject").exists())
    };
    let real = dir.canonicalize().is_ok_and(|real| beside_project(&real));
    ((real || beside_project(dir)) && !personal).then_some(
        "Refused to open personal saves. Use ./Unreal/play.sh to play, and a copy to test.",
    )
}

#[test]
fn only_the_play_command_opens_personal_saves() {
    let root = std::env::temp_dir().join(format!("quest-refusal-{}", std::process::id()));
    let saves = root.join("game/Saved/QuestProfiles");
    std::fs::create_dir_all(root.join("game")).unwrap();
    assert!(refusal(&root, true).is_some());
    assert!(refusal(&saves, false).is_none());
    std::fs::write(root.join("game/Quest.uproject"), "").unwrap();
    // Before the first save, once it exists, and through a link from a copy.
    assert!(refusal(&saves, false).is_some());
    std::fs::create_dir_all(&saves).unwrap();
    assert!(refusal(&saves, false).is_some());
    let copy = root.join("copy/Saved/QuestProfiles");
    std::fs::create_dir_all(copy.parent().unwrap()).unwrap();
    crate::disk::symlink(&saves, &copy).unwrap();
    assert!(refusal(&copy, false).is_some());
    assert!(refusal(&saves, true).is_none());
    std::fs::remove_dir_all(&root).unwrap();
}

impl Session {
    fn skip_surge(&mut self) {
        let Some(mut surge) = self.ui.surge.take() else {
            return;
        };
        let (summary, _) = main_helpers::chrono_surge::finish_chrono_surge(
            &mut surge,
            &mut self.state,
            &mut self.tick,
            &mut self.haven,
            &mut self.enhancement,
            &mut self.deep,
            &mut self.achievements,
            &mut self.loom,
            false,
        );
        self.state.chrono_surge_active = false;
        self.ui.summary = Some(summary);
        self.save();
    }
    pub fn resume(&mut self) -> Option<()> {
        // Only play.sh opts into a separate profile. Editor captures stay ephemeral.
        if std::env::var("QUEST_UNREAL_SAVE").as_deref() != Ok("1") {
            return Some(());
        }
        let dir = std::env::var("QUEST_DIR").ok()?;
        let personal = std::env::var("QUEST_PERSONAL_SAVE").as_deref() == Ok("1");
        if let Some(reason) = refusal(Path::new(&dir), personal) {
            failure::set(reason);
            return None;
        }
        if std::env::var("QUEST_UNREAL_ROSTER").as_deref() == Ok("1") {
            return self.start_roster(std::path::Path::new(&dir));
        }
        let root = std::path::Path::new(&dir);
        cli_save::prepare_root(root, &cli_save::configured_source()).ok()?;
        self.ui.profiles.files = Some(cli_save::Writable::open(root).ok()?);
        self.ui.profiles.figures = Figures::load(root);
        let manager = CharacterManager::new().ok()?;
        self.load_account();
        self.ui.profiles.manager = Some(manager.clone());
        if let Some(profile) = manager
            .list_characters()
            .ok()?
            .into_iter()
            .find(|p| p.character_name == self.state.character_name)
        {
            self.open_profile(&profile.filename)?;
        } else {
            let filename = quest::character::manager::sanitize_name(&self.state.character_name);
            if std::path::Path::new(&dir)
                .join(format!("{filename}.json"))
                .exists()
            {
                return None;
            }
        }
        self.save();
        self.ui.profiles.save_warning.is_empty().then_some(())
    }

    // The included binary wraps owned values in &mut. Here they are
    // already fields borrowed from the running session.
    #[allow(clippy::needless_borrow)]
    pub(crate) fn open_profile(&mut self, file: &str) -> Option<()> {
        let (loaded, offline_report) = load_character_for_game(
            self.ui.profiles.manager.as_ref()?,
            file,
            &mut self.enhancement,
            &mut self.achievements,
            &mut self.haven,
            &mut self.deep,
        )?;
        let mut state = *loaded;
        let mut deep_state = &mut self.deep;
        let mut global_achievements = &mut self.achievements;
        let mut loom_state = &mut self.loom;
        include!(concat!(env!("OUT_DIR"), "/resume.rs"));
        self.state = state;
        self.ui.time_asleep = TimeAsleep::default();
        self.ui.last_autosave = Instant::now();
        if let Some(report) = offline_report {
            self.ui.overlay = GameOverlay::OfflineWelcome { report };
        }
        Some(())
    }
    // Like the terminal, check wall time independently of the monotonic
    // gameplay timer. Never advance a preview or a stale hero in the lobby.
    pub(super) fn resume_from_sleep(&mut self) -> bool {
        let welcome_can_open = !matches!(self.ui.overlay, GameOverlay::OfflineWelcome { .. });
        self.credit_sleep(welcome_can_open)
    }

    fn credit_sleep(&mut self, welcome_can_open: bool) -> bool {
        if self.ui.profiles.manager.is_none() || self.ui.profiles.lobby.is_some() {
            return false;
        }
        let now = clock::now_secs();
        self.ui.time_asleep.notice(&mut self.state, now);
        if !welcome_can_open || !self.ui.time_asleep.hand_over(&mut self.state, now) {
            return false;
        }
        if let Some(report) = apply_offline_xp(&mut self.state, &self.haven, &mut self.achievements)
        {
            let welcome = GameOverlay::OfflineWelcome { report };
            if main_helpers::scene::is_realtime_minigame(&self.state) {
                self.ui.queue.push_back(welcome);
            } else {
                self.ui.overlay = welcome;
            }
        }
        self.ui.last_autosave = Instant::now();
        self.ui.resumed = true;
        self.save();
        true
    }

    // This runs even while the encounter overlay stops combat. Milestone
    // saves stamp their own on-disk time without moving this periodic clock.
    pub(super) fn autosave_if_due(&mut self, now: Instant) {
        if self.ui.profiles.manager.is_some()
            && self.ui.profiles.lobby.is_none()
            && now.duration_since(self.ui.last_autosave)
                >= Duration::from_secs(core::constants::AUTOSAVE_INTERVAL_SECONDS)
        {
            self.state.last_save_time = clock::now_secs();
            self.ui.last_autosave = now;
            self.save();
        } else if self
            .ui
            .save_failed
            .is_some_and(|at| now.duration_since(at) >= RETRY_SAVE)
        {
            self.save();
        }
    }

    /// A failed save stays on screen and is tried again until one succeeds.
    /// `change` refuses an account that anyone else has saved since, so trying
    /// again can never replace newer progress.
    pub fn save(&mut self) {
        #[cfg(any(test, feature = "playtest"))]
        if self.holds_save() {
            return;
        }
        if self.ui.profiles.lobby.is_some() {
            return;
        }
        let Some(files) = self.ui.profiles.files.as_mut() else {
            return;
        };
        // A backwards playtest jump can undo discovery. Stage the earlier
        // state in the same transaction so a restart cannot revive old files.
        #[cfg(any(test, feature = "playtest"))]
        let rewind = self.debug.enabled();
        #[cfg(not(any(test, feature = "playtest")))]
        let rewind = false;
        let stem = quest::character::manager::sanitize_name(&self.state.character_name);
        let mut outputs = vec![format!("{stem}.json"), "achievements.json".into()];
        for (discovered, file) in [
            (self.haven.discovered, "haven.json"),
            (self.enhancement.discovered, "enhancement.json"),
            (self.deep.persistent.discovered, "deep.json"),
            (self.loom.persistent.discovered, "loom.json"),
        ] {
            if discovered || rewind {
                outputs.push(file.into());
            }
        }
        match files.change(None, &outputs, |manager| {
            if !save_files(
                manager,
                &self.state,
                &self.achievements,
                &self.haven,
                &self.enhancement,
                &self.deep,
                &self.loom,
            ) {
                return false;
            }
            #[cfg(any(test, feature = "playtest"))]
            if rewind {
                // The stock writer skips undiscovered systems. As above,
                // change() checks that every expected output was written.
                if !self.haven.discovered {
                    quest::haven::save_haven(&self.haven).ok();
                }
                if !self.enhancement.discovered {
                    quest::enhancement::save_enhancement(&self.enhancement).ok();
                }
                if !self.deep.persistent.discovered {
                    quest::deep::save_deep(&self.deep).ok();
                }
                if !self.loom.persistent.discovered {
                    quest::loom::save_loom(&self.loom).ok();
                }
            }
            true
        }) {
            Ok(true) => {
                self.ui.save_failed = None;
                self.ui.profiles.save_warning.clear();
                self.ui.last_written = Some((Instant::now(), UtcTime::now().format_local("%H:%M")));
            }
            Ok(false) | Err(_) => {
                self.ui.save_failed = Some(Instant::now());
                self.ui.profiles.save_warning = files.lost().unwrap_or_else(|| UNSAVED.into());
            }
        }
    }
    fn context(&mut self) -> GameContext<'_> {
        let s = &mut self.ui;
        GameContext {
            state: &mut self.state,
            haven: &mut self.haven,
            haven_ui: &mut s.haven,
            soulforge_ui: &mut s.forge,
            exchange_ui: &mut s.market,
            deep_state: &mut self.deep,
            deep_ui: &mut s.deep,
            enhancement: &mut self.enhancement,
            overlay: &mut s.overlay,
            debug_menu: &mut s.debug,
            debug_mode: false,
            achievements: &mut self.achievements,
            loom_state: &mut self.loom,
            loom_ui: &mut s.loom,
        }
    }
    pub(super) fn save_for_exit(&mut self) {
        // A paid Surge has unsimulated ticks. Finish them with Quest's skip.
        // Both the skip and the wake paths already save their own changes.
        let surge = self.ui.surge.is_some();
        if surge {
            self.skip_surge();
        }
        // Quit can bypass a welcome still on screen. Credit any further
        // time asleep before the final save stamps away that interval.
        if !self.credit_sleep(true) && !surge {
            self.save();
        }
    }

    pub fn input(&mut self, key: &str) {
        // Only the game's explicit Quit confirmation sends this. It must
        // save even if a new award is waiting for a key underneath the menu.
        if key == "Quit" {
            self.save_for_exit();
            self.ui.quit =
                self.ui.profiles.lobby.is_some() || self.ui.profiles.save_warning.is_empty();
            return;
        }
        #[cfg(any(test, feature = "playtest"))]
        if self.debug_input(key) {
            return;
        }
        if let Some(request) = key.strip_prefix("QuestPick:") {
            return self.pick(request);
        }
        if self.ui.summary.take().is_some() {
            return;
        }
        if self.ui.surge.is_some() {
            if key == "Escape" {
                self.skip_surge();
            }
            return;
        }
        if self.accounts_input(key) {
            return;
        }
        let code = match key {
            "Escape" => KeyCode::Esc,
            "Enter" => KeyCode::Enter,
            "Up" => KeyCode::Up,
            "Down" => KeyCode::Down,
            "Left" => KeyCode::Left,
            "Right" => KeyCode::Right,
            "BackSpace" => KeyCode::Backspace,
            "SpaceBar" => KeyCode::Char(' '),
            "Tab" => KeyCode::Tab,
            "PageUp" => KeyCode::PageUp,
            "PageDown" => KeyCode::PageDown,
            "Home" => KeyCode::Home,
            "End" => KeyCode::End,
            "Delete" => KeyCode::Delete,
            "Hyphen" => KeyCode::Char('-'),
            "Equals" => KeyCode::Char('='),
            "Slash" => KeyCode::Char('/'),
            "Period" => KeyCode::Char('.'),
            "Comma" => KeyCode::Char(','),
            "BackTab" => KeyCode::BackTab,
            s if s.starts_with("Text:") => {
                let Some(c) = s[5..].chars().next() else {
                    return;
                };
                KeyCode::Char(c)
            }
            s if s.len() == 1 => KeyCode::Char(s.chars().next().unwrap().to_ascii_lowercase()),
            _ => return,
        };
        // Escape backs out one level. Quest cancels a demolition on any
        // non-D key, but its Escape also closes the graph.
        let code = if code == KeyCode::Esc
            && matches!(self.ui.overlay, GameOverlay::None)
            && self.ui.loom.open
            && self.ui.loom.demolish_pending
            && self.ui.loom.build.is_none()
        {
            KeyCode::Char(' ')
        } else {
            code
        };
        let event = KeyEvent::new(code, KeyModifiers::NONE);
        if self.profile_input(event) {
            return;
        }
        // Recheck disabled actions here. A queued click can arrive after
        // a title was cleared or the Loom spent a source buffer.
        match &self.ui.overlay {
            GameOverlay::Achievements { title_browser, .. }
                if title_browser.showing
                    && code == KeyCode::Backspace
                    && self.achievements.selected_title.is_none() =>
            {
                return
            }
            GameOverlay::None
                if self.ui.loom.open
                    && code == KeyCode::Enter
                    && !super::loom_view::can_advance(&self.loom, &self.ui.loom) =>
            {
                return
            }
            _ => (),
        }
        let prestige = self.state.prestige_rank;
        let fishing = self.state.fishing.rank;
        let pending = super::receipt::Pending::before(&self.state);
        let result = input::handle_game_input(event, &mut self.context());
        // Observe the actual settlement before Quest consumes its win marker
        // for achievements. A cooldown press never closes a challenge.
        if let Some(claim) = pending.and_then(|p| p.settled(&self.state)) {
            self.ui.receipt = Some(claim);
        }
        track_input_achievements(&mut self.state, &mut self.achievements, prestige, fishing);
        if self.state.prestige_rank != prestige {
            self.state.recalculate_prestige_bonuses();
            self.state
                .recalculate_derived_stats(&self.enhancement.levels);
        }
        if let Some(surge) =
            main_helpers::input_routing::dispatch_chrono_surge(&result, &mut self.state)
        {
            self.ui.surge = Some(surge);
            self.state.chrono_surge_active = true;
        }
        match result {
            InputResult::QuitToSelect => {
                self.save();
                // The roster would drop the hero, and with it everything unsaved.
                if self.ui.profiles.save_warning == UNSAVED {
                    self.ui.overlay = GameOverlay::None;
                    return;
                }
                if std::env::var("QUEST_UNREAL_ROSTER").as_deref() == Ok("1") {
                    self.to_select();
                } else {
                    self.ui.quit = true;
                }
            }
            InputResult::NeedsSave if self.ui.profiles.lobby.is_some() => {
                // Only update the title. A previous hero or debug run may
                // still have unsaved achievements in memory.
                if let Some(files) = self.ui.profiles.files.as_mut() {
                    match files.save_selected_title(self.achievements.selected_title) {
                        Ok(true) => (),
                        Ok(false) => {
                            self.protect_roster("Could not save the selected title.".into())
                        }
                        Err(reason) => self.protect_roster(reason),
                    }
                }
            }
            InputResult::NeedsSave | InputResult::NeedsSaveAll => self.save(),
            InputResult::NeedsSaveWithEvent(_) | InputResult::NeedsSaveAllWithEvent(_) => {
                self.save();
            }
            _ => (),
        }
    }
    pub fn realtime(&mut self, ms: u64) {
        match self.state.active_minigame.as_mut() {
            Some(ActiveMinigame::FlappyBird(game)) => {
                challenges::flappy::logic::tick_flappy_bird(game, ms);
            }
            Some(ActiveMinigame::Snake(game)) => {
                challenges::snake::logic::tick_snake(game, ms);
            }
            Some(ActiveMinigame::RunicShift(game)) => {
                challenges::runic_shift::logic::tick_runic_shift(game, ms);
            }
            Some(ActiveMinigame::Jezzball(game)) => {
                challenges::jezzball::logic::tick_jezzball(game, ms);
            }
            _ => {}
        }
    }
    pub fn advance_surge(&mut self) -> bool {
        let Some(surge) = self.ui.surge.as_mut() else {
            return false;
        };
        let batch = main_helpers::chrono_surge::run_chrono_surge_batch(
            surge,
            &mut self.state,
            &mut self.tick,
            &mut self.haven,
            &mut self.enhancement,
            &mut self.deep,
            &mut self.achievements,
            &mut self.loom,
            false,
        );
        if let Some((summary, _)) = batch.completed {
            self.ui.surge = None;
            self.state.chrono_surge_active = false;
            self.ui.summary = Some(summary);
            self.save();
        } else if batch.needs_save {
            self.save()
        }
        true
    }
    #[allow(clippy::needless_borrow)]
    pub fn finish_tick(&mut self, tick_result: &mut TickResult) {
        let mut tick_flags =
            quest::tick_events::apply_tick_events(&mut self.state, &tick_result.events);
        // Keep the signal for the finale, even if a terminal preview enabled
        // Act II. The terminal's discovery prompt would offer a launch burn.
        tick_flags.vessel_signal_discovered = false;
        self.state.ticker.viewport_width = 120;
        self.state.ticker.tick();
        let state = &self.state;
        let mut pending_overlays = &mut self.ui.queue;
        let deep_ui = &self.ui.deep;
        let haven_ui = &self.ui.haven;
        let soulforge_ui = &self.ui.forge;
        let exchange_ui = &self.ui.market;
        let loom_ui = &self.ui.loom;
        let mut overlay = &mut self.ui.overlay;
        // Move owned events back out after using the terminal's overlay ordering.
        let milestone = extract_save_event(&tick_result.events).is_some();
        let events = std::mem::take(&mut tick_result.events);
        let save = milestone
            || tick_result.achievements_changed
            || tick_result.haven_changed
            || tick_result.enhancement_changed
            || tick_result.deep_changed
            || tick_result.loom_changed
            || tick_result.god_items_changed;
        let result = std::mem::take(tick_result);
        tick_result.events = events;
        let tick_result = result;
        include!(concat!(env!("OUT_DIR"), "/queue.rs"));
        if save {
            self.save()
        }
    }
    #[allow(clippy::needless_borrow)]
    pub fn forge_tick(&mut self) {
        if !self.ui.forge.open {
            return;
        }
        let mut soulforge_ui = &mut self.ui.forge;
        let mut state = &mut self.state;
        let mut enhancement = &mut self.enhancement;
        let mut global_achievements = &mut self.achievements;
        let mut needs_save = false;
        include!(concat!(env!("OUT_DIR"), "/forge.rs"));
        if needs_save {
            self.save();
        }
    }
    pub fn has_panel(&self) -> bool {
        self.ui.profiles.lobby.is_some() || self.has_game_panel()
    }
    pub(crate) fn has_game_panel(&self) -> bool {
        let s = &self.ui;
        !matches!(s.overlay, GameOverlay::None)
            || s.haven.showing
            || s.forge.open
            || s.deep.open
            || s.market.open
            || s.loom.open
            || self.state.challenge_menu.is_open
            || self.state.active_minigame.is_some()
            || s.surge.is_some()
            || s.summary.is_some()
    }
    /// The challenge menu or the active board.
    pub(crate) fn board(&self) -> Option<Value> {
        let bonus = self.haven.fishing_rank_bonus();
        super::boards::view(&self.state, quest::fishing::get_max_fishing_rank(bonus))
    }

    pub fn panel(&mut self) -> Value {
        if !self.has_game_panel() {
            if let Some(view) = self.accounts_view() {
                return json!({"accounts": view});
            }
            return self
                .ui
                .profiles
                .lobby
                .as_ref()
                .map_or(Value::Null, |l| json!({"lobby":l.view(self)}));
        }
        if let Some(data) = super::achievements_view::view(self) {
            return json!({"achievements": data});
        }
        input::check_sigil_animation_timeout(&mut self.ui.market);
        // Keep Quest's priority for modal decisions. A challenge without
        // another overlay goes directly to the native board, even in real time.
        let overlay = &self.ui;
        let live_notice = main_helpers::scene::is_realtime_minigame(&self.state)
            && matches!(
                overlay.overlay,
                GameOverlay::AchievementUnlocked { .. }
                    | GameOverlay::OfflineWelcome { .. }
                    | GameOverlay::HavenDiscovery
                    | GameOverlay::SoulforgeDiscovery
                    | GameOverlay::StormglassDiscovery
                    | GameOverlay::DeepDiscovery
                    | GameOverlay::LoomDiscovery
                    | GameOverlay::FractureRegionUnlock { .. }
                    | GameOverlay::PatternMilestoneUnlock { .. }
                    | GameOverlay::LeviathanEncounter { .. }
                    | GameOverlay::LeviathanCatchMiss { .. }
            );
        if (matches!(overlay.overlay, GameOverlay::None) || live_notice)
            && !overlay.haven.showing
            && !overlay.forge.open
            && !overlay.market.open
            && !overlay.deep.open
            && !overlay.loom.open
            && overlay.surge.is_none()
            && overlay.summary.is_none()
        {
            if let Some(mut view) = self.board() {
                if !live_notice {
                    return json!({"board":view});
                }
                // Quest's timed rounds continue behind notices, including
                // while they consume input. Preserve the camera, board and
                // prompt until the original handler accepts a dismissal.
                // When physics has stopped there is room for the full card.
                if view["waiting"] == false && view["forfeit"] == false && view["outcome"] == "" {
                    if let Some(alert) = super::decision_view::view(self) {
                        view["alert"] = alert;
                        return json!({"board":view});
                    }
                }
            }
        }
        let (width, height) = (120, 40);
        let mut terminal = Terminal::new(TestBackend::new(width, height)).unwrap();
        let surge = self.ui.surge.take();
        let summary = self.ui.summary.take();
        terminal
            .draw(|frame| {
                let layout = ui::responsive::LayoutContext::from_frame(frame);
                let extras = main_helpers::game_context::OverlayExtras {
                    last_save_instant: None,
                    last_save_time: None,
                    last_commit_instant: None,
                    last_commit_time: None,
                    last_push_instant: None,
                    last_push_time: None,
                    has_history_repo: false,
                    has_cloud_config: false,
                    vault_needs_attention: false,
                    chrono_surge: surge.as_ref(),
                    chrono_summary: summary.as_ref(),
                    layout_ctx: &layout,
                };
                main_helpers::overlay::draw_game_overlays(frame, &mut self.context(), &extras);
            })
            .unwrap();
        self.ui.surge = surge;
        self.ui.summary = summary;
        let buffer = terminal.backend().buffer();
        let mut runs = vec![];
        let mut bounds = [width, height, 0u16, 0u16];
        fn rgb(c: Color, default: u32) -> u32 {
            if c == Color::Reset {
                return default;
            }
            if default != 0 {
                match c {
                    Color::DarkGray => return 0x90a1af,
                    Color::Yellow => return 0xffcf75,
                    Color::Red => return 0xf87663,
                    Color::Green => return 0x63d9ad,
                    Color::Magenta => return 0xd2a1ff,
                    Color::Blue => return 0x75baff,
                    Color::Cyan => return 0x57ddf3,
                    _ => (),
                }
            }
            let (r, g, b) = if let Color::Rgb(r, g, b) = c {
                (r, g, b)
            } else {
                quest::enemy_sprites::ansi_to_rgb(c)
            };
            u32::from_be_bytes([0, r, g, b])
        }
        for y in 0..height {
            let mut x = 0u16;
            while x < width {
                let c = &buffer[(x, y)];
                let mut text = String::new();
                let start = x;
                while x < width && buffer[(x, y)].fg == c.fg && buffer[(x, y)].bg == c.bg {
                    let sym = buffer[(x, y)].symbol();
                    text.push(panel_glyph(sym));
                    x += 1;
                }
                // The terminal draws a separate desktop save/time indicator.
                if y == 0
                    && start >= 108
                    && self.state.active_minigame.is_none()
                    && !matches!(self.ui.overlay, GameOverlay::Achievements { .. })
                {
                    continue;
                }
                if !text.trim().is_empty() || !matches!(c.bg, Color::Reset | Color::Black) {
                    let l = if c.bg == Color::Reset {
                        text.len() - text.trim_start().len()
                    } else {
                        0
                    } as u16;
                    let r = if c.bg == Color::Reset {
                        text.len() - text.trim_end().len()
                    } else {
                        0
                    } as u16;
                    bounds[0] = bounds[0].min(start + l);
                    bounds[1] = bounds[1].min(y);
                    bounds[2] = bounds[2].max(x - r);
                    bounds[3] = bounds[3].max(y + 1);
                    runs.push(json!([
                        start,
                        y,
                        x - start,
                        rgb(c.fg, 0xe4edf5),
                        rgb(c.bg, 0),
                        text
                    ]));
                }
            }
        }
        let mut panel = json!({"bounds":bounds,"runs":runs});
        // Let the original overlay refresh its graph once before reading it.
        // Keep the entire original panel available under higher-priority modals.
        if self.ui.loom.open
            && matches!(self.ui.overlay, GameOverlay::None)
            && self.ui.surge.is_none()
            && self.ui.summary.is_none()
        {
            if let Some(view) =
                super::loom_view::view(&self.loom, &self.ui.loom, self.state.prestige_rank, height)
            {
                panel["loom"] = view;
            }
        }
        if matches!(self.ui.overlay, GameOverlay::None)
            || self.ui.surge.is_some()
            || self.ui.summary.is_some()
        {
            if let Some(v) = super::exchange_view::view(
                &self.state,
                &self.ui.market,
                self.ui.surge.as_ref(),
                self.ui.summary.as_ref(),
            ) {
                panel["exchange"] = v;
            }
        }
        if matches!(self.ui.overlay, GameOverlay::None)
            && !self.ui.loom.open
            && self.ui.surge.is_none()
            && self.ui.summary.is_none()
        {
            if let Some(mut data) = super::deep_view::view(&self.deep, &self.ui.deep) {
                data["world"]["chronicle"] =
                    super::deep_view::chronicle(&self.deep, &self.achievements);
                panel["deep"] = data;
            }
        }
        if self.ui.surge.is_none() && self.ui.summary.is_none() {
            if let Some(view) = super::haven_view::view(
                &self.state,
                &self.haven,
                &self.ui.haven,
                &self.achievements,
                &self.enhancement,
                &self.ui.overlay,
            ) {
                panel["haven"] = view;
            }
            if let Some(view) = super::forge_view::view(
                &self.ui.forge,
                &self.enhancement,
                self.state.prestige_rank,
                &self.ui.overlay,
            ) {
                panel["forge"] = view;
            }
            if let Some(v) = super::decision_view::view(self) {
                panel["decision"] = v;
            }
        }
        panel
    }
}

// Map a terminal cell without collapsing a wide glyph's second column.
fn panel_glyph(symbol: &str) -> char {
    let c = symbol.chars().next().unwrap_or(' ');
    if challenges::rune::RUNE_SYMBOLS.contains(&c) {
        return '✧';
    }
    match c {
        '🧙' => '@',
        '✅' => 'O',
        '🟥' => 'X',
        '📦' => '$',
        '⭐' => '.',
        '⬜' => '#',
        '⬛' | '\u{fe0f}' | '\u{200d}' => ' ',
        '⚑' => 'F',
        '☠' => 'X',
        '⌛' | '⏳' => '⌛',
        '🎲' => '⚄',
        '💎' => '◆',
        '⊘' => '-',
        '🎣' => '~',
        '⚔' => '†',
        '🛡' => '♦',
        '⚡' => '↯',
        '∘' => '·',
        '⏸' => '=',
        '◷' => '◐',
        '✨' => '*',
        '⬡' => '◇',
        '\u{2654}'..='\u{265f}' => b"KQRBNPkqrbnp"[(c as usize) - 0x2654] as char,
        '✓' | '✔' => '+',
        '✗' | '✘' => 'x',
        '✦' | '★' => '*',
        '\u{2600}'..='\u{26ff}' | '\u{1f000}'.. => '*',
        _ => c,
    }
}

#[test]
fn resource_icons_do_not_consume_neighbouring_cells() {
    for (symbol, ch) in [
        ("💎", '◆'),
        ("⭐", '.'),
        ("🎣", '~'),
        ("⚔️", '†'),
        ("🛡️", '♦'),
        ("⬛", ' '),
    ] {
        assert_eq!(panel_glyph(symbol), ch);
    }
}

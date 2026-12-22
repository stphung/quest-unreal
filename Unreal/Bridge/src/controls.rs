//! In-memory adaptation of Quest's screens. The original input handlers decide
//! what a key means, including inside a challenge or a prestige confirmation.
use super::{profiles::Profiles, Session};
use quest::{
    achievements, challenges,
    character::manager::CharacterManager,
    chrono, core,
    deep::DeepUiState,
    enhancement, haven,
    input::{self, GameOverlay, HavenUiState, InputResult, SoulforgeUiState},
    loom::LoomUiState,
    main_helpers::{
        self,
        achievements::{log_synced_achievements, track_input_achievements},
        game_context::GameContext,
        offline::apply_offline_xp,
        persistence::save_files,
    },
    ratatui::{
        backend::TestBackend,
        crossterm::event::{KeyCode, KeyEvent, KeyModifiers},
        style::Color,
        Terminal,
    },
    stormglass::{
        self,
        types::{ChronoSurgeState, ChronoSurgeSummary, ExchangeUiState},
    },
    ui,
    utils::debug_menu::DebugMenu,
    ActiveMinigame, GameState, TickResult,
};
use serde_json::{json, Value};
use std::{
    collections::VecDeque,
    time::{Duration, Instant},
};

include!(concat!(env!("OUT_DIR"), "/load.rs"));
mod milestone {
    use quest::{core, history, zones, GameState};
    include!(concat!(env!("OUT_DIR"), "/milestone.rs"));
    pub(super) fn changed(result: &quest::TickResult, state: &GameState) -> bool {
        extract_save_event(&result.events, state).is_some()
    }
}

mod boards {
    use quest::{
        ratatui::{layout::Rect, Frame},
        ui::{responsive::LayoutContext, *},
        ActiveMinigame, GameState,
    };
    include!(concat!(env!("OUT_DIR"), "/boards.rs"));

    pub(super) fn render(
        frame: &mut Frame,
        game: &GameState,
        achievements: &quest::Achievements,
        layout: &LayoutContext,
    ) {
        draw_right_content(frame, frame.area(), game, achievements, layout);
    }
}

pub struct Screens {
    pub overlay: GameOverlay,
    queue: VecDeque<GameOverlay>,
    haven: HavenUiState,
    forge: SoulforgeUiState,
    market: ExchangeUiState,
    deep: DeepUiState,
    pub(super) loom: LoomUiState,
    debug: DebugMenu,
    surge: Option<ChronoSurgeState>,
    summary: Option<ChronoSurgeSummary>,
    pub(crate) profiles: Profiles,
    last_autosave: Instant,
    pub(super) resumed: bool,
    pub quit: bool,
}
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
            last_autosave: Instant::now(),
            resumed: false,
            quit: false,
        }
    }
    pub fn blocking(&self) -> bool {
        self.profiles.lobby.is_some()
            || matches!(
                self.overlay,
                GameOverlay::LeviathanEncounter { .. } | GameOverlay::LeviathanCatchMiss { .. }
            )
    }
}

include!(concat!(env!("OUT_DIR"), "/tally.rs"));
impl Session {
    #[allow(clippy::needless_borrow)]
    fn skip_surge(&mut self) {
        let mut state = &mut self.state;
        let mut tick_counter = &mut self.tick;
        let mut haven = &mut self.haven;
        let mut enhancement = &mut self.enhancement;
        let mut deep_state = &mut self.deep;
        let mut global_achievements = &mut self.achievements;
        let mut loom_state = &mut self.loom;
        let debug_mode = false;
        let mut chrono_surge = self.ui.surge.take();
        let chrono_summary;
        include!(concat!(env!("OUT_DIR"), "/skip.rs"));
        self.ui.summary = chrono_summary;
        self.save();
    }
    pub fn resume(&mut self) -> Option<()> {
        // Only play.sh opts into a separate profile. Editor captures stay ephemeral.
        if std::env::var("QUEST_UNREAL_SAVE").as_deref() != Ok("1") {
            return Some(());
        }
        let dir = std::env::var("QUEST_DIR").ok()?;
        if !std::path::Path::new(&dir).ends_with("Saved/QuestProfiles") {
            return None;
        }
        let manager = CharacterManager::new().ok()?;
        self.load_account();
        self.ui.profiles.manager = Some(manager.clone());
        if std::env::var("QUEST_UNREAL_ROSTER").as_deref() == Ok("1") {
            self.to_select();
            return Some(());
        }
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
        Some(())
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
        self.ui.last_autosave = Instant::now();
        if let Some(report) = offline_report {
            self.ui.overlay = GameOverlay::OfflineWelcome { report };
        }
        Some(())
    }
    // Like the terminal, check wall time independently of the monotonic
    // gameplay timer. Never advance a preview or a stale hero in the lobby.
    pub(super) fn resume_from_sleep(&mut self) -> bool {
        if self.ui.profiles.manager.is_none()
            || self.ui.profiles.lobby.is_some()
            || matches!(self.ui.overlay, GameOverlay::OfflineWelcome { .. })
        {
            return false;
        }
        let elapsed_since_save = chrono::Utc::now().timestamp() - self.state.last_save_time;
        let suspended = include!(concat!(env!("OUT_DIR"), "/suspended.rs"));
        if !suspended {
            return false;
        }
        if let Some(report) = apply_offline_xp(&mut self.state, &self.haven) {
            self.ui.overlay = GameOverlay::OfflineWelcome { report };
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
            self.state.last_save_time = chrono::Utc::now().timestamp();
            self.ui.last_autosave = now;
            self.save();
        }
    }

    pub fn save(&mut self) {
        if self.ui.profiles.lobby.is_some() {
            return;
        }
        if let Some(manager) = &self.ui.profiles.manager {
            save_files(
                manager,
                &self.state,
                &self.achievements,
                &self.haven,
                &self.enhancement,
                &self.deep,
                &self.loom,
            );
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
    pub fn input(&mut self, key: &str) {
        if self.ui.summary.take().is_some() {
            return;
        }
        if self.ui.surge.is_some() {
            if key == "Escape" {
                self.skip_surge();
            }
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
        let event = KeyEvent::new(code, KeyModifiers::NONE);
        if self.profile_input(event) {
            return;
        }
        let prestige = self.state.prestige_rank;
        let fishing = self.state.fishing.rank;
        let result = input::handle_game_input(event, &mut self.context());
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
                if std::env::var("QUEST_UNREAL_ROSTER").as_deref() == Ok("1") {
                    self.to_select();
                } else {
                    self.ui.quit = true;
                }
            }
            InputResult::NeedsSave if self.ui.profiles.lobby.is_some() => {
                // A title can be selected before a character is loaded. The
                // account is live here, while any previous hero is stale.
                if self.ui.profiles.manager.is_some() {
                    if let Err(err) = achievements::save_achievements(&self.achievements) {
                        if let Some(lobby) = self.ui.profiles.lobby.as_mut() {
                            lobby.warning = format!("Cannot save title. {err}");
                        }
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
    pub fn finish_tick(&mut self, tick_result: &mut TickResult) {
        let tick_flags =
            quest::tick_events::apply_tick_events(&mut self.state, &tick_result.events);
        self.state.ticker.viewport_width = 120;
        self.state.ticker.tick();
        self.state
            .combat_state
            .visual_effects
            .retain_mut(|effect| effect.update(quest::TICK_INTERVAL_MS as f64 / 1000.));
        let pending_overlays = &mut self.ui.queue;
        let deep_ui = &self.ui.deep;
        let haven_ui = &self.ui.haven;
        let soulforge_ui = &self.ui.forge;
        let exchange_ui = &self.ui.market;
        let loom_ui = &self.ui.loom;
        let mut overlay = std::mem::replace(&mut self.ui.overlay, GameOverlay::None);
        // Move owned events back out after using the terminal's overlay ordering.
        let milestone = milestone::changed(tick_result, &self.state);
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
        self.ui.overlay = overlay;
        if save {
            self.save()
        }
    }
    #[allow(clippy::needless_borrow)]
    pub fn forge_tick(&mut self) {
        if !self.ui.forge.open {
            return;
        }
        let soulforge_ui = &mut self.ui.forge;
        let state = &mut self.state;
        let mut enhancement = &mut self.enhancement;
        let global_achievements = &mut self.achievements;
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
    pub fn panel(&mut self) -> Value {
        if !self.has_game_panel() {
            return self
                .ui
                .profiles
                .lobby
                .as_ref()
                .map_or(Value::Null, |l| json!({"lobby":l.view(&self.achievements)}));
        }
        input::check_sigil_animation_timeout(&mut self.ui.market);
        let board = self.state.active_minigame.as_ref();
        let (width, height) = match board {
            Some(
                ActiveMinigame::Rune(_)
                | ActiveMinigame::RunicLights(_)
                | ActiveMinigame::Gomoku(_)
                | ActiveMinigame::Morris(_)
                | ActiveMinigame::VaultWarden(_)
                | ActiveMinigame::Chess(_),
            ) => (96, 30),
            _ => (120, 40),
        };
        let mut terminal = Terminal::new(TestBackend::new(width, height)).unwrap();
        let surge = self.ui.surge.take();
        let summary = self.ui.summary.take();
        terminal
            .draw(|frame| {
                let layout = ui::responsive::LayoutContext::from_frame(frame);
                if self.state.challenge_menu.is_open || self.state.active_minigame.is_some() {
                    boards::render(frame, &self.state, &self.achievements, &layout);
                }
                let extras = main_helpers::game_context::OverlayExtras {
                    last_save_instant: None,
                    last_save_time: None,
                    last_commit_instant: None,
                    last_commit_time: None,
                    last_push_instant: None,
                    last_push_time: None,
                    has_history_repo: false,
                    has_cloud_config: false,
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
                    text.push(board_glyph(sym, self.state.active_minigame.as_ref()));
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
                    if matches!(
                        self.state.active_minigame,
                        Some(ActiveMinigame::Minesweeper(_))
                    ) {
                        text = text.replace("Click to begin", "Enter to begin");
                    }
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
        if let Some(ActiveMinigame::VaultWarden(game)) = &self.state.active_minigame {
            if game.game_result.is_none() {
                for (i, line) in [
                    "@  Hero",
                    "$  Crate",
                    ".  Goal",
                    "O  On goal",
                    "X  Trapped",
                    "#  Wall",
                ]
                .iter()
                .enumerate()
                {
                    runs.push(json!([
                        width - 24,
                        17 + i,
                        line.len(),
                        0xe4cf94u32,
                        0,
                        line
                    ]));
                }
            }
        }
        let mut panel = json!({"bounds":bounds,"runs":runs});
        if matches!(self.ui.overlay, GameOverlay::None)
            && !self.ui.haven.showing
            && !self.ui.forge.open
            && !self.ui.market.open
            && !self.ui.deep.open
            && !self.ui.loom.open
            && self.ui.surge.is_none()
            && self.ui.summary.is_none()
        {
            if let Some(view) = super::boards::view(&self.state) {
                panel["board"] = view;
            }
        }
        panel
    }
}

// The packaged mono face cannot display color emoji or runic Unicode.
// Map a *cell* including selectors, keeping the blank second cell already
// provided by ratatui. Never collapse symbols which convey puzzle state.
fn board_glyph(symbol: &str, game: Option<&ActiveMinigame>) -> char {
    let c = symbol.chars().next().unwrap_or(' ');
    if let Some(index) = challenges::rune::RUNE_SYMBOLS.iter().position(|v| *v == c) {
        return if game.is_none() {
            '✧'
        } else {
            (b'1' + index as u8) as char
        };
    }
    if matches!(game, Some(ActiveMinigame::RunicShift(_))) {
        use challenges::runic_shift::RuneColor;
        for color in RuneColor::ALL {
            if color.glyph().starts_with(c) {
                return match color {
                    RuneColor::Fire => 'F',
                    RuneColor::Water => 'W',
                    RuneColor::Earth => 'E',
                    RuneColor::Light => 'L',
                    RuneColor::Frost => 'I',
                    RuneColor::Arcane => 'A',
                };
            }
        }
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
fn puzzle_glyphs_remain_distinct() {
    use challenges::rune::{RuneDifficulty, RuneGame, RUNE_SYMBOLS};
    use challenges::runic_shift::{RuneColor, RunicShiftDifficulty, RunicShiftGame};
    use std::collections::HashSet;
    let rune = ActiveMinigame::Rune(RuneGame::new(RuneDifficulty::Novice));
    let digits: String = RUNE_SYMBOLS
        .iter()
        .map(|ch| board_glyph(&ch.to_string(), Some(&rune)))
        .collect();
    assert_eq!(digits, "12345678");
    let surge = ActiveMinigame::RunicShift(RunicShiftGame::new(RunicShiftDifficulty::Novice));
    let sigils: String = RuneColor::ALL
        .iter()
        .map(|r| board_glyph(r.glyph(), Some(&surge)))
        .collect();
    assert_eq!(sigils, "FWELIA");
    for set in [
        &['🧙', '✅', '🟥', '📦', '⭐', '⬜', '⬛'][..],
        &['⚑', '☠', '■', '·'],
    ] {
        let cells: HashSet<_> = set
            .iter()
            .map(|v| board_glyph(&v.to_string(), None))
            .collect();
        assert_eq!(cells.len(), set.len());
    }
}

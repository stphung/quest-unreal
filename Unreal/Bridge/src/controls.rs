//! In-memory adaptation of Quest's screens. The original input handlers decide
//! what a key means, including inside a challenge or a prestige confirmation.
use super::Session;
use quest::{
    achievements, challenges,
    character::manager::CharacterManager,
    chrono,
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

pub struct Screens {
    pub overlay: GameOverlay,
    queue: VecDeque<GameOverlay>,
    haven: HavenUiState,
    forge: SoulforgeUiState,
    market: ExchangeUiState,
    deep: DeepUiState,
    loom: LoomUiState,
    debug: DebugMenu,
    surge: Option<ChronoSurgeState>,
    summary: Option<ChronoSurgeSummary>,
    pub manager: Option<CharacterManager>,
    last_save: Instant,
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
            manager: None,
            last_save: Instant::now(),
            quit: false,
        }
    }
    pub fn blocking(&self) -> bool {
        matches!(
            self.overlay,
            GameOverlay::LeviathanEncounter { .. } | GameOverlay::LeviathanCatchMiss { .. }
        )
    }
}

impl Session {
    // The included binary wraps owned values in &mut. In this adapter
    // they are already fields borrowed from the running session.
    #[allow(clippy::needless_borrow)]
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
        self.haven = haven::load_haven();
        self.enhancement = enhancement::load_enhancement();
        self.deep = quest::deep::load_deep();
        self.loom = quest::loom::load_loom();
        self.achievements = achievements::load_achievements();
        if let Some(profile) = manager
            .list_characters()
            .ok()?
            .into_iter()
            .find(|p| p.character_name == self.state.character_name)
        {
            let (loaded, offline_report) = load_character_for_game(
                &manager,
                &profile.filename,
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
            if let Some(report) = offline_report {
                self.ui.overlay = GameOverlay::OfflineWelcome { report }
            }
        } else {
            let filename = quest::character::manager::sanitize_name(&self.state.character_name);
            if std::path::Path::new(&dir)
                .join(format!("{filename}.json"))
                .exists()
            {
                // A malformed character header may be absent from the listing.
                // Refuse to silently replace a saved profile with a fresh one.
                return None;
            }
        }
        self.ui.manager = Some(manager);
        self.save();
        Some(())
    }
    pub fn save(&mut self) {
        if let Some(manager) = &self.ui.manager {
            self.state.last_save_time = chrono::Utc::now().timestamp();
            save_files(
                manager,
                &self.state,
                &self.achievements,
                &self.haven,
                &self.enhancement,
                &self.deep,
                &self.loom,
            );
            self.ui.last_save = Instant::now();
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
            s if s.len() == 1 => KeyCode::Char(s.chars().next().unwrap().to_ascii_lowercase()),
            _ => return,
        };
        // Browser/updater, cloud and Time Vault are external terminal services.
        if !self.has_panel() && matches!(code, KeyCode::Char('w' | 't' | '!' | 'v')) {
            return;
        }
        let prestige = self.state.prestige_rank;
        let fishing = self.state.fishing.rank;
        let result =
            input::handle_game_input(KeyEvent::new(code, KeyModifiers::NONE), &mut self.context());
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
        if matches!(result, InputResult::QuitToSelect) {
            self.ui.quit = true;
        }
        if !matches!(result, InputResult::Continue) {
            self.save()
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
        if save
            || self.ui.last_save.elapsed()
                >= Duration::from_secs(quest::core::constants::AUTOSAVE_INTERVAL_SECONDS)
        {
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
            self.save()
        }
    }
    pub fn has_panel(&self) -> bool {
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
        if !self.has_panel() {
            return Value::Null;
        }
        input::check_sigil_animation_timeout(&mut self.ui.market);
        let mut terminal = Terminal::new(TestBackend::new(120, 40)).unwrap();
        let surge = self.ui.surge.take();
        let summary = self.ui.summary.take();
        terminal
            .draw(|frame| {
                let layout = ui::responsive::LayoutContext::from_frame(frame);
                if self.state.challenge_menu.is_open || self.state.active_minigame.is_some() {
                    ui::draw_ui_with_update(
                        frame,
                        &self.state,
                        None,
                        true,
                        false,
                        self.haven.discovered,
                        self.enhancement.discovered,
                        self.state.stormglass_discovered,
                        &self.deep,
                        self.loom.persistent.discovered,
                        &self.achievements,
                        &self.enhancement.levels,
                        &self.deep,
                    );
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
        let mut bounds = [120u16, 40, 0, 0];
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
        for y in 0..40u16 {
            let mut x = 0u16;
            while x < 120 {
                let c = &buffer[(x, y)];
                let mut text = String::new();
                let start = x;
                while x < 120 && buffer[(x, y)].fg == c.fg && buffer[(x, y)].bg == c.bg {
                    let sym = buffer[(x, y)].symbol();
                    // Slate's mono face has no color emoji. Keep the cell widths,
                    // including the separate continuation cell of wide glyphs.
                    if let Some(piece) = sym
                        .chars()
                        .next()
                        .filter(|c| ('\u{2654}'..='\u{265f}').contains(c))
                    {
                        text.push(b"KQRBNPkqrbnp"[(piece as usize) - 0x2654] as char);
                    } else if sym
                        .chars()
                        .any(|c| matches!(c as u32,0x2600..=0x26ff | 0x1f000..))
                    {
                        text.push('*');
                    } else {
                        text.extend(
                            sym.chars()
                                .filter(|c| !matches!(*c, '\u{fe0f}' | '\u{200d}')),
                        );
                    }
                    x += 1;
                }
                // The terminal draws a separate desktop save/time indicator.
                if y == 0
                    && start >= 108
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
        json!({"bounds":bounds,"runs":runs})
    }
}

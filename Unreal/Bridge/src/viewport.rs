//! Test-library-only keyboard recommendations for Unreal's isolated victory probe.
//!
//! A solver runs on a separate thread, with no Session, game RNG or input callback.
//! It receives a sanitized copy of the board when a real press has been handled
//! or when a requested wall-time wait expires. Only the viewport can act.
use quest::{challenges::ActiveMinigame as Game, input::GameOverlay};
use serde_json::{json, Value};
use std::{
    collections::VecDeque,
    env,
    panic::{catch_unwind, resume_unwind, AssertUnwindSafe},
    path::{Path, PathBuf},
    sync::mpsc::{channel, Receiver, Sender, TryRecvError},
    thread::{self, JoinHandle},
    time::{Duration, Instant},
};

const FPS: u64 = 30;
const DIRS: [(&str, isize, isize); 4] = [
    ("Up", -1, 0),
    ("Left", 0, -1),
    ("Down", 1, 0),
    ("Right", 0, 1),
];

#[derive(Clone, Copy)]
struct Player {
    kind: &'static str,
    tier: usize,
    play: fn(&mut Play),
}

// Reuse the original input players, including their difficulty selections.
// The stand-alone test harness (challenge creation, clock, claim) isn't linked.
macro_rules! match_test {
    ($test:ident, $name:literal, $kind:ident, $tier:literal, $achievement:ident, $player:expr) => {
        pub(super) fn $test() -> super::Player {
            super::Player {
                kind: stringify!($kind),
                tier: $tier,
                play: $player,
            }
        }
    };
}
#[path = "playtests/arcade.rs"]
mod arcade;
#[path = "playtests/chess.rs"]
mod chess;
#[path = "playtests/crystals.rs"]
mod crystals;
#[path = "playtests/five.rs"]
mod five;
#[path = "playtests/mill.rs"]
mod mill;
#[path = "playtests/puzzles.rs"]
mod puzzles;
#[path = "playtests/territory.rs"]
mod territory;

fn players() -> [Player; 14] {
    [
        arcade::skyward_gauntlet(),
        arcade::serpents_path(),
        arcade::containment_breach(),
        chess::hooded_challenger(),
        crystals::sigil_surge(),
        crystals::shard_fusion(),
        five::five_in_a_row(),
        mill::the_millkeeper(),
        puzzles::ancient_tablet(),
        puzzles::runic_lights(),
        puzzles::sigil_matrix(),
        puzzles::trap_detection(),
        puzzles::vault_warden(),
        territory::territory_control(),
    ]
}

struct Snapshot {
    game: Game,
    chess: Option<Value>,
    sampled: Instant,
}

impl Snapshot {
    fn read(game: &Game, panel: &Value) -> Self {
        let mut copy = game.clone();
        // Keep answers and an opponent's unplayed moves on the Quest thread.
        // Only the recorded position and revealed clues inform the next key.
        match &mut copy {
            Game::Chess(g) => {
                g.ai_pending_move = None;
                g.ai_pending_board = None;
            }
            Game::Morris(g) => g.ai_pending_move = None,
            Game::Rune(g) => g.secret_code.clear(),
            Game::Sudoku(g) => g.solution = [[0; 9]; 9],
            Game::Minesweeper(g) => {
                for cell in g.grid.iter_mut().flatten() {
                    cell.has_mine = false;
                    if !cell.revealed {
                        cell.adjacent_mines = 0;
                    }
                }
            }
            _ => (),
        }
        let chess = matches!(copy, Game::Chess(_)).then(|| panel["board"].clone());
        Self {
            game: copy,
            chess,
            sampled: Instant::now(),
        }
    }
}

enum Request {
    Press(String),
    Wait(Instant),
    Error(String),
}

struct Play {
    snapshot: Snapshot,
    start: Instant,
    requests: Sender<Request>,
    replies: Receiver<Snapshot>,
    elapsed: u64,
    frame: u64,
    presses: usize,
}

// Exit the solver's stack without unwinding across the dylib ABI or
// running a panic hook when a window is closed mid-turn.
struct Closed;

impl Play {
    fn game(&self) -> &Game {
        &self.snapshot.game
    }
    fn board(&self) -> Value {
        self.snapshot.chess.clone().expect("chess board")
    }
    fn done(&self) -> bool {
        self.game().has_game_result()
    }
    fn request(&mut self, next: Request) {
        if self.requests.send(next).is_err() {
            resume_unwind(Box::new(Closed))
        }
        self.snapshot = self
            .replies
            .recv()
            .unwrap_or_else(|_| resume_unwind(Box::new(Closed)));
        self.elapsed = self.snapshot.sampled.duration_since(self.start).as_millis() as u64;
        self.frame = self.elapsed * FPS / 1000;
    }
    fn key(&mut self, key: &str) {
        assert!(!self.done(), "unexpected input after result");
        self.request(Request::Press(key.to_owned()));
        self.presses += 1;
    }
    fn frames(&mut self, count: usize) {
        if count > 0 && !self.done() {
            let duration = Duration::from_nanos(count as u64 * 1_000_000_000 / FPS);
            self.request(Request::Wait(self.snapshot.sampled + duration));
        }
    }
    fn tap(&mut self, key: &str, hold: usize) {
        self.key(key);
        self.frames(hold);
    }
    fn go_to(&mut self, from: (usize, usize), to: (usize, usize), hold: usize) {
        for (start, end, lower, higher) in [
            (from.0, to.0, "Up", "Down"),
            (from.1, to.1, "Left", "Right"),
        ] {
            for _ in 0..start.abs_diff(end) {
                self.tap(if start > end { lower } else { higher }, hold);
            }
        }
    }
    fn wait_for_ai(&mut self) {
        while !self.done()
            && match self.game() {
                Game::Morris(g) => g.ai_thinking,
                Game::Gomoku(g) => g.ai_thinking,
                Game::Chess(g) => g.ai_thinking,
                Game::Go(g) => g.ai_thinking,
                _ => false,
            }
        {
            self.frames(1);
        }
    }
}

struct Worker {
    requests: Receiver<Request>,
    replies: Sender<Snapshot>,
    thread: JoinHandle<()>,
    pending: Option<Request>,
}

impl Worker {
    fn start(player: Player, snapshot: Snapshot) -> Result<Self, String> {
        let (requests, inbox) = channel();
        let (outbox, replies) = channel();
        let mut play = Play {
            start: snapshot.sampled,
            snapshot,
            requests,
            replies,
            elapsed: 0,
            frame: 0,
            presses: 0,
        };
        let thread = thread::Builder::new()
            .name(format!("Quest test: {}", player.kind))
            .stack_size(8 * 1024 * 1024)
            .spawn(move || {
                let error = match catch_unwind(AssertUnwindSafe(|| (player.play)(&mut play))) {
                    Ok(()) if play.done() => return,
                    Ok(()) => "solver stopped before the result".to_string(),
                    Err(reason) if reason.is::<Closed>() => return,
                    Err(reason) => reason.downcast_ref::<String>().cloned().unwrap_or_else(|| {
                        reason
                            .downcast_ref::<&str>()
                            .copied()
                            .unwrap_or("solver assertion failed")
                            .to_string()
                    }),
                };
                let _ = play
                    .requests
                    .send(Request::Error(format!("{}: {error}", player.kind)));
            })
            .map_err(|e| e.to_string())?;
        Ok(Self {
            requests: inbox,
            replies: outbox,
            thread,
            pending: None,
        })
    }
    fn poll(&mut self) {
        if self.pending.is_none() {
            self.pending = match self.requests.try_recv() {
                Ok(request) => Some(request),
                Err(TryRecvError::Empty) => None,
                Err(TryRecvError::Disconnected) => {
                    Some(Request::Error("solver disconnected".into()))
                }
            };
        }
    }
}

struct Offer {
    id: u64,
    key: String,
    notice: bool,
}

pub(super) struct Driver {
    player: Player,
    worker: Option<Worker>,
    retired: Vec<JoinHandle<()>>,
    next_id: u64,
    shown: Option<Offer>,
    acknowledged: bool,
    notice: bool,
    error: Option<String>,
}

fn isolated_path(path: &Path, source: &Path) -> bool {
    let root = Path::new(env!("CARGO_MANIFEST_DIR"))
        .parent()
        .unwrap()
        .join("Saved/Playtests");
    path.starts_with(&root)
        && path.ends_with("Saved/QuestProfiles")
        && path
            .ancestors()
            .nth(2)
            .is_some_and(|dir| dir != root && source == dir.join("Terminal"))
        && path.canonicalize().is_ok_and(|absolute| absolute == path)
}

fn matches_key(want: &str, input: &str) -> bool {
    if let Some(text) = input.strip_prefix("Text:") {
        return (want == "SpaceBar" && text == " ")
            || (want.len() == 1 && want.eq_ignore_ascii_case(text));
    }
    want == input
}

impl Driver {
    pub(super) fn isolated() -> Option<Self> {
        // The dedicated library may not even resume a regular account.
        let kind = env::var("QUEST_VIEWPORT_GAME").ok()?;
        let player = players().into_iter().find(|p| p.kind == kind)?;
        let dir = PathBuf::from(env::var_os("QUEST_DIR")?);
        let source = PathBuf::from(env::var_os("QUEST_CLI_DIR")?);
        if env::var("QUEST_UNREAL_SAVE").as_deref() != Ok("1")
            || env::var_os("QUEST_UNREAL_ROSTER").is_some()
            || env::var_os("QUEST_IMPORT_SOURCE").is_some()
            || !isolated_path(&dir, &source)
        {
            return None;
        }
        Some(Self::new(player))
    }

    fn new(player: Player) -> Self {
        Self {
            player,
            worker: None,
            retired: vec![],
            next_id: 1,
            shown: None,
            acknowledged: false,
            notice: false,
            error: None,
        }
    }

    pub(super) fn pressed(&mut self, name: &str) {
        if self
            .shown
            .as_ref()
            .is_some_and(|offer| matches_key(&offer.key, name))
        {
            self.acknowledged |= !self.shown.take().unwrap().notice;
        }
    }

    fn retire(&mut self) {
        if let Some(worker) = self.worker.take() {
            // Dropping both channels wakes any outstanding wait. Joining is
            // deferred to shutdown so an in-progress search never delays play.
            self.retired.push(worker.thread);
        }
        self.shown = None;
        self.notice = false;
        self.acknowledged = false;
    }

    pub(super) fn observe(&mut self, active: Option<&Game>, overlay: &GameOverlay, panel: &Value) {
        let Some(game) = active else {
            self.retire();
            self.error = None;
            return;
        };
        if game.has_game_result() {
            if let Some(worker) = &self.worker {
                let _ = worker.replies.send(Snapshot::read(game, panel));
            }
            self.retire();
            return;
        }
        self.notice = match overlay {
            GameOverlay::None => false,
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
            | GameOverlay::LeviathanCatchMiss { .. } => true,
            _ => {
                self.error = Some("Unexpected decision over the challenge".into());
                return;
            }
        };
        // A thinking Go game now owns a shared slot for an unpublished move.
        // Keep it on the Quest thread and resume the solver on the played board.
        if self.notice || self.error.is_some() || matches!(game, Game::Go(g) if g.ai_thinking) {
            return;
        }
        if self.worker.is_none() {
            let board = &panel["board"];
            let expected = ["Novice", "Apprentice", "Journeyman", "Master"][self.player.tier];
            if board["kind"] != self.player.kind || board["difficulty"] != expected {
                self.error = Some(format!(
                    "Expected {expected} {}, saw {} {}",
                    self.player.kind, board["difficulty"], board["kind"]
                ));
                return;
            }
            match Worker::start(self.player, Snapshot::read(game, panel)) {
                Ok(worker) => self.worker = Some(worker),
                Err(error) => self.error = Some(error),
            }
            return;
        }

        let worker = self.worker.as_mut().unwrap();
        worker.poll();
        let ready = match &worker.pending {
            Some(Request::Press(_)) => self.acknowledged,
            Some(Request::Wait(until)) => Instant::now() >= *until,
            _ => false,
        };
        if ready {
            self.acknowledged = false;
            worker.pending = None;
            if worker.replies.send(Snapshot::read(game, panel)).is_err() {
                self.error = Some("Solver no longer accepts snapshots".into());
            }
        }
    }

    pub(super) fn recommend(&mut self) -> Option<Value> {
        if let Some(error) = &self.error {
            return Some(json!({"error":error}));
        }
        let key = if self.notice {
            "Enter"
        } else if self.acknowledged {
            // The previous press is waiting for Go's reply snapshot.
            return None;
        } else {
            let worker = self.worker.as_mut()?;
            // The worker can select its next key while the ordinary render
            // constructs its JSON. Never wait for it on the Quest thread.
            worker.poll();
            match &worker.pending {
                Some(Request::Press(key)) => key,
                Some(Request::Error(reason)) => return Some(json!({"error":reason})),
                _ => return None,
            }
        };
        if self
            .shown
            .as_ref()
            .is_none_or(|offer| offer.notice != self.notice || offer.key != key)
        {
            self.shown = Some(Offer {
                id: self.next_id,
                key: key.into(),
                notice: self.notice,
            });
            self.next_id += 1;
        }
        let offer = self.shown.as_ref()?;
        Some(json!({"id":offer.id,"key":offer.key}))
    }
}

impl Drop for Driver {
    fn drop(&mut self) {
        self.retire();
        for thread in self.retired.drain(..) {
            let _ = thread.join();
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use quest::challenges::{
        MinesweeperDifficulty, MinesweeperGame, RuneDifficulty, RuneGame, SudokuDifficulty,
        SudokuGame,
    };

    #[test]
    fn matches_printable_presses_and_rejects_normal_account_paths() {
        assert!(!isolated_path(
            Path::new("/tmp/Quest/Saved/QuestProfiles"),
            Path::new("/tmp/Quest/Terminal")
        ));
        assert!(!isolated_path(
            Path::new(env!("CARGO_MANIFEST_DIR")),
            Path::new("Terminal")
        ));
        assert_eq!(
            players()
                .map(|p| p.kind)
                .into_iter()
                .collect::<std::collections::BTreeSet<_>>()
                .len(),
            14
        );
        for (want, text) in [
            ("F", "f"),
            ("X", "x"),
            ("P", "p"),
            ("R", "r"),
            ("1", "1"),
            ("9", "9"),
            ("SpaceBar", " "),
        ] {
            assert!(matches_key(want, &format!("Text:{text}")));
            assert!(!matches_key(want, "Up"));
        }
        assert!(matches_key("BackSpace", "BackSpace"));
        assert!(!matches_key("Up", "Text:Up"));
        assert!(!matches_key("SpaceBar", "Text:"));
    }

    #[test]
    fn a_thinking_opponent_exposes_only_the_played_position() {
        use quest::challenges::{
            morris::MorrisMove, ChessDifficulty, ChessGame, MorrisDifficulty, MorrisGame,
        };
        use quest::chess_engine::Evaluate;
        let mut chess = ChessGame::new(ChessDifficulty::Novice);
        let first = quest::challenges::chess::rules::legal_moves(&chess.board)[0];
        chess.ai_thinking = true;
        chess.ai_pending_move = Some(first);
        chess.ai_pending_board = Some(chess.board.apply_eval_move(first));
        let game = Game::Chess(Box::new(chess));
        let Game::Chess(copy) = Snapshot::read(&game, &Value::Null).game else {
            unreachable!()
        };
        assert!(
            copy.ai_thinking && copy.ai_pending_board.is_none() && copy.ai_pending_move.is_none()
        );
        assert!(
            matches!(&game, Game::Chess(g) if g.ai_pending_move.is_some() && g.ai_pending_board.is_some())
        );
        let mut mill = MorrisGame::new(MorrisDifficulty::Novice);
        mill.ai_thinking = true;
        mill.ai_pending_move = Some(MorrisMove::Place(0));
        let Game::Morris(copy) = Snapshot::read(&Game::Morris(mill), &Value::Null).game else {
            unreachable!()
        };
        assert!(copy.ai_thinking && copy.ai_pending_move.is_none());
    }

    #[test]
    fn clues_cross_the_channel_without_hidden_answers() {
        let mut rune = RuneGame::new(RuneDifficulty::Master);
        rune.secret_code = vec![1, 2, 3, 4, 5];
        let game = Game::Rune(rune);
        let Game::Rune(copy) = Snapshot::read(&game, &Value::Null).game else {
            unreachable!()
        };
        assert!(copy.secret_code.is_empty());
        assert!(matches!(&game, Game::Rune(original) if original.secret_code.len() == 5));
        let sudoku = SudokuGame::new(
            SudokuDifficulty::Apprentice,
            [[0; 9]; 9],
            [[5; 9]; 9],
            [[false; 9]; 9],
        );
        let Game::Sudoku(copy) = Snapshot::read(&Game::Sudoku(sudoku), &Value::Null).game else {
            unreachable!()
        };
        assert_eq!(copy.solution, [[0; 9]; 9]);
        let mut mines = MinesweeperGame::new(MinesweeperDifficulty::Novice);
        mines.grid[0][0].has_mine = true;
        mines.grid[0][0].flagged = true;
        mines.grid[0][1].adjacent_mines = 1;
        mines.grid[1][0].adjacent_mines = 1;
        mines.grid[1][0].revealed = true;
        let Game::Minesweeper(copy) = Snapshot::read(&Game::Minesweeper(mines), &Value::Null).game
        else {
            unreachable!()
        };
        assert!(copy.grid[0][0].flagged && !copy.grid[0][0].has_mine);
        assert_eq!(copy.grid[0][1].adjacent_mines, 0);
        assert_eq!(copy.grid[1][0].adjacent_mines, 1);
    }

    fn wait(driver: &mut Driver, game: &Game, panel: &Value) -> Value {
        let start = Instant::now();
        loop {
            driver.observe(Some(game), &GameOverlay::None, panel);
            if let Some(key) = driver.recommend() {
                assert!(key.get("error").is_none(), "{key}");
                return key;
            }
            assert!(
                start.elapsed() < Duration::from_secs(4),
                "no recommendation"
            );
            thread::sleep(Duration::from_millis(2));
        }
    }

    #[test]
    fn go_holds_the_solver_after_a_press_until_white_has_played() {
        use quest::challenges::{go::logic, GoDifficulty, GoGame, GoMove};
        let mut driver = Driver::new(Player {
            play: |p| {
                p.key("Enter");
                let Game::Go(game) = p.game() else {
                    unreachable!()
                };
                assert_eq!(game.last_move, Some(GoMove::Pass));
                p.key("P");
            },
            ..territory::territory_control()
        });
        let mut game = Game::Go(GoGame::new(GoDifficulty::Novice));
        let panel = json!({"board":{"kind":"Go","difficulty":"Novice"}});
        assert_eq!(wait(&mut driver, &game, &panel)["key"], "Enter");
        driver.pressed("Enter");
        let Game::Go(g) = &mut game else {
            unreachable!()
        };
        assert!(logic::process_human_move(g));
        driver.observe(Some(&game), &GameOverlay::None, &panel);
        assert!(driver.acknowledged);
        assert!(driver.recommend().is_none());

        let Game::Go(g) = &mut game else {
            unreachable!()
        };
        assert!(logic::make_move(g, GoMove::Pass));
        g.ai_thinking = false;
        assert_eq!(wait(&mut driver, &game, &panel)["key"], "P");
    }

    #[test]
    fn real_solver_waits_for_matching_input_survives_alert_and_retires_on_exit() {
        let mut d = Driver::new(puzzles::ancient_tablet());
        let game = Game::Rune(RuneGame::new(RuneDifficulty::Master));
        let panel = json!({"board":{"kind":"Rune","difficulty":"Master"}});
        assert!(d.recommend().is_none());
        let first = wait(&mut d, &game, &panel);
        assert_eq!(first, json!({"id":1,"key":"Up"}));
        d.pressed("Text:p");
        assert_eq!(first, wait(&mut d, &game, &panel));
        d.observe(Some(&game), &GameOverlay::HavenDiscovery, &Value::Null);
        assert_eq!(d.recommend().unwrap(), json!({"id":2,"key":"Enter"}));
        d.pressed("Enter");
        assert_eq!(wait(&mut d, &game, &panel), json!({"id":3,"key":"Up"}));
        let time = Instant::now();
        d.pressed("Up");
        // Even if a new alert appears on the input render, dismissing it
        // must never repeat the already handled press.
        d.observe(Some(&game), &GameOverlay::LoomDiscovery, &Value::Null);
        assert_eq!(d.recommend().unwrap(), json!({"id":4,"key":"Enter"}));
        d.pressed("Enter");
        let second = wait(&mut d, &game, &panel);
        assert_eq!(second, json!({"id":5,"key":"Right"}));
        assert!(time.elapsed() >= Duration::from_millis(100));
        d.observe(None, &GameOverlay::None, &Value::Null);
        assert!(d.recommend().is_none());
        assert_eq!(wait(&mut d, &game, &panel), json!({"id":6,"key":"Up"}));
        // Drop while the worker is waiting on its channel.
        drop(d);
    }

    #[test]
    fn viewport_recommends_only_and_real_poll_changes_the_tablet() {
        use std::ptr;
        let mut session = crate::Session::new();
        session.state.active_minigame = Some(Game::Rune(RuneGame::new(RuneDifficulty::Master)));
        session.probe = Some(Driver::new(puzzles::ancient_tablet()));
        let wait_for_input = |s: &mut crate::Session| {
            let started = Instant::now();
            loop {
                // A normal end-of-poll without a key cannot perform a press.
                unsafe {
                    crate::quest_poll(s, ptr::null(), 0);
                }
                let frame: Value = serde_json::from_slice(s.frame.as_bytes()).unwrap();
                if frame["testInput"].is_object() {
                    return frame["testInput"].clone();
                }
                assert!(started.elapsed() < Duration::from_secs(4));
                thread::sleep(Duration::from_millis(2));
            }
        };
        assert_eq!(wait_for_input(&mut session), json!({"id": 1,"key":"Up"}));
        assert_eq!(wait_for_input(&mut session), json!({"id": 1,"key":"Up"}));
        let Some(Game::Rune(board)) = &session.state.active_minigame else {
            unreachable!()
        };
        assert!(board.current_guess.iter().all(Option::is_none));
        unsafe {
            crate::quest_poll(&mut session, c"Up".as_ptr(), 0);
        }
        assert_eq!(wait_for_input(&mut session), json!({"id":2,"key":"Right"}));
        let Some(Game::Rune(board)) = &session.state.active_minigame else {
            unreachable!()
        };
        assert_eq!(board.cursor_slot, 0);
        assert_eq!(board.current_guess[0], Some(0));
        // Closing while a recommendation is outstanding must release the worker.
        unsafe {
            crate::quest_stop(Box::into_raw(Box::new(session)));
        }
    }
}

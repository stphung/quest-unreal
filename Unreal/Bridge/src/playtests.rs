//! Full input-to-reward tests. The only setup is one pending Quest challenge.
//! The driver cannot set scores, timers, turn order, positions or results.
//! QUEST_CAPTURE_FIXTURES=1 records the closing seconds at 30 fps for Unreal.
//! These longer matches use the original RNG, so run them explicitly.
use super::Session;
use quest::{
    achievements::AchievementId,
    challenges::{create_challenge, ActiveMinigame as Game, ChallengeType as Kind},
    core::constants::MAX_FISHING_RANK,
};
use std::{collections::VecDeque, path::Path, time::Duration};

const FPS: u64 = 30;
const WINDOW: usize = 330;
const DIRS: [(&str, isize, isize); 4] = [
    ("Up", -1, 0),
    ("Left", 0, -1),
    ("Down", 1, 0),
    ("Right", 0, 1),
];

#[derive(Default)]
struct Tape {
    frames: VecDeque<String>,
}

impl Tape {
    fn push(&mut self, state: &mut Session, events: Vec<quest::TickEvent>) {
        state.render(events);
        if self.frames.len() == WINDOW {
            self.frames.pop_front();
        }
        self.frames
            .push_back(state.frame.to_str().unwrap().to_owned());
    }
    fn write(&self, name: &str) {
        let dir = Path::new("../Saved/ArtReview");
        std::fs::create_dir_all(dir).unwrap();
        let frames = self
            .frames
            .iter()
            .enumerate()
            .map(|(i, frame)| format!(r#""{i:05}":{frame}"#))
            .collect::<Vec<_>>()
            .join(",\n");
        std::fs::write(
            dir.join(format!("Match{name}.json")),
            format!("{{{frames}}}\n"),
        )
        .unwrap();
        eprintln!(
            "Match{name} recorded {} consecutive frames",
            self.frames.len()
        );
    }
}

struct Play {
    s: Session,
    elapsed: u64,
    frame: u64,
    presses: usize,
    tape: Option<Tape>,
}

impl Play {
    fn enter(kind: &Kind, tier: usize) -> Self {
        let mut s = Session::new(); // No roster, save manager or access to disk.
        s.state.challenge_menu.add_challenge(create_challenge(kind));
        s.input("Tab");
        assert!(s.state.challenge_menu.is_open);
        s.input("Enter");
        assert!(s.state.challenge_menu.viewing_detail);
        for _ in 0..tier {
            s.input("Down");
        }
        assert_eq!(s.state.challenge_menu.selected_difficulty, tier);
        s.input("Enter");
        assert!(!s.state.challenge_menu.is_open);
        assert!(s.state.challenge_menu.challenges.is_empty());
        assert!(s.state.active_minigame.is_some());
        Self {
            s,
            frame: 0,
            elapsed: 0,
            presses: 0,
            tape: std::env::var_os("QUEST_CAPTURE_FIXTURES").map(|_| Tape::default()),
        }
    }
    fn game(&self) -> &Game {
        self.s
            .state
            .active_minigame
            .as_ref()
            .expect("challenge still active")
    }
    fn board(&self) -> serde_json::Value {
        self.s.board().unwrap()
    }
    fn done(&self) -> bool {
        self.game().has_game_result()
    }
    // Combat continues behind the board. Its achievement modal receives
    // the next Enter ahead of any board controls, including dismissal.
    fn acknowledge(&mut self) {
        if let quest::input::GameOverlay::AchievementUnlocked { .. } = self.s.ui.overlay {
            self.s.input("Enter");
            self.presses += 1;
        }
    }
    fn key(&mut self, key: &str) {
        self.acknowledge();
        assert!(!self.done(), "extra key after the match ended");
        self.s.input(key);
        self.presses += 1;
    }
    fn frames(&mut self, count: usize) {
        for _ in 0..count {
            self.frame += 1;
            let now = 1000 * self.frame / FPS;
            if quest::main_helpers::scene::is_realtime_minigame(&self.s.state) {
                self.s.realtime(now - self.elapsed);
            }
            let events = if self.elapsed / quest::TICK_INTERVAL_MS != now / quest::TICK_INTERVAL_MS
            {
                self.s.tick_game()
            } else {
                vec![]
            };
            self.elapsed = now;
            if let Some(tape) = &mut self.tape {
                tape.push(&mut self.s, events);
            }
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
        // A Go turn depends on a real worker. Pace the simulated frames so
        // the watchdog and the recorded clock allow it time to reply.
        let go = matches!(self.game(), Game::Go(_));
        for _ in 0..600 {
            if self.done() || !crate::boards::thinking(&self.s.state) {
                return;
            }
            if go {
                std::thread::sleep(Duration::from_nanos(1_000_000_000 / FPS));
            }
            self.frames(1);
        }
        panic!("AI did not finish its turn in 20 seconds of game ticks");
    }
    fn finish(mut self, name: &str, achievement: AchievementId) -> bool {
        use quest::challenges::*;
        macro_rules! result {
            ($g:expr, $result:ident) => {
                (
                    $g.game_result.expect("match ended") == $result::Win,
                    $g.difficulty.reward(),
                )
            };
        }
        let (won, reward) = match self.game() {
            Game::FlappyBird(g) => result!(g, FlappyBirdResult),
            Game::Snake(g) => result!(g, SnakeResult),
            Game::Jezzball(g) => result!(g, JezzballResult),
            Game::RunicShift(g) => result!(g, RunicShiftResult),
            Game::ShardFusion(g) => result!(g, ShardFusionResult),
            Game::Chess(g) => result!(g, ChessResult),
            Game::Gomoku(g) => result!(g, GomokuResult),
            Game::Go(g) => result!(g, GoResult),
            Game::Morris(g) => result!(g, MorrisResult),
            Game::RunicLights(g) => result!(g, RunicLightsResult),
            Game::Rune(g) => result!(g, RuneResult),
            Game::Minesweeper(g) => result!(g, MinesweeperResult),
            Game::Sudoku(g) => result!(g, SudokuResult),
            Game::VaultWarden(g) => result!(g, VaultWardenResult),
        };
        self.frames(34);
        self.acknowledge();
        let s = &mut self.s;
        let x = &s.state;
        let cap = quest::fishing::get_max_fishing_rank(s.haven.fishing_rank_bonus());
        let reward = if won {
            reward.within_fishing_limit(x.fishing.rank, cap)
        } else {
            ChallengeReward::default()
        };
        assert!(!s.achievements.is_unlocked(achievement));
        assert_eq!(s.achievements.total_minigame_wins, 0);
        let xp = if x.stormglass_discovered {
            0
        } else {
            quest::core::xp::xp_for_next_level(x.character_level.max(1)) * (reward.stormglass / 10)
                / 100
        };
        let expected = (
            x.prestige_rank.saturating_add(reward.prestige_ranks),
            x.fishing.rank + reward.fishing_ranks,
            x.stormglass
                + if x.stormglass_discovered {
                    reward.stormglass
                } else {
                    0
                },
            x.character_xp + xp,
        );
        // The first key arms the real cooldown. A second immediate key must
        // not escape the result or trigger the reward. Never set the timer.
        assert!(s.state.game_over_shown_at.is_none());
        s.input("Enter");
        assert!(s.state.game_over_shown_at.is_some());
        s.input("Enter");
        assert!(s.state.active_minigame.is_some());
        assert_eq!(s.achievements.total_minigame_wins, 0);
        std::thread::sleep(Duration::from_secs(2));
        s.input("Enter");
        let state = &s.state;
        assert!(state.active_minigame.is_none());
        assert!(state.last_minigame_win.is_none());
        assert!(state.game_over_shown_at.is_none());
        assert_eq!(s.achievements.total_minigame_wins, u64::from(won));
        assert_eq!(s.achievements.is_unlocked(achievement), won);
        assert_eq!(
            (
                state.prestige_rank,
                state.fishing.rank,
                state.stormglass,
                state.character_xp
            ),
            expected
        );
        eprintln!(
            "{name} won={won}, {} keys, {} simulated ms, {reward:?}",
            self.presses, self.elapsed
        );
        if let Some(tape) = &self.tape {
            if won {
                tape.write(name);
            }
        }
        won
    }
}

type Player = fn(&mut Play);

/// Use fresh challenges for unlucky boards or clever opponent responses.
/// Every finished attempt, including losses, exercises real result handling.
fn play(name: &str, kind: Kind, tier: usize, achievement: AchievementId, player: Player) {
    for _ in 0..8 {
        let mut p = Play::enter(&kind, tier);
        p.frames(21);
        player(&mut p);
        if p.finish(name, achievement) {
            return;
        }
    }
    panic!("No {name} victory in the playtest batch");
}

macro_rules! match_test {
    ($test:ident, $name:literal, $kind:ident, $tier:literal, $achievement:ident, $player:expr) => {
        #[test]
        #[ignore = "play a complete random challenge, including the real result cooldown"]
        fn $test() {
            play(
                $name,
                Kind::$kind,
                $tier,
                AchievementId::$achievement,
                $player,
            );
        }
    };
}

mod arcade;
mod chess;
mod controls;
mod crystals;
mod five;
mod mill;
mod mistakes;
mod progression;
mod puzzles;
mod side_paths;
mod territory;
mod trap_loss;

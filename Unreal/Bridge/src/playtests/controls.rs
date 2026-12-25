//! Fast checks for the menu, pre-launch input, collision retries and abstaining
//! from challenges. The full matches in the other modules run on demand.
use super::*;

#[test]
fn every_game_starts_at_its_advertised_difficulties() {
    use quest::challenges::*;
    macro_rules! check {
        ($($kind:ident:$difficulty:ident),+) => {
            $(for (i,difficulty) in $difficulty::ALL.iter().enumerate() {
                let p=Play::enter(&Kind::$kind,i);
                let Game::$kind(g)=p.game() else{ panic!("wrong challenge launched"); };
                assert_eq!(g.difficulty,*difficulty);
                assert!(!p.done());
            })+
        };
    }
    check!(Chess:ChessDifficulty,FlappyBird:FlappyBirdDifficulty,
        RunicShift:RunicShiftDifficulty,Jezzball:JezzballDifficulty,Morris:MorrisDifficulty,
        Gomoku:GomokuDifficulty,Minesweeper:MinesweeperDifficulty,Rune:RuneDifficulty,
        Go:GoDifficulty,Snake:SnakeDifficulty,Sudoku:SudokuDifficulty,ShardFusion:ShardFusionDifficulty,
        RunicLights:RunicLightsDifficulty,VaultWarden:VaultWardenDifficulty);
}

#[test]
fn declining_removes_only_the_selected_invitation() {
    let mut s = Session::new();
    for kind in [Kind::Chess, Kind::Go] {
        s.state
            .challenge_menu
            .add_challenge(create_challenge(&kind));
    }
    for key in ["Tab", "Down", "Enter", "Down", "Down", "Escape"] {
        s.input(key);
    }
    assert!(!s.state.challenge_menu.viewing_detail);
    assert_eq!(s.state.challenge_menu.selected_difficulty, 0);
    assert_eq!(s.state.challenge_menu.challenges.len(), 2);
    s.input("Enter");
    s.input("D");
    assert!(s.state.challenge_menu.has_challenge(&Kind::Chess));
    assert!(!s.state.challenge_menu.has_challenge(&Kind::Go));
    s.input("Enter");
    s.input("D");
    assert!(s.state.challenge_menu.challenges.is_empty());
    assert!(!s.state.challenge_menu.is_open);
    assert!(s.state.active_minigame.is_none());
    assert_eq!(s.achievements.total_minigame_wins, 0);
}

#[test]
fn action_challenges_require_launch_and_confirmation_to_forfeit() {
    use quest::challenges::*;
    let mut review = TrialReview::default();
    macro_rules! check {
        ($($kind:ident:$result:ident),+) => {
            $({
                let mut p=Play::enter(&Kind::$kind,0);
                p.tap("Escape",1);
                let Game::$kind(g)=p.game() else {unreachable!()};
                assert!(g.waiting_to_start && g.forfeit_pending && !p.done());
                p.tap("SpaceBar",1);
                let Game::$kind(g)=p.game() else {unreachable!()};
                assert!(g.waiting_to_start && !g.forfeit_pending, "staying must not start the board");
                p.tap("SpaceBar",4);
                p.tap("Escape",1);
                let Game::$kind(g)=p.game() else {unreachable!()};
                assert!(!g.waiting_to_start && g.forfeit_pending && !p.done());
                let mut frozen = review.shot(concat!("Paused",stringify!($kind)), &mut p.s);
                p.s.realtime(120);
                assert_eq!(p.s.panel()["board"], frozen);
                p.key("SpaceBar");
                frozen["forfeit"] = false.into();
                assert_eq!(p.s.panel()["board"], frozen, "resume leaked a game action");
                assert!(!matches!(p.game(), Game::FlappyBird(g) if g.flap_queued));
                p.key("Escape");
                p.key("Escape");
                let Game::$kind(g)=p.game() else {unreachable!()};
                assert_eq!(g.game_result,Some($result::Loss));
            })+
        };
    }
    check!(FlappyBird:FlappyBirdResult,RunicShift:RunicShiftResult,
           Snake:SnakeResult,Jezzball:JezzballResult);
    review.publish("TrialPauses");
}

#[test]
fn an_illegal_chess_move_does_not_pass_the_turn() {
    let mut p = Play::enter(&Kind::Chess, 0);
    let Game::Chess(g) = p.game() else {
        unreachable!()
    };
    let start = g.board;
    p.key("Enter");
    let Game::Chess(g) = p.game() else {
        unreachable!()
    };
    assert_eq!(g.selected_square, Some(g.cursor));
    // A pawn cannot advance three squares, even on the first turn.
    for key in ["Up", "Up", "Up", "Enter"] {
        p.key(key);
    }
    let Game::Chess(g) = p.game() else {
        unreachable!()
    };
    assert!(g.selected_square.is_none() && !g.ai_thinking && g.is_player_turn());
    assert!(g.move_history.is_empty());
    assert_eq!(g.board, start);
}

#[test]
fn chess_esc_cancels_selection_before_offering_to_forfeit() {
    let mut p = Play::enter(&Kind::Chess, 0);
    p.key("Enter");
    p.key("Escape");
    let Game::Chess(g) = p.game() else {
        unreachable!()
    };
    assert!(g.selected_square.is_none() && !g.forfeit_pending);
    p.key("Escape");
    let Game::Chess(g) = p.game() else {
        unreachable!()
    };
    assert!(g.forfeit_pending);
    p.key("SpaceBar");
    let Game::Chess(g) = p.game() else {
        unreachable!()
    };
    assert!(!g.forfeit_pending && !p.done());
    // Make a legal move and let the opponent answer. On a forfeit the last
    // move is already on the board, unlike the normal checkmate result.
    for key in ["Enter", "Up", "Enter"] {
        p.key(key);
    }
    p.wait_for_ai();
    let before = p.s.board().unwrap();
    assert_eq!(before["count"], 2);
    p.key("Escape");
    p.key("Escape");
    let after = p.s.board().unwrap();
    assert_eq!(after["outcome"], "Loss");
    assert_eq!(after["pieces"], before["pieces"]);
}

fn bird(p: &Play) -> &quest::challenges::FlappyBirdGame {
    let Game::FlappyBird(g) = p.game() else {
        unreachable!()
    };
    g
}

#[test]
fn skyward_waits_then_pauses_for_forfeit_and_consumes_a_life_on_collision() {
    let mut p = Play::enter(&Kind::FlappyBird, 0);
    p.tap("Escape", 10);
    assert!(bird(&p).waiting_to_start && bird(&p).forfeit_pending);
    assert_eq!(bird(&p).tick_count, 0);
    // The key that keeps the game must not start it as well.
    p.tap("SpaceBar", 10);
    assert!(bird(&p).waiting_to_start && !bird(&p).forfeit_pending);
    p.tap("SpaceBar", 4);
    assert!(!bird(&p).waiting_to_start);
    let at = bird(&p).tick_count;
    assert!(at > 0);
    p.tap("Escape", 30);
    assert!(bird(&p).forfeit_pending);
    assert_eq!(bird(&p).tick_count, at);
    let before = bird(&p).lives;
    p.tap("Up", 60);
    assert_eq!(bird(&p).lives, before - 1);
    assert!(bird(&p).waiting_to_start && !bird(&p).forfeit_pending);
    assert!(!p.done());
}

#[test]
#[ignore = "use all lives, then wait for the real result cooldown"]
fn exhausted_lives_never_pay_a_reward() {
    let mut p = Play::enter(&Kind::FlappyBird, 0);
    p.frames(10);
    for lives in (1..=bird(&p).lives).rev() {
        assert!(bird(&p).waiting_to_start);
        assert_eq!(bird(&p).lives, lives);
        p.tap("SpaceBar", 60);
        assert_eq!(p.done(), lives == 1);
    }
    assert_eq!(bird(&p).lives, 0);
    p.frames(30);
    if let Some(tape) = &p.tape {
        tape.write("SkyLoss");
    }
    assert!(!p.finish("Crash", AchievementId::FlappyNovice));
}

#[test]
#[ignore = "test a real wall collision at Master speed, including the result cooldown"]
fn snake_turn_buffer_and_wall_loss() {
    use quest::challenges::snake::types::{Direction, SnakeResult};
    let mut p = Play::enter(&Kind::Snake, 3);
    p.frames(11);
    p.tap("SpaceBar", 12);
    p.key("Up");
    let Game::Snake(g) = p.game() else {
        unreachable!()
    };
    assert_eq!(g.direction, Direction::Right);
    assert_eq!(g.next_direction, Direction::Up);
    p.frames(6);
    p.key("Down"); // Reversing into the neck must not change the queued turn.
    let Game::Snake(g) = p.game() else {
        unreachable!()
    };
    assert_eq!(g.direction, Direction::Up);
    assert_eq!(g.next_direction, Direction::Up);
    for _ in 0..90 {
        if p.done() {
            break;
        }
        p.frames(1);
    }
    let Game::Snake(g) = p.game() else {
        unreachable!()
    };
    assert_eq!(g.game_result, Some(SnakeResult::Loss));
    assert_eq!(g.snake[0].y, 0); // Quest stops on the last safe plate.
    assert!(!g.forfeit_pending);
    p.frames(35);
    if let Some(tape) = &p.tape {
        tape.write("SnakeLoss");
    }
    assert!(!p.finish("SnakeLoss", AchievementId::SnakeMaster));
}

#[test]
#[ignore = "grow a live serpent and turn back into its body, including the result cooldown"]
fn snake_self_collision_stops_at_last_safe_head() {
    use quest::challenges::snake::types::{Direction, Position, SnakeGame, SnakeResult};
    fn serpent(p: &Play) -> &SnakeGame {
        let Game::Snake(g) = p.game() else {
            unreachable!()
        };
        g
    }

    let mut p = Play::enter(&Kind::Snake, 0);
    p.frames(12);
    p.key("SpaceBar");
    let step = (serpent(&p).move_interval_ms * FPS / 1000) as usize;
    // A loop of four cells is legal at length four: the tail moves away.
    // Collect two runes through normal play so the neck remains occupied.
    while serpent(&p).score < 2 {
        assert!(p.elapsed < 60_000);
        p.tap(super::arcade::direction(serpent(&p)), step);
    }
    let g = serpent(&p);
    let neck = g.snake[1];
    let side = match g.direction {
        Direction::Up | Direction::Down if neck.x > 0 => Direction::Left,
        Direction::Up | Direction::Down => Direction::Right,
        _ if neck.y > 0 => Direction::Up,
        _ => Direction::Down,
    };
    for turn in [side, g.direction.opposite(), side.opposite()] {
        let key = match turn {
            Direction::Up => "Up",
            Direction::Down => "Down",
            Direction::Left => "Left",
            Direction::Right => "Right",
        };
        p.tap(key, step);
        if p.done() {
            break; // A bend in the body can intercept the turn even earlier.
        }
    }
    let g = serpent(&p);
    assert_eq!(g.game_result, Some(SnakeResult::Loss));
    assert!(!g.forfeit_pending);
    let (dx, dy) = g.direction.delta();
    let contact = Position {
        x: g.snake[0].x + dx,
        y: g.snake[0].y + dy,
    };
    assert!(g.snake.iter().rev().skip(1).any(|&s| s == contact));
    p.frames(35);
    if let Some(tape) = &p.tape {
        tape.write("SnakeBite");
    }
    assert!(!p.finish("SnakeBite", AchievementId::SnakeNovice));
}

#[test]
#[ignore = "raise the well through all attempts and check the actual result cooldown"]
fn sigil_overflow_consumes_attempts_and_ends_the_match() {
    use quest::challenges::{runic_shift::types::MAX_LIVES, RunicShiftResult};
    // The next row can set off an automatic chain. If it happens to win
    // the challenge, start a new one instead of editing the incoming row.
    for _ in 0..3 {
        let mut p = Play::enter(&Kind::RunicShift, 3);
        let mut overflows = 0;
        while !p.done() {
            assert!(p.elapsed < 120_000);
            let Game::RunicShift(g) = p.game() else {
                unreachable!()
            };
            if g.waiting_to_start {
                p.frames(12);
                p.tap("SpaceBar", 8);
            } else if g.has_active_animation() || g.clear_timer_ms > 0 {
                p.frames(1);
            } else {
                let (before, occupied) = (g.lives, g.has_top_occupancy());
                if occupied {
                    p.frames(13);
                }
                p.key("R");
                let Game::RunicShift(after) = p.game() else {
                    unreachable!()
                };
                assert_eq!(after.lives + u32::from(occupied), before);
                if occupied {
                    overflows += 1;
                    assert_eq!(after.waiting_to_start, before > 1);
                }
                p.frames(6);
            }
        }
        let Game::RunicShift(g) = p.game() else {
            unreachable!()
        };
        if g.game_result == Some(RunicShiftResult::Win) {
            continue;
        }
        assert_eq!(g.game_result, Some(RunicShiftResult::Loss));
        assert_eq!(g.lives, 0);
        assert_eq!(overflows, MAX_LIVES);
        p.frames(35);
        if let Some(tape) = &p.tape {
            tape.write("SurgeLoss");
        }
        assert!(!p.finish("SurgeLoss", AchievementId::SigilSurgeMaster));
        return;
    }
    panic!("no overflow loss after repeated manual rises");
}

#[test]
#[ignore = "measure a full native Go AI turn with no frame rendering"]
fn go_think_time() {
    let mut p = Play::enter(&Kind::Go, 0);
    p.key("Enter");
    let mut slowest = Duration::ZERO;
    for _ in 0..200 {
        let Game::Go(g) = p.game() else {
            unreachable!()
        };
        if !g.ai_thinking {
            break;
        }
        let start = std::time::Instant::now();
        p.s.tick_game();
        slowest = slowest.max(start.elapsed());
    }
    let Game::Go(g) = p.game() else {
        unreachable!()
    };
    assert!(!g.ai_thinking);
    assert_eq!(g.current_player, quest::challenges::Stone::Black);
    eprintln!("Go, longest tick on opening move {slowest:?}");
}

/// Keyed frames use the same top-level representation as real play. The
/// notice tests inject only the tick event that would interrupt a round.
#[derive(Default)]
struct TrialReview(std::collections::BTreeMap<String, serde_json::Value>);

impl TrialReview {
    fn shot(&mut self, name: &str, s: &mut Session) -> serde_json::Value {
        s.render(Vec::new());
        let frame: serde_json::Value = serde_json::from_slice(s.frame.as_bytes()).unwrap();
        let board = frame["panel"]["board"].clone();
        assert!(board.is_object(), "board missing in {name}");
        assert!(frame["receipt"].is_null(), "premature receipt in {name}");
        assert!(self.0.insert(name.to_owned(), frame).is_none());
        board
    }

    fn settle(&mut self, name: &str, s: &mut Session) -> serde_json::Value {
        // UE dispatches the final key, then a second frame ending the poll.
        // Neither frame should overwrite the claim or award it twice.
        s.process_input(Some("Enter"), 0, false);
        let first: serde_json::Value = serde_json::from_slice(s.frame.as_bytes()).unwrap();
        assert!(first["panel"].is_null());
        assert!(first["receipt"].is_object(), "missing receipt in {name}");
        s.process_input(None, 0, true);
        let frame: serde_json::Value = serde_json::from_slice(s.frame.as_bytes()).unwrap();
        let receipt = frame["receipt"].clone();
        for k in [
            "outcome",
            "payout",
            "reward",
            "forfeit",
            "name",
            "kind",
            "difficulty",
        ] {
            assert_eq!(
                receipt[k], first["receipt"][k],
                "{name} changed at poll end"
            );
        }
        assert!(receipt["remaining"].as_f64().unwrap() > 0.);
        assert!(self.0.insert(name.to_owned(), frame).is_none());
        receipt
    }

    fn publish(self, name: &str) {
        if std::env::var("QUEST_CAPTURE_FIXTURES").as_deref() == Ok("1") {
            let dir = Path::new("../Saved/ArtReview");
            std::fs::create_dir_all(dir).unwrap();
            std::fs::write(
                dir.join(format!("{name}.json")),
                serde_json::to_vec(&self.0).unwrap(),
            )
            .unwrap();
        }
    }
}

#[test]
#[ignore = "exhaust the real light shrine move limit and check the result cooldown"]
fn shrine_highlight_and_last_move_match_the_lenses() {
    use quest::challenges::RunicLightsResult;
    let mut p = Play::enter(&Kind::RunicLights, 0);
    let Game::RunicLights(g) = p.game() else {
        unreachable!()
    };
    let start = g.board.clone();
    let limit = g.move_limit;
    // Pick a cross that cannot be the solution. A corner flips three
    // lenses, the middle flips five. Each second flip restores the board.
    let cell = if g.lit_count() == 3 { (1, 1) } else { (0, 0) };
    p.go_to(g.cursor, cell, 3);
    p.key("Escape");
    p.key("SpaceBar"); // Resumes without toggling a lens.
    p.frames(12);
    for moves in 1..=limit {
        p.tap("SpaceBar", 13);
        let v = p.s.board().unwrap();
        assert_eq!(v["moves"], moves);
        assert_eq!(v["limit"], limit);
        assert_eq!(v["forfeit"], false);
        assert_eq!(p.done(), moves == limit);
        for (r, row) in start.iter().enumerate() {
            for (c, &lit) in row.iter().enumerate() {
                let affected = r.abs_diff(cell.0) + c.abs_diff(cell.1) <= 1;
                assert_eq!(v["grid"][r][c], lit ^ (affected && moves % 2 == 1));
            }
        }
    }
    let Game::RunicLights(g) = p.game() else {
        unreachable!()
    };
    assert_eq!(g.game_result, Some(RunicLightsResult::Loss));
    p.frames(24);
    if let Some(tape) = &p.tape {
        tape.write("LightsLoss");
    }
    assert!(!p.finish("LightsLoss", AchievementId::RunicLightsNovice));
}

#[test]
fn shard_slide_ignores_arrows_and_spawns_only_when_it_lands() {
    use quest::challenges::shard_fusion::{FLASH_TICKS, SLIDE_TICKS};
    let mut p = Play::enter(&Kind::ShardFusion, 0);
    let view = |p: &Play| p.s.board().unwrap();
    let mut review = TrialReview::default();
    let open = review.shot("FusionOpen", &mut p.s);
    let slide = |p: &mut Play| {
        for (key, ..) in DIRS {
            p.key(key);
            if view(p)["sliding"] == 1.0 {
                return;
            }
        }
        panic!("a two- or three-shard board must have a legal slide");
    };
    slide(&mut p);
    let moving = review.shot("FusionSliding", &mut p.s);
    assert_eq!(moving["before"], open["grid"]);
    assert_ne!(moving["grid"], open["grid"]);
    // Esc remains available in motion, and a direction cancels it
    // without queuing another move or speeding up this one.
    p.key("Escape");
    assert_eq!(view(&p)["forfeit"], true);
    p.key("Right");
    assert_eq!(view(&p), moving);
    let merged = !moving["merges"].as_array().unwrap().is_empty();
    let busy_ticks = SLIDE_TICKS + if merged { FLASH_TICKS } else { 0 };
    for tick in 0..busy_ticks {
        let locked = view(&p);
        if tick < SLIDE_TICKS {
            assert!(locked["sliding"].as_f64().unwrap() > 0.);
            assert_eq!(locked["grid"], moving["grid"]);
        } else {
            assert!(locked["flash"].as_f64().unwrap() > 0.);
        }
        for (key, ..) in DIRS {
            p.key(key);
            assert_eq!(view(&p), locked);
        }
        p.frames((quest::TICK_INTERVAL_MS * FPS / 1000) as usize);
    }
    let settled = review.shot("FusionLanded", &mut p.s);
    assert_eq!(settled["sliding"], 0.0);
    assert_eq!(settled["flash"], 0.0);
    assert_eq!(settled["score"], moving["score"]);
    assert_eq!(settled["empty"].as_u64().unwrap() + 1, moving["empty"]);
    slide(&mut p);
    assert_eq!(view(&p)["before"], settled["grid"]);
    review.publish("ShardKeys");
}

#[test]
fn strategy_cursor_prompts_match_real_selections_and_rejections() {
    use serde_json::json;
    let mut review = TrialReview::default();
    let mut p = Play::enter(&Kind::Chess, 0);
    let pawn = review.shot("ChessPawn", &mut p.s);
    assert_eq!(pawn["canSelect"], true);
    assert!(pawn["selected"].is_null());
    assert_eq!(pawn["legal"], json!([]));
    p.key("Down"); // The king on e1 is surrounded on the opening turn.
    let blocked = review.shot("ChessBlocked", &mut p.s);
    assert_eq!(blocked["canSelect"], false);
    p.key("Enter");
    assert_eq!(p.s.board().unwrap(), blocked);
    p.key("Up");
    p.key("Enter");
    let picked = review.shot("ChessPicked", &mut p.s);
    assert_eq!(picked["selected"], pawn["cursor"]);
    assert_eq!(picked["legal"].as_array().unwrap().len(), 2);
    p.key("Right");
    let next = review.shot("ChessReselect", &mut p.s);
    assert_eq!(next["canSelect"], true);
    assert_eq!(next["selected"], pawn["cursor"]);
    p.key("Enter");
    p.key("Down");
    let locked = review.shot("ChessLocked", &mut p.s);
    assert_eq!(locked["selected"], next["cursor"]);
    assert_eq!(locked["canSelect"], false);
    p.key("Enter");
    assert_eq!(p.s.board().unwrap(), locked);
    for key in ["Up", "Up"] {
        p.key(key);
    }
    let valid = review.shot("ChessMove", &mut p.s);
    assert!(valid["legal"]
        .as_array()
        .unwrap()
        .contains(&valid["cursor"]));
    for key in ["Up", "Up"] {
        p.key(key);
    }
    let invalid = review.shot("ChessDeselect", &mut p.s);
    assert!(!invalid["legal"]
        .as_array()
        .unwrap()
        .contains(&invalid["cursor"]));
    p.key("Enter");
    let empty = review.shot("ChessEmpty", &mut p.s);
    assert!(empty["selected"].is_null());
    assert_eq!(empty["pieces"], pawn["pieces"]);
    assert_eq!(empty["count"], 0);
    review.publish("ChessKeys");
}

#[test]
#[ignore = "play a full AI reply in Go, Morris and Gomoku"]
fn strategy_occupied_points_do_not_place_another_stone() {
    let mut review = TrialReview::default();
    for (kind, name) in [
        (Kind::Morris, "Mill"),
        (Kind::Go, "Go"),
        (Kind::Gomoku, "Five"),
    ] {
        let mut p = Play::enter(&kind, 0);
        review.shot(&format!("{name}Open"), &mut p.s);
        p.key("Enter");
        p.wait_for_ai();
        let occupied = review.shot(&format!("{name}Occupied"), &mut p.s);
        if name == "Go" {
            assert_eq!(occupied["legal"], false);
        }
        p.key("Enter");
        assert_eq!(p.s.board().unwrap(), occupied);
        p.key("Escape");
        p.key("Escape");
        let loss = review.shot(&format!("{name}Conceded"), &mut p.s);
        assert_eq!(loss["outcome"], "Loss");
        assert_eq!(loss["pieces"], occupied["pieces"]);
    }
    review.publish("StoneKeys");
}

#[test]
fn offline_welcome_tracks_live_hazards_and_expands_when_they_stop() {
    use quest::{input::GameOverlay, main_helpers::offline::apply_offline_xp, ui::game_common};

    // Use the original offline award on a temporary in-memory hero. The
    // save/resume tests cover the OS clock gap and persistence separately.
    fn wake(s: &mut Session) -> String {
        s.state.last_save_time = quest::chrono::Utc::now().timestamp() - 3600;
        let report = apply_offline_xp(&mut s.state, &s.haven).unwrap();
        let xp = game_common::format_number(report.xp_gained);
        s.ui.overlay = GameOverlay::OfflineWelcome { report };
        xp
    }

    let mut review = TrialReview::default();
    for (kind, label, motion) in [
        (Kind::FlappyBird, "Sky", "scroll"),
        (Kind::Snake, "Snake", "body"),
        (Kind::RunicShift, "Sigils", "rise"),
        (Kind::Jezzball, "Containment", "balls"),
    ] {
        let mut p = Play::enter(&kind, 3);
        p.key("SpaceBar");
        p.s.realtime(45);
        let xp = wake(&mut p.s);
        let before = review.shot(label, &mut p.s);
        assert_eq!(before["alert"]["mode"], "OfflineWelcome");
        assert_eq!(before["alert"]["xp"], xp);
        assert_eq!(before["alert"]["hints"][0]["key"], "Any key");
        p.s.realtime(100);
        let mut after = p.s.panel()["board"].take();
        assert_ne!(before[motion], after[motion], "{label} froze on wake");
        assert_eq!(after["alert"], before["alert"]);
        after.as_object_mut().unwrap().remove("alert");
        p.s.input("Escape");
        assert_eq!(p.s.panel()["board"], after, "dismissal also forfeited");
    }
    review.publish("TrialWake");

    for (kind, keys) in [
        (Kind::FlappyBird, &[][..]),
        (Kind::Snake, &["SpaceBar", "Escape"][..]),
        (Kind::Chess, &[][..]),
    ] {
        let mut p = Play::enter(&kind, 0);
        for key in keys {
            p.key(key);
        }
        let xp = wake(&mut p.s);
        let full = p.s.panel()["decision"].take();
        assert_eq!(full["mode"], "OfflineWelcome");
        assert_eq!(full["xp"], xp);
        assert_eq!(full["stats"][0]["label"], "XP gained");
        assert_eq!(full["lines"][0]["label"], "Offline rate");
    }

    // A previously moving game can stop before the player responds.
    let mut p = Play::enter(&Kind::Snake, 3);
    p.key("SpaceBar");
    let xp = wake(&mut p.s);
    assert_eq!(p.s.panel()["board"]["alert"]["xp"], xp);
    for _ in 0..100 {
        if p.done() {
            break;
        }
        p.s.realtime(100);
    }
    assert!(p.done());
    assert_eq!(p.s.panel()["decision"]["xp"], xp);
    p.s.input("Enter");
    let board = p.s.panel()["board"].take();
    assert_eq!(board["outcome"], "Loss");
    assert_eq!(board["closeInMs"], -1, "dismissal started result cooldown");
}

#[test]
fn notices_preserve_the_live_round_and_exact_input_priority() {
    use quest::{TickEvent, TickResult};

    let mut review = TrialReview::default();
    for (kind, label, motion) in [
        (Kind::FlappyBird, "Sky", "scroll"),
        (Kind::Snake, "Snake", "body"),
        (Kind::RunicShift, "Sigils", "rise"),
        (Kind::Jezzball, "Containment", "balls"),
    ] {
        let mut p = Play::enter(&kind, 3);
        let s = &mut p.s;
        s.input("Text: ");
        s.realtime(45);
        let live = s.panel()["board"].take();
        assert_eq!(live["waiting"], false);
        s.finish_tick(&mut TickResult {
            events: vec![TickEvent::HavenDiscovered],
            achievement_modal_ready: vec![AchievementId::Level10],
            ..Default::default()
        });
        let discovery = review.shot(&format!("{label}Discovery"), s);
        assert_eq!(discovery["alert"]["mode"], "HavenDiscovery");
        assert_eq!(discovery["alert"]["hints"][0]["key"], "Enter / Esc");
        assert_eq!(discovery["kind"], live["kind"]);
        s.input("Text: ");
        assert_eq!(
            s.panel()["board"],
            discovery,
            "Space cannot dismiss a discovery"
        );
        s.realtime(100);
        let moving = s.panel()["board"].take();
        assert_ne!(moving[motion], live[motion], "{label} stopped advancing");
        s.input("Escape");
        assert_eq!(s.panel()["board"]["forfeit"], false);
        s.finish_tick(&mut TickResult::default());
        let mut achievement = review.shot(&format!("{label}Honor"), s);
        assert_eq!(achievement["alert"]["mode"], "AchievementUnlocked");
        assert_eq!(
            achievement["alert"]["hints"][0]["key"],
            "Enter / Esc / Space"
        );
        s.input("Left");
        assert_eq!(
            s.panel()["board"],
            achievement,
            "arrow slipped through the notice"
        );
        s.input("Text: ");
        achievement.as_object_mut().unwrap().remove("alert");
        assert_eq!(
            s.panel()["board"],
            achievement,
            "dismissal also played the round"
        );
        if let Game::FlappyBird(game) = p.game() {
            assert!(!game.flap_queued, "dismissal queued a second flap");
        }
    }
    // Before take-off, at a concession pause, or in a turn-based match,
    // there is no moving hazard. Keep all of the normal decision detail.
    for (kind, keys) in [
        (Kind::FlappyBird, &[][..]),
        (Kind::Snake, &["SpaceBar", "Escape"][..]),
        (Kind::Chess, &[][..]),
    ] {
        let mut p = Play::enter(&kind, 0);
        for key in keys {
            p.key(key);
        }
        let before = p.s.panel()["board"].take();
        p.s.finish_tick(&mut TickResult {
            achievement_modal_ready: vec![AchievementId::Level10],
            ..Default::default()
        });
        assert_eq!(p.s.panel()["decision"]["mode"], "AchievementUnlocked");
        p.s.input("Enter");
        assert_eq!(p.s.panel()["board"], before);
    }

    for kind in [Kind::Morris, Kind::Chess] {
        let mut p = Play::enter(&kind, 0);
        p.key("Escape");
        let pending = review.shot(&format!("{kind:?}Concede"), &mut p.s);
        assert_eq!(pending["forfeit"], true);
        p.key("Enter");
        let mut stayed = pending.clone();
        stayed["forfeit"] = false.into();
        assert_eq!(p.s.panel()["board"], stayed, "staying also played a move");
        p.key("Enter");
        if let Game::Chess(g) = p.game() {
            assert!(g.selected_square.is_some());
            p.key("Up");
            p.key("Enter");
        }
        let next = review.shot(&format!("{kind:?}Reply"), &mut p.s);
        assert_eq!(next["ai"], true);
        assert_ne!(next["pieces"], pending["pieces"]);
        p.key("Escape");
        assert_eq!(
            p.s.panel()["board"]["forfeit"],
            false,
            "AI still has the turn"
        );
        p.wait_for_ai();
        p.key("Escape");
        p.key("Escape");
        let loss = review.shot(&format!("{kind:?}Forfeit"), &mut p.s);
        assert_eq!(loss["outcome"], "Loss");
        assert_eq!(loss["reward"], "No reward");
        assert_eq!(loss["forfeit"], true);
        assert_eq!(
            loss["payout"],
            serde_json::json!({"prestige":0,"fishing":0,"xp":0,"stormglass":0})
        );
    }
    for (kind, label) in [
        (Kind::FlappyBird, "SkyLives"),
        (Kind::Jezzball, "ContainmentLives"),
    ] {
        let mut s = Session::new();
        s.state
            .challenge_menu
            .add_challenge(create_challenge(&kind));
        s.input("Tab");
        s.input("Enter");
        let menu = review.shot(label, &mut s);
        for tier in menu["tiers"].as_array().unwrap() {
            assert!(tier["extra"].as_str().unwrap().contains("3 lives"));
        }
    }
    review.publish("TrialDetails");
}

// Populate the other invitation slots to keep the real, randomly shuffled
// offer deterministic in membership. The order of the three offers may vary.
fn open_paid_trial(s: &mut Session, target: &str) {
    use quest::stormglass::types::INVOKE_TRIAL_COST;
    s.state.stormglass_discovered = true;
    s.state.stormglass = INVOKE_TRIAL_COST;
    for kind in [
        Kind::Chess,
        Kind::Morris,
        Kind::Gomoku,
        Kind::Minesweeper,
        Kind::Go,
        Kind::Jezzball,
        Kind::RunicShift,
        Kind::Sudoku,
        Kind::ShardFusion,
        Kind::VaultWarden,
    ] {
        s.state
            .challenge_menu
            .add_challenge(create_challenge(&kind));
    }
    let pending = s.state.challenge_menu.challenges.len();
    for key in ["G", "Enter", "Y"] {
        s.input(key);
    }
    assert_eq!(s.state.stormglass, 0);
    std::thread::sleep(Duration::from_millis(225)); // Real skip floor
    s.input("SpaceBar");
    let menu = s.panel();
    assert_eq!(menu["exchange"]["phase"], "InvokeTrial");
    let index = menu["exchange"]["items"]
        .as_array()
        .unwrap()
        .iter()
        .position(|item| item["trialKind"] == target)
        .unwrap();
    for _ in 0..index {
        s.input("Down");
    }
    s.input("Enter");
    assert_eq!(s.state.challenge_menu.challenges.len(), pending + 1);
    assert_eq!(s.state.challenge_menu.selected_index, 0);
    for _ in 0..pending {
        s.input("Down");
    }
    s.input("Enter");
    assert!(s.state.challenge_menu.viewing_detail);
    assert_eq!(s.state.challenge_menu.selected_index, pending);
}

#[test]
#[ignore = "real paid trials, collision, concession and terminal cooldown"]
fn paid_trial_receipts_cover_collision_and_forfeit_without_a_refund() {
    let mut review = TrialReview::default();
    for (label, concede) in [("Loss", false), ("Forfeit", true)] {
        let mut s = Session::new();
        open_paid_trial(&mut s, "Snake");
        s.input("Enter");
        s.input("SpaceBar");
        if concede {
            s.input("Escape");
            s.input("Escape");
        } else {
            // The initial heading leads straight into a wall.
            for _ in 0..200 {
                s.realtime(100);
                if s.state.active_minigame.as_ref().unwrap().has_game_result() {
                    break;
                }
            }
        }
        s.input("Enter");
        let gate = review.shot(&format!("{label}Result"), &mut s);
        assert_eq!(gate["kind"], "Snake");
        assert_eq!(gate["outcome"], "Loss");
        assert_eq!(gate["forfeit"], concede);
        let wait = gate["closeInMs"].as_u64().unwrap();
        std::thread::sleep(Duration::from_millis(wait + 5));
        let slip = review.settle(&format!("{label}Receipt"), &mut s);
        assert_eq!(slip["kind"], "Snake");
        assert_eq!(slip["outcome"], "Loss");
        assert_eq!(slip["forfeit"], concede);
        assert_eq!(slip["message"].as_str().unwrap().is_empty(), concede);
        assert_eq!(slip["reward"], "No reward");
        assert_eq!(
            slip["payout"],
            serde_json::json!({"prestige":0,"fishing":0,"stormglass":0,"xp":0})
        );
        assert_eq!(s.state.stormglass, 0);
        assert_eq!(s.achievements.total_minigame_wins, 0);
        s.step();
        let tick: serde_json::Value = serde_json::from_slice(s.frame.as_bytes()).unwrap();
        assert_eq!(tick["receipt"]["forfeit"], concede);
        s.process_input(Some("A"), 0, false);
        assert!(s.ui.receipt.is_none());
        assert!(s.panel()["achievements"].is_object());
        s.process_input(Some("Escape"), 0, false);
        let returned: serde_json::Value = serde_json::from_slice(s.frame.as_bytes()).unwrap();
        assert!(returned["panel"].is_null() && returned["receipt"].is_null());
        assert_eq!(s.state.stormglass, 0);
    }
    review.publish("TrialReceipts");
}

#[test]
#[ignore = "Earn Master Tablet prizes with real controls, including the two-key result cooldown"]
fn effective_rewards_match_the_actual_claim() {
    use quest::challenges::RuneDifficulty;
    let mut review = TrialReview::default();
    let master = RuneDifficulty::ALL
        .iter()
        .position(|v| *v == RuneDifficulty::Master)
        .unwrap();
    for (label, rank, glass) in [
        ("First", 1, false),
        ("Near", MAX_FISHING_RANK - 1, true),
        ("Full", MAX_FISHING_RANK, true),
    ] {
        let mut won = false;
        for _ in 0..8 {
            let mut s = Session::new();
            // Only pre-existing account progress is varied. Generate every
            // tablet via the real invitation and solve it using public clues.
            s.state.fishing.rank = rank;
            s.state.stormglass_discovered = glass;
            // Ranks above 30 need the last tier of the Fishing Dock.
            s.haven
                .rooms
                .insert(quest::haven::HavenRoomId::FishingDock, 4);
            if label == "Near" {
                open_paid_trial(&mut s, "Rune");
            } else {
                s.state
                    .challenge_menu
                    .add_challenge(create_challenge(&Kind::Rune));
                s.input("Tab");
                s.input("Enter");
            }
            for _ in 0..master {
                s.input("Down");
            }
            let mut sample = TrialReview::default();
            let menu = sample.shot(&format!("{label}Offer"), &mut s);
            let tier = &menu["tiers"][master];
            s.input("Enter");
            let live = sample.shot(&format!("{label}Board"), &mut s);
            assert_eq!(live["reward"], tier["reward"]);
            assert_eq!(live["rewardCap"], tier["rewardCap"]);
            assert!(live["payout"].is_null());
            let mut p = Play {
                s,
                elapsed: 0,
                frame: 0,
                presses: 0,
                tape: None,
            };
            super::puzzles::tablet(&mut p);
            p.acknowledge();
            let mut s = p.s;
            let result = sample.shot(&format!("{label}Win"), &mut s);
            if result["outcome"] != "Win" {
                continue;
            }
            assert!(s.state.game_over_shown_at.is_none());
            let payout = &result["payout"];
            let displayed = result["reward"].as_str().unwrap();
            if glass {
                assert!(displayed.contains("Stormglass"));
                assert!(result["xpBasis"].is_null());
                assert!(result["rewardCap"]
                    .as_str()
                    .unwrap()
                    .contains(&MAX_FISHING_RANK.to_string()));
                assert!(result["baseReward"]
                    .as_str()
                    .unwrap()
                    .contains("+2 Fish Ranks"));
                assert_eq!(displayed.contains("+1 Fish Rank"), rank < MAX_FISHING_RANK);
                assert_eq!(displayed.contains("Fish Rank"), rank < MAX_FISHING_RANK);
            } else {
                assert!(result["xpBasis"]
                    .as_str()
                    .unwrap()
                    .contains("% of level XP"));
                assert!(displayed.contains("XP") && !displayed.contains('%'));
                assert!(displayed.contains("+2 Fish Ranks"));
                assert!(result["rewardCap"].is_null());
            }
            let before = (
                s.state.prestige_rank,
                s.state.fishing.rank,
                s.state.stormglass,
                s.state.character_xp,
            );
            s.input("Enter");
            s.input("Enter");
            assert!(s.state.active_minigame.is_some());
            assert_eq!(s.state.character_xp, before.3);
            assert_eq!(s.state.stormglass, before.2);
            let wait = s.panel()["board"]["closeInMs"].as_u64().unwrap();
            std::thread::sleep(Duration::from_millis(wait + 5));
            let ready = sample.shot(&format!("{label}Claim"), &mut s);
            assert_eq!(ready["closeInMs"], 0);
            assert_eq!(ready["payout"], *payout);
            let slip = sample.settle(&format!("{label}Receipt"), &mut s);
            assert_eq!(slip["kind"], "Rune");
            assert_eq!(slip["outcome"], "Win");
            assert_eq!(slip["forfeit"], false);
            assert_eq!(slip["payout"], *payout);
            assert_eq!(slip["reward"], ready["reward"]);
            assert!(s.state.active_minigame.is_none());
            assert_eq!(payout["prestige"], s.state.prestige_rank - before.0);
            assert_eq!(payout["fishing"], s.state.fishing.rank - before.1);
            assert_eq!(payout["stormglass"], s.state.stormglass - before.2);
            assert_eq!(payout["xp"], s.state.character_xp - before.3);
            assert_eq!(s.achievements.total_minigame_wins, 1);
            if !glass {
                // The terminal batches the first achievement for half a second.
                // Its automatic popup takes priority without eating the receipt.
                // Quest holds the popup back while the hero fishes, and a tick
                // during the puzzle can find a pond.
                std::thread::sleep(Duration::from_millis(525));
                s.state.active_fishing = None;
                s.step();
                let modal: serde_json::Value = serde_json::from_slice(s.frame.as_bytes()).unwrap();
                assert_eq!(modal["panel"]["decision"]["mode"], "AchievementUnlocked");
                assert!(modal["receipt"].is_null());
                s.process_input(Some("Enter"), 0, false);
                let shown: serde_json::Value = serde_json::from_slice(s.frame.as_bytes()).unwrap();
                assert!(shown["panel"].is_null());
                assert_eq!(shown["receipt"]["payout"], *payout);
                assert_eq!(s.achievements.total_minigame_wins, 1);
                sample.0.insert("AfterHonor".into(), shown);
            }
            review.0.extend(sample.0);
            won = true;
            break;
        }
        assert!(won, "expected a solved Master tablet for {label}");
    }
    review.publish("TrialPrizes");
}

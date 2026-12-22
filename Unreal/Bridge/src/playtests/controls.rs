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
    macro_rules! check {
        ($($kind:ident:$result:ident),+) => {
            $({
                let mut p=Play::enter(&Kind::$kind,0);
                p.tap("Escape",1);
                let Game::$kind(g)=p.game() else {unreachable!()};
                assert!(g.waiting_to_start && !g.forfeit_pending);
                p.tap("SpaceBar",1);
                p.tap("Escape",1);
                let Game::$kind(g)=p.game() else {unreachable!()};
                assert!(!g.waiting_to_start && g.forfeit_pending && !p.done());
                p.key("Escape");
                let Game::$kind(g)=p.game() else {unreachable!()};
                assert_eq!(g.game_result,Some($result::Loss));
            })+
        };
    }
    check!(FlappyBird:FlappyBirdResult,RunicShift:RunicShiftResult,
           Snake:SnakeResult,Jezzball:JezzballResult);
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
    let before = crate::boards::view(&p.s.state).unwrap();
    assert_eq!(before["count"], 2);
    p.key("Escape");
    p.key("Escape");
    let after = crate::boards::view(&p.s.state).unwrap();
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
fn skyward_waits_then_pauses_for_forfeit_and_consumes_a_retry_on_collision() {
    let mut p = Play::enter(&Kind::FlappyBird, 0);
    p.tap("Escape", 10);
    assert!(bird(&p).waiting_to_start && !bird(&p).forfeit_pending);
    assert_eq!(bird(&p).tick_count, 0);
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
#[ignore = "use all retries, then wait for the real result cooldown"]
fn exhausted_retries_never_pay_a_reward() {
    let mut p = Play::enter(&Kind::FlappyBird, 0);
    for _ in 0..=bird(&p).lives {
        assert!(bird(&p).waiting_to_start);
        p.tap("SpaceBar", 60);
    }
    assert_eq!(bird(&p).lives, 0);
    assert!(!p.finish("Crash", AchievementId::FlappyNovice));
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

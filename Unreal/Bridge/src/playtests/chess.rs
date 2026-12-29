//! Use Quest's corrected legal move list and chess-engine's board analysis.
//! Execute the selected move through the same arrows and Enter as the HUD.
use super::*;
use quest::challenges::chess::rules::legal_moves;
use quest::chess_engine::{Board, Color, Evaluate, Move, Position};

match_test!(hooded_challenger, "Chess", Chess, 0, ChessNovice, chess);

fn square(pos: Position) -> (u8, u8) {
    (pos.get_col() as u8, pos.get_row() as u8)
}
fn screen((file, rank): (u8, u8)) -> (usize, usize) {
    (7 - rank as usize, file as usize)
}

// Prefer a forced mate to material. Try captures first to speed up pruning.
fn search(b: &Board, depth: u8, mut alpha: f64, beta: f64) -> f64 {
    let color = b.get_turn_color();
    if depth == 0 {
        return b.value_for(color);
    }
    let mut moves = legal_moves(b);
    if moves.is_empty() {
        return if b.is_in_check(color) {
            -10000. - f64::from(depth)
        } else {
            0.
        };
    }
    moves.sort_by_key(|m| !matches!(m,Move::Piece(_,to) if b.get_piece(*to).is_some()));
    let mut best = f64::NEG_INFINITY;
    for mv in moves {
        let next = b.apply_eval_move(mv);
        best = best.max(-search(&next, depth - 1, -beta, -alpha));
        alpha = alpha.max(best);
        if alpha >= beta {
            break;
        }
    }
    best
}

fn choose(board: &Board, seen: &[Board]) -> Move {
    let mut best = (f64::NEG_INFINITY, Move::Resign);
    for mv in legal_moves(board) {
        let next = board.apply_eval_move(mv);
        let repeated = seen.iter().filter(|&&b| b == next).count();
        let incentive = if next.is_in_check(Color::Black) {
            2.
        } else {
            0.
        } - repeated as f64 * 20.;
        let v = -search(&next, 3, f64::NEG_INFINITY, -best.0 + incentive) + incentive;
        if v > best.0 {
            best = (v, mv);
        }
    }
    best.1
}

fn chess(p: &mut Play) {
    let mut seen = Vec::new();
    while !p.done() {
        p.wait_for_ai();
        if p.done() {
            break;
        }
        let Game::Chess(g) = p.game() else {
            unreachable!()
        };
        assert!(g.is_player_turn() && g.player_is_white);
        assert!(seen.len() < 100, "No decisive move in 100 turns");
        let mv = choose(&g.board, &seen);
        let after = g.board.apply_eval_move(mv);
        seen.push(after);
        let (from, to) = match mv {
            Move::Piece(a, b) => (square(a), square(b)),
            Move::KingSideCastle => ((4, 0), (6, 0)),
            Move::QueenSideCastle => ((4, 0), (2, 0)),
            Move::Resign => panic!("Expected a legal move"),
        };
        let n = g.move_history.len();
        assert!(g.selected_square.is_none());
        assert_eq!(
            g.board
                .get_piece(Position::new(from.1 as i32, from.0 as i32))
                .unwrap()
                .get_color(),
            Color::White
        );
        p.go_to(screen(g.cursor), screen(from), 3);
        p.tap("Enter", 6);
        let Game::Chess(g) = p.game() else {
            unreachable!()
        };
        assert_eq!(
            g.cursor, from,
            "Chess move {mv:?} after {:?}",
            g.move_history
        );
        assert_eq!(
            g.selected_square,
            Some(from),
            "Chess move {mv:?} after {:?}",
            g.move_history
        );
        assert!(g.legal_move_destinations.contains(&to));
        p.go_to(screen(from), screen(to), 3);
        p.key("Enter");
        let Game::Chess(g) = p.game() else {
            unreachable!()
        };
        assert_eq!(g.last_move, Some((from, to)));
        assert_eq!(g.move_history.len(), n + 1);
        let live = g.board;
        let hud = p.board();
        let index = |(file, rank): (u8, u8)| usize::from((7 - rank) * 8 + file);
        assert_eq!(hud["pieces"][index(from)], 0);
        assert!(hud["pieces"][index(to)].as_i64().unwrap() > 0);
        assert_eq!(hud["inCheck"], after.is_in_check(after.get_turn_color()));
        assert_eq!(hud["turnWhite"], after.get_turn_color() == Color::White);
        assert_eq!(g.board, live);
        assert_eq!(g.board, after);
        if p.done() {
            assert!(
                legal_moves(&after).is_empty()
                    || (after.has_insufficient_material(Color::White)
                        && after.has_insufficient_material(Color::Black))
            );
        } else {
            assert!(g.ai_thinking);
        }
        p.frames(6);
    }
    if let Game::Chess(g) = p.game() {
        eprintln!("Chess: {}", g.move_history.join(" "));
    }
}

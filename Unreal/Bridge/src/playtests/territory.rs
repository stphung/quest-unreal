//! A simple human-side Go player. The built-in opponent gets its original
//! search budget and the full think delay. Only the public board is examined.
use super::*;
use quest::challenges::go::{
    calculate_score, get_legal_moves,
    logic::{count_liberties, get_group},
    make_move, GoGame, GoMove, Stone, BOARD_SIZE,
};

match_test!(territory_control, "Go", Go, 0, GoNovice, territory);

fn breathing_room(g: &GoGame) -> i32 {
    let mut seen = [[false; BOARD_SIZE]; BOARD_SIZE];
    let mut total = 0;
    for (r, row) in g.board.iter().enumerate() {
        for (c, &cell) in row.iter().enumerate() {
            if seen[r][c] || cell.is_none() {
                continue;
            }
            let group = get_group(&g.board, r, c);
            for &(i, j) in &group {
                seen[i][j] = true;
            }
            let liberties = count_liberties(&g.board, &group);
            let strength = match liberties {
                0 | 1 => -8,
                2 => 1,
                3 => 4,
                4 => 6,
                _ => 8,
            };
            let side = if cell == Some(Stone::Black) { 1 } else { -1 };
            total += side * (strength + 7) * group.len() as i32;
        }
    }
    total
}

fn choose(g: &GoGame, turn: usize) -> GoMove {
    let (black, white) = calculate_score(&g.board);
    if (g.consecutive_passes > 0 && black > white) || turn > 100 {
        return GoMove::Pass;
    }
    let moves = get_legal_moves(g);
    let mut best = (i32::MIN, GoMove::Pass);
    let current = breathing_room(g);
    for mv in moves {
        let GoMove::Place(r, c) = mv else {
            continue;
        };
        let mut test = g.clone();
        assert!(make_move(&mut test, mv));
        let captures = test.captured_by_black - g.captured_by_black;
        let value = breathing_room(&test) - current;
        let distance = r.abs_diff(BOARD_SIZE / 2) + c.abs_diff(BOARD_SIZE / 2);
        let center = (BOARD_SIZE - distance) as i32;
        let mut score = value * 6 + (captures as i32) * 85 + center;
        if turn > 18 {
            let (a, b) = calculate_score(&test.board);
            score += ((a - b) - (black - white)).clamp(-8, 8) * 9;
        }
        if score > best.0 {
            best = (score, mv);
        }
    }
    if best.0 <= 0 && turn > 25 {
        GoMove::Pass
    } else {
        best.1
    }
}

fn territory(p: &mut Play) {
    let mut turns = 0;
    while !p.done() {
        p.wait_for_ai();
        if p.done() {
            break;
        }
        turns += 1;
        assert!(turns < 170);
        let Game::Go(g) = p.game() else {
            unreachable!()
        };
        assert_eq!(g.current_player, Stone::Black);
        match choose(g, turns) {
            GoMove::Place(r, c) => {
                p.go_to(g.cursor, (r, c), 2);
                p.tap("Enter", 6);
            }
            GoMove::Pass => p.tap("P", 8),
        }
    }
    if let Game::Go(g) = p.game() {
        let (black, white) = calculate_score(&g.board);
        eprintln!(
            "Go after {turns} player turns, score {black} vs {white}, captures {} vs {}",
            g.captured_by_black, g.captured_by_white
        );
        assert_eq!(g.consecutive_passes, 2);
    }
}

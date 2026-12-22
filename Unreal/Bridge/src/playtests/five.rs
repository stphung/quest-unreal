//! Play both ends of open lines, favoring an immediate winning placement.
use super::*;
use quest::challenges::gomoku::{GomokuGame, Player, BOARD_SIZE};

match_test!(five_in_a_row, "Gomoku", Gomoku, 0, GomokuNovice, gomoku);

fn weight(g: &GomokuGame, r: usize, c: usize) -> i32 {
    let mut score = -(r.abs_diff(BOARD_SIZE / 2) as i32 + c.abs_diff(BOARD_SIZE / 2) as i32);
    for (dr, dc) in [(1, 0), (0, 1), (1, 1), (1, -1)] {
        'line: for start in -4..=0 {
            let mut black = 0;
            let mut white = 0;
            for d in start..start + 5 {
                let row = (r as i32 + d * dr) as usize;
                let col = (c as i32 + d * dc) as usize;
                if row >= BOARD_SIZE || col >= BOARD_SIZE {
                    continue 'line;
                }
                match g.board[row][col] {
                    Some(Player::Human) => black += 1,
                    Some(Player::Ai) => white += 1,
                    None => {}
                }
            }
            if white == 0 {
                score += [0, 3, 45, 700, 5_000_000][black];
            }
            if black == 0 {
                score += [0, 2, 28, 550, 100_000][white];
            }
        }
    }
    score
}

fn gomoku(p: &mut Play) {
    while !p.done() {
        p.wait_for_ai();
        if p.done() {
            break;
        }
        let Game::Gomoku(g) = p.game() else {
            unreachable!()
        };
        assert_eq!(g.current_player, Player::Human);
        let to = (0..BOARD_SIZE)
            .flat_map(|r| (0..BOARD_SIZE).map(move |c| (r, c)))
            .filter(|&(r, c)| g.is_valid_move(r, c))
            .max_by_key(|&(r, c)| weight(g, r, c))
            .unwrap();
        let next = g.move_history.len() + 1;
        p.go_to(g.cursor, to, 3);
        p.key("Enter");
        let Game::Gomoku(g) = p.game() else {
            unreachable!()
        };
        assert_eq!(g.move_history.len(), next);
        assert_eq!(g.board[to.0][to.1], Some(Player::Human));
        p.frames(7);
    }
    if let Game::Gomoku(g) = p.game() {
        if let Some(line) = &g.winning_line {
            assert!(line.len() >= 5);
            let side = g.board[line[0].0][line[0].1].unwrap();
            assert!(line.iter().all(|&(r, c)| g.board[r][c] == Some(side)));
        } else {
            assert_eq!(g.move_history.len(), BOARD_SIZE * BOARD_SIZE);
        }
    }
}

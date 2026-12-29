//! Morris cursor navigation isn't rectangular. Find a legal route over the
//! original cursor graph for each placement, slide and removal.
use super::*;
use quest::challenges::morris::{
    logic::{apply_move, get_legal_moves},
    CursorDirection, MorrisGame, MorrisMove, MorrisResult, Player, ADJACENCIES, MILLS,
};

match_test!(the_millkeeper, "Morris", Morris, 0, MorrisNovice, morris);

fn move_cursor(p: &mut Play, target: usize) {
    let Game::Morris(g) = p.game() else {
        unreachable!()
    };
    let mut seen = [false; ADJACENCIES.len()];
    seen[g.cursor] = true;
    let mut queue = VecDeque::from([(g.clone(), Vec::new())]);
    while let Some((g, keys)) = queue.pop_front() {
        if g.cursor == target {
            for key in keys {
                p.tap(key, 3);
            }
            let Game::Morris(live) = p.game() else {
                unreachable!()
            };
            assert_eq!(live.cursor, target);
            return;
        }
        use CursorDirection::*;
        for (dir, key) in [(Up, "Up"), (Right, "Right"), (Down, "Down"), (Left, "Left")] {
            let mut next = g.clone();
            next.move_cursor(dir);
            if !seen[next.cursor] {
                seen[next.cursor] = true;
                let mut path = keys.clone();
                path.push(key);
                queue.push_back((next, path));
            }
        }
    }
    panic!("Cursor cannot reach Morris node {target}");
}

// All move search runs on disposable boards, with Quest's own move generator.
// Favor material, room to slide and the opportunity to complete a mill.
fn value(g: &MorrisGame, side: Player) -> i32 {
    let mut score = 150 * i32::from(g.pieces_to_place_for(side));
    for (i, &square) in g.board.iter().enumerate() {
        if square == Some(side) {
            score += 150
                + ADJACENCIES[i]
                    .iter()
                    .filter(|&&n| g.board[n].is_none())
                    .count() as i32
                    * 3;
        }
    }
    for mill in MILLS {
        let cells = mill.map(|i| g.board[i]);
        if cells.iter().all(|&c| c.is_none() || c == Some(side)) {
            score += [0, 1, 18, 22][cells.iter().flatten().count()];
        }
    }
    score
}

fn search(g: &MorrisGame, depth: u8, mut alpha: i32, mut beta: i32) -> i32 {
    if let Some(res) = g.game_result {
        let v = 10000 + i32::from(depth);
        return if res == MorrisResult::Win { v } else { -v };
    }
    if depth == 0 && !g.must_capture {
        return value(g, Player::Human) - value(g, Player::Ai);
    }
    let human = g.current_player == Player::Human;
    let mut best = if human { i32::MIN } else { i32::MAX };
    for mv in get_legal_moves(g) {
        let mut next = g.clone();
        apply_move(&mut next, mv);
        let v = search(&next, depth.saturating_sub(1), alpha, beta);
        if human {
            best = best.max(v);
            alpha = alpha.max(best);
        } else {
            best = best.min(v);
            beta = beta.min(best);
        }
        if alpha >= beta {
            break;
        }
    }
    best
}

fn morris(p: &mut Play) {
    let mut history = Vec::new();
    let mut checked_cancel = false;
    while !p.done() {
        p.wait_for_ai();
        if p.done() {
            break;
        }
        let Game::Morris(g) = p.game() else {
            unreachable!()
        };
        assert_eq!(g.current_player, Player::Human);
        let (mv, expected) = get_legal_moves(g)
            .into_iter()
            .map(|mv| {
                let mut test = g.clone();
                apply_move(&mut test, mv);
                (mv, test)
            })
            .max_by_key(|(_, test)| {
                let repeats = history.iter().filter(|&&b| b == test.board).count() as i32;
                search(test, 3, i32::MIN, i32::MAX).saturating_sub(25 * repeats)
            })
            .expect("at least one legal Morris move");
        history.push(expected.board);
        assert!(history.len() < 140, "Morris players are cycling");
        let to = match mv {
            MorrisMove::Move { from, to } => {
                move_cursor(p, from);
                p.tap("Enter", 5);
                let Game::Morris(g) = p.game() else {
                    unreachable!()
                };
                assert_eq!(g.selected_position, Some(from));
                if !checked_cancel {
                    p.key("Escape");
                    let Game::Morris(g) = p.game() else {
                        unreachable!()
                    };
                    assert!(g.selected_position.is_none() && !g.forfeit_pending);
                    p.key("Escape");
                    let Game::Morris(g) = p.game() else {
                        unreachable!()
                    };
                    assert!(g.forfeit_pending);
                    p.key("SpaceBar");
                    p.key("Enter");
                    let Game::Morris(g) = p.game() else {
                        unreachable!()
                    };
                    assert!(!g.forfeit_pending && g.selected_position == Some(from));
                    checked_cancel = true;
                }
                to
            }
            MorrisMove::Place(to) | MorrisMove::Capture(to) => to,
        };
        move_cursor(p, to);
        p.key("Enter");
        let Game::Morris(live) = p.game() else {
            unreachable!()
        };
        assert_eq!(live.board, expected.board);
        assert_eq!(live.must_capture, expected.must_capture);
        assert_eq!(live.pieces_on_board, expected.pieces_on_board);
        p.frames(6);
    }
}

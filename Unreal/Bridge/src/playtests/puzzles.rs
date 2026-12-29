//! Puzzle players. They read the same exposed clues as a human player.
//! Neither hidden mines, the tablet's answer nor Sudoku's stored solution
//! are consulted. The final checks come only from Quest and its awards.
use super::*;
use quest::challenges::{
    minesweeper::{logic::get_neighbors, MinesweeperGame},
    rune::calculate_feedback,
    runic_lights::{process_input as press, RunicLightsInput as Press},
    vault_warden::{process_input as walk, VaultWardenGame, VaultWardenInput as Walk},
};
use std::collections::HashSet;

type Cell = (usize, usize);

match_test!(
    runic_lights,
    "Lights",
    RunicLights,
    3,
    RunicLightsMaster,
    lights
);
match_test!(ancient_tablet, "Tablet", Rune, 3, RuneMaster, tablet);
match_test!(
    trap_detection,
    "Traps",
    Minesweeper,
    0,
    MinesweeperNovice,
    traps
);
match_test!(
    vault_warden,
    "Vault",
    VaultWarden,
    1,
    VaultWardenApprentice,
    vault
);
match_test!(
    sigil_matrix,
    "Matrix",
    Sudoku,
    1,
    SigilMatrixApprentice,
    matrix
);

fn lights(p: &mut Play) {
    let Game::RunicLights(g) = p.game() else {
        unreachable!()
    };
    // First-row guesses determine the rest. Chase every lit tile down
    // the board. Use the game's own cross toggle and move limit on copies.
    let plan = (0..1usize << g.size)
        .filter_map(|first| {
            let mut scratch = g.clone();
            let mut keys = vec![];
            for r in 0..g.size {
                for c in 0..g.size {
                    if scratch.game_result.is_some() {
                        break;
                    }
                    let flip = if r == 0 {
                        first & (1 << c) != 0
                    } else {
                        scratch.board[r - 1][c]
                    };
                    if !flip {
                        continue;
                    }
                    for (a, b, prev, next) in [
                        (scratch.cursor.0, r, Press::Up, Press::Down),
                        (scratch.cursor.1, c, Press::Left, Press::Right),
                    ] {
                        for _ in 0..a.abs_diff(b) {
                            press(&mut scratch, if a > b { prev } else { next });
                        }
                    }
                    press(&mut scratch, Press::Toggle);
                    keys.push((r, c));
                }
            }
            (scratch.lit_count() == 0).then_some(keys)
        })
        .min_by_key(Vec::len)
        .expect("solvable generated lights");
    eprintln!(
        "{}×{} lights solved in {} toggles, par {}, limit {}",
        g.size,
        g.size,
        plan.len(),
        g.par,
        g.move_limit
    );
    let mut cursor = g.cursor;
    for target in plan {
        p.go_to(cursor, target, 3);
        p.tap("SpaceBar", 9);
        cursor = target;
    }
}

pub(super) fn tablet(p: &mut Play) {
    let Game::Rune(g) = p.game() else {
        unreachable!()
    };
    let slots = g.num_slots;
    let colors = g.num_runes;
    let mut choices: Vec<_> = (0..colors.pow(slots as u32))
        .map(|mut i| {
            (0..slots)
                .map(|_| {
                    let n = i % colors;
                    i /= colors;
                    n
                })
                .collect::<Vec<_>>()
        })
        .filter(|choice| {
            g.allow_duplicates || (0..slots).all(|i| !choice[0..i].contains(&choice[i]))
        })
        .collect();
    while !p.done() {
        let Game::Rune(g) = p.game() else {
            unreachable!()
        };
        if let Some(row) = g.guesses.last() {
            choices.retain(|answer| calculate_feedback(&row.runes, answer) == row.feedback);
        }
        assert!(!choices.is_empty());
        let guess = if g.guesses.is_empty() {
            (0..slots).collect::<Vec<_>>()
        } else {
            // Prefer a guess that separates many possible feedback patterns.
            choices
                .iter()
                .step_by((choices.len() / 36).max(1))
                .min_by_key(|guess| {
                    let mut bins = vec![0u32; (slots + 1) * (slots + 1)];
                    for answer in choices.iter().step_by((choices.len() / 160).max(1)) {
                        use quest::challenges::rune::FeedbackMark::*;
                        let marks = calculate_feedback(guess, answer);
                        let bin = marks
                            .iter()
                            .map(|m| match m {
                                Exact => slots + 1,
                                Misplaced => 1,
                                Wrong => 0,
                            })
                            .sum::<usize>();
                        bins[bin] += 1;
                    }
                    bins.into_iter().map(|v| v * v).sum::<u32>()
                })
                .unwrap()
                .clone()
        };
        for (slot, &index) in guess.iter().enumerate() {
            if slot > 0 {
                p.tap("Right", 3);
            }
            let up = index + 1;
            let down = colors - index;
            for _ in 0..up.min(down) {
                p.tap(if up <= down { "Up" } else { "Down" }, 3);
            }
        }
        p.tap("Enter", 16);
    }
    if let Game::Rune(g) = p.game() {
        eprintln!(
            "Tablet guessed in {} / {} tries",
            g.guesses.len(),
            g.max_guesses
        );
    }
}

fn trap_choice(g: &MinesweeperGame) -> (Cell, &'static str) {
    // Each revealed number is a local constraint on its unknown neighbors.
    let mut groups: Vec<(Vec<Cell>, usize)> = vec![];
    for (r, row) in g.grid.iter().enumerate() {
        for (c, clue) in row.iter().enumerate() {
            if !clue.revealed {
                continue;
            }
            let mut hidden = vec![];
            let mut mines = clue.adjacent_mines as usize;
            for (i, j) in get_neighbors(r, c, g.height, g.width) {
                let tile = &g.grid[i][j];
                if tile.flagged {
                    mines -= 1;
                } else if !tile.revealed {
                    hidden.push((i, j));
                }
            }
            if !hidden.is_empty() {
                groups.push((hidden, mines));
            }
        }
    }
    let mut best = None;
    let mut fallback = None;
    let mut inspect = |cells: &[Cell], mines: usize| {
        for &(r, c) in cells {
            let d = g.cursor.0.abs_diff(r) + g.cursor.1.abs_diff(c);
            if mines == 0 || mines == cells.len() {
                let choice = (d, r, c, mines > 0);
                best =
                    Some(best.map_or(choice, |prev: (usize, usize, usize, bool)| prev.min(choice)));
            } else {
                let risk = (1000 * mines / cells.len(), d, r, c);
                fallback = Some(
                    fallback.map_or(risk, |before: (usize, usize, usize, usize)| {
                        before.min(risk)
                    }),
                );
            }
        }
    };
    for (a, n) in &groups {
        inspect(a, *n);
        for (b, m) in &groups {
            if b.len() >= a.len() || !b.iter().all(|p| a.contains(p)) {
                continue;
            }
            let rest = a
                .iter()
                .copied()
                .filter(|p| !b.contains(p))
                .collect::<Vec<_>>();
            inspect(&rest, n - m);
        }
    }
    if let Some((_, r, c, flag)) = best {
        return ((r, c), if flag { "F" } else { "Enter" });
    }
    // Ambiguous board: take a minimum-risk guess without inspecting the answer.
    let (_, _, r, c) = fallback.expect("unresolved frontier");
    ((r, c), "Enter")
}

fn traps(p: &mut Play) {
    p.tap("Enter", 14);
    while !p.done() {
        assert!(p.presses < 5000);
        let Game::Minesweeper(g) = p.game() else {
            unreachable!()
        };
        assert!(g.first_click_done);
        let (cell, action) = trap_choice(g);
        p.go_to(g.cursor, cell, 3);
        p.tap(action, 7);
    }
    if let Game::Minesweeper(g) = p.game() {
        eprintln!(
            "Traps {} flags at finish, {} total mines",
            g.flags_placed, g.total_mines
        );
    }
}

pub(super) fn vault_route(
    g: &VaultWardenGame,
    reached: impl Fn(&VaultWardenGame) -> bool,
) -> Option<Vec<&'static str>> {
    let mut queue = VecDeque::from([(g.clone(), vec![])]);
    let mut seen = HashSet::new();
    while let Some((node, path)) = queue.pop_front() {
        if reached(&node) {
            return Some(path);
        }
        for (key, step) in [
            ("Up", Walk::Up),
            ("Down", Walk::Down),
            ("Left", Walk::Left),
            ("Right", Walk::Right),
        ] {
            let mut next = node.clone();
            walk(&mut next, step);
            if next.player_pos == node.player_pos {
                continue;
            }
            let mut crates = next.crate_positions.clone();
            crates.sort_unstable();
            if !seen.insert((next.player_pos, crates)) {
                continue;
            }
            let mut sequence = path.clone();
            sequence.push(key);
            queue.push_back((next, sequence));
        }
    }
    None
}

fn vault(p: &mut Play) {
    let Game::VaultWarden(g) = p.game() else {
        unreachable!()
    };
    let plan = vault_route(g, |node| node.crates_on_goals() == node.total_crates())
        .expect("no solution on original Vault Warden board");
    eprintln!("Vault {} crates, {} moves", g.total_crates(), plan.len());
    for key in plan {
        p.tap(key, 6);
    }
    let Game::VaultWarden(g) = p.game() else {
        unreachable!()
    };
    assert_eq!(g.crates_on_goals(), g.total_crates());
    assert_eq!(g.attempts_remaining, g.attempts_max);
}

fn solve(board: &mut [[u8; 9]; 9]) -> bool {
    let mut best = None;
    for (r, row) in board.iter().enumerate() {
        for (c, cell) in row.iter().enumerate() {
            if *cell != 0 {
                continue;
            }
            let mut mask = 0u16;
            for i in 0..9 {
                for n in [
                    row[i],
                    board[i][c],
                    board[r / 3 * 3 + i / 3][c / 3 * 3 + i % 3],
                ] {
                    mask |= 1 << n;
                }
            }
            let options = (!mask) & 0x3fe;
            if options == 0 {
                return false;
            }
            let candidate = (options.count_ones(), r, c, options);
            best = Some(best.map_or(candidate, |prev: (u32, usize, usize, u16)| {
                prev.min(candidate)
            }));
        }
    }
    let Some((_, r, c, options)) = best else {
        return true;
    };
    for n in 1..=9 {
        if options & (1 << n) == 0 {
            continue;
        }
        board[r][c] = n;
        if solve(board) {
            return true;
        }
    }
    board[r][c] = 0;
    false
}

fn matrix(p: &mut Play) {
    let Game::Sudoku(g) = p.game() else {
        unreachable!()
    };
    let mut solution = g.board;
    let starting = g.board;
    let mut cursor = (g.cursor_row, g.cursor_col);
    assert!(solve(&mut solution));
    let mut checked = false;
    for (r, row) in solution.iter().enumerate() {
        for (c, &cell) in row.iter().enumerate() {
            if starting[r][c] != 0 {
                continue;
            }
            p.go_to(cursor, (r, c), 2);
            cursor = (r, c);
            if !checked {
                if let Some(other) = starting[r].iter().find(|&&n| n != 0) {
                    p.tap(&other.to_string(), 5);
                    let Game::Sudoku(state) = p.game() else {
                        unreachable!()
                    };
                    assert!(state.conflicts[r][c]);
                    p.tap("BackSpace", 5);
                    let Game::Sudoku(state) = p.game() else {
                        unreachable!()
                    };
                    assert!(!state.conflicts[r][c]);
                    checked = true;
                }
            }
            p.tap(&cell.to_string(), 7);
        }
    }
    assert!(checked && p.done());
}

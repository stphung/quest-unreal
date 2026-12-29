//! Arrange gems using the original pure slide and clear logic on scratch
//! copies of the visible grid. Only the keyboard can advance a live match.
use super::*;
use quest::challenges::{
    runic_shift::{
        logic::{process_input as action, tick_runic_shift, RunicShiftInput as Key},
        types::{BoardAnimation, RunicShiftGame, GRID_COLS, GRID_ROWS},
    },
    shard_fusion::{
        process_input, ShardFusionAnimState, ShardFusionGame, ShardFusionInput as Direction,
    },
};

match_test!(sigil_surge, "Surge", RunicShift, 0, SigilSurgeNovice, surge);
match_test!(
    shard_fusion,
    "Fusion",
    ShardFusion,
    0,
    ShardFusionNovice,
    fusion
);

fn settle(g: &mut RunicShiftGame) {
    loop {
        let ms = match &g.board_animation {
            Some(BoardAnimation::Swap(a)) => a.remaining_ms,
            Some(BoardAnimation::Fall(a)) => a.remaining_ms,
            Some(BoardAnimation::Rise(a)) => a.remaining_ms,
            None => g.clear_timer_ms,
        };
        if ms == 0 || g.game_result.is_some() {
            break;
        }
        // Stop before the next rise. Never request a new random row.
        tick_runic_shift(g, ms);
    }
}

fn next_swap(g: &RunicShiftGame, depth: u8) -> (i64, Option<(usize, usize)>) {
    let mut best = (0, None);
    for r in 0..GRID_ROWS {
        for c in 0..GRID_COLS - 1 {
            if g.grid[r][c] == g.grid[r][c + 1] {
                continue;
            }
            let mut after = g.clone();
            let mut steps = 0;
            for (a, b, back, forward) in [
                (g.cursor_row, r, Key::Up, Key::Down),
                (g.cursor_col, c, Key::Left, Key::Right),
            ] {
                for _ in 0..a.abs_diff(b) {
                    action(&mut after, if a > b { back } else { forward });
                    steps += 1;
                }
            }
            action(&mut after, Key::Swap);
            settle(&mut after);
            let mut rank = i64::from(after.clears - g.clears) * 5
                + i64::from(after.best_chain - g.best_chain) * 13
                + (i64::from(g.runes_at_or_above_target_line())
                    - i64::from(after.runes_at_or_above_target_line()))
                    * 15
                - steps;
            if after.target_zone_cleared() {
                rank += 500;
            } else if depth > 1 {
                rank += next_swap(&after, depth - 1).0 * 4 / 5;
            }
            if rank > best.0 {
                best = (rank, Some((r, c)));
            }
        }
    }
    best
}

fn surge(p: &mut Play) {
    p.tap("SpaceBar", 5);
    while !p.done() {
        assert!(p.elapsed < 180_000);
        let Game::RunicShift(g) = p.game() else {
            unreachable!()
        };
        if g.waiting_to_start {
            p.tap("SpaceBar", 8);
            continue;
        }
        if g.has_active_animation() || g.clear_timer_ms > 0 {
            p.frames(1);
            continue;
        }
        let Some((r, c)) = next_swap(g, 2).1 else {
            p.tap("R", 3);
            continue;
        };
        let (a, b) = (g.cursor_row, g.cursor_col);
        let travel_frames = (r.abs_diff(a) + c.abs_diff(b)) * 2;
        if (travel_frames as u64 * 1000 / FPS) + 80 + g.rise_accumulated_ms >= g.rise_interval_ms {
            p.frames(1);
            continue;
        }
        p.go_to((a, b), (r, c), 2);
        p.tap("SpaceBar", 4);
    }
    let Game::RunicShift(g) = p.game() else {
        unreachable!()
    };
    eprintln!(
        "Sigil Surge {} clears, {} matches, best chain {}, {} lives",
        g.clears, g.matches, g.best_chain, g.lives
    );
    assert_eq!(
        g.target_zone_cleared(),
        g.game_result == Some(quest::challenges::RunicShiftResult::Win)
    );
}

const SLIDES: [(&str, Direction); 4] = [
    ("Left", Direction::Left),
    ("Up", Direction::Up),
    ("Right", Direction::Right),
    ("Down", Direction::Down),
];

fn order(g: &ShardFusionGame) -> i64 {
    // Encourage a high, stable corner and a descending folded row of gems.
    let mut weight = 0;
    for (r, row) in g.board.iter().enumerate() {
        for (c, &v) in row.iter().enumerate() {
            let index = r * 4 + if r % 2 == 0 { c } else { 3 - c };
            weight += i64::from(v) * (16 - index as i64).pow(2);
        }
    }
    weight + g.board.iter().flatten().filter(|&&v| v == 0).count() as i64 * 600
}

// Only the later tick spawns a random tile. Reopen input on a scratch
// position for the second lookahead, keeping the same visible shards.
fn slide(g: &ShardFusionGame, direction: Direction) -> Option<ShardFusionGame> {
    use rand::SeedableRng;
    let mut next = g.clone();
    next.anim_state = ShardFusionAnimState::Idle;
    process_input(
        &mut next,
        direction,
        &mut rand::rngs::SmallRng::seed_from_u64(0),
    );
    (next.board != g.board).then_some(next)
}

fn slide_choice(g: &ShardFusionGame) -> &'static str {
    let mut best = (i64::MIN, "Left");
    for (key, direction) in SLIDES {
        let Some(first) = slide(g, direction) else {
            continue;
        };
        if first.highest_tile() >= first.difficulty.target_value() {
            return key;
        }
        let rank = order(&first);
        let mut follow = rank;
        for (_, direction) in SLIDES {
            if let Some(second) = slide(&first, direction) {
                follow = follow.max(order(&second));
            }
        }
        let score = 2 * rank + follow;
        if score > best.0 {
            best = (score, key);
        }
    }
    best.1
}

fn fusion(p: &mut Play) {
    let mut flashes = 0;
    while !p.done() {
        assert!(p.elapsed < 180_000);
        let Game::ShardFusion(g) = p.game() else {
            unreachable!()
        };
        match g.anim_state {
            ShardFusionAnimState::Idle => {
                let key = slide_choice(g);
                p.tap(key, 1);
            }
            ShardFusionAnimState::Flashing(_) => {
                assert!(!g.merged_cells.is_empty());
                flashes += 1;
                p.frames(1);
            }
            ShardFusionAnimState::Sliding(_) => {
                assert!(!g.slide_moves.is_empty());
                p.frames(1);
            }
        }
    }
    let Game::ShardFusion(g) = p.game() else {
        unreachable!()
    };
    assert!(flashes > 0);
    assert_eq!(
        g.highest_tile() >= g.difficulty.target_value(),
        g.game_result == Some(quest::challenges::ShardFusionResult::Win)
    );
    eprintln!(
        "Fusion highest {}, score {}, flash frames {flashes}",
        g.highest_tile(),
        g.score
    );
}

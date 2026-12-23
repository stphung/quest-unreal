//! Action challenges. All live changes use the same input and two clocks
//! as the viewport. Planning copies inspect visible positions and velocities.
use super::*;
use quest::challenges::{
    flappy::types::GAME_HEIGHT,
    jezzball::{
        logic::{process_input as wall_input, tick_jezzball, JezzballInput as Wall},
        types::JezzballGame,
    },
    snake::types::SnakeGame,
};

match_test!(skyward_gauntlet, "Sky", FlappyBird, 0, FlappyNovice, sky);
match_test!(serpents_path, "Snake", Snake, 3, SnakeMaster, snake);
match_test!(
    containment_breach,
    "Containment",
    Jezzball,
    0,
    ContainmentBreachNovice,
    containment
);

fn sky(p: &mut Play) {
    p.key("SpaceBar");
    let mut best = 0;
    while !p.done() {
        assert!(p.elapsed < 400_000);
        let Game::FlappyBird(g) = p.game() else {
            unreachable!()
        };
        best = best.max(g.score);
        // Aim the middle of the flap arc at the next unpassed opening.
        let target = g
            .pipes
            .iter()
            .find(|pipe| !pipe.passed)
            .map(|pipe| pipe.gap_center as f64)
            .unwrap_or(GAME_HEIGHT as f64 / 2.);
        let rise = g.flap_impulse.powi(2) / (2. * g.gravity);
        if g.waiting_to_start || g.bird_y >= target + rise / 2. {
            p.key("Up");
        }
        p.frames(1);
    }
    let Game::FlappyBird(g) = p.game() else {
        unreachable!()
    };
    eprintln!(
        "Gates {} / {}, remaining retries {}, prior high {best}",
        g.score, g.target_score, g.lives
    );
    assert_eq!(
        g.score >= g.target_score,
        g.game_result == Some(quest::challenges::FlappyBirdResult::Win)
    );
}

pub(super) fn direction(g: &SnakeGame) -> &'static str {
    let pos = |p: quest::challenges::snake::types::Position| (p.y as isize, p.x as isize);
    let mut blocked = vec![vec![false; g.grid_width as usize]; g.grid_height as usize];
    for segment in g.snake.iter().take(g.snake.len() - 1) {
        blocked[segment.y as usize][segment.x as usize] = true;
    }
    let mut queue = VecDeque::from([(pos(g.snake[0]), None)]);
    let mut tail_turn = None;
    let mut fallback = None;
    while let Some(((r, c), first)) = queue.pop_front() {
        for (key, dr, dc) in DIRS {
            let (nr, nc) = (r + dr, c + dc);
            if nr < 0
                || nr >= g.grid_height as isize
                || nc < 0
                || nc >= g.grid_width as isize
                || blocked[nr as usize][nc as usize]
            {
                continue;
            }
            blocked[nr as usize][nc as usize] = true;
            let turn = first.unwrap_or(key);
            fallback = Some(turn);
            if (nr, nc) == pos(g.food) {
                return turn;
            }
            if (nr, nc) == pos(*g.snake.back().unwrap()) {
                tail_turn = Some(turn);
            }
            queue.push_back(((nr, nc), Some(turn)));
        }
    }
    // When boxed in, follow the vacating tail and reassess after it moves.
    tail_turn.or(fallback).unwrap_or("Right")
}

fn snake(p: &mut Play) {
    p.key("SpaceBar");
    let mut last = None;
    while !p.done() {
        assert!(p.elapsed < 500_000);
        let Game::Snake(g) = p.game() else {
            unreachable!()
        };
        if last != Some(g.tick_count) {
            last = Some(g.tick_count);
            p.key(direction(g));
        }
        p.frames(1);
    }
    let Game::Snake(g) = p.game() else {
        unreachable!()
    };
    eprintln!(
        "Runes {} / {}, length {}",
        g.score,
        g.target_score,
        g.snake.len()
    );
    assert_eq!(
        g.score >= g.target_score,
        g.game_result == Some(quest::challenges::SnakeResult::Win)
    );
}

// Compare candidate cuts, including travel time to the pivot. Calling the
// original wall logic on a scratch copy preserves its exact rebound rules.
fn plan_wall(g: &JezzballGame, frame: u64) -> Vec<(&'static str, Wall)> {
    use Wall::*;
    let mut best = g.captured_percent;
    let mut answer = vec![];
    for rotate in [false, true] {
        let mut base = vec![];
        let mut first = g.clone();
        if rotate {
            base.push(("X", ToggleOrientation));
            wall_input(&mut first, ToggleOrientation);
        }
        let vertical = matches!(
            first.orientation,
            quest::challenges::jezzball::types::WallOrientation::Vertical
        );
        let w = g.grid_width;
        let h = g.grid_height;
        for line in 1..(if vertical { w - 1 } else { h - 1 }) {
            for at in [1, 2, 3] {
                let x = if vertical { line } else { w * at / 4 };
                let y = if vertical { h * at / 4 } else { line };
                if g.blocked[y as usize][x as usize] {
                    continue;
                }
                let mut moves = base.clone();
                for _ in 0..x.abs_diff(g.cursor.x) {
                    moves.push(if x < g.cursor.x {
                        ("Left", Left)
                    } else {
                        ("Right", Right)
                    });
                }
                for _ in 0..y.abs_diff(g.cursor.y) {
                    moves.push(if y < g.cursor.y {
                        ("Up", Up)
                    } else {
                        ("Down", Down)
                    });
                }
                let mut test = g.clone();
                let mut n = frame;
                for &(_, key) in &moves {
                    wall_input(&mut test, key);
                    tick_jezzball(&mut test, (n + 2) * 1000 / FPS - n * 1000 / FPS);
                    n += 2;
                }
                wall_input(&mut test, Select);
                while test.active_wall.is_some() {
                    tick_jezzball(&mut test, 100);
                }
                let rank = test.captured_percent - moves.len() as f64 * 0.032;
                if rank > best && test.lives == g.lives {
                    best = rank;
                    moves.push(("SpaceBar", Select));
                    answer = moves;
                }
            }
        }
    }
    answer
}

fn containment(p: &mut Play) {
    p.tap("SpaceBar", 15);
    while !p.done() {
        assert!(p.elapsed < 100_000);
        let Game::Jezzball(g) = p.game() else {
            unreachable!()
        };
        if g.waiting_to_start {
            p.tap("Enter", 8);
            continue;
        }
        if g.active_wall.is_some() {
            p.frames(1);
            continue;
        }
        let plan = plan_wall(g, p.frame);
        if plan.is_empty() {
            p.frames(6);
        }
        for (key, _) in plan {
            p.tap(key, 2);
        }
    }
    let Game::Jezzball(g) = p.game() else {
        unreachable!()
    };
    eprintln!(
        "Captured {:.1}% / {}%, remaining retries {}",
        g.captured_percent, g.target_percent, g.lives
    );
    assert_eq!(
        g.captured_percent >= g.target_percent as f64,
        g.game_result == Some(quest::challenges::JezzballResult::Win)
    );
}

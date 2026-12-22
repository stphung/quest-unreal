//! Drive actual errors as well as successful games. The board resets its
//! pivot immediately on a broken wall, so record both sides of the event.
use super::*;
use quest::challenges::jezzball::logic::{process_input, tick_jezzball, JezzballInput};

#[test]
#[ignore = "exercise retry and capture the original active wall"]
fn failed_cut_and_retry() {
    let mut p = Play::enter(&Kind::Jezzball, 0);
    p.frames(10);
    p.tap("SpaceBar", 10);
    let Game::Jezzball(game) = p.game() else {
        unreachable!()
    };
    let lives = game.lives;
    // Choose an actual future collision. Never alter the active wall, balls
    // or timers. Tick a scratch board at the same cadence as the live one.
    'search: for _ in 0..200 {
        let Game::Jezzball(game) = p.game() else {
            unreachable!()
        };
        let mut test = game.clone();
        process_input(&mut test, JezzballInput::Select);
        for i in 0..120 {
            if test.active_wall.is_none() {
                break;
            }
            let f = p.frame + i;
            tick_jezzball(&mut test, (f + 1) * 1000 / FPS - f * 1000 / FPS);
            if test.lives < lives && i >= 4 {
                p.key("SpaceBar");
                p.frames(i as usize + 1);
                break 'search;
            }
        }
        p.frames(1);
    }
    let Game::Jezzball(after) = p.game() else {
        unreachable!()
    };
    assert!(after.waiting_to_start);
    assert_eq!(after.lives + 1, lives);
    assert!(after.active_wall.is_none());
    p.frames(33);
    p.tap("SpaceBar", 19);
    let Game::Jezzball(retry) = p.game() else {
        unreachable!()
    };
    assert!(!retry.waiting_to_start);
    if let Some(tape) = p.tape {
        tape.write("BrokenWall");
    }
}

#[test]
#[ignore = "exercise real loss conditions and cooldown"]
fn tablet_exhaustion() {
    for _ in 0..3 {
        let mut p = Play::enter(&Kind::Rune, 3);
        let Game::Rune(game) = p.game() else {
            unreachable!()
        };
        let slots = game.num_slots;
        let count = game.max_guesses;
        for _ in 0..count {
            for slot in 0..slots {
                if slot > 0 {
                    p.tap("Right", 1);
                }
                for _ in 0..=slot {
                    p.tap("Up", 1);
                }
            }
            p.tap("Enter", 9);
            if p.done() {
                break;
            }
        }
        let Game::Rune(game) = p.game() else {
            unreachable!()
        };
        // In the unlikely event the fixed guess was right, use a fresh board.
        if game.game_result != Some(quest::challenges::RuneResult::Loss) {
            continue;
        }
        assert_eq!(game.guesses.len(), count);
        p.frames(32);
        if let Some(tape) = &p.tape {
            tape.write("TabletLoss");
        }
        assert!(!p.finish("TabletLoss", AchievementId::RuneMaster));
        return;
    }
    panic!("expected a failed tablet");
}

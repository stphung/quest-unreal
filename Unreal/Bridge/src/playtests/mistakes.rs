//! Drive actual errors as well as successful games. The board resets its
//! pivot immediately on a broken wall, so record both sides of the event.
use super::*;
use quest::challenges::jezzball::{
    logic::{process_input, tick_jezzball, JezzballInput},
    JezzballGame, WallOrientation,
};

/// A ball can spend the whole opening on one side of center. Search actual
/// cursor paths and both axes instead of betting on the initial vertical line.
/// Scratch copies receive exactly the input and frame deltas we will replay.
fn cut_into_orb(game: &JezzballGame, frame: u64) -> (Vec<&'static str>, usize) {
    use JezzballInput::*;
    let advance = |g: &mut JezzballGame, f: u64| {
        tick_jezzball(g, (f + 1) * 1000 / FPS - f * 1000 / FPS);
    };
    let mut queue = VecDeque::from([(game.clone(), vec![])]);
    let mut seen = std::collections::HashSet::new();
    while let Some((node, path)) = queue.pop_front() {
        let f = frame + path.len() as u64 * 2;
        let mut probe = node.clone();
        process_input(&mut probe, Select);
        let mut elapsed = 0;
        while probe.active_wall.is_some() {
            advance(&mut probe, f + elapsed);
            elapsed += 1;
            // Leave several visible frames of wall before the collision.
            if elapsed >= 5 && probe.lives < game.lives {
                return (path, elapsed as usize);
            }
        }
        for (key, action) in [
            ("Up", Up),
            ("Left", Left),
            ("Down", Down),
            ("Right", Right),
            ("X", ToggleOrientation),
        ] {
            let mut next = node.clone();
            process_input(&mut next, action);
            if !seen.insert((next.cursor, next.orientation == WallOrientation::Vertical)) {
                continue;
            }
            advance(&mut next, f);
            advance(&mut next, f + 1);
            let mut keys = path.clone();
            keys.push(key);
            queue.push_back((next, keys));
        }
    }
    panic!("no reachable cut would intersect an orb");
}

#[test]
fn moving_wall_search_handles_varied_openings() {
    use quest::challenges::jezzball::JezzballDifficulty;
    use rand::{rngs::StdRng, SeedableRng};
    for seed in 0..96 {
        let mut rng = StdRng::seed_from_u64(seed);
        let mut game = JezzballGame::new(JezzballDifficulty::Novice, &mut rng);
        process_input(&mut game, JezzballInput::Select);
        let _ = cut_into_orb(&game, seed);
    }
}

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
    let (path, impact) = cut_into_orb(game, p.frame);
    for key in path {
        p.tap(key, 2);
    }
    p.tap("SpaceBar", impact - 1);
    let Game::Jezzball(before) = p.game() else {
        unreachable!()
    };
    assert!(before.active_wall.is_some());
    assert_eq!(before.lives, lives);
    p.frames(1);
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

#[test]
fn rejected_tablet_draft_costs_no_guess_and_keeps_the_solution_private() {
    let mut p = Play::enter(&Kind::Rune, 0);
    let board = |p: &Play| crate::boards::view(&p.s.state).unwrap();
    let initial = board(&p);
    assert_eq!(initial["duplicates"], false);
    p.frames(12);
    for key in ["Up", "Right", "Up", "Up", "Right", "Up"] {
        p.tap(key, 5);
    }
    let draft = board(&p);
    assert_eq!(draft["draft"], serde_json::json!([0, 1, 0]));
    assert_eq!(draft["warning"], "");
    p.tap("Enter", 21);
    let rejected = board(&p);
    assert_eq!(rejected["remaining"], initial["remaining"]);
    assert_eq!(rejected["draft"], draft["draft"]);
    assert!(rejected["answer"].is_null());
    assert!(!rejected["warning"].as_str().unwrap().is_empty());
    p.tap("F", 13);
    let cleared = board(&p);
    assert_eq!(cleared["draft"], initial["draft"]);
    assert_eq!(cleared["cur"], 0);
    // The first rune change clears Quest's rejection. Use three distinct
    // runes and make sure one, and only one, guess has been consumed.
    for key in ["Up", "Right", "Up", "Up", "Right", "Down"] {
        p.tap(key, 5);
    }
    assert_eq!(board(&p)["warning"], "");
    p.tap("Enter", 22);
    let accepted = board(&p);
    assert_eq!(accepted["guesses"].as_array().unwrap().len(), 1);
    assert_eq!(
        accepted["remaining"].as_u64().unwrap() + 1,
        initial["remaining"]
    );
    assert!(accepted["answer"].is_null());
    if let Some(tape) = p.tape {
        tape.write("TabletReject");
    }
}

fn jam_route(game: &quest::challenges::vault_warden::VaultWardenGame) -> Option<Vec<&'static str>> {
    use quest::challenges::vault_warden::logic::is_crate_deadlocked;
    super::puzzles::vault_route(game, |node| {
        node.crate_positions
            .iter()
            .any(|&cell| is_crate_deadlocked(node, cell))
    })
}

#[test]
fn apprentice_vault_layouts_can_show_a_warning() {
    use quest::challenges::vault_warden::{
        levels::APPRENTICE_LEVELS, logic::parse_level, VaultWardenDifficulty,
    };
    for (i, level) in APPRENTICE_LEVELS.iter().enumerate() {
        let g = parse_level(level, VaultWardenDifficulty::Apprentice);
        assert!(jam_route(&g).is_some(), "no deadlock on layout {i}");
    }
}

#[test]
#[ignore = "exercise deadlock, every restart and the live result cooldown"]
fn vault_warning_and_last_restart() {
    let mut p = Play::enter(&Kind::VaultWarden, 1);
    let board = |p: &Play| crate::boards::view(&p.s.state).unwrap();
    let initial = board(&p);
    let Game::VaultWarden(game) = p.game() else {
        unreachable!()
    };
    let path = jam_route(game).expect("expected a reachable stuck crate");
    let attempts = game.attempts_max;
    p.frames(13);
    for key in path {
        p.tap(key, 8);
    }
    let jam = board(&p);
    assert!(!jam["stuck"].as_array().unwrap().is_empty());
    assert_eq!(jam["attempts"], attempts);
    assert!(!p.done());
    p.frames(29);
    for remaining in (0..attempts).rev() {
        p.tap("R", 11);
        assert!(!p.done());
        let reset = board(&p);
        for field in ["hero", "boxes", "moves", "stuck", "score"] {
            assert_eq!(reset[field], initial[field], "{field} should reset");
        }
        assert_eq!(reset["attempts"], remaining);
    }
    p.frames(17);
    p.tap("R", 40);
    assert_eq!(board(&p)["outcome"], "Loss");
    if let Some(tape) = &p.tape {
        tape.write("VaultJam");
    }
    assert!(!p.finish("VaultJam", AchievementId::VaultWardenApprentice));
}

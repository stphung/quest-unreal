//! Stage the frames that ordinary play in the tests rarely or never reaches.
use crate::{
    deep_view::world_tests::{self as deep, company},
    Session,
};
use quest::{
    achievements::{data::ALL_ACHIEVEMENTS, get_title_text},
    challenges::{
        morris::types::{MorrisPhase, Player},
        vault_warden::{logic::is_crate_deadlocked, types::Cell},
        ActiveMinigame as Game, *,
    },
    core::clock::UtcTime,
    core::{constants::MAX_FISHING_RANK, tick::TickResult},
    deep::{
        injure_merc,
        types::{Infrastructure, MissionType},
        InjurySeverity,
    },
    fixtures, loom,
};
use rand::{rngs::StdRng, SeedableRng};
use serde_json::Value;

fn press(s: &mut Session, keys: &[&str]) -> Value {
    for key in keys {
        s.input(key);
        s.render(Vec::new());
    }
    serde_json::from_slice(s.frame.as_bytes()).unwrap()
}

/// A veteran has discovered Stormglass and cannot rank up any further, which
/// changes the reward that each board and receipt describes.
fn playing(kind: ChallengeType, tier: usize, veteran: bool) -> Session {
    let mut s = Session::new();
    if veteran {
        s.state.stormglass_discovered = true;
        s.state.fishing.rank = MAX_FISHING_RANK;
    }
    s.state
        .challenge_menu
        .add_challenge(create_challenge(&kind));
    let easier: Vec<_> = std::iter::repeat_n("Down", tier).collect();
    press(&mut s, &["Tab", "Enter"]);
    press(&mut s, &easier);
    press(&mut s, &["Enter"]);
    s
}

/// Change the running game directly, for a position that needs many moves.
macro_rules! arrange {
    ($session:ident, $game:ident, $change:expr) => {
        match $session.state.active_minigame.as_mut() {
            Some(Game::$game(game)) => ($change)(game),
            _ => panic!("the challenge did not start"),
        }
        $session.render(Vec::new());
    };
}

fn filled(value: &Value) -> bool {
    value.as_array().is_some_and(|items| !items.is_empty())
}

#[test]
fn achievement_statistics_and_titles() {
    let mut s = Session::new();
    let titled = ALL_ACHIEVEMENTS
        .iter()
        .filter(|a| get_title_text(a.id).is_some());
    for achievement in titled.take(2) {
        s.achievements.unlock(achievement.id, None);
    }
    let shown = press(&mut s, &["Text:a"]);
    assert!(filled(&shown["panel"]["achievements"]["titles"]));
    let shown = press(&mut s, &["Left"]);
    assert!(filled(&shown["panel"]["achievements"]["stats"]["metrics"]));
}

/// Automatic notices wait. The playtest popup command can still show one during a round.
#[test]
fn notices_over_timed_rounds() {
    use ChallengeType::{FlappyBird, Jezzball, RunicShift, Snake};
    for kind in [FlappyBird, Jezzball, RunicShift, Snake] {
        for count in [1, 7] {
            let mut s = playing(kind.clone(), 0, false);
            press(&mut s, &["SpaceBar"]);
            s.finish_tick(&mut TickResult {
                achievement_modal_ready: std::iter::once(
                    quest::power_cores::ALL_POWER_CORES[0].achievement_id,
                )
                .chain(ALL_ACHIEVEMENTS.iter().take(count - 1).map(|a| a.id))
                .collect(),
                ..Default::default()
            });
            assert!(s.panel()["board"].get("alert").is_none());
            s.ui.overlay = s.ui.next_overlay();
            s.render(Vec::new());
            let frame: Value = serde_json::from_slice(s.frame.as_bytes()).unwrap();
            let alert = &frame["panel"]["board"]["alert"];
            assert_eq!(filled(&alert["rows"]), count > 1, "{kind:?}");
        }
    }
}

#[test]
fn positions_that_take_many_moves() {
    let mut s = playing(ChallengeType::Go, 0, false);
    arrange!(s, Go, |g: &mut GoGame| g.ko_point = Some((3, 4)));
    assert!(press(&mut s, &["Up"])["panel"]["board"]["ko"].is_array());

    let mut s = playing(ChallengeType::Gomoku, 0, false);
    arrange!(s, Gomoku, |g: &mut GomokuGame| {
        g.winning_line = Some((3..8).map(|column| (6, column)).collect());
    });
    assert!(filled(&press(&mut s, &["Up"])["panel"]["board"]["line"]));

    let mut s = playing(ChallengeType::Morris, 0, false);
    arrange!(s, Morris, |g: &mut MorrisGame| {
        g.phase = MorrisPhase::Moving;
        g.pieces_to_place = (0, 0);
        g.pieces_on_board.0 = 3;
        g.board[g.cursor] = Some(Player::Human);
    });
    let board = &press(&mut s, &["Enter"])["panel"]["board"];
    assert!(board["picked"].is_number() && filled(&board["legal"]));

    let mut s = playing(ChallengeType::FlappyBird, 0, false);
    arrange!(s, FlappyBird, |g: &mut FlappyBirdGame| {
        g.spawn_pipe(&mut StdRng::seed_from_u64(1));
    });
    assert!(filled(&press(&mut s, &["Up"])["panel"]["board"]["gates"]));

    let mut s = playing(ChallengeType::VaultWarden, 0, false);
    arrange!(s, VaultWarden, |g: &mut VaultWardenGame| {
        let cells = (0..g.height).flat_map(|row| (0..g.width).map(move |column| (row, column)));
        let corner = cells
            .filter(|&(row, column)| g.grid[row][column] == Cell::Floor)
            .find(|&cell| is_crate_deadlocked(g, cell));
        g.crate_positions[0] = corner.expect("a corner in the first level");
    });
    assert!(filled(&press(&mut s, &["Up"])["panel"]["board"]["stuck"]));
}

#[test]
fn a_company_that_is_building() {
    let mut s = Session::new();
    s.deep = fixtures::deep_state_active(UtcTime::now());
    let mission = &mut s.deep.session.active_missions[0];
    mission.mission_type = MissionType::Construction(Infrastructure::Outpost);
    let shown = press(&mut s, &["Text:d", "Right"]);
    let rows = shown["panel"]["deep"]["rows"].as_array().unwrap();
    assert!(rows.iter().any(|row| row["kind"] == "BLD"), "{rows:?}");
}

/// Everything that the shaft of The Deep can show at once. The two companies
/// have every class, grade and building, and between them every kind of job.
#[test]
fn a_company_at_work_in_the_deep() {
    for (front, jobs) in [
        (12, ["BRK", "EXP", "RCN", "SUP"]),
        (30, ["GAT", "BLD", "BLD", "BLD"]),
    ] {
        let mut s = company(front);
        deep::press(&mut s, "Text:d");
        let hurt = s.deep.session.roster.values_mut().next().unwrap();
        let mut rng = StdRng::seed_from_u64(front.into());
        injure_merc(hurt, InjurySeverity::Severe, UtcTime::now(), &mut rng);
        for job in jobs {
            let world = deep::press(&mut s, "Other")["world"].take();
            let orders = world["orders"].as_array().unwrap();
            let order = orders.iter().rfind(|order| order["kind"] == job);
            deep::launch(&mut s, &order.unwrap()["row"], 2);
        }
        let world = deep::press(&mut s, "Other")["world"].take();
        for list in ["layers", "mercs", "recruits", "missions", "orders"] {
            assert!(filled(&world[list]), "{list}");
        }
        assert_eq!(world["missions"].as_array().unwrap().len(), jobs.len());
        assert_eq!(world["goal"]["underWay"], true);
    }
}

#[test]
fn an_eternal_pattern() {
    let mut s = Session::new();
    loom::complete_discovery(&mut s.loom);
    let woven = &mut s.loom.persistent;
    woven.patterns[woven.active_pattern].eternal = true;
    let shown = press(&mut s, &["L", "Right"]);
    assert_eq!(shown["panel"]["loom"]["mode"], "eternal");
}

/// Random matches rarely reach every ending, so stage them. Each game runs
/// at every difficulty, through each result, reward path and receipt.
fn every_ending(kind: ChallengeType) {
    use std::time::{Duration, Instant};
    // Quest accepts a result only after its cooldown. Move the start back
    // instead of sleeping through it once for each of the endings.
    let cooldown = Duration::from_secs(3);
    for tier in 0..4 {
        for (ending, veteran) in [
            ("Win", false),
            ("Win", true),
            ("Loss", false),
            ("Draw", true),
            ("Forfeit", false),
        ] {
            let mut s = playing(kind.clone(), tier, veteran);
            for key in [
                "Enter", "Right", "Down", "F", "1", "Enter", "Up", "SpaceBar", "Left",
            ] {
                s.input(key);
                s.realtime(400);
                s.render(Vec::new());
            }
            if matches!(kind, ChallengeType::Rune) {
                // Every slot of the longest code needs a rune to submit it.
                (0..5).for_each(|_| ["Up", "Right"].iter().for_each(|k| s.input(k)));
                s.input("Enter");
                s.render(Vec::new());
            }
            // A loose ball or a crash can end a timed round before this.
            s.state.game_over_shown_at = None;
            macro_rules! finish {
                ($($game:ident $result:ident $($draw:ident)?;)*) => {
                    match s.state.active_minigame.as_mut() {
                        $(Some(Game::$game(g)) => match ending {
                            "Win" => g.game_result = Some($result::Win),
                            $("Draw" => g.game_result = Some($result::$draw),)?
                            "Forfeit" => {
                                g.game_result = None;
                                g.forfeit_pending = true;
                            }
                            _ => g.game_result = Some($result::Loss),
                        },)*
                        None => panic!("{kind:?} closed before its result"),
                    }
                };
            }
            finish! {
                Chess ChessResult Draw; FlappyBird FlappyBirdResult; Morris MorrisResult;
                Gomoku GomokuResult Draw; Minesweeper MinesweeperResult; Rune RuneResult;
                RunicLights RunicLightsResult; RunicShift RunicShiftResult;
                ShardFusion ShardFusionResult; Go GoResult Draw; Jezzball JezzballResult;
                Snake SnakeResult; Sudoku SudokuResult; VaultWarden VaultWardenResult;
            }
            // Quest ignores Escape in an opponent's turn, and while a timed
            // round waits to restart after a lost life.
            match s.state.active_minigame.as_mut() {
                Some(Game::Chess(g)) => g.ai_thinking = false,
                Some(Game::Go(g)) => g.ai_thinking = false,
                Some(Game::Gomoku(g)) => g.ai_thinking = false,
                Some(Game::Morris(g)) => g.ai_thinking = false,
                Some(Game::FlappyBird(g)) => g.waiting_to_start = false,
                Some(Game::Jezzball(g)) => g.waiting_to_start = false,
                Some(Game::Snake(g)) => g.waiting_to_start = false,
                Some(Game::RunicShift(g)) => g.waiting_to_start = false,
                _ => (),
            }
            s.render(Vec::new());
            if ending == "Forfeit" {
                s.input("Escape");
                s.render(Vec::new());
            }
            s.input("Enter");
            s.render(Vec::new());
            let shown = &mut s.state.game_over_shown_at;
            *shown = Some(Instant::now().checked_sub(cooldown).unwrap());
            s.input("Enter");
            assert!(s.state.active_minigame.is_none(), "{kind:?} {ending}");
            s.render(Vec::new());
            let frame: Value = serde_json::from_slice(s.frame.as_bytes()).unwrap();
            assert!(frame["receipt"].is_object(), "{kind:?} {ending}");
        }
    }
}

macro_rules! endings {
    ($($name:ident $kind:ident;)*) => {
        $(#[test]
        fn $name() {
            every_ending(ChallengeType::$kind);
        })*
    };
}
// Separate tests, so that they run beside each other.
endings! {
    chess_endings Chess; flappy_endings FlappyBird; morris_endings Morris;
    gomoku_endings Gomoku; minesweeper_endings Minesweeper; rune_endings Rune;
    lights_endings RunicLights; shift_endings RunicShift; shard_endings ShardFusion;
    go_endings Go; jezzball_endings Jezzball; snake_endings Snake;
    sudoku_endings Sudoku; vault_endings VaultWarden;
}

#[test]
fn prestige_and_requirements_outgrow_a_signed_integer() {
    let mut s = Session::new();
    s.state.prestige_rank = u64::from(u32::MAX) + 1;
    s.render(vec![]);
    let frame: Value = serde_json::from_slice(s.frame.as_bytes()).unwrap();
    assert_eq!(frame["prestige"], s.state.prestige_rank);
    assert_eq!(
        frame["journal"]["nextPrestigeRank"],
        s.state.prestige_rank + 1
    );
    assert!(frame["required"].as_u64().unwrap() > u32::MAX.into());
}

#[test]
fn recent_encounters_are_bounded_and_scoped_to_one_hero() {
    let mut s = Session::new();
    s.render(
        (1..=11)
            .map(|damage| quest::TickEvent::PlayerAttack {
                damage,
                was_crit: damage == 11,
            })
            .collect(),
    );
    s.render(vec![]);
    let rows = s.journal()["log"].take();
    assert_eq!(rows.as_array().unwrap().len(), 10);
    assert_eq!(rows[0], serde_json::json!(["You hit for 11", true, true]));
    s.state = fixtures::fresh("Aspen", 0);
    s.render(vec![]);
    assert_eq!(s.journal()["log"], serde_json::json!([]));
}

#[test]
fn drops_and_defeats_belong_to_the_tick_even_when_the_notice_changes() {
    use quest::{Rarity, TickEvent};
    let mut session = Session::new();
    let drop = |rarity, equipped| TickEvent::ItemDropped {
        item_name: "Sword".to_owned(),
        rarity,
        tier: 1,
        ilvl: 10,
        power: 9,
        equipped,
        slot: "Weapon".into(),
        stats: String::new(),
        from_boss: false,
    };
    let mut render = |events| -> Value {
        session.render(events);
        serde_json::from_slice(session.frame.as_bytes()).unwrap()
    };
    for rarity in [
        Rarity::Rare,
        Rarity::Epic,
        Rarity::Legendary,
        Rarity::Mythic,
    ] {
        let frame = render(vec![drop(rarity, false), drop(Rarity::Common, true)]);
        assert_eq!(frame["dropRarity"], rarity.name());
        assert_eq!(frame["fallen"], false);
    }
    let frame = render(vec![
        TickEvent::DungeonTreasureFound {
            item_name: "Ring".into(),
            rarity: Rarity::Magic,
            tier: 1,
            ilvl: 10,
            power: 9,
            equipped: false,
        },
        TickEvent::PlayerDiedInDungeon,
    ]);
    assert_eq!(frame["dropRarity"], "Magic");
    assert_eq!(frame["fallen"], true);
    assert_eq!(render(vec![TickEvent::PlayerDied])["fallen"], true);
    let next = render(vec![]);
    assert_eq!(next["fallen"], false);
    assert_eq!(next["dropRarity"], "");
}

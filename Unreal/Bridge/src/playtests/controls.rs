//! Fast checks for the menu, pre-launch input, collision retries and abstaining
//! from challenges. The full matches in the other modules run on demand.
use super::*;

#[test]
fn every_game_starts_at_its_advertised_difficulties() {
    use quest::challenges::*;
    macro_rules! check {
        ($($kind:ident:$difficulty:ident),+) => {
            $(for (i,difficulty) in $difficulty::ALL.iter().enumerate() {
                let p=Play::enter(&Kind::$kind,i);
                let Game::$kind(g)=p.game() else{ panic!("wrong challenge launched"); };
                assert_eq!(g.difficulty,*difficulty);
                assert!(!p.done());
            })+
        };
    }
    check!(Chess:ChessDifficulty,FlappyBird:FlappyBirdDifficulty,
        RunicShift:RunicShiftDifficulty,Jezzball:JezzballDifficulty,Morris:MorrisDifficulty,
        Gomoku:GomokuDifficulty,Minesweeper:MinesweeperDifficulty,Rune:RuneDifficulty,
        Go:GoDifficulty,Snake:SnakeDifficulty,Sudoku:SudokuDifficulty,ShardFusion:ShardFusionDifficulty,
        RunicLights:RunicLightsDifficulty,VaultWarden:VaultWardenDifficulty);
}

#[test]
fn declining_removes_only_the_selected_invitation() {
    let mut s = Session::new();
    for kind in [Kind::Chess, Kind::Go] {
        s.state
            .challenge_menu
            .add_challenge(create_challenge(&kind));
    }
    for key in ["Tab", "Down", "Enter", "Down", "Down", "Escape"] {
        s.input(key);
    }
    assert!(!s.state.challenge_menu.viewing_detail);
    assert_eq!(s.state.challenge_menu.selected_difficulty, 0);
    assert_eq!(s.state.challenge_menu.challenges.len(), 2);
    s.input("Enter");
    s.input("D");
    assert!(s.state.challenge_menu.has_challenge(&Kind::Chess));
    assert!(!s.state.challenge_menu.has_challenge(&Kind::Go));
    s.input("Enter");
    s.input("D");
    assert!(s.state.challenge_menu.challenges.is_empty());
    assert!(!s.state.challenge_menu.is_open);
    assert!(s.state.active_minigame.is_none());
    assert_eq!(s.achievements.total_minigame_wins, 0);
}

#[test]
fn action_challenges_require_launch_and_confirmation_to_forfeit() {
    use quest::challenges::*;
    macro_rules! check {
        ($($kind:ident:$result:ident),+) => {
            $({
                let mut p=Play::enter(&Kind::$kind,0);
                p.tap("Escape",1);
                let Game::$kind(g)=p.game() else {unreachable!()};
                assert!(g.waiting_to_start && !g.forfeit_pending);
                p.tap("SpaceBar",1);
                p.tap("Escape",1);
                let Game::$kind(g)=p.game() else {unreachable!()};
                assert!(!g.waiting_to_start && g.forfeit_pending && !p.done());
                p.key("Escape");
                let Game::$kind(g)=p.game() else {unreachable!()};
                assert_eq!(g.game_result,Some($result::Loss));
            })+
        };
    }
    check!(FlappyBird:FlappyBirdResult,RunicShift:RunicShiftResult,
           Snake:SnakeResult,Jezzball:JezzballResult);
}

#[test]
fn an_illegal_chess_move_does_not_pass_the_turn() {
    let mut p = Play::enter(&Kind::Chess, 0);
    let Game::Chess(g) = p.game() else {
        unreachable!()
    };
    let start = g.board;
    p.key("Enter");
    let Game::Chess(g) = p.game() else {
        unreachable!()
    };
    assert_eq!(g.selected_square, Some(g.cursor));
    // A pawn cannot advance three squares, even on the first turn.
    for key in ["Up", "Up", "Up", "Enter"] {
        p.key(key);
    }
    let Game::Chess(g) = p.game() else {
        unreachable!()
    };
    assert!(g.selected_square.is_none() && !g.ai_thinking && g.is_player_turn());
    assert!(g.move_history.is_empty());
    assert_eq!(g.board, start);
}

#[test]
fn chess_esc_cancels_selection_before_offering_to_forfeit() {
    let mut p = Play::enter(&Kind::Chess, 0);
    p.key("Enter");
    p.key("Escape");
    let Game::Chess(g) = p.game() else {
        unreachable!()
    };
    assert!(g.selected_square.is_none() && !g.forfeit_pending);
    p.key("Escape");
    let Game::Chess(g) = p.game() else {
        unreachable!()
    };
    assert!(g.forfeit_pending);
    p.key("SpaceBar");
    let Game::Chess(g) = p.game() else {
        unreachable!()
    };
    assert!(!g.forfeit_pending && !p.done());
    // Make a legal move and let the opponent answer. On a forfeit the last
    // move is already on the board, unlike the normal checkmate result.
    for key in ["Enter", "Up", "Enter"] {
        p.key(key);
    }
    p.wait_for_ai();
    let before = crate::boards::view(&p.s.state).unwrap();
    assert_eq!(before["count"], 2);
    p.key("Escape");
    p.key("Escape");
    let after = crate::boards::view(&p.s.state).unwrap();
    assert_eq!(after["outcome"], "Loss");
    assert_eq!(after["pieces"], before["pieces"]);
}

fn bird(p: &Play) -> &quest::challenges::FlappyBirdGame {
    let Game::FlappyBird(g) = p.game() else {
        unreachable!()
    };
    g
}

#[test]
fn skyward_waits_then_pauses_for_forfeit_and_consumes_a_retry_on_collision() {
    let mut p = Play::enter(&Kind::FlappyBird, 0);
    p.tap("Escape", 10);
    assert!(bird(&p).waiting_to_start && !bird(&p).forfeit_pending);
    assert_eq!(bird(&p).tick_count, 0);
    p.tap("SpaceBar", 4);
    assert!(!bird(&p).waiting_to_start);
    let at = bird(&p).tick_count;
    assert!(at > 0);
    p.tap("Escape", 30);
    assert!(bird(&p).forfeit_pending);
    assert_eq!(bird(&p).tick_count, at);
    let before = bird(&p).lives;
    p.tap("Up", 60);
    assert_eq!(bird(&p).lives, before - 1);
    assert!(bird(&p).waiting_to_start && !bird(&p).forfeit_pending);
    assert!(!p.done());
}

#[test]
#[ignore = "use all retries, then wait for the real result cooldown"]
fn exhausted_retries_never_pay_a_reward() {
    let mut p = Play::enter(&Kind::FlappyBird, 0);
    for _ in 0..=bird(&p).lives {
        assert!(bird(&p).waiting_to_start);
        p.tap("SpaceBar", 60);
    }
    assert_eq!(bird(&p).lives, 0);
    assert!(!p.finish("Crash", AchievementId::FlappyNovice));
}

#[test]
#[ignore = "measure a full native Go AI turn with no frame rendering"]
fn go_think_time() {
    let mut p = Play::enter(&Kind::Go, 0);
    p.key("Enter");
    let mut slowest = Duration::ZERO;
    for _ in 0..200 {
        let Game::Go(g) = p.game() else {
            unreachable!()
        };
        if !g.ai_thinking {
            break;
        }
        let start = std::time::Instant::now();
        p.s.tick_game();
        slowest = slowest.max(start.elapsed());
    }
    let Game::Go(g) = p.game() else {
        unreachable!()
    };
    assert!(!g.ai_thinking);
    assert_eq!(g.current_player, quest::challenges::Stone::Black);
    eprintln!("Go, longest tick on opening move {slowest:?}");
}

/// Keyed frames use the same top-level representation as real play. The
/// notice tests inject only the tick event that would interrupt a round.
#[derive(Default)]
struct TrialReview(std::collections::BTreeMap<String, serde_json::Value>);

impl TrialReview {
    fn shot(&mut self, name: &str, s: &mut Session) -> serde_json::Value {
        s.render(Vec::new());
        let frame: serde_json::Value = serde_json::from_slice(s.frame.as_bytes()).unwrap();
        let board = frame["panel"]["board"].clone();
        assert!(board.is_object(), "board missing in {name}");
        assert!(self.0.insert(name.to_owned(), frame).is_none());
        board
    }
    fn publish(self, name: &str) {
        if std::env::var("QUEST_CAPTURE_FIXTURES").as_deref() == Ok("1") {
            let dir = Path::new("../Saved/ArtReview");
            std::fs::create_dir_all(dir).unwrap();
            std::fs::write(
                dir.join(format!("{name}.json")),
                serde_json::to_vec(&self.0).unwrap(),
            )
            .unwrap();
        }
    }
}

#[test]
fn notices_preserve_the_live_round_and_exact_input_priority() {
    use quest::{TickEvent, TickResult};

    let mut review = TrialReview::default();
    for (kind, label, motion) in [
        (Kind::FlappyBird, "Sky", "scroll"),
        (Kind::Snake, "Snake", "body"),
        (Kind::RunicShift, "Sigils", "rise"),
        (Kind::Jezzball, "Containment", "balls"),
    ] {
        let mut p = Play::enter(&kind, 3);
        let s = &mut p.s;
        s.input("Text: ");
        s.realtime(45);
        let live = s.panel()["board"].take();
        assert_eq!(live["waiting"], false);
        s.finish_tick(&mut TickResult {
            events: vec![TickEvent::HavenDiscovered],
            achievement_modal_ready: vec![AchievementId::Level10],
            ..Default::default()
        });
        let discovery = review.shot(&format!("{label}Discovery"), s);
        assert_eq!(discovery["alert"]["mode"], "HavenDiscovery");
        assert_eq!(discovery["alert"]["hints"][0]["key"], "Enter / Esc");
        assert_eq!(discovery["kind"], live["kind"]);
        s.input("Text: ");
        assert_eq!(
            s.panel()["board"],
            discovery,
            "Space cannot dismiss a discovery"
        );
        s.realtime(100);
        let moving = s.panel()["board"].take();
        assert_ne!(moving[motion], live[motion], "{label} stopped advancing");
        s.input("Escape");
        assert_eq!(s.panel()["board"]["forfeit"], false);
        s.finish_tick(&mut TickResult::default());
        let mut achievement = review.shot(&format!("{label}Honor"), s);
        assert_eq!(achievement["alert"]["mode"], "AchievementUnlocked");
        assert_eq!(
            achievement["alert"]["hints"][0]["key"],
            "Enter / Esc / Space"
        );
        s.input("Left");
        assert_eq!(
            s.panel()["board"],
            achievement,
            "arrow slipped through the notice"
        );
        s.input("Text: ");
        achievement.as_object_mut().unwrap().remove("alert");
        assert_eq!(
            s.panel()["board"],
            achievement,
            "dismissal also played the round"
        );
        if let Game::FlappyBird(game) = p.game() {
            assert!(!game.flap_queued, "dismissal queued a second flap");
        }
    }
    // Before take-off, at a concession pause, or in a turn-based match,
    // there is no moving hazard. Keep all of the normal decision detail.
    for (kind, keys) in [
        (Kind::FlappyBird, &[][..]),
        (Kind::Snake, &["SpaceBar", "Escape"][..]),
        (Kind::Chess, &[][..]),
    ] {
        let mut p = Play::enter(&kind, 0);
        for key in keys {
            p.key(key);
        }
        let before = p.s.panel()["board"].take();
        p.s.finish_tick(&mut TickResult {
            achievement_modal_ready: vec![AchievementId::Level10],
            ..Default::default()
        });
        assert_eq!(p.s.panel()["decision"]["mode"], "AchievementUnlocked");
        p.s.input("Enter");
        assert_eq!(p.s.panel()["board"], before);
    }

    for kind in [Kind::Morris, Kind::Chess] {
        let mut p = Play::enter(&kind, 0);
        p.key("Escape");
        let pending = review.shot(&format!("{kind:?}Concede"), &mut p.s);
        assert_eq!(pending["forfeit"], true);
        p.key("Enter");
        if let Game::Chess(g) = p.game() {
            assert!(g.selected_square.is_some() && g.forfeit_pending);
            p.key("Up");
            p.key("Enter");
        }
        let next = review.shot(&format!("{kind:?}Reply"), &mut p.s);
        assert_eq!(next["ai"], true);
        assert_eq!(next["forfeit"], true);
        assert_ne!(next["pieces"], pending["pieces"]);
        p.key("SpaceBar");
        assert_eq!(
            p.s.panel()["board"]["forfeit"],
            true,
            "AI still has the turn"
        );
        p.wait_for_ai();
        p.key("SpaceBar");
        assert_eq!(p.s.panel()["board"]["forfeit"], false);
        p.key("Escape");
        p.key("Escape");
        let loss = review.shot(&format!("{kind:?}Forfeit"), &mut p.s);
        assert_eq!(loss["outcome"], "Loss");
        assert_eq!(loss["reward"], "No reward");
        assert_eq!(loss["forfeit"], true);
        assert_eq!(
            loss["payout"],
            serde_json::json!({"prestige":0,"fishing":0,"xp":0,"stormglass":0})
        );
    }
    for (kind, label) in [
        (Kind::FlappyBird, "SkyRetries"),
        (Kind::Jezzball, "ContainmentRetries"),
    ] {
        let mut s = Session::new();
        s.state
            .challenge_menu
            .add_challenge(create_challenge(&kind));
        s.input("Tab");
        s.input("Enter");
        let menu = review.shot(label, &mut s);
        for tier in menu["tiers"].as_array().unwrap() {
            assert!(tier["extra"].as_str().unwrap().contains("3 retries"));
        }
    }
    review.publish("TrialDetails");
}

#[test]
#[ignore = "Earn Master Tablet prizes with real controls, including the two-key result cooldown"]
fn effective_rewards_match_the_actual_claim() {
    use quest::challenges::RuneDifficulty;
    let mut review = TrialReview::default();
    let master = RuneDifficulty::ALL
        .iter()
        .position(|v| *v == RuneDifficulty::Master)
        .unwrap();
    for (label, rank, glass) in [
        ("First", 1, false),
        ("Near", MAX_FISHING_RANK - 1, true),
        ("Full", MAX_FISHING_RANK, true),
    ] {
        let mut won = false;
        for _ in 0..8 {
            let mut s = Session::new();
            // Only pre-existing account progress is varied. Generate every
            // tablet via the real invitation and solve it using public clues.
            s.state.fishing.rank = rank;
            s.state.stormglass_discovered = glass;
            s.state
                .challenge_menu
                .add_challenge(create_challenge(&Kind::Rune));
            s.input("Tab");
            s.input("Enter");
            for _ in 0..master {
                s.input("Down");
            }
            let mut sample = TrialReview::default();
            let menu = sample.shot(&format!("{label}Offer"), &mut s);
            let tier = &menu["tiers"][master];
            s.input("Enter");
            let live = sample.shot(&format!("{label}Board"), &mut s);
            assert_eq!(live["reward"], tier["reward"]);
            assert_eq!(live["rewardCap"], tier["rewardCap"]);
            assert!(live["payout"].is_null());
            let mut p = Play {
                s,
                elapsed: 0,
                frame: 0,
                presses: 0,
                tape: None,
            };
            super::puzzles::tablet(&mut p);
            p.acknowledge();
            let mut s = p.s;
            let result = sample.shot(&format!("{label}Win"), &mut s);
            if result["outcome"] != "Win" {
                continue;
            }
            assert!(s.state.game_over_shown_at.is_none());
            let payout = &result["payout"];
            let displayed = result["reward"].as_str().unwrap();
            if glass {
                assert!(displayed.contains("Stormglass"));
                assert!(result["xpBasis"].is_null());
                assert!(result["rewardCap"]
                    .as_str()
                    .unwrap()
                    .contains(&MAX_FISHING_RANK.to_string()));
                assert!(result["baseReward"]
                    .as_str()
                    .unwrap()
                    .contains("+2 Fish Ranks"));
                assert_eq!(displayed.contains("+1 Fish Rank"), rank < MAX_FISHING_RANK);
                assert_eq!(displayed.contains("Fish Rank"), rank < MAX_FISHING_RANK);
            } else {
                assert!(result["xpBasis"]
                    .as_str()
                    .unwrap()
                    .contains("% of level XP"));
                assert!(displayed.contains("XP") && !displayed.contains('%'));
                assert!(displayed.contains("+2 Fish Ranks"));
                assert!(result["rewardCap"].is_null());
            }
            let before = (
                s.state.prestige_rank,
                s.state.fishing.rank,
                s.state.stormglass,
                s.state.character_xp,
            );
            s.input("Enter");
            s.input("Enter");
            assert!(s.state.active_minigame.is_some());
            assert_eq!(s.state.character_xp, before.3);
            assert_eq!(s.state.stormglass, before.2);
            let wait = s.panel()["board"]["closeInMs"].as_u64().unwrap();
            std::thread::sleep(Duration::from_millis(wait + 5));
            let ready = sample.shot(&format!("{label}Claim"), &mut s);
            assert_eq!(ready["closeInMs"], 0);
            assert_eq!(ready["payout"], *payout);
            s.input("Enter");
            assert!(s.state.active_minigame.is_none());
            assert_eq!(payout["prestige"], s.state.prestige_rank - before.0);
            assert_eq!(payout["fishing"], s.state.fishing.rank - before.1);
            assert_eq!(payout["stormglass"], s.state.stormglass - before.2);
            assert_eq!(payout["xp"], s.state.character_xp - before.3);
            assert_eq!(s.achievements.total_minigame_wins, 1);
            review.0.extend(sample.0);
            won = true;
            break;
        }
        assert!(won, "expected a solved Master tablet for {label}");
    }
    review.publish("TrialPrizes");
}

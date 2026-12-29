//! A claim receipt lasts only on the returned field. No arbitration,
//! reward calculation, input interception or persistent data lives here.
use crate::{boards, controls::Screens};
use quest::{
    challenges::{self as c, menu::ChallengeReward, ActiveMinigame as Game, ChallengeType as Kind},
    GameState,
};
use serde_json::{json, Value};
use std::time::{Duration, Instant};

pub(super) struct Pending {
    kind: Kind,
    difficulty: &'static str,
    drawn: bool,
    concession: bool,
    prestige: u64,
    fishing: u32,
    glass: u64,
    xp: u64,
}

impl Pending {
    pub(super) fn before(state: &GameState) -> Option<Self> {
        // The first post-result press arms the original cooldown. Preserve
        // the terminal metadata only on subsequent, potentially final keys.
        state.game_over_shown_at?;
        let active = state.active_minigame.as_ref()?;
        if !active.has_game_result() {
            return None;
        }
        // Read only the ending flags before Quest tests its time gate.
        // Never recompute a full board or its legal moves on a claim key.
        macro_rules! identity {
            ($($kind:ident),+) => {
                match active {
                    $(Game::$kind(g) => (Kind::$kind, g.difficulty.name(), g.forfeit_pending),)+
                }
            };
        }
        let (kind, difficulty, concession) = identity!(
            Chess,
            Morris,
            Go,
            Gomoku,
            Sudoku,
            Minesweeper,
            Rune,
            RunicLights,
            ShardFusion,
            VaultWarden,
            FlappyBird,
            RunicShift,
            Jezzball,
            Snake
        );
        let drawn = match active {
            Game::Chess(g) => g.game_result == Some(c::ChessResult::Draw),
            Game::Go(g) => g.game_result == Some(c::GoResult::Draw),
            Game::Gomoku(g) => g.game_result == Some(c::GomokuResult::Draw),
            _ => false,
        };
        Some(Self {
            kind,
            difficulty,
            drawn,
            concession,
            prestige: state.prestige_rank,
            fishing: state.fishing.rank,
            glass: state.stormglass,
            xp: state.character_xp,
        })
    }

    pub(super) fn settled(self, state: &GameState) -> Option<Receipt> {
        if state.active_minigame.is_some() {
            return None;
        }
        // apply_challenge_rewards closes the board on every result and sets
        // last_minigame_win on wins only. No tick runs between these reads.
        let won = state.last_minigame_win.is_some();
        let outcome = if won {
            "Win"
        } else if self.drawn {
            "Draw"
        } else {
            "Loss"
        };
        let forfeited = outcome == "Loss" && self.concession;
        let awarded = ChallengeReward {
            prestige_ranks: state.prestige_rank.saturating_sub(self.prestige),
            fishing_ranks: state.fishing.rank.saturating_sub(self.fishing),
            stormglass: state.stormglass.saturating_sub(self.glass),
        };
        let xp = state.character_xp.saturating_sub(self.xp);
        // Quest no longer writes challenge endings to the combat log. Keep
        // the short epilogues local and never describe a forfeit as a crash.
        let narrative = match &self.kind {
            _ if won || forfeited => "",
            Kind::Chess if self.drawn => "The figure smiles knowingly and fades away.",
            Kind::Chess => "The hooded figure bows and vanishes.",
            Kind::Go if self.drawn => "A rare tie. The master seems impressed.",
            Kind::Go => "The master nods thoughtfully and departs.",
            Kind::Gomoku if self.drawn => "A rare draw. The strategist seems impressed.",
            Kind::Gomoku => "The strategist nods respectfully and departs.",
            Kind::Morris => "The sage nods knowingly and departs.",
            Kind::Minesweeper => "The scout pulls you to safety.",
            Kind::Rune => "The tablet fades.",
            Kind::RunicLights => "The runes remain ablaze.",
            Kind::ShardFusion => "The shards refuse to fuse further.",
            Kind::VaultWarden => "The relics remain scattered.",
            Kind::FlappyBird => "The gauntlet claims another.",
            Kind::RunicShift => "The sigils rise beyond control.",
            Kind::Jezzball => "The arena remains uncontrolled.",
            Kind::Snake => "The serpent has fallen.",
            Kind::Sudoku => "The sigil matrix fades.",
        };
        Some(Receipt {
            when: Instant::now(),
            honors: None,
            hero: state.character_id.clone(),
            data: json!({
                "kind":format!("{:?}",self.kind),"name":c::create_challenge(&self.kind).title,
                "difficulty":self.difficulty,"outcome":outcome,
                "forfeit":forfeited,"message":narrative,
                "reward":boards::reward_label(awarded, true, xp),
                "payout":{"prestige":awarded.prestige_ranks,"fishing":awarded.fishing_ranks,
                          "stormglass":awarded.stormglass,"xp":xp}
            }),
        })
    }
}

pub(super) struct Receipt {
    when: Instant,
    honors: Option<Instant>,
    hero: String,
    data: Value,
}

// A poll can produce several frames, then immediately a regular tick.
// First wins often trigger an automatic achievement popup within half a
// second. Count only visible time there. Any other menu discards the slip.
pub(super) fn visible<'a>(
    ui: &'a mut Screens,
    state: &GameState,
    field: bool,
) -> Option<&'a Value> {
    const LIFETIME: Duration = Duration::from_millis(3800);
    let current = ui.receipt.as_ref()?;
    let now = Instant::now();
    let age = current
        .honors
        .unwrap_or(now)
        .saturating_duration_since(current.when);
    let honors = matches!(
        ui.overlay,
        quest::input::GameOverlay::AchievementUnlocked { .. }
    );
    if (!field && !honors) || state.character_id != current.hero || age >= LIFETIME {
        ui.receipt = None;
        return None;
    }
    let current = ui.receipt.as_mut()?;
    if honors {
        current.honors.get_or_insert(now);
        return None;
    }
    if current.honors.take().is_some() {
        current.when = now - age;
    }
    let data = &mut current.data;
    data["age"] = json!(age.as_secs_f64());
    data["remaining"] = json!((LIFETIME - age).as_secs_f64());
    Some(data)
}

#[test]
fn offers_results_and_claims_agree_across_both_fishing_limits() {
    use c::{DifficultyInfo, RuneDifficulty, RuneGame, RuneResult};
    use quest::core::constants::{BASE_MAX_FISHING_RANK, MAX_FISHING_RANK};

    let difficulty = RuneDifficulty::Master;
    for cap in [BASE_MAX_FISHING_RANK, MAX_FISHING_RANK] {
        for rank in [cap - 2, cap - 1, cap, cap + 1] {
            for glass in [false, true] {
                let mut state = GameState::new("Rowan".into(), 0);
                state.fishing.rank = rank;
                state.prestige_rank = u64::from(u32::MAX) + 1;
                state.stormglass_discovered = glass;
                state
                    .challenge_menu
                    .add_challenge(c::create_challenge(&Kind::Rune));
                state.challenge_menu.open();
                let menu = boards::view(&state, cap).unwrap();
                let offer = menu["tiers"]
                    .as_array()
                    .unwrap()
                    .iter()
                    .find(|tier| tier["name"] == difficulty.name())
                    .unwrap();
                let terms = c::RewardTerms::for_hero(&state, cap);
                let quoted = terms.describe(difficulty.reward());
                assert_eq!(
                    offer["reward"],
                    quoted.trim_start_matches("Win: ").replace('💎', "")
                );

                state.challenge_menu.close();
                state.active_minigame = Some(Game::Rune(RuneGame::new(difficulty)));
                let live = boards::view(&state, cap).unwrap();
                assert_eq!(live["reward"], offer["reward"]);
                assert!(live["payout"].is_null());
                let Some(Game::Rune(game)) = &mut state.active_minigame else {
                    unreachable!()
                };
                game.game_result = Some(RuneResult::Win);
                state.game_over_shown_at = Some(Instant::now());
                let result = boards::view(&state, cap).unwrap();
                let pending = Pending::before(&state).unwrap();
                state.last_minigame_win = c::rune::apply_game_result(&mut state, cap);
                let receipt = pending.settled(&state).unwrap().data;
                assert_eq!(result["payout"], receipt["payout"]);
                assert_eq!(result["reward"], receipt["reward"]);
                assert_eq!(receipt["message"], "");
                assert_eq!(
                    receipt["payout"]["prestige"],
                    difficulty.reward().prestige_ranks
                );
                assert_eq!(state.fishing.rank, rank.max(cap));
            }
        }
    }
}

#[test]
fn only_completed_draws_and_losses_have_epilogues() {
    use c::{GoDifficulty, GoGame, GoResult};
    let mut messages = Vec::new();
    for (result, conceded) in [
        (GoResult::Draw, false),
        (GoResult::Loss, false),
        (GoResult::Loss, true),
    ] {
        let mut state = GameState::new("Rowan".into(), 0);
        let mut game = GoGame::new(GoDifficulty::Novice);
        game.game_result = Some(result);
        game.forfeit_pending = conceded;
        state.active_minigame = Some(Game::Go(game));
        state.game_over_shown_at = Some(Instant::now());
        let pending = Pending::before(&state).unwrap();
        state.last_minigame_win =
            c::go::apply_go_result(&mut state, quest::core::BASE_MAX_FISHING_RANK);
        let receipt = pending.settled(&state).unwrap().data;
        assert_eq!(receipt["reward"], "No reward");
        assert_eq!(receipt["message"].as_str().unwrap().is_empty(), conceded);
        messages.push(receipt["message"].clone());
    }
    assert_ne!(messages[0], messages[1]);
}

#[test]
fn time_behind_an_automatic_award_does_not_spend_field_time() {
    let field = GameState::new("Rowan".into(), 0);
    let mut ui = Screens::new();
    // Only the presentation clock is backdated. No game clocks are changed.
    let when = Instant::now() - Duration::from_secs(10);
    ui.receipt = Some(Receipt {
        when,
        honors: Some(when + Duration::from_millis(750)),
        hero: field.character_id.clone(),
        data: json!({}),
    });
    let shown = visible(&mut ui, &field, true).unwrap();
    assert_eq!(shown["age"], 0.75);
    assert!(ui.receipt.as_ref().unwrap().honors.is_none());
}

#[test]
fn expired_and_other_hero_receipts_cannot_resurface() {
    let field = GameState::new("Rowan".into(), 0);
    for other_hero in [false, true] {
        let mut hero = field.character_id.clone();
        if other_hero {
            hero.push_str("-other");
        }
        let mut ui = Screens::new();
        ui.receipt = Some(Receipt {
            honors: None,
            when: if other_hero {
                Instant::now()
            } else {
                Instant::now() - Duration::from_secs(4)
            },
            hero,
            data: json!({}),
        });
        assert!(visible(&mut ui, &field, true).is_none());
        assert!(ui.receipt.is_none());
    }
}

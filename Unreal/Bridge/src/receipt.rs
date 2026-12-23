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
    prestige: u32,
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
        // A non-win writes exactly one final line. Omit the terminal icon.
        // A confirmed concession should not imply a collision or explosion.
        let narrative = if won || forfeited {
            ""
        } else {
            state
                .combat_state
                .combat_log
                .back()
                .and_then(|entry| entry.message.split_once(' '))
                .map_or("", |(_, message)| message)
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

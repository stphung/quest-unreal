//! Read-only views of the original challenge state for the Unreal renderer.
//! No RNG, moves, timers or rewards are applied here. Positions for strategy
//! boards and puzzles use [row, column]. Real-time fields use their native x,y.
use quest::{
    challenges::{self as c, ActiveMinigame as Game, ChallengeType as Kind, DifficultyInfo},
    GameState,
};
use serde_json::{json, Value};
use std::fmt::Debug;
include!(concat!(env!("OUT_DIR"), "/result_time.rs"));

// The same labels are used on invitations, on the result board and on the
// receipt after a real settlement. Only the caller decides the amounts.
pub(super) fn reward_label(r: c::menu::ChallengeReward, glass: bool, xp: u64) -> String {
    let mut label = r
        .description(glass)
        .trim_start_matches("Win: ")
        .replace('💎', "");
    if xp > 0 {
        if r == Default::default() {
            label.clear();
        } else {
            label.push_str(", ");
        }
        label.push_str(&format!("+{} XP", quest::utils::format::format_number(xp)));
    }
    label
}

// Quote the hero's actual prize from the invitation through the result.
// Only the final acknowledgement pays it.
fn prize<D: DifficultyInfo>(
    state: &GameState,
    fishing_cap: u32,
    d: &D,
    outcome: &str,
    view: &mut Value,
) {
    use quest::core::xp::xp_for_next_level;
    let glass = state.stormglass_discovered;
    let base = d.reward();
    let mut effective = if outcome.is_empty() || outcome == "Win" {
        let mut reward = base.within_fishing_limit(state.fishing.rank, fishing_cap);
        if reward.fishing_ranks < base.fishing_ranks {
            view["rewardCap"] = json!(format!("Fishing cap at rank {fishing_cap}"));
        }
        // Quest saturates prestige on settlement.
        reward.prestige_ranks = reward.prestige_ranks.min(u64::MAX - state.prestige_rank);
        reward
    } else {
        Default::default()
    };
    let mut xp = 0;
    if !outcome.is_empty() {
        // Keep the percent while playing. The hero may level between a win
        // and the claim. Match apply_challenge_rewards' integer conversion at
        // the CURRENT level, without applying anything to the live session.
        if !glass && effective.stormglass > 0 {
            let percent = effective.stormglass / 10;
            let level_xp = xp_for_next_level(state.character_level.max(1));
            xp = level_xp.saturating_mul(percent) / 100;
            effective.stormglass = 0;
            view["xpBasis"] = json!(format!("{percent}% of level XP"));
        }
        view["payout"] = json!({"prestige":effective.prestige_ranks,
            "fishing":effective.fishing_ranks,"stormglass":effective.stormglass,"xp":xp});
    }
    if effective != base {
        view["baseReward"] = json!(reward_label(base, glass, 0));
    }
    view["reward"] = json!(reward_label(effective, glass, xp));
}

fn options<D: DifficultyInfo>(all: &[D], state: &GameState, fishing_cap: u32) -> Vec<Value> {
    all.iter()
        .map(|d| {
            let mut entry = json!({"name":d.name(),"extra":d.extra_info().unwrap_or_default()});
            prize(state, fishing_cap, d, "", &mut entry);
            entry
        })
        .collect()
}

fn levels(kind: &Kind, state: &GameState, fishing_cap: u32) -> Vec<Value> {
    match kind {
        Kind::Chess => options(&c::ChessDifficulty::ALL, state, fishing_cap),
        Kind::FlappyBird => options(&c::FlappyBirdDifficulty::ALL, state, fishing_cap),
        Kind::Gomoku => options(&c::GomokuDifficulty::ALL, state, fishing_cap),
        Kind::Morris => options(&c::MorrisDifficulty::ALL, state, fishing_cap),
        Kind::Jezzball => options(&c::JezzballDifficulty::ALL, state, fishing_cap),
        Kind::Minesweeper => options(&c::MinesweeperDifficulty::ALL, state, fishing_cap),
        Kind::Snake => options(&c::SnakeDifficulty::ALL, state, fishing_cap),
        Kind::Sudoku => options(&c::SudokuDifficulty::ALL, state, fishing_cap),
        Kind::Rune => options(&c::RuneDifficulty::ALL, state, fishing_cap),
        Kind::Go => options(&c::GoDifficulty::ALL, state, fishing_cap),
        Kind::RunicShift => options(&c::RunicShiftDifficulty::ALL, state, fishing_cap),
        Kind::RunicLights => options(&c::RunicLightsDifficulty::ALL, state, fishing_cap),
        Kind::VaultWarden => options(&c::VaultWardenDifficulty::ALL, state, fishing_cap),
        Kind::ShardFusion => options(&c::ShardFusionDifficulty::ALL, state, fishing_cap),
    }
}

fn menu(state: &GameState, fishing_cap: u32) -> Value {
    let list = &state.challenge_menu;
    let offers: Vec<_> = list
        .challenges
        .iter()
        .map(|it| {
            json!({
                "title":it.title,"kind":format!("{:?}",it.challenge_type),
                "description":it.description,"hook":it.challenge_type.discovery_flavor()
            })
        })
        .collect();
    let tiers = list
        .challenges
        .get(list.selected_index)
        .map(|it| levels(&it.challenge_type, state, fishing_cap))
        .unwrap_or_default();
    json!({"kind":"Menu","offers":offers,"index":list.selected_index,"tier":list.selected_difficulty,
        "detail":list.viewing_detail,"tiers":tiers})
}

fn game<D: DifficultyInfo, R: Debug>(
    state: &GameState,
    fishing_cap: u32,
    kind: Kind,
    d: D,
    result: &Option<R>,
    forfeit: bool,
    mut view: Value,
) -> Value {
    let title = c::create_challenge(&kind).title;
    let outcome = result
        .as_ref()
        .map(|r| format!("{r:?}"))
        .unwrap_or_default();
    let delay = state
        .game_over_shown_at
        .map(|start| {
            GAME_OVER_COOLDOWN
                .saturating_sub(start.elapsed())
                .as_millis() as i64
        })
        .unwrap_or(-1);
    // Preserve the exact input gate, including the first key to begin it.
    view["closeInMs"] = json!(delay);
    if delay >= 0 {
        view["closeDelayMs"] = json!(GAME_OVER_COOLDOWN.as_millis());
    }
    view["kind"] = json!(format!("{kind:?}"));
    view["name"] = json!(title);
    view["difficulty"] = json!(d.name());
    prize(state, fishing_cap, &d, &outcome, &mut view);
    // A win or a draw is never a forfeit, even with a concession pending.
    view["forfeit"] = json!(forfeit && (outcome.is_empty() || outcome == "Loss"));
    view["outcome"] = json!(outcome);
    view
}

// Exercise the result formatter independently of a terminal position.
// A stale concession bit can coexist with a legal terminal move. This does
// not set any result or alter a board in the actual match tests.
#[test]
fn a_pending_concession_cannot_override_a_mate_or_stalemate() {
    use c::{ChessDifficulty, ChessResult};
    let state = GameState::new("Knight".into(), 0);
    let display = |result| {
        game(
            &state,
            quest::core::constants::BASE_MAX_FISHING_RANK,
            Kind::Chess,
            ChessDifficulty::Novice,
            &Some(result),
            true,
            json!({}),
        )
    };
    let won = display(ChessResult::Win);
    assert_eq!(won["forfeit"], false);
    assert_eq!(won["outcome"], "Win");
    assert!(won["payout"]["xp"].as_u64().unwrap() > 0);
    let draw = display(ChessResult::Draw);
    assert_eq!(draw["forfeit"], false);
    assert_eq!(draw["outcome"], "Draw");
    assert_eq!(draw["reward"], "No reward");
    assert_eq!(draw["payout"]["xp"], 0);
    assert_eq!(display(ChessResult::Loss)["forfeit"], true);
}

#[test]
fn aiming_before_launch_keeps_the_first_action_for_the_next_press() {
    let mut s = crate::Session::new();
    s.state.active_minigame = Some(Game::RunicShift(c::RunicShiftGame::new(
        c::RunicShiftDifficulty::Novice,
    )));
    let start = s.board().unwrap();
    s.input("Left");
    s.input("R");
    let aimed = s.board().unwrap();
    assert_ne!(aimed["cursor"], start["cursor"]);
    assert_eq!(aimed["waiting"], true);
    assert_eq!(aimed["canRaise"], false);
    assert_eq!(aimed["canSwap"], false);
    assert_eq!(aimed["grid"], start["grid"]);
    s.input("SpaceBar");
    let launched = s.board().unwrap();
    assert_eq!(launched["cursor"], aimed["cursor"]);
    assert_eq!(launched["grid"], start["grid"]);
    assert_eq!(launched["canRaise"], true);

    s.state.active_minigame = Some(c::jezzball::logic::start_jezzball_game(
        c::JezzballDifficulty::Novice,
    ));
    let start = s.board().unwrap();
    s.input("Up");
    s.input("X");
    let aimed = s.board().unwrap();
    assert_ne!(aimed["cursor"], start["cursor"]);
    assert_ne!(aimed["horizontal"], start["horizontal"]);
    assert_eq!(aimed["waiting"], true);
    s.input("Enter");
    let launched = s.board().unwrap();
    assert_eq!(launched["waiting"], false);
    assert_eq!(launched["cursor"], aimed["cursor"]);
    assert_eq!(launched["horizontal"], aimed["horizontal"]);
    assert!(launched["wall"].is_null());
}

#[test]
fn shard_routes_keep_the_merged_value_and_both_sources() {
    let mut s = crate::Session::new();
    let mut game = c::ShardFusionGame::new(c::ShardFusionDifficulty::Novice);
    game.board[0] = [2, 0, 2, 8];
    s.state.active_minigame = Some(Game::ShardFusion(game));
    s.input("Left");
    let board = s.board().unwrap();
    assert_eq!(board["before"][0], json!([2, 0, 2, 8]));
    assert_eq!(board["grid"][0], json!([4, 8, 0, 0]));
    assert_eq!(board["empty"], 14);
    assert_eq!(
        board["paths"],
        json!([
            [[0, 0], [0, 0], 4],
            [[0, 2], [0, 0], 4],
            [[0, 3], [0, 1], 8]
        ])
    );
}

#[test]
fn go_scores_include_the_advertised_head_start_once() {
    let mut s = crate::Session::new();
    let mut game = c::GoGame::new(c::GoDifficulty::Novice);
    // The board is empty after Black and White each pass once.
    for _ in 0..2 {
        assert!(c::go::logic::make_move(&mut game, c::GoMove::Pass));
    }
    s.state.active_minigame = Some(Game::Go(game));
    let board = s.board().unwrap();
    assert_eq!(board["passes"], 2);
    assert_eq!(board["final"][0], 0);
    assert_eq!(board["final"][1], board["whiteHeadStart"]);
}

fn ordered_line(mut line: Option<Vec<(usize, usize)>>) -> Option<Vec<(usize, usize)>> {
    if let Some(points) = &mut line {
        points.sort_unstable();
    }
    line
}

#[test]
fn gomoku_stroke_spans_both_sides_of_the_last_stone() {
    for (r, c) in [(0, 1), (1, 0), (1, 1), (1, -1)] {
        let point = |i: i32| ((7 + r * i) as usize, (7 + c * i) as usize);
        use c::gomoku::{logic::get_winning_line, Player, BOARD_SIZE};
        let mut board = [[None; BOARD_SIZE]; BOARD_SIZE];
        for i in -2..=2 {
            let (row, col) = point(i);
            board[row][col] = Some(Player::Human);
        }
        let line = ordered_line(get_winning_line(&board, 7, 7, Player::Human)).unwrap();
        assert_eq!(line[0], point(-2));
        assert_eq!(line[4], point(2));
    }
}

// A discovery or achievement can cover the board while the next tick
// still needs to advance the opponent's turn.
pub fn thinking(state: &GameState) -> bool {
    match state.active_minigame.as_ref() {
        Some(Game::Chess(g)) => g.ai_thinking,
        Some(Game::Gomoku(g)) => g.ai_thinking,
        Some(Game::Go(g)) => g.ai_thinking,
        Some(Game::Morris(g)) => g.ai_thinking,
        _ => false,
    }
}

/// Quest converts fishing ranks beyond the hero's Fishing Dock limit to
/// Stormglass, or to level XP before discovery.
pub fn view(state: &GameState, fishing_cap: u32) -> Option<Value> {
    macro_rules! board {
        ($g:ident,$kind:ident,$fields:expr) => {
            game(
                state,
                fishing_cap,
                Kind::$kind,
                $g.difficulty,
                &$g.game_result,
                $g.forfeit_pending,
                $fields,
            )
        };
    }
    let Some(active) = state.active_minigame.as_ref() else {
        return state
            .challenge_menu
            .is_open
            .then(|| menu(state, fishing_cap));
    };
    Some(match active {
        Game::FlappyBird(g) => {
            use c::flappy::types::{
                BIRD_COL, FLAP_ANIM_TICKS, GAME_HEIGHT, GAME_WIDTH, MAX_LIVES, PIPE_WIDTH,
            };
            // The engine rounds bird_y, and both opening rows are safe.
            // Express the visible gap as a half-open range of cell edges.
            let gates: Vec<_> = g
                .pipes
                .iter()
                .map(|p| {
                    let (top, bottom) = g.drawn_gap(p.gap_center, 1.);
                    json!([p.x, top as f64, (bottom + 1) as f64, p.passed])
                })
                .collect();
            board!(
                g,
                FlappyBird,
                json!({"w":GAME_WIDTH,"h":GAME_HEIGHT,"gates":gates,"gateWidth":PIPE_WIDTH,
                "x":BIRD_COL,"y":g.bird_y,"velocity":g.bird_velocity,"flap":g.flap_timer as f32/FLAP_ANIM_TICKS as f32,
                "score":g.score,"target":g.target_score,"lives":g.lives,"maxLives":MAX_LIVES,
                "scroll":g.tick_count as f64*g.pipe_speed,"waiting":g.waiting_to_start})
            )
        }
        Game::Snake(g) => {
            let snake: Vec<_> = g.snake.iter().map(|p| [p.x, p.y]).collect();
            board!(
                g,
                Snake,
                json!({"w":g.grid_width,"h":g.grid_height,
                "body":snake,"direction":g.direction.delta(),"nextDirection":g.next_direction.delta(),
                "food":[g.food.x,g.food.y],
                "score":g.score,"target":g.target_score,"waiting":g.waiting_to_start,
                "interval":g.move_interval_ms,"elapsed":g.accumulated_time_ms})
            )
        }
        Game::Jezzball(g) => {
            use c::jezzball::types::{WallOrientation, MAX_LIVES};
            let balls: Vec<_> = g.balls.iter().map(|b| [b.x, b.y, b.vx, b.vy]).collect();
            let wall = g.active_wall.map(|a| {
                json!([
                    a.pivot.x,
                    a.pivot.y,
                    a.orientation == WallOrientation::Horizontal,
                    a.neg_extent,
                    a.pos_extent,
                    a.neg_done,
                    a.pos_done
                ])
            });
            board!(
                g,
                Jezzball,
                json!({"w":g.grid_width,"h":g.grid_height,"blocked":g.blocked,
                "cursor":[g.cursor.x,g.cursor.y],"horizontal":g.orientation==WallOrientation::Horizontal,
                "wall":wall,"balls":balls,"score":g.captured_percent,"target":g.target_percent,
                "lives":g.lives,"maxLives":MAX_LIVES,"waiting":g.waiting_to_start})
            )
        }
        Game::RunicShift(g) => board!(g, RunicShift, surge(g)),
        Game::RunicLights(g) => board!(
            g,
            RunicLights,
            json!({
            "grid":g.board,"cursor":g.cursor,"par":g.par,"moves":g.moves,"limit":g.move_limit,
            "lit":g.lit_count(),"total":g.total_cells()})
        ),
        Game::VaultWarden(g) => {
            use c::vault_warden::{logic::is_crate_deadlocked, types::Cell};
            let grid: Vec<Vec<bool>> = g
                .grid
                .iter()
                .map(|row| row.iter().map(|&v| v == Cell::Wall).collect())
                .collect();
            let stuck: Vec<_> = g
                .crate_positions
                .iter()
                .copied()
                .filter(|&p| is_crate_deadlocked(g, p))
                .collect();
            board!(
                g,
                VaultWarden,
                json!({"walls":grid,"goals":g.goal_positions,"boxes":g.crate_positions,
                "stuck":stuck,"hero":g.player_pos,"moves":g.moves,"attempts":g.attempts_remaining,
                "maxAttempts":g.attempts_max,"score":g.crates_on_goals(),"target":g.total_crates()})
            )
        }
        Game::Minesweeper(g) => {
            // Hidden mines and their surrounding counts never cross the ABI.
            let grid: Vec<Vec<i32>> = g
                .grid
                .iter()
                .map(|row| {
                    row.iter()
                        .map(|v| {
                            if !v.revealed {
                                if v.flagged {
                                    -2
                                } else {
                                    -1
                                }
                            } else if v.has_mine {
                                -3
                            } else {
                                i32::from(v.adjacent_mines)
                            }
                        })
                        .collect()
                })
                .collect();
            board!(
                g,
                Minesweeper,
                json!({"grid":grid,"cursor":g.cursor,"flags":g.flags_placed,
                 "total":g.total_mines,"remaining":g.mines_remaining(),"started":g.first_click_done})
            )
        }
        Game::Sudoku(g) => board!(
            g,
            Sudoku,
            json!({"grid":g.board,"given":g.given,"conflicts":g.conflicts,
             "cursor":[g.cursor_row,g.cursor_col],"open":g.board.iter().flatten().filter(|&&n|n==0).count()})
        ),
        Game::Rune(g) => {
            use c::rune::FeedbackMark;
            let guesses: Vec<_> = g
                .guesses
                .iter()
                .map(|guess| {
                    let feedback: Vec<_> = guess
                        .feedback
                        .iter()
                        .map(|mark| match mark {
                            FeedbackMark::Exact => 2,
                            FeedbackMark::Misplaced => 1,
                            FeedbackMark::Wrong => 0,
                        })
                        .collect();
                    json!([guess.runes, feedback])
                })
                .collect();
            let reveal =
                matches!(g.game_result, Some(c::RuneResult::Loss)).then_some(&g.secret_code);
            board!(
                g,
                Rune,
                json!({"guesses":guesses,"draft":g.current_guess,"cur":g.cursor_slot,"slots":g.num_slots,
                "colors":g.num_runes,"remaining":g.guesses_remaining(),"limit":g.max_guesses,"duplicates":g.allow_duplicates,
                "warning":g.reject_message.as_deref().unwrap_or_default(),"answer":reveal})
            )
        }
        Game::ShardFusion(g) => {
            use c::shard_fusion::{ShardFusionAnimState as A, SLIDE_TICKS};
            let (sliding, flash) = match g.anim_state {
                A::Idle => (0., 0.),
                A::Sliding(n) => (n as f32 / SLIDE_TICKS as f32, 0.),
                // Unreal plays its own burst on entry into the flash phase.
                A::Flashing(_) => (0., 1.),
            };
            let paths: Vec<_> = g
                .slide_moves
                .iter()
                .map(|s| (s.from, s.to, g.board[s.to.0][s.to.1]))
                .collect();
            let empty = g.board.iter().flatten().filter(|&&n| n == 0).count();
            board!(
                g,
                ShardFusion,
                json!({"grid":g.board,"score":g.score,"highest":g.highest_tile(),"target":g.difficulty.target_value(),
                "empty":empty,"merges":g.merged_cells,"before":g.pre_slide_board,"paths":paths,
                "sliding":sliding,"flash":flash,"slideTicks":SLIDE_TICKS})
            )
        }
        Game::Chess(g) => {
            use quest::chess_engine::{Color, Piece, Position};
            let cell = |(file, rank): (u8, u8)| [7 - rank, file];
            let board = g.board;
            let turn = board.get_turn_color();
            let map: Vec<_> = (0..8)
                .rev()
                .flat_map(|rank| {
                    (0..8).map(move |file| {
                        let Some(p) = board.get_piece(Position::new(rank, file)) else {
                            return 0;
                        };
                        let shade = if p.get_color() == Color::White { 1 } else { -1 };
                        shade
                            * match p {
                                Piece::Pawn(..) => 1,
                                Piece::Knight(..) => 2,
                                Piece::Bishop(..) => 3,
                                Piece::Rook(..) => 4,
                                Piece::Queen(..) => 5,
                                Piece::King(..) => 6,
                            }
                    })
                })
                .collect();
            // A friendly piece can be blocked, pinned or unable to answer check.
            // Ask Quest about this exact cursor without showing its destinations
            // early, changing the live selection, or simulating a reply.
            let can_select = g.game_result.is_none()
                && !g.ai_thinking
                && g.is_player_turn()
                && g.cursor_on_player_piece()
                && (g.selected_square == Some(g.cursor) || g.clone().select_piece_at_cursor());
            let recent: Vec<_> = g.move_history.iter().rev().take(6).collect();
            board!(
                g,
                Chess,
                json!({"pieces":map,"cursor":cell(g.cursor),"selected":g.selected_square.map(cell),
                "legal":g.legal_move_destinations.iter().copied().map(cell).collect::<Vec<_>>(),
                "last":g.last_move.map(|(a,b)|[cell(a),cell(b)]),"moves":recent,"count":g.move_history.len(),
                "white":g.player_is_white,"ai":g.ai_thinking,"canSelect":can_select,
                "turnWhite":turn==Color::White,"inCheck":board.is_in_check(turn)})
            )
        }
        Game::Gomoku(g) => {
            let field: Vec<i32> = g
                .board
                .iter()
                .flatten()
                .map(|v| match v {
                    Some(c::gomoku::Player::Human) => 1,
                    Some(c::gomoku::Player::Ai) => 2,
                    _ => 0,
                })
                .collect();
            board!(
                g,
                Gomoku,
                json!({"pieces":field,"w":g.board.len(),"cursor":g.cursor,"last":g.last_move,
                "count":g.move_history.len(),"line":ordered_line(g.winning_line.clone()),"ai":g.ai_thinking})
            )
        }
        Game::Go(g) => {
            let field: Vec<i32> = g
                .board
                .iter()
                .flatten()
                .map(|v| match v {
                    Some(c::Stone::Black) => 1,
                    Some(c::Stone::White) => 2,
                    _ => 0,
                })
                .collect();
            let last = match g.last_move {
                Some(c::GoMove::Place(r, col)) => Some([r, col]),
                _ => None,
            };
            let totals = g
                .game_result
                .as_ref()
                .map(|_| c::go::logic::calculate_score(&g.board));
            board!(
                g,
                Go,
                json!({"pieces":field,"w":g.board.len(),"cursor":g.cursor,"last":last,"ko":g.ko_point,
                "passes":g.consecutive_passes,"black":g.captured_by_black,"white":g.captured_by_white,
                "whiteHeadStart":c::go::logic::WHITE_HEAD_START,
                "legal":c::go::logic::is_legal_move(g,g.cursor.0,g.cursor.1),"ai":g.ai_thinking,"final":totals})
            )
        }
        Game::Morris(g) => {
            use c::morris::{MorrisMove as M, Player};
            let field: Vec<i32> = g
                .board
                .iter()
                .map(|v| match v {
                    Some(Player::Human) => 1,
                    Some(Player::Ai) => 2,
                    _ => 0,
                })
                .collect();
            let legal: Vec<_> = c::morris::logic::get_legal_moves(g)
                .into_iter()
                .filter_map(|m| match m {
                    M::Move { from, to } if Some(from) == g.selected_position => Some(to),
                    M::Capture(p) => Some(p),
                    _ => None,
                })
                .collect();
            let last = g.last_move.as_ref().map(|m| match m {
                M::Move { to, .. } => *to,
                M::Place(p) | M::Capture(p) => *p,
            });
            board!(
                g,
                Morris,
                json!({"pieces":field,"cur":g.cursor,"picked":g.selected_position,"lastIndex":last,
                "legal":legal,"phase":format!("{:?}",g.phase),"capture":g.must_capture,
                "hand":g.pieces_to_place,"played":g.pieces_on_board,"ai":g.ai_thinking})
            )
        }
    })
}

fn surge(g: &c::RunicShiftGame) -> Value {
    use c::runic_shift::types::{
        BlockState, BoardAnimation as Animation, FallingBlockAnim, RuneColor, GRID_COLS, GRID_ROWS,
        MAX_LIVES,
    };
    let symbol = |v: RuneColor| RuneColor::ALL.iter().position(|&s| s == v).unwrap() + 1;
    let mut grid = g
        .grid
        .map(|row| row.map(|b| b.map_or(0, |v| symbol(v.color))));
    let clearing = g
        .grid
        .map(|row| row.map(|b| b.is_some_and(|v| v.state == BlockState::Clearing)));
    let mut paths = Vec::new();
    let mut t = 0.;
    let progress = |full: u64, left: u64| full.saturating_sub(left) as f64 / full.max(1) as f64;
    let moving = |cells: &mut [[usize; GRID_COLS]; GRID_ROWS],
                  paths: &mut Vec<Value>,
                  items: &[FallingBlockAnim]| {
        for b in items {
            cells[b.to_row][b.col] = 0;
            paths.push(json!([symbol(b.color), b.from_row, b.col, b.to_row, b.col]));
        }
    };
    let motion = match &g.board_animation {
        Some(Animation::Swap(a)) => {
            t = progress(a.duration_ms, a.remaining_ms);
            for (from, to, block) in [
                (a.left_col, a.right_col, a.left_block),
                (a.right_col, a.left_col, a.right_block),
            ] {
                grid[a.row][to] = 0;
                if let Some(b) = block {
                    paths.push(json!([symbol(b.color), a.row, from, a.row, to]));
                }
            }
            "Swap"
        }
        Some(Animation::Fall(a)) => {
            t = progress(a.duration_ms, a.remaining_ms);
            moving(&mut grid, &mut paths, &a.blocks);
            "Fall"
        }
        Some(Animation::Rise(a)) => {
            t = progress(a.duration_ms, a.remaining_ms);
            moving(&mut grid, &mut paths, &a.blocks);
            for (col, color) in grid[GRID_ROWS - 1].iter_mut().enumerate() {
                paths.push(json!([*color, GRID_ROWS, col, GRID_ROWS - 1, col]));
                *color = 0;
            }
            "Rise"
        }
        None if g.clear_timer_ms > 0 => "Clear",
        None => "",
    };
    // A swap can include one empty cell. Cursor movement remains legal
    // during both settling and clearing, even while swap and rise are busy.
    let settled = !g.waiting_to_start && !g.has_active_animation() && g.clear_timer_ms == 0;
    let pair = &g.grid[g.cursor_row][g.cursor_col..=g.cursor_col + 1];
    let swappable = settled
        && pair.iter().any(Option::is_some)
        && pair.iter().flatten().all(|b| b.state == BlockState::Normal);
    json!({"grid":grid,"clearing":clearing,"paths":paths,"t":t,
        "canSwap":swappable,"canRaise":settled,"motion":motion,
        "cursor":[g.cursor_row,g.cursor_col],"next":g.next_row.map(symbol),
        "lives":g.lives,"maxLives":MAX_LIVES,"waiting":g.waiting_to_start,
        "targetRow":g.target_line_row,"chain":g.current_chain,"peak":g.best_chain,"danger":g.has_danger(),
        "above":g.runes_at_or_above_target_line(),"rise":g.rise_accumulated_ms,"interval":g.rise_interval_ms,
        "cleared":g.clears,"matches":g.matches,"flash":g.clear_flash_ms})
}

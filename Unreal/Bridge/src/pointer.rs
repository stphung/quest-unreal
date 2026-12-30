//! A pointer for Quest's keyboard screens.
//!
//! Quest gives each screen a cursor that the arrow keys move. A click names the
//! row, tab or square it landed on. This walks the same cursor there with the
//! same keys, so Quest still decides where it may stand, and only then presses
//! the key that acts on it. A click can do nothing that the keyboard cannot.
use super::Session;
use quest::{
    achievements::Act,
    deep::DeepView,
    enhancement::SoulforgePhase,
    input::{GameOverlay, HavenConfirmation},
    loom::{self, types::BuildStep},
    stormglass::types::ExchangePhase,
    ActiveMinigame as Game,
};
use std::cmp::Ordering::{Greater, Less};

/// A cursor that would move if one of its keys were pressed now.
struct Cursor {
    area: &'static str,
    /// The row, then the column. A list has one column, and a row of tabs one row.
    at: [usize; 2],
    /// The keys to the previous row, next row, previous column and next column.
    keys: [&'static str; 4],
}

fn list(area: &'static str, row: usize) -> Cursor {
    Cursor {
        area,
        at: [row, 0],
        keys: ["Up", "Down", "", ""],
    }
}

fn tabs(area: &'static str, column: usize) -> Cursor {
    Cursor {
        area,
        at: [0, column],
        keys: ["", "", "Left", "Right"],
    }
}

fn square(area: &'static str, row: usize, column: usize) -> Cursor {
    Cursor {
        area,
        at: [row, column],
        keys: ["Up", "Down", "Left", "Right"],
    }
}

/// Squares count from the top left of the board as the player sees it. These
/// are the coordinates that `boards::view` publishes as [row, column].
fn board(game: &Game) -> Vec<Cursor> {
    macro_rules! playing {
        ($game:ident, $cursors:expr) => {
            // While Quest asks about a forfeit, an arrow key would answer it.
            if $game.forfeit_pending {
                Vec::new()
            } else {
                $cursors.into()
            }
        };
    }
    if game.has_game_result() {
        return Vec::new();
    }
    match game {
        Game::Chess(g) => {
            let (file, rank) = g.cursor;
            playing!(g, [square("square", usize::from(7 - rank), file.into())])
        }
        Game::Go(g) => playing!(g, [square("square", g.cursor.0, g.cursor.1)]),
        Game::Gomoku(g) => playing!(g, [square("square", g.cursor.0, g.cursor.1)]),
        Game::Minesweeper(g) => playing!(g, [square("square", g.cursor.0, g.cursor.1)]),
        Game::RunicLights(g) => playing!(g, [square("square", g.cursor.0, g.cursor.1)]),
        Game::Sudoku(g) => playing!(g, [square("square", g.cursor_row, g.cursor_col)]),
        Game::RunicShift(g) => playing!(g, [square("square", g.cursor_row, g.cursor_col)]),
        Game::Jezzball(g) => {
            let [x, y] = [g.cursor.x, g.cursor.y].map(|n| usize::try_from(n).unwrap_or(0));
            playing!(g, [square("square", y, x)])
        }
        Game::Rune(g) => {
            // Up and Down turn the stone in the current slot. They go round.
            let stone = g.current_guess[g.cursor_slot].unwrap_or(usize::MAX);
            playing!(
                g,
                [
                    tabs("slot", g.cursor_slot),
                    Cursor {
                        area: "stone",
                        at: [stone, 0],
                        keys: ["Up", "Up", "", ""],
                    },
                ]
            )
        }
        // `reach` places this one. Its points are not on a grid.
        Game::Morris(g) => playing!(g, [list("point", g.cursor)]),
        // Every arrow is a move in these, so there is nothing to point at.
        Game::FlappyBird(_) | Game::Snake(_) | Game::ShardFusion(_) | Game::VaultWarden(_) => {
            Vec::new()
        }
    }
}

impl Session {
    /// Handle `area:row,column` or `area:row,column:key`. An area that is not
    /// open, a place that is not there and an unknown name all do nothing.
    pub(super) fn pick(&mut self, request: &str) {
        let mut parts = request.splitn(3, ':');
        let area = parts.next().unwrap_or_default();
        let place = parts.next().and_then(|place| {
            let (row, column) = place.split_once(',')?;
            Some([row.parse().ok()?, column.parse().ok()?])
        });
        if place.is_some_and(|place| self.reach(area, place)) {
            if let Some(key) = parts.next() {
                self.input(key);
            }
        }
    }

    fn reach(&mut self, area: &str, to: [usize; 2]) -> bool {
        // The arrows follow the threads of the Loom and the lines of a Morris
        // board, and cannot reach every point from every other in a few steps.
        if area == "point" && self.cursor(area).is_some() {
            if let Some(Game::Morris(g)) = self.state.active_minigame.as_mut() {
                let there = to[0] < g.board.len() && !g.ai_thinking;
                if there {
                    g.cursor = to[0];
                }
                return there;
            }
        }
        if area == "nodes" && self.cursor(area).is_some() {
            let graph = self.ui.loom.loom_graph.as_ref();
            let node = graph.and_then(|g| g.graph.node_indices().find(|n| n.index() == to[0]));
            if node.is_some() {
                self.ui.loom.selected_graph_node = node;
                self.ui.loom.demolish_pending = false;
            }
            return node.is_some();
        }
        // Standing anywhere twice means that there is no way there. The list
        // ends or goes round before it, or the board is not taking moves.
        let mut visited = Vec::new();
        while let Some(Cursor { at, keys, .. }) = self.cursor(area) {
            let key = match (to[0].cmp(&at[0]), to[1].cmp(&at[1])) {
                (Less, _) => keys[0],
                (Greater, _) => keys[1],
                (_, Less) => keys[2],
                (_, Greater) => keys[3],
                _ => return true,
            };
            if key.is_empty() || visited.contains(&at) {
                break;
            }
            visited.push(at);
            self.input(key);
        }
        false
    }

    fn cursor(&self, area: &str) -> Option<Cursor> {
        self.cursors().into_iter().find(|c| c.area == area)
    }

    /// Every cursor on the screen that has the keyboard. The order is Quest's,
    /// from `handle_game_input`, with the roster and its accounts in front.
    fn cursors(&self) -> Vec<Cursor> {
        let ui = &self.ui;
        if ui.summary.is_some() || ui.surge.is_some() {
            return Vec::new();
        }
        if !self.has_game_panel() {
            let accounts = self.library.as_ref().and_then(|l| l.cursor());
            let Some(lobby) = &ui.profiles.lobby else {
                return Vec::new();
            };
            return match accounts {
                Some(row) => row.map(|row| list("accounts", row)).into_iter().collect(),
                None if ui.profiles.save_warning.is_empty() => {
                    let row = lobby.cursor().map(|row| list("heroes", row));
                    let figure = lobby.figure().map(|column| tabs("figures", column));
                    row.or(figure).into_iter().collect()
                }
                None => Vec::new(),
            };
        }
        match &ui.overlay {
            GameOverlay::None | GameOverlay::VaultSelection { .. } => {}
            GameOverlay::Achievements { title_browser, .. } if title_browser.showing => {
                return vec![list("titles", title_browser.selected_index)];
            }
            GameOverlay::Achievements { browser, .. } => {
                let sections = browser.selected_act.categories();
                let section = sections
                    .iter()
                    .position(|c| *c == browser.selected_category);
                return vec![
                    Cursor {
                        area: "acts",
                        at: [0, usize::from(browser.selected_act == Act::ActII)],
                        keys: ["", "", "Tab", "Tab"],
                    },
                    tabs("sections", section.unwrap_or(0)),
                    list("entries", browser.selected_index),
                ];
            }
            // A decision or a notice. Most take any key as an answer.
            _ => return Vec::new(),
        }
        if ui.haven.showing {
            return match ui.haven.confirmation {
                HavenConfirmation::None => vec![list("rooms", ui.haven.selected_room)],
                HavenConfirmation::Build | HavenConfirmation::Forge => Vec::new(),
            };
        }
        if ui.forge.open {
            return match ui.forge.phase {
                SoulforgePhase::Menu => vec![list("gear", ui.forge.selected_slot)],
                SoulforgePhase::Confirming => {
                    vec![tabs("tithe", usize::from(ui.forge.soul_tithe))]
                }
                SoulforgePhase::Hammering
                | SoulforgePhase::ResultSuccess
                | SoulforgePhase::ResultFailure
                | SoulforgePhase::Cancelled(_) => Vec::new(),
            };
        }
        if ui.market.open {
            return match ui.market.phase {
                ExchangePhase::Menu => vec![list("services", ui.market.selected_item)],
                ExchangePhase::ChronoSurge => vec![list("surges", ui.market.surge_selected)],
                ExchangePhase::InvokeTrial => vec![list("trials", ui.market.trial_selected)],
                ExchangePhase::SigilsList => vec![list("sigils", ui.market.sigil_selected_slot)],
                ExchangePhase::SigilPick => vec![list("draws", ui.market.sigil_pick_selected)],
                ExchangePhase::InvokeTrialConfirm
                | ExchangePhase::InvokeTrialRolling
                | ExchangePhase::InvokeTrialForfeitConfirm
                | ExchangePhase::SigilUnlockConfirm
                | ExchangePhase::SigilEtchConfirm
                | ExchangePhase::SigilRerollConfirm
                | ExchangePhase::SigilRolling
                | ExchangePhase::SigilForfeitConfirm
                | ExchangePhase::SigilResult
                | ExchangePhase::StormLureConfirm => Vec::new(),
            };
        }
        if ui.deep.open {
            let deep = &ui.deep;
            // A report comes before everything else.
            let told = self.deep.session.pending_results.is_empty();
            if !told || (deep.promotion_pending && !deep.event_modal_open) {
                return Vec::new();
            }
            if deep.event_modal_open {
                return vec![list("answers", deep.event_choice_index)];
            }
            let mut open = vec![list("crew", deep.selected_index)];
            if deep.staging_mission_index.is_none() {
                let tab = DeepView::TABS.iter().position(|v| *v == deep.view);
                open.extend(tab.map(|tab| tabs("tabs", tab)));
            }
            return open;
        }
        if ui.loom.open {
            let Some(build) = &ui.loom.build else {
                let node = ui
                    .loom
                    .selected_graph_node
                    .map_or(usize::MAX, |n| n.index());
                return vec![list("nodes", node)];
            };
            return match &build.step {
                BuildStep::SelectRecipe { cursor } => {
                    let tiers = loom::unlocked_tiers(&self.loom);
                    let tier = tiers.iter().position(|tier| *tier == build.tier);
                    let mut open = vec![list("recipes", *cursor)];
                    open.extend(tier.map(|tier| tabs("weights", tier)));
                    open
                }
                BuildStep::SelectSourcesA { cursor, .. }
                | BuildStep::SelectSourcesB { cursor, .. } => vec![list("sources", *cursor)],
                BuildStep::Confirm | BuildStep::Blocked { .. } => Vec::new(),
            };
        }
        if let GameOverlay::VaultSelection { selected_index, .. } = &ui.overlay {
            return vec![list("vault", *selected_index)];
        }
        if let Some(game) = &self.state.active_minigame {
            return board(game);
        }
        let menu = &self.state.challenge_menu;
        match (menu.is_open, menu.viewing_detail) {
            (true, true) => vec![list("tiers", menu.selected_difficulty)],
            (true, false) => vec![list("offers", menu.selected_index)],
            (false, _) => Vec::new(),
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use quest::{
        achievements::data::ALL_ACHIEVEMENTS,
        challenges::{create_challenge, ChallengeType},
        deep::{self, MercArchetype, MercQuality, MissionStatus},
        fixtures, haven, EquipmentSlot,
    };
    use serde_json::{json, Value};

    /// Press a key, or `QuestPick:`, as the viewport does.
    fn press(s: &mut Session, key: &str) -> Value {
        s.input(key);
        s.render(Vec::new());
        serde_json::from_slice(s.frame.as_bytes()).unwrap()
    }

    fn open(s: &mut Session, keys: &[&str]) -> Value {
        keys.iter().fold(Value::Null, |_, key| press(s, key))
    }

    fn pick(s: &mut Session, area: &str, row: usize, column: usize) -> Value {
        press(s, &format!("QuestPick:{area}:{row},{column}"))
    }

    fn veteran() -> Session {
        let now = quest::core::clock::UtcTime::now().as_secs();
        let mut s = Session::new();
        s.state = fixtures::endgame("Rowan", now, &mut rand::rng());
        s.state.stormglass = 1_000_000;
        s.state.prestige_rank = 1_000;
        s
    }

    /// A mission under way, others to choose from and hands to send.
    fn warband() -> Session {
        let mut rng = rand::rng();
        let mut s = veteran();
        s.deep = fixtures::deep_state_active(quest::core::clock::UtcTime::now());
        for (id, archetype) in (1..).zip(MercArchetype::ALL) {
            let hand = deep::generate_mercenary(id, *archetype, MercQuality::Common, &mut rng);
            s.deep.session.roster.insert(id, hand);
        }
        s.deep.session.available_missions =
            deep::generate_mission_pool(&s.deep.persistent, &[], &mut rng);
        s
    }

    fn playing(kind: ChallengeType) -> Session {
        let mut s = Session::new();
        s.state
            .challenge_menu
            .add_challenge(create_challenge(&kind));
        open(&mut s, &["Tab", "Enter", "Enter"]);
        assert!(s.state.active_minigame.is_some(), "{kind:?}");
        s
    }

    /// Visit every row from both ends, and read the cursor that Unreal draws.
    fn visit(s: &mut Session, area: &str, count: usize, at: &str) {
        assert!(count > 1, "{area} needs a choice to test");
        for row in (0..count).chain((0..count).rev()).chain([count - 1, 0]) {
            assert_eq!(
                pick(s, area, row, 0).pointer(at),
                Some(&json!(row)),
                "{area}"
            );
        }
        // Past the end the cursor stays on the list and no key follows.
        let past = press(s, &format!("QuestPick:{area}:{count},0:Escape"));
        assert_eq!(past.pointer(at), Some(&json!(count - 1)), "{area}");
        pick(s, area, 0, 0);
    }

    #[test]
    fn every_list_follows_the_pointer() {
        let mut s = veteran();
        for kind in [ChallengeType::Chess, ChallengeType::Go, ChallengeType::Rune] {
            s.state
                .challenge_menu
                .add_challenge(create_challenge(&kind));
        }
        open(&mut s, &["Tab"]);
        visit(&mut s, "offers", 3, "/panel/board/index");
        let chosen = press(&mut s, "QuestPick:offers:2,0:Enter");
        assert_eq!(chosen["panel"]["board"]["detail"], true);
        assert_eq!(chosen["panel"]["board"]["index"], 2);
        visit(&mut s, "tiers", 4, "/panel/board/tier");
        let begun = press(&mut s, "QuestPick:tiers:3,0:Enter");
        assert_eq!(begun["panel"]["board"]["difficulty"], "Master");
        assert_eq!(begun["panel"]["board"]["kind"], "Rune");

        let mut s = veteran();
        s.haven.discovered = true;
        open(&mut s, &["Text:h"]);
        let rooms = haven::HavenRoomId::ALL.len();
        visit(&mut s, "rooms", rooms, "/panel/haven/cursor");
        let offer = press(&mut s, "QuestPick:rooms:0,0:Enter");
        assert_eq!(offer["panel"]["haven"]["phase"], "Build");

        let mut s = veteran();
        s.enhancement.discovered = true;
        open(&mut s, &["Text:s"]);
        visit(&mut s, "gear", 7, "/panel/forge/cursor");
    }

    #[test]
    fn the_roster_and_its_accounts_follow_the_pointer() {
        let Some(root) = crate::regression::isolated_profile(
            "pointer::tests::the_roster_and_its_accounts_follow_the_pointer",
        ) else {
            return;
        };
        let mut s = Session::new();
        s.start_roster_from(&root, root.join("no-terminal-save"), false)
            .unwrap();
        let mut key = |name: &str| {
            s.with_files(|s| {
                s.input(name);
                s.panel()
            })
        };
        // The first screen asks for a name, so there is no row to point at.
        assert_eq!(key("QuestPick:heroes:0,0:Enter")["lobby"]["page"], "create");
        for (i, name) in ["Ash", "Birch"].iter().enumerate() {
            if i > 0 {
                // The row after the last hero creates another.
                key(&format!("QuestPick:heroes:{i},0:Enter"));
            }
            for c in name.chars() {
                key(&format!("Text:{c}"));
            }
            // Clicking the chosen figure again keeps it.
            for (column, figure) in [(1, "female"), (1, "female"), (0, "male"), (1, "female")] {
                let shown = key(&format!("QuestPick:figures:0,{column}"));
                assert_eq!(shown["lobby"]["figure"], figure);
            }
            assert_eq!(key("QuestPick:figures:0,2")["lobby"]["figure"], "female");
            assert_eq!(key("Enter")["lobby"]["page"], "heroes");
            // The roster has its own arrows, and no pair to point at.
            let shown = key("QuestPick:figures:0,0");
            assert_eq!(shown["lobby"]["heroes"][0]["figure"], "female");
        }
        for row in [0, 2, 1, 1, 0] {
            let shown = key(&format!("QuestPick:heroes:{row},0"));
            assert_eq!(shown["lobby"]["cursor"], row);
        }
        let stale = key("QuestPick:heroes:3,0:Enter");
        assert_eq!(stale["lobby"]["page"], "heroes");
        assert_eq!(stale["lobby"]["cursor"], 2);
        let renaming = key("QuestPick:heroes:1,0:Text:r");
        assert_eq!(renaming["lobby"]["page"], "rename");
        key("Escape");

        // Two copies, the heroes here and the row that imports another.
        for id in ["import-1700000000", "import-1700000001"] {
            std::fs::create_dir(root.join(id)).unwrap();
        }
        let shown = key("Tab");
        assert_eq!(shown["accounts"]["rows"].as_array().unwrap().len(), 4);
        for row in [0, 3, 2, 0, 1, 3] {
            let shown = key(&format!("QuestPick:accounts:{row},0"));
            assert_eq!(shown["accounts"]["cursor"], row);
        }
        // This list goes round. A row that has gone must not be chosen, and
        // the roster behind the list is out of reach.
        assert_eq!(key("QuestPick:accounts:4,0:Enter")["accounts"]["cursor"], 3);
        assert_eq!(key("QuestPick:heroes:0,0:Enter")["accounts"]["cursor"], 3);
        let back = key("QuestPick:accounts:1,0:Enter");
        assert!(back["accounts"].is_null());
        assert_eq!(back["lobby"]["page"], "heroes");

        // Both were saved in the same second, so either can come first.
        let second = back["lobby"]["heroes"][1]["name"].clone();
        let playing = key("QuestPick:heroes:1,0:Enter");
        assert!(playing["lobby"].is_null());
        assert_eq!(second, s.state.character_name.as_str());
    }

    #[test]
    fn achievements_follow_the_pointer() {
        let mut s = Session::new();
        for achievement in ALL_ACHIEVEMENTS {
            s.achievements.unlock(achievement.id, None);
        }
        let shown = open(&mut s, &["Text:a"]);
        let browser = &shown["panel"]["achievements"];
        let sections = browser["categories"].as_array().unwrap().len();
        let entries = browser["entries"].as_array().unwrap().len();
        visit(&mut s, "entries", entries, "/panel/achievements/selected");
        for section in (0..sections).rev() {
            let shown = pick(&mut s, "sections", 0, section);
            assert_eq!(shown["panel"]["achievements"]["category"], section);
        }
        for act in [1, 0, 0, 1, 1, 0] {
            let shown = pick(&mut s, "acts", 0, act);
            assert_eq!(shown["panel"]["achievements"]["act"], act);
        }
        let shown = open(&mut s, &["Text:t"]);
        let titles = shown["panel"]["achievements"]["titles"].as_array().unwrap();
        let (count, last) = (titles.len(), titles.last().unwrap()["name"].clone());
        let hints = &shown["panel"]["achievements"]["hints"];
        assert_eq!(hints[1]["enabled"], true);
        assert_eq!(hints[2]["enabled"], false);
        assert_eq!(
            press(&mut s, "BackSpace")["panel"]["achievements"]["titlesOpen"],
            true
        );
        visit(&mut s, "titles", count, "/panel/achievements/titleSelected");
        let worn = press(&mut s, &format!("QuestPick:titles:{},0:Enter", count - 1));
        assert_eq!(worn["panel"]["achievements"]["activeTitle"], last);
        assert_eq!(
            press(&mut s, "T")["panel"]["achievements"]["hints"][2]["enabled"],
            true
        );
        assert_eq!(
            press(&mut s, "BackSpace")["panel"]["achievements"]["activeTitle"],
            ""
        );
    }

    #[test]
    fn stormglass_and_the_soulforge_follow_the_pointer() {
        let mut s = veteran();
        open(&mut s, &["Text:g"]);
        visit(&mut s, "services", 4, "/panel/exchange/cursor");
        let phase = |frame: &Value| frame["panel"]["exchange"]["phase"].clone();
        assert_eq!(
            phase(&press(&mut s, "QuestPick:services:1,0:Enter")),
            "ChronoSurge"
        );
        let options = quest::stormglass::types::CHRONO_SURGE_OPTIONS.len();
        visit(&mut s, "surges", options, "/panel/exchange/cursor");
        press(&mut s, "Escape");
        // A list that has just closed cannot be chosen from.
        let menu = press(&mut s, "QuestPick:surges:0,0:Enter");
        assert_eq!(phase(&menu), "Menu");
        assert!(!s.state.chrono_surge_active);
        assert_eq!(
            phase(&press(&mut s, "QuestPick:services:2,0:Enter")),
            "SigilsList"
        );
        s.state.storm_sigils.slots_unlocked = 3;
        visit(&mut s, "sigils", 4, "/panel/exchange/cursor");
        assert_eq!(
            phase(&press(&mut s, "QuestPick:sigils:1,0:Enter")),
            "SigilEtchConfirm"
        );
        assert_eq!(phase(&press(&mut s, "Text:y")), "SigilRolling");
        assert_eq!(
            phase(&press(&mut s, "QuestPick:draws:1,0:Enter")),
            "SigilRolling"
        );
        std::thread::sleep(std::time::Duration::from_millis(210));
        assert_eq!(phase(&press(&mut s, "Enter")), "SigilPick");
        visit(&mut s, "draws", 3, "/panel/exchange/cursor");
        assert_eq!(
            phase(&press(&mut s, "QuestPick:draws:2,0:Enter")),
            "SigilResult"
        );

        let mut s = veteran();
        s.state.stormglass = 1_000_000;
        open(&mut s, &["Text:g", "Enter", "Text:y"]);
        std::thread::sleep(std::time::Duration::from_millis(210));
        assert_eq!(phase(&press(&mut s, "Enter")), "InvokeTrial");
        visit(&mut s, "trials", 3, "/panel/exchange/cursor");

        // Only the later levels offer the guaranteed attempt.
        let mut s = veteran();
        s.enhancement.discovered = true;
        s.enhancement.set_level(2, 8);
        s.state.prestige_rank = 1_000_000;
        open(&mut s, &["Text:s"]);
        let offer = press(&mut s, "QuestPick:gear:2,0:Enter");
        assert_eq!(offer["panel"]["forge"]["phase"], "Confirming");
        for tithe in [1, 0, 0, 1, 1] {
            let shown = pick(&mut s, "tithe", 0, tithe);
            assert_eq!(shown["panel"]["forge"]["tithe"], tithe == 1);
        }
        assert_eq!(s.enhancement.level(2), 8);
    }

    #[test]
    fn the_deep_follows_the_pointer() {
        let mut s = warband();
        let shown = open(&mut s, &["Text:d"]);
        let tabs = shown["panel"]["deep"]["tabs"].as_array().unwrap().len();
        for tab in (0..tabs).rev().chain(0..tabs) {
            let shown = pick(&mut s, "tabs", 0, tab);
            let deep = &shown["panel"]["deep"];
            assert_eq!(deep["tab"], tab);
            let rows = deep["rows"].as_array().unwrap().len();
            if rows > 1 {
                visit(&mut s, "crew", rows, "/panel/deep/selected");
            }
        }
        // Recruiting spends at once, so a stale row must not reach that key.
        pick(&mut s, "tabs", 0, 4);
        let (marks, hands) = (s.deep.session.warband_marks, s.deep.session.roster.len());
        press(&mut s, "QuestPick:crew:99,0:Enter");
        assert_eq!(s.deep.session.warband_marks, marks);
        assert_eq!(s.deep.session.roster.len(), hands);
        // Choosing a squad holds the tabs still.
        pick(&mut s, "tabs", 0, 2);
        s.deep.session.active_missions.clear();
        let squad = press(&mut s, "QuestPick:crew:0,0:Enter");
        assert_eq!(squad["panel"]["deep"]["mode"], "Squad");
        assert_eq!(pick(&mut s, "tabs", 0, 0)["panel"]["deep"]["mode"], "Squad");
        let chosen = press(&mut s, "QuestPick:crew:0,0:SpaceBar");
        assert_eq!(chosen["panel"]["deep"]["rows"][0]["chosen"], true);
    }

    #[test]
    fn a_check_in_follows_the_pointer() {
        let mut s = warband();
        let mission = &mut s.deep.session.active_missions[0];
        mission.events = deep::generate_mission_events(
            mission.mission_type,
            mission.layer,
            MercArchetype::ALL,
            &mut rand::rng(),
        );
        mission.events.truncate(1);
        mission.pending_event_index = 1;
        mission.status = MissionStatus::EventPending;
        let id = mission.id;
        s.deep.session.active_missions.retain(|m| m.id == id);
        open(&mut s, &["Text:d"]);
        pick(&mut s, "tabs", 0, 1);
        let shown = press(&mut s, "QuestPick:crew:0,0:Enter");
        let answers = shown["panel"]["deep"]["modal"]["rows"]
            .as_array()
            .map(Vec::len);
        let choices = s.deep.session.active_missions[0].events[0].choices.len();
        assert!(answers.is_some_and(|rows| rows >= choices), "{shown}");
        visit(&mut s, "answers", choices, "/panel/deep/modal/selected");
        // The list behind the question is out of reach.
        pick(&mut s, "crew", 0, 0);
        assert!(s.ui.deep.event_modal_open);
        press(&mut s, "QuestPick:answers:1,0:Enter");
        let event = &s.deep.session.active_missions[0].events[0];
        assert_eq!(event.resolved_choice, Some(1));
    }

    #[test]
    fn the_loom_follows_the_pointer() {
        let mut s = Session::new();
        loom::complete_discovery(&mut s.loom);
        while loom::unlocked_tiers(&s.loom).len() < 2 {
            let p = &mut s.loom.persistent;
            let needs = &p.patterns[p.active_pattern].requirements;
            let rates = needs
                .iter()
                .map(|r| (r.resource, r.required_rate))
                .collect();
            let time = needs
                .iter()
                .map(|r| r.sustain_duration_secs)
                .fold(0., f64::max);
            assert!(loom::tick_pattern_sustain(p, &rates, time + 1.));
        }
        let shown = open(&mut s, &["Text:l"]);
        let nodes = shown["panel"]["loom"]["nodes"].as_array().unwrap().len();
        for node in (0..nodes).chain((0..nodes).rev()) {
            let shown = pick(&mut s, "nodes", node, 0);
            assert_eq!(shown["panel"]["loom"]["selected"], node);
        }
        pick(&mut s, "nodes", 1, 0);
        assert_eq!(
            pick(&mut s, "nodes", nodes, 0)["panel"]["loom"]["selected"],
            1
        );
        // Moving away cancels a demolition, as every other key does.
        s.ui.loom.demolish_pending = true;
        pick(&mut s, "nodes", 0, 0);
        assert!(!s.ui.loom.demolish_pending);

        open(&mut s, &["Text:b"]);
        for tier in [1, 0, 1, 0] {
            let shown = pick(&mut s, "weights", 0, tier);
            let build = &shown["panel"]["loom"]["build"];
            assert_eq!(build["tier"], build["tiers"][tier]);
        }
        let recipes = s.ui.loom.build.as_ref().unwrap().available_recipes.len();
        visit(&mut s, "recipes", recipes, "/panel/loom/build/cursor");
    }

    #[test]
    fn every_square_follows_the_pointer() {
        use ChallengeType::*;
        for (kind, rows, columns) in [
            (Chess, 8, 8),
            (Go, 9, 9),
            (Gomoku, 15, 15),
            (Minesweeper, 9, 9),
            (RunicLights, 3, 3),
            (Sudoku, 9, 9),
            (RunicShift, 12, 5),
            (Jezzball, 0, 0),
        ] {
            let mut s = playing(kind.clone());
            let timed = matches!(kind, RunicShift | Jezzball);
            let shown = if timed {
                // Aim without starting. The first action then starts the round.
                let waiting = pick(&mut s, "square", 0, 0);
                assert_eq!(waiting["panel"]["board"]["cursor"], json!([0, 0]));
                assert_eq!(waiting["panel"]["board"]["waiting"], true, "{kind:?}");
                let started = press(&mut s, "QuestPick:square:0,0:SpaceBar");
                assert_eq!(started["panel"]["board"]["waiting"], false);
                started
            } else {
                press(&mut s, "Other")
            };
            let (rows, columns) = if kind == Jezzball {
                let size = |side: &str| shown["panel"]["board"][side].as_u64().unwrap() as usize;
                (size("h"), size("w"))
            } else {
                (rows, columns)
            };
            let last = (rows - 1, columns - 1);
            for (row, column) in [(0, 0), last, (0, last.1), (last.0, 0), (rows / 2, 1)] {
                let shown = pick(&mut s, "square", row, column);
                let expected = if kind == Jezzball {
                    json!([column, row])
                } else {
                    json!([row, column])
                };
                assert_eq!(shown["panel"]["board"]["cursor"], expected, "{kind:?}");
            }
        }
    }

    #[test]
    fn morris_points_and_rune_stones_follow_the_pointer() {
        let mut s = playing(ChallengeType::Morris);
        for point in (0..24).chain([5, 23, 0]) {
            let shown = pick(&mut s, "point", point, 0);
            assert_eq!(shown["panel"]["board"]["cur"], point);
        }
        let placed = press(&mut s, "QuestPick:point:9,0:Enter");
        assert_ne!(placed["panel"]["board"]["pieces"][9], 0);
        let shown = press(&mut s, "QuestPick:point:24,0:Enter");
        assert_eq!(shown["panel"]["board"]["cur"], 9);

        let mut s = playing(ChallengeType::Rune);
        let shown = press(&mut s, "Other");
        let board = &shown["panel"]["board"];
        let [slots, stones] = ["slots", "colors"].map(|k| board[k].as_u64().unwrap() as usize);
        for slot in (0..slots).rev() {
            for stone in [stones - 1, 0, 1, 1] {
                pick(&mut s, "slot", 0, slot);
                let board = &pick(&mut s, "stone", stone, 0)["panel"]["board"];
                assert_eq!(board["cur"], slot);
                assert_eq!(board["draft"][slot], stone);
            }
        }
        assert!(!pick(&mut s, "stone", stones, 0)["panel"]["board"]["draft"][0].is_null());
    }

    /// The same presses must follow, so that a click costs and wins the same.
    #[test]
    fn a_click_plays_exactly_what_the_arrows_play() {
        let mut keys = playing(ChallengeType::Chess);
        let mut clicks = playing(ChallengeType::Chess);
        // The pawn in front of the king starts under the cursor.
        open(&mut keys, &["Enter", "Up", "Up", "Enter"]);
        open(
            &mut clicks,
            &["QuestPick:square:6,4:Enter", "QuestPick:square:4,4:Enter"],
        );
        let board = |s: &mut Session| press(s, "Other")["panel"]["board"].clone();
        let (keys, clicks) = (board(&mut keys), board(&mut clicks));
        for field in [
            "pieces",
            "cursor",
            "selected",
            "last",
            "ai",
            "count",
            "turnWhite",
        ] {
            assert_eq!(keys[field], clicks[field], "{field}");
        }
        assert_eq!(clicks["count"], 1);

        // The opponent is thinking, so neither the cursor nor the key may act.
        let mut s = playing(ChallengeType::Gomoku);
        press(&mut s, "QuestPick:square:7,7:Enter");
        let thinking = press(&mut s, "QuestPick:square:0,0:Enter");
        assert_eq!(thinking["panel"]["board"]["cursor"], json!([7, 7]));
        let stones = thinking["panel"]["board"]["pieces"].as_array().unwrap();
        assert_eq!(stones.iter().filter(|stone| **stone != 0).count(), 1);
    }

    #[test]
    fn a_click_never_answers_a_question_it_did_not_point_at() {
        let mut s = playing(ChallengeType::Go);
        assert_eq!(press(&mut s, "Escape")["panel"]["board"]["forfeit"], true);
        let asked = press(&mut s, "QuestPick:square:0,0:Enter");
        assert_eq!(asked["panel"]["board"]["forfeit"], true);
        let lost = press(&mut s, "Escape");
        assert_ne!(lost["panel"]["board"]["outcome"], "");
        // The first real key after a result starts Quest's delay. A click on
        // the finished board must not.
        press(&mut s, "QuestPick:square:0,0:Enter");
        assert!(s.state.game_over_shown_at.is_none());

        let mut s = playing(ChallengeType::Minesweeper);
        s.ui.overlay = GameOverlay::HavenDiscovery;
        press(&mut s, "QuestPick:square:0,0:Enter");
        assert!(matches!(s.ui.overlay, GameOverlay::HavenDiscovery));
        s.ui.overlay = GameOverlay::None;
        let flagged = press(&mut s, "QuestPick:square:0,1:Text:f");
        assert_eq!(flagged["panel"]["board"]["grid"][0][1], -2);

        // Nothing is open, or the request makes no sense.
        let mut s = veteran();
        let level = s.state.character_level;
        for request in [
            "heroes:0,0:Enter",
            "rooms:0,0:Enter",
            "square:0,0:Enter",
            "",
            ":",
            "rooms",
            "rooms:one,two:Enter",
            "rooms:3:Enter",
            "rooms:-1,0:Enter",
            "elsewhere:0,0:Escape",
        ] {
            press(&mut s, &format!("QuestPick:{request}"));
            assert!(!s.has_game_panel(), "{request}");
        }
        assert_eq!(s.state.character_level, level);
        assert!(s.ui.profiles.lobby.is_none() && !s.ui.quit);
    }

    /// Keeping gear through a prestige is a row of checkboxes. A click ticks
    /// one, and cannot start the prestige that Enter confirms.
    #[test]
    fn the_vault_follows_the_pointer() {
        let mut s = veteran();
        assert!(s.state.equipment.get(EquipmentSlot::Armor).is_some());
        s.haven.discovered = true;
        s.haven.rooms.insert(haven::HavenRoomId::Vault, 2);
        s.ui.overlay = GameOverlay::VaultSelection {
            selected_index: 0,
            selected_slots: Vec::new(),
            confirm_pending: false,
        };
        visit(&mut s, "vault", 7, "/panel/haven/cursor");
        let rank = s.state.prestige_rank;
        let kept = press(&mut s, "QuestPick:vault:1,0:SpaceBar");
        assert_eq!(kept["panel"]["haven"]["vault"]["items"][1]["checked"], true);
        let left = press(&mut s, "QuestPick:vault:1,0:SpaceBar");
        assert_eq!(
            left["panel"]["haven"]["vault"]["items"][1]["checked"],
            false
        );
        assert_eq!(s.state.prestige_rank, rank);
    }
}

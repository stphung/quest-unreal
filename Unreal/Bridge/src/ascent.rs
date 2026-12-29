//! Test driver for Tools/ascent.py. Compiled only into the test executable.
use super::*;
use quest::{
    achievements::AchievementId,
    challenges::{ActiveMinigame, ChallengeType},
    character::prestige::can_prestige,
    haven::{can_forge_stormbreaker, tier_cost, HavenRoomId},
    input::GameOverlay,
};
use std::path::PathBuf;

// Replaced only in the throwaway playtest build.
fn clock(_ms: u64) {
    unreachable!("Use Tools/ascent.py")
}

fn keys(s: &mut Session, sequence: &[&str]) {
    for key in sequence {
        s.input(key);
        assert!(!s.ui.quit);
    }
}

fn move_to(s: &mut Session, from: usize, to: usize, previous: &str, next: &str) {
    for _ in 0..from.abs_diff(to) {
        s.input(if from > to { previous } else { next });
    }
}

// Solve from the visible board. Enumerate the first row, then chase each
// remaining light down into the next row. No solution or reward injection.
fn lights(s: &mut Session) {
    let Some(ActiveMinigame::RunicLights(game)) = &s.state.active_minigame else {
        unreachable!()
    };
    let n = game.size;
    let mut cursor = game.cursor;
    let mut plan = None;
    for row in 0..1usize << n {
        let mut board = game.board.clone();
        let mut moves = vec![];
        for r in 0..n {
            for c in 0..n {
                if if r == 0 {
                    row & (1 << c) != 0
                } else {
                    board[r - 1][c]
                } {
                    moves.push((r, c));
                    for row in &mut board[r.saturating_sub(1)..=(r + 1).min(n - 1)] {
                        row[c] ^= true;
                    }
                    if c > 0 {
                        board[r][c - 1] ^= true;
                    }
                    if c + 1 < n {
                        board[r][c + 1] ^= true;
                    }
                }
            }
        }
        if !board[n - 1].iter().any(|v| *v) && moves.len() <= game.move_limit as usize {
            plan = Some(moves);
            break;
        }
    }
    for (r, c) in plan.unwrap() {
        move_to(s, cursor.0, r, "Up", "Down");
        move_to(s, cursor.1, c, "Left", "Right");
        s.input("SpaceBar");
        cursor = (r, c);
    }
}

// A Master rune player. Only guesses and their public feedback are used.
fn runes(s: &mut Session) {
    use quest::challenges::rune::calculate_feedback;
    let Some(ActiveMinigame::Rune(game)) = &s.state.active_minigame else {
        unreachable!()
    };
    let n = game.num_runes;
    let slots = game.num_slots;
    let mut options: Vec<Vec<usize>> = (0..n.pow(slots as u32))
        .map(|mut index| {
            (0..slots)
                .map(|_| {
                    let r = index % n;
                    index /= n;
                    r
                })
                .collect()
        })
        .collect();
    while let Some(ActiveMinigame::Rune(game)) = &s.state.active_minigame {
        if game.game_result.is_some() {
            break;
        }
        if let Some(previous) = game.guesses.last() {
            options.retain(|candidate| {
                calculate_feedback(&previous.runes, candidate) == previous.feedback
            });
        }
        let choice = if game.guesses.is_empty() {
            (0..slots).collect()
        } else {
            options[options.len() / 2].clone()
        };
        for (i, index) in choice.into_iter().enumerate() {
            if i > 0 {
                s.input("Right");
            }
            for _ in 0..=index {
                s.input("Up");
            }
        }
        s.input("Enter");
    }
}

fn play_challenge(s: &mut Session) -> bool {
    if let Some(game) = &s.state.active_minigame {
        assert!(game.has_game_result());
        s.input("Enter");
        return true;
    }
    // Leave the other games in the list. Quest excludes duplicates itself.
    let Some(index) = s.state.challenge_menu.challenges.iter().position(|c| {
        matches!(
            c.challenge_type,
            ChallengeType::RunicLights | ChallengeType::Rune
        )
    }) else {
        return false;
    };
    let is_lights = matches!(
        s.state.challenge_menu.challenges[index].challenge_type,
        ChallengeType::RunicLights
    );
    s.input("Tab");
    move_to(s, 0, index, "Up", "Down");
    keys(s, &["Enter", "Down", "Down", "Down", "Enter"]);
    if is_lights {
        lights(s);
    } else {
        runes(s);
    }
    assert!(s.state.active_minigame.as_ref().unwrap().has_game_result());
    s.input("Enter");
    true
}

fn manage_haven(s: &mut Session) -> bool {
    if !s.haven.discovered {
        return false;
    }
    let forged = s.achievements.is_unlocked(AchievementId::TheStormbreaker);
    let can_forge = s.haven.has_storm_forge()
        && !forged
        && can_forge_stormbreaker(&s.achievements, s.state.prestige_rank).2;
    let mut rooms = HavenRoomId::ALL;
    rooms.sort_by_key(|&room| (s.haven.room_tier(room), room != HavenRoomId::FishingDock));
    for room in rooms {
        let forging = room == HavenRoomId::StormForge && can_forge;
        if !forging {
            let Some(tier) = s.haven.next_tier(room) else {
                continue;
            };
            let reserve = if forged { 50 } else { 5 };
            if !s.haven.can_build(room) || tier_cost(room, tier) + reserve > s.state.prestige_rank {
                continue;
            }
        }
        let before = s.state.prestige_rank;
        s.input("H");
        move_to(
            s,
            0,
            HavenRoomId::ALL.iter().position(|v| *v == room).unwrap(),
            "Up",
            "Down",
        );
        keys(s, &["Enter", "Enter", "H"]);
        assert!(s.state.prestige_rank < before);
        println!(
            "Haven {:?} T{} PR {} -> {} forge={}",
            room,
            s.haven.room_tier(room),
            before,
            s.state.prestige_rank,
            forging
        );
        return true;
    }
    false
}

fn improve(s: &mut Session) -> bool {
    if !s.enhancement.discovered {
        return false;
    }
    let (i, &level) = s
        .enhancement
        .levels
        .iter()
        .enumerate()
        .min_by_key(|(_, level)| **level)
        .unwrap();
    if level >= quest::enhancement::MAX_ENHANCEMENT_LEVEL {
        return false;
    }
    let cost = quest::enhancement::soul_tithe_cost(level + 1)
        .unwrap_or_else(|| quest::enhancement::enhancement_cost(level + 1));
    if s.state.prestige_rank < cost + if level < 4 { 15 } else { 60 } {
        return false;
    }
    s.input("S");
    move_to(s, 0, i, "Up", "Down");
    keys(s, &["Enter", "Right", "Enter"]);
    true
}

fn act(s: &mut Session, t: u64) {
    if !matches!(s.ui.overlay, GameOverlay::None) {
        s.input("Enter");
        return;
    }
    if s.state.active_minigame.is_some() {
        play_challenge(s);
        return;
    }
    if s.has_panel() {
        s.input("Escape");
        return;
    }
    if !t.is_multiple_of(30) {
        return;
    }
    if s.state.total_prestige_count < 2 && can_prestige(&s.state) {
        keys(s, &["P", "Y"]);
        if let GameOverlay::VaultSelection { .. } = &s.ui.overlay {
            keys(s, &["SpaceBar", "Enter"]);
            if s.has_panel() {
                s.input("Enter");
            }
        }
        assert_eq!(s.state.character_level, 1);
        return;
    }
    if s.deep.persistent.discovered {
        let current = s.state.ascension_level;
        // Spend the last Ascension only once we can still afford passage.
        // Account access is checked *after* the PR debit on that keypress.
        let next = current + 1;
        let last = quest::core::constants::LAST_LOOM_ZONE_ID;
        let reserve = if next == quest::ascension::types::MAX_ASCENSION_LEVEL {
            quest::zones::get_zone(last).unwrap().prestige_requirement
        } else {
            0
        };
        if s.state.prestige_rank >= reserve + quest::ascension::types::ascension_cost(next)
            && quest::ascension::can_ascend(
                current,
                s.state.prestige_rank,
                s.deep.persistent.deepest_layer_reached,
                s.loom.persistent.completed_pattern_count(),
            )
        {
            keys(s, &["U", "Y"]);
            assert_eq!(s.state.ascension_level, current + 1);
            println!("Ascension {}", current + 1);
            return;
        }
        if s.loom.persistent.discovered && t.is_multiple_of(1800) {
            weave(s);
            return;
        }
        if t.is_multiple_of(300) {
            warband(s);
            return;
        }
    }
    if play_challenge(s) || manage_haven(s) || improve(s) {
        return;
    }
    // Passive Power Core and Woven Reality income alone does not re-run
    // account unlocks. A reset after the PR requirement is met does.
    let resync = s.state.zone_progression.current_zone_id == s.deep.persistent.fracture_zone_cap
        && s.state.cached_loom_zone_cap > s.state.zone_progression.current_zone_id
        && !s
            .state
            .zone_progression
            .is_zone_unlocked(s.state.zone_progression.current_zone_id + 1)
        && s.state.prestige_rank
            >= quest::zones::get_zone(s.state.zone_progression.current_zone_id + 1)
                .unwrap()
                .prestige_requirement;
    if can_prestige(&s.state) && (s.state.prestige_rank < 10 || resync) {
        keys(s, &["P", "Y"]);
        if let GameOverlay::VaultSelection { .. } = &s.ui.overlay {
            if s.haven.last_vault_selections.is_empty() {
                s.input("SpaceBar");
            }
            s.input("Enter");
            if s.has_panel() {
                s.input("Enter");
            }
        }
    }
}

#[test]
#[ignore = "Run Tools/ascent.py to create a private clock and profile"]
fn play() {
    let out = PathBuf::from(std::env::var_os("QUEST_ASCENT").unwrap());
    let ticks: u64 = std::env::var("QUEST_TICKS").unwrap().parse().unwrap();
    let until = std::env::var("QUEST_UNTIL").unwrap();
    let mut t: u64 = std::fs::read_to_string(out.join("ticks"))
        .unwrap_or_default()
        .parse()
        .unwrap_or(0);
    let epoch: u64 = std::fs::read_to_string(out.join("epoch"))
        .unwrap_or_default()
        .parse()
        .unwrap_or_else(|_| {
            SystemTime::now()
                .duration_since(UNIX_EPOCH)
                .unwrap()
                .as_millis() as u64
        });
    std::fs::write(out.join("epoch"), epoch.to_string()).unwrap();
    let mut offline: u64 = std::fs::read_to_string(out.join("offline"))
        .unwrap_or_default()
        .parse()
        .unwrap_or(0);
    let instant = |t, off| clock(epoch + off + t * quest::TICK_INTERVAL_MS);
    instant(t, offline);
    let mut s = Session::new();
    s.resume().unwrap();
    let mut highest = 0;
    let mut seen = std::collections::BTreeSet::new();
    let mut layers = 0;
    let mut patterns = 0;
    let mut complete = false;
    let mut signal = false;
    while t < ticks {
        t += 1;
        instant(t, offline);
        act(&mut s, t);
        if !s.ui.blocking() {
            s.tick_game();
        }
        // Log out between missions. The unmodified load path must resolve
        // the result, apply offline credit, and persist account milestones.
        if t.is_multiple_of(900)
            && !s.has_panel()
            && s.deep.persistent.discovered
            && (s.deep.persistent.deepest_layer_reached < quest::deep::GATEWAY_LAYER
                || (t.is_multiple_of(18000)
                    && s.loom.persistent.discovered
                    && !s.loom.persistent.nodes.iter().any(|n| n.upgrading)))
        {
            let now = quest::core::clock::UtcTime::now();
            let seconds = s
                .deep
                .session
                .active_missions
                .iter()
                .map(|m| (m.ends_at - now).as_secs() + 1)
                .min()
                .unwrap_or_else(|| {
                    if s.loom.persistent.discovered
                        && s.deep.persistent.deepest_layer_reached >= quest::deep::GATEWAY_LAYER
                    {
                        if s.state.ascension_level < quest::ascension::types::MAX_ASCENSION_LEVEL
                            || s.state.prestige_rank < quest::vessel::LAUNCH_PR_COST
                        {
                            12 * 3600
                        } else {
                            0
                        }
                    } else if s.deep.session.available_merc_count() == 0 {
                        3600
                    } else {
                        0
                    }
                });
            if seconds > 0 {
                s.save();
                offline += 1000 * seconds as u64;
                instant(t, offline);
                std::fs::write(out.join("offline"), offline.to_string()).unwrap();
                std::fs::write(out.join("ticks"), t.to_string()).unwrap();
                s = Session::new();
                s.resume().unwrap();
            }
        }
        let z = s.state.zone_progression.current_zone_id;
        let layer = s.deep.persistent.deepest_layer_reached;
        let count = s.loom.persistent.completed_pattern_count();
        let milestone = z > highest || layer > layers || count > patterns;
        let ready = quest::vessel::can_launch(&s.state, count);
        if milestone
            || t.is_multiple_of(360000)
            || t == 1
            || (!signal && s.state.vessel_signal_discovered)
            || ready
        {
            highest = highest.max(z);
            layers = layers.max(layer);
            patterns = patterns.max(count);
            println!("tick {t} zone {z}.{} lv {} P{} resets {} fish {}/{} forge {} D{} layer {} A{} loom {} patterns {} wins {} dungeons {} achievements {}",
                s.state.zone_progression.current_subzone_id,s.state.character_level,s.state.prestige_rank,s.state.total_prestige_count,
                s.state.fishing.rank,s.state.fishing.leviathan_encounters,s.achievements.is_unlocked(AchievementId::TheStormbreaker),
                s.deep.persistent.discovered,layer,s.state.ascension_level,s.loom.persistent.discovered,count,
                s.achievements.total_minigame_wins,s.achievements.total_dungeons_completed,s.achievements.unlocked.len());
            // Holds the frame to the contract, with values no quick test reaches.
            s.render(Vec::new());
            if (milestone && seen.insert((z, layer, count)))
                || !signal && s.state.vessel_signal_discovered
                || ready
            {
                std::fs::write(out.join(format!("tick-{t}.json")), s.frame.as_bytes()).unwrap();
            }
            s.save();
            if milestone || s.state.vessel_signal_discovered && !signal || ready {
                let dir = out.join(format!("save-{t}"));
                std::fs::create_dir_all(&dir).unwrap();
                for file in std::fs::read_dir(out.join("Saved/QuestProfiles"))
                    .unwrap()
                    .flatten()
                {
                    if file.path().extension().is_some_and(|e| e == "json") {
                        std::fs::copy(file.path(), dir.join(file.file_name())).unwrap();
                    }
                }
                std::fs::write(
                    dir.join("clock"),
                    (epoch + offline + t * quest::TICK_INTERVAL_MS).to_string(),
                )
                .unwrap();
            }
            std::fs::write(out.join("ticks"), t.to_string()).unwrap();
        }
        if s.state.vessel_signal_discovered && !signal {
            println!("First signal, tick {t}");
            signal = true;
        }
        if (signal && until == "Signal")
            || ready
            || (until == "Fracture" && s.deep.persistent.fracture_zone_cap >= 30)
            || (until == "Deep" && s.deep.persistent.discovered)
            || (until == "Loom" && s.loom.persistent.discovered)
        {
            complete = true;
            break;
        }
    }
    s.save();
    std::fs::write(out.join("ticks"), t.to_string()).unwrap();
    println!("Stop at tick {t} highest {highest}, target {until}");
    if complete && signal {
        let mut reloaded = Session::new();
        reloaded.resume().unwrap();
        assert!(reloaded.state.vessel_signal_discovered);
        assert_eq!(s.state.ascension_level, reloaded.state.ascension_level);
        assert_eq!(
            s.loom.persistent.completed_pattern_count(),
            reloaded.loom.persistent.completed_pattern_count()
        );
        assert_eq!(
            s.deep.persistent.deepest_layer_reached,
            reloaded.deep.persistent.deepest_layer_reached
        );
        assert_eq!(s.state.prestige_rank, reloaded.state.prestige_rank);
        assert_eq!(
            s.achievements.unlocked.len(),
            reloaded.achievements.unlocked.len()
        );
        assert!(!reloaded.state.vessel_launched);
        if until == "LaunchReady" {
            assert!(quest::vessel::can_launch(
                &reloaded.state,
                reloaded.loom.persistent.completed_pattern_count()
            ));
        }
        println!("Reload verified. Signal retained. Vessel has not launched.");
    }
    assert!(complete, "playtest did not reach {until} in {ticks} ticks");
}

// A player policy, not a second progression engine. All purchases and dispatch
// decisions below are attempts through the normal keyboard routing.
fn warband(s: &mut Session) {
    use quest::deep::{MercStatus, MissionType::*};
    if !s.deep.session.pending_results.is_empty() {
        s.input("D");
        while !s.deep.session.pending_results.is_empty() {
            s.input("Enter");
        }
        s.input("Escape");
        return;
    }
    if !s.deep.session.active_missions.is_empty()
        || s.deep.persistent.deepest_layer_reached >= quest::deep::GATEWAY_LAYER
    {
        return;
    }
    let rank = s.deep.persistent.guild_rank;
    let corps = &s.deep.session;
    let cash = corps.warband_marks;
    let roster = corps
        .roster
        .values()
        .filter(|m| !matches!(m.status, MercStatus::Lost));
    let size = roster.clone().count();
    let recruits = &corps.recruit_pool;
    if size < 5 {
        if let Some((i, _)) = recruits
            .candidates
            .iter()
            .enumerate()
            .filter(|(i, _)| recruits.recruit_costs[*i] <= cash)
            .max_by_key(|(_, m)| m.effective_power())
        {
            keys(s, &["D", "Left"]);
            move_to(s, 0, i, "Up", "Down");
            keys(s, &["Enter", "Escape"]);
            return;
        }
    }
    if quest::deep::guild_upgrade_cost(rank).is_some_and(|cost| cash >= cost)
        && rank
            .next()
            .and_then(|r| r.required_breakthrough_layer())
            .is_none_or(|i| s.deep.persistent.layer_record(i).is_some_and(|l| l.cleared))
    {
        keys(s, &["D", "Left", "Left", "G", "Escape"]);
        return;
    }
    if let Some(i) = roster
        .clone()
        .position(|m| quest::deep::can_promote(m, rank, cash).is_ok())
    {
        keys(s, &["D", "Left", "Left"]);
        move_to(s, 0, i, "Up", "Down");
        keys(s, &["P", "Enter", "Escape"]);
        return;
    }
    let mut team: Vec<_> = roster
        .filter(|m| m.is_available())
        .enumerate()
        .map(|(i, m)| (i, m.effective_power()))
        .collect();
    team.sort_by_key(|(_, p)| std::cmp::Reverse(*p));
    team.truncate(5);
    if team.is_empty() {
        return;
    }
    let power: u32 = team.iter().map(|(_, p)| p).sum();
    let candidate = corps
        .available_missions
        .iter()
        .enumerate()
        .filter(|(_, m)| m.marks_cost <= cash)
        .max_by_key(|(_, m)| {
            let priority = match m.mission_type {
                GatewayExpedition | Breakthrough if power >= m.min_squad_power => 9,
                Expedition if power >= m.min_squad_power => 6,
                Recon if power >= m.min_squad_power => 5,
                SupplyRun => 4,
                Recon => 3,
                _ => 1,
            };
            (priority, m.layer, std::cmp::Reverse(m.marks_cost))
        });
    let Some((idx, m)) = candidate else {
        return;
    };
    println!(
        "Team of {} power {} guild {} marks {} sends {:?} layer {} needs {}",
        team.len(),
        power,
        rank.0,
        cash,
        m.mission_type,
        m.layer,
        m.min_squad_power
    );
    keys(s, &["D", "Right", "Right"]);
    move_to(s, 0, idx, "Up", "Down");
    s.input("Enter");
    team.sort_unstable();
    let mut previous = 0;
    for (i, _) in team {
        move_to(s, previous, i, "Up", "Down");
        s.input("SpaceBar");
        previous = i;
    }
    keys(s, &["Enter", "Escape"]);
    assert!(!s.deep.session.active_missions.is_empty());
}

use quest::loom::{self, graph::LoomGraphNode, Resource};

fn move_loom(s: &mut Session, target: LoomGraphNode) -> bool {
    s.input("L");
    assert!(s.panel().is_object());
    for _ in 0..5 {
        s.input("Left");
    }
    // Nearest-neighbour links can skip several columns, especially when the
    // active sink also consumes a raw material. Explore reachable selections
    // with actual keystrokes. All leftmost nodes share one vertical list.
    let selected = |s: &Session| s.ui.loom.selected_graph_node.unwrap();
    let start = selected(s);
    let mut paths = std::collections::VecDeque::from([Vec::new()]);
    let mut visited = std::collections::HashSet::new();
    while let Some(path) = paths.pop_front() {
        for _ in 0..5 {
            s.input("Left");
        }
        for _ in 0..6 {
            if selected(s) == start {
                break;
            }
            s.input("Down");
        }
        assert_eq!(selected(s), start);
        keys(s, &path);
        let current = selected(s);
        if s.ui.loom.loom_graph.as_ref().unwrap().graph[current] == target {
            return true;
        }
        if visited.insert(current) {
            for key in ["Right", "Down", "Up", "Left"] {
                let mut next = path.clone();
                next.push(key);
                paths.push_back(next);
            }
        }
    }
    s.input("Escape");
    false
}

fn dependencies(resource: Resource, plan: &mut Vec<Resource>) {
    if !plan.contains(&resource) {
        if let Some(recipe) = loom::recipes::all_recipes()
            .iter()
            .find(|r| r.output == resource)
        {
            dependencies(recipe.input_a, plan);
            dependencies(recipe.input_b, plan);
            plan.push(resource);
        }
    }
}

fn weave(s: &mut Session) {
    // Recovery for a late account that spent its last Ascension before it
    // had the entry PR. Pause WR production so the next prestige level
    // stops receding. A normal Vault reset will resync the unlocked zones.
    let entry = quest::core::constants::FIRST_LOOM_ZONE_ID;
    if s.state.ascension_level == quest::ascension::types::MAX_ASCENSION_LEVEL
        && !s.state.zone_progression.is_zone_unlocked(entry)
        && s.state.prestige_rank >= quest::zones::get_zone(entry).unwrap().prestige_requirement
    {
        if let Some(i) = s
            .loom
            .persistent
            .shuttles
            .iter()
            .position(|s| s.output == Resource::WovenReality)
        {
            assert!(move_loom(s, LoomGraphNode::Shuttle(i)));
            keys(s, &["D", "D", "Escape"]);
            println!("Retire Woven Reality shuttle while preparing a prestige");
        }
        return;
    }
    // Upgrade extractors, never shuttles. The terminal deliberately ignores
    // U on a shuttle, even though the balance simulator upgrades them.
    let nodes: Vec<_> = s
        .loom
        .persistent
        .nodes
        .iter()
        .filter(|node| {
            node.unlocked
                && !node.upgrading
                && node.level < 11
                && node.buffer >= node.buffer_capacity * 0.5
        })
        .map(|n| n.id)
        .collect();
    for id in nodes {
        assert!(move_loom(s, LoomGraphNode::Extractor(id)));
        keys(s, &["U", "Escape"]);
        assert!(s.loom.persistent.nodes[id.index()].upgrading);
    }
    let l = &s.loom.persistent;
    let Some(pattern) = l.patterns.get(l.active_pattern) else {
        return;
    };
    let mut plan = vec![];
    for req in &pattern.requirements {
        dependencies(req.resource, &mut plan);
    }
    let n = l.shuttles.len();
    // Only free unused leaves. A pattern can temporarily monopolize a
    // column's incoming arrows. In that case revisit it after the next weave.
    let spare: Vec<_> = (0..n)
        .rev()
        .filter(|&i| {
            !plan.contains(&l.shuttles[i].output)
                && !l.shuttles.iter().any(|r| {
                    r.sources_a
                        .iter()
                        .chain(r.sources_b.iter())
                        .any(|&x| x == loom::LoomNodeRef::Shuttle(i))
                })
        })
        .collect();
    for i in spare {
        if !move_loom(s, LoomGraphNode::Shuttle(i)) {
            continue;
        }
        println!(
            "Reassign shuttle {} from {:?}",
            i, s.loom.persistent.shuttles[i].output
        );
        keys(s, &["D", "D", "Escape"]);
        assert_eq!(s.loom.persistent.shuttles.len(), n - 1);
        return;
    }
    let l = &s.loom.persistent;
    if n >= l.max_shuttles() {
        return;
    }
    if let Some(wanted) = plan
        .into_iter()
        .find(|r| !l.shuttles.iter().any(|a| a.output == *r))
    {
        let (i, recipe) = loom::recipes::all_recipes()
            .iter()
            .enumerate()
            .find(|(_, r)| r.output == wanted)
            .unwrap();
        if !loom::unlocked_tiers(&s.loom).contains(&recipe.tier)
            || loom::logic::available_resource(&s.loom, recipe.input_a)
                < loom::shuttle_build_cost(recipe.tier)
        {
            return;
        }
        println!(
            "Build T{} {:?} using {:?} and {:?}",
            recipe.tier, wanted, recipe.input_a, recipe.input_b
        );
        keys(s, &["L", "B"]);
        move_to(s, 1, recipe.tier as usize, "Left", "Right");
        let pos =
            s.ui.loom
                .build
                .as_ref()
                .unwrap()
                .available_recipes
                .iter()
                .position(|&index| index == i)
                .unwrap();
        move_to(s, 0, pos, "Up", "Down");
        keys(
            s,
            &[
                "Enter", "SpaceBar", "Enter", "SpaceBar", "Enter", "Enter", "Escape",
            ],
        );
        assert_eq!(s.loom.persistent.shuttles.len(), n + 1);
        assert_eq!(s.loom.persistent.shuttles[n].output, wanted);
    }
}

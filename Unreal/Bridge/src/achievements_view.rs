//! Account achievement browser for Unreal. Quest's original GameOverlay handles
//! every action, unlock, title grant and save. The only state written here is
//! the Stats scroll offset, just as in the terminal's renderer.
use super::{Session, GEAR_SLOTS};
use quest::{
    achievements::{
        get_achievements_by_category, get_title_text, get_unlocked_titles, types::AchievementDef,
        AchievementCategory as Category, AchievementId, Achievements, Act,
    },
    character::prestige::get_prestige_tier,
    enhancement::{enhancement_color_rgb, EnhancementProgress},
    fishing::types::fishing_tier_name,
    input::GameOverlay,
    power_cores::get_power_core_def,
    ui::game_common::format_number,
    zones::get_zone,
};
use serde_json::{json, Value};

fn row(a: &Achievements, def: &AchievementDef) -> Value {
    let core = get_power_core_def(def.id);
    json!({
        "id":def.id,"name":def.name,"icon":def.icon,"points":def.points,
        "unlocked":a.is_unlocked(def.id),"new":a.is_recently_unlocked(def.id),
        "title":get_title_text(def.id).unwrap_or_default(),
        "core":core.map(|c|c.name).unwrap_or_default(),
        "prPerDay":core.map(|c|c.pr_per_day).unwrap_or_default(),
    })
}

fn detail(a: &Achievements, def: &AchievementDef) -> Value {
    let record = a.unlocked.get(&def.id);
    let when = record
        .map(|r| {
            quest::chrono::DateTime::from_timestamp(r.unlocked_at, 0)
                .map(|dt| dt.format("%Y-%m-%d %H:%M").to_string())
                .unwrap_or_else(|| "Unknown".into())
        })
        .unwrap_or_default();
    let who = record
        .and_then(|r| r.character_name.as_deref())
        .unwrap_or_default();
    let (current, target) = a.get_progress(def.id).map_or((0, 0), |p| {
        // A completed milestone displays a full bar, including after resets.
        (
            if record.is_some() {
                p.target
            } else {
                p.current
            },
            p.target,
        )
    });
    json!({"description":def.description,"when":when,"who":who,"current":current,"target":target})
}

fn section(a: &Achievements, c: Category) -> Value {
    let (unlocked, total) = a.count_by_category(c);
    json!({"name":c.name(),"unlocked":unlocked,"total":total,
           "new":a.count_recently_unlocked_by_category(c)})
}

fn act(a: &Achievements, act: Act) -> Value {
    let (unlocked, total) = act
        .categories()
        .iter()
        .map(|&c| a.count_by_category(c))
        .fold((0, 0), |(u, t), (v, n)| (u + v, t + n));
    // The original Tab key exposes a dimmed teaser, without enabling Act II.
    json!({"name":act.name(),"unlocked":unlocked,"total":total,
           "dark":act==Act::ActII&&!quest::vessel::act2_enabled()})
}

fn hints(titles: bool, lobby: bool, stats: bool) -> Vec<Value> {
    let commands: &[(&str, &str)] = if titles {
        &[
            ("Up/Down", "Select"),
            ("Enter", "Equip"),
            ("Backspace", "Clear"),
            ("Esc", "Back"),
        ]
    } else {
        &[
            ("Tab", "Act"),
            (if lobby { "< / >" } else { "Left/Right" }, "Section"),
            ("Up/Down", if stats { "Scroll" } else { "Select" }),
            ("T", "Titles"),
            ("Esc", "Close"),
        ]
    };
    commands
        .iter()
        .map(|(key, label)| json!({"key":key,"label":label}))
        .collect()
}

pub(super) fn view(s: &mut Session) -> Option<Value> {
    let GameOverlay::Achievements {
        browser,
        title_browser,
    } = &mut s.ui.overlay
    else {
        return None;
    };
    let a = &s.achievements;
    let stats = browser.selected_category == Category::Stats;
    let categories = browser.selected_act.categories();
    let selected_category = categories
        .iter()
        .position(|&c| c == browser.selected_category)?;
    let sections: Vec<_> = categories.iter().map(|&c| section(a, c)).collect();
    let definitions = get_achievements_by_category(browser.selected_category);
    let entries: Vec<_> = definitions.iter().map(|d| row(a, d)).collect();
    let info = definitions
        .get(browser.selected_index)
        .map(|def| detail(a, def));
    let titles:Vec<_>=get_unlocked_titles(a).iter().map(|t|json!({
        "id":t.achievement_id,"name":t.title_text,"active":a.selected_title==Some(t.achievement_id)
    })).collect();
    let lobby = s.ui.profiles.lobby.is_some();
    let active_title = a
        .selected_title
        .filter(|&id| a.is_unlocked(id))
        .and_then(get_title_text)
        .unwrap_or_default();
    if stats && !title_browser.showing {
        browser.selected_index = browser.selected_index.min(stats_max_scroll());
    }
    Some(json!({
        "score":a.achievement_score(),"maxScore":Achievements::max_achievement_score(),
        "unlocked":a.unlocked_count(),"total":a.total_count(),
        "act":usize::from(browser.selected_act==Act::ActII),"acts":[act(a,Act::ActI),act(a,Act::ActII)],
        "category":selected_category,"categories":sections,"selected":browser.selected_index,
        "entries":entries,"detail":info,"hero":if lobby{""}else{&s.state.character_name},
        "activeTitle":active_title,"titlesOpen":title_browser.showing,"titleSelected":title_browser.selected_index,
        "titles":titles,"lobby":lobby,"stats":stats.then(||statistics(a,&s.enhancement)),
        "hints":hints(title_browser.showing,lobby,stats),
    }))
}

// Same display order and four mastery columns as Quest's achievement_details.
// These are account badges, not the character's current unlocked-zone mask.
use AchievementId::*;
const ZONES: &[(u32, AchievementId)] = &[
    (1, Zone1Complete),
    (2, Zone2Complete),
    (3, Zone3Complete),
    (4, Zone4Complete),
    (5, Zone5Complete),
    (6, Zone6Complete),
    (7, Zone7Complete),
    (8, Zone8Complete),
    (9, Zone9Complete),
    (10, Zone10Complete),
];
#[rustfmt::skip]
const GAMES:&[(&str,[AchievementId;4])]=&[
    ("Chess",[ChessNovice, ChessApprentice, ChessJourneyman, ChessMaster]),
    ("Morris",[MorrisNovice, MorrisApprentice, MorrisJourneyman, MorrisMaster]),
    ("Gomoku",[GomokuNovice, GomokuApprentice, GomokuJourneyman, GomokuMaster]),
    ("Trap Detection",[MinesweeperNovice, MinesweeperApprentice, MinesweeperJourneyman, MinesweeperMaster]),
    ("Rune Deciphering",[RuneNovice, RuneApprentice, RuneJourneyman, RuneMaster]),
    ("Go",[GoNovice, GoApprentice, GoJourneyman, GoMaster]),
    ("Skyward Gauntlet",[FlappyNovice, FlappyApprentice, FlappyJourneyman, FlappyMaster]),
    ("Serpent's Path",[SnakeNovice, SnakeApprentice, SnakeJourneyman, SnakeMaster]),
    ("Containment Breach",[ContainmentBreachNovice, ContainmentBreachApprentice, ContainmentBreachJourneyman, ContainmentBreachMaster]),
    ("Sigil Surge",[SigilSurgeNovice, SigilSurgeApprentice, SigilSurgeJourneyman, SigilSurgeMaster]),
    ("Sigil Matrix",[SigilMatrixNovice, SigilMatrixApprentice, SigilMatrixJourneyman, SigilMatrixMaster]),
    ("Shard Fusion",[ShardFusionNovice, ShardFusionApprentice, ShardFusionJourneyman, ShardFusionMaster]),
    ("Runic Lights",[RunicLightsNovice, RunicLightsApprentice, RunicLightsJourneyman, RunicLightsMaster]),
    ("Vault Warden",[VaultWardenNovice, VaultWardenApprentice, VaultWardenJourneyman, VaultWardenMaster]),
];

// Keep the scroll stop of the bridge's 120x40 render target. The right column
// is longer: zones, challenge tiers, equipment, then the category summary.
// This controls navigation only. All rows are sent to the native display.
fn stats_max_scroll() -> usize {
    let viewport = 40 - 2 - 1 - 2 - 1 - 2; // outer border, act, sections, hints, inner border
    let zones = 2 + ZONES.len().div_ceil(2) + 1;
    let mastery = 2 + GAMES.len() + 1 + 1;
    let slots = 2 + GEAR_SLOTS.len().div_ceil(2) + 1;
    let sections = Act::ActI
        .categories()
        .iter()
        .filter(|&&c| c != Category::Stats)
        .count();
    (zones + mastery + slots + 4 + sections).saturating_sub(viewport)
}

fn statistics(a: &Achievements, gear: &EnhancementProgress) -> Value {
    let mut metrics = Vec::new();
    let mut add = |section: &str, label: &str, value: String| {
        metrics.push(json!({"section":section,"label":label,"value":value}));
    };
    let count = |c| {
        let (u, t) = a.count_by_category(c);
        format!("{u}/{t}")
    };
    let ratio = a
        .total_kills
        .checked_div(a.total_bosses_defeated)
        .map_or_else(|| "N/A".to_string(), |r| format!("{r}:1"));
    add("Combat", "Total Kills", format_number(a.total_kills));
    add(
        "Combat",
        "Boss Kills",
        format_number(a.total_bosses_defeated),
    );
    add("Combat", "Kill/Boss Ratio", ratio);
    add(
        "Progression",
        "Highest Level",
        format_number(a.highest_level.into()),
    );
    add(
        "Progression",
        "Highest Prestige",
        format_number(a.highest_prestige_rank.into()),
    );
    add("Progression", "Level Achievements", count(Category::Level));
    add(
        "Progression",
        "Prestige Achievements",
        count(Category::Prestige),
    );
    add(
        "Progression",
        "Prestige Tier",
        get_prestige_tier(a.highest_prestige_rank).name.into(),
    );
    add(
        "Progression",
        "Expanse Cycles",
        format_number(a.expanse_cycles_completed),
    );
    add(
        "Fishing",
        "Total Fish Caught",
        format_number(a.total_fish_caught),
    );
    add(
        "Fishing",
        "Highest Rank",
        format_number(a.highest_fishing_rank.into()),
    );
    add(
        "Fishing",
        "Rank Tier",
        fishing_tier_name(a.highest_fishing_rank).into(),
    );
    add(
        "Dungeons & Challenges",
        "Dungeons Completed",
        format_number(a.total_dungeons_completed),
    );
    add(
        "Dungeons & Challenges",
        "Minigame Wins",
        format_number(a.total_minigame_wins),
    );
    add(
        "Enhancement",
        "Attempts",
        format_number(gear.total_attempts.into()),
    );
    add(
        "Enhancement",
        "Successes",
        format_number(gear.total_successes.into()),
    );
    add(
        "Enhancement",
        "Failures",
        format_number(gear.total_failures.into()),
    );
    add(
        "Enhancement",
        "Highest Level",
        format!("+{}", gear.highest_level_reached),
    );
    add(
        "The Deep",
        "Missions",
        format_number(a.total_deep_missions_completed),
    );
    add(
        "The Deep",
        "Highest Layer",
        if a.highest_deep_layer > 0 {
            format!("Layer {}", a.highest_deep_layer)
        } else {
            "—".into()
        },
    );
    add(
        "The Deep",
        "Guild Rank",
        if a.highest_guild_rank > 0 {
            format!("Rank {}", a.highest_guild_rank)
        } else {
            "—".into()
        },
    );

    let zones: Vec<_> = ZONES
        .iter()
        .map(|&(id, badge)| {
            json!({
                "name":get_zone(id).map_or("???",|z|z.name),"cleared":a.is_unlocked(badge)
            })
        })
        .collect();
    let mastery: Vec<_> = GAMES
        .iter()
        .map(|&(name, tiers)| {
            json!({
                "name":name,"tiers":tiers.map(|id|a.is_unlocked(id))
            })
        })
        .collect();
    let slots: Vec<_> = GEAR_SLOTS
        .iter()
        .zip(gear.levels)
        .map(|(slot, level)| {
            let (r, g, b) = enhancement_color_rgb(level);
            json!({"name":slot.name(),"level":level,"color":u32::from_be_bytes([0,r,g,b])})
        })
        .collect();
    json!({"metrics":metrics,"zones":zones,"mastery":mastery,"slots":slots,"maxScroll":stats_max_scroll()})
}

#[cfg(test)]
mod tests {
    use super::*;
    use quest::ratatui::{backend::TestBackend, Terminal};
    use quest::ui::{
        achievement_browser_scene::{render_achievement_browser, AchievementBrowserState},
        responsive::LayoutContext,
    };

    #[test]
    fn input_and_projection_visit_every_definition_in_the_original_order() {
        let mut s = Session::new();
        assert!(view(&mut s).is_none());
        s.input("Text:a");
        let mut visited = std::collections::HashSet::new();
        for act in [Act::ActI, Act::ActII] {
            for &category in act.categories() {
                let defs = get_achievements_by_category(category);
                let tab = view(&mut s).unwrap();
                assert_eq!(
                    tab["categories"][tab["category"].as_u64().unwrap() as usize]["name"],
                    category.name()
                );
                assert_eq!(tab["entries"].as_array().unwrap().len(), defs.len());
                for (i, def) in defs.iter().enumerate() {
                    let p = view(&mut s).unwrap();
                    assert_eq!(p["selected"], i);
                    assert!(visited.insert(def.id));
                    assert_eq!(p["entries"][i]["id"], json!(def.id));
                    assert_eq!(p["entries"][i]["name"], def.name);
                    assert_eq!(p["entries"][i]["points"], def.points);
                    assert_eq!(p["detail"]["description"], def.description);
                    assert_eq!(
                        p["entries"][i]["title"],
                        get_title_text(def.id).unwrap_or_default()
                    );
                    assert_eq!(
                        p["entries"][i]["prPerDay"],
                        get_power_core_def(def.id).map_or(0, |c| c.pr_per_day)
                    );
                    s.input("Down");
                }
                s.input("Right");
            }
            s.input("Tab");
        }
        assert_eq!(visited.len(), s.achievements.total_count());
        s.input("Text:t");
        let empty = view(&mut s).unwrap();
        assert_eq!(empty["titlesOpen"], true);
        assert_eq!(empty["titles"], json!([]));
        s.input("Escape");
        s.input("Escape");
        assert!(view(&mut s).is_none());
    }

    #[test]
    fn stats_send_all_rows_and_match_original_browser_scroll_stop() {
        let mut s = Session::new();
        s.input("Text:a");
        s.input("Left");
        for _ in 0..100 {
            s.input("Down");
        }
        let p = view(&mut s).unwrap();
        let rows = &p["stats"];
        assert_eq!(rows["zones"].as_array().unwrap().len(), ZONES.len());
        assert_eq!(rows["metrics"].as_array().unwrap().len(), 21);
        assert_eq!(rows["slots"].as_array().unwrap().len(), GEAR_SLOTS.len());
        assert_eq!(rows["mastery"].as_array().unwrap().len(), GAMES.len());

        let mut reference = AchievementBrowserState::new();
        reference.prev_category();
        reference.selected_index = 100;
        let mut terminal = Terminal::new(TestBackend::new(120, 40)).unwrap();
        terminal
            .draw(|frame| {
                let layout = LayoutContext::from_frame(frame);
                render_achievement_browser(
                    frame,
                    frame.area(),
                    &s.achievements,
                    &mut reference,
                    &s.enhancement,
                    &layout,
                );
            })
            .unwrap();
        assert_eq!(p["selected"], reference.selected_index);
        assert_eq!(rows["maxScroll"], reference.selected_index);
        s.input("Up");
        assert_eq!(
            view(&mut s).unwrap()["selected"],
            reference.selected_index - 1
        );
    }
}

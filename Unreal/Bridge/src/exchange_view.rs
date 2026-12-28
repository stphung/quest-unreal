//! Native Stormglass display. The Exchange still belongs to Quest's input
//! handler, including spend timing, hidden rolls, skips and irreversible choices.
use quest::{
    chrono::{self, Datelike},
    fishing::generation::{LEVIATHAN_MIN_RANK, LEVIATHAN_REQUIRED_ENCOUNTERS},
    ratatui::style::Color,
    stormglass::{
        sigils::{self, Sigil, ETCH_COST, MAX_SIGIL_SLOTS},
        spending::{available_trial_types, storm_lure_block, StormLureBlock, TRIAL_OPTION_COUNT},
        types::{
            ChronoSurgeState, ChronoSurgeSummary, ExchangePhase, ExchangeUiState, TrialOption,
            CHRONO_SURGE_OPTIONS, EXCHANGE_MENU_ITEMS, INVOKE_TRIAL_COST, STORM_LURE_COST,
        },
    },
    ui::game_common::format_number,
    GameState,
};
use serde_json::{json, Value};
use std::time::{SystemTime, UNIX_EPOCH};

include!(concat!(env!("OUT_DIR"), "/exchange_ui.rs"));

// Quest's animation clock is private to its interface.
fn current_millis() -> u128 {
    SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .unwrap_or_default()
        .as_millis()
}

fn color(c: Color) -> u32 {
    let (r, g, b) = match c {
        Color::Rgb(r, g, b) => (r, g, b),
        other => quest::enemy_sprites::ansi_to_rgb(other),
    };
    u32::from_be_bytes([0, r, g, b])
}

fn fraction(elapsed: u128, duration: u128) -> f64 {
    (elapsed as f64 / duration.max(1) as f64).clamp(0., 1.)
}

fn transition(ui: &ExchangeUiState) -> Value {
    let push = should_render_submenu_transition(ui);
    let duration = if push { SUBMENU_PUSH_MS } else { PHASE_WIPE_MS };
    let elapsed = ui.phase_elapsed_ms().unwrap_or(duration);
    json!({"kind":if push {"push"}else{"wipe"},"elapsedMs":elapsed,
        "durationMs":duration,"progress":fraction(elapsed,duration)})
}

fn item(index: usize, label: &str, action: &str) -> Value {
    json!({
        "index":index,"label":label,"value":"","action":action,
        "enabled":true,"selected":false,"selectable":true,"cost":null,
        "reason":"","effectId":-1,"grade":"","color":0xe4edf5,"range":"",
        "reveal":1.,"gradeReveal":1.
    })
}

// Quest gives the short name wherever the value stands beside it, and the full
// name only to the finished sigil.
fn sigil_item(index: usize, sigil: &Sigil, action: &str) -> Value {
    let mut row = item(index, sigil.effect.short_name(), action);
    row["effectId"] = json!(sigil.effect as u8);
    row["value"] = json!(sigil.effect.format_value(sigil.value));
    row["grade"] = json!(sigil.grade.label());
    row["color"] = json!(color(sigil_grade_color(sigil.grade)));
    row
}

#[derive(Default)]
struct Page {
    title: &'static str,
    subtitle: String,
    warning: String,
    unavailable: bool,
    trial_count: Option<usize>,
    cursor: Option<usize>,
    cost: Option<u64>,
    slot: Option<usize>,
    items: Vec<Value>,
    hints: Vec<Value>,
    animation: Option<Value>,
}

impl Page {
    fn named(title: &'static str, subtitle: &str) -> Self {
        Self {
            title,
            subtitle: subtitle.into(),
            ..Self::default()
        }
    }
    fn hints(&mut self, controls: &[(&str, &str)]) {
        self.hints = controls
            .iter()
            .map(|(key, label)| json!({"key":key,"label":label}))
            .collect();
    }
    fn confirm(title: &'static str, subtitle: &str, cost: u64, action: &str) -> Self {
        let mut page = Self::named(title, subtitle);
        page.cost = Some(cost);
        page.hints(&[("Y", action), ("N / Esc", "Cancel")]);
        page
    }
    fn list(&mut self, cursor: usize, enter: &str, escape: &str) {
        self.cursor = Some(cursor);
        self.hints(&[("Up/Down", "Select"), ("Enter", enter), ("Esc", escape)]);
    }
}

// Name every reason Quest can refuse a lure, so that a new one stops the
// build instead of borrowing the text of another.
fn lure_reason(block: StormLureBlock) -> String {
    match block {
        StormLureBlock::LeviathanCaught => "Leviathan already caught".into(),
        StormLureBlock::EncountersComplete => {
            format!("All {LEVIATHAN_REQUIRED_ENCOUNTERS} encounters complete")
        }
        StormLureBlock::AlreadyActive => "Storm Lure already active".into(),
        StormLureBlock::RankTooLow => format!("Requires Fishing rank {LEVIATHAN_MIN_RANK}"),
        StormLureBlock::NotEnoughStormglass => "Not enough Stormglass".into(),
    }
}

fn service_menu(state: &GameState, ui: &ExchangeUiState) -> Page {
    let mut page = Page::named("Stormglass Exchange", &description(state, ui));
    page.list(ui.selected_item, "Exchange", "Close");
    for (i, (label, _, enabled)) in services(state).into_iter().enumerate() {
        // The original label starts with one glyph. UE draws its own emblem.
        let name = label.split_once(' ').map_or(label, |(_, s)| s.trim_start());
        let mut row = item(i, name, "Exchange");
        let cost = match i {
            0 => Some(INVOKE_TRIAL_COST),
            3 => Some(STORM_LURE_COST),
            _ => None,
        };
        row["cost"] = json!(cost);
        row["enabled"] = json!(enabled);
        if !enabled {
            let lure = storm_lure_block(state.stormglass, &state.fishing);
            row["reason"] = json!(match i {
                3 => lure.map_or_else(String::new, lure_reason),
                0 if state.stormglass >= INVOKE_TRIAL_COST =>
                    format!("Need {TRIAL_OPTION_COUNT} available challenge types"),
                _ => "Not enough Stormglass".into(),
            });
        }
        page.items.push(row);
    }
    page
}

fn durations(state: &GameState, ui: &ExchangeUiState) -> Page {
    let mut page = Page::named("Chrono Surge", &description(state, ui));
    page.list(ui.surge_selected, "Activate", "Back");
    for (i, (ticks, cost, label)) in CHRONO_SURGE_OPTIONS.into_iter().enumerate() {
        let mut row = item(i, label, "Activate");
        row["ticks"] = json!(ticks);
        row["cost"] = json!(cost);
        if state.stormglass < cost {
            row["enabled"] = json!(false);
            row["reason"] = json!("Not enough Stormglass");
        }
        page.items.push(row);
    }
    page
}

fn slots(state: &GameState, ui: &ExchangeUiState) -> Page {
    let mut page = Page::named(
        "Etch Storm Sigils",
        "Sigils of power etched into your soul.",
    );
    page.list(ui.sigil_selected_slot, "Action", "Back");
    page.slot = Some(ui.sigil_selected_slot + 1);
    let sigils = &state.storm_sigils;
    let count = sigils.slots_unlocked as usize;
    for i in 0..MAX_SIGIL_SLOTS {
        let (mut row, cost) = if i >= count {
            let next = i == count;
            let mut row = item(i, "Locked", if next { "Unlock" } else { "Locked" });
            row["selectable"] = json!(next);
            (
                row,
                if next {
                    sigils.next_unlock_cost()
                } else {
                    None
                },
            )
        } else if let Some(sigil) = &sigils.sigils[i] {
            (sigil_item(i, sigil, "Reroll"), Some(ETCH_COST))
        } else {
            (item(i, "Empty", "Etch"), Some(ETCH_COST))
        };
        row["slot"] = json!(i + 1);
        row["cost"] = json!(cost);
        row["enabled"] = json!(cost.is_some_and(|c| state.stormglass >= c));
        if cost.is_some_and(|c| state.stormglass < c) {
            row["reason"] = json!("Not enough Stormglass");
        }
        page.items.push(row);
    }
    page
}

fn trial_item(index: usize, trial: &TrialOption, name: &str, action: &str) -> Value {
    let mut row = item(index, name, action);
    // An emblem would identify a challenge while the source is still
    // scrambling its name. Only send its kind after the last character.
    if name == trial.display_name {
        row["trialKind"] = json!(format!("{:?}", trial.challenge_type));
    }
    row
}

fn trial_offer(state: &GameState) -> Page {
    // Enter checks the size of the pool, but Y spends the full price and
    // draws from the *current* pool. Passive discoveries can shrink it.
    let pending: Vec<_> = state
        .challenge_menu
        .challenges
        .iter()
        .map(|trial| trial.challenge_type.clone())
        .collect();
    let count = available_trial_types(&pending).min(TRIAL_OPTION_COUNT);
    let mut page = Page::confirm(
        "Invoke Challenge?",
        "Pending challenges are excluded from the draw.",
        INVOKE_TRIAL_COST,
        "Invoke",
    );
    page.trial_count = Some(count);
    if count < TRIAL_OPTION_COUNT {
        page.warning = format!("Y still spends {} SG.", format_number(INVOKE_TRIAL_COST));
        page.subtitle = match count {
            0 => "All eligible challenges are pending. You would receive nothing.".into(),
            1 => "Only one challenge remains in the draw.".into(),
            _ => format!("Only {count} challenges remain in the draw."),
        };
        if count == 0 {
            page.hints(&[("N / Esc", "Keep Stormglass"), ("Y", "Spend anyway")]);
        }
    }
    page
}

fn trials(state: &GameState, ui: &ExchangeUiState) -> Page {
    // Enter appends the trial and opens the menu on its first row. A long
    // list can leave the paid invitation entirely below the fold.
    let mut page = Page::named(
        "Invoke Challenge",
        if state.challenge_menu.challenges.is_empty() {
            "Choose a trial to open the challenge menu."
        } else {
            "Enter adds your trial to the end of the challenge list. Scroll down to play it."
        },
    );
    match ui.trial_options.len() {
        0 => {
            page.subtitle = format!(
                "{} SG spent. No trials were available.",
                format_number(INVOKE_TRIAL_COST)
            );
            page.hints(&[("Enter", "Close"), ("Esc", "Leave")]);
        }
        1 => {
            page.cursor = Some(ui.trial_selected);
            page.hints(&[("Enter", "Select"), ("Esc", "Forfeit")]);
        }
        _ => page.list(ui.trial_selected, "Select", "Forfeit"),
    }
    page.items = ui
        .trial_options
        .iter()
        .enumerate()
        .map(|(i, t)| trial_item(i, t, &t.display_name, "Select"))
        .collect();
    page
}

fn choices(ui: &ExchangeUiState) -> Page {
    let mut page = Page::named(
        "Choose a Sigil",
        "The storm fractures. Three sigils emerge.",
    );
    page.list(ui.sigil_pick_selected, "Etch", "Forfeit");
    page.slot = Some(ui.sigil_target_slot + 1);
    page.items = ui
        .sigil_choices
        .iter()
        .enumerate()
        .filter_map(|(i, s)| s.as_ref().map(|s| sigil_item(i, s, "Etch")))
        .collect();
    page
}

fn abandon(mut underlying: Page, title: &'static str, spent: u64) -> Page {
    underlying.title = title;
    underlying.subtitle = format!("{} SG already spent.", format_number(spent));
    underlying.warning = "The Stormglass cannot be reclaimed.".into();
    underlying.hints(&[("Enter", "Leave"), ("Esc", "Stay")]);
    underlying
}

// Emit only the symbols and values that have reached the original reveal
// point. The choices come from the input handler and are never rolled here.
fn rolling(ui: &ExchangeUiState, now: u128) -> Page {
    let invoke = ui.phase == ExchangePhase::InvokeTrialRolling;
    let (start, duration, floor) = if invoke {
        (
            ui.invoke_animation_start_ms,
            INVOKE_ANIMATION_DURATION_MS,
            INVOKE_ANIMATION_SKIP_FLOOR_MS,
        )
    } else {
        (
            ui.sigil_animation_start_ms,
            SIGIL_ANIMATION_DURATION_MS,
            SIGIL_ANIMATION_SKIP_FLOOR_MS,
        )
    };
    let elapsed = now.saturating_sub(start.unwrap_or(now));
    let (stage, title, subtitle) = if invoke {
        let (stage, text) = if elapsed < INVOKE_PHASE1_END_MS {
            (1, "Casting the storm-lot…")
        } else if elapsed < INVOKE_PHASE2_END_MS {
            (2, "Reading the fracture… Names coalesce from static.")
        } else {
            (3, "The fracture stabilizes. Choose a trial.")
        };
        (stage, "Casting the Lot", text)
    } else {
        let (stage, text) = if elapsed < PHASE1_END_MS {
            (1, "Gathering energy…")
        } else if elapsed < PHASE2_END_MS {
            (2, "Inscribing sigils…")
        } else if elapsed < PHASE3_END_MS {
            (3, "Sigils revealed!")
        } else {
            (4, "The storm fractures. Three sigils emerge.")
        };
        (stage, "Sigil Inscription", text)
    };
    let mut page = Page::named(title, subtitle);
    page.animation = Some(json!({
        "stage":stage,"elapsedMs":elapsed,"durationMs":duration,"canSkip":elapsed>=floor,
        "progress":fraction(elapsed,if invoke {INVOKE_PHASE3_END_MS}else{duration})
    }));
    if elapsed >= floor {
        page.hints(&[("Any", "Skip")]);
    }
    if !invoke {
        page.slot = Some(ui.sigil_target_slot + 1);
    } else if ui.trial_options.is_empty() {
        page.subtitle = "No trials remain in the draw.".into();
        return page;
    }
    if stage == 1 {
        return page;
    }
    if invoke {
        if stage == 3 {
            page.cursor = Some(0);
        }
        for (i, trial) in ui.trial_options.iter().enumerate() {
            let (name, reveal) = if stage == 2 {
                trial_characters(trial, i, now, elapsed - INVOKE_PHASE1_END_MS)
            } else {
                (trial.display_name.clone(), 1.)
            };
            let mut row = trial_item(i, trial, &name, "");
            row["reveal"] = json!(reveal);
            page.items.push(row);
        }
    } else {
        if stage == 4 {
            page.cursor = Some(0);
        }
        for (i, slot) in ui.sigil_choices.iter().enumerate() {
            let Some(sigil) = slot else { continue };
            let fade = match stage {
                2 => None,
                3 => reveal_amount(i, elapsed - PHASE2_END_MS),
                _ => Some(1.),
            };
            let mut row = if let Some(fade) = fade {
                let mut row = sigil_item(i, sigil, "");
                row["gradeReveal"] = json!(fade);
                row
            } else {
                let text = if stage == 2 {
                    sigil_characters(sigil, i, elapsed - PHASE1_END_MS).unwrap_or_default()
                } else {
                    format!("{} {}", sigil.effect.icon(), sigil.effect.short_name())
                };
                let mut glyphs = text.chars();
                let visible = glyphs.next().is_some();
                let mut row = item(i, glyphs.as_str().trim_start(), "");
                if visible {
                    row["effectId"] = json!(sigil.effect as u8);
                }
                row["reveal"] = json!(fraction(
                    text.chars().count() as u128,
                    (2 + sigil.effect.short_name().chars().count()) as u128
                ));
                row["gradeReveal"] = json!(0.);
                row
            };
            row["enabled"] = json!(false);
            page.items.push(row);
        }
    }
    page
}

fn exchange_page(state: &GameState, ui: &ExchangeUiState) -> Option<Page> {
    use ExchangePhase::*;
    let slot = ui.sigil_target_slot;
    Some(match ui.phase {
        Menu => service_menu(state, ui),
        InvokeTrialConfirm => trial_offer(state),
        InvokeTrialRolling | SigilRolling => rolling(ui, current_millis()),
        InvokeTrial => trials(state, ui),
        InvokeTrialForfeitConfirm => {
            let title = if ui.trial_options.is_empty() {
                "Leave the Exchange?"
            } else {
                "Abandon Trial?"
            };
            abandon(trials(state, ui), title, INVOKE_TRIAL_COST)
        }
        ChronoSurge => durations(state, ui),
        SigilsList => slots(state, ui),
        SigilUnlockConfirm => {
            let mut page = Page::confirm(
                "Unlock Sigil Slot?",
                "A new sigil slot awaits within the storm.",
                state.storm_sigils.next_unlock_cost()?,
                "Unlock",
            );
            page.slot = Some(ui.sigil_selected_slot + 1);
            page
        }
        SigilEtchConfirm => {
            let mut page = Page::confirm(
                "Etch Sigil?",
                "The storm fractures. Three sigils will emerge.",
                ETCH_COST,
                "Etch",
            );
            page.slot = Some(slot + 1);
            page
        }
        SigilRerollConfirm => {
            let mut page = Page::confirm(
                "Reroll Sigil?",
                "The old sigil shatters as the storm reshapes.",
                ETCH_COST,
                "Reroll",
            );
            page.warning = "Current sigil will be lost forever.".into();
            page.slot = Some(slot + 1);
            page.items.push(sigil_item(
                slot,
                state.storm_sigils.sigils.get(slot)?.as_ref()?,
                "Destroying",
            ));
            page
        }
        SigilPick => choices(ui),
        SigilForfeitConfirm => abandon(choices(ui), "Abandon Sigil?", ETCH_COST),
        SigilResult => {
            let mut page = Page::named("Sigil Etched!", "");
            let sigil = ui.sigil_result.as_ref()?;
            page.slot = Some(slot + 1);
            let mut row = sigil_item(slot, sigil, "Etched");
            row["label"] = json!(sigil.effect.sigil_name());
            row["range"] = json!(sigil.effect.format_range());
            page.items.push(row);
            page.hints(&[("Enter / Esc", "Continue")]);
            page
        }
        StormLureConfirm => {
            let mut page = Page::confirm(
                "Storm Lure?",
                "Craft a Storm Lure to draw the Leviathan from the deep.",
                STORM_LURE_COST,
                "Confirm",
            );
            // The pond keeps running behind this prompt, so Y checks the
            // whole offer again and returns to the menu if it is gone.
            if let Some(block) = storm_lure_block(state.stormglass, &state.fishing) {
                page.unavailable = true;
                page.title = "Storm Lure unavailable";
                page.warning = lure_reason(block);
                page.subtitle = "No Stormglass spent. Return to the Exchange.".into();
                page.hints(&[("N / Esc", "Back")]);
            }
            let mut row = item(0, "Tracking", "");
            row["value"] = json!(format!("+{:.1}%", state.fishing.lure_tracking_bonus * 100.));
            page.items.push(row);
            let mut row = item(1, "Miss bonus", "");
            row["value"] = json!(format!("+{:.1}%", state.fishing.lure_miss_ramp * 100.));
            page.items.push(row);
            page
        }
    })
}

fn surge_view(s: &ChronoSurgeState) -> Value {
    json!({
        "total":s.ticks_total,"remaining":s.ticks_remaining,"completed":s.ticks_total.saturating_sub(s.ticks_remaining),
        "progress":s.progress(),"speed":s.current_batch_size(),"overcharged":s.overcharged,
        "elapsedMs":current_millis().saturating_sub(s.created_at_ms),
        "kills":s.kills,"levels":s.levels_gained,"equipped":s.items_equipped,"missions":s.missions_completed,
        "duration":chrono_ticks_to_duration_label(s.ticks_total),"left":chrono_ticks_to_duration_label(s.ticks_remaining),
        "bonus":if s.overcharged {"+50%"}else{""}
    })
}

fn summary_view(s: &ChronoSurgeSummary) -> Value {
    json!({
        "total":s.ticks_total,"remaining":s.ticks_total.saturating_sub(s.ticks_completed),"completed":s.ticks_completed,
        "progress":fraction(s.ticks_completed.into(),s.ticks_total.into()),"speed":0,"overcharged":s.overcharged,
        "elapsedMs":0,"kills":s.kills,"levels":s.levels_gained,"equipped":s.items_equipped,"missions":s.missions_completed,
        "duration":chrono_ticks_to_duration_label(s.ticks_completed),"left":"",
        "bonus":if s.overcharged {overcharge_detail(s)}else{String::new()}
    })
}

pub(super) fn view(
    state: &GameState,
    ui: &ExchangeUiState,
    surge: Option<&ChronoSurgeState>,
    summary: Option<&ChronoSurgeSummary>,
) -> Option<Value> {
    let (phase, mut page, stats) = if let Some(summary) = summary {
        let mut page = Page::named("Chrono Surge Complete", "");
        page.hints(&[("Enter", "Continue")]);
        ("Summary".into(), page, Some(summary_view(summary)))
    } else if let Some(surge) = surge {
        let mut page = Page::named(
            if surge.overcharged {
                "Overcharge"
            } else {
                "Chrono Surge"
            },
            "",
        );
        page.hints(&[("Esc", "Skip")]);
        ("Surge".into(), page, Some(surge_view(surge)))
    } else if ui.open {
        (format!("{:?}", ui.phase), exchange_page(state, ui)?, None)
    } else {
        return None;
    };

    let mut enabled = !page.unavailable && page.cost.is_none_or(|cost| state.stormglass >= cost);
    for row in &mut page.items {
        let selected = page.cursor.is_some_and(|i| row["index"] == i);
        row["selected"] = json!(selected);
        if page.animation.is_some() {
            row["enabled"] = json!(false);
        } else if selected {
            enabled = row["enabled"] == true;
            if let Some(enter) = page.hints.iter_mut().find(|h| h["key"] == "Enter") {
                enter["enabled"] = json!(enabled);
            }
            page.cost = row["cost"].as_u64();
            if !enabled {
                page.warning = row["reason"].as_str().unwrap_or_default().into();
            }
        }
    }
    if let Some(animation) = &page.animation {
        enabled = animation["canSkip"] == true;
    }
    let mut pool = Vec::new();
    let mut rotation = None;
    if stats.is_none()
        && matches!(
            ui.phase,
            ExchangePhase::SigilsList | ExchangePhase::SigilEtchConfirm
        )
    {
        let now = chrono::Utc::now();
        // Resolve the lineup and countdown from the same UTC day.
        pool = sigils::daily_sigil_pool_for_day(now.date_naive().num_days_from_ce())
            .iter()
            .map(|s| json!({"effectId":*s as u8,"label":s.short_name()}))
            .collect();
        rotation = Some(rotation_seconds(now));
    }
    Some(json!({
        "phase":phase,"title":page.title,"subtitle":page.subtitle,"warning":page.warning,
        "balance":state.stormglass,"cost":page.cost,"trialCount":page.trial_count,
        "after":page.cost.filter(|_| enabled).and_then(|cost|state.stormglass.checked_sub(cost)),
        "enabled":enabled,"cursor":page.cursor,"slot":page.slot,"items":page.items,"hints":page.hints,
        "pool":pool,"rotation":rotation,"animation":page.animation,
        "transition":stats.is_none().then(||transition(ui)),"surge":stats
    }))
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::Session;
    use quest::{
        challenges::create_challenge, fixtures, input::GameOverlay,
        stormglass::spending::generate_trial_options,
    };
    use serde_json::Map;
    use std::{env, fs, path::Path, thread, time::Duration};

    fn session(balance: u64) -> Session {
        let mut s = Session::new();
        s.state = fixtures::endgame("Rowan", chrono::Utc::now().timestamp(), &mut rand::rng());
        s.state.stormglass = balance;
        s
    }

    fn snapshot(s: &mut Session) -> Value {
        s.render(Vec::new());
        serde_json::from_slice(s.frame.as_bytes()).unwrap()
    }

    #[test]
    fn unavailable_purchases_stay_disabled_and_do_not_charge() {
        let mut s = session(0);
        s.input("G");
        s.input("Enter");
        let f = snapshot(&mut s);
        let x = &f["panel"]["exchange"];
        assert_eq!(x["phase"], "Menu");
        assert_eq!(x["enabled"], false);
        assert_eq!(x["cost"], INVOKE_TRIAL_COST);
        assert_eq!(x["after"], Value::Null);
        assert_eq!(x["items"][1]["enabled"], true);
        assert_eq!(x["hints"][1]["enabled"], false);
        s.input("QuestPick:services:0,0:Enter");
        assert_eq!(s.ui.market.phase, ExchangePhase::Menu);
        s.input("Down");
        assert_eq!(
            snapshot(&mut s)["panel"]["exchange"]["hints"][1]["enabled"],
            true
        );
        s.input("Enter");
        s.input("Enter");
        let f = snapshot(&mut s);
        assert_eq!(f["panel"]["exchange"]["phase"], "ChronoSurge");
        assert_eq!(f["panel"]["exchange"]["enabled"], false);
        assert_eq!(f["panel"]["exchange"]["hints"][1]["enabled"], false);
        assert!(!s.state.chrono_surge_active);
        s.input("Escape");
        s.input("Down");
        s.input("Enter");
        s.input("Enter");
        let f = snapshot(&mut s);
        let x = &f["panel"]["exchange"];
        assert_eq!(x["phase"], "SigilsList");
        assert_eq!(x["items"][0]["selectable"], true);
        assert_eq!(x["items"][0]["enabled"], false);
        assert_eq!(x["items"][1]["selectable"], false);
        assert_eq!(x["hints"][1]["enabled"], false);
        assert_eq!(s.state.stormglass, 0);
        s.ui.overlay = GameOverlay::StormglassDiscovery;
        let panel = &snapshot(&mut s)["panel"];
        assert!(panel.get("exchange").is_none());
        assert!(panel["runs"].is_array());

        // Have enough SG but leave too few unclaimed challenge types.
        let mut s = session(INVOKE_TRIAL_COST);
        let mut pending = Vec::new();
        while available_trial_types(&pending) >= TRIAL_OPTION_COUNT {
            for trial in generate_trial_options(&mut rand::rng(), &pending) {
                s.state
                    .challenge_menu
                    .add_challenge(create_challenge(&trial.challenge_type));
                pending.push(trial.challenge_type);
            }
        }
        s.input("G");
        s.input("Enter");
        let f = snapshot(&mut s);
        assert_eq!(f["panel"]["exchange"]["phase"], "Menu");
        assert_eq!(f["panel"]["exchange"]["enabled"], false);
        assert_eq!(s.state.stormglass, INVOKE_TRIAL_COST);
    }

    // Every reason Quest can refuse a lure, before and after the prompt opens.
    // The pond keeps running, so any of them can arrive between the two.
    #[test]
    fn the_lure_is_offered_only_when_quest_would_sell_it_and_says_why_not() {
        type Change = fn(&mut GameState);
        let cases: [(Change, &str); 5] = [
            (
                |s| s.fishing.leviathan_caught = true,
                "Leviathan already caught",
            ),
            (
                |s| s.fishing.leviathan_encounters = 10,
                "All 10 encounters complete",
            ),
            (
                |s| s.fishing.storm_lure_active = true,
                "Storm Lure already active",
            ),
            (|s| s.fishing.rank = 39, "Requires Fishing rank 40"),
            (
                |s| s.stormglass = STORM_LURE_COST - 1,
                "Not enough Stormglass",
            ),
        ];
        let ready = || {
            let mut s = session(STORM_LURE_COST);
            s.state.fishing.rank = LEVIATHAN_MIN_RANK;
            s.state.fishing.leviathan_encounters = LEVIATHAN_REQUIRED_ENCOUNTERS - 1;
            s
        };
        let refused = |offer: &Value, phase: &str, reason: &str| {
            assert_eq!(offer["phase"], phase, "{reason}");
            assert_eq!(offer["warning"], reason);
            assert_eq!(offer["enabled"], false, "{reason}");
            assert_eq!(offer["after"], Value::Null, "{reason}");
        };
        for (change, reason) in cases {
            let mut s = ready();
            for key in ["G", "Down", "Down", "Down", "Enter"] {
                s.input(key);
            }
            let offer = &snapshot(&mut s)["panel"]["exchange"];
            assert_eq!(offer["phase"], "StormLureConfirm");
            assert_eq!(offer["enabled"], true);
            change(&mut s.state);
            let (funds, active) = (s.state.stormglass, s.state.fishing.storm_lure_active);
            let offer = &snapshot(&mut s)["panel"]["exchange"];
            refused(offer, "StormLureConfirm", reason);
            assert_eq!(offer["hints"][0]["key"], "N / Esc");
            // Quest sends a refused payment back to the menu, which says why.
            s.input("Y");
            refused(&snapshot(&mut s)["panel"]["exchange"], "Menu", reason);
            assert_eq!(s.state.stormglass, funds);
            assert_eq!(s.state.fishing.storm_lure_active, active);

            let mut s = ready();
            change(&mut s.state);
            for key in ["G", "Down", "Down", "Down", "Enter"] {
                s.input(key);
            }
            let menu = &snapshot(&mut s)["panel"]["exchange"];
            refused(menu, "Menu", reason);
            assert_eq!(menu["items"][3]["reason"], reason);
            // Short funds are the only case where Quest still describes it.
            let sold = menu["subtitle"].as_str().unwrap().starts_with("Lure the");
            assert_eq!(sold, reason == "Not enough Stormglass", "{menu}");
        }
    }

    #[test]
    fn names_and_grades_are_visible_only_as_the_source_reveals_them() {
        let mut ui = ExchangeUiState::new();
        ui.open();
        ui.set_phase(ExchangePhase::InvokeTrialRolling);
        ui.trial_options = generate_trial_options(&mut rand::rng(), &[]);
        let now = current_millis();
        ui.invoke_animation_start_ms = Some(now);
        assert!(rolling(&ui, now).items.is_empty());
        let cipher = rolling(&ui, now + INVOKE_PHASE1_END_MS);
        assert_ne!(cipher.items[0]["label"], ui.trial_options[0].display_name);
        assert!(cipher
            .items
            .iter()
            .all(|row| row.get("trialKind").is_none()));
        let shown = rolling(&ui, now + INVOKE_PHASE2_END_MS);
        for (row, trial) in shown.items.iter().zip(&ui.trial_options) {
            assert_eq!(row["trialKind"], format!("{:?}", trial.challenge_type));
        }
        assert_eq!(shown.items[0]["label"], ui.trial_options[0].display_name);
        ui.invoke_animation_start_ms = Some(now - INVOKE_ANIMATION_DURATION_MS);
        quest::input::check_sigil_animation_timeout(&mut ui);
        assert_eq!(ui.phase, ExchangePhase::InvokeTrial);

        ui.set_phase(ExchangePhase::SigilRolling);
        ui.sigil_choices =
            sigils::generate_sigil_choices(&mut rand::rng(), &sigils::daily_sigil_pool()).map(Some);
        ui.sigil_animation_start_ms = Some(now);
        let first = rolling(&ui, now);
        assert!(first.items.is_empty());
        assert_eq!(first.animation.unwrap()["canSkip"], false);
        let text = rolling(&ui, now + PHASE1_END_MS);
        assert!(text
            .items
            .iter()
            .all(|i| i["label"] == "" && i["grade"] == "" && i["effectId"] == -1));
        let reveal = rolling(&ui, now + PHASE2_END_MS);
        assert_ne!(reveal.items[0]["grade"], "");
        assert_eq!(reveal.items[1]["grade"], "");
        // The typed name is the one that stays, and counts as whole before its
        // grade appears. Only the first is sure to be typed to its last letter.
        let typed = rolling(&ui, now + PHASE2_END_MS - 1);
        let names = ui.sigil_choices.iter().flatten();
        let rows = reveal.items.iter().zip(names.clone());
        for (row, choice) in rows.chain(typed.items.iter().zip(names).take(1)) {
            assert_eq!(row["label"], choice.effect.short_name());
            assert_eq!(row["reveal"], 1.);
        }
        let visible = rolling(&ui, now + PHASE3_END_MS);
        for (row, choice) in visible.items.iter().zip(ui.sigil_choices.iter().flatten()) {
            assert_eq!(row["label"], choice.effect.short_name());
            assert_eq!(row["grade"], choice.grade.label());
            assert_eq!(row["value"], choice.effect.format_value(choice.value));
        }
        ui.sigil_animation_start_ms = Some(now - SIGIL_ANIMATION_DURATION_MS);
        quest::input::check_sigil_animation_timeout(&mut ui);
        assert_eq!(ui.phase, ExchangePhase::SigilPick);
    }

    struct Gallery {
        capture: bool,
        frames: Map<String, Value>,
    }
    impl Gallery {
        fn record(&mut self, s: &mut Session, label: &str, keys: &[&str], phase: &str) -> Value {
            for key in keys {
                s.input(key);
            }
            if self.capture && !phase.ends_with("Rolling") && !keys.is_empty() {
                thread::sleep(Duration::from_millis(
                    PHASE_WIPE_MS.max(SUBMENU_PUSH_MS) as u64
                ));
            }
            let frame = snapshot(s);
            let x = &frame["panel"]["exchange"];
            assert_eq!(x["phase"], phase, "{label}");
            assert_eq!(x["balance"], s.state.stormglass);
            assert!(frame["panel"]["runs"].is_array());
            let data = x.clone();
            if self.capture {
                self.frames.insert(label.to_string(), frame);
            }
            data
        }

        fn roll(&mut self, s: &mut Session, invoke: bool, first: bool) {
            let (phase, floor, marks) = if invoke {
                (
                    "InvokeTrialRolling",
                    INVOKE_ANIMATION_SKIP_FLOOR_MS,
                    vec![
                        ("Casting", INVOKE_PHASE1_END_MS / 2),
                        (
                            "Fracture",
                            INVOKE_PHASE1_END_MS.midpoint(INVOKE_PHASE2_END_MS),
                        ),
                        (
                            "TrialsRevealed",
                            INVOKE_PHASE2_END_MS.midpoint(INVOKE_PHASE3_END_MS),
                        ),
                    ],
                )
            } else {
                (
                    "SigilRolling",
                    SIGIL_ANIMATION_SKIP_FLOOR_MS,
                    vec![
                        ("Gathering", PHASE1_END_MS / 2),
                        ("Inscribing", PHASE1_END_MS.midpoint(PHASE2_END_MS)),
                        ("Revealing", PHASE2_END_MS.midpoint(PHASE3_END_MS)),
                        (
                            "Revealed",
                            PHASE3_END_MS.midpoint(SIGIL_ANIMATION_DURATION_MS),
                        ),
                    ],
                )
            };
            s.input("Y");
            if self.capture && first {
                for (label, millis) in marks {
                    let frame = snapshot(s);
                    let elapsed = frame["panel"]["exchange"]["animation"]["elapsedMs"]
                        .as_u64()
                        .unwrap();
                    thread::sleep(Duration::from_millis(
                        (millis as u64).saturating_sub(elapsed),
                    ));
                    self.record(s, label, &[], phase);
                }
            } else {
                thread::sleep(Duration::from_millis(floor as u64));
            }
        }
    }

    #[test]
    fn live_invoke_counts_match_the_actual_draw_even_if_the_pool_empties() {
        use quest::challenges::{try_discover_challenge_with_haven, ChallengeType};
        use rand::{rngs::StdRng, SeedableRng};

        let mut g = Gallery {
            capture: env::var("QUEST_CAPTURE_FIXTURES").as_deref() == Ok("1"),
            frames: Map::new(),
        };
        // Start with just enough room to invoke. Runic Lights can be a
        // discovery but is not one of the exchange's random choices.
        let mut rng = StdRng::seed_from_u64(32);
        let mut pending = vec![ChallengeType::RunicLights];
        while available_trial_types(&pending) > TRIAL_OPTION_COUNT {
            let free = available_trial_types(&pending) - TRIAL_OPTION_COUNT;
            pending.extend(
                generate_trial_options(&mut rng, &pending)
                    .into_iter()
                    .take(free)
                    .map(|trial| trial.challenge_type),
            );
        }
        for (left, decline) in (0..TRIAL_OPTION_COUNT)
            .rev()
            .map(|n| (n, false))
            .chain([(0, true)])
        {
            let mut s = session(INVOKE_TRIAL_COST);
            for kind in &pending {
                s.state.challenge_menu.add_challenge(create_challenge(kind));
            }
            let prompt = g.record(&mut s, "OfferFull", &["G", "Enter"], "InvokeTrialConfirm");
            assert_eq!(prompt["trialCount"], TRIAL_OPTION_COUNT);
            assert_eq!(prompt["warning"], "");
            assert!(!s.ui.blocking());

            for n in (left..TRIAL_OPTION_COUNT).rev() {
                // Use Quest's real discovery roll and weighted selection, only
                // advancing the discovery stage while the player is deciding.
                assert!((0..1_000_000).any(|_| try_discover_challenge_with_haven(
                    &mut s.state,
                    &mut rng,
                    0.
                )
                .is_some()));
                let offer = g.record(&mut s, &format!("Offer{n}"), &[], "InvokeTrialConfirm");
                assert_eq!(offer["trialCount"], n);
                assert_eq!(offer["enabled"], true, "Y still spends the full cost");
                assert_eq!(offer["balance"], INVOKE_TRIAL_COST);
                assert_eq!(offer["after"], 0);
                assert!(offer["warning"]
                    .as_str()
                    .unwrap()
                    .contains(&format_number(INVOKE_TRIAL_COST)));
                assert!(offer["items"].as_array().unwrap().is_empty());
                if n == 0 {
                    assert_eq!(offer["hints"][0]["key"], "N / Esc");
                }
            }

            if decline {
                let menu = g.record(&mut s, "OfferDeclined", &["N", "Enter"], "Menu");
                assert_eq!(menu["enabled"], false);
                assert_eq!(menu["after"], Value::Null);
                assert_eq!(s.state.stormglass, INVOKE_TRIAL_COST);
                continue;
            }
            let before = s.state.challenge_menu.challenges.len();
            g.roll(&mut s, true, false);
            let draw = g.record(
                &mut s,
                &format!("PaidDraw{left}"),
                &["SpaceBar"],
                "InvokeTrial",
            );
            assert_eq!(s.state.stormglass, 0);
            assert_eq!(draw["items"].as_array().unwrap().len(), left);
            if left <= 1 {
                assert_eq!(draw["hints"][0]["key"], "Enter");
            }
            if left == 0 {
                assert_eq!(draw["cursor"], Value::Null);
                assert_eq!(draw["hints"][0]["label"], "Close");
                assert_eq!(draw["hints"][1], json!({"key":"Esc","label":"Leave"}));
                let leave = g.record(
                    &mut s,
                    "EmptyForfeit",
                    &["Escape"],
                    "InvokeTrialForfeitConfirm",
                );
                assert_eq!(leave["title"], "Leave the Exchange?");
                assert_eq!(leave["warning"], "The Stormglass cannot be reclaimed.");
                let back = g.record(&mut s, "EmptyBack", &["Escape"], "InvokeTrial");
                assert_eq!(back["hints"], draw["hints"]);
            }
            s.input("Enter");
            assert!(snapshot(&mut s)["panel"].get("exchange").is_none());
            assert_eq!(s.state.challenge_menu.is_open, left > 0);
            if left > 0 {
                assert!(draw["subtitle"]
                    .as_str()
                    .unwrap()
                    .contains("end of the challenge list"));
                assert_eq!(s.state.challenge_menu.selected_index, 0);
                let added = &s.state.challenge_menu.challenges[before];
                assert_eq!(
                    draw["items"][0]["trialKind"],
                    format!("{:?}", added.challenge_type)
                );
            }
            assert_eq!(
                s.state.challenge_menu.challenges.len(),
                before + usize::from(left > 0)
            );
            assert_eq!(s.state.stormglass, 0);
        }
        if g.capture {
            let dir = Path::new("../Saved/ArtReview");
            fs::create_dir_all(dir).unwrap();
            fs::write(
                dir.join("LiveInvoke.json"),
                Value::Object(g.frames).to_string(),
            )
            .unwrap();
        }
    }

    // Use the original exclusion rule to cover the whole Invoke pool with
    // real choices, even when a challenge cannot occur in a given roll.
    fn collect_trial_cards(g: &mut Gallery) {
        let mut pool = Vec::new();
        while available_trial_types(&pool) > 0 {
            let next = generate_trial_options(&mut rand::rng(), &pool);
            pool.extend(next.into_iter().map(|t| t.challenge_type));
        }
        let count = pool.len();
        let mut seen = Vec::new();
        for round in 1..=count.div_ceil(TRIAL_OPTION_COUNT) {
            let mut s = session(INVOKE_TRIAL_COST);
            for kind in seen.iter().take(count - TRIAL_OPTION_COUNT) {
                s.state.challenge_menu.add_challenge(create_challenge(kind));
            }
            s.input("G");
            s.input("Enter");
            g.roll(&mut s, true, false);
            let pick = g.record(
                &mut s,
                &format!("TrialCards{round}"),
                &["Enter"],
                "InvokeTrial",
            );
            for row in pick["items"].as_array().unwrap() {
                let kind = pool
                    .iter()
                    .find(|kind| row["trialKind"] == format!("{kind:?}"))
                    .unwrap();
                if !seen.contains(kind) {
                    seen.push(kind.clone());
                }
            }
            s.input("Escape");
            s.input("Enter");
            assert!(snapshot(&mut s)["panel"].get("exchange").is_none());
            assert_eq!(s.state.stormglass, 0);
        }
        assert_eq!(seen.len(), count);
    }

    #[test]
    fn original_exchange_keys_drive_all_phases_and_surge_summary() {
        let mut g = Gallery {
            capture: env::var_os("QUEST_CAPTURE_EXCHANGE").is_some(),
            frames: Map::new(),
        };
        let mut s = session(INVOKE_TRIAL_COST);
        let menu = g.record(&mut s, "Menu", &["G"], "Menu");
        assert_eq!(menu["cost"], INVOKE_TRIAL_COST);
        assert_eq!(menu["after"], 0);
        assert_eq!(menu["enabled"], true);
        g.record(&mut s, "TrialCost", &["Enter"], "InvokeTrialConfirm");
        g.record(&mut s, "Cancelled", &["N"], "Menu");
        assert_eq!(s.state.stormglass, INVOKE_TRIAL_COST);
        s.input("Enter");
        g.roll(&mut s, true, true);
        assert_eq!(s.state.stormglass, 0);
        let pick = g.record(&mut s, "TrialPick", &["SpaceBar", "Down"], "InvokeTrial");
        assert_eq!(pick["cursor"], 1);
        assert!(pick["items"][1]["trialKind"].is_string());
        assert_eq!(pick["items"].as_array().unwrap().len(), TRIAL_OPTION_COUNT);
        g.record(
            &mut s,
            "AbandonTrial",
            &["Escape"],
            "InvokeTrialForfeitConfirm",
        );
        g.record(&mut s, "KeepTrial", &["Escape"], "InvokeTrial");
        s.input("Enter");
        assert!(s.state.challenge_menu.is_open);
        assert_eq!(s.state.challenge_menu.challenges.len(), 1);

        let unlock = sigils::SLOT_UNLOCK_COSTS[0];
        let mut s = session(unlock + 2 * ETCH_COST);
        let first = g.record(
            &mut s,
            "Slots",
            &["G", "Down", "Down", "Enter"],
            "SigilsList",
        );
        assert_eq!(first["cost"], unlock);
        assert_eq!(
            first["pool"].as_array().unwrap().len(),
            sigils::DAILY_POOL_SIZE
        );
        g.record(&mut s, "Unlock", &["Enter"], "SigilUnlockConfirm");
        let open = g.record(&mut s, "EmptySlot", &["Y"], "SigilsList");
        assert_eq!(open["items"][0]["action"], "Etch");
        assert_eq!(s.state.stormglass, 2 * ETCH_COST);
        g.record(&mut s, "Etch", &["Enter"], "SigilEtchConfirm");
        g.roll(&mut s, false, true);
        assert_eq!(s.state.stormglass, ETCH_COST);
        let pick = g.record(&mut s, "SigilPick", &["SpaceBar", "Down"], "SigilPick");
        let selected = &pick["items"][1];
        assert_eq!(selected["selected"], true);
        g.record(&mut s, "AbandonSigil", &["Escape"], "SigilForfeitConfirm");
        let etched = g.record(&mut s, "Etched", &["Escape", "Enter"], "SigilResult");
        let sigil = s.state.storm_sigils.sigils[0].as_ref().unwrap().effect;
        assert_eq!(selected["label"], sigil.short_name());
        assert_eq!(etched["items"][0]["label"], sigil.sigil_name());
        assert_eq!(etched["items"][0]["value"], selected["value"]);
        assert_eq!(etched["items"][0]["grade"], selected["grade"]);
        let stored = g.record(&mut s, "SigilList", &["Enter"], "SigilsList");
        assert_eq!(stored["items"][0]["action"], "Reroll");
        assert_eq!(stored["items"][0]["label"], selected["label"]);
        assert_eq!(s.journal()["sigilSlots"][0]["name"], selected["label"]);
        let reroll = g.record(&mut s, "Reroll", &["Enter"], "SigilRerollConfirm");
        assert_eq!(reroll["items"][0]["label"], selected["label"]);
        s.input("N");
        assert!(s.state.storm_sigils.sigils[0].is_some());
        s.input("Enter");
        g.roll(&mut s, false, false);
        assert_eq!(s.state.stormglass, 0);
        assert!(s.state.storm_sigils.sigils[0].is_none());
        let lost = g.record(
            &mut s,
            "Forfeited",
            &["SpaceBar", "Escape", "Enter"],
            "SigilsList",
        );
        assert_eq!(lost["items"][0]["action"], "Etch");
        assert_eq!(lost["enabled"], false);
        assert_eq!(s.state.stormglass, 0);

        let mut s = session(STORM_LURE_COST);
        s.state.fishing.rank = LEVIATHAN_MIN_RANK - 1;
        let locked = g.record(
            &mut s,
            "LockedLure",
            &["G", "Down", "Down", "Down", "Enter"],
            "Menu",
        );
        assert_eq!(locked["enabled"], false);
        s.state.fishing.rank = LEVIATHAN_MIN_RANK;
        let lure = g.record(&mut s, "Lure", &["Enter"], "StormLureConfirm");
        assert_eq!(lure["cost"], STORM_LURE_COST);
        s.input("Y");
        assert_eq!(s.state.stormglass, 0);
        assert!(s.state.fishing.storm_lure_active);
        assert!(snapshot(&mut s)["panel"].get("exchange").is_none());

        for overcharge in [false, true] {
            let (ticks, cost, _) = CHRONO_SURGE_OPTIONS[0];
            let mut s = session(cost);
            // Exercise both branches of the source's own test switch.
            s.state.debug_force_overcharge = overcharge;
            let list = g.record(&mut s, "Durations", &["G", "Down", "Enter"], "ChronoSurge");
            assert_eq!(list["items"][0]["ticks"], ticks);
            assert_eq!(list["items"][0]["enabled"], true);
            s.input("Enter");
            assert_eq!(s.state.stormglass, 0);
            for _ in 0..10 {
                assert!(s.advance_surge());
            }
            let active = g.record(
                &mut s,
                if overcharge { "Overcharge" } else { "Surge" },
                &[],
                "Surge",
            );
            assert_eq!(active["surge"]["overcharged"], overcharge);
            let n = active["surge"]["completed"].as_u64().unwrap();
            assert!(n > 0 && n < ticks);
            let summary = g.record(
                &mut s,
                if overcharge {
                    "OverchargeSummary"
                } else {
                    "Summary"
                },
                &["Escape"],
                "Summary",
            );
            assert_eq!(summary["surge"]["completed"], active["surge"]["total"]);
            assert_eq!(summary["surge"]["progress"], 1.);
            assert!(!s.state.chrono_surge_active);
            s.input("Enter");
            assert!(snapshot(&mut s)["panel"].get("exchange").is_none());
        }
        if g.capture {
            collect_trial_cards(&mut g);
            let dir = Path::new("../Saved/ArtReview");
            fs::create_dir_all(dir).unwrap();
            fs::write(
                dir.join("Exchange.json"),
                Value::Object(g.frames).to_string(),
            )
            .unwrap();
        }
    }
}

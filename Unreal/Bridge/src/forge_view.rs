//! Soulforge display only. Quest rolls at confirmation and settles on its
//! final hammer tick. Never publish a pending roll in an earlier frame.
use super::{
    haven_view::{enhancement_color, hints},
    GEAR_SLOTS,
};
use quest::{
    enhancement::{
        enhancement_cost, enhancement_multiplier, fail_penalty, soul_tithe_cost, success_rate,
        EnhancementProgress, SoulforgePhase, SoulforgeUiState, MAX_ENHANCEMENT_LEVEL,
    },
    input::GameOverlay,
    main_helpers::soulforge::{FAILURE_TICKS, HAMMER_TICKS, SUCCESS_TICKS},
};
use serde_json::{json, Value};

include!(concat!(env!("OUT_DIR"), "/forge_ui.rs"));

fn bonus(level: u8) -> f64 {
    (enhancement_multiplier(level) - 1.0) * 100.0
}

// Prices and success rates refer to the target level, while penalties
// apply to the current level. All data comes from the enhancement tables.
struct Offer {
    level: u8,
    target: Option<u8>,
    standard: Option<u64>,
    tithe: Option<u64>,
    rate: Option<f64>,
}

impl Offer {
    fn new(level: u8) -> Self {
        let target = (level < MAX_ENHANCEMENT_LEVEL).then(|| level + 1);
        Self {
            level,
            target,
            standard: target.map(enhancement_cost),
            tithe: target.and_then(soul_tithe_cost),
            rate: target.map(success_rate),
        }
    }
    fn slot(&self, i: usize, cursor: usize, prestige: u64) -> Value {
        let penalty = self.target.map(fail_penalty);
        let slot = GEAR_SLOTS[i];
        json!({
            "index":i,"name":slot.name(),"id":format!("{slot:?}"),"selected":i==cursor,
            "level":self.level,"target":self.target,"maxed":self.target.is_none(),
            "bonus":bonus(self.level),"nextBonus":self.target.map(bonus),"rate":self.rate,
            "cost":self.standard,"penalty":penalty,"failureLevel":penalty.map(|p|self.level.saturating_sub(p)),
            "titheCost":self.tithe,"affordable":self.standard.is_some_and(|c|prestige>=c),
            "canTithe":self.tithe.is_some_and(|c|prestige>=c),
            "color":enhancement_color(self.level),"targetColor":self.target.map(enhancement_color)
        })
    }
}

pub(super) fn view(
    ui: &SoulforgeUiState,
    enhancement: &EnhancementProgress,
    prestige: u64,
    overlay: &GameOverlay,
) -> Option<Value> {
    if !ui.open || !matches!(overlay, GameOverlay::None) {
        return None;
    }
    let cursor = ui.selected_slot;
    let name = GEAR_SLOTS.get(cursor)?.name();
    let offers = enhancement.levels.map(Offer::new);
    let active = &offers[cursor];
    let slots: Vec<_> = offers
        .iter()
        .enumerate()
        .map(|(i, offer)| offer.slot(i, cursor, prestige))
        .collect();
    let mut cost = if ui.soul_tithe {
        active.tithe
    } else {
        active.standard
    };
    let mut rate = if ui.soul_tithe {
        Some(1.0)
    } else {
        active.rate
    };
    let mut after = cost.and_then(|cost| prestige.checked_sub(cost));
    let mut result = None;
    // The word that Unreal compares. A cancelled attempt carries its reason.
    let phase = match ui.phase {
        SoulforgePhase::Cancelled(_) => "Cancelled".to_string(),
        phase => format!("{phase:?}"),
    };
    let reason;
    let (title, subtitle, warning, enabled, actions) = match ui.phase {
        SoulforgePhase::Menu => {
            let warning = if active.target.is_none() {
                "Maximum enhancement reached."
            } else if after.is_none() {
                "Insufficient resources"
            } else {
                ""
            };
            (
                "The Soulforge".to_string(),
                forge_flavor(),
                warning,
                after.is_some(),
                hints(&[
                    ("Up/Down", "Select"),
                    ("Enter", "Enhance"),
                    ("Esc", "Close"),
                ]),
            )
        }
        SoulforgePhase::Confirming => {
            let actions = if active.tithe.is_some_and(|price| prestige >= price) {
                hints(&[
                    ("Enter", "Confirm"),
                    ("Left/Right", "Mode"),
                    ("Esc", "Cancel"),
                ])
            } else {
                hints(&[("Enter", "Confirm"), ("Esc", "Cancel")])
            };
            let mode = if ui.soul_tithe {
                "Soul Tithe"
            } else {
                "Standard"
            };
            (
                format!("Enhance {name} to +{}?", active.target?),
                mode.to_string(),
                "",
                after.is_some(),
                actions,
            )
        }
        SoulforgePhase::Hammering => (
            "The Soulforge".to_string(),
            format!("{name} +{}", active.level),
            "",
            false,
            Vec::new(),
        ),
        SoulforgePhase::ResultSuccess | SoulforgePhase::ResultFailure => {
            let settled = ui.last_result.as_ref()?;
            let name = GEAR_SLOTS.get(settled.slot_index)?.name();
            let old = settled.old_level;
            let new = settled.new_level;
            cost = Some(settled.cost);
            after = Some(prestige);
            rate = None;
            result = Some(json!({
                "index":settled.slot_index,"name":name,"success":settled.success,
                "oldLevel":old,"newLevel":new,"cost":settled.cost,"bonus":bonus(new)
            }));
            let (title, mut subtitle) = if settled.success {
                ("SUCCESS!", format!("{name} is now +{new}!"))
            } else if old == new {
                ("FAILED!", format!("{name} stays at +{old}"))
            } else {
                ("FAILED!", format!("{name} +{old} → +{new}"))
            };
            if !settled.success && ui.stormglass_awarded > 0 {
                subtitle.push_str(&format!("   ·   +{} Stormglass", ui.stormglass_awarded));
            }
            (
                title.to_string(),
                subtitle,
                "",
                true,
                hints(&[("Any key", "Continue")]),
            )
        }
        // The attempt no longer fits the hero, so Quest dropped it whole.
        SoulforgePhase::Cancelled(why) => {
            reason = why.to_string();
            cost = None;
            after = None;
            rate = None;
            (
                "Enhancement cancelled".to_string(),
                "Your save changed while you were hammering.".to_string(),
                &*reason,
                true,
                hints(&[("Any key", "Continue")]),
            )
        }
    };
    Some(json!({
        "phase":phase,"title":title,"subtitle":subtitle,"warning":warning,
        "cursor":cursor,"prestige":prestige,"cost":cost,"after":after,"rate":rate,"enabled":enabled,
        "hints":actions,"slots":slots,"maxLevel":MAX_ENHANCEMENT_LEVEL,"tithe":ui.soul_tithe,
        "attempts":enhancement.total_attempts,"successes":enhancement.total_successes,
        "failures":enhancement.total_failures,"animation":effect(ui.animation_tick,ui.phase),"result":result
    }))
}

#[cfg(test)]
mod tests {
    use super::*;
    use quest::enhancement::EnhancementResult;

    #[test]
    fn menu_offer_and_confirmation_match_source_for_every_level() {
        let mut ui = SoulforgeUiState::new();
        ui.open();
        let mut progress = EnhancementProgress::default();
        for level in 0..MAX_ENHANCEMENT_LEVEL {
            progress.set_level(0, level);
            let target = level + 1;
            let price = enhancement_cost(target);
            ui.phase = SoulforgePhase::Menu;
            ui.soul_tithe = false;
            let menu = view(&ui, &progress, price - 1, &GameOverlay::None).unwrap();
            let row = &menu["slots"][0];
            assert_eq!(row["cost"], price);
            assert_eq!(row["rate"], success_rate(target));
            assert_eq!(row["penalty"], fail_penalty(target));
            assert_eq!(row["nextBonus"], bonus(target));
            assert_eq!(row["titheCost"], json!(soul_tithe_cost(target)));
            assert_eq!(menu["enabled"], false);
            if let Some(price) = soul_tithe_cost(target) {
                ui.phase = SoulforgePhase::Confirming;
                ui.soul_tithe = true;
                let quote = view(&ui, &progress, price, &GameOverlay::None).unwrap();
                assert_eq!(quote["rate"], 1.0);
                assert_eq!(quote["cost"], price);
                assert_eq!(quote["after"], 0);
                assert_eq!(quote["slots"][0]["canTithe"], true);
            }
        }
    }

    #[test]
    fn hammering_frames_reveal_neither_success_nor_failure() {
        let mut ui = SoulforgeUiState::new();
        ui.open();
        let mut progress = EnhancementProgress::default();
        let target = MAX_ENHANCEMENT_LEVEL;
        let start = target - 1;
        let price = enhancement_cost(target);
        progress.set_level(0, start);
        let mut frame = |success: bool, phase| {
            ui.phase = phase;
            ui.stormglass_awarded = if success { 0 } else { 75 };
            ui.last_result = Some(EnhancementResult {
                slot_index: 0,
                success,
                old_level: start,
                new_level: if success {
                    target
                } else {
                    start - fail_penalty(target)
                },
                cost: price,
            });
            view(&ui, &progress, price, &GameOverlay::None).unwrap()
        };
        assert_eq!(
            frame(true, SoulforgePhase::Hammering),
            frame(false, SoulforgePhase::Hammering)
        );
        let failure = frame(false, SoulforgePhase::ResultFailure);
        assert_eq!(failure["result"]["success"], false);
        assert!(failure["subtitle"]
            .as_str()
            .unwrap()
            .contains("+75 Stormglass"));
        assert_ne!(failure["animation"]["shake"], 0);
        assert_eq!(failure["animation"]["total"], FAILURE_TICKS);
        let success = frame(true, SoulforgePhase::ResultSuccess);
        assert_eq!(success["result"]["success"], true);
        assert_eq!(success["animation"]["total"], SUCCESS_TICKS);
    }
}

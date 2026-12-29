//! Presentation-only Deep UI. Input, squad order, costs, rewards, unlocks,
//! promotion eligibility and mission resolution remain owned by Quest.
use quest::{
    core::clock::{SignedDuration, UtcTime},
    deep::{
        self, texts, AvailableMission, CheckInEvent, DeepState, DeepUiState, DeepView, EventChoice,
        FamiliarityLevel, GuildRank, Infrastructure, LayerTier, MercArchetype, MercQuality,
        MercStatus, Mercenary, Mission, MissionOutcome, MissionType, RecruitPool, SquadForecast,
    },
    ratatui::style::Color,
};
use serde_json::{json, Value};

mod errands;
mod world;

include!(concat!(env!("OUT_DIR"), "/deep_ui.rs"));
pub(crate) use world::{back, call, chronicle, progression, squad_wait};
#[cfg(test)]
pub(crate) const MISSION_CODE: fn(MissionType) -> &'static str = mission_type_code;
#[cfg(test)]
pub(crate) use world::tests as world_tests;

const GOLD: u32 = 0xffcf75;
const MINT: u32 = 0x63d9ad;
const COOL: u32 = 0x75baff;
const RED: u32 = 0xf87663;
const MUTED: u32 = 0x90a1af;
const IVORY: u32 = 0xe4edf5;

fn rgb(c: Color) -> u32 {
    match c {
        Color::Rgb(r, g, b) => u32::from_be_bytes([0, r, g, b]),
        Color::DarkGray => MUTED,
        Color::Yellow => GOLD,
        Color::Red | Color::LightRed => RED,
        Color::Green => MINT,
        Color::Cyan => 0x57ddf3,
        Color::Blue => COOL,
        Color::Magenta => 0xd2a1ff,
        _ => IVORY,
    }
}

// A negative fill suppresses the gauge. Zero denotes an empty gauge.
fn row(name: impl AsRef<str>, sub: impl AsRef<str>, badge: impl AsRef<str>, color: u32) -> Value {
    json!({"name":name.as_ref(),"sub":sub.as_ref(),"badge":badge.as_ref(),"color":color,
        "id":0,"level":0,"chosen":false,"fill":-1.0,"layer":0,"tier":"","kind":"",
        "archetype":"","role":"","quality":""})
}

fn card(mut r: Value) -> Value {
    r["body"] = json!("");
    r["tip"] = json!("");
    r["rows"] = json!([]);
    r["lines"] = json!([]);
    r["stats"] = json!([]);
    r["selected"] = json!(0);
    r
}

fn field(panel: &mut Value, area: &str, label: &str, value: impl ToString, color: u32) {
    panel[area]
        .as_array_mut()
        .unwrap()
        .push(json!({"label":label,"value":value.to_string(),"color":color}));
}

fn stat(panel: &mut Value, label: &str, value: impl ToString) {
    field(panel, "stats", label, value, GOLD)
}

fn line(panel: &mut Value, label: &str, value: impl ToString, color: u32) {
    field(panel, "lines", label, value, color)
}

fn place(r: &mut Value, layer: u32) {
    let tier = LayerTier::from_layer(layer);
    r["layer"] = json!(layer);
    r["tier"] = json!(tier.display_name());
    r["tierColor"] = json!(rgb(layer_tier_color(tier)));
}

fn order(r: &mut Value, kind: MissionType, layer: u32) {
    place(r, layer);
    r["kind"] = json!(mission_type_code(kind));
    r["risk"] = json!(risk_label(kind.risk_tier()));
}

fn roster(d: &DeepState) -> impl Iterator<Item = &Mercenary> {
    // The input handler uses native map order, excluding Lost. Sorting would
    // display the wrong merc when P or Enter is pressed.
    d.session
        .roster
        .values()
        .filter(|m| !matches!(m.status, MercStatus::Lost))
}

fn company(d: &DeepState, guild: GuildRank) -> (usize, u32) {
    (roster(d).count(), guild.max_roster())
}

fn layers(d: &DeepState, ui: &DeepUiState) -> (Vec<Value>, Value) {
    let p = &d.persistent;
    let front = p.frontier_layer();
    let rows: Vec<_> = p
        .layers
        .iter()
        .map(|l| {
            let tier = LayerTier::from_layer(l.index);
            let status = if l.cleared { "Cleared" } else { "Sealed" };
            let mut r = row(
                format!("Layer {}  ·  {}", l.index, tier.display_name()),
                format!(
                    "{}% intel  ·  {} built",
                    l.familiarity,
                    l.infrastructure.len()
                ),
                status,
                rgb(layer_tier_color(tier)),
            );
            place(&mut r, l.index);
            r["id"] = json!(l.index);
            r["kind"] = json!("Layer");
            r["fill"] = json!(f64::from(l.familiarity) / 100.);
            r["cleared"] = json!(l.cleared);
            r["frontier"] = json!(front == l.index);
            r
        })
        .collect();
    let Some(l) = p.layers.get(ui.selected_index) else {
        return (
            rows,
            card(row(
                "No layers surveyed",
                "Complete a mission to gather intel.",
                "",
                COOL,
            )),
        );
    };
    let tier = LayerTier::from_layer(l.index);
    let mut info = card(rows[ui.selected_index].clone());
    info["body"] = json!(layer_atmosphere_text(tier, l.cleared, l.index == front));
    // "Controlled" is Quest's word for the easiest threat, not for a layer.
    info["sub"] = json!(match tier {
        LayerTier::Shallows => "",
        _ => threat_name(tier),
    });
    let familiarity = FamiliarityLevel::from_familiarity(l.familiarity);
    let current = deep::layer_gets_missions(p, l.index);
    let outlook = texts::layer_outlook(p, l.index);
    info["tip"] = json!(if current {
        format!("{}. {outlook}", texts::familiarity_effect(familiarity))
    } else {
        outlook
    });
    stat(
        &mut info,
        "Familiarity",
        FamiliarityLevel::from_familiarity(l.familiarity).display_name(),
    );
    stat(&mut info, "Intel", format!("{}%", l.familiarity));
    stat(
        &mut info,
        "Built",
        format!("{}/{}", l.infrastructure.len(), Infrastructure::ALL.len()),
    );
    for &infra in Infrastructure::ALL {
        let built = l.has_infrastructure(infra);
        let effect = if !current && infra != Infrastructure::Bridge {
            if built {
                "No more missions here"
            } else {
                "No longer available"
            }
            .to_owned()
        } else if built {
            texts::building_effect(infra)
        } else if !current {
            "No longer available".to_owned()
        } else {
            texts::building_offer(p, infra, l.index)
        };
        line(
            &mut info,
            infra.display_name(),
            effect,
            if built { MINT } else { MUTED },
        );
    }
    if current {
        if let Some(effect) = texts::bridges_effect(p, l.index) {
            line(&mut info, "Earlier bridges", effect, MINT);
        }
    }
    let regular = [
        MissionType::SupplyRun,
        MissionType::Recon,
        MissionType::Expedition,
    ];
    for t in regular
        .into_iter()
        .filter(|_| current)
        .chain(deep::clearing_mission(p, l.index))
    {
        let who = if deep::can_fail(t) {
            format!(
                "{} power suggested",
                deep::mission_power_threshold(l.index, t)
            )
        } else {
            "Any squad".into()
        };
        let duration = d
            .session
            .available_missions
            .iter()
            .find(|m| m.mission_type == t && m.layer == l.index)
            .map_or_else(
                || deep::effective_duration_secs(tier, t, l.index, p),
                |m| deep::offer_duration_secs(m, p),
            );
        line(
            &mut info,
            t.display_name(),
            format!("{who}  ·  {}", format_hours(duration)),
            COOL,
        );
    }
    (rows, info)
}

fn crew_row(m: &Mercenary, now: UtcTime) -> Value {
    let status = match m.status {
        MercStatus::Available => "Ready".to_string(),
        MercStatus::OnMission(_) => "Deployed".to_string(),
        MercStatus::Injured { recover_at } => injury_status_display(recover_at, now).0,
        MercStatus::Lost => "Lost".to_string(),
    };
    let class = m.archetype.display_name();
    let mut r = row(
        &m.name,
        format!("{class}  ·  {} power", m.effective_power()),
        &status,
        rgb(quality_display_color(m.quality)),
    );
    r["kind"] = json!("Merc");
    r["id"] = json!(m.id);
    r["level"] = json!(m.level);
    r["role"] = json!(archetype_role(m.archetype));
    r["archetype"] = json!(class);
    r["quality"] = json!(quality_display_name(m.quality));
    r["power"] = json!(m.effective_power());
    r["resilience"] = json!(m.effective_resilience());
    r["expertise"] = json!(m.expertise);
    r["available"] = json!(m.is_available());
    r
}

fn merc_detail(m: &Mercenary, now: UtcTime) -> Value {
    let mut info = card(crew_row(m, now));
    info["sub"] = json!(format!(
        "{}  ·  {}  ·  Level {}",
        m.archetype.display_name(),
        quality_display_name(m.quality),
        m.level
    ));
    info["body"] = json!(format!(
        "{}. Resilience {}. Best expertise in the squad earns {}.",
        texts::class_effect(m.archetype),
        texts::resilience_note(),
        texts::expertise_effect(m.expertise)
    ));
    stat(&mut info, "Power", m.effective_power());
    stat(&mut info, "Resilience", m.effective_resilience());
    stat(&mut info, "Expertise", m.expertise);
    info
}

// A mission report can interrupt a promotion. Quest resolves Enter against
// the *current* living roster, so a casualty can move a different mercenary
// into this slot or leave it empty. Do not clamp or retain the old selection.
fn promotion_panel(d: &DeepState, index: usize, now: UtcTime) -> Value {
    use deep::PromotionError;
    let unavailable = |name: &str, reason: String| {
        let mut panel = card(row(name, "Promotion unavailable", "Roster changed", RED));
        panel["kind"] = json!("PromotionUnavailable");
        panel["body"] = json!(reason);
        line(&mut panel, "Marks", d.session.warband_marks, GOLD);
        panel["tip"] =
            json!("Return to the roster to review your selection. No marks will be spent.");
        panel
    };
    let Some(m) = roster(d).nth(index) else {
        let reason = if roster(d).next().is_none() {
            "Nobody is left in the company. Visit Recruit to hire somebody."
        } else {
            "This place is empty now. Close this notice, then press Up to choose somebody."
        };
        return unavailable("Empty roster position", reason.into());
    };
    let (to, fee) = match deep::can_promote(m, d.persistent.guild_rank, d.session.warband_marks) {
        Ok(offer) => offer,
        Err(error) => {
            let reason = match error {
                PromotionError::AlreadyElite => "Nobody can rise higher than Elite.".into(),
                PromotionError::InsufficientMissions { have, need } => {
                    format!(
                        "They have been on {have} of the {need} missions that a promotion needs."
                    )
                }
                PromotionError::InsufficientRank { have, need } => {
                    format!("Promotion needs guild rank {need}. Your guild has rank {have}.")
                }
                PromotionError::InsufficientMarks { have, need } => {
                    format!("Promotion costs {need} marks. You have {have}.")
                }
            };
            return unavailable(&m.name, reason);
        }
    };
    let mut panel = merc_detail(m, now);
    panel["kind"] = json!("Promotion");
    panel["name"] = json!(format!("Promote {}?", m.name));
    panel["badge"] = json!(quality_display_name(to));
    panel["color"] = json!(rgb(quality_display_color(to)));
    panel["body"] = json!(format!(
        "Spend {fee} marks to promote {} to {}. Resilience {}.",
        m.name,
        quality_display_name(to),
        texts::resilience_note()
    ));
    let [power, resilience, expertise] = promotion_preview(m, to);
    line(&mut panel, "Power", format!("+{power}"), MINT);
    line(&mut panel, "Resilience", format!("+{resilience}"), MINT);
    line(&mut panel, "Expertise", format!("+{expertise}"), MINT);
    line(&mut panel, "Balance", d.session.warband_marks, IVORY);
    line(
        &mut panel,
        "After promotion",
        d.session.warband_marks.saturating_sub(fee),
        GOLD,
    );
    panel
}

fn people(d: &DeepState, ui: &DeepUiState, now: UtcTime, recruit: bool) -> (Vec<Value>, Value) {
    let p = &d.session;
    let rank = d.persistent.guild_rank;
    let (count, max) = company(d, rank);
    let list: Vec<_> = if recruit {
        p.recruit_pool.candidates.iter().collect()
    } else {
        roster(d).collect()
    };
    let cost = |i: usize| {
        p.recruit_pool
            .recruit_costs
            .get(i)
            .copied()
            .unwrap_or_default()
    };
    let rows: Vec<_> = list
        .iter()
        .enumerate()
        .map(|(i, m)| {
            let mut r = crew_row(m, now);
            if recruit {
                r["badge"] = json!(format!("{} marks", cost(i)));
                r["cost"] = json!(cost(i));
                r["available"] = json!(p.warband_marks >= cost(i) && count < max as usize);
            } else {
                r["promotable"] = json!(deep::can_promote(m, rank, p.warband_marks).is_ok());
                r["needs"] = json!(world::wants(d, m));
                let fee = m.quality.next().map(|to| deep::promotion_cost(m.id, to));
                r["cost"] = json!(fee.unwrap_or_default());
            }
            r
        })
        .collect();
    let Some(&m) = list.get(ui.selected_index) else {
        if !recruit && !rows.is_empty() {
            let mut info = card(row("Roster changed", "Empty position", "", MUTED));
            info["body"] = json!("Press Up to choose somebody.");
            return (rows, info);
        }
        let msg = if recruit {
            "No recruits available"
        } else {
            "Nobody is in the company"
        };
        return (rows, card(row(msg, "", "", MUTED)));
    };
    let mut info = merc_detail(m, now);
    if recruit {
        let fee = cost(ui.selected_index);
        info["badge"] = json!(if count >= max as usize {
            "Roster full"
        } else if p.warband_marks < fee {
            "Short of marks"
        } else {
            "Available"
        });
        info["tip"] = json!(format!(
            "New recruits in {}",
            format_countdown(refresh_in(&p.recruit_pool, now))
        ));
        line(&mut info, "Recruit", format!("{} marks", fee), GOLD);
        let class = m.archetype.display_name();
        let beginner = |merc: &Mercenary| {
            stat_total(&Mercenary {
                level: 1,
                ..merc.clone()
            })
        };
        if let Some(other) = roster(d)
            .filter(|o| o.archetype == m.archetype)
            .max_by_key(|o| beginner(o))
        {
            // A beginner would lose to every veteran. Both once began at level 1.
            let stats = |m: &Mercenary| [m.power, m.resilience, m.expertise];
            let (new, old) = (stats(m), stats(other));
            let (sum, best) = (beginner(m), beginner(other));
            let (verdict, tint) = if sum > best + 5 {
                ("Clearly better", MINT)
            } else if sum >= best {
                ("Just as good", COOL)
            } else if new[0] > old[0] {
                ("Stronger, but weaker elsewhere", GOLD)
            } else if new[2] > old[2] {
                ("More expert, but weaker", GOLD)
            } else {
                ("Weaker", MUTED)
            };
            line(&mut info, &format!("Your best {class}"), &other.name, IVORY);
            line(&mut info, "Both at level 1", verdict, tint);
            if tint == MUTED {
                line(
                    &mut info,
                    "Good enough for",
                    "Supply runs, buildings",
                    IVORY,
                );
            }
            for (i, label) in ["Power", "Resilience", "Expertise"].into_iter().enumerate() {
                let tint = match new[i].cmp(&old[i]) {
                    std::cmp::Ordering::Greater => MINT,
                    std::cmp::Ordering::Equal => IVORY,
                    std::cmp::Ordering::Less => MUTED,
                };
                line(
                    &mut info,
                    label,
                    format!("{} against {}", new[i], old[i]),
                    tint,
                );
            }
        } else {
            line(&mut info, "Role", format!("Your first {class}"), MINT);
        }
    } else {
        line(&mut info, "Missions", m.missions_completed, IVORY);
        if let Some(next) = m.quality.next() {
            let fee = deep::promotion_cost(m.id, next);
            let required = deep::promotion_missions_required(m.quality);
            let guild = deep::promotion_guild_rank_required(next);
            line(
                &mut info,
                "Next quality",
                quality_display_name(next),
                rgb(quality_display_color(next)),
            );
            line(
                &mut info,
                "Promotion",
                format!("{fee} marks  ·  rank {guild}  ·  {required} missions"),
                GOLD,
            );
            let [power, resilience, expertise] = promotion_preview(m, next);
            info["tip"]=json!(format!("Promotion grants +{power} power, +{resilience} resilience and +{expertise} expertise."));
        } else {
            line(&mut info, "Quality", "Highest tier", GOLD);
        }
        if let Some(next) = rank.next() {
            let gate = next.required_breakthrough_layer().unwrap_or_default();
            let fee = deep::guild_upgrade_cost(rank).unwrap_or_default();
            line(
                &mut info,
                "Guild upgrade",
                format!("{}  ·  {fee} marks  ·  layer {gate}", next.display_name()),
                COOL,
            );
        }
        for event in p.warband_log.iter().rev().take(3) {
            line(
                &mut info,
                &format!("L{} · {}", event.layer, event.mission_name),
                format!("+{} marks", event.marks_earned),
                outcome(&event.outcome).1,
            );
        }
    }
    (rows, info)
}

fn mission_row(m: &AvailableMission, forecast: &SquadForecast) -> Value {
    let mt = m.mission_type;
    let mut r = row(
        mission_type_label(mt),
        format!(
            "L{}  ·  {}  ·  {}",
            m.layer,
            format_hours(forecast.duration_secs),
            risk_label(mt.risk_tier())
        ),
        if m.marks_cost > 0 {
            format!("{} marks", m.marks_cost)
        } else {
            "Free".into()
        },
        rgb(risk_color(mt.risk_tier())),
    );
    order(&mut r, mt, m.layer);
    r["cost"] = json!(m.marks_cost);
    r["duration"] = json!(forecast.duration_secs);
    r["minimum"] = json!(target_power(m.mission_type, forecast));
    // The ledger has a heading for each layer, so its rows don't repeat it.
    let risk = match mt.risk_tier() {
        0 => "No risk".into(),
        tier => format!("{} risk", risk_label(tier)),
    };
    r["terms"] = json!(format!(
        "{}  ·  {risk}",
        format_hours(forecast.duration_secs)
    ));
    r
}

fn target_power(kind: MissionType, forecast: &SquadForecast) -> u32 {
    if deep::can_fail(kind) {
        forecast.recommended_power
    } else {
        0
    }
}

fn forecast_label(kind: MissionType, forecast: &SquadForecast, empty: bool) -> (String, u32) {
    if empty {
        return ("Choose a squad".into(), MUTED);
    }
    let color = if deep::can_fail(kind) {
        rgb(power_band_color(forecast.power_percent()))
    } else {
        MINT
    };
    (texts::forecast_text(kind, forecast), color)
}

fn deploy(
    d: &DeepState,
    ui: &DeepUiState,
    now: UtcTime,
    plans: &[world::Plan],
) -> (Vec<Value>, Value) {
    let p = &d.session;
    let staging = ui.staging_mission_index.is_some();
    let index = ui.staging_mission_index.unwrap_or(ui.selected_index);
    let rows = if staging {
        deep::available_mercs(&p.roster)
            .into_iter()
            .map(|m| {
                let mut r = crew_row(m, now);
                let chosen = ui.staged_squad.contains(&m.id);
                r["chosen"] = json!(chosen);
                r["badge"] = json!(if chosen { "In squad" } else { "Ready" });
                r
            })
            .collect()
    } else {
        p.available_missions
            .iter()
            .zip(plans)
            .map(|(m, plan)| mission_row(m, &plan.forecast))
            .collect()
    };
    // The input handler compares the original offer on Enter. Never show a
    // replacement as if the player had picked it, even when its row still exists.
    let current = p.available_missions.get(index);
    let changed = staging && current != ui.staged_offer.as_ref();
    let Some(m) = (if staging {
        ui.staged_offer.as_ref()
    } else {
        current
    }) else {
        return (
            rows,
            card(row(
                "No orders available",
                "Check the mission board later.",
                "",
                MUTED,
            )),
        );
    };
    let mt = m.mission_type;
    let staged;
    let forecast = if staging {
        staged = deep::squad_forecast(m, &ui.staged_squad, p, &d.persistent);
        &staged
    } else {
        &plans[index].forecast
    };
    let mut info = card(mission_row(m, forecast));
    let power = forecast.power;
    let afford = !changed && p.warband_marks >= m.marks_cost;
    let flavor = deep::narratives::layer_narrative(m.layer, &mt);
    info["body"] = json!(if flavor.is_empty() {
        m.description.as_str()
    } else {
        flavor
    });
    info["description"] = json!(m.description);
    info["tip"] = json!(purpose(mt));
    info["affordable"] = json!(afford);
    info["changed"] = json!(changed);
    info["power"] = json!(power);
    info["selected"] = json!(ui.selected_index);
    stat(&mut info, "Cost", format!("{} marks", m.marks_cost));
    stat(&mut info, "Duration", format_hours(forecast.duration_secs));
    stat(&mut info, "Risk", risk_label(mt.risk_tier()));
    if staging {
        let target = target_power(mt, forecast);
        let strength = if target == 0 {
            power.to_string()
        } else {
            format!("{power} / {target}")
        };
        let crew: Vec<_> = ui
            .staged_squad
            .iter()
            .filter_map(|id| p.find_merc(*id))
            .map(|m| crew_row(m, now))
            .collect();
        info["rows"] = json!(crew);
        info["badge"] = json!(format!(
            "{}/{} selected",
            ui.staged_squad.len(),
            world::SQUAD
        ));
        if target != 0 {
            info["fill"] = json!((power as f64 / target as f64).min(1.));
        }
        let (label, color) = forecast_label(mt, forecast, ui.staged_squad.is_empty());
        line(&mut info, "Squad power", strength, color);
        line(&mut info, "Forecast", label, color);
    } else if deep::can_fail(mt) {
        line(&mut info, "Power target", forecast.recommended_power, IVORY);
    }
    if let Some(hint) = texts::recommended_class_hint(m) {
        line(
            &mut info,
            "Class bonus",
            hint,
            if forecast.has_recommended_class {
                MINT
            } else {
                MUTED
            },
        );
    }
    if changed {
        info["tip"] = json!("Orders changed. Go back and choose again.");
        line(&mut info, "Order changed", "Choose again", RED);
    } else if !afford {
        line(
            &mut info,
            "Shortfall",
            format!("{} marks", m.marks_cost.saturating_sub(p.warband_marks)),
            RED,
        );
    }
    if let MissionType::Construction(infra) = mt {
        line(&mut info, "Build", infra.display_name(), MINT);
        line(
            &mut info,
            "Effect",
            texts::building_offer(&d.persistent, infra, m.layer),
            MINT,
        );
        line(
            &mut info,
            "Use",
            texts::building_lasts(&d.persistent, infra, m.layer),
            COOL,
        );
    } else {
        let (min, max) = forecast.marks;
        let label = if deep::can_fail(mt) {
            "Full success"
        } else {
            "Est. marks"
        };
        line(&mut info, label, format!("{min}–{max}"), GOLD);
        if forecast.expertise > 0 {
            line(
                &mut info,
                "Included",
                texts::expertise_effect(forecast.expertise),
                MINT,
            );
        }
        if matches!(mt, MissionType::Recon | MissionType::Expedition) {
            line(
                &mut info,
                "Familiarity",
                format!("+{}", deep::familiarity_gain(mt)),
                COOL,
            );
        }
    }
    (rows, info)
}

fn deployed(m: &Mission, now: UtcTime) -> Value {
    let secs = (m.ends_at - now).as_secs().max(0);
    // Quest colors a mission by the time left. Its icon stands for the job.
    let (badge, _) = mission_urgency_badge(m, secs as u64);
    let mut r = row(
        mission_type_label(m.mission_type),
        format!(
            "{}  ·  {} remaining",
            mission_callsign(m),
            format_countdown(secs)
        ),
        badge,
        rgb(risk_color(m.mission_type.risk_tier())),
    );
    order(&mut r, m.mission_type, m.layer);
    r["fill"] = json!(m.progress(now));
    r["id"] = json!(m.id);
    r["event"] = json!(m.has_pending_event());
    r["remaining"] = json!(secs);
    r["callsign"] = json!(mission_callsign(m));
    r
}

fn outcome(outcome: &MissionOutcome) -> (&'static str, u32) {
    match outcome {
        MissionOutcome::Success => ("Success", MINT),
        MissionOutcome::PartialSuccess => ("Partial success", GOLD),
        MissionOutcome::Failure => ("Failure", RED),
    }
}

fn active(d: &DeepState, ui: &DeepUiState, now: UtcTime) -> (Vec<Value>, Value) {
    let p = &d.session;
    // Quest's own selection order puts pending decisions before shorter ETAs.
    let list: Vec<_> = p
        .pending_results
        .iter()
        .chain(
            hub_active_display_order(d)
                .into_iter()
                .map(|i| &p.active_missions[i]),
        )
        .collect();
    let rows = list.iter().map(|m| deployed(m, now)).collect();
    let Some(&m) = list.get(ui.selected_index) else {
        let mut idle = card(row(
            "No active missions",
            "Open Deploy to choose a mission.",
            "",
            COOL,
        ));
        idle["tip"] = json!("Use the right arrow to view available orders.");
        for entry in p.warband_log.iter().rev().take(5) {
            line(
                &mut idle,
                &format!("L{} · {}", entry.layer, entry.mission_name),
                format!("+{} marks", entry.marks_earned),
                outcome(&entry.outcome).1,
            );
        }
        return (rows, idle);
    };
    let mut info = card(deployed(m, now));
    let members: Vec<_> = m.squad.iter().filter_map(|id| p.find_merc(*id)).collect();
    let power = world::strength(d, m);
    let crew: Vec<_> = members.iter().map(|m| crew_row(m, now)).collect();
    info["rows"] = json!(crew);
    info["body"] = json!(world::news(d, m, now));
    if m.has_pending_event() {
        info["tip"] = json!("Press Enter to review the check-in.");
    }
    stat(&mut info, "Squad", members.len());
    stat(&mut info, "Power", power);
    stat(
        &mut info,
        "Progress",
        format!("{:.0}%", 100. * m.progress(now)),
    );
    for member in members {
        line(
            &mut info,
            &member.name,
            format!("{} · Lv {}", member.archetype.display_name(), member.level),
            rgb(quality_display_color(member.quality)),
        );
    }
    (rows, info)
}

fn report(d: &DeepState, m: &Mission, now: UtcTime) -> Option<Value> {
    let result = m.result.as_ref()?;
    let (status, color) = outcome(&result.outcome);
    let mut panel = card(deployed(m, now));
    panel["kind"] = json!("Report");
    panel["name"] = json!(format!("{} · {status}", mission_type_label(m.mission_type)));
    panel["sub"] = json!(format!(
        "{}  ·  Layer {}  ·  {}",
        mission_type_label(m.mission_type),
        m.layer,
        LayerTier::from_layer(m.layer).display_name(),
    ));
    panel["body"] = json!(world::story(d, m));
    panel["badge"] = json!(status);
    panel["color"] = json!(color);
    panel["fill"] = json!(-1.);
    if result.marks_earned > 0 {
        stat(&mut panel, "Marks", format!("+{}", result.marks_earned));
    }
    if result.xp_earned > 0 {
        stat(&mut panel, "XP", format!("+{}", result.xp_earned));
    }
    if let Some(ilvl) = result.item_ilvl {
        stat(&mut panel, "Item level", ilvl);
    }
    // Quest shows these on the road, after the Deep is closed. They were won here.
    world::prizes(&mut panel, d, m);
    world::learned(&mut panel, d, m);
    let mut crew = Vec::new();
    for merc in m.squad.iter().filter_map(|id| d.session.find_merc(*id)) {
        let mut r = crew_row(merc, now);
        let gained = result
            .merc_level_ups
            .iter()
            .find(|(id, _)| *id == merc.id)
            .map(|&(_, levels)| levels)
            .unwrap_or_default();
        let (badge, tint) = if result.lost_mercs.contains(&merc.id) {
            ("Lost".into(), RED)
        } else if result.injured_mercs.contains(&merc.id) {
            if matches!(merc.status, MercStatus::Injured { .. }) {
                ("Injured".into(), GOLD)
            } else {
                ("Recovered".into(), MINT)
            }
        } else if gained > 0 {
            (
                format!("Lv {} → {}", merc.level.saturating_sub(gained), merc.level),
                MINT,
            )
        } else {
            ("Returned".into(), IVORY)
        };
        r["badge"] = json!(badge);
        r["color"] = json!(tint);
        r["gained"] = json!(gained);
        r["wait"] = json!(match merc.status {
            MercStatus::Injured { recover_at } => format_countdown((recover_at - now).as_secs()),
            _ => String::new(),
        });
        r["sub"] = json!(format!(
            "{}  ·  Lv {}  ·  {} power",
            merc.archetype.display_name(),
            merc.level,
            merc.effective_power(),
        ));
        // Mirror src/ui/deep_results.rs, including the report's display cutoff.
        // This is the original progress readout, never a cap on real progression.
        if !result.lost_mercs.contains(&merc.id) && merc.level < 20 {
            let needed = Mercenary::missions_to_next_level(merc.level);
            if let Some(progress) = merc.missions_completed.checked_rem(needed) {
                r["fill"] = json!(progress as f64 / needed as f64);
                r["progressLabel"] = json!(format!("{progress}/{needed} to Lv {}", merc.level + 1));
            }
        }
        crew.push(r);
    }
    panel["rows"] = json!(crew);
    // The whole company now. Whoever was lost on this trip stands above, and what
    // became of the next squad is on the next page.
    let read = |m: &&Mercenary| {
        let mut unread = d.session.pending_results.iter().skip(1);
        !unread.any(|out| out.squad.contains(&m.id))
    };
    let count = |is: fn(&MercStatus) -> bool| {
        let all = d.session.roster.values().filter(read);
        all.filter(|m| is(&m.status)).count()
    };
    let hurt = count(|status| matches!(status, MercStatus::Injured { .. }));
    let ready = count(|status| matches!(status, MercStatus::Available));
    panel["holds"] = json!(world::holds(d, m));
    panel["tip"] = json!(format!(
        "{} marks on hand  ·  {} ready{}",
        d.session.warband_marks,
        ready,
        match hurt {
            0 => String::new(),
            _ => format!("  ·  {hurt} hurt"),
        }
    ));
    Some(panel)
}

fn event(d: &DeepState, ui: &DeepUiState, now: UtcTime) -> Option<Value> {
    let id = ui.event_mission_id?;
    let m = d.session.active_missions.iter().find(|m| m.id == id)?;
    let event = m.events.iter().find(|e| !e.is_resolved())?;
    let (remaining, fill, urgency, tint) = countdown(event, now);
    let mut panel = card(deployed(m, now));
    panel["kind"] = json!("Event");
    panel["name"] = json!(event.title);
    panel["sub"] = json!(format!(
        "{}  ·  Layer {}  ·  {}% complete",
        mission_type_label(m.mission_type),
        m.layer,
        (m.progress(now) * 100.) as u32,
    ));
    panel["timer"] = json!(format!(
        "Respond in {:02}:{:02}",
        remaining / 60,
        remaining % 60
    ));
    panel["body"] = json!(event.description);
    panel["selected"] = json!(ui.event_choice_index);
    panel["fill"] = json!(fill);
    panel["remaining"] = json!(remaining);
    panel["color"] = json!(rgb(tint));
    panel["badge"] = json!(urgency);
    let squad: Vec<_> = m
        .squad
        .iter()
        .filter_map(|id| d.session.find_merc(*id))
        .collect();
    panel["squad"] = json!(squad.iter().map(|m| crew_row(m, now)).collect::<Vec<_>>());
    // The original handler accepts only event.choices. Its automatic fallback
    // is a timer outcome, not an extra selectable item at choices.len().
    let rows: Vec<_> = event
        .choices
        .iter()
        .enumerate()
        .map(|(i, c)| {
            let role = c
                .required_archetype
                .map(MercArchetype::display_name)
                .unwrap_or_default();
            let missing = c
                .required_archetype
                .is_some_and(|a| !squad.iter().any(|m| m.archetype == a));
            let badge = if missing {
                "Missing role"
            } else if c.is_risky {
                "Risk"
            } else {
                "Safe"
            };
            let tint = if missing {
                MUTED
            } else if c.is_risky {
                GOLD
            } else {
                MINT
            };
            let effect = consequence(c);
            let description = if role.is_empty() {
                effect.trim_start_matches(" — ").to_owned()
            } else {
                format!("{role}{effect}")
            };
            let mut r = row(&c.label, description, badge, tint);
            r["id"] = json!(i + 1);
            r["kind"] = json!("Choice");
            r["archetype"] = json!(role);
            r["automatic"] = json!(event.auto_resolve_choice == i);
            r
        })
        .collect();
    panel["rows"] = json!(rows);
    Some(panel)
}

fn help(d: &DeepState, ui: &DeepUiState) -> Value {
    let mut h = card(row(ui.view.tab_label(), "The Deep", "Field guide", COOL));
    h["kind"] = json!("Help");
    h["tip"] =
        json!("1 to 5 open the guide of another page. Everything else waits until it is closed.");
    match ui.view {
        DeepView::Infrastructure => {
            h["body"]=json!("Recon and expeditions raise familiarity. A breakthrough breaks the seal and opens the next layer. A building stays for good, but squads only work on the three deepest layers.");
            for &infra in Infrastructure::ALL {
                let effect = texts::building_effect(infra);
                line(&mut h, infra.display_name(), effect, MINT);
            }
            for level in [
                FamiliarityLevel::Unknown,
                FamiliarityLevel::Mapped,
                FamiliarityLevel::Familiar,
                FamiliarityLevel::Mastered,
            ] {
                line(
                    &mut h,
                    level.display_name(),
                    texts::familiarity_effect(level),
                    COOL,
                );
            }
        }
        DeepView::Active | DeepView::EventResponse => {
            h["body"]=json!("Squads bring marks. Marks pay for orders, recruits, promotions and the guild rank. A squad that is back waits until you read its report.");
            for n in GuildRank::MIN.0..=GuildRank::MAX.0 {
                let rank = GuildRank(n);
                let slots =
                    deep::effective_concurrent_missions(rank, d.persistent.deepest_layer_reached);
                line(
                    &mut h,
                    rank.display_name(),
                    format!(
                        "{} people · {slots} {}",
                        rank.max_roster(),
                        if slots == 1 { "squad" } else { "squads" }
                    ),
                    if rank == d.persistent.guild_rank {
                        GOLD
                    } else {
                        IVORY
                    },
                );
            }
        }
        DeepView::NewMission => {
            h["body"]=json!("Pick an order and choose up to five people. Power targets are recommendations. Time and marks reflect the suggested squad until you choose your own.");
            for mt in [
                MissionType::SupplyRun,
                MissionType::Recon,
                MissionType::Expedition,
                MissionType::Breakthrough,
                MissionType::Construction(Infrastructure::Outpost),
            ] {
                line(
                    &mut h,
                    mt.display_name(),
                    purpose(mt),
                    rgb(risk_color(mt.risk_tier())),
                );
            }
        }
        DeepView::Roster => {
            h["body"]=json!(format!("Power sets the chance of success. Resilience {}. Only the highest expertise in the squad adds marks.", texts::resilience_note()));
            for &class in MercArchetype::ALL {
                line(
                    &mut h,
                    class.display_name(),
                    texts::class_effect(class),
                    MINT,
                );
            }
            for from in [
                MercQuality::Common,
                MercQuality::Uncommon,
                MercQuality::Rare,
            ] {
                if let Some(to) = from.next() {
                    line(
                        &mut h,
                        quality_display_name(to),
                        format!(
                            "{} missions · rank {}",
                            deep::promotion_missions_required(from),
                            deep::promotion_guild_rank_required(to)
                        ),
                        rgb(quality_display_color(to)),
                    );
                }
            }
        }
        DeepView::Recruit => {
            h["body"]=json!("Recruits cost marks. A higher guild rank brings better ones, and more beds. Each is compared with your best of the same class, as if both were at level 1.");
            for q in [
                MercQuality::Common,
                MercQuality::Uncommon,
                MercQuality::Rare,
                MercQuality::Elite,
            ] {
                let (min, max) = q.cost_range();
                line(
                    &mut h,
                    quality_display_name(q),
                    format!("{min}–{max} marks"),
                    rgb(quality_display_color(q)),
                );
            }
        }
    }
    h
}

/// What an order is for. Two of Quest's lines do not fit these screens.
fn purpose(mt: MissionType) -> &'static str {
    match mt {
        // Quest praises it for cleared ground, also where nothing is cleared.
        MissionType::SupplyRun => "Steady marks. A cache and a good map of the layer raise them.",
        // The screens say a layer is sealed, not that it is the frontier.
        MissionType::Breakthrough => "Breaks the seal and opens the next layer.",
        _ => texts::mission_hint(mt),
    }
}

fn hints(mode: &str, dialog: &Value) -> Vec<Value> {
    let modal = dialog["kind"].as_str().unwrap_or_default();
    // Only the first three responses have number shortcuts in deep_input.
    // The Gateway can offer a single action, the Void Warden as many as six.
    let responses = dialog["rows"].as_array().map_or(0, Vec::len);
    let input: &[(&str, &str)] = match modal {
        "Report" => &[("Enter", "Collect")],
        "Promotion" => &[("Enter", "Promote"), ("Esc", "Cancel")],
        "PromotionUnavailable" => &[("Enter", "Dismiss"), ("Esc", "Back to roster")],
        "Event" if responses == 1 => &[("Enter", "Confirm"), ("1", "Quick pick"), ("Esc", "Back")],
        "Event" => &[
            ("Up/Down", "Choose"),
            ("Enter", "Confirm"),
            (if responses == 2 { "1–2" } else { "1–3" }, "Quick pick"),
            ("Esc", "Back"),
        ],
        _ => match mode {
            "Squad" => &[
                ("Arrows", "Person"),
                ("Space", "Toggle"),
                ("Enter", "Launch"),
                ("?", "Help"),
                ("Esc", "Cancel"),
            ],
            "Roster" => &[
                ("Arrows", "Person"),
                ("P", "Promote"),
                ("G", "Rank up"),
                ("?", "Help"),
                ("Esc", "Close"),
            ],
            "Recruit" => &[
                ("Arrows", "Person"),
                ("Enter", "Recruit"),
                ("?", "Help"),
                ("Esc", "Close"),
            ],
            "Active" => &[
                ("Left/Right", "Tab"),
                ("Up/Down", "Select"),
                ("Enter", "Check-in"),
                ("?", "Help"),
                ("Esc", "Close"),
            ],
            "Deploy" => &[
                ("Left/Right", "Tab"),
                ("Up/Down", "Select"),
                ("Enter", "Choose squad"),
                ("?", "Help"),
                ("Esc", "Close"),
            ],
            _ => &[
                ("Left/Right", "Tab"),
                ("Up/Down", "Layer"),
                ("?", "Help"),
                ("Esc", "Close"),
            ],
        },
    };
    input
        .iter()
        .map(|&(key, label)| {
            let label = if modal == "Help" && key == "?" {
                "Close guide"
            } else {
                label
            };
            json!({"key":key,"label":label})
        })
        .collect()
}

/// Quest's own message, in the words of the pages around it.
fn plain(flash: &str) -> String {
    if flash.starts_with("All mission slots are in use") {
        return flash.replacen("All mission slots are in use", "Every squad is out", 1);
    }
    if flash.contains("[Space]") {
        return "Choose somebody first".into();
    }
    flash.replace("Marks", "marks")
}

pub(super) fn view(d: &DeepState, ui: &DeepUiState) -> Option<Value> {
    if !ui.open {
        return None;
    }
    let p = &d.session;
    let persistent = &d.persistent;
    let rank = persistent.guild_rank;
    let (roster_count, max) = company(d, rank);
    let now = UtcTime::now();
    let tab = DeepView::TABS.iter().position(|v| *v == ui.view)?;
    let tabs: Vec<_> = DeepView::TABS
        .iter()
        .map(|&v| {
            let count = match v {
                DeepView::Active => p.active_missions.len() + p.pending_results.len(),
                DeepView::Infrastructure => persistent.layers.len(),
                DeepView::NewMission => p.available_missions.len(),
                DeepView::Roster => roster_count,
                DeepView::Recruit => p.recruit_pool.candidates.len(),
                DeepView::EventResponse => 0,
            };
            json!({"name":v.tab_label(),"count":count})
        })
        .collect();
    let mode = if ui.staging_mission_index.is_some() {
        "Squad"
    } else {
        ui.view.tab_label()
    };
    let aim = world::aim(d, now);
    let plans = world::plans(d, &aim);
    let (rows, detail) = match ui.view {
        DeepView::Infrastructure => layers(d, ui),
        DeepView::NewMission => deploy(d, ui, now, &plans),
        DeepView::Active => active(d, ui, now),
        DeepView::Roster | DeepView::Recruit => people(d, ui, now, ui.view == DeepView::Recruit),
        DeepView::EventResponse => return None,
    };
    // Same visual precedence as render_deep_overlay. Unrecognized states
    // return None so the original renderer can still present the decision.
    // A mission can end while its check-in is open. Quest draws nothing then, and
    // its next key only closes the question that nobody sees any more.
    let asked = ui.event_modal_open.then(|| event(d, ui, now)).flatten();
    let lapsed = p.pending_results.is_empty() && ui.event_modal_open && asked.is_none();
    let modal = if let Some(pending) = p.pending_results.first() {
        report(d, pending, now)?
    } else if let Some(question) = asked {
        question
    } else if ui.promotion_pending {
        // Quest routes every key to the pending promotion, including help.
        promotion_panel(d, ui.selected_index, now)
    } else if ui.show_help {
        help(d, ui)
    } else {
        Value::Null
    };
    let gate = rank
        .next()
        .and_then(|next| next.required_breakthrough_layer());
    let hints = hints(mode, &modal);
    let mut built = std::collections::BTreeMap::new();
    let history: Vec<_> = p
        .warband_log
        .iter()
        .rev()
        .take(5)
        .map(|e| {
            let (label, color) = outcome(&e.outcome);
            let seal = [MissionType::Breakthrough, MissionType::GatewayExpedition];
            let seal = seal.iter().any(|t| t.display_name() == e.mission_name);
            // A seal that holds is what matters there, not the marks.
            let badge = match e.outcome {
                MissionOutcome::Success => format!("+{} marks", e.marks_earned),
                _ if seal => "Held".into(),
                MissionOutcome::Failure => "Failed".into(),
                MissionOutcome::PartialSuccess => format!("Partly, +{}", e.marks_earned),
            };
            // Quest's log only says that something was built. The layer remembers what.
            let work = (e.mission_name
                == MissionType::Construction(Infrastructure::Bridge).display_name())
            .then(|| {
                let nth = built.entry(e.layer).or_insert(0_usize);
                *nth += 1;
                let stands = &d.persistent.layer_record(e.layer)?.infrastructure;
                stands.iter().rev().nth(*nth - 1)
            })
            .flatten()
            .map(|infra| infra.display_name());
            let mut r = row(work.unwrap_or(&e.mission_name), label, badge, color);
            place(&mut r, e.layer);
            r
        })
        .collect();
    Some(json!({
        "mode":mode,"tab":tab,"selected":ui.selected_index,"tabs":tabs,
        "guild":rank.display_name(),"rank":rank.0,"guildCost":deep::guild_upgrade_cost(rank).unwrap_or(0),
        "guildGate":gate.unwrap_or(0),"guildGateMet":gate.is_none_or(|l|persistent.layer_record(l).is_some_and(|r|r.cleared)),
        "marks":p.warband_marks,"frontier":persistent.frontier_layer(),"deepest":persistent.deepest_layer_reached,
        "active":p.active_mission_count(),"capacity":deep::effective_concurrent_missions(rank,persistent.deepest_layer_reached),
        "ready":p.available_merc_count(),"rosterCount":roster_count,"rosterMax":max,
        "injured":p.roster.values().filter(|m|matches!(m.status,MercStatus::Injured{..})).count(),
        "reports":p.pending_results.len(),"events":p.active_missions.iter().filter(|m|m.has_pending_event()).count(),
        "history":history,"flash":ui.flash_message.as_deref().map(plain).unwrap_or_default(),"rows":rows,"detail":detail,"modal":modal,"lapsed":lapsed,"hints":hints,
        "world":world::world(d, ui, now, aim, &plans),
    }))
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::Session;
    use quest::{fixtures, input::GameOverlay};
    use rand::{rngs::StdRng, SeedableRng};
    use std::{collections::BTreeMap, fs, path::Path};

    fn capture(
        s: &mut Session,
        pages: &mut BTreeMap<String, Value>,
        key: &str,
        mode: &str,
    ) -> Value {
        s.render(Vec::new());
        let frame: Value = serde_json::from_slice(s.frame.as_bytes()).unwrap();
        let panel = frame["panel"]["deep"].clone();
        assert_eq!(panel["mode"], mode, "{key}");
        assert!(panel["hints"].as_array().is_some_and(|r| !r.is_empty()));
        assert!(pages.insert(key.to_string(), frame).is_none());
        panel
    }

    fn check_in_sizes(frames: &mut BTreeMap<String, Value>, company: &DeepState, now: UtcTime) {
        let mut rng = StdRng::seed_from_u64(140);
        for (kind, count, label, quick) in [
            (
                MissionType::GatewayExpedition,
                1,
                "FixtureEventGateway",
                "1",
            ),
            (
                MissionType::GatewayExpedition,
                2,
                "FixtureEventDescent",
                "1–2",
            ),
            (MissionType::Breakthrough, 6, "FixtureEventWarden", "1–3"),
        ] {
            let mut s = Session::new();
            s.deep = company.clone();
            let m = &mut s.deep.session.active_missions[0];
            m.mission_type = kind;
            m.layer = deep::GATEWAY_LAYER;
            m.status = deep::MissionStatus::Active;
            m.events = deep::generate_mission_events(kind, m.layer, MercArchetype::ALL, &mut rng);
            let index = m
                .events
                .iter()
                .position(|e| e.choices.len() == count)
                .unwrap();
            let step = deep::event_trigger_points(kind, LayerTier::from_layer(m.layer))[index];
            m.started_at = now - SignedDuration::from_secs((step * 36000.) as i64 + 60);
            m.ends_at = m.started_at + SignedDuration::from_hours(10);
            for e in &mut m.events[..index] {
                e.resolved_choice = Some(0);
            }
            m.pending_event_index = index;
            deep::tick_mission_events(m, MercArchetype::ALL, now, &mut rng);
            assert!(m.has_pending_event());
            s.input("Text:d");
            s.input("Right");
            s.input("Enter");
            // The non-existent fourth hotkey and out-of-range 2/3 are ignored.
            s.input(if count == 1 {
                "Text:2"
            } else if count == 2 {
                "Text:3"
            } else {
                "Text:4"
            });
            for _ in 1..count {
                s.input("Down");
            }
            let panel = capture(&mut s, frames, label, "Active");
            assert_eq!(panel["modal"]["selected"], count - 1);
            let keys = panel["hints"].as_array().unwrap();
            assert!(keys
                .iter()
                .any(|v| v["key"] == quick && v["label"] == "Quick pick"));
            assert_eq!(keys.iter().any(|v| v["key"] == "Up/Down"), count > 1);
            s.input("Enter");
            assert_eq!(
                s.deep.session.active_missions[0].events[index].resolved_choice,
                Some(count - 1)
            );
        }
    }

    // A separate low-level company covers the original report meter and
    // guide interactions that an experienced late-game roster cannot show.
    fn field_guide_cases(frames: &mut BTreeMap<String, Value>) {
        let mut s = Session::new();
        let now = UtcTime::now();
        let mut rng = StdRng::seed_from_u64(135);
        s.deep = fixtures::deep_state_active(now);
        let persistent = &mut s.deep.persistent;
        let p = &mut s.deep.session;
        persistent.guild_rank = GuildRank(3);
        p.warband_marks = 1200;
        let mission = &mut p.active_missions[0];
        mission.layer = 1;
        mission.mission_type = MissionType::Recon;
        for (i, &class) in MercArchetype::ALL.iter().enumerate() {
            let id = persistent.next_merc_id();
            let mut merc = deep::generate_mercenary(id, class, MercQuality::Common, &mut rng);
            merc.missions_completed = deep::promotion_missions_required(merc.quality) + i as u32;
            merc.status = MercStatus::OnMission(mission.id);
            mission.squad.push(id);
            p.roster.insert(id, merc);
        }
        mission.events = deep::generate_mission_events(
            mission.mission_type,
            mission.layer,
            MercArchetype::ALL,
            &mut rng,
        );
        deep::tick_mission_events(mission, MercArchetype::ALL, now, &mut rng);
        assert!(mission.has_pending_event());
        s.input("Text:d");
        s.input("Right");
        s.input("Enter");
        let event = capture(&mut s, frames, "FixtureEventParty", "Active");
        let notice = &event["modal"];
        assert_eq!(notice["kind"], "Event");
        assert!(notice["sub"]
            .as_str()
            .unwrap()
            .contains("Layer 1  ·  60% complete"));
        assert!(notice["timer"].as_str().unwrap().starts_with("Respond in "));
        let team = notice["squad"].as_array().unwrap();
        assert_eq!(team.len(), MercArchetype::ALL.len());
        for (member, role) in team.iter().zip(MercArchetype::ALL) {
            assert_eq!(member["archetype"], role.display_name());
            assert!(!member["name"].as_str().unwrap().is_empty());
        }
        check_in_sizes(frames, &s.deep, now);
        s.input("Text:1");
        let p = &mut s.deep.session;
        let mut completed = p.active_missions.pop().unwrap();
        let end = completed.ends_at;
        deep::missions::resolve_mission(&mut completed, p, &mut s.deep.persistent, end, &mut rng);
        p.pending_results.push(completed);
        let balance = p.warband_marks;
        let report = capture(&mut s, frames, "FixtureReportAdvance", "Active");
        let notice = &report["modal"];
        assert_eq!(notice["kind"], "Report");
        assert!(notice["tip"]
            .as_str()
            .unwrap()
            .starts_with(&balance.to_string()));
        assert!(!notice["stats"]
            .as_array()
            .unwrap()
            .iter()
            .any(|v| v["label"] == "XP"));
        let party = notice["rows"].as_array().unwrap();
        assert!(party.iter().any(|v| v["gained"] == 1));
        for row in party {
            let merc = s
                .deep
                .session
                .find_merc(row["id"].as_u64().unwrap())
                .unwrap();
            let target = Mercenary::missions_to_next_level(merc.level);
            let progress = merc.missions_completed % target;
            assert_eq!(row["fill"], progress as f64 / target as f64);
            assert_eq!(
                row["progressLabel"],
                format!("{progress}/{target} to Lv {}", merc.level + 1)
            );
        }
        s.input("Enter");
        assert!(s.deep.session.pending_results.is_empty());
        assert_eq!(s.deep.session.warband_marks, balance);
        s.deep.session.available_missions =
            deep::generate_mission_pool(&s.deep.persistent, &[], &mut rng);
        s.input("Right");
        let orders = capture(&mut s, frames, "FixtureOrders", "Deploy");
        let first = &s.deep.session.available_missions[0];
        assert_eq!(
            orders["rows"][0]["duration"],
            orders["world"]["orders"][0]["duration"]
        );
        assert_eq!(
            orders["rows"][0]["minimum"],
            if deep::can_fail(first.mission_type) {
                first.min_squad_power
            } else {
                0
            }
        );
        s.input("Enter");
        s.input("Text:?");
        s.input("Enter");
        let empty = capture(&mut s, frames, "FixtureGuideEmpty", "Squad");
        assert!(!empty["flash"].as_str().unwrap().is_empty());
        s.input("SpaceBar");
        let staged = capture(&mut s, frames, "FixtureGuideSquad", "Squad");
        assert_eq!(staged["modal"]["kind"], "Help");
        assert_eq!(staged["detail"]["rows"].as_array().unwrap().len(), 1);
        assert!(staged["hints"]
            .as_array()
            .unwrap()
            .iter()
            .any(|v| v["label"] == "Launch"));
        s.input("Escape");
        s.input("Right");
        s.input("Text:?");
        s.input("Text:p");
        let decision = capture(&mut s, frames, "FixtureGuidePromotion", "Roster");
        assert_eq!(decision["modal"]["kind"], "Promotion");
        assert_eq!(decision["hints"][0]["key"], "Enter");
        s.input("Escape");
        assert_eq!(s.panel()["deep"]["modal"]["kind"], "Help");
        assert_eq!(s.deep.session.warband_marks, balance);
        s.deep.session.recruit_pool = deep::generate_recruit_pool(
            s.deep.persistent.guild_rank,
            || s.deep.persistent.next_merc_id(),
            &mut rng,
        );
        s.input("Right");
        s.input("Text:?");
        let recruit = capture(&mut s, frames, "FixtureGuideRecruit", "Recruit");
        let fee = s.deep.session.recruit_pool.recruit_costs[0];
        assert_eq!(recruit["rows"][0]["cost"], fee);
        let keys = recruit["hints"].as_array().unwrap();
        assert!(keys
            .iter()
            .any(|v| v["key"] == "Enter" && v["label"] == "Recruit"));
        assert!(keys
            .iter()
            .any(|v| v["key"] == "?" && v["label"] == "Close guide"));
        s.input("Enter");
        assert_eq!(s.deep.session.warband_marks, balance - fee);
        assert_eq!(s.panel()["deep"]["modal"]["kind"], "Help");
    }

    #[test]
    fn native_panel_tracks_quest_event_selection_and_role_order() {
        let mut s = Session::new();
        assert!(s.panel()["deep"].is_null());
        let now = UtcTime::now();
        let mut rng = StdRng::seed_from_u64(51);
        let mut company = fixtures::deep_state_active(now);
        let p = &mut company.persistent;
        let mut mercs = deep::generate_starter_roster(p.guild_rank, || p.next_merc_id(), &mut rng);
        deep::injure_merc(&mut mercs[0], deep::InjurySeverity::Moderate, now, &mut rng);
        let hurt = mercs[0].id;
        for merc in mercs {
            company.session.roster.insert(merc.id, merc);
        }
        company.session.recruit_pool =
            deep::generate_recruit_pool(p.guild_rank, || p.next_merc_id(), &mut rng);
        // This is a projection fixture, separate from the real Ascent route.
        // A scheduled event comes from Quest's own event pool and trigger clock.
        let mission = &mut company.session.active_missions[0];
        mission.events =
            deep::generate_mission_events(mission.mission_type, mission.layer, &[], &mut rng);
        deep::tick_mission_events(mission, &[], now, &mut rng);
        assert!(mission.has_pending_event());
        let choices = mission.events[0].choices.len();
        let title = mission.events[0].title.clone();
        s.deep = company;
        let mut frames = BTreeMap::new();
        s.input("Text:d");
        s.input("Right");
        let task = capture(&mut s, &mut frames, "FixtureActive", "Active");
        assert_eq!(task["rows"][0]["event"], true);
        s.input("Enter");
        let event = capture(&mut s, &mut frames, "FixtureEvent", "Active");
        let modal = &event["modal"];
        assert_eq!(modal["kind"], "Event");
        assert_eq!(modal["name"], title);
        assert_eq!(modal["rows"].as_array().unwrap().len(), choices);
        assert!(modal["remaining"].as_u64().unwrap() > 0);
        s.input("Down");
        let cursor = s.panel()["deep"]["modal"]["selected"].as_u64().unwrap();
        assert_eq!(cursor as usize, 1.min(choices - 1));
        s.input("Escape");
        assert!(s.panel()["deep"]["modal"].is_null());
        assert!(s.deep.session.active_missions[0].has_pending_event());
        s.input("Enter");
        s.input("Text:1");
        assert!(s.panel()["deep"]["modal"].is_null());
        assert_eq!(
            s.deep.session.active_missions[0].events[0].resolved_choice,
            Some(0)
        );
        s.input("Text:?");
        capture(&mut s, &mut frames, "FixtureActiveHelp", "Active");
        s.input("Right");
        s.input("Text:?");
        capture(&mut s, &mut frames, "FixtureDeployHelp", "Deploy");
        s.input("Right");
        let ids: Vec<_> = roster(&s.deep).map(|m| m.id).collect();
        let index = ids.iter().position(|id| *id == hurt).unwrap();
        for _ in 0..index {
            s.input("Down");
        }
        let crew = capture(&mut s, &mut frames, "FixtureInjury", "Roster");
        assert_eq!(crew["detail"]["id"], hurt);
        assert_eq!(crew["injured"], 1);
        for (i, id) in ids.into_iter().enumerate() {
            assert_eq!(crew["rows"][i]["id"], id);
        }
        s.input("Text:?");
        capture(&mut s, &mut frames, "FixtureRosterHelp", "Roster");
        s.input("Right");
        // This pool was refreshed at the system clock. Accelerated campaign
        // pools retain their own simulated refresh time when inspected.
        capture(&mut s, &mut frames, "FixtureRecruit", "Recruit");
        s.input("Text:?");
        capture(&mut s, &mut frames, "FixtureRecruitHelp", "Recruit");
        s.input("Right");
        s.input("Escape");
        assert!(matches!(s.ui.overlay, GameOverlay::None));
        assert!(s.panel()["deep"].is_null());

        field_guide_cases(&mut frames);
        if std::env::var("QUEST_CAPTURE_FIXTURES").as_deref() == Ok("1") {
            let dir = Path::new("../Saved/ArtReview");
            fs::create_dir_all(dir).unwrap();
            for (index, ready, label) in [
                (2, true, "FixturePromotionEmpty"),
                (1, false, "FixturePromotionBlocked"),
                (1, true, "FixturePromotionChanged"),
            ] {
                let mut run = interrupted_promotion(index, ready);
                capture(&mut run, &mut frames, label, "Roster");
            }
            // The optional, independently played recordings are never required
            // by the ordinary test suite and never loaded as character saves.
            if let Ok(raw) = fs::read(dir.join("LatePanels.json")) {
                let late: BTreeMap<String, Value> = serde_json::from_slice(&raw).unwrap();
                frames.extend(
                    late.into_iter()
                        .filter(|(_, v)| v["panel"]["deep"].is_object()),
                );
            }
            eprintln!(
                "Deep.json captures: {}",
                frames.keys().cloned().collect::<Vec<_>>().join(", ")
            );
            fs::write(dir.join("Deep.json"), serde_json::to_vec(&frames).unwrap()).unwrap();
        }
    }

    // Resolve an expedition while a later mercenary has a promotion open.
    // Use the live map order and Quest's casualty roll, never a fabricated
    // selection, promotion flag or mission result.
    fn interrupted_promotion(index: usize, last_ready: bool) -> Session {
        let mut s = Session::new();
        s.deep = fixtures::deep_state_active(UtcTime::now());
        s.deep.persistent.guild_rank = GuildRank(3);
        let p = &mut s.deep.session;
        p.warband_marks = 1200;
        let mut rng = StdRng::seed_from_u64(51);
        for id in 1..=3 {
            let merc =
                deep::generate_mercenary(id, MercArchetype::Scout, MercQuality::Common, &mut rng);
            p.roster.insert(id, merc);
        }
        let mission = &mut p.active_missions[0];
        mission.mission_type = MissionType::Breakthrough;
        for (i, merc) in p.roster.values_mut().enumerate() {
            if i == 0 {
                mission.squad.push(merc.id);
                merc.status = MercStatus::OnMission(mission.id);
            } else if i == 1 || last_ready {
                merc.missions_completed = deep::promotion_missions_required(merc.quality);
            }
        }
        for key in ["Text:d", "Right", "Right", "Right"] {
            s.input(key);
        }
        for _ in 0..index {
            s.input("Down");
        }
        s.input("Text:p");
        assert_eq!(s.panel()["deep"]["modal"]["kind"], "Promotion");

        for _ in 0..128 {
            let mut company = s.deep.clone();
            let p = &mut company.session;
            let mut m = p.active_missions.pop().unwrap();
            let end = m.ends_at;
            deep::missions::resolve_mission(&mut m, p, &mut company.persistent, end, &mut rng);
            if !m.result.as_ref().unwrap().lost_mercs.is_empty() {
                p.pending_results.push(m);
                s.deep = company;
                assert_eq!(s.panel()["deep"]["modal"]["kind"], "Report");
                s.input("Enter");
                assert_eq!(s.deep.session.roster.len(), 2);
                return s;
            }
        }
        panic!("Could not resolve a casualty in the first roster slot");
    }

    #[test]
    fn interrupted_promotion_follows_the_current_roster_without_changing_input() {
        for key in ["Enter", "Escape", "Tab", "Left", "Right", "Text:?"] {
            let mut s = interrupted_promotion(2, true);
            let marks = s.deep.session.warband_marks;
            let panel = &s.panel()["deep"];
            assert_eq!(panel["selected"], 2);
            assert_eq!(panel["modal"]["kind"], "PromotionUnavailable");
            assert_eq!(panel["hints"][0]["label"], "Dismiss");
            assert_eq!(panel["detail"]["name"], "Roster changed");
            s.input(key);
            assert_eq!(s.deep.session.warband_marks, marks);
            assert_eq!(s.panel()["deep"]["mode"], "Roster");
            assert!(s.panel()["deep"]["modal"].is_null());
            s.input("Up");
            assert_eq!(s.panel()["deep"]["selected"], 1);
        }

        for eligible in [false, true] {
            let mut s = interrupted_promotion(1, eligible);
            let marks = s.deep.session.warband_marks;
            let modal = &s.panel()["deep"]["modal"];
            let merc = roster(&s.deep).nth(1).unwrap();
            let id = merc.id;
            if eligible {
                let (quality, fee) =
                    deep::can_promote(merc, s.deep.persistent.guild_rank, marks).unwrap();
                assert_eq!(modal["kind"], "Promotion");
                assert_eq!(modal["id"], id);
                assert!(modal["body"].as_str().unwrap().contains(&fee.to_string()));
                s.input("Enter");
                assert_eq!(s.deep.session.roster[&id].quality, quality);
                assert_eq!(s.deep.session.warband_marks, marks - fee);
            } else {
                assert_eq!(modal["kind"], "PromotionUnavailable");
                assert_eq!(modal["name"], merc.name);
                assert!(modal["body"].as_str().unwrap().contains("missions"));
                s.input("Enter");
                assert_eq!(s.deep.session.warband_marks, marks);
                assert!(s.panel()["deep"]["flash"]
                    .as_str()
                    .unwrap()
                    .contains("missions"));
            }
            assert!(s.panel()["deep"]["modal"].is_null());
        }
    }

    #[test]
    fn empty_lists_and_lost_mercs_keep_valid_navigation() {
        let mut s = Session::new();
        s.deep = fixtures::deep_state_active(UtcTime::now());
        s.deep.session.active_missions.clear();
        let mut rng = StdRng::seed_from_u64(82);
        let mut lost =
            deep::generate_mercenary(1, MercArchetype::Scout, MercQuality::Common, &mut rng);
        deep::mark_merc_lost(&mut lost);
        s.deep.session.roster.insert(lost.id, lost);
        s.input("Text:d");
        for mode in ["Active", "Deploy", "Roster", "Recruit"] {
            s.input("Right");
            s.input("Down");
            let panel = s.panel();
            let view = &panel["deep"];
            assert_eq!(view["mode"], mode);
            assert_eq!(view["rows"], json!([]));
            assert_eq!(view["selected"], 0);
            assert_eq!(view["rosterCount"], 0);
            assert!(!view["detail"]["name"].as_str().unwrap().is_empty());
        }
    }

    #[test]
    fn non_deep_modals_still_take_priority() {
        let mut s = Session::new();
        s.deep = fixtures::deep_state_active(UtcTime::now());
        s.input("Text:d");
        assert_eq!(s.panel()["deep"]["mode"], "Layers");
        s.ui.overlay = GameOverlay::AchievementUnlocked {
            achievements: vec![quest::AchievementId::FirstMissionComplete],
        };
        assert!(s.panel()["deep"].is_null());
        s.input("Enter");
        assert_eq!(s.panel()["deep"]["mode"], "Layers");
    }
}

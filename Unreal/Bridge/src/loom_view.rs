//! Read Quest's already refreshed Loom graph after rendering the original
//! overlay. This projection never ticks production, refreshes layout, moves
//! the cursor or handles keys. Unsupported overlays keep the terminal runs.
use quest::{
    loom::{
        self,
        graph::{LoomGraph, LoomGraphNode},
        logic,
        recipes::all_recipes,
        types::BuildState,
        BuildStep, LoomNodeRef, LoomState, LoomUiState, Resource, WovenPattern,
    },
    ratatui::{
        layout::{Constraint, Layout, Rect},
        style::Color,
    },
    ui::loom_graph::{format_duration, format_pattern_status},
};
use serde_json::{json, Value};
use std::collections::HashMap;

include!(concat!(env!("OUT_DIR"), "/loom_ui.rs"));

const GOLD: u32 = 0xffc83c;
const GREEN: u32 = 0x64c878;
const RED: u32 = 0xdc6060;
const PALE: u32 = 0xe0d9c5;

fn rgb(color: Color) -> u32 {
    match color {
        Color::Rgb(r, g, b) => u32::from_be_bytes([0, r, g, b]),
        _ => PALE,
    }
}

pub(crate) fn resource_label(resource: &Resource) -> &'static str {
    resource_name(resource)
}

fn tint(resource: Resource) -> u32 {
    rgb(resource_color_render(resource))
}

pub(crate) fn rate(loom: &LoomState, resource: Resource) -> f64 {
    loom.rate_trackers
        .get(&resource)
        .map_or(0., |tracker| tracker.rate_per_hour())
}

// Some thresholds and rated outputs are fractional. Round only display
// text. In particular, 62.499... must not read as meeting a 62.5 target.
pub(crate) fn quantity(value: f64) -> String {
    let mut text = format!("{value:.2}");
    text.truncate(text.trim_end_matches('0').trim_end_matches('.').len());
    text
}

pub(crate) fn reading(current: f64, required: f64) -> String {
    // Only rate comparisons have a tolerance. Purchases need the exact amount.
    let measured = if current < required && loom::rate_is_met(current, required) {
        required
    } else {
        current
    };
    buffer_reading(measured, required)
}

fn buffer_reading(current: f64, required: f64) -> String {
    let value = quantity(current);
    let target = quantity(required);
    let prefix = if current < required && value == target {
        "<"
    } else {
        ""
    };
    format!("{prefix}{value} / {target}")
}

pub(crate) fn met(current: f64, req: &loom::PatternRequirement) -> bool {
    req.completed || loom::rate_is_met(current, req.required_rate)
}

// The sink and its detail card share one clock. Quest advances every
// unfinished timer together, or none of them. A rounded percentage is
// never evidence that the pattern is complete.
pub(crate) fn pattern_clock(loom: &LoomState, pattern: &loom::WovenPattern) -> (bool, f64, String) {
    let progress = compute_pattern_progress(pattern);
    if pattern.completed {
        return (false, progress, format_pattern_status(pattern));
    }
    let mut active = true;
    let mut left = 0.0_f64;
    for req in pattern.requirements.iter().filter(|r| !r.completed) {
        active &= met(rate(loom, req.resource), req);
        left = left.max(req.sustain_duration_secs - req.sustained_secs);
    }
    let percent = (progress * 100.).floor().min(99.);
    let state = if active { "" } else { "Paused  ·  " };
    let time = format_duration(left.ceil());
    (
        active,
        progress,
        format!("{state}{percent:.0}%  ·  {time} left"),
    )
}

fn ratio(value: f64, total: f64) -> f64 {
    if total > 0. {
        (value / total).clamp(0., 1.)
    } else {
        0.
    }
}

fn graph_node(loom: &LoomState, key: &LoomGraphNode) -> Option<Value> {
    let p = &loom.persistent;
    let mut data = match *key {
        LoomGraphNode::Extractor(id) => {
            let node = p.nodes.get(id.index())?;
            let output = logic::node_native_resource(id);
            let current = rate(loom, output);
            let (fill, status) = if node.upgrading {
                let total = logic::node_upgrade_duration(node.level);
                (
                    ratio(total - node.upgrade_remaining_secs, total),
                    format_duration(node.upgrade_remaining_secs),
                )
            } else {
                (
                    ratio(node.buffer, node.buffer_capacity),
                    format!("{}/hr", quantity(current)),
                )
            };
            json!({
                "kind":"extractor","name":id.name(),"index":id.index(),
                "resource":resource_name(&output),"resourceId":output as u8,"color":tint(output),
                "level":node.level,"tier":0,"status":status,"fill":fill,"rate":current,
                "buffer":node.buffer,"capacity":node.buffer_capacity,
                "busy":node.upgrading,"stalled":node.stalled,"requirements":[]
            })
        }
        LoomGraphNode::Shuttle(i) => {
            let shuttle = p.shuttles.get(i)?;
            let current = shuttle.output_rate_tracker.rate_per_hour();
            let (fill, status) = if shuttle.under_construction {
                let total = logic::shuttle_construction_secs(shuttle.tier);
                (
                    ratio(total - shuttle.construction_secs_remaining, total),
                    format_duration(shuttle.construction_secs_remaining),
                )
            } else {
                (
                    ratio(shuttle.buffer, shuttle.buffer_capacity),
                    format!("{}/hr", quantity(current)),
                )
            };
            json!({
                "kind":"shuttle","name":resource_name(&shuttle.output),"index":i,
                "resource":resource_name(&shuttle.output),"resourceId":shuttle.output as u8,
                "color":tint(shuttle.output),"level":shuttle.level,"tier":shuttle.tier,
                "fill":fill,"status":status,"rate":current,"buffer":shuttle.buffer,
                "capacity":shuttle.buffer_capacity,"busy":shuttle.under_construction,
                "stalled":shuttle.stalled,"requirements":[]
            })
        }
        LoomGraphNode::PatternSink(i) => {
            let pattern = p.patterns.get(i)?;
            let (sustaining, progress, clock) = pattern_clock(loom, pattern);
            let requirements: Vec<_> = pattern
                .requirements
                .iter()
                .map(|req| {
                    let current = rate(loom, req.resource);
                    let met = met(current, req);
                    let fill = if req.completed {
                        1.
                    } else {
                        ratio(req.sustained_secs, req.sustain_duration_secs)
                    };
                    json!({
                        "resource":resource_name(&req.resource),"resourceId":req.resource as u8,
                        "color":tint(req.resource),"rate":current,"required":req.required_rate,
                        "met":met,"complete":req.completed,"fill":fill,
                        "reading":reading(current, req.required_rate),
                        "sustained":req.sustained_secs,"duration":req.sustain_duration_secs
                    })
                })
                .collect();
            let (resource, resource_id, status) = if pattern.eternal {
                let output = Resource::WovenReality;
                let pr = loom::wr_pr_paid_per_hour(rate(loom, output));
                (
                    resource_name(&output),
                    output as i32,
                    if pr > 0 {
                        format!("{pr} PR/hr")
                    } else {
                        String::new()
                    },
                )
            } else {
                ("", -1, clock)
            };
            json!({
                "kind":"pattern","name":pattern.name,"index":i,"resource":resource,"resourceId":resource_id,
                "color":GOLD,"level":0,"tier":0,"fill":progress,"status":status,
                "sustaining":sustaining,"eternal":pattern.eternal,"busy":false,"stalled":false,
                "requirements":requirements
            })
        }
    };
    data["layer"] = json!(loom::layout::node_layer(key, loom));
    Some(data)
}

#[derive(Default)]
struct Detail {
    mode: &'static str,
    title: String,
    subtitle: String,
    rows: Vec<Value>,
    flavor: String,
    progress: Option<f64>,
    progress_label: String,
    build: Option<Value>,
    can_upgrade: bool,
}

impl Detail {
    fn new(mode: &'static str, title: impl Into<String>, subtitle: impl Into<String>) -> Self {
        Self {
            mode,
            title: title.into(),
            subtitle: subtitle.into(),
            ..Self::default()
        }
    }

    fn row(&mut self, label: impl Into<String>, value: impl Into<String>, color: u32) {
        self.rows
            .push(json!({"label":label.into(),"value":value.into(),"color":color}));
    }

    fn gauge(&mut self, fill: f64, label: String) {
        self.progress = Some(fill);
        self.progress_label = label;
    }
}

fn extractor(loom: &LoomState, id: loom::NodeId) -> Detail {
    let node = &loom.persistent.nodes[id.index()];
    let resource = logic::node_native_resource(id);
    let mut panel = Detail::new(
        "extractor",
        id.name(),
        format!(
            "Level {}   ·   Rated {}/hr",
            node.level,
            quantity(logic::node_effective_rate(loom, node))
        ),
    );
    panel.gauge(
        ratio(node.buffer, node.buffer_capacity),
        format!(
            "{} {}",
            buffer_reading(node.buffer, node.buffer_capacity),
            resource_name(&resource)
        ),
    );
    let source = LoomNodeRef::Extractor(id);
    let consumers: Vec<_> = loom
        .persistent
        .shuttles
        .iter()
        .enumerate()
        .filter(|(_, s)| {
            !s.under_construction
                && (s.sources_a.contains(&source) || s.sources_b.contains(&source))
        })
        .map(|(i, s)| format!("S{i} {}", resource_name(&s.output)))
        .collect();
    panel.row(
        "Consumers",
        if consumers.is_empty() {
            "None".into()
        } else {
            consumers.join(", ")
        },
        PALE,
    );
    if node.upgrading {
        let total = logic::node_upgrade_duration(node.level);
        let progress = ratio(total - node.upgrade_remaining_secs, total);
        panel.row(
            format!("Upgrading to level {}", node.level + 1),
            format!(
                "{} left   ·   {:.0}%",
                format_duration(node.upgrade_remaining_secs),
                100. * progress
            ),
            GOLD,
        );
        panel.row("Production", "Paused during upgrade", RED);
    } else if node.level < logic::MAX_NODE_LEVEL {
        // Use the actual preview and drain. Quest's similarly named
        // node_upgrade_cost helper is not the price of this operation.
        let (drain, affordable, time, rate, next, cap) = upgrade_preview(loom, node);
        panel.can_upgrade = node.unlocked && affordable;
        panel.row(
            format!("Upgrade to level {}", node.level + 1),
            format!(
                "{} {} ({:.0}%)",
                quantity(drain),
                resource_name(&resource),
                100. * ratio(drain, node.buffer_capacity)
            ),
            if affordable { GREEN } else { RED },
        );
        panel.row("Production stops for", time, PALE);
        panel.row(
            "Rated output",
            format!("{} → {}/hr", quantity(rate), quantity(next)),
            tint(resource),
        );
        panel.row(
            "Capacity",
            format!("{:.0} → {cap:.0}", node.buffer_capacity),
            PALE,
        );
        if !affordable {
            panel.row("Buffer", buffer_reading(node.buffer, drain), RED);
        }
    } else {
        panel.row("Upgrade", "Max level", GREEN);
    }
    panel
}

fn shuttle(loom: &LoomState, index: usize, demolish: bool) -> Detail {
    let s = &loom.persistent.shuttles[index];
    let name = resource_name(&s.output);
    if demolish {
        return Detail::new(
            "demolish",
            format!("Demolish S{index} ({name})?"),
            "Press D again to confirm, any other key to cancel.",
        );
    }
    let mut panel = Detail::new(
        "shuttle",
        format!("S{index}  {name}   ·   Tier {}", s.tier),
        format!(
            "{} + {}",
            resource_name(&s.input_a),
            resource_name(&s.input_b)
        ),
    );
    if s.under_construction {
        let total = loom::shuttle_construction_secs(s.tier);
        let remaining = s.construction_secs_remaining;
        panel.gauge(
            ratio(total - remaining, total),
            format!("{} remaining", format_duration(remaining)),
        );
        panel.row("Status", "Under construction", GOLD);
    } else {
        panel.gauge(
            ratio(s.buffer, s.buffer_capacity),
            buffer_reading(s.buffer, s.buffer_capacity),
        );
        panel.row(
            "Output",
            format!("{}/hr", quantity(s.output_rate_tracker.rate_per_hour())),
            GREEN,
        );
    }
    panel
}

fn pattern(loom: &LoomState, index: usize, prestige: u64) -> Detail {
    let p = &loom.persistent;
    let pattern = &p.patterns[index];
    if pattern.eternal {
        let (wr, pr, mult, fill, label) = eternal_preview(loom);
        let mut panel = Detail::new(
            "eternal",
            &pattern.name,
            format!("Woven Reality   ·   {}/hr", quantity(wr)),
        );
        panel.flavor = eternal_weave_flavor(prestige).into();
        if pr > 0 {
            panel.row("Conversion", format!("×{mult:.1}   →   {pr} PR/hr"), GOLD);
        } else {
            let days = quest::core::constants::MAX_OFFLINE_SECONDS / 86_400;
            panel.row(
                format!("Up to {days} days of paused time"),
                "Paid when weaving resumes",
                GOLD,
            );
        }
        panel.gauge(fill, label);
        return panel;
    }
    let mut panel = Detail::new(
        "pattern",
        format!(
            "Pattern {} / {}   ·   {}",
            index + 1,
            p.woven_pattern_count(),
            pattern.name
        ),
        loom::discovery::pattern_chapter(pattern.index),
    );
    let (active, progress, label) = pattern_clock(loom, pattern);
    panel.gauge(progress, label);
    panel.flavor = pattern_flavor(pattern).into();
    for requirement in &pattern.requirements {
        let current = rate(loom, requirement.resource);
        let enough = met(current, requirement);
        let status = if requirement.completed {
            "Complete"
        } else if !enough {
            "Below rate"
        } else if active {
            "Sustaining"
        } else {
            "At rate"
        };
        panel.row(
            resource_name(&requirement.resource),
            format!(
                "{} per hour   ·   {status}",
                reading(current, requirement.required_rate)
            ),
            if enough { GREEN } else { RED },
        );
    }
    panel
}

fn source(loom: &LoomState, input: LoomNodeRef) -> Option<(String, u32, Resource)> {
    Some(match input {
        LoomNodeRef::Extractor(id) => (
            id.name().into(),
            loom.persistent.nodes.get(id.index())?.level,
            logic::node_native_resource(id),
        ),
        LoomNodeRef::Shuttle(i) => {
            let s = loom.persistent.shuttles.get(i)?;
            (
                format!("S{i} {}", resource_name(&s.output)),
                s.level,
                s.output,
            )
        }
    })
}

fn source_names(loom: &LoomState, inputs: &[LoomNodeRef]) -> String {
    inputs
        .iter()
        .filter_map(|&s| source(loom, s))
        .map(|(name, level, _)| format!("{name} L{level}"))
        .collect::<Vec<_>>()
        .join(", ")
}

fn recipe_bounds(height: u16, build: &BuildState, cursor: usize) -> std::ops::Range<usize> {
    // Use the rendered terminal's split and scroll window. Two borders on
    // each panel plus one tab line are outside the original recipe list.
    let area = Rect::new(0, 0, 1, height.saturating_sub(2));
    let parts =
        Layout::vertical([Constraint::Percentage(50), Constraint::Percentage(50)]).split(area);
    recipe_window(build, cursor, parts[1].height.saturating_sub(3).into())
}

// build_shuttle charges one matching buffer. Summing all producers
// can overstate what can be spent, and construction sites cannot pay.
fn largest_buffer(loom: &LoomState, resource: Resource) -> f64 {
    let p = &loom.persistent;
    let nodes = p
        .nodes
        .iter()
        .filter(|n| n.unlocked && logic::node_native_resource(n.id) == resource)
        .map(|n| n.buffer);
    let shuttles = p
        .shuttles
        .iter()
        .filter(|s| !s.under_construction && s.output == resource)
        .map(|s| s.buffer);
    nodes.chain(shuttles).fold(0.0_f64, f64::max)
}

// Recheck on Enter as well as on draw. A single buffer must cover
// the cost, even when several suppliers together have enough.
pub(super) fn can_advance(loom: &LoomState, ui: &LoomUiState) -> bool {
    let Some(build) = &ui.build else { return true };
    match &build.step {
        BuildStep::SelectSourcesA { toggle, .. } | BuildStep::SelectSourcesB { toggle, .. } => {
            toggle.iter().any(|&checked| checked)
        }
        BuildStep::Confirm => all_recipes().get(build.recipe_index).is_some_and(|recipe| {
            largest_buffer(loom, recipe.input_a) >= loom::shuttle_build_cost(recipe.tier)
        }),
        // Next can open Quest's explanation of a locked recipe or full Loom.
        BuildStep::SelectRecipe { .. } | BuildStep::Blocked { .. } => true,
    }
}

fn payment(detail: &mut Detail, loom: &LoomState, resource: Resource, cost: f64) {
    let largest = largest_buffer(loom, resource);
    let enough = largest >= cost;
    detail.row(
        "Cost",
        format!("{} {}", quantity(cost), resource_name(&resource)),
        if enough { tint(resource) } else { RED },
    );
    if !enough {
        detail.row("Need one buffer", buffer_reading(largest, cost), RED);
    }
}

fn build_detail(
    loom: &LoomState,
    graph: &LoomGraph,
    build: &BuildState,
    height: u16,
) -> Option<Detail> {
    use BuildStep::*;
    let recipes = all_recipes();
    let indices = |sources: &[LoomNodeRef]| {
        sources
            .iter()
            .filter_map(|s| node_ref_to_index(s, graph))
            .collect::<Vec<_>>()
    };
    let mut menu = json!({
        "tier":build.tier,"tiers":loom::unlocked_tiers(loom),
        "cursor":0,"first":0,"total":0,"items":[],
        "idsA":indices(&build.eligible_sources_a),"idsB":indices(&build.eligible_sources_b),
        "chosenA":indices(&build.selected_sources_a),"chosenB":indices(&build.selected_sources_b)
    });
    if let Blocked { message } = &build.step {
        let mut explanation = message.clone();
        if let Some(recipe) = recipes.get(build.recipe_index) {
            for input in [recipe.input_a, recipe.input_b] {
                explanation = explanation.replace(&format!("{input:?}"), resource_name(&input));
            }
        }
        let mut panel = Detail::new("blocked", "Build blocked", explanation);
        panel.build = Some(menu);
        return Some(panel);
    }
    // Selecting a recipe moves the cursor without committing recipe_index.
    let recipe_index = match build.step {
        SelectRecipe { cursor } => *build.available_recipes.get(cursor)?,
        _ => build.recipe_index,
    };
    let recipe = recipes.get(recipe_index)?;
    let a = resource_name(&recipe.input_a);
    let b = resource_name(&recipe.input_b);
    let output = resource_name(&recipe.output);
    let cost = loom::shuttle_build_cost(recipe.tier);
    let time = format_duration(loom::shuttle_construction_secs(recipe.tier));
    menu["inputA"] = json!(recipe.input_a as u8);
    menu["inputB"] = json!(recipe.input_b as u8);
    menu["output"] = json!(recipe.output as u8);
    menu["recipeIndex"] = json!(recipe_index);
    let mut panel = match &build.step {
        SelectRecipe { cursor } => {
            let mut detail = Detail::new(
                "recipe",
                format!("Tier {}   ·   {output}", recipe.tier),
                format!("{a} + {b}"),
            );
            let window = recipe_bounds(height, build, *cursor);
            menu["cursor"] = json!(cursor);
            menu["first"] = json!(window.start);
            menu["total"] = json!(build.available_recipes.len());
            let mut items = Vec::new();
            for i in window {
                let global = build.available_recipes[i];
                let r = recipes.get(global)?;
                let sa = loom::eligible_sources_for_tier(loom, build.tier, r.input_a);
                let sb = loom::eligible_sources_for_tier(loom, build.tier, r.input_b);
                if i == *cursor {
                    menu["idsA"] = json!(indices(&sa));
                    menu["idsB"] = json!(indices(&sb));
                    for (label, n) in [(a, sa.len()), (b, sb.len())] {
                        let text = match n {
                            0 => "No source".into(),
                            1 => "1 source".into(),
                            n => format!("{n} sources"),
                        };
                        detail.row(label, text, if n > 0 { GREEN } else { RED });
                    }
                }
                items.push(json!({
                    "index":i,"recipeIndex":global,"label":resource_name(&r.output),
                    "value":format!("{} + {}",resource_name(&r.input_a),resource_name(&r.input_b)),
                    "color":tint(r.output),"resourceId":r.output as u8,"inputA":r.input_a as u8,"inputB":r.input_b as u8,
                    "selected":i==*cursor,"enabled":!sa.is_empty()&&!sb.is_empty(),"checked":false,
                    "missingA":sa.is_empty(),"missingB":sb.is_empty()
                }));
            }
            menu["items"] = json!(items);
            payment(&mut detail, loom, recipe.input_a, cost);
            detail.row("Build time", time, PALE);
            if loom.persistent.shuttles.len() >= loom.persistent.max_shuttles() {
                detail.row("At capacity", "Demolish a shuttle first", GOLD);
            }
            detail
        }
        SelectSourcesA { cursor, toggle } | SelectSourcesB { cursor, toggle } => {
            let first = matches!(build.step, SelectSourcesA { .. });
            let (mode, name, eligible) = if first {
                ("sourceA", a, &build.eligible_sources_a)
            } else {
                ("sourceB", b, &build.eligible_sources_b)
            };
            let mut detail = Detail::new(
                mode,
                format!("Choose sources for {name}"),
                format!("{a} + {b} → {output}"),
            );
            let mut items = Vec::new();
            let mut chosen = vec![];
            for (i, &reference) in eligible.iter().enumerate() {
                let (label, level, resource) = source(loom, reference)?;
                let checked = toggle.get(i).copied().unwrap_or(false);
                let id = node_ref_to_index(&reference, graph)?;
                if checked {
                    chosen.push(id);
                }
                items.push(json!({
                    "index":i,"id":id,"label":label,"value":format!("Level {level}"),
                    "resourceId":resource as u8,"color":tint(resource),"selected":*cursor==i,
                    "enabled":true,"checked":checked
                }));
            }
            menu["items"] = json!(items);
            menu["cursor"] = json!(cursor);
            menu["total"] = json!(eligible.len());
            menu[if first { "chosenA" } else { "chosenB" }] = json!(chosen);
            if !first {
                detail.row(
                    a,
                    source_names(loom, &build.selected_sources_a),
                    tint(recipe.input_a),
                );
            }
            if eligible.is_empty() {
                detail.row(name, "No eligible sources", RED);
            }
            detail
        }
        Confirm => {
            let mut detail =
                Detail::new("confirm", format!("Build {output}?"), format!("{a} + {b}"));
            detail.row(
                a,
                source_names(loom, &build.selected_sources_a),
                tint(recipe.input_a),
            );
            detail.row(
                b,
                source_names(loom, &build.selected_sources_b),
                tint(recipe.input_b),
            );
            payment(&mut detail, loom, recipe.input_a, cost);
            detail.row("Build time", time, PALE);
            detail
        }
        Blocked { .. } => unreachable!(),
    };
    panel.build = Some(menu);
    Some(panel)
}

fn hints(loom: &LoomState, ui: &LoomUiState, can_upgrade: bool) -> Vec<Value> {
    let text = navigation(ui);
    if !text.contains('[') {
        return vec![json!({"key":"Any","label":"Dismiss"})];
    }
    text.split('[')
        .filter_map(|s| s.split_once(']'))
        .map(|(key, label)| {
            let key = match key {
                "↑↓←→" => "Arrows",
                "↑↓" => "Up/Down",
                "←→" => "Left/Right",
                other => other,
            };
            let enabled = match key {
                "U" => can_upgrade,
                "Enter" => can_advance(loom, ui),
                _ => true,
            };
            json!({"key":key,"label":label.trim(),"enabled":enabled})
        })
        .collect()
}

pub(super) fn view(
    loom: &LoomState,
    ui: &LoomUiState,
    prestige: u64,
    height: u16,
) -> Option<Value> {
    let graph = ui.loom_graph.as_ref()?;
    let layout = ui.loom_layout.as_ref()?;
    let (w, h) = layout.bounds;
    if w <= 0. || h <= 0. {
        return None;
    }
    let p = &loom.persistent;
    let selected = ui.selected_graph_node;
    let highlights = ui
        .build
        .as_ref()
        .map(|b| compute_build_highlights(b, loom, graph))
        .unwrap_or_default();
    let mut nodes = Vec::new();
    for id in graph.graph.node_indices() {
        let key = &graph.graph[id];
        let mut data = graph_node(loom, key)?;
        let &(x, y) = layout.node_positions.get(&id)?;
        data["id"] = json!(id.index());
        data["x"] = json!(x / w);
        data["y"] = json!(y / h);
        data["selected"] = json!(selected == Some(id));
        let highlight = highlights.get(&id.index()).copied();
        data["highlightColor"] = json!(highlight.map(rgb));
        data["highlight"] = json!(match highlight {
            Some(Color::Rgb(80, 200, 220)) => "A",
            Some(Color::Rgb(200, 100, 220)) => "B",
            Some(Color::Rgb(40, 100, 110)) => "dimA",
            Some(Color::Rgb(100, 50, 110)) => "dimB",
            _ => "",
        });
        nodes.push(data);
    }
    let mut edges = Vec::new();
    for id in graph.graph.edge_indices() {
        let (from, to) = graph.graph.edge_endpoints(id)?;
        let edge = &graph.graph[id];
        let waypoints: Vec<_> = layout
            .dummy_paths
            .get(&(from, to))
            .into_iter()
            .flatten()
            .map(|&(x, y)| [x / w, y / h])
            .collect();
        edges.push(json!({
            "id":id.index(),"from":from.index(),"to":to.index(),"resource":resource_name(&edge.resource),
            "resourceId":edge.resource as u8,"color":tint(edge.resource),"rate":edge.current_rate,
            "rateLabel":format!("{}/hr",quantity(edge.current_rate)),
            "maxRate":edge.max_rate,"phase":ui.particle_phases.get(&id).copied().unwrap_or_default(),
            "showLabel":edge.current_rate>0.5 && (selected==Some(from)||selected==Some(to)),
            "via":waypoints
        }));
    }
    let detail = if let Some(build) = &ui.build {
        build_detail(loom, graph, build, height)?
    } else {
        match selected.and_then(|id| graph.graph.node_weight(id)) {
            Some(LoomGraphNode::Extractor(id)) => extractor(loom, *id),
            Some(LoomGraphNode::Shuttle(i)) => shuttle(loom, *i, ui.demolish_pending),
            Some(LoomGraphNode::PatternSink(i)) => pattern(loom, *i, prestige),
            None => Detail::new(
                "idle",
                "Loom of Worlds",
                if p.shuttles.is_empty() {
                    "Press B to build your first shuttle."
                } else {
                    "Use the arrow keys to navigate the graph."
                },
            ),
        }
    };
    let trail: Vec<_> = p
        .patterns
        .iter()
        .filter(|pat| !pat.eternal)
        .map(|pat| pat.completed)
        .collect();
    Some(json!({
        "nodes":nodes,"edges":edges,"selected":selected.map(|id|id.index()),
        "shuttles":p.shuttles.len(),"capacity":p.max_shuttles(),"warp":loom.time_warp,
        "mode":detail.mode,"title":detail.title,"subtitle":detail.subtitle,"rows":detail.rows,
        "progress":detail.progress,"progressLabel":detail.progress_label,"flavor":detail.flavor,
        "highlighted":!highlights.is_empty(), "frame":ui.throbber_frame,
        "activePattern":p.active_pattern,"trail":trail,"hints":hints(loom,ui,detail.can_upgrade),"build":detail.build,
    }))
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::Session;
    use quest::{character::manager::CharacterManager, input::GameOverlay};
    use serde_json::Map;
    use std::{env, fs, path::Path};

    fn screen(s: &mut Session, keys: &[&str]) -> Value {
        if keys.is_empty() {
            s.render(Vec::new());
        }
        for key in keys {
            s.input(key);
            s.render(Vec::new());
        }
        serde_json::from_slice(s.frame.as_bytes()).unwrap()
    }

    fn record(
        shots: &mut Map<String, Value>,
        s: &mut Session,
        label: &str,
        keys: &[&str],
        mode: &str,
    ) -> Value {
        let frame = screen(s, keys);
        let panel = &frame["panel"];
        assert!(panel["runs"]
            .as_array()
            .is_some_and(|runs| !runs.is_empty()));
        let native = &panel["loom"];
        assert_eq!(native["mode"], mode, "{label}");
        let data = native.clone();
        shots.insert(label.into(), frame);
        data
    }

    #[test]
    fn projection_preserves_single_refresh_graph_identity_and_modal_priority() {
        let mut s = Session::new();
        loom::complete_discovery(&mut s.loom);
        assert!(screen(&mut s, &[])["panel"].is_null());
        let frame = screen(&mut s, &["L"]);
        assert_eq!(s.ui.loom.throbber_frame, 1);
        let phases = s.ui.loom.particle_phases.clone();
        let saved = serde_json::to_value(&s.loom).unwrap();
        let graph = s.ui.loom.loom_graph.as_ref().unwrap();
        let raw = view(&s.loom, &s.ui.loom, s.state.prestige_rank, 40).unwrap();
        assert_eq!(
            raw["nodes"].as_array().unwrap().len(),
            graph.graph.node_count()
        );
        assert_eq!(
            raw["edges"].as_array().unwrap().len(),
            graph.graph.edge_count()
        );
        for id in graph.graph.edge_indices() {
            let edge = &graph.graph[id];
            let data = &raw["edges"][id.index()];
            assert_eq!(data["rate"], edge.current_rate);
            assert_eq!(data["phase"], phases[&id]);
        }
        assert_eq!(frame["panel"]["loom"]["selected"], raw["selected"]);
        assert!(raw["subtitle"].as_str().unwrap().contains("Rated "));
        let entry = &raw["nodes"][raw["selected"].as_u64().unwrap() as usize];
        assert_eq!(entry["rate"], 0.0, "a fresh tracker has no measured output");
        assert_eq!(
            raw["subtitle"],
            format!(
                "Level {}   ·   Rated {:.0}/hr",
                entry["level"],
                logic::node_effective_rate(&s.loom, &s.loom.persistent.nodes[0])
            )
        );
        assert_eq!(s.ui.loom.throbber_frame, 1);
        assert_eq!(s.ui.loom.particle_phases, phases);
        assert_eq!(serde_json::to_value(&s.loom).unwrap(), saved);
        let active = screen(&mut s, &["Right"]);
        assert_eq!(active["panel"]["loom"]["mode"], "pattern");
        assert!(!active["panel"]["loom"]["flavor"]
            .as_str()
            .unwrap()
            .is_empty());
        s.ui.overlay = GameOverlay::LoomDiscovery;
        let modal = screen(&mut s, &[]);
        assert!(modal["panel"].get("loom").is_none());
        assert!(modal["panel"]["runs"].is_array());
    }

    #[test]
    fn original_keys_drive_build_selection_costs_upgrades_and_demolition() {
        let mut shots = Map::new();
        let mut s = Session::new();
        loom::complete_discovery(&mut s.loom);
        let opening = record(&mut shots, &mut s, "Opening", &["L"], "extractor");
        assert_eq!(opening["hints"][1]["enabled"], false);
        s.input("U");
        assert!(!s.loom.persistent.nodes[0].upgrading);
        let locked = record(&mut shots, &mut s, "Locked", &["B"], "blocked");
        assert_eq!(locked["capacity"], 0);
        s.input("Enter");

        // Complete the real first pattern and charge its neighbor buffers.
        let p = &mut s.loom.persistent;
        let first = &p.patterns[0].requirements[0];
        let duration = first.sustain_duration_secs;
        let rates = HashMap::from([(first.resource, first.required_rate)]);
        assert!(loom::tick_pattern_sustain(p, &rates, duration));
        let missing = record(
            &mut shots,
            &mut s,
            "MissingExtractor",
            &["B", "Enter"],
            "blocked",
        );
        let message = missing["subtitle"].as_str().unwrap();
        assert!(message.contains("Unlock the "));
        assert!(message.contains("half full"));
        s.input("Enter");
        charge(&mut s.loom);
        let idle = record(&mut shots, &mut s, "Extractor", &[], "extractor");
        assert_eq!(idle["capacity"], 1);
        s.input("B");
        let f = screen(&mut s, &[]);
        let i = f["panel"]["loom"]["build"]["items"]
            .as_array()
            .unwrap()
            .iter()
            .position(|r| r["resourceId"] == Resource::ForgedLight as u8)
            .unwrap();
        for _ in 0..i {
            s.input("Down");
        }
        let recipes = record(&mut shots, &mut s, "Recipes", &[], "recipe");
        assert_eq!(recipes["build"]["cursor"], i);
        assert_eq!(recipes["build"]["output"], Resource::ForgedLight as u8);
        assert_eq!(recipes["build"]["items"][i]["selected"], true);
        assert_eq!(recipes["build"]["items"][i]["enabled"], true);
        let a = record(
            &mut shots,
            &mut s,
            "SourceA",
            &["Enter", "Enter"],
            "sourceA",
        );
        assert_eq!(a["build"]["chosenA"], json!([]));
        assert_eq!(a["build"]["idsA"], recipes["build"]["idsA"]);
        assert_eq!(a["hints"][2]["enabled"], false);
        assert_eq!(a["hints"][3]["label"], "Cancel");
        let check = record(&mut shots, &mut s, "Checked", &["SpaceBar"], "sourceA");
        assert_eq!(check["hints"][2]["enabled"], true);
        assert_eq!(check["build"]["items"][0]["checked"], true);
        assert_eq!(check["build"]["chosenA"], a["build"]["idsA"]);
        let b = record(&mut shots, &mut s, "SourceB", &["Enter"], "sourceB");
        assert_eq!(b["build"]["idsB"], recipes["build"]["idsB"]);
        assert_eq!(b["hints"][2]["enabled"], false);
        assert_eq!(
            screen(&mut s, &["Enter"])["panel"]["loom"]["build"],
            b["build"]
        );
        let confirm = record(
            &mut shots,
            &mut s,
            "Confirm",
            &["SpaceBar", "Enter"],
            "confirm",
        );
        assert_eq!(confirm["build"]["chosenB"], b["build"]["idsB"]);
        assert_eq!(confirm["hints"][0]["enabled"], true);
        let building = record(
            &mut shots,
            &mut s,
            "Construction",
            &["Enter", "Right"],
            "shuttle",
        );
        assert_eq!(building["shuttles"], 1);
        assert_eq!(s.loom.persistent.shuttles[0].output, Resource::ForgedLight);
        let secs = s.loom.persistent.shuttles[0].construction_secs_remaining;
        loom::tick_shuttle_construction(&mut s.loom, secs);
        let shuttle = record(&mut shots, &mut s, "Shuttle", &[], "shuttle");
        assert_ne!(building["progressLabel"], shuttle["progressLabel"]);
        record(&mut shots, &mut s, "Demolish", &["D"], "demolish");
        let kept = record(&mut shots, &mut s, "Cancelled", &["Escape"], "shuttle");
        assert_eq!(kept["shuttles"], 1);
        let full = record(&mut shots, &mut s, "Full", &["B"], "recipe");
        assert_eq!(full["shuttles"], full["capacity"]);
        record(&mut shots, &mut s, "Capacity", &["Enter"], "blocked");
        record(
            &mut shots,
            &mut s,
            "AfterDismiss",
            &["Enter", "Right"],
            "shuttle",
        );
        let cleared = screen(&mut s, &["D", "D"]);
        assert_eq!(cleared["panel"]["loom"]["shuttles"], 0);
        assert!(s.loom.persistent.shuttles.is_empty());

        // Reopen to get the original initial selection after a graph change.
        let mut next = Session::new();
        next.loom = s.loom;
        charge(&mut next.loom);
        let before = record(&mut shots, &mut next, "UpgradeOffer", &["L"], "extractor");
        assert_eq!(before["rows"][2]["label"], "Production stops for");
        let after = record(&mut shots, &mut next, "Upgrading", &["U"], "extractor");
        assert_eq!(before["hints"][1]["enabled"], true);
        assert_eq!(after["hints"][1]["enabled"], false);
        assert_eq!(after["nodes"][0]["busy"], true);
        let drain = before["nodes"][0]["buffer"].as_f64().unwrap()
            - after["nodes"][0]["buffer"].as_f64().unwrap();
        assert!(before["rows"][1]["value"]
            .as_str()
            .unwrap()
            .starts_with(&format!("{drain:.0} ")));
        assert!(screen(&mut next, &["Escape"])["panel"].is_null());
        ordered_sources(&mut shots);
        if let Some(dir) = env::var_os("QUEST_WEAVE_SAMPLES") {
            capture_snapshots(&mut shots, Path::new(&dir));
        }
        if env::var_os("QUEST_CAPTURE_LOOM").is_some() {
            pattern_examples(&mut shots);
            let out = Path::new("../Saved/ArtReview");
            fs::create_dir_all(out).unwrap();
            fs::write(out.join("Weave.json"), Value::Object(shots).to_string()).unwrap();
        }
    }

    // In-memory fixtures only. Advance the authored prerequisites, upgrade
    // the extractors and construct real production chains. Advance the Loom
    // clock by one tick to populate the rolling rates.
    fn weaving(name: &str, outputs: &[Resource]) -> Session {
        let mut s = Session::new();
        let l = &mut s.loom;
        loom::complete_discovery(l);
        let p = &mut l.persistent;
        while p.patterns[p.active_pattern].name != name {
            let reqs = &p.patterns[p.active_pattern].requirements;
            let rates = reqs.iter().map(|r| (r.resource, r.required_rate)).collect();
            let duration = reqs
                .iter()
                .map(|r| r.sustain_duration_secs)
                .fold(0., f64::max);
            assert!(loom::tick_pattern_sustain(p, &rates, duration));
        }
        let needed = p.patterns[p.active_pattern]
            .requirements
            .iter()
            .map(|r| r.required_rate)
            .fold(0., f64::max);
        charge(l);
        for id in loom::NodeId::ALL {
            while logic::node_effective_rate(l, &l.persistent.nodes[id.index()]) < needed {
                assert!(loom::try_upgrade_node(l, id));
                let seconds = l.persistent.nodes[id.index()].upgrade_remaining_secs;
                loom::tick_node_upgrades(l, seconds);
                charge(l);
            }
        }
        for &output in outputs {
            let r = all_recipes().iter().find(|r| r.output == output).unwrap();
            let a = loom::eligible_sources_for_tier(l, r.tier, r.input_a);
            let b = loom::eligible_sources_for_tier(l, r.tier, r.input_b);
            assert!(!a.is_empty() && !b.is_empty());
            loom::build_shuttle(l, r.input_a, r.input_b, r.node_nature, a, b).unwrap();
            loom::tick_shuttle_construction(l, loom::shuttle_construction_secs(r.tier));
            loom::tick_shuttle_pull(l, 24. * 3600.);
        }
        for shuttle in &mut l.persistent.shuttles {
            shuttle.output_rate_tracker = Default::default();
        }
        // The first reading starts the Loom clock. The next credits production.
        loom::advance_to(l, 1_000);
        loom::advance_to(l, 1_000 + quest::TICK_INTERVAL_MS as i64);
        let p = &mut l.persistent;
        let first = &p.patterns[p.active_pattern].requirements[0];
        assert!(first.sustained_secs > 0.);
        let remaining = if name == "Mended Loom" {
            60.5
        } else {
            first.sustain_duration_secs / 2.
        };
        let elapsed = first.sustain_duration_secs - first.sustained_secs - remaining;
        assert!(!loom::tick_pattern_sustain(p, &l.scratch_rates, elapsed));
        screen(&mut s, &["L"]);
        for _ in 0..4 {
            if screen(&mut s, &["Right"])["panel"]["loom"]["mode"] == "pattern" {
                return s;
            }
        }
        panic!("Could not navigate to {name}");
    }

    fn sink(view: &Value) -> &Value {
        let node = &view["nodes"][view["selected"].as_u64().unwrap() as usize];
        assert_eq!(node["kind"], "pattern");
        assert_eq!(node["status"], view["progressLabel"]);
        node
    }

    fn pattern_examples(shots: &mut Map<String, Value>) {
        use Resource::*;
        let mut s = weaving("Full Circle", &[]);
        let six = record(shots, &mut s, "FullCircle", &[], "pattern");
        assert_eq!(six["rows"].as_array().unwrap().len(), 6);
        assert_eq!(sink(&six)["sustaining"], true);

        let mut s = weaving("Grand Harmony", &[ForgedLight, EchoGlass]);
        let eight = record(shots, &mut s, "GrandHarmony", &[], "pattern");
        assert_eq!(eight["rows"].as_array().unwrap().len(), 8);
        assert_eq!(sink(&eight)["sustaining"], true);
        assert_eq!(sink(&eight)["requirements"][0]["reading"], "62.5 / 62.5");
        assert_eq!(
            eight["rows"][0]["value"],
            "62.5 / 62.5 per hour   ·   Sustaining"
        );

        // One extractor going offline pauses the entire pattern, including
        // the timers on every input that still meets its own threshold.
        assert!(loom::try_upgrade_node(
            &mut s.loom,
            loom::NodeId::ResonanceForge
        ));
        let before = serde_json::to_value(&s.loom).unwrap();
        let paused = record(shots, &mut s, "GrandHarmonyPaused", &[], "pattern");
        assert_eq!(sink(&paused)["sustaining"], false);
        assert!(paused["progressLabel"]
            .as_str()
            .unwrap()
            .starts_with("Paused"));
        assert!(paused["rows"].to_string().contains("At rate"));
        assert!(paused["rows"].to_string().contains("Below rate"));
        assert!(!paused["rows"].to_string().contains("Sustaining"));
        assert_eq!(paused["progress"], eight["progress"]);
        assert_eq!(serde_json::to_value(&s.loom).unwrap(), before);

        let mut s = weaving(
            "Mended Loom",
            &[
                ForgedLight,
                EchoGlass,
                PurifiedVoid,
                EmberEcho,
                WovenReality,
            ],
        );
        let near = record(shots, &mut s, "MendedLoomNearFinish", &[], "pattern");
        assert_eq!(sink(&near)["status"], "99%  ·  1m 01s left");
        let p = &mut s.loom.persistent;
        let last = p.active_pattern;
        assert!(!p.patterns[last].completed);
        assert!(loom::tick_pattern_sustain(p, &s.loom.scratch_rates, 60.5));
        assert_eq!(
            pattern_clock(&s.loom, &s.loom.persistent.patterns[last]).2,
            "100% ✓"
        );
    }

    #[test]
    fn level_one_extractors_sustain_the_first_four_patterns_at_normal_speed() {
        let mut loom = LoomState::new();
        loom::complete_discovery(&mut loom);
        charge(&mut loom);
        let mut now = 1_000;
        loom::advance_to(&mut loom, now);
        for index in 0..4 {
            assert_eq!(loom.persistent.active_pattern, index);
            // Simulate a minute of uneven frame times at the normal 10 Hz cadence.
            for delta in [98, 103, 99, 100].into_iter().cycle().take(600) {
                now += delta;
                loom::advance_to(&mut loom, now);
                let current = &loom.persistent.patterns[index];
                assert!(pattern_clock(&loom, current).0, "{}", current.name);
            }
            let req = &loom.persistent.patterns[index].requirements[0];
            assert!((req.sustained_secs - 60.).abs() < 0.001);
            let remaining = req.sustain_duration_secs - req.sustained_secs;
            assert!(loom::tick_pattern_sustain(
                &mut loom.persistent,
                &loom.scratch_rates,
                remaining
            ));
        }
    }

    #[test]
    fn full_patterns_share_the_real_clock_and_keep_fractional_rates() {
        assert_eq!(reading(62.499, 62.5), "<62.5 / 62.5");
        assert_eq!(reading(62.499999, 62.5), "62.5 / 62.5");
        assert_eq!(buffer_reading(62.499999, 62.5), "<62.5 / 62.5");
        pattern_examples(&mut Map::new());
    }

    #[test]
    fn eternal_weave_shows_paid_ranks_and_explains_pauses() {
        let mut loom = quest::fixtures::loom_finished(20);
        let index = loom.persistent.active_pattern;
        let paused = pattern(&loom, index, 0);
        assert_eq!(paused.progress_label, "paused");
        assert!(paused.rows[0]["label"].as_str().unwrap().contains("7 days"));
        assert!(paused.rows[0]["value"]
            .as_str()
            .unwrap()
            .contains("resumes"));

        loom::advance_to(&mut loom, 1_000);
        loom::advance_to(&mut loom, 2_000);
        let sink = graph_node(&loom, &LoomGraphNode::PatternSink(index)).unwrap();
        assert_eq!(sink["status"], "327 PR/hr");
        let detail = pattern(&loom, index, u64::from(u32::MAX) + 1);
        assert!(detail.rows[0]["value"]
            .as_str()
            .unwrap()
            .ends_with("327 PR/hr"));

        loom.persistent.nodes[0].upgrading = true;
        loom.persistent.nodes[0].upgrade_remaining_secs = 60.;
        loom::advance_to(&mut loom, 3_000);
        assert_eq!(
            pattern(&loom, index, 0).progress_label,
            "measuring the weave rate"
        );
    }

    #[test]
    fn old_loom_stories_are_corrected_only_for_display() {
        let mut loom = LoomState::new();
        loom::complete_discovery(&mut loom);
        let index = loom
            .persistent
            .patterns
            .iter()
            .position(|p| p.name == "Grand Harmony")
            .unwrap();
        let current = loom.persistent.patterns[index].flavor.clone();
        loom.persistent.patterns[index].flavor = "Nine resources".into();
        assert_eq!(pattern(&loom, index, 0).flavor, current);
        assert_eq!(loom.persistent.patterns[index].flavor, "Nine resources");
    }

    fn ordered_sources(shots: &mut Map<String, Value>) {
        let mut s = Session::new();
        loom::complete_discovery(&mut s.loom);
        // Construct a two-supplier fixture from the original tier gates and
        // source definitions. The UI itself still handles every selection.
        while !loom::unlocked_tiers(&s.loom).contains(&2) {
            let p = &mut s.loom.persistent;
            let req = &p.patterns[p.active_pattern].requirements;
            let rates = req.iter().map(|r| (r.resource, r.required_rate)).collect();
            let duration = req
                .iter()
                .map(|r| r.sustain_duration_secs)
                .fold(0., f64::max);
            assert!(loom::tick_pattern_sustain(p, &rates, duration));
        }
        let recipe = all_recipes()
            .iter()
            .find(|r| r.output == Resource::ForgedLight)
            .unwrap();
        for _ in 0..2 {
            charge(&mut s.loom);
            let a = loom::eligible_sources_for_tier(&s.loom, recipe.tier, recipe.input_a);
            let b = loom::eligible_sources_for_tier(&s.loom, recipe.tier, recipe.input_b);
            loom::build_shuttle(
                &mut s.loom,
                recipe.input_a,
                recipe.input_b,
                recipe.node_nature,
                a,
                b,
            )
            .unwrap();
            loom::tick_shuttle_construction(
                &mut s.loom,
                loom::shuttle_construction_secs(recipe.tier),
            );
        }
        let tier = record(
            shots,
            &mut s,
            "MissingInput",
            &["L", "B", "Right"],
            "recipe",
        );
        assert_eq!(tier["build"]["items"][0]["enabled"], false);
        let blocked = record(shots, &mut s, "MissingBlocked", &["Enter"], "blocked");
        assert!(blocked["subtitle"]
            .as_str()
            .unwrap()
            .contains("lower-tier shuttle"));
        assert!(!blocked["subtitle"]
            .as_str()
            .unwrap()
            .contains("PurifiedVoid"));
        let choices = record(
            shots,
            &mut s,
            "Suppliers",
            &["Enter", "B", "Right", "Down", "Enter"],
            "sourceA",
        );
        let menu = &choices["build"];
        assert_eq!(menu["items"].as_array().unwrap().len(), 2);
        for i in 0..2 {
            let id = menu["idsA"][i].as_u64().unwrap() as usize;
            assert_eq!(choices["nodes"][id]["index"], i);
            assert_eq!(choices["nodes"][id]["highlight"], "dimA");
        }
        let both = record(
            shots,
            &mut s,
            "TwoChecked",
            &["Down", "SpaceBar", "Up", "SpaceBar"],
            "sourceA",
        );
        // Cursor order differs from source order. Only the latter goes to
        // the real recipe confirmation.
        assert_eq!(both["build"]["chosenA"], menu["idsA"]);
        let review = record(
            shots,
            &mut s,
            "TwoSuppliers",
            &["Enter", "SpaceBar", "Enter"],
            "confirm",
        );
        assert_eq!(review["build"]["chosenA"], menu["idsA"]);
        // Two half-full buffers cannot be pooled to pay one build cost.
        let cost = loom::shuttle_build_cost(2);
        for shuttle in &mut s.loom.persistent.shuttles {
            shuttle.buffer = cost / 2.;
        }
        assert_eq!(
            logic::available_resource(&s.loom, Resource::ForgedLight),
            cost
        );
        let short = record(shots, &mut s, "ShortBuffer", &[], "confirm");
        let rows = short["rows"].as_array().unwrap();
        let need = rows
            .iter()
            .find(|r| r["label"] == "Need one buffer")
            .unwrap();
        assert_eq!(need["value"], buffer_reading(cost / 2., cost));
        let before = json!(s.loom.persistent);
        let retry = screen(&mut s, &["Enter"]);
        assert_eq!(retry["panel"]["loom"]["build"], short["build"]);
        assert_eq!(json!(s.loom.persistent), before);
        assert_eq!(short["hints"][0]["enabled"], false);

        // The single buffer can now pay. The warning clears immediately
        // and cancelling the same confirmation spends nothing.
        s.loom.persistent.shuttles[1].buffer = cost;
        let funded = screen(&mut s, &[]);
        assert_eq!(funded["panel"]["loom"]["hints"][0]["enabled"], true);
        let rows = funded["panel"]["loom"]["rows"].as_array().unwrap();
        assert!(rows.iter().any(|row| row["label"] == "Cost"));
        assert!(rows.iter().all(|row| row["label"] != "Need one buffer"));
        let back = screen(&mut s, &["Escape"]);
        assert!(back["panel"]["loom"]["build"].is_null());
        assert_eq!(s.loom.persistent.shuttles.len(), 2);
        assert_eq!(s.loom.persistent.shuttles[1].buffer, cost);
    }

    fn charge(loom: &mut LoomState) {
        let ember = &loom.persistent.nodes[loom::NodeId::EmberSpindle.index()];
        let full = ember.buffer_capacity / ember.base_rate * 3600.;
        for _ in loom::NodeId::ALL {
            loom::tick_base_production(loom, full);
            loom::tick_neighbor_unlocking(loom, full);
        }
        loom.graph_dirty = true;
    }

    // Optional gallery from isolated copies of the bridge's own playthrough.
    // Load just the copied hero and Loom. No profile is attached to the session.
    fn capture_snapshots(shots: &mut Map<String, Value>, root: &Path) {
        let root = root.canonicalize().unwrap();
        assert!(root.starts_with(env::temp_dir().canonicalize().unwrap()));
        for entry in fs::read_dir(&root).unwrap() {
            let dir = entry.unwrap().path().canonicalize().unwrap();
            assert!(dir.starts_with(&root));
            let label = dir.file_name().unwrap().to_str().unwrap();
            let mut s = Session::new();
            s.loom = serde_json::from_slice(&fs::read(dir.join("loom.json")).unwrap()).unwrap();
            // Measure one tick from the captured state without crediting time since capture.
            let start = s.loom.persistent.advanced_to_ms.max(1);
            loom::advance_to(&mut s.loom, start);
            loom::advance_to(&mut s.loom, start + quest::TICK_INTERVAL_MS as i64);
            s.state = CharacterManager::with_dir(dir.clone())
                .unwrap()
                .load_character("rowan.json")
                .unwrap();
            let overview = record(shots, &mut s, label, &["L"], "extractor");
            for _ in 0..overview["nodes"].as_array().unwrap().len() {
                let frame = screen(&mut s, &["Right"]);
                if matches!(
                    frame["panel"]["loom"]["mode"].as_str(),
                    Some("pattern" | "eternal")
                ) {
                    shots.insert(format!("{label}Pattern"), frame);
                    break;
                }
            }
            assert!(shots.contains_key(&format!("{label}Pattern")));
            if overview["capacity"].as_u64().unwrap() > 0 {
                record(shots, &mut s, &format!("{label}Recipes"), &["B"], "recipe");
                for tier in loom::unlocked_tiers(&s.loom).into_iter().skip(1) {
                    let detail = record(
                        shots,
                        &mut s,
                        &format!("{label}Tier{tier}"),
                        &["Right"],
                        "recipe",
                    );
                    assert_eq!(detail["build"]["tier"], tier);
                }
            }
        }
    }
}

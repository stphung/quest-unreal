//! A few rules still live inside Quest's terminal loop. Compile those blocks
//! directly so that a change in the original cannot silently fork the balance.
//! If the loop is reorganized, fail the build until these boundaries are reviewed.
#[path = "src/upstream.rs"]
mod upstream;
use std::{cell::RefCell, collections::BTreeSet, env, fs, path::PathBuf};
use upstream::{Pick, Source, QUEST};

thread_local! {
    // Everything cut below, for the comparison with upstream.lock.
    static COMPILED: RefCell<BTreeSet<String>> = const { RefCell::new(BTreeSet::new()) };
}

// A file is read on behalf of the bridge source that includes the result, so
// that a change upstream names the code to review.
fn read(file: &str, user: &str) -> Source {
    println!("cargo:rerun-if-changed={QUEST}{file}");
    Source::read(file, user).unwrap_or_else(|e| panic!("{e}"))
}

fn cut(source: &Source, pick: Pick, start: &str, end: &str) -> Source {
    source.cut(pick, start, end).unwrap_or_else(|e| {
        panic!("{e}. Review the new source and correct the anchor in Unreal/Bridge/build.rs")
    })
}

// Narrow the search without compiling the surrounding function.
fn scope(source: &Source, start: &str, end: &str) -> Source {
    cut(source, Pick::Only, start, end)
}

fn pick(source: &Source, pick: Pick, start: &str, end: &str) -> Source {
    let block = cut(source, pick, start, end);
    COMPILED.with_borrow_mut(|all| all.insert(block.entry("compile")));
    block
}

fn section(source: &Source, start: &str, end: &str) -> Source {
    pick(source, Pick::Only, start, end)
}

// Use Quest's private display helpers alongside its public graph. The
// overlay renderer remains the only owner of refresh, selection and time.
fn loom_helpers(output: &std::path::Path) {
    let scene = read("src/ui/loom_scene.rs", "src/loom_view.rs");
    let graph = read("src/ui/loom_graph.rs", "src/loom_view.rs");
    let names = section(&scene, "fn resource_name(", "fn source_name(");
    let gauges = section(
        &graph,
        "fn compute_pattern_progress(",
        "/// Format seconds as",
    );
    let flavor = section(
        &scene,
        "fn eternal_weave_flavor(",
        "/// Render bottom panel for The Eternal",
    );
    let hints = section(
        &scene,
        "let hints = if let Some(build)",
        "let hint_line = Line",
    );
    let upgrade = section(
        &scene,
        "let drain = node.buffer_capacity",
        "upgrade_lines.push(",
    );
    let pattern = section(
        &scene,
        "let overall_progress = if pattern.completed",
        "// Chapter header line.",
    );
    let eternal = section(&scene, "let wr_rate = loom", "let wr_emoji =");
    let scroll = section(&scene, "let list_height = avail_h.", "let mut left_lines");
    // petgraph is internal to the presentation crate. Carry its opaque
    // indices out as integers without introducing another dependency.
    let highlights = section(
        &graph,
        "fn compute_build_highlights(",
        "/// Compute 3 particle",
    )
    .replace("HashMap<NodeIndex, Color>", "HashMap<usize, Color>")
    .replace("Option<&'a NodeIndex>", "Option<usize>")
    .replace("fn node_ref_to_index<'a>(", "fn node_ref_to_index(")
    .replace("lg: &'a LoomGraph", "lg: &LoomGraph")
    .replace(
        "lg.node_indices.get(&gn)",
        "lg.node_indices.get(&gn).map(|n| n.index())",
    )
    .replace("Some(&ni)", "Some(ni)");
    let helpers = format!(
        r#"
{names}
{gauges}
{flavor}
{highlights}
fn navigation(ui: &LoomUiState) -> &'static str {{ {hints} hints }}
fn upgrade_preview(loom: &LoomState, node: &loom::LoomNode) -> (f64, bool, String, f64, f64, f64) {{
    {upgrade}
    (drain, can_afford, dur_str, current_rate, next_rate, next_cap)
}}
fn pattern_preview(pattern: &loom::WovenPattern) -> (f64, String) {{
    {pattern}
    (overall_progress, progress_text)
}}
fn eternal_preview(loom: &LoomState) -> (f64, u32, f64, f64, i64) {{
    {eternal}
    (wr_rate, pr_per_hour, multiplier, gauge_ratio, secs_remaining)
}}
fn recipe_window(build: &BuildState, cursor_row: usize, avail_h: usize) -> std::ops::Range<usize> {{
    {scroll}
    scroll_start..scroll_end
}}
"#
    );
    let helpers = helpers
        .replace("crate::", "quest::")
        .replace("super::clock::now_utc()", "quest::chrono::Utc::now()");
    fs::write(output.join("loom_ui.rs"), helpers).unwrap();
}

// Keep the Storm Leviathan's illustrated health and narrative in step
// with the fishing scene. These display helpers are private in Quest.
fn decision_helpers(output: &std::path::Path) {
    let stages = read("src/ui/fishing_scene.rs", "src/decision_view.rs");
    let numerals = read(
        "src/ui/stats_prestige.rs",
        "src/decision_view.rs, src/journal.rs",
    );
    let encounters = section(
        &stages,
        "struct LeviathanEncounterData {",
        "/// Renders the Storm Leviathan encounter modal.",
    );
    let roman = section(
        &numerals,
        "fn to_roman(",
        "/// Draws the unified Deep panel",
    );
    fs::write(
        output.join("decision_ui.rs"),
        format!("{encounters}\n{roman}\n"),
    )
    .unwrap();

    // Keep Journey's visible horizon, boss completion and first unmet gates
    // identical to the terminal HUD, including after prestige resets.
    let stats = read("src/ui/stats_panel.rs", "src/journal.rs");
    let counts = section(
        &stats,
        "let fracture_cap = game_state.cached_fracture_zone_cap;",
        "let ratio = if max_zone > 0",
    );
    let gate = section(
        &stats,
        "fn zone_gate_hint(",
        "/// Returns the icon of the highest unlocked zone completion achievement",
    );
    let journey = format!(
        "{roman}\n{gate}\nfn zone_counts(game_state: &GameState) -> (u32, u32, u32) {{
            let prog = &game_state.zone_progression;
            {counts}
            (max_zone, completed_zones, highest_accessible)
        }}"
    )
    .replace("crate::ui::stats_prestige::to_roman", "to_roman")
    .replace("crate::zones::", "quest::zones::");
    fs::write(output.join("journey_ui.rs"), journey).unwrap();
}

// The Deep's forecasts and status text are private to the original panels.
// Compile only read-only display fragments, so their thresholds, ranges,
// archetype guidance and countdowns do not become independent balance tables.
fn deep_helpers(output: &std::path::Path) {
    let read = |name: &str| read(&format!("src/{name}.rs"), "src/deep_view.rs");
    let missions = read("ui/deep_missions");
    let roster = read("ui/deep_roster");
    let layers = read("ui/deep_layers");
    let events = read("ui/deep_events");
    let shared = read("ui/deep_shared");
    let scene = read("ui/deep_scene");
    let inputs = read("input/deep_input");
    let mut code = String::new();
    for (source, names) in [
        (&missions, "quality_display_name quality_display_color risk_label risk_color mission_type_label mission_type_code mission_callsign mission_urgency_badge mission_type_hint"),
        (&roster, "archetype_role_desc injury_status_display format_countdown"),
        (&layers, "layer_tier_color layer_atmosphere_text short_infra_desc active_infra_effect"),
        (&events, "urgency_status"),
        (&shared, "format_hours"),
        (&inputs, "hub_active_display_order"),
    ] {
        for name in names.split_whitespace() {
            code.push_str(&section(source, &format!("fn {name}("), "\n}"));
            code.push_str("\n}\n");
        }
    }
    let summary = scope(&missions, "fn render_squad_summary_panel(", "\n}");
    let power = section(&summary, "let squad_power:", "let mut row =");
    let forecast = section(&summary, "let ratio = if min", "let power_str =");
    let reward = section(&summary, "let base = base_marks_earned(", "put_text(");
    let threat = section(&layers, "let threat_label = match tier", "let threat_w");
    let threat = threat
        .trim_start_matches("let threat_label = ")
        .trim_end_matches(';');
    let refresh = section(&roster, "let refresh_secs =", "let capacity_color");
    let refresh = refresh
        .trim_start_matches("let refresh_secs = ")
        .trim_end_matches(';');
    let promotion = section(
        &missions,
        "let flat_delta = target.flat_bonus()",
        "let stats_str =",
    );
    let tribute = section(&scene, "let flavor = match *level", "lines.push(");
    let tribute = tribute
        .trim_start_matches("let flavor = ")
        .trim_end_matches(';');
    let best = section(&roster, "let best_same_arch =", "if let Some(best)");
    let comparison = section(&roster, "let recruit_total =", "put_text(");
    // The terminal tooltip says 30 minutes. The real event resolver uses
    // AUTO_RESOLVE_TIMEOUT_HOURS, so source the countdown period there.
    let remaining = section(&events, "let seconds_since_fired =", "let pulse_on");
    let consequence = section(&events, "let consequence =", "let tag =");
    let consequence = consequence
        .trim_start_matches("let consequence = ")
        .trim_end_matches(';');
    code.push_str(&format!(
        r#"
fn squad_preview(deep:&DeepState,ui:&DeepUiState,mission:&AvailableMission) -> (u32,bool,&'static str,Color) {{
    {power}
    {forecast}
    let _ = (ratio_pct,bar_color);
    (squad_power,can_afford,forecast_label,forecast_color)
}}
fn reward_preview(mission:&AvailableMission) -> (u32,u32) {{
    {reward}
    (min_marks,max_marks)
}}
fn promotion_preview(merc:&Mercenary,target:MercQuality)->[u32;3] {{
    {promotion}
    [dp,dr,de]
}}
fn tribute(level:&u32)->&'static str {{
    {tribute}
}}
fn threat_name(tier:LayerTier) -> &'static str {{
    {threat}
}}
fn refresh_in(pool:&RecruitPool, now:DateTime<Utc>) -> i64 {{
    {refresh}
}}
fn comparison<'a>(deep:&'a DeepState,candidate:&Mercenary) -> Option<(&'a Mercenary,&'static str,Color)> {{
    {best}
    let best=best_same_arch?;
    {comparison}
    Some((best,verdict.0,verdict.1))
}}
const AUTO_RESOLVE_SECS:u64=(deep::AUTO_RESOLVE_TIMEOUT_HOURS as u64)*3600;
fn countdown(event:&CheckInEvent, now:DateTime<Utc>) -> (u64,f64,&'static str,Color) {{
    {remaining}
    (remaining,ratio,urgency_label,base_urgency_color)
}}
fn consequence(choice:&EventChoice) -> String {{
    {consequence}
}}
"#
    ));
    fs::write(
        output.join("deep_ui.rs"),
        code.replace("crate::", "quest::"),
    )
    .unwrap();
}

// Project the source's actual Exchange availability, reveal timings and
// countdown labels. No second RNG, spending path or animation clock.
fn exchange_helpers(output: &std::path::Path) {
    let read = |name: &str| read(&format!("src/{name}.rs"), "src/exchange_view.rs");
    let scene = read("ui/stormglass_scene");
    let input = read("input/stormglass_input");
    let fx = read("ui/scene_fx");
    let invoke = section(
        &input,
        "const INVOKE_ANIMATION_SKIP_FLOOR_MS:",
        "fn handle_invoke_trial_rolling(",
    );
    let sigil = section(
        &input,
        "const SIGIL_ANIMATION_SKIP_FLOOR_MS:",
        "fn handle_sigil_rolling(",
    );
    let timings = section(
        &scene,
        "const INVOKE_PHASE1_END_MS:",
        "/// Temporal-tech accent",
    );
    let duration = section(
        &scene,
        "fn chrono_ticks_to_duration_label(",
        "fn centered_overlay_rect(",
    );
    let submenu = section(
        &scene,
        "fn should_render_submenu_transition(",
        "fn submenu_source_row(",
    );
    let menu = section(
        &scene,
        "let items: [(&str, String, bool);",
        "let menu_start_row",
    );
    let lure = section(
        &scene,
        "fn storm_lure_description(",
        "/// Render the context-sensitive description",
    );
    let description = section(&scene, "match exchange_ui.selected_item", "let desc_area");
    let description = description.trim_end_matches(';');
    let grade = section(
        &scene,
        "fn sigil_grade_color(",
        "/// Today's sigil rotation",
    );
    let rotation = section(
        &scene,
        "let tomorrow = (now.date_naive()",
        "let hours = remaining.",
    );
    let bonus = section(
        &scene,
        "let base_ticks = (summary.ticks_total",
        "let detail_row =",
    );
    let hash = section(&fx, "pub fn hash2d(", "pub fn lerp_channel(");
    let scramble = section(
        &scene,
        "fn scramble_trial_name(",
        "fn render_trial_option_rows(",
    );
    let trial = scope(
        &scene,
        "fn render_invoke_rolling_phase2(",
        "fn render_invoke_rolling_phase3(",
    );
    let trial_delay = section(&trial, "let stagger_ms:", "for (i, trial)");
    let trial_text = section(&trial, "let row_elapsed =", "let fg_rgb =");
    let etch = scope(
        &scene,
        "fn render_rolling_phase2(",
        "fn render_rolling_phase3(",
    );
    let etch_delay = section(&etch, "let stagger_ms:", "for (i, choice)");
    let etch_text = section(
        &etch,
        "let icon = sigil.effect.icon();",
        "// Match slots col:",
    )
    .replace("continue;", "return None;");
    let reveal = scope(
        &scene,
        "fn render_rolling_phase3(",
        "fn render_rolling_phase4(",
    );
    let reveal_delay = section(&reveal, "let stagger_ms:", "for (i, choice)");
    let reveal_fade = section(&reveal, "let grade_start =", "let value_str =");
    let helpers = format!(
        r#"
{invoke}
{sigil}
{timings}
{duration}
{submenu}
{grade}
{hash}
{scramble}
{lure}
fn services(state:&GameState)->[(&'static str,String,bool);EXCHANGE_MENU_ITEMS] {{
    {menu}
    items
}}
fn description(state:&GameState,exchange_ui:&ExchangeUiState)->String {{
    {description}
}}
fn rotation_seconds(now:chrono::DateTime<chrono::Utc>)->i64 {{
    {rotation}
    remaining.num_seconds()
}}
fn overcharge_detail(summary:&ChronoSurgeSummary)->String {{
    {bonus}
    format!("{{bonus_label}} bonus time ({{base_label}} → {{actual_label}})")
}}
fn trial_characters(trial:&TrialOption,i:usize,millis:u128,phase_elapsed:u128)->(String,f64) {{
    {trial_delay}
    {trial_text}
    (scrambled,reveal_t)
}}
fn sigil_characters(sigil:&Sigil,i:usize,phase_elapsed:u128)->Option<String>{{
    {etch_delay}
    {etch_text}
    Some(partial)
}}
fn reveal_amount(i:usize,phase_elapsed:u128)->Option<f64>{{
    {reveal_delay}
    {reveal_fade}
        Some(fade)
    }} else {{ None }}
}}
"#
    );
    fs::write(
        output.join("exchange_ui.rs"),
        helpers.replace("crate::", "quest::"),
    )
    .unwrap();
}

// Read display-only data private to the terminal. Animation timing stays
// anchored to the exact main-loop block included for Soulforge settlement.
fn haven_forge_helpers(output: &std::path::Path) {
    let scene = read("src/ui/haven_scene.rs", "src/haven_view.rs");
    let badge = section(&scene, "fn highest_haven_badge(", "/// Paint a stone-toned");
    let open = section(&scene, "const OPEN_FX_MS:", ";");
    let bonuses = section(&scene, "let bonus_types =", "let mut first");
    let label = section(&scene, "let text = fmt.replace", ";");
    let powers = scope(&scene, "let power_texts =", "let widest_power =");
    let power = section(&powers, "let mult = crate::enhancement::", "let bonus_text");
    let helpers = format!(
        r#"
{open};
{badge}
fn summary(haven: &Haven) -> Vec<String> {{
    {bonuses}
    let mut lines = Vec::new();
    for (bonus_type, fmt) in bonus_types {{
        let value = haven.get_bonus(bonus_type);
        if value > 0.0 {{
            {label};
            lines.push(text);
        }}
    }}
    lines
}}
#[allow(clippy::let_and_return)]
fn vault_bonus(base: u32, enhancement_levels: &[u8; 7], i: usize) -> u32 {{
    {power}
    bonus
}}
"#
    );
    fs::write(
        output.join("haven_ui.rs"),
        helpers.replace("crate::", "quest::"),
    )
    .unwrap();

    let read = |name: &str| read(&format!("src/{name}.rs"), "src/forge_view.rs");
    let effects = read("ui/soulforge_effects");
    let slots = read("ui/soulforge_slots");
    let forge = scope(
        &read("main"),
        "// Advance soulforge animation",
        "// Auto-save every 30 seconds",
    );
    let flavor = section(&slots, "let flavor_lines =", "let pulse_t =");
    let strike = section(&effects, "let is_strike =", "let hammer_raised");
    let glow = section(&effects, "let strike_ticks:", "let anvil_rgb");
    let shake = section(&effects, "let shake_offset:", "let failed_text");
    let spark_lifetime = section(&effects, "if age > ", " {");
    let spark_lifetime = spark_lifetime.strip_prefix("if age > ").unwrap();
    let flash = section(&effects, "let title_color = if ", " {");
    let flash = flash.strip_prefix("let title_color = if ").unwrap();
    let hammer = section(&forge, "if soulforge_ui.animation_tick >= ", " {");
    let hammer = hammer
        .strip_prefix("if soulforge_ui.animation_tick >= ")
        .unwrap();
    let result_ticks = |phase: &str| {
        let arm = section(&forge, phase, "=>");
        let (_, ticks) = arm
            .split_once("if soulforge_ui.animation_tick < ")
            .unwrap_or_else(|| panic!("Quest moved the length of {phase}"));
        ticks.to_owned()
    };
    let success = result_ticks("input::SoulforgePhase::ResultSuccess");
    let failure = result_ticks("input::SoulforgePhase::ResultFailure");
    let helpers = format!(
        r#"
const HAMMER_TICKS: u8 = {hammer};
const SUCCESS_TICKS: u8 = {success};
const FAILURE_TICKS: u8 = {failure};
fn forge_flavor() -> String {{
    {flavor}
    flavor_lines.join(" ")
}}
fn effect(tick: u8, phase: SoulforgePhase) -> Option<Value> {{
    let total = match phase {{
        SoulforgePhase::Hammering => HAMMER_TICKS,
        SoulforgePhase::ResultSuccess => SUCCESS_TICKS,
        SoulforgePhase::ResultFailure => FAILURE_TICKS,
        _ => return None,
    }};
    {strike}
    {glow}
    {shake}
    let hammer = phase == SoulforgePhase::Hammering;
    let sparks = hammer && closest_strike_age <= {spark_lifetime};
    Some(json!({{
        "tick": tick, "tickMs": quest::TICK_INTERVAL_MS, "total": total,
        "progress": tick as f64 / total as f64, "strikes": strike_ticks,
        "impact": hammer && is_strike, "impactStart": hammer && is_strike_start,
        "glow": if hammer {{ glow_t }} else {{ 0.0 }},
        "sparkAge": sparks.then_some(closest_strike_age),
        "shake": if phase == SoulforgePhase::ResultFailure {{ shake_offset }} else {{ 0 }},
        "flash": phase == SoulforgePhase::ResultSuccess && {flash}
    }}))
}}
"#
    );
    fs::write(output.join("forge_ui.rs"), helpers).unwrap();
}

fn main() {
    let output = PathBuf::from(env::var_os("OUT_DIR").unwrap());
    loom_helpers(&output);
    exchange_helpers(&output);
    deep_helpers(&output);
    decision_helpers(&output);
    haven_forge_helpers(&output);
    // The art test enumerates the actual name tables, including the
    // dungeon suffixes private to the original random name generator.
    let roster = read("src/combat/enemy_generation.rs", "src/gallery.rs");
    let lists = section(
        &roster,
        "fn get_zone_enemy_prefixes(",
        "/// Generates a zone-themed",
    );
    let dungeon = section(&roster, "let prefixes = [", "let prefix = prefixes[");
    fs::write(output.join("roster.rs"), format!("{lists}\nfn dungeon_words() -> (Vec<&'static str>,Vec<&'static str>,Vec<&'static str>) {{ {dungeon} (prefixes.to_vec(),roots.to_vec(),suffixes.to_vec()) }}")).unwrap();
    // The original input handler owns this dismissal delay. The board uses
    // it only to show when the next keypress will return to the adventure.
    let handler = read("src/input/minigame_input.rs", "src/boards.rs");
    let cooldown = section(&handler, "const GAME_OVER_COOLDOWN:", ";");
    fs::write(output.join("result_time.rs"), format!("{cooldown};")).unwrap();
    let terminal = read("src/main.rs", "src/controls.rs");
    // Keep the wall-clock gap test in sync with the terminal's suspension
    // detector. Its tick timers and save destinations belong to the host.
    let suspended = section(&terminal, "if elapsed_since_save > ", "&& !matches!(");
    let suspended = suspended.strip_prefix("if ").unwrap();
    fs::write(output.join("suspended.rs"), suspended).unwrap();
    let select = read("src/main_helpers/update.rs", "src/profiles.rs");
    let slots = section(&select, "let has_create_slot = ", ";");
    fs::write(
        output.join("slots.rs"),
        format!("{{    {slots};has_create_slot}}"),
    )
    .unwrap();
    let loader = read("src/main_helpers/update.rs", "src/controls.rs");
    let surge_tally = section(
        &terminal,
        "fn tally_chrono_surge_events(",
        "/// Extract a meaningful save event",
    );
    let skip = section(
        &terminal,
        "// Run all remaining ticks headlessly",
        "if !debug_mode {",
    );
    let load = section(
        &loader,
        "fn load_character_for_game(",
        "/// Refresh the Time Vault browser",
    );
    let milestone = section(&terminal, "fn extract_save_event(", "fn main() ->");
    let after = section(
        &terminal,
        "// Resolve Deep missions that completed while offline",
        "play_screen_transition(",
    );
    let queue = section(
        &terminal,
        "// Queue discovery/encounter overlays",
        "last_tick = Instant::now();",
    );
    let forge = section(
        &terminal,
        "// Advance soulforge animation",
        "// Auto-save every 30 seconds",
    );
    for (file, code) in [
        ("tally", &*surge_tally),
        ("skip", &skip),
        ("milestone", &milestone),
        ("load", &load),
        ("resume", &after),
        // Both blocks end with the brace that closes the surrounding check.
        ("queue", queue.strip_suffix('}').unwrap()),
        ("forge", forge.strip_suffix('}').unwrap()),
    ] {
        let adapted = code.replace("crate::", "quest::");
        // Replace only the binary's save/history callback. A capture has no
        // account manager, but must still apply the identical forge resolution.
        let adapted = if file == "forge" {
            let moved = "Quest moved how a Soulforge attempt is saved";
            let (body, save) = adapted
                .split_once("// Persist changes and commit")
                .expect(moved);
            let (_, end) = save
                .split_once("pending_commit = Some(event);")
                .expect(moved);
            let tail = end.trim_start().strip_prefix('}').unwrap();
            format!("{body}needs_save = settled.is_some();{tail}")
        } else {
            adapted
        };
        let adapted = if matches!(file, "load" | "milestone" | "forge" | "tally") {
            adapted
        } else {
            format!("{{\n{adapted}\n}}")
        };
        fs::write(output.join(format!("{file}.rs")), adapted).unwrap();
    }
    let compiled = COMPILED.take().into_iter().collect::<Vec<_>>().join("\n");
    fs::write(output.join("upstream.txt"), compiled + "\n").unwrap();
}

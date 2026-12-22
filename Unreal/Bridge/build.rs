//! A few rules still live inside Quest's terminal loop. Compile those blocks
//! directly so that a change in the original cannot silently fork the balance.
//! If the loop is reorganized, fail the build until these boundaries are reviewed.
use std::{env, fs, path::PathBuf};

fn section<'a>(source: &'a str, start: &str, end: &str) -> &'a str {
    let pos = source
        .find(start)
        .unwrap_or_else(|| panic!("Quest moved {start}"));
    source[pos..]
        .split_once(end)
        .unwrap_or_else(|| panic!("Quest moved {end}"))
        .0
        .trim()
}

fn main() {
    let output = PathBuf::from(env::var_os("OUT_DIR").unwrap());
    println!("cargo:rerun-if-changed=../../src/main.rs");
    println!("cargo:rerun-if-changed=../../src/main_helpers/update.rs");
    // The art test enumerates the actual name tables, including the
    // dungeon suffixes private to the original random name generator.
    println!("cargo:rerun-if-changed=../../src/combat/enemy_generation.rs");
    let roster = fs::read_to_string("../../src/combat/enemy_generation.rs").unwrap();
    let lists = section(
        &roster,
        "fn get_zone_enemy_prefixes(",
        "/// Generates a zone-themed",
    );
    let dungeon = section(&roster, "let prefixes = [", "let prefix = prefixes[");
    fs::write(output.join("roster.rs"), format!("{lists}\nfn dungeon_words() -> (Vec<&'static str>,Vec<&'static str>,Vec<&'static str>) {{ {dungeon} (prefixes.to_vec(),roots.to_vec(),suffixes.to_vec()) }}")).unwrap();
    // Give the original board renderer the whole panel in Unreal. Leave
    // exploration, fishing and combat with the scene in the 3D viewport.
    println!("cargo:rerun-if-changed=../../src/ui/mod.rs");
    let ui = fs::read_to_string("../../src/ui/mod.rs").unwrap();
    let games = section(
        &ui,
        "fn draw_right_content(",
        "} else if let Some(ref session) = game_state.active_fishing",
    );
    fs::write(
        output.join("boards.rs"),
        format!(
            "{}\n}}}}}}}}",
            games
                .replace("crate::", "quest::")
                .replace("    achievements: &", "    _achievements: &")
        ),
    )
    .unwrap();
    // The original input handler owns this dismissal delay. The board uses
    // it only to show when the next keypress will return to the adventure.
    let input = "../../src/input/minigame_input.rs";
    println!("cargo:rerun-if-changed={input}");
    let handler = fs::read_to_string(input).unwrap();
    let cooldown = section(&handler, "const GAME_OVER_COOLDOWN:", ";");
    fs::write(output.join("result_time.rs"), format!("{cooldown};")).unwrap();
    let terminal = fs::read_to_string("../../src/main.rs").unwrap();
    // Keep the wall-clock gap test in sync with the terminal's suspension
    // detector. Its tick timers and save destinations belong to the host.
    let suspended = section(&terminal, "if elapsed_since_save > ", "&& !matches!(")
        .strip_prefix("if ")
        .unwrap();
    fs::write(output.join("suspended.rs"), suspended).unwrap();
    let loader = fs::read_to_string("../../src/main_helpers/update.rs").unwrap();
    let slots = loader
        .lines()
        .find(|s| s.trim().starts_with("let has_create_slot = "))
        .unwrap();
    fs::write(
        output.join("slots.rs"),
        format!("{{{slots}has_create_slot}}"),
    )
    .unwrap();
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
    )
    .strip_suffix('}')
    .unwrap();
    let forge = section(
        &terminal,
        "// Advance soulforge animation",
        "// Auto-save every 30 seconds",
    )
    .strip_suffix('}')
    .unwrap();
    for (file, code) in [
        ("tally", surge_tally),
        ("skip", skip),
        ("milestone", milestone),
        ("load", load),
        ("resume", after),
        ("queue", queue),
        ("forge", forge),
    ] {
        let adapted = code.replace("crate::", "quest::");
        // Replace only the binary's save/history callback. A capture has no
        // account manager, but must still apply the identical forge resolution.
        let adapted = if file == "forge" {
            let (body, save) = adapted.split_once("// Persist changes and commit").unwrap();
            let (_, end) = save
                .split_once("pending_commit = Some(soulforge_event);")
                .unwrap();
            let tail = end.trim_start().strip_prefix('}').unwrap();
            format!("{body}needs_save=true;{tail}")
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
}

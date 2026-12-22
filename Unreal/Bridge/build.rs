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
    let terminal = fs::read_to_string("../../src/main.rs").unwrap();
    let loader = fs::read_to_string("../../src/main_helpers/update.rs").unwrap();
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
        let adapted = if matches!(file, "load" | "milestone" | "forge") {
            adapted
        } else {
            format!("{{\n{adapted}\n}}")
        };
        fs::write(output.join(format!("{file}.rs")), adapted).unwrap();
    }
}

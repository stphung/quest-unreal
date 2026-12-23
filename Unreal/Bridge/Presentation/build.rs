//! Build metadata for the embedded presentation modules only. The terminal
//! build script watches .git/HEAD relative to its own crate. That file never
//! exists here, so reusing the watcher forces a full rebuild at every launch.
use std::{env, fs, path::PathBuf, process::Command};

fn stamp(key: &str, tool: &str, args: &[&str]) -> String {
    println!("cargo:rerun-if-env-changed={key}");
    env::var(key)
        .ok()
        .or_else(|| {
            Command::new(tool)
                .args(args)
                .output()
                .ok()
                .filter(|out| out.status.success())
                .map(|out| String::from_utf8_lossy(&out.stdout).trim().to_owned())
        })
        .filter(|s| !s.is_empty())
        .unwrap_or_else(|| String::from("unknown"))
}

fn main() {
    // Stamp the inputs actually being compiled. A new test movie, profile,
    // or progress report is unrelated to the player library.
    for source in ["build.rs", "Cargo.toml", "lib.rs", "../../../QuestCore/src"] {
        println!("cargo:rerun-if-changed={source}");
    }
    let commit = stamp("BUILD_COMMIT", "git", &["rev-parse", "--short=7", "HEAD"]);
    let date = stamp("BUILD_DATE", "date", &["+%Y-%m-%d"]);
    let dest = PathBuf::from(env::var_os("OUT_DIR").unwrap()).join("build_info.rs");
    fs::write(
        dest,
        format!(
            "pub const BUILD_COMMIT: &str = {commit:?};\npub const BUILD_DATE: &str = {date:?};\n"
        ),
    )
    .unwrap();
}

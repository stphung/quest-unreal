"""Headless Act 1 playtest. Run the real session with a private clock and save.

Build in an isolated copy so neither the playable dylib nor QuestCore/src/ ever contains
a clock override. Only clock reads in the private build are redirected.
"""
import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

import host  # Makes Windows read these files as UTF-8.

root = Path(__file__).resolve().parents[2]
base = root / "Unreal/Saved/Ascent"
base.mkdir(parents=True, exist_ok=True)
args = argparse.ArgumentParser(description=__doc__)
args.add_argument("--ticks", type=int, default=180_000_000)
args.add_argument("--resume", type=Path)
args.add_argument("--until", default="LaunchReady", choices=["Deep","Loom","Fracture","Signal","LaunchReady"])
args.add_argument("--build", action="store_true", help="build the private copy and stop, to see that it still compiles")
opts = args.parse_args()
work = base / "test-build"
work.mkdir(exist_ok=True)
cargo = ["cargo","test","--offline","--locked","--release","--manifest-path","Unreal/Bridge/Cargo.toml"]
run = None if opts.build else opts.resume.resolve() if opts.resume else Path(tempfile.mkdtemp(dir=base, prefix="run-"))
if run:
    assert run.parent == base and run.name.startswith("run-") and run.is_dir()
    print("Ascent playtest", run, flush=True)
# All of the bridge, because it also compiles files that are not Rust.
bridge_files = sorted(p.name for p in (root / "Unreal/Bridge").iterdir() if p.name != "target")
for rel in ["QuestCore/src", "QuestCore/build.rs", *(f"Unreal/Bridge/{name}" for name in bridge_files)]:
    target = root / rel
    for src in (target.rglob("*") if target.is_dir() else [target]):
        if not src.is_file():
            continue
        dest = work / src.relative_to(root)
        dest.parent.mkdir(parents=True, exist_ok=True)
        if src.suffix != ".rs":
            if not dest.exists() or dest.read_bytes() != src.read_bytes():
                shutil.copyfile(src, dest)
            continue
        code = src.read_text()
        if rel == "QuestCore/build.rs":
            # No Git repository is created in the disposable tree.
            code = code.replace("rerun-if-changed=.git/HEAD","rerun-if-changed=lib.rs")
        # build.rs also emits Rust that is compiled as part of the
        # bridge. The redirected clock lives in the Quest dependency,
        # including for Loom's generated time labels.
        bridge = rel in ("Unreal/Bridge/src", "Unreal/Bridge/build.rs")
        module = "quest" if bridge else "crate"
        code = re.sub(r"(?<![:\w])(?:(?:quest::)?chrono::)?Utc::now\(\)", module + "::playclock::utc()", code)
        if src.name == "minigame_input.rs":
            code = code.replace("std::time::Instant::now()", "crate::playclock::instant()")
        if src.name == "ascent.rs":
            code = re.sub(r"fn clock\(_ms: u64\) \{[^}]*\}", "use quest::playclock::clock;", code)
        if src == root / "Unreal/Bridge/Presentation/lib.rs":
            code += """
pub mod playclock {
    use std::{sync::atomic::{AtomicU64, Ordering}, time::{Duration, Instant}};
    static MS: AtomicU64 = AtomicU64::new(0);
    pub fn clock(ms: u64) { MS.store(ms, Ordering::Relaxed); }
    pub fn utc() -> chrono::DateTime<chrono::Utc> {
        chrono::DateTime::from_timestamp_millis(MS.load(Ordering::Relaxed) as i64).unwrap()
    }
    pub fn instant() -> Instant {
        static START: std::sync::OnceLock<Instant> = std::sync::OnceLock::new();
        *START.get_or_init(Instant::now) + Duration::from_millis(MS.load(Ordering::Relaxed))
    }
}
"""
        if not dest.exists() or dest.read_text() != code:
            dest.write_text(code)
env = {k: v for k, v in os.environ.items() if not k.startswith("QUEST_")}
# A shared target folder would put this private clock where Unreal and play.sh
# load the real library, and Cargo would not notice.
env["CARGO_TARGET_DIR"] = str(work / "Unreal/Bridge/target")
if opts.build:
    subprocess.run([*cargo, "--no-run"], check=True, cwd=work, env=env)
    print("The bridge builds with a private clock")
    raise SystemExit
env.update(QUEST_DIR=str(run / "Saved/QuestProfiles"), QUEST_UNREAL_SAVE="1",
           QUEST_ASCENT=str(run), QUEST_TICKS=str(opts.ticks), QUEST_UNTIL=opts.until)
subprocess.run([*cargo, "ascent::play", "--","--ignored","--exact","--nocapture"],
               check=True, cwd=work, env=env)

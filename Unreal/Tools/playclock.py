"""Build a private copy of the bridge whose wall clock a test controls.

Quest reads the wall clock in many places. A test that plays for weeks has to
move it. These functions copy QuestCore and the bridge into a throwaway tree and
redirect the clock reads there, so neither the library that people play nor
QuestCore/src ever contains a clock override.

ascent.py sets the time itself. deep_play.py lets real time run and skips ahead.
"""
from pathlib import Path
import re
import shutil

ROOT = Path(__file__).resolve().parents[2]
READ = re.compile(r"(?<![:\w])(?:(?:quest::)?chrono::)?Utc::now\(\)")

# ascent.py: the test driver sets every moment. Time never passes by itself.
MANUAL = """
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


def driven(path, code):
    """What ascent.py redirects besides Utc::now()."""
    if path.name == "minigame_input.rs":
        code = code.replace("std::time::Instant::now()", "crate::playclock::instant()")
    if path.name == "ascent.rs":
        code = re.sub(r"fn clock\(_ms: u64\) \{[^}]*\}", "use quest::playclock::clock;", code)
    return code


def redirect(code, module):
    return READ.sub(module + "::playclock::utc()", code)


def write(dest, code):
    if not dest.exists() or dest.read_text() != code:
        dest.write_text(code)


def mirror(work, clock, also, root=ROOT, extra=None):
    """Copy QuestCore and the bridge to `work`, with `clock` as quest::playclock.

    `also(path, code)` makes the changes of one test. It gets the path below the
    checkout. Unchanged files keep their time, so that Cargo builds only the rest.
    `extra` has the files that only the copy contains. With it, sources that have
    gone from the checkout also leave the copy.
    """
    # All of the bridge, because it also compiles files that are not Rust.
    bridge_files = sorted(p.name for p in (root / "Unreal/Bridge").iterdir() if p.name != "target")
    copied = set()
    for rel in ["QuestCore/src", "QuestCore/build.rs", *(f"Unreal/Bridge/{name}" for name in bridge_files)]:
        target = root / rel
        for src in (target.rglob("*") if target.is_dir() else [target]):
            if not src.is_file():
                continue
            path = src.relative_to(root)
            dest = work / path
            dest.parent.mkdir(parents=True, exist_ok=True)
            copied.add(path)
            if src.suffix != ".rs":
                if not dest.exists() or dest.read_bytes() != src.read_bytes():
                    shutil.copyfile(src, dest)
                continue
            code = src.read_text()
            if rel == "QuestCore/build.rs":
                # No Git repository is created in the disposable tree.
                code = code.replace("rerun-if-changed=.git/HEAD", "rerun-if-changed=lib.rs")
            # build.rs also emits Rust that is compiled as part of the
            # bridge. The redirected clock lives in the Quest dependency,
            # including for Loom's generated time labels.
            bridge = rel in ("Unreal/Bridge/src", "Unreal/Bridge/build.rs")
            code = also(path, redirect(code, "quest" if bridge else "crate"))
            if src == root / "Unreal/Bridge/Presentation/lib.rs":
                code += clock
            write(dest, code)
    if extra is None:
        return
    for path, code in extra.items():
        copied.add(Path(path))
        write(work / path, code)
    # A module that moved would otherwise exist twice.
    for folder in ("QuestCore/src", "Unreal/Bridge/src", "Unreal/Bridge/Presentation"):
        for old in list((work / folder).rglob("*")):
            if old.is_file() and old.relative_to(work) not in copied:
                old.unlink()

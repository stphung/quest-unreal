"""The private bridge library in which a tester can skip time in the Deep.

It is built from a copy of the sources, in Bridge/target/deep. The normal debug
and release libraries and the packages never contain it. See Tools/deep_clock.rs.
"""
from __future__ import annotations

from pathlib import Path
import re
import subprocess
import time

import bridge
import host
import playclock

HERE = Path(__file__).resolve().parent
TARGET = bridge.CRATE / "target/deep"
WORK = TARGET / "source"
LIBRARY = TARGET / "release" / host.LIBRARY

# These compare the clock with the times of files, which cannot be skipped, or
# belong to parts of the terminal that the bridge does not run.
FILE_TIMES = ("QuestCore/src/core/save_file.rs", "QuestCore/src/main_helpers/start_sync.rs",
              "Unreal/Bridge/src/cli_save.rs", "Unreal/Bridge/src/cli_save/")
WALL = ((re.compile(r"(?<![:\w])(?:std::time::)?SystemTime::now\(\)"), "system"),
        (re.compile(r"(?<![:\w])(?:(?:quest::)?chrono::)?Local::now\(\)"), "local"))
# A read of the wall clock that none of the patterns redirected.
LEFT = re.compile(r"\b(?:SystemTime|Local|Utc)::now\b")

# What the bridge itself needs, as {file: ((text that must be there once, its replacement), ...)}.
CHANGES = {
    "Unreal/Bridge/src/lib.rs": (
        ("mod receipt;\n", "mod receipt;\nmod skipping;\n"),
        ("        self.frame = CString::new(frame.to_string()).unwrap();\n",
         "        let mut frame = frame;\n        frame[\"playClock\"] = self.clock_view();\n"
         "        self.frame = CString::new(frame.to_string()).unwrap();\n"),
    ),
    "Unreal/Bridge/src/controls.rs": (
        # This library opens nothing but the copies made for it.
        ('        let personal = std::env::var("QUEST_PERSONAL_SAVE").as_deref() == Ok("1");\n',
         "        let personal = false;\n        if !quest::playclock::ready() {\n"
         '            failure::set("This library is for Tools/deep_play.py, which gives it a clock.");\n'
         "            return None;\n        }\n"),
        ("    pub fn input(&mut self, key: &str) {\n",
         "    pub fn input(&mut self, key: &str) {\n        if let Some(request) = key.strip_prefix(\"PlayClock:\") {\n"
         "            return self.play_clock(request);\n        }\n"),
        ("    pub(super) fn resume_from_sleep(&mut self) -> bool {\n",
         "    pub(super) fn resume_from_sleep(&mut self) -> bool {\n        self.follow_clock();\n"),
    ),
}


def parts(text=None):
    """The two modules in deep_clock.rs: Quest's clock and the bridge's skipping."""
    text = text if text is not None else (HERE / "deep_clock.rs").read_text()
    _, clock = text.split("// PRESENTATION: becomes quest::playclock.\n")
    return clock.split("// BRIDGE: becomes the module `skipping` of the bridge.\n")


def private(path, code):
    """Everything that makes the copy of one file differ from the original, besides Utc::now()."""
    name = path.as_posix()
    if not name.startswith(FILE_TIMES):
        module = "crate" if name.startswith(("QuestCore/", "Unreal/Bridge/Presentation")) else "quest"
        for pattern, clock in WALL:
            code = pattern.sub(f"{module}::playclock::{clock}()", code)
        # Quest's tests and programs are not in the library.
        if LEFT.search(code) and not name.startswith("QuestCore/src/bin/"):
            raise SystemExit(f"{name} reads the wall clock in a way that Tools/deep_library.py does not redirect")
    for old, new in CHANGES.get(name, ()):
        if code.count(old) != 1:
            raise SystemExit(f"{name} changed. Review CHANGES in Tools/deep_library.py. It looks for:\n{old}")
        code = code.replace(old, new)
    return code


def build(quiet=False):
    """Copy what changed, and let Cargo decide what to compile. Returns the library."""
    clock, skipping = parts()
    playclock.mirror(WORK, "\n" + clock, private, extra={"Unreal/Bridge/src/skipping.rs": skipping})
    start = time.monotonic()
    env = {k: v for k, v in bridge.cargo_environment().items() if not k.startswith("QUEST_")}
    env.pop("CARGO_TARGET_DIR", None)
    # These sources have a different clock even when Cargo sees the same crate and features.
    env["CARGO_BUILD_BUILD_DIR"] = str(TARGET)
    # The redirected reads leave imports behind that nothing uses.
    env["RUSTFLAGS"] = "-Aunused_imports"
    subprocess.run(["cargo", "build", "--quiet", "--release", "--locked", "--manifest-path",
                    str(WORK / "Unreal/Bridge/Cargo.toml"), "--target-dir", str(TARGET)], cwd=WORK, env=env, check=True)
    if not quiet and time.monotonic() - start > 5:
        print(f"Built the private library in {time.monotonic() - start:.0f} s", flush=True)
    return LIBRARY


def load():
    return bridge.load(path=build())


if __name__ == "__main__":
    build()
    print("The library for playtests of the Deep builds with a clock that can be skipped")

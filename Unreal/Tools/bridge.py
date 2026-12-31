"""Build and load the Quest bridge the way the game does, for tools that drive it directly.

The function types come from the exports in Bridge/src/lib.rs. Tools/contract.py
writes the same ones into the C++ header, so neither side can drift from Rust.
"""
from __future__ import annotations

import ctypes
import os
from pathlib import Path
import re
import subprocess
from typing import NamedTuple

import host

ROOT = Path(__file__).resolve().parents[1]
CRATE = ROOT / "Bridge"
# Exported by Bridge/src/debug.rs, so it is in every library that has the playtest tools.
PLAYTEST_MARK = "quest_playtest_tools"
EXPORT = re.compile(r'pub (?:unsafe )?extern "C" fn (quest_\w+)\((.*?)\)(?: -> ([^{]+?))? \{', re.S)
# Each Rust type that may cross the boundary, in C++ and in Python.
TYPES = {
    None: ("void", None),
    "*mut Session": ("void *", ctypes.c_void_p),
    "*const c_char": ("const char *", ctypes.c_char_p),
    "u64": ("uint64", ctypes.c_uint64),
}


class Export(NamedTuple):
    name: str
    arguments: tuple
    result: str | None


def exports(text=None):
    text = text if text is not None else (CRATE / "src/lib.rs").read_text(encoding="utf-8")
    found = []
    for name, arguments, result in EXPORT.findall(text):
        types = tuple(a.split(":", 1)[1].strip() for a in arguments.split(",") if a.strip())
        result = result.strip() or None
        for kind in (*types, result):
            if kind not in TYPES:
                raise SystemExit(f"{name} passes `{kind}`. Add its C++ and Python types to Tools/bridge.py")
        found.append(Export(name, types, result))
    if len(found) != text.count('extern "C" fn'):
        raise SystemExit("Tools/bridge.py could not read every export in Bridge/src/lib.rs")
    return found


def fingerprint(data):
    """FNV-1a, as in quest_contract."""
    value = 0xCBF29CE484222325
    for byte in data:
        value = (value ^ byte) * 0x100000001B3 & (1 << 64) - 1
    return value


def cargo_environment(**more):
    """The macOS python3 sets a few compiler paths. With them, Cargo rebuilds
    everything here, and again at the next play.sh."""
    # Share feature-aware intermediates only within this checkout. --target-dir
    # still controls which final library each launcher can load. A second tree
    # can have different sources with the same crate name, version and features.
    env = {k: v for k, v in os.environ.items() if k not in ("SDKROOT", "CPATH", "LIBRARY_PATH")}
    env.update(CARGO_BUILD_BUILD_DIR=str(CRATE / "target"))
    env.update(more)
    env.update(host.rust_cache(env, ROOT.parent))
    return env


def build(release=False, viewport=False, playtest=False):
    """Build the library where Unreal loads it, so that no tool tests an old one."""
    target = CRATE / "target" / ("viewport" if viewport else "playtest" if playtest else "")
    command = ["cargo", "build", "--quiet", "--locked", "--manifest-path", str(CRATE / "Cargo.toml"),
               "--target-dir", str(target)]
    command += ["--release"] if release else []
    command += ["--features", "viewport-tests"] if viewport else ["--features", "playtest"] if playtest else []
    subprocess.run(command, env=cargo_environment(), check=True)
    return target / ("release" if release else "debug") / host.LIBRARY


def load(release=False, path=None):
    """Load a finished library, or build this checkout's first, with typed functions."""
    library = ctypes.CDLL(str(path or build(release)))
    for export in exports():
        function = getattr(library, export.name)
        function.argtypes = [TYPES[kind][1] for kind in export.arguments]
        function.restype = TYPES[export.result][1]
    if library.quest_contract() != fingerprint((CRATE / "frame.contract").read_bytes()):
        raise SystemExit(f"{library._name} was not built from this checkout")
    return library

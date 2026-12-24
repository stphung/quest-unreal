"""Build and load the Quest bridge the way the game does, for tools that drive it directly.

The function types come from the exports in Bridge/src/lib.rs. Tools/contract.py
writes the same ones into the C++ header, so neither side can drift from Rust.
"""
from __future__ import annotations

import ctypes
import json
from pathlib import Path
import re
import subprocess
from typing import NamedTuple

ROOT = Path(__file__).resolve().parents[1]
CRATE = ROOT / "Bridge"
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
    text = text if text is not None else (CRATE / "src/lib.rs").read_text()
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


def load(release=False, viewport=False):
    """Build the library from the current source, then load it with typed functions."""
    target = CRATE / "target" / ("viewport" if viewport else "")
    command = ["cargo", "build", "--quiet", "--locked", "--manifest-path", str(CRATE / "Cargo.toml"),
               "--target-dir", str(target)]
    command += ["--release"] if release else []
    command += ["--features", "viewport-tests"] if viewport else []
    subprocess.run(command, check=True)
    library = ctypes.CDLL(str(target / ("release" if release else "debug") / "libquest_bridge.dylib"))
    for export in exports():
        function = getattr(library, export.name)
        function.argtypes = [TYPES[kind][1] for kind in export.arguments]
        function.restype = TYPES[export.result][1]
    if library.quest_contract() != fingerprint((CRATE / "frame.contract").read_bytes()):
        raise SystemExit(f"{library._name} was not built from this checkout")
    return library


def frame(library, data):
    """Read a returned frame, or explain why the bridge returned none."""
    if data is None:
        raise RuntimeError(f"The bridge returned no frame. {library.quest_error().decode()}")
    return json.loads(data)

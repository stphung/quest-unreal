"""Write the licenses of the open-source code and the font that players receive.

The list comes from the same Cargo.lock as the library in the package, so it can't
miss a crate that was added later. release.py puts it beside the game.
"""
from __future__ import annotations

import json
from pathlib import Path
import subprocess

import bridge

NAME = "Third-party notices.txt"
FONT = bridge.ROOT / "Content/Slate/Fonts/Spectral/OFL.txt"
LICENSES = ("licen", "copying", "copyright", "notice", "unlicense")
CODE = (".rs", ".c", ".h", ".py", ".html", ".json", ".toml")
# Epic's license asks for this wording. Compare it with the current license before a public release.
UNREAL = ("Quest uses Unreal® Engine. Unreal® is a trademark or registered trademark of Epic Games, Inc. in the "
          "United States of America and elsewhere. Unreal® Engine, Copyright 1998-{year}, Epic Games, Inc. "
          "All rights reserved.")


def shipped(metadata):
    """The crates linked into the library, without build tools, tests and macros that run only on this computer.

    A crate named -src holds C code, such as OpenSSL. Cargo calls it a build tool, but its code ends up in the library.
    """
    packages = {package["id"]: package for package in metadata["packages"]}
    nodes = {node["id"]: node for node in metadata["resolve"]["nodes"]}
    found, waiting = set(), [metadata["resolve"]["root"]]
    while waiting:
        name = waiting.pop()
        if name in found or any("proc-macro" in target["kind"] for target in packages[name]["targets"]):
            continue
        found.add(name)
        waiting += [link["pkg"] for link in nodes[name]["deps"]
                    if any(kind["kind"] is None for kind in link["dep_kinds"])
                    or packages[link["pkg"]]["name"].endswith("-src")]
    # A crate without a source is part of Quest.
    return sorted((packages[name] for name in found if packages[name]["source"]),
                  key=lambda package: (package["name"], package["version"]))


def texts(package):
    """A crate's own licenses, and those of a C library that it carries one folder down."""
    root = Path(package["manifest_path"]).parent
    files = [path for path in sorted([*root.glob("*"), *root.glob("*/*")]) if path.is_file()
             and path.name.lower().startswith(LICENSES) and path.suffix.lower() not in CODE]
    if package.get("license_file") and root / package["license_file"] not in files:
        files.append(root / package["license_file"])
    return [tidy(path) for path in files]


def tidy(path):
    # Copies that differ only in spaces at the end of a line are one license.
    lines = path.read_text(encoding="utf-8", errors="replace").strip().splitlines()
    return "\n".join(line.rstrip() for line in lines)


def compose(packages, year):
    rule = "=" * 78
    parts = ["Third-party notices for Quest", UNREAL.format(year=year),
             "The Spectral typeface is used under the SIL Open Font License, which is below.",
             "The Rust standard library, copyright the Rust Project contributors, is used under the MIT License or the "
             "Apache License 2.0. Both are below. https://github.com/rust-lang/rust",
             "Quest's rules library is written in Rust and contains the open-source packages below. "
             "Each one's source is at the address beside it."]
    users, bare = {}, []
    for package in packages:
        label = f"{package['name']} {package['version']}"
        found = texts(package)
        if not found:
            bare.append(label)
        for text in found:
            users.setdefault(text, []).append(label)
    if bare:
        raise RuntimeError("These crates came without a license file. Add theirs by hand: " + ", ".join(bare))
    parts.append("\n".join(f"{p['name']} {p['version']} · {p['license'] or 'see below'} · "
                           f"{p['repository'] or 'https://crates.io/crates/' + p['name']}" for p in packages))
    parts.append(f"{rule}\nSpectral\n{rule}\n\n{FONT.read_text(encoding='utf-8').strip()}")
    parts += [f"{rule}\n{', '.join(labels)}\n{rule}\n\n{text}" for text, labels in users.items()]
    return "\n\n".join(parts) + "\n"


def write(folder, triple, year):
    result = subprocess.run(["cargo", "metadata", "--format-version", "1", "--locked", "--filter-platform", triple,
                             "--manifest-path", str(bridge.CRATE / "Cargo.toml")],
                            stdout=subprocess.PIPE, check=True)
    packages = shipped(json.loads(result.stdout))
    # The marker lets Windows' Notepad recognize the encoding.
    (folder / NAME).write_text(compose(packages, year), encoding="utf-8-sig", newline="\n")
    return packages

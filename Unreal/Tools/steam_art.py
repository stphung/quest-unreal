#!/usr/bin/env python3
"""Check a folder of Steam artwork against the sizes that Valve asks for.

  steam_art.py FOLDER             what a Playtest's review needs
  steam_art.py FOLDER --store     everything for a public store page too

Name each picture as in the lists below, with .png or .jpg. Keep the folder out of
Git. The sizes are Valve's, read on December 29, 2026. Compare them with the pages
in Unreal/RELEASING.md before you send anything. A person must still judge the art.
"""
from __future__ import annotations

import argparse
from pathlib import Path
import struct
import sys

import host  # noqa: F401, reads and writes UTF-8 on Windows

# Every Steam app needs these, a Playtest too.
LIBRARY = {"library_capsule": (600, 900), "library_header": (920, 430), "library_hero": (3840, 1240)}
STORE = {"header_capsule": (920, 430), "small_capsule": (462, 174), "main_capsule": (1232, 706),
         "vertical_capsule": (748, 896)}
SHOTS = 5


def measure(path):
    """Width, height and whether it can be transparent, from the start of a PNG or JPEG."""
    data = path.read_bytes()
    if data.startswith(b"\x89PNG\r\n\x1a\n"):
        return (*struct.unpack_from(">2I", data, 16), data[25] in (4, 6) or b"tRNS" in data[:4096])
    if data.startswith(b"\xff\xd8"):
        at = 2
        while at + 9 < len(data) and data[at] == 0xff:
            kind, length = data[at + 1], struct.unpack_from(">H", data, at + 2)[0]
            if 0xc0 <= kind <= 0xcf and kind not in (0xc4, 0xc8, 0xcc):
                height, width = struct.unpack_from(">2H", data, at + 5)
                return width, height, False
            at += 2 + length
    raise ValueError("is not a PNG or JPEG picture")


def judge(folder, store=False):
    """Yield each item with what is wrong with it, or nothing."""
    def find(name):
        return next((path for kind in (".png", ".jpg", ".jpeg") for path in [folder / (name + kind)] if path.is_file()), None)

    def check(name, rule):
        path = find(name)
        if not path:
            return name, "is missing"
        try:
            return name, rule(*measure(path))
        except (ValueError, struct.error) as error:
            return name, str(error)

    def exact(*size):
        return lambda width, height, clear: None if (width, height) == size else \
            f"is {width} × {height}. Steam needs {size[0]} × {size[1]}"

    def logo(width, height, clear):
        if not clear:
            return "needs a transparent background"
        if width > 1280 or height > 720 or (width != 1280 and height != 720):
            return f"is {width} × {height}. Make it 1280 wide or 720 tall, and no larger"

    def square(width, height, clear):
        if width != height or width not in (256, 512):
            return f"is {width} × {height}. Steam needs 256 × 256 or 512 × 512"

    yield from (check(name, exact(*size)) for name, size in LIBRARY.items())
    yield check("library_logo", logo)
    yield check("shortcut_icon", square)
    mac = folder / "mac_icon.icns"
    yield "mac_icon", None if mac.is_file() and mac.read_bytes()[:4] == b"icns" else "needs mac_icon.icns"
    if not store:
        return
    yield from (check(name, exact(*size)) for name, size in STORE.items())
    shots = sorted(path for path in (folder / "screenshots").glob("*") if path.suffix.lower() in (".png", ".jpg", ".jpeg"))
    yield "screenshots", None if len(shots) >= SHOTS else f"has {len(shots)}. Steam needs at least {SHOTS}"
    for path in shots:
        try:
            width, height, _ = measure(path)
        except (ValueError, struct.error) as error:
            yield f"screenshots/{path.name}", str(error)
            continue
        good = width >= 1920 and height >= 1080 and width * 9 == height * 16
        yield f"screenshots/{path.name}", None if good else f"is {width} × {height}. Steam needs 16:9, 1920 × 1080 or more"


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--store", action="store_true", help="check what a public store page needs too")
    args = parser.parse_args(argv)
    results = list(judge(args.folder, args.store))
    for name, fault in results:
        print(f"{'FAIL' if fault else 'PASS'}  {name} {fault or ''}".rstrip())
    return 1 if any(fault for _, fault in results) else 0


if __name__ == "__main__":
    sys.exit(main())

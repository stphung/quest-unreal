#!/usr/bin/env python3
"""Draw Quest's app icon from the sunrise crest on the Sunny Fields screen.

  icon.py                 rebuild the Windows and Mac icons that Unreal packages
  icon.py steam FOLDER    also write the icons that Steamworks asks for

The shapes and dyes are the ones in Enamel.cpp and Challenges.h. Change the crest
there first, then here. It needs only Python.
"""
from __future__ import annotations

from concurrent.futures import ProcessPoolExecutor
from hashlib import sha256
import json
from math import cos, hypot, pi, sin
from pathlib import Path
import struct
import sys
import zlib

import host  # noqa: F401, reads and writes UTF-8 on Windows

BUILD = Path(__file__).resolve().parents[1] / "Build"
WINDOWS = BUILD / "Windows/Application.ico"
# Unreal compiles the project's own catalog in place of the engine's, under this name.
MAC = BUILD / "Mac/Resources/Assets.xcassets"
# The sizes that a Mac asks for, each at one and two pixels per point.
POINTS = (16, 32, 128, 256, 512)
ICO = (16, 24, 32, 48, 64, 128, 256)
# Below this a wing or a pin is less than a pixel wide, so show only the sun.
SMALL = 48
TAU = 2 * pi


def source():
    """What the committed icons carry, to show that this file drew them."""
    return sha256(Path(__file__).read_bytes().replace(b"\r\n", b"\n")).hexdigest()


# Dyes. Blending happens in display values, as the game's canvas does.

def dye(value, alpha=1.):
    return ((value >> 16) / 255, (value >> 8 & 255) / 255, (value & 255) / 255, alpha)


def fade(color, alpha):
    return (*color[:3], alpha)


def mix(one, two, part):
    return tuple(a + (b - a) * part for a, b in zip(one, two))


COPPER, BRONZE, HIGH, EDGE, PATINA, GLASS = map(dye, (0x965635, 0x6e442e, 0xffdf92, 0xd8964e, 0x372433, 0x1e4356))
IVORY, NIGHT, COAL, BRASS, SUN, SEA = map(dye, (0xfff2cf, 0x081120, 0x060b12, 0xbe8341, 0xffd780, 0x66dfdf))


def ray(angle, length=1.):
    return cos(angle) * length, sin(angle) * length


def add(*points):
    return sum(p[0] for p in points), sum(p[1] for p in points)


class Drawing:
    """The few shapes of Trials::Board and QuestEnamel that the crest uses."""

    def __init__(self):
        self.triangles = []

    def tri(self, a, b, c, ink, second=None, third=None):
        self.triangles.append(((a, b, c), (ink, second or ink, third or ink)))

    def plane(self, a, b, c, d, top, bottom):
        self.tri(a, b, c, top, top, bottom)
        self.tri(a, c, d, top, bottom, bottom)

    def fan(self, center, rx, ry, core, rim, steps=56):
        for i in range(steps):
            (x, y), (u, v) = ray(i * TAU / steps), ray((i + 1) * TAU / steps)
            self.tri(center, add(center, (x * rx, y * ry)), add(center, (u * rx, v * ry)), core, rim, rim)

    def disc(self, center, radius, ink):
        self.fan(center, radius, radius, ink, ink, 96)

    def light(self, center, rx, ry, ink):
        self.fan(center, rx, ry, ink, fade(ink, 0))

    def beam(self, start, end, width, first, last):
        x, y = end[0] - start[0], end[1] - start[1]
        side = -y / hypot(x, y) * width / 2, x / hypot(x, y) * width / 2
        back = -side[0], -side[1]
        self.plane(add(start, back), add(start, side), add(end, side), add(end, back), first, last)

    def spear(self, root, end, width, metal):
        x, y = end[0] - root[0], end[1] - root[1]
        side = -y / hypot(x, y) * width / 2, x / hypot(x, y) * width / 2
        ridge = root[0] + x * .26, root[1] + y * .26
        self.tri(root, add(ridge, side), end, BRONZE, metal, mix(metal, HIGH, .65))
        self.tri(root, end, (ridge[0] - side[0], ridge[1] - side[1]), PATINA, metal, mix(metal, BRONZE, .73))

    def band(self, center, radius, width, metal, count=96):
        for i in range(count):
            one, two = ray(i * TAU / count, radius), ray((i + 1) * TAU / count, radius)
            normal = ray((i + .5) * TAU / count)
            key = normal[0] * -.41 + normal[1] * -.91
            color = mix(BRONZE, metal, .16 + .59 * max(0, key) + .47 * max(0, -key) ** 4)
            inner = 1 - width / radius
            self.plane(add(center, one), add(center, two), add(center, (two[0] * inner, two[1] * inner)),
                       add(center, (one[0] * inner, one[1] * inner)),
                       mix(color, IVORY, .31 * max(0, key)), mix(color, PATINA, .38))

    def gem(self, center, radius, ink):
        x, y = center
        core = x - radius * .15, y - radius * .19
        west, north, east, south = (x - radius, y), (x, y - radius), (x + radius, y), (x, y + radius)
        self.tri(core, west, north, mix(ink, IVORY, .56 if ink != COAL else 0))
        self.tri(core, north, east, ink)
        self.tri(core, east, south, mix(ink, NIGHT, .64))
        self.tri(core, south, west, mix(ink, NIGHT, .28))

    def pin(self, center, radius, hue):
        self.gem(center, radius + 1.65, COAL)
        self.gem(center, radius, BRASS)
        self.gem(center, radius * .72, hue)


def crest(small=False):
    """QuestEnamel::Dawn, centered on 0, 0. A small icon leaves out the wings and pins."""
    art = Drawing()
    if not small:
        art.light((0, 3), 63, 55, fade(COAL, .78))
        for side in (-1, 1):
            for i in range(3):
                art.spear((26 * side, 7 - i * 7), (side * (41 + i * 4), -i * 10), 9, EDGE if i == 2 else COPPER)
    art.disc((0, 2), 39, COAL)
    art.band((0, 0), 37, 4.6, HIGH)
    art.disc((0, 0), 32, dye(0x0d243a))
    art.light((0, 5), 35, 27, dye(0xff751d, .58))
    horizon = 0, 6
    for i in range(-4, 5):
        angle, odd = -TAU / 4 + i * .356, i % 2
        art.spear(add(horizon, ray(angle, 16)), add(horizon, ray(angle, 35 if i == 0 else 26 if odd else 30)),
                  3.8 if odd else 6.4, EDGE if odd else SUN)
    art.disc(horizon, 14.8, COPPER)
    art.disc(horizon, 13.2, dye(0xffb73f))
    art.light((0, 0), 11, 8, IVORY)
    # The indigo lower half is the river below the rising sun.
    for i in range(18):
        one, two = (ray(.2 + (i + n) * (TAU / 2 - .4) / 18, 31) for n in (0, 1))
        art.tri(horizon, one, two, GLASS, NIGHT, NIGHT)
    art.beam((-30, 6), (30, 6), 2.4, HIGH, EDGE)
    for i in range(3):
        y, half = 11 + i * 4.5, 20 - 5 * i
        art.beam((-half, y), (half, y), 1.65, GLASS, SEA if i else HIGH)
    if not small:
        art.pin((0, 34), 6, SEA)
        art.pin((0, -34), 5, SUN)
    return art


# Pixels. Each is red, green, blue and alpha, already multiplied by its alpha.

def tile(size, inset, corner):
    """A rounded night sky, dawn-lit from below. It keeps the crest readable on any desktop."""
    rows, low, high = [], size * inset, size * (1 - inset)
    radius = (high - low) * corner
    for y in range(size):
        t = min(1., max(0., (y + .5 - low) / (high - low)))
        top, middle, bottom = dye(0x0b1a30), dye(0x173a5c), dye(0x2b4a5e)
        r, g, b, _ = mix(top, middle, t * 1.6) if t < .625 else mix(middle, bottom, (t - .625) / .375)
        dy = max(low + radius - y - .5, y + .5 - high + radius, 0)
        middle_alpha = min(1., max(0., radius + .5 - dy))
        row = [(r * middle_alpha, g * middle_alpha, b * middle_alpha, middle_alpha)] * size
        # Only the two rounded ends of a row differ from its middle.
        for x in range(min(size // 2, int(low + radius) + 2)):
            alpha = min(1., max(0., radius + .5 - hypot(max(low + radius - x - .5, 0), dy)))
            row[x] = row[size - 1 - x] = r * alpha, g * alpha, b * alpha, alpha
        rows.append(row)
    return rows


def paint(rows, art, scale):
    """Lay each triangle over what is below it."""
    size = len(rows)
    for corners, inks in art.triangles:
        (ax, ay), (bx, by), (cx, cy) = ((x * scale + size / 2, y * scale + size / 2) for x, y in corners)
        area = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay)
        if abs(area) < 1e-9:
            continue
        flat = inks[0] == inks[1] == inks[2]
        for y in range(max(0, int(min(ay, by, cy))), min(size, int(max(ay, by, cy)) + 1)):
            cuts, v = [], y + .5
            for (x0, y0), (x1, y1) in (((ax, ay), (bx, by)), ((bx, by), (cx, cy)), ((cx, cy), (ax, ay))):
                if (y0 <= v) != (y1 <= v):
                    cuts.append(x0 + (v - y0) * (x1 - x0) / (y1 - y0))
            if len(cuts) != 2:
                continue
            # A pixel belongs to the triangle that holds its center, so neighbors never overlap.
            first, last = (max(0, min(size, int(cut + .5))) for cut in sorted(cuts))
            row = rows[y]
            for x in range(first, last):
                if flat:
                    r, g, b, a = inks[0]
                else:
                    u = x + .5
                    second = ((u - ax) * (cy - ay) - (cx - ax) * (v - ay)) / area
                    third = ((bx - ax) * (v - ay) - (u - ax) * (by - ay)) / area
                    one = 1 - second - third
                    r, g, b, a = (p * one + q * second + s * third for p, q, s in zip(*inks))
                under = row[x]
                keep = 1 - a
                row[x] = r * a + under[0] * keep, g * a + under[1] * keep, b * a + under[2] * keep, a + under[3] * keep


def shrink(rows, factor):
    share, small = 1 / factor ** 2, []
    for y in range(0, len(rows), factor):
        # Add up the rows of each block, then its columns.
        columns = [tuple(map(sum, zip(*column))) for column in zip(*rows[y:y + factor])]
        small.append([tuple(share * part for part in map(sum, zip(*columns[x:x + factor])))
                      for x in range(0, len(columns), factor)])
    return small


def draw(size, inset=0., corner=.18, detail=None):
    """An icon as rows of straight 8-bit colors."""
    detail = detail or (8 if size <= 64 else 4 if size <= 256 else 2)
    small = size < SMALL
    rows = tile(size * detail, inset, corner)
    # The crest is 80 units tall. The wings are 106 wide.
    paint(rows, crest(small), size * detail * (1 - 2 * inset) * (.92 / 80 if small else .88 / 106))
    result = []
    for row in shrink(rows, detail):
        line = bytearray()
        for r, g, b, a in row:
            line += bytes([*(round(255 * min(1, part / a)) if a > 1e-6 else 0 for part in (r, g, b)), round(255 * min(1, a))])
        result.append(bytes(line))
    return result


# Files

def png(rows):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    size = len(rows)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">2I5B", size, size, 8, 6, 0, 0, 0))
            + chunk(b"tEXt", b"Source\0" + source().encode())
            + chunk(b"IDAT", zlib.compress(b"".join(b"\0" + row for row in rows), 9)) + chunk(b"IEND", b""))


def bitmap(rows):
    """The older form that Windows wants for every size but the largest."""
    size = len(rows)
    pixels = b"".join(bytes(row[x + n] for x in range(0, size * 4, 4) for n in (2, 1, 0, 3)) for row in reversed(rows))
    mask = bytes((size + 31) // 32 * 4 * size)
    return struct.pack("<3I2H6I", 40, size, size * 2, 1, 32, 0, len(pixels) + len(mask), 0, 0, 0, 0) + pixels + mask


def ico(images):
    head, body = struct.pack("<3H", 0, 1, len(images)), b""
    for size, data in images:
        head += struct.pack("<4B2H2I", size % 256, size % 256, 0, 0, 1, 32, len(data), 6 + 16 * len(images) + len(body))
        body += data
    return head + body


def unpack_ico(data):
    """The images inside an icon file, by size."""
    images = {}
    for i in range(struct.unpack_from("<H", data, 4)[0]):
        width, _, _, _, _, _, length, start = struct.unpack_from("<4B2H2I", data, 6 + 16 * i)
        images[width or 256] = data[start:start + length]
    return images


def icns(pictures):
    kinds = {16: b"icp4", 32: b"icp5", 128: b"ic07", 256: b"ic08", 512: b"ic09", 1024: b"ic10"}
    body = b"".join(kinds[size] + struct.pack(">I", len(data) + 8) + data for size, data in pictures.items() if size in kinds)
    return b"icns" + struct.pack(">I", len(body) + 8) + body


def write(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data if isinstance(data, bytes) else (json.dumps(data, indent=2) + "\n").encode())
    print(path)


# Apple's grid leaves a margin around the tile, and rounds it more.
MAC_TILE = 100 / 1024, .225


def build(steam=None):
    """Draw every size at once, each on its own processor."""
    info = dict(author="xcode", version=1)
    icons = MAC / "AppIcon.appiconset"
    with ProcessPoolExecutor() as pool:
        # The largest take the longest, so they start first.
        mac = {size: pool.submit(draw, size, *MAC_TILE)
               for size in sorted({p * s for p in POINTS for s in (1, 2)}, reverse=True)}
        shortcut = pool.submit(draw, 512) if steam else None
        windows = {size: pool.submit(draw, size) for size in ICO}
        pictures = {size: png(rows.result()) for size, rows in mac.items()}
        write(WINDOWS, ico([(size, (png if size == 256 else bitmap)(rows.result())) for size, rows in windows.items()]))
        if steam:
            # Steam makes its own small community icon from the first of these.
            write(steam / "shortcut_icon.png", png(shortcut.result()))
            write(steam / "mac_icon.icns", icns(pictures))
    write(MAC / "Contents.json", dict(info=info))
    write(icons / "Contents.json", dict(info=info, images=[
        dict(filename=f"icon_{points * scale}.png", idiom="mac", scale=f"{scale}x", size=f"{points}x{points}")
        for points in POINTS for scale in (1, 2)]))
    for size, data in pictures.items():
        write(icons / f"icon_{size}.png", data)


if __name__ == "__main__":
    arguments = sys.argv[1:]
    if arguments and (len(arguments) != 2 or arguments[0] != "steam"):
        sys.exit(__doc__)
    build(Path(arguments[1]) if arguments else None)

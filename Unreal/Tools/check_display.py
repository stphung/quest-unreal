#!/usr/bin/env python3
"""Exercise the Windows display, timing and recommendation controls in a disposable DX12 game."""
import argparse
from collections import namedtuple
import math
import shutil
from statistics import median

from check_controller import targets
from check_window import EARLIER, close, display, open_display, step
import host
from playtest import ROOT, disposable

GRAPHICS = "press Menu:Tab:1"
Frame = namedtuple("Frame", "index time fps ms gpu scale sharpness focus budget counter flip")


def percentile95(values):
    return sorted(values)[math.ceil(.95 * len(values)) - 1]


def measure(text, name, count):
    """Frame intervals include waits. The detailed counter and GPU cost are separate observations."""
    mark = f"Quest timing {name} "
    rows = [tuple(map(float, line.partition(mark)[2].split())) for line in text.splitlines() if mark in line]
    assert len(rows) == count and count > 1, (name, len(rows))
    for row in rows:
        assert len(row) == 11 and all(map(math.isfinite, row)), row
        assert row[2] > 0 and row[3] > 0 and row[4] >= 0 and row[10] >= 0, row
    rows = [Frame(*r) for r in rows]
    times, flips = [], []
    for a, b in zip(rows, rows[1:]):
        assert b.index == a.index + 1 and b.time > a.time, (name, a, b)
        times.append((b.time - a.time) * 1000)
        # The RHI keeps the previous input-to-flip value when it has no
        # new match. Exclude the first read and repeated or missing values.
        if b.flip > 0 and b.flip != a.flip:
            flips.append(b.flip)
    scale = [r.scale for r in rows]
    gpu = [r.gpu for r in rows if r.gpu > 0]
    print(name, f"{len(times) * 1000 / sum(times):.1f} rendered/s, {percentile95(times):.2f} ms p95,",
          f"estimated world {min(scale):g}–{max(scale):g}%,",
          f"GPU {median(gpu):.2f} ms median," if gpu else "GPU unavailable,",
          f"{len(flips)} changing input-to-flip readings, {median(flips):.2f} ms median" if flips
          else "input-to-flip unavailable", flush=True)
    return rows


def sample(game, name, count=121):
    folder = game.send(["wait 1", *([f"timing {name}"] * count), "wait 0.2"])
    return measure((folder / "game.log").read_text(errors="replace"), name, count)


def shot(game, folder, name):
    game.shot(name)
    folder.mkdir(exist_ok=True, parents=True)
    shutil.copy2(game.home / "Shots" / f"{name}.png", folder / f"{name}.png")


def check(game, window=False, expected_hz=None):
    settings = game.home / "Graphics.ini"
    settings.write_text(EARLIER.replace("VSync=1", "VSync=0"), encoding="utf-8")
    output = ROOT / "Saved/Screenshots/Display" / ("Window" if window else "Offscreen")
    options = ["-dx12", "-NoSplash", "-nosound"]
    game.start(window, options, settings)
    game.send(["type Laurel", "key Enter", "key Enter"])
    game.skip_opening()
    open_display(game)
    game.send([step("ShowFrameRate", -1)])
    start = display(game)
    hz = start["screen"][1]
    print("Window", start["window"], "active Hz", hz, flush=True)
    if not window:
        assert hz == 0, start
    if expected_hz is not None:
        assert hz == expected_hz, start
    for cap in (-1, 0, 30, 60, 120):
        game.send([step("FrameLimit", 1)])
        state = display(game)
        effective = (hz or 60) if cap == -1 else cap
        assert state["frames"] == (effective, cap, cap), state
        rows = sample(game, "Match" if cap == -1 else f"Cap{cap}", 61)
        assert all(r.counter == 2 and r.sharpness == .73 for r in rows)
        if cap == -1:
            shot(game, output, "Match")
    game.send([step("VSync", 1), GRAPHICS, "press Menu:Choose:ResolutionScale:83",
               "send Menu:Set:Sharpening:45", "press Menu:Choose:AntiAliasing:4"])
    fixed = display(game)
    assert fixed["sync"] == (1, 1, 1) and fixed["screen"] == (83, hz), fixed
    assert fixed["smoothing"] == (4,) and fixed["preset"][0] == 3, fixed
    assert all(r.scale == 83 and r.sharpness == .45 for r in sample(game, "Fixed"))
    if fixed["dynamic"][0]:
        game.send(["press Menu:Choose:DynamicTarget:120"])
        live = display(game)
        assert live["dynamic"] == (1, 120, 1, 83), live
        rows = sample(game, "Dynamic")
        assert all(50 <= r.scale <= 83 and r.sharpness == .45 and r.budget == min(120, hz or 120) for r in rows)
        shot(game, output, "Dynamic")
        game.send(["press Menu:Choose:DynamicTarget:0"])
    else:
        print("Dynamic resolution unavailable")
    assert display(game)["screen"] == (83, hz)
    # Cancelling a running test or declining its result must preserve the
    # real Custom image, including after a restart.
    before = display(game)
    for cancel in ("key Escape", "send Menu:Away"):
        game.send(["press Menu:Row:1", "wait 1.3", cancel])
        assert "Menu:Choose:Quality:3" in targets(game)
        assert display(game) == before
    log = game.send(["press Menu:Row:1", "wait 13"]) / "game.log"
    text = log.read_text(errors="replace")
    for marker in ("Quest field check ", "Quest graphics check "):
        lines = [line.partition(marker)[2] for line in text.splitlines() if marker in line]
        assert len(lines) == 1, (marker, lines)
        print(marker + lines[0])
    shot(game, output, "Recommendation")
    game.send(["key Escape"])
    assert "Menu:Choose:Quality:3" in targets(game)
    assert display(game) == before
    close(game)
    game.start(window, options, settings)
    now = display(game)
    assert now == before, (now, before)
    saved = settings.read_text(encoding="utf-8").split("[Quest.Preferences]")[1].split("[")[0].splitlines()
    for value in ("Quality=3", "ResolutionScale=83", "Sharpening=45", "ShowFrameRate=2", "AntiAliasing=4"):
        assert value in saved, saved
    print("Custom survived interruption, decline and restart")


def reflex_timing(text, name):
    """Report the bundled plugin's smoothed simulation-to-GPU interval for this run only."""
    mark = f"Quest timing {name} "
    span = text.partition(mark)[2].rpartition(mark)[0]
    key = "LogLatencyMarkers: VeryVerbose: AverageTotalLatencyMs: "
    readings = [float(line.partition(key)[2]) for line in span.splitlines() if key in line]
    if len(set(readings)) > 1 and all(0 < value < math.inf for value in readings):
        print(name, f"Reflex simulation to GPU finish {median(readings):.2f} ms median (smoothed)")
    else:
        print(name, "Reflex timing unavailable")


def check_load(game, reflex):
    """Compare the same native Ultra mix with and without a dynamic target."""
    settings = game.home / "Load.ini"
    settings.write_text(EARLIER.replace("14400810", "25601440").replace("VSync=1", "VSync=0"), encoding="utf-8")
    options = ["-dx12", "-NoSplash", "-nosound"]
    if reflex:
        options += ["-EnablePlugins=Reflex", "-ExecCmds=ReflexLatencyMarkers=1", "-LogCmds=LogLatencyMarkers VeryVerbose"]
    game.start(True, options, settings)
    game.send(["type Laurel", "key Enter", "key Enter"])
    game.skip_opening()
    open_display(game)
    game.send([step("ShowFrameRate", -1), GRAPHICS, "press Menu:Choose:Quality:5", "wait 3"])
    state = display(game)
    assert state["window"][1:] == (2560, 1440) and state["preset"][0] == 5, state
    assert state["dynamic"][0], "This check needs dynamic resolution"
    for name, orders in (("Ultra", []),
                         ("Target", ["press Menu:Choose:DynamicTarget:120", "key Enter", "wait 4"]),
                         ("Restored", ["press Menu:Choose:DynamicTarget:0", "wait 3"])):
        if orders:
            game.send(orders)
        active = name == "Target"
        current = display(game)
        assert current["dynamic"] == (1, 120 if active else 0, int(active), 100), current
        rows = sample(game, name, 181)
        assert all(r.focus and r.sharpness == .55 and (50 if active else 100) <= r.scale <= 100 for r in rows)
        if active and all(r.scale == 100 for r in rows):
            print("No scale reduction observed at this load")
        if reflex:
            reflex_timing((game.drive / "game.log").read_text(errors="replace"), name)
        shot(game, ROOT / "Saved/Screenshots/Display/Load", name)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--window", action="store_true", help="use the actual Windows output and keep the game in front")
    parser.add_argument("--expect-hz", type=int, help="independently measured active mode rounded to whole Hz")
    parser.add_argument("--load", action="store_true", help="separate 2560 x 1440 Ultra run in a real window")
    parser.add_argument("--reflex", action="store_true", help="collect UE Reflex marker logs during --load on NVIDIA")
    args = parser.parse_args()
    if not host.WINDOWS:
        parser.error("Requires Windows and DX12")
    if args.reflex and not args.load:
        parser.error("--reflex requires --load")
    if args.load and (args.window or args.expect_hz is not None):
        parser.error("Run --load separately from the display checks")
    with disposable("Display-") as active:
        if args.load:
            check_load(active, args.reflex)
        else:
            check(active, args.window, args.expect_hz)

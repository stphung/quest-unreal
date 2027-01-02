#!/usr/bin/env python3
"""Check the opt-in game swap chain. Benchmark mode measures submissions only."""
import argparse
from collections import namedtuple
from pathlib import Path
import re
import tempfile

import host
from check_controller import targets
from check_display import GRAPHICS, sample
from check_hdr import evidence
from check_paths import lose_focus
from check_scenes import said
from check_window import EARLIER, close, display, open_display
from playtest import Game, ROOT

GEN = "Menu:Choose:FrameGeneration:"
Read = namedtuple("Read", "provider ready active focus choice rendered presented generated failed missing duplicate disabled")
CASES = {"live": [], "benchmark": ["-benchmark"], "background": [], "native": [],
         "no-latency": ["-XeLLDisabled"], "no-proxy": ["-XeFGOverrideSwapChainDisabled"],
         "reflex": ["-EnablePlugins=Reflex"], "low-cap": [], "override": ["-benchmark"], "saved": []}


def reading(log, name):
    mark = f"Quest xefg {name} "
    row, = [Read(*map(int, line.partition(mark)[2].split())) for line in log.splitlines() if mark in line]
    assert min(row) >= 0 and max(row[:4]) <= 1 and row.choice in (0, 2), row
    assert row.generated <= row.rendered and row.presented == row.rendered + row.generated, row
    assert not row.failed and not row.duplicate, row
    output = evidence(log, name)
    assert output["dx12"] and output["active"] and not output["enabled"], output
    return row, int(output["count"])


def delivery(first, last):
    (a, x), (b, y) = first, last
    for row in (a, b):
        assert row[:5] == (1, 1, 1, 1, 2), row
    rendered = b.rendered - a.rendered
    extra = b.generated - a.generated
    total = b.presented - a.presented
    assert rendered >= 60 and 0 < extra <= rendered and total == rendered + extra, (a, b)
    assert a[8:] == b[8:], (a, b)
    # DXGI's asynchronous readback may be a few presents away from the
    # game-thread snapshot. It must still corroborate actual extra frames.
    assert y - x > rendered and abs(y - x - total) <= 6, (x, y, total)
    print(rendered, "rendered,", extra, "generated,", total, "SDK presents,", y - x, "DXGI presents")


def run(game, case):
    settings = game.home / "Graphics.ini"
    text = EARLIER.replace("VSync=1", "VSync=0\nShowFrameRate=2")
    if case == "saved":
        text = text.replace("VSync=0", "VSync=0\nFrameGeneration=2")
    if case in ("low-cap", "saved"):
        text = text.replace("FrameLimit=120", "FrameLimit=60")
    settings.write_text(text, encoding="utf-8")
    args = ["-dx12", "-NoSplash", "-nosound", "-unattended", *CASES[case]]
    if case != "native":
        args.append("-QuestXeFG")
    game.start(True, args, settings)
    game.send(["type Laurel", "key Enter", "key Enter"])
    game.skip_opening()

    def read(name):
        game.send([f"xefg {name}", f"output {name}", "wait 0.3"])
        result = reading((game.drive / "game.log").read_text(errors="replace"), name)
        print(name, *result, flush=True)
        return result

    def graphics():
        open_display(game)
        game.send([GRAPHICS])
        return {k for k in targets(game).split() if k.startswith(GEN)}

    controls = graphics()
    game.shot("Initial")
    start, _ = read("Start")
    assert not start.active and not any(start[4:]), start
    state = display(game)
    if case == "saved":
        assert controls == {GEN + "0"}, controls
        game.send(["press " + GEN + "0"])
        assert "FrameGeneration=0" in settings.read_text(encoding="utf-8").splitlines()
        return
    if case == "override":
        assert start.ready and GEN + "2" in controls
        game.send(["tune r.XeFG.Enabled 1", "wait 1"])
        forced, _ = read("Forced")
        assert not forced.ready and not forced.active and not any(forced[4:]), forced
        return
    if case not in ("benchmark", "live", "background"):
        assert not controls and not state["generation"][0], (controls, state)
        if case == "low-cap":
            assert start.ready and state["frames"][0] == 60, (start, state)
        if case == "reflex":
            assert "Mounting Engine plugin Reflex" in (game.drive / "game.log").read_text(errors="replace")
        game.send(["send " + GEN + "2"])
        stale, _ = read("Stale")
        assert not stale.active and not any(stale[4:]), stale
        return
    assert controls == {GEN + "0", GEN + "2"} and state["screen"][1] >= 120, (controls, state)
    game.send(["press " + GEN + "2"])
    game.shot("Selected")
    selected, _ = read("Selected")
    assert selected.ready and selected.choice == 2 and not selected.active, selected
    game.send(["key Escape", "key Escape", "wait 2"])
    first = read("First")
    game.shot("Combat")
    if case == "background":
        game.send(["wait 1"])
        for row, _ in (first, read("StillAway")):
            assert row[:5] == (1, 1, 0, 0, 2) and not any(row[5:]), row
        return
    if case == "live":
        frames = sample(game, "Paced")
        assert all(f.focus for f in frames)
        fps = (len(frames) - 1) / (frames[-1].time - frames[0].time)
        assert 40 <= fps <= 62, fps
    else:
        print("Benchmark ignores the normal clock and foreground state. No pacing or focus claim.")
        game.send(["wait 2"])
    delivery(first, read("Last"))

    if case == "live":
        lose_focus(game)
        assert read("Resumed")[0].active
    graphics()
    menu, _ = read("Menu")
    game.shot("Menu")
    assert not menu.active and menu.choice == 2, menu
    assert read("Held")[0][5:] == menu[5:]
    game.send(["press Menu:Choose:AntiAliasing:7", "key Escape", "key Escape", "wait 2"])
    before = read("Upscaled")
    game.send(["wait 2"])
    delivery(before, read("Again"))
    game.send(["film Haven"], timeout=300)
    said(game, "Quest scene Haven set up")
    game.send(["wait 1", "key SpaceBar", "wait 0.2"])
    said(game, "Quest scene Haven paused at", 5)
    cut, _ = read("Haven")
    game.shot("Scene")
    assert not cut.active and read("Paused")[0][5:] == cut[5:], cut
    game.send(["key SpaceBar"])
    said(game, "Quest scene Haven went on at", 5)
    assert not read("Playing")[0].active


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--case", choices=CASES, required=True)
    args = parser.parse_args()
    if not host.WINDOWS or not __debug__:
        parser.error("Requires Windows and Python assertions")
    deck = ROOT / "Saved/Playtests"
    deck.mkdir(parents=True, exist_ok=True)
    game = Game(Path(tempfile.mkdtemp(prefix=f"XeFG-{args.case}-", dir=deck)).name)
    print("Keeping evidence in", game.home, flush=True)
    try:
        run(game, args.case)
    finally:
        if game.running():
            close(game)
        if game.process:
            game.process.wait(30)
    log = (game.drive / "game.log").read_text(errors="replace")
    faults = re.search(r"Log(?:Xe\w+|D3D12RHI|RHI|Renderer): Error:|Fatal error:|DXGI_ERROR_DEVICE_"
                       r"|Out of (?:video )?memory|Failed to allocate|Ensure condition failed|XeLL Add Latency Markers: .*failed", log, re.I)
    assert not faults, faults[0]
    print("Verified XeFG", args.case)

#!/usr/bin/env python3
"""Check the Windows game's SDR recovery. Never changes a Windows or driver setting."""
import argparse
from pathlib import Path
import re
import tempfile
import time

from check_controller import targets
from check_window import EARLIER, close, display, open_display, preview, settle, step
import host
from playtest import Game, ROOT


def evidence(log, name):
    result = {}
    for source in ("output", "swap"):
        mark = f"Quest {source} {name} "
        rows = [line.partition(mark)[2].split() for line in log.splitlines() if mark in line]
        assert len(rows) == 1 and len(rows[0]) % 2 == 0, (name, source, rows)
        for key, value in zip(rows[0][::2], rows[0][1::2]):
            assert key not in result, (key, rows)
            result[key] = float(value)
    return result


def sdr(row, case):
    # An scRGB-capable buffer does not mean Windows or the game is in HDR.
    window = case != "offscreen"
    assert row["dx12"] == 1 and row["allowed"] == (case != "nohdr"), row
    assert row["screen"] == row["active"] == window, row
    if case != "nohdr":
        assert row["desktop"] == 0, "This case needs an SDR desktop or no window"
    for key in ("offered", "trial", "requested", "enabled", "scene", "window", "ready"):
        assert row[key] == 0, (key, row)
    assert abs(row["gamma"] - 2.2 * 1.15) < .001, row
    assert row["white"] == 150, row


def check(game, case):
    settings = game.home / "Display.ini"
    # Simulate stale preferences from a previous HDR display. Retain calibration
    # but never inherit the old opt-in or replace the player's SDR brightness.
    old = EARLIER.replace("VSync=1", "VSync=0\nBrightness=115")
    settings.write_text(old + """
[/Script/Quest.QuestUserSettings]
bUseHDRDisplayOutput=True
HDRDisplayOutputNits=600
HDRPaperWhiteNits=150.0
bUseHDRDisplayCalibration=True
""", encoding="utf-8")
    options = ["-dx12", "-NoSplash", "-LogCmds=LogD3D12RHI Verbose"]
    if case == "nohdr":
        options.append("-nohdr")

    def start():
        game.start(case != "offscreen", options, settings)

    def sample(name):
        game.send(["wait 0.5", f"output {name}"])
        end = time.monotonic() + 10
        while True:
            text = (game.drive / "game.log").read_text(errors="replace")
            if all(f"Quest {source} {name} " in text for source in ("output", "swap")):
                break
            if time.monotonic() >= end:
                raise AssertionError(f"No complete output reading for {name}")
            time.sleep(.05)
        row = evidence(text, name)
        print(case, name, row, flush=True)
        sdr(row, case)
        assert display(game)["hdr"] == (0, 0, 0)
        return row

    def saved():
        ini = settings.read_text(encoding="utf-8").splitlines()
        assert "Brightness=115" in ini and "bUseHDRDisplayOutput=False" in ini
        assert "HDRDisplayOutputNits=600" in ini and "HDRPaperWhiteNits=150.000000" in ini

    start()
    game.send(["type Laurel", "key Enter", "key Enter"])
    game.skip_opening()
    game.send(["send Debug:Do:speed:0"])
    open_display(game)
    first = sample("Start")
    controls = targets(game)
    assert "Menu:Nudge:HDROutput" not in controls and "Menu:Set:Brightness" in controls, controls
    assert "Menu:Nudge:HDRPeak" not in controls and "Menu:Nudge:PaperWhite" not in controls, controls
    # A stale input from a previous map of clickable controls must be harmless.
    game.send(["send Menu:Nudge:HDROutput:1"])
    second = sample("Refused")
    if case != "offscreen":
        assert second["count"] > first["count"] and second["format"] == first["format"] > 0
    game.shot("SDR")
    before = display(game)
    for action, sample_name in [("key Escape", "Cancelled"), ("wait 15.5", "Timeout")]:
        preview(game, before, step("WindowSize", -1))
        assert settle(game, action)["window"] == before["window"]
        sample(sample_name)
    close(game)
    game.process.wait(30)
    saved()
    start()
    sample("Restart")
    saved()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--case", choices=("sdr", "nohdr", "offscreen"), action="append", required=True)
    args = parser.parse_args()
    if not host.WINDOWS or not __debug__:
        parser.error("Requires Windows and Python assertions")
    deck = ROOT / "Saved/Playtests"
    deck.mkdir(parents=True, exist_ok=True)
    for case in args.case:
        game = Game(Path(tempfile.mkdtemp(prefix=f"Output-{case}-", dir=deck)).name)
        print("Keeping evidence in", game.home, flush=True)
        try:
            check(game, case)
        finally:
            if game.running():
                close(game)
            if game.process:
                game.process.wait(30)
        for path in (game.home / "Drive").glob("*/game.log"):
            fault = re.search(r"LogD3D12RHI: Error:|Fatal error:|DXGI_ERROR_DEVICE_|Ensure condition failed",
                              path.read_text(errors="replace"), re.I)
            assert not fault, (path, fault[0])

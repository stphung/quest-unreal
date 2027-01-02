"""Play Quest on DX12 and match the Graphics page to Intel's submissions and Unreal's GPU passes."""
import argparse
from collections import namedtuple
import json
import math
import re
from pathlib import Path
import sys
import tempfile
import time

import host
from check_controller import resume_hero, targets
from check_display import GRAPHICS, sample
from check_paths import COMPARE, CUSTOM, HIGH, lose_focus, profile
from check_scenes import said
from check_window import close, display, open_display, preview, settle, step
from playtest import Game, ROOT

XESS = "Menu:Choose:AntiAliasing:7"
TSR = "Menu:Choose:AntiAliasing:4"
QUALITY = "Menu:Nudge:XeSSQuality:1"
DYNAMIC = "Menu:Choose:DynamicTarget:60"
MANUAL = "Menu:Choose:ResolutionScale:83"
CASES = {"installed": [], "disabled": ["-XeSSDisabled"], "missing": ["-DisablePlugins=XeSS"]}
Read = namedtuple("Read", "provider offered method choice enabled setting optimal scale sharpness "
                         "mode x y width height completed failed resets")


def records(text, name):
    tag = f"Quest xess {name} "
    return [Read(*map(float, line.partition(tag)[2].split())) for line in text.splitlines() if tag in line]


def verify(rows, mode, size, passes, log):
    # A successful initialization, a menu choice or an attempted pass alone
    # cannot prove that the upscaler executed on this frame.
    assert len(rows) == 2 and all(math.isfinite(v) for row in rows for v in row), rows
    a, b = rows
    intel = "XeSS::Main Pass" in passes
    unreal = "TemporalSuperResolution" in passes
    assert not a.failed and not b.failed and a.sharpness == b.sharpness == .55, rows
    if mode is None:
        assert unreal and not intel and a.completed == b.completed, rows
        assert all(r.method == 4 and r.enabled in (-1, 0) for r in rows), rows
        return
    assert intel and not unreal and b.completed > a.completed > 0, rows
    assert a.resets == b.resets, "Temporal history never stabilized"
    for r in rows:
        assert r.provider == r.offered == r.enabled == 1 and r.method == 7, r
        assert r.choice == r.mode == r.setting == mode and (r.width, r.height) == size, r
        assert 0 < r.scale <= 100 and abs(r.optimal - r.scale) < .01, r
        assert r.resets > 0 and (r.scale == 100) == (mode == 6), r
    if mode == 6:
        assert (b.x, b.y) == size, b
    extent = f"{b.x:g}x{b.y:g} -> {b.width:g}x{b.height:g}"
    assert f"ThirdParty FXeSSUpscaler {extent}" in passes, extent
    tag = f"Quest XeSS limits {mode} {size[0]} {size[1]} "
    limits = [line.partition(tag)[2] for line in log.splitlines() if tag in line]
    assert limits, (mode, size)
    x, y, min_x, min_y, max_x, max_y = map(int, limits[-1].split())
    # Unreal rounds the input rect to a renderable pixel size.
    assert min_x <= b.x <= max_x and min_y <= b.y <= max_y, (b, limits)
    assert abs(b.x - x) <= 2 and abs(b.y - y) <= 2, (b, limits)


def capture(game, name, mode, *, offered=True):
    state = display(game)
    path = game.home / name
    times = sample(game, name, 61)
    game.send([f"xess {name}"])
    game.shot(name)
    passes = profile(game, path.with_suffix(".gpu.json"))
    game.send(["wait 0.5", f"xess {name}"])
    log = game.drive / "game.log"
    end = time.monotonic() + 5
    while True:
        text = log.read_text(errors="replace")
        rows = records(text, name)
        if len(rows) >= 2 or time.monotonic() > end:
            break
        time.sleep(.05)
    path.with_suffix(".json").write_text(json.dumps(dict(display=state, timing=times, samples=rows)))
    print(name, rows, flush=True)
    # Quest's 16:9 camera letterboxes the 1280 × 800 window preview.
    width, height = state["window"][1:]
    view = min(width, round(height * 16 / 9)), min(height, round(width * 9 / 16))
    verify(rows, mode, view, passes, text)
    assert all(r.offered == offered for r in rows), rows
    if mode is not None:
        assert state["dynamic"][:3] == (0, 0, 0), state
        assert all(abs(r.scale - rows[-1].scale) <= .51 for r in times), times[-1]
    else:
        assert state["dynamic"] == (1, 60, 1, 83), state
    return rows[-1]


def controls(game, active, available=True):
    live = targets(game)
    for button, present in ((XESS, available), (TSR, True), (QUALITY, active),
                            (MANUAL, not active), (DYNAMIC, not active)):
        assert (button in live) == present, (button, live)


def run(game, case, window):
    settings = game.home / "Graphics.ini"
    saved = CUSTOM.replace("ResolutionScale=100", "ResolutionScale=83\nDynamicTarget=60")
    if case != "installed":
        saved = saved.replace("AntiAliasing=4", "AntiAliasing=7\nXeSSQuality=1")
    settings.write_text(saved, encoding="utf-8")
    options = ["-dx12", "-NoSplash", "-ModelContextProtocolStartServer", *CASES[case]]
    game.start(window, options, settings)
    game.send(["type Laurel", "key Enter", "key Enter"])
    game.skip_opening()
    game.send(["send Debug:Do:speed:0", "send Debug:Do:foe", "wait 2"])
    open_display(game)
    game.send([GRAPHICS])

    def kept(method, mode):
        lines = settings.read_text(encoding="utf-8").splitlines()
        for entry in ("Quality=3", "DynamicTarget=60", "ResolutionScale=83", "Sharpening=55",
                      f"AntiAliasing={method}", f"XeSSQuality={mode}"):
            assert entry in lines, (entry, lines)

    if case != "installed":
        controls(game, False, False)
        row = capture(game, "Stale", None, offered=False)
        assert not row.provider and not row.completed, row
        assert row.enabled == (-1 if case == "missing" else 0), row
        kept(7, 1)
        game.send(["send Menu:Choose:AntiAliasing:7"])
        controls(game, False, False)
        game.send(["press " + TSR])
        kept(4, 1)
        return

    controls(game, False)
    capture(game, "Before", None)
    game.send(["press " + XESS])
    log = game.drive / "game.log"
    ratios, = [line.split("Quest XeSS ratios ")[1].split() for line in log.read_text(errors="replace").splitlines()
               if "Quest XeSS ratios " in line]
    assert len(ratios) == 7, ratios
    modes = [i for i, value in enumerate(ratios) if 0 < float(value) <= 1]
    initial = 3 if 3 in modes else modes[0]
    start = modes.index(initial)
    cycle = modes[start:] + modes[:start] + [initial]
    for index, mode in enumerate(cycle):
        if index:
            game.send([step("XeSSQuality", 1)])
        controls(game, True)
        kept(7, mode)
        capture(game, f"Mode{mode}" if index < len(modes) else "Wrapped", mode)

    # The remaining switch and restart cases use these two specific modes.
    assert 2 in modes and 3 in modes, ("Needs Balanced and Quality", modes)
    # Reject inactive controls even if the game receives an old UI command.
    game.send(["send Menu:Choose:ResolutionScale:67", "send Menu:Choose:DynamicTarget:120"])
    kept(7, 3)
    game.send(["press " + TSR])
    controls(game, False)
    capture(game, "Restored", None)
    kept(4, 3)
    game.send(["press " + XESS, step("XeSSQuality", -1), COMPARE, HIGH])
    assert display(game)["smoothing"] == (4,)
    if window:
        lose_focus(game)
    else:
        # No desktop focus is possible offscreen. Exercise the menu event
        # separately and leave native focus verification to the window run.
        assert display(game)["screen"][1] == 0
        game.send(["send Menu:Away"])
    kept(7, 2)
    controls(game, True)
    game.send(["press Menu:Tab:0"])
    before = display(game)
    preview(game, before, step("WindowSize", -1))
    smaller = capture(game, "Resize", 2)
    assert smaller.width < before["window"][1], smaller
    assert settle(game, "key Escape")["window"] == before["window"]
    game.send(["key Escape", "key Escape"])
    previous = capture(game, "Field", 2)
    game.send(["send Debug:Do:dungeon:0", "wait 2"])
    dungeon = capture(game, "Dungeon", 2)
    assert dungeon.completed > previous.completed, (previous, dungeon)
    # Pause ordinary playback once. A held debug timestamp seeks the
    # sequence on every tick and deliberately invalidates temporal history.
    game.send(["film Haven"], timeout=300)
    said(game, "Quest scene Haven set up")
    game.send(["wait 1", "key SpaceBar", "wait 0.2"])
    said(game, "Quest scene Haven paused at", 5)
    cut = capture(game, "Cut", 2)
    assert cut.resets > dungeon.resets, (dungeon, cut)
    game.send(["key SpaceBar"])
    said(game, "Quest scene Haven went on at", 5)
    close(game)
    game.process.wait(30)
    kept(7, 2)

    game.start(window, options, settings)
    game.send(["key Enter"])
    resume_hero(game, "Laurel", game.frame())
    game.send(["send Debug:Do:speed:0", "send Debug:Do:foe", "wait 2"])
    capture(game, "Restart", 2)
    open_display(game)
    game.send([GRAPHICS])
    controls(game, True)
    # A higher-priority engine override prevents the extension running.
    game.send(["tune r.XeSS.Enabled 0", "wait 2"])
    controls(game, False, False)
    capture(game, "Fallback", None, offered=False)
    kept(7, 2)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--case", choices=CASES, required=True)
    parser.add_argument("--offscreen", action="store_true", help="test menu interruption without desktop focus")
    args = parser.parse_args()
    if not host.WINDOWS or not __debug__:
        parser.error("Requires Windows and Python assertions")
    sys.path.insert(0, str(host.ENGINE / "Extras/AgentTools/mcp"))
    deck = ROOT / "Saved/Playtests"
    deck.mkdir(parents=True, exist_ok=True)
    label = args.case + ("-offscreen" if args.offscreen else "")
    game = Game(Path(tempfile.mkdtemp(prefix=f"XeSS-{label}-", dir=deck)).name)
    print("Keeping evidence in", game.home, flush=True)
    try:
        run(game, args.case, not args.offscreen)
    finally:
        if game.running():
            close(game)
        if game.process:
            game.process.wait(30)
    for path in (game.home / "Drive").glob("*/game.log"):
        faults = re.search(r"Log(?:XeSS\w*|D3D12RHI|Renderer|RHI): Error:|Fatal error:|DXGI_ERROR_DEVICE_"
                           r"|Out of (?:video )?memory|Failed to allocate|Ensure condition failed",
                           path.read_text(errors="replace"), re.I)
        assert not faults, (path, faults[0])
    print("Verified XeSS", label)

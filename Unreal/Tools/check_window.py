#!/usr/bin/env python3
"""Preview, keep, cancel and interrupt window changes, and restart the game after each."""
from pathlib import Path
from tempfile import TemporaryDirectory
import time

import host
from playtest import Game, ROOT, written

FULL, WINDOWED = 1, 2  # As Unreal numbers them. 0 is exclusive full screen.
# What the menu wrote while it kept its own copy of the window, the frame limits and VSync.
EARLIER = """[Quest.Preferences]
Version=1
Window=0
WindowSize=14400810
FrameLimit=120
BackgroundFrameLimit=0
VSync=1
MusicVolume=35
Quality=3
ResolutionScale=76
Sharpening=73
AntiAliasing=2
Lighting=0
HardwareLumen=0
MegaLights=0
Shadows=1
Reflections=1
DepthOfField=0

[Quest.Memory]
Fallen=Mara|Oskar

[/Script/Engine.GameUserSettings]
FullscreenMode=1
Version=5
"""


def display(game, settings=None):
    path = game.home / "display.txt"
    path.unlink(missing_ok=True)
    orders = ["wait 0.3", f"display {path}"]
    if settings is None:
        game.send(orders)
    else:
        # Each window or graphics restart needs a settled snapshot before input.
        game.start(False, [], settings, first_orders=orders)
    rows = (line.split() for line in written(path).decode().splitlines())
    return {name: tuple(map(int, values)) for name, *values in rows}


def settle(game, *orders, settings=None):
    """Follow the orders. Return the window once the game, Unreal and the menu agree on it."""
    if settings is None:
        game.send(list(orders))
    now = display(game, settings)
    mode, *size = now["window"]
    assert now["trial"] == (0,), now
    assert now["window"] == now["current"] == now["confirmed"], now
    assert now["menu"][0] == (mode != WINDOWED), now
    if mode == WINDOWED:
        assert now["menu"][1:] == tuple(size), now
    return now


def preview(game, before, *orders):
    """Follow the orders. The picture changes at once, but nothing is accepted yet."""
    game.send(list(orders))
    now = display(game)
    assert now["trial"][0] > 0, now
    assert now["window"] == now["current"] != before["window"], (before, now)
    assert now["confirmed"] == before["window"], f"Unreal accepted a window before the player did: {now}"
    return now


def step(name, by):
    return f"press Menu:Nudge:{name}:{by}"


def open_display(game):
    game.send(["send Menu:Open", "press Menu:Row:1"])


def close(game):
    """Quit. On Windows Unreal's crash reporter closes the log a moment after the game."""
    log = Path(game.running()["folder"]) / "game.log"
    game.stop()
    for _ in range(100):
        try:
            log.rename(log)
            break
        except PermissionError:
            time.sleep(.1)


def check(game, settings):
    def start():
        now = settle(game, settings=settings)
        open_display(game)
        return now

    first = start()
    assert first["window"] == (WINDOWED, 1600, 900), first
    assert first["frames"][1:] == (60, 60) and first["sync"] == (0, 0, 0), first
    # FLinuxApplication::IsForeground returns true with no native windows.
    # Other test hosts report the offscreen game as unfocused.
    assert first["frames"][0] == (60 if host.LINUX else 30), first

    # Match display (-1) is a real choice between 120 and Unlimited (0).
    for direction, limit in ((1, 120), (1, -1), (1, 0), (-1, -1), (-1, 120), (-1, 60)):
        now = settle(game, step("FrameLimit", direction))
        assert now["frames"][1:] == (limit, limit), (limit, now)

    preview(game, first, step("WindowSize", -1))
    kept = settle(game, "key Enter")
    assert kept["window"] != first["window"], kept
    # A laptop can fit 1440 × 810 as its largest window. In that case it is
    # also the menu default, so resetting to it would never start a trial.
    if kept["window"][1:] == (1440, 810):
        preview(game, kept, step("WindowSize", -1))
        kept = settle(game, "key Enter")
        assert kept["window"] == (WINDOWED, 1280, 800), kept
    game.send([step("FrameLimit", -1), step("VSync", 1)])
    now = settle(game)
    assert now["frames"] == (30, 30, 30) and now["sync"] == (1, 1, 1), now

    # One trial covers several changes. Cancel and the timeout both undo all of them.
    preview(game, kept, step("WindowSize", -1))
    preview(game, kept, "send Escape", step("WindowSize", -1))
    assert settle(game, "key Escape")["window"] == kept["window"]
    preview(game, kept, step("Window", 1))
    assert settle(game, "wait 15.5")["window"] == kept["window"]
    print("Cancel and timeout returned to the accepted window")

    # Restore defaults previews the first size and saves two other choices during the trial.
    preview(game, kept, "key R")
    game.end()
    game.process.wait(30)  # A Mac takes a moment to end it, and it counts as running until then.
    now = start()
    assert now["window"] == kept["window"], f"A game that died in a trial opened {now['window']}, not {kept['window']}"
    assert now["frames"][1:] == (60, 60) and now["sync"] == (0, 0, 0), now

    # Leaving the game properly saves as well.
    preview(game, kept, step("Window", 1))
    close(game)
    now = start()
    assert now["window"] == kept["window"], f"Quitting in a trial opened {now['window']}, not {kept['window']}"
    print("An unaccepted window did not survive a crash or a normal exit")

    preview(game, kept, step("Window", 1))
    full = settle(game, "key Enter")
    assert full["window"][0] == FULL, full
    close(game)
    assert start()["window"] == full["window"]
    # Unreal's own keys return to the size that the player last kept, and count as accepted.
    assert settle(game, "key F11")["window"] == kept["window"]
    assert settle(game, "key F11")["window"] == full["window"]
    assert settle(game, "key F11")["window"] == kept["window"]
    # During a trial they are part of it.
    preview(game, kept, step("WindowSize", -1), "key F11")
    assert settle(game, "key Escape")["window"] == kept["window"]
    close(game)
    assert start()["window"] == kept["window"]
    print("Full screen, F11 and a restart kept the size of the window")


def check_earlier(game, settings):
    settings.write_text(EARLIER, encoding="utf-8")
    now = settle(game, settings=settings)
    assert now["window"] == (WINDOWED, 1440, 810), now
    assert now["screen"][0] == 76, now
    assert now["hdr"] == (0, 0, 0), now  # Offscreen rendering has no physical output.
    assert now["frames"] == (120, 120, 120) and now["sync"] == (1, 1, 1), now
    # Migrate a pre-preset Custom image and keep it while a named preset is active.
    open_display(game)
    game.send(["press Menu:Tab:1", "press Menu:Choose:Quality:0", "press Menu:Choose:Lighting:1",
               "key Escape", "press Menu:Tab:4", "press Menu:Choose:ColorVision:2", "key Down", "key Right",
               "press Menu:Choose:MenuContrast:1", "press Menu:Choose:CombatNumbers:2", "wait 0.3"])
    close(game)
    kept = settings.read_text(encoding="utf-8")
    earlier = kept.split("[Quest.Preferences]")[1].split("[")[0].splitlines()
    assert "Version=3" in earlier and "MusicVolume=35" in earlier, kept
    assert not [line for line in earlier if line.startswith(("Window", "FrameLimit", "BackgroundFrameLimit", "VSync"))], kept
    assert "Fallen=Mara|Oskar" in kept, kept
    for entry in ("Quality=0", "ColorVision=2", "FilterStrength=7", "MenuContrast=1", "CombatNumbers=2",
                  "ResolutionScale=76", "Sharpening=73", "Lighting=0", "DepthOfField=0"):
        assert entry in earlier, (entry, earlier)
    # Low was selected above. Its scale changes, but the window, frame
    # limits, sync and monitor must survive the restart unchanged.
    expected = dict(now, screen=(67, now["screen"][1]), preset=(0, 0), render=(0, 0, 0, now["render"][3]))
    restarted = settle(game, settings=settings)
    assert restarted == expected, (restarted, expected)
    open_display(game)
    game.send(["press Menu:Tab:1", "key Left", "wait 0.3"])
    restored = settings.read_text(encoding="utf-8").split("[Quest.Preferences]")[1].split("[")[0].splitlines()
    for entry in ("Quality=3", "ResolutionScale=76", "Sharpening=73", "DepthOfField=0"):
        assert entry in restored, (entry, restored)
    # Compare from the migrated Custom mix. Only Keep may change the file.
    game.send(["press Menu:Row:2", "key Left"])
    previewed = display(game)
    assert previewed["preset"] == (5, 2) and previewed["screen"][0] == 100, previewed
    assert "Quality=3" in settings.read_text(encoding="utf-8").splitlines()
    game.send(["key Escape"])
    assert display(game)["screen"][0] == 76
    # The driver acknowledges Enter before the menu handles it and saves.
    # One more order moves the acknowledgement to the following frame.
    game.send(["press Menu:Row:2", "press Menu:Choose:Quality:5", "key Enter", "wait 0"])
    assert "Quality=5" in settings.read_text(encoding="utf-8").splitlines()
    game.send(["press Menu:Row:2", "key Left"])
    assert display(game)["preset"] == (4, 1)
    # An unattended viewport suppresses native focus loss. Send its menu command.
    game.send(["send Menu:Away", "wait 0.3"])
    assert display(game)["preset"] == (5, 2)
    game.send(["press Menu:Choose:Quality:3"])
    assert display(game)["screen"][0] == 76
    game.send(["press Menu:Choose:Quality:1", "press Menu:Choose:AntiAliasing:1", "key Enter", "wait 0.3"])
    replaced = settings.read_text(encoding="utf-8").split("[Quest.Preferences]")[1].split("[")[0].splitlines()
    for entry in ("Quality=3", "AntiAliasing=1", "ResolutionScale=83", "Sharpening=65", "DepthOfField=0"):
        assert entry in replaced, (entry, replaced)
    print("Custom survived migration, cancel and restart until confirmed replacement")
    print("Earlier settings moved to Unreal and every other section stayed")

    # Check the live renderer and the persisted Custom mix, not just the label.
    game.send(["press Menu:Choose:ResolutionScale:100", "send Menu:Set:Sharpening:45",
               "press Menu:Choose:ResolutionScale:83", "press Menu:Choose:AntiAliasing:4"])
    supported = display(game)["dynamic"][0]
    if supported:
        game.send(["press Menu:Choose:DynamicTarget:60", "wait 0.5"])
        active = display(game)
        assert active["dynamic"] == (1, 60, 1, 83), active
        assert 50 <= active["screen"][0] <= 83, active
    game.send(["press Menu:Choose:Quality:0"])
    assert display(game)["dynamic"][1:3] == (0, 0)
    game.send(["press Menu:Choose:Quality:3", "press Menu:Tab:0", step("FrameLimit", 1),
               step("ShowFrameRate", -1)])
    before = display(game)
    assert before["frames"][1:] == (-1, -1) and before["frames"][0] == (before["screen"][1] or 60), before
    close(game)
    after = display(game, settings)
    assert after["frames"][1:] == (-1, -1) and after["frames"][0] == (after["screen"][1] or 60), after
    assert after["dynamic"] == before["dynamic"], (after, before)
    if supported:
        assert after["dynamic"] == (1, 60, 1, 83)
    kept = settings.read_text(encoding="utf-8").split("[Quest.Preferences]")[1].split("[")[0].splitlines()
    for entry in ("Quality=3", "ResolutionScale=83", "Sharpening=45", "ShowFrameRate=2"):
        assert entry in kept, (entry, kept)
    print("Independent sharpening, display limit and detailed counter survived restart", after)


def check_metal(game, settings):
    """Probe each provider independently and keep the same Custom mix without the plugin."""
    def choices():
        open_display(game)
        file = game.home / "targets.txt"
        game.send(["press Menu:Tab:1", f"targets {file}"])
        return file.read_text()

    def rendered(method, label):
        log = Path(game.running()["folder"]) / "game.log"
        game.send(["wait 1"])
        text = log.read_text(errors="replace")
        assert f"{label} completed first frame" in text, log
        assert f"{label} unavailable" not in text, log
        assert display(game)["smoothing"] == (method,)
        return log

    # Exercise the player compatibility hold at launch as well as after restoring.
    player = ["-ExecCmds=Quest.PlayerRays 1"]
    targets = choices()
    assert "Menu:Choose:FrameGeneration:1" not in targets
    assert display(game)["generation"] == (0, 0, 0)  # Offscreen has no display completions.
    for method, label in ((5, "Quest MetalFX"), (6, "Quest MetalFX spatial")):
        target = f"Menu:Choose:AntiAliasing:{method}"
        if target not in targets:
            print(label, "unavailable on this Mac, keeping Unreal reconstruction")
            continue
        game.send([f"press {target}"])
        rendered(method, label)
        game.send(["press Menu:Choose:Quality:1"])
        assert display(game)["smoothing"] == (2,)
        game.send(["press Menu:Choose:Quality:3"])
        rendered(method, label)
        close(game)
        assert f"AntiAliasing={method}" in settings.read_text().splitlines()
        game.start(False, player + ["-DisablePlugins=QuestMetalFX"], settings)
        assert target not in choices()
        assert display(game)["smoothing"] == (4,)
        close(game)
        game.start(False, player, settings)
        log = rendered(method, label)
        # A camera cut can discard temporal history on every held frame.
        game.send(["film Haven 2", "wait 2"], timeout=300)
        held = log.read_text(errors="replace")
        assert "Quest scene Haven set up" in held, log
        game.send(["wait 1", "key Escape", "wait-scene"])
        later = log.read_text(errors="replace")
        marker = "Quest MetalFX temporal scaler" if method == 5 else f"{label} completed first frame"
        assert later.count(marker) == held.count(marker), log
        assert f"{label} unavailable" not in later, log
        print(label, "rendered, fell back to TSR without the plugin and returned after restart")
        targets = choices()

    # Suppress virtual shadows only inside this disposable process.
    game.send(["tune Quest.PlayerRays 1", "press Menu:Choose:Quality:1",
               "tune r.Shadow.Virtual.ProjectEnabled 0", "press Menu:Choose:Quality:4",
               "press Menu:Row:2", "key Right"])
    assert display(game)["render"][:3] == (0, 0, 1)
    game.send(["key Escape"])
    assert display(game)["render"][:3] == (0, 0, 2)
    game.send(["press Menu:Row:2", "key Right", "key Enter", "wait 0"])
    close(game)
    game.start(False, player, settings)
    kept = display(game)
    assert kept["preset"] == (5, 2) and kept["render"][::2] == (0, 1), kept
    print("High and Ultra retained the Mac ray tracing hold through shadow fallback and restart")


if __name__ == "__main__":
    deck = ROOT / "Saved/Playtests"
    deck.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix="Window-", dir=deck) as account:
        game = Game(Path(account).name)
        try:
            check(game, Path(account) / "Settings.ini")
            close(game)
            check_earlier(game, Path(account) / "Earlier.ini")
            if host.MAC:
                check_metal(game, Path(account) / "Earlier.ini")
        finally:
            if game.running():
                close(game)
    print("Only accepted windows survived cancel, timeout, crash, exit, F11 and restart")

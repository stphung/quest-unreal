#!/usr/bin/env python3
"""Exercise MetalFX in a visible, focused game on a 60 Hz Mac display."""
import shutil

from check_window import close, display, open_display, step
import host
from playtest import ROOT, disposable


def check(game):
    settings = game.home / "Graphics.ini"
    output = ROOT / "Saved/Screenshots/MetalFX"
    output.mkdir(parents=True, exist_ok=True)

    def shot(label):
        game.shot(label)
        shutil.copy2(game.home / "Shots" / f"{label}.png", output / f"{label}.png")

    def read(label, active=False):
        now = display(game)
        enabled, selected, delivered = now["generation"]
        print(label, now["window"], "available", enabled, "selected", selected,
              "frame limits", now["frames"], "generated/s", delivered, flush=True)
        if active:
            assert enabled and selected and 20 <= delivered <= 32, now
            assert now["frames"] == (30, 60, 60), now
            assert now["screen"] == (100, 60) and now["smoothing"] == (5,), now
            assert now["dynamic"][1:3] == (0, 0), now
        else:
            assert delivered == 0 and now["frames"] == (60, 60, 60), now
        return now

    tab = "press Menu:Tab:1"
    enable = "press Menu:Choose:FrameGeneration:1"
    leave = ["key Escape", "key Escape", "wait 4"]
    options = ["-windowed", "-ResX=1600", "-ResY=900", "-nosound", "-NoSplash", "-ExecCmds=Quest.PlayerRays 1"]
    game.start(True, options + ["-QuestQuality=Smooth"], settings)
    game.send(["type Nia", "key Enter", "wait 0.5", "key Enter", "wait 4", "key Escape", "wait 2"])
    print("Keep the game in front for the display check.", flush=True)
    for _ in range(20):
        if display(game)["frames"][0] == 60:
            break
        game.send(["wait 0.5"])
    initial = read("default")
    assert initial["generation"] == (1, 0, 0)
    open_display(game)
    game.send([step("ShowFrameRate", -1), tab, enable])
    shot("Graphics")
    assert read("menu")["generation"] == (1, 1, 0)
    game.send(leave)
    read("field", True)
    shot("Combat")
    game.send(["wait 10", "pace interpolation"])
    read("continued", True)
    open_display(game)
    read("paused")
    # The built-in Mac display and an external monitor can offer different sizes.
    for _ in range(5):
        width, height = display(game)["window"][1:]
        if (width, height) == (1280, 800):
            break
        direction = 1 if (width, height) == (1280, 720) else -1
        game.send([step("WindowSize", direction), "wait 0.5", "key Enter", "wait 0.5"])
    bars = read("letterboxed")
    assert bars["window"][1:] == (1280, 800) and bars["generation"] == (0, 0, 0)
    direction = 1 if initial["window"][1:] == (1280, 720) else -1
    game.send([step("WindowSize", direction), "wait 0.5", "key Enter", "wait 0.5"])
    game.send(leave)
    assert read("resized", True)["window"] != initial["window"]
    open_display(game)
    game.send([tab, "press Menu:Choose:ResolutionScale:83", *leave])
    assert read("incompatible")["generation"] == (1, 0, 0)
    open_display(game)
    game.send([tab, enable, *leave])
    read("re-enabled", True)
    close(game)
    assert "FrameGeneration=1" in settings.read_text().splitlines()
    game.start(True, options, settings)
    restored = display(game)
    assert restored["generation"][:2] == (1, 1), restored
    open_display(game)
    game.send([tab, "press Menu:Choose:FrameGeneration:0"])
    assert read("off")["generation"] == (1, 0, 0)
    print("Inspect the settings and combat screenshots in", output)


if __name__ == "__main__":
    if not host.MAC:
        raise SystemExit("Run this test on a supported Mac.")
    with disposable("Generation") as session:
        check(session)

#!/usr/bin/env python3
"""Exercise MetalFX in a visible, focused game on a Mac display."""
import argparse
import shutil

from check_window import close, display, open_display, step
import host
from playtest import ROOT, disposable


def check(game, require_hdr=False, high_refresh=False):
    settings = game.home / "Graphics.ini"
    output = ROOT / "Saved/Screenshots/MetalFX"
    output.mkdir(parents=True, exist_ok=True)

    def shot(label):
        game.shot(label)
        shutil.copy2(game.home / "Shots" / f"{label}.png", output / f"{label}.png")

    def read(label, active=False, limit=60):
        now = display(game)
        enabled, selected, delivered = now["generation"]
        scale, hz = now["screen"]
        print(label, now["window"], "scale and Hz", now["screen"], "HDR", now["hdr"], "available", enabled, "selected", selected,
              "frame limits", now["frames"], "generated/s", delivered, flush=True)
        if active:
            base = min(hz, limit) / 2
            assert enabled and selected and 0 < delivered <= base + 3, now
            assert abs(now["frames"][0] - base) <= 0.5 and now["frames"][1:] == (limit, limit), now
            assert now["sync"] == (1, 0, 0), now  # Saved VSync is off.
            assert hz >= 60 and scale in (50, 67, 83, 100) and now["smoothing"] == (5,), now
            assert now["dynamic"][1:3] == (0, 0), now
        else:
            assert delivered == 0 and now["frames"] == (limit, limit, limit), now
            assert now["sync"] == (0, 0, 0), now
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
    assert read("continued", True)["generation"][2] >= 20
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
    assert bars["window"][1:] == (1280, 800) and bars["generation"] == (1, 1, 0)
    game.send([step("FrameLimit", 1), *leave])
    fast = read("120 fps limit", True, 120)
    if high_refresh:
        assert fast["screen"][1] > 60 and fast["generation"][2] > 30, fast
    open_display(game)
    game.send([step("FrameLimit", -1)])
    direction = 1 if initial["window"][1:] == (1280, 720) else -1
    game.send([step("WindowSize", direction), "wait 0.5", "key Enter", "wait 0.5"])
    game.send(leave)
    assert read("resized", True)["window"] != initial["window"]
    open_display(game)
    game.send([tab, "press Menu:Choose:ResolutionScale:50", "press Menu:Tab:0",
               step("Window", 1), "wait 2", "key Enter", "wait 1", *leave])
    full = read("fullscreen", True)
    assert full["window"][0] == 1 and full["screen"][0] == 50, full
    shot("Fullscreen")
    open_display(game)
    if full["hdr"][0]:
        game.send([step("HDROutput", 1), "wait 3", "key Enter", "wait 4", *leave])
        hdr = read("fullscreen HDR", True)
        assert hdr["hdr"] == (1, 1, 1) and hdr["trial"] == (0,), hdr
        # UE's native PF_PLATFORM_HDR_0 screenshot readback used to assert.
        shot("FullscreenHDR")
        game.send(["wait 2"])
        read("after HDR capture", True)
        open_display(game)
        game.send([step("HDROutput", -1), "wait 1"])
    else:
        assert not require_hdr, full
        print("HDR unavailable on this display")
    game.send([step("Window", -1), "wait 2", "key Enter", "wait 1",
               tab, "press Menu:Choose:ResolutionScale:100", *leave])
    assert read("native window", True)["screen"][0] == 100
    open_display(game)
    game.send([tab, "press Menu:Choose:AntiAliasing:4", *leave])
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
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--require-hdr", action="store_true")
    parser.add_argument("--high-refresh", action="store_true")
    args = parser.parse_args()
    with disposable("Generation") as session:
        check(session, args.require_hdr, args.high_refresh)

#!/usr/bin/env python3
"""Compare real DX12 shadow and reflection passes. Keep each private playtest folder for inspection."""
import argparse
from contextlib import closing
import json
from pathlib import Path
import re
import sys
import tempfile

import host
from check_controller import resume_hero, targets
from check_display import GRAPHICS, sample
from check_window import EARLIER, close, display, open_display
from playtest import Game, ROOT, written

COMPARE = "press Menu:Row:2"
HIGH, ULTRA = "press Menu:Choose:Quality:4", "press Menu:Choose:Quality:5"
CASES = {"dx12": [], "software": ["-noraytracing"], "maps": []}
# Match native resolution, TSR and sharpness. Turn off GI, virtual shadows, rays and reflections.
CUSTOM = (EARLIER.replace("VSync=1", "VSync=0").replace("ResolutionScale=76", "ResolutionScale=100")
          .replace("AntiAliasing=2", "AntiAliasing=4").replace("Sharpening=73", "Sharpening=55")
          .replace("Lighting=0", "Lighting=3").replace("Reflections=1", "Reflections=0")
          .replace("DepthOfField=0", "DepthOfField=1"))
GPU = "PerfToolset.GpuProfilerToolset"


def opaque(nodes, parent=""):
    for node in nodes:
        # Water and translucent surfaces can use their own reflection path.
        if re.search(r"SingleLayerWater|SLW::|Translucen|FrontLayer|SceneCapture", node["Name"]):
            continue
        full = parent + node["Name"]
        yield full
        yield from opaque(node.get("Children", []), full + "/")


def profile(game, path):
    """Use Epic's runtime MCP profiler on this playtest's own loopback port."""
    from mcp_smoke import Client

    log = (game.drive / "game.log").read_text(errors="replace")
    cmd = next(line for line in log.splitlines() if "LogInit: Command Line:" in line)
    # The runtime toolset has no editor FileSystem.ResolvePath. Match the
    # private drive and project before connecting to the game that owns it.
    assert game.drive.as_posix() in cmd and (ROOT / "Quest.uproject").as_posix() in log
    port = int(re.search(r"-ModelContextProtocolPort=(\d+)", cmd)[1])
    assert port != 8000 and f"Starting MCP server on port {port} " in log
    with closing(Client(f"http://127.0.0.1:{port}/mcp", timeout=35)) as client:
        client.initialize()
        result = client.call("call_tool", {"toolset_name": GPU, "tool_name": "TriggerGPUProfile",
                                           "arguments": {"minInclusiveMs": 0}})
    assert not result.get("isError"), str(result)[:256]
    data = json.loads(result["content"][0]["text"])
    path.write_text(json.dumps(data, indent=2), encoding="utf-8")

    return "\n".join(opaque(data["returnValue"]))


def resources(game, path):
    game.send([f"resources {path}"])
    return read_pool(written(path).decode("utf-8-sig"))


def read_pool(text):
    header, mark, dump = text.partition("Pooled Render Targets:")
    assert mark and "MB used," in dump, "Incomplete render target dump"
    flags = {key: int(value) for key, value in re.findall(r"(?m)^(\w+)\s+(\d+)\s*$", header)}
    # Unreal counts a cached pooled target as unused after two frames. Retain the full dump.
    names = r"Shadow\.Virtual\.PhysicalPagePool|Lumen\.Reflections\.(?:SpecularAndSecondMoment|NumFramesAccumulated)"
    live = sorted((name, float(mb)) for mb, name, age in re.findall(
        rf"([\d.]+)MB .*?mip\(s\) ({names}) \(.*?\) Unused frames: (\d+)", dump) if int(age) <= 2)
    return flags, live


def verify(case, quality, state, flags, passes, live):
    assert quality in (3, 4, 5), quality
    high, ultra = quality == 4, quality == 5
    assert flags["dx12"] and flags["lumen"], flags
    if case == "dx12":
        assert flags["hardware"] and flags["virtual_supported"], ("Positive coverage unavailable", flags)
    if case == "software":
        assert not flags["rays_allowed"], flags
    if case == "maps":
        assert not flags["virtual_supported"], flags
    assert flags["hardware"] == flags["rays_allowed"], flags
    rays = bool((high or ultra) and flags["hardware"])
    virtual = bool((high or ultra) and flags["virtual_supported"])
    assert flags["rays_enabled"] == rays and flags["virtual_enabled"] == virtual, flags
    assert state["preset"] == (quality, 2 if ultra else int(high)), state
    assert state["render"][:3] == (rays, virtual, 2 if high else int(ultra)), state
    assert state["screen"][0] == 100 and state["smoothing"] == (4,), state
    assert ("SSR RayMarch" in passes) == high, "Unexpected SSR path"
    assert ("LumenReflections" in passes) == ultra, "Unexpected Lumen reflections"
    assert bool(re.search(r"HardwareRayTracing(?:CS|RGS)", passes)) == rays, "Unexpected hardware tracing"
    if ultra:
        trace = r"ReflectionHardwareRayTracing(?:CS|RGS)" if rays else r"Trace(?:MeshSDFs|Voxels)"
        assert re.search(r"LumenReflections/.*" + trace, passes), trace
    assert any(name.startswith("Shadow.Virtual.") for name, _ in live) == virtual, live
    assert any(name.startswith("Lumen.Reflections.") for name, _ in live) == ultra, live
    vsm = re.search(r"RenderVirtualShadowMaps|FVirtualShadowMapArray::BuildPageAllocation|VirtualShadowMapProjection", passes)
    assert bool(vsm) == virtual, "Unexpected virtual shadow pass"
    if not virtual:
        assert flags["csm"] == 2048 and re.search(r"ShadowDepthPass|ShadowProjection ", passes), flags


def lose_focus(game):
    game.send(["minimize", "wait 2"])
    assert all(row.focus for row in sample(game, "Returned", 31))
    log = (game.drive / "game.log").read_text(errors="replace")
    assert "Quest window minimized 1 focus 0" in log, "Missing real window focus loss"


def run(game, case, window):
    settings = game.home / "Graphics.ini"
    settings.write_text(CUSTOM, encoding="utf-8")
    options = ["-dx12", "-NoSplash", "-ModelContextProtocolStartServer", *CASES[case]]
    game.start(window, options, settings)
    game.send(["type Laurel", "key Enter", "key Enter"])
    game.skip_opening()
    game.send(["send Debug:Do:speed:0"])
    if case == "maps":
        game.send(["tune r.Shadow.Virtual.ProjectEnabled 0"])
    before = display(game)

    def preferences():
        return settings.read_text(encoding="utf-8").split("[Quest.Preferences]")[1].split("[")[0].splitlines()

    saved = preferences()
    assert "Quality=3" in saved and "Lighting=3" in saved and "Reflections=0" in saved, saved

    def unchanged():
        assert preferences() == saved, settings

    views = {}

    def capture(label, quality):
        # Measure settled frames before the screenshot, memory dump or instrumented frame.
        name = scene + label
        base = game.home / name
        rows = sample(game, name)
        state = display(game)
        base.with_suffix(".json").write_text(json.dumps(dict(display=state, timing=rows)))
        game.send([f"scene {base}.scene"])
        actual = written(base.with_suffix(".scene")).decode().splitlines()
        assert actual[0] == f"1 1 {place}" and actual[2] == "clear", actual[:4]
        # The game chooses the fishing spot. Match the hero, location and weather within this run.
        assert len(actual) >= 4 and actual[3] and views.setdefault(scene, actual[:4]) == actual[:4], actual
        game.shot(name)
        flags, live = resources(game, base.with_suffix(".pool"))
        passes = profile(game, base.with_suffix(".gpu.json"))
        print(name, state["render"], flags, live, flush=True)
        assert display(game) == state, name
        controls = targets(game)
        assert "Menu:Row:2" not in controls, name
        assert ("Menu:Choose:Quality:3" in controls) == (label != "Restart"), name
        unchanged()
        if quality == 3:
            assert state == before, (before, state)
        verify(case, quality, state, flags, passes, live)
        return live

    for scene, place, move, cancel in (("Field", 0, "foe", "key Escape"),
                                       ("Dungeon", 2, "dungeon:0", "send Menu:Away"),
                                       ("Fishing", 1, "fish", "key Escape")):
        game.send([f"send Debug:Do:{move}", "wait 5" if place == 1 else "wait 2"])
        assert game.frame()["debug"]["speed"] == "Paused"
        open_display(game)
        game.send([GRAPHICS])
        choices = targets(game)
        assert "Menu:Row:2" in choices, choices
        assert ("Menu:Choose:Shadows:2" in choices) == (case != "maps"), choices
        assert ("Menu:Choose:HardwareLumen:1" in choices) == (case != "software"), choices
        game.send([COMPARE])
        capture("Before", 3)
        game.send([HIGH])
        capture("High", 4)
        game.send([ULTRA])
        warm = capture("Ultra", 5)
        if window and cancel == "send Menu:Away":
            lose_focus(game)
        else:
            game.send([cancel])
        assert display(game) == before
        game.send([COMPARE])
        capture("Restored", 3)
        if scene == "Field":
            # A second cycle should reuse or replace the same live allocations.
            game.send([ULTRA])
            again = capture("Repeat", 5)
            assert warm and again == warm, (warm, again)
            game.send(["key Escape", COMPARE])
            capture("Released", 3)
        game.send(["key Escape", "key Escape", "key Escape"])

    # The normal quit path saves preferences too. An unaccepted preview must not leak through.
    open_display(game)
    game.send([GRAPHICS, COMPARE, ULTRA])
    assert display(game)["preset"] == (5, 2)
    unchanged()
    close(game)
    game.process.wait(30)
    unchanged()
    game.start(window, options, settings)
    if case == "maps":
        game.send(["tune r.Shadow.Virtual.ProjectEnabled 0"])
    assert display(game) == before
    unchanged()
    game.send(["key Enter"])
    resume_hero(game, "Laurel", game.frame())
    scene, place = "Field", 0
    game.send(["send Debug:Do:speed:0", "send Debug:Do:foe", "wait 2"])
    open_display(game)
    # Confirm the normal Graphics page, then profile gameplay without opening a new preview.
    game.send([GRAPHICS])
    controls = targets(game)
    assert "Menu:Row:2" in controls and "Menu:Choose:Quality:3" in controls, controls
    game.send(["key Escape", "key Escape"])
    capture("Restart", 3)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--case", choices=CASES, action="append", help="repeat to select cases, default all")
    parser.add_argument("--window", action="store_true", help="also minimize and restore the game window")
    args = parser.parse_args()
    if not host.WINDOWS or not __debug__:
        parser.error("Requires Windows and Python assertions")
    sys.path.insert(0, str(host.ENGINE / "Extras/AgentTools/mcp"))
    deck = ROOT / "Saved/Playtests"
    deck.mkdir(parents=True, exist_ok=True)
    for case in args.case or CASES:
        game = Game(Path(tempfile.mkdtemp(prefix=f"Paths-{case}-", dir=deck)).name)
        print("Keeping evidence in", game.home, flush=True)
        try:
            run(game, case, args.window)
        finally:
            if game.running():
                close(game)
            if game.process:
                game.process.wait(30)
        for path in (game.home / "Drive").glob("*/game.log"):
            faults = re.search(r"Log(?:D3D12RHI|Renderer|RHI): Error:|Fatal error:|DXGI_ERROR_DEVICE_"
                               r"|Out of (?:video )?memory|Failed to allocate|Page Pool overflow|Ensure condition failed",
                               path.read_text(errors="replace"), re.I)
            assert not faults, (path, faults[0])

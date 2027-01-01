"""Measure the uncooked game and render matching stills for quality review.

Use --capture to record a separate still of each measured scene. Do not run
other editor instances concurrently when comparing frame times.
"""

import argparse
import json
import os
from pathlib import Path
import re
import subprocess

from editor_log import has_presentation_error
import host

ROOT = Path(__file__).resolve().parents[1]
EDITOR = host.EDITOR
DATA = ROOT / "Saved" / "ArtReview"
RESULTS = ROOT / "Saved" / "Playtests"
SCENES = {
    "Act": ["Scene1_1"],
    "Regions": ["Region01", "Region05", "Region50"],
    "Shores": ["Shore05"],
    "RouteRooms": ["Boss"],
    "ArcLosses": ["MatchContainment_29", "MatchSkyLoss_58"],
    "Keystones": ["ChessMove"],
    "Ascent": ["Halls", "Forge"],
}
TIMING = re.compile(r"Quest timing (.+?): (\d+) frames, ([.\d]+) fps, ([.\d]+) ms median, "
                    r"([.\d]+) ms p95, ([.\d]+) ms worst")


def add_presets(parser):
    """Stills, timings and motion all use the same launch-only game presets."""
    preset = parser.add_mutually_exclusive_group()
    preset.add_argument("--smooth", dest="preset", action="store_const", const="Smooth", help="use Medium graphics")
    preset.add_argument("--performance", dest="preset", action="store_const", const="Performance", help="use Low graphics")


def prepare(label, take):
    if take:
        source = DATA / f"{take}.json"
        if not source.exists() and not source.is_symlink():
            source = ROOT / "Review/Remaster" / source.name
        return {f"{label}_{k}": v for k, v in json.loads(source.read_text()).items()}
    shots = {}
    for fixture, names in SCENES.items():
        path = DATA / (fixture + ".json")
        if not path.is_file():
            print(f"Skipping missing {fixture}. Use --take with your own recording for a fixed comparison.")
            continue
        tape = json.loads(path.read_text())
        for name in names:
            shots[f"{label}_{name}"] = tape[name]
    if not shots:
        raise SystemExit("Missing art review recordings. See Unreal/PLAYTEST.md.")
    return shots


def location(frame):
    panel = frame.get('panel') or {}
    if panel.get("board"):
        return panel["board"]["kind"]
    if panel:
        return next((key.title() for key in panel if key not in ("bounds", "runs")), "Menu")
    if frame.get("fish"):
        return frame["fish"]["spot"]
    if frame.get("dungeon"):
        return " / ".join([frame["dungeon"]["name"], frame["dungeon"]["room"]])
    return frame["place"]


def frame_timeout(shot_count):
    return 1000 + 5 * shot_count


def check_writes(log, shots):
    """Require one successful PNG write per capture, in order, including the final write."""
    saved = re.findall(r"Quest saved still (.+)", log)
    expected = [f"Melee-{name}.png" for name in shots]
    if saved != expected:
        for actual, wanted in zip(saved, expected):
            if actual != wanted:
                raise SystemExit(f"Expected {wanted}, got {actual}")
        raise SystemExit(f"Expected {len(expected)} PNG writes, got {len(saved)}")


def command(path, shots, port, settings, capture, *, queue_writes=False, preset=None, look=None):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(shots))
    cmd = [EDITOR, ROOT / "Quest.uproject", "-game", "-RenderOffscreen", "-unattended",
           "-NoSplash", "-NoSound", "-NoP4", "-windowed", "-ResX=1600", "-ResY=900",
           "-ForceRes", "-stdout", "-FullStdOutLogOutput", "-QuestReview",
           f"-QuestTake={path.stem}", f"-ModelContextProtocolPort={port}"]
    if preset:
        cmd.append(f"-QuestQuality={preset}")
    if look:
        cmd.append(f"-QuestLook={look}")
    if settings:
        cmd.append("-ExecCmds=" + ",".join(settings))
    if not capture:
        cmd.append("-QuestTiming")
    elif queue_writes:
        cmd.append("-QuestWriteStills")
    return cmd


def run(label, shots, port, settings, capture, *, queue_writes=False, preset=None, hero=False, trace=False, look=None):
    if (hero and capture) or (trace and not hero):
        raise ValueError("Hero timing and Insights require a separate pass without screenshots")
    env = {k: v for k, v in os.environ.items() if not k.startswith("QUEST_")}
    RESULTS.mkdir(parents=True, exist_ok=True)
    cmd = command(DATA / f"Timing{label}.json", shots, port, settings, capture,
                  queue_writes=queue_writes, preset=preset, look=look)
    if capture and (queue_writes or os.environ.get("QUEST_CHECK_PROJECT") == str(ROOT / "Quest.uproject")):
        cmd += host.game_worker(ROOT)
    if hero:
        cmd.extend(["-QuestHeroCost", "-QuestMotion"])
    if trace:
        cmd.extend(["-trace=cpu,frame,bookmark,object,animation,gpu", f"-tracefile={RESULTS / (label + '.utrace')}"])
    tag = "Preview" if capture else "Measure"
    log = RESULTS / f"{tag}-{label}.log"
    with log.open("w") as stream:
        subprocess.run(cmd, cwd=ROOT, env=env, stdout=stream, stderr=subprocess.STDOUT,
                       check=True, timeout=frame_timeout(len(shots)))
    lines = log.read_text(errors="replace")
    if has_presentation_error(lines):
        raise SystemExit(f"Review Unreal errors in {log}")
    if capture:
        if queue_writes:
            check_writes(lines, shots)
            return lines
        for name in shots:
            if f'Melee-{name}' not in lines:
                raise SystemExit(f"Missing capture for {name} in {log}")
        return lines
    results = {}
    print(f"{'Scene':32}   fps   median     p95   worst   (ms)    Location", flush=True)
    for name, count, fps, median, p95, worst in TIMING.findall(lines):
        if name in results:
            raise SystemExit(f"Repeated timing for {name} in {log}")
        assert int(count) == 150
        place = location(shots[name])
        results[name] = dict(location=place, frames=int(count), fps=float(fps), median=float(median),
                             p95=float(p95), worst=float(worst))
        print(f"{name:32} {fps:>5} {median:>8} {p95:>7} {worst:>7}    {place}", flush=True)
    if list(results) != list(shots):
        raise SystemExit(f"Missing, repeated or misordered scenes in {log}")
    (RESULTS / f"Measure-{label}.json").write_text(json.dumps({
        "resolution": [1600, 900], "preset": preset or "Native", "overrides": settings,
        "warmup": 45, "measurements": results,
    }, indent=2))
    return lines


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("label", help="identifier for saved results and optional captures")
    parser.add_argument("--port", type=int, default=host.free_port())
    parser.add_argument("--take", help="use scenes from Saved/ArtReview or Review/Remaster")
    parser.add_argument("--scene", action="append", help="one scene name, e.g. Scene1_1. Repeat to include more")
    parser.add_argument("--capture", action="store_true", help="render matching stills after measuring")
    add_presets(parser)
    parser.add_argument("--screen", type=int, choices=range(50, 101), metavar="50..100")
    parser.add_argument("--downsample", type=int, choices=(8, 16, 24, 32))
    parser.add_argument("--resolution", type=int, choices=(4, 8, 16))
    args = parser.parse_args()
    if not args.label.isidentifier() or (args.take and not args.take.isidentifier()):
        parser.error("Use a short identifier for each label and recording")
    settings = []
    for key, value in [
        ("r.ScreenPercentage", args.screen),
        ("r.Lumen.ScreenProbeGather.DownsampleFactor", args.downsample),
        ("r.Lumen.ScreenProbeGather.TracingOctahedronResolution", args.resolution),
    ]:
        if value:
            settings.append(f"{key} {value}")
    if args.preset and settings:
        parser.error("Choose a preset or specify the individual rendering settings")
    scenes = prepare(args.label, args.take)
    if args.scene:
        selected = [f"{args.label}_{key}" for key in args.scene]
        for name in selected:
            if name not in scenes:
                parser.error(f"Unknown scene {name}")
        scenes = {name: scenes[name] for name in selected}
    run(args.label, scenes, args.port, settings, False, preset=args.preset)
    if args.capture:
        run(args.label, scenes, args.port, settings, True, preset=args.preset)

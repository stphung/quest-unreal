"""Time the same field cleave on both heroes at 1600 x 900 after building the editor.

  python3 -B Unreal/Tools/measure_hero_motion.py Before --native
  python3 -B Unreal/Tools/measure_hero_motion.py After --native --against Before
  python3 -B Unreal/Tools/measure_hero_motion.py After --logs --against Before
  python3 -B Unreal/Tools/measure_hero_motion.py CloseBefore --native --close
  python3 -B Unreal/Tools/contract.py prepare-replay Unreal/Saved/DeepCost.json
  python3 -B Unreal/Tools/measure_hero_motion.py DeepBefore --native --deep Unreal/Saved/DeepCost.json

Use a fresh label and an idle machine. Each preset runs in three separate
editor processes. --trace adds a separate Insights pass outside the comparison.
Results and traces are private under Unreal/Saved/Playtests. Run each view
separately. Keep the same private replay file across builds. The Deep uses
the populated panel with the same fight running behind it. Its counters
measure total scene work, including any hidden work that remains active.
"""
import argparse
from hashlib import sha256
import json
import math
from pathlib import Path
import re
from statistics import median
import subprocess

import frame_check
import gear_review
import host


REPEATS = 3
FRAMES = 150
TARGET = 1000 / 60
LOOK = "0,260,6,40,-30"


def outfits():
    """Keep the greatsword and opponent identical across light and heavy fits."""
    fits = dict(gear_review.outfits())
    shots = {}
    for figure, hero in (("female", "Aspen"), ("male", "Rowan")):
        light, heavy = fits[figure + "Common"], fits[figure + "Legendary"]
        light["equipment"][0] = heavy["equipment"][0]
        shots[hero + "Light"] = light
        shots[hero + "Heavy"] = heavy
    return shots


def populated_panel(frames):
    """Use a recorded, unobscured Deep with a full squad list and four missions."""
    for frame in frames.values():
        panel = frame.get("panel") or {}
        view = panel.get("deep") or {}
        world = view.get("world") or {}
        if (view.get("mode") == "Active" and "modal" in view and not view["modal"]
                and len(world.get("mercs", [])) >= 12 and len(world.get("missions", [])) == 4
                and len(world.get("layers", [])) >= 29):
            return panel
    raise ValueError("The replay has no populated Deep with 12 mercenaries, four missions and 29 layers")


def with_panel(shots, panel):
    return {key: dict(shot, panel=panel) for key, shot in shots.items()}


def revision():
    def git(*args):
        return subprocess.check_output(["git", *args], cwd=frame_check.ROOT)
    head = git("rev-parse", "HEAD").decode().strip()
    paths = ("Source", "Config", "Motion", "Quest.uproject")
    changes = git("diff", "--binary", "HEAD", "--", *paths)
    for name in git("ls-files", "-z", "--others", "--exclude-standard", "--", *paths).split(b"\0"):
        if name:
            changes += name + sha256((frame_check.ROOT / name.decode()).read_bytes()).digest()
    return head + (" + local engine changes " + sha256(changes).hexdigest()[:16] if changes else "")


def machine(text):
    def value(key, required=True):
        hit = re.search(re.escape(key) + r"\s*([^\r\n]+)", text)
        if not hit and required:
            raise ValueError(f"Missing {key} in engine log")
        return " ".join(hit[1].split()) if hit else None
    return dict(engine=value("LogInit: Engine Version:"), build=value("LogInit: Build Configuration:"),
                hardware=value("LogInit: OS:"), driver=value("Driver Version:", False))


def measured(text, shots, preset):
    """Thread and GPU counters can lag a pose. Compare their shot distributions."""
    costs, samples = {}, {name: [] for name in shots}
    for line in text.splitlines():
        if "Quest cost " in line:
            name, hero, rhi, *values = line.split("Quest cost ", 1)[1].split()
            width, height, screen, aa, vsync, cap, rig, parts = map(float, values)
            expected = (83, 2) if preset == "Smooth" else (100, 4)
            if (name in costs or name not in samples or not name.startswith(hero) or rhi.lower() == "null"
                    or (width, height, screen, aa, vsync, cap) != (1600, 900, *expected, 0, 0)
                    or not (0 < rig < math.inf and 0 < parts < math.inf)):
                raise ValueError(f"Unexpected {preset} setup in {line}")
            costs[name] = dict(rhi=rhi, rigSections=rig, gearSections=parts)
        if "Quest work " in line:
            name, index, *values = line.split("Quest work ", 1)[1].split()
            row = tuple(map(float, values))
            if (name not in costs or int(index) != len(samples[name]) or len(row) != 5
                    or not all(math.isfinite(v) and v >= 0 for v in row)):
                raise ValueError(f"Invalid timing sample in {line}")
            samples[name].append(row)
    if list(costs) != list(shots) or any(len(rows) != FRAMES for rows in samples.values()):
        raise ValueError("Incomplete or misordered counter capture")
    timings = frame_check.TIMING.findall(text)
    if [entry[0] for entry in timings] != list(shots):
        raise ValueError("Missing or repeated timing block")
    # UE 5.9 Metal can leave GNumDrawCallsRHI unset for the entire run.
    # Retain the other measurements only for that exact missing signal.
    missing_draws = (all(cost["rhi"] == "Metal" for cost in costs.values())
                     and all(row[-1] == 0 for rows in samples.values() for row in rows))
    for name, count, _, mid, tail, worst in timings:
        if int(count) != FRAMES or not 0 < float(mid) <= float(tail) <= float(worst) < math.inf:
            raise ValueError(f"Invalid frame times for {name}")
        game, render, gpu, physical, draws = zip(*samples[name])
        # An unavailable GPU timer is not a zero-cost GPU.
        draw_count = None if missing_draws else median(draws)
        if min(median(game), median(render), median(gpu), max(physical)) <= 0 or draw_count == 0:
            raise ValueError(f"Missing CPU, GPU, memory or draw counters for {name}")
        costs[name].update(median=float(mid), p95=float(tail), worst=float(worst), game=median(game),
                           render=median(render), gpu=median(gpu), peakMiB=max(physical), draws=draw_count)
    return costs


def record(label, native, trace, *, close=False, deep=None):
    if close and deep is not None:
        raise ValueError("Measure the Deep and close camera separately")
    shots = outfits()
    if deep is not None:
        shots = with_panel(shots, deep)
    source = (frame_check.ROOT / "Source/Quest/Rehearsal.cpp").read_text(encoding="utf-8")
    method = source.split("void AMeadowHUD::MeasureFrameTimes()", 1)[1].split("\n}", 1)[0]
    inputs = dict(shots=list(shots), resolution=[1600, 900], warmup=45, frames=FRAMES,
                  fixture=sha256(json.dumps(shots, sort_keys=True).encode()).hexdigest(),
                  timing=sha256(method.encode()).hexdigest())
    if close:
        inputs["look"] = LOOK
    if deep is not None:
        inputs["panel"] = "Deep"
    result = dict(revision=revision(), inputs=inputs, runs={})
    for preset in (("Smooth", "Native") if native else ("Smooth",)):
        controls = ["t.MaxFPS 0", "r.VSync 0"]
        inputs[preset] = list(controls)
        if preset == "Smooth":
            inputs[preset] += (frame_check.ROOT / "Config/Smooth.txt").read_text().strip().split(",")
        runs = result["runs"][preset] = []
        for repeat in range(REPEATS + int(trace)):
            traced = repeat == REPEATS
            key = f"Cost_{label}_{preset}_" + ("Insights" if traced else str(repeat + 1))
            text = frame_check.run(key, shots, host.free_port(), controls, False, preset=preset, hero=True,
                                   trace=traced, look=inputs.get("look"))
            data = measured(text, shots, preset)
            info = machine(text)
            if inputs.setdefault("machine", info) != info:
                raise ValueError("Engine or hardware changed during the study")
            if traced:
                path = frame_check.RESULTS / (key + ".utrace")
                if not path.is_file() or not path.stat().st_size:
                    raise ValueError(f"Missing Insights capture {path}")
                print(f"Trace excluded from timing {path}")
            else:
                runs.append(data)
    if result["revision"] != revision():
        raise ValueError("Engine sources changed during timing")
    return result


def report(after, before=None):
    if before and before["inputs"] != after["inputs"]:
        raise ValueError("Use the same hardware, engine, presets, test motion and timing method")
    faults = []
    print(f"Measured {after['revision']} on {after['inputs']['machine']}")
    if before:
        print(f"Against {before['revision']}")
    for preset, runs in after["runs"].items():
        control = before["runs"][preset] if before else []
        if len(runs) != REPEATS or (before and len(control) != REPEATS):
            raise ValueError(f"Need {REPEATS} independent runs per preset")
        for shot in after["inputs"]["shots"]:
            if len({run[shot]["rhi"] for run in runs + control}) != 1:
                raise ValueError("Rendering backend changed")
            print(f"{preset} {shot} {runs[0][shot]['rhi']}   median of runs [range]")
            for key in ("median", "p95", "worst", "game", "render", "gpu", "draws", "peakMiB", "rigSections", "gearSections"):
                values = [run[shot][key] for run in runs]
                old = [run[shot][key] for run in control]
                if key == "draws" and None in values + old:
                    if runs[0][shot]["rhi"] != "Metal" or any(x is not None for x in values + old):
                        raise ValueError("Inconsistent draw counters")
                    print(f"  {key:12} unavailable on Metal")
                    continue
                def summary(rows):
                    return f"{median(rows):.2f} [{min(rows):.2f}..{max(rows):.2f}]"
                print(f"  {key:12} " + (summary(old) + " -> " if old else "") + summary(values))
                if key in ("median", "p95"):
                    if old and min(values) > max(old):
                        faults.append(f"{preset} {shot} {key} slower than every baseline run")
                    if preset == "Smooth" and median(values) > TARGET:
                        faults.append(f"{preset} {shot} {key} over the 60 fps budget")
    return faults


def path_for(label):
    if not label.isidentifier():
        raise ValueError("Use a short identifier for the timing label")
    return frame_check.RESULTS / f"HeroCost-{label}.json"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("label")
    parser.add_argument("--against", help="compare with an existing baseline label")
    parser.add_argument("--native", action="store_true", help="also run at Native quality")
    view = parser.add_mutually_exclusive_group()
    view.add_argument("--close", action="store_true", help="use the close armor camera")
    view.add_argument("--deep", type=Path, help="load a populated panel from a private contract replay")
    parser.add_argument("--trace", action="store_true", help="add a separate Unreal Insights run")
    parser.add_argument("--logs", action="store_true", help="read existing reports without running Unreal")
    args = parser.parse_args()
    if args.against == args.label or (args.logs and (args.trace or args.native or args.close or args.deep)):
        parser.error("Use distinct labels. --logs reads existing presets without recapturing")
    path = path_for(args.label)
    baseline = json.loads(path_for(args.against).read_text()) if args.against else None
    if args.logs:
        measurements = json.loads(path.read_text())
    else:
        if path.exists():
            parser.error(f"{path} exists. Use a fresh label or --logs")
        panel = populated_panel(json.loads(args.deep.read_bytes())) if args.deep else None
        measurements = record(args.label, args.native, args.trace, close=args.close, deep=panel)
        path.write_text(json.dumps(measurements, indent=2))
        print(path)
    failures = report(measurements, baseline)
    if failures:
        raise SystemExit("\n".join(failures))

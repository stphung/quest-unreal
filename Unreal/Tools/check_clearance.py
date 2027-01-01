#!/usr/bin/env python3
"""Check the final meshes during a recorded walk, arm exercise or strike.

Run record.py --journey for Pond, Return and Trail. Arms and the attacks use
record.py's Act.json. Each invocation of Unreal gets one hero, outfit and take.
For example, check_clearance.py Pond Return --suit Lancer checks both heroes
carrying the spear to and from the pond. Reuse a log with the same options
plus --logs. Follow the printed review commands for a matching Smooth movie
or exercise still. Use --study clearance for strikes so the chosen stroke,
contact clock and target height match the numerical audit.

A crossing is the distance (cm) from a triangle face to the nearer end of
a piercing edge along its normal. It is not the overlap of two solid volumes.
Compare the reported chest-local point in the rear and side cameras. Sweeps
linearly interpolate the final vertices in that frame of reference. The
checker also samples the middle of box overlaps shorter than one grid step.
Contacts between samples or a curved path between ticks can still hide.
"""
import argparse
from collections import defaultdict
from hashlib import sha256
import json
import math
import os
from pathlib import Path
import subprocess

from check_arms import FIGURES, FRAMES
from check_strikes import HEIGHTS, STROKES, WARDROBE, wardrobe
import check_travel
from editor_log import has_presentation_error
import host

ROOT = Path(__file__).resolve().parents[1]
TAKES = ROOT / "Saved/ArtReview"
LOGS = ROOT / "Saved/Playtests"
ROUTES = ("Pond", "Return", "Trail")
PARTS = "hair cape weapon helmet bracer cuff shoulder farshoulder".split()
PAIRS = ("hair-cape", "hair-weapon", "cape-weapon", "bracer-helmet", "cuff-helmet",
         "shoulder-helmet", "farshoulder-helmet")
CONTROLS = "Quest clearance controls passed, visible heads, window probe, corner step 0.250 cm, contact 0.010 cm"


def strike_flags(action):
    return ["-QuestStrikeAudit", f"-QuestStroke={STROKES.index(action)}"]


def replay_flags(name, take):
    """A clearance film must replay the same fixture, including the 0.38 s cue."""
    parts = name.split("_")
    if len(parts) == 4 and parts[0] == "Clearance" and parts[1] in FIGURES and parts[2] in WARDROBE:
        _, figure, suit, stroke = parts
        for action in STROKES:
            for height, z in HEIGHTS.items():
                label = "Fit" + suit + height
                if (stroke == action + height and set(take) == {label} and take[label].get("figure") == figure
                        and take[label].get("studyHeight") == z):
                    return strike_flags(action)
    raise SystemExit(f"Expected a matching strike take from check_clearance.py, got {name}")


def recording(action, figure, suit, height):
    """Change just the review outfit, preserving Quest's recorded timing."""
    if action in ROUTES:
        frames = json.loads((TAKES / f"{action}.json").read_text())
        outfit = wardrobe(next(iter(frames.values())), figure)["Fit" + suit]
        take = {name: dict(state, figure=figure, equipment=outfit["equipment"]) for name, state in frames.items()}
        return take, ["-QuestMotion", "-QuestRouteAudit"]
    state = json.loads((TAKES / "Act.json").read_text())["Scene1_1"]
    shot = wardrobe(state, figure)["Fit" + suit]
    flags = ["-QuestStudy", "-QuestForms"]
    if action == "Arms":
        flags += ["-QuestArms", "-QuestArmAudit"]
    else:
        flags += strike_flags(action)
        if height:
            shot["studyHeight"] = HEIGHTS[height]
    return {"Fit" + suit + height: shot}, flags


def stamp(source):
    return f"Quest clearance take {source.stem} {sha256(source.read_bytes()).hexdigest()}"


def launch(source, flags, log):
    env = {k: v for k, v in os.environ.items() if not k.startswith("QUEST_")}
    args = [host.EDITOR, ROOT / "Quest.uproject", "-game", "-unattended", "-nullrhi", "-NoSplash",
            "-NoSound", "-NoP4", "-stdout", "-FullStdOutLogOutput", "-QuestReview", "-QuestClearance",
            f"-QuestTake={source.stem}", f"-ModelContextProtocolPort={host.free_port()}", "-ExecCmds=t.MaxFPS 0", *flags]
    signature = stamp(source)
    with log.open("w") as stream:
        subprocess.run(args, env=env, cwd=ROOT, stdout=stream, stderr=subprocess.STDOUT, check=True, timeout=900)
        print("\n" + signature, file=stream)


def span(action, take):
    # Raw ReviewFrame is one-based and includes the warm-up for the take.
    if action in ROUTES:
        tick = next(iter(take.values()))["tickMs"]
        return 43, math.ceil(len(take) * tick * .03)
    return (2, FRAMES) if action == "Arms" else (13, 90)


def visor_gap(text, count):
    """TraceJourney measures the visible eye and visor through the actual lens."""
    expected, measured = set(), {}
    for line in text.splitlines():
        if check_travel.TAG in line:
            sample = check_travel.Sample.read(line)
            if sample.travel < 1 and (sample.origin if sample.arrived else sample.target) == 1:
                expected.add(sample.frame)
        elif "Quest visor " in line:
            frame, gap = line.partition("Quest visor ")[2].split()
            n, px = int(frame), float(gap)
            if n in measured or not 0 <= n < count or not math.isfinite(px):
                raise ValueError(f"Invalid or duplicate visor sample {line}")
            measured[n] = px
    if not expected or measured.keys() != expected:
        raise ValueError("Missing or unexpected spear transfer measurements")
    return min((px, n) for n, px in measured.items())


def inspect(text, figure, suit, action, start, count):
    """Reject incomplete runs, even if the only lost row was a crossing."""
    if has_presentation_error(text) or text.count(CONTROLS) != 1:
        raise ValueError("Missing visible-head controls or Unreal reported an error")
    body = "Aspen" if figure == "female" else "Rowan"
    frames, pairs = {}, {}
    for line in text.splitlines():
        if "Quest fit frame " in line:
            raw, rig, clock, continuous, latch, *sizes = line.partition("Quest fit frame ")[2].split()
            n = int(raw) - start
            if n < 0:
                continue
            sizes = list(map(int, sizes))
            clock, latch = float(clock), float(latch)
            if (n in frames or rig != body or len(sizes) != len(PARTS) or min(sizes) < 0 or
                    not math.isfinite(clock) or not 0 <= latch <= 1 or continuous not in ("0", "1")):
                raise ValueError(f"Invalid or duplicate frame {line}")
            parts = {name for name, size in zip(PARTS, sizes) if size}
            # FitMannequin hides shells on bare heroes and both heroes' locks
            # under closed helmets. The arm exercise can put the weapon away.
            outfit = WARDROBE[suit]
            required = {"cape", "helmet", "bracer", "cuff", "shoulder", "farshoulder"} if outfit else set()
            if not outfit or outfit[2] == "Crown":
                required.add("hair")
            if action != "Arms" or 252 <= n <= 312:
                required.add("weapon")
            if required - parts:
                raise ValueError(f"Frame {n} missing surfaces {sorted(required - parts)}")
            hidden = parts - required - {"weapon"}
            if hidden:
                raise ValueError(f"Frame {n} sampled hidden surfaces {sorted(hidden)}")
            frames[n] = (clock, bool(int(continuous)), latch, parts)
        elif "Quest fit pair " in line:
            raw, pair, sweep, steps, first, worst, depth, x, y, z, peak = line.partition("Quest fit pair ")[2].split()
            n = int(raw) - start
            if n < 0:
                continue
            first, worst, depth, x, y, z = map(float, (first, worst, depth, x, y, z))
            steps, peak = int(steps), int(peak)
            if ((n, pair) in pairs or sweep not in ("0", "1") or steps < 1 or
                    (sweep == "0" and (steps != 1 or (depth and first != 1))) or
                    not all(map(math.isfinite, (first, worst, depth, x, y, z))) or
                    not ((depth == 0 and first == 2 and worst == 0 and peak == 0) or
                         (depth >= .01 and 0 < first <= worst <= 1 and 1 <= peak <= steps))):
                raise ValueError(f"Invalid or duplicate crossing {line}")
            pairs[n, pair] = (bool(int(sweep)), steps, first, worst, depth, (x, y, z), peak)
    if count < 2 or set(frames) != set(range(count)):
        raise ValueError(f"Expected {count} consecutive samples, got {len(frames)}")
    expected = {(n, pair) for n, (_, _, _, parts) in frames.items()
                for pair in PAIRS if parts.issuperset(pair.split("-"))}
    if pairs.keys() != expected:
        raise ValueError(f"Wrong pair coverage {sorted(pairs.keys() ^ expected)[:4]}")
    latched = sum(latch == 1 for _, _, latch, _ in frames.values())
    if action in ("Pond", "Return") and suit in ("Legendary", "Lancer", "God") and not latched:
        raise ValueError("The long weapon never latched to the cloak")
    resets = sum(not frames[n][1] for n in range(1, count))
    if resets == count - 1:
        raise ValueError("No continuous movement measured")
    hits = defaultdict(list)
    for (n, pair), (sweep, steps, first, worst, depth, point, peak) in pairs.items():
        clock, continuous, latch, _ = frames[n]
        if n and sweep != (continuous and (n - 1, pair) in pairs):
            raise ValueError(f"Unexpected sweep at frame {n} for {pair}")
        if n and continuous and clock <= frames[n - 1][0]:
            raise ValueError(f"Clock did not advance at {n}")
        if depth:
            previous = frames[n - 1][0] if sweep and n else clock
            when = previous + (clock - previous) * worst - frames[0][0]
            hits[pair].append((depth, n, first, worst, when, point, latch, sweep, peak))
    print(f"  {count} frames, {latched} latched, {resets} resets, "
          f"{max(p[1] for p in pairs.values())} maximum subdivisions, "
          "0.250 cm per corner with short-window probes, 0.010 cm contact tolerance")
    faults = []
    if suit == "Lancer" and action in ("Pond", "Return"):
        gap, frame = visor_gap(text, count)
        print(f"  spear to eye or visor {gap:.2f} px minimum at frame {frame}")
        if gap < check_travel.VISOR_GAP:
            faults.append(f"spear across face at frame {frame}, gap {gap:.2f} px, minimum {check_travel.VISOR_GAP:g} px")
    for pair, found in sorted(hits.items()):
        depth, n, _, worst, when, point, latch, sweep, peak = max(found)
        first = min(max(0, row[1] - 1 + row[2]) for row in found)
        interval = f"frames {n - 1}–{n}, {peak} subdivisions" if sweep and n else f"frame {n} only"
        faults.append(f"{body} {suit} {pair} crossed in {len(found)} intervals, first frame {first:.3f}, "
                      f"worst {depth:.3f} cm at frame {max(0, n - 1 + worst):.3f} ({when:.4f} s), "
                      f"{interval}, chest-local {point}, end latch {latch:.2f}")
    return faults


def review(name, action, figure, suit):
    """The numeric run checks visible sections, not occlusion from the camera."""
    print("  The sampled sections were enabled. Check camera visibility and adjacent frames on Smooth.")
    if action == "Arms":
        print(f"  python3 -B Unreal/Tools/check_arms.py --figure {figure} --outfit {suit} "
              f"--view front side back --film Unreal/Saved/ArtReview/{name}")
        return
    mode = "--study clearance" if action in STROKES else "--clean"
    for angle in (0 if action in STROKES else 180, 90):
        print(f"  python3 -B Unreal/Tools/clip.py {name} {mode} --smooth --look {angle},260,6,40,-30")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("actions", nargs="+", choices=(*ROUTES, "Arms", *STROKES))
    parser.add_argument("--figure", action="append", choices=FIGURES, help="default both heroes")
    parser.add_argument("--suit", action="append", choices=WARDROBE, help="default Legendary and Lancer")
    parser.add_argument("--height", choices=("Low", "Mid", "High"), default="Low", help="strike target")
    parser.add_argument("--logs", action="store_true", help="recheck the previous takes without launching Unreal")
    args = parser.parse_args()
    LOGS.mkdir(parents=True, exist_ok=True)
    bad = 0
    for figure in args.figure or FIGURES:
        for suit in args.suit or ("Legendary", "Lancer"):
            for action in args.actions:
                height = args.height if action in STROKES and args.height != "Low" else ""
                name = f"Clearance_{figure}_{suit}_{action}{height}"
                source, log = TAKES / f"{name}.json", LOGS / f"{name}.log"
                print(name, flush=True)
                if args.logs:
                    take = json.loads(source.read_text())
                else:
                    take, flags = recording(action, figure, suit, height)
                    source.write_text(json.dumps(take))
                    launch(source, flags, log)
                text = log.read_text(errors="replace")
                if not text.endswith("\n" + stamp(source) + "\n"):
                    raise SystemExit(f"{log} does not match {source.name}. Re-run without --logs.")
                try:
                    faults = inspect(text, figure, suit, action, *span(action, take))
                except ValueError as error:
                    raise SystemExit(f"{log}  {error}") from error
                for fault in faults:
                    print(f"  {fault}")
                if faults:
                    review(name, action, figure, suit)
                bad += len(faults)
    if bad:
        raise SystemExit(f"{bad} clearance reports. Review the recorded takes and logs.")


if __name__ == "__main__":
    main()

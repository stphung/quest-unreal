#!/usr/bin/env python3
"""Swing both arms of both heroes through their whole range, in every wardrobe, inside Unreal.

  check_arms.py                     measure every fitting and compare it with the limits
  check_arms.py --logs              read the last measurements again
  check_arms.py --still 174         inspect the left elbow with the hand at the brow
  check_arms.py --film FOLDER       film light and heavy armor from four sides, one movie each
  check_arms.py --still 279 --outfit Bare Lancer Legendary --view front side

The hands hang, reach ahead, overhead and aside, go to the brow and across the chest,
swing a weapon with its equipped grip. The game's own frame dresses the hero. No save,
inventory or game clock is used. Build QuestEditor first.
"""
import argparse
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
from copy import deepcopy
import json
import math
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

import bridge
from check_strikes import WARDROBE, wardrobe
from editor_log import has_presentation_error
import host
import review_batch

ROOT = Path(__file__).resolve().parents[1]
TAKES, LOGS = ROOT / "Saved/ArtReview", ROOT / "Saved/Playtests"
FIGURES = ("male", "female")
VIEWS = ("front", "side", "back", "above")
FRAMES = 345  # ArmStudy::Frames
TAG = "Quest arms "
# What each measure means, and the most that a body and its straps allow.
LIMITS = {
    "flip": (75., "degrees that the top of the shoulder plate turned away from the chest"),
    "strap": (60., "degrees between the lower edge of the plate and the arm it is strapped to"),
    "snap": (1.5, "cm that a part jumped in one frame beyond what the hand and elbow did"),
    "loose": (6., "cm between the plate and where it sat on the shoulder"),
    "sunk": (14., "percent of the plate that went into the chest, neck or head"),
    "ribs": (5., "cm that the elbow went into the ribs"),
    "bow": (.1, "degrees between the forearm skin at the wrist and the line to the elbow"),
    "wrist": (60., "degrees the hand turned in a single 30 Hz frame"),
    "wrung": (25., "degrees between the skin above the elbow and the way the elbow bends"),
}


def outfits():
    """One ordinary frame of the bridge. Only the clothes and the body are changed."""
    for key in ("QUEST_UNREAL_SAVE", "QUEST_UNREAL_ROSTER", "QUEST_IMPORT_SOURCE", "QUEST_IMPORT_REVIEW"):
        os.environ.pop(key, None)
    quest = bridge.load(release=True)
    hero = quest.quest_start()
    frame = json.loads(quest.quest_step(hero))
    quest.quest_stop(hero)
    return {figure: {name[3:]: shot for name, shot in wardrobe(frame, figure).items()} for figure in FIGURES}


def unreal(take, log, *options, size=(640, 360), timeout=1200):
    command = [host.EDITOR, ROOT / "Quest.uproject", "-game", "-unattended", "-NoSplash", "-NoSound", "-NoP4", "-stdout",
               "-FullStdOutLogOutput", "-QuestReview", "-QuestStudy", "-QuestForms", "-QuestArms", f"-QuestTake={take}",
               f"-ModelContextProtocolPort={host.free_port()}", "-windowed", f"-ResX={size[0]}", f"-ResY={size[1]}", *options]
    env = {k: v for k, v in os.environ.items() if not k.startswith("QUEST_")}
    with log.open("w") as stream:
        subprocess.run([str(part) for part in command], cwd=ROOT, env=env, stdout=stream, stderr=subprocess.STDOUT, check=True, timeout=timeout)
    text = log.read_text(errors="replace")
    if has_presentation_error(text):
        raise SystemExit(f"Review Unreal's errors in {log}")
    return text


def check_grips(lines, figure):
    """Measure the final off-hand bone relative to the actual weapon during the entire hold."""
    seen = set()
    faults = []
    for line in lines:
        if "Quest shaft crosses chest " in line:
            suit, frame = line.partition("Quest shaft crosses chest ")[2].split()
            faults.append(f"{figure} {suit} frame {frame}, spear crosses the chest")
        if "Quest exercise grip " not in line:
            continue
        suit, frame, along, across = line.partition("Quest exercise grip ")[2].split()
        frame, along, across = int(frame), float(along), float(across)
        if (suit, frame) in seen or not all(map(math.isfinite, (along, across))):
            raise ValueError(f"Duplicate or invalid grip in {line}")
        seen.add((suit, frame))
        weapon = WARDROBE[suit][0] if WARDROBE[suit] else "Starter"
        if weapon == "Greatsword":
            valid = -21.5 <= along <= -17.5 and 0 <= across <= .5
        elif weapon == "Spear":
            valid = 18 <= along <= 87 and 0 <= across <= .5
        else:
            valid = across > 7 and math.hypot(along, across) > 22
        if not valid:
            faults.append(f"{figure} {suit} frame {frame}, guide {along:g} cm along and {across:g} cm off {weapon}")
    if seen != {(suit, frame) for suit in WARDROBE for frame in range(252, 313)}:
        raise ValueError(f"Incomplete weapon hold in {figure} exercise")
    return faults


def exercise(figures, suits):
    records = []
    for figure in figures:
        take = TAKES / f"Arms_{figure}.json"
        take.write_text(json.dumps(suits[figure]))
        records.append((take, LOGS / f"Arms-{figure}.log"))
    flags = ["-QuestStudy", "-QuestForms", "-QuestArms", "-windowed", "-ResX=640", "-ResY=360",
             "-nullrhi", "-QuestArmAudit", "-ExecCmds=t.MaxFPS 0"]
    review_batch.run(ROOT, records, flags, host.free_port(), 1200)


def measure(figure):
    log = LOGS / f"Arms-{figure}.log"
    found = defaultdict(dict)
    coats = set(WARDROBE) if figure == "female" else set()
    backs = set(WARDROBE) if figure == "male" else set()
    lines = log.read_text(errors="replace").splitlines()
    for line in lines:
        if "Quest rear fit " in line:
            parts = line.partition("Quest rear fit ")[2].split()
            if len(parts) != 7 or parts[0] not in backs:
                raise SystemExit(f"Unexpected rear fitting in {log}: {line}")
            suit = parts[0]
            backs.remove(suit)
            # The shirt reached 18.72 and 15.24 cm behind the hips in the
            # walk and reach. Allow the coat to clear it and taper into the belt.
            low, high, plate = parts[1:3], parts[3:5], parts[5:7]
            if not all(19. < float(v) < 22.5 for v in low) or not all(15.5 < float(v) < 18.5 for v in high):
                raise SystemExit(f"Rowan's {suit} coat misses the shirt or the belt in {log}: {line}")
            if WARDROBE[suit] and WARDROBE[suit][1] in ("Plate Mail", "Asprika"):
                if not all(16. < float(v) < 18.5 for v in plate):
                    raise SystemExit(f"Rowan's {suit} backplate misses the shirt in {log}: {line}")
        if "Quest riding coat " in line:
            parts = line.partition("Quest riding coat ")[2].split()
            if len(parts) != 5 or parts[0] not in coats or WARDROBE[parts[0]]:
                raise SystemExit(f"Unexpected riding coat measurement in {log}: {line}")
            suit, lip, side, *front = parts
            coats.remove(suit)
            # At 128 cm the fitted shirt reaches 16.3 cm in front of the
            # hips. Check both sides of the seam below the buckle.
            if not all(16.8 < float(value) < 20. for value in front):
                raise SystemExit(f"Aspen's riding coat misses the front of the shirt in {log}: {line}")
            # The turned edge clears the trousers at full stride. Above
            # the hem the open arm needs more room as the foot pushes off.
            if not (24.4 < float(lip) < 25.5 and 22.5 < float(side) < 23.4):
                raise SystemExit(f"Aspen's riding coat catches the thigh or forearm in {log}: {line}")
        if "Quest coat " in line:
            parts = line.partition("Quest coat ")[2].split()
            if len(parts) != 9:
                raise SystemExit(f"Incomplete coat measurement in {log}: {line}")
            suit, hip, edge, plate, hem, split, right, left, clasp = parts
            if suit not in coats or not WARDROBE[suit]:
                raise SystemExit(f"Unexpected coat measurement in {log}: {line}")
            coats.remove(suit)
            # The shirt reaches 26.2 and 27.3 cm near the two armholes.
            # Allow for the cloth to shift as she raises either arm.
            if not (26.8 < float(right) < 34. and 27.9 < float(left) < 34.):
                raise SystemExit(f"Aspen's {suit} armor misses the chest in {log}: {line}")
            # The outer curve of the moving shirt reaches 22.5 cm here.
            if not 23.5 < float(clasp) < 35.:
                raise SystemExit(f"Aspen's {suit} armor misses the shirt behind the clasp in {log}: {line}")
            # At the hip the trousers need the full width. The front
            # edge must still pass inside the hanging hand.
            if not (25.5 < float(hip) < 27. and 23. < float(edge) < 25.9):
                raise SystemExit(f"Aspen's {suit} coat misses the hip or crowds the hand in {log}: {line}")
            # An upper-hip check alone misses the trousers breaking through the hanging mail.
            if not (28.5 < float(plate) < 34. and 30. < float(hem) < 33.5 and 7. < float(split) < 8.5):
                raise SystemExit(f"Aspen's {suit} lower panels miss the thigh or the finger opening in {log}: {line}")
        if TAG in line:
            try:
                suit, side, name, value, frame = line.partition(TAG)[2].split()
                value, frame = float(value), int(frame)
            except ValueError:
                raise SystemExit(f"Malformed arm measurement in {log}: {line}") from None
            if name in found[suit, side]:
                raise SystemExit(f"Duplicate arm measurement in {log}: {line}")
            if not math.isfinite(value) or not 0 <= frame < FRAMES:
                raise SystemExit(f"Invalid arm measurement in {log}: {line}")
            found[suit, side][name] = value, frame
    if coats or backs:
        raise SystemExit(f"Missing coat measurements for {sorted(coats | backs)} in {log}")
    wanted = {(suit, side) for suit in WARDROBE for side in ("right", "left")}
    if set(found) != wanted or any(set(row) != set(LIMITS) for row in found.values()):
        raise SystemExit(f"Some fittings were not measured. Read {log}")
    return found, check_grips(lines, figure)


def judge(figure, found):
    faults = []
    print(f"\n{figure:<18}" + "".join(f"{name:>14}" for name in LIMITS))
    for (suit, side), row in found.items():
        cells = []
        for name, (most, meaning) in LIMITS.items():
            value, frame = row[name]
            bad = not math.isfinite(value) or value > most or not 0 <= frame < FRAMES
            cells.append(f"{value:>8.1f}{'*' if bad else ' '}{frame / 30:>5.1f}")
            if bad:
                faults.append(f"{figure} {suit} {side}, frame {frame}: {value} {meaning}. At most {most:g}")
        print(f"{suit + ' ' + side:<18}" + "".join(cells))
    return faults


def views(suits, outfits, angles):
    if outfits:
        looks = {name: suits[name] for name in outfits}
    else:
        # Preserve the two traditional greatsword previews for shoulder review.
        looks = {"Light": deepcopy(suits["Common"]), "Heavy": deepcopy(suits["Legendary"])}
        looks["Light"]["equipment"][0] = suits["Legendary"]["equipment"][0]
    return {f"{armor}_{view}": dict(shot, armView=VIEWS.index(view))
            for armor, shot in looks.items() for view in angles}


def inspect_armor(folder, suits, height, still, outfits=None, angles=VIEWS):
    """One still or one movie for each hero, armor and side."""
    folder.mkdir(parents=True, exist_ok=True)
    scratch = ROOT / "Saved/Clips"
    scratch.mkdir(parents=True, exist_ok=True)
    shots = views(suits, outfits, angles)
    figure = suits["Common"]["figure"]
    with tempfile.TemporaryDirectory(prefix="Render_", dir=scratch) as temporary:
        work = Path(temporary)
        (work / "take.json").write_text(json.dumps(shots))
        options = [] if still is None else [f"-QuestArmPose={still}"]
        unreal(work.name, scratch / f"Arms-{figure}.log", "-RenderOffscreen", "-ForceRes", "-QuestClip", *options,
               "-QuestQuality=Smooth", "-ExecCmds=r.VSync 0,t.MaxFPS 0", size=(height * 16 // 9, height), timeout=3600)
        for index, name in enumerate(shots):
            if still is not None:
                picture = folder / f"{figure}-{name}-{still:03}.png"
                shutil.copyfile(work / f"frame-{index:04}.png", picture)
                print(picture, flush=True)
                continue
            if any(not (work / f"frame-{index * FRAMES + f:04}.png").is_file() for f in range(FRAMES)):
                raise SystemExit(f"Some pictures of {name} are missing")
            movie = folder / f"{figure}-{name}.mp4"
            subprocess.run(["ffmpeg", "-v", "error", "-y", "-framerate", "30", "-start_number", str(index * FRAMES),
                            "-i", work / "frame-%04d.png", "-frames:v", str(FRAMES), "-c:v", "libx264", "-crf", "14",
                            "-pix_fmt", "yuv420p", "-preset", "fast", "-movflags", "+faststart", movie], check=True)
            print(movie, flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--logs", action="store_true", help="read the last measurements again")
    mode.add_argument("--film", metavar="FOLDER", type=Path)
    mode.add_argument("--still", type=int, metavar="FRAME", help="hold one pose at 30 fps and save stills in Saved/ArtReview/Arms")
    parser.add_argument("--height", type=int, default=720, choices=(720, 900, 1080))
    mode.add_argument("--batch", action="store_true", help="reload the map between heroes when limited to one game")
    parser.add_argument("--figure", choices=FIGURES, action="append", help="one hero only")
    parser.add_argument("--outfit", choices=WARDROBE, nargs="+", help="use the actual exercise outfits and weapons")
    parser.add_argument("--view", choices=VIEWS, nargs="+", help="capture only these camera angles")
    args = parser.parse_args()
    if (args.outfit or args.view) and not args.film and args.still is None:
        parser.error("--outfit and --view require --still or --film")
    if args.still is not None and not 0 <= args.still < FRAMES:
        parser.error(f"Choose a frame from 0 to {FRAMES - 1}")
    figures = args.figure or FIGURES
    TAKES.mkdir(parents=True, exist_ok=True)
    LOGS.mkdir(parents=True, exist_ok=True)
    suits = None if args.logs else outfits()
    if args.film or args.still is not None:
        if args.film and not shutil.which("ffmpeg"):
            parser.error("Install FFmpeg to make movies")
        for figure in figures:
            inspect_armor(args.film.resolve() if args.film else TAKES / "Arms", suits[figure], args.height,
                          args.still, args.outfit, args.view or VIEWS)
        return
    faults = []
    if not args.logs:
        workers = host.headless_games(len(figures))
        if args.batch and workers == 1:
            exercise(figures, suits)
        else:
            # Two independent games still finish sooner when both can start at once.
            with ThreadPoolExecutor(workers) as pool:
                list(pool.map(lambda figure: exercise([figure], suits), figures))
    for figure in figures:
        found, grips = measure(figure)
        faults.extend(judge(figure, found))
        faults.extend(grips)
    if faults:
        raise SystemExit("\n".join(["", *faults, f"{len(faults)} faults"]))
    print(f"\nThe armor stayed on both arms in {len(figures) * len(WARDROBE)} fittings")


if __name__ == "__main__":
    main()

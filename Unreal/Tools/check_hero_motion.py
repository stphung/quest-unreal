"""Exercise the live AnimInstance, fitted grips and animated targets in the editor."""
import argparse
from copy import deepcopy
from itertools import combinations
import json
import math
import os
from pathlib import Path
import tempfile

import bridge
import check_strikes
from editor_log import has_presentation_error
import frame_check
import host
import review_batch

ROOT = Path(__file__).resolve().parents[1]


def cases(frame):
    result = {}
    for figure in ("female", "male"):
        for armor in ("", "Plate Mail"):
            shot = deepcopy(frame)
            shot["figure"] = figure
            shot["enemy"] = "Field Toad" if figure == "female" else "Flower Serpent"
            for slot, row in enumerate(shot["equipment"]):
                piece = ("Greatsword", armor)[slot] if slot < 2 else ""
                row[1:] = [piece, piece, "Legendary"] if piece else ["Empty", "", ""]
            label = figure + ("Plate" if armor else "Plain")
            result[label] = shot
            if figure == "male":
                result[label + "Dive"] = shot
                result[label + "Sprout"] = dict(shot, enemy="Field Sprout")
            if not armor:
                result[label + "Cancel"] = shot
                result[label + "Block"] = shot
                result[label + "Skip"] = shot
                result[label + "Miss"] = shot
                result[label + "Mantis"] = dict(shot, enemy="Grass Mantis")
                result[label + "MantisWind"] = dict(shot, enemy="Grass Mantis")
                result[label + "MantisDive"] = dict(shot, enemy="Grass Mantis")
                # Hold the hero in guard. Each opponent attacks both heroes and
                # the two runs exercise opposite ends of its presentation scale.
                result[label + "RivalBoarMiss"] = dict(shot, enemy="Field Boar", boss=figure == "male")
                result[label + "RivalHareMiss"] = dict(shot, enemy="Grass Hare", boss=figure == "female")
        # Keep a low natural guard in the engine suite even when the
        # recorded armory encounter draws a taller enemy.
        suits = check_strikes.wardrobe(dict(frame, enemy="Sunny Beetle", boss=False), figure)
        for kit in ("Bare", "Common", "Magic"):
            suit = suits["Fit" + kit]
            name = figure + (suit["equipment"][0][2] or "Starter")
            mantis = dict(suit, enemy="Grass Mantis")
            for suffix in ("", "Dive", "Cancel", "Miss", "Skip", "Block"):
                result[name + suffix] = mantis
            result[name + "Reply"] = dict(mantis, studyReply=.1)
            result[name + "Beetle"] = suit
            result[name + "Wind"] = dict(suit, enemy="Flower Serpent")
            result[name + "Hare"] = dict(suit, enemy="Grass Hare", studyReply=.1)
            if name.endswith("Dagger"):
                result[name + "Grub"] = dict(suit, enemy="Sunny Grub")
                result[name + "Late"] = dict(suit, enemy="Meadow Serpent", studyReply=.38)
            result[name + "Boar"] = dict(suit, enemy="Field Boar", studyReply=.38)
        for kit in ("Legendary", "God"):
            result[figure + kit + "Beetle"] = suits["Fit" + kit]
    return result


def check_low_guard(logs, names):
    """A body intersection alone can hide a cleave that stops short of the other cuts."""
    points = {name: [] for name in names}
    for log in logs:
        seen = set()
        for kind, fields, line in check_strikes.measurements(log.read_text(errors="replace").splitlines()):
            if kind != "gesture" or fields[0] not in points or fields[1] != "23":
                continue
            name = fields[0]
            point = tuple(map(float, fields[16:19]))
            if name in seen or len(fields) != 21 or not all(map(math.isfinite, point)):
                raise ValueError(f"Invalid contact in {log}: {line}")
            points[name].append(point)
            seen.add(name)
        if seen != points.keys():
            raise ValueError(f"Missing contact for {points.keys() - seen} in {log}")
    for name, hits in points.items():
        if len(hits) != len(check_strikes.STROKES):
            raise ValueError(f"Incomplete quartet for {name}")
        spread = max(math.dist(a, b) for a, b in combinations(hits, 2))
        if spread > check_strikes.MAX_CONTACT_SPREAD_CM:
            raise ValueError(f"{name} contact spread {spread:.2f} cm across {hits}")
        print(name, "contact spread (cm)", round(spread, 3))


def check_blades(text, shots, move):
    """A playing montage can still be the outgoing stroke or have zero weight."""
    expected = {name: blade for name in shots for blade in check_strikes.BLADES if blade in name}
    seen = set()
    for line in text.splitlines():
        if "Quest blade cue " not in line:
            continue
        blade, name, mesh, age, clip, position, weight, mark, hit = line.split("Quest blade cue ", 1)[1].split()
        age, position, weight, mark = map(float, (age, position, weight, mark))
        if expected.get(name) != blade or name in seen or not all(map(math.isfinite, (age, position, weight, mark))):
            raise ValueError(f"Invalid blade sample in {line}")
        seen.add(name)
        foe = shots[name]["enemy"]
        models = {"Grass Mantis": "LeafMantis", "Grass Hare": "GrassHare", "Sunny Beetle": "SunBeetle",
                  "Flower Serpent": "GrassAdder", "Meadow Serpent": "GrassAdder",
                  "Sunny Grub": "AmberGrub", "Field Boar": "FieldBoar"}
        if mesh != models[foe]:
            raise ValueError(f"{name} expected {models[foe]}, saw {mesh}")
        if "studyReply" in shots[name] and abs(age - shots[name]["studyReply"] - .4) > .001:
            raise ValueError(f"{name} enemy at wrong phase {age}")
        if name.endswith(("Miss", "Cancel")):
            if hit != "0" or weight != 0 or clip != "None":
                raise ValueError(f"{name} retained an attack without a cue")
        elif (hit != "1" or clip != "Hero" + move or abs(weight - 1) > .001
              or mark <= 0 or abs(position - mark) > .001):
            raise ValueError(f"{name} missed the authored strike or the posed target in {line}")
    if seen != expected.keys():
        raise ValueError(f"Missing blade measurements for {expected.keys() - seen}")


def check_rivals(text, expected):
    frames = {name: {} for name in expected if "Rival" in name}
    for line in text.splitlines():
        if "Quest rival " not in line:
            continue
        name, index, model, *values = line.split("Quest rival ", 1)[1].split()
        boar = "Boar" in name
        scale = 1.13 if boar == name.startswith("male") else 1.
        if model != ("FieldBoar" if boar else "GrassHare") or float(values[0]) != scale:
            raise ValueError(f"Stale enemy or scale in {name} frame {index}")
        if len(values) != 9 or int(index) in frames[name] or not all(math.isfinite(float(x)) for x in values):
            raise ValueError(f"Invalid enemy sample in {name} frame {index}")
        frames[name][int(index)] = tuple(map(float, values))
    for name, rows in frames.items():
        if set(rows) != set(range(12, 90)):
            raise ValueError(f"Missing enemy frames in {name}")
        if any(abs(rows[i][2] - rows[12][2]) > 2 for i in range(12, 49)):
            raise ValueError(f"Sliding support paw in {name}")
        if min(min(row[3], row[5]) for row in rows.values()) <= 0:
            raise ValueError(f"Paw or muzzle below ground in {name}")
        if not rows[60][1] < .38 < rows[61][1] or rows[60][6] or not rows[61][6]:
            raise ValueError(f"Missed the first visible frame after contact in {name}")
        fraction = (.38 - rows[60][1]) / (rows[61][1] - rows[60][1])
        target = [rows[60][axis] + fraction * (rows[61][axis] - rows[60][axis]) for axis in (4, 5)]
        if abs(target[0] + 82.) > 8 or math.dist(target, rows[61][7:]) > .1:
            raise ValueError(f"Impact and displayed response disagree in {name}")


def reversed_at_contact(positions):
    """The hasted strike gives way to a fresh windup, then recoils on the hit."""
    if positions.keys() != set(range(90)):
        return False
    return (positions[10] > positions[11]
            and all(positions[i] < positions[i + 1] for i in range(11, 23))
            and all(positions[i] > positions[i + 1] for i in range(23, 35)))


def check(log, expected):
    frames = {name: {} for name in expected}
    deflections = {name: {} for name in expected if name.endswith("Block")}
    text = log.read_text(errors="replace")
    if has_presentation_error(text):
        raise ValueError(f"Unreal reported a presentation error in {log}")
    check_rivals(text, expected)
    check_blades(text, expected, log.stem.removeprefix("Motion"))
    for line in text.splitlines():
        if "Quest deflection " in line:
            name, index, position = line.split("Quest deflection ", 1)[1].split()
            if name not in deflections or int(index) in deflections[name] or not math.isfinite(float(position)):
                raise ValueError(f"Invalid deflection trace in {log}")
            deflections[name][int(index)] = float(position)
        if "Quest motion " not in line:
            continue
        name, index, time, slip, active, hit, y, z, metal, *boots = line.split("Quest motion ", 1)[1].split()
        if len(boots) != 6:
            raise ValueError(f"Missing ankle positions in {log}")
        rows = frames[name]
        if int(index) in rows:
            raise ValueError(f"Duplicate {name} frame {index}")
        rows[int(index)] = (float(time), float(slip), int(active), int(hit), float(y), float(z), float(metal),
                            *map(float, boots))
    for name, rows in frames.items():
        if set(rows) != set(range(90)):
            raise ValueError(f"Missing playback for {name} in {log}")
        if not all(math.isfinite(value) for row in rows.values() for value in row):
            raise ValueError(f"Nonfinite pose in {name}")
        # The numeric rehearsal aligns frame 23 to the game's actual contact cue.
        cue, _, active, contact, y, z = rows[23][:6]
        peak = max(row[1] for row in rows.values())
        if peak > .5 or min(row[6] for row in rows.values()) < -3:
            raise ValueError(f"{name} lost the grip ({peak} cm) or crossed the ground in {log}")
        if name.endswith("Block"):
            if (not reversed_at_contact(deflections[name]) or not rows[10][2] or not rows[24][2]
                    or math.dist(rows[0][4:6], (y, z)) < 15):
                raise ValueError(f"{name} failed to deflect the interrupted strike in {log}")
        if name.endswith("Skip") and any(rows[i][2] or rows[i][3] for i in range(23)):
            raise ValueError(f"{name} played a windup before the first cue in {log}")
        drift = max(math.dist(row[k:k + 3], rows[0][k:k + 3]) for row in rows.values() for k in (7, 10))
        if drift > .5 or math.dist(rows[0][4:6], rows[80][4:6]) > 1:
            raise ValueError(f"{name} moved a planted ankle ({drift:.2f} cm) or failed to recover in {log}")
        if name.endswith(("Miss", "Cancel")):
            cancelled = name.endswith("Cancel")
            if bool(rows[16][2]) != cancelled or any(rows[i][2] or rows[i][3] for i in range(23 if cancelled else 0, 90)):
                raise ValueError(f"{name} played a strike without a cue in {log}")
            print(name, log.stem, "returned to guard without a hit")
            continue
        if not active or abs(cue - .38) > .001 or not contact:
            raise ValueError(f"{name} failed to meet its moving target at the cue in {log}")
        if z > 190:
            raise ValueError(f"{name} lifted the hilt above the helmet at contact in {log}")
        if rows[80][2] or max(math.hypot(row[4] - y, row[5] - z) for row in rows.values()) < 15:
            raise ValueError(f"{name} lacks distinct attack and recovery poses in {log}")
        print(name, log.stem, "contact", cue, "peak support error (cm)", peak, "ankle drift (cm)", round(drift, 3))


def edges(log, shots):
    """Use the same fitted-edge test as the armory on each moving opponent."""
    # A block reverses the edge. A skip has no incoming sample.
    cuts = {name: {} for name in shots if not name.endswith(("Cancel", "Miss", "Block", "Skip"))}
    for kind, fields, line in check_strikes.measurements(log.read_text(errors="replace").splitlines()):
        if kind not in ("gesture", "edge"):
            continue
        name, frame, *values = fields
        if name not in cuts:
            continue
        if kind == "edge" and frame == "23":
            frame, values = "edge", values[:6]
        elif kind == "gesture" and frame in ("22", "23", "24"):
            values = values[11:14]
        else:
            continue
        data = tuple(map(float, values))
        if frame in cuts[name] or len(data) != (6 if frame == "edge" else 3) or not all(map(math.isfinite, data)):
            raise ValueError(f"Invalid edge sample in {line}")
        cuts[name][frame] = data
    errors = {}
    for name, samples in cuts.items():
        if set(samples) != {"22", "23", "24", "edge"}:
            raise ValueError(f"Missing edge or tip travel for {name} in {log}")
        edge = samples["edge"]
        # The two-sided angle alone can accept a tip that bounces off
        # the target or stalls at the cue. Check both halves of the swing.
        before, hit, after = samples["22"], samples["23"], samples["24"]
        if sum((b - a) * (c - b) for a, b, c in zip(before, hit, after)) <= 0:
            raise ValueError(f"{name} stalls or reverses at contact in {log}")
        errors[name] = check_strikes.cutting_angle(before, after, edge[:3], edge[3:], False)
    return errors


def check_stowed(shots):
    # Use the final weapon component in chest space, after the route transform.
    backs = {"Back" + name: dict(shot, fitting="back", portraitDegrees=-90.)
             for name, shot in shots.items() if name.endswith(("Plain", "Plate"))}
    lines = frame_check.run("BackBlade", backs, host.free_port(), [], True, preset="Smooth")
    seen = set()
    for line in lines.splitlines():
        if "Quest back blade " in line:
            name, grip, tip = line.split("Quest back blade ", 1)[1].split()
            if not 0 < float(tip) < float(grip):
                raise ValueError(f"{name} stowed greatsword has grip at {grip} and tip at {tip} cm")
            seen.add(name)
    if seen != set(backs):
        raise ValueError(f"Unexpected rear fittings {seen ^ set(backs)}")


def outfits():
    for key in tuple(os.environ):
        if key.startswith("QUEST_") and key not in ("QUEST_CHECK_PROJECT", "QUEST_CHECK_ZEN"):
            del os.environ[key]
    lib = bridge.load(release=True)
    session = lib.quest_start()
    try:
        return cases(json.loads(lib.quest_step(session)))
    finally:
        lib.quest_stop(session)


def pace():
    """Play a rehearsal as fast as its frames draw, with the same measurements as at 30 frames a second.

    Unreal's fixed time step gives the animation graph exactly a thirtieth of a second on every tick
    without waiting for the clock. Nothing reads the picture, so draw it as the launcher does.
    """
    return ["-UseFixedTimeStep", "-FPS=30", "-QuestQuality=Smooth"]


def rehearse(project, shots, *, batch=False):
    folder = project / "Saved/ArtReview"
    folder.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(mode="w", suffix=".json", dir=folder, delete=False) as take:
        json.dump(shots, take)
    path = Path(take.name)
    flags = ["-RenderOffscreen", "-windowed", "-ResX=960", "-ResY=540", "-ForceRes",
             "-QuestStudy", "-QuestForms", "-QuestStrikeAudit", "-QuestMotionAudit", *pace()]
    records = [(path, folder / f"Motion{name}.log") for name in ("Cut", "Rise", "Cross", "Thrust")]
    try:
        if batch:
            review_batch.run(project, records, flags, host.free_port(), 300)
        for move, record in enumerate(records):
            if not batch:
                review_batch.run(project, [record], [*flags, f"-QuestStroke={move}"], host.free_port(), 300)
            check(record[1], shots)
    finally:
        path.unlink()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--batch", action="store_true", help="reload the map between strokes in one game process")
    args = parser.parse_args()
    shots = outfits()
    check_stowed(shots)
    rehearse(ROOT, shots, batch=args.batch)
    check_low_guard([ROOT / f"Saved/ArtReview/Motion{move}.log" for move in ("Cut", "Rise", "Cross", "Thrust")],
                    [name for name in shots if name.endswith(("Beetle", "Grub"))])
    for move in ("Cut", "Rise", "Cross"):
        for name, angle in edges(ROOT / f"Saved/ArtReview/Motion{move}.log", shots).items():
            if angle > check_strikes.MAX_EDGE_DEGREES:
                raise ValueError(f"{name} {move} missed the cutting plane by {angle:.2f} degrees")
    print("Verified both hero graphs and moving targets")


if __name__ == "__main__":
    main()

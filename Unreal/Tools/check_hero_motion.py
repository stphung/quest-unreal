"""Exercise the live AnimInstance, fitted grips and animated targets in the editor."""
from copy import deepcopy
import json
import math
import os
from pathlib import Path
import subprocess
import tempfile

import bridge
import check_strikes
from editor_log import has_presentation_error
import frame_check
import host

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
    return result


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
    settings = (ROOT / "Config/Smooth.txt").read_text().strip().split(",")
    lines = frame_check.run("BackBlade", backs, host.free_port(), settings, True)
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
        if key.startswith("QUEST_"):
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
    return ["-UseFixedTimeStep", "-FPS=30", "-ExecCmds=" + (ROOT / "Config/Smooth.txt").read_text().strip()]


def rehearse(project, shots):
    folder = project / "Saved/ArtReview"
    folder.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(mode="w", suffix=".json", dir=folder, delete=False) as take:
        json.dump(shots, take)
    path = Path(take.name)
    try:
        for move, name in enumerate(("Cut", "Rise", "Cross", "Thrust")):
            log = folder / f"Motion{name}.log"
            with log.open("w") as stream:
                subprocess.run([host.EDITOR, project / "Quest.uproject", "-game", "-RenderOffscreen", "-unattended",
                                "-NoSplash", "-NoSound", "-NoP4", "-stdout", "-FullStdOutLogOutput",
                                "-windowed", "-ResX=960", "-ResY=540", "-ForceRes",
                                "-QuestReview", "-QuestStudy", "-QuestForms", "-QuestStrikeAudit", "-QuestMotionAudit",
                                "-QuestTake=" + path.stem, f"-QuestStroke={move}", *pace(),
                                f"-ModelContextProtocolPort={host.free_port()}"], cwd=project, stdout=stream,
                               stderr=subprocess.STDOUT, check=True, timeout=300)
            check(log, shots)
    finally:
        path.unlink()


def main():
    shots = outfits()
    check_stowed(shots)
    rehearse(ROOT, shots)
    for move in ("Cut", "Rise", "Cross"):
        for name, angle in edges(ROOT / f"Saved/ArtReview/Motion{move}.log", shots).items():
            if angle > check_strikes.MAX_EDGE_DEGREES:
                raise ValueError(f"{name} {move} missed the cutting plane by {angle:.2f} degrees")
    print("Verified both hero graphs and moving targets")


if __name__ == "__main__":
    main()
